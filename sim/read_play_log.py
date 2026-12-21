"""How fast the player removes creature health in real play, read from copies of the game's log.

    python sim/read_play_log.py <copy of Cataclysm.log>...

WHY THIS EXISTS. The tier fit of 2026-12-20 for tiers 3 to 8 (`tools/analyse_tier_curve.py`) assumes how much
damage a character lands at each level. The owner's boss fights of 2026-12-19 landed 357 a second at level 14 and 683
at level 18, where the model's character in dropped gear lands about 57 at both: the model's damage does not grow with
level and the owner's does. The game now logs one COMBAT SUMMARY line a floor or Horde wave and the character's level on
the Cataclysm boss's spawn line (pull request #3464), so play can say how fast real damage grows.

NOT NAMED analyse_*.py ON PURPOSE. `sim/tests/test_analysis_scripts.py` runs every `sim/analyse_*.py` with no
arguments and checks the conclusions it prints from the model. This file states no conclusion of the model's and has
nothing to read without a log, so it is run by its own test, `sim/tests/test_read_play_log.py`, instead.

READ COPIES ONLY. Copy the owner's logs out of the packaged game's folder first; never point this at a file the game
may be writing.

WHAT IT PRINTS
  1. Every COMBAT SUMMARY line, with health removed per combat second.
  2. Every Cataclysm boss fight: the spawn line's tier and character level (the level only in logs made after the
     pull request above), the fight's length from "stops waiting" to the boss's death or the run's loss, health
     removed a second, what the logged blows landed a second (energy shield included: the figure to read where the
     health lines show no loss), and the landed damage by source.
  3. Per tier, from the floors: player-skill landed, minion landed and health removed per combat second; the share of
     health removed that damage over time, and anything else that is not a logged blow, took; and per character
     level, health removed per combat second with its growth per level.

TWO RATES THAT ARE NOT THE SAME THING. A floor's health removed per combat second counts every creature hit, so area
damage on a pack and creatures' lower defences raise it. A model figure for one target with a boss's defences is
compared with the BOSS FIGHT, not with the floors; the floors give growth per level and the shares.

NO MODEL COMPARISON HERE. The figures for the model's characters at a tier and level come from
`tools/analyse_tier_curve.py` (`landed_per_second`, `gate`) and `tools/dropped_gear_model.py`, which are not in
`sim/`, and this file keeps to the simulation's rule of the standard library and `sim/` only. To compare, call
`landed_per_second(level, tier, damage, health, None)` there at the levels this prints. The coordinating session's
instruction of 2026-12-20 left the comparison out of the committed version for that reason.

WHAT ONE SESSION OF PLAY CAN SETTLE, AND WHAT IT CANNOT. It can measure this player's growth per level over the levels
played, the boss fight against a model figure, the damage-over-time share and the player and minion split. It cannot
settle the tiers it did not reach (growth over ten levels carried to level 75 is an extrapolation), level apart from
gear (both rise together and the line does not say what is worn), deaths (the line does not count damage taken), or
other builds.
"""
import math
import re
import sys
from datetime import datetime

TS = re.compile(r"^\[(\d{4}\.\d{2}\.\d{2}-\d{2}\.\d{2}\.\d{2}):(\d{3})\]")
SUMMARY = re.compile(
    r"COMBAT SUMMARY: floor (\d+) of (\d+), tier (\d+), character level (\d+), ([\d.]+) seconds with a creature in "
    r"combat, landed (\d+) by the player's skills and (\d+) by minions \((\d+) of it to health\), creature health "
    r"removed (\d+)(?: \(([^)]*)\))?")
# WHAT THE LINE ENDS WITH, inside its brackets (`ACataclysmDungeonGameMode::CombatSummaryEnding`): nothing for a floor
# cleared; "a Horde wave, N left standing" for a wave cleared or handed over; "left with N creatures alive" for a floor
# ended before it was cleared, and "a Horde wave, left with N creatures alive" for a wave. Before 2026-12-20 a wave's
# said "a Horde wave" alone, and a floor not cleared wrote no line at all.
WAVE = "a Horde wave"
LEFT_STANDING = re.compile(r"(\d+) left standing")
LEFT_ALIVE = re.compile(r"left with (\d+) creatures alive")
BOSS = re.compile(r"LogCataclysm: .*Cataclysm boss (\S+): (\d+) health \(the arena's x([\d.]+)(?: at tier (\d+))? included\)"
                  r"(?:.*; the character is level (\d+))?")

