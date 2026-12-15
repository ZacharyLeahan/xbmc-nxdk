// SPDX-License-Identifier: GPL-2.0-or-later
#include "LibrarySetup.h"
#include "AddonUI.h"
#include "StagedTree.h"
#include "StorageBudget.h"
#include "GamePreviewRepair.h"
#include "MediaPack.h"
#include "InstallerMedia.h"

#include "FileItem.h"
#include "GamePreview.h"
#include "ServiceBroker.h"
#include "TextureDatabase.h"
#include "dialogs/GUIDialogBusy.h"
#include "dialogs/GUIDialogFileBrowser.h"
#include "dialogs/GUIDialogOK.h"
#include "dialogs/GUIDialogProgress.h"
#include "dialogs/GUIDialogSelect.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIKeyboardFactory.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/LocalizeStrings.h"
#include "guilib/Texture.h"
#include "storage/MediaManager.h"
#include "threads/Event.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"

#include "platform/xbox/filesystem/XboxGameLibrary.h"
#include "platform/xbox/filesystem/GameWallIndex.h"
#include "platform/xbox/filesystem/SnesLibrary.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <future>
#include <set>
#include <utility>

#include <windows.h>

namespace
{
constexpr char videos[] = ".mp4|.xmv|.wmv|.avi|.mpg";
using Choices = std::map<std::string, std::string>;

template<typename Function>
bool WhileBusy(Function work,
               const std::atomic<int>* percentage = nullptr,
               int heading = 39444,
               const std::atomic<int>* checked = nullptr,
               int total = 0)
{
  CEvent done;
  std::atomic<bool> cancel{false};
  auto worker = std::async(std::launch::async, [&] {
    struct Signal { CEvent& event; ~Signal() { event.Set(); } } signal{done};
    work(cancel);
  });
  auto* progress = percentage ? CServiceBroker::GetGUI()->GetWindowManager()
                                    .GetWindow<CGUIDialogProgress>(WINDOW_DIALOG_PROGRESS) : nullptr;
  bool completed;
  if (progress)
  {
    const bool indexing = checked && total < 0;
    if (indexing && done.Wait(std::chrono::milliseconds(120)))
    {
      worker.get();
      return true;
    }
    progress->SetHeading(heading);
    progress->SetCanCancel(true);
    progress->SetPercentage(0);
    if (indexing)
      progress->SetText("Preparing Games index…");
    progress->Open();
    if (indexing)
      progress->ShowProgressBar(false);
    while (!done.Wait(std::chrono::milliseconds(16)) && !progress->IsCanceled())
    {
      if (indexing)
        progress->SetText(StringUtils::Format("Building Games index… {} entries checked", checked->load()));
      else if (checked)
      {
        const int count = checked->load();
        progress->SetText(count < total
                              ? StringUtils::Format(g_localizeStrings.Get(39465), count, total)
                              : g_localizeStrings.Get(39466));
      }
      if (!indexing)
        progress->SetPercentage(percentage->load());
      progress->Progress();
    }
    completed = !progress->IsCanceled();
    if (!completed)
    {
      cancel = true;
      progress->SetText("Canceling…");
      while (worker.wait_for(std::chrono::milliseconds(16)) != std::future_status::ready)
        progress->Progress();
    }
    progress->Close();
    progress->ShowProgressBar(true);
  }
  else
    completed = CGUIDialogBusy::WaitOnEvent(done, 100, true);
  cancel = true;
  worker.get();
  return completed;
}

bool VersionHasClip(const CFileItem& item, const Choices& choices)
{
  const auto saved = choices.find(StringUtils::ToLower(item.GetPath()));
  if (saved != choices.end() && CGamePreview::CanDecode(saved->second))
    return true;
  for (const auto& path : CGamePreview::CandidatePaths(item))
    if (XFILE::CFile::Exists(path) && CGamePreview::CanDecode(path))
      return true;
  if (!URIUtils::HasExtension(item.GetPath(), ".xbe"))
    return false;
  const auto shared = FindEmustationXboxPreview(item.GetPath());
  return !shared.empty() && CGamePreview::CanDecode(shared);
}

enum class PreviewSource
{
  Direct,
  Grouped,
  Missing
};

PreviewSource ResolvePreview(const CFileItem& game,
                             const Choices& choices,
                             const std::atomic<bool>& cancel)
{
  CFileItem primary(game.GetPath(), false);
  primary.SetProperty("game.preview", game.GetProperty("game.preview"));
  primary.SetProperty("snes.emulator", game.GetProperty("snes.emulator"));
  primary.SetArt("boxfront", game.GetArt("boxfront"));
  if (VersionHasClip(primary, choices))
    return PreviewSource::Direct;
  const auto& versions = game.GetProperty("game.other");
  for (unsigned i = 0; i < versions.size(); ++i)
  {
    CFileItem alternate(versions[i]["path"].asString(), false);
    alternate.SetProperty("game.preview", versions[i]["preview"]);
    alternate.SetProperty("snes.emulator", versions[i]["emulator"]);
    if (cancel)
      return PreviewSource::Missing;
    if (VersionHasClip(alternate, choices))
      return PreviewSource::Grouped;
  }
  return PreviewSource::Missing;
}

std::string SearchKey(const std::string& title)
{
  std::string key;
  for (unsigned char c : StringUtils::ToLower(title))
    if (c >= 128 || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) key += c;
  return key;
}

std::string CandidateCover(std::string clip)
{
  StringUtils::Replace(clip, '/', '\\');
  const auto videosFolder = StringUtils::ToLower(std::as_const(clip)).rfind("\\videos\\");
  if (videosFolder == std::string::npos) return {};
  clip.replace(videosFolder, 8, "\\boxart\\");
  for (const char* extension : {".png", ".jpg", ".jpeg"})
  {
    const auto cover = URIUtils::ReplaceExtension(clip, extension);
    if (XFILE::CFile::Exists(cover)) return cover;
  }
  return {};
}

void AddRow(CGUIDialogSelect& dialog, const std::string& title, const std::string& detail,
            const std::string& cover = {})
{
  CFileItem row(title);
  row.SetLabel2(detail);
  if (!cover.empty()) row.SetArt("thumb", cover);
  dialog.Add(row);
}

bool Repair(CGUIDialogSelect& dialog, const CFileItem& item, const CFileItemList& view)
{
  std::set<std::string> folders;
  auto addFolder = [&](const std::string& clip) {
    if (URIUtils::IsDOSPath(clip)) folders.insert(URIUtils::GetDirectory(clip));
  };
  for (const auto& clip : CGamePreview::CandidatePaths(item)) addFolder(clip);
  const auto platform = item.GetProperty("game.platform").asString();
  for (const auto& other : view)
    if (other->GetProperty("game.platform").asString() == platform)
      addFolder(other->GetProperty("game.preview").asString());

  auto query = item.GetLabel();
  for (;;)
  {
    const auto key = SearchKey(query);
    std::set<std::pair<bool, std::string>> matches;
    std::map<std::string, std::string> covers;
    if (!WhileBusy([&](const std::atomic<bool>& cancel) {
      for (const auto& folder : folders)
      {
        if (cancel) break;
        CFileItemList files;
        XFILE::CDirectory::GetDirectory(folder, files, videos, XFILE::DIR_FLAG_NO_FILE_DIRS);
        for (const auto& file : files)
        {
          if (cancel) break;
          if (file->m_bIsFolder) continue;
          auto stem = URIUtils::GetFileName(file->GetPath());
          stem.resize(stem.size() - URIUtils::GetExtension(stem).size());
          const auto name = SearchKey(stem);
          if (!key.empty() && name.find(key) != std::string::npos)
          {
            matches.emplace(name != key, file->GetPath());
            if (matches.size() > 50) matches.erase(std::prev(matches.end()));
          }
        }
      }
      for (const auto& match : matches)
      {
        if (cancel) break;
        covers.emplace(match.second, CandidateCover(match.second));
      }
    })) return false;
    dialog.Reset();
    dialog.SetHeading(item.GetLabel());
    dialog.SetUseDetails(true);
    for (const auto& match : matches)
      AddRow(dialog, URIUtils::GetFileName(match.second), match.second, covers.at(match.second));
    const int refine = dialog.Add(g_localizeStrings.Get(39445));
    const int browse = dialog.Add(g_localizeStrings.Get(39446));
    dialog.Open();
    const int index = dialog.GetSelectedItem();
    if (index < 0) return false;
    if (index == refine)
    {
      auto refined = query;
      if (CGUIKeyboardFactory::ShowAndGetInput(refined, g_localizeStrings.Get(39445), false))
        query = std::move(refined);
      continue;
    }
    std::string clip;
    if (index == browse)
    {
      VECSOURCES drives;
      CServiceBroker::GetMediaManager().GetLocalDrives(drives);
      if (!CGUIDialogFileBrowser::ShowAndGetFile(drives, videos, item.GetLabel(), clip)) continue;
    }
    else
      clip = std::next(matches.begin(), index)->second;
    if (!URIUtils::IsDOSPath(clip) ||
        !CGUIDialogYesNo::ShowAndGetInput(39452, item.GetLabel() + " (" + platform + ")[CR]" + URIUtils::GetFileName(clip)))
      continue;
    bool decodes = false;
    if (!WhileBusy([&](const std::atomic<bool>&) { decodes = CGamePreview::CanDecode(clip); }))
      continue;
    if (decodes && SavePreviewChoice(item.GetPath(), clip)) return true;
    CGUIDialogOK::ShowAndGetInput(item.GetLabel(), decodes ? 39451 : 39450);
  }
}
}

