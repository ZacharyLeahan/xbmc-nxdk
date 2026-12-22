"""Proper game titles from RetroArch's databases, found by a ROM's CRC.

CoinOPS names its ZIPs without spaces ("SNES_LegendofZeldaALinktothePast"),
so splitting them on capitals gives "Legendof Zelda ALinktothe Past".
RetroArch's .rdb files (libretro-database, in RetroArch's database/rdb
folder) list each known ROM's CRC with its No-Intro name, year and maker.

An .rdb is "RARCHDB\\0", a 64-bit offset, then one MessagePack map per game.
"""
import io
import re
import struct
import zipfile
from pathlib import Path

# Omega platform -> RetroArch database name
DATABASES = {
    "Super Nintendo": "Nintendo - Super Nintendo Entertainment System",
    "Nintendo (NES)": "Nintendo - Nintendo Entertainment System",
    "Nintendo 64": "Nintendo - Nintendo 64",
    "Game Boy": "Nintendo - Game Boy",
    "Game Boy Color": "Nintendo - Game Boy Color",
    "Game Boy Advance": "Nintendo - Game Boy Advance",
    "Sega Genesis": "Sega - Mega Drive - Genesis",
    "Sega 32X": "Sega - 32X",
    "Master System": "Sega - Master System - Mark III",
    "Game Gear": "Sega - Game Gear",
    "Sega SG-1000": "Sega - SG-1000",
    "PC Engine": "NEC - PC Engine - TurboGrafx 16",
    "Atari 2600": "Atari - 2600",
    "Atari 7800": "Atari - 7800",
    "Atari Lynx": "Atari - Lynx",
    "ColecoVision": "Coleco - ColecoVision",
    "Intellivision": "Mattel - Intellivision",
    "NeoGeo Pocket": "SNK - Neo Geo Pocket",
    "VirtualBoy": "Nintendo - Virtual Boy",
    "WonderSwan": "Bandai - WonderSwan",
    "MSX": "Microsoft - MSX",
}


def _unpack(data, at):
    """Decode one MessagePack value. Returns (value, next offset)."""
    b = data[at]
    at += 1
    if b <= 0x7F:
        return b, at
    if 0x80 <= b <= 0x8F or b in (0xDE, 0xDF):
        n = b & 0x0F if b <= 0x8F else struct.unpack_from(">H" if b == 0xDE else ">I", data, at)[0]
        at += 0 if b <= 0x8F else (2 if b == 0xDE else 4)
        out = {}
        for _ in range(n):
            k, at = _unpack(data, at)
            v, at = _unpack(data, at)
            out[k] = v
        return out, at
    if 0x90 <= b <= 0x9F or b in (0xDC, 0xDD):
        n = b & 0x0F if b <= 0x9F else struct.unpack_from(">H" if b == 0xDC else ">I", data, at)[0]
        at += 0 if b <= 0x9F else (2 if b == 0xDC else 4)
        out = []
        for _ in range(n):
            v, at = _unpack(data, at)
            out.append(v)
        return out, at
    if 0xA0 <= b <= 0xBF:
        n = b & 0x1F
        return data[at:at + n].decode("utf-8", "replace"), at + n
    if b == 0xC0:
        return None, at
    if b in (0xC2, 0xC3):
        return b == 0xC3, at
    sizes = {0xC4: 1, 0xC5: 2, 0xC6: 4, 0xD9: 1, 0xDA: 2, 0xDB: 4}
    if b in sizes:  # bin or str with a length
        width = sizes[b]
        n = int.from_bytes(data[at:at + width], "big")
        at += width
        raw = data[at:at + n]
        return (raw if b <= 0xC6 else raw.decode("utf-8", "replace")), at + n
    ints = {0xCC: ">B", 0xCD: ">H", 0xCE: ">I", 0xCF: ">Q", 0xD0: ">b", 0xD1: ">h", 0xD2: ">i", 0xD3: ">q"}
    if b in ints:
        fmt = ints[b]
        return struct.unpack_from(fmt, data, at)[0], at + struct.calcsize(fmt)
    if b >= 0xE0:
        return b - 0x100, at
    raise ValueError(f"MessagePack type {b:#x} at {at - 1}")


def read_rdb(path):
    """Games in an .rdb as {crc: {"name", "year", "developer", ...}}."""
    data = Path(path).read_bytes()
    if data[:7] != b"RARCHDB":
        raise ValueError(f"{path} is not a RetroArch database")
    at, games = 16, {}
    while at < len(data):
        entry, at = _unpack(data, at)
        if not isinstance(entry, dict) or not entry:
            break  # the metadata (count) follows the last game
        crc = entry.get("crc")
        if isinstance(crc, bytes) and len(crc) == 4:
            games.setdefault(crc.hex().upper(), entry)
    return games


def clean(name):
    """"Legend of Zelda, The - A Link to the Past (USA)" -> "The Legend of Zelda: A Link to the Past"."""
    title = re.sub(r"\s*\((?:[^()]*)\)|\s*\[[^\]]*\]", "", name).strip()
    title = re.sub(r"^(.*), (The|A|An)\b", r"\2 \1", title)
    return title.replace(" - ", ": ", 1)


class Titles:
    """Looks titles up by platform and CRC, loading each database once."""

    def __init__(self, folder):
        self.folder = Path(folder)
        self.loaded = {}

    def lookup(self, platform, crc):
        db = DATABASES.get(platform)
        if not db or not crc:
            return None
        if db not in self.loaded:
            path = self.folder / f"{db}.rdb"
            self.loaded[db] = read_rdb(path) if path.is_file() else {}
        return self.loaded[db].get(crc.upper())


def zip_crcs_over_ftp(ftp, path, size):
    """CRCs of a ZIP's members, reading only its central directory."""
    def read(offset, length):
        buffer = io.BytesIO()
        ftp.voidcmd("TYPE I")
        with ftp.transfercmd("RETR " + path, rest=offset) as conn:
            while buffer.tell() < length:
                chunk = conn.recv(min(65536, length - buffer.tell()))
                if not chunk:
                    break
                buffer.write(chunk)
        try:
            ftp.voidresp()
        except Exception:  # the server notes the aborted transfer
            pass
        return buffer.getvalue()

    tail_size = min(size, 65536 + 22)
    tail = read(size - tail_size, tail_size)
    end = tail.rfind(b"PK\x05\x06")
    if end < 0:
        return []
    count, dir_size, dir_offset = struct.unpack_from("<HII", tail, end + 10)
    start = dir_offset - (size - tail_size)
    directory = tail[start:start + dir_size] if start >= 0 else read(dir_offset, dir_size)
    crcs, at = [], 0
    while at + 46 <= len(directory) and directory[at:at + 4] == b"PK\x01\x02":
        crc, = struct.unpack_from("<I", directory, at + 16)
        name_len, extra_len, comment_len = struct.unpack_from("<HHH", directory, at + 28)
        name = directory[at + 46:at + 46 + name_len].decode("latin-1")
        if not name.endswith("/"):
            crcs.append((name, "%08X" % crc))
        at += 46 + name_len + extra_len + comment_len
    return crcs


def zip_crcs(data):
    """CRCs of a ZIP held in memory (tests and local files)."""
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        return [(i.filename, "%08X" % i.CRC) for i in archive.infolist() if not i.is_dir()]
