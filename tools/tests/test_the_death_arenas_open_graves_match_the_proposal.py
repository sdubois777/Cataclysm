"""The Death arena's open graves and the Risen's glow and climb are the proposal's. Slice 3c of the Death boss.

WHY THIS EXISTS. `docs/Proposal_Death_Cataclysm_Boss.md`:
- "The graves" row of the room table: an open grave is a round patch of ground 3 m in radius, its centre 2.5 m from the
  headstone towards the bier, dealing 40% of a hit each second;
- the Risen's row of the attack table: the open grave glows for 1.0 s before a Risen climbs out, which takes 1.5 s;
- the way in from the gate: the graves leave at least 3 m clear on the centre line, from the gate to within 5 m of the
  bier.
The coordinating session ruled the slice's judgements on 2026-12-10, among them that "3 m clear" is a gap's width (G1).
The rule is `FCataclysmOpenGrave`.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests never run on a pull
request. Reading the source as text does, and the way in is worked out again here from the headstone places, independently
of the C++ that works it out.

WHAT IS NOT: whether a grave opens, hurts and raises a climbing Risen in play. The automation tests
`Cataclysm.DeathGraveyard.` and `Cataclysm.BossFloor.` check that.
"""

from __future__ import annotations

import math
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
GAME_MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
GATHER = SOURCE / "Save" / "CataclysmSaveGather.cpp"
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


def figure(struct: str, name: str) -> float:
    """A float constant of one struct's own body: the structs beside it have constants of the same names."""
    body = braced(code(RULE_H), f"struct CATACLYSM_API {struct}")
    match = re.search(rf"static constexpr float {name} = (-?[0-9.]+)f?;", body)
    assert match, f"{struct} no longer states float {name}"
    return float(match.group(1))


def proposal() -> str:
    return PROPOSAL.read_text(encoding="utf-8")


def test_the_proposal_still_says_what_the_code_was_built_from():
    text = proposal()
    for said in ("An **open grave** is a round patch of ground 3 m in", "its centre 2.5 m from the headstone towards the bier",
                 "It deals 40% of a hit each second to a player standing in it",
                 "The open grave glows for 1.0 s before a Risen climbs out, which takes 1.5 s",
                 "leave at least 3 m"):
        assert said in text, f"the proposal no longer says {said!r}; the code was built from it"


def test_the_graves_figures_are_the_proposals():
    assert figure("FCataclysmOpenGrave", "RadiusCm") == 300.0
    assert figure("FCataclysmOpenGrave", "HitShareOfTheBossPerSecond") == 0.40
    assert figure("FCataclysmOpenGrave", "GlowSeconds") == 1.0
    assert figure("FCataclysmOpenGrave", "ClimbSeconds") == 1.5
    assert figure("FCataclysmOpenGrave", "WayInCm") == 300.0
    assert figure("FCataclysmOpenGrave", "WayInEndsShortOfTheBierCm") == 500.0
    assert figure("FCataclysmGraveRisen", "GraveFromTheHeadstoneCm") == 250.0


def test_every_grave_open_leaves_the_way_in_three_metres_wide():
    """The worst of every draw: all 24 graves open, read on the centre line every 5 cm from the gate's end."""
    radius = figure("FCataclysmOpenGrave", "RadiusCm")
    out = figure("FCataclysmGraveRisen", "GraveFromTheHeadstoneCm")
    places = [(along * a, across * b) for along in (300, 900, 1500) for across in (600, 1200)
              for a in (1, -1) for b in (1, -1)]
    graves = [(x - x / math.hypot(x, y) * out, y - y / math.hypot(x, y) * out) for x, y in places]
    narrowest = math.inf
    x = min(gx - radius for gx, _ in graves)
    while x <= -figure("FCataclysmOpenGrave", "WayInEndsShortOfTheBierCm"):
        above, below = math.inf, -math.inf
        for gx, gy in graves:
            if abs(x - gx) >= radius:
                continue
            half = math.sqrt(radius * radius - (x - gx) ** 2)
            assert not gy - half <= 0.0 <= gy + half, f"a grave crosses the centre line at x {x}"
            if gy > 0:
                above = min(above, gy - half)
            else:
                below = max(below, gy + half)
        if above < math.inf and below > -math.inf:
            narrowest = min(narrowest, above - below)
        x += 5.0
    assert narrowest >= figure("FCataclysmOpenGrave", "WayInCm"), f"the way in is {narrowest:.1f} cm"
    assert abs(narrowest - 322.67) < 0.5, f"the way in is {narrowest:.2f} cm, not the 3.22 m DECISIONS states"


def test_a_raised_risen_climbs_and_a_save_records_where_it_will_stand():
    raise_ = braced(code(GAME_MODE), "ACataclysmDungeonGameMode::RaiseFromTheGrave(")
    assert "Risen->BeginTheClimb(" in raise_, "a raised Risen no longer climbs out"
    gather = braced(code(GATHER), "FCataclysmSaveGather::CreatureFrom(")
    assert "Creature.LocationToSave()" in gather, "a save no longer records a climbing Risen where it will stand"
