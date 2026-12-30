"""Tiers 3 to 8 are scaled from tier 2, and since 2026-12-30 re-fitted from the owner's play of tiers 3 and 4.

WHY THIS EXISTS. The project owner, 2026-12-21, after playing tier 2 on the packaged game: "the t2 difficulty felt
good. Probably good to scale it through the rest of the tiers". And on 2026-12-27, after playing tiers 3 and 4:
"Definitely need to fix the difficulty in tiers 3+. It feels like i'm just breezing through 3 and 4. Same with the
bosses". `docs/DECISIONS.md`, both dates.

THE TWO STEPS OF EACH FIGURE:

- THE SCALING OF 2026-12-21. The owner's character grew 1.47 times in health and about 1.35 times in damage a blow from
  tier 1's boss to tier 2's middle floors; that growth is carried to every later tier, and against it each tier's enemies
  hit 5% harder and have 10% more health than the tier before's: hit x1.5435 and health x1.485 a tier.
- THE RE-FIT OF 2026-12-30. The logs show the carried growth was far too small (armour and resistance were not in it):
  the first blow killed 85% of tier 3's Commons against 57% in the good part of tier 2, and enemies dealt 26% and 14% of
  the owner's pool a minute in tiers 3 and 4 against 48%. So tier 3's enemies have 2.0 times the health and hit 2.0 times
  as hard, tiers 4 to 8 2.5 and 2.8 times; tiers 5 to 8 carry tier 4's step, because nobody has played them.
- THE LAST BOSSES are re-fitted beside them, from tier 2: their blows took at most 3% of the owner's pool from tier 2 on
  and their fights lasted 14 to 61 seconds. Their health is now 2.35, 3.4 and 5.2 times what it was at tiers 2, 3 and 4,
  and their plain hit 152, 181 and 282; each later tier's rises as before, x1.5435 and x1.485.

What this file holds:

- the game's tables equal the simulation's, value for value;
- THE FIGURES, so tier 3's or tier 4's cannot go back unseen: the median Common over twelve floor shapes, and the last
  boss;
- THE FIRST FLOOR. The character that finished tier 2 walks the first floor of tier 3's opening dungeons, as
  `test_the_second_tier_curve.py` walks tier 1's boss-beater onto tier 2. The owner, 2026-12-19: "clearing the cataclysm
  boss and moving to the next tier shouldn't result in them getting wrecked every dungeon".

A FLOOR'S OWN BOSS keeps its blows: `test_the_boss_damage_cut.py`.

THE CHARACTER THAT FINISHED TIER 2 is the owner's whip-and-axe character at level 34, read from the packaged game's logs
of 2026-12-26 and 27. ITS DEFENCES ARE FOLDED INTO ITS HEALTH, because this model's character wears none: its pool divided
by the share of a blow that landed on it (16%, from the strikes of Thorns of Glass) is a median 16,300 over levels 31 to
34, and x18.59 is the health at which this model's level 34 character, whose class armour lets 0.90 of a blow through,
stands as much. Its damage is the 264,247 health of tier 2's Void Nexus over the 53 seconds of the fight, 4,986 a second,
at the 39.0 a second one point of this model's damage multiplier removes: x127.8.

THE CHARACTER HALFWAY THROUGH TIER 2 is the one the first floors were held with from 2026-12-21 to 2026-12-30: level 26,
x2.3778 health and x23.6548 damage, no defences but its class's. It has not finished tier 2, and it is not ready.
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
DUNGEON_MODE_HEADER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmDungeonGameMode.h"
DUNGEON_MODE_SOURCE = DUNGEON_MODE_HEADER.with_suffix(".cpp")
WARLORD_HEADER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmWarlordCharacter.h"

#: The scaling of 2026-12-21: what a character grows by a tier, and what enemies rise by against it.
PLAYER_HEALTH_GROWTH, PLAYER_DAMAGE_GROWTH = 1.47, 1.35
HIT_RISE, HEALTH_RISE = 1.05, 1.10
#: The re-fit of 2026-12-30: what an ordinary enemy's hit and health are multiplied by on top, by tier.
REFIT_HIT = {3: 2.0, 4: 2.8, 5: 2.8, 6: 2.8, 7: 2.8, 8: 2.8}
REFIT_HEALTH = {3: 2.0, 4: 2.5, 5: 2.5, 6: 2.5, 7: 2.5, 8: 2.5}
#: What the last boss's health is multiplied by against the scaling of 2026-12-21, whose tier 2 multiple was 1.89.
REFIT_BOSS_HEALTH = {2: 2.35, 3: 3.40, 4: 5.19, 5: 5.21, 6: 5.18, 7: 5.18, 8: 5.17}
SECOND_TIER_ARENA_HEALTH_BEFORE = 1.89
#: What a hit of 100% of the last boss sends at the Boss rung on the Pillar, by tier.
BOSS_PLAIN_HIT = {2: 151.7, 3: 180.9, 4: 282.4}
#: The twelve floor shapes the Common is measured over: (floors in the dungeon, floor).
SHAPES = ((12, 1), (12, 6), (12, 12), (25, 1), (25, 13), (25, 25), (38, 1), (38, 19), (38, 38), (50, 1), (50, 25),
          (50, 50))
RINGS = ("Outpost", "Bulwark", "Sanctuary", "Pillar")

#: (level, (health, damage) multipliers) of the two characters of the module's docstring.
FINISHED_TIER_2 = (34, (18.59, 127.8))
HALFWAY_THROUGH_TIER_2 = (26, (2.3778, 23.6548))
SEEDS = range(2)
OPENING_CLEARS = 5


def _code(path: pathlib.Path) -> str:
    text = re.sub(r"/\*.*?\*/", "", path.read_text(encoding="utf-8"), flags=re.S)
    return "\n".join(line.split("//", 1)[0] for line in text.splitlines())


def _array(code: str, name: str) -> list[float]:
    match = re.search(r"static\s+constexpr\s+(?:double|float)\s+" + name + r"\s*(?:\[\d+\])+\s*=\s*\{(.*?)\};", code,
                      re.S)
    assert match is not None, f"no table named {name}"
    return [float(cell.strip().rstrip("f")) for cell in re.split(r"[,{}]", match.group(1)) if cell.strip()]


def _arena(name: str) -> list[float]:
    return _array(_code(DUNGEON_MODE_HEADER), name)


# --------------------------------------------------------------------------
# The game's tables are the simulation's
# --------------------------------------------------------------------------

def test_the_games_damage_scale_from_the_third_tier_is_the_simulations():
    game = _array(_code(SCORE_HEADER), "DamageScaleFromThirdTier")
    simulation = [figure for ring in RINGS for figure in enemy_stats.DAMAGE_SCALE_FROM_THIRD_TIER_BY_RING[ring]]
    assert game == simulation, "UCataclysmEnemyScore::DamageScaleFromThirdTier, Outpost, Bulwark, Sanctuary, Pillar rows"
    for tier in range(3, 9):
        for ring in RINGS:
            assert enemy_stats.damage_scale(tier, ring) == enemy_stats.DAMAGE_SCALE_FROM_THIRD_TIER_BY_RING[ring][tier - 3]


def test_the_games_health_scale_is_the_simulations():
    assert _array(_code(SCORE_HEADER), "HealthScaleByTier") == list(enemy_stats.HEALTH_SCALE_BY_TIER)
    assert enemy_stats.HEALTH_SCALE_BY_TIER[:2] == (1.0, 1.0), "tiers 1 and 2 are the owner's fits and are not scaled"
    assert [enemy_stats.health_scale(tier) for tier in range(1, 9)] == list(enemy_stats.HEALTH_SCALE_BY_TIER)


# --------------------------------------------------------------------------
# The shape
# --------------------------------------------------------------------------

def _common(tier: int) -> tuple[float, float]:
    """The median Common's hit and health over the twelve shapes, on an Outpost, as the game builds it."""
    built = [enemy_stats.strength_on_floor("Common", tier, total_floors=floors, floor=floor) for floors, floor in SHAPES]
    return (statistics.median(creature.damage_per_hit for creature in built),
            statistics.median(creature.health for creature in built))


