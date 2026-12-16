// SPDX-License-Identifier: GPL-2.0-or-later
// Used by the GUI-thread MCP dispatcher and its queued GUI built-in.
bool SourcesUnlocked(const char* type)
{
  auto sources = CMediaSourceSettings::GetInstance().GetSources(type);
  return !sources || std::none_of(sources->begin(), sources->end(),
      [](const auto& source) { return source.m_iHasLock == LOCK_STATE_LOCKED; });
}

Json AlbumAction(const Json& args)
{
  CMusicDatabase db;
  if (!SourcesUnlocked("music") || !db.Open())
    throw std::runtime_error("Music library unavailable for this profile");
  const auto action = args.at("action").get<std::string>();
  if (action != "search_albums")
  {
    const auto& value = args.at("album_id");
    if (!value.is_number_integer() || value < 1 || value > INT_MAX) throw -32602;
    const int id = value.get<int>();
    const std::vector<std::string> path{"albums",std::to_string(id)};
    if (action == "play_track")
    {
      const auto song = args.at("track_id").get<std::string>();
      if (song.empty() || song.find_first_not_of("0123456789") != std::string::npos) throw -32602;
      // HomeAlbums checks membership across the entire album before posting.
      HomeAlbums(db, path, 0, song);
      return {{"state","queued"},{"album_id",id},{"track_id",song}};
    }
    const int offset = args.value("offset",0);
    if (offset < 0 || offset > INT_MAX - 24) throw -32602;
    auto tracks = HomeAlbums(db, path, offset, "");
    if (tracks["total"] == 0) throw std::runtime_error("Album has no supported tracks");
    if (action == "album_details") return tracks;
    auto first = HomeAlbums(db, path, 0, "");
    HomeAlbums(db,path,0,first.at("items").at(0).at("id").get<std::string>());
    return {{"state","queued"},{"album_id",id}};
  }
  const auto query = StringUtils::ToLower(args.value("query",std::string{}));
  const int offset = args.value("offset",0), limit = args.value("limit",20);
  if (offset < 0 || limit < 1 || limit > 50) throw -32602;
  Json albums = Json::array();
  int total = 0;
  for (int page = 0;; page += 24)
  {
    const auto batch = HomeAlbums(db, {"albums"}, page, "");
    for (const auto& row : batch.at("items"))
    {
      if (StringUtils::ToLower(row.at("label").get<std::string>()).find(query) == std::string::npos) continue;
      if (total++ >= offset && albums.size() < static_cast<size_t>(limit))
        albums.push_back({{"album_id",std::stoi(row.at("id").get<std::string>())},
                          {"title",row.at("label")},{"artist",row.at("detail")}});
    }
    if (batch.at("items").size() < 24) break;
  }
  return {{"albums",albums},{"total",total},{"offset",offset}};
}

std::string ProfilePath() { return CSpecialProtocol::TranslatePath("special://profile/"); }
struct SetupJob
{
  std::string id, profile, activity, request, state;
  Json outcome;
  int offset{};
};
std::deque<SetupJob> jobs;
struct PreviewCoverage { std::string profile; int games{-1}, missing{}; uint64_t ticks{}; };
PreviewCoverage coverage;

Json Activity(const char* name, int total, int missing, const char* benefit)
{
  const char* state = total == 0 ? "not_applicable" : total < 0 || missing < 0 ? "unknown" :
                      missing == 0 ? "complete" : "available";
  Json result = {{"activity",name},{"state",state},{"total",total >= 0 ? Json(total) : Json(nullptr)},
          {"missing",missing >= 0 ? Json(missing) : Json(nullptr)},{"benefit",benefit}};
  for (const auto& j : jobs)
    if (j.profile == ProfilePath() && j.activity == name && (j.state == "queued" || j.state == "waiting_on_tv"))
    { result["state"] = "running"; result["job_id"] = j.id; }
  return result;
}

int Count(CDatabase& db, const char* sql)
{
  const auto value = db.GetSingleValue(sql);
  if (value.empty()) return -1;
  return std::stoi(value);
}

bool ScanBusy(bool music)
{
  return music ? CMusicLibraryQueue::GetInstance().IsScanningLibrary()
               : CVideoLibraryQueue::GetInstance().IsScanningLibrary();
}

int SourceCount(bool music)
{
  const char* type = music ? "music" : "video";
  if (!SourcesUnlocked(type)) return -1;
  const auto* sources = CMediaSourceSettings::GetInstance().GetSources(type);
  return sources ? static_cast<int>(sources->size()) : 0;
}

Json ScanActivity(bool music)
{
  const int count = SourceCount(music);
  auto result = Activity(music ? "scan_music" : "scan_video", count, -1,
                         "Refresh configured sources on explicit request");
  if (result["state"] != "running" && count > 0)
    result["state"] = ScanBusy(music) ? "running" : "available";
  result["evidence"] = "Source count only. No evidence that a scan is needed.";
  return result;
}