void RepairGamePreviews(const CFileItem& selected, const CFileItemList& view, bool batch)
{
  auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
  if (!dialog) return;
  std::vector<CFileItemPtr> missing;
  bool covered = false;
  std::atomic<int> percentage{0};
  int scanned = 0;
  if (!WhileBusy([&](const std::atomic<bool>& cancel) {
    const auto choices = ReadPreviewChoices();
    if (!batch)
      covered = ResolvePreview(selected, choices, cancel) != PreviewSource::Missing;
    else
      for (const auto& game : view)
      {
        if (cancel) break;
        if (!game->m_bIsFolder && ResolvePreview(*game, choices, cancel) == PreviewSource::Missing)
          missing.push_back(game);
        percentage = 100 * ++scanned / view.Size();
      }
  }, batch ? &percentage : nullptr)) return;
  if (!batch)
  {
    if (covered) CGUIDialogOK::ShowAndGetInput(selected.GetLabel(), 39448);
    else Repair(*dialog, selected, view);
    return;
  }
  while (!missing.empty())
  {
    dialog->Reset();
    dialog->SetHeading(StringUtils::Format(g_localizeStrings.Get(39447), missing.size()));
    dialog->SetUseDetails(true);
    for (const auto& game : missing)
      AddRow(*dialog, game->GetLabel(), game->GetProperty("game.platform").asString());
    dialog->Open();
    const int i = dialog->GetSelectedItem();
    if (i < 0) return;
    if (Repair(*dialog, *missing[i], view)) missing.erase(missing.begin() + i);
  }
  CGUIDialogOK::ShowAndGetInput(39444, 39449);
}