def _boss(tier: int, rung: str) -> tuple[float, float]:
    """Tier `tier`'s last boss's hit and health at this rung, as `tools/analyse_tier_curve.boss` measures it: the
    Gatekeeper on the last floor of a 125-floor Cataclysm on the Pillar, times its arena's multiples."""
    creature = enemy_stats.strength_on_floor(rung, tier, "Cataclysm", total_floors=125, floor=125, kind="Gatekeeper",
                                             ring="Pillar")
    return (creature.damage_per_hit * _arena("CataclysmArenaBossDamageMultiplierByTier")[tier - 1],
            creature.health * _arena("CataclysmArenaBossHealthMultiplierByTier")[tier - 1])


@pytest.mark.parametrize("tier", range(3, 9))
def test_an_ordinary_enemy_is_tier_twos_scaled_and_then_refitted(tier):
    """THE TEST THAT FAILS IF TIER 3'S OR TIER 4'S FIGURES GO BACK to those the owner breezed through. To 1%, because the
    tables are rounded to four places."""
    hit, health = _common(tier)
    hit_at_two, health_at_two = _common(2)
    steps = tier - 2
    assert hit / hit_at_two == pytest.approx((PLAYER_HEALTH_GROWTH * HIT_RISE) ** steps * REFIT_HIT[tier], rel=0.01)
    assert health / health_at_two == pytest.approx((PLAYER_DAMAGE_GROWTH * HEALTH_RISE) ** steps * REFIT_HEALTH[tier],
                                                   rel=0.01)


