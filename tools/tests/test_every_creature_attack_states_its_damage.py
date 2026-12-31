"""Each ability in a creature's `EnemyAbilities()` states what one of its blows deals, or is named here as no attack.

WHY. Broken Mind of the Avatar of Madness (2026-12-22) has a Boss' next attack strike the Boss itself "for three times its
damage", so the game reads `FCataclysmEnemyAbility::DamagePercent`. An attack that forgot it would never strike its owner, and
nothing in play would say why.
"""

from __future__ import annotations

import pathlib
import re

CHARACTERS = pathlib.Path(__file__).resolve().parents[2] / "game" / "Source" / "Cataclysm" / "Character"

#: The abilities that deal no damage of their own: (file, the variable that builds it).
NO_ATTACK: dict[tuple[str, str], str] = {
    ("CataclysmGatekeeperCharacter", "Call"): "Call the Damned summons",
    ("CataclysmLichCharacter", "Raise"): "Raise the Fallen summons",
    ("CataclysmSplintererCharacter", "Step"): "Step Through takes it away and hurts nobody",
    ("CataclysmSuccubusCharacter", "Wither"): "Wither the Living lays a curse",
    ("CataclysmWarlordCharacter", "Deflect"): "Deflect guards",
}


def abilities() -> dict[tuple[str, str], bool]:
    """Every ability built in an `EnemyAbilities()` body, and whether its damage is stated there."""
    found = {}
    for path in sorted(CHARACTERS.glob("*Character.cpp")):
        body = re.search(r"::EnemyAbilities\(\) const\n\{(.*?)\n\}", path.read_text(encoding="utf-8"), re.S)
        for variable in re.findall(r"\b(\w+)\.Name = ", body.group(1)) if body else ():
            found[path.stem, variable] = bool(re.search(rf"\b{variable}\.DamagePercent = ", body.group(1)))
    return found


def test_every_ability_states_its_damage_or_is_no_attack():
    found = abilities()
    assert len(found) >= 40, "CONTROL: the abilities of the creatures were found"
    assert {ability for ability, stated in found.items() if not stated} == set(NO_ATTACK)
