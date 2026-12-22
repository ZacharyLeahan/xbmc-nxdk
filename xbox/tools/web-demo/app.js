/* Omega interface demo: Home, Play (consoles) and the game views of the Omega skin, drawn in its own
   1920x1080 coordinate space with its textures, console logos and fonts (copied by build.py).
   Positions follow the skin XML and screenshots of the real thing. The consoles, their write-ups
   (intros.json from console-intros.json) and the emulators are real; the games and covers are made up. */
"use strict";

// key: [name, logo, box shape, hue, Xbox emulator, PC emulator, games: [title, year, genre]]
const PLATFORMS = [
  ["xbox", "Xbox", "xbox_original", "xbox", 120, "Runs natively", "xbased", [
    ["Orbital Siege", 2002, "Shooter"], ["Neon Overdrive", 2003, "Racing"], ["Paint the Town", 2002, "Action"],
    ["Ember Kingdoms", 2004, "Role-playing"], ["Wreck Lane 3", 2004, "Racing"], ["Iron Squadron", 2003, "Flight"],
    ["Quiet Protocol", 2005, "Stealth"], ["Arena Legends", 2004, "Fighting"], ["Frost Line", 2003, "Snowboarding"]]],
  ["arcade", "Arcade", "arcade_bold", "flyer", 0, "CoinOPS 8 or MAMEoXtras", "FinalBurn Neo (RetroArch)", [
    ["Comet Patrol '82", 1982, "Shooter"], ["Pellet Panic", 1981, "Maze"], ["Alley Kings II", 1992, "Fighting"],
    ["Jungle Commando 3", 2000, "Run and gun"], ["Sewer Squad", 1989, "Beat 'em up"], ["Hive Invaders", 1981, "Shooter"],
    ["Soap Twins", 1986, "Platformer"], ["Thunder Kart", 1994, "Racing"]]],
  ["snes", "Super Nintendo", "nintendo_snes", "snes", 270, "SNES9xBox or CoinOPS", "Snes9x (RetroArch)", [
    ["Clockwork Odyssey", 1995, "Role-playing"], ["Pipe Dream Island", 1991, "Platformer"], ["Lantern Isle", 1992, "Adventure"],
    ["Banana Canopy", 1994, "Platformer"], ["Derelict Station", 1994, "Action"], ["Pocket Rally 16", 1992, "Racing"],
    ["Mystic Road IV", 1993, "Role-playing"], ["Sky School", 1990, "Flight"]]],
  ["genesis", "Sega Genesis", "sega_genesis", "genesis", 220, "NeoGenesis", "Genesis Plus GX (RetroArch)", [
    ["Turbo Hedgerow 2", 1992, "Platformer"], ["Neon Precinct", 1992, "Beat 'em up"], ["Blaster Twins", 1993, "Run and gun"],
    ["Distant Star IV", 1994, "Role-playing"], ["Coral Song", 1992, "Adventure"], ["Silent Blade", 1989, "Action"],
    ["Ink Hero", 1995, "Beat 'em up"]]],
  ["gba", "Game Boy Advance", "nintendo_gameboy_advance_flat_alt", "gba", 300, "GBA emulator or CoinOPS", "mGBA (RetroArch)", [
    ["Critter Keepers: Jade", 2004, "Role-playing"], ["Tiny Knight", 2004, "Adventure"], ["Lost Signal", 2002, "Action"],
    ["Dusk Manor", 2003, "Action"], ["Pocket Tactics", 2001, "Strategy"], ["Sunstone", 2001, "Role-playing"]]],
  ["n64", "Nintendo 64", "nintendo_64", "n64", 10, "Surreal64 CE", "Mupen64Plus-Next (RetroArch)", [
    ["Agent Zero", 1997, "Shooter"], ["Kart Party", 1996, "Racing"], ["Song of the Old Woods", 1998, "Adventure"],
    ["Pillow Brawl", 1999, "Fighting"], ["Nova Squadron", 1997, "Shooter"], ["Feather Trail", 1998, "Platformer"],
    ["Wave Rider", 1996, "Racing"]]],
  ["psx", "PlayStation", "playstation_flat", "psx", 200, "PCSXBox Redux", "DuckStation", [
    ["Moonlit Citadel", 1997, "Action"], ["Island Dash", 1996, "Platformer"], ["Iron Bracket 3", 1998, "Fighting"],
    ["Quarantine", 1999, "Survival horror"], ["Dojo Rivals", 1998, "Fighting"], ["Grand Tourer", 1997, "Racing"],
    ["Little Dragon Skies", 1998, "Platformer"], ["Seventh Shard", 1997, "Role-playing"]]],
  ["nes", "Nintendo (NES)", "nintendo_nes_alt2", "nes", 350, "CoinOPS", "Not set up on the PC yet", [
    ["Brick Brothers", 1985, "Platformer"], ["Overworld", 1986, "Adventure"], ["Rivet Robot 2", 1988, "Action"],
    ["Title Fight", 1987, "Sports"], ["Stack Attack", 1989, "Puzzle"], ["Clay Pigeons", 1984, "Light gun"]]],
];
const SHAPES = { // cover width / height, as the boxes are
  xbox: 0.71, flyer: 0.72, snes: 1.37, genesis: 0.71, gba: 1, n64: 1.37, psx: 1.0, nes: 0.72,
};
const HOME = [["Play", "games"], ["Watch", "movies"], ["Listen", "music"], ["Photos", "pictures"], ["Apps", "programs"], ["Favourites", "favourites"]];
const VIEWS = ["Wall", "Filmstrip", "List"];
const SIZES = { small: 190, medium: 262, large: 360 };

