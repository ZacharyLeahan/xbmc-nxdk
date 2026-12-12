// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#ifdef KODI_XODK_PLAYER_PROBE
#include "XodkPlayer.h"
#else
#include "filesystem/File.h"
#endif
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}
namespace XboxFFmpeg
{
inline int Read(void* file, uint8_t* data, int size)
{
  const auto n = static_cast<XFILE::CFile*>(file)->Read(data, size);
  return n > 0 ? static_cast<int>(n) : (n == 0 ? AVERROR_EOF : AVERROR(EIO));
}
inline int64_t Seek(void* file, int64_t offset, int origin)
{
  auto& input = *static_cast<XFILE::CFile*>(file);
  if (origin == AVSEEK_SIZE) return input.GetLength();
  const auto pos = input.Seek(offset, origin & ~AVSEEK_FORCE);
  return pos < 0 ? AVERROR(EIO) : pos;
}
inline bool OpenDecoder(AVStream* stream, AVCodecID id, AVCodecContext*& context)
{
  if (stream->codecpar->codec_id != id) return false;
  const AVCodec* codec = id == AV_CODEC_ID_MP3 ? avcodec_find_decoder_by_name("mp3float") : avcodec_find_decoder(id);
  if (!codec) return false;
  context = avcodec_alloc_context3(codec);
  return context && avcodec_parameters_to_context(context, stream->codecpar) == 0 &&
         avcodec_open2(context, codec, nullptr) == 0;
}
}
