#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Snapshot the Xbins archive mirror: every file, and every XBE inside it.

  list     walk the folder listing (resumable, rate limited)
  fetch    download archives, hash the XBEs inside, delete the archive
  build    write the timestamped snapshot from --work to --out
Downloads are only unpacked by 7-Zip and hashed. Nothing is executed.
State lives in --work, so a rerun only opens new or changed files.
"""
import argparse
import hashlib
import json
import re
import shutil
import struct
import subprocess
import tempfile
import time
import urllib.error
import urllib.parse
import urllib.request
import zlib
from pathlib import Path

API = "https://api.skept.nl/v1/skeps/ogxbox/archive"
ROOT = "xbins_xbox_mirror/Console Based Applications/apps"
ARCHIVES = {".zip", ".rar", ".7z", ".tar", ".gz", ".tgz", ".iso", ".exe", ".r00", ".001"}
MAX_UNPACKED = 4 << 30
SOURCE = re.compile(r"(^|[/_ .-])(src|source|sources)([/_ .\d-]|$)", re.I)  # Nothing to run in these.
pause = 1.5


def request(url):
    for attempt in range(8):
        time.sleep(pause)
        try:
            return urllib.request.urlopen(
                urllib.request.Request(url, headers={"User-Agent": "archive-survey/1.0"}), timeout=90)
        except urllib.error.HTTPError as e:
            if e.code not in (429, 500, 502, 503, 504):
                raise
            wait = e.headers.get("Retry-After", "")
            time.sleep(min(int(wait) if wait.isdigit() else 15 * (attempt + 1), 120))
        except (urllib.error.URLError, TimeoutError, ConnectionError):
            time.sleep(10 * (attempt + 1))
    raise RuntimeError("gave up: " + url)


def load(path, default):
    return json.loads(path.read_text("utf-8")) if path.exists() else default


def save(path, data):
    tmp = path.with_suffix(".tmp")
    tmp.write_text(json.dumps(data, indent=1, ensure_ascii=False), "utf-8")
    tmp.replace(path)


def walk(work):
    state_file = work / "listing.json"
    state = load(state_file, {"todo": [ROOT], "done": [], "files": {}})
    while state["todo"]:
        path = state["todo"][0]
        after, items = "", []
        while True:
            query = {"path": path, "page_size": 200}
            if after:
                query["after"] = after
            with request(API + "?" + urllib.parse.urlencode(query)) as r:
                page = json.load(r)
            items += page["items"]
            after = page.get("next_cursor")
            if not page.get("has_more") or not after:
                break
        for i in items:
            if i["kind"] == "directory":
                state["todo"].append(i["path"])
            else:
                state["files"][i["path"]] = {"id": i["id"], "bytes": i["size_bytes"],
                                             "updated": i["updated_at"]}
        state["done"].append(state["todo"].pop(0))
        save(state_file, state)
        print(len(state["done"]), len(state["todo"]), len(state["files"]), path[len(ROOT):], flush=True)


def xbe_info(data):
    """Title and version from the XBE certificate. Both are often left at defaults."""
    try:
        base, = struct.unpack_from("<I", data, 0x104)
        cert, = struct.unpack_from("<I", data, 0x118)
        off = cert - base
        title_id, = struct.unpack_from("<I", data, off + 8)
        title = data[off + 12:off + 92].decode("utf-16-le", "ignore").split("\0")[0].strip()
        version, = struct.unpack_from("<I", data, off + 0xAC)
        return {"title": title, "title_id": f"{title_id:08x}", "cert_version": version}
    except (struct.error, ValueError):
        return {}


def describe(data, name):
    out = {"file": name, "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest(),
           "crc32": f"{zlib.crc32(data):08x}"}
    # Launchers can rewrite title metadata in the first 4 KiB.
    out["payload_crc32"] = f"{zlib.crc32(data[4096:]):08x}"
    return out | xbe_info(data)


def seven_zip(args):
    exe = shutil.which("7z") or r"C:\Program Files\7-Zip\7z.exe"
    return subprocess.run([exe, *args], capture_output=True, text=True, errors="replace",
                          stdin=subprocess.DEVNULL, timeout=900)


def unpack(archive, prefix, depth, found, errors):
    listing = seven_zip(["l", "-slt", "-p-", str(archive)])
    total = sum(int(l[7:]) for l in listing.stdout.splitlines()
                if l.startswith("Size = ") and l[7:].strip().isdigit())
    if listing.returncode and not total:
        errors.append(f"{prefix or archive.name}: cannot open")
        return
    if total > MAX_UNPACKED:
        errors.append(f"{prefix or archive.name}: too large")
        return
    with tempfile.TemporaryDirectory(dir=archive.parent) as d:
        r = seven_zip(["x", "-y", "-p-", "-snl-", "-o" + d, str(archive)])
        if r.returncode:
            errors.append(f"{prefix or archive.name}: 7z exit {r.returncode}")
        for f in sorted(Path(d).rglob("*")):
            if f.is_symlink() or not f.is_file():
                continue
            rel = prefix + f.relative_to(d).as_posix()
            with f.open("rb") as h:
                magic = h.read(4)
            if magic == b"XBEH":
                found.append(describe(f.read_bytes(), rel))
            elif depth < 2 and f.suffix.lower() in ARCHIVES - {".exe"}:
                unpack(f, rel + "/", depth + 1, found, errors)


def inspect(path, name):
    found, errors = [], []
    with path.open("rb") as h:
        magic = h.read(4)
    if magic == b"XBEH":
        found.append(describe(path.read_bytes(), name))
    elif path.suffix.lower() in ARCHIVES:
        unpack(path, "", 0, found, errors)
    return found, errors


def fetch(work, limit, skip, only):
    files = load(work / "listing.json", {})["files"]
    out_file = work / "contents.json"
    out = load(out_file, {})
    wanted = [(p, f) for p, f in files.items()
              if (Path(p).suffix.lower() in ARCHIVES | {".xbe"}) and f["bytes"] <= limit
              and p[len(ROOT) + 1:].split("/")[0] not in skip
              and (not only or p[len(ROOT) + 1:].startswith(tuple(only)))
              and not SOURCE.search(p[len(ROOT):])
              and out.get(p, {}).get("updated") != f["updated"]]
    wanted.sort(key=lambda item: item[1]["bytes"])  # most coverage soonest
    print(len(wanted), "files", sum(f["bytes"] for _, f in wanted) >> 20, "MB", flush=True)
    for n, (p, f) in enumerate(wanted, 1):
        with tempfile.TemporaryDirectory(dir=work) as d:
            local = Path(d) / ("a" + Path(p).suffix.lower())
            digest = hashlib.sha256()
            try:
                with request(f"{API}/files/{f['id']}") as r, local.open("wb") as h:
                    while chunk := r.read(1 << 20):
                        digest.update(chunk)
                        h.write(chunk)
                if local.stat().st_size != f["bytes"]:
                    raise RuntimeError("size mismatch")
                found, errors = inspect(local, Path(p).name)
            except (RuntimeError, OSError, subprocess.SubprocessError) as e:
                print("FAILED", p, e, flush=True)
                continue
        out[p] = {"updated": f["updated"], "bytes": f["bytes"], "sha256": digest.hexdigest(),
                  "xbes": found, "errors": errors}
        save(out_file, out)
        print(n, len(found), p[len(ROOT) + 1:], errors or "", flush=True)


def build(work, out, extra):
    """Full inventory. "old" means Xbins files it under an _old folder."""
    listing = load(work / "listing.json", {})["files"]
    contents = load(work / "contents.json", {})
    files = []
    for path, f in sorted(listing.items()):
        row = {"path": path[len(ROOT) + 1:], "id": f["id"], "bytes": f["bytes"], "updated": f["updated"],
               "old": "/_old/" in path.lower()}
        if path in contents:
            c = contents[path]
            row |= {"sha256": c["sha256"], "xbes": c["xbes"]}
            if c["errors"]:
                row["errors"] = c["errors"]
        files.append(row)
    data = {"schema": 1, "created": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "source": API, "root": ROOT, "files": files,
            "other_sources": load(extra, []) if extra else []}
    out.write_text(json.dumps(data, indent=1, ensure_ascii=False) + "\n", "utf-8", newline="\n")
    print(out, len(files), "files,", sum(len(f.get("xbes", [])) for f in files), "XBEs")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("command", choices=["list", "fetch", "build"])
    ap.add_argument("--work", type=Path, required=True)
    ap.add_argument("--limit-mb", type=int, default=400)
    ap.add_argument("--skip", action="append", default=[], help="top-level folder, e.g. emulators")
    ap.add_argument("--only", action="append", default=[], help="path prefix, e.g. emulators/nes/")
    ap.add_argument("--out", type=Path)
    ap.add_argument("--extra", type=Path, help="JSON list of releases from other official sources")
    a = ap.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    if a.command == "list":
        walk(a.work)
    elif a.command == "fetch":
        fetch(a.work, a.limit_mb << 20, a.skip, a.only)
    else:
        build(a.work, a.out, a.extra)
