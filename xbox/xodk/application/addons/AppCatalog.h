// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

// The released-app list and the rules that compare it with folders on this
// Xbox. Free of Kodi and Xbox calls so the host tests run the shipped logic.
namespace KODI::Xbox::Apps
{
constexpr size_t listLimit = 128 * 1024;

struct Fingerprint
{
  uint32_t size{}, crc{}; // CRC-32 after the 4 KiB header, which title editors rewrite.
};
struct Build
{
  std::string version;
  std::vector<Fingerprint> launchers;
};
struct Download
{
  std::string source, root, launcher, url, sha256, launcherSha256; // No root: files at the top of the ZIP.
  std::vector<std::string> skip; // Bundled games that are left out: a file, or a folder ending in "/".
  uint32_t bytes{}, space{};     // Space holds the ZIP and everything in it.
};
struct App
{
  std::string id, title, kind;
  std::string system; // What an emulator plays, such as "SNES". Empty for the rest.
  bool pick{};        // The one to suggest for its system.
  std::vector<std::string> names; // Normalized folder-name prefixes.
  std::vector<Build> builds;      // Oldest first.
  std::optional<Download> get;
  const std::string& Latest() const { return builds.back().version; }
  bool Emulator() const { return !system.empty(); }
};
struct Catalog
{
  unsigned revision{};
  std::string created;
  std::vector<App> apps;
  const App* Find(const std::string& id) const
  {
    for (const auto& app : apps)
      if (app.id == id)
        return &app;
    return nullptr;
  }
  bool HasSize(int64_t size) const
  {
    for (const auto& app : apps)
      for (const auto& build : app.builds)
        for (const auto& launcher : build.launchers)
          if (launcher.size == size)
            return true;
    return false;
  }
};

inline std::string Normalize(const std::string& name)
{
  std::string result;
  for (unsigned char c : name)
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z'))
      result += static_cast<char>(c);
    else if (c >= 'A' && c <= 'Z')
      result += static_cast<char>(c + 32);
  return result;
}

// The list decides what is downloaded, so refuse anything unexpected as a
// whole and keep using the last good copy.
inline Catalog Parse(const std::string& body)
{
  const auto check = [](bool ok) {
    if (!ok)
      throw std::runtime_error("The app list is not valid.");
  };
  check(!body.empty() && body.size() <= listLimit);
  const auto doc = nlohmann::json::parse(body);
  check(doc.at("schema") == 1);
  const auto text = [&](const nlohmann::json& value, size_t most) {
    auto s = value.get<std::string>();
    check(!s.empty() && s.size() <= most &&
          std::all_of(s.begin(), s.end(), [](unsigned char c) { return c >= 32 && c < 127; }));
    return s;
  };
  const auto hex = [&](const nlohmann::json& value, size_t length) {
    auto s = text(value, length);
    check(s.size() == length && s.find_first_not_of("0123456789abcdef") == s.npos);
    return s;
  };
  // Every part becomes a folder or file name on FATX.
  const auto name = [&](const nlohmann::json& value) {
    auto s = text(value, 42);
    check(s.find_first_of("\\/:*?\"<>|+,;=[]") == s.npos && s.front() != '.' && s.front() != ' ' &&
          s.back() != '.' && s.back() != ' ');
    return s;
  };
  Catalog catalog;
  catalog.revision = doc.at("revision").get<unsigned>();
  catalog.created = text(doc.at("created"), 32);
  std::set<std::string> ids;
  std::set<std::pair<uint32_t, uint32_t>> seen;
  for (const auto& row : doc.at("apps"))
  {
    App app;
    app.id = text(row.at("id"), 32);
    check(app.id == Normalize(app.id) && ids.insert(app.id).second);
    app.title = name(row.at("title"));
    app.kind = text(row.at("kind"), 16);
    if (row.contains("system"))
      app.system = name(row.at("system"));
    check(app.Emulator() == (app.kind == "Emulator"));
    app.pick = row.value("pick", false);
    for (const auto& value : row.at("names"))
    {
      app.names.push_back(text(value, 42));
      check(app.names.back() == Normalize(app.names.back()));
    }
    for (const auto& value : row.at("builds"))
    {
      Build build;
      build.version = name(value.at(0));
      for (const auto& launcher : value.at(1))
      {
        Fingerprint print{launcher.at(0).get<uint32_t>(),
                          static_cast<uint32_t>(std::stoul(hex(launcher.at(1), 8), nullptr, 16))};
        check(seen.emplace(print.size, print.crc).second);
        build.launchers.push_back(print);
      }
      check(!build.launchers.empty());
      app.builds.push_back(std::move(build));
    }
    check(!app.builds.empty() && app.title.size() + 1 + app.Latest().size() <= 42);
    if (row.contains("get"))
    {
      const auto& value = row.at("get");
      Download get;
      get.source = text(value.at("source"), 24);
      if (value.contains("root"))
        get.root = name(value.at("root"));
      for (const auto& row : value.value("skip", nlohmann::json::array()))
        get.skip.push_back(text(row, 96));
      check(get.skip.size() <= 16);
      get.launcher = name(value.at("launcher"));
      get.url = text(value.at("url"), 256);
      check(get.url.rfind("https://", 0) == 0);
      get.sha256 = hex(value.at("sha256"), 64);
      get.launcherSha256 = hex(value.at("xbe_sha256"), 64);
      get.bytes = value.at("bytes").get<uint32_t>();
      get.space = value.at("space").get<uint32_t>();
      check(get.bytes && get.space > get.bytes && get.space <= 1024u * 1024 * 1024);
      app.get = std::move(get);
    }
    catalog.apps.push_back(std::move(app));
  }
  check(!catalog.apps.empty());
  return catalog;
}

enum class Status
{
  Unlisted,     // Not in the list. Nothing is claimed about it.
  Unrecognized, // A listed app by name, but not a released build. Never "out of date".
  Current,
  Superseded, // A newer copy of the same app is installed too.
  Update
};

struct File
{
  std::string name;
  uint32_t size{}, crc{};
  bool hashed{};
};
struct Folder
{
  std::string path, launcher; // "E:\\Dash\\Avalaunch", "default.xbe"
  std::vector<File> files;
  bool emulators{};  // Found in an Emulators folder.
  bool dashboards{}; // Found in Dash or Dashboards.
  // Filled in by Compare. The pointer is valid while its catalog is.
  const App* app{};
  int rank{-1};
  Status status{Status::Unlisted};
  std::string Version() const
  {
    return app && rank >= 0 ? app->builds[rank].version : std::string{};
  }
  // What the list says it is, or what its place on the drive suggests.
  std::string Kind() const
  {
    return app ? app->kind : emulators ? "Emulator" : dashboards ? "Dashboard" : "App";
  }
};

// A ZIP entry's path with every name made to fit an Xbox drive: 42 characters,
// and none the kernel refuses. Empty if the path tries to leave its folder.
inline std::string DrivePath(const std::string& path)
{
  std::string result;
  for (size_t start = 0; start < path.size();)
  {
    const size_t slash = std::min(path.find('/', start), path.size());
    auto part = path.substr(start, slash - start);
    if (part.empty() || part == "." || part == ".." || part.find('\\') != std::string::npos)
      return {};
    for (auto& c : part)
      if (static_cast<unsigned char>(c) < 32 || static_cast<unsigned char>(c) > 126 ||
          std::string_view("\"*+,:;<=>?|").find(c) != std::string_view::npos)
        c = '_';
    if (part.size() > 42)
    {
      const auto dot = part.rfind('.');
      const auto extension =
          dot != std::string::npos && part.size() - dot <= 5 ? part.substr(dot) : std::string{};
      part = part.substr(0, 42 - extension.size()) + extension;
    }
    result += part;
    if (slash < path.size())
      result += '/';
    start = slash + 1;
  }
  return result;
}

inline bool Skipped(const std::vector<std::string>& skip, const std::string& path)
{
  return std::any_of(skip.begin(), skip.end(), [&](const std::string& row) {
    return row.back() == '/' ? path.size() > row.size() && path.compare(0, row.size(), row) == 0
                             : path == row;
  });
}

inline std::string FolderName(const std::string& path)
{
  return path.substr(path.rfind('\\') + 1);
}

// Default.xbe starts a folder. Otherwise only a lone executable is safe to guess.
inline std::string PickLauncher(const std::vector<File>& files)
{
  for (const auto& file : files)
    if (Normalize(file.name) == "defaultxbe")
      return file.name;
  return files.size() == 1 ? files[0].name : std::string{};
}

inline void Compare(const Catalog& catalog, std::vector<Folder>& folders)
{
  for (auto& folder : folders)
  {
    folder.app = nullptr;
    folder.rank = -1;
    folder.status = Status::Unlisted;
    const auto name = Normalize(FolderName(folder.path));
    const App* named = nullptr;
    size_t length = 0;
    for (const auto& app : catalog.apps)
      for (const auto& prefix : app.names)
        if (prefix.size() > length && name.rfind(prefix, 0) == 0)
        {
          named = &app;
          length = prefix.size();
        }
    // The file that starts the folder decides. Apps also ship other people's
    // tools, such as a reboot helper, so any other file counts only when the
    // folder's name agrees. Avalaunch needs that: its default.xbe is a stub.
    for (const bool starts : {true, false})
    {
      for (const auto& file : folder.files)
      {
        if (!file.hashed || (file.name == folder.launcher) != starts)
          continue;
        for (const auto& app : catalog.apps)
          if (starts || named == &app)
            for (size_t i = 0; i < app.builds.size(); ++i)
              for (const auto& launcher : app.builds[i].launchers)
                if (launcher.size == file.size && launcher.crc == file.crc &&
                    folder.rank < static_cast<int>(i))
                {
                  folder.app = &app;
                  folder.rank = static_cast<int>(i);
                }
      }
      if (folder.app)
        break;
    }
    if (!folder.app && named)
    {
      folder.app = named;
      folder.status = Status::Unrecognized;
    }
  }
  for (auto& folder : folders)
  {
    if (folder.rank < 0)
      continue;
    int best = -1;
    for (const auto& other : folders)
      if (other.app == folder.app)
        best = std::max(best, other.rank);
    const int latest = static_cast<int>(folder.app->builds.size()) - 1;
    folder.status = folder.rank == latest ? Status::Current
                    : folder.rank < best  ? Status::Superseded
                                          : Status::Update;
  }
}
} // namespace KODI::Xbox::Apps
