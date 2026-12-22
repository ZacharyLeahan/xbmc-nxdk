// SPDX-License-Identifier: GPL-2.0-or-later
#include <nlohmann/json.hpp>
namespace KODI::Xbox::Xbins { nlohmann::json Tool(const nlohmann::json&); }
#include "cores/XboxMusic.h"
#include "FileItem.h"
#include "GUIInfoManager.h"
#include "URL.h"
#include "filesystem/Directory.h"
#include "filesystem/SpecialProtocol.h"
#include "favourites/FavouritesService.h"
#include "favourites/FavouritesURL.h"
#include "settings/MediaSourceSettings.h"
#include "music/MusicLibraryQueue.h"
#include "video/VideoLibraryQueue.h"
#include "addons/Skin.h"
#include "guilib/guiinfo/GUIInfoLabel.h"
#include "platform/xbox/filesystem/SnesLibrary.h"
#include "platform/xbox/filesystem/GameWallIndex.h"
#include "utils/XBMCTinyXML.h"
#include "utils/Crc32.h"
#include "utils/StringUtils.h"
#include <mutex>
#include "McpDepth.h"
#include "McpSkills.h"
#include "LibrarySetup.h"
#include "../tailscale/Enrollment.h"
#include "NgrokSetup.h"
#include "programs/GamePreviewRepair.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "settings/lib/Setting.h"
#include <deque>
int ScanXboxAlbumArt(const std::vector<std::string>&);
int ScanXboxTvArt(const std::vector<std::string>&);
int ScanXboxMovieArt(const std::vector<std::string>&);
#include "Thermals.h"
#include "FanController.h"
#include "guilib/JpegIO.h"
#include "guilib/TextureFormats.h"
#include "utils/Base64.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"
#include <xodk/graphics/gpu.hpp>
#include <xodk/graphics/video.h>
#include <xodk/console/system.hpp>
#include <xodk/input/xid.hpp>
#include "platform/xbox/storage/XboxStorageProvider.h"
#include "programs/GUIWindowPrograms.h"
#include "PlayListPlayer.h"
#include "ServiceBroker.h"
#include "TextureCache.h"
#include "addons/AddonManager.h"
#include "addons/AddonVersion.h"
#include "addons/IAddon.h"
#include "addons/addoninfo/AddonInfo.h"
#include "application/Application.h"
#include "application/ApplicationPlayer.h"
#include "application/ApplicationVolumeHandling.h"
#include "application/ApplicationPowerHandling.h"
#include "guilib/GUIAudioManager.h"
#include "guilib/GUIKeyboardFactory.h"
#include "guilib/GUIWindow.h"
#include "guilib/GUIComponent.h"
#include "input/WindowTranslator.h"
#include "input/keymaps/ButtonTranslator.h"
#include "peripherals/Peripherals.h"
#include "utils/MemUtils.h"
#include "input/actions/Action.h"
#include "input/actions/ActionIDs.h"
#include "messaging/ApplicationMessenger.h"
#include "guilib/GUIWindowManager.h"
#include "playlists/PlayList.h"
#include "server.h"
#include "../ftp/ftp_server.hpp"
#include "runtime/kernel/kernel.h"
#include "utils/JSONVariantWriter.h"
#include "utils/Variant.h"
#include "music/MusicDatabase.h"
#include "music/tags/MusicInfoTag.h"
#include <charconv>
#include "video/VideoDatabase.h"
#include "video/VideoInfoTag.h"

#include <nlohmann/json.hpp>

namespace kodi::web
{
namespace
{
using Json = nlohmann::json;
// Xbox kernel interrupt time is monotonic and measured in 100 ns ticks.
const auto kodiStartTicks = KeQueryInterruptTime();
constexpr uint64_t ticksPerSecond = 10'000'000;
const Json empty = Json::object();

Json Screenshot()
{
  namespace gpu = xodk::graphics::gpu;
  const auto* pixels = gpu::GetFrontBuffer();
  const auto width = gpu::GetFramebufferWidth();
  const auto height = gpu::GetFramebufferHeight();
  const auto pitch = gpu::GetFramebufferPitch();
  if (!pixels || !width || !height || width > 1920 || height > 1080 ||
      pitch < width * sizeof(*pixels) || pitch % sizeof(*pixels))
    throw std::runtime_error("Kodi has no readable display frame.");

  // The GUI thread owns this front buffer until the next present.
  // SD scanout uses rectangular pixels. JPEG viewers assume square pixels.
  const auto mode = CServiceBroker::GetWinSystem()->GetGfxContext().GetResInfo();
  const unsigned h = height;
  const bool wide = mode.dwFlags & D3DPRESENTFLAG_WIDESCREEN;
  const unsigned w = height <= 576 ? (wide ? (height * 16 + 4) / 9 : (height * 4 + 1) / 3) : width;
  std::vector<unsigned char> rgb(w * 3);
  auto readRow = [&](unsigned y) {
    auto* dst = rgb.data();
    const auto* row = pixels + y * (pitch / sizeof(*pixels));
    for (unsigned x = 0; x < w; ++x)
    {
      if (w == width)
      {
        const auto color = row[x];
        *dst++ = static_cast<unsigned char>(color >> 16);
        *dst++ = static_cast<unsigned char>(color >> 8);
        *dst++ = static_cast<unsigned char>(color);
        continue;
      }
      const int source = std::clamp(static_cast<int>((2 * x + 1) * width * 128 / w) - 128,
                                    0, static_cast<int>((width - 1) * 256));
      const unsigned index = source >> 8;
      const unsigned fraction = source & 255;
      const auto left = row[index];
      const auto right = fraction ? row[index + 1] : left;
      for (const unsigned shift : {16u, 8u, 0u})
        *dst++ = (((left >> shift) & 255) * (256 - fraction) +
                  ((right >> shift) & 255) * fraction + 128) >> 8;
    }
    return rgb.data();
  };
  CJpegIO encoder;
  unsigned char* data = nullptr;
  unsigned size = 0;
  if (!encoder.EncodeRGBRows(w, h, readRow, data, size))
    throw std::runtime_error("Kodi could not encode the screenshot.");
  return {{"type", "image"}, {"mimeType", "image/jpeg"},
          {"data", Base64::Encode(reinterpret_cast<const char*>(data), size)}};
}

Json Arg(const Json& args, const char* key, size_t pos, Json fallback = nullptr)
{
  if (args.is_object() && args.contains(key))
    return args.at(key);
  if (args.is_array() && pos < args.size())
    return args.at(pos);
  return fallback;
}

Json Clock(int64_t ms)
{
  return {{"hours", ms / 3600000},
          {"minutes", ms / 60000 % 60},
          {"seconds", ms / 1000 % 60},
          {"milliseconds", ms % 1000}};
}

Json Movie(const CVideoInfoTag& tag, CVideoDatabase* db = nullptr)
{
  CVariant fields;
  tag.Serialize(fields);
  std::string encoded;
  CJSONVariantWriter::Write(fields, encoded, true);
  auto item = Json::parse(encoded);
  item["movieid"] = item["id"] = tag.m_iDbId;
  item["type"] = "movie";
  item["label"] = tag.m_strTitle;
  item["file"] = tag.m_strFileNameAndPath;
  item["fanart"] = item["thumbnail"] = "";
  item["art"] = Json::object();
  if (db)
  {
    std::map<std::string, std::string> art;
    db->GetArtForItem(tag.m_iDbId, "movie", art);
    for (const auto* kind : {"poster", "thumb", "fanart"})
      if (!art[kind].empty())
      {
        const auto key = std::string(kind) == "fanart" ? "fanart" : "thumbnail";
        item["art"][kind] = std::to_string(tag.m_iDbId) + "-" + kind;
        if (item[key] == "")
          item[key] = std::to_string(tag.m_iDbId) + "-" + kind;
      }
  }
  return item;
}

// Adapted from Team Kodi's Omega InputOperations.cpp.
Json Input(const std::string& method, const Json& args)
{
  auto& windows = CServiceBroker::GetGUI()->GetWindowManager();
  if (method == "Input.SendText")
  {
    std::string text = Arg(args, "text", 0);
    bool done = Arg(args, "done", 1, true);
    if (!CGUIKeyboardFactory::SendTextToActiveKeyboard(text, done))
    {
      auto* window = windows.GetWindow(windows.GetActiveWindowOrDialog());
      if (window)
      {
        CGUIMessage msg(GUI_MSG_SET_TEXT, 0, window->GetFocusedControlID());
        msg.SetLabel(text);
        msg.SetParam1(done);
        CServiceBroker::GetAppMessenger()->SendGUIMessage(msg, window->GetID());
      }
    }
    return "OK";
  }
  if (method == "Input.ButtonEvent")
  {
    // Kodi's Input.ButtonEvent: press a controller button through the
    // keymaps, so C++ that reads the pad (the right stick resizing a wall,
    // Y switching views) runs as it does for a real press. Only the Xbox
    // gamepad map ("XG") exists here.
    const Json button = Arg(args, "button", 0);
    const Json keymap = Arg(args, "keymap", 1, "XG");
    const Json holdtime = Arg(args, "holdtime", 2, 0);
    if (!button.is_string() || !keymap.is_string() || !holdtime.is_number_integer())
      throw -32602;
    const uint32_t code = keymap.get<std::string>() == "XG"
        ? KODI::KEYMAP::CButtonTranslator::TranslateString("XG", button.get<std::string>())
        : 0;
    if (!code)
      throw -32602;
    const int hold = holdtime.get<int>();
    CServiceBroker::GetPeripherals().InjectButton(code, static_cast<unsigned int>(std::max(hold, 0)));
    return "OK";
  }
  static const std::map<std::string,int> actions = {
    {"Input.Left", ACTION_MOVE_LEFT}, {"Input.Right", ACTION_MOVE_RIGHT},
    {"Input.Up", ACTION_MOVE_UP}, {"Input.Down", ACTION_MOVE_DOWN},
    {"Input.Select", ACTION_SELECT_ITEM}, {"Input.Back", ACTION_NAV_BACK},
    {"Input.ContextMenu", ACTION_CONTEXT_MENU}, {"Input.Info", ACTION_SHOW_INFO},
    {"Input.ShowOSD", ACTION_SHOW_OSD}};
  auto action = actions.find(method);
  const bool osd = method == "Input.ExecuteAction" && Arg(args,"action",0) == "osd";
  if (action == actions.end() && !osd && method != "Input.Home")
    throw -32601;
  auto power = CServiceBroker::GetAppComponents().GetComponent<CApplicationPowerHandling>();
  power->ResetScreenSaver();
  if (!power->WakeUpScreenSaverAndDPMS())
  {
    power->ResetSystemIdleTimer();
    if (method == "Input.Home")
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_GUI_ACTIVATE_WINDOW, WINDOW_HOME, 0);
    else
    {
      int id = osd ? ACTION_SHOW_OSD : action->second;
      CServiceBroker::GetGUI()->GetAudioManager().PlayActionSound(id);
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_GUI_ACTION, WINDOW_INVALID, -1, new CAction(id));
    }
  }
  return "OK";
}

