"""Touch Off's bursts are its hits, and its price stays where it was. Ruled 2026-12-19 by the coordinating session.

Touch Off's sentence: "Touch off every burning enemy within 8 meters at once. Each one's fire is consumed for a burst of
damage in a 3 meter radius around them, and those bursts set alight anything they catch." Since 2026-12-19 the game
reads it literally (`UCataclysmSkillTemplate::BurstsAreItsHits`): the 8 m area chooses which burning enemies are touched
off and strikes nothing; each burst is the skill's hit at its own figure; an enemy takes one burst a use unless the skill
can shotgun. The Unreal tests under `Cataclysm.TouchOffBursts.` check the play; these check the data and the price.

THE PRICE DOES NOT MOVE, a judgement labelled in `docs/DECISIONS.md`: the cost method's value of one use is 150 x
`area_factor(8 m, 360)` = 375, and the bursts are priced at the 8 m area's population, because with one burst an enemy a
use they reach each enemy in and around it at most once. So the row's 19 mana and 1.9 s stand.
"""

from __future__ import annotations

import csv
import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import skill_costs as sc  # noqa: E402

WEAPON_SKILLS_CSV = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"
TEMPLATE_CPP = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmSkillTemplate.cpp"


def _rows() -> list[dict[str, str]]:
    with WEAPON_SKILLS_CSV.open(encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


def _touch_off() -> dict[str, str]:
    (row,) = [r for r in _rows() if r["Name"] == "Demonic_Sword_Special"]
    return row


def test_touch_off_states_its_area_and_its_bursts():
    row = _touch_off()
    params = sc.shape_params(row["ShapeParams"])
    assert row["SkillName"] == "Touch Off"
    assert sc.number(params, "Radius") == 8.0
    assert sc.number(params, "Angle") == 360.0
    assert sc.number(params, "ConsumeBurn") == 1.0
    assert sc.number(params, "ConsumeRadius") == 3.0
    assert sc.number(params, "Burn") == 1.0, "the bursts set alight through the skill's own burn rider"
    assert params.get("Requires") == "Burning"


def test_touch_off_alone_states_both_keys_that_make_its_bursts_its_hits():
    """`BurstsAreItsHits` is `ConsumeBurn` with a `ConsumeRadius` of the skill's own. A second row stating both would
    change from striking its area to striking bursts with no sentence saying so."""
    both = [r["SkillName"] for r in _rows()
            if "ConsumeBurn" in sc.shape_params(r["ShapeParams"]) and "ConsumeRadius" in sc.shape_params(r["ShapeParams"])]
    assert both == ["Touch Off"]


def test_the_game_reads_the_two_keys_for_the_bursts():
    text = TEMPLATE_CPP.read_text(encoding="utf-8")
    start = text.index("bool UCataclysmSkillTemplate::BurstsAreItsHits() const")
    body = text[start:text.index("}", start)]
    assert "Params.bConsumeBurn && Params.ConsumeRadiusCm > 0.0f" in body


def test_touch_off_is_still_worth_375_and_costs_what_its_row_states():
    row = _touch_off()
    price = sc.price(row["SkillName"], row["Slot"], row["Shape"], float(row["DamagePercent"]), row["ShapeParams"],
                     sc.slot_damage_percents())
    assert float(row["DamagePercent"]) == -1.0, "it states no figure and takes the Special slot's 150%"
    assert price.value == 375.0
    assert (price.mana, price.cooldown) == (19, 1.9)
    assert (float(row["ManaCost"]), float(row["Cooldown"])) == (19.0, 1.9)
