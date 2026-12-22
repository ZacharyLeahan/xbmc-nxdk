/* Omega interface demo: a browser mock-up of the Omega skin's Home, Play carousel and game walls.
   The consoles, their write-ups (intros.json, built from console-intros.json) and the emulators are real;
   the games and covers are made up. */
"use strict";

// key: [name, Xbox emulator, PC emulator, box shape, hue, games]
// Each game: [title, year, genre, players]
const PLATFORMS = [
  ["xbox", "Xbox", "Runs natively on the console", "xbased", "tall", 120, [
    ["Orbital Siege", 2002, "Shooter", "1-4"], ["Neon Overdrive", 2003, "Racing", "1-4"], ["Paint the Town", 2002, "Action", "1"],
    ["Ember Kingdoms", 2004, "Role-playing", "1"], ["Wreck Lane 3", 2004, "Racing", "1-2"], ["Iron Squadron", 2003, "Flight", "1-2"],
    ["Quiet Protocol", 2005, "Stealth", "1"], ["Arena Legends", 2004, "Fighting", "1-4"], ["Frost Line", 2003, "Snowboarding", "1-2"]]],
  ["arcade", "Arcade", "CoinOPS 8 or MAMEoXtras", "FinalBurn Neo (RetroArch)", "tall", 0, [
    ["Comet Patrol '82", 1982, "Shooter", "1-2"], ["Pellet Panic", 1981, "Maze", "1-2"], ["Alley Kings II", 1992, "Fighting", "1-2"],
    ["Jungle Commando 3", 2000, "Run and gun", "1-2"], ["Sewer Squad", 1989, "Beat 'em up", "1-4"], ["Hive Invaders", 1981, "Shooter", "1-2"],
    ["Soap Twins", 1986, "Platformer", "1-2"], ["Thunder Kart", 1994, "Racing", "1-2"]]],
  ["snes", "Super Nintendo", "SNES9xBox or CoinOPS", "Snes9x (RetroArch)", "wide", 270, [
    ["Clockwork Odyssey", 1995, "Role-playing", "1"], ["Pipe Dream Island", 1991, "Platformer", "1-2"], ["Lantern Isle", 1992, "Adventure", "1"],
    ["Banana Canopy", 1994, "Platformer", "1-2"], ["Derelict Station", 1994, "Action", "1"], ["Pocket Rally 16", 1992, "Racing", "1-2"],
    ["Mystic Road IV", 1993, "Role-playing", "1"], ["Sky School", 1990, "Flight", "1"]]],
  ["genesis", "Sega Genesis", "NeoGenesis", "Genesis Plus GX (RetroArch)", "tall", 220, [
    ["Turbo Hedgerow 2", 1992, "Platformer", "1-2"], ["Neon Precinct", 1992, "Beat 'em up", "1-2"], ["Blaster Twins", 1993, "Run and gun", "1-2"],
    ["Distant Star IV", 1994, "Role-playing", "1"], ["Coral Song", 1992, "Adventure", "1"], ["Silent Blade", 1989, "Action", "1"],
    ["Ink Hero", 1995, "Beat 'em up", "1"]]],
  ["n64", "Nintendo 64", "Surreal64 CE", "Mupen64Plus-Next (RetroArch)", "wide", 10, [
    ["Agent Zero", 1997, "Shooter", "1-4"], ["Kart Party", 1996, "Racing", "1-4"], ["Song of the Old Woods", 1998, "Adventure", "1"],
    ["Pillow Brawl", 1999, "Fighting", "1-4"], ["Nova Squadron", 1997, "Shooter", "1-4"], ["Feather Trail", 1998, "Platformer", "1"],
    ["Wave Rider", 1996, "Racing", "1-2"]]],
  ["gba", "Game Boy Advance", "GBA emulator or CoinOPS", "mGBA (RetroArch)", "tall", 300, [
    ["Critter Keepers: Jade", 2004, "Role-playing", "1"], ["Tiny Knight", 2004, "Adventure", "1"], ["Lost Signal", 2002, "Action", "1"],
    ["Dusk Manor", 2003, "Action", "1"], ["Pocket Tactics", 2001, "Strategy", "1-4"], ["Sunstone", 2001, "Role-playing", "1"]]],
  ["psx", "PlayStation", "PCSXBox Redux", "DuckStation", "tall", 200, [
    ["Moonlit Citadel", 1997, "Action", "1"], ["Island Dash", 1996, "Platformer", "1"], ["Iron Bracket 3", 1998, "Fighting", "1-2"],
    ["Quarantine", 1999, "Survival horror", "1"], ["Dojo Rivals", 1998, "Fighting", "1-2"], ["Grand Tourer", 1997, "Racing", "1-2"],
    ["Little Dragon Skies", 1998, "Platformer", "1"], ["Seventh Shard", 1997, "Role-playing", "1"]]],
  ["nes", "Nintendo (NES)", "CoinOPS", "Not set up on PC yet", "tall", 350, [
    ["Brick Brothers", 1985, "Platformer", "1-2"], ["Overworld", 1986, "Adventure", "1"], ["Rivet Robot 2", 1988, "Action", "1"],
    ["Title Fight", 1987, "Sports", "1"], ["Stack Attack", 1989, "Puzzle", "1-2"], ["Clay Pigeons", 1984, "Light gun", "1"]]],
];

