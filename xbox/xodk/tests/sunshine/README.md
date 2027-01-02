# Sunshine host and H.264 video in xemu

January 2, 2027. Standalone XODK test on Omega f4f067c9cd. Keep it separate from movie playback. The dashboard has no PC Games menu yet.

The guest uses DHCP and queries the real portable Sunshine host at the xemu NAT gateway on port 51989. It checks the server name, version, HTTPS port, H.264 capability and idle state. The HTTP response is untrusted discovery metadata. It cannot authorize a launch or establish a paired identity.

A separate Python sender on Windows sends an FFmpeg test pattern to the guest over loopback UDP after the guest requests the fixture. This substitutes for the video channel only. No desktop was streamed or game launched. The fixture uses unencrypted RTP, a single block per picture, no parity, the eight-byte Sunshine frame header, 1,008-byte padded payloads and a sequence rollover. The receiver validates fragment order and trims the last payload. FFmpeg decodes H.264 in the guest. Kodi's XboxYuy2Pack and SDL present the 320×180 image at 640×480 with letterboxing.

## Evidence

Windows, xemu 0.8.140 (04ff7fb4), 128 MiB configured, normal title memory limit, OXOS 0.4.14, XODK 0.1.16-BETA, LLVM 21, stock Xbox FFmpeg n9.1, host FFmpeg 9.0.2. The test pattern has 60 pictures at 15 fps with IDRs every 15 pictures. The final guest framebuffer showed the test image, host name OmegaLab and frame 60. The guest counters measure SDL presentations, not display cadence.

| Run | UDP packets | Decoded | Presented | Guest and host rolling YUV checksum |
| --- | ---: | ---: | ---: | ---: |
| Clean | 257 | 60 | 60 | 758011047 |
| First fragment of frame 19 omitted | 256 | 48 | 48 | 2146134883 |

Three remaining fragments of picture 19 were rejected. The guest skipped dependent pictures and resumed on IDR 31. The reference skips pictures 19 through 30. The checksum is computed over every visible Y, U and V byte in order with unsigned 32-bit arithmetic. The host unit test separately exercises wraparound, incomplete or mismatched fragments, truncation, duplicate endings and padding.

| Artifact | SHA-256 |
| --- | --- |
| Sunshine-Windows-AMD64-lite.zip | 233008e46f4c0e501a586cbfd6c4fd4a4c0d414a0b5fc7f13c070eb92ec3824b |
| libavcodec.a | 1620e6bb1edc9b59dd2d793a12d98cf927bafe560fe8c25af276cd59af09ec83 |
| default.xbe | 578f68a86a2a74da5c980a229aa79f2e0e8d58e2b60c88c1c1d0111500983561 |
| probe.iso | 40b6b82c084bfb583a6882b92bf1fe09e8b7a25a00ae07542b203d84d758cb52 |

## Reproduce

In MSYS2 at the repo root set XODK_SDK, XODK_LLVM and FFMPEG_PREFIX to the SDK, LLVM root and existing Xbox FFmpeg installation. Use a fresh build directory.

~~~sh
out=xbox/build/sunshine
mkdir -p "$out/disc"
make -f xbox/xodk/tests/sunshine/Makefile
cp "$out/title/xbox/default.xbe" "$out/disc/"
(cd "$out" && "$XODK_SDK/bin/extract-xiso.exe" -c disc probe.iso)
g++ -std=c++20 -Ixbox/xodk/application xbox/xodk/tests/sunshine/receiver_test.cpp xbox/xodk/application/sunshine/VideoReceiver.cpp -o "$out/test.exe"
"$out/test.exe"
~~~

Extract [the portable Sunshine host](https://github.com/LizardByte/Sunshine/releases/tag/v2026.914.233613) into xbox/build/sunshine/host so Sunshine/sunshine.exe is beneath it. Use a dedicated portable copy. With native Windows Python, supply absolute executable paths and a private directory containing bios.bin, disk.qcow2 and eeprom.bin. The script copies the scratch disk and EEPROM, starts Sunshine on 127.0.0.1 with input disabled and starts a fresh NAT guest. Sunshine logs mDNS registration even with loopback binding. Keep the generated host configuration, credentials, RAM and captures local.

~~~powershell
$test = "xbox/xodk/tests/sunshine/run.py"
python $test --out xbox/build/sunshine --inputs $private --xemu $xemu --ffmpeg $ffmpeg
python $test --out xbox/build/sunshine --inputs $private --xemu $xemu --ffmpeg $ffmpeg --drop
~~~

## Next acceptance test

Pair with a consenting host using a supported Moonlight client library, confirm its identity on reconnect, and list its actual applications over authenticated HTTPS. Then negotiate RTSP and verify a real video stream, audio, controller return and clean disconnect. The test receiver lacks reordering, multi-block FEC, encrypted video and active keyframe requests. Keep it confined to fixtures. No Xbox hardware performance claim.

Credit to iVoiDWARANTiES for [Flux](https://github.com/iVoiDWARANTiES/Flux/releases/tag/v0.26.0), the Sunshine and Moonlight maintainers for the [sender layout](https://github.com/LizardByte/Sunshine/blob/63d35f702ee9e362e43263742981836ec0710384/src/stream.cpp) and [receiver protocol reference](https://github.com/moonlight-stream/moonlight-common-c/blob/44e770af3c04c440bca21856785bde3e936bf163/src/Video.h). This test uses a new implementation and links no Moonlight library.
