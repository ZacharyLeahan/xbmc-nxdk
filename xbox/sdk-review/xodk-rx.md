# Receive ring diagnostics

[Review standard](README.md) Â· [Driver and API patch](rx/rx.patch) Â· [Fixture](rx/main.cpp) Â· [MIT](rx/LICENSE)

| Field | Value |
| --- | --- |
| Checked | 2027-01-02 |
| Owner | kooscode/xodk |
| PR | https://github.com/kooscode/xodk/pull/25 |
| Base | 7c1e57e22536b136230200f2727bd28aff652ad1 |
| Candidate | 13dd1c4f06614428f81acd1510f1cffa48e0752f |
| Candidate tree | 252a574f22775f7c0c964dafea32e8e9ecac517c |
| Tested | 13dd1c4f06614428f81acd1510f1cffa48e0752f |
| Target | console |
| Risk | hardware |
| Rig | 128 MiB original Xbox, 1.0.5838.1, 100 Mb/s full duplex to a Windows Wi-Fi host. LLVM 21.1.8 and XODK v0.1.16. |
| Stock XBE | eee56fa5be7d86d7cec9805010572c1a3a135d5803bb9c4f0bd4693d9c140346 |
| Patched XBE | 12647f75f9bbaec563a90d9687795844e927f3d5efaeaa2d10d09921bb8e2b86 |
| Evidence | rx/rx.patch |
| SHA256 | 20c84136f7d08347fbfcc342dba405bb3926def89e9370239d571b0e928b7ef7 |
| Credit | Stefan Schmidt, Ryan Wendland and XODK contributors for the driver. Earlier [receive pressure investigation](../XODK-UPSTREAM-CANDIDATES.md#receive-buffers-under-load). |
| Claim | A title can sample physical receive availability and observed no-buffer and link-change events without changing buffer policy. |
| Protocol | Read two fixed 2 MiB streams concurrently. Repeat with two CPU workers. Inspect a separate yielding control pair and shared-card test. |
| Pass rule | Expect 64 direct slots, bounded samples, zero capacity after Stop or while shared. Require byte parity and all slots returned for workload success. |
| Before | [Stock](rx/rxa.txt) completed both idle reads and failed both busy reads. No public counters. |
| After | [Diagnostic](rx/rxb.txt) also failed both busy reads. Available fell to 0 and stayed there at the 300 ms check. 148 no-buffer observations. |
| Controls | Idle and yielding pairs completed with no byte errors. All 64 slots returned on B in those controls. [35 mock and direct checks](rx/rxshare.txt) passed. |
| Limits | Busy workload failed on both. Counts represent sampled status bits, not loss totals. No throughput, root cause or recovery claim. No live debugger or physical cable changes. |
| Next | Await upstream review and CI. Track merge, release and adoption separately. |

Each XBE ran once. Both first-pair receipts end in **FAIL**. Both host sends in the second phase did not finish, and the sender reported a connection abort. The two receiver threads exited and recorded errors. The test does not distinguish a receive timeout from a short stream or byte mismatch. A zero final sample after 300 ms cannot establish a leak. Normal fresh launches and dashboard networking recovered.

* **Full load.** A and B above. B sampled 64 free slots throughout the idle phase, no pressure events and no link changes. Under load it recorded 318 samples, a minimum of zero, 148 no-buffer events and no link changes. Each event counts a handled status bit, which can combine multiple arrivals.
* **Yielding control.** Workers sleep 2 ms per block of 4,096 iterations. [A](rx/rxc.txt) `868bd574eba1789b2b980831fe5f51c69734799ff01f579229ec0580096d722f`, [B](rx/rxd.txt) `8d47463ddcedb26c3d60131516b32648bf211dd7206f675731cfcf472b8f3567`. Both completed four transfers. B reached a low of 63 on the second pair, 64 at the end and no no-buffer or link events.
* **Shared-card contract.** [Candidate](rx/rxshare.txt) `b11accadbb46e280a83ceb73d73cc071f73b4a644b01bb86c2540060f97f1223`. XODK's embedded mock and fallback paths, with the console slot initially empty. The debugger owns its own ring. The API returns zero capacity during shared operation and after shutdown.

## Replay on a local test network

Use clean copies of Base and Base with the patch. In each [fixture folder](rx), copy that tree's src/network/nic/nic.h and nic.hpp into include/xodk/network. Set TREE to that source root, SDK to the extracted SDK and SOURCE_DATE_EPOCH=1798801147. Use absolute paths with forward slashes. Build A and B separately with GNU Make. Omit EXTRA on A, supply EXTRA=-DHAS_STATS on B. For the control add -DYIELD_WORKERS to EXTRA in both. Use fresh build directories.

~~~sh
make SDK="$SDK" TREE="$TREE" XODK_BUILD_DIR=build/b EXTRA=-DHAS_STATS
python send.py HOST_LAN_ADDRESS CONSOLE_LAN_ADDRESS
~~~

Use [the fixed data sender](rx/send.py) on the paired local PC only. Put the PC's LAN IPv4 address alone in host.txt without a newline next to the corresponding xbox/default.xbe in a new writable directory. Launch while the sender is ready. The sender accepts only the named console, closes after four reads or timeout and serves a generated 8 KiB pattern repeated 256 times. Read probe.log on return. The 85 s watchdog bounds each run. The console samples with 2 ms sleeps, so scheduling affects which points it observes.

To reproduce the shared test, copy driver.cpp, api.cpp, receipt.hpp and the include directory into [shared](rx/shared) plus mock_debugger.cpp and mock_debugger.hpp from TREE/tests/nic_shared_card. Set XODK_SOURCE to TREE, run python prepare.py to adapt only status and exit, then make with the same SDK and TREE. Read probe.log on return. Each staged image matched the local bytes. The active and fallback dashboard hashes were verified after each test.
