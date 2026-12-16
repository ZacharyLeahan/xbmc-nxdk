#include "../web/LibrarySetup.h"
// SPDX-License-Identifier: GPL-2.0-or-later
#include "../artwork/Artwork.h"
#include "FileItem.h"
#include "GUIInfoManager.h"
#include "GUIUserMessages.h"
#include "interfaces/AnnouncementManager.h"
#include "ServiceBroker.h"
#include "TextureCache.h"
#include "URL.h"
#include "Util.h"
#include "dialogs/GUIDialogFileBrowser.h"
#include "dialogs/GUIDialogOK.h"
#include "dialogs/GUIDialogProgress.h"
#include "dialogs/GUIDialogSelect.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIKeyboardFactory.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/JpegIO.h"
#include "guilib/TextureFormats.h"
#include "guilib/guiinfo/GUIInfoProviders.h"
#include "guilib/guiinfo/LibraryGUIInfo.h"
#include "settings/MediaSourceSettings.h"
#include "storage/MediaManager.h"
#include "utils/StringUtils.h"
#include "utils/HTMLUtil.h"
#include "utils/CharsetConverter.h"
#include "utils/URIUtils.h"
#include "video/VideoDatabase.h"
#include "video/VideoInfoTag.h"

#include <src/webp/decode.h>

#include <optional>

#include <nlohmann/json.hpp>

