/*
 *  Copyright (C) 2005-2020 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "GUIWindowPictures.h"

#include "Autorun.h"
#include "GUIUserMessages.h"
#include "TextureDatabase.h"
#ifdef KODI_XODK_APPLICATION
#include "GUILargeTextureManager.h"
#include "utils/JobManager.h"
#include <atomic>
#include <map>
#include "platform/xbox/XboxMemoryBudget.h"
#endif
#include "filesystem/Directory.h"
#include "input/actions/Action.h"
#include "input/keyboard/KeyIDs.h"
#include "pictures/PictureInfoTag.h"
#include "settings/AdvancedSettings.h"
#include <algorithm>
#include <set>
#include "FileItem.h"
#include "GUIDialogPictureInfo.h"
#include "GUIPassword.h"
#include "GUIWindowSlideShow.h"
#include "PictureInfoLoader.h"
#include "ServiceBroker.h"
#include "URL.h"
#include "Util.h"
#include "addons/gui/GUIDialogAddonInfo.h"
#include "application/Application.h"
#include "application/ApplicationComponents.h"
#include "application/ApplicationPlayer.h"
#include "dialogs/GUIDialogMediaSource.h"
#include "dialogs/GUIDialogProgress.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "input/actions/ActionIDs.h"
#include "media/MediaLockState.h"
#include "messaging/helpers/DialogOKHelper.h"
#include "pictures/SlideShowDelegator.h"
#include "playlists/PlayList.h"
#include "playlists/PlayListFactory.h"
#include "settings/MediaSourceSettings.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/SortUtils.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include "utils/Variant.h"
#include "utils/XTimeUtils.h"
#include "utils/log.h"
#include "view/GUIViewState.h"

#define CONTROL_BTNSORTASC          4
#define CONTROL_LABELFILES         12

using namespace XFILE;
using namespace KODI::MESSAGING;

using namespace std::chrono_literals;

#define CONTROL_BTNSLIDESHOW   6
#define CONTROL_BTNSLIDESHOW_RECURSIVE   7
#define CONTROL_SHUFFLE      9

namespace
{
constexpr auto TIMELINE = "special://profile/phototimeline/";

std::string TileKey(const CFileItem& photo)
{
  return CTextureUtils::GetWrappedImageURL(photo.GetPath(), "", "width=192&height=192");
}

#ifdef KODI_XODK_APPLICATION
// The EXIF loader can take several hundred milliseconds even on a cache hit.
// Overlap it with tile loading. Only use paths from the current unlocked scan.
// The real timeline still sorts by EXIF and can discard a bad prediction.
class TimelineWarmup
{
public:
  explicit TimelineWarmup(const CFileItemList& items)
  {
    if (!items.IsPath(TIMELINE) || !items.Size())
      return;
    KODI::MEMORY::MemoryStatus memory{};
    KODI::MEMORY::GetMemoryStatus(&memory);
    constexpr unsigned MiB = 1024 * 1024;
    if (KODI::MEMORY::TitleMemoryBudget(memory) <= 64 * MiB || memory.availPhys < 9 * MiB)
      return;
    // Leave space for the visible page and full-size preview. A 192px
    // tile may occupy a padded 256x256 RGBA texture.
    const auto budget = (memory.availPhys - 8 * MiB) / (256 * 256 * 4);
    const auto count = std::min<size_t>(42, items.Size());
    std::vector<CFileItemPtr> recent(count);
    std::partial_sort_copy(items.begin(), items.end(), recent.begin(), recent.end(),
                           [](const auto& a, const auto& b) { return a->m_dateTime > b->m_dateTime; });
    auto& textures = CServiceBroker::GetGUI()->GetLargeTextureManager();
    size_t pending = 0;
    for (const auto& item : recent)
    {
      auto key = TileKey(*item);
      CTextureArray image;
      // A resident tile costs no additional texture memory on re-entry.
      if (pending >= budget)
      {
        textures.GetImage(key, image, false);
        if (!image.size())
          continue;
      }
      textures.GetImage(key, image, true);
      if (image.size() == 0)
        ++pending;
      m_keys.emplace_back(std::move(key));
    }
  }

  ~TimelineWarmup()
  {
    for (const auto& key : m_keys)
      CServiceBroker::GetGUI()->GetLargeTextureManager().ReleaseImage(key);
  }
private:
  std::vector<std::string> m_keys;
};
#endif

std::vector<std::string> PhotoRoots()
{
  std::vector<std::string> roots;
  if (const auto* sources = CMediaSourceSettings::GetInstance().GetSources("pictures"))
  {
    for (const auto& source : *sources)
    {
      if (source.m_iHasLock == LOCK_STATE_LOCKED)
        continue;
      if (source.vecPaths.empty())
        roots.push_back(source.strPath);
      else
        roots.insert(roots.end(), source.vecPaths.begin(), source.vecPaths.end());
    }
  }
  return roots;
}

void ScanPhotos(CFileItemList& items, const std::vector<std::string>& roots,
                const std::vector<std::string>& exclude, int limit = 0)
{
  std::set<std::string> seen;
  for (const auto& root : roots)
  {
    if (!URIUtils::IsDOSPath(root))
      continue;
    CDirectory::EnumerateDirectory(root, [&](const CFileItemPtr& item) {
      if ((!limit || items.Size() < limit) && item->IsPicture() &&
          !StringUtils::EqualsNoCase(item->GetLabel(), "folder.jpg") &&
          !CUtil::ExcludeFileOrFolder(item->GetPath(), exclude) &&
          seen.insert(StringUtils::ToLower(item->GetPath())).second)
      {
        item->SetProperty("ParentPath", TIMELINE);
        items.Add(item);
      }
    }, [&](const CFileItemPtr& folder) {
      return (!limit || items.Size() < limit) && !folder->IsParentFolder() &&
             !CUtil::ExcludeFileOrFolder(folder->GetPath(), exclude);
    }, true, "", DIR_FLAG_NO_FILE_DIRS | DIR_FLAG_BYPASS_CACHE);
  }
}

void GroupPhotos(CFileItemList& items)
{
  if (!items.IsPath(TIMELINE))
    return;

  struct Photo
  {
    CFileItemPtr item;
    CDateTime taken;
  };
  std::vector<Photo> photos;
  for (const auto& item : items)
  {
    const auto& taken = item->GetPictureInfoTag()->GetDateTimeTaken();
    photos.push_back({item, taken.IsValid() ? taken : item->m_dateTime});
  }
  std::sort(photos.begin(), photos.end(), [](const Photo& a, const Photo& b) {
    if (a.taken.IsValid() != b.taken.IsValid())
      return a.taken.IsValid();
    return a.taken == b.taken ? a.item->GetPath() > b.item->GetPath() : a.taken > b.taken;
  });
  items.ClearItems();
  std::string previous;
  for (auto& photo : photos)
  {
    const auto month = photo.taken.IsValid()
        ? photo.taken.GetAsLocalizedDate(std::string("MMMM YYYY")) : "Undated";
    // Wall tiles have a separate cache key so the filmstrip stays sharp.
    photo.item->SetProperty("photo.tile", TileKey(*photo.item));
    // Keep List at the original thumb resolution. Let the visible preview
    // request it on demand instead of racing Wall for every full thumbnail.
    if (!photo.item->HasArt("thumb"))
      photo.item->SetArt("thumb", CTextureUtils::GetWrappedThumbURL(photo.item->GetPath()));
    photo.item->SetProperty("photo.month", month);
    if (previous != month)
      photo.item->SetProperty("photo.boundary", month);
    previous = month;
    items.Add(photo.item);
  }
}
} // namespace

#ifdef KODI_XODK_APPLICATION
struct CGUIWindowPictures::Prediction
{
  CFileItemList files;
  std::atomic<bool> scanned{false};
  std::atomic<bool> ready{false};
  std::map<std::string, CPictureInfoTag> tags;
};

// Hold texture references exclusively on the GUI thread. The metadata
// job may still be reading a JPEG when the window is destroyed.
struct CGUIWindowPictures::PreparedTiles : TimelineWarmup
{
  using TimelineWarmup::TimelineWarmup;
};

void CGUIWindowPictures::PrimeTimeline(bool nearby, bool available)
{
  // Give the first small library scan a head start at Home. Do not keep
  // re-reading the library as the user moves past other menu entries.
  if (!nearby)
    m_tiles.reset();
  if (!available)
  {
    m_prediction.reset();
    return;
  }
  if (m_prediction)
  {
    if (nearby && m_prediction->scanned && !m_tiles)
    {
      m_tiles = std::make_unique<PreparedTiles>(m_prediction->files);
      Initialize();
    }
    return;
  }
  if (!nearby && m_homeScanStarted)
    return;
  KODI::MEMORY::MemoryStatus ram{};
  KODI::MEMORY::GetMemoryStatus(&ram);
  constexpr unsigned MiB = 1024 * 1024;
  if (KODI::MEMORY::TitleMemoryBudget(ram) <= 64 * MiB || ram.availPhys < (nearby ? 9 : 12) * MiB)
    return;
  m_homeScanStarted = true;
  m_prediction = std::make_shared<Prediction>();
  const auto settings = CServiceBroker::GetSettingsComponent();
  const bool useTags = settings->GetSettings()->GetBool(CSettings::SETTING_PICTURES_USETAGS);
  CServiceBroker::GetJobManager()->Submit(
      [weak = std::weak_ptr<Prediction>(m_prediction), roots = PhotoRoots(), useTags,
       exclude = settings->GetAdvancedSettings()->m_pictureExcludeFromListingRegExps] {
        auto prediction = weak.lock();
        if (!prediction)
          return;
        auto& files = prediction->files;
        ScanPhotos(files, roots, exclude, 128);
        files.SetPath(TIMELINE);
        files.SetFastLookup(true);
        prediction->scanned = true;
        // Keep the published file list immutable while the GUI requests
        // tiles. Never touch GUI objects on this worker.
        if (useTags && files.Size() < 128)
        {
          CFileItemList cached;
          cached.SetPath(TIMELINE);
          cached.Load();
          cached.SetFastLookup(true);
          for (const auto& item : files)
          {
            if (prediction.use_count() == 1)
              return;
            const auto& path = item->GetPath();
            const auto old = cached[path];
            if (old && old->HasPictureInfoTag() && old->m_dateTime == item->m_dateTime &&
                old->m_dwSize == item->m_dwSize)
              prediction->tags.emplace(path, *old->GetPictureInfoTag());
            else
              prediction->tags[path].Load(path);
          }
        }
        prediction->ready = true;
      }, CJob::PRIORITY_NORMAL);
}
#endif

bool CGUIWindowPictures::OnAction(const CAction& action)
{
  const int view = m_viewControl.GetCurrentControl();
  if (m_vecItems->IsPath(TIMELINE) && GetFocusedControlID() == view &&
      action.GetButtonCode() == KEY_BUTTON_Y)
  {
    if (!action.GetHoldTime())
    {
      CGUIMessage change(GUI_MSG_CHANGE_VIEW_MODE, GetID(), 0,
                         view == 563 ? 53 : view == 53 ? 50 : 563);
      OnMessage(change);
    }
    return true;
  }
  return CGUIMediaWindow::OnAction(action);
}

CGUIWindowPictures::CGUIWindowPictures(void)
    : CGUIMediaWindow(WINDOW_PICTURES, "MyPics.xml")
{
  m_thumbLoader.SetObserver(this);
  m_slideShowStarted = false;
  m_dlgProgress = NULL;
}

void CGUIWindowPictures::OnInitWindow()
{
  CGUIMediaWindow::OnInitWindow();
  if (m_slideShowStarted)
  {
    CSlideShowDelegator& slideShow = CServiceBroker::GetSlideShowDelegator();
    std::string path;
    if (slideShow.GetCurrentSlide())
      path = URIUtils::GetDirectory(slideShow.GetCurrentSlide()->GetPath());
    if (m_vecItems->IsPath(path) || m_vecItems->IsPath(TIMELINE))
    {
      if (slideShow.GetCurrentSlide())
        m_viewControl.SetSelectedItem(slideShow.GetCurrentSlide()->GetPath());
      SaveSelectedItemInHistory();
    }
    m_slideShowStarted = false;
  }
}

CGUIWindowPictures::~CGUIWindowPictures(void) = default;

bool CGUIWindowPictures::OnMessage(CGUIMessage& message)
{
  switch ( message.GetMessage() )
  {
  case GUI_MSG_WINDOW_DEINIT:
    {
      if (m_thumbLoader.IsLoading())
        m_thumbLoader.StopThread();

    }
    break;

  case GUI_MSG_WINDOW_INIT:
    {
      // is this the first time accessing this window?
      if (m_vecItems->GetPath() == "?" && message.GetStringParam().empty())
        message.SetStringParam(CMediaSourceSettings::GetInstance().GetDefaultSource("pictures"));

      m_dlgProgress = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogProgress>(WINDOW_DIALOG_PROGRESS);
    }
    break;

  case GUI_MSG_CLICKED:
    {
      int iControl = message.GetSenderId();
      if (iControl == CONTROL_BTNSLIDESHOW) // Slide Show
      {
        OnSlideShow();
      }
      else if (iControl == CONTROL_BTNSLIDESHOW_RECURSIVE) // Recursive Slide Show
      {
        OnSlideShowRecursive();
      }
      else if (iControl == CONTROL_SHUFFLE)
      {
        const std::shared_ptr<CSettings> settings = CServiceBroker::GetSettingsComponent()->GetSettings();
        settings->ToggleBool(CSettings::SETTING_SLIDESHOW_SHUFFLE);
        settings->Save();
      }
      else if (m_viewControl.HasControl(iControl))  // list/thumb control
      {
        int iItem = m_viewControl.GetSelectedItem();
        int iAction = message.GetParam1();

        // iItem is checked for validity inside these routines
        if (iAction == ACTION_DELETE_ITEM)
        {
          // is delete allowed?
          if (CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool(CSettings::SETTING_FILELISTS_ALLOWFILEDELETION))
            OnDeleteItem(iItem);
          else
            return false;
        }
        else if (iAction == ACTION_PLAYER_PLAY)
        {
          ShowPicture(iItem, true);
          return true;
        }
        else if (iAction == ACTION_SHOW_INFO)
        {
          OnItemInfo(iItem);
          return true;
        }
      }
    }
    break;
  }
  return CGUIMediaWindow::OnMessage(message);
}

void CGUIWindowPictures::UpdateButtons()
{
  CGUIMediaWindow::UpdateButtons();

  // Update the shuffle button
  SET_CONTROL_SELECTED(GetID(), CONTROL_SHUFFLE, CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool(CSettings::SETTING_SLIDESHOW_SHUFFLE));

  // check we can slideshow or recursive slideshow
  int nFolders = m_vecItems->GetFolderCount();
  if (nFolders == m_vecItems->Size() ||
      m_vecItems->GetPath() == "addons://sources/image/")
  {
    CONTROL_DISABLE(CONTROL_BTNSLIDESHOW);
  }
  else
  {
    CONTROL_ENABLE(CONTROL_BTNSLIDESHOW);
  }
  if (m_guiState.get() && !m_guiState->HideParentDirItems())
    nFolders--;
  if (m_vecItems->Size() == 0 || nFolders == 0 ||
      m_vecItems->GetPath() == "addons://sources/image/")
  {
    CONTROL_DISABLE(CONTROL_BTNSLIDESHOW_RECURSIVE);
  }
  else
  {
    CONTROL_ENABLE(CONTROL_BTNSLIDESHOW_RECURSIVE);
  }
}

void CGUIWindowPictures::OnPrepareFileItems(CFileItemList& items)
{
  CGUIMediaWindow::OnPrepareFileItems(items);

  for (int i=0;i<items.Size();++i )
    if (StringUtils::EqualsNoCase(items[i]->GetLabel(), "folder.jpg"))
      items.Remove(i);

  if (items.GetFolderCount() == items.Size() || !CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool(CSettings::SETTING_PICTURES_USETAGS))
  {
#ifdef KODI_XODK_APPLICATION
    PrimeTimeline(false);
#endif
    GroupPhotos(items);
    return;
  }

#ifdef KODI_XODK_APPLICATION
  TimelineWarmup warmup(items);
  auto prediction = std::move(m_prediction);
  m_tiles.reset();
  if (items.IsPath(TIMELINE) && prediction)
  {
    bool complete = prediction->ready;
    if (complete)
    {
      // Only enrich items found by the current scan of unlocked sources.
      // The normal loader handles any additions or edits since focus.
      for (auto& item : items)
      {
        const auto& path = item->GetPath();
        auto old = prediction->files[path];
        auto tag = prediction->tags.find(path);
        if (!old || old->m_dateTime != item->m_dateTime || old->m_dwSize != item->m_dwSize ||
            tag == prediction->tags.end())
        {
          complete = false;
          continue;
        }
        *item->GetPictureInfoTag() = tag->second;
      }
    }
    CLog::Log(LOGNOTICE, "Photos prepared {} (ready {})", items.Size(), complete);
    if (complete)
    {
      GroupPhotos(items);
      return;
    }
  }
  prediction.reset();
#endif
  // Load capture dates before grouping across cameras.
  CPictureInfoLoader loader;
  loader.SetProgressCallback(m_dlgProgress);
  loader.Load(items);

  bool bShowProgress = !CServiceBroker::GetGUI()->GetWindowManager().HasModalDialog(true);
  bool bProgressVisible = false;

  auto start = std::chrono::steady_clock::now();

  while (loader.IsLoading() && m_dlgProgress && !m_dlgProgress->IsCanceled())
  {
    if (bShowProgress)
    { // Do we have to init a progress dialog?
      auto end = std::chrono::steady_clock::now();
      auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

      if (!bProgressVisible && duration.count() > 1500 && m_dlgProgress)
      { // tag loading takes more then 1.5 secs, show a progress dialog
        CURL url(items.GetPath());

        m_dlgProgress->SetHeading(CVariant{189});
        m_dlgProgress->SetLine(0, CVariant{505});
        m_dlgProgress->SetLine(1, CVariant{""});
        m_dlgProgress->SetLine(2, CVariant{url.GetWithoutUserDetails()});
        m_dlgProgress->Open();
        m_dlgProgress->ShowProgressBar(true);
        bProgressVisible = true;
      }

      if (bProgressVisible && m_dlgProgress)
      { // keep GUI alive
        m_dlgProgress->Progress();
      }
    } // if (bShowProgress)
    KODI::TIME::Sleep(1ms);
  } // while (loader.IsLoading())

  if (bProgressVisible && m_dlgProgress)
    m_dlgProgress->Close();
  GroupPhotos(items);
}

bool CGUIWindowPictures::Update(const std::string &strDirectory, bool updateFilterPath /* = true */)
{
  if (m_thumbLoader.IsLoading())
    m_thumbLoader.StopThread();

  if (!CGUIMediaWindow::Update(strDirectory, updateFilterPath))
    return false;

  m_vecItems->SetArt("thumb", "");
  if (m_vecItems->IsPath(TIMELINE))
    return true;
  if (CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool(CSettings::SETTING_PICTURES_GENERATETHUMBS))
    m_thumbLoader.Load(*m_vecItems);

  CPictureThumbLoader thumbLoader;
  std::string thumb = thumbLoader.GetCachedImage(*m_vecItems, "thumb");
  m_vecItems->SetArt("thumb", thumb);

  return true;
}

