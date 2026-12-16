// SPDX-License-Identifier: GPL-2.0-or-later
// Pass the unpacked publisher ISO, output file, byte offset and game size.
#include "../../xodk/application/nativeports/SingleGameDisc.h"
#include <cassert>

using namespace KODI::Xbox::NativePorts;
int main(int argc, char** argv)
{
  assert(argc == 5);
  const unsigned offset = std::stoul(argv[3]), bytes = std::stoul(argv[4]);
  assert(!ValidGameExtent(-2048, bytes));
  assert(!ValidGameExtent(offset + 1, bytes));
  assert(!ValidGameExtent(offset, 0));
  assert(!ExtractSingleGame(argv[1], argv[2], offset, bytes + 16 * 1024 * 1024));
  assert(!ExtractSingleGame(argv[1], argv[2], offset - 2048, bytes));
  assert(ExtractSingleGame(argv[1], argv[2], offset, bytes));
}
