// SPDX-License-Identifier: MIT
#include "receipt.hpp"
#include <atomic>
#include <mutex>
using namespace std::chrono_literals;

namespace {
std::mutex gate;
std::atomic<void *> target{};
std::atomic<int> phase{};
std::atomic<bool> held{}, overlap{}, queued{};

void Wait(int expected)
{
    while (phase.load() < expected)
        std::this_thread::sleep_for(1ms);
}
}

void Schedule(void *mutex, int step)
{
    if (mutex != target.load())
        return;
    phase = step;
    if (step == 5)
        queued = true;
    else
        Wait(step + 1);
}

int main()
{
    Begin("mutex schedule");
    std::thread([] {
        std::this_thread::sleep_for(25s);
        Log("timeout phase %d\n", phase.load());
        End(false);
    }).detach();
    for (int test = 0; test < 2; ++test) {
        phase = 0;
        held = overlap = queued = false;
        gate.lock();
        target = gate.native_handle();
        std::thread fast([test] {
            Wait(3);
            if (test == 0)
                gate.lock();
            else if (!gate.try_lock())
                End(false);
            held = true;
            phase = 4;
            Wait(5);
            held = false;
            gate.unlock();
            phase = 6;
        });
        std::thread slow([] {
            gate.lock();
            overlap = held.load();
            if (!queued.load()) {
                // Both returned success. Let the fast owner release the one
                // physical lock. Do not unlock the same mutex twice.
                phase = 5;
                return;
            }
            gate.unlock();
        });
        Wait(1);
        gate.unlock();
        phase = 2;
        slow.join();
        fast.join();
        target = nullptr;
        bool free = gate.try_lock();
        if (free)
            gate.unlock();
        Log("test %d overlap %d queued %d released %d phase %d\n", test, overlap.load(), queued.load(), free, phase.load());
        if (!free || phase != 6 || overlap == queued)
            End(false);
    }
    End(true);
}
