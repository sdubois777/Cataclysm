"""Death's silent village: its SCENES. Numbers only, no Blender.

A scene is a small place of 10 to 20 m that people arranged, with one reason: the graves they dug up in rows, the coffin maker's yard, the
table before a house. Each is COMPOSED BY HAND here, in four variants and more where it stands in the open (five of the bones and of
the trestles), so that nothing comes back in one walk; `village_plan.py` sets it down WHOLE, turned and mirrored, the same variant
three times a floor at the most; nothing of a scene is strewn outside it. What lies between two scenes is not a thing but a way: footprints, cart tracks, the
marks of a coffin that was dragged.

A scene is written as the camera sees it at turn 0: `a` is metres to the RIGHT, `b` metres AWAY from the camera. A thing is (piece, a, b,
turn, kind, metres above the ground); a piece's own X lies to the right at turn 0 and its own Y away, as `village_plan.set_down` has it.
"bones?" and "loose?" stand for a straight stack of bones and for loose bones of a make that is not near: the plan chooses it, so that
none comes twice in one view. Bones are not only stacked straight: `bones_heap`, `bones_fallen`, `bones_covered` and `bones_skulls`
are pieces of their own. A grave is (a, b, dug up or not), its bed's middle; a mark on the ground is (what, a, b, half its length, half its
width, turn) with what one of `MARKS`.

WHERE each kind is set down (`Scene.at`):
    "island"   an island of its own in the open ground (the rows of graves, the coffin maker's yard)
    "front"    before a house's door wall: the wall is b = 0, the door a = 0, and b < 0 is before it
    "back"     behind a house's far wall: the wall is b = 0 and b > 0 is behind it
    "door"     before the chapel's door: b is the way out of the door, the path keeps |a| < 1
    "ground"   on the walked ground, as one thing to go round (`solid`: from, to along a; half its width): what stands in it stands in
               that box, what lies flat may lie round it
    "road"     the same, with one wheel in the ruts of the road or of a track (the carts)
    "edge"     at the village's edge, outside the walked ground (the burnt house)
"""

from __future__ import annotations

import dataclasses

#: The nine, and the lot behind a house
KINDS = ("graves", "fresh", "yard", "table", "bones", "cart", "well", "steps", "burnt", "gallows", "lot")
#: Marks on the ground: where feet wore the frost off; the bare earth of a grave that was never opened; soot; a sheet of ice
MARKS = ("trodden", "earth", "soot", "ice")


@dataclasses.dataclass(frozen=True)
class Scene:
    kind: str
    name: str
    at: str
    #: its own ground: from, to to the right; from, to away
    box: tuple
    things: tuple
    graves: tuple = ()
    marks: tuple = ()
    #: where people came and went: a way leaves it for the road
    mouth: tuple = (0.0, 0.0)
    solid: tuple = ()
    #: the turns it may be set down at, in degrees; None: any
    turns: tuple | None = None
    #: how often a floor may have it; never more than `village_plan.MOST_SAME`
    most: int = 3


def S(name, a, b, turn=0.0, up=0.0):
    """Something that stands and is small."""
    return (name, float(a), float(b), float(turn), "small", float(up))


def L(name, a, b, turn=0.0):
    """Something large: a view should hold it."""
    return (name, float(a), float(b), float(turn), "large", 0.0)


def F(name, a, b, turn=0.0):
    """Something that lies flat: it stops nobody and hides nothing."""
    return (name, float(a), float(b), float(turn), "flat", 0.0)


def beds(files, ranks, dug):
    """Graves in ranks: `files` are the places to the right, `ranks` the places away with each rank's push to the right; `dug` is a row of
    0 and 1 for each rank. Every bed lies on the lattice of half a metre: an open grave's own strip of ground replaces the land there."""
    return tuple((a + push, b, bool(int(d))) for (b, push), row in zip(ranks, dug, strict=True) for a, d in zip(files, row, strict=True) if d != " ")


