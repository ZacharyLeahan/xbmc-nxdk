// SPDX-License-Identifier: GPL-2.0-or-later
#include "../Xbins.h"

#include <algorithm>
#include <cassert>
#include <set>
#include <string_view>

using namespace KODI::Xbox::Xbins;
#include "../XbinsCatalog.inc"

int main()
{
  std::set<std::string> assets, ids;
  std::set<std::pair<uint32_t, uint32_t>> fingerprints;
  for (const auto& p : catalog)
  {
    const std::string_view asset(p.asset), sha(p.sha), id(p.id);
    assert(asset.size() <= 38 && !asset.empty() && p.bytes > 0);
    assert(asset.find_first_of("\\/:*?\"<>|") == asset.npos);
    assert(sha.size() == 64 && sha.find_first_not_of("0123456789abcdef") == sha.npos);
    assert(id.size() == 36 && id.find_first_not_of("0123456789abcdef-") == id.npos);
    assert(assets.insert(Normalize(p.asset)).second && ids.insert(p.id).second);
    assert(fingerprints.emplace(p.size, p.crc).second);
    assert(Identify(p, p.size, p.crc) == Status::Current);
    assert(Identify(p, p.size, p.crc ^ 1) == Status::Missing);
    assert(Identify(p, p.size + 1, p.crc) == Status::Missing);
    assert(SamePayload(p, p.size, p.payloadCrc));
    assert(!SamePayload(p, p.size, p.payloadCrc ^ 1));
    assert(Alias(p, Normalize(p.asset), false));
    assert(!Alias(p, "", true));
    if (p.before || p.after || p.entry)
    {
      assert(p.before && p.after && p.entry && p.oldSize);
      assert(std::string_view(p.before).size() == 64 && std::string_view(p.after).size() == 64);
      assert(std::string_view(p.before) != p.after);
      assert(std::string_view(p.entry).ends_with(".xbe"));
      assert(std::string_view(p.entry).find("..") == std::string_view::npos);
      assert(Alias(p, Normalize(p.name), false));
    }
    if (p.oldSize)
    {
      assert(fingerprints.emplace(p.oldSize, p.oldCrc).second);
      auto older = Identify(p, p.oldSize, p.oldCrc);
      auto current = Identify(p, p.size, p.crc);
      assert(older == Status::Update);
      assert(std::min(current, older) == Status::Current);
      assert(std::min(older, current) == Status::Current);
    }
    if (std::string_view(p.name) == "SoftVMUX")
    {
      assert(ReportedVersion(p, "SoftVMUX - Sega Dreamcast VMU Emulator for XBox v3b3\r\n") ==
             "3b3");
      assert(ReportedVersion(p, "Other Emulator for Xbox v1").empty());
      assert(ReportedVersion(p, "SoftVMUX\nPrevious release for XBox v1").empty());
      assert(EarlierMajor("3b3", p.version));
      assert(!EarlierMajor("4b2", p.version));
      assert(!EarlierMajor("10", p.version));
      assert(!EarlierMajor("", p.version));
    }
    if (std::string_view(p.name) == "MednafenX NES")
    {
      assert(Alias(p, Normalize("MednafenNES16"), false));
      assert(Alias(p, "nes", true));
      assert(!Alias(p, "nes", false));
      assert(!Alias(p, "snes", true));
    }
  }
}
