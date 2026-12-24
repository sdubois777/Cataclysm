"""The Void Nexus's first attacks: the design document, the decision's table and the code agree on every figure.

WHY THIS EXISTS. The owner read a page of the fight on 2026-12-21 and accepted its figures. They are in three places since:
the design document's paragraph on the Void Nexus, the table of the decision "The Void Nexus pulls, smashes, shoots and
erases" in `docs/DECISIONS.md`, and `FCataclysmVoidNexusFight` in the game. This reads all three:
- the pull, Smash, the Black Shot, Erase, the roar and the second wedge are what the document says;
- each damage of the table is that attack's share of an ordinary hit on the owner's character at the end of tier 1, on whom
  a blow of 1200% lands 241 and 604 on a critical strike;
- every attack is marked for one to two seconds, the rule of every Cataclysm boss;
- a wedge and a Black Shot end at the room's wall;
- its brain is given Erase first and only when one is due, and Smash and the Black Shot share the distance at one radius;
- the boss does nothing of its own before the player's first action, and takes its wedges and warnings with it when it dies.
Its Devour, and the seals that go dark, are `test_the_void_nexus_devours.py`'s.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests named at the end never run
on a pull request. Reading the source as text does.

WHAT IS NOT CHECKED HERE: that an attack hits what it marks, that a burn lands once a second, and that the pull stops on a
seal. The automation tests named at the end check those.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
GAME = REPO_ROOT / "game" / "Source" / "Cataclysm"
DESIGN = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"
DECISIONS = REPO_ROOT / "docs" / "DECISIONS.md"
FIGURES_H = GAME / "Character" / "CataclysmVoidNexusFight.h"
NEXUS_CPP = GAME / "Character" / "CataclysmVoidNexusCharacter.cpp"
FLOOR_H = GAME / "Dungeon" / "CataclysmDungeonFloor.h"
TESTS_CPP = GAME / "Tests" / "CataclysmVoidNexusFightTests.cpp"
#: The way out under it is tested where a practice fight's level is built.
PRACTICE_TESTS_CPP = GAME / "Tests" / "CataclysmPracticeBossTests.cpp"

HEADING = "## 2026-12-21 — The Void Nexus pulls, smashes, shoots and erases: the first half of its fight"

# WHAT A BLOW OF 100% LANDS ON THE OWNER'S CHARACTER AT THE END OF TIER 1, to the hundredth that makes one of 1200% land the
# 241 and, on a critical strike of 2.5 times, the 604 the decision of 2026-12-18 sized the big hits with.
ORDINARY_HIT, CRITICAL = 20.12, 2.5


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(text: str, signature: str) -> str:
    """The braces-matched body of the function whose definition opens with `signature`."""
    start = text.find(signature)
    assert start != -1, f"no longer defines {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{signature!r} is not closed")


def figure(name: str) -> float:
    match = re.search(rf"static constexpr (?:float|int32) {name} = ([0-9.]+)f?;", code(FIGURES_H))
    assert match, f"FCataclysmVoidNexusFight no longer states {name}"
    return float(match.group(1))


def paragraph() -> str:
    found = [line for line in DESIGN.read_text(encoding="utf-8").splitlines()
             if line.startswith("**The Void Nexus is fought in a round black room")]
    assert len(found) == 1, f"the design document has {len(found)} paragraphs on the Void Nexus's fight"
    return found[0]


def entry(heading: str = HEADING) -> str:
    text = DECISIONS.read_text(encoding="utf-8")
    assert text.count(heading) == 1, f"the decision {heading!r} is gone or is there twice"
    start = text.index(heading)
    return text[start:text.index("\n## ", start)]


def row(what: str, heading: str = HEADING) -> list[str]:
    match = re.search(rf"^\| {re.escape(what)} \|(.*)\|$", entry(heading), re.MULTILINE)
    assert match, f"the decision's table has no row for {what}"
    return [cell.strip() for cell in match.group(1).split("|")]


def says(pattern: str) -> re.Match[str]:
    match = re.search(pattern, paragraph())
    assert match, f"the design document no longer says {pattern!r} of the Void Nexus"
    return match


def test_the_design_document_and_the_code_agree() -> None:
    assert float(says(r"towards the middle at (\d+) meter a second").group(1)) * 100 == figure("PullCmPerSecond")
    assert float(says(r"Smash, at a player within (\d+) meters").group(1)) * 100 == figure("SmashReachCm")
    says(r"hits a third of a circle in front of it")
    assert figure("SmashAngleDegrees") == 360 / 3
    says(r"every third Smash hits all the way round it")
    assert figure("RoundSmashEvery") == 3
    says(r"Erase, three times in every (\d+) seconds, marks a tenth of the room")
    assert (figure("ErasesInARound"), figure("RoundSeconds")) == (3, 30.0)
    assert figure("EraseAngleDegrees") == 360 / 10
    assert float(says(r"which then hurts to stand on for (\d+) seconds").group(1)) == figure("EraseBurnSeconds")
    roars = says(r"At (\d+)% of its health it roars for ([0-9.]+) seconds, taking 90% less damage meanwhile, and again at (\d+)%; "
                 r"from the second roar Erase marks a second wedge straight across the room")
    assert float(roars.group(1)) / 100 == figure("VoidlingsHealthFraction")
    assert float(roars.group(2)) == figure("RoarSeconds")
    assert float(roars.group(3)) / 100 == figure("TwoWedgesHealthFraction")


def test_the_decisions_table_and_the_code_agree() -> None:
    assert (round(12 * ORDINARY_HIT), round(12 * ORDINARY_HIT * CRITICAL)) == (241, 604)
    assert row("The pull")[-1].endswith("1 metre a second")
    for what, share in (("Smash", "SmashDamagePercent"), ("Black Shot", "ShotDamagePercent")):
        damage = re.match(r"(\d+) \((\d+)\)", row(what)[0])
        assert damage, f"{what}'s damage is not written as a plain and a critical figure"
        lands = ORDINARY_HIT * figure(share) / 100
        assert [int(at) for at in damage.groups()] == [round(lands), round(lands * CRITICAL)], what
    burn = re.match(r"(\d+) for each second", row("Erase")[0])
    assert burn and int(burn.group(1)) == round(ORDINARY_HIT * figure("EraseBurnPercent") / 100)

    assert row("Smash")[1] == f"{figure('SmashWarningSeconds')} s, all round {figure('RoundSmashWarningSeconds')} s"
    assert row("Black Shot")[1].startswith(f"{figure('ShotWarningSeconds')} s")
    assert row("Erase")[1] == f"{figure('EraseWarningSeconds')} s"
    assert row("Smash")[3] == f"{figure('SmashReachCm') / 100:.0f} metres"
    # THE PAGE'S "EVERY 3 S": the wait after a blow and the next attack's own warning.
    for warning in ("SmashWarningSeconds", "ShotWarningSeconds"):
        assert round(figure("SecondsBetweenAttacks") + figure(warning)) == 3


def test_every_attack_is_marked_for_one_to_two_seconds() -> None:
    for warning in ("SmashWarningSeconds", "RoundSmashWarningSeconds", "ShotWarningSeconds", "EraseWarningSeconds"):
        assert 1.0 <= figure(warning) <= 2.0, warning


def test_what_reaches_the_wall_reaches_the_rooms_own_wall() -> None:
    wall = re.search(r"static constexpr float NexusRoomWallRadiusCm = ([0-9.]+)f;", code(FLOOR_H))
    assert wall and float(wall.group(1)) == figure("RoomReachCm")


def test_the_last_erase_of_a_round_leaves_a_devour_its_time() -> None:
    """AN ERASE BEGINS WITH THE ATTACK AFTER THE ONE IT FELL DUE IN: at most one attack and one wait later, and a think."""
    last = figure("FirstEraseSeconds") + (figure("ErasesInARound") - 1) * figure("SecondsBetweenErases")
    longest = max(figure("SmashWarningSeconds"), figure("RoundSmashWarningSeconds"), figure("ShotWarningSeconds"))
    lands = last + longest + figure("SecondsBetweenAttacks") + 0.25 + figure("EraseWarningSeconds")
    # A DEVOUR'S FIVE SECONDS OF WARNING AND TWO OF DRAG END WITH THE ROUND, so its warning begins at 23.
    warned = figure("RoundSeconds") - figure("DevourDragSeconds") - figure("DevourWarningSeconds")
    assert lands <= warned, f"an Erase can land {lands:.2f} s into a round"


def test_its_brain_is_given_an_erase_only_when_one_is_due() -> None:
    abilities = body(code(NEXUS_CPP), "ACataclysmVoidNexusCharacter::EnemyAbilities(")
    order = [abilities.index(f'TEXT("{name}")') for name in ("Erase", "Smash", "Black Shot")]
    assert order == sorted(order), "its brain takes the first it can use, so Erase has to come first"
    assert "Erase.Phase = IsEraseDue() ? 1 : PhaseNeverReached;" in abilities
    assert "Smash.MaxRangeCm = Fight::SmashReachCm;" in abilities
    assert "Shot.MinRangeCm = Fight::SmashReachCm;" in abilities, "between the two there is ground neither attack reaches"


def test_it_waits_for_the_player_and_leaves_nothing_behind() -> None:
    nexus = code(NEXUS_CPP)
    tick = body(nexus, "void ACataclysmVoidNexusCharacter::Tick(")
    waits = tick.index("bWaitsForThePlayersFirstAction")
    assert waits < tick.index("FightBeganAt = ") < tick.index("StepDevour();") < tick.index("DrawThemIn(DeltaSeconds);")
    for ends in ("void ACataclysmVoidNexusCharacter::HandleDeath(", "void ACataclysmVoidNexusCharacter::EndPlay("):
        assert "ClearTheFloorOfItsAttacks();" in body(nexus, ends), ends
    assert "Brain->CancelWindUp();" in body(nexus, "void ACataclysmVoidNexusCharacter::HandleDeath("), (
        "a Smash's warning, which its brain draws, stays on the floor when it dies")
    pull = body(nexus, "void ACataclysmVoidNexusCharacter::DrawThemIn(")
    assert "ACataclysmNexusSeal::IsSafe(" in pull, "a lit seal no longer stops the pull"


def test_its_tests_are_registered() -> None:
    expected = {
        "AnEraseFallsDueThreeTimesInEveryThirtySeconds",
        "EveryAttackIsMarkedASecondOrTwoAndCanBeWalkedOutOf",
        "FromTheFirstActionItDrawsThePlayerAMetreASecondAndASealStopsIt",
        "SmashHitsAThirdOfACircleAndEveryThirdOneAllTheWayRound",
        "TheBlackShotFliesItsMarkedLaneToTheWallAtThePlayersHeight",
        "EraseMarksAWedgeOnThePlayerWhichThenBurnsForThirtySeconds",
        "TwoOfItsWedgesOverOneBodyBurnItOnceASecond",
        "BelowAQuarterItRoarsAndEraseBurnsStraightAcrossTheRoomToo",
        "WhenItDiesItsWedgesAndMarkersGoAndItsPullStops",
        "KilledWhileItMarksASmashItLeavesNoWarningAndStrikesNobody",
        "AMinuteOfItIsOneMarkedAttackAtATimeAndThreeErasesInEachHalf",
        "AWedgeOfGroundCoversItsAngleAndNothingElseAndIsDrawnAsOne",
        "TheStepsOutStandInTheMiddleOnlyOnceItIsDead",
        "BetweenItsAttacksItTurnsAHundredAndTwentyDegreesASecond",
        "WindingUpItLooksAtTheMarkedPlaceWhenTheBlowFalls",
    }
    found = set(re.findall(r'IMPLEMENT_SIMPLE_AUTOMATION_TEST\(\w+,\s*"Cataclysm\.VoidNexusFight\.(\w+)"',
                           TESTS_CPP.read_text(encoding="utf-8") + PRACTICE_TESTS_CPP.read_text(encoding="utf-8")))
    assert found == expected, sorted(found ^ expected)
