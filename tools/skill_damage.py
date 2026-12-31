"""Each weapon skill's own Damage Percent, from what one use of it reaches and what else it does. Ruled 2026-12-03.

THE RULING. The owner chose "option 3" on 2026-12-03: "3 is the correct way, it's what makes every skill interesting and
makes people want to play different builds instead of the 5 op builds every season." Every named skill gets its own
figure, accounting for what makes it differ, so that no two skills land on the same figure unless they do the same thing
and every skill's expected value at reference conditions fits its slot's budget. The coordinating session ruled the
method's open questions the same day; `docs/DECISIONS.md` has the entry, the research and every judgement.

THE METHOD, for one row. Find D, the row's Damage Percent, so that the expected value of one use at reference conditions
equals its budget:

    Uc x D x (S x C + G) + A + B + M  =  lambda x slot% x (S / S_mid) ** 0.5 x K

- S, the spread of one use: hits x area, the cost method's factors (`skill_costs.area_factor`, pierce counted at most
  `PIERCE_COUNTED_AT_MOST` times), with a bounce counted as a pierce is (a judgement).
- (S / S_mid) ** 0.5: a skill that reaches more deals less to each target. S_mid is the slot's median spread.
- lambda: one figure per slot, set so the slot's middle skill keeps the slot's figure (ruled Q1), so the method moves
  damage between skills and does not cut the slot.
- K: `SETUP_SHARE` for a skill that needs a setup, costs its user health, or is charged while standing still.
- Uc: `skill_costs.CONTROL_SHARE` when the skill moves, stuns, knocks back or staggers what it hits; `SOFT_CONTROL_SHARE`
  more for Cripple or Weaken.
- C: the conditional bonuses at their reference uptimes (the constants below).
- G: the ground's share, at `skill_costs.GROUND_OCCUPANCY`.
- A: an ailment's damage, a wall impact, an execute and a death burst, in percent of weapon damage per use.
- B: a debuff that raises the damage its target takes, valued against what the player deals while it lasts.
- M: a share of the budget for what a skill does to minions, a refund or leap on a kill, and copied curses.

Then D is rounded to a whole percent and held in the slot's band (`game/Data/SkillSlots.csv`); a figure another row with
different Shape Params already holds moves to the nearest free figure (the tie-break, a judgement). A row with a damage
roll takes the method's figure as the roll's middle and keeps the roll's spread; a charged or Fervour-scaled ramp keeps
its ratio, so its maximum moves with its minimum (ruled Q5).

AILMENTS ARE COUNTED AS THEY ARE: flat, from `game/Data/StatusEffects.csv`, one stack, refreshed. An ailment's base is
flat by the owner's ruling of 2026-08-24, kept by the owner on 2026-12-03 ("Keep flat base + DoT gear"), and it grows
with the three damage over time stats on the applier's gear. The method values it at reference conditions with those
stats at 1, where it is worth 0.5% to 9.4% of weapon damage a use (Carom, whose burn reaches four targets, 19%).

A HEAVY'S USE TIME, since 2026-12-16 (the owner: "No cooldown, slower swing (Recommended)"). A Heavy that is not a trap
has no cooldown; one use takes its Use Time multiplier times the weapon's swing. Its budget is multiplied by that
multiplier over the seconds the cost method gave it as a cooldown (`use_time_factor`), with lambda pinned
(`PINNED_SCALE`), AND IT IS GIVEN THE BASIC SWINGS THAT COOLDOWN LEFT ROOM FOR (`basic_swings_budget`), so at a weapon
speed of 1.0 the character deals per second what it did: U x [H + (C - 1) x B] / C, the coordinating session's
correction of 2026-12-16. An ailment's ticks are counted over the use time at the weapon's base speed
(`seconds_between_uses`), a judgement.

THE SLOTS IT COVERS: `BATCH_SLOTS`. The method is built slot by slot, because each slot has its own budget, middle and
band; a slot not yet in `BATCH_SLOTS` keeps the figures it had.

Standard library only, so a test can import it without the workbook's dependency.
"""

from __future__ import annotations

import csv
import math
import pathlib
import statistics
import sys
from dataclasses import dataclass, field

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import skill_costs as sc  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
SKILL_SLOTS_CSV = REPO_ROOT / "game" / "Data" / "SkillSlots.csv"
WEAPON_SKILLS_CSV = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"
STATUS_EFFECTS_CSV = REPO_ROOT / "game" / "Data" / "StatusEffects.csv"
ENEMY_ARCHETYPES_CSV = REPO_ROOT / "game" / "Data" / "EnemyArchetypes.csv"

#: The slots the method sets. Heavy first: the batch of 2026-12-03.
BATCH_SLOTS: tuple[str, ...] = ("Heavy",)

