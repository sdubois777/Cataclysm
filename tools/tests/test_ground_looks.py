"""The scripts that make the broken ground and the code that places it name the same things, and no picture reaches its border.

`generate_ground_looks.py` runs inside the editor, so it is read here and not run. How the ground looks is judged in pictures.
"""
from __future__ import annotations

import pathlib
import re
import sys

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import ground_pictures  # noqa: E402

SCRIPT = (ROOT / "tools/generate_ground_looks.py").read_text(encoding="utf-8")
PLACED = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmGroundLook.cpp").read_text(encoding="utf-8")


def test_the_game_places_only_what_the_script_builds():
    looks = re.search(r"^LOOKS = \{(.*)\}$", SCRIPT, re.MULTILINE)
    built = {f"MI_FX_Ground_{name}" for name in re.findall(r'"(\w+)": \{', looks[1])} | {"M_FX_Rock"}
    built |= {f"SM_FX_Rock_{i}" for i in range(1, 5)}
    placed = set(re.findall(r'TEXT\("/Game/Effects/\w+/(\w+)\.', PLACED))
    assert placed == built
    for name in placed:
        folder = "Meshes" if name.startswith("SM_") else "Materials"
        assert (ROOT / "game/Content/Effects" / folder / f"{name}.uasset").is_file(), name


def test_every_number_the_game_sets_is_one_the_materials_read():
    told = set(re.findall(r'(?:ParameterValue\(TEXT\(|const FName \w+\(TEXT\()"(\w+)"', PLACED))
    assert told == {"DepthCm", "RadiusCm", "Turn", "BornAt", "ClosesAt", "Fire"}
    scalars = set(re.findall(r'"(\w+)": ', re.search(r"^SCALARS = \{(.*)\}$", SCRIPT, re.MULTILINE)[1]))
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
