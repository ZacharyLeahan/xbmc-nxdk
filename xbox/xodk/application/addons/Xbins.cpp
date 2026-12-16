// SPDX-License-Identifier: GPL-2.0-or-later
#include "Xbins.h"

#include "AddonUI.h"
#include "StagedTree.h"
#include "StorageBudget.h"
#include "filesystem/File.h"

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string_view>

#include <windows.h>
#include <xodk/crypto/hash.hpp>
#include <xodk/network/tls.hpp>
#include <zlib.h>

namespace KODI::Xbox::Xbins
{
namespace
{
namespace hash = xodk::crypto::hash;
namespace tls = xodk::network::tls;
using XFILE::CFile;
constexpr char title[] = "Xbins • Emulators";
#include "XbinsCatalog.inc"

struct Match
{
  const Package& package;
  Status status{Status::Missing};
  std::string path;
  std::string reported;
};

std::string Notes(const Package& p, const std::string& folder)
{
  auto name = Normalize(p.name);
  if (name == "wonderswanx")
    name = "oswan";
  if (name == "bluemsxbox")
    name = "bluemsx";
  for (const char* prefix : {"\\Latest-", "\\Latest_"})
  {
    CFile file;
    if (!file.Open(folder + prefix + name + ".txt"))
      continue;
    char line[192];
    auto bytes = file.Read(line, sizeof(line));
    if (bytes > 0)
      return ReportedVersion(p, std::string(line, bytes));
  }
  return {};
}

void Scan(std::vector<Match>& list, const std::atomic<bool>& cancel, std::atomic<int>& percent)
{
  auto buffer = std::make_unique<unsigned char[]>(65536);
  unsigned step = 0;
  for (char drive : std::string("FGE"))
  {
    for (const auto& root : {"\\Emulators\\", "\\Apps\\Xbmc-Emustation\\emustation\\emulators\\"})
    {
      const bool station = std::string_view(root).find("\\Apps") == 0;
      const auto parent = std::string(1, drive) + ":" + root;
      WIN32_FIND_DATA data{};
      auto it = FindFirstFileA((parent + "*").c_str(), &data);
      percent = 100 * step++ / 6;
      if (it == INVALID_HANDLE_VALUE)
        continue;
      do
      {
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
          continue;
        const auto folder = parent + data.cFileName;
        CFile file;
        if (!file.Open(folder + "\\default.xbe"))
          continue;
        const auto size = file.GetLength();
        const auto name = Normalize(data.cFileName);
        bool candidate = false;
        for (auto& item : list)
        {
          const auto& p = item.package;
          candidate |= size == p.size || size == p.oldSize;
          if (item.status == Status::Missing && Alias(p, name, station))
          {
            item.path = folder;
            item.reported = Notes(p, folder);
            item.status =
                EarlierMajor(item.reported, p.version) ? Status::ReportedUpdate : Status::Review;
          }
        }
        if (!candidate || size <= 0)
          continue;

        uint32_t crc = 0, payload = 0;
        int64_t left = size;
        while (left && !cancel)
        {
          const auto n = file.Read(buffer.get(), std::min<int64_t>(left, 65536));
          if (n <= 0)
            break;
          crc = crc32(crc, buffer.get(), n);
          const auto skip = std::clamp<int64_t>(4096 - (size - left), 0, n);
          payload = crc32(payload, buffer.get() + skip, n - skip);
          left -= n;
        }
        if (!left)
          for (auto& item : list)
          {
            auto result = Identify(item.package, size, crc);
            if (SamePayload(item.package, size, payload) && Alias(item.package, name, station))
              result = Status::Current;
            if (result < item.status)
            {
              item.status = result;
              item.reported.clear();
              item.path = folder;
            }
          }
      } while (!cancel && FindNextFileA(it, &data));
      FindClose(it);
      if (cancel)
        return;
    }
  }
  percent = 100;
}

void Download(const Package& p,
              const std::string& folder,
              const std::atomic<bool>& cancel,
              std::atomic<int>& percent)
{
  const std::string file = std::string(p.asset) + ".zip";
  const auto target = folder + "\\" + file;
  hash::SHA256Digest expected{};
  if (!hash::ParseDigestHex(p.sha, &expected))
    throw std::runtime_error("Invalid catalog digest.");
  if (CFile::Exists(target))
  {
    hash::SHA256Digest digest{};
    if (hash::HashFileSHA256(target.c_str(), &digest) == hash::Result::SUCCESS &&
        digest == expected)
      return;
    throw std::runtime_error("Another file with this name exists. Move it before downloading.");
  }
  if (!StorageBudget::ForPath(folder.substr(0, 3)).Reserve(p.bytes + 1024 * 1024))
    throw std::runtime_error("Choose a drive with more free space.");

  StagedTree stage(target);
  auto path = stage.Path() + "\\" + file;
  tls::CertificateAuthorities ca;
  auto rc = tls::LoadCertificateAuthorities(ca, "Q:\\ca_bundle.pem");
  if (rc == tls::Result::FILE_UNREADABLE)
    rc = tls::LoadCertificateAuthorities(ca, tls::DISC_CA_BUNDLE_PATH);
  if (rc != tls::Result::SUCCESS)
    throw std::runtime_error(tls::DescribeResult(rc));
  tls::ClientSettings settings;
  settings.authorities = &ca;
  settings.timeout = std::chrono::seconds(20);
  tls::DownloadSettings options{};
  options.expectedSHA256 = &expected;
  options.reportProgress = [&](uint64_t count, uint64_t)
  {
    percent = static_cast<int>(100 * count / p.bytes);
    return !cancel && count <= p.bytes;
  };
  const auto url =
      std::string("https://api.skept.nl/v1/skeps/ogxbox/archive/files/") + p.id + "?rev=" + p.sha;
  rc = tls::DownloadFileOverHttps(url.c_str(), settings, options, path.c_str());
  if (cancel)
    return;
  if (rc != tls::Result::SUCCESS)
    throw std::runtime_error(std::string(tls::DescribeResult(rc)) + ". Try again later.");
  struct __stat64 st{};
  if (CFile::Stat(path, &st) || st.st_size != p.bytes)
    throw std::runtime_error("Incomplete archive.");
  CreateDirectoryA(folder.c_str(), nullptr);
  if (!MoveFileA(path.c_str(), target.c_str()))
    throw std::runtime_error("Could not save the verified ZIP. Check the destination folder.");
}
} // namespace

void Browse()
{
  using namespace AddonUI;
  std::vector<Match> list;
  for (const auto& package : catalog)
    list.push_back({package, Status::Missing, {}, {}});
  if (!Run(title, "Checking installed emulators on F, G and E…",
           [&](const auto& cancel, auto& progress) { Scan(list, cancel, progress); }))
    return;

  const char* labels[] = {"Matches Xbins", "Updates", "Possible updates", "Check version",
                          "Missing"};
  const Status groups[] = {Status::Update, Status::ReportedUpdate, Status::Missing, Status::Review,
                           Status::Current};
  std::vector<std::string> categories;
  for (auto group : groups)
    categories.push_back(
        std::string(labels[int(group)]) + "  (" +
        std::to_string(std::count_if(list.begin(), list.end(),
                                     [group](const auto& m) { return m.status == group; })) +
        ")");
  int active = 0;
  while (active < 4 &&
         std::none_of(
             list.begin(), list.end(), [&](const auto& m) { return m.status == groups[active]; }))
    ++active;
  while ((active = Choose(title, categories, active)) >= 0)
  {
    std::vector<std::string> rows;
    std::vector<const Match*> matches;
    for (const auto& item : list)
      if (item.status == groups[active])
      {
        const auto& p = item.package;
        matches.push_back(&item);
        rows.push_back(std::string(p.name) + "  •  " + p.system + "  •  " +
                       (item.status == Status::Update           ? std::string(p.oldVersion) + " to "
                        : item.status == Status::ReportedUpdate ? item.reported + " to "
                                                                : "") +
                       p.version);
      }
    if (rows.empty())
    {
      Notice(title, "No emulators in this group for this Xbins catalog.");
      continue;
    }
    int selected = 0;
    while ((selected = Choose(categories[active], rows, selected)) >= 0)
    {
      const auto& match = *matches[selected];
      const auto& p = match.package;
      std::vector<std::string> details;
      std::vector<std::string> folders;
      if (!match.path.empty())
        details.push_back(match.path);
      if (!match.reported.empty())
        details.push_back("Release notes say v" + match.reported + ". Build unverified.");
      else if (match.status == Status::Review)
        details.emplace_back("Unknown build. It may already be newer.");
      details.emplace_back("ZIP only. Installed files and saves stay in place.");
      const int first = static_cast<int>(details.size());
      for (char drive : std::string("FGE"))
      {
        const std::string root = std::string(1, drive) + ":\\";
        if (GetFileAttributesA(root.c_str()) == INVALID_FILE_ATTRIBUTES)
          continue;
        folders.push_back(root + "Xbins");
        details.push_back("Download to " + folders.back() + "  (" +
                          std::to_string((p.bytes + 1023) / 1024) + " KB)");
      }
      if (folders.empty())
      {
        Notice(title, "No download drive is available.");
        continue;
      }
      const int choice = Choose(std::string(p.asset) + ".zip", details, first);
      if (choice < first)
        continue;
      const auto& folder = folders.at(choice - first);
      if (Run(title, std::string("Downloading and verifying ") + p.asset + ".zip",
              [&](const auto& cancel, auto& progress) { Download(p, folder, cancel, progress); }))
        Notice(title, "SHA-256 verified. Saved to " + folder + "\\" + p.asset + ".zip");
    }
  }
}
} // namespace KODI::Xbox::Xbins
