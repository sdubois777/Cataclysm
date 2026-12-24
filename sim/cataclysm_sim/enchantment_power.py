"""What enchantments add to the tier 8 reference character, drawn the way the game draws them.

WHAT THIS IS FOR. The project owner chose on 2026-12-09 that an item holds 4 affixes plus up to 4 enchantments, where
today an enchantment takes an affix's place (`affixes.RARITY_COMPOSITION`). Creature health and damage were fitted to
the reference character (`reference_build.py`), which carries no enchantments. This measures how far adding them moves
the two figures that fit was made against, before the shape is built:

* DAMAGE PER NON-CRITICAL HIT (`player_damage.damage_per_hit`). Creature health was fitted to it, within 5%.
* EFFECTIVE HEALTH against a creature's hit: health over the share of the hit that lands. Creature damage was fitted to
  it, stated as hits to kill (the Gatekeeper in 2, an Imp in 60). The 5% alarm line on it is a JUDGEMENT, accepted by
  the coordinating session on 2026-12-09, not a stated tolerance.

THE POOL IS READ FROM `game/Data/`, the only copy of it: `EnchantmentsPositive.csv`, `EnchantmentsNegative.csv` and
`EnchantmentEffects.csv`. This is the one module of the package that reads a game file, and nothing in the day loop
imports it; `sim/analyse_enchantment_slots.py` and its tests do.

THE DRAW MIRRORS `UCataclysmDropRoll::RollEnchantments`, with two simplifications, each stated where it is made:
pairs on one piece are drawn independently (the game never repeats a row on a piece), and every effect takes the
midpoint of its range (a drop's roll is uniform, so the midpoint is the expected value).

WHAT IS COUNTED. Each effect row is one of four classes, and an enchantment takes the least modelled class of its
rows:

* EXACT: an unconditioned stat row on a stat the two figures read.
* SCOPED: a stat row whose `RequiredTags` must match the measured hit's tags. It counts in full when they match and
  as nothing when they do not. A defensive stat's required tags never match, because the game scopes them to the
  skill in the character's own hand and the character is being hit (`CataclysmDamageCalculation.cpp`).
* UPTIME: a stat row with a condition, a scale or a period. Its value is multiplied by an uptime from `UPTIME`, a
  stated table of judgements, and every result is also given with every uptime at 0 and at 1.
* ZERO: everything else, counted as nothing: actions, delivery changes, minion and utility stats, a scale with no
  stated maximum, and a stat neither figure reads. Its share of the drawn weight is printed first on every result,
  because it is the size of what this does not measure.

Sets are left out of this pass and their share is printed: a set gives its bonus only when worn whole.
"""
from __future__ import annotations

import csv
import functools
import math
import pathlib
from collections import Counter, defaultdict
from dataclasses import dataclass, replace

from . import affixes as af
from . import damage as dmg
from . import enemy_stats as es
from . import loot
from . import player_damage as pd
from . import reference_build as rb
from .character import DAMAGE_TYPES, Character, Gear, More, tag_matches
from .classes import DEMONIC_CLASSES

DATA_DIR = pathlib.Path(__file__).resolve().parents[2] / "game" / "Data"

TIER = 8

# --------------------------------------------------------------------------
# The draw's constants, mirrored from `CataclysmDropRoll.h`. `tests/test_enchantment_power.py` reads the header and
# fails if they move.
# --------------------------------------------------------------------------

#: `EnchantmentDrawWeight`: a weight BAND's relative frequency. Weight 1 is the rarest and strongest.
BAND_ODDS: dict[int, float] = {1: 1.0, 2: 4.0, 3: 16.0, 4: 64.0}
#: `FavouredSkillEnchantmentWeight`: a skill or aura row the item favours, inside its band.
FAVOURED_SKILL_WEIGHT = 4.0
#: `UnheldSkillEnchantmentWeight`: any other skill or aura row, on a ring. On a weapon such a row weighs nothing.
UNHELD_SKILL_WEIGHT = 1.0 / 32.0

# --------------------------------------------------------------------------
# The reference character, as the draw and the classifier see it. Each is a judgement.
# --------------------------------------------------------------------------

#: The held weapon and the damage type it carries, which decide what a weapon and a ring favour. The reference build
#: holds a Greatsword (`reference_build.BASES`) and is a Ravager, a Demonic class; that the weapon carries Demonic is
#: a judgement.
FAVOURED: tuple[tuple[str, str], ...] = (("Item.Weapon.Greatsword", "Demonic"),)

#: The measured hit is the basic attack (`player_damage.damage_per_hit` uses `BASIC_ATTACK_SLOT`). A Greatsword's
#: basic attack is a melee strike (`affixes.py`, "Greatsword": "Strike"). A skill-specific row names another slot
#: (Heavy, Special and so on), so it never scopes onto this hit, which is the judgement that matters most for them.
HIT_TAGS: frozenset[str] = frozenset({"Slot.Basic", "Type.Melee", "Type.Strike", "Item.Weapon.Greatsword",
                                      "Element.Demonic"})

#: Each piece's slot, in `reference_build.BASES` order: one weapon, eight rings and nine others.
PIECE_SLOTS: tuple[str, ...] = tuple(af.base_named(name).slot for name in rb.BASES)

