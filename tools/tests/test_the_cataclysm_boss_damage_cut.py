"""The Cataclysm Boss rung's damage cut: x0.82 at tier 2, rising to 1.00 at tier 8, in the game and the simulation.

WHY THIS EXISTS. On 2026-12-12 the Death boss and the Warlord each killed the owner's tier 2 character from full health.
The project owner chose "No cap, readable attacks": big attacks stay able to kill from full, every one is clearly warned,
and the Cataclysm boss's plain hit is cut by x0.82 at tier 2. The coordinating session ruled the straight line from 0.82
at tier 2 to 1.00 at tier 8, labelled a prototype figure. `docs/DECISIONS.md`, 2026-12-12, has the measurement.

The cut is written twice, `UCataclysmEnemyScore::CataclysmBossDamageCutByTier` in the game and
`enemy_stats.CATACLYSM_BOSS_DAMAGE_CUT_BY_TIER` in the simulation. Continuous integration compiles no C++, so this holds
the two equal and checks each applies it where it builds a creature, to the Cataclysm Boss rung alone. The figures
below are written out, not read from the constant under test.
"""

from __future__ import annotations

import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
HEADER = SOURCE / "Dungeon" / "CataclysmEnemyScore.h"
SCORE_CPP = SOURCE / "Dungeon" / "CataclysmEnemyScore.cpp"
STRENGTH = SOURCE / "Dungeon" / "CataclysmEnemyStrength.cpp"

sys.path.insert(0, str(REPO_ROOT / "sim"))
from cataclysm_sim import enemy_stats  # noqa: E402

RULED = (1.00, 0.82, 0.85, 0.88, 0.91, 0.94, 0.97, 1.00)


def _code(path: pathlib.Path) -> str:
    text = re.sub(r"/\*.*?\*/", "", path.read_text(encoding="utf-8"), flags=re.S)
    return "\n".join(line.split("//", 1)[0] for line in text.splitlines())


def _table() -> tuple[float, ...]:
    match = re.search(r"static constexpr double CataclysmBossDamageCutByTier\[8\] = \{([^}]*)\};", _code(HEADER))
    assert match, f"CataclysmBossDamageCutByTier[8] is not declared in {HEADER.name}"
    return tuple(float(value) for value in match.group(1).split(","))


def test_the_simulations_cut_is_the_ruling():
    assert enemy_stats.CATACLYSM_BOSS_DAMAGE_CUT_BY_TIER == RULED


def test_the_games_cut_is_the_simulations():
    assert _table() == RULED


def test_the_cut_is_a_straight_line_from_tier_two_to_tier_eight_and_none_at_tier_one():
    assert RULED[0] == 1.00
    steps = {round(b - a, 6) for a, b in zip(RULED[1:], RULED[2:], strict=False)}
    assert steps == {0.03}


def test_the_games_step_is_the_cataclysm_boss_rung():
    match = re.search(r"static constexpr int32 CataclysmBossRarityStep = (\d+);", _code(HEADER))
    assert match and int(match.group(1)) == 5
    assert enemy_stats.rarity_step("Cataclysm Boss") == 5
    # The rung the game places the run-winning boss on (`ACataclysmDungeonGameMode::CataclysmBossRung`) is the step
    # the cut reads, so the boss the owner fought is the boss that is cut.
    mode = _code(SOURCE / "Dungeon" / "CataclysmDungeonGameMode.h")
    placed = re.search(r"static constexpr int32 CataclysmBossRung = (\d+);", mode)
    assert placed and int(placed.group(1)) == 5


def test_the_game_reads_the_cut_for_that_rung_alone():
    code = _code(SCORE_CPP)
    start = code.index("double UCataclysmEnemyScore::CataclysmBossDamageCut(")
    body = code[start:code.index("\n}", start)]
    assert "if (RarityStep != CataclysmBossRarityStep)" in body
    assert "return 1.0;" in body
    assert "CataclysmBossDamageCutByTier[Held - LowestDifficultyTier]" in body


def test_the_game_multiplies_damage_alone_by_the_cut_where_it_builds_a_creature():
    code = _code(STRENGTH)
    start = code.index("bool UCataclysmEnemyStrength::StartingFiguresFor(")
    body = code[start:code.index("return true;", start)]
    damage = body[body.index("Out.AttackDamage ="):body.index(";", body.index("Out.AttackDamage ="))]
    health = body[body.index("Out.Health ="):body.index(";", body.index("Out.Health ="))]
    armour = body[body.index("Out.Armour ="):body.index(";", body.index("Out.Armour ="))]
    assert "UCataclysmEnemyScore::CataclysmBossDamageCut(Floor.DifficultyTier, RarityStep)" in damage
    assert "CataclysmBossDamageCut" not in health + armour


def test_a_cataclysm_boss_on_the_pillar_hits_082_as_hard_at_tier_two_and_as_before_at_one_and_eight():
    def hit(rarity: str, tier: int) -> float:
        return enemy_stats.strength_on_floor(rarity, tier, "Cataclysm", total_floors=125, kind="Gatekeeper",
                                             ring="Pillar").damage_per_hit

    def uncut(rarity: str, tier: int) -> float:
        built = enemy_stats.stats_for(rarity, enemy_stats.strength_score(rarity, tier, "Cataclysm", "None", 125),
                                      "Gatekeeper", tier=tier)
        return built.damage_per_hit * enemy_stats.damage_scale(tier, "Pillar")

    assert abs(hit("Cataclysm Boss", 2) / uncut("Cataclysm Boss", 2) - 0.82) < 1e-9
    assert abs(hit("Cataclysm Boss", 5) / uncut("Cataclysm Boss", 5) - 0.91) < 1e-9
    for tier in (1, 8):
        assert abs(hit("Cataclysm Boss", tier) / uncut("Cataclysm Boss", tier) - 1.0) < 1e-9
    # NOT CUT BY THIS RULE: every other rung. A Herald's damage at tier 1 is halved by the Herald and Legendary cut of
    # 2026-12-16 (`test_the_herald_and_legendary_cut.py`), which is divided out here so this rule alone is read.
    for rarity in ("Common", "Herald", "Boss"):
        for tier in range(1, 9):
            other = enemy_stats.herald_and_legendary_cut(rarity, tier)
            assert abs(hit(rarity, tier) / (uncut(rarity, tier) * other) - 1.0) < 1e-9, (rarity, tier)


def test_the_cut_brings_the_measured_plain_hit_to_about_half():
    # The owner's tier 2 character: 3,067 health and 97 energy shield; three Warlord blows of 3,698 under a 15% Weaken
    # (3,143 sent) each landed 1,083, so about 34.5% of a blow reached it. The Death boss's plain hit sent 5,597.
    landing = 1083 / 3143
    before = 5597 * landing / 3164
    assert round(before, 2) == 0.61
    assert round(before * 0.82, 2) == 0.50
