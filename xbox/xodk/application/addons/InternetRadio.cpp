// SPDX-License-Identifier: GPL-2.0-or-later
#include "InternetRadio.h"

#include "AddonUI.h"
#include "FileItem.h"
#include "URL.h"
#include "application/Application.h"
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
#include <sstream>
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

struct Station
{
  std::string name, host, target;
};

bool Parse(const std::string& name, const std::string& url, Station& station)
{
  if (!url.starts_with("https://") || url.size() > 1024 ||
      url.find_first_of("@#\\") != std::string::npos)
    return false;
  const auto pos = url.find('/', 8);
  if (pos == std::string::npos)
    return false;
  auto host = url.substr(8, pos - 8);
  if (host.ends_with(":443"))
    host.resize(host.size() - 4);
  if (host.empty() || host.size() > 253 || host.find('.') == std::string::npos ||
      host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.") !=
          std::string::npos || host.find_first_not_of("0123456789.") == std::string::npos)
    return false;
  for (unsigned char c : url)
    if (c < 33 || c >= 127)
      return false;
  auto label = name;
  StringUtils::Trim(label);
  if (label.empty() || label.size() > 100 || label.find_first_of("[]\r\n") != std::string::npos)
    label = host;
  station = {label, host, url.substr(pos)};
  return true;
}

std::vector<Station> LocalStations()
{
  std::istringstream file(AddonUI::ReadProfile("radio.m3u"));
  std::string line, name;
  std::vector<Station> list;
  while (list.size() < 100 && std::getline(file, line))
  {
    StringUtils::Trim(line);
    if (line.starts_with("#EXTINF:") && line.find(',') != line.npos)
      name = line.substr(line.find(',') + 1);
    else if (!line.empty() && line[0] != '#')
    {
      Station entry;
      if (Parse(name, line, entry))
        list.emplace_back(std::move(entry));
      name.clear();
    }
  }
  return list;
}

std::vector<Station> Search(const std::string& name)
{
  std::string query = "/json/stations/search?codec=MP3&hidebroken=true&order=clickcount&reverse=true&limit=48";
  if (!name.empty())
    query += "&name=" + CURL::Encode(name);
  const auto data = AddonUI::Get("https://de1.api.radio-browser.info" + query);
  const auto results = nlohmann::json::parse(data, nullptr, false);
  if (!results.is_array())
    throw std::runtime_error("Invalid response from Radio Browser.");
  std::vector<Station> list;
  for (const auto& row : results)
  {
    Station entry;
    if (row.contains("name") && row.at("name").is_string() && row.contains("url_resolved") &&
        row.at("url_resolved").is_string() &&
        Parse(row.at("name").get<std::string>(), row.at("url_resolved").get<std::string>(), entry))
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
  std::vector<Station> local;
  try
  {
    local = LocalStations();
  }
  catch (const std::exception& error)
  {
    AddonUI::Notice(title, error.what());
    return;
  }
  for (;;)
  {
    std::vector<std::string> options = {"Popular on Radio Browser", "Search Radio Browser",
                                        "How to add stations"};
    for (const auto& station : local)
      options.emplace_back(station.name + "   ·   " + station.host);
    const int choice = AddonUI::Choose(title, options);
    if (choice < 0)
      return;
    if (choice == 2)
    {
      AddonUI::Notice(title, "Put radio.m3u in this profile with one direct HTTPS MP3 stream "
                             "per line. Include #EXTINF:-1,Station name above each URL.");
      continue;
    }
    Station selected;
    if (choice < 2)
    {
      std::string query;
      if (choice == 1 &&
          (!CGUIKeyboardFactory::ShowAndGetInput(query, CVariant{"Search Radio Browser by name"}, false) ||
           query.empty() || query.size() > 128))
        continue;
      std::vector<Station> matches;
      if (!AddonUI::Run(title, "Finding HTTPS MP3 stations on Radio Browser…",
                        [&](const auto&, auto&) { matches = Search(query); }))
        continue;
      if (matches.empty())
      {
        AddonUI::Notice(title, "No direct HTTPS MP3 streams found. Try another station name.");
        continue;
      }
      options.clear();
      for (const auto& station : matches)
        options.emplace_back(station.name + "   ·   " + station.host);
      const int index = AddonUI::Choose("Radio Browser", options);
      if (index < 0)
        continue;
      selected = matches[index];
    }
    else
      selected = local[choice - 3];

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
