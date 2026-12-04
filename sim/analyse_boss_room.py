"""The Cataclysm dungeon as boss arenas, against today's 100-150 floors -- issue #3037.

    python analyse_boss_room.py
    CATACLYSM_BOSS_ROOM_TRIALS=1000 python analyse_boss_room.py   # the size the proposal quotes
    CATACLYSM_BOSS_ROOM_FINAL_RISK=27 python analyse_boss_room.py # another final-arena M

WHAT IT IS. A model of the proposal in `docs/Proposal_Cataclysm_Boss_Room.md`,
laid over the shipped simulation without changing it: for a Cataclysm-type
dungeon (the earned boss dungeon and the Last Stand) the death chance and the
walk are replaced, and nothing else is. Everything outside the final fight --
surges, cities, clears, the power curve -- is the shipped engine.

THE FIGHT. One arena per active Cataclysm. The last holds a Cataclysm Boss, the
others a Boss, each scored as the last floor of a 125-floor Cataclysm dungeon
(`REFERENCE_FLOORS`). An arena's death chance is

    min(0.95, 0.01 x M x (D - 1)),   D = damage_multiplier(overwhelm) x G ** contributions

where `damage_multiplier(overwhelm)` is today's boss term in `combat.death_chance`
and `G` is the danger one contribution adds. M is `FINAL_ARENA_RISK` for the last
arena and `EARLIER_ARENA_RISK` for the others. The contributions are spread
evenly over the arenas. The walk is one day per arena.

THE CONTRIBUTIONS. The earned boss takes one per ordinary dungeon defeated
(`Simulation.basic_cleared`). The Last Stand takes today's floor terms as
contributions at the same counts -- 25, plus 5 per dungeon absorbed, plus 4 per
city fallen -- limited by tier (`LAST_STAND_LIMIT`), with today's power increase
per fallen city unchanged.

WHAT IT CANNOT TELL APART. Which statistic a contribution raises: health, damage,
attack speed and armour are all the same `G` here. These are figures for the
size of the fight, not for the sub-type table.

THE CONSTANTS WERE TUNED ON 2026-12-02 against the owner's two rulings: "Keep
today's win rate" at tier 1 (the no-tree player under `triage`, about 40%), and
"Wins fall every tier" with a few percent at tier 8 (2026-10-30) for the fully
invested Explorer under `chase_quests` at the bottom of each tier. The table the
tuning chose from is in the proposal document.
"""

from __future__ import annotations

import contextlib
import os
from dataclasses import replace

from cataclysm_sim import combat, policies, scoring
from cataclysm_sim.config import (
    TREE_EXPLORER_AS_DESIGNED,
    DungeonType,
    SurgeMode,
    TuningConfig,
)
from cataclysm_sim.engine import Simulation

TRIALS = int(os.environ.get("CATACLYSM_BOSS_ROOM_TRIALS", "1"))

#: The last arena's risk constant, at every tier. 30, ruled by the coordinating
#: session on 2026-12-04 after 27 and 30 were both measured on development at
#: ad2175131 (1,000 campaigns each): 30 keeps the no-tree tier 1 win rate at
#: 31.5% against today's 29.8%, 27 raised it to 35.0%, and wins fall at every
#: tier with either. `CATACLYSM_BOSS_ROOM_FINAL_RISK` sets another, so two
#: values can be measured on the same engine without editing this file.
FINAL_ARENA_RISK = float(os.environ.get("CATACLYSM_BOSS_ROOM_FINAL_RISK", "30"))
#: The earlier arenas' risk constant, by tier. Tier 2 has one earlier arena and
#: needs it harder for tier 2 to sit clearly below tier 1; 15 serves tiers 3 to
#: 8. Tier 1 has no earlier arena. A measured table, as the Last Stand's floor
#: limits were.
EARLIER_ARENA_RISK = {2: 25.0, 3: 15.0, 4: 15.0, 5: 15.0, 6: 15.0, 7: 15.0, 8: 15.0}
#: The danger one contribution adds: +2%.
CONTRIBUTION_GROWTH = 1.02
#: Each arena's boss is scored as this deep a Cataclysm dungeon's last floor.
REFERENCE_FLOORS = 125
#: The Last Stand's contribution limit by tier. Tiers 2 to 4 are the old floor
#: limit less 100; tiers 5 to 8 are half of that, measured to give the old
#: ladder back. Tier 1 has none, as it had no floor limit.
LAST_STAND_LIMIT = {2: 10, 3: 20, 4: 25, 5: 28, 6: 44, 7: 60, 8: 75}


