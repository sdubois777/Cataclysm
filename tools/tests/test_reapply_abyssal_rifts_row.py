"""`tools/reapply_abyssal_rifts_row.py` redoes the #2864 edit to the design workbook, and only that edit.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHY THIS EXISTS. The workbook is a binary git cannot merge, so the branch that lands second redoes its workbook edit
on top of `development`'s file (the coordinating session's instruction of 2026-11-24, issue #2864). The script is that
redo; these checks hold it to the text the game and the row check read, and run it on a copy of the workbook put back
to the text `development` held, so the real file is never touched.
"""

from __future__ import annotations

import csv
import importlib.util
import pathlib

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPT = REPO_ROOT / "tools" / "reapply_abyssal_rifts_row.py"


def load():
    spec = importlib.util.spec_from_file_location("reapply_abyssal_rifts_row", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def test_the_new_text_is_the_rows_and_the_keys() -> None:
    script = load()
    with (REPO_ROOT / "game" / "Data" / "DungeonModifiers.csv").open(encoding="utf-8", newline="") as handle:
        rows = {row["Name"]: row for row in csv.DictReader(handle)}
    assert rows["Demonic_Abyssal_Rifts"]["Description"] == script.NEW_TEXT
    header = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmDungeonModifierEffects.h").read_text(
        encoding="utf-8")
    key = header[:header.index("static const TCHAR* AbyssalRiftsKey;")]
    key = " ".join(line.strip().lstrip("*").strip() for line in key[key.rindex("/**"):].splitlines())
    assert f'"{script.NEW_TEXT}"' in key, "AbyssalRiftsKey's comment no longer quotes the row's text"
    assert script.check(), "the committed workbook does not hold the text the script writes"
