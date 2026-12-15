// SPDX-License-Identifier: GPL-2.0-or-later
#include "ControllerMap.h"

#include "AtomicFile.h"
#include "ShortcutLayout.h"
#include "ServiceBroker.h"
#include "dialogs/GUIDialogOK.h"
#include "dialogs/GUIDialogSelect.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/WindowIDs.h"
#include "input/InputManager.h"
#include "input/actions/Action.h"
#include "input/keyboard/Key.h"
#include "input/keyboard/KeyIDs.h"
#include "utils/Variant.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

namespace KODI::Xbox::ControllerMap
{
namespace
{
// Persisted positions in XKS1 and XKS2. Append actions only. No custom built-ins from disk.
constexpr struct { const char* name; int id; } screens[] = {
    {"Home", WINDOW_HOME}, {"Games", WINDOW_PROGRAMS}, {"Videos", WINDOW_VIDEO_NAV},
    {"Music", WINDOW_MUSIC_NAV}, {"Full-screen video", WINDOW_FULLSCREEN_VIDEO},
    {"Music visualization", WINDOW_VISUALISATION}};
constexpr struct { const char* name; uint32_t id; } keys[] = {
    {"Black", KEY_BUTTON_BLACK}, {"White", KEY_BUTTON_WHITE}, {"Y", KEY_BUTTON_Y},
    {"Start", KEY_BUTTON_START}, {"Left stick click", KEY_BUTTON_LEFT_THUMB_BUTTON}};
constexpr struct { const char* name; const char* command; int window = 0; } actions[] = {
    {"Use existing keymap", ""},
    {"Add-ons", "ActivateWindow(AddonBrowser)"},
    {"Settings", "ActivateWindow(Settings)"},
    {"System information", "ActivateWindow(SystemInfo)"},
    {"Now playing", "FullScreen"},
    {"Play or pause", "PlayPause"},
    {"Context menu", "ContextMenu"},
    {"Show information", "Info"},
    {"Queue item", "Queue"},
    {"Open playlist", "Playlist"},
    {"Xbox add-ons", "ActivateWindow(AddonBrowser,addons://xbox/,return)"},
    {"Get games", "ActivateWindow(AddonBrowser,addons://xbox/games/,return)"},
    {"Consoles", "ActivateWindow(Programs,consoles://platforms/,return)"},
    {"File manager", "ActivateWindow(FileManager)"},
    {"Weather", "ActivateWindow(Weather)"},
    {"Favorites", "ActivateWindow(FavouritesBrowser)"},
    {"Playback controls", "OSD", -1},
    {"Subtitle settings", "ActivateWindow(osdsubtitlesettings)", WINDOW_FULLSCREEN_VIDEO},
    {"Audio settings", "ActivateWindow(osdaudiosettings)", WINDOW_FULLSCREEN_VIDEO},
    {"Skip back", "StepBack", WINDOW_FULLSCREEN_VIDEO},
    {"Skip forward", "StepForward", WINDOW_FULLSCREEN_VIDEO},
    {"Playback diagnostics", "PlayerProcessInfo", WINDOW_FULLSCREEN_VIDEO},
    {"Choose a preset", "ShowPreset", WINDOW_VISUALISATION},
    {"Next preset", "NextPreset", WINDOW_VISUALISATION},
    {"Previous preset", "PreviousPreset", WINDOW_VISUALISATION},
    {"Lock or unlock preset", "LockPreset", WINDOW_VISUALISATION}};

bool Allowed(int screen, size_t index)
{
  const bool playing = screen == WINDOW_FULLSCREEN_VIDEO || screen == WINDOW_VISUALISATION;
  if (playing)
    return index == 0 || index == 4 || index == 5 || index == 7 ||
           actions[index].window == -1 || actions[index].window == screen;
  return actions[index].window == 0;
}

const char* ActionName(int screen, size_t index)
{
  if (index == 4 && (screen == WINDOW_FULLSCREEN_VIDEO || screen == WINDOW_VISUALISATION))
    return "Return to library";
  return actions[index].name;
}

constexpr size_t slots = std::size(screens) * std::size(keys);
static_assert(std::size(actions) <= Layout::codes.size());
static_assert(slots == Layout::slots);
const char* const heading = "Controller shortcuts";

std::string Path()
{
  return CSpecialProtocol::TranslatePath("special://profile/xbox-shortcuts.dat");
}

bool Read(std::string& data)
{
  XFILE::CFile file;
  const auto path = Path();
  if (!XFILE::CFile::Exists(path))
  {
    data.assign(slots, '0');
    return true;
  }
  char raw[Layout::bytes];
  if (!file.Open(path))
    return false;
  const auto length = file.GetLength();
  if (length < 4 || length > static_cast<int64_t>(sizeof(raw)) ||
      file.Read(raw, length) != length ||
      !Layout::Valid({raw, static_cast<size_t>(length)}, std::size(actions)))
    return false;
  data.assign(raw + 4, length - 4);
  data.resize(slots, '0');
  for (size_t i = 0; i < slots; ++i)
    if (!Allowed(screens[i / std::size(keys)].id, Layout::Decode(data[i])))
      return false;
  return true;
}

bool Store(const std::string& data)
{
  auto& input = CServiceBroker::GetInputManager();
  std::string readback;
  if (!AtomicFile::WriteAtomic(Path(), Layout::Encode(data)) || !Read(readback) ||
      readback != data || !input.ReloadKeymaps())
    return false;
  for (size_t i = 0; i < slots; ++i)
  {
    const auto index = Layout::Decode(data[i]);
    if (index && input.GetAction(screens[i / std::size(keys)].id,
                                 CKey(keys[i % std::size(keys)].id), false).GetName() !=
                     actions[index].command)
      return false;
  }
  return true;
}

bool Confirm(std::string& current, const std::string& next, const std::string& question)
{
  if (next == current || !CGUIDialogYesNo::ShowAndGetInput(
          heading, question + "[CR]Only this Kodi profile changes. Back and navigation stay available."))
    return true;
  if (Store(next))
  {
    current = next;
    return true;
  }
  const bool restored = Store(current);
  CGUIDialogOK::ShowAndGetInput(heading, restored ? "Could not apply changes. Previous shortcuts restored."
      : "Could not verify shortcuts. Check the profile drive and restart Kodi.");
  return false;
}

int Choose(CGUIDialogSelect& menu, const std::string& title,
           const std::vector<std::string>& options, int selected = 0)
{
  menu.Reset();
  menu.SetHeading(title);
  for (const auto& option : options)
    menu.Add(option);
  menu.SetSelected(selected);
  menu.Open();
  return menu.IsConfirmed() ? menu.GetSelectedItem() : -1;
}
} // namespace

void Overlay(const std::function<void(int, uint32_t, const char*)>& apply)
{
  std::string data;
  if (!Read(data))
    return;
  for (size_t i = 0; i < slots; ++i)
    if (data[i] != '0')
      apply(screens[i / std::size(keys)].id, keys[i % std::size(keys)].id,
            actions[Layout::Decode(data[i])].command);
}

bool IsWindowShortcut(std::string_view command)
{
  return command.find("ActivateWindow(") == 0 &&
         std::any_of(std::begin(actions), std::end(actions),
                     [command](const auto& action) { return command == action.command; });
}

void Edit()
{
  auto* menu = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(
      WINDOW_DIALOG_SELECT);
  if (!menu)
    return;
  std::string data;
  if (!Read(data))
  {
    CGUIDialogOK::ShowAndGetInput(heading,
        "Invalid xbox-shortcuts.dat. Kodi will use your existing keymaps. Move the file out of this profile to edit.");
    return;
  }
  int screen = 0;
  while (true)
  {
    std::vector<std::string> windows;
    for (const auto& window : screens)
      windows.emplace_back(window.name);
    if (data.find_first_not_of('0') != std::string::npos)
      windows.emplace_back("Restore all shortcuts in this profile");
    screen = Choose(*menu, heading, windows, screen);
    if (screen < 0)
      return;
    if (screen == std::size(screens))
    {
      if (!Confirm(data, std::string(slots, '0'), "Restore your existing keymaps on every screen?"))
        return;
      screen = 0;
      continue;
    }
    int button = 0;
    while (true)
    {
      std::vector<std::string> buttons;
      for (size_t i = 0; i < std::size(keys); ++i)
      {
        const auto index = Layout::Decode(data[screen * std::size(keys) + i]);
        const auto active = CServiceBroker::GetInputManager().GetAction(
            screens[screen].id, CKey(keys[i].id)).GetName();
        std::string label = active.empty() ? "Unassigned" : active;
        if (index)
          label = active == actions[index].command ? ActionName(screens[screen].id, index) : "Inactive shortcut";
        buttons.emplace_back(std::string(keys[i].name) + "   ·   " + label);
      }
      button = Choose(*menu, screens[screen].name, buttons, button);
      if (button < 0)
        break;
      const auto slot = screen * std::size(keys) + button;
      std::vector<std::string> options;
      std::vector<size_t> indexes;
      int selected = 0;
      for (size_t i = 0; i < std::size(actions); ++i)
      {
        if (!Allowed(screens[screen].id, i))
          continue;
        // Keep an existing binding editable, but do not offer actions that
        // require a media list on Home, or a same-window jump in Games.
        if (Layout::Decode(data[slot]) == i)
          selected = static_cast<int>(options.size());
        else if ((screens[screen].id == WINDOW_HOME && i >= 6 && i <= 8) ||
                 (screens[screen].id == WINDOW_PROGRAMS && (i == 8 || i == 12)))
          continue;
        indexes.push_back(i);
        options.emplace_back(ActionName(screens[screen].id, i));
      }
      const auto title = std::string(screens[screen].name) + "   ·   " + keys[button].name;
      const auto chosen = Choose(*menu, title, options, selected);
      if (chosen < 0)
        continue;
      const auto index = indexes[chosen];
      auto next = data;
      next[slot] = Layout::codes[index];
      if (!Confirm(data, next, title + "[CR]" + options[chosen] + "?"))
        return;
    }
  }
}
} // namespace KODI::Xbox::ControllerMap