bool CGUIWindowPictures::OnClick(int iItem, const std::string &player)
{
  if ( iItem < 0 || iItem >= m_vecItems->Size() ) return true;
  CFileItemPtr pItem = m_vecItems->Get(iItem);

  if (pItem->IsCBZ() || pItem->IsCBR())
  {
    CURL pathToUrl;
    if (pItem->IsCBZ())
      pathToUrl = URIUtils::CreateArchivePath("zip", pItem->GetURL(), "");
    else
      pathToUrl = URIUtils::CreateArchivePath("rar", pItem->GetURL(), "");

    OnShowPictureRecursive(pathToUrl.Get());
    return true;
  }
  else if (CGUIMediaWindow::OnClick(iItem, player))
    return true;

  return false;
}

bool CGUIWindowPictures::GetDirectory(const std::string &strDirectory, CFileItemList& items)
{
  if (strDirectory == TIMELINE)
  {
    ScanPhotos(items, PhotoRoots(), CServiceBroker::GetSettingsComponent()
                                        ->GetAdvancedSettings()->m_pictureExcludeFromListingRegExps);
    if (items.Size())
    {
      items.SetPath(TIMELINE);
      items.SetLabel("Photos");
      items.SetContent("images");
      m_guiState.reset(CGUIViewState::GetViewState(GetID(), items));
      return true;
    }
    return CGUIMediaWindow::GetDirectory("sources://pictures/", items);
  }

  if (!CGUIMediaWindow::GetDirectory(strDirectory, items))
    return false;

  std::string label;
  if (items.GetLabel().empty() && m_rootDir.IsSource(items.GetPath(), CMediaSourceSettings::GetInstance().GetSources("pictures"), &label))
    items.SetLabel(label);

  if (items.GetContent().empty() && !items.IsVirtualDirectoryRoot() && !items.IsPlugin())
    items.SetContent("images");
  return true;
}

