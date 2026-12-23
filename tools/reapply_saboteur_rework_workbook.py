"""Write the Saboteur rework of 2026-12-02 into the design workbook and the Saboteur's class tree file.

    python tools/reapply_saboteur_rework_workbook.py            # write, then regenerate the CSVs
    python tools/reapply_saboteur_rework_workbook.py --check    # say what would change, write nothing
    python tools/reapply_saboteur_rework_workbook.py --workbook <copy.xlsx> --docs <folder> --no-generate

THE SABOTEUR REWORK, from the project owner's playtest: four owner rulings, and the proposal that answered them,
approved whole by the coordinating session on 2026-12-02 (Q1 to Q6, every figure, the log design, this one script
and three slices). The proposal is recorded in `docs/DECISIONS.md`. THIS IS SLICE (a): gadgets stand until destroyed,
the trap skills are cheap and fast, and Thin Air. Slices (b), the seven nodes that drained or spent Fervour, and (c),
the Fervour log, extend this script or stand beside it.

  1. THE WEAPON SKILLS SHEET.
       - Bolt Turret, Ballista and Iron Fortress lose `Duration` from their Shape Params, and their sentences say the
         machine stands until destroyed. Their reserves rise: Bolt Turret 5 -> 15, Ballista 5 -> 20, and Iron Fortress
         from 5 for each of its five machines to 20 for each ballista and 5 for each spike trap (a new key,
         `TrapFervourReserve`), 25 -> 55 for the set.
       - The five trap skills get a Mana Cost and a Cooldown of their own, where they took their slot's (Heavy 15 and
         1.5 s, Special 40 and 5 s): Proximity Mine 8 and 0.5 s, Gut Wire 6 and 0.5 s, Impaler 8 and 1 s, Bolt Trap 10
         and 1 s, Snare Line 10 and 2 s. THE MANA COST IS IN THE COLUMN'S OWN UNIT, the level-100 figure that
         `UCataclysmSkillSlots::ManaCostAtLevel` scales by level, as the slots' 15 and 40 are. The slot defaults are
         not touched (the owner's words). THE 0.5 S, NOT NONE, is the coordinating session's amendment of
         2026-12-02: every skill row has a 0.5 s floor, which keeps a trap skill in the triggered-skill pool
         (`HeldSkillsToTrigger` in CataclysmTriggeredSkill.cpp takes only skills with a cooldown above 0). Vanishing
         Trap's and Grapple's costs are the design session's movement rule, and this script does not write them.
       - The five trap skills' sentences each gain "Each trap it places reserves 5 Fervour while it stands." (the
         coordinating session's ruling of 2026-12-02).
  2. TWO ENCHANTMENTS that read a gadget's life. "Gadgets last 30%-60% longer" becomes "Gadgets have a 30%-60% chance
     to silence enemies they hit": its effect `minion_duration` increased becomes `apply_status` "Silence" on
     `deployable_hit`, the same 30 to 60, now a chance, and still on `Type.Gadget`. A judgement under the coordinating
     session's ruling of 2026-12-02, which refused a second gadget-health benefit ("Your gadgets have 30%-60% increased
     HP" was this script's first answer); `NEW_LONGER_TEXT` says why a silence and not a cripple. Its Weight and Tags
     are not touched. Its sentence changes inside the
     first 48 characters, so its row name changes; `FCataclysmEnchantmentRenames::Aliases()` and
     `tools/tests/enchantment_row_names.txt` carry the old name, which this script does not write. "... for the rest of
     their duration" becomes "... for as long as they stand"; the change is past the 48th character, so the name
     stays, and its effect row is untouched but for the sentence.
  3. THE PASSIVE EFFECTS SHEET.
       - Tinkerer's 6-point row: `minion_duration` increased 20 a point -> `minion_health` increased 8 a point, on
         `Type.Gadget` from the seventh point, as before.
       - Thin Air's two rows: `cannot_be_targeted_while_moving` 1 and `cannot_be_targeted_broken_seconds` 2 become
         `evasion` flat 15 under `while_moving`, and `cannot_be_targeted_beyond_metres_while_moving` 10.
       - Scrap Mines (the Saboteur's Second Oath, option 2) loses its `gadget_expired` row: a gadget no longer expires.
  4. THREE SENTENCES in `docs/Saboteur_Class_Tree_Final.json`: Tinkerer, Thin Air and Scrap Mines.

AND SLICE (b), 2026-12-03: the owner's ruling that nodes which drained or spent Fervour reserve it instead, with every
figure the coordinating session's judgement under the owner's delegation of numbers (`docs/DECISIONS.md` has them).
  5. THE PASSIVE EFFECTS SHEET, `SLICE_B_CELLS`, each row found by its node and its stat or action:
       - Steady Power: `fervour_drain_per_second` 1, scaled by gadgets active, becomes `gadget_extra_reserve` 2, fixed.
       - Overcharge: its `gadget_empowered` row 2 a point at 5% health a Fervour becomes 1 a point at 10%; its two
         damage rows 5% for each Fervour become 10%, as the sentence says.
       - Overclock: its `gadget_overclocked` row 2 a point over 10 seconds becomes 1 a point and no seconds; its attack
         speed row 5% for each Fervour becomes 10%.
       - Rapid Deployment: `gadget_empower_cost_less` 1 a point becomes 0.5.
       - Hot Deploy: scaled by `class_resource_spent_recently` becomes `gadget_reserved_fervour`, at most 5 steps.
       - Reinforced Housing's rows are unchanged: their figure is now a reserve, which the engine holds.
  6. SIX SENTENCES in the tree file: those six nodes. Calculated Chaos keeps its drain, the one named exception.

WRITTEN TO SURVIVE A WORKBOOK ANOTHER BRANCH HAS CHANGED SINCE. Every cell is found by its key -- a skill's name and
shape, an enchantment's sentence or row name, a node's id and stat -- and never by its row number.

IDEMPOTENT AND REFUSING: a cell or sentence already holding the new value is left alone; one holding the value the
rework was approved against is written; one holding anything else is refused and nothing is saved, because somebody
has changed it since and a person has to look. EVERY PART IS CHECKED BEFORE ANY IS WRITTEN. `--check` writes nothing
and exits 1 when anything would be written; exit 2 is a refusal.

AFTERWARDS the DataTable assets need the editor step,
`python tools/run_editor_python.py tools/generate_datatable_assets.py`.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import subprocess
import sys
from dataclasses import dataclass

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
DOCS = REPO_ROOT / "docs"
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"
TREE = "Saboteur_Class_Tree_Final.json"

sys.path.insert(0, str(REPO_ROOT / "tools"))

from generate_datatables import row_name  # noqa: E402

#: How many characters of a sentence its row name is built from, as `enchantments` in the generator builds it.
NAME_CHARACTERS = 48


def enchantment_key(kind: str, sentence: str) -> str:
    """The row name the generator gives an enchantment with these words."""
    return row_name(kind, sentence[:NAME_CHARACTERS])


class RulingError(Exception):
    """A cell or sentence holds neither the value the rework was approved against nor the one it writes."""


# --------------------------------------------------------------------------
# What is written
# --------------------------------------------------------------------------

@dataclass(frozen=True)
class SkillCell:
    """One cell of one Weapon Skills row, found by the skill's name and shape."""
    skill: str
    shape: str
    column: str
    before: object
    after: object


