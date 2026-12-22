"""Copy the picked games, and their artwork, from the Xbox over FTP (read-only).

python copy-games.py LIBRARY_DB [retro|xbox|psx]
Layout follows ES-DE's ROMs/<system>/ convention; artwork uses Kodi's
<name>-poster.jpg / <name>-fanart.jpg naming beside each game.
"""
import ftplib, json, sqlite3, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4] / "kodi-omega-pc" / "ROMs"
PICKS = {
 "snes": [r"Snes\snesroms\Super Mario World (USA).sfc", r"Coinops 8Massive\roms16BitConsoles\SNES_LegendofZeldaALinktothePast.zip",
          r"Coinops 8Massive\roms16BitConsoles\SNES_SuperMetroid.zip", r"Snes\snesroms\Donkey Kong Country (USA) (Rev 1).sfc",
          r"Snes\snesroms\Chrono Trigger (USA).sfc"],
 "genesis": [r"Neogenesis\sgenroms\Sonic The Hedgehog 2 (World) (Rev B).md", r"Neogenesis\sgenroms\Streets of Rage 2 (USA).md",
             r"Neogenesis\sgenroms\Sonic & Knuckles  Sonic The Hedgehog 3.md", r"Coinops 8Massive\roms16BitConsoles\MDRIVE_GunstarHeroes.zip",
             r"Neogenesis\sgenroms\Phantasy Star IV (USA).md"],
 "gba": [r"Coinops 8Massive\romsConsoles\Gameboys\GBA_PokemonEmeraldVersion.zip", r"Coinops 8Massive\romsConsoles\Gameboys\GBA_LegendofZeldaTheMinishCap.zip",
         r"Coinops 8Massive\romsConsoles\Gameboys\GBA_MetroidFusion.zip", r"Gameboyadvanceemulator\gbaroms\Castlevania - Aria of Sorrow (U) [!].gba",
         r"Gameboyadvanceemulator\gbaroms\Advance Wars (U) (V1.1) [!].gba"],
 "n64": [r"Surreal64CE B6.0\Roms\Mario Kart (UltraHLE).zip", r"Surreal64CE B6.0\Roms\007 GoldenEye (UltraHLE)720pNo.zip",
         r"Surreal64CE B6.0\Roms\Zelda OoT (1964-5.10).zip", r"Surreal64CE B6.0\Roms\Super Smash Bros (1964x11-6.12).zip",
         r"Surreal64CE B6.0\Roms\Starfox 64 (1964-6.12).zip"],
 "arcade": [r"Coinops 8Massive\roms\mspacman.zip", r"Coinops 8Massive\roms\galaga.zip", r"Coinops 8Massive\roms\sf2ce.zip",
            r"Coinops 8Massive\roms\mslug3.zip", r"Coinops 8Massive\roms\tmnt.zip"],
 "psx": [r"Pcsxbox_V21_Redux\psxcds\Castlevania - Symphony of the Night.cue",
         r"Coinops 8Massive\romsConsoles\Playstation\PSX_CrashBandicoot.zip",
         r"Coinops 8Massive\romsConsoles\Playstation\PSX_Tekken3.zip",
         r"Coinops 8Massive\romsConsoles\Playstation\PSX_ResidentEvil3Nemesis.zip",
         r"Coinops 8Massive\romsConsoles\Playstation\PSX_StreetFighterAlpha3.zip"],
 "xbox": [r"F:\Games\Halo - Combat Evolved (Usa)", r"F:\Games\Halo 2 (Glo)", r"F:\Games\Jsrf - Jet Set Radio Future (Usa)",
          r"F:\Games\Fable (Usa-Pal)", r"F:\Games\Burnout 3 - Takedown (Usa)"],
}
# CoinOPS names its discs without spaces; these are the games' proper names.
PSX_TITLES = {"PSX_CrashBandicoot": "Crash Bandicoot", "PSX_Tekken3": "Tekken 3",
              "PSX_ResidentEvil3Nemesis": "Resident Evil 3: Nemesis", "PSX_StreetFighterAlpha3": "Street Fighter Alpha 3",
              "Castlevania - Symphony of the Night": "Castlevania: Symphony of the Night"}
PSX_BIOS = r"Pcsxbox_V21_Redux\bios\scph1001.bin"  # the US console's BIOS, which emulators need
ARCADE_EXTRA = [r"Coinops 8Massive\roms\neogeo.zip", r"Coinops 8Massive\roms\sf2.zip"]  # BIOS / parent sets


def ftp_path(p):
    if p.startswith("Q:"):  # Omega's own folder
        p = "F:\\Omega" + p[2:]
    p = p if p.startswith("F:") else "F:\\Emulators\\" + p
    return "/" + p.replace(":", "").replace("\\", "/")