bool CGUIWindowPictures::OnPlayMedia(int iItem, const std::string &player)
{
  if (m_vecItems->Get(iItem)->IsVideo())
    return CGUIMediaWindow::OnPlayMedia(iItem);

  return ShowPicture(iItem, false);
}

bool CGUIWindowPictures::ShowPicture(int iItem, bool startSlideShow)
{
  if ( iItem < 0 || iItem >= m_vecItems->Size() ) return false;
  CFileItemPtr pItem = m_vecItems->Get(iItem);
  std::string strPicture = pItem->GetPath();

#ifdef HAS_OPTICAL_DRIVE
  if (pItem->IsDVD())
    return MEDIA_DETECT::CAutorun::PlayDiscAskResume(m_vecItems->Get(iItem)->GetPath());
#endif

  if (pItem->m_bIsShareOrDrive)
    return false;

  //! @todo this should be reactive, based on a given event app player should stop the playback
  const auto& components = CServiceBroker::GetAppComponents();
  const auto appPlayer = components.GetComponent<CApplicationPlayer>();
  if (appPlayer->IsPlayingVideo())
    g_application.StopPlaying();

  CSlideShowDelegator& slideShow = CServiceBroker::GetSlideShowDelegator();
  slideShow.Reset();
  bool bShowVideos = CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool(CSettings::SETTING_PICTURES_SHOWVIDEOS);
  for (const auto& pItem : *m_vecItems)
  {
    if (!pItem->m_bIsFolder &&
        !(URIUtils::IsRAR(pItem->GetPath()) || URIUtils::IsZIP(pItem->GetPath())) &&
        (pItem->IsPicture() || (bShowVideos && pItem->IsVideo())))
    {
      slideShow.Add(pItem.get());
    }
  }

  if (slideShow.NumSlides() == 0)
    return false;

  slideShow.Select(strPicture);

  if (startSlideShow)
    slideShow.StartSlideShow();
  else
  {
    slideShow.PlayPicture();
  }

  //! @todo this should trigger some event that should led the window manager to activate another window
  // look into using OnPlay announce!
  m_slideShowStarted = true;
  CServiceBroker::GetGUI()->GetWindowManager().ActivateWindow(WINDOW_SLIDESHOW);

  return true;
}

