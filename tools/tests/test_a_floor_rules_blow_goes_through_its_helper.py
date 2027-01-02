"""Every blow a floor rule deals starts from the floor rule's blow, which carries nothing of its dealer. Issue #3048.

WHY THIS EXISTS. A floor rule deals its blows in the name of a character: the floor's hazard source, the player (Brand
of the Aggressor's nova, the Echo Chamber copy's self hit) or a creature (Holy Repercussions' burst). The ruling of
2026-12-03 is that "a floor rule's blow carries only what its row states, and nothing of the character it is dealt in
the name of", so each such blow must start from `UCataclysmDungeonModifierEffects::ARulesBlow`, which states eight
exclusions: no critical strike, no retaliation, no leech, no weapon sub-type, no penetration, no ailment chance, no
target distance and no target state. Before the issue, two of twenty sites set some of them by hand and the other
eighteen set none.

WHY IT IS CHECKED FROM PYTHON AS WELL. Continuous integration compiles no C++, so the automation tests that prove the
rule (`Cataclysm.DungeonModifierEffects.AFloorRulesBlowCarriesNothingOfItsDealer` and three others) never run on a pull
request. This file reads the source with comments and string contents removed:

- P1, the sites: every delivery declared in the files that deal floor rules' blows is initialised from the helper, the
  counts per file are the ones the sweep of 2026-12-03 found, every damage call in the game mode passes a declared
  delivery, and no other file under `game/Source` declares a delivery beside a floor rule's hazard source or row key.
- P2, the helper: it sets all eight flags.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source"
GAME_MODE = "Cataclysm/Dungeon/CataclysmDungeonGameMode.cpp"
GROUND_ZONE = "Cataclysm/AbilitySystem/CataclysmGroundZone.cpp"
HELPER_FILE = "Cataclysm/Dungeon/CataclysmDungeonModifierEffects.cpp"

HELPER_CALL = "UCataclysmDungeonModifierEffects::ARulesBlow()"
# THE ZONE DEALS A FLOOR RULE'S BLOW ONLY WHEN ITS OWNER IS THE FLOOR'S HAZARD SOURCE; a zone a character left keeps the
# ordinary delivery. Whitespace is removed before the comparison.
GROUND_ZONE_INITIALISER = f"Cast<ACataclysmFloorHazardSource>(Source)?{HELPER_CALL}:FCataclysmHitDelivery()"

# HOW MANY DELIVERIES EACH FILE DECLARES FOR A FLOOR RULE'S BLOW, as the sweep of 2026-12-03 counted them. A new rule
# that deals a blow raises the count here, and the check then says which file moved.
LEDGER = {GAME_MODE: 18, GROUND_ZONE: 1, "Cataclysm/Dungeon/CataclysmSiegeShot.cpp": 1}

# A FILE THAT NAMES A FLOOR RULE AND WHOSE DELIVERY IS NO FLOOR RULE'S, with how many it declares. The scene that films the
# placed things asks the floor for the Blood Altar and the Blood Gates, and kills its own creatures with a hit of the PLAYER,
# so that the altar and the gates have deaths to count. A second delivery in it is reported again.
NO_RULES_BLOW = {"Cataclysm/Dungeon/CataclysmPlacedThingShots.cpp": 1}

FLAGS = (
    "bCannotCriticallyStrike",
    "bCannotBeRetaliatedAgainst",
    "bCannotLeech",
    "bCarriesNoWeaponSubType",
    "bCannotPenetrate",
    "bCarriesNoAilmentChance",
    "bCarriesNoTargetDistance",
    "bCarriesNoTargetState",
)

DECLARATION = re.compile(r"\bFCataclysmHitDelivery\s+(\w+)\s*(;|=|\{)")
DAMAGE_CALL = re.compile(r"\bUCataclysmSkillEffects::(ApplyHit|ApplyDirectDamage|ApplyDamageOverTime)\s*\(")
# WHAT MARKS A FILE AS DEALING A FLOOR RULE'S BLOW, for files outside the ledger: the floor's hazard source, or a floor
# rule's row key. A file that declares a delivery and names one of these is reported, so a new site cannot sit
# unchecked in a file nobody listed.
FLOOR_RULE_MARK = re.compile(r"\bACataclysmFloorHazardSource\b|\bUCataclysmDungeonModifierEffects::\w+Key\b")


def without_comments(text: str) -> str:
    """`text` with every C++ comment replaced by a space, reading string and character literals as literals.

    AN APOSTROPHE AFTER A LETTER OR DIGIT IS A DIGIT SEPARATOR (`100'000.0f`), not the start of a character literal:
    the source uses them, and reading one as a literal would swallow the code after it.
    """
    out: list[str] = []
    index = 0
    length = len(text)
    while index < length:
        char = text[index]
        pair = text[index:index + 2]
        if pair == "//":
            end = text.find("\n", index)
            index = length if end == -1 else end
            out.append(" ")
        elif pair == "/*":
            end = text.find("*/", index + 2)
            index = length if end == -1 else end + 2
            out.append(" ")
        elif char == '"' or (char == "'" and not (index > 0 and text[index - 1].isalnum())):
            quote = char
            start = index
            index += 1
            while index < length and text[index] != quote:
                index += 2 if text[index] == "\\" else 1
            index += 1
            # THE LITERAL'S CONTENTS ARE DROPPED, so a string holding a call's text is not read as the call.
            out.append(quote * 2 if index - start >= 2 else text[start:index])
        else:
            out.append(char)
            index += 1
    return "".join(out)


def block_from(text: str, opening: int, open_char: str = "{", close_char: str = "}") -> str:
    """The text from the bracket at `opening` to the bracket that closes it, both included."""
    depth = 0
    for index in range(opening, len(text)):
        if text[index] == open_char:
            depth += 1
        elif text[index] == close_char:
            depth -= 1
            if depth == 0:
                return text[opening:index + 1]
    raise AssertionError("an unbalanced bracket: the source could not be read as blocks")


def declarations(code: str) -> list[tuple[str, str | None]]:
    """Each delivery declared in `code`: its name, and its initialiser with whitespace removed, or None when it has none."""
    found: list[tuple[str, str | None]] = []
    for match in DECLARATION.finditer(code):
        initialiser = None
        if match.group(2) == "=":
            end = code.find(";", match.end())
            initialiser = re.sub(r"\s+", "", code[match.end():end])
        found.append((match.group(1), initialiser))
    return found


def ledger_problems(name: str, code: str, expected_count: int) -> list[str]:
    """What is wrong with the deliveries one ledger file declares; empty when nothing is."""
    found = declarations(code)
    problems: list[str] = []
    if len(found) != expected_count:
        problems.append(f"{name} declares {len(found)} deliveries where the ledger says {expected_count}")
    wanted = GROUND_ZONE_INITIALISER if name == GROUND_ZONE else HELPER_CALL
    for variable, initialiser in found:
        if initialiser != wanted:
            problems.append(f"{name}: `FCataclysmHitDelivery {variable}` is initialised from `{initialiser}`, "
                            f"not `{wanted}`")
    return problems


def calls_without_a_declared_delivery(code: str) -> list[str]:
    """Each damage call in `code` whose last argument is not a variable this code declared as a delivery."""
    declared = {variable for variable, _ in declarations(code)}
    problems: list[str] = []
    for match in DAMAGE_CALL.finditer(code):
        arguments = block_from(code, match.end() - 1, "(", ")")[1:-1]
        last = re.split(r",(?![^()]*\))", arguments)[-1].strip()
        if last not in declared:
            written = re.sub(r"\s+", " ", arguments).strip()
            problems.append(f"{match.group(1)}({written})")
    return problems


def helper_problems(code: str) -> list[str]:
    """Each of the eight flags the helper's body does not set to true."""
    opening = code.find("FCataclysmHitDelivery UCataclysmDungeonModifierEffects::ARulesBlow()")
    if opening == -1:
        return ["the helper `UCataclysmDungeonModifierEffects::ARulesBlow` is not defined outside a comment"]
    body = block_from(code, code.find("{", opening))
    return [flag for flag in FLAGS if not re.search(rf"\.\s*{flag}\s*=\s*true\s*;", body)]