namespace
{
enum class Asset
{
  Preview,
  Cover
};
struct MissingAsset
{
  // Only a visible wall tile needs a live item for an immediate UI update.
  // A whole-library scan can have thousands of gaps on a 64 MiB Xbox.
  CFileItemPtr game;
  std::string label, platform, path;
  Asset kind;
  std::vector<std::string> candidates;
  bool exact{};
  bool protectedChoice{};
};
struct Coverage
{
  unsigned games{}, covers{}, direct{}, grouped{};
  std::vector<MissingAsset> gaps;
  std::map<std::string, std::string> sources;
  std::map<std::string, std::set<std::string>> mediaRoots;
};

bool IsPlayable(const std::string& path, Asset kind)
{
  if (path.empty() || !XFILE::CFile::Exists(path))
    return false;
  return kind == Asset::Preview ? CGamePreview::CanDecode(path)
                                : static_cast<bool>(CTexture::LoadFromFile(path, 96, 96, true));
}

void InspectTile(Coverage& result,
                 const CFileItemPtr& game,
                 const Choices& choices,
                 const std::atomic<bool>& cancel,
                 bool installedScan = false)
{
  ++result.games;
  const auto platform = game->GetProperty("game.platform").asString();
  const auto missing = [&](Asset kind) {
    result.gaps.push_back({installedScan ? nullptr : game, game->GetLabel(), platform,
                           game->GetPath(), kind, {}});
  };
  for (auto path : {game->GetProperty("game.preview").asString(), game->GetArt("boxfront")})
  {
    if (!URIUtils::IsDOSPath(path))
      continue;
    StringUtils::Replace(path, '/', '\\');
    StringUtils::ToLower(path);
    const auto pos = path.rfind("\\media\\");
    if (pos != std::string::npos)
      result.mediaRoots[platform].insert(path.substr(0, pos));
  }
  std::set<std::string> seen;
  bool hasCover = false;
  for (const auto* type : {"boxfront", "poster", "thumb", "icon"})
  {
    const auto path = CSpecialProtocol::TranslatePath(game->GetArt(type));
    if (URIUtils::IsDOSPath(path) && seen.insert(path).second && IsPlayable(path, Asset::Cover))
    {
      hasCover = true;
      break;
    }
  }
  if (hasCover)
    ++result.covers;
  else
    missing(Asset::Cover);
  const auto preview = ResolvePreview(*game, choices, cancel);
  if (preview == PreviewSource::Direct)
  {
    ++result.direct;
    return;
  }
  if (preview == PreviewSource::Grouped)
  {
    ++result.grouped;
    return;
  }
  missing(Asset::Preview);
}

// Index only the current platform's pack, one directory at a time. Keep filenames
// with editions and regions intact. A similarity match always needs a person.
using MediaIndex = std::multimap<std::string, std::string>;
void IndexFolder(const std::string& folder,
                 Asset kind,
                 MediaIndex& index,
                 const std::atomic<bool>& cancel)
{
  WIN32_FIND_DATA data{};
  auto handle = FindFirstFileA((folder + "\\*").c_str(), &data);
  if (handle == INVALID_HANDLE_VALUE)
    return;
  do
  {
    std::string stem = data.cFileName;
    if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
        !URIUtils::HasExtension(stem, kind == Asset::Preview ? videos : ".png|.jpg|.jpeg|.tbn"))
      continue;
    auto path = folder + "\\" + stem;
    stem.resize(stem.size() - URIUtils::GetExtension(stem).size());
    index.emplace(StringUtils::ToLower(std::as_const(stem)), std::move(path));
  } while (!cancel && FindNextFileA(handle, &data));
  FindClose(handle);
}

