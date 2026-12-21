/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "GUIWindowVisualisation.h"

#include "cores/XboxMusic.h"
#ifdef KODI_XODK_APPLICATION
#include "XboxProjectM.h"
#include "Appearance.h"
#include "AddonUI.h"
#include "filesystem/File.h"
#include <stdexcept>
#include <chrono>
#include "filesystem/SpecialProtocol.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"
#include "utils/log.h"
#endif
#include "GUIInfoManager.h"
#include "GUIUserMessages.h"
#include "ServiceBroker.h"
#include "application/ApplicationComponents.h"
#include "application/ApplicationPlayer.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIDialog.h"
#include "guilib/GUIWindowManager.h"
#include "input/actions/Action.h"
#include "input/actions/ActionIDs.h"
#include "settings/AdvancedSettings.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"

using namespace KODI;
using namespace MUSIC_INFO;

#define START_FADE_LENGTH  2.0f // 2 seconds on startup

#define CONTROL_VIS          2

CGUIWindowVisualisation::CGUIWindowVisualisation(void)
  : CGUIWindow(WINDOW_VISUALISATION, "MusicVisualisation.xml")
{
  m_bShowPreset = false;
  m_loadType = KEEP_IN_MEMORY;
}

bool CGUIWindowVisualisation::OnAction(const CAction &action)
{
#ifdef KODI_XODK_APPLICATION
  if (m_projectM)
  {
    switch (action.GetID())
    {
      case ACTION_CONTEXT_MENU:
      case ACTION_VIS_PRESET_SHOW:
      {
        auto rows = m_projectM->Presets();
        const auto selected = m_projectM->Selected();
        const bool locked = m_projectM->Locked();
        rows.emplace_back(locked ? "Resume automatic rotation" : "Lock the current preset");
        const int choice = Xbox::AddonUI::Choose("MilkDrop  ·  Choose a preset to keep playing",
                                                rows, static_cast<int>(selected));
        // Playback may have stopped while the modal selection was open.
        if (m_projectM && choice >= 0)
        {
          if (static_cast<size_t>(choice) == rows.size() - 1)
            m_projectM->ToggleLock();
          else
            m_projectM->Select(static_cast<unsigned>(choice));
        }
        return true;
      }
      case ACTION_VIS_PRESET_NEXT: m_projectM->ChangePreset(1); return true;
      case ACTION_VIS_PRESET_PREV: m_projectM->ChangePreset(-1); return true;
      case ACTION_VIS_PRESET_LOCK: m_projectM->ToggleLock(); return true;
    }
  }
#endif
  bool passToVis = false;
  switch (action.GetID())
  {
  case ACTION_VIS_PRESET_NEXT:
  case ACTION_VIS_PRESET_PREV:
  case ACTION_VIS_PRESET_RANDOM:
  case ACTION_VIS_RATE_PRESET_PLUS:
  case ACTION_VIS_RATE_PRESET_MINUS:
    passToVis = true;
    break;

  case ACTION_SHOW_INFO:
    {
      m_initTimer.Stop();
      CServiceBroker::GetSettingsComponent()->GetSettings()->SetBool(CSettings::SETTING_MYMUSIC_SONGTHUMBINVIS,
                                            CServiceBroker::GetGUI()->GetInfoManager().GetInfoProviders().GetPlayerInfoProvider().ToggleShowInfo());
      return true;
    }
    break;

  case ACTION_SHOW_OSD:
    CServiceBroker::GetGUI()->GetWindowManager().ActivateWindow(WINDOW_DIALOG_MUSIC_OSD);
    return true;

  case ACTION_NAV_BACK:
  case ACTION_PREVIOUS_MENU:
  case ACTION_SHOW_GUI:
    // save the settings
    CServiceBroker::GetSettingsComponent()->GetSettings()->Save();
    CServiceBroker::GetGUI()->GetWindowManager().PreviousWindow();
    return true;
    break;

  case ACTION_VIS_PRESET_LOCK:
    { // show the locked icon + fall through so that the vis handles the locking
      if (!m_bShowPreset)
      {
        m_lockedTimer.StartZero();
      }
      passToVis = true;
    }
    break;
  case ACTION_VIS_PRESET_SHOW:
    {
      if (!m_lockedTimer.IsRunning() || m_bShowPreset)
        m_bShowPreset = !m_bShowPreset;
      return true;
    }
    break;

  case ACTION_DECREASE_RATING:
  case ACTION_INCREASE_RATING:
    {
      // actual action is taken care of in CApplication::OnAction()
      m_initTimer.StartZero();
      CServiceBroker::GetGUI()->GetInfoManager().GetInfoProviders().GetPlayerInfoProvider().SetShowInfo(true);
    }
    break;
    //! @todo These should be mapped to its own function - at the moment it's overriding
    //! the global action of fastforward/rewind and OSD.
/*  case KEY_BUTTON_Y:
    g_application.m_CdgParser.Pause();
    return true;
    break;

    case ACTION_ANALOG_FORWARD:
    // calculate the speed based on the amount the button is held down
    if (action.GetAmount())
    {
      float AVDelay = g_application.m_CdgParser.GetAVDelay();
      g_application.m_CdgParser.SetAVDelay(AVDelay - action.GetAmount() / 4.0f);
      return true;
    }
    break;*/
  }

  if (passToVis)
  {
    CGUIControl *control = GetControl(CONTROL_VIS);
    if (control)
      return control->OnAction(action);
  }

  return CGUIWindow::OnAction(action);
}

