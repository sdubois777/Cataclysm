"""The scale `skills_ready` is refused on every row but a timed pool action.

"Every 5 seconds you lose 1%-2% of your maximum health for each of your skills
that is ready to use" (D2-6, the new-code drawbacks' slice 3, 2026-12-18) is a
pool action on `every_seconds`, scaled by `skills_ready`. The game counts the
ready skills in one place, `UCataclysmAbilitySystemComponent::ApplyPoolAction`,
for a pool action of that scale: whether a skill is ready asks its activation
test, which asks the character's stats, which are judged against the
conditions, so the count cannot be one of the conditions. Everywhere else it
is unknown, and a row naming it there would silently count nothing. The
coordinating session ruled on 2026-12-18 that the generator refuses such a
row, and this file is the check of that refusal.

THE ROWS ARE ON A MADE-UP SHEET, as the generator's other tests of a row built
ahead of the workbook are: no row of `game/Data/EnchantmentEffects.csv` names
the scale yet. Its rows land in the one workbook slice that carries all
fourteen new-code drawbacks.
"""

from __future__ import annotations

import pathlib
import sys

import openpyxl
import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import generate_datatables as gen  # noqa: E402

HEADER = ["Enchantment", "Effect", "Stat", "Value Kind", "Value Low",
          "Value High", "Required Tags", "Condition", "Condition Value",
          "Scale", "Scale Step", "Action", "Action Event", "Fraction Of",
          "Scale Max Steps", "Stack Seconds", "Scale Offset",
          "Every Seconds", "Every Nth", "Scale Step High",
          "Stack Seconds High", "Condition 2", "Condition Value 2",
          "Condition Value High", "Trigger Cooldown", "Event Value",
          "Ailment", "Damage Share", "Adds Tags", "Removes Tags", "Event Tags"]

WORDS = ("Every 5 seconds you lose 1%-2% of your maximum health for each of "
         "your skills that is ready to use")

#: The row as the workbook slice will write it: a health loss on
#: `every_seconds`, a fraction of the maximum, scaled by `skills_ready`.
TIMED_LOSS = {"Value Low": -1.0, "Value High": -2.0, "Action": "health",
              "Action Event": "every_seconds", "Fraction Of": "maximum",
              "Every Seconds": 5.0, "Scale": "skills_ready", "Scale Step": 1.0}


def workbook_with(path: pathlib.Path, sheets: dict[str, list[list]]) -> pathlib.Path:
    """Build a workbook from {sheet name: rows}, with a Tags sheet."""
    book = openpyxl.Workbook()
    book.remove(book.active)
    sheets = dict(sheets)
    sheets.setdefault("Tags", [["Tag Name", "Description"],
                               ["Element.War", "Physical"]])
    for name, rows in sheets.items():
        sheet = book.create_sheet(name)
        for row in rows:
            sheet.append(row)
    book.save(path)
    return path


def read(tmp_path: pathlib.Path, columns: dict) -> list[dict]:
    """The generator's rows for a made-up sheet holding the one negative row."""
    values = {"Enchantment": gen.row_name("Negative", WORDS[:48]),
              "Effect": WORDS}
    values.update(columns)
    enchantments = [
        ["Positives", "Type", "Weight", "Column 4", None,
         "Negatives", "Type", "Weight", "Tags"],
        ["You have 20% more hp.", "Generic", 3, "Stat.Defense.Life", None,
         WORDS, "Generic", 2, "Stat.Defense.Life"],
    ]
    return gen.enchantment_effects(openpyxl.load_workbook(workbook_with(
        tmp_path / "skills_ready.xlsx",
        {"Enchantments": enchantments,
         "Enchantment Effects": [HEADER,
                                 [values.get(column) for column in HEADER]]})))


def test_the_scale_is_one_the_game_knows_and_names_the_same():
    source = (ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"
              / "CataclysmStatPipeline.cpp").read_text(encoding="utf-8")
    assert "skills_ready" in gen.SCALES
    assert '{ TEXT("skills_ready"),        ECataclysmStatScale::PerSkillReady }' in source


def test_a_timed_pool_action_may_name_it(tmp_path):
    rows = read(tmp_path, TIMED_LOSS)
    assert [(row["Action"], row["ActionEvent"], row["Scale"]) for row in rows] \
        == [("health", "every_seconds", "skills_ready")]


@pytest.mark.parametrize("changed, what", [
    ({"Action Event": "hit_taken", "Every Seconds": None}, "an action on another event"),
    ({"Action": None, "Action Event": None, "Fraction Of": None,
      "Every Seconds": None, "Stat": "damage", "Value Kind": "increased"},
     "a stat row"),
])
def test_any_other_row_naming_it_is_refused(tmp_path, changed, what):
    columns = dict(TIMED_LOSS)
    columns.update(changed)
    with pytest.raises(gen.DataError, match="skills_ready") as refused:
        read(tmp_path, columns)
    assert "count nothing" in str(refused.value), what


def test_the_refusal_names_the_one_kind_of_row_allowed():
    with pytest.raises(gen.DataError, match="every_seconds"):
        gen.refuse_skills_ready_off_a_timed_pool_action(
            "Passive Effects", 3, "a node", "skills_ready", "", "")
    gen.refuse_skills_ready_off_a_timed_pool_action(
        "Enchantment Effects", 3, "a row", "auras_held", "", "")
