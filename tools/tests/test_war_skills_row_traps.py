"""W8, a trap that casts its own row, on the generator's side. Issue #2972, slice WS3.

The War weapon skills plan (`.claude/windows/war_skills_plan.md`), W8: "Trigger radius, arming, used up once; reuses the
skill-trap machinery, but casts the row instead of the slot". `PlacesTrap=1` on a Strike or a Projectile, with
`TriggerRadius=<metres>` and `ArmingSeconds=<seconds>` beside it. Five rows need nothing more: Bolt Trap
(`War_2H_Crossbow_Special`), Proximity Mine (`War_Dagger_Special`), Snare Line (`War_Whip_Special`), Impaler
(`War_Spear_Heavy`) and Gut Wire (`War_Dagger_Heavy`). Vanishing Trap, Death by a Thousand Cuts, Grapple and Artillery
Barrage need more than W8. Grapple and Artillery Barrage were shaped by the rest of the slice, with a trap a row leaves
and a delayed cast (`test_war_skills_left_trap_and_delay.py`); the other two stay unshaped.

EACH KEY IS SHOWN BOTH WAYS, accepted and refused. The Unreal tests read the five cells from
`CataclysmWarSkillsTests.cpp`, compared here with the generated table's.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "sim"))

import generate_datatables as gen  # noqa: E402
import reapply_war_skills_workbook as war  # noqa: E402
import reapply_saboteur_rework_workbook as saboteur  # noqa: E402
import skill_damage  # noqa: E402
from cataclysm_sim import enemy_abilities  # noqa: E402

WHERE = "Weapon Skills row (War W8)"
PARSER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmSkillShape.cpp"
UNREAL_TESTS = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Tests" / "CataclysmWarSkillsTests.cpp"
WEAPON_SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

BOLT_TRAP = ("PlacesTrap=1; TriggerRadius=3; Range=14; Radius=0.5; Speed=3000; ForcedMovement=Pin; "
             "ForcedMovementDuration=2")
PROXIMITY_MINE = "PlacesTrap=1; ArmingSeconds=0.5; Radius=3; Angle=360; Ailment=Bleed"
#: SNARE LINE AND IMPALER, MADE DISTINCT by the owner's "Yes, make them distinct (Rec.)" and the coordinating session's
#: rulings of 2026-11-28: shapes and sentences verbatim.
SNARE_LINE = ("PlacesTrap=1; TriggerRadius=4; Radius=4; Angle=360; MaxTargets=1; ForcedMovement=Pull,Pin; "
              "ForcedMovementDuration=3; Ailment=Bleed")
IMPALER = "PlacesTrap=1; TriggerRadius=1.5; Radius=2; Angle=360; ForcedMovement=Pin; ForcedMovementDuration=2"
#: The two sentences as ruled in slice WS3, with the word "physical" dropped since by issue #3042 (the coordinating
#: session's ruling of 2026-12-02, which reopens these two rulings for that word only): the game has no physical damage
#: type.
SNARE_LINE_SENTENCE = ("Lay a whip trap on the ground. When an enemy comes within 4 meters, the whip lashes out, drags it "
                       "back to the trap and holds it there for 3 seconds, dealing a burst of damage and applying "
                       "bleed.")
IMPALER_SENTENCE = ("Drive your spear into the ground with force, creating a spike trap. When an enemy walks over it, "
                    "spikes erupt in a 2 meter circle, dealing heavy damage to every enemy in it and pinning "
                    "them in place for 2 seconds.")
#: Snare Line's Tags cell in the workbook before the ruling, and what the ruling makes it: `Type.Deployable` replaced by
#: `Type.Trap` in its place, nothing else. The generated table adds the slot tag at the end.
SNARE_LINE_TAGS_BEFORE = "Item.Weapon.Whip, Element.War, Type.Deployable, Keyword.CC, Keyword.DoT.Bleed"
SNARE_LINE_TAGS_AFTER = "Item.Weapon.Whip, Element.War, Type.Trap, Keyword.CC, Keyword.DoT.Bleed"
GUT_WIRE = ("PlacesTrap=1; ArmingSeconds=0; LaidAsWire=1; LaidAhead=1; TriggerRadius=1.25; Radius=1; Angle=360; "
            "MaxTargets=1; Ailment=Bleed; AilmentMagnitude=2")

#: (row name, skill name, shape, cell, the constant in the Unreal tests, (weapon, slot), the pieces it needs)
ROWS = (
    ("War_2H_Crossbow_Special", "Bolt Trap", "Projectile", BOLT_TRAP, "BoltTrapCell", ("2H Crossbow", "Special"),
     ("W8",)),
    ("War_Dagger_Special", "Proximity Mine", "Strike", PROXIMITY_MINE, "ProximityMineCell", ("Dagger", "Special"),
     ("W8",)),
    ("War_Whip_Special", "Snare Line", "Strike", SNARE_LINE, "SnareLineCell", ("Whip", "Special"), ("W8",)),
    ("War_Spear_Heavy", "Impaler", "Strike", IMPALER, "ImpalerCell", ("Spear", "Heavy"), ("W8",)),
    ("War_Dagger_Heavy", "Gut Wire", "Strike", GUT_WIRE, "GutWireCell", ("Dagger", "Heavy"), ("W8", "W2")),
)

#: The trap rows W8 does not complete, by row name. Grapple (`War_Crossbow_Movement`) and Artillery Barrage
#: (`War_Crossbow_Ultimate`) were shaped by the rest of slice WS3 (`test_war_skills_left_trap_and_delay.py`); Vanishing
#: Trap and Death by a Thousand Cuts were shaped by slice WS4c (`test_war_skills_ws4c.py`) with the pieces W8 lacked,
#: and neither states `PlacesTrap`: each LEAVES its traps beside what it does.
NOT_W8 = ("War_Dagger_Movement", "War_Dagger_Ultimate")


def parse(text: str, shape: str) -> dict[str, str]:
    return gen.parse_shape_params(text, shape, WHERE)


def refused(text: str, shape: str) -> str:
    with pytest.raises(gen.DataError) as raised:
        parse(text, shape)
    return str(raised.value)


def generated_rows() -> dict[str, dict[str, str]]:
    with WEAPON_SKILLS.open(encoding="utf-8", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


@pytest.mark.parametrize("row", ROWS, ids=[row[1] for row in ROWS])
def test_each_rows_cell_is_accepted_and_places_a_trap(row):
    _name, _skill, shape, cell, _constant, _place, _needs = row
    assert parse(cell, shape)["PlacesTrap"] == "1"


def test_the_five_cells_read_what_the_sentences_say():
    bolt = parse(BOLT_TRAP, "Projectile")
    assert (bolt["TriggerRadius"], bolt["ForcedMovement"], bolt["ForcedMovementDuration"]) == ("3", "Pin", "2")
    assert "ArmingSeconds" not in bolt, "Bolt Trap states no arming time, so it keeps the machinery's 1 s"
    mine = parse(PROXIMITY_MINE, "Strike")
    assert (mine["ArmingSeconds"], mine["Radius"], mine["Ailment"]) == ("0.5", "3", "Bleed")
    assert "TriggerRadius" not in mine and "MaxTargets" not in mine, "the mine's blast takes all caught in it"
    snare = parse(SNARE_LINE, "Strike")
    assert (snare["ForcedMovement"], snare["ForcedMovementDuration"], snare["MaxTargets"]) == ("Pull,Pin", "3", "1")
    impaler = parse(IMPALER, "Strike")
    assert (impaler["ForcedMovement"], impaler["ForcedMovementDuration"]) == ("Pin", "2")
    assert "MaxTargets" not in impaler, "Impaler strikes every enemy in its 2 m circle"
    wire = parse(GUT_WIRE, "Strike")
    assert (wire["ArmingSeconds"], wire["Ailment"], wire["AilmentMagnitude"]) == ("0", "Bleed", "2")


@pytest.mark.parametrize(("text", "says"), [
    ("PlacesTrap=0; Radius=1; Angle=360", "PlacesTrap=0 must be 1"),
    ("PlacesTrap=2; Radius=1; Angle=360", "PlacesTrap=2 must be 1"),
    ("PlacesTrap=yes; Radius=1; Angle=360", "not a number"),
    ("PlacesTrap=1; TriggerRadius=0; Radius=1; Angle=360", "TriggerRadius=0 must be above nought"),
    ("PlacesTrap=1; TriggerRadius=-1.5; Radius=1; Angle=360", "must be above nought"),
    ("PlacesTrap=1; ArmingSeconds=-0.5; Radius=1; Angle=360", "must not be below nought"),
    ("TriggerRadius=2; Radius=1; Angle=360", "not PlacesTrap=1"),
    ("ArmingSeconds=0; Radius=1; Angle=360", "not PlacesTrap=1"),
    ("PlacesTrap=1; Radius=1", "state Angle=360"),
    ("PlacesTrap=1; Radius=1; Angle=90", "state Angle=360"),
    ("PlacesTrap=1; Radius=1; Angle=360; ChargeTime=1", "ChargeTime=1"),
    ("PlacesTrap=1; Radius=1; Angle=360; DisarmsUntilRecalled=1", "DisarmsUntilRecalled=1"),
])
def test_a_bad_strike_trap_is_refused_with_the_reason(text, says):
    assert says in refused(text, "Strike")


@pytest.mark.parametrize(("text", "says"), [
    ("PlacesTrap=1; Range=14; Radius=0.5; Speed=3000; Count=3; Duration=3; Interval=1", "Count=3"),
    ("PlacesTrap=1; Range=14; Radius=0.5; Speed=3000; TriggerRadius=0", "must be above nought"),
    ("Range=14; Radius=0.5; Speed=3000; TriggerRadius=3", "not PlacesTrap=1"),
])
def test_a_bad_projectile_trap_is_refused_with_the_reason(text, says):
    assert says in refused(text, "Projectile")


def test_the_controls_of_the_refusals_are_accepted():
    """A Projectile's trap needs no Angle, a nought arming time is allowed, and a row stating none of the keys reads."""
    assert parse("PlacesTrap=1; Range=14; Radius=0.5; Speed=3000", "Projectile")["PlacesTrap"] == "1"
    assert parse("PlacesTrap=1; ArmingSeconds=0; Radius=1; Angle=360", "Strike")["ArmingSeconds"] == "0"
    assert "PlacesTrap" not in parse("Radius=1; Angle=90", "Strike")


