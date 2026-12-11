"""`tools/apply_shield_bash_throw_2026_12_09.py`, run on copies of the real workbook.

WHAT IS HELD, as `test_apply_thrown_mine.py` holds the thrown mine. The repository's workbook holds the one. Taken out
by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back, reproducing the
repository's two sheets value for value; a second run writes nothing; a cell holding some third value is refused with
nothing saved; rows moved by another branch are still found by their keys. And it is two flat rows, 8 on
`strike_thrown_metres` and 2-3 on `projectile_bounces`, and since 2026-12-10 a tag row removing `Type.Melee` and
`Type.Strike` and adding `Type.Projectile` and `Type.Ranged`, all scoped to "Item.Weapon.Shield, Element.War,
Slot.Heavy", at the pool's weight of 1. A workbook holding the throw as it merged on 2026-12-09, its two stat rows and
no tag columns, gains the two columns and the tag row; `take_out` clears both columns again.

THE SCRIPTS THAT WROTE AFTER THIS ONE are taken out of a copy first, the latest first, from the one list in
`tools/tests/enchantment_scripts_in_order.py`, so this round trip compares with the workbook as this script
found it.
"""

from __future__ import annotations

import csv
import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_shield_bash_throw_2026_12_09 as script  # noqa: E402
from enchantment_scripts_in_order import take_out_after, take_out_once  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")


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


def test_the_repository_holds_the_one():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_it_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out, repository):
    report = script.apply(taken_out)
    assert report[-1] == "25 cell(s) written, and read back", report
    for name in SHEETS:
        assert _values(taken_out, name) == _values(repository, name), name
    after_first = taken_out.read_bytes()
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"
    assert taken_out.read_bytes() == after_first


def test_a_cell_holding_a_third_value_is_refused_and_nothing_is_saved(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    sheet = book["Enchantments"]
    (row,) = [r for r in range(2, sheet.max_row + 1)
              if sheet.cell(r, script.POSITIVES).value == script.SKILL_ENCHANTMENTS[0].sentence]
    sheet.cell(row, script.WEIGHT).value = 2
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="WAR-SHD-H-1 weight is 2"):
        script.apply(taken_out)


def test_rows_moved_by_another_branch_are_still_found_by_their_keys(taken_out):
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out)
    for name in SHEETS:
        book[name].insert_rows(2, amount=2)
    book.save(taken_out)
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_that_does_not_hold_it(taken_out):
    with pytest.raises(script.RulingError, match="cannot take it out"):
        script.take_out(taken_out)


def test_it_is_two_flat_rows_and_a_tag_row_scoped_to_shield_bash(taken_out):
    """Written out, so a change to a figure, a tag or a stat shows here. The ruled sentence's "up to 8 meters" and
    "ricochets to 2-3 more enemies", and the tag row the coordinating session ruled on 2026-12-10: -Melee -Strike
    +Projectile +Ranged."""
    assert script.main(["--workbook", str(taken_out)]) == 0
    book = openpyxl.load_workbook(taken_out, read_only=True)
    rows = list(book["Enchantment Effects"].iter_rows(values_only=True))
    headers = {name: index for index, name in enumerate(rows[0]) if name}
    key = script.SKILL_ENCHANTMENTS[0].key
    written = [tuple(row[headers[name]] for name in ("Stat", "Value Kind", "Value Low", "Value High",
                                                     "Required Tags", "Adds Tags", "Removes Tags"))
               for row in rows[1:] if row[headers["Enchantment"]] == key]
    scope = "Item.Weapon.Shield, Element.War, Slot.Heavy"
    assert written == [("strike_thrown_metres", "flat", 8, 8, scope, None, None),
                       ("projectile_bounces", "flat", 2, 3, scope, None, None),
                       (None, None, None, None, scope, "Type.Projectile, Type.Ranged", "Type.Melee, Type.Strike")]


def test_take_out_clears_the_two_tag_columns(taken_out):
    """With the tag row gone no row writes `Adds Tags` or `Removes Tags`, so the two header cells go too, and the copy
    matches the workbook as it stood before the throw."""
    header = next(openpyxl.load_workbook(taken_out, read_only=True)["Enchantment Effects"].iter_rows(values_only=True))
    assert not set(script.TAG_COLUMNS) & {cell for cell in header if cell}, header


