"""Measure Games wall HDMI captures. Requires ffmpeg and Pillow."""
import argparse
import csv
import json
import re
import subprocess
import sys
from bisect import bisect_left
from pathlib import Path

from PIL import Image, ImageChops, ImageStat


LAYOUTS = {
    "small": (194, 181, 3, 146, 9, 5),
    "medium": (355, 302, 2, 236, 5, 3),
    "large": (446, 453, 4, 393, 4, 2),
}


def extract_regions(frame, size):
    width, height, inset, cover, columns, rows = LAYOUTS[size]
    regions = [frame.crop((7, 13, 50, 23)).convert("L")]
    for row in range(rows):
        for column in range(columns):
            x = int((50 + (column + 0.5) * width) / 4)
            y = int((88 + row * height + inset + cover / 2) / 4)
            patch = frame.crop((x - 10, y - 9, x + 10, y + 9))
            regions.append(patch.resize((6, 6), Image.Resampling.BOX))
    return regions


def difference(a, b):
    return sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / len(a.getbands())


def nearest(times, target):
    pos = min(bisect_left(times, target), len(times) - 1)
    if pos and target - times[pos - 1] <= times[pos] - target:
        return pos - 1
    return pos


def measure(times, frames, event):
    start, release = event["start"], event["release"]
    end = release + event["dwell"] - 160
    if times[0] > start - 100 or times[-1] < end:
        return {"status": "incomplete capture"}
    before, reference = nearest(times, start - 100), nearest(times, end)
    earlier = nearest(times, end - 150)
    visible = range(bisect_left(times, start), reference + 1)
    counter = next((round(times[i] - start) for i in visible
                    if difference(frames[i][0], frames[before][0]) > 1), None)
    tiles = [tile for tile in range(1, len(frames[reference]))
             if difference(frames[reference][tile], frames[earlier][tile]) < 4
             and difference(frames[reference][tile], frames[before][tile]) > 10]
    result = {"status": "measured" if tiles else "no changed stable patches",
              "counter_ms": counter, "changed_tiles": len(tiles)}
    if tiles:
        first = bisect_left(times, release)
        for i in range(reference - 1, first - 1, -1):
            if any(difference(frames[i][n], frames[reference][n]) > 7 for n in tiles):
                first = i + 1
                break
        result["release_to_settle_ms"] = round(times[first] - release)
        result["input_to_settle_ms"] = round(times[first] - start)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path, help="480x270 MKV with .frames and .events.json siblings")
    parser.add_argument("size", choices=LAYOUTS)
    parser.add_argument("--ffmpeg", default="ffmpeg")
    args = parser.parse_args()
    log = args.capture.with_suffix(".frames").read_text(errors="replace")
    times = [float(x) * 1000 for x in re.findall(r"\bn:\s*\d+ pts:\s*\d+ pts_time:([0-9.]+)", log)]
    events = json.loads(args.capture.with_suffix(".events.json").read_text())
    command = [args.ffmpeg, "-v", "error", "-i", str(args.capture), "-vf", "settb=1/30,setpts=N",
               "-fps_mode", "passthrough", "-pix_fmt", "rgb24", "-f", "rawvideo", "pipe:1"]
    frames = []
    with subprocess.Popen(command, stdout=subprocess.PIPE) as decoder:
        while raw := decoder.stdout.read(480 * 270 * 3):
            frames.append(extract_regions(Image.frombytes("RGB", (480, 270), raw), args.size))
    # showinfo may log a trailing frame after the muxer has reached its cutoff.
    if decoder.returncode or not frames or not 0 <= len(times) - len(frames) <= 2:
        parser.error(f"unmatched frames: {len(times)} timestamps, {len(frames)} decoded")
    times = times[:len(frames)]
    writer = csv.DictWriter(sys.stdout, ["step", "index", "status", "counter_ms", "changed_tiles",
                                         "release_to_settle_ms", "input_to_settle_ms"])
    writer.writeheader()
    for i, event in enumerate(events):
        writer.writerow({"step": i, "index": event.get("offset"), **measure(times, frames, event)})


if __name__ == "__main__":
    main()

