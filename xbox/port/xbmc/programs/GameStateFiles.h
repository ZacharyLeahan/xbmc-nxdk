// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cstring>
#include <cstdint>
#include <string>
#include <string_view>
#include <zlib.h>

namespace KODI::GAME::XPORT
{
struct Profile
{
  const char* executable;
  const char* folder;
  const char* ini;
  uint32_t checksum{};
};

// Identify the actual core after Launch with and marker resolution. Many
// different cores share a directory and some even share an INI filename.
constexpr Profile CORES[] = {
    {"nescore.xbe", "NES", "mednafenx_nes.ini", 0x41523ea0},
    {"gbcore.xbe", "GB", "xboyadvance.ini", 0x705bd0a5},
    {"psxcore.xbe", "PSX", "pcsx.ini"},
    {"gbacore.xbe", "GBA", "xboyadvance.ini", 0xd0bafab3},
    {"snescore.xbe", "SNES", "snes9xbox.ini", 0x07113713},
    {"megadrivecore.xbe", "GENESIS", "neogenesis.ini", 0x4c2857c8},
    {"a26.xbe", "ATARI2600", "z26x.ini"},
    {"smscore.xbe", "SMSGG", "mekax.ini"},
    {"pcecore.xbe", "PCE", "mednafenx_pce.ini", 0xfb7f8722},
    {"col.xbe", "COLECO", "adamx.ini", 0xed5f77b8},
    {"neopop.xbe", "NEOPOP", "neopopx.ini", 0xfec2a4f2},
    {"amiga.xbe", "AMIGA", "winuaex.ini"},
    {"amstrad.xbe", "AMSTRAD", "arnoldx.ini", 0x9d0e835d},
    {"atarist.xbe", "ATARIST", "winstonx.ini", 0x688d1315},
    {"atarixl.xbe", "ATARIXL", "atarixlbox.ini"},
    {"c64.xbe", "COMMODORE64", "vice64x.ini", 0x48a0d475},
    {"doscore.xbe", "DOS", "dosxbox.ini"},
    {"msx.xbe", "MSX", "bluemsxbox.ini", 0x5615c53a},
    {"spectrum.xbe", "SPECTRUM", "xspectrum.ini"},
    {"x68000.xbe", "X68000", "x68000x.ini"},
};

// Header CRC32, byte length and the active INI location for stock XPort
// builds. A relative path is always relative to the selected launcher.
// Two builds can share a product name but have different configuration roots.
struct StandaloneProfile
{
  uint32_t header;
  int64_t length;
  const char* config;
};

constexpr StandaloneProfile STANDALONE[] = {
    {0xf2be0564, 2179072, "E:\\SAVES\\XBOYADVANCE\\xboyadvance.ini"},
    {0x00c164e9, 2519040, "E:\\SAVES\\PCSXBOX\\pcsx.ini"},
    {0x07e4ba79, 4378624, "mednafenx_nes.ini"},
    {0xd3d16cad, 3014656, "xboyadvance.ini"},
    {0x2b2b9986, 3915776, "neogensplusgx.ini"},
    {0x4a9e4fbf, 3809280, "neogenesis.ini"},
    {0xb290d52f, 3149824, "dosxbox.ini"},
    {0xbfcb264d, 2682880, "mekax.ini"},
    {0xa1e1461d, 3145728, "vice64x.ini"},
    {0x7dbe801e, 2740224, "E:\\SAVES\\VICE20X\\vice20x.ini"},
    {0xcd64d06e, 2781184, "E:\\SAVES\\VICEPETX\\vicepetx.ini"},
    {0xd9108528, 2203648, "E:\\SAVES\\MESSTREX\\messtrex.ini"},
    {0xa315cf94, 3248128, "pcsx.ini"},
    {0xc90ad6c6, 4128768, "winuaex_mm.ini"},
    {0x974776a2, 2740224, "arnoldx.ini"},
    {0x7795985d, 2850816, "kegsx.ini"},
    {0xfcf6f896, 2469888, "SAVES\\Z26X\\z26x.ini"},
    {0xedcabb04, 2711552, "SAVES\\ATARIXLBOX\\atarixlbox.ini"},
    {0xeaf321a2, 3018752, "SAVES\\A7800X\\a7800x.ini"},
    {0x064fbf5f, 4513792, "SAVES\\MEDNAFENX_LYNX\\mednafenx_lynx.ini"},
    {0xe8f76199, 2457600, "SAVES\\WINSTONX\\winstonx.ini"},
    {0xdc42f03e, 2338816, "chip8x.ini"},
    {0x70dc96dc, 3366912, "SAVES\\ADAMX\\adamx.ini"},
    {0x4d63bea4, 2449408, "SAVES\\SOFTVMUX\\softvmux.ini"},
    {0xa29aa144, 4374528, "mednafenx_nes.ini"},
    {0xb33cca20, 3825664, "neogensplusgx.ini"},
    {0x9421e15c, 3010560, "xboyadvance.ini"},
    {0x5189346d, 2469888, "SAVES\\BLISSX\\blissx.ini"},
    {0x1e4dbecf, 6307840, "bluemsxbox.ini"},
    {0x14304a5e, 4374528, "mednafenx_nes.ini"},
    {0xf865b1c9, 2465792, "SAVES\\NEOPOPX\\neopopx.ini"},
    {0xb6b6ed2d, 2330624, "SAVES\\ODYSSEYX\\odysseyx.ini"},
    {0x29db424c, 4538368, "SAVES\\MEDNAFENX_PCE\\mednafenx_pce.ini"},
    {0x13634d1c, 1581056, "SAVES\\POKEMONMINIX\\pokemonminix.ini"},
    {0x29ed4836, 3248128, "pcsx.ini"},
    {0x77158252, 3813376, "neogensplusgx.ini"},
    {0xcd048d52, 4669440, "snes9xbox.ini"},
    {0x5c87814b, 3665920, "classic99x.ini"},
    {0x383437ed, 2371584, "SAVES\\VIRTUALBOYX\\virtualboyx.ini"},
    {0xaf481198, 2363392, "SAVES\\SUPERVISIONX\\supervisionx.ini"},
    {0xa4e33fd1, 2326528, "SAVES\\WONDERSWANX\\wonderswanx.ini"},
    {0x2cdf2cce, 2592768, "SAVES\\X68000X\\x68000x.ini"},
    {0x82d7a5fc, 2600960, "SAVES\\XSPECTRUM\\xspectrum.ini"},
};

inline std::string Configuration(uint32_t header, int64_t length, const std::string& directory)
{
  for (const auto& profile : STANDALONE)
    if (profile.header == header && profile.length == length)
      return profile.config[1] == ':' ? std::string(profile.config) : directory + profile.config;
  return {};
}

inline std::string Lower(std::string s)
{
  for (auto& c : s)
    if (c >= 'A' && c <= 'Z')
      c += 'a' - 'A';
  return s;
}

// XBMC-Emustation installs each system in a separate directory. Only
// offer tested pairings, after configured choices and never as preferred.
struct Alternate
{
  const char* platform;
  const char* prefix;
  const char* folder;
  const char* label;
  uint32_t header;
};

inline const Alternate* InstalledRoute(const std::string& platform, const std::string& file)
{
  // AtariXLBox 5200 rewrites controller settings on launch. Only support
  // its existing, explicitly configured routes. Do not advertise new ones.
  static constexpr Alternate routes[] = {
      {"Amiga", "ami_", "amiga", "WinUAEX", 0xc90ad6c6},
      {"Game Boy", "gb_", "gb", "XBoyAdvance", 0x9421e15c},
      {"Game Boy Color", "gbc_", "gbc", "XBoyAdvance", 0x9421e15c},
      {"Master System", "sms_", "mastersystem", "NeoGensPlusGX", 0xb33cca20},
      {"Atari 2600", "a26_", "atari2600", "Z26X", 0xfcf6f896},
      {"X68000", "x68_", "x68000", "X68000X", 0x2cdf2cce},
      {"Spectrum", "spe_", "zxspectrum", "XSpectrum", 0x82d7a5fc},
  };
  if (file.size() <= 4 || Lower(file.substr(file.size() - 4)) != ".zip")
    return nullptr;
  for (const auto& route : routes)
    if (route.platform == platform && Lower(file).rfind(route.prefix, 0) == 0)
      return &route;
  return nullptr;
}

inline const Profile* Core(const std::string& name)
{
  const auto exe = Lower(name);
  for (const auto& profile : CORES)
    if (exe == profile.executable)
      return &profile;
  return nullptr;
}

// Only accept unambiguous, local FATX paths. D: belongs to the launched
// emulator, not the running dashboard. A shared "MP3.cue" is not an ID.
inline bool Local(const std::string& path)
{
  if (path.size() < 4 || path.size() >= 250 || path.substr(1, 2) != ":\\" ||
      std::string("EFGefg").find(path.front()) == std::string::npos ||
      path.find_first_of(":/?*\"<>|\r\n", 2) != std::string::npos ||
      path.find('\0') != std::string::npos)
    return false;
  for (size_t i = 3; i < path.size();)
  {
    const auto end = path.find('\\', i);
    const auto part = path.substr(i, end - i);
    if (part.empty() || part.size() > 42 || part.back() == '.' || part.back() == ' ')
      return false;
    if (end == std::string::npos)
      break;
    i = end + 1;
  }
  return true;
}

inline std::string Base(std::string root, const std::string& directory, const std::string& rom)
{
  if (!Local(rom) || !Local(directory) || directory.back() != '\\')
    return {};
  if (Lower(root.substr(0, 3)) == "d:\\")
    root = directory + root.substr(3);
  if (!root.empty() && root.back() == '\\')
    root.pop_back();
  const auto file = rom.substr(rom.rfind('\\') + 1);
  const auto dot = file.rfind('.');
  if (!Local(root) || dot == std::string::npos || !dot || dot > 38 ||
      dot + 1 == file.size() || Lower(file) == "mp3.cue")
    return {};
  const auto stem = file.substr(0, dot);
  const auto base = root + "\\" + stem + "\\" + stem;
  return Local(base + ".st0") ? base : "";
}

inline std::string Value(std::string_view text, std::string_view section, std::string_view key)
{
  bool active = false, found = false;
  std::string value;
  while (!text.empty())
  {
    const auto end = text.find('\n');
    auto line = text.substr(0, end);
    text.remove_prefix(end == text.npos ? text.size() : end + 1);
    if (!line.empty() && line.back() == '\r')
      line.remove_suffix(1);
    if (!line.empty() && line.front() == '[')
      active = line == section;
    else if (active && line.size() > key.size() && line[key.size()] == '=' &&
             line.substr(0, key.size()) == key)
    {
      if (found)
        return {};
      found = true;
      value = std::string(line.substr(key.size() + 1));
    }
  }
  return value;
}

inline std::string SaveDirectory(const std::string& ini)
{
  return Value(ini, "[GENERAL]", "save_dir");
}

inline std::string Binding(const std::string& keys, const char* action)
{
  return Value(keys, "[DEFAULT_CONTROLLER1]", action);
}

enum class Method { None, Snes, Surreal, Mame, Automatic, Latest, BackBlack, RightStick, BothSticks };

inline Method Guide(const std::string& keys, bool coin, bool singleFirst)
{
  if (coin && singleFirst && Binding(keys, "LOAD_STATE") == "4128" &&
      Binding(keys, "SAVE_STATE") != "4128" && !Binding(keys, "SAVE_STATE").empty())
    return Method::BackBlack;
  if (!coin && Binding(keys, "OPTIONS_MENU") == "128")
    return Method::RightStick;
  if (!coin && Binding(keys, "OPTIONS_MENU") == "192")
    return Method::BothSticks;
  return Method::None;
}

inline std::string IsolatedIni(std::string ini, const std::string& directory, const Profile& core)
{
  const auto root = SaveDirectory(ini);
  if (!Local(directory) || directory.back() != '\\' ||
      Lower(root) != Lower(std::string("D:\\SAVES\\") + core.folder) ||
      Value(ini, "[GENERAL]", "auto_load_save_state") != "0")
    return {};
  const auto save = ini.find("\nsave_dir=" + root);
  const auto load = ini.find("\nauto_load_save_state=0");
  if (load == std::string::npos || save == std::string::npos)
    return {};
  ini[load + sizeof("\nauto_load_save_state=") - 1] = '1';
  ini.replace(save + sizeof("\nsave_dir=") - 1, 3, directory);
  if (SaveDirectory(ini) != directory + root.substr(3) ||
      Value(ini, "[GENERAL]", "auto_load_save_state") != "1")
    return {};
  return ini;
}

// Retain just the header but consume the complete stream, including gzip's
// checksum and length. Snapshots can expand well beyond their file size.
struct Snapshot
{
  std::array<uint8_t, 128> header{};
  std::array<char, 42> filename{};
  size_t bytes{};
};

inline Snapshot Decode(const std::string& data, size_t maximum = 4 * 1024 * 1024,
                       size_t filenameOffset = 0)
{
  if (data.empty() || data.size() > 2 * 1024 * 1024)
    return {};
  z_stream z{};
  if (inflateInit2(&z, MAX_WBITS + 16) != Z_OK)
    return {};
  z.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));
  z.avail_in = data.size();
  std::array<uint8_t, 2048> chunk{};
  Snapshot result;
  int status;
  do
  {
    z.next_out = chunk.data();
    z.avail_out = chunk.size();
    status = inflate(&z, Z_NO_FLUSH);
    if (!result.bytes)
      std::memcpy(result.header.data(), chunk.data(), result.header.size());
    if (filenameOffset && z.total_out > filenameOffset &&
        result.bytes < filenameOffset + result.filename.size())
    {
      const auto from = std::max(result.bytes, filenameOffset);
      const auto to = std::min<size_t>(z.total_out, filenameOffset + result.filename.size());
      std::memcpy(result.filename.data() + (from - filenameOffset),
                  chunk.data() + (from - result.bytes), to - from);
    }
    result.bytes = z.total_out;
  } while (status == Z_OK && result.bytes <= maximum);
  const bool valid = status == Z_STREAM_END && z.avail_in == 0 &&
                     result.bytes >= result.header.size() && result.bytes <= maximum;
  inflateEnd(&z);
  return valid ? result : Snapshot{};
}

