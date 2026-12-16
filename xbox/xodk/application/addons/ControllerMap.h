// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>
#include <functional>
#include <string_view>

namespace KODI::Xbox::ControllerMap
{
void Overlay(const std::function<void(int, uint32_t, const char*)>& apply);
bool IsWindowShortcut(std::string_view command);
void Edit();
} // namespace KODI::Xbox::ControllerMap
