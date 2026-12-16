// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <map>
#include <cstdint>
#include <vector>
#include <string>

class CFileItem;
class CFileItemList;
class CGUIDialogProgress;

struct XboxInstallFolder
{
  std::string path;
  int64_t stamp{};
};
struct XboxInstallArt
{
  std::string small, full, fanart;
  bool thumbnail{};
};
bool HasNamedXboxSave(const std::string& launcher);
uint32_t ReadXboxGameTitleId(const std::string& path);
std::vector<XboxInstallFolder> ListXboxGameFolders();
bool InspectXboxInstall(const std::string& folder, XboxInstallArt& art);
struct XboxGameDetails
{
  std::string title, publisher, genre, released, poster, lastPlayed;
  int playCount{};
  std::string features;
  std::string nativeIcon;
  std::string developer;
  XboxInstallArt art;
  int64_t installStamp{-1};
  std::string preview;
};

// Reads a profile-local Redux catalog, if present, and overlays this profile's launch history.
// Keys are lowercase DOS paths so differently cased mount and folder names match.
std::map<std::string, XboxGameDetails> ReadXboxGameLibrary();
void ApplyXboxGameDetails(CFileItem& item, const XboxGameDetails& details);
enum class XboxGameScanResult { Completed, Canceled, Failed };
XboxGameScanResult ScanXboxGameMetadata(CGUIDialogProgress& progress);
bool ShowXboxGameInfo(const CFileItem& item);
bool ConfirmXboxGameLaunch(const CFileItem& item, const std::string& launcher);
void ShowXboxGameSaves(const CFileItem& item);
void BrowseXboxGameSaves();
std::string XboxSaveLabel(const std::string& folder, bool title);
std::string GetRomOverview(const std::string& platform, const std::string& title);
std::string ReadGameOverview(const std::string& path, const std::string& synopsis,
                             const std::string& platform, const std::string& title);
std::string FindEmustationXboxPreview(const std::string& path);
std::string GetXboxGameOverview(const std::string& path);
void RememberXboxGameLaunch(const std::string& path);

struct XboxPlayHistory
{
  std::string lastPlayed;
  int64_t playCount{};
};
std::map<std::string, XboxPlayHistory> ReadXboxPlayHistory();
std::map<std::string, std::string> ReadGameLaunchTimes();

std::map<std::string, std::string> ReadPreviewChoices(const std::vector<std::string>& games = {});
bool SavePreviewChoice(const std::string& game, const std::string& clip);

struct XboxMediaChoice
{
  std::string game, path;
  bool cover;
};
std::map<std::string, std::string> ReadGameCoverChoices(
    const std::vector<std::string>& games = {});
bool SaveGameMediaChoices(const std::vector<XboxMediaChoice>& choices, bool missingOnly = false);
