"""The owner's Ravager tree edit of 2026-12-21: its two scripts, what they wrote, and the generator rules it added.

`tools/apply_ravager_tree_edit_2026_12_21.py` writes the sentences and `tools/reapply_ravager_tree_edit_workbook.py` the
rows. These tests hold that the three tree files and the generated table hold them, that each script writes once and can
be taken out again, that a node somebody rewrote since is refused, that the two stats the edit left without a row are
gone, and the generator's checks on a repeat's chance for each enemy near and on a status for whoever's crowd control was
refused, each with its control. The game's half is `game/Source/Cataclysm/Tests/CataclysmRavagerTreeEditTests.cpp`.
"""

from __future__ import annotations

import csv
import functools
import pathlib
import shutil
import sys
import tempfile

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import apply_ravager_capstones_2026_12_22 as capstones  # noqa: E402
import apply_ravager_tree_edit_2026_12_21 as sentences  # noqa: E402
import generate_datatables as gen  # noqa: E402
import reapply_ravager_tree_edit_workbook as rows  # noqa: E402
import reapply_singularity_tree_workbook as singularity_tree  # noqa: E402

DOCS = REPO_ROOT / "docs"
DATA = REPO_ROOT / "game" / "Data"
SHEET = rows.base.EFFECTS_SHEET
BOOK = "All_Things_Cataclysm.xlsx"


