# Keep steady_clock monotonic

[Review standard](README.md)

| Field | Value |
| --- | --- |
| Checked | 2027-01-02 |
| Owner | XboxDev/nxdk-libcxx |
| PR | https://github.com/XboxDev/nxdk-libcxx/pull/13 |
| Parent SDK | 848bc0e9b4cfbc07905b95acd63d7a08f82f89dc |
| Base | 3111bbf75a5f89d382c7f3366a166b662d43048a |
| Candidate | 03298a3ab534b48ced04003d277ff6989ba0eabe |
| Tested | 03298a3ab534b48ced04003d277ff6989ba0eabe |
| Claim | Scaling the full counter before division can overflow. Split whole seconds and fractional ticks. |
| Credit | [LLVM backport](https://github.com/llvm/llvm-project/commit/02f1d28ed6b8f33445dae3beed8b6cc8dada4312). antonic901 reproduced, thrimbor diagnosed and LukeUsher found the fix in [#767](https://github.com/XboxDev/nxdk/issues/767). |
| Risk | hardware |
| Target | console |
| Rig | Same original Xbox, counter frequency 733333333 Hz. RAM and board revision unrecorded. |
| Stock XBE | 42258b7a71be10f35b2a7c98b81d5ff783d064832c15373cda17589b04d8313d |
| Patched XBE | 843339f7230be672e5f54196e8e7a86b3aaa494b1bdb17130c194b57387d7391 |
| Protocol | Follow the archive README in a disposable SDK checkout. Compare consecutive timestamps across 1,200 Sleep(50) intervals. Inspect result.txt in each title directory. |
| Pass rule | Stock reproduces a decreasing timestamp and the patched run records none. |
| Before | 3/1200 backward steps in 61.209 s at samples 69, 562 and 1056. |
| After | 0/1200 in 61.199 s. |
| Controls | Same probe and console, only the clock conversion changed. Independent GetTickCount elapsed time. |
| Evidence | https://raw.githubusercontent.com/ZacharyLeahan/nxdk-libcxx/f9b13c85c2ffe92a1791ff7fd658d3ae5417de83/nxdk-767-test.zip |
| SHA256 | 4d421248eeb7549a3390b3fc3a3ec5144838bae430df2353c9918e111736fc78 |
| Limits | Historical pair. Archived hunk matches the PR diff. No new run on Omega’s later SDK pin. Check the probe’s dashboard return path before running. |
| Next | Await review, then verify the parent SDK submodule bump and rerun with only the clock overlay hunk removed. |
