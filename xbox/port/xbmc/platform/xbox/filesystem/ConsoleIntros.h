// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "BundledConsoleIntros.h"
#include "FileItem.h"

#include <map>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

// What the consoles page says about each system. Its startup sequence or TV ad plays
// beside it when the profile has one: console-intros/<name>.mp4, where <name> is the
// tile's label. The clips belong to their owners, so Omega doesn't ship any.
//
// The text lives in console-intros.json, embedded at build time, so the Windows
// Play add-on (xbox/tools/windows-kodi) shows the same descriptions.
inline const std::map<std::string, std::pair<std::string, std::string>>& ConsoleIntros()
{
  static const auto intros = [] {
    std::map<std::string, std::pair<std::string, std::string>> out;
    const auto doc = nlohmann::json::parse(bundledConsoleIntros, nullptr, false);
    if (doc.is_array())
      for (const auto& intro : doc)
        out[intro.value("name", "")] = {intro.value("facts", ""), intro.value("summary", "")};
    return out;
  }();
  return intros;
}

inline void AddConsoleIntro(CFileItem& item, const std::string& platform)
{
  const auto& intros = ConsoleIntros();
  if (const auto intro = intros.find(platform); intro != intros.end())
  {
    item.SetProperty("Xbox.Status", intro->second.first);
    item.SetProperty("Xbox.Summary", intro->second.second);
    item.SetProperty("game.preview", "special://profile/console-intros/" + platform + ".mp4");
  }
}
