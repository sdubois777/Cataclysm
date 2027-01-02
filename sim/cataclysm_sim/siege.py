"""The siege weapons of War's Quest dungeon: how long one lasts and what its shots cost the player.

The owner, 2026-12-22: "on like the next 4 floors you have to go around and find
4 siege weapons on each floor". `docs/Cataclysm_GDD_v2.md`, World War, says the
rest. The game's copy is `FCataclysmSiege`
(`game/Source/Cataclysm/Dungeon/CataclysmSiege.h`), and
`tools/tests/test_wars_siege_in_the_model_and_in_the_game.py` compares the two.

    python -m cataclysm_sim.siege
"""
from __future__ import annotations

from dataclasses import dataclass

from . import enemy_stats as es
from . import fight
from . import player_damage as pd
from .config import TuningConfig

WEAPON_FLOORS = (4, 5, 6, 7)
WEAPONS_A_FLOOR = 4
RINGS = ("Outpost", "Bulwark", "Sanctuary", "Pillar")

#: How long the reference character of a tier strikes at one. The coordinating
#: session, 2027-01-01: 8 to 10 seconds.
SECONDS_ASKED = (8.0, 10.0)

#: A weapon's health as a share of the floor boss's (`GatekeeperHealth`), standing
#: at the Legendary rung, for tiers 1 to 8, on the first of the four weapon floors
#: and on the last; even steps between. Everything on a deeper floor has more
#: health, so the share falls for `seconds_to_destroy` to stay near 9.
HEALTH_SHARES_FIRST = (1.48, 0.81, 0.45, 0.36, 0.36, 0.38, 0.29, 0.22)
HEALTH_SHARES_LAST = (0.9, 0.6, 0.36, 0.3, 0.3, 0.33, 0.25, 0.19)


@dataclass(frozen=True)
class Shot:
    """One weapon's shot. `damage` is a share of an Elite's ordinary hit."""

    weapon: str
    radius_m: float
    warning_s: float
    pause_s: float
    damage: float
    pieces: int = 1
    burns_s: float = 0.0
    burn_a_second: float = 0.0


SHOTS = (
    Shot("bombard", 2.5, 1.3, 6.0, 1.50),
    Shot("catapult", 2.0, 1.5, 8.0, 1.00, pieces=3),
    Shot("trebuchet", 4.0, 2.2, 10.0, 2.20, burns_s=3.0, burn_a_second=0.20),
)

#: The stones of one catapult come down so long after one another.
SECONDS_BETWEEN_STONES = 0.35

#: The most of the player's life a second a player may lose who is caught by one
#: shot in `CAUGHT_BY_ONE_IN`.
MOST_LIFE_A_SECOND = 0.01
CAUGHT_BY_ONE_IN = 4


def health_share(tier: int, floor: int) -> float:
    """A weapon's share of the floor boss's health on one of the weapon floors."""
    first, last = HEALTH_SHARES_FIRST[tier - 1], HEALTH_SHARES_LAST[tier - 1]
    return first + (last - first) * (floor - WEAPON_FLOORS[0]) / (WEAPON_FLOORS[-1] - WEAPON_FLOORS[0])


def seconds_to_destroy(tier: int, floor: int, share: float | None = None, rarity: str = "Legendary") -> float:
    """How long the tier's reference character strikes at one. `share=1` at Common is a Rift's altar."""
    share = health_share(tier, floor) if share is None else share
    it = es.strength_on_floor(rarity, tier, "Quest", "Siege", TuningConfig().siege_floors, floor=floor, kind="Gatekeeper")
    return share * it.effective_health / (pd.damage_per_second(tier) * it.damage_taken_fraction())


def seconds_for_a_round(standing: tuple[Shot, ...]) -> float:
    """How long it takes until each of `standing` has fired once: one shot of the floor at a time, in turn, and none
    sooner than its own pause after its last."""
    busy = sum(shot.warning_s + SECONDS_BETWEEN_STONES * (shot.pieces - 1) for shot in standing)
    return max([busy] + [shot.warning_s + shot.pause_s for shot in standing])


def life_a_second(tier: int, floor: int, standing: tuple[Shot, ...], ring=es.DEFAULT_RING) -> float:
    """The share of the reference player's life that goes a second when one shot in four catches him. Of a catapult's
    three stones one: their circles do not overlap. Of the flames one second: he walks out of them."""
    player = fight._defender(fight.reference_player(tier), tier)
    elite = es.strength_on_floor("Elite", tier, "Quest", "Siege", TuningConfig().siege_floors, floor=floor, ring=ring)
    hits = sum(shot.damage + shot.burn_a_second * min(1.0, shot.burns_s) for shot in standing)
    hit = elite.average_damage_per_hit
    landed = sum(
        size * hit * fight._landed(size * hit, elite.damage_type, player)
        for shot in standing for size in (shot.damage, shot.burn_a_second) if size > 0.0)
    assert hits > 0.0
    return landed / CAUGHT_BY_ONE_IN / seconds_for_a_round(standing) / player.health


def four_weapons(twice: Shot) -> tuple[Shot, ...]:
    """A floor's four: each kind once and one of them twice."""
    return (*SHOTS, twice)


def report() -> str:
    lines = ["tier  altar s  weapon s (floors 4..7)  life a second, %, at worst on an Outpost, a Bulwark, a Sanctuary and the Pillar"]
    for tier in range(1, 9):
        ours = " ".join(f"{seconds_to_destroy(tier, floor):.1f}" for floor in WEAPON_FLOORS)
        worst = " / ".join(
            f"{100 * max(life_a_second(tier, floor, four_weapons(twice), ring) for floor in WEAPON_FLOORS for twice in SHOTS):.2f}"
            for ring in RINGS)
        lines.append(f"{tier:>4}  {seconds_to_destroy(tier, 4, 1.0, 'Common'):>7.1f}  {ours:>20}  {worst}")
    return "\n".join(lines)


if __name__ == "__main__":
    print(report())
