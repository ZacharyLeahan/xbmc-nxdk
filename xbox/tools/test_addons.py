#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Offline Xbox add-on regression tests. Requires Python 3.11 and a C++20 compiler."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile

from build_app_list import build as build_app_list
from build_game_media_pack import entries

XBOX = Path(__file__).resolve().parents[1]
APP = XBOX / "xodk/application"
TESTS = APP / "addons/tests"


def disc(path: Path):
    """Fake, non-bootable XDVDFS for parser tests. No game or SDK files."""
    data = bytearray(39 * 2048)
    magic = b"MICROSOFT*XBOX*MEDIA"
    struct.pack_into("<20sII", data, 65536, magic, 33, 84)
    data[67564:67584] = magic

    def entry(sector, offset, left, right, address, length, folder, name):
        start = sector * 2048 + offset
        struct.pack_into("<HHIIBB", data, start, left, right, address, length,
                         0x10 if folder else 0, len(name))
        data[start + 14:start + 14 + len(name)] = name

    entry(33, 0, 7, 14, 36, 512, False, b"default.xbe")
    entry(33, 28, 0, 0, 34, 56, True, b"data")
    entry(33, 56, 0, 0, 37, 5, False, b"readme.txt")
    entry(34, 0, 0, 7, 0, 0, False, b"empty.txt")
    entry(34, 28, 0, 0, 35, 28, True, b"samples")
    entry(35, 0, 0, 0, 38, 256, False, b"one.dat")
    data[36*2048:36*2048+4] = b"XBEH"
    data[37*2048:37*2048+5] = b"omega"
    data[38*2048:38*2048+256] = bytes(range(256))
    path.write_bytes(data)


def catalog():
    manifest = json.loads((APP / "nativeports/releases.json").read_text("utf-8"))
    assert manifest["schema"] == 1 and manifest["revision"] >= 3
    games = manifest["releases"]
    assert {"sk2", "smw", "neverball", "brick_and_mortal", "assaultcube"} <= games.keys()
    for game, row in games.items():
        assert row["tag"] and row["notes"] and row["bytes"] > 0, game
        assert re.fullmatch(r"[\w.+-]+\.zip", row["asset"], re.ASCII), game
        for key in ("sha256", "xbe_sha256"):
            assert re.fullmatch(r"[0-9a-f]{64}", row[key]), game
    source = (APP / "nativeports/NativePorts.cpp").read_text("utf-8")
    assert "refs/heads/main/xbox/xodk/application/nativeports/releases.json" in source
    print(f"Catalog schema and main URL passed ({len(games)} recipes).")


def apps():
    """The published list must be exactly what the snapshot and recipes produce."""
    folder = XBOX / "catalog"
    published = json.loads((folder / "apps.json").read_text("utf-8"))
    snapshot = json.loads((folder / "xbins-snapshot.json").read_text("utf-8"))
    assert published == build_app_list(snapshot, published["revision"]), "Run tools/build_app_list.py"
    assert (folder / "apps.json").stat().st_size <= 128 * 1024
    source = (APP / "addons/Apps.cpp").read_text("utf-8")
    assert "refs/heads/main/xbox/catalog/apps.json" in source
    print(f"App list matches its snapshot ({len(published['apps'])} apps).")


def media(root):
    (root / "boxart").mkdir()
    (root / "videos").mkdir()
    base = "https://raw.githubusercontent.com/example/example/" + "0"*40
    data = b"host-only"
    (root / "boxart/Clip #1.jpg").write_bytes(data)
    (root / "videos/Clip #1.mp4").write_bytes(data)
    (root / "videos/default.xbe").write_bytes(data)
    rows = [json.loads(row) for row in entries(root, "Xbox", base)]
    assert [r["kind"] for r in rows] == ["cover", "preview"]
    for r in rows:
        assert r["sha256"] == hashlib.sha256(data).hexdigest()
        assert r["bytes"] == len(data) and r["title"] == "Clip #1"
        assert "/Clip%20%231." in r["url"]
    for invalid in (base + "/../files", base.rsplit("/", 1)[0] + "/main", "http://example.org"):
        try:
            list(entries(root, "Xbox", invalid))
        except ValueError:
            continue
        raise AssertionError("Accepted unpinned or unsafe source")
    print("Media manifest and URL checks passed.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default=os.environ.get("CXX", "g++"))
    parser.add_argument("--ffmpeg-include", type=Path, help="Also check Xbox FFmpeg preview audio")
    parser.add_argument("--json-include", type=Path, help="Folder holding nlohmann/json.hpp, if not a system one")
    parser.add_argument("--disc", type=Path, help="Use the ISO produced by make_fixture.py")
    args = parser.parse_args()
    if not __debug__:
        parser.error("Run without -O to enable test assertions")
    catalog()
    apps()
    with tempfile.TemporaryDirectory(prefix="omega-addons-") as temp:
        root = Path(temp)
        media(root)
        image = args.disc or root / "parser.iso"
        if not args.disc:
            disc(image)
        tests = sorted(TESTS.glob("*Test.cpp"))
        if args.ffmpeg_include:
            tests.append(XBOX / "tools/test_preview_audio.cpp")
        else:
            print("SKIP preview audio (supply --ffmpeg-include)")
        for src in tests:
            binary = root / (src.stem + (".exe" if os.name == "nt" else ""))
            cmd = [args.cxx, "-std=c++20", "-O2", "-Wall", "-Wextra", "-UNDEBUG"]
            if src.name == "test_preview_audio.cpp":
                cmd += ["-I", args.ffmpeg_include]
            if src.name == "AppsTest.cpp" and args.json_include:
                cmd += ["-I", args.json_include]
            subprocess.run([*cmd, src, "-o", binary], check=True)
            params = {"XisoTest.cpp": [image],
                      "AppsTest.cpp": [XBOX / "catalog/apps.json"]}.get(src.name, [])
            subprocess.run([binary, *params], check=True)
            print("PASS", src.name)


if __name__ == "__main__":
    main()
