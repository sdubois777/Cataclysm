"""Every place in the game's code that moves an enemy says so to the character who moved it, or is listed here with why not.

WHY THIS EXISTS. The Singularity's tree (2026-12-21) pays for each enemy its holder moves: Fervour, health, a shorter
cooldown, speed and damage for four seconds. `docs/Cataclysm_GDD_v2.md` section IV states what a move is, in the paragraph
that begins "Move an enemy": a pull, a push or a knockdown, a steady pull included, and not a launch, a change of places or
a carry. The code notes one by `UCataclysmSkillEffects::NoteEnemyMoved`. A new way of moving an enemy that forgets the call
would pay nothing, and a player could learn that only by testing.

WHAT IS ASSERTED. Read from the C++ with comments removed, because continuous integration compiles no C++: every function
that displaces somebody (it calls the shared `CataclysmDisplace`, or tells a creature it was displaced with
`NoteDisplaced`) either notes the move or stands in `NOT_A_MOVE` with its reason, and nothing stands there that does not
displace. A pull that leaves an enemy standing because it is near enough already notes that one as well. And from the
generator: the event `enemy_moved` is derived from its clock, how many enemies a second a row may state, on which action,
and that a row acting on the event under its own clock is refused. `Cataclysm.SingularityTree.` checks the behaviour in the
engine.
"""

from __future__ import annotations

import pathlib
import re
import sys

import openpyxl
import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tools" / "tests"))

import generate_datatables as gen  # noqa: E402
from test_generate_datatables import workbook_with  # noqa: E402

GAME = ROOT / "game" / "Source" / "Cataclysm"

#: The functions that displace somebody and are no move of an enemy, by the design document's paragraph.
NOT_A_MOVE = {
    "UCataclysmSkillEffects::ApplyLaunch": "a launch throws its target straight up and leaves it where it stood",
    "ACataclysmTerrain::SetBesideTheWall": "whom Upthrust threw straight up comes down beside its wall and not inside it; part of that launch",
    "UCataclysmMovementSkill::CarryEnemiesTo": "Grave Return carries the enemies near its user along with it",
    "UCataclysmMovementSkill::PutTheCarriedBack": "it undoes that carrying before it is done again to where a wall stopped the user",
    "UCataclysmMovementSkill::ActivateAbility": "Pale Stride, Vesselstep and Trade Places change places with an enemy",
    "UCataclysmMovementSkill::TradeBack": "Trade Places changes places with the same enemy again; no move that counts, ruled 2026-12-23",
    "UCataclysmMovementSkill::ChangeTheTwoPlaces": (
        "Fold Space puts those near its two places each where the others stood, as one that changes places does"),
    "UCataclysmSkillTemplate::ApplyForcedMovementTo": (
        "it only puts whom a charge carried beside a body it ended inside of; the pull that carried it has noted the move"),
}

#: What moves an enemy and is no displacement by the shared rule, so the search below cannot find it.
MOVES_WITHOUT_DISPLACING = {"UCataclysmSkillEffects::ApplyKnockdown"}

#: The pulls that stop short of an enemy near enough already, each with the test it skips that enemy by.
LEAVES_ONE_ALREADY_THERE = {
    "UCataclysmSkillEffects::ApplyPullFrom": "Toward.IsNearlyZero()",
    "UCataclysmMovementSkill::PullNearbyToWhereItArrived": "GapCm <= PullStandsAtCm",
    "ACataclysmMinion::PullEnemiesToThisSkillTrap": "Gap <= SkillTrapPullsToCm + ReachAllowanceCm",
    # AN ENEMY'S OWN PULL, which is the player's when the Wraith follows one who holds the Ritualist's Conduit.
    "ACataclysmWraithCharacter::UseEnemyAbility": "Gap > SoulGrabLeavesAtCm",
    # THE RAVAGER'S OVERREACH, whose gap is measured before the test.
    "UCataclysmSkillTemplate::LayTheLandedBlowsHolds": "TooFarCm > 1.0f",
}

#: What notes a move: the call itself, and the two helpers that make it, one for a pull or a push that has ended and one for
#: a step of a steady one. `test_the_two_helpers_note_the_move_themselves` holds them to it.
NOTES_A_MOVE = re.compile(r"\b(?:NoteEnemyMoved|CataclysmSkillEffectsEndAMove|NoteSteadyMove)\(")

