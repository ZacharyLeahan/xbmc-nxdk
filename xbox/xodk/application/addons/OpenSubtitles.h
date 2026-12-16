// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>
#include <vector>

namespace KODI::Xbox::Subtitles
{
// Reuse profile downloads without loading an API key or contacting the provider.
std::vector<std::string> Cached(const std::string& source);
std::string TrackName(const std::string& path);
bool Browse();
namespace Provider
{
std::string Request(const std::string& key, const std::string& token, const std::string& endpoint,
                    const std::string& payload);
std::string Fetch(const std::string& url);
} // namespace Provider
} // namespace KODI::Xbox::Subtitles
