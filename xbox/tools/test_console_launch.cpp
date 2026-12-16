// SPDX-License-Identifier: GPL-2.0-or-later
// Build with a C++17 host compiler. No Xbox SDK or game files required.
#include "../port/xbmc/programs/ConsoleLaunch.h"
#include <cassert>
#include <set>

int main()
{
  const auto disc = [](const std::string& name) { return name == "PSX_Game.iso"; };
  assert(KODI::GAME::ResolveDiscImage("PSX_Game", disc) == "PSX_Game.iso");
  assert(KODI::GAME::ResolveDiscImage("PSX_Missing", disc).empty());
  assert(KODI::GAME::ResolveDiscImage("PSX_Ambiguous", [](const auto&) { return true; }).empty());
  const std::string root = "F:\\Emulators\\Bundle\\";
  auto check = [&](const std::string& input, const std::string& media, const std::string& core,
                   const std::string& expectedMode, bool success = true, bool conflict = false) {
    std::string path = root + input, emulator = root + "default.xbe", mode = "id";
    std::set<std::string> files{root + core + ".xbe"};
    if (!media.empty()) files.insert(root + media);
    if (conflict) files.insert(root + "romsConsoles\\PSX_Test.img");
    const auto exists = [&](const std::string& file) { return files.count(file) != 0; };
    const bool resolved = KODI::GAME::ResolveConsoleLaunch(path, emulator, mode, exists);
    assert(resolved == success);
    assert(mode == expectedMode);
    assert(path == root + (success ? media : input));
    assert(emulator == root + (success ? core : "default") + ".xbe");
  };
  check("RomsOldCore\\1942.zip", "RomsOldCore\\1942.zip", "defaultMAME", "pointer-id");
  {
    auto path = root + "roms\\1942.zip";
    auto emulator = root + "default.xbe";
    std::string mode = "id";
    const auto core = root + "defaultMAME.xbe";
    std::set<std::string> files{core, path};
    const auto exists = [&](const std::string& file) { return files.count(file) != 0; };
    assert(KODI::GAME::ResolveConsoleLaunch(path, emulator, mode, exists));
    assert(mode == "id" && emulator == root + "default.xbe");
    files.insert(root + "RomsOldCore\\1942.zip");
    assert(KODI::GAME::ResolveConsoleLaunch(path, emulator, mode, exists));
    assert(mode == "pointer-id" && emulator == core);
  }
  check("roms\\PSX_Test.zip", "roms\\PSX_Test.zip", "default", "id");
  check("romsConsoles\\AMI_Test.zip", "romsConsoles\\AMI_Test.zip", "Amiga", "pointer");
  check("romsConsoles\\PSX_Test.zip", "romsConsoles\\PSX_Test.bin", "PSXcore", "pointer");
  check("romsConsoles\\PSX_Test.zip", "", "PSXcore", "id", false);
  check("romsConsoles\\PSX_Test.zip", "romsConsoles\\PSX_Test.bin", "PSXcore", "id", false, true);
  check("romsConsoles\\DOX_Test.zip", "romsConsoles\\DOX_Test\\DOX_Test.zip_", "DOScore", "pointer-relative");
  check("roms16BitConsoles\\MDRIVECD_Game.zip", "roms16BitConsoles\\MDRIVECD_Game\\MDRIVECD_Game.iso",
        "MEGADRIVEcore", "pointer");
  check("roms16BitConsoles\\PCD_Test.zip", "roms16BitConsoles\\PCD_Test\\MP3.cue", "PCEcore", "pointer");
  check("romsConsoles\\..\\GB_Test.zip", "", "GBcore", "id", false);
  check("romsConsoles\\N64_Game.zip", "romsConsoles\\N64_Game.zip", "default", "id");
  const std::string longPath = "romsConsoles\\GBA_" + std::string(100, 'a') + ".zip";
  check(longPath, longPath, "GBAcore", "id", false);
}
