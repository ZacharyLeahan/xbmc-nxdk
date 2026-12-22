# Game artwork on the original Xbox

The Games browser groups installations by title and original platform. Local posters, emulator media packs and profile artwork can supply a cover. The wall requests a smaller decode than the detail view so several rows fit in memory. Omega recognizes JPEG and PNG by their signatures, including PNG images with a JPG or TBN extension.

## Scan every installed game

Choose **Settings → Add-ons → Xbox add-ons → Find game artwork and previews**.
Choose **All installed games** for everything outside the current page as well,
or select one platform to finish sooner. Counts exclude downloadable games.
For an offline profile pack put matching files in the profile's
`GameMedia/xbox/boxart` and `GameMedia/xbox/videos` directories. For example,
use `Omega Test Disc.jpg` and `Omega Test Disc.mp4`. Substitute the platform
directory such as `nes` or `snes` for other systems. No game files need to move.
The review list shows a decoded first frame for compatible clips when scratch
space is available. It prepares at most 32 stills per page and discards the
temporary files when you leave the list.
 The scan reads one indexed game at a time. **Preview exact
matches** shows thumbnails before assignment. Choose **Apply exact matches** to
save the whole batch or select a single candidate for review. A missing file
behind an existing profile choice needs manual repair from its game tile. The
whole-library action preserves that choice.

## Audit thumbnails and gameplay previews with a controller

Open **Play → All games**, press Left from the first column, and choose **Audit game media** below **Update library**. Open a console or apply a filter first to scan just that view. You can cancel during the scan.

The summary counts games, readable thumbnails, directly playable previews, previews supplied by a grouped version, and missing previews. The audit tries to decode an image or a video frame. A tile with a generic icon still needs artwork. A thumbnail and a preview missing from the same game make two entries in the repair queue.

- **Apply exact matches** saves the batch after one confirmation. A candidate must be readable, be in the original console’s media pack, and have a filename stem that matches the full game title, ignoring case. Two readable exact candidates require review. Saving a choice leaves the installed media in its original location.
- **Review possible matches** shows candidates for each unresolved asset. Check the filename and path before confirming. Back leaves the asset unresolved.
- **Needs footage or artwork** lists assets for which the pack search found no candidate. A completed scan saves a CSV in the active profile. **Export missing media** shows its filename or saves the updated queue after repairs. The CSV identifies each gap with platform, title, installation, media type and match status. Use it as a work list for gathering missing media. Rerun the audit after copying files into the pack.

Automatic matching searches each platform’s `videos` and `boxart` folders under installed XBMC-Emustation media packs on E, F and G. The audit also follows recognized system folders referenced by the current catalog for relocated packs. Omega stores accepted clip and cover choices in the profile’s `Database/GamePreviewChoices.db`. The single-game **Find missing preview** action also lets you browse to a local clip manually.

## Play a startup sequence or TV ad for a console

**Play → Consoles** describes each system. It can also play a clip on the selected tile,
such as the console's startup sequence followed by a TV ad. Put one MP4 per console in
`console-intros` inside the active profile, named after the tile: `Xbox.mp4`,
`Super Nintendo.mp4`, `Nintendo (NES).mp4`. A console without a clip keeps its logo.

Omega doesn't include any clips because they belong to their owners. H.264 at 320x240
(or 360x202 for widescreen), 25 frames per second and about 450 kbit/s, with stereo AAC,
plays smoothly and takes roughly 2 MB per minute of video. The clips follow the same
preview and preview sound settings as games.

## OpenBOR games

Play lists OpenBOR games under their own **OpenBOR** console. No catalog file is needed. Omega looks in `E:\OpenBOR`, `F:\OpenBOR` and `G:\OpenBOR` for game folders that hold a `default.xbe` and a `Paks` folder, which is how the common Xbox OpenBOR packs install each game. Each one launches as its own Xbox program, so its own menu's **Quit** returns to the dashboard.