const std::map<std::string, std::string> packNames = {{"DOS", "dos"},
                                                      {"Amiga", "amiga"},
                                                      {"Amstrad", "amstradcpc"},
                                                      {"Arcade", "mame fbl fba"},
                                                      {"Atari 2600", "atari2600"},
                                                      {"Atari ST", "atarist"},
                                                      {"Atari XL", "atarixl atari800"},
                                                      {"ColecoVision", "colecovision"},
                                                      {"Commodore 64", "c64"},
                                                      {"Game Boy", "gb"},
                                                      {"Game Boy Advance", "gba"},
                                                      {"Game Boy Color", "gbc"},
                                                      {"Master System", "mastersystem"},
                                                      {"Mega CD", "segacd"},
                                                      {"MSX", "msx"},
                                                      {"NeoGeo Pocket", "ngpc ngp"},
                                                      {"Nintendo 64", "n64"},
                                                      {"PC Engine", "pcengine tg16"},
                                                      {"PC Engine CD", "pce-cd tg-cd"},
                                                      {"PlayStation", "psx playstation"},
                                                      {"Sega 32X", "sega32x"},
                                                      {"Sega Genesis", "genesis megadrive"},
                                                      {"Spectrum", "zxspectrum"},
                                                      {"Nintendo (NES)", "nes"},
                                                      {"Super Nintendo", "snes"},
                                                      {"X68000", "x68000"},
                                                      {"Xbox", "xbox"}};

void FindBulkMatches(Coverage& result, const std::atomic<bool>& cancel)
{
  std::map<std::pair<std::string, Asset>, std::vector<MissingAsset*>> groups;
  for (auto& gap : result.gaps)
    if (!gap.protectedChoice)
      groups[{gap.platform, gap.kind}].push_back(&gap);
  for (const auto& group : groups)
  {
    if (cancel)
      return;
    auto names = packNames.find(group.first.first);
    if (names == packNames.end())
      continue;
    MediaIndex index;
    const auto kind = group.first.second;
    std::set<std::string> folders;
    const auto aliases = StringUtils::Split(names->second, " ");
    const auto leaf = kind == Asset::Preview ? "videos" : "boxart";
    for (const auto& alias : aliases)
    {
      folders.insert(CSpecialProtocol::TranslatePath(
          StringUtils::Format("special://profile/GameMedia/{}/{}", alias, leaf)));
      const auto suffix = StringUtils::Format("\\media\\{}\\", alias);
      for (char drive : {'F', 'E', 'G'})
        folders.insert(
            StringUtils::Format("{}:\\Apps\\Xbmc-Emustation\\emustation{}{}", drive, suffix, leaf));
      for (const auto& root : result.mediaRoots[group.first.first])
        folders.insert(root + suffix + leaf);
    }
    std::set<std::string> indexed;
    for (const auto& folder : folders)
    {
      if (cancel)
        return;
      if (indexed.insert(StringUtils::ToLower(folder)).second)
        IndexFolder(folder, kind, index, cancel);
    }
    for (auto* gap : group.second)
    {
      if (cancel)
        return;
      const auto label = StringUtils::ToLower(std::as_const(gap->label));
      if (label.empty())
        continue;
      auto matches = index.equal_range(label);
      for (auto it = matches.first; it != matches.second; ++it)
        if (IsPlayable(it->second, kind))
          gap->candidates.push_back(it->second);
      gap->exact = gap->candidates.size() == 1;
      if (!gap->candidates.empty() || label.size() < 3)
        continue;
      for (auto it = index.lower_bound(label);
           it != index.end() && StringUtils::StartsWith(it->first, label); ++it)
      {
        if (cancel || gap->candidates.size() == 12)
          break;
        if (it->first != label) gap->candidates.push_back(it->second);
      }
    }
  }
}

bool ExportGaps(const Coverage& result, std::string& filename)
{
  const auto folder = CSpecialProtocol::TranslatePath("special://profile/");
  filename = StringUtils::Format("game-media-{}.csv", static_cast<unsigned>(GetTickCount()));
  const auto path = URIUtils::AddFileToFolder(folder, filename);
  if (XFILE::CFile::Exists(path))
    return false;
  FILE* file = fopen((path + ".tmp").c_str(), "wb");
  if (!file)
    return false;
  auto quote = [](std::string value)
  {
    StringUtils::Replace(value, "\"", "\"\"");
    return "\"" + value + "\"";
  };
  bool ok = fputs("Platform,Title,Installation,Missing media,Status\r\n", file) >= 0;
  for (const auto& gap : result.gaps)
  {
    const auto line = quote(gap.platform) + "," +
                      quote(gap.label) + "," + quote(gap.path) + "," +
                      (gap.kind == Asset::Cover ? "thumbnail" : "preview") + "," +
                      (gap.exact                ? "exact match"
                       : gap.candidates.empty() ? "needs media"
                                                : "needs review") +
                      "\r\n";
    ok = ok && fputs(line.c_str(), file) >= 0;
  }
  ok = fclose(file) == 0 && ok;
  if (ok && rename((path + ".tmp").c_str(), path.c_str()) == 0)
    return true;
  remove((path + ".tmp").c_str());
  return false;
}
} // namespace

