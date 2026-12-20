# Games responsiveness benchmarks

Physical tests cover three Games wall sizes on a 6,780-game library with and without the 64 MiB title limit. [Cover sizes and matched landings](tools/games-wall-timing/COVER-SIZES.md)

Physical 128 MiB original Xbox, 720p Estuary, five-column wall with local artwork. Timings run from the LAN command to the visible HDMI result at 30 fps (about 33 ms per frame). [Tested build](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/44)

| Action | Time | Runs |
| --- | ---: | ---: |
| Open All games after launching Kodi | 1,014 ms | 1 |
| Reopen All games from the platform chooser | 370 ms | 5 |
| Move the highlight one tile right | 138 ms | 5 |
| Scroll down one row until covers settle | 256 ms | 5 |
| Filter the mixed wall to Xbox games | 855 ms | 5 |
| Narrow Xbox games to publisher Activision | 704 ms | 5 |
| Confirm Xbox + Action in the on-screen picker | 816 ms | 1 |

Five-run values are medians. Wall timings end when the 14 surrounding covers settle. The first open used existing disk artwork. Filter commands used `Xbox.Games`. The picker trial timed the final **Show games** press.

On the expanded Xbox, the 45-cover Small candidate responded to a trigger in 173 ms and the 15-cover Medium candidate in 177 ms. Covers settled after release in 1,403 ms and 1,217 ms respectively. Each value is the median of ten full-library holds. The 64 MiB title test used ten matched page destinations. [HDMI measurements, raw landings and preview regression](tools/games-wall-timing/COVER-SIZES.md)

In a separate SD test, the item counter settled **120 ms** after trigger release and covers settled in **732 ms** (medians across 14 holds). The 720p suite still needs a stock 64 MiB hardware run. [Trigger results](tools/games-wall-timing/RESULTS.md) · [64 MiB emulator results](tools/gui-parity/RESULTS.md)

## Drawing cost

Measured December 20, 2026 with the XODK 0.1.15-BETA profiler on a physical 128 MiB Xbox at 720p, running OXOS v0.6.11-BETA. Both builds used the same SDK, library and input sequence, with Kodi's debug overlay on. The build before is `597f224ce9`.

| Measurement | Before | After |
| --- | ---: | ---: |
| CPU use on Home, at rest (Kodi's meter) | 81% | 24% |
| CPU use on the Games wall, at rest | 82% | 24% |
| CPU use during a 544-line AVI movie | 40% | 29% |
| Sampled drawing work per Home frame | 7.0 ms | 2.5 ms |
| Text's share of that work | 3.5 ms | 0.6 ms |
| Moving frames over 16.7 ms, Home navigation (20 presses) | 157 | 46 |
| Moving frames over 16.7 ms, Games wall scroll (32 presses) | 73 | 25 |

Frame counts are from one capture of each build and include the profiler's own pause of about 80 ms once every 60 frames. They exclude frames that follow a skipped redraw.

- **Text and images use vertex arrays.** `glBegin`/`glEnd` costs the Xbox about 3 microseconds a vertex.
- **Unchanged frames are skipped.** Kodi's desktop builds already do this. With the debug overlay off, Home at rest draws no frames until something changes. A window that draws outside its controls must set `m_renderRegion` after `CGUIWindow::Process`, or its frames are skipped too.

**Remaining costs:** the first visit to a Home section reads artwork and library databases from disk. One cover took 253 ms to read. Home's artwork also takes 16 MiB of uncompressed textures.
