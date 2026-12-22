#!/usr/bin/env python3
"""Check Omega's skin in a fresh portable Windows Kodi, as CI does.

    python ci-check.py --kodi DIR --out DIR

DIR for --kodi is an unpacked Kodi 21 (it holds kodi.exe) with no profile yet.
The check writes a profile (windowed 1280x720, JSON-RPC on 127.0.0.1:--port),
installs the skin with sync-omega.py, starts Kodi, selects the skin, walks
the main screens with walk.py and quits. Screenshots and kodi.log go to --out.

It fails when Kodi doesn't come up with the Omega skin, a screen can't be
walked, or kodi.log has an error not in the expected lists below, or a skin warning.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import time
import urllib.request
from pathlib import Path

HERE = Path(__file__).resolve().parent
SKIN = "skin.omega"
ADDONS = (SKIN, "plugin.omega.play", "script.omega.reload")

# Errors that are expected on Windows because the feature is Xbox code (see
# README "What breaks without Xbox code"). Anything else fails the check.
XBOX_ONLY = [
    r"addons://xbox/",
    r"Xbox\.(AppUpdate|Updates|Find\w+Art)",
    r"XboxLook|XboxPreset|visualization\.xbox",
    r"xboxgames://preview",
    r"has been asked to focus, but it can't",  # a view the PC wall doesn't offer
]

# CI machines have no sound card or GPU: Kodi runs silent, on WARP.
NO_SOUND_OR_GPU = [
    r"ActiveAE|CAESink|OpenSink",
    r"DX::DeviceResources::CreateDeviceResources",
]

# A new profile's first start.
FIRST_START = [
    r"settings file doesn't contain <resolutions>",
    r"unable to load settings from special://masterprofile/guisettings\.xml",
]

# Kodi logs these skin mistakes only as warnings, so they're checked too.
SKIN_WARNINGS = [
    r"Skin has invalid",
    r"[Ii]nvalid (include|variable|expression|constant|param)",
    r"unknown control type",
    r"[Uu]nable to load|[Ff]ailed to load|XML [Ee]rror|[Ee]rror loading",
    r"CGUIIncludes|CGUIControlFactory|CGUIWindow::Load",
]

GUISETTINGS = """<settings version="2">
    <setting id="videoscreen.screenmode">WINDOW</setting>
    <setting id="window.width">1280</setting>
    <setting id="window.height">720</setting>
    <setting id="services.webserver">true</setting>
    <setting id="services.webserverport">{port}</setting>
    <setting id="services.webserverauthentication">false</setting>
    <setting id="debug.screenshotpath">{shots}</setting>
    <setting id="filelists.showparentdiritems">false</setting>
    <setting id="general.addonupdates">2</setting>
    <setting id="general.addonnotifications">false</setting>
</settings>
"""


PORT = 8090


def rpc(method, params=None, timeout=20):
    body = json.dumps({"jsonrpc": "2.0", "id": 1, "method": method, "params": params or {}}).encode()
    request = urllib.request.Request(f"http://127.0.0.1:{PORT}/jsonrpc", body,
                                     {"Content-Type": "application/json"})
    return json.load(urllib.request.urlopen(request, timeout=timeout))


def wait_for_kodi(seconds=180):
    end = time.time() + seconds
    while time.time() < end:
        try:
            if rpc("JSONRPC.Ping", timeout=3).get("result") == "pong":
                return
        except OSError:
            pass
        time.sleep(2)
    raise SystemExit(f"Kodi did not answer on 127.0.0.1:{PORT}")


def window():
    return rpc("GUI.GetProperties", {"properties": ["currentwindow"]})["result"]["currentwindow"]


def select_skin():
    """Enable the copied add-ons and switch to the Omega skin."""
    for addon in ADDONS:
        rpc("Addons.SetAddonEnabled", {"addonid": addon, "enabled": True})
    rpc("Settings.SetSettingValue", {"setting": "lookandfeel.skin", "value": SKIN})
    # Kodi asks whether to keep the new skin and reverts after a timeout.
    for _ in range(30):
        time.sleep(1)
        if window()["id"] == 10100:  # the yes/no dialog
            rpc("Input.ButtonEvent", {"button": "left", "keymap": "KB"})
            time.sleep(0.5)
            rpc("Input.Select")
            break
    for _ in range(20):
        time.sleep(1)
        value = rpc("Settings.GetSettingValue", {"setting": "lookandfeel.skin"})["result"]["value"]
        if value == SKIN and window()["id"] != 10100:
            return
    raise SystemExit(f"the skin is {value}, not {SKIN}")


def log_errors(log: Path):
    unexpected, expected = [], 0
    for line in log.read_text(encoding="utf-8", errors="replace").splitlines():
        match = re.search(r" (error|fatal|warning) <[^>]*>: (.*)", line)
        if not match:
            continue
        if match.group(1) == "warning" and not any(re.search(p, match.group(2)) for p in SKIN_WARNINGS):
            continue
        if any(re.search(pattern, match.group(2)) for pattern in XBOX_ONLY + NO_SOUND_OR_GPU + FIRST_START):
            expected += 1
        else:
            unexpected.append(match.group(2))
    return unexpected, expected


def main() -> int:
    global PORT
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--kodi", type=Path, required=True, help="unpacked Kodi 21 (holds kodi.exe)")
    parser.add_argument("--out", type=Path, required=True, help="where screenshots and kodi.log go")
    parser.add_argument("--port", type=int, default=PORT,
                        help="JSON-RPC port, away from a day-to-day Kodi on 8089")
    args = parser.parse_args()
    PORT = args.port
    kodi, out = args.kodi.resolve(), args.out.resolve()
    shots = out / "screenshots"
    shots.mkdir(parents=True, exist_ok=True)

    userdata = kodi / "portable_data" / "userdata"
    userdata.mkdir(parents=True, exist_ok=True)
    (userdata / "guisettings.xml").write_text(GUISETTINGS.format(shots=str(shots) + os.sep, port=PORT),
                                              encoding="utf-8")
    subprocess.run([sys.executable, str(HERE / "sync-omega.py"), "--kodi", str(kodi), "--no-reload"],
                   check=True)

    process = subprocess.Popen([str(kodi / "kodi.exe"), "-p"], cwd=kodi)
    failure = None
    try:
        wait_for_kodi()
        time.sleep(5)  # first start: let the add-on scan finish
        select_skin()
        print("skin:", SKIN)
        env = dict(os.environ, OMEGA_SHOTS=str(shots), OMEGA_RPC_PORT=str(PORT))
        walked = subprocess.run([sys.executable, str(HERE / "walk.py"), "ci"], env=env,
                                capture_output=True, text=True, timeout=600)
        print(walked.stdout, walked.stderr, sep="")
        if walked.returncode:
            failure = "walk.py failed"
        missing = [line for line in walked.stdout.splitlines() if "no screenshot" in line or "could not focus" in line]
        if missing:
            failure = "; ".join(missing)
    finally:
        try:
            rpc("Application.Quit", timeout=5)
        except OSError:
            pass
        try:
            process.wait(timeout=60)
        except subprocess.TimeoutExpired:
            process.kill()

    log = kodi / "portable_data" / "kodi.log"
    shutil.copy2(log, out / "kodi.log")
    unexpected, expected = log_errors(log)
    print(f"kodi.log: {expected} expected error(s), {len(unexpected)} other error(s) or skin warning(s)")
    for line in sorted(set(unexpected)):
        print("  ", line)
    if unexpected:
        failure = failure or "kodi.log has unexpected errors or skin warnings"
    if failure:
        print("FAIL:", failure)
        return 1
    print("PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
