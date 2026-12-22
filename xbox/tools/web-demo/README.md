# Omega interface demo

A browser mock-up of the Omega skin (Home, the Play carousel and the game
walls) that anyone can click through. It's a static site with no
dependencies.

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

Render deploys it from `render.yaml` at the repository root (static site
`kodi-omega-xbox`). It rebuilds only when this folder or the console
write-ups change.
