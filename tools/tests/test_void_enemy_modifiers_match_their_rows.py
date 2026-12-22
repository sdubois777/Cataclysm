"""The Void's eight enemy modifiers of 2026-12-22: each figure in the C++ is the one its sentence states.

Continuous integration's Python job never builds the C++, so a figure changed in `CataclysmVoidModifiers.h` and not in the
design workbook, or the other way round, would reach a player as a sentence that is not true. Read as text for that reason.
"""
from __future__ import annotations

import csv
import pathlib
import re
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
HEADER = SOURCE / "Character" / "CataclysmVoidModifiers.h"
BODY = SOURCE / "Character" / "CataclysmVoidModifiers.cpp"

sys.path.insert(0, str(REPO_ROOT / "tools"))
import reapply_void_enemy_modifiers_workbook as script  # noqa: E402

EIGHT = {
    "Void_Void_Twin", "Void_Void_Rift", "Void_Nullification_Field", "Void_Crawling_Insanity",
    "Void_Echoes_of_the_Void", "Void_All_Consuming", "Void_Corrupted", "Void_Event_Horizon",
}


def figure(name: str) -> float:
    found = re.search(rf"static constexpr float {name} = (\d+(?:\.\d+)?)f;", HEADER.read_text(encoding="utf-8"))
    assert found, f"{HEADER.name} has no 'static constexpr float {name} = <number>f;'"
    return float(found.group(1))


def rows(table: str) -> dict[str, dict[str, str]]:
    with (REPO_ROOT / "game" / "Data" / table).open(newline="", encoding="utf-8-sig") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


def sentence(key: str) -> str:
    return rows("EnemyModifiers.csv")[key]["Description"]


def test_the_code_names_exactly_the_eight_rows():
    named = set(re.findall(r'Row = TEXT\("(Void_\w+)"\);', BODY.read_text(encoding="utf-8")))
    assert named == EIGHT
    assert EIGHT <= rows("EnemyModifiers.csv").keys()


@pytest.mark.parametrize(("key", "stated", "held"), [
    ("Void_Void_Twin", "takes more than {:.0f}% of its health", lambda: figure("SplitAtShareOfMaxHealth") * 100),
    ("Void_Nullification_Field", "Every {:.0f} seconds a field stands",
     lambda: figure("FieldStandsSeconds") + figure("FieldGoneSeconds")),
    ("Void_Nullification_Field", "stands around it for {:.0f} seconds", lambda: figure("FieldStandsSeconds")),
    ("Void_Crawling_Insanity", "inflict madness for {:.0f} seconds", lambda: figure("CrawlingInsanitySeconds")),
    ("Void_Echoes_of_the_Void", "{:.0f}% of the health you take", lambda: figure("EchoShareOfHealthLost") * 100),
    ("Void_Echoes_of_the_Void", "after {:.0f} seconds", lambda: figure("EchoDelaySeconds")),
    ("Void_All_Consuming", "inflict {:.0f} stacks of void splinter", lambda: figure("AllConsumingStacks")),
    ("Void_Event_Horizon", "lasts {:.0f} seconds", lambda: figure("EventHorizonSeconds")),
])
def test_a_figure_is_the_one_its_sentence_states(key, stated, held):
    assert stated.format(held()) in sentence(key)


def test_each_half_has_half():
    assert figure("SplitHalfShare") == 0.5
    assert "Each has half of the health that was left." in sentence("Void_Void_Twin")


def test_all_consumings_share_and_seconds_are_the_splinters_own_times_its_stacks():
    splinter = rows("StatusEffects.csv")["DoT_Void_Splinter"]
    share = next(float(value) for column, value in splinter.items() if "CurrentH" in column)
    seconds = float(splinter["DurationSeconds"])
    assert (f"{share * figure('AllConsumingStacks'):.0f}% of your current health per second for {seconds:.0f} seconds"
            in sentence("Void_All_Consuming"))


def test_an_echo_cannot_kill_as_its_sentence_says():
    assert "It cannot kill you" in sentence("Void_Echoes_of_the_Void")
    assert "Delivery.bCannotKillThePlayer = true;" in BODY.read_text(encoding="utf-8")


def test_void_twin_is_told_whether_the_loss_was_a_hit():
    """The sentence says "one hit", so the damage code must not call a tick or an aura's pulse one."""
    damage = (SOURCE / "AbilitySystem" / "CataclysmVitalAttributeSet.cpp").read_text(encoding="utf-8")
    call = re.search(r"FCataclysmVoidModifiers::OnHealthLost\((.*?)\);", damage, re.S)
    assert call and "!Hit.bIsDamageOverTime && !Hit.bIsAnAurasPulse" in call.group(1)


@pytest.mark.parametrize("path", [
    "AbilitySystem/CataclysmSkillTemplate.cpp", "AbilitySystem/CataclysmAbilitySystemComponent.cpp",
    "Interface/CataclysmSkillBar.cpp",
])
def test_every_place_that_refuses_a_locked_skill_asks_the_voids_lock(path):
    code = (SOURCE / path).read_text(encoding="utf-8")
    asks = len(re.findall(r"FCataclysmVoidModifiers::OnlyTheBasicAttackFor\(", code))
    assert asks == (2 if path.endswith("SkillTemplate.cpp") else 1)


def test_the_workbook_holds_what_the_script_writes():
    assert script.plan(openpyxl.load_workbook(script_workbook())) == []


def script_workbook() -> pathlib.Path:
    return REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"


def a_book(texts: dict[str, str]):
    book = openpyxl.Workbook()
    book.active.title = "Enemy Modifiers"
    book.create_sheet("DoTs")
    for index, (sheet, name, old, _) in enumerate(script.EDITS, start=2):
        book[sheet].cell(index, 1).value = f"{name}: {texts.get(name, old)}"
    return book


def test_the_script_writes_six_cells_once_and_refuses_a_changed_one(tmp_path):
    path = tmp_path / "book.xlsx"
    a_book({}).save(path)
    script.main(str(path))
    written = openpyxl.load_workbook(path)
    assert script.plan(written) == []
    assert written["Enemy Modifiers"].cell(2, 1).value == f"Void Twin: {script.EDITS[0][3]}"
    assert written["DoTs"].cell(7, 1).value == f"Void Rift: {script.EDITS[-1][3]}"

    a_book({"Voidlings": "somebody else's text"}).save(path)
    with pytest.raises(SystemExit, match="neither the old text nor the new"):
        script.main(str(path))
