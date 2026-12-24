"""What Demonic things are put together from: hewn black stone that can crack and burst, chains, bowls, coals, bands round a stone.

Lengths are centimetres, z is up, a thing looks along +x. A `Dark` pile is War's `Pile` in the Demonic pictures (`demon_surfaces.py`), with one
thing more: a corner's alpha says whether the picture's blue is metal (1) or heat (0), so each part says how hot it is.

STONE IS CUT OUT OF A FIELD. Blocks with flat sides are joined, `Crack` sheets run through them, and the same sheets that glow while a thing is
only damaged are the breaks between its pieces once it has burst. `stone` needs Blender, everything else is numbers only.
"""

from __future__ import annotations

import numpy as np
from demon_surfaces import CM, EDGE, LONG_CM, SIZE, STRIPS
from field import Field, noise, ridges, shards
from war_parts import Pile, turn, unit

AHEAD, LEFT, UP = np.eye(3)


def left_of(a, b, c):
    """More than 0 when the way a, b, c turns left, all three flat."""
    return (b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0])


def without_crumbs(corners, faces, least=0.06):
    """A cut can leave crumbs that hang in the air: only pieces with more than this share of all corners stay."""
    mine = np.arange(len(corners))
    while True:
        # EACH CORNER takes the lowest number among its neighbours until nothing changes any more.
        low = mine[faces].min(1)
        before = mine.copy()
        for k in range(faces.shape[1]):
            np.minimum.at(mine, faces[:, k], low)
        mine = mine[mine]
        if (mine == before).all():
            break
    _, piece, count = np.unique(mine, return_inverse=True, return_counts=True)
    keep = count[piece] > least * len(corners)
    new = np.cumsum(keep) - 1
    return corners[keep], new[faces[keep[faces].all(1)]]


class Block:
    """A hewn block: a box with leaning sides whose edges and corners were struck off by `cuts` more flat faces."""

    def __init__(self, middle, size, about=UP, degrees=0.0, taper=(1.0, 1.0), cuts=7, seed=0, deep=0.16):
        rng = np.random.default_rng(seed)
        half = np.asarray(size, float) / 2
        sides = []
        for k, sign in ((0, 1), (0, -1), (1, 1), (1, -1)):
            normal = np.zeros(3)
            normal[k], normal[2] = sign, half[k] * (1 - taper[k]) / (2 * half[2])
            sides.append((normal + rng.uniform(-0.06, 0.06, 3), half[k] * (1 + taper[k]) / 2))
        sides += [(UP + rng.uniform(-0.07, 0.07, 3), half[2]), (-UP, half[2])]
        for _ in range(cuts):
            normal = rng.choice((-1, 1), 3) * rng.dirichlet((0.9, 0.9, 0.9)) ** 0.7
            normal = unit(normal)
            reach = np.abs(normal) @ (half * ((1 + np.array((*taper, 1))) / 2))
            sides.append((normal, reach * (1 - deep * rng.uniform(0.35, 1.5))))
        length = np.array([np.linalg.norm(n) for n, _ in sides])
        self.normals = turn(np.array([unit(n) for n, _ in sides]), about, degrees)
        self.far = np.array([d for _, d in sides]) / length
        self.middle, self.reach = np.asarray(middle, float), np.linalg.norm(half) * 1.05

    def box(self):
        return self.middle - self.reach, self.middle + self.reach

    def __call__(self, p):
        q = p - self.middle
        out = q @ self.normals[0] - self.far[0]
        for n, d in zip(self.normals[1:], self.far[1:], strict=True):
            np.maximum(out, q @ n - d, out=out)
        return out


class Drum:
    """A round hollow or a round foot: upright, its bottom flat, a little wider at the top."""

    def __init__(self, foot, high, low_wide, top_wide):
        self.foot, self.high, self.low_wide, self.top_wide = np.asarray(foot, float), high, low_wide, top_wide

    def box(self):
        wide = max(self.low_wide, self.top_wide)
        return self.foot - (wide, wide, 0), self.foot + (wide, wide, self.high)

    def __call__(self, p):
        up = p[..., 2] - self.foot[2]
        wide = self.low_wide + (self.top_wide - self.low_wide) * np.clip(up / self.high, 0, 1)
        return np.maximum(np.hypot(p[..., 0] - self.foot[0], p[..., 1] - self.foot[1]) - wide, np.maximum(-up, up - self.high))


