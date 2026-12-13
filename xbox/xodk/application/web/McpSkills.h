// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "BundledSkills.h"
#include <nlohmann/json.hpp>

namespace kodi::web
{
inline nlohmann::json SkillCapabilities()
{
  const auto capability = nlohmann::json::object();
  return {{"resources", capability}, {"tools", capability},
          {"extensions", {{"io.modelcontextprotocol/skills", capability}}}};
}

inline nlohmann::json SkillResponse(const std::string& method, const nlohmann::json& params)
{
  using Json = nlohmann::json;
  Json result = {{"resultType","complete"},{"cacheScope","public"},{"ttlMs",300000}};
  if (method == "server/discover")
  {
    result["supportedVersions"] = {"2026-07-28","2025-11-25"};
    result["capabilities"] = SkillCapabilities();
    result["_meta"]["io.modelcontextprotocol/serverInfo"] = {{"name","kodi-xbox"},{"version","0.2"}};
    return result;
  }
  const bool listing = method == "skills/list" || method == "resources/list";
  auto entries = Json::array();
  for (const auto& skill : xboxSkills)
  {
    const std::string uri = std::string("skill://") + skill.name + "/SKILL.md";
    Json entry = {{"uri",uri},{"frontmatter",{{"name",skill.name},{"description",skill.description}}},
      {"resources",Json::array({{{"uri",uri},{"digest",skill.digest},{"size",std::char_traits<char>::length(skill.text)}}})}};
    if (listing)
    {
      if (method == "skills/list") entries.push_back(entry);
      else entries.push_back({{"uri",uri},{"name",skill.name},{"mimeType","text/markdown"}});
    }
    else if (params.value("uri",std::string{}) == uri)
    {
      if (method == "skills/get") result["skill"] = entry;
      else result["contents"] = Json::array({{{"uri",uri},{"mimeType","text/markdown"},{"text",skill.text}}});
      return result;
    }
  }
  if (!listing) throw -32602;
  result[method == "skills/list" ? "skills" : "resources"] = entries;
  return result;
}
}
