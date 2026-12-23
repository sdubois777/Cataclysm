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
import ground_rocks  # noqa: E402

SCRIPT = (ROOT / "tools/generate_ground_looks.py").read_text(encoding="utf-8")
#: The code that places them, and one file of rows for each damage type.
PLACED = "".join(path.read_text(encoding="utf-8") for path in sorted((ROOT / "game/Source/Cataclysm/AbilitySystem").glob("CataclysmGroundLook*.cpp")))


def test_the_game_places_only_what_the_script_builds():
    looks = re.search(r"^LOOKS = \{(.*?)\}\}$", SCRIPT, re.MULTILINE | re.DOTALL)
    built = {f"MI_FX_Ground_{name}" for name in re.findall(r'"(\w+)": \{', looks[1])} | {"M_FX_Rock"}
    built |= {f"SM_FX_Rock_{i}" for i in range(1, 5)}
    placed = set(re.findall(r'TEXT\("/Game/Effects/\w+/(\w+)\.', PLACED))
    assert placed == built
    for name in placed:
        folder = "Meshes" if name.startswith("SM_") else "Materials"
        assert (ROOT / "game/Content/Effects" / folder / f"{name}.uasset").is_file(), name


def test_every_number_the_game_sets_is_one_the_materials_read():
    told = set(re.findall(r'(?:ParameterValue\(TEXT\(|const FName \w+\(TEXT\()"(\w+)"', PLACED))
    assert told == {"DepthCm", "RadiusCm", "Turn", "BornAt", "HotAt", "ClosesAt", "Fire"}
    scalars = set(re.findall(r'"(\w+)": ', re.search(r"^SCALARS = \{(.*?)\}$", SCRIPT, re.MULTILINE | re.DOTALL)[1]))
    assert told - {"Fire"} <= scalars and 'parameter_name="Fire"' in SCRIPT


def test_a_crack_fills_its_circle_and_nothing_reaches_the_pictures_border():
    a, _ = ground_pictures.crack()
    edge = np.concatenate([a[0], a[-1], a[:, 0], a[:, -1]])
    assert edge[:, 3].max() == 0 and edge[:, 0].max() == 0
    x, y = ground_pictures.grid(a.shape[0])
    broken = np.hypot(x, y)[a[..., 0] > 0.4]
    # THE CIRCLE THAT TRIPS AN ENEMY IS 1 WIDE, and what is drawn must show how far it goes.
    assert 0.85 <= broken.max() <= 1.15
    assert ground_pictures.REACH == 1.25 and "PictureReach = 1.25f" in (
        ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmGroundLook.h").read_text(encoding="utf-8")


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


def test_a_rock_is_closed_uneven_and_a_metre_high():
    for seed, sides in ((3, 6), (11, 5), (29, 6), (47, 7)):
        faces = ground_rocks.faces(seed, sides)
        places = [at for face in faces for at, _, _ in face]
        assert 95 < max(z for _, _, z in places) < 130 and min(z for _, _, z in places) < -30
        # EVERY EDGE HAS A FACE ON BOTH SIDES, except round the foot, which is below the floor.
        edges = {}
        for face in faces:
            corners = [tuple(round(one, 3) for one in at) for at, _, _ in face]
            for i in range(3):
                edges[(corners[i], corners[i - 1])] = 1
        open_ones = [edge for edge in edges if edge[::-1] not in edges]
        assert len(open_ones) == ground_rocks.AROUND and all(z < -25 for edge in open_ones for _, _, z in edge)
