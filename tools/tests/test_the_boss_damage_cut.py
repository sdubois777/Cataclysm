"""The Boss rung's damage cut: a floor's own Boss gets the re-fit of 2026-12-30's health and keeps its blows.

WHY THIS EXISTS. On 2026-12-30 tiers 3 to 8 were re-fitted from the owner's play: ordinary enemies hit 2.0 times as hard at
tier 3 and 2.8 times from tier 4 (`test_tiers_scaled_from_tier_2.py`). A floor's own Boss was not too soft: in the logs one
of its critical blows took 35% of the owner's pool at tier 3 and killed from full at tier 4. So its damage is multiplied by
0.50 at tier 3 and 0.36 from tier 4, which takes the re-fit back. Not in a Cataclysm boss dungeon, where the bosses of every
arena but the last stand at the Boss rung and the arena's own multiple sizes their blows. `docs/DECISIONS.md`, 2026-12-30.

The cut is written twice, `UCataclysmEnemyScore::BossDamageCutByTier` in the game and `enemy_stats.BOSS_DAMAGE_CUT_BY_TIER`
in the simulation. Continuous integration compiles no C++, so this holds the two equal and reads where the game applies it.
"""

from __future__ import annotations

import pathlib
import re

import pytest

from cataclysm_sim import enemy_stats

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"

RULED = (1.00, 1.00, 0.50, 0.36, 0.36, 0.36, 0.36, 0.36)
#: An Outpost's damage scale at tiers 3 to 8 before the re-fit, which a floor's own Boss still strikes at.
OUTPOST_BEFORE = (0.1121, 0.0949, 0.0847, 0.0753, 0.0837, 0.0937)


def _code(name: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", (SOURCE / name).read_text(encoding="utf-8"), flags=re.S)
    return "\n".join(line.split("//", 1)[0] for line in text.splitlines())


def test_the_games_cut_is_the_simulations():
    match = re.search(r"static constexpr double BossDamageCutByTier\[8\] = \{([^}]*)\};", _code("CataclysmEnemyScore.h"))
    assert match, "BossDamageCutByTier[8] is not declared"
    assert tuple(float(value) for value in match.group(1).split(",")) == RULED
    assert enemy_stats.BOSS_DAMAGE_CUT_BY_TIER == RULED


def test_the_game_reads_it_for_the_boss_rung_alone_and_not_in_a_cataclysm_boss_dungeon():
    match = re.search(r"static constexpr int32 BossRarityStep = (\d+);", _code("CataclysmEnemyScore.h"))
    assert match and int(match.group(1)) == enemy_stats.rarity_step("Boss")
    code = _code("CataclysmEnemyScore.cpp")
    start = code.index("double UCataclysmEnemyScore::BossDamageCut(")
    body = code[start:code.index("\n}", start)]
    assert "if (RarityStep != BossRarityStep || DungeonType == ECataclysmDungeonType::Cataclysm)" in body
    assert "BossDamageCutByTier[Held - LowestDifficultyTier]" in body


def test_the_game_multiplies_damage_alone_by_it_where_it_builds_a_creature():
    code = _code("CataclysmEnemyStrength.cpp")
    start = code.index("bool UCataclysmEnemyStrength::StartingFiguresFor(")
    body = code[start:code.index("return true;", start)]
    damage = body[body.index("Out.AttackDamage ="):]
    damage = damage[:damage.index(";")]
    assert "UCataclysmEnemyScore::BossDamageCut(Floor.DifficultyTier, RarityStep, Floor.Type)" in damage
    assert "::BossDamageCut" not in body.replace(damage, "")


@pytest.mark.parametrize("tier", range(3, 9))
def test_a_floors_boss_strikes_as_it_did_before_the_refit(tier):
    """To 1.5%: 0.36 is 1 / 2.8 rounded."""
    built = enemy_stats.strength_on_floor("Boss", tier, total_floors=25, kind="Brute")
    uncut = enemy_stats.stats_for("Boss", enemy_stats.strength_score("Boss", tier, total_floors=25), "Brute", tier=tier)
    assert built.damage_per_hit == pytest.approx(uncut.damage_per_hit * OUTPOST_BEFORE[tier - 3], rel=0.015)


def test_every_other_creature_and_every_arena_is_left_alone():
    for tier in range(1, 9):
        for rarity in enemy_stats.RARITY_ORDER:
            for kind in ("Basic", "Quest", "Fallen City", "Cataclysm"):
                expected = RULED[tier - 1] if rarity == "Boss" and kind != "Cataclysm" else 1.0
                assert enemy_stats.boss_damage_cut(rarity, tier, kind) == expected, (rarity, tier, kind)
    # AND THE BUILT CREATURE READS THE DUNGEON'S KIND: a Boss of a Cataclysm boss dungeon strikes at the whole scale.
    arena = enemy_stats.strength_on_floor("Boss", 4, "Cataclysm", total_floors=125)
    uncut = enemy_stats.stats_for("Boss", enemy_stats.strength_score("Boss", 4, "Cataclysm", "None", 125), tier=4)
    assert arena.damage_per_hit == pytest.approx(uncut.damage_per_hit * enemy_stats.damage_scale(4))
