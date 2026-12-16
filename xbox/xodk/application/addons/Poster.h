// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstddef>
#include <string_view>

namespace KODI::Xbox::Jellyfin
{
// Preflight the server's JPEG frame size before handing it to Kodi's decoder.
// Only 8-bit baseline or progressive thumbnail frames are needed.
inline bool Thumbnail(std::string_view bytes)
{
  if (bytes.size() < 12 || bytes.size() > 64 * 1024)
    return false;
  const auto* data = reinterpret_cast<const unsigned char*>(bytes.data());
  const auto word = [data](size_t i) { return (data[i] << 8) | data[i + 1]; };
  if (word(0) != 0xffd8 || word(bytes.size() - 2) != 0xffd9)
    return false;
  size_t offset = 2;
  while (offset + 4 <= bytes.size())
  {
    if (data[offset++] != 0xff)
      return false;
    while (offset < bytes.size() && data[offset] == 0xff)
      ++offset;
    if (offset + 3 > bytes.size())
      return false;
    const auto marker = data[offset++];
    const size_t length = word(offset);
    if (length < 2 || length > bytes.size() - offset - 2)
      return false;
    if (marker == 0xc0 || marker == 0xc2)
    {
      if (length < 11 || data[offset + 2] != 8)
        return false;
      const int height = word(offset + 3), width = word(offset + 5);
      const size_t components = data[offset + 7];
      return (components == 1 || components == 3) && length == 8 + components * 3 &&
             width > 0 && width <= 144 && height > 0 && height <= 180;
    }
    if ((marker >= 0xc0 && marker <= 0xcf && marker != 0xc4) ||
        marker == 0xda || marker == 0xd9)
      return false;
    offset += length;
  }
  return false;
}
} // namespace KODI::Xbox::Jellyfin
