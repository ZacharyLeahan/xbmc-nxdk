# SPDX-License-Identifier: MIT
# Copyright (c) 2027 Zach Leahan
"""Replay archived XODK patches on their base using an isolated Git index."""
import os
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent


def git(*args, env=None):
    return subprocess.check_output(["git", *args], env=env, text=True).strip()


def replay(record, env):
    fields = {}
    for line in record.read_text(encoding="utf-8-sig").splitlines():
        if line.startswith("| ") and line.count("|") == 3:
            key, value = line.strip("|").split("|")
            fields[key.strip()] = value.strip()
    if "Candidate tree" not in fields and not fields.get("Evidence", "").endswith(".patch"):
        return
    patch = (HERE / fields["Evidence"]).resolve()
    if not patch.is_relative_to(HERE) or not patch.is_file():
        raise SystemExit(f"{record.name} needs a local patch")
    base = fields["Base"]
    if len(base) != 40 or any(c not in "0123456789abcdef" for c in base):
        raise SystemExit(f"{record.name} needs a full base commit")
    git("read-tree", base, env=env)
    git("apply", "--cached", "--whitespace=error", str(patch), env=env)
    actual = git("write-tree", env=env)
    if actual != fields.get("Candidate tree"):
        raise SystemExit(f"{record.name} reconstructed unexpected tree {actual}")
    print(record.name, actual)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as directory:
        env = dict(os.environ, GIT_INDEX_FILE=str(Path(directory) / "index"))
        for record in sorted(HERE.glob("xodk-*.md")):
            replay(record, env)
