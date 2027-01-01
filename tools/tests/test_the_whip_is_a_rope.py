"""The whip in the hand is a rope (2026-12-25): what its model's script, the script that brings it into the game and the game's code have to agree on."""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import numpy as np
import pytest

REPO = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tools" / "models"))
import whip_model  # noqa: E402

CODE = (REPO / "game/Source/Cataclysm/Items/CataclysmWhipRope.cpp").read_text(encoding="utf-8")
HEADER = (REPO / "game/Source/Cataclysm/Items/CataclysmWhipRope.h").read_text(encoding="utf-8")
IMPORT = (REPO / "tools/import_weapons.py").read_text(encoding="utf-8")


@pytest.fixture(scope="module")
def whip():
    return whip_model.whip()


def test_the_model_is_within_its_limit_and_long_enough(whip):
    assert 1500 < whip.triangles() <= 4000
    high = np.array(whip.at)[:, 2]
    assert whip_model.LENGTH == 350
    assert high.max() == pytest.approx(whip_model.HIGH + whip_model.LENGTH, abs=0.1)
    assert whip_model.HIGH - whip_model.LOW == 28


def test_every_corner_is_held_whole_by_bones_beside_it(whip):
    for at, bones in zip(whip.at, whip.bones, strict=True):
        assert sum(bones.values()) == pytest.approx(1)
        assert len(bones) <= 2
        for bone in bones:
            assert bone < len(whip_model.BONES)
            if bone:
                begins = whip_model.HIGH + (bone - 1) * whip_model.PIECE_CM
                assert begins - 0.51 * whip_model.PIECE_CM <= at[2] <= begins + 1.51 * whip_model.PIECE_CM


def test_the_handle_is_held_by_the_hand_alone_and_the_lash_never(whip):
    """In a blow the lash is not drawn and the handle is, so no face may have a corner of each."""
    for face, slot in zip(whip.faces, whip.slots, strict=True):
        held_by_the_hand = [set(whip.bones[k]) == {0} for k in face]
        if slot == whip_model.HANDLE:
            assert all(held_by_the_hand)
        else:
            assert min(whip.at[k][2] for k in face) >= whip_model.HIGH


def test_the_game_the_model_and_the_import_count_alike():
    def number(name):
        return float(re.search(rf"constexpr \w+ {name} = ([\d.]+);", HEADER).group(1))

    assert number("Pieces") == whip_model.PIECES
    assert number("PieceCm") == whip_model.PIECE_CM
    assert float(re.search(r"constexpr int32 LashSlot = (\d);", CODE).group(1)) == whip_model.LASH
    ring, thick, thick_too, thin = map(float, re.search(r"FMath::Lerp\(([\d.]+), ([\d.]+), Cm / SwellsCm\) : FMath::Lerp\(([\d.]+), ([\d.]+), ", CODE).groups())
    assert (ring, thick, thick_too, thin) == (whip_model.BEGINS / 2, whip_model.THICK / 2, whip_model.THICK / 2, whip_model.THIN / 2)
    assert float(re.search(r"SwellsCm = ([\d.]+);", CODE).group(1)) == whip_model.SWELLS
    assert float(re.search(r"TailAtCm = LengthCm - ([\d.]+);", CODE).group(1)) == whip_model.TAIL
    assert 'BONES = ["handle", *(f"lash_{k + 1:02d}" for k in range(28))]' in IMPORT
    assert whip_model.BONES == ["handle", *(f"lash_{k + 1:02d}" for k in range(28))]
    # EACH OF THE FIVE WHIPS HAS A ROPE beside its coil, under the coil's name with another beginning.
    assert 'TEXT("SM_Weapon_"), TEXT("SK_Weapon_")' in CODE and 'path = f"SK_{name}"' in IMPORT
    made = (REPO / "tools/models/weapon_whips.py").read_text(encoding="utf-8")
    assert "from whip_model import BONES, HIGH, LENGTH, PIECE_CM, PIECES, TAIL, half_thick" in made
    with (REPO / "game/Data/ItemBases.csv").open(encoding="utf-8-sig", newline="") as lines:
        whips = {row["Name"] for row in csv.DictReader(lines) if row["WeaponType"] == "Whip"}
    assert len(whips) == 5 and all(f'"{name}"' in made for name in whips), whips


def test_every_blow_in_the_games_list_is_a_skill_of_the_whip():
    with (REPO / "game/Data/WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as lines:
        skills = {row["Name"] for row in csv.DictReader(lines)}
    named = re.findall(r'\{TEXT\("(\w+)"\), EMoment::(\w+), EDoes::(\w+)', CODE)
    assert len(named) == CODE.count("{TEXT(") > 20
    assert len({(skill, moment) for skill, moment, _ in named}) == len(named)
    for skill, _, _ in named:
        # THE BASIC ATTACK of a damage type is no row of its own there.
        assert skill in skills or skill in {f"{kind}_Whip_Basic" for kind in ("Demonic", "War", "Void", "Death")}, skill
