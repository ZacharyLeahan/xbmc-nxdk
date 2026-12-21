/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "GUILargeTextureManager.h"

#include "ServiceBroker.h"
#include "TextureCache.h"
#ifdef KODI_XODK_APPLICATION
#include "messaging/ApplicationMessenger.h"
#include "peripherals/Peripherals.h"
#include "guilib/GUIWindowManager.h"
#include "programs/GUIWindowPrograms.h"
#endif
#include "URL.h"
#include "commons/ilog.h"
#include "guilib/GUIComponent.h"
#include "guilib/Texture.h"
#include "utils/JobManager.h"
#include "platform/xbox/XboxMemoryBudget.h"
#include "utils/StringUtils.h"
#include "utils/TimeUtils.h"
#include "utils/URIUtils.h"
#include "utils/log.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <exception>
#include <mutex>

namespace
{
enum class GamePoster { None, Small, Full, Wall, CompactWall, DenseWall, LargeWall, LargeRegularWall };

bool IsWall(GamePoster poster)
{
  return poster == GamePoster::Wall || poster == GamePoster::CompactWall ||
         poster == GamePoster::DenseWall || poster == GamePoster::LargeWall ||
         poster == GamePoster::LargeRegularWall;
}

GamePoster XboxPosterType(const std::string& path)
{
  if (StringUtils::StartsWith(path, "image://largegamewall@")) return GamePoster::LargeWall;
  if (StringUtils::StartsWith(path, "image://largeregulargamewall@")) return GamePoster::LargeRegularWall;
  if (StringUtils::StartsWith(path, "image://densegamewall@")) return GamePoster::DenseWall;
  if (StringUtils::StartsWith(path, "image://compactgamewall@")) return GamePoster::CompactWall;
  if (StringUtils::StartsWith(path, "image://gamewall@")) return GamePoster::Wall;
  if (!URIUtils::IsDOSPath(path)) return GamePoster::None;
  const auto dir = URIUtils::GetDirectory(path);
  if (URIUtils::HasExtension(path, ".tbn") && StringUtils::EqualsNoCase(URIUtils::GetFileName(path), "default.tbn"))
    return GamePoster::Small;
  if (StringUtils::EndsWithNoCase(dir, "\\nes-wall\\")) return GamePoster::Small;
  if (!URIUtils::HasExtension(path, ".jpg|.jpeg|.png")) return GamePoster::None;
  if (StringUtils::EndsWithNoCase(URIUtils::GetParentPath(dir), "\\emulator-covers\\") ||
      StringUtils::EndsWithNoCase(dir, "\\marquees\\") ||
      StringUtils::EndsWithNoCase(dir, "\\nes-covers\\") ||
      StringUtils::EndsWithNoCase(dir, "\\Media\\Cbagys3DArt\\") ||
      StringUtils::EndsWithNoCase(dir, "\\matched-covers\\") ||
      StringUtils::EndsWithNoCase(dir, "\\boxart\\"))
    return GamePoster::Full;
  if (!StringUtils::EndsWithNoCase(dir, "\\_resources\\artwork\\")) return GamePoster::None;
  auto stem = URIUtils::GetFileName(path);
  URIUtils::RemoveExtension(stem);
  if (StringUtils::EqualsNoCase(stem, "poster"))
    return GamePoster::Full;
  if (StringUtils::EqualsNoCase(stem, "poster_small"))
    return GamePoster::Small;
  return GamePoster::None;
}
}

CImageLoader::CImageLoader(const std::string& path, const bool useCache)
  : m_path(path), m_texture(nullptr)
{
  m_use_cache = useCache;
}

CImageLoader::~CImageLoader() = default;