const BLURBS = {
  "Shooter": "Lock on, keep moving and clear the stage before the boss arrives.",
  "Racing": "Pick a car, learn the corners and fight for first across every circuit.",
  "Action": "Fast reflexes and a few secrets: every room hides something worth finding.",
  "Role-playing": "A long journey with a party of misfits, turn-based battles and a world map full of side quests.",
  "Flight": "Take off, follow the mission brief and land in one piece.",
  "Stealth": "Stay in the shadows, plan each move and leave no trace.",
  "Fighting": "Learn a character's combos and take on friends or the arcade ladder.",
  "Snowboarding": "Big air, long grinds and a mountain full of shortcuts.",
  "Maze": "Clear the maze, dodge the ghosts and chase the high score.",
  "Run and gun": "Run, jump and shoot through waves of enemies; better with a friend.",
  "Beat 'em up": "Walk right, punch everything, share the chicken with your partner.",
  "Platformer": "Jump through colorful worlds, collect everything and find the hidden exits.",
  "Adventure": "Explore, solve puzzles and find the tools that open the next dungeon.",
  "Strategy": "Move your units carefully: every map is a puzzle with many answers.",
  "Survival horror": "Ammo is scarce, the doors creak, and something is following you.",
  "Puzzle": "Easy to learn, impossible to put down.",
  "Sports": "Work your way up the rankings, one opponent at a time.",
  "Light gun": "Aim, fire and don't let the dog laugh at you.",
};

const HOME = [
  { name: "Play", ico: "🎮" }, { name: "Watch", ico: "🎬" }, { name: "Listen", ico: "🎧" },
  { name: "Photos", ico: "🖼" }, { name: "Apps", ico: "✦" }, { name: "Favourites", ico: "★" },
];
const OTHER_ROWS = {
  Watch: [["Movies", ["Night Harbor", "The Long Orbit", "Paper Cities", "Glass Valley", "Echo Run"]],
          ["TV shows", ["Station 9", "Small Town Mysteries", "Deep Field"]]],
  Listen: [["Albums", ["Midnight Static", "Coastline", "Arcade Hearts", "Lo-Fi Summer", "Northern Lights"]]],
  Photos: [["Pictures", ["Holiday 2003", "LAN party", "Console mods", "Garage sale finds"]]],
  Apps: [["Apps", ["Check for updates", "File manager", "Media center tools", "Network settings", "Dashboards"]]],
  Favourites: [],
};
const VIEWS = ["wall", "filmstrip", "list"];
const VIEW_NAMES = { wall: "Wall", filmstrip: "Filmstrip", list: "List" };

const $ = (sel, el = document) => el.querySelector(sel);
const tv = $("#tv"), screen = $("#screen"), hints = $("#hints"), crumb = $("#crumb"), overlay = $("#overlay"), toastEl = $("#toast");
let intros = {};

const platforms = PLATFORMS.map(([key, name, xbox, pc, shape, hue, games]) => ({
  key, name, xbox, pc, shape, hue,
  games: games.map(([title, year, genre, players], i) => ({ key, title, year, genre, players, id: `${key}/${i}` })),
}));
const allGames = platforms.flatMap((p) => p.games);
const byKey = Object.fromEntries(platforms.map((p) => [p.key, p]));

const state = {
  screen: "home", home: 0, focus: "menu", row: 0, tile: 0,
  console: 0, platform: null, view: "wall", game: 0, size: 1,
};

