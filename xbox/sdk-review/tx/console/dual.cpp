// SPDX-License-Identifier: MIT
// Copyright (c) 2027 Zach Leahan
#include "receipt.hpp"
#include <xodk/network/nic.hpp>
#include <atomic>
#include <cstring>
#include <algorithm>
#include <cstdint>
#include "runtime/kernel/kernel.h"
namespace nic = xodk::network::nic;
using namespace std::chrono;
using namespace std::chrono_literals;
constexpr unsigned N = 768, ring = 16;
alignas(4096) unsigned char data[2][N][256];
struct Token {
    std::atomic<unsigned> seen{};
};
Token tokens[2][N][4];
std::atomic<unsigned> submitted[2], done, errors, joined[2], active, overlaps;
std::atomic<bool> stop;
static void Receive(void *b, uint16_t)
{
    nic::ReleaseReceiveBuffer(b);
}
static void Done(void *ptr)
{
    if (static_cast<Token *>(ptr)->seen.fetch_add(1) != 0)
        ++errors;
    ++done;
}
static unsigned Parts(unsigned id, unsigned j)
{
    return 1 + ((j + id) % 4);
}
static void Send(unsigned id)
{
    for (unsigned j = 0; j < N && !stop; j++) {
        unsigned n = Parts(id, j);
        nic::TransmitBuffer packet[4]{};
        for (unsigned k = 0; k < n; k++) {
            auto *bytes = data[id][j] + 64 * k;
            packet[k] = {bytes, 64, Done, &tokens[id][j][k]};
        }
        if (!nic::ReserveTransmitBuffers(n)) {
            ++errors;
            stop = true;
            break;
        }
        if (active.fetch_add(1))
            ++overlaps;
        if (j % 16 == 0) {
            ++joined[id];
            auto deadline = steady_clock::now() + 500ms;
            while (joined[1 - id] < joined[id] && !stop) {
                if (steady_clock::now() > deadline) {
                    ++errors;
                    stop = true;
                    break;
                }
                std::this_thread::sleep_for(1ms);
            }
        }
        nic::SubmitTransmitBuffers(packet, n);
        ++submitted[id];
        --active;
    }
}
#ifdef MEASURE
extern "C" {
extern unsigned nIsr, nGuard, nMasked, unpaired, delaySamples[8192], guardSamples[2048], maskedSamples[2048];
}
static void Stats(const char *s, unsigned *a, unsigned n, unsigned cap)
{
    if (!n || n > cap) {
        Log("%s invalid n=%u\n", s, n);
        return;
    }
    std::sort(a, a + n);
    Log("%s n=%u min=%u p50=%u p95=%u p99=%u max=%u\n", s, n, a[0], a[(n - 1) / 2], a[(95 * n - 1) / 100],
        a[(99 * n - 1) / 100], a[n - 1]);
}
#endif
int main()
{
#ifdef MEASURE
    Begin("timed");
#else
    Begin("dual");
#endif
    if (nic::Start(16, Receive, ring, nullptr) != nic::StartResult::SUCCESS) {
        Log("start failed\n");
        End(false);
    }
    std::this_thread::sleep_for(1500ms);
    unsigned expected = 0;
    for (unsigned id = 0; id < 2; id++)
        for (unsigned j = 0; j < N; j++) {
            auto *p = data[id][j];
            // Self-addressed test frames, XODK test EtherType. No external peer.
            std::memcpy(p, nic::GetMacAddress(), 6);
            std::memcpy(p + 6, p, 6);
            p[12] = 0x88;
            p[13] = 0xb5;
            p[14] = id;
            p[15] = j;
            p[16] = j >> 8;
            expected += Parts(id, j);
        }
    Log("ready frames=%u descriptors=%u ring=%u\n", 2 * N, expected, ring);
    std::thread a(Send, 0u), b(Send, 1u);
    a.join();
    b.join();
    auto deadline = steady_clock::now() + 3s;
    while (done < expected && steady_clock::now() < deadline)
        std::this_thread::sleep_for(1ms);
    const unsigned before = done.load();
    unsigned bad = 0;
    for (unsigned id = 0; id < 2; id++)
        for (unsigned j = 0; j < N; j++)
            for (unsigned k = 0; k < 4; k++)
                if (tokens[id][j][k].seen != (k < Parts(id, j) ? 1u : 0u))
                    ++bad;
    nic::Stop();
    bool ok = before == expected && done == before && bad == 0 && errors == 0 && submitted[0] == N &&
              submitted[1] == N && overlaps >= N / 16;
    Log("sent=%u,%u overlap=%u doneBeforeStop=%u after=%u bad=%u errors=%u\n", submitted[0].load(), submitted[1].load(),
        overlaps.load(), before, done.load(), bad, errors.load());
#ifdef MEASURE
    Log("counterHz=%u unpaired=%u\n", unsigned(KeQueryPerformanceFrequency()), unpaired);
    Stats("publish", guardSamples, nGuard, 2048);
    Stats("isrToDpc", delaySamples, nIsr, 8192);
    Stats("duringGuard", maskedSamples, nMasked, 2048);
    ok = ok && nGuard == 2 * N && nIsr > 0 && nIsr <= 8192 && unpaired == 0;
#endif
    End(ok);
}
