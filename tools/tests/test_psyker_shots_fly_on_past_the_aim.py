"""The Psyker's pillar shots and Psychic Bolt fly on past where they were aimed, to the round room's width.

WHY THIS EXISTS. After the seventh play of the fight, on 2026-12-06, the project owner wrote "I think we need to
increase the range of the pillar fireballs". Until then a pillar shot and a Psychic Bolt were sent to the point they
were aimed at, where the player stood as they were fired, and `ACataclysmProjectile::Fire` stops a shot at the point
it is sent to. A player who kept moving had always left it: in that fight's log none of about 29 pillar shots and none
of 21 Psychic Bolts struck the player.

The coordinating session ruled the same day: both fly on along the same line to twice
`ACataclysmDungeonFloor::RoundRoomWallRadiusCm`, "written as that expression and not as a literal 4400". Walls and
stone pillars still stop them. `docs/DECISIONS.md` has the entry.

WHY IT IS CHECKED FROM PYTHON AS WELL. Continuous integration compiles no C++, so the automation tests that prove it
(`Cataclysm.Psyker.APillarShotFliesOnPastWhereThePlayerStoodSoASidestepDodgesItAndAStepBackDoesNot`,
`Cataclysm.Psyker.APsychicBoltFliesOnPastWhereItsTargetStoodSoASidestepDodgesItAndAStepBackDoesNot` and
`Cataclysm.BreakablePillar.APillarShotSentOnPastWhereThePlayerStoodStopsOnAStonePillar`) never run on a pull request.
Reading the source does: each link is present, where it acts, and not in a comment.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
PSYKER = SOURCE / "Character" / "CataclysmPsykerCharacter.cpp"
PSYKER_HEADER = SOURCE / "Character" / "CataclysmPsykerCharacter.h"
FLOOR_HEADER = SOURCE / "Dungeon" / "CataclysmDungeonFloor.h"


def without_comments(text: str) -> str:
    """`text` with every line comment and every block comment removed, so prose naming a call does not pass for it."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return "\n".join(re.sub(r"//.*$", "", line) for line in text.splitlines())


