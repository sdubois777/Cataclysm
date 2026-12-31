"""Death's silent village: the land of a floor, where every piece stands on it, and how many triangles one camera view holds. Numbers only.

    python tools/models/village_land.py <seed> [floor] [outline]      the triangles in the fullest and in the median view of that floor

WHERE ONE WALKS THE LAND IS LEVEL, because the game needs that: every walked cell lies at 0, to its very sides. That is nearly the whole
village now, for its ground is one open ground. Round it the land rises and falls softly, and never along the straight sides of cells: its
shape follows `Plan.far`, the smoothed distance to the walked ground, and noise. A bank or a ditch runs along the village's edge here and
there; under the chapel of the outline "mound" lies its mound; the pond is a hollow with ice in it; farther out the land breaks off into
the mist. An island's own ground rolls by a hand's breadth; under a house, a shed and an open grave it is level again.

THE GROUND'S LOOK is told in three layers: `mud`, dark and wet, lies before every door and nowhere else; `fresh` is dug earth at the open
graves; `lane` is the road with its ruts and the side tracks to the doors, which are the road's picture drawn narrower.

`village_draw.py` draws this land, and `in_views` counts what the game would have to draw from every walked cell: a piece counts whole as
soon as its box touches the camera's picture, as an engine culls it; tufts of grass count within 30 m only, and a tree farther than 25 m
counts with its lighter step.
"""

from __future__ import annotations

import dataclasses
import sys

import numpy as np
import village_plan as vp
import village_scenes as vs

#: The land's own grid: a point every half metre
STEP = 0.5
SIDE = int(vp.CELLS * vp.CELL / STEP) + 1
#: How deep the land lies where it has broken off, and how deep the pond is, in metres; the ice lies at `ICE`
BRINK, POND, ICE = 12.0, 1.1, -0.42
#: THE BRINK LIES BEHIND THE RING OF OLD TREES (step B7): the land breaks off so many metres outside the floor, and by chance up to
#: twice the second number farther; the grown trees stand 5 to 17 m outside. At 5 to 14 m they stood on the fall, sunk to their crowns.
BRINK_AT = (18.0, 4.5)
#: The game culls the ground in pieces of this side, in metres, and has a point of it every `GAME_STEP`: it reads where the land is trodden
#: and dug from a picture of the floor, where the drawing carries that in the points of a finer grid.
SECTION, GAME_STEP = 16.0, 1.0
#: Tufts of grass exist within so many metres of the camera only; a tree farther than `TREE_NEAR` is its lighter step
TUFT_REACH, TREE_NEAR, TUFT_TRIANGLES = 30.0, 25.0, 10
#: AN OLD GRAVE'S BED has sunk so deep, in metres, and so much of it is bare dark earth (above `SUNK_DARK` of that the drawing darkens it)
SUNK, SUNK_DARK = (0.10, 1.0), 0.45
#: THE LANE IS A CHURNED BAND: half its width in metres, by how much that wanders along it and breaks up at its edge, and over how
#: many metres the edge passes; a side track's band is `TRACK` of it. PUDDLES, frozen, lie in it in a few places: where noise of
#: so many metres is above so much, in parts of the lane that noise of 11 m names
CHURNED, PUDDLES = (1.5, 0.3, 0.22, 0.3), (1.4, 0.45, 0.15)
#: TUFTS of dead grass: the chance of one at a place of the 0.6 m grid, and by how much it rises and falls over 6 m
TUFTS = (0.42, 0.60)
#: On the walked ground stand so many of the tufts that stand off it; a side track is so much of the road's width
ON_WALKED, TRACK = 0.5, 0.6
#: FINE STONES, December's (`village_scene.rubble`): so many a square metre, half in the earth, their sizes in cm from its own
#: spread; one smaller than a hand has 12 triangles and a larger one 48 (`village_parts.rocks`), and the game draws them as far as tufts
STONES, STONE_SIZES, STONE_HAND, STONE_TRIANGLES = 0.83, (1.05, 0.62, 1.2, 17.0), 7.0, (12, 48)
#: FROST LIES IN LARGE CONNECTED AREAS THAT FOLLOW THE LAND (step B7): so much of the floor is frosted; its areas are as wide as these
#: two sizes of chance make them, in metres; behind a house, a wall or a hedge it lies so many metres out; a hollow so deep (m) and
#: a slope so steep away from the sun count in full; the open places draw it; and so far round a road, a yard, a way and an open
#: grave the earth is bare
FROSTED, FROST_AREAS, FROST_LEE, FROST_HOLLOW, FROST_SLOPE, BARE_ROUND = 0.37, (30.0, 13.0), 7.0, 0.4, 0.12, 2.0
#: ... and what each counts: chance wide and small, the lee, the hollow, the slope, the open places, the bare earth, the ragged rim
FROST_COUNTS = (0.38, 0.16, 0.45, 0.35, 0.30, 0.30, 1.1, 0.11)
#: Yards are bare earth: round scenes of these kinds no frost lies
LIVED = ("yard", "well", "table", "steps", "lot", "fresh")
#: The game's camera: its arm, what it looks at above the player's feet, 60 degrees down, 90 degrees wide on a screen of 2560 x 1080
ARM, LOOKS_AT, DOWN, HALF = 8.0, 0.9, np.radians(60.0), (1.0, 1080 / 2560)


