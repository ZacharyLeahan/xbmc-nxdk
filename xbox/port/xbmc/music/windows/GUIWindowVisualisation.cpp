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
#include "filesystem/File.h"
#include <stdexcept>
#include <chrono>
#include "filesystem/SpecialProtocol.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"
#include "utils/log.h"
#include "input/keyboard/KeyIDs.h"
#include "settings/SkinSettings.h"
#include "FileItem.h"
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

#ifdef KODI_XODK_APPLICATION
namespace
{
constexpr const char* LookSetting = "XboxMusicLook";
constexpr unsigned HintSeconds = 4;
constexpr int PresetStrip = 60;
constexpr const char* PresetThumbs = "special://xbmc/addons/visualization.xbox.projectm/thumbs/";
}

bool CGUIWindowVisualisation::OnPresetStripAction(const CAction& action)
{
  if (!m_strip)
    return false;
  ShowHints();
  const auto button = action.GetButtonCode();
  if (button == KEY_BUTTON_DPAD_LEFT || button == KEY_BUTTON_DPAD_RIGHT)
    MoveStrip(button == KEY_BUTTON_DPAD_LEFT ? -1 : 1);
  else if (button == KEY_BUTTON_A || action.GetID() == ACTION_SELECT_ITEM)
    CloseStrip(true);
  else if (button == KEY_BUTTON_B || button == KEY_BUTTON_BACK ||
           action.GetID() == ACTION_NAV_BACK || action.GetID() == ACTION_PREVIOUS_MENU)
    CloseStrip(false);
  else if (button != KEY_BUTTON_Y && button != KEY_BUTTON_WHITE && button != KEY_BUTTON_BLACK &&
           button != KEY_BUTTON_DPAD_UP && button != KEY_BUTTON_DPAD_DOWN && button != KEY_BUTTON_START)
    return false; // Volume and seeking still work while choosing.
  return true;
}

void CGUIWindowVisualisation::OpenStrip()
{
  if (!m_projectM)
    return;
  m_strip = std::make_unique<CFileItemList>();
  auto shuffle = std::make_shared<CFileItem>("Shuffle");
  shuffle->SetLabel2("A new preset every 25 seconds");
  shuffle->SetArt("thumb", std::string(PresetThumbs) + "Shuffle.jpg");
  m_strip->Add(shuffle);
  for (const auto& name : m_projectM->Presets())
  {
    auto item = std::make_shared<CFileItem>(name);
    item->SetArt("thumb", std::string(PresetThumbs) + name + ".jpg");
    m_strip->Add(item);
  }
  m_stripOriginal = m_projectM->Selected();
  m_stripWasLocked = m_projectM->Locked();
  m_stripIndex = m_stripWasLocked ? static_cast<int>(m_stripOriginal) + 1 : 0;
  CGUIMessage bind(GUI_MSG_LABEL_BIND, GetID(), PresetStrip, m_stripIndex, 0, m_strip.get());
  OnMessage(bind);
  CGUIMessage select(GUI_MSG_ITEM_SELECT, GetID(), PresetStrip, m_stripIndex);
  OnMessage(select);
  CGUIMessage focus(GUI_MSG_SETFOCUS, GetID(), PresetStrip);
  OnMessage(focus);
  SetProperty("XboxPresetStrip", "true");
}

void CGUIWindowVisualisation::MoveStrip(int step)
{
  const int count = m_strip->Size();
  m_stripIndex = (m_stripIndex + step + count) % count;
  CGUIMessage select(GUI_MSG_ITEM_SELECT, GetID(), PresetStrip, m_stripIndex);
  OnMessage(select);
  if (m_projectM && m_stripIndex > 0)
  {
    m_projectM->Select(static_cast<unsigned>(m_stripIndex - 1));
    SetProperty("XboxPresetLoading", "true"); // Drawn before the next frame compiles it.
  }
}

void CGUIWindowVisualisation::CloseStrip(bool keep)
{
  if (m_projectM)
  {
    if (keep && m_stripIndex == 0 && m_projectM->Locked())
      m_projectM->ToggleLock(); // Shuffle
    else if (!keep)
    {
      if (m_projectM->Selected() != m_stripOriginal || m_stripIndex > 0)
        m_projectM->Select(m_stripOriginal);
      if (!m_stripWasLocked && m_projectM->Locked())
        m_projectM->ToggleLock();
    }
  }
  CGUIMessage reset(GUI_MSG_LABEL_RESET, GetID(), PresetStrip);
  OnMessage(reset);
  m_strip.reset();
  SetProperty("XboxPresetStrip", "");
}

void CGUIWindowVisualisation::LoadLook()
{
  auto& skin = CSkinSettings::GetInstance();
  const auto look = skin.GetString(skin.TranslateString(LookSetting));
  m_look = look == "art" ? Look::Art : look == "blank" ? Look::Blank : Look::Visualizer;
  SetProperty("XboxLook", m_look == Look::Art ? "art" : m_look == Look::Blank ? "blank" : "visualizer");
  m_lookName.clear();
}

void CGUIWindowVisualisation::NextLook()
{
  const char* next = m_look == Look::Visualizer ? "art" : m_look == Look::Art ? "blank" : "";
  auto& skin = CSkinSettings::GetInstance();
  skin.SetString(skin.TranslateString(LookSetting), next);
  LoadLook();
}

void CGUIWindowVisualisation::ShowHints()
{
  m_hintTimer.StartZero();
  SetProperty("XboxHints", "true");
}
#endif

bool CGUIWindowVisualisation::OnAction(const CAction &action)
{
#ifdef KODI_XODK_APPLICATION
  // Any button shows what the buttons do for a few seconds.
  ShowHints();
  if (OnPresetStripAction(action))
    return true;
  if (action.GetButtonCode() == KEY_BUTTON_Y && action.GetID() == ACTION_QUEUE_ITEM)
  {
    if (!action.GetHoldTime())
      NextLook();
    return true;
  }
  if (m_projectM)
  {
    switch (action.GetID())
    {
      case ACTION_CONTEXT_MENU:
      case ACTION_VIS_PRESET_SHOW:
        OpenStrip();
        return true;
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

#ifdef KODI_XODK_APPLICATION
      LoadLook();
      ShowHints();
#endif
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
  const bool previewing = KODI::Xbox::Appearance::PreviewingPreset();
  const bool visualizer = m_look == Look::Visualizer || previewing;
  const bool classic = visualizer && (selected == "visualization.xbox.projectm" || previewing);
  if (classic || !visualizer)
    levels = false;
  const std::string lookName = m_look == Look::Art     ? "Album art"
                               : m_look == Look::Blank ? "Blank"
                               : classic               ? "MilkDrop"
                               : levels                ? "Stereo levels"
                                                       : "Visualizer";
  if (lookName != m_lookName)
  {
    m_lookName = lookName;
    SetProperty("XboxLookName", lookName);
  }
  if (m_hintTimer.IsRunning() && m_hintTimer.GetElapsedSeconds() > HintSeconds)
  {
    m_hintTimer.Stop();
    SetProperty("XboxHints", "");
  }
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
  SetProperty("XboxHints", "");
  m_hintTimer.Stop();
  if (m_strip)
    CloseStrip(false);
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
      const char* loading = m_projectM->Starting() ? "start" : m_projectM->Loading() ? "true" : "";
      if (GetProperty("XboxPresetLoading").asString() != loading)
        SetProperty("XboxPresetLoading", loading);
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
