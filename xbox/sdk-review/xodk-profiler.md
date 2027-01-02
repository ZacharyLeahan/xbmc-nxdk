# Print a report with a single memory snapshot

[Review standard](README.md)

| Field | Value |
| --- | --- |
| Checked | 2027-01-02 |
| Owner | kooscode/xodk |
| PR | https://github.com/kooscode/xodk/pull/20 |
| Base | 7c1e57e22536b136230200f2727bd28aff652ad1 |
| Target | host |
| Candidate | f947a36d8a6984afdc5ec3a5327f6442a9f0565a |
| Candidate tree | 982bde9e21a99fe25c4f432f0d51eab9323aa967 |
| Tested | f947a36d8a6984afdc5ec3a5327f6442a9f0565a |
| Risk | host |
| Claim | The text printer indexes an absent change field when there is only one snapshot. |
| Credit | XODK contributors, MIT. Reuse snapshot_capture from tests/xodk_tool_host/main.py. [License](profiler/LICENSE). |
| Protocol | From an XODK clone containing the base run `python -I /path/to/sdk-review/profiler/check.py` with Python 3.12 and Git. It applies the patch in a temporary tree. |
| Pass rule | All text reports exit zero. Show a map for one and two snapshots and a delta only for two. Preserve JSON bytes. |
| Before | 237/238 checks passed with the test hunk alone. Zero, one and two snapshots exited 0, 1, 0 respectively. One raised KeyError 'change'. |
| After | All three exited 0. All 238 CLI checks passed on Windows. |
| Controls | Identical text at zero and two. Byte-identical JSON at all three counts. |
| Evidence | profiler/profiler.patch |
| SHA256 | 37e88c5175d4d242b6443ea9267be006949fdb5c531c41dd38134085475e8ce7 |
| Limits | Host CLI only. SDK and samples built with two other patches. Windows file and decoder groups failed, serial and audio effects were blocked. Isolated full CI outstanding. |
| Next | Await upstream CI and review. Record any merge commit and first release separately. |

[Patch](profiler/profiler.patch) · [Reproduction](profiler/check.py) · [Input](profiler/two.xprof) · [Expected output](profiler/results.txt) · [Source of the optional field](https://github.com/kooscode/xodk/blob/7c1e57e22536b136230200f2727bd28aff652ad1/tools/xodk/xodk.py#L7685-L7690)

The [fixture](profiler/two.xprof) is the upstream snapshot_capture serialized to JSON. Run `python -I tests/xodk_tool_host/main.py` with only the test hunk on stock, then with the production hunk too. The test-only run had one failure.

## Independent run on January 2, 2027

A separate Windows worktree started at Base with only the test hunk applied. The single-snapshot case was the only failure. Applying the printer hunk produced a tree identical to Candidate. The [result excerpt](profiler/cli-results.txt) covers both complete CLI runs. No runtime or networking patches were present.

Submitted [XODK PR #20](https://github.com/kooscode/xodk/pull/20) on January 2, 2027 against dev-main with the tested commit.