def _csv(name: str) -> list[dict]:
    with open(DATA / name, encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


@functools.lru_cache(maxsize=1)
def _before() -> pathlib.Path:
    """A folder with the workbook and the three tree files as they were before the edit. Made once a run."""
    folder = pathlib.Path(tempfile.mkdtemp(prefix="before_the_ravager_tree_edit_"))
    for name in (BOOK, *sentences.WORDS):
        shutil.copyfile(DOCS / name, folder / name)
    # THE SIX NEW CAPSTONE OPTIONS CAME LAST (2026-12-22) and rewrote two of the edit's options.
    capstones.take_out(folder / BOOK, folder)
    # THE SINGULARITY'S TREE CAME AFTER IT, the same day, and gave No Ground Given and Siege of One a row for each decay they
    # lacked.
    singularity_tree.take_out(folder / BOOK)
    sentences.take_out(folder / BOOK, folder)
    return folder


# ---- what is written ----

def test_the_tree_files_hold_every_sentence_and_none_it_replaced():
    assert {tree: len(pairs) for tree, pairs in sentences.WORDS.items()} == {
        sentences.RAVAGER: 12, sentences.BULWARK: 1, sentences.SHADOW: 3}
    for tree, pairs in sentences.SENTENCES.items():
        text = (DOCS / tree).read_text(encoding="utf-8")
        for before, after in pairs:
            # RENDERING BLOWS AND NOTHING STOPS IT HOLD THE NEW OPTIONS' SENTENCES since 2026-12-22.
            now = after
            for old, new in capstones.WORDS:
                now = now.replace(f'"{old}"', f'"{new}"')
            assert text.count(now) == 1, now[:80]
            assert before not in text, before[:80]


def test_the_generated_tables_hold_every_sentence():
    held = set()
    for row in _csv("PassiveNodes.csv"):
        held.update((row["Description"], row["Option1Description"], row["Option2Description"], row["Option3Description"]))
    missing = [after for pairs in sentences.WORDS.values() for _, after in pairs
               if capstones.sentence_now(after) not in held]
    assert not missing, missing


def test_the_generated_table_holds_the_edits_rows_and_no_other_on_those_nodes():
    held = _csv("PassiveEffects.csv")
    # A NODE THE SINGULARITY'S TREE REWROTE SINCE HOLDS THAT SCRIPT'S ROWS: No Ground Given one more, Siege of One two.
    since = {(node.key, node.option): node.rows for node in singularity_tree.ELSEWHERE}
    assert since[("Ravager_keystone_d_kC", 0)][:3] == next(
        node.rows for node in rows.NODES if node.key == "Ravager_keystone_d_kC")
    for node in rows.NODES:
        found = sorted((row["Stat"], row["Action"], float(row["ValuePerPoint"]), row["RequiredTags"], row["Condition"],
                        row["Scale"], int(row["ScaleMaxSteps"]), float(row["EventValue"]))
                       for row in held if (row["Node"], int(row["Option"] or 0)) == (node.key, node.option or 0))
        wanted = sorted((row.stat or "", row.action or "", float(row.value), row.tags or "", row.cond or "",
                         row.scale or "", int(row.cap or 0), float(row.event_value or 0))
                        for row in since.get((node.key, node.option), node.rows))
        assert found == wanted, node.label


# ---- the scripts on copies ----

def test_the_workbook_script_writes_once_and_take_out_puts_it_back(tmp_path):
    for name in (BOOK, *sentences.WORDS):
        shutil.copyfile(_before() / name, tmp_path / name)
    copy = tmp_path / BOOK
    before = rows.base._snapshot(openpyxl.load_workbook(copy)[SHEET])

    assert rows.apply(copy)[-1].startswith(f"wrote {len(rows.NODES)} change(s)")
    assert rows.apply(copy)[-1].endswith("nothing written")
    assert sentences.apply(tmp_path) is True
    assert sentences.apply(tmp_path) is False
    for tree in sentences.WORDS:
        now = (DOCS / tree).read_bytes().decode("utf-8")
        if tree == capstones.TREE:
            now = capstones._swap(now, backwards=True, where=tree)
        assert (tmp_path / tree).read_bytes().decode("utf-8") == now, tree

    sentences.take_out(copy, tmp_path)
    assert rows.base._snapshot(openpyxl.load_workbook(copy)[SHEET]) == before
    for tree in sentences.WORDS:
        assert (tmp_path / tree).read_bytes() == (_before() / tree).read_bytes(), tree


def test_the_workbook_script_refuses_a_node_somebody_rewrote(tmp_path):
    copy = tmp_path / BOOK
    shutil.copyfile(_before() / BOOK, copy)
    book = openpyxl.load_workbook(copy)
    header = [cell.value for cell in book[SHEET][1]]
    (found,) = [row for row in book[SHEET].iter_rows(min_row=2)
                if row[header.index("Node")].value == "Ravager_keystone_a_kA"]
    found[header.index("Value Per Point")].value = -10
    book.save(copy)
    held = copy.read_bytes()
    with pytest.raises(rows.ReapplyError, match="Ravager_keystone_a_kA"):
        rows.apply(copy)
    assert copy.read_bytes() == held


def test_a_sentence_somebody_reworded_leaves_all_three_tree_files_as_they_were(tmp_path):
    for tree in sentences.WORDS:
        shutil.copyfile(_before() / tree, tmp_path / tree)
    shadow = tmp_path / sentences.SHADOW
    text = shadow.read_bytes().decode("utf-8")
    assert "Fervour begins to drain 6 seconds" in text
    shadow.write_bytes(text.replace("Fervour begins to drain 6 seconds", "Fervour begins to drain 7 seconds").encode("utf-8"))
    held = {tree: (tmp_path / tree).read_bytes() for tree in sentences.WORDS}
    with pytest.raises(sentences.EditError, match="Fervour begins to drain 6 seconds"):
        sentences.apply(tmp_path)
    assert {tree: (tmp_path / tree).read_bytes() for tree in sentences.WORDS} == held


# ---- the generator ----

HEADERS = ["Node", "Stat", "Value Kind", "Value Per Point", "Required Tags", "Condition",
           "Condition Value", "Scale", "Scale Step", "Option", "Reach Metres", "Min Points",
           "Scale Max Steps", "Action", "Action Event", "Fraction Of", "Stack Seconds",
           "Scale Offset", "Every Seconds", "Every Nth", "Condition 2", "Condition Value 2",
           "Trigger Cooldown", "Event Value", "Ailment", "Damage Share", "Per Point From", "Max Points"]

REPEAT = {"Node": "Ravager_keystone_d_kB", "Value Per Point": 4, "Action": "repeat_skill", "Action Event": "attack_use",
          "Required Tags": "Type.Melee, Slot.Basic", "Scale": "enemies_in_reach", "Scale Step": 1,
          "Scale Max Steps": 10, "Event Value": 4}
STUN = {"Node": "Ravager_keystone_a_kB", "Value Per Point": 1, "Action": "apply_status_seconds",
        "Action Event": "crowd_control_refused", "Ailment": "Stun"}


def _read(tmp_path, *made: dict) -> list[dict]:
    book = openpyxl.Workbook()
    book.remove(book.active)
    sheet = book.create_sheet(SHEET)
    sheet.append(HEADERS)
    for cells in made:
        sheet.append([cells.get(name) for name in HEADERS])
    path = tmp_path / "passive.xlsx"
    book.save(path)
    return gen.passive_effects(openpyxl.load_workbook(path))


def test_the_control_both_action_rows_are_read(tmp_path):
    (repeat, stun) = _read(tmp_path, REPEAT, STUN)
    assert (repeat["Action"], repeat["Scale"], repeat["ScaleMaxSteps"], float(repeat["EventValue"]),
            float(repeat["ReachMetres"])) == ("repeat_skill", "enemies_in_reach", 10, 4.0, -1.0)
    assert (stun["Action"], stun["ActionEvent"], stun["Ailment"], float(stun["ValuePerPoint"])) == (
        "apply_status_seconds", "crowd_control_refused", "Stun", 1.0)


@pytest.mark.parametrize("base, change, says", [
    (REPEAT, {"Event Value": None}, "states no Event Value"),
    (REPEAT, {"Event Value": 30}, "above 0 and up to 20"),
    (REPEAT, {"Scale": "class_resource_held"}, "states Scale 'class_resource_held'"),
    (REPEAT, {"Scale": None, "Scale Step": None, "Scale Max Steps": None}, "states an Event Value"),
    (REPEAT, {"Reach Metres": 4}, "Reach Metres"),
    (REPEAT, {"Action": "trigger_held_skill"}, "states Scale 'enemies_in_reach'"),
    (STUN, {"Action Event": "dodge"}, "applies a status on the event 'dodge'"),
], ids=["no radius", "a radius of 30 metres", "another scale", "a radius with no scale", "a radius in the stat column",
        "another action", "a stun on an event that names nobody"])
def test_a_row_the_game_could_not_carry_out_is_refused(tmp_path, base, change, says):
    with pytest.raises(gen.DataError, match=says):
        _read(tmp_path, {**base, **change})


def test_one_node_may_repeat_two_slots_and_not_one_slot_twice(tmp_path):
    heavy = {**REPEAT, "Required Tags": "Type.Melee, Slot.Heavy"}
    assert [row["RequiredTags"] for row in _read(tmp_path, REPEAT, heavy)] == [
        "Type.Melee, Slot.Basic", "Type.Melee, Slot.Heavy"]
    with pytest.raises(gen.DataError, match="grants the same stat twice on one node"):
        _read(tmp_path, REPEAT, REPEAT)
    # AND AT A SECOND CHANCE, which the first refusal does not see.
    with pytest.raises(gen.DataError, match="two rows of the same action on the same event"):
        _read(tmp_path, REPEAT, {**REPEAT, "Scale Step": 2})


def test_only_an_action_row_may_scale_with_no_stat():
    action = {"Name": "Made#1", "Stat": "", "Action": "repeat_skill", "Scale": "enemies_in_reach"}
    stat = {"Name": "Made#2", "Stat": "", "Action": "", "Scale": "enemies_in_reach"}
    assert gen.refuse_a_scale_nothing_asks_for("PassiveEffects", [action]) == []
    assert len(gen.refuse_a_scale_nothing_asks_for("PassiveEffects", [stat])) == 1


def test_the_two_stats_no_row_uses_are_gone():
    known = gen.stats_with_an_attribute() | gen.stats_with_no_attribute()
    assert not known & {"crowd_control_ends_when_its_applier_dies", "enemies_near_slowed_percent"}
    # THE CONTROL: the two lists hold what the edit reads in their place.
    assert known >= {"immune_to_crowd_control", "enemies_near_slowed_percent_per_second",
                     "enemies_near_slowed_most_percent"}
