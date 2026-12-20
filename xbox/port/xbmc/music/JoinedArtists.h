// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>
#include <string_view>
#include <vector>

/*! Split a credit such as "Lead, Guest" or "Lead feat. Guest" into its names.
 Returns nothing for a single name. "Name, The" and "Name, Jr." stay whole. A comma can
 also belong to one act ("Earth, Wind & Fire"), so callers must check the lead's own entry. */
inline std::vector<std::string> SplitJoinedArtist(std::string_view name)
{
  std::vector<std::string> names;
  while (!name.empty())
  {
    size_t end = std::string_view::npos, length = 0;
    for (const std::string_view separator : {", ", " feat. ", " ft. ", " featuring "})
    {
      const auto at = name.find(separator);
      if (at < end)
      {
        end = at;
        length = separator.size();
      }
    }
    const auto part = name.substr(0, end);
    if (part.empty() || (!names.empty() && (part == "The" || part.substr(0, 4) == "The " ||
                                            part == "Jr." || part == "Sr.")))
      return {};
    names.emplace_back(part);
    if (end == std::string_view::npos)
      break;
    name.remove_prefix(end + length);
  }
  if (names.size() < 2)
    names.clear();
  return names;
}