@pytest.mark.parametrize("measure", (_common, lambda tier: _boss(tier, "Boss"), lambda tier: _boss(tier, "Cataclysm Boss")),
                         ids=("the median Common", "an earlier arena's boss", "the last boss"))
def test_each_tier_hits_harder_and_lives_longer_than_the_last(measure):
    figures = {tier: measure(tier) for tier in range(1, 9)}
    for tier in range(2, 9):
        assert figures[tier][0] > figures[tier - 1][0], f"tier {tier} hits no harder than tier {tier - 1}"
        assert figures[tier][1] > figures[tier - 1][1], f"tier {tier} has no more health than tier {tier - 1}"


@pytest.mark.parametrize("tier", range(2, 9))
def test_the_last_boss_has_the_refits_health(tier):
    """Against the scaling of 2026-12-21, whose fights lasted 14 to 61 seconds from tier 2 on."""
    before_at_two = _boss(2, "Cataclysm Boss")[1] / _arena("CataclysmArenaBossHealthMultiplierByTier")[1] \
        * SECOND_TIER_ARENA_HEALTH_BEFORE
    before = before_at_two * (PLAYER_DAMAGE_GROWTH * HEALTH_RISE) ** (tier - 2)
    assert _boss(tier, "Cataclysm Boss")[1] / before == pytest.approx(REFIT_BOSS_HEALTH[tier], rel=0.01)


def test_the_last_bosses_plain_hit_is_the_refits_and_rises_as_the_ordinary_enemies_do():
    for tier, sent in BOSS_PLAIN_HIT.items():
        assert _boss(tier, "Boss")[0] == pytest.approx(sent, rel=0.01), f"tier {tier}"
    for tier in range(5, 9):
        assert _boss(tier, "Boss")[0] / _boss(tier - 1, "Boss")[0] == pytest.approx(
            PLAYER_HEALTH_GROWTH * HIT_RISE, rel=0.04), f"tier {tier}"


def test_the_warlord_takes_six_tenths_of_the_arenas_health_from_the_second_tier():
    """His fight at tier 4 took 90 seconds where the others took 14, 19 and 26. Read as text: continuous integration
    compiles no C++. `Cataclysm.ArenaContributions.` holds it on a placed Warlord."""
    warlord = _code(WARLORD_HEADER)
    assert re.search(r"ShareOfTheArenasHealthFromSecondTier = 0\.6f;", warlord)
    assert re.search(r"return DifficultyTier >= 2 \? ShareOfTheArenasHealthFromSecondTier : 1\.0f;", warlord)
    given = _code(DUNGEON_MODE_SOURCE).split("void ACataclysmDungeonGameMode::GiveTheArenaBossItsContributions(", 1)[1]
    given = given[given.index("Boss->SetHealth("):]
    assert "Boss->ShareOfTheArenasHealth(Tier)" in given[:given.index(";")]


