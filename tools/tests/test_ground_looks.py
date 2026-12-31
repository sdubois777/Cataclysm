"""The scripts that make the broken ground and the code that places it name the same things, and no picture reaches its border.

`generate_ground_looks.py` runs inside the editor, so it is read here and not run. How the ground looks is judged in pictures.
"""
from __future__ import annotations

import pathlib
import re
import sys

import numpy as np
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import ground_pictures  # noqa: E402

SCRIPT = (ROOT / "tools/generate_ground_looks.py").read_text(encoding="utf-8")
#: The code that places them, and one file of rows for each damage type.
PLACED = "".join(path.read_text(encoding="utf-8") for path in sorted((ROOT / "game/Source/Cataclysm/AbilitySystem").glob("CataclysmGroundLook*.cpp")))


def test_the_game_places_only_what_the_script_builds():
    looks = re.search(r"^LOOKS = \{(.*?)\}\}$", SCRIPT, re.MULTILINE | re.DOTALL)
    built = {f"MI_FX_Ground_{name}" for name in re.findall(r'"(\w+)": \{', looks[1])} | {"M_FX_Rock"}
    stones = re.search(r"^STONES = \{(.*?)\}$", SCRIPT, re.MULTILINE | re.DOTALL)
    built |= {f"SM_FX_Stone_{name}" for name in re.findall(r'"(\w+)": \d+', stones[1])}
    assert len([name for name in built if name.startswith("SM_FX_Stone_")]) == 17
    placed = set(re.findall(r'TEXT\("/Game/Effects/\w+/(\w+)\.', PLACED))
    assert placed == built
    for name in placed:
        folder = "Meshes" if name.startswith("SM_") else "Materials"
        assert (ROOT / "game/Content/Effects" / folder / f"{name}.uasset").is_file(), name


def test_every_number_the_game_sets_is_one_the_materials_read():
    told = set(re.findall(r'(?:ParameterValue\(TEXT\(|const FName \w+\(TEXT\()"(\w+)"', PLACED))
    # `Stays` since 2026-12-30: the cracks round Buried Fire's sword "brighten every second" (`ACataclysmGroundLook::GlowAs`).
    assert told == {"DepthCm", "RadiusCm", "Turn", "BornAt", "HotAt", "ClosesAt", "Fire", "Stays", "Band", "Mirror", "Spread"}
    scalars = set(re.findall(r'"(\w+)": ', re.search(r"^SCALARS = \{(.*?)\}$", SCRIPT, re.MULTILINE | re.DOTALL)[1]))
    # A WAY TORN AS ONE PICTURE OF THREE BANDS (`M_War_TornGround`) is told which band it draws; that material's own numbers are with War's Spear.
    spear = (ROOT / "tools/generate_war_spear.py").read_text(encoding="utf-8")
    torn = set(re.findall(r'"(\w+)": ', re.search(r"^TORN_SCALARS = \{(.*?)\}$", spear, re.MULTILINE)[1]))
    assert {"Band", "Mirror"} <= torn and not {"Band", "Mirror"} & scalars
    assert told - {"Fire"} <= scalars | torn and 'parameter_name="Fire"' in SCRIPT


def test_nothing_reaches_the_pictures_border_and_the_game_knows_how_wide_it_is():
    for name, (a, _, _, _) in ground_pictures.everything().items():
        edge = np.concatenate([a[0], a[-1], a[:, 0], a[:, -1]])
        assert edge[:, 3].max() == 0 and edge[:, 0].max() == 0, name
    assert ground_pictures.REACH == 1.25 and "PictureReach = 1.25f" in (
        ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmGroundLook.h").read_text(encoding="utf-8")


def test_every_slab_leans_inside_the_ground_that_broke():
    rows = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmGroundLooksDemonic.cpp").read_text(encoding="utf-8")
    counts = {}
    for name, places in re.findall(r"FCataclysmSlabPlace (\w+)\[\] = \{(.*?)\};", rows, re.DOTALL):
        found = [tuple(map(float, one)) for one in re.findall(r"\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f\}", places)]
        assert all(0.3 < np.hypot(across, down) <= 1.0 for across, down, _ in found), name
        counts[name] = len(found)
    # THE BUILD ORDER OF 2026-12-23: 10 to 14 round Crater, 12 to 18 for Break the World, a few round Infernal Plunge.
    assert 10 <= counts["PitSlabs"] <= 14 and 12 <= counts["BowlSlabs"] <= 18 and 3 <= counts["LavaSlabs"] <= 6


def test_pictures_made_from_models_are_put_into_the_same_form(tmp_path):
    """Depth, heat, when each slab gives way and the cover, in the order the material reads them (2026-12-23)."""
    theirs, ours = tmp_path / "theirs", tmp_path / "ours"
    theirs.mkdir()
    ours.mkdir()
    for name in ground_pictures.FROM_MODELS:
        Image.fromarray(np.full((8, 8), 51 * 257, np.uint16)).save(theirs / f"{name}_H.png")
        Image.fromarray(np.full((8, 8, 4), (10, 20, 30, 40), np.uint8), "RGBA").save(theirs / f"{name}_A.png")
        Image.fromarray(np.full((8, 8, 4), (50, 60, 70, 80), np.uint8), "RGBA").save(theirs / f"{name}_B.png")
    ground_pictures.packed(theirs, ours)
    for look in ("Pit", "Bowl", "Crack", "Crack_2", "Crack_3"):
        assert tuple(np.asarray(Image.open(ours / f"T_Ground_{look}_A.png"))[3, 3]) == (51, 20, 10, 40)
        assert tuple(np.asarray(Image.open(ours / f"T_Ground_{look}_B.png"))[3, 3]) == (50, 60, 70, 80)


def test_the_rocks_surface_repeats_without_a_seam():
    high = ground_pictures.rock()[..., 0]
    for across in (high, high.T):
        # THE STEP OVER THE EDGE is no larger than the steps beside it.
        assert np.abs(across[0] - across[-1]).mean() < 1.5 * np.abs(np.diff(across, axis=0)).mean()
