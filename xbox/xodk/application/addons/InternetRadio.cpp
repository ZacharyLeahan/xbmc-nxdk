// SPDX-License-Identifier: GPL-2.0-or-later
#include "InternetRadio.h"

#include "AddonUI.h"
#include "AtomicFile.h"
#include "RadioStations.h"
#include "FileItem.h"
#include "URL.h"
#include "application/Application.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIKeyboardFactory.h"
#include "music/tags/MusicInfoTag.h"
#include "utils/StringUtils.h"
#include "utils/Variant.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <future>
#include <mutex>
#include <stdexcept>
#include <thread>

#include <nlohmann/json.hpp>
#include <xodk/network/tls.hpp>

namespace KODI::Xbox::Radio
{
namespace
{
namespace tls = xodk::network::tls;
using namespace std::chrono_literals;
constexpr char title[] = "Internet radio";

constexpr char favoritesFile[] = "radio-favorites.m3u";

bool Saved(const Stations& favorites, const Station& station)
{
  return std::any_of(favorites.begin(), favorites.end(),
                     [&](const auto& item) { return station.SameStream(item); });
}

void Change(Stations& favorites, const Station& station, bool remove)
{
  try
  {
    auto before = AddonUI::ReadProfile(favoritesFile);
    if (before.empty() ? !favorites.empty() : before != EncodeFavorites(favorites))
      throw std::runtime_error("Favorites changed. Reopen Internet radio before editing.");
    auto after = favorites;
    if (remove)
    {
      if (!CGUIDialogYesNo::ShowAndGetInput(title, "Remove " + station.name + " from favorites?"))
        return;
      after.erase(std::remove_if(after.begin(), after.end(),
                                 [&](const auto& item) { return station.SameStream(item); }),
                  after.end());
    }
    else if (!Saved(after, station))
      after.emplace_back(station);
    else
    {
      AddonUI::Notice(title, "This stream is already in your favorites.");
      return;
    }
    const auto data = EncodeFavorites(after);
    const auto path = CSpecialProtocol::TranslatePath(std::string("special://profile/") + favoritesFile);
    if (AddonUI::ReadProfile(favoritesFile) != before)
      throw std::runtime_error("Favorites changed. Reopen Internet radio before editing.");
    if (!AtomicFile::WriteAtomic(path, data) || AddonUI::ReadProfile(favoritesFile) != data)
      throw std::runtime_error("Could not save favorites. Check free space.");
    favorites = std::move(after);
  }
  catch (const std::exception& error)
  {
    AddonUI::Notice(title, error.what());
  }
}

void AddStation(Stations& favorites)
{
  std::string url{"https://"};
  if (!CGUIKeyboardFactory::ShowAndGetInput(url, CVariant{"Public HTTPS MP3 stream URL"}, false))
    return;
  Station station;
  Trim(url);
  if (!Parse("", url, station) || station.target.find('?') != std::string::npos)
  {
    AddonUI::Notice(title, "Use a direct HTTPS MP3 stream on port 443. Omit credentials and query parameters.");
    return;
  }
  auto label = station.host;
  if (!CGUIKeyboardFactory::ShowAndGetInput(label, CVariant{"Station name"}, false) ||
      !Parse(label, url, station))
    return;
  if (CGUIDialogYesNo::ShowAndGetInput(title, "Save " + station.name + " on " + station.host +
      " in this profile? Use public streams only."))
    Change(favorites, station, false);
}

enum class Query { Popular, Name, Genre, Country };

Stations Search(Query type, const std::string& text)
{
  std::string query = "/json/stations/search?codec=MP3&hidebroken=true&order=clickcount&reverse=true&limit=48";
  switch (type)
  {
    case Query::Popular:
      break;
    case Query::Name:
      query += "&name=" + CURL::Encode(text);
      break;
    case Query::Genre:
      query += "&tag=" + CURL::Encode(text);
      break;
    case Query::Country:
      query += "&country=" + CURL::Encode(text);
      break;
  }
  const auto data = AddonUI::Get("https://de1.api.radio-browser.info" + query);
  const auto results = nlohmann::json::parse(data, nullptr, false);
  if (!results.is_array())
    throw std::runtime_error("Invalid response from Radio Browser.");
  Stations list;
  for (const auto& row : results)
  {
    Station entry;
    if (list.size() >= 48)
      break;
    if (row.contains("name") && row.at("name").is_string() && row.contains("url_resolved") &&
        row.at("url_resolved").is_string() &&
        Parse(row.at("name").get<std::string>(), row.at("url_resolved").get<std::string>(), entry) &&
        !Saved(list, entry))
      list.emplace_back(std::move(entry));
  }
  return list;
}

std::mutex pendingLock;
std::weak_ptr<Stream> pending;
} // namespace

// Give dr_mp3 a non-seekable reader with a producer independent of the audio
// queue. An HTTP/1.0 request avoids chunk framing and opts out of ICY metadata.
class Stream
{
public:
  explicit Stream(const Station& station)
  {
    worker = std::async(std::launch::async, [this, station] {
      try
      {
        Receive(station);
      }
      catch (const std::exception& e)
      {
        error = e.what();
      }
      finished = true;
    });
  }

