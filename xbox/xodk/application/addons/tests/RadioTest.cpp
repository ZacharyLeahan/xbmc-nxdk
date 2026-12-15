// SPDX-License-Identifier: GPL-2.0-or-later
#include "../RadioStations.h"

#include <cassert>
#include <iostream>

int main()
{
  using namespace KODI::Xbox::Radio;
  Station station;
  for (const auto* bad : {"http://radio.example/a", "https://radio.example:80/a",
                          "https://user@radio.example/a", "https://127.0.0.1/a",
                          "https://radio.example/a\nX:", "https://radio.example/has space",
                          "https://radio..example/path", "https://-bad.example/a",
                          "https://radio.example/a#url", "https://radio.example"})
    assert(!Parse("Label", bad, station));
  assert(Parse(" [COLOR]unsafe", "https://Radio.Example:443/live", station));
  assert(station.host == "radio.example" && station.name == station.host);
  assert(Parse(" Quiet, please ", "https://radio.example/live", station));
  const auto source = "#EXTM3U\r\n#EXTINF:-1,Quiet, please \r\nhttps://Radio.Example:443/live\r\n"
                      "#EXTINF:-1,Bad\r\nhttp://radio.example/bad\r\nhttps://other.example/live\r\n";
  auto list = Playlist(source);
  assert(list.size() == 2 && list.front().SameStream(station) && list.front().name == station.name);
  assert(list.back().name == "other.example" && !list.back().SameStream(station));
  const auto value = EncodeFavorites(list);
  assert(EncodeFavorites(DecodeFavorites(value)) == value);
  assert(DecodeFavorites("").empty() && DecodeFavorites(EncodeFavorites({})).empty());
  for (const auto& input : {value + "broken\n", std::string(source), value.substr(0, value.size()-1)})
  {
    try
    {
      DecodeFavorites(input);
      assert(false);
    }
    catch (const std::runtime_error&) {}
  }
  std::string many;
  for (int i = 0; i < 110; ++i)
    many += "https://radio.example/" + std::to_string(i) + "\n";
  assert(Playlist(many).size() == 100);
  assert(Parse("Query", "https://radio.example/live?x=1", station));
  for (const auto& invalid : {Playlist(many), Stations{station}})
  {
    try
    {
      EncodeFavorites(invalid);
      assert(false);
    }
    catch (const std::runtime_error&) {}
  }
  std::cout << "Radio URLs, playlist import, profile round-trip and limits passed\n";
}
