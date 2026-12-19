#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Build catalog/apps.json, the small list every Omega install reads.

The snapshot supplies sizes, fingerprints and checksums. A person supplies the
release order below, because folder names and dates do not say which is newer.
An app without "get" is recognized and compared, but Omega will not download it.
"space" is the ZIP plus its unpacked files, each rounded up to a 16 KiB cluster.
"""
import argparse
import json
from pathlib import Path

CATALOG = Path(__file__).resolve().parents[1] / "catalog"
XBINS = "https://api.skept.nl/v1/skeps/ogxbox/archive/files/{id}?rev={sha256}"


def xbins(folder, *rows):
    """Rows of (version, file or files), oldest first."""
    return [(version, [f"{folder}/{name}" for name in (names if isinstance(names, tuple) else (names,))])
            for version, names in rows]


APPS = [
    dict(id="avalaunch", title="Avalaunch", kind="Dashboard", names=["avalaunch"], builds=xbins(
        "dashboards/avalaunch",
        ("0.39", "_old/avalaunch039.rar"), ("0.40", "_old/avalaunch040.rar"),
        ("0.41", ("_old/avalaunch041.rar", "_old/avalaunch041b.rar")),
        ("0.43", "_old/avalaunch043.rar"), ("0.44", ("_old/avalaunch044.1.rar", "_old/avalaunch0442.rar")),
        ("0.45", "_old/avalaunch045.rar"),
        ("0.46", ("_old/avalaunch046.rar", "_old/avalaunch046.1.rar", "_old/avalaunch0462.rar", "_old/avalaunch0463.rar")),
        ("0.47", ("_old/Avalaunch047.rar", "_old/avalaunch0471.rar", "_old/Avalaunch0472.rar",
                  "_old/avalaunch0473.rar", "_old/avalaunch0474.rar")),
        ("0.48", ("_old/Avalaunch048.rar", "_old/avalaunch0482.rar", "_old/avalaunch0483.rar", "_old/avalaunch0484.rar",
                  "_old/avalaunch0485_do_not_use.rar", "_old/avalaunch04855_do_not_use.rar",
                  "_old/avalaunch04860.rar", "_old/avalaunch04861.rar", "_old/avalaunch04864.rar")),
        ("0.49.0", ("_old/avalaunch.0.49.0.rar", "_old/avalaunch.0.49.0.3.rar", "_old/avalaunch.0.49.0.4.rar")),
        ("0.49.1", "_old/Avalaunch.0.49.1.rar"), ("0.49.2", "_old/Avalaunch.0.49.2.rar"),
        ("0.49.3", ("Avalaunch.0.49.3.rar", "_old/Avalaunch_0.49.3_Patched.rar",
                    "Avalaunch 0.49.3 Patched (Update 1).rar", "Avalaunch 0.49.3 Patched (Update 2).rar"))),
        maker="Avalaunch", get=dict(source="avalaunch.net", root="Avalaunch-0.75.0", launcher="default.xbe", space=51806208)),
    dict(id="lithiumx", title="LithiumX", kind="Dashboard", names=["lithiumx"], builds=[], maker="LithiumX",
         get=dict(source="GitHub", root="bin", launcher="default.xbe", space=9846784)),
    dict(id="unleashx", title="UnleashX", kind="Dashboard", names=["unleashx"], builds=xbins(
        "dashboards/UnleashX",
        ("0.2", "_old/UnleashX_0_2_1201A.zip"), ("0.25", "_old/UnleashX_0_25_1218A.zip"),
        ("0.26", "_old/UnleashX_0_26_0119A.zip"), ("0.30", "_old/UnleashX_0_30_0220A.zip"),
        ("0.31", "_old/UnleashX_0_31_0229A.zip"), ("0.35", "_old/UnleashX_0_35_0605A.rar"),
        ("0.36", "_old/UnleashX_0_36_0620A.rar"),
        ("0.37", ("_old/UnleashX_0_37_1205A.rar", "_old/UnleashX_037_1207A.rar", "_old/UnleashX_0_37_1218A.rar")),
        ("0.38", ("_old/UnleashX_0_38_0501A.rar", "_old/UnleashX_0_38_0508A.rar", "_old/UnleashX_0_38_0515A.rar")),
        ("0.39.0212", "UnleashX_0_39_0212A.rar"), ("0.39.0222", "UnleashX_0_39_0222A.rar"),
        ("0.39.0515", "UnleashX_0_39_0515A.rar"),
        # The network patch is an alternative build of 0528, not a newer release.
        ("0.39.0528", ("UnleashX_0_39_0528A.rar", "UnleashX V0.39.0528A Build 584 (Network Patch).zip")))),
    dict(id="evolutionx", title="Evolution X", kind="Dashboard", names=["evolutionx", "evox"], builds=xbins(
        "dashboards/evolution-x/_official",
        ("2594", "_old/evolutionx_beta_1.8.2594.rar"), ("2812", "_old/evolutionx_beta_1.8.2812.rar"),
        ("3285", "_old/evolutionx_beta_v1.8.3285.rar"), ("3682", "_old/EvolutionX_V1_8_3682.rar"),
        ("3752", "_old/EvolutionX_V1_8_3752.rar"), ("3921", "_old/EvolutionX_Build_3921.rar"),
        ("3935", "EvolutionX Build 3935.rar"))),
    dict(id="uixlite", title="UIX Lite", kind="Dashboard", names=["uixlite"], builds=xbins(
        "dashboards/UIX/_UIX Lite",
        ("0.8.4", "UIX_Lite_0.8.4.zip"), ("0.9.5", "UIX_Lite_0.9.5.7z"), ("0.9.9.1b", "UIX_Lite_v0.9.9.1b.7z"),
        ("0.9.9.2b", "UIX_Lite_v0.9.9.2b.7z"), ("1.0.0b", "UIX.Lite.v1.0.0b-TheFTPUpdate.7z"))),
    dict(id="neodashx", title="NeoDashX", kind="Dashboard", names=["neodash"], builds=xbins(
        "dashboards/NeoDashX", ("1.3", "_old/NeoDashX_v1.3.rar"), ("1.4", "NeodashX_v1.4.rar"))),
    dict(id="anodx", title="AnOd-X", kind="Dashboard", names=["anodx"], builds=xbins(
        "dashboards/Anod-X", ("1.00", "_old/AnOd-X_1.00.rar"),
        ("1.01", ("_old/AnOd-X_1.01-Full-English.rar", "_old/AnOd-X_1.01-Full-French.rar")),
        ("1.02.1", ("AnOd-X_1.02.1_Full_English.rar", "AnOd-X_1.02.1_Full_Francais.rar")))),
    dict(id="xbmc4xbox", title="XBMC4Xbox", kind="Dashboard", names=["xbmc4xbox"], builds=[
        ("3.0.1", ["media players/xbmc4xbox/_old/XBMC4XBOX-3.0.1-STABLE.RAR"]),
        ("3.2.1", ["dashboards/XBMC/XBMC4XBOX-3.2.1-STABLE.zip"]),
        ("3.3 beta 2", ["dashboards/XBMC/XBMC4XBOX-3.3-BETA2.zip"]),
        ("3.5.3", ["media players/xbmc4xbox/XBMC4XBOX-3.5.3.zip"])]),
    dict(id="redux", title="XBMC4Xbox Redux", kind="Dashboard", names=["xbmc4xboxredux", "xodiredux"], builds=[],
         maker="XBMC4Xbox Redux"),
    dict(id="dvd2xbox", title="DVD2Xbox", kind="App", names=["dvd2xbox"], builds=xbins(
        "file managers/dvd2xbox", ("0.7.0", "_old/dvd2xbox07_0.rar"), ("0.7.1", "_old/dvd2xbox07_1.rar"),
        ("0.7.2", "_old/dvd2xbox07_2.rar"), ("0.7.4", "_old/dvd2xbox07_4.rar"), ("0.7.5", "_old/dvd2xbox07_5.zip"),
        ("0.7.6", "_old/dvd2xbox07_6.zip"), ("0.7.7", "_old/dvd2xbox07_7.zip"), ("0.7.8", "DVD2Xbox07_8.zip")),
        get=dict(source="Xbins", root="dvd2xbox07_8", launcher="default.xbe", space=13189120)),
    dict(id="xcat", title="XCAT", kind="App", names=["xcat"], builds=xbins(
        "utilities/XCAT", ("1.00", "_old/XCAT_v1.00.zip"), ("1.01", "_old/XCAT_v1.01.zip"),
        ("1.02", ("_old/XCAT_v1.02.zip", "_old/XCAT_v1.02b.zip")), ("1.03", "_old/XCAT_v1.03.zip"),
        ("1.04", "_old/XCAT_v1.04.zip"), ("1.05", "_old/XCAT_v1.05.zip"), ("1.06", "_old/XCAT_v1.06.zip"),
        ("1.07", "XCAT_v1.07.zip"), ("1.08", "XCAT_v1.08.zip")),
        get=dict(source="Xbins", root="XCAT_v1.08", launcher="XCAT_v1.08.xbe", space=18153472)),
    dict(id="xbpartitioner", title="XBpartitioner", kind="App", names=["xbpartitioner"], builds=xbins(
        "utilities/XBpartitioner", ("0.4", "_old/XBpartitioner_0.4.rar"), ("0.5", "_old/XBpartitioner_0.5.rar"),
        ("0.6", "_old/XBpartitioner_0.6.rar"), ("0.7", "_old/XBpartitioner_0.7.rar"), ("0.8", "_old/XBpartitioner_0.8.rar"),
        ("0.8.5", "_old/XBpartitioner_0.8.5.rar"), ("0.9", "_old/XBpartitioner_0.9.rar"),
        ("1.0", ("_old/XBpartitioner_1.0RC1.rar", "_old/XBpartitioner_1.0.rar")), ("1.1", "XBpartitioner_1.1.rar"),
        ("1.3", "XBpartitioner-1_3.7z"))),
    dict(id="xtoolbox", title="xToolBox", kind="App", names=["xtoolbox"], builds=xbins(
        "file managers/xtoolbox", ("0.1", "_old/xtoolbox_v0.1.rar"), ("0.2", "_old/xtoolbox0.2.rar"),
        ("0.3", "_old/xtoolbox_v0.3.rar"), ("0.4", "_old/xToolBox_v0.4.rar"), ("0.41", "xToolBox_v0.41.rar"))),
    dict(id="cpxtools", title="Complex Tools", kind="App", names=["cpxtools", "complextools"], builds=xbins(
        "file managers/complex tools", ("1.50", "_old/Complex.Tools.1.50-COMPLEX/cpxtools.rar"),
        ("1.60", "Complex.Tools.1.60-COMPLEX/cpxtools_1.60.rar"))),
    dict(id="boxplorer", title="boXplorer", kind="App", names=["boxplorer"], builds=xbins(
        "file managers/boxplorer", ("0.90", "_old/boxplorer090beta.zip"), ("0.95", "_old/boxplorer095beta.zip"),
        ("0.96", "boxplorer096beta.zip"))),
    dict(id="linksboks", title="LinksBoks", kind="App", names=["linksboks"], builds=xbins(
        "web browsers/linksboks", ("0.9", "_old/linksboks-0.9.rar"), ("0.91", "_old/linksboks-0.91.rar"),
        ("0.92", "_old/linksboks-0.92.rar"), ("0.99", "linksboks-0.99.rar"))),
    dict(id="configmagic", title="ConfigMagic", kind="App", names=["configmagic"], builds=xbins(
        "eeprom tools/Config Magic", ("1.6", "ConfigMagic-Xbox_v1.6-FINAL.rar"),
        ("1.6.1", "ConfigMagic-Xbox_v1.6.1-FINAL.rar"))),
    dict(id="hdtvtest", title="HDTV Test Application", kind="App", names=["hdtvtest"], builds=xbins(
        "utilities/HDTV Test application", ("1.1", "old/HDTV_Test_application_v1.1.zip"),
        ("1.2", "old/HDTV_Test_application_v1.2.zip"), ("1.3", "HDTV_Test_application_v1.3.zip"))),
    dict(id="versiondetector", title="Xbox Version Detector", kind="App", names=["xboxversiondetector"], builds=xbins(
        "utilities/Xbox Version Detector", ("1.0", "Xbox-Version-Detector.rar"))),
]
# Bundled helpers that other apps ship too. They never identify an app.
HELPERS = {"migrate-clean.xbe", "updater.xbe"}


def prints(xbes):
    rows = {(x["bytes"], x["payload_crc32"]) for x in xbes
            if x["file"].rsplit("/", 1)[-1].lower() not in HELPERS}
    return sorted([size, crc] for size, crc in rows)


def build(snapshot, revision):
    files = {row["path"]: row for row in snapshot["files"]}
    result, owners = [], {}
    for spec in APPS:
        builds, latest = [], None
        for version, names in spec["builds"]:
            rows = [files[name] for name in names]
            latest = dict(rows[-1], url=XBINS.format_map(rows[-1]) if rows[-1].get("id") else "")
            builds.append([version, prints([x for row in rows for x in row["xbes"]])])
        for row in snapshot["other_sources"]:  # Listed oldest first by the snapshot.
            if row["app"] == spec.get("maker"):
                latest = row
                builds.append([row["version"], prints(row["xbes"])])
        # A release can reuse an older launcher unchanged. Only the newest copy can
        # be named, and that is the safe answer: it never invents an update.
        for rank, (version, rows) in reversed(list(enumerate(builds))):
            for row in list(rows):
                owner = owners.setdefault(tuple(row), (spec["id"], rank))
                if owner[0] != spec["id"]:
                    raise ValueError(f"{spec['id']} {version} and {owner[0]} share a launcher")
                if owner[1] != rank:
                    rows.remove(row)
        entry = {key: spec[key] for key in ("id", "title", "kind", "names")}
        entry["builds"] = [row for row in builds if row[1]]
        if entry["builds"][-1][0] != builds[-1][0]:
            raise ValueError(f"{spec['id']} has no launcher for its latest release")
        if "get" in spec:
            get = spec["get"]
            path = f"{get['root']}/{get['launcher']}"
            launcher = next(x for x in latest["xbes"] if x["file"] == path)
            if not latest["url"].startswith("https://") or not latest["sha256"]:
                raise ValueError(f"{spec['id']} has no verified download")
            entry["get"] = dict(get, url=latest["url"], bytes=latest["bytes"], sha256=latest["sha256"],
                                xbe_sha256=launcher["sha256"])
        result.append(entry)
    return {"schema": 1, "revision": revision, "created": snapshot["created"], "apps": result}


if __name__ == "__main__":
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("--revision", type=int, required=True, help="Must rise with every published change.")
    args.add_argument("--out", type=Path, default=CATALOG / "apps.json")
    options = args.parse_args()
    data = build(json.loads((CATALOG / "xbins-snapshot.json").read_text("utf-8")), options.revision)
    rows = ",\n".join(json.dumps(app, separators=(",", ":")) for app in data.pop("apps"))
    options.out.write_text(json.dumps(data)[:-1] + ', "apps": [\n' + rows + "\n]}\n", "utf-8", newline="\n")
    print(f"{rows.count(chr(10)) + 1} apps, {options.out.stat().st_size} bytes")
