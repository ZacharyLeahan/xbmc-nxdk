// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace KODI::Xbox::AddonUI
{
int Choose(const std::string& heading, const std::vector<std::string>& rows, int selected = 0);
void Notice(const std::string& title, const std::string& message);
bool Run(const std::string& title, const std::string& text,
         const std::function<void(const std::atomic<bool>&, std::atomic<int>&)>& work);
std::string Get(const std::string& url, size_t maxBytes = 128 * 1024);
std::string ReadProfile(const std::string& file, size_t maxBytes = 64 * 1024);
} // namespace KODI::Xbox::AddonUI
