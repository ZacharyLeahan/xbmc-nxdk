# Working on the original Xbox port

This fork tracks Team Kodi’s `Omega` maintenance branch. Its default branch is `main`. XODK builds the primary Xbox player. The patched NXDK build gives us a second implementation to compare. Check the [SDK revisions](README.md#xbox-sdk-revisions) for the current pins.

## Before substantial work

Read [the canonical engineering handoff](xbox/CODEX-HANDOFF.md) first. This applies to the integrator and every subagent. Verify the fork, branch, SHA, worktrees and local changes before touching files. Read the relevant source, [contributor guide](xbox/CONTRIBUTING.md), [design principles](README.md#design-principles) and task-specific engineering records before implementation. Check the live [roadmap](https://github.com/ZacharyLeahan/kodi-omega-xbox/issues/117) when choosing the next milestone.

* For playback, start with the [release identities](xbox/CODEX-HANDOFF.md#which-version-is-which), [candidate report](xbox/BETA2-CANDIDATE.md), [acceptance rules](xbox/NON-FUNCTIONAL-REQUIREMENTS.md), [ledger](xbox/VIDEO-OPTIMIZATION-LEDGER.md), relevant [journal](xbox/PLAYBACK-JOURNAL.md) entries, [ceiling](xbox/VIDEO-CEILING.md) and linked evidence. Check negative results before repeating work.
* For SDK changes read the corresponding [XODK](xbox/XODK-UPSTREAM-CANDIDATES.md) or [NXDK](xbox/NXDK-UPSTREAM-CANDIDATES.md) tracker. For UI or service work read the relevant [parity reports](README.md#feature-comparisons) and [journeys](xbox/USER-JOURNEYS.md).
* Preserve the frozen release, personal title and unrelated work. Record decisions, negative results, attribution, test identities and the next unresolved check in the owning document. Update the handoff when the baseline or plan moves. The [persistent multi-agent proposal](xbox/CODEX-HANDOFF.md#proposed-parallel-workflow) is deferred until after release. This document does not enable or authorize it.

## Hardware scheduling

Use the [shared hardware queue](xbox/HARDWARE-QUEUE.md). During the day prioritize engineering, analysis, targeted reproductions and short hardware validation. Finish a run in progress and preserve its evidence. Reserve endurance and soak tests, repeated full-film playback, large benchmark matrices, leak checks and multi-hour hardware or LAN qualification for an explicitly authorized overnight window while Zach is sleeping. Queueing a test never authorizes execution.

Record priority, purpose, build and input hashes, prerequisites, duration, success criteria and operator. Batch compatible tests sequentially. Exactly one operator controls the Xbox, S3 and Cam Link at a time. Carry unfinished tests forward and leave a morning record of results, failures, evidence and restoration. Read the current IPKVM [AGENTS.md](https://github.com/ZacharyLeahan/espkvm-xbox/blob/main/AGENTS.md) before operating the rig.

## Find the source the Xbox compiles

- For a Kodi source or skin path, look for the same relative path under `xbox/port/` first. For example, the Xbox database wrapper is `xbox/port/xbmc/dbwrappers/Database.cpp`.
- A path listed in `xbox/shared-files.txt` comes from the repository root. When introducing an Xbox override for a shared file, remove its shared-list entry. Each staged path has one source.
- Edit the tracked input. The build runs `xbox/prepare.py` to assemble the tree under `xbox/build/`. For a generated asset such as the boot splash, edit the generator or its inputs. [Source layout](xbox/README.md#source-layout) · [Staging script](xbox/prepare.py)

## Sync and verify

Follow the [SDK review standard](xbox/sdk-review/README.md) before changing an NXDK or XODK patch, pin, overlay or upstream status. Update the owning ledger and linked record together. Run `python xbox/sdk-review/check.py` and the relevant reproduction. Keep submission, upstream acceptance and verified Omega adoption separate.

Use SDK updates to review local runtime patches and identify fixes that other projects could use. The [NXDK improvement ledger](xbox/port/docs/NXDK-IMPROVEMENT-LEDGER.md) records component ownership and evidence for potential upstream patches. For UI and launcher changes, follow the [design principles](README.md#design-principles).

When merging upstream Omega, compare the changed upstream paths with `xbox/port/`. Review overlapping changes hunk by hunk and carry applicable fixes into the Xbox copy. For example, the movie-set SQL fix reached the shared video database through the merge, while the database wrapper and SQLite overrides needed the same quoting fix applied locally.

Build the SDK path affected by the change and exercise the user-visible workflow. The two build recipes and their dependencies live in the [XODK player guide](xbox/README.md#xodk-application) and the [NXDK build guide](xbox/README.md#build-the-xbox-application). For test evidence, attribution, and parity updates, follow the [Xbox contributor guide](xbox/CONTRIBUTING.md).

## Test on the physical Xbox from Windows

Keep Kodi's build and deployment workflow. For input and video on the four-S3 rig, use the [Windows companion guide](https://github.com/ZacharyLeahan/espkvm-xbox/blob/main/docs/WINDOWS-COMPANION.md). Keep the ESP32-P4 off. The laptop sends controls directly to the receivers over Wi-Fi and captures HDMI through the Cam Link. Skip KVM URLs and stream warmup.

From the Kodi checkout in PowerShell, use the sibling ESP-KVM checkout with its local pairing and calibrated port order. Adjust the path if needed.

```powershell
$xbox = (Resolve-Path '..\espkvm-xbox\xbox.cmd').Path
& $xbox status
& $xbox screenshot
```

Inspect the returned PNG before sending input. On a safe menu, try `& $xbox press p1 down 110` or a short analog tilt such as `& $xbox stick p1 right 0 0.5 150`. Capture another screenshot to verify the visible result. For timing evidence, start `& $xbox record 10` in another shell with the same path set. Clips are silent. For playback acceptance follow the [paired HDMI procedure](xbox/xodk/tests/playback/integration/README.md#paired-hdmi-capture). Keep pairing files and captures local.

Report discovery, USB activity and Kodi behavior separately. The `check` command moves all four sticks. Use it only on a safe screen. If adapters move, follow the guide's calibration procedure before relying on player numbers.

## Movie benchmarks and demos

Use only verified public-domain or openly licensed films for new movie tests, example commands, captures and announcements. Follow the [open movie policy](xbox/OPEN-MOVIES.md) before selecting inputs or publishing evidence. Check the exact edition and soundtrack. If either is unclear, use an existing approved fixture or an original synthetic test chart. Keep personal rips and their captures out of the benchmark corpus, docs and release assets.

## Continuing parity work

Start with the matching [reference comparison](README.md#feature-comparisons). Keep the observed user-visible result and the open acceptance test in the report. Link detailed measurements beside their fixtures, and distinguish source inspection, xemu and physical Xbox results. A dashboard return alone cannot establish that a probe passed.