#: The affixes the build holds and the places it leaves empty (`reference_build.LAYOUT`).
AFFIX_COUNTS: dict[str, int] = {**rb.PREFIX_SPEND, **rb.SUFFIX_SPEND, rb.RESISTANCE_TOKEN: rb.RESISTANCE_AFFIXES}
AFFIXES_HELD = sum(AFFIX_COUNTS.values())
EMPTY_PLACES = rb.EMPTY_SUFFIX_SLOTS

# --------------------------------------------------------------------------
# Uptimes. EVERY NUMBER HERE IS A JUDGEMENT, made for a melee Greatsword fighting a pack; none is measured.
# --------------------------------------------------------------------------

#: The share of the fight a condition holds, by the condition's name in `EnchantmentEffects.csv`. A condition not
#: listed takes `DEFAULT_UPTIME`.
UPTIME: dict[str, float] = {
    "health_below": 0.2,            # low health is a short, dangerous part of a fight
    "health_above": 0.7,
    "health_at_or_above": 0.7,
    "target_health_below": 0.4,     # most of a kill is spent above half health
    "while_moving": 0.3,
    "while_stationary": 0.4,
    "stationary_for_seconds": 0.3,
    "moved_within_seconds": 0.5,
    "target_is_boss": 0.1,          # a boss is a small part of a floor
    "opponent_is_boss": 0.1,
    "target_is_not_boss": 0.9,
    "hit_is_melee_attack": 0.5,     # half of what strikes the character is melee
    "hit_is_spell": 0.3,
    "hit_is_ranged_attack": 0.3,
    "target_within_metres": 0.9,    # a melee character stands close
    "opponent_within_metres": 0.9,
    "target_not_yet_struck_by_you": 0.5,   # the first of the two hits the damage target is stated in
    "target_is_staggered": 0.2,
    "opponent_is_staggered": 0.2,
    "target_carries_any_debuff": 0.5,
    "target_carries_a_dot": 0.5,
    "while_channelling": 0.0,       # the basic attack is not channelled
    "channelling_for_under_seconds": 0.0,
}
DEFAULT_UPTIME = 0.5
#: The share of a stacking row's stated maximum held on average.
STACK_UPTIME = 0.5

# --------------------------------------------------------------------------
# What the two figures read
# --------------------------------------------------------------------------

RESISTANCE_STATS = frozenset(f"resistance_{d.lower()}" for d in DAMAGE_TYPES)
#: Stats the measured hit reads. `spell_damage` is read and is worth nothing to an attack.
OFFENCE_STATS = frozenset({"attack_damage", "spell_damage", "crit_chance", "crit_multiplier", "attack_speed"})
#: Stats the defender reads. `damage_taken` multiplies what lands after mitigation.
DEFENCE_STATS = frozenset({"max_health", "max_energy_shield", "armor", "evasion", "block_chance", "damage_reduction",
                           "damage_taken"}) | RESISTANCE_STATS
MODELLED_STATS = OFFENCE_STATS | DEFENCE_STATS
KINDS = frozenset({"flat", "increased", "more", "removed"})

CLASSES = ("exact", "scoped", "uptime", "zero")
_RANK = {name: rank for rank, name in enumerate(CLASSES)}


# --------------------------------------------------------------------------
# The rows
# --------------------------------------------------------------------------

@dataclass(frozen=True)
class Effect:
    stat: str
    kind: str
    low: float
    high: float
    required: tuple[str, ...]
    condition: str
    scale: str
    scale_max_steps: int
    action: str
    every_seconds: float
    every_nth: int
    stack_seconds: float

    @property
    def midpoint(self) -> float:
        return (self.low + self.high) / 2.0


@dataclass(frozen=True)
class Row:
    name: str
    text: str
    weight: int
    tags: tuple[str, ...]
    negative: bool
    set_id: int
    is_set: bool
    effects: tuple[Effect, ...]


@dataclass(frozen=True)
class Pool:
    positives: tuple[Row, ...]
    negatives: tuple[Row, ...]


def _number(text: str) -> float:
    return float(text) if text.strip() else 0.0


def _tags(text: str) -> tuple[str, ...]:
    return tuple(t.strip() for t in text.split(",") if t.strip())


@functools.lru_cache(maxsize=4)
def load_pool(data_dir: pathlib.Path = DATA_DIR) -> Pool:
    """Both enchantment tables with their effect rows. Raises if `game/Data/` is not beside `sim/`."""
    effects: dict[str, list[Effect]] = defaultdict(list)
    with open(data_dir / "EnchantmentEffects.csv", encoding="utf-8", newline="") as handle:
        for raw in csv.DictReader(handle):
            effects[raw["Enchantment"]].append(Effect(
                stat=raw["Stat"].strip(), kind=raw["ValueKind"].strip(), low=_number(raw["ValueLow"]),
                high=_number(raw["ValueHigh"]), required=_tags(raw["RequiredTags"]),
                condition=raw["Condition"].strip(), scale=raw["Scale"].strip(),
                scale_max_steps=int(_number(raw["ScaleMaxSteps"])), action=raw["Action"].strip(),
                every_seconds=_number(raw["EverySeconds"]), every_nth=int(_number(raw["EveryNth"])),
                stack_seconds=_number(raw["StackSeconds"])))

    def table(name: str) -> tuple[Row, ...]:
        rows = []
        with open(data_dir / name, encoding="utf-8", errors="replace", newline="") as handle:
            for raw in csv.DictReader(handle):
                # NO DROP OFFERS ONE WHOSE PICTURE IS NOT IN THE GAME YET (`FCataclysmEnchantmentRow::WaitsForItsLook`).
                if raw["WaitsForItsLook"].strip().lower() == "true":
                    continue
                rows.append(Row(
                    name=raw["Name"], text=raw["Effect"], weight=round(_number(raw["Weight"])),
                    tags=_tags(raw["Tags"]), negative=raw["IsNegative"].strip().lower() == "true",
                    set_id=int(_number(raw["SetId"])), is_set=raw["EnchantmentType"].strip().lower() == "set",
                    effects=tuple(effects.get(raw["Name"], ()))))
        return tuple(rows)

    return Pool(table("EnchantmentsPositive.csv"), table("EnchantmentsNegative.csv"))