inline bool MednafenState(const std::string& data, bool pce = false)
{
  const auto state = Decode(data);
  uint32_t expected{};
  std::memcpy(&expected, state.header.data() + 20, sizeof(expected));
  return expected >= 1024 && expected <= 1024 * 1024 && state.bytes == expected &&
         !std::memcmp(state.header.data(), "MEDNAFENSVESTATE", 16) &&
         !std::memcmp(state.header.data() + 32, pce ? "MAIN" : "CPU\0", 4);
}

using Cartridge = std::array<uint8_t, 0x150>;

inline bool GameBoyState(const Snapshot& s, const Cartridge& rom, bool advance)
{
  const auto start = advance ? 0xa0 : 0x134;
  const size_t count = advance ? 16 : 15;
  const uint32_t version = advance ? 8 : 10;
  if (s.bytes < (advance ? 700000 : 64000) || s.bytes > (advance ? 1100000 : 256000) ||
      std::memcmp(s.header.data(), &version, 4) ||
      std::all_of(rom.begin() + start, rom.begin() + start + count, [](auto byte) { return !byte; }))
    return false;
  return std::memcmp(s.header.data() + 4, rom.data() + start, count) == 0;
}

// The two tested PCSXBox 1.5 layouts keep a FATX disc filename inside
// the compressed state. A CUE launch records the referenced image name.
// Leave unrecognized layouts or differently named tracks to PCSXBox.
inline bool PcsxState(const std::string& data, size_t configSize, const std::string& file)
{
  const size_t offset = configSize == 262 ? 4344120 : configSize == 310 ? 4344392 : 0;
  if (!offset || file.empty())
    return false;
  const auto state = Decode(data, 6 * 1024 * 1024, offset);
  if (state.bytes < offset + state.filename.size() ||
      std::memcmp(state.header.data(), "STv3 PCSX v1.5\0", 15))
    return false;
  const auto end = std::find_if(state.filename.begin(), state.filename.end(),
                                [](unsigned char c) { return !c || c == 0xff; });
  const auto image = Lower(std::string(state.filename.begin(), end));
  const auto expected = Lower(file);
  if (image == expected)
    return true;
  const auto dot = expected.rfind('.');
  if (!dot || dot == std::string::npos || expected.substr(dot) != ".cue")
    return false;
  const auto stem = expected.substr(0, dot);
  return image == stem + ".bin" || image == stem + ".img" || image == stem + ".iso";
}

