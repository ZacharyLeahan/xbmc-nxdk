"""Copy Omega's skin and controller mapping from the repo into portable Kodi.

Usage:  python sync-omega.py [--kodi FOLDER] [--no-reload]

FOLDER is the unpacked portable Kodi 21 (the folder holding kodi.exe). It
defaults to kodi-omega-pc/app beside this checkout.

The skin is built the way xbox/prepare.py builds the Xbox tree: files listed in
xbox/shared-files.txt come from the repo root, and xbox/port/ overrides them.
It is installed as the add-on skin.omega so stock Estuary stays untouched.

xbox-controls.xml uses the original Xbox's <gamepad> button names. Kodi on
Windows reads an Xbox controller as game.controller.default, so it is written
again as a <joystick> keymap. Stock gamepad.xml is not copied: Kodi's own
joystick.xml already covers it.

If portable Kodi is running, the script reloads the skin and keymaps in place
through a small add-on (script.omega.reload) over JSON-RPC on 127.0.0.1:8089.
Otherwise the changes load the next time Kodi starts. New Omega strings need a
Kodi restart.
"""
import argparse
import json
import re
import shutil
import sys
import urllib.request
import xml.etree.ElementTree as ET
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
KODI = REPO.parent / "kodi-omega-pc" / "app"
PROFILE = KODI / "portable_data"
SKIN = "addons/skin.estuary/"

# Original Xbox <gamepad> names -> Kodi 21 game.controller.default names.
# The 360/One pad has no White or Black: they go to the bumpers.
BUTTONS = {
    "a": "a", "b": "b", "x": "x", "y": "y", "start": "start", "back": "back",
    "white": "leftbumper", "black": "rightbumper",
    "dpadup": "up", "dpaddown": "down", "dpadleft": "left", "dpadright": "right",
    "leftthumbbutton": "leftthumb", "rightthumbbutton": "rightthumb",
    "lefttrigger": "lefttrigger", "righttrigger": "righttrigger",
    "leftanalogtrigger": "lefttrigger", "rightanalogtrigger": "righttrigger",
}
STICKS = {
    "leftthumbstick": ("leftstick", None),
    "rightthumbstickup": ("rightstick", "up"), "rightthumbstickdown": ("rightstick", "down"),
    "rightthumbstickleft": ("rightstick", "left"), "rightthumbstickright": ("rightstick", "right"),
    "leftthumbstickup": ("leftstick", "up"), "leftthumbstickdown": ("leftstick", "down"),
    "leftthumbstickleft": ("leftstick", "left"), "leftthumbstickright": ("leftstick", "right"),
}


def skin_files(repo):
    xbox = repo / "xbox"
    files = {}
    for name in (xbox / "shared-files.txt").read_text(encoding="utf-8").splitlines():
        if name.startswith(SKIN):
            files[name[len(SKIN):]] = repo / name
    port = xbox / "port" / SKIN
    for source in port.rglob("*"):
        if source.is_file():
            files[source.relative_to(port).as_posix()] = source
    return files


# The Xbox serves these from C++. On a PC the Play add-on answers them, so the
# PC copy of the skin links there. The rest of each path stays the same.
PC_LINKS = [
    (b"consoles://", b"plugin://plugin.omega.play/consoles/"),
    (b"xboxgames://", b"plugin://plugin.omega.play/xboxgames/"),
    # The Xbox labels a console's page with its name. An add-on's page is
    # named after the add-on; the console is in its category instead.
    (b"Container.FolderName,", b"Container.PluginCategory,"),
]
PLAY = "plugin.omega.play"


def sync_play(repo):
    """Install the PC Play add-on, with the console intros from the C++ table."""
    source = Path(__file__).resolve().parent / PLAY
    target = PROFILE / "addons" / PLAY
    shutil.copytree(source, target, dirs_exist_ok=True,
                    ignore=shutil.ignore_patterns("__pycache__"))
    header = (repo / "xbox/port/xbmc/platform/xbox/filesystem/ConsoleIntros.h").read_text(encoding="utf-8")
    start = header.index("consoleIntros[] = {")
    body = header[start:header.index("};", start)]
    intros = {}
    for entry in re.findall(r'\{(".*?)\}', body, re.S):
        name, facts, *summary = re.findall(r'"((?:[^"\\]|\\.)*)"', entry)
        intros[name] = {"facts": facts, "summary": "".join(summary)}
    (target / "resources").mkdir(exist_ok=True)
    (target / "resources" / "intros.json").write_text(json.dumps(intros, indent=1, ensure_ascii=False),
                                                       encoding="utf-8")
    print(f"{PLAY}: installed, {len(intros)} console intros")


def sync_skin(repo):
    target = PROFILE / "addons" / "skin.omega"
    files = skin_files(repo)
    changed = 0
    for name, source in files.items():
        out = target / name
        data = source.read_bytes()
        if name == "addon.xml":
            data = data.replace(b'id="skin.estuary"', b'id="skin.omega"', 1)
            data = data.replace(b'name="Estuary"', b'name="Omega"', 1)
        if name.endswith(".xml"):
            for xbox_link, pc_link in PC_LINKS:
                data = data.replace(xbox_link, pc_link)
        if out.is_file() and out.read_bytes() == data:
            continue
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(data)
        changed += 1
    # Files removed from the repo leave the copy too.
    removed = 0
    for old in sorted(target.rglob("*"), reverse=True):
        rel = old.relative_to(target).as_posix()
        if old.is_file() and rel not in files:
            old.unlink()
            removed += 1
    print(f"skin.omega: {len(files)} files, {changed} updated, {removed} removed")


