// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "FileItem.h"
#include "XboxGameLibrary.h"

#include <array>
#include <functional>
#include <map>
#include <string>

#include <sqlite3.h>

// Profile-local index for memory-limited consoles. Keep the merge keys and
// complete launch records on disk. Only the current page owns GUI list items.
namespace GameWallFields
{
enum FilterField
{
  TITLE,
  GENRE,
  PUBLISHER,
  DEVELOPER,
  YEAR,
  PLATFORM,
  METHOD,
  FROM_YEAR,
  TO_YEAR,
  FEATURE,
  AVAILABILITY,
  FIELD_COUNT
};
inline const std::string missing(1, '\x01');
std::vector<std::string> Values(const CFileItem& item, int field);
} // namespace GameWallFields
using WallFilters = std::array<std::vector<std::string>, GameWallFields::FIELD_COUNT>;
class GameWallIndex
{
public:
  // file names the index's database in the profile. The library keeps two
  // copies so a rebuild never blocks the copy the GUI is reading.
  GameWallIndex(bool ignoreArticles, const std::string& file);
  ~GameWallIndex();
  GameWallIndex(const GameWallIndex&) = delete;
  bool Current(const std::string& generation);
  // The stamp of the last complete build, or empty if none finished.
  std::string Stamp();
  void Begin();
  void Finish(const std::string& generation);
  CFileItemPtr Find(const std::string& key);
  void Store(const std::string& key, CFileItem& item);
  using Visitor = std::function<bool(const CFileItemPtr&)>;
  void Visit(const std::string& platform,
             bool discovery,
             bool descending,
             int offset,
             int limit,
             const Visitor& visit,
             const WallFilters& filters = {});
  int Count(const std::string& platform, bool discovery, const WallFilters& filters = {});
  using HistoryVisitor = std::function<void(const CFileItemPtr&, const XboxPlayHistory&)>;
  void VisitHistory(const WallFilters& filters,
                    bool recentOnly,
                    bool byCount,
                    int offset,
                    int limit,
                    const HistoryVisitor& visit);
  void Values(unsigned field,
              const std::string& platform,
              const WallFilters& filters,
              const std::function<void(const std::string&)>& collect);
  void FacetRows(unsigned field,
                 const std::string& platform,
                 const WallFilters& filters,
                 const std::function<void(std::vector<std::string>, bool)>& collect);
  int Position(const std::string& path,
               const std::string& platform,
               const WallFilters& filters,
               bool descending);
  void OrderedTitles(const std::string& platform,
                     const WallFilters& filters,
                     bool descending,
                     const std::function<bool(const std::string&, const std::string&)>& collect);
  CFileItemPtr ByPath(const std::string& path);
  std::vector<std::string> Platforms();
  // Installed games per platform, as each console's wall counts them.
  std::map<std::string, int> PlatformCounts();
  // One installed game picked at random: {platform, launch path}.
  std::pair<std::string, std::string> Random();

private:
  bool m_ignoreArticles;
  sqlite3* m_db{};
  sqlite3_stmt* m_lookup{};
  sqlite3_stmt* m_store{};
  sqlite3_stmt* m_alias{};
};

void ReadWallPage(GameWallIndex& db,
                  CFileItemList& items,
                  const std::string& platform,
                  bool descending,
                  int offset,
                  int limit,
                  const WallFilters& filters);
