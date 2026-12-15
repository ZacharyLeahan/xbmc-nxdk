// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>
#include <string>

namespace KODI::Xbox
{
// Estimate against a standard FATX volume, rounding each file separately.
// A larger cluster size or concurrent writes can still cause a short write,
// so no caller publishes the new tree until extraction and verification pass.
class StorageBudget
{
public:
  static StorageBudget ForPath(const std::string& path);
  explicit StorageBudget(uint64_t available) : m_free(available) {}

  bool Reserve(uint64_t bytes)
  {
    constexpr uint64_t cluster = 16384;
    const uint64_t clusters = bytes ? 1 + (bytes - 1) / cluster : 1;
    if (clusters > m_free / cluster)
      return false;
    m_free -= clusters * cluster;
    return true;
  }

private:
  uint64_t m_free;
};
} // namespace KODI::Xbox
