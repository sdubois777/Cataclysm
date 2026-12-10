"""Overwhelm: what happens when you fight above your Power Score.

There is no hard gate. Enemies above your Power Score strip your mitigation --
all of it, not just resistances, so the mechanic lands on armour, block and
evasion builds the same way it lands on a resistance stacker:

    gap       = max(0, enemyScore - playerScore)
    overwhelm = min(CAP, RATE * gap / tierWidth)

Rated against TIER WIDTH rather than a flat point step. The rejected alternative
was 2% penetration per 50 points of shortfall, and a flat 50-point step is worth
13% of a T1 tier but only 4% of a T8 one -- which would have made a maxed T1
player eat 16% penetration at their own final boss while a maxed T8 player ate
56%, for exactly the same situation.

Those four percentages are measurements of `scoring.py`, so they go stale when
its anchors move, and they did: this paragraph read 17%, 6%, 13% and 47% for the
five months that file carried the pre-#2 anchors, which is the whole of the time
this rule was being decided, and the T8 figure moved again when issue #7 reset the
tier 2 to 7 anchors. `sim/tests/test_analysis_scripts.py` recomputes them
and fails if the paragraph disagrees. Issue #6. `sim/analyse_penetration.py` is
the measurement itself.
"""

from __future__ import annotations

import math

from . import scoring

# Baseline mitigation a geared player is assumed to be sitting on (GDD caps
# resistances at 70%). Used to convert overwhelm into a damage multiplier.
BASE_MITIGATION = 0.70

OVERWHELM_RATE = 0.25       # mitigation lost per 1.0x tier width of shortfall
OVERWHELM_CAP = 0.50


def overwhelm(player_power: float, enemy_score: float, tier_width: float,
              rate: float = OVERWHELM_RATE, cap: float = OVERWHELM_CAP) -> float:
    if tier_width <= 0:
        return 0.0
    gap = max(0.0, enemy_score - player_power)
    return min(cap, rate * gap / tier_width)


def damage_multiplier(ow: float, base_mitigation: float = BASE_MITIGATION) -> float:
    """How much harder you get hit relative to sitting at your mitigation cap."""
    eff = max(0.0, base_mitigation - ow)
    return (1.0 - eff) / (1.0 - base_mitigation)


# Floors are sampled rather than walked one at a time -- a 150-floor dungeon
# evaluated across thousands of campaigns is otherwise the whole runtime.
_SAMPLE_FRACS = (0.1, 0.25, 0.4, 0.55, 0.7, 0.85, 0.95)


def floor_threat(tier: int, dtype: str, subtype: str, total_floors: int,
                 floor: int, modifier_score: float) -> float:
    """Expected enemy Power Score on one floor, rarity-weighted."""
    s = scoring.enemy_scores(tier, dtype, subtype, total_floors, floor,
                             modifier_score)
    return sum(s[r] * w for r, w in scoring.DUNGEON_SCORE_MIX)


def floor_modifier_score(modifier_score: float, floor: int,
                         extra_per_floor: float = 0.0, extra_cap: int = 0) -> float:
    """The modifier score on one floor: the dungeon's own, plus
    `extra_per_floor` for each floor down to `extra_cap`. Only the Ascendant
    has an extra (`Simulation.death_chance`)."""
    return modifier_score + extra_per_floor * min(max(0, floor), max(0, extra_cap))


