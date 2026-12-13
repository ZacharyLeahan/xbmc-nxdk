# Original Xbox parity measurements

The [roadmap comparison](../../KODI4XBOX-PARITY.md) summarizes coverage and open work. These runs identify the SDK, hardware or guest, and measurement method for each result.

### Remote browser control

Cellular Safari rendered Chorus2 from the 128 MiB Xbox. A separate tailnet client verified movie playback, pause and resume. The existing GUI timings below measure local rendering. [Test conditions and open checks](../../OMEGA-PARITY.md#chorus2-over-tailscale)

### Physical idle refresh and NXDK memory

On a 128 MiB original Xbox, patched NXDK and XODK each launched SD Estuary with the same isolated video source and playlist. With the controller idle, Cam Link showed kernel version 5838.1, three category tiles, one media source and one playlist on each build. The times below are single observations from job completion to the GUI reading the result. HDMI confirmed the visible outcome independently.

| GUI result | Patched NXDK | XODK |
| --- | ---: | ---: |
| OS label | 21 ms | 88 ms |
| Categories | 2 ms | 145 ms |
| Media sources | 78 ms | 169 ms |
| Playlists | 6 ms | 302 ms |

For issue #34, the patched NXDK build completed 50 File Manager → Add source → Cancel cycles and 50 Settings → Home cycles in each environment. All ten final returns on each route reported the same available memory. Figures are medians of the first and last ten returns, in KiB.

| Return screen | 64 MiB xemu, first → last | 128 MiB Xbox, first → last |
| --- | ---: | ---: |
| File Manager | 21,916 → 22,172 | 84,228 → 84,420 |
| Home after Settings | 18,908 → 18,908 | 81,012 → 81,012 |

Each CSV includes the active window, modal dialog and free memory at all three checkpoints. The results apply to the port’s patched NXDK build on these routes. Attribution to an individual patch requires a controlled comparison. [xemu samples](xemu.csv) · [Physical Xbox samples](retail.csv)

### Repeated window transitions

The XODK test sampled available physical memory after each action on the same screen. The guest ran at 720×480 with four games. The retail Xbox ran at 1280×720 with a mixed-platform library. Each Games cycle opened the wall from Home, moved down and returned Home. The Games readings below were taken on the wall after the move.

| Route | 64 MiB xemu, final ten cycles | 128 MiB Xbox, final ten cycles |
| --- | ---: | ---: |
| Cancel Add source and settle on File manager | 12,072 KiB | 52,748 KiB |
| Return from Settings and settle on Home | 10,020 KiB | 49,672–49,676 KiB |
| Open Games and move down | 7,268 KiB | 37,052–41,160 KiB |

The original retail Games run ended at 25,836 KiB free. With the bounded collection cache, cycle 50 ended at 39,100 KiB. The median internal list update after the first open fell from 2,385 to 316 ms. On expanded-memory consoles, Omega can reuse one collection across Home while more than 24 MiB is available. The two-minute age limit and source checks still apply. The 64 MiB console path releases the collection on leaving Games. Available memory still varied on the retail wall. A longer run is needed to establish its steady-state range. [Games wall presentation timings](../../OMEGA-PARITY.md#games-and-estuary)

### Artwork across two passes

The XODK Games wall visited eight fixed positions, paused for four seconds at each, returned Home and repeated the route. The physical Xbox browsed the mixed library at 720p. The 64 MiB guest used the shipping Games skin at 720×480 and indexed 966 titles from a fixture with distinct covers. Values below are available physical memory in KiB, sampled on the same screens.

| Target | Last wall stop, pass 1 → pass 2 | Home, pass 1 → pass 2 | Lowest sampled on wall |
| --- | ---: | ---: | ---: |
| 128 MiB Xbox, mixed-platform library | 36,844 → 39,740 | 41,796 → 43,324 | 33,824 |
| 64 MiB xemu, 966 titles | 5,832 → 6,204 | 8,392 → 9,272 | 3,792 |

Both completed the second pass. Three early retail stops had less free memory on the repeat. The last stop and Home recovered on both systems. This bounds the observation to two passes. An earlier guest run paired the binary with an older movie-style wall skin and returned to the dashboard before the third sampled wall position. An experimental early cleanup of unused textures also failed with that skin. The successful run used the shipping skin and the existing production memory policy.

### Ten-pass artwork and Home control

Two stock 64 MiB xemu guests used copies of the same disk and the same 480-line diagnostic build. The browsing guest visited eight wall positions in the 966-title library and returned Home ten times. The control stayed Home for the same 90 sampling intervals. The diagnostic summed backed texture storage from the current XODK OpenGL context.

| Screen | Samples | Lowest available RAM | Peak resident GL texture bytes |
| --- | ---: | ---: | ---: |
| Games wall | 80 | 3,576 KiB | 9,806,336 |
| Home after browsing | 10 | 9,080 KiB | 8,249,856 |
| Home idle throughout | 90 | 13,572 KiB | 6,119,680 |

All ten returns Home had the same resident texture size. At each of the two lowest wall samples, texture storage reached its measured peak. The Games wall now skips offscreen cover preloading on 64 MiB machines. The 128 MiB build keeps the skin setting. At eight fixed stops over ten passes, peak resident texture storage fell from 9,806,336 to 9,150,976 bytes. In a separate trigger run, the lowest available RAM rose from 2,444 to 4,112 KiB. Across the 30 of 70 release pairs with the same final cover count (16 or 20), median time until the visible cover set settled fell from 855 to 541 ms. Trigger travel and the final page varied on the other pairs. At the same settled position in the 966-entry fixture, the two 720×480 framebuffer captures matched pixel for pixel across the covers and labels. The 447 differing pixels were confined to the top three scanlines. These are 480-line xemu measurements. [Container policy](../../port/xbmc/guilib/GUIBaseContainer.cpp)

An earlier stock-memory run measured 268 KiB less available RAM between the first and tenth returns Home. The C heap grew by 256 KiB, including 221 KiB free inside the allocator. GPU usage stayed constant at the Home checkpoints. The idle control had the same available RAM at both endpoints. [Heap and GPU counters](games-memory-attribution.csv) · [Earlier ten-pass route samples](games-memory-xemu-64m.csv)

### Movie transitions and LAN playback

The controller-equivalent Stop action returned to Estuary between two distinct local AVI extracts. Ten A → B → A cycles completed in each menu mode. Fullscreen framebuffer samples matched the corresponding source pictures in SD (59 samples) and 720p (60 samples). An additional stock 64 MiB guest completed the SD sequence. These runs exercise emulator teardown and startup. Physical back-to-back playback passed in SD. On a 128 MiB Xbox at 720p, one A → B → A cycle entered fullscreen video three times and returned to Estuary Home after each Stop. MCP returned a 1280 × 720 image during each playback and over authenticated ngrok on the Games wall. The ten-cycle 720p result above is from xemu.

Repeated Stop exposed an XODK runtime issue. The heap can combine adjacent mappings and later release a range crossing several kernel reservations. The affected runtime reported success after releasing only the first. In paired 30-stop diagnostic runs, free RAM went from 77,776 to 62,672 KiB with the original release behavior and from 77,968 to 79,536 KiB when the full range was released. Omega applies its workaround only to the matching XODK runtime source. The file in v0.1.13 matches v0.1.11. The emulator tests used v0.1.11. A standalone check also reproduced the failure on the unmodified SDK and passed with the workaround. Build it with `make -f xbox/xodk/Makefile CHECK=memory`, then repeat with `USE_PORT_FIX=yes`. Both use the matching `XODK_SOURCE` tree. [Regression check](../../xodk/check-memory-mapping.cpp). [Port workaround](../../port/xbmc/platform/xbox/XodkMemoryMapping.cpp) · [Koos and XODK contributors’ runtime source](https://github.com/kooscode/xodk/blob/v0.1.13/src/runtime/c/memory_mapping.cpp)

The HTTP test used a PC-hosted, 1,087,476,578-byte AVI on a 64 MiB guest. Forward seek requested 734.658 s and drew 734.692 s. Backward seek requested 428.551 s and drew 428.553 s. Stop saved 498.976 s in the video database and Resume drew 498.999 s. A separate 35-second HTTP file reached natural EOF and returned to Home. The port uses a seekable VFS reader with a known content length and HTTP byte ranges. [Player entry point](../../port/xbmc/cores/NXDKPlayer.cpp)

On December 11 a physical 128 MiB Xbox streamed a generated seven-minute MPEG-4 Part 2/MP3 AVI over HTTP byte ranges. A timecode burned into the source distinguished actual displayed frames from the seek bar. The HDMI recording showed 0:04.667 before seeking, 4:39.625 after seeking forward and 3:03.958 after seeking back. Stop returned to Estuary. The test profile retained a 202.866 s bookmark through an application restart. Resume drew the 202.875 s frame. A subsequent boot opened Watch, selected the same stream from the movie wall and offered **Resume from 00:03:36**. The capture showed 3:38.833 during playback. The wall entry was seeded in an isolated test library. The HDMI audio contained the fixture’s 330 Hz tone during playback.

During a separate hardware run, the source closed the connection during the synthetic movie and returned HTTP 503 for 22 seconds. The decoder logged an I/O error, playback stopped, the Watch screen remained responsive and the movie retained a play count of zero. Restoring the source made the same stream playable again with picture and 330 Hz HDMI audio.

The initial HTTP-enabled build streamed the full 1:42:02 feature in 64 MiB xemu and returned to Estuary at natural EOF. It decoded 146,782 frames, matching a host FFmpeg decode, presented 146,666 and logged four audio underruns. The final branch build separately opened a 35-second AVI through a local `.strm` file, presented all 842 frames, logged zero audio underruns and returned to Home. A separate [hardware MPEG-2 test](../xodk-hardware/RESULTS.md#mpeg-program-stream-input) covered streaming, seeking and natural EOF.

#### 64 MiB xemu overnight run, December 12-13, 2026

Omega played the 1,087,476,578-byte feature over HTTP from the PC host in xemu 0.8.140. At natural EOF the player reported 6,122.187 seconds, 146,782 frames decoded and presented, zero late pictures, zero picture-buffer drops and zero audio underruns. All 26 decoder checkpoints bracketing minutes 39-41 retained a zero underrun count. Kodi returned to Home. The video database went from no row for the feature to a play count of one. A local soundtrack then played. These are player and database observations from the emulator. HDMI cadence and audible output require a physical capture.

The isolated guest used the XODK executable with SHA-256 `22d9b417226f030bfb691cc28d811927ca6ff951a63562c24d9ad176e27098ba`. Over 502 dashboard samples, the movie clock advanced 6,061.83 seconds in 6,061.31 seconds on the host. The full-feature application log had SHA-256 `3057e56c6c7f4ebbeab0d4804ef71e5ebf8d8d305470443a8778c84f79b28b9a`.

Two fresh 64 MiB boots ran the same short AVI and two-track MP3 album. One read the AVI from guest disk and one used HTTP byte ranges on the host. Kodi's skin timers opened the movie, stopped it, played the album and stopped it during track two. A counted cycle required an advancing movie clock, a Stop callback, all 793,800 PCM frames from track one, positive PCM output for track two and another Stop callback. The AVI had SHA-256 `30113e09d4fb0235015877ccfb8395ebdacd26a4c60df1b7d5af6d4b3323e348`.

| Short AVI source | Consecutive complete cycles | State at the measurement cutoff |
| --- | ---: | --- |
| Guest disk | 38 | Cycle 39 had started |
| HTTP from PC | 38 | Cycle 39 had started |

After the full feature and a local soundtrack, opening a different 3,703,212,188-byte local AVI failed. Kodi logged 4,748 KiB available at movie open. FFmpeg opened both streams, then the player reported `Couldn't create audio thread` and returned to Home. On three fresh starts the same file's playback clock advanced and Stop returned control. A fresh start followed by the soundtrack alone also succeeded. In a separate trial after a short HTTP movie and two MP3 tracks, the boot dashboard reappeared before advancing local playback could be confirmed. That trial did not capture an audio-thread error. The failure after the full feature and the title exit therefore have separate evidence.

Fresh xemu boots then replayed the same large file after controlled preconditions. For the HTTP precondition, Kodi played the feature for eight more seconds after clock verification and stopped it. For the album, Kodi advanced from the first MP3 into the second track and stopped. A verified large-file start required clock progress, a successful Stop and a retained decoder progress log. The guest memory API supplied the pre-open free-memory figures.

| Installed RAM and title setting | Preceding playback | Large local movie outcome | Free before open |
| --- | --- | --- | ---: |
| 64 MiB, title limited | HTTP movie and album | Both boots logged decoder thread creation failure and returned to the boot dashboard | 5,580 and 5,584 KiB |
| 128 MiB, title unrestricted | HTTP movie and album | Both boots played and stopped | 51,636 and 51,768 KiB |
| 64 MiB, title limited | HTTP movie only | One played and stopped, one logged decoder thread creation failure and returned to the boot dashboard, one lost the control connection with the final guest state unconfirmed | 5,720 / 5,656 / 5,592 KiB respectively |
| 64 MiB, title limited | Album only | All three played and stopped | 8,408-8,536 KiB |
| 64 MiB, title limited | Fresh Home | Played and stopped | 8,488 KiB |

On each confirmed decoder-thread failure Kodi emitted its playback-start callback, then logged `cannot start decoder: thread constructor failed: Unknown error`. The host independently found the boot dashboard on guest FTP. The failed cold-control setup was retried from a new guest before counting its result. The unrestricted executable had SHA-256 `18e83f5a6b4accb2eb42e290c2e9bb84bffdf8a761fdd4e25d01bef71d16f98f`. Its only difference from the limited executable was the title memory flag.

The final four boots crossed installed RAM with that flag, using the same short HTTP movie, album and large local movie in each case. The guest reported the configured installed RAM in all four runs. With 128 MiB installed and the title limited, one boot failed to create the decoder thread and returned to the boot dashboard at 5,512 KiB free. The second played and stopped at 5,836 KiB free. With 64 MiB installed and the title unrestricted, both boots played and stopped at 5,708 and 6,152 KiB free. This reproduces the failure on a guest configured like the title-limited 128 MiB console. These sample sizes and overlapping memory readings do not establish a fixed failure threshold. A matched physical run with both title settings remains open.

#### Large AVI after movie and album playback

The failing local file is a 3,703,212,188-byte OpenDML AVI with 720 × 302 MPEG-4 video and stereo MP3. The baseline logs above isolate two failures after FFmpeg opened both streams, one creating the SDL audio thread and another creating Kodi’s decoder worker. An additional baseline run passed on a fresh 64 MiB guest. Free memory before opening the file varied across boots.

The Xbox FFmpeg demuxer now retains every indexed video keyframe, periodic packet positions and the bounds of each index chunk. It can reconstruct dense indexes for non-interleaved playback and seeks that require arbitrary packets. The player enables compaction under a 64 MiB title budget or for a file over 2 GiB. The worker startup event is armed after thread construction succeeds so cleanup can return if construction throws. [Video index change](../../xodk/player/avi-video-index.patch) · [Player](../../port/xbmc/cores/XboxMP4.cpp) · [Worker startup](../../port/xbmc/threads/Thread.cpp)

Each counted Xbox run played the HTTP movie, stopped it, played into track two of a local MP3 album, stopped it, then opened the large local file. Acceptance required an advancing movie clock, decoded frames and an explicit Stop returning to Home.

| Target and title budget | Large movie open | Observed playback and Stop |
| --- | --- | --- |
| 64 MiB xemu, limited | 3,612 KiB free at player entry | 121 frames decoded, 118 presented and zero reported audio underruns at the five-second checkpoint. Stop returned to Home. |
| 128 MiB physical Xbox, limited, 720 × 480 | 5,092 KiB free at player entry, 26,442 video index entries | At the ten-second checkpoint, 242 frames decoded, 238 presented and zero reported audio underruns. Stop returned to Home. |
| Same physical Xbox, unrestricted, 1280 × 720 | 37,404 KiB free at player entry, 26,442 video index entries | At the ten-second checkpoint, 245 frames decoded, 238 presented and zero reported audio underruns. Stop returned to Home. |
| Same physical Xbox, limited, 1280 × 720 | Test install returned to the boot dashboard during startup, before a movie was selected | Original build. The last diagnostic line reported network-service startup. See the revised build below. |

The revised XODK build requests no depth or stencil buffer and a 512 KiB vertex staging buffer on the limited 720p path. On December 13 it reached Estuary Home twice on the physical 128 MiB Xbox with the 64 MiB title flag set. The GUI log recorded 1280 × 720 at 60 Hz. One Home reading showed 9,032 KiB available. Both remote services reported ready. A direct open of the large AVI decoded 122 frames and presented 118 with zero reported underruns at five seconds. Stop returned to Home. This run did not repeat the preceding HTTP movie and album sequence. Tested XBE SHA-256 `2956887155ca4713f32db54bac15b804afa79a5a43f70f66e2a935425b76de85`.

A separate limited-HD TV-library playback returned to the stable dashboard after the last sample at 25 seconds. A second attempt returned to the episode list and logged decoder error -12 after the ten-second sample. Sustained playback from the episode list remains open.

The limited 480-line hardware XBE had SHA-256 `ffe487beebe0694a920193dae5027563eb0ab585648da38045bdbdef5232f168`. The unrestricted HD XBE had SHA-256 `95a4d532f16efe020b1d4655034b18facbc1c362bab7d542d8acc172ef9fed6f`. Tailscale and ngrok remained enabled. These were short playback checks on a 128 MiB console. Stock 64 MiB physical hardware and a full viewing of this particular file remain open.

The host test compared dense and compact demuxing at seven forward/backward seek positions, checking both streams’ packet offsets, timestamps and sizes. On the generated fixture the video index fell from 288 to 43 entries and the audio index from 501 to 36. On the 1,087,476,578-byte feature the counts fell from 146,782 to 10,297 and from 234,365 to 14,653 respectively. Audio-directed and arbitrary-frame video seeks each restored both dense indexes in each file. [Test and reproduction commands](../../xodk/player/README.md#checking-avi-seek-accuracy)

#### Mixed workload on the compact-index player

A fresh title-limited 64 MiB xemu guest alternates the 6,780-game wall, page and selection changes with artwork and previews enabled, an HTTP movie, two local album tracks, and the 3.7 GB local AVI. Each cycle requires successful player transitions and returns to Home. The eight-hour acceptance clock starts before the first wall visit. Both runs failed the eight-hour target. Elapsed time and free RAM below come from Home checkpoints after fully completed cycles.

| Run | Uninterrupted cycles | Elapsed at last completed cycle | Free RAM at Home | First failed step |
| --- | ---: | ---: | ---: | --- |
| Original | 16 | 17 min 04 s | 2,848 to 2,900 KiB | Cycle 17, Games wall. Input.Select timed out after 15 s. |
| Fresh retry | 86 | 1 h 29 min 48 s | 2,468 to 3,020 KiB | Cycle 87, Games wall. A directional input in the Down/Up loop timed out after 15 s. The traceback does not identify which direction. |

The retry allowed 60 seconds for Select. All 174 measured Select calls returned within 1.44 seconds. The final Kodi log recorded the Games view opening in 1,415 ms with 2,972 KiB free, then menu sounds. FTP responded and the harness retrieved the log before shutting down xemu in both runs. The underlying cause of the missed input response remains open. The next diagnostic should timestamp each individual direction and check GUI responsiveness at the timeout before closing the guest.

#### Physical Xbox overnight run, December 11–12, 2026

The 128 MiB Xbox streamed the 1,087,476,578-byte feature over the LAN. Kodi reported fullscreen playback through 1:42:01.386, then returned to the dashboard and opened the short synthetic movie. No Stop was scheduled during the feature. The largest interval between successful feature samples was 9.34 seconds. The first 118-second HDMI sample contained audio and 12 distinct frames sampled ten seconds apart. The recovered player log confirms natural EOF at 6,122.187 s, with 146,782 decoded frames, 146,735 presented frames, 47 late pictures, zero buffer drops and 12 audio underruns. Kodi marked the feature watched. The sparse HDMI samples do not measure frame pacing.

**Eight-hour retail stability target failed.** Each subsequent cycle played the short movie, sought to 54%, stopped, played two LAN tracks while browsing, then played local music and skipped a track. The LAN server recorded 22 short-movie seeks and 21 requests for each of the two LAN tracks at their initial audio offsets. The third hourly HDMI capture contained movie audio and both album tones. Median free RAM at Home was 57,472 KiB for the first ten samples and 57,476 KiB for the last ten.

The last successful poll arrived at 23:59:59, after 2 h 21 min 19 s of monitoring. The movie clock subsequently froze at 3:55.667, near the scheduled Stop. Six HDMI samples a second apart showed the identical timecode. Kodi HTTP and FTP timed out, and the controller reset sequence did not return the machine to Redux. The capture establishes the symptom and where it happened in the route. After restarting to Redux, the recovered log showed the final seek landing at 226.833 s. The decoder thread terminated at 00:00:02.248 and Kodi began saving file state four milliseconds later. The offline copy of the video database passed SQLite integrity_check and contained a 235.760 s bookmark for the stream. The usual movie-close and playback-stopped messages were absent. These observations narrow the investigation to Stop teardown after the decoder exits. The specific blocking operation remains unknown.

A separate 128 MiB xemu guest ran the short-movie and album sequence with the same XBE and fixtures. Its last usable application log, at 4 h 10 min elapsed, contained 136 movie seeks, 407 player closes and 270 full-length MP3 decodes. The log contained no movie decoder error or playback-clock stall. This comparison skipped the long feature and used a separate guest profile. It did not reproduce the retail freeze.

#### Stop timing on the physical Xbox

On December 12 an instrumented build ran an accelerated movie, seek, Stop and album sequence for one hour. All 142 movie seeks reached Stop and completed teardown. Between the bookmark callback returning and the source closing, audio-stream destruction took a median 54 ms and a maximum 65 ms. Renderer release took at most 1 ms on those successful stops. The diagnostic did not reproduce the original freeze or identify the operation that hung.

The subsequent candidate removes the whole-GPU wait before deleting the AVI player's planar textures. XODK v0.1.11 already retires each texture allocation after the fence for its last draw. The candidate preserves bookmark saving, audio teardown and renderer locking. Its XBE SHA-256 is `698fc9a4a7f9d0c10293ddd63522f90259e37570f1c08988eeb5fa76474827f6`.

The operator ended the candidate run on December 12. After the feature, both short movies reached the requested seek, closed and returned Home. Both cycles completed the two LAN tracks, local track skip and local Stop. At the two short-movie closes Kodi reported 66,384 KiB free each time. These two cycles leave the original cycle-22 failure unresolved. The console exited to Redux and the isolated test skin was restored.

On a separate short hardware check, the player released its RGBA staging vector on file close. The former clear operation retained the allocation until player destruction or reallocation. A synthetic 352 × 288 MPEG-1 clip used a 405,504-byte frame, decoded 195 frames and stopped. A local MP3 then opened, decoded 351,232 PCM frames and stopped. These are application buffer bytes. Whole-system RAM savings and any relationship to Games preview memory remain unmeasured.

**Bounded 720p transition test, December 12.** The retail XODK build ran the 1280 × 720, 60 Hz dashboard. The route opened a LAN AVI, a local MPEG-1 clip, then the LAN AVI again, ten times. Each start was 12 seconds apart. Every AVI sought to 226.822 seconds and displayed the frame at 226.833 seconds. All 30 starts logged player close followed by Home initialization. Available RAM at the final three closes was 66,140 KiB. The synthetic files used SD video frames. This test covers transitions on the 720p dashboard.

**Movie to music, December 12.** In a separate ten-minute run on the same 128 MiB Xbox, each of 26 cycles opened the LAN AVI, sought to 226.822 seconds, displayed the frame at 226.833 seconds, stopped and returned Home. Each then opened a two-track MP3 album, entered Games, skipped to the second track, stopped and returned Home. All eight checkpoints occurred in order in 26/26 cycles. Thirteen albums used LAN URLs and thirteen used local files. Available RAM at the last movie close was 66,140 KiB. The earlier cycle-22 freeze followed playback of the entire 102-minute feature. This short sequence did not include that lead-in.

The full HTTP run logged about 148 minutes of player elapsed time for 102 minutes of media. Natural EOF and the decoder totals establish completion; retail real-time pacing remains open. The memory-release regression now has matched stock and patched results from a physical 128 MiB Xbox. [Physical hardware measurements](../xodk-hardware/RESULTS.md) [XODK contribution queue](../../XODK-UPSTREAM-CANDIDATES.md) · [Separate NXDK runtime investigations](../../NXDK-UPSTREAM-CANDIDATES.md)

### LAN feature pacing on the physical Xbox

On December 12 the 128 MiB Xbox streamed the 1:42:02 HTTP feature. An independent PC sampled the dashboard through its ordinary JSON-RPC endpoint. Between movie times 0:19.098 and 1:41:56.005, the player advanced 6,096.907 seconds in 6,107.350 seconds on the host clock. The 508 samples showed 55,128–56,788 KiB available. Kodi then entered the post-feature Stop and album route.

At movie time 1:24:37, the HDMI capture produced 1,081 samples over 18 seconds at 60 Hz. After downscaling to 256×144, 432 samples changed luminance from the preceding frame, equivalent to 24 changes per second. HDMI audio measured −39.1 and −40.0 dBFS RMS on the two channels. This is a cadence measurement for the sampled passage. Complete frame-by-frame capture and matched Redux playback remain open.

Kodi recorded the feature as watched and logged its natural playback-end callback. It decoded 146,782 pictures, presented 146,731 and reported 13 audio underruns. Its last decoder checkpoint showed 6,122,187 ms of media in 6,132,624 ms elapsed. Real-time playback for this file still has dropped-picture and underrun counts.

After natural EOF the production player completed **24/24** 110-second cycles. Every short LAN AVI sought to 226,822 ms, drew its first picture at 226,833 ms, stopped and returned Home. Every cycle then opened both LAN MP3s and both local MP3s, with two visits to Games. Cycle 22 had previously frozen at Stop. Its repeat HDMI recording contained the LAN album’s 440 then 880 Hz tones, a pause between albums, then 440 and 880 Hz for the local album. Cycle 24 completed the same route and Kodi quit to Redux. This covers the original failure point after a full feature. The eight-hour endurance case remains unverified.

The later WMA and scanline-JPEG build passed a separate three-cycle regression on the same Xbox. Each cycle sought and stopped a LAN movie, played both LAN MP3 tracks while visiting Games, and played and stopped a local WMA. The 24-cycle post-feature run above used the earlier Stop-fix build.

### Event wakes and idle synopsis refresh

The [event probe](../../xodk/check-events.cpp) checks an initial 20 ms timeout and an event signaled before waiting. It then observes a registered waiter before signaling, checks that the thread returns, and checks auto-reset. Both runtimes passed 32/32 blocked-wait trials on each target. The initial timeout measured 20 ms on the physical Xbox for both builds. In 64 MiB xemu it measured 39 ms on NXDK and 21 ms on XODK. The longest observed wake rounded down to 0 ms on each run. The NXDK path uses Kodi’s semaphore-based condition variable. XODK uses the port’s standard-library adapter. These results do not establish the behavior of NXDK’s standard-library condition variable.

In the XODK list view, three selected entries produced nonempty descriptions. Worker completion to UI property update took 5, 21 and 21 ms. The Cam Link recording independently showed the descriptions appearing while the controller was idle (six captured frames per second). One earlier lookup finished after selection had moved and its result was discarded. These timings describe the Games synopsis path. Other background jobs and the original reference binary need separate coverage.

The tracker also contains closed reports on [event waits during startup (#21)](https://github.com/xbmc4xbox/kodi4xbox/issues/21), [pbGL texture-unit reporting (#22)](https://github.com/xbmc4xbox/kodi4xbox/issues/22) and [Home XML load time (#28)](https://github.com/xbmc4xbox/kodi4xbox/issues/28). They remain useful regression cases when comparing the two SDK builds.

For the separate question of how the console feels as a dashboard, see [Omega versus XBMC4Xbox Redux](../../REDUX-PARITY.md). For the desktop movie workflow, see [Omega versus Windows Kodi](../../OMEGA-PARITY.md).

### Idle System Information and Videos

Two cold boots per screen used isolated 64 MiB xemu disks and 720×480 Estuary. For Videos, the fixture temporarily exposed the stock Home entry and supplied a video source and a playlist. System Information opened automatically from Home. The guest received no controller input during observation. The tested window, providers, and Xbox presentation source matched the merged fork at `2e419f97b7`.

| Job and visible result | First run, completion to GUI update | Separate capture run, completion to first observed result pixels |
| --- | ---: | ---: |
| System Information OS label changed from Busy to the kernel version | 41 ms | 357 ms |
| Videos categories showed four tiles | 286 ms | 773 ms |
| Videos media sources showed two tiles | 507 ms | 939 ms |
| Videos playlists showed one playlist | 197 ms | 454 ms (spinner gone by 558 ms) |

The first run logged publication and GUI consumption. The second sampled the displayed buffer after swaps on the same guest clock as the completion log. Its times include cold screen presentation, and capturing frames added overhead. These measurements establish idle refresh for the tested XODK screens. The later retail run below covers these specific screens. The original condition-variable implementation and other windows retain separate acceptance tests. [Original issue #33](https://github.com/xbmc4xbox/kodi4xbox/issues/33)


#### Patched NXDK comparison

An SD diagnostic build of the Omega application at `b14c34a7c1`, with the pinned NXDK and its five compatibility patches, booted Estuary on a 64 MiB xemu guest. The UI comparison used local fixtures and no optional movie FFmpeg libraries. System Information opened automatically, and the Videos test profile exposed the upstream Home entry with a known video source and playlist. No controller input followed entry.

| Idle result | Job completion to control update, separate run | First sample displaying the result after job completion |
| --- | ---: | ---: |
| OS kernel version | 9 ms | Within 132 ms |
| Four Videos categories | 245 ms | Within 1,013 ms |
| Two media sources | 426 ms | Within 1,214 ms |
| One playlist with its loading spinner cleared | 88 ms | Within 413 ms |

The right column uses timestamps from the guest kernel clock and external scanout samples. The preceding sample was about 0.45–0.62 s earlier on these transitions, so the values bound the visible delay. The OS timing used direct entry from Home. An independent delayed-entry run logged the change from Busy and showed the populated screen. A separate capture attempt stayed at Home without opening System Information; it supplied no idle-refresh measurement. Capture overhead and different sampling methods preclude ranking the two SDKs from these runs. The test exercised the port’s patched runtime and condition-variable adapter. Stock NXDK library behavior and the original Nexus binary need separate evidence.


### Comparing Kodi’s semaphore and NXDK’s standard condition variable

One standalone XBE ran both arms consecutively on the same 128 MiB physical Xbox. The first arm used Kodi’s CEvent and semaphore adapter. The second used libc++’s `std::condition_variable` with a mutex, a signaled predicate and auto-reset. The producer waited until the consumer had registered and released the mutex before signaling. Each arm wrote its own result to disk before returning to the dashboard. [Probe source](../../xodk/check-events.cpp)

| Backend | Initial 20 ms timeout | Pre-signaled wait and reset | Blocked wake and reset |
| --- | --- | --- | --- |
| Kodi CEvent, semaphore | 20 ms | Pass | 32/32, maximum measured wake below 1 ms |
| NXDK libc++, standard condition variable | 20 ms | Pass | 32/32, maximum measured wake below 1 ms |

The comparison used NXDK `848bc0e9` with the port’s existing runtime and clock overlays. The standard arm directly exercised the SDK condition variable. This single-waiter test leaves multi-waiter contention, background job latency and GUI invalidation open under [Kodi4Xbox #33](https://github.com/xbmc4xbox/kodi4xbox/issues/33). It supplied no failing SDK case to patch.

To repeat with an activated comparison SDK, generate the Omega source tree with `python xbox/prepare.py`. Supply the path it prints as `STAGE`. From an empty build directory, copy `xbox/xodk/check-events.cpp` to `check.cpp` and `xbox/port/xbmc/threads/Event.cpp` to `Event.cpp`. Build with the [probe makefile](nxdk-event-check.mk). Launch the resulting XBE from a writable dashboard application directory. The results are `event-adapter.txt` and `event-standard.txt` in that directory.
