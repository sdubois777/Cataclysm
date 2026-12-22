"""What a player is told about losing a run to their corrupted double. Issue #2693.

`Cataclysm.DoubleEndsTheRun.` checks when each sentence is said. A test with no screen cannot read the empire map's
label, so this checks that the label is given the sentence, and that the design document says what the game says.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
DESIGN = (REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md").read_text(encoding="utf-8")


def read(*parts: str) -> str:
    return SOURCE.joinpath(*parts).read_text(encoding="utf-8")


def test_the_empire_map_shows_that_the_residue_is_still_past_the_threshold() -> None:
    widget = read("Interface", "CataclysmEmpireMapWidget.cpp")
    label = widget[widget.index("SurgeLabel->SetText(FText::FromString("):]
    label = label[:label.index(")));")]
    assert "StillPast = UCataclysmEmpireMapLayout::StillPastTheThresholdLineIn(this, Run);" in widget
    assert "*StillPast" in label, "the label no longer holds the sentence"
    holes = len(re.findall(r"%[sd]", label[:label.index('"),')]))
    assert holes == 9, f"the label's text has {holes} places for values; the sentence's is the ninth"


def test_the_design_says_what_the_notices_say() -> None:
    ending = "If it kills you, the run is lost."
    notices = read("Dungeon", "CataclysmDoubleWarning.cpp")
    assert ending in notices, "the notices no longer end with it"
    assert f'Each notice ends "{ending}"' in DESIGN


def test_the_design_says_a_consumed_character_can_be_marked_again() -> None:
    assert ("While the character is still past the threshold, the next item or craft that raises its residue asks the "
            "question again, and a yes marks it again; the empire map says so after the loss.") in DESIGN
