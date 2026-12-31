"""One floor of Death's silent village as ONE compressed file, which is what the game reads (`FCataclysmVillageFile`).

    python tools/bake_village_floor.py <folder> [outline] [seed] [floor]      writes <folder>/<outline>_<seed>_<floor>.cvf
    python tools/bake_village_floor.py <folder> all                           the floors the game has (`FLOORS`, 39 of them), a minute or two each
    python tools/bake_village_floor.py --told <file.cvf>                      what a file holds

The floor is made and checked in Python (`tools/models/village_plan.py`, `faults`), the game only sets it down: the coordinating
session's ruling of 2026-12-30. A floor that breaks a rule is never written.

THE FILE: the four letters `CVF1`, the length of what follows once it is unpacked (4 bytes, little end first), a sum of that
length's bytes and the packed bytes (4 bytes, `sum_of`: the game checks it BEFORE it unpacks, so a file cut off or damaged is
said in one sentence and never reaches the unpacker), and the floor, packed by zlib. Unpacked it is parts, each a name of four letters, its length in bytes (4) and its bytes, in any order; the game skips a
part it does not know. Every number has its little end first. Metres are the plan's: x is up the screen (the game's X), y across
(the game's Y), and a piece turned by `turn` on the screen has a yaw of `-turn` in the game.

    HEAD  seed, floor (int32), cells a side (int32), points a side (int32), metres a cell, metres between two points, the
          chapel's mound in metres (float32), then the outline's name (one byte of length, then letters)
    WALK  cells x cells bytes, x first: 1 where one walks
    BILT  one byte for every metre, x first: 1 where something is built (no tuft and no stone stands there)
    HIGH  points x points int16, x first: the land's height in half centimetres, AS DIFFERENCES: each number is what is left when
          the one before it in its row, the one in the row before, and (added back) the one before that are taken away
    HOLE  (points-1) x (points-1) bytes: 1 where a square of the land is left out, because an open grave brings its own ground
    LAYR  one byte of how many, then for each layer its name (a byte of length, letters), its points a side (uint16) and so many
          times so many bytes, 255 for 1: cold, worn, lee, dry, mud, fresh, soot, ice, on, churn. THE THREE WIDE ONES (cold, lee,
          dry: where frost lies, in areas of 7 to 30 m) have a point every metre and 64 steps, the others every half metre
    LANE  points x points pairs: centimetres along the road (uint16) and half centimetres to its side (int16); 0 where no road is near
    NAME  how many (uint16), then each piece's name (a byte of length, letters)
    PIEC  how many (uint32), then for each piece set down: which name (uint16), x, y, height in metres, turn in degrees, size, and
          how light its fresh wood is against the same wood elsewhere (float32): 1 everywhere but in the coffin makers' yard
    LAMP  how many (uint16), then for each light: what (a byte: 0 the lit room, 1 the window's light on the ground, 2 candles), and
          x, y, height in metres of where it is and of where it shines to (float32; candles shine all round)
    STOP  how many (uint32), then for each box that stops a body: x, y of its origin, turn, from and to along it, half its width,
          its height in metres (float32)
    ROAD  how many (uint32), then x, y in metres (float32) of the road, a point about every metre, from the village's gate
    VIEW  how many (uint16), then for each named place: its name (a byte of length, letters), x, y in metres (float32)
    CELL  cells x cells bytes, x first: WHAT EACH CELL IS TO THE GAME'S RULES (`play`): 0 nothing to walk on and nothing that stops a
          shot (the land outside, a garden, graves, the pond), 1 walked, 2 not walked and solid (a house, a shed, the chapel, the
          makers' yard), 3 walked ground whose middle something stands on, so that nobody is put there and nobody walks in, 4 the
          same, but the only way leads through it: it stays walked, and no creature is put there
    SPOT  ten int16: the cell the player arrives on, the stairs' cell, the place the last floor's boss is fought on (the first cell
          and one past the last, x0, y0, x1, y1) and the cell the boss stands on there, which is the stairs' when they lie in it

TUFTS AND FINE STONES ARE NOT IN THE FILE. They are chance on a rule (`village_land.tufts`, `stones`: none in the mud, in the
lane's churned band and where something is built, thin where one walks), 30,000 to 34,000 tufts a floor that zlib cannot make
smaller. The game sets them down by the same rule from the layers of this file, with its own chance from the floor's seed.

MEASURED ON `hamlets` 41 (2026-12-30): with every layer at half a metre and 256 steps the file was 625 KB, 480 of them the layers and
of those 447 the three wide ones; the heights in quarter centimetres as differences of rows were 108 KB.
"""