  ~Stream()
  {
    stop = true;
    worker.wait();
  }

  void Buffer(const std::atomic<bool>& cancel, std::atomic<int>& percent)
  {
    const auto deadline = std::chrono::steady_clock::now() + 25s;
    while (!cancel)
    {
      if (finished)
        throw std::runtime_error(error.empty() ? "Station closed the connection." : error);
      if (std::chrono::steady_clock::now() > deadline)
        throw std::runtime_error("Station took too long to start.");
      if (used >= prebuffer)
        return;
      percent = static_cast<int>(100 * used / prebuffer);
      std::this_thread::sleep_for(30ms);
    }
    stop = true;
  }

  bool decoded{false};

  size_t ReadBytes(void* out, size_t size)
  {
    // During probing reject an endless stream of non-audio bytes.
    if (!decoded && consumed >= prebuffer)
      return 0;
    // Never hold up closing a player on a stalled network connection.
    for (int i = 0; i < 100 && !used && !finished && !stop; ++i)
      std::this_thread::sleep_for(10ms);
    auto n = std::min(used.load(), size);
    if (!n)
      return 0;
    auto first = std::min(n, ring.size() - head);
    memcpy(out, ring.data() + head, first);
    memcpy(static_cast<char*>(out) + first, ring.data(), n - first);
    head = (head + n) % ring.size();
    used -= n;
    consumed += n;
    return n;
  }

private:
  void Push(const char* bytes, size_t count)
  {
    while (count && !stop)
    {
      const auto n = std::min({count, ring.size() - used.load(), ring.size() - tail});
      if (!n)
      {
        std::this_thread::sleep_for(20ms);
        continue;
      }
      memcpy(ring.data() + tail, bytes, n);
      tail = (tail + n) % ring.size();
      used += n;
      bytes += n;
      count -= n;
    }
  }

  void Receive(const Station& station)
  {
    tls::CertificateAuthorities ca;
    auto result = tls::LoadCertificateAuthorities(ca, "Q:\\ca_bundle.pem");
    if (result == tls::Result::FILE_UNREADABLE)
      result = tls::LoadCertificateAuthorities(ca, tls::DISC_CA_BUNDLE_PATH);
    if (result != tls::Result::SUCCESS)
      throw std::runtime_error(tls::DescribeResult(result));
    tls::ClientSettings settings;
    settings.authorities = &ca;
    settings.timeout = 5s;
    tls::Connection connection;
    result = tls::Connect(connection, station.host.c_str(), 443, settings);
    if (result != tls::Result::SUCCESS)
      throw std::runtime_error("Could not connect to " + station.host + ". Check the station and network.");
    auto request = "GET " + station.target + " HTTP/1.0\r\nHost: " + station.host +
        "\r\nUser-Agent: Kodi-Xbox-Omega/1.0\r\nAccept: audio/mpeg\r\n"
        "Accept-Encoding: identity\r\nConnection: close\r\n\r\n";
    result = tls::Send(connection, request);
    if (result != tls::Result::SUCCESS)
      throw std::runtime_error(tls::DescribeResult(result));

    std::string headers;
    bool body = false;
    std::array<char, 4096> block;
    while (!stop)
    {
      size_t n = 0;
      result = tls::Receive(connection, std::as_writable_bytes(std::span(block)), &n);
      if (result != tls::Result::SUCCESS || !n)
        break;
      if (body)
      {
        Push(block.data(), n);
        continue;
      }
      headers.append(block.data(), n);
      const auto end = headers.find("\r\n\r\n");
      if (headers.size() > 20480)
        throw std::runtime_error("Station response exceeded the header limit.");
      if (end == headers.npos)
        continue;
      const auto lower = StringUtils::ToLower(headers.substr(0, end));
      if ((!lower.starts_with("http/1.0 200 ") && !lower.starts_with("http/1.1 200 ") &&
           !lower.starts_with("icy 200 ")) || lower.find("\r\ntransfer-encoding:") != lower.npos ||
          lower.find("\r\nicy-metaint:") != lower.npos ||
          lower.find("audio/mpeg") == lower.npos)
        throw std::runtime_error("Choose a direct MP3 stream without redirects or metadata.");
      Push(headers.data() + end + 4, headers.size() - end - 4);
      headers.clear();
      body = true;
    }
  }