def source_files() -> dict[str, str]:
    """Every .cpp and .h under game/Source outside the test directories, by path from game/Source, comments removed."""
    if not SOURCE.is_dir():
        pytest.skip(f"{SOURCE} is not present")
    files: dict[str, str] = {}
    for path in sorted(SOURCE.rglob("*")):
        if path.suffix not in (".cpp", ".h") or "Tests" in path.relative_to(SOURCE).parts:
            continue
        files[path.relative_to(SOURCE).as_posix()] = without_comments(path.read_text(encoding="utf-8"))
    return files


def test_every_floor_rule_delivery_starts_from_the_helper() -> None:
    """P1: in each ledger file, every delivery is initialised from the helper, and the count is the ledger's."""
    files = source_files()
    problems = [problem for name, count in LEDGER.items() for problem in ledger_problems(name, files[name], count)]
    counted = ", ".join(f"{count} in {name}" for name, count in LEDGER.items())
    assert not problems, (
        f"Expected {counted} (issue #3048). A floor rule's blow carries nothing of the character it is dealt in the "
        "name of (ruled 2026-12-03):\n" + "\n".join(problems))


def test_every_damage_call_in_the_game_mode_passes_a_declared_delivery() -> None:
    """P1: a rule cannot deal a blow with the default delivery by leaving the argument out."""
    problems = calls_without_a_declared_delivery(source_files()[GAME_MODE])
    assert not problems, (
        f"{GAME_MODE}: these damage calls do not pass a delivery declared from the floor rule's helper (issue #3048):\n"
        + "\n".join(problems))


