"""Unbroken's bonus grows while its holder stands and falls while they move. Issue #1171, the owner, 2026-12-23.

Two keys of a self buff say it, beside `MoreDamagePer` and `ScalingSource=Second`: `MostMoreDamage`, the most it reaches, and
`MovingLosesMoreDamage`, what a second of moving takes. What they do in play is the Unreal test
`Cataclysm.Skills.UnbrokenGrowsWhileItsHolderStandsAndFallsWhileTheyMove`.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402

GROWS = "Duration=10; MoreDamagePer=12.5; ScalingSource=Second"
WHOLE = f"{GROWS}; MostMoreDamage=50; MovingLosesMoreDamage=10; Requires=Stationary; Immune=Displacement"


def unbroken() -> dict[str, str]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8", newline="") as handle:
        found = [row for row in csv.DictReader(handle) if row["SkillName"] == "Unbroken"]
    assert len(found) == 1
    return found[0]


def test_the_row_states_the_figures_its_sentence_does():
    row = unbroken()
    assert row["ShapeParams"] == WHOLE
    said = re.fullmatch(
        r"Plant yourself for (\S+) seconds\. While you stand still you gain (\S+)% more damage every second, up to (\S+)%, "
        r"and cannot be staggered\. While you move, the bonus falls by (\S+)% every second\.", row["SkillDescription"])
    assert said, row["SkillDescription"]
    params = gen.parse_shape_params(row["ShapeParams"], row["Shape"], "Unbroken")
    assert said.groups() == tuple(params[key] for key in
                                  ("Duration", "MoreDamagePer", "MostMoreDamage", "MovingLosesMoreDamage"))
    # THE WHOLE BONUS IS REACHED WITH TIME LEFT TO USE IT, which is what the owner asked for: 4 of the 10 seconds.
    assert float(params["MostMoreDamage"]) / float(params["MoreDamagePer"]) == 4.0


@pytest.mark.parametrize("text", [
    f"{GROWS}; MostMoreDamage=50",
    f"{GROWS}; MovingLosesMoreDamage=10",
    f"{GROWS}; MostMoreDamage=0; MovingLosesMoreDamage=10",
    f"{GROWS}; MostMoreDamage=50; MovingLosesMoreDamage=0",
    "Duration=10; MostMoreDamage=50; MovingLosesMoreDamage=10",
    "Duration=10; MoreDamagePer=12.5; ScalingSource=Kill; MostMoreDamage=50; MovingLosesMoreDamage=10",
])
def test_a_key_without_its_partners_is_refused(text):
    with pytest.raises(gen.DataError, match="MostMoreDamage and MovingLosesMoreDamage are stated together"):
        gen.parse_shape_params(text, "SelfBuff", "here")


def test_the_control_without_either_key_is_accepted():
    """Blood Hunger's kind of row: it grows for as long as it lasts, whatever its holder does."""
    assert gen.parse_shape_params(GROWS, "SelfBuff", "here")["MoreDamagePer"] == "12.5"


@pytest.mark.parametrize("shape", sorted(set(gen.SHAPE_PARAMS) - {"SelfBuff"}))
def test_no_other_shape_may_state_them(shape):
    with pytest.raises(gen.DataError, match="has no parameter 'MostMoreDamage'"):
        gen.parse_shape_params("Radius=3; MostMoreDamage=50", shape, "here")