const TiXmlElement* HomeMenu(const TiXmlElement* node)
{
  if (!node) return nullptr;
  if (node->Attribute("id") && std::string(node->Attribute("id")) == "9000")
    return node->FirstChildElement("content");
  for (auto* child = node->FirstChildElement(); child; child = child->NextSiblingElement())
    if (auto* menu = HomeMenu(child)) return menu;
  return nullptr;
}

Json HomeSections(const std::string& open = {})
{
  CXBMCTinyXML xml;
  if (!g_SkinInfo || !xml.LoadFile(g_SkinInfo->GetSkinPath("Home.xml"))) throw -32603;
  auto* menu = HomeMenu(xml.RootElement());
  if (!menu) throw -32603;
  auto& info = CServiceBroker::GetGUI()->GetInfoManager();
  Json sections = Json::array();
  for (auto* entry = menu->FirstChildElement("item"); entry; entry = entry->NextSiblingElement("item"))
  {
    auto* label = entry->FirstChildElement("label");
    auto* visible = entry->FirstChildElement("visible");
    if (!label || !label->GetText() || (visible && visible->GetText() &&
        !info.EvaluateBool(visible->GetText(), WINDOW_HOME))) continue;
    for (auto* prop = entry->FirstChildElement("property"); prop; prop = prop->NextSiblingElement("property"))
    {
      if (!prop->Attribute("name") || std::string(prop->Attribute("name")) != "id" || !prop->GetText()) continue;
      std::string id = prop->GetText();
      sections.push_back({{"id", id}, {"label", KODI::GUILIB::GUIINFO::CGUIInfoLabel::GetLabel(label->GetText(), WINDOW_HOME)}});
      if (id == open)
      {
        for (auto* action = entry->FirstChildElement("onclick"); action; action = action->NextSiblingElement("onclick"))
          if (action->GetText() && (!action->Attribute("condition") || info.EvaluateBool(action->Attribute("condition"), WINDOW_HOME)))
            CServiceBroker::GetAppMessenger()->PostMsg(TMSG_EXECUTE_BUILT_IN, -1, -1, nullptr, action->GetText());
        return "OK";
      }
    }
  }
  if (!open.empty()) throw -32602;
  return sections;
}

// Image requests accept only tokens issued for artwork in the library.
std::mutex gameArtMutex;
std::map<std::string, std::string> gameArt;
std::string artProfile;
std::string ArtToken(const std::string& path)
{
  if (path.find(':') == std::string::npos) return {};
  const auto token = "game-" + std::to_string(Crc32::Compute(path));
  std::lock_guard lock(gameArtMutex);
  const auto profile = CSpecialProtocol::TranslatePath("special://profile/");
  if (profile != artProfile)
  {
    gameArt.clear();
    artProfile = profile;
  }
  if (gameArt.size() >= 4096 && !gameArt.count(token)) gameArt.clear();
  gameArt[token] = path;
  return token;
}

Json HomeFavourites(const Json& args)
{
  CFileItemList items;
  CServiceBroker::GetFavouritesService().GetAll(items);
  Json rows = Json::array();
  for (const auto& item : items)
  {
    const auto key = std::to_string(Crc32::Compute(item->GetPath()));
    if (args.contains("open") && args.at("open") == key)
    {
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_EXECUTE_BUILT_IN, -1, -1, nullptr,
                                                CFavouritesURL(item->GetPath()).GetExecString());
      return "OK";
    }
    rows.push_back({{"id",key},{"label",item->GetLabel()},{"art",ArtToken(item->GetArt("thumb"))}});
  }
  if (args.contains("open")) throw -32602;
  return rows;
}

