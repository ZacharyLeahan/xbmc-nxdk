// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <memory>
#include <string>

namespace KODI::Xbox::Radio
{
constexpr char STREAM[] = "xboxradio://live/stream.mp3";
class Stream;
void Browse();
std::shared_ptr<Stream> Open();
void Decoding(Stream& stream);
size_t Read(void* stream, void* dst, size_t size);
} // namespace KODI::Xbox::Radio
