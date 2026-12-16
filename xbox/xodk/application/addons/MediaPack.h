// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace KODI::Xbox::MediaPack
{
struct Entry
{
  std::string platform, title, url, digest, extension;
  unsigned bytes;
  bool cover;
};

const std::vector<Entry>& StarterCovers();
std::vector<Entry> Select(const std::string& file,
                          const std::function<bool(const Entry&)>& missing,
                          const std::atomic<bool>& cancel);
std::string CachePath(const Entry& item);
std::string Fetch(const Entry& item, const std::atomic<bool>& cancel,
                  const std::function<void(unsigned)>& progress);
} // namespace KODI::Xbox::MediaPack
