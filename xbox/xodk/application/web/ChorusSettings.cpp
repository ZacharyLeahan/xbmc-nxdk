// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChorusSettings.h"

#include "../ftp/ftp_server.hpp"
#include "Enrollment.h"
#include "GUIPassword.h"
#include "QRCode.h"
#include "ServiceBroker.h"
#include "Thermals.h"
#include "dialogs/GUIDialogKaiToast.h"
#include "dialogs/GUIDialogOK.h"
#include "dialogs/GUIDialogSelect.h"
#include "filesystem/File.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIMessage.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/LocalizeStrings.h"
#include "guilib/WindowIDs.h"
#include "input/actions/Action.h"
#include "input/actions/ActionIDs.h"
#include "interfaces/builtins/Builtins.h"
#include "music/MusicLibraryQueue.h"
#include "server.h"
#include "settings/MediaSourceSettings.h"
#include "settings/Settings.h"
#include "settings/SkinSettings.h"
#include "settings/lib/Setting.h"
#include "settings/lib/SettingSection.h"
#include "utils/StringUtils.h"
#include "utils/Variant.h"
#include "video/VideoLibraryQueue.h"
#include "settings/windows/GUIControlSettings.h"
#ifdef KODI_XBOX_NGROK
#include "NgrokSetup.h"
#endif

#include <initializer_list>
#include <memory>
#include <nlohmann/json.hpp>
#include <xodk/input/xid.hpp>

bool CChorusSettings::OnMessage(CGUIMessage& message)
{
  if (message.GetMessage() == GUI_MSG_WINDOW_INIT)
  {
    // Kodi returns from child windows without the original activation parameters.
    if (message.GetParam1() != WINDOW_INVALID || message.GetParam2() != WINDOW_SETTINGS_SYSTEM)
      m_advanced = message.GetParam2() == WINDOW_SETTINGS_SYSTEM &&
                   message.GetStringParam(0) == "advanced" &&
                   g_passwordManager.CheckSettingLevelLock(SettingLevel::Expert, true);
    m_standard = m_advanced || g_passwordManager.CheckSettingLevelLock(SettingLevel::Standard, true);
    m_nextCheck = {};
  }
  return CGUIWindowSettingsCategory::OnMessage(message);
}

bool CChorusSettings::OnAction(const CAction& action)
{
  // The hub has a separate Advanced entry. Do not cycle the profile level.
  if (action.GetID() == ACTION_SETTINGS_LEVEL_CHANGE)
    return true;
  return CGUIWindowSettingsCategory::OnAction(action);
}

int CChorusSettings::GetSettingLevel() const
{
  if (m_advanced)
    return static_cast<int>(SettingLevel::Expert);
  return static_cast<int>(m_standard ? SettingLevel::Standard : SettingLevel::Basic);
}

// Present only controls with a console implementation. Reuse Kodi's registered
// settings so callbacks, dependencies and saved profile values stay intact.
std::shared_ptr<CSettingSection> CChorusSettings::GetSection()
{
  auto source = CGUIWindowSettingsCategory::GetSection();
  if (!source)
    return {};
  auto section = std::make_shared<CSettingSection>(source->GetId(), GetSettingsManager());
  section->SetLabel(source->GetLabel());
  auto add = [&](const char* id, int label, std::initializer_list<const char*> keys) {
    auto category = std::make_shared<CSettingCategory>(id, GetSettingsManager());
    category->SetLabel(label);
    auto group = std::make_shared<CSettingGroup>("1", GetSettingsManager());
    for (const auto* key : keys)
      if (auto setting = m_settings->GetSetting(key))
        group->AddSetting(setting);
    category->AddGroup(group);
    section->AddCategory(category);
  };

  switch (GetID())
  {
    case WINDOW_SETTINGS_SERVICE:
      section->SetLabel(39700);
      add("control", 39701, {"services.webserver", "services.webserverauthentication",
                             "services.webserverusername", "services.webserverpassword",
                             "services.webserverport"});
      add("ftp", 728, {"services.ftp", "services.ftpdetails", "services.ftpusername", "services.ftppassword"});
      add("tailscale", 39702, {"services.tailscalepair", "services.tailscale"});
      add("agents", 39704, {"services.mcp", "services.mcpaddress"});
#ifdef KODI_XBOX_NGROK
      add("remoteaccess", 39703, {"services.ngrokpair", "services.ngrok"});
#endif
      add("network", 39793, {"dashboard.network"});
      break;
    case WINDOW_SETTINGS_MYGAMES:
      section->SetLabel(39723);
      add("previews", 39730, {"gamesgeneral.previews", "gamesgeneral.previewsound", "dashboard.size"});
      add("launching", 39735, {"gamesgeneral.offersaves", "dashboard.games", "dashboard.guide"});
      break;
    case WINDOW_SETTINGS_PLAYER:
      section->SetLabel(39724);
      add("videoplayer", 14215, {"videoplayer.seeksteps", "videoplayer.seekdelay"});
      add("musicplayer", 14216, {"musicplayer.visualisation", "musicplayer.queuebydefault",
                                 "musicplayer.seeksteps", "musicplayer.seekdelay"});
      add("pictures", 14217, {"slideshow.staytime", "slideshow.displayeffects", "slideshow.shuffle"});
      break;
    case WINDOW_SETTINGS_MEDIA:
      section->SetLabel(39725);
      add("library", 39746, {"source.videos", "source.music", "source.pictures"});
      add("updates", 39766, {"dashboard.video", "dashboard.music"});
      add("artwork", 39740, {"dashboard.movies", "dashboard.tv", "dashboard.albums"});
      add("filelists", 39745, {"dashboard.files", "dashboard.storage", "filelists.showextensions",
                               "filelists.ignorethewhensorting"});
      break;
    case WINDOW_SETTINGS_INTERFACE:
      section->SetLabel(39726);
      add("skin", 166, {"lookandfeel.skinsettings", "lookandfeel.skinzoom", "dashboard.size"});
      add("regional", 14222, {"locale.country", "locale.keyboardlayouts", "locale.temperatureunit", "dashboard.weather"});
      add("screensaver", 360, {"screensaver.mode", "screensaver.time", "screensaver.preview",
                               "screensaver.disableforaudio", "screensaver.usedimonpause"});
      break;
    case WINDOW_SETTINGS_SYSTEM:
      if (m_advanced)
      {
        section->SetLabel(39729);
        add("diagnostics", 39750, {"debug.showloginfo", "dashboard.network", "dashboard.hardware"});
        add("filelists", 39745, {"dashboard.files", "filelists.showhidden", "filelists.allowfiledeletion"});
        add("profiles", 39754, {"dashboard.profiles"});
        break;
      }
      section->SetLabel(39727);
      add("audio", 39749, {"system.xboxaudio", "audiooutput.guisoundmode", "audiooutput.guisoundvolume"});
      add("powermanagement", 39748, {"system.autotemperature", "system.targettemperature",
                                     "system.minfanspeed", "system.fanspeedcontrol", "system.fanspeed"});
      add("controllers", 39767, {"dashboard.guide"});
      add("console", 39777, {"dashboard.display", "dashboard.hardware", "dashboard.storage", "dashboard.network"});
      break;
    default:
      break;
  }
  return section;
}