namespace
{
// One temporary page at a time. A missing frame must not prevent manual
// repair on a low-space console. Never reuse another session's files.
class ReviewFrames
{
public:
  bool Prepare(const std::vector<std::string>& videos)
  {
    if (videos.empty())
      return true;
    return WhileBusy([&](const std::atomic<bool>& cancel) {
      try
      {
        auto free = KODI::Xbox::StorageBudget::ForPath("E:\\");
        if (!free.Reserve(1024 * 1024 + videos.size() * 256 * 1024))
          return;
        m_scratch = std::make_unique<KODI::Xbox::StagedTree>("E:\\ReviewFrames");
        for (const auto& file : videos)
        {
          if (cancel || m_images.size() >= 32)
            return;
          const auto out = m_scratch->Path() + "\\" + std::to_string(m_images.size()) + ".jpg";
          if (CGamePreview::Thumbnail(file, out))
            m_images.emplace(file, out);
        }
      }
      catch (const std::exception&)
      {
        // The filenames and paths remain usable without a thumbnail.
      }
    });
  }
  std::string Image(const std::string& file) const
  {
    const auto found = m_images.find(file);
    return found == m_images.end() ? "" : found->second;
  }

private:
  std::unique_ptr<KODI::Xbox::StagedTree> m_scratch;
  std::map<std::string, std::string> m_images;
};

// Keep dialog items bounded independently of the number of installed games.
int BrowseGaps(CGUIDialogSelect& dialog, const Coverage& result,
               const std::vector<size_t>& indices)
{
  constexpr size_t pageSize = 32;
  size_t start = 0;
  while (start < indices.size())
  {
    const size_t end = std::min(start + pageSize, indices.size());
    dialog.Reset();
    ReviewFrames frames;
    std::vector<std::string> videosOnPage;
    for (size_t row = start; row < end; ++row)
    {
      const auto& gap = result.gaps[indices[row]];
      if (gap.kind == Asset::Preview && !gap.candidates.empty())
        videosOnPage.emplace_back(gap.candidates.front());
    }
    if (!frames.Prepare(videosOnPage))
      return -1;
    dialog.SetHeading(StringUtils::Format("{}   {}-{} / {}", g_localizeStrings.Get(39453),
                                          start + 1, end, indices.size()));
    dialog.SetUseDetails(true);
    for (size_t row = start; row < end; ++row)
    {
      const auto& gap = result.gaps[indices[row]];
      std::string hint = gap.platform + " · " +
                         g_localizeStrings.Get(gap.kind == Asset::Cover ? 39460 : 39459);
      if (gap.protectedChoice)
        hint += " · Saved choice unavailable";
      const auto image = gap.candidates.empty() ? "" :
          gap.kind == Asset::Cover ? gap.candidates.front() : frames.Image(gap.candidates.front());
      AddRow(dialog, gap.label, hint, image);
    }
    const int next = end < indices.size() ? dialog.Add("Next page") : -1;
    const int previous = start ? dialog.Add("Previous page") : -1;
    dialog.Open();
    const int selected = dialog.GetSelectedItem();
    if (!dialog.IsConfirmed() || selected < 0)
      return -1;
    if (selected == next)
      start = end;
    else if (selected == previous)
      start -= pageSize;
    else
      return static_cast<int>(indices[start + selected]);
  }
  return -1;
}

bool ImportInstaller(Coverage& result, const std::string& root)
{
  namespace Local = KODI::Xbox::InstallerMedia;
  namespace UI = KODI::Xbox::AddonUI;
  constexpr char title[] = "Xbox Artwork Installer";
  const auto choice = UI::Choose(title, {"Covers and previews", "Covers only", "Previews only"});
  if (choice < 0)
    return false;
  std::vector<Local::Request> requests;
  for (size_t i = 0; i < result.gaps.size(); ++i)
  {
    const auto& gap = result.gaps[i];
    const bool cover = gap.kind == Asset::Cover;
    if (gap.platform == "Xbox" && !gap.protectedChoice && gap.candidates.empty() &&
        !(choice == 1 && !cover) && !(choice == 2 && cover))
      requests.push_back({i, gap.path, cover});
  }
  std::vector<Local::Match> entries;
  if (!UI::Run(title, "Checking installed Xbox title IDs…",
               [&](const auto& cancel, auto& percent) {
                 entries = Local::Find(root, requests, cancel, percent);
               }))
    return false;
  if (entries.empty())
  {
    UI::Notice(title, "No matching local archives for missing Xbox media. Check Artwork Info.txt and the selected media type.");
    return false;
  }
  uint64_t bytes = 0;
  for (const auto& entry : entries)
    bytes += entry.bytes;
  if (!CGUIDialogYesNo::ShowAndGetInput(title, StringUtils::Format(
          "Copy {} local files ({} KiB) into this profile for review? Game folders stay unchanged. "
          "Copies remain cached if you cancel review.", entries.size(), (bytes + 1023) / 1024)))
    return false;
  std::vector<std::string> files;
  if (!UI::Run(title, "Verifying covers and previews…", [&](const auto& cancel, auto& percent) {
        for (const auto& entry : entries)
        {
          if (cancel)
            return;
          auto file = Local::Import(entry, cancel);
          if (cancel)
            return;
          if (!IsPlayable(file, entry.cover ? Asset::Cover : Asset::Preview))
            file.clear();
          files.push_back(std::move(file));
          percent = static_cast<int>(100 * files.size() / entries.size());
        }
      }))
    return false;
  unsigned skipped = 0;
  for (size_t i = 0; i < files.size(); ++i)
  {
    if (files[i].empty())
    {
      ++skipped;
      continue;
    }
    const auto& entry = entries[i];
    auto& gap = result.gaps[entry.index];
    if (std::find(gap.candidates.begin(), gap.candidates.end(), files[i]) == gap.candidates.end())
      gap.candidates.emplace_back(files[i]);
    result.sources.emplace(files[i], entry.source);
    gap.exact = entry.unique && gap.candidates.size() == 1;
  }
  if (skipped)
    UI::Notice(title, StringUtils::Format("Skipped {} files that could not be decoded.", skipped));
  return files.size() > skipped;
}

bool NeedsMedia(const MissingAsset& gap, const KODI::Xbox::MediaPack::Entry& item)
{
  return !gap.protectedChoice && gap.candidates.empty() &&
         (gap.kind == Asset::Cover) == item.cover &&
         StringUtils::EqualsNoCase(gap.platform, item.platform) &&
         StringUtils::EqualsNoCase(gap.label, item.title);
}

bool DownloadPack(Coverage& result, bool starter)
{
  namespace Pack = KODI::Xbox::MediaPack;
  auto file = CSpecialProtocol::TranslatePath("special://profile/game-media.jsonl");
  if (!starter && !XFILE::CFile::Exists(file))
  {
    VECSOURCES drives;
    CServiceBroker::GetMediaManager().GetLocalDrives(drives);
    file.clear();
    if (!CGUIDialogFileBrowser::ShowAndGetFile(drives, ".jsonl", "Choose a game media pack", file))
      return false;
  }

  std::atomic<int> percent{0};
  std::vector<Pack::Entry> selected;
  std::vector<std::string> files;
  try
  {
    if (starter)
      selected = Pack::StarterCovers();
    else if (!WhileBusy([&](const std::atomic<bool>& cancel) {
          selected = Pack::Select(file, [&](const Pack::Entry& item) {
            return std::any_of(result.gaps.begin(), result.gaps.end(),
                               [&](const auto& gap) { return NeedsMedia(gap, item); });
          }, cancel);
        }, &percent, 39453))
      return false;
    if (selected.empty())
    {
      CGUIDialogOK::ShowAndGetInput(39453, "No missing titles matched this pack.");
      return false;
    }
    uint64_t bytes = 0;
    for (const auto& entry : selected)
      bytes += entry.bytes;
    if (!CGUIDialogYesNo::ShowAndGetInput(
            "Download game media?",
            starter ? "Get Brick & Mortal and Neverball title images from GitHub (276 KiB)? "
                      "Both are cached. Only missing covers are offered for review." :
            StringUtils::Format("Fetch {} {} (up to {} KiB) from GitHub? Requests reveal which "
                                "files you selected. Only use packs you trust. Review before applying.",
                                selected.size(), selected.size() == 1 ? "file" : "files",
                                (bytes + 1023) / 1024)))
      return false;
    if (!WhileBusy([&](const std::atomic<bool>& cancel) {
          uint64_t done = 0;
          for (const auto& item : selected)
          {
            if (cancel)
              return;
            auto path = Pack::Fetch(item, cancel, [&](unsigned n) {
              percent = static_cast<int>(100 * (done + n) / bytes);
            });
            if (cancel)
              return;
            if (!IsPlayable(path, item.cover ? Asset::Cover : Asset::Preview))
              throw std::runtime_error("Downloaded media could not be decoded. No choices changed.");
            files.push_back(std::move(path));
            done += item.bytes;
            percent = static_cast<int>(100 * done / bytes);
          }
        }, &percent, 39453))
      return false;
  }
  catch (const std::exception& error)
  {
    CGUIDialogOK::ShowAndGetInput(39453, std::string(error.what()));
    return false;
  }

  for (auto& gap : result.gaps)
  {
    if (gap.protectedChoice || !gap.candidates.empty())
      continue;
    std::set<std::string> matches;
    for (size_t i = 0; i < files.size(); ++i)
      if (NeedsMedia(gap, selected[i]))
        matches.insert(files[i]);
    gap.candidates.assign(matches.begin(), matches.end());
    gap.exact = matches.size() == 1;
  }
  return true;
}

void ReviewMedia(Coverage& result, bool installedScan, bool wholeLibrary = false)
{
  auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(
      WINDOW_DIALOG_SELECT);
  if (!dialog)
    return;
  if (!result.games)
  {
    CGUIDialogOK::ShowAndGetInput(39453, "No installed games found. Add games to Play first.");
    return;
  }
  // Keep the completed audit available over FTP even if the player backs out.
  std::string reportName;
  bool exported = ExportGaps(result, reportName);
  const auto installer = installedScan ? KODI::Xbox::InstallerMedia::Locate() : std::string{};
  unsigned repairs = 0;
  for (;;)
  {
    if (!installedScan || wholeLibrary)
      kodi::web::RecordPreviewCoverage(result.games, result.games - result.direct - result.grouped);
    std::vector<XboxMediaChoice> writes;
    std::vector<size_t> review, absent, exact;
    for (size_t i = 0; i < result.gaps.size(); ++i)
    {
      const auto& gap = result.gaps[i];
      if (gap.exact)
      {
        exact.push_back(i);
        writes.push_back({gap.path, gap.candidates.front(), gap.kind == Asset::Cover});
      }
      else if (!gap.candidates.empty())
        review.push_back(i);
      else
        absent.push_back(i);
    }
    dialog->Reset();
    dialog->SetHeading(39453);
    dialog->SetUseDetails(true);
    AddRow(*dialog, StringUtils::Format(g_localizeStrings.Get(39457), result.games, result.covers),
           StringUtils::Format(g_localizeStrings.Get(39458), result.direct, result.grouped,
                               result.games - result.direct - result.grouped));
    const auto applyLabel = writes.size() == 1 ? "Apply 1 exact match" :
        StringUtils::Format(g_localizeStrings.Get(39454), writes.size());
    const int apply =
        writes.empty()
            ? -1
            : dialog->Add(applyLabel);
    const int preview = exact.empty() ? -1 : dialog->Add("Preview exact matches");
    const int choose =
        review.empty()
            ? -1
            : dialog->Add(StringUtils::Format(g_localizeStrings.Get(39455), review.size()));
    const int needs =
        absent.empty()
            ? -1
            : dialog->Add(StringUtils::Format(g_localizeStrings.Get(39464), absent.size()));
    const bool downloadable = installedScan && std::any_of(absent.begin(), absent.end(),
        [&](size_t i) { return !result.gaps[i].protectedChoice; });
    const auto local = !installer.empty() && std::any_of(absent.begin(), absent.end(),
        [&](size_t i) {
          const auto& gap = result.gaps[i];
          return gap.platform == "Xbox" && !gap.protectedChoice && URIUtils::IsDOSPath(gap.path) &&
                 URIUtils::HasExtension(gap.path, ".xbe");
        });
    const int existing = local ? dialog->Add("Import from Xbox Artwork Installer") : -1;
    const auto& starter = KODI::Xbox::MediaPack::StarterCovers();
    const bool offerStarter = downloadable && std::any_of(absent.begin(), absent.end(),
        [&](size_t i) {
          return std::any_of(starter.begin(), starter.end(),
                             [&](const auto& entry) { return NeedsMedia(result.gaps[i], entry); });
        });
    const int homebrew = offerStarter ? dialog->Add("Get homebrew title images") : -1;
    const int download = downloadable ? dialog->Add("Download missing media from a pack") : -1;
    const int exportRow =
        dialog->Add(StringUtils::Format(g_localizeStrings.Get(39456), result.gaps.size()));
    dialog->SetSelected(apply >= 0 ? apply : choose >= 0 ? choose : homebrew >= 0 ? homebrew :
                        local ? existing : exportRow);
    dialog->Open();
    const int action = dialog->GetSelectedItem();
    if (!dialog->IsConfirmed() || action < 0)
    {
      if (!installedScan || wholeLibrary)
        kodi::web::RecordSetupResult("game_previews", repairs, result.games - result.direct - result.grouped,
                                     "Local audit closed. Skipped counts tiles still missing previews.");
      return;
    }
    if (action == existing)
    {
      if (ImportInstaller(result, installer))
        exported = false;
      continue;
    }
    if (action == download || action == homebrew)
    {
      if (DownloadPack(result, action == homebrew))
        exported = false;
      continue;
    }
    if (action == exportRow)
    {
      if (!exported) exported = ExportGaps(result, reportName);
      if (exported)
        CGUIDialogOK::ShowAndGetInput(39461, reportName);
      else
        CGUIDialogOK::ShowAndGetInput(39453, 39462);
      continue;
    }
    if (action == needs)
    {
      BrowseGaps(*dialog, result, absent);
      continue;
    }
    if (action == 0)
      continue;
    std::vector<size_t> accepted;
    if (action == apply)
    {
      if (!CGUIDialogYesNo::ShowAndGetInput(
              39453, applyLabel))
        continue;
      for (size_t i = 0; i < result.gaps.size(); ++i)
        if (result.gaps[i].exact)
          accepted.push_back(i);
    }
    else
    {
      const int index = BrowseGaps(*dialog, result, action == preview ? exact : review);
      if (index < 0)
        continue;
      auto& gap = result.gaps[index];
      dialog->Reset();
      dialog->SetHeading(gap.label);
      dialog->SetUseDetails(true);
      ReviewFrames frames;
      if (gap.kind == Asset::Preview && !frames.Prepare(gap.candidates))
        continue;
      for (const auto& path : gap.candidates)
      {
        const auto source = result.sources.find(path);
        const bool localMedia = source != result.sources.end();
        AddRow(*dialog, localMedia ? source->second : URIUtils::GetFileName(path),
               localMedia ? "Xbox Artwork Installer" : path,
               gap.kind == Asset::Cover ? path : frames.Image(path));
      }
      dialog->Open();
      const int match = dialog->GetSelectedItem();
      if (!dialog->IsConfirmed() || match < 0)
        continue;
      const auto& path = gap.candidates[match];
      const auto source = result.sources.find(path);
      if (!CGUIDialogYesNo::ShowAndGetInput(gap.label,
              source != result.sources.end() ? source->second : path))
        continue;
      if (!IsPlayable(path, gap.kind))
      {
        CGUIDialogOK::ShowAndGetInput(39453, 39450);
        continue;
      }
      writes = {{gap.path, path, gap.kind == Asset::Cover}};
      accepted.push_back(index);
    }
    if (!SaveGameMediaChoices(writes, installedScan))
    {
      CGUIDialogOK::ShowAndGetInput(39453, 39451);
      continue;
    }
    ClearGameCollectionSnapshot();
    exported = false;
    for (size_t n = accepted.size(); n-- > 0;)
    {
      auto i = accepted[n];
      const auto& gap = result.gaps[i];
      if (gap.kind == Asset::Cover)
      {
        if (gap.game)
        {
          for (const char* type : {"boxfront", "poster", "thumb", "icon"})
            gap.game->SetArt(type, writes[n].path);
          gap.game->SetArt("wall", CTextureUtils::GetWrappedImageURL(writes[n].path, "gamewall"));
        }
        ++result.covers;
      }
      else
      { ++repairs; ++result.direct; }
      result.gaps.erase(result.gaps.begin() + i);
    }
  }
}

} // namespace