_TURRET_START = ("Fire a specially designed bolt into the ground that deploys into a stationary bolt turret. The turret "
                 "automatically fires at the nearest enemy within 10 meters every 1.6 seconds, dealing damage and "
                 "applying bleed on each hit. ")
_BALLISTA_START = ("Hammer a ballista into the ground at your location. The ballista automatically fires massive bolts "
                   "at the furthest enemy within 15 meters every 2.1 seconds, dealing enormous damage and pinning struck "
                   "enemies in place for 1 second. ")
_FORTRESS_START = ("Slam your spear into the ground to instantly deploy 2 ballista turrets and 3 ground spike traps "
                   "arranged around your position. All deployed gadgets and traps from this ability are fully armed "
                   "immediately and have 50% increased HP. ")

GADGET_CELLS: tuple[SkillCell, ...] = (
    SkillCell("Bolt Turret", "Deployable", "Skill Description",
              _TURRET_START + "The turret has 200 HP, lasts 5 seconds, and reserves 5 Fervour while it stands.",
              _TURRET_START + "The turret has 200 HP and stands until destroyed, reserving 15 Fervour while it "
                              "stands."),
    SkillCell("Bolt Turret", "Deployable", "Shape Params",
              "Count=1; Duration=5; Minions=BoltTurret:1; FervourReserve=5; Effect=Bleed",
              "Count=1; Minions=BoltTurret:1; FervourReserve=15; Effect=Bleed"),
    SkillCell("Ballista", "Deployable", "Skill Description",
              _BALLISTA_START + "The ballista has 500 HP, lasts 8 seconds, and reserves 5 Fervour while it stands.",
              _BALLISTA_START + "The ballista has 500 HP and stands until destroyed, reserving 20 Fervour while it "
                                "stands."),
    SkillCell("Ballista", "Deployable", "Shape Params",
              "Count=1; Duration=8; Minions=Ballista:1; FervourReserve=5",
              # THE PIN SINCE 2026-12-23, `tools/reapply_bug_batch_10_workbook.py`.
              "Count=1; Minions=Ballista:1; FervourReserve=20; ForcedMovement=Pin; ForcedMovementDuration=1"),
    SkillCell("Iron Fortress", "Deployable", "Skill Description",
              _FORTRESS_START + "Each of the five reserves 5 Fervour, so the set reserves 25. Lasts 20 seconds.",
              _FORTRESS_START + "Each ballista reserves 20 Fervour and each spike trap 5, so the set reserves 55. The "
                                # THE TRAPS' WORDS SINCE 2026-12-23, `tools/reapply_iron_fortress_traps_workbook.py`.
                                "ballistas stand until destroyed; the spike traps strike an enemy beside them every 3.1 "
                                "seconds, are never triggered, and last as long as any trap."),
    SkillCell("Iron Fortress", "Deployable", "Shape Params",
              "Duration=20; Minions=Ballista:2, SpikeTrap:3; FervourReserve=5; HealthPercent=150",
              # THE RING SINCE 2026-12-23, by the same script.
              "Minions=Ballista:2, SpikeTrap:3; RingRadius=2.5; FervourReserve=20; TrapFervourReserve=5; "
              "HealthPercent=150"),
)