inline bool SnesState(const Snapshot& state, const std::string& rom, const std::string& directory,
                      bool modern = false)
{
  if (state.bytes < 256 * 1024 || state.bytes > 1024 * 1024)
    return false;
  const auto matches = [&](const std::string& path) {
    if (path.empty() || path.size() > 99)
      return false;
    const auto length = std::to_string(path.size() + 1);
    const auto expected = (modern ? "#!s9xsnp:0006\nNAM:" : "#!snes9x:0001\nNAM:") +
                           std::string(6 - length.size(), '0') +
                          length + ":" + path;
    return expected.size() < state.header.size() && !state.header[expected.size()] &&
           Lower(std::string(reinterpret_cast<const char*>(state.header.data()), expected.size())) ==
               Lower(expected);
  };
  return matches(rom) || (!directory.empty() && Lower(rom.substr(0, directory.size())) == Lower(directory) &&
                           matches("D:\\" + rom.substr(directory.size())));
}

// VICE 1.0 has a 37-byte header followed by modules. Each module
// includes its 22-byte header in the little-endian length at offset 18.
inline bool ViceState(std::string_view data)
{
  if (data.size() < 37 || data.substr(0, 18) != "VICE Snapshot File" ||
      data[18] != 0x1a || data[19] != 1 || data[20] || data.substr(21, 3) != "C64" || data[24])
    return false;
  data.remove_prefix(37);
  bool cpu = false, memory = false, video = false;
  while (data.size() >= 22)
  {
    uint32_t length{};
    std::memcpy(&length, data.data() + 18, sizeof(length));
    if (length < 22 || length > data.size())
      return false;
    cpu |= data.substr(0, 8) == std::string_view("MAINCPU\0", 8) && length == 53;
    memory |= data.substr(0, 7) == std::string_view("C64MEM\0", 7) && length == 65562;
    video |= data.substr(0, 7) == std::string_view("VIC-II\0", 7) && length == 1251;
    data.remove_prefix(length);
  }
  return cpu && memory && video && data.empty();
}

