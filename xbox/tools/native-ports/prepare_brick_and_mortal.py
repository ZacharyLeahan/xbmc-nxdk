#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Refresh the reviewed Xbox catalog from the publisher's latest stable GitHub release."""
import hashlib
import json
import re
import subprocess
import tempfile
from pathlib import Path
from zipfile import ZipFile

from verify_release import BRICK_ROOT, CATALOG, brick_game, verify

REPO = "kooscode/brick_and_mortal"
GAME = "brick_and_mortal"


def latest():
    release = json.loads(subprocess.check_output(["gh", "api", f"repos/{REPO}/releases/latest"]))
    tag = release["tag_name"]
    if release["draft"] or release["prerelease"] or not re.fullmatch(r"v[\w.-]{1,127}", tag, re.ASCII):
        raise ValueError("Expected a published stable version tag")
    asset, = (a for a in release["assets"] if a["name"] == f"Brick_and_Mortal_{tag}.zip")
    if not re.fullmatch(r"sha256:[0-9a-f]{64}", asset.get("digest") or ""):
        raise ValueError("GitHub did not supply a SHA-256 digest")
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(["gh", "release", "download", tag, "-R", REPO, "-p", asset["name"],
                        "-D", tmp], check=True)
        archive = Path(tmp) / asset["name"]
        with archive.open("rb") as stream:
            digest = hashlib.file_digest(stream, "sha256").hexdigest()
        if archive.stat().st_size != asset["size"] or "sha256:" + digest != asset["digest"]:
            raise ValueError("Downloaded ZIP differs from the published asset")
        with ZipFile(archive) as package:
            fields = brick_game(package)
        # The original download instructions describe the disc wrapper. Kodi runs the game directly.
        summary = (release.get("body") or "").replace("\r", "").split("\n\n")[0].strip()
        summary = re.sub(r"\[([^]]+)\]\(https?://[^)]+\)", r"\1", summary)
        entry = dict(tag=tag, asset=asset["name"], bytes=asset["size"], sha256=digest,
                     archive_root=BRICK_ROOT.rstrip("/"), **fields,
                     notes=summary + "\n\nKodi installs the game directly. No virtual DVD drive is required.")
        verify(GAME, archive, entry)
        return entry


if __name__ == "__main__":
    catalog = json.loads(CATALOG.read_text(encoding="utf-8"))
    entry = latest()
    if catalog["releases"].get(GAME) != entry:
        catalog["releases"][GAME] = entry
        catalog["revision"] += 1
        data = json.dumps(catalog, ensure_ascii=False, indent=2) + "\n"
        if len(data.encode()) > 32768:
            raise ValueError("Catalog exceeds the dashboard's 32 KiB limit")
        staged = CATALOG.with_suffix(".tmp")
        staged.write_text(data, encoding="utf-8", newline="\n")
        staged.replace(CATALOG)
