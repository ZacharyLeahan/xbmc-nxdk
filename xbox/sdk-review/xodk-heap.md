# Optional periodic heap sampling

[Review standard](README.md) · [Recorder change](heap/heap.patch) · [Standalone test](heap/main.cpp) · [MIT](heap/LICENSE)

| Field | Value |
| --- | --- |
| Checked | 2027-01-02 |
| Owner | kooscode/xodk |
| PR | https://github.com/kooscode/xodk/pull/23 |
| Base | 7c1e57e22536b136230200f2727bd28aff652ad1 |
| Candidate | 9a8b274ea1b9cf5457e5bb9142ed8683a8f87dad |
| Candidate tree | d6007e3d2ee615bb1888ffdde549d841d8d70948 |
| Tested | 9a8b274ea1b9cf5457e5bb9142ed8683a8f87dad |
| Target | console |
| Risk | hardware |
| Rig | Original Xbox, 128 MiB, 1.0.5838.1, LLVM 21.1.8, Windows XODK v0.1.16. |
| Stock XBE | daa6947c7f750e0b66e4a19dab61e9aa7f7723b9b3262431e43860252df06b65 |
| Patched XBE | 5c0ef6e17ee00bb854b8810d8c01741c4166a384e5f45d2a5a413ef4746e3986 |
| Evidence | heap/heap.patch |
| SHA256 | bb43b23aaf03e9cb23663990036481debb12df7cb30498d3067d8d9650e1159b |
| Claim | Titles can suppress periodic heap walks while keeping the initial and requested snapshots. |
| Credit | XODK profiler contributors. The Omega investigation measured the cost in a playback workload. |
| Protocol | Four fresh 121-frame recordings per title. Read COUNT names and snapshot records in memory after Stop, reject a wrapped ring. |
| Pass rule | Three samples by default, zero while disabled across a restart, three after restoring. Two populated snapshots per recording, 121 free-memory and 121 allocation counts. |
| Before | [Stock](heap/heapa.txt) had 3, 3, 3, 3 periodic heap counts. |
| After | [Candidate](heap/heapb.txt) had 3, 0, 0, 3. |
| Controls | All eight runs retained snapshots on frames 1 and 33 and both per-frame counters. The C entry point restored sampling. |
| Limits | Trial 2 writes the recorder start request locally. No live PC debugger, timing comparison or change to the capture format. |
| Next | Await upstream review and CI. Track merge, release and adoption separately. |

The [earlier paired CPU capture](../xodk/tests/playback/p3/XODK-PROFILER.md) measured 24.72 ms lower mean thread residency at three periodic samples with a local edit. That motivates the option. This run tests the API and counter behavior only. Memory snapshots still scan the heap, and an absent periodic series cannot provide a high-water mark.

## Reproduce

Create two clean copies of Base and apply [the change](heap/heap.patch) to B. In a fresh copy of [the harness](heap) for each arm, set TREE to the selected source root and SDK to the extracted release SDK. Use absolute paths with forward slashes and SOURCE_DATE_EPOCH=1798801147. Use a Windows GNU Make environment with the release LLVM toolchain. Copy the two headers from TREE/src/profile/profile.h and profile.hpp into include/xodk/profile/. The harness compiles the selected recorder and C wrappers directly, so it can inspect the ring without introducing a runtime inspection API.

~~~sh
make SDK="$SDK" TREE="$TREE" XODK_BUILD_DIR=build/a
# In the second copy with B headers and source
make SDK="$SDK" TREE="$TREE" XODK_BUILD_DIR=build/b EXTRA=-DHAS_HEAP_OPTION
~~~

Deploy the respective build folder's xbox/default.xbe to a fresh writable directory. Verify the image against the local build and read probe.log after dashboard recovery. The sequence uses the default, C++ disable, restart through the request word and C enable. The stock title repeats the same recordings without the setters. Each enabled run checks frames 1, 61 and 121. Both uploaded images and the dashboard and fallback were verified.
