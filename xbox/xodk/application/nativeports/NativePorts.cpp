// SPDX-License-Identifier: GPL-2.0-or-later
#include "NativePorts.h"

#include "../addons/AddonUI.h"
#include "../addons/MediaPack.h"
#include "../addons/AtomicFile.h"
#include "../addons/StagedTree.h"
#include "../addons/StorageBudget.h"
#include "../ftp/ftp_server.hpp"
#include "../web/QRCode.h"
#include "../web/FanController.h"
#include "BundledCatalog.h"
#include "Catalog.h"
#include "SingleGameDisc.h"
#include "FileItem.h"
#include "ServiceBroker.h"
#include "URL.h"
#include "dialogs/GUIDialogFileBrowser.h"
#include "dialogs/GUIDialogProgress.h"
#include "dialogs/GUIDialogSelect.h"
#include "dialogs/GUIDialogTextViewer.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "messaging/helpers/DialogOKHelper.h"
#include "runtime/kernel/kernel.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "storage/MediaManager.h"
#include "utils/MemUtils.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"

#include "platform/xbox/XodkTitle.h"
#include "platform/xbox/filesystem/SnesLibrary.h"
#include "platform/xbox/filesystem/XboxGameLibrary.h"

#include <atomic>
#include <future>
#include <mutex>
#include <optional>

#include <nlohmann/json.hpp>
#include <windows.h>
#include <xodk/console/storage.hpp>
#include <xodk/network/tls.hpp>
#include <xodk/runtime/files/zip.hpp>

