# Physical H.264 control and Rowsafe diagnostic

January 2, 2027 · [#137](https://github.com/ZacharyLeahan/kodi-omega-xbox/issues/137) · [Session, input and image digests](../../../../../HARDWARE-QUEUE.md) · [Timings](timings.csv) · [HDMI observations](screen.csv)

Rowsafe reduced decoder time on this Xbox in both test orders. **Neither selected second fits the one-second budget.** These measurements do not establish an integrated improvement or qualify Beta 2. No production decoder changed. Further H.264 research is deferred.

## Video-only measurements

On a 733 MHz Xbox with 128 MiB and kernel 1.0.5838.1, Victus ran A (stock) and B (Rowsafe) in AA AB BA BA AB AA order with a fresh title and request for each step. The two AA pairs measure repeatability. All 12 steps passed request, staged image readback, claim, output, clock and completion checks with independent timed boot records. The reference fixture is embedded in each diagnostic. No audio or presentation is included in these service times. Each sample covers 24 decoder sends. The IDR used to start decoding precedes the scored packets. B-frame reordering prevents mapping packet numbers directly to displayed frames.

| Scene | IDR | Stock range, ms | Rowsafe range, ms | Median saving per send | Mean change AB / BA |
| --- | ---: | ---: | ---: | ---: | ---: |
| Hard | 10339 | 2896.006–2896.373 | 2794.538–2794.698 | 4.230 ms | −3.506% / −3.506% |
| Easier | 2494 | 1116.037–1116.243 | 1072.245–1072.375 | 1.828 ms | −3.929% / −3.932% |

The reader marked the experiment pending independent review. A separate arithmetic check on Mesh reproduced the 4.230 and 1.828 ms savings from the raw timing counts and per-boot frequencies. This checks the calculation only. Both calculations use the same console runs. It does not confer hardware permission or training eligibility. Keep the measured pairs separate from the clean HDMI observations below. The original dormant pilots were never launched.

* Capsule SHA-256 `10d8f44d132f9ca0fb9896d0d2ed24ca2c6aa4f4a9917b832404347b6b0a2be4`
* Plan `6f4dbf06f92806e3c7146bd9da3fdbf19154b72168a4f38b9ca7d4dbd5e9ca23`
* Final ledger `ebe4d7ca46bee85d8d5ade4c24920b732b71a1205625a62ba57305436e034f4e`
* Canonical report identity `cfc9dc229452d21c3a8837c463610f8c935cd5ef4fddde5f8dd0bb41b0260dbc`

## Integrated clean stock

Victus used the HD Release at 4ea9c3017c with the default full filter and a new portable profile. The operator read back all 2,102 files including the original local 234,210,502-byte Peach target, H.264 High 1280×720p24 and 48 kHz stereo AAC. The operator captured 720p60 with the matching HDMI stereo endpoint at 44.1 kHz, retaining receiver PTS. Times use the host clock. The console date was inaccurate and the displayed clock changed across title boots. No manual clock correction. No independent absolute A/V latency calibration.

The initial 72-second recording reached 37.333 s by player clock. Separate recordings followed seeks to 88 and 414 s. The player reached 112.724 and 433.541 s respectively. An attempted restart stayed on a resume prompt and returned RPC −32602. The menu recording was excluded. P2 selected Play from beginning. A fresh 110-second capture reached 56.405 s. The player advanced only 50.347 s over roughly 97 s between two position checks on this last run.

The automatic opening alignment failed. Fixed initial hints in screen.csv allowed limited sound matches. No timestamp gaps were flagged in the captured audio but the source matches have substantial gaps and offset changes. The regular audio-bracketed scorer identified no complete target interval. Absolute sync, mute duration, sustained cadence and loss rates are unresolved.

As a separate exploratory check, compare each captured sample against all 14,315 source descriptors from the film audit. Retain the same luma normalization, error below 0.05, rival above 1.35 × best + 0.0002 and both spatial halves agreeing. Remove only the audio-based search restriction. Keep ambiguous samples unknown. In the seek recordings, frames [2513,2537) occupied 80 consecutive ticks (1.333 s) and [10379,10403) occupied 205 (3.417 s). All 24 IDs in each were observed in order without unknowns inside those intervals. Longest observed holds were four and ten ticks. These results show slow playback even where every picture is visible. They cannot establish A/V sync. Only 64 and 59 distinct candidates were identified in [553,793) across the two opening recordings respectively. No accepted IDs in [793,1033). Sparse matching cannot prove skipped pictures.

## Restoration

Stock was removed and the dashboard verified before diagnostics. Each diagnostic used an independent directory. After checking all returned files against local evidence, removed those 12 directories and confirmed the active, fallback and frozen executables. At 08:17:58 Eastern the dashboard reported Home, zero players, zero connections, downloads and uploads. HDMI confirmed Home at 08:18:02. Older Atlas directories were outside this session. Raw records remain private. No further hardware window is reserved.

[Final Victus handoff and smoke check](ACCEPTANCE.md)