#: A member function's definition, which this project writes from the first column.
DEFINITION = re.compile(r"^(?!\s)(?:[\w:<>,]+[*&]?\s+)+[*&]?(\w+::~?\w+)\(", re.M)


def code_only(text: str) -> str:
    """The source with comments blanked, each newline kept, so a name in prose is not read as code."""
    text = re.sub(r"/\*.*?\*/", lambda found: "\n" * found.group().count("\n"), text, flags=re.S)
    return re.sub(r"//[^\n]*", " ", text)


def functions() -> dict[str, str]:
    """Each member function the game defines outside its tests, with its body. One written twice holds both."""
    found: dict[str, str] = {}
    for path in sorted(GAME.rglob("*.cpp")):
        if "Tests" in path.parts:
            continue
        code = code_only(path.read_text(encoding="utf-8-sig"))
        starts = [(match.start(), match.group(1)) for match in DEFINITION.finditer(code)]
        for index, (start, name) in enumerate(starts):
            end = starts[index + 1][0] if index + 1 < len(starts) else len(code)
            closes = code.find("\n}\n", start, end)
            found[name] = found.get(name, "") + code[start:closes if closes >= 0 else end]
    return found


@pytest.fixture(scope="module")
def bodies() -> dict[str, str]:
    return functions()


def displacing(bodies: dict[str, str]) -> set[str]:
    return {name for name, body in bodies.items()
            if re.search(r"\bCataclysmDisplace\(|->NoteDisplaced\(\)", body)}


def test_the_reader_finds_the_functions_it_is_about(bodies):
    """THE CONTROL: a pattern that matched nothing would let everything below pass."""
    found = displacing(bodies)
    assert {"UCataclysmSkillEffects::ApplyKnockbackFrom", "UCataclysmSkillEffects::ApplyPushAside",
            "UCataclysmSkillEffects::ApplyPullFrom", "ACataclysmGroundZone::PullStep",
            "ACataclysmTether::Check"} <= found, sorted(found)
    assert MOVES_WITHOUT_DISPLACING <= set(bodies)


def test_every_function_that_displaces_somebody_notes_the_move_or_is_listed(bodies):
    silent = {name for name in displacing(bodies) | MOVES_WITHOUT_DISPLACING
              if not NOTES_A_MOVE.search(bodies[name])}
    assert silent == set(NOT_A_MOVE), (
        f"these move an enemy and do not say so: {sorted(silent - set(NOT_A_MOVE))}; these are listed as no move and "
        f"either note one or displace nobody now: {sorted(set(NOT_A_MOVE) - silent)}. A pull, a push or a knockdown "
        "calls UCataclysmSkillEffects::NoteEnemyMoved; anything else goes into NOT_A_MOVE with its reason")


def test_the_two_helpers_note_the_move_themselves(bodies):
    assert "NoteEnemyMoved(" in bodies["UCataclysmSkillEffects::NoteSteadyMove"]
    # THE OTHER IS A FREE FUNCTION IN AN UNNAMED NAMESPACE, which the reader above does not list, so it is read here.
    code = code_only((GAME / "AbilitySystem" / "CataclysmSkillEffects.cpp").read_text(encoding="utf-8-sig"))
    body = code[code.index("void CataclysmSkillEffectsEndAMove("):]
    assert "UCataclysmSkillEffects::NoteEnemyMoved(Instigator, Target)" in body[:body.index("\n\t}\n")]


def test_a_pull_that_leaves_an_enemy_near_enough_notes_it(bodies):
    for name, skipped_by in LEAVES_ONE_ALREADY_THERE.items():
        body = bodies[name]
        at = body.find(skipped_by)
        assert at >= 0, f"{name} no longer reads {skipped_by!r}; read this check again"
        # UP TO WHERE THE ENEMY IS LEFT, the first way out after the test, or the end of a function that has none.
        leaves = re.compile(r"\b(?:continue|return\b[^;]*);").search(body, at)
        assert "NoteEnemyAlreadyThere(" in body[at:leaves.start() if leaves else len(body)], (
            f"{name} leaves an enemy standing without counting it as moved, though a pull counts one a step further off")


def test_no_other_pull_measures_the_gap_and_skips(bodies):
    """A caller that shortens a pull to a gap less a constant, or to how much too far off the enemy stands, is one that may
    skip somebody. Each is named above."""
    callers = {name for name, body in bodies.items()
               if re.search(r"\b(?:ApplyPull(?:From)?|PullAndShowIt)\([^;]*\b(?:\w*Gap\w*\s*-|TooFar\w*\s*[,)])", body)}
    assert callers == set(LEAVES_ONE_ALREADY_THERE) - {"UCataclysmSkillEffects::ApplyPullFrom"}, sorted(callers)


