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
  void FrameMove() override;
protected:
  EVENT_RESULT OnMouseEvent(const CPoint& point, const KODI::MOUSE::CMouseEvent& event) override;

#ifdef KODI_XODK_APPLICATION
  std::unique_ptr<XboxProjectM> m_projectM;
  bool m_classicSelected{false};
  bool m_startClassic{false};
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
