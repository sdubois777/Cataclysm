"""Fit tiers 2-8 one at a time (the coordinating session's rulings of 2026-12-19).

ONLY TIER 2'S FIT IS ADOPTED. Run on development 8fa427e3c's tables on 2026-12-19, it fitted every tier with a fault
in `gate` (below) that left the dropped gear's health out; tier 2 was then fitted again with the fault corrected,
and the coordinating session adopted that tier 2 fit alone. Tiers 3 to 8 have not been fitted with the correction
(`docs/DECISIONS.md`, 2026-12-19, has the whole table and why tiers 3 to 8 were not adopted). Tiers 3 to 8 were scaled
from tier 2 instead on 2026-12-21, with a health scale of their own (`enemy_stats.HEALTH_SCALE_BY_TIER`) that this
fit leaves in place. Run again, it starts
from the tables as they stand, so tier 2 starts from its adopted figures. About 80 minutes on ten workers. Not run
by any test: `tools/tests/test_the_second_tier_curve.py` holds what it found for tier 2.

For tier N: the gate character is the one that just beats tier N-1's arena boss (level L(N-1), dropped tier N-1
gear, then, for health and for damage alike, the larger of that gear's multiplier and what the boss needs: health at
which the boss's biggest critical blow lands 85% of the pool, and damage that kills the boss's plain health in 304
seconds). It walks the first 5 ordinary clears of every policy's tier N campaign (seeds 0-2), corrected fight. The
tier's damage scale is fitted to TARGET deaths per dungeon; the Herald and Legendary cut may rise from the previous
tier's, never fall, and rises only while the fitted damage per score point stays at or above the previous tier's
(the ruled "smooth curve that rises"); then the health factor is raised as far as TARGET still holds. The arena
boss's damage follows the end-of-tier rule (`end_of_tier_boss`); its health holds tier 1's ratio to the tier's own
Common Imp on the boss floor, with the rule's health figure recorded beside it.

Usage, from the repository root: python -u tools/analyse_tier_curve.py <state.json> [workers]. The state file keeps
each fitted tier, so a run stopped partway resumes after the last tier it saved.
"""
import importlib.util
import json
import math
import multiprocessing as mp
import os
import statistics
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.dirname(HERE)
TARGET = 0.13
SEEDS = 3
OPENING = 5
CUTS = (0.5, 0.625, 0.75, 0.875, 1.0)
LOGGED_SECONDS = 304.0
BIGGEST_BLOW, CRIT, BURST_SHARE = 12.0, 2.5, 0.85
TIER1 = {"level": 18, "arena_health": 1.75, "arena_damage": 0.053}

_P = _M = _C = _L = _S = _W = _cum = None
_clears = {}


def _load():
    global _P, _M, _C, _L, _S, _W, _cum
    if _P is not None:
        return
    sys.path.insert(0, os.path.join(REPO_ROOT, "sim"))
    sys.path.insert(0, HERE)
    spec = importlib.util.spec_from_file_location(
        "p", os.path.join(REPO_ROOT, "tools", "tests", "test_the_starting_character_survives_a_pack.py"))
    _P = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(_P)
    _C, _L, _S = _P.read_constants(), _P.read_class_lines(), _P.read_slots()
    _W, _M = _P.read_weapon(_C), _P.experience_model()
    _cum = [0, 0]
    for lv in range(2, _M["MAX_LEVEL"] + 1):
        _cum.append(_cum[-1] + _M["whole_level_cost"](lv))


def _set_tables(cut, health):
    from cataclysm_sim import enemy_stats as es
    es.HERALD_AND_LEGENDARY_CUT_BY_TIER = tuple(cut)
    es.HEALTH_FACTOR_BY_TIER = tuple(health)


def opening(tier, level):
    _load()
    key = (tier, level)
    if key not in _clears:
        clears = _P.campaign_clears(_M, range(SEEDS), tier=tier, banked_at_start=float(_cum[level]))
        seen, out = {}, []
        for c in clears:
            k = (c.policy, c.seed)
            seen[k] = seen.get(k, 0) + 1
            if seen[k] <= OPENING and not c.is_rift:
                out.append(c)
        _clears[key] = out
    return _clears[key]


def _walk(task):
    tier, level, index, gear, scale, cut, health = task
    _load()
    _set_tables(cut, health)
    c = opening(tier, level)[index]
    r = _P.walk_clear(c, model=_M, lines=_L, constants=_C, slots=_S, weapon=_W, fight_model=_P.CORRECTED_MODEL,
                      gear=tuple(gear), first_tier_scale=scale)
    return 0 if r["won"] else 1