void AuditGameMedia(const CFileItemList& visibleGames)
{
  CFileItemList view;
  view.Assign(visibleGames);
  Coverage result;
  std::atomic<int> percent{0}, checked{0};
  if (WhileBusy(
          [&](const std::atomic<bool>& cancel)
          {
            auto saved = ReadPreviewChoices();
            for (int i = 0; i < view.Size(); ++i)
            {
              if (cancel)
                return;
              if (!view[i]->m_bIsFolder)
                InspectTile(result, view[i], saved, cancel);
              checked = i + 1;
              percent = 90 * (i + 1) / view.Size();
            }
            FindBulkMatches(result, cancel);
            percent = 100;
          },
          &percent, 39453, &checked, view.Size()))
    ReviewMedia(result, false);
}

void AuditInstalledGameMedia()
{
  try
  {
    Coverage result;
    std::atomic<int> percent{0}, checked{0};
    std::unique_ptr<GameWallIndex> index;
    if (!WhileBusy([&](const std::atomic<bool>& cancel) {
          if (!cancel)
          {
            try
            {
              index = XFILE::CConsoleDirectory().OpenWallIndex(true, [&] {
                ++checked;
                return !cancel;
              });
            }
            catch (const std::exception&)
            {
              if (!cancel)
                throw;
            }
          }
        }, &percent, 39453, &checked, -1) || !index)
      return;
    checked = 0;
    const int total = index->Count({}, false);
    if (!total)
    {
      CGUIDialogOK::ShowAndGetInput(39453, "No installed games found. Add games to Play first.");
      return;
    }
    std::vector<std::string> rows = {StringUtils::Format("All installed games  ·  {}", total)};
    std::vector<std::string> systems = {""};
    for (const auto& system : index->Platforms())
    {
      if (system.empty())
        continue;
      const auto available = index->Count(system, false);
      if (available > 0)
      {
        rows.push_back(StringUtils::Format("{}  ·  {}", system, available));
        systems.push_back(system);
      }
    }
    rows.emplace_back("Where to put covers and previews");
    int pick = 0;
    do
    {
      pick = KODI::Xbox::AddonUI::Choose("Find game artwork and previews", rows);
      if (pick < 0)
        return;
      if (static_cast<size_t>(pick) == systems.size())
        KODI::Xbox::AddonUI::Notice("Game media packs",
            "In your profile use GameMedia/xbox/boxart for covers and GameMedia/xbox/videos "
            "for clips. Match the full game title. Use nes or snes for those consoles. "
            "Installed XBMC-Emustation packs also work.");
    } while (static_cast<size_t>(pick) == systems.size());
    const auto& platform = systems[pick];
    const int count = index->Count(platform, false);
    if (!WhileBusy(
            [&](const std::atomic<bool>& cancel)
            {
              const auto clips = ReadPreviewChoices();
              const auto covers = ReadGameCoverChoices();
              index->Visit(platform, false, false, 0, count, [&](const CFileItemPtr& game) {
                if (cancel)
                  return false;
                const auto key = StringUtils::ToLower(game->GetPath());
                const auto cover = covers.find(key);
                if (cover != covers.end())
                  game->SetArt("boxfront", cover->second);
                const auto start = result.gaps.size();
                InspectTile(result, game, clips, cancel, true);
                // A broken or temporarily unavailable manual choice needs a person.
                for (auto i = start; i < result.gaps.size(); ++i)
                  result.gaps[i].protectedChoice = result.gaps[i].kind == Asset::Cover
                                                      ? cover != covers.end()
                                                      : clips.count(key) != 0;
                percent = 90 * ++checked / count;
                return !cancel;
              });
              index.reset();
              if (!cancel)
                FindBulkMatches(result, cancel);
              percent = 100;
            },
            &percent, 39453, &checked, count))
      return;
    ReviewMedia(result, true, platform.empty());
  }
  catch (const std::exception& error)
  {
    CGUIDialogOK::ShowAndGetInput(39453, std::string(error.what()));
  }
}
