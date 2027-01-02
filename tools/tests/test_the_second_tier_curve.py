"""Tier 2's enemies are fitted so the character that just beat tier 1's Cataclysm boss is not wrecked by tier 2.

WHY THIS EXISTS. The project owner, 2026-12-19: "The goal is that a player knows that they're ready for the next tier if
they're able to clear the cataclysm boss on the previous tier. So clearing the cataclysm boss and moving to the next tier
shouldn't result in them getting wrecked every dungeon." In the simulation the character that just beats tier 1's arena
boss lost all 127 of tier 2's opening dungeons at the old figures, on their first floor. The coordinating session ruled
the fix on 2026-12-19 (`docs/DECISIONS.md`): tier 2's damage scale is its own figure, 0.0208 rather than the line's 0.314;
the Herald and Legendary cut stays a half at tier 2; tier 2's health factor stays 1.16; tier 2's arena boss
holds 4.44 times its rung's health and strikes for 0.05 of its damage since 2026-12-30, from the owner's play (1.89 times
the health until then; of the damage 0.0699 until the end-of-tier boss rule later on 2026-12-19, 0.0946 until 2026-12-20,
when the same plain hit was kept on the Pillar's new scale, and 0.00807 until 2026-12-30).
Later the same day tier 2 rose by ring as tier 1 does, on a base of 0.0157 (see the ring checks below), and on
2026-12-20 the owner chose 11.7 times that: "Flat 11.7x now".
Tiers 3 to 8 were fitted and not adopted; they were scaled from tier 2 on 2026-12-21
(`tools/tests/test_tiers_scaled_from_tier_2.py`).

THE CHARACTER IS THE OWNER'S OWN, SINCE 2026-12-20: the one that cleared tier 1 on a fresh start. The project owner,
2026-12-20, keeping tier 2's damage at 11.7 times: "Keep 11.7x, the simulation should be using the character I cleared
t1 with on the fresh start since that's a reasonable gear and level for the average player." Its figures are the
packaged game's log of that win, `Cataclysm-backup-2026.12.19-22.21.19.log`, Dungeon 78 ("+25.219 empire upgrade
points"): level 18; 820 maximum health; an energy shield of about 244, AN ESTIMATE, because the log never prints its
maximum (two later hits at level 18 broke it after 243.7 and 244); and 684 damage a second, the boss's 76,588 health
over the 111.9 seconds from its first health line to its death, minion damage included. Built as the coordinating
session's owner fit builds a character: health and shield over the class's level 18 health of 470 gives x2.2638, and
x17.1257 damage removes 684 a second from tier 1's Cataclysm boss in this model. ITS DEFENCES ARE THE CLASS'S OWN: the
pack fight takes a health and a damage multiplier only, where the owner fit also took tier 2 dropped gear's defences.
Until 2026-12-20 the character was the fit's gate, level 18 with x1.44 health and x6.03 damage, from tier 1's dropped
gear; at 11.7 times it lost 63 of these 90 floors. `docs/DECISIONS.md`, 2026-12-20.

A TRAP FOR ANYONE MEASURING THIS OUTSIDE PYTEST: the root `conftest.py` holds the simulation's built Cataclysm list to
Demonic and Death under pytest, which changes which dungeons a campaign rolls. A script that imports this file and walks
the floors without that hold measures different dungeons: on 2026-12-20 it said 81 and 9 lost where pytest says 63 and 2.
Apply `conftest.pytest_configure` first, or run it through pytest.

THE GUARD IS ONE FLOOR, NOT WHOLE DUNGEONS. The fit's measure, deaths per whole dungeon, walked 127 dungeons in minutes
of parallel work. Here the character walks the first floor of each of tier 2's 90 opening dungeons on seeds 0 and 1 from
full health, under the pack fight's corrected rules, in about six seconds. The cliff the owner reported is the step onto
a new tier, which is a first floor; a deeper floor's danger is the fit's business.
"""

from __future__ import annotations

import pathlib
import re
import statistics

import pytest

import test_the_starting_character_survives_a_pack as pack
from cataclysm_sim import enemy_stats

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SCORE_HEADER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmEnemyScore.h"
SCORE_SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmEnemyScore.cpp"

#: The ruled figures, written out so a moved constant fails here. Tier 2's damage scale by ring: a flat 0.0208 until
#: tier 2 began to rise by ring later on 2026-12-19, with tier 1's ratios (2, 2.4 and 1.4) on a base of 0.0157; 11.7 times
#: those since 2026-12-20, the owner's "Flat 11.7x now".
SECOND_TIER_DAMAGE_SCALE_BY_RING = {"Outpost": 0.1842, "Bulwark": 0.368, "Sanctuary": 0.442, "Pillar": 0.258}
#: The game's constant for each ring.
SECOND_TIER_CONSTANT = {"Outpost": "DamageScaleAtSecondTierOnAnOutpost", "Bulwark": "DamageScaleAtSecondTierOnABulwark",
                        "Sanctuary": "DamageScaleAtSecondTierOnASanctuary", "Pillar": "DamageScaleAtSecondTierOnThePillar"}
