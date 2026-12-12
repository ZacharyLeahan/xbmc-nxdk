# Games wall preview memory on 64 MiB xemu

The matched runs used release-optimized XODK v0.1.11 with SD Estuary menus, 981 fixture installation records and 966 Games wall entries. Both disks came from the same snapshot. The cover-only disk had no matching movie for either selected game. The preview disk had two distinct 256 × 192 MPEG-4 Part 2 motion patterns. Both ran the same instrumented development XBE, SHA-256 `a7fd959cd8d3909ccf845859b91730b453d7e968ea4d57abd617cc8626d345c5`. The staged development build includes the gameplay browser. This test exercised ordinary delayed tile focus.

| Warm measurement | Covers | With previews |
|---|---:|---:|
| Median free RAM on either selected tile | 8,452 KiB | 7,168 KiB |
| Lowest sampled free RAM on either selected tile | 8,452 KiB | 6,144 KiB |
| Resident texture storage on either selected tile | 9,150,976 B | 9,413,120 B |
| Resident texture storage at Home | 8,249,856 B | 8,249,856 B |
| Median free RAM at Home, cycles 6–10 | 9,476 KiB | 8,832 KiB |
| Median free RAM at Home, cycles 26–30 | 9,476 KiB | 8,704 KiB |

The extra 256 KiB of texture storage disappeared on every return Home. The typical preview-run Home reading fell 128 KiB at cycle 14, then held at 8,704 KiB through cycle 30 except for a transient cycle-23 dip to 7,680 KiB. Free RAM includes the entire guest. The measurements do not identify an owner for the difference. No sustained cycle-by-cycle decline was demonstrated.

Both runs completed all 30 cycles and all 60 Home captures matched the inspected Estuary navigation panel. The cover-only run produced 60/60 static tile pairs. All 60 preview selections displayed the correct clip color. Motion was visible in 59/60 pairs. The two cycle-eight A images were identical, including the full screen; the log confirms the correct decoder and first draw. Two samples cannot distinguish a brief playback stall from the sampling of two identical displayed images. The other game in the same cycle moved normally.

The reusable audit returns status 1 for the original run so the motion exception remains visible. The [checkpoint CSV](checkpoints.csv) includes both tile checks and every Home reading. The [screen samples](comparison.png) show the first and last cycle in each arm. This matched 30-cycle comparison used xemu. The December 12 section below covers rapid scrolling on a 128 MiB physical Xbox.

Fresh-boot eight-cycle retest: 16/16 moving previews and 8/8 matching Estuary Home captures. Tile-pair exceptions: none.

## December 12 preview teardown and rapid scrolling

Two fresh 64 MiB xemu guests ran the same XODK application, 966-entry library, six-second red and blue clips and SD menu. The two diagnostic builds differed in preview teardown and decode probing. In each of ten cycles, the test sampled the first tile during playback, stayed on that tile until the clip ended, selected the other tile and returned Home. Texture bytes come from the graphics allocator. Available RAM covers the whole guest. [Paired checkpoint data](after-preview.csv)

| Warm checkpoint, cycles 6–10 | Previous texture storage | Revised texture storage |
| --- | ---: | ---: |
| First clip playing | 9,413,120 B | 9,413,120 B |
| Same tile after the clip ended | 9,413,120 B | 9,150,976 B |
| Back at Home | 8,249,856 B | 8,249,856 B |

The revised player released 256 KiB of texture storage after EOF in every cycle. It also relinquishes its 256 × 192 × 4-byte CPU frame on worker exit and skips allocating a conversion buffer when probing a file. The two savings use different allocators. The corrected build showed the expected colour and motion for 20/20 selections. The previous build passed 19/20; its first sample of the second tile still showed cover art. Both builds returned to cover art after EOF and displayed the Home navigation panel ten times.

On the 128 MiB physical Xbox, each of 16 cycles opened the 6,780-entry All games wall, alternated six half-second trigger holds and returned Home. All 96 holds and 16 returns completed. Post-scroll wall samples ranged from 28,664 to 35,664 KiB free. Median Home RAM was 36,242 KiB in the first four cycles and 35,760 KiB in the last four. The two-second Home samples varied with artwork and background activity. These retail readings do not isolate an allocation owner. The available physical Xbox has 128 MiB installed. The following section covers its separate title-limited test.

## Title-limited XBE on a 128 MiB configuration

The XBE header can restrict a title to 64 MiB while the kernel continues to report 128 MiB installed. The Xbox port now uses the title budget for Games window preload, cover size, the retained collection and movie buffering. System Information still reports installed RAM.

Two disposable 128 MiB xemu runs used the same disk snapshot, a 64 MiB title limit and a populated 966-entry collection. Each visit opened All games through the phone dashboard API, confirmed the result count, scrolled and returned to Home. The table shows free KiB. Each arm completed eight visits.

| Point sampled | Previous policy | Title-budget policy |
| --- | ---: | ---: |
| Initial Home | 6,492 | 10,016 |
| Lowest wall sample | 2,112 | 3,084 |
| Median wall sample | 3,314 | 4,346 |
| Median Home sample after returning | 4,022 | 4,346 |

The previous policy's final Home reading was higher than the new policy's. Both runs include asynchronous artwork activity. These samples measure working headroom and do not isolate a leak. [Physical kernel memory probe](../xodk-hardware/RESULTS.md)

The revised policy also completed eight visits to the same 966-entry wall at 1280×720 in a title-limited 128 MiB guest. The first Home had 4,752 KiB free, and the lowest post-scroll wall sample was 3,344 KiB.

### Full library on the physical Xbox under the 64 MiB title limit

The same 128 MiB Xbox booted its ordinary profile with the XBE title limit enabled. The kernel still reported 134,217,728 bytes installed. At 720p, Home reported 1,499,136 bytes free. Opening the 6,780-game All games wall failed before the first scroll. Kodi logged a directory exception and failed texture allocations from 256 KiB to 2 MiB. The console returned to Redux. A separate 480-line build with the same title limit had 2,813,952 bytes free at Home. The wall request again failed before returning a game count. HDMI went black and the Xbox stopped answering FTP. Neither limited run completed a wall cycle.

The ordinary 128 MiB test above passed all 16 cycles with the same collection. The 966-entry guest results establish a smaller working case. To localize the failure, a 720p title-limited guest added 5,814 generated emulator records to the 966-entry fixture. Instrumentation sampled free memory during mixed-library construction. At 1,280 titles it had 4,083,712 bytes free, at 3,072 it had 1,593,344, and at 4,096 it had 212,992. The request failed before returning the list or scrolling. This reproduces exhaustion while constructing game items, independently of rendering their covers. The next change should let the wall materialize a visible page from a lightweight index, while searching and sorting across the full collection. No stock 64 MiB console was available.

### Screenshot while music plays after a Games wall visit

In a 128 MiB xemu guest with the 64 MiB title limit and a 1280×720 display, Kodi opened the 966-entry wall, returned to Home and played a WMA soundtrack. With about 2.2 MiB free at playback start, requesting a dashboard screenshot during classic MilkDrop returned the guest to its boot dashboard. The same route without screenshots completed three visualisation visits.

The dashboard now passes RGB scanlines directly from the displayed front buffer to the JPEG encoder. At 720p this removes the 2,764,800-byte full RGB copy. The repeat started with 2,293,760 bytes free, captured five readable 1280×720 JPEGs, paused and resumed the track, and completed all three returns to Home with audio still playing.