const platforms = PLATFORMS.map(([key, name, logo, shape, hue, xbox, pc, games]) => ({
  key, name, logo: `skin/extras/platforms/${logo}.png`, shape, hue, xbox, pc,
  games: games.map(([title, year, genre], i) => ({ id: `${key}/${i}`, key, title, year, genre })),
}));
const byKey = Object.fromEntries(platforms.map((p) => [p.key, p]));
const allGames = platforms.flatMap((p) => p.games).sort((a, b) => a.title.localeCompare(b.title));
const gameById = (id) => allGames.find((g) => g.id === id);
const totalGames = allGames.length;
let intros = {};

const stage = document.getElementById("stage"), frame = document.getElementById("frame");
const state = {
  screen: "home", home: 0, homeFocus: "menu", tile: 0,
  path: "platforms", focus: 0, views: { platforms: "Wall", games: "Wall" }, size: "medium",
  dialog: null, notify: null,
};

// ---------- helpers ----------
const esc = (s) => String(s).replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`);
const box = (x, y, w, h) => `left:${x}px;top:${y}px;width:${w}px;height:${h}px;`;
const tint = (x, y, w, h, src, color, extra = "") =>
  `<div class="tint" style="${box(x, y, w, h)}background-color:${color};-webkit-mask-image:url('${src}');mask-image:url('${src}');${extra}"></div>`;
const img = (x, y, w, h, src, extra = "", cls = "img") => `<div class="${cls}" style="${box(x, y, w, h)}background-image:url('${src}');${extra}"></div>`;
const txt = (x, y, w, h, text, cls = "f30", extra = "") =>
  `<div class="txt ${cls}" style="${box(x, y, w, h)}line-height:${h}px;${extra}">${text}</div>`;
function hash(s) { let h = 2166136261; for (const c of s) h = Math.imul(h ^ c.charCodeAt(0), 16777619); return h >>> 0; }

// ---------- covers: drawn here, so the public site hosts no box art ----------
const covers = new Map();
function cover(game) {
  if (covers.has(game.id)) return covers.get(game.id);
  const p = byKey[game.key], ratio = SHAPES[p.shape], H = 400, W = Math.round(H * ratio), h = hash(game.title);
  const a = (p.hue + (h % 80) - 40 + 360) % 360, b = (a + 30 + ((h >> 7) % 100)) % 360;
  const words = game.title.toUpperCase().split(" ");
  const lines = []; let line = "";
  for (const w of words) { if ((line + " " + w).trim().length > (ratio > 1.2 ? 14 : 10) && line) { lines.push(line); line = w; } else line = (line + " " + w).trim(); }
  lines.push(line);
  let left = 0, top = 0, chrome = "";
  if (p.shape === "psx") {
    left = 56;
    chrome = `<rect width="56" height="${H}" fill="#000"/><text transform="translate(40 ${H - 70}) rotate(-90)" font-family="Noto, sans-serif" font-size="34" fill="#fff">PlayStation</text>
      <rect x="10" y="10" width="36" height="36" fill="#222"/><path d="M18 40 L28 14 L38 40 Z" fill="#e33"/><rect x="10" y="${H - 52}" width="36" height="42" fill="#eee"/>`;
  } else if (p.shape === "xbox") {
    top = 58;
    chrome = `<rect width="${W}" height="58" fill="#0d7a14"/><text x="${W / 2}" y="40" font-family="Arial Black, sans-serif" font-size="30" font-weight="900" fill="#fff" text-anchor="middle" letter-spacing="8">XBOX</text>`;
  } else if (p.shape === "snes") {
    chrome = `<rect y="${H - 70}" width="${W}" height="70" fill="#1b1b1b"/><text x="${W - 22}" y="${H - 24}" font-family="Impact, sans-serif" font-style="italic" font-size="30" fill="#d22" text-anchor="end">SUPER NES</text>`;
  } else if (p.shape === "n64") {
    chrome = `<rect x="${W - 120}" y="0" width="120" height="${H}" fill="#f2c200" opacity=".9"/><text transform="translate(${W - 50} 30) rotate(90)" font-family="Arial Black, sans-serif" font-size="28" fill="#1a1a1a">NINTENDO 64</text>`;
  } else if (p.shape === "gba") {
    left = 46;
    chrome = `<rect width="46" height="${H}" fill="#3b3e8f"/><text transform="translate(32 ${H - 20}) rotate(-90)" font-family="Arial, sans-serif" font-weight="700" font-size="22" fill="#fff" letter-spacing="2">GAME BOY ADVANCE</text>`;
  } else if (p.shape === "genesis") {
    top = 54;
    chrome = `<rect width="${W}" height="54" fill="#111"/><text x="18" y="38" font-family="Arial Black, sans-serif" font-size="28" fill="#fff" letter-spacing="3">GENESIS</text>
      <path d="M0 54 H${W}" stroke="#c00" stroke-width="6"/>`;
  } else if (p.shape === "nes") {
    chrome = `<rect y="${H - 46}" width="${W}" height="46" fill="#111"/><text x="16" y="${H - 15}" font-family="Arial, sans-serif" font-weight="700" font-size="20" fill="#e22">NES</text>`;
  } else {
    chrome = `<rect x="10" y="10" width="${W - 20}" height="${H - 20}" fill="none" stroke="#ffd54a" stroke-width="6"/>`;
  }
  const cx = left + (W - left - (p.shape === "n64" ? 120 : 0)) / 2, fs = ratio > 1.2 ? 46 : 40;
  const ty = top + (H - top) * 0.42 - (lines.length - 1) * fs * 0.55;
  const blobs = [...Array(6)].map((_, i) => {
    const x = left + ((h >> (i * 3)) % (W - left)), y = top + ((h >> (i * 4 + 1)) % (H - top)), r = 30 + ((h >> (i * 5)) % 90);
    return `<circle cx="${x}" cy="${y}" r="${r}" fill="hsl(${(b + i * 40) % 360} 85% 65% / .22)"/>`;
  }).join("");
  const svg = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${W} ${H}">
<defs><linearGradient id="g" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="hsl(${a} 70% 45%)"/><stop offset="1" stop-color="hsl(${b} 75% 14%)"/></linearGradient>
<radialGradient id="s" cx=".5" cy=".35" r=".7"><stop offset="0" stop-color="#fff" stop-opacity=".25"/><stop offset="1" stop-color="#000" stop-opacity=".35"/></radialGradient></defs>
<rect width="${W}" height="${H}" fill="url(#g)"/>${blobs}<rect width="${W}" height="${H}" fill="url(#s)"/>
<path d="M${left} ${H * 0.8} Q ${W * 0.35} ${H * 0.66} ${W * 0.62} ${H * 0.77} T ${W} ${H * 0.72} V ${H} H ${left} Z" fill="#0007"/>
${lines.map((l, i) => `<text x="${cx}" y="${ty + i * fs * 1.08}" font-family="Impact, 'Arial Black', sans-serif" font-size="${fs}" fill="#fff" stroke="#000" stroke-opacity=".5" stroke-width="2" text-anchor="middle">${esc(l)}</text>`).join("")}
${chrome}</svg>`;
  const url = "data:image/svg+xml;charset=utf-8," + encodeURIComponent(svg).replace(/'/g, "%27").replace(/\(/g, "%28").replace(/\)/g, "%29");
  covers.set(game.id, url);
  return url;
}