// ---------- covers (generated, so no box art is hosted) ----------
const coverCache = new Map();
function hash(s) { let h = 2166136261; for (const c of s) h = Math.imul(h ^ c.charCodeAt(0), 16777619); return h >>> 0; }
function esc(s) { return String(s).replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`); }
function wrap(text, width) {
  const lines = []; let line = "";
  for (const word of text.split(" ")) {
    if ((line + " " + word).trim().length > width && line) { lines.push(line); line = word; } else line = (line + " " + word).trim();
  }
  return [...lines, line];
}
function cover(game) {
  if (coverCache.has(game.id)) return coverCache.get(game.id);
  const p = byKey[game.key], h = hash(game.title);
  const wide = p.shape === "wide", w = wide ? 400 : 300, H = wide ? 290 : 400;
  const a = (p.hue + (h % 70) - 35 + 360) % 360, b = (a + 40 + (h >> 8) % 90) % 360;
  const lines = wrap(game.title.toUpperCase(), wide ? 16 : 12);
  const fs = wide ? 34 : 30, top = H * 0.62 - (lines.length - 1) * fs * 0.55;
  const shapes = [...Array(5)].map((_, i) => {
    const x = (h >> (i * 3)) % w, y = (h >> (i * 4 + 2)) % (H * 0.6), r = 20 + ((h >> (i * 5)) % 70);
    return `<circle cx="${x}" cy="${y}" r="${r}" fill="hsl(${(b + i * 25) % 360} 80% 70% / .18)"/>`;
  }).join("");
  const spine = p.key === "xbox"
    ? `<rect width="${w}" height="34" fill="#107c10"/><text x="${w / 2}" y="24" font-size="20" font-weight="800" fill="#fff" text-anchor="middle" letter-spacing="6">XBOX</text>`
    : `<rect width="30" height="${H}" fill="#0b0b0b"/><text transform="translate(21 ${H - 12}) rotate(-90)" font-size="15" fill="#eee" letter-spacing="1">${esc(p.name)}</text>`;
  const svg = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${w} ${H}">
<defs><linearGradient id="g" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="hsl(${a} 65% 42%)"/><stop offset="1" stop-color="hsl(${b} 70% 16%)"/></linearGradient></defs>
<rect width="${w}" height="${H}" fill="url(#g)"/>${shapes}
<path d="M0 ${H * 0.78} Q ${w * 0.3} ${H * 0.62} ${w * 0.6} ${H * 0.74} T ${w} ${H * 0.7} V ${H} H 0 Z" fill="#0006"/>
${lines.map((l, i) => `<text x="${w / 2 + (p.key === "xbox" ? 0 : 15)}" y="${top + i * fs * 1.1}" font-family="Impact, 'Arial Black', sans-serif" font-size="${fs}" fill="#fff" stroke="#0008" stroke-width="1.5" text-anchor="middle">${esc(l)}</text>`).join("")}
<text x="${w - 12}" y="${H - 12}" font-size="13" fill="#fffa" text-anchor="end" font-family="sans-serif">${game.year}</text>
${spine}</svg>`;
  const url = "data:image/svg+xml;charset=utf-8," + encodeURIComponent(svg).replace(/'/g, "%27");
  coverCache.set(game.id, url);
  return url;
}

// ---------- history (Recently played) ----------
function recent() {
  try { return JSON.parse(localStorage.getItem("omega-demo-recent")) || ["psx/1", "snes/0", "n64/0"]; } catch { return []; }
}
function played(game) {
  const list = [game.id, ...recent().filter((id) => id !== game.id)].slice(0, 8);
  try { localStorage.setItem("omega-demo-recent", JSON.stringify(list)); } catch { /* private mode */ }
}
const gameById = (id) => allGames.find((g) => g.id === id);

// ---------- rendering ----------
function hint(key, label, action, cls = "") {
  return `<button data-act="${action}"><b class="${cls}">${key}</b>${label}</button>`;
}
function setHints(left, count, items) {
  hints.innerHTML = `<span class="left">${esc(left || "")}</span>${count ? `<span class="count">${count}</span>` : ""}${items.join("")}`;
}
function homeRows() {
  const item = HOME[state.home].name;
  if (item === "Play") {
    return [
      { title: "Recently played", tiles: recent().map(gameById).filter(Boolean).map((g) => ({ label: g.title, art: cover(g), game: g })) },
      { title: "Consoles", tiles: platforms.map((p) => ({ label: `${p.name} (${p.games.length})`, art: cover(p.games[0]), platform: p })) },
    ];
  }
  return OTHER_ROWS[item].map(([title, names]) => ({
    title, tiles: names.map((n, i) => ({ label: n, art: cover({ id: `x/${n}`, key: ["nes", "psx", "snes", "gba", "arcade"][i % 5], title: n, year: "" }), demo: item })),
  }));
}

function render() {
  overlay.hidden = overlay.dataset.kind ? false : true;
  tv.classList.toggle("home", state.screen === "home");
  tv.classList.toggle("wallview", state.screen === "wall" && state.view !== "list");
  if (state.screen === "home") renderHome();
  else if (state.screen === "consoles") renderConsoles();
  else renderWall();
  const path = state.screen === "home" ? "" : state.screen === "consoles" ? "#/consoles/platforms/" : `#/consoles/library/${state.platform}/`;
  if (location.hash !== path) history_replace(path);
}
function history_replace(path) { window.history.replaceState(null, "", path || location.pathname); }

function renderHome() {
  crumb.innerHTML = "";
  const rows = homeRows();
  state.row = Math.min(state.row, Math.max(0, rows.length - 1));
  screen.innerHTML = `
    <div class="home-icons"><span title="Power">⏻</span><span title="Settings">⚙</span><span data-act="search" title="Search" style="cursor:pointer">⌕</span></div>
    <nav class="home-menu ${state.focus === "rows" ? "blur" : ""}">${HOME.map((h, i) =>
      `<div class="item ${i === state.home ? "on" : ""}" data-home="${i}"><span class="ico">${h.ico}</span>${h.name}</div>`).join("")}</nav>
    <section class="home-rows">${rows.length ? rows.map((r, ri) => `<div class="row"><h3>${r.title}</h3><div class="strip">${r.tiles.map((t, ti) =>
      `<div class="tile ${state.focus === "rows" && ri === state.row && ti === state.tile ? "on" : ""}" data-row="${ri}" data-tile="${ti}">
         <div class="art" style="background-image:url('${t.art}')"></div><div class="cap">${esc(t.label)}</div></div>`).join("")}</div></div>`).join("")
      : `<div class="empty" style="inset:30% 0 auto 0">No favourites yet. On the Xbox, press X on anything to add it here.</div>`}</section>`;
  const opens = HOME[state.home].name === "Play" ? "Open" : "Open";
  setHints("", "", state.focus === "menu" ? [hint("A", opens, "a")] : [hint("A", "Play", "a"), hint("B", "Back", "b")]);
}

function renderConsoles() {
  const p = platforms[state.console];
  const intro = intros[p.name] || {};
  crumb.innerHTML = `Play<small>${state.console + 1} / ${platforms.length}</small>`;
  screen.innerHTML = `
    <div class="carousel" style="transform: translateX(${-state.console * 11.7}em)">${platforms.map((q, i) =>
      `<div class="console ${i === state.console ? "on" : ""}" data-console="${i}"
         style="background:linear-gradient(160deg,hsl(${q.hue} 60% 38%),hsl(${(q.hue + 40) % 360} 55% 12%))">
         <span class="glyph">${esc(q.name[0])}</span><div class="name">${esc(q.name)}</div><div class="n">${q.games.length} games</div></div>`).join("")}</div>
    <div class="intro"><div class="facts">${esc(intro.facts || "")}</div><div class="summary">${esc(intro.summary || "")}</div></div>`;
  setHints(p.name, "", [hint("Start", "Search", "start"), hint("A", "Open", "a"), hint("B", "Back", "b")]);
}

function renderWall() {
  const p = byKey[state.platform], games = p.games, g = games[state.game];
  const seen = new Set(recent());
  crumb.innerHTML = state.view === "list" ? `Play / ${esc(p.name)}<small>${state.game + 1} / ${games.length}</small>` : "";
  tv.style.setProperty("--cover", state.size);
  const meta = (x) => [p.name, x.year, x.genre, `${x.players} player${x.players === "1" ? "" : "s"}`].join(" · ");
  if (state.view === "list") {
    screen.innerHTML = `<div class="list">${games.map((x, i) => `<div class="li ${i === state.game ? "on" : ""}" data-game="${i}">${esc(x.title)}</div>`).join("")}</div>
      <div class="list-detail"><img src="${cover(g)}" alt=""><div class="t">${esc(g.title)}</div><div class="m">${esc(meta(g))}</div><div class="d">${esc(BLURBS[g.genre])}</div></div>`;
  } else {
    screen.innerHTML = `<div class="wall ${state.view}">${games.map((x, i) =>
      `<div class="cover ${i === state.game ? "on" : ""}" data-game="${i}"><img src="${cover(x)}" alt="${esc(x.title)}">${seen.has(x.id) ? `<span class="badge">Played</span>` : ""}</div>`).join("")}</div>
      ${state.view === "filmstrip" ? `<div class="film-info"><div class="t">${esc(g.title)}</div><div class="m">${esc(meta(g))}</div><div class="d">${esc(BLURBS[g.genre])}</div></div>` : ""}`;
  }
  $(".on", screen)?.scrollIntoView({ block: "nearest", inline: "center" });
  const next = VIEWS[(VIEWS.indexOf(state.view) + 1) % VIEWS.length];
  const items = [hint("Start", "Search", "start"), hint("A", "Play", "a"), hint("B", "Back", "b"), hint("Y", VIEW_NAMES[next], "y")];
  if (state.view === "wall") items.push(hint("RS", "↕ Size", "size", "stick"));
  setHints(state.view === "list" ? "" : g.title, state.view === "list" ? "" : `${state.game + 1} / ${games.length}`, items);
}

// ---------- overlays ----------
let toastTimer;
function toast(text) {
  toastEl.textContent = text; toastEl.hidden = false;
  clearTimeout(toastTimer); toastTimer = setTimeout(() => (toastEl.hidden = true), 3200);
}
function closeOverlay() { overlay.dataset.kind = ""; overlay.hidden = true; overlay.innerHTML = ""; tv.focus(); }

function launch(game) {
  const p = byKey[game.key];
  played(game);
  overlay.dataset.kind = "launch"; overlay.hidden = false;
  overlay.innerHTML = `<div class="dialog"><h2>Starting ${esc(game.title)}</h2>
    <div class="where"><span>On the Xbox</span><span>${esc(p.xbox)}</span><span>On a PC</span><span>${esc(p.pc)}</span></div>
    <p>This is a browser demo, so nothing actually runs. On real hardware Omega hands the game to the emulator and comes back to this wall when you quit, with Recently played and "Has a save" updated.</p>
    <div class="bar"><i></i></div><p style="color:var(--dim);margin-top:.8em">Press B or click to go back.</p></div>`;
}

let searchSel = 0;
function search() {
  overlay.dataset.kind = "search"; overlay.hidden = false; searchSel = 0;
  overlay.innerHTML = `<div class="dialog"><h2>Search games</h2><input id="q" placeholder="Type a game, genre or console" autocomplete="off"><div class="results"></div></div>`;
  const q = $("#q");
  q.addEventListener("input", () => { searchSel = 0; renderResults(); });
  q.focus(); renderResults();
}
function results() {
  const q = ($("#q")?.value || "").toLowerCase().trim();
  return allGames.filter((g) => !q || `${g.title} ${g.genre} ${byKey[g.key].name}`.toLowerCase().includes(q)).slice(0, 8);
}
function renderResults() {
  const list = results();
  $(".results", overlay).innerHTML = list.map((g, i) =>
    `<div class="${i === searchSel ? "on" : ""}" data-result="${g.id}">${esc(g.title)} <span style="color:var(--dim)">· ${esc(byKey[g.key].name)}</span></div>`).join("")
    || `<div style="color:var(--dim)">No games match.</div>`;
}
function openGame(id) {
  const g = gameById(id); if (!g) return;
  closeOverlay();
  state.screen = "wall"; state.platform = g.key; state.game = byKey[g.key].games.indexOf(g);
  render();
}

// ---------- input ----------
function columns() {
  const covers = [...screen.querySelectorAll(".cover")];
  if (!covers.length) return 1;
  const top = covers[0].offsetTop;
  return Math.max(1, covers.filter((c) => c.offsetTop === top).length);
}
function move(dx, dy) {
  if (state.screen === "home") {
    if (state.focus === "menu") {
      if (dy) { state.home = (state.home + dy + HOME.length) % HOME.length; state.row = 0; state.tile = 0; }
      if (dx > 0 && homeRows().length) state.focus = "rows";
    } else {
      const rows = homeRows();
      if (dy) { state.row = Math.max(0, Math.min(rows.length - 1, state.row + dy)); state.tile = Math.min(state.tile, rows[state.row].tiles.length - 1); }
      if (dx) {
        if (dx < 0 && state.tile === 0) state.focus = "menu";
        else state.tile = Math.max(0, Math.min(rows[state.row].tiles.length - 1, state.tile + dx));
      }
    }
  } else if (state.screen === "consoles") {
    state.console = Math.max(0, Math.min(platforms.length - 1, state.console + dx + dy));
  } else {
    const n = byKey[state.platform].games.length;
    const step = state.view === "wall" ? dx + dy * columns() : state.view === "list" ? dy + dx * 10 : dx + dy;
    state.game = Math.max(0, Math.min(n - 1, state.game + step));
  }
  render();
}
function press(button) {
  const kind = overlay.dataset.kind;
  if (kind === "launch") { if (button === "a" || button === "b") closeOverlay(); return; }
  if (kind === "search") {
    if (button === "b") closeOverlay();
    else if (button === "a") { const r = results()[searchSel]; if (r) openGame(r.id); }
    return;
  }
  if (button === "start" || button === "search") return search();
  if (state.screen === "home") {
    if (button === "a") {
      if (state.focus === "menu") {
        if (HOME[state.home].name === "Play") { state.screen = "consoles"; }
        else if (homeRows().length) state.focus = "rows";
        else toast("Nothing here yet.");
      } else {
        const t = homeRows()[state.row].tiles[state.tile];
        if (t.game) return launch(t.game);
        if (t.platform) { state.screen = "wall"; state.platform = t.platform.key; state.game = 0; }
        else toast(`${t.label}: ${t.demo} works on the Xbox, not in this browser demo.`);
      }
    } else if (button === "b") state.focus = "menu";
  } else if (state.screen === "consoles") {
    if (button === "a") { state.screen = "wall"; state.platform = platforms[state.console].key; state.game = 0; }
    else if (button === "b") state.screen = "home";
  } else {
    const games = byKey[state.platform].games;
    if (button === "a") return launch(games[state.game]);
    if (button === "b") { state.screen = "consoles"; state.console = platforms.findIndex((p) => p.key === state.platform); }
    if (button === "y") state.view = VIEWS[(VIEWS.indexOf(state.view) + 1) % VIEWS.length];
    if (button === "size") state.size = state.size >= 1.6 ? 0.6 : +(state.size + 0.2).toFixed(1);
  }
  render();
}
function resize(dir) {
  if (state.screen !== "wall" || state.view !== "wall" || overlay.dataset.kind) return;
  state.size = Math.max(0.6, Math.min(1.8, +(state.size + dir * 0.2).toFixed(1)));
  render();
}

document.addEventListener("keydown", (e) => {
  const inSearch = overlay.dataset.kind === "search";
  const k = e.key;
  if (inSearch && (k === "ArrowDown" || k === "ArrowUp")) {
    searchSel = Math.max(0, Math.min(results().length - 1, searchSel + (k === "ArrowDown" ? 1 : -1))); renderResults(); e.preventDefault(); return;
  }
  if (inSearch && k === "Enter") { press("a"); e.preventDefault(); return; }
  if (inSearch && k === "Escape") { press("b"); e.preventDefault(); return; }
  if (inSearch) return;
  const map = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] };
  if (map[k]) { if (!overlay.dataset.kind) move(...map[k]); e.preventDefault(); return; }
  const buttons = { Enter: "a", " ": "a", Escape: "b", Backspace: "b", y: "y", Y: "y", s: "start", S: "start", "/": "start" };
  if (buttons[k]) { press(buttons[k]); e.preventDefault(); return; }
  if (k === "]" || k === "+") resize(1);
  if (k === "[" || k === "-") resize(-1);
});

