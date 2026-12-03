"""`tools/reapply_saboteur_rework_workbook.py`, run on copies of the real workbook and the Saboteur's tree file.

WHAT IS HELD. The script is idempotent and refusing, and finds every cell by its key: so on a copy with the rework taken
out (by the script's own `take_out`, which refuses a copy not holding it), `--check` reports work pending; a run writes
it, and the result is byte for byte what `docs/` holds in every cell this slice touches; a second run writes nothing; a
cell or sentence holding some third value is refused with nothing saved; and rows moved by another branch are still
found. The committed CSVs are held to the rework's figures directly, so a workbook edit that never reached the
generator is caught.
"""

from __future__ import annotations

import csv
import json
import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import reapply_saboteur_rework_workbook as rework  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"


def _headers(sheet) -> dict[str, int]:
    return {str(c.value).strip(): c.column for c in sheet[1] if c.value is not None}


@pytest.fixture
def taken_out(tmp_path) -> tuple[pathlib.Path, pathlib.Path]:
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(rework.WORKBOOK, workbook)
    folder = tmp_path / "docs"
    folder.mkdir()
    shutil.copyfile(rework.DOCS / rework.TREE, folder / rework.TREE)
    rework.take_out(workbook, folder)
    return workbook, folder


def _snapshot(workbook: pathlib.Path, folder: pathlib.Path) -> tuple[bytes, bytes]:
    return workbook.read_bytes(), (folder / rework.TREE).read_bytes()


def _sheet_values(path: pathlib.Path, name: str) -> list[tuple]:
    sheet = openpyxl.load_workbook(path)[name]
    rows = [tuple(c.value for c in row) for row in sheet.iter_rows()]
    while rows and all(v is None for v in rows[-1]):
        rows.pop()
    return rows


def test_the_repository_holds_the_rework():
    """The committed workbook and tree file are already written: a check finds nothing to do."""
    assert rework.apply(rework.WORKBOOK, rework.DOCS, check_only=True)[-1] == (
        "everything is already written; nothing written")


def test_check_reports_work_pending_on_a_copy_without_it_and_writes_nothing(taken_out):
    workbook, folder = taken_out
    before = _snapshot(workbook, folder)
    assert rework.main(["--check", "--workbook", str(workbook), "--docs", str(folder)]) == 1
    assert _snapshot(workbook, folder) == before


def test_a_run_reproduces_the_repository_and_a_second_run_writes_nothing(taken_out):
    workbook, folder = taken_out
    assert rework.main(["--no-generate", "--workbook", str(workbook), "--docs", str(folder)]) == 0
    for name in ("Weapon Skills", "Enchantments", "Enchantment Effects", "Passive Effects"):
        assert _sheet_values(workbook, name) == _sheet_values(rework.WORKBOOK, name), name
    assert (folder / rework.TREE).read_bytes() == (rework.DOCS / rework.TREE).read_bytes()
    after_first = _snapshot(workbook, folder)
    assert rework.apply(workbook, folder)[-1] == "everything is already written; nothing written"
    assert _snapshot(workbook, folder) == after_first


def test_a_cell_holding_a_third_value_is_refused_and_nothing_is_saved(taken_out):
    workbook, folder = taken_out
    book = openpyxl.load_workbook(workbook)
    sheet = book["Weapon Skills"]
    h = _headers(sheet)
    (row,) = [r for r in range(2, sheet.max_row + 1) if sheet.cell(r, h["Skill Name"]).value == "Ballista"
              and sheet.cell(r, h["Shape"]).value == "Deployable"]
    sheet.cell(row, h["Shape Params"]).value = "Count=1; Duration=8; Minions=Ballista:1; FervourReserve=7"
    book.save(workbook)
    before = _snapshot(workbook, folder)
    assert rework.main(["--no-generate", "--workbook", str(workbook), "--docs", str(folder)]) == 2
    assert _snapshot(workbook, folder) == before
    with pytest.raises(rework.RulingError, match="FervourReserve=7"):
        rework.apply(workbook, folder)


def test_a_sentence_holding_a_third_value_is_refused_and_nothing_is_saved(taken_out):
    workbook, folder = taken_out
    path = folder / rework.TREE
    text = path.read_bytes().decode("utf-8")
    old = json.dumps(rework.SENTENCES[1].before, ensure_ascii=False)
    assert text.count(old) == 1
    path.write_bytes(text.replace(old, json.dumps("Something somebody wrote since.")).encode("utf-8"))
    before = _snapshot(workbook, folder)
    assert rework.main(["--no-generate", "--workbook", str(workbook), "--docs", str(folder)]) == 2
    assert _snapshot(workbook, folder) == before


def test_rows_moved_by_another_branch_are_still_found_by_their_keys(taken_out):
    workbook, folder = taken_out
    book = openpyxl.load_workbook(workbook)
    for name in ("Weapon Skills", "Enchantment Effects", "Passive Effects"):
        book[name].insert_rows(2, amount=2)
    book.save(workbook)
    assert rework.main(["--no-generate", "--workbook", str(workbook), "--docs", str(folder)]) == 0
    assert rework.apply(workbook, folder)[-1] == "everything is already written; nothing written"


def test_take_out_refuses_a_copy_that_does_not_hold_the_rework(taken_out):
    workbook, folder = taken_out
    with pytest.raises(rework.RulingError):
        rework.take_out(workbook, folder)


