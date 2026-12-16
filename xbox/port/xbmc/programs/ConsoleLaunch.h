// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <string>
#include <utility>

namespace KODI::GAME
{
// A PlayStation placeholder is not a disc. Never guess between multiple images.
template<typename Exists>
std::string ResolveDiscImage(const std::string& stem, Exists exists)
{
  std::string image;
  for (const auto* ext : {".bin", ".img", ".iso", ".pbp"})
    if (exists(stem + ext))
    {
      if (!image.empty()) return {};
      image = stem + ext;
    }
  return image;
}

// Resolve after the user chooses a version. The tile and saved preference keep
// the original marker path. Only the emulator receives the underlying media.
template<typename Exists>
bool ResolveConsoleLaunch(std::string& path, std::string& emulator, std::string& mode, Exists exists)
{
  auto upper = [](std::string s) {
    for (char& c : s)
      if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    return s;
  };
  const auto slash = emulator.find_last_of("\\/");
  if (mode != "id" || slash == std::string::npos ||
      upper(emulator.substr(slash + 1)) != "DEFAULT.XBE")
    return true;
  const auto dir = emulator.substr(0, slash + 1);
  if (path.size() <= dir.size() + 4 || upper(path.substr(0, dir.size())) != upper(dir) ||
      upper(path.substr(path.size() - 4)) != ".ZIP")
    return true;
  const auto relative = upper(path.substr(dir.size()));
  const auto arcade = relative.rfind("ROMS\\", 0) == 0 || relative.rfind("ROMSOLDCORE\\", 0) == 0;
  if (arcade && relative.find_first_of("\\/:", relative.find('\\') + 1) == std::string::npos)
  {
    // Ninja stores the short arcade set name in game.txt for its MAME core.
    const auto set = path.substr(path.find_last_of('\\') + 1);
    if (exists(dir + "defaultMAME.xbe") && exists(dir + "RomsOldCore\\" + set))
    {
      mode = "pointer-id";
      emulator = dir + "defaultMAME.xbe";
    }
    return true;
  }
  if (relative.find("ROMSCONSOLES\\") != 0 && relative.find("ROMS16BITCONSOLES\\") != 0)
    return true; // Arcade ZIPs use their ordinary short set identifiers.
  if (relative.find("..\\") != std::string::npos || relative.find(':') != std::string::npos)
    return false;
  const auto stem = path.substr(0, path.size() - 4);
  const auto name = stem.substr(stem.find_last_of("\\/") + 1);
  const auto prefix = upper(name.substr(0, name.find('_')));
  // Leave unmatched N64 IDs with the front end. Its bundled N64core ignores
  // absolute game.txt paths and can hang with a D: path.
  static const std::pair<const char*, const char*> cores[] = {
      {"A26", "A26"}, {"AMI", "Amiga"}, {"AMS", "Amstrad"}, {"AST", "AtariST"},
      {"AXL", "AtariXL"}, {"C64", "C64"}, {"COL", "COL"}, {"DOX", "DOScore"},
      {"GB", "GBcore"}, {"GBA", "GBAcore"}, {"GBC", "GBcore"}, {"MSX", "MSX"},
      {"MDRIVE", "MEGADRIVEcore"}, {"MDRIVE32X", "MEGADRIVEcore"},
      {"MDRIVECD", "MEGADRIVEcore"}, {"PCE", "PCEcore"}, {"PCD", "PCEcore"},
      {"PSX", "PSXcore"}, {"SMS", "SMScore"}, {"SNES", "SNEScore"},
      {"SPE", "Spectrum"}, {"X68", "X68000"}};
  for (const auto& [tag, core] : cores)
  {
    if (prefix != tag) continue;
    const auto exe = dir + core + ".xbe";
    if (!exists(exe)) return false;
    auto media = path;
    if (prefix == "MDRIVECD")
      media = stem + "\\" + name + ".iso";
    else if (prefix == "PCD")
      media = stem + "\\MP3.cue";
    else if (prefix == "DOX")
      media = stem + "\\" + name + ".zip_";
    else if (prefix == "PSX")
    {
      media = ResolveDiscImage(stem, exists);
    }
    if (media.empty() || !exists(media)) return false;
    const bool local = prefix == "DOX" || media.size() >= 99;
    if (local && 3 + media.size() - dir.size() >= 99) return false;
    path = media;
    emulator = exe;
    mode = local ? "pointer-relative" : "pointer";
    return true;
  }
  return true;
}
} // namespace KODI::GAME
