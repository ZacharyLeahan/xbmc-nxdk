"""Measure footer displacement in a stable 720p60 Full wall selection (Pillow + ffmpeg)."""
import argparse
from collections import Counter
from itertools import groupby
import subprocess

from PIL import Image, ImageChops, ImageStat


def measure(path, start, duration, ffmpeg):
    # Inside the synopsis even at maximum title width. Ignore the selection
    # transition and intentional initial hold when choosing the input interval.
    width, height = 480, 24
    data = subprocess.check_output([
        ffmpeg, "-v", "error", "-ss", str(start), "-i", path, "-t", str(duration),
        "-vf", f"crop={width}:{height}:600:688", "-fps_mode", "passthrough",
        "-pix_fmt", "gray", "-f", "rawvideo", "-",
    ])
    previous = None
    shifts = []
    size = width * height
    for offset in range(0, len(data), size):
        current = Image.frombytes("L", (width, height), data[offset:offset + size])
        if previous is not None:
            region = current.crop((0, 0, width - 10, height))

            def error(dx):
                prior = previous.crop((dx, 0, width - 10 + dx, height))
                return ImageStat.Stat(ImageChops.difference(prior, region)).mean[0]

            shifts.append(min(range(10), key=error))
        previous = current
    if not shifts:
        raise ValueError("Need at least two captured frames")
    print("Frames", len(shifts) + 1, "estimated pixel shifts", sorted(Counter(shifts).items()))
    print("Longest hold (frames)", max((len(list(g)) for v, g in groupby(shifts) if v == 0), default=0))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path")
    parser.add_argument("start", type=float)
    parser.add_argument("duration", type=float)
    parser.add_argument("--ffmpeg", default="ffmpeg")
    measure(**vars(parser.parse_args()))