def test_the_renamed_enchantment_keeps_its_old_name_as_an_alias():
    """The one row name that changes, computed by the generator's own `row_name`, and the alias pinned for saves."""
    assert rework.OLD_LONGER == "Positive_Gadgets_last_30_60_longer"
    assert rework.NEW_LONGER == "Positive_Gadgets_have_a_30_60_chance_to_silence_enemies"
    assert rework.SURVIVE == "Positive_Gadgets_that_survive_for_15_seconds_gain_a_perma"
    pins = (REPO_ROOT / "tools" / "tests" / "enchantment_row_names.txt").read_text(encoding="utf-8")
    assert f"{rework.OLD_LONGER} -> {rework.NEW_LONGER}" in pins.splitlines()


def _csv(name: str) -> list[dict[str, str]]:
    with (DATA / name).open(encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


def test_the_generated_weapon_skills_carry_the_rework():
    rows = {row["Name"]: row for row in _csv("WeaponSkills.csv")}
    for name, params in (("War_Crossbow_Special", "Count=1; Minions=BoltTurret:1; FervourReserve=15; Effect=Bleed"),
                         ("War_Spear_Special", "Count=1; Minions=Ballista:1; FervourReserve=20"),
                         ("War_Spear_Ultimate", "Minions=Ballista:2, SpikeTrap:3; FervourReserve=20; "
                                                "TrapFervourReserve=5; HealthPercent=150")):
        assert rows[name]["ShapeParams"] == params, name
        assert "Duration=" not in rows[name]["ShapeParams"]
    for name, mana, cooldown in (("War_Dagger_Special", 8, 0.5), ("War_Dagger_Heavy", 6, 0.5), ("War_Spear_Heavy", 8, 1),
                                 ("War_2H_Crossbow_Special", 10, 1), ("War_Whip_Special", 10, 2)):
        assert (float(rows[name]["ManaCost"]), float(rows[name]["Cooldown"])) == (mana, cooldown), name
        assert "PlacesTrap=1" in rows[name]["ShapeParams"], name
        # THE RULED CLAUSE, the coordinating session's of 2026-12-02, at the end of each trap skill's sentence, once.
        assert rows[name]["SkillDescription"].endswith(" Each trap it places reserves 5 Fervour while it stands."), name
        assert rows[name]["SkillDescription"].count("reserves 5 Fervour") == 1, name


def test_the_replaced_enchantment_silences_on_a_gadgets_hit_and_keeps_its_weight_and_tags():
    """"Gadgets last 30%-60% longer" became a chance to silence on a gadget's hit: `apply_status` "Silence" on
    `deployable_hit`, 30 to 60, on `Type.Gadget`. Its benefit row keeps the Weight and Tags it had ("Change the text
    and the effect rows only. Never its Weight or Tags"): 4.0 and `Type.Deployable`, as the base held them."""
    (effect,) = [row for row in _csv("EnchantmentEffects.csv") if row["Enchantment"] == rework.NEW_LONGER]
    assert (effect["Stat"], effect["Action"], effect["ActionEvent"], effect["Ailment"]) == (
        "", "apply_status", "deployable_hit", "Silence")
    assert (float(effect["ValueLow"]), float(effect["ValueHigh"]), effect["RequiredTags"]) == (30.0, 60.0, "Type.Gadget")
    (benefit,) = [row for row in _csv("EnchantmentsPositive.csv") if row["Name"] == rework.NEW_LONGER]
    assert benefit["Effect"] == "Gadgets have a 30%-60% chance to silence enemies they hit"
    assert (benefit["EnchantmentType"], float(benefit["Weight"]), benefit["Tags"]) == ("Generic", 4.0, "Type.Deployable")
    names = {row["Enchantment"] for row in _csv("EnchantmentEffects.csv")}
    assert rework.OLD_LONGER not in names and "Positive_Your_gadgets_have_30_60_increased_HP" not in names


def test_the_slot_defaults_are_not_touched():
    """The owner's words: "Do NOT change the slot defaults"."""
    slots = {row["Slot"]: (float(row["ManaCost"]), float(row["Cooldown"])) for row in _csv("SkillSlots.csv")}
    assert slots["Heavy"] == (15.0, 1.5)
    assert slots["Special"] == (40.0, 5.0)


def test_the_generated_passive_rows_carry_the_rework():
    rows = [row for row in _csv("PassiveEffects.csv") if row["Node"] in (rework.TINKERER, rework.THIN_AIR, rework.OATH)]
    thin_air = {(row["Stat"], row["ValueKind"], float(row["ValuePerPoint"]), row["Condition"])
                for row in rows if row["Node"] == rework.THIN_AIR}
    assert thin_air == {("evasion", "flat", 15.0, "while_moving"),
                        ("cannot_be_targeted_beyond_metres_while_moving", "flat", 10.0, "")}
    tinkerer = [(row["Stat"], float(row["ValuePerPoint"]), row["MinPoints"], row["PerPointFrom"])
                for row in rows if row["Node"] == rework.TINKERER and row["MinPoints"] == "7"]
    assert tinkerer == [("minion_health", 8.0, "7", "7")]
    assert [row["ActionEvent"] for row in rows if row["Node"] == rework.OATH and row["Option"] == "2"] == [
        "gadget_destroyed"]
