"""Issue #3019, both halves, on the generator's and the engine's side.

THE RULING, the coordinating session's of 2026-12-02 on issue #3019:

1. The three spinning Ultimates -- Pyroclasm, Annihilator and Bladestorm -- spread the Ultimate's 400% over the WHOLE
   CAST, as Living Pyre spreads it over its six pulses (66.67% a pulse). It reopens the same session's ruling of
   2026-11-28 that each swing takes the slot's figure, which made a cast about 3,100%. A 3 s spin at 0.5 s swings at
   the press and six times after, seven swings, so each row stated 57.14% a swing. Pyroclasm's and Annihilator's
   closing 300%, which their sentences state, is their own and is kept.
   A JUDGEMENT, KEPT BY THE COORDINATING SESSION ON 2026-12-02: the swings share the 400% and the closing hit keeps
   its own 300%, so a cast is about 700% for Pyroclasm and Annihilator and 400% for Bladestorm, against Requiem's
   375% to 500% (250%, 1% more for each Fervour spent, 50 to 100 Fervour on a 100-point bar; at most 700%).
   REPLACED ON 2026-12-22 by the owner's ruling of the day before: an Ultimate that keeps its user from attacking deals
   450% for every second it lasts, about 1,350% over these three seconds, the closing 300% included.
   `tools/tests/test_many_hit_ultimates.py` holds that. The spins' swing count and the two scripts stay held here.
2. "'increased spell damage' raises the WHOLE spell hit wherever it stands ALONE. Your double-count reason applies
   only to sentences written as an attack row plus a spell row." (the coordinating session, 2026-12-02). In the
   engine an increase marked `FCataclysmStatModifier::bStandsAlone` joins the blow's increases bucket
   (`UCataclysmAbilitySystemComponent::RaisesAWholeSpellHit`). The writers mark it from the data: every gear implicit
   and affix; a passive row whose node, in the same option, writes no `attack_damage` row of the same kind; an
   enchantment row whose enchantment writes none; a random buff line whose buff has none. The spell half of an
   attack-plus-spell pair keeps raising the flat spell damage alone.

WHAT THIS READS: the generated `WeaponSkills.csv`, `SkillSlots.csv` and `ItemBases.csv`, the two re-apply scripts that
write the three cells, and the C++ that counts a spin's swings and splits the spell damage. The Unreal tests measure
the casts and the hits (`CataclysmAuraDamageTests.cpp`, `CataclysmConditionalDamageTests.cpp`); this holds the data
they read and the figures they expect to the same numbers.
"""

from __future__ import annotations

import csv
import math
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import reapply_pyroclasm_whole_cast_workbook_edit as pyroclasm  # noqa: E402
import reapply_war_skills_workbook as war  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"
WEAPON_SKILLS = DATA / "WeaponSkills.csv"
SKILL_SLOTS = DATA / "SkillSlots.csv"
ITEM_BASES = DATA / "ItemBases.csv"
AFFIXES = DATA / "Affixes.csv"
PASSIVE_EFFECTS = DATA / "PassiveEffects.csv"
PASSIVE_NODES = DATA / "PassiveNodes.csv"
ENCHANTMENT_EFFECTS = DATA / "EnchantmentEffects.csv"
ITEM = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Items" / "CataclysmItem.cpp"
PASSIVE_TREE = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmPassiveTree.cpp"
ABILITIES = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"
TEMPLATES = ABILITIES / "CataclysmSkillTemplates.cpp"
COMPONENT = ABILITIES / "CataclysmAbilitySystemComponent.cpp"
EFFECTS = ABILITIES / "CataclysmSkillEffects.cpp"
TESTS = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Tests"
AURA_TESTS = TESTS / "CataclysmAuraDamageTests.cpp"
SPELL_TESTS = TESTS / "CataclysmConditionalDamageTests.cpp"

#: The figure ruled on 2026-12-02, which Pyroclasm's script wrote: the Ultimate's 400 over seven swings.
PER_SWING = 57.14

#: (row name, skill name, its percent a swing since 2026-12-22, its closing hit's own percent, or None)
SPINS = (
    ("Demonic_Greataxe_Ultimate", "Pyroclasm", 150.0, 300.0),
    ("War_Greataxe_Ultimate", "Annihilator", 150.0, 300.0),
    ("War_Sword_Ultimate", "Bladestorm", 195.0, None),
)