If the pack's launcher is in `OpenBOR\Launcher`, Omega takes each game's name, cover and gameplay clip from `Launcher\- Dragon Media\<name>` (`FolderArt.jpg` and `FolderArt.xmv`). Most of those names match a game folder. Otherwise, Omega reads the launcher's shortcut program in that folder, which ends with the game's path. A game without a launcher entry is named after its folder, so `XBOX_XBOR_BareKnuckle3YesterdayOM` becomes "Bare Knuckle 3 Yesterday OM".

The Xbox drive doesn't change a folder's date when a game is added inside it, so Omega compares the list of OpenBOR game folders instead. After you add or remove a game, Play rebuilds its list in the background the next time Omega starts.

On a 128 MiB Xbox with a 208-game pack on F:, all 208 games appeared with their covers, the first clip played on the wall, and Crisis Evil 2 started from Play. Rebuilding the Play index took 51 seconds in the background.

XMugen packs are not listed. Each one boots a small Linux system from a fixed `E:`, `F:` or `G:\mugen` folder and needs a shared swap file, so a pack copied anywhere else does not start.

## Prepare or audit a library

Run the tools from a PC with Python 3. Image preparation and verification also require Pillow. FTP tools prompt for the password or read it from the XBOX_FTP_PASSWORD environment variable.

- Run `python xbox/tools/index-emulators.py HOST emulators.tsv` to index recognized installations and artwork. Inspect the output before copying it into the active profile. Back up a customized catalog before regenerating it.
- CoinOPS names its ZIPs without spaces (`SNES_HittheIce.zip`), so their titles are guesses. Add `--titles FOLDER`, where FOLDER is RetroArch's `database/rdb` folder, to name those games from the ROM's CRC instead: `Hit the Ice: VHL - The Official Video Hockey League`. Only each ZIP's directory is read, and the CRCs are cached in `<output>.crc-cache.json`, so a second run is quicker. A Japan-only name replaces the title only when it resembles it. Games with the same name on one console then share a tile with a choice of versions. On the test Xbox, 676 of 5,444 catalog titles changed and no cover was lost.
- Run `python xbox/tools/index-cartridge-art.py HOST cartridge-art.tsv` to match installed media for the separate NES, SNES and Nintendo 64 libraries. The UTF-8 file accepts one installation path and one artwork path per line, separated by a tab. Both use Xbox drive paths. You can also add entries for native installations missing a poster. Copy the file into the profile and restart Omega.
- The seventh field of an `emulators.tsv` entry holds its gameplay clip. For standalone cartridges and native games, add a UTF-8 `game-previews.tsv` to the active profile. Each line contains the full Xbox launch path, a tab, and the full Xbox video path. An entry overrides the preview for that installation. Restart Omega to read the file. A grouped game can play a clip from another installed version. When no candidate plays, the wall keeps the cover visible.
- After 1.2 seconds on a game, its thumbnail plays the clip with sound if a supported mono or stereo track is available. Preview audio follows Kodi volume and mute, yields to active playback and stops when you change selection or leave the wall. Full-screen **Browse gameplay** and the idle screensaver stay silent.
- For CoinOPS NES collections, `prepare-nes-wall.py` accepts a CSV with columns `ROM` and `selected artwork`. Supply the ROM filename and absolute FTP path to its image. Upload the output folders `nes-wall` and `nes-covers` to the profile.
- Run `python xbox/tools/audit-emulator-art.py HOST /F/Kodi-Omega-Parity/portable_data/userdata report.csv`, adjusting the profile path for your installation. This read-only check downloads each distinct image once and reports its actual format and dimensions alongside every catalog entry. It returns a failure status for missing or unreadable artwork. Native games and the separate cartridge libraries have independent indexes.

### Importing an existing XBMC-Emustation library

Run `python xbox/tools/index-emulators.py XBOX_IP emulators.tsv` from the fork. The indexer reads existing game lists under `E:\Apps`, `F:\Apps` and `G:\Apps` in an `XBMC-Emustation/emustation` installation. For a custom installation, pass `--emustation-root /F/MyDashboard/emustation`. Use `--emulator-root` and `--rom-root` if your Emustation media lives elsewhere. Paths use Xbox FTP syntax. Generate the catalog locally and back up your current profile catalog before installing it.

