// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "Resource.h"

namespace KODI::Xbox::KodiSounds
{
void Collect(std::vector<Resource>& items);
bool Open(const std::string& id);
std::string SelectedDirectory();
}
