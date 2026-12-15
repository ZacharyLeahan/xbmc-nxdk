#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Index a local, already published game media directory. Does not upload files."""

import argparse
import hashlib
import json
from pathlib import Path
import re
from urllib.parse import quote


def entries(root: Path, platform: str, base: str):
    base = base.rstrip("/")
    if not re.fullmatch(r"https://raw\.githubusercontent\.com/[\w.-]+/[\w.-]+/[0-9a-f]{40}(/[\w.-]+)*", base, re.ASCII) or "/../" in base + "/":
        raise ValueError("Use a raw.githubusercontent.com URL pinned to a commit SHA")
    if not 1 <= len(platform.encode()) <= 64:
        raise ValueError("Missing or too long platform")
    for directory, kind, extensions, mib in (
        ("boxart", "cover", (".jpg", ".jpeg", ".png"), 2),
        ("videos", "preview", (".mp4", ".avi", ".xmv"), 64),
    ):
        for asset in sorted((root / directory).glob("*")):
            if asset.suffix not in extensions or not asset.is_file():
                continue
            if not asset.resolve().is_relative_to(root.resolve()):
                raise ValueError(f"Asset outside pack: {asset.name}")
            size = asset.stat().st_size
            url = f"{base}/{directory}/{quote(asset.name)}"
            if not 0 < size <= mib * 1024 * 1024 or len(url) > 1024 or len(asset.stem.encode()) > 256:
                raise ValueError(f"Invalid name or size: {asset.name}")
            with asset.open("rb") as stream:
                digest = hashlib.file_digest(stream, "sha256").hexdigest()
            row = json.dumps(dict(platform=platform, title=asset.stem, kind=kind, bytes=size,
                                  url=url, sha256=digest), ensure_ascii=False)
            if len(row.encode()) > 2045:
                raise ValueError(f"Index entry too long: {asset.name}")
            yield row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, help="Contains boxart/ and/or videos/")
    parser.add_argument("platform", help="Exact platform shown in the Xbox audit")
    parser.add_argument("url", help="Raw GitHub folder at a specific commit")
    parser.add_argument("output", type=Path, help="New game-media.jsonl")
    args = parser.parse_args()
    rows = list(entries(args.folder, args.platform, args.url))
    if not rows:
        parser.error("No supported media found")
    with args.output.open("x", encoding="utf-8", newline="\n") as output:
        output.write("\n".join(rows) + "\n")


if __name__ == "__main__":
    main()
