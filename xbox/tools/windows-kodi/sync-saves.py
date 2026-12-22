#!/usr/bin/env python3
"""Keep SNES battery saves the same on the Xbox and the Windows PC.

The Xbox's SNES9xBox keeps E:\\SAVES\\SNES9XBOX\\<game>\\<game>.sav and
RetroArch's Snes9x core keeps saves\\Snes9x\\<game>.srm. Both are the
cartridge's raw SRAM, so a save copies across unchanged.

For each game saved on either side, the newer file wins. A file of one
repeated byte is a blank SRAM (Snes9x fills new SRAM with 0x60 when a game
starts), so it never replaces a real save. Two files of different sizes are
left alone. Every file about to be replaced is copied first to
save-backups/<time>/ beside the PC's ROMs folder.

Nothing changes without --apply: the default prints what it would do.
Genesis and GBA aren't covered yet: the test Xbox has no saves from
NeoGenesis or XBoyAdvance to check their formats against.
"""
from __future__ import annotations

import argparse
import io
import os
import shutil
import time
from datetime import datetime, timezone
from ftplib import FTP, error_perm
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
PC = REPO.parent / "kodi-omega-pc"
XBOX_ROOT = "/E/SAVES/SNES9XBOX"
SETTINGS = {"snes9xbox.ini", "favorites.txt", "default.stg", "default.key", "keepsave",
            "testsavepath.tst"}


def blank(data: bytes) -> bool:
    return not data or data.count(data[:1]) == len(data)


def decide(xbox: bytes | None, xbox_time: float, pc: bytes | None, pc_time: float) -> str:
    """Return "xbox", "pc" or "" for which side's save should win."""
    real_x = xbox is not None and not blank(xbox)
    real_p = pc is not None and not blank(pc)
    if not real_x and not real_p:
        return ""
    if real_x and real_p:
        if xbox == pc or len(xbox) != len(pc):
            return ""
        return "xbox" if xbox_time > pc_time else "pc"
    if real_x:
        return "xbox" if pc is None or len(pc) == len(xbox) else ""
    return "pc" if xbox is None or len(xbox) == len(pc) else ""


def mdtm(ftp: FTP, path: str) -> float:
    stamp = ftp.sendcmd(f"MDTM {path}").split()[-1]
    return datetime.strptime(stamp[:14], "%Y%m%d%H%M%S").replace(tzinfo=timezone.utc).timestamp()


def read(ftp: FTP, path: str) -> bytes:
    buffer = io.BytesIO()
    ftp.retrbinary(f"RETR {path}", buffer.write)
    return buffer.getvalue()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("host", nargs="?", default="192.168.1.254")
    parser.add_argument("--user", default="xbox")
    parser.add_argument("--password", default=os.environ.get("XBOX_FTP_PASSWORD", "xbox"))
    parser.add_argument("--pc", type=Path, default=PC, help="the PC Kodi folder")
    parser.add_argument("--apply", action="store_true", help="copy saves, not just report")
    parser.add_argument("--clock-offset", type=float, default=0,
                        help="hours to add to the Xbox's file times (its clock may not be UTC)")
    args = parser.parse_args()

    saves = args.pc / "emulators" / "RetroArch-Win64" / "saves" / "Snes9x"
    backups = args.pc / "save-backups" / time.strftime("%Y%m%d-%H%M%S")
    ftp = FTP(args.host, timeout=30)
    ftp.login(args.user, args.password)

    games = {Path(p).name for p in ftp.nlst(XBOX_ROOT)} - SETTINGS - {"GARBAGE"}
    games |= {p.stem for p in saves.glob("*.srm")} if saves.is_dir() else set()
    changed = 0
    for game in sorted(games, key=str.lower):
        remote = f"{XBOX_ROOT}/{game}/{game}.sav"
        try:
            xbox, xbox_time = read(ftp, remote), mdtm(ftp, remote) + args.clock_offset * 3600
        except error_perm:
            xbox, xbox_time = None, 0.0
        local = saves / f"{game}.srm"
        pc = local.read_bytes() if local.is_file() else None
        pc_time = local.stat().st_mtime if pc is not None else 0.0
        winner = decide(xbox, xbox_time, pc, pc_time)
        if not winner:
            continue
        changed += 1
        print(f"{game}: {'Xbox -> PC' if winner == 'xbox' else 'PC -> Xbox'}")
        if not args.apply:
            continue
        backups.mkdir(parents=True, exist_ok=True)
        if winner == "xbox":
            if pc is not None:
                shutil.copy2(local, backups / f"{game}.pc.srm")
            saves.mkdir(parents=True, exist_ok=True)
            local.write_bytes(xbox)
            os.utime(local, (xbox_time, xbox_time))
        else:
            if xbox is not None:
                (backups / f"{game}.xbox.sav").write_bytes(xbox)
            try:
                ftp.mkd(f"{XBOX_ROOT}/{game}")
            except error_perm:
                pass
            ftp.storbinary(f"STOR {remote}", io.BytesIO(pc))
    ftp.quit()
    verb = "copied" if args.apply else "to copy (run with --apply)"
    print(f"{changed} save(s) {verb}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
