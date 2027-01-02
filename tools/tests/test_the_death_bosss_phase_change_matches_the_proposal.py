"""The Death boss's phase change, The Grave, is the proposal's row 8. Its slice of the Death boss.

WHY THIS EXISTS. `docs/Proposal_Death_Cataclysm_Boss.md`, row 8 of the attack table: "At 70% it rises to its full
height, and at 35% it roars, for 2.9 s, taking 90% less. At 70% two headstones become active at once, and at 35% three ... A soul ember flies
from it to each of those headstones during the channel, and each grave is marked; the graves open as the channel ends",
on `Rises` and `Up_Roars` since 2027-01-01. The coordinating session accepted the plan on 2026-12-10: the channel is the Death boss's own
length and every other creature keeps 2 s; each clip plays at its made speed, so it must fit inside the channel; the 90%
is every phase change's and is not restated; and the marked graves open on the frame the channel ends.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests never run on a pull
request. Reading the source as text does.

WHAT IS NOT: that the graves are marked and open, and that the embers fly, in a world. The automation tests
`Cataclysm.BossFloor.TheDeathBosssPhaseChange...` check that.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
ENEMY_H = SOURCE / "Character" / "CataclysmEnemyCharacter.h"
ENEMY_CPP = SOURCE / "Character" / "CataclysmEnemyCharacter.cpp"
GRAVE_H = SOURCE / "Character" / "CataclysmGraveGatekeeperCharacter.h"
GRAVE_CPP = SOURCE / "Character" / "CataclysmGraveGatekeeperCharacter.cpp"
MODE_CPP = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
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


def constant(text: str, name: str) -> float:
    match = re.search(rf"static constexpr (?:float|int32) {name} = (-?[0-9.]+)f?;", text)
    assert match, f"no longer states {name}"
    return float(match.group(1))


def attack(name: str) -> float:
    """A constant of `FCataclysmDeathBossAttacks`' own body."""
    return constant(braced(code(RULE_H), "struct CATACLYSM_API FCataclysmDeathBossAttacks"), name)


def test_the_proposal_still_says_what_the_code_was_built_from():
    text = PROPOSAL.read_text(encoding="utf-8")
    for said in ("At 70% it rises to its full height, and at 35% it roars, for 2.9 s, taking 90% less",
                 "At 70% two headstones become active at once, and at 35% three",
                 "A soul ember flies from it to each of those headstones during the channel, and each grave is marked; "
                 "the graves open as the channel ends",
                 "| Rises 2.0; Up_Roars 2.9 |", "| The Grave, for each 2.9 s channel | 0.1 |"):
        assert said in text, f"the proposal no longer says {said!r}; the code was built from it"


def move(name: str, clip: str) -> tuple[float, float]:
    """A movement's length and its blow, from the table of the boss's movements."""
    table = code(SOURCE / "Character" / "CataclysmAbominationMoves.h")
    match = re.search(rf'FMove {name}\{{TEXT\("{clip}"\), ([0-9.]+)f, ([0-9.]+)f', table)
    assert match, f"no longer has {clip}"
    return float(match.group(1)), float(match.group(2))


def test_the_channel_is_the_proposals_and_its_two_movements_fit_inside_it():
    assert attack("GraveChannelSeconds") == 2.9
    # A clip is never slowed down, so at its made speed each must end inside the channel.
    assert move("Rises", "Rises") == (2.0, 0.0)
    assert move("UpRoars", "Up_Roars") == (2.9, 0.0)
    assert "static_assert(FCataclysmAbominationMoves::Rises.Seconds <= GraveChannelSeconds" in code(RULE_H)


def test_only_the_death_boss_channels_longer_and_the_tenth_is_every_phase_changes():
    enemy = code(ENEMY_H)
    assert constant(enemy, "PhaseChangeSeconds") == 2.0
    assert constant(enemy, "PhaseChangeDamageTakenShare") == 0.1
    assert re.search(r"virtual float PhaseChangeLengthSeconds\(\) const \{ return PhaseChangeSeconds; \}", enemy)
    begin = braced(code(ENEMY_CPP), "void ACataclysmEnemyCharacter::BeginPhaseChange(")
    assert "PhaseChangeLengthSeconds()" in begin and "+ PhaseChangeSeconds" not in begin
    assert re.search(r"PhaseChangeLengthSeconds\(\) const override \{ return FCataclysmDeathBossAttacks::"
                     r"GraveChannelSeconds; \}", code(GRAVE_H))
    # The Death boss does not restate the tenth: no override of the share names a number of its own.
    share = braced(code(GRAVE_CPP), "float ACataclysmGraveGatekeeperCharacter::DamageTakenShareFromItsOwnMechanics()")
    assert "Super::DamageTakenShareFromItsOwnMechanics()" in share


def test_a_rise_or_a_roar_never_breaks_an_attack_off():
    """What falls due during an attack is done right after it. `Cataclysm.Abomination.AtHalfItsHealth...` checks it."""
    body = code(SOURCE / "Character" / "CataclysmAbominationBody.cpp")
    clip = braced(body, "void ACataclysmAbominationBodyCharacter::PlayPhaseChangeClip(")
    assert "StepItsPosture();" in clip, "the phase change and the step after an attack must go the same way"


def test_the_marked_graves_open_on_the_frame_the_channel_ends_not_on_the_beat():
    mode = code(MODE_CPP)
    tick = braced(mode, "void ACataclysmDungeonGameMode::Tick(")
    called = tick.find("OpenTheMarkedGravesIfTheChannelEnded();")
    gate = tick.find("SinceWaveCheckSeconds < SecondsBetweenWaveChecks")
    assert called != -1 and gate != -1 and called < gate, "it must run every frame, before the beat's gate"