#: SINCE SLICE WS4c a Movement's and a self buff's LEFT trap read W8's two figures too (Vanishing Trap's 1.5 m trigger
#: and instant arming, Death by a Thousand Cuts' 0.5 s arming); `PlacesTrap` stays the Strike's and the Projectile's.
SHAPES_READING_A_TRAPS_FIGURES = {"PlacesTrap": (), "TriggerRadius": ("SelfBuff", "Movement"),
                                  "ArmingSeconds": ("SelfBuff", "Movement")}


@pytest.mark.parametrize("key", sorted(gen.ROW_TRAP_PARAMS))
@pytest.mark.parametrize("shape", ["SelfBuff", "Movement", "Summon", "Deployable", "Aura", "Debuff"])
def test_each_key_is_the_strike_and_the_projectile_alone(key, shape):
    """Only the shapes whose trap reads the keys accept them; elsewhere they would do nothing."""
    if shape in SHAPES_READING_A_TRAPS_FIGURES[key]:
        assert key in gen.SHAPE_PARAMS[shape]
    else:
        assert f"has no parameter '{key}'" in refused(f"Radius=3; {key}=1", shape)


def test_the_simulation_mirror_holds_the_three_keys_on_the_same_two_shapes():
    for shape, params in enemy_abilities.SHAPE_PARAMS.items():
        holds = gen.ROW_TRAP_PARAMS <= set(params)
        assert holds == (shape in ("Strike", "Projectile")), shape


