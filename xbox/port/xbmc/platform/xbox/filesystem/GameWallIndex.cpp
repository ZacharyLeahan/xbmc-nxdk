// SPDX-License-Identifier: GPL-2.0-or-later
#include "GameWallIndex.h"

#include "filesystem/SpecialProtocol.h"
#include "utils/CharsetConverter.h"
#include "utils/JSONVariantParser.h"
#include "utils/JSONVariantWriter.h"
#include "utils/SortUtils.h"
#include "utils/StringUtils.h"

#include <algorithm>
#include <stdexcept>

namespace GameWallFields
{
constexpr const char* fieldProperties[] = {
    "",          "game.genre",    "game.publisher",     "game.developer",
    "game.year", "game.platform", "game.method",        "game.year",
    "game.year", "game.features", "native.availability"};
std::vector<std::string> Values(const CFileItem& item, int field)
{
  if (field == AVAILABILITY)
  {
    auto value = item.GetProperty("native.availability").asString();
    if (value.empty())
      return {"Installed"};
    if (value == "Update available" || (item.HasProperty("native.rom") && value != "Installed"))
      return {"Installed", value};
    return {value};
  }
  if (field == TITLE)
    return {item.GetLabel()};
  auto raw = item.GetProperty(fieldProperties[field]).asString();
  if (field == GENRE || field == FEATURE)
    StringUtils::Replace(raw, " / ", ",");
  auto values = StringUtils::Split(raw, (field == GENRE || field == FEATURE) ? "," : " / ");
  for (auto& value : values)
    StringUtils::Trim(value);
  values.erase(std::remove(values.begin(), values.end(), std::string{}), values.end());
  if (values.empty())
    values.push_back(missing);
  return values;
}

} // namespace GameWallFields

