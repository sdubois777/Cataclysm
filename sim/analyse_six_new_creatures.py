"""The six new creatures of Death and the Void, each beside the demon whose place it takes.

One group at a time against one player who kills at the pace measured in the project owner's play log on 2026-12-23: 72
kills for each minute of fighting. The player's strength is not guessed: it is the one at which the five Demonic groups
die at that pace. It is a small model of distances and clocks, not of the game: no walls, no rarity mix (every creature is
Common, and the pace absorbs the rest), no crowd control, no healing.

A row with a star has the numbers the creatures are built with; one without has the numbers of the approved page. A row is
the middle of `RUNS` fights, 40; the figures on the page of numbers of 2026-12-24 came from 200.

Run from `sim/`: `python -u analyse_six_new_creatures.py`
"""

from __future__ import annotations

import random
from dataclasses import dataclass, field, replace

from cataclysm_sim import damage as dmg
from cataclysm_sim import enemy_stats as es
from cataclysm_sim import reference_build as rb

TIER = 8
STEP = 0.05
KILLS_PER_MINUTE = 72.0
NOTICED_AT = 10.0
#: The player's: how far a blow reaches, how many it strikes, how fast they walk.
REACH, STRIKES, WALKS = 3.0, 5, 4.0
RUNS = 40
#: What the last run found: kills a minute of fighting for each five groups, and how often each creature's trick was seen.
PACES: dict[tuple[float, str], float] = {}
SEEN: dict[str, list[float]] = {}


@dataclass(frozen=True)
class Attack:
    name: str
    percent: float
    lands: float            #: from its beginning to the blow, in seconds
    busy: float             #: until the creature may do anything else
    every: float            #: from one beginning to the next; its cooldown
    reach: float            #: how near it must be to begin, in metres
    way_out: float = 0.0    #: what a player walks to leave the mark; 0 for an attack that marks nothing
    first_at: float = 0.0


@dataclass(frozen=True)
class Kind:
    name: str
    health: float
    damage: float
    armor: float
    speed: float
    attacks: tuple[Attack, ...]
    crit_chance: float = 5.0
    crit: float = 150.0
    resistance: float = 0.0
    evasion: float = 0.0
    shield: float = 0.0
    keeps_at: float = 0.0           #: stands this far off and shoots
    guard: float = 1.0              #: share of a blow it takes, except while open
    open_after: str = ""            #: the attack after whose blow it is open
    open_for: float = 0.0
    open_share: float = 1.0
    deep: bool = False              #: cannot be struck in the second its circle warns, down below
    under_ground: bool = False      #: comes up beside the player, `RISE_AT_ONCE` at the same moment
    sheds: tuple[float, ...] = ()   #: the shares of its health at which two Unburied climb out
    nails: int = 0                  #: how many it throws in one movement
    steps_away: float = 0.0         #: steps through its tear when the player is this near


def demon(name: str, *attacks: Attack, speed: float = 0.0, keeps_at: float = 0.0) -> Kind:
    a = es.archetype(name)
    return Kind(name, a.health_share, a.damage_share, a.armor_share, speed or a.move_speed, attacks, a.crit_chance,
                a.crit_multiplier, a.resistance, a.evasion, a.energy_shield_fraction, keeps_at)


BODY = 0.42
DEMONS = {
    "Imp": (10, demon("Imp", Attack("Rend", 100, 0.45, 0.9, 0.9, 1.32))),
    "Hellhound": (3, demon("Hellhound", Attack("Hellrush", 100, 0.83, 1.1, 5.0, 10.0, 1.5 + BODY),
                           Attack("Maul", 100, 0.5, 1.1, 1.1, 0.9))),
    "Brute": (2, demon("Brute", Attack("Stomp", 250, 1.4, 1.6, 8.0, 3.0, 3.5 - 0.9 + BODY),
                       Attack("Rip and Toss", 150, 1.67, 1.9, 12.0, 10.0, 2.1 + BODY),
                       Attack("Slam", 100, 0.6, 1.2, 1.2, 0.9), speed=3.3)),
    "Abyssal Warden": (1, demon("Abyssal Warden", Attack("Molten Roar", 400, 2.0, 2.4, 12.0, 5.0, 6.5 - 0.9 + BODY),
                                Attack("Stampede", 100, 0.83, 2.4, 5.0, 8.0, 1.5 + BODY),
                                Attack("Sunder", 100, 1.13, 2.4, 2.4, 0.9))),
    "Corrupted Sentinel": (1, demon("Corrupted Sentinel", Attack("Brimstone Mortar", 300, 1.26, 1.5, 8.0, 14.0, 3.0 + BODY),
                                    Attack("Siege Bolt", 100, 0.9, 1.0, 1.0, 14.0), keeps_at=14.0)),
}