bool CImageLoader::DoWork()
{
  bool needsChecking = false;
  std::string loadPath;

  std::string texturePath = CServiceBroker::GetGUI()->GetTextureManager().GetTexturePath(m_path);
  if (texturePath.empty())
    return false;

  // Xbox installations can supply a ready-to-display thumbnail alongside
  // their original poster. Loading it locally avoids re-encoding an entire
  // visible wall and writing duplicate thumbnails and database rows.
  const auto poster = XboxPosterType(texturePath);
  const bool smallGamePoster = poster == GamePoster::Small;
  const bool fullGamePoster = poster == GamePoster::Full;
  const bool nativeIcon = URIUtils::IsDOSPath(texturePath) && URIUtils::HasExtension(texturePath, ".xbe|.xbx");
  const bool wall = IsWall(poster);
  if (wall)
    loadPath = CURL(texturePath).GetHostName();
  else if (m_use_cache && !smallGamePoster && !fullGamePoster && !nativeIcon)
    loadPath = CServiceBroker::GetTextureCache()->CheckCachedImage(texturePath, needsChecking);
  else
    loadPath = texturePath;

  if (!loadPath.empty())
  {
    // direct route - load the image
    auto start = std::chrono::steady_clock::now();
    unsigned int width = CServiceBroker::GetWinSystem()->GetGfxContext().GetWidth();
    unsigned int height = CServiceBroker::GetWinSystem()->GetGfxContext().GetHeight();
    if (wall)
    {
      // Estuary's fitted artwork rectangles in output pixels. libjpeg stops
      // at the first scale that fills either axis. Keep each tier under a
      // distinct cache key so a resize never stretches a previous decode.
      unsigned int w = 218, h = 166; // Medium and Recently played
      // Mixed walls can contain standalone N64 PNGs as well. At 475 x 335
      // a 124px request keeps 238 x 168 pixels, which pads to 256 x 256.
      // A 96px request keeps 119 x 84, enough for the small 720p tile.
      const bool smallN64 = poster == GamePoster::CompactWall &&
          StringUtils::EndsWithNoCase(URIUtils::GetDirectory(loadPath), "\\Media\\Cbagys3DArt\\");
      if (poster == GamePoster::CompactWall && !smallN64)
      {
        w = 124;
        h = 106;
      }
      else if (poster == GamePoster::DenseWall || smallN64)
      {
        // A 283 x 207 SNES JPEG decodes to 107 x 78 at 3/8, covering
        // the 14-column cell without crossing the 128-pixel texture edge.
        w = 96;
        h = 76;
      }
      else if (poster == GamePoster::LargeWall)
      {
        // The native 200 x 283 posters are close to the 720p tile size.
        // Keep all their detail instead of scaling twice for the large grid.
        w = 200;
        h = 283;
      }
      else if (poster == GamePoster::LargeRegularWall)
      {
        w = 292;
        h = 283;
      }
      width = std::max(1u, (w * width + 1279) / 1280);
      height = std::max(1u, (h * height + 719) / 720);
    }
    else if (fullGamePoster)
    {
      width = 256;
      height = 384;
    }
    if (smallGamePoster || fullGamePoster || wall)
    {
      KODI::MEMORY::MemoryStatus memory{};
      KODI::MEMORY::GetMemoryStatus(&memory);
      if (memory.totalPhys && KODI::MEMORY::TitleMemoryBudget(memory) <= 64 * 1024 * 1024)
      {
        // A wall holds several rows in memory. libjpeg rounds its decode up
        // to a supported scale, and the Xbox renderer pads to powers of two.
        // Leave room for the Home widget to come back while the wall's
        // textures and the selected game's decoder are being released.
        // For 64 x 91 Xbox posters libjpeg rounds 48 x 64 up to 48 x 69,
        // costing a 64 x 128 texture. Five eighths fits one 64 x 64 texture.
        const bool compact = poster == GamePoster::CompactWall || poster == GamePoster::DenseWall;
        width = compact ? 40 : 48;
        height = compact ? 56 : 64;
      }
    }
    m_texture = CTexture::LoadFromFile(loadPath, width, height);

    auto end = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

    if (duration.count() > 100)
      CLog::Log(LOGDEBUG, "{} - took {} ms to load {}", __FUNCTION__, duration.count(), loadPath);

    if (m_texture)
    {
      if (needsChecking)
        CServiceBroker::GetTextureCache()->BackgroundCacheImage(texturePath);

      return true;
    }

    // Fallthrough on failure:
    CLog::Log(LOGERROR, "{} - Direct texture file loading failed for {}", __FUNCTION__, loadPath);
  }

  if (!m_use_cache || poster != GamePoster::None)
    return false; // We're done

  // not in our texture cache or it failed to load from it, so try and load directly and then cache the result
  CServiceBroker::GetTextureCache()->CacheImage(texturePath, &m_texture);
  return (m_texture != NULL);
}