from __future__ import annotations

import pathlib
import struct
import sys
import zlib

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent / "models"))
import village_land as vl  # noqa: E402
import village_plan as vp  # noqa: E402

MAGIC = b"CVF1"
#: The layers the ground's material reads, in the file's order (`ACataclysmVillageGround` puts them into two pictures and a third).
LAYERS = ("cold", "worn", "lee", "dry", "mud", "fresh", "soot", "ice", "on", "churn")
#: One unit of a height: half a centimetre. Of the lane's measures: a centimetre along it, half a centimetre to its side.
HIGH_UNITS, LANE_UNITS = 200.0, np.array((100.0, 200.0))
#: A box that stops a body is so high where the plan gives no height; an open grave's is so long and half so wide, in metres.
STOPS_HIGH, GRAVE_STOPS = 2.0, (1.3, 0.65)
#: WHAT THE GAME'S CAMERA SEES round somebody at (0, 0): from so far before them to so far behind, and so far to each side, in metres
SEEN = (-3.0, 9.0, 9.0)
#: A PIECE OF HEDGE THAT STANDS ALONE IN THE OPEN GOES OUT (the order of 2026-12-30): one that belongs to no scene and has no
#: other hedge, wall or fence within so many metres. Field stones lie in its place, so that the cell still holds what stops one.
ALONE, INSTEAD = 6.0, ("stones_1", "stones_2")
#: FRESH WOOD is lighter in the coffin makers' yard than anywhere else (1.6 against 1.3 times the ground, as the screen shows it,
#: which is this much as light): within so many metres of the makers' own rack
MAKERS_YARD, MAKERS_LIGHT = 9.0, (1.6 / 1.3) ** 2.2
#: The wide layers: a point every so many of the land's, and so many of a byte's eight bits
WIDE, WIDE_EVERY, WIDE_BITS = ("cold", "lee", "dry"), 2, 6


#: WHAT A CELL IS TO THE GAME (`CELL`): see the head of this file
OUTSIDE, WALKED, SOLID, TAKEN, BARRED = range(5)
#: A walked cell is taken when a box that stops a body, grown by so many metres, covers its middle: nobody can stand there
TAKEN_GROWN = 0.75
#: THE LAST FLOOR'S BOSS is fought on a square of so many free cells a side (20 m; the order asks for 14 m at least) or of so many
#: (16 m); the square lies so many steps from where the player arrives at least; and of the squares the nearest to the stairs is
#: taken, the smaller one counted as so many steps farther off than it is
BOSS_SIDES, BOSS_FROM_START, BOSS_SMALLER_IS_FARTHER = (5, 4), 10, 3
#: What is not walked on and stops a shot: houses, sheds, the makers' yard and the chapel
SOLID_KINDS = (vp.HOUSE, vp.SHED, vp.THING, vp.CHAPEL)
#: A BODY is taken to be so many metres round its middle, and where it can go is asked on squares of a cell's eighth (half a
#: metre). The Brute's and the Archer's are 0.48 m (`BruteCapsuleRadius`, `ArcherCapsuleRadius`)
BODY, FINE = 0.5, 8
#: A floor keeps so many cells of ground to the rules at least (the plan's least walked cells are 620, and a tenth of them are taken)
LEAST_GROUND = 520


def steps_from(open_cells: np.ndarray, start) -> np.ndarray:
    """How many steps each cell is from `start` over the cells that are open, a step to one of four sides; -1 where none leads."""
    out = np.full(open_cells.shape, -1, int)
    if not open_cells[start]:
        return out
    out[start] = 0
    front = [tuple(start)]
    while front:
        after = []
        for x, y in front:
            for a, b in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                if 0 <= a < open_cells.shape[0] and 0 <= b < open_cells.shape[1] and open_cells[a, b] and out[a, b] < 0:
                    out[a, b] = out[x, y] + 1
                    after.append((a, b))
        front = after
    return out


