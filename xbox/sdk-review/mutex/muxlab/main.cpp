// SPDX-License-Identifier: MIT
#include "receipt.hpp"
#include <atomic>
#include <condition_variable>
#include <mutex>
using namespace std::chrono_literals;

namespace {
std::atomic<int> inside{}, errors{}, completed{};
std::mutex gate;
std::recursive_mutex recursive;
std::condition_variable ready;
int turn;
void TakeTurns(int id)
{
    for (int i = 0; i < 512; ++i) {
        std::unique_lock guard(gate);
        if (!ready.wait_for(guard, 2s, [id] { return turn == id; }) || !guard.owns_lock()) {
            ++errors;
            return;
        }
        turn = 1 - id;
        ++completed;
        guard.unlock();
        ready.notify_one();
    }
}

void Contend()
{
    for (int i = 0; i < 4096; ++i) {
        std::unique_lock guard(gate, std::defer_lock);
        if (i % 2 == 0 || !guard.try_lock())
            guard.lock();
        if (inside.fetch_add(1) != 0)
            ++errors;
        if (i % 256 == 0)
            std::this_thread::yield();
        if (inside.fetch_sub(1) != 1)
            ++errors;
        ++completed;
    }
}
}

int main()
{
    Begin("mutex");
    std::thread([] {
        std::this_thread::sleep_for(40s);
        Log("timeout\n");
        End(false);
    }).detach();
    std::thread workers[4];
    for (auto &worker : workers)
        worker = std::thread(Contend);
    for (auto &worker : workers)
        worker.join();
    Log("contended %d errors %d\n", completed.load(), errors.load());
    bool ok = completed.exchange(0) == 16384;
    recursive.lock();
    if (!recursive.try_lock())
        End(false);
    recursive.unlock();
    std::thread competitor([] {
        if (recursive.try_lock()) {
            ++errors;
            recursive.unlock();
        }
    });
    competitor.join();
    recursive.unlock();
    std::thread successor([] {
        std::lock_guard guard(recursive);
        ++completed;
    });
    successor.join();
    Log("recursive successors %d errors %d\n", completed.load(), errors.load());
    ok &= completed.exchange(0) == 1;
    std::thread first(TakeTurns, 0), second(TakeTurns, 1);
    first.join();
    second.join();
    std::unique_lock guard(gate);
    bool timeout = ready.wait_for(guard, 10ms) == std::cv_status::timeout;
    Log("turns %d timeout %d owns %d errors %d\n", completed.load(), timeout, guard.owns_lock(), errors.load());
    ok &= completed == 1024 && timeout && guard.owns_lock() && errors == 0;
    guard.unlock();
    End(ok);
}
