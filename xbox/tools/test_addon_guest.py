#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Exercise the actual Estuary Xbox add-on browser on a disposable xemu guest.

Requires Pillow. Reads a guest-specific password from KODI_QA_PASSWORD.
There are no FTP, package installation, system configuration or power actions.
"""

import argparse
import base64
import io
import json
import os
from pathlib import Path
import time
import urllib.request
import xml.etree.ElementTree as ET

PAGES = {"catalog": "games/", "resources": "appearance/", "installed": "installed/",
         "updates": "updates/", "shortcuts": "shortcuts/"}
MARKER = "qa-xbox-packages-"


def make_home(source, out):
    """Create a guest-only copy. Never write over the input or a previous run."""
    text = source.read_text(encoding="utf-8")
    anchor = "<label>$LOCALIZE[39660]</label>"
    if text.count(anchor) != 1 or MARKER in text:
        raise ValueError("Unexpected Home.xml. Use the staged Xbox Estuary file.")
    links = "".join(
        f"<label>QA {key}</label><onclick>ActivateWindow(AddonBrowser,addons://xbox/{path},return)"
        f'</onclick><property name="id">{MARKER}{key}</property></item><item>'
        for key, path in PAGES.items())
    xml = text.replace(anchor, links + anchor)
    ET.fromstring(xml)
    with out.open("x", encoding="utf-8", newline="\n") as output:
        output.write(xml)


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None


class Client:
    def __init__(self, port):
        if not 1024 <= port <= 65535:
            raise ValueError("Use a local high port forwarded to the guest's port 8080.")
        self.base = f"http://127.0.0.1:{port}/"
        self.http = urllib.request.build_opener(urllib.request.ProxyHandler({}), NoRedirect())
        password = os.environ.get("KODI_QA_PASSWORD")
        if not password:
            raise ValueError("Set KODI_QA_PASSWORD to the disposable guest password.")
        self.auth = "Basic " + base64.b64encode(("test:" + password).encode()).decode()

    def call(self, method, params=None, route="jsonrpc"):
        request = urllib.request.Request(
            self.base + route,
            data=json.dumps(dict(id=1, jsonrpc="2.0", method=method, params=params or {})).encode(),
            headers={"Host": "10.0.2.15:8080", "Content-Type": "application/json",
                     "Authorization": self.auth})
        with self.http.open(request, timeout=20) as response:
            data = json.load(response)
        if "result" not in data or data.get("id") != 1:
            raise RuntimeError(f"{method} failed")
        return data["result"]

    def state(self):
        state = self.call("Xbox.GetDashboardStatus")
        if state["players"] or state["ftp"]["connections"]:
            raise RuntimeError("Guest in use. Leave it idle at Home.")
        return state

    def ready(self, window):
        for _ in range(25):
            state = self.state()
            if state["windowid"] == window:
                return state["memory"]
            time.sleep(.4)
        raise RuntimeError(f"Expected window {window}, got {state['windowid']}")

    def press(self, key):
        if self.call("Input." + key) != "OK":
            raise RuntimeError(f"Input {key} failed")
        time.sleep(.8)

    def capture(self, path):
        from PIL import Image

        reply = self.call("tools/call", dict(name="screenshot", arguments={}), "mcp")
        img = Image.open(io.BytesIO(base64.b64decode(reply["content"][0]["data"])))
        frame = img.convert("RGB").resize((640, 360))
        frame.save(path)
        # Exclude the clock and bottom hints.
        return frame.crop((20, 52, 620, 313))


def difference(first, second):
    from PIL import ImageChops
    delta = ImageChops.difference(first, second).convert("L")
    return sum(delta.histogram()[15:])


def visit_tools(client, out):
    """Exercise White and Back for all nine tools, including hidden shortcuts.

    Never press Select here. A wrong selection could change profile preferences.
    Keep the before/after frames so a reviewer can check the actual labels.
    """
    checks = []
    previous = []
    for row in range(1, 10):
        client.ready(10040)
        prefix = out / f"tool-{row}"
        image = client.capture(prefix.with_suffix(".png"))
        if any(difference(image, old) < 1000 for old in previous):
            raise RuntimeError(f"Repeated shortcut screen on row {row}")
        previous.append(image)
        client.press("ContextMenu")
        dialog = client.capture(out / f"tool-{row}-details.png")
        opened = difference(image, dialog)
        if opened < 5000:
            raise RuntimeError(f"No details dialog for shortcut {row}")
        client.press("Back")
        time.sleep(.7)
        restored = client.capture(out / f"tool-{row}-return.png")
        changed = difference(image, restored)
        if changed > 4000:
            raise RuntimeError(f"Back changed the shortcut selection on row {row}")
        checks.append({"row": row, "dialog_changed_pixels": opened,
                       "return_changed_pixels": changed,
                       "browser": client.ready(10040)["available_bytes"]})
        print("White and Back on shortcut", row, flush=True)
        if row < 9:
            client.press("Down")
            time.sleep(.55)
    return checks


def run(args):
    client = Client(args.port)
    sections = {entry["id"] for entry in client.call("Xbox.HomeSections")}
    if not {MARKER + key for key in PAGES}.issubset(sections):
        raise RuntimeError("Missing QA markers. Refusing to drive this dashboard.")
    if client.state()["windowid"] != 10000:
        raise RuntimeError("Start at the guest Home screen with all dialogs closed.")
    if not 1 <= args.rounds <= 10:
        raise ValueError("Use 1 to 10 rounds")
    memory = client.ready(10000)
    if memory["total_bytes"] != args.ram * 1048576:
        raise RuntimeError("Guest RAM does not match the test target.")
    args.out.mkdir(parents=True, exist_ok=False)
    report = {"ram_mib": args.ram, "start": memory["available_bytes"], "checks": []}
    for number in range(1, args.rounds + 1):
        frames = {}
        for page in PAGES:
            client.ready(10000)
            result = client.call("Xbox.OpenHomeSection", {"id": MARKER + page})
            if result != "OK":
                raise RuntimeError(f"{page} link failed")
            client.ready(10040)
            time.sleep(1.3)
            path = args.out / f"{number}-{page}"
            image = client.capture(path.with_suffix(".png"))
            if any(difference(image, earlier) < 1000 for earlier in frames.values()):
                raise RuntimeError(f"Unexpected duplicate page at {page}")
            frames[page] = image
            check = {"round": number, "page": page,
                     "browser": client.ready(10040)["available_bytes"]}
            if page == "shortcuts" and number == 1:
                report["tools"] = visit_tools(client, args.out)
            if page in ("catalog", "resources"):
                client.press("ContextMenu")
                dialog = client.capture(Path(str(path) + "-details.png"))
                check["dialog_changed_pixels"] = difference(image, dialog)
                if check["dialog_changed_pixels"] < 5000:
                    raise RuntimeError(f"White did not show details on {page}")
                client.press("Back")
                time.sleep(.7)
                back = client.capture(Path(str(path) + "-return.png"))
                check["return_changed_pixels"] = difference(image, back)
                if check["return_changed_pixels"] > 4000:
                    raise RuntimeError(f"Back did not restore the {page} screen")
            client.press("Home")
            time.sleep(.7)
            check["home"] = client.ready(10000)["available_bytes"]
            print(number, page, "free bytes in browser", check["browser"], "Home", check["home"],
                  flush=True)
            report["checks"].append(check)
            (args.out / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print("PASS navigation and frame changes. Review the PNGs for content and alignment.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(required=True)
    prep = commands.add_parser("make-home")
    prep.add_argument("source", type=Path)
    prep.add_argument("out", type=Path)
    prep.set_defaults(action=lambda args: make_home(args.source, args.out))
    check = commands.add_parser("run")
    check.add_argument("--port", type=int, required=True)
    check.add_argument("--ram", type=int, choices=[64, 128], required=True)
    check.add_argument("--rounds", type=int, default=2)
    check.add_argument("--out", type=Path, required=True)
    check.set_defaults(action=run)
    args = parser.parse_args()
    args.action(args)


if __name__ == "__main__":
    main()
