// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace KODI::Xbox::NativePorts
{
// The release verifier accepts only an XDVDFS root containing a single default.xbe.
// The ZIP digest pins the disc and the catalog also pins the inner executable.
inline bool ValidGameExtent(int64_t offset, int64_t bytes)
{
  return offset >= 33 * 2048 && offset % 2048 == 0 && offset <= 512 * 1024 * 1024 &&
         bytes >= 512 && bytes <= 64 * 1024 * 1024;
}

// Operate only inside the uncommitted staging directory. Replace the publisher's
// virtual DVD launcher with the actual game so no BIOS mount support is needed.
inline bool ExtractSingleGame(const std::string& image, const std::string& launcher,
                              unsigned offset, unsigned bytes)
{
  if (!ValidGameExtent(offset, bytes))
    return false;
  std::vector<unsigned char> buffer(64 * 1024);
  auto* input = std::fopen(image.c_str(), "rb");
  if (!input)
    return false;
  bool ok = std::fseek(input, offset, SEEK_SET) == 0;
  auto* output = ok ? std::fopen(launcher.c_str(), "wb") : nullptr;
  ok = output != nullptr;
  for (unsigned left = bytes; ok && left;)
  {
    const unsigned count = left < buffer.size() ? left : static_cast<unsigned>(buffer.size());
    ok = std::fread(buffer.data(), 1, count, input) == count &&
         (left != bytes || std::memcmp(buffer.data(), "XBEH", 4) == 0) &&
         std::fwrite(buffer.data(), 1, count, output) == count;
    left -= count;
  }
  if (output && std::fclose(output) != 0)
    ok = false;
  std::fclose(input);
  return ok && std::remove(image.c_str()) == 0;
}
} // namespace KODI::Xbox::NativePorts