#: (skill, its own Mana Cost, its own Cooldown in seconds). Each took its slot's before: an empty cell.
TRAP_SKILLS: tuple[tuple[str, float, float], ...] = (
    ("Proximity Mine", 8, 0.5),
    ("Gut Wire", 6, 0.5),
    ("Impaler", 8, 1),
    ("Bolt Trap", 10, 1),
    ("Snare Line", 10, 2),
)

#: Every trap skill is a Strike or a Projectile that places a trap (`PlacesTrap=1`).
TRAP_SKILL_SHAPES = {"Proximity Mine": "Strike", "Gut Wire": "Strike", "Impaler": "Strike",
                     "Bolt Trap": "Projectile", "Snare Line": "Strike"}

TRAP_CELLS: tuple[SkillCell, ...] = tuple(
    cell
    for skill, mana, cooldown in TRAP_SKILLS
    for cell in (SkillCell(skill, TRAP_SKILL_SHAPES[skill], "Mana Cost", None, mana),
                 SkillCell(skill, TRAP_SKILL_SHAPES[skill], "Cooldown", None, cooldown)))

#: THE CLAUSE EACH TRAP SKILL'S SENTENCE GAINS, the coordinating session's ruling of 2026-12-02: "Each trap it places
#: reserves 5 Fervour while it stands." (`ACataclysmMinion::SkillTrapFervourReserve`, the reserve the five already hold.)
TRAP_RESERVE_CLAUSE = " Each trap it places reserves 5 Fervour while it stands."

#: Each trap skill's sentence as the rework found it.
TRAP_SENTENCES: tuple[tuple[str, str], ...] = (
    ("Proximity Mine",
     "Plant a concealed proximity mine at your current location. The mine arms after 0.5 seconds and detonates when "
     "an enemy enters its trigger radius, dealing heavy damage in a 3 meter blast radius and applying a bleed to all "
     "enemies caught in the explosion."),
    ("Gut Wire",
     "Slash a razor-thin tripwire across the ground directly in front of you, instantly arming a close-range trap that "
     "triggers on the next enemy to cross it. The trap deals heavy bleed damage and applies bleed at double its normal "
     "damage."),
    ("Impaler",
     "Drive your spear into the ground with force, creating a spike trap. When an enemy walks over it, spikes erupt in "
     "a 2 meter circle, dealing heavy damage to every enemy in it and pinning them in place for 2 seconds."),
    ("Bolt Trap",
     "Plant a bolt trap on the ground that fires a bolt at the first enemy to enter its 3 meter detection radius, "
     "dealing heavy damage and pinning them in place for 2 seconds."),
    ("Snare Line",
     "Lay a whip trap on the ground. When an enemy comes within 4 meters, the whip lashes out, drags it back to the "
     "trap and holds it there for 3 seconds, dealing a burst of damage and applying bleed."),
)

TRAP_SENTENCE_CELLS: tuple[SkillCell, ...] = tuple(
    SkillCell(skill, TRAP_SKILL_SHAPES[skill], "Skill Description", sentence, sentence + TRAP_RESERVE_CLAUSE)
    for skill, sentence in TRAP_SENTENCES)

SKILL_CELLS = GADGET_CELLS + TRAP_CELLS + TRAP_SENTENCE_CELLS

OLD_LONGER_TEXT = "Gadgets last 30%-60% longer"
#: THE REPLACEMENT, A JUDGEMENT under the coordinating session's ruling of 2026-12-02 ("do not ship two gadget-HP
#: benefits ... a different effect that no other gadget enchantment already grants ... keep the same 30-60 range if it
#: fits"): a chance to silence on a gadget's hit, `apply_status` "Silence" on `deployable_hit`, whose value is the
#: chance. No other gadget enchantment silences. NOT A CRIPPLE, which was looked at first: `deployable_hit` carries an
#: amount of nought, and every ailment a status row lays is refused a blow that dealt nought (`BlowCanCarryAnAilment`);
#: a silence is crowd control and is not asked. Until this ruling it was "Your gadgets have 30%-60% increased HP".
NEW_LONGER_TEXT = "Gadgets have a 30%-60% chance to silence enemies they hit"
OLD_SURVIVE_TEXT = ("Gadgets that survive for 15 seconds gain a permanent 20%-40% damage bonus for the rest of their "
                    "duration")
NEW_SURVIVE_TEXT = "Gadgets that survive for 15 seconds gain a permanent 20%-40% damage bonus for as long as they stand"