def covered(boxes, cells: int, cell: float, grown: float) -> np.ndarray:
    """The cells whose middle one of `boxes` (`stops`), grown by `grown` metres, covers."""
    middle = (np.arange(cells) + 0.5) * cell
    x, y = np.meshgrid(middle, middle, indexing="ij")
    out = np.zeros((cells, cells), bool)
    for bx, by, turn, a, b, half, _ in boxes:
        s, c = np.sin(np.radians(turn)), np.cos(np.radians(turn))
        # A box's length runs along (sin, cos) of its turn, as `ACataclysmVillageGround::StopBlocksOf` sets it down.
        along, aside = (x - bx) * s + (y - by) * c, (x - bx) * c - (y - by) * s
        out |= (along >= a - grown) & (along <= b + grown) & (np.abs(aside) <= half + grown)
    return out


def body_reach(kinds: np.ndarray, boxes, start) -> np.ndarray:
    """The cells a body reaches from `start`: over the ground (`WALKED` and `BARRED`), `BODY` metres off its edge, as the game's
    unseen edge keeps it, and round every one of `boxes`, as the village's own blocks keep it. A cell is reached when any of it is.
    """
    cells = kinds.shape[0]
    ground = (kinds == WALKED) | (kinds == BARRED)
    step = vp.CELL / FINE
    whole = np.repeat(np.repeat(ground, FINE, 0), FINE, 1)
    free = np.pad(whole, 1)
    near = int(round(BODY / step))
    inside = np.ones_like(whole)
    for dx in range(-near, near + 1):
        for dy in range(-near, near + 1):
            inside &= np.roll(np.roll(np.pad(whole, near), dx, 0), dy, 1)[near:-near, near:-near]
    middle = (np.arange(cells * FINE) + 0.5) * step
    for bx, by, turn, a, b, half, _ in boxes:
        s, c = np.sin(np.radians(turn)), np.cos(np.radians(turn))
        reach = max(abs(a), abs(b), half) + BODY + step
        x0, x1 = np.searchsorted(middle, bx - reach), np.searchsorted(middle, bx + reach)
        y0, y1 = np.searchsorted(middle, by - reach), np.searchsorted(middle, by + reach)
        x, y = np.meshgrid(middle[x0:x1], middle[y0:y1], indexing="ij")
        along, aside = (x - bx) * s + (y - by) * c, (x - bx) * c - (y - by) * s
        inside[x0:x1, y0:y1] &= ~((along >= a - BODY) & (along <= b + BODY) & (np.abs(aside) <= half + BODY))
    free[1:-1, 1:-1] = inside
    seen = np.zeros_like(free)
    sx, sy = start
    front = [(int(x) + sx * FINE + 1, int(y) + sy * FINE + 1) for x, y in np.argwhere(inside[sx * FINE : (sx + 1) * FINE, sy * FINE : (sy + 1) * FINE])]
    for at in front:
        seen[at] = True
    while front:
        x, y = front.pop()
        for at in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if free[at] and not seen[at]:
                seen[at] = True
                front.append(at)
    return seen[1:-1, 1:-1].reshape(cells, FINE, cells, FINE).any(axis=(1, 3))


