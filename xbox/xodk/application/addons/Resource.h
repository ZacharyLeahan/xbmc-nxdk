// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>
#include <vector>

namespace KODI::Xbox
{
// Display data only. Actions resolve the ID against the compiled catalog and
// check the actual files again after the user has made a choice.
struct Resource
{
  std::string id;
  std::string label;
  std::string status;
  std::string summary;
  std::string details;
  std::string icon;
  bool installed;
};
} // namespace KODI::Xbox
