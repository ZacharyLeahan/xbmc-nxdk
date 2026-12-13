/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "MusicInfoTagLoaderFFmpeg.h"

#include "MusicInfoTag.h"
#include "utils/EmbeddedArt.h"
#include "utils/StringUtils.h"

#if defined(XODK) && defined(KODI_XBOX_FFMPEG)
#include "cores/XboxFFmpegIO.h"
#endif

using namespace MUSIC_INFO;
using namespace XFILE;

CMusicInfoTagLoaderFFmpeg::CMusicInfoTagLoaderFFmpeg(void) = default;

CMusicInfoTagLoaderFFmpeg::~CMusicInfoTagLoaderFFmpeg() = default;

bool CMusicInfoTagLoaderFFmpeg::Load(const std::string& strFileName, CMusicInfoTag& tag, EmbeddedArt *art)
{
#if defined(XODK) && defined(KODI_XBOX_FFMPEG)
  tag.SetLoaded(false);
  const bool flac = StringUtils::EndsWithNoCase(strFileName, ".flac");
  const auto* format = av_find_input_format(flac ? "flac" : "mp3");
  if (!format || (!flac && !StringUtils::EndsWithNoCase(strFileName, ".mp3")))
    return false;
  CFile file;
  if (!file.Open(strFileName))
    return false;

  constexpr int bufferSize = 4096;
  auto* buffer = static_cast<uint8_t*>(av_malloc(bufferSize));
  if (!buffer)
    return false;
  auto* ioctx = avio_alloc_context(buffer, bufferSize, 0, &file, XboxFFmpeg::Read, nullptr,
                                   XboxFFmpeg::Seek);
  if (!ioctx)
  {
    av_free(buffer);
    return false;
  }
  auto* fctx = avformat_alloc_context();
  if (fctx)
  {
    fctx->pb = ioctx;
    fctx->flags |= AVFMT_FLAG_CUSTOM_IO;
  }
  if (!fctx || avformat_open_input(&fctx, nullptr, format, nullptr) < 0)
  {
    av_freep(&ioctx->buffer);
    avio_context_free(&ioctx);
    return false;
  }

  /* ffmpeg supports the return of ID3v2 metadata but has its own naming system
     for some, but not all, of the keys. In particular the key for the conductor
     tag TPE3 is called "performer".
     See https://github.com/xbmc/FFmpeg/blob/master/libavformat/id3v2.c#L43
     Other keys are retuened using their 4 char name.
     Only single frame values are returned even for v2.4 fomart tags e.g. while
     tagged with multiple TPE1 frames "artist1", "artist2", "artist3" only
     "artist1" is returned by ffmpeg.
     Hence, like with v2.3 format tags, multiple values for artist, genre etc.
     need to be combined when tagging into a single value using a known item
     separator e.g. "artist1 / artist2 / artist3"

     Any changes to ID3v2 tag processing in CTagLoaderTagLib need to be
     repeated here
  */
  auto&& ParseTag = [&tag](AVDictionaryEntry* avtag)
                          {
                            if (StringUtils::CompareNoCase(avtag->key, "album") == 0)
                              tag.SetAlbum(avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "artist") == 0)
                              tag.SetArtist(avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "album_artist") == 0 ||
                                     StringUtils::CompareNoCase(avtag->key, "album artist") == 0)
                              tag.SetAlbumArtist(avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "MusicBrainz Album Id") == 0)
                              tag.SetMusicBrainzAlbumID(avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "MusicBrainz Release Group Id") == 0)
                              tag.SetMusicBrainzReleaseGroupID(avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "title") == 0)
                              tag.SetTitle(avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "genre") == 0)
                              tag.SetGenre(avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "part_number") == 0 ||
                                     StringUtils::CompareNoCase(avtag->key, "track") == 0)
                              tag.SetTrackNumber(
                                  static_cast<int>(strtol(avtag->value, nullptr, 10)));
                            else if (StringUtils::CompareNoCase(avtag->key, "disc") == 0)
                              tag.SetDiscNumber(
                                  static_cast<int>(strtol(avtag->value, nullptr, 10)));
                            else if (StringUtils::CompareNoCase(avtag->key, "date") == 0)
                              tag.SetReleaseDate(avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "compilation") == 0)
                              tag.SetCompilation((strtol(avtag->value, nullptr, 10) == 0) ? false : true);
                            else if (StringUtils::CompareNoCase(avtag->key, "encoded_by") == 0) {}
                            else if (StringUtils::CompareNoCase(avtag->key, "composer") == 0)
                              tag.AddArtistRole("Composer", avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "performer") == 0) // Conductor or TPE3 tag
                              tag.AddArtistRole("Conductor", avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "TEXT") == 0)
                              tag.AddArtistRole("Lyricist", avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "TPE4") == 0)
                              tag.AddArtistRole("Remixer", avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "LABEL") == 0 ||
                                     StringUtils::CompareNoCase(avtag->key, "TPUB") == 0)
                              tag.SetRecordLabel(avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "copyright") == 0 ||
                                     StringUtils::CompareNoCase(avtag->key, "TCOP") == 0) {} // Copyright message
                            else if (StringUtils::CompareNoCase(avtag->key, "TDRC") == 0)
                              tag.SetReleaseDate(avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "TDOR") == 0  ||
                                     StringUtils::CompareNoCase(avtag->key, "TORY") == 0)
                              tag.SetOriginalDate(avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key , "TDAT") == 0)
                              tag.AddReleaseDate(avtag->value, true); // MMDD part
                            else if (StringUtils::CompareNoCase(avtag->key, "TYER") == 0)
                              tag.AddReleaseDate(avtag->value); // YYYY part
                            else if (StringUtils::CompareNoCase(avtag->key, "TBPM") == 0)
                              tag.SetBPM(static_cast<int>(strtol(avtag->value, nullptr, 10)));
                            else if (StringUtils::CompareNoCase(avtag->key, "TDTG") == 0) {} // Tagging time
                            else if (StringUtils::CompareNoCase(avtag->key, "language") == 0 ||
                                     StringUtils::CompareNoCase(avtag->key, "TLAN") == 0) {} // Languages
                            else if (StringUtils::CompareNoCase(avtag->key, "mood") == 0 ||
                                     StringUtils::CompareNoCase(avtag->key, "TMOO") == 0)
                              tag.SetMood(avtag->value);
                            else if (StringUtils::CompareNoCase(avtag->key, "artist-sort") == 0 ||
                                     StringUtils::CompareNoCase(avtag->key, "TSOP") == 0) {}
                            else if (StringUtils::CompareNoCase(avtag->key, "TSO2") == 0) {}  // Album artist sort
                            else if (StringUtils::CompareNoCase(avtag->key, "TSOC") == 0) {}  // composer sort
                            else if (StringUtils::CompareNoCase(avtag->key, "TSST") == 0)
                              tag.SetDiscSubtitle(avtag->value);
                          };

  AVDictionaryEntry* avtag=nullptr;
  while ((avtag = av_dict_get(fctx->metadata, "", avtag, AV_DICT_IGNORE_SUFFIX)))
    ParseTag(avtag);

  for (unsigned int i = 0; i < fctx->nb_streams; ++i)
  {
    const auto* st = fctx->streams[i];
    if (st->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && st->duration > 0)
      tag.SetDuration(static_cast<int>(st->duration * av_q2d(st->time_base)));
    if (!(st->disposition & AV_DISPOSITION_ATTACHED_PIC))
      continue;
    const auto codec = st->codecpar->codec_id;
    const char* mime = codec == AV_CODEC_ID_MJPEG ? "image/jpeg" :
                       codec == AV_CODEC_ID_PNG ? "image/png" : nullptr;
    if (mime && st->attached_pic.size > 0 && tag.GetCoverArtInfo().m_size == 0)
    {
      tag.SetCoverArtInfo(st->attached_pic.size, mime);
      if (art)
        art->Set(st->attached_pic.data, st->attached_pic.size, mime);
    }
  }
  tag.SetURL(strFileName);
  tag.SetLoaded(!tag.GetTitle().empty() || !tag.GetAlbum().empty() || !tag.GetArtist().empty());
  avformat_close_input(&fctx);
  av_freep(&ioctx->buffer);
  avio_context_free(&ioctx);
  return tag.Loaded();
#else
  return false;
#endif
}