def death_chance(player_power: float, tier: int, dtype: str, subtype: str,
                 total_floors: int, modifier_score: float,
                 per_floor_risk: float, boss_risk_multiplier: float,
                 boss_rarity: str = "Boss",
                 rate: float = OVERWHELM_RATE,
                 cap: float = OVERWHELM_CAP,
                 extra_per_floor: float = 0.0,
                 extra_cap: int = 0,
                 strength_floors: int = 0,
                 boss_score_multiplier: float = 1.0) -> float:
    """Probability of dying at least once on the way through.

    Risk on a floor is proportional to how much harder Overwhelm makes you get
    hit. A player who out-powers every floor takes no risk at all.

    `extra_per_floor` and `extra_cap` raise the modifier score floor by floor
    (`floor_modifier_score`), the boss's floor included. Both 0 by default.

    `strength_floors`, WHEN SET AND NOT `total_floors`, IS A DEEPER DUNGEON
    WHOSE ENEMIES THESE FLOORS FIGHT: floor i of the `total_floors` walked
    fights floor ceil(i x strength_floors / total_floors) of a dungeon
    `strength_floors` deep, and the boss is that dungeon's last-floor boss.
    Every floor walked is evaluated, not sampled, and counts once. A 4-floor
    Rift (`TuningConfig.rift_floors`, the owner's proposal of 2026-11-24 on
    issue #51) is the only dungeon that sets it. 0, the default, leaves the
    path below exactly as it was.

    `boss_score_multiplier` MULTIPLIES THE LAST FLOOR'S BOSS SCORE, and nothing
    else. An enemy's health and damage are each its score times a fixed share
    (the game's `UCataclysmEnemyStrength::StartingFiguresFor`), so multiplying
    both by a factor is multiplying the score by it. An Abomination lair's boss
    is the one that sets it (issue #51 slice B5): `TuningConfig.abomination_step`
    to the power of the cities fallen when the lair appeared. 1, the default,
    leaves the path exactly as it was.
    """
    tw = scoring.tier_width(tier)
    if strength_floors > 0 and strength_floors != total_floors:
        return _death_chance_against_a_deeper_dungeon(
            player_power, tier, dtype, subtype, total_floors, strength_floors,
            modifier_score, per_floor_risk, boss_risk_multiplier, boss_rarity,
            rate, cap, extra_per_floor, extra_cap, boss_score_multiplier)
    survive = 1.0

    # Ordinary floors, sampled and weighted by how many floors each stands for.
    seg = total_floors / len(_SAMPLE_FRACS)
    for frac in _SAMPLE_FRACS:
        floor = max(1, min(total_floors, round(total_floors * frac)))
        threat = floor_threat(tier, dtype, subtype, total_floors, floor,
                              floor_modifier_score(modifier_score, floor,
                                                   extra_per_floor, extra_cap))
        ow = overwhelm(player_power, threat, tw, rate, cap)
        risk = per_floor_risk * (damage_multiplier(ow) - 1.0)
        if risk > 0:
            survive *= math.pow(max(0.0, 1.0 - risk), seg)

    # The thing on the last floor.
    boss = scoring.enemy_scores(tier, dtype, subtype, total_floors,
                                total_floors,
                                floor_modifier_score(modifier_score, total_floors,
                                                     extra_per_floor, extra_cap))[boss_rarity]
    ow = overwhelm(player_power, boss * boss_score_multiplier, tw, rate, cap)
    boss_risk = min(0.95, per_floor_risk * boss_risk_multiplier
                    * (damage_multiplier(ow) - 1.0))
    survive *= max(0.05, 1.0 - boss_risk)

    return 1.0 - survive


def arena_risk(player_power: float, tier: int, rarity: str, contributions: float,
               risk: float, per_floor_risk: float, reference_floors: int,
               growth: float, rate: float = 0.25, cap: float = 0.50) -> float:
    """One boss arena's death chance, issue #3037.

    min(0.95, per_floor_risk x risk x (D - 1)), where D is the Overwhelm damage
    multiplier against the arena's boss times `growth` ** its contributions.
    The boss is scored as the last floor of a `reference_floors`-deep Cataclysm
    dungeon, at no sub-type and no modifiers, as the 2026-12-04 measurement in
    `sim/analyse_boss_room.py` scored it. `player_power` is the player's power
    against the fight, the content relief already added, as `death_chance`
    takes it."""
    boss = scoring.enemy_scores(tier, "Cataclysm", "None", reference_floors,
                                reference_floors, 0.0)[rarity]
    ow = overwhelm(player_power, boss, scoring.tier_width(tier), rate, cap)
    danger = damage_multiplier(ow) * growth ** contributions
    return min(0.95, max(0.0, per_floor_risk * risk * (danger - 1.0)))


def arena_death_chance(player_power: float, tier: int,
                       contributions_by_arena: list[float], final_risk: float,
                       earlier_risk: float, per_floor_risk: float,
                       reference_floors: int, growth: float,
                       rate: float = 0.25, cap: float = 0.50,
                       last_is_final: bool = True) -> float:
    """The chance of dying somewhere in a sequence of boss arenas, fought in
    order, issue #3037. One entry of `contributions_by_arena` per arena, the
    oldest Cataclysm's first. The last arena's boss is at the Cataclysm Boss
    rung with `final_risk`; every other at the Boss rung with `earlier_risk`.

    `last_is_final` False puts the last arena at the Boss rung too. A
    per-Cataclysm boss dungeon is one arena, and its boss is the Cataclysm Boss
    only when its Cataclysm is the last one still active: the 2026-12-06
    measurement's judgement (`analyse_per_cataclysm_bosses.py`), matching the
    game's rung."""
    survive = 1.0
    last = len(contributions_by_arena) - 1
    for i, contributions in enumerate(contributions_by_arena):
        final = i == last and last_is_final
        survive *= 1.0 - arena_risk(
            player_power, tier, "Cataclysm Boss" if final else "Boss",
            contributions, final_risk if final else earlier_risk,
            per_floor_risk, reference_floors, growth, rate, cap)
    return 1.0 - survive