def test_the_cpp_reader_reads_and_refuses_the_three_keys():
    source = PARSER.read_text(encoding="utf-8")
    for key in sorted(gen.ROW_TRAP_PARAMS):
        assert f'Key.Equals(TEXT("{key}")' in source, f"{PARSER.name} does not read {key}"
    for refusal in ("PlacesTrap=%s must be 1", "TriggerRadius=%s must be above nought",
                    "ArmingSeconds=%s must not be below nought",
                    "TriggerRadius and ArmingSeconds need PlacesTrap=1"):
        assert refusal in source, f"{PARSER.name} no longer refuses with '{refusal}'"


def test_the_generated_rows_and_the_unreal_tests_state_the_five_cells():
    rows = generated_rows()
    source = UNREAL_TESTS.read_text(encoding="utf-8")
    own_damage = {name: figure.damage for slot in skill_damage.BATCH_SLOTS
                  for name, figure in skill_damage.figures(skill_damage.csv_rows(), slot).items()}
    assert {"Impaler", "Gut Wire"} <= set(own_damage), "the two Heavy traps are no longer rows the method sets"
    for row_name, skill, shape, cell, constant, _place, _needs in ROWS:
        row = rows[row_name]
        assert (row["SkillName"], row["Shape"], row["ShapeParams"]) == (skill, shape, cell), row_name
        # A HEAVY TRAP STATES ITS OWN DAMAGE since the per-skill damage ruling of 2026-12-03 (`tools/skill_damage.py`),
        # which gives every Heavy strike and projectile its own figure; until then "Heavy damage" was the slot's cell,
        # as every War row's was. A trap of a slot the method does not set yet still states none.
        assert float(row["DamagePercent"]) == float(own_damage.get(skill, -1.0)), row_name
        stated = re.search(rf'{constant}\s*=\s*TEXT\(((?:\s*"[^"]*")+)\s*\)', source)
        assert stated, f"{constant} was not found in {UNREAL_TESTS.name}"
        joined = "".join(re.findall(r'"([^"]*)"', stated.group(1)))
        assert joined == cell, f"{constant} holds {joined!r}; the table holds {cell!r}"


