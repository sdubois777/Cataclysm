"""Cloth that falls, hangs and lies still, in numpy only, so that a script makes the same folds each time.

Lengths are centimetres, z is up. A `Cloth` is a set of corners held together by threads (`Threads`): each thread wants its own length again and again
until it has nearly got it, as in "Position Based Dynamics" (Mueller and others, 2007). Threads that share no corner are worked on together,
which is what makes numpy fast enough: one second of a canvas of 20,400 corners took 12.6 s here.

What the cloth lies on is a function: it is given corners and gives them back outside of itself (`Floor`, `Box`, `Rods`, `Upright`).
"""

from __future__ import annotations

import numpy as np

GRAVITY = 981.0


class Threads:
    """Pairs of corners with the length they want. `soft` 1 is a thread that gives nothing, near 0 one that hardly resists; `slack` ones only pull."""

    def __init__(self, pairs, long, soft=1.0, slack=False):
        pairs = np.asarray(pairs, int)
        self.long, self.soft, self.slack = np.broadcast_to(np.asarray(long, float), (len(pairs),)), soft, slack
        self.groups = [(pairs[own, 0], pairs[own, 1], self.long[own]) for own in apart(pairs)]

    def pull(self, p, light):
        for a, b, long in self.groups:
            way = p[b] - p[a]
            now = np.sqrt((way * way).sum(1))
            off = now - long
            if self.slack:
                off = np.maximum(off, 0)
            both = light[a] + light[b]
            move = (self.soft * off / np.maximum(now * both, 1e-9))[:, None] * way
            p[a] += move * light[a, None]
            p[b] -= move * light[b, None]


def apart(pairs):
    """The pairs in groups; in no group does a corner appear twice."""
    left, groups = np.arange(len(pairs)), []
    many = int(pairs.max()) + 1 if len(pairs) else 0
    while len(left):
        taken, order = [], left
        used = np.zeros(many, bool)
        # A PAIR IS TAKEN when it is the first in the list at both of its corners; a few rounds fill a group.
        for _ in range(6):
            order = order[~used[pairs[order]].any(1)]
            if not len(order):
                break
            first = np.full(many, len(pairs))
            np.minimum.at(first, pairs[order, 0], order)
            np.minimum.at(first, pairs[order, 1], order)
            own = order[(first[pairs[order, 0]] == order) & (first[pairs[order, 1]] == order)]
            used[pairs[own]] = True
            taken.append(own)
        taken = np.concatenate(taken)
        groups.append(taken)
        left = np.setdiff1d(left, taken, assume_unique=True)
    return groups


def woven(rows, columns, step=None, there=None, closed=False, stiff=0.06, shear=0.35, lies=None, broad=0.0):
    """The threads of a cloth of `rows` by `columns` corners, `step` (along, across) apart: warp and weft, the slant, and a little stiffness.

    `lies` gives instead, rows x columns x 2, where each corner lies on the cloth while it is still flat. `there` marks the corners that exist;
    `closed` sews the last column to the first, as in a sack."""
    number = np.arange(rows * columns).reshape(rows, columns)
    # A STIFF CLOTH folds in wide waves: with `broad` it resists over four corners too.
    out = []
    for (down, right), soft in (((1, 0), 1.0), ((0, 1), 1.0), ((1, 1), shear), ((1, -1), shear), ((2, 0), stiff), ((0, 2), stiff), ((4, 0), stiff * broad), ((0, 4), stiff * broad)):
        if not soft:
            continue
        a = number[: rows - down]
        b = np.roll(number, -right, 1)[down:]
        if not closed and right:
            own = slice(0, columns - right) if right > 0 else slice(-right, columns)
            a, b = a[:, own], b[:, own]
        pairs = np.column_stack((a.ravel(), b.ravel()))
        if there is not None:
            pairs = pairs[there.ravel()[pairs].all(1)]
        if lies is None:
            long = np.hypot(down * step[0], right * step[1])
        else:
            flat = np.asarray(lies, float).reshape(-1, 2)
            long = np.linalg.norm(flat[pairs[:, 0]] - flat[pairs[:, 1]], axis=1)
        out.append(Threads(pairs, long, soft))
    return out


