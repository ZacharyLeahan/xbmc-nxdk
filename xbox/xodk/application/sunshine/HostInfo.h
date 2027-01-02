// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <xodk/network/network.hpp>
#include <optional>
#include <string>

namespace KODI::Xbox::Sunshine
{
// Unauthenticated host metadata for the pre-pairing screen only.
struct HostInfo
{
  std::string name;
  std::string version;
  uint16_t httpsPort;
  uint32_t codecs;
  bool busy;
};

std::optional<HostInfo> QueryHost(xodk::network::Ipv4Address address, uint16_t port = 47989);
}
