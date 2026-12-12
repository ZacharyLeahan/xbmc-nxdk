// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <memory>
#include <string>
class CNXDKPlayer;
class CXboxMusic
{
public:
  CXboxMusic();
  ~CXboxMusic();
  bool Open(const std::string& path, CNXDKPlayer& player);
  bool Run(CNXDKPlayer& player);
  static bool Supports(const std::string& path);
  const char* CodecName() const;
#ifdef KODI_XODK_APPLICATION
  static void EnableWaveform(bool enabled);
  static void GetWaveform(short (&samples)[2][512]);
#endif
  static std::array<float, 2> Levels();

private:
  struct Decoder;
  std::unique_ptr<Decoder> m_decoder;
};
