# Games wall cover sizes

In Play, open All games or a console. **Y** cycles **Wall**, **Filmstrip** and **List** with the same selection. Wall fills the screen with covers and keeps the title still beside a scrolling synopsis. Filmstrip plays the gameplay preview beside the title, platform and synopsis, above a row of seven covers. List combines titles with a preview, platform, year, publisher and synopsis when available. The console picker and the media libraries retain their own layouts.

Navigate with the left stick or D-pad. On Wall, tilt the right stick left to shrink covers or right to enlarge them. Release between steps. During music or video playback use **View options → Cover size**. List hides the size shortcut and menu entry. Earlier saved List, Wide List and Media Info selections map to List. The two former wall choices map to Wall.

The standard 16:9 Wall fits 84, 36 or 21 covers respectively. Super Nintendo and Nintendo 64 use shorter rows for landscape boxes. On a physical 128 MiB Xbox, both layouts appeared in the 994-game Xbox collection. The log showed the same title at the List to Wall transition. The new controls still need a separate 64 MiB check.

## Nintendo 64 and List on the 128 MiB Xbox

List reserves 704 of 1920 layout units for titles. The preview grew from 792 × 420 to 1112 × 584. Press Y to switch views. When changing sizes on Wall, a spinner replaces the right-stick hint while the grid fills. Gameplay previews wait until the resize finishes.

The 16:9 Nintendo 64 grid fits 14 × 10, 9 × 6 or 7 × 5. Portrait exceptions keep their aspect ratio. Small decodes the tested 475 × 335 PNGs into 128 × 128 texture allocations (64 KiB each, down from 256 KiB). The 64 MiB page limit still applies.

Hardware check with 252 games at 720p: the first and last Small screens together showed artwork for all entries after settling, including the Rainbow Six row. Three size changes preserved GoldenEye and six rapid changes preserved Wheel of Fortune at 240. The log showed no texture errors after scrolling and resizing. Allow several seconds for a full reload. The captured Small transition took roughly eight seconds. These timings and counts apply to this library on the 128 MiB console.

### Controller and cache checks on the physical 128 MiB Xbox

With the Home library prepared, Kodi logged these directory update durations. They exclude cover decoding, input handling and HDMI output.

| Collection | Entries | Open from picker | Reopen same collection |
| --- | ---: | ---: | ---: |
| Nintendo 64 | 252 | 80 ms | 29 ms |
| Super Nintendo | 1,102 | 117 ms | 58 ms |

To repeat, nudge the left stick in each direction, press Y, wait for gameplay, press Y again, then press B and reopen the same console with A. The 12 fps recordings of both Small grids returned with covers in place and kept the selection. Opening another console still fills uncached images over several seconds. Moving far in List, memory pressure or changing size can also require new artwork. No 64 MiB hardware timings were collected for this change.

## Earlier layout measurements