class Cloth:
    def __init__(self, corners, threads, weight=None):
        self.p = np.array(corners, float)
        self.v = np.zeros_like(self.p)
        #: How easily each corner is moved: 0 is a corner that is held.
        self.light = np.ones(len(self.p)) if weight is None else np.asarray(weight, float)
        self.threads = threads

    def fall(self, seconds, under=(), push=None, filled=(), dt=1 / 60, rounds=14, calm=0.985, grip=0.5):
        """Let time pass. `under`: what it lies on. `push(p, v)`: more acceleration for each corner. `filled`: what presses from within (`Grain`).

        `grip`: how much of its sliding a touch stops."""
        free = self.light > 0
        for _ in range(max(1, round(seconds / dt))):
            old = self.p.copy()
            more = np.zeros_like(self.p) if push is None else push(self.p, self.v)
            self.v[free] += ((0, 0, -GRAVITY) + more[free]) * dt
            self.p[free] += self.v[free] * dt
            for k in range(rounds):
                for one in self.threads:
                    one.pull(self.p, self.light)
                for one in filled:
                    self.p[free] += one(self.p)[free]
                if k % 3 == 2 or k == rounds - 1:
                    for thing in under:
                        self.meet(thing, old, free, grip if k == rounds - 1 else 0.0)
            self.v = (self.p - old) / dt * calm
            fast = np.linalg.norm(self.v, axis=1, keepdims=True)
            self.v *= np.minimum(1, 400 / np.maximum(fast, 1e-9))
        return self

    def meet(self, thing, old, free, grip):
        out = thing(self.p)
        moved = out - self.p
        far = np.sqrt((moved * moved).sum(1))
        touch = (far > 1e-6) & free
        if touch.any():
            self.p[touch] = out[touch]
            if grip:
                way = moved[touch] / far[touch, None]
                slid = self.p[touch] - old[touch]
                slid -= way * (slid * way).sum(1, keepdims=True)
                self.p[touch] -= grip * slid


# what cloth lies on -----------------------------------------------------------------------------------------------------------


class Floor:
    def __init__(self, high=0.0):
        self.high = high

    def __call__(self, p):
        out = p.copy()
        out[:, 2] = np.maximum(out[:, 2], self.high)
        return out


class Box:
    """A box with a rounded skin `off` cm thick: whoever is inside is put out through the nearest side."""

    def __init__(self, middle, size, off=0.6):
        self.middle, self.half = np.asarray(middle, float), np.asarray(size, float) / 2 + off

    def __call__(self, p):
        q = p - self.middle
        deep = self.half - np.abs(q)
        inside = (deep > 0).all(1)
        if not inside.any():
            return p
        out = p.copy()
        # CLOTH THAT LIES ON IT leaves by the top, even near an edge.
        deep[:, 2] = np.where((q[:, 2] > 0) & (deep[:, 2] < 6), 0, deep[:, 2])
        side = np.argmin(deep[inside], 1)
        own = np.flatnonzero(inside)
        out[own, side] = self.middle[side] + np.where(q[own, side] < 0, -1, 1) * self.half[side]
        return out


class Upright:
    """A round post or a barrel that stands."""

    def __init__(self, x, y, radius, low, high):
        self.at, self.radius, self.low, self.high = np.array((x, y), float), radius, low, high

    def __call__(self, p):
        q = p[:, :2] - self.at
        far = np.hypot(*q.T)
        inside = (far < self.radius) & (p[:, 2] < self.high) & (p[:, 2] > self.low)
        if not inside.any():
            return p
        out = p.copy()
        top = inside & (self.high - p[:, 2] < self.radius - far)
        out[top, 2] = self.high
        side = inside & ~top
        out[side, :2] = self.at + q[side] / np.maximum(far[side, None], 1e-6) * self.radius
        return out


