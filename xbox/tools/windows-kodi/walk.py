"""Walk the main Omega screens in portable Kodi with keyboard events.

python walk.py [prefix]   -> screenshots/<prefix>-<screen>.png
Uses JSON-RPC on 127.0.0.1:8089. Keys go through Kodi's keyboard keymap
(Input.ButtonEvent, keymap KB), the same path as a real key press.
"""
import json
import os
import shutil
import sys
import time
import urllib.request
from pathlib import Path

# Kodi's screenshot folder (debug.screenshotpath); ci-check.py sets OMEGA_SHOTS.
SHOTS = Path(os.environ.get("OMEGA_SHOTS") or
             Path(__file__).resolve().parents[3].parent / "kodi-omega-pc" / "screenshots")


def rpc(method, params=None):
    body = json.dumps({"jsonrpc": "2.0", "id": 1, "method": method, "params": params or {}}).encode()
    port = os.environ.get("OMEGA_RPC_PORT", "8089")
    req = urllib.request.Request(f"http://127.0.0.1:{port}/jsonrpc", body, {"Content-Type": "application/json"})
    return json.load(urllib.request.urlopen(req, timeout=20))


def key(name, wait=0.8):
    rpc("Input.ButtonEvent", {"button": name, "keymap": "KB", "holdtime": 0})
    time.sleep(wait)


def shot(prefix, name):
    before = set(SHOTS.glob("screenshot*.png"))
    rpc("Input.ExecuteAction", {"action": "screenshot"})
    for _ in range(20):
        time.sleep(0.3)
        new = set(SHOTS.glob("screenshot*.png")) - before
        if new:
            time.sleep(0.5)
            target = SHOTS / f"{prefix}-{name}.png"
            target.unlink(missing_ok=True)
            shutil.move(str(new.pop()), target)
            window = rpc("GUI.GetProperties", {"properties": ["currentwindow"]})["result"]["currentwindow"]
            print(f"{target.name}: {window['label']} ({window['id']})")
            return
    print(f"{name}: no screenshot")


def focused():
    labels = rpc("XBMC.GetInfoLabels", {"labels": ["System.CurrentControl"]})["result"]
    return labels["System.CurrentControl"]


def home(item="Play"):
    """Open Home and move the side menu to the named item with the keyboard."""
    rpc("GUI.ActivateWindow", {"window": "home"})
    time.sleep(2)
    for _ in range(8):
        if focused() == item:
            return
        key("down", 0.4)
    print(f"could not focus {item}, at {focused()}")


def main():
    prefix = sys.argv[1] if len(sys.argv) > 1 else "walk"
    home("Play")
    shot(prefix, "01-home")
    home("Watch"); shot(prefix, "02-home-watch")
    key("return", 4); shot(prefix, "03-movies")
    home("Play"); key("return", 5); shot(prefix, "04-games-consoles")
    home("Apps"); shot(prefix, "05-home-apps")
    key("return", 5); shot(prefix, "06-apps")
    rpc("GUI.ActivateWindow", {"window": "settings"})
    time.sleep(3)
    shot(prefix, "07-settings")
    key("return", 3); shot(prefix, "08-settings-first")
    home("Play")


if __name__ == "__main__":
    main()
