// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "GameSaveDialog.h"
#include "filesystem/File.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <zlib.h>

namespace KODI::GAME::N64
{
// Read just the cartridge header, including CRC2 and region. Surreal's history
// uses CRC1 alone, which is insufficient for choosing a compatible state.
inline bool Cartridge(const std::string& path, std::array<uint8_t, 64>& rom)
{
  XFILE::CFile file;
  if (!file.Open(path) || file.Read(rom.data(), rom.size()) != rom.size())
    return false;
  if (std::memcmp(rom.data(), "PK\x03\x04", 4) == 0)
  {
    const int start = 30 + rom[26] + 256 * rom[27] + rom[28] + 256 * rom[29];
    if ((rom[6] & 1) || rom[9] || file.Seek(start) != start)
      return false;
    if (rom[8] == 8)
    {
      std::array<uint8_t, 4096> chunk;
      const auto bytes = file.Read(chunk.data(), chunk.size());
      z_stream z{};
      if (bytes <= 0 || inflateInit2(&z, -MAX_WBITS) != Z_OK)
        return false;
      z.next_in = chunk.data();
      z.avail_in = bytes;
      z.next_out = rom.data();
      z.avail_out = rom.size();
      const int result = inflate(&z, Z_NO_FLUSH);
      inflateEnd(&z);
      if (result != Z_OK || z.avail_out)
        return false;
    }
    else if (rom[8] != 0 || file.Read(rom.data(), rom.size()) != rom.size())
      return false;
  }
  // Normalize to the word order in a B6.0 PJ64-format snapshot.
  const int mask = rom[0] == 0x80 ? 3 : rom[0] == 0x37 ? 2 : 0;
  for (int i = 0; i < 64; ++i)
    if (i < (i ^ mask))
      std::swap(rom[i], rom[i ^ mask]);
  return std::memcmp(rom.data(), "\x40\x12\x37\x80", 4) == 0;
}

inline std::vector<GameSaveSlot> FindSlots(const std::string& path, const std::string& emulator,
                                   const std::string& crc)
{
  std::vector<GameSaveSlot> slots;
  XFILE::CFile exe;
  std::array<uint8_t, 4096> header;
  std::array<uint8_t, 64> rom;
  if (crc.size() != 8 || crc.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos ||
      !exe.Open(emulator) || exe.GetLength() != 966656 ||
      exe.Read(header.data(), header.size()) != header.size() ||
      crc32(0, header.data(), header.size()) != 0x4c0edad8 || !Cartridge(path, rom))
    return slots;
  uint32_t id[2];
  std::memcpy(id, rom.data() + 16, sizeof(id));
  if (!StringUtils::EqualsNoCase(crc, StringUtils::Format("{:08X}", id[0])))
    return slots;
  const auto root = URIUtils::GetDirectory(emulator) + "Saves\\" + crc + "\\";
  const auto prefix = root + StringUtils::Format("{:08X}-{:08X}-{:02X}.", id[0], id[1], rom[61]);
  for (int i = 1; i <= 5; ++i)
  {
    const auto state = prefix + std::to_string(i);
    struct __stat64 info{};
    XFILE::CFile file;
    std::array<uint32_t, 18> data;
    if (XFILE::CFile::Stat(state, &info) || !file.Open(state) ||
        file.Read(data.data(), sizeof(data)) != sizeof(data) || data[0] != 0x23d8a6c8 ||
        (data[1] != 0x400000 && data[1] != 0x800000) ||
        file.GetLength() != data[1] + 10076 ||
        std::memcmp(data.data() + 2, rom.data(), rom.size()))
      continue;
    const auto picture = state + ".bmp";
    slots.push_back({i, info.st_mtime, XFILE::CFile::Exists(picture) ? picture : ""});
  }
  std::stable_sort(slots.begin(), slots.end(),
                   [](const GameSaveSlot& a, const GameSaveSlot& b) { return a.modified > b.modified; });
  return slots;
}
} // namespace KODI::GAME::N64
