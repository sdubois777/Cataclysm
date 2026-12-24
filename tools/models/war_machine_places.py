"""How each part of War's machines lies before it opens, how it moves, and what is shown when. Plain Python, no Blender.

    python tools/models/war_machine_places.py <file.json>

The models are made as they stand OPEN. Every part turns about its own middle, which `war_machines.py` gives it, so its open place is that
middle and no turn. `CLOSED` says where it is before: moved by so many cm from its open place, turned by degrees round x, y and z of the
machine (x ahead, y left, z up; first x, then y, then z), and how large. The second pair says when it moves: from, and for how many seconds after the placing.
FIRST THOUGHTS, chosen without seeing them move: they are numbers to be corrected in the game.
"""

from __future__ import annotations

import json
import pathlib
import sys

from war_machines import MACHINES

#: (moved by, turned by, size), then (starts, lasts). A part not named here is there from the first moment, as it stands.
CLOSED = {
    "Ballista": {"base": (((0, 0, -46), (0, 0, 0), 1.0), (0.0, 0.12)), "head": (((0, 0, -34), (0, 0, 90), 0.85), (0.08, 0.27)),
                 "bolt": (((-40, 0, 0), (0, 0, 0), 1.0), (0.32, 0.12))},
    "BoltTurret": {"post": (((0, 0, -16), (0, 0, 0), 1.0), (0.05, 0.15)), "leg1": (((0, 0, -16), (0, 0, 0), 0.35), (0.05, 0.2)),
                   "leg2": (((0, 0, -16), (0, 0, 0), 0.35), (0.08, 0.2)), "leg3": (((0, 0, -16), (0, 0, 0), 0.35), (0.11, 0.2)),
                   "head": (((0, 0, -28), (0, -80, 0), 0.6), (0.15, 0.22)), "bolt": (((-14, 0, 0), (0, 0, 0), 1.0), (0.34, 0.08))},
    "SpikePost": {"post": (((0, 0, -104), (0, 0, 0), 1.0), (0.0, 0.14)), "spike": (((-52, 0, 0), (0, 0, 0), 1.0), None)},
    "StakePlate": {"plate": (((0, 0, 14), (0, 9, 0), 1.0), (0.0, 0.1)), "stake1": (((-34, 0, -112), (0, 0, 0), 1.0), None),
                   "stake2": (((-34, 0, -112), (0, 0, 0), 1.0), None), "stake3": (((-34, 0, -112), (0, 0, 0), 1.0), None)},
    "GutWire": {"peg1": (((0, 0, 60), (0, 0, 0), 1.0), (0.0, 0.1)), "peg2": (((0, 0, 60), (0, 0, 0), 1.0), (0.06, 0.1)),
                "wire": (((0, 0, -60), (0, 0, 0), 1.0), (0.14, 0.08))},
    "Mine": {"earth": (((0, 0, -6), (0, 0, 0), 0.6), (0.0, 0.15)), "lid": (((0, 0, 0), (0, 0, -40), 1.0), (0.38, 0.12))},
    "KnifePot": {"pot": (((0, 0, 40), (0, 0, 120), 1.0), (0.0, 0.12)), "knives": (((0, 0, 0), (0, 0, 0), 0.62), (0.15, 0.1))},
    "BladeTrap": {"base": (((0, 0, 30), (0, 0, 0), 1.0), (0.0, 0.1)), "wheel": (((0, 0, 30), (0, 0, -160), 0.8), (0.0, 0.2)),
                  "sickle1": (((0, 0, 0), (0, 0, 110), 1.0), (0.18, 0.15)), "sickle2": (((0, 0, 0), (0, 0, 110), 1.0), (0.2, 0.15)),
                  "sickle3": (((0, 0, 0), (0, 0, 110), 1.0), (0.22, 0.15))},
    "Winch": {"frame": (((0, 0, 34), (0, 0, 0), 1.0), (0.0, 0.12)), "drum": (((0, 0, 34), (0, 200, 0), 1.0), (0.0, 0.4))},
    "TripMine": {"box": (((0, 0, 24), (0, 0, 0), 1.0), (0.0, 0.1)), "pegs": (((0, 0, 24), (0, 0, 0), 0.75), (0.0, 0.16))},
    "TailMine": {"leg1": (((0, 0, 0), (0, 0, 0), 0.25), (0.0, 0.14)), "leg2": (((0, 0, 0), (0, 0, 0), 0.25), (0.03, 0.14)),
                 "leg3": (((0, 0, 0), (0, 0, 0), 0.25), (0.06, 0.14))},
    "BoltTrap": {"base": (((0, 0, 20), (0, 0, 0), 1.0), (0.0, 0.1)), "table": (((0, 0, 20), (0, 0, -90), 1.0), (0.0, 0.3)),
                 "bow": (((-9, 0, 0), (0, 0, 0), 0.8), (0.3, 0.15)), "bolt": (((-22, 0, 0), (0, 0, 0), 1.0), (0.4, 0.08))},
    "TrapLid": {"frame": (((0, 0, 14), (0, 0, 0), 1.0), (0.0, 0.12)), "lid": (((0, 0, 14), (0, 0, 0), 1.0), (0.0, 0.12)),
                "bolts": (((9, 0, 14), (0, 0, 0), 1.0), (0.2, 0.1))},
    "Gadget": {"frame": (((0, 0, -30), (0, 0, 0), 0.7), (0.0, 0.2)), "arm": (((0, 0, -30), (0, 75, 0), 0.7), (0.1, 0.25)),
               "weapon": (((0, 0, -30), (0, 75, 0), 0.7), (0.1, 0.25))},
    "Banner": {"pole": (((0, 0, 90), (0, 0, 0), 1.0), (0.0, 0.1)), "cloth": (((0, 0, 90), (0, 0, 0), 0.3), (0.0, 0.3))},
    "ShieldWall": {"shield": (((0, 0, 30), (0, 0, 0), 1.0), (0.0, 0.1)), "left": (((0, 0, 0), (0, 0, 88), 1.0), (0.1, 0.25)),
                   "right": (((0, 0, 0), (0, 0, -88), 1.0), (0.14, 0.25))},
    # EACH PANEL LIES FOLDED ON THE ONE BEFORE IT, and so small that nobody sees it until its turn comes.
    "ShieldWallRound": {"shield": (((0, 0, 30), (0, 0, 0), 1.0), (0.0, 0.1))} | {
        f"{name}{k + 1}": (((0, 0, 0), (0, 0, side * (152.7 if k else 88)), 0.1 if k else 1.0), (0.08 + 0.14 * k, 0.14))
        for side, name in ((1, "left"), (-1, "right")) for k in range(3)},
    "StandingSword": {"rut": (((0, 0, -8), (0, 0, 0), 1.0), (0.0, 0.1)), "splinters": (((0, 0, -30), (0, 0, 0), 1.0), (0.05, 0.15))},
    "WhipPost": {"post": (((0, 0, 40), (0, 0, 0), 1.0), (0.0, 0.08)), "lash": (((0, 0, 0), (0, 0, 0), 0.15), (0.06, 0.2))},
    "DroppedAxe": {},
}
CLOSED["PlatedBallista"] = CLOSED["Ballista"] | {"plates": (((0, 0, -34), (0, 0, 90), 0.85), (0.08, 0.27))}

