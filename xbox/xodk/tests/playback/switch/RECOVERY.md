# Playback switching and interrupted HTTP in xemu

January 2, 2027. Follow-up to the [overnight matrix](MORNING.md) for [#114](https://github.com/ZacharyLeahan/kodi-omega-xbox/issues/114) and [#117](https://github.com/ZacharyLeahan/kodi-omega-xbox/issues/117). Disposable disks, xemu 0.8.140 with RDRAND, XODK SD debug logging, complete MyVideos131 schema. Reused the overnight ca447e7aba XBE without the title memory limit, SHA-256 `93107d6a7b911a933d8aacc53f5d27921befe1f34e3dd9f8520e920b3f52fb0d`. Kept the 10 s runtime RPC timeout and the original trial.py observation deadlines. All transfers used xemu user networking with host loopback endpoints.

## Switching

Run the existing vmfl sequence on each fresh boot. Play a short HTTP segment, advance through the MP3 album, seek to 50% of the first FLAC, use Next and Previous, let both tracks finish, play a short segment of the existing large local AVI and check idle Home after three seconds. Use audit.py with the event journal and Kodi log.

* 128 MiB, targeted128. Both cycles completed. Minimum sampled free memory was 54,644 KiB. Settled readings were 65,836 and 64,848 KiB. The longest observed runtime call took 2.234 s. No reported video underruns or allocation failures. The previous timeout remains intermittent. Separately, a MyMusic83 connection failed at PRAGMA cache_size=4096 during initial scanning. The scan subsequently exposed both albums. The playback audit does not check SQLite errors.
* 64 MiB, targeted64. Playback completed once with zero reported video underruns, but the audit failed. The Recently Played games directory ran out of memory 19.394 s before the first movie opened. Music scan queries for song and album counts also logged SQL errors. The lowest sampled free memory during the sequence was 2,052 KiB on the first MP3, with 2,520 KiB during the AVI and 2,728 KiB after settling. These samples exclude startup.

The 64 MiB log shows a Home refresh, the allocation error, then the start of paged Games index construction 1.765 s later. Later refreshes did not repeat the error. The [Home row](../../../../port/addons/skin.estuary/xml/Home.xml#L844) asks for 12 items. [ReadDirectory](../../../../port/xbmc/platform/xbox/filesystem/SnesLibrary.cpp#L1439) can use an existing index or fall through to a preview. The log identifies the directory, not the throwing allocation. Compare cold and already indexed boots with memory readings around OpenWallIndex, preview generation and the first Home refresh before changing the player.

## Interrupted HTTP

Each case below ran in order in one 128 MiB guest. Serve the 67,904,866-byte clock AVI over loopback with HTTP byte ranges, 16 KiB writes and 45 ms between writes. Its SHA-256 is `30113e09d4fb0235015877ccfb8395ebdacd26a4c60df1b7d5af6d4b3323e348`. After playback passes one second, arm the interruption for the next write of an active response that has sent at least 128 KiB. Check player state, elapsed time and the per-open decoder counters. Stop, require idle Home and a successful JSONRPC.Ping, then reopen after one second. No guest reboot between cases.

| Case | Observation | Peak reported underruns |
| --- | --- | ---: |
| First response headers delayed 1.5 s | Playback reached 4.864 s | 0 |
| Suspend body for 6 s at byte 714508 | Position reached 3.882 s during the pause and 18.826 s after delivery resumed. The first checkpoint showed 4.128 s of media after 7.699 s of wall time. | 1 |
| Concurrent FTP | Three separate connections each uploaded, read back, compared and deleted a 2 MiB file. HTTP bytes advanced during all three. Playback positions after each transfer were 35.666, 53.693 and 83.858 s. | 2 |
| Close active response at byte 698124 | The client requested exactly `bytes=698124-` after 2.438 s without a new play command. Playback reached 15.509 s. | 0 |
| Fresh open after Stop | Playback reached 4.757 s and controls responded. | 0 |

The AVI index puts the last complete video frame before the pause and drop at approximately 4.46 and 4.33 seconds respectively. Both runs presented frames beyond that boundary. The FTP harness reuses the forwarded RPC port for passive data, so it samples controls between transfers. The artwork lookup for movie 432 logged a MyVideos131 SQL error after the disconnect test. The guest also logged a failed add-on repository read. Neither event establishes the cause of an underrun.

## Comparison with FTP idle

A new 128 MiB guest repeated the delay and pause first. Again there were zero and one reported underruns respectively. For the third open, leave FTP enabled and idle, waiting 34.641, 18.906 and 30.094 s between observations to match the transfer windows. At the same 85.027 s checkpoint the idle run had reached 85.034 s of media with zero underruns. The transfer run had reached 83.261 s with two underruns, first visible near 30 and 45 s. This single pair warrants a repeat with uploads and downloads separated before attributing the difference to a particular operation.

[Player observations](http-recovery.csv) | [Decoder checkpoints](http-checkpoints.csv) | [Local evidence hashes](recovery-hashes.csv)

Keep the playback and memory issues open. These short emulator checks cover control response, recovery and reported decoder progress. Physical LAN behavior, audible continuity, sustained performance and release readiness remain unverified.
