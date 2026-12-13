#include "../web/LibrarySetup.h"
// SPDX-License-Identifier: GPL-2.0-or-later
#include "AlbumArt.h"

#include "Artwork.h"
#include "FileItem.h"
#include "GUIUserMessages.h"
#include "URL.h"
#include "Util.h"
#include "dialogs/GUIDialogOK.h"
#include "dialogs/GUIDialogSelect.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "guilib/JpegIO.h"
#include "guilib/TextureFormats.h"
#include "interfaces/AnnouncementManager.h"
#include "music/Album.h"
#include "music/MusicDatabase.h"
#include "music/tags/MusicInfoTag.h"
#include "utils/StringUtils.h"
#include "utils/XBMCTinyXML.h"
#include "utils/URIUtils.h"
#include "utils/log.h"

#include <mutex>
#include <thread>

#include <nlohmann/json.hpp>

namespace
{
using namespace XFILE;
using namespace XboxArtwork;
using Json = nlohmann::json;
constexpr char heading[] = "Find album artwork";
constexpr char directory[] = "special://profile/AlbumCovers/";
std::mutex lookupMutex;

bool ReleaseId(const std::string& id)
{
  if (id.size() != 36)
    return false;
  for (size_t i = 0; i < id.size(); ++i)
  {
    if (i == 8 || i == 13 || i == 18 || i == 23)
    {
      if (id[i] != '-')
        return false;
    }
    else if (!std::isxdigit(static_cast<unsigned char>(id[i])))
      return false;
  }
  return true;
}

struct Edition
{
  std::string id, title, artist, date, country, group;
};

std::string QueryText(const std::string& text)
{
  std::string escaped;
  for (char c : text)
  {
    if (c == '"' || c == '\\')
      escaped += '\\';
    escaped += c;
  }
  return '"' + escaped + '"';
}

void PaceMusicBrainz()
{
  using namespace std::chrono;
  // MusicBrainz permits one request per second per client.
  static steady_clock::time_point nextRequest;
  if (nextRequest > steady_clock::now())
    std::this_thread::sleep_until(nextRequest);
  nextRequest = steady_clock::now() + seconds(1);
}

std::vector<Edition> Search(Client& client, const CAlbum& album, bool& complete)
{
  PaceMusicBrainz();
  auto query = "release:" + QueryText(album.strAlbum) +
               " AND artist:" + QueryText(album.GetAlbumArtistString());
  const auto year = album.strReleaseDate.substr(0, 4);
  if (year.size() == 4 && year.find_first_not_of("0123456789") == std::string::npos)
    query += " AND date:" + year;
  const auto data = Json::parse(client.Get(
      "https://musicbrainz.org/ws/2/release/?fmt=json&limit=5&query=" + CURL::Encode(query),
      128 * 1024));
  std::vector<Edition> editions;
  for (const auto& r : data.at("releases"))
  {
    if (!ReleaseId(r.value("id", "")))
      continue;
    std::string artist;
    for (const auto& a : r.at("artist-credit"))
    {
      auto name = a.value("name", "");
      if (name.empty() && a.contains("artist"))
        name = a.at("artist").value("name", "");
      artist += name + a.value("joinphrase", "");
    }
    editions.push_back({r.at("id"), r.at("title"), artist, r.value("date", ""),
                        r.value("country", ""),
                        r.value("release-group", Json::object()).value("id", "")});
  }
  complete = data.value("count", 0u) == editions.size();
  return editions;
}

std::string Cover(Client& client, const std::string& id, bool group)
{
  if (!ReleaseId(id))
    return {};
  const auto path = std::string(directory) + id + ".jpg";
  if (CFile::Exists(path))
    return path;
  auto bytes = client.Get(std::string("https://coverartarchive.org/") +
                              (group ? "release-group/" : "release/") + id + "/front-250",
                          256 * 1024, true, true);
  if (bytes.empty())
    return {};
  auto* data = reinterpret_cast<unsigned char*>(bytes.data());
  CJpegIO jpeg;
  if (!jpeg.LoadImageFromMemory(data, bytes.size(), 250, 250) || !jpeg.Width() || !jpeg.Height() ||
      jpeg.Width() > 256 || jpeg.Height() > 256)
    throw std::runtime_error("The cover service returned an unreadable thumbnail.");
  std::vector<unsigned char> pixels(jpeg.Width() * jpeg.Height() * 4);
  if (!jpeg.Decode(pixels.data(), jpeg.Width(), jpeg.Height(), jpeg.Width() * 4, XB_FMT_A8R8G8B8))
    throw std::runtime_error("The album cover could not be decoded.");
  CDirectory::Create(directory);
  const auto temp = std::string(directory) + id + ".tmp";
  CFile output;
  if (!output.OpenForWrite(temp, true))
    throw std::runtime_error("Could not open the album cover folder.");
  const bool saved = output.Write(data, bytes.size()) == static_cast<ssize_t>(bytes.size());
  output.Close();
  if (!saved || !CFile::Rename(temp, path))
  {
    CFile::Delete(temp);
    throw std::runtime_error("Could not save the album cover.");
  }
  return path;
}

std::string Lookup(const CAlbum& album, bool interactive)
{
  auto work = [&](const std::string& label, auto fn)
  { return interactive ? Busy(heading, label, fn) : fn(); };
  Client client;
  auto fetch = [&](const Edition& e)
  {
    return work("Getting cover for " + e.title,
                [&]
                {
                  auto art = Cover(client, e.id, false);
                  return art.empty() ? Cover(client, e.group, true) : art;
                });
  };
  if (ReleaseId(album.strMusicBrainzAlbumID))
    return fetch(
        {album.strMusicBrainzAlbumID, album.strAlbum, {}, {}, {}, album.strReleaseGroupMBID});
  if (album.strAlbum.empty() || album.GetAlbumArtistString().empty())
    return {};
  bool complete = false;
  auto editions =
      work("Looking up " + album.strAlbum, [&] { return Search(client, album, complete); });
  const Edition* match = nullptr;
  for (const auto& e : editions)
  {
    if (!StringUtils::EqualsNoCase(e.title, album.strAlbum) ||
        !StringUtils::EqualsNoCase(e.artist, album.GetAlbumArtistString()) ||
        (!album.strReleaseDate.empty() && e.date.substr(0, 4) != album.strReleaseDate.substr(0, 4)))
      continue;
    if (match)
    {
      match = nullptr;
      break;
    }
    match = &e;
  }
  if (match && complete)
    return fetch(*match);
  if (!interactive || editions.empty())
    return {};
  auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(
      WINDOW_DIALOG_SELECT);
  if (!dialog)
    return {};
  CFileItemList items;
  for (const auto& e : editions)
  {
    auto item = std::make_shared<CFileItem>(e.title);
    item->SetLabel2(e.artist + "  " + e.date + "  " + e.country);
    item->SetArt("thumb", fetch(e));
    items.Add(item);
  }
  dialog->Reset();
  dialog->SetHeading("Choose a cover for " + album.strAlbum);
  dialog->SetUseDetails(true);
  dialog->SetItems(items);
  dialog->Add("Skip this album");
  dialog->Open();
  int i = dialog->GetSelectedItem();
  if (i < 0)
    throw Cancelled{};
  return i < items.Size() ? items[i]->GetArt("thumb") : "";
}

std::string FindAlbumDescription(const CAlbum& album, const std::string& path)
{
  if (!path.empty())
  {
    CXBMCTinyXML xml;
    const auto nfo = URIUtils::AddFileToFolder(path, "album.nfo");
    if (CFile::Exists(nfo) && xml.LoadFile(nfo) && xml.RootElement())
    {
      CAlbum local;
      if (local.Load(xml.RootElement()) && !local.strReview.empty() &&
          (local.strAlbum.empty() || StringUtils::EqualsNoCase(local.strAlbum, album.strAlbum)))
        return local.strReview;
    }
  }

  Client client;
  auto group = album.strReleaseGroupMBID;
  if (!ReleaseId(group))
  {
    const auto artist = album.GetAlbumArtistString();
    if (artist.empty()) return {};
    const auto query = "releasegroup:" + QueryText(album.strAlbum) + " AND artist:" + QueryText(artist);
    PaceMusicBrainz();
    const auto search = Json::parse(client.Get("https://musicbrainz.org/ws/2/release-group/?fmt=json&limit=10&query=" +
                                               CURL::Encode(query), 192 * 1024));
    if (search.at("count").get<unsigned>() > 10) return {};
    for (const auto& entry : search.at("release-groups"))
    {
      const auto& credits = entry.at("artist-credit");
      if (credits.size() == 1 && StringUtils::EqualsNoCase(credits.at(0).at("name"), artist) &&
          StringUtils::EqualsNoCase(entry.at("title"), album.strAlbum))
      {
        if (ReleaseId(group)) return {};
        group = entry.at("id").get<std::string>();
      }
    }
  }
  if (!ReleaseId(group)) return {};
  PaceMusicBrainz();
  const auto data = Json::parse(client.Get("https://musicbrainz.org/ws/2/release-group/" + group +
                                           "?inc=url-rels&fmt=json", 160 * 1024));
  for (const auto& link : data.at("relations"))
  {
    if (link.value("type", "") != "wikidata") continue;
    const auto uri = link.at("url").at("resource").get<std::string>();
    const auto id = URIUtils::GetFileName(uri);
    if (id.size() < 2 || id[0] != 'Q' || id.find_first_not_of("0123456789", 1) != std::string::npos)
      continue;
    const auto entity = Json::parse(client.Get("https://www.wikidata.org/w/api.php?action=wbgetentities&format=json&props=sitelinks&sitefilter=enwiki&ids=" +
                                               id, 64 * 1024));
    const auto& sites = entity.at("entities").at(id).at("sitelinks");
    if (!sites.contains("enwiki")) continue;
    auto title = sites.at("enwiki").at("title").get<std::string>();
    StringUtils::Replace(title, " ", "_");
    const auto page = CURL::Encode(title);
    const auto body = client.Get("https://en.wikipedia.org/api/rest_v1/page/summary/" + page, 96 * 1024, false, true);
    if (body.empty()) continue;
    const auto summary = Json::parse(body);
    const auto extract = summary.value("extract", "");
    if (!extract.empty() && summary.value("type", "") == "standard")
      return extract + "\n\nWikipedia contributors (CC BY-SA): https://en.wikipedia.org/wiki/" + page;
  }
  return {};
}

bool Fill(CMusicDatabase& db, int id, bool interactive)
{
  if (!db.GetArtForItem(id, "album", "thumb").empty())
    return false;
  CAlbum album;
  if (!db.GetAlbum(id, album, false))
    return false;
  auto art = Lookup(album, interactive);
  if (art.empty() || !db.GetArtForItem(id, "album", "thumb").empty())
    return false;
  db.SetArtForItem(id, "album", "thumb", art);
  return true;
}
} // namespace

