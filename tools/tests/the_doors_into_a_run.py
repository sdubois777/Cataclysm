"""The two functions that begin a run, and where their work has lived since 2026-12-05.

The run after a win and the run after a loss keep the Cataclysms the run before them faced (`docs/DECISIONS.md`,
2026-12-05, "A win pays for the boss the run faced, and the next run keeps the Cataclysms the last one faced"). So each
function that begins a run gained a form that takes that list, and the work moved into the new form:

  UCataclysmEmpireRun::BeginForCharacter              forwards, with no list, to  BeginForCharacterFacing
  UCataclysmGameInstance::BeginACharactersEmpireRun   forwards, with no list, to  BeginACharactersEmpireRunFacing

A check that guards what beginning a run does reads the `Facing` body through `empire_run_begin` or
`game_instance_begin`. Each first asserts three things, so the guarantee read there still covers every way in:

- the public function's body is that one forwarding call and nothing else, so it cannot do work of its own around it;
- the `Facing` form is called from nowhere but the places listed in `FACING_CALLS`, so no new way into a run goes
  round the checks;
- the run after a win and the run after a loss each call `BeginACharactersEmpireRunFacing` exactly once.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source"
EMPIRE_RUN = SOURCE / "CataclysmEmpire" / "Empire" / "CataclysmEmpireRun.cpp"
GAME_INSTANCE = SOURCE / "Cataclysm" / "Player" / "CataclysmGameInstance.cpp"

EMPIRE_RUN_PUBLIC = "void UCataclysmEmpireRun::BeginForCharacter("
EMPIRE_RUN_FACING = "void UCataclysmEmpireRun::BeginForCharacterFacing("
EMPIRE_RUN_FORWARD = ("BeginForCharacterFacing(InSeed, InCataclysmOrderSeed, TArray<ECataclysmType>(), Mode, "
                      "LethalityRung, InDifficultyTier);")

GAME_INSTANCE_PUBLIC = "UCataclysmEmpireRun* UCataclysmGameInstance::BeginACharactersEmpireRun("
GAME_INSTANCE_FACING = "UCataclysmEmpireRun* UCataclysmGameInstance::BeginACharactersEmpireRunFacing("
GAME_INSTANCE_FORWARD = ("return BeginACharactersEmpireRunFacing(Seed, CataclysmOrderSeed, Mode, LethalityRung, "
                         "DifficultyTier, TArray<ECataclysmType>());")

WIN = "UCataclysmEmpireRun* UCataclysmGameInstance::BeginTheRunAfterAWin("
LOSS = "UCataclysmEmpireRun* UCataclysmGameInstance::BeginTheRunAfterALoss("

# Every place outside the tests that names a `Facing` form followed by "(", comments removed: its declaration, its
# definition, and each call. A new entry is a new way into a run; whoever adds it reads the checks that use this module.
FACING_CALLS = {
    "BeginForCharacterFacing(": {
        "game/Source/CataclysmEmpire/Empire/CataclysmEmpireRun.h": 1,  # the declaration
        "game/Source/CataclysmEmpire/Empire/CataclysmEmpireRun.cpp": 2,  # the forward and the definition
        "game/Source/Cataclysm/Player/CataclysmGameInstance.cpp": 1,  # BeginACharactersEmpireRunFacing
    },
    "BeginACharactersEmpireRunFacing(": {
        "game/Source/Cataclysm/Player/CataclysmGameInstance.h": 1,  # the declaration
        # the forward, the definition, a practice fight's run (`BeginAPracticeRun`), the run after a win, the run after
        # a loss, and `BeginEmpireRunFacing`, which only the console line `Cataclysm.OpenDungeon` calls: it does nothing
        # but read the replaced run's escalation and lethality and pass its list on, so every check on the Facing body
        # covers it.
        "game/Source/Cataclysm/Player/CataclysmGameInstance.cpp": 6,
    },
}


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed, so a comment naming a call cannot pass for the call."""
    text = path.read_text(encoding="utf-8").replace("\r\n", "\n")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def flat(text: str) -> str:
    return " ".join(text.split())


def braced_body(text: str, signature: str, where: str) -> str:
    """The braces of the one function whose definition opens with `signature`, as written (comments already gone)."""
    assert text.count(signature) == 1, f"{where} holds {signature!r} {text.count(signature)} times, not once"
    opening = text.index("{", text.index(signature))
    depth = 0
    for index in range(opening, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[opening:index + 1]
    raise AssertionError(f"{signature!r} in {where} is not closed")


def facing_calls_found() -> dict[str, dict[str, int]]:
    found: dict[str, dict[str, int]] = {name: {} for name in FACING_CALLS}
    for path in sorted([*SOURCE.rglob("*.cpp"), *SOURCE.rglob("*.h")]):
        if "/Tests/" in path.as_posix():
            continue
        text = code(path)
        for name in FACING_CALLS:
            count = len(re.findall(r"\b" + re.escape(name), text))
            if count:
                found[name][path.relative_to(REPO_ROOT).as_posix()] = count
    return found


def assert_the_doors_are_as_listed() -> None:
    found = facing_calls_found()
    assert found == FACING_CALLS, (
        f"The Facing forms are named in different places from those listed in {pathlib.Path(__file__).name}: found "
        f"{found}. A new caller is a new way into a run, which the checks reading the Facing bodies may not cover")
    instance = code(GAME_INSTANCE)
    for signature in (WIN, LOSS):
        body = braced_body(instance, signature, GAME_INSTANCE.name)
        assert body.count("BeginACharactersEmpireRunFacing(") == 1, (
            f"{signature.split('::')[1]} does not begin the next run through BeginACharactersEmpireRunFacing once")


def assert_forwards_only(path: pathlib.Path, public: str, forward: str) -> None:
    body = braced_body(code(path), public, path.name)
    assert flat(body) == "{ " + forward + " }", (
        f"{public.split('::')[1]} is no longer only `{forward}`. The checks that guard beginning a run read the Facing "
        f"body, so work done in {public.split('::')[1]} itself is unchecked")


def empire_run_begin() -> str:
    """`UCataclysmEmpireRun::BeginForCharacterFacing`'s body, comments removed, once the doors are checked."""
    assert_the_doors_are_as_listed()
    assert_forwards_only(EMPIRE_RUN, EMPIRE_RUN_PUBLIC, EMPIRE_RUN_FORWARD)
    return braced_body(code(EMPIRE_RUN), EMPIRE_RUN_FACING, EMPIRE_RUN.name)


def game_instance_begin() -> str:
    """`UCataclysmGameInstance::BeginACharactersEmpireRunFacing`'s body, comments removed, once the doors are checked."""
    assert_the_doors_are_as_listed()
    assert_forwards_only(GAME_INSTANCE, GAME_INSTANCE_PUBLIC, GAME_INSTANCE_FORWARD)
    return braced_body(code(GAME_INSTANCE), GAME_INSTANCE_FACING, GAME_INSTANCE.name)