Json HomeAlbums(CMusicDatabase& db, const std::vector<std::string>& folders, int offset,
                const std::string& play)
{
  CFileItemList items;
  SortDescription sort;
  sort.sortOrder = SortOrderAscending;
  Json rows = Json::array();
  if (folders.size() == 1)
  {
    if (!play.empty()) throw -32602;
    sort.sortBy = SortByAlbum;
    sort.limitStart = offset;
    sort.limitEnd = offset + 24;
    if (!db.GetAlbumsNav("musicdb://albums/", items, -1, -1, {}, sort)) throw -32603;
    for (const auto& item : items)
    {
      const auto& tag = *item->GetMusicInfoTag();
      const int id = tag.GetDatabaseId();
      rows.push_back({{"id",std::to_string(id)}, {"folder",true}, {"label",item->GetLabel()},
                      {"detail",tag.GetAlbumArtistString()}, {"art",ArtToken(item->GetArt("thumb"))}});
    }
    return {{"items",rows},{"total",items.GetProperty("total").asInteger()}};
  }

  if (folders.size() != 2) throw -32602;
  int id = 0;
  const auto& key = folders.back();
  const auto end = key.data() + key.size();
  const auto parsed = std::from_chars(key.data(), end, id);
  if (parsed.ec != std::errc{} || parsed.ptr != end || id <= 0) throw -32602;
  sort.sortBy = SortByTrackNumber;
  if (!db.GetSongsNav("musicdb://songs/", items, -1, -1, id, sort)) throw -32603;
  const auto art = ArtToken(db.GetArtForItem(id, "album", "thumb"));
  auto queue = std::make_unique<CFileItemList>();
  int start = -1;
  for (const auto& item : items)
  {
    const auto& tag = *item->GetMusicInfoTag();
    if (!CXboxMusic::Supports(tag.GetURL())) continue;
    const auto song = std::to_string(tag.GetDatabaseId());
    const int index = queue->Size();
    item->SetPath(tag.GetURL());
    queue->Add(item);
    if (song == play) start = index;
    if (index >= offset && rows.size() < 24)
      rows.push_back({{"id",song}, {"folder",false}, {"label",tag.GetTitle()},
                      {"detail",tag.GetArtistString()}, {"art",art}});
  }
  if (play.empty()) return {{"items",rows},{"total",queue->Size()}};
  if (start < 0) throw -32602;
  CServiceBroker::GetAppMessenger()->PostMsg(TMSG_MEDIA_PLAY, start, 1, queue.release());
  return "OK";
}

Json HomeMediaFiles(const Json& args, bool music)
{
  const auto folders = args.value("folders", std::vector<std::string>{});
  const int offset = args.value("offset", 0);
  if (folders.size() > 32 || offset < 0) throw -32602;
  CFileItemList items;
  const auto sources = CMediaSourceSettings::GetInstance().GetSources(music ? "music" : "pictures");
  if (sources)
    for (const auto& source : *sources)
      if (source.m_iHasLock != LOCK_STATE_LOCKED) items.Add(std::make_shared<CFileItem>(source));
  const bool albums = !folders.empty() && folders.front() == "albums";
  if (music && (albums || folders.empty()))
  {
    // A library album may span sources. Use the existing unlocked folder view
    // when a profile has locked music sources.
    const bool unlocked = sources && !sources->empty() &&
        std::none_of(sources->begin(), sources->end(), [](const auto& source) {
          return source.m_iHasLock == LOCK_STATE_LOCKED;
        });
    CMusicDatabase db;
    if (unlocked && db.Open() && db.GetSongsCount() > 0)
    {
      if (albums)
      {
        if (offset > INT_MAX - 24) throw -32602;
        return HomeAlbums(db, folders, offset, args.value("play", std::string{}));
      }
      auto entry = std::make_shared<CFileItem>("musicdb://albums/", true);
      entry->SetLabel("Albums");
      items.Add(entry);
    }
    else if (albums) throw -32602;
  }
  for (const auto& folder : folders)
  {
    // Each component must identify a folder in the previous listing.
    const auto it = std::find_if(items.begin(),items.end(),[&](const auto& item) {
      return item->m_bIsFolder && !item->IsParentFolder() &&
             std::to_string(Crc32::Compute(item->GetPath())) == folder;
    });
    if (it == items.end()) throw -32602;
    const auto path = (*it)->GetPath();
    items.Clear();
    if (!XFILE::CDirectory::GetDirectory(path, items, music ? ".mp3|.wma|.flac" : ".jpg|.jpeg|.png|.gif|.webp",
                                         XFILE::DIR_FLAG_NO_FILE_DIRS)) throw -32603;
  }
  items.Sort(SortByLabel, SortOrderAscending);
  Json rows = Json::array();
  const auto play = music ? args.value("play", std::string{}) : std::string{};
  int count = 0;
  for (const auto& item : items)
  {
    if (item->IsParentFolder()) continue;
    if (!item->m_bIsFolder && !(music ? CXboxMusic::Supports(item->GetPath()) : item->IsPicture()))
      continue;
    if (!play.empty())
    {
      if (!item->m_bIsFolder && std::to_string(Crc32::Compute(item->GetPath())) == play)
      {
        CServiceBroker::GetAppMessenger()->PostMsg(TMSG_MEDIA_PLAY, 0, 0, new CFileItem(*item));
        return "OK";
      }
      continue;
    }
    if (count++ < offset || rows.size() >= 24) continue;
    rows.push_back({{"id",item->GetPath() == "musicdb://albums/" ? "albums" : std::to_string(Crc32::Compute(item->GetPath()))},{"label",item->GetLabel()},
                    {"folder",item->m_bIsFolder},{"art",(music || item->m_bIsFolder) ? "" : ArtToken(item->GetPath())}});
  }
  if (!play.empty()) throw -32602;
  return {{"items",rows},{"total",count}};
}

Json HomeGameRow(const CFileItem& item)
{
  return {{"id", item.GetPath()}, {"label", item.GetLabel()}, {"art", ArtToken(item.GetArt("icon"))},
          {"badge", item.GetProperty("native.badge").asString()}};
}

Json HomeGames(const Json& args, bool launch)
{
  const std::string collection = args.value("collection", std::string("recent"));
  std::string path;
  if (collection == "recent") path = "consoles://library/recent/";
  else if (collection == "all" || collection == "get") path = "consoles://platforms/" + collection + "/";
  else throw -32602;
  const int offset = args.value("offset", 0);
  if (offset < 0) throw -32602;
  const auto wanted = launch ? args.at("id").get<std::string>() : "";
  int pageTotal = -1;
  CFileItemList games;
  if (collection == "all" && UsePagedGameWall())
  {
    auto db = XFILE::CConsoleDirectory().OpenWallIndex();
    if (launch)
    {
      if (auto game = db->ByPath(wanted)) games.Add(game);
    }
    else
    {
      pageTotal = db->Count({}, false);
      ReadWallPage(*db, games, {}, false, offset, 24, {});
    }
  }
  else
  {
    if (!XFILE::CConsoleDirectory().GetDirectory(CURL(path), games)) throw -32603;
    if (collection != "recent" && !launch) games.Sort(SortByLabel, SortOrderAscending);
  }
  Json rows = Json::array();
  int count = 0;
  for (const auto& item : games)
  {
    if (item->m_bIsFolder || (collection != "get" && item->GetProperty("native.catalogonly").asBoolean())) continue;
    if (collection == "recent" && count == 12) break;
    if (launch && item->GetPath() == wanted)
    {
      auto& manager = CServiceBroker::GetGUI()->GetWindowManager();
      if (manager.HasModalDialog(false)) throw -32101;
      CGUIMessage msg(CGUIWindowPrograms::WebPlayGame, 0, 0, 0, 0, item);
      manager.SendThreadMessage(msg, WINDOW_PROGRAMS);
      return "OK";
    }
    if (count++ < (pageTotal < 0 ? offset : 0) || rows.size() >= 24 || launch) continue;
    rows.push_back(HomeGameRow(*item));
  }
  if (launch) throw -32602;
  Json result = {{"items", std::move(rows)}, {"total", pageTotal < 0 ? count : pageTotal}};
  if (collection == "recent" && args.value("includeAllPreview", false))
  {
    CFileItemList preview;
    int total;
    if (ReadPreparedGamePage(preview, total))
    {
      Json first = Json::array();
      for (const auto& item : preview) first.push_back(HomeGameRow(*item));
      result["allPreview"] = {{"items", std::move(first)}, {"total", total}};
    }
  }
  return result;
}

