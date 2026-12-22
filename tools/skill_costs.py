"""The per-skill mana cost and cooldown method, ruled 2026-12-03. One place, read by the workbook script and its tests.

THE RULING. The coordinating session approved a method that prices each skill's mana cost and cooldown from what one
use of it delivers, so every skill states its own figures rather than taking its slot's. `docs/DECISIONS.md` has the
entry, the research and every judgement; the short form:

- V, the value of one use, in percent of weapon damage: damage percent x hits x area factor, plus the closing hit and
  the ground's damage, x 1.25 when the skill moves, stuns or knocks back what it hits. Ailments are not counted.
- AMENDED 2026-12-03 BY THE PER-SKILL DAMAGE RULING (`tools/skill_damage.py`): the ground's damage counts at
  `GROUND_OCCUPANCY`, half its duration, where it counted all of it (ruled Q4, a judgement); and a damage row of a slot
  the damage method sets (`skill_damage.BATCH_SLOTS`) is priced from its budget there, `skill_damage.cost_value`, not
  from V, so skills of equal expected value cost the same and the slot's average cost stays where it was (ruled Q3).
- DAMAGE (every Heavy and Special strike, projectile and trap): mana 0.05 x V, cooldown V / 200 s. Pressed on cooldown
  every damage skill then spends 10 mana a second at level 100, the Heavy slot's rate, which the design document's
  "affordable from mana regeneration alone" sentence states. Every figure here is skill level 1's: the game raises a
  skill's mana cost by its level (`UCataclysmSkillLevels::ManaCostFactorPerLevel`).
- HEAVY, since 2026-12-16 (the owner: "No cooldown, slower swing (Recommended)"): a Heavy strike or projectile has NO
  cooldown, its two traps included since the owner's "Players shouldn't have to test and figure out every little thing"
  the same day. One use takes its Use Time multiplier times the weapon's swing, and costs
  `HEAVY_MANA_PER_SECOND_OF_USE` mana a second of that time at the weapon's own base attack speed:
  mana = 10 x Use Time / the weapon's attacks per second. Held at the weapon's own speed it spends 10 mana a second, as
  15 mana every 1.5 s did. Priced so only when `price` is given the row's Use Time; without it, `price` answers the
  DAMAGE rule's figures, which are the seconds the per-skill damage method scales from (`skill_damage`).
- MOVEMENT: mana 8 + 0.05 x V, cooldown 2 + Range / 5 s.
- BUFF (SelfBuff, and a timed Aura outside the Aura slot): mana 3 a second of Duration, cooldown Duration.
- DEBUFF: mana 3 a second of EffectDuration, x 1.5 over an area; cooldown EffectDuration.
- SUMMON or DEPLOYABLE: mana 20 + 4 a minion, cooldown Duration.
- ULTIMATE: mana 150 x V / 800, cooldown 20 x V / 800 held to 12 to 40 s, against the slot's reference of a 400% hit
  over a 6 m area; an Ultimate with no damage of its own takes the slot's 150 mana and 20 s. The twelve that keep their
  user from attacking are priced as ONE hit of the slot's 400% over their reach, plus half their ground
  (`PRICED_AS_ONE_HIT`, the owner, 2026-12-21).
- EVERY ROW: mana a whole number, at least 1; cooldown to 0.1 s, at least 0.5 s. A Heavy priced by the HEAVY rule
  has a cooldown of 0, which is no cooldown and not one under the floor.
- TRAPS: the five trap rows take the War session's figures, a ruled exception (`TRAP_FIGURES`), but for the two Heavy
  traps given a Use Time, which the HEAVY rule prices since 2026-12-16.
- JUDGEMENTS ON TOP OF THE RULING, each named where it is applied and recorded in the decisions entry:
  - `Pierce=99` is how a row says "passes through everything"; pierce counts at most `PIERCE_COUNTED_AT_MOST` times.
  - A Strike-shaped spin counts the swing at the press too: 1 + floor(Duration / Interval), as the game swings.
  - An Ultimate's mana is held to the same share of the reference as its cooldown's highest, 300 mana at 40 s.
  - A strike or projectile that deals no damage (two Support rows that pin or cripple) is priced as a debuff over what
    it lasts, rather than at the 1 mana and 0.5 s a damage rule gives a value of zero.
- The Aura slot reserves mana and has no cost or cooldown, so it is not priced.

The method fills only a cell that holds nothing; a row that states its own figure keeps it. That is the rule for the six
Death cooldowns the coordinating session ruled earlier, and for any figure a row states.

Standard library only, so a test can import it without the workbook's dependency.
"""

from __future__ import annotations

