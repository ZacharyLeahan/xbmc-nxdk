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
def numbered(folder, *rows, old="_old/"):
    """Emulator releases. Rows of (version, file), oldest first. A file in Xbins' old folder starts with "~"."""
    return xbins("emulators/" + folder, *[
        (version, tuple(n.replace("~", old) for n in (names if isinstance(names, tuple) else (names,))))
        for version, names in rows])


def series(stem, *versions):
    """The usual case: ~stem1.zip, ~stem2.zip and so on."""
    return [(str(v).strip("~"), ("~" if str(v).startswith("~") else "") + stem + str(v).strip("~") + ".zip") for v in versions]


def emulator(id, title, system, names, builds, **extra):
    return dict(id=id, title=title, kind="Emulator", system=system, names=names, builds=builds, **extra)


def old(*versions):
    return [f"~{v}" for v in versions]


# Recognized by contents, so names only matter for builds nobody has listed.
# Packs that include games are left out, whoever made them.
EMULATORS = [
    emulator("adamx", "AdamX", "ColecoVision", ["adamx", "colecovision"], numbered(
        "Colecovision/AdamX", *series("adamx_v", *old(1, 2, 3, 4)), ("6", "AdamX_v6.zip"), ("7", "AdamX_v7.zip")), pick=True),
    emulator("arnoldx", "ArnoldX", "Amstrad CPC", ["arnoldx"], numbered(
        "amstrad_cpc/arnoldx", *series("arnoldx_v", *old(1, 2, 3), 5), ("6", "ArnoldX_v6.zip")), pick=True),
    emulator("atari7800x", "Atari7800X", "Atari 7800", ["atari7800"], numbered(
        "atari7800", *series("atari7800x_v", *old(1, 2, 3, 4), 6), ("7", "Atari7800x_v7.zip")), pick=True),
    emulator("atarixlbox", "AtariXLBox", "Atari 5200 and XL", ["atarixlbox", "atari5200"], numbered(
        "atari800_5200", *series("atarixlbox_v", *old(1, 2, 3, 4, 5, 6)), ("9", "Atarixlbox-v9.zip")), pick=True),
    emulator("blissx", "BlissX", "Intellivision", ["blissx", "intellivision"], numbered(
        "intellivision/bliss", ("1", "~bliss_xbox_v1.zip"), *series("blissx_v", *old(2, 3, 4, 5, 6, 7), 10),
        ("11", "Blissx_v11.zip")), pick=True),
    emulator("bluemsxbox", "BlueMSXBox", "MSX", ["bluemsx"], numbered(
        "msx/bluemsxbox", *series("bluemsxbox_v", *old(1, 2, 3, 4)), *series("Bluemsxbox_v", *old(5, 6)),
        ("8", "bluemsxbox_v8.zip"), ("9", "Bluemsxbox_v9.zip")), pick=True),
    emulator("bochs", "Bochs", "PC", ["bochs"], numbered("x86/bochs", ("1", "bochs_xbox_v1.rar"))),
    emulator("chip8x", "Chip8X", "CHIP-8", ["chip8x"], numbered(
        "CHIP8", *series("chip8x_v", *old(1, 2, 3), 4), ("6", "Chip8x_v06.zip")), pick=True),
    emulator("classic99x", "Classic99X", "TI-99", ["classic99"], numbered(
        "TI99", *series("classic99x_v", *old(1)), *series("Classic99X_v", 2, 3, 4)), pick=True),
    emulator("cpx3", "CPX3", "Arcade", ["cpx3"], numbered("CPS3/CPX3", ("1", "~CPX3_v1.zip"), ("10a", "CPX3_v10a.zip"))),
    emulator("daphnex", "DaphneX", "Laserdisc arcade", ["daphne"], numbered(
        "Daphne", ("0.91", "~DaphneX.v.0.91.XBINS-DEV/DaphneX_0.91.zip"), ("0.92", "~DaphneX.v.0.92.XBINS-DEV/daphneX_0_92.zip"),
        ("0.92b", "~DaphneX.v.0.92b.XBINS-DEV/daphneX_0_92b.zip"), ("0.93", "~DaphneX.v.0.93.XBINS-DEV/DaphneX_0_93.zip"),
        ("0.94", "~DaphneX.v.0.94.XBINS-DEV/DaphneX_V0_94.zip"), ("0.95", "~DaphneX.v.0.95.XBINS-DEV/DaphneX_0_95.zip"),
        ("0.96", "DaphneX.v.0.96.XBINS-DEV/DaphneX_0_96.zip")), pick=True),
    emulator("didntxspectrum", "DidntXSpectrum", "ZX Spectrum", ["didntxspectrum"], numbered(
        "spectrum/DidntXSpectrum", *series("didntxspectrum_v", 1, 2, 3), ("6", "DidntXSpectrum_v6.zip")), pick=True),
    emulator("dosxbox", "DOSXbox", "DOS", ["dosxbox"], numbered(
        "x86/dosxbox", *series("dosxbox_v", *old(1, 2, 3), 5, 6, 7, 8, 9, 10, 11, 12, 13)), pick=True),
    emulator("fceultrax", "FCEUltraX", "NES", ["fceultra"], numbered(
        "nes/fceu", *series("fceu_nes_xbox_v", *old(1, 2)), *series("fceultra_v", *old(*range(3, 17)), 17))),
    emulator("finalburnconsoles", "Final Burn Consoles", "Several consoles", ["finalburnconsoles"], numbered(
        "Final Burn Consoles", ("1.0", "Final Burn Consoles 1.0.rar"), ("1.1", "Final Burn Consoles 1.0 to 1.1.rar"),
        ("1.2", "Final Burn Consoles 1.0 to 1.2.rar"))),
    emulator("kegsx", "KegsX", "Apple IIGS", ["kegsx"], numbered(
        "apple", *series("kegsx_v", *old(1, 2, 3), 4), ("5", "KegsX_v5.rar"), ("5b", "KegsX_v5b.rar"))),
    emulator("kiemux", "KI-EmuX", "Arcade", ["kiemux"], numbered(
        "arcade/u64-X", ("beta 2", "~KI_EmuXbeta2.rar"), ("beta 2.1", "KI_EmuXbeta2.1.rar"))),
    emulator("mameox", "MAMEoX", "Arcade", ["mameoxv", "mameox0"], numbered(
        "arcade/MAMEoX", ("0.72.1", "~MAMEoX_v0.72.1b(patched2retail).zip"), ("0.74.1", "~MAMEoX_v0.74.1b_binary.zip"),
        ("0.76.1", "~MAMEoX_v0.76.1b_binary.zip"), ("0.79.1", "~MAMEoX_v0.79.1b_binary.zip"),
        ("0.84 b1", "~MAMEoX_v0.84.b1_binary.zip"), ("0.84 b2", "~MAMEoX_v0.84.b2_binary.zip"),
        ("0.84 b3", ("MAMEoX_v0.84.b3_binary.zip", "MAMEoX_v0.84.b3_updated.zip"))), pick=True),
    emulator("mednafenxlynx", "MednafenX Lynx", "Atari Lynx", ["mednafenxlynx", "mednafenlynx"], numbered(
        "lynx/mednafenx_lynx", *series("mednafenx_lynx_v", *old(1, 2, 3, 4)),
        ("5", ("~mednafenx_lynx_v5.zip", "~mednafenx_lynx_v5_fixed_xbe.zip")), *series("Mednafenx_Lynx_v", 7, 8)), pick=True),
    emulator("mednafenxnes", "MednafenX NES", "NES", ["mednafenxnes", "mednafennes"], numbered(
        "nes/mednafenx_nes", *series("mednafenx_nes_v", *old(1, 2, 3, 4, 5, 6, 7, 8)),
        ("9", ("~mednafenx_nes_v9.zip", "~mednafenx_nes_v9_fixed.zip")), ("15", "mednafenx_nes_v15.zip"),
        ("16", "MednafenX_Nes_v16.zip")), pick=True),
    emulator("mednafenxpce", "MednafenX PCE", "PC Engine", ["mednafenxpce", "mednafenpce"], numbered(
        "pce-tg16/mednafenx_pce", *series("mednafenx_pce_v", *old(1, 2, 3), 4),
        ("6b15", "Mednafenx_pce_v6b15.zip"), ("6b16", "Mednafenx_pce_v6b16.zip"), ("8", "Mednafenx_pce_v8.zip")), pick=True),
    emulator("mekax", "MekaX", "Master System", ["mekax", "mastersystem"], numbered(
        "sms/MekaX", ("1", "~mekax_v1.zip"), ("2", "mekax_v2.zip"), ("4", "MekaX-v4.zip")), pick=True),
    emulator("messtrex", "MessTrex", "Vectrex", ["messtrex"], numbered(
        "vectrex/MessTrex", ("4", "MessTrex_v4.zip")), pick=True),
    emulator("neogenesis", "NeoGenesis", "Genesis", ["neogenesis"], numbered(
        "genesis/neogenesis", *series("neogenesis_v", *old(*range(1, 24)), 25), ("26", "Neogenesis_v26.zip")), pick=True),
    emulator("neogensplusgx", "NeoGensPlusGX", "Sega CD", ["neogensplusgx"], numbered(
        "genesis/NeoGensPlusGX", ("2", "NeoGensPlusGX_v2.zip")), pick=True),
    emulator("neopopx", "NeoPopX", "Neo Geo Pocket", ["neopopx"], numbered(
        "ngp/neopopx_xport", ("1", "~neopop_ngpc_xbox_v1.zip"), *series("neopopx_v", *old(2, 3, 4), 5),
        ("7", "Neopopx_v7.zip")), pick=True),
    emulator("nestopiax", "NestopiaX", "NES", ["nestopiax"], numbered(
        "nes/NestopiaX", ("1.2", "NestopiaX 1.2.zip"), ("1.3", "NestopiaX 1.3.zip"))),
    emulator("odysseyx", "OdysseyX", "Odyssey 2", ["odysseyx", "odyssey2"], numbered(
        "odyssey/odysseyx", *series("odysseyx_v", *old(1), 2), ("4", "Odysseyx_v4.zip")), pick=True),
    emulator("pcsxbox", "PCSXbox", "PlayStation", ["pcsxbox"], numbered(
        "psx/pcsxbox", ("1", "~pcsxbox__v1.zip"), ("2", "~pcsxbox_v2_xbe_only.zip"), ("3", "~pcsxbox_v3_xbe_only.zip"),
        *series("pcsxbox_v", *old(*range(4, 21))),
        ("21", ("PcsXbox V21b4 (Redux).zip", "PcsXbox V21 (Redux).zip")), ("22b25", "PcsXbox V22b25.zip"),
        ("25", "PcsXbox V25.zip")), pick=True),
    emulator("pokemonminix", "PokemonMiniX", "Pokemon Mini", ["pokemonmini"], numbered(
        "PokemonMini", *series("pokemonminix_v", *old(1), 2), ("4", "Pokemonminix_v4.zip")), pick=True),
    emulator("retroarch", "RetroArch", "Several consoles", ["retroarch"], numbered(
        "RetroArch", *[(v, f"~retroarch-xbox1-v{v}.zip") for v in ("0.9.7", "0.9.8", "0.9.8.4", "0.9.9", "1.0.0.1", "1.0.0.2")],
        ("1.7.1", "~RetroArch-1.7.1.zip"), ("1.7.2", "RetroArch-1.7.2.zip"), old="old/"), pick=True),
    emulator("sarienx", "SarienX", "Sierra adventures", ["sarienx"], numbered("sierra", ("1", "SarienX.rar"))),
    emulator("snes9xbox", "Snes9xBox", "SNES", ["snes9x"], numbered(
        "snes/Snes9XBox", *series("snes9xbox_v", *old(1, 2)), ("3", "~Snes9xbox_V3.zip"), ("4", "Snes9xbox_V4.zip"),
        ("6b08", "Snes9xbox_v6b08.zip"), ("6", "Snes9xbox_V6.zip")), pick=True),
    emulator("softvmux", "SoftVMUX", "Dreamcast VMU", ["softvmux"], numbered(
        "VMU", *series("softvmux_v", *old(1), 2, 3), ("4", "Softvmux_v4.zip")), pick=True),
    emulator("supervisionx", "SuperVisionX", "Watara Supervision", ["supervisionx"], numbered(
        "SuperVision", *series("supervisionx_v", *old(1, 2), 3, 4), ("5", "Supervisionx_v5.zip")), pick=True),
    emulator("surreal64", "Surreal64 CE", "Nintendo 64", ["surreal64"], numbered(
        "N64/Surreal64/Surreal64_CE", ("B5.3", "~Surreal64_XXX_CE_B5.3.zip"), ("B5.31", "~Surreal64_XXX_CE_B5.31.zip"),
        ("B5.4", "~Surreal64_XXX_CE_B5.4.rar"), ("B5.5", "~Surreal64 CE B5.5.7z"), ("B5.51", "~Surreal64 CE B5.51.7z"),
        ("B6.0", "Surreal64CE B6.0.7z"))),
    emulator("vice20x", "Vice20X", "VIC-20", ["vice20"], numbered(
        "vic20", *series("vice20x_v", *old(1, 2, 3, 4), 5, 6), ("7", "Vice20x_v7.zip")), pick=True),
    emulator("vice64x", "Vice64X", "Commodore 64", ["vice64"], numbered(
        "c64/vice64x", *series("vice64x_v", *old(1, 2)), ("3", ("~vice64x_v3.zip", "~vice64x_v3_xbe_only.zip")),
        *series("vice64x_v", *old(4, 5, 6, 7), 8), ("15", "Vice64X_v15.zip")), pick=True),
    emulator("vicepetx", "VicePETX", "Commodore PET", ["vicepet"], numbered(
        "PET", *series("vicepetx_v", *old(1, 2, 3), 4, 5), ("7", "Vicepetx_v7.zip")), pick=True),
    emulator("virtualboyx", "VirtualBoyX", "Virtual Boy", ["virtualboyx"], numbered(
        "Virtual Boy", *series("virtualboyx_v", *old(1), 2, 3), ("4", "Virtualboyx_v4.zip")), pick=True),
    emulator("winstonx", "WinSTonX", "Atari ST", ["winstonx"], numbered(
        "atari_st/winstonx", *series("winston_xbox_v", *old(1, 2)), *series("winstonx_v", *old(3, 4, 5, 6, 7), 9),
        ("9b06", "WinstonX_v9b06.zip")), pick=True),
    emulator("winuaex", "WinUAEX", "Amiga", ["winuaex"], numbered(
        "amiga/winuaex", *series("winuaex_v", *old(*range(1, 13), 14, 15, 16), 17, 18)), pick=True),
    emulator("wonderswanx", "WonderSwanX", "WonderSwan", ["wonderswanx"], numbered(
        "wonderswan/wonderswanx", *series("wonderswanx_v", *old(1, 2, 3), 4, 5), ("6", "Wonderswanx_v6.zip")), pick=True),
    emulator("x68000x", "X68000X", "Sharp X68000", ["x68000x"], numbered(
        "x68000/x68000x", *series("x68000x_v", *old(1, 2, 3), 4, 5), ("7", "X68000X_v7.zip"), old="old_/"), pick=True),
    emulator("xboyadvance", "XBoyAdvance", "Game Boy Advance", ["xboyadvance", "gameboyadvanceemulator"], numbered(
        "gba/Xboyadvance", *series("xboyadvance_v", *old(*range(1, 23)), 24), ("26", "Xboyadvance_v26.zip")), pick=True),
    emulator("xmac", "XMac", "Macintosh", ["xmac"], numbered(
        "mac plus", ("beta 1", "~xmacb1.rar"), ("beta 2", "xmacb2.rar"))),
    emulator("xneoraine", "XNeoRaine", "Neo Geo CD", ["xneoraine"], numbered("xNeoRaine", ("1", "xNeoRaine.rar"))),
    emulator("xraine", "XRaine", "Arcade", ["xraine"], numbered("arcade/xRaine", ("1", "xRaine.rar"))),
    emulator("xthom", "XThom", "Thomson TO7", ["xthom"], numbered("thomson to7-70", ("beta 0.2", "xthombeta0_2.rar"))),
    emulator("xvectrex", "XVectrex", "Vectrex", ["xvectrex"], numbered("vectrex/Xvectrex", ("beta 1", "XVectrexb1.rar"))),
    emulator("xzx81", "XZX81", "Sinclair ZX81", ["xzx81"], numbered(
        "zx81/Xzx81", ("beta 1", "~Xzx81b1.rar"), ("beta 2", "Xzx81b2.rar"))),
    emulator("yabause", "Yabause CE", "Saturn", ["yabause"], numbered(
        "Sega Saturn", ("A1.0", "Yabause_CE_PUBLIC_A1.0.7z"))),
    emulator("z26x", "Z26X", "Atari 2600", ["z26x"], numbered(
        "2600/z26", ("1", "~z26_atari2600_xbox_v1.zip"), *series("z26x_v", *old(2, 3, 4, 5), 7), ("8", "Z26x_v8.zip")), pick=True),
    emulator("zsnexbox", "ZsnexBox", "SNES", ["zsnexbox"], numbered(
        "snes/ZsnexBox", *[(v, f"~ZsnexBox {v}.zip") for v in ("2.5", "2.6", "2.7", "2.8", "2.9", "2.92", "2.97", "2.98")],
        ("2.99", "~ZsnexBox 2.99.rar"), ("3.3", "~ZsnexBox 3.3.7z"), ("3.4", "~ZsnexBox 3.4.7z"),
        ("3.5", "~ZsnexBox 3.5.7z"), ("3.6", "~ZsnexBox 3.5 to 3.6 upgrade.7z"), ("3.7", "ZsnexBox 3.7.rar"))),
    emulator("3dox", "3DOx", "3DO", ["3dox"], numbered(
        "3do", ("0.699", "3dox.alpha.0.699.zip"), ("0.702", "3dox.alpha.0.702.zip")), pick=True),
]

