// SPDX-License-Identifier: GPL-2.0-or-later
#include "StorageBudget.h"

#include <xodk/console/storage.hpp>

namespace KODI::Xbox
{
StorageBudget StorageBudget::ForPath(const std::string& path)
{
  const auto space = xodk::console::storage::GetDriveSpace(path.c_str());
  return StorageBudget(space ? space->freeBytes : 0);
}
} // namespace KODI::Xbox