namespace
{
using namespace XFILE;
using Json = nlohmann::json;
constexpr char heading[] = "Find movie artwork";
constexpr char provider[] = "https://v3-cinemeta.strem.io";
constexpr char posterDir[] = "special://profile/MoviePosters/";
struct Movie
{
  int id;
  std::string path, title, year, imdb;
};
using XboxArtwork::Cancelled;
struct Candidate
{
  std::string id, title, year, poster;
};
bool ImdbId(const std::string& id)
{
  return id.starts_with("tt") && id.size() >= 9 && id.size() <= 14 &&
         id.find_first_not_of("0123456789", 2) == std::string::npos;
}
int Choose(const std::string& title, const std::vector<std::string>& labels)
{
  auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(
      WINDOW_DIALOG_SELECT);
  if (!dialog)
    throw Cancelled{};
  dialog->Reset();
  dialog->SetHeading(title);
  for (const auto& label : labels)
    dialog->Add(label);
  dialog->Open();
  if (dialog->GetSelectedItem() < 0)
    throw Cancelled{};
  return dialog->GetSelectedItem();
}
class Catalog : public XboxArtwork::Client
{
public:
  std::vector<Candidate> Search(const std::string& title)
  {
    auto json = Json::parse(
        Get(std::string(provider) + "/catalog/movie/top/search=" + CURL::Encode(title) + ".json",
            512 * 1024));
    std::vector<Candidate> results;
    for (const auto& m : json.at("metas"))
      if (m.value("type", "") == "movie" && ImdbId(m.value("id", "")) && m.contains("name") &&
          m["name"].is_string())
        results.push_back({m["id"], m["name"],
                           (m.contains("releaseInfo") && m["releaseInfo"].is_string()
                                ? m["releaseInfo"].get<std::string>()
                                : ""),
                           m.contains("poster") && m["poster"].is_string()
                               ? m["poster"].get<std::string>() : ""});
    return results;
  }


};

Json MovieMetadata(Catalog& catalog, const Candidate& match)
{
  auto meta = Json::parse(catalog.Get(std::string(provider) + "/meta/movie/" + match.id + ".json",
                                      1024 * 1024)).at("meta");
  if (meta.value("id", "") != match.id)
    throw std::runtime_error("The provider returned a different movie.");
  return meta;
}

std::string Synopsis(const Json& meta, const char* field)
{
  const auto value = meta.find(field);
  if (value == meta.end() || !value->is_string())
    return {};
  auto text = value->get<std::string>();
  HTML::CHTMLUtil::RemoveTags(text);
  std::wstring wide, decoded;
  g_charsetConverter.utf8ToW(text, wide);
  HTML::CHTMLUtil::ConvertHTMLToW(wide, decoded);
  g_charsetConverter.wToUTF8(decoded, text);
  StringUtils::Trim(text);
  return text;
}

std::string SavePoster(Catalog& catalog, const std::string& key, const std::string& url)
{
  const auto file = URIUtils::AddFileToFolder(posterDir, key + ".jpg");
  if (CFile::Exists(file))
    return file;
  if (!url.starts_with("https://"))
    return {};
  auto bytes = catalog.Get(url, 3 * 1024 * 1024, true);
  CDirectory::Create(posterDir);
  const auto temp = file + ".part";
  auto* data = reinterpret_cast<unsigned char*>(bytes.data());
  int width = 0, height = 0;
  bool saved = false;
  if (WebPGetInfo(data, bytes.size(), &width, &height))
  {
    if (width <= 0 || height <= 0 || width > 1536 || height > 2048)
      throw std::runtime_error("The movie poster is too large.");
    std::vector<unsigned char> rgb(width * height * 3);
    if (!WebPDecodeRGBInto(data, bytes.size(), rgb.data(), rgb.size(), width * 3))
      throw std::runtime_error("Could not decode the WebP poster.");
    saved = CJpegIO::CreateThumbnailFromSurface(rgb.data(), width, height, XB_FMT_RGB8, width * 3, temp);
  }
  else
  {
    CJpegIO jpeg;
    if (!jpeg.LoadImageFromMemory(data, bytes.size(), 500, 750) ||
        !jpeg.Width() || !jpeg.Height() || jpeg.Width() > 1536 || jpeg.Height() > 2048)
      throw std::runtime_error("The provider returned an unreadable poster.");
    std::vector<unsigned char> pixels(jpeg.Width() * jpeg.Height() * 4);
    if (!jpeg.Decode(pixels.data(), jpeg.Width(), jpeg.Height(), jpeg.Width() * 4, XB_FMT_A8R8G8B8))
      throw std::runtime_error("The poster could not be decoded.");
    CFile output;
    if (!output.OpenForWrite(temp, true))
      throw std::runtime_error("Could not open the poster folder.");
    saved = output.Write(bytes.data(), bytes.size()) == static_cast<ssize_t>(bytes.size());
  }
  if (!saved || !CFile::Rename(temp, file))
  {
    CFile::Delete(temp);
    throw std::runtime_error("Could not save the poster on the Xbox.");
  }
  return file;
}

// Only infer identity from filenames generated by SavePoster, never from user art.
std::string PosterId(CVideoDatabase& db, int id)
{
  const auto path = db.GetArtForItem(id, MediaTypeMovie, "poster");
  if (!path.starts_with(posterDir) || !path.ends_with(".jpg"))
    return {};
  const auto key = path.substr(sizeof(posterDir) - 1, path.size() - (sizeof(posterDir) - 1) - 4);
  return ImdbId(key) ? key : "";
}

std::string MovieId(const CVideoInfoTag& tag)
{
  auto id = tag.GetUniqueID("imdb");
  if (!ImdbId(id))
    id = tag.GetUniqueID();
  return ImdbId(id) ? id : "";
}

// An identity change must not retain the previous film's date or description.
// Validate before writing. Kodi updates the art and linked fields in one transaction.
void Rematch(CVideoInfoTag& tag, const Candidate& match, const Json& meta,
             std::set<std::string>& changed)
{
  const auto title = meta.value("name", match.title);
  const auto year = meta.value("releaseInfo", match.year);
  const auto plot = Synopsis(meta, "description");
  if (title.empty() || plot.empty() || year.size() != 4 || !StringUtils::IsNaturalNumber(year) ||
      std::atoi(year.c_str()) < 1888 || (!match.year.empty() && year != match.year))
    throw std::runtime_error("Incomplete or conflicting movie details. The match was not changed.");

  tag.m_strTitle = title;
  tag.m_strPlot = plot;
  tag.m_strPlotOutline.clear();
  tag.m_strTagLine.clear();
  tag.SetPremiered(CDateTime{});
  tag.SetYear(std::atoi(year.c_str()));
  tag.SetUniqueID(match.id, "imdb", true);
  tag.SetUniqueIDs({{"imdb", match.id}});
  tag.m_genre = meta.value("genres", std::vector<std::string>{});
  changed.insert("uniqueid");
  changed.insert("genre");
}

// Review one screen of posters at a time on memory-limited consoles.
std::optional<Candidate> Match(Catalog& catalog, const Movie& movie, bool review)
{
  if (!review && ImdbId(movie.imdb))
    return Candidate{movie.imdb, movie.title, {}, {}};
  std::string query = movie.title;
  for (;;)
  {
    const auto found = XboxArtwork::Busy(heading, "Looking up " + query,
                                          [&] { return catalog.Search(query); });
    if (!review && query == movie.title && !movie.year.empty())
    {
      auto exact = [&](const Candidate& c) {
        return c.year == movie.year && StringUtils::EqualsNoCase(c.title, movie.title);
      };
      if (std::count_if(found.begin(), found.end(), exact) == 1)
        return *std::find_if(found.begin(), found.end(), exact);
    }
    constexpr size_t pageSize = 4;
    size_t first = 0;
    for (;;)
    {
      const auto end = std::min(found.size(), first + pageSize);
      auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(
          WINDOW_DIALOG_SELECT);
      if (!dialog)
        throw Cancelled{};
      CFileItemList rows;
      XboxArtwork::Busy(heading, "Loading poster previews", [&] {
        for (size_t i = first; i < end; ++i)
        {
          const auto& c = found[i];
          auto row = std::make_shared<CFileItem>(c.title);
          std::string preview;
          try
          {
            preview = SavePoster(catalog, c.id, c.poster);
          }
          catch (const std::exception&)
          {
            // One unavailable image must not hide the other editions.
          }
          row->SetLabel(c.title + (c.year.empty() ? "" : " (" + c.year + ")"));
          row->SetLabel2(preview.empty() ? "Preview unavailable" : c.id);
          row->SetArt("thumb", preview);
          row->SetArt("icon", preview);
          rows.Add(row);
        }
      });
      dialog->Reset();
      dialog->SetHeading("Choose movie and poster for " + movie.title);
      dialog->SetUseDetails(true);
      dialog->SetItems(rows);
      const int next = end < found.size() ? dialog->Add("More posters") : -1;
      const int previous = first ? dialog->Add("Previous posters") : -1;
      const int search = dialog->Add("Search with a different title");
      dialog->Add("Skip this movie");
      dialog->Open();
      const int choice = dialog->GetSelectedItem();
      if (choice < 0)
        throw Cancelled{};
      if (choice < rows.Size())
        return found[first + choice];
      if (choice == next)
        first = end;
      else if (choice == previous)
        first -= pageSize;
      else if (choice == search && CGUIKeyboardFactory::ShowAndGetInput(query, CVariant("Movie title"), false))
        break;
      else
        return {};
    }
  }
}

void CollectFolder(const std::string& folder, std::vector<Movie>& movies)
{
  std::vector<std::string> pending{folder};
  while (!pending.empty())
  {
    auto path = pending.back();
    pending.pop_back();
    CFileItemList list;
    if (!CDirectory::GetDirectory(path, list, ".avi|.mp4|.mpg|.mpeg|.strm", DIR_FLAG_NO_FILE_DIRS))
      throw std::runtime_error("Could not read the selected movie folder.");
    for (const auto& item : list)
    {
      if (item->IsParentFolder())
        continue;
      if (item->m_bIsFolder)
      {
        pending.push_back(item->GetPath());
        continue;
      }
      std::string title, titleYear, year, type, identifier;
      auto filename = URIUtils::GetFileName(item->GetPath());
      CUtil::CleanString(filename, title, titleYear, year, true);
      CUtil::GetFilenameIdentifier(filename, type, identifier);
      movies.push_back({-1, item->GetPath(), title, year, type == "imdb" ? identifier : ""});
    }
  }
}
std::string LocalPoster(const std::string& path)
{
  CFileItem item(path, false);
  for (const auto* name : {"poster.jpg", "poster.png"})
  {
    auto poster = item.FindLocalArt(name, false);
    if (!poster.empty())
      return poster;
  }
  // A short-name poster can only be confidently attributed in a single-movie folder.
  for (const auto* name : {"poster.jpg", "poster.png"})
  {
    auto poster = item.FindLocalArt(name, true);
    if (poster.empty())
      continue;
    CFileItemList siblings;
    if (CDirectory::GetDirectory(URIUtils::GetDirectory(path), siblings,
                                 ".avi|.mp4|.mpg|.mpeg|.strm", DIR_FLAG_NO_FILE_DIRS) &&
        std::count_if(siblings.begin(), siblings.end(),
                      [](const auto& f) { return !f->m_bIsFolder; }) == 1)
      return poster;
  }
  return {};
}
bool HasPoster(CVideoDatabase& db, int id)
{
  const auto art = db.GetArtForItem(id, MediaTypeMovie, "poster");
  if (art.empty())
    return false;
  bool needsRecaching = false;
  const auto cached = CServiceBroker::GetTextureCache()->CheckCachedImage(art, needsRecaching);
  if (!cached.empty() && CFile::Exists(cached))
    return true;
  const CURL url(art);
  return !url.IsProtocol("http") && !url.IsProtocol("https") && CFile::Exists(art);
}

void Refresh()
{
  CUtil::DeleteVideoDatabaseDirectoryCache();
  // Home widgets and All videos use directory providers, not media windows.
  CServiceBroker::GetAnnouncementManager()->Announce(ANNOUNCEMENT::VideoLibrary, "OnRefresh");
  auto* gui = CServiceBroker::GetGUI();
  gui->GetInfoManager().GetInfoProviders().GetLibraryInfoProvider().ResetLibraryBools();
  CGUIMessage update(GUI_MSG_NOTIFY_ALL, 0, 0, GUI_MSG_UPDATE, 0);
  gui->GetWindowManager().SendThreadMessage(update);
}
} // namespace

