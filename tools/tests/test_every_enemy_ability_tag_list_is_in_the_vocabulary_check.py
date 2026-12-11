"""Every enemy ability tag list a header declares is in the enemy tag tests' list of every one.

WHY THIS EXISTS. `game/Source/Cataclysm/Tests/CataclysmEnemyAbilityTagTests.cpp`
holds `EveryAbility`, described as "every ability tag list in the game". Its first
test checks that each listed cell names only tags the vocabulary knows. A misspelled
tag is dropped silently by `UCataclysmSkillShapes::TagsFromCell`, so an ability
missing from that list is an ability whose typo nothing catches.

THE LIST HAD FALLEN BEHIND TWICE. Its own comment records that the Gatekeeper's two
were missing until issue #1012. On 2026-12-10 it named 11 of the 27 lists the headers
declared: the Archer, the Shieldbearer, the Lich, the Psyker and the Death boss had
each added tag lists without being listed. Nothing failed, because continuous
integration compiles no C++ and the list is only read by the test that iterates it.

WHAT THIS READS. Every `static const TCHAR* <Name>Tags;` declared inside a class in a
header under `game/Source/Cataclysm`, as `<Class>::<Name>Tags`, and every
`<Class>::<Name>Tags` inside the `EveryAbility` array, with comments removed so a
name that only a comment mentions does not count.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
TAG_TESTS = SOURCE / "Tests" / "CataclysmEnemyAbilityTagTests.cpp"

CLASS = re.compile(r"^\s*class\s+(?:CATACLYSM_API\s+)?(\w+)\s*(?::[^;{]*)?$", re.MULTILINE)
DECLARED = re.compile(r"^\s*static\s+const\s+TCHAR\s*\*\s*(\w+Tags)\s*;", re.MULTILINE)
LISTED = re.compile(r"\b(A\w+)::(\w+Tags)\b")


def _without_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", text)


def declared_tag_lists() -> set[str]:
    """`Class::NameTags` for every static tag list declared in a class in a header."""
    found: set[str] = set()
    for header in sorted(SOURCE.rglob("*.h")):
        text = _without_comments(header.read_text(encoding="utf-8", errors="replace"))
        classes = [(match.start(), match.group(1)) for match in CLASS.finditer(text)]
        for match in DECLARED.finditer(text):
            owners = [name for start, name in classes if start < match.start()]
            assert owners, f"{header.name}: {match.group(1)} is declared outside any class"
            found.add(f"{owners[-1]}::{match.group(1)}")
    return found


def listed_tag_lists() -> set[str]:
    """`Class::NameTags` for every entry in the tag tests' `EveryAbility` array."""
    text = _without_comments(TAG_TESTS.read_text(encoding="utf-8"))
    start = text.index("EveryAbility[] = {")
    body = text[start : text.index("};", start)]
    return {f"{owner}::{name}" for owner, name in LISTED.findall(body)}


def ranged_and_spell_rulings() -> set[str]:
    """`Class::NameTags` for every entry in the ranged-and-spell test's `Expectations` array."""
    text = _without_comments(TAG_TESTS.read_text(encoding="utf-8"))
    start = text.index("EveryEnemyAbilityHasARulingOnWhetherItIsRangedAndWhetherItIsASpell")
    start = text.index("Expectations[] = {", start)
    body = text[start : text.index("};", start)]
    return {f"{owner}::{name}" for owner, name in LISTED.findall(body)}


def test_the_headers_declare_tag_lists_so_this_check_has_something_to_compare():
    declared = declared_tag_lists()
    assert len(declared) >= 27, sorted(declared)
    assert "ACataclysmBruteCharacter::StompTags" in declared


def test_every_declared_enemy_ability_tag_list_is_in_the_every_ability_list():
    missing = sorted(declared_tag_lists() - listed_tag_lists())
    assert not missing, (
        "These tag lists are declared in a header and missing from EveryAbility in "
        f"{TAG_TESTS.name}, so no test checks their tags against the vocabulary: {missing}"
    )


def test_the_every_ability_list_names_no_tag_list_the_headers_do_not_declare():
    stale = sorted(listed_tag_lists() - declared_tag_lists())
    assert not stale, f"EveryAbility names tag lists no header declares: {stale}"


def test_every_ability_has_a_ranged_and_spell_ruling_and_the_rulings_name_no_other():
    """The C++ test compares the two arrays' COUNTS only, and only when Unreal runs; this compares them as sets, on
    every pull request. It is what stopped the window of 2026-12-11, when EveryAbility grew from 11 to 27 and the
    rulings did not."""
    every = listed_tag_lists()
    rulings = ranged_and_spell_rulings()
    assert not sorted(every - rulings), f"No ranged-and-spell ruling for: {sorted(every - rulings)}"
    assert not sorted(rulings - every), f"Rulings for lists EveryAbility does not name: {sorted(rulings - every)}"
