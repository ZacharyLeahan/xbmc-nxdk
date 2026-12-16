// SPDX-License-Identifier: GPL-2.0-or-later
#include "../MenuSounds.h"

#include <cassert>
#include <cstdlib>
#include <iostream>

int main()
{
  using namespace KODI::Xbox::MenuSounds;
  assert(Render("unknown", "click.wav").empty());
  assert(Render(wood, "shutter.wav").empty());
  for (auto voice : {glass, wood})
  {
    for (auto cue : {"cursor.wav", "click.wav", "back.wav", "notify.wav", "out.wav"})
    {
      auto pcm = Render(voice, cue);
      assert(!pcm.empty() && pcm.size() % 4 == 0 && pcm.size() <= 144 * 48 * 4);
      int peak = 0;
      for (size_t i = 0; i < pcm.size(); i += 4)
      {
        assert(pcm[i] == pcm[i+2] && pcm[i+1] == pcm[i+3]);
        int sample = static_cast<int16_t>(pcm[i] | (pcm[i+1] << 8));
        peak = std::max(peak, std::abs(sample));
        if (!i || i + 4 == pcm.size())
          assert(!sample);
      }
      assert(peak > 1000 && peak < 7500);
      assert(pcm == Render(voice, cue));
    }
    assert(Render(voice, "click.wav") != Render(voice, "back.wav"));
  }
  std::cout << "Menu sound packs passed.\n";
}
