# Contributing to the original Xbox port

Open Xbox pull requests against `main` in `ZacharyLeahan/kodi-omega-xbox`. Describe the user-visible problem and how a reviewer can exercise the change. The [source layout](README.md#source-layout) shows where Xbox code and assets live. Team Kodi’s [contribution guide](../docs/CONTRIBUTING.md) covers coding conventions and contributions intended for upstream Kodi.

## Choosing a design reference

Use Windows Kodi Omega with Estuary for the controller gesture, menu placement and dialog. Study ES-DE on Windows for how a player discovers a game or maintains its library entry. Check XBMC4Xbox Redux, Rocky5’s XBMC4Gamers and Rocky5’s XBMC-Emustation for original-Xbox media layouts and launch behavior. Record the reference for each decision and verify responsiveness on the physical console. [Project intent](../README.md#project-intent) · [Preview repair example](ES-DE-PARITY.md#repair-a-gameplay-preview)

## Show what you tested

Name the SDK and revision, the target (xemu or a physical Xbox), and its RAM size. Describe the starting state, the actions you took, and the observed result. An xemu-only result is useful. If hardware behavior is still unknown, say which check remains. For a physical test, install the build in a separate application directory alongside the working dashboard.

For a performance change, compare the same workload before and after. For a Games wall change, for example, record the library size, view, output resolution, and whether this was the first opening or a warm return from Home. Say exactly what you timed: the list becoming navigable and the last visible cover appearing can happen at different times. A short table, log excerpt, or capture is enough to show the result.

For a filter change, compare the count displayed before selection with the number of games shown afterward. Include a case that combines two values in one field with a value in another. For a launcher change, check the path from selecting a cover to reaching gameplay. [Design principles](../README.md#design-principles)

## Upstream SDK patches

Use the [SDK review standard and examples](sdk-review/README.md) for both [NXDK](NXDK-UPSTREAM-CANDIDATES.md) and [XODK](XODK-UPSTREAM-CANDIDATES.md). Add the ledger row and evidence in the same change. Run `python xbox/sdk-review/check.py` from the repository root. Include the exact reviewer command and limitations in the PR.

## Credit sources and record progress

When adapting code, name the author or project, link to the source revision, and preserve its license and copyright notices. For artwork, record the creator, source, and license or permission alongside the existing asset credits. [Project credits](../README.md#project-credits) · [Console logo credits](GAME-LOGO-CREDITS.md)

If a change closes or narrows a documented gap, update the relevant parity row with its status icon, the tested workflow, and any remaining check. Use generic game or movie descriptions where the title is incidental. [Parity reports](../README.md#feature-comparisons)

For independently authored tools that you have the right to release under MIT, include your copyright notice and an MIT SPDX identifier. For adaptations, retain the source notices and record the applicable license in the [Xbox license credits](LICENSE-CREDITS.md).

## Upstream Omega check

[Upstream Omega](https://github.com/ZacharyLeahan/kodi-omega-xbox/actions/workflows/upstream-omega.yml)
runs daily at 09:17 UTC, on pushes to `main` and on manual dispatch. It compares
the live `xbmc/xbmc:Omega` branch to this fork's `main`. The summary shows Xbox
commits ahead and Omega commits missing. Only missing Omega commits require a sync.
A failed API request is reported separately in the run log. The check is read-only.

If commits are missing, fetch Team Kodi's Omega branch and merge it on a topic
branch based on `main`. Review overlapping Xbox overrides, test and open a PR.
Do not use the parent repository's master branch as the Omega baseline.