def play(plan) -> dict:
    """What the game's rules need of a floor: what each cell is, where the player arrives, the stairs, and the boss's place.

    THE GAME PUTS CREATURES AND OBJECTS ON THE MIDDLE OF A CELL. Things stand on the walked ground here, so a walked cell whose
    middle one of them covers is `TAKEN`: to the game it is no ground. One through which the only way leads stays walked and is
    `BARRED` to creatures. So everything that is `WALKED` or `BARRED` can be reached from the start.

    AND BY A BODY, NOT ONLY CELL BY CELL (`body_reach`). The plan leaves room to walk beside each thing; a cell that is `TAKEN` is
    closed as a whole, and where that shuts a way the cell is opened again as `BARRED`, the one that opens the most first. What
    no body reaches after that is `TAKEN` too: a corner behind a cart.
    """
    walked = np.asarray(plan.walked, bool)
    kinds = np.where(walked, WALKED, np.where(np.isin(plan.cells, SOLID_KINDS), SOLID, OUTSIDE)).astype(np.uint8)
    start, stairs = tuple(int(v) for v in plan.start), tuple(int(v) for v in plan.stairs)
    opened = walked.copy()
    for x, y in np.argwhere(covered(stops(plan), walked.shape[0], vp.CELL, TAKEN_GROWN) & walked):
        cell = (int(x), int(y))
        if cell in (start, stairs):
            kinds[cell] = BARRED
            continue
        opened[cell] = False
        if (steps_from(opened, start) >= 0).sum() == opened.sum():
            kinds[cell] = TAKEN
        else:
            opened[cell] = True
            kinds[cell] = BARRED
    boxes = stops(plan)
    for _ in range(40):
        ground = (kinds == WALKED) | (kinds == BARRED)
        lost = ground & ~body_reach(kinds, boxes, start)
        if not lost.any():
            break
        # THE TAKEN CELLS WITHIN TWO OF GROUND THAT IS CUT OFF: one of them shuts the way.
        near = np.zeros_like(lost)
        for x, y in np.argwhere(lost):
            near[max(x - 2, 0) : x + 3, max(y - 2, 0) : y + 3] = True
        best = None
        for x, y in np.argwhere(near & (kinds == TAKEN)):
            kinds[x, y] = BARRED
            still = int((((kinds == WALKED) | (kinds == BARRED)) & ~body_reach(kinds, boxes, start)).sum())
            kinds[x, y] = TAKEN
            if still < int(lost.sum()) and (best is None or still < best[0]):
                best = (still, (int(x), int(y)))
        if best is None:
            # NO CELL OPENS IT: what is cut off is no ground. The start and the stairs are never among it (`play_faults`).
            kinds[lost] = TAKEN
            continue
        kinds[best[1]] = BARRED
    opened = (kinds == WALKED) | (kinds == BARRED)
    free = kinds == WALKED
    from_stairs, from_start = steps_from(opened, stairs), steps_from(opened, start)
    best = None
    for side in BOSS_SIDES:
        for x in range(free.shape[0] - side + 1):
            for y in range(free.shape[1] - side + 1):
                if not free[x : x + side, y : y + side].all() or from_start[x : x + side, y : y + side].min() < BOSS_FROM_START:
                    continue
                inside = x <= stairs[0] < x + side and y <= stairs[1] < y + side
                stands = stairs if inside else (x + side // 2, y + side // 2)
                # THE NEAREST TO THE STAIRS, the smaller square counted as so many steps farther; of two as near, the one whose
                # middle lies nearer to them.
                far = (int(from_stairs[stands]) + (BOSS_SMALLER_IS_FARTHER if side < BOSS_SIDES[0] else 0),
                       abs(x + side / 2 - stairs[0] - 0.5) + abs(y + side / 2 - stairs[1] - 0.5), x, y)
                if best is None or far < best[0]:
                    best = (far, (x, y, x + side, y + side), stands)
    if best is None:
        raise ValueError(f"{plan.outline} {plan.seed} {plan.floor} has no free square of {BOSS_SIDES[-1]} cells for its boss")
    return {"kinds": kinds, "start": start, "stairs": stairs, "boss_place": best[1], "boss": tuple(int(v) for v in best[2]), "boxes": boxes}


def play_faults(told: dict) -> list:
    """What a floor's `play` breaks, in words."""
    kinds, out = told["kinds"], []
    opened = (kinds == WALKED) | (kinds == BARRED)
    steps = steps_from(opened, told["start"])
    for name in ("start", "stairs", "boss"):
        if not opened[told[name]]:
            out.append(f"the {name} lies on a cell nobody walks on")
    if (steps >= 0).sum() != opened.sum():
        out.append(f"{int(opened.sum() - (steps >= 0).sum())} cells of the walked ground cannot be reached from the start")
    cut = int((opened & ~body_reach(kinds, told["boxes"], told["start"])).sum())
    if cut:
        out.append(f"{cut} cells of the walked ground cannot be reached by a body of {BODY} m, which goes round what stands there")
    if opened.sum() < LEAST_GROUND:
        out.append(f"{int(opened.sum())} cells of ground are left, not {LEAST_GROUND} at least")
    if steps[told["stairs"]] < vp.LEAST_STEPS:
        out.append(f"the stairs are {steps[told['stairs']]} steps from the start, not {vp.LEAST_STEPS} at least")
    x0, y0, x1, y1 = told["boss_place"]
    if min(x1 - x0, y1 - y0) < BOSS_SIDES[-1] or not (kinds[x0:x1, y0:y1] == WALKED).all():
        out.append("the boss's place is not a square of free walked cells")
    if not (x0 <= told["boss"][0] < x1 and y0 <= told["boss"][1] < y1):
        out.append("the boss does not stand on its place")
    return out


def name_of(text: str) -> bytes:
    raw = text.encode("ascii")
    return struct.pack("<B", len(raw)) + raw


def part(name: str, data: bytes) -> bytes:
    return name.encode("ascii") + struct.pack("<I", len(data)) + data


def holes(plan) -> np.ndarray:
    """The squares of the land that an open grave's own strip replaces: as `village_draw.build` leaves them out."""
    i, j = np.meshgrid(np.arange(vl.SIDE - 1), np.arange(vl.SIDE - 1), indexing="ij")
    out = np.zeros(i.shape, bool)
    for x, y, opened, *_ in plan.graves:
        if opened:
            out |= (np.abs((i + 0.5) * vl.STEP - x) < vp.STRIP[0] / 2) & (np.abs((j + 0.5) * vl.STEP - y) < vp.STRIP[1] / 2)
    return out


def stops(plan) -> list:
    """Every box on walked ground that a body goes round, and every open grave: x, y, turn, from, to, half its width, height."""
    out = [(o.x, o.y, o.turn, o.box[0], o.box[1], o.box[2], vp.STANDS.get(o.what.split("_")[0], (0, 0, 0, 0, STOPS_HIGH))[4]) for o in plan.obstacles]
    out += [(x, y, turn, -GRAVE_STOPS[0], GRAVE_STOPS[0], GRAVE_STOPS[1], 0.5) for x, y, opened, _, _, turn in plan.graves if opened]
    return out


def seen_from(plan, places) -> np.ndarray:
    """For every walked cell's middle: how many of `places` the game's camera sees round somebody who stands there."""
    cells = np.argwhere(plan.walked)
    stand = (cells + 0.5) * vp.CELL
    off = np.asarray(places, float)[None, :, :2] - stand[:, None, :]
    return cells, stand, ((off[..., 0] > SEEN[0]) & (off[..., 0] < SEEN[1]) & (np.abs(off[..., 1]) < SEEN[2])).sum(1)


def nearest_walked(plan, p):
    stand = (np.argwhere(plan.walked) + 0.5) * vp.CELL
    return tuple(float(v) for v in stand[np.argmin(np.hypot(*(stand - np.asarray(p, float)).T))])


def views(plan) -> dict:
    """Where the film stands: each a place on walked ground, by what lies before the camera there."""
    out = {}
    road = np.asarray(plan.road, float)
    door = (np.array(plan.stairs) + 0.5) * vp.CELL
    # THE WHOLE VILLAGE is looked at as `village_draw.WHOLE_NEAR` says: half way from the village's gate to the stairs.
    out["whole"] = tuple(0.5 * road[0] + 0.5 * door)
    if plan.gate:
        gate = (np.array(plan.gate, float).reshape(-1, 2).mean(0) + 0.5) * vp.CELL
        along = int(np.argmin(np.hypot(*(road - gate).T)))
        out["gate"] = tuple(road[along])
        # THE WALK ends six metres inside the churchyard's gate.
        out["walk_ends"] = tuple(road[min(along + 6, len(road) - 1)])
    shut = [(x, y) for x, y, opened, *_ in plan.graves if not opened]
    if shut:
        _, stand, many = seen_from(plan, shut)
        out["graves"] = tuple(stand[int(np.argmax(many))])
    if plan.groups:
        out["court"] = nearest_walked(plan, plan.groups[0][:2])
    for name, first in (("gallows", "gallows"), ("makers", "makers")):
        found = [t for t in plan.things if t.name.startswith(first)]
        if found:
            out[name] = nearest_walked(plan, (found[0].x - 2.5, found[0].y))
    outside = [(x, y) for x, y, *_ in plan.trees if not plan.walked[min(int(x // vp.CELL), vp.CELLS - 1), min(int(y // vp.CELL), vp.CELLS - 1)]]
    if outside:
        _, stand, many = seen_from(plan, outside)
        out["belt"] = tuple(stand[int(np.argmax(many))])
    if plan.yards:
        x0, x1, y0, y1 = plan.yards[0]
        out["place"] = ((x0 + x1 + 1) / 2 * vp.CELL, (y0 + y1 + 1) / 2 * vp.CELL)
    return {name: (float(p[0]), float(p[1])) for name, p in out.items()}


def layer(values, wide: bool) -> bytes:
    """One layer's points a side and its bytes."""
    steps = np.round(np.clip(values, 0, 1) * 255).astype(np.uint8)
    if wide:
        steps = steps[::WIDE_EVERY, ::WIDE_EVERY] >> (8 - WIDE_BITS)
        # 63 IS 1 AGAIN: the top bits are repeated below, as a colour of six bits is widened.
        steps = (steps << (8 - WIDE_BITS)) | (steps >> (2 * WIDE_BITS - 8))
    return struct.pack("<H", steps.shape[0]) + steps.tobytes()


def alone(plan) -> set:
    """Where a piece of hedge stands alone in the open: x, y of each."""
    borders = np.array([(t.x, t.y) for t in plan.things if t.name.split("_")[0] in ("hedge", "wall", "fence")]).reshape(-1, 2)
    out = set()
    for thing in plan.things:
        if thing.name.startswith("hedge") and thing.scene < 0 and (np.hypot(*(borders - (thing.x, thing.y)).T) < ALONE).sum() <= 1:
            out.add((thing.x, thing.y))
    return out


def set_down(plan, ground) -> list:
    """Every piece of the floor as the game sets it down: `village_land.placed`, without the hedges that stand alone, and with how
    light each one's fresh wood is."""
    lone = alone(plan)
    makers = np.array([(t.x, t.y) for t in plan.things if t.name.startswith("makers")]).reshape(-1, 2)
    out = []
    for name, x, y, z, turn, size in vl.placed(plan, ground):
        if name.startswith("hedge") and (x, y) in lone:
            name, z = INSTEAD[len(out) % len(INSTEAD)], float(ground.high((x, y)))
        light = MAKERS_LIGHT if len(makers) and np.hypot(*(makers - (x, y)).T).min() < MAKERS_YARD else 1.0
        out.append((name, x, y, z, turn, size, light))
    return out


def lamps(plan, placed) -> list:
    """The one lit window's two lamps and the candles: what, where from, where to, in the plan's metres."""
    import village_pieces as pieces

    out = []
    for name, x, y, z, turn, size, _ in placed:
        if name == "candles":
            out.append((2, x, y, z + 0.24, x, y, z + 0.24))
        elif name.startswith("house") and pieces.piece(name).lamp is not None:
            # A piece's own points in cm, set down as `village_draw.moved` does: the plan's x is the drawing's second number.
            own = np.asarray(pieces.piece(name).lamp, float).reshape(-1, 3)
            a = np.radians(turn)
            c, s = np.cos(a), np.sin(a)
            at = np.c_[x + size * (s * own[:, 0] + c * own[:, 1]) / 100, y + size * (c * own[:, 0] - s * own[:, 1]) / 100, z + size * own[:, 2] / 100]
            out += [(0, *at[0], *at[1]), (1, *at[2], *at[3])]
    return out


def packed(plan, ground) -> bytes:
    """A floor's file, whole."""
    placed = set_down(plan, ground)
    lit = lamps(plan, placed)
    names = sorted({q[0] for q in placed})
    which = {name: k for k, name in enumerate(names)}
    high = np.round(ground.z * HIGH_UNITS).astype(np.int64)
    if np.abs(high).max() > 32767:
        raise ValueError(f"the land is {np.abs(ground.z).max():.1f} m high or deep: more than an int16 of half centimetres holds")
    rows = np.diff(np.diff(high, axis=0, prepend=0), axis=1, prepend=0)
    if np.abs(high).max() > 8000:
        raise ValueError("the land is more than 40 m high or deep: its differences may not fit")
    layers = {"cold": ground.cold, "worn": ground.worn, "lee": ground.lee, "dry": ground.dry, "mud": ground.mud, "fresh": ground.fresh, "soot": ground.soot,
              "ice": ground.ice, "on": ground.lane[..., 2], "churn": ground.lane[..., 4]}
    # THE LANE'S MEASURES are kept where a road is near and one point farther, so that the picture between two points is the road's.
    near = (ground.lane[..., 2] > 0) | (ground.lane[..., 4] > 0)
    grown = np.pad(near, 1)
    near = sum(grown[1 + a : grown.shape[0] - 1 + a, 1 + b : grown.shape[1] - 1 + b] for a in (-1, 0, 1) for b in (-1, 0, 1)) > 0
    lane = np.where(near[..., None], np.round(ground.lane[..., :2] * LANE_UNITS), 0)
    if lane[..., 0].min() < 0 or np.abs(lane[..., 1]).max() > 32767:
        raise ValueError(f"the road is {np.abs(lane[..., 1]).max() / LANE_UNITS[1]:.0f} m wide or runs backward: more than 16 bits hold")
    # A ROAD WITH ITS SIDE TRACKS LONGER THAN 655 M BEGINS AGAIN AT NOUGHT (`end` 2 is 722 m): the road's picture comes again
    # every 20.48 m, which goes into 655.36 m 32 times, so the ruts run on. The one place where it begins again is half a metre of
    # road whose picture is squeezed, because the game reads the measure between two points.
    lane[..., 0] = np.mod(lane[..., 0], 65536)
    lane = np.rec.fromarrays((lane[..., 0].astype("<u2"), lane[..., 1].astype("<i2")))
    boxes, road, seen = stops(plan), np.asarray(plan.road, np.float32)[:, :2], views(plan)
    told = play(plan)
    broken = play_faults(told)
    if broken:
        raise ValueError(f"{plan.outline} {plan.seed} {plan.floor} cannot be played and is not written: {broken[0]}")
    parts = [
        part("HEAD", struct.pack("<iiiifff", plan.seed, plan.floor, vp.CELLS, vl.SIDE, vp.CELL, vl.STEP, ground.mound) + name_of(plan.outline)),
        part("WALK", plan.walked.astype(np.uint8).tobytes()),
        part("BILT", np.asarray(ground.built, bool).astype(np.uint8).tobytes()),
        part("HIGH", rows.astype("<i2").tobytes()),
        part("HOLE", holes(plan).astype(np.uint8).tobytes()),
        part("LAYR", struct.pack("<B", len(LAYERS)) + b"".join(name_of(k) + layer(layers[k], k in WIDE) for k in LAYERS)),
        part("LANE", lane.tobytes()),
        part("NAME", struct.pack("<H", len(names)) + b"".join(name_of(k) for k in names)),
        part("PIEC", struct.pack("<I", len(placed)) + b"".join(struct.pack("<Hffffff", which[n], *more) for n, *more in placed)),
        part("LAMP", struct.pack("<H", len(lit)) + b"".join(struct.pack("<B6f", *one) for one in lit)),
        part("STOP", struct.pack("<I", len(boxes)) + b"".join(struct.pack("<7f", *box) for box in boxes)),
        part("ROAD", struct.pack("<I", len(road)) + road.astype("<f4").tobytes()),
        part("VIEW", struct.pack("<H", len(seen)) + b"".join(name_of(k) + struct.pack("<ff", *p) for k, p in seen.items())),
        part("CELL", told["kinds"].tobytes()),
        part("SPOT", struct.pack("<10h", *told["start"], *told["stairs"], *told["boss_place"], *told["boss"])),
    ]
    whole = b"".join(parts)
    long, body = struct.pack("<I", len(whole)), zlib.compress(whole, 9)
    return MAGIC + long + struct.pack("<I", sum_of(long + body)) + body


def sum_of(data: bytes) -> int:
    """The sum in a file's head (FNV-1a, 32 bits), as `FCataclysmVillageFile::SumOf` works it out in the game."""
    value = 0x811C9DC5
    for byte in data:
        value = ((value ^ byte) * 0x01000193) & 0xFFFFFFFF
    return value


def unpacked(data: bytes) -> dict:
    """The parts of a file by name, as bytes. Raises ValueError for anything that is not such a file."""
    if data[:4] != MAGIC or len(data) < 12:
        raise ValueError("not a village floor: it does not begin with CVF1")
    if struct.unpack("<I", data[8:12])[0] != sum_of(data[4:8] + data[12:]):
        raise ValueError("the file is cut off or damaged: the sum in its head is not the sum of its bytes")
    whole = zlib.decompress(data[12:])
    if len(whole) != struct.unpack("<I", data[4:8])[0]:
        raise ValueError("the file's own length is not what it unpacks to")
    out, at = {}, 0
    while at < len(whole):
        name, (long,) = whole[at : at + 4].decode("ascii"), struct.unpack("<I", whole[at + 4 : at + 8])
        out[name] = whole[at + 8 : at + 8 + long]
        at += 8 + long
    if at != len(whole):
        raise ValueError("the last part is cut off")
    return out


def bake(folder: pathlib.Path, outline: str = "hamlets", seed: int = 41, floor: int = 1) -> pathlib.Path:
    plan = vp.make(seed, floor, True, outline)
    broken = vp.faults(plan)
    if broken:
        raise ValueError(f"{outline} {seed} {floor} breaks a rule and is not written: {broken[0]}")
    data = packed(plan, vl.land(plan))
    folder.mkdir(parents=True, exist_ok=True)
    file = folder / f"{outline}_{seed}_{floor}.cvf"
    file.write_bytes(data)
    return file


#: THE FLOORS THE GAME HAS (the order of 2026-12-31): each outline with eight seeds, all as a first floor. Seed 41 of `hamlets` is the
#: floor the film and the tests have known since the first run. LEFT OUT: seed 3 of `mound`, where a body of 0.9 m or more cannot
#: reach the start (a reader's measure, 2026-12-31), so a large enemy would stand stuck at the gap while the player is safe.
LEFT_OUT = (("mound", 3),)
FLOORS = tuple((outline, 41 if (outline, seed) == ("hamlets", 1) else seed, 1) for outline in vp.OUTLINES for seed in range(1, 9) if (outline, seed) not in LEFT_OUT)


def bake_all(folder: pathlib.Path) -> list:
    """Every floor of `FLOORS`, one after the other; a line for each."""
    out = []
    for outline, seed, floor in FLOORS:
        file = bake(folder, outline, seed, floor)
        out.append(file)
        print(f"{file.name}: {file.stat().st_size:,} bytes", flush=True)
    return out


def told(file: pathlib.Path) -> str:
    data = file.read_bytes()
    parts = unpacked(data)
    seed, floor, cells, side, cell, step, mound = struct.unpack("<iiiifff", parts["HEAD"][:28])
    lines = [f"{file.name}: {len(data):,} bytes ({len(data) / 1024:.0f} KB), unpacked {sum(len(v) + 8 for v in parts.values()):,}; seed {seed}, floor {floor}, "
             f"{cells} cells of {cell:g} m, {side} points every {step:g} m, the mound {mound:.2f} m"]
    lines += [f"  {name}: {len(raw):,} bytes, packed alone {len(zlib.compress(raw, 9)):,}" for name, raw in parts.items()]
    return "\n".join(lines)


def main() -> int:
    given = sys.argv[1:]
    if len(given) == 2 and given[0] == "--told":
        print(told(pathlib.Path(given[1])))
        return 0
    if not given:
        print(__doc__)
        return 2
    if len(given) == 2 and given[1] == "all":
        print(f"{len(bake_all(pathlib.Path(given[0])))} floors baked")
        return 0
    file = bake(pathlib.Path(given[0]), *given[1:2], *(int(v) for v in given[2:4]))
    print(told(file))
    return 0


if __name__ == "__main__":
    sys.exit(main())
