#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Host checks for the Xbox journey guide, skill contracts and TV assessment SQL."""
import ast
import json
from pathlib import Path
import re
import sqlite3
import unittest
import xml.etree.ElementTree as ET

XBOX = Path(__file__).resolve().parents[1]
WEB = XBOX / "xodk/application/web"


def read(path):
    return path.read_text(encoding="utf8")


class Journeys(unittest.TestCase):
    def test_guide(self):
        guide = read(XBOX / "USER-JOURNEYS.md")
        columns = 0
        for line in guide.splitlines():
            if line.startswith("|"):
                columns = columns or line.count("|")
                self.assertEqual(columns, line.count("|"), line)
            else:
                columns = 0
        for link in re.findall(r"\]\(([^)#]+)", guide):
            if not link.startswith("https:"):
                self.assertTrue((XBOX / link).is_file(), link)
        examples = [json.loads(body) for body in re.findall(r"```json\n(.*?)\n```", guide)]
        self.assertEqual(examples[0]["method"], "Xbox.Games")
        self.assertEqual(examples[1]["params"]["name"], "games")
        self.assertEqual(examples[0]["params"], examples[1]["params"]["arguments"])
        self.assertEqual(examples[0]["params"]["action"], "search")
        for value in re.findall(r"`(?:[A-Za-z.]+ )?(\{[^`]+\})`", guide):
            json.loads(value)

    def test_controller_search(self):
        skin = ET.parse(XBOX / "port/addons/skin.estuary/xml/MyPrograms.xml")
        self.assertIn("Start[/COLOR] Search", "".join(skin.getroot().itertext()))
        keymap = ET.parse(XBOX.parent / "system/keymaps/gamepad.xml")
        self.assertEqual(keymap.findtext("./global/gamepad/start"), "ActivateWindow(PlayerControls)")
        games = read(XBOX / "port/xbmc/programs/GUIWindowPrograms.cpp")
        handler = games.split("CGUIWindowPrograms::QueryGames(", 1)[1].split("void CGUIWindowPrograms::FormatItemLabels", 1)[0]
        self.assertIn("filters[TITLE].push_back(title)", handler)
        self.assertNotIn("ShowAndGetInput", handler)
        self.assertIn('if (action == "save_states") return report;', handler)
        self.assertIn("game.webmodified", games)

    def test_agent_contract(self):
        rpc = read(WEB / "rpc.cpp")
        schema = rpc.split('else if (method == "tools/list")')[1].split('else if (method == "tools/call")')[0]
        for name in ("play_movie", "play_track", "save_states", "save_slot", "scan_video", "scan_music", "tv_art"):
            self.assertIn(f'"{name}"', schema)
        for name in ("mcp_url", "browser_url", "endpoint"):
            self.assertIn(f'"{name}"', read(WEB / "RemoteAccess.inc"))
        client = ast.parse(read(XBOX / "tools/muse-smoke.py"))
        reads = next(ast.literal_eval(node.value) for node in client.body
                     if isinstance(node, ast.Assign) and node.targets[0].id == "READS")
        self.assertIn("save_states", reads["games"])
        self.assertTrue(reads["games"].isdisjoint({"launch", "show_results"}))
        self.assertTrue(reads["media"].isdisjoint({"play_movie", "play_track"}))
        self.assertNotIn("start", reads["setup"])

    def test_tv_gaps_count_shows_once(self):
        # Run the exact assessment predicate against synthetic Omega tables.
        expression = read(WEB / "LibraryActions.inc").split("gaps = shows > 0 ? Count(video,")[1].split(") : shows;")[0]
        query = ast.literal_eval("(" + expression + ")")
        db = sqlite3.connect(":memory:")
        self.addCleanup(db.close)
        db.executescript("""
            CREATE TABLE tvshow(idShow INTEGER, c01 TEXT);
            CREATE TABLE seasons(idShow INTEGER, idSeason INTEGER, season INTEGER);
            CREATE TABLE episode(idShow INTEGER, idSeason INTEGER, c01 TEXT, c12 TEXT, c13 TEXT);
            CREATE TABLE art(media_type TEXT, media_id INTEGER, type TEXT, url TEXT);
        """)
        count = lambda: db.execute(query).fetchone()[0]
        self.assertEqual(count(), 0)
        db.executescript("""
            INSERT INTO tvshow VALUES (1, NULL);
            INSERT INTO seasons VALUES (1, 11, 1);
            INSERT INTO episode VALUES (1, 11, '', '1', '2'), (1, NULL, NULL, '0', '3');
        """)
        self.assertEqual(count(), 1)
        db.executescript("""
            UPDATE tvshow SET c01='Series';
            INSERT INTO art VALUES ('tvshow',1,'poster','a'), ('season',11,'poster','b');
        """)
        self.assertEqual(count(), 1)
        db.execute("UPDATE episode SET c01='Plot' WHERE c12='1'")
        self.assertEqual(count(), 0)
        # Omega may index empty Specials and future seasons without episodes.
        db.execute("INSERT INTO seasons VALUES (1, 12, 0), (1, 13, 99)")
        self.assertEqual(count(), 0)
        db.execute("DELETE FROM art WHERE media_type='season'")
        self.assertEqual(count(), 1)


if __name__ == "__main__":
    unittest.main()
