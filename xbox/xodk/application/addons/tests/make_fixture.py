#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Create deterministic test data for XisoTest and isolated Xbox runs."""

import argparse
from pathlib import Path
import shutil
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("xbe", type=Path, help="Your own compiled fixture XBE")
    parser.add_argument("out", type=Path, help="A new empty working directory")
    parser.add_argument("--extract-xiso", default="extract-xiso")
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir()
    source = out / "owned"
    (source / "data/samples").mkdir(parents=True)
    shutil.copyfile(args.xbe, source / "default.xbe")
    (source / "data/samples/one.dat").write_bytes(bytes(range(256)) * 4097)
    (source / "data/empty.txt").write_bytes(b"")
    (source / "readme.txt").write_bytes(b"Disposable Xbox QA media")
    image = out / "Omega Test Disc.iso"
    subprocess.run([args.extract_xiso, "-c", source, image], check=True)
    # Non-sector boundaries deliberately divide the volume descriptor and data.
    with image.open("rb") as stream:
        for index, count in enumerate((65537, 136781 - 65537, -1), 1):
            part = stream.read(count)
            if not part:
                raise RuntimeError("Expected an XISO larger than 136781 bytes.")
            (out / f"Boundary Disc.{index}.iso").write_bytes(part)
    with image.open("rb") as stream:
        (out / "Invalid.iso").write_bytes(stream.read(66000))


if __name__ == "__main__":
    main()