class Fitter:
    def __init__(self, pool):
        self.pool = pool
        _load()

    def deaths(self, tier, level, gear, scale, cut, health):
        n = len(opening(tier, level))
        lost = sum(self.pool.map(_walk, [(tier, level, i, gear, scale, cut, health) for i in range(n)]))
        return lost / n

    def fit_scale(self, tier, level, gear, cut, health, lo=0.002, hi=0.6, steps=8):
        """The largest scale whose deaths per dungeon are at most TARGET, by bisection in log space."""
        if self.deaths(tier, level, gear, lo, cut, health) > TARGET:
            return lo, None
        for _ in range(steps):
            mid = math.sqrt(lo * hi)
            if self.deaths(tier, level, gear, mid, cut, health) <= TARGET:
                lo = mid
            else:
                hi = mid
        return lo, self.deaths(tier, level, gear, lo, cut, health)


def boss(tier, scale):
    return _P.make_creature("Gatekeeper", "Cataclysm Boss", (tier, "Cataclysm", "None", 125, 125, 0.0, "Pillar", scale,
                                                             "Death"), [])


def boss_floor_imp(tier, scale):
    return _P.make_creature("Imp", "Common", (tier, "Cataclysm", "None", 125, 125, 0.0, "Pillar", scale, "Death"), [])


def landed_per_second(level, tier, damage_mult, health_mult, scale):
    dummy = dict(boss(tier, scale), health=1e12, shield=0.0, damage=0.0)
    watch = []
    r = _P.fight(_C["starting_class"], level=level, lines=_L, constants=_C, slots=_S, weapon=_W,
                 fight_model=_P.CORRECTED_MODEL, pack=[dummy], gear=(health_mult, damage_mult), watch=watch, tier=tier)
    return (1e12 - watch[0]["health"]) / r["seconds"]


def gate(tier, level, scale, arena_health, arena_damage):
    import dropped_gear_model as dg
    b = boss(tier, scale)
    cls = _C["starting_class"]
    class_health = _P.stat(_L, _C, cls, "max_health", level)
    drop_h, drop_d = dg.multipliers(tier, class_health)
    needs = b["health"] * arena_health / LOGGED_SECONDS
    damage_mult = max(1.0, drop_d * needs / landed_per_second(level, tier, drop_d, drop_h, scale))
    through = _P.share_of_a_hit_taken(_L, _C, cls, level, tier)
    pool = b["damage"] * arena_damage * BIGGEST_BLOW * CRIT * through / BURST_SHARE
    # DROPPED GEAR OR WHAT THE BOSS NEEDS, WHICHEVER IS LARGER, for health as for damage. Until the correction of
    # 2026-12-19 this was max(1.0, ...), which left the dropped gear's health out: the first run's tier 2 gate walked
    # with x1.37 where its gear gives x1.44, and tiers 3 to 8 with x1.00. `docs/DECISIONS.md`, 2026-12-19.
    return {"health_mult": max(drop_h, pool / class_health), "damage_mult": damage_mult, "boss_health":
            b["health"] * arena_health, "boss_hit": b["damage"] * arena_damage, "drop": [drop_h, drop_d]}


def end_level(tier, level):
    """The median level a tier `tier` campaign, entered at `level`, enters its last 5 ordinary clears at."""
    clears = _P.campaign_clears(_M, range(SEEDS), tier=tier, banked_at_start=float(_cum[level]))
    by = {}
    for c in clears:
        if not c.is_rift and c.standing_on is not None:
            by.setdefault((c.policy, c.seed), []).append(c)
    return int(statistics.median(_P.level_for(c.banked, _M) for cs in by.values() for c in cs[-OPENING:]))


_REFERENCE = {}


def _wearing_dropped_gear(tier, level):
    """The class's health at `level`, its tier `tier` dropped gear's health and hit multiples, and the share of a hit
    it takes."""
    import dropped_gear_model as dg
    cls = _C["starting_class"]
    class_health = _P.stat(_L, _C, cls, "max_health", level)
    drop_h, drop_d = dg.multipliers(tier, class_health)
    return class_health, drop_h, drop_d, _P.share_of_a_hit_taken(_L, _C, cls, level, tier)


