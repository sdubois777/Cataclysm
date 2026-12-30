"""The Herald and Legendary cut: at tiers 1 and 2 a Legendary or Herald enemy has half its health and deals half its
damage.

TIER 2 SINCE 2026-12-19. The coordinating session ruled the cut stays a half at tier 2 when tier 2's damage scale was
fitted (`docs/DECISIONS.md`, 2026-12-19); it was nothing at tier 2 until then.

WHY THIS EXISTS. The simulation's pack fight, given the floor sequence the owner's logs show, found a Herald group the
cause of about nine deaths in ten at tier 1, and the owner had found tier 1 too hard for a fresh character. On 2026-12-16
the project owner chose "Halve Herald/Legendary (Recommended)" from four options: at tier 1 only, a Legendary or Herald
enemy's health (and the energy shield that is a share of it) and its damage are halved. Spawn weights, drops, experience,
armour and body size are not moved. `docs/DECISIONS.md`, 2026-12-16.

WHERE THE GAME APPLIES IT. Not where it builds a creature's starting figures (`StartingFiguresFor`), unlike the Cataclysm
Boss damage cut, but where the creature applies its rung's ratio over Common (`ACataclysmEnemyCharacter::RarityScaling`),
so a creature raised to Legendary or Herald after it was built is halved like any other. The coordinating session ruled
that on 2026-12-16 for the owner's rule that players should not have to find exceptions by testing. Only a creature on
the monsters' team takes the cut, so a Psyker's thrall, which takes its commander's team, takes none (2026-12-17).

The cut is written twice, `UCataclysmEnemyScore::HeraldAndLegendaryCutByTier` in the game and
`enemy_stats.HERALD_AND_LEGENDARY_CUT_BY_TIER` in the simulation. Continuous integration compiles no C++, so this holds
the two equal and reads where the game applies it. The figures below are written out, not read from the constant under
test. The Unreal tests in `Cataclysm.EnemyStrength.` spawn the creatures.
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
ENEMY = SOURCE / "Character" / "CataclysmEnemyCharacter.cpp"

sys.path.insert(0, str(REPO_ROOT / "sim"))
from cataclysm_sim import enemy_stats  # noqa: E402

#: HALF AT EVERY TIER SINCE 2026-12-21, when tiers 3 to 8 were scaled from tier 2 and the coordinating session ruled the
#: half held through tier 8; (0.50, 0.50, 1.00, 1.00, 1.00, 1.00, 1.00, 1.00) until then.
RULED = (0.50, 0.50, 0.50, 0.50, 0.50, 0.50, 0.50, 0.50)
#: The tiers the cut halves at, written out.
HALVED_TIERS = (1, 2, 3, 4, 5, 6, 7, 8)


def _code(path: pathlib.Path) -> str:
    text = re.sub(r"/\*.*?\*/", "", path.read_text(encoding="utf-8"), flags=re.S)
    return "\n".join(line.split("//", 1)[0] for line in text.splitlines())


def _body(code: str, signature: str) -> str:
    start = code.index(signature)
    return code[start:code.index("\n}", start)]


def _table() -> tuple[float, ...]:
    match = re.search(r"static constexpr double HeraldAndLegendaryCutByTier\[8\] = \{([^}]*)\};", _code(HEADER))
    assert match, f"HeraldAndLegendaryCutByTier[8] is not declared in {HEADER.name}"
    return tuple(float(value) for value in match.group(1).split(","))


def test_the_simulations_cut_is_the_ruling():
    assert enemy_stats.HERALD_AND_LEGENDARY_CUT_BY_TIER == RULED


def test_the_games_cut_is_the_simulations():
    assert _table() == RULED


def test_the_cut_reads_the_legendary_and_herald_rungs_in_both():
    code = _code(HEADER)
    lowest = re.search(r"static constexpr int32 HeraldAndLegendaryCutLowestStep = (\d+);", code)
    highest = re.search(r"static constexpr int32 HeraldAndLegendaryCutHighestStep = (\d+);", code)
    assert lowest and highest
    assert (int(lowest.group(1)), int(highest.group(1))) == (2, 3)
    assert [enemy_stats.rarity_step(rarity) for rarity in enemy_stats.HERALD_AND_LEGENDARY_CUT_RARITIES] == [2, 3]


def test_the_game_reads_the_table_for_those_rungs_alone():
    body = _body(_code(SCORE_CPP), "double UCataclysmEnemyScore::HeraldAndLegendaryCut(")
    assert ("if (RarityStep < HeraldAndLegendaryCutLowestStep || RarityStep > HeraldAndLegendaryCutHighestStep)"
            in body)
    assert "return 1.0;" in body
    assert "HeraldAndLegendaryCutByTier[Held - LowestDifficultyTier]" in body


def test_the_creature_cuts_health_and_damage_but_not_armour_and_only_on_the_monsters_team():
    body = _body(_code(ENEMY), "void ACataclysmEnemyCharacter::RarityScaling(")
    assert "UCataclysmEnemyRarity::ScalingFromCommon(" in body
    assert ("UCataclysmEnemyScore::HeraldAndLegendaryCut(ACataclysmGameMode::DifficultyTierIn(this), RarityStep)"
            in body)
    assert "OutHealth *= Cut;" in body
    assert "OutDamage *= Cut;" in body
    assert "OutArmour" not in body[body.index("HeraldAndLegendaryCut("):]
    # A creature off the monsters' team returns before the cut is read. Not "on the players' team": a thrall of a
    # commander with no team has none, and was halved when the condition read the players' team (2026-12-17).
    assert "ECataclysmTeam::Players" not in body
    condition = "GetGenericTeamId() != UCataclysmTeams::IdFor(ECataclysmTeam::Monsters)"
    assert body.count(condition) == 1
    monsters = body.index(condition)
    assert monsters < body.index("HeraldAndLegendaryCut(")
    assert "return;" in body[monsters:body.index("HeraldAndLegendaryCut(")]


def test_every_writer_of_a_creatures_rung_figures_asks_the_one_helper():
    code = _code(ENEMY)
    helper = _body(code, "void ACataclysmEnemyCharacter::RarityScaling(")
    # THE RATIO IS READ IN ONE PLACE: anywhere else in the creature would apply the rung without the cut.
    assert code.count("ScalingFromCommon(") == 1
    assert "ScalingFromCommon(" in helper
    for writer in ("void ACataclysmEnemyCharacter::ApplyStartingAttributes(",
                   "void ACataclysmEnemyCharacter::RewriteAttackDamage(",
                   "float ACataclysmEnemyCharacter::OwnAttackDamage("):
        assert "RarityScaling(HealthScale, DamageScale, ArmourScale);" in _body(code, writer), writer


def test_the_starting_figures_do_not_take_the_cut_so_it_is_applied_once():
    assert "HeraldAndLegendaryCut" not in _code(STRENGTH)


def test_a_herald_or_legendary_has_half_its_health_shield_and_damage_and_the_same_armour():
    def built(rarity: str, tier: int):
        return enemy_stats.strength_on_floor(rarity, tier, "Basic", total_floors=12, floor=6, kind="Succubus",
                                             ring="Outpost")

    def uncut(rarity: str, tier: int):
        whole = enemy_stats.stats_for(rarity, enemy_stats.strength_score(rarity, tier, "Basic", "None", 12, 6),
                                      "Succubus", tier=tier)
        # THE TIER'S HEALTH SCALE (2026-12-21) is not the cut, so it is taken into the uncut creature.
        lives = enemy_stats.health_scale(tier)
        # AND THE BOSS RUNG'S OWN CUT (2026-12-30) is not this one either.
        boss = enemy_stats.boss_damage_cut(rarity, tier, "Basic")
        return (whole.health * lives, whole.energy_shield * lives,
                whole.damage_per_hit * enemy_stats.damage_scale(tier, "Outpost") * boss, whole.armor)

    for tier in HALVED_TIERS:
        for rarity in ("Legendary", "Herald"):
            here = built(rarity, tier)
            health, shield, damage, armour = uncut(rarity, tier)
            assert shield > 0.0, "the Succubus carries an energy shield, so the shield's half is checked"
            assert abs(here.health / health - 0.5) < 1e-9, (rarity, tier)
            assert abs(here.energy_shield / shield - 0.5) < 1e-9, (rarity, tier)
            assert abs(here.damage_per_hit / damage - 0.5) < 1e-9, (rarity, tier)
            assert abs(here.armor / armour - 1.0) < 1e-9, (rarity, tier)
    for rarity in ("Common", "Elite", "Legendary", "Herald", "Boss"):
        for tier in range(1, 9):
            if tier in HALVED_TIERS and rarity in ("Legendary", "Herald"):
                continue
            here = built(rarity, tier)
            health, shield, damage, _ = uncut(rarity, tier)
            assert abs(here.health / health - 1.0) < 1e-9, (rarity, tier)
            assert abs(here.damage_per_hit / damage - 1.0) < 1e-9, (rarity, tier)
