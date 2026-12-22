/*
 *  Copyright (C) 2005-2020 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "guilib/GameWallControl.h"
#include "TextureDatabase.h"
#include "URL.h"
#include "platform/xbox/filesystem/GameWallIndex.h"
#include "GUIWindowPrograms.h"

#include "Autorun.h"
#include "FileItem.h"
#include "GUIPassword.h"
#include "ServiceBroker.h"
#include "Util.h"
#include "addons/gui/GUIDialogAddonInfo.h"
#include "dialogs/GUIDialogMediaSource.h"
#include "view/GUIViewState.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIBaseContainer.h"
#include "guilib/guiinfo/GUIInfoLabels.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/LocalizeStrings.h"
#include "input/actions/ActionIDs.h"
#include "media/MediaLockState.h"
#include "settings/MediaSourceSettings.h"
#include "utils/StringUtils.h"
#include <atomic>
#ifdef _XBOX
#include "GUILargeTextureManager.h"
#include "guilib/TextureManager.h"
#include "dialogs/GUIDialogSelect.h"
#include "guilib/GUIKeyboardFactory.h"
#include <set>
#include <map>
#include "filesystem/Directory.h"
#include "filesystem/MultiPathDirectory.h"
#include "messaging/helpers/DialogOKHelper.h"
#include "utils/URIUtils.h"
#include "utils/JobManager.h"
#include "guilib/GUIPanelContainer.h"
#include "platform/xbox/XboxMemoryBudget.h"
#include <windows.h>
#include "utils/log.h"
#include "platform/xbox/XBOXUtil.h"
#include "platform/xbox/filesystem/SnesLibrary.h"
#include "filesystem/File.h"
#include "utils/XBMCTinyXML.h"
#ifdef KODI_XODK_APPLICATION
#include "NativePorts.h"
#include "GUIUserMessages.h"
#include "messaging/ApplicationMessenger.h"
#include "application/ApplicationComponents.h"
#include "application/ApplicationPlayer.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "settings/SkinSettings.h"
#include "input/keyboard/KeyIDs.h"
#include "dialogs/GUIDialogYesNo.h"
#include <nlohmann/json.hpp>
#include "peripherals/Peripherals.h"
#include "programs/ConsoleLaunch.h"
#include "programs/GameTriggerScroll.h"
#include "programs/SnesResume.h"
#include "programs/XPortResume.h"
#include "programs/N64Resume.h"
#ifdef KODI_XBOX_FFMPEG
#include "application/ApplicationPowerHandling.h"
#include "programs/GamePreviewRepair.h"
#include "guilib/Texture.h"
#include "guilib/GUITexture.h"
#include "windowing/WinSystem.h"
#include "windowing/GraphicContext.h"
#include <random>
#endif
#include "input/actions/Action.h"
#include "utils/TimeUtils.h"
#include <xodk/title/title.h>
#endif
#include "platform/xbox/filesystem/XboxDirectory.h"
#include "platform/xbox/filesystem/XboxGameLibrary.h"
#endif

#define CONTROL_BTNVIEWASICONS 2
#define CONTROL_BTNSORTBY      3
#define CONTROL_BTNSORTASC     4
#define CONTROL_LABELFILES    12

CGUIWindowPrograms::CGUIWindowPrograms(void)
    : CGUIMediaWindow(WINDOW_PROGRAMS, "MyPrograms.xml")
{
#ifdef KODI_XODK_APPLICATION
  if (!KODI::GAME::SNES::Restore())
    CLog::Log(LOGERROR, "SNES9XBox autoload recovery pending");
  KODI::MEMORY::MemoryStatus memory{};
  KODI::MEMORY::GetMemoryStatus(&memory);
  if (KODI::MEMORY::TitleMemoryBudget(memory) > 64 * 1024 * 1024) SetLoadType(LOAD_ON_GUI_INIT);
#endif
  m_thumbLoader.SetObserver(this);
  m_dlgProgress = NULL;
  m_rootDir.AllowNonLocalSources(false); // no nonlocal shares for this window please
}


CGUIWindowPrograms::~CGUIWindowPrograms(void) = default;

#ifdef KODI_XODK_APPLICATION
#ifdef KODI_XBOX_FFMPEG
static CVariant WallLaunchers(const CFileItem& item);

static bool CanChooseEmulator(const CFileItem& item)
{
  return !item.m_bIsFolder && !item.HasProperty("native.rom") &&
         !item.GetProperty("snes.emulator").asString().empty() && WallLaunchers(item).size() > 0;
}
#endif

// GUI thread only. The texture manager calls this only for unresolved
// requests. A cancelled or already cached cover cannot hold the spinner open.
bool CGUIWindowPrograms::DeferResizingCover()
{
  // A cold row used to decode all fourteen files before polling again.
  // Bound promotions on scroll as well as on a full layout change.
  if (!m_resizingWall && (m_viewControl.GetCurrentControl() != 562 ||
                          GetFocusedControlID() != 562))
    return false;
  // The low-priority queue alone can starve under a running preview.
  // Promote a small batch on each frame without blocking on the full grid.
  if (++m_resizeLoads <= 5 && !CServiceBroker::GetPeripherals().IsTriggerDown())
    return false;
  m_waitingForCover = true;
  return true;
}

void CGUIWindowPrograms::ReleaseWallSizes()
{
  for (auto* range : {&m_smallRange, &m_mediumRange, &m_largeRange})
  {
    for (const auto& [index, path] : range->covers)
      CServiceBroker::GetGUI()->GetLargeTextureManager().ReleaseImage(path);
    *range = {};
  }
  m_wallFirst.reset();
}

void CGUIWindowPrograms::WarmWallSizes()
{
  if (m_listing)
    return;
  // Only the standard fullscreen wall uses 14 x 6. Never reserve a second
  // grid on retail RAM or when the player needs the memory.
  const int view = m_viewControl.GetCurrentControl();
  const bool returning = view == 50 || view == 563;
  if ((!returning && view != 562) || GetFocusedControlID() != view ||
      m_vecItems->GetContent() != "games" ||
      m_vecItems->GetLabel() == "Super Nintendo" || m_vecItems->GetLabel() == "Nintendo 64" ||
      CServiceBroker::GetPeripherals().IsTriggerDown())
  {
    ReleaseWallSizes();
    return;
  }
  auto* wall = dynamic_cast<CGUIBaseContainer*>(GetControl(view));
  if (!wall)
    return;
  // A list has no grid offset. Predict the rows around its selection,
  // bounded to a single page at the active density.
  auto* panel = dynamic_cast<CGUIPanelContainer*>(wall);
  const auto origin = [&](int width, int height) {
    if (!returning && panel)
      return panel->FirstItemAfterResize(width, height);
    return std::max(0, m_viewControl.GetSelectedItem() / width - height + 1) * width;
  };
  constexpr int columns = 14, rows = 6;
  const int start = origin(columns, rows);
  auto first = wall->GetListItem(start, INFOFLAG_LISTITEM_ABSOLUTE);
  if (!first)
  {
    ReleaseWallSizes();
    return;
  }
  KODI::MEMORY::MemoryStatus memory{};
  KODI::MEMORY::GetMemoryStatus(&memory);
  constexpr unsigned MiB = 1024 * 1024;
  if (KODI::MEMORY::TitleMemoryBudget(memory) <= 64 * MiB || memory.availPhys < 6 * MiB)
  {
    ReleaseWallSizes();
    return;
  }

  // Keep overlapping rows pinned through a resize. The panel drops all of
  // its own references before acquiring those of the new layout.
  auto& textures = CServiceBroker::GetGUI()->GetLargeTextureManager();
  constexpr int visible = columns * rows;
  constexpr int span = visible + columns;
  auto identity = wall->GetListItem(0, INFOFLAG_LISTITEM_ABSOLUTE);
  if (identity != m_wallFirst.lock())
  {
    ReleaseWallSizes();
    m_wallFirst = identity;
  }
  const auto slide = [&](WallRange& range, int origin, int begin, int end) {
    if (range.start == origin)
      return;
    for (auto it = range.covers.begin(); it != range.covers.end();)
    {
      if (it->first < begin || it->first >= end)
      {
        textures.ReleaseImage(it->second);
        it = range.covers.erase(it);
      }
      else
        ++it;
    }
    range.start = origin;
    range.next = 0;
  };
  slide(m_smallRange, start, start, start + span);
  constexpr int mediumCount = 9 * 4, largeCount = 7 * 3;
  const int medium = origin(9, 4);
  slide(m_mediumRange, medium, medium, medium + mediumCount);
  auto& skin = CSkinSettings::GetInstance();
  static const int setting = skin.TranslateString("XboxGameCoverSize");
  const auto& size = skin.GetString(setting);
  // Keep the next Large viewport through a quick Small/Medium round trip.
  // Give back the extra page first under memory pressure.
  const int large = origin(7, 3);
  if (memory.availPhys < 7 * MiB)
    slide(m_largeRange, -1, 0, 0);
  else
    slide(m_largeRange, large, large, large + largeCount);
  if (memory.availPhys < 8 * MiB || m_resizingWall)
    return;

  const auto request = [&](WallRange& range, int index, const char* key) {
    auto& covers = range.covers;
    if (index < 0 || covers.count(index))
      return true;
    const auto item = wall->GetListItem(index, INFOFLAG_LISTITEM_ABSOLUTE);
    if (!item)
      return true;
    auto path = item->GetArt("wall");
    if (path.empty())
      path = item->GetArt("icon");
    if (!StringUtils::StartsWith(path, "image://gamewall@") && !key)
      return true;
    if (key)
    {
      if (StringUtils::StartsWith(path, "image://gamewall@"))
        path = CURL(path).GetHostName();
      if (!URIUtils::IsDOSPath(path) || !URIUtils::HasExtension(path, ".png|.jpg|.jpeg|.tbn"))
        return true;
      path = CTextureUtils::GetWrappedImageURL(path, key);
    }
    if (&range == &m_largeRange && !returning)
    {
      // Preview playback can starve the low-priority loader. Spend at most
      // one idle frame's decode on the next Large viewport.
      if (m_resizeLoads || std::chrono::steady_clock::now() - m_selectionChanged <
                               std::chrono::milliseconds(100))
        return false;
      CTextureArray texture;
      textures.GetImage(path, texture, true, false);
    }
    else if (!textures.PrefetchWallCover(path))
      return false;
    covers.emplace(index, std::move(path));
    return true;
  };

  const auto prepare = [&](WallRange& range, int count, const char* key) {
    for (; range.next < count; ++range.next)
      if (!request(range, range.start + range.next, key))
        return;
  };
  if (returning)
  {
    // Only prepare the active size. The picker already pins any covers
    // that were visible before Y. Do not queue background work on retail.
    if (memory.availPhys >= 13 * MiB)
    {
      if (size == "large")
        prepare(m_largeRange, largeCount, "largegamewall");
      else if (size == "small")
        prepare(m_smallRange, visible, "compactgamewall");
      else
        prepare(m_mediumRange, mediumCount, nullptr);
    }
    return;
  }
  // A resident Medium or Large poster can satisfy a smaller request.
  if (size == "small")
    prepare(m_smallRange, visible, "compactgamewall");
  if (size != "small" || memory.availPhys >= 11 * MiB)
    prepare(m_mediumRange, mediumCount, nullptr);
  // Prioritize the next resize over speculative rows. Keep the full-size
  // page pinned until the visible layout has acquired its references.
  if (size != "large" && memory.availPhys >= 10 * MiB && m_largeRange.start >= 0 &&
      m_mediumRange.next == mediumCount)
    prepare(m_largeRange, largeCount, "largegamewall");
  if (size == "medium" || size.empty())
  {
    // The current Medium page can overlap the *end* of the predicted
    // Small grid. Claim those shared textures first, before an unrelated
    // cold tile at the start of the grid can exhaust the request queue.
    if (m_smallRange.next < visible)
    {
      const int end = std::min(medium + mediumCount, start + visible);
      for (int i = std::max(start, medium); i < end; ++i)
        if (!request(m_smallRange, i, "compactgamewall"))
          break;
    }
    prepare(m_smallRange, visible, "compactgamewall");
  }
  prepare(m_smallRange, memory.availPhys >= 14 * MiB ? span : visible, "compactgamewall");
}

void CGUIWindowPrograms::DoProcess(unsigned int currentTime, CDirtyRegionList& dirtyRegions)
{
  m_resizeLoads = 0;
  m_waitingForCover = false;
  CGUIMediaWindow::DoProcess(currentTime, dirtyRegions);
  if (m_resizingWall && (!m_waitingForCover || m_viewControl.GetCurrentControl() != 562))
  {
    m_resizingWall = false;
    SetProperty("WallResizing", {});
  }
}

void CGUIWindowPrograms::ChangeCoverSize(int direction)
{
  auto& skin = CSkinSettings::GetInstance();
  const int setting = skin.TranslateString("XboxGameCoverSize");
  const auto& current = skin.GetString(setting);
  const int index = current == "small" ? 0 : current == "large" ? 2 : current == "xlarge" ? 3 : 1;
  // Start and the menu wrap. Stick nudges stop at the nearest end.
  const int next = direction ? std::clamp(index + direction, 0, 3) : (index + 1) % 4;
  if (index == next)
    return;
  constexpr const char* sizes[] = {"small", "medium", "large", "xlarge"};
  KODI::MEMORY::MemoryStatus ram{};
  KODI::MEMORY::GetMemoryStatus(&ram);
  CLog::Log(LOGNOTICE, "Wall transition {} to {} at {}: {} KiB free, prepared {}/{}/{} from {}/{}/{}",
            index, next, m_viewControl.GetSelectedItem(), ram.availPhys / 1024,
            m_smallRange.covers.size(), m_mediumRange.covers.size(), m_largeRange.covers.size(),
            m_smallRange.start, m_mediumRange.start, m_largeRange.start);
  m_badgeFirst.reset();
  m_selectionChanged = std::chrono::steady_clock::now();
  m_resizingWall = true;
  SetProperty("WallResizing", "true");
  // SkinInfo::SetString schedules its own save. Don't serialize the
  // unrelated global settings synchronously on every stick nudge.
  skin.SetString(setting, sizes[next]);
}

bool CGUIWindowPrograms::OnAction(const CAction& action)
{
#ifdef KODI_XBOX_FFMPEG
  if (!m_gameplayOrder.empty())
  {
    const auto selected = m_gameplayOrder[m_gameplayPosition];
    switch (action.GetID())
    {
      case ACTION_MOVE_LEFT:
      case ACTION_MOVE_RIGHT:
        StepGameplayBrowser(action.GetID() == ACTION_MOVE_LEFT ? -1 : 1);
        break;
      case ACTION_SELECT_ITEM:
        StopGameplayBrowser();
        m_viewControl.SetSelectedItem(selected->GetPath());
        LaunchLibraryGame(selected, true);
        break;
      case ACTION_QUEUE_ITEM:
      case ACTION_SHOW_FULLSCREEN:
      case ACTION_SHOW_INFO:
        StopGameplayBrowser();
        m_viewControl.SetSelectedItem(selected->GetPath());
        break;
      case ACTION_NAV_BACK:
      case ACTION_PARENT_DIR:
      case ACTION_PREVIOUS_MENU:
        StopGameplayBrowser();
        break;
    }
    return true;
  }
#endif
  if (action.GetButtonCode() == KEY_BUTTON_X && GetFocusedControlID() == m_viewControl.GetCurrentControl())
  {
    const int i = m_viewControl.GetSelectedItem();
    if (i >= 0 && i < m_vecItems->Size())
    {
      const auto game = m_vecItems->Get(i);
      bool choose = game->HasProperty("native.secondary");
#ifdef KODI_XBOX_FFMPEG
      choose |= IsGameCollection(m_vecItems->GetPath()) && CanChooseEmulator(*game);
#endif
      if (choose)
      {
        LaunchLibraryGame(game, true, true);
        return true;
      }
    }
  }
  const auto& pad = CServiceBroker::GetPeripherals();
  const bool smaller = action.GetButtonCode() == KEY_BUTTON_RIGHT_THUMB_STICK_LEFT &&
                       action.GetID() == ACTION_ANALOG_SEEK_BACK;
  const bool larger = action.GetButtonCode() == KEY_BUTTON_RIGHT_THUMB_STICK_RIGHT &&
                      action.GetID() == ACTION_ANALOG_SEEK_FORWARD;
  const int view = m_viewControl.GetCurrentControl();
  const bool browsing = (view == 50 || view == 562 || view == 563) && GetFocusedControlID() == view &&
                        m_vecItems->GetContent() == "games";
  // Retain player controls during playback and respect custom Start mappings.
  if (browsing && action.GetButtonCode() == KEY_BUTTON_START &&
      StringUtils::EqualsNoCase(action.GetName(), "ActivateWindow(PlayerControls)") &&
      IsGameCollection(m_vecItems->GetPath()) && !m_vecItems->IsPath("consoles://platforms/get/") &&
      !CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>()->IsPlaying())
  {
    if (!action.GetHoldTime())
      EditGameFilters(true);
    return true;
  }
  if ((view == 561 || view == 564 || view == 565) && GetFocusedControlID() == view &&
      action.GetButtonCode() == KEY_BUTTON_Y && action.GetID() == ACTION_QUEUE_ITEM)
  {
    if (!action.GetHoldTime())
    {
#ifdef KODI_XBOX_FFMPEG
      m_preview.Clear(); // Let the new view's logos load before the ad starts again.
#endif
      CGUIMessage change(GUI_MSG_CHANGE_VIEW_MODE, GetID(), 0, view == 561 ? 564 : view == 564 ? 565 : 561);
      OnMessage(change);
    }
    return true;
  }
  if (browsing && action.GetButtonCode() == KEY_BUTTON_Y && action.GetID() == ACTION_QUEUE_ITEM)
  {
    if (!action.GetHoldTime())
    {
      if (view == 562)
      {
        // Drop speculative sizes before checking the budget for the actual
        // viewport. The panel still owns its displayed covers at this point.
        ReleaseWallSizes();
        HoldVisibleWallCovers();
      }
      CGUIMessage change(GUI_MSG_CHANGE_VIEW_MODE, GetID(), 0, view == 562 ? 563 : view == 563 ? 50 : 562);
      OnMessage(change);
      if (view == 50)
        m_resizingWall = true; // Bound cold misses after scrolling far in List.
    }
    return true;
  }
  if (browsing && view == 562 && (smaller || larger) &&
      !CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>()->IsPlaying())
  {
    if (pad.BeganHorizontalStickMove())
      ChangeCoverSize(smaller ? -1 : 1);
    return true;
  }
  if (GetFocusedControlID() == 50 && m_vecItems->GetContent() == "games" &&
      pad.IsTriggerDown() && (action.GetID() == ACTION_SCROLL_UP || action.GetID() == ACTION_SCROLL_DOWN))
  {
    const int direction = action.GetID() == ACTION_SCROLL_UP ? -1 : 1;
    const auto now = CTimeUtils::GetFrameTime();
    const auto start = pad.GetTriggerStart();
    const unsigned held = now - start;
    const bool first = start != m_listTriggerStart || direction != m_listTriggerDirection;
    const int step = KODI::GAME::GameTriggerRows(action.GetAmount(), held, now - m_listTriggerStep, first);
    if (step > 0)
    {
      m_listTriggerStart = start;
      m_listTriggerStep = now;
      m_listTriggerDirection = direction;
      if (!m_vecItems->IsEmpty())
        m_viewControl.SetSelectedItem(std::clamp(m_viewControl.GetSelectedItem() + direction * step,
                                                 0, m_vecItems->Size() - 1));
    }
    return true;
  }
  return CGUIMediaWindow::OnAction(action);
}
#endif

#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
const std::string& CGUIWindowPrograms::PreviewPath() const
{
  if (m_vecItems->GetContent() == "gameplatforms")
    return m_preview.Path();
  return m_gameplayOrder.empty() ? m_overviewPath :
         m_gameplayOrder[m_gameplayPosition]->GetPath();
}

bool CGUIWindowPrograms::StartGameplayBrowser(bool idle)
{
  m_gameplayOrder.clear();
  if (!IsGameCollection(m_vecItems->GetPath()))
    return false;
  for (int i = 0; i < m_vecItems->Size(); ++i)
    if (!m_vecItems->Get(i)->m_bIsFolder)
      m_gameplayOrder.push_back(m_vecItems->Get(i));
  if (m_gameplayOrder.empty())
  {
    if (!idle)
      KODI::MESSAGING::HELPERS::ShowOKDialogText(39467, 39469);
    return false;
  }
  std::mt19937 random(CTimeUtils::GetFrameTime());
  std::shuffle(m_gameplayOrder.begin(), m_gameplayOrder.end(), random);
  m_gameplayPosition = 0;
  m_preview.Clear();
  m_viewControl.SetFocused();
  SetProperty("BrowseGameplay", true);
  return true;
}

void CGUIWindowPrograms::StopGameplayBrowser()
{
  m_gameplayOrder.clear();
  SetProperty("BrowseGameplay", {});
  SetProperty("BrowseGameplayTitle", {});
  m_preview.Clear();
}

void CGUIWindowPrograms::StepGameplayBrowser(int direction)
{
  const int count = static_cast<int>(m_gameplayOrder.size());
  m_gameplayPosition = (m_gameplayPosition + direction + count) % count;
  m_preview.Clear();
}
#endif

#ifdef KODI_XODK_APPLICATION
namespace
{
KODI::GAME::XPORT::Request FindWallSaves(const std::string& path, const std::string& platform,
                                        const std::string& core, const std::string& mode,
                                        const std::string& id)
{
  using KODI::GAME::XPORT::Method;
  KODI::GAME::XPORT::Request result;
  if (mode == "surreal64" || (mode.empty() && platform == "Nintendo 64"))
  {
    result.method = Method::Surreal;
    result.slots = KODI::GAME::N64::FindSlots(path, core, id);
    return result;
  }
  if (platform == "Super Nintendo")
  {
    result.method = Method::Snes;
    result.slots = KODI::GAME::SNES::FindSlots(path, core);
    if (!result.slots.empty())
      return result;
  }
  if (StringUtils::StartsWith(mode, "mame2026:"))
    return KODI::GAME::XPORT::FindMame(path, core, mode);
  if (mode == "id" || mode == "pointer-id")
    return KODI::GAME::XPORT::Request{};
  const bool pointer = mode == "pointer" || mode == "pointer-relative" ||
                       (mode.empty() && platform == "Nintendo (NES)");
  return KODI::GAME::XPORT::Find(path, core, pointer, mode == "absolute");
}

bool DirectSlot(const KODI::GAME::XPORT::Request& state, int number)
{
  using namespace KODI::GAME::XPORT;
  return !state.slots.empty() &&
         CanResumeSlot(state.method, number, state.slots.front().number);
}

struct BadgeProbe
{
  std::weak_ptr<CGUIListItem> target;
  std::string path, platform, core, mode, id;
  bool found{};

  bool Check()
  {
    if (core.empty())
      return platform == "Xbox" && HasNamedXboxSave(path);
    // Reject missing directories before opening a ROM or checking its core.
    if (platform == "Super Nintendo")
    {
      const auto base = KODI::GAME::SNES::SaveBase(path);
      if (base.empty() || !XFILE::CDirectory::Exists(URIUtils::GetDirectory(base)))
        return false;
    }
    if ((mode == "surreal64" || platform == "Nintendo 64") &&
        (id.size() != 8 || id.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos ||
         !XFILE::CDirectory::Exists(URIUtils::GetDirectory(core) + "Saves\\" + id + "\\")))
      return false;
    if (!KODI::GAME::ResolveConsoleLaunch(path, core, mode,
          [](const std::string& file) { return XFILE::CFile::Exists(file); }))
      return false;
    auto result = FindWallSaves(path, platform, core, mode, id);
    return result.method != KODI::GAME::XPORT::Method::None && !result.slots.empty();
  }
};
}

struct CGUIWindowPrograms::BadgeBatch
{
  std::vector<BadgeProbe> probes;
  std::atomic<bool> stop{false}, ready{false};
};

void CGUIWindowPrograms::UpdateSaveBadges(int view)
{
  // Consume on the GUI thread. No index-based updates after sorting or paging.
  if (m_badges && m_badges->ready.load(std::memory_order_acquire))
  {
    for (const auto& probe : m_badges->probes)
      if (auto item = probe.target.lock())
        item->SetProperty("game.savebadge", probe.found);
    m_badges.reset();
  }
  if (!KODI::GAME::IsGameWall(view) || GetFocusedControlID() != view ||
      CServiceBroker::GetPeripherals().IsTriggerDown() ||
      std::chrono::steady_clock::now() - m_selectionChanged < std::chrono::milliseconds(350))
  {
    if (m_badges) m_badges->stop = true;
    m_badgeFirst.reset();
    return;
  }
  if (m_resizingWall || m_badges || CServiceBroker::GetGUI()->GetWindowManager().HasModalDialog(false))
    return;
  auto* wall = dynamic_cast<CGUIBaseContainer*>(GetControl(view));
  if (!wall) return;
  auto first = wall->GetListItem(0, INFOFLAG_LISTITEM_POSITION);
  if (!first || first == m_badgeFirst.lock()) return;

  KODI::MEMORY::MemoryStatus memory{};
  KODI::MEMORY::GetMemoryStatus(&memory);
  if (memory.availPhys < 8 * 1024 * 1024) return;
  auto batch = std::make_shared<BadgeBatch>();
  auto enqueue = [&](const std::shared_ptr<CGUIListItem>& item) {
    if (!item || !item->IsFileItem() || item->m_bIsFolder || item->HasProperty("game.savebadge"))
      return;
    auto& file = static_cast<const CFileItem&>(*item);
    batch->probes.push_back({item, file.GetPath(), file.GetProperty("game.platform").asString(),
        file.GetProperty("snes.emulator").asString(), file.GetProperty("game.launchmode").asString(),
        file.GetProperty("n64.crc").asString()});
  };
  const auto focused = wall->GetListItem(0);
  enqueue(focused);
  // Largest layout is 14 x 10. Never scan the library or retain offscreen tiles.
  for (int i = 0; i < 140 && batch->probes.size() < 4; ++i)
  {
    auto item = wall->GetListItem(i, INFOFLAG_LISTITEM_POSITION);
    if (!item || (!item->GetLayout() && !item->GetFocusedLayout())) break;
    if (item != focused) enqueue(item);
  }
  if (batch->probes.empty())
  {
    m_badgeFirst = first;
    return;
  }
  m_badges = batch;
  CServiceBroker::GetJobManager()->Submit([batch] {
    size_t n = 0;
    for (auto& probe : batch->probes)
    {
      if (batch->stop.load()) break;
      probe.found = probe.Check();
      ++n;
    }
    batch->probes.resize(n);
    batch->ready.store(true, std::memory_order_release);
  });
}
#endif

#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
void CGUIWindowPrograms::DrawSaveBadge(const CRect& cover) const
{
  if (!m_saveBookmark || cover.Width() < 40 || cover.Height() < 40)
    return;

  // Crop the transparent margins of Estuary's 128px bookmark, leaving
  // two texels of padding for filtering. Anchor to the fitted cover.
  const CRect uv(48.f / 128, 30.f / 128, 80.f / 128, 99.f / 128);
  const auto& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
  const float height = std::clamp(std::min(cover.Width(), cover.Height()) * 0.20f, 22.f, 29.f);
  const float width = height * 0.65f;
  const float x = cover.x2 - 6.f - width;
  const float y = cover.y2 - 6.f - height;
  auto draw = [&](float edge, float offset, uint32_t color) {
    const float l = x - edge, t = y - edge + offset;
    const float r = x + width + edge, b = y + height + edge + offset;
    CGUITexture::DrawQuad(CRect(gfx.ScaleFinalXCoord(l, t), gfx.ScaleFinalYCoord(l, t),
                                gfx.ScaleFinalXCoord(r, b), gfx.ScaleFinalYCoord(r, b)),
                          gfx.MergeAlpha(color), m_saveBookmark.get(), &uv);
  };
  draw(1.6f, 0.8f, 0x95000000);
  draw(0.f, 0.f, 0xfaffffff);
}
#endif

struct CGUIWindowPrograms::GameOverview
{
  std::string path;
  std::string text;
  std::atomic<bool> ready{false};
};

void CGUIWindowPrograms::FrameMove()
{
  CGUIMediaWindow::FrameMove();
  if (!m_restoreSelection.empty() && m_viewControl.GetCurrentControl() > 0)
  {
    m_viewControl.SetSelectedItem(m_restoreSelection);
    m_restoreSelection.clear();
  }
  if (m_preparedFilterCovers < m_filterCoverPaths.size())
  {
    CTextureArray image;
    const auto& path = m_filterCoverPaths[m_preparedFilterCovers++];
    CServiceBroker::GetGUI()->GetLargeTextureManager().GetImage(path, image, true, false);
  }
  if (m_focusAfterFilter)
  {
    const auto& manager = CServiceBroker::GetGUI()->GetWindowManager();
    if (manager.GetActiveWindow() == WINDOW_PROGRAMS && !manager.HasModalDialog(false))
    {
      m_viewControl.SetFocused();
      m_focusAfterFilter = GetFocusedControlID() != m_viewControl.GetCurrentControl();
    }
  }
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
  const auto& wm = CServiceBroker::GetGUI()->GetWindowManager();
  if (!m_gameplayOrder.empty())
  {
    const auto& item = m_gameplayOrder[m_gameplayPosition];
    m_preview.Focus(item.get(), true);
    if (m_preview.Finished())
    {
      if (m_preview.Played())
        StepGameplayBrowser(1);
      else
      {
        m_gameplayOrder.erase(m_gameplayOrder.begin() + m_gameplayPosition);
        if (m_gameplayOrder.empty())
        {
          StopGameplayBrowser();
          const auto power = CServiceBroker::GetAppComponents().GetComponent<CApplicationPowerHandling>();
          if (power->IsInScreenSaver())
          {
            power->WakeUpScreenSaverAndDPMS();
            return;
          }
          KODI::MESSAGING::HELPERS::ShowOKDialogText(39467, 39469);
        }
        else
        {
          m_gameplayPosition %= static_cast<int>(m_gameplayOrder.size());
          m_preview.Clear();
        }
      }
    }
    else if (GetProperty("BrowseGameplayTitle").asString() != item->GetLabel())
      SetProperty("BrowseGameplayTitle", item->GetLabel());
    return;
  }
  const int focused = m_viewControl.GetSelectedItem();
  const int control = m_viewControl.GetCurrentControl();
  const bool consoles = (control == 561 || control == 564 || control == 565) &&
                        m_vecItems->GetContent() == "gameplatforms" && focused >= 0 &&
                        focused < m_vecItems->Size() && (*m_vecItems)[focused]->HasProperty("game.preview");
  const bool previewFocused = m_autoPreview && !m_resizingWall && (control == 562 || control == 50 || control == 563 || consoles) &&
                      GetFocusedControlID() == control &&
                      !CServiceBroker::GetPeripherals().IsTriggerDown() &&
                      (consoles || IsGameCollection(m_vecItems->GetPath())) && wm.GetActiveWindow() == WINDOW_PROGRAMS &&
                      !wm.HasModalDialog(false) && focused >= 0 && focused < m_vecItems->Size();
  bool smallTile = false;
  if (previewFocused && control == 562)
  {
    auto& skin = CSkinSettings::GetInstance();
    static const int sizeSetting = skin.TranslateString("XboxGameCoverSize");
    smallTile = skin.GetString(sizeSetting) == "small";
  }
  m_preview.Focus(previewFocused ? (*m_vecItems)[focused].get() : nullptr, false, smallTile,
                  control == 562);
#endif
  const int view = m_viewControl.GetCurrentControl();
  const int selection = (view == 50 || view == 562 || view == 563) ? m_viewControl.GetSelectedItem() : -1;
  const bool show = m_vecItems->GetContent() == "games" && selection >= 0 &&
                    selection < m_vecItems->Size() && !(*m_vecItems)[selection]->m_bIsFolder;
  if (!show)
  {
    if (!m_overviewPath.empty())
    {
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
      m_preview.Clear();
#endif
      m_overviewPath.clear();
      m_gameOverview.reset();
      SetProperty("XboxGameOverview", {});
    }
    return;
  }
  const auto& path = (*m_vecItems)[selection]->GetPath();
  if (path != m_overviewPath || (view == 562) != m_fullWallOverview)
  {
    CLog::Log(LOGNOTICE, "Games detail: {} in {} (view {}, focus {})", path, m_vecItems->GetPath(), view, GetFocusedControlID());
    m_fullWallOverview = view == 562;
    m_overviewPath = path;
    m_selectionChanged = std::chrono::steady_clock::now();
    m_overviewRequested = false;
    SetProperty("XboxGameOverview", {});
  }
#ifdef KODI_XODK_APPLICATION
  if (CServiceBroker::GetPeripherals().IsTriggerDown())
  {
    if (m_badges) m_badges->stop = true;
    m_badgeFirst.reset();
    m_selectionChanged = std::chrono::steady_clock::now();
    return;
  }
#endif
#ifdef KODI_XODK_APPLICATION
  UpdateSaveBadges(view);
#endif
  if (!m_overviewRequested && !m_gameOverview && std::chrono::steady_clock::now() - m_selectionChanged >=
                                  std::chrono::milliseconds(180))
  {
    m_overviewRequested = true;
    m_gameOverview = std::make_shared<GameOverview>();
    m_gameOverview->path = path;
    // Keep only one disk lookup in flight while the selection changes.
    const auto synopsis = (*m_vecItems)[selection]->GetProperty("snes.synopsis").asString();
    const auto platform = (*m_vecItems)[selection]->GetProperty("game.platform").asString();
    const auto title = (*m_vecItems)[selection]->GetLabel();
    const auto description = (*m_vecItems)[selection]->GetProperty("native.description").asString();
    CServiceBroker::GetJobManager()->Submit([path, synopsis, platform, title, description, result = m_gameOverview] {
      result->text = description.empty() ? ReadGameOverview(path, synopsis, platform, title) : description;
      result->ready.store(true, std::memory_order_release);
    });
  }
  if (m_gameOverview && m_gameOverview->ready.load(std::memory_order_acquire))
  {
    if (m_gameOverview->path == path)
    {
      auto& text = m_gameOverview->text;
      if (view == 562)
      {
        // The full wall has one line. Measure the settled auto-width title
        // once per selection and reserve the fixed counter at the right.
        StringUtils::Replace(text, "\r", " ");
        StringUtils::Replace(text, "\n", " ");
        StringUtils::Replace(text, "[CR]", " ");
        StringUtils::RemoveDuplicatedSpacesAndTabs(text);
        StringUtils::Trim(text);
        auto* title = GetControl(9561);
        auto* summary = GetControl(9562);
        auto* count = GetControl(9563);
        if (title && summary && count)
        {
          const float left = title->GetXPosition() + title->GetWidth() + 36;
          summary->SetPosition(left, summary->GetYPosition());
          summary->SetWidth(std::max(1.0f, count->GetXPosition() - left - 24));
        }
      }
      SetProperty("XboxGameOverview", text.empty() && view != 562 ? g_localizeStrings.Get(19055) : text);
    }
    m_gameOverview.reset();
  }
}

namespace
{
using namespace GameWallFields;
constexpr int fieldLabels[] = {369, 515, 39333, 39334, 345, 0, 0, 39335, 39336, 39322, 0};
bool IsYearRange(int field)
{
  return field == FROM_YEAR || field == TO_YEAR;
}

std::string GameFilterLabel(int field)
{
  if (field == PLATFORM) return "Original console";
  if (field == AVAILABILITY) return "Availability";
  if (field == METHOD) return "Version type";
  return g_localizeStrings.Get(fieldLabels[field]);
}

using Selections = std::vector<std::string>;
using Filters = std::array<Selections, FIELD_COUNT>;

bool Accepts(const Selections& values, int field, const std::string& choice)
{
  for (const auto& value : values)
  {
    if (field == TITLE)
    {
      if (StringUtils::ToLower(value).find(StringUtils::ToLower(choice)) != std::string::npos)
        return true;
    }
    else if (IsYearRange(field) && choice != missing)
    {
      if (value != missing && (field == FROM_YEAR ? value >= choice : value <= choice))
        return true;
    }
    else if (StringUtils::EqualsNoCase(value, choice))
      return true;
  }
  return false;
}

bool Matches(const CFileItem& item, const Filters& filters, int skip = -1)
{
  if (skip != AVAILABILITY && filters[AVAILABILITY].empty() && item.GetProperty("native.catalogonly").asBoolean())
    return false;
  for (int field = TITLE; field < FIELD_COUNT; ++field)
  {
    if (field == skip || filters[field].empty())
      continue;
    const auto values = Values(item, field);
    if (std::none_of(filters[field].begin(), filters[field].end(),
                     [&](const auto& choice) { return Accepts(values, field, choice); }))
      return false;
  }
  return true;
}
std::string DisplayValue(const std::string& value)
{
  if (value.empty())
    return g_localizeStrings.Get(593);
  return value == missing ? g_localizeStrings.Get(1446) : value;
}
std::string Describe(const Selections& choices)
{
  Selections labels;
  for (const auto& choice : choices)
    labels.push_back(DisplayValue(choice));
  return labels.empty() ? DisplayValue("") : StringUtils::Join(labels, " / ");
}

// Each list holds installation indices, with at most one occurrence per game.
// Only games passing all the other fields enter this table.
void EditField(CGUIDialogSelect& dialog, int field, Filters& draft, const CFileItemList& games,
               GameWallIndex* disk, const std::string& platform)
{
  std::map<std::string, std::vector<size_t>, sortstringbyname> members;
  auto selected = draft[field];
  std::vector<Selections> rows;
  size_t rowCount = 0, defaultCount = 0;
  auto add = [&](Selections values, bool installed) {
    if (field != TITLE)
      for (const auto& value : values)
      {
        auto& ids = members[value];
        if (ids.empty() || ids.back() != rowCount)
          ids.push_back(rowCount);
      }
    if (field == TITLE || IsYearRange(field))
      rows.push_back(std::move(values));
    if (field != AVAILABILITY || installed) ++defaultCount;
    ++rowCount;
  };
  if (disk)
  {
    auto others = draft;
    others[field].clear();
    disk->FacetRows(field, platform, others, add);
  }
  else for (const auto& item : games)
    if (!item->m_bIsFolder && Matches(*item, draft, field))
      add(Values(*item, field), !item->GetProperty("native.catalogonly").asBoolean());
  auto indexChoice = [&](const std::string& choice) {
    auto& ids = members[choice];
    ids.clear();
    for (size_t i = 0; i < rows.size(); ++i)
      if (Accepts(rows[i], field, choice))
        ids.push_back(i);
  };
  for (const auto& choice : selected)
    members.try_emplace(choice);
  if (IsYearRange(field) || field == TITLE)
    for (const auto& entry : members)
      indexChoice(entry.first);

  int focus = 0;
  for (;;)
  {
    std::vector<unsigned> hits(rowCount);
    for (const auto& choice : selected)
      for (const auto id : members.at(choice))
        ++hits[id];
    const auto total = std::count_if(hits.begin(), hits.end(), [](unsigned n) { return n > 0; });
    dialog.Reset();
    dialog.SetHeading(GameFilterLabel(field));
    dialog.Add(StringUtils::Format("{} ({})", g_localizeStrings.Get(186),
                                   selected.empty() ? defaultCount : total));
    dialog.Add(StringUtils::Format("{} ({})", DisplayValue(""), defaultCount));
    if (field == TITLE)
      dialog.Add(g_localizeStrings.Get(137));
    const int firstChoice = field == TITLE ? 3 : 2;
    Selections options;
    for (const auto& entry : members)
    {
      const auto& value = entry.first;
      const auto& ids = entry.second;
      const bool checked = std::any_of(selected.begin(), selected.end(), [&](const auto& v) {
        return StringUtils::EqualsNoCase(v, value);
      });
      if (ids.empty() && !checked)
        continue;
      size_t next = ids.size();
      if (checked)
        next = selected.size() == 1 ? defaultCount :
               total - std::count_if(ids.begin(), ids.end(), [&](size_t id) { return hits[id] == 1; });
      else if (!IsYearRange(field))
        next = total + std::count_if(ids.begin(), ids.end(), [&](size_t id) { return !hits[id]; });
      options.push_back(value);
      dialog.Add(StringUtils::Format("{}{} ({})", checked ? "[x] " : "", DisplayValue(value), next));
    }
    dialog.SetSelected(focus);
    dialog.Open();
    if (!dialog.IsConfirmed())
      return;
    focus = dialog.GetSelectedItem();
    if (focus == 0)
    {
      draft[field] = std::move(selected);
      return;
    }
    if (focus == 1)
    {
      selected.clear();
      continue;
    }
    if (field == TITLE && focus == 2)
    {
      std::string term;
      if (CGUIKeyboardFactory::ShowAndGetInput(term, g_localizeStrings.Get(369), false) &&
          !StringUtils::Trim(term).empty())
      {
        indexChoice(term);
        if (members.at(term).empty())
          KODI::MESSAGING::HELPERS::ShowOKDialogText(369, StringUtils::Format("{} (0)", term));
        else
          focus = firstChoice + std::count_if(members.begin(), members.find(term),
                                              [](const auto& entry) { return !entry.second.empty(); });
      }
      continue;
    }
    if (focus < firstChoice || static_cast<size_t>(focus - firstChoice) >= options.size())
      return;
    const auto& value = options[focus - firstChoice];
    auto it = std::find_if(selected.begin(), selected.end(), [&](const auto& v) {
      return StringUtils::EqualsNoCase(v, value);
    });
    if (it != selected.end())
      selected.erase(it);
    else if (IsYearRange(field))
      selected = {value};
    else
      selected.push_back(value);
  }
}
}

#ifdef KODI_XODK_APPLICATION
nlohmann::json CGUIWindowPrograms::QueryGames(const nlohmann::json& args)
{
  using Json = nlohmann::json;
  constexpr const char* allGames = "consoles://platforms/all/";
  static const std::array<std::string, FIELD_COUNT> keys = {"title", "genre", "publisher",
      "developer", "year", "platform", "version_type", "from_year", "to_year", "feature", "availability"};
  auto fieldIndex = [&](const std::string& name) -> int {
    const auto it = std::find(keys.begin(), keys.end(), name);
    if (it == keys.end()) throw -32602;
    return static_cast<int>(it - keys.begin());
  };
  const auto action = args.at("action").get<std::string>();
  const auto query = StringUtils::ToLower(args.value("query",std::string{}));
  auto filterChoices = [&](auto& choices) {
    if (query.empty()) return;
    for (auto it = choices.begin(); it != choices.end();)
    {
      if (StringUtils::ToLower(*it).find(query) == std::string::npos)
        it = choices.erase(it);
      else
        ++it;
    }
  };
  if (args.contains("save_slot") && action != "launch") throw -32602;
  const bool titleQuery = args.contains("query") && (action == "search" || action == "show_results");
  if (args.contains("query") && !titleQuery && action != "filter_values") throw -32602;
  const auto sort = args.value("sort", std::string{});
  if (args.contains("sort") && (action != "search" || (sort != "last_played" && sort != "play_count")))
    throw -32602;
  if (action == "filters")
    return {{"fields", keys}, {"unknown_value", nullptr}};
  Filters filters{};
  auto criteria = args.value("filters", Json::object());
  if (!criteria.is_object()) throw -32602;
  if (titleQuery)
  {
    auto title = args.at("query").get<std::string>();
    if (StringUtils::Trim(title).empty() || title.size() > 256 || criteria.contains("title"))
      throw -32602;
    filters[TITLE].push_back(title);
  }
  for (const auto& [key, choices] : criteria.items())
  {
    int field = fieldIndex(key);
    if (!choices.is_array() || choices.size() > 32 || (IsYearRange(field) && choices.size() > 1))
      throw -32602;
    for (const auto& choice : choices)
    {
      const auto value = choice.is_null() ? missing : choice.get<std::string>();
      if (value.empty()) throw -32602;
      filters[field].push_back(value);
    }
  }
  const int offset = args.value("offset", 0), limit = args.value("limit", 20);
  if (offset < 0 || limit < 1 || limit > 50) throw -32602;
  auto& manager = CServiceBroker::GetGUI()->GetWindowManager();
  auto onWall = [&] {
    return manager.GetActiveWindow() == WINDOW_PROGRAMS && m_vecItems->IsPath(allGames);
  };
  std::unique_ptr<GameWallIndex> disk;
  if (UsePagedGameWall()) disk = XFILE::CConsoleDirectory().OpenWallIndex();
  if (disk && action == "search_index")
  {
    Json result;
    for (const auto field : {TITLE, PLATFORM, YEAR, PUBLISHER, DEVELOPER, GENRE})
    {
      Json values = Json::array();
      std::set<std::string, sortstringbyname> choices;
      disk->Values(field, {}, filters, [&](const auto& value) {
        if (field == TITLE) values.push_back(value);
        else if (value != missing) choices.insert(value);
      });
      result[keys[field]] = field == TITLE ? std::move(values) : Json(choices);
    }
    return result;
  }
  if (disk && action == "filter_values")
  {
    const int field = fieldIndex(args.at("field").get<std::string>());
    auto draft = filters;
    draft[field].clear();
    std::set<std::string, sortstringbyname> choices;
    disk->Values(field, {}, draft, [&](const auto& value) { choices.insert(value); });
    choices.insert(filters[field].begin(), filters[field].end());
    filterChoices(choices);
    Json values = Json::array();
    int i = 0;
    for (const auto& choice : choices)
    {
      if (i++ < offset) continue;
      draft[field] = filters[field];
      auto& options = draft[field];
      auto it = std::find_if(options.begin(), options.end(), [&](const auto& value) {
        return StringUtils::EqualsNoCase(choice, value);
      });
      const bool selected = it != options.end();
      if (selected) options.erase(it);
      else if (IsYearRange(field)) options = {choice};
      else options.push_back(choice);
      values.push_back({{"value",choice == missing ? Json(nullptr) : Json(choice)}, {"selected",selected},
                        {"predicted_count",disk->Count({}, false, draft)}});
      if (values.size() == static_cast<size_t>(limit)) break;
    }
    return {{"values",values},{"total_values",choices.size()}};
  }
  if (action == "focus")
  {
    const auto id = args.at("game_id").get<std::string>();
    if (!onWall()) throw std::runtime_error("Show results on the Games wall before focusing a game");
    if (disk && !std::any_of(m_vecItems->begin(), m_vecItems->end(), [&](const auto& item) {
          return !item->m_bIsFolder && item->GetPath() == id;
        }))
    {
#if defined(KODI_XBOX_FFMPEG)
      m_preview.Clear();
#endif
      const int index = disk->Position(id, {}, m_gameFilters,
                                       m_guiState && m_guiState->GetSortOrder() == SortOrderDescending);
      if (index < 0) throw std::runtime_error("Game ID is not on the current wall");
      disk.reset();
      m_gamePageOffset = (index / GameWallPageSize()) * GameWallPageSize();
      OnFilterItems("");
    }
    for (int i = 0; i < m_vecItems->Size(); ++i)
    {
      const auto& item = (*m_vecItems)[i];
      if (!item->m_bIsFolder && item->GetPath() == id)
      {
        m_viewControl.SetFocused();
        m_viewControl.SetSelectedItem(i);
        return {{"game_id", id}, {"title", item->GetLabel()}};
      }
    }
    throw std::runtime_error("Game ID is not on the current wall");
  }
  if (action == "show_results")
  {
    if (manager.HasModalDialog(false)) throw std::runtime_error("Close the current dialog first");
    if (manager.GetActiveWindow() != WINDOW_PROGRAMS)
      manager.ActivateWindow(WINDOW_PROGRAMS, allGames);
    if (!onWall() && !Update(allGames)) throw std::runtime_error("Cannot open All games");
    m_gamePageOffset = 0;
    m_gameFilters = filters;
    m_confirmedMatches.reset();
    OnFilterItems("");
    m_focusAfterFilter = true;
  }
  CFileItemList loaded;
  const CFileItemList* library;
  int diskTotal = -1;
  if (disk)
  {
    if (action == "details" || action == "save_states" || action == "launch")
    {
      if (auto item = disk->ByPath(args.at("game_id").get<std::string>())) loaded.Add(item);
    }
    else if (sort.empty())
    {
      diskTotal = disk->Count({}, false, filters);
      ReadWallPage(*disk, loaded, {}, action == "show_results" && m_guiState &&
                   m_guiState->GetSortOrder() == SortOrderDescending, offset, limit, filters);
    }
    library = &loaded;
  }
  else if (onWall())
    library = action == "show_results" ? m_vecItems : m_unfilteredItems;
  else
  {
    if (!XFILE::CConsoleDirectory().GetDirectory(CURL(allGames), loaded))
      throw std::runtime_error("Cannot read All games");
    library = &loaded;
  }
  if (action == "search_index")
  {
    // The phone filters this snapshot while typing. Only the final selection updates the TV.
    Json titles = Json::array();
    std::array<std::set<std::string, sortstringbyname>, FIELD_COUNT> choices;
    for (const auto& item : *library)
    {
      if (item->m_bIsFolder || !Matches(*item, filters)) continue;
      titles.push_back(item->GetLabel());
      for (const auto field : {PLATFORM, YEAR, PUBLISHER, DEVELOPER, GENRE})
        for (const auto& value : Values(*item, field))
          if (value != missing) choices[field].insert(value);
    }
    Json result = {{"title", std::move(titles)}};
    for (const auto field : {PLATFORM, YEAR, PUBLISHER, DEVELOPER, GENRE})
      result[keys[field]] = choices[field];
    return result;
  }
  if (action == "filter_values")
  {
    const int field = fieldIndex(args.at("field").get<std::string>());
    std::set<std::string, sortstringbyname> choices;
    std::vector<Selections> rows;
    for (const auto& item : *library)
      if (!item->m_bIsFolder && Matches(*item, filters, field))
      {
        rows.push_back(Values(*item, field));
        choices.insert(rows.back().begin(), rows.back().end());
      }
    choices.insert(filters[field].begin(), filters[field].end());
    filterChoices(choices);
    Json values = Json::array();
    int index = 0;
    for (const auto& value : choices)
    {
      if (index++ < offset) continue;
      auto next = filters[field];
      auto it = std::find_if(next.begin(), next.end(), [&](const auto& s) { return StringUtils::EqualsNoCase(s, value); });
      bool selected = it != next.end();
      if (selected) next.erase(it);
      else if (IsYearRange(field)) next = {value};
      else next.push_back(value);
      const auto count = std::count_if(rows.begin(), rows.end(), [&](const auto& row) {
        return next.empty() || std::any_of(next.begin(), next.end(), [&](const auto& choice) {
          return Accepts(row, field, choice);
        });
      });
      values.push_back({{"value", value == missing ? Json(nullptr) : Json(value)}, {"selected", selected}, {"predicted_count", count}});
      if (values.size() == static_cast<size_t>(limit)) break;
    }
    return {{"values", values}, {"total_values", choices.size()}};
  }
  Json results = Json::array();
  int total = 0;
  const bool details = action == "details" || action == "save_states" || action == "launch";
  const auto id = details ? args.at("game_id").get<std::string>() : std::string{};
  if (!details && action != "search" && action != "show_results") throw -32602;
  const auto history = disk && !sort.empty() ? decltype(ReadXboxPlayHistory()){} : ReadXboxPlayHistory();
  auto playsFor = [&](const CFileItem& item) {
    XboxPlayHistory result;
    auto add = [&](const std::string& path) {
      const auto it = history.find(StringUtils::ToLower(path));
      if (it != history.end())
      {
        result.playCount += it->second.playCount;
        result.lastPlayed = std::max(result.lastPlayed, it->second.lastPlayed);
      }
    };
    add(item.GetPath());
    const auto& variants = item.GetProperty("game.other");
    if (variants.isArray())
    {
      std::set<std::string> seen{StringUtils::ToLower(item.GetPath())};
      for (unsigned i = 0; i < variants.size(); ++i)
      {
        const auto path = variants[i]["path"].asString();
        if (seen.insert(StringUtils::ToLower(path)).second) add(path);
      }
    }
    return result;
  };
  auto row = [](const CFileItem& item, const XboxPlayHistory& plays) -> Json {
    return {{"game_id", item.GetPath()}, {"title", item.GetLabel()}, {"play_count", plays.playCount},
            {"last_played", plays.lastPlayed.empty() ? Json(nullptr) : Json(plays.lastPlayed)}};
  };
  struct RankedGame { const CFileItem* item; XboxPlayHistory plays; };
  std::vector<RankedGame> ranked;
  if (disk && !sort.empty())
  {
    total = disk->Count({}, false, filters);
    disk->VisitHistory(filters, false, sort == "play_count", offset, limit,
                       [&](const auto& item, const auto& plays) { results.push_back(row(*item, plays)); });
    return {{"total",total},{"offset",offset},{"games",results}};
  }
  for (const auto& item : *library)
  {
    if (item->m_bIsFolder) continue;
    if (details)
    {
      if (item->GetPath() != id) continue;
      const auto& variants = item->GetProperty("game.other");
      if (action == "save_states" || action == "launch")
      {
        if (item->GetProperty("native.catalogonly").asBoolean())
          throw std::runtime_error("This game is not installed");
        if (action == "launch" && manager.HasModalDialog(false))
          throw std::runtime_error("Close the current dialog before launching");
        if (args.contains("version_index") && (!args.at("version_index").is_number_integer() ||
            args.at("version_index") < 0 || args.at("version_index") > INT_MAX)) throw -32602;
        if (variants.size() && !args.contains("version_index"))
          throw std::runtime_error("Choose a version_index from games details");
        const int version = args.value("version_index", 0);
        if (version < 0 || static_cast<unsigned>(version) > variants.size()) throw -32602;
        auto selected = std::make_shared<CFileItem>(*item);
        selected->SetProperty("game.webversion", version);
        if (action == "save_states" || args.contains("save_slot"))
        {
          using namespace KODI::GAME::XPORT;
          const auto platform = item->GetProperty("game.platform").asString();
          auto path = item->GetPath();
          auto core = item->GetProperty("snes.emulator").asString();
          auto mode = item->GetProperty("game.launchmode").asString();
          auto crc = item->GetProperty("n64.crc").asString();
          if (version)
          {
            const auto& other = variants[version - 1];
            path = other["path"].asString();
            core = other["emulator"].asString();
            mode = other["launchMode"].asString();
            crc = other["crc"].asString();
          }
          Json report = {{"game_id",id},{"version_index",version},{"slots",Json::array()},
                         {"load_in","unknown"}};
          if (core.empty() && platform == "Xbox")
          {
            report["load_in"] = "game";
            report["save_detected"] = HasNamedXboxSave(path);
          }
          else if (!core.empty() && !item->HasProperty("native.rom") &&
                   !item->GetProperty("native.standalone").asBoolean() &&
                   KODI::GAME::ResolveConsoleLaunch(path, core, mode,
                       [](const std::string& file) { return XFILE::CFile::Exists(file); }) &&
                   XFILE::CFile::Exists(core) && XFILE::CFile::Exists(path))
          {
            const auto state = FindWallSaves(path, platform, core, mode, crc);
            report["load_in"] = "emulator";
            report["save_detected"] = !state.slots.empty();
            for (const auto& slot : state.slots)
            {
              const bool direct = DirectSlot(state, slot.number);
              report["slots"].push_back({{"number",slot.number},{"modified",slot.modified},{"direct",direct}});
              if (direct && args.contains("save_slot") && args.at("save_slot").is_number_integer() &&
                  args.at("save_slot") == slot.number)
              {
                selected->SetProperty("game.webslot",slot.number);
                selected->SetProperty("game.webmodified",slot.modified);
              }
            }
          }
          if (action == "save_states") return report;
          if (!selected->HasProperty("game.webslot"))
            throw std::runtime_error("No direct resume for this slot. Check save_states before launching.");
        }
        CGUIMessage launch(WebPlayGame, 0, 0, 0, 0, selected);
        manager.SendThreadMessage(launch, WINDOW_PROGRAMS);
        Json queued = {{"status","queued"},{"game_id",id},{"version_index",version}};
        if (args.contains("save_slot")) queued["save_slot"] = args.at("save_slot");
        return queued;
      }
      Json attributes = Json::object();
      for (int i = GENRE; i < FIELD_COUNT; ++i)
      {
        if (IsYearRange(i)) continue;
        auto values = Values(*item, i);
        if (values.size() != 1 || values.front() != missing) attributes[keys[i]] = values;
      }
      Json versions = Json::array({item->GetPath()});
      Json choices = Json::array({{{"version_index", 0}, {"path", item->GetPath()},
                                   {"launcher", item->GetProperty("game.launchername").asString()}}});
      for (unsigned i = 0; variants.isArray() && i < variants.size(); ++i)
      {
        const auto path = variants[i]["path"].asString();
        versions.push_back(path);
        choices.push_back({{"version_index", i + 1}, {"path", path},
                           {"launcher", variants[i]["launcherName"].asString()}, {"method", variants[i]["method"].asString()}});
      }
      auto result = row(*item, playsFor(*item));
      result["attributes"] = std::move(attributes);
      result["version_paths"] = std::move(versions);
      result["versions"] = std::move(choices);
      return result;
    }
    if (action != "show_results" && !Matches(*item, filters)) continue;
    if (!sort.empty())
      ranked.push_back({item.get(), playsFor(*item)});
    else if ((diskTotal >= 0 || total >= offset) && results.size() < static_cast<size_t>(limit))
    {
      auto result = row(*item, playsFor(*item));
      if (action == "show_results") result["icon"] = item->GetArt("icon");
      results.push_back(std::move(result));
    }
    ++total;
  }
  if (!ranked.empty())
  {
    std::sort(ranked.begin(), ranked.end(), [&](const RankedGame& a, const RankedGame& b) {
      if (sort == "play_count" && a.plays.playCount != b.plays.playCount)
        return a.plays.playCount > b.plays.playCount;
      if (a.plays.lastPlayed != b.plays.lastPlayed)
        return a.plays.lastPlayed > b.plays.lastPlayed;
      return a.item->GetPath() < b.item->GetPath();
    });
    for (size_t i = offset; i < ranked.size() && results.size() < static_cast<size_t>(limit); ++i)
      results.push_back(row(*ranked[i].item, ranked[i].plays));
  }
  if (details) throw std::runtime_error("Game ID not found");
  return {{"total", diskTotal >= 0 ? diskTotal : total}, {"offset", offset}, {"games", results}};
}
#endif

void CGUIWindowPrograms::FormatItemLabels(CFileItemList& items, const LABEL_MASKS& masks)
{
  // These labels already include their display formatting. Keeping the sort state
  // lets a reopened, ordered collection reuse its order for the same sort request.
  if (IsGameCollection(items.GetPath()) &&
      std::all_of(items.begin(), items.end(),
                  [](const auto& item) { return item->IsLabelPreformatted(); }))
    return;
  CGUIMediaWindow::FormatItemLabels(items, masks);
}

bool CGUIWindowPrograms::GetFilteredItems(const std::string& filter, CFileItemList& items)
{
  const auto& filters = items.IsPath("consoles://library/snes/") ? m_snesFilters : m_gameFilters;
  if (items.GetProperty("wall.paged").asBoolean())
  {
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
    m_preview.Clear();
#endif
    // The unfiltered first page can retain the same items. Release their image
    // layouts before allocating the replacement page on a limited-memory title.
    for (const auto& previous : *m_vecItems)
      previous->FreeMemory(true);
#ifdef KODI_XODK_APPLICATION
    // The old layouts queue GL handles for deletion. Drain them on the GUI
    // thread before decoding the next page instead of waiting for ProcessSlow.
    if (KODI::GAME::IsGameWall(m_viewControl.GetCurrentControl()) &&
        CServiceBroker::GetAppMessenger()->IsProcessThread())
    {
      auto* gui = CServiceBroker::GetGUI();
      gui->GetLargeTextureManager().CleanupUnusedImages(true);
      gui->GetTextureManager().FreeUnusedTextures(0);
    }
#endif
    const auto platform = items.GetProperty("wall.platform").asString();
    auto query = filters;
    if (!filter.empty() && query[TITLE].empty()) query[TITLE] = {filter};
    const bool descending = m_guiState && m_guiState->GetSortOrder() == SortOrderDescending;
    const bool firstPage = !m_gamePageOffset && !descending && m_unfilteredItems->HasProperty("wall.total") &&
        std::all_of(query.begin(), query.end(), [](const auto& choices) { return choices.empty(); });
    auto db = firstPage ? nullptr : XFILE::CConsoleDirectory().OpenWallIndex();
    const int count = firstPage ? m_unfilteredItems->GetProperty("wall.total").asInteger() :
                                  db->Count(platform, false, query);
    m_gamePageOffset = std::min(m_gamePageOffset, count ? ((count - 1) / GameWallPageSize()) * GameWallPageSize() : 0);
    items.ClearItems();
    auto pageLink = [&](int offset, bool previous) {
      auto item = std::make_shared<CFileItem>(items.GetPath() + "?offset=" + std::to_string(offset), true);
      item->SetLabel(previous ? "Previous games" : "More games");
      item->SetProperty("wall.offset", offset);
      item->SetLabelPreformatted(true);
      item->SetSpecialSort(previous ? SortSpecialOnTop : SortSpecialOnBottom);
      item->SetArt("icon", "DefaultFolder.png");
      items.Add(item);
    };
    if (m_gamePageOffset) pageLink(m_gamePageOffset - GameWallPageSize(), true);
    if (firstPage)
    {
      for (const auto& item : *m_unfilteredItems)
        if (!item->m_bIsFolder) items.Add(item);
    }
    else
      ReadWallPage(*db, items, platform, descending, m_gamePageOffset, GameWallPageSize(), query);
    if (count > m_gamePageOffset + GameWallPageSize()) pageLink(m_gamePageOffset + GameWallPageSize(), false);
    if (!count && firstPage && items.IsPath("consoles://platforms/all/"))
    {
      auto get = std::make_shared<CFileItem>("consoles://platforms/get/", true);
      get->SetLabel("Get games");
      get->SetArt("icon", "DefaultAddonGame.png");
      items.Add(get);
    }
    m_vecItems->SetProperty("wall.total", count);
    m_vecItems->SetProperty("XboxMixedPlatforms", platform.empty() ? "true" : "false");
    return true;
  }
  const bool baseFiltered = CGUIMediaWindow::GetFilteredItems(filter, items);
  if (items.IsPath("consoles://platforms/get/"))
    return baseFiltered;
  const bool custom = !items.IsPath(GameSystemsPath) &&
      (items.IsPath("xboxgames://installed/") || URIUtils::IsProtocol(items.GetPath(), "consoles")) &&
      (std::any_of(filters.begin(), filters.end(), [](const auto& field) { return !field.empty(); }) ||
       std::any_of(items.begin(), items.end(), [](const auto& item) { return item->GetProperty("native.catalogonly").asBoolean(); }));
  if (custom && m_confirmedMatches && !baseFiltered && filter.empty())
  {
    CFileItemList result;
    for (const auto& item : items)
      if (item->IsParentFolder()) result.Add(item);
    result.Append(*m_confirmedMatches);
    items.ClearItems();
    items.Append(result);
  }
  else if (custom)
  {
    CFileItemList matches;
    for (const auto& item : items)
      if (item->IsParentFolder() || Matches(*item, filters)) matches.Add(item);
    items.ClearItems();
    items.Append(matches);
  }
  if (items.IsPath("consoles://platforms/all/") && items.IsEmpty() && filter.empty() &&
      std::all_of(filters.begin(), filters.end(), [](const auto& field) { return field.empty(); }))
  {
    auto get = std::make_shared<CFileItem>("consoles://platforms/get/", true);
    get->SetLabel("Get games");
    get->SetArt("icon", "DefaultAddonGame.png");
    items.Add(get);
  }
  std::string first;
  bool mixed = false;
  for (const auto& item : items)
  {
    if (item->m_bIsFolder) continue;
    const auto platform = item->GetProperty("game.platform").asString();
    if (first.empty()) first = platform;
    else if (first != platform) { mixed = true; break; }
  }
  m_vecItems->SetProperty("XboxMixedPlatforms", mixed ? "true" : "false");
  return baseFiltered || custom;
}

void CGUIWindowPrograms::EditGameFilters(bool quickTitle)
{
  auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
  if (!dialog)
    return;
  auto& filters = m_vecItems->IsPath("consoles://library/snes/") ? m_snesFilters : m_gameFilters;
  auto draft = filters;
  std::string term;
  if (quickTitle)
  {
    if (draft[TITLE].size() == 1)
      term = draft[TITLE].front();
    if (!CGUIKeyboardFactory::ShowAndGetInput(term, g_localizeStrings.Get(137), true))
      return;
    draft[TITLE].clear();
    if (!StringUtils::Trim(term).empty())
      draft[TITLE].push_back(term);
  }
  const auto platform = m_vecItems->GetProperty("wall.platform").asString();
  auto disk = m_vecItems->GetProperty("wall.paged").asBoolean() ? XFILE::CConsoleDirectory().OpenWallIndex() : nullptr;
  int focus = TITLE;
  for (;;)
  {
    const auto revision = m_libraryRevision;
    CFileItemList matches;
    int count = 0;
    const bool prepareCovers = !disk && draft != filters && m_guiState && KODI::GAME::IsGameWall(m_viewControl.GetCurrentControl());
    if (disk) count = disk->Count(platform, false, draft);
    else for (const auto& item : *m_unfilteredItems)
      if (!item->m_bIsFolder && Matches(*item, draft))
      {
        ++count;
        if (prepareCovers) matches.Add(item);
      }
    if (prepareCovers)
    {
      auto order = m_guiState->GetSortMethod();
      order.sortOrder = m_guiState->GetSortOrder();
      matches.Sort(order);
      // The modal loop gives the GUI one cover per frame. Keep texture
      // acquisition and release on the same thread as the Games wall.
      for (int i = 0; i < std::min(15, count); ++i)
      {
        auto path = matches[i]->GetArt(matches[i]->HasArt("wall") ? "wall" : "icon");
        if (!path.empty())
          m_filterCoverPaths.push_back(std::move(path));
      }
    }
    dialog->Reset();
    if (quickTitle)
    {
      if (!count && !term.empty())
      {
        FinishFilterCovers(false);
        KODI::MESSAGING::HELPERS::ShowOKDialogText(137, StringUtils::Format("{} (0)", term));
        return;
      }
      FinishFilterCovers(revision == m_libraryRevision);
      focus = FIELD_COUNT;
    }
    else
    {
      dialog->SetHeading(39332);
      for (int i = TITLE; i < FIELD_COUNT; ++i)
        dialog->Add(GameFilterLabel(i) + "   " + Describe(draft[i]));
      dialog->Add(StringUtils::Format(g_localizeStrings.Get(39337), count));
      dialog->Add(g_localizeStrings.Get(13007));
      dialog->SetSelected(focus);
      dialog->Open();
      FinishFilterCovers(dialog->IsConfirmed() && dialog->GetSelectedItem() == FIELD_COUNT &&
                         revision == m_libraryRevision);
      if (!dialog->IsConfirmed())
        return;
      focus = dialog->GetSelectedItem();
    }
    if (focus == FIELD_COUNT)
    {
      m_gamePageOffset = 0;
      filters = draft;
      if (prepareCovers && revision == m_libraryRevision)
      {
        m_confirmedMatches = std::make_unique<CFileItemList>();
        m_confirmedMatches->Assign(matches);
      }
      OnFilterItems("");
      m_confirmedMatches = nullptr;
      if (quickTitle && !m_vecItems->IsEmpty())
        m_viewControl.SetSelectedItem(0);
      m_focusAfterFilter = true;
      return;
    }
    if (focus == FIELD_COUNT + 1)
    {
      draft = {};
      focus = TITLE;
      continue;
    }
    if (focus < TITLE || focus >= FIELD_COUNT)
      return;
    EditField(*dialog, focus, draft, *m_unfilteredItems, disk.get(), platform);
  }
}

bool CGUIWindowPrograms::OnMessage(CGUIMessage& message)
{
#ifdef KODI_XODK_APPLICATION
  if (message.GetMessage() == WebPlayGame && message.GetItem())
  {
    LaunchLibraryGame(std::static_pointer_cast<CFileItem>(message.GetItem()), false, message.GetParam1() != 0);
    return true;
  }
#endif
  switch ( message.GetMessage() )
  {
  case GUI_MSG_WINDOW_DEINIT:
    {
      FinishFilterCovers(false);
      ReleasePickerCovers();
#ifdef KODI_XODK_APPLICATION
      ReleaseWallSizes();
      // PreviousWindow can omit the destination. The manager checks the actual
      // window on its next frame and drops the collection outside Home or Games.
      LeaveGameCollection(message.GetParam1() == WINDOW_HOME || message.GetParam1() == 0);
#else
      ClearGameCollectionSnapshot();
#endif
      m_focusAfterFilter = false;
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
      StopGameplayBrowser();
      m_saveBookmark.reset();
#endif
#ifdef KODI_XODK_APPLICATION
      m_resizingWall = false;
      SetProperty("WallResizing", {});
      if (m_badges) m_badges->stop = true;
      m_badgeFirst.reset();
#endif
      m_overviewPath.clear();
      m_gameOverview.reset();
      SetProperty("XboxGameOverview", {});
      if (m_thumbLoader.IsLoading())
        m_thumbLoader.StopThread();
    }
    break;

  case GUI_MSG_WINDOW_INIT:
    {
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
      const auto settings = CServiceBroker::GetSettingsComponent()->GetSettings();
      m_autoPreview = settings->GetBool("gamesgeneral.previews");
      // One shared Estuary glyph, never a texture lookup per tile or frame.
      m_saveBookmark = CTexture::LoadFromFile(
          "special://xbmc/addons/skin.estuary/media/osd/fullscreen/buttons/bookmarks.png");
#endif
      m_dlgProgress = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogProgress>(WINDOW_DIALOG_PROGRESS);

      if (IsGameCollection(message.GetStringParam(0)) || message.GetStringParam(0) == GameSystemsPath)
        m_vecItems->SetPath(message.GetStringParam(0));
      // is this the first time accessing this window?
      if (m_vecItems->GetPath() == "?" && message.GetStringParam().empty())
        message.SetStringParam(CMediaSourceSettings::GetInstance().GetDefaultSource("programs"));

      return CGUIMediaWindow::OnMessage(message);
    }
  break;

  case GUI_MSG_CLICKED:
    {
#ifdef _XBOX
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
      if (message.GetSenderId() == 639 && m_viewControl.GetCurrentControl() == 562)
      {
        ChangeCoverSize(0);
        return true;
      }
      if (message.GetSenderId() == 636 && IsGameCollection(m_vecItems->GetPath()))
      {
        StartGameplayBrowser();
        return true;
      }
      if (message.GetSenderId() == 635 && IsGameCollection(m_vecItems->GetPath()))
      {
        m_preview.Clear();
        AuditGameMedia(*m_vecItems);
        return true;
      }
#endif
      if (message.GetSenderId() == CONTROL_BTNSORTASC && m_vecItems->GetProperty("wall.paged").asBoolean() && m_guiState)
      {
        m_guiState->SetNextSortOrder();
        m_gamePageOffset = 0;
        OnFilterItems(GetProperty("filter").asString());
        return true;
      }
      if (message.GetSenderId() == 19 && (m_vecItems->IsPath("xboxgames://installed/") || URIUtils::IsProtocol(m_vecItems->GetPath(), "consoles")))
      {
        EditGameFilters();
        return true;
      }
      if (message.GetSenderId() == 634 && KODI::GAME::IsGameWall(m_viewControl.GetCurrentControl()) &&
          (URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames") || URIUtils::IsProtocol(m_vecItems->GetPath(), "consoles")))
      {
        auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
        if (!dialog)
          return true;
        std::map<char, int> firstItem;
        char current = '#';
        for (int i = 0; i < m_vecItems->Size(); ++i)
        {
          const auto& item = (*m_vecItems)[i];
          if (item->m_bIsFolder)
            continue;
          const auto& title = item->GetLabel();
          const char c = title.empty() ? '#' : title.front();
          const char initial = c >= 'a' && c <= 'z' ? c - 'a' + 'A' :
                               c >= 'A' && c <= 'Z' ? c : '#';
          firstItem.emplace(initial, i);
          if (i == m_viewControl.GetSelectedItem())
            current = initial;
        }
        const bool paged = m_vecItems->GetProperty("wall.paged").asBoolean();
        if (paged)
        {
          firstItem.clear();
          int pos = 0;
          auto disk = XFILE::CConsoleDirectory().OpenWallIndex();
          disk->OrderedTitles(m_vecItems->GetProperty("wall.platform").asString(), m_gameFilters,
                              m_guiState && m_guiState->GetSortOrder() == SortOrderDescending,
                              [&](const auto& title, const auto&) {
            char c = title.empty() ? '#' : title.front();
            if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
            firstItem.emplace(c >= 'A' && c <= 'Z' ? c : '#', pos++);
            return true;
          });
        }
        if (firstItem.empty())
          return true;
        dialog->Reset();
        dialog->SetHeading(39331);
        std::vector<int> targets;
        for (const auto& [letter, index] : firstItem)
        {
          dialog->Add(std::string(1, letter));
          targets.push_back(index);
        }
        dialog->SetSelected(std::string(1, current));
        dialog->Open();
        const int selected = dialog->GetSelectedItem();
        if (dialog->IsConfirmed() && selected >= 0 && static_cast<size_t>(selected) < targets.size())
        {
          SET_CONTROL_FOCUS(m_viewControl.GetCurrentControl(), 0);
          int target = targets[selected];
          if (paged)
          {
            m_gamePageOffset = (target / GameWallPageSize()) * GameWallPageSize();
            OnFilterItems("");
            target = target % GameWallPageSize() + (m_gamePageOffset ? 1 : 0);
          }
          m_viewControl.SetSelectedItem(target);
        }
        return true;
      }
      if (message.GetSenderId() == 632 && URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames"))
      {
        BrowseXboxGameSaves();
        return true;
      }
#ifdef KODI_XODK_APPLICATION
      if (message.GetSenderId() == 638)
      {
        const int i = m_viewControl.GetSelectedItem();
        if (i >= 0 && i < m_vecItems->Size() && m_vecItems->Get(i)->HasProperty("native.secondary"))
          LaunchLibraryGame(m_vecItems->Get(i), true, true);
        return true;
      }
      if (message.GetSenderId() == 637 && IsGameCollection(m_vecItems->GetPath()))
      {
        if (KODI::Xbox::NativePorts::CheckForUpdates())
        {
          int count = 0;
          for (const auto& item : *m_unfilteredItems)
          {
            KODI::Xbox::NativePorts::RefreshStatus(*item);
            if (item->GetProperty("native.availability").asString() == "Update available") ++count;
          }
          if (count && CGUIDialogYesNo::ShowAndGetInput("Game updates", fmt::format("{} available in this collection. Show updated games?", count)))
          {
            if (m_vecItems->IsPath("consoles://platforms/get/"))
              Update("consoles://platforms/all/");
            m_gameFilters = {};
            m_gameFilters[AVAILABILITY] = {"Update available"};
          }
          if (!count) KODI::MESSAGING::HELPERS::ShowOKDialogText("Game updates", "No catalog updates found in this collection.");
          OnFilterItems("");
        }
        return true;
      }
#endif
      if (message.GetSenderId() == 629 && m_vecItems->IsPath("consoles://library/snes/"))
      {
        m_vecItems->RemoveDiscCache(WINDOW_PROGRAMS);
        m_vecItems->RemoveDiscCache(SnesIndexCache);
        Update("consoles://library/snes/");
        return true;
      }
      if (message.GetSenderId() == 629 && m_dlgProgress &&
          (m_vecItems->IsPath("xboxgames://installed/") || IsGameCollection(m_vecItems->GetPath())))
      {
        const auto scan = ScanXboxGameMetadata(*m_dlgProgress);
        if (scan == XboxGameScanResult::Completed)
        {
          XFILE::CXboxGamesDirectory::InvalidateCache();
          CFileItemList snes("consoles://library/snes/");
          snes.RemoveDiscCache(SnesIndexCache);
          CFileItemList nes("consoles://library/nes/");
          nes.RemoveDiscCache(NesIndexCache);
          CFileItemList n64("consoles://library/n64/");
          n64.RemoveDiscCache(N64IndexCache);
          Update(std::string(m_vecItems->GetPath()));
        }
        else if (scan == XboxGameScanResult::Failed)
        {
          CLog::Log(LOGERROR, "Xbox Games could not update the profile metadata database");
          KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Could not update the game library.");
        }
        return true;
      }
#endif
      if (m_viewControl.HasControl(message.GetSenderId()))  // list/thumb control
      {
        int iAction = message.GetParam1();
        int iItem = m_viewControl.GetSelectedItem();
        if (URIUtils::IsProtocol(m_vecItems->GetPath(), "consoles") &&
            (iAction == ACTION_SELECT_ITEM || iAction == ACTION_MOUSE_LEFT_CLICK) &&
            iItem >= 0 && iItem < m_vecItems->Size() && !(*m_vecItems)[iItem]->m_bIsFolder)
        {
          OnPlayMedia(iItem);
          return true;
        }
        if (iAction == ACTION_PLAYER_PLAY)
        {
          OnPlayMedia(iItem);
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

#ifdef KODI_XODK_APPLICATION
// Extra XPort launchers consume an absolute ROM path. Keep indexed routes intact,
// including CoinOPS pointers and IDs, and never change web version indices.
static CVariant WallLaunchers(const CFileItem& item)
{
  auto choices = item.GetProperty("game.other");
  if (item.GetProperty("snes.emulator").asString().empty() || item.HasProperty("native.rom"))
    return choices;

  CXBMCTinyXML config;
  if (!config.LoadFile("special://profile/game-emulators.xml") || !config.RootElement())
  {
    config.Clear();
    config.LinkEndChild(new TiXmlElement("emulators"));
  }

  // Extend only the in-memory list. These choices are never preferred by
  // default and never apply to web launches or empty CoinOPS markers.
  namespace xp = KODI::GAME::XPORT;
  const auto& path = item.GetPath();
  const auto* extra = xp::InstalledRoute(item.GetProperty("game.platform").asString(),
                                         URIUtils::GetFileName(path));
  struct __stat64 info{};
  if (extra && xp::Local(path) && path.size() < 99 &&
      !XFILE::CFile::Stat(path, &info) && info.st_size > 0)
  {
    for (char drive : {'E', 'F', 'G'})
    {
      const auto core = std::string(1, drive) +
          ":\\Apps\\Xbmc-Emustation\\emustation\\emulators\\" + extra->folder + "\\default.xbe";
      if (!XFILE::CFile::Exists(core) || xp::Fingerprint(core) != extra->header)
        continue;
      const auto ini = xp::Standalone(core);
      if (ini.empty() || !XFILE::CFile::Exists(ini))
        continue;
      if (std::string(extra->folder) == "amiga" &&
          xp::ArchiveMember(xp::ZipHeader(path), ".adf").empty())
        continue;
      auto* alternate = new TiXmlElement("emulator");
      alternate->SetAttribute("platform", extra->platform);
      alternate->SetAttribute("name", std::string(extra->label) + " (XBMC-Emustation)");
      alternate->SetAttribute("path", core);
      alternate->SetAttribute("extensions", ".zip");
      config.RootElement()->LinkEndChild(alternate);
      break;
    }
  }
  for (auto* row = config.RootElement()->FirstChildElement("emulator"); row;
       row = row->NextSiblingElement("emulator"))
  {
    const auto* platform = row->Attribute("platform");
    const auto* core = row->Attribute("path");
    const auto* name = row->Attribute("name");
    const auto* extensions = row->Attribute("extensions");
    if (!platform || !core || !name || !extensions ||
        item.GetProperty("game.platform").asString() != platform ||
        !URIUtils::HasExtension(item.GetPath(), extensions) ||
        !URIUtils::HasExtension(core, ".xbe"))
      continue;
    const auto* requiredMarker = row->Attribute("marker");
    if ((requiredMarker && !StringUtils::EqualsNoCase(requiredMarker, item.GetPath())) ||
        !XFILE::CFile::Exists(core))
      continue;
    const auto* mode = row->Attribute("mode");
    const bool relativePointer = mode && StringUtils::EqualsNoCase(mode, "pointer-relative");
    const bool pointer = relativePointer || (mode && StringUtils::EqualsNoCase(mode, "pointer"));
    const bool cartridge = mode && StringUtils::EqualsNoCase(mode, "surreal64");
    const bool disc = mode && StringUtils::EqualsNoCase(mode, "psx-disc");
    const bool arcade = mode && StringUtils::StartsWith(mode, "mame2026:");
    if (mode && !pointer && !cartridge && !disc && !arcade && !StringUtils::EqualsNoCase(mode, "absolute"))
      continue;
    std::string rom = item.GetPath();
    std::string cartridgeCRC;
    if (arcade)
    {
      if (!requiredMarker || !StringUtils::EqualsNoCase(platform, "Arcade") ||
          !URIUtils::HasExtension(rom, ".zip") ||
          !StringUtils::EqualsNoCase(URIUtils::GetFileName(core), "MAMEoX.xbe"))
        continue;
      rom = URIUtils::AddFileToFolder(URIUtils::GetDirectory(core), "roms", URIUtils::GetFileName(rom));
      if (!XFILE::CFile::Exists(rom)) continue;
    }
    if (disc)
    {
      if (!StringUtils::EqualsNoCase(platform, "PlayStation") ||
          !URIUtils::HasExtension(rom, ".zip") ||
          !StringUtils::StartsWithNoCase(URIUtils::GetFileName(rom), "PSX_"))
        continue;
      URIUtils::RemoveExtension(rom);
      rom = KODI::GAME::ResolveDiscImage(rom, [](const std::string& file) {
        return XFILE::CFile::Exists(file);
      });
      if (rom.empty()) continue;
    }
    if (cartridge)
    {
      // A CoinOPS marker and an installed Surreal64 cartridge may have different names.
      // Only a per-marker mapping with an explicit cartridge identity is valid.
      const auto* marker = row->Attribute("marker");
      const auto* payload = row->Attribute("payload");
      const auto* identity = row->Attribute("crc");
      if (!marker || !payload || !identity || !StringUtils::EqualsNoCase(platform, "Nintendo 64") ||
          !StringUtils::EqualsNoCase(marker, rom) || !XFILE::CFile::Exists(payload))
        continue;
      cartridgeCRC = identity;
      if (cartridgeCRC.size() != 8 || cartridgeCRC.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
        continue;
      rom = payload;
    }
    if (pointer)
    {
      // game.txt belongs to this particular CoinOPS installation.
      if (!StringUtils::EqualsNoCase(URIUtils::GetDirectory(core),
                                     URIUtils::GetDirectory(item.GetProperty("snes.emulator").asString())))
        continue;
      if (const auto* marker = row->Attribute("marker"))
      {
        const auto* payload = row->Attribute("payload");
        if (!payload || !StringUtils::EqualsNoCase(marker, rom) || !XFILE::CFile::Exists(payload))
          continue;
        rom = payload;
      }
      const auto dir = URIUtils::GetDirectory(core);
      if (relativePointer && !StringUtils::StartsWithNoCase(rom, dir)) continue;
      if ((relativePointer ? 3 + rom.size() - dir.size() : rom.size()) >= 99) continue;
    }
    bool duplicate = StringUtils::EqualsNoCase(item.GetProperty("snes.emulator").asString(), core);
    for (unsigned i = 0; choices.isArray() && i < choices.size(); ++i)
      if (StringUtils::EqualsNoCase(choices[i]["emulator"].asString(), core) &&
          StringUtils::EqualsNoCase(choices[i]["path"].asString(), rom))
        duplicate = true;
    if (duplicate) continue;
    CVariant route(CVariant::VariantTypeObject);
    route["path"] = rom;
    route["method"] = "Emulated";
    route["emulator"] = core;
    route["launcherName"] = name;
    route["launchMode"] = cartridge ? "surreal64" : ((pointer || arcade) ? mode : "absolute");
    if (cartridge) route["crc"] = cartridgeCRC;
    route["preferred"] = row->Attribute("preferred") &&
                         StringUtils::EqualsNoCase(row->Attribute("preferred"), "true");
    if (!choices.isArray()) choices = CVariant(CVariant::VariantTypeArray);
    choices.push_back(route);
  }
  return choices;
}
#endif

void CGUIWindowPrograms::GetContextButtons(int itemNumber, CContextButtons &buttons)
{
  if (itemNumber < 0 || itemNumber >= m_vecItems->Size())
    return;
  CFileItemPtr item = m_vecItems->Get(itemNumber);
  if (item)
  {
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
    if (IsGameCollection(m_vecItems->GetPath()) && !item->m_bIsFolder)
    {
      if (CanChooseEmulator(*item))
        buttons.Add(CONTEXT_BUTTON_PLAY_PART, "Launch with");
      if (item->HasProperty("native.secondary"))
        buttons.Add(CONTEXT_BUTTON_PLAY_OTHER, item->GetProperty("native.secondary").asString());
      if (item->GetProperty("native.availability").asString() == "Update available")
        buttons.Add(CONTEXT_BUTTON_ACTIVATE, "Install game update");
      else if (item->GetProperty("native.unmanaged").asBoolean())
        buttons.Add(CONTEXT_BUTTON_ACTIVATE, "Install catalog version");
      buttons.Add(CONTEXT_BUTTON_SET_ART, 39443);
      buttons.Add(CONTEXT_BUTTON_REFRESH_THUMBS, 39444);
    }
#endif
#ifdef _XBOX
    if ((URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames") || URIUtils::HasExtension(item->GetPath(), ".xbe")) && !item->m_bIsFolder)
    {
      buttons.Add(CONTEXT_BUTTON_INFO, 14116);
      buttons.Add(CONTEXT_BUTTON_NAVIGATE, 39323);
    }
    else if (m_vecItems->GetContent() == "games" && !item->m_bIsFolder)
      buttons.Add(CONTEXT_BUTTON_INFO, 14116);
#endif
    if ( m_vecItems->IsVirtualDirectoryRoot() || m_vecItems->GetPath() == "sources://programs/" )
    {
      CGUIDialogContextMenu::GetContextButtons("programs", item, buttons);
    }
  }
  CGUIMediaWindow::GetContextButtons(itemNumber, buttons);
}

bool CGUIWindowPrograms::OnContextButton(int itemNumber, CONTEXT_BUTTON button)
{
  CFileItemPtr item = (itemNumber >= 0 && itemNumber < m_vecItems->Size()) ? m_vecItems->Get(itemNumber) : CFileItemPtr();

#ifdef _XBOX
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
  if (button == CONTEXT_BUTTON_PLAY_PART && item && IsGameCollection(m_vecItems->GetPath()) &&
      !item->GetProperty("snes.emulator").asString().empty())
  {
    LaunchLibraryGame(item, true, true);
    return true;
  }
  if (button == CONTEXT_BUTTON_PLAY_OTHER && item && item->HasProperty("native.secondary"))
  {
    LaunchLibraryGame(item, true, true);
    return true;
  }
  if (button == CONTEXT_BUTTON_ACTIVATE && item && (item->GetProperty("native.availability").asString() == "Update available" || item->GetProperty("native.unmanaged").asBoolean()))
  {
    KODI::Xbox::NativePorts::Activate(*item, true);
    KODI::Xbox::NativePorts::RefreshStatus(*item);
    OnFilterItems("");
    return true;
  }
  if (item && !item->m_bIsFolder && IsGameCollection(m_vecItems->GetPath()) &&
      (button == CONTEXT_BUTTON_SET_ART || button == CONTEXT_BUTTON_REFRESH_THUMBS))
  {
    m_preview.Clear();
    RepairGamePreviews(*item, *m_vecItems, button == CONTEXT_BUTTON_REFRESH_THUMBS);
    m_preview.Clear();
    return true;
  }
#endif
  if (button == CONTEXT_BUTTON_NAVIGATE && item && !item->m_bIsFolder &&
      (URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames") || URIUtils::HasExtension(item->GetPath(), ".xbe")))
  {
    ShowXboxGameSaves(*item);
    return true;
  }
  if (button == CONTEXT_BUTTON_INFO && item && (m_vecItems->GetContent() == "games" || URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames") || URIUtils::HasExtension(item->GetPath(), ".xbe")))
  {
    OnItemInfo(itemNumber);
    return true;
  }
#endif
  if (CGUIDialogContextMenu::OnContextButton("programs", item, button))
  {
    Update("");
    return true;
  }
  return CGUIMediaWindow::OnContextButton(itemNumber, button);
}

bool CGUIWindowPrograms::OnAddMediaSource()
{
  return CGUIDialogMediaSource::ShowAndAddMediaSource("programs");
}

void CGUIWindowPrograms::OnPrepareFileItems(CFileItemList& items)
{
  CGUIMediaWindow::OnPrepareFileItems(items);
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
  items.SetProperty("XboxMediaAudit", IsGameCollection(items.GetPath()) && !items.IsPath("consoles://platforms/get/"));
#endif
  if ((IsGameCollection(items.GetPath()) || items.IsPath(GameSystemsPath)) && items.Size() && items[0]->IsParentFolder())
    items.Remove(0);
  if (!items.IsPath("sources://programs/") ||
      (!items.IsEmpty() && m_guiState->DisableAddSourceButtons()))
    return;

  auto add = std::make_shared<CFileItem>(g_localizeStrings.Get(1026));
  add->SetPath("add");
  add->m_bIsFolder = true;
  add->SetLabelPreformatted(true);
  add->SetArt("icon", "DefaultAddSource.png");
  add->SetSpecialSort(SortSpecialOnBottom);
  items.Add(add);
}

void CGUIWindowPrograms::FinishFilterCovers(bool showResults)
{
  for (size_t i = 0; i < m_preparedFilterCovers; ++i)
  {
    if (showResults)
      m_pickerCovers.push_back(std::move(m_filterCoverPaths[i]));
    else
      CServiceBroker::GetGUI()->GetLargeTextureManager().ReleaseImage(m_filterCoverPaths[i]);
  }
  m_filterCoverPaths.clear();
  m_preparedFilterCovers = 0;
}

void CGUIWindowPrograms::ReleasePickerCovers()
{
  for (const auto& path : m_pickerCovers)
    CServiceBroker::GetGUI()->GetLargeTextureManager().ReleaseImage(path);
  m_pickerCovers.clear();
  m_heldCollection.clear();
}

void CGUIWindowPrograms::DoRender()
{
  CGUIMediaWindow::DoRender();
#ifdef KODI_XODK_APPLICATION
  WarmWallSizes();
#endif
  // Wall textures are deleted when their last user releases them. Let the new
  // wall acquire its references before releasing the picker's references.
  if (!m_pickerCovers.empty() && !m_vecItems->IsPath(GameSystemsPath))
  {
    // Filmstrip sits between Wall and List. Keep the same bounded set
    // through both views unless the preview needs the memory.
    const int view = m_viewControl.GetCurrentControl();
    KODI::MEMORY::MemoryStatus memory{};
    KODI::MEMORY::GetMemoryStatus(&memory);
    if ((view != 50 && view != 563) || memory.availPhys < 10 * 1024 * 1024)
      ReleasePickerCovers();
  }
}

void CGUIWindowPrograms::HoldVisibleWallCovers()
{
#ifdef KODI_XODK_APPLICATION
  if (m_resizingWall || CServiceBroker::GetPeripherals().IsTriggerDown())
    return;
#endif
  if (!KODI::GAME::IsGameWall(m_viewControl.GetCurrentControl()))
    return;
  auto* wall = dynamic_cast<CGUIBaseContainer*>(GetControl(m_viewControl.GetCurrentControl()));
  if (!wall)
    return;

  KODI::MEMORY::MemoryStatus memory{};
  KODI::MEMORY::GetMemoryStatus(&memory);
  if (memory.availPhys < 12 * 1024 * 1024)
    return;

  auto& textures = CServiceBroker::GetGUI()->GetLargeTextureManager();
  if (KODI::MEMORY::TitleMemoryBudget(memory) <= 64 * 1024 * 1024)
    return;
  auto& skin = CSkinSettings::GetInstance();
  const auto& size = skin.GetString(skin.TranslateString("XboxGameCoverSize"));
  const bool dense = m_vecItems->GetLabel() == "Super Nintendo" ||
                     m_vecItems->GetLabel() == "Nintendo 64";
  m_heldCollection = m_vecItems->GetPath();
  // Probe the same keys as XboxGamePlatform.xml. Never read a file on Back.
  const int limit = size == "small" ? 140 : size == "large" ? 35 : size == "xlarge" ? 16 : 54;
  for (int i = 0; i < limit; ++i)
  {
    const auto item = wall->GetListItem(i, INFOFLAG_LISTITEM_POSITION);
    if (!item)
      break;
    auto path = item->GetArt("wall");
    if (path.empty())
      path = item->GetArt("icon");
    // GUIInfoManager synthesizes the sized ListItem.Art values at lookup.
    if (size == "small" || size == "large")
    {
      if (StringUtils::StartsWith(path, "image://gamewall@"))
        path = CURL(path).GetHostName();
      if (URIUtils::IsDOSPath(path) && URIUtils::HasExtension(path, ".png|.jpg|.jpeg|.tbn"))
        path = CTextureUtils::GetWrappedImageURL(path, size == "large" ? "largegamewall" :
                                                dense ? "densegamewall" : "compactgamewall");
    }
    CTextureArray texture;
    if (!path.empty() && textures.GetImage(path, texture, false, false) && texture.size() == 1)
    {
      textures.GetImage(path, texture, true, false);
      m_pickerCovers.push_back(path);
    }
  }
  CLog::Log(LOGDEBUG, "Games held {} visible covers for {}", m_pickerCovers.size(), size);
}

bool CGUIWindowPrograms::Update(const std::string &strDirectory, bool updateFilterPath /* = true */)
{
  if (m_thumbLoader.IsLoading())
    m_thumbLoader.StopThread();

#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
  if (!m_gameplayOrder.empty())
    StopGameplayBrowser();
#endif
  m_gamePageOffset = 0;
  ++m_libraryRevision;
#ifdef KODI_XODK_APPLICATION
  ReleaseWallSizes();
#endif
  m_confirmedMatches.reset();
  if (!m_vecItems->IsPath(GameSystemsPath) || !StringUtils::EqualsNoCase(strDirectory, m_heldCollection))
    ReleasePickerCovers();
  if (strDirectory == GameSystemsPath && IsGameCollection(m_vecItems->GetPath()))
  {
    HoldVisibleWallCovers();
    RememberGameCollectionOrder(*m_vecItems);
  }
  if (m_vecItems->IsPath(GameSystemsPath) && IsGameCollection(strDirectory))
    m_gameFilters = {};
  std::string restore;
  if (URIUtils::IsProtocol(strDirectory, "consoles"))
  {
#ifdef KODI_XODK_APPLICATION
    if (!IsGameCollection(strDirectory))
#endif
    {
      CFileItemList transient(strDirectory);
      transient.RemoveDiscCache(WINDOW_PROGRAMS);
    }
    CXBMCTinyXML doc;
    if (doc.LoadFile(SnesReturnFile) && doc.RootElement())
    {
      const auto* root = doc.RootElement();
      if (const char* rom = root->Attribute("rom"))
        restore = rom;
      auto& savedFilters = strDirectory == "consoles://library/snes/" ? m_snesFilters : m_gameFilters;
      savedFilters = {};
      for (auto* choice = root->FirstChildElement("choice"); choice; choice = choice->NextSiblingElement("choice"))
      {
        int field = -1;
        if (choice->QueryIntAttribute("field", &field) == TIXML_SUCCESS && field >= 0 &&
            field < FIELD_COUNT && choice->GetText())
          savedFilters[field].push_back(choice->GetText());
      }
    }
  }
  if (restore.empty() && !m_randomGame.empty() && IsGameCollection(strDirectory))
    restore = std::move(m_randomGame);
  m_randomGame.clear();
  const auto start = std::chrono::steady_clock::now();
  // The old wall keeps rendering behind the busy dialog while the next
  // folder is listed. Warming its other sizes then read about 57 covers from
  // disk and made Back from a 2,175-game console wait 11 s for Consoles.
  m_listing = true;
  const bool listed = CGUIMediaWindow::Update(strDirectory, updateFilterPath);
  m_listing = false;
  if (!listed)
    return false;

  // Name where B goes. Opened straight from elsewhere, it returns there instead.
  SetProperty("XboxBack", StringUtils::StartsWith(m_vecItems->GetPath(), "consoles://platforms/") &&
                                  !m_vecItems->IsPath(GameSystemsPath) &&
                                  !URIUtils::PathEquals(m_vecItems->GetPath(), m_startDirectory, true)
                              ? "Consoles" : GetProperty("XboxBack").asString());

  if (URIUtils::IsProtocol(strDirectory, "xboxgames") || IsGameCollection(strDirectory))
  {
    MM_STATISTICS memory{};
    memory.Length = sizeof(memory);
    if (MmQueryStatistics(&memory) == STATUS_SUCCESS)
    {
      const auto pageKiB = PAGE_SIZE / 1024;
      CLog::Log(LOGNOTICE, "Xbox Games view ready in {} ms: {} entries, {} KiB available",
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count(),
                m_vecItems->Size(), memory.AvailablePages * pageKiB);
    }
  }

#ifdef KODI_XODK_APPLICATION
  // Present the new collection before decoding an entire cold wall.
  if (IsGameCollection(strDirectory) && m_viewControl.GetCurrentControl() == 562)
  {
    m_resizingWall = true;
    SetProperty("WallResizing", "true");
  }
#endif
  if (!restore.empty())
  {
    if (m_vecItems->GetProperty("wall.paged").asBoolean())
    {
      auto db = XFILE::CConsoleDirectory().OpenWallIndex();
      const int index = db->Position(restore, m_vecItems->GetProperty("wall.platform").asString(),
          m_gameFilters, m_guiState && m_guiState->GetSortOrder() == SortOrderDescending);
      if (index >= GameWallPageSize())
      {
        m_gamePageOffset = index / GameWallPageSize() * GameWallPageSize();
        OnFilterItems("");
      }
    }
    m_restoreSelection = restore;
    m_viewControl.SetSelectedItem(restore);
    XFILE::CFile::Delete(SnesReturnFile);
  }
  m_overviewPath.clear();
  m_gameOverview.reset();
  SetProperty("XboxGameOverview", {});
#ifdef _XBOX
  // The native game list supplies its own covers. Let the view load visible
  // artwork instead of caching every installed game's image on entry.
  if (!URIUtils::IsProtocol(strDirectory, "xboxgames") && !URIUtils::IsProtocol(strDirectory, "consoles"))
#endif
    m_thumbLoader.Load(*m_vecItems);
  return true;
}

