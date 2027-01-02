# SPDX-License-Identifier: MIT
# Copyright (c) 2027 Zach Leahan
"""Compare the production NIC routines under deterministic host schedules."""
import os
import sys
from pathlib import Path
import subprocess
import tempfile

base = "7c1e57e22536b136230200f2727bd28aff652ad1"
here = Path(__file__).resolve().parent
driver = Path("src/network/nic/nic.cpp")
original = subprocess.check_output(["git", "show", f"{base}:{driver.as_posix()}"])
start = "    transmitPending += count;"
end = "    Register(REGISTER_TRANSFER_CONTROL) = TRANSFER_KICK;\n}"
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    subprocess.run(["git", "init", "-q", tmp], check=True)
    target = root / driver
    target.parent.mkdir(parents=True)
    target.write_bytes(original)
    subprocess.run(["git", "apply", str(here / "transmit.patch")], cwd=root, check=True)
    candidate = target.read_text(encoding="utf-8")
    source = original.decode()
    narrow = source.replace(start, "    const KIRQL prior = KeRaiseIrqlToDpcLevel();\n" + start)
    narrow = narrow.replace(end, end[:-1]+"    KfLowerIrql(prior);\n}")
    if narrow == source or "KfLowerIrql(prior);" not in narrow:
        raise ValueError("Review narrow guard")
    tests = root / "tests/nic_transmit_host"
    for label, src, single, pair in [("stock",source,20,50), ("narrow",narrow,0,50),
                                     ("candidate",candidate,0,0)]:
        target.write_text(src, encoding="utf-8")
        subprocess.run([sys.executable, "-I", str(tests/"extract.py"), str(root/"methods.inc")], check=True)
        exe = root/"check.exe"
        subprocess.run([os.getenv("CXX","g++"),"-std=c++23","-O2","-Wall","-Wextra","-Werror",
                        "-I",tmp,str(tests/"main.cpp"),"-o",str(exe)],check=True)
        result = subprocess.run([str(exe)],capture_output=True,text=True,timeout=15)
        print(label,result.stdout.strip(),flush=True)
        expected = f"early release: pending {single}/20, second sender {pair}/50, controls 20/20, shared dispatch 1/1"
        if result.returncode != int(bool(single or pair)) or result.stdout.strip() != expected:
            raise SystemExit(f"Unexpected outcome {result.returncode} {result.stderr}")