Json Methods(const std::string& method, const Json& args)
{
  auto player = CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>();
  auto& playlists = CServiceBroker::GetPlaylistPlayer();
  if (method.rfind("Input.", 0) == 0)
    return Input(method, args);
  if (method == "Xbox.HomeFavourites") return HomeFavourites(args);
  if (method == "Xbox.HomePictures") return HomeMediaFiles(args, false);
  if (method == "Xbox.HomeMusic") return HomeMediaFiles(args, true);
  if (method == "Xbox.HomeSections") return HomeSections();
  if (method == "Xbox.OpenHomeSection") return HomeSections(args.at("id").get<std::string>());
  if (method == "Xbox.HomeGames" || method == "Xbox.PlayHomeGame")
    return HomeGames(args, method == "Xbox.PlayHomeGame");
  if (method == "Xbox.Games")
  {
    auto* window = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIWindowPrograms>(WINDOW_PROGRAMS);
    if (!window) throw -32603;
    auto result = window->QueryGames(args);
    if (args.value("action", std::string{}) == "show_results")
      for (auto& row : result.at("games"))
      {
        row["art"] = ArtToken(row.at("icon").get<std::string>());
        row.erase("icon");
      }
    return result;
  }
  if (method == "Xbox.GetDashboardStatus")
  {
    const auto ticks = KeQueryInterruptTime();
    const auto ftp = kodi::ftp::GetStatus();
    KODI::MEMORY::MemoryStatus memory{};
    KODI::MEMORY::GetMemoryStatus(&memory);
    const int window = CServiceBroker::GetGUI()->GetWindowManager().GetActiveWindow();
    return {{"windowid", window},
            {"window_name", CWindowTranslator::TranslateWindow(window)},
            {"memory", {{"total_bytes", memory.totalPhys}, {"available_bytes", memory.availPhys}}},
            {"application", Methods("Application.GetProperties", empty)},
            {"players", Methods("Player.GetActivePlayers", empty)},
            {"kodi_uptime_seconds", (ticks - kodiStartTicks) / ticksPerSecond},
            {"xbox_uptime_seconds", ticks / ticksPerSecond},
            {"ftp", {{"listening", ftp.listening}, {"connections", ftp.connections},
                     {"uploads", ftp.uploads}, {"downloads", ftp.downloads}}}};
  }
  if (method == "JSONRPC.Ping")
    return "pong";
  if (method == "Addons.GetAddons")
  {
    auto& manager = CServiceBroker::GetAddonMgr();
    ADDON::VECADDONS installed;
    manager.GetInstalledAddons(installed);
    Json addons = Json::array();
    auto filter = Arg(args, "enabled", 2, "all");
    auto type = Arg(args, "type", 0, "unknown");
    for (const auto& addon : installed)
    {
      auto name = ADDON::CAddonInfo::TranslateType(addon->MainType());
      bool enabled = !manager.IsAddonDisabled(addon->ID());
      if ((type == "unknown" || type == name) && (filter == "all" || filter == enabled))
        addons.push_back({{"addonid", addon->ID()},
                          {"type", name},
                          {"name", addon->Name()},
                          {"version", addon->Version().asString()},
                          {"enabled", enabled},
                          {"summary", addon->Summary()},
                          {"description", addon->Description()},
                          {"author", addon->Author()},
                          {"dependencies", Json::array()}});
    }
    return {{"addons", addons},
            {"limits", {{"start", 0}, {"end", addons.size()}, {"total", addons.size()}}}};
  }
  if (method == "GUI.SetFullscreen")
  {
    if (Arg(args, "fullscreen", 0) != true)
      throw -32602;
    CServiceBroker::GetGUI()->GetWindowManager().SwitchToFullScreen();
    return g_application.IsFullScreen();
  }
  if (method == "Application.GetProperties")
  {
    auto volume = CServiceBroker::GetAppComponents().GetComponent<CApplicationVolumeHandling>();
    return {{"name", "Kodi"},
            {"volume", int(volume->GetVolumePercent())},
            {"muted", volume->IsMuted()},
            {"version", {{"major", 21}, {"minor", 3}, {"tag", "stable"}}}};
  }
  if (method == "Player.GetActivePlayers")
  {
    Json active = Json::array();
    if (player->IsPlayingAudio())
      active.push_back({{"playerid", 0}, {"type", "audio"}, {"playertype", "internal"}});
    if (player->IsPlayingVideo())
      active.push_back({{"playerid", 1}, {"type", "video"}, {"playertype", "internal"}});
    return active;
  }
  if (method == "VideoLibrary.GetMovies" || method == "VideoLibrary.GetMovieDetails" ||
      method == "VideoLibrary.GetRecentlyAddedMovies")
  {
    CVideoDatabase db;
    if (!db.Open())
      throw -32603;
    if (method == "VideoLibrary.GetMovieDetails")
    {
      CVideoInfoTag tag;
      int id = Arg(args, "movieid", 0);
      if (id < 0 || !db.GetMovieInfo("", tag, id))
        throw -32602;
      return {{"moviedetails", Movie(tag, &db)}};
    }
    CFileItemList list;
    SortDescription sort;
    auto order = Arg(args, "sort", 2, empty);
    sort.sortBy = method == "VideoLibrary.GetRecentlyAddedMovies" ? SortByDateAdded : SortByTitle;
    sort.sortOrder = order.value("order", std::string{}) == "descending" ||
                             method == "VideoLibrary.GetRecentlyAddedMovies"
                         ? SortOrderDescending
                         : SortOrderAscending;
    db.GetMoviesNav("videodb://movies/titles/", list, -1, -1, -1, -1, -1, -1, -1, -1, sort);
    auto limits = Arg(args, "limits", 1, empty);
    int start = std::clamp(limits.value("start", 0), 0, list.Size());
    int end = limits.value("end", 0);
    end = end <= 0 ? list.Size() : std::clamp(end, start, list.Size());
    Json items = Json::array();
    for (int i = start; i < end; ++i)
      if (list[i]->HasVideoInfoTag())
        items.push_back(Movie(*list[i]->GetVideoInfoTag(), &db));
    return {{"movies", items},
            {"limits", {{"start", start}, {"end", end}, {"total", list.Size()}}}};
  }
  if (method == "Playlist.GetItems" || method == "Playlist.Clear" || method == "Playlist.Insert")
  {
    int id = Arg(args, "playlistid", 0);
    if (id != 1 && !(id == 0 && method == "Playlist.GetItems"))
      throw -32602;
    auto listId = id == 1 ? PLAYLIST::TYPE_VIDEO : PLAYLIST::TYPE_MUSIC;
    auto& list = playlists.GetPlaylist(listId);
    if (method == "Playlist.GetItems")
    {
      Json items = Json::array();
      for (int i = 0; i < list.size(); ++i)
        if (list[i]->HasVideoInfoTag())
          items.push_back(Movie(*list[i]->GetVideoInfoTag()));
        else
          items.push_back({{"label", list[i]->GetLabel()}, {"type", "unknown"}});
      return {{"items", items},
              {"limits", {{"start", 0}, {"end", list.size()}, {"total", list.size()}}}};
    }
    if (method == "Playlist.Clear")
      playlists.ClearPlaylist(listId);
    else
    {
      CVideoDatabase db;
      CVideoInfoTag tag;
      int idMovie = Arg(args, "item", 2).at("movieid");
      int position = Arg(args, "position", 1);
      if (idMovie < 0 || position < 0 || position > list.size() || !db.Open() ||
          !db.GetMovieInfo("", tag, idMovie))
        throw -32602;
      playlists.Insert(listId, std::make_shared<CFileItem>(tag), position);
    }
    return "OK";
  }
  if (method == "Player.Open")
  {
    auto item = Arg(args, "item", 0);
    int position = item.at("position");
    if (item.at("playlistid") != 1 || position < 0 ||
        position >= playlists.GetPlaylist(PLAYLIST::TYPE_VIDEO).size())
      throw -32602;
    playlists.SetCurrentPlaylist(PLAYLIST::TYPE_VIDEO);
    if (!playlists.Play(position, ""))
      throw -32603;
    return "OK";
  }
  if (method == "Player.GoTo" || method == "Player.Seek")
  {
    const auto id = Arg(args, "playerid", 0);
    if (!(id == 0 && player->IsPlayingAudio()) &&
        !(method == "Player.Seek" && id == 1 && player->IsPlayingVideo()))
      throw -32602;
    if (method == "Player.GoTo")
    {
      auto target = Arg(args, "to", 1);
      if (playlists.GetCurrentPlaylist() != PLAYLIST::TYPE_MUSIC ||
          (target != "next" && target != "previous"))
        throw -32602;
      if (!(target == "next" ? playlists.PlayNext() : playlists.PlayPrevious()))
        throw -32603;
      return "OK";
    }
    auto value = Arg(args, "value", 1);
    if (!value.is_object() || !value.contains("percentage") ||
        !value["percentage"].is_number() || !player->CanSeek())
      throw -32602;
    const double percent = value["percentage"];
    if (percent < 0 || percent > 100) throw -32602;
    player->SeekPercentage(percent);
    return {{"percentage", percent}, {"time", Clock(player->GetTotalTime()*percent/100)},
            {"totaltime", Clock(player->GetTotalTime())}};
  }
  if (method == "Player.PlayPause" || method == "Player.Stop" || method == "Player.GetItem" ||
      method == "Player.GetProperties")
  {
    const auto id = Arg(args, "playerid", 0);
    if (!(id == 0 && player->IsPlayingAudio()) && !(id == 1 && player->IsPlayingVideo()))
      throw -32602;
    if (method == "Player.Stop")
    {
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_MEDIA_STOP, id.get<int>());
      return "OK";
    }
    if (method == "Player.PlayPause")
    {
      auto play = Arg(args, "play", 1, "toggle");
      if (play == "toggle" || (play.is_boolean() && play.get<bool>() == player->IsPaused()))
        player->Pause();
      else if (!play.is_boolean())
        throw -32602;
      return {{"speed", player->IsPaused() ? 0 : 1}};
    }
    if (method == "Player.GetItem")
    {
      const auto& item = g_application.CurrentFileItem();
      if (item.HasVideoInfoTag())
        return {{"item", Movie(*item.GetVideoInfoTag())}};
      return {{"item", {{"type", "file"}, {"label", item.GetLabel()}}}};
    }
    auto now = player->GetTime(), total = player->GetTotalTime();
    return {{"playlistid", id},
            {"speed", player->IsPaused() ? 0 : 1},
            {"position", playlists.GetCurrentItemIdx()},
            {"time", Clock(now)},
            {"totaltime", Clock(total)},
            {"percentage", total ? 100.0 * now / total : 0.0},
            {"repeat", "off"},
            {"shuffled", false},
            {"partymode", false},
            {"canseek", player->CanSeek()}};
  }
  throw -32601;
}