function focusFromElement(el) {
  if (!el) return false;
  const d = el.dataset;
  if (d.home !== undefined) { state.focus = "menu"; if (state.home !== +d.home) { state.home = +d.home; state.row = 0; state.tile = 0; } return true; }
  if (d.row !== undefined) { state.focus = "rows"; state.row = +d.row; state.tile = +d.tile; return true; }
  if (d.console !== undefined) { state.console = +d.console; return true; }
  if (d.game !== undefined) { state.game = +d.game; return true; }
  return false;
}
screen.addEventListener("click", (e) => {
  const el = e.target.closest("[data-home],[data-row],[data-console],[data-game],[data-act]");
  if (!el) return;
  if (el.dataset.act) return press(el.dataset.act);
  const already = (el.dataset.console !== undefined && +el.dataset.console === state.console) ||
    (el.dataset.game !== undefined && +el.dataset.game === state.game) || el.dataset.home !== undefined || el.dataset.row !== undefined;
  focusFromElement(el);
  if (already) press("a"); else render();
});
let lastHover = "";
screen.addEventListener("mousemove", (e) => {
  const el = e.target.closest("[data-home],[data-row],[data-game]");
  const id = el ? JSON.stringify(el.dataset) : "";
  if (el && id !== lastHover && !el.closest(".filmstrip")) { lastHover = id; if (focusFromElement(el)) render(); }
});
screen.addEventListener("wheel", (e) => {
  if (state.screen === "consoles") { move(e.deltaY > 0 ? 1 : -1, 0); e.preventDefault(); }
}, { passive: false });
hints.addEventListener("click", (e) => { const b = e.target.closest("[data-act]"); if (b) press(b.dataset.act); });
overlay.addEventListener("click", (e) => {
  const r = e.target.closest("[data-result]");
  if (r) return openGame(r.dataset.result);
  if (overlay.dataset.kind === "launch" || e.target === overlay) closeOverlay();
});
tv.addEventListener("contextmenu", (e) => { e.preventDefault(); press("b"); });

