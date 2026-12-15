// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

class CGUIWindow;
class CWeatherInfo;

namespace KODI::Xbox::Weather
{
bool Load(CGUIWindow& window, CWeatherInfo& info);
void Browse();
} // namespace KODI::Xbox::Weather
