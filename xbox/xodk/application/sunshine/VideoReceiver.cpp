// SPDX-License-Identifier: GPL-2.0-or-later
#include "VideoReceiver.h"

namespace KODI::Xbox::Sunshine
{
VideoReceiver::Result VideoReceiver::Push(std::span<const uint8_t> p)
{
  auto reject = [&] {
    m_active = false;
    m_data.clear();
    return Result::Rejected;
  };
  if (p.size() <= 32 || p.size() > 1500 || p[0] != 0x90 || p[27] != 0)
    return reject();
  auto le32 = [&](unsigned pos) {
    return p[pos] | (p[pos+1] << 8) | (p[pos+2] << 16) | (uint32_t(p[pos+3]) << 24);
  };
  const uint16_t seq = (p[2] << 8) | p[3];
  const uint32_t frame = le32(20), fec = le32(28);
  const unsigned count = fec >> 22, index = (fec >> 12) & 1023;
  const bool first = index == 0, last = index + 1 == count;
  if (!count || count > 255 || index >= count || (fec & 0xff0) ||
      p[24] != (1 | (first ? 4 : 0) | (last ? 2 : 0)))
    return reject();
  auto payload = p.subspan(32);
  if (first)
  {
    if (payload.size() < 8 || payload[0] != 1 || (payload[3] != 1 && payload[3] != 2))
      return reject();
    m_key = payload[3] == 2;
    m_lastBytes = payload[4] | (payload[5] << 8);
    m_payload = payload.size();
    m_expected = count;
    m_frame = frame;
    m_seq = seq;
    m_index = 0;
    m_active = true;
    m_data.clear();
  }
  if (!m_active || m_frame != frame || seq != m_seq || m_index != index ||
      m_expected != count || payload.size() != m_payload || !m_lastBytes ||
      m_lastBytes > m_payload || (first && last && m_lastBytes <= 8))
    return reject();
  if (last)
    payload = payload.first(m_lastBytes);
  if (first)
    payload = payload.subspan(8);
  m_data.insert(m_data.end(), payload.begin(), payload.end());
  ++m_index;
  ++m_seq;
  m_active = !last;
  return last ? Result::Complete : Result::Partial;
}
}
