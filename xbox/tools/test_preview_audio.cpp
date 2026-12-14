// SPDX-License-Identifier: GPL-2.0-or-later
// Build with C++17 and the Xbox FFmpeg include directory. No linking required.
#include "../port/xbmc/programs/GamePreviewAudio.h"
#include <cassert>

int main()
{
  AVFrame frame{};
  uint8_t* planes[2]{};
  frame.extended_data = planes;
  frame.sample_rate = 8000;
  frame.nb_samples = 2;
  frame.ch_layout.nb_channels = 2;
  int rate = 0;
  std::vector<float> pcm;
  auto check = [&](AVSampleFormat format, void* left, void* right) {
    pcm.clear();
    planes[0] = static_cast<uint8_t*>(left);
    planes[1] = static_cast<uint8_t*>(right);
    frame.format = format;
    assert(PreviewAudio::Append(pcm, rate, frame));
    assert(rate == 8000);
    assert(pcm == std::vector<float>({-1, 0.5f, 0, -0.5f}));
  };
  int16_t left[]{-32768, 0}, right[]{16384, -16384};
  check(AV_SAMPLE_FMT_S16P, left, right);
  float l[]{-1, 0}, r[]{0.5f, -0.5f};
  check(AV_SAMPLE_FMT_FLTP, l, r);
  int16_t stereo[]{-32768, 16384, 0, -16384};
  check(AV_SAMPLE_FMT_S16, stereo, nullptr);

  pcm.clear();
  frame.ch_layout.nb_channels = 1;
  frame.format = AV_SAMPLE_FMT_U8;
  uint8_t mono[]{64, 192};
  planes[0] = mono;
  assert(PreviewAudio::Append(pcm, rate, frame));
  assert(pcm == std::vector<float>({-0.5f, -0.5f, 0.5f, 0.5f}));
  frame.sample_rate = 44100;
  assert(!PreviewAudio::Append(pcm, rate, frame));
  frame.sample_rate = 8000;
  planes[0] = nullptr;
  assert(!PreviewAudio::Append(pcm, rate, frame));
  assert(pcm.size() == 4);
  planes[0] = mono;
  pcm.resize(3998);
  assert(PreviewAudio::Append(pcm, rate, frame));
  assert(PreviewAudio::Append(pcm, rate, frame));
  assert(pcm.size() == 4000 && pcm.back() == -0.5f);
}
