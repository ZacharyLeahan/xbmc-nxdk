# XODK transmit checks on an original Xbox

January 2, 2027 · [Patch and test matrix](../../xodk-tx.md) · [Driver diff](../transmit.patch) · [MIT notices](../LICENSE)

A 128 MiB original Xbox ran each title once, in the order below. Kernel 1.0.5838.1, 100 Mb/s full-duplex Ethernet. The direct tests use self-addressed test frames with the same experimental EtherType as XODK's NIC test. They check local descriptor ownership and callbacks. They do not measure a remote peer's delivery rate.

## 1. Shared-card contract

[32 checks passed](shared.txt). The [XODK test](https://github.com/kooscode/xodk/tree/7c1e57e22536b136230200f2727bd28aff652ad1/tests/nic_shared_card) ran with its mock debugger on physical hardware. This covers synchronous completion inside the send method, queue backpressure and timeout, receive handling, fallback to the real card, a UDP echo through the mock and shutdown ordering. The title refuses an occupied interface slot. We did not attach a live debug monitor.

## 2. Two producers with the proposed driver

[Uninstrumented result](dual.txt) · [Harness](dual.cpp)

Two producer threads each submit 768 packets with one to four descriptors. Every sixteenth packet they rendezvous after reservation. The overlap count measures entry into the region after reservation and before submission returns while the other producer is still in that region. It does not count preemptions inside the driver.

The 16-entry ring processed 3,840 descriptors, equivalent to 240 full turns. We required 48 or more overlaps and exactly one callback per submitted descriptor before Stop. We observed 429 overlaps, all 3,840 callbacks before Stop, zero missing or duplicate callbacks and zero errors. The final count did not change at Stop, which can itself return unsent buffers. The test did not force a particular race on the console.

## 3. Timing variant

[Counter output](timed.txt) · [Probe placement](prepare.py)

The same two producers completed 3,840 descriptors with 619 overlaps, zero callback errors and no unpaired samples. The kernel performance counter reported 3,375,000 ticks/s. Multiply ticks by 8/27 for microseconds. Percentiles use nearest rank.

| Interval | Samples | Median, µs | p95, µs | p99, µs | Max, µs |
| --- | ---: | ---: | ---: | ---: | ---: |
| Publication inside the guard | 1,536 | 1.78 | 5.93 | 6.22 | 6.52 |
| NIC ISR timestamp to DPC entry | 1,382 | 2.96 | 5.04 | 5.33 | 29.93 |
| Subset flagged inside publication | 469 | 4.74 | 5.33 | 5.33 | 6.52 |

Publication timing starts after raising IRQL and ends after the NIC kick, before restoring IRQL. It excludes the transitions and the time spent saving the sample. The ISR timestamp precedes masking the NIC and queueing deferred work. The DPC timestamp precedes handling interrupts. An ISR may cover multiple descriptors or other NIC events. The flag surrounds the publication counter reads. The subset is included in the second row.

Instrumentation perturbs timing. The samples exclude device-to-ISR latency and have no matched stock timing control. They provide observations for this workload, not a bound or an estimate of additional latency versus stock.

## Reproduce

Use a clean XODK v0.1.16 checkout with LF line endings. Set XODK_SOURCE to that disposable checkout, XODK_SDK to the extracted Windows v0.1.16 SDK and XODK_LLVM to LLVM 21.1.8. Put its bin directory, Python 3.12, CMake and Ninja on PATH. Run in PowerShell at the Kodi checkout root. No Kodi build is required.

~~~powershell
$tests = (Resolve-Path xbox/sdk-review/tx).Path
$chain = (Resolve-Path xbox/xodk/application/toolchain.cmake).Path
$python = (Get-Command python.exe).Source
$env:SOURCE_DATE_EPOCH = '1798801147'
git -C $env:XODK_SOURCE apply --check "$tests/transmit.patch"
if ($LASTEXITCODE) { throw 'Check the base revision' }
git -C $env:XODK_SOURCE apply "$tests/transmit.patch"
if ($LASTEXITCODE) { throw 'Patch failed' }
foreach ($mode in 'shared','dual','timed') {
    $out = "build/tx-$mode"
    cmake -G Ninja -S "$tests/console" -B $out "-DCMAKE_TOOLCHAIN_FILE=$chain" "-DHOST_PYTHON=$python" -DCMAKE_BUILD_TYPE=Release "-DMODE=$mode"
    if ($LASTEXITCODE) { throw 'Configure failed' }
    cmake --build $out
    if ($LASTEXITCODE) { throw 'Build failed' }
    Get-FileHash "$out/xiso/default.xbe"
}
~~~

The [build](CMakeLists.txt) pins libxodk.a and the patched driver. Only the timed build adds counter probes to that driver. Use a fresh writable title directory for each run. Verify each XBE by readback. Each title creates probe.log, refuses a stale log and requests the dashboard on exit. Retrieve the log and check it independently of the screen. Verify dashboard recovery and clean up the isolated title. Keep binaries and device configuration local.

| Run | Tested XBE SHA-256 |
| --- | --- |
| Shared | `056707d086fde4707c6d83114abaa73a15630c1b4e9a42ec48e0c88c666268f3` |
| Dual | `8c212bbc4b12fd1510ce7610429d08afb5b7ba371d2b4f5fab484f2e5eea0b96` |
| Timed | `646d48720f41eb7f7f5e56fc4b39b3a802b574d52d0ecb8300061f2933a5f67c` |

All three hashes matched a second local build from these sources. Logs have trailing whitespace and line endings normalized. The dashboard returned after each test and its active and fallback executable hashes were unchanged. Fresh captures confirmed Home after transient capture failures during display changes. The controller moved from Play to Watch and back.
