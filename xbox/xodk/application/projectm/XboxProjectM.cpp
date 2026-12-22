// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxProjectM.h"
#include "projectM.hpp"
#include <algorithm>
#include <cctype>
#include <xodk/runtime/memory.hpp>

namespace
{
// Every .milk file in the folder, by name without case. The stock three are
// always present (the window checks them), so the list is never empty.
std::vector<std::string> PresetNames(const std::string& directory)
{
  std::vector<std::string> names;
  if (DIR* dir = opendir(directory.c_str()))
  {
    while (const dirent* entry = readdir(dir))
    {
      const std::string file = entry->d_name;
      if (file.size() > 5)
      {
        std::string ext = file.substr(file.size() - 5);
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
        if (ext == ".milk")
          names.push_back(file.substr(0, file.size() - 5));
      }
    }
    closedir(dir);
  }
  const auto lower = [](std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
  };
  std::sort(names.begin(), names.end(),
            [&](const std::string& a, const std::string& b) { return lower(a) < lower(b); });
  return names;
}

projectM::Settings Settings(int width, int height, const std::string& directory)
{
  projectM::Settings settings{};
  settings.windowWidth = width;
  settings.windowHeight = height;
  settings.presetURL = directory;
  settings.meshX = 24;
  settings.meshY = 18;
  settings.fps = 30;
  // The frame lives in two textures. 512 is sharper on a TV and costs 2 MB;
  // keep 256 (0.5 MB) on a stock 64 MB console.
  settings.textureSize = xodk::runtime::memory::GetTotalMemoryBytes() > (96u << 20) ? 512 : 256;
  settings.presetDuration = 25;
  settings.shuffleEnabled = true; // Timed changes pick at random; Next and Previous still step in order.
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
    for (const auto& name : PresetNames(directory))
    {
      engine.addPresetURL(directory + "\\" + name + ".milk", name, {3, 3});
      names.push_back(name);
    }
    engine.selectPreset(0, true);
  }
  projectM engine;
  std::vector<std::string> names;
  int pending{-1};
  // Frames left before a new preset counts as shown. The first preset also
  // compiles, and its frame textures start blank.
  unsigned settle{24};
  unsigned frames{0};
  unsigned shown{~0u};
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
    m_impl->settle = 24;
  }
  else if (m_impl->settle)
    --m_impl->settle;
  m_impl->engine.pcm()->addPCM16(pcm);
  m_impl->engine.renderFrame();
  if (m_impl->frames < 45)
    ++m_impl->frames;
  // Shuffle changes presets on its own every 25 seconds. Treat those like
  // a chosen preset so the loading label covers them too.
  unsigned index = 0;
  if (m_impl->engine.selectedPresetIndex(index) && index != m_impl->shown)
  {
    if (m_impl->shown != ~0u)
      m_impl->settle = 24;
    m_impl->shown = index;
  }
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
    m_impl->settle = 24;
  }
}

bool XboxProjectM::Starting() const
{
  return m_impl->frames < 45;
}

bool XboxProjectM::Loading() const
{
  return m_impl->pending >= 0 || m_impl->settle;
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
