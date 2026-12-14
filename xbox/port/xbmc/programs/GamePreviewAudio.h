// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

extern "C" {
#include <libavutil/frame.h>
#include <libavutil/samplefmt.h>
}

namespace PreviewAudio
{
// SDL handles rate conversion. Keep at most a quarter-second of stereo PCM
// between renders, even if the file interleaves large groups of audio packets.
inline bool Append(std::vector<float>& pcm, int& rate, const AVFrame& frame)
{
  const int channels = frame.ch_layout.nb_channels;
  if (channels < 1 || channels > 2 || frame.sample_rate < 8000 || frame.sample_rate > 96000 ||
      (rate && rate != frame.sample_rate) || frame.nb_samples <= 0 || !frame.extended_data)
    return false;
  rate = frame.sample_rate;
  const auto format = static_cast<AVSampleFormat>(frame.format);
  const bool planar = format == AV_SAMPLE_FMT_FLTP || format == AV_SAMPLE_FMT_S16P ||
                      format == AV_SAMPLE_FMT_S32P || format == AV_SAMPLE_FMT_U8P;
  const auto* left = frame.extended_data[0];
  const auto* right = planar && channels == 2 ? frame.extended_data[1] : left;
  if (!left || !right) return false;
  const int stride = planar ? 1 : channels;
  const int count = std::min(frame.nb_samples, rate / 4 - static_cast<int>(pcm.size() / 2));
  if (count <= 0) return true;
  auto interleave = [&](auto sample) {
    const size_t start = pcm.size();
    pcm.resize(start + 2 * count);
    for (int i = 0; i < count; ++i)
    {
      pcm[start + 2 * i] = sample(left, i * stride);
      pcm[start + 2 * i + 1] = sample(right, i * stride + stride - 1);
    }
  };
  switch (format)
  {
    case AV_SAMPLE_FMT_FLT:
    case AV_SAMPLE_FMT_FLTP:
      interleave([](const uint8_t* p, int i) { return reinterpret_cast<const float*>(p)[i]; });
      break;
    case AV_SAMPLE_FMT_S16:
    case AV_SAMPLE_FMT_S16P:
      interleave([](const uint8_t* p, int i) { return reinterpret_cast<const int16_t*>(p)[i] / 32768.0f; });
      break;
    case AV_SAMPLE_FMT_S32:
    case AV_SAMPLE_FMT_S32P:
      interleave([](const uint8_t* p, int i) { return reinterpret_cast<const int32_t*>(p)[i] / 2147483648.0f; });
      break;
    case AV_SAMPLE_FMT_U8:
    case AV_SAMPLE_FMT_U8P:
      interleave([](const uint8_t* p, int i) { return (p[i] - 128) / 128.0f; });
      break;
    default:
      return false;
  }
  return true;
}
} // namespace PreviewAudio
