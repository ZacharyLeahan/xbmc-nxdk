// SPDX-License-Identifier: GPL-2.0-or-later
// Test-only replacement for StorageBudget.cpp in the disposable xemu build.
#include "../StorageBudget.h"

#include <cstdio>

namespace KODI::Xbox
{
StorageBudget StorageBudget::ForPath(const std::string&)
{
  std::puts("OMEGA_TEST_FULL_VOLUME");
  return StorageBudget(0);
}
} // namespace KODI::Xbox
