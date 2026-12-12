/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "XboxMemoryBudget.h"

#include <algorithm>

#include <malloc.h>
#include <windows.h>

namespace KODI
{
namespace MEMORY
{

void* AlignedMalloc(size_t s, size_t alignTo)
{
  return _aligned_malloc(s, alignTo);
}

void AlignedFree(void* p)
{
  _aligned_free(p);
}

uint64_t TitleMemoryBudget(const MemoryStatus& memory)
{
  constexpr uint64_t retailBytes = 64ULL * 1024 * 1024;
  constexpr unsigned limit64MiB = 1U << 2;
  if (CURRENT_XBE_HEADER->InitFlags & limit64MiB)
    return std::min(memory.totalPhys, retailBytes);
  return memory.totalPhys;
}

void GetMemoryStatus(MemoryStatus* buffer)
{
  MM_STATISTICS MemoryStatistics;
  MemoryStatistics.Length = sizeof(MM_STATISTICS);
  MmQueryStatistics(&MemoryStatistics);
  buffer->totalPhys = MemoryStatistics.TotalPhysicalPages * PAGE_SIZE;
  buffer->availPhys = MemoryStatistics.AvailablePages * PAGE_SIZE;
}

}
}
