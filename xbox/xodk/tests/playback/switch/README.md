# Media switching in xemu

[January 2 morning report](MORNING.md) · [Switching and HTTP recovery](RECOVERY.md)

[Thread creation and FLAC #49](https://github.com/ZacharyLeahan/kodi-omega-xbox/issues/49) · [Memory #11](https://github.com/ZacharyLeahan/kodi-omega-xbox/issues/11) · [Regression criteria #114](https://github.com/ZacharyLeahan/kodi-omega-xbox/issues/114)

## January 1, 2027 · harness control

[Samples](smoke.csv) from two new guest disks. One local AVC clip per boot. The clock advanced, held during pause, advanced after resume, landed past 45% and returned to idle Home after Stop. Navigation responded afterward. Both guest RAM sizes matched QMP. Neither XBE had the 64 MiB title flag. This only checks the existing compact playback harness. The AVI transition, audio output and release builds require separate evidence.

SHA-256 identifiers

* xemu `440b66ce03462360147333d5680f86934c8a8a4c177e656ed84233b7d87a02ad`
* Prior pagesLead2Stock.xbe `61b87ec34444d3e5cbece38142c996f9a13ca88d714255c9a0fb9a0ebb189dfe`
* b3020.mp4 `88f9a384ffcaf26f3c55818c2a96168a48294c33c0acbcc903f3855eef4f932b`

Keep guest images, credentials, personal paths and logs outside Git. Emulator timings do not establish physical playback speed.

## Audio controls

Run `python fixtures.py OUT --ffmpeg PATH` with a new directory and FFmpeg with libmp3lame. Tested with FFmpeg 9.0.2 on Windows. The two albums each contain 18 seconds per track at 44.1 kHz stereo. Track 1 is a 430 Hz test tone and track 2 is 730 Hz. Keep output volume low. The generator verifies the embedded PNG bytes and decodes 793,800 stereo frames per track on the host. It saves compressed and decoded hashes in audio.json. Copy only the tagged files to separate guest music folders by extension. Keep embedded.png off the guest. Confirm both album names, track order, clock movement, artwork and audio independently. A successful host decode alone says nothing about guest playback.

## First explicit setup scan on 64 MiB

Two fresh disposable 64 MiB guests, SD menus, optimized playback, RDRAND for xemu, TX handoff enabled. Start with an empty music library, configure two unlocked local roots in sources.xml, one per album. Submit setup start with activity scan_music, poll status and independently check search_albums and album_details. No song, album or path rows were injected in either comparison.

| XBE SHA-256 | Job | Albums | Ordered tracks |
| --- | --- | ---: | ---: |
| 64b8a56 baseline `eba49a7167e9acac6893bc73b05e4a42794a96a3c41b4eacdb13e58a244a385f` | scan_ended | 0 | 0 |
| Explicit source scan `6cf6ffaacd73d6b4150d6a9e4b0a503276e688676f8308db282337a37b420ada` | scan_ended | 2 | 4 |

The empty-string scan enumerated existing MyMusic paths. A separate control on the older player indexed both albums when only the two directory rows were pre-seeded. The fix uses the configured paths in the explicit setup job after the existing lock and busy checks. Scheduled scans and the video job are unchanged. The fixed guest returned art identifiers and played Signal 1 then Signal 2 to idle Home with no further command. Record this as clock and order evidence only. Cover rendering, audio output and the mobile UI are separate checks. The seed's older video DB produced SQL errors reading unrelated Home metadata in the baseline. Exclude those reads from music acceptance.

## Per-boot playback audit

Use a disposable guest and host-only xemu forwards. Keep the guest adapter and secrets private. Run `python -B -m unittest test_audit` here. Use `Trial(rpc, media, journal)` in [trial.py](trial.py) with bounded local JSON-RPC and MCP media callables, and an exclusive text file named events.jsonl. The first callable takes a method name and optional parameter dictionary and returns the result. The second takes an action and keyword arguments and returns structuredContent. Validate guest identity and the selected IDs before queueing any commands. Enable Kodi debug logging on this lab profile only.

1. Record installed RAM from QMP, title flag and exact executable digest separately. Scan and verify both two-track albums. Use new player logs per boot. Check clock and player states separately from submitted commands.
2. Each cycle runs the selected steps once in order. `v` calls movie('http', short_id) on an isolated HTTP byte-range server. `m` calls album('mp3', mp3_id) into track two. `f` calls album('flac', flac_id, controls=True) with a seek, Next, Previous and natural completion. `l` calls movie('large', local_id) from guest disk. After three seconds call home('settled'). Repeat on the same boot for a soak. Retain events and kodi.log even after failure.
3. Run `python audit.py CASE vml 1` for a single mixed cycle. Select `l` for fresh playback, `ml` for album first or `f` for FLAC controls. Change the count to the expected number of cycles. The exit status is 0 for completed, 1 for explicit decoder/audio failures and 2 for incomplete evidence. A missing clock, missing decoder checkpoints or a dashboard return alone cannot pass. Check outer harness exceptions separately. Underruns and sampled free memory are diagnostics, not physical timing or evidence of a leak by themselves.

The loopback short AVI SHA-256 is `30113e09d4fb0235015877ccfb8395ebdacd26a4c60df1b7d5af6d4b3323e348`. The local 3,703,212,188-byte AVI was read back from the guest in full and matched SHA-256 `8ec9bba793de911d22699442f28bfadc121a67be62a5e228d024908b33aaf722`. Private source files remain outside Git. The MP3 precondition uses the generated signals, so the historic soundtrack and title binary are different.

## Matched regression screen

Run `python -B -m unittest` in this directory. After confirming identical fixtures, guest settings, logging, player route and iteration count, run `python compare.py REFERENCE CANDIDATE vml 1`. Use an isolated control with complete logs. The tool additionally compares the original disk digest, installed RAM and XBE title limit. It reports signed minimum-sample and final free-memory deltas in KiB (candidate minus control). It does not assign a leak threshold or compare wall-clock speeds. A new logged worker error or sampled video underrun fails this screen. Missing controls and incomplete cases are unverified. The case metadata alone cannot detect different files uploaded after boot. Keep the workload manifest with each pair. Use the [physical gates](../../../../NON-FUNCTIONAL-REQUIREMENTS.md) before claiming release readiness.

## First matrix · January 1, 2027

[Results and hashes](runs.csv). First 12 rows, SD menus, new guest disk per boot, debug logging, explicit-scan XBE. The limited copy sets XBE initialization bit 0x4 with identical code. HTTP ran on host loopback. The 64 MiB guest and 128 MiB guest with the title limit enabled are separate configurations.

* Eleven completed. The first 64 MiB limited control timed out at startup before playback. Dashboard FTP returned and the log ended at network service startup. Two fresh retries completed. No evidence of a decoder failure at startup.
* Both 64 MiB limited mixed runs sampled a minimum of 1,012 KiB free. Final readings differed by 900 KiB. The same switch with the unrestricted XBE at 64 MiB sampled 384 KiB, limited at 128 MiB 564 KiB, unrestricted at 128 MiB 53,204 KiB. All five completed with zero reported underruns at video checkpoints. These sparse samples do not establish a safe floor or a leak.
* Both FLAC controls reached 793,800 PCM frames per uninterrupted track after navigation. At 128 MiB the 9 s seek landed at 9.726 s. Sound, display, release profile, a complete video database and physical Xbox checks remain open.

## Rejected experiment · trim unused heap space on close

Only in a separate lab executable, after the existing XODK close memory sample for wasPlaying, check TitleMemoryBudget at or below 64 MiB. Sample mallinfo, call malloc_trim with 128 KiB of padding, sample physical memory again and log both snapshots. No allocator or decoder policy changes in the retained player.

The paired four-cycle limited 64 MiB switch runs (reuse64a and trim64b) both completed. The minimum free-memory sample went from 628 to 400 KiB while final free memory went from 1,688 to 2,136 KiB. Seven of twelve trim calls reported release. Both runs showed zero underruns at logged checkpoints. Final readings alone vary by more than the apparent gain between unchanged single-cycle runs. The one-cycle 64 MiB comparison gained only 4 KiB at the sampled minimum. Keep the experiment out of normal builds. No evidence here establishes an improvement at the most constrained point or a physical speedup.

## Cover and navigation checks

After verifying the isolated guest port and scanning the generated albums, set XEMU_TEST_PASSWORD from the private test profile and run `python music_guest.py PORT OUT/embedded.png NEW_CASE --play`. This requires Pillow and a loopback forward to 10.0.2.15 port 8080. Keep the credential out of evidence. Omit --play for a read-only check. Compare the image bytes decoded through Kodi's HTTP image endpoint with the original PNG. The 256-square test chart permits a mean absolute error of 8/255 per color channel for JPEG caching. This threshold is specific to this synthetic fixture.

Both art64 and art128 found the expected album names, order and shared cover per pair, and returned both 256-square images at worst-channel error 4.8. FLAC navigation and final PCM counts passed. This verifies the image endpoint. Rendering on TV and in mobile Safari still needs a separate test.

Repeated four-cycle movie and MP3 runs and three-cycle FLAC-only runs completed on both memory sizes. The combined swap64a and swap128a jobs stopped on the FLAC seek check after the MP3 stop. The sampled position stayed at 1.174 s and 1.067 s respectively through the four-second host timeout. Both runs remain incomplete. A queued command and a later dashboard state do not prove seek completion.

## Allocation failures during completed playback

The initial audit missed GUI allocation failures when every player command completed. The revised audit rejects an explicit allocation error even when the playback subtest succeeded. Recomputed rows retain the original evidence hashes. The oom_count field counts logged out-of-memory events, not distinct user actions.

The unrestricted 64 MiB guest completed 20 mixed cycles. Its minimum sample was 68 KiB during local AVI playback. Free memory after returning Home stayed at 1,552 KiB for the final eight cycles. Six requests for the default video placeholder failed at 524,288 bytes each. The shorter reuse64b control also had two fullscreen icon failures. Both single-cycle trim variants failed artwork allocations too. All four rows fail the combined screen. A steady late memory reading alone cannot clear this gate.

## Seek timing investigation

The standalone FLAC repeats hit the four-second host seek bound after seven full cycles on the 64 MiB guest and thirteen on 128 MiB. The timeout is a missed check. It does not prove a decoder hang. For diagnosis only, a separate trace XBE logged immediately before and after the Xbox FFmpeg audio Seek call. The diagnostic runner waited up to 25 seconds for observation and kept that series separate. Three runs per route below give the elapsed guest log milliseconds. The delayed cases add six seconds after MP3 Stop.

| Route | 64 MiB limited | 128 MiB unrestricted |
| --- | --- | --- |
| MP3 then FLAC | 369, 2960, 982 | 5681, 6694, 4232 |
| HTTP, MP3, FLAC, local AVI | 3352, 1220, 339 | 4730, 5478, 2563 |
| Same sequence with delay | 127, 106, 2447 | 129, 177, 184 |

All 18 seeks eventually finished, five after more than four seconds inside the call. The trace also logged one search icon allocation failure on direct64 and a Games directory memory failure on trace64. These are failures of the broader run even with complete seek evidence. Timing varies even on the expanded guest. No physical latency can be inferred.

## Background texture experiment · held out

The regular skin loader already bounds static images on limited machines. The background loader requested DefaultVideo.png at display dimensions. Its 256×392 image padded to 256×512 RGBA, or 512 KiB. The isolated [experiment](placeholder.patch) asks the existing PNG sampler for a 96×96 target only for that placeholder at a title budget of at most 64 MiB. Halving gives 64×98, padded to 64×128, or 32 KiB of pixel storage. The estimate excludes decoder overhead. The ordinary player still uses the original path. For reproduction apply the zero-context patch only against the matching file at blob 3850b49a45 after checking its identity.

Both unrestricted 64 MiB 20-cycle patch trials avoided logged allocation failures. Minimum samples were 68 and 524 KiB. The unchanged repeat between them also avoided logged allocation failures at a 64 KiB minimum. One patched trial (skin64b) reported a movie queue empty at 4,032 ms, one underrun at the next checkpoint. Compared to base64repeat the regression check flags this. The four-cycle 128 MiB control completed. The result is inconclusive for allocation reliability, and the underrun needs investigation. No causal link to the patch or audible dropout was established. The change stays out of normal builds.

## Local FLAC seeker and independent sample checks

The retained XODK change handles forward seeks within 10 seconds and 480,000 frames of the active local FLAC decoder cursor by reading into the existing scratch buffer. It discards exactly the gap, checks for Stop or a superseding request between reads and resumes with the next PCM frame. The cap bounds decoded distance, with no wall-time guarantee. Initial, backward, longer and remote seeks retain the existing path. MP3 and WMA are unchanged. The clean128 run completed 20 cycles within the original per-seek timeout. The first clean64 boot timed out before playback.

For independent diagnostics only, on the matching XboxMusic.cpp from ca447e7aba apply `git apply --unidiff-zero xbox/xodk/tests/playback/switch/pcm-probe.patch` from the repository root in an isolated checkout. Inspect insertion anchors before building. The measured probe build included the placeholder experiment and debug logging. Its SHA-256 was `3d773406b52c6a96f7bdc9acac7bd13cbe4b3f70fdd4b65df152d55ac0fe847c`. Neither probe nor placeholder is enabled in the retained player.

Play the first 18 s stereo FLAC. At 1–3 s use Player.Seek to 50%, then 25%, then 90%, waiting for each new position before the next request. Stop, wait for idle Home and repeat for three passes per guest. Use `python verify_pcm.py TRACK.flac kodi.log --ffmpeg FFMPEG`. The checker compares the logged cursor and the first up to 256 decoded stereo frames before gain with host FFmpeg signed 16-bit samples. Guest milliseconds span the request on the player thread through the first decoded buffer, excluding output latency. The 9 s seek exercises the new path. The 4.5 s and 16.2 s destinations exercise both fallbacks.

On the original fixture all 18 windows matched across the two RAM sizes. The repeating signal yields identical windows at 9 and 16.2 s. This weakens position discrimination. The 64 MiB log also recorded an unrelated Games directory allocation failure. Successful samples cannot clear a memory failure or verify the sound reaching a listener.

## Retained player and mixed cases · January 2

See [runs.csv](runs.csv). A cycle counts a return to idle after all legs. The screen column also evaluates the decoder evidence, reported underruns and logged failures. A failed screen can still have every cycle. The minimum is sampled available memory, with no guarantee of capturing transient or contiguous allocation pressure.

* forward and full combine the FLAC change with the experimental placeholder. At 64 MiB they completed 20 FLAC and five mixed cycles respectively. At 128 MiB the control channel timed out after 15 FLAC cycles and a separate mixed run returned RPC error -32602. These are incomplete trials.
* clean cases remove the placeholder. At 64 MiB cleanMix64 reached five mixed cycles but failed two 65,536-byte allocations loading radio-button-off.png and settings.png. The expanded guest completed five cleanly. Four video → MP3 → large AVI cycles each on unrestricted guests had no sampled underruns. The 64 MiB guest sampled just 204 KiB free.
* Through cleanLarge128 the pre-existing video database was incomplete. Starting with check64 and check128 use an empty Omega v131 database with SHA-256 `d891128b38e534d10ffd6edb57859931a0bb513fc41d44d0fde666f8a54c1029` before adding the two fixture movies. Verify both entries through movie_view and SQLite integrity_check. Both new single-cycle mixed controls completed. Keep these cohorts separate. A schema change alone does not explain prior failures.

## Complete-database FLAC trials

The reference uses the corrected music scan without the short forward seek. Each unrestricted guest began with the same two albums and video schema. Stop the sequence at the first failed step. The [per-attempt observations](seek.csv) cover only the FLAC-only cases in this table. They use host monotonic time from the last qualifying Signal 1 observation before the command to the first observation in the 8–12 s window. The harness polls about every 750 ms plus request time. Its four-second loop budget starts after submitting the seek and is checked before polling. These are end-to-end observations, not decoder latency.

| Guest | Reference | Revised | Median observed ms, successful attempts only | Maximum successful ms |
| --- | --- | --- | --- | --- |
| 64 MiB | 6 cycles, timeout on 7 | 20/20 | 938 → 1,312.5 | 1,734 → 2,922 |
| 128 MiB | 9 cycles, timeout on 10 | 20/20 | 1,313 → 913.5 | 2,578 → 2,515 |

The revised runs reached the target on every attempt. No uniform median speedup is demonstrated. The unequal counts, polling interval and first-failure stop rule preclude a reliable performance or failure-rate estimate. db64 still failed the broader memory screen. Two 64 KiB skin allocations failed before the first player open. Free-memory polling during playback would have missed both. db128 completed without a logged allocation failure.

### Frequency sweep cross-check

Replace only switch1.flac in the disposable guest with the following fixture. Keep the same art and second track. From the generated audio directory use FFmpeg 9.0.2.

```
ffmpeg -n -f lavfi -i "aevalsrc=0.07*sin(2*PI*(220*t+13.373*t*t)):s=44100:d=18" -i embedded.png -map 0:a:0 -map 1:v:0 -ac 2 -sample_fmt s16 -c:a flac -c:v copy -disposition:v attached_pic -metadata:s:v "comment=Cover (front)" -metadata "album=Switch FLAC" -metadata "artist=Omega QA" -metadata track=1/2 -metadata "title=Signal 1" sweep.flac
```

SHA-256 `1a9cf908802072c15624bcc958762c036f221a46ab2d91d4cae06641b7acd592`. Run the same three seeks and verifier against sweep.flac. All 18 sweep windows from the two complete runs matched the host, with distinct checksums at all three positions. [Sample checks](windows.csv) include these and the original tone runs. The dedicated probe uses Stop after the third seek and does not exercise the full album sequence.

The first 64 MiB sweep attempt stopped on pass two. The decoder logged the correct 4.5 s cursor and checksum, but polling saw 9.854 then 6.782 s and missed the 4.35–6.2 s acceptance interval. Retain this timeout separately. Both that attempt and the complete 64 MiB repeat logged allocation failures. No such error was logged on either 128 MiB sample run. These checks establish pre-gain sample content only.