SECOND_TIER_HEALTH_FACTOR = 1.16
#: What tier 2's damage scale was, the line's point: 0.20 + 0.80 / 7.
OLD_SECOND_TIER_DAMAGE_SCALE = 0.20 + 0.80 / 7

#: The gate character (see the module's docstring).
GATE_LEVEL = 18
GATE_GEAR = (2.2638, 17.1257)
#: Tier 2's opening dungeons: the first five ordinary clears of every policy's tier 2 campaign on these seeds.
SEEDS = range(2)
OPENING_CLEARS = 5


def _code(path: pathlib.Path) -> str:
    text = re.sub(r"/\*.*?\*/", "", path.read_text(encoding="utf-8"), flags=re.S)
    return "\n".join(line.split("//", 1)[0] for line in text.splitlines())


def test_tier_twos_damage_scale_is_its_own_figure_on_each_ring_in_the_simulation_and_the_game():
    assert enemy_stats.DAMAGE_SCALE_AT_SECOND_TIER_BY_RING == SECOND_TIER_DAMAGE_SCALE_BY_RING
    assert enemy_stats.damage_scale(2) == SECOND_TIER_DAMAGE_SCALE_BY_RING["Outpost"]
    header = _code(SCORE_HEADER)
    for ring, figure in SECOND_TIER_DAMAGE_SCALE_BY_RING.items():
        assert enemy_stats.damage_scale(2, ring) == figure, ring
        declared = re.search(r"static constexpr double " + SECOND_TIER_CONSTANT[ring] + r" = ([\d.]+);", header)
        assert declared, f"{SECOND_TIER_CONSTANT[ring]} is not declared in {SCORE_HEADER.name}"
        assert float(declared.group(1)) == figure, ring
    code = _code(SCORE_SOURCE)
    start = code.index("double UCataclysmEnemyScore::DamageScale(")
    body = code[start:code.index("\n}", start)]
    assert "if (Held == LowestDifficultyTier + 1)" in body and "return SecondTierDamageScaleOn(Ring);" in body, (
        "the game's DamageScale no longer returns tier 2's own figure on the ring at tier 2")
    start = code.index("double UCataclysmEnemyScore::SecondTierDamageScaleOn(")
    body = code[start:code.index("\n}", start)]
    for ring, constant in SECOND_TIER_CONSTANT.items():
        assert f"case ECataclysmCityTier::{ring}: return {constant};" in body, ring


def test_tier_two_rises_by_ring_on_tier_ones_ratios():
    """The owner, 2026-12-19, after tier 2's Cataclysm boss was raised: "same with normal mobs". Tier 2 takes tier 1's
    ratios to an Outpost, each rounded to three significant figures. Tiers 3 to 8 stayed the same on every ring until
    2026-12-21, when they were scaled from tier 2 and took tier 1's ratios too
    (`tools/tests/test_tiers_scaled_from_tier_2.py`)."""
    first = enemy_stats.DAMAGE_SCALE_AT_FIRST_TIER_BY_RING
    second = SECOND_TIER_DAMAGE_SCALE_BY_RING
    for ring in ("Bulwark", "Sanctuary", "Pillar"):
        assert second[ring] / second["Outpost"] == pytest.approx(first[ring] / first["Outpost"], abs=0.005), ring
        assert second[ring] > second["Outpost"], ring
    for tier in range(3, 9):
        assert enemy_stats.damage_scale(tier, "Sanctuary") > enemy_stats.damage_scale(tier, "Outpost"), tier


def test_tier_twos_health_factor_and_cut_are_the_ruling():
    """The game's copies are held equal by `test_enemy_rebalance_port.py` and `test_the_herald_and_legendary_cut.py`."""
    assert enemy_stats.HEALTH_FACTOR_BY_TIER[1] == SECOND_TIER_HEALTH_FACTOR
    assert enemy_stats.HERALD_AND_LEGENDARY_CUT_BY_TIER[1] == 0.5


def _opening_dungeons():
    model = pack.experience_model()
    banked = sum(model["whole_level_cost"](level) for level in range(2, GATE_LEVEL + 1))
    seen, opening = {}, []
    for clear in pack.campaign_clears(model, SEEDS, tier=2, banked_at_start=float(banked)):
        key = (clear.policy, clear.seed)
        seen[key] = seen.get(key, 0) + 1
        if seen[key] <= OPENING_CLEARS and not clear.is_rift:
            opening.append(clear)
    return model, opening