int ScanXboxMovieArt(const std::vector<std::string>& args)
{
  unsigned saved = 0, skipped = 0, plots = 0;
  std::string message;
  try
  {
    CVideoDatabase db;
    if (!db.Open())
      throw std::runtime_error("Could not open the movie library.");
    std::vector<Movie> movies;
    CFileItemList list;
    if (!db.GetMoviesByWhere("videodb://movies/titles/", {}, list))
      throw std::runtime_error("Could not read the movie library.");
    std::vector<Movie> library;
    for (const auto& item : list)
    {
      const auto* tag = item->GetVideoInfoTag();
      if (!tag)
        continue;
      // Previous poster choices can have supplied the database year and IMDb ID.
      // Use the filename as independent evidence when repairing an assignment.
      const auto filename = URIUtils::GetFileName(tag->m_strFileNameAndPath);
      std::string title, both, year, type, id;
      CUtil::CleanString(filename, title, both, year, true);
      CUtil::GetFilenameIdentifier(filename, type, id);
      library.push_back({tag->m_iDbId, tag->m_strFileNameAndPath, tag->m_strTitle, year,
                         type == "imdb" ? id : ""});
      const auto posterId = PosterId(db, tag->m_iDbId);
      if (!HasPoster(db, tag->m_iDbId) || tag->m_strPlot.empty() ||
          (!posterId.empty() && posterId != MovieId(*tag)))
        movies.push_back(library.back());
    }
    std::vector<std::string> options;
    if (!movies.empty())
      options.push_back(fmt::format("Check artwork and details ({})", movies.size()));
    options.push_back("Scan a movie folder");
    const int change = static_cast<int>(options.size());
    options.push_back("Correct a movie match or remove a poster");
    const bool indexed = args == std::vector<std::string>{"indexed"};
    if (indexed && movies.empty()) { kodi::web::RecordSetupResult("movie_posters",0,0,"Already covered"); return 0; }
    int option =
        indexed || list.IsEmpty()
            ? 0
            : Choose(movies.empty() ? "All library posters are present" : heading, options);
    const bool review = !indexed && !library.empty() && option == change;
    if (review)
    {
      std::vector<std::string> labels;
      for (const auto& m : library)
        labels.push_back(m.title + "  (" + URIUtils::GetFileName(m.path) + ")");
      auto selected = library.at(Choose("Choose a movie", labels));
      if (Choose("Poster for " + selected.title, {"Choose movie and update details", "Remove poster"}) == 1)
      {
        if (!db.RemoveArtForItem(selected.id, MediaTypeMovie, "poster"))
          throw std::runtime_error("Could not remove the poster.");
        Refresh();
        CGUIDialogOK::ShowAndGetInput(heading, "Poster removed for " + selected.title);
        return 0;
      }
      movies = {std::move(selected)};
    }
    else if (movies.empty() || option == 1)
    {
      VECSOURCES shares;
      if (auto* sources = CMediaSourceSettings::GetInstance().GetSources("video"))
        shares = *sources;
      CServiceBroker::GetMediaManager().GetLocalDrives(shares, false);
      std::string folder;
      if (!CGUIDialogFileBrowser::ShowAndGetDirectory(shares, "Choose your movie folder", folder))
        return 0;
      movies = XboxArtwork::Busy(heading, "Reading movie files",
                    [&]
                    {
                      std::vector<Movie> found;
                      CollectFolder(folder, found);
                      return found;
                    });
    }
    std::unique_ptr<Catalog> catalog;
    for (const Movie& movie : movies)
    {
      CVideoInfoTag tag;
      bool exists = db.GetMovieInfo(movie.path, tag, movie.id);
      bool keepPoster = !review && exists && HasPoster(db, tag.m_iDbId);
      if (!exists && movie.id >= 0)
        throw std::runtime_error("The movie is no longer in the library. Refresh and try again.");
      const auto storedId = MovieId(tag);
      const auto posterId = keepPoster ? PosterId(db, tag.m_iDbId) : std::string{};
      const bool conflict = !posterId.empty() && posterId != storedId;
      if (conflict && indexed)
      {
        ++skipped;
        message = "Conflicting movie IDs. Review matches in Find movie artwork. ";
        continue;
      }
      if (keepPoster && !conflict && !tag.m_strPlot.empty())
        continue;
      auto poster = review ? std::string{} : LocalPoster(movie.path);
      if (!exists)
      {
        tag.m_strFileNameAndPath = movie.path;
        tag.m_strTitle = movie.title;
      }
      // Save local artwork before any optional network lookup.
      if (!keepPoster && !review && !poster.empty() && tag.m_strPlot.empty())
      {
        if (!exists)
          tag.m_iDbId = db.SetDetailsForMovie(tag, {{"poster", poster}});
        else
          db.SetArtForItem(tag.m_iDbId, MediaTypeMovie, "poster", poster);
        if (tag.m_iDbId < 0 || db.GetArtForItem(tag.m_iDbId, MediaTypeMovie, "poster") != poster)
          throw std::runtime_error("Could not save the local poster.");
        keepPoster = true;
        ++saved;
      }
      std::set<std::string> changed{"art.altered"};
      if (poster.empty() || tag.m_strPlot.empty())
      {
        if (!catalog)
          catalog = XboxArtwork::Busy(heading, "Connecting to Cinemeta", [] { return std::make_unique<Catalog>(); });
        auto lookup = movie;
        if (!posterId.empty())
          lookup.imdb = posterId;
        else if (!ImdbId(lookup.imdb))
          lookup.imdb = storedId;
        auto match = Match(*catalog, lookup, review);
        if (!match)
        {
          ++skipped;
          continue;
        }
        Json meta;
        poster = XboxArtwork::Busy(heading, "Getting the poster for " + match->title,
                      [&]
                      {
                        meta = MovieMetadata(*catalog, *match);
                        if (keepPoster || !poster.empty())
                          return poster;
                        return SavePoster(*catalog, match->id, meta.value("poster", ""));
                      });
        if (keepPoster)
          poster = db.GetArtForItem(tag.m_iDbId, MediaTypeMovie, "poster");
        if (poster.empty())
        {
          ++skipped;
          continue;
        }

        // A replacement may also fix a stale year on an otherwise matching ID.
        const auto release = meta.value("releaseInfo", match->year);
        const bool wrongYear = review && tag.GetYear() > 0 && release.size() == 4 &&
                               StringUtils::IsNaturalNumber(release) &&
                               tag.GetYear() != std::atoi(release.c_str());
        const bool newIdentity = exists && (match->id != storedId || wrongYear);
        if (newIdentity && (conflict || !storedId.empty() || !tag.m_strPlot.empty() ||
                            tag.GetYear() > 0))
        {
          const auto label = meta.value("name", match->title) + " (" +
                             meta.value("releaseInfo", match->year) + ")  " + match->id;
          if (indexed || Choose("Replace details for " + tag.m_strTitle + "?",
                                {"Use " + label, "Skip this movie"}) != 0)
          {
            ++skipped;
            continue;
          }
          Rematch(tag, *match, meta, changed);
        }
        else if (keepPoster)
        {
          const auto plot = Synopsis(meta, "description");
          if (!plot.empty())
          {
            if (!db.SetSingleValue(VideoDbContentType::MOVIES, tag.m_iDbId, VIDEODB_ID_PLOT, plot))
              throw std::runtime_error("Could not save the synopsis.");
            ++plots;
          }
          else
            ++skipped;
          continue;
        }
        if (tag.m_strPlot.empty())
          tag.m_strPlot = Synopsis(meta, "description");
        if (!exists)
          tag.m_strTitle = meta.value("name", movie.title);
        const auto year = meta.value("releaseInfo", match->year);
        if (tag.GetYear() <= 0 && year.size() == 4 && StringUtils::IsNaturalNumber(year))
          tag.SetYear(std::atoi(year.c_str()));
        if (tag.GetUniqueID("imdb").empty())
        {
          tag.SetUniqueID(match->id, "imdb", tag.GetUniqueIDs().empty());
          changed.insert("uniqueid");
        }
        if (tag.m_genre.empty() && meta.contains("genres") && meta["genres"].is_array())
        {
          tag.m_genre = meta["genres"].get<std::vector<std::string>>();
          changed.insert("genre");
        }
      }
      if ((exists ? db.UpdateDetailsForMovie(tag.m_iDbId, tag, {{"poster", poster}}, changed)
                  : db.SetDetailsForMovie(tag, {{"poster", poster}})) < 0)
        throw std::runtime_error("Could not update the movie library.");
      ++saved;
    }
  }
  catch (const Cancelled&)
  {
    message = "Scan stopped. ";
  }
  catch (const std::exception& e)
  {
    message = std::string(e.what()) + "[CR]";
  }
  if (saved || plots)
    Refresh();
  kodi::web::RecordSetupResult("movie_posters",saved,skipped,message);
  CGUIDialogOK::ShowAndGetInput(
      heading, message + fmt::format("Movie matches saved: {}. Synopses filled: {}. Skipped: {}.", saved, plots, skipped));
  auto& windows = CServiceBroker::GetGUI()->GetWindowManager();
  if (saved && windows.GetActiveWindow() == WINDOW_HOME)
  {
    windows.ActivateWindow(WINDOW_VIDEO_NAV, "videodb://movies/titles/");
    CGUIMessage wall(GUI_MSG_CHANGE_VIEW_MODE, WINDOW_VIDEO_NAV, 0, 500);
    windows.SendMessage(wall);
  }
  return 0;
}