#: The shapes the method sets a figure for in a batch slot.
HITTING_SHAPES = frozenset({"Strike", "Projectile"})

#: Each batch slot's median spread, pinned so `skill_costs.price` can find one row's budget without every row of the
#: slot. `tools/tests/test_skill_damage.py` recomputes it from the CSV.
S_MID: dict[str, float] = {"Heavy": 1.125}

#: EACH BATCH SLOT'S LAMBDA, PINNED when its rows state a Use Time (the Heavy, since 2026-12-16). Lambda is otherwise
#: solved so the slot's median figure is the slot's own (ruled Q1); a Heavy's figure is then multiplied by its use-time
#: factor, and solving lambda again would move the median back and undo part of the factor. The coordinating session
#: ruled the pin on 2026-12-16. The value is what `figures` solved on the rows just before that change.
PINNED_SCALE: dict[str, float] = {"Heavy": 1.3241286165579207}

#: The slot whose Damage Percent is a basic swing's figure, B in `basic_swings_budget`.
BASIC_SLOT = "Basic"

#: The value the per-skill cost method of #3081 priced, over the value this method's budget gives, across a slot's
#: damage rows that are not traps. Ruled Q3: a skill's cost comes from its expected value over lambda, which is its
#: budget, and each slot's average cost stays where #3081 put it, so the budget is multiplied by this. Heavy: the mean of
#: #3081's V over its 36 damage rows (345.35) over their mean budget (264.28). Pinned, because #3081's values cannot be
#: read back from the rows once this change has re-priced them; the test recomputes it from the figures #3081 priced.
COST_SCALE: dict[str, float] = {"Heavy": 1.3067}

#: THE REFERENCE CONDITIONS, each labelled with where it comes from.
REFERENCE_TIER = 4                    # judgement: the middle of eight difficulty tiers
REFERENCE_HIT = 862.6                 # sim: player_damage.damage_per_hit(4), the reference character's non-critical hit
REFERENCE_INCREASED = 3.54            # sim: player_damage.breakdown(4).increased, the "increased" bucket's total
REFERENCE_ELITE_HEALTH = 2791.0       # sim: enemy_stats.stats_on_floor("Elite", 4).health
REFERENCE_ARMOUR = 230.3              # sim: enemy_stats.stats_on_floor("Common", 4).armor
ARMOUR_CONSTANT_PER_TIER = 800.0      # sim: damage.ARMOR_CONSTANT_PER_TIER; reduction = armour / (armour + this x tier)
#: Weapon damage a second one damage skill delivers pressed on its cooldown: V / (V / 200), the #3081 rule.
OUTPUT_PER_SECOND = 200.0
REFERENCE_CRITICAL_MULTIPLIER = 1.5   # judgement: a critical strike deals 150%

#: Reference uptimes and shares: judgements, except where a comment names a source.
FROM_BEHIND = 0.25
HEAVILY_ARMOURED = 8.0 / 22.0         # derived by `heavily_armoured_share()`; leaving two creatures out is a judgement
#: ROWS THAT KEEP THEIR DAMAGE ALTHOUGH THE SHARE ABOVE MOVED, and at which share. Ruled 2026-12-30: with the Gorge, the
#: Splinterer, the Pallbearer and the Nailer counted the method gives Sundering Arc 304% instead of 306%, and a skill is not
#: rewritten for less than 5%. The same with the Unburied and the Walking Grave, 2026-12-31. At any other share the method's own figure stands again, and the row is asked anew.
KEPT_DAMAGE = {"Sundering Arc": (8.0 / 22.0, 306)}
HEALTH_MISSING = 0.30
ON_A_BURNING_TARGET = 0.50
WALL_IMPACT = 0.20
DIES_WHILE_AFFECTED = 0.50
EXECUTE_SHARE_OF_HITS = 0.25
NAILS_HELD = 2
FERVOUR_HELD = 50.0
CHARGE_HELD = 0.5                     # half the charge, so a ramp from 1 to r deals 1 + (r - 1) / 2
STAGGER_ABOVE_SHARE = 0.5             # a stagger only above a health share lands on half the hits
BLEED_WORTH_OF_MOVEMENT = 1.5         # a bleed deals double while its target moves (`DoT_Bleed`), half the time: judgement
VOID_SPLINTER_CURRENT_HEALTH = 0.75
DEBUFFED_TARGET_SHARE = 0.5           # the share of the player's output on a debuffed target while it lasts

SETUP_SHARE = 1.10
SOFT_CONTROL_SHARE = 1.10
MINION_SHARE = 0.25
ON_KILL_SHARE = 0.10
CURSE_SPREAD_SHARE = 0.10

