// SPDX-License-Identifier: GPL-2.0-or-later
#include "sunshine/VideoReceiver.h"
#include <array>
#include <cassert>
using KODI::Xbox::Sunshine::VideoReceiver;
using R = VideoReceiver::Result;

int main()
{
  VideoReceiver rx;
  std::array<uint8_t, 48> start{};
  start[0] = 0x90;
  start[2] = start[3] = 255;
  start[20] = 42;
  start[24] = 5;
  start[26] = 16;
  start[30] = 128; // two data packets
  start[32] = 1;
  start[35] = 2;
  start[36] = 3;
  start[40] = 99;
  auto end = start;
  end[2] = end[3] = 0;
  end[24] = 3;
  end[29] = 16;
  end[32] = 77;
  assert(rx.Push(end) == R::Rejected);
  assert(rx.Push(start) == R::Partial);
  assert(rx.Push(end) == R::Complete);
  assert(rx.Frame() == 42 && rx.Key() && rx.Picture().size() == 11);
  assert(rx.Picture()[0] == 99 && rx.Picture()[8] == 77);
  assert(rx.Push(end) == R::Rejected);
  for (int byte : {3, 20, 24, 27, 28, 29, 30})
  {
    auto invalid = end;
    invalid[byte] ^= byte == 28 || byte == 29 ? 16 : 1;
    assert(rx.Push(start) == R::Partial);
    assert(rx.Push(invalid) == R::Rejected);
    assert(rx.Picture().empty());
  }
  for (unsigned n = 0; n <= 39; ++n)
    assert(rx.Push(std::span(start).first(n)) == R::Rejected);
  start[24] = 7;
  start[30] = 64;
  start[36] = 8;
  assert(rx.Push(start) == R::Rejected);
  start[36] = 17;
  assert(rx.Push(start) == R::Rejected);
  start[36] = 9;
  assert(rx.Push(start) == R::Complete && rx.Picture().size() == 1);
}
