// SPDX-License-Identifier: GPL-2.0-or-later
#include "../ShortcutLayout.h"
#include <cassert>
#include <string>

int main()
{
  using namespace KODI::Xbox::ControllerMap::Layout;
  constexpr size_t actions = 26;
  const std::string legacy = "XKS101234567890123456789";
  assert(Valid(legacy, actions));
  assert(!Valid(legacy.substr(1), actions));
  assert(!Valid(legacy + "0", actions));
  assert(!Valid("XKS2" + legacy.substr(4), actions));
  for (size_t i = 0; i < actions; ++i)
  {
    assert(Decode(codes[i]) == i);
    assert(Valid("XKS1" + std::string(legacySlots, codes[i]), actions) == (i < legacyActions));
    const auto old = legacy.substr(4);
    const auto expanded = old + std::string(slots - legacySlots, codes[i]);
    const auto record = Encode(expanded);
    assert(Valid(record, actions));
    if (i == 0)
      assert(record == legacy);
    else
      assert(record == "XKS2" + expanded);
    assert(!Valid(record + "0", actions));
    assert(!Valid(record.substr(0, record.size() - 1), actions));
  }
  for (int i = 0; i < 256; ++i)
  {
    std::string bytesIn = legacy;
    bytesIn.back() = static_cast<char>(i);
    assert(Valid(bytesIn, actions) == ((i >= '0' && i <= '9') || (i >= 'A' && i <= 'F')));
  }
}
