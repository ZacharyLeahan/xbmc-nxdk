// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "XisoImage.h"

#include <atomic>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// Read-only interoperability with Rocky5's Xbox Artwork Installer.
// A title ID identifies possible matches. Never use pack paths as output names.
namespace KODI::Xbox::InstallerMedia
{
inline void Trim(std::string& value)
{
  while (!value.empty() && (value.back() == '\r' || value.back() == '\n'))
    value.pop_back();
}

inline bool ValidId(const std::string& id)
{
  return id.size() == 8 && id != "00000000" && id != "ffffffff" &&
         id.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyz") == id.npos;
}

inline bool LocalRoot(std::string path)
{
  if (path.size() < 4 || path.size() > 128 || path.substr(1, 2) != ":\\" ||
      std::string("EFGefg").find(path.front()) == std::string::npos)
    return false;
  for (size_t start = 3;;)
  {
    auto end = path.find('\\', start);
    if (!Disc::SafeName(path.substr(start, end - start)))
      return false;
    if (end == path.npos)
      return true;
    start = end + 1;
  }
}

inline std::optional<std::pair<std::string, std::string>> ParseMatch(std::string row)
{
  Trim(row);
  row = Disc::Fold(row);
  if (row.size() < 12 || row[8] != '|' || !ValidId(row.substr(0, 8)))
    return {};
  const auto split = row.find('\\', 9);
  if (split == row.npos || !Disc::SafeName(row.substr(9, split - 9)) ||
      !Disc::SafeName(row.substr(split + 1)))
    return {};
  return std::make_pair(row.substr(0, 8), row.substr(9));
}

struct Request
{
  size_t index;
  std::string launcher;
  bool cover;
};

struct Match
{
  size_t index;
  std::string archive;
  std::string member;
  std::string source;
  unsigned bytes;
  unsigned checksum;
  bool cover;
  bool unique;
};

std::string Locate();
std::vector<Match> Find(const std::string& root, const std::vector<Request>& requests,
                        const std::atomic<bool>& cancel, std::atomic<int>& progress);
std::string Import(const Match& match, const std::atomic<bool>& cancel);
} // namespace KODI::Xbox::InstallerMedia