RISE_AT_ONCE = 3
TRICKS = ("Comes up", "Coffin blow", "Chains", "Bite")
VOIDLING = demon("Voidling", Attack("Gnaw", 100, 0.45, 0.9, 0.9, 1.32))
UNBURIED = Kind("Unburied", 0.35, 0.4, 0.0, 5.0,
                (Attack("Comes up", 100, 1.0, 1.5, 1e9, 1.5, 1.5 + BODY), Attack("Claw", 100, 0.4, 0.9, 1.1, 1.2)),
                under_ground=True)
PALLBEARER = Kind("Pallbearer", 2.2, 1.7, 2.5, 2.8,
                  (Attack("Coffin blow", 250, 1.2, 4.1, 6.0, 3.6, 0.7 + BODY), Attack("Fist", 100, 0.55, 1.2, 1.8, 1.3)),
                  guard=0.5, open_after="Coffin blow", open_for=2.9)
NAILER = Kind("Nailer", 0.9, 0.55, 0.5, 3.0,
              (Attack("Chains", 250, 1.3, 1.6, 0.0, 14.0, 1.5 + BODY), Attack("Coffin nail", 100, 0.8, 1.2, 2.0, 14.0, 1.0 + BODY)),
              keeps_at=14.0, nails=1)
WALKING_GRAVE = Kind("Walking Grave", 3.5, 1.8, 3.0, 2.0,
                     (Attack("Falls forward", 250, 1.6, 2.8, 7.0, 5.0, 4.0 - 1.0 + BODY),
                      Attack("Open grave", 150, 1.3, 1.8, 10.0, 8.0, 0.7 + BODY)), sheds=(0.75, 0.50, 0.25))
GORGE = Kind("Gorge", 3.0, 1.8, 3.5, 2.8,
             (Attack("Bite", 250, 1.65, 3.6, 5.0, 5.0, 0.8 + BODY), Attack("Slap", 100, 0.6, 1.3, 2.0, 1.3)),
             open_after="Bite", open_for=1.9, open_share=1.5)
SPLINTERER = Kind("Splinterer", 0.8, 0.6, 0.0, 3.5,
                  (Attack("Shard", 150, 1.0, 1.4, 2.5, 14.0, 0.4 + BODY),), shield=0.30, keeps_at=12.0, steps_away=2.5)

def hits(kind: Kind, **percent: float) -> tuple[Attack, ...]:
    return tuple(replace(a, percent=percent.get(a.name.replace(" ", "_"), a.percent)) for a in kind.attacks)


NAILERS_HEALTH = 1.1
#: THE SAME SIX AS THEY ARE BUILT, after the first run, ruled by the coordinating session on 2026-12-24.
BUILT = {
    # ITS CIRCLE IS LAID WHILE IT STILL RUNS: it runs 5 metres in the second its warning lasts, and arrives as it comes up.
    "Unburied": replace(UNBURIED, deep=True, attacks=(replace(UNBURIED.attacks[0], reach=5.0), UNBURIED.attacks[1])),
    "Pallbearer": replace(PALLBEARER, resistance=15.0),
    # THREE NAILS IN ONE MOVEMENT, at 0.8, 1.4 and 2.0 seconds, then the chains at once, then 4 seconds without nails: ruled by
    # the coordinating session, 2026-12-24. Only the first nail stands where the player does.
    "Nailer": replace(NAILER, health=NAILERS_HEALTH, resistance=20.0, armor=1.0, nails=3, attacks=(
        Attack("Chains", 300, 1.3, 1.3, 0.0, 14.0, 1.0 + BODY), Attack("Coffin nail", 150, 0.8, 2.0, 7.3, 14.0, 1.0 + BODY))),
    "Walking Grave": replace(WALKING_GRAVE, resistance=35.0, attacks=hits(WALKING_GRAVE, Falls_forward=300, Open_grave=200)),
    "Gorge": replace(GORGE, resistance=35.0, attacks=hits(GORGE, Bite=300)),
    "Splinterer": replace(SPLINTERER, steps_away=4.0, health=1.0, resistance=20.0, shield=0.35, attacks=hits(SPLINTERER, Shard=200)),
}


