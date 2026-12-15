// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

namespace KODI::Xbox::Appearance
{
void Browse();
std::string Theme();
std::string SoundVoice();
void FinishPreview(bool loaded);
bool PreviewingPreset();
void EndPresetPreview();
bool Preset(std::string& path, std::string& label);
} // namespace KODI::Xbox::Appearance
