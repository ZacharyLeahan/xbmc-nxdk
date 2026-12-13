"""Fill absent Omega game overview keys from local XBMC-Emustation synopsis ZIPs."""
import argparse
import re
import shutil
import sqlite3
import tempfile
import zipfile
import xml.etree.ElementTree as ET
from collections import defaultdict
from pathlib import Path, PureWindowsPath

PLATFORMS = {
    "atari2600": "Atari 2600", "atari800": "Atari XL", "colecovision": "ColecoVision",
    "fbl": "Arcade", "mame": "Arcade", "gb": "Game Boy", "gba": "Game Boy Advance",
    "gbc": "Game Boy Color", "mastersystem": "Master System", "megadrive": "Sega Genesis",
    "n64": "Nintendo 64", "nes": "Nintendo (NES)", "ngpc": "NeoGeo Pocket",
    "pce-cd": "PC Engine CD", "pcengine": "PC Engine", "psx": "PlayStation",
    "sega32x": "Sega 32X", "segacd": "Mega CD", "snes": "Super Nintendo",
    "x68000": "X68000", "xbox": "Xbox", "zxspectrum": "Spectrum",
}


def key(name):
    return re.sub("[^a-z0-9]", "", name.lower())


def aliases(name):
    yield key(name)
    # Only strip dump region, language, revision and emulator labels.
    clean = re.sub(r"(?:\s*\((?:USA|Europe|Japan|Jpn|World|Rev [\d.]+|[A-Z][a-z](?:,[A-Z][a-z])+|PJ64x?[\d.-]+|1964x?[\d.-]+)\))+$",
                   "", name, flags=re.I).strip()
    if clean.endswith(", The"):
        clean = "The " + clean[:-5]
    yield key(clean)


def descriptions(archives):
    found = defaultdict(set)
    for archive in sorted(archives.glob("*.zip")):
        platform = PLATFORMS.get(archive.stem.lower())
        if not platform:
            continue
        with zipfile.ZipFile(archive) as z:
            for record in z.infolist():
                if not record.filename.lower().endswith(".txt") or record.file_size > 256 * 1024:
                    continue
                raw = z.read(record)
                try:
                    text = raw.decode("utf-8-sig")
                except UnicodeDecodeError:
                    text = raw.decode("cp1252", errors="replace")
                parts = re.split(r"(?m)^_{3,}[ \t]*\r?$", text, maxsplit=1)
                if len(parts) != 2 or not parts[1].strip():
                    continue
                body = parts[1].strip()
                name = re.search(r"(?mi)^Name:\s*([^\r\n]+)", parts[0])
                titles = [PureWindowsPath(record.filename).stem]
                if name:
                    titles.append(name[1].strip())
                for title in titles:
                    for alias in aliases(title):
                        if alias:
                            found[platform, alias].add(body)
    return found


def listed_descriptions(folder):
    found = defaultdict(set)
    platforms = dict(PLATFORMS, homebrew="Unknown", amiga="Amiga", amstradcpc="Amstrad",
                     atarist="Atari ST", msx="MSX", ngp="NeoGeo Pocket")
    for file in sorted(folder.glob("*/gamelist.xml")):
        platform = platforms.get(file.parent.name.lower())
        if not platform:
            continue
        raw = file.read_bytes()
        try:
            text = raw.decode("utf-8-sig")
        except UnicodeDecodeError:
            text = raw.decode("cp1252", errors="replace")
        # Some exports contain bare ampersands. Parse each complete item so
        # a malformed unrelated entry cannot discard the rest of the library.
        for match in re.finditer(r"<item\b[^>]*>.*?</item>", text, re.S):
            xml = re.sub(r"&(?!amp;|lt;|gt;|quot;|apos;|#\d+;|#x[0-9a-fA-F]+;)", "&amp;", match[0])
            try:
                item = ET.fromstring(xml)
            except ET.ParseError:
                continue
            body = (item.findtext("synopsis") or "").strip().replace("[CR]", "\n")
            if not body or body.lower() in {"unknown", "n/a", "no synopsis available"}:
                continue
            for cmd in item.findall("onclick"):
                launch = re.fullmatch(r"RunScript\(special://emustation_scripts/launcher\.py,([^,]+),(.+?),,[0-9]+\)", cmd.text or "", re.I)
                if not launch:
                    continue
                executable, rom = launch.groups()
                if rom.lower() == "empty":
                    found[platform, executable.casefold()].add(body)
                else:
                    filename = re.sub(r"-CRC-[0-9a-fA-F]+$", "", rom)
                    found[platform, PureWindowsPath(filename).stem.casefold()].add(body)
    return found


def supplement(base, wall, archives, output, gamelists=None):
    if output.resolve() in (base.resolve(), wall.resolve()):
        raise ValueError("Use a separate output file.")
    found = descriptions(archives)
    listed = listed_descriptions(gamelists) if gamelists else {}
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        draft = Path(tmp) / "descriptions.db"
        shutil.copyfile(base, draft)
        db = sqlite3.connect(draft)
        rows = sqlite3.connect(wall.resolve().as_uri() + "?mode=ro", uri=True)
        try:
            added = 0
            for platform, title, path in rows.execute("SELECT platform,title,path FROM games NOT INDEXED"):
                lookup = platform + "/" + key(title)
                if db.execute("SELECT 1 FROM names WHERE name=?", (lookup,)).fetchone():
                    continue
                candidates = set()
                for alias in aliases(title):
                    candidates.update(found.get((platform, alias), ()))
                if not candidates and platform == "Arcade":
                    candidates.update(found.get((platform, key(PureWindowsPath(path).stem)), ()))
                if not candidates:
                    installed = PureWindowsPath(path)
                    identity = path if installed.suffix.lower() == ".xbe" else installed.stem
                    candidates.update(listed.get((platform, identity.casefold()), ()))
                if len(candidates) == 1:
                    body_id = db.execute("INSERT INTO descriptions(body) VALUES(?)", (candidates.pop(),)).lastrowid
                    db.execute("INSERT INTO names(name,id) VALUES(?,?)", (lookup, body_id))
                    added += 1
            db.commit()
        finally:
            rows.close()
            db.close()
        draft.replace(output)
    print(f"Added {added} platform/title keys from local synopsis packs.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("base", "wall", "archives", "output"):
        parser.add_argument(arg, type=Path)
    parser.add_argument("--gamelists", type=Path, help="Optional local XBMC-Emustation gamelists directory")
    supplement(**vars(parser.parse_args()))
