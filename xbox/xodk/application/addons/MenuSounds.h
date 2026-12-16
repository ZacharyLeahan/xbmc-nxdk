// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <vector>

namespace KODI::Xbox::MenuSounds
{
// The pack selects an original voice. Only these named Kodi cues are
// synthesized, all other files fall through to the configured sound skin.
inline constexpr char glass[] = "omega-chime-v1";
inline constexpr char wood[] = "omega-wood-v1";

inline std::vector<uint8_t> Render(std::string_view voice, std::string_view cue)
{
  if (voice != glass && voice != wood)
    return {};
  const bool bright = voice == glass;
  float pitch = bright ? 880.0f : 440.0f;
  int ms = bright ? 48 : 30;
  if (cue == "click.wav")
  {
    pitch *= 1.5f;
    ms *= 2;
  }
  else if (cue == "back.wav" || cue == "out.wav")
  {
    pitch *= 0.75f;
    ms += 12;
  }
  else if (cue == "notify.wav")
  {
    pitch *= 1.25f;
    ms *= 3;
  }
  else if (cue != "cursor.wav")
    return {};

  // 48 kHz, signed little-endian stereo, at most 144 ms. Fade both
  // ends and leave headroom for the mixer's normal volume control.
  const int frames = ms * 48;
  std::vector<uint8_t> pcm(4 * frames);
  const float step = 6.28318530718f * pitch / 48000.0f;
  for (int i = 0; i < frames; ++i)
  {
    const float phase = i * step;
    const float decay = 1.0f - static_cast<float>(i) / (frames - 1);
    const float gain = std::min(1.0f, i / 96.0f) * decay * decay;
    const float signal = std::sin(phase) + 0.23f * std::sin(phase * (bright ? 2.01f : 2.81f));
    const uint16_t sample = static_cast<int16_t>(signal * gain * 6000.0f);
    pcm[4 * i] = pcm[4 * i + 2] = static_cast<uint8_t>(sample);
    pcm[4 * i + 1] = pcm[4 * i + 3] = static_cast<uint8_t>(sample >> 8);
  }
  return pcm;
}
} // namespace KODI::Xbox::MenuSounds
