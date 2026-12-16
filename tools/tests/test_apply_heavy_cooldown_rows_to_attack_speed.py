"""`tools/apply_heavy_cooldown_rows_to_attack_speed_2026_12_16.py`, the Heavy cooldown rows of 2026-12-16, and the
Event Tags column it adds.

WHAT IS HELD:
  - the repository's workbook and the Ravager's tree file already hold the rows, and a run writes nothing;
  - taken out of a copy by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes
    them back, reproducing the repository's sheets value for value and its tree file byte for byte, and a second run
    writes nothing;
  - `take_out` leaves row 746 and the Event Tags column, which the batch 1 script now writes;
  - a cell holding some third value is refused, and nothing is saved;
  - the generated tables hold each row as ruled, the Wind Up node's sentence and row included;
  - the generator carries Event Tags on an own-stack row, refuses them on any other row, and reports an undefined one.

The game side is `Cataclysm.HeavyCooldownRows.` in `CataclysmHeavyCooldownRowsTests.cpp`: each timed row's event grants
Heavy skills attack speed for 3 seconds, and Recoil Dash's row is granted by Recoil Dash's use alone.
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

import apply_heavy_cooldown_rows_to_attack_speed_2026_12_16 as script  # noqa: E402
import generate_datatables as gen  # noqa: E402
from apply_skill_enchantments_2026_12_04 import RulingError  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"
SHEETS = ("Enchantments", "Enchantment Effects", "Passive Effects")


def _values(path: pathlib.Path) -> dict[str, list[tuple]]:
    book = openpyxl.load_workbook(path, read_only=True)
    out = {}
    for name in SHEETS:
        rows = [tuple(row) for row in book[name].iter_rows(values_only=True)]
        while rows and all(value is None for value in rows[-1]):
            rows.pop()
        out[name] = rows
    return out


@pytest.fixture(scope="module")
def taken_out(tmp_path_factory) -> pathlib.Path:
    """A folder holding copies of the workbook and the Ravager's tree file, with the script taken out."""
    folder = tmp_path_factory.mktemp("heavy_rows")
    shutil.copyfile(script.WORKBOOK, folder / script.WORKBOOK.name)
    shutil.copyfile(script.DOCS / script.WIND_UP_TREE, folder / script.WIND_UP_TREE)
    script.take_out(folder / script.WORKBOOK.name, folder)
    return folder


def _copy(taken_out: pathlib.Path, tmp_path: pathlib.Path) -> pathlib.Path:
    for name in (script.WORKBOOK.name, script.WIND_UP_TREE):
        shutil.copyfile(taken_out / name, tmp_path / name)
    return tmp_path


def test_the_repository_holds_the_rows():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_taken_out_a_check_reports_work_and_writes_nothing(taken_out, tmp_path):
    folder = _copy(taken_out, tmp_path)
    before = (folder / script.WORKBOOK.name).read_bytes(), (folder / script.WIND_UP_TREE).read_bytes()
    assert script.main(["--check", "--workbook", str(folder / script.WORKBOOK.name), "--trees", str(folder)]) == 1
    assert ((folder / script.WORKBOOK.name).read_bytes(), (folder / script.WIND_UP_TREE).read_bytes()) == before


def test_a_run_reproduces_the_repository_and_a_second_writes_nothing(taken_out, tmp_path):
    folder = _copy(taken_out, tmp_path)
    workbook = folder / script.WORKBOOK.name
    assert _values(workbook) != _values(script.WORKBOOK)
    assert script.main(["--workbook", str(workbook), "--trees", str(folder)]) == 0
    assert _values(workbook) == _values(script.WORKBOOK)
    assert (folder / script.WIND_UP_TREE).read_bytes() == (script.DOCS / script.WIND_UP_TREE).read_bytes()
    assert script.apply(workbook, trees=folder)[-1] == "everything is already written; nothing written"


