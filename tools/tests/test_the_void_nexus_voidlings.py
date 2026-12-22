"""The Void Nexus's voidlings: the design document and the code agree on when they come, what takes them off and their end.

WHY THIS EXISTS. The owner accepted on 2026-12-21 that from 60% of the boss's health one voidling climbs out of each dark
seal after every Devour, three at most, and clings until the player steps on a lit seal. The coordinating session ruled the
day after that they die with the boss and pay nothing. This reads the design document's paragraph and the game's source:
- the health they begin at, the seconds they climb and how many there can be are what the document says;
- they are raised after the seal just used goes dark and before the hit, so that one comes out of that seal too and a boss
  killed by the answer to its own hit leaves none;
- one that climbs neither strikes nor clings;
- only a LIT seal takes them off, and the boss's death ends all of them.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests named at the end never run
on a pull request. Reading the source as text does.
"""

from __future__ import annotations

import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from test_the_void_nexus_fights import GAME, NEXUS_CPP, body, code, figure, says  # noqa: E402

NEXUS_H = GAME / "Character" / "CataclysmVoidNexusCharacter.h"
ENEMY_H = GAME / "Character" / "CataclysmEnemyCharacter.h"
VOIDLING_CPP = GAME / "Character" / "CataclysmVoidlingCharacter.cpp"
GRAVES_H = GAME / "Dungeon" / "CataclysmGraveyardHeadstones.h"
MODE_CPP = GAME / "Dungeon" / "CataclysmDungeonGameMode.cpp"
TESTS_CPP = GAME / "Tests" / "CataclysmVoidNexusVoidlingsTests.cpp"


def test_the_design_document_and_the_code_agree() -> None:
    assert float(says(r"From (\d+)% of its health its voidlings join").group(1)) == 100 * figure("VoidlingsHealthFraction")
    assert re.search(r"PhaseHealthFractions = \{FCataclysmVoidNexusFight::VoidlingsHealthFraction,", code(NEXUS_CPP))
    assert "bool RaisesVoidlings() const { return CurrentPhase() > 1; }" in code(NEXUS_H), (
        "voidlings no longer begin at the first of its health's marks")
    says(r"the seal it has just put out among them, so three at most\.")
    assert figure("DevoursASealStaysDark") == 3
    climbs = float(says(r"It climbs for ([0-9.]+) seconds").group(1))
    stated = re.search(r"static constexpr float ClimbSeconds = ([0-9.]+)f;", code(GRAVES_H))
    assert stated and float(stated.group(1)) == climbs


def test_they_are_raised_after_the_seal_goes_dark_and_before_the_hit() -> None:
    lands = body(code(NEXUS_CPP), "void ACataclysmVoidNexusCharacter::LandTheDevour(")
    steps = [lands.index(step) for step in ("DarkSeals.Add(Used);", "RaiseTheVoidlings();", "StrikeThese(")]
    assert steps == sorted(steps)
    raises = body(code(NEXUS_CPP), "void ACataclysmVoidNexusCharacter::RaiseTheVoidlings(")
    assert "RaisesVoidlings() ?" in raises and ": DarkSeals)" in raises and "BeginTheClimb(" in raises


def test_one_that_climbs_neither_strikes_nor_clings() -> None:
    passive = body(code(ENEMY_H), "virtual bool TakesNoHostileAction() const override")
    assert "|| bClimbing" in passive
    clings = body(code(VOIDLING_CPP), "bool ACataclysmVoidlingCharacter::MayClingTo(")
    assert "!IsClimbing()" in clings, "a voidling clings to a player on its seal before it has climbed out"


def test_a_lit_seal_takes_them_off_and_its_death_ends_them() -> None:
    source = code(NEXUS_CPP)
    off = body(source, "void ACataclysmVoidNexusCharacter::LetALitSealTakeThemOff(")
    assert off.index("ACataclysmNexusSeal::IsSafe(") < off.index("TakeTheVoidlingsOff(")
    assert "LetALitSealTakeThemOff();" in body(source, "void ACataclysmVoidNexusCharacter::Tick(")
    dies = body(source, "void ACataclysmVoidNexusCharacter::HandleDeath(")
    assert dies.index("EndTheVoidlings(") < dies.index("Super::HandleDeath();")
    ends = body(code(MODE_CPP), "void ACataclysmDungeonGameMode::EndTheVoidlings(")
    assert "RecordLastBlow(FCataclysmLastBlow())" in ends, "a voidling's end would name a killer, who would be paid"
    assert "TakeTheVoidlingsOff(Why);" in ends


def test_its_tests_are_registered() -> None:
    found = set(re.findall(r'IMPLEMENT_SIMPLE_AUTOMATION_TEST\(\w+,\s*"Cataclysm\.VoidNexusVoidlings\.(\w+)"',
                           TESTS_CPP.read_text(encoding="utf-8")))
    assert found == {
        "BelowSixtyPercentEachDevourRaisesOneOutOfEveryDarkSeal",
        "ALitSealTakesThemOffThePlayerAndADarkOneDoesNot",
        "WhenItDiesTheyDieWithItAndNoneClingsAnyMore",
    }
