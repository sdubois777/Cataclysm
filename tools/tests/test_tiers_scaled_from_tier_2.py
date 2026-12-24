"""Tiers 3 to 8 are scaled from tier 2, and each tier is harder than the last by the same small step.

WHY THIS EXISTS. The project owner, 2026-12-21, after playing tier 2 on the packaged game: "the t2 difficulty felt
good. Probably good to scale it through the rest of the tiers". Until then tiers 3 to 8 stood on a line from 0.429 to
1.00, the same on every ring, which made tier 3's Common hit 5.9 times tier 2's and tier 3's arena boss 441 times.
The coordinating session accepted the figures the same day (`docs/DECISIONS.md`, 2026-12-21):

- THE CARRIED RATIO. The owner's character grew 1.47 times in health (820 to 1,208) and about 1.35 times in damage a
  blow (the mean of Compel's x1.31 and the Skeletal Mage's x1.39, median blows; its Imps' x1.03 was not counted) from
  tier 1's boss win at level 18 to tier 2's middle floors at level 26. Nobody has played past tier 2, so that growth
  is carried to every later tier, AN ASSUMPTION each tier is to be re-fitted from the owner's play when the owner
  reaches it, as tier 2 was.
- THE RISE. Against it, each tier's enemies hit 5% harder and have 10% more health than the tier before's: hit x1.5435
  and health x1.485 a tier, for the median Common over twelve floor shapes and for the arena boss alike.
- The Herald and Legendary half holds through tier 8.

What this file holds:

- the game's tables equal the simulation's, value for value;
- THE SHAPE, so a later edit cannot silently break it: each tier's Common, and each tier's arena boss, hits harder and
  has more health than the last, by the ruled step against the carried character;
- THE FIRST FLOOR. The character the owner played tier 2 with walks the first floor of tier 3's opening dungeons, as
  `test_the_second_tier_curve.py` walks tier 1's boss-beater onto tier 2. A control walks tier 3 at the figures it
  had before, which lose those floors.

NOT HELD HERE: the carried character on tiers 4 to 8's first floors. Measured 2026-12-21, it lost
14 of 81, 22 of 82, 19 of 73, 42 of 85 and 47 of 80, the median lowest health on a won floor falling from 57% to 18%:
the ruled rise of 5% and 10% a tier compounds against a character that grows only by the carried ratio. Those are
results of the ruling and not its target, so no test pins them; `docs/DECISIONS.md`, 2026-12-21, records them.

THE OWNER'S TIER 2 CHARACTER is built as `test_the_second_tier_curve.py` builds the tier 1 one: level 26; health and
energy shield, 1,208 and 290, over the class's level 26 health of 630 gives x2.3778; x23.6548 damage removes 684 x 1.35
= 923 a second from tier 1's Cataclysm boss in this model, the measure the tier 1 character's x17.1257 was fitted to,
grown by the carried damage ratio. The 1,208 is the packaged game's log of tier 2 (`Cataclysm-backup-2026.12.21-18.40.00
.log`, floors 12 to 23 of a 38-floor dungeon). THE 290 IS A LOWER BOUND: the most energy shield any hit in that log
broke. ITS DEFENCES ARE THE CLASS'S OWN, as the tier 1 character's are. THE CARRIED CHARACTER, for the measurement
above, stays at level 26 and takes the carried growth in its multipliers: the owner's tier 2 character's x2.3778
and x23.6548 times 1.47 and 1.35 to the power of (tier - 3).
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

#: The ruling of 2026-12-21.
PLAYER_HEALTH_GROWTH, PLAYER_DAMAGE_GROWTH = 1.47, 1.35
HIT_RISE, HEALTH_RISE = 1.05, 1.10
#: The twelve floor shapes the Common is measured over: (floors in the dungeon, floor).
SHAPES = ((12, 1), (12, 6), (12, 12), (25, 1), (25, 13), (25, 25), (38, 1), (38, 19), (38, 38), (50, 1), (50, 25),
          (50, 50))
RINGS = ("Outpost", "Bulwark", "Sanctuary", "Pillar")

#: The owner's tier 2 character (see the module's docstring).
OWNER_LEVEL = 26
OWNER_GEAR = (2.3778, 23.6548)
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


def _boss(tier: int) -> tuple[float, float]:
    """Tier `tier`'s arena boss's hit and health, as `tools/analyse_tier_curve.boss` measures it: the Gatekeeper at the
    Cataclysm Boss rung, on the last floor of a 125-floor Cataclysm on the Pillar, times its arena's multiples."""
    creature = enemy_stats.strength_on_floor("Cataclysm Boss", tier, "Cataclysm", total_floors=125, floor=125,
                                             kind="Gatekeeper", ring="Pillar")
    return (creature.damage_per_hit * _arena("CataclysmArenaBossDamageMultiplierByTier")[tier - 1],
            creature.health * _arena("CataclysmArenaBossHealthMultiplierByTier")[tier - 1])


