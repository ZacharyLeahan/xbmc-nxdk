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
