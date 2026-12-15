# Xbox add-on parity

The target is an end-to-end controller workflow on the original Xbox. A catalog entry,
an installed ZIP or a passing desktop test alone cannot establish that result.
The starting point is [Omega 16a734e](https://github.com/ZacharyLeahan/xbmc-nxdk/commit/16a734e8ca824c5262a2ca59643116a97af522c7).
The Xbox target compiles Kodi's browser, installer, database and add-on dialogs. It
stages Python metadata, but the target source list lacks a Python interpreter and
invoker. All ten non-library entries in the audited Xodi feed require xbmc.python.
Use native equivalents or compatible resources until a runtime is verified.

## Acceptance matrix

| Feature | Reference | Controller acceptance test | Evidence so far |
| --- | --- | --- | --- |
| Downloader | XBMC4Gamers URLDownloader | Find a compatible app, inspect author, source, size and version, verify its download, install, update, roll back and launch. Reject a damaged payload. | Partial in xemu. See the install checks below. |
| Game artwork | Artwork Installer and Redux XBMC4Gamers scraper | Scan only installed games, preview and fill missing art and previews. Keep user replacements. Reopen Games and verify. | Local pack repair passed in 64 MiB xemu. See the fixture below. |
| Controller mapper | Xodi script.keymap | Remap one shortcut, test after restart, then restore it. Keep Back and a recovery route usable throughout. | Save, cancel, restart and restore tested in 64 MiB xemu. Physical button dispatch pending. |
| Radio | FMstream and SHOUTcast | Play two live stations, hear audio, see MilkDrop, stop cleanly and handle an offline station. | Open |
| Jellyfin | JellyCon | Connect to a test server, browse, play, seek and resume after restart. Never log credentials. | Open |
| XISO | Rocky5 XISO installer | Inspect a generated fixture, check free space, install to a new folder, launch and cancel a second install without partial content. | Open |
| Save manager | XBMC4Gamers profiles | Back up and restore a disposable save with matching hashes. Switch two test profiles and verify isolation. | Open |
| Subtitles | OpenSubtitles | Choose language, preview results, load a matching subtitle and verify timing. Handle no results and unavailable login. | Open |
| Weather | Gismeteo and Redux weather | Choose a location, show current conditions and forecast, then show the last refresh time offline. | Open |
| Appearance | Estuary resources and Xbox visualizers | Preview, enable and revert a compatible sound, theme or visualization pack. Verify persistence and removal. | Open |

For each package test, record the build, console RAM, target, input, expected and
observed behavior. Repeat with no network, insufficient storage, a canceled transfer
and a restart. Keep fixtures separate from user data. Record limited-memory and
128 MiB runs separately.

## References and credits

- [Team Xodi's Omega catalog](https://github.com/xbmc4xbox/repository.xodi.org/blob/e50b2b4dae55bc0521e95b79f59d5b99cf310147/omega/zips/addons.xml)
  supplies the package names, versions, dependencies and license labels below.
  The feed contains FMstream 1.0.1 (antonic901), SHOUTcast 2.5.0 (Tristan Fischer
  and enen92), JellyCon 0.8.3 (Jellyfin Contributors), XISO Installer 1.0.0
  (Rocky5) and OpenSubtitles 5.0.16 (amet and opensubtitles), all marked GPL v2.
  Keymap 1.1.3 (takoi and pkscout) and Gismeteo 0.6.4 (vl.maksime) are GPL v3.
- [Rocky5's XBMC4Gamers scripts](https://github.com/Rocky5/XBMC4Gamers/tree/f99d9de56e861adc1c1eaec77f4bbb076b110e95/Mod%20Files/system/scripts)
  provide the downloader, artwork and profile references.
- [Redux](https://github.com/antonic901/xbmc4xbox-redux/tree/7ef0a978c084cf60195f1719b85cffca13236762/addons)
  includes Nikola Antonic's XBMC4Gamers scraper and Team Xodi's repository definition.
  These are behavior references. This audit imports no third-party scripts or assets.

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
- **Still to check**. Launch and return, a second published version and rollback,
  damaged downloads, insufficient disk space and physical controller behavior.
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
This requires an index from a pack author. There is no bundled online
artwork collection. See [authoring and trust](GAMES-ARTWORK.md#fetch-missing-assets-from-a-verified-pack).

## Controller shortcuts

In Add-ons → Xbox add-ons → Controller shortcuts, select Home, Games, Videos
or Music. Choose Black, White, Y, Start or left stick click. The action list
includes **Use existing keymap** to clear a single override. **Restore all**
clears the current profile's overrides. The custom choices live in the
24-byte xbox-shortcuts.dat file. Kodi overlays its allowed commands after
normal XML keymap loading. A bad length, version or index disables the entire
overlay. No XML or console-wide controller settings change.

On the 64 MiB xemu guest, declining Home → Black → Add-ons created no file.
Accepting wrote exactly one override and the normal Kodi input manager
returned ActivateWindow(AddonBrowser). The assignment remained after an
emulated reset and relaunch. Restore all left 20 inherited positions and the
Home button list showed Black as unassigned again. Both previous media choices
survived the reboot. This covers the editor via Kodi input actions, not a USB
button press. Editing arbitrary keys, global macros and long presses is outside
this first implementation.
