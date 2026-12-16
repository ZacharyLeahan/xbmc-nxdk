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
    {
      engine.addPresetURL(presetPath, presetName, {3, 3});
      names.push_back(presetName);
    }
    for (const auto* name : {"Circles", "Orbits", "Stereo lines"})
    {
      engine.addPresetURL(directory + "\\" + name + ".milk", name, {3, 3});
      names.emplace_back(name);
    }
    engine.selectPreset(0, true);
  }
  projectM engine;
  std::vector<std::string> names;
  int pending{-1};
};

XboxProjectM::XboxProjectM(int width, int height, const std::string& directory,
                           const std::string& presetPath, const std::string& presetName)
  : m_impl(std::make_unique<Impl>(width, height, directory, presetPath, presetName)) {}
XboxProjectM::~XboxProjectM() = default;

void XboxProjectM::Render(short (&pcm)[2][512])
{
  if (m_impl->pending >= 0)
  {
    m_impl->engine.selectPreset(static_cast<unsigned>(m_impl->pending), true);
    m_impl->pending = -1;
  }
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

bool XboxProjectM::Locked() const
{
  return m_impl->engine.isPresetLocked();
}

unsigned XboxProjectM::Selected() const
{
  unsigned index = 0;
  m_impl->engine.selectedPresetIndex(index);
  return index;
}

const std::vector<std::string>& XboxProjectM::Presets() const
{
  return m_impl->names;
}

void XboxProjectM::Select(unsigned index)
{
  if (index >= m_impl->engine.getPlaylistSize())
    return;
  // Change GL resources inside the next captured render state.
  m_impl->pending = static_cast<int>(index);
  m_impl->engine.setPresetLock(true);
}
