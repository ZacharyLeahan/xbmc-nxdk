# Kodi Omega for the original Xbox

Kodi 21.3 Omega brings the Estuary interface to the original Xbox. Open **Play** to browse games by cover, filter by console, and launch a game. Open **Watch** to see movies and TV shows together. Select a series poster to open its seasons. Open **Listen** to play music on the Xbox or choose an album from your phone. [FLAC albums and phone controls](xbox/README.md#flac-albums)

## Project intent

Windows Kodi Omega is our first reference for the skin, navigation, and controller conventions. ES-DE is our reference for game discovery and library maintenance. For original-Xbox behavior, we look to XBMC4Xbox Redux, Rocky5â€™s XBMC4Gamers, and Rocky5â€™s XBMC-Emustation.

Use the earlier Kodi4Xbox NXDK roadmap to track the porting problems both projects face. Measure browsing and playback on a 64 MiB configuration and report expanded-memory results separately so owners know what to expect on their console.

### Design principles

- Use fewer controller presses and fewer decisions to reach a collection. Give Home entries names that tell people where one press will take them. **Play** opens the game chooser, **Watch** opens the All videos poster wall, and **Photos** opens your picture sources. Offer filters where people browse, so they can narrow a collection when they want to. Keep secondary destinations such as Weather optional in Skin settings.
- Show one cover per game. When multiple versions are installed, offer a choice at launch and remember the selection. Start a preview when focus settles and stop it when the player moves on.
- Keep filters checked across fields. Match any selected value within a field and every selected field. Show the resulting game count before selection.
- Measure speed by what players see. On a 128 MiB Xbox at 720p, the next tile highlighted in **138 ms** and the All games wall reopened in **370 ms** (medians). [Benchmarks](xbox/RESPONSIVENESS.md)
- Pin tested SDK revisions. Revisit local fixes when updating either SDK and send generally useful fixes upstream with a small reproduction.

## Getting started

Install it alongside your existing dashboard. Native 720p menus are opt-in. The 720p dashboard reached Home on a physical 128 MiB Xbox with its title limited to 64 MiB and both remote services ready. [Hardware results](xbox/tools/gui-parity/RESULTS.md#large-avi-after-movie-and-album-playback) The current XODK build passed five movie stop/resume cycles on a physical Xbox and returned to Redux with an idle FTP client and during a download. A separate NXDK build is available for comparison.

[Xbox build and setup](xbox/README.md) Â· [Games library and artwork setup](xbox/GAMES-ARTWORK.md) Â· [Blu-ray encoding settings](xbox/BLURAY-ENCODING.md)

For indexed TV shows, use **Watch → Find TV artwork** to fill missing series and season posters. The Xbox looks up series on TVmaze and keeps posters already in the library. [TV artwork provider](https://www.tvmaze.com/api)

To build a movie wall, open **Watch â†’ Find movie artwork** and choose your movie folder. The XODK build looks up titles and saves posters on the console. The scanner automatically accepts a filename IMDb ID or a unique exact title-and-year match. For ambiguous titles, compare poster thumbnails on the TV. To fix an existing poster, open **Watch â†’ Options â†’ Find movie artwork â†’ Change or remove a movie poster**. [Movie artwork guide](xbox/README.md#movie-artwork)

On the Xbox, the splash shows **Original Xbox** and the Omega version. When Home opens on **Play**, the first screen includes the Recently played grid. [Physical Xbox startup comparison](xbox/OMEGA-PARITY.md#startup)

To add a game, copy its folder to a configured Games source over FTP, then choose **Play â†’ Update library**.

[Contributing to the Xbox port](xbox/CONTRIBUTING.md) Â· [Working in this repository](AGENTS.md)

## Xbox SDK revisions

Each SDK has a report tracking proposed fixes, test evidence and when local workarounds can be retired.

| Build | SDK version | Upstream commit | Upstream patch candidates |
| --- | --- | --- | --- |
| Hardware-tested Kodi player | Koosâ€™s [XODK v0.1.11](https://github.com/kooscode/xodk/releases/tag/v0.1.11) | [`384362beb7613fea3a4dabc43f4b5b6ab648748e`](https://github.com/kooscode/xodk/commit/384362beb7613fea3a4dabc43f4b5b6ab648748e) | [XODK candidates](xbox/XODK-UPSTREAM-CANDIDATES.md) |
| NXDK comparison build | XboxDev/nxdk, pinned by commit, plus local runtime and library patches | [`848bc0e9b4cfbc07905b95acd63d7a08f82f89dc`](https://github.com/XboxDev/nxdk/commit/848bc0e9b4cfbc07905b95acd63d7a08f82f89dc) | [NXDK candidates](xbox/NXDK-UPSTREAM-CANDIDATES.md) |

The pinned NXDK runtime passed all 12 exception, RTTI and library checks in xemu. [Runtime validation](xbox/port/tools/nxdk/VALIDATION.md)

The NXDK comparison build requires patches for C++ exceptions and RTTI, among other compatibility changes. [NXDK patch provenance](xbox/port/tools/nxdk/README.md)

## Album artwork

After indexing your music, open **Listen â†’ Options â†’ Find album artwork** once for the whole library. Kodi fills missing covers and lets you review uncertain matches on the TV. [Album artwork setup](xbox/README.md#album-artwork)

## Remote control

MCP hosts can discover four Xbox skills for finding content, checking which library setup tasks apply, configuring remote access and diagnosing cooling. Ask which controllers are connected, or ask who controls the fan and how the temperature has changed. [Skills and local client test](xbox/README.md#test-mcp-skills-with-a-local-model)

Open Chorus2 from a browser on the same LAN to browse movies and control playback on the Xbox. For an MCP client, enable HTTP and LAN MCP under **Settings â†’ Services â†’ Control**. The `games` tool searches the library by attributes such as publisher and reports play count and last-played time. The `dashboard` tool reports the current Kodi state. [LAN setup and example queries](xbox/README.md#lan-mcp-dashboard-status)

To reach Kodi outside your home with an SSH-enabled build, open **Settings â†’ Services â†’ Remote access â†’ Pair a phone**. The QR code opens a guide to connect your ngrok account. Point a Streamable HTTP client at `https://YOUR_DOMAIN/mcp` and authenticate with the MCP bearer token. The endpoint is available while Kodi is running. [Xbox tunnel setup](xbox/tools/xssh-xodk/README.md) Â· [Remote control roadmap](https://github.com/ZacharyLeahan/xbmc-nxdk/issues/29)

**Chorus2 over Tailscale (XODK).** Connect the Xbox from **Settings â†’ Services â†’ Remote access â†’ Set up Tailscale**. A phone on the same tailnet can then open Chorus2 away from home while Kodi runs. [TV and phone setup](xbox/README.md#tailscale-phone-setup) Â· [Hardware results](xbox/OMEGA-PARITY.md#chorus2-over-tailscale)

## Feature comparisons

| Reference | What we compare |
| --- | --- |
| [Windows Kodi Omega](xbox/OMEGA-PARITY.md) | Estuary, movie filtering, playback, seeking and resume |
| [ES-DE desktop](xbox/ES-DE-PARITY.md) | Game discovery, preview repair, media viewing and collections |
| [XBMC4Xbox Redux](xbox/REDUX-PARITY.md) | Games, save management, FTP and dashboard behavior |
| [XBMC4Gamers](xbox/XBMC4GAMERS-PARITY.md) | Per-profile saves, artwork, synopsis metadata and game utilities |
| [XBMC-Emustation](xbox/XBMC-EMUSTATION-PARITY.md) | Cross-console discovery, artwork, gameplay previews and direct launch |
| [Kodi4Xbox NXDK port](xbox/KODI4XBOX-PARITY.md) | Milestones 0â€“7, all six upstream issues, SDK patch links and remaining hardware checks |

## Project credits

Team Kodi and the Really Slick authors provide the graphical screensaver references. The Xbox guide lists the adaptations, source revisions, licenses and controller behavior. [Xbox screensavers](xbox/SCREENSAVERS.md)

The ES-DE teamâ€™s interactive scraper guided our match-review workflow. ES-DE credits Aloshi for the original EmulationStation. Rocky5 and contributors established two Xbox precedents we use: bulk artwork and video installation in XBMC4Gamers, and per-console media packs with focus-triggered playback in XBMC-Emustation. Omega implements its own decoder checks, grouped-version accounting and missing-media export. [ES-DE credits and comparison](xbox/ES-DE-PARITY.md) Â· [XBMC4Gamers installer](https://github.com/Rocky5/XBMC4Gamers/blob/f99d9de56e861adc1c1eaec77f4bbb076b110e95/Mod%20Files/system/scripts/XBMC4Gamers%20Extras/Run%20Artwork%20Installer/resources/lib/default.py) Â· [XBMC-Emustation preview player](https://github.com/Rocky5/XBMC-Emustation/blob/7d8606abe6d5dbc9415f6b2f326b578ddcfdfa5a/Mod%20Files/emustation/scripts/auto_play_preview.py)

* Jez500 and Team Kodi provide the Chorus2 browser UI. Cameron Maloneâ€™s MicroLink supplies the embedded control handshake, peer access rules and Daniel Hopeâ€™s WireGuard driver for lwIP. The Xbox uses Koosâ€™s XODK network stack. [Chorus2](https://github.com/xbmc/chorus2) Â· [MicroLink](https://github.com/CamM2325/microlink/tree/ebfd26ac770422f84492756efc298a11363d0f30) Â· [WireGuard for lwIP](https://github.com/smartalock/wireguard-lwip) Â· [XODK](https://github.com/kooscode/xodk)
* Project Nayukiâ€™s QR encoder and libspng produce the scannable setup image. The official Tailscale client provided the independent test peer. [QR Code generator](https://github.com/nayuki/QR-Code-generator) Â· [libspng](https://github.com/randy408/libspng) Â· [Tailscale](https://github.com/tailscale/tailscale) Â· [Network, JSON and license credits](xbox/LICENSE-CREDITS.md#remote-browser-access)
* Team Kodi, the XBMC Foundation and contributors maintain the upstream media center and Estuary. This fork tracks their Omega maintenance branch, starting from the 21.3 release. [Synced upstream revision](https://github.com/xbmc/xbmc/commit/f8815ee40f49a700c047982d752be4b2a61420e2) [Upstream Kodi features and documentation](https://github.com/xbmc/xbmc/blob/21.3-Omega/README.md)
* Nikola AntoniÄ‡ (antonic901) and the kodi4xbox contributors brought Kodiâ€™s GUI, fonts, textures and Home screen to the original Xbox in the original NXDK port. Its code reached this fork through Zachâ€™s earlier playback work. [kodi4xbox](https://github.com/xbmc4xbox/kodi4xbox) Â· [XboxDev project listing](https://github.com/XboxDev/nxdk/wiki/Projects-using-nxdk) Â· [Earlier playback fork](https://github.com/ZacharyLeahan/kodi4xbox)
* jws325 and the XSSH contributors built the original Xbox SSH client. The Kodi tunnel builds libssh2 and Mbed TLS using the source lists and Xbox configuration from Zachâ€™s NXDK fork of XSSH. [Original Xbox SSH client](https://github.com/jws325/Xbox-ssh-client) Â· [NXDK fork at the revision used](https://github.com/ZacharyLeahan/xbox-ssh-client-nxdk/tree/e0717c3197c38abae6c6adead82b6d2d3e94569f)
* XbFoundryâ€™s xbdk Xbox MCP sample supplied the request nesting check used by Kodiâ€™s MCP endpoint. [Original sample](https://github.com/XbFoundry/xbdk/blob/ff78958951abb7f3b6a5a1fa288f2c66c892fc71/samples/mcp/http.cpp) Â· [License notice](xbox/LICENSE-CREDITS.md)
* XboxDev and the nxdk community built the open-source SDK. Koos (kooscode) and contributors started XODK as an nxdk fork. This port adapts Koosâ€™s MPEG-2 decoder. [nxdk](https://github.com/XboxDev/nxdk) Â· [XODK lineage](https://github.com/kooscode/xodk#standing-on-the-shoulders-of-nxdk)
* Nikola AntoniÄ‡ and the Redux contributors maintain the original-XDK dashboard that guides our emulator selection and compatibility with installed game metadata. [Redux metadata reader](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/addons/metadata.programs.xbmc4gamers/default.py) [XBMC4Xbox Redux](https://github.com/antonic901/xbmc4xbox-redux)
* HVR88 created the Monochrome Gaming Logos collection used for the Games platform picker and badges. [Original collection](https://github.com/HVR88/Monochrome-Gaming-Logos) Â· [Xbox logo credits and individual sources](xbox/GAME-LOGO-CREDITS.md)

## Licensing

Kodi Omega for the original Xbox is free and open-source software under GPL-2.0-or-later. We prefer MIT for independently authored Xbox components that can be offered separately. Look for an explicit MIT notice in the file. [Xbox source and artwork licenses](xbox/LICENSE-CREDITS.md) Â· [Kodi license](LICENSE.md)
