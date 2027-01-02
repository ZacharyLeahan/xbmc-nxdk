# XODK combined regression, January 2, 2027

[Ledger](../../XODK-UPSTREAM-CANDIDATES.md) · [Independent evidence](../README.md)

Do the eight proposed changes still work together? Each PR starts from [v0.1.16](https://github.com/kooscode/xodk/commit/7c1e57e22536b136230200f2727bd28aff652ad1). The combined build is a local test of interactions. It leaves Kodi's SDK pin unchanged.

## Recreate the source

Use a fresh XODK checkout with submodules at `7c1e57e22536b136230200f2727bd28aff652ad1`. Set REVIEW to the absolute path of this Kodi checkout's xbox/sdk-review directory. In a GNU shell from the XODK root, apply the patches in PR order.

~~~sh
set -e
for change in profiler/profiler tx/transmit mutex/mutex heap/heap reader/reader rx/rx unwind/unwind virtual/virtual
do
  git apply --index "$REVIEW/$change.patch"
done
test "$(git write-tree)" = "33047cf7e61342d38efb2f2144e55673b50a6754"
make -j5 VERSION=0.1.16
make -j5 VERSION=0.1.16 samples
make -j5 VERSION=0.1.16 host_tests HOST_TESTS="mutex_host nic_transmit_host cxbe_unwind_host network_sockets_host"
~~~

The SDK and sample builds passed. All four selected host suites passed, including all three mutex ownership schedules. Applying the archived changes to a clean index produced the same tree as cherry-picking the eight commits. TX and RX both edit the physical driver. RX and the interface change both edit the C API and shared-card test. No manual conflict resolutions.

## Original Xbox

128 MiB, kernel 1.0.5838.1. Windows, LLVM 21.1.8, GNU Make. Use the combined build/sdk/xodk package and SOURCE_DATE_EPOCH=1798801147. Start each harness in a fresh directory, use the candidate instructions below, and read probe.log after automatic return. The hash is for the exact title run here. Compare the recorded outcomes when rebuilding locally.

| Receipt | XBE SHA-256 |
| --- | --- |
| [MPEG reader](allread.txt) | `6d9d1c93517985bccb9624661e7211c94a486d51c8db5f3e74757e3e8ee2fd51` |
| [Shared card](allvirt.txt) | `686e2657bfa4a25f67a1a0f1113037410f96628727db30e65a11f05c7d8b80cd` |
| [Unwind](allunwind.txt) | `dd06e592b1d03fdecff9942fc5abb49b5d9dc0ac7789145a5e095c62c47793b9` |
| [Heap sampling](allheap.txt) | `be8aff90304e9c908fcdb3a6a19e8565fac3aa4adf09d7efba1e810c2c7ec253` |
| [Mutex](allmux.txt) | `987400219c7d0c6daaa5c656966aa46e998a484613aa9881a09ac7168cfafed2` |

* [Reader](../xodk-reader.md) with EXTRA=-DWITH_READER. Each of three fragment sizes matched all 249 pictures over four seeks. The C reader passed.
* [Shared card](../xodk-virtual.md) with CHECK_C=1 and the combined test source. All 49 checks passed, including the three [receive statistics](../xodk-rx.md) controls added to the mock. This exercises local peers on the console.
* [Unwind](../xodk-unwind.md) with the combined SDK's converter. The kernel reported 53 committed image pages. Both sets of 100 throws were caught and 200 cleanups ran.
* [Heap sampling](../xodk-heap.md) with TREE pointing at the combined source and EXTRA=-DHAS_HEAP_OPTION. Counts were 3, 0, 0, 3 with two snapshots per run.
* [Mutex](../xodk-mutex.md) with XODK_SOURCES=main.cpp so the library supplies the implementation. 16,384 critical sections, one recursive successor, 1,024 turns and a timed wait that regained ownership. Zero errors.

The same physical console ran each title separately. Each upload and both dashboard images were verified by hash. No playback benchmark, release decision or network stress recovery follows from these results. The [broader decoder comparison](../xodk-reader.md#wider-windows-run) and [receive workload](../xodk-rx.md) retain their limitations.
