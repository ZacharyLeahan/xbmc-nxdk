// SPDX-License-Identifier: GPL-2.0-or-later
#include "Jellyfin.h"

#include "AddonUI.h"
#include "AtomicFile.h"
#include "FileItem.h"
#include "URL.h"
#include "application/Application.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIKeyboardFactory.h"
#include "utils/StringUtils.h"
#include "utils/Variant.h"
#include "video/Bookmark.h"
#include "video/VideoDatabase.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <mutex>
#include <stdexcept>

#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>

#include <nlohmann/json.hpp>
#include <xodk/crypto/hash.hpp>

namespace KODI::Xbox::Jellyfin
{
namespace
{
using Json = nlohmann::json;
namespace hash = xodk::crypto::hash;
constexpr char name[] = "Jellyfin";
constexpr char config[] = "jellyfin-server.txt";

struct Session
{
  std::string profile, host, device, token, owner;
  int port{8096};
  std::string Address() const { return host + ":" + std::to_string(port); }
  std::string Header() const
  {
    std::string value = "Authorization: MediaBrowser Client=\"Kodi Xbox\", Device=\"Xbox\", "
                        "Version=\"1.0\", DeviceId=\"" + device + "\"";
    if (!token.empty())
      value += ", Token=\"" + token + "\"";
    return value + "\r\n";
  }
};

std::mutex stateLock;
Session session;
std::string currentPath, currentTarget;

std::string Digest(const std::string& text)
{
  return hash::FormatDigestHex(hash::HashBytesSHA256(text)).substr(0, 32);
}

bool Identifier(const std::string& value)
{
  return !value.empty() && value.size() <= 128 &&
         value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")
             == value.npos;
}

bool Endpoint(std::string value, Session& server)
{
  StringUtils::Trim(value);
  if (value.starts_with("http://"))
    value.erase(0, 7);
  if (value.ends_with('/'))
    value.pop_back();
  if (value.size() > 21 || value.find_first_not_of("0123456789.:") != value.npos)
    return false;
  const auto split = value.find(':');
  if (split != value.npos)
  {
    const auto end = value.data() + value.size();
    auto rc = std::from_chars(value.data() + split + 1, end, server.port);
    if (rc.ec != std::errc{} || rc.ptr != end || server.port < 1 || server.port > 65535)
      return false;
    value.resize(split);
  }
  in_addr ip{};
  if (inet_pton(AF_INET, value.c_str(), &ip) != 1)
    return false;
  const auto host = ntohl(ip.s_addr);
  if ((host >> 24) != 10 && (host >> 20) != 0xac1 && (host >> 16) != 0xc0a8 &&
      (host >> 22) != 0x191)
    return false;
  server.host = value;
  return true;
}

struct Socket
{
  int fd{socket(AF_INET, SOCK_STREAM, 0)};
  ~Socket() { if (fd >= 0) close(fd); }
};

// Direct HTTP on an explicitly selected private network. Never follow redirects
// with a user credential. HTTP/1.0 keeps the bounded JSON responses unchunked.
Json Request(const Session& server, const std::string& path, const std::string& body = {})
{
  Socket stream;
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(server.port);
  if (stream.fd < 0 || inet_pton(AF_INET, server.host.c_str(), &address.sin_addr) != 1)
    throw std::runtime_error("Invalid network address.");
  int timeout = 6000;
  setsockopt(stream.fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
  setsockopt(stream.fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
  if (connect(stream.fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0)
    throw std::runtime_error("Cannot reach Jellyfin. Check the server address and port.");
  auto query = std::string(body.empty() ? "GET " : "POST ") + path + " HTTP/1.0\r\nHost: " +
      server.Address() + "\r\n" + server.Header() +
      "Connection: close\r\nAccept: application/json\r\nAccept-Encoding: identity\r\n";
  if (!body.empty())
    query += "Content-Type: application/json\r\nContent-Length: " + std::to_string(body.size()) + "\r\n";
  query += "\r\n" + body;
  for (size_t sent = 0; sent < query.size();)
  {
    const auto count = send(stream.fd, query.data() + sent, query.size() - sent, 0);
    if (count <= 0)
      throw std::runtime_error("Jellyfin request failed.");
    sent += count;
  }
  std::string data;
  char block[2048];
  const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(15);
  for (;;)
  {
    const auto count = recv(stream.fd, block, sizeof(block), 0);
    if (count < 0 || std::chrono::steady_clock::now() > until)
      throw std::runtime_error("Jellyfin stopped responding.");
    if (count == 0)
      break;
    if (data.size() + count > 160 * 1024)
      throw std::runtime_error("Jellyfin response too large. Try a narrower search.");
    data.append(block, count);
  }
  const size_t end = data.find("\r\n\r\n");
  if (end == data.npos || end < 12 || !data.starts_with("HTTP/1."))
    throw std::runtime_error("Jellyfin did not return an HTTP response.");
  const auto code = data.substr(9, 3);
  if (code == "204")
    return {};
  if (code == "401" || code == "403")
    throw std::runtime_error("Access denied. Check Quick Connect and sign in again.");
  if (code != "200")
    throw std::runtime_error("Jellyfin request failed. Check your server settings.");
  auto result = Json::parse(data.begin() + end + 4, data.end(), nullptr, false);
  if (result.is_discarded())
    throw std::runtime_error("Jellyfin returned invalid data.");
  return result;
}

std::string Field(const Json& item, const std::string& key)
{
  const auto it = item.find(key);
  return it != item.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

bool Connect(Session& server)
{
  std::string address;
  try
  {
    address = AddonUI::ReadProfile(config, 64);
  }
  catch (const std::exception& error)
  {
    AddonUI::Notice(name, error.what());
    return false;
  }
  StringUtils::Trim(address);
  const int choice = address.empty() ? 1 : AddonUI::Choose(name, {"Connect to " + address, "Change server"});
  if (choice < 0)
    return false;
  if (choice == 1)
  {
    if (!CGUIKeyboardFactory::ShowAndGetInput(address, CVariant{"Jellyfin private IPv4 and port"}, false))
      return false;
  }
  if (!Endpoint(address, server))
  {
    AddonUI::Notice(name, "Enter a private IPv4 address such as 192.168.1.10:8096. HTTPS servers are not supported yet.");
    return false;
  }
  if (!CGUIDialogYesNo::ShowAndGetInput(
          name, "Connect to " + server.Address() + " over unencrypted HTTP? Use only on a trusted network. "
                "The address stays in this profile. Sign-in lasts until Kodi closes."))
    return false;
  server.profile = CSpecialProtocol::TranslatePath("special://profile/");
  server.device = Digest(server.profile + server.Address() +
                         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  std::string code, secret;
  if (!AddonUI::Run(name, "Starting Quick Connect…", [&](const auto&, auto&) {
        auto result = Request(server, "/QuickConnect/Initiate", "{}");
        code = Field(result, "Code");
        secret = Field(result, "Secret");
        if (!Identifier(secret) || code.size() != 6 || code.find_first_not_of("0123456789") != code.npos)
          throw std::runtime_error("Quick Connect unavailable on this server.");
      }))
    return false;
  if (!CGUIDialogYesNo::ShowAndGetInput(
          name, "In your signed-in Jellyfin app open Quick Connect and approve code [B]" +
                    code + "[/B]. Choose Yes here after approving."))
    return false;
  if (!AddonUI::Run(name, "Checking approval…", [&](const auto& cancel, auto&) {
        auto result = Request(server, "/QuickConnect/Connect?secret=" + secret);
        if (!result.contains("Authenticated") || result["Authenticated"] != true)
          throw std::runtime_error("Code was not approved. Start Quick Connect again.");
        if (cancel)
          return;
        result = Request(server, "/Users/AuthenticateWithQuickConnect", Json{{"Secret", secret}}.dump());
        server.token = Field(result, "AccessToken");
        const auto user = Field(result["User"], "Id");
        const auto id = Field(result, "ServerId");
        if (!Identifier(server.token) || !Identifier(user) || !Identifier(id))
          throw std::runtime_error("Invalid sign-in response.");
        server.owner = Digest(id + "/" + user);
      }))
    return false;
  if (!AtomicFile::WriteAtomic(CSpecialProtocol::TranslatePath(std::string("special://profile/") + config),
                               server.Address()))
    AddonUI::Notice(name, "Signed in, but the profile could not save the server address.");
  std::lock_guard<std::mutex> lock(stateLock);
  session = server;
  return true;
}

struct Movie
{
  std::string title, id, extension;
};

std::string Supported(const Json& source)
{
  const auto format = Field(source, "Container");
  const auto tracks = source.find("MediaStreams");
  if ((format != "mp4" && format != "avi") || tracks == source.end() || !tracks->is_array())
    return {};
  bool video = false, audio = false;
  for (const auto& stream : *tracks)
  {
    const auto type = Field(stream, "Type"), codec = Field(stream, "Codec");
    if (type == "Video" && !video)
    {
      if (codec != (format == "mp4" ? "h264" : "mpeg4"))
        return {};
      video = true;
    }
    else if (type == "Audio" && !audio)
    {
      if (codec != (format == "mp4" ? "aac" : "mp3"))
        return {};
      audio = true;
    }
  }
  return video && audio ? format : "";
}

bool Play(const Session& server, const Movie& movie)
{
  if (movie.extension.empty())
  {
    AddonUI::Notice(name, "Direct play requires H.264/AAC MP4 or MPEG-4/MP3 AVI. Check the Xbox resolution and bitrate limits.");
    return false;
  }
  const auto key = Digest(server.owner + "/" + movie.id);
  const auto path = key + "/stream." + movie.extension;
  CFileItem file("http://jellyfin.invalid/" + path, false);
  file.SetLabel(movie.title);
  CBookmark bookmark;
  CVideoDatabase database;
  if (database.Open())
  {
    const bool resume = database.GetResumeBookMark(file.GetPath(), bookmark);
    database.Close();
    if (resume && bookmark.timeInSeconds > 0)
    {
      const auto seconds = static_cast<int>(bookmark.timeInSeconds);
      const int action = AddonUI::Choose(movie.title, {
          fmt::format("Resume at {}:{:02d}", seconds / 60, seconds % 60), "Start over"});
      if (action < 0)
        return false;
      if (action == 0)
        file.SetStartOffset(static_cast<int64_t>(bookmark.timeInSeconds * 1000));
    }
  }
  {
    std::lock_guard<std::mutex> lock(stateLock);
    currentPath = path;
    currentTarget = "/Videos/" + movie.id + "/stream." + movie.extension + "?Static=true";
  }
  return g_application.PlayFile(file, "");
}

bool List(const Session& server, const std::string& types, const std::string& query)
{
  constexpr size_t page = 12;
  size_t start = 0;
  for (;;)
  {
    std::vector<Movie> movies;
    size_t total = 0;
    if (!AddonUI::Run(name, "Reading library…", [&](const auto&, auto&) {
          auto target = "/Items?Recursive=true&Fields=MediaSources&SortBy=SortName&IncludeItemTypes=" +
                        types + "&Limit=" + std::to_string(page) + "&StartIndex=" + std::to_string(start);
          if (!query.empty())
            target += "&SearchTerm=" + CURL::Encode(query);
          const auto data = Request(server, target);
          if (!data.contains("Items") || !data.at("Items").is_array() ||
              data.at("Items").size() > page)
            throw std::runtime_error("Invalid Jellyfin library.");
          if (data.contains("TotalRecordCount") && data.at("TotalRecordCount").is_number_unsigned())
            total = data.at("TotalRecordCount").get<unsigned>();
          for (const auto& row : data.at("Items"))
          {
            Movie entry{Field(row, "Name"), Field(row, "Id"), {}};
            if (!Identifier(entry.id))
              continue;
            auto series = Field(row, "SeriesName");
            if (!series.empty())
              entry.title = series + " · " + entry.title;
            if (entry.title.empty() || entry.title.size() > 256)
              entry.title = "Untitled video";
            StringUtils::Replace(entry.title, "[", "(");
            StringUtils::Replace(entry.title, "]", ")");
            const auto sources = row.find("MediaSources");
            if (sources != row.end() && sources->is_array() && !sources->empty())
              entry.extension = Supported(sources->front());
            movies.emplace_back(std::move(entry));
          }
        }))
      return false;
    if (movies.empty())
    {
      AddonUI::Notice(name, "No videos found.");
      return false;
    }
    std::vector<std::string> rows;
    for (const auto& movie : movies)
      rows.push_back(movie.title + (movie.extension.empty() ? " · Unsupported" : ""));
    const int next = start + page < total ? static_cast<int>(rows.size()) : -1;
    if (next >= 0)
      rows.emplace_back("Next page");
    const int back = start ? static_cast<int>(rows.size()) : -1;
    if (start)
      rows.emplace_back("Previous page");
    const int pick = AddonUI::Choose(name, rows);
    if (pick < 0)
      return false;
    if (pick == next)
      start += page;
    else if (pick == back)
      start -= page;
    else if (Play(server, movies[pick]))
      return true;
  }
}
} // namespace

bool Resolve(const std::string& path, std::string& address, int& port, std::string& target,
             std::string& header)
{
  const auto profile = CSpecialProtocol::TranslatePath("special://profile/");
  std::lock_guard<std::mutex> lock(stateLock);
  if (session.profile != profile || session.token.empty() || currentPath.empty() || path != currentPath)
    return false;
  address = session.host;
  port = session.port;
  target = currentTarget;
  header = session.Header();
  return true;
}

void Browse()
{
  Session server;
  const auto profile = CSpecialProtocol::TranslatePath("special://profile/");
  {
    std::lock_guard<std::mutex> lock(stateLock);
    if (session.profile != profile)
    {
      session = {};
      currentPath.clear();
    }
    server = session;
  }
  if (server.token.empty() && !Connect(server))
    return;
  for (;;)
  {
    const int choice = AddonUI::Choose(name, {"All videos", "Movies", "Episodes", "Search", "Sign out"});
    if (choice < 0)
      return;
    if (choice == 4)
    {
      {
        std::lock_guard<std::mutex> lock(stateLock);
        session = {};
        currentPath.clear();
      }
      AddonUI::Run(name, "Signing out…", [&](const auto&, auto&) {
        Request(server, "/Sessions/Logout", "{}");
      });
      return;
    }
    std::string query;
    if (choice == 3 &&
        (!CGUIKeyboardFactory::ShowAndGetInput(query, CVariant{"Search Jellyfin"}, false) ||
         query.empty() || query.size() > 128))
      continue;
    if (List(server, choice == 1 ? "Movie" : choice == 2 ? "Episode" : "Movie,Episode,Video", query))
      return;
  }
}
} // namespace KODI::Xbox::Jellyfin
