// SPDX-License-Identifier: GPL-2.0-or-later
#include "OpenSubtitles.h"

#include "AddonUI.h"
#include "utils/StringUtils.h"

#include <array>
#include <stdexcept>
#include <xodk/network/tls.hpp>

namespace KODI::Xbox::Subtitles::Provider
{
// Keep credentials on the API host only. No redirects or signed links in logs.
std::string Request(const std::string& key, const std::string& token, const std::string& endpoint,
                    const std::string& payload)
{
  namespace tls = xodk::network::tls;
  tls::CertificateAuthorities ca;
  auto rc = tls::LoadCertificateAuthorities(ca, "Q:\\ca_bundle.pem");
  if (rc == tls::Result::FILE_UNREADABLE)
    rc = tls::LoadCertificateAuthorities(ca, tls::DISC_CA_BUNDLE_PATH);
  if (rc != tls::Result::SUCCESS)
    throw std::runtime_error(tls::DescribeResult(rc));
  tls::ClientSettings options;
  options.authorities = &ca;
  options.timeout = std::chrono::seconds(8);

  tls::Connection connection;
  rc = tls::Connect(connection, "api.opensubtitles.com", 443, options);
  if (rc != tls::Result::SUCCESS)
    throw std::runtime_error(tls::DescribeResult(rc));
  const auto method = payload.empty() ? "GET " : "POST ";
  auto request = method + std::string("/api/v1/") + endpoint +
      " HTTP/1.0\r\nHost: api.opensubtitles.com\r\nUser-Agent: KodiXbox v1.0\r\n"
      "Accept: application/json\r\nAccept-Encoding: identity\r\nConnection: close\r\nApi-Key: " +
      key + "\r\n";
  if (!token.empty())
    request += "Authorization: Bearer " + token + "\r\n";
  if (!payload.empty())
    request += "Content-Type: application/json\r\nContent-Length: " +
               std::to_string(payload.size()) + "\r\n";
  request += "\r\n" + payload;
  rc = tls::Send(connection, request);
  if (rc != tls::Result::SUCCESS)
    throw std::runtime_error(tls::DescribeResult(rc));
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
  std::string data;
  std::array<std::byte, 4096> block;
  while (true)
  {
    size_t got = 0;
    rc = tls::Receive(connection, block, &got);
    if (rc == tls::Result::CLOSED)
      break;
    if (rc != tls::Result::SUCCESS || !got || std::chrono::steady_clock::now() > deadline)
      throw std::runtime_error("Could not finish the OpenSubtitles request.");
    if (data.size() + got > 256 * 1024)
      throw std::runtime_error("Too many subtitle results. Narrow your search.");
    data.append(reinterpret_cast<const char*>(block.data()), got);
  }
  auto end = data.find("\r\n\r\n");
  if (end == data.npos || end < 12 || !data.starts_with("HTTP/1."))
    throw std::runtime_error("Invalid response from OpenSubtitles.");
  const auto code = data.substr(9, 3);
  if (code == "401" || code == "403" || code == "406")
    throw std::runtime_error("Check your OpenSubtitles API key and sign-in token.");
  if (code == "429" || code == "402")
    throw std::runtime_error("OpenSubtitles limit reached. Try again later.");
  if (code != "200")
    throw std::runtime_error("OpenSubtitles is unavailable. Try again later.");
  return data.substr(end + 4);
}

std::string Fetch(const std::string& url)
{
  return AddonUI::Get(url, 512 * 1024);
}
} // namespace KODI::Xbox::Subtitles::Provider
