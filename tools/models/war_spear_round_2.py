"""War's Spear, what the game's camera could not see: a plank shield as high as a hip, split stakes as long as a man, a dented plate in broken earth.

    python war_spear_round_2.py                                     triangles and sizes, no Blender
    blender --background --factory-startup --python-exit-code 1 --python war_spear_round_2.py -- <folder> [names]    one FBX for each part

THE FIRST ROUND'S SHIELD AND STAKES (`war_spear_things.py`) were knee high and darkened to 0.55 of the oak, and from eight metres above nobody saw
them: the coordinating session, 2026-12-30, of the Phalanx Stance "NO SHIELD EVER APPEARS" and of the Impaler's stakes "dark lines". THESE ARE LARGE AND PALE:
the one hard material of War's machines (`M_War`, `tools/import_machines.py`) takes how light a piece is from its corners' blue and how rubbed from
their green, and wood that is rubbed all over is the palest it gives. Lengths are centimeters, z is up, a thing looks along +x. Every part is made where
it is when the thing stands open, and turns about the middle that is given beside it.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from war_parts import turn, unit  # noqa: E402
from war_spear_things import AHEAD, AXLE, LEFT, UP, ZERO, Things  # noqa: E402

#: The middle of the line the torn cloth hangs from, on the shield's front, and how much of the banner's 9 cm it swings.
CLOTH_AT = (2.6, -15.5, 84.0)
CLOTH_SWINGS = 0.8
#: Where the prop is held, behind the upper band.
PROP_AT = (-5.6, 0.6, 63.0)
#: How long each stake is from the floor to its point. Slanted as the Impaler's row slants them they stand 1.2 to 1.35 m high.
LONG = (142.0, 130.0, 150.0)
#: How far a stake reaches under the floor.
BURIED = 24.0


class Seen(Things):
    def pale(self, first, light=(0.8, 1.0), rubbed=1.0):
        """The faces from number `first` on are as light as `light` (each piece by chance between the two) and rubbed at least `rubbed`."""
        for colour in self.colours[first:]:
            colour[:, 2] = self.rng.uniform(*light)
            colour[:, 1] = np.maximum(colour[:, 1], rubbed)


# the tall shield -----------------------------------------------------------------------------------------------------------------------


def tall_shield(seed=501, tall=94.0):
    """Hip high and 57 cm wide: five split planks, no two of a width or a height, two iron bands, a prop behind, a torn blue-grey cloth as long as an arm."""
    foot, shield, prop, cloth = (Seen(seed + k) for k in range(4))
    for y in (-24.5, 24.5):
        lean = foot.rng.uniform(-1.2, 1.2)
        foot.bar([(lean, y, -9), (0, y, AXLE + 2.6)], (1.4, 5.4), (0.9, 2.0), AHEAD, cut=0.35)
    foot.turned((0, -28.0, AXLE), LEFT, [(0, 1.5), (56, 1.5)], around=7, dents=0.01)
    y, tops = -28.5, (0.88, 1.0, 0.93, 0.97, 0.84)
    for wide, top, slope in zip((11.8, 10.6, 12.4, 11.0, 11.2), tops, (4.0, -2.5, 3.0, -3.5, -5.0), strict=True):
        first = len(shield.faces)
        shield.plank(y + wide / 2, wide - 0.4, 1.2 + shield.rng.uniform(-0.9, 0.9), tall * top, slope, thick=4.6)
        # PALE OAK, each plank of its own lightness: the first round's were the same oak at 0.55. NOT BELOW 0.78: drawn from the game's camera at 0.55 to 1.0,
        # a shield's lit face came to one and a quarter times the floor, and the order asks for one and a half.
        shield.pale(first, (0.78, 1.0), 0.35)
        y += wide
    for z, nails, rust in ((19.0, (-22.5, -6.5, 8.0, 22.5), (0.36, 3.0)), (63.0, (-22, -9.0, 7.5, 22.5), (0.60, 11.0))):
        rise = shield.rng.uniform(-0.012, 0.012)
        first = len(shield.faces)
        shield.band((0, 0, z), (0, rise, 1), 58.0, 5.2, 6.4, 0.9, AHEAD, nailed=())
        shield.rusty(first, LEFT, *rust)
        for at in nails:
            shield.rivet((3.4, at, z + shield.rng.uniform(-0.6, 0.6)), AHEAD, 1.8)
    # TWO STRAPS come down behind from the lower band and close round the axle.
    for at in (-15.5, 15.5):
        shield.bar([(-3.1, at, 22.0), (-3.1, at, AXLE - 0.4)], 5.0, 1.0, AHEAD)
        shield.turned((-0.2, at - 2.6, AXLE), LEFT, [(0, 2.9), (5.2, 2.9)], around=8, dents=0.015)
    # THE EYE for the prop, on the upper band.
    shield.bar([(-3.0, 0.6, PROP_AT[2]), (-6.4, 0.6, PROP_AT[2])], 6.6, 2.4, UP)
    prop.bar([(-5.6, 0.6, PROP_AT[2] + 1.1), (-25, 0.9, 31), (-45.0, 0.6, 1.0)], (3.6, 3.0, 2.6), (2.1, 1.9, 1.9), UP, cut=0.4)
    # THE LOWER END IS RUBBED BRIGHT by the floor.
    for face, colour in zip(prop.faces, prop.colours, strict=True):
        colour[:, 1] = np.maximum(colour[:, 1], np.clip((12 - np.vstack(prop.corners)[list(face), 2]) / 8, 0, 1))
    prop.barb([(-44.4, 0.6, 1.9), (-49.5, 0.6, -8)], (2.8, 0.3), 2.0, LEFT, 2)
    # THE TORN CLOTH of the banner, nailed along the upper band's one half. It hangs over the planks nearly to the lower band and drifts out past the edge.
    cloth.cloth((0, -27.5, CLOTH_AT[2]), (0, -3.5, CLOTH_AT[2] + 1.5), 56, strips=4, rows=8, sag=1.2, folds=2.6, ragged=0.55)
    for part in cloth.corners:
        down = CLOTH_AT[2] - part[:, 2]
        step = np.clip(down / 3.5, 0, 1)
        part[:, 0] = CLOTH_AT[0] + 2.0 * step * step * (3 - 2 * step) + step * np.sqrt(part[:, 0] ** 2 + 0.3) + 0.045 * down
        part[:, 1] -= 0.004 * np.maximum(down, 0) ** 2
    for colour in cloth.colours:
        colour[:, 0] *= CLOTH_SWINGS
        # AS LIGHT AS THE CLOTH'S PICTURE GIVES IT: the first round's strip was read as black.
        colour[:, 2] = np.maximum(colour[:, 2], 0.88)
    for y in (-26.0, -15.0, -5.0):
        shield.rivet((CLOTH_AT[0] - 0.1, y, CLOTH_AT[2] - 1.2), AHEAD, 1.9)
    shield.drop_unseen(foot, prop, step=0.8)
    return {"foot": (foot, ZERO), "shield": (shield, (0, 0, AXLE)), "prop": (prop, PROP_AT), "cloth": (cloth, CLOTH_AT)}


# the split stakes -----------------------------------------------------------------------------------------------------------------------


def split_stake(which=0, barbed=False, seed=531):
    """A split length of pale wood, 14 cm thick at the floor, with a forged iron point. It stands straight up here; the Impaler's row slants it.

    `barbed` adds four barbs under the point and two lower down, which point back down the shaft."""
    p = Seen(seed + which + (20 if barbed else 0))
    long, bow = LONG[which], (-3.5, 3.0, 1.2)[which]
    neck = long - 27.0
    # SPLIT, NOT SAWN: deep uneven cuts along its edges, and all of it as pale as wood that was inside a trunk this morning.
    p.beam([(0, 0, -BURIED), (bow, bow * 0.4, long * 0.45), (0, 0, neck + 3)], (14.6, 13.0, 8.2), (13.2, 11.6, 7.4), AHEAD, cut=2.6, every=24, rough=0.7, chips=0.6)
    p.pale(0, (0.86, 1.0), 1.0)
    # AN IRON SLEEVE holds the point; it stays dark, so that the pale wood ends in something.
    face = len(p.faces)
    p.band((0, 0, neck - 2.0), UP, 9.6, 8.8, 11.0, 0.9, AHEAD, nailed=())
    p.rusty(face, UP, (0.695, 0.805, 0.945)[which], (7.0, 3.0, 6.0)[which])
    # THE POINT, four-sided and rubbed bright.
    a = np.radians((45, 135, 225, 315))
    face = len(p.faces)
    p.loft([np.column_stack((r * np.cos(a), r * k * np.sin(a), np.full(4, z))) for z, r, k in ((neck + 2, 4.6, 1.0), (neck + 8, 6.4, 0.8), (long - 9, 3.2, 0.7), (long, 0.4, 1.0))],
           "steel", "steel", own_sides=True, wear=[1] * 4)
    p.pale(face, (0.9, 1.0), 1.0)
    if barbed:
        root, first = np.array((0.0, 0.0, neck + 4.0)), 20 + 25 * which
        for k in range(4):
            out = turn(AHEAD, UP, first + 90 * k + p.rng.uniform(-9, 9))
            at, reach = root - UP * (0.0, 8.5)[k % 2] + out * 3.0, p.rng.uniform(23, 27) * (1.0, 0.85)[k % 2]
            p.barb([at + UP * 6.0, at + out * reach * 0.30 - UP * reach * 0.26, at + out * reach * 0.60 - UP * reach * 0.95], (5.0, 8.0, 0.4), 3.6, UP, 3, nicks=0.03)
        middle = np.array((bow * 0.8, bow * 0.3, long * 0.52))
        face = len(p.faces)
        p.band(middle, UP, 12.2, 10.8, 5.2, 0.8, AHEAD, nailed=())
        p.rusty(face, UP, (0.28, 0.45, 0.17)[which], 1.0)
        for side in (1, -1):
            out = turn(AHEAD, UP, first + 45 + 90 * side + p.rng.uniform(-10, 10))
            at, reach = middle + out * 5.0, p.rng.uniform(19, 22)
            p.barb([at + UP * 4.0, at + out * reach * 0.30 - UP * reach * 0.26, at + out * reach * 0.60 - UP * reach * 0.95], (4.6, 7.0, 0.4), 3.2, UP, 3, nicks=0.03)
    return {"stake": (p, ZERO)}


# the dented plate -----------------------------------------------------------------------------------------------------------------------

#: THE BOLT IN FLIGHT: as long as the one that lies on the ballista (171 cm from its string end to its point), and twice as thick.
BOLT_LONG = 171.0
BOLT_THICK = 10.0


def pale_bolt(seed=571):
    """A man-long bolt as it flies and as it stands in whoever it nailed: a pale split shaft a hand thick, a broad bright head, three pale feathers of wood.

    The ballista's own bolt is 5 cm thick, and at the game's camera that is one dark line. Its string end is at nought and it flies along +x."""
    p = Seen(seed)
    p.bar([(0, 0, 0), (BOLT_LONG * 0.45, 0.5, 0.4), (BOLT_LONG - 30, 0, 0)], (BOLT_THICK, BOLT_THICK + 1.2, BOLT_THICK - 0.8), (BOLT_THICK - 0.6, BOLT_THICK + 0.6, BOLT_THICK - 1.2), UP, "oak", "oak",
          cut=1.6, rough=0.4)
    p.pale(0, (0.86, 1.0), 1.0)
    # THE HEAD: four-sided, broad as a hand, rubbed bright.
    a = np.radians((0, 90, 180, 270))
    face = len(p.faces)
    p.loft([np.column_stack((np.full(4, at), r * np.cos(a), r * k * np.sin(a))) for at, r, k in ((BOLT_LONG - 36, 6.2, 1.0), (BOLT_LONG - 27, 6.4, 1.0), (BOLT_LONG - 24, 11.5, 0.5),
                                                                                              (BOLT_LONG - 12, 6.6, 0.55), (BOLT_LONG, 0.6, 1.0))],
           "steel", "steel", own_sides=True, wear=[1] * 4)
    p.pale(face, (0.9, 1.0), 1.0)
    # THREE FEATHERS OF SPLIT WOOD, as pale as the shaft.
    face = len(p.faces)
    for degrees in (90, 215, 325):
        out = np.array((0, np.cos(np.radians(degrees)), np.sin(np.radians(degrees))))
        p.bar([np.array((10.0, 0, 0)) + out * 9.5, np.array((42.0, 0, 0)) + out * 8.0], (11.0, 6.5), 1.4, np.cross(AHEAD, out), "oak", cut=0.3, rough=0.2)
    p.pale(face, (0.75, 1.0), 1.0)
    return {"bolt": (p, ZERO)}


#: How wide the plate is along the way its user faces, and across it.
PLATE = (64.0, 52.0)


def dented_plate(seed=561):
    """What waits where the spear's point went in: an iron plate as wide as a shield, dented and tilted, sunk into earth that the stab broke up.

    The points of three stakes just show beside it. NO ROUND BED: clods of every size lie where they fell, most of them where the plate tilts down."""
    p = Seen(seed)
    # THE PLATE: four fields along its length, each bent against the next, its rim and its rivets rubbed bright.
    first = len(p.faces)
    way = [(-PLATE[0] / 2, 0.6, 6.4), (-11.0, -0.4, 3.0), (6.0, 0.5, 4.6), (PLATE[0] / 2, 0.0, 1.4)]
    p.iron(way, (PLATE[1] - 3.0, PLATE[1], PLATE[1] - 1.0, PLATE[1] - 5.0), 2.6, UP, cut=0.7, every=7, rough=0.5)
    p.rusty(first, AHEAD, 0.47, 2.0)
    for colour in p.colours[first:]:
        colour[:, 1] = np.maximum(colour[:, 1], 0.55)
    for x, y in ((-26, -20), (-27, 19), (24, -21), (25, 18), (-2, -22), (1, 21)):
        z = np.interp(x, [w[0] for w in way], [w[2] for w in way]) + 1.3
        p.rivet((x + p.rng.uniform(-1, 1), y + p.rng.uniform(-1, 1), z), UP, 2.3)
    # WHERE THE POINT WENT IN: a torn hole, its lips bent up and bright.
    for k in range(5):
        out = turn(AHEAD, UP, 20 + 72 * k + p.rng.uniform(-14, 14))
        at = np.array((-3.0, 2.0, 4.6)) + out * 2.2
        p.barb([at, at + out * 3.4 + UP * 2.6, at + out * 4.4 + UP * 6.0], (5.2, 4.0, 0.5), 1.1, np.cross(UP, out), 3, nicks=0.08)
    # THE POINTS OF THREE STAKES, just showing in the earth beside it.
    a = np.radians((45, 135, 225, 315))
    for x, y, high in ((-40.0, 22.0, 8.5), (37.0, -32.0, 7.0), (11.0, 35.0, 9.5)):
        face = len(p.faces)
        p.loft([np.column_stack((x + r * np.cos(a), y + r * 0.8 * np.sin(a), np.full(4, z))) for z, r in ((-2.0, 3.4), (high * 0.4, 2.6), (high, 0.3))],
               "steel", "steel", own_sides=True, wear=[1] * 4)
        p.pale(face, (0.9, 1.0), 1.0)
    # BROKEN EARTH: large clods close to the plate, small ones thrown farther, none of them in a ring.
    first = len(p.faces)
    for k in range(26):
        round_it = 137.5 * k + p.rng.uniform(-30, 30)
        out = turn(AHEAD, UP, round_it)
        # WHERE THE PLATE'S EDGE IS, that way: it is no circle.
        edge = 1.0 / max(abs(out[0]) / (PLATE[0] / 2), abs(out[1]) / (PLATE[1] / 2))
        far = p.rng.uniform(0.0, 1.0) ** 1.6
        size = (12.0 - 7.5 * far) * p.rng.uniform(0.7, 1.25)
        p.clod(out * (edge - 2.0 + size * 0.5 + 17.0 * far) + UP * size * 0.18, size)
    p.pale(first, (0.7, 1.0), 0.45)
    p.drop_unseen(step=1.0, until=first)
    return {"plate": (p, ZERO)}


THINGS = {"TallShield": tall_shield, "DentedPlate": dented_plate, "PaleBolt": pale_bolt,
          **{f"SplitStake{k + 1}": (lambda k=k: split_stake(k)) for k in range(3)}, **{f"SplitBarbed{k + 1}": (lambda k=k: split_stake(k, True)) for k in range(3)}}
#: The most triangles each may have: what it has, and a tenth more.
MOST = {"TallShield": 1100, "DentedPlate": 1500, "PaleBolt": 400, "SplitStake1": 260, "SplitStake2": 260, "SplitStake3": 260, "SplitBarbed1": 620, "SplitBarbed2": 620, "SplitBarbed3": 620}


def count():
    for name, make in THINGS.items():
        parts = make()
        each = {part: p.triangles() for part, (p, _) in parts.items()}
        low, high = np.min([p.size()[0] for p, _ in parts.values()], 0), np.max([p.size()[1] for p, _ in parts.values()], 0)
        print(f"{name}: {sum(each.values())} triangles of {MOST[name]} {each}, {np.round(high - low).astype(int)} cm, from {np.round(low).astype(int)} to {np.round(high).astype(int)}")


def main():
    import war_machines

    folder, *names = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    from blender_kit import fresh_scene, plain

    fresh_scene()
    grey = plain("grey", (0.2, 0.2, 0.2))  # Unreal puts on M_War, and M_War_Cloth on what is called cloth
    for name in names or THINGS:
        for part, (pile, about) in THINGS[name]().items():
            war_machines.save_fbx(war_machines.build(f"{name}_{part}", pile, np.asarray(about, float), grey), folder)
            print("SM1 file", f"{name}_{part}.fbx", pile.triangles())


if __name__ == "__main__":
    if "--" in sys.argv:
        main()
    else:
        count()


__all__ = ["BOLT_LONG", "BOLT_THICK", "CLOTH_AT", "LONG", "MOST", "PLATE", "PROP_AT", "THINGS", "Seen", "dented_plate", "pale_bolt", "split_stake", "tall_shield", "unit"]
