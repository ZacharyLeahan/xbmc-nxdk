# XODK upstream candidates for Kodi Omega

[Review standard](sdk-review/README.md) · [NXDK ledger](NXDK-UPSTREAM-CANDIDATES.md) · [Ethernet test results](sdk-review/tx/console/README.md)

**January 2, 2027** · Reviewed [XODK v0.1.16](https://github.com/kooscode/xodk/releases/tag/v0.1.16) and dev-main at [7c1e57e2](https://github.com/kooscode/xodk/commit/7c1e57e22536b136230200f2727bd28aff652ad1), including public issues and PRs through #20. [Changes since the beta](https://github.com/kooscode/xodk/compare/95f3df3fa0dda94e9c685883062b5909cacb977c...7c1e57e22536b136230200f2727bd28aff652ad1)

## Active proposals

### Submitted

| Priority | Review | Candidate and status | Proposed change and evidence needed |
| --- | --- | --- | --- |
| 1 | [Submitted](sdk-review/xodk-profiler.md) | [Single-snapshot text report](#profile-reports-with-one-memory-snapshot) | [XODK PR #20](https://github.com/kooscode/xodk/pull/20) awaits review. Stock plus the test passed 237/238. With the [fix](sdk-review/profiler/profiler.patch) all 238 passed. |

### Ready for submission

| Priority | Review | Candidate and status | Proposed change and evidence needed |
| --- | --- | --- | --- |
| 2 | [Ready](sdk-review/xodk-tx.md) | [NIC transmit publication](#transmit-descriptor-ownership) | Forced two-sender early releases fell from 50/50 to 0/50. [Console checks](sdk-review/tx/console/README.md) covered concurrent sends, mock debugger sharing and dispatch timing. |

### Under validation

| Priority | Review | Candidate and status | Proposed change and evidence needed |
| --- | --- | --- | --- |
| 3 | [Draft](sdk-review/xodk-mutex.md) | [C++ mutex ownership](#mutex-ownership-across-preemption) | The host test reproduced two owners and the retry preserved one. Check progress, recursive locks and condition variables on target. |

### Research backlog

| Priority | Review | Candidate and status | Proposed change and evidence needed |
| --- | --- | --- | --- |
| 4 | Explore | **Periodic heap sampling distorts CPU captures.** | A controlled original Xbox run isolated 24.72 ms of main-thread work every 60 recorder frames. Let CPU captures opt out of the periodic heap walk while preserving snapshots. [OXOS comparison, recorder sites and prior PRs](xodk/tests/playback/p3/XODK-PROFILER.md) |
| 5 | Explore | **Caller-supplied MPEG input verified.** Kodi accepts a seekable reader and handles short reads across packet boundaries. [Fork demuxer](port/lib/xodk-video/media/video/program_stream.cpp) | On the same fixture, the fork matched upstream v0.1.13 on audio and video bytes, picture timestamps, seeks and EOF. A physical Xbox played and sought through both disk and HTTP copies. Propose the reader contract and fragmented-read regression upstream. [Hardware results](tools/xodk-hardware/RESULTS.md#mpeg-program-stream-input) |
| 6 | Explore | **Receive buffers exhausted under CPU load.** | [Standalone reproduction and application comparison](#receive-buffers-under-load). Expose counters and test concurrent receivers under CPU load. |
| 7 | Explore | **Compacted unwind data can still cost image RAM.** | [Matched xemu boots and scope](xodk/tests/playback/limited/SDK.md) show 364 extra committed pages from two preload ranges in one large Omega build. Preserve fixed addresses and every live byte while teaching the converter to honor proven trailing holes. Recheck exception propagation, titles with other section layouts, and the physical loader before proposing a general fix. [PR #14](https://github.com/kooscode/xodk/pull/14) concerns reproducibility, a separate cxbe change. |
| 8 | Explore | **CMake with the public SDK works for a minimal C++ title.** [Tested toolchain](xodk/tests/ram/release-toolchain.cmake) | The v0.1.13 compiler and linker wrappers built the RAM probe without an XODK source checkout. It booted on the upgraded Xbox. A small example and reusable packaging step are candidates for upstream discussion. [Build inputs and hardware result](tools/xodk-hardware/RESULTS.md#cmake-with-an-extracted-release) |
| 9 | Explore | **Public virtual network interface lifecycle.** | Expose attach, input, output and detach through the public SDK. See the physical Ethernet probe below. |

## Resolved upstream

Our [floating-point header PR #1](https://github.com/kooscode/xodk/pull/1) merged on December 3, 2026. [Merge commit](https://github.com/kooscode/xodk/commit/d8e1ced530175eaf1afea9e2016186dfaf6613a7)

[Memory release](#1-fix-incomplete-memory-release-across-kernel-reservations) landed in v0.1.14 via ChrisGPlugs' [PR #8](https://github.com/kooscode/xodk/pull/8). The paired downstream movie-stop run remains open. The [release history](#contribution-and-release-history) tracks 128 MiB packaging, viewport behavior and other prior work. The stable Windows LLVM lookup already checks for clang.exe.

## Evidence and open questions

### Transmit descriptor ownership

In [XODK 0.1.16-BETA nic.cpp](https://github.com/kooscode/xodk/blob/95f3df3fa0dda94e9c685883062b5909cacb977c/src/network/nic/nic.cpp), submission increases the pending count before setting the first descriptor valid. An earlier interrupt's completion DPC can now see a pending descriptor with VALID clear. The normal interpretation is that DMA finished. Here it has yet to start. This risks early release of a slot, page lock and completion callback. An atomic increment alone leaves that gap. The existing producer lock does not exclude the DPC.

The [wider candidate](sdk-review/xodk-tx.md) protects the tail claim through kick. The earlier, narrower guard described below leaves a second producer schedule open. The host interleaving test and [physical comparison](xodk/tests/network/bulk/RESULTS.md) support fixing this in XODK. Follow the SDK's [shared-card precedent](https://github.com/kooscode/xodk/blob/95f3df3fa0dda94e9c685883062b5909cacb977c/src/network/nic/shared_card.cpp#L111-L124) on a uniprocessor. Raise to DPC level immediately before adding to pending, set VALID, kick the NIC, then restore the caller's IRQL. Keep reservations, potentially blocking operations and DMA preparation outside. Review mixed producers and shared-card configurations upstream. Remove the version-checked override from the private Beta 2 branch (`1c988949e3`) once a pinned SDK includes equivalent protection and passes the paired tests.

On January 1, 2027 the upstream issue and PR review found no equivalent report. [Issue 15](https://github.com/kooscode/xodk/issues/15) concerns an FTP library. The [earlier transmit timeout change](https://github.com/kooscode/xodk/commit/a1d19cde97e3) addresses waiting for capacity. A specific lost connection still requires its own trace. No NXDK code is involved.

A source review of XODK `9da9255c` found that the video API still takes a filesystem path. The earlier build used `95f3df3f`. A caller-supplied reader would let disk, HTTP and memory inputs share the decoder. XODK also manages a network interface internally. The interface proposal would expose a supported lifecycle in the packaged SDK and rerun the existing Ethernet probe using only public headers. [Video API](https://github.com/kooscode/xodk/blob/9da9255cbc6b0e5f0b6df9e9815acdffac61d954/src/media/video/video.hpp) · [Internal interface](https://github.com/kooscode/xodk/blob/9da9255cbc6b0e5f0b6df9e9815acdffac61d954/src/network/stack_thread.h) · [Packaged network headers](https://github.com/kooscode/xodk/blob/9da9255cbc6b0e5f0b6df9e9815acdffac61d954/src/network/network.mk)

### Profile reports with one memory snapshot

A 500 Hz CPU capture from a 128 MiB Xbox running OXOS 0.6.11-BETA produced a valid profile with one memory snapshot. The Windows XODK 0.1.16-BETA CLI exited 1 with `KeyError: 'change'` during `profile report`. The [memory map builder](https://github.com/kooscode/xodk/blob/95f3df3fa0dda94e9c685883062b5909cacb977c/tools/xodk/xodk.py#L7609) computes a delta only when a previous snapshot exists. The [report printer](https://github.com/kooscode/xodk/blob/95f3df3fa0dda94e9c685883062b5909cacb977c/tools/xodk/xodk.py#L9865) assumes it always exists. The same lookup was present on [dev-main](https://github.com/kooscode/xodk/blob/c5199f9ac0d7216e5275cc140d03e657b8495ab5/tools/xodk/xodk.py) on December 31. The December 31 search found no matching issue or PR. PRs [#11](https://github.com/kooscode/xodk/pull/11) and [#16](https://github.com/kooscode/xodk/pull/16) concern separate work.

On stable, the [isolated regression](sdk-review/xodk-profiler.md) uses the SDK's existing fixture. Run the [reviewer script](sdk-review/profiler/check.py) from an XODK clone containing v0.1.16. The single-snapshot failure disappears with the guard. The zero and two snapshot text outputs and all three JSON outputs remain byte-identical.

### YouTube texture upload experiment

On the same console and 720p stream, changing long, aligned linear single-byte texture rows to SSE streaming stores gave 282 presentations in 19.506 s versus 281 in 19.436 s with stock XODK. Both round to 14.46 fps. No SDK change proposed. The [decoder and playback work](YOUTUBE-RESOLUTION-TRIALS.md) belongs to Omega and its FFmpeg build. This experiment did not exercise NXDK.

### NV2A texture borrowing and readback

**Follow-up on the 128 MiB Xbox.** A [matched 720p25 trial](xodk/tests/playback/p3/README.md) now keeps the H.264 implementation, uniform 1408/704 pitches, allocation policy and source sequence fixed. Over the first 600 consecutive draws the copy control delivered 22.67 fps. One fenced borrowed set reached 24.58 fps. Three independently fenced sets reached 25.09 fps and removed 63 busy fallbacks seen in the one-set trial. All three slowed later. Numbered local High-profile playback delivered all 480 pictures in order. The tested binder is a pinned private adapter. The previous offset experiment is still excluded.

**Candidate API.** Let OpenGL clients import a bounded set of pitched linear L8 planes and retire the caller's ownership with a completion fence. Validate address, range, alignment and ownership for every plane before changing any binding. Define cache visibility, lifetime on context teardown, timeout and allocation failure. Retain an ordinary upload fallback. Test real reuse under memory pressure, pause, crop, seek, repeated shutdown, color and GPU timeouts before recommending general adoption. The [current back-buffer API](https://github.com/kooscode/xodk/blob/c5199f9ac0d7216e5275cc140d03e657b8495ab5/src/engines/opengl/gl.hpp) covers the window. The review through issue and PR 18 found no equivalent import proposal. [PR 11](https://github.com/kooscode/xodk/pull/11) covered viewport clipping. The [host and physical test recipe](xodk/player/pentium3-trial/ring/README.md) stays opt-in.

**Earlier evidence.** The [physical H.264 trial](YOUTUBE-RESOLUTION-TRIALS.md#nv2a-and-h264-on-the-original-xbox) confirmed direct sampling of decoder memory on XODK 0.1.16-BETA. With the same revised CPU decoder, normal uploads showed 16.60 fps and borrowed textures showed 17.38 fps. Direct binding also changed allocation, stride and synchronization. Keep this exploratory until repeated tests isolate a gain and cover fallback under contiguous-memory pressure.

The [chroma probe](xodk/tests/h264/README.md) measured about 520 ms per synchronous 640x720 BGRA readback during playback. In the pinned XODK source, ReadFramebuffer in engines/opengl/framebuffer/framebuffers.cpp decodes each sample into an RGBA vector before api/pixels.cpp packs the requested layout. A single-sample native-format fast path merits an isolated benchmark outside playback with stride, orientation, alpha and clipping checks. The measurements include memory access and scheduling. They do not isolate the cost of conversion. Even eliminating readback would leave prediction errors and excessive submission time in this GL experiment. No SDK fix proposed yet.

### Mutex ownership across preemption

On December 31, 2026, the [pinned SDK](https://github.com/kooscode/xodk/blob/95f3df3fa0dda94e9c685883062b5909cacb977c/src/runtime/c/cxx_threads.cpp#L52-L89) and [XODK development head](https://github.com/kooscode/xodk/blob/c5199f9ac0d7216e5275cc140d03e657b8495ab5/src/runtime/c/cxx_threads.cpp#L52-L89) used the same source for libc++ mutexes. No match appeared in the [issues](https://github.com/kooscode/xodk/issues?q=is%3Aissue%20mutex) or [pull requests](https://github.com/kooscode/xodk/pulls?q=is%3Apr%20mutex) through #18. Omega relies on these locks to serialize YouTube range requests and coordinate worker shutdown.

1. A waiting thread fails its initial compare-and-exchange. The owner releases the mutex before the waiter takes the queue lock.
2. The waiter reads a free mutex. Preempt it between that check and the store to `held`.
3. A third thread acquires the mutex by `lock` or `try_lock`. Both fast paths bypass the queue lock.
4. Resume the waiter. It writes 1 and returns success while the third thread still owns the mutex.

A deterministic host scheduler ran the SDK routines with mock events. Both competing paths produced two owners. Resetting the expected value to zero and retrying the compare-and-exchange under the queue lock left one owner. If the retry loses, enqueue as usual and wait for handoff. The fast path remains unchanged. The released i686 object and a local baseline build matched across all 34 code sections. The proposed fix changed only the lock routine and two inlined copies.

This establishes a possible interleaving on one preemptible CPU. No console trace ties it to a playback freeze. For hardware validation, coordinate an owner, a waiter and a fast contender with explicit test hooks at the two boundaries above. Check the critical section never has two owners and that both waiters eventually progress. Include recursive locks and condition-variable reacquisition.

The [host test and proposed retry](xodk/tests/playback/mutex/README.md) extract the SDK routines from a local checkout. This is a separate test. The pinned SDK and ordinary Omega build remain unchanged.

### Receive buffers under load

The [XODK lwIP adapter](https://github.com/kooscode/xodk/blob/95f3df3fa0dda94e9c685883062b5909cacb977c/src/network/nic/lwip_interface.cpp#L29-L67) lends its 64 receive buffers directly to lwIP until the stack releases them. Its capacity check covers one [45 MSS TCP window](https://github.com/kooscode/xodk/blob/95f3df3fa0dda94e9c685883062b5909cacb977c/src/network/lwip_port/include/lwipopts.h#L358-L374). Two active requests can hold more than that pool, especially when a CPU-bound title delays the readers. A TCP window limits bytes, so smaller packets can consume more descriptors than the window divided by MSS suggests.

A [standalone reproduction](xodk/tests/network/README.md) on a physical 128 MiB Xbox isolated a pressure condition outside the media player. The initial diagnostic observed zero receive-no-buffer events for 48 paired requests without CPU load, then 364 events for only 16 pairs with two busy workers. All buffers returned after the test. In the application the old 720p path reached zero free buffers and 178 events. A 128-buffer trial also reached zero free buffers and recorded 36 events. Changing the application to serialize range transfers and prioritize short-lived prefetch workers recorded zero events on the same 720p opening with 64 buffers. [Hardware retest and limitations](YOUTUBE-RESOLUTION-TRIALS.md#network-retest-on-hardware)

Propose read-only counters for no-buffer interrupts, receive occupancy and link changes, plus a regression with multiple TCP connections under load. Evaluate a configurable receive budget or a bounded copy fallback when few descriptors remain. An extra 64 buffers alone cost 128 KiB of contiguous payload memory and did not eliminate pressure. No global increase is proposed. Revisit the Omega workaround if the stock SDK can keep two concurrent range readers and LAN control responsive under the same load without starving the ring.

On December 31 the public XODK issue and PR title search found no matching Ethernet, network, TCP, TLS or disconnect report. The relevant [driver history](https://github.com/kooscode/xodk/commits/dev-main/src/network/nic/nic.cpp) includes [a transmit wait bound](https://github.com/kooscode/xodk/commit/a1d19cde97). This test concerns receive pressure. The earlier hard disconnects had no driver trace, so their exact failure mechanism remains unconfirmed.

**January 1 follow-up.** The [movie matrix](xodk/tests/playback/movies/README.md) completed all nine wired HTTP transfers without a disconnect. CPU saturation and sound starvation still occurred in four complete runs. A [checksum substitution](xodk/tests/playback/lan/checksum/physical/README.md) retained the integrity checks. A matched Q3 trial improved 0.83%, while the [OXOS profile](xodk/tests/playback/lan/profile/README.md) attributed only one self sample to that path. The [combined test](xodk/tests/playback/lan/combined/README.md) changes two application components too. Do not attribute its result to the SDK. Preserve the counter request above. [Related issue and PR review](xodk/tests/playback/lan/checksum/controls.md) found no equivalent XODK checksum proposal. There is insufficient evidence for a separate upstream request.

## Omega builds and test results

The SDK probes above target stable v0.1.16. See the [Omega build pins](../README.md#xbox-sdk-revisions) for the separate player revision.

The [January 1 clean integration comparison](xodk/tests/playback/integration/results/README.md) delivered every numbered picture of a 720p30 MPEG-4 Part 2 film over wired HTTP. Both control and candidate used XODK 0.1.16-BETA on the same 128 MiB console. Changes combined scheduling, decoding, storage, HTTP and a pinned lwIP checksum implementation. This comparison cannot assign a speedup to the SDK or to the checksum change alone. The HTTP layout check and renderer timeout are Omega responsibilities. Keep the existing isolated control and retirement criteria for any upstream proposal.

**Unassigned observation.** After three complete HTTP movies and a verified 608 MB FTP upload and readback, FTP and HTTP stopped responding before the local movie started. The [same title played the entire disk movie](xodk/tests/playback/integration/results/README.md#final-local-playback-during-network-loss). A normal relaunch restored service. Compare repeated transfer-only runs with the stock checksum, then with the candidate, and track sockets, receive buffers and FTP worker retirement. Isolate this from streaming RX pressure before proposing an SDK change.

After [Omega #110](https://github.com/ZacharyLeahan/kodi-omega-xbox/pull/110), the Windows build moved to [XODK v0.1.16-BETA](https://github.com/kooscode/xodk/releases/tag/v0.1.16-BETA) (`95f3df3f`), the latest published beta checked December 30, 2026. [SDK pins](https://github.com/ZacharyLeahan/kodi-omega-xbox#xbox-sdk-revisions)

The stock SDK now includes the [audio lead adjustment](https://github.com/kooscode/xodk/commit/f606a1e7a). We removed the local patch and the script that modified the SDK archive. The new build reused FFmpeg and SSH libraries and passed kernel import checks. The SDK doctor found LLVM 21, LLD, Python and GDB. It did not detect our custom xemu install or a network console. Earlier physical audio measurements have yet to be repeated on this SDK.

In 128 MiB xemu with 19 synthetic game entries, XBE `165fcff2ff3a6ee6b8a3a3bcfbdf284dca7a720560cdf4e0812247223e9663c3` exercised all six Play collections and MCP. Six games matched Couch, five also matched Insignia and four had live activity at the time of the query. The final XODK XBE `28336ee5a3fdd693f2c458838be2ac80a80aebd466b72be5726176e990e295c3` passed the five local queries and combined filter. Live activity was unavailable on two boots of the final XBE.

A clean v0.1.14 application build linked the stock SDK runtime, passed the kernel-import check and produced an XBE. In 128 MiB xemu the new executable initialized Estuary Home and served FTP. This build reused the existing FFmpeg and SSH archives. On December 14–15, the add-on test builds on this revision played [live radio with HDMI audio](ADDON-PARITY.md#physical-radio-and-resource-checks) and [a local Jellyfin fixture](ADDON-PARITY.md#jellyfin-and-subtitle-hardware-regressions) on a physical 128 MiB Xbox. The two remote services reported ready locally. End-to-end remote routing still needs separate verification.

On December 20 a v0.1.15-BETA build made on Windows ran on a physical 128 MiB Xbox under OXOS v0.6.11-BETA, started as an XBE. Menus, the Games wall, an AVI movie, music with a visualizer, a screensaver and FTP worked. It reused the FFmpeg and SSH archives. Two Windows tool problems need a minimal report before filing upstream: `xodk profile` and `xodk doctor` look for `clang` without `.exe` under `XODK_LLVM`, and `xodk discover` found no console on a PC with several network adapters. Passing the console's address works.

Some xemu boots failed to initialize randomness for HTTPS. Subsequent boots with the same binary succeeded. The [standalone HTTPS test](xodk/tests/https/README.md) now isolates a timing jitter health check failure on the emulator. An opt-in host entropy source passed there with certificate checks enabled. Keep this separate from the active proposals pending physical cold starts and discussion of emulator support. [Build evidence](ADDON-PARITY.md#builds-and-regression-results)

## Virtual network interface integration

Kodi's WireGuard interface uses lwIP source headers. On physical Ethernet, a standalone v0.1.11 title added a virtual interface, received and answered an echo, removed the interface and continued serving LAN requests. The v0.1.13 release omits the lwIP interface header, and its public networking API has no equivalent lifecycle operations. A public interface for attach, input, output and detach remains an upstream candidate. [Probe and hardware results](tools/xodk-hardware/RESULTS.md#virtual-interface-and-ethernet) · [Chorus2 over Tailscale](OMEGA-PARITY.md#chorus2-over-tailscale)

## 1. Fix incomplete memory release across kernel reservations

**Earlier stock releases failed on a physical 128 MiB Xbox and in xemu. The Kodi workaround passed on both.** This belongs to XODK's C runtime. Its heap can combine adjacent mappings. The old `munmap` tries to release the reservation at the starting address and can report success without accounting for the requested length. This can leave another reservation allocated or release too much on a partial request. [XODK runtime at v0.1.13](https://github.com/kooscode/xodk/blob/v0.1.13/src/runtime/c/memory_mapping.cpp) · [Kodi fix and parity results](https://github.com/ZacharyLeahan/kodi-omega-xbox/pull/23)

| Evidence | Result |
| --- | --- |
| Standalone XBE on XODK v0.1.11 in xemu | Stock failed the combined adjacent/partial-range test. The port fix passed. The probe checks page states with `VirtualQuery`, including a committed suffix outside the requested range. |
| Paired Kodi runs in xemu | After 30 movie stops, free RAM changed from 77,776 to 62,672 KiB with the original runtime and from 77,968 to 79,536 KiB with the fix. These figures measure the application workload. |
| Physical Xbox, v0.1.11 | Both range checks failed on stock and passed with the override. Both 30-stop playback runs ended with 71,752 KiB free. [Hardware measurements](tools/xodk-hardware/RESULTS.md) |
| Physical Xbox, v0.1.13 | This release also failed both range checks on stock and passed both with the override. Its runtime source matches v0.1.11. No matching issue or PR surfaced on 2026-12-10. [Page states](tools/xodk-hardware/mapping-checks.csv) |
| 64 MiB xemu, stock v0.1.14, December 13 | Kodi’s standalone probe passed both cases without the override. Both calls returned zero, partial pages were reserved, the untouched suffix remained committed and the fully covered first reservation was free. |

**Released upstream in v0.1.14.** ChrisGPlugs contributed the upstream fix and a three-case regression. The upstream report records 1/3 passing before the fix and 3/3 afterward in xemu and on a 64 MiB Xbox. Kodi’s measurements above used earlier SDK releases. The source hash gate bypasses Kodi’s override on v0.1.14. Repeat the matched movie-stop workload on physical hardware before closing downstream adoption. [Merged XODK PR #8](https://github.com/kooscode/xodk/pull/8) · [Release notes](https://github.com/kooscode/xodk/releases/tag/v0.1.14) · [Kodi probe](xodk/check-memory-mapping.cpp)

## Contribution and release history

The [memory-unit PR #9](https://github.com/kooscode/xodk/pull/9) closed without merging. The [external-source rebuild issue #10](https://github.com/kooscode/xodk/issues/10) also closed.

| Date or release | What happened | Relevance on a future upgrade |
| --- | --- | --- |
| 2026-12-03 | Our [PR #1](https://github.com/kooscode/xodk/pull/1) merged. It ships picolibc’s x86 floating-point environment header so callers see the rounding modes and environment type used by the runtime. The published regression evidence covered xemu. | Reuse the PR’s rounding-mode test when checking packaged headers. |
| v0.1.8 | Upstream fixed disc-file discovery and handling of filenames containing a colon. [Issue #2](https://github.com/kooscode/xodk/issues/2) | Check old packaging workarounds against the released disc-file rule. |
| Verified on hardware | **128 MiB packaging verified on hardware.** Upstream Make and Kodi’s CMake packaging can both use XODK’s released CXBE option. | Both enabled probes had 127 MiB available at startup. The default-limit control had 63 MiB available on the same console. Kodi now passes `-LIMIT64MB:no` at packaging time. [XODK #3](https://github.com/kooscode/xodk/issues/3) · [Measurements and reproduction](tools/xodk-hardware/RESULTS.md) · [Packaging](xodk/application/build.sh) |
| v0.1.10 | Upstream added the 128 MiB title option and clarified resize failure reporting. With the GPU running, the documented resize sequence destroys the renderer, resizes, then recreates it. [Memory issue #3](https://github.com/kooscode/xodk/issues/3) · [Resize issue #4](https://github.com/kooscode/xodk/issues/4) | Verify the XBE flag and renderer lifecycle separately. |
| v0.1.11 | Upstream fixed drawing outside the viewport. [Viewport issue #5](https://github.com/kooscode/xodk/issues/5) | Use a clipped test scene if a similar symptom recurs. |
| v0.1.12 | Upstream added drawing video into a caller-owned texture, sound and clock access during frame-by-frame decode, and a triple-buffer presentation fix. [Release](https://github.com/kooscode/xodk/releases/tag/v0.1.12) | Test these APIs on the same clip and display mode before proposing more video integration work. |
| v0.1.13 | Upstream ships compressed DDS uploads, per-pass GPU timing, additional APU controls and a virtual controller. [Release](https://github.com/kooscode/xodk/releases/tag/v0.1.13) | Try the shipped APIs on a matching build before proposing equivalents. Kodi cover preloading and HTTP movie transport remain application work. |

When a candidate moves, append the date, upstream issue or PR, SDK revision tested, and observed result. Record upstream release and downstream adoption separately so a shipped fix stays visible until the local workaround can be removed.
