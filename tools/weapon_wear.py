"""HOW WELL KEPT A WEAPON IS DRAWN, by its item's quality: the one formula, for the game's material (`import_weapons.py`) and for the pictures of Blender
(`models/weapon_surface.as_the_game`).

It is `gear_wear.py`'s for the armour: a place is worn where its number in the picture `Wear` (red rubbed, green dirty, blue rusted or cracked, alpha where NO
gold lies) is above the weapon's condition, and wholly so `OVER` above it. The condition is 0 for an everyday one, 1 for a legendary one, and comes from the same
place of the mesh's own numbers. TWO THINGS ARE OTHERWISE, because one material draws all seventy weapons and every part of each: what is hard and what is soft
is asked of every POINT (is it metal?), and polished steel is its own colour `POLISHED` times, or a black hammer and a bright blade would end in one grey.

THE NUMBERS WERE CHOSEN BY EYE AND MEASURED at the game's camera: a superb sword is 32 of 255 lighter than an everyday one and 60 darker than a legendary one;
on iron and hide the lower step is smaller (7). The owner on the materials: "Yes, real".
"""

from __future__ import annotations

import gear_wear

BARE, BEATEN, UNDER, POLISHED = (0.25, 0.238, 0.222), (0.58, 0.50, 0.435), (0.075, 0.068, 0.060), (2.05, 2.02, 1.97)
MIRROR, GILT_LIGHTER = 0.26, 0.75     # the roughness polished steel goes to (one that mirrors like glass is black in a dark place); how much lighter gold grows
RUST_DEEP = (0.040, 0.019, 0.011)     # where it has eaten longest: brown, and not orange
BRIGHTEST = 0.80                      # no polished place gives back more light than this
#: Hide and wood: rubbed they keep `KEPT` of their own colour and get this much light added, grey-brown and not pale as dry wood.
ADDED, KEPT, SOFT_BEATEN = (0.045, 0.034, 0.024), 0.9, (0.95, 0.95, 0.95)
USED, DULLED, OILED = 0.90, 0.10, 0.20         # a used piece has its light times this and is this much rougher; oiled wood and greased leather are this much smoother at 1
WHITE = (1.0, 1.0, 1.0)


def laid_on(g, colour, rough, metal, seen: tuple, state) -> tuple:
    """(colour, roughness, metal) at the condition `state`. `seen`: the four numbers of `Wear`. `g` does the arithmetic: nodes of the game's, of Blender's, or
    numbers; `least` is the smaller of two."""
    def step(value, low, over: float):
        """Nothing at `low`, all at `low` + `over`, softly between."""
        t = g.held(g.over(g.minus(value, low), over))
        return g.times(g.times(t, t), g.minus(3.0, g.times(t, 2.0)))

    none = lambda value: g.minus(1.0, value)  # noqa: E731
    rubbed, dirty, broken = (step(one, state, gear_wear.OVER) for one in seen[:3])
    hard, old, fresh, gold = step(metal, *gear_wear.STEEL), none(step(state, 0.0, 0.6)), step(state, 0.5, 0.5), none(seen[3])
    soil = g.times(dirty, 0.75)

    # STEEL AND GOLD
    lost = g.times(gold, g.held(g.add(rubbed, broken)))                 # the gilding is gone: the iron under it, not rubbed bright
    bare, steel, gilt = g.times(rubbed, none(lost)), g.times(fresh, seen[3]), g.times(fresh, gold)
    one = g.times(g.between(colour, g.triple(*UNDER), lost), g.between(g.triple(*WHITE), g.triple(*POLISHED), steel))
    one = g.least(g.times(one, g.add(1.0, g.times(gilt, GILT_LIGHTER))), BRIGHTEST)
    rust = g.between(g.triple(*gear_wear.RUST), g.triple(*RUST_DEEP), step(seen[2], 0.25, 0.25))
    one = g.between(g.between(one, g.triple(*BARE), g.times(bare, 0.6)), rust, broken)
    one = g.times(g.between(one, g.triple(*gear_wear.DIRT), soil), g.between(g.triple(*WHITE), g.triple(*BEATEN), old))
    dull = g.between(g.between(rough, MIRROR, g.add(steel, g.times(gilt, 0.5))), 0.28, g.times(bare, 0.7))
    dull = g.between(g.between(dull, 0.92, broken), 0.93, soil)
    shine = g.times(g.times(g.between(metal, 1.0, steel), none(broken)), none(g.times(dirty, 0.8)))

    # WOOD, HIDE, BONE, STONE
    two = g.between(colour, g.add(g.times(colour, KEPT), g.triple(*ADDED)), g.times(rubbed, 0.7))
    two = g.between(g.times(two, none(g.times(broken, 0.55))), g.triple(*gear_wear.DIRT), soil)
    dry = g.times(g.triple(1.0, 0.95, 0.88), g.dot(two, g.triple(0.2126, 0.7152, 0.0722)))
    two = g.times(g.between(two, dry, g.times(old, 0.4)), g.between(g.triple(*WHITE), g.triple(*SOFT_BEATEN), old))
    flat = g.between(g.add(g.minus(rough, g.times(rubbed, 0.02)), g.times(broken, 0.12)), 0.93, soil)
    flat = g.minus(g.add(flat, g.times(old, 0.1)), g.times(fresh, OILED))

    used = none(fresh)
    new = g.times(g.between(two, one, hard), g.add(1.0, g.times(g.times(used, none(old)), USED - 1.0)))
    return new, g.least(g.held(g.add(g.between(flat, dull, hard), g.times(used, DULLED))), 0.95), g.times(hard, shine)