def test_a_workbook_holding_the_throw_as_it_merged_gains_the_columns_and_the_tag_row(tmp_path, repository):
    """The throw as it merged on 2026-12-09: its benefit and two stat rows, and no tag columns. Made from the repository's
    workbook by deleting the tag row and clearing the two header cells. A run writes those two header cells and the five
    cells of the tag row, and nothing else."""
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(repository, workbook)
    book = openpyxl.load_workbook(workbook)
    sheet = book["Enchantment Effects"]
    headers = script._headers(sheet)
    (tag_row,) = [row for row in script._rows_where(sheet, headers["Enchantment"], script.SKILL_ENCHANTMENTS[0].key)
                  if sheet.cell(row, headers["Adds Tags"]).value]
    sheet.delete_rows(tag_row)
    for name in script.TAG_COLUMNS:
        sheet.cell(1, headers[name]).value = None
    book.save(workbook)
    report = script.apply(workbook)
    assert report[-1] == "7 cell(s) written, and read back", report
    assert [line.split(":")[0] for line in report if "->" in line] == [
        "Enchantment Effects header Adds Tags", "Enchantment Effects header Removes Tags",
        *[f"Enchantment Effects WAR-SHD-H-1 row 3 {name}"
          for name in ("Enchantment", "Effect", "Required Tags", "Adds Tags", "Removes Tags")]]
    for name in SHEETS:
        assert _values(workbook, name) == _values(repository, name), name


def test_it_is_the_pool_s_weight_of_one():
    """`docs/Skill_Enchantments.md` gives WAR-SHD-H-1 a "Wt" of 1, and its sentence is the ruled one. The pool line
    stunned each ricochet for 0.5 seconds until 2026-12-10, when it was brought to the rulings of 2026-12-09 and
    2026-12-10, which stun each "for 1.5 seconds as the bash does"."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [1]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    (line,) = [each for each in pool.splitlines() if each.startswith("| WAR-SHD-H-1 |")]
    cells = [cell.strip() for cell in line.strip("|").split("|")]
    assert cells[6] == "1", cells
    assert cells[1] == script.SKILL_ENCHANTMENTS[0].sentence
    assert script.SKILL_ENCHANTMENTS[0].sentence.startswith("Your Shield Bash throws your shield up to 8 meters")
    assert script.SKILL_ENCHANTMENTS[0].sentence.endswith("stunning each for 1.5 seconds as the bash does")


def _skills() -> list[dict]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _tags(row: dict) -> set[str]:
    return {tag.strip() for tag in row["Tags"].split(",")}


def test_the_scope_names_shield_bash_alone_and_keeps_the_war_shield_s_other_skills_out():
    """What the scope leans on, read from `game/Data/WeaponSkills.csv`: every skill carrying all three required tags is
    Shield Bash, and at least one other War shield skill exists and lacks `Slot.Heavy`. A War shield heavy added later
    shows here, because the row would then reach it too."""
    required = {"Item.Weapon.Shield", "Element.War", "Slot.Heavy"}
    reached = {row["SkillName"] for row in _skills() if required <= _tags(row)}
    assert reached == {"Shield Bash"}, reached
    others = [row["SkillName"] for row in _skills()
              if {"Item.Weapon.Shield", "Element.War"} <= _tags(row) and row["SkillName"] != "Shield Bash"]
    assert others, "no other War shield skill to keep out"


def test_shield_bash_is_a_strike_whose_row_lacks_type_projectile_and_the_tag_row_adds_it():
    """Only a strike reads the throw (`UCataclysmStrikeSkill::SwingOnce`), so Shield Bash's row stays a Strike, and its
    row tags keep `Type.Strike` and `Type.Melee` and lack `Type.Projectile`.

    RULING 7 OF 2026-12-09 IS SUPERSEDED. It said the thrown strike keeps its tags and gains no `Type.Projectile`, and
    this test held that, so the generic "Projectiles ricochet 1-4 times" row (scoped `Type.Projectile`) did not reach
    Shield Bash. Since the coordinating session's ruling of 2026-12-10 the throw's third row, a tag row, removes
    `Type.Melee` and `Type.Strike` and adds `Type.Projectile` and `Type.Ranged` while it is worn, so that row now
    reaches it. What the game does with the tags is `Cataclysm.SkillTagChange.`."""
    (row,) = [each for each in _skills() if each["SkillName"] == "Shield Bash"]
    assert row["Shape"] == "Strike", row["Shape"]
    assert {"Type.Strike", "Type.Melee"} <= _tags(row)
    assert "Type.Projectile" not in _tags(row)
    with (REPO_ROOT / "game" / "Data" / "EnchantmentEffects.csv").open(encoding="utf-8", newline="") as handle:
        effects = [each for each in csv.DictReader(handle)
                   if each["Enchantment"] == script.SKILL_ENCHANTMENTS[0].key and each["AddsTags"]]
    assert [(each["AddsTags"], each["RemovesTags"]) for each in effects] == [
        ("Type.Projectile, Type.Ranged", "Type.Melee, Type.Strike")]