namespace
{
using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;
void Check(sqlite3* db, int status)
{
  if (status != SQLITE_OK)
    throw std::runtime_error(sqlite3_errmsg(db));
}
Statement Prepare(sqlite3* db, const char* sql)
{
  sqlite3_stmt* stmt = nullptr;
  Check(db, sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr));
  return {stmt, sqlite3_finalize};
}
void Bind(sqlite3_stmt* stmt, int i, const std::string& text)
{
  Check(sqlite3_db_handle(stmt),
        sqlite3_bind_text(stmt, i, text.data(), text.size(), SQLITE_TRANSIENT));
}
bool Next(sqlite3_stmt* stmt)
{
  const int rc = sqlite3_step(stmt);
  if (rc == SQLITE_ROW)
    return true;
  if (rc != SQLITE_DONE)
    Check(sqlite3_db_handle(stmt), rc);
  return false;
}
std::string Text(sqlite3_stmt* stmt, int i)
{
  const auto* text = sqlite3_column_text(stmt, i);
  return text ? reinterpret_cast<const char*>(text) : "";
}
CFileItemPtr Read(sqlite3_stmt* stmt)
{
  auto item = std::make_shared<CFileItem>(Text(stmt, 0), false);
  item->SetLabel(Text(stmt, 1));
  item->SetLabelPreformatted(true);
  CVariant data;
  if (!CJSONVariantParser::Parse(Text(stmt, 2), data))
    throw std::runtime_error("Unreadable game index record");
  const auto& props = data["properties"];
  for (auto it = props.begin_map(); it != props.end_map(); ++it)
    item->SetProperty(it->first, it->second);
  const auto& art = data["art"];
  for (auto it = art.begin_map(); it != art.end_map(); ++it)
    item->SetArt(it->first, it->second.asString());
  item->m_iprogramCount = data["plays"].asInteger();
  item->SetLabel2(data["strLabel2"].asString());
  return item;
}
void Exec(sqlite3* db, const char* sql)
{
  Check(db, sqlite3_exec(db, sql, nullptr, nullptr, nullptr));
}
using namespace GameWallFields;
std::string Tokens(const CFileItem& item, unsigned field)
{
  const auto values = Values(item, field);
  if (field == TITLE || field == FROM_YEAR || field == TO_YEAR)
    return values.front();
  return '\x1f' + StringUtils::Join(values, "\x1f") + '\x1f';
}
struct Predicate
{
  std::string sql;
  std::vector<std::string> binds;
  Predicate(const std::string& platform,
            bool discovery,
            const WallFilters& filters,
            bool includeCatalog = false)
  {
    sql = discovery                                          ? " WHERE discover=1"
          : filters[AVAILABILITY].empty() && !includeCatalog ? " WHERE installed=1"
                                                             : " WHERE 1";
    if (!platform.empty())
    {
      sql += " AND platform=?";
      binds.push_back(platform);
    }
    for (unsigned field = 0; field < filters.size(); ++field)
    {
      if (filters[field].empty())
        continue;
      sql += " AND (";
      const auto col = "f" + std::to_string(field);
      bool first = true;
      for (const auto& choice : filters[field])
      {
        if (!first)
          sql += " OR ";
        first = false;
        if ((field == FROM_YEAR || field == TO_YEAR) && choice != missing)
          sql += "(" + col + "!=char(1) AND " + col + (field == FROM_YEAR ? ">=?)" : "<=?)");
        else if (field == FROM_YEAR || field == TO_YEAR)
          sql += col + "=?";
        else
          sql += "instr(gamefold(" + col + "),?)>0";
        auto lower = StringUtils::ToLower(choice);
        binds.push_back(field != TITLE && field != FROM_YEAR && field != TO_YEAR
                            ? '\x1f' + lower + '\x1f'
                            : lower);
      }
      sql += ")";
    }
  }
  void Apply(sqlite3_stmt* stmt) const
  {
    for (size_t i = 0; i < binds.size(); ++i)
      Bind(stmt, i + 1, binds[i]);
  }
};
} // namespace
GameWallIndex::GameWallIndex(bool ignoreArticles, const std::string& file)
  : m_ignoreArticles(ignoreArticles)
{
  const auto path = CSpecialProtocol::TranslatePath("special://profile/" + file);
  try
  {
    const int opened =
        sqlite3_open_v2(path.c_str(), &m_db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
    Check(m_db, opened);
    sqlite3_busy_timeout(m_db, 5000);
    Check(m_db, sqlite3_create_function(
                    m_db, "gamefold", 1, SQLITE_UTF8 | SQLITE_DETERMINISTIC, nullptr,
                    [](sqlite3_context* ctx, int, sqlite3_value** args)
                    {
                      const auto* value = sqlite3_value_text(args[0]);
                      if (!value)
                      {
                        sqlite3_result_null(ctx);
                        return;
                      }
                      try
                      {
                        std::string text(reinterpret_cast<const char*>(value));
                        StringUtils::ToLower(text);
                        sqlite3_result_text(ctx, text.data(), text.size(), SQLITE_TRANSIENT);
                      }
                      catch (...)
                      {
                        sqlite3_result_error_nomem(ctx);
                      }
                    },
                    nullptr, nullptr));
    Check(m_db,
          sqlite3_create_collation(
              m_db, "game_title", SQLITE_UTF8, nullptr,
              [](void*, int lengthA, const void* a, int lengthB, const void* b) -> int
              {
                std::wstring left, right;
                CCharsetConverter::utf8ToW(std::string(static_cast<const char*>(a), lengthA), left);
                CCharsetConverter::utf8ToW(std::string(static_cast<const char*>(b), lengthB),
                                           right);
                const auto cmp = StringUtils::AlphaNumericCompare(left.c_str(), right.c_str());
                return (cmp > 0) - (cmp < 0);
              }));
    Exec(m_db,
         "PRAGMA cache_size=-96; CREATE TABLE IF NOT EXISTS stamp(value TEXT);"
         "CREATE TABLE IF NOT EXISTS games(k TEXT PRIMARY KEY,path TEXT,title TEXT COLLATE "
         "game_title,"
         "platform TEXT,installed INTEGER,discover INTEGER,data "
         "TEXT,f0,f1,f2,f3,f4,f5,f6,f7,f8,f9,f10);"
         "CREATE INDEX IF NOT EXISTS wall_path ON games(path); CREATE INDEX IF NOT EXISTS "
         "wall_titles ON games(installed,title,k,f0);"
         "CREATE INDEX IF NOT EXISTS wall_platform ON games(platform,installed,title,k);"
         "CREATE INDEX IF NOT EXISTS wall_discovery ON games(title,k) WHERE discover=1;"
         "CREATE TABLE IF NOT EXISTS suggestions(field INTEGER,value TEXT,PRIMARY "
         "KEY(field,value)) WITHOUT ROWID;"
         "CREATE TABLE IF NOT EXISTS paths(path TEXT,k TEXT,PRIMARY KEY(path,k)) WITHOUT ROWID");
    m_alias = Prepare(m_db, "INSERT OR IGNORE INTO paths VALUES(?,?)").release();
    m_lookup = Prepare(m_db, "SELECT path,f0,data FROM games WHERE k=?").release();
    m_store =
        Prepare(m_db, "REPLACE INTO games VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)").release();
  }
  catch (...)
  {
    sqlite3_finalize(m_alias);
    sqlite3_finalize(m_lookup);
    sqlite3_close(m_db);
    throw;
  }
}
GameWallIndex::~GameWallIndex()
{
  sqlite3_finalize(m_alias);
  sqlite3_finalize(m_lookup);
  sqlite3_finalize(m_store);
  sqlite3_close(m_db);
}
bool GameWallIndex::Current(const std::string& generation)
{
  return Stamp() == generation;
}
std::string GameWallIndex::Stamp()
{
  auto stmt = Prepare(m_db, "SELECT value FROM stamp");
  return Next(stmt.get()) ? Text(stmt.get(), 0) : std::string{};
}
void GameWallIndex::Begin()
{
  Exec(m_db, "BEGIN IMMEDIATE; DELETE FROM paths; DELETE FROM games; DELETE FROM stamp");
}
void GameWallIndex::Finish(const std::string& generation)
{
  // Phone typeahead reads these five short lists together. Avoid five scans
  // of the full launch records every time a client opens the search box.
  Exec(m_db, "DELETE FROM suggestions");
  for (const auto field : {GENRE, PUBLISHER, DEVELOPER, YEAR, PLATFORM})
  {
    auto sql = "INSERT INTO suggestions SELECT DISTINCT " + std::to_string(field) + ",f" +
               std::to_string(field) + " FROM games WHERE installed=1";
    Exec(m_db, sql.c_str());
  }
  auto stmt = Prepare(m_db, "INSERT INTO stamp VALUES(?)");
  Bind(stmt.get(), 1, generation);
  Next(stmt.get());
  Exec(m_db, "COMMIT");
}
CFileItemPtr GameWallIndex::Find(const std::string& key)
{
  sqlite3_reset(m_lookup);
  Bind(m_lookup, 1, key);
  auto item = Next(m_lookup) ? Read(m_lookup) : CFileItemPtr{};
  sqlite3_reset(m_lookup);
  return item;
}
void GameWallIndex::Store(const std::string& key, CFileItem& item)
{
  CVariant data;
  item.CGUIListItem::Serialize(data);
  data["plays"] = item.m_iprogramCount;
  std::string json;
  if (!CJSONVariantWriter::Write(data, json, true))
    throw std::runtime_error("Cannot encode game");
  sqlite3_reset(m_store);
  Bind(m_store, 1, key);
  Bind(m_store, 2, item.GetPath());
  Bind(m_store, 3, m_ignoreArticles ? SortUtils::RemoveArticles(item.GetLabel()) : item.GetLabel());
  Bind(m_store, 4, item.GetProperty("game.platform").asString());
  sqlite3_bind_int(m_store, 5, !item.GetProperty("native.catalogonly").asBoolean());
  sqlite3_bind_int(m_store, 6, item.HasProperty("native.availability"));
  Bind(m_store, 7, json);
  for (unsigned i = 0; i < FIELD_COUNT; ++i)
    Bind(m_store, 8 + i, Tokens(item, i));
  Next(m_store);
  auto addPath = [&](const std::string& path)
  {
    sqlite3_reset(m_alias);
    Bind(m_alias, 1, StringUtils::ToLower(path));
    Bind(m_alias, 2, key);
    Next(m_alias);
  };
  addPath(item.GetPath());
  const auto& variants = item.GetProperty("game.other");
  for (unsigned i = 0; variants.isArray() && i < variants.size(); ++i)
    addPath(variants[i]["path"].asString());
}
void GameWallIndex::Visit(const std::string& platform,
                          bool discovery,
                          bool descending,
                          int offset,
                          int limit,
                          const Visitor& visit,
                          const WallFilters& filters)
{
  Predicate where(platform, discovery, filters);
  const auto sql = "SELECT path,f0,data FROM games" + where.sql +
                   (descending ? " ORDER BY title DESC,k DESC" : " ORDER BY title,k") +
                   " LIMIT ? OFFSET ?";
  auto stmt = Prepare(m_db, sql.c_str());
  where.Apply(stmt.get());
  sqlite3_bind_int(stmt.get(), where.binds.size() + 1, limit);
  sqlite3_bind_int(stmt.get(), where.binds.size() + 2, offset);
  while (Next(stmt.get()) && visit(Read(stmt.get())))
  {
  }
}
int GameWallIndex::Count(const std::string& platform, bool discovery, const WallFilters& filters)
{
  Predicate where(platform, discovery, filters);
  auto sql = "SELECT COUNT(*) FROM games" + where.sql;
  auto stmt = Prepare(m_db, sql.c_str());
  where.Apply(stmt.get());
  Next(stmt.get());
  return sqlite3_column_int(stmt.get(), 0);
}
std::vector<std::string> GameWallIndex::Platforms()
{
  std::vector<std::string> result;
  auto stmt = Prepare(m_db, "SELECT DISTINCT platform FROM games ORDER BY platform");
  while (Next(stmt.get()))
    result.push_back(Text(stmt.get(), 0));
  return result;
}

std::map<std::string, int> GameWallIndex::PlatformCounts()
{
  std::map<std::string, int> result;
  Predicate where({}, false, {});
  const auto sql = "SELECT platform, COUNT(*) FROM games" + where.sql + " GROUP BY platform";
  auto stmt = Prepare(m_db, sql.c_str());
  where.Apply(stmt.get());
  while (Next(stmt.get()))
    result[Text(stmt.get(), 0)] = sqlite3_column_int(stmt.get(), 1);
  return result;
}

std::pair<std::string, std::string> GameWallIndex::Random()
{
  Predicate where({}, false, {});
  const auto sql = "SELECT platform, path FROM games" + where.sql + " ORDER BY random() LIMIT 1";
  auto stmt = Prepare(m_db, sql.c_str());
  where.Apply(stmt.get());
  if (!Next(stmt.get()))
    return {};
  return {Text(stmt.get(), 0), Text(stmt.get(), 1)};
}

CFileItemPtr GameWallIndex::ByPath(const std::string& path)
{
  auto q = Prepare(m_db, "SELECT path,f0,data FROM games WHERE path=?");
  Bind(q.get(), 1, path);
  return Next(q.get()) ? Read(q.get()) : CFileItemPtr{};
}

void GameWallIndex::Values(unsigned field,
                           const std::string& platform,
                           const WallFilters& filters,
                           const std::function<void(const std::string&)>& collect)
{
  if (field >= filters.size())
    throw std::out_of_range("Unknown Games filter");
  Predicate where(platform, false, filters, field == AVAILABILITY);
  const auto sql = (field == TITLE ? "SELECT " : "SELECT DISTINCT ") + std::string("f") +
                   std::to_string(field) + " FROM games" + where.sql;
  const bool suggestions = field >= GENRE && field <= PLATFORM && platform.empty() &&
                           std::all_of(filters.begin(), filters.end(),
                                       [](const auto& choices) { return choices.empty(); });
  auto stmt =
      Prepare(m_db, suggestions ? "SELECT value FROM suggestions WHERE field=?" : sql.c_str());
  if (suggestions)
    sqlite3_bind_int(stmt.get(), 1, field);
  else
    where.Apply(stmt.get());
  while (Next(stmt.get()))
  {
    auto value = Text(stmt.get(), 0);
    if (field == TITLE || field == FROM_YEAR || field == TO_YEAR)
      collect(value);
    else
      for (const auto& part : StringUtils::Split(value, "\x1f"))
        if (!part.empty())
          collect(part);
  }
}

void GameWallIndex::FacetRows(unsigned field,
                              const std::string& platform,
                              const WallFilters& filters,
                              const std::function<void(std::vector<std::string>, bool)>& collect)
{
  if (field >= filters.size())
    throw std::out_of_range("Unknown Games filter");
  Predicate where(platform, false, filters, field == AVAILABILITY);
  auto sql = "SELECT f" + std::to_string(field) + ",installed FROM games" + where.sql;
  auto stmt = Prepare(m_db, sql.c_str());
  where.Apply(stmt.get());
  while (Next(stmt.get()))
  {
    auto raw = Text(stmt.get(), 0);
    std::vector<std::string> values;
    if (field == TITLE || field == FROM_YEAR || field == TO_YEAR)
      values.push_back(std::move(raw));
    else
      for (auto& part : StringUtils::Split(raw, "\x1f"))
        if (!part.empty())
          values.push_back(std::move(part));
    collect(std::move(values), sqlite3_column_int(stmt.get(), 1) != 0);
  }
}

void GameWallIndex::OrderedTitles(
    const std::string& platform,
    const WallFilters& filters,
    bool descending,
    const std::function<bool(const std::string&, const std::string&)>& visit)
{
  Predicate where(platform, false, filters);
  auto sql = "SELECT f0,path FROM games" + where.sql +
             (descending ? " ORDER BY title DESC,k DESC" : " ORDER BY title,k");
  auto stmt = Prepare(m_db, sql.c_str());
  where.Apply(stmt.get());
  while (Next(stmt.get()) && visit(Text(stmt.get(), 0), Text(stmt.get(), 1)))
  {
  }
}

void GameWallIndex::VisitHistory(const WallFilters& filters,
                                 bool recentOnly,
                                 bool byCount,
                                 int offset,
                                 int limit,
                                 const HistoryVisitor& visit)
{
  // History changes after every launch; the library and its variant paths do not.
  Exec(m_db,
       "CREATE TEMP TABLE IF NOT EXISTS scores(k TEXT PRIMARY KEY, played TEXT, plays INTEGER);"
       "DELETE FROM scores");
  auto record = Prepare(m_db, "INSERT INTO scores SELECT k,?,? FROM paths WHERE path=? "
                              "ON CONFLICT(k) DO UPDATE SET played=max(played,excluded.played),"
                              "plays=plays+excluded.plays");
  for (const auto& [path, plays] : ReadXboxPlayHistory())
  {
    sqlite3_reset(record.get());
    Bind(record.get(), 1, plays.lastPlayed);
    sqlite3_bind_int64(record.get(), 2, plays.playCount);
    Bind(record.get(), 3, path);
    Next(record.get());
  }
  Predicate where({}, false, filters);
  // Sort compact keys and score columns before fetching the page's launch records.
  const auto order = std::string(byCount ? "n DESC," : "") + "played DESC,path";
  auto sql = "SELECT games.path,games.f0,games.data,page.played,page.n FROM ("
             "SELECT games.k,path,played,coalesce(plays,0) AS n FROM games " +
             std::string(recentOnly ? "JOIN" : "LEFT JOIN") + " scores USING(k)" + where.sql +
             (recentOnly ? " AND played>''" : "") + " ORDER BY " + order +
             " LIMIT ? OFFSET ?) AS page JOIN games ON games.k=page.k ORDER BY " +
             (byCount ? std::string("page.n DESC,") : "") + "page.played DESC,page.path";
  auto stmt = Prepare(m_db, sql.c_str());
  where.Apply(stmt.get());
  sqlite3_bind_int(stmt.get(), where.binds.size() + 1, limit);
  sqlite3_bind_int(stmt.get(), where.binds.size() + 2, offset);
  while (Next(stmt.get()))
    visit(Read(stmt.get()), {Text(stmt.get(), 3), sqlite3_column_int64(stmt.get(), 4)});
}

int GameWallIndex::Position(const std::string& path,
                            const std::string& platform,
                            const WallFilters& filters,
                            bool descending)
{
  Predicate where(platform, false, filters);
  auto key = Prepare(m_db, ("SELECT title,k FROM games" + where.sql + " AND path=?").c_str());
  where.Apply(key.get());
  Bind(key.get(), where.binds.size() + 1, path);
  if (!Next(key.get()))
    return -1;
  auto count = Prepare(m_db, ("SELECT COUNT(*) FROM games" + where.sql +
                              (descending ? " AND (title,k)>(?,?)" : " AND (title,k)<(?,?)"))
                                 .c_str());
  where.Apply(count.get());
  Bind(count.get(), where.binds.size() + 1, Text(key.get(), 0));
  Bind(count.get(), where.binds.size() + 2, Text(key.get(), 1));
  Next(count.get());
  return sqlite3_column_int(count.get(), 0);
}
