"""The owner's edit of the empire upgrade tree, 2026-12-17, slice 5: Exclusionary Mapping and Sovereign's Haste.

WHY THIS EXISTS. The owner's edit made both nodes grant character experience, which the game did not have, so both
were refused until this slice built them as an increase to the character's `experience_gain` inside a dungeon:

  Exclusionary Mapping  "Gain +5% experience for every floor added to dungeons per point": 5% a point for each floor
                        added to the dungeon being walked, the dungeon state's `FloorsAdded` (Q1), to +100% (F4). The
                        cap is this node's alone (Q3).
  Sovereign's Haste     "Gain 2% additional experience per point per active Cataclysm": 2% a point for each active
                        Cataclysm, with no cap (Q2).

The skills' share of a kill follows the character's (Q4), because both are asked through `ExperienceAfterGain`. That
function now rounds down within a millionth of the figure, so float rounding does not cost a point.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the `Cataclysm.EmpireTreeLoot.` automation
tests never run on a pull request.
"""

from __future__ import annotations

import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
TREE_CPP = SOURCE / "Player" / "CataclysmEmpireTree.cpp"
ENEMY_CPP = SOURCE / "Character" / "CataclysmEnemyCharacter.cpp"
STATE_CPP = SOURCE / "Player" / "CataclysmPlayerState.cpp"
STATE_H = SOURCE / "Player" / "CataclysmPlayerState.h"
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402

THE_TWO = ("Exclusionary Mapping", "Sovereign's Haste")


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(text: str, signature: str, where: str) -> str:
    """The braces-matched body of the function whose signature opens at `signature`."""
    start = text.find(signature)
    assert start != -1, f"{where} no longer defines {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{signature!r} in {where} is not closed")


def test_the_two_are_built_with_the_owners_figures_and_neither_is_refused() -> None:
    assert gen.EMPIRE_TREE_EFFECTS["Exclusionary Mapping"] == [("ExperiencePerFloorAdded", 0.05, 0, "", 1.00)]
    assert gen.EMPIRE_TREE_EFFECTS["Sovereign's Haste"] == [("ExperiencePerActiveType", 0.02)]
    built = {name: gen.EMPIRE_TREE_BUILT.get(name) for name in THE_TWO}
    assert built == {"Exclusionary Mapping": 5, "Sovereign's Haste": 5}, built
    refused = [name for name in THE_TWO if name in gen.EMPIRE_TREE_REFUSED]
    assert not refused, f"{refused} are still refused"
    assert "tree experience" not in gen.EMPIRE_TREE_SYSTEMS


def test_exclusionary_mapping_counts_the_walked_dungeons_floors_added_to_its_own_cap() -> None:
    """Q1 and Q3: the floors are the dungeon state's, and the cap holds the floors' total and nothing else."""
    figure = body(code(TREE_CPP), "float UCataclysmEmpireTree::ExperienceFor(", "CataclysmEmpireTree.cpp")
    assert re.search(r"PerFloor\s*=\s*Bonuses\.ExperiencePerFloorAdded\s*\*\s*static_cast<float>\("
                     r"FMath::Max\(0,\s*State\.FloorsAdded\)\)", figure), figure
    assert re.search(r"PerFloor\s*=\s*FMath::Min\(PerFloor,\s*Bonuses\.FloorAddedExperienceCap\)", figure), figure
    assert re.search(r"PerType\s*=\s*Bonuses\.ExperiencePerActiveType\s*\*\s*static_cast<float>\("
                     r"FMath::Max\(0,\s*State\.ActiveTypes\)\)", figure), figure
    assert "Min(PerType" not in figure and "Min(PerFloor + PerType" not in figure, (
        "Sovereign's Haste has no cap (Q2), and Exclusionary Mapping's does not hold it (Q3)")
    assert re.search(r"return\s+100\.0f\s*\*\s*\(PerFloor\s*\+\s*PerType\)", figure), figure


def test_the_figure_is_an_increase_to_experience_gain_which_the_kill_and_the_skills_share_read() -> None:
    lines = body(code(TREE_CPP), "UCataclysmEmpireTree::PlayerStatModifiersFor(", "CataclysmEmpireTree.cpp")
    assert re.search(r'Add\(TEXT\("experience_gain"\),\s*ECataclysmStatBucket::Increased,\s*'
                     r"ExperienceFor\(Bonuses,\s*State\)\)", lines), lines
    # Q4: the character's grant and the skills' grant both go through ExperienceAfterGain.
    # AND A KILL'S EXPERIENCE IS DIVIDED IN DOUBLE AND ROUNDED DOWN WITHIN A MILLIONTH, so +260% of 100 is 360 and not
    # the 359 that 3.6 divided in float (3.5999999) floors to: the whole Unreal run of 2026-12-17 failed on it.
    state = code(STATE_CPP)
    gain = body(state, "int64 ACataclysmPlayerState::ExperienceAfterGain(", "CataclysmPlayerState.cpp")
    assert re.search(r"100\.0f\)\)\s*/\s*100\.0\);", gain), "the share is divided by 100 in float again"
    assert re.search(r"FloorToDouble\(Raw\s*\+\s*FMath::Abs\(Raw\)\s*\*\s*ExperienceFloorTolerance\)", gain), gain
    assert re.search(r"ExperienceFloorTolerance\s*=\s*1\.0e-6;", code(STATE_H))
    enemy = code(ENEMY_CPP)
    assert re.search(r"GrantExperience\(State->ExperienceAfterGain\(", enemy)
    assert re.search(r"GrantSkillExperience\(State->ExperienceAfterGain\(", enemy)