These measurements cover the Xbox candidate builds in [PR #64](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/64).

The previous inset wall fit 9 × 5 covers in Small, 5 × 3 in Medium and 4 × 2 in Large. Medium is the default for an existing profile without a saved size. On the physical Xbox, a held right-stick tilt advanced one size at a time. All three sizes kept *007 World is Not Enough* selected at position 3 in a 17-game filter. A separate 64 MiB xemu fixture kept *007: From Russia with Love* at position 3 of 8. The View options button cycled through all three sizes in the guest.

## Super Nintendo Full wall

The SNES artwork directory on the test console contained 999 landscape and 145 portrait images. The most common width-to-height ratio was 1.37. This is an asset count, separate from the 1,102 library entries. The landscape layouts reduce row height and keep the full image visible, including portrait exceptions. Mixed All games and platforms outside SNES and Nintendo 64 retain the original grid.

| Widescreen size | Original | SNES on the 128 MiB Xbox |
| --- | --- | --- |
| Small | 14 x 6 | 14 x 10 |
| Medium | 9 x 4 | 9 x 6 |
| Large | 7 x 3 | 7 x 5 |

At 720p Small keeps the same width and reduces row pitch from 113 to 68 pixels. Cam Link showed the same first row starting at Bronkie Health Hero, with four additional rows. On the 84-entry paged path Small uses 12 x 7. The paged and 4:3 dimensions were checked by layout tests only.

## Full wall footer

The title and position stay fixed. After a 180 ms selection debounce the background lookup supplies a single line. Short descriptions stay still. Long ones hold for 50 rendered frames and then scroll continuously at 60 pixels per second. The continuous option avoids Kodi's standard label loop cutoff.

On the physical 128 MiB Xbox at 720p, the 60 fps Cam Link capture showed both previews playing. During seconds 3-9 (Agent Under Fire) and 11-17 (Everything or Nothing), all 359 consecutive frame pairs in each interval shifted by one pixel. These steady-state samples exclude the intentional pause on selection. They measure text motion, not preview frame rate or audio sync.

To repeat, record the widescreen Large wall at 1280 x 720 without interpolation. Pick a six-second interval with moving text and no input. Run `python measure_footer.py capture.mp4 3 6` with Pillow and ffmpeg available, replacing 3 with the start time. Check the preview separately. Compare against the same games because decode cost varies.

## Large cover clarity on 128 MiB

On the physical Xbox at 720p, the 994-game Xbox library still looked soft when the texture budget alone increased. The test profile had 955 saved paths to poster_small.jpg. For Agent Under Fire that meant enlarging a 64 × 91 thumbnail despite a 200 × 283 poster beside it. Kodi now uses the matching full poster when the install scan supplies it, preserving custom choices and leaving the database intact. Large requests its own texture directly.

Cam Link captures showed legible cover lettering on entry and after Large → Medium → Small → Large, scrolling to game 36 and returning to game 1. The dashboard reported 26.6 MiB available afterward with Tailscale and ngrok ready. This is a spot check, not a peak memory measurement or a 64 MiB result.

## Fullscreen Wall candidate

The former **Full wall** is now the single Games **Wall**. A 64 MiB title reads 84 games per page across views, with separate navigation items. A Previous games tile occupies the first slot on later pages. A 128 MiB Xbox reads each console as one list with no page tiles, so holding a trigger runs from A to Z.

| Size | 16:9 | 4:3 |
| --- | --- | --- |
| Small | 14 × 6 | 12 × 7 |
| Medium | 9 × 4 | 8 × 5 |
| Large | 7 × 3 | 6 × 4 |

Run `python xbox/tools/games-wall-timing/test_fullscreen_wall.py` to check grid geometry, selection bounds and page capacity.

### 64 MiB xemu experiment

XODK 0.1.14, SD output, widescreen layout forced in a throwaway build, synthetic cover fixtures. A temporary probe in CGUIPanelContainer::Process waited 30 calls, then moved selection every third call by one row modulo the page size. Each row below represents one run of 120 [panel intervals](fullscreen-wall.csv) measured with the GUI clock. The first three runs used a 60-game page. The last used 84. These numbers describe GUI processing. They do not measure presented HDMI frames, cold page turns or gameplay video decoding.

| Grid | Updates/s | p95 ms | Max ms |
| --- | ---: | ---: | ---: |
| 7 × 3 | 44.5 | 46 | 95 |
| 9 × 4 | 44.3 | 45 | 134 |
| 12 × 5 | 59.9 | 22 | 23 |
| 14 × 6 | 59.8 | 23 | 24 |

Both dense grids kept the complete page visible during these moves. The larger tiles scrolled new rows into view and showed occasional stalls. The 84-cover guest reported 7,794,688 bytes free after settling and 7,725,056 after More games. Back returned to Home. An earlier guest lost HTTP and FTP during repeated menu input. The same input sequence selected Update library on a subsequent run because the menu remembered its position. A later timeout was traced to a fixture XBE launch after resizing moved the selected title away from the first column. The first timeout lacks a log confirming its cause.

The final build with the probe removed displayed 12 × 7 on a 4:3 guest with 8,069,120 bytes free. The final guest completed ten consecutive Cover size changes in the menu, displayed 84 covers again and returned to Home. A separate check retained AFL Live 2004 at position 13 across Large and Medium.

### Physical Xbox, 720p, 64 MiB title limit

On December 15, 2026 the 128 MiB console ran the separate XODK candidate with the 64 MiB title flag. The test profile used existing poster paths from the stable profile’s install metadata. The native Xbox collection showed real covers, page navigation and in-tile gameplay. Dashboard input actions moved selection, scrolled rows and cycled Small → Large → Medium → Small via View options. The 14 × 6 grid includes navigation tiles on later pages. Test executables without artwork displayed fallback icons.

Cam Link recorded three segments with stereo audio. The trimmed 1280 × 720 export decoded 2,686 frames over 44.77 seconds. The 60 Hz capture rate does not establish dashboard frame rate. The dashboard reported 167,936 bytes free in one page transition sample, and a screenshot request failed under memory pressure. The samples at the ends of the three takes were 2,850,816, 2,842,624 and 1,269,760 bytes free.

### Physical page memory retest

On the same 720p console with the 64 MiB title limit and Small selected, navigate to Xbox, jump to H and advance to the page beginning with Largo Winch. Select More games to land on Motocross Mania 3. Poll Xbox.GetDashboardStatus for seven seconds, with 180 ms between responses and new requests. The [raw samples](wall-page-memory.csv) include the pre-click value at zero. The first responses took 0.58 to 0.78 seconds. The test cannot see shorter allocation peaks during the page change.

| Candidate and sample ID | Before (KiB) | First response (KiB) | Lowest after click (KiB) | Last (KiB) |
| --- | ---: | ---: | ---: | ---: |
| Original, old-next | 1,244 | 220 | 220 | 220 |
| Release outgoing textures, omit background fanart and reduce compact JPEG size, new-next | 3,016 | 3,528 | 776 | 776 |
| Also size the in-tile preview to 128 × 96, v2-M | 3,336 | 3,528 | 1,372 | 1,904 |

The original session later logged failed 2 MiB allocations and returned to the default dashboard. The comparison used the same destination with different starting headroom. The Xbox clock was corrected after the original run, so both remote services were connected for the revised builds.

The final candidate (SHA-256 c584fca5e954b722bd3b2dcded2f5364a7fb5750290e740ec6cff826e897d59d) completed eight page changes, including three more round trips between the L and M pages. Cam Link confirmed the selected page links. The log confirmed previews and audio opened on both initial landings. Free memory stayed below the 3 MiB autoplay guard on repeat landings, so those six transitions tested covers only. Back twice returned Home with 4,832 KiB free. No out-of-memory log entries appeared during the final run.

Before promotion, test longer full-library runs, compare SD and the original Wall, and verify controller stick and trigger behavior. The physical retest used dashboard input actions.

## Full-library HDMI run

The expanded original Xbox displayed 6,780 games at 720p. Each arm started at the same game. A virtual controller sent six full-pressure right-trigger holds and four left-trigger holds, with 2.6 seconds between holds. The holds lasted 400, 950, 1,400, 650, 900, 1,100, 900, 650, 1,100 and 450 ms. Actual input timestamps were logged. Different row widths and scroll speeds can produce different landing titles.

| Candidate, unrestricted 128 MiB | Medium | Small |
| --- | ---: | ---: |
| Visible games | 15 | 45 |
| Holds with a visible item-counter change | 10/10 | 10/10 |
| Median input to first visible counter change | 177 ms | 173 ms |
| Median release to settled sampled cover regions | 1,217 ms | 1,403 ms |

The Cam Link recorded HDMI with host-clock frame timestamps. The settling measurement compares a center patch in each tile against its appearance near the end of each dwell. It counts patches that changed across the movement and were stable across the final reference frames. The sampled patches cover the center of each tile. Controller input to HDMI includes the KVM and capture path. Measurements depend on the artwork at each landing and the captured frame interval.

The stable executable with the dense skin froze at item 91 during the initial Small run. Only the first of ten holds produced visible movement; FTP and the web server stopped responding. The compact candidate completed the ten-hold repeat. The first candidate recording was incomplete under host load and is excluded from the table. These comparisons use the compact candidate for both columns.

On the final page-transition build, the unrestricted physical Xbox again responded to all ten holds in each size. Median input to visible movement was 171 ms in Small and 158 ms in Medium. Median release to settled artwork was 1,565 ms in Small and 1,717 ms in Medium. The two builds produced different settling times and the relative order changed. [Final build per-hold measurements](followup-scroll.csv)

## Full library under a 64 MiB title limit

The same HD-menu build used the XBE 64 MiB flag on the expanded physical console. The Xbox still reports 128 MiB installed. The index returned all 6,780 games and the controller wall loaded 48 games per page with page-navigation tiles. Consecutive trigger holds can reach the last row of a page and then leave the counter unchanged. To compare equivalent landings, the test focused ten specific games spread across the library at both sizes. The HDMI capture measured elapsed time from the start of the RPC to the sampled covers settling, including the lookup and page change.

| Same ten game IDs, 720p | Medium | Small |
| --- | ---: | ---: |
| Matched landings with changed, settled artwork | 10/10 | 10/10 |
| Median request to settled cover samples | 1,074 ms | 1,321 ms |
| Free RAM sampled immediately after the ten landings | 4,005,888 bytes | 856,064 bytes |

The reference at each landing was the wall roughly 4.4 seconds after the focus request returned. These memory readings are individual checkpoints. The data includes each selected library index, the measured request or hold duration, the item-counter result and the number of changed cover patches. [Per-landing CSV](cover-size-landings.csv)

To repeat the analysis, record a 480 × 270 RGB HDMI capture and keep an FFmpeg showinfo log with a host-clock timestamp for each saved frame. Save the log beside the MKV as `.frames`. Save the input events as `.events.json`, with the start and release times in Unix milliseconds and the dwell duration in milliseconds. For a focus RPC, release is the time the response arrives. Run `python measure_cover_sizes.py recording.mkv small` with Pillow and FFmpeg installed. A missing counter change can occur when two selections have the same position within their respective pages.

The first physical soak hit a failure after those benchmark runs. The controller had resized the wall to Small and the selected arcade game was showing its preview. The tester then requested a game on a different page. The HDMI picture stopped on the original selection. The next status, HTTP and FTP checks timed out. The last successful memory sample was 2,433,024 bytes free. The trigger and matched-index runs above completed before this failure. The recovered log also records two failed 2 MiB allocations earlier in the session and a cache-image job failure when the picture stopped. The log does not establish the cause of the freeze.

## Physical preview-to-page retest

The follow-up completed 40 returns to Home in 12.9 minutes on the physical Xbox at 720p with the 64 MiB title flag. All 20 Small and 20 Medium cycles reached their expected windows on one boot. Each cycle visited one of ten distant library positions and used controller inputs on the landing. Seven cycles also opened the 17-game filter. The first cycle rendered the *’88 Games* preview, reached index 196, and returned Home. Both Tailscale and ngrok reported enabled and ready during the limited boot.

The lowest sample was 956 KiB free on the wall and 2,680 KiB at Home. Available memory at Home fell from a median of 4,028 KiB across the first 17 warm samples to 3,704 KiB across the last 17. The native log confirmed three decoded and rendered previews during this run. The other preview dwells have no decoder confirmation. Paired HDMI captures on cycles 4 and 5 showed a stationary cover. Automatic previews keep the cover visible when the title has less than 3 MiB free at decoder startup.

The first limited launch logged failed 64 KiB and 32 KiB allocations for Home covers and fell back to the unrestricted dashboard. A second launch reached limited Home and completed the 40-cycle route. Its startup log still recorded two failed cover allocations. A third limited launch with Small saved also reached Home and stayed there through the 35-second check. It logged three failed cover allocations. A control boot used the original stable executable with only its 64 MiB title flag changed and all three original skin files restored. It too logged a failed Home cover allocation and reached Home with 8,814,592 bytes free. Cover allocation failures therefore also occur on the baseline. The cause of the candidate’s one fallback remains open. The paging retest passed after startup.

## Tested binaries

Both builds used XODK v0.1.14. The timed runs above used compact cover decoding. The follow-up also releases the previous paged wall's layouts and cancels its preview before populating another page. A focus request for an item already on the page reuses the current items.

| SHA-256 of the XBE | Unrestricted | With 64 MiB title flag |
| --- | --- | --- |
| Compact cover benchmark | `ca2331abb7650a1e1d7c9406990fe0c5fa8c4f4013c5de96cf6f4f01662c40d2` | `c2946934102f101ca123e9a56e51d9bc6fe00170b8fb0b81a45d162bf9907fb6` |
| Page-transition follow-up | `c3252423d878455c983e3a9c1da86f1454a6455432cb8bec3f459adb3838b50c` | `327eac115db66a1f09a6a32917920be59fcfb9f450c31af7337877f09efbab6f` |

A 720p xemu guest with 64 MiB allocated ran the follow-up with the unrestricted header. Its fixture contained 966 games plus 5,814 synthetic entries sharing 144 distinct test covers. The route alternated Small and Medium, focused a calibrated preview, jumped to one of ten spread-out game IDs, navigated, and returned Home. Every sixth cycle also applied a title filter. During cycles 290 and 291 two framebuffer samples showed the expected blue and red clips moving. Inside the preview, 4,443 of 5,734 pixels changed by more than 40 channel levels in Medium and 1,418 of 1,976 in Small.

The saved run spans 4 h 44 min and 936 completed returns to Home on one boot. Eight requests timed out and the run recovered after each. The lowest sampled wall reading was 3,888 KiB free and the lowest Home reading was 5,676 KiB. The first and last 20 warm Home samples had medians of 8,020 and 6,962 KiB. Logging ended midway through cycle 944. At the next observation the host process was gone, so the rest of the scheduled overnight window has no samples. The cause of the interruption is unknown.

| Elapsed minutes | Small returns | Medium returns | Small median free at Home (KiB) | Medium median free at Home (KiB) | Timed-out cycles |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0–60 | 101 | 102 | 7,472 | 7,472 | 1 |
| 60–120 | 101 | 101 | 7,212 | 7,212 | 1 |
| 120–180 | 94 | 91 | 7,212 | 7,212 | 4 |
| 180–240 | 101 | 102 | 6,960 | 6,960 | 0 |
| 240–284 | 72 | 71 | 6,960 | 6,960 | 2 |

At cycles 610 and 611, another pair of captures for each size showed the previews moving. Over roughly half a second, 5,637 of 7,474 selected preview pixels changed by more than 40 channel levels in Medium and 1,967 of 2,655 in Small.

### Resizing while music plays

In a separate 720p, 64 MiB guest, a filtered eight-game wall showed the third game selected while a six-minute FLAC played. The right-stick resize hint disappeared during playback. The View options menu showed Medium, then Small after selecting Cover size. The first run lost both the guest HTTP connection and the emulator monitor after the Small screenshot. The cause is unresolved. After restarting that guest, the saved preference read Small. The repeat completed the menu change and returned focus to the grid while the audio clock advanced from 6.657 to 13.399 seconds at normal speed. This tested the menu fallback during music. On the unrestricted physical follow-up, a 650 ms right-stick tilt kept the filtered wall at Medium while a FLAC played at normal speed. Selecting Cover size in the side menu changed the saved size to Small. The track clock advanced from 4.776 through 7.973 to 13.558 seconds. This establishes that the stick did not resize the wall or interrupt audio. This input produced no observed seek jump.

The standalone reproduction script also passed three complete preview-to-page cycles on this guest with 966 entries, visiting offsets 196, 503 and 900.

## Repeating the preview and page-transition test

Choose a wall size in View options and identify a game ID with a working preview. Run the script against that profile, then repeat with the other size. The test opens All games, dwells on the preview, visits the requested library offsets, navigates with four directional inputs and returns Home each cycle. It records free memory and dashboard uptime as JSON lines and stops on the first failed request or unexpected window. Review HDMI or framebuffer samples separately to confirm preview movement.

```sh
python soak_cover_sizes.py http://XBOX:8080/jsonrpc --preview-game GAME_ID --cycles 30 --offsets 196 503 1031 1754 2780
```

Set `KODI_HTTP_USER` and `KODI_HTTP_PASSWORD` in the environment if the local server requires HTTP authentication. Select smaller offsets for a shorter library.

See [Games wall save-state coverage](../../GAME-SAVE-STATES.md) for additional emulators, stock launcher restrictions and physical versus guest results.

## Super Nintendo resume from the wall

Press **A** on a game with compatible states to see **Resume**, **Start normally** and, for multiple states, **Other saves**. The newest state by file modification time is first. **B** returns from the slot list to the first prompt, then cancels. Use **Launch with** to change ROM revision. Games without matching states keep their existing launch flow.

This first adapter targets XPort/Madmab SNES9XBox v6 with the 1.53 core, the tested executable header and size, default save directory, and global auto-load disabled. The lookup validates the gzip checksum and embedded ROM path for each snapshot on selection. Battery saves alone do not trigger the prompt. The per-game auto-load field comes from a byte comparison before and after choosing a slot in the emulator settings. Kodi records its prior value before launch and restores it on return to the updated dashboard. Booting a different dashboard after a power loss can leave that slot active until this build runs again.

Physical 128 MiB Xbox, 2026-12-15, separate QA dashboard, Donkey Kong Country (USA) (Rev 1). A opened the prompt directly on the grouped game. Resume reached slot 2 at the striped tent. Other saves > Slot 1 reached the Cranky's Cabin sign. Both matched their previews and had HDMI audio. On each return, the original per-game settings, global INI, battery save, both snapshots and both pictures compared equal to backups, with no pending recovery file. Start normally reached the opening gramophone sequence. Other builds, cores and titles remain unverified.

## Nintendo 64 save previews

The original Xbox QA build supports **guided resume** for the tested Surreal64 CE B6.0 launcher with its default Saves folder. Select a game with a matching snapshot, choose the latest or **Other saves**, then **Launch game**. Once the game is running, click the right stick, choose **Load State** and select the slot shown by Kodi. **Start normally** skips the guide. **Launch with** retains the emulator chooser.

The stock [Surreal64 CE history reader](https://github.com/RetroSoftwareRepository/Surreal64-CE/blob/76b4d1b0ad320cdbb5c94a70e0953ead7427ac51/B6.0/config.cpp#L803-L825) takes a game name and CRC. The [in-game menu](https://github.com/RetroSoftwareRepository/Surreal64-CE/blob/76b4d1b0ad320cdbb5c94a70e0953ead7427ac51/B6.0/Ingamemenu/SurrealMenu.cpp#L1318) handles loading. Automatic slot selection would require emulator support. No state or EEPROM file is written by Kodi.

Kodi checks the launcher fingerprint, cartridge header, snapshot size, region and both CRC fields. It reads the five numbered snapshots and their BMP previews. This covers the tested uncompressed snapshot layout and raw cartridges or a ROM in the first stored/deflated ZIP entry. Other layouts and custom save folders are outside this test.

Physical 128 MiB Xbox, 2026-12-15. Super Mario 64 with the 1964 / 5.10 configuration. Created two states in empty slots. Both thumbnails appeared, newest first. After separate launches, the right-stick menu loaded each matching scene and displayed the selected slot number. Other games and cores remain unverified.

## Follow-up work from the parity reports

1. Verify sustained TV episode playback at limited 720p. The recorded failure is decoder error -12 after starting an episode from the library. [Video playback results](../gui-parity/RESULTS.md)
2. Add opt-in lookup for missing game footage. Test accepting a proposed clip, cancelling another lookup and reopening both games. [ES-DE comparison](../../ES-DE-PARITY.md#next-two-improvements-ranked-for-controller-browsing)
3. Save named Games filters across restart and library updates. Test one new matching game and one nonmatching game. [ES-DE comparison](../../ES-DE-PARITY.md#next-two-improvements-ranked-for-controller-browsing)
4. Verify cross-console Favourites with a non-default ROM version and core. The acceptance test ends in playable games on the Xbox. [XBMC-Emustation comparison](../../XBMC-EMUSTATION-PARITY.md)

## Small wall resize on the 128 MiB Xbox

The first optimization for the standard 14 × 6 layout preloaded one predicted Small page while Large or Medium is settled. It uses the same local artwork keys and decoder as a visible request. In that build, queuing stopped at eight outstanding jobs or below 8 MiB free. The window releases speculative references on page changes, exit, or under memory pressure. The 64 MiB path and the wider SNES and Nintendo 64 layouts skip this optimization.

On 2026-12-16 the physical Xbox ran the same controller sequence with 987 native games. From Play → Xbox, wait 3.85 seconds on Large, nudge the right stick left, wait 3.2 seconds on Medium and nudge left again. Move right and down. Switch to Medium for 2.4 seconds and then back to Small. Capture HDMI at 720p60.

| Small transition | Original visible fill | With prefetch |
| --- | ---: | --- |
| First page | 82 capture intervals (1.37 s) | Full on first Small frame |
| Second switch | 104 capture intervals (1.73 s) | Full on first Small frame |

These timings start on the first visible Small frame. They exclude controller and display latency. The focused cell played a preview. The other 83 covers had mean grayscale high-frequency contrast of 8.78 before and 8.86 after (mean absolute difference from a 1 px Gaussian blur on each central 64 × 96 crop). This is a capture comparison, not a pixel identity test.

A separate rapid pass with stick nudges 0.57 seconds apart still showed progressive filling. After scrolling seven rows and switching back through Medium for about one second, a different page needed 79 capture intervals (1.32 s) to finish. The rapid resize follow-up below uses that recording as its baseline.

## Rapid scrolling and resizing on 128 MiB

The Xbox panel remembers the Small viewport across size changes, then adjusts it if needed to keep the current game visible. The window retains overlapping rows, looks ahead by two Small rows and back by one, and prepares the projected Medium grid. On Medium, Large requests require at least 15 MiB free. The prefetch queue stops at 14 pending requests (six for Large). Larger resident textures can serve smaller tiles. Small images never supply a larger size.

Repeat on a 128 MiB Xbox with the native Xbox platform selected. Press A, wait 1.6 s after release, then nudge the right stick left twice with 390 ms between release and the second press. After 3.1 s, step down seven rows. Nudge right and then left with 850 ms between release and the next press. Use 165 ms presses. Capture HDMI at 720p60.

| Visible refill after seven rows | Previous build | Updated build |
| --- | ---: | ---: |
| Small to Medium | 48 frames (0.80 s) | All tiles on first Medium frame |
| Medium to Small | 79 frames (1.32 s) | All tiles on first Small frame |
| Return to Large | 39 frames (0.65 s) | 30 frames (0.50 s) |

On 2026-12-16 the selection stayed on Brute Force (99/987). Small showed 83 static covers plus the focused preview. The first rapid jump after entering the library still needed about 0.17 s of refill. Holding Down for 2.8 seconds then resizing 550 ms after release also exposed partially populated Medium frames. Cold entry, sustained holds and Large remain open. Counts exclude command-to-display delay and measure visible loading, not render FPS. Retail 64 MiB skips speculative warming and was not tested in this pass.

## Browsing across four libraries on 128 MiB

On December 16, 2026 we captured a physical 128 MiB Xbox running XODK 0.1.14 in a separate Estuary test installation. A virtual controller repeated the same button sequence in each pair. We decoded the saved HDMI captures at 1280 x 720 and checked their frame timestamps. The intervals below measure visible movement or tile refill after a layout appears. They exclude the time from input to the first visible change. The capture rate does not establish the dashboard frame rate.

| Task | Before | After |
| --- | ---: | ---: |
| Play, first Small grid (84 tiles) | First frame | First frame |
| Play, Small to Medium after scrolling | 400 ms | First frame |
| Play, return to Large | 467 ms | 283 ms |
| Play, List back to Large | 350 ms | First frame |
| Watch, one Filmstrip move | 150 ms | 83 ms |
| Listen, one Filmstrip move | 183 ms | 100 ms |
| Photos, one Filmstrip move | 167 ms | 100 ms |
| Photos, List back to Wall | 200 ms | 100 ms |
| Photos, first grid fill | 400 ms | 500 ms |

For Play, start on item 141 of 987 native Xbox games in Large. Nudge left twice, step down seven rows to item 239, then nudge right, left, right and right. Press Y, move one game to the right, then press Y twice. Count filled tiles against the settled page, allowing the focused cover to switch to autoplay. The Play measurements use a different page and shorter waits than the earlier Brute Force route.

For the other sections, open All videos, Albums or the photo timeline. Step right, resize down and back up, then cycle through Filmstrip and List to Wall. For these captures, count until less than 3.5% of the central picture differs from the settled frame by 18 or more gray levels for four consecutive frames. The 100 ms scroll animation accounts for much of the Filmstrip change. Watch and Listen already resized with no sustained visible refill on these small libraries.

These are individual paired observations. The first Small grid uses the final overlap-first change. The seven-row comparison uses the immediately preceding test build. In that earlier pass the first Small grid took 517 ms to fill. The overlap-first build filled all 84 on its first frame but reached a different row after the taps. Its later resizes are excluded from the seven-row comparison. One attempted repeat launched a game during setup. The console returned to its stable dashboard. No end-to-end latency or repeatability claim follows from the edited comparison.

The game wall prepares nearby sizes and the next return from List or Filmstrip when memory permits. Photo tiles can survive a short view cycle under their own cache key. Full previews keep their original source and the decode sizes are unchanged. The photos test used 41 images. A first entry still needs to scan folders and load thumbnails. Timing on retail 64 MiB hardware, larger media libraries and sustained holds remains open.

### Second pass on the same 128 MiB console

Compared 7104982232 (browse5) with browse8. Each side used one executable across Play, Watch, Listen and Photos, in that order. Both services stayed enabled. The saved HDMI streams had no timestamp gaps over 16.7 ms. Timings below describe the visible UI in a single matched run per build.

| Check | Before | After |
| --- | --- | --- |
| Play, seven Down taps from game 1 in Small | Game 99 | Game 99 |
| Play, final Medium to Large at game 99 | 517 ms visible refill | First frame, including preview slot |
| Watch, third Y tap | Stayed in List | Returned to Wall |
| Listen, Filmstrip move | 100 ms | 100 ms |
| Photos, first timeline fill | 517 ms visible refill | First frame |
| Photos, leaving Home to filled timeline | About 1.4 s | About 1.0 s |
| Photos, resize to Small | 200 ms | 183 ms |
| Photos, List to Wall | First frame | 83 ms |

Start Play in Large, nudge left twice and use seven 165 ms Down presses. Resize right, left, right, right and cycle views with Y, moving right in Filmstrip. In the other three sections start in Medium, move right, nudge left twice (second at the limit), move right, nudge right twice, then Y, Right, Y, Down, Y. All twelve Y transitions completed in the second run. Review animated previews separately from static posters.

The controller sampler keeps one missed navigation tap for up to 450 ms within the same browsing window. It cannot reconstruct a burst of several taps during a stall. On expanded memory the game wall spends spare frames preparing Large and the timeline overlaps tile requests with date loading. No decode dimensions changed. The 41-photo scan still delays entry. First-frame fill here does not mean instant response to the button. Retail 64 MiB operation and larger libraries still need separate tests.

### Photos opening on the 128 MiB Xbox

Compared 16f7d50387 with the photo16 test executable on the same 41-photo library. From Listen, move down to Photos, release for 900 ms, press A, move right twice, go Back, wait 2.4 s and reopen. Move right, switch to Filmstrip, move right, switch to List and then Wall. Camera capture was 720p60.

Measure extra delay by subtracting the median of three Right-to-selection-change times from A-to-filled-grid time in each saved capture. This compensates for the common KVM and recording delay. It estimates the additional wait to open the page, not absolute button latency. For a filled grid, compare the downsampled content region to the settled image, allowing under 1.5% of pixels to differ by at least 18 luma levels.

| Capture | First entry | Reopen |
| --- | ---: | ---: |
| Previous | 1083 ms | 867 ms |
| Updated | 200 ms | 17 ms |

The Xbox checks the unlocked roots and exclusions again at entry. On expanded RAM Home starts one bounded scan when the Photos menu entry is available. Fewer than 128 records qualify for background capture dates. Moving within one Home menu item of Photos requests up to 42 tiles, with a budget for new allocations. The loader still handles missing, stale or incomplete predictions. Home skips its close animation when opening Pictures. Tile keys remain 192 x 192 and the larger views use their prior sources. Verify retail RAM, larger collections and selecting Photos immediately without the hover interval separately.
