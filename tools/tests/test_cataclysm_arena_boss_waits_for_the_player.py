"""A Cataclysm arena's boss waits for the player's first action, and the Death arena's Risen stand at the Herald rung.

WHY THIS EXISTS. The project owner played the Death arena on 2026-12-11: "he starts attacking as soon as you load in.
Should probably wait until the player moves. There doesn't need to be a notification or anything on screen or a pause
... just make it so he takes no action until the player does." In the same message: "The tombstones could probably use
some more health and they should spawn herald level enemies." The coordinating session ruled the wait for every
Cataclysm arena's boss, with the headstones waiting with it; a hit on the boss from anything (the player's minion,
turret or reflect included) ends it; the headstones hold 10%; the Risen take the whole Herald rung.

The chain this file checks, link by link:

1. `ACataclysmEnemyCharacter::bWaitsForThePlayersFirstAction` defaults to false, so no other creature changes.
2. `ACataclysmDungeonGameMode::NoteTheCataclysmBoss`, the one call placing and loading both make, sets it.
3. While it is set the brain stands the boss still before it chooses anything, `TakesNoHostileAction` answers true, the
   Death boss's and the Psyker's own steps return before their clocks, and the headstones are not stepped.
4. It ends on a move of 50 cm (stepped every frame), on a skill or attack the player uses (not an aura), or on a hit.
   Every other living creature on the floor that is not a player's follower waits with the boss, set every frame
   while it waits, and the wake clears it on every creature: nothing attacks before the player acts.
5. A Risen is raised at `FCataclysmGraveRisen::Rung`, 3, which is Herald in `game/Data/EnemyRarities.csv`.

WHY IT IS CHECKED FROM PYTHON AS WELL. Continuous integration compiles no C++, so the five `Cataclysm.BossFloor.` tests
that prove the wait, and the one that proves the Herald Risen, never run on a pull request. Reading the source as
text does. WHAT IS NOT CHECKED HERE: whether the boss really stands still, which only running it shows.
"""

from __future__ import annotations

import csv
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
ENEMY_HEADER = SOURCE / "Character" / "CataclysmEnemyCharacter.h"
CONTROLLER = SOURCE / "Character" / "CataclysmEnemyController.cpp"
GRAVE = SOURCE / "Character" / "CataclysmGraveGatekeeperCharacter.cpp"
PSYKER = SOURCE / "Character" / "CataclysmPsykerCharacter.cpp"
GAME_MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
GAME_MODE_H = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.h"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
RARITIES = REPO_ROOT / "game" / "Data" / "EnemyRarities.csv"

FLAG = "bWaitsForThePlayersFirstAction"