Json ControllerPorts()
{
  namespace xid = xodk::input::xid;
  Json ports = Json::array();
  for (int port = 1; port <= 4; ++port)
    ports.push_back({{"port", port}, {"devices", Json::array()}});
  Json unmapped = Json::array();
  int controllers = 0;
  // Inspect the current XID list on the GUI thread. SDL owns its event queue and input reports.
  for (auto* device = xid::FirstDevice(); device; device = xid::NextDevice(device))
  {
    const auto deviceClass = xid::GetClass(device);
    const bool controller = deviceClass == xid::DeviceClass::GAME_CONTROLLER ||
                            deviceClass == xid::DeviceClass::STEEL_BATTALION;
    const char* name = nullptr;
    switch (xid::GetType(device))
    {
      case xid::DeviceType::DUKE: name = "Xbox Controller (Duke)"; break;
      case xid::DeviceType::CONTROLLER_S: name = "Xbox Controller S"; break;
      case xid::DeviceType::WHEEL: name = "Xbox Racing Wheel"; break;
      case xid::DeviceType::ARCADE_STICK: name = "Xbox Arcade Stick"; break;
      case xid::DeviceType::STEEL_BATTALION: name = "Steel Battalion Controller"; break;
      case xid::DeviceType::DVD_REMOTE: name = "Xbox DVD Remote"; break;
      default: break;
    }
    Json info = {{"name", name ? Json(name) : Json(nullptr)}, {"is_controller", controller}};
    const int port = xid::GetPort(device);
    if (port >= 1 && port <= 4)
      ports[port - 1]["devices"].push_back(std::move(info));
    else
      unmapped.push_back(std::move(info));
    if (controller) ++controllers;
  }
  return {{"controller_count", controllers}, {"ports", ports}, {"unmapped_devices", unmapped}};
}

#include "LibraryActions.inc"
#include "RemoteAccess.inc"

Json Media(const Json& args);

Json Dashboard(const Json& args)
{
  if (args.size() != 1) throw -32602;
  const auto action = args.at("action").get<std::string>();
  if (action == "status") return Methods("Xbox.GetDashboardStatus", empty);
  if (action == "controllers") return ControllerPorts();
  if (action == "thermals")
  {
    auto result = kodi::thermal::State();
    result["now_playing"] = Media({{"action", "now_playing"}});
    return result;
  }
  if (action == "storage")
  {
    VECSOURCES drives;
    CXboxStorageProvider().GetLocalDrives(drives);
    Json volumes = Json::array();
    for (const auto& drive : drives)
    {
      if (drive.strPath.size() != 3 || drive.strPath[1] != ':' ||
          drive.strPath[0] == 'Q' || drive.strPath[0] == 'D') continue;
      ULARGE_INTEGER available{}, total{};
      if (GetDiskFreeSpaceExA(drive.strPath.c_str(), &available, &total, nullptr))
        volumes.push_back({{"drive", drive.strPath.substr(0, 1)},
                           {"free_bytes", available.QuadPart}, {"total_bytes", total.QuadPart}});
    }
    return {{"volumes", volumes}};
  }
  if (action == "video_output")
  {
    const auto& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
    const auto mode = xodk_video_get_mode();
    const auto pack = xodk_video_get_av_pack();
    const auto id = xodk_video_get_av_mode();
    Json timing = nullptr;
    if (id && mode.width && mode.height && mode.refresh_hz)
      timing = {{"width", mode.width}, {"height", mode.height}, {"refresh_hz", mode.refresh_hz},
                {"progressive", mode.height == 720 || pack == XODK_VIDEO_AV_PACK_VGA ||
                                id == 0x88070701 || id == 0x88080801}};
    return {{"gui_width", gfx.GetWidth()}, {"gui_height", gfx.GetHeight()},
            {"output_timing", timing}, {"av_pack", xodk_video_describe_av_pack(pack)}};
  }
  throw -32602;
}