@dataclasses.dataclass
class Land:
    #: metres above the ways at every point of the grid
    z: np.ndarray
    #: 1 where the earth is wet, dark mud: before the doors, torn at its edge
    mud: np.ndarray
    #: 1 where earth has been dug
    fresh: np.ndarray
    #: for the road's picture: metres along the road, metres to its side, and how much of the road lies here
    lane: np.ndarray
    #: how high the chapel stands
    mound: float
    #: for every metre: whether something is built there (a house, a shed, the chapel, the pond, an open grave)
    built: np.ndarray
    #: 1 on the walked ground, 0 well off it: no mist lies where this is 1
    open: np.ndarray
    #: 1 where feet have worn the frost off: on the road and the tracks, and on the paths between the doors, the graves and the road
    worn: np.ndarray
    #: 1 behind what stands (a wall, a stone, a heap, a trunk) and in the land's hollows: frost lies thick there
    lee: np.ndarray
    #: 1 where no frost lies though nobody walks there: under the eaves, and on the backs of the land outside
    dry: np.ndarray
    #: 1 where soot lies, round the house that burnt
    soot: np.ndarray
    #: 1 where spilt water froze to a sheet
    ice: np.ndarray
    #: FROST IN LARGE AREAS: above one half the land is frosted, below it bare; `FROSTED` of the floor lies above
    cold: np.ndarray

    def high(self, p):
        return sample(self.z, p, STEP, 0.0)


def sample(grid, p, step, first):
    """A grid's value between its points; its point k lies at (k + first) * step."""
    q = np.asarray(p, float) / step - first
    i = np.clip(np.floor(q).astype(int), 0, np.array(grid.shape[:2]) - 2)
    s = np.clip(q - i, 0, 1)
    a, b, c, d = grid[i[..., 0], i[..., 1]], grid[i[..., 0] + 1, i[..., 1]], grid[i[..., 0], i[..., 1] + 1], grid[i[..., 0] + 1, i[..., 1] + 1]
    return (a * (1 - s[..., 0]) + b * s[..., 0]) * (1 - s[..., 1]) + (c * (1 - s[..., 0]) + d * s[..., 0]) * s[..., 1]


#: How worn a foot path between two scenes is, where the road is 0.9
PATH = 0.7
#: FROST LIES BEHIND THINGS: so far behind what stands, up the screen and to the left, where the moon shines on it; under the eaves of a
#: house, so far out from its wall, none lies; the land outside is frosted where it lies so far below what is round it, and bare where
#: it lies as far above
LEE_WAY, EAVES, HOLLOW = np.array((0.72, -0.54)), 1.0, 0.25


def stamp(grid, places):
    inside = (places >= 0).all(-1) & (places < len(grid)).all(-1)
    grid[tuple(places[inside].astype(int).T)] = 1.0


