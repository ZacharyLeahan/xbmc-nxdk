// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "FileItem.h"
#include "GameStateFiles.h"
#include "MameState.h"
#include "dialogs/GUIDialogSelect.h"
#include "utils/StringUtils.h"
#include <vector>

namespace KODI::GAME
{
struct GameSaveSlot
{
  int number;
  int64_t modified;
  std::string picture;
};

// Return -1 for cancel, 0 for a normal launch, or the one-based emulator slot.
inline int ChooseSave(CGUIDialogSelect& dialog, const CFileItem& game,
                      const std::vector<GameSaveSlot>& slots, XPORT::Method method,
                      uint32_t checksum, XPORT::Format format)
{
  using XPORT::Method;
  if (slots.empty() || method == Method::None)
    return 0;
  const bool direct = method == Method::Snes || method == Method::Automatic || method == Method::Latest;
  const bool surreal = method == Method::Surreal;
  bool browse = false;
  for (;;)
  {
    dialog.Reset();
    dialog.SetUseDetails(true);
    dialog.SetHeading(game.GetLabel());
    auto add = [&](const std::string& title, const std::string& detail, const std::string& image)
    {
      CFileItem row(title);
      row.SetLabel2(detail);
      if (!image.empty())
        row.SetArt("poster", image);
      dialog.Add(row);
    };
    const auto cover = game.GetArt("boxfront");
    const auto& latest = slots.front();
    auto detail = [&](int number, bool instructions = false) {
      if (format == XPORT::Format::Atari2600 && method == Method::BackBlack)
        return std::string(instructions ? "Quickly tap Back + Black together and release"
                                        : "Slot 1  /  May change player 2 difficulty");
      if (format == XPORT::Format::MednafenPce && !instructions)
        return StringUtils::Format("State {}  /  Press B if asked for a CUE file", number);
      if (format == XPORT::Format::Atari5200 && !instructions)
        return StringUtils::Format("Slot {}  /  May change controller settings", number);
      if (format == XPORT::Format::Pcsx && !instructions)
        return StringUtils::Format("State {}  /  May restore memory cards", number);
      if (method == Method::Mame)
        return instructions
            ? StringUtils::Format("Back + LT + click right stick, then {}", MAME::BUTTONS[number - 1])
            : StringUtils::Format("Button {}  /  Restore varies by game", MAME::BUTTONS[number - 1]);
      if (method == Method::Latest && number == latest.number)
      {
        const auto* entry = XPORT::LatestCore(checksum);
        return StringUtils::Format("Slot {}  /  {}", number, entry ? entry->title : "Emulator");
      }
      if (method == Method::BackBlack)
        return std::string("In game: hold Back and press Black to load");
      if (method == Method::Latest || method == Method::RightStick || method == Method::BothSticks)
        return StringUtils::Format("Game Utilities > Load State > State {}", number);
      if (surreal)
        return StringUtils::Format("In game: click right stick > Load State > Slot {}", number);
      return StringUtils::Format("Slot {}  /  {}", number,
                                 method == Method::Snes ? "SNES9XBox 1.53" : "CoinOPS");
    };
    const auto slotLabel = [&](int number) {
      return method == Method::Mame ? StringUtils::Format("Button {}", MAME::BUTTONS[number - 1])
                                    : StringUtils::Format("Slot {}", number);
    };
    if (browse)
    {
      for (const auto& slot : slots)
        add(slotLabel(slot.number), detail(slot.number),
            slot.picture.empty() ? cover : slot.picture);
    }
    else
    {
      add(direct ? "Resume" : (surreal ? "Resume in Surreal64" : "Resume in emulator"), detail(latest.number),
          latest.picture.empty() ? cover : latest.picture);
      add("Start normally", "Use the emulator's usual startup settings", cover);
      if (slots.size() > 1)
        add("Other saves", StringUtils::Format("{} saved slots", slots.size()),
            slots[1].picture.empty() ? cover : slots[1].picture);
    }
    dialog.SetSelected(0);
    dialog.Open();
    const int choice = dialog.GetSelectedItem();
    if (!dialog.IsConfirmed() || choice < 0)
    {
      if (!browse)
        return -1;
      browse = false;
      continue;
    }
    if (!browse && choice == 1)
      return 0;
    if (!browse && choice == 2)
    {
      browse = true;
      continue;
    }
    const auto& selected = browse ? slots.at(choice) : latest;
    if (method == Method::Snes || XPORT::Automatic(method, selected.number, latest.number))
      return selected.number;

    // A guided selection never sends an unverified slot number to a core.
    dialog.Reset();
    dialog.SetUseDetails(true);
    dialog.SetHeading(method == Method::Mame ? "Load position in MAMEoXtras" :
                      StringUtils::Format("Load slot {} in {}", selected.number,
                                          surreal ? "Surreal64" : "the emulator"));
    const char* step = method == Method::Mame ? "Launch, then open Load position" :
                       (method == Method::RightStick || method == Method::Latest) ? "Launch, then click the right stick" :
                       method == Method::BothSticks ? "Launch, then click both sticks" : "Launch game";
    add(step, detail(selected.number, true),
        selected.picture.empty() ? cover : selected.picture);
    dialog.SetSelected(0);
    dialog.Open();
    if (dialog.IsConfirmed() && dialog.GetSelectedItem() == 0)
      return selected.number;
  }
}
} // namespace KODI::GAME