void CGUIWindowPictures::OnShowPictureRecursive(const std::string& strPath)
{
  // stop any video
  //! @todo this should be reactive, based on a given event app player should stop the playback
  const auto& components = CServiceBroker::GetAppComponents();
  const auto appPlayer = components.GetComponent<CApplicationPlayer>();
  if (appPlayer->IsPlayingVideo())
    g_application.StopPlaying();

  CSlideShowDelegator& slideShow = CServiceBroker::GetSlideShowDelegator();
  SortDescription sorting = m_guiState->GetSortMethod();
  slideShow.AddFromPath(strPath, true, sorting.sortBy, sorting.sortOrder, sorting.sortAttributes);
  //! @todo window manager should react to a given event and start the window itself!
  if (slideShow.NumSlides())
  {
    m_slideShowStarted = true;
    CServiceBroker::GetGUI()->GetWindowManager().ActivateWindow(WINDOW_SLIDESHOW);
  }
}

void CGUIWindowPictures::OnSlideShowRecursive(const std::string &strPicture)
{

    std::string strExtensions;
    CFileItemList items;
    CGUIViewState* viewState=CGUIViewState::GetViewState(GetID(), items);
    if (viewState)
    {
      strExtensions = viewState->GetExtensions();
      delete viewState;
    }
    m_slideShowStarted = true;

    CSlideShowDelegator& slideShow = CServiceBroker::GetSlideShowDelegator();
    SortDescription sorting = m_guiState->GetSortMethod();
    slideShow.RunSlideShow(strPicture, true,
                           CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool(
                               CSettings::SETTING_SLIDESHOW_SHUFFLE),
                           false, "", true, sorting.sortBy, sorting.sortOrder,
                           sorting.sortAttributes, strExtensions);
}

