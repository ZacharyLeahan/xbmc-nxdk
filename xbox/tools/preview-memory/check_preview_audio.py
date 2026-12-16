#!/usr/bin/env python3
"""Check music -> silent tile -> mono tile on a physical Xbox with HDMI capture.

Start on an audible mono game on the wall. The game one row above must have
a confirmed silent preview. Use two album:song ID pairs from Xbox.HomeMusic.
Pass a Windows DirectShow audio input. The capture stays in memory.
"""
import argparse
from array import array
import json
import math
import statistics
import subprocess
import threading
import time
from urllib.request import Request, urlopen


def levels(raw):
    samples = array("h", raw)
    left, right = samples[::2], samples[1::2]

    def rms(channel):
        return math.sqrt(sum(i * i for i in channel) / len(channel))

    return rms(left), rms(right), rms([x - y for x, y in zip(left, right)])


def validate_preview(tail, silent):
    if len(tail) < 12:
        raise RuntimeError("Capture stalled")
    left, right, diff = [statistics.median(c) for c in zip(*tail[-4:])]
    if silent and max(left, right) > 30:
        raise RuntimeError("Unexpected sound in silent preview")
    if not silent and (min(left, right) < 100 or diff > 0.1 * max(left, right)):
        raise RuntimeError("Missing audio or mismatched mono channels")
    return left, right, diff


def check(args):
    if args.cycles < 1:
        raise ValueError("Expected at least one cycle")
    def rpc(method, **params):
        body = json.dumps(dict(id=1, jsonrpc="2.0", method=method, params=params))
        request = Request(args.url, body.encode(), {"Content-Type": "application/json"})
        with urlopen(request, timeout=15) as response:
            reply = json.load(response)
        if "error" in reply:
            raise RuntimeError(f"{method}: {reply['error']}")
        return reply["result"]

    def require_wall():
        status = rpc("Xbox.GetDashboardStatus")
        if status["players"] or status["window_name"] != "programs":
            raise RuntimeError("Expected idle Games wall")

    require_wall()
    tracks = []
    for pair in args.tracks:
        album, song = pair.split(":")
        tracks.append(dict(folders=["albums", album], play=song))
    capture = subprocess.Popen(
        [args.ffmpeg, "-nostdin", "-loglevel", "error", "-f", "dshow",
         "-i", "audio=" + args.input, "-ac", "2", "-ar", "44100", "-f", "s16le", "-"],
        stdout=subprocess.PIPE)
    blocks = []

    def read():
        while True:
            raw = capture.stdout.read(44100)  # 250 ms, stereo S16
            if len(raw) != 44100:
                return
            blocks.append(levels(raw))

    thread = threading.Thread(target=read)
    thread.start()
    playing = False
    try:
        time.sleep(2)
        if not blocks:
            raise RuntimeError("No HDMI samples")
        for i in range(2 * args.cycles):
            start = len(blocks)
            rpc("Xbox.HomeMusic", **tracks[i % 2])
            playing = True
            time.sleep([1.7, 3.8, 0.95, 2.5][i % 4])
            rpc("Player.Stop", playerid=0)
            playing = False
            time.sleep([0.14, 0.8, 1.4, 0.36][i % 4])
            require_wall()
            # Skip buffered audio from the preceding preview. The two test
            # songs must both contain sustained sound on both channels.
            if sum(min(x, y) > 300 for x, y, _ in blocks[start + 2:]) < 2:
                raise RuntimeError("No music detected")
            silent = i % 2 == 0
            rpc("Input.Up" if silent else "Input.Down")
            first = len(blocks)
            time.sleep(4)
            tail = blocks[first:]
            left, right, diff = validate_preview(tail, silent)
            print(f"{i + 1} silent={silent} RMS L={left:.1f} R={right:.1f} "
                  f"difference={diff:.1f}", flush=True)
    finally:
        capture.terminate()
        capture.wait()
        thread.join()
        if playing:
            rpc("Player.Stop", playerid=0)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("url", help="LAN JSON-RPC endpoint")
    parser.add_argument("tracks", nargs=2, metavar="ALBUM:SONG")
    parser.add_argument("--input", required=True, help="DirectShow capture device name")
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--cycles", default=6, type=int)
    check(parser.parse_args())
