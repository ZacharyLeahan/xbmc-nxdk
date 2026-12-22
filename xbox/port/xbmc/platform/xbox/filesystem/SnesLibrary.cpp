// SPDX-License-Identifier: GPL-2.0-or-later
#include "SnesLibrary.h"

#include "ConsoleIntros.h"
#include "GameWallIndex.h"

#include "guilib/WindowIDs.h"
#include <atomic>

#include "FileItem.h"
#include "TextureDatabase.h"
#include "GUILargeTextureManager.h"
#include "ServiceBroker.h"
#include "LangInfo.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "guilib/GUIComponent.h"
#include "XboxDirectory.h"
#include "XboxGameLibrary.h"
#ifdef KODI_XODK_APPLICATION
#include "NativePorts.h"
#endif
#include "URL.h"
#include <cctype>
#include <cstring>
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include "utils/log.h"
#include "platform/xbox/XboxMemoryBudget.h"
#include "application/Application.h"
#include "utils/JobManager.h"
#include <mutex>
#include <chrono>
#include "utils/XBMCTinyXML.h"
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <utility>
#include <unordered_set>

namespace
{
using Files = std::map<std::string, std::string>;
std::string Stem(std::string name)
{
  const auto extension = name.find_last_of('.');
  if (extension != std::string::npos)
    name.resize(extension);
  return name;
}

Files DirectoryFiles(const std::string& dir, const char* extensions)
{
  Files files;
  WIN32_FIND_DATA entry{};
  HANDLE search = FindFirstFileA((dir + "\\*").c_str(), &entry);
  if (search != INVALID_HANDLE_VALUE)
  {
    do
    {
      if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
          URIUtils::HasExtension(entry.cFileName, extensions))
        files.emplace(StringUtils::ToLower(entry.cFileName), entry.cFileName);
    } while (FindNextFileA(search, &entry));
    FindClose(search);
  }
  return files;
}

std::string Key(std::string title)
{
  StringUtils::ToLower(title);
  for (const char* tag : {" (usa)", " (europe)", " (japan)", " (world)"})
    StringUtils::Replace(title, tag, "");
  for (int revision = 1; revision <= 9; ++revision)
    StringUtils::Replace(title, StringUtils::Format(" (rev {})", revision), "");
  auto words = StringUtils::Split(title, " ");
  for (auto& word : words)
  {
    static const char* numerals[] = {"i", "ii", "iii", "iv", "v", "vi", "vii", "viii", "ix"};
    for (size_t i = 0; i < 9; ++i)
      if (word == numerals[i])
      {
        word = std::to_string(i + 1);
        break;
      }
  }
  title = StringUtils::Join(words, " ");
  title.erase(std::remove_if(title.begin(), title.end(), [](unsigned char c) {
    return c < 128 && !std::isalnum(c);
  }), title.end());
  return title;
}

Files Assets(const std::string& dir, const char* extensions)
{
  Files assets;
  for (const auto& file : DirectoryFiles(dir, extensions))
  {
    const auto key = Key(Stem(file.second));
    // Retain ambiguous names as unmatched.
    if (!assets.emplace(key, dir + "\\" + file.second).second)
      assets[key].clear();
  }
  return assets;
}

void LoadFields(CFileItem& game, const std::string& synopsis)
{
  FILE* input = fopen(synopsis.c_str(), "rb");
  if (!input)
    return;
  char line[1024];
  for (int i = 0; i < 24 && fgets(line, sizeof(line), input); ++i)
  {
    std::string field(line);
    if (field.compare(0, 3, "___") == 0)
      break;
    auto at = field.find(':');
    if (at == std::string::npos)
      continue;
    auto value = field.substr(at + 1);
    StringUtils::Trim(value);
    field.resize(at);
    if (field == "Genre")
    {
      StringUtils::Replace(value, " > ", ", ");
      game.SetProperty("game.genre", value);
    }
    else if (field == "Release Year" && value.size() == 4 && value != "1601" &&
             value.find_first_not_of("0123456789") == std::string::npos)
      game.SetProperty("game.year", value);
    else if (field == "Developer") game.SetProperty("game.developer", value);
    else if (field == "Publisher") game.SetProperty("game.publisher", value);
    else if (field == "Players") game.SetProperty("game.players", value);
    else if (field == "Region") game.SetProperty("game.region", value);
  }
  fclose(input);
}

// Surreal64 names its artwork after the first cartridge CRC. Its ROM filenames
// are configurable and often include the selected emulator and plugin versions.
struct Cartridge
{
  std::string crc, title;
};
std::map<std::string, Cartridge> CartridgeNames(const std::string& ini)
{
  std::map<std::string, Cartridge> names;
  FILE* input = fopen(ini.c_str(), "rb");
  if (!input) return names;
  std::string crc, file;
  char buffer[1024];
  while (fgets(buffer, sizeof(buffer), input))
  {
    std::string line(buffer);
    StringUtils::Trim(line);
    if (line.empty()) continue;
    if (line[0] == '[')
    {
      crc.clear();
      file.clear();
      if (line.size() > 10 && line[9] == '-' &&
          line.find_first_not_of("0123456789ABCDEFabcdef", 1) == 9)
        crc = line.substr(1, 8);
    }
    else if (!crc.empty() && StringUtils::StartsWith(line, "Game Name="))
    {
      file = StringUtils::ToLower(line.substr(10));
      names[file] = {crc, {}};
    }
    else if (!file.empty() && StringUtils::StartsWith(line, "Alternate Title="))
    {
      auto title = line.substr(16);
      title.resize(title.find(" (") == std::string::npos ? title.size() : title.find(" ("));
      names[file].title = title;
    }
  }
  fclose(input);
  return names;
}

struct GameMap : std::map<std::string, CFileItemPtr>
{
  GameWallIndex* index{};
  std::function<bool()> onRecord;
};
using History = std::map<std::string, std::string>;

struct PortOrigin
{
  std::string title, platform;
};

using Ports = std::map<std::string, PortOrigin>;
Ports InstalledPorts()
{
  Ports ports;
  for (char drive : {'E','F','G'})
    ports.emplace(std::string(1, drive + ('a' - 'A')) + ":\\games\\perfect dark x\\default.xbe",
                  PortOrigin{"Perfect Dark", "Nintendo 64"});
  CXBMCTinyXML document;
  if (document.LoadFile("special://profile/game-ports.xml") && document.RootElement())
    for (auto* node = document.RootElement()->FirstChildElement("port"); node; node = node->NextSiblingElement("port"))
    {
      const char* path = node->Attribute("path");
      const char* title = node->Attribute("title");
      const char* platform = node->Attribute("originalConsole");
      if (path && title && *title && platform && *platform && URIUtils::IsDOSPath(path) &&
          URIUtils::HasExtension(path, ".xbe"))
        ports[StringUtils::ToLower(std::string(path))] = {title, platform};
    }
  return ports;
}

std::string TitleKey(const std::string& platform, const std::string& name)
{
  if (platform == "Super Nintendo") return "snes/" + Key(name);
  if (platform == "Nintendo 64") return "n64/" + StringUtils::ToLower(name);
  return StringUtils::ToLower(platform) + "/" + StringUtils::ToLower(name);
}

// A small, precomputed fallback index covers game installations whose own
// cached metadata may lack artwork. Reading it once avoids FTP or directory
// enumeration when a user opens the wall or changes a filter.
Files ReadPathIndex(const std::string& name)
{
  Files result;
  const auto path = CSpecialProtocol::TranslatePath("special://profile/" + name);
  std::unique_ptr<FILE, decltype(&fclose)> input(fopen(path.c_str(), "rb"), fclose);
  char line[2048];
  while (input && fgets(line, sizeof(line), input.get()))
  {
    std::string row(line);
    StringUtils::TrimRight(row, "\r\n");
    const auto fields = StringUtils::Split(row, "\t");
    if (fields.size() == 2 && URIUtils::IsDOSPath(fields[0]) && URIUtils::IsDOSPath(fields[1]))
      result.emplace(StringUtils::ToLower(fields[0]), fields[1]);
  }
  return result;
}

// SNES9XBox 1.53 keeps one folder per ROM stem under E:\SAVES\SNES9XBOX. It
// writes the .stg/.key/.keh settings on first launch, so only a battery save
// (.sav/.srm) or a state (.tt0-.tt9) counts as a save. About 15 folders on the
// test console, listed once for each index check.
constexpr char SnesSaveRoot[] = "E:\\SAVES\\SNES9XBOX\\";
constexpr char HasSaveFeature[] = "Has a save";
std::mutex snesSavesMutex;
std::mutex platformCountsMutex;
std::map<std::string, int> platformCounts;
bool platformCountsReady = false;
std::set<std::string> snesSaves;