inline bool AmstradState(std::string_view data)
{
  return data.size() == 131328 && data.substr(0, 8) == "MV - SNA" &&
         data[16] == 3 && static_cast<unsigned char>(data[0x6b]) == 128 && !data[0x6c];
}

inline bool MsxState(std::string_view data)
{
  return data.size() == 1374198 && data.substr(0, 20) == "blueMSX - state  v 2" &&
         data.substr(32, 5) == std::string_view("MSX2\0", 5);
}

// Fuse SZX uses length-prefixed blocks. Require CPU registers and RAM,
// and reject a truncated final page even when a screenshot survived.
// XBMC-Emustation WinUAEX and AtariXLBox extract their first disk or
// cartridge to Z:. Do not confuse a CD, a disk or a second ZIP member
// with a cartridge, or trust a similarly named preview.
inline std::string ArchiveMember(std::string_view zip, const std::string& extension)
{
  if (zip.size() < 30 || zip.substr(0, 4) != "PK\x03\x04" || (zip[6] & 9))
    return {};
  const size_t length = static_cast<uint8_t>(zip[26]);
  if (zip[27] || length <= extension.size() || length > 42 || zip.size() < 30 + length)
    return {};
  const std::string member(zip.substr(30, length));
  if (member.find_first_of("\\/:") != member.npos || member.find('\0') != member.npos ||
      Lower(member.substr(length - extension.size())) != extension)
    return {};
  return "Z:\\" + member;
}