def _boss_measures(tier, scale, level, arena_health, arena_damage, wearing):
    """Tier `tier`'s arena boss at these multiples against the character `wearing` describes: its biggest critical
    blow as a share of that character's pool, and the seconds that character takes to kill its plain health."""
    class_health, drop_h, drop_d, through = wearing
    b = boss(tier, scale)
    blow = b["damage"] * arena_damage * BIGGEST_BLOW * CRIT * through
    seconds = b["health"] * arena_health / landed_per_second(level, tier, drop_d, drop_h, scale)
    return blow / (class_health * drop_h), seconds


def end_of_tier_boss(tier, level, scale):
    """THE END-OF-TIER RULE, the coordinating session's of 2026-12-19 after the project owner's "the t2 boss definitely
    should be hitting harder than a t1 boss as you'll be gearing up through the tier": tier `tier`'s Cataclysm boss is
    as dangerous to the character that has finished tier `tier` (at `level`, wearing that tier's dropped gear) as tier
    1's boss, at the owner's x1.75 and x0.053, is to the character that has finished tier 1 (level 18, tier 1's dropped
    gear). Damage: its biggest critical blow is the same share of that character's pool. Health: that character takes
    the same seconds to kill its plain health. Both sides wear dropped gear only, so the gate's damage, which is fitted
    to kill the boss in 304 seconds and would make the health measure circular, is not used.

    At tier 2 the damage figure was adopted, 0.10005 on the flat 0.0208 and so 0.0946 (0.00807 from 2026-12-20) by the
    same plain hit on the Pillar's 0.0220 since tier 2 rose by ring, and the health figure was not: the coordinating
    session held tier 2's 1.89, because this health figure rests on the player's damage growth across a tier, the
    model's weakest part. Since 2026-12-30 the arenas' figures from tier 2 come from the owner's play and not from here.
    Returns {"damage": ..., "health": ..., "reference": (share, seconds)}."""
    if not _REFERENCE:
        _REFERENCE["t1"] = _boss_measures(1, None, TIER1["level"], TIER1["arena_health"], TIER1["arena_damage"],
                                          _wearing_dropped_gear(1, TIER1["level"]))
    share, seconds = _REFERENCE["t1"]
    unit_share, unit_seconds = _boss_measures(tier, scale, level, 1.0, 1.0, _wearing_dropped_gear(tier, level))
    return {"damage": share / unit_share, "health": seconds / unit_seconds, "reference": (share, seconds)}


def minion(tier, level, scale):
    import csv
    imp = next(r for r in csv.DictReader(open(os.path.join(REPO_ROOT, "game", "Data", "MinionTypes.csv"), encoding="utf-8")) if r["Name"] == "Imp")
    health = float(imp["BaseHealth"]) + float(imp["HealthPerLevel"]) * level
    kinds = _P.read_pack_kinds()
    out = {"imp_health": health}
    for rarity in ("Common", "Herald"):
        hits = [_P.make_creature(k, rarity, (tier, "Basic", "None", 11, 1, 0.0, "Outpost", scale, "Demonic"), [])
                for k, _, _ in kinds["Demonic"] + kinds["Death"]]
        mean = statistics.mean(h["damage"] * h["crit"] for h in hits)
        out[rarity] = {"hit": mean, "hits_to_kill": health / mean}
    return out


