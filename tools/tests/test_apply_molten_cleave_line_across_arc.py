"""`tools/apply_molten_cleave_line_across_arc_2026_12_18.py`, run on copies of the real workbook.

WHAT IS HELD. The repository's workbook holds Molten Cleave's line of slag across its arc (`GroundRadius=1.5;
GroundAcrossArc=1`), its Damage Percent at the per-skill damage method's figure for that row, 209, and the enchantment
that throws the line forward (DEM-GAX-H-1, `ground_forward_line_metres` 8), the coordinating session's rulings of
2026-12-18. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes
them back, reproducing the repository's three sheets value for value; a second run writes nothing; a cell holding some
third value is refused with nothing saved; rows moved by another branch are still found by their keys.

THE FIGURES ARE THE METHOD'S. 209 is what `skill_damage.figures` gives the row as it now stands and 186 what it gave
the row before, read here rather than trusted; and the ground is priced by the line's own area
(`skill_costs.ground_radius`).

THE FORWARD LINE HAS A LENGTH AT THE ROW'S OWN WIDTH. The ruling: "Its test must use the workbook's GroundRadius rather
than a value given by hand, so the width it depends on is tested." The Unreal test
`Cataclysm.DemonicDeliveryTwo.MoltenCleavesSlagLiesAcrossItsArcAndARowThrowsItForwardAsAn8MetreLine` does that in
play; the check here reads the same cell out of `game/Data/WeaponSkills.csv`.

THE SCRIPTS THAT WROTE AFTER THIS ONE are taken out of a copy first, the latest first, from the one list in
`tools/tests/enchantment_scripts_in_order.py`, so this round trip compares with the workbook as this script found it.
"""

from __future__ import annotations

import csv
import dataclasses
import math
import pathlib
import re
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import apply_molten_cleave_line_across_arc_2026_12_18 as script  # noqa: E402
import skill_costs as sc  # noqa: E402
import skill_damage as sd  # noqa: E402
from apply_skill_enchantments_2026_12_04 import POSITIVES, WEIGHT  # noqa: E402
from enchantment_scripts_in_order import take_out_after, take_out_once  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects", "Weapon Skills")
#: The forward line's length, from the row, in metres.
FORWARD_LINE_METRES = 8


@pytest.fixture(scope="module")
def repository(tmp_path_factory) -> pathlib.Path:
    """The repository's workbook with every enchantment script that wrote after this one taken out, the latest
    first (`enchantment_scripts_in_order.py`): what this one was written against."""
    workbook = tmp_path_factory.mktemp("as_this_script_found_it") / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    take_out_after(script.__name__, workbook)
    return workbook


@pytest.fixture
def taken_out(tmp_path, repository) -> pathlib.Path:
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(repository, workbook)
    take_out_once(script, workbook)
    return workbook


def _values(path: pathlib.Path, name: str) -> list[tuple]:
    """A sheet's rows, trailing empty cells and trailing empty rows dropped."""
    book = openpyxl.load_workbook(path, read_only=True)
    rows = []
    for row in book[name].iter_rows(values_only=True):
        row = list(row)
        while row and row[-1] is None:
            row.pop()
        rows.append(tuple(row))
    while rows and not rows[-1]:
        rows.pop()
    return rows


def _weapon_skill(name: str) -> dict[str, str]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        (row,) = [row for row in csv.DictReader(handle) if row["SkillName"] == name]
    return row


def test_the_repository_holds_the_edit():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_it_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out, repository):
    report = script.apply(taken_out)
    assert report[-1] == "13 cell(s) written, and read back", report
    for name in SHEETS:
        assert _values(taken_out, name) == _values(repository, name), name
    after_first = taken_out.read_bytes()
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"
    assert taken_out.read_bytes() == after_first


def test_taken_out_molten_cleave_holds_its_cells_before_the_change(taken_out):
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Weapon Skills"].iter_rows(values_only=True))
    at = {name: index for index, name in enumerate(rows[0]) if name}
    (row,) = [row for row in rows[1:] if row[at["Skill Name"]] == script.SKILL]
    assert (row[at["Shape Params"]], row[at["Damage Percent"]]) == (script.PARAMS_BEFORE, script.DAMAGE_BEFORE)


def test_a_skill_cell_holding_a_third_value_is_refused_and_nothing_is_saved(taken_out):
    book = openpyxl.load_workbook(taken_out)
    sheet = book["Weapon Skills"]
    at = {str(cell.value): cell.column for cell in sheet[1] if cell.value is not None}
    (row,) = [r for r in range(2, sheet.max_row + 1) if sheet.cell(r, at["Skill Name"]).value == script.SKILL]
    sheet.cell(row, at["Damage Percent"]).value = 199
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="Damage Percent holds 199"):
        script.apply(taken_out)


def test_an_enchantment_cell_holding_a_third_value_is_refused_and_nothing_is_saved(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    sheet = book["Enchantments"]
    (row,) = [r for r in range(2, sheet.max_row + 1)
              if sheet.cell(r, POSITIVES).value == script.SKILL_ENCHANTMENTS[0].sentence]
    sheet.cell(row, WEIGHT).value = 9
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="DEM-GAX-H-1 weight is 9"):
        script.apply(taken_out)


