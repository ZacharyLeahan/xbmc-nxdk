// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

namespace KODI::Xbox::Subtitles
{
bool Browse();
namespace Provider
{
std::string Request(const std::string& key, const std::string& token, const std::string& endpoint,
                    const std::string& payload);
std::string Fetch(const std::string& url);
} // namespace Provider
} // namespace KODI::Xbox::Subtitles
