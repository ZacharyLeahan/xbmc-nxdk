// SPDX-License-Identifier: GPL-2.0-or-later
#include "Apps.h"

#include "AddonUI.h"
#include "AppCatalog.h"
#include "AtomicFile.h"
#include "BundledApps.h"
#include "StagedTree.h"
#include "StorageBudget.h"

#include "FileItem.h"
#include "GUIUserMessages.h"
#include "ServiceBroker.h"
#include "dialogs/GUIDialogKaiToast.h"
#include "dialogs/GUIDialogTextViewer.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIMessage.h"
#include "guilib/GUIWindowManager.h"
#include "interfaces/AnnouncementManager.h"
#include "platform/xbox/XBOXUtil.h"
#include "platform/xbox/filesystem/XboxGameLibrary.h"
#include "platform/xbox/filesystem/XboxTitleImage.h"
#include "utils/JobManager.h"
#include "utils/StringUtils.h"
#include "utils/Variant.h"
#include "utils/log.h"

#include <atomic>
#include <chrono>
#include <ctime>
#include <map>
#include <memory>
#include <mutex>

#include <windows.h>
#include <xodk/crypto/hash.hpp>
#include <xodk/network/tls.hpp>
#include <xodk/runtime/files/zip.hpp>
#include <zlib.h>

#ifndef KODI_XBOX_APP_LIST_URL
#define KODI_XBOX_APP_LIST_URL \
  "https://raw.githubusercontent.com/ZacharyLeahan/xbmc-nxdk/refs/heads/main/xbox/catalog/apps.json"
#endif

