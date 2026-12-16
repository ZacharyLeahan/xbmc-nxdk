// SPDX-License-Identifier: GPL-2.0-or-later
// Compile with a C++17 compiler and -lz. All state data is synthetic.
#include "../port/xbmc/programs/GameStateFiles.h"
#include "../port/xbmc/programs/MameState.h"
#include <cassert>
#include <set>
#include <fstream>

using namespace KODI::GAME::XPORT;

static std::string Compress(const std::string& bytes)
{
  z_stream stream{};
  assert(deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, MAX_WBITS + 16, 8,
                      Z_DEFAULT_STRATEGY) == Z_OK);
  std::string data(compressBound(bytes.size()) + 32, '\0');
  stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(bytes.data()));
  stream.avail_in = bytes.size();
  stream.next_out = reinterpret_cast<Bytef*>(data.data());
  stream.avail_out = data.size();
  assert(deflate(&stream, Z_FINISH) == Z_STREAM_END);
  data.resize(stream.total_out);
  deflateEnd(&stream);
  return data;
}

int main(int argc, char** argv)
{
  const std::string dir = "F:\\Emulators\\Bundle\\";
  const auto rom = dir + "roms\\NES_Test.v2.zip";
  const std::string keys = "[DEFAULT_CONTROLLER1]\r\nSAVE_STATE=8224\r\nLOAD_STATE=4128\r\n"
                           "OPTIONS_MENU=128\r\n[DEFAULT_CONTROLLER2]\r\nLOAD_STATE=8224\r\n";
  const std::string ini = "[GENERAL]\r\nsave_dir=D:\\SAVES\\NES\r\nauto_load_save_state=0\r\n" + keys;
  const auto* nes = Core("NEScore.xbe");
  assert(nes && Core("GBcore.xbe") != Core("GBAcore.xbe"));
  assert(InstalledRoute("Amiga", "AMI_disk.zip")->header == 0xc90ad6c6);
  assert(!InstalledRoute("Atari XL", "AXL_cart.zip"));
  assert(Identify("default.xbe", "ami_disk.zip", "winuaex_mm.ini") == Format::Amiga);
  assert(Identify("default.xbe", "cart.zip", "atarixlbox.ini") == Format::Atari5200);
  {
    auto archive = [](const std::string& member) {
      std::string result(30, '\0');
      result.replace(0, 4, "PK\x03\x04");
      result[26] = static_cast<char>(member.size());
      result.replace(14, 4, "abcd");
      return result + member;
    };
    const auto zip = archive("test.adf");
    const std::string name = "Z:\\test.adf";
    assert(ArchiveMember(zip, ".adf") == name);
    assert(ArchiveMember(zip.substr(0, zip.size()-1), ".adf").empty());
    assert(ArchiveMember(archive("../test.adf"), ".adf").empty());
    assert(ArchiveMember(archive("bad.iso"), ".adf").empty());
    auto block = [](const char* tag, size_t size) {
      std::string data(size + 4 - size % 4, '\0');
      data.replace(0, 4, tag);
      for (int i = 7; i >= 4; --i, size >>= 8)
        data[i] = static_cast<char>(size & 255);
      return data;
    };
    std::string disk(10264, '\0');
    disk.replace(0, name.size(), name);
    auto header = block("ASF ", 39);
    header.replace(16, 3, "UAE");
    auto drive = block("DSK0", 40);
    drive.replace(24, 4, "dcba");
    drive.replace(28, name.size(), name);
    auto state = header + block("CPU ", 102) + drive + block("CRAM", 524300) +
                 std::string("END \0\0\0\0", 8);
    assert(AmigaState(state, disk, zip));
    assert(!AmigaState(state, disk.substr(1), zip));
    assert(!AmigaState(state, disk, archive("copy.adf")));
    assert(!AmigaState(state, disk, std::string(zip).replace(14, 4, "abce")));
    assert(!AmigaState(state.substr(0, state.size()-1), disk, zip));
    state[4] = '\xff';
    assert(!AmigaState(state, disk, zip));
    std::string cart(131381, '\0');
    cart.replace(0, 12, "ATARI800\x04\x01\x01\x04");
    cart[40] = 11;
    cart.replace(42, 11, "Z:\\test.bin");
    const auto snapshot = Decode(Compress(cart));
    assert(Atari5200State(snapshot, archive("test.bin")));
    assert(!Atari5200State(snapshot, archive("edit.bin")));
    assert(!Atari5200State(snapshot, archive("test.atr")));
    cart[11] = 1;
    assert(!Atari5200State(Decode(Compress(cart)), archive("test.bin")));
  }
  assert(InstalledRoute("Game Boy", "GB_Game.ZIP")->header == 0x9421e15c);
  assert(InstalledRoute("Game Boy Color", "GBC_Game.zip")->header == 0x9421e15c);
  assert(!InstalledRoute("Game Boy", "GBC_Game.zip"));
  assert(InstalledRoute("Master System", "SMS_Alex.zip")->header == 0xb33cca20);
  assert(!InstalledRoute("Master System", "SMS_Alex.zip.bak"));
  assert(InstalledRoute("X68000", "X68_Test.zip")->header == 0x2cdf2cce);
  Snapshot sharp{};
  sharp.bytes = 10359187;
  sharp.header[0] = 13;
  std::memcpy(sharp.header.data() + 12, "\x98\x09\x04\0\x6c\xdc\x02\0", 8);
  assert(SharpState(sharp));
  sharp.bytes = 18442387;
  assert(!SharpState(sharp));
  assert(!InstalledRoute("Arcade", "SMS_Alex.zip"));
  assert(!Core("defaultNES2.xbe") && !Core("default.xbe") && !Core("NEScore.xbe.old"));
  std::set<std::string> seen;
  for (const auto& p : CORES)
  {
    assert(seen.insert(p.executable).second);
    assert(Core(p.executable) == &p);
    const auto root = std::string("D:\\SAVES\\") + p.folder;
    assert(Base(root, dir, rom) == dir + "SAVES\\" + p.folder + "\\NES_Test.v2\\NES_Test.v2");
  }
  std::set<uint32_t> headers;
  for (const auto& p : STANDALONE)
  {
    assert(headers.insert(p.header).second);
    const auto file = Configuration(p.header, p.length, dir);
    assert(Local(file) && file.substr(file.size() - 4) == ".ini");
    assert(Configuration(p.header, p.length - 1, dir).empty());
  }
  assert(Configuration(0, 0, dir).empty());
  assert(Configuration(0xf2be0564, 2179072, dir) == "E:\\SAVES\\XBOYADVANCE\\xboyadvance.ini");
  assert(Configuration(0xd3d16cad, 3014656, dir) == dir + "xboyadvance.ini");
  assert(Base("E:\\SAVES\\GB\\", dir, rom) == "E:\\SAVES\\GB\\NES_Test.v2\\NES_Test.v2");
  for (const auto* bad : {"", "D:", "D:\\..\\E", "Q:\\SAVES", "http://host", "E:\\\\SAVES", "E:\\*"})
    assert(Base(bad, dir, rom).empty());
  for (const auto& bad : {dir + "MP3.cue", dir + "Bad. .zip", dir + ".bin",
                          dir + std::string(39, 'x') + ".gb", dir + "noext"})
    assert(Base("D:\\SAVES", dir, bad).empty());
  assert(Guide(keys, true, true) == Method::BackBlack);
  assert(Guide(keys, true, false) == Method::None);
  assert(Guide(keys, false, false) == Method::RightStick);
  assert(Guide("[DEFAULT_CONTROLLER1]\nOPTIONS_MENU=192", false, true) == Method::BothSticks);
  assert(Guide("[DEFAULT_CONTROLLER1]\nLOAD_STATE=4128\nSAVE_STATE=4128", true, true) == Method::None);
  assert(Guide("", true, true) == Method::None);
  const auto copy = IsolatedIni(ini, dir, *nes);
  assert(SaveDirectory(copy) == dir + "SAVES\\NES");
  assert(Value(copy, "[GENERAL]", "auto_load_save_state") == "1");
  assert(ini.find("auto_load_save_state=0") != std::string::npos);
  assert(IsolatedIni(ini + ini, dir, *nes).empty());
  assert(IsolatedIni(ini, dir, *Core("GBAcore.xbe")).empty());
  assert(IsolatedIni(copy, dir, *nes).empty());

  std::string state(16384, '\0');
  state.replace(0, 16, "MEDNAFENSVESTATE");
  state.replace(32, 3, "CPU");
  state[21] = 64;
  auto compressed = Compress(state);
  assert(MednafenState(compressed));
  assert(!MednafenState("") && !MednafenState(compressed + "junk"));
  assert(!MednafenState(compressed.substr(0, compressed.size() - 1)));
  compressed.back() ^= 1;
  assert(!MednafenState(compressed));
  state[21] = 65;
  assert(!MednafenState(Compress(state)));
  state[21] = 64;
  state[0] = 'X';
  assert(!MednafenState(Compress(state)));
  Cartridge header{};
  std::string gb(77568, '\0');
  gb[0] = 10;
  gb.replace(4, 7, "TEST GB");
  std::memcpy(header.data() + 0x134, gb.data() + 4, 15);
  const auto decoded = Decode(Compress(gb));
  assert(GameBoyState(decoded, header, false));
  assert(!GameBoyState(decoded, header, true));
  header[0x134] = '!';
  assert(!GameBoyState(decoded, header, false));
  std::string gba(731834, '\0');
  gba[0] = 8;
  gba.replace(4, 16, "TESTGAME    CODE");
  std::memcpy(header.data() + 0xa0, gba.data() + 4, 16);
  assert(GameBoyState(Decode(Compress(gba)), header, true));
  header[0xaf] = '!';
  assert(!GameBoyState(Decode(Compress(gba)), header, true));
  assert(!GameBoyState(Decode(Compress(std::string(77568, '\0'))), Cartridge{}, false));
  assert(!Decode(Compress(std::string(4194305, 'z'))).bytes);
  state[0] = 'M';
  state.replace(32, 4, "MAIN");
  assert(MednafenState(Compress(state), true));
  assert(!MednafenState(Compress(state)));
  std::string snes(430941, '\0');
  const std::string name = "D:\\roms\\Game.zip";
  const auto prefix = std::string("#!snes9x:0001\nNAM:000017:") + name;
  snes.replace(0, prefix.size(), prefix);
  const auto snapshot = Decode(Compress(snes));
  assert(SnesState(snapshot, dir + "roms\\Game.zip", dir));
  assert(!SnesState(snapshot, dir + "roms\\Other.zip", dir));
  assert(!SnesState(snapshot, "E:\\Games\\roms\\Game.zip", dir));
  std::string gst(140408, '\0');
  gst.replace(0, 5, "GST@\xe0");
  assert(GenesisState(gst));
  gst.pop_back();
  assert(!GenesisState(gst));
  std::string ngp(49648, '\0');
  ngp.front() = 'P';
  std::memcpy(header.data(), "COPYRIGHT BY SNK", 16);
  std::memcpy(ngp.data() + ngp.size() - 64, header.data(), 64);
  assert(NeoPopState(ngp, header));
  header[33] ^= 1;
  assert(!NeoPopState(ngp, header));
  std::string col(17518, '\0');
  col.replace(0, 4, "\x1fP\x0f\xf0");
  assert(ColecoState(Decode(Compress(col))));
  col.pop_back();
  assert(!ColecoState(Decode(Compress(col))));
  const std::string profile = "[GENERAL]\r\nsave_dir=E:\\SAVES\\MEDNAFENX_NES\r\nskin_dir=D:\\EMUSKINS\r\nauto_load_save_state=0\r\n";
  const std::string dvd = "[GENERAL]\nsave_dir=D:\\SAVES\\SNES9XBOX\nauto_load_save_state=0\n";
  assert(SaveDirectory(PrivateSettings(dvd, dir, "D:\\SAVES\\SNES9XBOX")) == dir + "SAVES\\SNES9XBOX");
  assert(PrivateSettings(dvd, dir, "D:\\SAVES\\OTHER").empty());
  const auto isolated = PrivateSettings(profile, dir, "E:\\SAVES\\MEDNAFENX_NES");
  assert(SaveDirectory(isolated) == "E:\\SAVES\\MEDNAFENX_NES");
  assert(Value(isolated, "[GENERAL]", "skin_dir") == dir + "EMUSKINS");
  assert(Value(isolated, "[GENERAL]", "auto_load_save_state") == "1");
  assert(PrivateSettings(profile, dir, "E:\\SAVES\\OTHER").empty());
  assert(PrivateSettings(profile + profile, dir, "E:\\SAVES\\MEDNAFENX_NES").empty());
  for (const auto& entry : LATEST)
  {
    assert(LatestCore(entry.core.checksum) == &entry);
    std::string settings(entry.settingsSize, '\0');
    if (entry.core.checksum == 0x685452c2)
      settings[settings.size() - 8] = settings[settings.size() - 4] = 1;
    if (entry.core.checksum == 0x76498ea0)
      settings[settings.size() - 4] = 2;
    assert(DefaultSlot(entry, settings));
    settings.back() = 1;
    assert(!DefaultSlot(entry, settings));
    settings.pop_back();
    assert(!DefaultSlot(entry, settings));
  }
  assert(!LatestCore(0));
  std::string vice(37, '\0');
  vice.replace(0, 18, "VICE Snapshot File");
  vice[18] = 0x1a;
  vice[19] = 1;
  vice.replace(21, 3, "C64");
  auto module = [&](std::string name, uint32_t size) {
    name.resize(size);
    std::memcpy(name.data() + 18, &size, 4);
    vice += name;
  };
  module("MAINCPU", 53);
  module("C64MEM", 65562);
  assert(!ViceState(vice));
  module("VIC-II", 1251);
  assert(ViceState(vice));
  vice.pop_back();
  assert(!ViceState(vice));
  vice[37 + 18] = 0;
  assert(!ViceState(vice));
  std::string ams(131328, '\0');
  ams.replace(0, 8, "MV - SNA");
  ams[16] = 3;
  ams[0x6b] = static_cast<char>(128);
  assert(AmstradState(ams));
  ams.pop_back();
  assert(!AmstradState(ams));
  std::string msx(1374198, '\0');
  msx.replace(0, 20, "blueMSX - state  v 2");
  msx.replace(32, 4, "MSX2");
  assert(MsxState(msx));
  msx[35] = '1';
  assert(!MsxState(msx));
  assert(Identify("megadrivecore.xbe", "mdrive_sample.zip", "") == Format::Genesis);
  assert(Identify("megadrivecore.xbe", "mdrivecd_sample.iso", "") == Format::SegaCd);
  assert(Identify("pcecore.xbe", "mp3.cue", "") == Format::Guided);
  assert(Identify("default.xbe", "anything.zip", "xboyadvance.ini") == Format::XBoy);
  assert(Identify("default.xbe", "anything.zip", "unknown.ini") == Format::Guided);
  assert(Identify("megadrivecore.xbe", "mdrive32x_game.zip", "") == Format::Sega32X);
  gst.resize(675584);
  assert(GenesisState(gst, 675584) && !GenesisState(gst));
  std::string atari(9584204, '\0');
  atari.replace(0, 5, "0.5  ");
  const auto packed = Compress(atari);
  assert(!AtariStState(Decode(packed)));
  assert(AtariStState(Decode(packed, 9584204)));
  assert(!AtariStState(Decode(packed.substr(0, packed.size() - 1), 9584204)));
  std::string adventure(464596, '\0');
  Cartridge cart{};
  assert(!AtariCartridge(adventure, cart));
  cart.front() = 7;
  adventure[1002] = 7;
  assert(AtariCartridge(adventure, cart));
  cart.back() ^= 1;
  assert(!AtariCartridge(adventure, cart));
  assert(Identify("default.xbe", "game.md", "neogensplusgx.ini") == Format::GenPlus);
  assert(Identify("default.xbe", "game.iso", "neogensplusgx.ini") == Format::Guided);
  assert(Identify("default.xbe", "game.md", "neogenesis.ini") == Format::NeoGenesis);
  assert(SlotFile("Test", Format::GenPlus, 0, false) == "Test.tt0");
  std::string gx(144397, '\0');
  gx.replace(0, 16, "GENPLUS-GX 1.7.6");
  assert(GenPlusState(gx));
  gx.pop_back();
  assert(!GenPlusState(gx));
  assert(Identify("default.xbe", "game.cue", "pcsx.ini") == Format::Pcsx);
  for (const char* core : {"amiga.xbe", "x68000.xbe", "smscore.xbe", "psxcore.xbe", "spectrum.xbe"})
    assert(Identify(core, "game.zip", "") == Format::Unsupported);
  assert(Identify("default.xbe", "aero.zip", "mednafenx_pce.ini") == Format::MednafenPce);
  assert(Identify("doscore.xbe", "game.zip_", "dosxbox.ini") == Format::Unsupported);
  assert(SlotFile("game", Format::Unsupported, 0, false).empty());
  assert(SlotFile("game", Format::Pcsx, 0, false) == "game.ut0");
  assert(SlotFile("game", Format::Pcsx, 9, true) == "game.up9");
  assert(SlotFile("game", Format::Snes6, 0, false) == "game.tt0");
  assert(SlotFile("game", Format::Snes6, 0, true) == "game.tp0");
  assert(SlotFile("game", Format::Snes, 0, false) == "game.st0");
  assert(SlotFile("game", Format::Guided, 10, true).empty());
  std::string psx(4662324, '\0');
  psx.replace(0, 14, "STv3 PCSX v1.5");
  psx.replace(4344120, 8, "Test.bin");
  auto disc = Compress(psx);
  assert(PcsxState(disc, 262, "test.CUE"));
  assert(!PcsxState(disc, 262, "Test2.cue"));
  assert(!PcsxState(disc, 310, "Test.cue"));
  assert(!PcsxState(disc, 312, "Test.cue"));
  assert(!PcsxState(disc.substr(0, disc.size() - 1), 262, "Test.bin"));
  psx.replace(4344392, 8, "Disc.iso");
  assert(PcsxState(Compress(psx), 310, "DISC.iso"));
  psx[13] = '4';
  assert(!PcsxState(Compress(psx), 262, "Test.cue"));
  snes.replace(0, 13, "#!s9xsnp:0006");
  assert(SnesState(Decode(Compress(snes)), name, dir, true));
  assert(!SnesState(Decode(Compress(snes)), name, dir));
  using namespace KODI::GAME::MAME;
  assert(SupportsRestore("matchit", "mame2026:2519"));
  assert(!SupportsRestore("matchit", "mame2026:2512"));
  assert(!SupportsRestore("sf2ce", "mame2026:4237"));
  assert(!SupportsRestore("tmnt2", "mame2026:4572"));
  std::string mame(24, '\0');
  mame.replace(0, 8, "MAMESAVE");
  mame[8] = 1;
  mame.replace(10, 5, "tmnt2");
  assert(StateHeader(mame, "tmnt2"));
  assert(!StateHeader(mame, "tmnt"));
  assert(!StateHeader(mame, "tmnt2a"));
  assert(!StateHeader(mame.substr(0, 23), "tmnt2"));
  assert(!StateHeader(mame, ""));
  mame.replace(10, 7, "matchit");
  mame.replace(20, 4, "\x0b\xf2\x00\xbe", 4);
  assert(VerifiedState(mame, "matchit", 268313));
  assert(!VerifiedState(mame, "matchit", 268312));
  mame[22] = 1;
  assert(!VerifiedState(mame, "matchit", 268313));
  mame.replace(10, 7, "tmnt2\0\0", 7);
  mame[8] = 2;
  assert(!StateHeader(mame, "tmnt2"));
  assert(BUTTONS[1] == 'X' && BUTTONS[2] == 'B');
  assert(Identify("default.xbe", "sms_test.zip", "neogensplusgx.ini") == Format::MasterSystem);
  assert(SlotFile("game", Format::MasterSystem, 3, true) == "game.tp3");
  assert(Identify("default.xbe", "a26_test.zip", "z26x.ini") == Format::Z26);
  assert(Identify("default.xbe", "spe_test.zip", "xspectrum.ini") == Format::Spectrum);
  std::string sega(81302, '\0');
  sega.replace(0, 16, "GENPLUS-GX 1.7.5");
  assert(MasterSystemState(sega) && !GenPlusState(sega));
  sega.pop_back();
  assert(!MasterSystemState(sega));
  std::string fuse("ZXST\x01\x03\x01\0Z80R\x25\0\0\0", 16);
  fuse.append(37, '\0');
  assert(!SpectrumState(fuse));
  fuse.append("RAMP\x08\0\0\0", 8);
  fuse.append(8, '\0');
  assert(SpectrumState(fuse));
  fuse.pop_back();
  assert(!SpectrumState(fuse));
  fuse[12] = static_cast<char>(0xff);
  assert(!SpectrumState(fuse));
  assert(LatestCore(0x090f0436)->nestedIni);
  assert(SupportsLatest(Format::MednafenPce, true, true, true));
  assert(!SupportsLatest(Format::MednafenPce, true, true, false));
  assert(SupportsLatest(Format::Snes6, true, true));
  assert(SupportsLatest(Format::NeoGenesis, false, true));
  assert(SupportsLatest(Format::GenPlus, true, true));
  assert(!SupportsLatest(Format::GenPlus, false, true));
  assert(!SupportsLatest(Format::XBoy, true, false));
  assert(SupportsLatest(Format::XBoy, true, false, true));
  assert(SupportsLatest(Format::MasterSystem, true, true, true));
  assert(!SupportsLatest(Format::MasterSystem, true, true, false));
  assert(!SupportsLatest(Format::Pcsx, true, true));
  assert(!CanPickLatest(2, 2, 100, 0));
  assert(CanResumeSlot(Method::Snes, 2, 1));
  assert(!CanResumeSlot(Method::Snes, 0, 1));
  assert(CanResumeSlot(Method::Latest, 2, 2));
  assert(!CanResumeSlot(Method::Latest, 1, 2));
  assert(CanResumeSlot(Method::Automatic, 1, 1));
  assert(!CanResumeSlot(Method::Automatic, 2, 2));
  for (auto guided : {Method::None, Method::Surreal, Method::Mame, Method::BackBlack,
                      Method::BothSticks, Method::RightStick})
    assert(!CanResumeSlot(guided, 1, 1));
  assert(!Automatic(Method::Latest, 11, 11));
  assert(!Automatic(Method::Automatic, 2, 2));
  assert(!Automatic(Method::Automatic, 1, 2));
  assert(CanPickLatest(2, 2, 100, 80));
  assert(!CanPickLatest(2, 1, 100, 0));
  assert(!CanPickLatest(2, 2, 100, 100));
  assert(!CanPickLatest(1, 1, 0, 0));
  assert(Automatic(Method::Latest, 2, 2));
  assert(!Automatic(Method::Latest, 1, 2));
  assert(!Automatic(Method::Latest, 0, 1));
  assert(!Automatic(Method::Surreal, 1, 1));
  assert(Automatic(Method::Automatic, 1, 1));
  if (argc == 2)
  {
    std::ifstream input(argv[1], std::ios::binary);
    assert(input && MednafenState(std::string(std::istreambuf_iterator<char>(input), {})));
  }
}
