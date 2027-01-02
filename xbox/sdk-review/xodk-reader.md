# A seekable reader for MPEG program streams

[Review standard](README.md) · [Patch](reader/reader.patch) · [Test title](reader/main.cpp) · [MIT](reader/LICENSE)

| Field | Value |
| --- | --- |
| Checked | 2027-01-02 |
| Owner | kooscode/xodk |
| PR | https://github.com/kooscode/xodk/pull/24 |
| Base | 7c1e57e22536b136230200f2727bd28aff652ad1 |
| Candidate | b333bdb3ea17a6ac5430d38983c06a867798bf0f |
| Candidate tree | 4065845a1c46ecf0eae3ca8505b4756a75f4cc1f |
| Tested | b333bdb3ea17a6ac5430d38983c06a867798bf0f |
| Target | console |
| Risk | portable |
| Target coverage | Open, decode, seek, rewind and EOF on the Xbox. The C API separately opened the reader and decoded its first frame. |
| Rig | 128 MiB original Xbox, kernel 1.0.5838.1, LLVM 21.1.8 on Windows. |
| Stock XBE | 7682f4ee51d1be9c998ddd5ed0bb4449b6a0806bfdbeb2eb7683877718c3ba13 |
| Patched XBE | 868fc1238a7ea0c52b4a05f1e65b91df19a3025587f19bcf4239fcc248bad812 |
| Evidence | reader/reader.patch |
| SHA256 | 6337a13234dce27e1d30d4ecbffb41bc271098ee3dd4e967a89284787c89e7d0 |
| Claim | A title can supply a sized random-access source that returns short reads, including inside the five-byte pack check. |
| Credit | XODK media contributors. Earlier [Omega input experiment](../tools/xodk-hardware/RESULTS.md#mpeg-program-stream-input) informed the requirements. This implementation uses a borrowed read-at callback. |
| Protocol | Compare packet bytes, timestamps, seeks and EOF on host. Decode four segments by path and through each reader on hardware. |
| Pass rule | Match file output at every size. No reads outside the declared extent. Reject null callbacks and a truncated first pack. |
| Before | [Release SDK file input](reader/readA.txt) decoded 75, 36, 63 and 75 frames. No public reader. |
| After | [Candidate](reader/readB.txt) produced the same counts from disk. All 249 timestamps and three-plane checksums matched that build's file path for each of three readers. |
| Controls | Host test also covered single-byte reads, invalid inputs and the existing portable and SIMD picture comparisons. |
| Limits | Fixed-length seekable sources only. Zero terminates a read, including on error. No live stream, HTTP or audio playback claim. Plane checksums compare readers to the candidate path, not separate binaries. |
| Next | Await upstream review and CI. Track merge, release and adoption separately. |

## Host replay

Apply the patch to Base and run `make -C tests/video_decoder_host` with the normal dependencies. TestReader uses the existing progressive_848x480_mp2.mpg. The focused Windows run used Clang 21.1.8 with C++23 and -O2 and that clip plus its YUV oracle. The decoder checks passed with zero failures. For 1, 3, 997 and 65,536 byte limits, compare at 0, 2, 0.5 and 0 seconds. Compare duration, seek landing, all remaining elementary audio and video bytes, picture start timestamps and drained audio.

### Wider Windows run

The parallel fixture build collided on SDK staging files. The serial run completed fixture generation, but the original host command could not reach FFmpeg by name and then quoted Windows paths with literal single quotes. This gave 12 failed seek comparisons without usable oracle frames. A local test-only Windows adjustment used double-quoted filename and filter arguments plus binary mode for the FFmpeg output pipe. Both source trees used the same generated fixtures and that same adjustment.

* Base had 139 passes and 2 failures. Candidate had 144 passes and 2 failures, including all five new checks passing. Both passed 11 of 13 seeks.
* Both missed the 20 and 59 second MPEG-2 720×480 sync comparisons with the same 12.9 dB luma PSNR and largest difference of 231. This comparison does not identify the cause. GStreamer extensions and the OXOS boot clip were unavailable.
* The adjustment stays outside the patch. The SDK and samples built on Windows.

### Hosted CI

The [fork Linux job](https://github.com/ZacharyLeahan/xodk/actions/runs/53335393368/job/165175349098) passed all five new reader checks unchanged. The workflow runs video_decoder_host as a known failing suite. Comparing its full log to the [v0.1.16 Linux job](https://github.com/kooscode/xodk/actions/runs/53238595088/job/164879426277), the same two seeks failed in both runs. The 720×480 MPEG-2 clip at 20 s measured 12.9 dB and the 320×240 clip at 299 s measured 14.6 dB. Those are the Linux results. The local Windows comparison above was run separately.

The [fork Windows job](https://github.com/ZacharyLeahan/xodk/actions/runs/53335393368/job/165175348800) and [v0.1.16 Windows job](https://github.com/kooscode/xodk/actions/runs/53238595088/job/164879425506) both lacked FFmpeg for clip generation and could not exercise the reader in that suite.

## Console replay

Build B from the patched tree with GNU Make. A used the v0.1.16 Windows release zip. In [the test folder](reader), run `python prepare.py /path/to/ffmpeg` with FFmpeg 9.0.2. This generates three seconds of 160×112 test patterns and silent MP2. The MPEG stream was 258,048 bytes, SHA-256 `70a15e2df1f30ac1b9a612481423228badabef461c685891b3516b31af9d2344`. Use SOURCE_DATE_EPOCH=1798801147 and absolute SDK paths.

~~~sh
make SDK="$RELEASE" XODK_BUILD_DIR=build/stock
make SDK="$PATCHED/build/sdk/xodk" XODK_BUILD_DIR=build/candidate EXTRA=-DWITH_READER
~~~

Each run used a separate writable directory with just xbox/default.xbe from its build output. Read probe.log after return. The title creates fixture.mpg exclusively, decodes the file, removes it and on B reads the embedded stream in fragments of at most 3, 997 and 65,536 bytes. The C reader uses 127. Each C++ pass seeks to 0, 1.6, 0.4 and 0 seconds and runs to EOF. A 90-second watchdog limits the test. Each image was read back before launch and the dashboard and fallback verified afterward.
