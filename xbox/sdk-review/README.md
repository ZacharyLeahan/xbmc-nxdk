# Reviewing upstream Xbox SDK changes

Start with the [NXDK ledger](../NXDK-UPSTREAM-CANDIDATES.md) or [XODK ledger](../XODK-UPSTREAM-CANDIDATES.md). The ledger owns priority and status. The linked Markdown record owns the test, upstream identity and next action. Keep large logs and captures out of the ledger.

A maintainer should be able to answer three questions from the first screen of the PR. What fails on their code? What single change fixes it? How can they check it without building Kodi?

## Two examples to copy

* [XODK profiler](xodk-profiler.md) isolates a host command. One input triggers the exception. Zero and two snapshots exercise both neighboring cases. JSON is compared byte for byte. Try the [standalone replay](profiler/check.py) from a trusted XODK clone containing v0.1.16. Only the [patch](profiler/profiler.patch) belongs in the proposed SDK commit.
* [NXDK steady clock](nxdk-clock.md) links a standalone title, build steps, both logs and binary hashes. Stock went backward 3 times in 1,200 comparisons, patched 0 in 1,200. This is one historical pair on a named SDK and libc++ revision. Keep the original test identity after the parent bumps its dependency.

## From an observation to a review

1. **Find the owner.** Check the current upstream branch, releases, issues and open PRs. Record the date and full commits. For NXDK check the parent gitlink and the component repository independently. For XODK distinguish a release archive, a development checkout and our application overrides. Help an existing author first, as in [PDCLib #64](nxdk-fread.md). Credit the reporter, diagnosis, source revision and license. A similar upstream fix alone says nothing about its provenance.
2. **Write the pass rule before testing.** Give the smallest failing input, the expected behavior, an observable failure and a neighboring case that must keep working. For an extension, specify the missing capability and backwards-compatibility checks. For a race, name the invariant and force the interleaving. A lack of crashes under load is weak evidence.
3. **Change one thing.** Use clean stock A and A plus the proposed change B. Run the same test on both. Record compiler and flags, exact commands, dependencies, fixture identity, build hashes, sample count, timing source and cold or warm state where relevant. Verify the deployed binary. Keep negative and inconclusive runs. Rebase or edit the patch and repeat the affected checks before restoring Ready.
4. **Match the test to the claim.** Host tests can settle CLI behavior. A deterministic model demonstrates a possible interleaving. xemu can establish functional behavior on that version. Physical timing, DMA, interrupts, audio, memory pressure and hardware throughput require the exact patch on the same Xbox. Record CPU, RAM, storage, network, capture method and observer overhead. Label unavailable historical details. Follow the [hardware queue](../HARDWARE-QUEUE.md) and [contributor guide](../CONTRIBUTING.md).
5. **Quantify the result.** Give failures over attempts, units and raw observations. For performance, define a meaningful threshold and run count up front, alternate A/B and B/A, report spread and outliers, and repeat A if drift is plausible. For playback, match the media hash, codec, path and console. Score unique pictures, cadence, audio continuity and elapsed time separately. A correctness result alone establishes no speedup.
6. **Package one reviewable change.** Follow the destination's contribution rules. Include the smallest regression test in the upstream change. Pin a public, permission-cleared fixture or provide a generator. Include concise expected output, text logs, checksums and build instructions. Remove private paths, tokens, copyrighted media and personal captures. Keep reviewer materials independent of this private fork. Include failed and skipped checks, even if unrelated. Review and approval to publish are separate steps.

## Tracking a proposal

In the active table add a row with four cells, priority, review, claim and next action. For XODK move the row between the matching subsections as its status changes. Replace the empty submission notice with the table when opening a PR. After merge use a `### Tracking adoption` table inside Active proposals until archived. Use plain `Explore` for a lead. Once there is a patch or independent PR review, link the stage name to the record relative to the ledger, for example `sdk-review/xodk-mutex.md`. Start from [the mutex draft](xodk-mutex.md). Use one field per row, literal values and full lowercase Git hashes. Keep additional notes outside the table.

| Review | Evidence required |
| --- | --- |
| Explore | Ledger row only. Record the question and next experiment. |
| Supporting | Someone else's PR. Identify their contribution, exact revisions and our independent protocol. Never count it as our submission. |
| Draft | Record Owner, Checked (YYYY-MM-DD), Base, Candidate, Claim, Credit, Target, Protocol, Pass rule, Limits and Next. Include Parent SDK for an NXDK component. |
| Ready | Add Tested equal to Candidate, Risk, Before, After, Controls, Evidence and SHA256. A reviewer has enough to repeat the scoped claim. Disclose pending full CI. |
| Submitted | Ready plus the owning repository's PR URL. Keep the URL through later stages. |
| Merged | Add Upstream commit verified in the destination. A closed PR alone proves no merge. |
| Released | Identify the first Release containing that commit and how inclusion was checked. |
| Adopted | Verify the actual upstream commit and Omega pin. Record Removal of the exact workaround or why none existed, matched Retest and Rollback. A direct commit pin may precede a release. |
| Closed | Preserve identity, credit, disposition and next action for a declined, superseded or withdrawn proposal. Link the replacement if any. |

Use Risk `host`, `portable` or `hardware`. For portable changes include Target coverage. Target is `host`, `xemu` or `console`. Console results require Rig, Stock XBE and Patched XBE SHA-256 hashes. For Evidence use a file relative to this directory or an HTTPS artifact URL pinned by full commit. Give the SHA256 of the exact bytes. For a directory of evidence use a manifest or archive. Keep a separate row for an independent upstream fix if the original submission was superseded. Use the active table for tracked rows until archiving the record and moving its link to the historical section together. Place archived records in a subdirectory and update relative links. Record dates, previous results and reasons for status changes below the table.

## Before opening the PR

Use a short title naming the observable correction. In the body, give the failure and cause, the narrow fix, a copyable command, a small stock / patched / control table, platform and exact revisions, limits, credit and issue links. Ask a second reviewer to reproduce it without verbal setup. Refresh the upstream comparison and verify every external link before sending.

From the Kodi repository root run these checks with Python 3.10 or newer.

```sh
python xbox/sdk-review/check.py
python xbox/sdk-review/test_check.py
python xbox/sdk-review/check.py --base origin/main
```

[SDK review records](../../.github/workflows/sdk-evidence.yml) runs those checks and the pinned profiler and [NIC transmit](xodk-tx.md) replays on pull requests to main and pushes to main. On PRs the base comparison requires a matching ledger or review update for changed SDK commit links in the root README, the NXDK bootstrap revision or patch directory, XODK overlays under `xbox/port/lib/xodk-*`, and the XodkLan and XodkTransmit CMake adapters. The offline checker validates the active rows, required fields, revision formats, PR ownership, local artifact hashes and links to records. It cannot discover an unlisted patch, verify remote bytes, confirm a merge, judge causality or test the console. Reviewers must check those facts. To block merges on failure the repository needs this job as a required status check.

## Verify an archived XODK patch

For each local XODK patch record, add a `Candidate tree` row with the output of `git rev-parse 'HEAD^{tree}'` on the tested candidate. Review that value against the PR commit. Use `git diff --binary BASE CANDIDATE` for the patch. Keep each patch independent of other open PRs.

In an XODK clone containing the recorded bases, run `python -I /path/to/xbox/sdk-review/trees.py`. CI runs the same check using the pinned source. When adding a new base, make its Git objects available to that job as well. Replay uses a temporary index, applies each patch separately and compares the resulting Git tree with the recorded one. Your index and working files stay untouched. Git can add objects to the local object store.

The evidence digest checks the archived file. The tree check covers every tracked path and mode after applying it. Neither check monitors the live PR branch or proves runtime behavior. After a rebase check the live head again and refresh the affected tests.
