// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

namespace KODI::Xbox::AtomicFile
{
struct Temporary
{
  std::string path;
  ~Temporary();
};
bool Replace(const std::string& staged, const std::string& destination);
bool WriteAtomic(const std::string& dest, const std::string& data);
} // namespace KODI::Xbox::AtomicFile