def as_built(groups):
    return tuple((count, BUILT.get(kind.name, kind)) for count, kind in groups)


#: What takes a place, and whose.
PLACES = (
    ("Swarm, Death", "Imp", ((10, UNBURIED),)),
    ("Heavy, Death", "Brute", ((2, PALLBEARER),)),
    ("Large, Death", "Abyssal Warden", ((1, WALKING_GRAVE),)),
    ("Shooter, Death", "Corrupted Sentinel", ((1, NAILER),)),
    ("Swarm, Void", "Imp", ((3, VOIDLING), (3, VOIDLING))),
    ("Heavy, Void", "Brute", ((1, GORGE),)),
    ("Large, Void", "Abyssal Warden", ((1, GORGE), (1, SPLINTERER))),
    ("Shooter, Void", "Corrupted Sentinel", ((1, SPLINTERER),)),
)


@dataclass
class One:
    kind: Kind
    life: float
    shield: float
    away: float
    worth: bool = True
    ready_at: float = 0.0
    used: dict[str, float] = field(default_factory=dict)
    blow: Attack | None = None
    lands_at: float = 0.0
    up: bool = True
    open_until: float = -1.0
    nails: list[float] = field(default_factory=list)
    shed: int = 0
    stepped_at: float = -1e9
    risen: bool = False


@dataclass
class Result:
    seconds: float = 0.0
    lost: float = 0.0
    kills: int = 0
    warnings: int = 0
    opened: int = 0
    trick: float = 0.0      #: how often what makes this creature different from every other was seen


def base() -> tuple[float, float, float]:
    """An average Common creature's health, blow and armour at this tier."""
    e = es.stats_on_floor("Common", TIER, "Cataclysm", kind="Imp")
    imp = es.archetype("Imp")
    armored = es.stats_on_floor("Common", TIER, "Cataclysm", kind="Brute")
    return (e.health / imp.health_share, e.damage_per_hit / imp.damage_share,
            armored.armor / es.archetype("Brute").armor_share)


HEALTH, BLOW, ARMOR = base()
#: The share of a blow the reference character takes, and that character's health with its shield.
PLAYER = rb.defender(TIER)
PLAYERS_LIFE = PLAYER.health + PLAYER.energy_shield


def passes(kind: Kind) -> float:
    """What armour, resistance and evasion leave of the player's blows on average."""
    armor = dmg.armor_reduction(ARMOR * kind.armor, TIER)
    armor = armor / 100.0 if armor > 1.0 else armor
    return (1.0 - armor) * (1.0 - kind.resistance / 100.0) * (1.0 - kind.evasion / 100.0)


TAKEN = {}


def costs(kind: Kind, attack: Attack) -> float:
    """The share of the reference character's life one of its blows takes, after everything that character stops."""
    average = BLOW * kind.damage * (1.0 + kind.crit_chance / 100.0 * (kind.crit / 100.0 - 1.0)) * attack.percent / 100.0
    key = round(average, 3)
    if key not in TAKEN:
        TAKEN[key] = dmg.average_damage_taken(dmg.Attacker(damage=average, damage_type="Demonic"), PLAYER) / PLAYERS_LIFE
    return TAKEN[key]


def new(kind: Kind, away: float) -> One:
    return One(kind, HEALTH * kind.health, HEALTH * kind.health * kind.shield, away, up=not kind.under_ground)


