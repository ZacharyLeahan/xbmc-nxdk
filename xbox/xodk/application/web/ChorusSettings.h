// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "settings/windows/GUIWindowSettingsCategory.h"

#include <chrono>

class CChorusSettings : public CGUIWindowSettingsCategory
{
public:
  void FrameMove() override;
  bool OnMessage(CGUIMessage& message) override;
  bool OnAction(const CAction& action) override;

protected:
  std::shared_ptr<CSettingSection> GetSection() override;
  void OnClick(const BaseSettingControlPtr& control) override;
  int GetSettingLevel() const override;
  bool AllowResettingSettings() const override { return false; }

private:
  std::chrono::steady_clock::time_point m_nextCheck{};
  bool m_advanced{false};
  bool m_standard{true};
  std::string m_category;
  std::string m_qrUrl;
  std::string m_pairImage;
  unsigned m_pairSerial{};
};
