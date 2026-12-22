# Omega on Windows Kodi (issue #99, cut 2)

Real Kodi 21 on Windows with Omega's skin, strings and controller mapping, for
designing without deploying to the Xbox.

## Set up on a new PC

1. Download `kodi-21.3-Omega-x64.exe` from https://mirrors.kodi.tv/releases/windows/win64/
   and unpack it with 7-Zip (do not run it) into `kodi-omega-pc\app`, beside
   this checkout.
2. Create `app\portable_data\userdata\guisettings.xml`:

   ```xml
   <settings version="2">
       <setting id="videoscreen.screenmode">WINDOW</setting>
       <setting id="window.width">720</setting>
       <setting id="window.height">480</setting>
       <setting id="services.webserver">true</setting>
       <setting id="services.webserverport">8089</setting>
       <setting id="services.webserverauthentication">false</setting>
       <setting id="debug.screenshotpath">C:\path\to\kodi-omega-pc\screenshots\</setting>
   </settings>
   ```
3. `python xbox/tools/windows-kodi/sync-omega.py`, then start `app\kodi.exe -p`.
4. Kodi disables add-ons copied in by hand. Enable and pick the skin once:
   `bash rpc.sh Addons.SetAddonEnabled '{"addonid":"skin.omega","enabled":true}'`, then
   Settings > Interface > Skin > Omega (answer Yes to keep it).

## The setup this was tested with

- **Kodi 21.3 Omega x64** (`kodi.exe` 21.3, build `20251031-a3a448d26b`, the same
  upstream commit the fork merged). Installer `kodi-21.3-Omega-x64.exe` from
  mirrors.kodi.tv, SHA-256 `2c46c2bd…46335c5c`, matching the mirror's `.sha256`.
  Neither the installer nor `kodi.exe` is Authenticode-signed.
- Unpacked with 7-Zip into `app/` (the installer was never run: no Start menu,
  registry or uninstall entries). Run portable: `app\kodi.exe -p`; the
  profile is `app\portable_data`.