For supported systems, Omega reads the emulator executable and game path already selected by the Emustation scanner. It includes an entry only when it can find both files. The indexer reads launch actions as data. It supports ordinary ROM paths and Surreal64 entries with a cartridge checksum. MAME autoboot staging, Final Burn set identifiers and ScummVM loader scripts use separate conventions. Existing Omega and CoinOPS routes remain available alongside imported versions.

For Nintendo 64, Omega checks the emulator’s `surreal.ini` (`Rom Path`) and the shared `E:\TDATA\64ce64ce\surreal-ce.ini` (`PathRoms`). If both point to the Emustation ROM folder, it uses that installation. Otherwise the indexer looks under `E:\Emulators`, `F:\Emulators` and `G:\Emulators` for a standalone installation where both paths resolve to its own `Roms` folder. It requires the named XBE, matching ROM filename and matching cartridge CRC in the installation’s INI. Ambiguous matches are skipped. Both configuration files remain under the emulator’s control. On the test Xbox, two scans resolved the same set of cartridges. Selecting one of those cartridges after restarting Omega reached the title screen directly.

When a game has several versions, select the one you want. Omega remembers the confirmed ROM and emulator pair in the current profile and highlights it the next time the chooser opens. You can still switch versions. A remembered selection records your preference; it does not certify that the game reached gameplay.

For recognized CoinOPS Mega CD and PC Engine CD builds, the scanner checks whether a small ZIP is an empty menu marker. It looks in the sibling game folder for a single ISO (Mega CD) or a single CUE with installed tracks (PC Engine CD). An ambiguous match, missing track, unknown core or path beyond the core's length limit keeps the original route.

A physical Xbox test used the installed Emustation PC Engine list. Selecting the imported version of a cartridge reached the cartridge intro. After restarting Omega, the chooser highlighted the same ROM and emulator. Each additional emulator build still needs its own gameplay check.

