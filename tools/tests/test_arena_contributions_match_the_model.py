"""The game's arena boss grows by the same 2% a contribution that the simulation scores it at. Issue #3037, slice S4.

`sim/cataclysm_sim/config.py` `contribution_growth` is what the simulation multiplies an arena's danger by for each
contribution, and the constants beside it were measured with it. `FCataclysmArenaBossStrength::Growth` in
`game/Source/Cataclysm/Dungeon/CataclysmArenaBossStrength.h` is what the game multiplies an Elite boss's health, a
Sacrificial boss's damage and a Timed boss's attack speed by. If either moves alone, the game's fight is no longer the one
the simulation balanced.

The other figures of that header -- Siege's 4%, the 1% of a contribution with no sub-type, and the 4 of Horde and
Volatile -- have no counterpart in the simulation, which scores every contribution at the one growth, so nothing here
pins them; `Cataclysm.ArenaContributions.` holds what they do.
"""

import re
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
CONFIG = REPO / "sim" / "cataclysm_sim" / "config.py"
HEADER = REPO / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmArenaBossStrength.h"


def _model_growth() -> float:
    match = re.search(r"^\s*contribution_growth:\s*float\s*=\s*([0-9.]+)\s*$", CONFIG.read_text(encoding="utf-8"),
                      re.MULTILINE)
    assert match is not None, f"{CONFIG} no longer declares `contribution_growth: float = <number>`."
    return float(match.group(1))


def _game_constant(name: str) -> float:
    match = re.search(rf"static\s+constexpr\s+float\s+{name}\s*=\s*([0-9.]+)f\s*;",
                      HEADER.read_text(encoding="utf-8"))
    assert match is not None, f"{HEADER} no longer declares `static constexpr float {name} = <number>f;`."
    return float(match.group(1))


def test_the_games_growth_per_contribution_is_the_simulations():
    assert _game_constant("Growth") == _model_growth(), (
        "The game grows an arena boss by a different factor per contribution than the simulation scores it at. Change "
        "both together and re-measure the arena constants (`sim/analyse_boss_room.py`).")


def test_the_reader_finds_the_constant_it_is_asked_for_and_no_other():
    """CONTROL: the two readers return the figures they name, so a pass above is a comparison and not two misreads."""
    assert _model_growth() == 1.02
    assert _game_constant("SiegeArmourGrowth") == 1.04
    assert _game_constant("NoSubTypeGrowth") == 1.01
