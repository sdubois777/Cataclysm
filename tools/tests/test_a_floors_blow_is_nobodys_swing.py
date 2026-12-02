"""Every blow the dungeon game mode's rules deal is a blow from the floor (issue #3048).

WHY THIS EXISTS. Every blow a dungeon rule or hazard deals is dealt in somebody's name -- the floor's hazard source, a
creature, or the player -- and until issue #3048 most of them were built by hand with only `bIsArea` set. So each was
resolved as a blow somebody swung: it rolled that somebody's critical strike and leech, and the struck character's
retaliation was paid to it. Brand of the Aggressor's nova rolled the player's own critical strike against the player
(issue #3017). `FCataclysmHitDelivery::FromTheFloor` now says once what such a blow carries, and every delivery in
`CataclysmDungeonGameMode.cpp` starts from it, so the next rule cannot forget a flag.

WHAT IS CHECKED, FROM THE CODE AND NOT ITS COMMENTS:
  - every `FCataclysmHitDelivery` named in the game mode is a delivery declared as `FromTheFloor()`, and nothing else:
    no bare declaration, no `Area()`, no temporary;
  - every `ApplyDirectDamage` call there passes a delivery, the fourth argument, declared from the helper earlier in
    the same function -- the call's default argument is a plain delivery built where nobody sees it;
  - the helper itself still sets what it is for.

The Unreal tests `Cataclysm.DungeonModifierEffects.*IsABlowFromTheFloor` are what show each flag works; continuous
integration compiles no C++, so this is what a pull request runs.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
GAME_MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
SKILL_EFFECTS_HEADER = SOURCE / "AbilitySystem" / "CataclysmSkillEffects.h"

HELPER = "FCataclysmHitDelivery::FromTheFloor()"
DECLARED_FROM_THE_HELPER = re.compile(
    r"\bFCataclysmHitDelivery\s+(?P<name>\w+)\s*=\s*FCataclysmHitDelivery::FromTheFloor\(\)\s*;")

# THE SITES ISSUE #3048 MOVED ONTO THE HELPER, counted on 2026-12-02: eighteen deliveries, one of them (Brand of the
# Aggressor's nova) passed to two `ApplyDirectDamage` calls. A FLOOR, NOT A PIN: a new rule adds a site and passes; a
# scan that found fewer has stopped reading the file it means to.
LEAST_DELIVERIES = 18
LEAST_CALLS = 19


def without_comments(text: str) -> str:
    """`text` with every `//` and `/* */` comment blanked out, string and character literals kept whole.

    Each comment is replaced by spaces and the newlines it held, so a position in the result is a position in the file
    and a line number counted from it is the file's.
    """
    out = []
    index = 0
    length = len(text)
    while index < length:
        two = text[index:index + 2]
        char = text[index]
        if two == "//":
            end = text.find("\n", index)
            end = length if end == -1 else end
            out.append(" " * (end - index))
            index = end
        elif two == "/*":
            end = text.find("*/", index + 2)
            end = length if end == -1 else end + 2
            out.append("".join("\n" if c == "\n" else " " for c in text[index:end]))
            index = end
        # AN APOSTROPHE AFTER A DIGIT IS A DIGIT SEPARATOR (`10'000.0f`) AND OPENS NOTHING.
        elif char == '"' or (char == "'" and not (index > 0 and text[index - 1].isdigit())):
            end = index + 1
            while end < length and text[end] != char:
                end += 2 if text[end] == "\\" else 1
            out.append(text[index:end + 1])
            index = end + 1
        else:
            out.append(char)
            index += 1
    return "".join(out)


def line_of(text: str, position: int) -> int:
    return text.count("\n", 0, position) + 1


def arguments_from(code: str, opening: int) -> list[str]:
    """The top-level arguments of the call whose opening parenthesis is at `opening`, each stripped."""
    depth = 0
    arguments = []
    start = opening + 1
    for index in range(opening, len(code)):
        char = code[index]
        if char in "([{":
            depth += 1
        elif char in ")]}":
            depth -= 1
            if depth == 0:
                arguments.append(code[start:index].strip())
                return arguments
        elif char == "," and depth == 1:
            arguments.append(code[start:index].strip())
            start = index + 1
    raise AssertionError("an unbalanced parenthesis: the game mode could not be read as calls")


@pytest.fixture(scope="module")
def game_mode_code() -> str:
    if not GAME_MODE.is_file():
        pytest.skip(f"{GAME_MODE.name} is not present")
    return without_comments(GAME_MODE.read_text(encoding="utf-8"))


def test_every_delivery_the_game_mode_names_is_declared_from_the_helper(game_mode_code: str) -> None:
    """No `FCataclysmHitDelivery` in the game mode's code but a declaration from `FromTheFloor()`.

    A reference parameter, `const FCataclysmHitDelivery&`, is not a delivery built here and is let through.
    """
    declared = list(DECLARED_FROM_THE_HELPER.finditer(game_mode_code))
    # BOTH NAMINGS OF THE TYPE IN EACH HELPER DECLARATION, the declared type and the helper's own qualifier.
    covered = {found.start() + match.start() for found in declared
               for match in re.finditer(r"\bFCataclysmHitDelivery\b", found.group(0))}

    by_hand = []
    for match in re.finditer(r"\bFCataclysmHitDelivery\b", game_mode_code):
        if match.start() in covered:
            continue
        if re.match(r"FCataclysmHitDelivery\s*&", game_mode_code[match.start():]):
            continue
        line = line_of(game_mode_code, match.start())
        text = game_mode_code.splitlines()[line - 1].strip()
        by_hand.append(f"line {line}: {text}")

    # THE CONTROL: the scan found the sites it exists for, so "nothing built by hand" is about this file read whole.
    assert len(declared) >= LEAST_DELIVERIES, (
        f"{GAME_MODE.name}: found {len(declared)} deliveries declared as `{HELPER}`, where issue #3048 left "
        f"{LEAST_DELIVERIES}. A scan that finds fewer is not reading the rules' code.")
    assert not by_hand, (
        f"{GAME_MODE.name} builds a delivery by hand. A blow a dungeon rule or hazard deals is nobody's swing: start it "
        f"from `{HELPER}` and add the rule's own flags after, as every site there does (issue #3048). "
        + "; ".join(by_hand))


def test_every_blow_the_game_mode_deals_is_sent_with_a_delivery_from_the_helper(game_mode_code: str) -> None:
    """Each `ApplyDirectDamage` call passes, fourth, a delivery declared from the helper earlier in the same function.

    THE SAME FUNCTION is everything after the last line that is a lone `}` at the start of a line before the call,
    which is how every function in the file ends.
    """
    calls = list(re.finditer(r"\bUCataclysmSkillEffects::ApplyDirectDamage\s*\(", game_mode_code))
    assert len(calls) >= LEAST_CALLS, (
        f"{GAME_MODE.name}: found {len(calls)} `ApplyDirectDamage` calls, where issue #3048 left {LEAST_CALLS}. A scan "
        "that finds fewer is not reading the rules' code.")

    wrong = []
    for call in calls:
        line = line_of(game_mode_code, call.start())
        arguments = arguments_from(game_mode_code, call.end() - 1)
        if len(arguments) < 4:
            wrong.append(f"line {line}: no delivery passed, so the default plain delivery is used")
            continue
        name = arguments[3]
        # `read_text` turns the file's CRLF into "\n", so a function's end is "\n}\n" here.
        function_start = game_mode_code.rfind("\n}\n", 0, call.start())
        before = game_mode_code[function_start + 1:call.start()]
        declarations = [found for found in DECLARED_FROM_THE_HELPER.finditer(before) if found.group("name") == name]
        if not declarations:
            wrong.append(f"line {line}: `{name}` is not declared as `{HELPER}` earlier in the same function")
    assert not wrong, (
        f"{GAME_MODE.name} deals a blow with a delivery that did not start from `{HELPER}` (issue #3048): "
        + "; ".join(wrong))


def test_the_helper_sets_what_a_blow_from_the_floor_carries() -> None:
    """`FromTheFloor` starts from an area blow and sets the six flags issue #3048 chose."""
    if not SKILL_EFFECTS_HEADER.is_file():
        pytest.skip(f"{SKILL_EFFECTS_HEADER.name} is not present")
    code = without_comments(SKILL_EFFECTS_HEADER.read_text(encoding="utf-8"))
    opening = code.find("static FCataclysmHitDelivery FromTheFloor()")
    assert opening != -1, f"{SKILL_EFFECTS_HEADER.name} no longer defines FCataclysmHitDelivery::FromTheFloor"
    body = code[opening:code.find("}", code.find("{", opening)) + 1]
    expected = [
        "FCataclysmHitDelivery Delivery = Area();",
        "Delivery.bCannotCriticallyStrike = true;",
        "Delivery.bCannotBeRetaliatedAgainst = true;",
        "Delivery.bCannotLeech = true;",
        "Delivery.bCarriesNoWeaponSubType = true;",
        "Delivery.bCannotPenetrate = true;",
        "Delivery.bIsFromTheFloor = true;",
        "return Delivery;",
    ]
    missing = [line for line in expected if line not in body]
    assert not missing, (
        f"FCataclysmHitDelivery::FromTheFloor no longer holds {missing}: a blow from the floor is an area blow that "
        "reads nothing off whoever it is dealt in the name of (issue #3048). " + body)