def without_comments(text: str) -> str:
    """`text` with every line comment and every block comment removed, so prose naming a call does not pass for it."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return "\n".join(re.sub(r"//.*$", "", line) for line in text.splitlines())


def code(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    return without_comments(path.read_text(encoding="utf-8"))


def body_of(path: pathlib.Path, signature: str) -> str:
    """The body of the function whose definition is `signature(`, comments removed."""
    return body_after(path, f"{signature}(")


def body_after(path: pathlib.Path, marker: str) -> str:
    """The braces-matched block that follows the first `marker`, comments removed."""
    text = code(path)
    opening = text.find(marker)
    assert opening != -1, f"{path.name} no longer has {marker!r}; if it was renamed, rename it here"
    brace = text.find("{", opening)
    depth = 0
    for index in range(brace, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[brace:index + 1]
    raise AssertionError("an unbalanced brace: the source could not be read as blocks")


def test_the_flag_defaults_to_false_so_every_other_creature_is_unchanged() -> None:
    assert re.search(rf"\bbool {FLAG} = false;", code(ENEMY_HEADER)), (
        f"{FLAG} no longer defaults to false; every creature would wait for the player"
    )


def test_noting_the_cataclysm_boss_sets_it_and_takes_no_hostile_action_reads_it() -> None:
    noted = body_of(GAME_MODE, "void ACataclysmDungeonGameMode::NoteTheCataclysmBoss")
    assert f"Boss->{FLAG} = true;" in noted, (
        "NoteTheCataclysmBoss no longer makes the boss wait; it is the one call placing and loading both make"
    )
    passive = body_after(ENEMY_HEADER, "virtual bool TakesNoHostileAction() const override")
    assert FLAG in passive, "TakesNoHostileAction no longer answers true for a waiting boss, so its rows would run"


def test_the_brain_stands_a_waiting_boss_still_before_it_chooses_anything() -> None:
    think = body_of(CONTROLLER, "ECataclysmBrainAction ACataclysmEnemyController::Think")
    waiting = think.find(f"->{FLAG}")
    guide = think.find("bGuidesThePlayerForTheFloorRule")
    stun = think.find("CannotAct(Driven)")
    assert waiting != -1, "Think no longer reads the wait"
    assert stun < waiting < guide, (
        "Think must ask the wait after a stun and before everything else (the guide's walk is the first other branch); "
        f"found the stun at {stun}, the wait at {waiting}, the guide at {guide}"
    )
    branch = think[waiting:guide]
    assert "StopMovement();" in branch and "ECataclysmBrainAction::Idle" in branch, (
        "the wait's branch no longer stops the boss and answers Idle"
    )


@pytest.mark.parametrize(
    ("path", "signature", "first_clock"),
    [
        (GRAVE, "void ACataclysmGraveGatekeeperCharacter::Tick", "NextHarvestAt < 0.0f"),
        (PSYKER, "void ACataclysmPsykerCharacter::Tick", "if (!bHasFightCentre)"),
    ],
)
def test_the_bosses_own_clocks_wait_with_them(path: pathlib.Path, signature: str, first_clock: str) -> None:
    tick = body_of(path, signature)
    waiting = tick.find(f"if ({FLAG})")
    clock = tick.find(first_clock)
    assert waiting != -1 and clock != -1, f"{signature} no longer reads the wait or no longer has {first_clock!r}"
    assert waiting < clock, f"{signature} must return while it waits before it starts its own clock"


def test_the_headstones_wait_with_the_boss() -> None:
    step = body_of(GAME_MODE, "void ACataclysmDungeonGameMode::StepTheHeadstones")
    held = step.find("IsTheCataclysmBossWaiting()")
    first_activation = step.find("ActivateTheHeadstone(")
    assert held != -1, "StepTheHeadstones no longer waits for the boss's wait to end"
    assert first_activation == -1 or held < first_activation, "the wait is asked after a headstone can become active"


def test_the_three_ways_the_wait_ends() -> None:
    assert re.search(r"CataclysmBossWakeDistanceCm = 50\.0f;", code(GAME_MODE_H)), "the wake distance is no longer 50 cm"
    tick = body_of(GAME_MODE, "void ACataclysmDungeonGameMode::Tick")
    before_the_beat = tick[: tick.find("SinceWaveCheckSeconds += DeltaSeconds;")]
    assert "StepTheWaitingCataclysmBoss();" in before_the_beat, "the move is no longer checked every frame"
    assert "NoteHitForTheWaitingCataclysmBoss(Notice);" in body_of(
        GAME_MODE, "void ACataclysmDungeonGameMode::OnSomethingWasHit"
    ), "a hit on the boss no longer ends the wait"
    assert "NoteSkillForTheWaitingCataclysmBoss(Notice);" in body_of(
        GAME_MODE, "void ACataclysmDungeonGameMode::OnSkillWasUsed"
    ), "a skill the player uses no longer ends the wait"
    skill = body_of(GAME_MODE, "void ACataclysmDungeonGameMode::NoteSkillForTheWaitingCataclysmBoss")
    assert "ECataclysmAbilitySlot::Aura" in skill, "an aura switching on would end the wait"


def test_every_creature_that_is_not_a_players_follower_waits_with_the_boss_and_the_wake_releases_them() -> None:
    step = body_of(GAME_MODE, "void ACataclysmDungeonGameMode::StepTheWaitingCataclysmBoss")
    loop = step.find("TActorIterator<ACataclysmEnemyCharacter>")
    first_return_for_the_player = step.find("if (!Player)")
    assert loop != -1, "the wait no longer holds the floor's other creatures"
    assert first_return_for_the_player == -1 or loop < first_return_for_the_player, (
        "the other creatures are held only when a player pawn exists; a load can step before it does"
    )
    held = step[loop:first_return_for_the_player]
    assert "!DungeonGameModeIsAPlayersFollower(Creature)" in held, "the player's own followers would be held"
    assert f"Creature->{FLAG} = true;" in held, "the loop no longer sets the wait on the creatures it walks"
    wake = body_of(GAME_MODE, "void ACataclysmDungeonGameMode::WakeTheCataclysmBoss")
    assert "TActorIterator<ACataclysmEnemyCharacter>" in wake and f"{FLAG} = false;" in wake, (
        "the wake no longer releases every creature the wait held"
    )


def test_the_harvest_and_the_reaping_kill_the_bosss_own_risen_outright() -> None:
    """A Herald Risen holds more than either blow deals; the coordinating session ruled, 2026-12-11, that both blows
    still kill the boss's own Risen in reach, through the same blow, so the Harvest reaps them as the design says."""
    source = code(GRAVE)
    helper = body_of(GRAVE, "bool StrikeToKill")
    assert "SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);" in helper, (
        "the Risen is no longer left at 1 health before the blow"
    )
    assert "UCataclysmSkillEffects::ApplyHit(Boss, Risen, DamagePercent, BlowTags);" in helper, (
        "the kill no longer goes through the blow, so it would not be an ordinary death"
    )
    assert source.count("CataclysmGraveReapsTheRisen::StrikeToKill(this, Risen,") == 2, (
        "the Harvest and the Reaping must both reap the Risen through StrikeToKill"
    )
    assert "UCataclysmSkillEffects::ApplyHit(this, Risen," not in source, (
        "a blow on the boss's own Risen bypasses StrikeToKill, so a Herald Risen would survive it"
    )


def test_a_risen_is_raised_at_the_herald_rung() -> None:
    match = re.search(r"static constexpr int32 Rung = (\d+);", code(RULE_H))
    assert match, "FCataclysmGraveRisen no longer states its rung"
    with RARITIES.open(encoding="utf-8", newline="") as handle:
        herald = [row for row in csv.DictReader(handle) if row["Name"] == "Herald"]
    assert len(herald) == 1, "game/Data/EnemyRarities.csv no longer has one Herald row"
    assert int(match.group(1)) == int(herald[0]["Step"]) == 3, (
        f"the Risen's rung is {match.group(1)} and Herald's step is {herald[0]['Step']}; the owner asked for Herald"
    )
    raise_body = body_of(GAME_MODE, "ACataclysmGraveRisenCharacter* ACataclysmDungeonGameMode::RaiseFromTheGrave")
    assert "SetRarityStep(FCataclysmGraveRisen::Rung)" in raise_body, "RaiseFromTheGrave no longer uses the Risen's rung"
