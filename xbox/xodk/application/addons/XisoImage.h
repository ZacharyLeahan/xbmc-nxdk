// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace KODI::Xbox::Disc
{
inline std::string Fold(std::string value)
{
  for (char& c : value)
    if (c >= 'A' && c <= 'Z')
      c += 'a' - 'A';
  return value;
}

inline bool SafeName(const std::string& name)
{
  if (name.empty() || name.size() > 42 || name.back() == '.' || name.back() == ' ' ||
      name.front() == ' ' || name.find_first_of("\\/:*?\"<>|+,;=[]") != name.npos)
    return false;
  for (unsigned char c : name)
    if (c < 32 || c >= 127)
      return false;
  return true;
}

struct Summary
{
  uint64_t bytes{0};
  uint32_t files{0}, folders{0};
  size_t longest{0};
  std::string launcher;
};

// Treat .1.iso through .9.iso as a single byte stream. Offsets are absolute
// XDVDFS positions and a read may span a descriptor, table or payload split.
inline int PartNumber(const std::string& name)
{
  const auto n = name.size();
  if (n < 7 || name[n - 6] != '.' || Fold(name.substr(n - 4)) != ".iso" ||
      name[n - 5] < '1' || name[n - 5] > '9')
    return 0;
  return name[n - 5] - '0';
}

class Parts
{
public:
  void Add(uint64_t bytes)
  {
    if (!bytes || bytes > UINT32_MAX || ends.size() == 9)
      throw std::runtime_error("Invalid XISO part size or count.");
    ends.push_back(Size() + bytes);
  }
  uint64_t Size() const { return ends.empty() ? 0 : ends.back(); }

  template<typename Reader>
  void Read(uint64_t offset, void* buffer, size_t count, const Reader& read) const
  {
    if (offset > Size() || count > Size() - offset)
      throw std::runtime_error("Missing or truncated XISO part.");
    auto out = static_cast<unsigned char*>(buffer);
    size_t i = std::upper_bound(ends.begin(), ends.end(), offset) - ends.begin();
    while (count)
    {
      const uint64_t local = offset - (i ? ends[i - 1] : 0);
      const auto n = static_cast<size_t>(std::min<uint64_t>(count, ends[i] - offset));
      read(i, local, out, n);
      offset += n;
      out += n;
      count -= n;
      ++i;
    }
  }

private:
  std::vector<uint64_t> ends;
};

// Standalone reader for XDVDFS images. Traverse each directory's
// binary tree iteratively, bounding untrusted offsets before doing any I/O.
class Image
{
public:
  using Reader = std::function<void(uint64_t, void*, size_t)>;
  using Visitor = std::function<void(const std::string&, bool, uint64_t, uint32_t)>;

  Image(uint64_t length, Reader reader) : size(length), read(std::move(reader)) {}

  Summary Walk(const Visitor& visitor)
  {
    stats = {};
    directories.clear();
    std::array<unsigned char, 2048> descriptor{};
    constexpr char magic[] = "MICROSOFT*XBOX*MEDIA";
    Check(65536, descriptor.size());
    read(65536, descriptor.data(), descriptor.size());
    if (memcmp(descriptor.data(), magic, 20) || memcmp(descriptor.data() + 2028, magic, 20))
      throw std::runtime_error("Choose an XDVDFS Xbox disc image.");
    Directory("", U32(&descriptor[20]), U32(&descriptor[24]), 0, visitor);
    if (stats.launcher.empty())
      throw std::runtime_error("No root default.xbe in this image.");
    return stats;
  }

private:
  static uint32_t U16(const unsigned char* b) { return b[0] + (uint32_t(b[1]) << 8); }
  static uint32_t U32(const unsigned char* b) { return U16(b) + (U16(b + 2) << 16); }

  void Check(uint64_t offset, uint64_t length) const
  {
    if (offset > size || length > size - offset)
      throw std::runtime_error("Truncated or out-of-range XISO data.");
  }

  void Directory(const std::string& prefix, uint32_t sector, uint32_t length,
                 size_t depth, const Visitor& visitor)
  {
    constexpr uint64_t block = 2048;
    const auto base = block * sector;
    Check(base, length);
    if (!length)
      return;
    if (depth > 16 || length > 256 * 1024 || !directories.insert(sector).second)
      throw std::runtime_error("Unsupported XISO directory depth, size or cycle.");
    std::set<uint32_t> seen;
    std::set<std::string> names;
    std::vector<uint32_t> stack{0};
    while (!stack.empty())
    {
      const auto offset = stack.back();
      stack.pop_back();
      if (offset > length || length - offset < 14 || !seen.insert(offset).second ||
          seen.size() > 4096 || stats.files + stats.folders >= 65536)
        throw std::runtime_error("Invalid or oversized XISO file table.");
      unsigned char header[14];
      read(base + offset, header, sizeof(header));
      for (unsigned i : {0u, 2u})
        if (const auto child = U16(header + i))
          stack.push_back(child * 4);
      const auto address = U32(header + 4);
      const auto bytes = U32(header + 8);
      const bool folder = (header[12] & 0x10) != 0;
      if (!header[13] || header[13] > 42 || header[13] > length - offset - 14)
        throw std::runtime_error("Invalid XISO filename length.");
      std::string name(header[13], '\0');
      read(base + offset + 14, name.data(), name.size());
      if (!SafeName(name) || !names.insert(Fold(name)).second)
        throw std::runtime_error("A filename is unsafe, duplicated or incompatible with FATX.");
      const auto path = prefix + name;
      stats.longest = std::max(stats.longest, path.size());
      if (path.size() > 230)
        throw std::runtime_error("XISO path exceeds the Xbox limit.");
      Check(block * address, bytes);
      if (folder)
      {
        ++stats.folders;
        visitor(path, true, block * address, bytes);
        Directory(path + "\\", address, bytes, depth + 1, visitor);
      }
      else
      {
        ++stats.files;
        stats.bytes += bytes;
        if (stats.bytes > size)
          throw std::runtime_error("Overlapping or invalid XISO file data.");
        if (!depth && Fold(name) == "default.xbe")
        {
          char magic[4];
          if (bytes < 0x178)
            throw std::runtime_error("Incomplete XBE header.");
          read(block * address, magic, sizeof(magic));
          if (memcmp(magic, "XBEH", 4))
            throw std::runtime_error("Invalid default.xbe.");
          stats.launcher = name;
        }
        visitor(path, false, block * address, bytes);
      }
    }
  }
  uint64_t size;
  Reader read;
  Summary stats;
  std::set<uint32_t> directories;
};
} // namespace KODI::Xbox::Disc
