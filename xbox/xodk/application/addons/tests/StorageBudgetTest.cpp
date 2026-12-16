// SPDX-License-Identifier: GPL-2.0-or-later
#include "../StorageBudget.h"

#include <cassert>
#include <limits>

int main()
{
  using KODI::Xbox::StorageBudget;
  StorageBudget empty(0);
  assert(!empty.Reserve(0));
  StorageBudget drive(3 * 16384 - 1);
  assert(drive.Reserve(1));
  assert(!drive.Reserve(16385));
  assert(!drive.Reserve(std::numeric_limits<uint64_t>::max()));
  assert(drive.Reserve(0)); // directory
  assert(!drive.Reserve(1));
  StorageBudget exact(32768);
  assert(exact.Reserve(32768));
  assert(!exact.Reserve(1));
}
