"""`tools/apply_skill_tags_2026_12_10.py`: the committed workbook holds its 81 tags, a second run writes nothing, and
it refuses a Tags cell somebody changed. The rules that decide each tag are held by
`test_every_skill_carries_the_tags_its_shape_requires.py`.
"""
from __future__ import annotations

import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_skill_tags_2026_12_10 as script  # noqa: E402

WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"


def test_the_script_names_81_tags_on_70_skills():
    assert len(script.ADDITIONS) == 70
    assert sum(len(added) for _, _, added in script.ADDITIONS) == 81
    assert len({skill for skill, _, _ in script.ADDITIONS}) == 70


def test_the_committed_workbook_holds_every_tag():
    assert script.apply(WORKBOOK, check_only=True) == ["every skill already carries these tags; nothing written"]


def _copy_with_cell(tmp_path: pathlib.Path, skill: str, text: str) -> pathlib.Path:
    copy = tmp_path / "copy.xlsx"
    shutil.copyfile(WORKBOOK, copy)
    book = openpyxl.load_workbook(copy)
    sheet = book[script.SHEET]
    header = [cell.value for cell in sheet[1]]
    for row in sheet.iter_rows(min_row=2):
        if row[header.index("Skill Name")].value == skill:
            row[header.index("Tags")].value = text
    book.save(copy)
    return copy


def test_a_cell_put_back_to_its_old_text_is_written_once(tmp_path):
    skill, before, added = next(entry for entry in script.ADDITIONS if entry[0] == "Earthquake")
    copy = _copy_with_cell(tmp_path, skill, before)
    assert script.apply(copy) == [f"{skill}: + {', '.join(added)}", "wrote 1 cell(s); no other cell or sheet changed"]
    assert script.apply(copy, check_only=True) == ["every skill already carries these tags; nothing written"]


def test_a_cell_somebody_changed_is_refused(tmp_path):
    copy = _copy_with_cell(tmp_path, "Earthquake", "Item.Weapon.Warhammer, Element.War")
    with pytest.raises(script.ReapplyError, match="Earthquake's Tags read"):
        script.apply(copy)