def download(space, launcher="default.xbe", **extra):
    return dict(source="Xbins", launcher=launcher, space=space, **extra)


# Releases Omega can unpack: ZIPs whose folder, launcher, size and file names were
# checked. Space is the ZIP plus every file in 16 KB steps. Games inside are skipped.
EMULATOR_GETS = {
    "adamx": download(53362688),
    "arnoldx": download(52707328),
    "atari7800x": download(56459264),
    "atarixlbox": download(112017408),
    "blissx": download(91848704),
    "bluemsxbox": download(71286784),
    "chip8x": download(61898752),
    "classic99x": download(52445184),
    "cpx3": download(3145728),
    "daphnex": download(15433728, launcher="daphne_xbox.xbe"),
    "didntxspectrum": download(74842112),
    "dosxbox": download(5865472),
    "fceultrax": download(10256384),
    "mameox": download(52871168, root="MAMEoX_v0.84.b3_Lightgun"),
    "mednafenxlynx": download(61915136),
    "mednafenxnes": download(75022336),
    "mednafenxpce": download(85999616),
    "mekax": download(74186752),
    "messtrex": download(54345728, skip=["roms/"]),
    "neogenesis": download(119652352),
    "neogensplusgx": download(127008768),
    "neopopx": download(40976384),
    "nestopiax": download(164626432, root="NestopiaX 1.3"),
    "odysseyx": download(89260032),
    "pcsxbox": download(90046464),
    "pokemonminix": download(65241088),
    "retroarch": download(154959872),
    "snes9xbox": download(100745216),
    "softvmux": download(73203712, skip=["vmuroms/PACMAN.VMS", "vmuroms/TETRIS.VMS"]),
    "supervisionx": download(91815936),
    "vice20x": download(56573952),
    "vice64x": download(246185984, skip=["gamebase/games/", "gamebase/music/"]),
    "vicepetx": download(56885248, skip=["petgames/petgms02.zip"]),
    "virtualboyx": download(53854208),
    "winstonx": download(39518208),
    "winuaex": download(117309440),
    "wonderswanx": download(108331008),
    "x68000x": download(51118080),
    "xboyadvance": download(110919680),
    "z26x": download(72040448, skip=["a26roms/advnture.bin"]),
    "3dox": download(1622016, root="3dox"),
}

