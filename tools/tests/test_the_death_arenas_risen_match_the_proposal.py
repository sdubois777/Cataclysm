"""The Death arena's Risen are the proposal's: when they climb out, how many stand, and what each is worth. Slice 2b.

WHY THIS EXISTS. `docs/Proposal_Death_Cataclysm_Boss.md`, the Risen's row of the attack table, says each active
headstone raises one every 8 s, the first 4 s after it becomes active; at most 12 stand at once; each walks at 4.0 m a
second, hits for 20% every 1.5 s (40% until the owner's "Halve the Risen's hit" of 2026-12-12) and holds 0.5% of the
Gatekeeper's maximum health. The coordinating session ruled on
2026-12-10 that these are set in code, with no workbook row. The rule that holds them is `FCataclysmGraveRisen`; the
creature is `ACataclysmGraveRisenCharacter`; the dungeon game mode raises them.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests in
`CataclysmGraveyardHeadstonesTests.cpp` and the five `Cataclysm.BossFloor.` Risen tests never run on a pull request.
Reading the source as text does, and the proposal's own row is read here beside it.

WHAT IS NOT: whether a Risen climbs out on time, is capped, or survives a load, which only running it shows. The
automation tests check that.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
RISEN_H = SOURCE / "Character" / "CataclysmGraveRisenCharacter.h"
RISEN_CPP = SOURCE / "Character" / "CataclysmGraveRisenCharacter.cpp"
SAVE_APPLY = SOURCE / "Save" / "CataclysmSaveApply.cpp"
GAME_MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
PROPOSAL = REPO_ROOT / "docs" / "Proposal_Death_Cataclysm_Boss.md"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def braced(text: str, opener: str) -> str:
    """The braces-matched block that follows the first `opener` in `text`."""
    start = text.find(opener)
    assert start != -1, f"no longer has {opener!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{opener!r} is not closed")


def risen_rule() -> str:
    """`FCataclysmGraveRisen`'s own body: the headstones' struct beside it has a constant of the same name."""
    return braced(code(RULE_H), "struct CATACLYSM_API FCataclysmGraveRisen")


def figure(name: str, kind: str = "float") -> float:
    match = re.search(rf"static constexpr {kind} {name} = (-?[0-9.]+)f?;", risen_rule())
    assert match, f"FCataclysmGraveRisen no longer states {kind} {name}"
    return float(match.group(1))


def risen_row() -> str:
    """The proposal's attack-table row for the Risen."""
    rows = [line for line in PROPOSAL.read_text(encoding="utf-8").splitlines() if line.startswith("| 10 | **The Risen**")]
    assert len(rows) == 1, f"the proposal has {len(rows)} Risen rows in its attack table, expected 1"
    return rows[0]


def test_the_proposals_row_still_says_what_the_code_was_built_from():
    row = risen_row()
    for said in ("4.0 m a second", "hits for 20% every 1.5 s", "0.5% of the Gatekeeper's maximum health",
                 "raises one every 8 s, the first 4 s after it becomes active", "At most 12 stand at once"):
        assert said in row, f"the proposal's Risen row no longer says {said!r}; the code was built from it"


def test_the_raise_timing_and_the_cap_are_the_proposals():
    assert figure("FirstRaiseSeconds") == 4.0
    assert figure("RaiseEverySeconds") == 8.0
    assert figure("MostStanding", "int32") == 12


def test_what_a_risen_is_worth_is_the_proposals():
    # THE SHARES AT COMMON, WHICH THE RUNG MULTIPLIES. See the Herald test below.
    assert figure("HealthShareOfTheBoss") == 0.005
    assert figure("HitShareOfTheBoss") == 0.20
    assert figure("SecondsBetweenStrikes") == 1.5
    assert figure("WalkCmPerSecond") == 400.0


def test_the_creature_reads_its_figures_from_the_rule_and_swings_attack4():
    creature = code(RISEN_CPP)
    assert "MaxWalkSpeed = FCataclysmGraveRisen::WalkCmPerSecond" in creature
    assert "return FCataclysmGraveRisen::SecondsBetweenStrikes;" in creature
    assert 'SwingAnimationName = TEXT("Anim_Attack4_Lich")' in creature
    assert re.search(r"static constexpr float SwingStrikeSeconds = 0\.5f;", code(RISEN_H))


def test_a_load_puts_a_risen_back_by_its_tag_and_the_row_map_leaves_its_class_out():
    """An empty row is the training dummy's, so a Risen that came back by its row would come back as the dummy."""
    restore = braced(code(GAME_MODE), "ACataclysmDungeonGameMode::ClassToRestore(")
    assert "RaisedGraveRisen" in restore and "ACataclysmGraveRisenCharacter::StaticClass()" in restore
    assert "IsChildOf(ACataclysmGraveRisenCharacter::StaticClass())" in code(SAVE_APPLY)