# --------------------------------------------------------------------------
# Which rows a piece can draw, mirrored from `UCataclysmDropRoll`
# --------------------------------------------------------------------------

def suits_slot(row: Row, slot: str) -> bool:
    """`EnchantmentSuitsSlot`: a row naming `Item.Slot.` tags suits only those slots; one naming none suits all."""
    named = [t[len("Item.Slot."):] for t in row.tags if t.lower().startswith("item.slot.")]
    return not named or any(s.lower() == slot.lower() for s in named)


def scope_of(row: Row) -> tuple[str, str, str]:
    """`EnchantmentScopeOf`: ("skill", weapon tag, type), ("aura", "", type) or ("generic", "", "")."""
    weapons = [t for t in row.tags if t.startswith("Item.Weapon.")]
    elements = [t[len("Element."):] for t in row.tags if t.startswith("Element.")]
    slots = [t for t in row.tags if t.startswith("Slot.")]
    if len(elements) != 1 or len(slots) != 1:
        return ("generic", "", "")
    aura = slots[0].lower() == "slot.aura"
    if len(weapons) == 1 and not aura:
        return ("skill", weapons[0], elements[0])
    if not weapons and aura:
        return ("aura", "", elements[0])
    return ("generic", "", "")


def weight_on(row: Row, slot: str, favoured: tuple[tuple[str, str], ...] = FAVOURED) -> float:
    """`EnchantmentRowWeightOn`: a row's weight inside its band on this slot; 0 means it cannot be drawn there."""
    if not suits_slot(row, slot):
        return 0.0
    scope, weapon_tag, damage_type = scope_of(row)
    if scope == "generic":
        return 1.0
    weapon, ring = slot.lower() == "weapon", slot.lower() == "ring"
    if not (weapon or ring):
        return 0.0
    for held_tag, held_type in favoured:
        if held_type.lower() == damage_type.lower() and (scope == "aura" or held_tag.lower() == weapon_tag.lower()):
            return FAVOURED_SKILL_WEIGHT
    return UNHELD_SKILL_WEIGHT if ring else 0.0


def sets_offered(pool: Pool, slot: str) -> int:
    """`EnchantmentSetsFor`: set numbers with a positive and a negative row that suit the slot."""
    with_positive = {r.set_id for r in pool.positives if r.set_id > 0 and suits_slot(r, slot)}
    with_negative = {r.set_id for r in pool.negatives if r.set_id > 0 and suits_slot(r, slot)}
    return len(with_positive & with_negative)


def every_set(pool: Pool) -> int:
    """`EveryEnchantmentSet`: set numbers with a positive and a negative row, whatever slot they suit."""
    with_positive = {r.set_id for r in pool.positives if r.set_id > 0}
    with_negative = {r.set_id for r in pool.negatives if r.set_id > 0}
    return len(with_positive & with_negative)


def rows_per_band(rows: tuple[Row, ...], set_options: int = 0) -> dict[int, int]:
    """`EnchantmentRowsPerBand`: the rows the whole table writes at each weight that a draw can price, sets aside, with
    `set_options` added to weight 1 because a set is drawn as one weight 1 option. One figure for every slot."""
    out = {band: 0 for band in BAND_ODDS}
    out[min(BAND_ODDS)] += max(0, set_options)
    for row in rows:
        if not row.is_set and row.weight in BAND_ODDS:
            out[row.weight] += 1
    return out


def row_draw_weight(row: Row, slot: str, per_band: dict[int, int],
                    favoured: tuple[tuple[str, str], ...] = FAVOURED) -> float:
    """`EnchantmentRowDrawWeight`: the band's frequency shared over the table's rows at that band, times what the slot
    and the item give the row (`weight_on`). 0 when it cannot be drawn there."""
    if row.is_set or row.weight not in BAND_ODDS or not per_band.get(row.weight):
        return 0.0
    return BAND_ODDS[row.weight] / per_band[row.weight] * weight_on(row, slot, favoured)


# --------------------------------------------------------------------------
# One effect row's worth to the reference character
# --------------------------------------------------------------------------

@dataclass(frozen=True)
class Uptimes:
    """How conditional rows are counted: the stated table, or every condition at one fixed value."""
    fixed: float | None = None

    def of(self, effect: Effect) -> float:
        if self.fixed is not None:
            return self.fixed
        if effect.every_nth > 0:
            return 1.0 / effect.every_nth
        if effect.every_seconds > 0 and effect.stack_seconds > 0:
            return min(1.0, effect.stack_seconds / effect.every_seconds)
        if effect.condition:
            return UPTIME.get(effect.condition, DEFAULT_UPTIME)
        return DEFAULT_UPTIME


STATED = Uptimes()
NEVER = Uptimes(0.0)
ALWAYS = Uptimes(1.0)


