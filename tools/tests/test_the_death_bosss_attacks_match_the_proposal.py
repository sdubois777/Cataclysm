"""The Death boss's Sweep and Throw are the proposal's, and follow the walk-out rule.

WHY THIS EXISTS. `docs/Proposal_Death_Cataclysm_Boss.md`, rows 1 and 2 of the attack table:
- the Sweep, its ordinary attack, a blow every 3 s: a half circle 4.7 m out, 300%, warned 1.5 s (Dread Cleave, 2.5 s after
  each blow and warned 1.1 s, until The Cursed Abomination took this fight on 2027-01-01);
- the Throw (Soulfall until then), every 10 s from its second phase on: three circles in a row, 3 m in radius, their centres 6 m apart, the middle one under the player,
  300% each, each left as open-grave ground for 10 s, warned 1.1 s.
The coordinating session accepted the plan and its judgements on 2026-12-10. The walk-out rule is the Psyker's of
2026-12-05: an area the player walks out of is no wider than 5.92 m/s x (warning - 0.3 s). The rule is
`FCataclysmDeathBossAttacks`.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests never run on a pull
request. Reading the source as text does, and the walk-out arithmetic is worked out again here from the Psyker's own
constants, independently of the static_asserts that hold it in C++.

WHAT IS NOT: whether the sweep and the burst land where their markers were drawn, in play. The automation tests
`Cataclysm.DeathGraveyard.` and `Cataclysm.BossFloor.` check that.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
MOVES_H = SOURCE / "Character" / "CataclysmAbominationMoves.h"
BODY_H = SOURCE / "Character" / "CataclysmAbominationBody.h"
PSYKER_H = SOURCE / "Character" / "CataclysmPsykerCharacter.h"
GATEKEEPER_H = SOURCE / "Character" / "CataclysmGatekeeperCharacter.h"
GRAVE_CPP = SOURCE / "Character" / "CataclysmGraveGatekeeperCharacter.cpp"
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


def constant(text: str, name: str) -> float:
    match = re.search(rf"static constexpr (?:float|int32) {name} = (-?[0-9.]+)f?;", text)
    assert match, f"no longer states {name}"
    return float(match.group(1))


def attack(name: str) -> float:
    """A constant of `FCataclysmDeathBossAttacks`' own body."""
    return constant(braced(code(RULE_H), "struct CATACLYSM_API FCataclysmDeathBossAttacks"), name)


def moves(name: str) -> tuple[float, float]:
    """A movement's length and its blow, from the table of the boss's movements."""
    match = re.search(rf'FMove {name}\{{TEXT\("\w+"\), ([0-9.]+)f(?:, ([0-9.]+)f)?', code(MOVES_H))
    assert match, f"no longer has the movement {name}"
    return float(match.group(1)), float(match.group(2) or 0.0)


def test_the_proposal_still_says_what_the_code_was_built_from():
    text = PROPOSAL.read_text(encoding="utf-8")
    for said in ("one blow every 3 s while the player is in reach: one arm across a half circle 4.7 m out, 300%",
                 "The half-circle marker, 1.5 s", "2.4 each, the blow at 1.5",
                 "three places in a row, each 3 m in radius, their centres 6 m apart, the middle one under the player",
                 "300% each. Each stays open-grave ground for 10 s", "Three circles, 1.1 s", "Up_Throw 2.0, landing at 1.1",
                 "**It throws only on its feet**"):
        assert said in text, f"the proposal no longer says {said!r}; the code was built from it"


def test_the_sweeps_figures_are_the_proposals():
    assert attack("CleaveRadiusCm") == 470.0
    assert attack("CleaveAngleDegrees") == 180.0
    assert attack("CleaveDamagePercent") == 300.0
    assert "CleaveWarningSeconds = FCataclysmAbominationMoves::CreepSweepRight.BlowSeconds;" in code(RULE_H)
    for sweep in ("CreepSweepRight", "CreepSweepLeft", "UpSweepRight", "UpSweepLeft"):
        assert moves(sweep) == (2.4, 1.5)
    # 3 s FROM ONE BLOW TO THE NEXT: the brain waits from a blow to the next warning.
    body = code(BODY_H)
    assert constant(body, "SweepEverySeconds") == 3.0
    assert "return SweepEverySeconds - Moves::CreepSweepRight.BlowSeconds;" in body


def test_the_throws_figures_are_the_proposals():
    assert attack("SoulfallCircles") == 3
    assert attack("SoulfallRadiusCm") == 300.0
    assert attack("SoulfallSpacingCm") == 600.0
    assert attack("SoulfallDamagePercent") == 300.0
    assert attack("SoulfallCooldownSeconds") == 10.0
    assert attack("SoulfallGroundSeconds") == 10.0
    assert moves("UpThrow") == (2.0, 1.1)
    kit = braced(code(GRAVE_CPP), "TArray<FCataclysmEnemyAbility> ACataclysmGraveGatekeeperCharacter::EnemyAbilities() const")
    assert "Soulfall.Phase = 2;" in kit, "it throws only upright, and it rises at 70%"


def test_both_follow_the_psykers_walk_out_rule():
    psyker = code(PSYKER_H)
    speed_m = constant(psyker, "WalkOutSpeedCmPerSecond") / 100.0
    reaction = constant(psyker, "WalkOutReactionSeconds")
    warning = constant(psyker, "WalkOutWarningSeconds")
    assert (speed_m, reaction, warning) == (5.92, 0.3, 1.1), "the walk-out rule's figures have moved"
    allowed_cm = speed_m * (attack("WarningSeconds") - reaction) * 100.0
    assert attack("WarningSeconds") == warning
    assert attack("CleaveRadiusCm") <= allowed_cm, "the half circle is warned 1.5 s, longer than this asks"
    assert attack("SoulfallRadiusCm") <= allowed_cm


def test_each_movement_lands_with_its_warning_so_it_plays_at_its_made_speed():
    for move in ("UpThrow", "UpArmIn", "CreepArmIn"):
        seconds, blow = moves(move)
        assert blow == attack("WarningSeconds") < seconds


def test_the_floor_gatekeepers_attacks_are_unchanged():
    """The control: the plain Gatekeeper, on every other floor and in War's arena, keeps its own two."""
    floor = code(GATEKEEPER_H)
    assert constant(floor, "DreadCleaveRadiusCm") == 200.0
    assert constant(floor, "DreadCleaveAngleDegrees") == 120.0
    assert constant(floor, "DreadCleaveDamagePercent") == 100.0
    assert constant(floor, "DesignedAttackIntervalSeconds") == 3.0
    assert constant(floor, "SoulfallDamagePercent") == 150.0
    assert constant(floor, "SoulfallGroundPercent") == 10.0


def test_the_death_soulfalls_ground_is_priced_as_an_open_grave():
    """D9, ruled 2026-12-10: 40% of the boss's weapon damage a second, four times the floor Soulfall's 10%."""
    body = braced(code(GRAVE_CPP), "void ACataclysmGraveGatekeeperCharacter::StrikeWithSoulfall()")
    assert "FCataclysmOpenGrave::HitShareOfTheBossPerSecond" in body
    assert "Attacks::SoulfallGroundSeconds" in body