OLD_LONGER = enchantment_key("Positive", OLD_LONGER_TEXT)
NEW_LONGER = enchantment_key("Positive", NEW_LONGER_TEXT)
SURVIVE = enchantment_key("Positive", OLD_SURVIVE_TEXT)
assert SURVIVE == enchantment_key("Positive", NEW_SURVIVE_TEXT), "the survive sentence's row name must not change"
assert OLD_LONGER != NEW_LONGER

#: The replaced enchantment's effect row, each column (before, after). Its Weight and Tags, on the Enchantments sheet,
#: are not touched (the ruling: "Change the text and the effect rows only").
LONGER_EFFECT: dict[str, tuple[object, object]] = {
    "Enchantment": (OLD_LONGER, NEW_LONGER),
    "Effect": (OLD_LONGER_TEXT, NEW_LONGER_TEXT),
    "Stat": ("minion_duration", None),
    "Value Kind": ("increased", None),
    "Value Low": (30, 30),
    "Value High": (60, 60),
    "Required Tags": ("Type.Gadget", "Type.Gadget"),
    "Action": (None, "apply_status"),
    "Action Event": (None, "deployable_hit"),
    "Ailment": (None, "Silence"),
}

SABOTEUR = "Saboteur_"
TINKERER = SABOTEUR + "basic_trunk_008"
THIN_AIR = SABOTEUR + "basic_trunk_013"
OATH = SABOTEUR + "capstone_50"
SCRAP_MINES_OPTION = 2

#: (node, the stat the row is found by, {column: (before, after)}). Every other column of the row is left as it is.
PASSIVE_CELLS: tuple[tuple[str, str, dict[str, tuple[object, object]]], ...] = (
    (TINKERER, "minion_duration", {
        "Stat": ("minion_duration", "minion_health"),
        "Value Kind": ("increased", "increased"),
        "Value Per Point": (20, 8),
        "Required Tags": ("Type.Gadget", "Type.Gadget"),
        "Min Points": (7, 7),
        "Per Point From": (7, 7)}),
    (THIN_AIR, "cannot_be_targeted_while_moving", {
        "Stat": ("cannot_be_targeted_while_moving", "evasion"),
        "Value Kind": ("flat", "flat"),
        "Value Per Point": (1, 15),
        "Condition": (None, "while_moving")}),
    (THIN_AIR, "cannot_be_targeted_broken_seconds", {
        "Stat": ("cannot_be_targeted_broken_seconds", "cannot_be_targeted_beyond_metres_while_moving"),
        "Value Kind": ("flat", "flat"),
        "Value Per Point": (2, 10)}),
)

#: What the new stat of each changed row is, so a row already written is found by it on a second run.
_FOUND_AFTER = {(TINKERER, "minion_duration"): "minion_health",
                (THIN_AIR, "cannot_be_targeted_while_moving"): "evasion",
                (THIN_AIR, "cannot_be_targeted_broken_seconds"): "cannot_be_targeted_beyond_metres_while_moving"}

#: Scrap Mines' row that a gadget's expiry set off, which goes.
SCRAP_MINES_EXPIRED = {"Option": SCRAP_MINES_OPTION, "Action Event": "gadget_expired", "Action": "scrap_mine",
                       "Value Per Point": 200, "Event Value": 3}


STEADY_POWER = SABOTEUR + "basic_gadget_sus_001"
OVERCHARGE = SABOTEUR + "basic_gadget_stem_004"
OVERCLOCK = SABOTEUR + "basic_gadget_dep_002"
RAPID_DEPLOYMENT = SABOTEUR + "basic_gadget_dep_005"
HOT_DEPLOY = SABOTEUR + "basic_gadget_dep_001"


@dataclass(frozen=True)
class SliceBCell:
    """Slice (b)'s cells on one passive row, found by its node and by `key` holding `found_by` or `found_after`."""
    node: str
    key: str
    found_by: str
    found_after: str
    values: dict


#: SLICE (b), 2026-12-03. Every other column of each row is left as it is.
SLICE_B_CELLS: tuple[SliceBCell, ...] = (
    SliceBCell(STEADY_POWER, "Stat", "fervour_drain_per_second", "gadget_extra_reserve", {
        "Stat": ("fervour_drain_per_second", "gadget_extra_reserve"),
        "Value Kind": ("flat", "flat"),
        "Value Per Point": (1, 2),
        "Scale": ("gadgets_active", None),
        "Scale Step": (1, None),
        "Min Points": (1, 1)}),
    SliceBCell(OVERCHARGE, "Action", "gadget_empowered", "gadget_empowered", {
        "Action Event": ("gadget_placed", "gadget_placed"),
        "Value Per Point": (2, 1),
        "Event Value": (5, 10)}),
    SliceBCell(OVERCHARGE, "Stat", "attack_damage", "attack_damage", {
        "Scale": ("gadget_empowered_fervour", "gadget_empowered_fervour"),
        "Value Per Point": (5, 10),
        "Scale Step": (1, 1)}),
    SliceBCell(OVERCHARGE, "Stat", "spell_damage", "spell_damage", {
        "Scale": ("gadget_empowered_fervour", "gadget_empowered_fervour"),
        "Value Per Point": (5, 10),
        "Scale Step": (1, 1)}),
    SliceBCell(OVERCLOCK, "Action", "gadget_overclocked", "gadget_overclocked", {
        "Action Event": ("gadget_placed", "gadget_placed"),
        "Value Per Point": (2, 1),
        "Event Value": (10, None)}),
    SliceBCell(OVERCLOCK, "Stat", "minion_attack_speed", "minion_attack_speed", {
        "Scale": ("gadget_overclock_fervour", "gadget_overclock_fervour"),
        "Value Per Point": (5, 10),
        "Scale Step": (1, 1)}),
    SliceBCell(RAPID_DEPLOYMENT, "Stat", "gadget_empower_cost_less", "gadget_empower_cost_less", {
        "Value Per Point": (1, 0.5)}),
    SliceBCell(HOT_DEPLOY, "Stat", "minion_attack_speed", "minion_attack_speed", {
        "Value Per Point": (2, 2),
        "Scale": ("class_resource_spent_recently", "gadget_reserved_fervour"),
        "Scale Step": (10, 10),
        "Scale Max Steps": (None, 5)}),
)


