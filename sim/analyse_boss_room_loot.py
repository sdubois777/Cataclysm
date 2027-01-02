"""What the 100 to 150 floors of the Cataclysm dungeon drop today, and the hoard that replaces them -- issue #3037.

    cd sim && python analyse_boss_room_loot.py

WHY IT EXISTS. The owner ruled on 2026-12-02, "Bosses drop more (Rec.)": measure what the floors drop today and
propose boss drops that pay out about the same. Then "Fewer, better items": a hoard of a few items of the tier's best
droppable rarity, some of them guaranteed upgrades. `docs/Proposal_Cataclysm_Boss_Room.md` quoted a measurement made
with a scratch script that was never committed, so it could not be repeated. This is that measurement, committed.

EXPECTED VALUES, NOT SAMPLES. Every figure is a count times a share from the simulation's own tables, so the report is
the same on every run and a test can pin it.

WHAT IS MEASURED, AND FROM WHAT:

  - the creatures a floor holds: `CREATURES_PER_FLOOR`, the design document's "a tier 1 floor of about 258 creatures"
    (`docs/Cataclysm_GDD_v2.md`, the paragraph beginning "The gear column was halved on 2026-11-24"). The figure the
    proposal used, 236, came from a scratch model of the floor generator that was not kept. Every count below is
    proportional to this one, so another figure scales the whole report;
  - their rarities: `enemy_stats.SPAWN_WEIGHTS`, today's spawn mix (no creature rolls the Boss rung since issue #3047),
    with the mix before that (`scoring.DUNGEON_SCORE_MIX`, Boss 0.01 and Herald 0.04) printed beside it to show what
    moved;
  - each kill's gear: `loot.ENEMY_GEAR_DROPS` items, at the tier's spread with the kill's own magic find added
    (`loot.rarity_distribution`, `loot.ENEMY_MAGIC_FIND`); loot quantity 100, no player magic find;
  - each kill's materials: `loot.ENEMY_MATERIAL_DROPS`;
  - the depth: `FLOORS`, the middle of today's 100 to 150;
  - the share of creatures killed: `KILL_SHARE`, from the owner's logs (68 to 139 deaths a floor in ordinary dungeons).

WHAT IS A JUDGEMENT (the proposal's, carried here unchanged):

  - value is compared by the merchant's price ladder of 2026-11-22 (replaced on 2026-12-17 by a price per affix tier,
    enchantment and upgrade level; the ladder is kept here as the comparison these counts were set on), on which one
    item of a rung is worth two of the rung below; the
    floors' items of the tier's two highest droppable rarities are counted in items of the best (`best_rarity_value`).
    The rungs below those are what a player sells;
  - the hoard holds that many items of the best rarity, rounded, at least 1 and at most `HOARD_CAP`
    (`hoard_size`): "value matched where it can be, the count held at 8 where it cannot";
  - how many of them are guaranteed upgrades: `PROPOSED_UPGRADES`, the proposal's table, not derived here.

The Cataclysm Boss's own drops (`loot.ENEMY_GEAR_DROPS["Cataclysm Boss"]` at its magic find) and its next-tier piece
stay beside the hoard and are not part of it. The guaranteed items a placed Boss pays since issue #3047 do not apply:
the Cataclysm Boss is a different rung, and no floor of today's Cataclysm dungeon but the last holds a placed boss.
"""

from __future__ import annotations

import math

from cataclysm_sim import affixes as af
from cataclysm_sim import loot, scoring
from cataclysm_sim.enemy_stats import SPAWN_WEIGHTS

#: The design document's tier 1 floor, "about 258 creatures".
CREATURES_PER_FLOOR = 258
#: The middle of today's 100 to 150 floors.
FLOORS = 125
#: The share of a floor's creatures the owner's logs show killed.
KILL_SHARE = 0.45
#: The most items a hoard holds: "Fewer, better items", and the coordinating session's "about 5 to 8 at tier 1".
HOARD_CAP = 8
#: The proposal's guaranteed upgrades by tier: a judgement, not derived from the floors.
PROPOSED_UPGRADES = {1: 3, 2: 3, 3: 2, 4: 1, 5: 1, 6: 1, 7: 1, 8: 1}
#: The hoard counts `docs/Proposal_Cataclysm_Boss_Room.md` gave on 2026-12-02, for the comparison column.
PROPOSED_HOARD = {1: 8, 2: 8, 3: 8, 4: 4, 5: 1, 6: 2, 7: 2, 8: 2}

TIERS = range(1, 9)
TODAY = dict(SPAWN_WEIGHTS)
BEFORE_3047 = {**{rarity: 0.0 for rarity in SPAWN_WEIGHTS}, **dict(scoring.DUNGEON_SCORE_MIX)}


#: THE HOARD KEEPS ITS SIZE OF 2026-12-02. A kill pays a third more since 2027-01-01 to make up for the floors a campaign
#: of short dungeons does not walk; the boss dungeon's arenas did not change, and what a boss is sure to drop stayed
#: (docs/DECISIONS.md, 2027-01-01). So the floors are counted here at the pay before that third.
def gear_of(enemy: str) -> float:
    """Gear a kill of this rarity drops, without the third of 2027-01-01."""
    return loot.expected_gear_drops(enemy) / loot.SHORT_DUNGEON_PAY


