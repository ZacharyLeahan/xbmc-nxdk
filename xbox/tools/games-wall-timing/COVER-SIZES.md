# Games wall cover sizes

These measurements cover the Xbox candidate builds in [PR #64](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/64).

The Games wall fits 9 × 5 covers in Small, 5 × 3 in Medium and 4 × 2 in Large. Medium is the default for an existing profile without a saved size. On the physical Xbox, a held right-stick tilt advanced one size at a time. All three sizes kept *007 World is Not Enough* selected at position 3 in a 17-game filter. A separate 64 MiB xemu fixture kept *007: From Russia with Love* at position 3 of 8. The View options button cycled through all three sizes in the guest.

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

## Follow-up work from the parity reports

1. Verify sustained TV episode playback at limited 720p. The recorded failure is decoder error -12 after starting an episode from the library. [Video playback results](../gui-parity/RESULTS.md)
2. Add opt-in lookup for missing game footage. Test accepting a proposed clip, cancelling another lookup and reopening both games. [ES-DE comparison](../../ES-DE-PARITY.md#next-two-improvements-ranked-for-controller-browsing)
3. Save named Games filters across restart and library updates. Test one new matching game and one nonmatching game. [ES-DE comparison](../../ES-DE-PARITY.md#next-two-improvements-ranked-for-controller-browsing)
4. Verify cross-console Favourites with a non-default ROM version and core. The acceptance test ends in playable games on the Xbox. [XBMC-Emustation comparison](../../XBMC-EMUSTATION-PARITY.md)