// ---------- recently played ----------
function recent() {
  try { return JSON.parse(localStorage.getItem("omega-demo-recent")) || ["psx/1", "snes/0", "psx/2", "n64/0", "gba/0"]; } catch { return []; }
}
function played(game) {
  try { localStorage.setItem("omega-demo-recent", JSON.stringify([game.id, ...recent().filter((i) => i !== game.id)].slice(0, 8))); } catch { /* private mode */ }
}

// ---------- items of the Programs window ----------
function items() {
  if (state.path === "platforms") {
    return [
      { kind: "all", label: "All games", icon: "skin/media/icons/sidemenu/games.png", facts: `${totalGames} games` },
      { kind: "random", label: "Surprise me", facts: "Starts a random game" },
      ...platforms.map((p) => ({ kind: "platform", label: p.name, logo: p.logo, p,
        facts: [(intros[p.name] || {}).facts, `${p.games.length} games`].filter(Boolean).join(" · "),
        summary: (intros[p.name] || {}).summary || "" })),
    ];
  }
  const games = state.path === "all" ? allGames : byKey[state.path].games;
  return games.map((g) => ({ kind: "game", label: g.title, game: g }));
}
const viewKey = () => (state.path === "platforms" ? "platforms" : "games");
const view = () => state.views[viewKey()];
const crumbName = () => (state.path === "platforms" ? "Consoles" : state.path === "all" ? "All games" : byKey[state.path].name);

// ---------- common chrome ----------
function clockText() { return new Date().toLocaleTimeString([], { hour: "numeric", minute: "2-digit" }); }
function header(count) {
  const logo = state.path !== "platforms" && state.path !== "all" ? img(862, 22, 200, 48, byKey[state.path].logo) : "";
  return `<div class="topbar"></div>${txt(36, 4, 1100, 62, `Play / ${esc(crumbName())}`, "f45")}${txt(36, 52, 300, 40, count, "f27")}${logo}${clock()}`;
}
function clock() { return `<div class="txt clock" id="clock" style="right:22px;top:2px;height:100px;line-height:100px;">${clockText()}</div>`; }
function hints(list, opts = {}) {
  const spans = list.map(([k, label, act, cls = ""]) => `<span data-act="${act}"><i class="${cls}">${k}</i>${label}</span>`).join("");
  const pos = opts.center ? `left:0;right:0;justify-content:center;` : opts.right ? `right:${opts.right}px;` : `left:${opts.left}px;`;
  return `<div class="hints f32" style="${pos}top:${opts.top || 1018}px;height:60px;">${spans}</div>`;
}
function options() { return tint(12, 1024, 36, 36, "skin/media/frame/menu-nofo.png", "#cccccc") + txt(72, 1018, 200, 50, "Options", "f30"); }

