// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

namespace KODI::Xbox::Jellyfin
{
void Browse();
// Resolve only the video the signed-in user just selected. The stable Kodi
// bookmark URL must never contain a real server address or an access token.
bool Resolve(const std::string& path, std::string& address, int& port,
             std::string& target, std::string& header);
} // namespace KODI::Xbox::Jellyfin