bool CGUIWindowPrograms::OnClick(int iItem, const std::string& player)
{
  if (iItem >= 0 && iItem < m_vecItems->Size() &&
      (*m_vecItems)[iItem]->IsPath(std::string(GameSystemsPath) + "random/"))
  {
    // Surprise me: open a random game's console with that game selected.
    if (auto db = XFILE::CConsoleDirectory().OpenWallIndex(false))
    {
      const auto [platform, path] = db->Random();
      if (!path.empty())
      {
        m_randomGame = path;
        Update(std::string(GameSystemsPath) + "system/" + CURL::Encode(platform) + "/");
      }
    }
    return true;
  }
  if (iItem >= 0 && iItem < m_vecItems->Size() && (*m_vecItems)[iItem]->HasProperty("wall.offset"))
  {
    const int offset = (*m_vecItems)[iItem]->GetProperty("wall.offset").asInteger();
    const bool forward = offset > m_gamePageOffset;
    m_gamePageOffset = offset;
    OnFilterItems(GetProperty("filter").asString());
    m_viewControl.SetSelectedItem(forward ? 1 : std::max(0, m_vecItems->Size() - 2));
    return true;
  }
  return CGUIMediaWindow::OnClick(iItem, player);
}

bool CGUIWindowPrograms::OnPlayMedia(int iItem, const std::string&)
{
  if ( iItem < 0 || iItem >= m_vecItems->Size() ) return false;
  CFileItemPtr pItem = m_vecItems->Get(iItem);

#ifdef HAS_OPTICAL_DRIVE
  if (pItem->IsDVD())
    return MEDIA_DETECT::CAutorun::PlayDiscAskResume(m_vecItems->Get(iItem)->GetPath());
#endif

  if (pItem->m_bIsFolder) return false;

#ifdef _XBOX
  return LaunchLibraryGame(pItem, true);
#else
  return false;
#endif
}

