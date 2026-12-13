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

The ordinary 128 MiB test above passed all 16 cycles with the same collection. The 966-entry guest results establish a smaller working case. To localize the failure, a 720p title-limited guest added 5,814 generated emulator records to the 966-entry fixture. Instrumentation sampled free memory during mixed-library construction. At 1,280 titles it had 4,083,712 bytes free, at 3,072 it had 1,593,344, and at 4,096 it had 212,992. The request failed before returning the list or scrolling. This reproduces exhaustion while constructing game items, independently of rendering their covers. No stock 64 MiB console was available.

### Paged Play library at 720p

The 64 MiB path stores merged launch records and filter fields in a profile-local SQLite index. The dashboard displays up to 48 games plus page controls. The phone requests 24 games at a time. Both use the full index for searching. The current launch history is joined to stored game and variant paths. Expanded consoles retain their in-memory game wall.

On the physical 128 MiB Xbox with the 64 MiB XBE title limit, an early paged build indexed the existing 6,780 titles across 28 platforms in 12.7 seconds. HDMI showed the populated first wall and a subsequent game launch. The remote returned the last 12 games at offset 6,768. Only 376,832 bytes were free in one wall sample. The console stayed on its firmware splash after returning from the game. The final-build retest follows below.

A separate 64 MiB xemu guest ran the revised artwork and paging policies at 720p with 966 fixture entries and 5,814 generated catalog entries. The test counted distinct launch IDs across all pages, combined title and platform, paged by play count and last played, focused the final game on the TV and returned Home. Timings measure LAN API replies or the logged directory setup as indicated. For a repeat on a populated dashboard, run [check_game_pages.py](check_game_pages.py) with the console's JSON-RPC URL.

| Final 64 MiB guest measurement | Result |
| --- | --- |
| First All games request, including index construction | 30.9 s |
| All 283 warm remote pages | 188 ms median, 250 ms at the 95th percentile |
| Full title and metadata suggestion response | 172 ms |
| Recently played response including the first All games page | 343 ms |
| Six Home → All games → last game → Home cycles | 5.07–6.21 MiB free at the wall checkpoints |
| Warm show-results call on visits 2–6 | 719 ms median |
| Logged Games window setup on the six measured visits | 149–165 ms |

The guest selected More games with Right and Select. A captured dashboard frame showed the first game of the next page selected beside Previous games. All game and dashboard images stayed in the private test workspace.

### Physical Xbox paging and artwork retest

The 128 MiB Xbox ran the guest-tested paged executable with the 64 MiB title flag at 720p. The first remote All games request took 37.0 seconds, including 36.8 seconds building the index. The next 283 requests returned all 6,780 distinct launch IDs. Median page latency was 140 ms and the 95th percentile was 157 ms. Search suggestions for 6,780 titles and 28 platforms took 235 ms. Combining Nintendo 64 with the Snowboard Kids 2 title filter returned one game in 218 ms. Fetching the last result by play count and by last played passed.

Six visits opened All games, focused the final game, scrolled and returned Home. The first show-results call took 828 ms. The next five took 328–437 ms (375 ms median). Wall checkpoints had 1,424–1,432 KiB free. These samples preceded a separate controller test with artwork and previews active. HDMI showed More games selected at 49/49 and the first game of the next page selected at 2/50. Free memory on the second page reached 652 KiB. A subsequent selection launched the NES game from that page and reached its title screen. A second launch reused the saved index and served the first page in 125 ms. Previous games returned to the first page on HDMI. A subsequent Home request returned the console to Redux. The log ended without an allocation exception on that transition.

The revised low-memory build asks the image decoder for 48 × 64 game thumbnails and keeps the cover on screen when an automatic preview would start with less than 3 MiB free. An explicit gameplay preview keeps its original behavior. Decoder rounding and GPU padding can increase the actual texture dimensions.