def when(line):
    m = TS.match(line)
    return datetime.strptime(m.group(1), "%Y.%m.%d-%H.%M.%S").timestamp() + int(m.group(2)) / 1000 if m else None


def floors_in(lines):
    """Every COMBAT SUMMARY said by the game, once: the automation controller repeats a test's lines, so only
    LogCataclysm's own are read."""
    out = []
    for line in lines:
        if "LogCataclysm:" not in line:
            continue
        m = SUMMARY.search(line)
        if m:
            g = m.groups()
            ending = g[9] or ""
            standing, alive = LEFT_STANDING.search(ending), LEFT_ALIVE.search(ending)
            out.append(dict(floor=int(g[0]), floors=int(g[1]), tier=int(g[2]), level=int(g[3]), seconds=float(g[4]),
                            player=float(g[5]), minions=float(g[6]), blows_to_health=float(g[7]),
                            removed=float(g[8]), wave=ending.startswith(WAVE),
                            # HOW MANY OF A WAVE STOOD AT ITS HAND-OVER; None on a floor that is not a wave, on one
                            # left before it was cleared, and on a wave logged before 2026-12-20.
                            left_standing=int(standing.group(1)) if standing else None,
                            # HOW MANY WERE ALIVE WHEN A FLOOR OR WAVE WAS LEFT UNCLEARED; None when it was cleared.
                            left_alive=int(alive.group(1)) if alive else None))
    return out


def boss_fights_in(lines):
    """Each Cataclysm boss fight: from its spawn line to the boss's death or the run's loss. Start is when the boss
    stops waiting."""
    fights = []
    for i, line in enumerate(lines):
        m = BOSS.search(line)
        if not m:
            continue
        boss, full = m.group(1), int(m.group(2))
        tier = int(m.group(4)) if m.group(4) else None  # logs before 2026-12-19 do not say the tier
        level = int(m.group(5)) if m.group(5) else None
        start = end = None
        how = "log ended"
        last, shield_full, sources = None, 0, {}
        for j in range(i + 1, len(lines)):
            l = lines[j]
            if start is None and boss in l and "stops waiting" in l:
                start = when(l)
            h = re.search(re.escape(boss) + r" in phase \d of \d: health (\d+) of (\d+)(?:%?; energy shield (\d+) of (\d+))?",
                          l)
            if h:
                last = int(h.group(1)) + (int(h.group(3)) if h.group(3) else 0)
                shield_full = int(h.group(4)) if h.group(4) else 0
            if boss in l and ("HIT OUT" in l or "MINION BLOW" in l):
                v = re.search(r"landed ([\d.]+), ([\d.]+) to health", l)
                if v:
                    kind = "minions" if "MINION BLOW" in l else "player: " + re.search(r"HIT OUT: (.*?) on ", l).group(1)
                    sources[kind] = sources.get(kind, 0.0) + float(v.group(1))
            if re.search(re.escape(boss) + r" died", l):
                end, how = when(l), "boss died"
                break
            if "Run lost" in l:
                end, how = when(l), "run lost"
                break
            if BOSS.search(l):
                break
        whole = full + shield_full
        removed = whole if how == "boss died" else whole - (last if last is not None else whole)
        seconds = end - start if start and end else None
        fights.append(dict(boss=boss, tier=tier, level=level, health=whole, removed=removed, seconds=seconds, how=how,
                           sources=sources))
    return fights


def growth_per_level(points):
    """The least-squares growth of a rate per character level, as a multiple (1.10 = 10% a level), from
    (level, rate) pairs; None with fewer than two levels."""
    pts = [(lv, math.log(r)) for lv, r in points if r > 0]
    if len({lv for lv, _ in pts}) < 2:
        return None
    mx = sum(lv for lv, _ in pts) / len(pts)
    my = sum(y for _, y in pts) / len(pts)
    slope = sum((lv - mx) * (y - my) for lv, y in pts) / sum((lv - mx) ** 2 for lv, _ in pts)
    return math.exp(slope)


