// SPDX-License-Identifier: GPL-2.0-or-later
#include "InstallerMedia.h"

#include "AtomicFile.h"
#include "StorageBudget.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "platform/xbox/filesystem/XboxGameLibrary.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"

#include <atomic>
#include <cstdio>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <windows.h>
#include <xodk/crypto/hash.hpp>
#include <xodk/runtime/files/zip.hpp>

namespace KODI::Xbox::InstallerMedia
{
namespace
{
using XFILE::CFile;
namespace zip = xodk::runtime::files::zip;
namespace hash = xodk::crypto::hash;

constexpr char indexName[] = "\\system\\scripts\\Artwork Info.txt";
constexpr unsigned MiB = 1024 * 1024;

std::string ReadLine(const std::string& path, int64_t limit)
{
  CFile input;
  if (!input.Open(path) || input.GetLength() < 1 || input.GetLength() > limit)
    return {};
  std::string result(static_cast<size_t>(input.GetLength()), '\0');
  if (input.Read(result.data(), result.size()) != static_cast<ssize_t>(result.size()))
    return {};
  Trim(result);
  return result;
}

std::string TitleId(const std::string& launcher)
{
  if (!URIUtils::IsDOSPath(launcher) || !URIUtils::HasExtension(launcher, ".xbe"))
    return {};
  const auto path = URIUtils::AddFileToFolder(URIUtils::GetDirectory(launcher), "Override_TitleID.bin");
  if (CFile::Exists(path))
    return Disc::Fold(ReadLine(path, 16));
  return fmt::format("{:08x}", ReadXboxGameTitleId(launcher));
}

bool Open(const std::string& path, zip::Reader& archive)
{
  struct __stat64 info{};
  return !CFile::Stat(path, &info) && info.st_size > 0 && info.st_size <= 80 * MiB &&
         zip::Reader::OpenFile(path.c_str(), &archive) == zip::Result::SUCCESS &&
         archive.ListEntries().size() <= 128;
}

std::optional<zip::Entry> Member(const zip::Reader& archive, bool cover)
{
  std::optional<zip::Entry> result;
  for (const auto& entry : archive.ListEntries())
  {
    const auto path = Disc::Fold(entry.path);
    if (cover ? (path != "_resources/artwork/poster.jpg" &&
                 path != "_resources/artwork/poster.png")
              : path != "_resources/media/preview.mp4")
      continue;
    if (result || entry.isFolder || entry.size == 0 || entry.size > (cover ? 2 : 64) * MiB)
      return {};
    result = entry;
  }
  return result;
}

struct Handle
{
  HANDLE file;
  ~Handle() { if (file != INVALID_HANDLE_VALUE) CloseHandle(file); }
};
} // namespace

std::string Locate()
{
  auto root = ReadLine("E:\\UDATA\\09999993\\location.bin", 132);
  StringUtils::Replace(root, '/', '\\');
  if (!root.empty() && root.back() == '\\')
    root.pop_back();
  if (LocalRoot(root) && CFile::Exists(root + indexName))
    return root;
  for (char drive : {'F', 'E', 'G'})
  {
    root = std::string(1, drive) + ":\\Apps\\Xbox Artwork Installer";
    if (CFile::Exists(root + indexName))
      return root;
  }
  return {};
}

std::vector<Match> Find(const std::string& root, const std::vector<Request>& requests,
                        const std::atomic<bool>& cancel, std::atomic<int>& progress)
{
  if (!LocalRoot(root))
    throw std::runtime_error("Select the local Xbox Artwork Installer folder.");
  std::map<std::string, std::vector<Request>> wanted;
  size_t scanned = 0;
  std::map<std::string, std::string> titleIds;
  for (const auto& request : requests)
  {
    if (cancel)
      return {};
    auto [it, fresh] = titleIds.try_emplace(request.launcher);
    if (fresh)
      it->second = TitleId(request.launcher);
    const auto& id = it->second;
    progress = static_cast<int>(50 * ++scanned / requests.size());
    if (ValidId(id))
      wanted[id].push_back(request);
  }
  const auto path = root + indexName;
  struct __stat64 info{};
  if (CFile::Stat(path, &info) || info.st_size < 1 || info.st_size > 2 * MiB)
    throw std::runtime_error("Missing or oversized Artwork Info.txt. Check the installer folder.");
  std::unique_ptr<FILE, decltype(&fclose)> input(fopen(path.c_str(), "rb"), fclose);
  if (!input)
    throw std::runtime_error("Cannot open Artwork Info.txt.");
  std::map<std::string, std::set<std::string>> sources;
  char row[256];
  while (!cancel && fgets(row, sizeof(row), input.get()))
  {
    if (!strchr(row, '\n') && !feof(input.get()))
      throw std::runtime_error("Invalid row in Artwork Info.txt.");
    auto pair = ParseMatch(row);
    if (pair && wanted.count(pair->first))
    {
      auto& choices = sources[pair->first];
      if (choices.size() < 13)
        choices.insert(pair->second);
    }
  }
  if (ferror(input.get()))
    throw std::runtime_error("Failed to finish reading Artwork Info.txt.");

  std::vector<Match> result;
  size_t done = 0;
  for (const auto& [id, locations] : sources)
  {
    if (cancel)
      return {};
    progress = 50 + static_cast<int>(50 * ++done / sources.size());
    // Never split one ambiguous ID across batches or apply a shared homebrew ID automatically.
    if (locations.size() > 12)
      continue;
    for (const auto& request : wanted.at(id))
    {
      if (result.size() + locations.size() > 64)
        return result;
      for (const auto& location : locations)
      {
        if (cancel)
          return {};
        const std::string file = root + "\\system\\scripts\\Artwork\\" + location +
                                 (request.cover ? "\\_resources.zip" : "\\_video.zip");
        if (file.size() > 250)
          continue;
        zip::Reader archive;
        if (!Open(file, archive))
          continue;
        if (const auto entry = Member(archive, request.cover))
          result.push_back({request.index, file, entry->path, location,
                            static_cast<unsigned>(entry->size), entry->checksum, request.cover,
                            locations.size() == 1 && !id.starts_with("ffff")});
      }
    }
  }
  return result;
}

std::string Import(const Match& match, const std::atomic<bool>& cancel)
{
  zip::Reader archive;
  if (!Open(match.archive, archive))
    throw std::runtime_error("Cannot reopen the local artwork archive.");
  auto entry = Member(archive, match.cover);
  if (!entry || entry->path != match.member || entry->size != match.bytes ||
      entry->checksum != match.checksum)
    throw std::runtime_error("Artwork changed. Run the scan again.");

  const auto folder = CSpecialProtocol::TranslatePath("special://profile/GameMedia/");
  if (!XFILE::CDirectory::Exists(folder) && !XFILE::CDirectory::Create(folder))
    throw std::runtime_error("Could not create the profile media cache.");
  auto free = StorageBudget::ForPath(folder);
  if (!free.Reserve(match.bytes) || !free.Reserve(MiB))
    throw std::runtime_error("Not enough space to copy artwork.");
  // Copy exactly one permitted member. The archive supplies no output path.
  const auto staged = URIUtils::AddFileToFolder(folder, "Import-" + std::to_string(GetTickCount()) + ".tmp");
  AtomicFile::Temporary cleanup{""};
  hash::SHA256Hash hashOfEntry;
  {
    Handle output{CreateFileA(staged.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (output.file == INVALID_HANDLE_VALUE)
      throw std::runtime_error("Could not create the temporary media file.");
    cleanup.path = staged;
    unsigned total = 0;
    const auto result = archive.ReadEntryInChunks(entry->path, [&](std::span<const std::byte> chunk) {
      if (cancel || chunk.size() > match.bytes - total)
        return false;
      DWORD written{};
      if (!WriteFile(output.file, chunk.data(), static_cast<DWORD>(chunk.size()), &written, nullptr) ||
          written != chunk.size())
        return false;
      total += written;
      hashOfEntry.AddBytes(chunk);
      return true;
    });
    if (cancel)
      return {};
    if (result != zip::Result::SUCCESS || total != match.bytes)
      throw std::runtime_error("The artwork copy failed. Check the local ZIP and available space.");
  }
  const auto digest = hashOfEntry.FinishDigest();
  hash::SHA256Digest actual{};
  if (hash::HashFileSHA256(staged.c_str(), &actual) != hash::Result::SUCCESS || actual != digest)
    throw std::runtime_error("Artwork failed verification after copying.");
  const auto path = URIUtils::AddFileToFolder(folder, "art-" + hash::FormatDigestHex(digest).substr(0, 32) +
      Disc::Fold(URIUtils::GetExtension(entry->path)));
  if (cancel)
    return {};
  if (CFile::Exists(path))
  {
    if (hash::HashFileSHA256(path.c_str(), &actual) != hash::Result::SUCCESS || actual != digest)
      throw std::runtime_error("The cached artwork differs. No files were replaced.");
  }
  else if (!MoveFileA(staged.c_str(), path.c_str()))
    throw std::runtime_error("Could not publish the verified media.");
  else
    cleanup.path.clear();
  return path;
}
} // namespace KODI::Xbox::InstallerMedia
