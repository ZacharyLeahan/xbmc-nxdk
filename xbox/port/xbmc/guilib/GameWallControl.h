// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

namespace KODI::GAME
{
// Programs window panel IDs in Estuary's MyPrograms.xml.
constexpr bool IsGameWall(int id)
{
  return id == 500 || id == 562;
}
}
