// SPDX-License-Identifier: GPL-2.0-or-later
#include "SaveBackups.h"
#include "StorageBudget.h"

#include "AddonUI.h"
#include "AtomicFile.h"
#include "ServiceBroker.h"
#include "StagedTree.h"
#include "XisoImage.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "platform/xbox/filesystem/XboxGameLibrary.h"
#include "profiles/ProfileManager.h"
#include "settings/SettingsComponent.h"
#include "utils/StringUtils.h"
#include "utils/Variant.h"

#include <algorithm>
#include <ctime>
#include <map>
#include <memory>
#include <stdexcept>
#include <windows.h>

#include <xodk/console/storage.hpp>
#include <xodk/crypto/hash.hpp>

namespace KODI::Xbox::Saves
{
namespace
{
namespace hash = xodk::crypto::hash;
constexpr char heading[] = "Save backups";
constexpr char base[] = "E:\\UDATA\\";
constexpr char vault[] = "E:\\KodiSaveBackups";

std::string Profile()
{
  const auto profile = CServiceBroker::GetSettingsComponent()->GetProfileManager();
  const auto key = xodk::console::storage::GetDriveTarget('Q') + "|" +
      CSpecialProtocol::TranslatePath("special://profile/") + "|" +
      std::to_string(profile->GetCurrentProfileId());
  return std::string(vault) + "\\" + hash::FormatDigestHex(
      hash::HashBytesSHA256(Disc::Fold(key))).substr(0, 24);
}

bool Title(const std::string& value)
{
  return value.size() == 8 && value.find_first_not_of("0123456789abcdefABCDEF") == value.npos;
}

struct Search
{
  HANDLE handle;
  ~Search() { if (handle != INVALID_HANDLE_VALUE) FindClose(handle); }
};

template<class Visit>
void Each(const std::string& path, Visit visit)
{
  WIN32_FIND_DATA data{};
  const auto mask = path + (path.back() == '\\' ? "*" : "\\*");
  Search search{FindFirstFileA(mask.c_str(), &data)};
  if (search.handle == INVALID_HANDLE_VALUE)
  {
    auto error = GetLastError();
    if (error == ERROR_FILE_NOT_FOUND && XFILE::CDirectory::Exists(path))
      return;
    throw std::runtime_error("Unable to read " + path + " (error " + std::to_string(error) + ").");
  }
  do
  {
    const std::string leaf = data.cFileName;
    if (leaf != "." && leaf != "..")
      visit(leaf, (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0);
  } while (FindNextFileA(search.handle, &data));
  if (GetLastError() != ERROR_NO_MORE_FILES)
    throw std::runtime_error("Cannot finish reading save data.");
}

std::vector<std::string> Folders(const std::string& path)
{
  std::vector<std::string> folders;
  if (XFILE::CDirectory::Exists(path))
    Each(path, [&](const auto& folder, bool dir) {
      if (dir && Disc::SafeName(folder))
        folders.push_back(folder);
      if (folders.size() > 4096)
        throw std::runtime_error("Too many folders. Archive older backups first.");
    });
  std::sort(folders.begin(), folders.end());
  return folders;
}

struct Slot
{
  std::string title, folder;
  std::string Parent() const { return base + title; }
  std::string Live() const { return Parent() + "\\" + folder; }
};

struct Record
{
  Slot slot;
  std::string checksum;
  std::string Encode() const
  {
    return "XboxSave1\n" + slot.title + "\n" + slot.folder + "\n" + checksum;
  }
};

Record Metadata(const std::string& path)
{
  XFILE::CFile info;
  if (!info.Open(path + "\\slot.txt") || info.GetLength() < 1 || info.GetLength() > 192)
    throw std::runtime_error("Could not read the selected snapshot.");
  std::string bytes(static_cast<size_t>(info.GetLength()), '\0');
  if (info.Read(bytes.data(), bytes.size()) != static_cast<ssize_t>(bytes.size()))
    throw std::runtime_error("Incomplete backup record.");
  const auto lines = StringUtils::Split(bytes, "\n");
  if (lines.size() != 4 || lines[0] != "XboxSave1" || !Title(lines[1]) ||
      !Disc::SafeName(lines[2]) || lines[3].size() != 64 ||
      lines[3].find_first_not_of("0123456789abcdef") != lines[3].npos)
    throw std::runtime_error("Invalid backup record.");
  return {{lines[1], lines[2]}, lines[3]};
}

struct Entry
{
  bool folder;
  uint64_t size;
  std::string digest;
};

struct Tree
{
  std::map<std::string, Entry> files;
  uint64_t bytes{0};

  void Read(const std::string& path, const std::atomic<bool>& cancel, std::string prefix = "",
            size_t depth = 0)
  {
    if (depth > 12)
      throw std::runtime_error("Too many nested folders.");
    Each(path, [&](const auto& leaf, bool folder) {
      if (cancel)
        throw std::runtime_error("Canceled.");
      if (!Disc::SafeName(leaf) || files.size() >= 2048 || path.size() + leaf.size() >= 249)
        throw std::runtime_error("The save has an unsupported name, depth or file count.");
      const auto full = path + "\\" + leaf;
      const auto relative = prefix + leaf;
      if (folder)
      {
        files.emplace(relative, Entry{true, 0, {}});
        Read(full, cancel, relative + "\\", depth + 1);
        return;
      }
      struct __stat64 st{};
      hash::SHA256Digest digest{};
      if (XFILE::CFile::Stat(full, &st) || st.st_size < 0 ||
          hash::HashFileSHA256(full.c_str(), &digest) != hash::Result::SUCCESS)
        throw std::runtime_error("Could not read every save file.");
      files.emplace(relative, Entry{false, static_cast<uint64_t>(st.st_size),
                                    hash::FormatDigestHex(digest)});
      bytes += st.st_size;
    });
  }

  std::string Digest(const Slot& slot) const
  {
    hash::SHA256Hash sha;
    auto add = [&](const std::string& value) {
      sha.AddBytes(std::as_bytes(std::span(value.data(), value.size())));
    };
    add(slot.title + "\n" + slot.folder + "\n");
    bool metadata = false;
    for (const auto& [path, item] : files)
    {
      metadata |= !item.folder && Disc::Fold(path) == "savemeta.xbx";
      add(path + "\n" + (item.folder ? "D" : item.digest) + "\n");
    }
    if (!metadata)
      throw std::runtime_error("No SaveMeta.xbx in this save.");
    return hash::FormatDigestHex(sha.FinishDigest());
  }

  void Copy(const std::string& from, StagedTree& staged, const std::string& prefix,
            const std::atomic<bool>& cancel, std::atomic<int>& progress, size_t index = 0, size_t total = 1) const
  {
    auto space = StorageBudget::ForPath("E:\\");
    if (!space.Reserve(bytes) || !space.Reserve(files.size() * 16384ULL + 1048576))
      throw std::runtime_error("Not enough space on E for a verified copy.");
    uint64_t done = 0;
    for (const auto& [path, item] : files)
    {
      if (cancel)
        throw std::runtime_error("Canceled.");
      if (item.folder)
      {
        staged.Folder(prefix + path);
        continue;
      }
      XFILE::CFile file;
      if (!file.Open(from + "\\" + path) || file.GetLength() != static_cast<int64_t>(item.size))
        throw std::runtime_error("The save changed during copying.");
      staged.Copy(prefix + path, item.size, [&](uint64_t, void* buffer, size_t count) {
        if (file.Read(buffer, count) != static_cast<ssize_t>(count))
          throw std::runtime_error("Could not read a save file.");
      }, cancel, [&](size_t count) {
        done += count;
        progress = static_cast<int>((100 * index + 90 * done / std::max<uint64_t>(1, bytes)) / total);
      });
    }
  }
};

std::string NewPath(const Slot& slot)
{
  const auto root = Profile();
  for (const auto& dir : {std::string(vault), root})
    if (!XFILE::CDirectory::Exists(dir) && !XFILE::CDirectory::Create(dir))
      throw std::runtime_error("Cannot create this profile's backup directory.");
  char date[24]{};
  auto now = time(nullptr);
  if (auto utc = gmtime(&now))
    strftime(date, sizeof(date), "%Y-%m-%d %H-%M-%S", utc);
  return root + "\\" + date + " " + slot.title + "-" + std::to_string(GetTickCount());
}

std::string DisplayName(const std::string& path, bool title, const std::string& fallback)
{
  const auto label = XboxSaveLabel(path, title);
  return label.empty() || label.size() > 100 || label.find_first_of("[]\r\n") != label.npos
             ? fallback : label;
}

void Backup()
{
  std::vector<std::pair<std::string, std::string>> games;
  if (!AddonUI::Run(heading, "Looking for Xbox save slots…", [&](const auto& cancel, auto&) {
        for (const auto& id : Folders(base))
        {
          if (cancel)
            return;
          if (!Title(id))
            continue;
          const auto folder = base + id;
          for (const auto& slot : Folders(folder))
          {
            if (XFILE::CFile::Exists(folder + "\\" + slot + "\\SaveMeta.xbx"))
            {
              games.emplace_back(DisplayName(folder, true, id), id);
              break;
            }
          }
        }
      }))
    return;
  if (games.empty())
  {
    AddonUI::Notice(heading, "No supported Xbox save slots found.");
    return;
  }
  std::sort(games.begin(), games.end(), [](const auto& left, const auto& right) {
    const int cmp = StringUtils::CompareNoCase(left.first, right.first);
    return cmp != 0 ? cmp < 0 : left.second < right.second;
  });
  std::vector<std::string> labels;
  for (const auto& [name, id] : games)
    labels.push_back(name == id ? id : name + " · " + id);
  const int chosen = AddonUI::Choose("Choose a game", labels);
  if (chosen < 0)
    return;
  Slot slot{games[chosen].second, ""};
  labels.clear();
  std::vector<std::string> slots;
  for (const auto& folder : Folders(slot.Parent()))
  {
    const auto path = slot.Parent() + "\\" + folder;
    if (XFILE::CFile::Exists(path + "\\SaveMeta.xbx"))
    {
      slots.emplace_back(folder);
      labels.push_back(DisplayName(path, false, folder) + " · " + folder);
    }
  }
  if (slots.empty())
    throw std::runtime_error("The game no longer has any available saves.");
  if (slots.size() > 1)
    labels.emplace_back("Back up all " + std::to_string(slots.size()) + " slots for this game");
  const int selected = AddonUI::Choose("Choose a save slot", labels);
  if (selected < 0)
    return;
  if (static_cast<size_t>(selected) < slots.size())
    slots = {slots[selected]};
  const bool batch = slots.size() > 1;
  if (!CGUIDialogYesNo::ShowAndGetInput(heading, batch ?
          "Copy " + std::to_string(slots.size()) + " slots for " + games[chosen].first +
          " to this profile? Active saves stay in place. Cancel keeps completed backups." :
          "Copy " + labels[selected] + " to this Kodi profile? The active Xbox save stays in place."))
    return;

  // Complete a single snapshot at a time. Memory use stays bounded by the
  // biggest slot. An interrupted batch never leaves a partly written payload.
  size_t completed = 0;
  const bool ok = AddonUI::Run(heading, "Copying and verifying saves…",
      [&](const auto& cancel, auto& percent) {
        for (const auto& name : slots)
        {
          if (cancel)
            return;
          slot.folder = name;
          const auto destination = NewPath(slot);
          Tree live;
          live.Read(slot.Live(), cancel);
          const Record record{slot, live.Digest(slot)};
          StagedTree pending(destination);
          pending.Folder("payload");
          live.Copy(slot.Live(), pending, "payload\\", cancel, percent, completed, slots.size());
          Tree check;
          check.Read(pending.Path() + "\\payload", cancel);
          if (check.Digest(slot) != record.checksum ||
              !AtomicFile::WriteAtomic(pending.Path() + "\\slot.txt", record.Encode()) ||
              Metadata(pending.Path()).Encode() != record.Encode())
            throw std::runtime_error("Backup verification failed.");
          if (cancel)
            return;
          pending.Commit();
          ++completed;
          percent = static_cast<int>(100 * completed / slots.size());
        }
      });
  if (batch)
    AddonUI::Notice(heading, std::to_string(completed) + " of " + std::to_string(slots.size()) +
        " backups verified and saved. Active Xbox saves are unchanged.");
  else if (ok || completed)
    AddonUI::Notice(heading, "Backup verified and saved in this profile.");
}

void CheckBackups()
{
  const auto profile = Profile();
  const auto folders = Folders(profile);
  if (folders.empty())
  {
    AddonUI::Notice(heading, "No backups in this profile.");
    return;
  }
  std::vector<std::string> failures;
  if (!AddonUI::Run(heading, "Checking this profile's backup files…",
      [&](const auto& cancel, auto& percent) {
        size_t checked = 0;
        for (const auto& folder : folders)
        {
          if (cancel)
            return;
          const auto path = profile + "\\" + folder;
          try
          {
            const auto record = Metadata(path);
            Tree snapshot;
            snapshot.Read(path + "\\payload", cancel);
            if (snapshot.Digest(record.slot) != record.checksum)
              failures.emplace_back("Changed · " + folder);
          }
          catch (const std::runtime_error&)
          {
            if (cancel)
              return;
            failures.emplace_back("Unreadable · " + folder);
          }
          percent = static_cast<int>(100 * ++checked / folders.size());
        }
      }))
    return;
  if (failures.empty())
    AddonUI::Notice(heading, "All backup checksums match in this profile. Checked " +
        std::to_string(folders.size()) + ". No changes made.");
  else
  {
    const auto selected = AddonUI::Choose(std::to_string(failures.size()) + " of " +
        std::to_string(folders.size()) + " failed · no changes made", failures);
    if (selected >= 0)
      AddonUI::Notice(heading, failures[selected] +
          ". Keep this folder for investigation. Check storage or back up the current Xbox slot again.");
  }
}

void Restore()
{
  const auto profile = Profile();
  auto folders = Folders(profile);
  folders.erase(std::remove_if(folders.begin(), folders.end(), [&](const auto& entry) {
    return !XFILE::CFile::Exists(profile + "\\" + entry + "\\payload\\SaveMeta.xbx");
  }), folders.end());
  std::reverse(folders.begin(), folders.end());
  if (folders.empty())
  {
    AddonUI::Notice(heading, "No backups in this profile.");
    return;
  }
  std::vector<std::string> labels;
  for (const auto& folder : folders)
  {
    const auto path = profile + "\\" + folder;
    try
    {
      const auto slot = Metadata(path).slot;
      const auto game = DisplayName(slot.Parent(), true, slot.title);
      const auto name = DisplayName(path + "\\payload", false, slot.folder);
      labels.emplace_back(game + " · " + name + " · " + folder.substr(0, 19) + " UTC");
    }
    catch (const std::exception&)
    {
      // One bad snapshot must not hide other recoverable backups.
      labels.emplace_back("Unreadable record · " + folder.substr(0, 19));
    }
  }
  const int selected = AddonUI::Choose("Choose a backup", labels);
  if (selected < 0)
    return;
  const auto path = profile + "\\" + folders[selected];
  const auto backup = Metadata(path);
  const auto& slot = backup.slot;
  const bool exists = XFILE::CDirectory::Exists(slot.Live());
  if (exists && !XFILE::CFile::Exists(slot.Live() + "\\SaveMeta.xbx"))
    throw std::runtime_error("Occupied by an unrecognized directory. Restore refused.");
  if (!CGUIDialogYesNo::ShowAndGetInput(heading,
          "Restore " + DisplayName(slot.Parent(), true, slot.title) + " to " + slot.Live() +
          "? This changes the Xbox save for every profile. " +
          (exists ? "The current slot will become a recovery backup." : "The current slot is empty.")))
    return;

  std::unique_ptr<StagedTree> staged;
  Record prior;
  if (!AddonUI::Run(heading, "Checking backup and preparing the save…", [&](const auto& cancel, auto& percent) {
        Tree snapshot;
        snapshot.Read(path + "\\payload", cancel);
        if (snapshot.Digest(slot) != backup.checksum)
          throw std::runtime_error("Backup checksum failed. The active save is unchanged.");
        auto pending = std::make_unique<StagedTree>(slot.Live());
        snapshot.Copy(path + "\\payload", *pending, "", cancel, percent);
        Tree check;
        check.Read(pending->Path(), cancel);
        if (check.Digest(slot) != backup.checksum)
          throw std::runtime_error("Restore verification failed.");
        if (exists)
        {
          Tree live;
          live.Read(slot.Live(), cancel);
          prior = {slot, live.Digest(slot)};
        }
        staged = std::move(pending);
      }))
    return;

  if (!XFILE::CDirectory::Exists(slot.Parent()) && !XFILE::CDirectory::Create(slot.Parent()))
    throw std::runtime_error("Cannot open the game's save folder.");
  std::string recovery;
  if (exists)
  {
    // Both paths are on E. Keep the old slot intact in the profile before
    // publishing its replacement. Never recursively delete a user's save.
    auto previous = NewPath(slot);
    StagedTree record(previous);
    if (!AtomicFile::WriteAtomic(record.Path() + "\\slot.txt", prior.Encode()) ||
        Metadata(record.Path()).Encode() != prior.Encode())
      throw std::runtime_error("Could not prepare the recovery backup.");
    record.Commit();
    recovery = previous + "\\payload";
    if (!MoveFileA(slot.Live().c_str(), recovery.c_str()))
      throw std::runtime_error("Cannot preserve the current slot. Restore stopped.");
  }
  try
  {
    staged->Commit();
  }
  catch (...)
  {
    if (exists && !MoveFileA(recovery.c_str(), slot.Live().c_str()))
      throw std::runtime_error("Restore interrupted. Your previous slot is in Restore from backup.");
    throw;
  }
  AddonUI::Notice(heading, exists ? "Verified and restored. The previous save is in your backups."
                                  : "Save verified and restored.");
}
} // namespace

void Browse()
{
  try
  {
    const auto choice = AddonUI::Choose(heading, {"Back up a save", "Restore from backup",
                                                   "Browse Xbox saves", "Check backups in this profile"});
    if (choice == 0)
      Backup();
    else if (choice == 1)
      Restore();
    else if (choice == 2)
      BrowseXboxGameSaves();
    else if (choice == 3)
      CheckBackups();
  }
  catch (const std::exception& error)
  {
    AddonUI::Notice(heading, error.what());
  }
}
} // namespace KODI::Xbox::Saves
