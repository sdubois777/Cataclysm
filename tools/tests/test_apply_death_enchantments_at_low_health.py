"""Issue #3201: the four enchantments that acted at the player's death act when health falls below a line.

`tools/apply_death_enchantments_at_low_health_2026_12_09.py` RUN ON COPIES OF THE REAL WORKBOOK, as the other workbook
scripts' tests run theirs. The repository's workbook holds the four. Taken out by the script's own `take_out`, `--check`
reports work pending and writes nothing; a run writes it back, reproducing the repository's two sheets value for value;
a second run writes nothing; a cell holding some third value is refused with nothing saved; and `take_out` refuses a
copy that does not hold the four.

AND THE GENERATED TABLES IN `game/Data/`, which the engine reads: the four sentences verbatim, each effect row on
`health_falls_below` at its line with a trigger cooldown of 60 seconds, the buffs row the action `end_buffs`, and no
enchantment effect row left on `player_death` or the retired stat `auras_end_at_death`.
"""

from __future__ import annotations

import csv
import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = REPO_ROOT / "game" / "Data"
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_death_enchantments_at_low_health_2026_12_09 as script  # noqa: E402
from enchantment_scripts_in_order import take_out_once  # noqa: E402

SHEETS = ("Enchantments", "Enchantment Effects")

#: The owner's four sentences, as issue #3201 states them, each with the coordinating session's "(1 minute cd)".
#: Written out here rather than read from the script, so a change to the script's words shows as a failure.
SENTENCES = {
    "Positive_When_your_health_falls_below_25_all_your_activ":
        "When your health falls below 25%, all your active traps and gadgets immediately trigger. (1 minute cd)",
    "Positive_When_your_health_falls_below_25_all_damage_ove":
        "When your health falls below 25%, all damage-over-time effects on nearby enemies instantly deal their "
        "remaining damage. (1 minute cd)",
    "Negative_When_your_health_falls_below_50_nearby_enemies":
        "When your health falls below 50%, nearby enemies are healed for 10-20% of their maximum health. "
        "(1 minute cd)",
    "Negative_When_your_health_falls_below_50_all_your_buffs":
        "When your health falls below 50%, all your buffs are removed. (1 minute cd)",
}

#: Each effect row: (enchantment, action) -> (line, value low, value high).
EFFECT_ROWS = {
    ("Positive_When_your_health_falls_below_25_all_your_activ", "gadgets_cast_now"): (25.0, 100.0, 100.0),
    ("Positive_When_your_health_falls_below_25_all_your_activ", "trigger_traps_nearby"): (25.0, 0.0, 0.0),
    ("Positive_When_your_health_falls_below_25_all_damage_ove", "dot_remaining_nearby"): (25.0, 100.0, 100.0),
    ("Negative_When_your_health_falls_below_50_nearby_enemies", "heal_nearby_enemies"): (50.0, 10.0, 20.0),
    ("Negative_When_your_health_falls_below_50_all_your_buffs", "end_buffs"): (50.0, 100.0, 100.0),
}


@pytest.fixture
def taken_out(tmp_path) -> pathlib.Path:
    workbook = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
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