CGUILargeTextureManager::CLargeTexture::CLargeTexture(const std::string &path):
  m_path(path)
{
  m_refCount = 1;
  m_timeToDelete = 0;
}

CGUILargeTextureManager::CLargeTexture::~CLargeTexture()
{
  assert(m_refCount == 0);
  m_texture.Free();
}

void CGUILargeTextureManager::CLargeTexture::AddRef()
{
  m_refCount++;
}

bool CGUILargeTextureManager::CLargeTexture::DecrRef(bool deleteImmediately)
{
  assert(m_refCount);
  m_refCount--;
  if (m_refCount == 0)
  {
    if (deleteImmediately)
      delete this;
    else
    {
      // A photo wall tile has a separate key from the full preview. Give
      // it time to survive a short Filmstrip/List round trip on expanded RAM.
      unsigned int lifetime = TIME_TO_DELETE;
#ifdef KODI_XODK_APPLICATION
      if (m_texture.size() && StringUtils::StartsWith(m_path, "image://") &&
          m_path.find("width=192&height=192") != std::string::npos)
      {
        KODI::MEMORY::MemoryStatus memory{};
        KODI::MEMORY::GetMemoryStatus(&memory);
        if (KODI::MEMORY::TitleMemoryBudget(memory) > 64 * 1024 * 1024 &&
            memory.availPhys >= 9 * 1024 * 1024)
          lifetime = 8000;
      }
#endif
      m_timeToDelete = CTimeUtils::GetFrameTime() + lifetime;
    }
    return true;
  }
  return false;
}

bool CGUILargeTextureManager::CLargeTexture::DeleteIfRequired(bool deleteImmediately)
{
  if (m_refCount == 0 && (deleteImmediately || m_timeToDelete < CTimeUtils::GetFrameTime()))
  {
    delete this;
    return true;
  }
  return false;
}

void CGUILargeTextureManager::CLargeTexture::SetTexture(std::unique_ptr<CTexture> texture)
{
  assert(!m_texture.size());
  if (texture)
  {
    const auto width = texture->GetWidth();
    const auto height = texture->GetHeight();
    m_texture.Set(std::move(texture), width, height);
  }
}

CGUILargeTextureManager::CGUILargeTextureManager() = default;

CGUILargeTextureManager::~CGUILargeTextureManager() = default;

void CGUILargeTextureManager::CleanupUnusedImages(bool immediately)
{
  std::unique_lock<CCriticalSection> lock(m_listSection);
  if (!immediately && !m_allocated.empty())
  {
    KODI::MEMORY::MemoryStatus memory{};
    KODI::MEMORY::GetMemoryStatus(&memory);
    immediately = memory.availPhys < 6 * 1024 * 1024;
  }
  // check for items to remove from allocated list, and remove
  listIterator it = m_allocated.begin();
  while (it != m_allocated.end())
  {
    CLargeTexture *image = *it;
    if (image->DeleteIfRequired(immediately))
      it = m_allocated.erase(it);
    else
      ++it;
  }
}

