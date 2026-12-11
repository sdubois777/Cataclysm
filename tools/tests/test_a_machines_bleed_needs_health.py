"""A minion's ailment damage over time passes the checks a player's ailment passes. Issue #3072.

WHY THIS EXISTS. The Saboteur's Bolt Turret (row `War_Crossbow_Special`, `Effect=Bleed`) laid its bleed through
`UCataclysmSkillEffects::ApplyDamageOverTime` straight from `ACataclysmMinion::AttackTarget`, and never asked
`UCataclysmAilments::BlowCanCarryABleed`. So a blow an energy shield swallowed whole still bled the creature behind it,
against the owner's rule of 2026-11-26: "bleed should be the only ailment that doesn't apply against energy shield". A
player's blow reaches that rule, and `BlowCanCarryAnAilment`, through `UCataclysmAilments::RollOnLandedBlow`.

WHY IT IS CHECKED FROM PYTHON AS WELL. Continuous integration compiles no C++, so the automation test that proves the
rule (`Cataclysm.SkillLevelSources.ABoltTurretsBlowLaysNoBleedThroughAStandingEnergyShield`) never runs on a pull
request. This file checks that both calls are in the loop that lays the taught damage over time, before the call that
lays it, and not in a comment or a string. Comments and the contents of string literals are removed by reading the
source character by character, so a block comment, a line comment after code and a `//` inside a string are each read
correctly.
"""

from __future__ import annotations

import pathlib

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
MINION = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmMinion.cpp"

#: WHERE A MINION'S BLOW LANDS, since Ballista's fan of 2026-12-10 moved the landing out of `AttackTarget` so a
#: machine's bolt can land the same blow when it arrives.
FUNCTION = "void ACataclysmMinion::DeliverBlowTo("
LOOP = "for (const FGameplayTag& DamageOverTimeTag : DamageOverTimeTagsItsBlowsLay)"
LAYS = "UCataclysmSkillEffects::ApplyDamageOverTime("
BLEED_CHECK = "UCataclysmAilments::BlowCanCarryABleed(Target, Resolved.DealtToHealth)"
AILMENT_CHECK = "UCataclysmAilments::BlowCanCarryAnAilment(Target, Resolved.Landed())"


def without_comments(text: str) -> str:
    """`text` with every C++ comment replaced by a space, reading string and character literals as literals.

    AN APOSTROPHE AFTER A LETTER OR DIGIT IS A DIGIT SEPARATOR (`100'000.0f`), not the start of a character literal:
    the test files use them, and reading one as a literal would swallow the code after it.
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


def block_from(text: str, brace: int) -> str:
    """The text from the brace at `brace` to the brace that closes it, both included."""
    depth = 0
    for index in range(brace, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[brace:index + 1]
    raise AssertionError("an unbalanced brace: the source could not be read as blocks")


def taught_damage_over_time_loop(source: str) -> str:
    """The body of the loop in `DeliverBlowTo` that lays each taught damage over time, with comments removed."""
    code = without_comments(source)
    opening = code.find(FUNCTION)
    assert opening != -1, "CataclysmMinion.cpp no longer defines ACataclysmMinion::DeliverBlowTo; rename it here"
    body = block_from(code, code.find("{", opening))
    loop = body.find(LOOP)
    assert loop != -1, f"DeliverBlowTo no longer holds `{LOOP}` outside a comment"
    return block_from(body, body.find("{", loop))


def check_comes_first(loop: str, check: str) -> str | None:
    """None when `check` is called in `loop` before the damage over time is laid; otherwise what is wrong."""
    laid = loop.find(LAYS)
    if laid == -1:
        return f"the loop no longer calls `{LAYS}`"
    asked = loop.find(check)
    if asked == -1:
        return f"the loop does not call `{check}` outside a comment"
    if asked > laid:
        return f"the loop calls `{check}` after `{LAYS}`, so it cannot stop the damage over time being laid"
    return None


def minion_source() -> str:
    if not MINION.is_file():
        pytest.skip(f"{MINION.name} is not present")
    return MINION.read_text(encoding="utf-8")


def test_a_taught_bleed_asks_whether_the_blow_reached_health() -> None:
    """`BlowCanCarryABleed(Target, Resolved.DealtToHealth)` is called before the damage over time is laid."""
    problem = check_comes_first(taught_damage_over_time_loop(minion_source()), BLEED_CHECK)
    assert problem is None, (
        f"{MINION.name}, DeliverBlowTo: {problem}. A machine's bleed must not land through a standing energy shield, as "
        "a player's does not (the owner, 2026-11-26; issue #3072)")


def test_a_taught_ailment_asks_whether_the_blow_landed() -> None:
    """`BlowCanCarryAnAilment(Target, Resolved.Landed())` is called before the damage over time is laid."""
    problem = check_comes_first(taught_damage_over_time_loop(minion_source()), AILMENT_CHECK)
    assert problem is None, (
        f"{MINION.name}, DeliverBlowTo: {problem}. A machine's ailment asks what a player's asks in "
        "UCataclysmAilments::RollOnLandedBlow (issue #3072)")


# A LOOP WRITTEN FOR THE CHECK'S OWN TESTS: the check must see the call when it is code and miss it when it is not.
SAMPLE = """void ACataclysmMinion::DeliverBlowTo(AActor* Target, float DamageFactor)
{
    const FString Url = TEXT("http://example");
    const float Big = 100'000.0f;
    for (const FGameplayTag& DamageOverTimeTag : DamageOverTimeTagsItsBlowsLay)
    {
        CHECK_HERE
        UCataclysmSkillEffects::ApplyDamageOverTime(this, Target);
    }
}
"""


@pytest.mark.parametrize(
    ("written", "found"),
    [
        (f"if (!{BLEED_CHECK}) {{ continue; }}", True),
        (f"// if (!{BLEED_CHECK}) {{ continue; }}", False),
        (f"/* if (!{BLEED_CHECK}) {{ continue; }} */", False),
        (f"/*\n * {BLEED_CHECK}\n */", False),
        (f'const TCHAR* Said = TEXT("{BLEED_CHECK}");', False),
        ("", False),
    ],
    ids=["code", "line-comment", "block-comment", "multi-line-comment", "string", "absent"],
)
def test_the_check_sees_a_call_in_code_and_not_one_in_a_comment(written: str, found: bool) -> None:
    """A mention in a comment or a string does not pass for the call; the call in code does."""
    loop = taught_damage_over_time_loop(SAMPLE.replace("CHECK_HERE", written))
    assert LAYS in loop, "the sample's loop was not read to its end"
    assert (check_comes_first(loop, BLEED_CHECK) is None) is found


def test_a_call_after_the_damage_over_time_is_laid_is_reported() -> None:
    """The order matters: a check made after the bleed is laid stops nothing."""
    after = SAMPLE.replace("CHECK_HERE", "").replace(
        "UCataclysmSkillEffects::ApplyDamageOverTime(this, Target);",
        f"UCataclysmSkillEffects::ApplyDamageOverTime(this, Target);\n        (void){BLEED_CHECK};",
    )
    problem = check_comes_first(taught_damage_over_time_loop(after), BLEED_CHECK)
    assert problem is not None and "after" in problem
