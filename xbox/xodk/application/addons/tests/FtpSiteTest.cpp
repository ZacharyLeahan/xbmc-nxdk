// SPDX-License-Identifier: GPL-2.0-or-later
#include "../../ftp/site_command.hpp"

#include <cassert>
#include <cstdio>

int main()
{
  using namespace kodi::ftp;
  const std::string path = "F:\\Games\\Halo (USA), v2\\default.xbe";
  for (const std::string& line : {"RunXBE " + path, "runxbe(" + path + ")", "XBMC.RunXBE(" + path + ")",
                                 "  RUNXBE   " + path + "  ", "RunXBE ( " + path + " )"})
  {
    const auto command = ParseSite(line);
    assert(command.name == "runxbe" && command.argument == path);
  }
  assert(ParseSite("").name.empty() && ParseSite("   ").name.empty());
  assert(ParseSite("HELP").name == "help" && ParseSite("HELP").argument.empty());
  assert(ParseSite("Reboot()").name == "reboot" && ParseSite("Reboot()").argument.empty());
  // Parentheses in a folder name are not the command's own.
  assert(ParseSite("EXECUTE /F/Games/Halo (USA)").argument == "/F/Games/Halo (USA)");
  assert(ParseSite("ActivateWindow(10025,\"a b\",return)").argument == "10025,\"a b\",return");

  assert(SitePath("F:\\Games\\a.xbe") == "/F/\\Games\\a.xbe");
  assert(SitePath("\"F:\\Games\\a.xbe\"") == "/F/\\Games\\a.xbe");
  assert(SitePath("/F/Games/a.xbe") == "/F/Games/a.xbe");
  assert(SitePath("default.xbe") == "default.xbe" && SitePath("").empty() && SitePath("\"").size() == 1);
  std::puts("FTP SITE parsing passed.");
}