def _death_chance_against_a_deeper_dungeon(
        player_power: float, tier: int, dtype: str, subtype: str,
        total_floors: int, strength_floors: int, modifier_score: float,
        per_floor_risk: float, boss_risk_multiplier: float, boss_rarity: str,
        rate: float, cap: float, extra_per_floor: float,
        extra_cap: int, boss_score_multiplier: float = 1.0) -> float:
    """`death_chance` for floors that fight a deeper dungeon's floors; see its
    `strength_floors`. The same per-floor risk and boss risk as that path, with
    each walked floor counted once."""
    tw = scoring.tier_width(tier)
    survive = 1.0
    for floor in range(1, total_floors + 1):
        deep = math.ceil(floor * strength_floors / total_floors)
        threat = floor_threat(tier, dtype, subtype, strength_floors, deep,
                              floor_modifier_score(modifier_score, floor,
                                                   extra_per_floor, extra_cap))
        ow = overwhelm(player_power, threat, tw, rate, cap)
        risk = per_floor_risk * (damage_multiplier(ow) - 1.0)
        if risk > 0:
            survive *= max(0.0, 1.0 - risk)
    boss = scoring.enemy_scores(tier, dtype, subtype, strength_floors,
                                strength_floors,
                                floor_modifier_score(modifier_score, total_floors,
                                                     extra_per_floor, extra_cap))[boss_rarity]
    ow = overwhelm(player_power, boss * boss_score_multiplier, tw, rate, cap)
    boss_risk = min(0.95, per_floor_risk * boss_risk_multiplier
                    * (damage_multiplier(ow) - 1.0))
    survive *= max(0.05, 1.0 - boss_risk)
    return 1.0 - survive


# --------------------------------------------------------------------------
# What power a dungeon actually asks for
# --------------------------------------------------------------------------
#
# Issue #8. The report in `experiments.py` invited the reader to compare every
# power figure against a hard-coded range that had been derived against the
# player power anchors issue #2 replaced, and never re-derived.
#
# THERE IS NO SINGLE NUMBER, and that is the first thing to say. Death chance
# falls smoothly with power and never reaches zero at any power the tier allows,
# because the thing on the last floor of a Cataclysm dungeon outscores the
# maximum player power of its own tier: 2.0 times at tier 1, falling to 1.2
# times at tier 8. So the question "what power clears it" only has an answer
# once a death chance is named.

#: The death chance the reported threshold is quoted at. A run that dies in the
#: Cataclysm dungeon is over -- see `Engine._resolve_dungeon` -- so this is a
#: run-ending risk rather than a setback, and one in ten is a reasonable reading
#: of "can attempt it". It is a reporting choice, not a design rule.
REPORTED_DEATH_CHANCE = 0.10


def power_for_death_chance(target: float, tier: int, dtype: str, subtype: str,
                           total_floors: int, modifier_score: float,
                           per_floor_risk: float, boss_risk_multiplier: float,
                           boss_rarity: str = "Boss",
                           rate: float = OVERWHELM_RATE,
                           cap: float = OVERWHELM_CAP) -> float:
    """The player Power Score at which this dungeon kills you `target` of the time.

    Found by bisection, because `death_chance` compounds seven sampled floors
    and a boss and has no closed form. It is monotonically decreasing in power,
    which is what makes bisection valid: more power never raises the risk.

    Returns 0.0 if the dungeon is already safer than `target` at no power at all.
    The upper bound is open-ended rather than the tier ceiling, because the
    answer is routinely ABOVE that ceiling and clamping it would hide exactly
    the fact this exists to report.
    """
    if not 0.0 < target < 1.0:
        raise ValueError(f"target death chance must be between 0 and 1, "
                         f"got {target}")

    def risk(power: float) -> float:
        return death_chance(power, tier, dtype, subtype, total_floors,
                            modifier_score, per_floor_risk,
                            boss_risk_multiplier, boss_rarity, rate, cap)

    if risk(0.0) <= target:
        return 0.0

    low = 0.0
    high = max(1.0, scoring.tier_bounds(tier)[1])
    # Walk the ceiling up until the dungeon is safe enough, rather than assuming
    # the tier's own range contains the answer. It usually does not.
    for _ in range(40):
        if risk(high) <= target:
            break
        high *= 2.0
    else:
        return float("inf")

    for _ in range(60):
        mid = (low + high) / 2.0
        if risk(mid) > target:
            low = mid
        else:
            high = mid
    return high