import csv
import math
import pathlib
from dataclasses import dataclass

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
SKILL_SLOTS_CSV = REPO_ROOT / "game" / "Data" / "SkillSlots.csv"
ITEM_BASES_CSV = REPO_ROOT / "game" / "Data" / "ItemBases.csv"

#: The DAMAGE rule's price, mana per percent of weapon damage: 10 mana a second at a cooldown of V / 200 s.
DAMAGE_MANA_PER_VALUE = 0.05
#: The DAMAGE rule's cooldown, seconds per percent of weapon damage.
DAMAGE_SECONDS_PER_VALUE = 1.0 / 200.0
#: HEAVY, ruled 2026-12-16: mana per second of a Heavy's use time at its weapon's own base attack speed. The DAMAGE
#: rule's rate, 15 mana every 1.5 s, so a Heavy held at its weapon's speed spends what regeneration returns at level 100.
HEAVY_MANA_PER_SECOND_OF_USE = 10.0
#: MOVEMENT: a fixed part, and seconds per metre of range on top of a fixed part.
MOVEMENT_MANA_BASE = 8.0
MOVEMENT_COOLDOWN_BASE = 2.0
MOVEMENT_METRES_PER_SECOND_OF_COOLDOWN = 5.0
#: BUFF and DEBUFF: mana a second of what they last.
MANA_PER_SECOND_OF_EFFECT = 3.0
DEBUFF_AREA_SHARE = 1.5
#: SUMMON and DEPLOYABLE.
SUMMON_MANA_BASE = 20.0
SUMMON_MANA_PER_MINION = 4.0
#: ULTIMATE: the slot's reference, and the use it is the price of: a 400% hit over a 6 m area, V = 800.
ULTIMATE_REFERENCE_MANA = 150.0
ULTIMATE_REFERENCE_SECONDS = 20.0
ULTIMATE_REFERENCE_VALUE = 800.0
ULTIMATE_LOWEST_SECONDS = 12.0
ULTIMATE_HIGHEST_SECONDS = 40.0
#: Every row: the least a press costs and the shortest cooldown, so every skill stays in the pool of held skills with a
#: cooldown that a triggered-skill enchantment draws from (`UCataclysmTriggeredSkill::HeldSkillsToTrigger`). A Heavy has
#: no cooldown since 2026-12-16, and that pool holds every skill but the basic attack and an aura since then.
LEAST_MANA = 1
SHORTEST_COOLDOWN = 0.5
#: What moves, stops or throws what it hits is worth a quarter more.
CONTROL_SHARE = 1.25
PIERCE_SHARE = 0.25
#: Judgement: rows write `Pierce=99` for "every enemy in its path", which would make a bolt worth 25 hits.
PIERCE_COUNTED_AT_MOST = 4
#: The share of a ground's duration an enemy is counted as standing in it. A judgement, ruled 2026-12-03 (Q4) for this
#: method and the per-skill damage method alike; until then this method counted the whole duration.
GROUND_OCCUPANCY = 0.5

#: The War session's trap figures (mana, cooldown), ruled exceptions to the DAMAGE rule: the coordinating session,
#: 2026-12-03, with the 0.5 s floor on the two that had none.
TRAP_FIGURES: dict[str, tuple[int, float]] = {
    "Proximity Mine": (8, 0.5),
    "Gut Wire": (6, 0.5),
    "Impaler": (8, 1.0),
    "Bolt Trap": (10, 1.0),
    "Snare Line": (10, 2.0),
}

#: THE ULTIMATES PRICED AS ONE HIT HOWEVER OFTEN THEY STRIKE: the slot's 400% over the row's own reach, plus half its
#: ground. The owner's ruling of 2026-12-21 ("Yes, all four", to the page on Ultimates with many hits): an Ultimate that
#: keeps its user from attacking deals 450% for every second it lasts, and costs as much as one hit of 400% that reaches
#: as many enemies at once. A flicker states no Radius, so it is priced as reaching one enemy. Many Arms was written under
#: the ruling and the other ten since 2026-12-22 (`tools/apply_many_hit_ultimates_2026_12_22.py`); the last three strike
#: once, and their seconds are a wind-up or a ride. `price(..., each_strike_counted=True)` is the way before it.
#: UNDER ITS SKIN (`Void_Dagger_Ultimate`, 2026-12-22) strikes once too, with two figures. The owner's sentence says 150
#: mana and 20 seconds, which is this rule's answer for its 6 m.
PRICED_AS_ONE_HIT = frozenset({
    "Many Arms", "Everywhere at Once", "Danse Macabre", "Bladestorm", "Annihilator", "Pyroclasm", "Pandemic",
    "Whirlwind of Steel", "The Whole Weight", "Worldbreaker", "Pale Rider", "Under Its Skin",
})