def arena_risk(power: float, tier: int, rarity: str, contributions: float,
               risk: float, power_scale: float = 1.0) -> float:
    """One arena's death chance; see the module docstring."""
    cfg = TuningConfig()
    boss = scoring.enemy_scores(tier, "Cataclysm", "None", REFERENCE_FLOORS,
                                REFERENCE_FLOORS, 0.0)[rarity]
    ow = combat.overwhelm(power / power_scale, boss, scoring.tier_width(tier),
                          cfg.overwhelm_rate, cfg.overwhelm_cap)
    danger = combat.damage_multiplier(ow) * CONTRIBUTION_GROWTH ** contributions
    return min(0.95, max(0.0, 0.01 * risk * (danger - 1.0)))


def room_death(power: float, tier: int, arenas: int, contributions: float,
               power_scale: float = 1.0) -> float:
    """The chance of dying somewhere in the arenas, fought in order."""
    survive = 1.0
    each = contributions / arenas
    for i in range(arenas):
        last = i == arenas - 1
        survive *= 1.0 - arena_risk(
            power, tier, "Cataclysm Boss" if last else "Boss", each,
            FINAL_ARENA_RISK if last else EARLIER_ARENA_RISK.get(tier, 0.0),
            power_scale)
    return 1.0 - survive


@contextlib.contextmanager
def boss_rooms():
    """The shipped `Simulation` with the boss-room fight, restored on exit."""
    saved = (Simulation.death_chance, Simulation._deepen_cataclysm,
             Simulation._open_last_stand)
    death_chance, deepen, open_last_stand = saved

    def arenas(sim) -> int:
        return max(1, len(sim.active_types))

    def room_death_chance(sim, d):
        if d.dtype is not DungeonType.CATACLYSM:
            return death_chance(sim, d)
        contributions = getattr(d, "contributions", sim.basic_cleared)
        power = sim.power + sim.cfg.content_relief() * sim.tier_width * d.power_scale
        return room_death(power, sim.cfg.tier, arenas(sim), contributions,
                          d.power_scale)

    def room_deepen(sim):
        deepen(sim)
        if sim.cataclysm is not None:
            sim.cataclysm.run_days = arenas(sim)

    def room_last_stand(sim):
        absorbed = sum(1 for x in sim.dungeons.values()
                       if x.dtype is not DungeonType.CATACLYSM
                       and (sim.current is None or x.did != sim.current.did))
        fallen = len(sim.empire.fallen_cities())
        open_last_stand(sim)
        d = sim.last_stand
        if d is None:
            return
        n = 25 + 5 * absorbed + 4 * fallen
        limit = LAST_STAND_LIMIT.get(sim.cfg.tier)
        d.contributions = n if limit is None else min(n, limit)
        d.run_days = arenas(sim)

    Simulation.death_chance = room_death_chance
    Simulation._deepen_cataclysm = room_deepen
    Simulation._open_last_stand = room_last_stand
    try:
        yield
    finally:
        (Simulation.death_chance, Simulation._deepen_cataclysm,
         Simulation._open_last_stand) = saved


def explorer_world(tier: int) -> TuningConfig:
    """The 2026-10-30 ladder's world: `analyse_surge_cadence.py`'s `base_config`
    at the shipped cadence, the Explorer as designed, the bottom of the tier."""
    t = TuningConfig()
    return replace(t, tier=tier, surge_mode=SurgeMode.STATIC, resolve_floor_ratio=2.0,
                   surge_interval_days=float(t.surge_interval_days),
                   surge_dungeon_count=t.surge_dungeon_count,
                   surge_count_max=t.surge_count_max,
                   surge_opening_count=t.surge_opening_count,
                   dungeon_power_escalation_per_100_days=0.10,
                   craft_days=12, craft_power_gain_frac=0.04,
                   power_start_frac=0.0).with_tree(TREE_EXPLORER_AS_DESIGNED)


