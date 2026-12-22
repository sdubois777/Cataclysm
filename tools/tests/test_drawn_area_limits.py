"""No skill may reach the size at which its drawing stops growing.

Two effects draw an area at the size it strikes: the strike arc, which every swing
and every area placed at the aim uses, and the ring on ground a skill leaves. Both
hold the size they are asked for under an upper limit, so that a mistyped row
cannot fill the level.

The strike arc's limit was 8 metres, set on 2026-08-22 when the widest designed
strike was 7. Rows written later passed it and nothing failed: on 2026-12-21
thirteen strikes reached further than they were drawn, Extinction's 15 metres the
widest. A player learns a skill's reach from its drawing.
"""

import csv
import re
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
ABILITIES = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"
SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

#: How many times its designed radius a skill may grow to before its drawing stops
#: growing. An area of effect bonus widens a radius by its whole percentage.
ROOM_TO_GROW = 4.0


def limit_in(header: str, name: str) -> float:
    """The limit `header` declares, in metres."""
    text = (ABILITIES / header).read_text(encoding="utf-8")
    found = re.findall(rf"static constexpr float {name} = ([0-9.]+)f;", text)
    assert len(found) == 1, f"{header} declares {name} {len(found)} times"
    return float(found[0])


def radii_of(key: str) -> dict[str, float]:
    """Each skill's `key` in metres, by the skill's row name."""
    with SKILLS.open(encoding="utf-8-sig", newline="") as handle:
        rows = list(csv.DictReader(handle))
    found = {}
    for row in rows:
        pairs = (part.partition("=") for part in row["ShapeParams"].split(";"))
        stated = {name.strip(): value.strip() for name, _, value in pairs}
        if key in stated:
            found[row["Name"]] = float(stated[key])
    return found


@pytest.mark.parametrize(
    ("header", "key"),
    [
        ("CataclysmStrikeEffect.h", "Radius"),
        ("CataclysmGroundEffect.h", "GroundRadius"),
    ],
)
def test_no_skill_reaches_the_size_its_drawing_stops_at(header, key):
    radii = radii_of(key)
    assert len(radii) >= 20, f"only {len(radii)} skills state {key}: the reader is broken"

    widest_allowed = limit_in(header, "MaximumScale") / ROOM_TO_GROW
    too_wide = {name: metres for name, metres in radii.items() if metres > widest_allowed}
    assert not too_wide, (
        f"{header} stops drawing at {widest_allowed * ROOM_TO_GROW:g} metres, and these "
        f"skills come within {ROOM_TO_GROW:g} times of it: {too_wide}"
    )


def test_a_strike_is_never_drawn_wider_than_it_reaches():
    """The lower limit: a strike narrower than it would be drawn wider than it reaches."""
    with SKILLS.open(encoding="utf-8-sig", newline="") as handle:
        strikes = {row["Name"] for row in csv.DictReader(handle) if row["Shape"] == "Strike"}
    narrowest = min(
        metres for name, metres in radii_of("Radius").items() if name in strikes
    )
    assert narrowest >= limit_in("CataclysmStrikeEffect.h", "MinimumScale")
