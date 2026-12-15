// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>
#include <functional>

namespace KODI::Xbox::ControllerMap
{
void Overlay(const std::function<void(int, uint32_t, const char*)>& apply);
void Edit();
} // namespace KODI::Xbox::ControllerMap