SCENES = (
    # 1 THE GRAVES THEY DUG UP, IN ROWS: eight to fourteen, the earth heaped beside each, what became of each lid (the pieces hold both),
    # a spade left standing, the coffins that still waited. Its beds lie as all graves do, stone away from the city: it is never turned.
    Scene("graves", "graves_two_ranks", "island", (-7.5, 9.5, -5.0, 5.8),
          (S("spade", -4.8, -1.9, 40), S("coffin_open_1", 8.2, -2.3, 82), F("lid_2", 8.4, 0.1, 64), S("cross_1", 2.4, -0.9, 8), S("cross_2", -2.6, 3.6, -14),
           S("fence_1", -4.6, 5.3, 2), S("fence_3", 4.4, 5.35, -3), F("loose?", -2.3, -0.1, 30), F("loose?", 5.3, 0.0, 200), F("rope_1", 7.6, 2.3)),
          beds((-6.0, -3.5, -1.0, 1.5, 4.0, 6.5), ((-2.5, 0.0), (2.0, 0.0)), ("111011", "101110")),
          (("trodden", 0.0, -5.0, 7.5, 1.0, 0.0), ("trodden", 7.9, 0.0, 1.3, 3.6, 0.0)), (0.5, -5.0), turns=(0.0,)),
    Scene("graves", "graves_three_ranks", "island", (-6.6, 7.6, -7.0, 7.0),
          (S("wall_1", -5.6, -2.6, 90), S("wall_2", -5.7, 2.1, 88), S("spade", 2.8, -4.1, 200), S("coffin_shut_1", 6.3, 0.1, 96), S("coffin_ajar_2", 6.4, 2.4, 83),
           F("lid_3", 6.3, -2.6, 20), S("cross_3", 5.0, 5.9, 10), F("loose?", 2.8, 2.3, 120), F("cloth_2", 6.2, 4.6, 30)),
          beds((-3.5, -1.0, 1.5, 4.0), ((-4.5, 0.0), (0.0, 0.5), (4.5, 0.0)), ("1101", "0111", "1110")),
          (("trodden", 6.2, 0.5, 1.2, 5.6, 0.0),), (6.4, -6.5), turns=(0.0,)),
    Scene("graves", "graves_long_rank", "island", (-10.0, 10.6, -5.6, 4.6),
          (S("spade", -2.3, -2.4, 300), S("spade", 2.8, -3.0, 70), S("coffin_shut_2", 4.9, -3.3, 6), S("coffin_shut_1", 7.4, -2.9, -9), S("coffin_bones_2", 6.3, -4.6, 3),
           F("planks_1", -5.4, -3.2, 20), S("fence_2", -6.4, 4.3, 1), S("fence_1", -1.9, 4.25, -2), S("fence_3", 7.1, 4.3, 3), S("cross_2", -5.4, 2.9, 12), F("loose?", 0.3, -0.6, 80)),
          beds((-8.5, -6.0, -3.5, -1.0, 1.5, 4.0, 6.5, 9.0), ((1.5, 0.0), (-3.0, 0.0)), ("10110111", "  111   ")),
          (("trodden", 0.0, -1.0, 9.5, 0.9, 0.0),), (8.6, -4.6), turns=(0.0,)),
    # ... and four old graves in a row at the wayside, never opened: the earth still heaped, two crosses, the spade, one coffin too many.
    Scene("graves", "graves_wayside", "ground", (-5.4, 5.4, -2.6, 2.4),
          (S("grave_stone_0_1", -3.9, 1.3, 98), S("grave_stone_3_2", -1.3, 1.35, 96), S("grave_stone_1_1", 1.3, 1.3, 101), S("grave_stone_4_1", 3.9, 1.35, 95), S("cross_1", -2.6, 1.2, 8),
           S("cross_3", 2.7, 1.3, -12), S("spade", 4.7, 0.2, 60), S("coffin_shut_1", 0.3, -1.25, 4), F("planks_1", -3.4, -2.0, 10), F("rope_1", 2.6, -1.9)),
          marks=(("trodden", 0.0, -1.5, 5.0, 1.0, 0.0),) + tuple(("earth", a, 0.1, 0.62, 1.15, 0.0) for a in (-4.25, -1.65, 0.95, 3.55)), mouth=(0.0, -2.4), solid=(-4.6, 5.0, 1.5)),
    Scene("graves", "graves_wayside_three", "ground", (-4.6, 4.6, -2.6, 2.4),
          (S("grave_stone_2_1", -2.7, 1.3, 97), S("grave_stone_0_2", 0.0, 1.35, 99), S("grave_stone_3_1", 2.6, 1.3, 94), S("cross_2", 1.3, 1.25, 14), S("coffin_ajar_2", -1.2, -1.25, -6),
           S("coffin_shut_2", 1.6, -1.2, 5), F("lid_1", 3.6, -1.9, 40), F("cloth_1", -3.3, -1.9, 70)),
          marks=(("trodden", 0.0, -1.5, 4.2, 1.0, 0.0),) + tuple(("earth", a, 0.1, 0.62, 1.15, 0.0) for a in (-3.05, -0.35, 2.25)), mouth=(0.0, -2.4), solid=(-3.6, 3.6, 1.5)),
    Scene("graves", "graves_wayside_two", "ground", (-3.4, 3.4, -2.6, 2.4),
          (S("grave_stone_1_2", -1.3, 1.3, 96), S("grave_stone_4_2", 1.3, 1.35, 100), S("cross_2", 0.0, 1.25, -9), S("coffin_shut_2", -0.2, -1.3, 7), S("spade", 2.4, 0.3, 50), F("rope_1", -2.3, -1.8),
           F("lid_2", 2.3, -1.7, 120)),
          marks=(("trodden", 0.0, -1.5, 3.0, 1.0, 0.0),) + tuple(("earth", a, 0.1, 0.62, 1.15, 0.0) for a in (-1.65, 0.95)), mouth=(0.0, -2.4), solid=(-2.4, 2.8, 1.5)),
    # 2 THE COFFIN MAKER'S YARD: the beam frame with its rows of coffins (the shed piece holds them), and before it the trestles with the
    # two that were never finished, planks, timber and what the plane took off. One for each of the three frames.
    Scene("yard", "yard_long", "island", (-8.8, 8.8, -12.2, 3.9),
          (L("shed_1", 0, 0), S("makers", -3.6, -9.6, 90), F("shavings_1", -3.3, -11.2, 10), F("shavings_2", -0.7, -9.2, 70), F("planks_2", 2.0, -9.7, 15), F("rails_1", 5.2, -9.5, 8),
           S("bucket", -6.6, -8.6), F("boards_1", 0.5, -11.0, 40), S("bench", 4.9, -11.2, -6)),
          marks=(("trodden", -2.4, -9.8, 5.0, 2.2, 0.0),), mouth=(1.5, -12.2), turns=(-10.0, -4.0, 5.0, 11.0)),
    Scene("yard", "yard_middle", "island", (-6.6, 6.6, -12.0, 3.9),
          (L("shed_2", 0, 0), S("makers", 2.6, -9.4, 84), F("shavings_2", 3.0, -11.0, 100), F("shavings_1", -0.2, -9.9, 30), F("planks_1", -2.8, -8.8, 80), F("rails_2", -4.4, -10.4, 95),
           S("coffin_open_2", -1.6, -10.9, 12), F("lid_4", -1.9, -9.6, 4), S("spade", 5.6, -8.4, 10)),
          marks=(("trodden", 1.0, -9.9, 4.4, 2.0, 0.0),), mouth=(-1.0, -12.0), turns=(-12.0, -5.0, 6.0, 10.0)),
    Scene("yard", "yard_short", "island", (-5.2, 5.2, -12.0, 3.9),
          (L("shed_3", 0, 0), S("makers", 0.4, -9.3, 97), F("shavings_1", 0.2, -11.0, 170), F("planks_2", 3.6, -9.6, 60), F("rails_1", -3.6, -8.6, 86), S("bucket", 2.9, -8.2),
           F("boards_1", -2.6, -10.8, 10)),
          marks=(("trodden", 0.2, -9.8, 3.6, 2.0, 0.0),), mouth=(0.0, -12.0), turns=(-11.0, -6.0, 4.0, 12.0)),
    # ... and where a maker set up his trestles in the open, nearer to those who needed him.
    Scene("yard", "trestles_planks", "ground", (-3.6, 5.0, -3.2, 2.6),
          (S("makers", 0, 0, 90), S("bucket", -2.0, 1.2), F("shavings_1", 0.6, -2.5, 15), F("planks_2", 4.4, 0.2, 80), F("boards_1", -2.9, -1.6, 30)),
          marks=(("trodden", 0.5, -0.4, 3.6, 2.4, 0.0),), mouth=(0.5, -3.0), solid=(-2.5, 3.5, 1.7)),
    Scene("yard", "trestles_timber", "ground", (-3.6, 5.2, -3.0, 3.0),
          (S("makers", 0, 0, 84), S("bench", 2.6, 1.2, 12), F("shavings_2", -0.4, 2.4, 100), F("rails_2", 4.5, -0.6, 95), F("planks_1", -3.0, 1.2, 40)),
          marks=(("trodden", 0.6, 0.3, 3.6, 2.4, 0.0),), mouth=(0.5, -2.8), solid=(-2.5, 3.5, 1.7)),
    # 3 BEFORE A HOUSE: the table as they left it at the evening meal, a bench, the door off its hinges. The way to the door stays free.
    Scene("table", "table_laid", "front", (-4.4, 4.8, -3.6, 0.0),
          (S("table", 2.6, -1.7, 0), S("bench", -2.9, -0.45, 2), S("door_1", -1.15, -0.15, 0), S("bucket", 1.25, -0.6), S("crate", 4.1, -1.0, 20), F("cloth_2", 3.9, -2.9, 40)),
          mouth=(0.0, -3.6)),
    Scene("table", "table_door_down", "front", (-4.4, 4.4, -3.6, 0.0),
          (F("door_2", 0.6, -2.3, 68), S("table", -2.7, -1.9, 8), S("bench", -2.8, -3.25, 5), F("bucket_down", 2.2, -1.0), S("crate", 3.1, -1.0, -15), F("rope_1", 1.7, -2.8)),
          mouth=(-0.6, -3.6)),
    Scene("table", "table_two_benches", "front", (-4.2, 4.6, -3.6, 0.0),
          (S("table", 2.7, -1.9, 90), S("bench", 1.25, -1.9, 92), S("bench", 4.05, -1.8, 86), S("door_1", -1.15, -0.15, 0), F("straw_1", -2.7, -1.7, 20), S("crate", -2.9, -0.8, 170)),
          mouth=(0.0, -3.6)),
    # ... and the long table in the open, where the village ate together on its last evening.
    Scene("table", "table_in_the_open", "ground", (-3.6, 3.6, -2.6, 2.6),
          (S("table", -1.0, 0.1, 0), S("table", 1.0, 0.0, 180), S("bench", -1.1, -1.5, 3), S("bench", 1.2, 1.45, -4), S("crate", 2.5, -0.9, 30), F("cloth_2", -2.9, 1.2, 20), F("straw_1", 2.6, 1.9)),
          marks=(("trodden", 0.0, 0.0, 3.4, 2.4, 0.0),), mouth=(0.0, -2.4), solid=(-2.2, 3.0, 1.75), most=2),
    Scene("table", "table_overturned_bench", "ground", (-3.6, 3.6, -2.6, 2.6),
          (S("table", 0.3, 0.2, 6), S("bench", 0.2, -1.4, 9), S("bench", -1.6, 0.9, 80), S("bucket", 1.6, 1.2), F("bucket_down", -2.7, -1.2), F("cloth_1", 2.6, -1.3, 50), F("rope_1", -1.2, 2.1)),
          marks=(("trodden", 0.0, 0.0, 3.2, 2.4, 0.0),), mouth=(0.0, -2.4), solid=(-2.0, 2.0, 1.75), most=2),
    # 4 BONES STACKED AT THE WALL as wood is stacked for the winter, and the place where they were sorted: a cloth, a board, skulls in a row.
    Scene("bones", "bones_right", "front", (-4.4, 4.6, -3.6, 0.0),
          (S("bones?", 3.0, -0.75, 0), S("skulls", 1.35, -0.55, 0), F("cloth_1", -2.6, -2.0, 10), F("loose?", -2.5, -2.0, 0), F("loose?", -1.4, -2.9, 140), S("skulls", -3.5, -1.0, 90),
           S("bucket", -1.5, -1.0), F("planks_1", -3.7, -2.9, 30), S("bench", -2.9, -0.45, -3)),
          mouth=(0.3, -3.6), most=1),
    Scene("bones", "bones_left", "front", (-4.6, 4.4, -3.6, 0.0),
          (S("bones?", -3.1, -0.75, 0), S("spade", -1.3, -0.4, 100), F("planks_2", 2.4, -1.7, 80), F("loose?", 2.4, -1.7, 60), F("loose?", 3.5, -2.6, 0), F("loose?", 1.6, -2.9, 250),
           S("skulls", 3.6, -0.7, 0), S("skulls", 2.8, -0.5, 40), S("crate", 1.3, -0.9, 10), F("cloth_2", 3.4, -1.3, 75)),
          mouth=(-0.2, -3.6), most=1),
    # ... and at a piece of dry wall in the open, where they sorted them on a cloth before they stacked them.
    Scene("bones", "bones_at_dry_wall", "ground", (-3.6, 3.8, -3.2, 1.4),
          (S("wall_1", 0.0, 0.5, 0), S("bones?", -0.5, -0.5, 0), S("skulls", 1.6, -0.2, 0), S("skulls", 2.1, -0.4, 60), S("bucket", -2.3, -0.4), F("cloth_1", 2.3, -1.9, 15), F("loose?", 2.3, -1.9, 0),
           F("loose?", 0.9, -2.6, 100), F("planks_1", -2.4, -2.4, 60)),
          marks=(("trodden", 0.6, -1.8, 3.2, 1.6, 0.0),), mouth=(0.5, -3.0), solid=(-2.6, 2.6, 1.9), most=1),
    Scene("bones", "bones_sorted", "ground", (-3.8, 3.6, -3.0, 1.6),
          (S("wall_2", 0.0, 0.6, 3), S("bones_skulls", 0.7, -0.2, 0), S("skulls", -1.4, -0.1, 30), S("crate", -2.2, -0.6, 20), F("cloth_2", -2.2, -2.0, 80), F("loose?", -2.2, -2.0, 30), F("loose?", -0.6, -2.5, 200),
           F("loose?", 1.6, -2.4, 300), S("spade", 2.3, 0.0, 30)),
          marks=(("trodden", -0.4, -1.8, 3.2, 1.6, 0.0),), mouth=(-0.4, -2.8), solid=(-2.6, 2.6, 1.9), most=1),
    # 5 A CART STUCK AT THE ROAD, loaded with coffins (the cart piece holds them), and those that slid off its back when it stopped.
    Scene("cart", "cart_slid", "road", (-4.2, 6.0, -2.4, 2.4),
          (L("cart_1", 0, 0), S("coffin_shut_2", 2.9, 0.3, 12), S("coffin_ajar_1", 3.9, -0.55, -24), S("coffin_open_2", 4.3, 0.75, 60), F("lid_3", 5.3, -0.4, 100), F("straw_1", 3.3, 1.6, 30)),
          marks=(("trodden", 3.2, 0.0, 3.2, 2.2, 0.0),), mouth=(5.6, 0.0), solid=(-4.0, 4.9, 1.45)),
    Scene("cart", "cart_tipped", "road", (-4.2, 6.0, -2.4, 2.4),
          (L("cart_2", 0, 0), S("coffin_bones_1", 3.1, -0.3, -15), S("coffin_shut_1", 2.7, 0.85, 35), F("lid_1", 4.7, 0.5, 80), F("loose?", 4.2, -0.9, 20), F("rope_1", 2.0, -1.7),
           F("wheel_down", -1.6, 1.95)),
          marks=(("trodden", 3.0, 0.0, 3.0, 2.0, 0.0),), mouth=(5.4, 0.2), solid=(-4.0, 4.6, 1.45)),
    # ... and the coffins that were set down at the wayside for a cart that never came for them.
    Scene("cart", "cart_never_came", "ground", (-3.4, 3.6, -2.4, 2.4),
          (S("coffin_shut_1", -1.6, 0.0, 88), S("coffin_shut_2", -0.5, 0.1, 93), S("coffin_ajar_1", 0.6, -0.1, 90), S("coffin_bones_2", 1.7, 0.1, 86), F("lid_2", 2.9, 0.4, 70), F("straw_1", 0.0, 1.9, 10),
           F("rope_1", -2.8, -0.6)),
          marks=(("trodden", 0.0, -1.6, 3.0, 1.2, 0.0),), mouth=(0.0, -2.2), solid=(-2.2, 2.3, 1.25)),
    # ... three of them side by side and a fourth laid across, as high as a cart's bed, ready to be lifted on ...
    Scene("cart", "coffins_stacked", "ground", (-3.2, 3.2, -2.4, 2.4),
          (S("coffin_shut_2", -0.8, 0.0, 91), S("coffin_shut_1", 0.0, 0.05, 88), S("coffin_shut_2", 0.8, -0.05, 93), S("coffin_shut_1", 0.0, 0.0, 4, 0.42), S("spade", 1.7, 0.7, 40),
           F("rope_1", -2.2, -0.8), F("straw_1", 0.4, -1.8, 60), F("lid_3", 2.4, -1.2, 25)),
          marks=(("trodden", 0.0, -1.5, 2.8, 1.1, 0.0),), mouth=(0.0, -2.2), solid=(-1.8, 2.0, 1.3)),
    # ... and two that somebody dragged apart and opened to see who lay in them.
    Scene("cart", "coffins_opened", "ground", (-3.4, 3.4, -2.4, 2.4),
          (S("coffin_open_1", -1.2, 0.2, 70), S("coffin_bones_1", 0.9, -0.1, 108), F("lid_1", -2.4, -0.9, 35), F("lid_4", 2.3, 0.9, 150), F("cloth_2", 0.0, -1.5, 20), F("loose?", 0.2, 1.5, 60),
           F("bucket_down", -0.3, 1.2, 30)),
          marks=(("trodden", 0.0, 0.0, 3.0, 1.8, 0.0),), mouth=(0.0, -2.2), solid=(-2.2, 2.0, 1.3)),
    # 6 THE WELL: its rope cut and lying, the buckets, and the water they spilt frozen where it ran.
    Scene("well", "well_spilt", "ground", (-3.6, 3.6, -3.8, 3.2),
          (L("well", 0, 0), F("rope_1", 1.95, -0.6, 30), S("bucket", -1.85, 0.5), F("bucket_down", 2.7, 1.2), F("stones_1", -2.8, -1.3, 50)),
          marks=(("trodden", 0.0, 0.0, 3.4, 3.0, 0.0), ("ice", 0.7, -2.7, 1.7, 1.0, 12.0)), mouth=(0.0, -3.4), solid=(-2.2, 2.2, 1.5)),
    Scene("well", "well_board", "ground", (-3.8, 3.6, -3.6, 3.6),
          (L("well", 0, 0), S("bucket", 1.75, -0.8), F("rope_1", -2.3, 0.4, 200), F("bucket_down", -2.5, -1.7, 90), F("planks_1", 2.7, 1.3, 100)),
          marks=(("trodden", 0.0, 0.0, 3.2, 3.2, 0.0), ("ice", -1.3, 2.5, 1.9, 0.9, -8.0), ("ice", 2.5, -2.0, 0.9, 0.6, 30.0)), mouth=(0.6, -3.4), solid=(-2.2, 2.2, 1.5)),
    # 7 THE CHAPEL'S STEPS: the coffins that waited for their burial, in two rows to both sides of the path, and the last one open.
    Scene("steps", "steps_six", "door", (-4.0, 4.0, 0.3, 7.4),
          (S("coffin_shut_1", -1.95, 1.4, 91), S("coffin_ajar_2", -1.9, 3.7, 86), S("coffin_shut_2", -2.0, 6.0, 93), S("coffin_shut_2", 1.9, 1.6, 88), S("coffin_bones_1", 1.95, 3.9, 94),
           S("coffin_open_1", 1.9, 6.2, 84), F("lid_2", 3.2, 6.4, 60), F("cloth_1", -3.4, 2.7, 15), S("bucket", 3.3, 1.0)),
          marks=(("trodden", 0.0, 3.8, 1.4, 3.8, 0.0),), mouth=(0.0, 7.4)),
    Scene("steps", "steps_seven", "door", (-4.2, 4.2, 0.3, 7.6),
          (S("coffin_ajar_1", -1.9, 1.5, 87), S("coffin_shut_1", -2.0, 3.8, 92), S("coffin_shut_2", 1.95, 1.3, 90), S("coffin_shut_1", 1.9, 3.6, 85), S("coffin_bones_2", 2.0, 5.9, 95),
           S("coffin_open_2", -2.6, 6.2, 20), F("lid_4", -3.3, 4.9, 130), F("cloth_2", 3.4, 3.0, 80), S("spade", 3.1, 6.9, 20)),
          marks=(("trodden", 0.0, 3.8, 1.4, 3.8, 0.0),), mouth=(0.0, 7.6)),
    # 8 THE BURNT HOUSE: its footing and charred posts (the piece), soot on the ground round it, and the buckets of those who came too late.
    Scene("burnt", "burnt_buckets", "edge", (-7.0, 7.0, -6.0, 6.0),
          (L("house_burnt", 0, 0), F("bucket_down", -2.8, -5.0), F("bucket_down", 0.5, -5.6, 120), F("rails_1", 3.9, -4.9, 12), F("planks_2", -4.8, -4.7, 30), F("stakes_1", 5.6, -3.2, 80)),
          marks=(("soot", 0.0, 0.3, 8.6, 6.8, 0.0),), mouth=(0.0, -6.0)),
    Scene("burnt", "burnt_beams", "edge", (-7.0, 7.0, -6.0, 6.0),
          (L("house_burnt", 0, 0), F("rails_2", -3.6, -5.0, 170), F("bucket_down", 2.6, -5.3, 40), F("boards_1", 0.2, -4.9, 0), F("planks_1", 5.0, -4.4, 110), F("rope_1", -5.6, -3.4)),
          marks=(("soot", 0.3, 0.2, 8.2, 7.0, 0.0),), mouth=(0.0, -6.0)),
    # 9 THE GALLOWS: nobody hangs on it. Three crosses for those it held, and the ring that many feet trod round it.
    Scene("gallows", "gallows_three_crosses", "ground", (-4.0, 4.4, -3.4, 3.4),
          (L("gallows", 0, 0, -20), S("cross_1", 2.9, 1.9, 12), S("cross_2", 3.6, 0.5, -20), S("cross_3", -2.9, 1.6, 30), F("rope_1", 0.9, -1.0), F("stakes_1", -1.7, -2.0, 30), S("bench", 1.3, 0.1, 80)),
          marks=(("trodden", 0.0, 0.0, 3.4, 3.0, 0.0),), mouth=(0.0, -3.2), solid=(-3.3, 4.0, 2.4)),
    Scene("gallows", "gallows_two_crosses", "ground", (-4.2, 4.0, -3.4, 3.4),
          (L("gallows", 0, 0, 25), S("cross_3", -2.8, 1.5, -10), S("cross_1", -3.4, 0.2, 16), F("rope_1", 1.4, -0.6, 60), F("planks_1", 0.6, -2.1, 20), S("bench", 1.2, 0.5, 100), F("straw_1", 2.4, 1.6)),
          marks=(("trodden", 0.0, 0.0, 3.2, 3.0, 0.0),), mouth=(0.0, -3.2), solid=(-3.8, 3.2, 2.4)),
    # BEHIND A HOUSE, where its roof hides nothing: the washing still on its line over the coffins of those who wore it; or planks and
    # rails for the next coffins under a thorn hedge.
    Scene("lot", "lot_washing", "back", (-4.2, 4.2, 0.0, 4.0),
          (S("washing", 0.0, 2.9, 3), S("coffin_shut_1", -2.3, 1.5, 4), S("coffin_ajar_1", 0.2, 1.4, -5), S("coffin_shut_2", 2.6, 1.6, 8), S("bucket", 3.6, 0.7)),
          mouth=(0.0, 4.0)),
    Scene("lot", "lot_planks", "back", (-4.2, 4.2, 0.0, 4.0),
          (S("hedge_2", 0.6, 3.0, 4), F("planks_2", -2.6, 1.0, 85), F("rails_2", 2.2, 0.9, 5), S("crate", -3.4, 2.3, 30), S("bucket_down", 3.5, 2.1, 140)),
          mouth=(0.0, 4.0)),
    # MORE VARIANTS, so that nothing comes back in one walk (step B6) --------------------------------------------------------------------
    # The graves: a third way the ranks lie, and five old graves at the wayside.
    Scene("graves", "graves_staggered", "island", (-7.6, 8.4, -7.0, 7.0),
          (S("spade", 0.2, -2.3, 30), S("coffin_shut_2", -6.9, -3.4, 92), S("coffin_bones_1", -6.8, -0.6, 86), F("lid_1", -6.9, 2.0, 100), S("cross_1", 6.4, -2.6, 9), S("cross_3", 7.3, 1.2, -16),
           S("fence_2", -3.6, 6.4, 2), S("fence_1", 2.4, 6.45, -2), F("loose?", 2.6, 2.2, 150), F("cloth_1", -6.6, 4.6, 20), F("rope_1", 6.9, 3.6)),
          beds((-6.0, -3.5, -1.0, 1.5, 4.0), ((-4.5, 0.0), (0.0, 1.0), (4.5, 0.0)), ("1 110", "11 01", " 1101")),
          (("trodden", -6.8, 0.0, 1.2, 5.6, 0.0), ("trodden", 0.0, -6.6, 6.0, 0.9, 0.0)), (-6.6, -6.6), turns=(0.0,)),
    # ... two more fields of the churchyard (step B7: all rows of graves lie in ONE churchyard, round the chapel) ...
    Scene("graves", "graves_by_the_wall", "island", (-8.6, 8.8, -5.4, 5.8),
          (S("spade", 6.6, -3.8, 120), S("coffin_ajar_1", -7.7, -1.4, 92), F("lid_1", -7.8, 1.5, 30), S("cross_1", 3.9, 0.3, -6), S("cross_3", -3.4, 4.9, 10), F("loose?", 1.3, -0.3, 160),
           F("cloth_1", 7.7, 2.4, 70), S("coffin_shut_1", 7.6, -0.9, 84)),
          beds((-5.0, -2.5, 0.0, 2.5, 5.0), ((-2.5, 0.0), (2.0, 1.0)), ("11011", "1011 ")),
          (("trodden", 0.0, -5.0, 8.0, 0.9, 0.0), ("trodden", -7.7, 0.0, 1.0, 3.4, 0.0)), (-7.0, -5.0), turns=(0.0,)),
    Scene("graves", "graves_three_by_five", "island", (-8.4, 8.6, -7.2, 7.2),
          (S("spade", -1.2, -2.2, 250), S("spade", 6.9, 2.4, 20), S("coffin_bones_2", 7.5, -3.6, 88), S("coffin_shut_2", 7.4, -0.9, 95), F("lid_4", 7.5, 4.6, 140), S("cross_2", -6.9, -2.4, 12),
           S("wall_2", -7.2, 3.2, 91), F("loose?", -1.2, 2.3, 40), F("loose?", 3.8, -2.2, 250), F("planks_2", -7.0, -5.6, 80)),
          beds((-5.0, -2.5, 0.0, 2.5, 5.0), ((-4.5, 0.0), (0.0, -0.5), (4.5, 0.0)), ("11101", "01110", "10111")),
          (("trodden", 7.4, 0.0, 1.0, 6.0, 0.0), ("trodden", 0.0, -6.8, 6.6, 0.8, 0.0)), (7.4, -6.8), turns=(0.0,)),
    # ... and THE FIELD OF FRESH GRAVES outside the churchyard's wall, because the churchyard was full: mounds of bare earth with a
    # cross of two laths, two holes dug and never filled, and the coffins that still wait beside them.
    Scene("fresh", "graves_fresh", "island", (-8.0, 9.6, -5.4, 5.8),
          (S("spade", 2.6, 0.2, 40), S("spade", 4.9, -2.6, 200), F("spade_down", -6.9, -3.9, 70), S("coffin_shut_1", 7.6, 1.6, 96), S("coffin_shut_2", 8.6, 1.9, 84), S("coffin_small_1", 7.9, -0.6, 70),
           S("cross_1", -5.9, -1.2, 4), S("cross_2", -3.6, -1.1, -8), S("cross_3", -1.0, -1.2, 6), S("cross_1", 1.4, -1.1, -3), S("cross_2", -6.1, 3.4, 9), S("cross_3", -3.4, 3.3, -5),
           S("cross_1", -1.1, 3.4, 2), F("stakes_1", 6.6, -3.9, 10), S("bucket", 5.9, 3.9), F("planks_1", 7.4, 4.4, 100)),
          beds((-6.0, -3.5, -1.0, 1.5, 4.0), ((-2.5, 0.0), (2.0, 0.0)), ("00001", "0001 ")),
          tuple(("earth", a, b, 0.75, 1.5, 0.0) for a, b in ((-6.0, -2.5), (-3.5, -2.5), (-1.0, -2.5), (1.5, -2.5), (-6.0, 2.0), (-3.5, 2.0), (-1.0, 2.0)))
          + (("trodden", 7.6, 0.6, 1.6, 4.4, 0.0), ("trodden", 0.0, -5.0, 7.0, 0.8, 0.0)), (7.6, -5.0), turns=(0.0,), most=1),
    Scene("graves", "graves_wayside_five", "ground", (-6.0, 6.0, -2.6, 2.4),
          (S("grave_stone_2_2", -4.9, 1.3, 95), S("grave_stone_0_1", -2.5, 1.35, 99), S("grave_stone_4_2", -0.1, 1.3, 96), S("grave_stone_1_1", 2.3, 1.35, 100), S("grave_stone_3_2", 4.7, 1.3, 97),
           S("cross_3", -1.3, 1.25, 10), S("cross_1", 3.5, 1.2, -8), S("coffin_small_1", -3.2, -1.2, 5), S("coffin_shut_1", 1.0, -1.25, -4), S("spade", -5.3, 0.2, 60), F("lid_3", 3.6, -1.9, 30),
           F("cloth_2", -0.9, -2.0, 60)),
          marks=(("trodden", 0.0, -1.5, 5.6, 1.0, 0.0),) + tuple(("earth", a, 0.1, 0.62, 1.15, 0.0) for a in (-5.25, -2.85, -0.45, 1.95, 4.35)), mouth=(0.0, -2.4), solid=(-5.6, 5.4, 1.5)),
    # The trestles: a coffin that was finished and never fetched; two for children; and the maker's stock of planks and lids.
    Scene("yard", "trestles_finished", "ground", (-3.8, 4.6, -3.0, 2.8),
          (S("trestles", -1.2, 0.0, 4), S("coffin_shut_2", -1.2, 0.0, 4, 0.66), S("trestles", 1.6, 0.2, -6), S("lid_2", 1.6, 0.2, -6, 0.68), S("plank_stack_2", 0.2, 1.6, 2), S("bucket", 3.0, 0.9),
           F("shavings_2", 1.3, -1.4, 20), F("lid_4", -2.9, -1.8, 70), F("planks_1", 3.7, -1.6, 50)),
          marks=(("trodden", 0.2, -0.6, 3.4, 2.2, 0.0),), mouth=(0.2, -3.0), solid=(-2.6, 3.4, 2.3)),
    Scene("yard", "trestles_small_coffins", "ground", (-3.6, 4.2, -2.8, 2.6),
          (S("trestles", -0.9, 0.2, 3), S("coffin_small_1", -0.9, 0.2, 3, 0.66), S("bench", 1.6, 0.5, -8), S("coffin_small_2", 1.6, 0.5, -8, 0.47), S("bucket", -2.2, 0.9),
           F("shavings_1", -0.6, -1.5, 30), F("boards_1", 2.9, -1.2, 20), F("cloth_1", -2.7, -1.0, 40), F("lid_1", 0.9, -1.7, 12)),
          marks=(("trodden", 0.0, -0.5, 3.2, 2.0, 0.0),), mouth=(0.0, -2.8), solid=(-2.6, 2.8, 1.5)),
    Scene("yard", "trestles_stock", "ground", (-4.0, 4.4, -3.0, 2.8),
          (S("plank_stack_1", -1.5, 0.6, 3), S("trestles", 1.7, 0.4, -5), S("lid_3", 1.7, 0.4, -5, 0.68), S("bench", -1.4, -1.0, 6), F("lid_1", 1.5, -1.5, 8), S("lid_2", 1.56, -1.44, 3, 0.07),
           F("shavings_1", 0.2, -1.9, 60), F("shavings_2", 2.6, 1.7, 10), F("rails_1", -2.6, 2.0, 4)),
          marks=(("trodden", 0.2, -0.4, 3.4, 2.2, 0.0),), mouth=(0.3, -3.0), solid=(-3.1, 2.6, 1.7)),
    # The long table: where they sat by one of theirs through the night, a cradle beside it; and two tables set at an angle.
    Scene("table", "table_wake", "ground", (-3.8, 3.8, -2.6, 2.6),
          (S("bench", -1.75, 0.2, 88), S("bench", -0.45, 0.25, 93), S("coffin_shut_1", -1.1, 0.2, 2, 0.47), S("table", 1.6, 0.3, 4), S("crate", 2.9, 0.9, 30), F("cloth_1", -2.9, -1.4, 20),
           F("straw_1", 0.3, 1.9), F("rope_1", 0.6, -1.9, 50)),
          marks=(("trodden", 0.0, 0.0, 3.4, 2.4, 0.0),), mouth=(0.0, -2.4), solid=(-2.4, 3.3, 1.75), most=2),
    Scene("table", "table_at_an_angle", "ground", (-3.6, 3.8, -2.8, 2.6),
          (S("table", -0.9, 0.3, 2), S("table", 1.5, -0.4, 92), S("bench", -1.0, 1.4, 3), S("bucket", -2.2, 1.2), F("bucket_down", 2.8, 1.5, 60), F("cloth_2", 0.6, 1.9, 100), F("rope_1", -2.7, -1.6)),
          marks=(("trodden", 0.2, 0.0, 3.2, 2.4, 0.0),), mouth=(0.0, -2.6), solid=(-2.4, 3.0, 1.75), most=2),
    # The bones: thrown on a heap as they came; a stack whose stake gave way; a stack under grave linen.
    Scene("bones", "bones_thrown", "ground", (-3.6, 3.6, -3.0, 2.2),
          (S("bones_heap", 0.2, 0.3, 0), S("spade", -1.7, 0.9, 40), S("bucket", 1.9, 0.5), S("skulls", -1.6, -0.7, 20), F("loose?", 1.9, -1.5, 0), F("loose?", -0.6, -2.0, 100), F("loose?", -2.6, 0.2, 220),
           F("cloth_2", 2.7, -0.4, 30), F("planks_2", -2.6, -1.9, 70)),
          marks=(("trodden", 0.0, -0.9, 3.0, 1.8, 0.0),), mouth=(0.3, -2.8), solid=(-2.2, 2.4, 1.6), most=1),
    Scene("bones", "bones_slid", "ground", (-3.6, 4.2, -3.0, 1.8),
          (S("bones_fallen", -0.6, 0.2, 0), S("bucket", -2.4, 0.3), S("skulls", 2.1, 0.4, 200), F("stakes_1", 3.2, 0.6, 20), F("loose?", 1.9, -1.9, 40), F("loose?", -1.5, -2.0, 160), F("rope_1", 3.1, -1.0)),
          marks=(("trodden", 0.2, -1.5, 3.2, 1.3, 0.0),), mouth=(0.4, -2.8), solid=(-2.8, 2.6, 1.3), most=1),
    Scene("bones", "bones_under_linen", "ground", (-3.6, 3.6, -3.0, 2.0),
          (S("bones_covered", 0.0, 0.3, 0), S("spade", 1.9, 0.7, 20), S("bucket", -1.9, 0.6), F("cloth_1", -2.5, -1.3, 40), F("loose?", -2.4, -1.2, 0), F("loose?", 1.6, -1.9, 80), F("planks_1", 2.8, -1.3, 110)),
          marks=(("trodden", 0.0, -1.4, 3.0, 1.4, 0.0),), mouth=(0.0, -2.8), solid=(-2.4, 2.4, 1.4), most=1),
    # The carts: one that was being unloaded; and at the wayside two for children beside two grown ones.
    Scene("cart", "cart_unloading", "road", (-4.2, 6.0, -2.4, 2.4),
          (L("cart_1", 0, 0), S("coffin_shut_1", 3.0, -0.6, 4), S("coffin_shut_2", 3.1, 0.5, -3), S("coffin_small_1", 5.0, 0.0, 80), F("rope_1", 2.2, 1.8), F("straw_1", 3.6, -1.8, 10),
           F("lid_2", 5.2, -1.9, 40)),
          marks=(("trodden", 3.2, 0.0, 3.0, 2.1, 0.0),), mouth=(5.6, 0.0), solid=(-4.0, 5.6, 1.45)),
    Scene("cart", "coffins_children", "ground", (-3.2, 3.2, -2.4, 2.4),
          (S("coffin_small_1", -1.3, 0.2, 86), S("coffin_small_2", -0.5, 0.25, 93), S("coffin_shut_1", 0.6, 0.0, 89), S("coffin_ajar_2", 1.7, 0.1, 92), S("cross_2", -2.1, 0.9, 10),
           F("cloth_1", -2.4, -1.5, 30), F("straw_1", 0.3, 1.9, 20), F("lid_2", 2.6, -1.8, 60)),
          marks=(("trodden", 0.0, -1.6, 2.8, 1.1, 0.0),), mouth=(0.0, -2.2), solid=(-2.4, 2.4, 1.3)),
    # The well: where they drew water to wash their dead; and one that ran dry, its rim fallen in.
    Scene("well", "well_washing", "ground", (-3.8, 3.8, -3.6, 3.4),
          (L("well", 0, 0), S("bench", 1.9, 0.3, 80), S("bucket", 1.6, -1.1), S("bucket", -1.7, 0.7), F("cloth_1", 3.0, -0.6, 20), F("cloth_2", -2.6, -1.9, 70), F("rope_1", -2.0, -0.9, 100)),
          marks=(("trodden", 0.0, 0.0, 3.4, 3.0, 0.0), ("ice", -0.6, -2.6, 1.5, 0.9, -10.0)), mouth=(0.0, -3.4), solid=(-2.2, 2.2, 1.5)),
    Scene("well", "well_dry", "ground", (-3.6, 3.6, -3.6, 3.2),
          (L("well", 0, 0), S("cross_1", 1.8, 0.9, 12), S("spade", -1.8, -0.8, 30), F("stones_2", 1.9, -1.6, 30), F("stones_1", -2.7, 0.9), F("rope_1", 0.9, -2.5, 40), F("bucket_down", -1.4, -2.3, 10)),
          marks=(("trodden", 0.0, 0.0, 3.0, 2.8, 0.0),), mouth=(0.4, -3.2), solid=(-2.2, 2.2, 1.5)),
    # The gallows: the coffin of the last one it held, set down under it and left open; and one that was fenced off.
    Scene("gallows", "gallows_coffin_below", "ground", (-4.0, 4.2, -3.4, 3.4),
          (L("gallows", 0, 0, 10), S("coffin_open_2", 1.3, -0.4, 8), S("cross_2", -2.6, 1.4, -14), S("bucket", -2.2, -0.6), F("lid_1", 3.0, -2.6, 50), F("rope_1", 1.2, 1.3, 20), F("straw_1", -1.2, -2.6)),
          marks=(("trodden", 0.0, 0.0, 3.4, 3.0, 0.0),), mouth=(0.0, -3.2), solid=(-3.4, 3.6, 2.4)),
    Scene("gallows", "gallows_fenced", "ground", (-4.2, 4.2, -3.4, 3.4),
          (L("gallows", 0, 0, -8), S("fence_2", -0.3, 2.0, 3), S("cross_1", 3.0, 1.2, 20), S("cross_3", 3.3, -0.4, -12), S("cross_2", 2.6, -1.7, 6), F("stakes_1", -2.2, -2.7, 40), F("rope_1", 0.8, -2.6, 80)),
          marks=(("trodden", 0.0, 0.0, 3.2, 3.0, 0.0),), mouth=(0.0, -3.2), solid=(-3.2, 3.9, 2.4)),
    # ... three old graves that somebody fenced; three coffins whose lids were taken off and stacked; two with the ropes still under
    # them, ready to be lowered; what a house held, carried out and never taken along; and washing that still hangs in the open.
    Scene("graves", "graves_fenced", "ground", (-4.4, 4.4, -2.6, 2.4),
          (S("fence_3", 0.2, 1.4, 2), S("grave_stone_3_1", -2.5, 0.9, 96), S("grave_stone_1_2", 0.0, 0.95, 99), S("grave_stone_2_2", 2.5, 0.9, 95), S("cross_1", -3.6, 0.6, -10), S("spade", 3.7, 0.3, 50),
           F("lid_4", -1.6, -1.9, 20), F("rope_1", 1.9, -1.9), F("stones_1", 3.6, -1.7, 40)),
          marks=(("trodden", 0.0, -1.6, 3.8, 0.9, 0.0),) + tuple(("earth", a, -0.3, 0.62, 1.15, 0.0) for a in (-2.85, -0.35, 2.15)), mouth=(0.0, -2.4), solid=(-3.9, 4.0, 1.6)),
    Scene("cart", "coffins_lids_off", "ground", (-3.4, 3.8, -2.4, 2.4),
          (S("coffin_open_1", -1.5, 0.0, 90), S("coffin_open_2", -0.4, 0.1, 87), S("coffin_bones_2", 0.8, 0.0, 92), F("lid_1", 2.2, 0.0, 88), S("lid_3", 2.25, 0.05, 80, 0.07), S("lid_2", 2.2, -0.05, 93, 0.14),
           F("cloth_2", -2.7, -0.6, 10), F("loose?", 0.2, -1.8, 40), F("straw_1", -0.6, 1.9, 5)),
          marks=(("trodden", 0.0, -1.6, 3.0, 1.1, 0.0),), mouth=(0.0, -2.2), solid=(-2.3, 3.0, 1.3)),
    Scene("cart", "coffins_roped", "ground", (-3.4, 3.4, -2.4, 2.4),
          (S("coffin_shut_1", -0.2, 0.6, 3), S("coffin_shut_2", 0.1, -0.6, -4), S("spade", -1.9, 0.9, 30), S("spade", 2.0, -0.2, 70), S("cross_3", 2.2, 0.9, -8), F("rope_1", -1.2, 0.5, 20),
           F("rope_1", 1.3, -0.7, 200), F("planks_2", -2.7, -1.2, 80), F("cloth_1", 2.6, -1.7, 40)),
          marks=(("trodden", 0.0, -0.2, 3.0, 1.9, 0.0),), mouth=(0.0, -2.2), solid=(-2.3, 2.5, 1.3)),
    Scene("table", "household_carried_out", "ground", (-3.6, 3.6, -2.6, 2.6),
          (S("crate", -1.2, 0.5, 15), S("bench", 0.9, 0.7, -6), S("bench", 1.0, -0.2, 84), S("bucket", -0.2, -0.6), S("bucket", 2.1, 0.5), S("door_2", -1.6, -0.7, 70, 0.03), F("cloth_2", 2.6, -1.3, 30),
           F("straw_1", -2.6, 1.3, 40), F("bucket_down", 0.4, -1.9, 100), F("rope_1", -2.7, -1.5)),
          marks=(("trodden", 0.0, 0.0, 3.2, 2.2, 0.0),), mouth=(0.0, -2.4), solid=(-2.6, 2.6, 1.6)),
    Scene("table", "household_washing", "ground", (-4.2, 4.2, -2.4, 2.4),
          (S("washing", 0.0, 0.3, 2), S("bucket", -1.4, -0.5), S("crate", 1.6, -0.4, 100), S("bench", -2.3, -0.6, 8), F("cloth_1", 0.2, -1.6, 60), F("cloth_2", 2.9, 1.5, 20), F("bucket_down", -3.0, 1.2, 30)),
          marks=(("trodden", 0.0, -0.4, 3.6, 1.8, 0.0),), mouth=(0.0, -2.2), solid=(-3.4, 3.4, 1.2)),
    # ... and three small ones, which find room where the others do not: a child's grave with its cradle beside it; a grave that was
    # marked out and never dug; and one coffin that was dropped and broke open.
    Scene("graves", "graves_child", "ground", (-2.8, 2.8, -2.2, 2.0),
          (S("grave_stone_4_1", 0.3, 0.9, 97), S("crate", -1.2, 0.5, 25), S("cross_2", 1.5, 0.7, -12), S("coffin_small_2", 0.9, -0.7, 8), F("cloth_1", -1.6, -1.2, 30), F("rope_1", 1.9, -1.5)),
          marks=(("trodden", 0.0, -0.9, 2.2, 1.0, 0.0), ("earth", -0.05, -0.1, 0.5, 0.9, 0.0)), mouth=(0.0, -2.0), solid=(-1.9, 2.1, 1.3)),
    Scene("graves", "graves_marked_out", "ground", (-3.0, 3.0, -2.2, 2.2),
          (S("spade", -1.4, 0.7, 20), S("spade", 1.6, 0.2, 75), S("coffin_shut_2", 0.1, -0.9, 3), S("cross_1", -1.9, -0.1, 14), F("rope_1", 2.1, -1.4, 60), F("stakes_1", 0.2, 1.6, 5), F("planks_1", -2.2, -1.5, 40)),
          marks=(("earth", 0.0, 0.5, 1.2, 0.55, 0.0), ("trodden", 0.0, -0.8, 2.4, 1.0, 0.0)), mouth=(0.0, -2.0), solid=(-2.2, 2.1, 1.3)),
    Scene("cart", "coffin_dropped", "ground", (-2.8, 3.0, -2.2, 2.2),
          (S("coffin_bones_1", 0.0, 0.1, 24), S("lid_1", 1.3, -0.6, 70, 0.02), S("bucket", -1.5, 0.6), F("loose?", 1.6, 0.9, 60), F("loose?", -0.9, -1.3, 200), F("cloth_2", 2.1, -1.2, 40), F("rope_1", -1.9, -0.9)),
          marks=(("trodden", 0.2, -0.2, 2.4, 1.5, 0.0),), mouth=(0.0, -2.0), solid=(-1.9, 2.0, 1.2)),
    # ... and six more small ones, so that a floor need not set the same one down a fourth time: a grave filled in again; gravestones
    # pulled and leaned together to be carted off; a coffin set on two crates to be nailed shut; a wheel that broke under a coffin; a
    # maker's trestles with only lids; a door laid down as a bier.
    Scene("graves", "graves_filled_again", "ground", (-2.8, 2.8, -2.2, 2.0),
          (S("cross_2", 0.1, 1.1, -6), S("spade", 0.9, 0.2, 60), S("bucket", -1.5, 0.4), F("spade_down", -1.2, -1.1, 30), F("stones_1", 1.8, -0.9, 20), F("rope_1", -2.0, -1.4), F("cloth_2", 1.9, 0.9, 50)),
          marks=(("earth", 0.0, 0.1, 0.6, 1.05, 0.0), ("trodden", 0.0, -1.1, 2.2, 0.9, 0.0)), mouth=(0.0, -2.0), solid=(-1.9, 2.0, 1.3)),
    Scene("graves", "graves_stones_pulled", "ground", (-3.0, 3.0, -2.2, 2.2),
          (S("grave_stone_0_1", -0.5, 0.5, 80), S("grave_stone_2_1", 0.05, 0.45, 104), S("grave_stone_1_1", 0.6, 0.6, 92), S("crate", 1.9, 0.4, 20), S("spade", -1.7, 0.6, 15), F("roots_1", -1.4, -1.0, 30),
           F("stones_2", 0.6, -1.3, 70), F("rope_1", 2.1, -1.4, 10), F("rails_1", -0.4, 1.7, 3)),
          marks=(("trodden", 0.0, -0.4, 2.6, 1.6, 0.0), ("earth", -0.2, 0.5, 1.0, 0.5, 0.0)), mouth=(0.0, -2.0), solid=(-2.2, 2.5, 1.3)),
    Scene("cart", "coffin_on_crates", "ground", (-2.8, 3.0, -2.2, 2.2),
          (S("crate", -0.8, 0.5, 4), S("crate", 0.9, 0.5, 178), S("coffin_shut_2", 0.05, 0.3, 2, 0.60), S("bucket", -1.8, -0.2), S("bench", 1.4, -0.8, 12), F("lid_2", -0.9, -1.4, 20), F("straw_1", 0.9, -1.6, 40),
           F("cloth_1", 2.3, 0.9, 60)),
          marks=(("trodden", 0.0, -0.4, 2.4, 1.6, 0.0),), mouth=(0.0, -2.0), solid=(-2.0, 2.3, 1.3)),
    Scene("cart", "coffin_and_broken_wheel", "ground", (-3.0, 3.0, -2.2, 2.2),
          (S("coffin_ajar_2", -0.3, 0.3, 14), S("crate", 1.7, 0.6, 30), S("spade", -1.9, 0.6, 40), F("wheel_down", 1.3, -1.0, 20), F("planks_2", -1.6, -1.3, 50), F("rope_1", 0.2, -1.5, 80), F("stakes_1", 2.2, -1.5, 10),
           F("straw_1", -0.2, 1.6, 30)),
          marks=(("trodden", 0.0, -0.3, 2.6, 1.7, 0.0),), mouth=(0.0, -2.0), solid=(-2.2, 2.4, 1.3)),
    Scene("yard", "trestles_lids", "ground", (-3.4, 3.6, -2.6, 2.4),
          (S("trestles", -0.8, 0.3, -4), S("lid_2", -0.8, 0.3, -4, 0.68), S("plank_stack_2", 1.6, 0.5, 6), S("bucket", -2.2, 0.7), S("bench", 0.6, -0.9, 3), F("lid_3", -1.3, -1.6, 15), F("lid_4", -1.2, -1.55, 22),
           F("shavings_2", 0.9, -1.8, 40), F("boards_1", 2.7, -1.1, 70)),
          marks=(("trodden", 0.0, -0.5, 3.0, 1.9, 0.0),), mouth=(0.0, -2.4), solid=(-2.6, 2.8, 1.4)),
    Scene("table", "household_door_as_bier", "ground", (-3.0, 3.0, -2.4, 2.2),
          (S("crate", -0.75, 0.4, 2), S("crate", 0.8, 0.4, 181), S("door_2", 0.0, 0.3, 90, 0.60), S("bench", 0.1, -0.9, 4), S("bucket", 1.9, 0.5), F("cloth_1", 0.1, 1.5, 85), F("straw_1", -2.0, -1.2, 20),
           F("rope_1", 2.1, -1.4, 30)),
          marks=(("trodden", 0.0, -0.5, 2.6, 1.7, 0.0),), mouth=(0.0, -2.2), solid=(-1.9, 2.3, 1.4)),
    # BEFORE A HOUSE, more than the table: a cradle carried out; the coffin of the one who died in it, on two benches; two that were
    # carried out and one for a child; and a door that was shut from outside, a cross before it.
    Scene("table", "table_cradle", "front", (-4.4, 4.6, -3.6, 0.0),
          (S("table", 2.9, -2.1, 3), S("crate", -2.6, -0.8, 80), S("door_1", -1.15, -0.15, 0), S("bench", -2.8, -2.4, 20), S("bucket", 1.3, -0.5), F("cloth_1", -2.9, -1.5, 30)),
          mouth=(0.0, -3.6)),
    Scene("cart", "door_coffin_on_benches", "front", (-4.4, 4.6, -3.6, 0.0),
          (S("bench", 1.6, -1.6, 90), S("bench", 2.9, -1.55, 92), S("coffin_shut_2", 2.25, -1.6, 2, 0.47), S("door_1", -1.15, -0.15, 0), S("bucket", -2.4, -0.6), S("cross_2", 3.9, -0.5, 8),
           F("cloth_2", -2.6, -2.2, 30), F("straw_1", 2.3, -3.0, 10)),
          marks=(("trodden", 1.0, -2.0, 2.6, 1.4, 0.0),), mouth=(0.0, -3.6)),
    Scene("cart", "door_two_coffins", "front", (-4.4, 4.6, -3.6, 0.0),
          (S("coffin_shut_1", -2.7, -1.0, 4), S("coffin_ajar_1", -2.6, -2.2, -6), S("coffin_small_2", -2.9, -3.2, 3), S("bucket", 1.4, -0.6), F("door_2", 2.6, -2.1, 75), F("cloth_1", 2.7, -0.8, 20),
           F("straw_1", -0.3, -2.6, 40)),
          marks=(("trodden", -1.0, -1.8, 2.6, 1.5, 0.0),), mouth=(0.0, -3.6)),
    Scene("cart", "door_shut_cross", "front", (-4.4, 4.6, -3.6, 0.0),
          (S("door_1", 0.05, -0.15, 0), S("cross_1", 1.5, -1.1, 12), S("coffin_shut_2", -2.6, -1.3, 5), S("bench", 3.0, -0.5, 2), F("lid_1", -2.5, -2.7, -10), F("planks_1", 1.9, -2.7, 30),
           F("rope_1", -0.6, -2.1)),
          mouth=(0.4, -3.6)),
    # BEHIND A HOUSE: a cradle and a small coffin under the hedge; and a coffin somebody made himself, on his own trestles.
    Scene("lot", "lot_cradle", "back", (-4.2, 4.2, 0.0, 4.0),
          (S("crate", -1.8, 1.4, 20), S("coffin_small_1", 0.6, 1.6, 6), S("spade", 2.6, 1.2, 40), S("hedge_1", 0.2, 3.1, -3), S("bucket", 3.5, 2.0), F("cloth_1", -3.2, 2.0, 10)),
          mouth=(0.0, 4.0)),
    Scene("lot", "lot_trestles", "back", (-4.2, 4.2, 0.0, 4.0),
          (S("trestles", -1.4, 1.6, 4), S("coffin_shut_1", -1.4, 1.6, 4, 0.66), S("plank_stack_2", 2.2, 1.3, -6), F("shavings_1", 0.4, 2.8, 30), F("boards_1", 2.9, 2.9, 60), F("lid_4", -1.2, 3.2, 8)),
          mouth=(0.0, 4.0)),
)

BY_KIND = {kind: tuple(s for s in SCENES if s.kind == kind) for kind in KINDS}
BY_NAME = {s.name: s for s in SCENES}


def things_of(scene, mirror=False):
    """The scene's things, mirrored left to right or not: (piece, a, b, turn, kind, up)."""
    return tuple((name, -a, b, 180.0 - turn, kind, up) if mirror else (name, a, b, turn, kind, up) for name, a, b, turn, kind, up in scene.things)


def graves_of(scene, mirror=False):
    return tuple((-a, b, dug) if mirror else (a, b, dug) for a, b, dug in scene.graves)


def marks_of(scene, mirror=False):
    return tuple((what, -a, b, long, wide, -turn) if mirror else (what, a, b, long, wide, turn) for what, a, b, long, wide, turn in scene.marks)


def box_of(scene, mirror=False):
    a0, a1, b0, b1 = scene.box
    return (-a1, -a0, b0, b1) if mirror else scene.box