#: Shape Params keys the method values. Every other key a batch row carries must be in `NO_DAMAGE_VALUE`.
VALUED_KEYS = frozenset({
    "MoreDamageFromBehind", "MoreAgainstHeavilyArmoured", "ArmourIgnored", "CritChanceAgainst", "GroundPercent",
    "Burn", "Ailment", "WallImpactPercent", "KillsBelowPercent", "OnDeath", "ForcedMovement", "Effect", "ArmourRemoved",
    "StunSeconds", "Knockback", "Stagger", "Detonates", "CommandStrike", "RefundsCooldown", "RefundsMana", "SpreadCurses",
    "Requires", "HealthCostPercent", "ScalingSource", "ChargeTime",
    # A LINE OF GROUND ACROSS A STRIKE'S ARC (Molten Cleave, 2026-12-18) is valued by its own area, with the ground:
    # `skill_costs.ground_radius`. The coordinating session ruled on 2026-12-18 that the key is valued, not listed as
    # adding nothing: the line covers 27.9 square metres where 1.5 m alone covers 7.1.
    "GroundAcrossArc",
})

#: Shape Params keys that add no damage value of their own, each with the reason. A key a batch row carries that is in
#: neither this nor `VALUED_KEYS` fails `test_every_key_a_batch_row_carries_is_valued_or_has_a_reason`.
NO_DAMAGE_VALUE: dict[str, str] = {
    "Radius": "part of the spread", "Angle": "part of the spread", "MaxTargets": "part of the spread",
    "Pierce": "part of the spread", "Bounces": "part of the spread", "Count": "part of the spread",
    "Duration": "part of the spread", "Interval": "part of the spread",
    "StrikesAgainAfter": "part of the spread, as a second hit",
    "PullsToLandingPoint": "read with ForcedMovement", "PullsAtDelayStart": "read with ForcedMovement",
    "PullsToStart": "read with ForcedMovement", "PullsNeighboursWithin": "read with ForcedMovement",
    "GroundPullSpeed": "moves enemies; the ground's damage is read with GroundPercent (judgement)",
    "LifeLeech": "health for its user, not damage (judgement)",
    "PullsToFarthest": "read with ForcedMovement",
    "Range": "reach, not damage", "Speed": "travel, not damage",
    "Returns": "the return is how the weapon comes back; it is not counted as a hit (judgement)",
    "PlacesTrap": "how it is delivered", "ArmingSeconds": "how it is delivered", "TriggerRadius": "how it is delivered",
    "LaidAsWire": "how it is delivered", "LaidAhead": "how it is delivered",
    "StunRadius": "read with StunSeconds", "StunTargets": "read with StunSeconds",
    "BlockedDamageWithin": "earned by a block, and as large as the attack blocked: the row's own figure is what the bash "
                           "deals without one (judgement)",
    "RingRadius": "where what it places stands",
    "ConsumeBurn": "read with ScalingSource=Consume", "ChargeBreaksOn": "read with ChargeTime",
    "MinDamagePercent": "the ramp's floor, which is D", "MaxDamagePercent": "the ramp's ceiling, kept in ratio to D",
    "MostMoreDamage": "read with its ScalingSource", "MovingLosesMoreDamage": "read with its ScalingSource",
    "MoreDamagePer": "read with its ScalingSource", "IncreasedDamagePer": "read with its ScalingSource",
    "StaggerAbovePercent": "read with Stagger", "EffectDuration": "read with its Effect",
    "EffectMagnitude": "read with its Effect or its pin", "ForcedMovementDuration": "read with ForcedMovement",
    "ForcedMovementDistance": "read with ForcedMovement", "ArmourRemovedDuration": "read with ArmourRemoved",
    "AilmentChance": "read with Ailment", "AilmentMagnitude": "read with Ailment",
    "OnDeathRange": "read with OnDeath", "BurstPercentOfMaximumHealth": "read with OnDeath=Burst",
    "CritChanceAgainstMax": "read with CritChanceAgainst", "GroundRadius": "read with GroundPercent",
    "GroundDuration": "read with GroundPercent",
    "KillFervour": "a resource, not damage (judgement)",
    "DamageRollMin": "the roll, whose middle is D", "DamageRollMax": "the roll, whose middle is D",
}

#: Ailment rows in `game/Data/StatusEffects.csv`, by the name `Ailment=` uses; `Burn=1` is the burn.
AILMENT_ROWS = {"Burn": "DoT_Burn", "Bleed": "DoT_Bleed", "Poison": "DoT_Poison", "Necrosis": "DoT_Necrosis",
                "VoidSplinter": "DoT_Void_Splinter"}
#: The debuff row an `Effect=Shred` reads its default strength and duration from.
SHRED_ROW = "Debuff_Shred"


