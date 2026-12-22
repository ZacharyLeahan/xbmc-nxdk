/*
 *  Copyright (C) 2005-2024 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Peripherals.h"
#include "ServiceBroker.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/WindowIDs.h"
#include "utils/TimeUtils.h"

#include "input/keyboard/Key.h"
#include "input/keyboard/KeyIDs.h"

using namespace PERIPHERALS;

#ifdef KODI_XODK_APPLICATION
#include "threads/Thread.h"
#include <algorithm>
#include <array>
#include <mutex>

namespace
{
// The normal frame poll owns holds and repeats. Keep a short tap only if
// it started AND ended between polls. Never replay Select, Back or Start.
class BrowseSampler final : public CThread
{
public:
  BrowseSampler() : CThread("BrowsePad") {}
  ~BrowseSampler() override { StopThread(); }

  void Begin(int window)
  {
    if (m_window != window)
    {
      m_window = window;
      m_pressed = 0;
      m_pending = 0;
    }
  }

  uint32_t Finish(uint32_t live)
  {
    if (!m_window)
      return live;
    Observe(Read(), true);
    const bool dpad = m_pending == KEY_BUTTON_DPAD_LEFT || m_pending == KEY_BUTTON_DPAD_RIGHT ||
                      m_pending == KEY_BUTTON_DPAD_UP || m_pending == KEY_BUTTON_DPAD_DOWN;
    if (!live && m_pending && SDL_GetTicks() - m_time < 450 && (m_window != WINDOW_HOME || dpad))
      live = m_pending;
    m_pending = 0;
    return live;
  }

  std::mutex mutex;

private:
  void Process() override
  {
    while (!m_bStop)
    {
      bool active;
      {
        std::lock_guard<std::mutex> lock(mutex);
        active = m_window != 0;
        if (active)
        {
          SDL_UpdateJoysticks();
          Observe(Read(), false);
        }
      }
      Sleep(std::chrono::milliseconds(active ? 12 : 50));
    }
  }

  uint32_t Read()
  {
    // Store instance IDs only. A removed controller must never leave us
    // with a pointer to a handle closed by the main SDL event pump.
    const auto now = SDL_GetTicks();
    if (now >= m_refresh)
    {
      int count = 0;
      auto* ids = SDL_GetJoysticks(&count);
      m_ids.fill(0);
      if (ids)
      {
        std::copy_n(ids, std::min(count, 4), m_ids.begin());
        SDL_free(ids);
      }
      m_refresh = now + 1000;
    }
    uint32_t code = 0;
    SDL_LockJoysticks();
    for (auto id : m_ids)
    {
      if (!id) break;
      auto* pad = SDL_GetJoystickFromID(id);
      if (!pad) continue;
      switch (SDL_GetJoystickHat(pad, 0))
      {
        case SDL_HAT_UP: code = KEY_BUTTON_DPAD_UP; break;
        case SDL_HAT_DOWN: code = KEY_BUTTON_DPAD_DOWN; break;
        case SDL_HAT_LEFT: code = KEY_BUTTON_DPAD_LEFT; break;
        case SDL_HAT_RIGHT: code = KEY_BUTTON_DPAD_RIGHT; break;
      }
      if (!code && SDL_GetJoystickButton(pad, SDL_GAMEPAD_BUTTON_NORTH))
        code = KEY_BUTTON_Y;
      const int x = SDL_GetJoystickAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX);
      if (!code && std::abs(x) > 18000)
        code = x < 0 ? KEY_BUTTON_RIGHT_THUMB_STICK_LEFT : KEY_BUTTON_RIGHT_THUMB_STICK_RIGHT;
      if (code) break;
    }
    SDL_UnlockJoysticks();
    return code;
  }

  void Observe(uint32_t code, bool frame)
  {
    if (code != m_pressed)
    {
      if (m_pressed && !m_seen)
      {
        m_pending = m_pressed;
        m_time = SDL_GetTicks();
      }
      m_pressed = code;
      m_seen = false;
    }
    m_seen |= frame;
  }

  int m_window{};
  std::array<SDL_JoystickID, 4> m_ids{};
  uint64_t m_refresh{}, m_time{};
  uint32_t m_pressed{}, m_pending{};
  bool m_seen{};
};
std::unique_ptr<BrowseSampler> sampler;
}
#endif

CPeripherals::CPeripherals()
{
  m_joystick.SetEnabled(true);
}

CPeripherals::~CPeripherals()
{
  Clear();
}

void CPeripherals::Initialise()
{
  Clear();
}

void CPeripherals::Clear()
{
#ifdef KODI_XODK_APPLICATION
  sampler.reset();
#endif
}

void CPeripherals::InjectButton(uint32_t buttonCode, unsigned int holdMs)
{
  const bool stick = (buttonCode >= KEY_BUTTON_RIGHT_THUMB_STICK_UP &&
                      buttonCode <= KEY_BUTTON_RIGHT_THUMB_STICK_RIGHT) ||
                     (buttonCode >= KEY_BUTTON_LEFT_THUMB_STICK_UP &&
                      buttonCode <= KEY_BUTTON_LEFT_THUMB_STICK_RIGHT);
  std::lock_guard lock(m_injectMutex);
  m_injectedButton = buttonCode;
  m_injectedHeld = stick;
  m_injectedUntil = CTimeUtils::GetFrameTime() + std::max(holdMs, 100u);
}

bool CPeripherals::GetNextKeypress(float frameTime, CKey& key)
{
#ifdef KODI_XODK_APPLICATION
  int browseWindow = 0;
  if (CServiceBroker::GetGUI())
  {
    auto& wm = CServiceBroker::GetGUI()->GetWindowManager();
    const int id = wm.GetActiveWindow();
    if ((id == WINDOW_HOME || id == WINDOW_PROGRAMS || id == WINDOW_PICTURES || id == WINDOW_MUSIC_NAV ||
         id == WINDOW_VIDEO_NAV || id == WINDOW_HOME + 1111) && !wm.HasModalDialog(false))
      browseWindow = id;
  }
  if (browseWindow && !sampler)
  {
    sampler = std::make_unique<BrowseSampler>();
    sampler->Create();
  }
  std::unique_lock<std::mutex> sampleLock;
  if (sampler)
  {
    sampleLock = std::unique_lock<std::mutex>(sampler->mutex);
    sampler->Begin(browseWindow);
  }
#endif
  m_joystick.Update();

  int joyId;
  std::string joyName;

  uint32_t buttonCode = 0;
  if (m_joystick.GetButton(joyName, joyId))
  {
    buttonCode = m_joystick.TranslateButton();
  }
  std::list<std::pair<std::string, int> > usedAxes;
  if (m_joystick.GetAxes(usedAxes))
  {
    buttonCode = m_joystick.TranslateButton();
  }
  int position = 0;
  if (m_joystick.GetHat(joyName, joyId, position))
  {
    buttonCode = m_joystick.TranslateButton();
  }

#ifdef KODI_XODK_APPLICATION
  if (sampler)
  {
    buttonCode = sampler->Finish(buttonCode);
    sampleLock.unlock();
  }
#endif
  if (!buttonCode)
  {
    std::lock_guard lock(m_injectMutex);
    if (m_injectedButton)
    {
      buttonCode = m_injectedButton;
      if (!m_injectedHeld || CTimeUtils::GetFrameTime() >= m_injectedUntil)
        m_injectedButton = 0;
    }
  }
  // The left stick is a second D-pad on every screen, with the same focus
  // handling. Photos and screen calibration keep it for panning.
  const auto originalButton = buttonCode;
  if (buttonCode && CServiceBroker::GetGUI())
  {
    const int id = CServiceBroker::GetGUI()->GetWindowManager().GetActiveWindow();
    if (id != WINDOW_SLIDESHOW && id != WINDOW_SCREEN_CALIBRATION && id != WINDOW_FULLSCREEN_GAME)
    {
      switch (buttonCode)
      {
        case KEY_BUTTON_LEFT_THUMB_STICK_LEFT: buttonCode = KEY_BUTTON_DPAD_LEFT; break;
        case KEY_BUTTON_LEFT_THUMB_STICK_RIGHT: buttonCode = KEY_BUTTON_DPAD_RIGHT; break;
        case KEY_BUTTON_LEFT_THUMB_STICK_UP: buttonCode = KEY_BUTTON_DPAD_UP; break;
        case KEY_BUTTON_LEFT_THUMB_STICK_DOWN: buttonCode = KEY_BUTTON_DPAD_DOWN; break;
      }
    }
  }

  // Held stick moves repeat at a steady pace: volume on the right stick, and
  // the left stick faster the further it is tilted.
  const bool volume = buttonCode == KEY_BUTTON_RIGHT_THUMB_STICK_UP ||
                      buttonCode == KEY_BUTTON_RIGHT_THUMB_STICK_DOWN;
  const auto direction = buttonCode != originalButton || volume ? buttonCode : 0;
  if (direction)
  {
    const auto now = CTimeUtils::GetFrameTime();
    const bool repeat = m_navigationStick == direction;
    if (repeat && now - m_navigationTime < m_navigationDelay)
      buttonCode = 0;
    else
    {
      m_navigationTime = now;
      const float tilt = m_joystick.GetAxisTilt();
      m_navigationDelay = !repeat ? 400u : volume ? 90u : static_cast<unsigned>(220 - 160 * tilt);
    }
  }
  m_navigationStick = direction;
  const auto horizontal = (buttonCode == KEY_BUTTON_RIGHT_THUMB_STICK_LEFT ||
                           buttonCode == KEY_BUTTON_RIGHT_THUMB_STICK_RIGHT) ? buttonCode : 0;
  m_newHorizontalStick = horizontal && horizontal != m_horizontalStick;
  m_horizontalStick = horizontal;

  const auto trigger = (buttonCode == KEY_BUTTON_LEFT_ANALOG_TRIGGER ||
                        buttonCode == KEY_BUTTON_RIGHT_ANALOG_TRIGGER) ? buttonCode : 0;
  if (trigger != m_triggerCode)
  {
    m_triggerStart = CTimeUtils::GetFrameTime();
    m_triggerCode = trigger;
  }

  if (buttonCode)
  {
    if (buttonCode == KEY_BUTTON_LEFT_ANALOG_TRIGGER || buttonCode == KEY_BUTTON_RIGHT_ANALOG_TRIGGER)
    {
      const auto pressure = m_joystick.GetTriggerPressure();
      key = CKey(buttonCode, buttonCode == KEY_BUTTON_LEFT_ANALOG_TRIGGER ? pressure : 0,
                 buttonCode == KEY_BUTTON_RIGHT_ANALOG_TRIGGER ? pressure : 0);
    }
    else
      key = CKey(buttonCode, static_cast<unsigned int>(0));
    return true;
  }
  return false;
}