def fight(groups, strength: float, steps_out: float, rng: random.Random) -> Result:
    """One fight. `steps_out`: the share of marked attacks the player walks out of, which costs the time it takes."""
    result = Result()
    alive: list[One] = []
    for count, kind in groups:
        # A SHOOTER'S GROUP STANDS AT ITS RANGE when it notices.
        alive += [new(kind, max(NOTICED_AT, kind.keeps_at) + rng.uniform(-1.0, 1.0)) for _ in range(count)]
    now = 0.0
    walks_until = 0.0
    while alive and now < 240.0:
        now += STEP
        rising = sum(1 for o in alive if o.blow and o.blow.name == "Comes up")
        for o in alive:
            k = o.kind
            if o.blow:
                if o.blow.name == "Comes up":
                    o.away = max(0.5, o.away - k.speed * STEP)
                if now >= o.lands_at:
                    attack, o.blow = o.blow, None
                    result.trick += attack.name in TRICKS
                    if attack.name == "Comes up":
                        o.up = True
                    if attack.name == k.open_after:
                        o.open_until = now + k.open_for
                        result.opened += 1
                    if k.nails and attack.name == "Coffin nail":
                        o.nails = [t for t in o.nails if now - t < 8.0] + [now] * k.nails
                    marked = attack.way_out > 0.0
                    if not marked or rng.random() >= steps_out:
                        result.lost += costs(k, attack)
                continue
            if now < o.ready_at:
                continue
            if k.steps_away and o.away <= k.steps_away and now - o.stepped_at >= 10.0:
                o.stepped_at, o.away, o.ready_at = now, 8.0, now + 0.5
                result.trick += 1
                continue
            for attack in k.attacks:
                if o.away > attack.reach or now - o.used.get(attack.name, -1e9) < attack.every:
                    continue
                if attack.name == "Comes up" and (o.up or rising >= RISE_AT_ONCE):
                    continue
                if attack.name == "Claw" and not o.up:
                    continue
                if attack.name == "Chains":
                    if len([t for t in o.nails if now - t < 8.0]) < 3:
                        continue
                    o.nails = []
                rising += attack.name == "Comes up"
                o.used[attack.name] = now
                o.blow, o.lands_at, o.ready_at = attack, now + attack.lands, now + attack.busy
                if attack.way_out > 0.0:
                    result.warnings += 1
                    if steps_out > 0.0:
                        # WALKING OUT IS TIME NOT SPENT STRIKING; two marks at once are left with one walk.
                        walks_until = max(walks_until, now + steps_out * attack.way_out / WALKS)
                break
            else:
                stands = k.keeps_at or min(a.reach for a in k.attacks)
                o.away = max(min(o.away, stands), o.away - k.speed * STEP)
        if now < walks_until:
            continue
        near = sorted((o for o in alive if o.away <= REACH and not (o.kind.deep and o.blow and not o.up)), key=lambda o: o.away)
        if not near:
            closer = WALKS * STEP
            for o in alive:
                o.away = max(0.5, o.away - closer)
            continue
        for o in near[:STRIKES]:
            k = o.kind
            share = k.open_share if now < o.open_until else k.guard
            hurt = strength * STEP * passes(k) * share
            taken = min(o.shield, hurt)
            o.shield -= taken
            o.life -= hurt - taken
            while o.shed < len(k.sheds) and o.life <= HEALTH * k.health * k.sheds[o.shed]:
                o.shed += 1
                for _ in range(2):
                    child = new(replace(UNBURIED, under_ground=False), 1.0)
                    child.worth, child.up, child.ready_at = False, True, now + 1.8
                    alive.append(child)
                    result.trick += 0.5
        for o in [o for o in alive if o.life <= 0.0]:
            alive.remove(o)
            result.kills += o.worth
    result.seconds = now
    return result


def average(groups, strength: float, steps_out: float) -> Result:
    total = Result()
    rng = random.Random(20261224)
    for _ in range(RUNS):
        one = fight(groups, strength, steps_out, rng)
        for name in vars(total):
            setattr(total, name, getattr(total, name) + getattr(one, name))
    for name in vars(total):
        setattr(total, name, getattr(total, name) / RUNS)
    return total