def test_take_out_leaves_row_746_and_the_event_tags_column(taken_out):
    """The batch 1 script writes them now; every other row is as it stood before the script."""
    rows = _values(taken_out / script.WORKBOOK.name)["Enchantment Effects"]
    headers = list(rows[0])
    assert script.EVENT_TAGS in headers
    key = headers.index("Enchantment")
    names = [row[key] for row in rows[1:]]
    assert script.RECOIL.key_after in names and script.RECOIL.key_before not in names
    for each in script.TAKEN_OUT:
        assert each.key_before in names and each.key_after not in names
    assert names.count(script.STAGGERED.key_before) == 1
    words = (taken_out / script.WIND_UP_TREE).read_text(encoding="utf-8")
    assert script.WIND_UP_BEFORE in words and script.WIND_UP_AFTER not in words


def test_a_third_value_is_refused_and_nothing_is_saved(taken_out, tmp_path):
    folder = _copy(taken_out, tmp_path)
    workbook = folder / script.WORKBOOK.name
    book = openpyxl.load_workbook(workbook)
    sheet = book["Enchantment Effects"]
    headers = {cell.value: cell.column for cell in sheet[1]}
    (row,) = [r for r in range(2, sheet.max_row + 1)
              if sheet.cell(r, headers["Enchantment"]).value == script.CRITICAL.key_before]
    sheet.cell(row, headers["Value High"]).value = 7
    book.save(workbook)
    before = workbook.read_bytes()
    with pytest.raises(RulingError, match="neither"):
        script.apply(workbook, trees=folder)
    assert workbook.read_bytes() == before
    assert (folder / script.WIND_UP_TREE).read_bytes() == (taken_out / script.WIND_UP_TREE).read_bytes()