void CGUIWindowPictures::OnSlideShowRecursive()
{
  OnSlideShowRecursive(m_vecItems->GetPath());
}

void CGUIWindowPictures::OnSlideShow()
{
  OnSlideShow(m_vecItems->GetPath());
}

void CGUIWindowPictures::OnSlideShow(const std::string &strPicture)
{
  std::string strExtensions;
  CFileItemList items;
  CGUIViewState* viewState = CGUIViewState::GetViewState(GetID(), items);
  if (viewState)
  {
    strExtensions = viewState->GetExtensions();
    delete viewState;
  }
  CSlideShowDelegator& slideShow = CServiceBroker::GetSlideShowDelegator();
  m_slideShowStarted = true;
  SortDescription sorting = m_guiState->GetSortMethod();
  slideShow.RunSlideShow(strPicture, false, false, false, "", true, sorting.sortBy,
                         sorting.sortOrder, sorting.sortAttributes, strExtensions);
}

void CGUIWindowPictures::OnRegenerateThumbs()
{
  if (m_thumbLoader.IsLoading()) return;
  m_thumbLoader.SetRegenerateThumbs(true);
  m_thumbLoader.Load(*m_vecItems);
}

void CGUIWindowPictures::GetContextButtons(int itemNumber, CContextButtons &buttons)
{
  CFileItemPtr item;
  if (itemNumber >= 0 && itemNumber < m_vecItems->Size())
    item = m_vecItems->Get(itemNumber);

  if (item)
  {
    if ( m_vecItems->IsVirtualDirectoryRoot() || m_vecItems->GetPath() == "sources://pictures/" )
    {
      CGUIDialogContextMenu::GetContextButtons("pictures", item, buttons);
    }
    else
    {
      if (item)
      {
        if (!(item->m_bIsFolder || item->IsZIP() || item->IsRAR() || item->IsCBZ() || item->IsCBR() || item->IsScript()))
        {
          if (item->IsPicture())
            buttons.Add(CONTEXT_BUTTON_INFO, 13406); // picture info
          buttons.Add(CONTEXT_BUTTON_VIEW_SLIDESHOW, item->m_bIsFolder ? 13317 : 13422);      // View Slideshow
        }
        if (item->m_bIsFolder)
          buttons.Add(CONTEXT_BUTTON_RECURSIVE_SLIDESHOW, 13318);     // Recursive Slideshow

        if (!m_thumbLoader.IsLoading())
          buttons.Add(CONTEXT_BUTTON_REFRESH_THUMBS, 13315);         // Create Thumbnails
        if (CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool(CSettings::SETTING_FILELISTS_ALLOWFILEDELETION) && !item->IsReadOnly())
        {
          buttons.Add(CONTEXT_BUTTON_DELETE, 117);
          buttons.Add(CONTEXT_BUTTON_RENAME, 118);
        }
      }

      if (!item->IsPlugin() && !item->IsScript() && !m_vecItems->IsPlugin())
        buttons.Add(CONTEXT_BUTTON_SWITCH_MEDIA, 523);
    }
  }
  CGUIMediaWindow::GetContextButtons(itemNumber, buttons);
}