bool FindXboxAlbumCover(CMusicDatabase& db, int id)
{
  std::unique_lock lock(lookupMutex, std::try_to_lock);
  if (!lock)
    return true;
  try
  {
    Fill(db, id, false);
  }
  catch (const std::exception& e)
  {
    CLog::Log(LOGWARNING, (std::string("Album artwork lookup deferred: ") + e.what()).c_str());
    return false;
  }
  return true;
}

int ScanXboxAlbumArt(const std::vector<std::string>& args)
{
  std::unique_lock lock(lookupMutex, std::try_to_lock);
  if (!lock)
  {
    CGUIDialogOK::ShowAndGetInput(heading, "Album artwork lookup is already running.");
    return 0;
  }
  const bool descriptions = args == std::vector<std::string>{"descriptions"};
  unsigned saved = 0, skipped = 0, failed = 0;
  std::string message;
  try
  {
    CMusicDatabase db;
    if (!db.Open())
      throw std::runtime_error("Could not open the music library.");
    SortDescription sort;
    sort.sortBy = SortByAlbum;
    sort.sortOrder = SortOrderAscending;
    for (int start = 0;; start += 24)
    {
      sort.limitStart = start;
      sort.limitEnd = start + 24;
      CFileItemList items;
      if (!db.GetAlbumsNav("musicdb://albums/", items, -1, -1, {}, sort))
        break;
      for (const auto& item : items)
      {
        int id = item->GetMusicInfoTag()->GetDatabaseId();
        if (descriptions)
        {
          CAlbum album;
          if (!db.GetAlbum(id, album, false) || album.strAlbum.empty() || !album.strReview.empty())
            continue;
          std::string path;
          db.GetAlbumPath(id, path);
          std::string review;
          try
          {
            review = Busy("Find album descriptions", album.strAlbum,
                          [&] { return FindAlbumDescription(album, path); });
          }
          catch (const std::exception& e)
          {
            message = album.strAlbum + ": " + e.what() + "[CR]";
            ++failed;
            continue;
          }
          if (review.empty())
            ++skipped;
          else if (db.ExecuteQuery(db.PrepareSQL("UPDATE album SET strReview='%s' WHERE idAlbum=%i AND COALESCE(strReview,'')=''",
                                                 review.c_str(), id)))
            ++saved;
          else
            throw std::runtime_error("Could not save the album description.");
          continue;
        }
        if (!db.GetArtForItem(id, "album", "thumb").empty())
          continue;
        if (Fill(db, id, true))
          ++saved;
        else
          ++skipped;
      }
      if (items.Size() < 24)
        break;
    }
  }
  catch (const Cancelled&)
  {
    message = "Lookup stopped. ";
  }
  catch (const std::exception& e)
  {
    message = std::string(e.what()) + "[CR]";
  }
  if (saved)
  {
    CServiceBroker::GetAnnouncementManager()->Announce(ANNOUNCEMENT::AudioLibrary, "OnAlbumArtUpdated");
    CUtil::DeleteMusicDatabaseDirectoryCache();
    CGUIMessage update(GUI_MSG_NOTIFY_ALL, 0, 0, GUI_MSG_UPDATE, 0);
    CServiceBroker::GetGUI()->GetWindowManager().SendThreadMessage(update);
  }
  if (descriptions)
  {
    CGUIDialogOK::ShowAndGetInput("Find album descriptions",
        message + fmt::format("{} descriptions added. {} albums without a match. {} lookups failed.", saved, skipped, failed));
    return 0;
  }
  kodi::web::RecordSetupResult("album_art",saved,skipped,message);
  CGUIDialogOK::ShowAndGetInput(
      heading, message + fmt::format("{} covers added. {} albums skipped.", saved, skipped));
  return 0;
}
