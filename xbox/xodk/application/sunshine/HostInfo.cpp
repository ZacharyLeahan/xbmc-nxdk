// SPDX-License-Identifier: GPL-2.0-or-later
#include "HostInfo.h"
#include <xodk/network/sockets.hpp>
#include <charconv>
#include <chrono>

namespace KODI::Xbox::Sunshine
{
namespace
{
std::string_view Field(std::string_view xml, const std::string& name)
{
  const auto start = xml.find("<" + name + ">");
  if (start == xml.npos)
    return {};
  xml.remove_prefix(start + name.size() + 2);
  const auto end = xml.find("</" + name + ">");
  if (end == xml.npos || end > 128 || xml.find('<') != end)
    return {};
  return xml.substr(0, end);
}

template<typename T>
bool Number(std::string_view value, T& result)
{
  if (value.empty())
    return false;
  const auto end = value.data() + value.size();
  const auto parsed = std::from_chars(value.data(), end, result);
  return parsed.ec == std::errc{} && parsed.ptr == end;
}
}

std::optional<HostInfo> QueryHost(xodk::network::Ipv4Address address, uint16_t port)
{
  using namespace xodk::network;
  using namespace std::chrono;
  TcpConnection client;
  if (Connect(client, {address, port}, 5s) != Result::SUCCESS)
    return {};
  const std::string request = "GET /serverinfo?uniqueid=KodiXbox HTTP/1.0\r\nHost: " +
      FormatAddress(address) + ":" + std::to_string(port) + "\r\nConnection: close\r\n\r\n";
  if (Send(client, request, nullptr, 3s) != Result::SUCCESS)
    return {};

  const auto deadline = steady_clock::now() + 4s;
  std::string response;
  std::array<std::byte, 2048> part;
  while (!response.contains("</root>"))
  {
    const auto left = duration_cast<milliseconds>(deadline - steady_clock::now());
    size_t size{};
    if (left <= 0ms || Receive(client, part, &size, left) != Result::SUCCESS ||
        !size || response.size() + size > 16384)
      return {};
    response.append(reinterpret_cast<const char*>(part.data()), size);
  }
  const auto split = response.find("\r\n\r\n");
  if (split == response.npos ||
      !(response.starts_with("HTTP/1.1 200 ") || response.starts_with("HTTP/1.0 200 ")))
    return {};
  const auto xml = std::string_view(response).substr(split + 4);
  if (!xml.contains("<root status_code=\"200\""))
    return {};
  HostInfo info{};
  info.name = Field(xml, "hostname");
  info.version = Field(xml, "appversion");
  info.busy = Field(xml, "state").ends_with("_BUSY");
  if (info.name.empty() || info.version.empty() ||
      !Number(Field(xml, "HttpsPort"), info.httpsPort) || !info.httpsPort ||
      !Number(Field(xml, "ServerCodecModeSupport"), info.codecs))
    return {};
  return info;
}
}