def _table(name: str) -> list[dict[str, str]]:
    with (DATA / name).open(encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


# ---------------------------------------------------------------------------
# The script, on copies of the workbook.
# ---------------------------------------------------------------------------

def test_the_repository_holds_the_four():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_check_reports_work_pending_on_a_copy_without_them_and_writes_nothing(taken_out):
    before = taken_out.read_bytes()
    assert script.main(["--check", "--workbook", str(taken_out)]) == 1
    assert taken_out.read_bytes() == before


def test_a_run_reproduces_the_repository_reads_it_back_and_a_second_run_writes_nothing(taken_out):
    """38 cells: four sentences and four tag cells, five cells on each of five effect rows, and five more on the
    buffs row, which stops being a stat."""
    report = script.apply(taken_out)
    assert report[-1] == "38 cell(s) written, and read back", report
    for name in SHEETS:
        assert _values(taken_out, name) == _values(script.WORKBOOK, name), name
    after_first = taken_out.read_bytes()
    assert script.apply(taken_out)[-1] == "everything is already written; nothing written"
    assert taken_out.read_bytes() == after_first


def test_a_cell_holding_a_third_value_is_refused_and_nothing_is_saved(taken_out):
    """THE CONTROL is the run above on the same copy with the cell left alone, which writes."""
    book = openpyxl.load_workbook(taken_out)
    effects = book["Enchantment Effects"]
    headers = {cell.value: cell.column for cell in effects[1] if cell.value}
    (row,) = [r for r in range(2, effects.max_row + 1)
              if effects.cell(r, headers["Action"]).value == "heal_nearby_enemies"
              and effects.cell(r, headers["Enchantment"]).value == script.HEALED.key_before]
    effects.cell(row, headers["Action Event"]).value = "kill"
    book.save(taken_out)
    before = taken_out.read_bytes()
    assert script.main(["--workbook", str(taken_out)]) == 2
    assert taken_out.read_bytes() == before
    with pytest.raises(script.RulingError, match="Action Event is 'kill', neither 'player_death'"):
        script.apply(taken_out)


def test_take_out_refuses_a_copy_that_does_not_hold_them(taken_out):
    before = taken_out.read_bytes()
    with pytest.raises(script.RulingError, match="does not hold the four; cannot take them out"):
        script.take_out(taken_out)
    assert taken_out.read_bytes() == before


def test_the_script_s_sentences_and_names_are_the_ruled_ones():
    assert {each.key_after: each.after for each in script.REWORDS} == SENTENCES


def test_every_old_tag_list_loses_only_the_death_tag():
    """`Trigger.OnDeath` becomes `Trigger.LowLife` and nothing else moves. THE CONTROL: each old list held the death
    tag, so the replacement changed something."""
    for each in script.REWORDS:
        assert "Trigger.OnDeath" in each.tags_before
        assert each.tags_after.split(", ") == [
            "Trigger.LowLife" if tag == "Trigger.OnDeath" else tag for tag in each.tags_before.split(", ")]


# ---------------------------------------------------------------------------
# The generated tables the engine reads.
# ---------------------------------------------------------------------------

def test_the_four_sentences_and_tags_are_in_the_generated_tables():
    rows = {row["Name"]: row for name in ("EnchantmentsPositive.csv", "EnchantmentsNegative.csv")
            for row in _table(name)}
    for key, sentence in SENTENCES.items():
        assert rows[key]["Effect"] == sentence, key
        assert "Trigger.LowLife" in rows[key]["Tags"] and "Trigger.OnDeath" not in rows[key]["Tags"], key


def test_each_effect_row_hangs_on_its_health_line_with_a_minute_between_firings():
    """THE CONTROL: Archon's Aegis's ten-piece row, the shape these copy, reads the same way with its own line and
    wait, so the columns are the ones that carry a line and a wait."""
    found = {}
    aegis = None
    for row in _table("EnchantmentEffects.csv"):
        pair = (row["Enchantment"], row["Action"])
        if pair in EFFECT_ROWS:
            found[pair] = row
        if row["Enchantment"] == "Positive_Archon_s_Aegis_10_Piece_Bonus_When_your_healt":
            aegis = row
    assert set(found) == set(EFFECT_ROWS)
    for pair, (line, low, high) in EFFECT_ROWS.items():
        row = found[pair]
        assert row["ActionEvent"] == "health_falls_below", pair
        assert float(row["EventValue"]) == line, pair
        assert float(row["TriggerCooldown"]) == 60.0, pair
        assert (float(row["ValueLow"]), float(row["ValueHigh"])) == (low, high), pair
        assert row["Stat"] == "", pair
    assert aegis is not None
    assert (aegis["ActionEvent"], float(aegis["EventValue"]), float(aegis["TriggerCooldown"])) == (
        "health_falls_below", 10.0, 600.0)


def test_no_enchantment_effect_row_acts_at_the_players_death_or_names_the_retired_stat():
    """The owner, 2026-12-06: "Any enchantment that says something along the lines of "when you die..." needs to be
    changed". THE CONTROL: the table still has rows on other events, so an empty read would not pass."""
    rows = _table("EnchantmentEffects.csv")
    assert len(rows) > 700
    assert [row["Enchantment"] for row in rows if row["ActionEvent"] == "player_death"] == []
    assert [row["Enchantment"] for row in rows if row["Stat"] == "auras_end_at_death"] == []
    assert any(row["ActionEvent"] == "health_falls_below" for row in rows)