def effect_class(effect: Effect) -> str:
    if effect.action or effect.stat not in MODELLED_STATS or effect.kind not in KINDS:
        return "zero"
    if effect.scale and effect.scale_max_steps <= 0:
        return "zero"
    if effect.condition or effect.scale or effect.every_seconds > 0 or effect.every_nth > 0:
        return "uptime"
    if effect.required:
        return "scoped"
    return "exact"


def row_class(row: Row) -> str:
    """The least modelled class among the row's effects; a row with none is ZERO."""
    if not row.effects:
        return "zero"
    return max((effect_class(e) for e in row.effects), key=_RANK.__getitem__)


def _applies(effect: Effect) -> bool:
    if not effect.required:
        return True
    if effect.stat in DEFENCE_STATS:
        return False
    return all(tag_matches(required, HIT_TAGS) for required in effect.required)


Contribution = dict[tuple[str, str], float]


def contribution(row: Row, uptimes: Uptimes = STATED) -> Contribution:
    """What one row adds, keyed by (stat, kind). Flat is in the stat's units; increased and more are fractions.

    "removed" ("you have no evasion") is a more of minus one. A row's more multipliers on one stat add rather than
    multiply, which is exact for one and close for two small ones.
    """
    out: Contribution = Counter()
    for effect in row.effects:
        if effect_class(effect) == "zero" or not _applies(effect):
            continue
        share = 1.0
        if effect_class(effect) == "uptime":
            if effect.scale:
                # A stacking row: the share of its stated maximum held, times that maximum, and its condition's
                # uptime if it also has one.
                held = STACK_UPTIME if uptimes.fixed is None else uptimes.fixed
                share = held * effect.scale_max_steps * (uptimes.of(effect) if effect.condition else 1.0)
            else:
                share = uptimes.of(effect)
        if effect.kind == "removed":
            out[(effect.stat, "more")] += -1.0 * share
        elif effect.kind == "flat":
            out[(effect.stat, "flat")] += effect.midpoint * share
        else:
            out[(effect.stat, effect.kind)] += effect.midpoint / 100.0 * share
    return out


# --------------------------------------------------------------------------
# One pair on one slot: the expected contribution, and the shares of drawn weight
# --------------------------------------------------------------------------

@dataclass(frozen=True)
class SlotPair:
    """The expected pair drawn on one slot."""
    slot: str
    contribution: Contribution
    #: The share of benefit draws, and of drawback draws, in each class, plus "set" for a set pair.
    benefit_share: dict[str, float]
    drawback_share: dict[str, float]
    #: The share of benefit draws that are skill or aura rows.
    skill_share: float


@dataclass(frozen=True)
class Draw:
    """One pair drawn on one slot, as `RollEnchantments` draws it, with every option's probability."""
    #: Each ordinary benefit row and the chance it is drawn.
    benefits: tuple[tuple[Row, float], ...]
    #: The chance the benefit is a set, which brings its own drawback.
    set_p: float
    #: The chance of each band's hypothetical extra skill rows (`extra_skill_mass`).
    extra: dict[int, float]
    #: For a benefit of each weight, each drawback row and its chance given that benefit.
    drawbacks_for: dict[int, tuple[tuple[Row, float], ...]]


def drawback_options(rows: tuple[Row, ...], slot: str, per_band: dict[int, int], benefit_weight: int,
                     favoured: tuple[tuple[str, str], ...] = FAVOURED) -> tuple[tuple[Row, float], ...]:
    """`DrawDrawbackFor`: the drawbacks from weight 1 up to the benefit's and no further ("A NEGATIVE IS NEVER MILDER
    THAN THE POSITIVE IT IS PAIRED WITH", the owner, 2026-09-07), each by its draw weight, with the chance of each. The
    game also skips a row already on the piece, which this module's independent pairs do not model."""
    weighed = [(row, row_draw_weight(row, slot, per_band, favoured)) for row in rows]
    chosen = [(row, w) for row, w in weighed if w > 0 and row.weight <= benefit_weight]
    total = sum(w for _, w in chosen)
    return tuple((row, w / total) for row, w in chosen) if total else ()


def draw_on(slot: str, pool: Pool, favoured: tuple[tuple[str, str], ...] = FAVOURED,
            extra_skill_mass: dict[int, float] | None = None) -> Draw:
    """The pair `RollEnchantments` draws on `slot`: one draw across every benefit row by its draw weight
    (`row_draw_weight`) and every set offered, weighed as one weight 1 row; then the drawback by `drawback_options`.

    `extra_skill_mass` adds hypothetical skill rows worth nothing to the measured hit, by band, as favour weight already
    multiplied by what this slot gives them, each weighed as a row of its band. They are not added to the table's count
    of rows, which they would be if they were written; the estimate is a little high for that.
    """
    per_positive = rows_per_band(pool.positives, every_set(pool))
    per_negative = rows_per_band(pool.negatives)
    drawbacks_for = {band: drawback_options(pool.negatives, slot, per_negative, band, favoured) for band in BAND_ODDS}
    # AN ORDINARY BENEFIT IS OFFERED ONLY WHILE A DRAWBACK AT OR BELOW ITS WEIGHT IS LEFT, as `RollEnchantments` keeps.
    benefits = [(row, row_draw_weight(row, slot, per_positive, favoured)) for row in pool.positives]
    benefits = [(row, w) for row, w in benefits if w > 0 and drawbacks_for.get(row.weight)]
    extra = {band: BAND_ODDS[band] / per_positive[band] * mass
             for band, mass in (extra_skill_mass or {}).items() if per_positive.get(band) and drawbacks_for.get(band)}
    set_mass = sets_offered(pool, slot) * (BAND_ODDS[min(BAND_ODDS)] / per_positive[min(BAND_ODDS)]
                                           if per_positive[min(BAND_ODDS)] else 0.0)
    total = sum(w for _, w in benefits) + set_mass + sum(extra.values())
    if total <= 0:
        return Draw((), 0.0, {}, drawbacks_for)
    return Draw(tuple((row, w / total) for row, w in benefits), set_mass / total,
                {band: mass / total for band, mass in extra.items()}, drawbacks_for)