// ---------- Home ----------
function renderHome() {
  const name = HOME[state.home][0];
  let html = `<div class="bg"></div>`;
  if (name === "Play") {
    const games = recent().map(gameById).filter(Boolean).slice(0, 8);
    html += txt(517, 78, 600, 48, "Recently played", "f30", "color:#c9d1d4");
    games.forEach((g, i) => {
      const x = 513 + (i % 4) * 346, y = 160 + Math.floor(i / 4) * 296, on = state.homeFocus === "tiles" && state.tile === i;
      html += `<div class="cell" data-tile="${i}" style="${box(x - 6, y - 6, 326, 290)}${on ? "background:#12a0c7;" : ""}"></div>`;
      html += img(x, y, 314, 230, cover(g), "background-position:center bottom;pointer-events:none;");
      html += txt(x - 6, y + 232, 326, 48, esc(g.title), "f30", "text-align:center;pointer-events:none;");
    });
  } else if (name === "Favourites") {
    html += `<div class="txt f30" style="${box(520, 500, 1340, 110)}white-space:normal;text-align:center;line-height:45px;color:#dfe3e5;">No favourites found. You can add any item from media views to this list by using the context menu.</div>`;
    html += button(1190, 640, "Remove this main menu item");
  } else if (name !== "Apps") {
    html += `<div class="txt f30" style="${box(520, 470, 1340, 140)}white-space:normal;text-align:center;line-height:45px;color:#dfe3e5;">Your library is currently empty. In order to populate it with your personal media, enter "Files" section, add a media source and configure it. After the source has been added and indexed you will be able to browse your library.</div>`;
    html += button(953, 664, "Enter files section") + button(1347, 664, "Remove this main menu item");
  }
  html += `<div class="panel"></div>`;
  html += tint(48, 136, 48, 48, "skin/media/icons/power.png", "#d8d8d8") + tint(208, 136, 48, 48, "skin/media/icons/settings.png", "#d8d8d8")
    + `<div data-act="start" style="${box(368, 136, 48, 48)}position:absolute;cursor:pointer">${tint(0, 0, 48, 48, "skin/media/icons/search.png", "#d8d8d8")}</div>`;
  HOME.forEach(([label, icon], i) => {
    const y = 240 + i * 95, on = i === state.home, menuFocused = state.homeFocus === "menu";
    html += `<div class="menuitem" data-home="${i}" style="top:${y}px">`;
    if (on && menuFocused) {
      html += tint(0, 0, 462, 95, "skin/media/lists/focus.png", "#12a0c7")
        + `<div class="abs" style="${box(0, 0, 95, 95)}background:#00000051"></div>`;
    } else if (on) {
      html += tint(0, 0, 462, 95, "skin/media/lists/focus.png", "#12a0c7", "opacity:.0");
    }
    html += tint(-3, 1, 95, 95, `skin/media/icons/sidemenu/${icon}.png`, on && menuFocused ? "#ffffff" : "#ffffff44");
    html += txt(104, 0, 340, 95, label, "f37", on && !menuFocused ? "color:#f0f0f0" : "");
    html += `</div>`;
  });
  html += clock();
  html += `<div class="hints f30" style="left:90px;top:1018px;height:50px;"><span data-act="a"><i>A</i>${state.homeFocus === "tiles" ? "Play" : "Open"}</span></div>`;
  return html;
}
function button(cx, cy, label) {
  const w = Math.round(label.length * 15.5 + 80);
  return `<div class="txt f30" style="${box(cx - w / 2, cy - 34, w, 68)}line-height:68px;text-align:center;background:#00000055;color:#dfe3e5;cursor:pointer" data-act="info">${esc(label)}</div>`;
}

// ---------- Programs window ----------
function renderPrograms() {
  const list = items(), f = state.focus, v = view(), it = list[f], count = `${f + 1} / ${list.length}`;
  if (state.path === "platforms") return v === "Wall" ? platformWall(list, f, count) : v === "Filmstrip" ? platformStrip(list, f, count) : platformList(list, f, count);
  return v === "Wall" ? gameWall(list, f, count, it) : v === "Filmstrip" ? gameStrip(list, f, count, it) : gameList(list, f, count, it);
}
function platformArt(it, x, y, w, h) {
  if (it.logo) return img(x, y, w, h, it.logo, "pointer-events:none");
  if (it.icon) return img(x, y, w, h, it.icon, "pointer-events:none;background-size:auto 70%");
  return "";
}
function nextView(v) { return VIEWS[(VIEWS.indexOf(v) + 1) % VIEWS.length]; }