inline bool AmigaState(std::string_view state, std::string_view disk, std::string_view zip)
{
  auto name = ArchiveMember(zip, ".adf");
  if (name.empty() || disk.size() != 10264 || state.size() < 32 ||
      state.substr(0, 4) != "ASF " || state.substr(16, 3) != "UAE" ||
      state.substr(state.size() - 8) != std::string_view("END \0\0\0\0", 8))
    return false;
  name.push_back('\0');
  if (disk.substr(0, name.size()) != name)
    return false;
  bool cpu = false, ram = false, floppy = false;
  size_t pos = 0;
  while (pos < state.size() - 8)
  {
    const auto block = state.substr(pos, state.size() - 8 - pos);
    if (block.size() < 8)
      return false;
    size_t size = 0;
    for (unsigned i = 4; i < 8; ++i)
      size = (size << 8) | static_cast<uint8_t>(block[i]);
    if (size < 8 || size > block.size())
      return false;
    const auto id = block.substr(0, 4);
    if (id == "CPU ") cpu = true;
    if (id == "CRAM" && size >= 524300) ram = true;
    if (id == "DSK0")
    {
      if (floppy || size < 28 + name.size() || block.substr(28, name.size()) != name)
        return false;
      // WinUAEX records the disk CRC in big endian, ZIP in little endian.
      for (unsigned i = 0; i < 4; ++i)
        if (block[24 + i] != zip[17 - i])
          return false;
      floppy = true;
    }
    // This build adds four padding bytes even for an aligned block.
    pos += size + 4 - (size % 4);
  }
  return pos == state.size() - 8 && cpu && ram && floppy;
}

