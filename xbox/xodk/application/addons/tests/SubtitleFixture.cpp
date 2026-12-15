// SPDX-License-Identifier: GPL-2.0-or-later
// Test double for SubtitleTransport.cpp. Only link into a disposable test XBE.
// No network, secrets or real media titles. Separate translation unit so the
// normal target cannot be switched to test behavior at runtime.
#include "../OpenSubtitles.h"

#include <stdexcept>

namespace KODI::Xbox::Subtitles::Provider
{
std::string Request(const std::string& key, const std::string& token, const std::string& endpoint,
                    const std::string& payload)
{
  if (key != "fictional" || !token.empty())
    throw std::runtime_error("This fixture does not accept real credentials.");
  if (endpoint.starts_with("subtitles?languages=es&query="))
    return R"({"data":[]})";
  if (endpoint.starts_with("subtitles?languages=en&query="))
    return R"({"data":[{"attributes":{"language":"en","files":[{"file_id":123,"file_name":"Chromatic Test English.srt"},{"file_id":124,"file_name":"Damaged download.srt"},{"file_id":125,"file_name":"Invalid mirror.srt"}]}},{"attributes":{"language":"de","files":[{"file_id":321,"file_name":"Filtered.srt"}]}}]})";
  if (endpoint == "download" && payload.find("\"sub_format\":\"srt\"") != std::string::npos)
  {
    if (payload.find("123") != std::string::npos)
      return R"({"link":"https://www.opensubtitles.com/test/123"})";
    if (payload.find("124") != std::string::npos)
      return R"({"link":"https://www.opensubtitles.com/test/124"})";
    if (payload.find("125") != std::string::npos)
      return R"({"link":"https://opensubtitles.com.invalid/125"})";
  }
  throw std::runtime_error("Unexpected test request.");
}

std::string Fetch(const std::string& url)
{
  if (url.ends_with("/124"))
    return "not a subtitle";
  if (!url.ends_with("/123"))
    throw std::runtime_error("Unexpected test download.");
  return "1\n00:00:00,000 --> 00:00:30,000\nFirst cue\n\n"
         "2\n00:00:30,000 --> 00:04:00,000\nSecond cue\n\n"
         "3\n00:04:00,000 --> 00:05:59,000\nThird cue\n";
}
} // namespace KODI::Xbox::Subtitles::Provider