function platformWall(list, f, count) {
  let html = `<div class="bg"></div>` + header(count);
  const it = list[f];
  list.forEach((p, i) => {
    const x = 60 + (i % 6) * 300, y = 136 + Math.floor(i / 6) * 280, on = i === f;
    html += `<div class="cell" data-item="${i}" style="${box(x, y, 300, 279)}">`
      + platformArt(p, 15, 10, 270, 205)
      + `<div class="labelbar f30" style="${box(5, 224, 290, 52)}${on ? "background:#12a0c7;color:#fff" : "color:#d8dcde"}">${esc(p.label)}</div>`
      + (on ? `<div class="focusbox" style="${box(0, 0, 300, 279)}"></div>` : "") + `</div>`;
  });
  html += `<div class="bottombar"></div>` + options();
  html += txt(230, 1018, 900, 50, esc(it.facts), "f30", "color:var(--sub)");
  html += hints([["A", "Open", "a"], ["B", "Home", "b"], ["Y", nextView("Wall"), "y"], ["RS", "↔ Size", "size", "rs"]], { right: 70 });
  return html;
}
function platformStrip(list, f, count) {
  const it = list[f];
  let html = `<div class="bg"></div>` + header(count);
  html += `<div class="abs" style="${box(60, 136, 1800, 212)}background:#00000030"></div>`;
  html += `<div class="txt f30" style="${box(84, 140, 1700, 52)}line-height:52px;color:var(--sub)">${esc(it.label)}<span style="margin-left:40px">${esc(it.facts)}</span></div>`;
  html += `<div class="txt f27" style="${box(84, 200, 1752, 140)}white-space:normal;line-height:37px">${esc(it.summary || "")}</div>`;
  list.forEach((p, i) => {
    const x = 816 + (i - f) * 360;
    if (x < -360 || x > 1920) return;
    const on = i === f;
    html += `<div class="cell" data-item="${i}" style="${box(x, 370, 360, 606)}">`
      + platformArt(p, 20, 190, 320, 140)
      + `<div class="labelbar f30" style="${box(5, 525, 350, 75)}${on ? "background:#12a0c7;color:#fff" : "color:#d8dcde"}">${esc(p.label)}</div>`
      + (on ? `<div class="focusbox" style="${box(0, 0, 360, 606)}"></div>` : "") + `</div>`;
  });
  html += `<div class="bottombar"></div>` + options() + hints([["A", "Open", "a"], ["B", "Home", "b"], ["Y", nextView("Filmstrip"), "y"]], { right: 70 });
  return html;
}
function platformList(list, f, count) {
  const it = list[f];
  let html = `<div class="bg"></div>` + header(count);
  html += `<div class="abs" style="${box(60, 136, 1800, 212)}background:#00000030"></div>`;
  html += `<div class="txt f27" style="${box(84, 150, 1700, 44)}line-height:44px;color:var(--sub)">${esc(it.label)}<span style="margin-left:30px">${esc(it.facts)}</span></div>`;
  html += `<div class="txt f27" style="${box(84, 200, 1752, 140)}white-space:normal;line-height:37px">${esc(it.summary || "")}</div>`;
  list.forEach((p, i) => {
    const on = i === f, w = on ? 360 : 360, x = 780 + (i - f) * 360 - (on ? 0 : 0);
    if (x < -360 || x > 1920) return;
    html += `<div class="cell" data-item="${i}" style="${box(x, on ? 465 : 560, w, on ? 560 : 465)}">`
      + platformArt(p, 30, on ? 150 : 120, 300, on ? 200 : 150)
      + `<div class="labelbar f27" style="${box(0, on ? 500 : 405, w, 60)}${on ? "background:#12a0c7;color:#fff" : "background:transparent;color:#d8dcde"}">${esc(p.label)}</div>`
      + (on ? `<div class="focusbox" style="${box(0, 0, w, 560)}"></div>` : "") + `</div>`;
  });
  html += `<div class="bottombar"></div>` + options() + hints([["A", "Open", "a"], ["B", "Home", "b"], ["Y", nextView("List"), "y"]], { right: 70 });
  return html;
}

