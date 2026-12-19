// SPDX-License-Identifier: MIT
#pragma once
#include <cctype>
#include <string>

namespace kodi::ftp {

struct SiteCommand {
    std::string name;     // lower case, without a leading "XBMC."
    std::string argument; // as typed, without the outer parentheses
};

// SITE commands as XBMC clients send them: "RunXBE F:\Games\Halo\default.xbe", "RunXBE(F:\Games\Halo\default.xbe)",
// and either with an "XBMC." prefix.
inline SiteCommand ParseSite(const std::string &line)
{
    const auto trim = [](std::string text) {
        const auto first = text.find_first_not_of(" \t");
        if (first == std::string::npos)
            return std::string{};
        return text.substr(first, text.find_last_not_of(" \t") - first + 1);
    };
    const std::string text = trim(line);
    const size_t end = text.find_first_of(" \t(");
    SiteCommand command{text.substr(0, end), end == std::string::npos ? "" : trim(text.substr(end))};
    for (char &character : command.name)
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    if (command.name.rfind("xbmc.", 0) == 0)
        command.name.erase(0, 5);
    if (command.argument.size() >= 2 && command.argument.front() == '(' && command.argument.back() == ')')
        command.argument = trim(command.argument.substr(1, command.argument.size() - 2));
    return command;
}

// A path as a person types it, for the FTP server's own resolver: quotes are dropped, and "F:\Games" becomes "/F/Games".
inline std::string SitePath(std::string path)
{
    if (path.size() >= 2 && path.front() == '"' && path.back() == '"')
        path = path.substr(1, path.size() - 2);
    if (path.size() >= 2 && path[1] == ':' && std::isalpha(static_cast<unsigned char>(path[0])))
        path = std::string("/") + path[0] + "/" + path.substr(2);
    return path;
}

}  // namespace kodi::ftp
