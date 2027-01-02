# SPDX-License-Identifier: MIT
from pathlib import Path
import sys
s = (Path(sys.argv[1]) / "src/runtime/c/cxx_threads.cpp").read_text()
i, j = s.index("int __libcpp_mutex_lock("), s.index("bool __libcpp_mutex_trylock(")
body = s[i:j]
for needle, step in [
    ("    LockQueue(&self->queue);", 1),
    ("        self->held = 1;" if "self->held = 1;" in body else "    free = 0;", 3),
    ("    WaitFor(&block, nullptr);", 5)
]:
    if body.count(needle) != 1:
        raise ValueError(needle)
    body = body.replace(needle, f"    ::Schedule(self, {step});\n" + needle)
Path("runtime.cpp").write_bytes(("extern void Schedule(void *, int);\n" + s[:i] + body + s[j:]).encode())
