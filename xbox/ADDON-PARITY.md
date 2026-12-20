# Xbox add-on parity

The target is an end-to-end controller workflow on the original Xbox. A catalog entry,
an installed ZIP or a passing desktop test alone cannot establish that result.
The starting point was [Omega 16a734e](https://github.com/ZacharyLeahan/xbmc-nxdk/commit/16a734e8ca824c5262a2ca59643116a97af522c7).
The Xbox target compiles Kodi's browser, installer, database and add-on dialogs. It
stages Python metadata, but the target source list lacks a Python interpreter and
invoker. All ten non-library entries in the audited Xodi feed require xbmc.python.
Use native equivalents or compatible resources until a runtime is verified.

## Apps and updates

**Home → Apps** opens like Play: **All apps**, **Get apps**, then **Apps**,
**Launchers** (dashboards) and **Emulators**. A tile shows how many are on this Xbox
and how many have updates. **Y** changes between Wall, Filmstrip and List, and each
page remembers its own. **B** goes up one level, to the tile you came from. The
hint at the bottom names that level. Games stay in Play. Omega looks one level down in
Apps, Applications, Dash, Dashboards and Emulators on E, F and G. The folder holding the
boot dashboard is left alone.

- **Update to 0.75.0** means a known older release. Press **A** to open the app or
  get the update. The first time Omega finds one it also shows a notification.
- **Older version** means a newer copy is already on the Xbox.
- A build Omega doesn't recognize is never called out of date.
- **Get apps** offers the ones it can download, in the same three groups. **White** can hide an update.
- **Check for updates** is in the side menu, to the left.
- An unlisted program goes by its folder: Launchers for Dash and Dashboards,
  Emulators for Emulators, otherwise Apps.
- **Get apps → Emulators** goes by system and suggests one for
  each. Games are never included, and packs that contain them are not listed.
- A newer emulator goes in its own folder, so games, saves and settings stay with
  the old one. The Games section keeps using the emulator it already starts.

An update downloads over HTTPS, must match a pinned SHA-256 and is unpacked into a
new folder named after its version. It appears in one step at the end. Nothing is
replaced, and the boot setup is never changed. If the drive is full Omega uses the
next one with room.

Versions come from [apps.json](catalog/apps.json), bundled with each release. About
once a day Omega fetches the copy on main. It sends nothing about the Xbox. Offline,
or with a damaged or older list, it keeps the last good one. To refresh the list:

1. Run `python xbox/tools/xbins_snapshot.py` (`list`, `fetch`, then `build`) for a new dated
   [snapshot](catalog/xbins-snapshot.json) of the Xbins mirror.
2. Review the recipes in `xbox/tools/build_app_list.py`, including the GitHub and
   maker releases, then run it with the next `--revision`.
3. Run `python xbox/tools/test_addons.py` and open a pull request.

## Xbins apps and emulators

Open **Xbox add-ons → Xbins**. Check for updates rescans the Xbox against 36
emulators and six apps in the bundled [Xbins Xbox mirror](https://skept.nl/s/ogxbox/xbins_xbox_mirror/Console%20Based%20Applications/apps)
snapshot. It does not refresh the catalog online. Thanks to Xbins, the mirror
maintainers and the original app and emulator authors.

- **Updates** identifies a known older launcher. Only reviewed installations with
  an exact SHA-256 and supported path qualify for **Upgrade all**.
- **Possible updates** uses bundled release notes. These can be stale.
- **Check version** means an unrecognized build. Neither group is auto-upgraded.
- **Missing** means no match under Apps, Applications, Emulators or the standard
  XBMC-Emustation emulator directory on F, G or E. Custom layouts can be missed.
- **Matches Xbins** uses size and CRC32 and allows title header changes in known
  folders. A current match takes priority over other copies of the same package.

Select a package for a verified ZIP in the chosen drive's Xbins folder.
Upgrade all handles XCAT 1.00 → 1.08 and DaedalusX 0.06 → 0.10. It checks
space, verifies the ZIP and extracted launcher, keeps XbinsPrevious.bak beside
default.xbe, and atomically replaces only default.xbe. Restore backups verifies
both files before restoring. Keep the backup in place. Other files, including
settings and saves, stay untouched. Batches run sequentially and stop on error.
Completed items stay installed and can be restored separately from the failed item.

For Muse, call the xbins tool with action audit and poll status with job_id.
Show eligible folders and versions before requesting approval. After approval
pass the returned upgrade_plan as plan with action upgrade_all and confirm true.
Use rollback_plan with rollback for restoration. Poll until finished, report
verified paths and errors, then audit again. A changed plan needs a new review.

On 2026-12-16 a physical Xbox running xbins04 upgraded isolated copies of
XCAT and DaedalusX via MCP, then restored both via controller. The reverse
path also passed. Independent reads verified SHA-256 before and after rollback,
test settings and the original XCAT installation. Missing confirmation, a busy
operation and a mismatched plan were rejected. These tests cover launcher
replacement and rollback. They do not establish in-app behavior or power-loss recovery.

## Controller shortcuts and library maintenance

On the physical Xbox, default Start opened title search in Wall, Filmstrip and List. During playback the shortcut is designed to leave player controls available. Test an explicit custom Start binding, restore defaults and repeat during music playback. These checks are still open.

From Library, five presses opened Find TV artwork. The corrected agent assessment ignored an empty Specials season and skipped the complete show. This tests the built-in library workflow. The add-on provider and installation results below retain their own test dates.

[December 16 controller counts and agent checks](USER-JOURNEYS.md#measured-on-the-xbox)

## What passed on 15 December 2026

**Seven core workflows passed on the 128 MiB Xbox, two passed partly and
one needs a provider key.** A pass applies only to the physical workflow
described below, across the indicated test builds. Each section records
further gaps. No general Python compatibility or full dashboard parity is
claimed. The final release build was exercised in xemu. The physical console
returned to its existing stable dashboard.

Open **Home → gear → Add-ons → Xbox add-ons**. Press **A** to open, **White**
for details and **B** to go back. See [package controls](#finding-and-managing-xbox-add-ons),
[build evidence](#builds-and-regression-results) and [source credits](#references-and-credits).

### Next controller checks

1. On an isolated physical build, install Brick & Mortal, launch it from
   Installed and verify the Start screen. For Super Mario War, roll back,
   cancel the local switch once, then switch back without downloading again.
2. Use an isolated network fixture to make only the forecast request fail.
   Confirm the saved city, time and seven cards survive a restart. Preserve
   the console's remote routes throughout.
3. With a test OpenSubtitles key configured privately, use an owned fixture
   to check no results, selection, live download, cue timing after a seek
   and offline reuse. Never commit a key or capture it in the test evidence.
4. Repeat on stock 64 MiB hardware. Track browser memory and the success of
   HTTPS startup separately. Recheck the core flows on the same final build
   before promoting a dashboard.

## Acceptance matrix

| Physical result and feature | Reference | Controller acceptance test | Evidence so far |
| --- | --- | --- | --- |
| **Partial** [Downloader](#version-and-storage-regression-checks) | XBMC4Gamers URLDownloader | Find a compatible app, inspect author, source, size and version, verify its download, install, update, roll back and launch. Reject a damaged payload. | xemu verified installation, game launch, disable, reversible removal, update, rollback and damaged-slot refusal. The physical Xbox installed, disabled, removed, restored and enabled Brick & Mortal. An isolated physical Super Mario War test passed update, rollback and damaged ZIP refusal. Game boot remains guest-only. |
| **🟡 Partial** [Xbins](#xbins-apps-and-emulators) | Native Xbox tool | Check installed apps and emulators, upgrade eligible builds and restore backups. | Controller and MCP verified with XCAT and DaedalusX. See [implementation credits](../README.md#project-credits). |
| **🟡 Partial** [Get games](tools/native-ports/RESULTS.md#assaultcube-prototype-4) | Native Xbox homebrew | Review the cover before installing a pinned prerelease or updating a manual copy. | AssaultCube Prototype 4 downloaded over HTTPS on hardware and appeared once in the library. Both systems verified the files and started a bot match on ac_desert. xemu used the verified local ZIP because TLS initialization failed. |
| **Pass** [Game artwork](#local-xbox-artwork-installer-interoperability) | Artwork Installer and Redux XBMC4Gamers scraper | Scan only installed games, preview and fill missing art and previews. Keep user replacements. Reopen Games and verify. | Physical scan, preview, apply and wall playback passed for a profile pack. Physical offline import from Xbox Artwork Installer passed. xemu checked the online manifest, ambiguous IDs and video stills. |
| **Pass** [Controller mapper](#controller-shortcuts) | Xodi script.keymap | Remap one shortcut, test after restart, then restore it. Keep Back and a recovery route usable throughout. | Home → Black → Add-ons passed save, restart, dispatch, cancel and restore on a physical 128 MiB Xbox. 64 MiB xemu tested editing and restart. |
| **Pass** [Radio](#internet-radio) | FMstream and SHOUTcast | Play two live stations, hear audio, see MilkDrop, stop cleanly and handle an offline station. | Physical 128 MiB Xbox passed two live streams, HDMI audio, controller pause, resume, stop, offline station and MilkDrop. Genre browsing, favorites and playback passed on hardware and 64 MiB xemu. |
| **Pass** [Jellyfin](#jellyfin-and-subtitle-hardware-regressions) | JellyCon | Connect to a test server, browse, play, seek and resume after restart. Never log credentials. | 128 MiB physical Xbox and xemu passed direct play, seek and re-paired resume. LAN-only limitations below. |
| **Pass** [XISO](#disc-installer) | Rocky5 XISO installer | Inspect a generated fixture, check free space, install to a new folder, launch and cancel a second install without partial content. | Physical 128 MiB extraction, cancel, duplicate refusal, split-image launch and reboot passed. 64 MiB xemu passed both launches and in-flight cancellation. |
| **Pass** [Save manager](#hardware-storage-checks) | XBMC4Gamers profiles | Back up and restore a disposable save with matching hashes. Switch two test profiles and verify isolation. | Physical 128 MiB backup, restore, recovery and two-profile isolation verified. 64 MiB xemu also tested corruption rejection and separate backup lists. |
| **Blocked live** [Subtitles](#opensubtitles) | OpenSubtitles | Choose language, preview results, load a matching subtitle and verify timing. Handle no results and unavailable login. | Physical Xbox selected cached SRT cues. xemu used a deterministic provider. Live download blocked without an API key. |
| **Partial** [Weather](#weather) | Gismeteo and Redux weather | Choose a location, show current conditions and forecast, then show the last refresh time offline. | Physical London and Sydney selection, saved switching and seven cards passed. xemu passed saved forecast after reboot on 64 MiB and invalid CA on 128 MiB. |
| **Pass** [Appearance](#themes-and-visualizations) | Estuary resources and Xbox visualizers | Preview, enable and revert a compatible sound, theme or visualization pack. Verify persistence and removal. | Physical palette preview, timeout, preset selection, menu sound activation and restart passed. See resource tests below. |

For each package test, record the build, console RAM, target, input, expected and
observed behavior. Repeat with no network, insufficient storage, a canceled transfer
and a restart. Keep fixtures separate from user data. Record limited-memory and
128 MiB runs separately.

## References and credits

This is a native XODK implementation with Estuary as the controller UI.
The Xbox build includes [Kodi's manager and installer](port/CMakeLists.txt)
and stages add-on metadata. A dependency declaration alone cannot execute a
Python extension. The [Xodi Omega feed at e50b2b4](https://github.com/xbmc4xbox/repository.xodi.org/blob/e50b2b4dae55bc0521e95b79f59d5b99cf310147/omega/zips/addons.xml)
contains 31 packages. Its 21 script modules support 10 other entries that all
declare `xbmc.python`. The table records the manifest versions, authors and
license labels. These scripts are behavior references. No Python interpreter,
plug-in code or user accounts from another dashboard are included.

| Xodi package | Author and license metadata | Python dependency | What the Xbox port covers |
| --- | --- | --- | --- |
| FMstream 1.0.1 | antonic901, GPL-2.0-only | 2.25.0 | Direct HTTPS MP3 playback through Kodi. The directory is Radio Browser. |
| SHOUTcast 2.5.0 | Tristan Fischer and enen92, GPL-2.0-only | 2.14.0 | Station, genre and country searches, favorites and playlist import. Station counts and rankings differ. |
| JellyCon 0.8.3 | Jellyfin Contributors, GPL-2.0-only | 2.25.0 | LAN movie and episode browsing, direct play and local resume. Music libraries, server transcoding and full account synchronization remain outside this implementation. |
| Keymap Editor 1.1.3 | takoi and pkscout, GPL-3.0-only | 2.26.0 | Five buttons on six screens. The profile overlay leaves existing keymap XML intact. Keyboard and remote editing remain open. |
| XISO Installer 1.0.0 | Rocky5, GPL-2.0-only | 2.26.0 | Extract a local disc to a new game directory. No attach-XBE generation, trainer support or embedded-art extraction. |
| OpenSubtitles 5.0.16 | amet and opensubtitles, GPL v2 | 2.1.0 | Search and select SubRip tracks, or reopen previously saved tracks offline. The live API still needs validation. |
| Gismeteo 0.6.4 | vl.maksime, GPL-3.0-only | 2.25.0 | Saved cities and forecasts through Open-Meteo. Provider-specific data differs. |
| nekoScraper 1.0.1 | faithvoid, GPL-2.0-or-later | 2.7.18 | Local metadata and verified packs cover parts of this workflow. No IGDB integration. |
| Invidious 1.0.0 | antonic901, GPL-2.0-only | 2.25.0 | Outside the ten agreed workflows. |
| Python Test 1.0.0 | Team Xodi, Apache-2.0 | 2.26.0 | Outside scope. No Python runtime claim. |

### Dashboard references and downloads

- Rocky5's [XBMC4Gamers scripts at f99d9de](https://github.com/Rocky5/XBMC4Gamers/tree/f99d9de56e861adc1c1eaec77f4bbb076b110e95/Mod%20Files/system/scripts)
  and [repository license](https://github.com/Rocky5/XBMC4Gamers/blob/f99d9de56e861adc1c1eaec77f4bbb076b110e95/LICENSE)
  cover the URLDownloader, Artwork Installer handoff and profile behavior.
  The repository carries GPL v3. Its separate Xodi XISO package declares GPL v2.
  Omega's catalog manages three full-game recipes, with the separate ROM-dependent
  launcher retained in Play. General apps, emulator bundles, DLC and dashboard
  self-update remain outside this manager. The shared Xbox save directory is
  never swapped at login.
- Nikola Antonic's [XBMC4Gamers Scraper 1.0.0 for Redux](https://github.com/antonic901/xbmc4xbox-redux/blob/7ef0a978c084cf60195f1719b85cffca13236762/addons/metadata.programs.xbmc4gamers/addon.xml)
  declares GPL-2.0-or-later and Python 2.7.18. Its program metadata and artwork
  conventions informed the local import. [Redux license terms](https://github.com/antonic901/xbmc4xbox-redux/blob/7ef0a978c084cf60195f1719b85cffca13236762/LICENSE.md).
- [Brick & Mortal v1.0](https://github.com/kooscode/brick_and_mortal/blob/23379cb944a44d1849f4c04f256160a46cf9b73c/LICENSE)
  by kooscode uses the Unlicense. The Xbox recipe builds on Zach Leahan's
  4f9b30bfc4. [Neverball v0.2.0-alpha.2](https://github.com/ZacharyLeahan/neverball-nxdk/blob/d87440ae545a49711b73697eac513a4336fec891/LICENSE.md)
  credits the Neverball project, GPL-2.0-or-later with separate library and
  asset terms. The [Super Mario War Xbox v0.4.5 port](https://github.com/ZacharyLeahan/supermariowar-xbox/tree/46779f1bb5bd0cf5c2b9384b2812739205614464)
  supplies the update fixture. No blanket redistribution license was established
  for that release. The binary downloads stay with their publishers.
- Team Kodi supplies Estuary. The port's classic MilkDrop engine uses
  [projectM at 51d5e17](https://github.com/projectM-visualizer/projectm/blob/51d5e1720b83b77e2ca9d5781bcd871971aa8566/LICENSE.txt)
  with an LGPL v2.1 license file. See the radio, weather and sound sections
  for provider and resource credits.

## Finding and managing Xbox add-ons

From Home use the gear → Add-ons → Xbox add-ons. Highlight an entry for its
summary, A to open it or White → About and requirements for setup or release notes.
Use White → Hide from Xbox add-ons to remove a built-in shortcut in the current
profile. Manage shortcuts → White → Show in Xbox add-ons restores it. This only
changes the menu. The nine tools ship in Kodi and update with the dashboard.
Games and appearance packs have separate install and removal actions.

On a 128 MiB Xbox with build
`51039e86421a0d759613c80e66e626e7fcbfdd9356a0deb49f4318b39dfbfcc8`
the controller reached Get games through Settings, displayed the installed state,
version, size, repository and memory class for Brick & Mortal and opened
Neverball's scrollable notes with White. Hiding Controller shortcuts changed
14 items to 13 and wrote only the controller key. Restoring returned to 14.
On a 64 MiB guest the hidden entry survived a cold restart. Restoring cleared
the profile preference. One browser memory sample showed 9,322,496 free bytes.

### One Installed view

**Installed** lists catalog-managed games, verified profile packs and managed
Kodi interface sounds side by side. White opens details and A opens the
corresponding controls. Themes and visualizations now has an Estuary wide list.
Each row shows its status, including Download, Bundled, Installed, Enabled
and Restore. A backup stays available in the original catalog after removal.
Available game updates lists only managed games. New bundled resources
and pinned sound versions require a Kodi update.

On physical 128 MiB Xbox build
`ba1d9fd20a3c4335b7b678e8ee8941bd0fc20bed5eee6f702b829d914900a98e`,
the controller reached the eight-entry resource list. Restoring Nebula there
returned all seven files and the verified receipt. Installed displayed seven
packages with separate status labels. The previous build verified White
details, activation, disable and removal on this screen. A 64 MiB guest
installed Wood, enabled it, then disabled and removed it through Installed.
The view dropped from five to four entries and both files were absent.
After restarting with the wide list, the four rows and status labels remained,
with 9,056,256 bytes free at one sample.

Get games, Installed and Available game updates share the local covers
selected for the Games wall. Each screen looks up just the catalog paths in
the profile database. No scan or network request is started by scrolling.
Physical build
`9b60790d3bbcfc5635e4984c3585588a516a71e13d0b82269a921fc5c49db43a`
displayed Brick & Mortal and Neverball artwork in both Get games and
Installed. Super Mario War retained its default icon without an assigned cover.

## Version and storage regression checks

- **64 MiB xemu** installed Brick & Mortal from the live release. The 1,074,891-byte
  ZIP contained four entries. The host and installed 2,351,104-byte executable
  both hashed to `236112ceac0aed63b8f322ad674496aa0e2676400b5d52cc37d9d3fefd0a7836`.
  Play reached the Sunken Gardens demo and Start prompt. Disabling hid Play.
  Canceling removal kept the slot. Confirming moved the folder to the sibling
  `BrickAndMortal-removed`. Restore retained the hash and disabled state.
  Re-enabling returned Play. Removal reserves disk space for recovery.
- **128 MiB xemu** upgraded Super Mario War from a guest-only v0.4.4 feed
  to live v0.4.5. A TLS seeding failure and a canceled extraction left v0.4.4
  intact. After restart the update retained both executable hashes and
  unrelated files named release.zip, launcher.tmp and unpacking/keep.txt.
  Rollback restored v0.4.4. A truncated inactive executable prevented switching.
  A separate test changed the receipt while the dialog was open. This initially
  succeeded using stale data. After the fix the switch was refused, then
  succeeded with an intact receipt. No staging folders remained.
- **Low space**. A test-only volume provider reported zero free bytes. The
  128 MiB guest refused Brick & Mortal before download. The 64 MiB guest
  refused a 501-file disc and synthetic save backup without publishing either
  destination or changing live save bytes or backup history. This simulates a
  full volume. Host checks cover rounding, overflow, reserve and exact limits.

### Checking a damaged game

Choose **Installed → game → Verify installed launcher**. This checks the
receipt and executable only. For the current compatible version, Kodi offers
a repair if the launcher is missing or its SHA-256 is wrong. The matching
local ZIP takes precedence over the online release. Repair keeps a damaged
launcher as launcher.backup inside the version directory. An existing
backup blocks replacement. A missing receipt, different catalog release
or damaged game data requires separate investigation.

The physical Xbox verified Brick & Mortal v1.0 on
`17d77f19e01e928cdb1458cb7552ff68eb3f3b9a93eb78bdaaba9f09d9a4fe8b`.
Recovery used disposable xemu copies only. In 64 MiB the launcher was
absent. In 128 MiB it was truncated. Both declined without changes, then
restored the exact release executable from a local ZIP on confirmation.
The truncated bytes were retained. A subsequent invalid ZIP and an
existing backup each blocked repair. No staging folders remained.
The follow-up build showed Check launcher after a 64 MiB reboot, restored
the missing file again and passed re-verification on both memory classes.

## Verified offline game packages

Start in Settings → Add-ons → Xbox add-ons → Get games. Select a title and
read **Release notes and source**. Copy the original, unmodified archive
for that catalog version into the current profile's GamePackages folder.
Use `smw.zip`, `neverball.zip` or `brick_and_mortal.zip` as indicated.
Reopen the game and choose **Verify and install local ZIP**. A failed check
never silently retries online. The source ZIP stays in place. Allow room
for a separate verified copy and extracted files. This covers compiled
Xbox recipes only. It cannot install a general Kodi repository or Python ZIP.

The 128 MiB guest rejected a one-byte change to Brick & Mortal, then installed
the original ZIP without a network request. The launcher hash matched the
online result. The physical 128 MiB Xbox used an isolated QA build
`39eda2788c771d19a8b3be3910b17e6de14479260dd85e0bcc09b00fd1660611`.
Only the Super Mario War destination was redirected to a new QA directory
to avoid both existing installations. The QA profile used the earlier and
current catalog entries across a restart. The test never launched this game.

The Xbox downloaded v0.4.4 from GitHub. Available game updates listed v0.4.5.
A one-byte edit to its 45,296,028-byte ZIP failed SHA-256. Canceling during
the next verification restored the list. In both cases FTP readback showed
the original v0.4.4 launcher and zero leftover staging directories after
returning to the browser. The valid local update and Switch back to v0.4.4
exchanged active and previous receipts. Both launchers matched their releases. A separate directory walk matched
all 2,982 file names and sizes, including the receipts.

| Release | SHA-256 of default.xbe |
| --- | --- |
| v0.4.4 | `d09d600559b96cb878bcc2ad25a0b773b86efd122fabb3a4c1d25fce94451eb8` |
| v0.4.5 | `1aefd9c0267bbc246ce2ea09d4d630a0a1e236fd1f1309aec79785b1b8c947d5` |

The subsequent build moves checksum error reporting until after scratch
cleanup and shares the offline instructions with the White details panel.
These two changes were made after the isolated Xbox update test.

## Install checks on 14 December 2026

XODK 0.1.14, Estuary, disposable xemu disks. Tests used Kodi input actions over
loopback, the shipped CA bundle and the normal HTTPS release hosts. The Home
shortcut used to open the browser existed only on the guest disk.

- **128 MiB**. Add-ons → Xbox add-ons → Get games opened Neverball's release
  details. Cancel returned to the game row. Confirming a second time downloaded
  v0.2.0-alpha.2. The resulting active and verified archive receipts matched
  the catalog. An independent SHA-256 over the installed default.xbe matched
  the catalog's executable digest. Reopening offered Play. Manual refresh read
  the catalog from main.
- **64 MiB**. Neverball showed its 128 MiB requirement with no installation
  action. Two guest boots reported a TLS random initialization error on Super
  Mario War. A third boot with the same binary succeeded without relaxing TLS.
  Cancel during extraction returned to the game row and left the managed folder
  empty. The retry installed v0.4.5. An independent readback of default.xbe matched the catalog SHA-256 and the menu offered Play.
- **Limits**. A damaged active slot and a truncated rollback executable are
  different from a corrupt network download. See the separate storage checks above.
  The browser manages standalone game slots only. External installations stay
  outside its management. Old slots without executable receipts are eligible for
  rollback only if the bundled catalog still identifies their original archive.

## Whole-library artwork checks

On the 64 MiB guest, a 967-game index with 966 thumbnails and no previews
produced one match for a synthetic video clip. A second pass with a new cover
for the uncovered game showed two exact matches. Preview exact matches showed
the correct thumbnail. Applying both wrote exactly one row each in covers
and choices in GamePreviewChoices.db. The wall displayed the new image and
played the two-second test pattern on focus. A substitute cover for an already
covered title and an image for an absent title were ignored. These checks used
generated assets in the XBMC-Emustation media layout. No personal game files
or online metadata requests were needed.

On the 128 MiB guest a local JSON Lines pack pointed at Team Kodi's Estuary
icon (xbmc/xbmc a3a448d26b8d560a65655dab2cd122994dc4e146), as a disposable
Neverball thumbnail fixture. A deliberately incorrect SHA-256 failed. The
corrected pack downloaded one 47,381 byte file. Preview showed the icon.
Apply changed coverage from 966 to 967 and a separate FTP readback matched
the original bytes and one database assignment. No test artwork ships.
Custom downloads require an index. Two homebrew title images have built-in recipes. See [authoring and trust](GAMES-ARTWORK.md#fetch-missing-assets-from-a-verified-pack).

### Physical online artwork checks

The physical 128 MiB Xbox rejected a deliberately incorrect digest for
Team Kodi's public Estuary icon with no cache file or change to the two
existing assignments. The corrected pack downloaded all 47,381 bytes, still
without changing assignments. Preview and explicit confirmation created
one assignment on Pack Demo, a synthetic title. The wall displayed the icon.

Build `fead61109d7ecf7c29c32b5ff023a0fbec8fcf1363ca2c4cf64f333b37b313ca`
then offered the [homebrew title images](GAMES-ARTWORK.md#get-homebrew-title-images).
FTP readback matched both published JPEGs, 236,118 and 45,588 bytes. Preview
showed both. Apply raised the thumbnail count from three to five, removed
the starter prompt and displayed both on the Xbox wall. On 128 MiB xemu an
existing Neverball choice was skipped. Only Brick & Mortal appeared in
Preview exact matches. No library entries were transmitted to a search service.

## Controller shortcuts

On a **physical 128 MiB Xbox**, the existing QA installation used a disposable
profile, the normal Settings → Add-ons path and an XID virtual controller.
A saved Black shortcut survived restart but initially did nothing. Two causes
were confirmed. XODK 0.1.14 exposes SDL3 joystick button 10 for Black and 9
for White, while Kodi used older button positions. The Xbox application also
omitted upstream Omega's built-in action dispatch. After the button fix, a
diagnostic build recorded Kodi key 260, action 122 on Home with no window
change. The Xbox port now dispatches only the editor's permitted window commands
after window handling, following Team Kodi's CApplication::OnAction.

With the diagnostic logging removed, build
`568a0eff36f46f6063cac8494da7fe3bdebed509184749619d1fd1cc608ab5e4`
opened Add-ons on Black after a relaunch. Cam Link confirmed the active window.
Canceling Restore kept the overlay. Confirmation cleared all 20 entries.
The physical Back input returned to Home and Black no longer opened Add-ons.
On build
`0f103fbbb644262a639f31b0be0c0a1295acadb0a3296d4b19daf734538de1b8`,
all five Home inputs were assigned together. Black opened Xbox add-ons, White
opened Get games, Y opened Favorites, Start opened Weather and left stick click
opened File manager. All five worked a second time after reboot using XID.
The first ten action indexes retain their original encoding. Six new entries
use A through F. The host test checks all 256 byte values for a 16-action list.
Restore all cleared the 20 positions. A second test assigned Black to System
information separately on Games, Videos and Music. Black left Home unchanged,
opened System information from each of the other three windows and B returned
to each source window. Videos used a test-only link to the file browser.
A final restore cleared all 20 positions. This samples every input and screen,
without claiming every possible combination or a change to emulator controls.

In Add-ons → Xbox add-ons → Controller shortcuts, select Home, Games, Videos,
Music, Full-screen video or Music visualization. Choose Black, White, Y, Start or left stick click. The action list
includes **Use existing keymap** to clear a single override. **Restore all**
clears the current profile's overrides. The custom choices live in the
xbox-shortcuts.dat file. Kodi overlays its allowed commands after
normal XML keymap loading. A bad length, version or index disables the entire
overlay. No XML or console-wide controller settings change.

**Playback shortcuts.** On physical Xbox build
`5ae0f84f56b3982730ee7aee1a41f2d48df9de75535162d679bcf8eca7d8ae3d`,
Black opened Subtitle settings during Clockwork and the MilkDrop preset list
during a live station. After reboot the same button still opened Subtitle
settings. Restore all cleared both bindings. The editor keeps the original
24-byte XKS1 format for browsing alone. The first playback shortcut adds ten
positions in XKS2, five per screen. Restoring them returns to XKS1 without
discarding library shortcuts. The host regression checks both formats,
truncation and unexpected command bytes.

On the 64 MiB xemu guest, declining Home → Black → Add-ons created no file.
Accepting wrote exactly one override and the normal Kodi input manager
returned ActivateWindow(AddonBrowser). The assignment remained after an
emulated reset and relaunch. Restore all left 20 inherited positions and the
Home button list showed Black as unassigned again. Both previous media choices
survived the reboot. This covers the editor via Kodi input actions, not a USB
button press. Editing arbitrary keys, global macros and long presses is outside
this first implementation.

## Internet radio

**Xbox add-ons → Internet radio** lists popular stations, genres and station or country
search through the [Radio Browser API](https://docs.radio-browser.info/).
This sends the search term to its de1 mirror. Select a station to contact
the listed host. For personal stations place a UTF-8 radio.m3u file in the
current profile, up to 64 KiB and 100 entries. Use one direct HTTPS MP3 URL
per line with an optional #EXTINF:-1,Station name line immediately before it.
Use public streams only. Do not store account tokens in playlists. Currently
the reader accepts named hosts on port 443, audio/mpeg and a continuous stream
without redirects, chunk framing or interleaved ICY metadata. The 128 KiB
buffer has no time shifting or seeking. Pausing too long can drop the stream.

With XODK 0.1.14, xemu opened Radio Browser's popular list and two individual
listening links from [SomaFM Groove Salad](https://somafm.com/groovesalad/directstreamlinks.html)
and [Drone Zone](https://somafm.com/dronezone/directstreamlinks.html) on a
disposable profile. Neither recordings nor station URLs ship in this fork.
The 128 MiB run decoded 1,304,576 and 1,319,936 PCM frames, respectively.
Pause and resume returned the expected speed and Stop cleared active players.
An invalid host showed a DNS error. On an incomplete guest installation the
original renderer went blank. Removing a preset on a refreshed guest now
shows both live level meters. With presets present, Drone Zone rendered
MilkDrop on both RAM sizes. The 64 MiB guest reported 9,519,104 bytes free.
See separate HDMI checks below. Two 64 MiB restarts could not seed the SDK's
random generator and failed HTTPS closed. This remains a boot-dependent
blocker in xemu. No certificate or random-source checks were disabled.

**Favorites and discovery.** Select a result to listen or save it. Favorites
appear first. Select a favorite to listen or Remove a favorite to manage it.
Add a station accepts direct public URLs. Only permanent streams without query
parameters can be saved. Limit 24 per profile, written separately from a
user-provided radio.m3u. Use the latter for manual edits. A malformed
radio-favorites.m3u is left intact.

The 128 MiB physical build
`6fc199445f261a1c52b52ad5378bcb887c14c166624a95cb0a2b50c657175a6b`
listed Ambient streams, saved Groove Salad, then played the favorite with
Solar tide. Cam Link measured −18.7/−19.1 dBFS RMS. B stopped playback.
In 64 MiB xemu the same directory selection launched MilkDrop with 10,199,040
bytes free at one sample. Stop cleared the player. Canceling removal kept
the favorite and confirming removed it without removing the imported playlist.
RadioTest.cpp covers URL restrictions, size limits, M3U import and corrupt
preferences. The guest found stations in Canada and saved a typed HTTPS URL using Input.SendText.
Opening the nonexistent station produced a connection error. The physical
Xbox still listed the saved station after the next restart.

## Jellyfin

**Xbox add-ons → Jellyfin** accepts an IPv4 address on a private LAN or
tailnet and an optional port (8096 by default). Use only on a trusted network.
This client uses HTTP. The server address is saved in jellyfin-server.txt
in the current profile. A prompt warns before connecting. Approve the code
in an existing [Quick Connect](https://jellyfin.org/docs/general/server/quick-connect/)
client and select Yes on the Xbox. The Xbox keeps the session token in memory.
Sign out explicitly to revoke the session. After restarting Kodi, pair again.
The same Kodi profile and Jellyfin account can resume using the local video
database. No remote progress sync, server transcoding, reverse proxy paths or
HTTPS support yet. This is a native direct-play client inspired by JellyCon.
See the [Jellyfin OpenAPI](https://api.jellyfin.org/openapi/jellyfin-openapi-stable.json).

In 128 MiB xemu, Jellyfin 12.4 served two generated MP4s from a loopback-only
fixture. Quick Connect, All videos and 320×240 H.264/AAC streaming worked.
A Player.Seek to 65% reached 3:57 on the six-minute file. Kodi saved 238.11
seconds. After a guest reset and new approval the picker offered 3:58 and
playback measured 4:00.179 roughly two seconds after selecting Resume.
The local video database and Kodi log contained the stable opaque playback
path. Searches for the server address, authorization header, token key and
Quick Connect secret parameter were negative. Sign out returned to the browser.
The Xbox player’s existing codec and resolution limits apply. Unsupported
entries are labeled. Long-form resume follows the Kodi ignore thresholds.

**TV shows and summaries.** All videos includes episodes. TV shows opens
series → season → episode. Listings use Estuary's detailed chooser and show
the server overview, or the supported format if no synopsis was supplied.
Search includes episodes. Recently added sorts by creation date on the server.
The chooser fetches 12 records at a time. When the server advertises a
primary image, Kodi requests a JPEG at up to 144 × 180. It checks the file
size (64 KiB maximum) and frame dimensions before display. The page stops
starting image requests after three seconds. Missing or unusable images and
low scratch space fall back to generic icons. Leaving the page drops its
temporary files.

**Poster regression.** Build
`6831a39000fd929a5dfdad76a67d17a604d38404839e8f6244d02bed1e54044e`
on the physical 128 MiB Xbox and its 64 MiB xemu variant displayed a mixed
page of three generated movies with art and three episodes without it. The
physical Xbox offered Clockwork at 3:57 and played past the 4:01 mark.
The 64 MiB guest reported 10,240,000 free bytes in the chooser and 8,257,536
during Chromatic playback. Both clients returned HTTP 204 on logout and
left no page staging directories. No private library was connected.

Build `899dbaba186900134e452561c58a9fc7fd68b010bd9aa36b1920b3f292800f32`
on the 128 MiB Xbox and the corresponding 64 MiB guest used a non-admin
test user, three generated episodes across two seasons and local NFO files.
Internet metadata providers were disabled. On hardware, S02E01 and S01E01/02
showed the correct descriptions. Back kept Season 2 focused. Playback
stopped at 2:34 restarted at zero, matching Kodi's default three-minute
bookmark threshold. Stopping at 4:03 and reopening through All videos offered
4:03. Kodi reported 4:07.967 after resuming and Cam Link showed 4:08.250.
The guest streamed S01E02 with 8,441,856 free bytes in one sample. Search
found its 3:17 resume point and the player reached 3:22 five seconds later.
Recently added showed the three episodes first. Both sign-outs returned
HTTP 204. Checks for common authentication header and query markers in
both Kodi logs found none. The local test listeners were shut down.

## Disc installer

**Install Xbox disc image** accepts a local XDVDFS .iso or a byte-for-byte
split image. For the [numbered XISO layout](https://consolemods.org/wiki/Xbox%3APlaying_Game_Backups)
put Game.1.iso, Game.2.iso and any further parts together. Select the
first part. The picker filters the .iso suffix itself because a wildcard
on the physical Xbox omitted multi-dot filenames. Kodi opens up to nine
consecutive parts as one stream. It rejects gaps, empty parts and invalid
extents. There is no combined temporary ISO. Unnumbered discs keep their
original filenames. Select
one under DiscImages in your active profile or browse local drives. Choose
an unlocked Games source on E, F or G. Confirm the destination and size,
then choose whether to launch. The source is retained. Existing directories
are never merged. This implementation extracts the file tree directly.
It does not redistribute or depend on the embedded Cerbios attacher used
by Rocky5's [installer](https://github.com/Rocky5/XBMC4Gamers/tree/f99d9de56e861adc1c1eaec77f4bbb076b110e95/Mod%20Files/system/scripts/XBMC4Gamers%20Extras/XISO%20to%20HDD%20Installer).
No full retail dumps, CCI, non-ASCII names or images requiring
disc emulation. Each folder is limited to 4,096 entries, 16 nested levels
and 256 KiB of directory records. The disc limit is 65,536 entries.
Use trusted images only. File hashes check transfer integrity, not provenance.

In [the test directory](xodk/application/addons/tests), compile XisoBoot.cpp
as an XODK application and pass its XBE and a new directory to make_fixture.py
with extract-xiso on PATH. Compile XisoTest.cpp with C++17 and run it with
the generated Omega Test Disc.iso. The host reader accepted four files and
two folders and rejected corrupted descriptors, invalid offsets, a directory
cycle, unsafe names and truncation. Use a disposable guest or an isolated QA
folder on an idle test console. Launching this example writes ran.ok in
its own game directory and immediately reboots the Xbox.

**Split regression.** make_fixture.py also produces Boundary Disc.1.iso,
.2.iso and .3.iso split at bytes 65,537 and 136,781. The first cut divides
the XDVDFS volume descriptor. The host test spans three segments across
a 4 GiB boundary using virtual offsets. The generated disc used for console
testing was 1,769,472 bytes. No multi-gigabyte physical image was tested.

* 64 MiB xemu extracted the three parts, with 10,338,304 bytes free at
  the launch prompt. Every source part and extracted file matched. Launch
  produced ran.ok and rebooted into the test dashboard.
* Physical Xbox, 128 MiB,
  `4c0306b667926db50e02ef0d5e6306af9bc8bc1989431a58942e7440d2d9c5f3`.
  Parts 1 and 3 without part 2 failed before installation. Supplying the
  middle part produced one picker entry and a three-part confirmation.
  FTP verified the four extracted files against the originals and all
  three sources against the unsplit image before launch. Selecting Yes
  on the launch prompt ran the owned title. Its ran.ok marker contained
  the expected 23 bytes. Cam Link showed Play again after reboot. The
  active Home.xml matched the stable dashboard and both Tailscale and
  ngrok reported ready. This confirms the generated title only.

64 MiB xemu rejected Invalid.iso, installed all four files (1,204,504 bytes)
under the configured Games source, and launched the generated app. All files
matched by FTP readback before and after the boot marker appeared. Repeating
the install refused the conflict. A second disc with 501 files showed a
temporary directory during copy. Cancel removed that directory and left no
installed game. Both ISO sources still matched byte for byte. Interrupted
power can leave a KodiStage folder outside the library. Cleanup on the next
boot is not automatic.

## Save backups

Select a game and a slot in **Save backups**. Backup copies a recognized
SaveMeta.xbx slot into `E:\KodiSaveBackups` under a key derived from this
Kodi installation and profile. The game still uses the console's shared
`E:\UDATA`. A restore explicitly warns that all players will see the change.
Kodi retains the active slot as a recovery backup before the new one is
renamed into place. A reset between those two renames can require selecting
the recovery entry manually. Keep an independent copy before using this
on valuable saves. The profile lists are separate. FTP and File manager can still read other profiles’ files. Moving the installation or profile can change the key.

On disposable 64 MiB xemu storage, a UTF-16 save fixture under f00dca5e
included an empty folder, a zero-byte file and a nested binary. Backup
readback matched the original (SHA-256 prefix 6018a70f09e5). Removing one
byte from the backup blocked restore and left the altered live save intact
(803c69b561a0). The valid backup restored the first hash and preserved the
second as a separate recovery entry. The second Kodi profile initially saw
no backups and created a separate one. Returning to the original profile
showed its own two entries. Restoring the recovery entry and reversing that
operation reproduced both hashes. No console saves were used. Automatic
UDATA switching, TDATA, signed-save conversion and cloud sync are absent.

### Multiple slots and read-only verification

For a game with multiple supported slots, choose the last entry to back up
all its slots. Each verified slot is published separately. Cancellation,
a read failure or full storage leaves already completed backups available
and reports how many completed. **Check backups in this profile** validates
records against their files and directories without restoring or deleting
anything. An unreadable record and a mismatched digest are reported separately.

On physical Xbox build
`48b0bebf82e5eb5438a093304a29aa1b689b058dd6f05eff4470c6c42fc779d8`,
the primary QA profile first checked three backups. An additional generated
slot was then created under f00dca5e. Back up all saved two slots. A second
check found five valid backups, excluding the sixth in the other profile.
Independent FTP readback matched both originals and all six backup payloads.
On 64 MiB xemu the same two-slot action passed. A single-byte change in one
backup without changing its size produced one failure out of six. Restoring
the byte resulted in six passes. The two live fixture slots did not change.

## OpenSubtitles

In the video OSD select Subtitle settings → Download subtitle. The controller
can choose one of 13 languages, refine a title and review matching filenames.
Search asks before submitting the title and language. Download asks separately
before using any account quota. This does not automatically send file hashes,
paths or personal videos. Use [OpenSubtitles developer documentation](https://opensubtitles.tawk.help/article/getting-started)
for an application key. The active profile's opensubtitles.json takes an
api_key string and an optional token string. These are plaintext. Keep the
file out of source control and off untrusted FTP or shared installations.
There is no built-in key, account creation or password storage. Use Browse for
subtitle to open a local SRT without a key. The download cache is per profile
and video path. Only direct HTTPS provider links with usable SubRip text
up to 512 KiB are supported. No archive unpacking or automatic login.

The production 128 MiB build showed missing-key guidance. A separate xemu
test executable replaced only SubtitleTransport.cpp with
[the deterministic provider](xodk/application/addons/tests/SubtitleFixture.cpp).
Spanish returned no results. The English picker filtered a German result.
The generated six-minute MP4 showed the correct first, second and third cues
near 0:13, 1:14 and 4:50 after seeks. After restart the standard video OSD
rejected malformed SRT data and a lookalike host. Only the valid track
remained in the cache and it played without a key. No live API account
was used. The production build was reconfigured and checked for the real
API host and the absence of fixture strings.

### Saved tracks in the player

Downloaded tracks are available on replay in the ordinary subtitle selector.
Adjacent movie sidecars keep priority. The profile lookup hashes the original
video path and runs before any account check. Results display a language and
release ID. Changing a path or profile can change the set of available tracks.
A malformed account file blocks online search but does not block saved tracks.

Physical Xbox build
`43d917b458ba64ad9c03ccd9429c23d76c6b17d166c552f2f184c155eceaed55`
showed the saved English cue at 00:02.792 on reopening the generated clip
and listed en-31337 in Subtitle settings. After disabling captions, selecting
the saved entry with a deliberately malformed account file brought the cue
back at 00:35.917. Disabling captions, stopping and reopening the clip
kept them off while retaining the track in the selector. The test account
file was removed. No live provider request was made.

## Weather

Physical 128 MiB, build `ee7a3ebe80ec7d8d00bfc2f93010d3ba6e0bf0ecb4188acd80479fbecff6972a`.
Typed the test city London using Kodi Input.SendText and confirmed the
lookup and result using the virtual controller. Eight matches appeared.
London, England showed 55°F, overcast, 86% humidity, a 04:00 city time
stamp and seven daily cards. No personal location was used.

Xbox add-ons → Weather uses the [Open-Meteo forecast API](https://open-meteo.com/en/docs)
and its [GeoNames city search](https://open-meteo.com/en/docs/geocoding-api).
Credit Open-Meteo and GeoNames under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
This implementation maps WMO codes to Kodi icons and converts temperatures and
wind speeds to Kodi units. The free service is for non-commercial use.
The user confirms a city query and selects a result. Only explicit updates send
coordinates. The profile holds one atomic xbox-weather.json. The stamp is the
provider's current interval in city time, preserved across reads. Select the
conditions in Weather to refresh, add a city, switch between saved forecasts
or forget the current location. Keep up to three cities. Kodi's location
index selects the active one. Older one-city caches need no migration.

On the physical Xbox, build
`bc1fa09abdb1ecf82fc8aa43c8f2919c9ef000050abffd02a963a11c844cb48f`
kept the earlier London record while adding Sydney, New South Wales.
Sydney showed clear conditions at 92°F and seven daily cards. Switching
back to London showed the cached 55°F and the earlier city timestamp.
Both forecast hashes were unchanged across switches and Kodi saved area 2
after returning to Sydney. The network stayed connected. The 64 MiB guest
displayed the third of three seeded forecasts, deleted just that entry,
returned to the first and then switched to the second. The synthetic
values 30°C and 10°C displayed as 86°F and 50°F respectively.

Weather requires no GPS, account, background location lookup or Python interpreter.

On a 64 MiB xemu cold boot, London returned eight choices. London, England
displayed 55°F, overcast, 84% humidity and seven daily cards with 7,962,624
bytes free at one sample. A reboot and View saved forecast preserved 02:30
city time. A 128 MiB guest with a synthetic forecast refused an invalid CA,
retained its cache byte for byte, and cleared the city on confirmation. The
test restored its CA file. Earlier warm boots in both guests failed XODK
random initialization before geocoding. A cold boot worked without changing
TLS checks. A simulated trust failure is distinct from an unplugged network.

## Themes and visualizations

These are original GPL-2.0-or-later Xbox Omega resources for Team Kodi's
Estuary and the existing [classic projectM engine](https://github.com/projectM-visualizer/projectm/tree/51d5e1720b83b77e2ca9d5781bcd871971aa8566).
The profile installer compares each file with the bytes in the executable
before enabling or removing it. Unknown files remain untouched. No downloaded
code, shader plugins or third-party skins were tested.

Open Xbox add-ons → Themes and visualizations. Install a palette and try
Preview and enable. Revert or wait 15 seconds to return to the prior colors.
For a preset, play music, press Back and choose Preview with playing music.
Back ends a preview. To start with it in the normal rotation, enable it
with classic MilkDrop selected. Disable before removing a resource.

- 64 MiB xemu. Northern lights preview changed the focus to green. Timeout
  restored the usual blue. Confirming Ember changed the focus to orange and
  kept it across a reboot. Solar tide rendered animated amber waves over a
  generated MP3, with 8,073,216 bytes free in one sample. After enabling
  and restarting, the opening frames showed Solar tide again. Disabling Ember restored the blue focus.
  Removal left no installed palettes, presets or selection markers.
- 128 MiB xemu. Prism bloom rendered changing cyan and violet waves.
  Replacing the selected preset with invalid bytes on the disposable disk
  fell back to the stock Circles preset. The test restored the original file.
  These are Kodi action and screenshot checks. They do not measure frame
  rate, HDMI sound or physical controller behavior.

## Physical radio and resource checks

On the 128 MiB console the same build as the Black shortcut test refused an
offline.invalid playlist entry, then streamed Groove Salad and Drone Zone.
Cam Link stereo RMS over short PCM samples was −18.3/−18.5 dBFS and
−14.6/−14.1 dBFS respectively, versus digital silence idle. A paused and
resumed (speed 0 then 1). B stopped both streams and cleared active players.
Automatic MilkDrop started with Circles, then Solar tide after installation.

The Weather test build added Y for presets. The physical Back button now
returns to browsing. Profile keymaps can override these defaults. Choose a
preset to lock it for this listening session or resume automatic rotation.
A new song starts with the enabled profile preset. Solar tide survived a
relaunch. Choosing Orbits, canceling another choice and resuming rotation
worked. Audio continued in the browser (−17.2/−15.4 dBFS). Previewing Prism
bloom left omega-solar.milk selected. Ember reverted after timeout and kept
its orange accent after explicit confirmation. A subsequent 64 MiB xemu build
opened the same picker through Input.ContextMenu during a generated tone,
with 9,748,480 bytes free at one sample. Cancel kept Stereo lines selected.
Returning to Home left one player active. These memory samples are not peaks.

## Hardware storage checks

The physical test used a fresh title ID f00dca5e and save slot 00000001
with synthetic metadata, nested data, an empty folder and an empty file.
A backup of the original state (SHA-256 prefix 6018a70f09e5) matched a
separate readback. After changing the test bytes to 803c69b561a0, restore
returned the original and retained the modified version for recovery.

The title list originally showed mostly IDs. Seven sampled title metadata
files used TitleName while their slots used Name. Build
`ba4285e5d384de7c152d5cb37e5e490b195bb97b34b60a563ec8b5b4fab4f908`
resolved the retail names and sorted the chooser. It retained the Name fallback
for the synthetic title. The backup list displayed the game, slot and UTC time
after restart. Restoring the recovery snapshot returned 803c69b561a0 and
preserved 6018a70f09e5 in a new snapshot. Real save slots were never selected.

A second disposable Kodi profile on physical build
`7beeb0a50d0fa66472f5220894cfa8e6cc7b2a39c4ead2e75a51792ba2d81e4e`
reported no backups. It copied the same synthetic slot into its own folder.
The chooser then listed one entry. Restarting under the first profile
showed exactly its original three entries. The active slot and the second
profile's only payload both hashed to 803c69b561a0, while all three prior
payloads retained their hashes. The test harness selected profiles at boot.
No user profiles or saves were used.

The earlier ba4285e5d3 build rejected a zero-filled ISO. Canceling a generated XISO left
no destination. Confirming extracted four files under a QA-only Games source.
All 1,204,504 bytes matched the host by FTP. A duplicate install was refused.
The console retained Ember across relaunch. Its Tailscale and ngrok status
reported enabled and ready locally. This is not an external routing test.

## Physical media and downloader checks

On a 128 MiB Xbox, game media cancellation returned to the browser after
212 of 1,314 entries were shown as scanned. Build
`c8475fe3adceb9418a96cb169405ffe47c8c8ca630d9d354b46dbf09907bddbb`
offered a three-game Xbox subset. It matched the test cover and two-second
clip under the disposable profile's GameMedia/xbox directories. Preview
showed the generated cover. Apply saved one row each in covers and choices,
both for the extracted Omega Test Disc. Play → Xbox displayed the cover,
played the short test pattern on focus and restored the cover. A second
scan offered no duplicate repairs. The video row in the first review lacked
a picture. A subsequent 64 MiB build decoded a still for the page and the
individual candidate on a 969-entry guest. Back left no staging folder.

Get games downloaded Brick & Mortal v1.0 into a previously absent F drive
package folder. Disabling removed Play. Remove and keep backup retained
the full executable hash listed above, as did restoring the removed game.
The disabled marker persisted until Enable in Play was selected.

## Jellyfin and subtitle hardware regressions

**Physical 128 MiB Xbox.** A disposable Jellyfin instance served only
generated video to a non-admin test user through a temporary WAN-disabled
LAN test relay restricted to this console. The account used Quick Connect.
Chromatic showed controller 10-second seeking, but its on-screen clock repeated.
A second six-minute clip used a continuous counter at 24 fps. Searching
Clockwork, playing and seeking to 61% produced 03:43.542 on the image
after about four seconds. Pause landed at 03:52.333. Stop and Sign out
returned to the browser. After restarting into 314efa36f3, reconnecting and
approving again, All videos offered Resume at 3:52. The captured frame read
03:55.125 and the HDMI frame shortly afterward read 03:56.583. Logout returned
HTTP 204. MyVideos131.db held the opaque path. That database and the current
and previous Kodi logs had no matching test endpoint, authorization header,
token or Quick Connect secret parameter markers. Both temporary listeners
were stopped. Direct HTTP on a trusted LAN remains a requirement.

On that same build, with no account key, opening OpenSubtitles showed setup
guidance. A seeded SRT in the QA profile cache appeared in the video controls
under Subtitle settings → Download subtitle. Selecting it displayed each
expected cue at 00:59.542, 02:55.625 and 05:05.250. The last two followed
seeks. These observations do not establish a live provider download.

Remote Stop with the video controls open initially returned to Home with
an active overlay. The Xbox fullscreen window now closes internal modal
dialogs during deinitialization, following Team Kodi's
CGUIWindowFullScreen. Physical build
`dbed5391439e166844fe89d15689a6f5c39c137520f7539ca321a71db8897f2f`
closed both the subtitle settings and OSD on remote Stop. A subsequent
D-pad press moved Home focus without an extra Back press.
Reaching the end of the clip with playback controls visible also returned
to Home without a stuck overlay.

## Local Xbox Artwork Installer interoperability

[Rocky5's launcher](https://github.com/Rocky5/XBMC4Gamers/blob/f99d9de56e861adc1c1eaec77f4bbb076b110e95/Mod%20Files/system/scripts/XBMC4Gamers%20Extras/Run%20Artwork%20Installer/resources/lib/default.py)
and the installed index supplied the layout reference. No script, archive or
third-party artwork ships with this implementation. See [usage](GAMES-ARTWORK.md).

Physical 128 MiB build
`8688c0d6bc421c849af0bf1bb1f9fc2d9ff4e5d6a07cda2f5e8e86fdc2198845`
recognized the installed 1,170-entry index. A disposable test launcher with
an explicit title ID override had no cover or clip. One scan found both.
The copied 20,389-byte JPG and 2,001,616-byte MP4 matched the original ZIP
members byte for byte. The QA database gained exactly one cover and one
preview assignment, retaining the previous pair. The Games wall showed the
cover followed by motion. The test game still contained only its two input
files. The clip's initial black frame was a poor still for review.

64 MiB xemu with 970 games saw two regions for the same synthetic ID,
offered manual thumbnail review and left assignments unchanged on Back.
Verified media remained cached as disclosed at the confirmation prompt.

Physical follow-up build
`3a1af4b8be73278458db233ec1ebc0b0ea1944213a5b977a8009efffa40cbb8f`
showed the running entry count. B at about 935 entries returned to the browser.
The old SQLite generation, 1,317 games and 1,364 paths survived. Retrying
published a new generation and the same counts. The same archive now showed
a gameplay frame next to its poster, using a forward keyframe seek out of
the fade. The 256×192 JPEG changed from mean RGB (1, 1, 1) to (88, 83, 49).
There is a bounded fallback to the first frame for unseekable or dark clips.

### Imported preview audio

Physical 128 MiB build
`19b5add041812fe6ba7b7ddd0caaf54a259710788db717bfa3e0c341888a8a31`
includes Zach Leahan's Games wall audio work from 13cfc273e4, integrated
with silent probe and still extraction. Highlighting the QA entry on the
wall played the H.264/AAC clip from the installer. The six-second Cam Link
sample measured RMS −20.8 and −18.4 dBFS. Moving to a tile without a clip
measured −81.6 and −90.3 dBFS. Separate HDMI frames showed motion.
On a 64 MiB guest, a generated 320×240 24 fps H.264/AAC clip rendered
on a 970-game wall. Kodi logged the 44.1 kHz audio device opening.
Available memory ranged from 7,266,304 to 7,663,616 bytes in three samples.
This is neither an HDMI measurement on 64 MiB nor a long-run memory test.

## Menu sound packs

Under Themes and visualizations install Glass or Wood, then choose Preview
and enable. Try Left and Right before choosing Keep. Revert or wait 15
seconds to keep your previous selection. Disable before removing. Kodi's
interface sound mode, volume, mute and passthrough checks still apply.
The packs select original synthesized stereo cues for cursor, confirm,
back and notifications. Other cues still come from the active sound skin.
There are no redistributed sound samples or changes to Xbox system audio.

Physical 128 MiB build
`7beeb0a50d0fa66472f5220894cfa8e6cc7b2a39c4ead2e75a51792ba2d81e4e`
showed both packs. The stock cursor's dominant frequency was about 1,610 Hz.
Cam Link captured 880 Hz during the Glass preview. Timeout left the pack
installed and no selection marker. Keep wrote the correct marker and 880 Hz
returned after reboot. Disabling restored both 1,610 Hz taps. Removing
Glass cleared the resource. On 64 MiB xemu, Wood survived reboot and disabling
and removing it cleared both marker and resource.

### Downloading real Kodi UI sound resources

From **Themes and visualizations**, choose
[Bursting Bubbles 1.0.0 by Team Kodi](https://github.com/xbmc/repo-resources/tree/5f51d055b71771ff010a2d147fed4b73445d0a4a/resource.uisounds.bursting-bubbles)
or [Nebula UI Sounds 1.0.1 by takoi / Tgx](https://github.com/xbmc/repo-resources/tree/5f51d055b71771ff010a2d147fed4b73445d0a4a/resource.uisounds.nebula).
The [Omega mirror](https://mirrors.kodi.tv/addons/omega/) ZIPs were compared
file by file against these source revisions. Neither package declares a license
in addon.xml. Only metadata and checksums ship here. Download uses the direct
RWTH Aachen mirror over HTTPS. For offline use put the original ZIP in the
current profile's SoundPackages directory as `bursting-bubbles.zip` or
`nebula.zip`. A local file takes precedence, including when corrupt.

Installation requires the pinned size and SHA-256, extracts only known files
into staging, checks their hashes and publishes to the home add-ons directory.
Kodi scans the new resource and leaves it disabled by default. **Enable in Kodi
and preview** enables the resource in the Kodi manager. The 15-second timer
reverts the profile sound choice only. **Disable in this profile** clears that
choice. Removal moves a verified folder to SoundBackups for offline restoration
and affects every profile. Restore registers the pack again. External or
modified folders are left alone.

* Physical 128 MiB Xbox, build `bf8896a1f4c3` downloaded Nebula and registered
  it disabled. After the enable fix in
  `24c17afca99fc1659de12fa8c872bf9952b58b7a41828c99a9df337c210a79e1`,
  the selection timed out without writing a preference. Keep produced 1380 Hz
  cursor peaks on Cam Link both before and after restarting Kodi. Disable
  restored 1610 Hz. Removal cleared the database entry. Restore registered it
  disabled again. FTP matched all seven files and receipt at each location.
  This reboot also restored Sydney's saved forecast and city selection.
* 64 MiB xemu downloaded Bursting Bubbles, matched all four files, enabled it
  and saved the profile choice with 11,038,720 bytes free in the browser.
  A one-byte change in the local Nebula ZIP was rejected with no installation.
  The correct local ZIP installed with all seven files verified.

## Builds and regression results

Tests ran overnight on December 14–15, 2026. The starting point was
`origin/main` at `16a734e8ca824c5262a2ca59643116a97af522c7`.
The last application revision tested was
`702feb896b9bf4ccea90e6144e08b3e30668657b`. Later documentation edits
do not change the application.

| Target | XBE SHA-256 | Test boundary |
| --- | --- | --- |
| Physical 128 MiB | `4c0306b667926db50e02ef0d5e6306af9bc8bc1989431a58942e7440d2d9c5f3` | Last isolated hardware build, split-disc workflow at 41907a47c0. Earlier hardware tests used the builds listed with each feature. |
| xemu 64 MiB | `78c7b433dd22552a1d740b2fffe5c61646ddce57612fd3bcd3a3ce5636bef1d2` | Final application, cold boot and browser checks. |
| xemu 128 MiB | `cd8adee7d57e5e070f28f1c369fd5a0c1dd67ceec46f9bb00fd8121eeb3c2f84` | Final application, cold boot, local version switching and browser checks. |

XODK 0.1.14 and LLVM 21.1.8 built the Release application from a fresh
build directory. The 940-step build reused cached FFmpeg and SSH libraries
from the 0.1.11 build environment. The last change recompiled NativePorts
and relinked. Both executables passed import checks. Each is 21,590,016
bytes. Only the memory flag byte at offset 0x124 differs. Guest readback
matched the packaged files. Test shortcuts lived on disposable guest disks.

### Catalog and rollback

The refresh action reads the [main release catalog](https://raw.githubusercontent.com/ZacharyLeahan/xbmc-nxdk/refs/heads/main/xbox/xodk/application/nativeports/releases.json).
On December 15, main had revision 2. [Embedded revision 3](xodk/application/nativeports/releases.json)
also contains Brick & Mortal. A final 64 MiB guest reported the newer
local catalog and kept it. Get games covers Brick & Mortal, Super Mario War
and Neverball. Play retains the separate Snowboard Kids 2 launcher, which
requires a matching local cartridge image.

In the final 128 MiB guest, rolling back Super Mario War to v0.4.4 offered
**Use v0.4.5 from disk**. Cancel kept v0.4.4. Confirming switched to v0.4.5
without another download. Switching back returned to v0.4.4. Both launcher
hashes and the active and previous receipts matched at each step. These
menu changes and clearer HTTPS startup errors still need a physical retest.

Earlier guests rejected a malformed CA file or failed random initialization
on some boots. Restoring the CA file or starting again with unchanged
verification requirements allowed successful refreshes. No SDK cause is
established. Keep the last good list and fail closed on connection errors.

### Navigation under sustained use

The [guest runner](#repeatable-xemu-navigation-check) opened Get games,
Themes and visualizations, Installed, Available game updates and Manage
shortcuts in that order. Each guest passed all 25 page visits in five
rounds plus White and Back on all nine tools. All 72 saved images per
guest matched the corresponding first-round crops at the test threshold,
including every selection after Back. The comparison excludes the clock
and hints. This measures visible stability under Kodi actions. It cannot
establish a physical controller response time.

| xemu | Starting Home free bytes | Lowest sampled browser free bytes | Ending Home free bytes |
| --- | ---: | ---: | ---: |
| 64 MiB | 10,362,880 | 10,305,536 | 10,305,536 |
| 128 MiB | 65,056,768 | 63,574,016 | 64,618,496 |

Longer concurrent runs stopped before ten rounds. The first pair recorded
21 and 11 completed pages respectively. The second pair recorded 44 and 38.
On that second attempt the 64 MiB screenshot request and 128 MiB section
open each timed out waiting for HTTP response headers after 20 seconds.
Both dashboards responded again. These are failed runs. The timing alone
cannot distinguish a guest stall from a host or forwarding problem.

For diagnosis, a test-only copy timed each response, allowed 65 seconds
per request and ran one guest at a time. It did not retry actions. The
first 128 MiB attempt lost the HTTP connection during a screenshot after
32 completed pages. A fresh status call found window 10040 open with
65,679,360 bytes free. The next attempt used a cold boot and the same XBE.

| Guest and run | Pages | Responses | Median | 95th percentile | Slowest | Minimum browser bytes free |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 64 MiB, one active runner | 50/50 | 504 | 47 ms | 469 ms | 1,578 ms | 9,580,544 |
| 128 MiB, one active runner after cold boot | 50/50 | 504 | 32 ms | 454 ms | 1,515 ms | 61,530,112 |

Both completed runs used ten rounds. All 117 captured crops in each matched
the corresponding reference crop at the test threshold. None of those
1,008 requests needed the extended timeout. Times include the host and
the xemu port forward. They do not measure button-to-HDMI latency.

### Final concurrent check

Both guests then cold-booted again and passed ten rounds together with
the unmodified runner and its original 20-second timeout. Each run verified
the installed XBE by readback. All nine shortcuts opened and dismissed
their dialogs. All 117 saved crops per guest matched the first five-round
reference at the test threshold. The guest Home files matched their
pre-test copies after the runner exited.

| Guest | Pages | Home free bytes at start | Lowest browser bytes free | Home free bytes at end |
| --- | ---: | ---: | ---: | ---: |
| 64 MiB | 50/50 | 8,982,528 | 8,978,432 | 10,493,952 |
| 128 MiB | 50/50 | 61,530,112 | 61,526,016 | 64,618,496 |

These runs do not reproduce the earlier disconnects consistently. For
follow-up, time the HTTP accept, screenshot and reply separately, then
compare the same page sequence with a direct LAN connection to a test
console. Keep timeouts visible and do not replay a controller action after
an ambiguous response. Measured free memory varied by boot and page.
No physical 64 MiB test or long-term memory guarantee follows from these
samples.

## Repeatable host checks

Run `python xbox/tools/test_addons.py` with Python 3.11+ and g++ or
clang++ supporting C++20. This works offline in a temporary directory.
Use `--ffmpeg-include PATH` for the optional preview audio test and
`--disc PATH` to use the generated four-file XISO instead of a non-bootable
parser fixture. Both fixture variants passed on Windows with MinGW, including
the catalog, media pack, artwork, sound, radio, storage and preview audio
checks. The final run passed each set of ten checks with a 773-byte
payload in the parser fixture and 1,204,504 bytes in the boot fixture.
Three emulator launch-rule tests passed. The release verifier accepted all
1,487 Super Mario War v0.4.5 entries and all four Brick & Mortal v1.0 entries.
These tests cannot establish dashboard boot, service availability,
controller behavior or decoder performance.

The [Xbox checks workflow](../.github/workflows/xbox-addons.yml) runs on
this fork for Xbox path changes targeting main, pushes to main and manual
dispatch. It installs FFmpeg development headers and checks the synthetic
disc, preview conversion and emulator handoffs. It requires no media, SDK,
console or deployment credentials. Locally, actionlint 1.7.12 accepted the
workflow. A hosted Actions run has not been performed.

## Repeatable xemu navigation check

Use Python 3.11+ and Pillow on a disposable English Estuary guest. The runner
only connects to loopback. Use a local-only xemu port forward to guest
10.0.2.15 port 8080. Enable the guest's HTTP and MCP services, HTTP
authentication and a temporary user called test. Set KODI_QA_PASSWORD in the
test process environment. Keep real credentials out of these fixtures.

1. Run `python xbox/tools/test_addon_guest.py make-home STAGED_HOME_XML TEST_HOME_XML`
   using the staged Xbox skin. Install that copy as the disposable guest's
   Estuary Home.xml only. It adds five QA links. Never ship that copy.
2. Start at Home without a player, transfers or dialogs. Run
   `python xbox/tools/test_addon_guest.py run --port 48623 --ram 64 --rounds 2 --out xbox/build/check64`
   or supply the port and memory of a different xemu instance. Use a new
   output folder. Restore the original test skin after the run.
3. Inspect the PNGs. The test checks RAM, visible frame changes, the add-on
   browser window, the context menu, Back and Home. It records free bytes in
   report.json. Pixel differences do not assert specific labels or USB input.

The first round also opens Manage shortcuts. For each of the nine tools,
the test records the row, opens White, checks that a dialog appeared, then
uses Back and compares the restored selection with the original. It never
selects the action. In 128 MiB xemu this passed for all nine, including
the hidden-tool management screen. Inspect the physical tests above for
evidence of actual installation and playback.

The first run detected an explicit shortcut starting on the parent folder.
Omega's window state restoration had replaced the initial focus. The Xbox
browser now selects the first entry after window initialization. After
rebuilding, two rounds on each guest passed catalog, resources, installed
and updates. The lowest browser samples were 9,039,872 bytes free on
64 MiB xemu and 61,526,016 on 128 MiB xemu. Physical 128 MiB build
`3dcd3e58ba9ab883998fef442788e5ddfd7e5a02bd1b12aa4a73eeac91a05e22`
opened Get games focused on Brick & Mortal. White immediately offered
Manage game and About and requirements.
