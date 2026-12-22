// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <functional>
#include <string>
#include "filesystem/IDirectory.h"
inline constexpr int N64IndexCache = 7354;
inline constexpr int NesIndexCache = 7353;
inline constexpr int SnesIndexCache = 7352; // independent of the transient Programs window cache
inline constexpr char SnesReturnFile[] = "special://profile/snes-return.xml";
class GameWallIndex;
class CURL;
class CFileItemList;
namespace XFILE
{
class CConsoleDirectory : public IDirectory
{
public:
  bool GetDirectory(const CURL& url, CFileItemList& items) override;
  std::unique_ptr<GameWallIndex> OpenWallIndex(
      bool buildIfMissing = true, const std::function<bool()>& onRecord = {});
  // Build a new index if the library changed. The GUI keeps reading the last
  // complete index from the other file until the new one is finished.
  std::unique_ptr<GameWallIndex> BuildWallIndex(const std::function<bool()>& onRecord = {});
  bool AllowAll() const override { return true; } // The index contains only supported ROM files.
  DIR_CACHE_TYPE GetCacheType(const CURL&) const override { return DIR_CACHE_NEVER; }
private:
  bool ReadDirectory(const CURL& url, CFileItemList& items, const std::string& wanted, GameWallIndex* index = nullptr,
                     const std::function<bool()>& onRecord = {});
};
}
std::string ReadSnesOverview(const std::string& path);

inline constexpr char GameSystemsPath[] = "consoles://platforms/";
void ClearGameCollectionSnapshot();
void LeaveGameCollection(bool returningHome);
void CheckHomeGameCollection(int activeWindow);
void RefreshWallIndexInBackground();
bool ReadDisplayedGameCollection(CFileItemList& items);
bool ReadPreparedGamePage(CFileItemList& items, int& total);
void RememberGameCollectionOrder(const CFileItemList& displayed);
bool IsGameCollection(const std::string& path);
std::string GameReturnFolder();

bool UsePagedGameWall();
// Games read from the index at once. A 128 MiB console reads a whole console
// in one go, so holding a trigger scrolls from A to Z without a More games
// tile. A 64 MiB title keeps one Small fullscreen grid (14 x 6 or 12 x 7).
int GameWallPageSize();
