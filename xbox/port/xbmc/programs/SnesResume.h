// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "utils/log.h"
#include "GameSaveDialog.h"
#include "dialogs/GUIDialogSelect.h"
#include "filesystem/File.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <zlib.h>

namespace KODI::GAME::SNES
{


inline std::string SaveBase(const std::string& path)
{
  std::string name = URIUtils::GetFileName(path);
  const auto extension = name.rfind('.');
  if (extension == std::string::npos)
    return {};
  name.resize(extension);
  if (name.empty() || name == "." || name == ".." || name.size() > 38 ||
      name.find_first_of("\\/:") != std::string::npos)
    return {};
  return "E:\\SAVES\\SNES9XBOX\\" + name + "\\" + name;
}

// The 1.53 .ttN is a gzip snapshot. Check its CRC and embedded ROM name,
// not the wall's merged display title. Bound both input and expanded data.
inline bool Matches(const std::string& file, const std::string& rom)
{
  XFILE::CFile input;
  if (!input.Open(file) || input.GetLength() <= 0 || input.GetLength() > 1024 * 1024)
    return false;
  z_stream z{};
  if (inflateInit2(&z, MAX_WBITS + 16) != Z_OK)
    return false;
  std::array<uint8_t, 4096> chunk;
  std::array<uint8_t, 4096> decoded;
  std::string header;
  int result = Z_OK;
  while (result == Z_OK && z.total_out <= 1024 * 1024)
  {
    if (!z.avail_in)
    {
      const auto n = input.Read(chunk.data(), chunk.size());
      if (n <= 0)
        break;
      z.next_in = chunk.data();
      z.avail_in = n;
    }
    z.next_out = decoded.data();
    z.avail_out = decoded.size();
    result = inflate(&z, Z_NO_FLUSH);
    if (header.size() < 512)
      header.append(reinterpret_cast<const char*>(decoded.data()), decoded.size() - z.avail_out);
  }
  const auto length = z.total_out;
  inflateEnd(&z);
  const auto expected = StringUtils::Format("#!s9xsnp:0006\nNAM:{:06}:{}", rom.size() + 1, rom);
  return result == Z_STREAM_END && length >= 256 * 1024 && length <= 1024 * 1024 &&
         header.size() > expected.size() && header[expected.size()] == '\0' &&
         StringUtils::StartsWithNoCase(header, expected);
}

// XPort/Madmab SNES9XBox v6 1.53 on this console. The emulator's
// configuration UI writes the one-based slot at byte 376, zero for Off.
// Do not assume that other ports, builds, or alternate cores share this ABI.
constexpr char ROOT[] = "E:\\SAVES\\SNES9XBOX\\";
constexpr char PENDING[] = "E:\\SAVES\\SNES9XBOX\\kodi-resume.pending";
constexpr size_t AUTOLOAD = 376;
using Config = std::array<uint8_t, 380>;

template<class Buffer>
bool ReadExact(const std::string& file, Buffer& data)
{
  XFILE::CFile input;
  return input.Open(file) && input.GetLength() == static_cast<int64_t>(data.size()) &&
         input.Read(data.data(), data.size()) == static_cast<ssize_t>(data.size());
}

inline bool Supported(const std::string& base, const std::string& emulator)
{
  Config settings;
  if (!ReadExact(base + ".stg", settings) || settings[372] != 1 ||
      settings[373] || settings[374] || settings[375] || settings[AUTOLOAD] > 11 ||
      settings[377] || settings[378] || settings[379])
    return false;
  XFILE::CFile exe;
  std::array<uint8_t, 4096> header;
  if (!exe.Open(emulator) || exe.GetLength() != 4628480 ||
      exe.Read(header.data(), header.size()) != header.size() ||
      crc32(0, header.data(), header.size()) != 0xae92edea)
    return false;
  XFILE::CFile ini;
  if (!ini.Open(std::string(ROOT) + "snes9xbox.ini") || ini.GetLength() <= 0 ||
      ini.GetLength() > 128 * 1024)
    return false;
  std::string options(ini.GetLength(), '\0');
  if (ini.Read(options.data(), options.size()) != static_cast<ssize_t>(options.size()))
    return false;
  StringUtils::Replace(options, "\r", "");
  return options.find("\nauto_load_save_state=0\n") != std::string::npos &&
         options.find("\nsave_dir=E:\\SAVES\\SNES9XBOX\n") != std::string::npos;
}

inline bool WriteSlot(const std::string& file, Config original, uint8_t target)
{
  HANDLE handle = CreateFile(file.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (handle == INVALID_HANDLE_VALUE)
  {
    CLog::Log(LOGERROR, "SNES9XBox settings open failed {}", GetLastError());
    return false;
  }
  Config current;
  DWORD count{};
  LARGE_INTEGER offset{}, length{};
  offset.QuadPart = AUTOLOAD;
  const bool ok = GetFileSizeEx(handle, &length) && length.QuadPart == original.size() &&
                  ReadFile(handle, current.data(), current.size(), &count, nullptr) &&
                  count == current.size() && current == original &&
                  SetFilePointerEx(handle, offset, &length, FILE_BEGIN) &&
                  WriteFile(handle, &target, 1, &count, nullptr) && count == 1;
  if (!ok)
    CLog::Log(LOGERROR, "SNES9XBox settings update failed {} {}", GetLastError(), count);
  CloseHandle(handle);
  if (!ok)
    return false;
  original[AUTOLOAD] = target;
  Config check;
  return ReadExact(file, check) && original == check;
}

// Persist the previous choice before launching another executable. Recovery
// touches only this game's autoload field, never the state or battery save.
inline bool Restore()
{
  if (!XFILE::CFile::Exists(PENDING))
    return true;
  std::array<uint8_t, 40> record{};
  if (!ReadExact(PENDING, record) || record[0] > 11 || record[1] > 10)
    return false;
  std::string name(reinterpret_cast<char*>(record.data() + 2), 38);
  name.resize(std::strlen(name.c_str()));
  const auto base = SaveBase(name + ".sfc");
  if (base.empty() || base != std::string(ROOT) + name + "\\" + name)
    return false;
  Config current;
  if (!ReadExact(base + ".stg", current))
    return false;
  if (current[AUTOLOAD] == record[1] && !WriteSlot(base + ".stg", current, record[0]))
    return false;
  return XFILE::CFile::Delete(PENDING);
}

inline bool Prepare(const std::string& path, const std::string& emulator, int slot)
{
  const auto base = SaveBase(path);
  Config current;
  if (!Restore() || base.empty() || !Supported(base, emulator) ||
      !ReadExact(base + ".stg", current) || slot < 0 || slot > 10)
    return false;
  if (slot && !Matches(base + ".tt" + std::to_string(slot - 1),
                       "D:\\snesroms\\" + URIUtils::GetFileName(path)))
    return false;
  if (current[AUTOLOAD] == slot)
    return true;
  std::array<uint8_t, 40> record{current[AUTOLOAD], static_cast<uint8_t>(slot)};
  const auto name = URIUtils::GetFileName(base);
  std::memcpy(record.data() + 2, name.data(), name.size());
  XFILE::CFile journal;
  if (!journal.OpenForWrite(PENDING, true) || journal.Write(record.data(), record.size()) != record.size())
    return false;
  journal.Flush();
  journal.Close();
  auto check = record;
  check.fill(0);
  if (!ReadExact(PENDING, check) || check != record)
  {
    CLog::Log(LOGERROR, "SNES9XBox recovery record verification failed");
    return false;
  }
  return WriteSlot(base + ".stg", current, slot);
}

inline std::vector<GameSaveSlot> FindSlots(const std::string& path, const std::string& emulator)
{
  std::vector<GameSaveSlot> slots;
  const auto base = SaveBase(path);
  struct __stat64 info{};
  if (base.empty() ||
      !StringUtils::EqualsNoCase(URIUtils::GetDirectory(path), URIUtils::GetDirectory(emulator) + "snesroms\\") ||
      !Supported(base, emulator))
    return slots;
  const auto rom = "D:\\snesroms\\" + URIUtils::GetFileName(path);
  for (int i = 0; i < 10; ++i)
  {
    const auto state = base + ".tt" + std::to_string(i);
    if (XFILE::CFile::Stat(state, &info) != 0 || !Matches(state, rom))
      continue;
    const auto picture = base + ".tp" + std::to_string(i);
    slots.push_back({i + 1, info.st_mtime, XFILE::CFile::Exists(picture) ? picture : ""});
  }
  std::stable_sort(slots.begin(), slots.end(),
                   [](const GameSaveSlot& a, const GameSaveSlot& b) { return a.modified > b.modified; });
  return slots;
}

} // namespace KODI::GAME::SNES