bool CGUIWindowPrograms::LaunchLibraryGame(const CFileItemPtr& pItem, bool fromWall, bool changeVersion)
{
#ifdef _XBOX
  auto path = pItem->GetPath();
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
  // Context actions can enter the modal picker without passing through OnPlayMedia.
  m_preview.Clear();
#endif
#ifdef KODI_XODK_APPLICATION
  auto emulator = pItem->GetProperty("snes.emulator").asString();
  auto launchMode = pItem->GetProperty("game.launchmode").asString();
  auto crc = pItem->GetProperty("n64.crc").asString();
  const auto variants = fromWall && !pItem->HasProperty("game.webversion")
                            ? WallLaunchers(*pItem) : pItem->GetProperty("game.other");
  auto saveReturn = [&] {
    CXBMCTinyXML doc;
    auto* root = new TiXmlElement("snes");
    doc.LinkEndChild(root);
    root->SetAttribute("rom", pItem->GetPath().c_str());
    if (fromWall && IsGameCollection(m_vecItems->GetPath()))
      root->SetAttribute("collection", m_vecItems->IsPath("consoles://platforms/get/") ? "consoles://platforms/all/" : m_vecItems->GetPath().c_str());
    for (int field = 0; !m_vecItems->IsPath("consoles://platforms/get/") && field < FIELD_COUNT; ++field)
      for (const auto& value : m_gameFilters[field])
      {
        if (field == AVAILABILITY && pItem->GetProperty("native.catalogonly").asBoolean()) continue;
        auto* choice = new TiXmlElement("choice");
        choice->SetAttribute("field", field);
        choice->LinkEndChild(new TiXmlText(value.c_str()));
        root->LinkEndChild(choice);
      }
    return doc.SaveFile(SnesReturnFile);
  };
  if (changeVersion && pItem->GetProperty("native.standalone").asBoolean() &&
      pItem->GetProperty("native.availability").asString() == "Update available")
  {
    KODI::Xbox::NativePorts::Activate(*pItem, true);
    KODI::Xbox::NativePorts::RefreshStatus(*pItem);
    OnFilterItems("");
    return true;
  }
  const bool discovery = pItem->GetProperty("native.discovery").asBoolean();
  const bool webVersion = pItem->HasProperty("game.webversion");
  if (!webVersion && !changeVersion && pItem->GetProperty("native.availability").asString() == "Update available" &&
      (discovery || (fromWall && m_gameFilters[AVAILABILITY] == Selections{"Update available"})))
  {
    auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
    if (!dialog) return false;
    dialog->Reset();
    dialog->SetHeading(pItem->GetLabel());
    dialog->Add("Install game update");
    dialog->Add("Play installed version");
    dialog->Open();
    if (!dialog->IsConfirmed()) return false;
    if (dialog->GetSelectedItem() == 0)
    {
      KODI::Xbox::NativePorts::Activate(*pItem, true);
      KODI::Xbox::NativePorts::RefreshStatus(*pItem);
      OnFilterItems("");
      return true;
    }
  }
  if (pItem->GetProperty("native.standalone").asBoolean())
  {
    const auto launcher = KODI::Xbox::NativePorts::Activate(*pItem);
    if (launcher.empty()) return false;
    if (saveReturn())
    {
      KODI::Xbox::NativePorts::Launch(launcher, path);
      XFILE::CFile::Delete(SnesReturnFile);
      KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Could not launch the game.");
    }
    else KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Could not save the return location in Play.");
    return false;
  }
  namespace Ports = KODI::Xbox::NativePorts;
  const bool portGame = pItem->HasProperty("native.rom");
  const bool preferredPort = portGame && Ports::PrefersPort(*pItem);
  if (portGame && !(webVersion && variants.isArray() && variants.size()))
  {
    Ports::RefreshStatus(*pItem);
    const bool ready = pItem->GetProperty("native.ready").asBoolean();
    bool usePort = discovery || (ready && preferredPort);
    if (changeVersion && ready)
    {
      auto* versions = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
      if (!versions) return false;
      versions->Reset();
      versions->SetHeading("Change version");
      versions->Add("Emulator");
      versions->Add(pItem->GetProperty("native.versionlabel").asString());
      versions->SetSelected(preferredPort ? 1 : 0);
      versions->Open();
      if (!versions->IsConfirmed()) return false;
      usePort = versions->GetSelectedItem() == 1;
    }
    else if (changeVersion)
      usePort = true;

    if (usePort)
    {
      const auto launcher = Ports::Activate(*pItem);
      Ports::RefreshStatus(*pItem);
      if (launcher.empty())
      {
        if (fromWall) OnFilterItems("");
        return false;
      }
      if (!saveReturn())
      {
        KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Could not save the return location in Play.");
        return false;
      }
      if (!preferredPort && !Ports::RememberVersion(*pItem, true))
        CLog::Log(LOGERROR, "Could not save the Xbox port preference for {}", path);
      Ports::Launch(launcher, pItem->GetProperty("native.rom").asString());
      if (!preferredPort) Ports::RememberVersion(*pItem, false);
      XFILE::CFile::Delete(SnesReturnFile);
      KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Could not launch the Xbox port.");
      return false;
    }
  }
  if (m_badges) m_badges->stop = true;
  int resumeSlot = -1;
  const auto platform = pItem->GetProperty("game.platform").asString();
  const bool offerSave = fromWall && !webVersion &&
      CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool("gamesgeneral.offersaves");
  // A system preference can hide saves from the original core. Only
  // offer that core for the same file and without an explicit game choice.
  const auto primaryCore = emulator;
  const auto primaryMode = launchMode;
  const auto primaryCRC = crc;
  bool allowPrimary = false;
  KODI::GAME::XPORT::Request resume;
  using KODI::GAME::XPORT::Method;
  if (variants.isArray() && variants.size())
  {
    auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
    if (!dialog) return false;
    dialog->Reset();
    dialog->SetHeading(portGame ? pItem->GetLabel() : "Launch with");
    std::vector<int> options;
    auto add = [&](int index, const std::string& method, const std::string& file) {
      if (!webVersion && portGame && method != "Emulated") return;
      if (!portGame && fromWall && !m_gameFilters[METHOD].empty() &&
          !Accepts(m_gameFilters[METHOD], METHOD, method)) return;
      options.push_back(index);
      const auto launcherName = index < 0 ? pItem->GetProperty("game.launchername").asString()
                                          : variants[index]["launcherName"].asString();
      const auto core = index < 0 ? emulator : variants[index]["emulator"].asString();
      if (!core.empty())
      {
        auto folder = URIUtils::GetDirectory(core);
        URIUtils::RemoveSlashAtEnd(folder);
        auto label = launcherName.empty() ? URIUtils::GetFileName(folder) : launcherName;
        if (launcherName.empty() && !StringUtils::EqualsNoCase(URIUtils::GetFileName(core), "default.xbe"))
          label += " / " + URIUtils::GetFileName(core);
        dialog->Add(file == path ? label : label + "  (" + URIUtils::GetFileName(file) + ")");
      }
      else if (!launcherName.empty())
        dialog->Add(launcherName + "  (" + file + ")");
      else if (method == "Native port" && variants.size() == 1)
        dialog->Add("Native Xbox port");
      else if (method == "Emulated" && pItem->GetProperty("game.platform").asString() == "Nintendo 64" &&
               variants.size() == 1 && pItem->GetProperty("game.method").asString().find("Native port") != std::string::npos)
        dialog->Add("Nintendo 64 (Surreal64)");
      else
        dialog->Add(method + "  (" + file + ")");
    };
    add(-1, pItem->GetProperty("game.primarymethod").asString(), path);
    for (unsigned i = 0; i < variants.size(); ++i)
      add(i, variants[i]["method"].asString(), variants[i]["path"].asString());
    if (options.empty()) return false;
    int selected = options.front();
    if (webVersion)
      selected = static_cast<int>(pItem->GetProperty("game.webversion").asInteger()) - 1;
    else if (options.size() > 1)
    {
      const char* preference = "special://profile/game-launchers.xml";
      auto choicePath = [&](int i) { return i < 0 ? path : variants[i]["path"].asString(); };
      auto choiceCore = [&](int i) { return i < 0 ? emulator : variants[i]["emulator"].asString(); };
      CXBMCTinyXML saved;
      saved.LoadFile(preference);
      auto* root = saved.RootElement();
      if (!root)
      {
        root = new TiXmlElement("launchers");
        saved.LinkEndChild(root);
      }
      for (const int index : options)
        if (index >= 0 && variants[index]["preferred"].asBoolean())
        {
          selected = index;
          break;
        }
      auto* entry = root->FirstChildElement("game");
      for (; entry; entry = entry->NextSiblingElement("game"))
        if (entry->Attribute("primary") && path == entry->Attribute("primary")) break;
      if (entry)
      {
        const char* file = entry->Attribute("file");
        const char* core = entry->Attribute("core");
        for (size_t i = 0; file && core && i < options.size(); ++i)
          if (choicePath(options[i]) == file && choiceCore(options[i]) == core)
          {
            selected = options[i];
            break;
          }
      }
      allowPrimary = offerSave && !entry && !portGame && !changeVersion && selected >= 0 &&
                     !emulator.empty() && std::find(options.begin(), options.end(), -1) != options.end() &&
                     variants[selected]["preferred"].asBoolean() && choicePath(selected) == path;
      if (!portGame && (changeVersion || !fromWall || emulator.empty()))
      {
        dialog->SetSelected(static_cast<int>(std::find(options.begin(), options.end(), selected) - options.begin()));
        dialog->Open();
        if (!dialog->IsConfirmed()) return false;
        selected = options.at(dialog->GetSelectedItem());
        if (!entry)
        {
          entry = new TiXmlElement("game");
          root->LinkEndChild(entry);
          entry->SetAttribute("primary", path.c_str());
        }
        entry->SetAttribute("file", choicePath(selected).c_str());
        entry->SetAttribute("core", choiceCore(selected).c_str());
        if (!saved.SaveFile(preference))
          CLog::Log(LOGERROR, "Could not save Xbox game launcher preference for {}", path);
      }
    }
    if (selected >= 0)
    {
      path = variants[selected]["path"].asString();
      emulator = variants[selected]["emulator"].asString();
      launchMode = variants[selected]["launchMode"].asString();
      crc = variants[selected]["crc"].asString();
    }
  }
  if (!emulator.empty())
  {
    const auto exists = [](const std::string& file) { return XFILE::CFile::Exists(file); };
    if (!KODI::GAME::ResolveConsoleLaunch(path, emulator, launchMode, exists) ||
        !XFILE::CFile::Exists(emulator) || !XFILE::CFile::Exists(path))
    {
      CLog::Log(LOGERROR, "Unavailable Xbox game route {} via {}", path, emulator);
      KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Game files or emulator missing. Check the installation or choose another version.");
      return false;
    }
    if (webVersion && pItem->HasProperty("game.webslot"))
    {
      // Recheck at handoff. A changed or removed state must never become a normal start.
      resume = FindWallSaves(path, platform, emulator, launchMode, crc);
      resumeSlot = static_cast<int>(pItem->GetProperty("game.webslot").asInteger());
      const auto modified = pItem->GetProperty("game.webmodified").asInteger();
      if (!DirectSlot(resume, resumeSlot) ||
          std::none_of(resume.slots.begin(), resume.slots.end(), [&](const auto& slot) {
            return slot.number == resumeSlot && slot.modified == modified;
          }))
        return false;
    }
    else if (offerSave)
    {
      auto find = [&](const std::string& core, const std::string& mode, const std::string& id) {
        return FindWallSaves(path, platform, core, mode, id);
      };
      resume = find(emulator, launchMode, crc);
      bool alternate = false;
      auto fallbackCore = primaryCore;
      auto fallbackMode = primaryMode;
      auto fallbackPath = path;
      if (allowPrimary && path == pItem->GetPath() &&
          (resume.method == Method::None || resume.slots.empty()) &&
          KODI::GAME::ResolveConsoleLaunch(fallbackPath, fallbackCore, fallbackMode, exists) &&
          fallbackPath == path && fallbackCore != emulator && exists(fallbackCore))
      {
        resume = find(fallbackCore, fallbackMode, primaryCRC);
        alternate = true;
      }
      if (!resume.slots.empty() && resume.method != Method::None)
      {
        auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
        if (!dialog)
          return false;
        resumeSlot = KODI::GAME::ChooseSave(*dialog, *pItem, resume.slots, resume.method, resume.checksum, resume.format);
        if (resumeSlot < 0)
          return false;
        if (alternate && resumeSlot > 0)
        {
          emulator = fallbackCore;
          launchMode = fallbackMode;
          crc = primaryCRC;
        }
        else if (alternate)
          resume = {};
      }
    }
    struct LaunchData
    {
      uint32_t magic = 0xEE456777;
      char rom[300]{}, returnTitle[100]{}, returnDirectory[350]{};
      uint8_t options[3]{}, reserved[2315]{};
    };
    static_assert(sizeof(LaunchData) == XODK_TITLE_LAUNCH_DATA_BYTES);
    // Do not reserve two 3 KiB payloads on the GUI thread's modal dialog stack.
    auto payload = std::make_unique<LaunchData>();
    auto& data = *payload;
    char image[512]{};
    const bool n64 = launchMode == "surreal64" ||
                     (launchMode.empty() && pItem->GetProperty("game.platform").asString() == "Nintendo 64");
    const bool nes = launchMode.empty() && pItem->GetProperty("game.platform").asString() == "Nintendo (NES)";
    const auto dir = URIUtils::GetDirectory(emulator);
    std::vector<uint32_t> mame;
    const bool useMame = StringUtils::StartsWith(launchMode, "mame2026:");
    if (useMame)
    {
      const auto value = launchMode.substr(9);
      if (!StringUtils::IsNaturalNumber(value) || value.size() > 4) return false;
      const auto index = static_cast<unsigned>(std::stoul(value));
      XFILE::CFile core;
      if (index >= 5397 || !core.Open(emulator) || core.GetLength() != 44048384) return false;
      mame.resize(XODK_TITLE_LAUNCH_DATA_BYTES / sizeof(uint32_t));
      mame[0] = 2; // MAMEoX LAUNCH_RUN_GAME
      mame[1] = 5397;
      mame[2] = index;
    }
    const bool externalRom = launchMode == "pointer";
    // A private XBE has its own D: mapping. Pass the original game path only
    // when directly resuming. Start normally must retain the catalog mode.
    const bool absoluteRom = launchMode == "absolute" || launchMode == "surreal64" ||
        (resume.method == Method::Latest && !resume.slots.empty() &&
         KODI::GAME::XPORT::Automatic(resume.method, resumeSlot, resume.slots.front().number));
    if (!externalRom && !absoluteRom && !StringUtils::StartsWithNoCase(path, dir)) return false;
    auto rom = (externalRom || absoluteRom) ? path : "D:\\" + path.substr(dir.size());
    if (launchMode == "id" || launchMode == "pointer-id")
    {
      rom = URIUtils::GetFileName(path);
      URIUtils::RemoveExtension(rom);
    }
    if ((nes || externalRom || launchMode == "pointer-relative" || launchMode == "pointer-id") && rom.size() >= 99)
    {
      KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "This game path is too long for the emulator.");
      return false;
    }
    if (!xodk_title_get_image_path(image, sizeof(image)))
      return false;
    const std::string current(image);
    const auto split = current.find_last_of("\\/;");
    if (split == std::string::npos || split >= sizeof(data.returnDirectory) ||
        current.size() - split - 1 >= sizeof(data.returnTitle) || rom.size() >= sizeof(data.rom))
      return false;
    memcpy(data.returnDirectory, image, split);
    strcpy(data.returnTitle, image + split + 1);
    strcpy(data.rom, rom.c_str());

    if (n64 && !crc.empty())
    {
      auto* history = fopen("E:\\TDATA\\64ce64ce\\Tmp.ini", "wb");
      if (!history) return false;
      const auto bytes = fprintf(history, "[History]\r\nromname=Emustation Loader\r\nromCRC=%s\r\n",
                                 StringUtils::ToLower(std::as_const(crc)).c_str());
      const auto closed = fclose(history);
      if (bytes < 0 || closed != 0) return false;
    }
    CLog::Log(LOGNOTICE, "Xbox game handoff: {} via {} ({})", path, emulator, launchMode);
    if (saveReturn())
    {
      if (resume.method == Method::Snes && resumeSlot >= 0 && !KODI::GAME::SNES::Prepare(path, emulator, resumeSlot))
      {
        XFILE::CFile::Delete(SnesReturnFile);
        KODI::GAME::SNES::Restore();
        KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Could not prepare SNES9XBox. Check the game settings and save slot.");
        return false;
      }
      if (!resume.slots.empty() &&
          KODI::GAME::XPORT::Automatic(resume.method, resumeSlot, resume.slots.front().number))
      {
        const auto prepared = KODI::GAME::XPORT::Prepare(path, emulator, resume);
        if (prepared.empty())
        {
          XFILE::CFile::Delete(SnesReturnFile);
          KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Could not prepare resume. Check the save and free space, or start normally.");
          return false;
        }
        CXBOXUtil::LaunchExecutable(prepared, resume.method == Method::Latest ? &data : nullptr, path);
      }
      else if (nes || externalRom || launchMode == "pointer-relative" || launchMode == "pointer-id")
      {
        // DOSBox keys its bundled startup settings by the D: path written to game.txt.
        const auto pointer = URIUtils::AddFileToFolder(dir, "game.txt");
        FILE* file = rom.size() < 99 && XFILE::CFile::Exists(path) ? fopen(pointer.c_str(), "wb") : nullptr;
        if (file)
        {
          const bool written = fwrite(rom.data(), 1, rom.size(), file) == rom.size();
          if (fclose(file) == 0 && written)
            CXBOXUtil::LaunchExecutable(emulator, nullptr, path);
        }
      }
      else
      {
        if (preferredPort && !Ports::RememberVersion(*pItem, false))
          CLog::Log(LOGERROR, "Could not save the emulator preference for {}", path);
        CXBOXUtil::LaunchExecutable(emulator, useMame ? static_cast<const void*>(mame.data()) : &data, path);
        if (resume.method == Method::Snes && resumeSlot >= 0) KODI::GAME::SNES::Restore();
        if (preferredPort) Ports::RememberVersion(*pItem, true);
      }
    }
    XFILE::CFile::Delete(SnesReturnFile);
    KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Could not launch the game.");
    return false;
  }