void CChorusSettings::OnClick(const BaseSettingControlPtr& control)
{
  const auto setting = control ? control->GetSetting() : nullptr;
  if (setting && setting->GetId().find("dashboard.") == 0)
  {
    const auto& id = setting->GetId();
    if (id == "dashboard.video" || id == "dashboard.music")
    {
      // The UpdateLibrary builtin toggles a running scan off on a second press.
      const bool music = id == "dashboard.music";
      const auto* sources = CMediaSourceSettings::GetInstance().GetSources(music ? "music" : "video");
      if (!sources || sources->empty())
      {
        CGUIDialogOK::ShowAndGetInput(39746, music ? 39811 : 39810);
        return;
      }
      const bool busy = music ? CMusicLibraryQueue::GetInstance().IsScanningLibrary()
                              : CVideoLibraryQueue::GetInstance().IsScanningLibrary();
      if (!busy)
      {
        if (music)
          CMusicLibraryQueue::GetInstance().ScanLibrary("");
        else
          CVideoLibraryQueue::GetInstance().ScanLibrary("");
      }
      CGUIDialogKaiToast::QueueNotification(g_localizeStrings.Get(39725),
                                            g_localizeStrings.Get(busy ? 39812 : 39813));
      return;
    }
    if (id == "dashboard.size")
    {
      auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(
          WINDOW_DIALOG_SELECT);
      if (!dialog)
        return;
      auto& skin = CSkinSettings::GetInstance();
      const int key = skin.TranslateString("XboxGameCoverSize");
      const auto& current = skin.GetString(key);
      constexpr const char* sizes[] = {"small", "medium", "large"};
      dialog->Reset();
      dialog->SetHeading(39797);
      for (int label = 39798; label <= 39800; ++label)
        dialog->Add(g_localizeStrings.Get(label));
      dialog->SetSelected(current == "small" ? 0 : current == "large" ? 2 : 1);
      dialog->Open();
      const int index = dialog->GetSelectedItem();
      if (dialog->IsConfirmed() && index >= 0 && index < 3)
        skin.SetString(key, sizes[index]);
      return;
    }
    if (id == "dashboard.guide")
    {
      CGUIDialogOK::ShowAndGetInput(39738, 39739);
      return;
    }
    static constexpr struct
    {
      const char* key;
      const char* command;
    } actions[] = {
        {"dashboard.weather", "Weather.Configure"},
        {"dashboard.games", "ActivateWindow(Programs,consoles://platforms/,return)"},
        {"dashboard.movies", "Xbox.FindMovieArt()"},
        {"dashboard.tv", "Xbox.FindTVArt()"},
        {"dashboard.albums", "Xbox.FindAlbumArt()"},
        {"dashboard.files", "ActivateWindow(filemanager)"},
        {"dashboard.storage", "ActivateWindow(systeminfo,storage)"},
        {"dashboard.network", "ActivateWindow(systeminfo,network)"},
        {"dashboard.display", "ActivateWindow(systeminfo,video)"},
        {"dashboard.hardware", "ActivateWindow(systeminfo,hardware)"},
        {"dashboard.profiles", "ActivateWindow(profiles)"},
    };
    for (const auto& action : actions)
      if (id == action.key)
      {
        CBuiltins::GetInstance().Execute(action.command);
        return;
      }
  }
  CGUIWindowSettingsCategory::OnClick(control);
}