@dataclass(frozen=True)
class Figure:
    """One row's figures under the method, and why."""

    name: str
    slot: str
    damage: int
    raw: float
    budget: float
    expected: float
    features: tuple[str, ...]
    roll: tuple[int, int] | None = None
    ramp_max: int | None = None
    held: bool = False

    @property
    def fit(self) -> float:
        """Expected value over budget: 1 when the row fits exactly."""
        return self.expected / self.budget


@dataclass(frozen=True)
class Row:
    """What the method reads of one row."""

    name: str
    slot: str
    shape: str
    params_text: str
    #: The Damage Percent the row states now, or None. Read only for the ratio a ramp keeps.
    stated: float | None = None
    #: The row's Use Time multiplier, or None when it states none (-1, the slot's). Read for a Heavy that is not a trap:
    #: its figure is scaled by its use time over the seconds the cost method gave it (ruled 2026-12-16).
    use_time: float | None = None
    #: The row's weapon type, whose base attacks per second turn a Use Time into seconds.
    weapon: str = ""

    @property
    def params(self) -> dict[str, str]:
        return sc.shape_params(self.params_text)

    @property
    def ramp_ratio(self) -> float | None:
        """A ramp's ceiling over its floor: `MaxDamagePercent` over `MinDamagePercent`, or over the stated figure for a
        row with no floor of its own (Grim Swath's Fervour ceiling). None for a row with no ramp."""
        params = self.params
        ceiling = sc.number(params, "MaxDamagePercent")
        floor = sc.number(params, "MinDamagePercent") or (self.stated or 0.0)
        return ceiling / floor if ceiling and floor else None


@dataclass
class Terms:
    """Every term of the equation for one row."""

    spread: float
    area: float
    k: float = 1.0
    uc: float = 1.0
    c: float = 1.0
    g: float = 0.0
    a: float = 0.0
    b: float = 0.0
    m_share: float = 0.0
    features: list[str] = field(default_factory=list)

    def solve(self, budget: float) -> float:
        """D, unrounded."""
        return (budget - self.a - self.b - self.m_share * budget / self.k) / (self.uc * (self.spread * self.c + self.g))

    def expected(self, damage: float, budget: float) -> float:
        """The expected value of one use at D."""
        return self.uc * damage * (self.spread * self.c + self.g) + self.a + self.b + self.m_share * budget / self.k