bool CGUILargeTextureManager::PrefetchWallCover(const std::string& path)
{
  if (!IsWall(XboxPosterType(path)))
    return false;
  std::unique_lock<CCriticalSection> lock(m_listSection);
  for (auto* image : m_allocated)
  {
    if (image->GetPath() == path)
    {
      image->AddRef();
      return true;
    }
  }
  // Reuse an already rendered larger version of the same local poster.
  // Texture arrays hold shared references to the GPU textures. Never promote
  // a Small texture into a larger slot, or publish a second queued request.
  const bool compact = XboxPosterType(path) == GamePoster::CompactWall;
  if (compact || XboxPosterType(path) == GamePoster::Wall)
  {
    const std::string suffix = path.substr(path.find('@'));
    const auto medium = "image://gamewall" + suffix;
    const auto large = "image://largegamewall" + suffix;
    for (auto* image : m_allocated)
    {
      if (((!compact || image->GetPath() != medium) && image->GetPath() != large) ||
          image->GetTexture().size() != 1)
        continue;
      if (std::any_of(m_queued.begin(), m_queued.end(),
                      [&](const auto& job) { return job.second->GetPath() == path; }))
        break;
      auto* alias = new CLargeTexture(path);
      alias->ShareTexture(*image);
      m_allocated.push_back(alias);
      return true;
    }
  }
  // Bound speculative work behind real requests. QueueImage coalesces
  // duplicate paths and the normal visible path can promote a pending job.
  // A full-size poster can cost 512 KiB. Keep outstanding allocations
  // within the headroom reserved by the caller.
  if (m_queued.size() >= (XboxPosterType(path) == GamePoster::LargeWall ? 5u : 14u))
    return false;
  QueueImage(path, false);
  return true;
}

// if available, increment reference count, and return the image.
// else, add to the queue list if appropriate.
bool CGUILargeTextureManager::GetImage(const std::string &path, CTextureArray &texture, bool firstRequest, const bool useCache)
{
  std::unique_lock<CCriticalSection> lock(m_listSection);
  for (listIterator it = m_allocated.begin(); it != m_allocated.end(); ++it)
  {
    CLargeTexture *image = *it;
    if (image->GetPath() == path)
    {
      if (firstRequest)
        image->AddRef();
      texture = image->GetTexture();
      return texture.size() > 0;
    }
  }

  // A page of small local box covers must be ready on the frame that reveals
  // it. The general artwork worker runs at the lowest scheduling priority.
  if (XboxPosterType(path) != GamePoster::None)
  {
#ifdef KODI_XODK_APPLICATION
    const bool gui = CServiceBroker::GetAppMessenger()->IsProcessThread();
    // The ordinary synchronous path can hold the UI for a whole size
    // change. Keep excess requests cancellable between frames.
    auto* programs = gui && IsWall(XboxPosterType(path))
                         ? CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIWindowPrograms>(WINDOW_PROGRAMS)
                         : nullptr;
    if ((programs && programs->DeferResizingCover()) ||
        (gui && CServiceBroker::GetPeripherals().IsTriggerDown()))
    {
      if (firstRequest)
        QueueImage(path, false);
      return true;
    }
    // Promote a visible request once the pad is released. There can be a
    // backlog of decodes for pages already passed on the way here.
    const auto pendingCover = [&] {
      return std::find_if(m_queued.begin(), m_queued.end(), [&](const auto& entry) {
        return entry.second->GetPath() == path;
      });
    };
    auto pending = pendingCover();
    const bool registered = pending != m_queued.end();
    if (registered)
    {
      if (firstRequest)
        pending->second->AddRef();
      if (!gui)
        return true;
    }
#else
    constexpr bool registered = false;
#endif
    if (!firstRequest && !registered)
      return true;
#ifdef KODI_XODK_APPLICATION
    // Never decode a cover on the GUI thread. One JPEG cover took 26-160 ms
    // there, mostly reading it from the hard disk, and opening All games
    // spent 250-700 ms decoding its first page before it answered the pad.
    // The loader fills the covers in while the GUI waits for the next frame.
    if (gui)
    {
      if (!registered)
        QueueImage(path, false);
      return true;
    }
#endif
    lock.unlock();
    CImageLoader loader(path, false);
    loader.DoWork();
    lock.lock();
    for (auto* cached : m_allocated)
    {
      if (cached->GetPath() == path)
      {
        if (!registered)
          cached->AddRef();
        texture = cached->GetTexture();
        return texture.size() > 0;
      }
    }
#ifdef KODI_XODK_APPLICATION
    pending = pendingCover();
    if (pending != m_queued.end())
    {
      // Keep existing references, including a request queued during decode.
      auto* cover = pending->second;
      if (!registered)
        cover->AddRef();
      cover->SetTexture(std::move(loader.m_texture));
      texture = cover->GetTexture();
      const auto id = pending->first;
      m_allocated.push_back(cover);
      m_queued.erase(pending);
      lock.unlock();
      CServiceBroker::GetJobManager()->CancelJob(id);
      return texture.size() > 0;
    }
#endif
    auto* cover = new CLargeTexture(path);
    cover->SetTexture(std::move(loader.m_texture));
    m_allocated.push_back(cover);
    texture = cover->GetTexture();
    return texture.size() > 0;
  }

  if (firstRequest)
    QueueImage(path, useCache);

  return true;
}