def test_no_other_file_declares_a_delivery_beside_a_floor_rule() -> None:
    """P1: the sweep covers every file under game/Source, and names the ones it would have to add."""
    files = source_files()
    assert len(files) > 100, f"only {len(files)} source files were read under {SOURCE}; the sweep found too little"
    for name, count in NO_RULES_BLOW.items():
        assert len(declarations(files[name])) == count, f"NO_RULES_BLOW no longer describes {name}: correct it or take it out"
    unlisted = sorted(
        name for name, code in files.items()
        if name not in LEDGER and name != HELPER_FILE and len(declarations(code)) > NO_RULES_BLOW.get(name, 0)
        and FLOOR_RULE_MARK.search(code))
    assert not unlisted, (
        f"Of {len(files)} source files, these declare a delivery and name a floor rule's hazard source or row key, but "
        "are not in this check's ledger. If a floor rule deals a blow there, start it from "
        f"`{HELPER_CALL}` and add the file to LEDGER (issue #3048):\n" + "\n".join(unlisted))


def test_the_helper_states_all_eight_exclusions() -> None:
    """P2: `ARulesBlow` sets every flag the ruling names."""
    missing = helper_problems(source_files()[HELPER_FILE])
    assert not missing, (
        f"{HELPER_FILE}: `ARulesBlow` does not set these to true, so a floor rule's blow would carry that much of its "
        "dealer (issue #3048): " + ", ".join(missing))


# SAMPLES WRITTEN FOR THE CHECK'S OWN TESTS: each must be reported when the fault is code, and not when it is only text.
SAMPLE_SITE = """void ACataclysmDungeonGameMode::StepSomething()
{
    const float Big = 100'000.0f;
    DECLARED_HERE
    UCataclysmSkillEffects::ApplyDirectDamage(Source, Player, Big, Delivery);
}
"""


@pytest.mark.parametrize(
    ("declared", "reported"),
    [
        (f"FCataclysmHitDelivery Delivery = {HELPER_CALL};", False),
        ("FCataclysmHitDelivery Delivery;", True),
        (f"FCataclysmHitDelivery Delivery; // = {HELPER_CALL};", True),
        (f"FCataclysmHitDelivery Delivery; /* = {HELPER_CALL} */", True),
        ("FCataclysmHitDelivery Delivery = FCataclysmHitDelivery();", True),
    ],
    ids=["from-the-helper", "bare", "helper-in-a-line-comment", "helper-in-a-block-comment", "ordinary"],
)
def test_the_check_reports_a_delivery_not_started_from_the_helper(declared: str, reported: bool) -> None:
    """A bare declaration, or one naming the helper only in a comment, is reported; one from the helper is not."""
    code = without_comments(SAMPLE_SITE.replace("DECLARED_HERE", declared))
    assert bool(ledger_problems(GAME_MODE, code, 1)) is reported


def test_the_check_reports_a_count_that_moved() -> None:
    """A site added or removed is reported with the file's new count."""
    code = without_comments(SAMPLE_SITE.replace("DECLARED_HERE", f"FCataclysmHitDelivery Delivery = {HELPER_CALL};"))
    problems = ledger_problems(GAME_MODE, code, 2)
    assert problems == [f"{GAME_MODE} declares 1 deliveries where the ledger says 2"]


@pytest.mark.parametrize(
    ("call", "reported"),
    [
        ("UCataclysmSkillEffects::ApplyDirectDamage(Source, Player, Big, Delivery);", False),
        ("UCataclysmSkillEffects::ApplyDirectDamage(Source, Player, FMath::Max(Big, 1.0f), Delivery);", False),
        ("UCataclysmSkillEffects::ApplyHit(Source, Player, Big);", True),
        ("UCataclysmSkillEffects::ApplyDirectDamage(Source, Player, Big, FCataclysmHitDelivery());", True),
    ],
    ids=["declared", "declared-after-a-nested-call", "left-out", "a-temporary"],
)
def test_the_check_reports_a_damage_call_without_a_declared_delivery(call: str, reported: bool) -> None:
    """A call that leaves the delivery out, or passes one it did not declare, is reported."""
    sample = SAMPLE_SITE.replace("DECLARED_HERE", f"FCataclysmHitDelivery Delivery = {HELPER_CALL};").replace(
        "UCataclysmSkillEffects::ApplyDirectDamage(Source, Player, Big, Delivery);", call)
    assert bool(calls_without_a_declared_delivery(without_comments(sample))) is reported


SAMPLE_HELPER = """FCataclysmHitDelivery UCataclysmDungeonModifierEffects::ARulesBlow()
{
    FCataclysmHitDelivery Delivery;
FLAGS_HERE
    return Delivery;
}
"""


def test_the_check_reports_a_flag_the_helper_sets_only_in_a_comment() -> None:
    """A flag commented out of the helper is reported by name; the whole set is not."""
    lines = [f"    Delivery.{flag} = true;" for flag in FLAGS]
    whole = without_comments(SAMPLE_HELPER.replace("FLAGS_HERE", "\n".join(lines)))
    assert helper_problems(whole) == []
    lines[4] = f"    // Delivery.{FLAGS[4]} = true;"
    broken = without_comments(SAMPLE_HELPER.replace("FLAGS_HERE", "\n".join(lines)))
    assert helper_problems(broken) == [FLAGS[4]]
