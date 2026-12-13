// SPDX-License-Identifier: GPL-2.0-or-later
#include "threads/Event.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>
#ifdef KODI_COMPARE_NXDK_CONDITIONS
#include <condition_variable>
#include <mutex>
#include <hal/xbox.h>
#include <windows.h>
#endif

namespace
{
void WriteResult(const char* path, const char* text)
{
  if (auto* file = std::fopen(path, "w"))
  {
    std::fputs(text, file);
    std::fclose(file);
  }
}
#ifdef KODI_COMPARE_NXDK_CONDITIONS
// The same auto-reset contract as the single-waiter CEvent route below.
// Use libc++'s condition_variable directly, including its timed wait.
class StandardEvent
{
public:
  bool Wait(std::chrono::milliseconds timeout)
  {
    std::unique_lock<std::mutex> lock(m_mutex);
    ++m_waiters;
    const bool woke = m_condition.wait_for(lock, timeout, [this] { return m_signaled; });
    --m_waiters;
    if (woke)
      m_signaled = false;
    return woke;
  }

  void Set()
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_signaled = true;
    m_condition.notify_one();
  }

  unsigned int getNumWaits()
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_waiters;
  }

private:
  std::mutex m_mutex;
  std::condition_variable m_condition;
  unsigned int m_waiters{};
  bool m_signaled{};
};
#endif

template<class Event>
int Check(const char* path)
{
  using namespace std::chrono_literals;
  using Clock = std::chrono::steady_clock;
  WriteResult(path, "running=initial-timeout\n");
  Event event;
  const auto start = Clock::now();
  const bool timedOut = !event.Wait(20ms);
  const auto timeoutMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start);
  WriteResult(path, "running=pre-signaled-auto-reset\n");
  event.Set();
  const bool preSignaled = event.Wait(0ms) && !event.Wait(0ms);

  unsigned int passed = 0;
  long long maxWakeMs = 0;
  WriteResult(path, "running=blocked-wake-reset\n");
  for (unsigned int trial = 0; trial < 32; ++trial)
  {
    bool woke = false;
    Clock::time_point returned;
    std::thread waiter([&] {
      woke = event.Wait(2s);
      returned = Clock::now();
    });
    // getNumWaits takes the event mutex. Observing one waiter means Wait has
    // released that mutex inside the condition-variable wait.
    const auto deadline = Clock::now() + 1s;
    while (!event.getNumWaits() && Clock::now() < deadline)
      std::this_thread::sleep_for(1ms);
    const bool waiting = event.getNumWaits() == 1;
    const auto signal = Clock::now();
    event.Set();
    waiter.join();
    const auto wakeMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(returned - signal).count();
    maxWakeMs = std::max<long long>(maxWakeMs, wakeMs);
    if (waiting && woke && wakeMs >= 0 && wakeMs < 500 && !event.Wait(0ms))
      ++passed;
    else
      break;
  }
  char result[200];
  std::snprintf(result, sizeof(result),
                "timeout=%d timeoutMs=%lld preSignaled=%d blockedWakeReset=%u/32 maxWakeMs=%lld\n",
                timedOut, static_cast<long long>(timeoutMs.count()), preSignaled, passed, maxWakeMs);
  ::printf("%s", result);
  WriteResult(path, result);
  return !(timedOut && timeoutMs >= 15ms && preSignaled && passed == 32);
}
} // namespace

int main()
{
#ifdef KODI_COMPARE_NXDK_CONDITIONS
  // A broken wait must still leave its last phase on disk and return the console.
  std::thread([] { Sleep(30000); XLaunchXBE("E:\\Dashboard\\default.xbe"); }).detach();
  const int adapter = Check<CEvent>("D:\\event-adapter.txt");
  const int standard = Check<StandardEvent>("D:\\event-standard.txt");
  XLaunchXBE("E:\\Dashboard\\default.xbe");
  return adapter || standard;
#else
  return Check<CEvent>("D:\\kodi-event-check.txt");
#endif
}