def _accumulate(into: Contribution, add: Contribution, scale: float) -> None:
    for key, value in add.items():
        into[key] = into.get(key, 0.0) + value * scale


def slot_pair(slot: str, uptimes: Uptimes = STATED, *, matched: bool = False, pool: Pool | None = None,
              favoured: tuple[tuple[str, str], ...] = FAVOURED,
              extra_skill_mass: dict[int, float] | None = None) -> SlotPair:
    """The expected pair on `slot`, drawn as `RollEnchantments` draws it.

    One draw across every benefit row by its own weight and every set as one weight 1 row (`draw_on`), then the drawback
    from weight 1 up to the benefit's, each by its own weight (`drawback_options`). Since slot-specific enchantments
    (2026-12-17); until then a band was drawn first and a row inside it.

    `matched` gives the estimate "if the ZERO rows matched the modelled ones": the ZERO rows' share of each draw is
    given the average contribution of the rest of that draw.

    `extra_skill_mass` adds hypothetical skill rows worth nothing to the measured hit, by band, as weight already
    multiplied by what this slot gives them. It is how the pool's growth is estimated.
    """
    draw = draw_on(slot, pool or load_pool(), favoured, extra_skill_mass)

    out: Contribution = {}
    benefit_share: Counter[str] = Counter()
    drawback_share: Counter[str] = Counter()
    skill_share = 0.0
    modelled: Contribution = {}
    modelled_p = 0.0
    benefit_p_by_weight: Counter[int] = Counter()
    for row, p in draw.benefits:
        benefit_p_by_weight[row.weight] += p
        cls = row_class(row)
        benefit_share[cls] += p
        if scope_of(row)[0] != "generic":
            skill_share += p
        if cls != "zero":
            _accumulate(modelled, contribution(row, uptimes), p)
            modelled_p += p
        elif not matched:
            # A ZERO row's modelled parts still count in the lower bound. In the "matched" estimate the row is replaced by
            # the average of the rest instead.
            _accumulate(out, contribution(row, uptimes), p)
    benefit_share["set"] += draw.set_p
    for band, p in draw.extra.items():
        benefit_p_by_weight[band] += p
        benefit_share["zero"] += p
        skill_share += p
    _accumulate(out, modelled, 1.0)
    if matched and modelled_p:
        # Stretch the modelled rows over the ZERO rows' share of the draw; sets stay at nothing.
        _accumulate(out, modelled, (1.0 - modelled_p - draw.set_p) / modelled_p)

    # The drawback, given the benefit's weight. A set brings its own drawback, which is left out with the set.
    for weight, p_weight in benefit_p_by_weight.items():
        d_modelled: Contribution = {}
        d_modelled_p = 0.0
        for row, q in draw.drawbacks_for[weight]:
            cls = row_class(row)
            drawback_share[cls] += p_weight * q
            if cls != "zero":
                _accumulate(d_modelled, contribution(row, uptimes), q)
                d_modelled_p += q
            elif not matched:
                _accumulate(out, contribution(row, uptimes), p_weight * q)
        _accumulate(out, d_modelled, p_weight)
        if matched and d_modelled_p:
            _accumulate(out, d_modelled, p_weight * (1.0 - d_modelled_p) / d_modelled_p)
    drawback_share["set"] += draw.set_p
    return SlotPair(slot, out, dict(benefit_share), dict(drawback_share), skill_share)


def expected_enchantments(count: float, uptimes: Uptimes = STATED, *, matched: bool = False,
                          extra_skill_mass: dict[str, dict[int, float]] | None = None) -> Contribution:
    """`count` pairs spread evenly over the 18 pieces, each piece drawing on its own slot.

    FLAT AND INCREASED ADD ACROSS PAIRS; MORE MULTIPLIES. A pair's expected more is E[m], and pairs are drawn
    independently, so N of them multiply a stat by (1 + E[m]) to the power N. The value returned for a more is that
    product less one. A "removed" row is a more of minus one, so its product is the chance that no pair removed the
    stat.
    """
    per_piece = count / len(PIECE_SLOTS)
    out: Contribution = {}
    log_more: dict[tuple[str, str], float] = {}
    for slot, pieces in Counter(PIECE_SLOTS).items():
        extra = (extra_skill_mass or {}).get(slot)
        pair = slot_pair(slot, uptimes, matched=matched, extra_skill_mass=extra)
        for key, value in pair.contribution.items():
            if key[1] == "more":
                log_more[key] = log_more.get(key, 0.0) + per_piece * pieces * math.log(max(1e-12, 1.0 + value))
            else:
                out[key] = out.get(key, 0.0) + value * per_piece * pieces
    for key, total in log_more.items():
        out[key] = math.exp(total) - 1.0
    return out