namespace
{
Json FindSeries(Catalog& catalog, const CVideoInfoTag& tag)
{
  const auto results = Json::parse(catalog.Get("https://api.tvmaze.com/search/shows?q=" +
                                               CURL::Encode(tag.m_strTitle), 1024 * 1024));
  const auto imdb = tag.GetUniqueID("imdb");
  std::string folder = tag.m_strPath;
  URIUtils::RemoveSlashAtEnd(folder);
  std::string cleanTitle, titleWithYear, folderYear;
  CUtil::CleanString(URIUtils::GetFileName(folder), cleanTitle, titleWithYear, folderYear, true);
  const auto year = StringUtils::EqualsNoCase(cleanTitle, tag.m_strTitle) && !folderYear.empty()
                        ? folderYear : std::to_string(tag.GetYear());
  Json match;
  for (const auto& result : results)
  {
    const auto& show = result.at("show");
    const auto& external = show.at("externals");
    if (ImdbId(imdb))
    {
      if (external.contains("imdb") && external["imdb"] == imdb)
        return show;
      continue;
    }
    const auto& date = show.at("premiered");
    if (date.is_string() &&
        date.get<std::string>().substr(0, 4) == year &&
        StringUtils::EqualsNoCase(tag.m_strTitle, show.at("name").get<std::string>()))
    {
      if (!match.is_null())
        return {};
      match = show;
    }
  }
  return match;
}

std::string TvPoster(Catalog& catalog, const Json& item, const std::string& key)
{
  const auto& image = item.at("image");
  if (!image.is_object() || !image.contains("medium") || !image["medium"].is_string())
    return {};
  return SavePoster(catalog, key, image["medium"].get<std::string>());
}
}

