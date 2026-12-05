"""The Cataclysm dungeon as boss arenas, as the simulation ships it -- issue #3037.

    python analyse_boss_room.py
    CATACLYSM_BOSS_ROOM_TRIALS=1000 python analyse_boss_room.py   # the size the proposal quotes
    CATACLYSM_BOSS_ROOM_FINAL_RISK=27 python analyse_boss_room.py # another final-arena M

WHAT IT IS. A report of the boss arenas the engine fights since slice S1 of
issue #3037: the no-tree tier 1 win rate, the invested Explorer's ladder by
tier, and the death chance at each tier's ceiling. UNTIL S1 THIS SCRIPT WAS THE
MODEL ITSELF, laid over the engine by replacing three `Simulation` methods and
comparing that with the floor-by-floor fight the engine then had. The engine
now carries the model (`combat.arena_death_chance`,
`Simulation.arena_contributions`), so there is nothing left to lay over it and
no floor-by-floor fight to compare with; that comparison is in git history and
in `docs/Proposal_Cataclysm_Boss_Room.md`.

THE FIGHT. One arena per active Cataclysm. The last holds a Cataclysm Boss, the
others a Boss, each scored as the last floor of a `arena_reference_floors`-deep
Cataclysm dungeon. An arena's death chance is

    min(0.95, per_floor_risk x M x (D - 1)),   D = damage_multiplier(overwhelm) x G ** contributions

M is `final_arena_risk` for the last arena and `earlier_arena_risk` for the
others; G is `contribution_growth`. All four are `TuningConfig` fields.

THE CONTRIBUTIONS. The earned boss takes one per ordinary dungeon defeated, on
the arena of the Cataclysm that sent it; the Last Stand takes the old floor
terms as contributions, limited by tier, spread evenly. `room_death` below, the
ceiling column's figure, spreads its contributions evenly, which is what the
2026-12-02 tuning measured with.

WHAT IT CANNOT TELL APART. Which statistic a contribution raises: health,
damage, attack speed and armour are all the same G here.
"""

from __future__ import annotations

import os
from dataclasses import replace

from cataclysm_sim import combat, policies, scoring
from cataclysm_sim.config import (
    TREE_EXPLORER_AS_DESIGNED,
    SurgeMode,
    TuningConfig,
)
from cataclysm_sim.engine import Simulation

TRIALS = int(os.environ.get("CATACLYSM_BOSS_ROOM_TRIALS", "1"))
SHIPPED = TuningConfig()

#: The last arena's risk constant: the engine's, 30 since the coordinating
#: session's ruling of 2026-12-04, unless `CATACLYSM_BOSS_ROOM_FINAL_RISK` sets
#: another, so two values can be measured without editing anything.
FINAL_ARENA_RISK = float(os.environ.get("CATACLYSM_BOSS_ROOM_FINAL_RISK",
                                        str(SHIPPED.final_arena_risk)))


def with_final_risk(cfg: TuningConfig) -> TuningConfig:
    """`cfg` with this run's last-arena constant."""
    return replace(cfg, final_arena_risk=FINAL_ARENA_RISK)


def room_death(power: float, tier: int, arenas: int, contributions: float) -> float:
    """The chance of dying somewhere in `arenas` arenas holding `contributions`
    between them, spread evenly, for a player of `power` at `tier`: the
    engine's `combat.arena_death_chance` at this run's constants."""
    cfg = with_final_risk(SHIPPED)
    return combat.arena_death_chance(
        player_power=power, tier=tier,
        contributions_by_arena=[contributions / arenas] * arenas,
        final_risk=cfg.final_arena_risk, earlier_risk=cfg.earlier_arena_risk(tier),
        per_floor_risk=cfg.per_floor_risk, reference_floors=cfg.arena_reference_floors,
        growth=cfg.contribution_growth, rate=cfg.overwhelm_rate, cap=cfg.overwhelm_cap)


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
    cfg = with_final_risk(cfg)
    results = [Simulation(cfg, seed=s).run(policy) for s in range(trials)]
    return (sum(r.won for r in results) / trials,
            sum(r.won and r.last_stand for r in results) / trials)


def ladder(trials: int) -> dict[int, tuple[float, float]]:
    """By tier: won, and the share won in a campaign that had a Last Stand."""
    return {tier: won_and_through_last_stand(explorer_world(tier),
                                             policies.chase_quests, trials)
            for tier in range(1, 9)}


def no_tree_tier_one(trials: int) -> float:
    """The setting the owner's "Keep today's win rate" was shown on: tier 1, no
    empire tree, `triage`, simulation defaults."""
    return won_and_through_last_stand(replace(TuningConfig(), tier=1),
                                      policies.triage, trials)[0]


CEILING = {tier: room_death(scoring.PLAYER_MAX_SCORES[tier], tier, tier,
                            9 if tier == 1 else 4)
           for tier in range(1, 9)}

print("THE CATACLYSM DUNGEON AS BOSS ARENAS, AS SHIPPED -- issue #3037")
print(f"  final arena {FINAL_ARENA_RISK}, earlier arenas by tier "
      f"{SHIPPED.earlier_arena_risk_by_tier}, "
      f"+{SHIPPED.contribution_growth - 1:.0%} danger a contribution")
print("\n   tier  arenas  earlier-arena risk  Last Stand limit  death at the ceiling")
for t in range(1, 9):
    limit = SHIPPED.last_stand_contribution_limit(t)
    print(f"   {t:4}  {t:6}  {SHIPPED.earlier_arena_risk(t):18.1f}  "
          f"{'none' if limit is None else limit:>16}  {CEILING[t]:19.1%}")
print("   (the ceiling column: a player at the tier's maximum Power Score, 9 contributions"
      " at tier 1 and 4 above, spread evenly)")
if TRIALS < 300:
    print(f"\n  *** {TRIALS} CAMPAIGNS A TIER IS A SMOKE TEST AND EVERY SHARE BELOW IS NOISE. ***")
    print("  Set CATACLYSM_BOSS_ROOM_TRIALS=1000 for the size the proposal quotes.")
NO_TREE = no_tree_tier_one(TRIALS)
print("\n  won, tier 1, no empire tree, triage, simulation defaults:")
print(f"   {NO_TREE:5.1%}")
LADDER = ladder(TRIALS)
print("\n  won, fully invested Explorer, chase_quests, bottom of the tier:")
print("   tier   won     of which with a Last Stand")
for tier, (won, won_ls) in LADDER.items():
    print(f"   {tier:4}   {won:5.1%}   {won_ls:5.1%}")
FALLS = all(LADDER[t][0] > LADDER[t + 1][0] for t in range(1, 8))
print(f"\n  wins fall at every step from tier 1 to tier 8: {'yes' if FALLS else 'NO'}")
