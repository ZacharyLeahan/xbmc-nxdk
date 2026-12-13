// SPDX-License-Identifier: GPL-2.0-or-later
#include "Thermals.h"
#include "FanController.h"
#include <mutex>

#include "runtime/kernel/kernel.h"
#include <xodk/console/system.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <stdexcept>
#include <string>

namespace kodi::thermal
{
namespace
{
using Json = nlohmann::json;
constexpr uint64_t ticksPerSecond = 10000000;
constexpr int interval = 15;
constexpr int retainedMinutes = 240;
constexpr int missing = -1000;

struct Sample
{
  uint64_t ticks;
  int cpu, board, raw;
};
std::array<Sample, retainedMinutes * 60 / interval> samples;
size_t nextSlot = 0, count = 0;
uint64_t nextSample = 0;
std::mutex historyLock;

Sample Read(uint64_t ticks)
{
  Sample s{ticks, missing, missing, missing};
  if (const auto temperatures = xodk::console::system::GetTemperatures())
  {
    s.cpu = temperatures->cpu;
    s.board = temperatures->board;
  }
  ULONG raw{};
  if (NT_SUCCESS(HalReadSMBusValue(0x20, 0x10, FALSE, &raw)) && raw <= 50)
    s.raw = static_cast<int>(raw);
  return s;
}

Json Value(int v) { return v == missing ? Json(nullptr) : Json(v); }

Json Identity()
{
  // PIC command 1 returns successive ASCII version bytes. Reset only its string cursor.
  Json version = nullptr, family = nullptr;
  if (NT_SUCCESS(HalWriteSMBusValue(0x20, 1, FALSE, 0)))
  {
    std::string id;
    ULONG c{};
    for (int i = 0; i < 3 && NT_SUCCESS(HalReadSMBusValue(0x20, 1, FALSE, &c)) &&
                          c >= 0x21 && c <= 0x7e; ++i)
      id.push_back(static_cast<char>(c));
    if (id.size() == 3) version = id;
  }
  ULONG ignored{};
  // Same encoder-family identification used by Kodi's System Information screen.
  if (NT_SUCCESS(HalReadSMBusValue(0x8a, 0, FALSE, &ignored))) family = "1.0-1.3 family";
  else if (NT_SUCCESS(HalReadSMBusValue(0xd4, 0, FALSE, &ignored))) family = "1.4 family";
  else if (NT_SUCCESS(HalReadSMBusValue(0xe0, 0, FALSE, &ignored))) family = "1.6 family";
  return {{"board_revision", family}, {"smc_version", version}};
}

struct Stats
{
  int n{}, sum{}, low{}, high{};
  void Add(int value)
  {
    if (value == missing) return;
    low = n ? std::min(low, value) : value;
    high = n ? std::max(high, value) : value;
    sum += value;
    ++n;
  }
  Json Result() const
  {
    if (!n) return nullptr;
    return {{"count", n}, {"min", low}, {"max", high}, {"average", double(sum) / n}};
  }
};
}

void Tick()
{
  const uint64_t now = KeQueryInterruptTime();
  if (now < nextSample) return;
  nextSample = now + interval * ticksPerSecond;
  const auto sample = Read(now);
  std::lock_guard guard(historyLock);
  samples[nextSlot] = sample;
  nextSlot = (nextSlot + 1) % samples.size();
  count = std::min(count + 1, samples.size());
}

nlohmann::json State()
{
  static const Json identity = Identity();
  auto result = identity;
  const auto s = Read(KeQueryInterruptTime());
  result.update(Json{{"cpu_celsius", Value(s.cpu)}, {"board_near_gpu_celsius", Value(s.board)},
                     {"fan_raw", Value(s.raw)}, {"fan_duty_percent", s.raw == missing ? Json(nullptr) : Json(2 * s.raw)},
                     {"sample_age_ms", (KeQueryInterruptTime() - s.ticks) / 10000},
                     {"xbox_uptime_seconds", s.ticks / ticksPerSecond}});
  result.update(kodi::cooling::State());
  return result;
}

nlohmann::json History(int minutes)
{
  if (minutes < 1 || minutes > retainedMinutes) throw -32602;
  const uint64_t now = KeQueryInterruptTime();
  const uint64_t window = minutes * 60 * ticksPerSecond;
  const auto since = now > window ? now - window : 0;
  std::lock_guard guard(historyLock);
  const size_t oldest = (nextSlot + samples.size() - count) % samples.size();
  size_t first = 0;
  while (first < count && samples[(oldest + first) % samples.size()].ticks < since) ++first;
  const size_t stride = std::max<size_t>(1, (count - first + 47) / 48);
  Json series = Json::array();
  Stats cpu, board, fan;
  size_t observed = 0;
  for (size_t i = first; i < count; ++i)
  {
    const auto& s = samples[(oldest + i) % samples.size()];
    cpu.Add(s.cpu);
    board.Add(s.board);
    fan.Add(s.raw);
    if (observed++ % stride == 0 || i + 1 == count)
      series.push_back({{"uptime_seconds", s.ticks / ticksPerSecond}, {"cpu_c", Value(s.cpu)},
                        {"board_c", Value(s.board)}, {"fan_raw", Value(s.raw)}});
  }
  return {{"requested_minutes", minutes}, {"sample_interval_seconds", interval}, {"retention_minutes", retainedMinutes},
          {"sample_count", observed}, {"series_stride", stride}, {"series", series},
          {"cpu_c", cpu.Result()}, {"board_c", board.Result()}, {"fan_raw", fan.Result()}};
}
}
