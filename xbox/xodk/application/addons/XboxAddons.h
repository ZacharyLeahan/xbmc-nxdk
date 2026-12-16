// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

class CFileItem;
class CFileItemList;

namespace KODI::Xbox::Addons
{
void AddRoot(CFileItemList& items);
bool List(const std::string& section, CFileItemList& items);
enum class DetailAction
{
  None,
  Open,
  Refresh
};
DetailAction Details(const CFileItem& item);
bool Open(const CFileItem& item);
} // namespace KODI::Xbox::Addons