def shares(extra_skill_mass: dict[str, dict[int, float]] | None = None) -> dict[str, float]:
    """The share of every drawn benefit and drawback, over the 18 pieces, in each class and in sets."""
    total: Counter[str] = Counter()
    for slot, pieces in Counter(PIECE_SLOTS).items():
        pair = slot_pair(slot, extra_skill_mass=(extra_skill_mass or {}).get(slot))
        for cls, p in pair.benefit_share.items():
            total[f"benefit {cls}"] += p * pieces / len(PIECE_SLOTS)
        for cls, p in pair.drawback_share.items():
            total[f"drawback {cls}"] += p * pieces / len(PIECE_SLOTS)
        total["benefit skill rows"] += pair.skill_share * pieces / len(PIECE_SLOTS)
    return dict(total)


# --------------------------------------------------------------------------
# The two item shapes: today's, where an enchantment takes an affix's place, and the owner's, where it does not
# --------------------------------------------------------------------------

def proportional_removal(enchantments: float) -> dict[str, float]:
    """TODAY'S SHAPE, the main figure: the first `EMPTY_PLACES` enchantments fill the build's empty places, and each
    one after takes an affix, from every kind in proportion to how many the build holds."""
    removed = max(0.0, enchantments - EMPTY_PLACES)
    return {name: removed * count / AFFIXES_HELD for name, count in AFFIX_COUNTS.items()}


@functools.lru_cache(maxsize=1)
def weakest_first_order() -> tuple[str, ...]:
    """Every affix the build holds, in the order today's shape would give them up if each were the one whose loss
    moves the two figures least, judged by the product of their two ratios on the build with no enchantments."""
    taken: Counter[str] = Counter()
    order: list[str] = []
    for _ in range(AFFIXES_HELD):
        best, best_score = "", -1.0
        for name in sorted(AFFIX_COUNTS):
            if taken[name] >= AFFIX_COUNTS[name]:
                continue
            trial = dict(taken)
            trial[name] = trial.get(name, 0) + 1
            figure = measure({}, trial)
            score = figure.damage_per_hit_ratio * figure.effective_health_ratio
            if score > best_score:
                best, best_score = name, score
        taken[best] += 1
        order.append(best)
    return tuple(order)


def weakest_first_removal(enchantments: float) -> dict[str, float]:
    """TODAY'S SHAPE, the alternative: the first `EMPTY_PLACES` enchantments are free as before, and each one after
    takes the next affix in `weakest_first_order`. A fraction of an enchantment takes that fraction of the next."""
    removed = max(0.0, enchantments - EMPTY_PLACES)
    whole = int(removed)
    out: Counter[str] = Counter(weakest_first_order()[:whole])
    if removed > whole and whole < AFFIXES_HELD:
        out[weakest_first_order()[whole]] += removed - whole
    return dict(out)


# --------------------------------------------------------------------------
# The figures
# --------------------------------------------------------------------------

#: The two creatures the damage fit is stated against, at the rarity each is met at.
CREATURES: tuple[tuple[str, str], ...] = (("Gatekeeper", "Cataclysm Boss"), ("Imp", "Common"))


@dataclass(frozen=True)
class Figures:
    damage_per_hit: float
    average_hit: float
    damage_per_second: float
    #: Hits each creature needs, unrounded (health over what one hit lands) and as whole hits.
    hits: dict[str, float]
    whole_hits: dict[str, int]
    damage_per_hit_ratio: float = 1.0
    average_hit_ratio: float = 1.0
    damage_per_second_ratio: float = 1.0
    effective_health_ratio: float = 1.0


def _sum(contrib: Contribution, stat: str, kind: str) -> float:
    return contrib.get((stat, kind), 0.0)


