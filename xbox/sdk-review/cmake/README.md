# Package a small C++ title from an extracted XODK release

**Downstream example, January 2, 2027.** [XODK's contribution guide](https://github.com/kooscode/xodk/blob/7c1e57e22536b136230200f2727bd28aff652ad1/CLAUDE.md#project-rules) calls for GNU Make and excludes CMake. This example belongs with consumers that already use CMake. It leaves XODK's SDK, Makefiles and samples unchanged.

The [toolchain](toolchain.cmake) queries the same make fragment as xodk-c++ and xodk-link. That avoids executing shell wrappers directly from native Windows Ninja. [Package.cmake](Package.cmake) links the SDK libraries, checks kernel imports, compacts unwind tables in a copy, strips debug data and builds the 128 MiB XBE. It leaves the linked image untouched.

## Replay on Windows

Use [XODK v0.1.16](https://github.com/kooscode/xodk/releases/tag/v0.1.16) extracted from the Windows archive, LLVM 21.1.8, GNU Make with the MSYS utilities, Python 3 and native CMake and Ninja. Set XODK_SDK to the absolute directory containing bin, include, lib and make. Set XODK_LLVM to the directory containing LLVM's bin. Use forward slashes and paths without spaces. Put LLVM's bin, the native Python installation, mingw64/bin and usr/bin on PATH. From this folder in PowerShell run

~~~powershell
$env:SOURCE_DATE_EPOCH = '1798801147'
cmake -S . -B build -G Ninja "-DCMAKE_TOOLCHAIN_FILE=$PWD/toolchain.cmake" -DCMAKE_BUILD_TYPE=Release
cmake --build build
Get-FileHash build/ram-xbe/default.xbe
~~~

The [example](main.cpp) reads the kernel's total and available memory, creates probe.log and returns to the dashboard. Launch the verified default.xbe in a fresh writable title folder. A pass requires a readable result reporting 134217728 total bytes, positive available memory and dashboard recovery.

Two separate build directories using CMake 4.4.3, Ninja 1.13.2 and Python 3.12.10 produced SHA-256 `3066fffa6ef68cbf5895933a8c701dcdaea81028b40c03416e079640089b8fda`. The deployed bytes matched. The physical 128 MiB Xbox with kernel 1.0.5838.1 [reported](result.txt) 134,217,728 total and 129,384,448 available bytes. Both dashboard hashes were unchanged and Home was idle afterward.

The packaging example targets a single-configuration C++ release build, one executable, no assets and the default sample title ID. Give a distributing title its own ID and packaging rules. The earlier [v0.1.13 test](../../tools/xodk-hardware/RESULTS.md#cmake-with-an-extracted-release) remains a separate result.