bool CGUIWindowPictures::OnContextButton(int itemNumber, CONTEXT_BUTTON button)
{
  CFileItemPtr item = (itemNumber >= 0 && itemNumber < m_vecItems->Size()) ? m_vecItems->Get(itemNumber) : CFileItemPtr();
  if (CGUIDialogContextMenu::OnContextButton("pictures", item, button))
  {
    Update("");
    return true;
  }
  switch (button)
  {
  case CONTEXT_BUTTON_VIEW_SLIDESHOW:
    if (item && item->m_bIsFolder)
      OnSlideShow(item->GetPath());
    else
      ShowPicture(itemNumber, true);
    return true;
  case CONTEXT_BUTTON_RECURSIVE_SLIDESHOW:
    if (item)
      OnSlideShowRecursive(item->GetPath());
    return true;
  case CONTEXT_BUTTON_INFO:
    OnItemInfo(itemNumber);
    return true;
  case CONTEXT_BUTTON_REFRESH_THUMBS:
    OnRegenerateThumbs();
    return true;
  case CONTEXT_BUTTON_DELETE:
    OnDeleteItem(itemNumber);
    return true;
  case CONTEXT_BUTTON_RENAME:
    OnRenameItem(itemNumber);
    return true;
  case CONTEXT_BUTTON_SWITCH_MEDIA:
    CGUIDialogContextMenu::SwitchMedia("pictures", m_vecItems->GetPath());
    return true;
  default:
    break;
  }
  return CGUIMediaWindow::OnContextButton(itemNumber, button);
}