| Revised build on the title-limited Xbox | Observed result |
| --- | --- |
| Full remote traversal | 6,780 unique IDs, 283 pages, 140 ms median, 172 ms at the 95th percentile |
| Last-game focus, scroll and Home | Six completed cycles, 328 ms median warm show-results call on visits 2–6 |
| More games → Previous games → Home, with artwork settled | Six completed cycles after full traversal. The second page had 812–2,876 KiB free and Home had 2,876–3,392 KiB free |
| Preview decoding | The Xbox log recorded rendering both pages' selected game previews |

HDMI confirmed the page controls and highlighted games in each direction. The revised build still logged a 64 KiB texture allocation failure, repeated twice, at startup before the wall checks. A fresh launch of the revised executable completed six more settled forward, backward and Home trips. Checkpoints on the second page and Home showed 2,636�2,840 KiB free. Both revised runs used LAN input. The controller launch to a game title screen was on the preceding build. After the repeat, the regular 128 MiB dashboard returned to Home. Longer sessions and an Xbox with 64 MiB physically installed remain untested.

### Screenshot while music plays after a Games wall visit

In a 128 MiB xemu guest with the 64 MiB title limit and a 1280×720 display, Kodi opened the 966-entry wall, returned to Home and played a WMA soundtrack. With about 2.2 MiB free at playback start, requesting a dashboard screenshot during classic MilkDrop returned the guest to its boot dashboard. The same route without screenshots completed three visualisation visits.

The dashboard now passes RGB scanlines directly from the displayed front buffer to the JPEG encoder. At 720p this removes the 2,764,800-byte full RGB copy. The repeat started with 2,293,760 bytes free, captured five readable 1280×720 JPEGs, paused and resumed the track, and completed all three returns to Home with audio still playing.

### Overnight Games wall in 64 MiB xemu

On December 12-13, 2026, the isolated Omega guest traversed 283 pages of 24 entries (the final page was partial). The 966-entry fixture plus 5,814 synthetic entries yielded 6,780 distinct launch IDs. The first request took 32.6 seconds including index construction. Median page time was 206 ms and the 95th percentile was 260 ms. Screenshot evidence showed focus moving from item 48/49 on the first page to 2/50 on the next and back to 48/49.

An exact title and platform filter found one entry. Combining the Action and Sports genres with the Activision publisher returned the same 38 IDs as an independent query of the active library database, across four result pages. Separate play-count and last-played sorts each matched the expected order, count and last-played value for all 6,780 entries. The independent calculation merged the fixture's two history databases. The fixture reused artwork across synthetic entries.

The dashboard completed 596 wall visits and returns to Home across the sessions below. The first connection closed on visit 368. A second visit timed out on visit 384. The harness reset the guest after each incomplete visit. Both failures left a guest application log. The resets prevent a continuous-run claim beyond the initial 367 visits.

| 64 MiB session | Returns Home | First / last Home samples, median KiB (up to 20 each) | Lowest Home KiB | Lowest sampled wall KiB |
| --- | ---: | ---: | ---: | ---: |
| Initial boot (23:53:38 ET to 02:05:13 ET) | 367 | 7,056 / 6,624 | 4,576 | 4,576 |
| After recovery (02:06:38 ET to 02:11:13 ET) | 15 | 6,316 / 6,316 | 6,312 | 5,892 |
| After recovery (02:12:41 ET to 03:12:29 ET) | 177 | 6,824 / 6,240 | 6,240 | 5,800 |
| Final fresh boot (03:43:47 ET to 03:56:54 ET) | 37 | 6,996 / 6,996 | 5,972 | 5,972 |

In seven-frame focus captures, the moving grid appeared on 50/50 red-clip selections and 50/50 blue-clip selections. The missing tile showed a moving fixture grid in 0/50 sets. Detection required two successive frame pairs with matching hue and changing pixels.

Of 50 fully captured D-pad Right presses from the missing tile, 48 showed the selection advancing and 46 showed the next preview moving. On those motion captures the median first confirmation was 2.42 s after key release, the 95th percentile 3.48 s and the maximum 7.77 s. These upper bounds include screenshot acquisition.
