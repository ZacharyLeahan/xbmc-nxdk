#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check a local release ZIP before updating the Play release catalog."""

import argparse
import hashlib
import json
import struct
from pathlib import Path
from zipfile import ZipFile


CATALOG = Path(__file__).resolve().parents[2] / "xodk/application/nativeports/releases.json"


BRICK_ROOT = "Brick & Mortal/"
BRICK_ISO = BRICK_ROOT + "Brick_and_Mortal.iso"


def brick_game(package):
    """Locate the only file on the disc. Refuse multi-file releases needing a new recipe."""
    required = {BRICK_ISO, BRICK_ROOT + "default.xbe"}
    names = set(package.namelist())
    if not required <= names or names - required - {BRICK_ROOT, BRICK_ROOT + "README.txt"}:
        raise ValueError("Unexpected Brick & Mortal package layout")
    if package.getinfo(BRICK_ISO).file_size > 128 * 1024 * 1024:
        raise ValueError("Unexpected disc size")
    image = package.read(BRICK_ISO)
    descriptor = image[65536:67584]
    magic = b"MICROSOFT*XBOX*MEDIA"
    if len(descriptor) != 2048 or descriptor[:20] != magic or descriptor[-20:] != magic:
        raise ValueError("Expected an Xbox disc")
    sector, size = struct.unpack_from("<II", descriptor, 20)
    root = image[sector * 2048:sector * 2048 + size]
    if len(root) != 28 or size != 28:
        raise ValueError("Expected a single game on the disc")
    left, right, sector, length, attrs, count = struct.unpack_from("<HHIIBB", root)
    offset = sector * 2048
    if (left or right or attrs & 16 or root[14:14+count] != b"default.xbe"
            or offset < 67584 or not 512 <= length <= 64 * 1024 * 1024):
        raise ValueError("Expected only default.xbe on the disc")
    game = image[offset:offset+length]
    if len(game) != length or game[:4] != b"XBEH":
        raise ValueError("Missing or truncated game executable")
    base = struct.unpack_from("<I", game, 0x104)[0]
    cert = struct.unpack_from("<I", game, 0x118)[0] - base
    if not 0 <= cert <= length - 12 or struct.unpack_from("<I", game, cert + 8)[0] != 0x424D0001:
        raise ValueError("Unexpected game title ID")
    return dict(game_offset=offset, game_bytes=length, xbe_sha256=hashlib.sha256(game).hexdigest())


def verify(game, archive, release=None):
    if release is None:
        release = json.loads(CATALOG.read_text(encoding="utf-8"))["releases"][game]
    with archive.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    if archive.stat().st_size != release["bytes"] or digest != release["sha256"]:
        raise ValueError("ZIP size or SHA-256 differs from the catalog")

    with ZipFile(archive) as package:
        entries = package.namelist()
        root = release.get("archive_root", "SuperMarioWar") + "/"
        executable = "default.xbe" if game == "sk2" else root + "default.xbe"
        if game == "sk2" and entries != [executable]:
            raise ValueError("The launcher release must contain only default.xbe")
        if game == "brick_and_mortal":
            if root != BRICK_ROOT or any(release.get(k) != v for k, v in brick_game(package).items()):
                raise ValueError("Game image differs from the catalog")
        elif game != "sk2":
            allowed = {root, executable}
            trees = []
            data = root + ("Neverball/" if game == "neverball" else "data/")
            if game == "assaultcube":
                if root != "AssaultCube/":
                    raise ValueError("Unexpected AssaultCube package root")
                data = root + "_resources/"
                for name in ("poster.jpg", "poster_small.jpg"):
                    path = data + "artwork/" + name
                    if path not in entries or not package.getinfo(path).file_size:
                        raise ValueError(f"Missing AssaultCube artwork: {name}")
            if game == "neverball":
                allowed.update({root + "INSTALL.txt", root + "README.md"})
                trees.extend([root + "docs/", root + "licenses/"])
            trees.append(data)
            if not any(name.startswith(data) and not name.endswith("/") for name in entries):
                raise ValueError("The game package is missing its data")
            if any(name not in allowed and not name.startswith(tuple(trees))
                   for name in entries):
                raise ValueError("Unexpected file in the game package")
        names = set()
        for name in entries:
            parts = name.rstrip("/").split("/")
            if any(part in ("", ".", "..") or len(part.encode()) > 42 or
                   any(ord(c) < 32 or c in '\\<>:"|?*' for c in part) for part in parts):
                raise ValueError(f"Unsupported FATX path: {name}")
            key = "/".join(parts).casefold()
            if key in names:
                raise ValueError(f"Duplicate FATX path: {name}")
            names.add(key)
        if package.testzip() is not None:
            raise ValueError("ZIP CRC verification failed")
        if game != "brick_and_mortal":
            with package.open(executable) as stream:
                if hashlib.file_digest(stream, "sha256").hexdigest() != release["xbe_sha256"]:
                    raise ValueError("Executable SHA-256 differs from the catalog")
    print(f"{game} {release['tag']}: verified {len(entries)} entries")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", choices=("sk2", "smw", "neverball", "brick_and_mortal", "assaultcube"))
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    verify(args.game, args.archive)
