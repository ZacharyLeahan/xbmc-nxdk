#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pin a published AssaultCube Xbox tag (including prereleases) and its cover."""

import argparse
import struct
from pathlib import Path
from zipfile import ZipFile

from tagged_release import release_entry, update_catalog
from verify_release import CATALOG, verify


def prepare(tag, archive):
    if archive.name != "AssaultCube-Xbox.zip":
        raise ValueError("Use the Xbox ZIP, not the standalone XBE or LAN host")
    entry = release_entry(tag, archive, "ZacharyLeahan/assaultcube-nxdk")
    verify("assaultcube", archive, entry)
    with ZipFile(archive) as package:
        with package.open("AssaultCube/default.xbe") as stream:
            header = stream.read(0x11C)
            certificate = struct.unpack_from("<I", header, 0x118)[0] - struct.unpack_from("<I", header, 0x104)[0]
            if header[:4] != b"XBEH" or certificate < len(header):
                raise ValueError("Invalid XBE header")
            stream.seek(certificate)
            cert = stream.read(92)
            if (len(cert) != 92 or struct.unpack_from("<I", cert, 8)[0] != 0xFFFF0002 or
                    cert[12:].decode("utf-16le").rstrip(chr(0)) != "AssaultCube"):
                raise ValueError("Review the Xbox discovery recipe for this release")
        cover = package.read("AssaultCube/_resources/artwork/poster_small.jpg")
    update_catalog("assaultcube", entry)
    (CATALOG.parents[3] / "port/media/assaultcube.jpg").write_bytes(cover)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag")
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    prepare(args.tag, args.archive)