class Crack:
    """A bent sheet through a stone, `wide` cm open. `where` is a place on it, `across` the way that is square to it; it ends `far` from `where`.

    `coarse` makes the sheet's bends larger: a break through a stone of four metres has not the bumps of one through a small stone. Nothing is cracked
    above the height `top`."""

    def __init__(self, where, across, wide=3.0, far=90.0, deep=13.0, seed=0, bend=7.0, coarse=1.0, top=1e9):
        self.coarse, self.top = coarse, top
        self.where, self.across, self.wide, self.far, self.deep, self.seed, self.bend = np.asarray(where, float), unit(across), wide, far, deep, seed, bend

    def side(self, p):
        """How far a point lies before the sheet (more than 0) or behind it."""
        return (p - self.where) @ self.across + self.bend * noise(p, 27 * self.coarse, self.seed) + 0.36 * self.bend * noise(p, 9 * self.coarse, self.seed + 1)

    def gap(self, p):
        """How far a point is from the open crack's walls, less than 0 inside. It grows thinner toward its end, never the same twice."""
        away = np.linalg.norm(p - self.where, axis=-1) / self.far
        wide = self.wide * np.clip(1.15 - away, 0, 1) ** 0.6 * (1 + 0.45 * noise(p, 15, self.seed + 2))
        return np.where((away < 1.15) & (p[..., 2] < self.top), np.abs(self.side(p)) - wide / 2, 9.0)


class Rock:
    """Blocks joined to one stone, and the cracks in it."""

    def __init__(self, low, high, step=1.7, seed=0):
        self.field, self.seed, self.cracks, self.before = Field(low, high, step), seed, [], None
        #: Carved places (where, how wide): they are neither chipped nor thinned as the rest of the stone is.
        self.carved = []
        axes = [self.field.low[i] + step * np.arange(self.field.size[i]) for i in range(3)]
        self.points = np.stack(np.meshgrid(*axes, indexing="ij"), -1)

    def add(self, *blocks, soft=0.8):
        for block in blocks:
            self.field.add(block, soft)
        return self

    def crack(self, *cracks):
        """Open cracks: only as deep as each one says, so that a stone stays one stone."""
        # HOW DEEP a place lies is asked of the stone as it was before: a crack is cold at its rim and hot below.
        self.before = Field.__new__(Field)
        self.before.low, self.before.step, self.before.size, self.before.far = self.field.low, self.field.step, self.field.size, self.field.far
        self.before.d = self.field.d.copy()
        for c in cracks:
            self.field.d = np.maximum(self.field.d, -np.maximum(c.gap(self.points), -self.field.d - c.deep)).astype(np.float32)
            self.cracks.append(c)
        return self

    def piece(self, *sides, gap=0.6):
        """What lies on the given sides of cracks: (crack, 1 or -1) each. A new rock."""
        one = object.__new__(Rock)
        one.field, one.seed, one.cracks, one.points, one.before = object.__new__(Field), self.seed, [], self.points, None
        one.carved = self.carved
        one.field.low, one.field.step, one.field.size, one.field.far, one.field.hung = self.field.low, self.field.step, self.field.size, self.field.far, []
        d = self.field.d
        for c, sign in sides:
            d = np.maximum(d, gap - sign * c.side(self.points))
        one.field.d, one.broken = d.astype(np.float32), sides
        return one


