#!/usr/bin/env python3
"""Generate an original Xbox soundtrack fixture in a new directory for a test disk."""
import argparse
from pathlib import Path
import struct
import subprocess


def generate(folder, ffmpeg):
    folder.mkdir(parents=True, exist_ok=False)
    album = folder / "000a"
    album.mkdir()
    database = bytearray(102 * 512)

    def word(block, offset, value):
        struct.pack_into("<I", database, block * 512 + offset, value)

    def name(block, offset, label):
        encoded = label.encode("utf-16le")
        start = block * 512 + offset
        database[start:start + len(encoded)] = encoded

    word(0, 0, 1)  # Database version
    word(0, 4, 1)  # One album
    word(0, 12, 10)
    word(1, 0, 0x21371)
    word(1, 4, 10)
    word(1, 8, 2)
    name(1, 352, "Piano \u00e9tude")
    word(101, 0, 0x31073)
    word(101, 4, 10)

    for index, (title, hz, channels) in enumerate([("First tone", 440, 2), ("Second tone", 880, 1)]):
        slot = index * 4  # The empty slots exercise a soundtrack after song removal.
        song_id = 0x000a0010 + index
        word(101, 16 + slot * 4, song_id)
        word(101, 40 + slot * 4, 20000)
        name(101, 64 + slot * 64, title)
        subprocess.run([ffmpeg, "-nostdin", "-loglevel", "error", "-f", "lavfi", "-i",
                        f"sine=frequency={hz}:duration=20:sample_rate=44100",
                        "-ac", str(channels), "-c:a", "wmav2", "-b:a", "128k",
                        str(album / f"{song_id:08x}.wma")], check=True)
    (folder / "ST.DB").write_bytes(database)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--ffmpeg", default="ffmpeg")
    args = parser.parse_args()
    generate(args.folder, args.ffmpeg)