bool CGUIWindowVisualisation::OnMessage(CGUIMessage& message)
{
  switch ( message.GetMessage() )
  {
  case GUI_MSG_GET_VISUALISATION:
  case GUI_MSG_VISUALISATION_RELOAD:
  case GUI_MSG_PLAYBACK_STARTED:
    {
      CGUIControl *control = GetControl(CONTROL_VIS);
      if (control)
        return control->OnMessage(message);
    }
    break;
  case GUI_MSG_VISUALISATION_ACTION:
  {
    CAction action(message.GetParam1());
    return OnAction(action);
  }
  case GUI_MSG_WINDOW_DEINIT:
    {
      if (IsActive()) // save any changed settings from the OSD
        CServiceBroker::GetSettingsComponent()->GetSettings()->Save();

      // close all active modal dialogs
      CServiceBroker::GetGUI()->GetWindowManager().CloseInternalModalDialogs(true);
    }
    break;
  case GUI_MSG_WINDOW_INIT:
    {
      // check whether we've come back here from a window during which time we've actually
      // stopped playing music
      const auto& components = CServiceBroker::GetAppComponents();
      const auto appPlayer = components.GetComponent<CApplicationPlayer>();
      if (message.GetParam1() == WINDOW_INVALID && !appPlayer->IsPlayingAudio())
      { // why are we here if nothing is playing???
        CServiceBroker::GetGUI()->GetWindowManager().PreviousWindow();
        return true;
      }

      // hide or show the preset button(s)
      CGUIInfoManager& infoMgr = CServiceBroker::GetGUI()->GetInfoManager();
      infoMgr.GetInfoProviders().GetPlayerInfoProvider().SetShowInfo(true);  // always show the info initially.
      CGUIWindow::OnMessage(message);
      if (infoMgr.GetCurrentSongTag())
        m_tag = *infoMgr.GetCurrentSongTag();

      if (CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool(CSettings::SETTING_MYMUSIC_SONGTHUMBINVIS))
      { // always on
        m_initTimer.Stop();
      }
      else
      {
        // start display init timer (fade out after 3 secs...)
        m_initTimer.StartZero();
      }
      return true;
    }
  }
  return CGUIWindow::OnMessage(message);
}

EVENT_RESULT CGUIWindowVisualisation::OnMouseEvent(const CPoint& point,
                                                   const MOUSE::CMouseEvent& event)
{
  return EVENT_RESULT_UNHANDLED;
}

void CGUIWindowVisualisation::FrameMove()
{
  CGUIInfoManager& infoMgr = CServiceBroker::GetGUI()->GetInfoManager();

  // check for a tag change
  const CMusicInfoTag* tag = infoMgr.GetCurrentSongTag();
  if (tag && *tag != m_tag)
  { // need to fade in then out again
    m_tag = *tag;
    // fade in
    m_initTimer.StartZero();
    infoMgr.GetInfoProviders().GetPlayerInfoProvider().SetShowInfo(true);
  }
  if (m_initTimer.IsRunning() && m_initTimer.GetElapsedSeconds() > (float)CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_songInfoDuration)
  {
    m_initTimer.Stop();
    if (!CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool(CSettings::SETTING_MYMUSIC_SONGTHUMBINVIS))
    { // reached end of fade in, fade out again
      infoMgr.GetInfoProviders().GetPlayerInfoProvider().SetShowInfo(false);
    }
  }
  // show or hide the locked texture
  if (m_lockedTimer.IsRunning() && m_lockedTimer.GetElapsedSeconds() > START_FADE_LENGTH)
  {
    m_lockedTimer.Stop();
  }
  const auto selected = CServiceBroker::GetSettingsComponent()->GetSettings()->GetString(
      CSettings::SETTING_MUSICPLAYER_VISUALISATION);
  bool levels = selected == "visualization.xbox.levels";
#ifdef KODI_XODK_APPLICATION
  const bool classic = selected == "visualization.xbox.projectm" ||
                       KODI::Xbox::Appearance::PreviewingPreset();
  if (classic)
    levels = false;
  if (classic != m_classicSelected)
  {
    SetProperty("XboxMilkDrop", classic ? "true" : "");
    m_classicSelected = classic;
    m_startClassic = classic;
    CXboxMusic::EnableWaveform(classic);
    if (!classic) m_projectM.reset();
  }
  if (m_projectM || m_startClassic)
    MarkDirtyRegion();
  else if (classic)
    levels = true; // Keep the level meters available if the renderer failed to initialize.
#endif
  const auto peaks = CXboxMusic::Levels();
  for (int channel = 0; channel < 2; ++channel)
  {
    auto* bar = GetControl(9010 + channel);
    if (bar)
    {
      bar->SetVisible(levels && peaks[channel] > 0);
      bar->SetWidth(1280.0f * peaks[channel]);
    }
  }
  CGUIWindow::FrameMove();
}

