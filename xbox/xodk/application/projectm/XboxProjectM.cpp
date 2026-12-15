// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxProjectM.h"
#include "projectM.hpp"
#include <algorithm>

namespace
{
projectM::Settings Settings(int width, int height, const std::string& directory)
{
  projectM::Settings settings{};
  settings.windowWidth = width;
  settings.windowHeight = height;
  settings.presetURL = directory;
  settings.meshX = 24;
  settings.meshY = 18;
  settings.fps = 30;
  settings.textureSize = 256;
  settings.presetDuration = 35;
  settings.smoothPresetDuration = 2;
  settings.beatSensitivity = 1.0f;
  settings.aspectCorrection = true;
  settings.easterEgg = 0.1f;
  return settings;
}
}
class XboxProjectM::Impl
{
public:
  Impl(int width, int height, const std::string& directory,
       const std::string& presetPath, const std::string& presetName)
    : engine(Settings(width, height, directory), projectM::FLAG_DISABLE_PLAYLIST_LOAD)
  {
    if (!presetPath.empty())
      engine.addPresetURL(presetPath, presetName, {3, 3});
    for (const auto* name : {"Circles", "Orbits", "Stereo lines"})
      engine.addPresetURL(directory + "\\" + name + ".milk", name, {3, 3});
    engine.selectPreset(0, true);
  }
  projectM engine;
};

XboxProjectM::XboxProjectM(int width, int height, const std::string& directory,
                           const std::string& presetPath, const std::string& presetName)
  : m_impl(std::make_unique<Impl>(width, height, directory, presetPath, presetName)) {}
XboxProjectM::~XboxProjectM() = default;

void XboxProjectM::Render(short (&pcm)[2][512])
{
  m_impl->engine.pcm()->addPCM16(pcm);
  m_impl->engine.renderFrame();
}

void XboxProjectM::ChangePreset(int direction)
{
  auto& engine = m_impl->engine;
  unsigned index = 0;
  engine.selectedPresetIndex(index);
  const auto size = engine.getPlaylistSize();
  if (size)
  {
    const auto next = direction > 0 ? (index + 1) % size : (index + size - 1) % size;
    engine.selectPreset(next, true);
  }
}

void XboxProjectM::ToggleLock()
{
  auto& engine = m_impl->engine;
  engine.setPresetLock(!engine.isPresetLocked());
}
