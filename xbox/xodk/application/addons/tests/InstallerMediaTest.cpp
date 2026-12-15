// SPDX-License-Identifier: GPL-2.0-or-later
#include "../InstallerMedia.h"

#include <cassert>
#include <iostream>

int main()
{
  using namespace KODI::Xbox::InstallerMedia;
  assert(LocalRoot("F:\\Apps\\Xbox Artwork Installer"));
  assert(LocalRoot("e:\\Tools\\Artwork"));
  for (auto path : {"C:\\dash", "F:\\Apps\\..", "E:/Art", "Q:\\temp", "G:\\", "E:\\a\\\\b"})
    assert(!LocalRoot(path));
  const auto entry = ParseMatch("AABB1234|NTSC\\Fixture One (US)\r\n");
  assert(entry && entry->first == "aabb1234" && entry->second == "ntsc\\fixture one (us)");
  assert(ParseMatch("HBI64001|Homebrew\\Fixture"));
  for (auto bad : {"Artwork Total = 3", "00000000|PAL\\A", "abcdef12|..\\Escape",
                   "abcdef12|PAL\\..", "abcdef12|PAL/Bad", "abcdef12|PAL\\A\\B",
                   "aabbccdd|PAL\\D:abc", "ffffFFFF|PAL\\A", "aaa bbbb|JPN\\Bad",
                   "abc|PAL\\Fixture", "aabbccdd|PAL\\x|other", "aabbccdd|PAL\\bad."})
    assert(!ParseMatch(bad));
  assert(!ParseMatch("aabbccdd|PAL\\" + std::string(43, 'x')));
  assert(!ParseMatch("aabbccdd|PAL\\" + std::string("a\0b", 3)));
  std::cout << "Xbox Artwork Installer path and title matching checks passed\n";
}