// Game Wall: flat background, no header, covers at the chosen size.
let wallCells = [];
function gameWall(list, f, count, it) {
  const H = SIZES[state.size], pad = 6, rowH = H + 78;
  let x = 0, y = 0, html = "";
  wallCells = [];
  list.forEach((g, i) => {
    const w = Math.round(H * SHAPES[byKey[g.game.key].shape]) + pad * 2;
    if (x + w > 1920 && x > 0) { x = 0; y += rowH; }
    wallCells.push({ x, y, w });
    x += w;
  });
  const fy = wallCells[f].y, scroll = Math.max(0, fy + rowH - 990);
  list.forEach((g, i) => {
    const c = wallCells[i], top = c.y - scroll;
    if (top > 1000 || top + rowH < 0) return;
    const on = i === f;
    html += `<div class="cell" data-item="${i}" style="${box(c.x, top, c.w, rowH - 0)}${on ? "background:#12a0c7;" : ""}">`
      + img(pad, 39, c.w - pad * 2, H, cover(g.game), "background-size:cover") + `</div>`;
  });
  html += txt(24, 1022, 800, 56, esc(it.label), "f32");
  html += txt(800, 1022, 182, 56, count, "f32", "text-align:center");
  html += hints([["Start", "Search", "start"], ["A", "Play", "a"], ["B", "Back", "b"], ["Y", nextView("Wall"), "y"], ["RS", "↔ Size", "size", "rs"]], { right: 52, top: 1022 });
  return html;
}
function gameSub(g) { return `${byKey[g.key].name} · ${g.year} · ${g.genre}`; }
function gameStrip(list, f, count, it) {
  const g = it.game;
  let html = `<div class="bg"></div>` + header(count);
  html += `<div class="abs" style="${box(0, 134, 1920, 462)}background:#00000040"></div>`;
  html += img(131, 152, 426, 426, cover(g));
  html += txt(668, 140, 1180, 62, esc(g.title), "f37 b");
  html += txt(668, 200, 1180, 56, esc(gameSub(g)), "f32", "color:var(--sub)");
  list.forEach((x, i) => {
    const left = 828 + (i - f) * 264;
    if (left < -264 || left > 1920) return;
    const on = i === f;
    html += `<div class="cell" data-item="${i}" style="${box(left, 612, 264, 382)}">`
      + img(14, 42, 236, 236, cover(x.game), "background-position:center bottom")
      + `<div class="labelbar f23 b" style="${box(5, 326, 254, 52)}${on ? "background:#12a0c7;color:#fff" : "color:#f0f0f0"}">${esc(x.label)}</div>`
      + (on ? `<div class="focusbox" style="${box(0, 0, 264, 382)}"></div>` : "") + `</div>`;
  });
  html += `<div class="bottombar"></div>` + options() + hints([["A", "Play", "a"], ["B", "Back", "b"], ["Y", nextView("Filmstrip"), "y"], ["Start", "Search", "start"]], { center: true, top: 1026 });
  return html;
}
function gameList(list, f, count, it) {
  const g = it.game, rows = 11, n = list.length;
  let html = `<div class="bg"></div>` + header(count);
  const first = n <= rows ? 0 : Math.max(0, Math.min(n - rows, f - Math.floor(rows / 2)));
  const top = n <= rows ? 545 - (n * 75) / 2 : 130;
  for (let i = first; i < Math.min(n, first + rows); i++) {
    const y = top + (i - first) * 75, on = i === f;
    html += `<div class="cell" data-item="${i}" style="${box(0, y, 704, 75)}">`
      + (on ? tint(0, 0, 704, 75, "skin/media/lists/focus.png", "#12a0c7") : "")
      + `<div class="abs" style="${box(32, 32, 11, 11)}background:${on ? "#fff" : "#a0a0a0"}"></div>`
      + txt(70, 0, 610, 75, esc(list[i].label), "f27") + `</div>`;
  }
  html += img(1030, 100, 584, 584, cover(g), "background-position:center bottom");
  html += txt(766, 690, 1100, 60, esc(g.title), "f37 b");
  html += txt(766, 748, 1100, 56, esc(gameSub(g)), "f30", "color:var(--sub)");
  html += `<div class="bottombar"></div>` + options() + hints([["A", "Play", "a"], ["B", "Back", "b"], ["Y", nextView("List"), "y"], ["Start", "Search", "start"]], { center: true, top: 1026 });
  return html;
}

// ---------- dialogs ----------
function renderDialog() {
  const d = state.dialog;
  if (!d) return "";
  if (d.kind === "search") {
    const res = searchResults();
    d.sel = Math.min(d.sel, Math.max(0, res.length - 1));
    let html = `<div class="dim"></div><div class="dialog" style="${box(460, 150, 1000, 780)}">
      <div class="head"></div>${txt(40, 15, 900, 60, "Filter", "f37")}
      <div class="abs" style="${box(40, 120, 920, 80)}background:#0b1014;border-bottom:3px solid #12a0c7"></div>
      ${txt(64, 120, 880, 80, esc(d.query) + `<span style="opacity:.6">|</span>`, "f32")}`;
    res.slice(0, 8).forEach((g, i) => {
      const on = i === d.sel;
      html += `<div class="cell" data-result="${g.id}" style="${box(40, 230 + i * 64, 920, 64)}">`
        + (on ? tint(0, 0, 920, 64, "skin/media/lists/focus.png", "#12a0c7") : "")
        + txt(24, 0, 600, 64, esc(g.title), "f30") + txt(560, 0, 340, 64, esc(byKey[g.key].name), "f27", "text-align:right;color:#c0c8cc") + `</div>`;
    });
    if (!res.length) html += txt(40, 230, 920, 64, "No games match", "f30", "color:#a0a0a0;text-align:center");
    return html + `</div>`;
  }
  return "";
}
function renderNotify() {
  const n = state.notify;
  if (!n) return "";
  return `<div class="notify">${img(16, 15, 100, 100, n.art)}${txt(136, 14, 480, 50, esc(n.title), "f30 b")}
    <div class="txt f25" style="${box(136, 60, 480, 64)}white-space:normal;line-height:32px;color:#c9d1d4">${esc(n.text)}</div></div>`;
}
let notifyTimer;
function notify(title, text, art) {
  state.notify = { title, text, art };
  clearTimeout(notifyTimer);
  notifyTimer = setTimeout(() => { state.notify = null; render(); }, 4500);
  render();
}
function searchResults() {
  const q = state.dialog.query.toLowerCase().trim();
  return allGames.filter((g) => !q || `${g.title} ${g.genre} ${byKey[g.key].name}`.toLowerCase().includes(q));
}