# Bundled helpers that other apps ship too. They never identify an app.
HELPERS = {"migrate-clean.xbe", "updater.xbe"}


def prints(xbes):
    rows = {(x["bytes"], x["payload_crc32"]) for x in xbes
            if x["file"].rsplit("/", 1)[-1].lower() not in HELPERS}
    return sorted([size, crc] for size, crc in rows)


def build(snapshot, revision):
    files = {row["path"]: row for row in snapshot["files"]}
    result, owners = [], {}
    for spec in APPS + EMULATORS:
        builds, latest = [], None
        for version, names in spec["builds"]:
            rows = [files[name] for name in names]
            latest = dict(rows[-1], url=XBINS.format_map(rows[-1]) if rows[-1].get("id") else "")
            xbes = [x for row in rows for x in row["xbes"]]
            if spec["kind"] == "Emulator":  # These share cores and tools. Only the file that starts them counts.
                xbes = [x for x in xbes if x["file"].rsplit("/", 1)[-1].lower() == "default.xbe"] or xbes
            builds.append([version, prints(xbes)])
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
        entry = {key: spec[key] for key in ("id", "title", "kind", "system", "pick", "names") if key in spec}
        entry["builds"] = [row for row in builds if row[1]]
        if entry["builds"][-1][0] != builds[-1][0]:
            raise ValueError(f"{spec['id']} has no launcher for its latest release")
        get = spec.get("get") or EMULATOR_GETS.get(spec["id"])
        if get:
            path = "/".join(part for part in (get.get("root"), get["launcher"]) if part)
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
