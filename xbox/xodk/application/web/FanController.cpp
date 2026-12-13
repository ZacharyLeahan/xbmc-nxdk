// SPDX-License-Identifier: GPL-2.0-or-later
// SPDX-FileCopyrightText: 2005-2013 Team XBMC
// Xbox fan registers and 500 ms feedback loop based on Team XBMC's XBMC4Xbox
// Redux CFanController (xbmc/platform/xbox/utils/FanController.cpp).
#include "FanController.h"
#include "Thermals.h"
#include "ServiceBroker.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/log.h"
#include "XBDateTime.h"
#include "runtime/kernel/kernel.h"
#include <xodk/console/system.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>

namespace kodi::cooling
{
namespace
{
using Json = nlohmann::json;
constexpr uint64_t second = 10000000;
constexpr auto automatic = "system.autotemperature";
constexpr auto manual = "system.fanspeedcontrol";
constexpr auto target = "system.targettemperature";
constexpr auto minimum = "system.minfanspeed";
constexpr auto speed = "system.fanspeed";
constexpr auto recovery = "system.fanrestore";
constexpr auto audit = "system.fanlastchange";
struct Config
{
  bool curve{}, fixed{};
  int temp{55}, floor{10}, duty{20};
  Json Encode() const
  {
    return {{"curve", curve}, {"manual", fixed}, {"target_temp_c", temp},
            {"min_fan_percent", floor * 2}, {"manual_fan_percent", duty * 2}};
  }
  static Config Decode(const Json& j)
  {
    Config c{j.at("curve"), j.at("manual"), j.at("target_temp_c"),
             j.at("min_fan_percent").get<int>() / 2, j.at("manual_fan_percent").get<int>() / 2};
    if ((c.curve && c.fixed) || c.temp < 40 || c.temp > 68 || c.floor < 0 || c.floor > 50 ||
        c.duty < 0 || c.duty > 50) throw std::runtime_error("Invalid saved cooling settings");
    return c;
  }
};
std::recursive_mutex lock;
std::condition_variable_any wake;
std::thread worker;
bool running{}, batch{};
uint64_t nextRestoreAttempt{};
Config configured;
std::optional<Config> previous;
uint64_t deadline{}, nextStep{};
Json lastChange = nullptr;
std::string applied, fault;
int lastTemperature = -1;

auto Settings() { return CServiceBroker::GetSettingsComponent()->GetSettings(); }

Config Load()
{
  const auto s = Settings();
  return {s->GetBool(automatic), s->GetBool(manual), s->GetInt(target), s->GetInt(minimum), s->GetInt(speed)};
}

// The same typed setting setters as Settings.SetSettingValue. Callbacks fire synchronously.
// Batch the five values so the hardware sees a single transition.
bool Store(const Config& c)
{
  auto s = Settings();
  batch = true;
  const bool ok = s->SetInt(target, c.temp) && s->SetInt(minimum, c.floor) &&
                  s->SetInt(speed, c.duty) && s->SetBool(automatic, c.curve) && s->SetBool(manual, c.fixed);
  batch = false;
  return ok;
}

bool Write(unsigned reg, unsigned value)
{
  return NT_SUCCESS(HalWriteSMBusValue(0x20, reg, FALSE, value));
}

bool Release()
{
  if (!Write(0x05, 0)) { applied.clear(); return false; }
  applied = "smc_auto";
  return true;
}

bool Apply(const Config& c, bool leased, bool transition)
{
  const uint64_t now = KeQueryInterruptTime();
  const char* owner = c.curve ? "kodi_curve" : c.fixed ? (leased ? "server_manual" : "kodi_manual") : "smc_auto";
  if (!c.curve && !c.fixed)
  {
    if (applied == owner || Release()) { fault.clear(); return true; }
    fault = "SMC rejected automatic mode";
    return false;
  }
  ULONG actual{};
  const bool read = NT_SUCCESS(HalReadSMBusValue(0x20, 0x10, FALSE, &actual)) && actual <= 50;
  int desired = c.duty;
  if (c.curve)
  {
    const auto t = xodk::console::system::GetTemperatures();
    if (!read || !t || t->cpu <= 0 || t->board <= 0)
    {
      fault = "Cooling sensor unavailable";
      Release();
      return false;
    }
    const int hottest = std::max(t->cpu, t->board);
    if (applied != owner || transition) { nextStep = now; lastTemperature = hottest; }
    desired = actual;
    // One raw step (2%) every six seconds at steady temperature. React sooner to a rise.
    if (hottest > c.temp && (now >= nextStep || hottest > lastTemperature)) ++desired;
    if (hottest < c.temp - 1 && now >= nextStep && hottest <= lastTemperature) --desired;
    lastTemperature = hottest;
    desired = std::clamp(desired, c.floor, 50);
    if (desired != static_cast<int>(actual)) nextStep = now + 6 * second;
  }
  if (applied == owner && read && static_cast<int>(actual) == desired) { fault.clear(); return true; }
  // Only this controller touches fan mode/speed. Serialize the Redux custom-mode sequence.
  if (!Write(0x05, 1)) { fault = "SMC rejected custom mode"; Release(); return false; }
  std::this_thread::sleep_for(std::chrono::milliseconds(10));
  if (!Write(0x06, desired)) { fault = "SMC rejected fan duty"; Release(); return false; }
  applied = owner;
  fault.clear();
  return true;
}

void Record(const Config& old, const Config& changed, const char* reason, bool oldLease, bool newLease)
{
  lastChange = {{"timestamp", CDateTime::GetCurrentDateTime().GetAsW3CDateTime(true)},
                {"xbox_uptime_seconds", KeQueryInterruptTime() / second}, {"reason", reason},
                {"old", old.Encode()}, {"new", changed.Encode()}};
  lastChange["old"]["server_override"] = oldLease;
  lastChange["new"]["server_override"] = newLease;
  lastChange["new"]["expires_uptime_seconds"] = newLease ? Json(deadline / second) : Json(nullptr);
  CLog::Log(LOGINFO, "Xbox fan setting change {}", lastChange.dump());
  Settings()->SetString(audit, lastChange.dump());
}

bool Restore(const char* reason)
{
  if (!previous) return true;
  const Config saved = *previous;
  const Config old = configured;
  if (!Store(saved)) return false;
  configured = saved;
  const bool appliedOk = Apply(saved, false, true);
  if (!appliedOk) return false;
  Record(old, saved, reason, true, false);
  auto s = Settings();
  if (!s->SetString(recovery, "") || !s->Save()) return false;
  previous.reset();
  deadline = 0;
  return true;
}

int Integer(const Json& args, const char* key)
{
  const auto& v = args.at(key);
  if (!v.is_number_integer() || v < INT32_MIN || v > INT32_MAX) throw -32602;
  return v.get<int>();
}
}

void Start()
{
  std::lock_guard guard(lock);
  if (running) return;
  auto s = Settings();
  if (!s->GetSetting(recovery) || !s->GetSetting(audit) || !s->GetSetting(speed))
  {
    fault = "Install the matching Xbox cooling settings XML";
    return;
  }
  configured = Load();
  const auto saved = s->GetString(recovery);
  lastChange = Json::parse(s->GetString(audit), nullptr, false);
  if (lastChange.is_discarded()) lastChange = nullptr;
  if (!saved.empty())
  {
    try { previous = Config::Decode(Json::parse(saved)); }
    catch (const std::exception&) { previous = Config{}; }
    if (!Restore("startup_recovery")) { Release(); fault = "Cooling recovery failed"; return; }
  }
  if (configured.curve && configured.fixed) { configured.fixed = false; Store(configured); s->Save(); }
  running = true;
  Apply(configured, false, true);
  worker = std::thread([] {
    std::unique_lock guard(lock);
    while (running)
    {
      kodi::thermal::Tick();
      const bool expired = previous && KeQueryInterruptTime() >= deadline;
      Apply(expired ? *previous : configured, previous.has_value() && !expired, false);
      wake.wait_for(guard, std::chrono::milliseconds(500), [] { return !running; });
    }
  });
}

void FinishExpiry()
{
  std::lock_guard guard(lock);
  const uint64_t now = KeQueryInterruptTime();
  if (running && previous && now >= deadline && now >= nextRestoreAttempt)
  {
    nextRestoreAttempt = now + second;
    if (!Restore("ttl_expired")) CLog::Log(LOGERROR, "Retrying expired Xbox fan override restoration");
  }
}

void RestoreOverride(const char* reason)
{
  std::lock_guard guard(lock);
  if (running && !Restore(reason)) CLog::Log(LOGERROR, "Could not restore Xbox cooling settings");
}

void Stop()
{
  {
    std::lock_guard guard(lock);
    if (!running) return;
    RestoreOverride("shutdown");
    running = false;
    if (!Release()) CLog::Log(LOGERROR, "Could not hand Xbox fan back to SMC on exit");
  }
  wake.notify_all();
  if (worker.joinable()) worker.join();
}

void SettingChanged(const std::string& id)
{
  std::lock_guard guard(lock);
  if (!running || batch) return;
  auto next = Load();
  if (next.curve && next.fixed)
  {
    next.fixed = id == manual;
    next.curve = !next.fixed;
    Store(next);
  }
  const auto old = configured;
  const bool leased = previous.has_value();
  configured = next;
  // Editing an inactive curve setting or adjusting the temporary duty must not turn a
  // timed override into a permanent low-speed setting. Keep the original return mode.
  if (previous && next.fixed)
  {
    if (id == target) previous->temp = next.temp;
    if (id == minimum) previous->floor = next.floor;
    Settings()->SetString(recovery, previous->Encode().dump());
  }
  else
  {
    previous.reset();
    deadline = 0;
    Settings()->SetString(recovery, "");
  }
  Apply(configured, previous.has_value(), true);
  Record(old, configured, "kodi_settings", leased, previous.has_value());
  Settings()->Save();
}

void Change(const Json& args)
{
  std::lock_guard guard(lock);
  if (!running) throw std::runtime_error(fault.empty() ? "Cooling controller unavailable" : fault);
  FinishExpiry();
  const auto action = args.at("action").get<std::string>();
  Config next = previous.value_or(configured);
  uint64_t newDeadline = 0;
  if (action == "set_curve" && args.size() == 3)
  {
    next.curve = true;
    next.fixed = false;
    next.temp = std::clamp(Integer(args, "target_temp_c"), 40, 68);
    next.floor = (std::clamp(Integer(args, "min_percent"), 0, 100) + 1) / 2;
  }
  else if (action == "set_manual")
  {
    for (const auto& entry : args.items())
      if (entry.key() != "action" && entry.key() != "percent" && entry.key() != "force" &&
          entry.key() != "ttl_minutes") throw -32602;
    const bool force = args.value("force", false);
    const int ttl = args.contains("ttl_minutes") ? Integer(args, "ttl_minutes") : 60;
    if (ttl < 1) throw -32602;
    newDeadline = KeQueryInterruptTime() + uint64_t(ttl) * 60 * second;
    next.curve = false;
    next.fixed = true;
    next.duty = (std::clamp(Integer(args, "percent"), force ? 0 : 20, 100) + 1) / 2;
  }
  else if (action == "set_smc_auto" && args.size() == 1) { next.curve = false; next.fixed = false; }
  else throw -32602;

  auto s = Settings();
  const auto old = configured;
  const auto oldPrevious = previous;
  const auto oldDeadline = deadline;
  const auto oldRecord = lastChange;
  if (newDeadline && !previous) previous = old;
  // Save the pre-override profile before allowing temporary values to reach hardware or disk.
  if (newDeadline && !oldPrevious &&
      (!s->SetString(recovery, old.Encode().dump()) || !s->Save()))
  {
    previous = oldPrevious;
    s->SetString(recovery, "");
    throw std::runtime_error("Could not save the previous fan mode");
  }
  deadline = newDeadline;
  nextRestoreAttempt = 0;
  if (!newDeadline) previous.reset();
  if (Store(next) && Apply(next, newDeadline != 0, true))
  {
    configured = next;
    Record(old, next, action.c_str(), oldPrevious.has_value(), newDeadline != 0);
    if ((newDeadline || s->SetString(recovery, "")) && s->Save()) return;
  }
  const auto error = fault;
  previous = oldPrevious;
  deadline = oldDeadline;
  configured = old;
  lastChange = oldRecord;
  Store(old);
  Apply(old, oldPrevious.has_value(), true);
  s->SetString(recovery, previous ? previous->Encode().dump() : "");
  s->SetString(audit, oldRecord.is_null() ? "" : oldRecord.dump());
  s->Save();
  CLog::Log(LOGERROR, "Xbox fan change rolled back: {}", action);
  throw std::runtime_error(error.empty() ? "Could not commit cooling settings" : error);
}

Json State()
{
  std::lock_guard guard(lock);
  Json j = configured.Encode();
  j["controller_available"] = running;
  j["fan_owner"] = applied.empty() ? Json(nullptr) : Json(applied);
  j["owner_evidence"] = "Inferred from Kodi settings and the last accepted SMC mode command";
  j["controller_error"] = fault.empty() ? Json(nullptr) : Json(fault);
  j["manual_ttl_remaining_seconds"] = previous ?
      Json((deadline - std::min<uint64_t>(deadline, KeQueryInterruptTime()) + second - 1) / second) : Json(nullptr);
  j["last_change"] = lastChange;
  return j;
}
}
