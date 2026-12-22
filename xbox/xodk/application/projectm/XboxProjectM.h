// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <memory>
#include <string>
#include <vector>

class XboxProjectM
{
public:
  XboxProjectM(int width, int height, const std::string& directory,
               const std::string& presetPath, const std::string& presetName);
  ~XboxProjectM();
  void Render(short (&pcm)[2][512]);
  void ChangePreset(int direction);
  void ToggleLock();
  bool Locked() const;
  unsigned Selected() const;
  const std::vector<std::string>& Presets() const;
  void Select(unsigned index);
  // True from a chosen preset until it has drawn its first second or so.
  bool Loading() const;
  // The first frames after opening, before any preset has drawn.
  bool Starting() const;
private:
  class Impl;
  std::unique_ptr<Impl> m_impl;
};