bool CGUIWindowPictures::OnAddMediaSource()
{
  return CGUIDialogMediaSource::ShowAndAddMediaSource("pictures");
}

void CGUIWindowPictures::OnItemLoaded(CFileItem *pItem)
{
  CPictureThumbLoader::ProcessFoldersAndArchives(pItem);
}

void CGUIWindowPictures::LoadPlayList(const std::string& strPlayList)
{
  CLog::Log(LOGDEBUG,
            "CGUIWindowPictures::LoadPlayList()... converting playlist into slideshow: {}",
            strPlayList);
  std::unique_ptr<PLAYLIST::CPlayList> pPlayList(PLAYLIST::CPlayListFactory::Create(strPlayList));
  if (nullptr != pPlayList)
  {
    if (!pPlayList->Load(strPlayList))
    {
      HELPERS::ShowOKDialogText(CVariant{6}, CVariant{477});
      return ; //hmmm unable to load playlist?
    }
  }

  PLAYLIST::CPlayList playlist = *pPlayList;
  if (playlist.size() > 0)
  {
    //! @todo this should be reactive, based on a given event app player should stop the playback
    const auto& components = CServiceBroker::GetAppComponents();
    const auto appPlayer = components.GetComponent<CApplicationPlayer>();
    if (appPlayer->IsPlayingVideo())
      g_application.StopPlaying();

    CSlideShowDelegator& slideShow = CServiceBroker::GetSlideShowDelegator();
    // convert playlist items into slideshow items
    slideShow.Reset();
    for (int i = 0; i < playlist.size(); ++i)
    {
      CFileItemPtr pItem = playlist[i];
      //CLog::Log(LOGDEBUG,"-- playlist item: {}", pItem->GetPath());
      if (pItem->IsPicture() && !(pItem->IsZIP() || pItem->IsRAR() || pItem->IsCBZ() || pItem->IsCBR()))
      {
        slideShow.Add(pItem.get());
      }
    }

    // start slideshow if there are items
    slideShow.StartSlideShow();
    //! @todo this should be reactive based on a triggered event the window manager is the only component
    // that should be responsible to activate the slideshow window
    if (slideShow.NumSlides())
      CServiceBroker::GetGUI()->GetWindowManager().ActivateWindow(WINDOW_SLIDESHOW);
  }
}

