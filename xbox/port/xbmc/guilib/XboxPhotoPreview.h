// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace KODI::Xbox
{
struct PhotoPreview
{
  uint32_t offset{}, size{};
  unsigned orientation{};
};

// Read only the JPEG header. MP offsets are relative to the MPF TIFF header,
// not the start of the JPEG. Never select another exposure or stereo view.
inline PhotoPreview FindPhotoPreview(const uint8_t* data, size_t bytes, uint32_t fileSize)
{
  PhotoPreview result;
  if (bytes < 4 || data[0] != 0xff || data[1] != 0xd8)
    return {};
  size_t pos = 2;
  while (pos + 4 <= bytes && data[pos] == 0xff)
  {
    const auto marker = data[pos + 1];
    if (marker == 0xda || marker == 0xd9)
      break;
    const size_t length = (data[pos + 2] << 8) | data[pos + 3];
    if (length < 2 || length > bytes - pos - 2)
      break;
    const auto* segment = data + pos + 4;
    pos += length + 2;
    const bool mp = marker == 0xe2 && length >= 6 && !std::memcmp(segment, "MPF\0", 4);
    const bool exif = marker == 0xe1 && length >= 8 && !std::memcmp(segment, "Exif\0\0", 6);
    if (!mp && !exif)
      continue;
    const auto* tiff = segment + (mp ? 4 : 6);
    const size_t n = data + pos - tiff;
    if (n < 10)
      continue;
    const bool le = !std::memcmp(tiff, "II*\0", 4);
    if (!le && std::memcmp(tiff, "MM\0*", 4))
      continue;
    auto u16 = [&](size_t i) -> uint32_t {
      return le ? tiff[i] | (tiff[i+1] << 8) : (tiff[i] << 8) | tiff[i+1];
    };
    auto u32 = [&](size_t i) {
      return le ? u16(i) | (u16(i+2) << 16) : (u16(i) << 16) | u16(i+2);
    };
    const auto dir = u32(4);
    if (dir < 8 || dir > n - 2 || u16(dir) > (n - dir - 2) / 12)
      continue;
    for (unsigned j = 0; j < u16(dir); ++j)
    {
      const auto entry = dir + 2 + j * 12;
      if (exif && u16(entry) == 0x112 && u16(entry+2) == 3 && u32(entry+4) == 1)
      {
        const auto value = u16(entry+8);
        if (value >= 1 && value <= 8)
          result.orientation = value;
      }
      if (!mp || u16(entry) != 0xb002 || u16(entry+2) != 7)
        continue;
      const auto count = u32(entry+4);
      const auto start = u32(entry+8);
      if (start > n || count > n - start || count % 16)
        continue;
      for (auto i = start + 16; i < start + count; i += 16)
      {
        if ((u32(i) & 0x07ffffff) != 0x010002)
          continue; // JPEG large thumbnail, Full HD equivalent
        const uint64_t offset = uint64_t(tiff - data) + u32(i+8);
        const auto size = u32(i+4);
        if (offset >= pos && size >= 4 && size <= 2 * 1024 * 1024 && offset + size <= fileSize)
        {
          result.offset = static_cast<uint32_t>(offset);
          result.size = size;
        }
      }
    }
  }
  return result;
}
} // namespace KODI::Xbox
