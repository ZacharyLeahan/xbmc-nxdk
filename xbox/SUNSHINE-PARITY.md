# Sunshine-client for original Xbox

[Feature comparisons](../README.md#feature-comparisons) · [Review tracker #121](https://github.com/ZacharyLeahan/kodi-omega-xbox/issues/121) · [Omega roadmap #117](https://github.com/ZacharyLeahan/kodi-omega-xbox/issues/117)

Sunshine-client prioritizes the newest picture during interactive streaming. Omega should play a movie at its original pace, preserve pictures and keep sound in sync. Compare the work each player does between receiving a packet and showing a picture. A live stream and a local file need separate scores.

## PC game streaming experiment

January 2, 2027. The [standalone XODK test](xodk/tests/sunshine/README.md) reached a real unpaired Sunshine host in xemu. A separate H.264 packet fixture displayed 60 pictures and recovered on the next keyframe after deliberate packet loss. The next check is authenticated pairing and application listing. Live game video, audio and controller input remain open.

## What we compared

January 1, 2027. Source review of [Sunshine-client](https://github.com/SunshineStream/Sunshine-client/tree/37603f1ebbd7ed3935b59fc14f94898a629b6e8e) (formerly Moonlight-XboxOG, GPL-3.0) and [XbFoundry XBDK](https://github.com/XbFoundry/xbdk/tree/f080f1997d7832a8c7190efd3e1a7f9e5ea6c783). Credit ReenigneArcher and the Sunshine and XbFoundry contributors. [Review notes and attribution](VIDEO-OPTIMIZATION-LEDGER.md) · [Omega caller audit](REDUX-UPSTREAM-CANDIDATES.md)

[Physical Omega results](xodk/tests/playback/integration/local-pair/README.md) cover local playback. We have no matched Sunshine hardware run or relative speed result.

| What a viewer experiences | Sunshine evidence | Omega evidence and open check |
| --- | --- | --- |
| Motion stays smooth in difficult scenes | The [decoder](https://github.com/SunshineStream/Sunshine-client/blob/37603f1ebb/src/streaming/ffmpeg_stream_backend.cpp#L865-L875) favors low latency and skips some filtering and transform work. | Keep movie quality fixed. Replay identical H.264 packets with matched decoder settings and compare output planes before timing. Local MPEG-4 results cannot establish H.264 parity. |
| Pictures arrive on time | The [statistics overlay](https://github.com/SunshineStream/Sunshine-client/blob/37603f1ebb/src/streaming/stats_overlay.cpp#L95-L173) reports receive, decode and render activity. A successful render can still miss a display interval. | Compare [Omega player measurements](port/xbmc/cores/XboxMP4.cpp) with burned-in picture IDs on HDMI. Count missing IDs and long holds separately. Repeat with diagnostics off to measure their cost. |
| Sound keeps pace with the picture | [Session statistics](https://github.com/SunshineStream/Sunshine-client/blob/37603f1ebb/src/streaming/session.cpp#L1240-L1241) expose pending stream work. | Compare queue depletion with captured audio progress and picture cadence. Measure absolute sync separately with a flash and beep. Queue depth alone cannot establish sync. |
| Video displays without corruption | ReenigneArcher's [packing proposal #400](https://github.com/SunshineStream/Sunshine-client/pull/400) checks store alignment. [Overlay fix #403](https://github.com/SunshineStream/Sunshine-client/pull/403) handles inherited state. | [Omega's packed path](port/xbmc/cores/XboxYuy2Pack.h) already uses MMX. XODK MP4 draws planar video directly. Check packed callers for unaligned rows, compare pixels and padding, then verify clean playback after switching titles. |
| Playback recovers after interruption | The [stream backend](https://github.com/SunshineStream/Sunshine-client/blob/37603f1ebb/src/streaming/ffmpeg_stream_backend.cpp) can discard stale work and request a new keyframe. | Test local seek and refill separately from LAN interruption and recovery. Distinguish receiver allocation failures, rejected input and player starvation before changing buffers. |

## Keep the comparison current

At release planning, review Sunshine and XBDK branches, drafts, merged work and closed alternatives under #121. Record the revision, author, license, observed behavior and remaining test for each change. Keep source findings, host checks, xemu and physical evidence separate.

The [Sunshine SDK migration](https://github.com/SunshineStream/Sunshine-client/pull/395) informs the SDK work in #117. Omega's [existing probe](port/tests/xbdk-video/README.md) uses XBDK packages with NXDK. Phase 4a calls for building Omega itself with XBDK. Phase 5 compares that build with primary XODK and patched NXDK on the same Xbox.
