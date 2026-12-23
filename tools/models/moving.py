"""The arithmetic every creature's movement is made of: turns, limbs that reach a given place, and soft ways between times. No Blender in here.

Lengths are centimetres, the front is towards minus y, the creature's left is plus x and z is up. No bone is turned at rest.
"""

from __future__ import annotations

import numpy as np


def turned(pitch=0.0, roll=0.0, yaw=0.0):
    """Degrees to a matrix. Pitch above nought leans what stands up forward, roll above nought leans it to its left, yaw turns to its left."""
    a, b, c = np.radians((pitch, roll, yaw))
    x = np.array(((1, 0, 0), (0, np.cos(a), -np.sin(a)), (0, np.sin(a), np.cos(a))))
    y = np.array(((np.cos(b), 0, np.sin(b)), (0, 1, 0), (-np.sin(b), 0, np.cos(b))))
    z = np.array(((np.cos(c), -np.sin(c), 0), (np.sin(c), np.cos(c), 0), (0, 0, 1)))
    return z @ x @ y


def _unit(way):
    return way / np.linalg.norm(way)


def _frame(way, hinge):
    """The axes of a bone that runs along `way` in a limb whose middle joint turns about `hinge`."""
    way = _unit(way)
    return np.stack((way, hinge, np.cross(way, hinge)), 1)


def _rest_bend(upper, lower):
    """Which way the middle joint already points in the stand the body was built in."""
    whole = _unit(upper + lower)
    return _unit(upper - whole * (upper @ whole))


def limb(start, target, upper, lower, points):
    """The turn of a limb's two bones so that its end is at `target` and its middle joint points along `points`. A place too far away is reached for."""
    a, b = np.linalg.norm(upper), np.linalg.norm(lower)
    way = np.asarray(target, float) - start
    far = np.clip(np.linalg.norm(way), abs(a - b) + 1, (a + b) * 0.995)
    way = _unit(way)
    out = np.asarray(points, float) - way * (way @ points)
    out = _unit(out)
    along = (a * a - b * b + far * far) / (2 * far)
    middle = start + way * along + out * np.sqrt(max(a * a - along * along, 0))
    # THE HINGE is taken from the whole limb and not from each bone: a bone of a tightly folded limb would turn over.
    hinge, built = np.cross(out, way), np.cross(_rest_bend(upper, lower), _unit(upper + lower))
    return _frame(middle - start, hinge) @ _frame(upper, built).T, _frame(start + way * far - middle, hinge) @ _frame(lower, built).T


def ease(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def swell(t, rises, holds, falls):
    """0, up to 1 between the first two times, there until the third is over, and back."""
    return float(ease((t - rises[0]) / max(rises[1] - rises[0], 1e-6)) * (1 - ease((t - holds) / max(falls - holds, 1e-6))))


def through(times, values, t):
    """A soft line through values at set times, still at the first and the last and nowhere between: so a blow does not stop at each drawn pose."""
    times, values = np.asarray(times, float), np.asarray(values, float)
    if t <= times[0] or t >= times[-1]:
        return values[0 if t <= times[0] else -1]
    k = int(np.searchsorted(times, t, "right")) - 1
    wide = np.diff(times)
    slopes = np.diff(values, axis=0) / wide[:, None]
    # WHERE THE WAY TURNS BACK the line is still for a moment; elsewhere it passes with the mean speed of both sides. It never swings beyond a pose.
    rate = np.zeros_like(values)
    for n in range(1, len(times) - 1):
        a, b = slopes[n - 1], slopes[n]
        with np.errstate(divide="ignore", invalid="ignore"):
            w1, w2 = 2 * wide[n] + wide[n - 1], wide[n] + 2 * wide[n - 1]
            rate[n] = np.where(a * b > 0, (w1 + w2) / (w1 / a + w2 / b), 0.0)
    h, q = wide[k], (t - times[k]) / wide[k]
    return ((1 + 2 * q) * (1 - q) ** 2 * values[k] + q * (1 - q) ** 2 * h * rate[k] + q * q * (3 - 2 * q) * values[k + 1] + q * q * (q - 1) * h * rate[k + 1])


def stepping(share, lands, reach, under, high, distance):
    """Where a hand or a foot of a running creature is, and 0 on the ground to 1 at the top of its throw.

    On the ground it goes back exactly as fast as the creature runs. `distance` is what the creature covers in one round of the movement."""
    x, y = under
    down = reach / distance
    p = (share - lands) % 1.0
    if p < down:
        return np.array((x, y - reach / 2 + distance * p, 0.0)), 0.0
    q = (p - down) / (1 - down)
    # THE SPEED IS THE SAME at both ends of the throw, so the limb neither stops nor jumps where it leaves the ground and lands.
    rate = distance * (1 - down)
    h = ((1 + 2 * q) * (1 - q) ** 2, q * (1 - q) ** 2, q * q * (3 - 2 * q), q * q * (q - 1))
    ahead = h[0] * (y + reach / 2) + h[1] * rate + h[2] * (y - reach / 2) + h[3] * rate
    return np.array((x * (1 - 0.12 * np.sin(np.pi * q)), ahead, high * np.sin(np.pi * q) ** 1.2)), float(np.sin(np.pi * q))