// ---------- render ----------
function render() {
  stage.innerHTML = (state.screen === "home" ? renderHome() : renderPrograms()) + renderDialog() + renderNotify();
  const target = state.screen === "home" ? "" : state.path === "platforms" ? "#/consoles/platforms/" : `#/consoles/library/${state.path}/`;
  if (location.hash !== target) window.history.replaceState(null, "", target || location.pathname + location.search);
}
function fit() {
  const w = window.innerWidth, h = window.innerHeight - (document.getElementById("about").offsetHeight + 12);
  const s = Math.min(w / 1920, h / 1080);
  frame.style.width = `${1920 * s}px`; frame.style.height = `${1080 * s}px`;
  stage.style.transform = `scale(${s})`;
}

// ---------- actions ----------
function launch(game) {
  played(game);
  const p = byKey[game.key];
  notify(game.title, `On the Xbox: ${p.xbox}. On a PC: ${p.pc}. This demo doesn't run games.`, cover(game));
}
function openItem(it) {
  if (it.kind === "all") { state.path = "all"; state.focus = 0; }
  else if (it.kind === "random") { launch(allGames[Math.floor(Math.random() * allGames.length)]); return; }
  else if (it.kind === "platform") { state.path = it.p.key; state.focus = 0; }
  else if (it.kind === "game") { launch(it.game); return; }
  render();
}
function back() {
  if (state.screen === "home") { state.homeFocus = "menu"; }
  else if (state.path === "platforms") { state.screen = "home"; }
  else {
    const from = state.path;
    state.path = "platforms";
    state.focus = Math.max(0, items().findIndex((x) => (from === "all" ? x.kind === "all" : x.p && x.p.key === from)));
  }
  render();
}
function press(btn) {
  const d = state.dialog;
  if (d) {
    if (btn === "b") state.dialog = null;
    else if (btn === "a") { const g = searchResults()[d.sel]; if (g) return openGame(g); }
    render(); return;
  }
  if (btn === "start") { state.dialog = { kind: "search", query: "", sel: 0 }; render(); return; }
  if (btn === "info") { notify("Omega demo", "Libraries and settings work on the Xbox, not in this browser copy.", "skin/media/icons/sidemenu/games.png"); return; }
  if (state.screen === "home") {
    if (btn === "a") {
      if (state.homeFocus === "tiles") { const g = recent().map(gameById).filter(Boolean)[state.tile]; if (g) launch(g); return; }
      if (HOME[state.home][0] === "Play") { state.screen = "programs"; state.path = "platforms"; state.focus = 0; }
      else if (HOME[state.home][0] !== "Apps") press("info");
    } else if (btn === "b") back();
    render(); return;
  }
  if (btn === "a") return openItem(items()[state.focus]);
  if (btn === "b") return back();
  if (btn === "y") { state.views[viewKey()] = nextView(view()); state.focus = Math.min(state.focus, items().length - 1); }
  if (btn === "size" && view() === "Wall") resize(1, true);
  render();
}
function resize(dir, wrap) {
  const order = ["small", "medium", "large"]; let i = order.indexOf(state.size) + dir;
  if (wrap) i = (i + 3) % 3;
  if (i < 0 || i > 2 || state.screen !== "programs" || view() !== "Wall" || state.path === "platforms") return;
  state.size = order[i]; render();
}
function move(dx, dy) {
  if (state.dialog) {
    const n = searchResults().length; state.dialog.sel = Math.max(0, Math.min(n - 1, state.dialog.sel + dy)); render(); return;
  }
  if (state.screen === "home") {
    const tiles = recent().map(gameById).filter(Boolean).slice(0, 8).length;
    if (state.homeFocus === "menu") {
      if (dy) state.home = (state.home + dy + HOME.length) % HOME.length;
      if (dx > 0 && HOME[state.home][0] === "Play" && tiles) { state.homeFocus = "tiles"; state.tile = 0; }
    } else {
      const col = state.tile % 4;
      if (dx < 0 && col === 0) state.homeFocus = "menu";
      else state.tile = Math.max(0, Math.min(tiles - 1, state.tile + dx + dy * 4));
    }
    render(); return;
  }
  const n = items().length, v = view();
  let f = state.focus;
  if (v === "Wall" && state.path === "platforms") f += dx + dy * 6;
  else if (v === "Wall") {
    if (dx) f += dx;
    else {
      const c = wallCells[f], rows = [...new Set(wallCells.map((w) => w.y))], r = rows.indexOf(c.y) + dy;
      if (r >= 0 && r < rows.length) {
        const mid = c.x + c.w / 2;
        let best = f, dist = Infinity;
        wallCells.forEach((w, i) => { if (w.y === rows[r]) { const d = Math.abs(w.x + w.w / 2 - mid); if (d < dist) { dist = d; best = i; } } });
        f = best;
      }
    }
  } else if (v === "List" && state.path !== "platforms") f += dy + dx * 10;
  else f += dx + dy;
  state.focus = Math.max(0, Math.min(n - 1, f));
  render();
}
function openGame(g) {
  state.dialog = null; state.screen = "programs"; state.path = g.key;
  state.focus = byKey[g.key].games.indexOf(g); render();
}

