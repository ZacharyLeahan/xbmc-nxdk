// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "GameSaveDialog.h"
#include "filesystem/File.h"
#include "utils/URIUtils.h"

#include <array>
#include <cstring>
#include <memory>
#include <windows.h>
#include <zlib.h>

namespace KODI::GAME::XPORT
{
struct Request
{
  Method method{Method::None};
  Format format{Format::Guided};
  std::vector<GameSaveSlot> slots;
  std::string isolatedIni;
  uint32_t checksum{};
};

inline std::string Read(const std::string& path, int maxBytes = 131072)
{
  XFILE::CFile file;
  if (!file.Open(path) || file.GetLength() <= 0 || file.GetLength() > maxBytes)
    return {};
  std::string data(file.GetLength(), '\0');
  if (file.Read(data.data(), data.size()) != static_cast<ssize_t>(data.size()))
    return {};
  return data;
}

inline std::string ZipHeader(const std::string& path)
{
  XFILE::CFile file;
  std::string bytes(72, '\0');
  if (!file.Open(path) || file.Read(bytes.data(), bytes.size()) != static_cast<ssize_t>(bytes.size()))
    return {};
  return bytes;
}

inline uint32_t Fingerprint(const std::string& path, bool full = false)
{
  XFILE::CFile input;
  if (!input.Open(path) || input.GetLength() < 4096 || (full && input.GetLength() > 16 * 1024 * 1024))
    return 0;
  auto buffer = std::make_unique<uint8_t[]>(32768);
  int64_t left = full ? input.GetLength() : 4096;
  uint32_t hash = 0;
  while (left)
  {
    const auto count = std::min<int64_t>(left, 32768);
    if (input.Read(buffer.get(), count) != count)
      return 0;
    hash = crc32(hash, buffer.get(), count);
    left -= count;
  }
  return hash;
}

// Only use the shared E: directory for known builds without a local INI.
// A similarly named default.xbe in another directory is not a profile.
inline std::string Standalone(const std::string& emulator)
{
  struct __stat64 info{};
  if (XFILE::CFile::Stat(emulator, &info) != 0)
    return {};
  return Configuration(Fingerprint(emulator), info.st_size, URIUtils::GetDirectory(emulator));
}

// The stock GB core stores 15 title bytes, GBA stores 16 including game
// code. Read the first member only. Unsupported archives get no auto-load.
inline Cartridge ReadCartridge(const std::string& path)
{
  XFILE::CFile file;
  Cartridge header{};
  if (!file.Open(path) || file.Read(header.data(), header.size()) != header.size())
    return {};
  if (std::memcmp(header.data(), "PK\x03\x04", 4))
    return header;
  const int start = 30 + header[26] + 256 * header[27] + header[28] + 256 * header[29];
  if ((header[6] & 1) || header[9] || file.Seek(start) != start)
    return {};
  if (header[8] == 0)
    return file.Read(header.data(), header.size()) == header.size() ? header : Cartridge{};
  if (header[8] != 8)
    return {};
  auto buffer = std::make_unique<uint8_t[]>(8192);
  const auto count = file.Read(buffer.get(), 8192);
  z_stream z{};
  if (count <= 0 || inflateInit2(&z, -MAX_WBITS) != Z_OK)
    return {};
  z.next_in = buffer.get();
  z.avail_in = count;
  z.next_out = header.data();
  z.avail_out = header.size();
  const auto status = inflate(&z, Z_NO_FLUSH);
  const bool ok = status == Z_OK && !z.avail_out;
  inflateEnd(&z);
  return ok ? header : Cartridge{};
}

// MAMEoXtras uses nvram and autobootsaves as its two state search paths.
// Never create an autoboot file. It would override future normal launches.
inline Request FindMame(const std::string& rom, const std::string& emulator,
                        const std::string& mode)
{
  Request request;
  const auto dir = URIUtils::GetDirectory(emulator);
  auto driver = Lower(URIUtils::GetFileName(rom));
  if (!Local(rom) || !Local(emulator) || Lower(URIUtils::GetFileName(emulator)) != "mameox.xbe" ||
      !URIUtils::HasExtension(driver, ".zip") ||
      Lower(rom) != Lower(dir) + "roms\\" + driver)
    return {};
  URIUtils::RemoveExtension(driver);
  if (!MAME::SupportsRestore(driver, mode))
    return {};
  struct __stat64 info{};
  if (XFILE::CFile::Stat(emulator, &info) || info.st_size != 44048384 ||
      Fingerprint(emulator) != 0x350193c4)
    return {};
  for (const char* folder : {"nvram\\", "autobootsaves\\"})
    if (XFILE::CFile::Exists(dir + folder + driver + "-autoboot.sta"))
      return {};
  for (int i = 0; i < 4; ++i)
  {
    const auto name = driver + "-" + std::to_string(i) + ".sta";
    for (const char* folder : {"nvram\\", "autobootsaves\\"})
    {
      XFILE::CFile state;
      const auto path = dir + folder + name;
      if (XFILE::CFile::Stat(path, &info))
        continue;
      std::string header(24, '\0');
      if (info.st_size > 64 && state.Open(path) &&
          state.Read(header.data(), header.size()) == static_cast<ssize_t>(header.size()) &&
          MAME::VerifiedState(header, driver, info.st_size))
        request.slots.push_back({i + 1, info.st_mtime, {}});
      break;
    }
  }
  std::stable_sort(request.slots.begin(), request.slots.end(),
                   [](const auto& a, const auto& b) { return a.modified > b.modified; });
  if (!request.slots.empty())
    request.method = Method::Mame;
  return request;
}

inline std::string Preview(const std::string& file)
{
  XFILE::CFile image;
  std::array<uint8_t, 24> data{};
  if (!image.Open(file) || image.GetLength() > 2 * 1024 * 1024 ||
      image.Read(data.data(), data.size()) != data.size() ||
      std::memcmp(data.data(), "\x89PNG\r\n\x1a\n", 8) ||
      std::memcmp(data.data() + 12, "IHDR", 4))
    return {};
  for (int i : {16, 20})
    if (data[i] || data[i + 1] || data[i + 2] > 3 || (!data[i + 2] && !data[i + 3]))
      return {};
  return file;
}

inline bool Store(const std::string& path, const std::string& value)
{
  XFILE::CFile output;
  if (value.empty() || !output.OpenForWrite(path, true) ||
      output.Write(value.data(), value.size()) != static_cast<ssize_t>(value.size()))
    return false;
  output.Close();
  return Read(path) == value;
}

// Some cores open fixed paths on D: even when given an absolute ROM.
// Keep the verified local dependencies in the same owned cache as the XBE.
inline bool Resources(Format format, const std::string& directory, const std::string& cache = {})
{
  if (format != Format::Sega32X && format != Format::SegaCd)
    return true;
  auto copy = [&](const char* file, size_t size, uint32_t crc) {
    const auto relative = std::string("bios\\") + file;
    const auto data = Read(directory + relative, size);
    if (data.size() != size ||
        crc32(0, reinterpret_cast<const Bytef*>(data.data()), size) != crc)
      return false;
    if (cache.empty())
      return true;
    CreateDirectoryA((cache + "\\bios").c_str(), nullptr);
    const auto target = cache + "\\" + relative;
    return Read(target, size) == data || Store(target, data);
  };
  if (format == Format::SegaCd)
    return copy("mcd2_200.bin", 131072, 0xd344f125) &&
           copy("mcd_101.bin", 131072, 0x9d2da8f2) &&
           copy("scd2_200.bin", 131072, 0x9f6f6276) &&
           copy("scd_110.bin", 131072, 0xc6d10268);
  return copy("32x_g_bios.bin", 256, 0x5c12eae8) &&
         copy("32x_m_bios.bin", 2048, 0xdd9c46b8) &&
         copy("32x_s_bios.bin", 1024, 0xbfda1fe5);
}

inline Request Find(const std::string& rom, const std::string& emulator, bool pointer, bool absolute)
{
  const auto name = Lower(URIUtils::GetFileName(emulator));
  const auto directory = URIUtils::GetDirectory(emulator);
  const auto* core = Core(name);
  if ((!core && name != "default.xbe") || (core && !pointer) || !Local(emulator))
    return {};
  const auto config = core ? directory + "saves\\" + core->folder + "\\" + core->ini
                           : Standalone(emulator);
  if (config.empty())
    return {};
  const auto ini = Read(config);
  const auto base = Base(SaveDirectory(ini), directory, rom);
  if (base.empty() || Value(ini, "[GENERAL]", "auto_load_save_state") != "0" ||
      !XFILE::CFile::Exists(base + ".stg"))
    return {};
  const auto keys = XFILE::CFile::Exists(base + ".key") ? Read(base + ".key") : ini;
  Request request;
  const auto format = Identify(name, Lower(URIUtils::GetFileName(rom)),
                               Lower(URIUtils::GetFileName(config)));
  if (format == Format::Unsupported)
    return {};
  const auto configSize = format == Format::Pcsx ? Read(base + ".stg", 310).size() : 0;
  Cartridge cartridge{};
  bool readCartridge = false;
  bool allAdvance = true;
  bool other = false;
  size_t found = 0;
  for (int i = 0; i < 10; ++i)
  {
    const auto state = SlotFile(base, format, i, false);
    struct __stat64 info{};
    if (XFILE::CFile::Stat(state, &info) != 0)
      continue;
    ++found;
    other |= i != 0;
    if (info.st_size < 64 || info.st_size > 16 * 1024 * 1024)
      continue;
    const auto picture = Preview(SlotFile(base, format, i, true));
    if (!readCartridge && (format == Format::Gb || format == Format::Gba ||
                           format == Format::XBoy || format == Format::Pocket ||
                           format == Format::Atari2600 || format == Format::Z26))
    {
      cartridge = ReadCartridge(rom);
      readCartridge = true;
    }
    switch (format)
    {
      case Format::Amiga:
        if (picture.empty() || !AmigaState(Read(state, 2097152),
            Read(base + ".sd" + std::to_string(i), 10264), ZipHeader(rom))) continue;
        break;
      case Format::Atari5200:
        if (!Atari5200State(Decode(Read(state, 262144), 262144), ZipHeader(rom))) continue;
        break;
      case Format::MasterSystem:
        if (!MasterSystemState(Read(state, 81302))) continue;
        break;
      case Format::Z26:
        if (!AtariCartridge(Read(state, 464635), cartridge, true)) continue;
        break;
      case Format::Sharp:
        if (picture.empty() || !SharpState(Decode(Read(state, 2097152), 10359187))) continue;
        break;
      case Format::Spectrum:
        if (!SpectrumState(Read(state, 1048576))) continue;
        break;
      case Format::GenPlus:
        if (!GenPlusState(Read(state, 144397))) continue;
        break;
      case Format::NeoGenesis:
        if (!GenesisState(Read(state, 159700), 159700)) continue;
        break;
      case Format::MednafenPce:
      case Format::MednafenNes:
      case Format::Nes:
      case Format::Pce:
        if (!MednafenState(Read(state, 1048576), format == Format::Pce || format == Format::MednafenPce)) continue;
        break;
      case Format::Gb:
      case Format::Gba:
      case Format::XBoy:
      {
        const auto snapshot = Decode(Read(state, 2097152));
        if (!GameBoyState(snapshot, cartridge, format != Format::Gb))
        {
          if (format != Format::XBoy || !GameBoyState(snapshot, cartridge, false)) continue;
          allAdvance = false;
        }
        break;
      }
      case Format::Pocket:
        if (!NeoPopState(Read(state, 49648), cartridge)) continue;
        break;
      case Format::Coleco:
        if (!ColecoState(Decode(Read(state, 1048576)))) continue;
        break;
      case Format::Unsupported:
        continue;
      case Format::Pcsx:
        if (!PcsxState(Read(state, 2097152), configSize, URIUtils::GetFileName(rom))) continue;
        break;
      case Format::Snes6:
      case Format::Snes:
        if (!SnesState(Decode(Read(state, 1048576)), rom, directory, format == Format::Snes6))
          continue;
        break;
      case Format::Genesis:
        if (!GenesisState(Read(state, 140408))) continue;
        break;
      case Format::Atari2600:
        if (!AtariCartridge(Read(state, 464596), cartridge)) continue;
        break;
      case Format::SegaCd:
        if (!GenesisState(Read(state, 1389824), 1389824)) continue;
        break;
      case Format::Sega32X:
        if (!GenesisState(Read(state, 675584), 675584)) continue;
        break;
      case Format::AtariSt:
        if (!AtariStState(Decode(Read(state, 2097152), 9584204))) continue;
        break;
      case Format::C64:
        if (!ViceState(Read(state, 1048576))) continue;
        break;
      case Format::Msx:
        if (!MsxState(Read(state, 1374198))) continue;
        break;
      case Format::Amstrad:
        if (!AmstradState(Read(state, 131328))) continue;
        break;
      case Format::Guided:
        // Require an emulator-generated picture too when we cannot
        // recognize the format. Only offer in-emulator instructions.
        if (picture.empty()) continue;
        break;
    }
    request.slots.push_back({i + 1, info.st_mtime, picture});
  }
  if (request.slots.empty())
    return {};
  std::stable_sort(request.slots.begin(), request.slots.end(),
                   [](const auto& a, const auto& b) { return a.modified > b.modified; });
  request.method = Guide(keys, core != nullptr, !other);
  request.format = format;
  if (core && format != Format::Guided && Resources(format, directory))
    request.checksum = core->checksum;
  if (request.checksum && !other && rom.size() < 99 &&
      Fingerprint(emulator, true) == request.checksum)
  {
    request.isolatedIni = IsolatedIni(ini, directory, *core);
    if (!request.isolatedIni.empty())
      request.method = Method::Automatic;
  }
  // Refuse ambiguous FATX timestamps, rejected siblings and non-default slot fields.
  if (SupportsLatest(format, absolute, allAdvance, !other) && !pointer && rom.size() < 99 &&
      request.method == Method::RightStick &&
      CanPickLatest(found, request.slots.size(), request.slots[0].modified,
                    request.slots.size() > 1 ? request.slots[1].modified : 0))
  {
    const auto* entry = LatestCore(Fingerprint(emulator, true));
    // The two XBoy builds have different save roots and were exercised
    // with different cartridge families. Never borrow another build's rule.
    if (entry && (format != Format::XBoy || (entry->core.checksum == 0xcc892092) == allAdvance) &&
        Lower(URIUtils::GetFileName(config)) == entry->core.ini &&
        DefaultSlot(*entry, Read(base + ".stg", entry->settingsSize)))
    {
      request.isolatedIni = PrivateSettings(ini, directory, entry->saves);
      if (!request.isolatedIni.empty())
      {
        request.checksum = entry->core.checksum;
        request.method = Method::Latest;
      }
    }
  }
  return request;
}

// The CoinOPS core reads its INI relative to its own XBE, and follows
// save_dir for the actual snapshots. Cache a byte-identical executable with
// a private INI. A reset or a direct boot into another dashboard leaves the
// normal core untouched. Do not take over an existing, unmarked directory.
inline std::string Prepare(const std::string& rom, const std::string& emulator, const Request& request)
{
  const bool standalone = request.method == Method::Latest;
  const auto fresh = Find(rom, emulator, !standalone, standalone);
  if (!request.checksum || fresh.method != request.method || fresh.slots.empty() ||
      request.slots.empty() || fresh.slots.front().number != request.slots.front().number ||
      fresh.isolatedIni != request.isolatedIni ||
      fresh.slots.front().modified != request.slots.front().modified)
    return {};
  const auto drive = emulator.substr(0, 3);
  const auto* entry = LatestCore(fresh.checksum);
  const auto* profile = standalone && entry ? &entry->core : Core(URIUtils::GetFileName(emulator));
  if (!profile || fresh.checksum != request.checksum)
    return {};
  const auto cache = drive + "KodiResume" + profile->folder;
  const auto marker = cache + "\\owner.txt";
  const auto core = cache + "\\" + profile->executable;
  ULARGE_INTEGER available{};
  if (!GetDiskFreeSpaceExA(drive.c_str(), &available, nullptr, nullptr) ||
      available.QuadPart < 8 * 1024 * 1024)
    return {};
  const auto owner = std::string("Kodi Xbox ") + profile->folder + " resume v1";
  if (CreateDirectoryA(cache.c_str(), nullptr))
  {
    if (!Store(marker, owner))
      return {};
  }
  else if (Read(marker) != owner)
    return {};
  auto folder = cache;
  if (!standalone || (entry && entry->nestedIni))
  {
    CreateDirectoryA((cache + "\\saves").c_str(), nullptr);
    folder = cache + "\\saves\\" + profile->folder;
    CreateDirectoryA(folder.c_str(), nullptr);
  }
  if (Fingerprint(core, true) != fresh.checksum &&
      (!XFILE::CFile::Copy(emulator, core) || Fingerprint(core, true) != fresh.checksum))
    return {};
  if (!Resources(fresh.format, URIUtils::GetDirectory(emulator), cache))
    return {};
  if (!Store(folder + "\\" + profile->ini, fresh.isolatedIni) ||
      (!standalone && !Store(cache + "\\game.txt", rom)))
    return {};
  return core;
}
} // namespace KODI::GAME::XPORT