namespace KODI::Xbox::Apps
{
namespace
{
namespace hash = xodk::crypto::hash;
namespace tls = xodk::network::tls;
namespace zip = xodk::runtime::files::zip;

constexpr char root[] = "addons://xbox/apps/";
constexpr char listFile[] = "XboxAppList.json";
constexpr char stateFile[] = "XboxApps.json";
constexpr int64_t day = 24 * 60 * 60;

// What an executable looked like when it was last read.
struct Seen
{
  int64_t size{}, stamp{};
  uint32_t crc{};
  bool hashed{}, icon{};
  bool operator==(const Seen&) const = default;
};

std::recursive_mutex lock;
std::shared_ptr<const Catalog> catalog;
std::map<std::string, Seen> seen;
std::map<std::string, std::string> told, hidden; // App id to version.
int64_t checked{};
bool loaded{}, scanning{};

void Log(int level, const std::string& text)
{
  CLog::Log(level, text.c_str());
}

std::string Profile(const char* file)
{
  return CSpecialProtocol::TranslatePath(std::string("special://profile/") + file);
}

void Save()
{
  nlohmann::json doc{{"schema", 1}, {"checked", checked}, {"told", told}, {"hidden", hidden}};
  auto& rows = doc["files"] = nlohmann::json::object();
  for (const auto& [path, s] : seen)
    rows[path] = {s.size, s.stamp, s.crc, s.hashed, s.icon};
  if (!AtomicFile::WriteAtomic(Profile(stateFile),
                               doc.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace)))
    Log(LOGWARNING, "Apps could not save its cache");
}

void Load()
{
  if (loaded)
    return;
  loaded = true;
  auto best = Parse(bundledApps);
  try
  {
    const auto saved = AddonUI::ReadProfile(listFile, listLimit);
    if (!saved.empty())
    {
      auto cached = Parse(saved);
      if (cached.revision > best.revision)
        best = std::move(cached);
    }
  }
  catch (const std::exception& error)
  {
    Log(LOGWARNING, "Apps ignored its saved list: " + std::string(error.what()));
  }
  catalog = std::make_shared<const Catalog>(std::move(best));
  // Everything here can be rebuilt, so a damaged cache starts again.
  try
  {
    const auto saved = AddonUI::ReadProfile(stateFile, 256 * 1024);
    if (saved.empty())
      return;
    const auto doc = nlohmann::json::parse(saved);
    checked = doc.at("checked").get<int64_t>();
    told = doc.at("told").get<std::map<std::string, std::string>>();
    hidden = doc.at("hidden").get<std::map<std::string, std::string>>();
    for (const auto& [path, row] : doc.at("files").items())
      seen[path] = {row.at(0).get<int64_t>(), row.at(1).get<int64_t>(), row.at(2).get<uint32_t>(),
                    row.at(3).get<bool>(), row.at(4).get<bool>()};
  }
  catch (const std::exception& error)
  {
    Log(LOGWARNING, "Apps rebuilt its cache: " + std::string(error.what()));
    checked = 0;
    told.clear();
    hidden.clear();
    seen.clear();
  }
}

std::shared_ptr<const Catalog> List()
{
  std::lock_guard guard(lock);
  Load();
  return catalog;
}

uint32_t PayloadCrc(const std::string& path, int64_t size)
{
  XFILE::CFile file;
  if (!file.Open(path, XFILE::READ_NO_BUFFER) || file.GetLength() != size)
    throw std::runtime_error("Cannot read " + path);
  auto buffer = std::make_unique<unsigned char[]>(65536);
  uint32_t crc = 0;
  for (int64_t done = 0; done < size;)
  {
    const int64_t n = file.Read(buffer.get(), std::min<int64_t>(size - done, 65536));
    if (n <= 0)
      throw std::runtime_error("Cannot read " + path);
    const auto skip = std::clamp<int64_t>(4096 - done, 0, n);
    crc = crc32(crc, buffer.get() + skip, n - skip);
    done += n;
  }
  return crc;
}

bool HasIcon(const std::string& path)
{
  XFILE::CFile file;
  uint32_t offset, length;
  return file.Open(path) && FindXboxTitleImage(file, offset, length);
}

// Look one level down in the usual places. The system drive and the folder
// holding the boot dashboard are left alone. With work set, read files that
// changed or that a new list can now identify.
std::vector<Folder> Scan(const Catalog& list, bool work, bool& waiting)
{
  std::map<std::string, Seen> before;
  {
    std::lock_guard guard(lock);
    before = seen;
  }
  auto now = before;
  std::set<std::string> present;
  std::vector<Folder> folders;
  for (char drive : std::string("EFG"))
    for (const char* name : {"Apps", "Applications", "Dash", "Dashboards", "Emulators"})
    {
      const auto parent = std::string(1, drive) + ":\\" + name + "\\";
      WIN32_FIND_DATA row{};
      auto it = FindFirstFileA((parent + "*").c_str(), &row);
      if (it == INVALID_HANDLE_VALUE)
        continue;
      do
      {
        if (!(row.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || row.cFileName[0] == '.')
          continue;
        Folder folder;
        folder.path = parent + row.cFileName;
        folder.emulators = std::string_view(name) == "Emulators";
        folder.dashboards = std::string_view(name).substr(0, 4) == "Dash";
        WIN32_FIND_DATA item{};
        auto files = FindFirstFileA((folder.path + "\\*").c_str(), &item);
        if (files == INVALID_HANDLE_VALUE)
          continue;
        do
        {
          const std::string file(item.cFileName);
          if ((item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || item.nFileSizeHigh ||
              !StringUtils::EndsWithNoCase(file, ".xbe") ||
              // Arcade packs hold a program per machine. The one that starts them always counts.
              (folder.files.size() >= 16 && !StringUtils::EqualsNoCase(file, "default.xbe")))
            continue;
          const auto path = folder.path + "\\" + file;
          Seen s{static_cast<int64_t>(item.nFileSizeLow),
                 static_cast<int64_t>(uint64_t(item.ftLastWriteTime.dwHighDateTime) << 32 |
                                      item.ftLastWriteTime.dwLowDateTime)};
          const auto old = before.find(path);
          const bool same =
              old != before.end() && old->second.size == s.size && old->second.stamp == s.stamp;
          if (same)
            s = old->second;
          const bool hash = !s.hashed && list.HasSize(s.size);
          if (!same || hash)
          {
            if (!work)
              waiting = true;
            else
              try
              {
                if (hash)
                {
                  s.crc = PayloadCrc(path, s.size);
                  s.hashed = true;
                }
                if (!same)
                  s.icon = HasIcon(path);
                now[path] = s;
              }
              catch (const std::exception& error)
              {
                Log(LOGWARNING, "Apps: " + std::string(error.what()));
              }
          }
          present.insert(path);
          folder.files.push_back({file, static_cast<uint32_t>(s.size), s.crc, s.hashed});
        } while (FindNextFileA(files, &item));
        FindClose(files);
        folder.launcher = PickLauncher(folder.files);
        if (!folder.launcher.empty())
          folders.push_back(std::move(folder));
      } while (FindNextFileA(it, &row));
      FindClose(it);
    }
  if (work)
  {
    for (auto it = now.begin(); it != now.end();)
      it = present.count(it->first) ? std::next(it) : now.erase(it);
    std::lock_guard guard(lock);
    if (now != seen)
    {
      seen = std::move(now);
      Save();
    }
  }
  Compare(list, folders);
  std::lock_guard guard(lock);
  for (auto& folder : folders)
    if (folder.status == Status::Update)
      if (const auto it = hidden.find(folder.app->id);
          it != hidden.end() && it->second == folder.app->Latest())
        folder.status = Status::Superseded;
  return folders;
}

// True when a newer list arrived. Never replaces a good list with a damaged
// or older one.
bool Refresh()
{
  const auto body = AddonUI::Get(KODI_XBOX_APP_LIST_URL, listLimit);
  auto incoming = Parse(body);
  std::lock_guard guard(lock);
  checked = std::time(nullptr);
  const bool newer = incoming.revision > catalog->revision;
  if (newer)
  {
    if (!AtomicFile::WriteAtomic(Profile(listFile), body))
      Log(LOGWARNING, "Apps could not save the new list");
    catalog = std::make_shared<const Catalog>(std::move(incoming));
  }
  Save();
  return newer;
}

void Redraw()
{
  CServiceBroker::GetAnnouncementManager()->Announce(ANNOUNCEMENT::GUI, "OnRefresh");
  CGUIMessage message(GUI_MSG_NOTIFY_ALL, 0, 0, GUI_MSG_UPDATE_PATH);
  message.SetStringParam("addons://xbox/apps");
  CServiceBroker::GetGUI()->GetWindowManager().SendThreadMessage(message);
}

std::map<std::string, const App*> Updates(const std::vector<Folder>& folders)
{
  std::map<std::string, const App*> result;
  for (const auto& folder : folders)
    if (folder.status == Status::Update)
      result[folder.app->id] = folder.app;
  return result;
}

std::string Count(size_t count, const char* one)
{
  return std::to_string(count) + " " + one + (count == 1 ? "" : "s");
}

void ShowCount(size_t count)
{
  auto& windows = CServiceBroker::GetGUI()->GetWindowManager();
  if (auto* home = windows.GetWindow(WINDOW_HOME))
  {
    home->SetProperty("XboxAppUpdates", count ? Count(count, "update") : std::string{});
    // The menu draws its labels once. Ask it to pick up the new count.
    CGUIMessage message(GUI_MSG_REFRESH_LIST, WINDOW_HOME, 9000);
    windows.SendThreadMessage(message, WINDOW_HOME);
  }
}

// Say each update once. The badge stays until it is installed or hidden.
void Announce(const std::vector<Folder>& folders)
{
  const auto updates = Updates(folders);
  ShowCount(updates.size());
  std::vector<const App*> fresh;
  {
    std::lock_guard guard(lock);
    for (const auto& [id, app] : updates)
      if (auto& last = told[id]; last != app->Latest())
      {
        last = app->Latest();
        fresh.push_back(app);
      }
    if (!fresh.empty())
      Save();
  }
  if (fresh.size() == 1)
    CGUIDialogKaiToast::QueueNotification(CGUIDialogKaiToast::Info, "Update available",
                                          fresh[0]->title + " " + fresh[0]->Latest());
  else if (!fresh.empty())
    CGUIDialogKaiToast::QueueNotification(CGUIDialogKaiToast::Info,
                                          std::to_string(fresh.size()) + " updates available",
                                          "Open Apps to see them");
}

void Check(bool online)
{
  auto list = List();
  bool waiting = false;
  auto folders = Scan(*list, true, waiting);
  Announce(folders);
  Redraw();
  bool due;
  {
    std::lock_guard guard(lock);
    const auto now = static_cast<int64_t>(std::time(nullptr));
    due = online && (now < checked || now - checked >= day);
  }
  if (due)
    try
    {
      if (Refresh())
      {
        const auto newer = List();
        folders = Scan(*newer, true, waiting);
        list = newer;
        Announce(folders);
        Redraw();
      }
    }
    catch (const std::exception& error)
    {
      // Being offline is normal. Keep the last good list and try next time.
      Log(LOGINFO, "Apps kept its saved list: " + std::string(error.what()));
    }
  Log(LOGINFO, "Apps found " + std::to_string(folders.size()) + " folders and " +
                         std::to_string(Updates(folders).size()) + " updates (list " +
                         std::to_string(list->revision) + ")");
}

// Low priority work that Kodi holds back while something is playing.
void Background(bool online)
{
  {
    std::lock_guard guard(lock);
    if (scanning)
      return;
    scanning = true;
  }
  CServiceBroker::GetJobManager()->Submit(
      [online]
      {
        try
        {
          Check(online);
        }
        catch (const std::exception& error)
        {
          Log(LOGERROR, "Apps could not finish checking: " + std::string(error.what()));
        }
        std::lock_guard guard(lock);
        scanning = false;
      },
      CJob::PRIORITY_LOW_PAUSABLE);
}

bool Exists(const std::string& path)
{
  return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool Same(const std::string& path, const std::string& sha256)
{
  hash::SHA256Digest digest{};
  return hash::HashFileSHA256(path.c_str(), &digest) == hash::Result::SUCCESS &&
         hash::FormatDigestHex(digest) == sha256;
}

// Download, check and unpack into a new folder. The folder appears in one
// step at the end, so a cancel, bad download or power cut leaves Apps as it was.
// Emulators were often zipped on a PC with notes named for whole game titles.
// Those names are tidied to fit the drive rather than refusing the download.
// Games that came in the download are left out, but their folder is still made.
bool Unpack(zip::Reader& reader, const std::vector<std::string>& skip, const std::string& files,
            const zip::ProgressFunction& progress)
{
  const auto& entries = reader.ListEntries();
  if (skip.empty() &&
      std::all_of(entries.begin(), entries.end(),
                  [](const zip::Entry& entry) { return DrivePath(entry.path) == entry.path; }))
  {
    zip::ExtractReport report;
    return reader.ExtractAll(files.c_str(), &report, progress) == zip::Result::SUCCESS;
  }
  zip::Progress done;
  for (const auto& entry : entries)
    done.bytesTotal += entry.size;
  std::set<std::string> written;
  for (const auto& entry : entries)
  {
    const auto path = DrivePath(entry.path);
    if (path.empty())
      return false;
    for (size_t slash = path.find('/'); slash != std::string::npos; slash = path.find('/', slash + 1))
    {
      auto folder = files + "\\" + path.substr(0, slash);
      std::replace(folder.begin(), folder.end(), '/', '\\');
      if (!CreateDirectoryA(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        return false;
    }
    if (path.back() == '/' || Skipped(skip, entry.path))
      continue;
    auto lower = path;
    StringUtils::ToLower(lower);
    auto destination = files + "\\" + path;
    std::replace(destination.begin(), destination.end(), '/', '\\');
    if (!written.insert(lower).second ||
        reader.ExtractEntry(entry.path, destination.c_str()) != zip::Result::SUCCESS)
      return false;
    done.bytesDone += entry.size;
    if (!progress(done))
      return false;
  }
  return true;
}

void Install(const App& app, const std::string& target, const std::atomic<bool>& cancel,
             std::atomic<int>& percent)
{
  const auto& get = *app.get;
  if (Exists(target))
  {
    if (Same(target + "\\default.xbe", get.launcherSha256))
      return;
    throw std::runtime_error("Another folder is already named " + FolderName(target) +
                             ". Rename it and try again.");
  }
  StagedTree stage(target);
  const auto package = stage.Path() + "\\package.zip", files = stage.Path() + "\\files";
  tls::CertificateAuthorities ca;
  auto rc = tls::LoadCertificateAuthorities(ca, "Q:\\ca_bundle.pem");
  if (rc == tls::Result::FILE_UNREADABLE)
    rc = tls::LoadCertificateAuthorities(ca, tls::DISC_CA_BUNDLE_PATH);
  hash::SHA256Digest expected{};
  if (!hash::ParseDigestHex(get.sha256, &expected))
    rc = tls::Result::CHECKSUM_MISMATCH;
  if (rc == tls::Result::SUCCESS)
  {
    tls::ClientSettings settings;
    settings.authorities = &ca;
    settings.timeout = std::chrono::seconds(20);
    tls::DownloadSettings options{};
    options.expectedSHA256 = &expected;
    options.reportProgress = [&](uint64_t count, uint64_t)
    {
      percent = static_cast<int>(70 * std::min<uint64_t>(count, get.bytes) / get.bytes);
      return !cancel && count <= get.bytes;
    };
    rc = tls::DownloadFileOverHttps(get.url.c_str(), settings, options, package.c_str());
  }
  if (cancel)
    return;
  if (rc != tls::Result::SUCCESS)
  {
    Log(LOGWARNING, "Apps could not download " + app.title + ": " + tls::DescribeResult(rc));
    throw std::runtime_error(
        rc == tls::Result::CHECKSUM_MISMATCH
            ? "The download didn't match the checked release, so it was thrown away. Nothing was changed."
            : "The download didn't finish. Check the connection and try again. Nothing was changed.");
  }

  zip::Reader reader;
  if (zip::Reader::OpenFile(package.c_str(), &reader) != zip::Result::SUCCESS)
    throw std::runtime_error("The download could not be opened. Nothing was changed.");
  stage.Folder("files");
  const bool unpacked = Unpack(reader, get.skip, files, [&](const zip::Progress& p) {
    percent = 70 + (p.bytesTotal ? static_cast<int>(29 * p.bytesDone / p.bytesTotal) : 0);
    return !cancel;
  });
  if (cancel)
    return;
  if (!unpacked)
    throw std::runtime_error("The download could not be unpacked. Nothing was changed.");
  const auto folder = get.root.empty() ? files : files + "\\" + get.root;
  if (!Same(folder + "\\" + get.launcher, get.launcherSha256) ||
      (!StringUtils::EqualsNoCase(get.launcher, "default.xbe") &&
       !MoveFileA((folder + "\\" + get.launcher).c_str(), (folder + "\\default.xbe").c_str())))
    throw std::runtime_error("The unpacked app did not match the checked release. Nothing was changed.");
  const auto parent = target.substr(0, target.rfind('\\'));
  if (cancel)
    return;
  if ((!Exists(parent) && !CreateDirectoryA(parent.c_str(), nullptr)) ||
      !MoveFileA(folder.c_str(), target.c_str()))
    throw std::runtime_error("Could not finish the new folder. Nothing was changed.");
  percent = 100;
  Log(LOGINFO, "Apps installed " + app.title + " " + app.Latest() + " in " + target);
}

// Beside the version it updates when that drive has room. E: is often full, so
// otherwise the first drive that fits. Leave a little over for saves and logs.
std::string Place(const App& app, const std::string& beside)
{
  const auto fits = [&](const std::string& drive) {
    return Exists(drive) && StorageBudget::ForPath(drive).Reserve(app.get->space + 8ull * 1024 * 1024);
  };
  if (!beside.empty() && fits(beside.substr(0, 3)))
    return beside;
  const std::string folder = app.Emulator() ? "Emulators" : app.kind == "Dashboard" ? "Dash" : "Apps";
  for (const bool existing : {true, false}) // Next to the others before starting a new folder.
    for (const std::string drive : {"E:\\", "F:\\", "G:\\"})
      if (Exists(drive + folder) == existing && fits(drive))
        return drive + folder;
  return {};
}

void Get(const App& app, const std::string& beside)
{
  const auto name = app.title + " " + app.Latest();
  const auto parent = Place(app, beside);
  if (parent.empty())
  {
    AddonUI::Notice(name, "It needs " + std::to_string(app.get->space / 1000000 + 8) +
                              " MB of free space on one drive. Nothing was changed.");
    return;
  }
  const auto target = parent + "\\" + name;
  if (!AddonUI::Run(name, "Downloading from " + app.get->source + "…",
                    [&](const auto& cancel, auto& percent) { Install(app, target, cancel, percent); }))
    return;
  Background(false);
  if (AddonUI::Choose(name + " is ready on " + target.substr(0, 2), {"Open it now", "Done"}) == 0)
    CXBOXUtil::LaunchExecutable(target + "\\default.xbe");
}

void About(const std::string& title, const std::string& text)
{
  if (auto* viewer = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogTextViewer>(
          WINDOW_DIALOG_TEXT_VIEWER))
  {
    viewer->SetHeading(title);
    viewer->SetText(text);
    viewer->Open();
  }
}

void CheckNow()
{
  constexpr char title[] = "Check for updates";
  std::vector<Folder> folders;
  auto list = List();
  std::string trouble;
  if (!AddonUI::Run(title, "Looking for newer versions of your apps…",
                    [&](const auto& cancel, auto& percent)
                    {
                      percent = 10;
                      try
                      {
                        Refresh();
                      }
                      catch (const std::exception& error)
                      {
                        trouble = error.what();
                      }
                      percent = 60;
                      if (cancel)
                        return;
                      {
                        // Asking again is a request to see everything.
                        std::lock_guard guard(lock);
                        hidden.clear();
                        Save();
                      }
                      list = List();
                      bool waiting = false;
                      folders = Scan(*list, true, waiting);
                      percent = 100;
                    }))
    return;
  const auto updates = Updates(folders);
  ShowCount(updates.size());
  Redraw();
  if (!trouble.empty())
  {
    Log(LOGINFO, "Apps check failed: " + trouble);
    AddonUI::Notice(title, "Couldn't get the latest list. Showing the one from " +
                               list->created.substr(0, 10) + ".");
  }
  else if (updates.empty())
    AddonUI::Notice(title, "Every app Omega recognizes is up to date.");
  else
    AddonUI::Notice(title, Count(updates.size(), "update") + " found. Look at the start of All apps.");
}

void Action(CFileItemList& items, const std::string& key, const std::string& label,
            const std::string& icon, const std::string& status, const std::string& summary)
{
  auto item = std::make_shared<CFileItem>(root + key, key.back() == '/');
  item->SetLabel(label);
  item->SetLabelPreformatted(true);
  item->SetArt("icon", icon);
  item->SetProperty("Xbox.App", key);
  item->SetProperty("Xbox.Status", status);
  item->SetProperty("Xbox.Summary", summary);
  items.Add(item);
}

// Logos the skin already ships for the Games section.
std::string Logo(const std::string& system)
{
  static const std::map<std::string, const char*> logos{
      {"Amstrad CPC", "amstrad_cpc"}, {"Arcade", "arcade_bold"}, {"Atari 2600", "atari_2600"},
      {"Atari ST", "atari_st"}, {"ColecoVision", "coleco_vision_flat"}, {"Commodore 64", "commodore_64"},
      {"Amiga", "commodore_amiga"}, {"DOS", "ms-dos"}, {"MSX", "msx"}, {"PC Engine", "nec_pcengine"},
      {"Nintendo 64", "nintendo_64"}, {"Game Boy Advance", "nintendo_gameboy_advance_flat_alt"},
      {"NES", "nintendo_nes_alt2"}, {"SNES", "nintendo_snes"}, {"PlayStation", "playstation_flat"},
      {"Sega CD", "sega_cd"}, {"Genesis", "sega_genesis"}, {"Master System", "sega_master_system"},
      {"Sharp X68000", "sharp_x68000"}, {"ZX Spectrum", "sinclair_zxspectrum"},
      {"Neo Geo Pocket", "snk_neogeo_pocket"}};
  const auto it = logos.find(system);
  return it == logos.end() ? "DefaultAddonGame.png"
                           : std::string("special://skin/extras/platforms/") + it->second + ".png";
}

// The suggested emulator first.
std::vector<const App*> ForSystem(const Catalog& list, const std::string& system)
{
  std::vector<const App*> result;
  for (const auto& app : list.apps)
    if (app.get && app.Emulator() && app.system == system)
      result.insert(app.pick ? result.begin() : result.end(), &app);
  return result;
}

std::string Size(const App& app)
{
  return std::to_string(std::max(1u, app.get->bytes / 1000000)) + " MB";
}

bool Installed(const App& app, const std::vector<Folder>& folders)
{
  return std::any_of(folders.begin(), folders.end(), [&](const Folder& f) { return f.app == &app; });
}

// The same order everywhere: All, Get, then these, as Play does with consoles.
struct Section
{
  const char *key, *kind, *label, *icon, *summary;
};
constexpr Section sections[] = {
    {"apps", "App", "Apps", "DefaultProgram.png", "Disc ripping, saves, cheats and upkeep."},
    {"launchers", "Dashboard", "Launchers", "DefaultAddonSkin.png",
     "Other ways to start your Xbox. Opening or installing one never changes what starts first."},
    {"emulators", "Emulator", "Emulators", "DefaultAddonGame.png",
     "Play games from older consoles and computers."}};

const Section* FindSection(const std::string& key)
{
  for (const auto& section : sections)
    if (key == section.key)
      return &section;
  return nullptr;
}

// The first page. Its tiles open like the consoles in Play.
void Browse(const std::vector<Folder>& folders, CFileItemList& items)
{
  items.SetLabel("Apps");
  const auto add = [&](const std::string& key, const char* label, const char* icon,
                       const std::string& summary, const char* kind) {
    size_t total = 0, updates = 0;
    for (const auto& folder : folders)
      if (!kind || folder.Kind() == kind)
      {
        ++total;
        updates += folder.status == Status::Update;
      }
    Action(items, key, label, icon, std::to_string(total) + " on this Xbox", summary);
    if (updates)
      items[items.Size() - 1]->SetProperty("Xbox.Updates", Count(updates, "update"));
  };
  add("all/", "All apps", "DefaultAddonsInstalled.png", "Everything here, with updates first.", nullptr);
  Action(items, "get/", "Get apps", "DefaultAddonsRepo.png", "Browse",
         "Apps, launchers and emulators Omega can download and unpack for you.");
  for (const auto& section : sections)
    add(std::string(section.key) + "/", section.label, section.icon, section.summary, section.kind);
}

void Groups(const Catalog& list, const std::vector<Folder>& folders, CFileItemList& items)
{
  items.SetLabel("Get apps");
  for (const auto& section : sections)
  {
    const auto count = std::count_if(list.apps.begin(), list.apps.end(), [&](const App& app) {
      return app.get && app.kind == section.kind && !Installed(app, folders);
    });
    Action(items, std::string("get/") + section.key + "/", section.label, section.icon,
           count ? std::to_string(count) + " to get" : "All installed", section.summary);
  }
}

void Systems(const Catalog& list, const std::vector<Folder>& folders, CFileItemList& items)
{
  items.SetLabel("Get apps / Emulators");
  std::set<std::string, sortstringbyname> systems;
  for (const auto& app : list.apps)
    if (app.get && app.Emulator())
      systems.insert(app.system);
  for (const auto& system : systems)
  {
    std::string choices, have;
    const auto apps = ForSystem(list, system);
    for (const auto* app : apps)
    {
      const bool installed = Installed(*app, folders);
      choices += app->title + " " + app->Latest() + (installed ? ", installed" : ", " + Size(*app)) +
                 (apps.size() > 1 && app->pick ? " (suggested)\n" : "\n");
      if (installed)
        have += (have.empty() ? "" : ", ") + app->title;
    }
    Action(items, "system:" + system, system, Logo(system),
           have.empty() ? std::to_string(apps.size()) + (apps.size() == 1 ? " emulator" : " emulators")
                        : "You have " + have,
           choices + "\nGames are not included.");
  }
}

void Available(const Catalog& list, const std::vector<Folder>& folders, const Section& section,
               CFileItemList& items)
{
  items.SetLabel(std::string("Get apps / ") + section.label);
  for (const auto& app : list.apps)
    if (app.get && app.kind == section.kind && !Installed(app, folders))
      Action(items, "get:" + app.id, app.title, "DefaultProgram.png", app.Latest(),
             "A " + Size(app) + " download from " + app.get->source + ".");
  if (items.IsEmpty())
    Action(items, "none", "Nothing new to get", "DefaultProgram.png", "All installed",
           "Everything Omega can download here is already on this Xbox.");
}

// One emulator per system is usually enough, so say which and show the others.
void GetForSystem(const Catalog& list, const std::string& system)
{
  bool waiting = false;
  const auto folders = Scan(list, false, waiting);
  const auto apps = ForSystem(list, system);
  std::vector<std::string> rows;
  for (const auto* app : apps)
    rows.push_back(app->title + " " + app->Latest() +
                   (Installed(*app, folders) ? "  •  Installed" : "  •  " + Size(*app)) +
                   (apps.size() > 1 && app->pick ? "  •  Suggested" : ""));
  const int choice = AddonUI::Choose("Get an emulator for " + system, rows);
  if (choice < 0)
    return;
  if (Installed(*apps[choice], folders))
    AddonUI::Notice(apps[choice]->title, "It's already on this Xbox. Open it from Emulators.");
  else
    Get(*apps[choice], {});
}
} // namespace

void Notify(Ready part)
{
  static std::atomic<unsigned> ready{0};
  const auto bit = static_cast<unsigned>(part);
  const auto before = ready.fetch_or(bit);
  if (!(before & bit) && (before | bit) == 3)
    Background(true);
}

void Check()
{
  CheckNow();
}

bool List(const std::string& section, CFileItemList& items)
{
  const bool home = section == "apps/home", get = StringUtils::StartsWith(section, "apps/get"),
             all = section == "apps/all", browse = section == "apps";
  const auto* only = section.size() > 5 ? FindSection(section.substr(5)) : nullptr;
  if (!home && !get && !all && !browse && !only)
    return false;
  const auto list = List();
  bool waiting = false;
  const auto folders = Scan(*list, false, waiting);
  if (waiting)
    Background(false);
  if (!home)
    items.SetContent("apps"); // Chooses the Wall, Filmstrip and List views.
  if (get)
  {
    const auto key = section.substr(std::min<size_t>(section.size(), 9));
    if (key.empty())
      Groups(*list, folders, items);
    else if (key == "emulators")
      Systems(*list, folders, items);
    else if (const auto* group = FindSection(key))
      Available(*list, folders, *group, items);
    else
      return false;
    return true;
  }

  ShowCount(Updates(folders).size());
  if (browse)
  {
    Browse(folders, items);
    return true;
  }
  const auto launches = home ? ReadGameLaunchTimes() : std::map<std::string, std::string>{};
  std::map<std::string, int> titles;
  for (const auto& folder : folders)
    ++titles[folder.app ? folder.app->title : FolderName(folder.path)];
  std::vector<std::shared_ptr<CFileItem>> rows;
  for (const auto& folder : folders)
  {
    // Home already has Play for games, so it only mentions emulators with an update.
    const auto kind = folder.Kind();
    const bool emulator = kind == "Emulator";
    if (only ? kind != only->kind : home && emulator && folder.status != Status::Update)
      continue;
    const auto path = folder.path + "\\" + folder.launcher;
    auto key = folder.path.substr(0, 1) + folder.path.substr(2);
    std::replace(key.begin(), key.end(), '\\', '/');
    auto item = std::make_shared<CFileItem>(root + ("open/" + key), false);
    auto label = folder.app ? folder.app->title : FolderName(folder.path);
    if (titles[label] > 1)
      label = folder.rank >= 0 ? label + " " + folder.Version() : FolderName(folder.path);
    const auto latest = folder.app ? folder.app->Latest() : std::string{};
    const auto system = folder.app ? folder.app->system : std::string{};
    if (!home && !system.empty())
      label = system + ": " + label; // First, so a narrow tile still shows it.
    std::string status = "On this Xbox", summary = folder.path, row;
    switch (folder.status)
    {
      case Status::Update:
        status = row = "Update to " + latest;
        summary = "You have " + folder.Version() + ".\n\n" + folder.path;
        item->SetProperty("Xbox.AppUpdate", latest);
        break;
      case Status::Current:
        row = "Up to date";
        status = folder.Version() + " · Up to date";
        break;
      case Status::Superseded:
        status = row = "Older version";
        summary = "You have " + folder.Version() + ". The newest release is " + latest + ".\n\n" + folder.path;
        break;
      case Status::Unrecognized:
        summary = "Omega can't tell which version this is. The newest release it knows is " + latest +
                  ".\n\n" + folder.path;
        break;
      case Status::Unlisted:
        break;
    }
    item->SetLabel(label);
    item->SetLabel2(row);
    item->SetLabelPreformatted(true);
    bool icon = false;
    {
      std::lock_guard guard(lock);
      const auto it = seen.find(path);
      icon = it != seen.end() && it->second.icon;
    }
    item->SetArt("icon", icon ? path : emulator ? Logo(system) : "DefaultProgram.png");
    item->SetProperty("Xbox.App", "open");
    item->SetProperty("Xbox.Launcher", path);
    item->SetProperty("Xbox.Status", status);
    if (!row.empty())
      item->SetProperty("Xbox.RowStatus", row);
    item->SetProperty("Xbox.Summary", summary);
    if (folder.app)
      item->SetProperty("Xbox.AppId", folder.app->id);
    if (const auto used = launches.find(StringUtils::ToLower(path)); used != launches.end())
      item->SetProperty("Xbox.Used", used->second);
    rows.push_back(std::move(item));
  }
  std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
    const bool first = a->HasProperty("Xbox.AppUpdate"), second = b->HasProperty("Xbox.AppUpdate");
    if (first != second)
      return first;
    const auto used = a->GetProperty("Xbox.Used").asString(), other = b->GetProperty("Xbox.Used").asString();
    if (used != other)
      return used > other;
    return StringUtils::CompareNoCase(a->GetLabel(), b->GetLabel()) < 0;
  });
  for (const auto& row : rows)
    items.Add(row);
  if (home)
    return true;
  items.SetLabel(only ? only->label : "All apps");
  if (items.IsEmpty())
    Action(items, only ? std::string("get/") + only->key + "/" : "get/", "Get apps",
           "DefaultAddonsRepo.png", "Browse", "Nothing here yet. See what Omega can download for you.");
  return true;
}

bool Open(const CFileItem& item)
{
  if (!item.HasProperty("Xbox.App") || item.m_bIsFolder)
    return false;
  const auto kind = item.GetProperty("Xbox.App").asString();
  const auto list = List(); // Keeps the app entry alive while a dialog is open.
  if (kind.rfind("system:", 0) == 0)
    GetForSystem(*list, kind.substr(7));
  else if (kind.rfind("get:", 0) == 0)
  {
    if (const auto* app = list->Find(kind.substr(4)); app && app->get)
      Get(*app, {});
  }
  else if (kind == "open")
  {
    const auto path = item.GetProperty("Xbox.Launcher").asString();
    const auto* app = list->Find(item.GetProperty("Xbox.AppId").asString());
    if (!app || !item.HasProperty("Xbox.AppUpdate"))
    {
      CXBOXUtil::LaunchExecutable(path);
      return true;
    }
    const auto choice = AddonUI::Choose(
        item.GetLabel(), {"Open", !app->get        ? "About version " + app->Latest()
                                  : app->Emulator() ? "Get " + app->Latest() + " in a new folder"
                                                    : "Update to " + app->Latest()});
    if (choice == 0)
      CXBOXUtil::LaunchExecutable(path);
    else if (choice == 1 && app->get)
    {
      const auto folder = path.substr(0, path.rfind('\\'));
      Get(*app, folder.substr(0, folder.rfind('\\')));
    }
    else if (choice == 1)
      About(app->title + " " + app->Latest(),
            "A newer version is out, but Omega can't install this one for you yet.\n\n"
            "Copy it to a new folder beside the one you have and it will show up here.");
  }
  return true;
}

void Details(const CFileItem& item)
{
  std::vector<std::string> choices{"Open", "About"};
  if (item.HasProperty("Xbox.AppUpdate"))
    choices.emplace_back("Hide this update");
  switch (AddonUI::Choose(item.GetLabel(), choices))
  {
    case 0:
      Open(item);
      break;
    case 1:
      About(item.GetLabel(), item.GetProperty("Xbox.Status").asString() + "\n\n" +
                                 item.GetProperty("Xbox.Summary").asString());
      break;
    case 2:
    {
      std::lock_guard guard(lock);
      hidden[item.GetProperty("Xbox.AppId").asString()] = item.GetProperty("Xbox.AppUpdate").asString();
      Save();
      break;
    }
  }
}
} // namespace KODI::Xbox::Apps
