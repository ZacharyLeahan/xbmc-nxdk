# Kodi playback core on XODK

This Xbox title runs the same CXboxMP4 playback loop as the NXDK port with an SDL3 host for NV2A presentation, audio and controller input. The full XODK application in xbox/xodk/application includes the Movies library and its resume dialog.

Use XODK 0.1.11, LLVM 21 and a clean FFmpeg n9.1 source tree. Put the LLVM tools on PATH, set XODK_SDK to the extracted SDK, and run from the repository root in Bash.

```sh
chmod +x xbox/xodk/player/ffmpeg-cc
bash xbox/xodk/player/build-ffmpeg.sh /path/to/FFmpeg-n9.1
make -f xbox/xodk/player/Makefile
```

Deploy the player to its own writable Xbox HDD directory. Beside default.xbe, put the absolute Xbox AVI path on line one of movie.txt and the initial position in seconds on line two. The tested configuration decodes MPEG-4 Part 2 and stereo MP3. A toggles pause, left and right seek ten seconds, and B saves the path and position to bookmark.txt and returns to the dashboard. Copy bookmark.txt to movie.txt to replay from that position. playback.log records counters and the first displayed stream timestamp.

Kodi requests compact OpenDML indexes on titles with a 64 MiB budget and
for files larger than 2 GiB on expanded consoles. For interleaved MPEG-4/MP3
AVI, the demuxer keeps every video keyframe, periodic packet positions, and
the positions bounding each index chunk. It still reads every media packet.
A seek starts at a known audio packet and resumes video at its keyframe.
Audio-directed seeks, arbitrary-frame seeks and non-interleaved playback
restore the dense indexes from the original OpenDML directory.

### Checking AVI seek accuracy

Build the host FFmpeg libraries with `avi-compact-index.patch` followed by
`avi-video-index.patch` and
point `PKG_CONFIG_PATH` at that build. From the repository root, run these
commands in a temporary output directory by setting `out` to its path.

```sh
mkdir -p "$out"
tests=xbox/xodk/player/tests
ffmpeg -v error -y -f lavfi -i testsrc2=size=160x96:rate=24 \
  -f lavfi -i sine=frequency=937:sample_rate=48000 -t 12 -c:v mpeg4 -bf 0 \
  -g 12 -q:v 4 -ac 2 -c:a libmp3lame -b:a 128k "$out/short.avi"
python3 "$tests/opendml-fixture.py" "$out/short.avi" "$out/indexed.avi"
cc -std=c17 "$tests/avi-seek.c" -o "$out/avi-seek" \
  $(pkg-config --static --cflags --libs libavformat libavcodec libavutil)
"$out/avi-seek" "$out/indexed.avi"
```

The test compares the positions, timestamps and sizes of audio and video packets
after seven forward and backward seeks, then checks that both audio-directed and arbitrary-frame video seeks
restore the dense indexes. It also accepts a full-length two-stream OpenDML AVI.
