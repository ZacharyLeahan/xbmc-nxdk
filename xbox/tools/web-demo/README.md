# Omega interface demo

A browser copy of the Omega skin that anyone can click through: Home, Play's
console views and the game Wall, Filmstrip and List. It is drawn in the
skin's own 1920x1080 coordinates and scaled to the window, with positions,
colors and fonts taken from the skin XML and from screenshots of Kodi. It's a
static site with no dependencies.

- `build.py` copies the skin's textures and console logos from
  `addons/skin.estuary`, with the `xbox/port` overrides on top, the way the
  Xbox and PC builds put the skin together.
- `fonts/` holds the skin's Noto Sans and Roboto Thin as Latin subsets with the
  TrueType hinting removed. Browsers run that hinting and it bends the letters;
  Kodi ignores it.

- The consoles, their write-ups and the emulators are real. The write-ups come
  from `xbox/port/xbmc/platform/xbox/filesystem/console-intros.json`, the same
  file the Xbox build uses.
- The games and covers are made up, and the covers are drawn in the browser.
  Don't add ROMs, box art or ad videos: this site is public.
- Controls: arrow keys, Enter (A), Esc (B), Y, S (Start), `[` `]` (right stick:
  size). A mouse, touch and controllers (Gamepad API) work too.
- Deep links follow the skin: `#/consoles/platforms/` and
  `#/consoles/library/<snes|n64|gba|genesis|arcade|psx|nes|xbox>/`.

Build and preview:

```sh
python3 build.py            # writes dist/
python3 -m http.server -d dist 8765
```

`?bare&view=List&focus=2#/consoles/library/psx/` (also `home=1`) opens one
screen without the caption, for 1920x1080 screenshots to set beside Kodi's.

Render deploys it from `render.yaml` at the repository root (static site
`kodi-omega-xbox`). It rebuilds only when this folder, the skin or the
console write-ups change.