void CGUILargeTextureManager::ReleaseImage(const std::string &path, bool immediately)
{
  std::unique_lock<CCriticalSection> lock(m_listSection);
  for (listIterator it = m_allocated.begin(); it != m_allocated.end(); ++it)
  {
    CLargeTexture *image = *it;
    if (image->GetPath() == path)
    {
      const auto poster = XboxPosterType(path);
      immediately |= IsWall(poster);
      if (image->DecrRef(immediately) && immediately)
        m_allocated.erase(it);
      return;
    }
  }
  for (queueIterator it = m_queued.begin(); it != m_queued.end(); ++it)
  {
    unsigned int id = it->first;
    CLargeTexture *image = it->second;
    if (image->GetPath() == path && image->DecrRef(true))
    {
      // cancel this job
      CServiceBroker::GetJobManager()->CancelJob(id);
      m_queued.erase(it);
      return;
    }
  }
}

// queue the image, and start the background loader if necessary
void CGUILargeTextureManager::QueueImage(const std::string &path, bool useCache)
{
  if (path.empty())
    return;

  std::unique_lock<CCriticalSection> lock(m_listSection);
  for (queueIterator it = m_queued.begin(); it != m_queued.end(); ++it)
  {
    CLargeTexture *image = it->second;
    if (image->GetPath() == path)
    {
      image->AddRef();
      return; // already queued
    }
  }

  // queue the item
  CLargeTexture *image = new CLargeTexture(path);
  // Let the visible grid run ahead of speculative alternate-size decodes.
  // Keep remote URLs and non-library artwork at the normal priority.
  const bool localTile = useCache && (URIUtils::IsDOSPath(path) ||
      (StringUtils::StartsWith(path, "image://") && URIUtils::IsDOSPath(CURL(path).GetHostName())));
  const auto priority = localTile ? CJob::PRIORITY_HIGH : CJob::PRIORITY_NORMAL;
  unsigned int jobID = CServiceBroker::GetJobManager()->AddJob(new CImageLoader(path, useCache),
                                                               this, priority);
  m_queued.emplace_back(jobID, image);
}

void CGUILargeTextureManager::OnJobComplete(unsigned int jobID, bool success, CJob *job)
{
  // see if we still have this job id
  std::unique_lock<CCriticalSection> lock(m_listSection);
  for (queueIterator it = m_queued.begin(); it != m_queued.end(); ++it)
  {
    if (it->first == jobID)
    { // found our job
      CImageLoader *loader = static_cast<CImageLoader*>(job);
      CLargeTexture *image = it->second;
      image->SetTexture(std::move(loader->m_texture));
      loader->m_texture = NULL; // we want to keep the texture, and jobs are auto-deleted.
      m_queued.erase(it);
      m_allocated.push_back(image);
      return;
    }
  }
}