def strength_at(kills_per_minute: float) -> float:
    """The player's damage a second at which the five Demonic groups die at that pace, half the marks walked out of."""
    low, high = 1.0, 1e9
    for _ in range(40):
        middle = (low * high) ** 0.5
        seconds = kills = 0.0
        for count, kind in DEMONS.values():
            one = average(((count, kind),), middle, 0.5)
            seconds, kills = seconds + one.seconds, kills + one.kills
        if kills / seconds * 60.0 < kills_per_minute:
            low = middle
        else:
            high = middle
        if high / low < 1.01:
            break
    return (low * high) ** 0.5


def main() -> None:
    global RUNS
    runs, RUNS = RUNS, 8
    paces = {pace: strength_at(pace) for pace in (KILLS_PER_MINUTE, KILLS_PER_MINUTE / 2.0)}
    RUNS = runs
    print(f"tier {TIER}; an average Common creature: {HEALTH:.0f} health, a blow of {BLOW:.0f}; the player {PLAYERS_LIFE:.0f}")
    for pace, strength in paces.items():
        print(f"\n=== {pace:.0f} kills a minute of fighting = {strength / HEALTH:.2f} average healths a second on each of {STRIKES}")
        print(f"{'place':16}{'who':34}{'kills':>6}{'seconds':>9}{'lost: stands':>14}{'half out':>10}{'all out':>9}"
              f"{'marks':>7}{'opened':>8}")
        for place, old, groups in PLACES:
            count, kind = DEMONS[old]
            for who in (((count, kind),), groups, as_built(groups)):
                stands, half, out = (average(who, strength, share) for share in (0.0, 0.5, 1.0))
                name = " + ".join(f"{n} {k.name}" for n, k in who)
                name = ("* " if who is not groups and place and who != ((count, kind),) else "  ") + name
                print(f"{place:16}{name:34}{half.kills:6.0f}{half.seconds:9.1f}{stands.lost * 100:13.1f}%"
                      f"{half.lost * 100:9.1f}%{out.lost * 100:8.1f}%{half.warnings:7.1f}{half.opened:8.1f}")
        for name, places in (("Demonic", None), ("Death", "Death"), ("Void", "Void"), ("* Death", "Death"), ("* Void", "Void")):
            if places is None:
                rows = [((c, k),) for c, k in DEMONS.values()]
            else:
                rows = [as_built(g) if name[0] == "*" else g for p, _, g in PLACES if p.endswith(places)] + [(DEMONS["Hellhound"],)]
            total = [average(r, strength, 0.5) for r in rows]
            seconds, kills = sum(t.seconds for t in total), sum(t.kills for t in total)
            PACES[pace, name] = kills / seconds * 60.0
            print(f"one of each group, {name:8}: {kills:4.0f} kills in {seconds:5.1f} s = {kills / seconds * 60.0:4.0f} a minute; "
                  f"{sum(t.lost for t in total) / seconds * 100.0:5.2f}% of a life lost a second")

    print("\n=== how often its own trick is seen before it dies, at 72 kills a minute, for each creature of the group")
    print("    (comes up, coffin blow, chains, a coffin falls off, bite, steps through); by rarity, whose health grows 1.85 times a step")
    print(f"{'':20}{'Common':>9}{'Elite':>9}{'Legendary':>11}{'Herald':>9}")
    for count, kind in ((10, UNBURIED), (2, PALLBEARER), (1, NAILER), (1, WALKING_GRAVE), (1, GORGE), (1, SPLINTERER)):
        for mark, who in (("  ", kind), ("* ", BUILT[kind.name])):
            seen = [average(((count, who),), paces[KILLS_PER_MINUTE] / es.HEALTH_PER_STEP ** step, 0.5).trick / count
                    for step in range(4)]
            SEEN[(mark + kind.name).strip()] = seen
            print(f"{mark + kind.name:20}{seen[0]:9.2f}{seen[1]:9.2f}{seen[2]:11.2f}{seen[3]:9.2f}")


main()