def materials_of(enemy: str) -> float:
    """Crafting materials a kill of this rarity drops, without the third of 2027-01-01."""
    return loot.expected_material_drops(enemy) / loot.SHORT_DUNGEON_PAY


def kills(spawn: dict[str, float], kill_share: float = 1.0) -> dict[str, float]:
    """Creatures killed over the whole dungeon, by enemy rarity."""
    return {rarity: CREATURES_PER_FLOOR * FLOORS * weight * kill_share for rarity, weight in spawn.items()}


def floor_gear(tier: int, spawn: dict[str, float], kill_share: float = 1.0) -> dict[str, float]:
    """Gear the floors drop, by item rarity."""
    out = {rarity: 0.0 for rarity in af.RARITIES}
    for enemy, killed in kills(spawn, kill_share).items():
        if killed <= 0.0:
            continue
        dropped = killed * gear_of(enemy)
        for rarity, share in loot.rarity_distribution(tier, loot.magic_find_from(enemy)).items():
            out[rarity] += dropped * share
    return out


def floor_materials(spawn: dict[str, float], kill_share: float = 1.0) -> float:
    """Crafting materials the floors drop."""
    return sum(killed * materials_of(enemy)
               for enemy, killed in kills(spawn, kill_share).items() if killed > 0.0)


def best_rarity_value(tier: int, gear: dict[str, float]) -> float:
    """The floors' two highest droppable rarities, in items of the best: one of the rung below is worth a half."""
    best = loot.rarity_index(loot.tier_best_rarity(tier))
    return gear[loot.rarity_at_index(best)] + 0.5 * gear[loot.rarity_at_index(best - 1)]


def hoard_size(value: float) -> int:
    """Items of the best rarity in the hoard: the value rounded half up, at least 1, at most `HOARD_CAP`."""
    return min(HOARD_CAP, max(1, math.floor(value + 0.5)))


def the_bosses_own_best(tier: int) -> float:
    """Of the Cataclysm Boss's own ordinary drops, how many are of the tier's best droppable rarity."""
    best = loot.tier_best_rarity(tier)
    return (loot.expected_gear_drops("Cataclysm Boss")
            * loot.rarity_distribution(tier, loot.magic_find_from("Cataclysm Boss"))[best])


def report() -> dict[int, dict[str, float]]:
    rows = {}
    for tier in TIERS:
        every = floor_gear(tier, TODAY)
        killed = floor_gear(tier, TODAY, KILL_SHARE)
        before = floor_gear(tier, BEFORE_3047, KILL_SHARE)
        value = best_rarity_value(tier, killed)
        rows[tier] = {
            "gear_every": sum(every.values()),
            "best_every": every[loot.tier_best_rarity(tier)],
            "best_killed": killed[loot.tier_best_rarity(tier)],
            "value": value,
            "value_before": best_rarity_value(tier, before),
            "hoard": hoard_size(value),
            "boss_best": the_bosses_own_best(tier),
        }
    return rows


ROWS = report()
MATERIALS_EVERY = floor_materials(TODAY)
MATERIALS_KILLED = floor_materials(TODAY, KILL_SHARE)

print("WHAT THE CATACLYSM DUNGEON'S FLOORS DROP TODAY, AND THE HOARD -- issue #3037")
print(f"  {CREATURES_PER_FLOOR} creatures a floor, {FLOORS} floors, spawn mix {TODAY}")
print(f"  kill share {KILL_SHARE:.0%}; loot quantity 100, no player magic find")
print("\n   tier  best rarity   gear, all killed   best, all killed   best, at the kill share   "
      "boss's own 6, best")
for tier, r in ROWS.items():
    print(f"   {tier:4}  {loot.tier_best_rarity(tier):11}   {r['gear_every']:16,.0f}   "
          f"{r['best_every']:16.1f}   {r['best_killed']:23.1f}   {r['boss_best']:18.2f}")
print(f"\n  materials: {MATERIALS_EVERY:,.0f} with every creature killed, {MATERIALS_KILLED:,.0f} at the kill share")
print("\n  the floors' two top rarities at the kill share, in items of the best, and the hoard:")
print("   tier   value today   value before #3047   hoard   proposed 2026-12-02   upgrades   hoard / value")
for tier, r in ROWS.items():
    print(f"   {tier:4}   {r['value']:11.1f}   {r['value_before']:18.1f}   {r['hoard']:5}   "
          f"{PROPOSED_HOARD[tier]:19}   {PROPOSED_UPGRADES[tier]:8}   {r['hoard'] / r['value']:13.0%}")
CHANGED = [t for t in TIERS if ROWS[t]["hoard"] != PROPOSED_HOARD[t]]
print(f"\n  tiers whose hoard differs from the 2026-12-02 proposal: {CHANGED or 'none'}")
