"""Every sentence and affix name a player reads says Fervour, not "class resource". Fervour slice A, 2026-12-18.

The game calls the resource Fervour on its bar and in the design document. The coordinating session ruled on
2026-12-17 that every player-visible "class resource" says Fervour, without losing what saves hold: the 19 renamed
enchantment rows each have an alias line, which `test_a_reword_must_not_rename_a_row.py` checks.

ONE EXCEPTION, NAMED: the affix "Flat maximum class resource". An affix's row name is made from its name, and saved
items store that row name, so renaming it needs an affix rename table first. That is slice B; until it lands the
affix keeps its words, and this file says so rather than skipping it in silence.

These read the generated tables the game reads. `tools/reapply_fervour_words_workbook_edit.py` made the edit, and its
own refusal checks cover the workbook.
"""

from __future__ import annotations

import csv
import pathlib

import pytest

import reapply_fervour_words_workbook_edit as edit

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = REPO_ROOT / "game" / "Data"

OLD_WORDS = "class resource"

#: The one visible text allowed to keep the old words, until slice B's affix rename table.
WAITS_FOR_SLICE_B = {("Affixes", "AffixName", "Flat maximum class resource")}

#: (table, the column a player reads). `EnchantmentEffects.csv` is not here because it carries no sentence: the
#: workbook's Enchantment Effects sheet has one, which the generator checks against the Enchantments sheet and drops.
VISIBLE = (
    ("EnchantmentsPositive", "Effect"),
    ("EnchantmentsNegative", "Effect"),
    ("Affixes", "AffixName"),
)


def read(name: str) -> list[dict]:
    path = DATA / f"{name}.csv"
    if not path.is_file():
        pytest.skip(f"{path.name} has not been generated")
    with path.open(encoding="utf-8") as handle:
        return list(csv.DictReader(handle))


def test_no_visible_sentence_or_affix_name_says_class_resource():
    read_count = 0
    found = []
    for table, column in VISIBLE:
        for row in read(table):
            read_count += 1
            text = row[column]
            if OLD_WORDS in text.lower() and (table, column, text) not in WAITS_FOR_SLICE_B:
                found.append(f"{table}.{column}: {text!r}")
    assert read_count > 800, f"only {read_count} rows read, so the check below covered too little"
    assert not found, "these still say 'class resource'; the 2026-12-17 ruling says Fervour:\n  " + "\n  ".join(found)


def test_the_one_exception_is_still_there_until_slice_b():
    """When slice B renames the flat affix, this fails and the exception above should be deleted with it."""
    names = {row["AffixName"] for row in read("Affixes")}
    for _, _, text in WAITS_FOR_SLICE_B:
        assert text in names, f"{text!r} is gone: delete it from WAITS_FOR_SLICE_B"


def test_each_of_the_nineteen_rows_reads_fervour_under_its_new_name():
    renames = edit.renames()
    assert len(renames) == 19
    by_name = {}
    for table in ("EnchantmentsPositive", "EnchantmentsNegative"):
        by_name.update({row["Name"]: row["Effect"] for row in read(table)})
    for _sign, old, new, old_key, new_key in renames:
        assert old_key not in by_name, f"{old_key} is still a row"
        assert by_name.get(new_key) == new, f"{new_key} reads {by_name.get(new_key)!r}, not {new!r}"
        assert old.replace(OLD_WORDS, "Fervour") == new, "the one-replacement rule: nothing else in the sentence moves"


def test_the_new_affix_is_an_increase_on_maximum_fervour_on_the_flat_affixs_slots():
    affixes = {row["AffixName"]: row for row in read("Affixes")}
    new = affixes.get("Increased maximum Fervour")
    flat = affixes["Flat maximum class resource"]
    mana = affixes["Increased maximum mana"]
    assert new is not None, "the new affix row is missing"
    assert (new["Stat"], new["ValueKind"], new["Position"]) == ("class_resource", "increased", "prefix")
    assert new["AllowedSlots"] == flat["AllowedSlots"] == "Necklace, Relic"
    tiers = [column for column in mana if column.startswith("T") and column[1:2].isdigit()]
    assert tiers, "no tier columns found, so the comparison below would pass having compared nothing"
    assert [new[t] for t in tiers] == [mana[t] for t in tiers], "a copy of Increased maximum mana's tiers"
