// SPDX-License-Identifier: GPL-2.0-or-later
#include "MediaPack.h"
#include "StorageBudget.h"

#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "utils/URIUtils.h"
#include "utils/StringUtils.h"


#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>

#include <nlohmann/json.hpp>
#include <xodk/network/tls.hpp>

namespace KODI::Xbox::MediaPack
{
namespace
{
namespace hash = xodk::crypto::hash;
namespace tls = xodk::network::tls;
using namespace XFILE;

Entry Parse(const char* line)
{
  const auto data = nlohmann::json::parse(line);
  Entry e{};
  e.title = data.at("title").get<std::string>();
  e.platform = data.at("platform").get<std::string>();
  e.digest = data.at("sha256").get<std::string>();
  e.url = data.at("url").get<std::string>();
  const auto& bytes = data.at("bytes");
  const auto& type = data.at("kind");
  e.cover = type == "cover";
  if (e.title.empty() || e.title.size() > 256 || e.platform.empty() || e.platform.size() > 64 ||
      (!e.cover && type != "preview") || !bytes.is_number_unsigned() ||
      bytes == 0 || bytes > (e.cover ? 2 : 64) * 1024 * 1024 ||
      e.digest.size() != 64 || e.digest.find_first_not_of("0123456789abcdef") != std::string::npos)
    throw std::runtime_error("Invalid media metadata");
  e.bytes = bytes.get<unsigned>();
  // Never substitute a local filename or a library query into a remote request.
  if ((!e.url.starts_with("https://raw.githubusercontent.com/") &&
       !(e.url.starts_with("https://github.com/") && e.url.find("/releases/download/") != std::string::npos)) ||
      e.url.size() > 1024 || e.url.find_first_of("?#\\") != std::string::npos ||
      e.url.find("/../") != std::string::npos)
    throw std::runtime_error("Unsupported media source");
  for (unsigned char ch : e.url)
    if (ch <= 32 || ch >= 127)
      throw std::runtime_error("Invalid media URL");
  e.extension = URIUtils::GetExtension(e.url);
  if (e.cover ? (e.extension != ".jpg" && e.extension != ".png" && e.extension != ".jpeg")
              : (e.extension != ".mp4" && e.extension != ".xmv" && e.extension != ".avi"))
    throw std::runtime_error("Unsupported media file");
  return e;
}
} // namespace

const std::vector<Entry>& StarterCovers()
{
  // Always request the same public set. Only the Xbox knows which of these
  // titles matched. Original screenshots stay with the respective publishers.
  static const std::vector<Entry> covers{
      {"Xbox", "Brick & Mortal",
       "https://raw.githubusercontent.com/kooscode/brick_and_mortal/"
       "23379cb944a44d1849f4c04f256160a46cf9b73c/docs/images/title.jpg",
       "e3f55b2f34262f493ad109134e9ef59765435b386b917f678806917df6306265", ".jpg", 236118, true},
      {"Xbox", "Neverball",
       "https://raw.githubusercontent.com/ZacharyLeahan/neverball-nxdk/"
       "c8f2b062aa811c02cf081f3ffa4cd9019fbf72e3/doc/images/readme/neverball-title.jpg",
       "27da82e6991ae62261166abc59883d76c28df7d2b6f8ab7458d874dff2ac453d", ".jpg", 45588, true}};
  return covers;
}

std::vector<Entry> Select(const std::string& file,
                          const std::function<bool(const Entry&)>& missing,
                          const std::atomic<bool>& cancel)
{
  std::unique_ptr<FILE, decltype(&fclose)> input(fopen(file.c_str(), "rb"), fclose);
  if (!input)
    throw std::runtime_error("Cannot read that media pack.");
  std::vector<Entry> entries;
  char line[2048];
  unsigned n = 0;
  while (!cancel && fgets(line, sizeof(line), input.get()))
  {
    ++n;
    if (!strchr(line, '\n') && !feof(input.get()))
      throw std::runtime_error("Media pack line exceeds the size limit.");
    if (!strcmp(line, "\n") || !strcmp(line, "\r\n"))
      continue;
    Entry e;
    try
    {
      e = Parse(line);
    }
    catch (const std::exception&)
    {
      throw std::runtime_error("Invalid media pack entry on line " + std::to_string(n) + ".");
    }
    // Do not take the first of several alternatives at the batch boundary.
    if (entries.size() == 64)
    {
      for (const auto& prev : entries)
      {
        if (prev.cover == e.cover && StringUtils::EqualsNoCase(prev.platform, e.platform) &&
            StringUtils::EqualsNoCase(prev.title, e.title))
          throw std::runtime_error("Split the pack to review duplicate matches.");
      }
      continue;
    }
    if (missing(e))
      entries.emplace_back(std::move(e));
  }
  if (ferror(input.get()))
    throw std::runtime_error("Could not finish reading the pack.");
  return entries;
}

std::string CachePath(const Entry& item)
{
  return URIUtils::AddFileToFolder(CSpecialProtocol::TranslatePath("special://profile/GameMedia/"),
                                   item.digest.substr(0, 24) + item.extension);
}

std::string Fetch(const Entry& item, const std::atomic<bool>& cancel,
                  const std::function<void(unsigned)>& progress)
{
  const auto folder = CSpecialProtocol::TranslatePath("special://profile/GameMedia/");
  if (!CDirectory::Exists(folder) && !CDirectory::Create(folder))
    throw std::runtime_error("Cannot create the profile media cache.");
  // Leave room for the SDK's temporary suffix within the FATX name limit.
  auto path = CachePath(item);
  hash::SHA256Digest expected{};
  if (!hash::ParseDigestHex(item.digest, &expected))
    throw std::runtime_error("Invalid media checksum.");
  if (CFile::Exists(path))
  {
    hash::SHA256Digest cached{};
    struct __stat64 existing{};
    if (CFile::Stat(path, &existing) == 0 && existing.st_size == item.bytes &&
        hash::HashFileSHA256(path.c_str(), &cached) == hash::Result::SUCCESS &&
        hash::FormatDigestHex(cached) == item.digest)
      return path;
    throw std::runtime_error("The cached media failed verification. No files were replaced.");
  }
  auto space = StorageBudget::ForPath(folder);
  if (!space.Reserve(item.bytes) || !space.Reserve(1024 * 1024))
    throw std::runtime_error("Insufficient space for the next media file.");

  tls::CertificateAuthorities ca;
  auto loaded = tls::LoadCertificateAuthorities(ca, "Q:\\ca_bundle.pem");
  if (loaded == tls::Result::FILE_UNREADABLE)
    loaded = tls::LoadCertificateAuthorities(ca, tls::DISC_CA_BUNDLE_PATH);
  if (loaded != tls::Result::SUCCESS)
    throw std::runtime_error(tls::DescribeResult(loaded));
  tls::ClientSettings settings;
  settings.authorities = &ca;
  settings.timeout = std::chrono::seconds(15);
  tls::DownloadSettings download{};
  download.expectedSHA256 = &expected;
  download.reportProgress = [&](uint64_t received, uint64_t total) {
    if (cancel || received > item.bytes || (total && total != item.bytes))
      return false;
    progress(static_cast<unsigned>(received));
    return true;
  };
  auto rc = tls::DownloadFileOverHttps(item.url.c_str(), settings, download, path.c_str());
  if (cancel)
    return {};
  if (rc != tls::Result::SUCCESS)
    throw std::runtime_error(tls::DescribeResult(rc));
  struct __stat64 result{};
  if (CFile::Stat(path, &result) != 0 || result.st_size != item.bytes)
  {
    CFile::Delete(path);
    throw std::runtime_error("Media size does not match the pack.");
  }
  return path;
}
} // namespace KODI::Xbox::MediaPack
