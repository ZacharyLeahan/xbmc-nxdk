# Reclaim trailing unwind pages at packaging time

[Review standard](README.md) · [Converter patch](unwind/unwind.patch) · [GPL-2.0-or-later](unwind/LICENSE) · [Title sources](unwind/main.cpp) · [Verifier](unwind/verify.py)

| Field | Value |
| --- | --- |
| Checked | 2027-01-02 |
| Owner | kooscode/xodk |
| PR | https://github.com/kooscode/xodk/pull/26 |
| Base | 7c1e57e22536b136230200f2727bd28aff652ad1 |
| Candidate | f9da9f16ad21cb875df0b994af6cf18141eab113 |
| Candidate tree | 8b3fd2620526222bd56a5b50bf0577f2ac35b04f |
| Tested | f9da9f16ad21cb875df0b994af6cf18141eab113 |
| Target | console |
| Risk | hardware |
| Rig | Original Xbox, 128 MiB, 1.0.5838.1. XODK v0.1.16, LLVM 21.1.8, Windows. |
| Stock XBE | 58dad4e5b6f9e1ca319f547eef60b2eff437a8ae53240e80e1d418ebd1a0b25f |
| Patched XBE | 27688005a030df5cdaa9477f7cf34b4847f64105c2cf535d85b507a75474d866 |
| Evidence | unwind/unwind.patch |
| SHA256 | f843dc986f0d20cbc34c295d3b335086c0ab8c64190c476feb69050dd1d2e4ab |
| Claim | The loader can commit fewer image pages while keeping unwind data, section addresses and payloads intact. |
| Credit | Cxbe by Aaron Robinson, Lucas Jansson, Stefan Schmidt and Jannik Vogel. XODK contributors for the unwind compactor. Converter and host test are GPL-2.0-or-later. The standalone title and comparison script are MIT. |
| Protocol | Give both converters the same stripped PE. Predict every changed byte independently. Query kernel image pages before display setup and throw across translation units and from the standard library. |
| Pass rule | Only predicted length bytes differ. Physical page reduction matches the prediction. All catches and cleanups complete. |
| Before | [Stock converter](unwind/unca.txt) committed 67 image pages. |
| After | [Candidate](unwind/uncb.txt) committed 53, saving 14 pages or 56 KiB. |
| Controls | Both caught 100 integers and 100 standard exceptions with 200 destructor calls. [MPEG title](unwind/unmpeg.txt) also matched all 249 pictures per reader. |
| Limits | One physical pair on the exception title. Current large Omega result is a header comparison only. No 64 MiB hardware result or playback speed claim. |
| Next | Await upstream review and CI. Track merge, release and adoption separately. |

## Why the file does not shrink

The compactor rewrites the metadata lengths without relocating later sections. Cxbe normally extends a non-final section to the next address. For read-only initialized .eh_fram and .gcc_exc data with page-aligned boundaries, round up the largest of PE virtual, PE raw and XBE raw lengths to a page. Keep all bytes, including the zero terminator. Leave the final section, inserted sections, writable and executable sections, zero extents and unaligned ranges alone. The image reservation is unchanged.

## Reproduce

Apply the patch to B. Run `make -C tests/cxbe_unwind_host` on B. Clang 21.1.8 and GCC 16.2 passed the boundary checks. From a fresh [test directory](unwind) build the title once using the extracted SDK. Use the same host compiler for both converters. Example for LLVM MinGW and a GNU shell with absolute paths, A and B pointing at the source roots.

~~~sh
export SOURCE_DATE_EPOCH=1798801147
make SDK="$SDK" XODK_BUILD_DIR=build/orig
clang++ -static -O2 -ftrivial-auto-var-init=zero "$A"/tools/cxbe/*.cpp -o stock.exe
clang++ -static -O2 -ftrivial-auto-var-init=zero "$B"/tools/cxbe/*.cpp -o patched.exe
python verify.py build/orig/bin/main_stripped.exe ./stock.exe ./patched.exe pair
~~~

An initial comparison without automatic initialization differed at two additional bytes after the CXBE0 string terminator in the library record. Both converter builds above use the same initialization flag to remove that noise. The verifier then required **whole-file equality** after substituting just the predicted virtual lengths. It compared all four inputs on January 2.

* Exception test, 14 pages removed from the headers and confirmed in kernel readings. Run pair/A.xbe and pair/B.xbe separately as default.xbe in fresh writable folders. Read probe.log on return.
* [MPEG test](xodk-reader.md), 19 pages in the headers. Repackaged B image `ffce87159756c24616de6597b0368b74a2dda2345b30734a50dff2f6edd16cba` booted and passed the three fragment sizes and C entry check. No kernel counter reading for this title.
* [Mutex test](xodk-mutex.md), 13 pages in the headers. No second hardware run with this packaging.
* Large local Omega build, 363 pages in the headers. This is a different build from the [older 364-page xemu pair](../xodk/tests/playback/limited/SDK.md). No private binary is required for the test.

All replays used stock unwind compaction. All hardware images were read back before launch. Active and fallback dashboard hashes were verified after each title.

## Sample coverage

After `make samples VERSION=0.1.16` on B, [repeat the same check](unwind/samples.py) with `python samples.py /path/to/build/sdk/xodk/samples ./stock.exe ./patched.exe`. All [71 pairs](unwind/samples.txt) differed only in the predicted lengths, covering 11 to 32 pages per title. Each line gives the sample, section count, page difference and A and B SHA-256 hashes. These comparisons repackaged stripped executables without embedded assets. Only the exception test above measured committed pages.