def main():
    state_path = sys.argv[1]
    workers = int(sys.argv[2]) if len(sys.argv) > 2 else 12
    _load()
    from cataclysm_sim import enemy_stats as es
    state = json.load(open(state_path)) if os.path.exists(state_path) else {}
    cut = list(state.get("cut", es.HERALD_AND_LEGENDARY_CUT_BY_TIER))
    health = list(state.get("health", es.HEALTH_FACTOR_BY_TIER))
    tiers = state.setdefault("tiers", {})
    t0 = time.time()
    with mp.get_context("spawn").Pool(workers) as pool:
        fitter = Fitter(pool)
        for tier in range(2, 9):
            if str(tier) in tiers:
                continue
            prev = tiers.get(str(tier - 1))
            if tier == 2:
                level, arena_h, arena_d, prev_scale, prev_per_score = TIER1["level"], TIER1["arena_health"], \
                    TIER1["arena_damage"], None, None
                b, imp = boss(1, None), boss_floor_imp(1, None)
                ratios = {"health": b["health"] * arena_h / imp["health"], "hit": b["damage"] * arena_d / imp["damage"]}
                state["imp_ratios"] = ratios
            else:
                level, arena_h, arena_d = prev["end_level"], prev["arena_health"], prev["arena_damage"]
                prev_scale, prev_per_score = prev["scale"], prev["per_score"]
            _set_tables(cut, health)
            g = gate(tier - 1, level, prev_scale, arena_h, arena_d)
            gear = [g["health_mult"], g["damage_mult"]]
            print(f"tier {tier}: gate from tier {tier - 1} at level {level}: boss {g['boss_health']:,.0f} health, "
                  f"{g['boss_hit']:.1f} plain hit; dropped gear x{g['drop'][0]:.2f}/x{g['drop'][1]:.2f}; gate health "
                  f"x{gear[0]:.2f}, damage x{gear[1]:.2f} [{time.time() - t0:.0f}s]", flush=True)
            n = len(opening(tier, level))
            tried = []
            # TIER 2's CUT IS RULED 0.5; from tier 3 it may rise, never fall.
            for c in ([0.5] if tier == 2 else [x for x in CUTS if x >= cut[tier - 2]]):
                trial = list(cut)
                trial[tier - 1] = c
                scale, rate = fitter.fit_scale(tier, level, gear, trial, health)
                per_score = scale * es.DAMAGE_FACTOR_BY_TIER[tier - 1]
                tried.append({"cut": c, "scale": scale, "per_score": per_score, "deaths": rate})
                print(f"  cut {c}: scale {scale:.4f} ({per_score:.4f} per score), {rate} deaths per dungeon over {n} "
                      f"[{time.time() - t0:.0f}s]", flush=True)
                if prev_per_score is not None and per_score < prev_per_score:
                    break
            rising = [t for t in tried if t["deaths"] is not None
                      and (prev_per_score is None or t["per_score"] >= prev_per_score)]
            chosen = (rising[-1] if tier > 2 else tried[0]) if rising else tried[0]
            cut[tier - 1] = chosen["cut"]
            # HEALTH: raised as far as TARGET holds, by bisection between x1 and x4, to about 2%.
            base_health = health[tier - 1]
            factor, high = 1.0, 4.0
            while high / factor > 1.02:
                mid = math.sqrt(factor * high)
                trial = list(health)
                trial[tier - 1] = base_health * mid
                if fitter.deaths(tier, level, gear, chosen["scale"], cut, trial) <= TARGET:
                    factor = mid
                else:
                    high = mid
            health[tier - 1] = base_health * factor
            _set_tables(cut, health)
            final_rate = fitter.deaths(tier, level, gear, chosen["scale"], cut, health)
            b, imp = boss(tier, chosen["scale"]), boss_floor_imp(tier, chosen["scale"])
            ratios = state["imp_ratios"]
            last = end_level(tier, level)
            # THE ARENA BOSS: damage by the end-of-tier rule; health held at tier 1's ratio to the tier's own Common
            # Imp, as tier 2's is, with the rule's health figure recorded beside it.
            rule = end_of_tier_boss(tier, last, chosen["scale"])
            row = {"gate_level": level, "gate": g, "cut": chosen["cut"], "scale": chosen["scale"],
                   "per_score": chosen["per_score"], "tried": tried, "health_factor": health[tier - 1],
                   "health_raise": factor, "deaths": final_rate, "clears": n,
                   "arena_health": ratios["health"] * imp["health"] / b["health"],
                   "arena_damage": rule["damage"], "arena_health_by_the_rule": rule["health"],
                   "arena_damage_by_the_imp_ratio": ratios["hit"] * imp["damage"] / b["damage"],
                   "end_level": last, "minion": minion(tier, level, chosen["scale"])}
            tiers[str(tier)] = row
            state["cut"], state["health"] = cut, health
            json.dump(state, open(state_path, "w"), indent=1)
            print(f"tier {tier} FITTED: cut {row['cut']}, scale {row['scale']:.4f} ({row['per_score']:.4f} per score), "
                  f"health factor {row['health_factor']:.3f} (x{factor:.2f}), {final_rate:.3f} deaths per dungeon; arena "
                  f"x{row['arena_health']:.2f} health, x{row['arena_damage']:.4f} damage; tier ends at level "
                  f"{row['end_level']}; summoned Imp {row['minion']['imp_health']:.0f} health: "
                  f"{row['minion']['Common']['hits_to_kill']:.1f} Common hits, "
                  f"{row['minion']['Herald']['hits_to_kill']:.1f} Herald hits [{time.time() - t0:.0f}s]", flush=True)


if __name__ == "__main__":
    main()