void CGUIWindowPictures::OnItemInfo(int itemNumber)
{
  CFileItemPtr item = m_vecItems->Get(itemNumber);
  if (!item)
    return;
  if (!m_vecItems->IsPlugin() && (item->IsPlugin() || item->IsScript()))
  {
    CGUIDialogAddonInfo::ShowForItem(item);
    return;
  }
  if (item->m_bIsFolder || item->IsZIP() || item->IsRAR() || item->IsCBZ() || item->IsCBR() || !item->IsPicture())
    return;
  CGUIDialogPictureInfo *pictureInfo = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogPictureInfo>(WINDOW_DIALOG_PICTURE_INFO);
  if (pictureInfo)
  {
    pictureInfo->SetPicture(item.get());
    pictureInfo->Open();
  }
}

std::string CGUIWindowPictures::GetStartFolder(const std::string &dir)
{
  if (StringUtils::EqualsNoCase(dir, "plugins") ||
      StringUtils::EqualsNoCase(dir, "addons"))
    return "addons://sources/image/";

  SetupShares();
  VECSOURCES shares;
  m_rootDir.GetSources(shares);
  bool bIsSourceName = false;
  int iIndex = CUtil::GetMatchingSource(dir, shares, bIsSourceName);
  if (iIndex > -1)
  {
    if (iIndex < static_cast<int>(shares.size()) && shares[iIndex].m_iHasLock == LOCK_STATE_LOCKED)
    {
      CFileItem item(shares[iIndex]);
      if (!g_passwordManager.IsItemUnlocked(&item,"pictures"))
        return "";
    }
    if (bIsSourceName)
      return shares[iIndex].strPath;
    return dir;
  }
  return CGUIMediaWindow::GetStartFolder(dir);
}
