// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace KODI::Xbox::Sunshine
{
// One unencrypted data block per frame. Reject parity and multi-block frames.
// The caller supplies complete UDP datagrams from the negotiated video peer.
class VideoReceiver
{
public:
  enum class Result { Partial, Complete, Rejected };
  Result Push(std::span<const uint8_t> packet);
  std::span<const uint8_t> Picture() const { return m_data; }
  uint32_t Frame() const { return m_frame; }
  bool Key() const { return m_key; }

private:
  std::vector<uint8_t> m_data;
  uint32_t m_frame{};
  unsigned m_expected{}, m_index{}, m_lastBytes{}, m_payload{};
  uint16_t m_seq{};
  bool m_active{}, m_key{};
};
}