Json Media(const Json& args)
{
  const auto action = args.at("action").get<std::string>();
  if ((action == "play_movie" || action == "play_track" || action == "play_album") &&
      CServiceBroker::GetGUI()->GetWindowManager().HasModalDialog(false))
    throw std::runtime_error("Close the current TV dialog before starting playback");
  if (action == "play_movie")
  {
    CVideoDatabase db;
    CVideoInfoTag tag;
    const auto& id = args.at("movie_id");
    if (!id.is_number_integer() || id < 0 || id > INT_MAX || !SourcesUnlocked("video") ||
        !db.Open() || !db.GetMovieInfo("", tag, id.get<int>()))
      throw -32602;
    CServiceBroker::GetAppMessenger()->PostMsg(TMSG_MEDIA_PLAY, 0, 0, new CFileItem(tag));
    return {{"state","queued"},{"movie_id",id}};
  }
  if (action == "play_track" || action == "search_albums" || action == "album_details" || action == "play_album") return AlbumAction(args);
  if (action == "search" || action == "recent")
  {
    const auto query = args.value("query", std::string{});
    const int limit = args.value("limit", 20), offset = args.value("offset", 0);
    if (limit < 1 || limit > 50 || offset < 0 || (action == "search" && query.empty()) ||
        (action == "recent" && args.contains("query"))) throw -32602;
    CVideoDatabase db;
    CFileItemList list;
    SortDescription sort;
    sort.sortBy = action == "recent" ? SortByDateAdded : SortByTitle;
    sort.sortOrder = action == "recent" ? SortOrderDescending : SortOrderAscending;
    if (!SourcesUnlocked("video") || !db.Open() || !db.GetMoviesNav("videodb://movies/titles/", list, -1, -1, -1, -1, -1, -1, -1, -1, sort))
      throw std::runtime_error("Could not read the movie library");
    Json movies = Json::array();
    int matches = 0;
    const auto needle = StringUtils::ToLower(query);
    for (const auto& item : list)
    {
      if (!item->HasVideoInfoTag()) continue;
      const auto& tag = *item->GetVideoInfoTag();
      if (!needle.empty() && StringUtils::ToLower(tag.m_strTitle).find(needle) == std::string::npos) continue;
      if (matches++ >= offset && movies.size() < static_cast<size_t>(limit))
        movies.push_back({{"movie_id", tag.m_iDbId}, {"title", tag.m_strTitle}, {"year", tag.GetYear() > 0 ? Json(tag.GetYear()) : Json(nullptr)}});
    }
    return {{"movies", movies}, {"total", matches}, {"offset", offset}};
  }
  if (args.size() != 1 || (action != "now_playing" && action != "pause" && action != "resume"))
    throw -32602;
  auto player = CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>();
  const bool video = player->IsPlayingVideo();
  if (!video && !player->IsPlayingAudio()) return {{"state", "idle"}};
  if (action != "now_playing")
    Methods("Player.PlayPause", {{"playerid", video ? 1 : 0}, {"play", action == "resume"}});
  const auto& item = g_application.CurrentFileItem();
  std::string title = item.GetLabel();
  if (item.HasVideoInfoTag() && !item.GetVideoInfoTag()->m_strTitle.empty()) title = item.GetVideoInfoTag()->m_strTitle;
  else if (item.HasMusicInfoTag() && !item.GetMusicInfoTag()->GetTitle().empty()) title = item.GetMusicInfoTag()->GetTitle();
  const double elapsed = player->GetTime() / 1000.0;
  const double duration = player->GetTotalTime() / 1000.0;
  return {{"state", player->IsPaused() ? "paused" : "playing"}, {"type", video ? "video" : "audio"},
          {"title", title}, {"elapsed_seconds", elapsed}, {"duration_seconds", duration > 0 ? Json(duration) : Json(nullptr)},
          {"remaining_seconds", duration > 0 ? Json(std::max(0.0, duration - elapsed)) : Json(nullptr)}};
}

Json Call(const Json& request)
{
  Json reply = {{"jsonrpc", "2.0"}, {"id", nullptr}};
  try
  {
    if (!request.is_object() || request.value("jsonrpc", "") != "2.0" ||
        !request.contains("method") || !request.at("method").is_string())
      throw -32600;
    reply["id"] = request.value("id", Json(nullptr));
    reply["result"] = Methods(request.at("method"), request.value("params", empty));
  }
  catch (int code)
  {
    reply["error"] = {{"code", code},
                      {"message", code == -32601   ? "Method not found"
                                  : code == -32602 ? "Invalid params"
                                  : code == -32600 ? "Invalid request"
                                                   : "Internal error"}};
  }
  catch (const std::exception&)
  {
    reply["error"] = {{"code", -32602}, {"message", "Invalid params"}};
  }
  return reply;
}
} // namespace

void RecordPreviewCoverage(int games, int missing)
{
  coverage = {ProfilePath(),games,missing,KeQueryInterruptTime()};
}
void RecordSetupResult(const char* activity,unsigned saved,unsigned skipped,const std::string& message)
{
  for (auto& j : jobs)
    if (j.state=="waiting_on_tv" && j.activity==activity && j.profile==ProfilePath())
      j.outcome = {{"saved",saved},{"skipped",skipped},{"message",message}};
}
void RecordTvResult(const char* state, unsigned posters, unsigned shows, unsigned episodes,
                    const std::string& message)
{
  for (auto& job : jobs)
  {
    if (job.state != "waiting_on_tv" || job.activity != "tv_art" || job.profile != ProfilePath())
      continue;
    job.state = state;
    job.outcome = {{"saved",posters + shows + episodes},{"posters",posters},
                   {"series_plots",shows},{"episode_plots",episodes},{"message",message}};
  }
}

int RunSetupJob(const std::vector<std::string>& parameters)
{
  if (parameters.size()!=1) return -1;
  for (auto& [provider,session] : pairSessions)
    if (session.id==parameters.front() && !session.dispatched)
    {
      session.dispatched=true;
      if (KeQueryInterruptTime()-session.started >= 600*ticksPerSecond || RemoteProvider(provider)["ready_on_console"]==true) return 0;
      auto settings=CServiceBroker::GetSettingsComponent()->GetSettings();
      auto setting=settings->GetSetting("services."+provider+"pair");
      if (setting) setting->OnSettingAction(setting);
      return 0;
    }
  for (auto& j : jobs)
  {
    if (j.id!=parameters.front() || j.state!="queued") continue;
    if (j.profile!=ProfilePath()) { j.state="cancelled"; return 0; }
    j.state="waiting_on_tv";
    try
    {
      if (j.activity=="scan_video" || j.activity=="scan_music")
      {
        const bool music = j.activity=="scan_music";
        if (SourceCount(music) <= 0 || ScanBusy(music))
        {
          j.state="skipped";
          return 0;
        }
        if (music) CMusicLibraryQueue::GetInstance().ScanLibrary("");
        else CVideoLibraryQueue::GetInstance().ScanLibrary("");
        j.state=ScanBusy(music) ? "running" : "scan_requested";
        j.outcome={{"verified",false},{"message","Check the library for the requested titles after scanning."}};
        return 0;
      }
      if ((j.activity=="tv_art" || j.activity=="movie_posters") &&
          (!SourcesUnlocked("video") || ScanBusy(false)))
      {
        j.state="skipped";
        return 0;
      }
      if (j.activity=="album_art" && (!SourcesUnlocked("music") || ScanBusy(true)))
      {
        j.state="skipped";
        return 0;
      }
      if (j.activity=="tv_art") ScanXboxTvArt({});
      else if (j.activity=="album_art" && SourcesUnlocked("music")) ScanXboxAlbumArt({});
      else if (j.activity=="movie_posters" && SourcesUnlocked("video")) ScanXboxMovieArt({"indexed"});
      else if (j.activity=="game_previews")
      {
        CFileItemList list;
        auto index=XFILE::CConsoleDirectory().OpenWallIndex();
        if (!index) throw std::runtime_error("Game library unavailable");
        const int total=index->Count({},false);
        ReadWallPage(*index,list,{},false,j.offset,48,{});
        index.reset();
        if (!list.IsEmpty()) AuditGameMedia(list);
        if (j.outcome.is_null()) j.outcome={{"audit_finished",false}};
        j.outcome["checked_page_size"]=list.Size();
        j.outcome["library_total"]=total;
        j.outcome["next_offset"]=list.Size() && j.offset+list.Size()<total ? Json(j.offset+list.Size()) : Json(nullptr);
      }
      if (j.state == "waiting_on_tv")
        j.state=j.outcome.is_null() ? "closed_on_tv" : "finished";
    }
    catch (...) { j.state="failed"; }
    return 0;
  }
  return -1;
}

