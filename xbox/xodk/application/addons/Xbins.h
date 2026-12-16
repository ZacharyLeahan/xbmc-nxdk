// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>
#include <string>

namespace KODI::Xbox::Xbins
{
void Browse();

struct Package
{
  const char *name, *system, *version, *folders, *station, *asset, *id, *sha;
  uint32_t bytes, size, crc, payloadCrc;
  const char* oldVersion;
  uint32_t oldSize, oldCrc;
  // Only reviewed, single-launcher upgrades may write an installed file.
  const char *before{}, *after{}, *entry{};
};

// Best evidence wins when more than one copy is installed.
enum class Status
{
  Current,
  Update,
  ReportedUpdate,
  Review,
  Missing
};

inline Status Identify(const Package& p, int64_t size, uint32_t crc)
{
  if (size == p.size && crc == p.crc)
    return Status::Current;
  if (p.oldSize && size == p.oldSize && crc == p.oldCrc)
    return Status::Update;
  return Status::Missing;
}

// Emustation can change title metadata in the first 4 KiB. A matching
// payload identifies the release on an expected path, never a trusted ZIP.
inline bool SamePayload(const Package& p, int64_t size, uint32_t crc)
{
  return size == p.size && p.payloadCrc && crc == p.payloadCrc;
}

inline std::string Normalize(const std::string& name)
{
  std::string result;
  for (char c : name)
    if (c >= 'A' && c <= 'Z')
      result += static_cast<char>(c + 32);
    else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
      result += c;
  return result;
}

// Some Emustation builds have a customized executable but keep the port's
// release notes. Use the first line as a hint only, never as a binary match.
inline std::string ReportedVersion(const Package& p, std::string line)
{
  line = line.substr(0, line.find_first_of("\r\n"));
  const auto product = Normalize(p.name);
  if (Normalize(line).find(product) != 0)
    return {};
  auto pos = line.find("Box v");
  if (pos == line.npos)
    return {};
  pos += 5;
  auto end = line.find_first_not_of("0123456789.bB", pos);
  auto token = line.substr(pos, end - pos);
  if (token.empty() || token.size() > 12 || token[0] < '0' || token[0] > '9')
    return {};
  return token;
}

inline bool EarlierMajor(const std::string& reported, const std::string& offered)
{
  auto major = [](const std::string& value)
  { return value.substr(0, value.find_first_not_of("0123456789")); };
  const auto a = major(reported), b = major(offered);
  if (a.empty() || b.empty() || a.front() == '0' || b.front() == '0')
    return false;
  return a.size() == b.size() ? a < b : a.size() < b.size();
}

inline bool Alias(const Package& p, const std::string& folder, bool station)
{
  if (folder.empty())
    return false;
  const std::string names = std::string("|") + p.folders + "|" + (station ? p.station : "") + "|";
  return names.find("|" + folder + "|") != std::string::npos || folder == Normalize(p.name) ||
         folder == Normalize(p.asset);
}
} // namespace KODI::Xbox::Xbins