int ScanXboxTvArt(const std::vector<std::string>&)
{
  const std::string title = "Find TV artwork";
  unsigned int saved = 0, plots = 0, seriesPlots = 0;
  const char* state = "finished";
  std::string error;
  try
  {
    XboxArtwork::Busy(title, "Looking for missing artwork and episode synopses on TVmaze", [&]
    {
      CVideoDatabase db;
      CFileItemList shows;
      if (!db.Open() || !db.GetTvShowsByWhere("videodb://tvshows/titles/", {}, shows))
        throw std::runtime_error("Could not read the TV library.");
      Catalog catalog;
      for (const auto& item : shows)
      {
        const auto* tag = item->GetVideoInfoTag();
        if (!tag) continue;
        const int id = tag->m_iDbId;
        CFileItemList seasons;
        if (!db.GetSeasonsNav(fmt::format("videodb://tvshows/titles/{}/", id), seasons,
                              -1, -1, -1, -1, id, false))
          throw std::runtime_error("Could not read the season list.");
        std::map<int, int> missing;
        for (const auto& season : seasons)
        {
          const auto* info = season->GetVideoInfoTag();
          if (info && info->m_iSeason >= 0 && db.GetArtForItem(info->m_iDbId, MediaTypeSeason, "poster").empty())
            missing[info->m_iSeason] = info->m_iDbId;
        }
        const bool needsShow = db.GetArtForItem(id, MediaTypeTvShow, "poster").empty();
        CVideoDatabase::Filter filter;
        filter.AppendWhere(db.PrepareSQL("idShow = %i AND COALESCE(c01, '') = ''", id));
        CFileItemList episodes;
        if (!db.GetEpisodesByWhere("videodb://tvshows/titles/", filter, episodes))
          throw std::runtime_error("Could not read episodes missing a synopsis.");
        if (!needsShow && !tag->m_strPlot.empty() && missing.empty() && episodes.IsEmpty()) continue;
        const auto show = FindSeries(catalog, *tag);
        if (show.is_null()) continue;
        if (tag->m_strPlot.empty())
        {
          const auto plot = Synopsis(show, "summary");
          if (!plot.empty())
          {
            if (!db.SetSingleValue(VideoDbContentType::TVSHOWS, id, VIDEODB_ID_TV_PLOT, plot))
              throw std::runtime_error("Could not save the series synopsis.");
            ++seriesPlots;
          }
        }
        const auto providerId = std::to_string(show.at("id").get<int>());
        for (const auto& episode : episodes)
        {
          const auto* info = episode->GetVideoInfoTag();
          if (!info || info->m_iEpisode < 1 || info->m_iSeason < 1)
            continue;
          const auto url = fmt::format("https://api.tvmaze.com/shows/{}/episodebynumber?season={}&number={}",
                                       providerId, info->m_iSeason, info->m_iEpisode);
          const auto body = catalog.Get(url, 256 * 1024, false, true);
          if (body.empty()) continue;
          const auto record = Json::parse(body);
          if (record.value("season", -1) != info->m_iSeason ||
              record.value("number", -1) != info->m_iEpisode ||
              !StringUtils::EqualsNoCase(record.value("name", ""), info->m_strTitle))
            continue;
          const auto plot = Synopsis(record, "summary");
          if (plot.empty()) continue;
          if (!db.SetSingleValue(VideoDbContentType::EPISODES, info->m_iDbId, VIDEODB_ID_EPISODE_PLOT, plot))
            throw std::runtime_error("Could not save the episode synopsis.");
          ++plots;
        }
        auto save = [&](int dbId, const MediaType& type, const Json& record, const std::string& key)
        {
          const auto poster = TvPoster(catalog, record, key);
          if (poster.empty()) return;
          db.SetArtForItem(dbId, type, "poster", poster);
          if (db.GetArtForItem(dbId, type, "poster") == poster) ++saved;
        };
        if (needsShow) save(id, MediaTypeTvShow, show, "tv-" + providerId);
        if (!missing.empty())
        {
          const auto remote = Json::parse(catalog.Get("https://api.tvmaze.com/shows/" + providerId +
                                                      "/seasons", 512 * 1024));
          for (const auto& season : remote)
          {
            const auto number = season.at("number").get<int>();
            if (missing.contains(number))
              save(missing.at(number), MediaTypeSeason, season, fmt::format("tv-{}-s{}", providerId, number));
          }
        }
      }
    });
  }
  catch (const Cancelled&) { state = "cancelled"; error = "Stopped. "; }
  catch (const std::exception& e) { state = "failed"; error = std::string(e.what()) + "[CR]"; }
  if (saved || plots || seriesPlots) Refresh();
  const auto summary = error + fmt::format("{} posters, {} series synopses and {} episode synopses added from TVmaze.", saved, seriesPlots, plots);
  kodi::web::RecordTvResult(state, saved, seriesPlots, plots, summary);
  CGUIDialogOK::ShowAndGetInput(title, summary);
  return 0;
}