namespace KODI::Xbox::NativePorts
{
namespace
{
using XFILE::CFile;
using AtomicFile::Replace;
using AtomicFile::Temporary;
using AtomicFile::WriteAtomic;
namespace tls = xodk::network::tls;
namespace hash = xodk::crypto::hash;
using namespace std::chrono_literals;
using KODI::MESSAGING::HELPERS::ShowOKDialogText;

} // namespace

std::string LocalPath(const std::string& indexed)
{
  auto path = CSpecialProtocol::TranslatePath(indexed);
  if (URIUtils::IsProtocol(path, "file"))
  {
    CURL url(path);
    auto host = url.GetHostName();
    path = host.empty() ? url.GetFileName()
                        : host + (host.size() == 1 ? ":/" : "/") + url.GetFileName();
    if (path.size() > 3 && path[0] == '/' && path[2] == ':')
      path.erase(0, 1);
  }
  StringUtils::Replace(path, '/', '\\');
  if (path.size() < 4 || path.size() >= MAX_PATH || path[1] != ':' || path[2] != '\\' ||
      path.find_first_of("\r\n") != std::string::npos)
    return {};
  if (strchr("CcEeFfGg", path[0]))
    return path;
  // Q: and D: may refer to Kodi's install directory only during this title.
  auto device = xodk::console::storage::GetDriveTarget(path[0]);
  if (device.empty())
    return {};
  device = URIUtils::AddFileToFolder(device, path.substr(3));
  StringUtils::Replace(device, '/', '\\');
  for (char drive : {'C', 'E', 'F', 'G'})
  {
    auto root = xodk::console::storage::GetDriveTarget(drive);
    if (root.empty())
      continue;
    if (root.back() != '\\')
      root += '\\';
    if (StringUtils::StartsWithNoCase(device, root))
      return std::string(1, drive) + ":\\" + device.substr(root.size());
  }
  return {};
}

namespace
{
bool RomMatches(const Release& r, const std::string& path, bool fresh)
{
  struct __stat64 st{};
  if (path.empty() || !URIUtils::HasExtension(path, r.romExtension) || CFile::Stat(path, &st) ||
      st.st_size != r.romSize)
    return false;
  CFile input;
  uint8_t header[64];
  if (!input.Open(path) || input.Read(header, sizeof(header)) != sizeof(header) ||
      memcmp(header, "\x80\x37\x12\x40", 4) != 0 ||
      StringUtils::ToHexadecimal(std::string(reinterpret_cast<char*>(header + 16), 4)) !=
          r.cartridgeCrc)
    return false;
  const auto stamp = fmt::format("{}|{}|{}|{}", path, st.st_size, st.st_mtime, r.romSha1);
  const auto key = hash::FormatDigestHex(hash::HashBytesSHA256(stamp));
  const auto cache = "special://temp/port-" + key.substr(0, 32);
  char hit;
  CFile cached;
  if (!fresh && st.st_mtime && cached.Open(cache) && cached.Read(&hit, 1) == 1)
    return hit == '1';
  cached.Close();
  alignas(4) uint8_t state[116], digest[20];
  XcSHAInit(state);
  XcSHAUpdate(state, header, sizeof(header));
  std::vector<uint8_t> buffer(64 * 1024);
  int64_t total = sizeof(header);
  ssize_t n;
  while ((n = input.Read(buffer.data(), buffer.size())) > 0)
  {
    XcSHAUpdate(state, buffer.data(), n);
    total += n;
  }
  if (n < 0 || total != st.st_size)
    return false;
  XcSHAFinal(state, digest);
  const bool ok = StringUtils::ToHexadecimal(
                      std::string(reinterpret_cast<char*>(digest), sizeof(digest))) == r.romSha1;
  if (st.st_mtime && cached.OpenForWrite(cache, true))
    cached.Write(ok ? "1" : "0", 1);
  return ok;
}

constexpr size_t catalogLimit = 32 * 1024;
constexpr char catalogCache[] = "special://profile/native-releases.json";
constexpr char catalogUrl[] =
    "https://raw.githubusercontent.com/ZacharyLeahan/xbmc-nxdk/"
    "refs/heads/main/xbox/xodk/application/nativeports/releases.json";
struct Catalog
{
  int revision;
  std::vector<Release> games;
};
Catalog ParseCatalog(const std::string& body)
{
  const auto doc = nlohmann::json::parse(body);
  Catalog out{doc.at("revision").get<int>(), {}};
  if (doc.at("schema") != 1 || out.revision < 1)
    throw std::runtime_error("Unsupported game catalog.");
  for (auto r : catalogV1)
  {
    const auto& release = doc.at("releases").at(r.id);
    r.tag = release.at("tag").get<std::string>();
    r.asset = release.at("asset").get<std::string>();
    r.zipSha256 = release.at("sha256").get<std::string>();
    r.launcherSha256 = release.at("xbe_sha256").get<std::string>();
    auto size = release.at("bytes").get<int64_t>();
    auto safe = [](const std::string& value)
    {
      return !value.empty() && value.size() <= 128 && value.front() != '.' &&
             value.find_first_not_of(
                 "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-") ==
                 std::string::npos;
    };
    auto digest = [](const std::string& value)
    {
      return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == std::string::npos;
    };
    if (!safe(r.tag) || !safe(r.asset) || !digest(r.zipSha256) || !digest(r.launcherSha256) ||
        size <= 0 || size > 512 * 1024 * 1024)
      throw std::runtime_error("Invalid release in game catalog.");
    r.notes = release.value("notes", std::string{});
    if (r.packageRoot)
    {
      r.archiveRoot = release.value("archive_root", std::string(r.packageRoot));
      if (r.singleGameIso)
      {
        // This layout has a fixed folder name, including spaces and an ampersand.
        const auto offset = release.at("game_offset").get<int64_t>();
        const auto bytes = release.at("game_bytes").get<int64_t>();
        if (r.archiveRoot != r.packageRoot || !ValidGameExtent(offset, bytes))
          throw std::runtime_error("Invalid game image in catalog.");
        r.gameOffset = static_cast<unsigned>(offset);
        r.gameBytes = static_cast<unsigned>(bytes);
      }
      else if (!safe(r.archiveRoot) || r.archiveRoot.size() > 42)
        throw std::runtime_error("Invalid package directory in game catalog.");
    }
    r.zipSize = static_cast<unsigned>(size);
    out.games.push_back(std::move(r));
  }
  return out;
}
std::string ReadSmall(const std::string& path, size_t limit)
{
  CFile f;
  if (!f.Open(path) || f.GetLength() <= 0 || f.GetLength() > static_cast<int64_t>(limit))
    return {};
  std::string data(static_cast<size_t>(f.GetLength()), '\0');
  return f.Read(data.data(), data.size()) == static_cast<ssize_t>(data.size()) ? data
                                                                               : std::string{};
}
std::mutex catalogMutex;
std::string loadedFrom;
Catalog current;
Catalog Releases()
{
  std::lock_guard<std::mutex> guard(catalogMutex);
  auto path = CSpecialProtocol::TranslatePath(catalogCache);
  if (path != loadedFrom || current.games.empty())
  {
    current = ParseCatalog(bundledCatalog);
    auto stored = ReadSmall(path, catalogLimit);
    if (!stored.empty())
      try
      {
        auto cached = ParseCatalog(stored);
        if (cached.revision >= current.revision)
          current = std::move(cached);
      }
      catch (const std::exception&)
      { /* Fall back to the bundled catalog. */
      }
    loadedFrom = path;
  }
  return current;
}
// Keep an existing installation on its volume. For a first install prefer an
// expansion partition with room for both the verified archive and its files.
void SelectVolume(Release& r)
{
  if (!r.packageRoot)
    return;
  const auto suffix = r.installDir.substr(1);
  std::string best, archived;
  uint64_t most = 0;
  for (char letter : {'F', 'G', 'E'})
  {
    auto root = std::string(1, letter) + ":\\";
    auto folder = letter + suffix;
    if (CFile::Exists(folder + "\\active.sha"))
    {
      r.installDir = folder;
      return;
    }
    if (archived.empty() && CFile::Exists(folder + "-removed\\active.sha"))
      archived = folder;
    auto space = xodk::console::storage::GetDriveSpace(root.c_str());
    if (space && space->freeBytes > most)
    {
      best = folder;
      most = space->freeBytes;
    }
  }
  if (!archived.empty())
    r.installDir = archived;
  else if (!best.empty())
    r.installDir = best;
}
std::optional<Release> Selected(const CFileItem& tile)
{
  if (tile.HasProperty("native.title"))
    for (auto& r : Releases().games)
      if (r.title == tile.GetProperty("native.title").asString())
      {
        SelectVolume(r);
        return r;
      }
  return {};
}
std::string InstalledFile(const Release& r, const char* name)
{
  return URIUtils::AddFileToFolder(r.installDir, name);
}
bool LauncherMatches(const Release& r, const std::string& path)
{
  hash::SHA256Digest digest;
  return hash::HashFileSHA256(path.c_str(), &digest) == hash::Result::SUCCESS &&
         hash::FormatDigestHex(digest) == r.launcherSha256;
}
bool IsXbe(const std::string& path)
{
  CFile f;
  char magic[4];
  return f.Open(path) && f.GetLength() >= 0x178 && f.Read(magic, 4) == 4 &&
         !memcmp(magic, "XBEH", 4);
}
std::string ActiveHash(const Release& r)
{
  auto digest = ReadSmall(InstalledFile(r, "active.sha"), 64);
  return digest.size() == 64 && digest.find_first_not_of("0123456789abcdef") == std::string::npos
             ? digest
             : "";
}

Release Archived(const Release& r)
{
  Release copy = r;
  copy.installDir += "-removed";
  return copy;
}

bool Disabled(const Release& r)
{
  return r.packageRoot && ReadSmall(InstalledFile(r, "disabled.txt"), 64) == r.id;
}

bool Removed(const Release& r)
{
  return r.packageRoot && ActiveHash(r).empty() && !ActiveHash(Archived(r)).empty();
}

std::string VersionFolder(const Release& r, const std::string& digest)
{
  return InstalledFile(r, ("v-" + digest.substr(0, 32)).c_str());
}
std::string ManagedLauncher(const Release& r, const std::string& digest)
{
  if (!r.packageRoot)
    return InstalledFile(r, r.launcher);
  if (digest.empty())
    return {};
  return VersionFolder(r, digest) + "\\" + r.packageRoot + "\\" + r.launcher;
}
std::string Playable(const Release& r, const CFileItem& tile)
{
  auto managed = ManagedLauncher(r, r.packageRoot ? ActiveHash(r) : "");
  if (!managed.empty() && IsXbe(managed))
    return managed;
  const auto external = tile.GetProperty("native.external").asString();
  return !external.empty() && IsXbe(external) ? external : std::string{};
}
bool Compatible(const Release& r)
{
  if (!r.minimumMiB)
    return true;
  KODI::MEMORY::MemoryStatus memory{};
  KODI::MEMORY::GetMemoryStatus(&memory);
  return memory.totalPhys >= r.minimumMiB * 1024ull * 1024;
}
bool NeedsUpdate(const Release& r, const CFileItem& tile)
{
  auto active = ActiveHash(r);
  if (!active.empty())
    return active != r.zipSha256;
  return !r.packageRoot && IsXbe(InstalledFile(r, r.launcher)) &&
         !LauncherMatches(r, InstalledFile(r, r.launcher));
}
// Neverball stores settings and player progress beside its shipped data. Copy
// these into the new slot before changing the active receipt.
void CarryPlayerFiles(const Release& r, const std::string& previous, const std::string& next)
{
  if (previous.empty() || (r.userFiles.empty() && r.userDirectories.empty()))
    return;
  const auto source = URIUtils::AddFileToFolder(URIUtils::GetDirectory(previous), r.dataFolder);
  const auto target = URIUtils::AddFileToFolder(next, r.dataFolder);
  auto copy = [&](const std::string& relative)
  {
    const auto from = URIUtils::AddFileToFolder(source, relative);
    const auto to = URIUtils::AddFileToFolder(target, relative);
    if (!CFile::Copy(from, to))
      throw std::runtime_error("Could not carry your game data into the update.");
  };
  for (const auto& file : r.userFiles)
    if (CFile::Exists(URIUtils::AddFileToFolder(source, file)))
      copy(file);
  for (const auto& directory : r.userDirectories)
  {
    const auto from = URIUtils::AddFileToFolder(source, directory);
    if (!XFILE::CDirectory::Exists(from))
      continue;
    CFileItemList files;
    const auto to = URIUtils::AddFileToFolder(target, directory);
    if (!XFILE::CDirectory::GetDirectory(from, files, "", XFILE::DIR_FLAG_NO_FILE_DIRS) ||
        (!XFILE::CDirectory::Exists(to) && !XFILE::CDirectory::Create(to)))
      throw std::runtime_error("Could not read or prepare your game data.");
    for (const auto& file : files)
      if (!file->m_bIsFolder)
        copy(URIUtils::AddFileToFolder(directory, URIUtils::GetFileName(file->GetPath())));
  }
}
// A slot is eligible for rollback only after a verified installation. Keep the
// old version's files untouched. The receipt is switched last on the same volume.
void ActivateSlot(const Release& r)
{
  const auto currentHash = ActiveHash(r);
  const auto folder = VersionFolder(r, r.zipSha256);
  if (!WriteAtomic(folder + "\\launcher.sha", r.launcherSha256) ||
      !WriteAtomic(folder + "\\release.txt", r.tag))
    throw std::runtime_error("Could not record the verified game version.");
  if (!currentHash.empty() && currentHash != r.zipSha256 &&
      !WriteAtomic(InstalledFile(r, "previous.sha"), currentHash))
    throw std::runtime_error("Could not record the previous version.");
  if (!WriteAtomic(InstalledFile(r, "active.sha"), r.zipSha256))
    throw std::runtime_error("Could not activate the verified game.");
  ClearGameCollectionSnapshot();
}

std::optional<Release> RecordedVersion(const Release& r, const std::string& digest)
{
  if (digest.size() != 64 || digest.find_first_not_of("0123456789abcdef") != std::string::npos)
    return {};
  auto previous = r;
  previous.zipSha256 = digest;
  const auto folder = VersionFolder(r, digest);
  previous.launcherSha256 = ReadSmall(folder + "\\launcher.sha", 64);
  previous.tag = ReadSmall(folder + "\\release.txt", 128);
  if (ReadSmall(folder + "\\verified.sha", 64) != digest)
    return {};
  // Legacy slots had only the archive receipt. Accept those if the executable
  // can be pinned to the built-in catalog, never by trusting a new local hash.
  if (previous.launcherSha256.empty() && previous.tag.empty())
  {
    for (const auto& bundled : ParseCatalog(bundledCatalog).games)
      if (std::string_view(bundled.id) == r.id && bundled.zipSha256 == digest)
      {
        previous.tag = bundled.tag;
        previous.launcherSha256 = bundled.launcherSha256;
        break;
      }
  }
  if (previous.launcherSha256.size() != 64 ||
      previous.launcherSha256.find_first_not_of("0123456789abcdef") != std::string::npos ||
      previous.tag.empty() || previous.tag.find_first_not_of(
          "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-") != std::string::npos)
    return {};
  if (r.zipSha256 == digest && (previous.launcherSha256 != r.launcherSha256 || previous.tag != r.tag))
    return {};
  return previous;
}

// A removal is reversible and stays on the same FATX volume. A save may be
// stored inside a program's own directory. Never recursively delete a slot.
void MoveInstallation(const Release& r, bool restoring)
{
  const auto source = restoring ? Archived(r) : r;
  const auto destination = restoring ? r : Archived(r);
  const auto release = RecordedVersion(source, ActiveHash(source));
  if (!release || !LauncherMatches(*release, ManagedLauncher(*release, release->zipSha256)))
    throw std::runtime_error("The package cannot be verified. Its files were left in place.");
  if (XFILE::CDirectory::Exists(destination.installDir) || CFile::Exists(destination.installDir))
    throw std::runtime_error("Another folder is in the way. No files were replaced.");
  if (!CGUIDialogYesNo::ShowAndGetInput(r.title, restoring ?
          "Restore the game and its previous settings from the local backup?" :
          "Remove from installed games? The whole folder moves to " + destination.installDir +
          " for recovery. This keeps your saves and does not free space."))
    return;

  if (ActiveHash(source) != release->zipSha256 ||
      !MoveFileA(source.installDir.c_str(), destination.installDir.c_str()))
    throw std::runtime_error("Could not move the game. Check the installation and try again.");
  ClearGameCollectionSnapshot();
  ShowOKDialogText(r.title, restoring ?
      (Disabled(destination) ? "Restored. Choose Enable to return it to Play." : "Game restored.") :
      "Removed. To restore the backup, choose this title in Get games.");
}

std::string PackageFile(const Release& r)
{
  // Only compiled recipe IDs become file names. Several upstream asset names
  // are too long for FATX, and archive paths must never select a destination.
  return fmt::format("GamePackages/{}.zip", r.id);
}

std::string PackageDetails(const Release& r)
{
  return fmt::format("https://github.com/{}/releases/tag/{}\n{} bytes\n\n"
                     "For offline installation, copy {} into this profile as {}. "
                     "Reopen the game and select Verify and install local ZIP.\n"
                     "SHA-256  {}\n\n{}",
                     r.repository, r.tag, r.zipSize, r.asset, PackageFile(r), r.zipSha256, r.notes);
}

bool StageOffline(const Release& r, StagedTree& scratch)
{
  const auto source = CSpecialProtocol::TranslatePath("special://profile/" + PackageFile(r));
  std::string digest;
  const bool ok = AddonUI::Run(r.title, "Checking local package…", [&](const auto& cancel, auto& percent) {
    CFile input;
    if (!input.Open(source) || input.GetLength() != r.zipSize)
      throw std::runtime_error("Wrong package size. Copy the original ZIP for this version.");
    uint64_t total = 0;
    digest = scratch.Copy("release.zip", r.zipSize,
        [&](uint64_t, void* data, size_t size) {
          if (input.Read(data, size) != static_cast<ssize_t>(size))
            throw std::runtime_error("Could not read the local package.");
        }, cancel, [&](size_t count) {
          total += count;
          percent = static_cast<int>(total * 100 / r.zipSize);
        });
  });
  // Unwind the scratch directory before showing a checksum error. A large
  // rejected ZIP should not occupy space while the message waits for input.
  if (ok && digest != r.zipSha256)
    throw std::runtime_error("The ZIP does not match the catalog SHA-256. Nothing was installed.");
  return ok;
}

bool Download(const Release& r, const std::string& path)
{
  const auto url =
      fmt::format("https://github.com/{}/releases/download/{}/{}", r.repository, r.tag, r.asset);
  std::atomic<bool> cancel{false};
  std::atomic<unsigned> percent{0};
  auto worker = std::async(
      std::launch::async,
      [&]
      {
        tls::CertificateAuthorities ca;
        auto result = tls::LoadCertificateAuthorities(ca, "Q:\\ca_bundle.pem");
        if (result == tls::Result::FILE_UNREADABLE)
          result = tls::LoadCertificateAuthorities(ca, tls::DISC_CA_BUNDLE_PATH);
        if (result != tls::Result::SUCCESS)
          return result;
        tls::ClientSettings settings;
        settings.authorities = &ca;
        settings.timeout = 15s;
        hash::SHA256Digest expected;
        if (!hash::ParseDigestHex(r.zipSha256, &expected))
          return tls::Result::CHECKSUM_MISMATCH;
        tls::DownloadSettings download{};
        download.expectedSHA256 = &expected;
        download.reportProgress = [&](uint64_t count, uint64_t)
        {
          percent = static_cast<unsigned>(count * 100 / r.zipSize);
          return !cancel && count <= r.zipSize;
        };
        return tls::DownloadFileOverHttps(url.c_str(), settings, download, path.c_str());
      });
  auto* progress = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogProgress>(
      WINDOW_DIALOG_PROGRESS);
  if (progress)
  {
    progress->SetHeading(r.title);
    progress->ShowProgressBar(true);
    progress->SetText("Downloading and verifying the release");
    progress->SetCanCancel(true);
    progress->Open();
  }
  while (worker.wait_for(16ms) != std::future_status::ready)
    if (progress)
    {
      progress->SetPercentage(percent);
      progress->Progress();
      if (progress->IsCanceled())
        cancel = true;
    }
  if (progress)
  {
    if (progress->IsCanceled())
      cancel = true;
    progress->Close();
  }
  auto result = worker.get();
  if (cancel)
    return false;
  if (result != tls::Result::SUCCESS)
    throw std::runtime_error(tls::DescribeResult(result));
  return true;
}

// Repair is limited to a known, active release. Never replace a game folder,
// saves, a manually installed game or an unknown executable in another slot.
std::string LauncherState(const std::string& file)
{
  hash::SHA256Digest digest;
  if (!CFile::Exists(file))
    return "missing";
  if (hash::HashFileSHA256(file.c_str(), &digest) != hash::Result::SUCCESS)
    throw std::runtime_error("Cannot read the installed launcher.");
  return hash::FormatDigestHex(digest);
}

bool RepairLauncher(const Release& r, StagedTree& scratch, const std::string& verified,
                    const std::string& original)
{
  const auto file = ManagedLauncher(r, r.zipSha256);
  const auto backup = VersionFolder(r, r.zipSha256) + "\\launcher.backup";
  auto unchanged = [&] {
    return ActiveHash(r) == r.zipSha256 && RecordedVersion(r, r.zipSha256) &&
           LauncherState(file) == original;
  };
  if (!unchanged())
    throw std::runtime_error("The installation changed. Verify the launcher again.");
  if (original == "missing")
  {
    if (!MoveFileA(verified.c_str(), file.c_str()))
      throw std::runtime_error("Cannot restore the missing launcher. Check the game folder.");
  }
  else
  {
    if (GetFileAttributesA(backup.c_str()) != INVALID_FILE_ATTRIBUTES)
      throw std::runtime_error("A launcher.backup already exists. Keep a copy and move it before repairing again.");
    std::string copied;
    if (!AddonUI::Run(r.title, "Saving the damaged launcher…", [&](const auto& cancel, auto& percent) {
          CFile input;
          if (!input.Open(file) || input.GetLength() < 0 || input.GetLength() > 512LL * 1024 * 1024)
            throw std::runtime_error("Cannot back up the installed launcher.");
          const uint64_t size = input.GetLength();
          auto budget = StorageBudget::ForPath(r.installDir);
          if (!budget.Reserve(size) || !budget.Reserve(1024 * 1024))
            throw std::runtime_error("Not enough free space for a recovery copy.");
          uint64_t done = 0;
          copied = scratch.Copy("recovery.bin", size, [&](uint64_t, void* bytes, size_t count) {
            if (input.Read(bytes, count) != static_cast<ssize_t>(count))
              throw std::runtime_error("Could not read the installed launcher.");
          }, cancel, [&](size_t count) {
            done += count;
            if (size)
              percent = static_cast<int>(100 * done / size);
          });
        }))
      return false;
    if (copied != original || !unchanged() ||
        !MoveFileA((scratch.Path() + "\\recovery.bin").c_str(), backup.c_str()))
      throw std::runtime_error("Could not preserve the original launcher. Repair canceled.");
    if (!Replace(verified, file))
      throw std::runtime_error("Could not replace the launcher. The backup was kept.");
  }
  ClearGameCollectionSnapshot();
  return true;
}

bool Install(const Release& r, const std::string& previous, bool offline = false,
             const std::string& repair = {})
{
  const auto original = ActiveHash(r);
  auto downloadSpace = StorageBudget::ForPath(r.installDir.substr(0, 3));
  if (!downloadSpace.Reserve(r.zipSize) || !downloadSpace.Reserve(1024 * 1024))
    throw std::runtime_error(fmt::format("There is too little free space on {} for the package.",
                                         r.installDir.substr(0, 2)));
  if (!XFILE::CDirectory::Create(r.installDir) && !XFILE::CDirectory::Exists(r.installDir))
    throw std::runtime_error("Could not create the native port folder.");
  // Both scratch paths belong exclusively to this operation. Leave files
  // from older versions and unrelated user folders alone.
  StagedTree scratch(InstalledFile(r, "transfer"));
  Temporary zip{scratch.Path() + "\\release.zip"}, staged{scratch.Path() + "\\launcher.tmp"};
  if (!(offline ? StageOffline(r, scratch) : Download(r, zip.path)))
    return false;
  if (ActiveHash(r) != original)
    throw std::runtime_error("The installation changed. Reopen the game and try again.");
  struct __stat64 st{};
  namespace archive = xodk::runtime::files::zip;
  archive::Reader reader;
  if (CFile::Stat(zip.path, &st) || st.st_size != r.zipSize ||
      archive::Reader::OpenFile(zip.path.c_str(), &reader) != archive::Result::SUCCESS)
    throw std::runtime_error("The verified download could not be opened as a ZIP.");
  const auto& entries = reader.ListEntries();
  if (r.packageRoot)
  {
    const std::string root = r.archiveRoot + "/";
    auto budget = StorageBudget::ForPath(r.installDir);
    if (!budget.Reserve(1024 * 1024) || (r.gameBytes && !budget.Reserve(r.gameBytes)))
      throw std::runtime_error("There is too little free space to stage the game.");
    for (const auto& entry : entries)
      if (!budget.Reserve(entry.size))
        throw std::runtime_error("There is too little free space to unpack the game.");
    bool executable = false, assets = false;
    bool poster = false, thumbnail = false;
    for (const auto& entry : entries)
      if (entry.path == root + r.launcher && !entry.isFolder)
        executable = true;
      else if (r.singleGameIso && entry.path == root + r.singleGameIso && !entry.isFolder &&
               entry.size >= uint64_t(r.gameOffset) + r.gameBytes && !assets)
        assets = true;
      else if (r.singleGameIso && entry.path == root + "README.txt" && !entry.isFolder)
        continue;
      else if (r.dataFolder && StringUtils::StartsWith(entry.path, root + r.dataFolder + "/"))
      {
        assets |= !entry.isFolder;
        if (r.bundledPoster && !entry.isFolder && entry.size)
        {
          const auto art = root + r.dataFolder + "/artwork/";
          poster |= entry.path == art + "poster.jpg";
          thumbnail |= entry.path == art + "poster_small.jpg";
        }
      }
      else if (r.includesDocumentation && (StringUtils::StartsWith(entry.path, root + "licenses/") ||
                                StringUtils::StartsWith(entry.path, root + "docs/") ||
                                entry.path == root + "README.md" || entry.path == root + "INSTALL.txt"))
        continue;
      else if (!(entry.isFolder && entry.path == root))
        throw std::runtime_error("Unexpected file in the game package.");
    if (!executable || !assets || (r.bundledPoster && (!poster || !thumbnail)))
      throw std::runtime_error("Game package is incomplete.");
    const auto version = VersionFolder(r, r.zipSha256);
    if (repair.empty() && XFILE::CDirectory::Exists(version))
    {
      if (!LauncherMatches(r, ManagedLauncher(r, r.zipSha256)) ||
          ReadSmall(version + "\\verified.sha", 64) != r.zipSha256)
        throw std::runtime_error("An existing game folder could not be verified. The active "
                                 "installation has been preserved.");
      // A rolled-back slot may already have newer progress of its own.
      // Reactivation must not overwrite that profile with the older one.
      ActivateSlot(r);
      return true;
    }

    std::atomic<bool> cancel{false};
    std::atomic<unsigned> percent{0};
    auto* progress = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogProgress>(
        WINDOW_DIALOG_PROGRESS);
    StagedTree stage(version);
    const auto& folder = stage.Path();
    auto extracting =
        std::async(std::launch::async,
                   [&]
                   {
                     archive::ExtractReport report;
                     return reader.ExtractAll(
                         folder.c_str(), &report,
                         [&](const archive::Progress& p)
                         {
                           percent = p.bytesTotal
                                         ? static_cast<unsigned>(100 * p.bytesDone / p.bytesTotal)
                                         : 0;
                           return !cancel;
                         });
                   });
    if (progress)
    {
      progress->SetHeading(r.title);
      progress->SetCanCancel(true);
      progress->ShowProgressBar(true);
      progress->SetText("Installing game files");
      progress->SetPercentage(0);
      progress->Open();
    }
    while (extracting.wait_for(16ms) != std::future_status::ready)
      if (progress)
      {
        progress->SetPercentage(percent);
        progress->Progress();
        if (progress->IsCanceled())
          cancel = true;
      }
    if (progress)
    {
      if (progress->IsCanceled())
        cancel = true;
      progress->Close();
    }
    auto result = extracting.get();
    if (!cancel && result == archive::Result::SUCCESS && r.archiveRoot != r.packageRoot &&
        !MoveFileA((folder + "\\" + r.archiveRoot).c_str(), (folder + "\\" + r.packageRoot).c_str()))
      throw std::runtime_error("Could not prepare the verified game folder.");
    const auto gameDir = folder + "\\" + r.packageRoot + "\\";
    const auto launcher = gameDir + r.launcher;
    if (cancel || result != archive::Result::SUCCESS ||
        (r.singleGameIso && !ExtractSingleGame(gameDir + r.singleGameIso, launcher,
                                              r.gameOffset, r.gameBytes)) ||
        !LauncherMatches(r, launcher))
    {
      if (cancel)
        return false;
      throw std::runtime_error(result == archive::Result::SUCCESS
                                   ? "Game executable failed verification."
                                   : archive::DescribeResult(result));
    }
    if (ActiveHash(r) != original)
      throw std::runtime_error("The installation changed. No game files were replaced.");
    if (!repair.empty())
      return RepairLauncher(r, scratch, launcher, repair);
    CarryPlayerFiles(r, previous, URIUtils::AddFileToFolder(folder, r.packageRoot));
    if (!WriteAtomic(folder + "\\verified.sha", r.zipSha256))
      throw std::runtime_error("Could not finish the verified installation.");
    stage.Commit();
    ActivateSlot(r);
    return true;
  }
  if (entries.size() != 1 || entries.front().isFolder || entries.front().path != r.launcher)
    throw std::runtime_error("The ZIP must contain only the catalog launcher.");
  auto extraction = reader.ExtractEntry(r.launcher, staged.path.c_str());
  if (extraction != archive::Result::SUCCESS)
    throw std::runtime_error(archive::DescribeResult(extraction));
  if (!LauncherMatches(r, staged.path))
    throw std::runtime_error("The extracted launcher failed verification.");
  if (!Replace(staged.path, InstalledFile(r, r.launcher)))
    throw std::runtime_error("Could not move the verified launcher into place.");
  if (!WriteAtomic(InstalledFile(r, "active.sha"), r.zipSha256))
    throw std::runtime_error("Launcher installed but version could not be recorded.");
  return true;
}
} // namespace

void Discover(CFileItem& tile, const CFileItem& rom, const std::string& platform)
{
  for (const auto& r : catalogV1)
  {
    if (!r.romSha1 || platform != r.platform || tile.HasProperty("native.available"))
      continue;
    bool match = RomMatches(r, LocalPath(rom.GetPath()), false);
    auto title = StringUtils::ToLower(rom.GetLabel());
    const auto base =
        StringUtils::ToLower(std::string(r.title).substr(0, std::string(r.title).find(" (")));
    if (match || title == base || StringUtils::StartsWith(title, base + " (") ||
        StringUtils::EqualsNoCase(rom.GetProperty("n64.crc").asString(), r.cartridgeCrc))
    {
      tile.SetProperty("native.title", r.title);
      tile.SetProperty("native.rom", rom.GetPath());
      tile.SetProperty("native.secondary", "Port requirements");
      tile.SetProperty("native.versionlabel", r.versionLabel);
      if (match)
      {
        tile.SetProperty("native.available", true);
        RefreshStatus(tile);
      }
    }
  }
}

void RefreshStatus(CFileItem& tile)
{
  auto r = Selected(tile);
  if (!r || (r->romSha1 && !tile.HasProperty("native.available")))
    return;
  auto playable = Playable(*r, tile);
  if (r->packageRoot && r->description)
    tile.SetProperty("native.description", r->description);
  if (r->bundledPoster)
  {
    std::string small = r->bundledPoster;
    std::string full = small;
    if (!playable.empty())
    {
      const auto art = URIUtils::AddFileToFolder(URIUtils::GetDirectory(playable),
                                                  r->dataFolder, "artwork");
      const auto thumb = URIUtils::AddFileToFolder(art, "poster_small.jpg");
      const auto poster = URIUtils::AddFileToFolder(art, "poster.jpg");
      if (CFile::Exists(thumb))
        small = thumb;
      full = CFile::Exists(poster) ? poster : small;
    }
    tile.SetArt("icon", small);
    tile.SetArt("thumb", small);
    tile.SetArt("poster", full);
    tile.SetArt("boxfront", full);
  }
  else if (r->packageRoot && !tile.HasArt("poster") && !tile.HasArt("thumb"))
  {
    // Managed ports have a virtual path. Reuse an already downloaded exact
    // catalog match without a network request or a version-specific path.
    for (const auto& entry : MediaPack::StarterCovers())
    {
      if (entry.platform != r->platform || entry.title != r->title)
        continue;
      const auto cover = MediaPack::CachePath(entry);
      if (CFile::Exists(cover))
        for (const auto* key : {"icon", "thumb", "poster", "boxfront"})
          tile.SetArt(key, cover);
      break;
    }
  }
  std::string badge, availability;
  if (playable.empty())
  {
    badge = r->romSha1 ? "Xbox port available" : "Available to install";
    availability = "Available to install";
  }
  else if (NeedsUpdate(*r, tile))
    badge = availability = "Update available";
  else if (r->companion && !IsXbe(InstalledFile(*r, r->companion)))
    badge = availability = "Game build required";
  else
    availability = "Installed";
  if (r->romSha1)
  {
    const bool ready =
        !playable.empty() && (!r->companion || IsXbe(InstalledFile(*r, r->companion)));
    tile.SetProperty("native.ready", ready);
    tile.SetProperty("native.secondary", ready ? "Change version" : "Set up port");
  }
  else
  {
    tile.SetProperty("native.primary", playable.empty() ? "Install and play" : "Play");
    if (availability == "Update available" && Compatible(*r))
      tile.SetProperty("native.secondary", "Update");
    else
      tile.ClearProperty("native.secondary");
  }
  if (tile.GetProperty("native.discovery").asBoolean())
  {
    if (badge.empty()) badge = availability;
    tile.SetSpecialSort(availability == "Installed" || !Compatible(*r) ? SortSpecialOnBottom : SortSpecialNone);
  }
  if (!Compatible(*r))
  {
    badge = fmt::format("Requires {} MB Xbox", r->minimumMiB);
    tile.SetProperty("native.primary", "Requirements");
  }
  tile.SetProperty("native.unmanaged",
                   r->packageRoot && !playable.empty() && ActiveHash(*r).empty());
  tile.SetProperty("native.availability", availability);
  tile.SetProperty("native.catalogonly", r->packageRoot && playable.empty());
  tile.SetProperty("native.badge", badge);
  tile.SetLabel2(badge);
}

std::string LibraryContext()
{
  auto catalog = Releases();
  std::string context = "|" + std::to_string(catalog.revision);
  for (auto& release : catalog.games)
  {
    SelectVolume(release);
    for (const auto* file : {"active.sha", "disabled.txt", release.launcher, release.companion})
    {
      struct __stat64 state{};
      if (file && CFile::Stat(InstalledFile(release, file), &state) == 0)
        context += fmt::format("|{}:{}:{}:{}", release.installDir, file, state.st_size, state.st_mtime);
    }
  }
  return context;
}

bool CouldBeStandalone(const CFileItem& item)
{
  for (const auto& r : Releases().games)
    if (r.packageRoot && (StringUtils::EqualsNoCase(item.GetLabel(), r.title) ||
                          StringUtils::EqualsNoCase(item.GetLabel(), r.packageRoot))) return true;
  return false;
}

void AddStandalone(CFileItemList& rows, const CFileItemList& installed, bool managing)
{
  for (auto& r : Releases().games)
  {
    if (!r.packageRoot)
      continue;
    if (!managing)
    {
      SelectVolume(r);
      if (Disabled(r) || Removed(r))
        continue; // Leave any independently installed copy in the regular Xbox list.
    }
    // Managed slots change across volumes and upgrades. History and focus use the catalog ID.
    auto item = std::make_shared<CFileItem>(fmt::format("nativeports://games/{}", r.id), false);
    for (const auto& candidate : installed)
    {
      if (!StringUtils::EqualsNoCase(candidate->GetLabel(), r.title) &&
          !StringUtils::EqualsNoCase(candidate->GetLabel(), r.packageRoot))
        continue;
      if (ReadXboxGameTitleId(candidate->GetPath()) != r.titleId)
        continue;
      candidate->SetProperty("native.standalone", true);
      if (!item->HasProperty("native.external"))
      {
        item = std::make_shared<CFileItem>(*candidate);
        item->SetProperty("native.external", candidate->GetPath());
      }
    }
    if (!item->HasArt("icon"))
      item->SetArt("icon", "DefaultAddonGame.png");
    item->SetLabel(r.title);
    item->SetLabelPreformatted(true);
    item->SetProperty("native.title", r.title);
    item->SetProperty("native.standalone", true);
    RefreshStatus(*item);
    rows.Add(item);
  }
}

void DescribePackage(CFileItem& tile)
{
  auto r = Selected(tile);
  if (!r || !r->packageRoot)
    return;
  tile.SetProperty("Xbox.Package", r->id);
  const auto active = ActiveHash(*r);
  const bool installed = !active.empty();
  tile.SetProperty("Xbox.Installed", installed);
  const auto state = Removed(*r) ? "Backup available" :
                     installed && !IsXbe(ManagedLauncher(*r, active)) ? "Check launcher" :
                     Disabled(*r) ? "Disabled" :
                     tile.GetProperty("native.availability").asString();
  tile.SetProperty("Addon.Version", r->tag);
  tile.SetProperty("Addon.Creator", std::string(r->repository));
  const std::string repository(r->repository);
  const auto memory = r->minimumMiB ? fmt::format("Needs {} MiB RAM", r->minimumMiB)
                                    : "Standard Xbox memory";
  tile.SetProperty("Addon.Summary",
                   fmt::format("{}   ·   {:.1f} MiB\n{}\n{}", r->tag, r->zipSize / 1048576.0,
                               repository.substr(0, repository.find('/')), memory));
  tile.SetProperty("Addon.Description", PackageDetails(*r));
  tile.SetLabel2(Compatible(*r) ? state
                               : fmt::format("Needs {} MiB", r->minimumMiB));
}

void ManagePackage(const CFileItem& tile)
{
  auto r = Selected(tile);
  if (!r || !r->packageRoot || tile.GetProperty("Xbox.Package").asString() != r->id)
    return;
  auto& windows = CServiceBroker::GetGUI()->GetWindowManager();
  auto* dialog = windows.GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
  if (!dialog)
    return;
  try
  {
    const auto active = ActiveHash(*r);
    const auto launcher = ManagedLauncher(*r, active);
    const bool installed = !launcher.empty() && IsXbe(launcher);
    auto previous = RecordedVersion(*r, ReadSmall(InstalledFile(*r, "previous.sha"), 64));
    if (previous && previous->zipSha256 == active)
      previous.reset();
    // A rollback may leave the current release on disk with its own progress.
    // Offer the verified switch instead of fetching the same archive again.
    const bool onDisk = previous && previous->zipSha256 == r->zipSha256;
    const auto recorded = RecordedVersion(*r, active);
    const auto installedTag = recorded ? recorded->tag : std::string{};
    dialog->Reset();
    dialog->SetHeading(r->title);
    int local = -1, download = -1, play = -1, restore = -1, toggle = -1, remove = -1, recover = -1;
    const bool disabled = Disabled(*r);
    const bool removed = Removed(*r);
    if (Compatible(*r))
    {
      if (removed)
        recover = dialog->Add("Restore removed game");
      else if (onDisk)
        restore = dialog->Add("Use " + previous->tag + " from disk");
      else if (active != r->zipSha256)
        download = dialog->Add(fmt::format("{} {}   {:.1f} MiB", installed ? "Update to" : "Install",
                                           r->tag, r->zipSize / 1048576.0));
      if (download >= 0 && CFile::Exists("special://profile/" + PackageFile(*r)))
        local = dialog->Add("Verify and install local ZIP   " + r->tag);
      if (installed && !disabled)
        play = dialog->Add(installedTag.empty() ? "Play installed version" : "Play " + installedTag);
      if (!removed && previous && !onDisk)
        restore = dialog->Add("Switch back to " + previous->tag);
    }
    if (installed && recorded)
    {
      toggle = dialog->Add(disabled ? "Enable in Play" : "Disable in Play");
      remove = dialog->Add("Remove and keep backup");
    }
    const auto verify = active.empty() ? -1 : dialog->Add("Verify installed launcher");
    const auto details = dialog->Add(Compatible(*r) ? "Release notes and source"
                                     : fmt::format("Requires {} MiB   Details", r->minimumMiB));
    dialog->Open();
    const auto choice = dialog->GetSelectedItem();
    if (!dialog->IsConfirmed() || choice < 0)
      return;
    if (choice == details)
    {
      auto* viewer = windows.GetWindow<CGUIDialogTextViewer>(WINDOW_DIALOG_TEXT_VIEWER);
      if (!viewer)
        return;
      viewer->SetHeading(fmt::format("{}   {}", r->title, r->tag));
      viewer->SetText(PackageDetails(*r));
      viewer->Open();
      return;
    }
    if (active != ActiveHash(*r) || disabled != Disabled(*r) || removed != Removed(*r))
      throw std::runtime_error("The installed version changed. Reopen the game to continue.");
    if (choice == verify)
    {
      const auto latest = RecordedVersion(*r, active);
      if (!latest)
        throw std::runtime_error("The installation receipt is missing or damaged. Files left in place.");
      const auto state = LauncherState(launcher);
      if (state == latest->launcherSha256)
      {
        ShowOKDialogText(r->title, fmt::format("{} launcher verified by SHA-256.[CR]{}[CR]"
                         "Game data and saves were not checked.", latest->tag, r->installDir));
        return;
      }
      if (!Compatible(*r) || active != r->zipSha256)
        throw std::runtime_error("The launcher failed verification. Repair needs a matching compatible catalog version.");
      if (state != "missing" &&
          GetFileAttributesA((VersionFolder(*r, active) + "\\launcher.backup").c_str()) !=
              INVALID_FILE_ATTRIBUTES)
        throw std::runtime_error("Move the existing launcher.backup to a safe location before another repair.");
      const bool localCopy = CFile::Exists("special://profile/" + PackageFile(*r));
      const auto source = localCopy ? PackageFile(*r) : r->repository + std::string(" on GitHub");
      const auto message = state == "missing" ? "The launcher is missing." :
          "Checksum failed. Kodi will keep the old launcher as launcher.backup.";
      if (CGUIDialogYesNo::ShowAndGetInput(r->title,
              fmt::format("{}[CR]Repair only the launcher from {} ({:.1f} MiB)?",
                          message, source, r->zipSize / 1048576.0)) &&
          Install(*r, launcher, localCopy, state))
        ShowOKDialogText(r->title, "Launcher restored. Game data and saves were left in place.");
    }
    else if (choice == toggle)
    {
      const auto path = InstalledFile(*r, "disabled.txt");
      if (disabled ? !CFile::Delete(path) : (CFile::Exists(path) || !WriteAtomic(path, r->id)))
        throw std::runtime_error("The game setting could not be changed.");
      ClearGameCollectionSnapshot();
      ShowOKDialogText(r->title, disabled ? "Enabled in Play." : "Disabled in Play. Re-enable from Xbox add-ons → Installed.");
    }
    else if (choice == remove || choice == recover)
      MoveInstallation(*r, choice == recover);
    else if (choice == download || choice == local)
    {
      const bool offline = choice == local;
      const auto question = offline
          ? fmt::format("Verify {} and install {} from this profile?", PackageFile(*r), r->tag)
          : fmt::format("Download {} from {}?", r->tag, r->repository);
      if (!CGUIDialogYesNo::ShowAndGetInput(
              r->title, question + fmt::format("[CR]{} bytes. The game will not start.", r->zipSize)))
        return;
      if (active != ActiveHash(*r) || disabled != Disabled(*r) || removed != Removed(*r))
        throw std::runtime_error("The installation changed. Reopen the game to continue.");
      if (Install(*r, launcher, offline))
        ShowOKDialogText(r->title, "Installed. Choose Play when ready.");
    }
    else if (choice == restore && previous)
    {
      if (!CGUIDialogYesNo::ShowAndGetInput(
              r->title, fmt::format("Use {} and its saved game data? The current folder will be kept.",
                                    previous->tag)))
        return;
      const auto latest = RecordedVersion(*r, ReadSmall(InstalledFile(*r, "previous.sha"), 64));
      if (!latest || active != ActiveHash(*r) || latest->zipSha256 != previous->zipSha256 ||
          latest->tag != previous->tag || latest->launcherSha256 != previous->launcherSha256)
        throw std::runtime_error("The installation changed. Reopen this game before switching.");
      const auto oldLauncher = ManagedLauncher(*previous, previous->zipSha256);
      if (!LauncherMatches(*previous, oldLauncher))
        throw std::runtime_error("The previous executable failed verification.");
      ActivateSlot(*previous);
      ShowOKDialogText(r->title, fmt::format("{} is now active.", previous->tag));
    }
    else if (choice == play)
    {
      const auto check = RecordedVersion(*r, active);
      if (!check || !LauncherMatches(*check, launcher))
        throw std::runtime_error("Cannot start this game. Choose Verify installed launcher.");
      Launch(launcher, tile.GetPath());
    }
  }
  catch (const std::exception& e)
  {
    ShowOKDialogText(r->title, std::string(e.what()));
  }
}

bool CheckForUpdates()
{
  try
  {
    auto request =
        std::async(std::launch::async,
                   []
                   {
                     tls::CertificateAuthorities ca;
                     auto result = tls::LoadCertificateAuthorities(ca, "Q:\\ca_bundle.pem");
                     if (result == tls::Result::FILE_UNREADABLE)
                       result = tls::LoadCertificateAuthorities(ca, tls::DISC_CA_BUNDLE_PATH);
                     if (result != tls::Result::SUCCESS)
                       throw std::runtime_error(tls::DescribeResult(result));
                     tls::ClientSettings settings;
                     settings.authorities = &ca;
                     settings.timeout = 15s;
                     tls::HttpResponse response{};
                     result = tls::HttpsGet(catalogUrl, settings, &response, catalogLimit);
                     if (result == tls::Result::NO_RANDOMNESS)
                       throw std::runtime_error("Secure networking could not start. Restart Kodi to retry. "
                                                "Installed games remain available offline.");
                     if (result != tls::Result::SUCCESS)
                       throw std::runtime_error(tls::DescribeResult(result));
                     if (response.status != 200)
                       throw std::runtime_error(
                           fmt::format("Game catalog returned HTTP {}.", response.status));
                     return response.body;
                   });
    auto* progress = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogProgress>(
        WINDOW_DIALOG_PROGRESS);
    if (progress)
    {
      progress->SetHeading("Check for game updates");
      progress->SetText("Checking the release catalog");
      progress->SetCanCancel(true);
      progress->Open();
    }
    bool canceled = false;
    while (request.wait_for(16ms) != std::future_status::ready)
      if (progress)
      {
        progress->Progress();
        if (!canceled && progress->IsCanceled())
        {
          canceled = true;
          progress->SetText("Canceling…");
        }
      }
    if (progress)
    {
      canceled = canceled || progress->IsCanceled();
      progress->Close();
    }
    if (canceled)
      return false;
    auto body = request.get();
    // An older published catalog may not contain recipes introduced by this build.
    const auto doc = nlohmann::json::parse(body, nullptr, false);
    if (!doc.is_object() || !doc.contains("revision") || !doc.at("revision").is_number_integer())
      throw std::runtime_error("Invalid game catalog. Kept the last known release list.");
    if (doc.at("revision").get<int>() < Releases().revision)
      throw std::runtime_error("The Xbox already has a newer catalog. No games were changed.");
    auto incoming = ParseCatalog(body);
    auto path = CSpecialProtocol::TranslatePath(catalogCache);
    {
      std::lock_guard<std::mutex> guard(catalogMutex);
      if (!WriteAtomic(path, body))
        throw std::runtime_error("Could not save the game catalog.");
      current = std::move(incoming);
      loadedFrom = path;
    }
    ClearGameCollectionSnapshot();
    return true;
  }
  catch (const std::exception& e)
  {
    ShowOKDialogText("Check for game updates", std::string(e.what()));
    return false;
  }
}
// Store the choice against the catalog title, independently of ROM filenames
// and emulator-core preferences. Existing profiles default to the emulator.
bool PrefersPort(const CFileItem& tile)
{
  auto r = Selected(tile);
  return r && ReadSmall(fmt::format("special://profile/{}-version.txt", r->id), 16) == "port";
}
bool RememberVersion(const CFileItem& tile, bool port)
{
  auto r = Selected(tile);
  return r && WriteAtomic(CSpecialProtocol::TranslatePath(
                              fmt::format("special://profile/{}-version.txt", r->id)),
                          port ? "port" : "emulator");
}

std::string Activate(const CFileItem& tile, bool update)
{
  const auto r = Selected(tile);
  if (!r)
    return {};
  try
  {
    if (Disabled(*r) || Removed(*r))
      throw std::runtime_error("Return to Xbox add-ons to enable or restore this game.");
    if (!Compatible(*r))
      throw std::runtime_error(fmt::format("{} requires an Xbox with {} MB RAM.", r->title, r->minimumMiB));
    const auto path = LocalPath(tile.GetProperty("native.rom").asString());
    if (r->romSha1 && !RomMatches(*r, path, true))
      throw std::runtime_error(fmt::format("Native play needs an accessible local, uncompressed, "
                                           "big-endian {} ROM for {}. Emulator play is available.",
                                           r->romExtension, r->title));
    auto launcher = Playable(*r, tile);
    if (launcher.empty() && r->packageRoot && ActiveHash(*r) == r->zipSha256)
      throw std::runtime_error("Open Xbox add-ons, then Installed and choose Verify installed launcher.");
    bool installing = launcher.empty() || update;
    if (!installing)
    {
      const auto active = ActiveHash(*r);
      if (!active.empty() && launcher == ManagedLauncher(*r, active))
      {
        auto expected = r->packageRoot ? RecordedVersion(*r, active) : r;
        if (!expected || !LauncherMatches(*expected, launcher))
          throw std::runtime_error(r->packageRoot
              ? "Open Xbox add-ons, then Installed and choose Verify installed launcher."
              : "The installed executable failed verification.");
      }
    }
    std::string source;
    if (!update && r->companion && !IsXbe(InstalledFile(*r, r->companion)))
    {
      const auto dest = InstalledFile(*r, r->companion);
      for (;;)
      {
        const auto answer = CGUIDialogYesNo::ShowAndGetInput(
            "Set up port",
            fmt::format("{} Your ROM is ready. Choose your privately built {} to continue.",
                        r->description, r->companion),
            "Back", "Choose game file", "How to build it", 0, CONTROL_YES_BUTTON);
        if (answer == CGUIDialogYesNo::DIALOG_RESULT_CUSTOM)
        {
          auto* help = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogTextViewer>(
              WINDOW_DIALOG_TEXT_VIEWER);
          if (!help)
            return {};
          help->SetHeading("How to build it");
          const auto qr =
              WriteQRCode(r->instructions, fmt::format("special://temp/{}-build.png", r->id));
          const auto steps = fmt::format("{}[CR][CR]You can also copy your build directly to {}.",
                                         r->buildHelp, dest);
          help->SetText(fmt::format("{}[CR][CR]{}", steps, r->instructions));
          help->SetProperty("XboxGameCover", qr);
          help->SetProperty("XboxGameDescription", "Scan for the build guide.[CR][CR]" + steps);
          help->Open();
          help->SetProperty("XboxGameCover", "");
          help->SetProperty("XboxGameDescription", "");
          continue;
        }
        if (answer != CGUIDialogYesNo::DIALOG_RESULT_YES)
          return {};
        VECSOURCES drives;
        CServiceBroker::GetMediaManager().GetLocalDrives(drives, false);
        if (!CGUIDialogFileBrowser::ShowAndGetFile(drives, ".xbe", "Choose game file", source))
          return {};
        if (!StringUtils::EqualsNoCase(URIUtils::GetFileName(source), r->companion) ||
            !IsXbe(source))
          throw std::runtime_error(fmt::format("Choose your locally built {}.", r->companion));
        break;
      }
    }
    if (installing)
    {
      const auto message = fmt::format("Download {} ({}, {} bytes) from {}?", r->asset, r->tag,
                                       r->zipSize, r->repository);
      for (;;)
      {
        const auto answer = CGUIDialogYesNo::ShowAndGetInput(
            update ? "Update game" : (r->packageRoot ? "Install and play" : "Set up port"),
            message, "Back", "Download", "Release notes", 0, CONTROL_YES_BUTTON);
        if (answer == CGUIDialogYesNo::DIALOG_RESULT_CUSTOM)
        {
          auto* viewer = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogTextViewer>(WINDOW_DIALOG_TEXT_VIEWER);
          if (!viewer) return {};
          viewer->SetHeading(fmt::format("{} · {}", r->title, r->tag));
          viewer->SetText(r->notes + "\n\n" + fmt::format("https://github.com/{}/releases/tag/{}", r->repository, r->tag));
          viewer->Open();
          continue;
        }
        if (answer != CGUIDialogYesNo::DIALOG_RESULT_YES || !Install(*r, launcher))
          return {};
        break;
      }
      launcher = ManagedLauncher(*r, r->zipSha256);
      if (update)
      {
        ShowOKDialogText(r->title, "Update installed.");
        return {};
      }
    }
    if (!source.empty())
    {
      Temporary staged{InstalledFile(*r, "companion.tmp")};
      if (!CFile::Copy(source, staged.path) || !IsXbe(staged.path) ||
          !Replace(staged.path, InstalledFile(*r, r->companion)))
        throw std::runtime_error("Could not install the selected private game build.");
    }
    if ((installing || !source.empty()) && !r->packageRoot)
    {
      bool canceled = false;
      if (!CGUIDialogYesNo::ShowAndGetInput(r->title, "Your port is ready.", canceled, "Back",
                                            "Start game", 0, CONTROL_YES_BUTTON))
        return {};
    }
    if (r->romSetting)
    {
      XFILE::CDirectory::Create(URIUtils::GetDirectory(r->romSetting));
      Temporary staged{std::string(r->romSetting) + ".tmp"};
      FILE* out = fopen(staged.path.c_str(), "wb");
      if (!out)
        throw std::runtime_error("Could not create the ROM setting.");
      bool ok = fwrite(path.data(), 1, path.size(), out) == path.size();
      if (fclose(out) || !ok || !Replace(staged.path, r->romSetting))
        throw std::runtime_error("Could not save the indexed ROM path.");
    }
    return launcher;
  }
  catch (const std::exception& e)
  {
    ShowOKDialogText(r->title, std::string(e.what()));
  }
  return {};
}
// The firmware handoff ends Kodi. Drain disk transfers first, but a remote
// tunnel negotiating sign-in must not hold a local title launch on its join.
void Launch(const std::string& launcher, const std::string& indexedPath)
{
  kodi::cooling::Stop();
  kodi::ftp::Stop(true);
  RememberXboxGameLaunch(indexedPath);
  (void)KODI::Xbox::LaunchTitle(launcher);
  // Only a failed handoff returns. Resume cooling and restore the profile's FTP service.
  kodi::cooling::Start();
  const auto settings = CServiceBroker::GetSettingsComponent()->GetSettings();
  if (settings->GetBool("services.ftp"))
    kodi::ftp::Start(settings->GetString("services.ftpusername"),
                     settings->GetString("services.ftppassword"));
}
} // namespace KODI::Xbox::NativePorts
