"""Tests for naming CoinOPS games from RetroArch's databases (synthetic data only)."""
import io
import runpy
import struct
import tempfile
import unittest
import zipfile
import zlib
from pathlib import Path

import retro_titles

familiar = runpy.run_path(str(Path(__file__).with_name("index-emulators.py")))["familiar"]


def pack(value):
    """Enough MessagePack for a RetroArch database entry."""
    if isinstance(value, dict):
        return bytes([0x80 | len(value)]) + b"".join(pack(k) + pack(v) for k, v in value.items())
    if isinstance(value, str):
        data = value.encode()
        return (bytes([0xa0 | len(data)]) if len(data) < 32 else b"\xd9" + bytes([len(data)])) + data
    if isinstance(value, bytes):
        return b"\xc4" + bytes([len(value)]) + value
    if isinstance(value, int):
        return b"\xcd" + struct.pack(">H", value)
    raise TypeError(value)


def rdb(entries):
    body = b"".join(pack(entry) for entry in entries) + b"\xc0"
    return b"RARCHDB\0" + struct.pack(">Q", 16 + len(body)) + body


class Ftp:
    """Serves one file from an offset, as a REST + RETR data connection does."""

    def __init__(self, data):
        self.data = data

    def voidcmd(self, cmd):
        assert cmd == "TYPE I"

    def transfercmd(self, cmd, rest=None):
        stream = io.BytesIO(self.data[int(rest or 0):])

        class Connection:
            def __enter__(self):
                return self

            def __exit__(self, *exc):
                return False

            def recv(self, size):
                return stream.read(size)

        return Connection()

    def voidresp(self):
        return "226"


class Tests(unittest.TestCase):
    def test_clean(self):
        cases = {
            "Legend of Zelda, The - A Link to the Past (USA)": "The Legend of Zelda: A Link to the Past",
            "Super Mario World (USA)": "Super Mario World",
            "Shanghai II - Dragon's Eye (USA)": "Shanghai II: Dragon's Eye",
        }
        for name, title in cases.items():
            self.assertEqual(retro_titles.clean(name), title)

    def test_lookup_by_zip_crc(self):
        rom = b"synthetic cartridge" * 64
        crc = zlib.crc32(rom)
        hex_crc = f"{crc:08X}"
        archive = io.BytesIO()
        with zipfile.ZipFile(archive, "w") as z:
            z.writestr("game.sfc", rom)
        data = archive.getvalue()
        self.assertEqual(retro_titles.zip_crcs(data), [("game.sfc", hex_crc)])
        self.assertEqual(retro_titles.zip_crcs_over_ftp(Ftp(data), "/x.zip", len(data)), [("game.sfc", hex_crc)])

        with tempfile.TemporaryDirectory() as folder:
            name = retro_titles.DATABASES["Super Nintendo"]
            Path(folder, name + ".rdb").write_bytes(rdb([
                {"name": "Super Example, The (USA)", "crc": struct.pack(">I", crc), "releaseyear": 1993},
            ]))
            found = retro_titles.Titles(folder).lookup("Super Nintendo", hex_crc)
        self.assertEqual(retro_titles.clean(found["name"]), "The Super Example")

    def test_familiar_names_only(self):
        self.assertTrue(familiar("Utopia - The Creation of a Nation (USA)", "Utopia The Creationofa Nation"))
        self.assertTrue(familiar("Pengo (Japan)", "Pengo"))
        self.assertFalse(familiar("Tsumi to Batsu - Hoshi no Keishousha (Japan)", "Sinand Punishment"))


if __name__ == "__main__":
    unittest.main()