Json Assess()
{
  CMusicDatabase music;
  int shows = -1, gaps = -1;
  int albums = -1, covers = -1, movies = -1, posters = -1;
  if (SourcesUnlocked("music") && music.Open())
  {
    albums = Count(music,"SELECT count(*) FROM album WHERE strReleaseType='album'");
    covers = Count(music,"SELECT count(*) FROM album a WHERE a.strReleaseType='album' AND NOT EXISTS (SELECT 1 FROM art WHERE media_type='album' AND media_id=a.idAlbum AND type='thumb' AND url<>'')");
  }
  CVideoDatabase video;
  if (SourcesUnlocked("video") && video.Open())
  {
    shows = Count(video,"SELECT count(*) FROM tvshow");
    gaps = shows > 0 ? Count(video,
        "SELECT count(*) FROM tvshow t WHERE COALESCE(t.c01,'')='' OR "
        "NOT EXISTS (SELECT 1 FROM art WHERE media_type='tvshow' AND media_id=t.idShow AND type='poster' AND url<>'') OR "
        "EXISTS (SELECT 1 FROM seasons s WHERE s.idShow=t.idShow AND s.season>=0 AND "
        "EXISTS (SELECT 1 FROM episode ep WHERE ep.idShow=s.idShow AND ep.idSeason=s.idSeason) AND NOT EXISTS "
        "(SELECT 1 FROM art WHERE media_type='season' AND media_id=s.idSeason AND type='poster' AND url<>'')) OR "
        "EXISTS (SELECT 1 FROM episode e WHERE e.idShow=t.idShow AND COALESCE(e.c01,'')='' AND "
        "CAST(e.c12 AS INTEGER)>0 AND CAST(e.c13 AS INTEGER)>0)") : shows;
    movies = Count(video,"SELECT count(*) FROM movie");
    posters = Count(video,"SELECT count(*) FROM movie m WHERE NOT EXISTS (SELECT 1 FROM art WHERE media_type='movie' AND media_id=m.idMovie AND type='poster' AND url<>'')");
  }
  auto index = XFILE::CConsoleDirectory().OpenWallIndex(false);
  const int games = index ? index->Count({},false) : -1;
  const bool recent = coverage.profile == ProfilePath() && coverage.games == games &&
      KeQueryInterruptTime() - coverage.ticks < 15 * 60 * ticksPerSecond;
  auto preview = Activity("game_previews",games,recent ? coverage.missing : -1,"Find local gameplay clips for game tiles");
  preview["evidence"] = recent ? "local audit within 15 minutes" : "preview coverage requires an audit";
  auto movie = Activity("movie_posters",movies,posters,"Show posters on the Watch wall");
  movie["evidence"] = "indexed movie poster assignments";
  movie["folder_workflow"] = "For an unindexed folder choose Watch > Find movie artwork on TV";
  auto album = Activity("album_art",albums,covers,"Show covers in Listen");
  album["evidence"] = "indexed album thumbnail assignments";
  auto tv = Activity("tv_art",shows,gaps,"Fill TV and season posters and missing synopses");
  tv["evidence"] = "Shows missing a poster, season poster, series or numbered episode synopsis";
  if (ScanBusy(false))
  {
    tv["state"]="running";
    movie["state"]="running";
  }
  if (ScanBusy(true)) album["state"]="running";
  return {{"activities",Json::array({album,movie,preview,tv,ScanActivity(false),ScanActivity(true)})}};
}

void RefreshScans()
{
  for (auto& j : jobs)
    if (j.state == "running" && j.profile == ProfilePath() && !ScanBusy(j.activity == "scan_music"))
      j.state = "scan_ended";
}

Json JobState(const SetupJob& j)
{
  return {{"job_id",j.id},{"activity",j.activity},{"state",j.state},{"outcome",j.outcome},{"offset",j.offset}};
}

Json Setup(const Json& args)
{
  RefreshScans();
  const auto action = args.at("action").get<std::string>();
  if (action == "assess") return Assess();
  if (action == "status")
  {
    for (const auto& j : jobs)
      if (j.profile == ProfilePath() && j.id == args.at("job_id")) return JobState(j);
    throw -32602;
  }
  if (action != "start") throw -32602;
  const auto activity = args.at("activity").get<std::string>();
  const int offset = args.value("offset",0);
  if (offset<0 || offset>INT_MAX-48 || (offset && activity!="game_previews")) throw -32602;
  const auto key = args.at("request_id").get<std::string>();
  if (key.empty() || key.size() > 128) throw -32602;
  for (const auto& j : jobs)
    if (j.profile == ProfilePath())
    {
      if (j.request == key && (j.activity != activity || j.offset != offset)) throw -32602;
      if (j.activity == activity && j.offset == offset && (j.request == key || j.state == "queued" || j.state == "waiting_on_tv"))
        return JobState(j);
    }
  const auto assessment = Assess();
  for (const auto& a : assessment.at("activities"))
    if (a["activity"] == activity)
    {
      if (a["state"] != "available" && !(activity == "game_previews" && a["state"] == "unknown"))
        return {{"state","skipped"},{"assessment",a}};
      if (CServiceBroker::GetGUI()->GetWindowManager().HasModalDialog(false))
        throw std::runtime_error("Close the current TV dialog before starting a job");
      if (std::any_of(jobs.begin(),jobs.end(),[](const auto& j){return j.state=="queued" || j.state=="waiting_on_tv";}))
        throw std::runtime_error("Another setup job is using the TV");
      static unsigned serial = 0;
      if (jobs.size() == 64) jobs.pop_front();
      jobs.push_back({std::to_string(kodiStartTicks)+"-"+std::to_string(++serial),ProfilePath(),activity,key,"queued",nullptr,offset});
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_EXECUTE_BUILT_IN,-1,-1,nullptr,"Xbox.RunSetupJob("+jobs.back().id+")");
      return JobState(jobs.back());
    }
  throw -32602;
}
