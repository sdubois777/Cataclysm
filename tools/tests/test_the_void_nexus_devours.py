"""The Void Nexus's Devour: the design document, the decision's table and the code agree, and the seals keep their promise.

WHY THIS EXISTS. The owner accepted a page of the fight on 2026-12-21. Its Devour is survived on a lit seal, and seals run
out, so a figure moved by itself can make it impossible to survive. This reads the design document's paragraph, the table of
the decision "The Void Nexus devours", and the game's source:
- its warning, drag, rest, hit, and how long a seal is dark are what the document and the table say;
- of the five seals two are always lit, whatever the count of dark ones;
- a lit seal can be reached on foot from within 6 metres of the middle, whichever two are lit, before it hits;
- the hit and the drag both ask whether a body is on a LIT seal, and the hit asks before the seal used goes dark;
- the boss begins no attack from its longest warning before the seals flash, and puts every seal back when it dies;
- the boss bar counts down to it and the arrows point at the lit seals.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests named at the end never run
on a pull request. Reading the source as text does.

WHAT IS NOT CHECKED HERE: that it hits whom it should, that an Erase turns away from the last clear seal, and what a seal
shows. The automation tests named at the end check those. That a flashing seal is seen in time is for a person playing it.
"""

from __future__ import annotations

import itertools
import math
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from test_the_void_nexus_fights import (  # noqa: E402
    CRITICAL,
    FLOOR_H,
    GAME,
    NEXUS_CPP,
    ORDINARY_HIT,
    body,
    code,
    figure,
    row,
    says,
)

FIGURES_CPP = GAME / "Character" / "CataclysmVoidNexusFight.cpp"
NEXUS_H = GAME / "Character" / "CataclysmVoidNexusCharacter.h"
SEAL_H = GAME / "Dungeon" / "CataclysmNexusSeal.h"
ARROW_CPP = GAME / "Interface" / "CataclysmOffScreenArrow.cpp"
HUD_CPP = GAME / "Interface" / "CataclysmHUD.cpp"
TESTS_CPP = GAME / "Tests" / "CataclysmVoidNexusDevourTests.cpp"

HEADING = ("## 2026-12-21 — The Void Nexus devours: every 30 seconds it hits whoever is on no lit seal, and the seal used "
           "goes dark")


def constant(path: pathlib.Path, name: str) -> float:
    match = re.search(rf"static constexpr (?:float|int32) {name} = ([0-9.]+)f?;", code(path))
    assert match, f"{path.name} no longer states {name}"
    return float(match.group(1))


def test_the_design_document_and_the_code_agree() -> None:
    assert float(says(r"Devour hits every (\d+) seconds, and the boss bar counts down to it").group(1)) == figure("RoundSeconds")
    assert float(says(r"The lit seals flash for (\d+) seconds").group(1)) == figure("DevourWarningSeconds")
    drag = says(r"dragged towards the middle at ([0-9.]+) meters a second for (\d+) seconds while the whole floor is marked")
    assert float(drag.group(1)) * 100 == figure("DevourDragCmPerSecond")
    assert float(drag.group(2)) == figure("DevourDragSeconds")
    assert float(says(r"the boss rests for (\d+) seconds after it").group(1)) == figure("DevourRestSeconds")
    assert float(says(r"is then dark for (\d+) seconds, so two seals are always lit").group(1)) == (
        figure("DevoursASealStaysDark") * figure("RoundSeconds"))
    assert float(says(r"Devour's hit is (\d+)% of the boss's weapon damage").group(1)) == figure("DevourDamagePercent")


def test_the_decisions_table_and_the_code_agree() -> None:
    cells = row("Devour", HEADING)
    lands = ORDINARY_HIT * figure("DevourDamagePercent") / 100
    assert cells[0] == f"{round(lands)} ({round(lands * CRITICAL)})"
    assert cells[1] == (f"{figure('DevourWarningSeconds'):.0f} s of flashing seals, then the "
                        f"{figure('DevourDragSeconds'):.0f} s drag")
    assert cells[2] == f"every {figure('RoundSeconds'):.0f} s"


def test_two_seals_are_always_lit() -> None:
    assert constant(FLOOR_H, "NexusSealCount") - figure("DevoursASealStaysDark") >= 2