#: The shapes that place or grant something rather than hit, which count one hit only when the row states a damage
#: percent of its own.
NON_HITTING_SHAPES = frozenset({"Summon", "Deployable", "SelfBuff", "Debuff"})


@dataclass(frozen=True)
class Price:
    """What one row costs: its rule, its value V, and the figures before and after rounding."""

    rule: str
    value: float
    mana: int
    cooldown: float


def slot_damage_percents(path: pathlib.Path = SKILL_SLOTS_CSV) -> dict[str, float]:
    """Each slot's damage percent, the figure a row stating none deals, from `game/Data/SkillSlots.csv`."""
    with path.open(encoding="utf-8", newline="") as handle:
        return {row["Slot"]: float(row["DamagePercent"]) for row in csv.DictReader(handle)}


def slot_cooldowns(path: pathlib.Path = SKILL_SLOTS_CSV) -> dict[str, float]:
    """Each slot's reference cooldown in seconds, from `game/Data/SkillSlots.csv`."""
    with path.open(encoding="utf-8", newline="") as handle:
        return {row["Slot"]: float(row["Cooldown"]) for row in csv.DictReader(handle)}


def weapon_attacks_per_second(path: pathlib.Path = ITEM_BASES_CSV) -> dict[str, float]:
    """Each weapon type's base attacks per second, from `game/Data/ItemBases.csv` (every base of a type states one)."""
    rates: dict[str, float] = {}
    with path.open(encoding="utf-8", newline="") as handle:
        for row in csv.DictReader(handle):
            if row["WeaponType"] and row["AttackSpeed"] and float(row["AttackSpeed"]) > 0.0:
                rates.setdefault(row["WeaponType"], float(row["AttackSpeed"]))
    return rates


def shape_params(text: str | None) -> dict[str, str]:
    """`Key=Value; Key=Value` as a dictionary, keys and values trimmed."""
    params: dict[str, str] = {}
    for part in (text or "").split(";"):
        if "=" in part:
            key, value = part.split("=", 1)
            params[key.strip()] = value.strip()
    return params


def number(params: dict[str, str], key: str, default: float = 0.0) -> float:
    """A parameter as a number, or `default` when it is absent or not a number."""
    try:
        return float(params.get(key, default))
    except ValueError:
        return default


def area_factor(radius_m: float, angle_deg: float = 360.0) -> float:
    """1 up to 1 m, 1.5 up to 3 m, 2 up to 6 m, 2.5 beyond, scaled toward 1 by a cone's share of a circle."""
    full = 1.0 if radius_m <= 1.0 else 1.5 if radius_m <= 3.0 else 2.0 if radius_m <= 6.0 else 2.5
    return 1.0 + (full - 1.0) * min(angle_deg, 360.0) / 360.0


def ground_radius(params: dict[str, str]) -> float:
    """The radius a row's burning ground is priced at: `GroundRadius`, or for a line across a Strike's arc
    (`GroundAcrossArc=1`, Molten Cleave since 2026-12-18) the radius of a disc of the line's own area.

    The line runs from one end of the arc to the other at the swing's reach, `GroundRadius` either side, with rounded
    ends (`UCataclysmStrikeSkill::LeaveStrikeGround`): a chord 2 x Radius x sin(Angle / 2) long, so its area is the
    chord x 2 x GroundRadius plus one disc of GroundRadius. Molten Cleave's 4 m and 120 degrees at 1.5 m: a 6.93 m chord,
    27.9 square metres, a disc of 2.98 m. At 360 degrees both ends meet and the line is the disc alone, as in the game.
    Pricing it by its area rather than by its half-width alone is a judgement, labelled as one: `area_factor` prices
    every other ground by the disc it covers, and this keeps a line the same kind of figure."""
    half_width = number(params, "GroundRadius")
    if not number(params, "GroundAcrossArc") or half_width <= 0.0:
        return half_width
    angle = min(number(params, "Angle", 360.0) or 360.0, 360.0)
    chord = 2.0 * number(params, "Radius") * math.sin(math.radians(angle) / 2.0)
    area = chord * 2.0 * half_width + math.pi * half_width * half_width
    return math.sqrt(area / math.pi)


def minion_count(params: dict[str, str]) -> float:
    """How many a summon or deployable makes: the sum of `Minions=Kind:N, ...`, or `Count`, or one."""
    minions = params.get("Minions", "")
    total = 0.0
    for part in minions.split(","):
        if ":" in part:
            try:
                total += float(part.split(":", 1)[1])
            except ValueError:
                pass
    if total > 0.0:
        return total
    return number(params, "Count", 1.0) or 1.0


