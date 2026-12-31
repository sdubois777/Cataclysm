"""Every steady pull asks an immunity to crowd control and crowd control resistance, by making its step in one function.

The project owner, 2026-12-22, of the bosses' steady pulls: "Immunity stops them". Until then four of the five moved a player
immune to crowd control. The Unreal tests are the group `Cataclysm.SteadyPull.`.
"""

from __future__ import annotations

import pathlib

import pytest

from test_every_move_of_an_enemy_is_noted import functions

ROOT = pathlib.Path(__file__).resolve().parents[2]
STEP = "UCataclysmSkillEffects::MoveSteadily"

#: The step towards a centre, which every enemy's pull makes. The player's own ground calls `STEP` itself, because
#: Inversion may turn it into a push (2026-12-22).
TOWARDS = "UCataclysmSkillEffects::DrawSteadily"

#: Every function that makes a steady pull or a steady push, which is every caller of the one step.
PULLS = {
    "ACataclysmGroundZone::PullStep",
    "ACataclysmDungeonGameMode::StepSingularityWells",
    "ACataclysmGraveGatekeeperCharacter::StepTheHarvest",
    "ACataclysmGraveGatekeeperCharacter::StepTheReaping",
    "ACataclysmVoidNexusCharacter::DrawThemIn",
    # THE RAVAGER'S NEVER LETS GO, which drags a crippled enemy along (2026-12-22).
    "UCataclysmNeverLetsGo::Step",
    # THE MAW'S DRAWN BREATH, which draws enemies weak enough to be eaten (the same day).
    "UCataclysmBelly::DrawPrey",
    # THE VOID'S ROLLING MOON, which pushes every enemy in its way along (Fallen Moon's skill enchantment, 2026-12-23).
    "UCataclysmProjectileSkill::RollTheMoonOn",
    # THE ANGLER'S PULL, the drag to the middle of its marked circle (2026-12-23).
    "ACataclysmAnglerCharacter::StepItsOwnRules",
    # THE NAILER'S CHAINS, which drag whoever stays between his nails to their middle (2026-12-30).
    "ACataclysmNailerCharacter::Drag",
    # A CHASM OF THOSE IN THE DARK, which pulls a player within 8 metres of it (the owner's of 2026-12-26).
    "ACataclysmDungeonGameMode::PullTowardsTheChasms",
}


@pytest.fixture(scope="module")
def bodies() -> dict[str, str]:
    return functions()


def test_the_step_asks_the_immunity_and_then_the_resistance(bodies):
    step = bodies[STEP]
    assert step.index("RefusesToBeMoved(") < step.index("ShoveAfterCrowdControlResistance(") < step.index(
        "MoveWithoutSticking(")


def test_the_step_moves_the_body_and_does_not_turn_it(bodies):
    """A player who attacks inside a steady pull goes on facing their aim. Until 2026-12-30 the step ended the facing every frame."""
    assert "StopFacingTheAim(" not in bodies[STEP]
    assert "StopFacingTheAim(" not in bodies[TOWARDS]
    for name in PULLS:
        assert "StopFacingTheAim(" not in bodies[name], name


def test_every_steady_pull_makes_its_step_there(bodies):
    callers = {name for name, body in bodies.items()
               if "DrawSteadily(" in body or "MoveSteadily(" in body} - {STEP, TOWARDS}
    assert callers == PULLS, sorted(callers ^ PULLS)
    assert "MoveSteadily(" in bodies[TOWARDS]
    for name in PULLS | {TOWARDS}:
        assert "MoveWithoutSticking(" not in bodies[name] and "SafeMoveUpdatedComponent(" not in bodies[name], (
            f"{name} moves somebody without asking an immunity")


def test_the_design_document_says_so():
    text = (ROOT / "docs" / "Cataclysm_GDD_v2.md").read_text(encoding="utf-8")
    said = next(line for line in text.splitlines() if line.startswith("**A steady pull is not a displacement in this sense"))
    for words in ("every steady pull on the player", "Harvest", "Reaping", "Void Nexus", "wells of a Void dungeon",
                  "Immunity stops them", "crowd control resistance still slows it"):
        assert words in said, words
