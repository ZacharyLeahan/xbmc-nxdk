// SPDX-License-Identifier: GPL-2.0-or-later
#include "OpenSubtitles.h"

#include "AddonUI.h"
#include "AtomicFile.h"
#include "FileItem.h"
#include "ServiceBroker.h"
#include "URL.h"
#include "application/Application.h"
#include "application/ApplicationComponents.h"
#include "application/ApplicationPlayer.h"
#include "cores/XboxSubRip.h"
#include "cores/VideoPlayer/Interface/StreamInfo.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIKeyboardFactory.h"
#include "utils/MemUtils.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include "utils/Variant.h"

#include <algorithm>
#include <stdexcept>
#include <windows.h>
#include <nlohmann/json.hpp>
#include <xodk/crypto/hash.hpp>

namespace KODI::Xbox::Subtitles
{
namespace
{
using Json = nlohmann::json;
namespace hash = xodk::crypto::hash;
constexpr char title[] = "OpenSubtitles";
constexpr char instructions[] =
    "Add your application key to opensubtitles.json in this Kodi profile. Keep keys private. "
    "You can also use Browse for subtitle during playback to open a local SRT.";

struct Account
{
  std::string key, token;
};

struct Match
{
  std::string name;
  unsigned id;
};

Account Load()
{
  const auto data = AddonUI::ReadProfile("opensubtitles.json", 8192);
  if (data.empty())
    return {};
  const auto json = Json::parse(data, nullptr, false);
  if (!json.is_object() || !json.contains("api_key") || !json.at("api_key").is_string() ||
      (json.contains("token") && !json.at("token").is_string()))
    throw std::runtime_error("Invalid opensubtitles.json. Check api_key and optional token.");
  Account account{json.at("api_key").get<std::string>(), json.value("token", "")};
  for (const auto& value : {account.key, account.token})
    for (unsigned char c : value)
      if (c < 33 || c > 126)
        throw std::runtime_error("Invalid OpenSubtitles credential format.");
  return account;
}

bool Trusted(const std::string& url)
{
  if (!url.starts_with("https://") || url.size() > 4096 ||
      url.find_first_of("@#\\") != url.npos)
    return false;
  for (unsigned char c : url)
    if (c <= 32 || c >= 127)
      return false;
  const auto split = url.find('/', 8);
  if (split == url.npos)
    return false;
  const auto host = url.substr(8, split - 8);
  if (host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.") != host.npos)
    return false;
  return host == "opensubtitles.com" || host == "opensubtitles.org" ||
         host.ends_with(".opensubtitles.com") || host.ends_with(".opensubtitles.org");
}

std::vector<Match> Search(const Account& account, const std::string& query, const std::string& lang)
{
  const auto response = Provider::Request(account.key, account.token,
      "subtitles?languages=" + lang + "&query=" + CURL::Encode(query), "");
  auto json = Json::parse(response, nullptr, false);
  if (!json.contains("data") || !json.at("data").is_array())
    throw std::runtime_error("Invalid subtitle search response.");
  std::vector<Match> results;
  for (const auto& item : json["data"])
  {
    if (!item.contains("attributes"))
      continue;
    const auto& details = item.at("attributes");
    if (!details.contains("files") || !details.at("files").is_array() ||
        !details.contains("language") || details.at("language") != lang)
      continue;
    for (const auto& file : details.at("files"))
    {
      if (!file.contains("file_id") || !file.at("file_id").is_number_unsigned() ||
          file.at("file_id") == 0 || file.at("file_id") > 0x7fffffff ||
          !file.contains("file_name") || !file.at("file_name").is_string())
        continue;
      const auto label = file.at("file_name").get<std::string>();
      if (label.empty() || label.size() > 256 || label.find_first_of("[]\r\n") != label.npos)
        continue;
      results.push_back({label, file.at("file_id").get<unsigned>()});
      if (results.size() >= 50)
        return results;
    }
  }
  return results;
}

std::string Download(const Account& account, unsigned id)
{
  const auto payload = Json{{"file_id", id}, {"sub_format", "srt"}}.dump();
  const auto response = Provider::Request(account.key, account.token, "download", payload);
  auto json = Json::parse(response, nullptr, false);
  if (!json.contains("link") || !json.at("link").is_string())
    throw std::runtime_error("OpenSubtitles did not provide a download.");
  auto link = json.at("link").get<std::string>();
  if (!Trusted(link))
    throw std::runtime_error("Unrecognized subtitle download host.");
  return Provider::Fetch(link);
}

bool Activate(const std::string& movie, const std::string& file)
{
  const auto player = CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>();
  if (!player->IsPlayingVideo() || g_application.CurrentFileItem().GetDynPath() != movie)
    throw std::runtime_error("Video changed. No subtitle was applied.");
  player->AddSubtitle(file);
  const auto index = player->GetSubtitle();
  if (index < 0)
    throw std::runtime_error("Kodi could not load this subtitle.");
  SubtitleStreamInfo active{};
  player->GetSubtitleStreamInfo(index, active);
  if (!player->GetSubtitleVisible() || !active.valid || active.name != TrackName(file))
    throw std::runtime_error("Kodi could not select this SRT.");
  return true;
}

bool Find()
{
  const auto player = CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>();
  if (!player->IsPlayingVideo())
  {
    AddonUI::Notice(title, Load().key.empty() ? instructions :
        "Key configured. During a video open Subtitle settings and choose Download subtitle.");
    return false;
  }
  const auto& item = g_application.CurrentFileItem();
  const auto movie = item.GetDynPath();
  const auto folder = CSpecialProtocol::TranslatePath("special://profile/SubtitleCache/");
  const auto prefix = hash::FormatDigestHex(hash::HashBytesSHA256(movie)).substr(0, 16) + "-";
  const auto cached = Cached(movie);
  if (!cached.empty())
  {
    std::vector<std::string> choices;
    for (const auto& file : cached)
      choices.push_back(TrackName(file));
    choices.emplace_back("Search OpenSubtitles");
    const auto choice = AddonUI::Choose(title, choices);
    if (choice < 0)
      return false;
    if (static_cast<size_t>(choice) < cached.size())
      return Activate(movie, cached[choice]);
  }
  const auto account = Load();
  if (account.key.empty())
  {
    AddonUI::Notice(title, instructions);
    return false;
  }
  constexpr const char* langs[] = {"en","es","fr","de","it","pt","pt-br","nl","sv","pl","ja","ko","zh-cn"};
  const int selected = AddonUI::Choose("Subtitle language",
      {"English","Spanish","French","German","Italian","Portuguese","Portuguese (Brazil)",
       "Dutch","Swedish","Polish","Japanese","Korean","Chinese (Simplified)"});
  if (selected < 0)
    return false;
  const std::string lang = langs[selected];
  auto query = item.GetLabel();
  if (query.empty() && URIUtils::IsDOSPath(movie))
  {
    query = URIUtils::GetFileName(movie);
    URIUtils::RemoveExtension(query);
  }
  if (query.empty() || query.size() > 120 || query.find_first_of("/\\?#[]") != query.npos)
    query.clear();
  const int action = query.empty() ? 0 :
      AddonUI::Choose(title, {"Edit search title", "Search for " + query}, 1);
  if (action < 0 || ((action == 0 || query.empty()) &&
      !CGUIKeyboardFactory::ShowAndGetInput(query, CVariant{"Movie or episode title"}, false)))
    return false;
  if (query.empty() || query.size() > 120 || query.find_first_of("/\\?#[]\r\n") != query.npos)
    throw std::runtime_error("Use a short title, without a URL or folder.");
  if (!CGUIDialogYesNo::ShowAndGetInput(title, "Send the search title “" + query +
      "” and language (" + lang + ") to OpenSubtitles?"))
    return false;
  std::vector<Match> results;
  if (!AddonUI::Run(title, "Looking for subtitles…", [&](const auto&, auto&) {
        results = Search(account, query, lang);
      }))
    return false;
  if (results.empty())
  {
    AddonUI::Notice(title, "No matching subtitles. Try another title or language.");
    return false;
  }
  std::vector<std::string> labels;
  for (const auto& match : results)
    labels.push_back(match.name);
  int pick = AddonUI::Choose("Choose a matching release", labels);
  if (pick < 0 || !CGUIDialogYesNo::ShowAndGetInput(title, "Download " + labels[pick] +
           "? This can use one download from your account quota."))
    return false;
  const auto id = results[pick].id;
  const auto file = folder + prefix + lang + "-" + std::to_string(id) + ".srt";
  std::string bytes;
  if (!AddonUI::Run(title, "Downloading and checking SubRip cues…", [&](const auto& cancel, auto&) {
        bytes = Download(account, id);
        if (cancel)
          return;
        KODI::MEMORY::MemoryStatus memory{};
        KODI::MEMORY::GetMemoryStatus(&memory);
        CXboxSubRip track;
        if (bytes.empty() || bytes.size() > 512 * 1024 ||
            (memory.availPhys && bytes.size() > memory.availPhys / 8) ||
            bytes.find('\0') != bytes.npos || !track.Load(bytes))
          throw std::runtime_error("No usable UTF-8 SubRip cues in this download.");
      }))
    return false;
  if ((!XFILE::CDirectory::Exists(folder) && !XFILE::CDirectory::Create(folder)) ||
      !AtomicFile::WriteAtomic(file, bytes))
    throw std::runtime_error("Could not save subtitles. Check free space.");
  return Activate(movie, file);
}
} // namespace

std::vector<std::string> Cached(const std::string& source)
{
  if (source.empty())
    return {};
  const auto folder = CSpecialProtocol::TranslatePath("special://profile/SubtitleCache/");
  const auto prefix = hash::FormatDigestHex(hash::HashBytesSHA256(source)).substr(0, 16) + "-";
  WIN32_FIND_DATA entry{};
  std::vector<std::string> cached;
  auto handle = FindFirstFileA((folder + prefix + "*.srt").c_str(), &entry);
  if (handle != INVALID_HANDLE_VALUE)
  {
    do
    {
      const std::string leaf(entry.cFileName);
      if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
          leaf.find("..") == leaf.npos && leaf.starts_with(prefix) && leaf.ends_with(".srt") &&
          leaf.find_first_not_of("0123456789-abcdefghijklmnopqrstuvwxyz.") == leaf.npos)
        cached.emplace_back(folder + leaf);
    } while (cached.size() < 50 && FindNextFileA(handle, &entry));
    FindClose(handle);
  }
  std::sort(cached.begin(), cached.end());
  return cached;
}

std::string TrackName(const std::string& path)
{
  const auto file = URIUtils::GetFileName(path);
  // Hide the per-video key. Retain the provider ID to distinguish releases.
  if (file.size() > 21 && file[16] == '-' && file.ends_with(".srt"))
    return "Saved · " + file.substr(17, file.size() - 21);
  return file;
}

bool Browse()
{
  try
  {
    return Find();
  }
  catch (const std::exception& error)
  {
    AddonUI::Notice(title, error.what());
    return false;
  }
}
} // namespace KODI::Xbox::Subtitles
