// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <nlohmann/json_fwd.hpp>

namespace kodi::thermal
{
// The cooling worker samples independently of the GUI and MCP requests.
void Tick();
nlohmann::json State();
nlohmann::json History(int minutes);
}