def per_tier(floors):
    """Per tier: summed rates over floors with combat, and per level the health removed per combat second."""
    out = {}
    for f in floors:
        if f["seconds"] <= 0:
            continue
        t = out.setdefault(f["tier"], dict(floors=0, seconds=0.0, player=0.0, minions=0.0, blows=0.0, removed=0.0,
                                           levels={}))
        t["floors"] += 1
        for k, src in (("seconds", "seconds"), ("player", "player"), ("minions", "minions"),
                       ("blows", "blows_to_health"), ("removed", "removed")):
            t[k] += f[src]
        lv = t["levels"].setdefault(f["level"], [0.0, 0.0, 0])
        lv[0] += f["removed"]
        lv[1] += f["seconds"]
        lv[2] += 1
    for t in out.values():
        s = t["seconds"]
        t["player_rate"], t["minion_rate"], t["removed_rate"] = t["player"] / s, t["minions"] / s, t["removed"] / s
        t["over_time_share"] = max(0.0, t["removed"] - t["blows"]) / t["removed"] if t["removed"] else 0.0
        t["by_level"] = {lv: (r / s, n) for lv, (r, s, n) in sorted(t["levels"].items())}
        t["growth"] = growth_per_level([(lv, r) for lv, (r, _) in t["by_level"].items()])
    return out


def report(paths, say=print):
    floors, fights = [], []
    for path in paths:
        lines = open(path, encoding="utf-8", errors="replace").read().splitlines()
        floors += floors_in(lines)
        fights += boss_fights_in(lines)

    say(f"FLOORS: {len(floors)} combat summaries")
    for f in floors:
        rate = f"{f['removed'] / f['seconds']:.1f} removed a combat second" if f["seconds"] > 0 else "no combat"
        say(f"  tier {f['tier']} level {f['level']} floor {f['floor']} of {f['floors']}{' (wave)' if f['wave'] else ''}: "
            f"{f['seconds']:.2f} s, player {f['player']:.0f}, minions {f['minions']:.0f}, blows to health "
            f"{f['blows_to_health']:.0f}, removed {f['removed']:.0f}; {rate}")

    say(f"BOSS FIGHTS: {len(fights)}")
    for b in fights:
        lv = b["level"] if b["level"] is not None else "not in the log (made before PR #3464)"
        rate = f"{b['removed'] / b['seconds']:.1f} removed a second" if b["seconds"] else "no length (start or end missing)"
        say(f"  {b['boss']} tier {b['tier']}, character level {lv}: {b['health']} health, {b['how']}, "
            f"{b['seconds'] if b['seconds'] is None else round(b['seconds'], 1)} s, removed {b['removed']}; {rate}")
        total = sum(b["sources"].values())
        if b["seconds"]:
            # WHAT THE LOGGED BLOWS LANDED, energy shield included: the figure to read where the health lines say no
            # loss, as in the fight of 2026-12-18, whose blows landed on a shield the health lines did not count.
            say(f"      logged blows landed {total:.0f}, {total / b['seconds']:.1f} a second")
        for k, v in sorted(b["sources"].items(), key=lambda kv: -kv[1]):
            say(f"      {k}: {v:.0f} landed ({100 * v / total:.1f}% of the logged blows)")

    tiers = per_tier(floors)
    for tier, t in sorted(tiers.items()):
        say(f"TIER {tier}: {t['floors']} floors with combat, {t['seconds']:.0f} combat seconds")
        say(f"  per combat second: player skills {t['player_rate']:.1f} landed, minions {t['minion_rate']:.1f} landed, "
            f"health removed {t['removed_rate']:.1f}")
        say(f"  damage over time (and anything not a logged blow) took {100 * t['over_time_share']:.1f}% of the health "
            f"removed")
        for lv, (rate, n) in t["by_level"].items():
            line = f"    level {lv}: {rate:.1f} removed a combat second over {n} floor{'s' if n != 1 else ''}"
            say(line)
        g = t["growth"]
        say(f"  growth per level of health removed a combat second: "
            f"{'not measurable (one level only)' if g is None else f'x{g:.3f} a level'}")
    return floors, fights, tiers


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit("usage: python sim/read_play_log.py <copy of Cataclysm.log>...")
    report(sys.argv[1:])