# --------------------------------------------------------------------------
# The first floor
# --------------------------------------------------------------------------

def _opening_dungeons(tier: int, model, level: int) -> list:
    banked = sum(model["whole_level_cost"](level) for level in range(2, level + 1))
    seen, opening = {}, []
    for clear in pack.campaign_clears(model, SEEDS, tier=tier, banked_at_start=float(banked)):
        key = (clear.policy, clear.seed)
        seen[key] = seen.get(key, 0) + 1
        if seen[key] <= OPENING_CLEARS and not clear.is_rift:
            opening.append(clear)
    return opening


def _first_floor(clear, model, tables, tier, level, gear):
    """Walk floor 1 of `clear` from full health, as `test_the_second_tier_curve.py` walks it. Returns (won, the
    lowest share of health)."""
    constants, lines, slots, weapon = tables
    carry, killed, index, lowest = None, 0, 0, 1.0
    while killed < pack.KILL_SHARE * model["POPULATION"]:
        key = f"{clear.pack_key}/1" if index == 0 else f"{clear.pack_key}/1/{index}"
        stretch = pack.draw_stretch(key, clear.source or "Demonic", size=0, floors=clear.floors, floor=1,
                                    dungeon_type=clear.dungeon_type, subtype=clear.subtype,
                                    modifier_score=clear.modifier_score, ring=clear.ring,
                                    rules=pack.CORRECTED_MODEL, tier=tier)
        result = pack.fight(constants["starting_class"], level=level, lines=lines, constants=constants,
                            slots=slots, weapon=weapon, fight_model=pack.CORRECTED_MODEL, pack=stretch, gear=gear,
                            carry=carry, tier=tier)
        lowest = min(lowest, result["lowest"])
        if result["won"] is not True:
            return False, lowest
        carry = dict(result["carry"], rest=pack.STRETCH_GAP_SECONDS)
        killed += len(stretch)
        index += 1
    return True, lowest


@pytest.fixture(scope="module")
def walker():
    constants = pack.read_constants()
    tables = (constants, pack.read_class_lines(), pack.read_slots(), pack.read_weapon(constants))
    model = pack.experience_model()
    opening = {}

    def walk(tier, character):
        level, gear = character
        if (tier, level) not in opening:
            opening[tier, level] = _opening_dungeons(tier, model, level)
        walked = [_first_floor(clear, model, tables, tier, level, gear) for clear in opening[tier, level]]
        lost = sum(1 for won, _ in walked if not won)
        median = statistics.median(low for won, low in walked if won) if lost < len(walked) else 0.0
        return len(walked), lost, median

    return walk


def test_the_character_that_finished_tier_two_wins_the_first_floors_of_tier_three(walker):
    """MEASURED 2026-12-30: 77 floors, none lost, the lowest health on a floor a median 96.0% of the pool. At
    least 60 floors, because every rule that moves a campaign's draws moves their number; at most 5 lost and a median of
    at least 65%, the bounds held since 2026-12-21."""
    floors, lost, median_lowest = walker(3, FINISHED_TIER_2)
    assert floors >= 60, f"only {floors} tier 3 opening dungeons on seeds 0 and 1, not at least 60"
    assert lost <= 5, f"the character that finished tier 2 lost {lost} of tier 3's {floors} first floors, not at most 5"
    assert median_lowest >= 0.65, f"the median lowest health on a tier 3 first floor is {median_lowest:.0%}"


def test_the_character_halfway_through_tier_two_loses_those_floors(walker):
    """THE CONTROL, AND WHAT THE RE-FIT COSTS: 29 of 77 lost, a median of 42% on the rest (measured
    2026-12-30). At the figures of 2026-12-21 it lost 1 of 77 (measured 2026-12-24). At least 20.
    Without it, the test above could pass because the walk had stopped reaching tier 3's figures at all."""
    floors, lost, _ = walker(3, HALFWAY_THROUGH_TIER_2)
    assert lost >= 20, f"the character halfway through tier 2 lost only {lost} of {floors} first floors, not at least 20"