def won_and_through_last_stand(cfg: TuningConfig, policy, trials: int) -> tuple[float, float]:
    """The won share, and the share won in a campaign that had a Last Stand."""
    results = [Simulation(cfg, seed=s).run(policy) for s in range(trials)]
    return (sum(r.won for r in results) / trials,
            sum(r.won and r.last_stand for r in results) / trials)


def won(cfg: TuningConfig, policy, trials: int) -> float:
    return won_and_through_last_stand(cfg, policy, trials)[0]


def ladder(trials: int) -> dict[int, tuple[float, float, float, float]]:
    """By tier, on the same seeds: won today, won with the boss rooms, and of each
    the share won in a campaign that had a Last Stand."""
    rows = {}
    for tier in range(1, 9):
        cfg = explorer_world(tier)
        today, today_ls = won_and_through_last_stand(cfg, policies.chase_quests, trials)
        with boss_rooms():
            rooms, rooms_ls = won_and_through_last_stand(cfg, policies.chase_quests, trials)
        rows[tier] = (today, rooms, today_ls, rooms_ls)
    return rows


def no_tree_tier_one(trials: int) -> tuple[float, float]:
    """The setting the owner's "Keep today's win rate" was shown on: tier 1, no
    empire tree, `triage`, simulation defaults. Won today and with the boss rooms."""
    cfg = replace(TuningConfig(), tier=1)
    today = won(cfg, policies.triage, trials)
    with boss_rooms():
        rooms = won(cfg, policies.triage, trials)
    return today, rooms


CEILING = {tier: room_death(scoring.PLAYER_MAX_SCORES[tier], tier, tier,
                            9 if tier == 1 else 4)
           for tier in range(1, 9)}

print("THE CATACLYSM DUNGEON AS BOSS ARENAS -- issue #3037")
print(f"  final arena {FINAL_ARENA_RISK}, earlier arenas by tier {EARLIER_ARENA_RISK}, "
      f"+{CONTRIBUTION_GROWTH - 1:.0%} danger a contribution")
print("\n   tier  arenas  earlier-arena risk  Last Stand limit  death at the ceiling")
for t in range(1, 9):
    limit = LAST_STAND_LIMIT.get(t)
    print(f"   {t:4}  {t:6}  {EARLIER_ARENA_RISK.get(t, 0.0):18.1f}  "
          f"{'none' if limit is None else limit:>16}  {CEILING[t]:19.1%}")
print("   (the ceiling column: a player at the tier's maximum Power Score, 9 contributions"
      " at tier 1 and 4 above, the earned boss)")
if TRIALS < 300:
    print(f"\n  *** {TRIALS} CAMPAIGNS A TIER IS A SMOKE TEST AND EVERY SHARE BELOW IS NOISE. ***")
    print("  Set CATACLYSM_BOSS_ROOM_TRIALS=1000 for the size the proposal quotes.")
NO_TREE = no_tree_tier_one(TRIALS)
print("\n  won, tier 1, no empire tree, triage, simulation defaults:")
print(f"   today {NO_TREE[0]:5.1%}   boss rooms {NO_TREE[1]:5.1%}")
LADDER = ladder(TRIALS)
print("\n  won, fully invested Explorer, chase_quests, bottom of the tier:")
print("   tier   today   boss rooms   of which with a Last Stand (today / rooms)")
for tier, (today, rooms, today_ls, rooms_ls) in LADDER.items():
    print(f"   {tier:4}   {today:5.1%}   {rooms:10.1%}   {today_ls:5.1%} / {rooms_ls:5.1%}")
FALLS = all(LADDER[t][1] > LADDER[t + 1][1] for t in range(1, 8))
print(f"\n  boss-room wins fall at every step from tier 1 to tier 8: {'yes' if FALLS else 'NO'}")
