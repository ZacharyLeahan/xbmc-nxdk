// SPDX-License-Identifier: GPL-2.0-or-later
#include "Appearance.h"

#include "AddonUI.h"
#include "AppearanceResources.h"
#include "AtomicFile.h"
#include "ServiceBroker.h"
#include "addons/Skin.h"
#include "application/ApplicationComponents.h"
#include "application/ApplicationPlayer.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "messaging/ApplicationMessenger.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/Variant.h"

#include <stdexcept>

namespace KODI::Xbox::Appearance
{
namespace
{
constexpr char title[] = "Themes and visualizations";
// GUI thread only. Neither preview is written to the profile's active selection.
const Pack* previewTheme{};
const Pack* previewPreset{};

std::string Path(const char* name)
{
  return CSpecialProtocol::TranslatePath(std::string("special://profile/") + name);
}

const char* Selection(bool visual)
{
  return visual ? "omega-preset.txt" : "omega-palette.txt";
}

bool Installed(const Pack& pack)
{
  try
  {
    return AddonUI::ReadProfile(pack.file, 8192) == pack.data;
  }
  catch (const std::exception&)
  {
    return false;
  }
}

const Pack* Active(bool visual)
{
  try
  {
    const auto value = AddonUI::ReadProfile(Selection(visual), 64);
    for (const auto& pack : packs)
      if (pack.visual == visual && value == pack.file && Installed(pack))
        return &pack;
  }
  catch (const std::exception&)
  {
    // Missing, corrupt or unknown packages fall back to the user's normal settings.
  }
  return nullptr;
}

void Reload()
{
  CServiceBroker::GetAppMessenger()->PostMsg(TMSG_EXECUTE_BUILT_IN, -1, -1, nullptr, "ReloadSkin");
}

bool Select(const Pack& pack, bool enable)
{
  const auto marker = Path(Selection(pack.visual));
  if (enable ? (Installed(pack) && AtomicFile::WriteAtomic(marker, pack.file))
             : XFILE::CFile::Delete(marker))
    return true;
  AddonUI::Notice(title, "Could not save the selection. Check the pack and available space.");
  return false;
}

void Preview(const Pack& pack)
{
  if (!pack.visual)
  {
    if (!g_SkinInfo || g_SkinInfo->ID() != "skin.estuary")
    {
      AddonUI::Notice(title, "This palette requires Estuary.");
      return;
    }
    previewTheme = &pack;
    Reload();
    return;
  }

  const auto player = CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>();
  if (!player->IsPlayingAudio())
  {
    AddonUI::Notice(title, "Start a song or radio station, then preview this preset. Back ends the preview.");
    return;
  }
  auto& wm = CServiceBroker::GetGUI()->GetWindowManager();
  previewPreset = &pack;
  wm.ActivateWindow(WINDOW_VISUALISATION);
  if (!wm.IsWindowActive(WINDOW_VISUALISATION))
    previewPreset = nullptr;
}

void Details(const Pack& pack)
{
  const bool managed = Installed(pack);
  const bool active = Active(pack.visual) == &pack;
  const std::string name(pack.name);
  if (!managed)
  {
    if (XFILE::CFile::Exists(Path(pack.file)))
    {
      AddonUI::Notice(title, std::string("A different file named ") + pack.file +
                      " already exists in this profile. It was left untouched.");
      return;
    }
    if (!CGUIDialogYesNo::ShowAndGetInput(name, std::string(pack.description) +
            ". Original Xbox Omega resource, v1. Install for this profile?"))
      return;
    if (!AtomicFile::WriteAtomic(Path(pack.file), pack.data) || !Installed(pack))
    {
      AddonUI::Notice(title, "Could not install and verify the pack. Check free space.");
      return;
    }
  }

  std::vector<std::string> actions;
  if (pack.visual)
    actions = {"Preview with playing music", active ? "Disable" : "Start MilkDrop with this preset"};
  else
    actions = {active ? "Disable and restore my colors" : "Preview and enable"};
  if (!active)
    actions.emplace_back("Remove from this profile");
  actions.emplace_back("Details");
  const int pick = AddonUI::Choose(name + (active ? " · Enabled" : " · Installed"), actions);
  if (pick < 0)
    return;
  if (pick == static_cast<int>(actions.size()) - 1)
  {
    AddonUI::Notice(name, std::string(pack.description) +
        ". Xbox Omega v1, GPL-2.0-or-later. Verified against the bundled resource. " +
        (pack.visual ? "For classic projectM. Includes the original presets in rotation."
                     : "For Estuary. Disabling restores your usual palette."));
  }
  else if (!active && pick == static_cast<int>(actions.size()) - 2)
  {
    if (CGUIDialogYesNo::ShowAndGetInput(title, "Remove " + name + " from this profile?") &&
        (!Installed(pack) || !XFILE::CFile::Delete(Path(pack.file))))
      AddonUI::Notice(title, "Could not remove the verified file.");
  }
  else if (pack.visual && pick == 0)
    Preview(pack);
  else if (active)
  {
    if (Select(pack, false) && !pack.visual)
      Reload();
  }
  else if (!pack.visual)
    Preview(pack);
  else
  {
    const auto settings = CServiceBroker::GetSettingsComponent()->GetSettings();
    if (settings->GetString(CSettings::SETTING_MUSICPLAYER_VISUALISATION) !=
        "visualization.xbox.projectm")
    {
      AddonUI::Notice(title, "Select classic MilkDrop in Music settings before enabling this preset.");
      return;
    }
    if (Select(pack, true))
      AddonUI::Notice(title, name + " will start next time you open MilkDrop.");
  }
}
} // namespace

void Browse()
{
  std::vector<std::string> labels;
  const auto* palette = Active(false);
  const auto* preset = Active(true);
  for (const auto& pack : packs)
  {
    std::string row = pack.visual ? "MilkDrop   ·   " : "Estuary   ·   ";
    row += pack.name;
    if (palette == &pack || preset == &pack)
      row += "   ·   Enabled";
    else if (Installed(pack))
      row += "   ·   Installed";
    labels.push_back(row);
  }
  const int pick = AddonUI::Choose(title, labels);
  if (pick >= 0)
    Details(packs[pick]);
}

std::string Theme()
{
  const auto* pack = previewTheme ? previewTheme : Active(false);
  return pack ? pack->data : "";
}

void FinishPreview(bool loaded)
{
  if (!previewTheme)
    return;
  const auto& pack = *previewTheme;
  previewTheme = nullptr;
  bool canceled = false;
  if (!loaded || !CGUIDialogYesNo::ShowAndGetInput(title,
         std::string("Keep ") + pack.name + "? Your previous colors return in 15 seconds.",
         canceled, "Revert", "Keep", 15000) || canceled || !Select(pack, true))
    Reload();
}

bool PreviewingPreset()
{
  return previewPreset != nullptr;
}

void EndPresetPreview()
{
  previewPreset = nullptr;
}

bool Preset(std::string& path, std::string& label)
{
  const auto* pack = previewPreset ? previewPreset : Active(true);
  if (!pack || !Installed(*pack))
    return false;
  path = Path(pack->file);
  label = pack->name;
  return true;
}
} // namespace KODI::Xbox::Appearance