  static constexpr size_t prebuffer = 64 * 1024;
  std::array<char, prebuffer * 2> ring;
  size_t head{0}, tail{0}, consumed{0};
  std::atomic<size_t> used{0};
  std::atomic<bool> finished{false}, stop{false};
  std::string error;
  std::future<void> worker;
};

std::shared_ptr<Stream> Open()
{
  std::lock_guard<std::mutex> lock(pendingLock);
  auto stream = pending.lock();
  pending.reset();
  return stream;
}

void Decoding(Stream& stream)
{
  stream.decoded = true;
}

size_t Read(void* stream, void* dst, size_t size)
{
  return static_cast<Stream*>(stream)->ReadBytes(dst, size);
}

void Browse()
{
  Stations local, favorites;
  try
  {
    local = Playlist(AddonUI::ReadProfile("radio.m3u"));
  }
  catch (const std::exception& error)
  {
    AddonUI::Notice(title, error.what());
  }
  try
  {
    favorites = DecodeFavorites(AddonUI::ReadProfile(favoritesFile));
  }
  catch (const std::exception& error)
  {
    // A damaged favorites file must not block the directory or user playlist.
    AddonUI::Notice(title, error.what());
  }

  for (;;)
  {
    std::vector<std::string> options;
    for (const auto& station : favorites)
      options.emplace_back(station.name + "   ·   Favorite");
    const auto start = static_cast<int>(options.size());
    options.insert(options.end(), {"Popular on Radio Browser", "Search by station name",
                                    "Browse by genre", "Search by country", "Add a station",
                                    "How to add stations"});
    const int manage = favorites.empty() ? -1 : static_cast<int>(options.size());
    if (!favorites.empty())
      options.emplace_back("Remove a favorite");
    const auto firstLocal = static_cast<int>(options.size());
    for (const auto& station : local)
      options.emplace_back(station.name + "   ·   " + station.host);
    const int choice = AddonUI::Choose(title, options);
    if (choice < 0)
      return;
    if (choice == start + 4)
    {
      AddStation(favorites);
      continue;
    }
    if (choice == start + 5)
    {
      AddonUI::Notice(title, "Save a station from Radio Browser or enter a direct HTTPS MP3 stream. "
                             "You can also put a radio.m3u playlist in this profile.");
      continue;
    }
    if (choice == manage)
    {
      options.clear();
      for (const auto& station : favorites)
        options.emplace_back(station.name + "   ·   " + station.host);
      const int pick = AddonUI::Choose("Remove a favorite", options);
      if (pick >= 0)
        Change(favorites, favorites[pick], true);
      continue;
    }
    Station selected;
    if (choice < start)
      selected = favorites[choice];
    else if (choice >= firstLocal)
      selected = local[choice - firstLocal];
    else
    {
      const auto type = static_cast<Query>(choice - start);
      std::string query;
      if (type == Query::Genre)
      {
        const std::vector<std::string> genres{"Ambient", "Blues", "Classical", "Country", "Dance",
            "Electronic", "Funk", "Hip hop", "Jazz", "Metal", "News", "Pop", "Reggae", "Rock", "Soul"};
        const int pick = AddonUI::Choose("Radio Browser genres", genres);
        if (pick < 0)
          continue;
        query = StringUtils::ToLower(genres[pick]);
      }
      else if (type != Query::Popular)
      {
        const auto prompt = type == Query::Country ? "Country name on Radio Browser"
                                                   : "Station name on Radio Browser";
        if (!CGUIKeyboardFactory::ShowAndGetInput(query, CVariant{prompt}, false))
          continue;
        Trim(query);
        if (query.empty() || query.size() > 128)
          continue;
      }
      Stations matches;
      if (!AddonUI::Run(title, "Finding HTTPS MP3 stations on Radio Browser…",
                        [&](const auto&, auto&) { matches = Search(type, query); }))
        continue;
      if (matches.empty())
      {
        AddonUI::Notice(title, "No direct HTTPS MP3 streams found. Try another search.");
        continue;
      }
      options.clear();
      for (const auto& station : matches)
        options.emplace_back(station.name + "   ·   " + station.host);
      int index = 0;
      for (;;)
      {
        index = AddonUI::Choose("Radio Browser", options, index);
        if (index < 0)
          break;
        selected = matches[index];
        const bool saved = Saved(favorites, selected);
        const auto action = AddonUI::Choose(selected.name,
            {"Play now", saved ? "Remove from favorites" : "Save to favorites"});
        if (action < 0)
          continue;
        if (action == 1)
        {
          Change(favorites, selected, saved);
          index = -1;
        }
        break;
      }
      if (index < 0)
        continue;
    }

    std::shared_ptr<Stream> stream;
    if (!AddonUI::Run(title, "Buffering " + selected.name + "…", [&](const auto& cancel, auto& percent) {
          stream = std::make_shared<Stream>(selected);
          stream->Buffer(cancel, percent);
        }))
      continue;

    CFileItem item(STREAM, false);
    item.SetLabel(selected.name);
    item.SetMimeType("audio/mpeg");
    item.GetMusicInfoTag()->SetTitle(selected.name);
    item.GetMusicInfoTag()->SetLoaded(true);
    {
      std::lock_guard<std::mutex> lock(pendingLock);
      pending = stream;
    }
    if (g_application.PlayFile(item, ""))
      return;
  }
}
} // namespace KODI::Xbox::Radio