void CChorusSettings::FrameMove()
{
  CGUIWindowSettingsCategory::FrameMove();
  const bool valid = m_iCategory >= 0 && static_cast<size_t>(m_iCategory) < m_categories.size();
  const std::string& category = valid ? m_categories[m_iCategory]->GetId() : StringUtils::Empty;
  const auto now = std::chrono::steady_clock::now();
  if (category == m_category && now < m_nextCheck)
    return;
  m_category = category;
  m_nextCheck = now + std::chrono::milliseconds(500);
  std::string status, url, caption;
  const auto text = [](int id) { return g_localizeStrings.Get(id); };
  if (category == "audio")
    caption = text(39789);
  else if (category == "controllers")
  {
    namespace xid = xodk::input::xid;
    std::string ports[4];
    for (auto* device = xid::FirstDevice(); device; device = xid::NextDevice(device))
    {
      const int port = xid::GetPort(device);
      const auto type = xid::GetClass(device);
      if (port < 1 || port > 4 || (type != xid::DeviceClass::GAME_CONTROLLER &&
                                   type != xid::DeviceClass::STEEL_BATTALION))
        continue;
      ports[port - 1] = text(39770);
    }
    for (int index = 0; index < 4; ++index)
    {
      auto& line = index < 2 ? status : caption;
      if (!line.empty())
        line += "       ";
      line += StringUtils::Format(text(39768), index + 1) + "  " +
              (ports[index].empty() ? text(39769) : ports[index]);
    }
  }
  else if (category == "powermanagement")
  {
    const auto state = kodi::thermal::State();
    auto value = [&](const char* key, const char* unit) {
      const auto& reading = state.at(key);
      return reading.is_number() ? std::to_string(reading.get<int>()) + unit : text(39401);
    };
    status = StringUtils::Format(text(39775), value("cpu_celsius", "°C"),
                                value("board_near_gpu_celsius", "°C"), value("fan_duty_percent", "%"));
    const auto& owner = state.at("fan_owner");
    caption = text(39776) + "  " + text(owner == "smc_auto" ? 39771 : owner == "kodi_curve" ? 39772 :
                                      owner == "kodi_manual" ? 39773 : owner == "server_manual" ? 39774 : 39794);
    m_nextCheck = now + std::chrono::seconds(2);
  }
  else if (GetID() == WINDOW_SETTINGS_SERVICE && category != "network")
  {
    const auto host = kodi::web::ListeningAuthority();
    const auto remote = host.empty() ? std::string{} : "http://" + host;
    status = text(39715);
    if (category == "control")
    {
      status = host.empty() ? text(39718) : remote + "/";
      if (!host.empty())
      {
        url = status;
        caption = text(39713);
      }
    }
    else if (category == "ftp")
    {
      const auto address = kodi::ftp::GetListeningAddress();
      status = address.empty() ? text(39718) : text(39717) + "  " + address + ":21";
    }
    else if (category == "tailscale" && !host.empty())
    {
      auto mesh = kodi::tailscale::MeshStatus();
      const bool enabled = m_settings->GetBool("services.tailscale");
      status = enabled ? mesh.status : text(351);
      url = enabled ? mesh.url : std::string{};
      if (!url.empty())
        caption = text(url == status ? 39713 : 39719);
    }
    else if (category == "agents" && !host.empty())
    {
      status = m_settings->GetBool("services.mcp") ? remote + "/mcp" : text(351);
      caption = text(39720);
    }
#ifdef KODI_XBOX_NGROK
    else if (category == "remoteaccess" && !host.empty())
    {
      status = !m_settings->GetBool("services.mcp") ? text(39716) :
               !m_settings->GetBool("services.ngrok") ? text(351) : kodi::web::TunnelStatus();
      if (status != "Accepting HTTPS requests")
      {
        url = remote + "/ngrok";
        caption = text(39714);
      }
      else
        caption = "https://" + m_settings->GetString("services.ngrokdomain") + "/mcp";
    }
#endif
  }
  SetProperty("ConnectionStatus", status);
  SetProperty("ConnectionHint", caption);
  if (url == m_qrUrl)
    return;
  if (!m_pairImage.empty())
    XFILE::CFile::Delete(m_pairImage);
  m_pairImage = url.empty() ? std::string{} : KODI::Xbox::WriteQRCode(
      url, "special://temp/chorus-settings-" + std::to_string(++m_pairSerial) + ".png");
  SetProperty("ChorusQR", m_pairImage);
  m_qrUrl = m_pairImage.empty() ? std::string{} : url;
}