def _raw(contrib: Contribution, removed: dict[str, float]) -> Figures:
    # Damage per non-critical hit: the three-bucket pipeline `player_damage` fitted creature health to.
    hit = pd.breakdown(TIER, flat_affixes=af.REFERENCE_FLAT_DAMAGE_AFFIXES - removed.get("FLAT_DAMAGE", 0.0),
                       increased_affixes=af.REFERENCE_INCREASED_DAMAGE_AFFIXES - removed.get("INCREASED_DAMAGE", 0.0))
    hit = replace(hit, flat_from_affixes=hit.flat_from_affixes + _sum(contrib, "attack_damage", "flat"),
                  increased=hit.increased + _sum(contrib, "attack_damage", "increased"),
                  more=hit.more * max(0.0, 1.0 + _sum(contrib, "attack_damage", "more")))
    per_hit = hit.per_hit

    # The character: the reference gear less what was removed, plus the enchantments.
    base = rb.gear()
    flat, increased = Counter(base.flat), Counter(base.increased)
    affix_tier, gear_level = pd.affix_tier_at(TIER), pd.gear_level_at(TIER)
    for name, count in removed.items():
        if name in ("FLAT_DAMAGE", "INCREASED_DAMAGE"):
            continue
        if name == rb.RESISTANCE_TOKEN:
            per_type = af.ALL_RESISTANCE.value_at(affix_tier, gear_level=gear_level)
            for stat in RESISTANCE_STATS:
                flat[stat] -= per_type * count
            continue
        affix = getattr(af, name)
        value = affix.value_at(affix_tier, gear_level=gear_level) * count
        if affix.kind == "flat":
            flat[affix.stat] -= value
        else:
            increased[affix.stat] -= value / 100.0
    more = []
    for (stat, kind), value in contrib.items():
        if stat in ("attack_damage", "spell_damage", "damage_taken"):
            continue
        if kind == "flat":
            flat[stat] += value
        elif kind == "increased":
            increased[stat] += value
        elif kind == "more" and value:
            # `More` refuses minus one exactly ("a less multiplier cannot reach -100%"); a stat every pair removes
            # is held at a millionth of itself instead.
            more.append(More("enchantment", stat, max(-0.999999, value)))
    hero = Character(DEMONIC_CLASSES[rb.CLASS_NAME], level=100, attributes=rb.ATTRIBUTES,
                     gear=Gear(flat=dict(flat), increased=dict(increased), weapon_base=base.weapon_base),
                     more=tuple(more))
    chance = min(100.0, max(0.0, hero.stat("crit_chance"))) / 100.0
    average = per_hit * (1.0 - chance + chance * hero.stat("crit_multiplier") / 100.0)
    per_second = average * hero.stat("attack_speed")

    defender = dmg.Defender(
        health=hero.stat("max_health"), energy_shield=hero.stat("max_energy_shield"), armor=hero.stat("armor"),
        evasion=hero.stat("evasion"), block_chance=hero.stat("block_chance"),
        damage_reduction=hero.stat("damage_reduction"),
        resistances={d: hero.stat(f"resistance_{d.lower()}") for d in DAMAGE_TYPES},
        crowd_control_resistance=hero.stat("crowd_control_resistance"), tier=TIER)
    taken = (max(0.0, 1.0 + _sum(contrib, "damage_taken", "increased"))
             * max(0.0, 1.0 + _sum(contrib, "damage_taken", "more")))
    hits, whole = {}, {}
    for name, rarity in CREATURES:
        creature = _creature(name, rarity)
        attacker = dmg.Attacker(damage=creature.average_damage_per_hit, damage_type=creature.damage_type)
        landed = dmg.average_damage_taken(attacker, defender) * taken
        pool_size = defender.health + defender.energy_shield
        hits[name] = pool_size / landed if landed > 0 else math.inf
        whole[name] = math.ceil(hits[name]) if math.isfinite(hits[name]) else 10**9
    return Figures(per_hit, average, per_second, hits, whole)


@functools.lru_cache(maxsize=None)
def _creature(name: str, rarity: str) -> es.EnemyStats:
    return es.stats_on_floor(rarity, TIER, "Cataclysm", kind=name)


@functools.lru_cache(maxsize=1)
def _baseline() -> Figures:
    return _raw({}, {})


def measure(contrib: Contribution, removed: dict[str, float] | None = None) -> Figures:
    """The figures for the reference character carrying `contrib` with `removed` affixes taken away, as ratios of the
    character with no enchantments and nothing removed.

    `effective_health_ratio` is the SMALLER change of the two creatures' (the one further from 1), so a 5% line on it
    is crossed when either crosses it.
    """
    raw = _raw(contrib, removed or {})
    base = _baseline()
    ratios = [raw.hits[n] / base.hits[n] for n, _ in CREATURES]
    eh = max(ratios, key=lambda r: abs(r - 1.0))
    return replace(raw, damage_per_hit_ratio=raw.damage_per_hit / base.damage_per_hit,
                   average_hit_ratio=raw.average_hit / base.average_hit,
                   damage_per_second_ratio=raw.damage_per_second / base.damage_per_second,
                   effective_health_ratio=eh)


def expected_count_at(tier: int = TIER) -> float:
    """Enchantments across the 18 pieces if each is a drop at the tier's rarity odds (`loot.rarity_distribution`).

    A JUDGEMENT AND A LOW ONE: a player keeps the best piece found, not an average drop.
    """
    per_piece = sum(p * af.enchantments_for(r) for r, p in loot.rarity_distribution(tier).items())
    return per_piece * len(PIECE_SLOTS)


# --------------------------------------------------------------------------
# Selection: A JUDGEMENT ABOUT PLAYER BEHAVIOUR, ruled by the coordinating session on 2026-12-09
# --------------------------------------------------------------------------
#
# A careful player keeps a drawn pair only if the product of the two figures (damage per hit times effective health,
# each as a ratio of the bare character) does not fall. Otherwise the place stays as it was: empty in the owner's
# shape, an affix in today's. Each pair is judged on its own, on the bare character, counting the modelled rows at the
# stated uptimes. Two consequences, stated because they follow from that and not from play:
#
# * A pair whose two halves are both uncounted changes neither figure. In the owner's shape it is KEPT at no measured
#   change; in today's it would cost an affix for nothing, so it is REJECTED.
# * A pair whose benefit is uncounted and whose drawback is counted lowers the product, so it is REJECTED, however much
#   a player might value the mechanic the benefit gives.
# * In today's shape the affix a kept pair displaces is an average one, taken from every kind in proportion, as in
#   `proportional_removal`. A player who displaced their weakest affix would keep more pairs.
#
# A set pair is left out, as everywhere else in this module: it is never kept.

#: The two shapes a selected pair is judged under.
OWNER, TODAY = "owner", "today"