@dataclass(frozen=True)
class Sentence:
    """One sentence in the Saboteur's tree file, found by the name beside it."""
    name: str
    before: str
    after: str


SENTENCES: tuple[Sentence, ...] = (
    Sentence("Tinkerer",
             "+3% gadget damage per point. At 6 points: Gadgets remain active 20% longer per point invested beyond 6.",
             "+3% gadget damage per point. At 6 points: Gadgets have 8% increased HP per point invested beyond 6."),
    Sentence("Thin Air",
             "You cannot be targeted while moving. Taking damage breaks this effect for 2 seconds.",
             "While moving, +15% evasion chance and enemies more than 10 metres away cannot target you."),
    Sentence("Scrap Mines",
             "When one of your gadgets expires or is destroyed, it leaves a trap where it stood. The trap fires that "
             "gadget's attack once, at double damage, at the first enemy to come within 3 metres.",
             "When one of your gadgets is destroyed, it leaves a trap where it stood. The trap fires that gadget's "
             "attack once, at double damage, at the first enemy to come within 3 metres."),
    # SLICE (b), 2026-12-03.
    Sentence("Steady Power",
             "Each active gadget drains 1 Fervour per second. Your gadgets gain +4% damage per point for each point of "
             "Fervour above 50% of your maximum that you currently have.",
             "Each active gadget reserves 2 more Fervour while it stands. Your gadgets gain +4% damage per point for "
             "each point of Fervour above 50% of your maximum that you currently have."),
    Sentence("Overcharge",
             "When a gadget is deployed, it automatically consumes 2 Fervour per point to grant +5% damage and +5% HP "
             "per Fervour consumed.",
             "When a gadget is deployed, it reserves 1 Fervour per point while it stands, and gains +10% damage and "
             "+10% HP per Fervour reserved."),
    Sentence("Overclock",
             "When a gadget is deployed, it passively drains 2 Fervour per point over 10 seconds, gaining +5% attack "
             "speed for each Fervour drained.",
             "When a gadget is deployed, it reserves 1 Fervour per point while it stands, gaining +10% attack speed for "
             "each Fervour reserved."),
    Sentence("Rapid Deployment",
             "Reduces the Fervour cost of all automatic gadget empowerment effects by 1 per point. At 6 points: Once "
             "every 15 seconds, your next gadget deployment costs no Fervour to empower.",
             "Reduces the Fervour reserved by each automatic gadget empowerment effect by 0.5 per point, to no less "
             "than 0. At 6 points: once every 15 seconds, your next gadget's empowerment reserves no Fervour."),
    Sentence("Reinforced Housing",
             "Traps are not consumed when triggered. Instead each subsequent trigger costs 15 Fervour, reduced by 1 "
             "Fervour per point; with too little Fervour, the trap is used up. At 5 points: Each subsequent trigger "
             "deals 20% more damage than the last.",
             "Traps are not consumed when triggered. After its first trigger a trap reserves 15 more Fervour while it "
             "stands, reduced by 1 per point; with no room for that reserve, the trap is used up. At 5 points: Each "
             "subsequent trigger deals 20% more damage than the last."),
    Sentence("Hot Deploy",
             "+2% gadget attack speed per point for every 10 Fervour spent in the last 5 seconds.",
             "+2% gadget attack speed per point for every 10 Fervour your gadgets reserve, counting at most 50."),
)


# --------------------------------------------------------------------------
# The workbook
# --------------------------------------------------------------------------

def _same(current: object, wanted: object) -> bool:
    """A cell compared with a value: empty is None, and a number compares as a number."""
    if isinstance(current, str) and not current.strip():
        current = None
    if isinstance(current, (int, float)) and isinstance(wanted, (int, float)):
        return float(current) == float(wanted)
    return current == wanted


