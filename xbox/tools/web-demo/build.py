"""Build the Omega web demo into dist/ (what Render serves).

python build.py [OUT]
Copies the page, the Omega skin's own textures, console logos and fonts, and
writes intros.json from the console write-ups the Xbox build uses. Skin files
come from the Estuary base with Omega's xbox/port overrides on top, the same
way the Xbox and PC builds assemble the skin.
"""
import json
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
SKINS = [REPO / "xbox" / "port" / "addons" / "skin.estuary", REPO / "addons" / "skin.estuary"]
INTROS = REPO / "xbox" / "port" / "xbmc" / "platform" / "xbox" / "filesystem" / "console-intros.json"

SKIN_FILES = [
    "extras/backgrounds/primary.jpg", "extras/backgrounds/pattern1.jpg",
    "media/lists/panel.png", "media/lists/focus.png", "media/frame/InfoBar.png",
    "media/icons/power.png", "media/icons/settings.png", "media/icons/search.png", "media/frame/menu-nofo.png",
    *[f"media/icons/sidemenu/{n}.png" for n in ("games", "movies", "music", "pictures", "programs", "favourites")],
    *[f"extras/platforms/{n}.png" for n in (
        "xbox_original", "arcade_bold", "nintendo_snes", "sega_genesis", "nintendo_gameboy_advance_flat_alt",
        "nintendo_64", "playstation_flat", "nintendo_nes_alt2")],
]


def skin_file(name):
    for skin in SKINS:
        if (skin / name).is_file():
            return skin / name
    raise FileNotFoundError(name)


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / "dist"
    out.mkdir(parents=True, exist_ok=True)
    for name in ("index.html", "style.css", "app.js"):
        shutil.copy2(HERE / name, out / name)
    # fonts/ holds the skin's Noto Sans and Roboto Thin as Latin subsets without TrueType hinting:
    # browsers run that hinting and it bends the letters, while Kodi ignores it.
    shutil.copytree(HERE / "fonts", out / "fonts", dirs_exist_ok=True)
    for name in SKIN_FILES:
        target = out / "skin" / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(skin_file(name), target)
    intros = json.loads(INTROS.read_text(encoding="utf-8"))
    (out / "intros.json").write_text(json.dumps(intros, ensure_ascii=False), encoding="utf-8")
    print(f"built {out}: {len(SKIN_FILES)} skin files, {len(intros)} console write-ups")


if __name__ == "__main__":
    main()
