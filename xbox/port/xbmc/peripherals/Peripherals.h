/*
 *  Copyright (C) 2005-2024 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <mutex>

#include "SDLJoystick.h"

class CKey;

namespace PERIPHERALS
{
/*!
 * \ingroup peripherals
 */
class CPeripherals
{
public:
  explicit CPeripherals();

  ~CPeripherals();

  /*!
   * @brief Initialise the peripherals manager.
   */
  void Initialise();

  /*!
   * @brief Clear all data known by the peripherals manager.
   */
  void Clear();

  /*!
   * @brief Try to get a keypress from a peripheral.
   * @param frameTime The current frametime.
   * @param key The fetched key.
   * @return True when a keypress was fetched, false otherwise.
   */
  bool GetNextKeypress(float frameTime, CKey& key);

  unsigned int GetTriggerStart() const { return m_triggerStart; }
  bool BeganHorizontalStickMove() const { return m_newHorizontalStick; }
  bool IsTriggerDown() const { return m_triggerCode != 0; }

  /*!
   * @brief Press a pad button as if on a controller (Input.ButtonEvent).
   *
   * Stick directions stay tilted for holdMs, like a real stick, so the hold
   * and first-move rules apply. Other buttons are pressed once.
   */
  void InjectButton(uint32_t buttonCode, unsigned int holdMs);

  inline void UpdateJoystick(SDL_Event& joyEvent)
  {
    m_joystick.Update(joyEvent);
  }

private:
  unsigned int m_triggerStart{};
  uint32_t m_triggerCode{};
  uint32_t m_horizontalStick{};
  uint32_t m_navigationStick{};
  unsigned int m_navigationTime{};
  unsigned int m_navigationDelay{};
  bool m_newHorizontalStick{};
  std::mutex m_injectMutex;
  uint32_t m_injectedButton{};
  unsigned int m_injectedUntil{};
  bool m_injectedHeld{};
  CJoystick m_joystick;
};
} // namespace PERIPHERALS