def get(ftp, src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    try:
        if dst.exists() and dst.stat().st_size == ftp.size(src):
            return 0
    except ftplib.error_perm:
        pass
    part = dst.with_name(dst.name + ".part")
    try:
        with open(part, "wb") as f:
            ftp.retrbinary("RETR " + src, f.write, 1 << 20)
    except ftplib.error_perm:
        part.unlink(missing_ok=True)
        raise
    part.replace(dst)
    return dst.stat().st_size


def get_tree(ftp, src, dst):
    total = 0
    for name, facts in list(ftp.mlsd(src)) if False else []:
        pass
    entries = []
    ftp.retrlines("LIST " + src, entries.append)
    for line in entries:
        parts = line.split(None, 8)
        name = parts[8]
        if name in (".", ".."):
            continue
        if line.startswith("d"):
            total += get_tree(ftp, src + "/" + name, dst / name)
        else:
            total += get(ftp, src + "/" + name, dst / name)
    return total


def get_disc(ftp, pick, folder):
    """Copy a PlayStation disc and give it a .cue sheet if it has none.

    A CoinOPS entry is an empty ZIP standing in for a disc image of the same
    name beside it (.bin, .img or .iso, sometimes with a .cue). A .cue entry
    lists its own track files.
    """
    source = ftp_path(pick)
    directory, name = source.rsplit("/", 1)
    stem = name.rsplit(".", 1)[0]
    if name.lower().endswith(".cue"):
        files = [name]
        sheet = bytearray()
        ftp.retrbinary("RETR " + source, sheet.extend)
        files += [line.split('"')[1] for line in sheet.decode("latin-1").splitlines()
                  if line.strip().upper().startswith("FILE") and '"' in line]
    else:
        files = [n.rsplit("/", 1)[-1] for n in ftp.nlst(directory)
                 if n.rsplit("/", 1)[-1].rsplit(".", 1)[0] == stem and not n.lower().endswith((".zip", ".ape"))]
    size = sum(get(ftp, directory + "/" + f, folder / f) for f in files)
    cue = folder / (stem + ".cue")
    if not cue.exists():
        image = next(f for f in files if f.lower().endswith((".bin", ".img", ".iso")))
        mode = "MODE1/2048" if (folder / image).stat().st_size % 2352 else "MODE2/2352"
        cue.write_text(f'FILE "{image}" BINARY\n  TRACK 01 {mode}\n    INDEX 01 00:00:00\n')
    return cue, size


def main():
    db = sqlite3.connect(sys.argv[1])
    db.create_collation("game_title", lambda a, b: (a > b) - (a < b))
    which = sys.argv[2] if len(sys.argv) > 2 else "retro"
    ftp = ftplib.FTP("192.168.1.254", "xbox", "xbox", timeout=60)
    ftp.encoding = "latin-1"
    systems = [which] if which in ("xbox", "psx") else [s for s in PICKS if s != "xbox"]
    manifest = {}
    for system in systems:
        for pick in PICKS[system]:
            full = pick if pick.startswith("F:") else "F:\\Emulators\\" + pick
            if system == "xbox":
                full += "\\default.xbe"
            row = db.execute("select title,data from games where path=?", (full,)).fetchone()
            title, data = row[0], json.loads(row[1] or "{}")
            if system == "xbox":
                # PCs play Xbox discs as ISO images, which the Xbox doesn't
                # keep. Copy only the covers; the images come from your own
                # backups, named like the title ("Halo 2.iso").
                folder = ROOT / "xbox" / "_art"
                size = 0
                stem = folder / title.replace(":", " -")
                target = stem
            elif system == "psx":
                target, size = get_disc(ftp, pick, ROOT / "psx")
                stem = target.with_suffix("")
                title = PSX_TITLES.get(stem.name, title)
            else:
                target = ROOT / system / Path(pick.replace("\\", "/")).name
                source = ftp_path(pick)
                if ftp.size(source) == 0 and target.name.upper().startswith("N64_"):
                    # CoinOPS keeps an empty stand-in in romsConsoles; the
                    # cartridge is the ZIP of the same name in RomsN64.
                    source = source.replace("/romsConsoles/", "/RomsN64/")
                size = get(ftp, source, target)
                stem = target.with_suffix("")
            for kind in ("poster", "fanart", "thumb"):
                art = data.get("art", {}).get(kind)
                if art and kind != "thumb":
                    try:
                        get(ftp, ftp_path(art), Path(f"{stem}-{kind}{Path(art).suffix}"))
                    except ftplib.error_perm:
                        pass
            keep = {k: v for k, v in data.get("properties", {}).items()
                    if k in ("game.developer", "game.publisher", "game.genre", "game.year", "game.players", "game.region")}
            manifest[str(target.relative_to(ROOT)).replace("\\", "/")] = {"title": title, "properties": keep}
            print(f"{system:8} {title[:48]:48} {size/1e6:8.1f} MB", flush=True)
    if which != "xbox":
        get(ftp, ftp_path(PSX_BIOS), ROOT.parent / "emulators" / "duckstation" / "bios" / "scph1001.bin")
        for extra in ARCADE_EXTRA:
            get(ftp, ftp_path(extra), ROOT / "arcade" / Path(extra.replace("\\", "/")).name)
    old = ROOT / "titles.json"
    merged = json.loads(old.read_text()) if old.exists() else {}
    merged.update(manifest)
    old.write_text(json.dumps(merged, indent=1))
    ftp.quit()


if __name__ == "__main__":
    main()