@pytest.mark.parametrize("measure", (_common, _boss), ids=("the median Common", "the arena boss"))
def test_each_tier_hits_harder_and_lives_longer_than_the_last_by_the_ruled_step(measure):
    """Against the carried character, each tier past 2 hits 5% harder and has 10% more health than the tier before:
    x1.5435 and x1.485 a tier, to 1% (the tables are rounded to four places and three significant figures). And
    tier 2 above tier 1, which was fitted separately."""
    figures = {tier: measure(tier) for tier in range(1, 9)}
    for tier in range(2, 9):
        assert figures[tier][0] > figures[tier - 1][0], f"tier {tier} hits no harder than tier {tier - 1}"
        assert figures[tier][1] > figures[tier - 1][1], f"tier {tier} has no more health than tier {tier - 1}"
    for tier in range(3, 9):
        hit = figures[tier][0] / figures[tier - 1][0] / PLAYER_HEALTH_GROWTH
        health = figures[tier][1] / figures[tier - 1][1] / PLAYER_DAMAGE_GROWTH
        assert hit == pytest.approx(HIT_RISE, rel=0.01), f"tier {tier}'s hit rises {hit:.4f} against the character"
        assert health == pytest.approx(HEALTH_RISE, rel=0.01), (
            f"tier {tier}'s health rises {health:.4f} against the character")


# --------------------------------------------------------------------------
# The first floor
# --------------------------------------------------------------------------

def _opening_dungeons(tier: int, model) -> list:
    banked = sum(model["whole_level_cost"](level) for level in range(2, OWNER_LEVEL + 1))
    seen, opening = {}, []
    for clear in pack.campaign_clears(model, SEEDS, tier=tier, banked_at_start=float(banked)):
        key = (clear.policy, clear.seed)
        seen[key] = seen.get(key, 0) + 1
        if seen[key] <= OPENING_CLEARS and not clear.is_rift:
            opening.append(clear)
    return opening


def _first_floor(clear, model, tables, tier, gear, scale=None):
    """Walk floor 1 of `clear` from full health, as `test_the_second_tier_curve.py` walks it. Returns (won, the
    lowest share of health)."""
    constants, lines, slots, weapon = tables
    carry, killed, index, lowest = None, 0, 0, 1.0
    while killed < pack.KILL_SHARE * model["POPULATION"]:
        key = f"{clear.pack_key}/1" if index == 0 else f"{clear.pack_key}/1/{index}"
        stretch = pack.draw_stretch(key, clear.source or "Demonic", size=0, floors=clear.floors, floor=1,
                                    dungeon_type=clear.dungeon_type, subtype=clear.subtype,
                                    modifier_score=clear.modifier_score, ring=clear.ring, first_tier_scale=scale,
                                    rules=pack.CORRECTED_MODEL, tier=tier)
        result = pack.fight(constants["starting_class"], level=OWNER_LEVEL, lines=lines, constants=constants,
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

    def walk(tier, gear, scale=None):
        if tier not in opening:
            opening[tier] = _opening_dungeons(tier, model)
        walked = [_first_floor(clear, model, tables, tier, gear, scale) for clear in opening[tier]]
        lost = sum(1 for won, _ in walked if not won)
        median = statistics.median(low for won, low in walked if won) if lost < len(walked) else 0.0
        return len(walked), lost, median

    return walk


def test_the_owners_tier_two_character_wins_most_first_floors_of_tier_three(walker):
    """MEASURED 2026-12-24: 77 floors, 1 lost, the lowest health on a won floor a median 77.4% of the pool. It was 78
    floors, 2 lost and 76.5% the day before, and 75, 5 and 70.2% on 2026-12-21: every rule that moves a campaign's draws
    moves them, the last one the five floor modifiers that a Horde and a Cataclysm dungeon no longer carry. And the same
    commit can draw another campaign on another machine, so the number of floors is held from below only. Tier 1's
    boss-beater on tier 2's first floors, the walk the owner called good, loses 2 of 90 at a median of 76.7%; one tier
    on, the step is a little harder, as the ruled 5% and 10% rise makes it. At least 60 floors, at most 5
    lost, and a median of at least 65%."""
    floors, lost, median_lowest = walker(3, OWNER_GEAR)
    assert floors >= 60, f"only {floors} tier 3 opening dungeons on seeds 0 and 1, not at least 60"
    assert lost <= 5, f"the owner's tier 2 character lost {lost} of tier 3's {floors} first floors, not at most 5"
    assert median_lowest >= 0.65, f"the median lowest health on a tier 3 first floor is {median_lowest:.0%}"


def test_tier_threes_figures_before_the_ruling_lose_those_floors(walker, monkeypatch):
    """THE CONTROL: the same walk at tier 3's figures before 2026-12-21 -- the line's damage scale of 0.20 + 0.80 x 2 /
    7 on every ring, no health scale and no Herald and Legendary cut -- loses 77 of 77 (measured 2026-12-24). At least
    60. Without it, the test above could pass because the walk had stopped reaching tier 3's figures at all."""
    monkeypatch.setattr(enemy_stats, "HEALTH_SCALE_BY_TIER", (1.0,) * 8)
    monkeypatch.setattr(enemy_stats, "HERALD_AND_LEGENDARY_CUT_BY_TIER",
                        enemy_stats.HERALD_AND_LEGENDARY_CUT_BY_TIER[:2] + (1.0,) * 6)
    floors, lost, _ = walker(3, OWNER_GEAR, 0.20 + 0.80 * 2 / 7)
    assert lost >= 60, f"tier 3's old figures lost only {lost} of {floors} first floors, not at least 60"
