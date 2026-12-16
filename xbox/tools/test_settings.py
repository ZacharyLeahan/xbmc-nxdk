#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check the Settings files that must ship together on an original Xbox."""

from pathlib import Path
import re
import unittest
import xml.etree.ElementTree as ET

XBOX = Path(__file__).resolve().parents[1]
PORT = XBOX / "port"
SKIN = PORT / "addons/skin.estuary/xml"
DASHBOARD = (XBOX / "xodk/application/web/ChorusSettings.cpp").read_text(encoding="utf8")


class SettingsTest(unittest.TestCase):
    def test_hub(self):
        shared = (XBOX / "shared-files.txt").read_text().splitlines()
        for filename in ("Settings.xml", "SettingsCategory.xml", "SettingsSystemInfo.xml", "SkinSettings.xml"):
            path = SKIN / filename
            self.assertNotIn(path.relative_to(PORT).as_posix(), shared)
            ET.parse(path)
        hub = ET.parse(SKIN / "Settings.xml")
        rows = hub.findall(".//control[@type='panel']/content")
        self.assertEqual([len(row) for row in rows], [4, 4])
        self.assertEqual([item.findtext("onclick") for row in rows for item in row],
                         [f"ActivateWindow({window})" for window in
                          ("GameSettings", "PlayerSettings", "MediaSettings", "InterfaceSettings",
                           "ServiceSettings", "SystemSettings", "addonbrowser", "systeminfo")])
        self.assertEqual(hub.findtext(".//control[@id='9002']/onclick"), "ActivateWindow(SystemSettings,advanced)")
        self.assertNotIn("SettingsLevelChange", (SKIN / "SettingsCategory.xml").read_text(encoding="utf8"))
        self.assertNotIn("19191", (SKIN / "SettingsSystemInfo.xml").read_text(encoding="utf8"))

    def test_settings_references(self):
        settings = {}
        for filename in ("settings.xml", "xodk.xml"):
            for item in ET.parse(PORT / "system/settings" / filename).iter("setting"):
                settings[item.attrib["id"]] = item
        groups = re.findall(r'add\("([\w]+)", \d+, \{([^}]+)\}\);', DASHBOARD)
        self.assertTrue(groups)
        visible = {key for _, body in groups for key in re.findall(r'"([\w.]+)"', body)}
        self.assertFalse(visible - settings.keys())
        self.assertTrue({"system.xboxaudio", "services.webserver", "services.mcp", "services.ftp",
                         "services.tailscale", "services.ngrok", "system.targettemperature"} <= visible)
        for key in visible:
            for dependency in settings[key].iter("dependency"):
                # The fixed Estuary skin and language supply properties and
                # refresh triggers, not switches the viewer has to enable.
                if (dependency.get("setting") and dependency.get("type") == "enable"
                        and dependency.get("on") != "property"):
                    self.assertIn(dependency.get("setting"), visible, key)
        for key in settings:
            if key.startswith("dashboard."):
                self.assertIn(key, visible)
                self.assertGreaterEqual(DASHBOARD.count(f'"{key}"'), 2, key)
        for key in ("gamesgeneral.previews", "gamesgeneral.previewsound", "gamesgeneral.offersaves"):
            self.assertEqual(settings[key].findtext("default"), "true")
        self.assertNotIn("services.ngroktoken", visible)

    def test_strings(self):
        po = (XBOX / "language/resource.language.en_gb.po").read_text(encoding="utf8")
        labels = re.findall(r'msgctxt "#(\d+)"', po)
        self.assertEqual(len(labels), len(set(labels)))
        files = list(SKIN.glob("*Settings*.xml")) + list((PORT / "system/settings").glob("*.xml"))
        text = DASHBOARD + "".join(f.read_text(encoding="utf8") for f in files)
        self.assertFalse(set(re.findall(r"\b39[78]\d{2}\b", text)) - set(labels))


if __name__ == "__main__":
    unittest.main()
