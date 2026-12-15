// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace KODI::Xbox::Radio
{
struct Station
{
  std::string name, host, target;
  bool SameStream(const Station& other) const
  {
    return host == other.host && target == other.target;
  }
};

inline void Trim(std::string& line)
{
  const auto start = line.find_first_not_of(" \t\r\n");
  if (start == line.npos)
    line.clear();
  else
    line = line.substr(start, line.find_last_not_of(" \t\r\n") - start + 1);
}

inline bool Parse(std::string name, const std::string& url, Station& station)
{
  if (!url.starts_with("https://") || url.size() > 1024 ||
      url.find_first_of("@#\\") != std::string::npos)
    return false;
  const auto pos = url.find('/', 8);
  if (pos == std::string::npos)
    return false;
  auto host = url.substr(8, pos - 8);
  if (host.ends_with(":443"))
    host.resize(host.size() - 4);
  if (host.empty() || host.size() > 253 || host.find('.') == std::string::npos ||
      host.front() == '.' || host.back() == '.' ||
      host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.") !=
          std::string::npos)
    return false;
  for (char& c : host)
    if (c >= 'A' && c <= 'Z')
      c += 'a' - 'A';
  for (size_t start = 0; start < host.size();)
  {
    const size_t end = std::min(host.find('.', start), host.size());
    if (end == start || end - start > 63 || host[start] == '-' || host[end - 1] == '-')
      return false;
    if (end == host.size() && host.find_first_of("abcdefghijklmnopqrstuvwxyz", start) == host.npos)
      return false;
    start = end + 1;
  }
  for (unsigned char c : url)
    if (c < 33 || c >= 127)
      return false;
  Trim(name);
  if (name.empty() || name.size() > 100 || name.find_first_of("[]") != std::string::npos ||
      std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 32 || c == 127; }))
    name = host;
  station = {name, host, url.substr(pos)};
  return true;
}

using Stations = std::vector<Station>;
constexpr size_t favoriteLimit = 24;

inline Stations Playlist(const std::string& bytes)
{
  std::istringstream file(bytes);
  std::string line, name;
  Stations list;
  while (list.size() < 100 && std::getline(file, line))
  {
    Trim(line);
    if (line.starts_with("#EXTINF:") && line.find(',') != line.npos)
      name = line.substr(line.find(',') + 1);
    else if (!line.empty() && line[0] != '#')
    {
      Station entry;
      if (Parse(name, line, entry))
        list.emplace_back(std::move(entry));
      name.clear();
    }
  }
  return list;
}

inline std::string EncodeFavorites(const Stations& stations)
{
  if (stations.size() > favoriteLimit)
    throw std::runtime_error("Remove a favorite before adding more. The limit is 24 stations.");
  std::string data = "#EXTM3U\n# Xbox radio favorites 1\n";
  for (const auto& station : stations)
  {
    if (station.target.find('?') != station.target.npos)
      throw std::runtime_error("Only permanent public streams without query parameters can be saved.");
    data += "#EXTINF:-1," + station.name + "\nhttps://" + station.host + station.target + "\n";
  }
  return data;
}

inline Stations DecodeFavorites(const std::string& data)
{
  if (data.empty())
    return {};
  auto entries = Playlist(data);
  if (data != EncodeFavorites(entries))
    throw std::runtime_error("Can't edit radio-favorites.m3u. Check the file or put custom stations in radio.m3u.");
  return entries;
}
} // namespace KODI::Xbox::Radio
