# Keep mutex ownership exclusive

[Review standard](README.md)

| Field | Value |
| --- | --- |
| Checked | 2027-01-02 |
| Owner | kooscode/xodk |
| Base | 7c1e57e22536b136230200f2727bd28aff652ad1 |
| Target | host |
| Candidate | 2d2824ad4d5c81d07b40654e9d845e3c94eb41ba |
| Claim | A second owner can enter between observing a free mutex and storing held. |
| Credit | XODK runtime contributors. Local deterministic scheduling test. |
| Protocol | Force a competing lock or trylock after a missed fast path. Check ownership, queued handoff and final release. |
| Pass rule | Exactly one owner in the critical section. The waiter eventually acquires and releases. |
| Limits | Two owners on stock, one in the patched host harness. Console incidence unknown. |
| Next | Check progress, recursive locking and condition-variable reacquisition on target before promotion. |