#: What a part does while the machine stands. `head` turns toward the enemy, in steps; `with_head` is fixed to it; `shot` leaves when it shoots.
DOES = {
    "Ballista": {"head": "head: turns to the enemy, rocks back 14 cm at a shot and returns in 0.5 s", "bolt": "shot: gone after a shot, slides in from behind in the last 0.4 s before the next"},
    "PlatedBallista": {"head": "head: as the Ballista's", "plates": "with_head", "bolt": "shot: as the Ballista's"},
    "BoltTurret": {"head": "head: turns to the enemy in steps, rocks back 5 cm at a shot", "bolt": "shot: back in place after 0.3 s"},
    "SpikePost": {"spike": "stabs: from closed to open in 0.06 s at a strike, back in 0.4 s; the whole machine turns to the enemy, unseen, while the spike is in"},
    "StakePlate": {"stake1": "set off: rises in 0.1 s, NOT at the plate but around the enemy that set it off, 100 cm from it, leaning inward; three or more around it",
                   "stake2": "as stake1", "stake3": "as stake1"},
    "GutWire": {"wire": "set off: hidden; the effect draws it as it pulls shut", "peg1": "falls outward when it is set off", "peg2": "falls outward when it is set off"},
    "Mine": {"pot": "set off: jumps up 60 cm in 0.1 s with the lid, then both are hidden and the effect takes over", "lid": "armed: lifted to z = 4.5 cm, 3.5 above where it is modeled, and stays so. Goes up with the pot"},
    "KnifePot": {"knives": "set off: hidden, the effect throws them", "lid": "falls off when it is set off"},
    "BladeTrap": {"wheel": "whips round once, 360 degrees in 0.25 s, for each enemy", "sickle1": "with the wheel; swings outward by up to 40 degrees while it turns", "sickle2": "as sickle1", "sickle3": "as sickle1"},
    "Winch": {"drum": "set off: spins, 900 degrees a second about y, while it pulls"},
    "TripMine": {"box": "set off: hidden, the effect takes over"},
    "TailMine": {"tail": "set off: hidden, the effect takes over"},
    "BoltTrap": {"table": "head: whips round to the enemy in 0.06 s when it is set off", "bow": "with_head; slack (as closed) after the shot", "bolt": "shot; with_head"},
    "TrapLid": {"bolts": "armed: open, as it stands. Before that and after it, closed", "lid": "set off: flies open round y by -115 degrees in 0.08 s, falls back after 0.5 s"},
    "Gadget": {"arm": "head: turns to the enemy; for each cast it swings round y from -50 to +35 degrees in 0.15 s", "weapon": "with the arm. THE PLAYER'S OWN WEAPON MODEL TAKES ITS PLACE when there is one"},
    "Banner": {"cloth": "moves by its material (red of the corner colour = how far from the pole)"},
    "ShieldWall": {"shield": "the player's own shield model may take its place"}, "ShieldWallRound": {"shield": "as the straight wall's"},
    "StandingSword": {"sword": "THE PLAYER'S OWN GREATSWORD TAKES ITS PLACE when it has a model; there from the first moment, leaves for the hand after 5 s"},
    "WhipPost": {"lash": "turns about z, one turn for each lash"},
    "DroppedAxe": {"axe": "the player's own axe model takes its place, as today", "strap": "moves by its material; always shown, laid on the grip"},
}
#: Which skill or thing sets it down.
FOR = {
    "Ballista": "War_Spear, Ballista", "PlatedBallista": "War_Spear, Iron Fortress: its two ballistas", "SpikePost": "War_Spear, Iron Fortress: its three posts",
    "StakePlate": "War_Spear, Impaler", "GutWire": "War_Dagger, Gut Wire", "Mine": "War_Dagger, Proximity Mine", "KnifePot": "War_Dagger, Death by a Thousand Cuts: five",
    "BladeTrap": "War_Dagger, Vanishing Trap", "Winch": "War_Whip, Snare Line", "TripMine": "War_Crossbow, Grapple", "TailMine": "War_Crossbow, Artillery Barrage: eighteen or more",
    "BoltTurret": "War_Crossbow, Bolt Turret", "BoltTrap": "War_2H_Crossbow, Bolt Trap", "StandingSword": "War_Greatsword, Sundering Throw",
    "ShieldWall": "War_Shield, Shield Wall", "ShieldWallRound": "War_Shield, Shield Wall with the enchantment that bends it round the caster", "Banner": "War_Greatsword, War Shout with its enchantment", "DroppedAxe": "War_Axe, Cleaving Blow with its enchantment",
    "WhipPost": "War_Whip, Whirlwind of Steel with its enchantment", "TrapLid": "any skill turned into a trap", "Gadget": "any skill turned into a gadget",
}


def places():
    told = {}
    for name, make in MACHINES.items():
        parts = {}
        for part, (_, middle) in make().items():
            closed, when = CLOSED[name].get(part, (None, None))
            parts[part] = {"file": f"{name}_{part}.fbx", "material": "cloth, both sides" if part == "cloth" else "machine", "open_at": [float(a) for a in middle],
                           "closed": closed and {"moved": closed[0], "turned": closed[1], "size": closed[2]},
                           "opens": when and {"starts": when[0], "lasts": when[1]}, "does": DOES.get(name, {}).get(part)}
        told[name] = {"for": FOR[name], "parts": parts}
    return told


if __name__ == "__main__":
    pathlib.Path(sys.argv[1]).write_text(json.dumps(places(), indent=1), encoding="utf-8", newline="\n")
