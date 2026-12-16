// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>
#include <vector>

namespace KODI::Xbox::NativePorts
{
struct Release
{
  const char *title, *platform, *romExtension, *romSha1, *cartridgeCrc;
  unsigned romSize;
  const char* repository;
  std::string tag, asset, zipSha256;
  unsigned zipSize;
  const char* launcher;
  std::string launcherSha256;
  const char* companion;
  std::string installDir;
  const char *romSetting, *instructions;
  const char *id, *packageRoot;
  unsigned titleId;
  const char *versionLabel, *description, *buildHelp;
  unsigned minimumMiB;
  const char* dataFolder;
  const char* bundledPoster;
  bool includesDocumentation;
  std::vector<std::string> userFiles, userDirectories;
  std::string archiveRoot, notes;
  const char* singleGameIso;
  unsigned gameOffset, gameBytes;
};

// The executable defines supported layouts. releases.json pins the compatible
// package for each recipe and can be refreshed independently of Kodi.
inline const Release catalogV1[] = {
    {.title = "Snowboard Kids 2 (USA)",
     .platform = "Nintendo 64",
     .romExtension = ".z64",
     .romSha1 = "5ce896fd64276948bc2b8cccd8cd51c25a9f32aa",
     .cartridgeCrc = "930c29ea",
     .romSize = 16777216,
     .repository = "ZacharyLeahan/snowboardkids2-recomp-nxdk",
     .launcher = "default.xbe",
     .companion = "game.xbe",
     .installDir = R"(E:\KodiPorts\SK2)",
     .romSetting = R"(E:\UDATA\534B3202\launcher-rom.txt)",
     .instructions =
         "https://github.com/ZacharyLeahan/snowboardkids2-recomp-nxdk/blob/"
         "xbox-launcher-v0.1.0/xbox/README.md#rom-free-launcher-and-local-gameplay-build",
     .id = "sk2",
     .versionLabel = "Xbox port · race mods",
     .description = "Play with a race mod selector.",
     .buildHelp = "On your computer, follow the project’s XODK instructions to prepare your USA "
                  "ROM with --mod-recompiler. Build the game with make -f xbox/xodk/Makefile -j8 "
                  "local-game. Copy build-xbox/xodk-game/game.xbe to your Xbox."},
    {.title = "Super Mario War",
     .platform = "Xbox",
     .repository = "ZacharyLeahan/supermariowar-xbox",
     .launcher = "default.xbe",
     .installDir = R"(E:\KodiPorts\SMW)",
     .id = "smw",
     .packageRoot = "SuperMarioWar",
     .titleId = 0x534d5732,
     .dataFolder = "data"},
    {.title = "AssaultCube",
     .platform = "Xbox",
     .repository = "ZacharyLeahan/assaultcube-nxdk",
     .launcher = "default.xbe",
     .installDir = R"(E:\KodiPorts\AssaultCube)",
     .id = "assaultcube",
     .packageRoot = "AssaultCube",
     .titleId = 0xffff0002,
     .description = "AssaultCube is a fast-paced, open-source first-person shooter ported to the "
                    "original Xbox using XODK. Features offline bot gameplay and private LAN "
                    "crossplay with stock Windows clients. Early prototype.",
     .dataFolder = "_resources",
     .bundledPoster = "special://xbmc/media/assaultcube.jpg"},
    {.title = "Neverball",
     .platform = "Xbox",
     .repository = "ZacharyLeahan/neverball-nxdk",
     .launcher = "default.xbe",
     .installDir = R"(E:\KodiPorts\Neverball)",
     .id = "neverball",
     .packageRoot = "Neverball",
     .titleId = 0xffff0002,
     .minimumMiB = 128,
     .dataFolder = "Neverball",
     .includesDocumentation = true,
     .userFiles = {"neverballrc", "xbox-launcher.txt"},
     .userDirectories = {"Scores", "Replays", "Screenshots"}},
    {.title = "Brick & Mortal",
     .platform = "Xbox",
     .repository = "kooscode/brick_and_mortal",
     .launcher = "default.xbe",
     .installDir = R"(E:\KodiPorts\BrickAndMortal)",
     .id = "brick_and_mortal",
     .packageRoot = "Brick & Mortal",
     .titleId = 0x424d0001,
     .description = "Explore twenty floors of a voxel dungeon and face the Ember King.",
     .singleGameIso = "Brick_and_Mortal.iso"}};
} // namespace KODI::Xbox::NativePorts
