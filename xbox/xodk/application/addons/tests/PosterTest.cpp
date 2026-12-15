// SPDX-License-Identifier: GPL-2.0-or-later
#include "../Poster.h"
#include <cassert>
#include <string>

int main()
{
  using KODI::Xbox::Jellyfin::Thumbnail;
  using namespace std::string_literals;
  // Synthetic headers only. Actual JPEG decoding is exercised on the Xbox.
  auto good = "\xff\xd8\xff\xe0\0\4xx\xff\xc0\0\x0b\10\0\xb4\0\x90\1\1\21\0\xff\xd9"s;
  assert(Thumbnail(good));
  for (size_t i = 0; i < good.size(); ++i)
    assert(!Thumbnail(good.substr(0, i)));
  good[9] = static_cast<char>(0xc2);
  assert(Thumbnail(good));
  for (const auto offset : {0, 4, 5, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17})
  {
    std::string bad = good;
    bad[offset] = static_cast<char>(offset == 0 || offset == 8 ? 0x01 : 0xff);
    assert(!Thumbnail(bad));
  }
  assert(!Thumbnail(good + std::string(65536, '0')));
  assert(!Thumbnail("<html>error</html>"));
}