// Stateless Streamable HTTP, MCP revision used by issue #29.
std::string DispatchMcp(const std::string& body, const std::string& ingress, McpHttp& http)
{
  if (!WithinMcpDepthLimit(body))
    return R"({"jsonrpc":"2.0","id":null,"error":{"code":-32700,"message":"JSON exceeds nesting limit"}})";
  const auto request = Json::parse(body, nullptr, false);
  Json reply = {{"jsonrpc", "2.0"}, {"id", nullptr}};
  auto error = [&](int code, const char* message) {
    reply["error"] = {{"code", code}, {"message", message}};
    return reply.dump();
  };
  if (request.is_discarded())
    return error(-32700, "Parse error");
  if (!request.is_object() || !request.contains("method") || !request["method"].is_string() ||
      !request.contains("jsonrpc") || request["jsonrpc"] != "2.0")
    return error(-32600, "Invalid request");
  if (request.contains("id") && !request["id"].is_string() && !request["id"].is_number_integer())
    return error(-32600, "Invalid request ID");
  reply["id"] = request.value("id", Json(nullptr));
  const auto params = request.value("params", empty);
  if (!params.is_object())
    return error(-32602, "Expected object parameters");
  const auto& method = request["method"];
  const auto meta = params.value("_meta",Json(nullptr));
  const bool modern = meta.is_object() && meta.contains("io.modelcontextprotocol/protocolVersion");
  const bool compatibilityInit = method == "initialize" && !modern;
  const bool versioned = modern || (!http.version.empty() && http.version != "2025-11-25" && !compatibilityInit);
  if (versioned)
  {
    http.status = "400 Bad Request";
    if (!modern || http.version.empty() || meta["io.modelcontextprotocol/protocolVersion"] != http.version)
      return error(-32020, "MCP-Protocol-Version does not match request metadata");
    if (http.version != "2026-07-28")
    {
      reply["error"] = {{"code",-32022},{"message","Unsupported protocol version"},
                        {"data",{{"supported",{"2026-07-28","2025-11-25"}},{"requested",http.version}}}};
      return reply.dump();
    }
    if (http.method != method)
      return error(-32020, "Mcp-Method does not match request method");
    if (method == "tools/call" || method == "resources/read" || method == "prompts/get")
    {
      const auto key = method == "resources/read" ? "uri" : "name";
      auto mirrored = http.name;
      if (mirrored.size() >= 11 && mirrored.compare(0,9,"=?base64?") == 0 &&
          mirrored.compare(mirrored.size()-2,2,"?=") == 0)
      {
        const auto encoded = mirrored.substr(9,mirrored.size()-11);
        mirrored = Base64::Decode(encoded);
        if (Base64::Encode(mirrored) != encoded) return error(-32020,"Invalid Mcp-Name encoding");
      }
      if (mirrored.empty() || !params.contains(key) || params[key] != mirrored)
        return error(-32020,"Mcp-Name does not match request parameters");
    }
    http.status = "200 OK";
  }
  if (!request.contains("id")) return {};
  if (modern || method == "server/discover")
  {
    if (!modern || meta["io.modelcontextprotocol/protocolVersion"]!="2026-07-28" ||
        (meta.contains("io.modelcontextprotocol/clientInfo") && !meta.at("io.modelcontextprotocol/clientInfo").is_object()) ||
        !meta.contains("io.modelcontextprotocol/clientCapabilities") || !meta.at("io.modelcontextprotocol/clientCapabilities").is_object())
    {
      http.status = "400 Bad Request";
      return error(-32602,"Missing or unsupported MCP request metadata");
    }
  }
  if (method == "server/discover" || method == "skills/list" || method == "skills/get" ||
      method == "resources/list" || method == "resources/read")
  {
    try { reply["result"] = SkillResponse(method, params); }
    catch (...) { return error(-32602, "Invalid skill resource or parameters"); }
  }
  else if (method == "initialize")
  {
    if (!params.contains("protocolVersion") || !params["protocolVersion"].is_string() ||
        !params.contains("clientInfo") || !params["clientInfo"].is_object() ||
        !params.contains("capabilities") || !params["capabilities"].is_object())
      return error(-32602, "Invalid initialize parameters");
    const char* version = params["protocolVersion"] == "2026-07-28" ? "2026-07-28" : "2025-11-25";
    reply["result"] = {{"protocolVersion", version}, {"capabilities", SkillCapabilities()},
                       {"serverInfo", {{"name", "kodi-xbox"}, {"version", "0.2"}}}};
  }
  else if (method == "ping")
    reply["result"] = empty;
  else if (method == "tools/list")
  {
    Json tool = {{"name", "dashboard_status"},
                 {"description", "Read Xbox status (window, uptime, RAM, FTP, volume), thermals (CPU temperature, board temperature, fan duty, ownership, settings, override TTL and recent change), controllers (connected Xbox input devices by physical port 1-4, empty device lists mean no detected XID device), storage (drive capacity and free space), or video_output (resolution, refresh rate and AV pack)."},
                 {"inputSchema", {{"type", "object"}, {"properties", empty}, {"additionalProperties", false}}},
                 {"annotations", {{"readOnlyHint", true}}}};
    tool["name"] = "dashboard";
    Json action = {{"type", "string"}, {"enum", {"status", "thermals", "controllers", "storage", "video_output"}}};
    tool["inputSchema"]["properties"]["action"] = action;
    tool["inputSchema"]["required"] = {"action"};
    action["enum"] = {"filters", "filter_values", "search", "details", "show_results", "focus", "save_states", "launch"};
    Json properties = {{"action", action},
      {"filters", {{"type", "object"}, {"description", "Field names from filters; each value is an array of alternatives. Use null for unknown metadata."},
                   {"additionalProperties", {{"type", "array"}, {"items", {{"type", {"string", "null"}}}}}}}},
      {"query",{{"type","string"},{"description","Case-insensitive title substring for search or show_results (omit filters.title), or substring for filter_values."}}},
      {"field", {{"type", "string"}, {"description", "Field for filter_values; counts predict toggling each choice."}}},
      {"game_id", {{"type", "string"}, {"description", "ID from search for details or focus. Focus selects a cover on the current results wall."}}},
      {"save_slot", {{"type","integer"},{"minimum",1},{"description","Launch only. Use a direct slot from save_states for the same game and version."}}},
      {"version_index", {{"type", "integer"}, {"minimum", 0}, {"description", "For launch or save_states, select an installed version from details."}}},
      {"sort", {{"type", "string"}, {"enum", {"play_count", "last_played"}},
                {"description", "Search only. Most launches or most recently launched first."}}},
      {"offset", {{"type", "integer"}, {"minimum", 0}}},
      {"limit", {{"type", "integer"}, {"minimum", 1}, {"maximum", 50}}}};
    Json games = {{"name", "games"}, {"description", "Use search with query to find titles without changing TV. show_results changes TV. For resume check save_states first. Only direct slots support save_slot. Launch exits Kodi."},
      {"inputSchema", {{"type", "object"}, {"properties", properties}, {"required", {"action"}}, {"additionalProperties", false}}}};
    Json screenshot = {{"name", "screenshot"}, {"description", "Capture the current Kodi screen on the Xbox and return it as a JPEG image."},
      {"inputSchema", {{"type", "object"}, {"properties", empty}, {"additionalProperties", false}}},
      {"annotations", {{"readOnlyHint", true}}}};
    Json media = {{"name", "media"}, {"description", "Find albums or movies by title. On explicit play, use play_movie with movie_id, play_album with album_id, or play_track with album_id and the string id from album_details. Verify queued starts with now_playing. Also browse recently added movies, see what is playing and time remaining, or pause and resume playback."},
      {"inputSchema", {{"type", "object"}, {"required", {"action"}}, {"additionalProperties", false},
        {"properties", {{"action", {{"type", "string"}, {"enum", {"search", "recent", "search_albums","album_details","play_album","play_track","play_movie","now_playing", "pause", "resume"}}}},
                        {"movie_id",{{"type","integer"},{"minimum",0}}},
                        {"track_id",{{"type","string"},{"minLength",1}}},
                        {"album_id",{{"type","integer"},{"minimum",1}}},
                        {"query", {{"type", "string"}, {"description", "Album or movie title or substring, required for search."}}},
                        {"limit", {{"type", "integer"}, {"minimum", 1}, {"maximum", 50}}},
                        {"offset", {{"type", "integer"}, {"minimum", 0}}}}}}}};
    Json fan = {{"name", "fan"},
      {"description", "Inspect or change Xbox cooling. get_state explains ownership, configured curve, override, temperatures and playback. set_curve takes target_temp_c and min_percent. set_manual takes percent and optional ttl_minutes (default 60); force permits below 20%. Speeds round up to even percentages. set_smc_auto returns control to firmware."},
      {"inputSchema", {{"type", "object"}, {"required", {"action"}}, {"additionalProperties", false},
        {"properties", {{"action", {{"type", "string"}, {"enum", {"get_state", "set_curve", "set_manual", "set_smc_auto"}}}},
                        {"target_temp_c", {{"type", "integer"}, {"description", "Target clamped to 40-68 degrees Celsius."}}},
                        {"min_percent", {{"type", "integer"}}}, {"percent", {{"type", "integer"}}},
                        {"ttl_minutes", {{"type", "integer"}, {"minimum", 1}, {"default", 60}}},
                        {"force", {{"type", "boolean"}, {"default", false}}}}}}}};
    Json history = {{"name", "thermals_history"}, {"description", "Read temperature and fan trends since Kodi started, up to four hours, with aggregate statistics."},
      {"inputSchema", {{"type", "object"}, {"required", {"minutes"}}, {"additionalProperties", false},
                       {"properties", {{"minutes", {{"type", "integer"}, {"minimum", 1}, {"maximum", 240}}}}}}},
      {"annotations", {{"readOnlyHint", true}}}};
    auto workflow = [&](const char* name,const char* description,Json actions,Json extra) {
      extra["action"] = {{"type","string"},{"enum",actions}};
      return Json{{"name",name},{"description",description},{"inputSchema",{{"type","object"},
          {"properties",extra},{"additionalProperties",false},{"required",{"action"}}}}};
    };
    const Json stringField = {{"type","string"}};
    auto xbins = workflow("xbins","Audit installed Xbox apps and emulators. Poll status with job_id until complete. Show eligible folders and versions first. Only after explicit user approval call upgrade_all with upgrade_plan or rollback with rollback_plan as plan and confirm=true. Never upgrade possible matches. Re-audit after changes.",
      {"audit","upgrade_all","rollback","status"},{{"job_id",stringField},{"plan",stringField},{"confirm",{{"type","boolean"}}}});
    auto setup = workflow("setup","Assess gaps. To start, supply activity and unique request_id. Poll status with job_id. Scan availability only means sources exist. scan_ended means the queue is idle. Verify library results.",
      {"assess","start","status"},{{"activity",{{"type","string"},{"enum",{"album_art","movie_posters","game_previews","tv_art","scan_video","scan_music"}}}},
      {"request_id",stringField},{"job_id",stringField},{"offset",{{"type","integer"},{"minimum",0},{"description","Game audit page start. Up to 48 tiles per job."}}}});
    auto remote = workflow("remote_access","For a phone or browser use tailscale.browser_url. Use mcp_url only for agents. Inspect connectivity, begin provider pairing on TV or poll a handoff.",
      {"get_state","begin_setup","setup_status"},{{"provider",{{"type","string"},{"enum",{"tailscale","ngrok"}}}},
      {"setup_id",stringField}});
    reply["result"] = {{"tools", Json::array({games, tool, media, screenshot, fan, history, setup, remote, xbins})}};
  }
  else if (method == "tools/call")
  {
    auto args = params.value("arguments", empty);
    auto name = params.value("name", std::string{});
    Json status;
    try
    {
      if (!args.is_object()) throw -32602;
      if (name == "screenshot" && args.empty())
      {
        reply["result"] = {{"content", Json::array({Screenshot()})}};
        if (modern) reply["result"]["resultType"] = "complete";
        return reply.dump();
      }
      if (name == "games") status = Methods("Xbox.Games", args);
      else if (name == "fan" && args == Json{{"action", "get_state"}})
        status = Dashboard({{"action", "thermals"}});
      else if (name == "fan")
      {
        kodi::cooling::Change(args);
        status = Dashboard({{"action", "thermals"}});
      }
      else if (name == "thermals_history" && args.size() == 1 && args.at("minutes").is_number_integer() &&
               args.at("minutes") >= 1 && args.at("minutes") <= 240)
        status = kodi::thermal::History(args.at("minutes").get<int>());
      else if (name == "dashboard") status = Dashboard(args);
      else if (name == "xbins") status = KODI::Xbox::Xbins::Tool(args);
      else if (name == "setup") status = Setup(args);
      else if (name == "remote_access") status = RemoteAccess(args,ingress);
      else if (name == "media") status = Media(args);
      else if (name == "dashboard_status" && args.empty())
        status = Methods("Xbox.GetDashboardStatus", empty);
      else throw -32602;
    }
    catch (int) { return error(-32602, "Unknown tool or invalid arguments"); }
    catch (const Json::exception&) { return error(-32602, "Invalid tool arguments"); }
    catch (const std::runtime_error& e)
    {
      reply["result"] = {{"isError", true}, {"content", Json::array({{{"type", "text"}, {"text", e.what()}}})}};
      if (modern) reply["result"]["resultType"] = "complete";
      return reply.dump();
    }
    reply["result"] = {{"structuredContent", status},
                       {"content", Json::array({{{"type", "text"}, {"text", status.dump()}}})}};
  }
  else
  {
    if (modern) http.status = "404 Not Found";
    return error(-32601, "Method not found");
  }
  if (modern && reply.contains("result"))
  {
    auto& result = reply["result"];
    result["resultType"]="complete";
    if (method=="tools/list") { result["ttlMs"]=300000; result["cacheScope"]="public"; }
  }
  return reply.dump();
}