**Credits.** Rocky5 and the XBMC-Emustation contributors established the generated game-list format, emulator/ROM pairing and Surreal64 checksum convention consumed here. Antonic901 and the XBMC4Xbox Redux contributors provide the precedent for saving a per-game emulator choice. Omega implements these behaviors in its Python FTP indexer and XODK Games launcher. [Emustation scanner](https://github.com/Rocky5/XBMC-Emustation/blob/7d8606abe6d5dbc9415f6b2f326b578ddcfdfa5a/Mod%20Files/emustation/scripts/create_rom_lists.py) · [Emustation launcher](https://github.com/Rocky5/XBMC-Emustation/blob/7d8606abe6d5dbc9415f6b2f326b578ddcfdfa5a/Mod%20Files/emustation/scripts/launcher.py) · [Redux ROM launcher](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/programs/launchers/ROMLauncher.cpp)

### Arcade and Sega 32X launchers

The Arcade collection groups several launchers. A title available exclusively through the recognized MAMEoXtras 2026 route can show the MAME badge. A title shared with CoinOPS keeps one cover and identifies MAMEoXtras in the version chooser. Both cases were checked on a physical Xbox. [Arcade badge change](https://github.com/ZacharyLeahan/xbmc/pull/7)

For Sega 32X, the indexer recognizes a tested CoinOPS Sega core by its SHA-256 fingerprint. It sends the cartridge archive path to that core through `game.txt` when the path fits the core's limit. Other core builds retain their existing route. If an older catalog still sends a supported cartridge to the front end, back it up, rerun the indexer and carry forward any custom artwork or preview paths before installing the updated catalog. The 32X version reached character selection and a fight from the Games wall on a physical Xbox. [32X launch fix](https://github.com/ZacharyLeahan/xbmc/pull/8)

For Master System cartridges, the indexer also recognizes the tested CoinOPS `SMScore.xbe` build. On a physical Xbox, launching a cartridge through the front end produced an initialization error. Launching the same archive from the Games wall through this core reached gameplay. The indexer keeps the existing route for other core builds and paths too long for the core.

For homebrew or prototypes without published covers, a title screen from the exact build makes a useful alternative. Game covers, screenshots and personal catalogs stay in the user profile. See the [platform logo credits](GAME-LOGO-CREDITS.md) for the marks shipped with the skin.

### Get homebrew title images

In Xbox add-ons → Find game artwork and previews, scan Xbox games. If a
matching title still needs a thumbnail, **Get homebrew title images** offers a
small starter pack without a manual index. Confirm to cache both title screens
from the game authors' public GitHub repositories. This fixed list avoids
building a web query from your library. Existing verified files are reused.
Check Preview exact matches before applying. Local choices keep priority.

* [Brick & Mortal](https://github.com/kooscode/brick_and_mortal/blob/23379cb944a44d1849f4c04f256160a46cf9b73c/docs/images/title.jpg)
  by kooscode, repository marked Unlicense.
* [Neverball](https://github.com/ZacharyLeahan/neverball-nxdk/blob/c8f2b062aa811c02cf081f3ffa4cd9019fbf72e3/doc/images/readme/neverball-title.jpg)
  by the Neverball contributors, Xbox port by Zach Leahan.
  [Project licensing and exceptions](https://github.com/ZacharyLeahan/neverball-nxdk/blob/c8f2b062aa811c02cf081f3ffa4cd9019fbf72e3/LICENSE.md)
  describe GPL-2.0-or-later with separate notices for assets.

Only URLs, sizes and digests ship here. The original title screens use a
landscape layout. The Xbox still accepts your own packs.

### Fetch missing assets from a verified pack

The **Download missing media from a pack** command appears after an installed
game scan with eligible gaps. Supply a UTF-8 JSON Lines file on a local drive
or put it in the active profile as `game-media.jsonl` for automatic selection.
Only load indexes from authors you trust. A SHA-256 confirms the file matches
the index. It does not establish authorship or grant rights to the media.

For pack authors, run Python 3.11+ on a local copy of your published directory.
Use the exact platform from the audit CSV. Each filename without its extension
is the full title including region. Use lower-case extensions in `boxart/` and `videos/`.

```text
python xbox/tools/build_game_media_pack.py media/xbox Xbox https://raw.githubusercontent.com/OWNER/REPO/COMMIT_SHA/media/xbox game-media.jsonl
```

The command hashes local files and writes a new index. It never publishes them.
Each line contains platform, title, kind (cover or preview), bytes, sha256 and
a static HTTPS url on raw.githubusercontent.com or a GitHub release download.
Covers support jpg, jpeg and png up to 2 MiB. Clips support mp4, xmv and avi
up to 64 MiB and must decode on the Xbox. Keep each line below 2047 bytes.

Kodi asks before fetching up to 64 matches. The provider can see which files
are requested. Existing local candidates and saved choices take precedence.
Kodi checks file size, SHA-256 and decoding before offering candidates. Back
cancels without changing assignments. Already verified files remain in the
profile GameMedia cache for reuse. Preview and apply, then repeat for larger packs.

## Use an installed Xbox Artwork Installer offline

From Xbox add-ons open Find game artwork and previews and scan Xbox games.
When Xbox titles are missing artwork or video and Kodi finds Rocky5's installer,
choose the local installer and select covers, previews or both. Review the
total before copying. Nothing is written to the games or the installer.
Review ambiguous matches individually. Back leaves any verified copies in
this profile's GameMedia cache but does not assign them. Repeat after applying
a batch to see further matches.

Kodi checks the installer location saved in `E:\UDATA\09999993\location.bin`
or the Apps\Xbox Artwork Installer directory on F, E or G. It matches the
launcher title ID or its Override_TitleID.bin against Artwork Info.txt.
Unique IDs can go through bulk review. Shared FFFF IDs and multiple entries
require manual review. The importer takes only poster.jpg or poster.png from
_resources.zip and preview.mp4 from _video.zip. It ignores other contents
and checks the size, ZIP integrity, SHA-256 readback and media decoding.
It does not obtain the installer or distribute its media.