def rows() -> dict[str, dict[str, str]]:
    with WEAPON_SKILLS.open(encoding="utf-8-sig", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


def params(row: dict[str, str]) -> dict[str, str]:
    found = {}
    for piece in (row["ShapeParams"] or "").split(";"):
        key, _, value = piece.partition("=")
        if key.strip():
            found[key.strip()] = value.strip()
    return found


def ultimate_slot_percent() -> float:
    with SKILL_SLOTS.open(encoding="utf-8-sig", newline="") as handle:
        slots = {row["Slot"]: row for row in csv.DictReader(handle)}
    return float(slots["Ultimate"]["DamagePercent"])


def swings_a_cast(row: dict[str, str]) -> int:
    """A swing at the press and one every Interval up to and including the one due at Duration, as
    `UCataclysmStrikeSkill::RepeatsInTheSpin` counts them, with the same hair before rounding down."""
    shape = params(row)
    return 1 + math.floor(float(shape["Duration"]) / float(shape["Interval"]) + 1.0e-3)


def function_body(source: str, signature: str) -> str:
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


def test_the_ultimate_slot_is_the_four_hundred_the_ruling_spreads():
    assert ultimate_slot_percent() == 400.0


def test_each_spinning_ultimate_states_its_figure_a_swing_and_makes_seven():
    table = rows()
    for name, skill, a_swing, closing in SPINS:
        row = table[name]
        assert row["SkillName"] == skill, name
        assert row["Shape"] == "Strike", name
        assert float(row["DamagePercent"]) == a_swing, (name, row["DamagePercent"])
        assert swings_a_cast(row) == 7, (name, row["ShapeParams"])
        stated = params(row).get("FinalHitPercent")
        assert (float(stated) if stated else None) == closing, (name, stated)


def test_living_pyre_the_control_still_spreads_the_same_figure_over_six_pulses():
    row = rows()["Demonic_Fist_Ultimate"]
    assert row["SkillName"] == "Living Pyre"
    assert float(row["DamagePercent"]) == 66.67
    shape = params(row)
    pulses = math.floor(float(shape["Duration"]) / float(shape["Interval"]) + 1.0e-3)
    assert pulses == 6
    assert abs(66.67 * pulses - ultimate_slot_percent()) <= 0.05


def test_every_spinning_strike_lasts_a_whole_number_of_intervals():
    """`UCataclysmStrikeSkill::Finish` says the last repeat and the finish fall due together for every spinning row,
    which is why it makes the swing due at that instant itself. That holds only while every spin's duration is a whole
    number of its intervals."""
    spinning = [row for row in rows().values()
                if row["Shape"] == "Strike" and "Duration" in params(row) and "Interval" in params(row)]
    assert len(spinning) >= 5
    for row in spinning:
        quotient = float(params(row)["Duration"]) / float(params(row)["Interval"])
        assert abs(quotient - round(quotient)) < 1.0e-6, (row["Name"], row["ShapeParams"])


def test_the_reapply_scripts_write_the_three_cells_and_nothing_else_of_the_spins():
    by_place = {(row.weapon, row.slot): row for row in war.ROWS}
    assert by_place[("Greataxe", "Ultimate")].damage == (None, 150)
    assert by_place[("Sword", "Ultimate")].damage == (None, 195)
    assert ("Whip", "Ultimate") in by_place and by_place[("Whip", "Ultimate")].damage is None
    assert pyroclasm.PER_SWING == PER_SWING == round(pyroclasm.ULTIMATE_PERCENT / pyroclasm.SWINGS_A_CAST, 2)
    assert pyroclasm.EDITS == (("Weapon Skills", "Skill Name", "Pyroclasm", "Damage Percent", None, PER_SWING),)


def test_a_spin_makes_its_whole_count_whichever_of_its_two_timers_runs_first():
    source = TEMPLATES.read_text(encoding="utf-8")
    repeat = function_body(source, "void UCataclysmStrikeSkill::Repeat()")
    finish = function_body(source, "void UCataclysmStrikeSkill::Finish()")
    count = function_body(source, "int32 UCataclysmStrikeSkill::RepeatsInTheSpin() const")
    assert "SpinRepeatsMade >= RepeatsInTheSpin()" in repeat
    assert "SpinRepeatsMade < RepeatsInTheSpin()" in finish
    assert finish.index("RepeatsInTheSpin()") < finish.index("FinalHitPercent")
    # THIS SPIN'S INTERVAL ONCE STARTED, the row's before: equal at the weapon's own rate, which is what
    # `swings_a_cast` models (attack speed's intervals, 2026-12-14).
    assert "SpinInterval > 0.0f ? SpinInterval : Params.Interval" in count
    assert "FloorToInt(Params.Duration / Interval" in count


def test_the_unreal_tests_expect_the_rows_figure_and_count():
    source = AURA_TESTS.read_text(encoding="utf-8")
    assert source.count("Row.DamagePercent, 150.0f") == 2 and source.count("Row.DamagePercent, 195.0f") == 1
    assert source.count("Spun.RepeatsInTheSpin, 6") == 3
    assert "Row.DamagePercent, 66.67f" in source


def read(path: pathlib.Path) -> list[dict[str, str]]:
    with path.open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def spell_increases_by_whether_they_stand_alone(rows: list[dict[str, str]], key: str, same: tuple[str, ...]):
    """The engine's rule, read off a CSV: a `spell_damage` increase stands alone unless a row of the same `key` (and
    the same `same` columns) writes `attack_damage` in the same kind. Answers (standing alone, halves of a pair)."""
    by_key: dict[str, list[dict[str, str]]] = {}
    for row in rows:
        by_key.setdefault(row[key], []).append(row)
    alone, paired = [], []
    for row in rows:
        if row["Stat"] != "spell_damage" or row["ValueKind"] != "increased":
            continue
        partner = any(other["Stat"] == "attack_damage" and other["ValueKind"] == row["ValueKind"]
                      and all(other[column] == row[column] for column in same) for other in by_key[row[key]])
        (paired if partner else alone).append(row)
    return alone, paired


def test_the_only_implicits_on_spell_damage_are_the_wands_the_staffs_and_the_codexs():
    """Every implicit on the stat stands alone, as every gear line does. The Codex is a relic of the 126 bases of
    2026-12-30 (the owner's page: "+14 → 35% spell damage"), so its line raises the whole hit of a spell as the Wand's
    does. The four later wands and the four later staffs carry other second stats and none on this one."""
    found = {}
    for row in read(ITEM_BASES):
        for index in (1, 2):
            if row[f"Implicit{index}Stat"] == "spell_damage":
                found[row["Name"]] = (row[f"Implicit{index}Kind"], float(row[f"Implicit{index}Value"]))
    assert found == {"Weapon_Wand": ("increased", 18.0), "Weapon_Staff": ("increased", 32.0),
                     "Relic_Codex": ("increased", 35.0)}


def test_the_rolled_spell_damage_affix_exists_and_no_hybrid_affix_has_a_spell_half():
    """`UCataclysmItemModifiers::ModifiersFor` marks every gear line as standing alone. That is right only while no
    hybrid affix pairs an attack half with a spell half; a hybrid with a spell half would be a pair and has to be
    decided before it ships."""
    rows = read(AFFIXES)
    by_name = {row["Name"]: row for row in rows}
    spell = [row for row in rows if row["Stat"] == "spell_damage"]
    assert [(row["Name"], row["ValueKind"]) for row in spell] == [("Stat_Increased_spell_damage", "increased")]
    for row in rows:
        halves = [by_name.get(row[column]) for column in ("HybridPart1", "HybridPart2") if row[column]]
        assert all(half is None or half["Stat"] != "spell_damage" for half in halves), row["Name"]


def test_the_ritualists_fifteen_spell_damage_rows_stand_alone_and_every_other_spell_row_is_half_of_a_pair():
    """THE RULING NAMES THE RITUALIST'S FIFTEEN, read one at a time on 2026-12-02: each is a sentence of its own about
    spell damage ("+2% increased Spell Damage per point", some with a condition or a second sentence about something
    that is not attack damage). The other 115 passive spell damage increases are each the spell half of a node's
    "increased damage", whose attack half the same node writes in the same option. 77 until the owner's edit of the
    Soul Collector tree on 2026-12-19: Kill Chain's four steps became one row a point (3 fewer), Sapping Cold's three
    (2 fewer), and Claimed's damage became "more". 71 until the owner's edit of the Shadow tree on 2026-12-20, slice
    S2: Wearing Cut's four steps became one row a point (3 fewer). 68 until the Singularity's tree, stage 1, on 2026-12-21,
    whose fourteen nodes of "increased damage" hold fifteen pairs (Gravity two). 83 until the owner's edit of the
    Masochist tree the same day: Deficit's two pairs and Stigmatic's one are gone with their sentences. 80 until
    the Singularity's tree, stage 2, on 2026-12-22: Shoulder to Shoulder, Packed Tight, Toward the Middle and Cut Off.
    84 until The Maw's tree, step 1, the same day: thirteen on twelve nodes, Sharp Teeth holding two.
    97 until the Avatar of Madness' tree, step 1, the same day: fifteen on fourteen nodes, Unease holding two.
    112 until The Maw's step 2, the belly: Full Weight, Acid and Hollow."""
    alone, paired = spell_increases_by_whether_they_stand_alone(read(PASSIVE_EFFECTS), "Node", ("Option",))
    assert len(alone) == 15 and len(paired) == 115, (len(alone), len(paired))
    assert all(row["Node"].startswith("Ritualist_") for row in alone)
    nodes = {row["Name"]: row for row in read(PASSIVE_NODES)}
    for row in alone:
        description = nodes[row["Node"]]["Description"]
        assert "increased Spell Damage" in description, (row["Name"], description)
        assert "attack" not in description.lower(), (row["Name"], description)


def test_two_enchantment_spell_rows_stand_alone_and_the_rest_are_halves_of_pairs():
    alone, paired = spell_increases_by_whether_they_stand_alone(read(ENCHANTMENT_EFFECTS), "Enchantment", ())
    assert sorted(row["Name"] for row in alone) == [
        "Positive_Mana_Weaver_6_Piece_Bonus_You_gain_an_aura_th#2",
        "Positive_Spells_deal_10_20_bonus_damage_for_each_active#1",
    ]
    assert len(paired) == 41


def test_the_writers_mark_what_stands_alone_and_the_rule_reads_the_mark():
    component = COMPONENT.read_text(encoding="utf-8")
    raises = function_body(component, "bool UCataclysmAbilitySystemComponent::RaisesAWholeSpellHit(")
    assert "Row.bStandsAlone" in raises and "ECataclysmStatBucket::Increased" in raises
    assert "GearImplicit" not in raises, "the rule is the mark now, not the source"
    assert "Made.Value.bStandsAlone = !bPaired;" in component, "the random buff table's lines are not marked"
    item = ITEM.read_text(encoding="utf-8")
    assert "Modifier.bStandsAlone = true;" in item, "the gear lines are not marked"
    assert "Modifier.bStandsAlone = !Effects.ContainsByPredicate(" in item, "the enchantment rows are not marked"
    passive = PASSIVE_TREE.read_text(encoding="utf-8")
    assert "Modifier.bStandsAlone = !(Siblings && Siblings->ContainsByPredicate(" in passive
    assert "Other->Option == Effect->Option" in passive


def test_apply_hit_puts_the_increases_that_stand_alone_on_the_whole_hit():
    effects = EFFECTS.read_text(encoding="utf-8")
    assert re.search(r"\+ TrapIncreases \+ SpellParts\.WholeHitIncreases\)", effects), (
        "ApplyHit's increases bucket no longer carries the whole-hit spell increases")
    assert "SpellParts.WholeHitIncreases + ExtraIncreases" in effects
    spells = SPELL_TESTS.read_text(encoding="utf-8")
    for figure in ("1180.0f", "1770.0f", "1600.0f", "1800.0f"):
        assert figure in spells, figure
    assert "Stat_Increased_spell_damage" in spells
    assert "PairHalf.bStandsAlone = false;" in spells and "Alone.bStandsAlone = true;" in spells
    # THE ENCHANTMENT ROWS' MARK HAS ITS OWN UNREAL TEST, through the real granting path (the coordinating session's ask
    # of 2026-12-02).
    assert "AStandaloneSpellDamageEnchantmentRaisesTheWholeHitAndAPairedOneOnlyTheFlatPart" in spells
    assert "UCataclysmItemModifiers::AccumulateEnchantmentsInto(Totals, {Piece}, Effects, Positives, Negatives);" in spells