class Grain:
    """What fills a sack: it keeps its volume, and it lies lower than it could, so that the sack is wide below and slack above.

    `rows`: how many rows of the sack, counted from its bottom, are filled."""

    def __init__(self, columns, rows, volume):
        self.columns, self.rows, self.volume = columns, rows, volume

    def __call__(self, p):
        g = p[: self.rows * self.columns].reshape(self.rows, self.columns, 3)
        middle = g.mean((0, 1))
        across, along = np.roll(g, -1, 1) - g, np.empty_like(g)
        along[:-1], along[-1] = g[1:] - g[:-1], g[-1] - g[-2]
        face = np.cross(across, along)
        inside = ((g - middle) * face).sum() / 3
        if inside < 0:
            face, inside = -face, -inside
        area = np.linalg.norm(face, axis=2)
        step = np.clip((self.volume - inside) / area.sum(), -0.4, 0.8)
        z = g[..., 2]
        weight = 0.35 + 1.5 * (z.max() - z) / max(np.ptp(z), 1.0) if step > 0 else 1.0
        out = np.zeros_like(p)
        out[: self.rows * self.columns] = (face / np.maximum(area, 1e-9)[..., None] * (0.5 * step * weight * np.ones_like(z))[..., None]).reshape(-1, 3)
        return out


class Pressed:
    """A rope drawn tight over a cloth: near it the cloth cannot stand higher than the rope. `outs` says for each point of the rope where outward is."""

    def __init__(self, way, outs, near=1.4):
        self.way, self.outs, self.near = np.asarray(way, float), np.asarray(outs, float), near

    def __call__(self, p):
        reach = np.flatnonzero((p[:, 0] > self.way[:, 0].min() - self.near) & (p[:, 0] < self.way[:, 0].max() + self.near))
        if not len(reach):
            return p
        far = ((p[reach][:, None] - self.way[None]) * (1, 1, 1)).astype(float)
        out = np.einsum("ijk,jk->ij", far, self.outs)
        flat = np.linalg.norm(far - out[..., None] * self.outs[None], axis=2)
        k = flat.argmin(1)
        own = np.arange(len(reach))
        high = out[own, k]
        hit = (flat[own, k] < self.near) & (high > 0) & (high < 25)
        made = p.copy()
        made[reach[hit]] -= self.outs[k[hit]] * high[hit, None]
        return made


class Rods:
    """Bent rods, each a row of close points and a thickness. Cloth is pushed to the OUTER side: `out` says, for each point, where that is.

    `deep`: cloth that far under a rod is still taken for cloth that slipped in, and lifted out. A rag that hangs down past its rod needs a small one."""

    def __init__(self, ways, outs, radius, deep=14.0):
        self.deep = deep
        self.ways, self.outs, self.radius = [np.asarray(w, float) for w in ways], [np.asarray(o, float) for o in outs], radius

    def __call__(self, p):
        made = p.copy()
        for way, away in zip(self.ways, self.outs, strict=True):
            near = np.flatnonzero(np.abs(p[:, 0] - way[:, 0].mean()) < self.radius + np.ptp(way[:, 0]) / 2 + 0.5)
            if not len(near):
                continue
            q = p[near]
            far = ((q[:, None, 1:] - way[None, :, 1:]) ** 2).sum(-1)
            k = far.argmin(1)
            off, aside = q - way[k], self.radius
            # THE ROD IS ROUND along x, and cloth that slipped in under it is lifted out again.
            room = np.sqrt(np.maximum(aside**2 - off[:, 0] ** 2, 0))
            up = (off * away[k]).sum(1)
            low = (up < room) & (up > -self.deep)
            made[near[low]] += away[k[low]] * (room - up)[low, None]
        return made


def looks(p, rows, columns, closed=False):
    """How each corner of a cloth of `rows` by `columns` corners looks outward: rows x columns x 3."""
    g = p.reshape(rows, columns, 3)
    down = np.gradient(g, axis=0)
    across = (np.roll(g, -1, 1) - np.roll(g, 1, 1)) / 2 if closed else np.gradient(g, axis=1)
    n = np.cross(down, across)
    return n / np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-9)


__all__ = ["Box", "Cloth", "Floor", "Grain", "Pressed", "Rods", "Threads", "Upright", "looks", "woven"]