std::string Dispatch(const std::string& body)
{
  auto request = Json::parse(body, nullptr, false);
  if (request.is_discarded())
    return R"({"jsonrpc":"2.0","id":null,"error":{"code":-32700,"message":"Parse error"}})";
  if (!request.is_array() || request.empty())
    return Call(request).dump();
  Json replies = Json::array();
  for (const auto& call : request)
    replies.push_back(Call(call));
  return replies.dump();
}

std::string Artwork(const std::string& token)
{
  if (token.rfind("game-", 0) == 0)
  {
    std::string art;
    {
      std::lock_guard lock(gameArtMutex);
      auto entry = gameArt.find(token);
      if (entry == gameArt.end() || artProfile != CSpecialProtocol::TranslatePath("special://profile/")) return {};
      art = entry->second;
    }
    if (art.rfind("image://", 0) != 0) return art;
    bool recache = false;
    auto cache = CServiceBroker::GetTextureCache();
    auto cached = cache->CheckCachedImage(art, recache);
    if (cached.empty() && art.rfind("image://music@", 0) == 0)
      return cache->CacheImage(art);
    return cached;
  }
  auto split = token.find('-');
  if (split == 0 || split > 9 ||
      token.substr(0, split).find_first_not_of("0123456789") != token.npos)
    return {};
  auto kind = token.substr(split + 1);
  if (kind != "poster" && kind != "thumb" && kind != "fanart")
    return {};
  CVideoDatabase db;
  if (!db.Open())
    return {};
  auto image = db.GetArtForItem(std::stoi(token.substr(0, split)), "movie", kind);
  if (image.empty())
    return {};
  bool needsRecaching;
  auto cached = CServiceBroker::GetTextureCache()->CheckCachedImage(image, needsRecaching);
  return cached.empty() ? CServiceBroker::GetTextureCache()->CacheImage(image) : cached;
}
} // namespace kodi::web
