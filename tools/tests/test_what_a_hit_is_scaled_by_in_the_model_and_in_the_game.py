"""What a dungeon's hit is scaled by, in the model and in the game.

THE RULE, IN BOTH: a dungeon's hit is sized by its floors over the middle of the floor range its depth was rolled from, so
one rolled deep hurts more than one rolled shallow on the same city.

UNTIL 2027-01-01 IT WAS SIZED BY THE FLOORS IT ROLLED, without those the empire tree or a city upgrade added or took (the
owner's acceptance of 2026-10-13). Nothing moves a dungeon's floors any more, so every floor is a rolled one and neither
half keeps the two apart; what this file holds is that one formula and that no second source of floors has come back.

A LINE THAT IS A COMMENT DOES NOT COUNT, in either language.
"""

from __future__ import annotations

import inspect
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
EMPIRE = REPO_ROOT / "game" / "Source" / "CataclysmEmpire" / "Empire"
SURGE_CPP = EMPIRE / "CataclysmSurge.cpp"
SURGE_HEADER = EMPIRE / "CataclysmSurge.h"

WHEN_THE_GAME_CHANGES = (
    "The game's half of what a hit is scaled by has changed. Both halves are "
    "held to one rule: a hit is scaled by the floors a dungeon was rolled "
    "with, over the midpoint of the row the depth was rolled from, and the "
    "floors also set the walk and the timer. If the game's half was "
    "changed on purpose, say so in docs/DECISIONS.md, change the model or "
    "record the difference, and change this check with it.")


def cpp_code(path: pathlib.Path) -> str:
    """A C++ file with its comments taken out and its whitespace flattened."""
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    text = re.sub(r"//[^\n]*", " ", text)
    return " ".join(text.split())


def python_code_of(function) -> str:
    """One Python function's code: no docstring, and nothing after a `#`."""
    source = inspect.getsource(function)
    if function.__doc__:
        source = re.sub(r'""".*?"""', "", source, count=1, flags=re.DOTALL)
    return "\n".join(line.split("#", 1)[0] for line in source.splitlines())


#: Where the boss dungeon's maker begins, in the flattened code.
BOSS_MAKER = "FCataclysmDungeon UCataclysmSurgeScheduler::MakeCataclysmDungeon("


def surge_code_without_the_boss() -> str:
    """`CataclysmSurge.cpp` as code, with `MakeCataclysmDungeon` cut out.

    THE BOSS DUNGEON'S MAKER IS LEFT OUT OF THE COUNTS BELOW ON PURPOSE, since
    issue #1324 slice 6b (2026-11-02). Those counts hold `MakeDungeon` and
    `MakeFallenCityDungeon` to the rule about what a hit is scaled by, and they
    were written when nothing built a Cataclysm dungeon. The boss rolls its
    floors once, takes no city upgrade (it stands on no city) and never hits
    anything; `test_the_boss_dungeons_floors_are_its_roll_and_it_never_hits`
    below holds that separately rather than letting it move these numbers.
    """
    code = cpp_code(SURGE_CPP)
    if BOSS_MAKER not in code:
        return code
    start = code.index(BOSS_MAKER)
    end = code.index("return Dungeon; }", start) + len("return Dungeon; }")
    return code[:start] + code[end:]


# ------------------------------------------------------------------ the model

def test_the_model_divides_the_floors_by_the_rows_midpoint() -> None:
    from cataclysm_sim.engine import Simulation

    resolve = python_code_of(Simulation._resolve)
    assert resolve.count("scale = d.floors / typical") == 1, resolve
    assert "cfg.spec(d.dtype, d.city_tier).floors" in resolve, (
        "Simulation._resolve no longer takes the midpoint from the row the "
        "dungeon's depth was rolled from; the game's BiteScale reads "
        "SpecFor(Type, CityTier).")
    assert "typical = (lo + hi) / 2.0" in resolve


