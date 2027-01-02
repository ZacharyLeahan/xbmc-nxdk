// SPDX-License-Identifier: MIT
#include "profile/profile.cpp"
#include <xodk/profile/profile.h>
#include "receipt.hpp"
namespace prof = xodk::profile;

bool Run(int trial)
{
#ifdef HAS_HEAP_OPTION
    if (trial == 1)
        prof::SetHeapSampling(false);
    if (trial == 3)
        xodk_profile_set_heap_sampling(true);
#endif
    auto &state = xodk_profile_state;
    if (trial == 2) {
        state.requestedRingBytes = 512 * 1024;
        state.request = 1;
        prof::EndFrame();
    } else if (prof::Start({.ringBytes = 512 * 1024}) != prof::StartResult::SUCCESS) {
        return false;
    }
    if (!prof::IsRecording())
        return false;
    for (unsigned step = 0; step < 122 && state.frames < 121; ++step) {
        if (state.frames == 32)
            prof::Snapshot();
        prof::EndFrame();
    }
    prof::Stop();
    int frame = 0, samples = 0, free = 0, allocations = 0;
    auto *events = reinterpret_cast<const prof::Event *>(state.ring);
    if (state.written.load() > state.capacity)
        return false;
    for (unsigned i = 0; i < state.written.load(); ++i) {
        auto &event = events[i];
        if (event.type == static_cast<uint8_t>(prof::EventType::FRAME))
            frame = event.value;
        if (event.type != static_cast<uint8_t>(prof::EventType::COUNT) || !event.name)
            continue;
        auto *name = reinterpret_cast<const char *>(event.name);
        if (!std::strcmp(name, "heap used")) {
            if (frame != 1 + 60 * samples)
                return false;
            ++samples;
        }
        free += !std::strcmp(name, "free memory");
        allocations += !std::strcmp(name, "allocations a frame");
    }
    auto *snap = reinterpret_cast<const prof::MemorySnapshot *>(state.memorySnapshots);
    Log("trial %d frames %d heap %d free %d alloc %d snapshots %u at %u %u\n",
        trial, frame, samples, free, allocations, state.memorySnapshotWritten.load(), snap[0].frame, snap[1].frame);
    int expected = 3;
#ifdef HAS_HEAP_OPTION
    if (trial == 1 || trial == 2)
        expected = 0;
#endif
    return frame == 121 && samples == expected && free == 121 && allocations == 121 &&
           state.memorySnapshotWritten.load() == 2 && snap[0].frame == 1 && snap[1].frame == 33 &&
           snap[0].heapUsedBytes && snap[1].heapUsedBytes;
}
int main()
{
    Begin("heap");
    bool ok = true;
    for (int trial = 0; trial < 4; ++trial)
        ok &= Run(trial);
    End(ok);
}