def pair_table(slot: str, pool: Pool | None = None, favoured: tuple[tuple[str, str], ...] = FAVOURED
               ) -> tuple[tuple[float, Row | None, Row | None], ...]:
    """Every pair `slot` can draw, with its probability, by the rule `slot_pair` states. A set pair is
    (p, None, None). The probabilities add to one."""
    draw = draw_on(slot, pool or load_pool(), favoured)
    out: list[tuple[float, Row | None, Row | None]] = []
    if draw.set_p:
        out.append((draw.set_p, None, None))
    for benefit, p in draw.benefits:
        for drawback, q in draw.drawbacks_for[benefit.weight]:
            out.append((p * q, benefit, drawback))
    return tuple(out)


def pair_contribution(benefit: Row, drawback: Row, uptimes: Uptimes = STATED) -> Contribution:
    out: Contribution = {}
    _accumulate(out, contribution(benefit, uptimes), 1.0)
    _accumulate(out, contribution(drawback, uptimes), 1.0)
    return out


def _product(figures: Figures) -> float:
    return figures.damage_per_hit_ratio * figures.effective_health_ratio


#: The product a place must not fall below. A hair under one, so a pair worth nothing is not lost to rounding.
KEEP_AT_LEAST = 1.0 - 1e-12

#: Verdicts already worked out, by benefit, drawback and shape. A pair's verdict does not depend on the slot.
_VERDICTS: dict[tuple[str, str, str], bool] = {}


def kept(benefit: Row, drawback: Row, shape: str) -> bool:
    """Whether a careful player keeps this pair. In the owner's shape the place was empty; in today's it held an
    affix, taken from every kind in proportion as `proportional_removal` takes it, so the pair must also make up for
    that affix."""
    key = (benefit.name, drawback.name, shape)
    if key not in _VERDICTS:
        removed = ({name: count / AFFIXES_HELD for name, count in AFFIX_COUNTS.items()} if shape == TODAY else {})
        figures = measure(pair_contribution(benefit, drawback), removed)
        _VERDICTS[key] = _product(figures) >= KEEP_AT_LEAST
    return _VERDICTS[key]


@dataclass(frozen=True)
class Selected:
    """One place on one slot under selection: what it adds per place, and how often a pair is kept there."""
    contribution: Contribution
    keep_share: float
    #: The share of draws kept at no measured change, both halves uncounted.
    kept_unmeasured: float


@functools.lru_cache(maxsize=None)
def selected_place(slot: str, shape: str) -> Selected:
    out: Contribution = {}
    keep = unmeasured = 0.0
    for p, benefit, drawback in pair_table(slot):
        if benefit is None or drawback is None or not kept(benefit, drawback, shape):
            continue
        keep += p
        add = pair_contribution(benefit, drawback)
        if not any(add.values()):
            unmeasured += p
        _accumulate(out, add, p)
    return Selected(out, keep, unmeasured)


def selected_enchantments(count: float, shape: str) -> tuple[Contribution, dict[str, float], float]:
    """`count` places offered an enchantment, spread evenly over the 18 pieces, under selection.

    Returns what the kept pairs add, what today's shape removes for them, and the share of places that kept a pair.
    In today's shape the first `EMPTY_PLACES` places are empty, so they are judged as in the owner's shape and remove
    nothing; each place after holds an affix, which a kept pair removes.
    """
    free = min(count, float(EMPTY_PLACES)) if shape == TODAY else count
    paid = count - free
    out: Contribution = {}
    log_more: dict[tuple[str, str], float] = {}
    kept_places = 0.0
    removed_places = 0.0
    for places, judged in ((free, OWNER), (paid, TODAY)):
        if places <= 0:
            continue
        per_piece = places / len(PIECE_SLOTS)
        for slot, pieces in Counter(PIECE_SLOTS).items():
            place = selected_place(slot, judged)
            n = per_piece * pieces
            kept_places += n * place.keep_share
            if judged == TODAY:
                removed_places += n * place.keep_share
            for key, value in place.contribution.items():
                if key[1] == "more":
                    log_more[key] = log_more.get(key, 0.0) + n * math.log(max(1e-12, 1.0 + value))
                else:
                    out[key] = out.get(key, 0.0) + value * n
    for key, total in log_more.items():
        out[key] = math.exp(total) - 1.0
    removed = {name: removed_places * c / AFFIXES_HELD for name, c in AFFIX_COUNTS.items()}
    return out, removed, (kept_places / count if count else 0.0)


def damage_kind_shares(reaching: bool = True) -> dict[str, float]:
    """The share of drawn benefits and drawbacks, over the 18 pieces, that carry an attack damage row of each kind.
    With `reaching`, only rows this model counts and that reach the measured basic attack; without it, every attack
    damage row as written. What the section "What the random-draw result says about the pool" reads."""
    out: Counter[str] = Counter()
    for slot, pieces in Counter(PIECE_SLOTS).items():
        weight = pieces / len(PIECE_SLOTS)
        seen_benefit: dict[str, float] = Counter()
        seen_drawback: dict[str, float] = Counter()
        for p, benefit, drawback in pair_table(slot):
            for row, seen in ((benefit, seen_benefit), (drawback, seen_drawback)):
                if row is None:
                    continue
                for kind in {e.kind for e in row.effects if e.stat == "attack_damage"
                             and (not reaching or (effect_class(e) != "zero" and _applies(e)))}:
                    seen[kind] += p
        for kind, p in seen_benefit.items():
            out[f"benefit {kind}"] += p * weight
        for kind, p in seen_drawback.items():
            out[f"drawback {kind}"] += p * weight
    return dict(out)