inline bool Atari5200State(const Snapshot& state, std::string_view zip)
{
  const auto name = ArchiveMember(zip, ".bin");
  const auto& h = state.header;
  return !name.empty() && state.bytes == 131370 + name.size() &&
         !std::memcmp(h.data(), "ATARI800\x04\x01\x01\x04", 12) &&
         h[40] == name.size() && !h[41] && !std::memcmp(h.data() + 42, name.data(), name.size());
}

inline bool SpectrumState(std::string_view data)
{
  if (data.size() < 8 || data.substr(0, 6) != "ZXST\x01\x03")
    return false;
  data.remove_prefix(8);
  bool cpu = false, ram = false;
  while (data.size() >= 8)
  {
    uint32_t size{};
    std::memcpy(&size, data.data() + 4, sizeof(size));
    if (size > data.size() - 8)
      return false;
    const auto tag = data.substr(0, 4);
    cpu |= tag == "Z80R" && size == 37;
    ram |= tag == "RAMP" && size >= 3;
    data.remove_prefix(8 + size);
  }
  return cpu && ram && data.empty();
}

inline bool SharpState(const Snapshot& snapshot)
{
  // Restrict to the tested memory layout. The CoinOPS image writes
  // a larger snapshot with a similar prefix, even on a failed disk boot.
  return snapshot.bytes == 10359187 &&
         !std::memcmp(snapshot.header.data(), "\x0d\0\0\0", 4) &&
         !std::memcmp(snapshot.header.data() + 12, "\x98\x09\x04\0\x6c\xdc\x02\0", 8);
}

inline bool MasterSystemState(std::string_view data)
{
  return data.size() == 81302 && data.substr(0, 16) == "GENPLUS-GX 1.7.5";
}

inline bool AtariCartridge(std::string_view data, const Cartridge& cartridge, bool standalone = false)
{
  return data.size() == (standalone ? 464635u : 464596u) &&
         std::any_of(cartridge.begin(), cartridge.end(), [](uint8_t byte) { return byte; }) &&
         !std::memcmp(data.data() + 1002, cartridge.data(), cartridge.size());
}

inline bool AtariStState(const Snapshot& state)
{
  return state.bytes == 9584204 && !std::memcmp(state.header.data(), "0.5  \0\0\0", 8);
}

inline bool GenPlusState(std::string_view bytes)
{
  return bytes.size() == 144397 && bytes.substr(0, 16) == "GENPLUS-GX 1.7.6";
}

inline bool GenesisState(const std::string& bytes, size_t expected = 140408)
{
  return bytes.size() == expected && expected >= 5 && !std::memcmp(bytes.data(), "GST@\xe0", 5);
}

// NeoPop appends the first 64 cartridge bytes, including the product ID,
// version, model and title. A same-named ROM revision must not reuse it.
inline bool NeoPopState(const std::string& bytes, const Cartridge& cartridge)
{
  return bytes.size() == 49648 && !std::memcmp(bytes.data(), "P\0\0\0", 4) &&
         !std::memcmp(cartridge.data(), "COPYRIGHT BY SNK", 16) &&
         !std::memcmp(bytes.data() + bytes.size() - 64, cartridge.data(), 64);
}

inline bool ColecoState(const Snapshot& state)
{
  return state.bytes == 17518 && !std::memcmp(state.header.data(), "\x1fP\x0f\xf0", 4);
}

