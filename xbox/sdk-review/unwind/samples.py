# SPDX-License-Identifier: MIT
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from verify import check

samples, stock, candidate = sys.argv[1:]
files = sorted(Path(samples).rglob("main_stripped.exe"))
if not files or not __debug__:
    raise SystemExit("Supply a built samples directory and enable Python assertions.")
with TemporaryDirectory() as root:
    for pe in files:
        check(pe, stock, candidate, Path(root) / pe.parents[2].name)
