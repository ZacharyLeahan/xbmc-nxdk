// SPDX-License-Identifier: GPL-2.0-or-later
// Usage: AppsTest catalog/apps.json
#include "../AppCatalog.h"

#include <fstream>
#include <iostream>
#include <iterator>

using namespace KODI::Xbox::Apps;

namespace
{
int failures = 0;
void Expect(bool ok, const char* what)
{
  if (!ok)
  {
    ++failures;
    std::cerr << "FAILED: " << what << '\n';
  }
}

File Copy(const App& app, size_t rank, const char* name = "default.xbe")
{
  const auto& print = app.builds[rank].launchers.front();
  return {name, print.size, print.crc, true};
}

Folder In(const std::string& path, std::vector<File> files)
{
  Folder folder;
  folder.path = path;
  folder.launcher = PickLauncher(files);
  folder.files = std::move(files);
  return folder;
}

bool Refused(const std::string& body)
{
  try
  {
    Parse(body);
    return false;
  }
  catch (const std::exception&)
  {
    return true;
  }
}

std::string Edit(std::string body, const std::string& from, const std::string& to)
{
  const auto at = body.find(from);
  Expect(at != body.npos, from.c_str());
  return at == body.npos ? body : body.replace(at, from.size(), to);
}
} // namespace

int main(int argc, char** argv)
{
  if (argc != 2)
    return 2;
  std::ifstream input(argv[1], std::ios::binary);
  const std::string body((std::istreambuf_iterator<char>(input)), {});
  const auto list = Parse(body);
  const auto& avalaunch = *list.Find("avalaunch");
  const auto& lithium = *list.Find("lithiumx");
  const size_t newest = lithium.builds.size() - 1;

  // Every released build: older ones offer the update, the last one never does.
  for (const auto& app : list.apps)
    for (size_t i = 0; i < app.builds.size(); ++i)
    {
      std::vector<Folder> one{In("E:\\Apps\\Renamed", {Copy(app, i)})};
      Compare(list, one);
      Expect(one[0].app == &app && one[0].Version() == app.builds[i].version, "identified by contents");
      Expect(one[0].status == (i + 1 == app.builds.size() ? Status::Current : Status::Update), "status");
    }

  std::vector<Folder> folders{In("E:\\Dash\\LithiumX", {Copy(lithium, 0)})};
  Compare(list, folders);
  Expect(folders[0].status == Status::Update, "old dashboard offers an update");
  folders.push_back(In("E:\\Dash\\LithiumX 0.9.7", {Copy(lithium, newest)}));
  Compare(list, folders);
  Expect(folders[0].status == Status::Superseded && folders[1].status == Status::Current,
         "no nagging once the new version is beside the old one");

  // An unknown or customized build is never called out of date.
  auto changed = Copy(lithium, 0);
  changed.crc ^= 1;
  folders = {In("E:\\Dash\\LithiumX", {changed}), In("E:\\Apps\\My Tool", {changed})};
  Compare(list, folders);
  Expect(folders[0].status == Status::Unrecognized && folders[1].status == Status::Unlisted, "custom build");
  auto unread = Copy(lithium, 0);
  unread.hashed = false;
  folders = {In("E:\\Dash\\LithiumX", {unread})};
  Compare(list, folders);
  Expect(folders[0].status == Status::Unrecognized, "nothing is claimed before a file is read");

  // Avalaunch 0.49.3 keeps a stub in default.xbe and the real program beside it.
  const File stub{"default.xbe", 65536, 1, false};
  folders = {In("E:\\Dash\\Avalaunch", {Copy(avalaunch, 12, "avalaunch.xbe"), stub}),
             In("E:\\Apps\\Other Menu", {stub, Copy(avalaunch, 12, "helper.xbe")})};
  Compare(list, folders);
  Expect(folders[0].launcher == "default.xbe" && folders[0].Version() == "0.49.3" &&
             folders[0].status == Status::Update,
         "stub launcher");
  Expect(folders[1].status == Status::Unlisted, "a bundled tool does not rename the app");

  // Emulators are told apart from apps by the list, or by the folder they sit in.
  const auto& snes = *list.Find("snes9xbox");
  folders = {In("F:\\Apps\\Snes", {Copy(snes, 0)}), In("F:\\Emulators\\My Pack", {changed}),
             In("E:\\Dash\\LithiumX", {Copy(lithium, newest)})};
  folders[1].emulators = true;
  Compare(list, folders);
  Expect(folders[0].Kind() == "Emulator" && folders[0].status == Status::Update && folders[0].app->system == "SNES",
         "emulator in Apps");
  Expect(folders[1].Kind() == "Emulator" && folders[1].status == Status::Unlisted, "unknown emulator");
  std::vector<Folder> named{In("F:\\Emulators\\MAMEoXtras 2026", {changed})};
  Compare(list, named);
  Expect(named[0].status == Status::Unlisted, "MAMEoXtras is not MAMEoX");
  Folder unknown{"E:\\Dash\\Mine", "default.xbe"};
  Expect(unknown.Kind() == "App", "unknown app");
  unknown.dashboards = true;
  Expect(unknown.Kind() == "Dashboard", "unknown launcher goes by its folder");
  Expect(folders[2].Kind() == "Dashboard", "a dashboard is not an emulator");
  std::set<std::string> offered, suggested;
  for (const auto& app : list.apps)
    if (app.get && app.Emulator())
    {
      offered.insert(app.system);
      Expect(!app.pick || suggested.insert(app.system).second, "one suggestion per system");
    }
  Expect(offered.size() > 20 && offered == suggested, "every system offered has a suggestion");

  Expect(DrivePath("Synopsis/Arkanoid II [128k].txt") == "Synopsis/Arkanoid II [128k].txt", "a name that fits");
  Expect(DrivePath("a/Where in the world is Carmen SandiegoSandiego.txt") ==
             "a/Where in the world is Carmen SandiegoS.txt", "a long name keeps its ending");
  Expect(DrivePath("roms/Ant, The+1.bin") == "roms/Ant_ The_1.bin", "characters the drive refuses");
  Expect(Skipped({"roms/"}, "roms/a.bin") && !Skipped({"roms/"}, "roms/") && !Skipped({"roms/"}, "roms2/a.bin") &&
             Skipped({"a/b.bin"}, "a/b.bin") && !Skipped({"a/b.bin"}, "a/b.bin2"), "bundled games");
  Expect(DrivePath("../default.xbe").empty() && DrivePath("/a").empty() && DrivePath("a\\b").empty(), "leaving the folder");

  const File a{"a.xbe", 0, 0, false}, b{"b.xbe", 0, 0, false}, start{"Default.xbe", 0, 0, false};
  Expect(PickLauncher(std::vector<File>{a, b}).empty(), "ambiguous folder is not listed");
  Expect(PickLauncher(std::vector<File>{a}) == "a.xbe", "lone launcher");
  Expect(PickLauncher(std::vector<File>{a, start}) == "Default.xbe", "default launcher");

  // A damaged, hostile or oversized list is refused as a whole.
  Expect(Refused("") && Refused("<html>Not found</html>") && Refused(body.substr(0, body.size() / 2)), "truncated");
  Expect(Refused(body + std::string(listLimit, ' ')), "oversized");
  Expect(Refused(Edit(body, "\"schema\": 1", "\"schema\": 2")), "future schema");
  Expect(Refused(Edit(body, "https://download", "http://download")), "plain http");
  Expect(Refused(Edit(body, "\"root\":\"bin\"", "\"root\":\"..\"")), "escaping folder");
  Expect(Refused(Edit(body, "\"title\":\"LithiumX\"", "\"title\":\"..\\\\..\\\\C\"")), "path in a title");
  Expect(Refused(Edit(body, "\"title\":\"LithiumX\"", "\"title\":\"\\u0001\"")), "control character");
  Expect(Refused(Edit(body, "\"id\":\"lithiumx\"", "\"id\":\"avalaunch\"")), "duplicate app");
  Expect(Refused(Edit(body, "\"system\":\"SNES\"", "\"system\":\"..\\\\..\"")), "path in a system");
  Expect(Refused(Edit(body, "\"system\":\"SNES\",", "")), "emulator without a system");
  Expect(Refused(Edit(body, "\"sha256\":\"9ab1", "\"sha256\":\"ZZZZ")), "bad checksum");

  if (!failures)
    std::cout << "Apps: " << list.apps.size() << " apps, all matching and list checks passed.\n";
  return failures != 0;
}
