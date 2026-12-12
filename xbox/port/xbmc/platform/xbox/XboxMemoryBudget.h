// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "utils/MemUtils.h"

namespace KODI::MEMORY
{
// MmQueryStatistics reports installed RAM even when the XBE requests the 64 MiB limit.
uint64_t TitleMemoryBudget(const MemoryStatus& memory);
}
