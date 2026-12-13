// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <nlohmann/json_fwd.hpp>
#include <string>

namespace kodi::cooling
{
void Start();
void Stop();
void RestoreOverride(const char* reason);
void FinishExpiry();
void SettingChanged(const std::string& id);
nlohmann::json State();
void Change(const nlohmann::json& args);
}
