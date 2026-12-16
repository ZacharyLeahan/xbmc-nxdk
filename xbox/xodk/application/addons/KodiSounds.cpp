// SPDX-License-Identifier: GPL-2.0-or-later
#include "KodiSounds.h"

#include "../nativeports/NativePorts.h"
#include "AddonUI.h"
#include "AtomicFile.h"
#include "ServiceBroker.h"
#include "StagedTree.h"
#include "StorageBudget.h"
#include "addons/AddonManager.h"
#include "addons/IAddon.h"
#include "addons/AddonVersion.h"
#include "utils/URIUtils.h"
#include "addons/addoninfo/AddonType.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIAudioManager.h"
#include "guilib/GUIComponent.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/StringUtils.h"
#include "utils/Variant.h"

#include <algorithm>
#include <atomic>
#include <memory>
#include <stdexcept>
#include <windows.h>
#include <xodk/crypto/hash.hpp>
#include <xodk/runtime/files/zip.hpp>

namespace KODI::Xbox::KodiSounds
{
namespace
{
namespace hash = xodk::crypto::hash;
namespace zip = xodk::runtime::files::zip;
constexpr char title[] = "Kodi sound add-ons";
constexpr char selection[] = "omega-sounds.txt";

struct Member
{
  const char* path;
  const char* digest;
};
struct Pack
{
  const char *id, *name, *author, *version;
  size_t bytes;
  const char* digest;
  std::vector<Member> files;
};

// Original Omega packages from mirrors.kodi.tv/addons/omega. File content
// compared with xbmc/repo-resources at 5f51d055b71771ff010a2d147fed4b73445d0a4a.
// Only hashes ship in Kodi. No arbitrary package paths or executable extensions.
const Pack catalog[] = {
    {"resource.uisounds.bursting-bubbles", "Bursting Bubbles", "Team Kodi", "1.0.0", 30425,
     "75aa8941da311423b0bcd26a38a838e993e9126b5c62fc9630c793e483d73744",
     {
         {"addon.xml", "735f8cab9c78dda637338a0fe73eccdf7d65ebc383022a2b1db9d087a7636c80"},
         {"icon.png", "67b6f644ed2cde98e869ddb8ae653ae1121c49cb9beec0b0c5c18051c5bbec15"},
         {"resources/nav.wav", "df7cad111688dadb00469203dd7228df99e49e86ae7ba937e308d947cd9790f2"},
         {"resources/sounds.xml", "a451e609902c861b2edc5724a49f8f096ff44a5d49b8b7b5ef1aed831bf0083e"}
     }},
    {"resource.uisounds.nebula", "Nebula UI Sounds", "takoi / Tgx", "1.0.1", 68195,
     "c0831a9ca21f424f155fb3aba0850596d3149f77f1c2e443ae197ef0bd7a9b4e",
     {
         {"addon.xml", "65fbd2378400a50dd8c44dcd8969a08d6cc877855ba233dbee07fd7ea1e8a5af"},
         {"icon.png", "b20e374b0cf5a7f8b90869df8b4700dd7d5932e56226106190274d4caa43ce3b"},
         {"resources/back.wav", "72e6814b7d75bc6693adef2dc9392f3328bde0afd646e86200f90eba3c8fa97b"},
         {"resources/click.wav", "5ef3a263f7f3b98a7450778fb4557563bee1a969c9e1093b01f59d31d5f20826"},
         {"resources/cursor.wav", "403c49cb20056f28eef7d6df745712466bd3846eacdcf4f32b35ce106aeafdd1"},
         {"resources/photo.wav", "b8b95b906b100621f766e90a0a87b61561fec5d75a6a91dd629b3f1d9d987c29"},
         {"resources/sounds.xml", "45ae7c03a869dc965496cfc434896deefa74e3a6f325b38bd30d4e6b80ed5128"}
     }}
};

std::string Root(const Pack& pack, bool archived = false)
{
  return NativePorts::LocalPath(std::string(archived ? "special://home/SoundBackups/"
                                                     : "special://home/addons/") + pack.id);
}

std::string File(const std::string& root, std::string path)
{
  StringUtils::Replace(path, '/', '\\');
  return root + "\\" + path;
}

bool Matches(const std::string& root, const Pack& pack)
{
  if (root.empty())
    return false;
  for (const auto& file : pack.files)
  {
    hash::SHA256Digest digest{};
    if (hash::HashFileSHA256(File(root, file.path).c_str(), &digest) != hash::Result::SUCCESS ||
        hash::FormatDigestHex(digest) != file.digest)
      return false;
  }
  return true;
}

bool ExactFolder(const std::string& path, const Pack& pack, bool resources)
{
  WIN32_FIND_DATAA entry{};
  auto handle = FindFirstFileA(File(path, "*").c_str(), &entry);
  if (handle == INVALID_HANDLE_VALUE)
    return false;
  bool ok = true;
  do
  {
    const std::string name(entry.cFileName);
    if (name == "." || name == "..")
      continue;
    if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
      ok = !resources && name == "resources";
    else
    {
      const auto relative = resources ? "resources/" + name : name;
      ok = (!resources && name == "omega.sha") ||
           std::any_of(pack.files.begin(), pack.files.end(),
                       [&](const auto& file) { return relative == file.path; });
    }
  } while (ok && FindNextFileA(handle, &entry));
  FindClose(handle);
  return ok;
}

bool Owned(const std::string& dir, const Pack& pack)
{
  XFILE::CFile receipt;
  char bytes[64];
  return !dir.empty() && receipt.Open(File(dir, "omega.sha")) && receipt.GetLength() == 64 &&
         receipt.Read(bytes, sizeof(bytes)) == 64 && std::string(bytes, 64) == pack.digest &&
         Matches(dir, pack) && ExactFolder(dir, pack, false) &&
         ExactFolder(File(dir, "resources"), pack, true);
}

bool Registered(const Pack& pack, ADDON::OnlyEnabled enabled = ADDON::OnlyEnabled::CHOICE_YES)
{
  ADDON::AddonPtr sound;
  if (!CServiceBroker::GetAddonMgr().GetAddon(
          pack.id, sound, ADDON::AddonType::RESOURCE_UISOUNDS, enabled) ||
      sound->Version().asString() != pack.version)
    return false;
  auto path = NativePorts::LocalPath(sound->Path());
  URIUtils::RemoveSlashAtEnd(path);
  return !path.empty() && StringUtils::EqualsNoCase(path, Root(pack));
}

std::string LocalZip(const Pack& pack)
{
  return "SoundPackages/" + std::string(pack.id).substr(sizeof("resource.uisounds.") - 1) + ".zip";
}

std::string Chosen()
{
  try
  {
    return AddonUI::ReadProfile(selection, 64);
  }
  catch (const std::exception&)
  {
    return {};
  }
}

void EnsureParent(const std::string& dir)
{
  const auto parent = dir.substr(0, dir.rfind('\\'));
  if (!XFILE::CDirectory::Exists(parent) && !XFILE::CDirectory::Create(parent))
    throw std::runtime_error("Cannot create the sound add-on folder.");
}

bool Install(const Pack& pack, const std::string& dir, bool local)
{
  auto space = StorageBudget::ForPath(dir.substr(0, 3));
  if (!space.Reserve(pack.bytes) || !space.Reserve(2 * 1024 * 1024))
    throw std::runtime_error("Insufficient free space for the ZIP and sound files.");
  std::unique_ptr<StagedTree> pending;
  if (!AddonUI::Run(title, "Getting the verified Omega package…", [&](const auto& cancel, auto& percent) {
        const auto name = std::string(pack.id) + "-" + pack.version + ".zip";
        const auto url = std::string("https://ftp.halifax.rwth-aachen.de/xbmc/addons/omega/") +
                         pack.id + "/" + name;
        const auto bytes = local ? AddonUI::ReadProfile(LocalZip(pack), pack.bytes + 1)
                                 : AddonUI::Get(url, pack.bytes + 1);
        if (bytes.size() != pack.bytes || hash::FormatDigestHex(hash::HashBytesSHA256(bytes)) != pack.digest)
          throw std::runtime_error("Sound ZIP failed verification. Check the version and source.");
        if (cancel)
          return;
        percent = 40;
        auto stage = std::make_unique<StagedTree>(dir);
        const auto& root = stage->Path();
        const auto temp = File(root, "sounds.zip");
        if (!AtomicFile::WriteAtomic(temp, bytes))
          throw std::runtime_error("Could not save the sound archive.");
        {
          zip::Reader reader;
          if (zip::Reader::OpenFile(temp.c_str(), &reader) != zip::Result::SUCCESS)
            throw std::runtime_error("The sound archive is unreadable.");
          stage->Folder("resources");
          size_t done = 0;
          for (const auto& entry : pack.files)
          {
            if (cancel)
              return;
            if (reader.ExtractEntry(std::string(pack.id) + "/" + entry.path,
                                    File(root, entry.path).c_str()) != zip::Result::SUCCESS)
              throw std::runtime_error("Could not extract the verified sound files.");
            percent = 40 + static_cast<int>(50 * ++done / pack.files.size());
          }
        }
        if (!XFILE::CFile::Delete(temp) || !Matches(root, pack) ||
            !AtomicFile::WriteAtomic(File(root, "omega.sha"), pack.digest))
          throw std::runtime_error("Sound package readback failed.");
        pending = std::move(stage);
        percent = 100;
      }))
    return false;
  EnsureParent(dir);
  pending->Commit();
  return true;
}

void Sync(const Pack& pack, bool installed)
{
  auto& manager = CServiceBroker::GetAddonMgr();
  if (!manager.FindAddons() || manager.IsAddonInstalled(pack.id) != installed)
    throw std::runtime_error("The folder changed but Kodi could not refresh the add-on list. Restart Kodi.");
}

void Move(const Pack& pack, bool restore)
{
  const auto from = Root(pack, restore);
  const auto to = Root(pack, !restore);
  auto& manager = CServiceBroker::GetAddonMgr();
  if (!Owned(from, pack) || GetFileAttributesA(to.c_str()) != INVALID_FILE_ATTRIBUTES ||
      (restore && manager.IsAddonInstalled(pack.id)))
    throw std::runtime_error("The sound folders changed or are occupied. Nothing was replaced.");
  EnsureParent(to);
  if (!MoveFileA(from.c_str(), to.c_str()))
    throw std::runtime_error("Could not move the verified sound folder.");
  Sync(pack, restore);
}

void Preview(const Pack& pack, const std::string& dir)
{
  auto& audio = CServiceBroker::GetGUI()->GetAudioManager();
  bool canceled = false;
  if (!Owned(dir, pack) || !Registered(pack, ADDON::OnlyEnabled::CHOICE_NO))
    throw std::runtime_error("Check the installed version and location in My add-ons.");
  if (!Registered(pack) && !CServiceBroker::GetAddonMgr().EnableAddon(pack.id))
    throw std::runtime_error("Kodi could not enable this sound resource. Check My add-ons.");
  if (!Registered(pack) || !audio.PreviewResource(File(dir, "resources")))
    AddonUI::Notice(title, "Check the add-on is enabled in My add-ons and interface sounds are on.");
  else if (CGUIDialogYesNo::ShowAndGetInput(title,
               std::string("Use ") + pack.name + " in this profile? Try Left and Right. "
               "Your previous sounds return in 15 seconds.", canceled, "Revert", "Keep", 15000)
           && !canceled)
  {
    if (!Owned(dir, pack) || !AtomicFile::WriteAtomic(
            CSpecialProtocol::TranslatePath("special://profile/" + std::string(selection)), pack.id))
      AddonUI::Notice(title, "Could not verify the pack or save the selection.");
  }
  audio.Load();
}

void Manage(const Pack& pack)
{
  const auto dir = Root(pack);
  const auto backup = Root(pack, true);
  if (dir.empty() || backup.empty())
    throw std::runtime_error("Install Kodi on E, F or G to manage downloaded sounds.");
  const std::string name = std::string(pack.name) + " " + pack.version;
  const bool exists = GetFileAttributesA(dir.c_str()) != INVALID_FILE_ATTRIBUTES;
  const bool old = GetFileAttributesA(backup.c_str()) != INVALID_FILE_ATTRIBUTES;
  if (exists && !Owned(dir, pack))
    throw std::runtime_error("This folder is external or has changed. No files were replaced.");
  if (!exists)
  {
    if (CServiceBroker::GetAddonMgr().IsAddonInstalled(pack.id))
      throw std::runtime_error("This add-on is already registered. Check My add-ons.");
    if (old)
    {
      if (!CGUIDialogYesNo::ShowAndGetInput(name, "Restore the verified local backup for this Kodi installation?"))
        return;
      Move(pack, true);
    }
    else
    {
      const bool local = XFILE::CFile::Exists(
          CSpecialProtocol::TranslatePath("special://profile/" + LocalZip(pack)));
      const auto source = local ? LocalZip(pack) : "Kodi Omega mirror (RWTH Aachen)";
      if (!CGUIDialogYesNo::ShowAndGetInput(name, std::string(pack.author) +
             " · " + source + " · " + std::to_string(pack.bytes) +
             " bytes. Install this sound add-on for all profiles? Preview separately."))
        return;
      if (!Install(pack, dir, local))
        return;
      Sync(pack, true);
    }
  }
  if (!Owned(dir, pack))
    throw std::runtime_error("Cannot verify this sound pack.");

  const bool active = Chosen() == pack.id;
  const auto action = AddonUI::Choose(name, active ?
      std::vector<std::string>{"Disable in this profile", "About"} :
      std::vector<std::string>{"Enable in Kodi and preview", "About", "Remove and keep a backup"});
  if (action == 0 && active)
  {
    if (!XFILE::CFile::Delete(CSpecialProtocol::TranslatePath("special://profile/" + std::string(selection))))
      throw std::runtime_error("Could not clear the selection.");
    CServiceBroker::GetGUI()->GetAudioManager().Load();
  }
  else if (action == 0)
    Preview(pack, dir);
  else if (action == 1)
    AddonUI::Notice(name, std::string(pack.author) +
        " · Kodi Omega · data only. Verified against the ZIP and individual SHA-256 digests. "
        "The package does not specify a license.");
  else if (action == 2)
  {
    if (CServiceBroker::GetSettingsComponent()->GetSettings()->GetString(
            CSettings::SETTING_LOOKANDFEEL_SOUNDSKIN) == pack.id)
      throw std::runtime_error("Select another sound skin in Interface settings before removal.");
    if (CGUIDialogYesNo::ShowAndGetInput(title,
            "Remove this add-on for all profiles? Other profiles may revert to their default sounds. "
            "The folder stays on disk for restoration."))
      Move(pack, false);
  }
}
} // namespace

std::string SelectedDirectory()
{
  const auto id = Chosen();
  for (const auto& pack : catalog)
    if (id == pack.id)
    {
      const auto dir = Root(pack);
      if (Owned(dir, pack) && Registered(pack))
        return File(dir, "resources");
    }
  return {};
}

void Collect(std::vector<Resource>& items)
{
  const auto id = Chosen();
  for (const auto& pack : catalog)
  {
    const auto dir = Root(pack);
    const bool present = !dir.empty() && XFILE::CDirectory::Exists(dir);
    const bool installed = present && Owned(dir, pack);
    const bool enabled = installed && id == pack.id && Registered(pack);
    const bool archived = !present && XFILE::CDirectory::Exists(Root(pack, true));
    items.push_back({pack.id, std::string("Menu sounds · ") + pack.name,
                     enabled ? "Enabled" : installed ? "Installed" : present ? "External"
                             : archived ? "Restore" : "Download",
                     std::string(pack.author) + " · " + pack.version + " · " +
                         std::to_string(pack.bytes) + " bytes. Kodi interface sounds.",
                     "Kodi Omega · RWTH Aachen mirror. No license specified in addon.xml. "
                     "Installed for all profiles. Select sounds separately in each profile. "
                     "Offline ZIP in this profile: " + LocalZip(pack) +
                         ". ZIP and installed files checked with SHA-256.",
                     "DefaultMusicSongs.png", installed});
  }
}

bool Open(const std::string& id)
{
  for (const auto& pack : catalog)
  {
    if (id != pack.id)
      continue;
    try
    {
      Manage(pack);
    }
    catch (const std::exception& error)
    {
      AddonUI::Notice(title, error.what());
    }
    return true;
  }
  return false;
}
} // namespace KODI::Xbox::KodiSounds
