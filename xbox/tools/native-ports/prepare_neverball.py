#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Prepare a Neverball catalog update from a tagged GitHub release and its full Xbox ZIP."""

import argparse
from pathlib import Path

from tagged_release import release_entry, update_catalog
from verify_release import verify


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag")
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    entry = release_entry(args.tag, args.archive, "ZacharyLeahan/neverball-nxdk")
    verify("neverball", args.archive, entry)
    update_catalog("neverball", entry)
