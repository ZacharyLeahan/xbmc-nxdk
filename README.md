# Kodi Omega for the original Xbox

Browse games, movies, music and photos from the couch with one controller. This fork brings Kodi 21.3 Omega and Estuary to the original Xbox using [XODK](https://github.com/kooscode/xodk), with a patched [nxdk](https://github.com/XboxDev/nxdk) build for comparison.

Thanks to [Nikola Antonić](https://github.com/antonic901) and the [Kodi4Xbox contributors](https://github.com/xbmc4xbox/kodi4xbox) for bringing Kodi’s interface to the original Xbox with nxdk. This fork builds on their port. [Full credits](#project-credits)

**[Download Beta 1 for original Xbox (ZIP, 25.7 MB)](https://github.com/ZacharyLeahan/xbmc-nxdk/releases/download/xbox-beta-1/Kodi-Omega-Xbox-Beta-1.zip)** · [Install instructions](#getting-started) · [Release notes and checksum](https://github.com/ZacharyLeahan/xbmc-nxdk/releases/tag/xbox-beta-1)

![Kodi on original Xbox showing Get Games, the 720p cover wall, save selection, MilkDrop, Muse and Xbins](xbox/docs/omega-dashboard.gif)

*The 720p wall runs on a physical 128 MiB Xbox. The Windows agent segment is a replay.*

[Build from source](xbox/README.md#xodk-application) · [Controller guide](xbox/USER-JOURNEYS.md) · [Compatibility reports](#feature-comparisons) · [SDK trackers](#xbox-sdk-revisions)

## One dashboard. Four libraries. Three views.

Move with the D-pad or left stick. Press **Y** to cycle **Wall → Filmstrip → List** and keep your place. On Wall, tilt the right stick left or right to resize covers. [Controls and measurements](xbox/tools/games-wall-timing/COVER-SIZES.md)

- **Play** — Filter by console, preview gameplay and launch straight into a game. Press **A** on a game with a save badge to see your options. [Supported emulators](xbox/GAME-SAVE-STATES.md) can resume directly. For native Xbox games, load the save in the game.
- **Watch** — Browse movies and TV together. Open a series to see seasons, then highlight an episode to read its synopsis.
- **Listen** — Pick an album on the Xbox or [from your phone](xbox/README.md#flac-albums) and play music with MilkDrop.
- **Photos** — Browse by year and month across camera and lens folders.

### Beyond the library

- **Get Games and Xbins** — Open **Play → Get games** for homebrew. Under **Xbox add-ons**, use [Xbins](xbox/ADDON-PARITY.md#xbins-apps-and-emulators) to compare installed apps and emulators with the bundled catalog, upgrade verified matches and restore backups. [Xbox add-ons](xbox/README.md#xbox-add-ons)
- **Personal agents** — Ask Muse “Show me Teenage Mutant Ninja Turtle games on my Xbox.” The built-in MCP server lets a connected agent bring up matching games on the TV. [More examples](xbox/USER-JOURNEYS.md)
- **Connections** — Transfer files over FTP, control playback in a browser, reach the Xbox over Tailscale or connect a personal agent through ngrok. [Remote setup](#remote-control)

## Project status

**Beta 1** is a test release for original Xbox consoles that can run homebrew. Keep your current boot dashboard and install Kodi as a separate app.

| Hardware | What to expect |
| --- | --- |
| 64 MiB | Start with the default 480-line menus. A 128 MiB console under a 64 MiB title limit reached Home at 720p and played a large AVI. That test does not establish 720p reliability on stock hardware. [Test details](xbox/tools/gui-parity/RESULTS.md#large-avi-after-movie-and-album-playback) |
| 128 MiB | Native 720p menus are opt-in. In the measured 720p run, highlighting the next tile took 138 ms and reopening All games took 370 ms (medians). [Benchmarks](xbox/RESPONSIVENESS.md) |

The XODK build also passed five movie stop/resume cycles on a physical Xbox and returned to Redux with an idle FTP client and during a download. [Playback and dashboard checks](xbox/OMEGA-PARITY.md)

## Getting started

1. [Download the Beta 1 ZIP](https://github.com/ZacharyLeahan/xbmc-nxdk/releases/download/xbox-beta-1/Kodi-Omega-Xbox-Beta-1.zip) and extract it on your computer.
2. Copy the entire `KodiOmega` folder to a new, writable Apps folder on the Xbox. If you use FTP, select binary mode and check for failed transfers.
3. Launch `E:\Apps\KodiOmega\default.xbe` from your current dashboard, adjusting the drive and path to match where you copied it. Keep all supplied folders beside the executable, including `portable_data` so the beta uses its own profile.

Bring your own games, emulators and media. Start with **Play → Get games** for homebrew or **Play → Update library** for installed games. Configure optional network services with your own credentials in **Settings → Connections**. To switch back, launch your usual dashboard.

[Xbox build and setup](xbox/README.md) · [Games library and artwork setup](xbox/GAMES-ARTWORK.md) · [Blu-ray encoding settings](xbox/BLURAY-ENCODING.md)

Open **Home → gear → Add-ons → Xbox add-ons** in the XODK build. Press **A** to open a tool or **White** for details. Start with **Find game artwork and previews** to fill gaps on the Games wall, or **Get games** to browse compatible releases. **Installed** brings managed games, sound packs, colors and MilkDrop presets together. [Controller guide and setup](xbox/README.md#xbox-add-ons)

For indexed TV shows, use **Watch → Find TV artwork** to fill missing series and season posters, series descriptions and episode synopses. Highlight an episode to read its synopsis below the thumbnail. The Xbox looks up series on TVmaze and keeps posters already in the library. [TV artwork provider](https://www.tvmaze.com/api)

To build a movie wall, open **Watch → Find movie artwork** and choose your movie folder. The XODK build looks up titles and saves posters on the console. Highlight a movie on the wall to read its plot. The artwork lookup can fill a missing movie plot while keeping its existing poster. The scanner automatically accepts a filename IMDb ID or a unique exact title-and-year match. For ambiguous titles, compare poster thumbnails on the TV. To fix an existing poster, open **Watch → Find movie artwork → Change or remove a movie poster**. [Movie artwork guide](xbox/README.md#movie-artwork)

In **Play**, press **Y** until you reach **List** and highlight a game to read its overview below the cover. Open **Information** for the longer text. In **Listen → Albums**, List shows the highlighted album review. Choose **Find album descriptions** from the music side menu to fill missing reviews. The scanner checks local Kodi album NFOs first.

On the Xbox, the splash shows **Original Xbox** and the Omega version. When Home opens on **Play**, the first screen includes the Recently played grid. [Physical Xbox startup comparison](xbox/OMEGA-PARITY.md#startup)

To add a game, copy its folder to a configured Games source over FTP, then choose **Play → Update library**.

[Contributing to the Xbox port](xbox/CONTRIBUTING.md) · [Working in this repository](AGENTS.md)

## Settings on the original Xbox

Open the gear on Home. Move between two rows with the D-pad, press **A** to open a tile and **B** to return. **Advanced** sits below the second row. You can go straight there without cycling through settings levels.

| Tile | What you can do |
| --- | --- |
| Games | Control gameplay previews and sound, choose cover size, and decide whether to see available saves before launch. |
| Playback | Set video and music skip controls, choose a music visualisation and adjust slideshows. |
| Library | Add sources, request scans, find movie, TV and album artwork, manage files and check free space. |
| Appearance | Choose which sections appear on Home, adjust the skin, set regional preferences and choose a screensaver. |
| Connections | Open the browser remote, transfer files over FTP, connect Tailscale, configure personal agents or pair ngrok. |
| Xbox | Check controller ports, temperatures and fan control. **Xbox system audio** affects the whole console. Menu sound controls apply to Kodi. |
| Add-ons | Open Xbins to check for updates or manage installed extras. |
| Information | Inspect storage, network services, video output, hardware and the running build. |

Use **Advanced** for diagnostics, file permissions and profiles. **Watch** still includes library TV shows. Live broadcast recording (PVR) is separate and has no tile here.

When updating an installed dashboard, deploy the matching executable, Estuary XML, settings definitions and language resources together. [Xbox setup and testing](xbox/README.md)

## Album artwork

After indexing your music, open **Listen → Options → Find album artwork** once for the whole library. Kodi fills missing covers and lets you review uncertain matches on the TV. [Album artwork setup](xbox/README.md#album-artwork)

## Remote control

MCP hosts can discover four Xbox skills for finding content, checking which library setup tasks apply, configuring remote access and diagnosing cooling. Ask which controllers are connected, or ask who controls the fan and how the temperature has changed. [Skills and local client test](xbox/README.md#test-mcp-skills-with-a-local-model)

Open Chorus2 from a browser on the same LAN to browse movies and control playback on the Xbox. Open **Settings → Connections → Web remote** for the browser QR code. For an MCP client, also enable **Personal agents** and use **Show agent address**. The `games` tool searches the library by attributes such as publisher and reports play count and last-played time. The `dashboard` tool reports the current Kodi state. [LAN setup and example queries](xbox/README.md#lan-mcp-dashboard-status)

To reach Kodi outside your home with an SSH-enabled build, open **Settings → Connections → Public access → Show setup code for ngrok**. The QR code opens a guide to connect your ngrok account. Point a Streamable HTTP client at `https://YOUR_DOMAIN/mcp` and authenticate with the MCP bearer token. The endpoint is available while Kodi is running. [Xbox tunnel setup](xbox/tools/xssh-xodk/README.md) · [Remote control roadmap](https://github.com/ZacharyLeahan/xbmc-nxdk/issues/29)

**Chorus2 over Tailscale (XODK).** Connect the Xbox from **Settings → Connections → Tailscale → Set up Tailscale**. A phone on the same tailnet can then open Chorus2 away from home while Kodi runs. [TV and phone setup](xbox/README.md#tailscale-phone-setup) · [Hardware results](xbox/OMEGA-PARITY.md#chorus2-over-tailscale)

## Project intent

Windows Kodi Omega is our first reference for the skin, navigation, and controller conventions. ES-DE is our reference for game discovery and library maintenance. For original-Xbox behavior, we look to XBMC4Xbox Redux, Rocky5’s XBMC4Gamers, and Rocky5’s XBMC-Emustation.

Use the earlier Kodi4Xbox nxdk roadmap to track the porting problems both projects face. Measure browsing and playback on a 64 MiB configuration and report expanded-memory results separately so owners know what to expect on their console.

For Games wall performance, the 6,780-game benchmark compares how quickly Small and Medium respond to the controller, how long covers take to appear, and where paging failed under the 64 MiB title limit. It covers the candidate builds in [PR #64](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/64). [Measurements and hardware test procedure](xbox/tools/games-wall-timing/COVER-SIZES.md)

### Design principles

We obsess over keeping the interface simple. Once you know how to browse games, you should already know how to browse movies, albums, and photos. Each of the three views earns its place by helping you find something a different way.

| View | When to use it |
| --- | --- |
| **Wall** | You'll recognize it when you see it. Scan a grid of covers or photos. Choose Small, Medium, or Large to fit your screen. |
| **Filmstrip** | You're deciding between a few options. Browse one horizontal row and read the details above it while neighboring choices stay in sight. |
| **List** | You know the name. Scan titles or filenames with artwork, a preview, or details beside the selection. |

**Keep the controls predictable.** If you spot a game on the Wall, press **Y** to read about it in Filmstrip. Press **Y** again and that same game is highlighted in List. A third press takes you back to it on the Wall. The size shortcut appears only on the Wall, where it has a job to do.

**Every visible control should work on the Xbox.** A setting earns its place when someone can use it with a controller and see the result. Hide unavailable features, show what a switch affects, and tell people what to do when a prerequisite is missing. A request to scan a library is only the first step. Check the library before reporting that the scan found anything.

**Give every new view a reason to exist.** Before adding a fourth, ask what it would help someone do that these three can't. A different cover size belongs in Wall. A richer synopsis belongs in the details already on screen.

- Get people to their collection in as few presses as possible. **Play** opens the game chooser, **Watch** brings movies and TV shows together in All videos, and **Photos** groups pictures by year and month across camera and lens folders. Offer filters where people browse. Keep secondary destinations such as Weather optional in Skin settings.
- Show one cover per game. When multiple versions are installed, offer a choice at launch and remember the selection. Start a preview when focus settles and stop it when the player moves on.
- Keep filters checked across fields. Match any selected value within a field and every selected field. Show the resulting game count before selection.
- Measure speed by what players see, including time to highlight the next tile and time for sharp covers to appear.
- Pin tested SDK revisions. Revisit local fixes when updating either SDK and send generally useful fixes upstream with a small reproduction.

[Controller and personal agent journeys](xbox/USER-JOURNEYS.md) pairs each task with button counts, example phrases, RPC requests and MCP tools.

## Xbox SDK revisions

Each SDK has a report tracking proposed fixes, test evidence and when local workarounds can be retired.

| Build | SDK version | Upstream commit | Upstream patch candidates |
| --- | --- | --- | --- |
| Kodi player build | Koos’s [XODK v0.1.15-BETA](https://github.com/kooscode/xodk/releases/tag/v0.1.15-BETA) | [`0e76ce855f25605b4a95b2fd147dcae5b3cfb3a2`](https://github.com/kooscode/xodk/commit/0e76ce855f25605b4a95b2fd147dcae5b3cfb3a2) | [XODK candidates](xbox/XODK-UPSTREAM-CANDIDATES.md) |
| nxdk comparison build | XboxDev/nxdk, pinned by commit, plus local runtime and library patches | [`848bc0e9b4cfbc07905b95acd63d7a08f82f89dc`](https://github.com/XboxDev/nxdk/commit/848bc0e9b4cfbc07905b95acd63d7a08f82f89dc) | [nxdk candidates](xbox/NXDK-UPSTREAM-CANDIDATES.md) |

The pinned nxdk runtime passed all 12 exception, RTTI and library checks in xemu. [Runtime validation](xbox/port/tools/nxdk/VALIDATION.md)

The nxdk comparison build requires patches for C++ exceptions and RTTI, among other compatibility changes. [nxdk patch provenance](xbox/port/tools/nxdk/README.md)

[![Upstream Omega](https://github.com/ZacharyLeahan/xbmc-nxdk/actions/workflows/upstream-omega.yml/badge.svg?branch=main)](https://github.com/ZacharyLeahan/xbmc-nxdk/actions/workflows/upstream-omega.yml)

The [daily check](xbox/CONTRIBUTING.md#upstream-omega-check) passes when `main` contains every commit from [Team Kodi’s Omega branch](https://github.com/xbmc/xbmc/tree/Omega). Xbox-specific commits are expected.

## Feature comparisons

| Reference | What we compare |
| --- | --- |
| [Windows Kodi Omega](xbox/OMEGA-PARITY.md) | Estuary, movie filtering, playback, seeking and resume |
| [ES-DE desktop](xbox/ES-DE-PARITY.md) | Game discovery, preview repair, media viewing and collections |
| [Xbox add-ons](xbox/ADDON-PARITY.md) | Controller workflows, Xbins audits and rollback, hardware results, xemu memory checks and remaining provider requirements |
| [XBMC4Xbox Redux](xbox/REDUX-PARITY.md) | Games, save management, FTP and dashboard behavior |
| [XBMC4Gamers](xbox/XBMC4GAMERS-PARITY.md) | Per-profile saves, artwork, synopsis metadata and game utilities |
| [XBMC-Emustation](xbox/XBMC-EMUSTATION-PARITY.md) | Cross-console discovery, artwork, gameplay previews and direct launch |
| [Kodi4Xbox nxdk port](xbox/KODI4XBOX-PARITY.md) | Milestones 0–7, all six upstream issues, SDK patch links and remaining hardware checks |

## Project credits

**Xbins downloader.** [MadMerlyn’s Larnax](https://github.com/MadMerlyn/Larnax) inspired the on-console workflow. Larnax credits EqUiNoX and Team Resurgent for [Pandora](https://github.com/Team-Resurgent/Pandora) and [Pandora V2](https://github.com/Team-Resurgent/Pandora-V2). We wrote the [Omega integration](xbox/xodk/application/addons/Xbins.cpp) independently, using [XODK](https://github.com/kooscode/xodk) for HTTPS, SHA-256 and ZIP reading, [zlib](https://zlib.net/) for launcher fingerprints, and Omega’s existing staging and atomic file helpers for backups and updates. Thanks to [Xbins](https://xbins.org/), the [Skept Xbox mirror](https://skept.nl/s/ogxbox/xbins_xbox_mirror) and the original app and emulator authors for the catalog and downloads.

Team Xodi, XBMC4Xbox Redux, Rocky5 and the authors of their add-ons shaped the Xbox tools. The [add-on reference table](xbox/ADDON-PARITY.md#references-and-credits) names each package, author, version, license and the parts implemented in Omega.

Team Kodi and the Really Slick authors provide the graphical screensaver references. The Xbox guide lists the adaptations, source revisions, licenses and controller behavior. [Xbox screensavers](xbox/SCREENSAVERS.md)

The ES-DE team’s interactive scraper guided our match-review workflow. ES-DE credits Aloshi for the original EmulationStation. Rocky5 and contributors established two Xbox precedents we use: bulk artwork and video installation in XBMC4Gamers, and per-console media packs with focus-triggered playback in XBMC-Emustation. Omega implements its own decoder checks, grouped-version accounting and missing-media export. [ES-DE credits and comparison](xbox/ES-DE-PARITY.md) · [XBMC4Gamers installer](https://github.com/Rocky5/XBMC4Gamers/blob/f99d9de56e861adc1c1eaec77f4bbb076b110e95/Mod%20Files/system/scripts/XBMC4Gamers%20Extras/Run%20Artwork%20Installer/resources/lib/default.py) · [XBMC-Emustation preview player](https://github.com/Rocky5/XBMC-Emustation/blob/7d8606abe6d5dbc9415f6b2f326b578ddcfdfa5a/Mod%20Files/emustation/scripts/auto_play_preview.py)

* Jez500 and Team Kodi provide the Chorus2 browser UI. Cameron Malone’s MicroLink supplies the embedded control handshake, peer access rules and Daniel Hope’s WireGuard driver for lwIP. The Xbox uses Koos’s XODK network stack. [Chorus2](https://github.com/xbmc/chorus2) · [MicroLink](https://github.com/CamM2325/microlink/tree/ebfd26ac770422f84492756efc298a11363d0f30) · [WireGuard for lwIP](https://github.com/smartalock/wireguard-lwip) · [XODK](https://github.com/kooscode/xodk)
* Project Nayuki’s QR encoder and libspng produce the scannable setup image. The official Tailscale client provided the independent test peer. [QR Code generator](https://github.com/nayuki/QR-Code-generator) · [libspng](https://github.com/randy408/libspng) · [Tailscale](https://github.com/tailscale/tailscale) · [Network, JSON and license credits](xbox/LICENSE-CREDITS.md#remote-browser-access)
* Team Kodi, the XBMC Foundation and contributors maintain the upstream media center and Estuary. This fork tracks their Omega maintenance branch, starting from the 21.3 release. [Synced upstream revision](https://github.com/xbmc/xbmc/commit/f8815ee40f49a700c047982d752be4b2a61420e2) [Upstream Kodi features and documentation](https://github.com/xbmc/xbmc/blob/21.3-Omega/README.md)
* Nikola Antonić (antonic901) and the kodi4xbox contributors brought Kodi’s GUI, fonts, textures and Home screen to the original Xbox in the original nxdk port. Its code reached this fork through Zach’s earlier playback work. [kodi4xbox](https://github.com/xbmc4xbox/kodi4xbox) · [XboxDev project listing](https://github.com/XboxDev/nxdk/wiki/Projects-using-nxdk) · [Earlier playback fork](https://github.com/ZacharyLeahan/kodi4xbox)
* jws325 and the XSSH contributors built the original Xbox SSH client. The Kodi tunnel builds libssh2 and Mbed TLS using the source lists and Xbox configuration from Zach’s nxdk fork of XSSH. [Original Xbox SSH client](https://github.com/jws325/Xbox-ssh-client) · [nxdk fork at the revision used](https://github.com/ZacharyLeahan/xbox-ssh-client-nxdk/tree/e0717c3197c38abae6c6adead82b6d2d3e94569f)
* XbFoundry’s xbdk Xbox MCP sample supplied the request nesting check used by Kodi’s MCP endpoint. [Original sample](https://github.com/XbFoundry/xbdk/blob/ff78958951abb7f3b6a5a1fa288f2c66c892fc71/samples/mcp/http.cpp) · [License notice](xbox/LICENSE-CREDITS.md)
* XboxDev and the nxdk community built the open-source SDK. Koos (kooscode) and contributors started XODK as an nxdk fork. This port adapts Koos’s MPEG-2 decoder. [nxdk](https://github.com/XboxDev/nxdk) · [XODK lineage](https://github.com/kooscode/xodk#standing-on-the-shoulders-of-nxdk)
* Nikola Antonić and the Redux contributors maintain the original-XDK dashboard that guides our emulator selection and compatibility with installed game metadata. [Redux metadata reader](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/addons/metadata.programs.xbmc4gamers/default.py) [XBMC4Xbox Redux](https://github.com/antonic901/xbmc4xbox-redux)
* HVR88 created the Monochrome Gaming Logos collection used for the Games platform picker and badges. [Original collection](https://github.com/HVR88/Monochrome-Gaming-Logos) · [Xbox logo credits and individual sources](xbox/GAME-LOGO-CREDITS.md)

## Licensing

Kodi Omega for the original Xbox is free and open-source software under GPL-2.0-or-later. We prefer MIT for independently authored Xbox components that can be offered separately. Look for an explicit MIT notice in the file. [Xbox source and artwork licenses](xbox/LICENSE-CREDITS.md) · [Kodi license](LICENSE.md)
