// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxAddons.h"
#include "AddonUI.h"
#include "Apps.h"
#include "Xbins.h"
#include "Appearance.h"
#include "KodiSounds.h"
#include "AtomicFile.h"
#include "XboxWeather.h"
#include "OpenSubtitles.h"
#include "SaveBackups.h"
#include "XisoInstaller.h"
#include "ControllerMap.h"
#include "InternetRadio.h"
#ifdef KODI_XBOX_FFMPEG
#include "Jellyfin.h"
#endif

#include "../nativeports/NativePorts.h"
#include "FileItem.h"
#include "filesystem/File.h"
#include "platform/xbox/filesystem/XboxGameLibrary.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#ifdef KODI_XBOX_FFMPEG
#include "programs/GamePreviewRepair.h"
#endif
#include "ServiceBroker.h"
#include "dialogs/GUIDialogTextViewer.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "messaging/helpers/DialogOKHelper.h"
#include "utils/Variant.h"

#include <set>
#include <sstream>
#include <stdexcept>

namespace KODI::Xbox::Addons
{
namespace
{
struct Tool
{
  const char* key;
  const char* label;
  const char* icon;
  const char* summary;
  const char* help;
  void (*open)();
};

constexpr Tool tools[] = {
    {"xbins", "Xbins", "DefaultAddonGame.png",
     "Audit apps and emulators, upgrade verified builds and restore backups.",
     "Upgrade all replaces only supported launchers and saves a verified backup. Unrecognized and custom builds stay untouched.",
     Xbins::Browse},
#ifdef KODI_XBOX_FFMPEG
    {"artwork", "Find game artwork and previews", "DefaultPicture.png",
     "Check installed games for missing covers and video clips. Review matches before applying.",
     "Use a verified media pack or create stills from local previews. Existing artwork stays in place.",
     AuditInstalledGameMedia},
    {"jellyfin", "Jellyfin", "DefaultMovies.png",
     "Browse movies and episodes from your home server. Resume a video on this profile.",
     "Use Quick Connect on a trusted private network. Enter an IPv4 address and port. Direct play requires Xbox-compatible video.",
     Jellyfin::Browse},
#endif
    {"radio", "Internet radio", "DefaultMusicSongs.png",
     "Browse by genre or country, save favorite stations and watch MilkDrop.",
     "Search Radio Browser or add a public HTTPS MP3 stream. Select a saved station to listen immediately. Select MilkDrop in Music settings.",
     Radio::Browse},
    {"xiso", "Install Xbox disc image", "DefaultDVDRom.png",
     "Install an Xbox disc backup in a new folder and launch it from Games.",
     "Choose a local XISO, or place it in this profile's DiscImages folder. For split images pick Game.1.iso and keep Game.2.iso beside it.",
     Disc::Install},
    {"saves", "Save backups", "DefaultFolder.png",
     "Back up one slot or a whole game, check the copies and restore a save.",
     "Backups are separate for each Kodi profile. Restoring affects the Xbox save for everyone. A recovery copy is made before replacement.",
     Saves::Browse},
    {"subtitles", "OpenSubtitles", "DefaultAddonSubtitles.png",
     "Find subtitles by language and title or load a saved subtitle during playback.",
     "Start a local video, then open subtitle settings. Online search needs opensubtitles.json in your profile. Cached subtitles work offline.",
     [] { Subtitles::Browse(); }},
    {"weather", "Weather", "icons/sidemenu/weather.png",
     "See current conditions and a seven-day forecast for a city.",
     "Save up to three cities with Open-Meteo. Select current conditions to switch offline, refresh or forget a city.",
     Weather::Browse},
    {"appearance", "Themes and visualizations", "DefaultAddonSkin.png",
     "Try an Estuary palette, menu sounds or a MilkDrop preset.",
     "Preview colors or sounds before keeping them. Install, enable or remove bundled packs here. Select classic MilkDrop to use the presets.",
     nullptr},
    {"controller", "Controller shortcuts", "DefaultAddonGame.png",
     "Customize buttons for browsing, full-screen video and music visualizations.",
     "Choose a button and action, then review and save. Back stays available to exit. These shortcuts do not change gameplay controls.",
     ControllerMap::Edit},
};

constexpr char preferences[] = "XboxHiddenTools.txt";
using Hidden = std::set<std::string>;

const Tool* Find(const std::string& key)
{
  for (const auto& tool : tools)
    if (key == tool.key)
      return &tool;
  return nullptr;
}

Hidden ReadHidden()
{
  std::istringstream data(AddonUI::ReadProfile(preferences, 1024));
  Hidden hidden;
  std::string line;
  while (std::getline(data, line))
  {
    if (!Find(line) || !hidden.insert(line).second)
      throw std::runtime_error("Check XboxHiddenTools.txt in this profile. It contains unknown or duplicate entries.");
  }
  return hidden;
}

void Toggle(const Tool& tool)
{
  try
  {
    auto hidden = ReadHidden();
    if (!hidden.erase(tool.key))
      hidden.insert(tool.key);
    std::string data;
    for (const auto& key : hidden)
      data += key + "\n";
    const auto dest = CSpecialProtocol::TranslatePath(std::string("special://profile/") + preferences);
    if (!AtomicFile::WriteAtomic(dest, data) || ReadHidden() != hidden)
      AddonUI::Notice(tool.label, "Couldn't save the shortcut. Check free space.");
  }
  catch (const std::exception& error)
  {
    AddonUI::Notice(tool.label, error.what());
  }
}

void Row(CFileItemList& items, const std::string& key, const std::string& label,
         const std::string& icon, const std::string& summary, const std::string& help,
         const Tool* tool = nullptr, bool hidden = false)
{
  const bool folder = tool ? !tool->open : key != "refresh";
  auto item = std::make_shared<CFileItem>("addons://xbox/" + key + (folder && tool ? "/" : ""), folder);
  item->SetLabel(label);
  item->SetLabelPreformatted(true);
  item->SetArt("icon", icon);
  item->SetProperty("Xbox.Summary", summary);
  item->SetProperty("Xbox.Help", help);
  item->SetProperty("Xbox.Status", tool ? (hidden ? "Hidden shortcut" : "Built in") :
                                        (folder ? "Browse" : "Online"));
  if (tool)
  {
    item->SetProperty("Xbox.Tool", tool->key);
    item->SetProperty("Xbox.Hidden", hidden);
  }
  if (key == "games/")
    item->SetSpecialSort(SortSpecialOnTop);
  items.Add(item);
}

void RefreshRow(CFileItemList& items, const std::string& label)
{
  Row(items, "refresh", label, "DefaultNetwork.png",
      "Refresh the catalog of compatible Xbox games from GitHub.",
      "Requires an internet connection. Checking for updates never installs or replaces games.");
}
} // namespace

void AddRoot(CFileItemList& items)
{
  Row(items, "", "Xbox add-ons", "DefaultAddonGame.png",
      "Find games, manage updates and explore Xbox tools for music, video and more.",
      "Choose a tool with A or press White for details. Manage shortcuts brings hidden tools back.");
}

bool List(const std::string& section, CFileItemList& items)
{
  if (StringUtils::StartsWith(section, "apps"))
    return Apps::List(section, items);
  if (section.empty() || section == "shortcuts")
  {
    const bool manage = !section.empty();
    items.SetLabel(manage ? "Manage shortcuts" : "Xbox add-ons");
    if (!manage)
    {
      Row(items, "games/", "Get games", "DefaultAddonGame.png",
          "Download Xbox homebrew games. Check release details and memory requirements before installing.",
          "Select a game to see available versions and actions. Downloads are checked against the catalog.");
      Row(items, "installed/", "Installed", "DefaultAddonsInstalled.png",
          "Manage downloaded games, interface sounds, palettes and MilkDrop presets.",
          "Games and Kodi sounds keep a backup on removal. Bundled packs can be installed again. External files stay separate.");
      Row(items, "updates/", "Available game updates", "DefaultAddonsUpdates.png",
          "See newer releases for games installed through this catalog.",
          "Use Check for game updates for the latest list. Select a game to review its release before installing.");
      Row(items, "shortcuts/", "Manage shortcuts", "DefaultAddonsInstalled.png",
          "Show or hide built-in tools in Xbox add-ons for this profile.",
          "Press White on a tool to change its shortcut. Hiding a shortcut keeps the tool and its settings.");
      RefreshRow(items, "Check for game updates");
    }
    Hidden hidden;
    try
    {
      hidden = ReadHidden();
    }
    catch (const std::exception&)
    {
      // Keep every tool reachable. Toggle explains why a damaged file cannot be changed.
    }
    for (const auto& tool : tools)
    {
      const bool hide = hidden.count(tool.key) != 0;
      if (!hide || manage)
        Row(items, tool.key, hide ? std::string(tool.label) + " (hidden)" : tool.label,
            tool.icon, tool.summary, tool.help, &tool, hide);
    }
    return true;
  }
  if (section == "appearance" || section == "installed")
  {
    std::vector<Resource> resources;
    Appearance::Collect(resources);
    KodiSounds::Collect(resources);
    for (const auto& pack : resources)
    {
      if (section == "installed" && !pack.installed)
        continue;
      auto item = std::make_shared<CFileItem>("addons://xbox/resources/" + pack.id, false);
      item->SetLabel(pack.label);
      item->SetLabel2(pack.status);
      item->SetLabelPreformatted(true);
      item->SetArt("icon", pack.icon);
      item->SetProperty("Xbox.Resource", pack.id);
      item->SetProperty("Xbox.Status", pack.status);
      item->SetProperty("Xbox.RowStatus", pack.status);
      item->SetProperty("Xbox.Summary", pack.summary);
      item->SetProperty("Xbox.Help", pack.details);
      items.Add(item);
    }
    if (section == "appearance")
    {
      items.SetLabel("Themes and visualizations");
      return true;
    }
  }
  if (section != "games" && section != "installed" && section != "updates")
    return false;

  items.SetLabel(section == "games" ? "Get games" :
                 section == "installed" ? "Installed" : "Available game updates");
  CFileItemList catalog;
  CFileItemList external;
  // A package manager must never take ownership of a manually installed title.
  NativePorts::AddStandalone(catalog, external, true);
  // Use only the catalog's stable paths. Do not scan the Games wall, open
  // network sources or download artwork while the user scrolls the browser.
  std::vector<std::string> paths;
  for (const auto& item : catalog)
    paths.push_back(item->GetPath());
  const auto covers = paths.empty() ? std::map<std::string, std::string>{}
                                    : ReadGameCoverChoices(paths);
  for (const auto& item : catalog)
  {
    NativePorts::DescribePackage(*item);
    const auto status = item->GetProperty("native.availability").asString();
    if ((section == "installed" && !item->GetProperty("Xbox.Installed").asBoolean()) ||
        (section == "updates" && status != "Update available"))
      continue;
    const auto cover = covers.find(StringUtils::ToLower(item->GetPath()));
    if (cover != covers.end() && URIUtils::IsDOSPath(cover->second) &&
        URIUtils::HasExtension(cover->second, ".png|.jpg|.jpeg") &&
        XFILE::CFile::Exists(cover->second))
    {
      item->SetArt("thumb", cover->second);
      item->SetArt("poster", cover->second);
    }
    item->ClearProperty("native.badge");
    item->SetProperty("Xbox.Status", item->GetLabel2());
    item->SetProperty("Xbox.RowStatus", item->GetLabel2());
    item->SetProperty("Xbox.Summary", item->GetProperty("Addon.Summary"));
    item->SetProperty("Xbox.Help", item->GetProperty("Addon.Description"));
    items.Add(item);
  }
  if (items.IsEmpty())
  {
    if (section == "installed")
    {
      Row(items, "games/", "Get games", "DefaultAddonGame.png",
          "No managed packages yet. Browse games.", "Only games installed through the catalog appear here.");
      Row(items, "appearance/", "Themes and visualizations", "DefaultAddonSkin.png",
          "Choose a palette, visualization or sound pack.", "Installed packs appear here.");
    }
    else
      RefreshRow(items, section == "updates" ? "No updates listed. Check again" : "Refresh catalog");
  }
  return true;
}

DetailAction Details(const CFileItem& item)
{
  if (item.HasProperty("Xbox.App"))
  {
    if (item.GetProperty("Xbox.App").asString() != "open")
      return DetailAction::Open;
    Apps::Details(item);
    return DetailAction::Refresh;
  }
  const auto* tool = Find(item.GetProperty("Xbox.Tool").asString());
  std::vector<std::string> choices{item.HasProperty("Xbox.Package") ? "Manage game" : "Open",
                                   "About and requirements"};
  if (tool)
    choices.emplace_back(item.GetProperty("Xbox.Hidden").asBoolean()
                             ? "Show in Xbox add-ons"
                             : "Hide from Xbox add-ons");
  switch (AddonUI::Choose(item.GetLabel(), choices))
  {
    case 0:
      return DetailAction::Open;
    case 1:
      if (auto* viewer = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogTextViewer>(
              WINDOW_DIALOG_TEXT_VIEWER))
      {
        viewer->SetHeading(item.GetLabel());
        viewer->SetText(item.GetProperty("Xbox.Summary").asString() + "\n\n" +
                        item.GetProperty("Xbox.Help").asString());
        viewer->Open();
      }
      break;
    case 2:
      if (tool)
      {
        Toggle(*tool);
        return DetailAction::Refresh;
      }
      break;
  }
  return DetailAction::None;
}

bool Open(const CFileItem& item)
{
  if (Apps::Open(item))
    return true;
  for (const auto& tool : tools)
  {
    if (tool.open && item.IsPath(std::string("addons://xbox/") + tool.key))
    {
      tool.open();
      return true;
    }
  }
  if (item.HasProperty("Xbox.Resource"))
  {
    const auto id = item.GetProperty("Xbox.Resource").asString();
    return Appearance::Open(id) || KodiSounds::Open(id);
  }
  if (item.IsPath("addons://xbox/refresh"))
  {
    if (NativePorts::CheckForUpdates())
      KODI::MESSAGING::HELPERS::ShowOKDialogText("Get games", "Game catalog refreshed.");
    return true;
  }
  if (item.HasProperty("Xbox.Package"))
  {
    NativePorts::ManagePackage(item);
    return true;
  }
  return false;
}
} // namespace KODI::Xbox::Addons
