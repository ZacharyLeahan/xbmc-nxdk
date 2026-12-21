/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "guilib/GUIWindow.h"
#ifdef KODI_XODK_APPLICATION
#include <memory>
class XboxProjectM;
class CFileItemList;
#endif
#include "music/tags/MusicInfoTag.h"
#include "utils/Stopwatch.h"

class CGUIWindowVisualisation :
      public CGUIWindow
{
public:
  CGUIWindowVisualisation(void);
#ifdef KODI_XODK_APPLICATION
  ~CGUIWindowVisualisation() override;
  void Process(unsigned int currentTime, CDirtyRegionList& dirtyregions) override;
  void Render() override;
  void OnDeinitWindow(int nextWindow) override;
#endif
  bool OnMessage(CGUIMessage& message) override;
  bool OnAction(const CAction &action) override;
#ifdef KODI_XODK_APPLICATION
  // While the preset filmstrip is open it takes the D-pad, A and B before the
  // player does (see CApplication::OnAction).
  bool OnPresetStripAction(const CAction& action);
#endif
  void FrameMove() override;
protected:
  EVENT_RESULT OnMouseEvent(const CPoint& point, const KODI::MOUSE::CMouseEvent& event) override;

#ifdef KODI_XODK_APPLICATION
  std::unique_ptr<XboxProjectM> m_projectM;
  bool m_classicSelected{false};
  bool m_startClassic{false};
  // Y cycles what Now Playing shows: the visualizer, the album art, or a
  // blank screen. The choice is kept in the skin settings.
  enum class Look { Visualizer, Art, Blank };
  Look m_look{Look::Visualizer};
  std::string m_lookName;
  CStopWatch m_hintTimer;
  void LoadLook();
  void NextLook();
  void ShowHints();
  // White opens a filmstrip of preset thumbnails. Moving through it previews
  // each preset full screen; A keeps it and B returns to the one before.
  std::unique_ptr<CFileItemList> m_strip;
  int m_stripIndex{0};
  unsigned m_stripOriginal{0};
  bool m_stripWasLocked{false};
  void OpenStrip();
  void MoveStrip(int step);
  void CloseStrip(bool keep);
  // Frame rate of each classic preset over its first four seconds, logged once.
  unsigned m_rateIndex{~0u};
  unsigned m_rateFrames{0};
  unsigned m_rateStart{0};
  double m_rateEngineMs{0};
  bool m_rateLogged{false};
  void LogPresetRate();
#endif
  CStopWatch m_initTimer;
  CStopWatch m_lockedTimer;
  bool m_bShowPreset;
  MUSIC_INFO::CMusicInfoTag m_tag;    // current tag info, for finding when the info manager updates
};