def value_of(slot: str, shape: str, damage_percent: float | None, params: dict[str, str],
             slot_damage: dict[str, float], ground_occupancy: float = GROUND_OCCUPANCY,
             as_one_hit: bool = False) -> float:
    """V: what one use delivers, in percent of weapon damage. `ground_occupancy=1.0` is the method as #3081 ruled it.

    `as_one_hit=True` counts all of a row's strikes, a closing one included, as one hit of its slot's damage over its
    reach: the rule of the rows in `PRICED_AS_ONE_HIT`."""
    states_damage = damage_percent is not None and damage_percent >= 0.0
    damage = damage_percent if states_damage else slot_damage.get(slot, 0.0)

    count = number(params, "Count")
    duration = number(params, "Duration")
    interval = number(params, "Interval")
    if shape in NON_HITTING_SHAPES:
        hits = 1.0 if states_damage else 0.0
    elif count > 0.0:
        hits = count
    elif duration > 0.0 and interval > 0.0 and shape == "Strike":
        # A SPIN SWINGS ONCE AT THE PRESS AND ONCE EACH INTERVAL AFTER: `UCataclysmStrikeSkill::RepeatsInTheSpin`
        # (CataclysmSkillTemplates.cpp, line 366) is floor(Duration / Interval) with the same hair added. A correction
        # to the ruled "Duration / Interval", ruled 2026-12-03; it is why Pyroclasm's swing is 400 / 7.
        hits = 1.0 + math.floor(duration / interval + 1.0e-3)
    elif duration > 0.0 and interval > 0.0:
        hits = duration / interval
    elif number(params, "StrikesAgainAfter") > 0.0:
        # THE SAME BLOW AGAIN, once: the Void Warhammer's Fault, 2026-12-21. The key is refused beside a Duration or an
        # Interval, so no row reaches both this and the counts above.
        hits = 2.0
    else:
        hits = 1.0

    area = area_factor(number(params, "Radius"), number(params, "Angle", 360.0) or 360.0)
    area *= 1.0 + PIERCE_SHARE * min(number(params, "Pierce"), PIERCE_COUNTED_AT_MOST)
    if number(params, "MaxTargets") == 1.0:
        area = 1.0

    if as_one_hit:
        value = slot_damage[slot] * area
    else:
        value = damage * hits * area + number(params, "FinalHitPercent") * area
    value += (damage * number(params, "GroundPercent") / 100.0 * number(params, "GroundDuration")
              * area_factor(ground_radius(params)) * ground_occupancy)
    if params.get("ForcedMovement") or number(params, "StunSeconds") > 0.0 or number(params, "Knockback") > 0.0:
        value *= CONTROL_SHARE
    return value


def round_mana(mana: float) -> int:
    """A whole number, halves up, and at least `LEAST_MANA`."""
    return max(LEAST_MANA, int(math.floor(mana + 0.5)))


def round_cooldown(seconds: float) -> float:
    """To 0.1 s, halves up, and at least `SHORTEST_COOLDOWN`."""
    return max(SHORTEST_COOLDOWN, math.floor(seconds * 10.0 + 0.5) / 10.0)


