"""Leather wound round two legs as leather lies: in bundles, each turn on or beside the last, and one strand aslant from bundle to bundle.

Used by the lash of Entangle (`war_cunning_gear.py`) and the cords of Bolas (`war_close_gear.py`). Turns at even distances look like a wire spring.
"""

from __future__ import annotations

import functools

import numpy as np
from war_parts import unit

#: Into how many pieces one turn is cut. The same for every winding, so that a turn knows what lies under it at the same angle.
SIDES = 22


def legs(at):
    """HOW THICK A LEG IS so many cm above the floor, and how far its middle is from the body's: both in cm. Above 84 they grow together into the hips."""
    return np.interp(at, (10, 35, 50, 70, 84, 100), (5.6, 7.0, 7.4, 8.8, 11.0, 13.6)), np.interp(at, (10, 70, 84, 100), (10.5, 10.5, 8.0, 3.5))


def round_both(a, at):
    """How far from the middle a cord lies that is drawn tight round both legs: on each leg's outer side, and straight over the gap between them."""
    thick, apart = legs(at)
    c, s = np.abs(np.cos(a)), np.abs(np.sin(a))
    return np.where(thick * s <= apart * c, thick / np.maximum(c, 1e-6), apart * s + np.sqrt(np.maximum(thick**2 - (apart * c) ** 2, 0)))


@functools.lru_cache
def corners_of_a_turn(sides):
    """AT WHICH ANGLES a turn of so many pieces is cut: mostly where it bends round a leg's outer side, and seldom where it runs straight from leg to leg. And how much of the turn has
    been laid at each, so that leather that climbs climbs evenly."""
    a = np.linspace(0, 2 * np.pi, 1441)
    r = round_both(a, np.full(1441, 45.0))
    way = np.column_stack((np.cos(a) * r, np.sin(a) * r))
    ahead = np.diff(way, axis=0)
    turned = np.abs(np.diff(np.unwrap(np.arctan2(ahead[:, 1], ahead[:, 0]))))
    long = np.linalg.norm(ahead, axis=1)
    share = np.concatenate(([0], np.cumsum(0.65 * np.append(turned, 0) / turned.sum() + 0.35 * long / long.sum())))
    angles = np.interp(np.arange(sides) / sides, share / share[-1], a)
    return angles, np.interp(angles, a, np.concatenate(([0], np.cumsum(long) / long.sum())))


class Windings:
    """What is wound on, turn after turn. Each turn lies on those under it."""

    def __init__(self, p, wide, thick, room, sides=SIDES, tilt=0.0):
        """`tilt`: by how many cm a turn is higher on one side than on the other. The high side wanders round, so that the turns cross."""
        self.p, self.wide, self.thick, self.room, self.sides, self.tilt = p, wide, thick, room, sides, tilt
        self.under = [[] for _ in range(sides)]

    def way(self, first, plan):
        """`plan`: (turns, height at their end) one after another; the first is (0, height). Answers the middle of the leather and which way is out."""
        sides, (corners, laid) = self.sides, corners_of_a_turn(self.sides)
        turns, heights = np.cumsum([one[0] for one in plan]), [one[1] for one in plan]
        many = round(turns[-1] * sides)
        index = np.arange(many + 1)
        on = laid[(first + index) % sides] + (first + index) // sides
        on = (on - on[0]) * turns[-1] / (on[-1] - on[0])
        a = corners[(first + index) % sides] + (first + index) // sides * 2 * np.pi
        phase = self.p.rng.uniform(0, 7, 2)
        # NO TWO TURNS RUN LEVEL WITH EACH OTHER.
        at = np.interp(on, turns, heights) + self.wide * (0.20 * np.sin(1.31 * a + phase[0]) + 0.13 * np.sin(0.43 * a + phase[1]))
        at = at + self.tilt * np.sin(1.23 * a + phase[1])
        lifts = np.zeros(many + 1)
        for i in index:
            below = self.under[(first + i) % sides]
            for high, lift in below:
                # WHERE IT COVERS MORE THAN A THIRD of an earlier turn it lies on that; beside it, on the leg.
                lifts[i] = max(lifts[i], (lift + self.thick * 1.02) * np.clip((self.wide * 0.98 - abs(at[i] - high)) / (self.wide * 0.35), 0, 1))
            below.append((at[i], lifts[i]))
        # IT IS STIFF: it goes up and down gently.
        for _ in range(2):
            lifts = np.maximum(lifts, np.convolve(np.pad(lifts, 1, "edge"), (0.25, 0.5, 0.25), "valid"))
        r = round_both(a, at) * (1 + self.room) + 0.9 + self.thick / 2 + lifts
        way = np.column_stack((np.cos(a) * r, np.sin(a) * r, at))
        ahead = unit(np.gradient(way, axis=0))
        out = unit(np.cross(ahead, (0, 0, 1)))
        out *= np.sign((out * way * (1, 1, 0)).sum(1, keepdims=True))
        return way, ahead, out

    def strap(self, way, ahead, out, narrower=None):
        """Its rings: flat, with its broad side outward and its outer edges bevelled."""
        up = np.cross(out, ahead)
        half = self.wide / 2 * (np.ones(len(way)) if narrower is None else narrower) * (1 + self.p.rng.uniform(-0.05, 0.05, len(way)))
        corners = ((-1, -0.5), (1, -0.5), (0.74, 0.5), (-0.74, 0.5))
        return np.stack([way + up * (half * u)[:, None] + out * self.thick * o for u, o in corners], axis=1)
