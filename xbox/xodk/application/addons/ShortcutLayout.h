// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace KODI::Xbox::ControllerMap::Layout
{
// XKS1 is fixed width. The first ten choices keep their original ASCII codes.
// Records contain indexes only. Never accept a command string from the profile.
constexpr std::string_view codes = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
constexpr size_t legacySlots = 20;
constexpr size_t slots = legacySlots + 10;
constexpr size_t legacyActions = 16;
constexpr size_t bytes = 4 + slots;

constexpr size_t Decode(char value)
{
  return codes.find(value);
}

inline bool Valid(std::string_view record, size_t actions)
{
  const bool legacy = record.size() == 4 + legacySlots && record.substr(0, 4) == "XKS1";
  if (!legacy && (record.size() != bytes || record.substr(0, 4) != "XKS2"))
    return false;
  for (size_t i = 4; i < record.size(); ++i)
  {
    const size_t index = Decode(record[i]);
    if (index >= actions || (i < 4 + legacySlots && index >= legacyActions))
      return false;
  }
  return true;
}

// Keep the original format until the profile actually needs playback bindings.
// Restoring both playback screens returns the profile to its older representation.
inline std::string Encode(const std::string& data)
{
  return data.find_first_not_of('0', legacySlots) == std::string::npos
             ? "XKS1" + data.substr(0, legacySlots)
             : "XKS2" + data;
}
} // namespace KODI::Xbox::ControllerMap::Layout
