// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "Resource.h"

namespace KODI::Xbox::Appearance
{
void Collect(std::vector<Resource>& items);
bool Open(const std::string& id);
std::string Theme();
std::string SoundVoice();
void FinishPreview(bool loaded);
bool PreviewingPreset();
void EndPresetPreview();
bool Preset(std::string& path, std::string& label);
} // namespace KODI::Xbox::Appearance
