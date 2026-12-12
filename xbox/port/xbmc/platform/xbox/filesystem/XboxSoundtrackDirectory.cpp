// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxSoundtrackDirectory.h"
#include "FileItem.h"
#include "URL.h"
#include "filesystem/File.h"
#include "music/tags/MusicInfoTag.h"
#include "utils/CharsetConverter.h"
#include "utils/StringUtils.h"
#include "utils/Variant.h"
#include <array>
#include <cstring>

namespace
{
constexpr char MusicPath[] = "E:\\TDATA\\fffe0000\\music\\";
using Block = std::array<unsigned char, 512>;
uint32_t Word(const Block& record, size_t offset)
{
  uint32_t value;
  std::memcpy(&value, record.data() + offset, sizeof(value));
  return value;
}
std::string Name(const Block& record, size_t offset, size_t length)
{
  std::u16string wide;
  for (size_t i = 0; i < length; ++i)
  {
    char16_t c;
    std::memcpy(&c, record.data() + offset + i * 2, sizeof(c));
    if (!c) break;
    wide.push_back(c);
  }
  std::string name;
  CCharsetConverter::utf16LEtoUTF8(wide, name);
  return name;
}
bool ReadBlock(XFILE::CFile& file, int64_t index, Block& block)
{
  const int64_t pos = index * static_cast<int64_t>(block.size());
  return pos <= file.GetLength() - static_cast<int64_t>(block.size()) &&
         file.Seek(pos) == pos && file.Read(block.data(), block.size()) == sizeof(block);
}
bool Open(XFILE::CFile& file, Block& header)
{
  return file.Open(std::string(MusicPath) + "ST.DB") && ReadBlock(file, 0, header) &&
         Word(header, 0) == 1 && Word(header, 4) <= 100;
}
}

bool XFILE::CXboxSoundtrackDirectory::HasAlbums()
{
  CFile file;
  Block header, album;
  if (!Open(file, header)) return false;
  for (uint32_t i = 0; i < Word(header, 4); ++i)
  {
    if (!ReadBlock(file, 1 + i, album) || Word(album, 0) != 0x21371)
      return false;
    const auto count = Word(album, 8);
    if (Word(album, 4) <= 0xffff && count > 0 && count <= 500)
      return true;
  }
  return false;
}

bool XFILE::CXboxSoundtrackDirectory::GetDirectory(const CURL& url, CFileItemList& items)
{
  CFile file;
  Block header, album, group;
  if (url.GetHostName() != "albums" || !Open(file, header)) return false;
  const auto requested = url.GetFileName();
  for (uint32_t i = 0; i < Word(header, 4); ++i)
  {
    if (!ReadBlock(file, 1 + i, album) || Word(album, 0) != 0x21371) return false;
    const auto id = Word(album, 4);
    const auto count = Word(album, 8);
    if (id > 0xffff || count > 500) return false;
    if (!count) continue;
    const auto folder = StringUtils::Format("{:04x}", id);
    if (!requested.empty() && requested != folder + "/" && requested != folder) continue;
    const auto title = Name(album, 352, 64);
    if (requested.empty())
    {
      auto item = std::make_shared<CFileItem>(Root + folder + "/", true);
      item->SetLabel(title.empty() ? folder : title);
      item->SetLabelPreformatted(true);
      items.Add(item);
      continue;
    }
    uint32_t trackNumber = 0;
    // A group has six slots. A removed song can leave an empty slot before a live one.
    const uint32_t slots = ((count + 5) / 6) * 6;
    for (uint32_t index = 0; index < slots && trackNumber < count; ++index)
    {
      const auto slot = index % 6;
      if (!slot)
      {
        const auto number = Word(album, 12 + 4 * (index / 6));
        if (!ReadBlock(file, 101LL + number, group) || Word(group, 0) != 0x31073 ||
            Word(group, 4) != id) return false;
      }
      const auto song = Word(group, 16 + 4 * slot);
      const auto path = StringUtils::Format("{}{}\\{:08x}.wma", MusicPath, folder, song);
      const auto label = Name(group, 64 + 64 * slot, 32);
      const auto duration = Word(group, 40 + 4 * slot);
      if (!song && !duration && label.empty())
        continue;
      auto item = std::make_shared<CFileItem>(path, false);
      item->SetLabel(label.empty() ? StringUtils::Format("{:08x}", song) : label);
      item->SetLabelPreformatted(true);
      // Renaming or deleting this numbered WMA alone would break the system database.
      item->SetProperty("xbox.soundtrack", true);
      auto* tag = item->GetMusicInfoTag();
      tag->SetTitle(item->GetLabel());
      tag->SetAlbum(title);
      tag->SetTrackNumber(++trackNumber);
      tag->SetDuration(duration / 1000);
      tag->SetLoaded(true);
      items.Add(item);
    }
    return true;
  }
  return requested.empty();
}