// Standalone builds already keep their states on a separate drive.
// Rebase D: resources (especially the menu skin) in the private copy.
// Never move the state directory or write back to the installed INI.
inline std::string PrivateSettings(std::string ini, const std::string& directory,
                                   const std::string& expectedRoot)
{
  const auto saveRoot = expectedRoot.substr(0, 3) == "D:\\"
                            ? directory + expectedRoot.substr(3) : expectedRoot;
  if (!Local(directory) || directory.back() != '\\' ||
      SaveDirectory(ini) != expectedRoot || !Local(saveRoot) ||
      Value(ini, "[GENERAL]", "auto_load_save_state") != "0")
    return {};
  constexpr std::string_view field = "\nauto_load_save_state=";
  const auto load = ini.find(field);
  if (load == std::string::npos)
    return {};
  ini[load + field.size()] = '1';
  for (size_t start = 0; start < ini.size();)
  {
    const auto end = ini.find('\n', start);
    const auto equal = ini.find('=', start);
    if (equal < end && Lower(ini.substr(equal + 1, 3)) == "d:\\")
    {
      const auto last = ini.find_first_of("\r\n", equal + 1);
      const auto path = directory + ini.substr(equal + 4, last - (equal + 4));
      if (!Local(path) || path.size() >= 99)
        return {};
      ini.replace(equal + 1, 3, directory);
    }
    const auto next = ini.find('\n', start);
    if (next == std::string::npos)
      break;
    start = next + 1;
  }
  return SaveDirectory(ini) == saveRoot &&
         Value(ini, "[GENERAL]", "auto_load_save_state") == "1" ? ini : "";
}

struct LatestProfile
{
  Profile core;
  const char* title;
  const char* saves;
  size_t settingsSize;
  bool nestedIni{false};
};

constexpr LatestProfile LATEST[] = {
    {{"default.xbe", "MednafenNES", "mednafenx_nes.ini", 0xff3306c4},
     "MednafenX-NES", "E:\\SAVES\\MEDNAFENX_NES", 2154},
    {{"default.xbe", "XBoyAdvance", "xboyadvance.ini", 0xcc892092},
     "XBoyAdvance", "E:\\SAVES\\XBOYADVANCE", 620},
    {{"default.xbe", "NeoGensPlusGX", "neogensplusgx.ini", 0x76498ea0},
     "NeoGensPlusGX", "E:\\SAVES\\NEOGENSPLUSGX", 200},
    {{"default.xbe", "NeoGenesis", "neogenesis.ini", 0xc5d0ac92},
     "NeoGenesis", "E:\\SAVES\\NEOGENESIS", 196},
    {{"default.xbe", "Snes9xBox6", "snes9xbox.ini", 0x685452c2},
     "SNES9XBox v6b08", "D:\\SAVES\\SNES9XBOX", 392},
    {{"default.xbe", "MEDNAFENX_PCE", "mednafenx_pce.ini", 0x090f0436},
     "MednafenX-PCE", "D:\\SAVES\\MEDNAFENX_PCE", 2154, true},
    {{"default.xbe", "GameBoy", "xboyadvance.ini", 0x2c1edcf4},
     "XBoyAdvance", "D:\\SAVES\\XBOYADVANCE", 620},
    {{"default.xbe", "MasterSystem", "neogensplusgx.ini", 0x0d4ff659},
     "NeoGensPlusGX", "D:\\SAVES\\NEOGENSPLUSGX", 196},
};

inline const LatestProfile* LatestCore(uint32_t checksum)
{
  for (const auto& entry : LATEST)
    if (entry.core.checksum == checksum)
      return &entry;
  return nullptr;
}

inline bool DefaultSlot(const LatestProfile& entry, const std::string& settings)
{
  if (entry.core.checksum == 0x685452c2)
    return settings.size() == entry.settingsSize &&
           settings.compare(settings.size() - 16, 16, "\0\0\0\0\0\0\0\0\1\0\0\0\1\0\0\0", 16) == 0;
  if (entry.core.checksum == 0x76498ea0)
    return settings.size() == entry.settingsSize &&
           settings.compare(settings.size() - 12, 12, "\0\0\0\0\0\0\0\0\2\0\0\0", 12) == 0;
  return settings.size() == entry.settingsSize &&
         settings.compare(settings.size() - 4, 4, "\0\0\0\0", 4) == 0;
}

enum class Format
{
  Guided, Nes, Gb, Gba, Snes, Genesis, Pce, Coleco, Pocket, C64, Msx, Amstrad, AtariSt, Sega32X, SegaCd, Atari2600,
  MednafenNes, XBoy, Pcsx, Snes6, GenPlus, NeoGenesis, MednafenPce, MasterSystem,
  Z26, Spectrum, Sharp, Amiga, Atari5200, Unsupported
};