#endif
  if (URIUtils::IsDOSPath(path) && URIUtils::HasExtension(path, ".xbe"))
  {
#ifdef KODI_XODK_APPLICATION
    if (offerSave && platform == "Xbox" && !ConfirmXboxGameLaunch(*pItem, path))
      return false;
#endif
    CXBOXUtil::LaunchExecutable(path);
    return false; // A successful launch transfers control to the selected title.
  }
#endif

  return false;
}

std::string CGUIWindowPrograms::GetStartFolder(const std::string &dir)
{
  std::string lower(dir); StringUtils::ToLower(lower);
#ifdef _XBOX
  if (lower == "games")
    return GameSystemsPath;
#endif
  if (lower == "plugins" || lower == "addons")
    return "addons://sources/executable/";
  else if (lower == "androidapps")
    return "androidapp://sources/apps/";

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
      if (!g_passwordManager.IsItemUnlocked(&item,"programs"))
        return "";
    }
    if (bIsSourceName)
      return shares[iIndex].strPath;
    return dir;
  }
#ifdef _XBOX
  if (lower == "emulators")
  {
    std::vector<std::string> paths;
    for (const auto* path : {"E:\\Emulators\\", "F:\\Emulators\\", "G:\\Emulators\\"})
    {
      if (XFILE::CDirectory::Exists(path))
        paths.emplace_back(path);
    }
    if (paths.size() == 1)
      return paths.front();
    if (!paths.empty())
      return XFILE::CMultiPathDirectory::ConstructMultiPath(paths);
    return "sources://programs/";
  }
#endif
  return CGUIMediaWindow::GetStartFolder(dir);
}

void CGUIWindowPrograms::OnItemInfo(int iItem)
{
  if (iItem < 0 || iItem >= m_vecItems->Size())
    return;

  CFileItemPtr item = m_vecItems->Get(iItem);
#ifdef _XBOX
  if ((m_vecItems->GetContent() == "games" || URIUtils::HasExtension(item->GetPath(), ".xbe")) && !item->m_bIsFolder)
  {
    ShowXboxGameInfo(*item);
    return;
  }
#endif
  if (!m_vecItems->IsPlugin() && (item->IsPlugin() || item->IsScript()))
  {
    CGUIDialogAddonInfo::ShowForItem(item);
  }
}
