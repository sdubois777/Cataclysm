"""The Death boss's Soul shards are the proposal's, and only the boss's own direct blows knock them out. Slice 3b.

WHY THIS EXISTS. `docs/Proposal_Death_Cataclysm_Boss.md`, row 5 of the attack table: a shard leaves the player and
lands 6 m away, towards the bier; it lies for 3 s; it then flies to the Gatekeeper at 10 m a second and becomes a Soul;
the player takes it back by coming within 1.5 m of it, lying or flying. The coordinating session accepted slice 3b on
2026-12-10 and ruled that a blow counts when the boss is its attacker, it lands on a player, and it was neither evaded nor
a damage-over-time tick, so a Risen's blow knocks none out. The rule is `FCataclysmSoulShard`; the shard is
`ACataclysmGraveSoulShard`.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests never run on a pull
request. Reading the source as text does, and the proposal's row is read beside it.

WHAT IS NOT: whether a shard is knocked out, flies and is taken in play. The automation tests
`Cataclysm.DeathGraveyard.` and `Cataclysm.BossFloor.` check that.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
BOSS_CPP = SOURCE / "Character" / "CataclysmGraveGatekeeperCharacter.cpp"
CONTROLLER = SOURCE / "Player" / "CataclysmPlayerController.cpp"
FLOOR_CONTENTS = SOURCE / "Dungeon" / "CataclysmFloorContents.cpp"
PROPOSAL = REPO_ROOT / "docs" / "Proposal_Death_Cataclysm_Boss.md"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def braced(text: str, opener: str) -> str:
    """The braces-matched block that follows the first `opener` in `text`."""
    start = text.find(opener)
    assert start != -1, f"no longer has {opener!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{opener!r} is not closed")


def figure(name: str) -> float:
    """A constant of `FCataclysmSoulShard`'s own body: the Harvest's struct beside it has constants too."""
    rule = braced(code(RULE_H), "struct CATACLYSM_API FCataclysmSoulShard")
    match = re.search(rf"static constexpr float {name} = (-?[0-9.]+)f?;", rule)
    assert match, f"FCataclysmSoulShard no longer states float {name}"
    return float(match.group(1))


def shard_row() -> str:
    rows = [line for line in PROPOSAL.read_text(encoding="utf-8").splitlines()
            if line.startswith("| 5 | **Soul shards**")]
    assert len(rows) == 1, f"the proposal has {len(rows)} Soul shard rows, expected 1"
    return rows[0]


def test_the_proposals_row_still_says_what_the_code_was_built_from():
    row = shard_row()
    for said in ("lands 6 m away, towards the bier", "It lies for 3 s", "flies to the Gatekeeper at 10 m a second",
                 "within 1.5 m of it, lying or flying", "One shard an attack"):
        assert said in row, f"the proposal's Soul shard row no longer says {said!r}; the code was built from it"


def test_the_shards_figures_are_the_proposals():
    assert figure("OutCm") == 600.0
    assert figure("LieSeconds") == 3.0
    assert figure("FlyCmPerSecond") == 1000.0
    assert figure("ReachCm") == 150.0
    assert figure("ArcSeconds") == 0.4


def test_only_the_bosss_own_landed_direct_blows_on_a_player_count():
    listener = braced(code(BOSS_CPP), "ACataclysmGraveGatekeeperCharacter::NoteABlowOnThePlayer(")
    for condition in ("Notice.Attacker != this", "Notice.bEvaded", "Notice.bDamageOverTime",
                      "Cast<ACataclysmPlayerCharacter>(Notice.Target)"):
        assert condition in listener, f"the boss's blow listener no longer tests {condition!r}"


def test_the_player_takes_shards_back_and_a_cleared_floor_destroys_them():
    assert "ACataclysmGraveSoulShard::TakeShardsNear(GetPawn())" in code(CONTROLLER), \
        "the player controller no longer takes shards back every frame"
    assert "FloorContentsDestroyEvery<ACataclysmGraveSoulShard>(World)" in code(FLOOR_CONTENTS), \
        "clearing the floor no longer destroys every shard"
