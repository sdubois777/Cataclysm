"""An enemy that a rule pushes, pulls or drags is seen to slide there, and only then (`FCataclysmBodySlide`, ruled 2026-12-23).

Text and not a run: it says where the slide begins and that whoever is put somewhere at once ends it. How a slide goes is checked in
`game/Source/Cataclysm/Tests/CataclysmBodySlideTests.cpp`.
"""
from __future__ import annotations

from test_every_instant_relocation_announces_itself import SOURCE, body_of, without_comments

BEGINS, ENDS = "FCataclysmBodySlide::From(", "FCataclysmBodySlide::End("
#: The one body of every knockback, pull, drag and throw; the line that holds two enemies together, both its ends; and a wall that rises under one.
SITES = {"AbilitySystem/CataclysmSkillEffects.cpp": 1, "AbilitySystem/CataclysmTether.cpp": 2, "AbilitySystem/CataclysmTerrain.cpp": 1}


def read(path: str) -> str:
    return without_comments((SOURCE / path).read_text(encoding="utf-8-sig"))


def test_a_slide_begins_where_an_enemy_is_moved_by_a_rule_and_nowhere_else():
    found = {}
    for path in SOURCE.rglob("*.cpp"):
        name = path.relative_to(SOURCE).as_posix()
        text = path.read_text(encoding="utf-8-sig")
        if BEGINS in text and not name.startswith("Tests/") and name != "Character/CataclysmBodySlide.cpp":
            found[name] = without_comments(text).count(BEGINS)
    assert found == SITES


def test_every_push_and_pull_goes_through_the_one_body_that_begins_a_slide():
    code = read("AbilitySystem/CataclysmSkillEffects.cpp")
    assert BEGINS in body_of(code, "bool CataclysmDisplace(")
    for one in ("ApplyKnockbackFrom", "ApplyPushAside", "ApplyPullFrom", "ApplyLaunch"):
        assert "CataclysmDisplace(" in body_of(code, f"bool UCataclysmSkillEffects::{one}("), one
    # WHAT MOVES AN ENEMY A LITTLE IN EVERY FRAME is seen as it is.
    assert BEGINS not in body_of(code, "bool UCataclysmSkillEffects::MoveSteadily(")


def test_whoever_is_put_somewhere_at_once_is_seen_there_at_once():
    assert ENDS in body_of(read("AbilitySystem/CataclysmMovement.cpp"), "void UCataclysmMovement::NoteRelocatedInstantly(")
