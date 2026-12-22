"""The owner's Necromancer tree edit of 2026-12-21: its two scripts, and what they wrote.

`tools/apply_necromancer_tree_edit_2026_12_21.py` writes the sentences and
`tools/reapply_necromancer_tree_edit_workbook.py` the rows and one tag. These tests hold that the tree file, the generated
tables and the tag list hold them, that each script writes once and can be taken out again, that a node, a tag or a
sentence somebody rewrote since is refused with nothing written, that no node of the tree gives a share of the damage
reduction, resistance or regeneration a character has where its sentence gives plain points, and that the stat the edit
left without a row is gone. The rows of Made Room, Reforged and Mantle of Bone, which the edit's game code reads and the
edit does not change, are named here as well. The game's half is
`game/Source/Cataclysm/Tests/CataclysmNecromancerTreeEditTests.cpp`, which writes its rows by hand.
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

import apply_necromancer_tree_edit_2026_12_21 as sentences  # noqa: E402
import generate_datatables as gen  # noqa: E402
import reapply_necromancer_tree_edit_workbook as rows  # noqa: E402

DOCS = REPO_ROOT / "docs"
DATA = REPO_ROOT / "game" / "Data"
TAG_LIST = REPO_ROOT / "game" / "Config" / "Tags" / "CataclysmTags.ini"
SHEET = rows.base.EFFECTS_SHEET
BOOK = "All_Things_Cataclysm.xlsx"
NEC = rows.NEC


def _csv(name: str) -> list[dict]:
    with open(DATA / name, encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


@functools.lru_cache(maxsize=1)
def _before() -> pathlib.Path:
    """A folder with the workbook and the tree file as they were before the edit. Made once a run."""
    folder = pathlib.Path(tempfile.mkdtemp(prefix="before_the_necromancer_tree_edit_"))
    for name in (BOOK, sentences.TREE):
        shutil.copyfile(DOCS / name, folder / name)
    sentences.take_out(folder / BOOK, folder)
    return folder


def _sheets(path: pathlib.Path) -> dict[str, dict]:
    return {sheet.title: rows.base._snapshot(sheet) for sheet in openpyxl.load_workbook(path).worksheets}


def _as_table(node: str, option: int, wanted) -> list[tuple]:
    """Rows of the script's kind, in the columns the generated table states them in."""
    return sorted((node, option, row.stat or "", row.kind or "", float(row.value), row.tags or "", row.cond or "",
                   float(row.cond_value or 0), row.scale or "", float(row.step or 0), float(row.reach or -1),
                   int(row.cap or 0), row.action or "", row.event or "", row.fraction_of or "",
                   float(row.trigger_cooldown or 0)) for row in wanted)


def _held(node: str, option: int = 0) -> list[tuple]:
    """The generated table's rows of one node, or of one capstone option."""
    return sorted((row["Node"], int(row["Option"] or 0), row["Stat"], row["ValueKind"], float(row["ValuePerPoint"]),
                   row["RequiredTags"], row["Condition"], float(row["ConditionValue"]), row["Scale"],
                   float(row["ScaleStep"]), float(row["ReachMetres"]), int(row["ScaleMaxSteps"]), row["Action"],
                   row["ActionEvent"], row["FractionOf"], float(row["TriggerCooldown"]))
                  for row in _csv("PassiveEffects.csv")
                  if (row["Node"], int(row["Option"] or 0)) == (node, option))


# ---- what is written ----

def test_the_tree_file_holds_every_sentence_and_none_it_replaced():
    assert len(sentences.WORDS) == 27
    text = (DOCS / sentences.TREE).read_text(encoding="utf-8")
    for before, after in sentences.SENTENCES:
        assert text.count(after) == 1, after[:80]
        assert before not in text, before[:80]


def test_the_generated_node_table_holds_every_sentence():
    held = set()
    for row in _csv("PassiveNodes.csv"):
        held.update((row["Description"], row["Option1Description"], row["Option2Description"], row["Option3Description"]))
    missing = [after for _, after in sentences.WORDS if after not in held]
    assert not missing, missing


@pytest.mark.parametrize("node", rows.NODES, ids=lambda node: node.label)
def test_the_generated_table_holds_the_edits_rows_and_no_other_on_that_node(node):
    assert _held(node.key, node.option) == _as_table(node.key, node.option, node.rows)


def test_the_second_rows_come_after_the_first():
    """The Unreal tests of Many Made One, Festering and Fervour read the older row by its number, 1."""
    first = {row["Name"]: row["Stat"] for row in _csv("PassiveEffects.csv")}
    assert {node: first[f"{NEC}{node}#1"] for node in ("basic_lg_d0", "basic_os_c0", "basic_spine_000")} == {
        "basic_lg_d0": "abomination_kill_percent_less",
        "basic_os_c0": "remains_detonation_increased_per_ailment",
        "basic_spine_000": "fervour_on_enemy_death_nearby"}


def test_the_tag_list_declares_the_abominations_tag_as_the_workbook_does():
    line = f'GameplayTagList=(Tag="{rows.ABOMINATION_TAG}",DevComment="{rows.ABOMINATION_DESCRIPTION}")'
    assert TAG_LIST.read_text(encoding="utf-8").splitlines().count(line) == 1
    book = openpyxl.load_workbook(DOCS / BOOK, read_only=True)
    said = [values[1] for values in book[rows.TAGS_SHEET].iter_rows(min_row=2, max_col=2, values_only=True)
            if values[0] == rows.ABOMINATION_TAG]
    assert said == [rows.ABOMINATION_DESCRIPTION]