def status_rows(path: pathlib.Path = STATUS_EFFECTS_CSV) -> dict[str, dict[str, str]]:
    with path.open(encoding="utf-8", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


def slot_rows(path: pathlib.Path = SKILL_SLOTS_CSV) -> dict[str, dict[str, str]]:
    with path.open(encoding="utf-8", newline="") as handle:
        return {row["Slot"]: row for row in csv.DictReader(handle)}


def csv_rows(path: pathlib.Path = WEAPON_SKILLS_CSV) -> list[Row]:
    """Every named row, in the file's order, which is the sheet's."""
    with path.open(encoding="utf-8", newline="") as handle:
        return [Row(r["SkillName"], r["Slot"], r["Shape"], r["ShapeParams"],
                    float(r["DamagePercent"]) if float(r["DamagePercent"]) >= 0.0 else None,
                    float(r["UseTime"]) if float(r.get("UseTime") or -1.0) > 0.0 else None, r["WeaponType"])
                for r in csv.DictReader(handle) if r["SkillName"].strip()]


def spread(shape: str, params: dict[str, str]) -> tuple[float, float]:
    """(hits, area) of one use: the cost method's counting, with a bounce counted as a pierce is."""
    count, duration, interval = sc.number(params, "Count"), sc.number(params, "Duration"), sc.number(params, "Interval")
    if count > 0.0:
        hits = count
    elif duration > 0.0 and interval > 0.0 and shape == "Strike":
        hits = 1.0 + math.floor(duration / interval + 1.0e-3)
    elif duration > 0.0 and interval > 0.0:
        hits = duration / interval
    elif sc.number(params, "StrikesAgainAfter") > 0.0:
        hits = 2.0  # the same blow again, as `skill_costs.value_of` counts it
    else:
        hits = 1.0
    area = sc.area_factor(sc.number(params, "Radius"), sc.number(params, "Angle", 360.0) or 360.0)
    passes = min(sc.number(params, "Pierce") + sc.number(params, "Bounces"), sc.PIERCE_COUNTED_AT_MOST)
    area *= 1.0 + sc.PIERCE_SHARE * passes
    if sc.number(params, "MaxTargets") == 1.0:
        area = 1.0
    return hits, area


def is_charged(params: dict[str, str]) -> bool:
    return sc.number(params, "ChargeTime") > 0.0 and sc.number(params, "MinDamagePercent") > 0.0


def setup_share(params: dict[str, str]) -> float:
    """K: a setup requirement, a health cost, or a charge held standing still."""
    needs = bool(params.get("Requires")) or sc.number(params, "HealthCostPercent") > 0.0 or is_charged(params)
    return SETUP_SHARE if needs else 1.0


def budget_before_scale(slot: str, shape: str, params: dict[str, str], slot_percent: float) -> float:
    """slot% x (S / S_mid) ** 0.5 x K: a row's budget without its slot's lambda."""
    hits, area = spread(shape, params)
    return slot_percent * (hits * area / S_MID[slot]) ** 0.5 * setup_share(params)


def cost_value(slot: str, shape: str, params: dict[str, str], slot_percent: float) -> float:
    """What a batch row's mana and cooldown are priced from: its budget, held to #3081's average (ruled Q3)."""
    return budget_before_scale(slot, shape, params, slot_percent) * COST_SCALE[slot]


def in_batch(slot: str, shape: str) -> bool:
    return slot in BATCH_SLOTS and shape in HITTING_SHAPES


def armour_reduction(armour: float) -> float:
    return armour / (armour + ARMOUR_CONSTANT_PER_TIER * REFERENCE_TIER)


def ailment_value(status: dict[str, dict[str, str]], kind: str, cooldown: float, magnitude: float,
                  chance: float) -> float:
    """What one application adds, in percent of weapon damage, as the only source of that ailment on its target.

    One stack, refreshed (`StatusEffects.csv`, "One stack only"): pressed every `cooldown` seconds, a skill keeps the
    ailment up and adds the ticks between its presses, at most the ailment's duration."""
    row = status[AILMENT_ROWS[kind]]
    seconds = min(float(row["DurationSeconds"]), cooldown)
    if kind == "VoidSplinter":
        per_second = float(row["PercentOfCurrentHealth"]) / 100.0 * REFERENCE_ELITE_HEALTH * VOID_SPLINTER_CURRENT_HEALTH
    else:
        per_second = float(row["FlatDamagePerTick"])
    if kind == "Bleed":
        seconds *= BLEED_WORTH_OF_MOVEMENT
    return 100.0 * per_second * seconds * magnitude * chance / REFERENCE_HIT


def damage_taken_value(more_percent: float, seconds: float, targets: float) -> float:
    """A debuff raising the damage its target takes: what the player deals to it while it lasts, times the rise."""
    return more_percent / 100.0 * seconds * OUTPUT_PER_SECOND * DEBUFFED_TARGET_SHARE * targets


def terms(row: Row, cooldown: float, status: dict[str, dict[str, str]]) -> Terms:
    """Every term of the equation for one row, and the names of the features that moved it."""
    shape, params, ratio = row.shape, row.params, row.ramp_ratio
    hits, area = spread(shape, params)
    t = Terms(spread=hits * area, area=area, k=setup_share(params))
    why = t.features
    if t.k > 1.0:
        why.append("setup or self cost")
    effects = [effect.strip() for effect in params.get("Effect", "").split(",") if effect.strip()]
    source = params.get("ScalingSource", "")

    # CONDITIONALS, C.
    if sc.number(params, "MoreDamageFromBehind"):
        t.c *= 1.0 + sc.number(params, "MoreDamageFromBehind") / 100.0 * FROM_BEHIND
        why.append("from behind")
    if sc.number(params, "MoreAgainstHeavilyArmoured"):
        t.c *= 1.0 + sc.number(params, "MoreAgainstHeavilyArmoured") / 100.0 * HEAVILY_ARMOURED
        why.append("against the heavily armoured")
    if source == "HealthMissing":
        bonus = sc.number(params, "IncreasedDamagePer") * HEALTH_MISSING
        t.c *= (1.0 + REFERENCE_INCREASED + bonus) / (1.0 + REFERENCE_INCREASED)
        why.append("health missing")
    if source == "Consume":
        t.c *= 1.0 + sc.number(params, "MoreDamagePer") / 100.0 * ON_A_BURNING_TARGET
        why.append("consumes a burn")
    if source == "Bounce":
        targets = int(1 + sc.number(params, "Bounces"))
        average = sum(sc.number(params, "IncreasedDamagePer") / 100.0 * k for k in range(targets)) / targets
        t.c *= (1.0 + REFERENCE_INCREASED + average) / (1.0 + REFERENCE_INCREASED)
        why.append("more per bounce")
    if source == "Pierced":
        # A SHOT THAT STRIKES EACH ENEMY HARDER THAN THE ONE BEFORE: Lance of Nothing, 2026-12-21. The spread counts
        # the enemy first struck and `PIERCE_COUNTED_AT_MOST` more, so the average is over those: five enemies at 20%
        # each take 1.4 times what the first takes.
        struck = int(1 + min(sc.number(params, "Pierce"), sc.PIERCE_COUNTED_AT_MOST))
        t.c *= sum(1.0 + sc.number(params, "MoreDamagePer") / 100.0 * k for k in range(struck)) / struck
        why.append("more per enemy passed")
    if source == "Fervour":
        bonus = 1.0 + sc.number(params, "MoreDamagePer") / 100.0 * FERVOUR_HELD
        t.c *= min(bonus, ratio) if ratio else bonus
        why.append("Fervour held")
    if is_charged(params) and ratio:
        t.c *= 1.0 + (ratio - 1.0) * CHARGE_HELD
        why.append("charged")
    if sc.number(params, "ArmourIgnored"):
        kept = REFERENCE_ARMOUR * (1.0 - sc.number(params, "ArmourIgnored") / 100.0)
        t.c *= (1.0 - armour_reduction(kept)) / (1.0 - armour_reduction(REFERENCE_ARMOUR))
        why.append("ignores armour")
    if sc.number(params, "CritChanceAgainst"):
        chance = sc.number(params, "CritChanceAgainst") * NAILS_HELD
        if sc.number(params, "CritChanceAgainstMax"):
            chance = min(chance, sc.number(params, "CritChanceAgainstMax"))
        t.c *= 1.0 + chance / 100.0 * (REFERENCE_CRITICAL_MULTIPLIER - 1.0)
        why.append("critical chance per nail")

    # GROUND, G.
    if sc.number(params, "GroundPercent"):
        t.g = (sc.number(params, "GroundPercent") / 100.0 * sc.number(params, "GroundDuration")
               * sc.area_factor(sc.ground_radius(params)) * sc.GROUND_OCCUPANCY)
        why.append("ground")

    # AILMENTS AND OTHER ADDED DAMAGE, A.
    kind = "Burn" if params.get("Burn") else params.get("Ailment", "")
    if kind:
        magnitude = sc.number(params, "AilmentMagnitude", 1.0) or 1.0
        chance = (sc.number(params, "AilmentChance", 100.0) or 100.0) / 100.0
        t.a += ailment_value(status, kind, cooldown, magnitude, chance) * area
        why.append(kind)
    if sc.number(params, "WallImpactPercent"):
        t.a += sc.number(params, "WallImpactPercent") * WALL_IMPACT
        why.append("wall impact")
    if sc.number(params, "KillsBelowPercent"):
        t.a += (sc.number(params, "KillsBelowPercent") * REFERENCE_ELITE_HEALTH / REFERENCE_HIT
                * area * EXECUTE_SHARE_OF_HITS)
        why.append("execute")
    if params.get("OnDeath") == "Burst":
        t.a += (sc.number(params, "BurstPercentOfMaximumHealth") * REFERENCE_ELITE_HEALTH / REFERENCE_HIT
                * sc.area_factor(sc.number(params, "OnDeathRange")) * DIES_WHILE_AFFECTED)
        why.append("death burst")

    # DEBUFFS RAISING THE DAMAGE TAKEN, B.
    if params.get("ForcedMovement", "").startswith("Pin") and sc.number(params, "EffectMagnitude"):
        t.b += damage_taken_value(sc.number(params, "EffectMagnitude"),
                                  sc.number(params, "ForcedMovementDuration"), area)
        why.append("a pinned target takes more")
    if "Shred" in effects:
        row = status[SHRED_ROW]
        t.b += damage_taken_value(sc.number(params, "EffectMagnitude") or float(row["Strength"]),
                                  sc.number(params, "EffectDuration") or float(row["DurationSeconds"]), area)
        why.append("Shred")
    if sc.number(params, "ArmourRemoved"):
        removed = REFERENCE_ARMOUR * (1.0 - sc.number(params, "ArmourRemoved") / 100.0)
        rise = (1.0 - armour_reduction(removed)) / (1.0 - armour_reduction(REFERENCE_ARMOUR)) - 1.0
        t.b += damage_taken_value(100.0 * rise, sc.number(params, "ArmourRemovedDuration"), area)
        why.append("armour removed")

    # CONTROL, Uc.
    hard = (bool(params.get("ForcedMovement")) or sc.number(params, "StunSeconds") > 0.0
            or sc.number(params, "Knockback") > 0.0 or "Stun" in effects)
    if hard or sc.number(params, "Stagger") > 0.0:
        share = sc.CONTROL_SHARE - 1.0
        if not hard and sc.number(params, "StaggerAbovePercent"):
            share *= STAGGER_ABOVE_SHARE
        t.uc = 1.0 + share
        why.append("control")
    if "Cripple" in effects or "Weaken" in effects:
        t.uc *= SOFT_CONTROL_SHARE
        why.append("Cripple or Weaken")

    # MINIONS, KILLS AND CURSES, M: a share of the budget.
    if params.get("Detonates") or params.get("CommandStrike"):
        t.m_share += MINION_SHARE
        why.append("minions")
    if params.get("RefundsCooldown") or params.get("RefundsMana") or params.get("OnDeath") == "Leap":
        t.m_share += ON_KILL_SHARE
        why.append("refund or leap on a kill")
    if params.get("SpreadCurses"):
        t.m_share += CURSE_SPREAD_SHARE
        why.append("copies curses")
    return t


def cooldown_of(row: Row, slot_percent: dict[str, float]) -> float:
    """The cooldown the cost method gives the row, over which an ailment's ticks are counted. It does not depend on D."""
    price = sc.price(row.name, row.slot, row.shape, None, row.params_text, slot_percent)
    return price.cooldown if price is not None else 0.0


def use_time_factor(row: Row, slot_percent: dict[str, float]) -> float:
    """What a row's budget is multiplied by for the time one use takes: its Use Time multiplier over the seconds the
    cost method gave it as a cooldown before 2026-12-16 (`cooldown_of`; Mercy Stroke's priced 1.5, not its ruled 4).
    1 for a row stating no Use Time. A HEAVY TRAP is scaled too since the owner's "Players shouldn't have to test and
    figure out every little thing" (2026-12-16), over the cooldown the method gives it as a damage row and not its ruled
    trap figure, as Mercy Stroke's is over its priced 1.5 s and not its ruled 4 s."""
    if row.use_time is None:
        return 1.0
    price = sc.price(row.name, row.slot, row.shape, None, row.params_text, slot_percent, trap_figures=False)
    return row.use_time / (price.cooldown if price is not None else 0.0)


def basic_swings_budget(row: Row, slot_percent: dict[str, float]) -> float:
    """What a Heavy row's budget gains for the basic swings its old cooldown left room for: U x (C - 1) x B / C, where
    U is its Use Time multiplier, C the seconds the cost method gave it as a cooldown (`use_time_factor`'s), and B the
    basic attack's figure (the Basic slot's Damage Percent, 100), one swing a second at a weapon speed of 1.0. Nought
    for a row stating no Use Time, or whose C is 1 second or less.

    WHY. Before 2026-12-16 a Heavy took one swing and its cooldown left C - 1 seconds in which the basic attack swung.
    With no cooldown a held Heavy takes all the time, so the coordinating session's correction of ruling B gives a use
    those swings too: the character's damage per second at a weapon speed of 1.0 stays what it was, not only the
    Heavy's. ADDED TO THE BUDGET, the expected value of one use, and not to the Damage Percent: a basic swing is worth
    B against one target, so an area Heavy is not given the swing once per target it reaches. A judgement; for a Heavy
    striking one target the two are the same."""
    if row.use_time is None:
        return 0.0
    price = sc.price(row.name, row.slot, row.shape, None, row.params_text, slot_percent, trap_figures=False)
    seconds = price.cooldown if price is not None else 0.0
    if seconds <= 1.0:
        return 0.0
    return row.use_time * (seconds - 1.0) * slot_percent[BASIC_SLOT] / seconds


def seconds_between_uses(row: Row, slot_percent: dict[str, float], rates: dict[str, float]) -> float:
    """The seconds an ailment's ticks are counted over: the cooldown, or for a row priced by its use time, that time at
    its weapon's base speed, Use Time / attacks per second. The second is a judgement, ruled 2026-12-16: a held Heavy
    repeats once per use time, so that is how long one application is kept up alone."""
    if row.use_time is None:
        return cooldown_of(row, slot_percent)
    return row.use_time / rates[row.weapon]


def figures(rows: list[Row], slot: str, slots: dict[str, dict[str, str]] | None = None,
            status: dict[str, dict[str, str]] | None = None) -> dict[str, Figure]:
    """Every in-scope row of `slot`, by name. `rows` in the sheet's order, which the tie-break follows."""
    slots = slots if slots is not None else slot_rows()
    status = status if status is not None else status_rows()
    slot_percent = {name: float(row["DamagePercent"]) for name, row in slots.items()}
    percent = slot_percent[slot]
    lowest, highest = float(slots[slot]["DamageLowest"]), float(slots[slot]["DamageHighest"])
    mine = [row for row in rows if row.slot == slot and row.shape in HITTING_SHAPES]
    timed = any(row.use_time is not None for row in mine)
    rates = sc.weapon_attacks_per_second() if timed else {}
    found = {row.name: terms(row, seconds_between_uses(row, slot_percent, rates), status) for row in mine}
    before = {row.name: budget_before_scale(slot, row.shape, row.params, percent) for row in mine}
    factor = {row.name: use_time_factor(row, slot_percent) for row in mine}
    swings = {row.name: basic_swings_budget(row, slot_percent) for row in mine}

    def unrounded(scale: float) -> dict[str, float]:
        return {name: found[name].solve(scale * before[name] * factor[name] + swings[name]) for name in found}

    # LAMBDA (ruled Q1): the slot's median figure is the slot's own. PINNED for a slot whose rows state a Use Time
    # (`PINNED_SCALE`), so the use-time factor is not solved away.
    if timed and slot in PINNED_SCALE:
        scale = PINNED_SCALE[slot]
    else:
        low, high = 0.25, 4.0
        for _ in range(80):
            middle = (low + high) / 2.0
            if statistics.median(unrounded(middle).values()) < percent:
                low = middle
            else:
                high = middle
        scale = (low + high) / 2.0
    raw = unrounded(scale)

    taken: dict[int, str] = {}
    result: dict[str, Figure] = {}
    for row in mine:
        wanted = int(math.floor(raw[row.name] + 0.5))
        at_share, kept = KEPT_DAMAGE.get(row.name, (None, wanted))
        if at_share == HEAVILY_ARMOURED:
            wanted = kept
        held = wanted < lowest or wanted > highest
        damage = int(max(lowest, min(highest, wanted)))
        if damage in taken and taken[damage] != row.params_text:
            for step in range(1, 1000):
                free = [candidate for candidate in (damage - step, damage + step)
                        if lowest <= candidate <= highest
                        and (candidate not in taken or taken[candidate] == row.params_text)]
                if free:
                    damage = free[0]
                    break
        taken.setdefault(damage, row.params_text)
        params = row.params
        roll = None
        if "DamageRollMin" in params:
            least, most = sc.number(params, "DamageRollMin"), sc.number(params, "DamageRollMax")
            middle = (least + most) / 2.0
            roll = (int(math.floor(damage * least / middle + 0.5)), int(math.floor(damage * most / middle + 0.5)))
        ramp = int(math.floor(damage * row.ramp_ratio + 0.5)) if row.ramp_ratio else None
        budget = scale * before[row.name] * factor[row.name] + swings[row.name]
        result[row.name] = Figure(row.name, slot, damage, raw[row.name], budget,
                                  found[row.name].expected(damage, budget), tuple(found[row.name].features),
                                  roll, ramp, held)
    return result


def scale_of(rows: list[Row], slot: str) -> float:
    """lambda for a slot, read back from its figures."""
    one = next(iter(figures(rows, slot).values()))
    slots = slot_rows()
    row = next(r for r in rows if r.name == one.name)
    slot_percent = {name: float(found["DamagePercent"]) for name, found in slots.items()}
    return (one.budget - basic_swings_budget(row, slot_percent)) / (
        budget_before_scale(slot, row.shape, row.params, float(slots[slot]["DamagePercent"]))
        * use_time_factor(row, slot_percent))


#: Creatures no build the owner plays has yet; each is counted once its body is in the game.
WAIT_FOR_THEIR_BODIES = ("Angler",)


def heavily_armoured_share(path: pathlib.Path = ENEMY_ARCHETYPES_CSV) -> float:
    """The share of the floor's creatures that are heavily armoured: `ArmorShare` above 1.0, as
    `UCataclysmEnemyStrength::IsHeavilyArmoured` reads it, leaving out Baseline (a reading reference) and the
    Gatekeeper (the boss guard), a judgement. The Void's Rift Duelist and Voidling joined on 2026-12-22, which moved the share
    from 5/14 to 5/16. THOSE THAT WAIT FOR THEIR BODIES ARE LEFT OUT, because no build the owner plays has them before.
    The Gorge, the Splinterer, the Pallbearer and the Nailer have theirs since 2026-12-30, which moved it to 7/20: two of the
    four are heavily armoured. The Unburied and the Walking Grave since 2026-12-31: 8/22, with the Grave. `KEPT_DAMAGE` says what became of Sundering Arc."""
    with path.open(encoding="utf-8", newline="") as handle:
        rows = [row for row in csv.DictReader(handle)
                if row["Name"] not in ("Baseline", "Gatekeeper", *WAIT_FOR_THEIR_BODIES)]
    return sum(1 for row in rows if float(row["ArmorShare"]) > 1.0) / len(rows)


if __name__ == "__main__":
    for batch in BATCH_SLOTS:
        for figure in sorted(figures(csv_rows(), batch).values(), key=lambda f: -f.damage):
            extra = f" roll {figure.roll}" if figure.roll else f" ramp to {figure.ramp_max}" if figure.ramp_max else ""
            print(f"{figure.name:22} {figure.damage:4d}{extra}  fit {figure.fit:.3f}  {', '.join(figure.features)}")