def price(name: str, slot: str, shape: str, damage_percent: float | None, params_text: str | None,
          slot_damage: dict[str, float], as_ruled_by_3081: bool = False, use_time: float | None = None,
          attacks_per_second: float | None = None, trap_figures: bool = True,
          each_strike_counted: bool = False) -> Price | None:
    """The method's figures for one Weapon Skills row, or None for the Aura slot, which is not priced.

    `as_ruled_by_3081=True` prices it as the method did before the per-skill damage ruling: the whole of a ground's
    duration, and every damage row from V. The workbook script uses it to know a cell #3081 wrote.

    `use_time` and `attacks_per_second` (the row's Use Time multiplier and its weapon's base rate) price a Heavy damage
    row by the HEAVY rule of 2026-12-16: no cooldown, and mana for the seconds one use takes, a Heavy trap included.
    Without them a Heavy row gets the DAMAGE rule's figures, the ones the rows held before that ruling.

    `trap_figures=False` prices a trap row by its rule as if it were not a trap: the cooldown the per-skill damage method
    scales a Heavy trap's figure from (`skill_damage.use_time_factor`), as Mercy Stroke's priced cooldown and not its
    ruled 4 s is.

    `each_strike_counted=True` prices a row of `PRICED_AS_ONE_HIT` by its own damage and all its strikes, as before
    2026-12-22: the figures the scripts written earlier hold."""
    if slot == "Aura":
        return None
    params = shape_params(params_text)
    value = value_of(slot, shape, damage_percent, params, slot_damage,
                     ground_occupancy=1.0 if as_ruled_by_3081 else GROUND_OCCUPANCY,
                     as_one_hit=(name in PRICED_AS_ONE_HIT and not as_ruled_by_3081
                                 and not each_strike_counted))

    heavy_by_use = slot == "Heavy" and use_time is not None and not as_ruled_by_3081
    if name in TRAP_FIGURES and trap_figures and not heavy_by_use:
        mana, cooldown = TRAP_FIGURES[name]
        return Price("trap", value, mana, cooldown)

    if slot == "Ultimate":
        if value <= 0.0:
            return Price("ultimate", value, round_mana(ULTIMATE_REFERENCE_MANA),
                         round_cooldown(ULTIMATE_REFERENCE_SECONDS))
        share = value / ULTIMATE_REFERENCE_VALUE
        seconds = min(ULTIMATE_HIGHEST_SECONDS, max(ULTIMATE_LOWEST_SECONDS, ULTIMATE_REFERENCE_SECONDS * share))
        # Judgement: the mana is held at the share the highest cooldown allows, so a channel that states no damage
        # percent of its own (each tick then deals the slot's 400%) costs 300 rather than over a thousand.
        mana_share = min(share, ULTIMATE_HIGHEST_SECONDS / ULTIMATE_REFERENCE_SECONDS)
        return Price("ultimate", value, round_mana(ULTIMATE_REFERENCE_MANA * mana_share), round_cooldown(seconds))

    if shape == "Movement":
        seconds = MOVEMENT_COOLDOWN_BASE + number(params, "Range") / MOVEMENT_METRES_PER_SECOND_OF_COOLDOWN
        return Price("movement", value, round_mana(MOVEMENT_MANA_BASE + DAMAGE_MANA_PER_VALUE * value),
                     round_cooldown(seconds))

    if shape == "SelfBuff" or shape == "Aura":
        lasts = number(params, "Duration")
        return Price("buff", value, round_mana(MANA_PER_SECOND_OF_EFFECT * lasts), round_cooldown(lasts))

    # Judgement: a strike or projectile with no damage is a debuff in all but its shape.
    if shape == "Debuff" or (shape in ("Strike", "Projectile") and value <= 0.0):
        lasts = (number(params, "EffectDuration") or number(params, "Duration")
                 or number(params, "ForcedMovementDuration") or number(params, "GroundDuration")
                 or number(params, "FearSeconds"))
        over_an_area = number(params, "Radius") > 0.0 and number(params, "MaxTargets") != 1.0
        share = DEBUFF_AREA_SHARE if over_an_area else 1.0
        return Price("debuff", value, round_mana(MANA_PER_SECOND_OF_EFFECT * lasts * share), round_cooldown(lasts))

    if shape in ("Summon", "Deployable"):
        # Judgement, ruled 2026-12-03: a summon or machine that states no Duration stands until destroyed, and takes
        # its slot's reference cooldown rather than the 0.5 s floor, which would make Bolt Turret and Ballista as
        # quick to place as the traps the owner made cheap on purpose (the Saboteur rework's slice (a), 2026-12-02).
        lasts = number(params, "Duration")
        seconds = lasts if lasts > 0.0 else slot_cooldowns()[slot]
        return Price("summon", value,
                     round_mana(SUMMON_MANA_BASE + SUMMON_MANA_PER_MINION * minion_count(params)),
                     round_cooldown(seconds))

    # A SLOT THE DAMAGE METHOD SETS is priced from the row's budget there (ruled Q3, 2026-12-03), which does not depend
    # on the row's Damage Percent: what a skill gives up in hit for its other effects it does not also save in cost.
    import skill_damage  # here, not at the top: skill_damage imports this module

    if skill_damage.in_batch(slot, shape) and not as_ruled_by_3081:
        value = skill_damage.cost_value(slot, shape, params, slot_damage[slot])
    if heavy_by_use:
        if attacks_per_second is None or attacks_per_second <= 0.0 or use_time <= 0.0:
            raise ValueError(f"{name}: a Heavy's price needs a use time and its weapon's attacks per second above 0")
        return Price("heavy", value, round_mana(HEAVY_MANA_PER_SECOND_OF_USE * use_time / attacks_per_second), 0.0)
    return Price("damage", value, round_mana(DAMAGE_MANA_PER_VALUE * value),
                 round_cooldown(DAMAGE_SECONDS_PER_VALUE * value))
