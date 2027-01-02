# Keep mutex ownership exclusive

[Review standard](README.md) · [Patch and regression](mutex/mutex.patch) · [License](mutex/LICENSE)

| Field | Value |
| --- | --- |
| Checked | 2027-01-02 |
| Owner | kooscode/xodk |
| PR | https://github.com/kooscode/xodk/pull/22 |
| Base | 7c1e57e22536b136230200f2727bd28aff652ad1 |
| Target | console |
| Rig | 128 MiB original Xbox, kernel 1.0.5838.1, Windows host, LLVM 21.1.8 and XODK v0.1.16. |
| Stock XBE | 89223073879a31925623c95f2537257d89e16452a79f141ca155043b2076dacf |
| Patched XBE | 2231969951cd483ca180026800b2aa5aa274c84809b2f412e438ee2132585caa |
| Candidate | 831e1cb4fba0882597dbe65129e2b675e43d99d2 |
| Candidate tree | e06f4c8e5792b7689944f7a5a5210dc6f8598975 |
| Tested | 831e1cb4fba0882597dbe65129e2b675e43d99d2 |
| Risk | hardware |
| Evidence | mutex/mutex.patch |
| SHA256 | 4913d28f61b3366104c3acd58d34309b5931537ed300f7a89f9344aa655c7f2d |
| Claim | A fast contender can acquire between a waiter's read of a free mutex and its store of held. |
| Credit | XODK runtime contributors. Local scheduling tests. |
| Protocol | Force competing lock and try_lock on the host and console. Separately run an uninstrumented contention and condition-variable test. |
| Pass rule | A single owner, progress through queued handoff when the fast contender wins, and a free mutex after release. |
| Before | Both forced schedules yielded two owners on each host compiler and on the instrumented Xbox. |
| After | The waiter queued in both cases. No overlap. The mutex was reusable after every case. |
| Controls | A try_lock after a successful retry lost on both host builds. Both uninstrumented titles completed the same workload without errors. |
| Limits | Hooks impose the schedule. No estimate of natural incidence or attribution to a player hang. |
| Next | Await upstream review and CI. Track merge, release and adoption separately. |

## Why the queue lock is insufficient

The owner releases after the waiter misses its fast path and before the waiter locks the queue. A third thread can still take either fast path while the waiter holds that queue lock. Retrying compare-and-exchange with expected reset to zero removes the split read and store. When the retry loses, the waiter enqueues before letting go of the queue lock. The fast owner needs the queue lock to release, so it cannot miss that waiter.

## Replay

Use two clean copies of XODK at the Base above. Apply only the tests in A with `git apply --include='tests/*' path/to/mutex.patch`. Apply the complete patch in B with `git apply path/to/mutex.patch`. Run `make -C tests/mutex_host` on each. Windows Clang 21.1.8 and GCC 16.2 with C++23 and -O2 reported exclusivity 0/0/1 on A (expected failure) and 1/1/1 on B (pass). The positions are lock, try_lock and try_lock after retry. The host scheduler calls the actual lock methods with simulated queue events.

For each tree, set TREE to its absolute path, SDK to the extracted v0.1.16 SDK and SOURCE_DATE_EPOCH to 1798801147. Use forward slashes, GNU Make and the release toolchain. In a fresh copy of each folder run the following, with the Python line only for [muxforce](mutex/muxforce).

~~~sh
python prepare.py "$TREE"
make SDK="$SDK" TREE="$TREE"
~~~

Run build/xbox/default.xbe from a fresh writable title directory. Read probe.log after the dashboard returns. Each build links the selected runtime translation unit ahead of the release archive. The scheduling test uses a 25 s watchdog and the [ordinary workload](mutex/muxlab) uses 40 s. Each ran once per build on January 2. Each uploaded image matched its local bytes. Both dashboards verified after each run.

* Three threads, forced lock and try_lock. A had [2 overlaps, 0 queued](mutex/forcea.txt). B had [0 overlaps, 2 queued](mutex/forceb.txt).
* Four threads, 16,384 entries, recursive exclusion and successor, 1,024 condition variable turns and timed reacquisition. [A recorded 0 errors](mutex/muxa.txt). [B recorded 0 errors](mutex/muxb.txt).

For the forced test, final PASS means the schedule completed consistently. **Read overlap and queued to grade ownership.** The losing stock case deliberately lets only the fast thread release the single physical lock. On B the waiter signals the fast owner just before waiting on its event. The signal allows a handoff even if the event arrives before the wait.

* Instrumented A SHA-256 `bb5d21aa39ef5aba125b7d851e1224050f5fbf283644f63017f184e64c8363d4`
* Instrumented B SHA-256 `5a7d63f9d1972aefd3df20e0854b64ed77b902253deeda15aaff398e57d0395e`

The exact SDK source built with GNU Make on Windows. The samples target passed with missing FFmpeg clip warnings. Full cross-platform CI remains outstanding.
