"""The heads-up display asks only about creatures whose bar, name or status line can be on the screen.

WHY THIS EXISTS. In the frame benchmark's scene of 2026-12-21, with about 220 creatures standing, the heads-up display
took 5.7 of the game thread's 20.3 milliseconds a frame, more than anything else. The bars, the names and the status lines
each went over every creature on the floor, wrote its words, and drew them wherever they fell.

WHY IT IS CHECKED FROM PYTHON. `ACataclysmHUD::DrawHUD` never runs in an automation test, because the test command draws
nothing. The tests in `CataclysmCombatOverlayTests.cpp` hold which creature is near enough,
`UCataclysmCombatOverlay::CanReachTheScreen`; what they cannot hold is that the display asks it, and that no part of the
display goes over the whole floor again by itself.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
HUD_CPP = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Interface" / "CataclysmHUD.cpp"

#: What is drawn over a creature, each from the list the display found.
OVER_A_CREATURE = ("DrawOverheadBars", "DrawRarityNames", "DrawStatusLines")


def code() -> str:
    """The display's source with its comments taken out."""
    text = re.sub(r"/\*.*?\*/", " ", HUD_CPP.read_text(encoding="utf-8"), flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(text: str, name: str) -> str:
    found = re.search(rf"\n[^\n;]*ACataclysmHUD::{name}\([^;{{]*\)[^;{{]*\n{{\n(.*?)\n}}\n", text, flags=re.DOTALL)
    assert found, f"CataclysmHUD.cpp has no function {name}"
    return found[1]


def test_only_one_function_goes_over_every_creature() -> None:
    text = code()
    assert "TActorIterator<ACataclysmCharacterBase>" in body(text, "FindOverheads")
    assert text.count("TActorIterator<") == 1, (
        "another part of the heads-up display goes over every actor of a kind each frame. Take the creatures from "
        "FindOverheads, which leaves out the ones that cannot be on the screen.")


def test_it_leaves_out_what_cannot_be_on_the_screen() -> None:
    assert "UCataclysmCombatOverlay::CanReachTheScreen(" in body(code(), "FindOverheads"), (
        "FindOverheads no longer asks whether a creature can be on the screen, so its words are worked out wherever it "
        "stands.")


def test_all_three_are_drawn_from_that_list() -> None:
    text = code()
    frame = body(text, "DrawHUD")
    for name in OVER_A_CREATURE:
        assert f"{name}(Overheads);" in frame, f"DrawHUD does not give {name} the creatures it found"
        assert ": Overheads)" in body(text, name), f"{name} does not go over the creatures it is given"


def test_a_status_line_is_kept_and_its_urgent_words_are_looked_at_in_every_frame() -> None:
    """The tests in `CataclysmHudKeptWordsTests.cpp` hold what is kept and for how long. This holds that it is used."""
    lines = body(code(), "DrawStatusLines")
    assert "StatusLinesKept.LineFor(" in lines, "the display asks for every creature's words in every frame again"
    assert "FCataclysmStatusLines::ShownAtOnce(Overhead.Character)" in lines, (
        "a stun, a knockdown or a death no longer has the line asked for at once, so its word comes late")
    assert "GetRealTimeSeconds()" in lines, "slowed time would keep a line longer than a tenth of a second"
    assert "StatusLinesKept.KeepOnlyThoseSeenAt(Now)" in lines, "lines of creatures long gone are kept"
