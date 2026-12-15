// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxAddons.h"
#include "Appearance.h"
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
#ifdef KODI_XBOX_FFMPEG
#include "programs/GamePreviewRepair.h"
#endif
#include "messaging/helpers/DialogOKHelper.h"
#include "utils/Variant.h"

namespace KODI::Xbox::Addons
{
namespace
{
void Row(CFileItemList& items, const std::string& key, const std::string& label,
         const std::string& icon, bool folder = true)
{
  auto item = std::make_shared<CFileItem>("addons://xbox/" + key, folder);
  item->SetLabel(label);
  item->SetLabelPreformatted(true);
  item->SetArt("icon", icon);
  if (key == "games/")
    item->SetSpecialSort(SortSpecialOnTop);
  items.Add(item);
}
} // namespace

void AddRoot(CFileItemList& items)
{
  Row(items, "", "Xbox add-ons", "DefaultAddonGame.png");
}

bool List(const std::string& section, CFileItemList& items)
{
  if (section.empty())
  {
    items.SetLabel("Xbox add-ons");
    Row(items, "games/", "Get games", "DefaultAddonGame.png");
    Row(items, "installed/", "Installed games", "DefaultAddonsInstalled.png");
    Row(items, "updates/", "Available game updates", "DefaultAddonsUpdates.png");
#ifdef KODI_XBOX_FFMPEG
    Row(items, "jellyfin", "Jellyfin", "DefaultMovies.png", false);
    Row(items, "artwork", "Find game artwork and previews", "DefaultPicture.png", false);
#endif
    Row(items, "radio", "Internet radio", "DefaultMusicSongs.png", false);
    Row(items, "xiso", "Install Xbox disc image", "DefaultDVDRom.png", false);
    Row(items, "saves", "Save backups", "DefaultFolder.png", false);
    Row(items, "subtitles", "OpenSubtitles", "DefaultAddonSubtitles.png", false);
    Row(items, "weather", "Weather", "icons/sidemenu/weather.png", false);
    Row(items, "appearance", "Themes and visualizations", "DefaultAddonSkin.png", false);
    Row(items, "controller", "Controller shortcuts", "DefaultAddonGame.png", false);
    Row(items, "refresh", "Check for game updates", "DefaultNetwork.png", false);
    return true;
  }
  if (section != "games" && section != "installed" && section != "updates")
    return false;

  items.SetLabel(section == "games" ? "Get games" :
                 section == "installed" ? "Installed games" : "Available game updates");
  CFileItemList catalog;
  CFileItemList external;
  // A package manager must never take ownership of a manually installed title.
  NativePorts::AddStandalone(catalog, external, true);
  for (const auto& item : catalog)
  {
    NativePorts::DescribePackage(*item);
    const auto status = item->GetProperty("native.availability").asString();
    if ((section == "installed" && !item->GetProperty("Xbox.Installed").asBoolean()) ||
        (section == "updates" && status != "Update available"))
      continue;
    items.Add(item);
  }
  if (items.IsEmpty())
    Row(items, "refresh", section == "updates" ? "No updates listed. Check again"
                                               : "No managed games. Refresh catalog",
        "DefaultNetwork.png", false);
  return true;
}

bool Open(const CFileItem& item)
{
#ifdef KODI_XBOX_FFMPEG
  if (item.IsPath("addons://xbox/jellyfin"))
  {
    Jellyfin::Browse();
    return true;
  }
  if (item.IsPath("addons://xbox/artwork"))
  {
    AuditInstalledGameMedia();
    return true;
  }
#endif
  if (item.IsPath("addons://xbox/radio"))
  {
    Radio::Browse();
    return true;
  }
  if (item.IsPath("addons://xbox/xiso"))
  {
    Disc::Install();
    return true;
  }
  if (item.IsPath("addons://xbox/saves"))
  {
    Saves::Browse();
    return true;
  }
  if (item.IsPath("addons://xbox/subtitles"))
  {
    Subtitles::Browse();
    return true;
  }
  if (item.IsPath("addons://xbox/weather"))
  {
    Weather::Browse();
    return true;
  }
  if (item.IsPath("addons://xbox/appearance"))
  {
    Appearance::Browse();
    return true;
  }
  if (item.IsPath("addons://xbox/controller"))
  {
    ControllerMap::Edit();
    return true;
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