#ifdef KODI_XODK_APPLICATION
CGUIWindowVisualisation::~CGUIWindowVisualisation() = default;

void CGUIWindowVisualisation::OnDeinitWindow(int nextWindow)
{
  CXboxMusic::EnableWaveform(false);
  KODI::Xbox::Appearance::EndPresetPreview();
  SetProperty("XboxMilkDrop", "");
  m_classicSelected = m_startClassic = false;
  m_projectM.reset();
  m_rateIndex = ~0u;
  CGUIWindow::OnDeinitWindow(nextWindow);
}

void CGUIWindowVisualisation::Process(unsigned int currentTime, CDirtyRegionList& dirtyregions)
{
  CGUIWindow::Process(currentTime, dirtyregions);
  // This window draws outside its controls, so its own region would be empty and
  // the frame would be skipped as unchanged.
  const auto& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
  m_renderRegion.SetRect(0, 0, float(gfx.GetWidth()), float(gfx.GetHeight()));
}

void CGUIWindowVisualisation::LogPresetRate()
{
  const unsigned index = m_projectM->Selected();
  const unsigned now = static_cast<unsigned>(std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now().time_since_epoch()).count());
  if (index != m_rateIndex)
  {
    m_rateIndex = index;
    m_rateFrames = 0;
    m_rateEngineMs = 0;
    m_rateStart = now;
    m_rateLogged = false;
    return;
  }
  ++m_rateFrames;
  const auto& names = m_projectM->Presets();
  if (!m_rateLogged && now - m_rateStart >= 4000 && index < names.size())
  {
    CLog::Log(LOGNOTICE, "MilkDrop preset \"{}\" drew {:.1f} frames a second, engine {:.0f} ms a frame",
              names[index], m_rateFrames * 1000.0 / (now - m_rateStart), m_rateEngineMs / m_rateFrames);
    m_rateLogged = true;
  }
}

void CGUIWindowVisualisation::Render()
{
  if (m_startClassic || m_projectM)
  {
    auto& context = CServiceBroker::GetWinSystem()->GetGfxContext();
    context.CaptureStateBlock();
    try
    {
      if (m_startClassic)
      {
        m_startClassic = false;
        const auto path = CSpecialProtocol::TranslatePath("special://xbmc/addons/visualization.xbox.projectm/presets");
        // Classic projectM silently falls back to a blank preset on missing files.
        for (const auto* name : {"Circles", "Orbits", "Stereo lines"})
          if (!XFILE::CFile::Exists(path + "\\" + name + ".milk"))
            throw std::runtime_error("Incomplete classic preset installation");
        std::string presetPath, presetName;
        KODI::Xbox::Appearance::Preset(presetPath, presetName);
        m_projectM = std::make_unique<XboxProjectM>(context.GetWidth(), context.GetHeight(), path,
                                                    presetPath, presetName);
        if (KODI::Xbox::Appearance::PreviewingPreset())
          m_projectM->ToggleLock();
      }
      short pcm[2][512];
      CXboxMusic::GetWaveform(pcm);
      const auto before = std::chrono::steady_clock::now();
      m_projectM->Render(pcm);
      m_rateEngineMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - before).count();
      LogPresetRate();
    }
    catch (const std::exception& error)
    {
      CLog::Log(LOGERROR, "Classic music visualisation failed: {}", error.what());
      SetProperty("XboxMilkDrop", "");
      m_projectM.reset();
      CXboxMusic::EnableWaveform(false);
    }
    context.ApplyStateBlock();
  }
  CGUIWindow::Render();
}
#endif