class _Plan:
    """The writes a run would make, collected before any is made, and the report."""

    def __init__(self) -> None:
        self.writes: list[tuple[object, int, int, object]] = []
        self.deletes: list[tuple[object, int]] = []
        self.report: list[str] = []

    def cell(self, sheet, row: int, column: int, before: object, after: object, where: str) -> None:
        current = sheet.cell(row, column).value
        if _same(current, after):
            self.report.append(f"{where}: already {after!r}; left alone")
        elif _same(current, before):
            self.writes.append((sheet, row, column, after))
            self.report.append(f"{where}: {before!r} -> {after!r}")
        else:
            raise RulingError(f"{where} is {current!r}, neither {before!r} nor {after!r}. Nothing was written")


def _headers(sheet) -> dict[str, int]:
    """Header text to its 1-based column."""
    return {str(cell.value).strip(): cell.column for cell in sheet[1] if cell.value is not None}


def _rows_where(sheet, column: int, keys: tuple[object, ...]) -> list[int]:
    return [row for row in range(2, sheet.max_row + 1) if sheet.cell(row, column).value in keys]


def _one_row(sheet, column: int, keys: tuple[object, ...]) -> int:
    found = _rows_where(sheet, column, keys)
    if len(found) != 1:
        raise RulingError(f"{sheet.title}: {len(found)} rows hold {keys[0]!r}, not 1. Nothing was written")
    return found[0]


def _weapon_skills(book, plan: _Plan) -> None:
    sheet = book["Weapon Skills"]
    h = _headers(sheet)
    for each in SKILL_CELLS:
        rows = [row for row in _rows_where(sheet, h["Skill Name"], (each.skill,))
                if sheet.cell(row, h["Shape"]).value == each.shape]
        if len(rows) != 1:
            raise RulingError(f"Weapon Skills: {len(rows)} {each.shape} rows are {each.skill!r}, not 1. "
                              "Nothing was written")
        plan.cell(sheet, rows[0], h[each.column], each.before, each.after, f"Weapon Skills {each.skill} {each.column}")


def _enchantments(book, plan: _Plan) -> None:
    sheet = book["Enchantments"]
    positives = 1  # BY POSITION, as the generator reads this sheet: benefits in column A.
    for old, new in ((OLD_LONGER_TEXT, NEW_LONGER_TEXT), (OLD_SURVIVE_TEXT, NEW_SURVIVE_TEXT)):
        row = _one_row(sheet, positives, (old, new))
        plan.cell(sheet, row, positives, old, new, f"Enchantments benefit {old!r}")

    effects = book["Enchantment Effects"]
    h = _headers(effects)
    for old, new, values in (
            (OLD_LONGER, NEW_LONGER, LONGER_EFFECT),
            (SURVIVE, SURVIVE, {
                "Effect": (OLD_SURVIVE_TEXT, NEW_SURVIVE_TEXT),
                "Stat": ("attack_damage", "attack_damage")})):
        row = _one_row(effects, h["Enchantment"], (old, new))
        for column, (before, after) in values.items():
            plan.cell(effects, row, h[column], before, after, f"Enchantment Effects {old} {column}")


def _slice_b_row(sheet, h: dict[str, int], each: SliceBCell) -> int:
    """The one row on `each.node` whose `each.key` holds what it is found by, before slice (b) or after."""
    rows = [row for row in _rows_where(sheet, h["Node"], (each.node,))
            if sheet.cell(row, h[each.key]).value in (each.found_by, each.found_after)]
    if len(rows) != 1:
        raise RulingError(f"Passive Effects: {len(rows)} rows on {each.node} hold {each.found_by} or "
                          f"{each.found_after} under {each.key}, not 1. Nothing was written")
    return rows[0]


def _passive_effects(book, plan: _Plan) -> None:
    sheet = book["Passive Effects"]
    h = _headers(sheet)
    for node, stat, values in PASSIVE_CELLS:
        rows = [row for row in _rows_where(sheet, h["Node"], (node,))
                if sheet.cell(row, h["Stat"]).value in (stat, _FOUND_AFTER[(node, stat)])]
        if len(rows) != 1:
            raise RulingError(f"Passive Effects: {len(rows)} rows on {node} state {stat} or what replaces it, not 1. "
                              "Nothing was written")
        for column, (before, after) in values.items():
            plan.cell(sheet, rows[0], h[column], before, after, f"Passive Effects {node} {stat} {column}")

    for each in SLICE_B_CELLS:
        row = _slice_b_row(sheet, h, each)
        for column, (before, after) in each.values.items():
            plan.cell(sheet, row, h[column], before, after,
                      f"Passive Effects {each.node} {each.found_by} {column}")

    expired = [row for row in _rows_where(sheet, h["Node"], (OATH,))
               if sheet.cell(row, h["Action Event"]).value == SCRAP_MINES_EXPIRED["Action Event"]]
    if not expired:
        plan.report.append(f"Passive Effects {OATH} option {SCRAP_MINES_OPTION} gadget_expired: already gone; "
                           "left alone")
        return
    if len(expired) != 1:
        raise RulingError(f"Passive Effects: {len(expired)} rows on {OATH} act on gadget_expired, not 1. "
                          "Nothing was written")
    row = expired[0]
    for column, wanted in SCRAP_MINES_EXPIRED.items():
        if not _same(sheet.cell(row, h[column]).value, wanted):
            raise RulingError(f"Passive Effects {OATH} gadget_expired row's {column} is "
                              f"{sheet.cell(row, h[column]).value!r}, not {wanted!r}. Nothing was written")
    plan.deletes.append((sheet, row))
    plan.report.append(f"Passive Effects {OATH} option {SCRAP_MINES_OPTION} gadget_expired (sheet row {row}): "
                       "deleted")


