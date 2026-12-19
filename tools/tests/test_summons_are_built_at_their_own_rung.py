"""A creature summoned during a fight is built from its own rung's score, and one raised in place is
rebuilt at its new rung's.

The owner, 2026-12-17: "Raise them at their own rarities strength". Until then Royal
Guard, Demon Prince and Epidemic's Plague Lord called `SpawnPlacedCreature` without a
rung, so the creature was built at its kind's own setting -- a fresh rarity roll, usually
Common -- from that rung's score, and only afterwards raised to its summon rung with
`SetRarityStep`. It carried a lower rung's figures times its own rung's ratio.

Each of the three now passes its summon rung as `SpawnPlacedCreature`'s third argument,
which `ApplyDesignedStats` sets before it builds the figures. These checks read the
three functions in `CataclysmDungeonGameMode.cpp`. The Unreal tests in
`CataclysmDungeonModifierEffectsTests.cpp` (`...IsBuiltFromItsOwnRungsScore`,
`...HalvedOnce`) measure the built figures; this file catches a call that goes back to
the old shape without a build.

The owner, the same day, answered "yes" to building creatures raised in place at their
new rarity's strength. Six rules raise a creature they did not just spawn, and each called
`SetRarityStep` alone, which left the creature on its old rung's figures times its new
rung's ratio. Each now calls `RaiseAtItsNewRungsStrength`. The three that can raise a
creature during a fight -- Volatile Evolution, Blood-Forged Champions and the Plaguebearer,
which a wave that finishes arriving chooses -- call `RaiseKeepingWhatTheFloorSet`, which
calls it and keeps each pool's share, not its amount (`DungeonGameModePoolSharesOf` and
`DungeonGameModePutPoolSharesBack`), as the owner ruled. Until 2026-12-19 the Plaguebearer
did not, and two copies of those steps sat in the other two.
"""

from __future__ import annotations

import re
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
GAME_MODE = REPO / "game/Source/Cataclysm/Dungeon/CataclysmDungeonGameMode.cpp"

#: Each summon's function, and the rung its spawn must pass.
SUMMONS = {
    "StepRoyalGuard": "Rung",
    "NoteDeathForDemonPrince": "Effects::DemonPrinceRung",
    "EpidemicEndTheChain": "Effects::EpidemicPlagueLordRung",
}