class Dark(Pile):
    #: What is round keeps to 2 mm (`field.sides_for`).
    fine = True
    #: Where its surfaces lie in its pictures.
    strips = STRIPS

    def __init__(self, seed):
        super().__init__(seed)
        #: Which faces belong to round iron, links and rings: `object_models.py` lets the light run round them without an edge.
        self.round = set()
        #: How each corner looks outward, where a fine shape was photographed onto a light one (`altar_heads.py`).
        self.looks = []

    @classmethod
    def strip(cls, surface):
        low, high = cls.strips[surface]
        return low + EDGE, (high - low - 2 * EDGE) * LONG_CM

    def add(self, corners, faces, places, held=None, wear=None, shade=None, burn=None):
        """`burn`, one number for each corner: 1 glows as hot as its picture allows."""
        super().add(corners, faces, places, held, wear, shade)
        if burn is not None:
            burn = np.asarray(burn, float)
            for k, face in enumerate(faces, len(self.faces) - len(faces)):
                self.colours[k][:, 3] = 1 - burn[list(face)]

    def rubbed(self, *places, least=0.10):
        """Iron is bright only where something rubs or strikes: near `places` (place, reach). Everywhere else hardly at all."""
        points = np.vstack(self.corners)
        bright = np.full(len(points), least)
        for at, reach in places:
            bright = np.maximum(bright, np.clip(1.4 - np.linalg.norm(points - at, axis=1) / reach, 0, 1))
        low, high = self.strips["iron"]
        for face, places_, colour in zip(self.faces, self.places, self.colours, strict=True):
            if low < places_[:, 1].mean() < high:
                colour[:, 1] *= bright[list(face)]

    def piece(self):
        return len(self.corners)

    def lay(self, first, axis=UP, degrees=0.0, to=(0, 0, 0), about=(0, 0, 0)):
        for k in range(first, len(self.corners)):
            self.corners[k] = turn(self.corners[k], axis, degrees, about) + np.asarray(to, float)

    def on_floor(self, first, deep=1.5):
        """What was built since `first` is let down onto the floor and sinks in a little, so that nothing hovers."""
        self.lay(first, to=(0, 0, -min(c[:, 2].min() for c in self.corners[first:]) - deep))

    def cool(self, first, share=0.0):
        """What was built since `first` burns only with this share of its heat."""
        count, start = 0, sum(len(c) for c in self.corners[:first])
        for face, colour in zip(self.faces, self.colours, strict=True):
            if min(face) >= start:
                colour[:, 3] = 1 - (1 - colour[:, 3]) * share
                count += 1
        return count

    # iron -------------------------------------------------------------------------------------------------------

    def rope(self, *points, **more):
        first = len(self.faces)
        super().rope(*points, **more)
        self.round.update(range(first, len(self.faces)))

    def warm(self, first, *shone):
        """The iron that was built since face `first` glows where the coals at `shone` (place, reach, strength) shine on it."""
        corners = np.vstack(self.corners)
        for k in range(first, len(self.faces)):
            c = corners[list(self.faces[k])]
            away = unit(np.cross(c[1] - c[0], c[2] - c[0]) + 1e-9)
            light = self.light_on(c, np.repeat(away[None], len(c), 0), shone)
            self.colours[k][:, 3] = np.minimum(self.colours[k][:, 3], 1 - light)

    def chain(self, points, link=15.0, thick=1.5, around=0, bends=8, surface="iron", sag=0.0, astride=False):
        """Forged links along a way: straight sides, round ends of `bends` / 2 corners each. `sag` lets it hang. `astride`: for a chain of very many links, see `Pile.astride`."""
        way = np.asarray(points, float)
        if len(way) == 2 and sag:
            way = np.array((way[0], (way[0] + way[1]) / 2 - (0, 0, sag), way[1]))
        fine = np.concatenate([way[k] + (way[k + 1] - way[k]) * np.linspace(0, 1, 20, endpoint=k == len(way) - 2)[:, None] for k in range(len(way) - 1)])
        if len(way) > 2:
            for _ in range(60):
                fine[1:-1] = (fine[:-2] + 2 * fine[1:-1] + fine[2:]) / 4
        far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(fine, axis=0), axis=1))))
        many = max(1, round(far[-1] / (link * 0.70)))
        ends = np.stack([np.interp(np.linspace(0, far[-1], many + 1), far, fine[:, k]) for k in range(3)], 1)
        self.astride = astride
        half = max(bends // 2, int(np.ceil(self.sides(link * 0.29 + thick) / 2)))
        around = max(around, self.sides(thick)) if astride else around
        # HOW FAR OUTSIDE its circle a corner stands, of the link's bend and of its iron.
        bend, round_ = (2 / (1 + np.cos(np.pi / (2 * half))), 2 / (1 + np.cos(np.pi / around))) if astride else (1, 1)
        a = np.radians(np.linspace(-90 + 90 / half, 90 - 90 / half, half))
        a, end = np.concatenate((a, a + np.pi)), np.repeat((1, -1), half)
        for k in range(many):
            along, middle = unit(ends[k + 1] - ends[k]), (ends[k] + ends[k + 1]) / 2
            side = unit(np.cross(along, (0.2, 0.1, 1) if abs(along[2]) < 0.9 else (1, 0.2, 0)))
            other = turn(side, along, 90 * (k % 2) + self.rng.uniform(-16, 16))
            long, wide = link / 2 * self.rng.uniform(0.97, 1.04), link * 0.29 * bend
            self.rope(middle + (end * (long - wide) + np.cos(a) * wide)[:, None] * along + (np.sin(a) * wide)[:, None] * other, thick * round_, around, surface=surface, closed=True, soft=0.03)
        self.astride = False

    def ring(self, middle, axis, radius, thick, around=0, bends=None, surface="worn"):
        """A ring of round iron, bright where hands have held it. No edge of it lies further than 2 mm from the true circle."""
        bends = self.sides(radius + thick, bends or 0)
        axis = unit(axis)
        one = unit(np.cross(axis, (0.3, 0.2, 1)))
        a = np.arange(bends) / bends * 2 * np.pi
        self.rope(np.asarray(middle) + radius * (np.cos(a)[:, None] * one + np.sin(a)[:, None] * np.cross(axis, one)), thick, around, surface=surface, closed=True)

    def girdle(self, rock, middle, axis, high=6.0, thick=1.8, most=12, surface="iron", off=1.2):
        """An iron band drawn tight round a stone: it lies on what stands out and spans what does not, as a real one does."""
        axis = unit(axis)
        one = unit(np.cross(axis, (0.1, 0.2, 1) if abs(axis[2]) < 0.9 else (1, 0.1, 0)))
        two = np.cross(axis, one)
        a = np.arange(90) / 90 * 2 * np.pi
        out = np.cos(a)[:, None] * one + np.sin(a)[:, None] * two
        far = np.linspace(0, 150, 240)
        inside = np.max([rock.field.at((np.asarray(middle, float) + axis * up)[None, None] + far[None, :, None] * out[:, None]) < 0 for up in (-high / 2, high / 2)], 0)
        reach = np.array([far[np.flatnonzero(row)[-1]] if row.any() else 0.0 for row in inside]) + off
        spots = np.stack((np.cos(a) * reach, np.sin(a) * reach), 1)
        # ONLY THE CORNERS of the tightest line round all of it, the least important left out first.
        order, hull = np.lexsort((spots[:, 1], spots[:, 0])), []
        for walk in (order, order[::-1]):
            chain = []
            for k in walk:
                while len(chain) > 1 and left_of(spots[chain[-2]], spots[chain[-1]], spots[k]) <= 0:
                    chain.pop()
                chain.append(k)
            hull += chain[:-1]
        while len(hull) > most:
            p = spots[hull]
            before, after = p - np.roll(p, 1, 0), np.roll(p, -1, 0) - p
            hull.pop(int(np.argmin(np.abs(before[:, 0] * after[:, 1] - before[:, 1] * after[:, 0]))))
        rings = []
        for x, y in spots[hull]:
            on = np.asarray(middle, float) + x * one + y * two
            away = unit(x * one + y * two)
            low, up = (axis * (s * high / 2 + self.rng.uniform(-0.4, 0.4)) for s in (-1, 1))
            rings.append((on + low, on + up, on + up + away * thick, on + low + away * thick))
        self.loft(np.array(rings), surface, None, own_sides=True, wear=(0.1, 0.35, 0.35, 0.35), closed=True)

    # what burns -------------------------------------------------------------------------------------------------

    def embers(self, middle, radius, high=5.0, around=13, lumps=7, burn=1.0, squash=1.0):
        """A bed of coals: a bumpy round of the coals' picture with a few larger pieces lying on it."""
        a = np.arange(around) / around * 2 * np.pi
        corners = [np.array((0, 0, high))]
        for share, up in ((0.45, 0.85), (0.8, 0.45), (1.0, 0.0)):
            r = radius * share * (1 + (0 if share == 1 else 0.10) * self.rng.uniform(-1, 1, around))
            corners += list(np.stack((np.cos(a) * r, np.sin(a) * r * squash, high * (up + (share < 1) * self.rng.uniform(-0.45, 0.45, around))), 1))
        corners = np.array(corners)
        faces = [(0, 1 + k, 1 + (k + 1) % around) for k in range(around)]
        for i in range(2):
            faces += [(1 + i * around + k, 1 + (i + 1) * around + k, 1 + (i + 1) * around + (k + 1) % around, 1 + i * around + (k + 1) % around) for k in range(around)]
        low, tall = self.strip("coal")
        u = (corners[:, 0] + self.rng.uniform(50, 150)) / LONG_CM
        v = low + (tall - np.abs((corners[:, 1] + 200) % (2 * tall) - tall)) / LONG_CM
        # HOTTEST a little beside the middle, dead toward the rim: nothing glows evenly.
        spot = radius * np.array((0.25, -0.2, 0))
        hot = burn * np.clip(1.25 - np.linalg.norm(corners - spot, axis=1) / radius, 0.12, 1)
        self.add(corners + middle, faces, [np.stack((u[list(f)], v[list(f)]), 1) for f in faces], shade=np.full(len(corners), 0.5), burn=hot)
        for _ in range(lumps):
            b, r = self.rng.uniform(0, 2 * np.pi), radius * self.rng.uniform(0.1, 0.72)
            self.coal(np.asarray(middle) + (np.cos(b) * r, np.sin(b) * r * squash, high * (0.9 - 0.7 * r / radius) + 1.0), self.rng.uniform(0.10, 0.19) * radius, burn * self.rng.uniform(0.1, 0.8))

    def coal(self, at, size, burn=0.4):
        first = len(self.faces)
        self.clod(np.asarray(at, float), size, "coal", 0.8)
        for colour in self.colours[first:]:
            colour[:, 3] = 1 - burn

    # stone ------------------------------------------------------------------------------------------------------

    def stone(self, rock, most, rough=1.0, chips=9.0, heat=1.0, ash=1.0, inside=0.0, surface="stone", shone=(), pale=0.0, smooth=None, old=None):
        """A rock as at most `most` triangles in the stone's picture; the walls of its cracks wear the coals'. Only Blender can do this.

        `inside`: how much the broken faces of a `piece` still burn. `shone`: where coals lie and how far their light reaches on this stone. `pale`: lighter (more than 0) or sootier than other stone.
        `smooth`, `old`: functions of (corners, how each looks outward) that say between 0 and 1 how much hands and bodies have worn a place smooth, and how much old
        blood has dried there: that stands in the corners' red."""
        import blender_kit as kit

        bpy = kit.bpy
        corners, faces = without_crumbs(*kit.quads_of(rock.field))
        away = rock.field.slope(corners)
        hot = self.heat_of(rock, corners, away, inside)
        # FLAT CHIPS, not lumps: hewn stone breaks in faces. The walls of a crack stay as they are.
        big, gap = shards(corners, chips * 2.4, rock.seed + 41)
        small, near = shards(corners, chips, rock.seed + 42)
        calm = np.clip(1 - hot * 3, 0.15, 1)
        # NOT ALL EDGES ARE EQUALLY SHARP: here a big calm face, beside it a place full of small splinters.
        torn = np.clip(0.75 + 1.5 * noise(corners, 34, rock.seed + 46), 0.12, 1.7)
        off = (0.6 + 0.8 * torn) * big + torn * (1.3 * small - 0.6 * np.exp(-near / 0.6)) - 0.9 * np.exp(-gap / 0.9) + 0.5 * (ridges(corners, 6, rock.seed + 43, 2) - 0.6)
        care = np.zeros(len(corners))
        for at, wide in rock.carved:
            care = np.maximum(care, np.clip(1.5 - 1.5 * np.linalg.norm(corners - at, axis=1) / wide, 0, 1))
        off = off * (1 - 0.85 * care)
        if smooth:
            off = off * (1 - 0.88 * smooth(corners, away))
        thing = kit.new_mesh("stone", corners + away * (rough * calm * off)[:, None], faces)
        bpy.context.view_layer.objects.active = thing
        thing.select_set(True)
        group = thing.vertex_groups.new(name="thin")
        # THE WEIGHT SAYS HOW MUCH MAY GO: all of it where the stone is cold, less at the walls of a crack.
        keep = np.maximum(hot, 0.9 * care)
        for level in range(4):
            group.add(np.flatnonzero(keep > level * 0.2 if level else keep >= 0).tolist(), 1 - level * 0.3, "REPLACE")
        change = thing.modifiers.new("fewer", "DECIMATE")
        change.ratio, change.use_collapse_triangulate = most / (2 * len(faces)), True
        if (keep > 0.2).any():
            change.vertex_group, change.vertex_group_factor = "thin", 0.6
        bpy.ops.object.modifier_apply(modifier=change.name)
        thing.data.validate()
        uv = kit.unfolded(thing)
        corners = np.array([k.co[:] for k in thing.data.vertices])
        faces = np.array([k.vertices[:] for k in thing.data.polygons])
        away = np.array([k.normal[:] for k in thing.data.vertices])
        bpy.data.objects.remove(thing)
        # WHAT STANDS IN THE FLOOR is never seen.
        seen = corners[faces][..., 2].max(1) > -0.4 if self.sunk else np.ones(len(faces), bool)
        # A CORNER THAT NO FACE USES goes with them: Unreal drops it, and the model would then be smaller than its file.
        used, faces = np.unique(faces[seen], return_inverse=True)
        faces, uv, corners, away = faces.reshape(-1, 3), uv[seen], corners[used], away[used]
        hot = self.heat_of(rock, corners, away, inside) * heat
        burns = hot[faces].mean(1) > 0.10
        places = np.empty((len(faces), 3, 2))
        light = self.light_on(corners, away, shone)
        lit = ~burns & (light[faces].mean(1) > 0.04) & (surface == "stone")
        for own, name in ((burns, "coal"), (lit, "lit"), (~burns & ~lit, surface)):
            if own.any():
                low, high = self.strips[name]
                places[own] = kit.laid(corners, faces[own], uv[own], (0.0, low + EDGE, 1.0, high - low - 2 * EDGE), 1 / CM, SIZE)
        open_ = rock.field.shade(corners + 0.6 * away, away, (3.0, 7.0, 15.0))
        # EDGES ARE RUBBED LIGHT where little stone lies behind them; ash and dust lie on what looks up.
        edge = np.clip(1.25 + rock.field.at(corners - away * 5.0) / 4.0, 0, 1) * np.clip(open_ * 1.6 - 0.6, 0, 1)
        dust = np.clip(away[:, 2] * 1.3 - 0.25, 0, 1) * np.clip(0.75 + 0.7 * noise(corners, 21, rock.seed + 44), 0, 1)
        shade = np.clip(0.12 + pale + 0.42 * open_ + 0.42 * ash * dust + 0.10 * noise(corners, 30, rock.seed + 45), 0, 1)
        first = len(self.faces)
        self.add(corners, [tuple(f) for f in faces], places, None if old is None else old(corners, away), shade=shade, burn=np.where(hot > 0.02, hot, 0))
        for k, face in enumerate(faces, first):
            self.colours[k][:, 1] = edge[face]
            if lit[k - first] or (surface != "stone" and light[face].max() > 0.02):
                self.colours[k][:, 3] = 1 - light[face]
        return self

    #: Whether what lies under the floor is left out. A piece that is turned over later needs all its sides.
    sunk = True

    @staticmethod
    def light_on(corners, away, shone):
        """How much light of the coals at `shone` (place, reach, strength) falls on each corner: more the nearer it is and the more it looks at them."""
        out = np.zeros(len(corners))
        for at, reach, strong in shone:
            way = np.asarray(at, float) - corners
            far = np.linalg.norm(way, axis=1)
            faces_it = np.clip((away * way).sum(1) / np.maximum(far, 1e-6) + 0.12, 0, 1)
            out = np.maximum(out, strong * np.clip(1 - far / reach, 0, 1) ** 1.4 * faces_it)
        return np.clip(out, 0, 1)

    def heat_of(self, rock, corners, away, inside):
        """How hot a place on a stone is: the walls of its cracks, hottest at the bottom, uneven along their way."""
        hot = np.zeros(len(corners))
        for c in rock.cracks:
            wall = np.clip(1.25 - c.gap(corners) / 2.0, 0, 1) * np.clip(1.4 - np.linalg.norm(corners - c.where, axis=1) / c.far, 0, 1)
            wall = wall * np.clip((2.0 - rock.before.at(corners)) / 3.5, 0, 1)
            hot = np.maximum(hot, wall * np.clip(1.0 + 0.7 * noise(corners, 19, c.seed + 5), 0.15, 1))
        for c, _ in getattr(rock, "broken", ()):
            if inside:
                wall = np.clip(1.6 - np.abs(c.side(corners)) / 1.2, 0, 1)
                hot = np.maximum(hot, inside * wall * np.clip(0.2 + 1.1 * noise(corners, 17, c.seed + 6), 0, 1))
        return hot


__all__ = ["AHEAD", "LEFT", "UP", "Block", "Crack", "Dark", "Drum", "Rock"]
