# Protect transmit publication

[Review standard](README.md)

| Field | Value |
| --- | --- |
| Checked | 2027-01-02 |
| Owner | kooscode/xodk |
| PR | https://github.com/kooscode/xodk/pull/21 |
| Base | 7c1e57e22536b136230200f2727bd28aff652ad1 |
| Target | console |
| Rig | Original Xbox, 128 MiB, 1.0.5838.1, Ethernet 100 Mb/s full duplex. Host on Wi-Fi. |
| Stock XBE | 90513ba15432884ab23e24f8930e17d00af5c7888f417bbc8db19352d07be19a |
| Patched XBE | 758826a22ed9eff57616dcd2d6ec9ff4771a6eb61a976f7649b3cda658bb403b |
| Candidate | 457c9981b4a4d5f894c96adb8dd466af3eb7d3e2 |
| Candidate tree | bcb55b96fca3c9857d546d4de6b6236b4e54af19 |
| Tested | 457c9981b4a4d5f894c96adb8dd466af3eb7d3e2 |
| Risk | hardware |
| Evidence | tx/transmit.patch |
| SHA256 | c27f78da171568f8430611034383de7c08e1c5bdc634119ffd7b2494431327f7 |
| Claim | Completion may retire a pending descriptor before publication. |
| Credit | Stefan Schmidt, Ryan Wendland and XODK contributors. |
| Protocol | Force completion between pending and VALID for 1–4 descriptors at every starting slot in a five-slot ring. Also pause the first producer after claiming the tail and let a second sender publish. Check each unlock, callback, credit and slot. |
| Pass rule | No release before DMA completion and exactly one callback after completion. |
| Before | Stock released early in 20/20 pending-increment and 50/50 two-sender schedules. |
| After | The proposed patch released early in 0/20 and 0/50. |
| Controls | Omega guard 0/20 and 50/50. All three passed 20 uninterrupted controls and shared dispatch to a stub. |
| Limits | Forced schedules on host. Console tests used a mock debugger and no live monitor. Timing has no stock baseline. No throughput or playback claim. |
| Next | Await review and CI on dev-main. Track merge, release and adoption separately. |

## Console checks on January 2

[Build and results](tx/console/README.md) · [Shared-card log](tx/console/shared.txt) · [Two producers](tx/console/dual.txt) · [Timing](tx/console/timed.txt)

Two producers completed 3,840/3,840 descriptor callbacks before shutdown in both runs. The SDK mock passed 32/32 checks on physical hardware. In the instrumented variant the observed p99 interval inside the guard was 6.22 microseconds. See the separate transfer pair below for the two XBE hashes in the table. The concurrency and timing runs used additional candidate builds.

## Reproduce the two failures

Run `python -I /path/to/sdk-review/tx/check.py` from a trusted XODK checkout containing v0.1.16. The [helper](tx/check.py) reads the base with Git, applies the [patch](tx/transmit.patch) in a temporary directory and compiles the same test three times. Python 3.12 with Windows GCC 16.2 and Clang 21.1.8 agreed. The candidate's own `make -C tests/nic_transmit_host` passed with Clang. [MIT notice](tx/LICENSE).

The [completion loop](https://github.com/kooscode/xodk/blob/7c1e57e22536b136230200f2727bd28aff652ad1/src/network/nic/nic.cpp#L137-L158) interprets a clear VALID on a pending head as finished DMA. The first schedule triggers it immediately after the pending increment. The second interrupts A after its tail claim, before the first record assignment. B publishes behind A and completion examines A's unfinished head. The [API](https://github.com/kooscode/xodk/blob/7c1e57e22536b136230200f2727bd28aff652ad1/src/network/nic/nic.hpp#L71-L77) permits concurrent senders. The model starts after reservation, with ten legal packet size pairs per starting slot. It stops on the first unexpected unlock. Counts show reachability only.

The intermediate source matched Omega's generated `omega-nic.cpp` after newline normalization. The [earlier hardware measurements](../xodk/tests/network/bulk/RESULTS.md) cover that guard. The new draft replaces the host regression from `01e1f12` while keeping its production driver unchanged.

## Physical Xbox comparison

Built the standalone RAM peer from the same local fixture for both arms with the verified [stable archive](https://github.com/kooscode/xodk/releases/tag/v0.1.16), LLVM 21.1.8, observer disabled and the corresponding unmodified driver source linked before libxodk.a. Both passed kernel import and single-transmitter checks. In the proposed i686 object, page pinning and physical address lookup precede the raised IRQL. The tail update through the NIC kick has no intervening calls.

* Stock XBE SHA-256 `90513ba15432884ab23e24f8930e17d00af5c7888f417bbc8db19352d07be19a`
* Candidate XBE SHA-256 `758826a22ed9eff57616dcd2d6ec9ff4771a6eb61a976f7649b3cda658bb403b`

The offline pipe test verified 33,554,552 deterministic bytes each way and eight exchanges, and rejected corrupt and truncated input.

On January 2, 2027, Victus ran stock then candidate once each on the same 128 MiB original Xbox, kernel 1.0.5838.1, dashboard at 720p60, Ethernet 100 Mb/s full duplex, Windows host on Wi-Fi. Each endpoint checked the deterministic payload it received over one TCP connection. Host measurements exclude the heartbeat phase. [Graded receipts and local log hashes](tx/physical.json)

* Stock took 4.859 s to the console and 2.922 s back.
* Candidate took 5.110 s to the console and 2.906 s back.
* Both completed all eight heartbeats, shut down and returned to Home.

Both transferred 33,554,552 bytes each way. Each console log recorded boot, initialization, pre-shutdown and dashboard request in order with final reason zero. Verified Home separately via Cam Link, direct P2 menu movement and dashboard status. One capture failed during the second mode switch. A fresh frame confirmed Home. Both dashboard executable hashes matched their pre-test values. No dashboard or Omega overlay change.

This checks basic transfer integrity, shutdown and recovery. There was no NIC observer, so neither result counts early releases. No speed comparison, concurrency qualification, shared debugger run or dispatch latency measurement follows from this pair.
