# One title-owned virtual IPv4 interface

[Review standard](README.md) · [Patch](virtual/virtual.patch) · [Harness](virtual/prepare.py) · [MIT](virtual/LICENSE)

| Field | Value |
| --- | --- |
| Checked | 2027-01-02 |
| Owner | kooscode/xodk |
| PR | https://github.com/kooscode/xodk/pull/27 |
| Base | 7c1e57e22536b136230200f2727bd28aff652ad1 |
| Candidate | 486947bbf2d7d31e4195f2faecebbb33b69182cc |
| Candidate tree | b9782ee89b63ae4a84a976b43c40bd6f00da2b91 |
| Tested | 486947bbf2d7d31e4195f2faecebbb33b69182cc |
| Target | console |
| Risk | hardware |
| Rig | Original Xbox, 128 MiB, 1.0.5838.1, Windows, LLVM 21.1.8, XODK v0.1.16. |
| Stock XBE | 7f27ab8a235f0f24333a7ce226973c01fa02eeba35b8a589b8824cc784e5ed22 |
| Patched XBE | 4ba1875ecd1971f658008f63f0370d2c10a457132863549abdb0f857754e0712 |
| Evidence | virtual/virtual.patch |
| SHA256 | 7348d96424b807a01f4969bdf457790a78a6746571b5e2d3bebf2c0d282424e5 |
| Claim | A title can exchange an IPv4 datagram through public headers, release the single interface and keep the mock LAN working. |
| Credit | XODK contributors implemented CarriedInterface, the single-owner rule and the shared-card mock. This change adds a title API and tests. |
| Protocol | Run the SDK shared-card suite twice on the console. B adds a local echo through the new API and four C entry checks. Both titles save each verdict and return automatically. |
| Pass rule | No skipped or failed checks. Receive the original message, reject duplicate ownership and input after detach, allow reattach, retain the mock LAN echo and complete shutdown. |
| Before | [Stock](virtual/virta.txt) passed 32 checks. No public attach function to exercise. |
| After | [Candidate](virtual/virtb.txt) passed 46 checks, including 10 new C++ checks and four C API checks from C++. |
| Controls | Overlapping LAN, zero MTU, empty input and stopped stack refused. Both titles echoed 28 bytes through the mock. |
| Limits | The card and peers are in-process fixtures on real hardware. No physical Ethernet throughput, live transport, concurrent online play, DHCP renewal or application claim. |
| Next | Await upstream review and CI. Track merge, release and adoption separately. |

## Design

The SDK already uses a carried interface for online play. Both clients contend for that one slot. A second attach fails. The callback must copy promptly without blocking or calling the stack. Input runs synchronously under the stack lock. Stop producers and close the associated sockets before detaching. Keep the callback context alive until detach returns. The LAN stays the default route.

## Reproduce

Use stock v0.1.16 sources and its extracted SDK for A. Apply the patch in a separate tree for B and build with `make VERSION=0.1.16`. Use its build/sdk/xodk directory. The upstream test builds with `make -C tests/nic_shared_card -o xodk_sdk VERSION=0.1.16` after the SDK build.

For each run copy the [harness files](virtual) and the matching tests/nic_shared_card/mock_debugger.cpp and mock_debugger.hpp into a fresh directory. Set XODK_SOURCE to the absolute source root, SDK to the corresponding package and SOURCE_DATE_EPOCH to 1798801147. Leave CHECK_C unset for A. Set CHECK_C=1 for B. Run `python prepare.py` then `make SDK="$SDK"`. The harness retains the SDK checks and substitutes file logging and dashboard return for the test reporter.

Launch each default.xbe in a separate writable folder without an attached debugger. Read probe.log after return. A skip or a dashboard return without the full log is inconclusive. Both uploaded images and both dashboard copies were checked by hash.

The Windows SDK build, sample builds and network_sockets_host passed on B. The console checks above used the standalone shared-card title.