// Controllers (standard mapping): A=0, B=1, Y=3, Start=9, d-pad 12-15, left stick, right stick for size.
const held = {};
function pollPads() {
  for (const pad of navigator.getGamepads ? navigator.getGamepads() : []) {
    if (!pad) continue;
    const ax = (i) => pad.axes[i] || 0, btn = (i) => !!pad.buttons[i]?.pressed;
    const inputs = {
      a: btn(0), b: btn(1), y: btn(3), start: btn(9),
      up: btn(12) || ax(1) < -0.6, down: btn(13) || ax(1) > 0.6, left: btn(14) || ax(0) < -0.6, right: btn(15) || ax(0) > 0.6,
      rsup: ax(3) < -0.6, rsdown: ax(3) > 0.6,
    };
    const now = performance.now();
    for (const [name, on] of Object.entries(inputs)) {
      const id = pad.index + name, first = on && !held[id], repeat = on && held[id] && now - held[id] > 380;
      if (!on) { delete held[id]; continue; }
      if (first || repeat) {
        held[id] = first ? now : now - 260;
        if (["a", "b", "y", "start"].includes(name)) { if (first) press(name); }
        else if (name === "rsup") resize(1);
        else if (name === "rsdown") resize(-1);
        else if (overlay.dataset.kind === "search") {
          if (name === "up" || name === "down") { searchSel = Math.max(0, Math.min(results().length - 1, searchSel + (name === "down" ? 1 : -1))); renderResults(); }
        } else if (!overlay.dataset.kind) move(name === "left" ? -1 : name === "right" ? 1 : 0, name === "up" ? -1 : name === "down" ? 1 : 0);
      }
    }
  }
  requestAnimationFrame(pollPads);
}
window.addEventListener("gamepadconnected", () => toast("Controller connected: A, B, Y, Start and the sticks work."));

// ---------- start ----------
function clock() { $("#clock").textContent = new Date().toLocaleTimeString([], { hour: "numeric", minute: "2-digit" }); }
function route() {
  const m = location.hash.match(/^#\/consoles\/(platforms|library\/(\w+))\/?$/);
  if (m && m[2] && byKey[m[2]]) {
    if (state.screen !== "wall" || state.platform !== m[2]) { state.screen = "wall"; state.platform = m[2]; state.game = 0; }
  } else if (m && m[1] === "platforms") { if (state.screen !== "consoles") state.screen = "consoles"; }
  else state.screen = "home";
}
fetch("intros.json").then((r) => r.json()).then((list) => {
  intros = Object.fromEntries(list.map((x) => [x.name, x]));
  render();
}).catch(() => {});
window.addEventListener("hashchange", () => { closeOverlay(); route(); render(); });
route(); clock(); setInterval(clock, 10000); render(); tv.focus(); requestAnimationFrame(pollPads);