def test_the_nodes_whose_code_changed_and_whose_rows_did_not_hold_what_the_game_reads():
    """Made Room, Reforged and Mantle of Bone: a stat the game's code asks for, from the first point."""
    held = {node: {row[2]: (row[3], row[4]) for row in _held(NEC + node)}
            for node in ("basic_ch_stem1", "basic_lg_stem1", "basic_os_a0")}
    assert held["basic_ch_stem1"] == {"minion_detonates_when_released": ("flat", 1.0),
                                      "minion_detonation_area": ("increased", 2.0),
                                      "minion_detonation_damage": ("increased", 2.0)}
    assert held["basic_lg_stem1"] == {"summon_without_room_heals_permanent_percent": ("flat", 10.0)}
    assert held["basic_os_a0"] == {"weapon_skills_detonate_remains": ("flat", 1.0),
                                   "remains_detonation_percent_of_maximum_health": ("flat", 0.5),
                                   "armor": ("increased", 0.5)}
    # FESTERING HOLDS THE SAME TWO, so the two nodes' shares add up.
    assert {row[2] for row in _held(NEC + "basic_os_c0")} >= {"weapon_skills_detonate_remains",
                                                              "remains_detonation_percent_of_maximum_health"}


def _points_written_as_a_share(table: list[dict]) -> list[str]:
    """The Necromancer's rows that give a share of a stat its sentences state in plain points."""
    return [row["Name"] for row in table if row["Node"].startswith(NEC) and row["ValueKind"] == "increased"
            and row["Stat"] in ("damage_reduction", "crowd_control_resistance", "health_regen")]


def test_no_node_of_the_tree_gives_a_share_of_a_defence_it_states_in_points():
    table = _csv("PassiveEffects.csv")
    assert _points_written_as_a_share(table) == []
    # THE CONTROL: the same check on the rows before the edit names its five.
    old = [{"Name": node.label, "Node": node.key, "ValueKind": row.kind, "Stat": row.stat}
           for node in rows.NODES for row in node.before[0]]
    assert _points_written_as_a_share(old) == ["Shielding Ranks", "Death Ward", "Steadfast Among Them",
                                               "Steadfast Among Them", "Bone Knit"]


# ---- the scripts on copies ----

def test_the_scripts_write_once_and_take_out_puts_everything_back(tmp_path):
    for name in (BOOK, sentences.TREE):
        shutil.copyfile(_before() / name, tmp_path / name)
    copy = tmp_path / BOOK
    before = _sheets(copy)

    assert rows.apply(copy)[-1].startswith(f"wrote {len(rows.NODES) + 1} change(s)")
    assert rows.apply(copy)[-1].endswith("nothing written")
    assert sentences.apply(tmp_path) is True
    assert sentences.apply(tmp_path) is False
    assert (tmp_path / sentences.TREE).read_bytes() == (DOCS / sentences.TREE).read_bytes()
    assert _sheets(copy) != before

    sentences.take_out(copy, tmp_path)
    assert _sheets(copy) == before
    assert (tmp_path / sentences.TREE).read_bytes() == (_before() / sentences.TREE).read_bytes()


def _first_with(sheet, column: str, value: str):
    header = [cell.value for cell in sheet[1]]
    return next(row for row in sheet.iter_rows(min_row=2) if row[header.index(column)].value == value), header


def test_a_node_somebody_rewrote_is_refused_and_nothing_is_written(tmp_path):
    copy = tmp_path / BOOK
    shutil.copyfile(_before() / BOOK, copy)
    book = openpyxl.load_workbook(copy)
    found, header = _first_with(book[SHEET], "Node", NEC + "keystone_lg_kC")
    found[header.index("Value Per Point")].value = -20
    book.save(copy)
    held = copy.read_bytes()
    with pytest.raises(rows.ReapplyError, match="Necromancer_keystone_lg_kC"):
        rows.apply(copy)
    assert copy.read_bytes() == held


def test_a_tag_somebody_described_otherwise_is_refused_and_nothing_is_written(tmp_path):
    copy = tmp_path / BOOK
    shutil.copyfile(_before() / BOOK, copy)
    book = openpyxl.load_workbook(copy)
    tags = book[rows.TAGS_SHEET]
    tags.append([rows.ABOMINATION_TAG, "Another meaning."])
    book.save(copy)
    held = copy.read_bytes()
    with pytest.raises(rows.ReapplyError, match="Another meaning"):
        rows.apply(copy)
    assert copy.read_bytes() == held


def test_a_sentence_somebody_reworded_leaves_the_tree_file_as_it_was(tmp_path):
    path = tmp_path / sentences.TREE
    text = (_before() / sentences.TREE).read_bytes().decode("utf-8")
    assert "Your minions take 30% less damage." in text
    path.write_bytes(text.replace("Your minions take 30% less damage.", "Your minions take 20% less damage.").encode("utf-8"))
    held = path.read_bytes()
    with pytest.raises(sentences.EditError, match="Your minions take 30% less damage"):
        sentences.apply(tmp_path)
    assert path.read_bytes() == held


# ---- what nothing uses any more ----

def test_the_stat_no_row_uses_is_gone():
    known = gen.stats_with_an_attribute() | gen.stats_with_no_attribute()
    assert "minion_health_percent_of_yours_per_other_minion" not in known
    # THE CONTROL: the lists hold what the edit reads in its place, and the other new stats.
    assert known >= {row.stat for node in rows.NODES for row in node.rows if row.stat}
