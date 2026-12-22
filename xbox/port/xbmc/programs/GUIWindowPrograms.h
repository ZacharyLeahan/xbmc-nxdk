/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <array>
#include <map>
#include <chrono>
#include <memory>
#include <vector>

#ifdef KODI_XODK_APPLICATION
#include <nlohmann/json_fwd.hpp>
#include "guilib/GUIMessage.h"
#endif

#include "ThumbLoader.h"
#include "dialogs/GUIDialogProgress.h"
#include "windows/GUIMediaWindow.h"

#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
#include "GamePreview.h"
#endif

class CGUIWindowPrograms :
      public CGUIMediaWindow, public IBackgroundLoaderObserver
{
public:
  CGUIWindowPrograms(void);
  ~CGUIWindowPrograms(void) override;
  bool OnMessage(CGUIMessage& message) override;
  bool LaunchLibraryGame(const CFileItemPtr& item, bool fromWall, bool changeVersion = false);
  void FrameMove() override;
#ifdef KODI_XODK_APPLICATION
  void DoProcess(unsigned int currentTime, CDirtyRegionList& dirtyRegions) override;
  bool DeferResizingCover();
  static constexpr int WebPlayGame = GUI_MSG_USER + 823;
  bool OnAction(const CAction& action) override;
  nlohmann::json QueryGames(const nlohmann::json& args);
#endif
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
  bool StartGameplayBrowser(bool idle = false);
  void StopGameplayBrowser();
  bool BrowsingGameplay() const { return !m_gameplayOrder.empty(); }
  unsigned PreviewFrame(const std::string& path) const { return m_preview.FrameFor(path.empty() ? PreviewPath() : path); }
  void DrawSaveBadge(const CRect& cover) const;
  bool DrawGamePreview(const std::string& path, const CRect& rect) { return m_preview.Draw(path.empty() ? PreviewPath() : path, rect); }
#endif
  virtual void OnItemInfo(int iItem);
protected:
  void OnItemLoaded(CFileItem* pItem) override {};
  bool Update(const std::string& strDirectory, bool updateFilterPath = true) override;
  bool OnClick(int iItem, const std::string& player = "") override;
  bool OnPlayMedia(int iItem, const std::string& = "") override;
  void GetContextButtons(int itemNumber, CContextButtons &buttons) override;
  bool OnContextButton(int itemNumber, CONTEXT_BUTTON button) override;
  bool OnAddMediaSource() override;
  void OnPrepareFileItems(CFileItemList& items) override;
  std::string GetStartFolder(const std::string &dir) override;

  CGUIDialogProgress* m_dlgProgress;

  CProgramThumbLoader m_thumbLoader;

private:
#ifdef KODI_XODK_APPLICATION
  unsigned int m_listTriggerStart{}, m_listTriggerStep{};
  int m_listTriggerDirection{};
#endif
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
  const std::string& PreviewPath() const;

  void StepGameplayBrowser(int direction);
  std::vector<CFileItemPtr> m_gameplayOrder;
  int m_gameplayPosition{};
  bool m_autoPreview{true};
  CGamePreview m_preview;
  std::unique_ptr<CTexture> m_saveBookmark;
#endif
  using GameFilters = std::array<std::vector<std::string>, 11>;
  int m_gamePageOffset{};
  std::string m_randomGame; // Select this game once its console opens.
  unsigned int m_libraryRevision{};
  std::unique_ptr<CFileItemList> m_confirmedMatches;
  GameFilters m_gameFilters{};
  GameFilters m_snesFilters{};
  std::string m_heldCollection;
  std::vector<std::string> m_pickerCovers;
  void ReleasePickerCovers();
  void DoRender() override;
  void HoldVisibleWallCovers();
  void EditGameFilters(bool quickTitle = false);
  void FormatItemLabels(CFileItemList& items, const LABEL_MASKS& masks) override;
  bool GetFilteredItems(const std::string& filter, CFileItemList& items) override;
#ifdef KODI_XODK_APPLICATION
  bool m_resizingWall{};
  bool m_listing{};
  bool m_waitingForCover{};
  unsigned int m_resizeLoads{};
  struct WallRange
  {
    std::map<int, std::string> covers;
    int start{-1};
    int next{};
  };
  WallRange m_smallRange, m_mediumRange, m_largeRange;
  std::weak_ptr<CGUIListItem> m_wallFirst;
  void WarmWallSizes();
  void ReleaseWallSizes();
  void ChangeCoverSize(int direction);
  struct BadgeBatch;
  std::shared_ptr<BadgeBatch> m_badges;
  std::weak_ptr<CGUIListItem> m_badgeFirst;
  void UpdateSaveBadges(int view);
#endif
  struct GameOverview;
  std::shared_ptr<GameOverview> m_gameOverview;
  std::string m_overviewPath;
  bool m_fullWallOverview{false};
  std::chrono::steady_clock::time_point m_selectionChanged;
  bool m_overviewRequested{};
  std::vector<std::string> m_filterCoverPaths;
  size_t m_preparedFilterCovers{0};
  void FinishFilterCovers(bool showResults);
  bool m_focusAfterFilter{};
  std::string m_restoreSelection;

};
