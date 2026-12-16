// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace KODI::GAME::MAME
{
// MAMEoXtras 2026 source, MAME/src/usrintrf.c and MAMEoX/Sources/
// xbox_JoystickMouse.c. The numeric slot order differs from the prompt.
constexpr std::string_view BUTTONS = "AXBY";

// A legal MAMESAVE header alone does not guarantee driver support.
// Limit the offer to driver/index pairs verified across a fresh launch.
inline bool SupportsRestore(std::string_view driver, std::string_view mode)
{
  return driver == "matchit" && mode == "mame2026:2519";
}

inline bool StateHeader(std::string_view bytes, std::string_view driver)
{
  // MAME/src/state.c. The driver checks its own build signature when loading.
  return bytes.size() >= 24 && bytes.substr(0, 8) == "MAMESAVE" && bytes[8] == 1 &&
         !(bytes[9] & ~1) && !driver.empty() && driver.size() < 10 &&
         driver.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == driver.npos &&
         bytes.substr(10, driver.size()) == driver &&
         std::all_of(bytes.begin() + 10 + driver.size(), bytes.begin() + 20,
                     [](char b) { return !b; });
}

inline bool VerifiedState(std::string_view header, std::string_view driver, uint64_t length)
{
  return driver == "matchit" && length == 268313 && StateHeader(header, driver) &&
         header.substr(20, 4) == std::string_view("\x0b\xf2\x00\xbe", 4);
}
} // namespace KODI::GAME::MAME
