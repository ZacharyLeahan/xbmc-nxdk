// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <memory>
#include <string>

class XboxProjectM
{
public:
  XboxProjectM(int width, int height, const std::string& directory,
               const std::string& presetPath, const std::string& presetName);
  ~XboxProjectM();
  void Render(short (&pcm)[2][512]);
  void ChangePreset(int direction);
  void ToggleLock();
private:
  class Impl;
  std::unique_ptr<Impl> m_impl;
};