def _code_of(function: str) -> str:
    """The body of `ACataclysmDungeonGameMode::<function>`, comments removed.

    The body ends at the first line that is a closing brace in column 0. Block comments
    go first, because an inline `/*FixedRung=*/` sits inside a call; then line comments.
    """
    text = GAME_MODE.read_text(encoding="utf-8")
    start = re.search(rf"^\S[^\n]*\bACataclysmDungeonGameMode::{function}\(", text, re.MULTILINE)
    assert start, f"{function} is not defined in {GAME_MODE.name}; the summon moved and this list must follow it"
    end = text.find("\n}\n", start.end())
    assert end > 0, f"the end of {function} was not found"
    body = re.sub(r"/\*.*?\*/", "", text[start.start():end], flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", body)


def _spawn_calls(code: str) -> list[str]:
    """Every `SpawnPlacedCreature(...)` call in `code`, arguments whole, whitespace joined."""
    calls = []
    for found in re.finditer(r"\bSpawnPlacedCreature\(", code):
        depth, index = 1, found.end()
        while depth and index < len(code):
            depth += {"(": 1, ")": -1}.get(code[index], 0)
            index += 1
        calls.append(" ".join(code[found.end():index - 1].split()))
    return calls


@pytest.mark.parametrize("function", sorted(SUMMONS))
def test_a_summons_spawn_passes_its_own_rung(function):
    calls = _spawn_calls(_code_of(function))
    assert len(calls) == 1, (
        f"{function} makes {len(calls)} SpawnPlacedCreature calls, and this check was written for one. "
        f"Read them and say which rung each must pass: {calls}")
    arguments = [part.strip() for part in calls[0].split(",")]
    assert len(arguments) == 3 and arguments[2] == SUMMONS[function], (
        f"{function} spawns its summon with ({calls[0]}). Its third argument must be "
        f"{SUMMONS[function]}, the summon's rung, so the creature is built from that rung's score: the owner, "
        "2026-12-17, \"Raise them at their own rarities strength\". Without it the creature is built at a fresh "
        "roll's rung, usually Common.")


@pytest.mark.parametrize("function", sorted(SUMMONS))
def test_a_summon_is_not_raised_after_it_is_built(function):
    code = _code_of(function)
    assert not re.search(r"->\s*SetRarityStep\s*\(", code), (
        f"{function} sets a rung with SetRarityStep. A summon's rung is passed to SpawnPlacedCreature so it is "
        "built at that rung; raising it afterwards multiplies another rung's figures by this rung's ratio, which "
        "is what the owner's ruling of 2026-12-17 removed.")


#: Each rule that raises a creature already standing, by the function that does it.
RAISED_IN_PLACE = (
    "RaiseForTheDarkFloor",
    "ChooseThePlaguebearer",
    "ChooseTheSoulChainBearers",
    "ChooseTheSealBearers",
    "StepVolatileEvolution",
    "NoteDeathForBloodForgedChampions",
)

#: The three of them that can raise a creature during a fight, which keep each pool's share.
RAISED_DURING_A_FIGHT = ("StepVolatileEvolution", "NoteDeathForBloodForgedChampions", "ChooseThePlaguebearer")

#: The one function those three raise through.
KEEPING = "RaiseKeepingWhatTheFloorSet"


@pytest.mark.parametrize("function", RAISED_IN_PLACE)
def test_a_creature_raised_in_place_is_raised_at_its_new_rungs_strength(function):
    code = _code_of(function)
    assert re.search(r"\b(RaiseAtItsNewRungsStrength|RaiseKeepingWhatTheFloorSet)\s*\(", code), (
        f"{function} raises a creature already standing and calls neither RaiseAtItsNewRungsStrength nor "
        f"{KEEPING}, which calls it. The owner, 2026-12-17, ruled a creature raised in place is rebuilt at its new "
        "rung's strength; SetRarityStep alone leaves it on its old rung's figures.")
    assert not re.search(r"->\s*SetRarityStep\s*\(", code), (
        f"{function} sets a rung with SetRarityStep, which leaves the creature on its old rung's figures. "
        "Call RaiseAtItsNewRungsStrength instead.")


@pytest.mark.parametrize("function", RAISED_DURING_A_FIGHT)
def test_a_creature_raised_during_a_fight_keeps_each_pools_share(function):
    code = _code_of(function)
    assert re.search(rf"\b{KEEPING}\s*\(", code), (
        f"{function} can raise a creature during a fight and does not call {KEEPING}, which keeps each pool's "
        "share. The owner, 2026-12-17: a creature at 40% health stays at 40% when its maximum changes.")
    assert not re.search(r"\bRaiseAtItsNewRungsStrength\s*\(", code), (
        f"{function} also calls RaiseAtItsNewRungsStrength itself, which refills both pools outside {KEEPING}.")


def test_the_raise_that_keeps_what_the_floor_set_does_each_step_in_order():
    """`RaiseKeepingWhatTheFloorSet` reads the shares, raises, draws, puts the floor rules' health shares back, puts the
    pool shares back, then the figures the raise wrote over. Each in that order, because each later step reads what the
    one before it wrote."""
    code = _code_of(KEEPING)
    steps = ["DungeonGameModePoolSharesOf(", "RaiseAtItsNewRungsStrength(", "DrawModifiersForRarity(",
             "PutTheHealthSharesBack(", "DungeonGameModePutPoolSharesBack(", "ApplyVengefulWraithFigures(",
             "ApplyNothingIsForgottenFigures(", "ApplySoulHarvestFigures("]
    found = [code.find(step) for step in steps]
    assert all(at >= 0 for at in found), (
        f"{KEEPING} is missing a step: " + ", ".join(s for s, at in zip(steps, found, strict=True) if at < 0))
    assert found == sorted(found), (
        f"{KEEPING} does its steps out of order: " + ", ".join(f"{s} at {at}" for s, at in zip(steps, found, strict=True)))


#: The three raised at a floor's start that drew no modifiers until the owner's "yes" of 2026-12-17.
BEARERS = ("ChooseThePlaguebearer", "ChooseTheSoulChainBearers", "ChooseTheSealBearers")


@pytest.mark.parametrize("function", BEARERS)
def test_a_raised_bearer_draws_its_new_rungs_modifiers(function):
    code = _code_of(function)
    kept = re.search(rf"\b{KEEPING}\s*\(([^;]*)\)\s*;", code)
    if kept:
        # THROUGH THE RAISE THAT KEEPS WHAT THE FLOOR SET, which draws after it raises (checked above), from the seed
        # it is given: the floor's, for a bearer.
        assert "ABearersModifierSeed(" in kept.group(1), (
            f"{function} raises its bearer through {KEEPING} without ABearersModifierSeed, so it draws from the clock "
            f"and not the floor's seed: {kept.group(0)}")
        return
    raised = code.find("RaiseAtItsNewRungsStrength(")
    drawn = code.find("DrawABearersNewModifiers(")
    assert drawn >= 0, (
        f"{function} raises a bearer and does not call DrawABearersNewModifiers. The owner, 2026-12-17, ruled that "
        "a raised bearer draws its new rung's modifiers, from the floor's seed.")
    assert raised < drawn, (
        f"{function} must draw after the raise, because the draw fills the shortfall of the rung the creature stands "
        f"on: raised at {raised}, drawn at {drawn}.")
    assert not re.search(r"DrawABearersNewModifiers\(\s*nullptr", code), (
        f"{function} passes nullptr to DrawABearersNewModifiers, which draws nothing.")
