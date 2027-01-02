# SPDX-License-Identifier: MIT
# Copyright (c) 2027 Zach Leahan
"""Run from an XODK checkout containing v0.1.16. Only temporary files are modified."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

BASE = "7c1e57e22536b136230200f2727bd28aff652ad1"
HERE = Path(__file__).resolve().parent
TOOL = "tools/xodk/xodk.py"


def require(ok, message):
    if not ok:
        raise SystemExit(message)


def run(root, count, options, before):
    result = subprocess.run([sys.executable, "-I", TOOL, "profile", "report", f"{count}.xprof", *options],
                            cwd=root, capture_output=True, timeout=30)
    if before and count == 1 and not options:
        require(result.returncode == 1 and result.stderr.rstrip().endswith(b"KeyError: 'change'"),
                f"Stock did not reproduce the expected failure: {result.stderr!r}")
    else:
        require(result.returncode == 0, repr(result.stderr))
    return result.stdout


with tempfile.TemporaryDirectory() as folder:
    root = Path(folder)
    subprocess.run(["git", "init", "-q", folder], check=True)
    for name in (TOOL, "tools/xodk/isonator.py", "tests/xodk_tool_host/main.py"):
        (root / name).parent.mkdir(parents=True, exist_ok=True)
        (root / name).write_bytes(subprocess.check_output(["git", "show", f"{BASE}:{name}"]))
    fixture = json.loads((HERE / "two.xprof").read_text())
    original = {}
    for before in (True, False):
        if not before:
            subprocess.run(["git", "apply", str(HERE / "profiler.patch")], cwd=root, check=True)
        for n in range(3):
            sample = dict(fixture, memorySnapshots=fixture["memorySnapshots"][:n])
            (root / f"{n}.xprof").write_text(json.dumps(sample))
            text = run(root, n, [], before)
            data = run(root, n, ["--json"], before)
            json.loads(data)
            require((b"memory map at " in text) == (n > 0), f"Map mismatch for {n}")
            require((b"  change: " in text) == (n == 2), f"Delta mismatch for {n}")
            if before:
                original[n] = text, data
            else:
                require(data == original[n][1], f"JSON changed for {n}")
                require(n == 1 or text == original[n][0], f"Text changed for {n}")
            status = "exit 1, KeyError 'change'" if before and n == 1 else "exit 0"
            print("Stock" if before else "Fixed", n, status)
print("PASS - identical JSON for all counts and identical text for zero and two.")