def test_the_event_comes_from_its_clock_and_carries_no_amount():
    assert gen.ENEMY_MOVED_CLOCK in gen.CONDITIONS
    assert gen.ENEMY_MOVED_CLOCK == f"seconds_after_{gen.ENEMY_MOVED_EVENT}"
    assert gen.ENEMY_MOVED_EVENT in gen.action_events()
    assert gen.ENEMY_MOVED_EVENT not in gen.ACTION_ONLY_EVENTS
    assert gen.ENEMY_MOVED_EVENT not in gen.EVENTS_WITH_AN_AMOUNT


def test_the_fervour_a_move_pays_may_ask_what_the_moved_enemy_is_and_nothing_of_a_blow():
    """`UCataclysmFervour::GainOnEnemyMoved` hands over the enemy and no more, so a row asking how far away it stood, how
    staggered it is or anything of a blow would be built and pay nothing. Greater Mass' rarity is the control."""
    def refused(condition):
        return gen.refuse_a_condition_nothing_asks_for("PassiveEffects", [
            {"Name": "Made_up#1", "Stat": "fervour_per_enemy_moved", "Condition": condition, "Condition2": ""}])

    for condition in ("target_within_metres", "target_beyond_metres", "target_is_staggered", "enemies_hit_at_least",
                      "enemies_hit_at_most", "skill_health_cost_above"):
        assert len(refused(condition)) == 1, condition
    assert refused("target_rarity_at_least") == []


def moved_row(tmp_path, event_value, action="cooldown_reduce_movement", event=None):
    """A Passive Effects sheet holding one action row on `enemy_moved` with this Event Value."""
    header = ["Node", "Stat", "Value Kind", "Value Per Point", "Required Tags", "Condition", "Condition Value",
              "Scale", "Scale Step", "Option", "Reach Metres", "Min Points", "Scale Max Steps",
              *gen.PASSIVE_ACTION_COLUMNS, "Per Point From", "Max Points"]
    cells = {"Node": "A_node", "Value Per Point": 0.3, "Action": action, "Action Event": event or gen.ENEMY_MOVED_EVENT,
             "Fraction Of": "maximum" if action == "health" else None, "Event Value": event_value}
    row = [cells.get(name) for name in header]
    return openpyxl.load_workbook(workbook_with(tmp_path / "moved.xlsx", {"Passive Effects": [header, row]}))


def test_a_cooldown_reduction_may_state_how_many_enemies_a_second(tmp_path):
    for value in (None, 1, 5, gen.MAX_ENEMIES_MOVED_A_SECOND):
        out = gen.passive_effects(moved_row(tmp_path, value))
        assert [(row["ActionEvent"], row["EventValue"]) for row in out] == [("enemy_moved", float(value or 0))]


def test_a_number_that_is_no_count_or_past_its_bound_is_refused(tmp_path):
    for value in (2.5, -1, gen.MAX_ENEMIES_MOVED_A_SECOND + 1):
        with pytest.raises(gen.DataError, match="enemies a second"):
            gen.passive_effects(moved_row(tmp_path, value))


def test_an_action_that_counts_no_enemies_may_not_state_one(tmp_path):
    """`UCataclysmAbilitySystemComponent::ActOnEvent` counts the enemies where it shortens a cooldown and nowhere else."""
    with pytest.raises(gen.DataError, match="states an Event Value on the event 'enemy_moved'"):
        gen.passive_effects(moved_row(tmp_path, 5, action="health"))
    # THE CONTROL: without the number the same row is good.
    assert len(gen.passive_effects(moved_row(tmp_path, None, action="health"))) == 1


def test_an_action_on_a_move_under_its_own_clock_is_refused():
    row = {"Name": "Made_up#1", "Stat": "", "Action": "health", "ActionEvent": gen.ENEMY_MOVED_EVENT,
           "Condition": gen.ENEMY_MOVED_CLOCK, "Condition2": ""}
    problems = gen.refuse_a_kill_clock_on_a_kill_action("PassiveEffects", [row])
    assert len(problems) == 1 and "always holds" in problems[0], problems
    # THE CONTROL: the same row on another event is fine.
    assert gen.refuse_a_kill_clock_on_a_kill_action("PassiveEffects", [dict(row, ActionEvent="hit_dealt")]) == []