# ------------------------------------------------------------------- the game

def test_the_game_divides_the_rolled_floors_by_the_same_midpoint() -> None:
    code = cpp_code(SURGE_CPP)

    start = code.index("float FCataclysmDungeon::BiteScale() const")
    body = code[start:code.index("bool FCataclysmDungeon::AddsVoidStacks()")]

    assert "UCataclysmSurgeScheduler::SpecFor(Type, CityTier)" in body
    assert ("const float Typical = (Spec.LeastFloors + Spec.MostFloors) "
            "/ 2.0f;") in body
    assert "return Typical <= 0.0f ? 1.0f : Floors / Typical;" in body, (
        "FCataclysmDungeon::BiteScale no longer returns Floors / Typical. " + WHEN_THE_GAME_CHANGES)


def test_nothing_else_in_the_game_moves_a_dungeons_floors() -> None:
    """The roll and a Fallen City's depth, and no third. THE OWNER, 2027-01-01, to the plan that nothing adds or
    takes floors: "Yes, build it". A third assignment would be a new source of floors, and what it does to a hit would need saying."""
    code = surge_code_without_the_boss()

    roll = ("Dungeon.Floors = FMath::Max(1, Stream.RandRange("
            "Spec.LeastFloors, Spec.MostFloors));")
    fallen = "Dungeon.Floors = FMath::Clamp(Absorbed, Spec.LeastFloors, Spec.MostFloors);"
    assert code.count("Dungeon.Floors =") == 2 and code.count(roll) == 1 and code.count(fallen) == 1, (
        "CataclysmSurge.cpp assigns a dungeon's floors somewhere else than at its roll and a Fallen City's depth. "
        + WHEN_THE_GAME_CHANGES)
    assert "Dungeon.Floors +=" not in code and "Dungeon.Floors -=" not in code
    for gone in ("UpgradeFloors", "FloorsRolled", "UpgradedFloors(", "HalvedByTacticalEntry("):
        assert gone not in code, f"CataclysmSurge.cpp still uses {gone}. " + WHEN_THE_GAME_CHANGES

    from cataclysm_sim.engine import Simulation

    model = python_code_of(Simulation._make_dungeon)
    assert model.count("self.rng.randint(lo, hi)") == 1 and "floors_mult" not in model and "natural" not in model, model


def test_the_boss_dungeons_floors_are_its_roll_and_it_never_hits() -> None:
    """The Cataclysm boss dungeon, since issue #1324 slice 6b (2026-11-02).

    ITS FLOORS ARE SET ONCE, FROM THE ROLL, and no `UpgradeFloors` is set, so
    all of them read as rolled: it stands on no city, so no city upgrade can
    reach it. The floors it gains for the ordinary dungeons defeated are set by
    the run (`UCataclysmEmpireRun::DeepenCataclysmDungeon`), not here. None of
    it sizes a hit: it never resolves (`NeverResolveDays`).
    """
    code = cpp_code(SURGE_CPP)
    assert BOSS_MAKER in code, "MakeCataclysmDungeon is gone from CataclysmSurge.cpp"
    start = code.index(BOSS_MAKER)
    boss = code[start:code.index("return Dungeon; }", start)]

    assert boss.count("Dungeon.Floors =") == 1
    assert ("Dungeon.Floors = FMath::Max(1, Stream.RandRange("
            "Spec.LeastFloors, Spec.MostFloors));") in boss
    assert "UpgradeFloors" not in boss and "UpgradeValueFor" not in boss, (
        "MakeCataclysmDungeon reads or sets a city upgrade's floors; the boss "
        "stands on no city. " + WHEN_THE_GAME_CHANGES)
    assert "Dungeon.ResolveDays = NeverResolveDays;" in boss, (
        "MakeCataclysmDungeon gives the boss a timer that can run out, so its "
        "floors could size a hit. " + WHEN_THE_GAME_CHANGES)