def read_code(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    return without_comments(path.read_text(encoding="utf-8"))


def closing(text: str, opening: int, open_char: str, close_char: str) -> int:
    """The index of the `close_char` matching the `open_char` at `opening`."""
    depth = 0
    for index in range(opening, len(text)):
        if text[index] == open_char:
            depth += 1
        elif text[index] == close_char:
            depth -= 1
            if depth == 0:
                return index
    raise AssertionError(f"an unbalanced {open_char}: the source could not be read")


def body_of(text: str, signature: str) -> str:
    """The body of the function whose definition is `signature(`."""
    opening = text.find(f"{signature}(")
    assert opening != -1, f"the Psyker no longer defines {signature}; if it was renamed, rename it here"
    brace = text.find("{", opening)
    return text[brace:closing(text, brace, "{", "}") + 1]


def arguments_of_call(text: str, call: str) -> list[str]:
    """The top-level arguments of the one call that begins with `call` (which ends at its opening parenthesis)."""
    found = [match.start() for match in re.finditer(re.escape(call), text)]
    assert len(found) == 1, f"expected one `{call}` outside a comment, found {len(found)}"
    opening = found[0] + len(call) - 1
    inside = text[opening + 1:closing(text, opening, "(", ")")]
    arguments, depth, start = [], 0, 0
    for index, char in enumerate(inside):
        if char in "({[":
            depth += 1
        elif char in ")}]":
            depth -= 1
        elif char == "," and depth == 0:
            arguments.append(inside[start:index].strip())
            start = index + 1
    arguments.append(inside[start:].strip())
    return arguments


def squeezed(text: str) -> str:
    return re.sub(r"\s+", "", text)


def test_a_shots_reach_is_the_round_rooms_width_read_from_its_wall() -> None:
    """`SteadyShotReachCm` returns twice the round room's wall radius, as that expression and not as 4400."""
    body = body_of(read_code(PSYKER), "float ACataclysmPsykerCharacter::SteadyShotReachCm")
    returned = re.findall(r"return\s+([^;]+);", body)
    assert [squeezed(value) for value in returned] == ["2.0f*ACataclysmDungeonFloor::RoundRoomWallRadiusCm"], (
        "the coordinating session ruled, 2026-12-06: twice RoundRoomWallRadiusCm, \"written as that expression and "
        f"not as a literal 4400\"; SteadyShotReachCm returns {returned}")
    assert "4400" not in body
    wall = re.search(r"static\s+constexpr\s+float\s+RoundRoomWallRadiusCm\s*=\s*([\d.]+)f\s*;", read_code(FLOOR_HEADER))
    assert wall, "CataclysmDungeonFloor.h no longer declares RoundRoomWallRadiusCm as this reads it"
    assert 2.0 * float(wall.group(1)) == 4400.0, (
        "the round room is no longer 44 m across; the documents and the Unreal tests that say 44 m need the new figure")


def test_the_point_a_shot_is_sent_to_is_on_past_its_aim_at_that_reach() -> None:
    """`OnPastTheAim` sends a shot along the flat line from `From` toward `Aim`, `SteadyShotReachCm` from `From`."""
    body = body_of(read_code(PSYKER), "FVector ACataclysmPsykerCharacter::OnPastTheAim")
    assert re.search(r"FVector\(\s*Aim\.X\s*-\s*From\.X\s*,\s*Aim\.Y\s*-\s*From\.Y\s*,\s*0\.0f\s*\)\.GetSafeNormal\(\)",
                     body), "OnPastTheAim no longer takes its direction flat, from From toward Aim"
    sent = re.findall(r"return\s+([^;]+);", body)
    assert any("*SteadyShotReachCm()" in squeezed(value) and squeezed(value).startswith("FVector(From.X,From.Y")
               for value in sent), f"OnPastTheAim no longer sends a shot SteadyShotReachCm on from From: {sent}"
    assert "SteadyShotReachCm" in read_code(PSYKER_HEADER)


def test_each_pillar_shot_is_sent_on_past_where_the_player_stood() -> None:
    """`FirePillarShots` passes `OnPastTheAim(Start, Aim)` to `ACataclysmProjectile::Fire` as the point it is sent to."""
    body = body_of(read_code(PSYKER), "int32 ACataclysmPsykerCharacter::FirePillarShots")
    arguments = arguments_of_call(body, "ACataclysmProjectile::Fire(")
    assert arguments[:3] == ["this", "Start", "OnPastTheAim(Start, Aim)"], (
        "a pillar shot must be sent on past where the player stood (ruled 2026-12-06), from the pillar's edge; "
        f"FirePillarShots fires with {arguments[:3]}")


def test_psychic_bolt_is_sent_on_past_where_its_target_stood() -> None:
    """Psychic Bolt's `ACataclysmProjectile::Fire` passes `OnPastTheAim(From, AimedAt)` as its aim,
    `From` being a metre above the floor under the boss since 2026-12-22."""
    body = body_of(read_code(PSYKER), "void ACataclysmPsykerCharacter::UseEnemyAbility")
    arguments = arguments_of_call(body, "LastBoltFired = ACataclysmProjectile::Fire(")
    assert arguments[:3] == ["this", "From", "OnPastTheAim(From, AimedAt)"], (
        "Psychic Bolt must be sent on past where its target stood, as a pillar shot is (ruled 2026-12-06); it fires "
        f"with {arguments[:3]}")
    assert "constFVectorFrom=ShotLeavesFrom(AimedAt);" in squeezed(body), "it starts where the boss says its shot leaves it"
    leaves = body_of(read_code(PSYKER), "FVector ACataclysmPsykerCharacter::ShotLeavesFrom")
    assert "FloorUnder(this,GetActorLocation())+FVector(0.0,0.0,PsychicBoltHeightCm)" in squeezed(leaves), (
        "Psychic Bolt must start from the floor under the boss and not from its middle, which is above the player's head")


def test_the_reader_finds_a_call_only_outside_a_comment() -> None:
    """CONTROL: a call named only in a comment is not found, so the checks above cannot pass on prose."""
    commented = "void F()\n{\n\t// ACataclysmProjectile::Fire(this, Start, OnPastTheAim(Start, Aim), 1);\n}\n"
    with pytest.raises(AssertionError, match="found 0"):
        arguments_of_call(without_comments(commented), "ACataclysmProjectile::Fire(")
    real = "x = ACataclysmProjectile::Fire(this, Start, OnPastTheAim(Start, Aim), Radius(1, 2));"
    assert arguments_of_call(real, "ACataclysmProjectile::Fire(") == [
        "this", "Start", "OnPastTheAim(Start, Aim)", "Radius(1, 2)"]