// ---------- input ----------
document.addEventListener("keydown", (e) => {
  const k = e.key, d = state.dialog;
  if (d && d.kind === "search" && k.length === 1 && !e.ctrlKey && !e.metaKey) { d.query += k; d.sel = 0; render(); e.preventDefault(); return; }
  if (d && k === "Backspace") { d.query = d.query.slice(0, -1); render(); e.preventDefault(); return; }
  const arrows = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] };
  if (arrows[k]) { move(...arrows[k]); e.preventDefault(); return; }
  const keys = { Enter: "a", " ": "a", Escape: "b", Backspace: "b", y: "y", Y: "y", s: "start", S: "start", "/": "start" };
  if (keys[k]) { press(keys[k]); e.preventDefault(); return; }
  if (k === "]" || k === "+") resize(1);
  if (k === "[" || k === "-") resize(-1);
});
function focusFrom(el) {
  const d = el.dataset;
  if (d.home !== undefined) { const same = state.homeFocus === "menu" && state.home === +d.home; state.homeFocus = "menu"; state.home = +d.home; return same; }
  if (d.tile !== undefined) { const same = state.homeFocus === "tiles" && state.tile === +d.tile; state.homeFocus = "tiles"; state.tile = +d.tile; return same; }
  if (d.item !== undefined) { const same = state.focus === +d.item; state.focus = +d.item; return same; }
  return false;
}
stage.addEventListener("click", (e) => {
  const r = e.target.closest("[data-result]");
  if (r) return openGame(gameById(r.dataset.result));
  const act = e.target.closest("[data-act]");
  if (act) return press(act.dataset.act);
  const el = e.target.closest("[data-home],[data-tile],[data-item]");
  if (!el) { if (state.dialog && e.target.classList.contains("dim")) { state.dialog = null; render(); } return; }
  if (focusFrom(el)) press("a"); else render();
  stage.focus();
});
let lastHover = "";
stage.addEventListener("mousemove", (e) => {
  if (e.buttons || state.dialog) return;
  const el = e.target.closest("[data-home],[data-tile],[data-item]");
  const id = el ? JSON.stringify(el.dataset) : "";
  if (!el || id === lastHover) return;
  lastHover = id;
  const v = state.screen === "programs" ? view() : "";
  if (v === "Filmstrip" || (v === "List" && state.path === "platforms")) return; // these lists move under the pointer
  focusFrom(el); render();
});
stage.addEventListener("wheel", (e) => { if (state.screen === "programs") { move(0, e.deltaY > 0 ? 1 : -1); e.preventDefault(); } }, { passive: false });
stage.addEventListener("contextmenu", (e) => { e.preventDefault(); press("b"); });

// Controllers (standard mapping): A 0, B 1, Y 3, Start 9, d-pad 12-15, left stick, right stick for size.
const held = {};
function pollPads() {
  for (const pad of navigator.getGamepads ? navigator.getGamepads() : []) {
    if (!pad) continue;
    const ax = (i) => pad.axes[i] || 0, bt = (i) => !!(pad.buttons[i] && pad.buttons[i].pressed), now = performance.now();
    const inputs = { a: bt(0), b: bt(1), y: bt(3), start: bt(9), up: bt(12) || ax(1) < -0.6, down: bt(13) || ax(1) > 0.6,
      left: bt(14) || ax(0) < -0.6, right: bt(15) || ax(0) > 0.6, rsup: ax(3) < -0.6, rsdown: ax(3) > 0.6 };
    for (const [name, on] of Object.entries(inputs)) {
      const id = pad.index + name;
      if (!on) { delete held[id]; continue; }
      const first = !held[id], repeat = held[id] && now - held[id] > 380;
      if (!first && !repeat) continue;
      held[id] = first ? now : now - 260;
      if (["a", "b", "y", "start"].includes(name)) { if (first) press(name); }
      else if (name === "rsup") resize(1);
      else if (name === "rsdown") resize(-1);
      else move(name === "left" ? -1 : name === "right" ? 1 : 0, name === "up" ? -1 : name === "down" ? 1 : 0);
    }
  }
  requestAnimationFrame(pollPads);
}
window.addEventListener("gamepadconnected", () => notify("Controller connected", "A, B, Y, Start, the d-pad and both sticks work.", "skin/media/icons/sidemenu/games.png"));

// ---------- start ----------
function route() {
  const m = location.hash.match(/^#\/consoles\/(platforms|library\/(\w+))\/?$/);
  if (m && m[2] && (byKey[m[2]] || m[2] === "all")) { state.screen = "programs"; if (state.path !== m[2]) { state.path = m[2]; state.focus = 0; } }
  else if (m) { state.screen = "programs"; state.path = "platforms"; }
  else state.screen = "home";
}
window.addEventListener("hashchange", () => { route(); render(); });
window.addEventListener("resize", fit);
setInterval(() => { const c = document.getElementById("clock"); if (c) c.textContent = clockText(); }, 10000);
fetch("intros.json").then((r) => r.json()).then((list) => { intros = Object.fromEntries(list.map((x) => [x.name, x])); render(); }).catch(() => {});
// ?bare&view=List&focus=2 shows one screen without the caption (for screenshots).
const opts = new URLSearchParams(location.search);
if (opts.has("bare")) document.getElementById("about").style.display = "none";
route();
if (opts.get("view")) state.views[viewKey()] = opts.get("view");
if (opts.get("focus")) state.focus = +opts.get("focus");
if (opts.get("home")) state.home = +opts.get("home");
fit(); render(); stage.focus(); requestAnimationFrame(pollPads);
document.fonts && document.fonts.ready.then(render);