def _snapshot(sheet) -> dict:
    return {(cell.row, cell.column): cell.value for row in sheet.iter_rows() for cell in row
            if cell.value is not None}


def _workbook(path: pathlib.Path, check_only: bool) -> list[str]:
    book = openpyxl.load_workbook(path)
    plan = _Plan()
    _weapon_skills(book, plan)
    _enchantments(book, plan)
    _passive_effects(book, plan)
    pending = len(plan.writes) + len(plan.deletes)
    if pending and not check_only:
        touched = {sheet.title for sheet, *_ in plan.writes} | {sheet.title for sheet, _ in plan.deletes}
        others = {s.title: _snapshot(s) for s in book.worksheets if s.title not in touched}
        for sheet, row, column, value in plan.writes:
            sheet.cell(row, column).value = value
        for sheet, row in sorted(plan.deletes, key=lambda each: each[1], reverse=True):
            sheet.delete_rows(row)
        book.save(path)
        # READ BACK FROM DISK: every sheet this run did not touch is as it was.
        after = openpyxl.load_workbook(path)
        for title, cells in others.items():
            if _snapshot(after[title]) != cells:
                raise RulingError(f"the sheet {title!r} changed on saving, and this run did not write it")
    plan.report.append(f"{pending} cell or row change(s) {'to make' if check_only else 'made'}")
    return plan.report


# --------------------------------------------------------------------------
# The tree file
# --------------------------------------------------------------------------

def _quoted(sentence: str) -> str:
    """The sentence as the tree file spells it, inside its quotes."""
    return json.dumps(sentence, ensure_ascii=False)


def _descriptions_named(data, name: str) -> list[str]:
    """Every description beside `name`, anywhere in the file: a node's, or a capstone option's."""
    found: list[str] = []

    def walk(value) -> None:
        if isinstance(value, dict):
            if value.get("name") == name and isinstance(value.get("description"), str):
                found.append(value["description"])
            for each in value.values():
                walk(each)
        elif isinstance(value, list):
            for each in value:
                walk(each)
    walk(data)
    return found


def _tree(folder: pathlib.Path, check_only: bool) -> list[str]:
    """The three sentences. Checked whole before the file is written, and every other byte kept."""
    path = folder / TREE
    text = path.read_bytes().decode("utf-8")
    report: list[str] = []
    changed = 0
    for each in SENTENCES:
        current = _descriptions_named(json.loads(text), each.name)
        where = f"{TREE} {each.name!r}"
        if len(current) != 1:
            raise RulingError(f"{where}: {len(current)} sentences carry that name, not 1. Nothing was written")
        if current[0] == each.after:
            report.append(f"{where}: already written; left alone")
            continue
        if current[0] != each.before:
            raise RulingError(f"{where} is {current[0]!r}, neither the old sentence nor the new. Nothing was written")
        if text.count(_quoted(each.before)) != 1:
            raise RulingError(f"{where}: the old sentence is in the file {text.count(_quoted(each.before))} times "
                              "in its expected spelling, not once. Nothing was written")
        text = text.replace(_quoted(each.before), _quoted(each.after))
        changed += 1
        report.append(f"{where}: {'to write' if check_only else 'written'}")
    if changed and not check_only:
        json.loads(text)
        path.write_bytes(text.encode("utf-8"))
    report.append(f"{changed} sentence(s) {'to write' if check_only else 'written'}")
    return report


def apply(path: pathlib.Path = WORKBOOK, folder: pathlib.Path = DOCS, check_only: bool = False) -> list[str]:
    """Everything slice (a) writes; return the report. The last line says whether anything was or would be."""
    if not check_only:
        apply(path, folder, check_only=True)
    report = _workbook(path, check_only)
    cells_pending = not report[-1].startswith("0 cell")
    sentences = _tree(folder, check_only)
    sentences_pending = not sentences[-1].startswith("0 sentence")
    report += sentences
    if not (cells_pending or sentences_pending):
        report.append("everything is already written; nothing written")
    elif check_only:
        report.append("something would be written; nothing written (--check)")
    else:
        report.append("written")
    return report


# --------------------------------------------------------------------------
# Taking it out again
# --------------------------------------------------------------------------