def test_rows_moved_by_another_branch_are_still_found_by_their_keys(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    for name in SHEETS:
        book[name].insert_rows(2, amount=2)
    book.save(taken_out)
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_that_does_not_hold_it(taken_out):
    with pytest.raises(script.RulingError, match="cannot take them out"):
        script.take_out(taken_out)


def test_the_effect_row_is_written_as_ruled(taken_out):
    """Written out, so a change to the stat, the figure, the kind or a tag shows here. It is the one the 2026-12-18
    entry "Demonic skill enchantments, the second delivery batch" of `docs/DECISIONS.md` lists under "The rows, as the
    workbook turn is to write them". No range, no action, no condition, no tag row."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    keys = [each.key for each in script.ALL_ENCHANTMENTS]
    columns = ("Stat", "Value Kind", "Value Low", "Value High", "Required Tags", "Action", "Action Event",
               "Condition", "Trigger Cooldown", "Adds Tags", "Removes Tags")
    written = [tuple(row[headers[name]] for name in columns)
               for row in rows[1:] if row[headers["Enchantment"]] in keys]
    no = None
    molten_cleave = "Item.Weapon.Greataxe, Element.Demonic, Slot.Heavy"
    assert written == [
        ("ground_forward_line_metres", "flat", FORWARD_LINE_METRES, FORWARD_LINE_METRES, molten_cleave,
         no, no, no, no, no, no),
    ]


def test_the_damage_written_is_the_methods_figure_before_and_after():
    """209 is the per-skill damage method's figure for the row as it stands, and 186 was its figure for the row with
    the round 4 m patch: the method is read, not the script's literals trusted. No other Heavy row's figure moves."""
    rows = sd.csv_rows()
    (row,) = [row for row in rows if row.name == script.SKILL]
    assert row.params_text == script.PARAMS_AFTER
    now = sd.figures(rows, "Heavy")
    before = sd.figures([dataclasses.replace(r, params_text=script.PARAMS_BEFORE) if r.name == script.SKILL else r
                         for r in rows], "Heavy")
    assert (before[script.SKILL].damage, now[script.SKILL].damage) == (script.DAMAGE_BEFORE, script.DAMAGE_AFTER)
    assert [name for name in now if name != script.SKILL and now[name].damage != before[name].damage] == []
    assert float(_weapon_skill(script.SKILL)["DamagePercent"]) == script.DAMAGE_AFTER


def test_the_line_across_the_arc_is_priced_by_its_own_area():
    """`skill_costs.ground_radius`: the chord of Molten Cleave's 120 degrees at 4 m is 6.93 m, and 1.5 m either side
    with rounded ends covers 27.85 square metres, a disc of 2.98 m, in the band 1.5 m alone is in. The band's edge is
    3 m, so the figure is checked to the hundredth. At 360 degrees the two ends meet and the line is the disc alone;
    without the key the radius is the row's own."""
    params = sc.shape_params(script.PARAMS_AFTER)
    chord = 2 * 4 * math.sin(math.radians(60))
    assert sc.ground_radius(params) == pytest.approx(math.sqrt((chord * 3 + math.pi * 1.5 ** 2) / math.pi))
    assert sc.ground_radius(params) == pytest.approx(2.98, abs=0.005)
    assert sc.area_factor(sc.ground_radius(params)) == 1.5
    assert sc.ground_radius({**params, "Angle": "360"}) == pytest.approx(1.5)
    assert sc.ground_radius({key: value for key, value in params.items() if key != "GroundAcrossArc"}) == 1.5


def test_at_the_rows_own_width_the_forward_line_has_a_length():
    """The ruling: "Its test must use the workbook's GroundRadius rather than a value given by hand". The game lays the
    forward line from the feet with a rounded end of `GroundRadius` at each end (`UCataclysmStrikeSkill::
    LeaveStrikeGround`: the line between the two ends is the row's metres less twice the half-width), so at the row's
    own `GroundRadius` the 8 m must leave a length; at the 4 m the row stated before this change it left none."""
    params = sc.shape_params(_weapon_skill(script.SKILL)["ShapeParams"])
    assert FORWARD_LINE_METRES - 2 * sc.number(params, "GroundRadius") > 0
    assert FORWARD_LINE_METRES - 2 * sc.number(sc.shape_params(script.PARAMS_BEFORE), "GroundRadius") <= 0


@pytest.mark.parametrize("stat", sorted({dict(row)["Stat"] for each in script.ALL_ENCHANTMENTS
                                         for row in each.effects}))
def test_each_stat_is_named_in_game_code(stat):
    """The game names every row's stat in a `.cpp` outside the tests, as a string the code passes, not only in a
    comment."""
    source = REPO_ROOT / "game" / "Source" / "Cataclysm"
    named = sorted(path.name for path in source.rglob("*.cpp")
                   if "Tests" not in path.parts and re.search(rf'TEXT\("{stat}"\)', path.read_text(encoding="utf-8")))
    # `CataclysmPlayerClassStats.cpp` only lists the stat; the reader is in another file.
    assert set(named) - {"CataclysmPlayerClassStats.cpp"}, (stat, named)


def test_it_is_the_pool_s_sentence_and_weight():
    """`docs/Skill_Enchantments.md` gives DEM-GAX-H-1 this sentence and its "Wt": 4."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [4]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    for each in script.SKILL_ENCHANTMENTS:
        (line,) = [one for one in pool.splitlines() if one.startswith(f"| {each.pool_id} |")]
        cells = [cell.strip() for cell in line.strip("|").split("|")]
        assert cells[1] == each.sentence, each.pool_id
        assert cells[6] == str(each.weight), (each.pool_id, cells)


def test_the_scope_names_molten_cleave_alone():
    """The script's own scope, read against `game/Data/WeaponSkills.csv`: every skill carrying all its tags is Molten
    Cleave."""
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        skills = list(csv.DictReader(handle))
    required = {tag.strip() for tag in script.SKILL_ENCHANTMENTS[0].skill_tags.split(",")}
    reached = [row["SkillName"] for row in skills if required <= {tag.strip() for tag in row["Tags"].split(",")}]
    assert reached == [script.SKILL], reached