def seconds_to(seal: float, at: tuple[float, float], speed: float, nearest: float) -> float:
    """When a player walking from `at` is on the seal at that bearing, drawn in all the while, or infinity if it hits first."""
    away, radius = constant(FLOOR_H, "NexusSealFromMiddleCm"), constant(SEAL_H, "RadiusCm")
    goal = (away * math.cos(math.radians(seal)), away * math.sin(math.radians(seal)))
    step, (x, y) = 0.05, at
    warned, ends = figure("DevourWarningSeconds"), figure("DevourWarningSeconds") + figure("DevourDragSeconds")
    for beat in range(1, round(ends / step) + 1):
        passed = beat * step
        drawn = figure_once("DevourDragCmPerSecond") if passed > warned + 1e-6 else figure_once("PullCmPerSecond")
        out = math.hypot(x, y)
        x, y = x - x / out * drawn * step, y - y / out * drawn * step
        if passed > 0.3 + 1e-6:
            way_x, way_y = goal[0] - x, goal[1] - y
            inwards = x * way_x + y * way_y
            share = min(1.0, max(0.0, -inwards / (way_x ** 2 + way_y ** 2)))
            if inwards < 0 and math.hypot(x + share * way_x, y + share * way_y) < nearest:
                # THE BOSS'S BODY IS IN THE WAY, so along the line that just touches it, on the seal's side.
                side = 1.0 if x * goal[1] - y * goal[0] <= 0 else -1.0
                turn = side * math.asin(min(1.0, nearest / math.hypot(x, y)))
                way_x, way_y = -x * math.cos(turn) + y * math.sin(turn), -x * math.sin(turn) - y * math.cos(turn)
            length = math.hypot(way_x, way_y)
            x, y = x + way_x / length * speed * step, y + way_y / length * speed * step
        out = math.hypot(x, y)
        held = max(out, nearest)
        x, y = x / out * held, y / out * held
        if math.hypot(goal[0] - x, goal[1] - y) <= radius:
            return passed
    return math.inf


FIGURES: dict[str, float] = {}


def figure_once(name: str) -> float:
    """`figure`, which reads the file, asked once for each name."""
    if name not in FIGURES:
        FIGURES[name] = figure(name)
    return FIGURES[name]


def test_a_lit_seal_is_reached_on_foot_whichever_two_are_lit() -> None:
    """AT 4 METRES A SECOND, THE WALK A CHARACTER BEGINS WITH, from 2.2 and from 6 metres out.

    The boss's body has a radius of 1.74 m and the player's one of 0.42, so 2.162 m is as near as they come.
    """
    bearings = [360.0 / constant(FLOOR_H, "NexusSealCount") * which for which in range(5)]
    for along in (220.0, 600.0):
        for bearing in range(0, 360, 12):
            at = (along * math.cos(math.radians(bearing)), along * math.sin(math.radians(bearing)))
            each = [seconds_to(seal, at, 400.0, 216.2) for seal in bearings]
            for one, other in itertools.combinations(each, 2):
                assert min(one, other) < math.inf, f"from {along:.0f} cm out at {bearing} degrees neither of two is reached"


def test_the_hit_and_the_drag_ask_for_a_lit_seal() -> None:
    nexus = code(NEXUS_CPP)
    draws = body(nexus, "void ACataclysmVoidNexusCharacter::DrawThemIn(")
    hits = body(nexus, "void ACataclysmVoidNexusCharacter::LandTheDevour(")
    assert "ACataclysmNexusSeal::IsSafe(" in draws and "ACataclysmNexusSeal::IsSafe(" in hits
    assert "Seal->IsLit()" in body(code(GAME / "Dungeon" / "CataclysmNexusSeal.cpp"), "bool ACataclysmNexusSeal::IsSafe(")
    assert hits.index("ACataclysmNexusSeal::IsSafe(") < hits.index("Used->SetLit(false);") < hits.index("StrikeThese("), (
        "whoever stands on the seal that goes dark has to be spared by it, and it goes dark before a hit that may kill the boss")
    assert "Fight::DevourDamagePercent" in hits