def take_out(path: pathlib.Path, folder: pathlib.Path | None = None) -> None:
    """Put a workbook, and the tree file in `folder` when given, back as they stood before slice (a).

    THE RULING READ BACKWARDS, FOR TESTS, as `tools/apply_aura_reservation_2026_11_27.py`'s `take_out` is: a test that
    holds an earlier script to reproducing the repository's files compares against a copy with this taken out, and
    `tools/tests/test_reapply_saboteur_rework_workbook.py` starts from one. Every value must hold this script's own new
    value, so a copy that does not hold the rework is refused rather than half undone. Scrap Mines' expiry row is put
    back directly below its `gadget_destroyed` row, where it stood.
    """
    book = openpyxl.load_workbook(path)

    sheet = book["Weapon Skills"]
    h = _headers(sheet)
    for each in SKILL_CELLS:
        (row,) = [r for r in _rows_where(sheet, h["Skill Name"], (each.skill,))
                  if sheet.cell(r, h["Shape"]).value == each.shape]
        if not _same(sheet.cell(row, h[each.column]).value, each.after):
            raise RulingError(f"Weapon Skills {each.skill} {each.column} does not hold the rework's value; cannot "
                              "take it out")
        sheet.cell(row, h[each.column]).value = each.before

    sheet = book["Enchantments"]
    for old, new in ((OLD_LONGER_TEXT, NEW_LONGER_TEXT), (OLD_SURVIVE_TEXT, NEW_SURVIVE_TEXT)):
        sheet.cell(_one_row(sheet, 1, (new,)), 1).value = old
    effects = book["Enchantment Effects"]
    h = _headers(effects)
    row = _one_row(effects, h["Enchantment"], (NEW_LONGER,))
    for column, (before, after) in LONGER_EFFECT.items():
        if not _same(effects.cell(row, h[column]).value, after):
            raise RulingError(f"Enchantment Effects {NEW_LONGER} {column} does not hold the rework's value; cannot take "
                              "it out")
        effects.cell(row, h[column]).value = before
    row = _one_row(effects, h["Enchantment"], (SURVIVE,))
    if effects.cell(row, h["Effect"]).value != NEW_SURVIVE_TEXT:
        raise RulingError(f"Enchantment Effects {SURVIVE} does not hold the rework's sentence; cannot take it out")
    effects.cell(row, h["Effect"]).value = OLD_SURVIVE_TEXT

    sheet = book["Passive Effects"]
    h = _headers(sheet)
    for node, stat, values in PASSIVE_CELLS:
        (row,) = [r for r in _rows_where(sheet, h["Node"], (node,))
                  if sheet.cell(r, h["Stat"]).value == _FOUND_AFTER[(node, stat)]]
        for column, (before, after) in values.items():
            if not _same(sheet.cell(row, h[column]).value, after):
                raise RulingError(f"Passive Effects {node} {column} does not hold the rework's value; cannot take it "
                                  "out")
            sheet.cell(row, h[column]).value = before
    for each in SLICE_B_CELLS:
        row = _slice_b_row(sheet, h, each)
        for column, (before, after) in each.values.items():
            if not _same(sheet.cell(row, h[column]).value, after):
                raise RulingError(f"Passive Effects {each.node} {column} does not hold slice (b)'s value; cannot take "
                                  "it out")
            sheet.cell(row, h[column]).value = before
    (destroyed,) = [r for r in _rows_where(sheet, h["Node"], (OATH,))
                    if sheet.cell(r, h["Action Event"]).value == "gadget_destroyed"
                    and _same(sheet.cell(r, h["Option"]).value, SCRAP_MINES_OPTION)]
    if any(sheet.cell(r, h["Action Event"]).value == "gadget_expired" for r in _rows_where(sheet, h["Node"], (OATH,))):
        raise RulingError("Passive Effects still holds Scrap Mines' gadget_expired row; cannot take the rework out")
    sheet.insert_rows(destroyed + 1)
    for column in h.values():
        sheet.cell(destroyed + 1, column).value = sheet.cell(destroyed, column).value
    sheet.cell(destroyed + 1, h["Action Event"]).value = "gadget_expired"
    book.save(path)

    if folder is None:
        return
    tree = folder / TREE
    text = tree.read_bytes().decode("utf-8")
    for each in SENTENCES:
        if text.count(_quoted(each.after)) != 1:
            raise RulingError(f"{TREE} {each.name!r} does not hold the rework's sentence; cannot take it out")
        text = text.replace(_quoted(each.after), _quoted(each.before))
    tree.write_bytes(text.encode("utf-8"))


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; exit 1 if anything would be written")
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--docs", type=pathlib.Path, default=DOCS)
    parser.add_argument("--no-generate", action="store_true", help="write without regenerating the CSVs")
    args = parser.parse_args(argv)
    try:
        report = apply(args.workbook, args.docs, check_only=args.check)
    except RulingError as error:
        print(error)
        return 2
    print("\n".join(report))
    if args.check:
        return 1 if report[-1].endswith("(--check)") else 0
    if args.no_generate or report[-1].startswith("everything"):
        return 0
    result = subprocess.run([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=REPO_ROOT)
    if result.returncode != 0:
        return result.returncode
    print("Now rebuild the assets: python tools/run_editor_python.py tools/generate_datatable_assets.py")
    return 0


if __name__ == "__main__":
    sys.exit(main())
