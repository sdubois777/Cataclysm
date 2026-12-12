"""Issue #3201: the four enchantments that acted at the player's death act when health falls below a line.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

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
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = REPO_ROOT / "game" / "Data"
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_death_enchantments_at_low_health_2026_12_09 as script  # noqa: E402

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


def _table(name: str) -> list[dict[str, str]]:
    with (DATA / name).open(encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


# ---------------------------------------------------------------------------
# The script, on copies of the workbook.
# ---------------------------------------------------------------------------

def test_the_repository_holds_the_four():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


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
