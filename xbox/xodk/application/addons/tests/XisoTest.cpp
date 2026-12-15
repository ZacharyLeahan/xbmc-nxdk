// SPDX-License-Identifier: GPL-2.0-or-later
#include "../XisoImage.h"

#include <cassert>
#include <fstream>
#include <iostream>

using namespace KODI::Xbox::Disc;

namespace
{
Summary Scan(const std::vector<char>& data)
{
  Image iso(data.size(), [&](uint64_t offset, void* target, size_t count) {
    assert(offset <= data.size() && count <= data.size() - offset);
    memcpy(target, data.data() + offset, count);
  });
  return iso.Walk([](const std::string&, bool, uint64_t, uint32_t) {});
}

void Reject(const std::vector<char>& data)
{
  try
  {
    Scan(data);
    assert(false);
  }
  catch (const std::runtime_error&)
  {
  }
}
}

int main(int argc, char** argv)
{
  assert(argc == 2);
  std::ifstream file(argv[1], std::ios::binary);
  const std::vector<char> good{std::istreambuf_iterator<char>(file), {}};
  assert(PartNumber("Title.1.ISO") == 1 && PartNumber("T.2.iso") == 2);
  assert(!PartNumber("T.iso") && !PartNumber("T.2026.iso") && !PartNumber("T.1.txt"));
  const auto result = Scan(good);
  // The default in-memory fixture has only 39 sectors. Exercise the split
  // through the descriptor and the XBE signature even on that smaller image.
  for (size_t cut : {65537U, 67583U, 73729U})
  {
    assert(cut < good.size());
    Parts split;
    split.Add(cut);
    split.Add(good.size() - cut);
    Image image(split.Size(), [&](uint64_t offset, void* out, size_t count) {
      split.Read(offset, out, count, [&](size_t i, uint64_t local, void* to, size_t n) {
        assert(i < 2 && local + n <= (i ? good.size() - cut : cut));
        memcpy(to, good.data() + (i ? cut : 0) + local, n);
      });
    });
    const auto test = image.Walk([](const std::string&, bool, uint64_t, uint32_t) {});
    assert(test.files == result.files && test.bytes == result.bytes && test.launcher == result.launcher);
  }
  Parts large;
  large.Add(UINT32_MAX);
  large.Add(20);
  large.Add(500);
  assert(large.Size() == 4294967815ULL);
  unsigned char out[32]{};
  large.Read(4294967294ULL, out, sizeof(out), [](size_t i, uint64_t local, void* to, size_t n) {
    assert(local == (i ? 0 : 4294967294ULL));
    memset(to, i, n);
  });
  assert(out[0] == 0 && out[1] == 1 && out[20] == 1 && out[21] == 2 && out[31] == 2);
  try
  {
    large.Read(large.Size() - 1, out, 2, [](size_t, uint64_t, void*, size_t) { assert(false); });
    assert(false);
  }
  catch (const std::runtime_error&) {}

  assert(result.files == 4 && result.folders == 2 && result.launcher == "default.xbe");
  for (auto name : {"", ".", "..", "C:evil", "a/b", "a\\b", "a.", "a ", "x*", " x"})
    assert(!SafeName(name));
  assert(!SafeName(std::string(43, 'x')));
  assert(SafeName("Game (2003)"));
  uint32_t sector;
  memcpy(&sector, &good.at(65556), 4);
  const auto entry = sector * 2048;
  for (auto index : {65536u, 65556u, 65559u, 67564u, entry + 1, entry + 7, entry + 11,
                     entry + 13, entry + 14})
  {
    auto bad = good;
    bad.at(index) = static_cast<char>(0xff);
    Reject(bad);
  }
  auto cycle = good;
  cycle[entry + 28] = 7; // First left child now points to itself.
  Reject(cycle);
  Reject({});
  Reject(std::vector<char>(good.begin(), good.begin() + 66000));
  std::cout << result.files << " files, " << result.bytes << " bytes. XISO checks passed.\n";
}