def convert_keymap(source, target):
    root = ET.parse(source).getroot()
    out = ET.Element("keymap")
    skipped = set()
    for window in root:
        pad = window.find("gamepad")
        if pad is None:
            continue
        win = ET.SubElement(out, window.tag)
        joy = ET.SubElement(win, "joystick", profile="game.controller.default")
        for button in pad:
            tag = button.tag.lower()
            attrs = {}
            if tag in BUTTONS:
                name = BUTTONS[tag]
            elif tag in STICKS:
                name, direction = STICKS[tag]
                if direction:
                    attrs["direction"] = direction
                elif button.get("direction"):
                    attrs["direction"] = button.get("direction")
            else:
                skipped.add(tag)
                continue
            if button.get("holdtime"):
                attrs["holdtime"] = button.get("holdtime")
            element = ET.SubElement(joy, name, attrs)
            element.text = button.text
    # On the Xbox, C++ resizes the games wall on a right-stick nudge. On a PC
    # the Play add-on does it.
    programs = out.find("Programs") or ET.SubElement(out, "Programs")
    joy = programs.find("joystick") or ET.SubElement(programs, "joystick", profile="game.controller.default")
    for direction, step in (("left", -1), ("right", 1)):
        stick = ET.SubElement(joy, "rightstick", direction=direction)
        stick.text = f"RunPlugin(plugin://plugin.omega.play/size?step={step})"
    # Y switches Wall, Filmstrip and List; the Xbox does that in C++ too.
    ET.SubElement(joy, "y").text = "Container.NextViewMode"
    ET.indent(out)
    target.parent.mkdir(parents=True, exist_ok=True)
    ET.ElementTree(out).write(target, encoding="UTF-8", xml_declaration=True)
    print(f"{target.name}: written" + (f", skipped {sorted(skipped)}" if skipped else ""))


def sync_strings(repo):
    """Omega's own strings (39600 and up) are appended to Kodi's English file,
    as prepare.py does for the Xbox. Kodi prefers the profile's copy."""
    stock = KODI / "addons" / "resource.language.en_gb"
    target = PROFILE / "addons" / "resource.language.en_gb"
    extra = repo / "xbox" / "language" / "resource.language.en_gb.po"
    po = "resources/strings.po"
    data = (stock / po).read_bytes().rstrip() + b"\n\n" + extra.read_bytes()
    if (target / po).is_file() and (target / po).read_bytes() == data:
        print("strings: up to date")
        return
    if not target.is_dir():
        shutil.copytree(stock, target)
    (target / po).write_bytes(data)
    print("strings: Omega strings appended to resource.language.en_gb")


RELOADER = "script.omega.reload"
RELOADER_XML = """<?xml version="1.0" encoding="UTF-8"?>
<addon id="script.omega.reload" name="Omega skin reload" version="1.0.0" provider-name="Omega">
  <requires><import addon="xbmc.python" version="3.0.0"/></requires>
  <extension point="xbmc.python.script" library="default.py"/>
  <extension point="xbmc.addon.metadata">
    <summary lang="en_GB">Reloads the skin and keymaps after sync-omega.py</summary>
    <platform>all</platform>
  </extension>
</addon>
"""
RELOADER_PY = """import xbmc
# The Xbox treats an unset cover size as medium. Write it so the PC skin agrees.
if not xbmc.getInfoLabel("Skin.String(XboxGameCoverSize)"):
    xbmc.executebuiltin("Skin.SetString(XboxGameCoverSize,medium)")
xbmc.executebuiltin("ReloadKeymaps")
xbmc.executebuiltin("ReloadSkin()")
"""


def install_reloader():
    target = PROFILE / "addons" / RELOADER
    target.mkdir(parents=True, exist_ok=True)
    (target / "addon.xml").write_text(RELOADER_XML, encoding="utf-8")
    (target / "default.py").write_text(RELOADER_PY, encoding="utf-8")


def reload_running_kodi():
    """If portable Kodi is running with JSON-RPC on 8089, reload in place."""
    def rpc(method, params):
        body = json.dumps({"jsonrpc": "2.0", "id": 1, "method": method, "params": params}).encode()
        request = urllib.request.Request("http://127.0.0.1:8089/jsonrpc", body,
                                         {"Content-Type": "application/json"})
        return json.load(urllib.request.urlopen(request, timeout=5))
    try:
        for addon in (RELOADER, PLAY):
            rpc("Addons.SetAddonEnabled", {"addonid": addon, "enabled": True})
        result = rpc("Addons.ExecuteAddon", {"addonid": RELOADER})
    except OSError:
        print("Kodi is not running: start it and the changes load")
        return
    if result.get("result") == "OK":
        print("reloaded the skin and keymaps in the running Kodi")
    else:
        print("reload failed, restart Kodi:", result.get("error"))


def main():
    global KODI, PROFILE
    parser = argparse.ArgumentParser()
    parser.add_argument("--kodi", type=Path, default=KODI,
                        help="portable Kodi 21 folder (holds kodi.exe)")
    parser.add_argument("--no-reload", action="store_true",
                        help="only copy files; leave a running Kodi alone")
    args = parser.parse_args()
    KODI = args.kodi.resolve()
    PROFILE = KODI / "portable_data"
    if not (KODI / "kodi.exe").is_file():
        raise SystemExit(f"{KODI} has no kodi.exe")
    repo = REPO
    sync_skin(repo)
    sync_strings(repo)
    convert_keymap(repo / "xbox/port/system/keymaps/xbox-controls.xml",
                   PROFILE / "userdata" / "keymaps" / "omega-controls.xml")
    sync_play(repo)
    install_reloader()
    if not args.no_reload:
        reload_running_kodi()


if __name__ == "__main__":
    main()
