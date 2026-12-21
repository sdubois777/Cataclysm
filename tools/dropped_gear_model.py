"""The dropped-gear case at any tier: one random drop of that tier in every place, the starting Greataxe kept.

Used by `tools/analyse_tier_curve.py` to give the tier 2 fit's gate character its gear. About 90 seconds a call.

REBUILT 2026-12-19 on the simulation's own item roll (`loot.roll_item`), replacing the 2026-12-16 scratch script
`tier1_drop_gear.py`, which replicated the game's drop roll by hand at tier 1 only and no longer agrees with
`loot.rarity_distribution` (rarity was uncapped on 2026-12-16). Returns (health, hit) multipliers on the class line's
maximum health and on the starting weapon's non-critical hit, the median of `LOADOUTS` random loadouts, as
`fight`'s `gear` takes them.

What counts: flat and increased maximum health, flat and increased attack damage, and the damage-versus-Cataclysm
affixes at a third each (the three built Cataclysms equally, a judgement carried over), from affixes, hybrid halves
and implicits, at the drop's arrival gear level. Armour, resistances, energy shield, evasion, attack speed and
critical strikes are not counted, as the 2026-12-16 figures did not count them in the multipliers the walks used.
"""
from __future__ import annotations

import functools
import random
import statistics

from cataclysm_sim import affix_ranges as ar
from cataclysm_sim import affixes as af
from cataclysm_sim import enemy_stats as es
from cataclysm_sim import loot

LOADOUTS = 20000
VS_SHARE = {"damage_vs_war": 1 / 3, "damage_vs_demonic": 1 / 3, "damage_vs_death": 1 / 3}
STARTING_WEAPON_DAMAGE = 58.0  # the game's Greataxe hit at +0 (the 2026-12-16 script's START_DAMAGE)


def _sources() -> list[tuple[str, float]]:
    """Each enemy rarity's share of drops: its spawn weight times its expected gear drops."""
    return [(r, es.spawn_weight(r) * loot.ENEMY_GEAR_DROPS[r]) for r in loot.ENEMY_GEAR_DROPS
            if es.spawn_weight(r) * loot.ENEMY_GEAR_DROPS[r] > 0]


def _stats_of(item) -> dict[str, list[float]]:
    out: dict[str, list[float]] = {}

    def add(stat: str, kind: str, value: float) -> None:
        pair = out.setdefault(stat, [0.0, 0.0])
        pair[0 if kind == "flat" else 1] += value

    for implicit in item.base.implicits:
        add(implicit.stat, implicit.kind, implicit.value_at(item.gear_level))
    for rolled in item.affixes:
        affix = rolled.affix
        if isinstance(affix, af.HybridAffix):
            for part, value in affix.values_at(rolled.tier, rolled.roll, item.gear_level).items():
                kind = next(p.kind for p in affix.parts if p.stat == part)
                add(part, kind, value)
        elif isinstance(affix, af.StatAffix):
            add(affix.stat, affix.kind, float(ar.value(affix.name, rolled.tier, rolled.roll, item.gear_level)))
    return out


@functools.lru_cache(maxsize=None)
def _loadout_totals(tier: int, seed: int = 20261219) -> tuple[tuple[float, float, float, float, float], ...]:
    """(flat health, increased health, flat damage, increased damage, versus increase) for each random loadout:
    one drop in each place but the weapon (the starting Greataxe is kept, as on 2026-12-16)."""
    rng = random.Random(seed)
    sources = _sources()
    names, weights = [s for s, _ in sources], [w for _, w in sources]
    places = [slot for slot, worn in af.GEAR_SLOTS.items() if slot != "Weapon" for _ in range(worn)]
    out = []
    for _ in range(LOADOUTS):
        fh = ih = fd = idmg = vs = 0.0
        for slot in places:
            source = rng.choices(names, weights=weights)[0]
            stats = _stats_of(loot.roll_item(slot, tier, loot.magic_find_from(source), rng))
            fh += stats.get("max_health", [0, 0])[0]
            ih += stats.get("max_health", [0, 0])[1]
            fd += stats.get("attack_damage", [0, 0])[0]
            idmg += stats.get("attack_damage", [0, 0])[1]
            vs += sum(stats.get(k, [0, 0])[0] * share for k, share in VS_SHARE.items())
        out.append((fh, ih, fd, idmg, vs))
    return tuple(out)


def multipliers(tier: int, class_health: float) -> tuple[float, float]:
    """The median (health, hit) multipliers of a character wearing one random drop of `tier` in every place, its
    class line holding `class_health` maximum health."""
    rows = _loadout_totals(tier)
    health = statistics.median((class_health + fh) * (1 + ih / 100) / class_health for fh, ih, _, _, _ in rows)
    hit = statistics.median((STARTING_WEAPON_DAMAGE + fd) * (1 + (idmg + vs) / 100) / STARTING_WEAPON_DAMAGE
                            for _, _, fd, idmg, vs in rows)
    return health, hit