def test_the_trap_rows_w8_does_not_complete_leave_their_traps_rather_than_place_one():
    """UNSHAPED UNTIL SLICE WS4c. Each is shaped now, keeps `Type.Trap`, and leaves its traps (no `PlacesTrap`)."""
    rows = generated_rows()
    for row_name in NOT_W8:
        params = parse(rows[row_name]["ShapeParams"], rows[row_name]["Shape"])
        assert rows[row_name]["Shape"] in ("Movement", "SelfBuff"), row_name
        assert "PlacesTrap" not in params, f"{row_name} leaves its traps beside what it does; it places none instead"
        assert gen.LEFT_TRAP_KEYS & set(params), row_name
        assert "Type.Trap" in rows[row_name]["Tags"], row_name


def test_the_reapply_script_writes_the_five_rows_whole():
    by_place = {(row.weapon, row.slot): row for row in war.ROWS}
    assert "W8" in war.BUILT and "W8" in war.KNOWN_PIECES
    for _row_name, _skill, shape, cell, _constant, place, needs in ROWS:
        row = by_place[place]
        assert (row.shape, row.params, row.needs) == (shape, cell, needs), place
        assert row.works, place


# ---------------------------------------------------------------------------
# Snare Line and Impaler made distinct (the rulings of 2026-11-28).
# ---------------------------------------------------------------------------

@pytest.mark.parametrize(("row_name", "skill", "cell", "sentence"), [
    ("War_Whip_Special", "Snare Line", SNARE_LINE, SNARE_LINE_SENTENCE),
    ("War_Spear_Heavy", "Impaler", IMPALER, IMPALER_SENTENCE),
], ids=["Snare Line", "Impaler"])
def test_the_two_ruled_rows_carry_their_shape_and_sentence_verbatim(row_name, skill, cell, sentence):
    row = generated_rows()[row_name]
    assert (row["SkillName"], row["Shape"], row["ShapeParams"]) == (skill, "Strike", cell)
    # AND THE SABOTEUR REWORK'S CLAUSE AFTER IT, the coordinating session's ruling of 2026-12-02 for the five trap skills,
    # written by `tools/reapply_saboteur_rework_workbook.py`: the ruled sentence is otherwise unchanged.
    assert row["SkillDescription"] == sentence + saboteur.TRAP_RESERVE_CLAUSE


