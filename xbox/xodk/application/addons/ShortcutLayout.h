// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace KODI::Xbox::ControllerMap::Layout
{
// XKS1 is fixed width. The first ten choices keep their original ASCII codes.
// Records contain indexes only. Never accept a command string from the profile.
constexpr std::string_view codes = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
constexpr size_t slots = 20;
constexpr size_t bytes = 4 + slots;

constexpr size_t Decode(char value)
{
  return codes.find(value);
}

inline bool Valid(std::string_view record, size_t actions)
{
  return record.size() == bytes && record.substr(0, 4) == "XKS1" &&
         std::all_of(record.begin() + 4, record.end(),
                     [actions](char value) { return Decode(value) < actions; });
}
} // namespace KODI::Xbox::ControllerMap::Layout
