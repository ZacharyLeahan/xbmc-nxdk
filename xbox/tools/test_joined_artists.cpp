// SPDX-License-Identifier: GPL-2.0-or-later
#include "../port/xbmc/music/JoinedArtists.h"

#include <cstdio>
#include <cstdlib>

static void Check(const char* name, const std::vector<std::string>& expected)
{
  if (SplitJoinedArtist(name) == expected)
    return;
  std::fprintf(stderr, "failed: %s\n", name);
  std::exit(1);
}

int main()
{
  Check("", {});
  Check("Eminem", {});
  Check("Eminem, Dr. Dre", {"Eminem", "Dr. Dre"});
  Check("Eminem, Jeff Bass, Mark Bass", {"Eminem", "Jeff Bass", "Mark Bass"});
  Check("Eminem feat. Dido", {"Eminem", "Dido"});
  Check("Eminem, Royce ft. Dido", {"Eminem", "Royce", "Dido"});
  Check("Tyler, The Creator", {});
  Check("Beatles, The", {});
  Check("Harry Connick, Jr.", {});
  Check(", Dido", {});
  Check("Eminem, ", {});
  std::puts("joined artists ok");
}
