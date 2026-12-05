"""A Psyker's Mirror Split body copies every contribution the Psyker carries.

Issue #3037, the Psyker's Mirror Split (pull request P3). Each of the three bodies "is the
Psyker", and the coordinating session ruled on 2026-12-04 that each takes its stats from the
Psyker as it stands at the split -- "its damage, armour, attack interval and modifiers" -- by
copying what the Psyker carries, and that nothing which strengthens the boss as it spawns is
called on the bodies, because that would apply it twice.

`ACataclysmEnemyCharacter::TakeTheStatsOf` is that copy. A dungeon's contributions to a
Cataclysm boss (slice S4) are held on the enemy class in fields named `Contributed...`. A
field of that kind added later and not copied would leave the bodies weaker than the Psyker
they are a third of, and no Unreal test would notice unless it raised that very field. So
this fails for any field named `Contributed...` that `CataclysmEnemyCharacter.h` declares and
the body of `TakeTheStatsOf` does not name.

ITS SCOPE IS PRINTED BY ITS OWN CONTROL: on a branch without slice S4 there is no such field,
and the check covers none; `test_the_parsers_find_what_they_look_for` shows the two parsers
find a field the copy does carry, so a parser that found nothing would fail there rather than
pass here.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
CHARACTER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character"
ENEMY_HEADER = CHARACTER / "CataclysmEnemyCharacter.h"
ENEMY_SOURCE = CHARACTER / "CataclysmEnemyCharacter.cpp"


def read(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.fail(f"{path.relative_to(REPO_ROOT)} does not exist")
    return path.read_text(encoding="utf-8", errors="replace")


def without_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", text)


def declared_fields(prefix: str) -> list[str]:
    """Data members of the enemy class whose names begin with `prefix`: a type, the name, then `=`, `;` or `{`."""
    code = without_comments(read(ENEMY_HEADER))
    pattern = rf"^\s*(?:[\w:<>,\s*&]+?)\s+({prefix}\w*)\s*(?:=[^;]*)?(?:\{{[^}}]*\}})?;"
    return sorted(set(re.findall(pattern, code, flags=re.MULTILINE)))


def body_of_the_copy() -> str:
    """The body of `ACataclysmEnemyCharacter::TakeTheStatsOf`, comments removed, by brace matching."""
    code = without_comments(read(ENEMY_SOURCE))
    match = re.search(r"void\s+ACataclysmEnemyCharacter::TakeTheStatsOf\s*\([^)]*\)\s*\{", code)
    if match is None:
        pytest.fail("CataclysmEnemyCharacter.cpp no longer defines ACataclysmEnemyCharacter::TakeTheStatsOf.")
    depth, start = 1, match.end()
    for index in range(start, len(code)):
        depth += {"{": 1, "}": -1}.get(code[index], 0)
        if depth == 0:
            return code[start:index]
    pytest.fail("TakeTheStatsOf's body never closes.")


def test_every_contribution_the_enemy_class_holds_is_copied_to_a_body():
    copy = body_of_the_copy()
    missing = [name for name in declared_fields("Contributed") if not re.search(rf"\b{name}\b", copy)]
    assert not missing, (
        "ACataclysmEnemyCharacter declares these contribution fields and TakeTheStatsOf does not copy them, so a "
        f"Mirror Split body would not carry them: {', '.join(missing)}. Copy each from `From` in TakeTheStatsOf "
        "(game/Source/Cataclysm/Character/CataclysmEnemyCharacter.cpp), before the rung's write that applies them.")


def test_the_parsers_find_what_they_look_for():
    """The control: both parsers find a field the copy carries, and a name only a comment holds is not found."""
    assert "StartingAttackDamage" in declared_fields("StartingAttack"), (
        "the declaration parser no longer finds StartingAttackDamage, so it could be finding no contribution field "
        "either.")
    copy = body_of_the_copy()
    for carried in ("StartingAttackDamage", "StartingArmour", "ModifierRows", "RarityStep"):
        assert re.search(rf"\b{carried}\b", copy), f"TakeTheStatsOf no longer copies {carried}."
    assert "Contributed" not in without_comments("// ContributedX\nint Y;")
