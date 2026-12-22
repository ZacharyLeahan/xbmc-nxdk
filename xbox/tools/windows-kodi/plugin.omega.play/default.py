"""Omega's Play section for Kodi on Windows.

The Xbox build serves consoles:// from C++. On a PC, sync-omega.py points the
skin's consoles:// links at this add-on instead, keeping the rest of the path:

    consoles://platforms/              -> plugin://plugin.omega.play/consoles/platforms/
    consoles://platforms/system/Xbox/  -> .../consoles/platforms/system/Xbox/
    consoles://library/snes/           -> .../consoles/library/snes/

Games live in ES-DE style folders, <base>/ROMs/<system>/, where <base> is the
folder holding Kodi's app/ folder. Emulators keep their upstream defaults:
RetroArch portable in <base>/emulators/RetroArch-Win64 (saves/<core name>/),
xbased in <base>/emulators/xbased (its own hdd/ folder), and DuckStation
portable in <base>/emulators/duckstation (memcards/, one card per disc file).
"""
import json
import os
import random
import re
import struct
import subprocess
import sys
import time
from pathlib import Path
from urllib.parse import parse_qsl, quote, urlencode, urlsplit

import xbmc
import xbmcgui
import xbmcplugin
import xbmcvfs

HERE = Path(__file__).resolve().parent
BASE = Path(xbmcvfs.translatePath("special://xbmc")).resolve().parent
ROMS = BASE / "ROMs"
EMULATORS = BASE / "emulators"
RETROARCH = EMULATORS / "RetroArch-Win64"
XBASED = EMULATORS / "xbased"
DUCKSTATION = EMULATORS / "duckstation"
DUCKSTATION_EXE = DUCKSTATION / "duckstation-qt-x64-ReleaseLTCG.exe"
PROFILE = Path(xbmcvfs.translatePath("special://profile/addon_data/plugin.omega.play"))
HISTORY = PROFILE / "history.json"
ROOT_URL = "plugin://plugin.omega.play"

# system folder -> (platform name used by the Xbox build, RetroArch core,
# RetroArch's save folder for that core, deep link name, file extensions).
# Xbox and PlayStation use standalone emulators (xbased and DuckStation).
SYSTEMS = {
    "xbox": ("Xbox", None, None, "xbox", ()),
    "snes": ("Super Nintendo", "snes9x", "Snes9x", "snes", (".sfc", ".smc", ".zip")),
    "genesis": ("Sega Genesis", "genesis_plus_gx", "Genesis Plus GX", "genesis", (".md", ".gen", ".bin", ".zip")),
    "gba": ("Game Boy Advance", "mgba", "mGBA", "gba", (".gba", ".zip")),
    "n64": ("Nintendo 64", "mupen64plus_next", "Mupen64Plus-Next", "n64", (".z64", ".n64", ".v64", ".zip")),
    "arcade": ("Arcade", "fbneo", "FinalBurn Neo", "arcade", (".zip",)),
    # A disc is listed by its sheet, not by the track files the sheet names.
    "psx": ("PlayStation", None, None, "psx", (".cue", ".chd", ".pbp", ".m3u")),
}
# Parent and BIOS sets sit beside the arcade games but are not games.
ARCADE_SUPPORT = {"neogeo", "sf2", "pgm", "qsound", "decocass"}