def _first_floor(clear, model, tables, scale):
    """Walk floor 1 of `clear` from full health at tier 2, as `pack.walk` walks a floor: stretches drawn and fought
    until the floor's kill share is met, health carried between them. Returns (won, the lowest share of health)."""
    constants, lines, slots, weapon = tables
    carry, killed, index, lowest = None, 0, 0, 1.0
    while killed < pack.KILL_SHARE * model["POPULATION"]:
        key = f"{clear.pack_key}/1" if index == 0 else f"{clear.pack_key}/1/{index}"
        stretch = pack.draw_stretch(key, clear.source or "Demonic", size=0, floors=clear.floors, floor=1,
                                    dungeon_type=clear.dungeon_type, subtype=clear.subtype,
                                    modifier_score=clear.modifier_score, ring=clear.ring, first_tier_scale=scale,
                                    rules=pack.CORRECTED_MODEL, tier=2)
        result = pack.fight(constants["starting_class"], level=GATE_LEVEL, lines=lines, constants=constants,
                            slots=slots, weapon=weapon, fight_model=pack.CORRECTED_MODEL, pack=stretch,
                            gear=GATE_GEAR, carry=carry, tier=2)
        lowest = min(lowest, result["lowest"])
        if result["won"] is not True:
            return False, lowest
        carry = dict(result["carry"], rest=pack.STRETCH_GAP_SECONDS)
        killed += len(stretch)
        index += 1
    return True, lowest


@pytest.fixture(scope="module")
def first_floors():
    constants = pack.read_constants()
    tables = (constants, pack.read_class_lines(), pack.read_slots(), pack.read_weapon(constants))
    model, opening = _opening_dungeons()
    return model, opening, tables


def test_the_tier_one_boss_beater_wins_the_first_floor_of_every_tier_two_opening_dungeon(first_floors):
    """MEASURED 2026-12-20 at 11.7 times tier 2's damage, with the owner's character: 90 floors, 2 lost, the lowest
    health on a won floor a median 76.7% of the pool. The owner's rule of 2026-12-19 is "not wrecked every dungeon", and
    the coordinating session ruled that 2 of 90 meets it. At most 2, and a median of at least 70%. Until 2026-12-20, with
    the fit's gate character at tier 2's earlier figures: none lost, a median of 82%. SINCE 2026-12-30 THEY ARE 83
    FLOORS, none lost and a median of 95.3%: every Surge brings a Quest dungeon now, so fewer Rifts stand among the first five
    clears of a campaign and other dungeons do; the median had already risen with Pyroclasm on 2026-12-22 (the control below).
    SINCE 2027-01-01, WITH SHORT DUNGEONS, THEY ARE 66: none lost and a median of 95.1%."""
    model, opening, tables = first_floors
    assert len(opening) == 66, f"{len(opening)} opening dungeons on seeds 0 and 1, not the 66 measured"
    walked = [_first_floor(clear, model, tables, None) for clear in opening]
    lost = sum(1 for won, _ in walked if not won)
    median_lowest = statistics.median(low for won, low in walked if won)
    assert lost <= 2, f"the tier 1 boss-beater lost {lost} of tier 2's {len(opening)} first floors, not at most 2"
    assert median_lowest >= 0.70, f"the median lowest health on a tier 2 first floor is {median_lowest:.0%}"


def test_the_old_tier_two_figures_lose_those_floors(first_floors, monkeypatch):
    """THE CONTROL: the same walk at tier 2's figures before 2026-12-19 -- the line's damage scale and no Herald and
    Legendary cut; the health factor was 1.16 then as now -- loses 51 of them with the owner's character (measured
    2026-12-20; the fit's gate character lost all 90), and 39 since 2026-12-22, when Pyroclasm, that character's Ultimate,
    went from about 700% to 1,350% in all, and 33 of the 66 since 2027-01-01. At least 30, far above the 2 the test above allows. Without it,
    the test above could pass because the walk had stopped reaching the tier's figures at all."""
    model, opening, tables = first_floors
    monkeypatch.setattr(enemy_stats, "HERALD_AND_LEGENDARY_CUT_BY_TIER",
                        (0.5, 1.0) + enemy_stats.HERALD_AND_LEGENDARY_CUT_BY_TIER[2:])
    walked = [_first_floor(clear, model, tables, OLD_SECOND_TIER_DAMAGE_SCALE) for clear in opening]
    lost = sum(1 for won, _ in walked if not won)
    assert lost >= 30, f"the old tier 2 figures lost only {lost} of {len(opening)} first floors, not at least 30"