def land(plan):
    seed = plan.seed * 31 + plan.floor
    axis = np.arange(SIDE) * STEP
    p = np.stack(np.meshgrid(axis, axis, indexing="ij"), -1)
    per = int(vp.CELL / STEP)
    padded = np.pad(np.repeat(np.repeat(plan.walked, per, 0), per, 1), 1)
    # A point of the grid is walked on when one of the four half metres round it is.
    on_way = padded[:-1, :-1] | padded[1:, :-1] | padded[:-1, 1:] | padded[1:, 1:]
    near = vp.away_from(on_way, 12) * STEP
    far = sample(plan.far, p, vp.CELL / vp.FINE, 0.5)

    # WHAT IS BUILT stands level: houses, sheds, carts, the well and the chapel.
    level, built = np.zeros((vp.CELLS * vp.FINE,) * 2), np.zeros((vp.CELLS * vp.FINE,) * 2)
    for house in plan.houses:
        stamp(level, vp.set_down(house.x, house.y, house.turn, vp.inside_of(*vp.house_box(house, 2.5), 0.5)))
        stamp(built, vp.set_down(house.x, house.y, house.turn, vp.inside_of(*vp.house_box(house, 0.2), 0.5)))
    for thing in plan.things:
        if thing.name in vp.SHEDS:
            long, behind, before, _ = vp.SHEDS[thing.name]
            stamp(level, vp.set_down(thing.x, thing.y, thing.turn, vp.inside_of(-long / 2 - 1.5, long / 2 + 1.5, -before - 0.5, behind + 1.5, 0.5)))
            stamp(built, vp.set_down(thing.x, thing.y, thing.turn, vp.inside_of(-long / 2, long / 2, -behind, behind, 0.5)))
        elif thing.kind == "large":
            stamp(level, vp.set_down(thing.x, thing.y, thing.turn, vp.inside_of(-4.5, 4.5, -3.0, 3.0, 0.5)))
    # A SCENE'S OWN GROUND is level: its tables, its coffins and its trestles stand on it.
    for name, x, y, turn, mirror in plan.scenes:
        a0, a1, b0, b1 = vs.box_of(vs.BY_NAME[name], mirror)
        stamp(level, vp.set_down(x, y, turn, vp.inside_of(a0 - 1.0, a1 + 1.0, b0 - 1.0, b1 + 1.0, 0.5)))
    x0, x1, half = vp.CHAPEL_BOX
    box = vp.set_down(*plan.chapel, vp.inside_of(x0 - 1, x1 + 1, -half - 1, half + 1, 0.5))
    stamp(level, vp.set_down(*plan.chapel, vp.inside_of(x0 - 3, x1 + 3, -half - 3, half + 3, 0.5)))
    stamp(built, vp.set_down(*plan.chapel, vp.inside_of(x0, x1, -half, half, 0.5)))
    # An island's ground rolls a little, but not under an open grave: its pit is cut into level ground.
    for x, y, opened, *_ in plan.graves:
        if opened:
            stamp(level, (x, y) + vp.inside_of(-vp.STRIP[0] / 2 - 1.5, vp.STRIP[0] / 2 + 1.5, -vp.STRIP[1] / 2 - 1.5, vp.STRIP[1] / 2 + 1.5, 0.5))
    # Level all the way from 1.3 m inside what was stamped.
    level = sample(np.clip(1.5 * vp.blurred(level, 1.3), 0, 1), p, 1.0, 0.5)

    # THE LAND OUTSIDE ROLLS, and a bank or a ditch runs along the village's edge here and there; an island's ground rolls a little.
    outside = sample(vp.blurred(np.repeat(np.repeat((plan.block == 0) & ~plan.walked, 4, 0), 4, 1).astype(float), 2.0), p, 1.0, 0.5)
    rise = vp.smooth((far - 1.5) / 8)
    along = vp.noise(p, 38, seed + 3)
    relief = rise * (0.50 * vp.noise(p, 23, seed + 1) + 0.22 * vp.noise(p, 9.5, seed + 2)) * (0.3 + 0.7 * outside)
    relief += (0.50 * np.exp(-(((far - 3.4) / 1.5) ** 2)) * vp.smooth(2.2 * along - 0.1) - 0.45 * np.exp(-(((far - 2.6) / 1.1) ** 2)) * vp.smooth(-2.2 * along - 0.3)) * outside
    relief *= 1 - level

    # THE POND: a hollow, level round its shore.
    if plan.pond:
        apart = np.linalg.norm(p - plan.pond[:2], axis=-1)
        relief = relief * vp.smooth((apart - plan.pond[2] - 1) / 5) - POND * vp.smooth(1 - apart / (plan.pond[2] + 1.5)) ** 0.7
        stamp(built, plan.pond[:2] + vp.inside_of(-plan.pond[2], plan.pond[2], -plan.pond[2], plan.pond[2], 0.5)[np.linalg.norm(vp.inside_of(-plan.pond[2], plan.pond[2], -plan.pond[2], plan.pond[2], 0.5), axis=1) < plan.pond[2] + 0.5])

    # THE MOUND under the chapel: as high as the land may rise at the corner of the chapel that is nearest a way, and level under it.
    up = vp.smooth((far - 0.5) / 6)
    least = float(sample(up, box, STEP, 0.0).min())
    mound = plan.mound * least
    if mound > 0:
        own = vp.own_of(*plan.chapel, p)
        out = np.hypot(np.maximum(np.maximum(x0 - own[..., 0], own[..., 0] - x1), 0), np.maximum(np.abs(own[..., 1]) - half, 0))
        block = plan.block[tuple((np.array(plan.chapel[:2]) // vp.CELL).astype(int))]
        mine = sample(vp.blurred(np.repeat(np.repeat(plan.block == block, 4, 0), 4, 1).astype(float), 2.0), p, 1.0, 0.5)
        relief += mound * np.minimum(1, up / least) * vp.smooth(1 - (out - 1) / 15) * vp.smooth(2 * mine)

    # THE BRINK INTO THE MIST, outside the village; behind the wood it lies farther out.
    edge = BRINK_AT[0] + BRINK_AT[1] * (1 + vp.noise(p, 55, seed + 4))
    wood = vp.smooth((vp.in_wood(plan.mirror, plan.wide(p)) + 0.5) / 0.25) if plan.outline == "wood" else 0.0
    # ... measured from the floor, its islands and the churchyard with it, as the ring of trees is: not from the walked ground.
    floor = np.repeat(np.repeat(plan.walked | (plan.block > 0), vp.FINE, 0), vp.FINE, 1)
    beyond = sample(vp.blurred(vp.away_from(floor, 40).astype(float), 1.0), p, 1.0, 0.5)
    drop = (1 - wood) * vp.smooth((beyond - edge) / 8) ** 1.5 + wood * vp.smooth((beyond - 31) / 8)
    # A house at the village's edge stands on level land; the brink lies behind it.
    z = (relief - BRINK * drop * vp.smooth(2 * outside - 0.4) * (1 - level)) * vp.smooth((near - 0.25) / 1.5)

    # AN OPEN GRAVE has its own strip of ground, 4 by 2 m: the land is level under it and dug round it.
    fresh, strips = np.zeros_like(z), []
    for x, y, opened, *_ in plan.graves:
        if opened:
            i, j = int(x / STEP), int(y / STEP)
            part = (slice(max(i - 9, 0), i + 10), slice(max(j - 7, 0), j + 8))
            out = np.hypot(np.maximum(np.abs(p[part][..., 0] - x) - vp.STRIP[0] / 2, 0), np.maximum(np.abs(p[part][..., 1] - y) - vp.STRIP[1] / 2, 0))
            strips.append((part, out, float(z[i, j])))
            fresh[part] = np.maximum(fresh[part], 0.6 * vp.smooth(1 - out / 1.1))
            stamp(built, (x, y) + vp.inside_of(-vp.STRIP[0] / 2, vp.STRIP[0] / 2 - 0.5, -vp.STRIP[1] / 2, vp.STRIP[1] / 2 - 0.5, 0.5))
    # A SHUT GRAVE has its earth heaped over its bed, a hand high, and the earth is still bare. AN OLD ONE, in the churchyard, has
    # SUNK: its bed lies a hand deep before its stone, dark and without frost. The rows of those dark beds are what a
    # churchyard is known by from above.
    x0c, x1c, y0c, y1c = plan.church or (0, -1, 0, -1)
    for x, y, opened, *_ in plan.graves:
        if not opened and plan.block[int(x // vp.CELL), int(y // vp.CELL)]:
            bed = np.array((x, y)) - vp.STONE - (0.2, 0.0)
            i, j = (bed / STEP).astype(int)
            part = (slice(max(i - 6, 0), i + 7), slice(max(j - 4, 0), j + 5))
            heap = vp.smooth(1.25 - np.hypot((p[part][..., 0] - bed[0]) / 1.25, (p[part][..., 1] - bed[1]) / 0.62) + 0.3 * vp.noise(p[part], 0.8, seed + 9))
            # ... but not against the chapel's wall: its ground is level to the wall's foot.
            own = vp.own_of(*plan.chapel, p[part])
            heap = heap * vp.smooth(np.hypot(np.maximum(np.maximum(x0 - own[..., 0], own[..., 0] - x1), 0), np.maximum(np.abs(own[..., 1]) - half, 0)) / 0.5)
            sunk = x0c <= x // vp.CELL <= x1c and y0c <= y // vp.CELL <= y1c
            z[part] += (-SUNK[0] if sunk else 0.13) * heap
            fresh[part] = np.maximum(fresh[part], (SUNK[1] if sunk else 0.5) * heap)
    for part, out, high in strips:
        share = vp.smooth(1 - out / 1.5)
        z[part] = z[part] * (1 - share) + share * high
    for part, out, high in strips:
        # Two strips never touch, so each is exactly level, also where the land round its neighbour was drawn to another height.
        z[part] = np.where(out <= 0, high, z[part])
    z[on_way] = 0.0
    # WET MUD lies before every door, where feet went in and out, and nowhere else: torn at its edge, 2 to 3 m wide.
    mud = np.zeros_like(z)
    for house in plan.houses:
        door = vp.set_down(house.x, house.y, house.turn, np.array((0.0, -vp.FORMS[house.form][0] / 2 - 0.9)))
        i, j = (door / STEP).astype(int)
        part = (slice(max(i - 10, 0), i + 11), slice(max(j - 10, 0), j + 11))
        own = vp.own_of(door[0], door[1], house.turn, p[part])
        mud[part] = np.maximum(mud[part], vp.smooth((1.15 - np.hypot(own[..., 0] / 2.4, own[..., 1] / 1.5) + 0.35 * vp.noise(p[part], 1.3, seed + 7)) / 0.35))
    lane = lanes(plan, p)
    # THE WAYS BETWEEN THE SCENES, worn dark by feet: on walked ground, and up to where each begins.
    trodden = np.zeros((vp.CELLS * vp.FINE,) * 2)
    for _, line in plan.ways:
        cell = np.clip((line // vp.CELL).astype(int), 0, vp.CELLS - 1)
        stamp(trodden, line[plan.walked[cell[:, 0], cell[:, 1]] | (np.linalg.norm(line - line[0], axis=1) < 4.0)])
    # A way is a foot path a metre wide, and half as worn as the road.
    worn = PATH * np.clip(2.2 * sample(vp.blurred(trodden, 0.65), p, 1.0, 0.5) * (0.85 + 0.3 * vp.noise(p, 1.7, seed + 12)), 0, 1)
    # THE ROAD'S EDGE IS LOST IN THE FROST over a metre or two: the ground is worn where wheels and feet went, less and less to its sides.
    worn = np.maximum(worn, 0.9 * lane[..., 3])
    # ... and before every door, where they went in and out.
    worn = np.maximum(worn, 0.7 * mud)
    # WHAT A SCENE LEFT ON ITS GROUND: the ring that feet trod, the earth of a grave that was never opened, soot, a sheet of ice.
    worn = np.maximum(worn, 0.85 * marked(plan, p, "trodden", seed + 14))
    fresh = np.maximum(fresh, 0.7 * marked(plan, p, "earth", seed + 15))
    soot = marked(plan, p, "soot", seed + 16) * (0.8 + 0.25 * vp.noise(p, 2.1, seed + 17))
    # Its rim is wider than a step of the grid, or the sheet would show the grid's corners; the drawing makes it sharp again.
    ice = marked(plan, p, "ice", seed + 18, 0.6)
    # PUDDLES in the churned lane, frozen, in a few places.
    ice = np.maximum(ice, 0.8 * lane[..., 4] * vp.smooth((vp.noise(p, PUDDLES[0], seed + 43) - PUDDLES[1]) / 0.12) * (vp.noise(p, 11.0, seed + 44) > PUDDLES[2]))
    # BEHIND what stands, and half as much behind what lies: frost gathers there, round and soft, never as a square.
    stands, lies = np.zeros((vp.CELLS * vp.FINE,) * 2), np.zeros((vp.CELLS * vp.FINE,) * 2)
    stamp(stands, np.array([(t.x, t.y) for t in plan.things if t.kind != "flat"] + [g[:2] for g in plan.graves] + [tree[:2] for tree in plan.trees] + [(0.0, 0.0)]))
    stamp(lies, np.array([(t.x, t.y) for t in plan.things if t.kind == "flat" and t.name not in vp.PRINTS] + [(0.0, 0.0)]))
    for house in plan.houses:
        stamp(stands, vp.set_down(house.x, house.y, house.turn, vp.outline(*vp.house_box(house, 0.5), 0.8)))
    lee = (1 - np.exp(-9.0 * sample(vp.blurred(stands + 0.5 * lies, 1.2), np.clip(p - LEE_WAY, 0, vp.CELLS * vp.CELL), 1.0, 0.5))) * (0.7 + 0.6 * vp.noise(p, 1.1, seed + 13))
    # ... and in the hollows of the land outside; its backs are bare. Where one walks the land is level and has neither.
    low = (vp.blurred(z, 3.0 / STEP) - z) / HOLLOW
    lee = np.clip(np.maximum(lee, 0.9 * np.clip(low, 0, 1)), 0, 1)
    # UNDER THE EAVES no frost falls.
    eaves = np.zeros((vp.CELLS * vp.FINE,) * 2)
    for house in plan.houses:
        stamp(eaves, vp.set_down(house.x, house.y, house.turn, vp.outline(*vp.house_box(house, EAVES / 2), 0.5)))
    dry = np.maximum(np.clip(2.4 * sample(vp.blurred(eaves, 0.6), p, 1.0, 0.5), 0, 1), 0.7 * np.clip(-low, 0, 1) * (1 - vp.smooth((0.9 - near) / 0.8)))
    return Land(z, mud, fresh, lane, mound, built > 0, vp.smooth((0.9 - near) / 0.8), worn, lee, dry, np.clip(soot, 0, 1), ice, cold(plan, p, z, worn, fresh, seed))


def cold(plan, p, z, worn, fresh, seed):
    """FROST IN LARGE CONNECTED AREAS THAT FOLLOW THE LAND: in the lee of houses, walls and hedges, in hollows, on the side of a
    slope that looks away from the sun, on the open places; none on the road, in a yard, on a way and round an open grave. Above
    one half the land is frosted; `FROSTED` of the floor is."""
    wide, small, lee_, hollow, slope, open_, bare_, ragged = FROST_COUNTS
    out = 0.5 + wide * vp.noise(p, FROST_AREAS[0], seed + 21) + small * vp.noise(p, FROST_AREAS[1], seed + 22)
    # THE LEE: behind what is long and stands.
    stands = np.zeros((vp.CELLS * vp.FINE,) * 2)
    for house in plan.houses:
        stamp(stands, vp.set_down(house.x, house.y, house.turn, vp.inside_of(*vp.house_box(house, 0.0), 0.5)))
    x0, x1, half = vp.CHAPEL_BOX
    stamp(stands, vp.set_down(*plan.chapel, vp.inside_of(x0, x1, -half, half, 0.5)))
    stamp(stands, np.array([(t.x, t.y) for t in plan.things if vp.family(t.name) in ("wall", "hedge")] + [(0.0, 0.0)]))
    stands = vp.blurred(stands, 2.0)
    behind = sum(sample(stands, np.clip(p - k * FROST_LEE * LEE_WAY, 0, vp.CELLS * vp.CELL), 1.0, 0.5) for k in (0.35, 0.7, 1.0))
    out += lee_ * np.clip(1.6 * behind, 0, 1)
    # THE LAND: its hollows, and the side of a slope away from the sun.
    out += hollow * np.clip((vp.blurred(z, 6.0 / STEP) - z) / FROST_HOLLOW, -1, 1)
    up, across = np.gradient(vp.blurred(z, 1.5 / STEP), STEP)
    out += slope * np.clip(-(up * LEE_WAY[0] + across * LEE_WAY[1]) / FROST_SLOPE, -1, 1)
    # THE OPEN PLACES, the court before the chapel's door among them.
    cells = np.zeros((vp.CELLS,) * 2)
    for a0, a1, b0, b1 in plan.yards:
        cells[a0:a1, b0:b1] = 1.0
    out += open_ * sample(vp.blurred(np.repeat(np.repeat(cells, vp.FINE, 0), vp.FINE, 1), 3.0), p, 1.0, 0.5)
    # BARE EARTH: the road, the ways, the yards, the ground round an open grave.
    bare = np.zeros((vp.CELLS * vp.FINE,) * 2)
    for x, y, court in plan.groups:
        if court:
            stamp(bare, np.array((x, y)) + vp.inside_of(-4.0, 4.0, -4.0, 4.0, 0.5))
    for name, x, y, turn, mirror in plan.scenes:
        if vs.BY_NAME[name].kind in LIVED:
            a0, a1, b0, b1 = vs.box_of(vs.BY_NAME[name], mirror)
            stamp(bare, vp.set_down(x, y, turn, vp.inside_of(a0 - 1.0, a1 + 1.0, b0 - 1.0, b1 + 1.0, 0.5)))
    for x, y, opened, *_ in plan.graves:
        if opened:
            stamp(bare, (x, y) + vp.inside_of(-BARE_ROUND, BARE_ROUND, -BARE_ROUND, BARE_ROUND, 0.5))
    bare = np.maximum(sample(vp.blurred(bare, BARE_ROUND), p, 1.0, 0.5), np.clip(1.6 * vp.blurred(np.maximum(worn, fresh), BARE_ROUND / STEP), 0, 1))
    out += -bare_ * np.clip(1.5 * bare, 0, 1) + ragged * vp.noise(p, 2.2, seed + 23)
    # SO MUCH OF THE FLOOR, the walked ground and its islands, is frosted.
    floor = sample(np.repeat(np.repeat(plan.walked | (plan.block > 0), vp.FINE, 0), vp.FINE, 1).astype(float), p, 1.0, 0.5) > 0.5
    return np.clip(out - np.quantile(out[floor], 1 - FROSTED) + 0.5, -1.0, 2.0)


def marked(plan, p, what, seed, edge=0.35):
    """How much of one kind of mark lies at every point of the grid: each mark is an oval, torn at its edge."""
    out = np.zeros(p.shape[:2])
    for kind, x, y, long, wide, turn in plan.marks:
        if kind != what:
            continue
        i, j, r = int(x / STEP), int(y / STEP), int((max(long, wide) + 1.5) / STEP) + 1
        part = (slice(max(i - r, 0), i + r + 1), slice(max(j - r, 0), j + r + 1))
        own = vp.own_of(x, y, turn, p[part])
        out[part] = np.maximum(out[part], vp.smooth((1.0 - np.hypot(own[..., 0] / long, own[..., 1] / wide) + 0.28 * vp.noise(p[part], 1.3, seed)) / edge))
    return out


def lanes(plan, p):
    """For every point of the grid: metres along the road or the side track whose ruts lie there, metres to its side as a share of the
    road's width (a side track is `TRACK` of the road wide, so the road's picture lies narrower on it), how much of the road's ruts
    lies there, how much the ground is worn there, and how much of the lane's CHURNED BAND lies there: 2.5 to 3.5 m wide, with a
    broken edge, and the ruts in it."""
    out = np.zeros(p.shape[:2] + (5,))
    half = CHURNED[0] + CHURNED[1] * vp.noise(p, 2.6, plan.seed + 41) + CHURNED[2] * vp.noise(p, 0.7, plan.seed + 42)
    out[..., 1] = 9.0
    begun, others, whose, number = 0.0, np.full(p.shape[:2], np.inf), np.full(p.shape[:2], -1), 0
    nearest, place = np.full(p.shape[:2] + (2,), (0.0, 9.0)), np.full(p.shape[:2], -1)
    # THE EDGE FRAYS into the ground: it wanders by up to a third of the road's width, and breaks up.
    frayed = 2.3 + 0.9 * vp.noise(p, 2.6, plan.seed + 21) + 0.5 * vp.noise(p, 0.9, plan.seed + 22)
    # THE ROAD COMES BACK from the chapel's door the way it went: it is two lines, to the door and on from it, so that the second
    # one's ruts end where it runs beside the first.
    door = int(np.linalg.norm(plan.road - (np.array(plan.stairs) + 0.5) * vp.CELL, axis=1).argmin())
    roads = [plan.road[: door + 1], plan.road[door:]] if 6 < door < len(plan.road) - 6 else [plan.road]
    for line, wide in [(road, 1.0) for road in roads] + [(track, TRACK) for track in plan.tracks]:
        far = begun
        best, mine = np.full(p.shape[:2], np.inf), np.zeros(p.shape[:2] + (2,))
        for a, b in zip(line, line[1:], strict=False):
            long = float(np.linalg.norm(b - a))
            if long < 1e-6:
                continue
            way = (b - a) / long
            low, high = ((np.minimum(a, b) - 3.4) / STEP).astype(int), ((np.maximum(a, b) + 3.4) / STEP).astype(int) + 2
            part = (slice(max(low[0], 0), high[0]), slice(max(low[1], 0), high[1]))
            q = p[part] - a
            t = np.clip(q @ way, 0, long)
            off = q - t[..., None] * way
            apart = np.linalg.norm(off, axis=-1) / wide
            new = apart < best[part]
            best[part] = np.where(new, apart, best[part])
            mine[part] = np.where(new[..., None], np.stack((far + t, (off[..., 1] * way[0] - off[..., 0] * way[1]) / wide), -1), mine[part])
            far += long
        # A LINE FADES IN AND OUT over its first and last 4 m, so a side track leaves the road and ends at its door without a cut;
        # two lines of one road meet without one.
        first, last = begun if line is not roads[-1] or len(roads) == 1 else -np.inf, far if line is not roads[0] or len(roads) == 1 else np.inf
        ends = vp.smooth((mine[..., 0] - first) / 4) * vp.smooth((last - mine[..., 0]) / 4) * np.isfinite(best)
        # ITS RUTS END BEFORE ANOTHER LINE'S: where two meet or run side by side there is no corner, only trodden ground.
        ruts = vp.smooth((frayed - np.abs(mine[..., 1])) / 1.1) * ends * vp.smooth((others - 2.0) / 3.0)
        # THE RUTS OF THE LINE THAT HAS THE MOST OF THEM lie at a point, not those of the nearest: no line cuts another's off.
        take = ruts > out[..., 2]
        out[..., :2] = np.where(take[..., None], mine, out[..., :2])
        out[..., 2] = np.where(take, ruts, out[..., 2])
        # ... and where no line has ruts, the place is the nearest line's: a line's place does not end at its ruts' rim.
        nearer = best * wide < others
        nearest, place = np.where(nearer[..., None], mine, nearest), np.where(nearer, number, place)
        whose, number = np.where(take, number, whose), number + 1
        # ... and how much the ground is worn there: all of it on the ruts, less and less over two metres to their sides.
        out[..., 3] = np.maximum(out[..., 3], vp.smooth((frayed + 1.6 - np.abs(mine[..., 1])) / 2.4) * ends)
        out[..., 4] = np.maximum(out[..., 4], vp.smooth((half - np.abs(mine[..., 1])) / CHURNED[3]) * ends)
        others = np.minimum(others, best * wide)
        begun = far + 40.0
    bare = out[..., 2] <= 0
    out[..., :2], whose = np.where(bare[..., None], nearest, out[..., :2]), np.where(bare, place, whose)
    # NO RUTS WHERE ONE LINE'S PLACE IN THE ROAD'S PICTURE MEETS ANOTHER'S: between two points of the grid that belong to two lines
    # the picture would be drawn whole, squeezed into half a metre, as a thin line in steps along the border. So the ruts end
    # a metre before it.
    padded = np.pad(whose, 1, mode="edge")
    border = np.zeros(whose.shape, bool)
    for dx in (0, 1, 2):
        for dy in (0, 1, 2):
            other = padded[dx : dx + whose.shape[0], dy : dy + whose.shape[1]]
            border |= other != whose
    out[..., 2] *= np.clip(1 - 3.0 * vp.blurred(vp.away_from(border, 3) <= 1, 1.0), 0, 1) * ~border
    return out


def placed(plan, ground):
    """Every piece of the floor: its name in `village_pieces.CATALOGUE`, x, y, height in metres, turn on the screen, size."""
    out = [(h.name, h.x, h.y, float(ground.high((h.x, h.y))), h.turn, 1.0) for h in plan.houses]
    out.append(("chapel", plan.chapel[0], plan.chapel[1], ground.mound, plan.chapel[2], 1.0))
    out += [(t.name, t.x, t.y, float(ground.high((t.x, t.y))) + t.up, t.turn, 1.0) for t in plan.things]
    for x, y, opened, kind, make, turn in plan.graves:
        out.append((f"grave_{'open' if opened else 'stone'}_{kind}_{make}", x, y, float(ground.high((x, y))), turn, 1.0))
    for x, y, size, which in plan.trees:
        out.append((f"tree_{which + 1}", x, y, float(ground.high((x, y))) - 0.12, float((x * 73.1 + y * 41.7) % 360), size))
    return out


def tufts(plan, ground):
    """Tufts of dead grass, thin on the walked ground and thicker off it, none in the mud and in the lane's churned band: x, y, height of the land in
    metres, and how high the tuft is in cm."""
    rng = np.random.default_rng([plan.seed, plan.floor, 5])
    axis = np.arange(0.3, vp.CELLS * vp.CELL - 0.3, 0.6)
    p = np.stack(np.meshgrid(axis, axis, indexing="ij"), -1).reshape(-1, 2) + rng.uniform(-0.3, 0.3, (len(axis) ** 2, 2))
    z = ground.high(p)
    keep = (sample(ground.mud, p, STEP, 0.0) < 0.12) & (sample(ground.lane[..., 4], p, STEP, 0.0) < 0.3) & (z > -2.5) & ~ground.built[tuple(p.astype(int).T)]
    keep &= rng.random(len(p)) < np.clip(TUFTS[0] + TUFTS[1] * vp.noise(p, 6.0, 21), 0.03, 0.95) * (1 - (1 - ON_WALKED) * sample(ground.open, p, STEP, 0.0))
    return np.c_[p[keep], z[keep], rng.uniform(16, 46, int(keep.sum()))]


def stones(plan, ground):
    """FINE STONES, December's: x, y, the land's height in metres, and the stone's size in cm. None on the road and where something
    is built."""
    rng = np.random.default_rng([plan.seed, plan.floor, 6])
    step = STONES**-0.5
    axis = np.arange(0.3, vp.CELLS * vp.CELL - 0.3, step)
    p = np.stack(np.meshgrid(axis, axis, indexing="ij"), -1).reshape(-1, 2) + rng.uniform(-step / 2, step / 2, (len(axis) ** 2, 2))
    p = np.clip(p, 0.0, vp.CELLS * vp.CELL - 0.01)
    z = ground.high(p)
    keep = (sample(ground.lane[..., 2], p, STEP, 0.0) < 0.5) & (z > -2.5) & ~ground.built[tuple(p.astype(int).T)]
    return np.c_[p[keep], z[keep], rng.lognormal(*STONE_SIZES[:2], int(keep.sum())).clip(*STONE_SIZES[2:])]


# what one view holds ------------------------------------------------------------------------------------------------------------------


def eye(player, high=0.0):
    """Where the game's camera is when the player stands at `player` (x, y in metres)."""
    return np.array((player[0] - ARM * np.cos(DOWN), player[1], high + LOOKS_AT + ARM * np.sin(DOWN)))


def sides():
    """The four sides of the camera's picture: a place lies inside when it is on the plus side of each (measured from the eye)."""
    ahead, right, up = np.array((np.cos(DOWN), 0, -np.sin(DOWN))), np.array((0.0, 1.0, 0.0)), np.array((np.sin(DOWN), 0, np.cos(DOWN)))
    return np.array((HALF[0] * ahead - right, HALF[0] * ahead + right, HALF[1] * ahead - up, HALF[1] * ahead + up))


def measures():
    """Every piece's triangles and its box in metres (low corner, high corner)."""
    import village_pieces as pieces

    out = {}
    for name in pieces.CATALOGUE:
        piece = pieces.piece(name)
        low, high = piece.box()
        if piece.ground:
            low, high = np.minimum(low, piece.ground[0].min(0)), np.maximum(high, piece.ground[0].max(0))
        out[name] = (piece.triangles(), low / 100, high / 100)
    return out


def boxes(pieces, measure):
    """The eight corners of every placed piece's box, as x, y, z of the plan in metres: (pieces, 8, 3)."""
    out = np.empty((len(pieces), 8, 3))
    for k, (name, x, y, z, turn, size) in enumerate(pieces):
        _, low, high = measure[name]
        own = np.array([(a, b, c) for a in (low[0], high[0]) for b in (low[1], high[1]) for c in (low[2], high[2])]) * size
        out[k] = np.c_[vp.set_down(x, y, turn, own[:, :2]), z + own[:, 2]]
    return out


def in_views(plan, ground, pieces=None, grass=None, measure=None, rubble=None):
    """For every walked cell, the player standing in its middle: the triangles the game has to draw, by kind. Returns the cells and a dict."""
    pieces = placed(plan, ground) if pieces is None else pieces
    grass = tufts(plan, ground) if grass is None else grass
    rubble = stones(plan, ground) if rubble is None else rubble
    cost = np.where(rubble[:, 3] < STONE_HAND, *STONE_TRIANGLES)
    measure = measure or measures()
    corners, planes = boxes(pieces, measure), sides()
    names = [name for name, *_ in pieces]
    kind = np.array(["houses" if n.startswith(("house", "shed")) else "chapel" if n == "chapel" else "graves" if n.startswith("grave") else "trees" if n.startswith("tree") else "things" for n in names])
    full = np.array([measure[n][0] for n in names])
    light = np.array([measure[n.replace("tree_", "tree_far_")][0] if n.startswith("tree") else measure[n][0] for n in names])
    middle = corners.mean(1)
    # THE GROUND in pieces of 16 m: two triangles for every square metre.
    per = int(SECTION / STEP)
    parts = []
    for i in range(0, SIDE - 1, per):
        for j in range(0, SIDE - 1, per):
            z = ground.z[i : i + per + 1, j : j + per + 1]
            x0, y0, x1, y1 = i * STEP, j * STEP, min(i + per, SIDE - 1) * STEP, min(j + per, SIDE - 1) * STEP
            parts.append([(x, y, h) for x in (x0, x1) for y in (y0, y1) for h in (z.min(), z.max())])
    parts = np.array(parts)
    in_part = 2 * int(SECTION / GAME_STEP) ** 2
    cells = np.argwhere(plan.walked)
    out = {k: np.zeros(len(cells), int) for k in ("houses", "chapel", "graves", "things", "trees", "grass", "stones", "ground")}
    for n, cell in enumerate(cells):
        at = eye((cell + 0.5) * vp.CELL)
        seen = ~((corners - at) @ planes.T < 0).all(1).any(1)
        costs = np.where(np.linalg.norm(middle - at, axis=1) > TREE_NEAR, light, full)
        for k in ("houses", "chapel", "graves", "things", "trees"):
            out[k][n] = costs[seen & (kind == k)].sum()
        blades = grass[:, :3] - at
        out["grass"][n] = TUFT_TRIANGLES * int((((blades @ planes.T) >= 0).all(1) & (np.linalg.norm(blades, axis=1) <= TUFT_REACH)).sum())
        lumps = rubble[:, :3] - at
        out["stones"][n] = int(cost[((lumps @ planes.T) >= 0).all(1) & (np.linalg.norm(lumps, axis=1) <= TUFT_REACH)].sum())
        out["ground"][n] = in_part * int((~((parts - at) @ planes.T < 0).all(1).any(1)).sum())
    out["all"] = sum(out.values())
    return cells, out


def told(plan, cells, counts):
    order = np.argsort(counts["all"])
    lines = []
    for word, n in (("fullest", order[-1]), ("median", order[len(order) // 2]), ("emptiest", order[0])):
        lines.append(f"{word} view, from cell {tuple(int(v) for v in cells[n])}: {counts['all'][n]:,} triangles (" + ", ".join(f"{k} {counts[k][n]:,}" for k in counts if k != "all") + ")")
    return f"seed {plan.seed} floor {plan.floor}, {plan.outline}: {len(cells)} views\n  " + "\n  ".join(lines)


def main():
    seed, floor = int(sys.argv[1]), int(sys.argv[2]) if len(sys.argv) > 2 else 1
    plan = vp.make(seed, floor, outline=sys.argv[3] if len(sys.argv) > 3 else None)
    ground = land(plan)
    pieces, grass = placed(plan, ground), tufts(plan, ground)
    print(f"the land: {ground.z.min():+.1f} to {ground.z.max():+.1f} m, the chapel at {ground.mound:+.2f} m; {len(pieces)} pieces, {len(grass)} tufts of grass on the whole floor")
    print(told(plan, *in_views(plan, ground, pieces, grass)))


if __name__ == "__main__":
    main()