inline Format Identify(const std::string& name, const std::string& file,
                       const std::string& config)
{
  // The sampled Amiga and X68000 cores wrote snapshots during a failed
  // boot. Those files and pictures are insufficient evidence of a game.
  if (name == "amiga.xbe" || name == "x68000.xbe" || name == "smscore.xbe" ||
      name == "psxcore.xbe" || name == "spectrum.xbe" ||
      name == "doscore.xbe" || config == "dosxbox.ini")
    return Format::Unsupported;
  if (name == "default.xbe")
  {
    if (config == "atarixlbox.ini") return Format::Atari5200;
    if (config == "winuaex_mm.ini") return Format::Amiga;
    if (config == "x68000x.ini") return Format::Sharp;
    if (config == "xspectrum.ini") return Format::Spectrum;
    if (config == "z26x.ini") return Format::Z26;
    if (config == "neogensplusgx.ini" && (file.find("sms_") == 0 ||
        (file.size() > 4 && file.substr(file.size() - 4) == ".sms")))
      return Format::MasterSystem;
    if (config == "mednafenx_pce.ini" && file.size() > 4 &&
        (file.substr(file.size() - 4) == ".pce" || file.substr(file.size() - 4) == ".zip"))
      return Format::MednafenPce;
    const auto dot = file.rfind('.');
    if (dot != std::string::npos)
    {
      const auto extension = file.substr(dot);
      if (extension == ".bin" || extension == ".md" || extension == ".gen")
      {
        if (config == "neogensplusgx.ini") return Format::GenPlus;
        if (config == "neogenesis.ini") return Format::NeoGenesis;
      }
    }
    if (config == "pcsx.ini") return Format::Pcsx;
    if (config == "snes9xbox.ini") return Format::Snes6;
    if (config == "mednafenx_nes.ini") return Format::MednafenNes;
    if (config == "xboyadvance.ini") return Format::XBoy;
  }
  if (name == "nescore.xbe") return Format::Nes;
  if (name == "gbcore.xbe") return Format::Gb;
  if (name == "gbacore.xbe") return Format::Gba;
  if (name == "snescore.xbe") return Format::Snes;
  if (name == "megadrivecore.xbe" && file.find("mdrive_") == 0) return Format::Genesis;
  if (name == "megadrivecore.xbe" && file.find("mdrive32x_") == 0) return Format::Sega32X;
  if (name == "megadrivecore.xbe" && file.find("mdrivecd_") == 0) return Format::SegaCd;
  if (name == "a26.xbe") return Format::Atari2600;
  if (name == "atarist.xbe") return Format::AtariSt;
  if (name == "pcecore.xbe" && file.find("pce_") == 0) return Format::Pce;
  if (name == "col.xbe") return Format::Coleco;
  if (name == "neopop.xbe") return Format::Pocket;
  if (name == "c64.xbe") return Format::C64;
  if (name == "msx.xbe") return Format::Msx;
  if (name == "amstrad.xbe") return Format::Amstrad;
  return Format::Guided;
}

inline std::string SlotFile(const std::string& base, Format format, int index, bool picture)
{
  if (index < 0 || index > 9 || format == Format::Unsupported)
    return {};
  const bool modern = format == Format::Snes6 || format == Format::GenPlus ||
                      format == Format::MasterSystem;
  const char family = format == Format::Pcsx ? 'u' : modern ? 't' : 's';
  return base + "." + family + (picture ? 'p' : 't') + std::to_string(index);
}

// Only these snapshots were observed restoring the newest numbered file.
// Relative launch mode is supported by the original NeoGenesis route.
inline bool SupportsLatest(Format format, bool absolute, bool advance, bool onlyFirst = false)
{
  if (format == Format::NeoGenesis)
    return true;
  if (format == Format::MednafenPce || format == Format::MasterSystem ||
      (format == Format::XBoy && !advance))
    return absolute && onlyFirst;
  return absolute && (format == Format::MednafenNes || format == Format::Snes6 ||
                      format == Format::GenPlus || (format == Format::XBoy && advance));
}

inline bool CanPickLatest(size_t found, size_t accepted, int64_t newest, int64_t second)
{
  return found == accepted && found > 0 && newest > 0 &&
         (found == 1 || (second > 0 && newest > second));
}

inline bool Automatic(Method method, int choice, int latest)
{
  return choice > 0 && choice <= 10 && choice == latest &&
         (method == Method::Latest || (method == Method::Automatic && choice == 1));
}

inline bool CanResumeSlot(Method method, int number, int latest)
{
  return number > 0 && (method == Method::Snes || Automatic(method, number, latest));
}
} // namespace KODI::GAME::XPORT
