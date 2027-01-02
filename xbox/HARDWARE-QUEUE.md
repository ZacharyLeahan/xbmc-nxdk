# Shared Xbox hardware queue

[Engineering handoff](CODEX-HANDOFF.md) · [Issue 117](https://github.com/ZacharyLeahan/kodi-omega-xbox/issues/117) · [Acceptance](NON-FUNCTIONAL-REQUIREMENTS.md) · [Evidence index](xodk/tests/playback/integration/beta2/README.md)

**Idle · January 2, 2027.** Completed 07:33–08:18 Eastern (12:33–13:18 UTC), ahead of the 08:45 cutoff. [Stock and Rowsafe report](xodk/tests/playback/integration/physical137/README.md). The dashboard returned to Home with zero players and FTP connections. Removed the 13 session directories. Dashboard, fallback and frozen hashes matched. No active reservation.

Victus operated the January 2 session for [#137](https://github.com/ZacharyLeahan/kodi-omega-xbox/issues/137). Preflight confirmed 733 MHz, 128 MiB, kernel 1.0.5838.1, 720p60 and 100 Mbps full duplex to the Wi-Fi host. Direct P2 input and HDMI worked. Times use the host clock. The console clock changed across title boots without manual adjustment.

* Active and fallback dashboard SHA-256 `883bc6e509bbac64f5daf2dfee1083e3ee343db83ca87b8c0a39541419374a5f`. Frozen Beta 2 SHA-256 `c535b0a32508f74685f6a3cb4fbfdee37e390055a9c97d29d62b01791f73b63a`.
* Stock HD `4ea9c3017c` · XBE `c002dfe343909ec8c77b9cee2044cc466ca47969f68be4a8999dd5182ab66e09` · local movie `70f5bdb20c42a2ee6e9bb8695461ebddae80a9a52894aaea56518e6ae89e071a`. Victus restored the dashboard after the paired video and stereo captures.
* Diagnostic A `3b3bba8e9b63ce046696029ddc507d78e1d6b1abd66f09cb845a7db4661e4a68` · B `e9c0856a3c144da1b799bc1ed829001699203f6b6612f40b08b03a7a2f94a972` · fixture `9bd802660f16a0e2a49c365b99dd73c9d81cc726a11da0a393a7159ae1e47d79`. All 12 checks passed. [Handoff accepted](xodk/tests/playback/integration/physical137/ACCEPTANCE.md). Further H.264 tests are deferred.

**Atlas recovery verified.** The dashboard was responsive again after the earlier freeze. The two older Atlas test directories had matching ownership markers. They remain outside this session’s cleanup. Recheck ownership and authorization before any later removal.

### Queued separately · #49, #11, #114

[Emulator evidence and fixture identities](xodk/tests/playback/switch/README.md) · [Generated audio manifest](xodk/tests/playback/switch/audio.json). No authorization or assignment. These checks use a new series separate from the frozen release rows below.

1. Build native XODK controls from the scan fix ded9f5630e and seek change ca447e7aba without xemu RDRAND or diagnostic patches. Verify and record new hashes, display, SDK, profile, clock, installed RAM and title limit before playback. Use isolated copies and a new empty library. Never deploy an emulator executable. Leave the personal install and frozen candidate intact.
2. During an approved short session verify two unlocked roots, scan results, four tracks, cover art on Xbox and mobile, audible low-volume stereo, Next, Previous, natural end, short forward, backward, longer and repeated seeks, Stop during seek and return to responsive Home. Include a real local FLAC and an ordinary seek-table file. Observe HDMI and sound independently.
3. In a separately authorized overnight window reproduce the historical short HTTP movie → MP3 album → large local AVI switch with original inputs where available. Add the FLAC variant separately. Compare real 64 MiB and expanded hardware where available, tracking a limited title on expanded hardware separately. Preserve cold-start texture failures, free memory, decoder and audio thread starts, player counters, responsiveness and recovery evidence. Apply the physical acceptance criteria, stop on loss of control and verify restoration. Loopback results cannot clear the LAN or endurance gates.

January 1, 2027, 15:54-17:04 Eastern. One operator completed the approved daytime [local series](xodk/tests/playback/integration/local-pair/README.md) before the 18:54 cutoff. L1 completed with limits at Q2 and missed pictures on Redux. L2 passed the sampled navigation and Watch checks. See the report for remaining cases. P2 controlled menus, with HDMI used to verify outcomes. Redux was permitted to correct an invalid clock. The time display changed and the resulting date was not verified. The original dashboard returned to Home with HTTP and FTP responding, zero players and zero sessions. Active dashboard, fallback dashboard and frozen XBE hashes matched preflight. Verified ownership and removed all three temporary titles and media folders. No LAN playback, endurance, publication or personal installation change.

This document is the shared record for a single Xbox, its Windows companion, S3 controllers and Cam Link. One operator owns all four resources for a session. The newest explicitly agreed reservation takes precedence over a stale worktree. Check the canonical copy and coordinate before taking the rig. Personal use takes priority.

## Scheduling and ownership

* During the day prioritize design, source and log review, builds, host tests, xemu, focused reproductions and short hardware validation. Finish a run already in progress and retain its evidence. Defer additional full films and extended runs.
* Reserve endurance, repeated full films, large matrices, leak checks, extended LAN work and multi-hour qualification for an **authorized overnight window while Zach is sleeping**. A queued item, local clock time, or an earlier window confers no permission. Batch compatible tests by build, display and network setup. Budget for setup, failures, recovery and return. Do not start a run that cannot fit.
* For a window, record date, time zone, start and hard stop, operator, authorized IDs, order, preflight and restoration plan here or in a linked reviewed update. Use `queued → reserved → running → passed / failed / inconclusive / blocked`. Record actual hashes before starting. Run one test at a time. Only the operator controls the console, network services and capture. Other work can analyze completed evidence offline.
* Apply the [physical workflow](CODEX-HANDOFF.md#physical-workflow) before and after each batch. If input or networking fails, preserve the last evidence. If both the USB completions and services stop, stop the batch. No repeated blind launches, firmware changes or unattended power recovery. Keep unfinished work in priority order.
* Morning record per ID — actual run times, hashes, environment and both links, observation method, outcome including every failure, evidence link, uncertainty, next action and verified restoration. Keep raw files and local paths private. No automatic publication.

## Next overnight batch

All rows are **queued, unassigned**. Estimates include brief transitions, exclude offline scoring and assume prepared local fixtures. Each uses frozen Release `24f10dd849`, XBE SHA-256 `c535b0a32508f74685f6a3cb4fbfdee37e390055a9c97d29d62b01791f73b63a`, stock clock, 128 MiB, regular kernel, 720p60, original stereo AAC. Use a separate verified copy and isolated profile. Never borrow the personal install. If unavailable, block that row. A different image or input gets a new series. References below are SHA-256.

| ID | Input | Digest |
| --- | --- | --- |
| B3 | Bunny Sunflower 720p30 Q3 | `50059822588ea4d44d867676d9e1d976f9471f76954a8c926a6d6f811dd11beb` |
| B5 | Same edition, 720p30 Q5 | `c46b2964e4aa3bb5121ec1db4d41d71f69fff7c674be06077eae40afa52e9b09` |
| S4 | Sintel 1280×546p24 Q4 | `8797e8f272fde517dcf1616d3a11c89cd01c27162c943ea12fcfb82c314ec3bc` |
| L120 | Continuous Bunny Q5, 4,313,654,568 bytes | `ccbd0d26073595e01494e1a63213c413303251dbfb5da7a2fe3b263d8665459c` |

Start with identity, disk space, file hashes, reference timing and a short local Stop, seek, EOF and reopen check. For HTTP require an unchanged byte-range source on a wired server and wired Xbox. The prior Windows sender used Wi-Fi. A Wi-Fi retest is a separate investigation. Capture both video and audio with original timestamps. Keep counters on a separately identified diagnostic build.

| Order | Purpose and estimated time | Required evidence and dependencies |
| --- | --- | --- |
| R1 | Recheck B5 HTTP and B3 disk, 30 min per pair | Per run 19,037 ordered IDs, 19,035 exact two-refresh interior holds, normal elapsed speed, sound continuity and return to idle. Preserve every result. Aim for three complete runs per identical condition for headline claims under [#114](https://github.com/ZacharyLeahan/kodi-omega-xbox/issues/114). Never pool different topologies. |
| R2 | Isolate S4 delivery, 35–45 min | After a short paired investigation near 185 s, replay identical local and HTTP files. Compare both the 185.125 s and 793.208 s windows, all identifiable 3:2 transitions, waveform steps and HTTP write progress. Review all gaps independently of audio alignment. Unobservable windows stay unverified. |
| R3 | Verify L120 continuity, about 135 min | Require reliable Stop/reopen and a validated long A/V capture path first. Serve over HTTP, never stage the >4 GiB file on FATX. Require all 216,000 pictures, 11 wraps, 215,998 exact complete holds, both size boundaries, no interruptions or receiver gaps. Inspect picture 203,252. Verify EOF, reopen and service recovery. Use the [previous failure](BETA2-CANDIDATE.md#two-hours-over-http) as the negative control. |
| R4 | Repeat B3 disk and B5 LAN controls, 20–30 min | Measure first correct picture, sustained cadence through the next command, pause, resume, Stop and bookmark after relaunch. Compare warmed idle RAM across cycles, service recovery and dashboard return. Flag any progressive loss or local landing over one second. |

First resolve the LAN interruption with the fixed player. A paired diagnostic for queue depth or a later buffer experiment needs a separately reviewed image, hash and row. No candidate changes in the release control. The [Redux and Atlas matrices](CODEX-HANDOFF.md#roadmap-and-dependencies) remain gated on release and the measurement review. Add rows with pinned player binaries and measured prerequisites when eligible.

## Short daytime checks for personal feedback

**F1 superseded before execution by F2.** Separate main-based XODK HD Release at
`9ad272d2855d28ca9c40a20704d09f3eb23aae5d`, XBE SHA-256
`065e2c17ddb4b59070cd2fc59b90919ea7dc34ecb7f43aaa9d8c8d48e19afb70`.
Use B5 above as a local file and transfer fixture. Require a free rig, a new
portable lab profile, a verified complete stage, dashboard rollback checks
and a working LAN. Leave personal use and existing transfers uninterrupted.
This image does not include the private candidate's two post-integration fixes.
Keep it out of R1-R4.

* Watch. Start with a library entry missing stream rows. Check duration,
  MPEG-4, 720 HD and stereo after browsing and again after relaunch.
  Verify unavailable files give a clear fallback and existing tags survive.
* FTP. In the lab only, compare Home and Connection details with zero, one
  and two sessions. Verify upload and download arrows, idle count, disconnect
  and no activity for directory listings. Stop if services fail.
* Input. With P1 physical and P2/P3 available, observe hands-off idle, isolated
  taps, stick return to center, direction changes, simultaneous web and physical
  presses, and a slow window transition. Require no delayed or duplicate movement
  and verify intentional input from each pad. Record USB progress separately.
  Return to the original dashboard and verify recovery.

The January 1 host run of `python -B xbox/tools/test_personal_feedback.py`
passed for Home XML, FTP counts, axis thresholds, tap replacement and input expiry.
A separate simulated-stream check covered missing and partial tags, attached art,
cached metadata, failed opens and playback exclusion. The Release audit matched
PE/XBE code, 14 kernels, HTTP ABI and TCP checksum routing. Physical behavior
remains open. During personal use the active dashboard executable differed from
the frozen candidate. A transfer timed out there while input completions advanced
and HTTP and ping stopped responding. Keep this observation separate from the
candidate's film interruptions. No common cause has been established.

**F2 superseded before execution by F3.** Use all F1 prerequisites and checks
on XODK HD Release `4f20256531`, XBE SHA-256
`a4b3d926a43c29edc4a1bdbf02be6853a8bc2f1b271e393e93cbaa262abe76f9`.
Keep the F1 binary identity separate. Add the synthetic three-second AVI
`xvid-case.avi` (SHA-256 `33ecd7a5e652527477094a10463c4019dbdc29d0bb5742ca254501926db8a6b5`).
Use a lab library item with resume progress and no saved stream rows.
Verify Watch > In progress movies displays XviD, 480 SD and MP3 stereo,
then check again after relaunch. Check B5 still shows MPEG-4.

The older dashboard showed date and duration only, and the movie detail API
returned empty stream arrays. The newer code was not installed. Host tests
passed for case variants and non-XviD controls. The Release audit passed.
Host FFmpeg verified lowercase xvid and 720x306 in this fixture. Physical
acceptance remains open. Generate with FFmpeg 9.0.2 and recheck the hash.

~~~sh
ffmpeg -n -f lavfi -i testsrc2=size=720x306:rate=24000/1001 -f lavfi -i anullsrc=r=44100:cl=stereo -t 3 -c:v mpeg4 -threads 1 -q:v 4 -vtag xvid -c:a libmp3lame -b:a 128k xvid-case.avi
~~~

**F3 superseded by the integrated L2 sample above.** Keep the remaining checks on the selected release image. Original procedure follows. Use the F1 and F2 prerequisites,
fixtures, checks and restoration steps on the separate XODK HD build
`7964edd74e`, XBE SHA-256
`771e2bafd49ed8ea9de2c39ef6879562889d6207d6c0afdb09a0e11da954982e`.
On Watch, verify local B5 shows 366MB after runtime and before the codec.
Check the F2 AVI shows 675kB. Move between shelves and back, verify no
clipping or focus stalls and check the badge stays hidden on folders.
Use the isolated lab profile only. Confirm a rescan refreshes sizes.

The 256-entry RAM cache lasts for the session and clears on video scan,
clean or removal. Header probes supply known lengths. Otherwise the Home
directory worker checks local file attributes on a miss outside video playback.
No render-time file access. The host test counted one lookup for 100 repeated
requests and none for a known length. The packaged XML and Release audit
passed. L2 sampled shelf layout. Browsing performance remains unquantified.