std::string ReadSnesSaves()
{
  std::set<std::string> saved;
  size_t signature = 0;
  WIN32_FIND_DATA folder{};
  auto search = FindFirstFileA((std::string(SnesSaveRoot) + "*").c_str(), &folder);
  if (search != INVALID_HANDLE_VALUE)
  {
    do
    {
      if (!(folder.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || folder.cFileName[0] == '.')
        continue;
      const std::string dir = std::string(SnesSaveRoot) + folder.cFileName + "\\";
      WIN32_FIND_DATA file{};
      auto inner = FindFirstFileA((dir + "*").c_str(), &file);
      if (inner == INVALID_HANDLE_VALUE)
        continue;
      do
      {
        const std::string name = file.cFileName;
        const auto ext = StringUtils::ToLower(URIUtils::GetExtension(name));
        const bool state = ext.size() == 4 && ext.compare(0, 3, ".tt") == 0 && std::isdigit(ext[3]);
        if ((file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || (!file.nFileSizeLow && !file.nFileSizeHigh) ||
            !(state || ext == ".sav" || ext == ".srm") ||
            !StringUtils::EqualsNoCase(Stem(name), folder.cFileName))
          continue;
        auto stem = std::string(folder.cFileName);
        StringUtils::ToLower(stem);
        if (saved.insert(stem).second)
          signature = signature * 31 + std::hash<std::string>()(stem);
        break;
      } while (FindNextFileA(inner, &file));
      FindClose(inner);
    } while (FindNextFileA(search, &folder));
    FindClose(search);
  }
  const auto count = saved.size();
  {
    std::lock_guard lock(snesSavesMutex);
    snesSaves = std::move(saved);
  }
  return StringUtils::Format("|snes-saves:{}:{:x}", count, signature);
}

// Only the standalone emulator's own snesroms folder maps to those saves,
// the same rule the resume prompt uses.
bool HasSnesSave(const CFileItem& item, const std::string& platform)
{
  if (platform != "Super Nintendo")
    return false;
  const auto emulator = item.GetProperty("snes.emulator").asString();
  if (emulator.empty() || !StringUtils::EqualsNoCase(URIUtils::GetDirectory(item.GetPath()),
                                                     URIUtils::GetDirectory(emulator) + "snesroms\\"))
    return false;
  auto stem = Stem(URIUtils::GetFileName(item.GetPath()));
  StringUtils::ToLower(stem);
  std::lock_guard lock(snesSavesMutex);
  return snesSaves.count(stem) > 0;
}

void AddSaveFeature(CFileItem& tile)
{
  const auto features = tile.GetProperty("game.features").asString();
  if (features.find(HasSaveFeature) == std::string::npos)
    tile.SetProperty("game.features", features.empty() ? std::string(HasSaveFeature)
                                                       : features + ", " + HasSaveFeature);
}

void MergeVersion(GameMap& games, const std::string& key, const CFileItemPtr& item,
                const std::string& platform, const std::string& method, const History& history)
{
  if (!item->HasArt("boxfront") && !item->HasArt("poster"))
  {
    static const Files artwork = ReadPathIndex("cartridge-art.tsv");
    auto found = artwork.find(StringUtils::ToLower(item->GetPath()));
    if (found != artwork.end())
      for (const auto* type : {"poster", "boxfront", "thumb", "icon"})
        item->SetArt(type, found->second);
  }
  // Standalone and native games do not necessarily have an emulators.tsv row.
  static const Files previews = ReadPathIndex("game-previews.tsv");
  const auto preview = previews.find(StringUtils::ToLower(item->GetPath()));
  if (preview != previews.end())
    item->SetProperty("game.preview", preview->second);
  auto played = item->GetProperty("game.lastplayed").asString();
  const auto when = history.find(StringUtils::ToLower(item->GetPath()));
  if (when != history.end()) played = std::max(played, when->second);
  auto inserted = games.emplace(key, item);
  auto& tile = inserted.first->second;
#ifdef KODI_XODK_APPLICATION
  if (method == "Emulated")
    KODI::Xbox::NativePorts::Discover(*tile, *item, platform);
#endif
  if (inserted.second)
  {
    tile->SetProperty("game.platform", platform);
    tile->SetProperty("game.primarymethod", method);
    tile->SetProperty("game.method", method);
  }
  else
  {
    if (!tile->HasArt("poster") && item->HasArt("poster"))
    {
      for (const auto* type : {"poster", "boxfront", "thumb", "icon"})
        tile->SetArt(type, item->GetArt("poster"));
    }
    // A generated Surreal64 entry may resolve to the very cartridge and core
    // already found by the standalone scan. Keep its art and a single launch.
    if (platform == "Nintendo 64" && item->GetProperty("game.launchmode").asString() == "surreal64" &&
        StringUtils::EqualsNoCase(tile->GetPath(), item->GetPath()) &&
        StringUtils::EqualsNoCase(tile->GetProperty("snes.emulator").asString(),
                                  item->GetProperty("snes.emulator").asString()) &&
        StringUtils::EqualsNoCase(tile->GetProperty("n64.crc").asString(),
                                  item->GetProperty("n64.crc").asString()))
    {
      tile->SetProperty("game.launchmode", "surreal64");
      return;
    }
    auto variants = tile->GetProperty("game.other");
    CVariant version(CVariant::VariantTypeObject);
    version["path"] = item->GetPath();
    version["method"] = method;
    if (tile->GetProperty("game.mamebadge").asBoolean() &&
        !item->GetProperty("game.mamebadge").asBoolean())
      tile->ClearProperty("game.mamebadge");
    if (item->HasProperty("game.launchername"))
      version["launcherName"] = item->GetProperty("game.launchername");
    version["emulator"] = item->GetProperty("snes.emulator");
    version["preview"] = item->GetProperty("game.preview");
    version["launchMode"] = item->GetProperty("game.launchmode");
    version["crc"] = item->GetProperty("n64.crc");
    variants.push_back(version);
    tile->SetProperty("game.other", variants);
    const auto methods = tile->GetProperty("game.method").asString();
    const auto values = StringUtils::Split(methods, " / ");
    if (std::find(values.begin(), values.end(), method) == values.end())
      tile->SetProperty("game.method", methods + " / " + method);
  }
  if (played > tile->GetProperty("game.lastplayed").asString())
    tile->SetProperty("game.lastplayed", played);
  if (HasSnesSave(*item, platform))
    AddSaveFeature(*tile);
}

void ApplyWallArt(const CFileItemPtr& game, const Files& repaired)
{
  const auto cover = repaired.find(StringUtils::ToLower(game->GetPath()));
  if (cover != repaired.end())
  {
    // A saved stock thumbnail can predate the upgrade to 128 MiB. Prefer
    // the paired poster discovered by the Xbox install scan, never another
    // game's artwork or a replacement for an explicitly chosen custom file.
    const auto& saved = cover->second;
    const auto& icon = game->GetArt("icon");
    const bool paired = StringUtils::EndsWithNoCase(saved, "\\_resources\\artwork\\poster_small.jpg") &&
                        StringUtils::EqualsNoCase(URIUtils::GetDirectory(icon), URIUtils::GetDirectory(saved)) &&
                        StringUtils::EqualsNoCase(Stem(URIUtils::GetFileName(icon)), "poster") &&
                        URIUtils::HasExtension(icon, ".jpg|.jpeg|.png");
    const bool usePoster = paired && XFILE::CFile::Exists(icon);
    if (usePoster || XFILE::CFile::Exists(saved))
    {
      const std::string path = usePoster ? icon : saved;
      for (const char* type : {"boxfront", "poster", "thumb", "icon"})
        game->SetArt(type, path);
      game->SetArt("wall", CTextureUtils::GetWrappedImageURL(path, "gamewall"));
    }
  }
  const auto icon = game->GetArt("icon");
  if (!game->HasArt("wall") && URIUtils::IsDOSPath(icon) &&
      URIUtils::HasExtension(icon, ".png|.jpg|.jpeg"))
    game->SetArt("wall", CTextureUtils::GetWrappedImageURL(icon, "gamewall"));
}

void AddVersion(GameMap& games, const std::string& key, const CFileItemPtr& item,
                const std::string& platform, const std::string& method, const History& history)
{
  if (!games.index)
  {
    MergeVersion(games, key, item, platform, method, history);
    return;
  }
  GameMap one;
  // Abort before publication. Closing the uncommitted SQLite connection
  // rolls the index back, including its previous generation stamp.
  if (games.onRecord && !games.onRecord())
    throw std::runtime_error("Games index canceled");
  if (auto existing = games.index->Find(key))
    one.emplace(key, existing);
  MergeVersion(one, key, item, platform, method, history);
  games.index->Store(key, *one.begin()->second);
}

constexpr char NesPlatform[] = "Nintendo (NES)";

std::string NesTitle(const std::string& path, const std::string& filename)
{
  // CoinOPS archive names are machine identifiers. The first ZIP member usually
  // carries the human-readable cartridge title. Read only its local header.
  std::string title;
  if (FILE* zip = fopen(path.c_str(), "rb"))
  {
    unsigned char header[30];
    if (fread(header, 1, sizeof(header), zip) == sizeof(header) && memcmp(header, "PK\x03\x04", 4) == 0)
    {
      const unsigned length = header[26] | (header[27] << 8);
      char member[256];
      if (length > 0 && length < sizeof(member) && fread(member, 1, length, zip) == length)
      {
        const std::string name(member, length);
        if (URIUtils::HasExtension(name, ".nes|.fds|.unf|.unif"))
          title = Stem(URIUtils::GetFileName(name));
      }
    }
    fclose(zip);
  }
  if (title.empty()) title = Stem(filename.substr(4));
  const auto tags = title.find(" [");
  if (tags != std::string::npos) title.resize(tags);
  for (const char* region : {" (U)", " (J)", " (E)", " (W)", " (USA)", " (Europe)", " (Japan)"})
    StringUtils::Replace(title, region, "");
  return title;
}

void ReadNesGames(CFileItemList& items, const CFileItemList::ItemVisitor& visit = {})
{
  items.SetPath("consoles://library/nes/");
  const auto covers = CSpecialProtocol::TranslatePath("special://profile/nes-covers/");
  const auto images = DirectoryFiles(covers, ".jpg|.png");
  const auto wallDir = CSpecialProtocol::TranslatePath("special://profile/nes-wall/");
  const auto wallImages = DirectoryFiles(wallDir, ".jpg");
  auto applyCover = [&](CFileItem& item) {
    const auto stem = StringUtils::ToLower(Stem(URIUtils::GetFileName(item.GetPath())));
    const auto wall = wallImages.find(stem + ".jpg");
    if (wall != wallImages.end())
      item.SetArt("wall", URIUtils::AddFileToFolder(wallDir, wall->second));
    for (const char* extension : {".jpg", ".png"})
    {
      const auto image = images.find(stem + extension);
      if (image == images.end()) continue;
      const auto path = URIUtils::AddFileToFolder(covers, image->second);
      for (const char* type : {"poster", "boxfront", "thumb", "icon"}) item.SetArt(type, path);
      break;
    }
  };
  if (visit && items.VisitCache(NesIndexCache, [&](const auto& item) { applyCover(*item); visit(item); })) return;
  if (!visit && items.Load(NesIndexCache))
  {
    for (const auto& item : items) applyCover(*item);
    return;
  }
  for (char drive : {'E','F','G'})
  {
    const auto root = std::string(1, drive) + ":\\Emulators\\";
    WIN32_FIND_DATA directory{};
    const auto search = FindFirstFileA((root + "*").c_str(), &directory);
    if (search == INVALID_HANDLE_VALUE) continue;
    do
    {
      if (!(directory.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || directory.cFileName[0] == '.') continue;
      const auto base = root + directory.cFileName + "\\";
      const auto core = base + "NEScore.xbe";
      if (!XFILE::CFile::Exists(core)) continue;
      for (const std::string folder : {"romsConsoles\\NES", "NES1stcore", "NES2ndcore"})
      {
        const auto emulator = folder == "NES2ndcore" ? base + "defaultNES2.xbe" : core;
        if (!XFILE::CFile::Exists(emulator)) continue;
        const auto dir = base + folder + "\\";
        for (const auto& entry : DirectoryFiles(dir, ".zip|.nes|.fds"))
        {
          if (!StringUtils::StartsWithNoCase(entry.second, "NES_")) continue;
          const auto path = dir + entry.second;
          auto item = std::make_shared<CFileItem>(path, false);
          item->SetLabel(NesTitle(path, entry.second));
          item->SetLabelPreformatted(true);
          item->SetProperty("snes.emulator", emulator);
          item->SetArt("icon", "DefaultProgram.png");
          applyCover(*item);
          if (visit) visit(item); else items.Add(item);
        }
      }
    } while (FindNextFileA(search, &directory));
    FindClose(search);
  }
  if (!visit) items.Save(NesIndexCache);
}
bool ReadSnesGames(CFileItemList& items, const CFileItemList::ItemVisitor& visit)
{
  items.SetPath("consoles://library/snes/");
  items.SetCacheToDisc(CFileItemList::CACHE_NEVER);
  if (visit && items.VisitCache(SnesIndexCache, visit)) return true;
  if (!visit && items.Load(SnesIndexCache))
    return true;
  items.SetLabel("Super Nintendo");
  items.SetProperty("wall.platform", "Super Nintendo");
  items.SetContent("games");
  for (const char drive : {'E','F','G'})
  {
    const auto base = std::string(1, drive) + ":\\Emulators\\Snes\\";
    const auto exe = base + "default.xbe";
    if (!XFILE::CFile::Exists(exe))
      continue;
    auto covers = Assets(base + "artwork\\boxart", ".png|.jpg|.jpeg");
    auto notes = Assets(base + "synopsis", ".txt");
    for (const auto& entry : DirectoryFiles(base + "snesroms", ".sfc|.smc|.zip|.fig|.swc"))
    {
      const auto name = Stem(entry.second);
      auto key = Key(name);
      // Some artwork sets explicitly number the first installment, e.g. ActRaiser I.
      if (!covers.count(key) && !notes.count(key) && covers.count(key + "1") && notes.count(key + "1"))
        key += "1";
      auto item = std::make_shared<CFileItem>(base + "snesroms\\" + entry.second, false);
      item->SetLabel(name);
      item->SetLabelPreformatted(true);
      item->SetProperty("snes.emulator", exe);
      item->SetArt("icon", "DefaultProgram.png");
      if (!covers[key].empty())
        for (const auto* art : {"icon", "thumb", "boxfront"})
          item->SetArt(art, covers[key]);
      if (!notes[key].empty())
      {
        item->SetProperty("snes.synopsis", notes[key]);
        LoadFields(*item, notes[key]);
      }
      if (visit) visit(item); else items.Add(item);
    }
  }
  if (!visit) CLog::Log(LOGDEBUG, "Super Nintendo indexed {} ROMs", items.Size());
  if (!visit) items.Save(SnesIndexCache);
  return true;
}
void AddCartridges(GameMap& games, const History& history, bool recent)
{
  CFileItemList cartridges("consoles://library/n64/");
  auto accept = [&](const CFileItemPtr& item) {
    if (recent && item->GetProperty("n64.crc").asString() != "DDF460CC" &&
        !history.count(StringUtils::ToLower(item->GetPath()))) return;
    AddVersion(games, TitleKey("Nintendo 64", item->GetLabel()), item, "Nintendo 64", "Emulated", history);
  };
  const bool stream = recent || games.index;
  if (stream && cartridges.VisitCache(N64IndexCache, accept)) return;
  if (stream || !cartridges.Load(N64IndexCache))
  {
    for (char drive : {'E','F','G'})
    {
      const auto base = std::string(1, drive) + ":\\Emulators\\Surreal64CE B6.0\\";
      if (!XFILE::CFile::Exists(base + "default.xbe")) continue;
      const auto names = CartridgeNames(base + "Surreal.ini");
      const auto covers = DirectoryFiles(base + "Media\\Cbagys3DArt", ".png");
      for (const auto& entry : DirectoryFiles(base + "Roms", ".zip|.n64|.z64|.v64"))
      {
        const auto path = base + "Roms\\" + entry.second;
        auto name = Stem(entry.second);
        const auto it = names.find(StringUtils::ToLower(std::as_const(name)));
        const std::string crc = it == names.end() ? "" : it->second.crc;

        if (it != names.end() && !it->second.title.empty()) name = it->second.title;
        auto item = std::make_shared<CFileItem>(path, false);
        item->SetLabel(name);
        item->SetLabelPreformatted(true);
        item->SetProperty("snes.emulator", base + "default.xbe");
        item->SetProperty("n64.crc", crc);
        if (!crc.empty()) item->SetProperty("snes.synopsis", base + "Media\\Synopsis\\" + crc + ".txt");
        const auto cover = covers.find(StringUtils::ToLower(crc) + ".png");
        if (!crc.empty()) item->SetProperty("game.preview", base + "Media\\Movies\\" + crc + ".xmv");
        if (cover != covers.end())
          for (const char* art : {"thumb","icon","boxfront","poster"})
            item->SetArt(art, base + "Media\\Cbagys3DArt\\" + cover->second);
        if (stream) accept(item); else cartridges.Add(item);
      }
    }
    if (!stream) cartridges.Save(N64IndexCache);
  }
  for (const auto& item : cartridges) accept(item);
}

// Import the compact catalog in a sequential read. Enumerating thousands of
// files or checking their artwork belongs to indexing, outside of the wall.
void AddIndexedEmulators(GameMap& games, const History& history, bool recent, const std::string& wanted)
{
  const auto catalog = CSpecialProtocol::TranslatePath("special://profile/emulators.tsv");
  std::unique_ptr<FILE, decltype(&fclose)> file(fopen(catalog.c_str(), "rb"), fclose);
  if (!file) return;
  char line[4096];
  while (fgets(line, sizeof(line), file.get()))
  {
    if (!wanted.empty() && (strncmp(line, wanted.c_str(), wanted.size()) != 0 || line[wanted.size()] != '\t'))
      continue;
    std::string row(line);
    StringUtils::TrimRight(row, "\r\n");
    const auto fields = StringUtils::Split(row, "\t");
    if (fields.size() != 7) continue;
    const auto& platform = fields[0];
    const auto& name = fields[1];
    const auto& path = fields[2];
    const auto& emulator = fields[3];
    constexpr char surrealPrefix[] = "surreal64:";
    constexpr size_t crcStart = sizeof(surrealPrefix) - 1;
    const bool surreal = fields[4].size() == crcStart + 8 && StringUtils::StartsWith(fields[4], surrealPrefix) &&
                        fields[4].find_first_not_of("0123456789abcdefABCDEF", crcStart) == std::string::npos;
    if (name.empty() || !URIUtils::IsDOSPath(path) || !URIUtils::IsDOSPath(emulator) ||
        (!surreal && fields[4] != "absolute" && fields[4] != "relative" && fields[4] != "id" && fields[4] != "pointer" && !StringUtils::StartsWith(fields[4], "mame2026:"))) continue;
    if (recent && !history.count(StringUtils::ToLower(path))) continue;
    auto item = std::make_shared<CFileItem>(path, false);
    item->SetLabel(name);
    item->SetLabelPreformatted(true);
    item->SetProperty("snes.emulator", emulator);
    item->SetProperty("game.launchmode", surreal ? "surreal64" : fields[4]);
    if (surreal) item->SetProperty("n64.crc", fields[4].substr(crcStart));
    // This launch contract is emitted only for the fingerprinted 2026 driver table.
    if (platform == "Arcade" && StringUtils::StartsWith(fields[4], "mame2026:") &&
        StringUtils::EqualsNoCase(URIUtils::GetFileName(emulator), "MAMEoX.xbe"))
    {
      item->SetProperty("game.launchername", "MAMEoXtras 2026");
      item->SetProperty("game.mamebadge", true);
    }
    if (!fields[6].empty()) item->SetProperty("game.preview", fields[6]);
    if (!fields[5].empty())
    {
      const auto art = CSpecialProtocol::TranslatePath(fields[5]);
      item->SetArt("icon", art);
      item->SetArt("poster", art);
      item->SetArt("boxfront", art);
    }
    else item->SetArt("icon", "DefaultProgram.png");
    AddVersion(games, TitleKey(platform, name), item, platform, "Emulated", history);
  }
}

// OpenBOR packs install each fan game as its own program in <drive>:\OpenBOR\<folder>,
// with the game's PAK in Paks. The pack's launcher keeps a proper name, a cover and a
// clip for each game in Launcher\- Dragon Media\<name>. Most of those names match the
// folder; for the rest, the launcher's shortcut program ends with the game's path.
std::string OpenBorKey(const std::string& name)
{
  std::string key;
  for (unsigned char c : name)
    if (std::isalnum(c)) key += static_cast<char>(std::tolower(c));
  return key;
}

std::string OpenBorTitle(std::string name)
{
  if (StringUtils::StartsWithNoCase(name, "XBOX_XBOR_")) name.erase(0, 10);
  std::string title;
  for (size_t i = 0; i < name.size(); ++i)
  {
    const unsigned char c = name[i], before = i ? name[i - 1] : ' ';
    if (i && ((std::isupper(c) && std::islower(before)) || (std::isdigit(c) && std::isalpha(before))))
      title += ' ';
    title += c == '_' ? ' ' : static_cast<char>(c);
  }
  return title;
}

std::string OpenBorShortcutTarget(const std::string& shortcut)
{
  std::unique_ptr<FILE, decltype(&fclose)> file(fopen(shortcut.c_str(), "rb"), fclose);
  if (!file || fseek(file.get(), 0, SEEK_END) != 0) return {};
  const long size = ftell(file.get());
  if (size <= 0 || size > 256 * 1024) return {};
  const long start = std::max(0L, size - 32768L);
  std::string tail(static_cast<size_t>(size - start), '\0');
  if (fseek(file.get(), start, SEEK_SET) != 0) return {};
  tail.resize(fread(&tail[0], 1, tail.size(), file.get()));
  StringUtils::ToLower(tail);
  const auto folder = tail.find(":\\openbor\\");
  if (folder == std::string::npos || folder == 0) return {};
  const auto end = tail.find(".xbe", folder);
  return end == std::string::npos ? std::string() : tail.substr(folder - 1, end + 4 - (folder - 1));
}

bool IsFolder(const std::string& path)
{
  const auto attributes = GetFileAttributesA(path.c_str());
  return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool IsFile(const std::string& path)
{
  const auto attributes = GetFileAttributesA(path.c_str());
  return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

void AddOpenBorGames(GameMap& games, const History& history, bool recent,
                     const std::set<std::string>& installed, char drive)
{
  struct Game
  {
    std::string path, title, art, preview;
  };
  const std::string root = std::string(1, drive) + ":\\OpenBOR\\";
  std::map<std::string, Game> found;
  std::map<std::string, std::string> byName;
  WIN32_FIND_DATA entry{};
  auto search = FindFirstFileA((root + "*").c_str(), &entry);
  if (search == INVALID_HANDLE_VALUE) return;
  do
  {
    if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || entry.cFileName[0] == '.') continue;
    const std::string folder = entry.cFileName;
    const auto path = root + folder + "\\default.xbe";
    if (!IsFolder(root + folder + "\\Paks") || !IsFile(path)) continue;
    const auto key = StringUtils::ToLower(path);
    found[key] = {path, OpenBorTitle(folder), {}, {}};
    byName[OpenBorKey(OpenBorTitle(folder))] = key;
  } while (FindNextFileA(search, &entry));
  FindClose(search);
  if (found.empty()) return;

  const auto media = root + "Launcher\\- Dragon Media\\";
  search = FindFirstFileA((media + "*").c_str(), &entry);
  if (search != INVALID_HANDLE_VALUE)
  {
    do
    {
      if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || entry.cFileName[0] == '.') continue;
      const std::string name = entry.cFileName;
      const auto dir = media + name + "\\";
      const auto named = byName.find(OpenBorKey(name));
      const auto game = found.find(named != byName.end() ? named->second
                                                         : OpenBorShortcutTarget(dir + "default.xbe"));
      if (game == found.end()) continue;
      game->second.title = name;
      if (IsFile(dir + "FolderArt.jpg")) game->second.art = dir + "FolderArt.jpg";
      if (IsFile(dir + "FolderArt.xmv")) game->second.preview = dir + "FolderArt.xmv";
    } while (FindNextFileA(search, &entry));
    FindClose(search);
  }

  for (const auto& [key, game] : found)
  {
    if (installed.count(key) || (recent && !history.count(key))) continue;
    auto item = std::make_shared<CFileItem>(game.path, false);
    item->SetLabel(game.title);
    item->SetLabelPreformatted(true);
    if (!game.art.empty())
      for (const char* type : {"icon", "thumb", "poster", "boxfront"}) item->SetArt(type, game.art);
    else
      item->SetArt("icon", "DefaultProgram.png");
    if (!game.preview.empty()) item->SetProperty("game.preview", game.preview);
    AddVersion(games, TitleKey("OpenBOR", game.title), item, "OpenBOR", "Xbox native", history);
  }
}

// Home and Programs ask for two views of the same installation list. Keep a
// one-use snapshot only on consoles with space to prepare the full wall.
std::mutex wallMutex;
std::vector<CFileItemPtr> preparedWall;
std::vector<CFileItemPtr> firstGamePage;
std::string firstPageContext;
int firstPageTotal = 0;
std::weak_ptr<CFileItem> activeLibraryItem;
std::string preparedContext;
std::chrono::steady_clock::time_point preparedAt;
std::set<std::string> lastPlatforms;
std::string platformContext;
std::vector<std::string> warmCovers;

// Keep just the last collection while Programs is open. The picker can return
// to it without rebuilding every CFileItem. Source locks and scans participate
// in CacheContext; also check the profile files used by the mixed catalog.
std::string collectionPath, collectionContext;
std::unique_ptr<CFileItemList> collectionItems;
bool collectionOrderVerified = false;
std::chrono::steady_clock::time_point collectionRead;
std::atomic<bool> collectionOnHome{false};
std::chrono::steady_clock::time_point nextHomeMemoryCheck;

std::string CollectionContext()
{
  auto context = XFILE::CXboxGamesDirectory::CacheContext();
  for (const auto* name : {"emulators.tsv", "cartridge-art.tsv", "game-ports.xml"})
  {
    struct __stat64 st{};
    if (XFILE::CFile::Stat(std::string("special://profile/") + name, &st) == 0)
      context += StringUtils::Format("|{}:{}:{}", name, st.st_size, st.st_mtime);
  }
  return context;
}



}

void ClearGameCollectionSnapshot()
{
  collectionOnHome = false;
  std::lock_guard<std::mutex> lock(wallMutex);
  collectionOrderVerified = false;
  collectionItems.reset();
  firstGamePage.clear();
  collectionPath.clear();
  collectionContext.clear();
  preparedWall.clear();
  lastPlatforms.clear();
}

bool ReadPreparedGamePage(CFileItemList& items, int& total)
{
  if (UsePagedGameWall())
  {
    auto index = XFILE::CConsoleDirectory().OpenWallIndex(false);
    if (!index) return false;
    total = index->Count({}, false);
    ReadWallPage(*index, items, {}, false, 0, 24, {});
    return true;
  }
  const auto context = CollectionContext();
  std::lock_guard<std::mutex> lock(wallMutex);
  if (firstGamePage.empty() || firstPageContext != context ||
      std::chrono::steady_clock::now() - preparedAt >= std::chrono::minutes(2))
    return false;
  for (const auto& item : firstGamePage) items.Add(item);
  total = firstPageTotal;
  return true;
}

// Keep one existing collection for a quick round trip through Home on expanded
// consoles. The ordinary source/profile checks still run on every reopen.
void LeaveGameCollection(bool returningHome)
{
  if (returningHome)
  {
    KODI::MEMORY::MemoryStatus memory{};
    KODI::MEMORY::GetMemoryStatus(&memory);
    std::lock_guard<std::mutex> lock(wallMutex);
    if ((collectionItems || !preparedWall.empty()) && KODI::MEMORY::TitleMemoryBudget(memory) > 64 * 1024 * 1024 &&
        memory.availPhys > 24 * 1024 * 1024)
    {
      nextHomeMemoryCheck = std::chrono::steady_clock::now();
      if (!collectionItems)
        collectionRead = nextHomeMemoryCheck;
      collectionOnHome = true;
      return;
    }
  }
  ClearGameCollectionSnapshot();
}

void CheckHomeGameCollection(int activeWindow)
{
  // Check the Games index once Home first appears, so a library that changed
  // since the last boot is rebuilt before the player opens Play.
  static bool indexChecked = false;
  if (!indexChecked && activeWindow == WINDOW_HOME && UsePagedGameWall())
  {
    indexChecked = true;
    RefreshWallIndexInBackground();
  }
  if (!collectionOnHome.load(std::memory_order_relaxed))
    return;
  if (activeWindow == WINDOW_PROGRAMS)
    return;
  if (activeWindow == WINDOW_HOME)
  {
    const auto now = std::chrono::steady_clock::now();
    if (now < nextHomeMemoryCheck)
      return;
    nextHomeMemoryCheck = now + std::chrono::seconds(1);
    KODI::MEMORY::MemoryStatus memory{};
    KODI::MEMORY::GetMemoryStatus(&memory);
    std::lock_guard<std::mutex> lock(wallMutex);
    if (memory.availPhys > 24 * 1024 * 1024 &&
        now - collectionRead < std::chrono::minutes(2))
      return;
  }
  ClearGameCollectionSnapshot();
}

// Keep Kodi's sort description together with the exact order it describes.
void RememberGameCollectionOrder(const CFileItemList& displayed)
{
  std::lock_guard<std::mutex> lock(wallMutex);
  if (!collectionItems || collectionPath != displayed.GetPath() ||
      collectionItems->Size() != displayed.Size())
    return;
  std::unordered_set<const CFileItem*> members;
  for (const auto& item : *collectionItems) members.insert(item.get());
  for (const auto& item : displayed)
    if (!members.erase(item.get())) return;
  collectionItems->Assign(displayed);
  collectionOrderVerified = true;
}

// Kodi asks for a cached listing before dispatching a directory worker. Serve
// only a previously displayed, unfiltered collection from that entry point.
bool ReadDisplayedGameCollection(CFileItemList& items)
{
  const std::string path = items.GetPath();
  auto matches = [&] {
    return collectionOrderVerified && collectionItems && collectionPath == path &&
           std::chrono::steady_clock::now() - collectionRead < std::chrono::minutes(2);
  };
  {
    std::lock_guard<std::mutex> lock(wallMutex);
    if (!matches())
      return false;
  }
  const auto context = CollectionContext();
  std::lock_guard<std::mutex> lock(wallMutex);
  if (!matches() || collectionContext != context)
    return false;
  items.Assign(*collectionItems);
  collectionOnHome = false;
  return true;
}

bool IsGameCollection(const std::string& path)
{
  return path == "consoles://library/" || path == "consoles://platforms/all/" || path == "consoles://platforms/get/" ||
         StringUtils::StartsWith(path, "consoles://platforms/system/");
}

std::string GameReturnFolder()
{
  CXBMCTinyXML doc;
  if (doc.LoadFile(SnesReturnFile) && doc.RootElement())
  {
    const char* folder = doc.RootElement()->Attribute("collection");
    if (folder && IsGameCollection(folder)) return folder;
  }
  return "consoles://library/";
}

void ReadWallPage(GameWallIndex& db, CFileItemList& items, const std::string& platform,
                  bool descending, int offset, int limit, const WallFilters& filters)
{
  const auto repaired = ReadGameCoverChoices();
  db.Visit(platform, false, descending, offset, limit, [&](const auto& game) {
    ApplyWallArt(game, repaired);
    items.Add(game);
    return true;
  }, filters);
}

int GameWallPageSize()
{
  // About 1.4 KB per game item: a 2,175-game console costs about 3 MB.
  static const int size = [] {
    KODI::MEMORY::MemoryStatus memory{};
    KODI::MEMORY::GetMemoryStatus(&memory);
    return KODI::MEMORY::TitleMemoryBudget(memory) >= 96ULL * 1024 * 1024 ? 1 << 20 : 84;
  }();
  return size;
}

bool UsePagedGameWall()
{
  // Page the wall from its on-disk index on every console. Measured on a
  // 128 MiB Xbox, keeping the whole collection in memory cost about 15 MB,
  // leaked about 0.5 MB per trip through the sections and made a warm
  // Xbox wall open in 2.6 s; the paged index opens it in 0.55 s.
  return true;
}

namespace
{
// Two copies of the index. The GUI reads the current one while a rebuild
// writes the other, then the choice flips. The choice file survives reboots.
constexpr const char* WallIndexFiles[2] = {"play-library-v1.db", "play-library-v1b.db"};
constexpr char WallIndexChoice[] = "special://profile/play-library-current.txt";
std::mutex wallIndexFileMutex;
int wallIndexFile = -1;
std::atomic<bool> wallIndexRefreshing{false};

int CurrentWallIndexFile()
{
  std::lock_guard lock(wallIndexFileMutex);
  if (wallIndexFile < 0)
  {
    char choice = 'a';
    XFILE::CFile file;
    if (file.Open(WallIndexChoice))
    {
      if (file.Read(&choice, 1) != 1)
        choice = 'a';
      file.Close();
    }
    wallIndexFile = choice == 'b' ? 1 : 0;
  }
  return wallIndexFile;
}

void UseWallIndexFile(int index)
{
  {
    std::lock_guard lock(wallIndexFileMutex);
    wallIndexFile = index;
  }
  XFILE::CFile file;
  if (file.OpenForWrite(WallIndexChoice, true))
  {
    file.Write(index ? "b" : "a", 1);
    file.Close();
  }
}

// Name what changed since the last build, so a rebuild in the log has a cause.
void LogWallIndexChange(const std::string& before, const std::string& after)
{
  if (before.empty())
  {
    CLog::Log(LOGNOTICE, "Games index: no complete index yet");
    return;
  }
  const auto parts = [](const std::string& text) {
    std::set<std::string> out;
    for (const auto& line : StringUtils::Split(text, "\n"))
      for (const auto& part : StringUtils::Split(line, "|"))
        out.insert(part);
    return out;
  };
  const auto old = parts(before);
  int shown = 0;
  for (const auto& part : parts(after))
    if (!old.count(part) && shown++ < 4)
      CLog::Log(LOGNOTICE, "Games index changed: {}", part);
}

std::string WallIndexGeneration(bool& ignoreArticles)
{
  auto generation = XFILE::CXboxGamesDirectory::CacheContext(true);
  for (const char* path : {"special://profile/emulators.tsv", "special://profile/cartridge-art.tsv",
                           "special://profile/game-previews.tsv", "special://profile/game-ports.xml",
                           "special://database/XboxGameMetadata.db", "special://database/MyPrograms1.db",
                           "special://profile/native-releases.json", "E:\\Homebrew", "F:\\Homebrew", "G:\\Homebrew"})
  {
    struct __stat64 st{};
    if (XFILE::CFile::Stat(path, &st) == 0)
      generation += StringUtils::Format("|{}:{}:{}", path, st.st_size, st.st_mtime);
  }
  // The drive doesn't date a folder when something is added inside it, so list
  // the OpenBOR game folders themselves: about 200 names, read in well under a second.
  for (char drive : {'E','F','G'})
  {
    const std::string root = std::string(1, drive) + ":\\OpenBOR\\";
    WIN32_FIND_DATA entry{};
    auto search = FindFirstFileA((root + "*").c_str(), &entry);
    if (search == INVALID_HANDLE_VALUE) continue;
    size_t folders = 0, names = 0;
    do
      if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
      {
        ++folders;
        names = names * 31 + std::hash<std::string>()(entry.cFileName);
      }
    while (FindNextFileA(search, &entry));
    FindClose(search);
    generation += StringUtils::Format("|{}:{}:{:x}", root, folders, names);
  }
  generation += ReadSnesSaves();
  ignoreArticles = CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool(
      CSettings::SETTING_FILELISTS_IGNORETHEWHENSORTING);
  generation += ignoreArticles ? "|articles:" + g_langInfo.GetEnglishLanguageName() : "|titles";
#ifdef KODI_XODK_APPLICATION
  generation += KODI::Xbox::NativePorts::LibraryContext();
#endif
  return generation;
}
} // namespace

void RefreshWallIndexInBackground()
{
  if (wallIndexRefreshing.exchange(true))
    return;
  // A dedicated low-priority worker, so the long build never holds one of the
  // few workers that load covers and thumbnails.
  CServiceBroker::GetJobManager()->Submit(
      [] {
        try
        {
          XFILE::CConsoleDirectory().BuildWallIndex([] { return !g_application.IsStopping(); });
        }
        catch (const std::exception& e)
        {
          CLog::Log(LOGWARNING, "Games index refresh stopped: {}", e.what());
        }
        wallIndexRefreshing = false;
      },
      CJob::PRIORITY_DEDICATED);
}

std::unique_ptr<GameWallIndex> XFILE::CConsoleDirectory::OpenWallIndex(
    bool buildIfMissing, const std::function<bool()>& onRecord)
{
  bool ignoreArticles = false;
  const auto generation = WallIndexGeneration(ignoreArticles);
  auto db = std::make_unique<GameWallIndex>(ignoreArticles, WallIndexFiles[CurrentWallIndexFile()]);
  const auto stamp = db->Stamp();
  if (stamp == generation)
    return db;
  // Never make Play wait for a rebuild. A changed game folder or settings
  // file used to rebuild the whole index first, which took 46 s on a large
  // library. Show the last complete index and build the new one behind it.
  if (!stamp.empty() && !onRecord)
  {
    RefreshWallIndexInBackground();
    return db;
  }
  if (!buildIfMissing)
    return {};
  db.reset();
  return BuildWallIndex(onRecord);
}

std::unique_ptr<GameWallIndex> XFILE::CConsoleDirectory::BuildWallIndex(
    const std::function<bool()>& onRecord)
{
  static std::mutex buildMutex;
  std::lock_guard lock(buildMutex);
  bool ignoreArticles = false;
  const auto generation = WallIndexGeneration(ignoreArticles);
  const int current = CurrentWallIndexFile();
  std::string previous;
  {
    auto db = std::make_unique<GameWallIndex>(ignoreArticles, WallIndexFiles[current]);
    previous = db->Stamp();
    if (previous == generation)
      return db;
  }
  LogWallIndexChange(previous, generation);
  const auto start = std::chrono::steady_clock::now();
  const int next = 1 - current;
  auto db = std::make_unique<GameWallIndex>(ignoreArticles, WallIndexFiles[next]);
  CLog::Log(LOGNOTICE, "Building the paged Games index");
  db->Begin();
  CFileItemList unused;
  if (!ReadDirectory(CURL("consoles://library/"), unused, {}, db.get(), onRecord))
    throw std::runtime_error("Cannot index the Games library");
  db->Finish(generation);
  UseWallIndexFile(next);
  {
    auto fresh = db->PlatformCounts();
    std::lock_guard lock(platformCountsMutex);
    platformCounts = std::move(fresh);
    platformCountsReady = true;
  }
  CLog::Log(LOGNOTICE, "Paged Games index ready in {} ms",
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start).count());
  return db;
}

bool XFILE::CConsoleDirectory::GetDirectory(const CURL& url, CFileItemList& items)
{
  try { return ReadDirectory(url, items, {}); }
  catch (const std::exception& e)
  {
    CLog::Log(LOGERROR, "Games directory {}: {}", url.GetRedacted(), e.what());
    return false;
  }
}

bool XFILE::CConsoleDirectory::ReadDirectory(const CURL& url, CFileItemList& items, const std::string& wanted, GameWallIndex* index,
                                             const std::function<bool()>& onRecord)
{
  if (!index && wanted.empty() && url.Get() == "consoles://library/" && UsePagedGameWall())
  {
    if (!ReadDirectory(CURL("consoles://platforms/all/"), items, {})) return false;
    items.SetPath(url.Get());
    return true;
  }
  if (url.GetHostName() == "platforms")
  {
    items.SetPath(url.Get());
    items.SetCacheToDisc(CFileItemList::CACHE_NEVER);
    auto route = url.GetFileName();
    URIUtils::RemoveSlashAtEnd(route);
    const bool picker = route.empty();
    const bool discovery = route == "get";
    const bool all = route == "all" || discovery;
    if (!picker && !all && !StringUtils::StartsWith(route, "system/")) return false;
    const auto platform = picker || all ? std::string{} : CURL::Decode(route.substr(7));
    std::set<std::string> platforms;
    if (picker)
    {
      const auto pickerContext = CollectionContext();
      std::lock_guard<std::mutex> lock(wallMutex);
      if (platformContext == pickerContext)
        platforms = lastPlatforms;
      if (platforms.empty() && preparedContext == pickerContext)
        for (const auto& game : preparedWall)
          platforms.insert(game->GetProperty("game.platform").asString());
    }
    bool reuse = false;
    std::string context;
    if (!picker && !UsePagedGameWall())
    {
      collectionOnHome = false;
      context = CollectionContext();
      std::lock_guard<std::mutex> lock(wallMutex);
      reuse = collectionItems && collectionPath == url.Get() && collectionContext == context &&
              std::chrono::steady_clock::now() - collectionRead < std::chrono::minutes(2);
      if (reuse)
        items.Assign(*collectionItems);
      else
      {
        collectionItems.reset();
        collectionOrderVerified = false;
        collectionPath.clear();
      }
    }
    if (UsePagedGameWall())
    {
      auto db = OpenWallIndex();
      if (picker)
      {
        auto names = db->Platforms();
        platforms.insert(names.begin(), names.end());
      }
      else
      {
        const auto repaired = ReadGameCoverChoices();
        items.SetProperty("wall.paged", !discovery);
        items.SetProperty("wall.platform", platform);
        items.SetProperty("wall.total", db->Count(platform, discovery));
        db->Visit(platform, discovery, false, 0, discovery ? -1 : GameWallPageSize(), [&](const auto& game) {
          ApplyWallArt(game, repaired);
          if (discovery) game->SetProperty("native.discovery", true);
          items.Add(game);
          return true;
        });
      }
    }
    else if (!reuse && (!picker || platforms.empty()))
    {
      CFileItemList library;
      if (!ReadDirectory(CURL("consoles://library/"), library, platform)) return false;
      for (const auto& game : library)
      {
        const auto& origin = game->GetProperty("game.platform").asString();
        if (picker) platforms.insert(origin);
        else if (discovery)
        {
          if (!game->HasProperty("native.availability")) continue;
          // The Get games badge and priority belong only to this collection.
          auto entry = std::make_shared<CFileItem>(*game);
          entry->SetProperty("native.discovery", true);
          items.Add(entry);
        }
        else if (all || platform == origin) items.Add(game);
      }
      // A cold picker has just paid for a full discovery. Keep that
      // snapshot too, even if the Home widget never ran.
      if (picker || all)
      {
        KODI::MEMORY::MemoryStatus memory{};
        KODI::MEMORY::GetMemoryStatus(&memory);
        if (memory.availPhys > 24 * 1024 * 1024)
        {
          const auto snapshotContext = CollectionContext();
          std::lock_guard<std::mutex> lock(wallMutex);
          preparedWall.clear();
          for (const auto& item : library)
            preparedWall.push_back(item);
          preparedContext = snapshotContext;
        }
      }
      if (!picker)
      {
        KODI::MEMORY::MemoryStatus memory{};
        KODI::MEMORY::GetMemoryStatus(&memory);
        std::lock_guard<std::mutex> lock(wallMutex);
        collectionPath.clear();
        collectionOrderVerified = false;
        if (memory.availPhys > 16 * 1024 * 1024)
        {
          collectionItems = std::make_unique<CFileItemList>();
          collectionItems->Assign(items);
          collectionPath = url.Get();
          collectionContext = context;
          collectionRead = std::chrono::steady_clock::now();
        }
      }
    }
#ifdef KODI_XODK_APPLICATION
    if (discovery)
    {
      // Kodi keeps the relative order of two items with the same special priority.
      for (const auto& item : items) item->SetSpecialSort(SortSpecialNone);
      items.ClearSortState();
      items.Sort(SortByLabel, SortOrderAscending);
      for (const auto& item : items) KODI::Xbox::NativePorts::RefreshStatus(*item);
      items.ClearSortState();
    }
#endif
    items.SetLabel(picker ? "Consoles" : discovery ? "Get games" : all ? "All games" : platform);
    // The skin picks landscape tiles for SNES and N64 by this property, not by
    // the page's name, so other front ends (the Windows Play add-on) can set it.
    if (!picker && !discovery && !all)
      items.SetProperty("wall.platform", platform);
    items.SetContent(picker ? "gameplatforms" : "games");
    if (picker)
    {
      // Show how many games each console holds beside its maker and year.
      // Counting reads the whole 10 MB index, so keep the result until the
      // index is rebuilt. Reading it on every visit made Back from a large
      // console wait behind the disk for up to 17 s.
      std::map<std::string, int> counts;
      if (UsePagedGameWall())
      {
        std::unique_lock lock(platformCountsMutex);
        if (!platformCountsReady)
        {
          lock.unlock();
          std::map<std::string, int> fresh;
          if (auto db = OpenWallIndex(false))
            fresh = db->PlatformCounts();
          lock.lock();
          if (!platformCountsReady && !fresh.empty())
          {
            platformCounts = std::move(fresh);
            platformCountsReady = true;
          }
          else if (!platformCountsReady)
            platformCounts = std::move(fresh);
        }
        counts = platformCounts;
      }
      int total = 0;
      for (const auto& [name, count] : counts)
        total += count;
      auto addCount = [](CFileItem& item, int count) {
        auto digits = std::to_string(count);
        for (int at = static_cast<int>(digits.size()) - 3; at > 0; at -= 3)
          digits.insert(at, ",");
        const auto games = digits + (count == 1 ? " game" : " games");
        const auto status = item.GetProperty("Xbox.Status").asString();
        item.SetProperty("Xbox.Status", status.empty() ? games : status + " · " + games);
        item.SetProperty("game.count", count);
      };
      auto add = [&](const std::string& label, const std::string& child, bool system) {
        auto item = std::make_shared<CFileItem>(GameSystemsPath + child + "/", true);
        item->SetLabel(label);
        item->SetLabelPreformatted(true);
        if (system)
        {
          item->SetProperty("game.platform", label);
          AddConsoleIntro(*item, label);
          if (const auto count = counts.find(label); count != counts.end())
            addCount(*item, count->second);
        }
        else
        {
          item->SetSpecialSort(SortSpecialOnTop);
          item->SetArt("icon", child == "get"      ? "DefaultAddonsRepo.png"
                               : child == "random" ? "osd/fullscreen/buttons/random-on.png"
                                                   : "DefaultAddonGame.png");
          if (child == "all" && total)
            addCount(*item, total);
          if (child == "random")
            item->SetProperty("Xbox.Status", "Jump to a random game");
        }
        items.Add(item);
      };
      add("All games", "all", false);
      if (total)
        add("Surprise me", "random", false);
#ifdef KODI_XODK_APPLICATION
      add("Get games", "get", false);
#endif
      {
        const auto pickerContext = CollectionContext();
        std::lock_guard<std::mutex> lock(wallMutex);
        lastPlatforms = platforms;
        platformContext = pickerContext;
      }
      for (const char* familiar : {"Xbox", NesPlatform, "Super Nintendo", "Nintendo 64"})
        if (platforms.erase(familiar)) add(familiar, "system/" + CURL::Encode(familiar), true);
      for (const auto& name : platforms)
        if (!name.empty()) add(name, "system/" + CURL::Encode(name), true);
    }
    return true;
  }
  if (url.GetHostName() != "library")
    return false;
  const bool recent = url.GetFileName() == "recent/";
  if (url.GetFileName().empty() || recent)
  {
    items.SetPath(url.Get());
    items.SetCacheToDisc(CFileItemList::CACHE_NEVER);
    items.SetLabel(recent ? "Recently played" : "");
    items.SetContent("games");
    KODI::MEMORY::MemoryStatus memory{};
    KODI::MEMORY::GetMemoryStatus(&memory);
    if (recent && UsePagedGameWall())
    {
      if (auto db = OpenWallIndex(false))
      {
        const auto repaired = ReadGameCoverChoices();
        db->VisitHistory({}, true, false, 0, 25, [&](const auto& item, const auto& history) {
          item->SetProperty("game.lastplayed", history.lastPlayed);
          ApplyWallArt(item, repaired);
          if (item->HasArt("wall")) item->SetArt("icon", item->GetArt("wall"));
          items.Add(item);
        });
        return true;
      }
    }
    bool prepareWall = false;
    if (recent && !UsePagedGameWall() && memory.availPhys > 32 * 1024 * 1024)
    {
      std::lock_guard<std::mutex> lock(wallMutex);
      prepareWall = activeLibraryItem.expired() && preparedWall.empty();
    }
    const bool previewOnly = recent && !prepareWall;
    if (!recent && !index)
    {
      std::vector<CFileItemPtr> prepared;
      const auto snapshotContext = CollectionContext();
      {
        std::lock_guard<std::mutex> lock(wallMutex);
        // Keep Home's shared records while switching systems. Drop the extra
        // references under pressure or when source/profile metadata changes.
        if (!preparedWall.empty() && preparedContext == snapshotContext)
        {
          prepared = preparedWall;
        }
        if (prepared.empty() || memory.availPhys < 22 * 1024 * 1024)
          preparedWall.clear();
        for (const auto& path : warmCovers)
          CServiceBroker::GetGUI()->GetLargeTextureManager().ReleaseImage(path);
        warmCovers.clear();
      }
      if (!prepared.empty())
      {
        for (const auto& item : prepared) items.Add(item);
        std::lock_guard<std::mutex> lock(wallMutex);
        activeLibraryItem = prepared.front();
        return true;
      }
    }
    const auto history = ReadGameLaunchTimes();
    GameMap games;
    games.index = index;
    games.onRecord = onRecord;
    if (wanted.empty() || wanted == "Nintendo 64")
      AddCartridges(games, history, previewOnly);
    if ((wanted.empty() || wanted == NesPlatform) && (!previewOnly || std::any_of(history.begin(), history.end(), [](const auto& launch) {
      return launch.first.find("\\nes_") != std::string::npos;
    })))
    {
      CFileItemList nes;
      auto add = [&](const auto& item) {
        if (!previewOnly || history.count(StringUtils::ToLower(item->GetPath())))
          AddVersion(games, TitleKey(NesPlatform, item->GetLabel()), item, NesPlatform, "Emulated", history);
      };
      if (index || previewOnly) ReadNesGames(nes, add);
      else { ReadNesGames(nes); for (const auto& item : nes) add(item); }
    }
    if ((wanted.empty() || wanted == "Super Nintendo") && (!previewOnly || std::any_of(history.begin(), history.end(), [](const auto& entry) {
      return entry.first.find("\\snesroms\\") != std::string::npos;
    })))
    {
      CFileItemList snes;
      auto add = [&](const auto& item) {
        if (previewOnly && !history.count(StringUtils::ToLower(item->GetPath()))) return;
        if (item->HasArt("boxfront")) item->SetArt("poster", item->GetArt("boxfront"));
        AddVersion(games, "snes/" + Key(item->GetLabel()), item, "Super Nintendo", "Emulated", history);
      };
      if (index || previewOnly) ReadSnesGames(snes, add);
      else { ReadSnesGames(snes, {}); for (const auto& item : snes) add(item); }
    }
    AddIndexedEmulators(games, history, previewOnly, wanted);
    CFileItemList native;

    const auto ports = InstalledPorts();
    std::set<std::string> installed;
    auto addNative = [&](const CFileItemPtr& item) {
      const auto path = StringUtils::ToLower(item->GetPath());
      if (!installed.insert(path).second) return;
      const auto port = ports.find(path);
      if (port != ports.end())
      {
        const auto& origin = port->second;
        item->SetLabel(origin.title);
        AddVersion(games, TitleKey(origin.platform, origin.title), item, origin.platform, "Native port", history);
      }
      else
      {
        const auto homebrew = path.find("\\homebrew\\") != std::string::npos;
        AddVersion(games, TitleKey(homebrew ? "Homebrew" : "Xbox", item->GetLabel()), item,
                   homebrew ? "Unknown" : "Xbox", "Xbox native", history);
      }
    };
    CFileItemList candidates;
    if (index)
    {
      CXboxGamesDirectory().ReadGames(CURL("xboxgames://installed/"), native, [&](const auto& game) {
#ifdef KODI_XODK_APPLICATION
        if (KODI::Xbox::NativePorts::CouldBeStandalone(*game)) candidates.Add(game);
        else
#endif
          addNative(game);
      });
    }
    else
    {
      CXboxGamesDirectory().GetDirectory(CURL(previewOnly ? "xboxgames://preview/" : "xboxgames://installed/"), native);
      candidates.Append(native);
    }
    // A recent ROM still offers its port even if that installation has never been launched.
    for (const auto& [path, origin] : ports)
    {
      if (installed.count(path) || !XFILE::CFile::Exists(path)) continue;
      auto item = std::make_shared<CFileItem>(path, false);
      item->SetLabelPreformatted(true);
      candidates.Add(item);
    }
    // Loose homebrew installs need not be listed as a configured Games source.
    for (char drive : {'E','F','G'})
    {
      const auto root = std::string(1, drive) + ":\\Homebrew\\";
      WIN32_FIND_DATA entry{};
      auto search = FindFirstFileA((root + "*").c_str(), &entry);
      if (search == INVALID_HANDLE_VALUE) continue;
      do
      {
        if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || entry.cFileName[0] == '.') continue;
        const auto path = root + entry.cFileName + "\\default.xbe";
        const auto key = StringUtils::ToLower(path);
        if (installed.count(key) || (previewOnly && !history.count(key)) || !XFILE::CFile::Exists(path)) continue;
        auto item = std::make_shared<CFileItem>(path, false);
        item->SetLabel(entry.cFileName);
        item->SetLabelPreformatted(true);
        const auto art = root + entry.cFileName + "\\default.tbn";
        struct __stat64 imageStat{};
        if (XFILE::CFile::Stat(art, &imageStat) == 0 && imageStat.st_size > 0)
          for (const char* type : {"thumb","icon","poster"}) item->SetArt(type, art);
        candidates.Add(item);
      } while (FindNextFileA(search, &entry));
      FindClose(search);
    }
    if (wanted.empty() || wanted == "OpenBOR")
      for (char drive : {'E','F','G'})
        AddOpenBorGames(games, history, previewOnly, installed, drive);
#ifdef KODI_XODK_APPLICATION
    CFileItemList standalone;
    KODI::Xbox::NativePorts::AddStandalone(standalone, candidates);
    for (const auto& item : standalone)
      AddVersion(games, TitleKey("Homebrew", item->GetLabel()), item, "Xbox", "Xbox native", history);
#endif
    for (const auto& item : candidates)
      if (!item->GetProperty("native.standalone").asBoolean()) addNative(item);
    const auto repaired = ReadGameCoverChoices();
    for (auto& entry : games)
      ApplyWallArt(entry.second, repaired);
    if (index) return true;
    if (prepareWall)
    {
      CFileItemList sorted("consoles://library/");
      for (const auto& entry : games) sorted.Add(entry.second);
      sorted.Sort(SortByLabel, SortOrderAscending);
      std::vector<std::string> covers;
      for (int i = 0; i < std::min(20, sorted.Size()); ++i)
      {
        const auto art = sorted[i]->GetArt(sorted[i]->HasArt("wall") ? "wall" : "icon");
        if (!URIUtils::IsDOSPath(art) && !URIUtils::IsProtocol(art, "image")) continue;
        CTextureArray image;
        CServiceBroker::GetGUI()->GetLargeTextureManager().GetImage(art, image, true, false);
        covers.push_back(art);
      }
      const auto pageContext = CollectionContext();
      std::lock_guard<std::mutex> lock(wallMutex);
      preparedWall.clear();
      preparedWall.reserve(games.size());
      for (const auto& path : warmCovers) CServiceBroker::GetGUI()->GetLargeTextureManager().ReleaseImage(path);
      warmCovers.swap(covers);
      firstGamePage.clear();
      firstPageTotal = 0;
      firstPageContext = pageContext;
      for (const auto& item : sorted)
      {
        preparedWall.push_back(item);
        if (item->m_bIsFolder || item->GetProperty("native.catalogonly").asBoolean()) continue;
        // The preview can outlive the wall without extending activeLibraryItem's lifetime.
        if (firstPageTotal++ < 24) firstGamePage.push_back(std::make_shared<CFileItem>(*item));
      }
      preparedContext = pageContext;
      preparedAt = std::chrono::steady_clock::now();
    }
    std::vector<CFileItemPtr> shown;
    for (const auto& entry : games)
      if (!recent || (!entry.second->GetProperty("native.catalogonly").asBoolean() &&
                      !entry.second->GetProperty("game.lastplayed").asString().empty()))
        shown.push_back(entry.second);
    if (recent)
    {
      std::stable_sort(shown.begin(), shown.end(), [](const auto& a, const auto& b) {
        return a->GetProperty("game.lastplayed").asString() > b->GetProperty("game.lastplayed").asString();
      });
      if (shown.size() > 25) shown.resize(25);
    }
    if (!recent && !shown.empty())
    {
      std::lock_guard<std::mutex> lock(wallMutex);
      activeLibraryItem = shown.front();
    }
    for (const auto& item : shown)
    {
      if (previewOnly && UsePagedGameWall() && item->HasArt("wall"))
        item->SetArt("icon", item->GetArt("wall"));
      items.Add(prepareWall ? std::make_shared<CFileItem>(*item) : item);
    }
    const auto perfect = games.find("n64/perfect dark");
    if (!recent && perfect != games.end())
      CLog::Log(LOGNOTICE, "Mixed Games: {} titles; Perfect Dark primary {} and {} alternate versions",
                shown.size(), perfect->second->GetPath(), perfect->second->GetProperty("game.other").size());
    return true;
  }
  if (url.GetFileName() != "snes/" && url.GetFileName() != "snes")
    return false;
  return ReadSnesGames(items, {});
}

std::string ReadSnesOverview(const std::string& path)
{
  FILE* input = fopen(path.c_str(), "rb");
  if (!input)
    return {};
  char line[1024];
  std::string overview;
  bool body = false;
  while (overview.size() < 4096 && fgets(line, sizeof(line), input))
  {
    if (body) overview += line;
    else if (strncmp(line, "___", 3) == 0) body = true;
  }
  fclose(input);
  return overview;
}
