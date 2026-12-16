"""Run with python xbox/tools/games-wall-timing/test_fullscreen_wall.py."""
from pathlib import Path
import re
import unittest
import xml.etree.ElementTree as ET

PORT = Path(__file__).resolve().parents[2] / "port"
SKIN = PORT / "addons/skin.estuary/xml"


class FullscreenWall(unittest.TestCase):
    def test_shared_browse_timing_and_artwork(self):
        for name, panels in (("MyPrograms", (562, 563)), ("MyPics", (563, 53)),
                             ("XboxMediaViews", (500, 53, 50)), ("Custom_1111_AllVideos", (510,))):
            doc = ET.parse(SKIN / (name + ".xml"))
            for panel in panels:
                with self.subTest(name=name, panel=panel):
                    timing = doc.findtext(f".//control[@id='{panel}']/scrolltime")
                    self.assertEqual(timing, "100")
        # The list preview must never inherit the smaller wall tile.
        photos = ET.parse(SKIN / "MyPics.xml")
        self.assertIn("$INFO[Container(50).ListItem.Icon]", [t.text for t in photos.iter("texture")])
        games = ET.parse(SKIN / "XboxGamePlatform.xml")
        self.assertIn("$INFO[ListItem.Art(largegamewall)]",
                      [v.text for v in games.findall(".//variable[@name='XboxGameWallImage']/value")])

    def test_game_views_and_shortcuts(self):
        window = ET.parse(SKIN / "MyPrograms.xml")
        self.assertNotIn("560", window.findtext("views").split(","))
        for name in ("View_55_WideList", "View_500_Wall"):
            view = window.find(f".//include[@content='{name}']/param[@name='available']")
            self.assertEqual(view.get("value"), "!Container.Content(games)")
            template = ET.parse(SKIN / (name + ".xml"))
            self.assertEqual(template.findtext(f".//include[@name='{name}']/param[@name='available']"), "true")
            self.assertTrue(any("$PARAM[available]" in v.text for v in template.iter("visible")))
        self.assertEqual(window.findtext(".//control[@id='562']/viewtype"), "icon")
        self.assertEqual(window.find(".//control[@id='562']/viewtype").get("label"), "Wall")
        self.assertEqual(window.find(".//include[@content='ListContainer']/param[@name='viewtype_label']").get("value"), "List")
        self.assertIn("Control.IsVisible(562)", window.findtext(".//control[@id='639']/visible"))
        footer = window.find(".//control[@id='9562']/..")
        size = next(c for c in footer.findall("control") if "RS ↔" in c.findtext("label", ""))
        resizing = "String.IsEqual(Window.Property(WallResizing),true)"
        self.assertEqual(size.findtext("visible"), "!Player.HasMedia + !" + resizing)
        busy = next(c for c in footer.findall("control") if c.findtext("visible") == "!Player.HasMedia + " + resizing)
        self.assertEqual(busy.findtext(".//texture"), "spinner.png")
        self.assertEqual(busy.findtext(".//label"), "Size")
        self.assertEqual(busy.find(".//animation").get("loop"), "true")
        self.assertEqual(busy.findtext("right"), size.findtext("right"))
        hint = next(c for c in window.iter("control") if "Y[/COLOR]  Wall" in c.findtext("label", ""))
        self.assertIn("Control.HasFocus(50)", hint.findtext("visible"))

    def test_game_sticks(self):
        pad = (PORT / "xbmc/peripherals/Peripherals.cpp").read_text(encoding="utf8")
        games = (PORT / "xbmc/programs/GUIWindowPrograms.cpp").read_text(encoding="utf8")
        self.assertIn("wm.GetActiveWindow() == WINDOW_PROGRAMS", pad)
        for direction in ("UP", "DOWN", "LEFT", "RIGHT"):
            self.assertIn(f"KEY_BUTTON_LEFT_THUMB_STICK_{direction}: buttonCode = KEY_BUTTON_DPAD_{direction}", pad)
        self.assertIn("pad.BeganHorizontalStickMove()", games)
        self.assertIn("ChangeCoverSize(smaller ? -1 : 1)", games)
        self.assertNotIn("KEY_BUTTON_START", games)

    def test_save_badge_on_focused_and_unfocused_tiles(self):
        art = ET.parse(SKIN / "XboxGamePlatform.xml")
        # Reuse the cover renderer, with no extra controls per tile.
        for name in ("XboxFullscreenTile", "XboxSizedGameCover"):
            tile = art.find(f".//include[@name='{name}']/definition")
            cover = next(c for c in tile.findall("control")
                         if c.findtext("texture") == "$VAR[XboxGameWallImage]")
            self.assertEqual("$PARAM[focused]", cover.findtext("gamepreview"))
        wall = ET.parse(SKIN / "View_500_Wall.xml")
        for layout, focus in (("itemlayout", "false"), ("focusedlayout", "true")):
            medium = next(c for t in wall.iter(layout) for c in t.findall("control")
                          if c.findtext("texture") == "$VAR[XboxGameWallImage]")
            self.assertEqual(focus, medium.findtext("gamepreview"))

    def test_list_prioritizes_art(self):
        window = ET.parse(SKIN / "MyPrograms.xml")
        view = window.find(".//include[@content='ListContainer']/..")
        column = 1920 - int(view.find("include/param[@name='right']").get("value"))
        media = view.find("control[@type='group']")
        image = media.find("control[@type='image']")
        self.assertLess(column, 1920 * 0.4)
        self.assertLess(column, int(media.findtext("left")))
        self.assertLessEqual(int(media.findtext("left")) + int(image.findtext("width")), 1920)
        self.assertGreaterEqual(int(image.findtext("height")), 560)
        self.assertEqual(image.findtext("aspectratio"), "keep")
        self.assertEqual(image.findtext("gamepreview"), "true")
        self.assertGreater(int(media.find("control[@type='textbox']").findtext("top")),
                           int(image.findtext("height")))

    def test_full_wall_footer(self):
        window = ET.parse(SKIN / "MyPrograms.xml")
        group = window.find(".//control[@id='9562']/..")
        self.assertIn("Control.IsVisible(562)", group.findtext("visible"))
        title, summary, counter = (group.find(f"control[@id='{i}']") for i in (9561, 9562, 9563))
        self.assertEqual(title.findtext("label"), "$INFO[ListItem.Label]")
        self.assertEqual(title.findtext("width"), "auto")
        self.assertEqual(title.findtext("scroll"), "false")
        self.assertEqual(summary.findtext("label"), "$INFO[Window.Property(XboxGameOverview)]")
        self.assertEqual(summary.findtext("scroll"), "true")
        self.assertEqual(summary.findtext("scrollcontinuous"), "true")
        self.assertEqual(summary.findtext("scrollspeed"), "60")
        self.assertIn("Container.NumItems", counter.findtext("label"))
        self.assertEqual(counter.findtext("align"), "left")

    def test_layouts(self):
        window = ET.parse(SKIN / "MyPrograms.xml")
        panel = window.find(".//control[@id='562']")
        self.assertIn("562", window.findtext("views").split(","))
        self.assertIn("Container.Content(games)", panel.findtext("visible"))
        self.assertEqual(panel.findtext("onleft"), "9000")
        self.assertEqual(panel.findtext("preloaditems"), "0")
        layouts = panel.findall("itemlayout")
        focused = panel.findall("focusedlayout")
        self.assertEqual(len(layouts), 13)
        self.assertEqual(len(focused), len(layouts))
        limits = (PORT / "xbmc/platform/xbox/filesystem/SnesLibrary.h").read_text()
        page = int(re.search(r"GameWallPageSize = (\d+)", limits)[1])
        grids = {}
        for tile, selected in zip(layouts, focused):
            self.assertEqual(tile.attrib, selected.attrib)
            condition = tile.attrib["condition"]
            wide = "!String.IsEqual(Skin.AspectRatio" in condition
            snes = "Container.FolderName,Super Nintendo" in condition
            self.assertEqual(snes, "Container.FolderName,Nintendo 64" in condition)
            unpaged = "String.IsEmpty(Container.Property(wall.paged))" in condition and (
                "!String.IsEmpty" not in condition)
            size = "medium" if ",small)" in condition and ",large)" in condition else (
                "small" if ",small)" in condition else "large")
            width, height = int(tile.get("width")), int(tile.get("height"))
            rows = (1080 if wide else 1440) - int(panel.findtext("bottom"))
            grid = int(panel.findtext("width")) // width, rows // height
            key = ("snes" if snes else "default", wide, size, unpaged)
            self.assertNotIn(key, grids)
            if snes:
                # Kodi takes the first matching layout.
                self.assertNotIn(("default", wide, size, False), grids)
            grids[key] = grid
            if not unpaged:
                self.assertLessEqual(grid[0] * grid[1], page)
            for layout, focus in [(tile, "false"), (selected, "true")]:
                params = {p.get("name"): p.get("value") for p in layout.findall("include/param")}
                self.assertEqual(params["focused"], focus)
                self.assertEqual(width, int(params["width"]) + 2 * int(params["margin"]))
                self.assertEqual(height, int(params["height"]) + 2 * int(params["margin"]))
        for (platform, wide, size, unpaged), grid in grids.items():
            expected = {
                ("default", False): [(12, 7), (8, 5), (6, 4)],
                ("default", True): [(14, 6), (9, 4), (7, 3)],
                ("snes", False): [(12, 11), (8, 8), (6, 6)],
                ("snes", True): [(14, 10) if unpaged else (12, 7), (9, 6), (7, 5)],
            }
            self.assertEqual(grid, expected[platform, wide][("small", "medium", "large").index(size)])
        art = ET.parse(SKIN / "XboxGamePlatform.xml")
        self.assertEqual(art.findtext(".//include[@name='XboxFullscreenTile']//aspectratio"), "keep")
        first = art.find(".//variable[@name='XboxGameWallImage']/value")
        self.assertIn("Container.FolderName,Super Nintendo", first.get("condition"))
        self.assertIn("Container.FolderName,Nintendo 64", first.get("condition"))
        self.assertIn("XboxGameCoverSize),small", first.get("condition"))
        self.assertEqual(first.text, "$INFO[ListItem.Art(densegamewall)]")


if __name__ == "__main__":
    unittest.main()
