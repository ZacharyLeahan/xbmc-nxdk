# Original Xbox dashboard features

Redux is the reference for controller navigation and launch behavior. Omega served a remote Games search and sorted launch history using the Redux catalog and its own launch records. Earlier hardware tests covered FTP, launch and return to Redux. [Remote MCP results](OMEGA-PARITY.md#public-mcp-from-the-xbox) · [32X launch fix](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/8) · [Emulator tests](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/10) · [Redux reference revision](https://github.com/antonic901/xbmc4xbox-redux/tree/8d587df1f0df297c991e298893198197a4cf5c1e)

✅ Covered · 🟡 Partial · ⛔ Blocked by an observed failure · ⬜ Open · 🔍 Unverified · ➕ Fork addition relative to the reviewed reference. Status applies to the named workflow on this fork. Each row identifies the evidence or the check still needed.

**🟡 Save-aware launch.** In Play, select a native Xbox game with **A** to see saves associated with its title ID. Load the save inside the game. For emulated games, the prompt distinguishes direct restore from steps to follow in the emulator. A matched Redux comparison remains open. [Save and resume coverage](GAME-SAVE-STATES.md)

**🟡 Partial · Repeated Games wall previews.** On Omega’s 966-entry wall, both the cover-only and preview runs returned to Home 30 times in 64 MiB xemu. In cycles 26–30 the preview arm had 772 KiB less free RAM at Home than the cover-only arm. Within the preview run the median fell 128 KiB from cycles 6–10 to cycles 26–30. Texture storage returned to the same Home baseline in both arms. The later preview change released 256 KiB of texture storage on each of ten clip endings in 64 MiB xemu. A 128 MiB physical Xbox completed 16 rapid-scroll cycles. A matched Redux run would be needed for a dashboard comparison. [64 MiB xemu preview results](tools/preview-memory/RESULTS.md)

🔍 **TV episode progress on Omega.** Movie playback evidence does not establish that two episodes retain independent bookmarks and watched flags. The [TV Shows acceptance test](OMEGA-PARITY.md#tv-shows-library) compares with Windows Omega first. A matched Redux run remains open.

Kodi can serve Chorus2 to an authorized phone away from home while Kodi is the running title. Launching another XBE ends that session. [Remote browser evidence](OMEGA-PARITY.md#chorus2-over-tailscale)

## Latest Omega dashboard checks

The agent detected a Halo 2 save and identified the game as the place to load it. That check establishes save presence only. On an SNES title, the controller resumed the newest slot and MCP loaded an explicitly selected older slot. Compare native save visibility across profiles before treating title-level detection as profile isolation.

**Regression to reproduce first.** Earlier wall-only runs remain useful baselines. A later movie → music → SNES session ended in a restart. Repeat that sequence with allocation logging before comparing long-session reliability against Redux.

[December 16 controller counts and agent checks](USER-JOURNEYS.md#measured-on-the-xbox)

## Remaining priorities after the December 12 hardware comparison

| Priority | Open work | What would close it |
| --- | --- | --- |
| 1. LAN movie audio | Both players reached all 11 historical checkpoints and returned Home after Stop. Omega still reported underruns around minutes 39–41. | Use the queue diagnostics on an uninterrupted run and compare against a Redux build containing its newer cache changes. Omega also completed the full feature with zero underruns in a [64 MiB xemu guest](tools/gui-parity/RESULTS.md#64-mib-xemu-overnight-run-december-12-13-2026). A matched physical comparison remains open. A separate large local movie exposed a decoder thread startup failure in the warmed title-limited guest. [Movie evidence](#lan-movie-startup-seeking-and-stop) |
| 2. Large Games libraries | The final build served all 6,780 games with 140 ms median remote page latency, passed both history sorts and six returns Home, and launched a game on the title-limited physical Xbox. | The revised build completed six artwork-heavy forward/backward page and Home cycles. Profile the remaining startup texture allocation and test longer sessions. [Memory evidence](tools/preview-memory/RESULTS.md#full-library-on-the-physical-xbox-under-the-64-mib-title-limit) The overnight guest also verified every ordered entry for both history sorts. [Guest results](tools/preview-memory/RESULTS.md#overnight-games-wall-in-64-mib-xemu) |

The remaining Redux feature gaps and hardware checks are listed in the [dashboard comparison](#december-12-parity-review).

## Matched movie and tagged album on the physical Xbox

Both installed players used the same 128 MiB Xbox, LAN host, HTTP AVI and HDMI capture device. Redux identified itself as XBMC4Xbox 4.0 `80c44fdf-py2`, built August 19, 2026. The Omega test used the December 12 XODK build from the ordinary installation in a separate test profile. These results apply to the installed binaries. The later Redux master cache changes cited below still need a comparison build.

### LAN movie startup, seeking and Stop

The original uninterrupted Omega run reported 13 underruns across 11 decoder checkpoints. To check whether particular passages reproduced them, both dashboards streamed the same 1,087,476,578-byte MPEG-4 Part 2/MP3 AVI. Each sought to 12 seconds before each checkpoint, played for about 50 seconds and stopped after the last passage. Both requested the same byte offsets from an HTTP server supporting HEAD and byte ranges. Stereo HDMI audio was matched to the original soundtrack. This experiment measures repeatability at those positions. An uninterrupted, full-length Redux comparison remains open. [Original full-feature results](tools/gui-parity/RESULTS.md#stop-timing-on-the-physical-xbox)

| Measurement | Installed Redux 4.0 | Omega XODK |
| --- | --- | --- |
| Startup in the 11-seek run | About 15 s | About 1 s |
| Historical checkpoints reached in HDMI audio | 11 of 11 | 11 of 11 |
| First picture after seeking | The retail log provided no first-picture timestamp. | All 11 first pictures were within 2–38 ms of the requested media position. |
| Audio continuity | No comparable underrun counter in the retail log. | One counter increment, first reported at 40:49.8, outside the historical checkpoint neighborhoods. |
| Stop | Returned to Redux Home. | Returned to Omega Home. |

Startup is an estimate from the first HTTP GET to the start of the source timeline at HDMI, using the capture time and source offset of matched audio. In an earlier two-seek trial with the original LAN server, startup was about 3 s on Redux and 1 s on Omega. Redux also displayed a buffering indicator with silent HDMI after the first seek in that trial. It reached the corresponding passage on the 11-seek repeat. The two trials used different HTTP server implementations and slightly different seek targets. They do not establish a general startup ratio or the cause of the buffering.

Around each of the 11 historical checkpoints, the capture analysis checked a ten-second interval for at least 40 ms of near-silent output (both channels below −85 dBFS) while the aligned source exceeded −45 dBFS. Neither dashboard showed a gap meeting that threshold. Shorter gaps, repeated sound and other distortions can escape this check. In the earlier two-seek Omega trial the underrun counter also advanced twice, first reported at 39:57.4. The subsequent instrumented run sought to 38:45 and played through 41:29 on the physical Xbox. All reported underrun counts were zero, and Stop returned to Home. The HDMI capture matched 82 independent one-second soundtrack samples. The ten-second windows around 39:10 and 40:20 contained no qualifying 40 ms gap. The player now logs the preceding sample queue depth, time since the last audio submission and buffered picture count at an underrun. An uninterrupted run is still needed to capture the intermittent event.

### Correcting a movie poster

On the physical Xbox, Omega let a controller user compare thumbnails and replace one incorrect poster without rescanning the folder. The movie wall and the saved artwork assignment both reflected the selection. The same correction workflow still needs a matched Redux test. [Omega movie artwork results](OMEGA-PARITY.md#movie-artwork)

### Tagged album in Music and Listen

Omega also played a 20-track CD-quality FLAC album with the 64 MiB title limit on the physical Xbox. The matched Redux comparison below used MP3. The same FLAC album still needs a Redux run for a direct comparison. [Omega FLAC test](OMEGA-PARITY.md#cd-quality-flac-on-the-physical-xbox)

Both scanners received the same folder in a fresh music database. Its only files were two 18-second stereo MP3s tagged as *North Window* by Signal Trio. The ID3v2.3 track numbers and titles deliberately reversed the alphabetical order of the filenames. Both songs contained the same JPEG cover; the folder contained no separate cover image.

| Physical test | Installed Redux | Omega |
| --- | --- | --- |
| Scan and browse Albums | One album, Signal Trio and two songs in the database. The Albums screen showed the artist and the embedded cover. | One album by Signal Trio, two 18-second tracks and one embedded album cover in the database. Estuary and the phone layout displayed the same cover and artist. |
| Track order | The album showed 01 Westbound, then 02 Eastbound. Selecting Play on the album sent 440 Hz followed by 880 Hz to HDMI, with 18 seconds detected for each. | Both views listed Westbound first. Selecting Play on the Xbox album and tapping Westbound in the phone layout each produced 440 Hz followed by 880 Hz over HDMI. |

The first Omega build imported zero tracks. After restoring the tag reader, the next build read both titles but SQLite rejected the inserts because the music database triggers require DATETIME. The passing XODK build enables that function, uses FFmpeg to read ID3 tags and connects Kodi's embedded music image loader. The phone check used a 390 by 844 Chromium viewport connected to the physical Xbox. It decoded the 256 by 256 cover. On the ordinary installation, selecting the existing music source in Listen and choosing **Scan item to library** imported Kimiko Ishizaka's *Open Goldberg Variations*. The album then appeared in the phone layout. Source folders remain available. [MP3 tag reader](port/xbmc/music/tags/MusicInfoTagLoaderFFmpeg.cpp)

**Missing album covers (Omega, 64 MiB xemu).** Three generated MP3 tones exercised a folder JPEG, embedded ID3 artwork and a missing cover with a MusicBrainz release ID. With online updates enabled, the scan fetched the 10,703-byte front thumbnail for the third album. A fresh test with online updates disabled filled the same gap through **Find album artwork**. An open 390 × 844 browser replaced the missing cover as the manual lookup finished. After a restart with outbound internet blocked, the phone’s Albums endpoint returned all three covers with identical image hashes. Selecting each album in the Xbox list displayed its cover. On the physical 128 MiB Xbox with a 64 MiB title limit, a fresh test profile scanned the same three fixtures. HDMI showed the downloaded cover in Albums, and the phone endpoint served all three images (10,703, 7,457 and 8,589 bytes for downloaded, embedded and folder art respectively). A separate physical Xbox test matched a 2008 US release by album artist, title and year after the album artist tag was corrected. A later lookup received HTTP 503. The four-album first-time setup test used verified release IDs and filled all four covers in one pass. A matched Redux bulk scan remains open. [Four-album hardware result](OMEGA-PARITY.md#first-time-album-artwork) [Album artwork](README.md#album-artwork)


## December 11, 2026 tracker and hardware check

The [Xodi 5.0 tracker](https://github.com/antonic901/xbmc4xbox-redux/issues/224) still lists navigation sounds during music, soundtrack management, FTP replacement, branding and additional visualizations/screensavers. The Redux tracker also includes a [WolfSSL certificate-loading hang](https://github.com/antonic901/xbmc4xbox-redux/issues/258) and [contribution policy](https://github.com/antonic901/xbmc4xbox-redux/issues/255). For Omega, stalled artwork or a stalled catalog fetch is a relevant user-visible symptom. The Redux ticket identifies a specific DLL-loader path, so diagnosing the same cause here requires evidence from Omega.

On the physical Xbox, a PC on the LAN posted the phone dashboard's read-only `Xbox.Games` / `search_index` request to Kodi. The first request in this session took 2,370 ms for the full index. Five subsequent alternating pairs gave the following results, timed through receipt of the entire response body.

| Filter | Title suggestions | JSON bytes | Warm median | Warm range |
| --- | ---: | ---: | ---: | ---: |
| All platforms | 6,780 | 173,582 | 315 ms | 258–372 ms |
| Super Nintendo | 1,102 | 34,249 | 160 ms | 141–198 ms |

Browser parsing, painting and controller-to-screen latency need separate measurements. The first full-index request is a candidate for improving time to the first suggestion.

## December 12 parity review

Redux master at `02649dca39` is 17 commits beyond this report’s earlier reference. Its three open issues cover the Xodi release checklist, a certificate-loading deadlock and a contribution-policy proposal. Xodi branding and contributor policy are specific to Redux. The following gaps affect Omega users. [Changes since the earlier review](https://github.com/antonic901/xbmc4xbox-redux/compare/8d587df1f0df297c991e298893198197a4cf5c1e...02649dca390c97357e39c30926bfb0ba12f7b119) · [Redux issues](https://github.com/antonic901/xbmc4xbox-redux/issues)

| Area | Remaining work |
| --- | --- |
| LAN movies and albums | [The matched movie test](#lan-movie-startup-seeking-and-stop) covers startup, seek and Stop on the installed builds. Continuous-session underrun rates and the newer Redux cache implementation remain unmeasured head-to-head. Redux repaired its disk-backed cache and changed how much of a file it retains. Omega finished the 102-minute feature and 24 subsequent Stop and album cycles. The feature had 13 audio underruns. [Redux cache change](https://github.com/antonic901/xbmc4xbox-redux/commit/8aaad6e1500e55dcede5c37f2b227e2bf6dba828) · [Omega playback results](tools/gui-parity/RESULTS.md#stop-timing-on-the-physical-xbox) |
| Listen | Add soundtrack creation, ripping, renaming and deletion. The matched tagged MP3 album passed on installed Redux and the revised Omega build. [Album comparison](#tagged-album-in-music-and-listen) Classic MilkDrop preset changes passed on physical Omega. Other visualizations, screensavers and legacy binary compatibility remain open. [Redux tag parser](https://github.com/antonic901/xbmc4xbox-redux/commit/b8ecde8dc8045bb25426f6504991ad71efa637b8) · [Omega music results](SCREENSAVERS.md#classic-milkdrop-memory-regression) |
| Games and Home | Per-game region and trainer options and copying saves to controller memory units are missing. Compare cold Home memory, trigger scrolling, filters and previews on matched libraries. Redux capped Home widget images at 256 × 256. Omega’s title-limited wall exhausts memory during list construction, before drawing covers. [Redux image change](https://github.com/antonic901/xbmc4xbox-redux/commit/b79108fcb02bd36b45a2ba2bfad4f07de19fa7f8) · [Omega memory results](tools/preview-memory/RESULTS.md) |
| Console settings and networking | Omega exposes cooling settings in Kodi and through MCP. Equivalent support for Redux’s Insignia DNS option and reporting on a protected drive need verification. Check concurrent HTTPS artwork and catalog requests with certificate verification enabled. [Redux DNS change](https://github.com/antonic901/xbmc4xbox-redux/commit/101a742faf1d8db5b5e432533a5e7cce27a6eaa0) · [Certificate-loading issue](https://github.com/antonic901/xbmc4xbox-redux/issues/258) |

Omega passed the navigation-sound scenario from the Xodi tracker. During an otherwise silent passage, five controller-equivalent navigation commands produced zero clicks in the default idle-only mode and five in Always mode. Local and LAN albums, track advance and live Stereo levels also have hardware evidence. [Music tests](SCREENSAVERS.md#physical-music-visualisation-checks) Listen can now browse the original dashboard’s soundtrack database and play its numbered WMA tracks. The disposable Xbox test disk had one album with a UTF-16 title, a stereo track and a mono track. Creating, renaming, deleting and ripping soundtracks remain open. The physical HDMI test covered all three classic MilkDrop presets, with memory measurements in both guest RAM sizes. The console had no existing WMA tracks, so the populated soundtrack test used a relocated fixture. These features correspond to separate items in the [Xodi release tracker](https://github.com/antonic901/xbmc4xbox-redux/issues/224).

The fresh issue review also found [trainer heap release](https://github.com/antonic901/xbmc4xbox-redux/issues/229), [legacy system labels](https://github.com/antonic901/xbmc4xbox-redux/issues/268), [presence integration](https://github.com/antonic901/xbmc4xbox-redux/issues/267), [SQLite](https://github.com/antonic901/xbmc4xbox-redux/issues/233), [library build cleanup](https://github.com/antonic901/xbmc4xbox-redux/issues/269) and [formatting CI](https://github.com/antonic901/xbmc4xbox-redux/issues/228). The trainer ticket concerns Redux's trainer loader. Omega’s full-library failure occurred before drawing covers. Preview texture retention was measured separately.

## What this fork adds beyond XBMC4Xbox Redux

The [Xodi and Redux add-on comparison](ADDON-PARITY.md#references-and-credits) records ten Python-dependent entries and their versions. Our native tools cover selected tasks such as listening to radio with MilkDrop, editing controller shortcuts and browsing a Jellyfin video library. [Results by workflow](ADDON-PARITY.md#acceptance-matrix) distinguish physical tests from guest checks.

[Physical Games wall measurements](tools/games-wall-timing/RESULTS.md) cover trigger release, visible artwork, delayed previews and the stock-memory xemu check.

| Status | Addition | Reference and evidence |
| --- | --- | --- |
| **➕ Fork addition** | Import installed game metadata and audit its media | Redux’s XBMC4Gamers provider reads per-game XML. Omega checks whether installed artwork and clips decode, tries grouped versions and exports unresolved entries. An equivalent end-to-end Redux audit is 🔍 Unverified. [Redux provider](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/addons/metadata.programs.xbmc4gamers/default.py) · [Hardware audit](ES-DE-PARITY.md#repair-a-gameplay-preview) |
| **➕ Fork addition** | Import an existing Emustation game list | Redux already remembers the emulator selected for a ROM. Its automatic lookup checks four system and extension mappings. Omega additionally reads the executable and ROM pair from Emustation’s generated lists. The importer read lists from multiple systems. Two N64 scans resolved the same cartridges against standalone ROMs, and one sampled cartridge reached its title screen after a restart. [Launch rules and credits](GAMES-ARTWORK.md#importing-an-existing-xbmc-emustation-library) |
| **➕ Fork addition** | Resolve CoinOPS disc markers during indexing | For recognized cores, Omega can follow an empty menu ZIP to the sibling game folder and select a matching disc image or track sheet. One resolved disc reached the PC Engine CD BIOS. This extends the discovery logic in the reviewed Redux ROM launcher. [Redux ROM launcher](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/programs/launchers/ROMLauncher.cpp) · [Omega indexer](tools/index-emulators.py) |

**🟡 Dashboard input recovery.** In xemu, XODK Omega continued answering FTP with both pads removed and recognized each pad on reconnection. The earlier retail exit tests cover FTP-client cleanup. On physical Omega, the last pad re-enumerated during a trigger-scroll test and moved exactly one row on fresh input. Omega also launched from Redux with all four pads absent and navigated on first attachment. A matched Redux test remains open. [Controller evidence](KODI4XBOX-PARITY.md#open-issues-and-the-original-projects-stability-concerns)

| Status | Redux workflow | Where Omega stands | Remaining work |
| --- | --- | --- | --- |
| **🟡 Partial** | Stop one movie and immediately start another | Redux clears the renderer stop flag in `PreInit` so the next movie observes its presentation wait. That fix motivated Omega’s A → B → A test. Ten cycles passed in each of SD and 720p xemu. Earlier physical testing passed in SD. | A matched physical SD run with stock and patched XODK completed 30 stops per build. Both ended at 71,752 KiB free. The separate page-release probe demonstrated the SDK defect and verified the override. Ten 720p A → B → A sequences passed on the physical Xbox with a LAN AVI and a local MPEG-1 clip. The later feature-length run passed 24 subsequent Stop and album cycles, including cycle 22. Eight-hour endurance remains unverified. [Matched hardware results](tools/xodk-hardware/RESULTS.md#repeated-movie-stops) The Redux source change provides no per-stop memory benchmark. [Redux fix](https://github.com/antonic901/xbmc4xbox-redux/commit/152a0df2eef30c6a2e5ccff5cee8b4a6adfe79cb) · [Omega measurements](KODI4XBOX-PARITY.md#movie-transitions-and-lan-playback) |
| **✅ Covered** | Audible feedback while navigating menus | Six controller moves produced six cursor sounds over HDMI on the retail Xbox. | The sound and action bindings come from [upstream Kodi Omega](OMEGA-PARITY.md#menu-navigation). |
| **✅ Covered** | Browse games by cover and launch with the controller | A retail Xbox opened All Games and the platform collections. Trigger scrolling was exercised in each collection. One native Xbox game launched from its cover. | The sweep sampled visible titles in each collection. Original covers, game screenshots and labeled homebrew cards are distinguished in the [artwork guide](GAMES-ARTWORK.md). |
| **✅ Covered** | See the current letter while scrolling alphabetically | Redux Estuary displays the selected item’s sort letter in its header. Omega uses that Kodi value in a badge on the right edge. The retail capture showed a digit followed by A, B and C, and the badge cleared between holds. [Redux skin control](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/addons/skin.estuary/xml/Includes.xml#L1079-L1092) | A matched Redux test of trigger speed and stopping distance remains open. [Omega measurements](OMEGA-PARITY.md#games-and-estuary) |
| **🟡 Partial** | Recent games, information and filters | On the physical Xbox, Omega showed all 12 recently played tiles on the first Home frame. A matched Redux startup recording remains open. [Omega timing](OMEGA-PARITY.md#startup) Games supports title, genre, publisher, developer, year, platform and launch-method filters, with counts and multiple selections. List views can show a synopsis and a gameplay preview when supplied. | Missing source metadata limits which titles can be found by a given field. Broad metadata coverage and filter responsiveness across library sizes remain to be measured. |
| **✅ Covered** | Discover newly copied games | Uploaded a native Xbox game via Omega FTP. Updating the library picked up the new installation. Searching by part of its title returned its cover and launched the game to its phone-pairing screen. | At 30 capture frames/s, reopening the Xbox collection took 2.77 s before and 2.90 s after the scan to settle all 15 visible covers, measured from the first visible transition. One matched reopening per condition. |
| **✅ Covered** | Transfer files while the dashboard is running | The opt-in FTP server passed physical upload, rename, active and passive transfer tests. A resumed download past the 2 GiB boundary worked. | See the separate exit test below. |
| **✅ Covered** | Exit to the dashboard with an FTP client connected | The physical Xbox returned to Redux and accepted a fresh FTP login 9.38 s after requesting Exit with an idle client and 8.64 s during a movie download. | Cam Link showed Redux Home and Omega relaunched after each run. One trial per client state. |
| **🟡 Partial** | Browse saves and use controller memory cards | Omega browses hard-drive saves under `E:\UDATA` and opens a save folder in File manager. Redux also detects insertion and removal of controller memory units. | Expose memory units as copy destinations and test insertion, copying and removal. |
| **🟡 Partial** | Choose a ROM and launch its emulator | One 32X fighting game reached a fight on a physical Xbox. One arcade tile exposed its CoinOPS and MAMEoXtras versions in a chooser. | One imported cartridge reached its cartridge intro. One resolved disc reached the PC Engine CD BIOS. Player-controlled gameplay remains unverified for those two titles. [Index and launcher setup](GAMES-ARTWORK.md) |
| **✅ Covered** | Remember the selected emulator | Redux saves an emulator for each ROM. Omega saved the Emustation version of a PC Engine cartridge and highlighted it after restarting. | Confirmed on a physical Xbox with two versions on one tile. |
| **⬜ Open** | Per-game region and trainer settings | Redux remembers launch options including forced video region and trainer choices. Omega currently launches the installed XBE. | Decide which options belong in the Games context menu. |
| **✅ Tested** | Cooling controls | Redux implements temperature-driven fan control and a manual override. | XODK provides a settings-driven cooling controller, timed manual overrides and fan history. [Physical Xbox checks](MCP-QUESTIONS.md#installed-tool-upgrades) |

For controller navigation and setup, see the [Xbox guide](README.md). The [Redux ROM launcher](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/programs/launchers/ROMLauncher.cpp), [per-game launcher](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/programs/launchers/XBELauncher.cpp) and [Omega storage provider](port/xbmc/platform/xbox/storage/XboxStorageProvider.cpp) show the implementation boundaries.

Compare the original NXDK port’s [roadmap and open issues](KODI4XBOX-PARITY.md). For per-profile saves and game artwork compatibility, see [XBMC4Gamers parity](XBMC4GAMERS-PARITY.md).

### Console audio

On a 128 MiB Xbox running an Omega test build with XODK v0.1.14, the controller
opened [Xbox system audio](README.md#xbox-system-audio) and displayed Stereo,
Dolby Digital off and DTS on. Changing the draft, choosing the TV preset and
canceling at confirmation preserved all three values on reopening.

Host tests with simulated kernel calls covered all 144 transitions between the
12 configurations, unchanged values, stale reads, write failures and rollback.
The controller Save path still needs a physical write and restore check.
[Dashboard references and attribution](LICENSE-CREDITS.md#xbox-system-audio)

### Drive information

✅ Verified on a 128 MiB physical Xbox with XODK. From Home, Settings → Information → Storage showed the installed SATA SSD model and firmware, 3726.0 GiB capacity, disabled password protection, an unlocked session, and free/total space for C, E and F. Summary agreed with Storage on the Games volume. This run exercised a drive with protection disabled. Protected drives and controllers that omit ATA identity data still need hardware coverage. [Implementation and credits](README.md#xbox-drive-information)