def _csv(name: str) -> list[dict[str, str]]:
    with (DATA / name).open(encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


COLUMNS = ("Stat", "ValueKind", "ValueLow", "ValueHigh", "RequiredTags", "Condition", "Scale", "ScaleStep",
           "ScaleMaxSteps", "StackSeconds", "Action", "ActionEvent", "EventTags")


def test_the_generated_rows_are_as_ruled():
    """Written out, so a change to a stat, a figure, a scope, the event or the event's tags shows here."""
    keys = [each.key_after for each in script.REWORDS]
    rows = [(row["Enchantment"], *(row[column] for column in COLUMNS))
            for row in _csv("EnchantmentEffects.csv") if row["Enchantment"] in keys]
    heavy, no = "Slot.Heavy", ""
    assert rows == [
        (script.BLOCK.key_after, "attack_speed", "increased", "20.0", "40.0", heavy, no, "own_stacks", "1.0", "1",
         "3.0", no, "block", no),
        (script.STAGGERED.key_after, "attack_damage", "more", "25.0", "25.0", heavy, "target_is_staggered", no, "0.0",
         "0", "0.0", no, no, no),
        (script.STAGGERED.key_after, "spell_damage", "more", "25.0", "25.0", heavy, "target_is_staggered", no, "0.0",
         "0", "0.0", no, no, no),
        (script.CRITICAL.key_after, "attack_speed", "increased", "10.0", "20.0", heavy, no, "own_stacks", "1.0", "1",
         "3.0", no, "critical_strike", no),
        (script.CHARGES.key_after, "attack_speed", "increased", "10.0", "20.0", heavy, no, no, "0.0", "0", "0.0", no,
         no, no),
        (script.RECOIL.key_after, "attack_speed", "increased", "30.0", "30.0", heavy, no, "own_stacks", "1.0", "1",
         "3.0", no, "skill_use", script.RECOIL_DASH),
    ]


def test_no_enchantment_row_resets_or_cuts_a_heavy_cooldown_any_more():
    assert [row["Name"] for row in _csv("EnchantmentEffects.csv")
            if row["Action"] in ("cooldown_reset_heavy", "cooldown_reduce_heavy")] == []


def test_wind_up_gives_heavy_skills_attack_speed():
    (row,) = [row for row in _csv("PassiveEffects.csv") if row["Node"] == script.WIND_UP]
    assert (row["Stat"], row["ValueKind"], row["ValuePerPoint"], row["RequiredTags"]) == (
        "attack_speed", "increased", "3.0", "Slot.Heavy")
    (node,) = [node for node in _csv("PassiveNodes.csv") if node["Name"] == script.WIND_UP]
    assert script.WIND_UP_AFTER in node.values()


# --------------------------------------------------------------------------
# The Event Tags column, on a made-up sheet
# --------------------------------------------------------------------------

ENCHANTMENTS = [
    ["Positives", "Type", "Weight", "Column 4", None, "Negatives", "Type", "Weight", "Tags", None,
     "Positive Set", "Negative Set"],
    ["Dashing speeds your heavy attack", "Generic", 1, "Slot.Heavy", None,
     "You have 20% less hp.", "Generic", 3, "Stat.Defense.Life"],
]
HEADER = ["Enchantment", "Effect", "Stat", "Value Kind", "Value Low", "Value High", "Required Tags", "Condition",
          "Condition Value", "Scale", "Scale Step", "Action", "Action Event", "Fraction Of", "Scale Max Steps",
          "Stack Seconds", "Scale Offset", "Every Seconds", "Every Nth", "Scale Step High", "Stack Seconds High",
          "Condition 2", "Condition Value 2", "Condition Value High", "Trigger Cooldown", "Event Value", "Ailment",
          "Damage Share", "Adds Tags", "Removes Tags", "Event Tags"]
NAME = "Positive_Dashing_speeds_your_heavy_attack"
OWN_STACK = {"Stat": "attack_speed", "Value Kind": "increased", "Value Low": 30, "Value High": 30,
             "Required Tags": "Slot.Heavy", "Scale": "own_stacks", "Scale Step": 1, "Scale Max Steps": 1,
             "Stack Seconds": 3, "Action Event": "skill_use", "Event Tags": f" {script.RECOIL_DASH} "}


def _effects(tmp_path, change: dict) -> list[dict]:
    values = {"Enchantment": NAME, "Effect": ENCHANTMENTS[1][0], **change}
    book = openpyxl.Workbook()
    book.active.title = "Enchantments"
    for row in ENCHANTMENTS:
        book.active.append(row)
    sheet = book.create_sheet("Enchantment Effects")
    sheet.append(HEADER)
    sheet.append([values.get(column) for column in HEADER])
    path = tmp_path / "event_tags.xlsx"
    book.save(path)
    return gen.enchantment_effects(openpyxl.load_workbook(path))


def test_event_tags_on_an_own_stack_row_are_carried_tidied(tmp_path):
    (row,) = _effects(tmp_path, OWN_STACK)
    assert row["EventTags"] == script.RECOIL_DASH
    assert row["RequiredTags"] == "Slot.Heavy"


def test_a_row_without_event_tags_carries_none(tmp_path):
    """The control for the test above."""
    (row,) = _effects(tmp_path, dict(OWN_STACK, **{"Event Tags": None}))
    assert row["EventTags"] == ""


@pytest.mark.parametrize("change", [
    {"Scale": None, "Scale Step": None, "Scale Max Steps": None, "Stack Seconds": None, "Action Event": None},
    {"Stat": None, "Value Kind": None, "Scale": None, "Scale Step": None, "Scale Max Steps": None,
     "Stack Seconds": None, "Action": "health", "Value Low": 5, "Value High": 5},
], ids=["a plain stat row", "an action row"])
def test_event_tags_on_any_other_row_are_refused(tmp_path, change):
    with pytest.raises(gen.DataError, match="writes Event Tags and is not a stat row scaled by own_stacks"):
        _effects(tmp_path, dict(OWN_STACK, **change))


@pytest.mark.parametrize("event_tags, reported", [
    ("Item.Weapon.2HCrossbow, Item.Weapon.Nonsense", True),
    ("Item.Weapon.2HCrossbow", False),
], ids=["an undefined tag", "the control, every tag defined"])
def test_an_undefined_event_tag_is_reported(event_tags, reported):
    row = {"Name": f"{NAME}#1", "Enchantment": NAME, "Stat": "attack_speed", "ValueKind": "flat",
           "RequiredTags": "Slot.Heavy", "EventTags": event_tags, "Action": "", "Scale": "", "Condition": "",
           "AddsTags": "", "RemovesTags": ""}
    known = {"Slot", "Slot.Heavy", "Item", "Item.Weapon", "Item.Weapon.2HCrossbow"}
    problems = gen.validate_enchantment_effects({"EnchantmentEffects": [row]}, known)
    assert (f"EnchantmentEffects/{NAME}#1: undefined tag Item.Weapon.Nonsense" in problems) is reported