def test_the_brain_begins_nothing_of_its_own_near_a_devour() -> None:
    assert re.search(r"IsChannellingItsOwnAttack\(\) const override\s*\{\s*return DevourNow\(\) != "
                     r"FCataclysmVoidNexusFight::EDevour::None;", code(NEXUS_H)), "its brain is no longer held for a Devour"
    longest = max(figure(name) for name in ("SmashWarningSeconds", "RoundSmashWarningSeconds", "ShotWarningSeconds",
                                            "EraseWarningSeconds"))
    assert longest == figure("RoundSmashWarningSeconds")
    assert "DevourDragSeconds + DevourWarningSeconds + RoundSmashWarningSeconds" in body(
        code(FIGURES_CPP), "FCataclysmVoidNexusFight::EDevour FCataclysmVoidNexusFight::DevourAt(")


def test_an_erase_is_turned_before_it_is_marked() -> None:
    nexus = code(NEXUS_CPP)
    assert "MarkedFacings = FacingsOfAnErase(AimedAt);" in body(
        nexus, "void ACataclysmVoidNexusCharacter::BeginEnemyAbilityWindUp(")
    assert "Fight::TurnToLeaveASealClear(" in body(
        nexus, "TArray<FVector> ACataclysmVoidNexusCharacter::FacingsOfAnErase(")
    assert "MarkedFacings" in body(nexus, "void ACataclysmVoidNexusCharacter::LayTheWedges("), (
        "the ground that burns is no longer the ground that was marked")


def test_it_puts_every_seal_back() -> None:
    clear = body(code(NEXUS_CPP), "void ACataclysmVoidNexusCharacter::ClearTheFloorOfItsAttacks(")
    for undone in ("DevourMarker->Dismiss();", "Seal->SetLit(true);", "Seal->Warn(ACataclysmNexusSeal::EWarning::None);"):
        assert undone in clear, undone


def test_the_screen_shows_when_and_where() -> None:
    hud = code(HUD_CPP)
    bar = body(hud, "void ACataclysmHUD::DrawBossBar(")
    assert "UCataclysmBossBar::DevourCountText(Nexus->SecondsToDevour())" in bar
    arrows = body(hud, "void ACataclysmHUD::DrawBossFightArrows(")
    assert "UCataclysmOffScreenArrow::SealsToPointAt(ACataclysmDungeonGameMode::CataclysmBossIn(this))" in arrows
    assert "UCataclysmOffScreenArrow::HeadstonesToPointAt(" in arrows
    points = body(code(ARROW_CPP), "TArray<ACataclysmNexusSeal*> UCataclysmOffScreenArrow::SealsToPointAt(")
    assert "Seal->IsLit()" in points and "UCataclysmSkillEffects::IsDead(Boss)" in points


def test_a_seal_flashes_no_faster_than_is_safe() -> None:
    """WCAG 2.2, success criterion 2.3.1: nothing flashes more than three times in any one second."""
    assert constant(SEAL_H, "FlashesPerSecond") < 3.0


def test_its_tests_are_registered() -> None:
    expected = {
        "EveryThirtySecondsItWarnsFiveDragsTwoHitsAndRestsThree",
        "ALitSealCanBeReachedBeforeItHitsWhicheverTwoAreLit",
        "WhereverItIsAimedAnEraseLeavesALitSealClear",
        "ASealSwellsTwiceASecondWhenItWarnsAndIsFaintLinesWhenItIsDark",
        "ItWarnsThenDragsEverythingInThenHitsWhoeverIsOnNoLitSeal",
        "OnALitSealNothingMovesOrHitsThePlayerAndOnADarkOneBothDo",
        "EachSealIsDarkForThreeDevoursAndTwoAreAlwaysLit",
        "WhenItHitsOneOfTheTwoLitSealsIsNotBurningGround",
        "TheArrowsPointAtEveryLitSealWhileItLives",
        "KilledInADevourItLeavesNoMarkHitsNobodyAndLightsEverySeal",
        "KilledByWhatItsOwnDevourGaveBackItDiesAndDoesNotHangTired",
        "AtSixtyPercentItRoarsAndARoarInADragIsPlayedAfterTheHit",
    }
    found = set(re.findall(r'IMPLEMENT_SIMPLE_AUTOMATION_TEST\(\w+,\s*"Cataclysm\.VoidNexusDevour\.(\w+)"',
                           TESTS_CPP.read_text(encoding="utf-8")))
    assert found == expected, sorted(found ^ expected)