def test_the_reapply_script_writes_the_two_ruled_sentences_and_replaces_the_old_cells():
    by_place = {(row.weapon, row.slot): row for row in war.ROWS}
    snare, impaler = by_place[("Whip", "Special")], by_place[("Spear", "Heavy")]
    # THE WS3 RECORD KEEPS THE SENTENCE AS RULED, "physical" included; the script then drops that word (issue #3042,
    # `PHYSICAL_DROPPED`), and what it writes is the pinned sentence.
    assert snare.reword is not None
    assert snare.reword[1].replace(*war.PHYSICAL_DROPPED[("Whip", "Special")]) == SNARE_LINE_SENTENCE
    assert impaler.reword is not None
    assert impaler.reword[1].replace(*war.PHYSICAL_DROPPED[("Spear", "Heavy")]) == IMPALER_SENTENCE
    # WHAT AN EARLIER RUN WROTE, which is all the script will overwrite in their Shape Params cells.
    assert snare.replaces == ("PlacesTrap=1; TriggerRadius=1.5; Radius=1; Angle=360; MaxTargets=1; ForcedMovement=Pin; "
                              "ForcedMovementDuration=3; Ailment=Bleed")
    assert impaler.replaces == ("PlacesTrap=1; TriggerRadius=1.5; Radius=1; Angle=360; MaxTargets=1; "
                                "ForcedMovement=Pin; ForcedMovementDuration=2")
    assert snare.tags == ("Type.Deployable", "Type.Trap")
    assert impaler.tags is None, "Impaler's Tags cell is not part of the ruling"
    # SNARE LINE AND, SINCE SLICE WS4b, PHALANX STANCE and, SINCE SLICE WS4d, SHIELD WALL (both of which lose
    # Type.Deployable) are the rows whose Tags it writes.
    tag_writers = [(row.weapon, row.slot) for row in war.ROWS if row.tags]
    assert tag_writers == [("Whip", "Special"), ("Spear", "Support"), ("Shield", "Special")], tag_writers


def test_snare_lines_tags_swap_deployable_for_trap_and_keep_everything_else():
    tags = generated_rows()["War_Whip_Special"]["Tags"]
    names = [tag.strip() for tag in tags.split(",")]
    assert "Type.Trap" in names and "Type.Deployable" not in names
    # EVERYTHING ELSE KEPT, IN ITS ORDER: the cell before the ruling with the one tag swapped, and the slot tag the
    # generator adds.
    assert SNARE_LINE_TAGS_BEFORE.replace("Type.Deployable", "Type.Trap") == SNARE_LINE_TAGS_AFTER
    assert tags == f"{SNARE_LINE_TAGS_AFTER}, Slot.Special"


def test_the_pull_moves_before_the_pin_holds_and_hauls_the_whole_way():
    """`Pull` and `Pin` in that order, as The Gathering's `Pull, Knockdown`; no distance stated, which is the whole way."""
    snare = parse(SNARE_LINE, "Strike")
    assert [one.strip() for one in snare["ForcedMovement"].split(",")] == ["Pull", "Pin"]
    assert "ForcedMovementDistance" not in snare
    # SET OFF ONLY FROM WHERE THE STRIKE REACHES: cast from the trap, a strike shorter than the trigger radius would miss
    # the enemy that set it off.
    assert float(snare["Radius"]) >= float(snare["TriggerRadius"])


@pytest.fixture(scope="module")
def workbook():
    openpyxl = pytest.importorskip("openpyxl")
    if not war.WORKBOOK.is_file():
        pytest.skip(f"{war.WORKBOOK.name} is not present")
    return openpyxl.load_workbook(war.WORKBOOK)


def snare_line_tags_cell(book):
    sheet = book[war.SKILLS_SHEET]
    columns = war.death.header_of(sheet, (war.WEAPON, war.DAMAGE, war.SLOT, war.TAGS))
    for cells in sheet.iter_rows(min_row=2):
        if (cells[columns[war.WEAPON] - 1].value, cells[columns[war.DAMAGE] - 1].value,
                cells[columns[war.SLOT] - 1].value) == ("Whip", "War", "Special"):
            return sheet.cell(cells[0].row, columns[war.TAGS])
    raise AssertionError("War Whip Special is not in the workbook")


def test_the_workbook_holds_the_ruled_tags_and_the_script_has_nothing_to_write(workbook):
    assert snare_line_tags_cell(workbook).value == SNARE_LINE_TAGS_AFTER
    assert war.plan(workbook) == []


def test_on_the_old_tags_the_script_writes_exactly_the_one_tags_cell(workbook):
    cell = snare_line_tags_cell(workbook)
    held = cell.value
    try:
        cell.value = SNARE_LINE_TAGS_BEFORE
        writes = war.plan(workbook)
        assert [(write.what, write.before, write.after) for write in writes] == [
            ("War Whip Special Tags", SNARE_LINE_TAGS_BEFORE, SNARE_LINE_TAGS_AFTER)]
        # A CELL HOLDING NEITHER IS SOMEBODY ELSE'S EDIT, AND REFUSED.
        cell.value = "Item.Weapon.Whip, Element.War, Keyword.CC, Keyword.DoT.Bleed"
        with pytest.raises(war.ApplyError, match="Tags holds neither"):
            war.plan(workbook)
    finally:
        cell.value = held