- Preseeded `guisettings.xml`: windowed 720x480, JSON-RPC on port 8089 with no
  password (for `rpc.sh` and `walk.py`), screenshots in `screenshots\`.
  Kodi's web server listens on every interface; if Windows Firewall asks,
  Cancel keeps it local.

## Files

| File | What it does |
|---|---|
| `sync-omega.py` | Rebuilds `skin.omega` from the repo (same rule as `xbox/prepare.py`: `shared-files.txt` plus `xbox/port` overrides), appends Omega's strings to English, converts `xbox-controls.xml` to a Windows controller keymap, then reloads the running Kodi |
| `walk.py` | Walks Home, Watch, Play, Apps and Settings with keyboard events and saves screenshots |
| `rpc.sh` | `bash rpc.sh Method '{"param":1}'` |
| `ci-check.py` | The CI skin check (`.github/workflows/windows-kodi.yml`): fresh profile in an unpacked Kodi, sync, select the skin, walk, fail on new `kodi.log` errors. Locally: `python ci-check.py --kodi <unpacked Kodi> --out <folder>` (quit any other Kodi first: Windows runs one at a time) |
| `sync-saves.py` | Keeps SNES battery saves the same on the Xbox (SNES9xBox) and the PC (RetroArch Snes9x). Reports by default; `--apply` copies |

Day to day: edit the skin in the repo, run `python sync-omega.py`; the running
Kodi reloads. New strings in `xbox/language/*.po` need a Kodi restart.

## Result

- The skin loads with no XML, include, image or font errors (checked with debug
  logging over the whole walk). The only errors are the Xbox-only paths below.
- Keyboard navigation works on every screen walked.
- `omega-controls.xml` loads. No controller was connected, so controller input
  is untested. White and Black are mapped to LB and RB (a 360/One pad has no
  White/Black); stock `joystick.xml` already makes the left stick navigate.
- The skin copy matched the Xbox build's staged skin file for file (only
  `addon.xml` differs: id `skin.omega`, name Omega).

## Play on PC

`plugin.omega.play` answers Omega's `consoles://` pages on a PC. `sync-omega.py`
installs it and points the PC copy of the skin at it
(`consoles://x` -> `plugin://plugin.omega.play/consoles/x`), so the repo skin is
unchanged. Deep links keep their paths, e.g. `consoles://library/snes/`.

Everything uses upstream defaults:

| | Where | Notes |
|---|---|---|
| Games | `kodi-omega-pc\ROMs\<system>\` (ES-DE names: `snes`, `genesis`, `gba`, `n64`, `arcade`, `psx`, `xbox`) | Covers beside each game as `<name>-poster.jpg` / `-fanart.jpg` |
| Xbox | `ROMs\xbox\*.iso` (XISO best; also `.cci`, `.chd`, extracted folders) played by [xbased](https://github.com/crazyriddler/xbased) 1.4.5 in `emulators\xbased` | Covers in `ROMs\xbox\_art\<title>-poster.jpg`. The Xbox's CSO images don't play in xbased; ZISO isn't supported either |
| PlayStation | `ROMs\psx\*.cue` (also `.chd`, `.pbp`, `.m3u`) played by [DuckStation](https://github.com/stenzek/duckstation) (Stable Release, `duckstation-windows-x64-release.zip`) unpacked to `emulators\duckstation` with an empty `portable.txt` | Needs a BIOS in `emulators\duckstation\bios` (`copy-games.py` copies the Xbox's `scph1001.bin`). Its license forbids redistribution, so it is not in this repo. Settings are below |
| Everything else | RetroArch 1.22.2 portable in `emulators\RetroArch-Win64`, cores snes9x, genesis_plus_gx, mgba, mupen64plus_next, fbneo | Arcade sets need their parent/BIOS zips (`neogeo.zip`, `sf2.zip`) beside them |
| Saves | RetroArch `saves\<core>\<game>.srm`; xbased `hdd\Partition1\UDATA\<title id>`; DuckStation `memcards\<disc file>_1.mcd` | The wall shows "Has a save" after the game closes |

A starts the game; Kodi waits, then refreshes the wall (saves, Recently played).
Y switches views and the right stick resizes the wall, as on the Xbox.
`copy-games.py` copied the test set (5 games per console, read-only FTP).

## What breaks without Xbox code, and a suggested PC fallback

| Feature | Why it breaks on PC | Suggested "not on PC" fallback |
|---|---|---|
| Play filters (Has a save, etc.), Get games, game descriptions in Filmstrip, gameplay previews | Xbox C++ in `GUIWindowPrograms` | Done for the rest by `plugin.omega.play` (above). These remain Xbox-only |
| Launching apps and dashboards (XBE) | No XBE loader on Windows | Games launch through xbased/RetroArch; apps stay Xbox-only |
| Apps and the "3 updates" badge | `addons://xbox/apps/` and `Xbox.AppUpdate`/`Xbox.Updates` are Xbox code; Apps falls back to the stock add-on browser | Hide the badge and route Apps to a "Apps run on Xbox" note (or the add-on browser, labelled as such) when not XODK |
| Find art and descriptions (`Xbox.FindMovieArt`, `FindTVArt`, `FindAlbumArt`) | Xbox builtins | Already guarded on Watch; guard the other callers and offer Kodi's own scraper ("Update library") |
| Right-stick resize, Y view switching, right-stick letter jump, hints | Done in Xbox C++ (`GUIBaseContainer`, window properties `XboxMediaSize`, `XboxWatchView`, `XboxHints`) | Walls use their default size. Resize can be done PC-side in a keymap: right stick left/right → `SetProperty(XboxMediaSize,…)` |
| Now Playing looks (MilkDrop presets, preset strip, "Loading preset…") | `visualization.xbox.projectm` and `XboxLook`/`XboxPreset*` are Xbox-only | Default the look to album art on PC; optionally use a stock visualization add-on |
| Xbox video player and gameplay previews | Windows Kodi uses its own VideoPlayer; `xboxgames://preview` is Xbox-only | Video plays (better codec support than the Xbox). Treat playback screens as layout-only checks; hide preview frames off Xbox |
| FTP `SITE` builtins | Served by the Xbox FTP server; Windows Kodi has none | Use JSON-RPC on PC (as `walk.py` does) |
| Settings > Xbox | Xbox-only options with nothing behind them | Hide the category when not XODK |
| Xbox font quirks | The Xbox renderer misplaced fixed-width right-aligned labels (PR 98/100); Windows renders them correctly | Not a fallback: PC can't catch Xbox text-rendering bugs, so text layout still needs an Xbox check |

## Saves between the Xbox and the PC

`sync-saves.py` covers SNES. SNES9xBox's `E:\SAVES\SNES9XBOX\<game>\<game>.sav` and
RetroArch's `saves\Snes9x\<game>.srm` are both the cartridge's raw SRAM (Super
Mario World: 2,048 bytes on both), so they copy unchanged. The newer real save
wins. Snes9x writes a blank SRAM (all `0x60`) as soon as a game starts, so a
file of one repeated byte never replaces a real save. Files of different sizes
are left alone, and replaced files go to `save-backups\<time>\` first.

Genesis and GBA aren't covered yet: the test Xbox has no NeoGenesis or
XBoyAdvance battery saves to compare formats with.

## DuckStation settings

Everything else stays at DuckStation's defaults. These lines in
`emulators\duckstation\settings.ini` make a game open straight from the wall
and come back to Kodi when it closes:

```ini
[Main]
; the first-run wizard would block the launch
SetupWizardIncomplete = false
StartFullscreen = true
ConfirmPowerOff = false

[AutoUpdater]
; no update prompt between Kodi and the game
CheckAtStartup = false

[MemoryCards]
; memcards\<disc file>_1.mcd, so the wall can show "Has a save"
Card1Type = PerGameFileTitle

[Pad1]
Type = AnalogController
; and so on: each button also bound to the first controller
Cross = SDL-0/A

[Hotkeys]
; Back+Start opens the menu with Exit
OpenPauseMenu = SDL-0/Back & SDL-0/Start
```

Closing the game saves a resume state (`savestates\<serial>_resume.sav`).
