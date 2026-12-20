// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

class CFileItem;
class CFileItemList;

// Programs that are not games: dashboards, tools and utilities.
namespace KODI::Xbox::Apps
{
enum class Ready : unsigned
{
  Network = 1,
  Home = 2
};
// Once both are ready, compare installed apps in the background.
void Notify(Ready part);
// Look for newer versions now and say what was found.
void Check();
bool List(const std::string& section, CFileItemList& items);
bool Open(const CFileItem& item);
void Details(const CFileItem& item);
} // namespace KODI::Xbox::Apps
