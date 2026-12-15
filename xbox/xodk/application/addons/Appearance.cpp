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
#include "guilib/GUIAudioManager.h"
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
// GUI thread only. No preview is written to the profile's active selection.
const Pack* previewTheme{};
const Pack* previewPreset{};

std::string Path(const char* name)
{
  return CSpecialProtocol::TranslatePath(std::string("special://profile/") + name);
}

const char* Selection(Kind kind)
{
  if (kind == Kind::Sounds)
    return "omega-sounds.txt";
  return kind == Kind::MilkDrop ? "omega-preset.txt" : "omega-palette.txt";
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

const Pack* Active(Kind kind)
{
  try
  {
    const auto value = AddonUI::ReadProfile(Selection(kind), 64);
    for (const auto& pack : packs)
      if (pack.kind == kind && value == pack.file && Installed(pack))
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
  const auto marker = Path(Selection(pack.kind));
  if (enable ? (Installed(pack) && AtomicFile::WriteAtomic(marker, pack.file))
             : XFILE::CFile::Delete(marker))
    return true;
  AddonUI::Notice(title, "Could not save the selection. Check the pack and available space.");
  return false;
}

void Preview(const Pack& pack)
{
  if (pack.kind == Kind::Sounds)
  {
    auto& audio = CServiceBroker::GetGUI()->GetAudioManager();
    if (!audio.PreviewMenuSounds(pack.data))
    {
      AddonUI::Notice(title, "Enable Kodi interface sounds and check volume. Stop playback first if sounds are set to idle only.");
      return;
    }
    bool canceled = false;
    if (CGUIDialogYesNo::ShowAndGetInput("Menu sounds",
           std::string("Use ") + pack.name + "? Try Left and Right. Your previous sounds return in 15 seconds.",
           canceled, "Revert", "Keep", 15000) && !canceled)
      Select(pack, true);
    audio.Load();
    return;
  }
  if (pack.kind == Kind::Palette)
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
  const bool active = Active(pack.kind) == &pack;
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
  if (pack.kind == Kind::MilkDrop)
    actions = {"Preview with playing music", active ? "Disable" : "Start MilkDrop with this preset"};
  else
    actions = {active ? (pack.kind == Kind::Sounds ? "Disable and restore my sounds"
                                                   : "Disable and restore my colors")
                      : "Preview and enable"};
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
        (pack.kind == Kind::Sounds ? "Navigation, selection and notification cues. Uses Kodi interface volume."
         : pack.kind == Kind::MilkDrop ? "For classic projectM. Includes the original presets in rotation."
                     : "For Estuary. Disabling restores your usual palette."));
  }
  else if (!active && pick == static_cast<int>(actions.size()) - 2)
  {
    if (CGUIDialogYesNo::ShowAndGetInput(title, "Remove " + name + " from this profile?") &&
        (!Installed(pack) || !XFILE::CFile::Delete(Path(pack.file))))
      AddonUI::Notice(title, "Could not remove the verified file.");
  }
  else if (pack.kind == Kind::MilkDrop && pick == 0)
    Preview(pack);
  else if (active)
  {
    if (Select(pack, false))
    {
      if (pack.kind == Kind::Palette)
        Reload();
      else if (pack.kind == Kind::Sounds)
        CServiceBroker::GetGUI()->GetAudioManager().Load();
    }
  }
  else if (pack.kind != Kind::MilkDrop)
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

void Collect(std::vector<Resource>& items)
{
  const auto* sounds = Active(Kind::Sounds);
  const auto* palette = Active(Kind::Palette);
  const auto* preset = Active(Kind::MilkDrop);
  for (const auto& pack : packs)
  {
    const bool active = palette == &pack || preset == &pack || sounds == &pack;
    const bool installed = active || Installed(pack);
    const bool voice = pack.kind == Kind::Sounds;
    const bool music = pack.kind == Kind::MilkDrop;
    const std::string type = voice ? "Menu sounds" : music ? "MilkDrop" : "Estuary";
    items.push_back({pack.file, type + " · " + pack.name,
                     active ? "Enabled" : installed ? "Installed" : "Bundled",
                     std::string(pack.description) + ".",
                     std::string("Xbox Omega v1 · GPL-2.0-or-later. Installed in the current profile. ") +
                         (voice ? "Try the sounds for 15 seconds before keeping them."
                          : music ? "Play a song or station before previewing. Requires classic MilkDrop."
                                  : "Try the palette for 15 seconds before keeping it."),
                     voice || music ? "DefaultMusicSongs.png" : "DefaultAddonSkin.png",
                     installed});
  }
}

bool Open(const std::string& id)
{
  for (const auto& pack : packs)
    if (id == pack.file)
    {
      Details(pack);
      return true;
    }
  return false;
}

std::string SoundVoice()
{
  const auto* pack = Active(Kind::Sounds);
  return pack ? pack->data : "";
}

std::string Theme()
{
  const auto* pack = previewTheme ? previewTheme : Active(Kind::Palette);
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
  const auto* pack = previewPreset ? previewPreset : Active(Kind::MilkDrop);
  if (!pack || !Installed(*pack))
    return false;
  path = Path(pack->file);
  label = pack->name;
  return true;
}
} // namespace KODI::Xbox::Appearance