def load_json(path, default):
    try:
        return json.loads(Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return default


TITLES = load_json(ROMS / "titles.json", {})
INTROS = load_json(HERE / "resources" / "intros.json", {})


def xbe_title_id(xbe):
    """Title ID from an XBE's certificate, as xbased names its save folders."""
    try:
        with open(xbe, "rb") as f:
            head = f.read(0x120)
            base, cert = struct.unpack_from("<I", head, 0x104)[0], struct.unpack_from("<I", head, 0x118)[0]
            f.seek(cert - base + 8)
            return "%08X" % struct.unpack("<I", f.read(4))[0]
    except (OSError, struct.error):
        return ""


# Disc images xbased plays. A split CCI is listed by its first part.
XBOX_IMAGES = (".iso", ".xiso", ".cci", ".chd")
XDVDFS_MAGIC = b"MICROSOFT*XBOX*MEDIA"


def xbox_title(game):
    """Display title from an image name: "Halo 2 (USA).iso" -> "Halo 2"."""
    name = game.name
    for _ in range(2):  # "Halo 2.xiso.iso" carries two
        for ext in XBOX_IMAGES:
            if name.lower().endswith(ext):
                name = name[:-len(ext)]
    name = re.sub(r"\.1$", "", name)
    return re.sub(r"\s*[\(\[][^\)\]]*[\)\]]", "", name).strip() or name


def plain(text):
    return re.sub(r"[^a-z0-9]", "", text.lower())


def iso_xbe_title_id(image):
    """Title ID of default.xbe inside an XISO or a full (redump) ISO."""
    try:
        with open(image, "rb") as f:
            for base in (0, 0x18300000):
                f.seek(base + 0x10000)
                head = f.read(28)
                if head[:20] != XDVDFS_MAGIC:
                    continue
                root, size = struct.unpack_from("<II", head, 20)
                f.seek(base + root * 2048)
                table = f.read(size)
                at = 0
                while at + 14 <= len(table):
                    if table[at:at + 4] == b"\xff\xff\xff\xff":
                        at = (at // 2048 + 1) * 2048
                        continue
                    sector, length, attr, namelen = struct.unpack_from("<IIBB", table, at + 4)
                    name = table[at + 14:at + 14 + namelen]
                    if name.lower() == b"default.xbe":
                        f.seek(base + sector * 2048)
                        xbe = f.read(0x2000)
                        start, cert = struct.unpack_from("<I", xbe, 0x104)[0], struct.unpack_from("<I", xbe, 0x118)[0]
                        return "%08X" % struct.unpack_from("<I", xbe, cert - start + 8)[0]
                    at += (14 + namelen + 3) & ~3
    except (OSError, struct.error):
        pass
    return ""


def games(system):
    folder = ROMS / system
    if not folder.is_dir():
        return []
    found = []
    if system == "xbox":
        for game in sorted(folder.iterdir()):
            name = game.name.lower()
            if game.is_dir() and (game / "default.xbe").is_file():
                found.append(game)  # an extracted game folder
            elif game.is_file() and name.endswith(XBOX_IMAGES) and not re.search(r"\.[2-9]\.cci$", name):
                found.append(game)
        return found
    exts = SYSTEMS[system][4]
    for game in sorted(folder.iterdir()):
        if game.suffix.lower() not in exts or game.stem.endswith(("-poster", "-fanart")):
            continue
        if system == "arcade" and game.stem.lower() in ARCADE_SUPPORT:
            continue
        found.append(game)
    return found


def has_save(system, game):
    if system == "xbox":
        if game.is_dir():
            title = xbe_title_id(game / "default.xbe")
        elif game.suffix.lower() in (".iso", ".xiso"):
            title = iso_xbe_title_id(game)
        else:
            return False  # compressed images: no cheap way to read the title ID
        udata = XBASED / "hdd" / "Partition1" / "UDATA"
        return bool(title) and any(p.is_dir() and any(p.iterdir())
                                   for p in (udata / title.lower(), udata / title))
    if system == "psx":
        # Memory cards are set to "separate card per game (file title)", so
        # DuckStation names them <disc file>_1.mcd.
        return (DUCKSTATION / "memcards" / f"{game.stem}_1.mcd").is_file()
    saves = RETROARCH / "saves" / SYSTEMS[system][2]
    if not saves.is_dir():
        return False
    return any(s.stem == game.stem for s in saves.iterdir())


def art_for(system, game):
    if system == "xbox":
        # Covers copied from the Xbox sit in _art, named by title.
        wanted = plain(xbox_title(game))
        art = {}
        for image in sorted((ROMS / "xbox" / "_art").glob("*-*.*")):
            title, _, kind = image.stem.rpartition("-")
            if kind in ("poster", "fanart") and plain(title) == wanted:
                art[kind] = str(image)
        stem = game / "default" if game.is_dir() else None
    else:
        art, stem = {}, game.with_suffix("")
    for kind in ("poster", "fanart"):
        for ext in (".jpg", ".png"):
            image = Path(f"{stem}-{kind}{ext}") if stem else None
            if image and image.is_file():
                art[kind] = str(image)
                break
    if "poster" in art:
        art.update(thumb=art["poster"], icon=art["poster"], boxfront=art["poster"], wall=art["poster"])
    return art


def key_of(system, game):
    return f"{system}/{game.name}"


def history():
    return load_json(HISTORY, {})


def game_item(system, game, played):
    key = key_of(system, game)
    info = TITLES.get(key, {})
    title = info.get("title") or (xbox_title(game) if system == "xbox" else game.stem)
    item = xbmcgui.ListItem(title, offscreen=True)
    item.setArt(art_for(system, game))
    platform = SYSTEMS[system][0]
    item.setProperty("game.platform", platform)
    for name, value in info.get("properties", {}).items():
        item.setProperty(name, value)
    features = "Has a save" if has_save(system, game) else ""
    if features:
        item.setProperty("game.features", features)
    if key in played:
        item.setProperty("game.lastplayed", played[key])
    item.setProperty("Xbox.Status", " · ".join(x for x in (platform, info.get("properties", {}).get("game.year", ""), features) if x))
    tag = item.getGameInfoTag()
    tag.setTitle(title)
    tag.setPlatform(platform)
    if info.get("properties", {}).get("game.year", "").isdigit():
        tag.setYear(int(info["properties"]["game.year"]))
    item.setIsFolder(False)
    url = f"{ROOT_URL}/launch?{urlencode({'game': key})}"
    return url, item, False


def default_view(allowed, default):
    """Pick the view the Xbox build picks, as its GUIViewStatePrograms does.

    A plug-in can't set a view before Kodi shows the page, so wait for the
    page and switch only if a view Omega offers isn't already showing. That
    keeps a view the player chose with Y.
    """
    target = sys.argv[0]
    for _ in range(40):
        if xbmc.getInfoLabel("Container.FolderPath").rstrip("/") == target.rstrip("/"):
            break
        xbmc.sleep(50)
    else:
        return
    # Kodi remembers each page's view once it has been shown, so a page seen
    # before keeps the player's choice. A new page starts on Omega's default.
    seen_file = PROFILE / "views.json"
    seen = load_json(seen_file, [])
    first = target not in seen
    if first:
        seen.append(target)
        PROFILE.mkdir(parents=True, exist_ok=True)
        seen_file.write_text(json.dumps(seen, indent=1), encoding="utf-8")
    if first or not any(xbmc.getCondVisibility(f"Control.IsVisible({view})") for view in allowed):
        xbmc.executebuiltin(f"Container.SetViewMode({default})")


def list_games(handle, label, systems, sort_recent=False):
    played = history()
    entries = [(s, g) for s in systems for g in games(s)]
    if sort_recent:
        entries = [e for e in entries if key_of(*e) in played]
        entries.sort(key=lambda e: played[key_of(*e)], reverse=True)
    xbmcplugin.setPluginCategory(handle, label)
    xbmcplugin.setContent(handle, "games")
    if len(systems) == 1:
        # As on the Xbox: the skin picks wide SNES and N64 tiles by this.
        xbmcplugin.setProperty(handle, "wall.platform", SYSTEMS[systems[0]][0])
    xbmcplugin.addDirectoryItems(handle, [game_item(s, g, played) for s, g in entries])
    if not sort_recent:
        xbmcplugin.addSortMethod(handle, xbmcplugin.SORT_METHOD_LABEL_IGNORE_THE)
    xbmcplugin.endOfDirectory(handle, cacheToDisc=False)
    default_view((562, 563, 50), 562)


def with_count(item, count):
    games_text = f"{count:,} game" + ("" if count == 1 else "s")
    status = item.getProperty("Xbox.Status")
    item.setProperty("Xbox.Status", f"{status} · {games_text}" if status else games_text)
    item.setProperty("game.count", str(count))


def list_platforms(handle):
    xbmcplugin.setPluginCategory(handle, "Consoles")
    xbmcplugin.setContent(handle, "gameplatforms")
    counts = {s: len(games(s)) for s in SYSTEMS}
    total = sum(counts.values())
    items = []
    every = xbmcgui.ListItem("All games", offscreen=True)
    every.setArt({"icon": "DefaultAddonGame.png"})
    every.setProperty("SpecialSort", "top")
    with_count(every, total)
    items.append((f"{ROOT_URL}/consoles/platforms/all/", every, True))
    if total:
        surprise = xbmcgui.ListItem("Surprise me", offscreen=True)
        surprise.setArt({"icon": "osd/fullscreen/buttons/random-on.png"})
        surprise.setProperty("SpecialSort", "top")
        surprise.setProperty("Xbox.Status", "Jump to a random game")
        items.append((f"{ROOT_URL}/launch?random=1", surprise, False))
    for system, count in counts.items():
        if not count:
            continue
        name = SYSTEMS[system][0]
        item = xbmcgui.ListItem(name, offscreen=True)
        item.setProperty("game.platform", name)
        intro = INTROS.get(name)
        if intro:
            item.setProperty("Xbox.Status", intro["facts"])
            item.setProperty("Xbox.Summary", intro["summary"])
        with_count(item, count)
        items.append((f"{ROOT_URL}/consoles/platforms/system/{quote(name)}/", item, True))
    xbmcplugin.addDirectoryItems(handle, items)
    xbmcplugin.endOfDirectory(handle, cacheToDisc=False)
    default_view((561, 564, 565), 561)


def launch(key):
    system, name = key.split("/", 1)
    game = ROMS / system / name
    if system == "xbox":
        exe = XBASED / "xbased.exe"
        command = [str(exe), str(game)]
        cwd = XBASED
    elif system == "psx":
        exe = DUCKSTATION_EXE
        # -batch quits back to Kodi when the game is closed.
        command = [str(exe), "-batch", "--", os.path.normpath(str(game))]
        cwd = DUCKSTATION
    else:
        exe = RETROARCH / "retroarch.exe"
        core = RETROARCH / "cores" / f"{SYSTEMS[system][1]}_libretro.dll"
        # FBNeo finds a set's parent and BIOS only from a Windows-style path.
        command = [str(exe), "-L", str(core), os.path.normpath(str(game))]
        cwd = RETROARCH
    if not exe.is_file() or not game.exists():
        xbmcgui.Dialog().notification("Play", f"Missing {exe.name if not exe.is_file() else game.name}",
                                      xbmcgui.NOTIFICATION_ERROR)
        return
    played = history()
    played[key] = time.strftime("%Y-%m-%d %H:%M:%S")
    PROFILE.mkdir(parents=True, exist_ok=True)
    HISTORY.write_text(json.dumps(played, indent=1), encoding="utf-8")
    xbmc.log(f"plugin.omega.play: starting {command}", xbmc.LOGINFO)
    process = subprocess.Popen(command, cwd=str(cwd))
    xbmc.Player().stop()
    process.wait()
    xbmc.log(f"plugin.omega.play: {name} exited with {process.returncode}", xbmc.LOGINFO)
    # Saves and Recently played may have changed while the game ran.
    xbmc.executebuiltin("Container.Refresh")


def main():
    url = urlsplit(sys.argv[0])
    handle = int(sys.argv[1])
    query = dict(parse_qsl(sys.argv[2].lstrip("?")))
    path = url.path.strip("/")
    by_link = {v[3]: k for k, v in SYSTEMS.items()}
    by_name = {v[0]: k for k, v in SYSTEMS.items()}
    if path == "size":
        sizes = ["small", "medium", "large", "xlarge"]
        current = xbmc.getInfoLabel("Skin.String(XboxGameCoverSize)") or "medium"
        index = sizes.index(current) if current in sizes else 1
        index = min(max(index + int(query.get("step", 1)), 0), len(sizes) - 1)
        xbmc.executebuiltin(f"Skin.SetString(XboxGameCoverSize,{sizes[index]})")
        return
    if path == "launch":
        if query.get("random"):
            pool = [key_of(s, g) for s in SYSTEMS for g in games(s)]
            if pool:
                launch(random.choice(pool))
        else:
            launch(query["game"])
        return
    parts = [p for p in path.split("/") if p]
    if parts[:2] == ["consoles", "platforms"] and len(parts) == 2 or not parts:
        list_platforms(handle)
    elif parts[:3] == ["consoles", "platforms", "all"] or parts == ["consoles", "library"]:
        list_games(handle, "All games", list(SYSTEMS))
    elif parts[:3] == ["consoles", "platforms", "system"] and len(parts) > 3:
        from urllib.parse import unquote
        name = unquote(parts[3])
        list_games(handle, name, [by_name[name]] if name in by_name else [])
    elif parts[:3] == ["consoles", "library", "recent"]:
        list_games(handle, "Recently played", list(SYSTEMS), sort_recent=True)
    elif parts[:2] == ["consoles", "library"] and len(parts) > 2 and parts[2] in by_link:
        system = by_link[parts[2]]
        list_games(handle, SYSTEMS[system][0], [system])
    elif parts[:1] == ["xboxgames"]:
        list_games(handle, "Xbox", ["xbox"])
    else:
        xbmc.log(f"plugin.omega.play: no page for {sys.argv[0]}", xbmc.LOGWARNING)
        xbmcplugin.endOfDirectory(handle, succeeded=False)


main()
