"""THE COVER RULE: pictures of dust, smoke or a burst that are scattered must lie over each other as one body, and not stand apart.

The coordinating session on the game's pictures of 2026-12-31, when larger pictures alone had not helped (`NS_Slam_Demonic`: "a ring of separate lumps
round the blow", `NS_War_Heave`: "the lumps round it stand alone", `NS_Death_Reap`: "ten lumps strewn about"; the wall `NS_War_Crash`: "THIS is how
dust must look: one soft body, half see-through, torn, stones in it"): "What is wrong is not only the size: they stand apart."

    cover = number x area of what is visible of one picture / area of the ring or disc they lie in

worked out from an emitter's own numbers (place, speed with drag and fall, size over its life) at 0.1 s, at 0.3 s and at 0.8 of its life, for every
emitter that scatters MORE THAN THREE such pictures; the least of the three counts. An emitter that makes them all the time is taken as it stands
once it runs: as many as live at once, of every age, with the thing that carries it at rest (a stream behind something that flies stands further
apart than this says, and is judged in its pictures).

WHAT IS TAKEN FOR GRANTED, each a choice and none of them measured in the engine: what is seen of a picture is an ellipse of `FILLS` of its width and
height (a simulated puff fills 0.6 to 0.8 of its cell); the camera leans 60 degrees, so a height counts half; where they lie is the smaller of the
ring between the 5th and the 95th hundredth of their distances from their middle (plus half a picture) and of the ellipse of twice their spread
both ways (plus half a picture), which is what a row of them fills.

HELD AGAINST WHAT WAS JUDGED (2026-12-31, `tools/tests/test_effect_cover.py`): the wall's five pictures come to 1.7 and the dust beaten out of
Haymaker's target to 1.8; the refused ring of the Demonic slam to 0.4 and 0.3, Heave's lumps to 0.3 and 0.2, Death's strewn pictures to 0.15, the
Void's thud to 0.5. Any `LEAST` from 0.6 to 1.6 separates them, so it is the coordinating session's own "at least 1.5": the strictest that still
passes the wall. (By the first arithmetic, which knew only the ring and the disc, the wall came to 1.0, because a wall is a row.)

BELOW IT, in this order: the pictures larger, up to `WIDEST` cm; then the place narrower, which is less speed, down to `SLOWEST` of it; then more of
them, `MOST` at most. What still fails is named (`python tools/effect_cover.py`) and is done by hand. A picture is at most `OPAQUE` opaque.

Pure standard library: the effect scripts read it inside the editor, whose Python has nothing else.
"""
from __future__ import annotations

import functools
import math
import random
import re

#: The materials whose pictures the rule is about: the simulated puff in its three colours, and the simulated burst.
COVERING = ("MI_FX_Dust", "MI_FX_Smoke", "MI_Death_Dust", "MI_FX_Burst")
FILLS, LEAST, WIDEST, MOST, OPAQUE, SLOWEST, MORE_THAN, TALLEST = 0.7, 1.5, 220.0, 24, 0.55, 0.5, 3, 330.0
FINE = 20.0
#: When it is worked out, and how often chance is thrown for it. The same throws every time: what the rule makes of an emitter never changes by itself.
WHEN, OF_THE_LIFE, THROWS, SEED, LEAN = (0.1, 0.3), 0.8, 12, 20261231, math.radians(60.0)


class NotWorkedOut(ValueError):
    """An emitter whose place or speed asks for something only the game knows."""


class Three:
    """Three numbers, as `float3` in an emitter's settings."""
    __slots__ = ("x", "y", "z")

    def __init__(self, x, y, z=0.0):
        self.x, self.y, self.z = float(x), float(y), float(z)

    @staticmethod
    def of(value) -> Three:
        return value if isinstance(value, Three) else Three(value, value, value)

    def _with(self, other, how) -> Three:
        other = Three.of(other)
        return Three(how(self.x, other.x), how(self.y, other.y), how(self.z, other.z))

    def __add__(self, other):
        return self._with(other, lambda a, b: a + b)

    def __sub__(self, other):
        return self._with(other, lambda a, b: a - b)

    def __mul__(self, other):
        return self._with(other, lambda a, b: a * b)

    def __truediv__(self, other):
        return self._with(other, lambda a, b: a / b)

    def __rsub__(self, other):
        return Three.of(other) - self

    def __rtruediv__(self, other):
        return Three.of(other) / self

    def __neg__(self):
        return Three(-self.x, -self.y, -self.z)

    __radd__, __rmul__ = __add__, __mul__


def _normalize(value: Three) -> Three:
    long = math.sqrt(value.x ** 2 + value.y ** 2 + value.z ** 2)
    return value / max(long, 1e-6)


#: What an emitter's settings may call. Anything else is not worked out.
CALLS = {"float3": Three, "float2": Three, "cos": math.cos, "sin": math.sin, "sqrt": lambda x: math.sqrt(max(x, 0.0)), "abs": abs, "min": min, "max": max,
         "floor": math.floor, "fmod": math.fmod, "frac": lambda x: x - math.floor(x), "saturate": lambda x: min(max(x, 0.0), 1.0),
         "pow": lambda a, b: math.pow(max(a, 0.0), b), "lerp": lambda a, b, s: a + (b - a) * s, "normalize": _normalize, "radians": math.radians,
         "step": lambda edge, x: float(x >= edge)}
#: What stands for the game's own values while the effect is at rest, started on the floor, at its own size.
AT_REST = (("(float)Particles.UniqueID", "ID"), ("Engine.Owner.Scale.x", "1.0"), ("User.Floor", "0.0"), ("Engine.Owner.SystemXAxis", "float3(1.0, 0.0, 0.0)"),
           ("Engine.Owner.SystemYAxis", "float3(0.0, 1.0, 0.0)"), ("Engine.Owner.SystemZAxis", "float3(0.0, 0.0, 1.0)"))


@functools.lru_cache(maxsize=None)
def _read(text: str):
    for name, stands in AT_REST:
        text = text.replace(name, stands)
    text = text.replace("{age}", "AGE").replace("Particles.NormalizedAge", "AGE")
    unknown = sorted(set(re.findall(r"[A-Za-z_]+\.[A-Za-z_.]+|\?|\{[a-z]+\}", text)))
    if unknown:
        raise NotWorkedOut(" ".join(unknown)[:70])
    try:
        return compile(text.strip(), "<an emitter's setting>", "eval")
    except SyntaxError as error:
        raise NotWorkedOut(str(error)[:70]) from error


def worked_out(text, number: int, chance: random.Random, age: float = 0.0):
    """What a setting comes to for particle `number`, with `rand()` thrown by `chance`."""
    names = CALLS | {"ID": float(number), "AGE": age, "rand": lambda most: chance.random() * most}
    try:
        return eval(_read(str(text)), {"__builtins__": {}}, names)  # noqa: S307 -- the project's own emitter settings, and only `CALLS` can be called
    except NotWorkedOut:
        raise
    except Exception as error:  # noqa: BLE001 -- whatever a setting holds that this does not know
        raise NotWorkedOut(f"{type(error).__name__}: {error}"[:70]) from error


def under_the_rule(spec: dict) -> bool:
    """Whether an emitter scatters more than three pictures of dust, smoke or a burst. NOT THE FINE SINGLE THINGS, flakes of ash and threads of smoke
    below `FINE` cm: they are meant to be seen one by one (`FINE_BELOW` in `generate_skill_effects.py`)."""
    return (isinstance(spec, dict) and spec.get("material") in COVERING and many_of(spec) > MORE_THAN
            and sum(spec["wide"]) / 2 >= FINE)


def many_of(spec: dict) -> float:
    """How many of its pictures are there at once."""
    life = sum(spec["life"]) / 2
    return float(spec["burst"]) if spec.get("burst") else float(spec.get("rate", 0.0)) * life


@functools.lru_cache(maxsize=None)
def _thrown(at: str, speed: str, count: int) -> tuple:
    """Where each particle begins and how fast, `THROWS` times over. The same for the same settings."""
    chance = random.Random(SEED)
    throws = []
    for _ in range(THROWS):
        places = tuple(Three.of(worked_out(at, number, chance)) for number in range(count))
        speeds = tuple(Three.of(worked_out(speed, number, chance)) for number in range(count))
        throws.append((places, speeds, tuple(chance.random() for _ in range(count))))
    return tuple(throws)


def _hundredth(sorted_values: list, part: float) -> float:
    spot = (len(sorted_values) - 1) * part
    low = int(math.floor(spot))
    high = min(low + 1, len(sorted_values) - 1)
    return sorted_values[low] + (sorted_values[high] - sorted_values[low]) * (spot - low)


def _size_at(spec: dict, age: float, chance: random.Random) -> tuple[float, float]:
    grow = float(worked_out(spec.get("grow", "1.0"), 0, chance, age))
    try:
        size = Three.of(worked_out(spec.get("size", "1.0"), 0, chance, age))
    except NotWorkedOut:
        size = Three.of(1.0)
    return sum(spec["wide"]) / 2 * grow * size.x, sum(spec.get("tall", spec["wide"])) / 2 * grow * size.y


def cover_when(spec: dict, when: float | None, slower: float = 1.0) -> float:
    """The cover of an emitter `when` seconds after its burst, or as a stream stands once it runs (`when` None)."""
    life = sum(spec["life"]) / 2
    count = max(int(round(many_of(spec))), 1)
    drag, falls = float(spec.get("drag", 0.0)), float(spec.get("falls", 0.0))
    chance = random.Random(SEED + 1)
    found = []
    for places, speeds, ages in _thrown(str(spec.get("at", "float3(0.0, 0.0, 0.0)")), str(spec.get("speed", "float3(0.0, 0.0, 0.0)")), count):
        flat, seen = [], 0.0
        for place, speed, part in zip(places, speeds, ages, strict=True):
            age = when if when is not None else part * life
            gone = (1.0 - math.exp(-drag * age)) / drag if drag else age
            here = place + speed * (gone * slower)
            high = here.z + 0.5 * falls * age * age
            flat.append((here.x, here.y * math.sin(LEAN) + high * math.cos(LEAN)))
            wide, tall = _size_at(spec, min(age / life, 1.0), chance)
            seen += math.pi / 4.0 * wide * tall * FILLS * FILLS
        half = math.sqrt(seen / count / math.pi)
        middle = (sum(x for x, _ in flat) / count, sum(y for _, y in flat) / count)
        far = sorted(math.hypot(x - middle[0], y - middle[1]) for x, y in flat)
        outer, inner = _hundredth(far, 0.95) + half, max(_hundredth(far, 0.05) - half, 0.0)
        ring = math.pi * (outer * outer - inner * inner)
        # THE ELLIPSE OF TWICE THEIR SPREAD BOTH WAYS: a row of pictures fills that, and not the disc it would sweep.
        xx = sum((x - middle[0]) ** 2 for x, _ in flat) / count
        yy = sum((y - middle[1]) ** 2 for _, y in flat) / count
        xy = sum((x - middle[0]) * (y - middle[1]) for x, y in flat) / count
        mean, apart = (xx + yy) / 2.0, math.sqrt(((xx - yy) / 2.0) ** 2 + xy * xy)
        ellipse = math.pi * (2.0 * math.sqrt(max(mean + apart, 0.0)) + half) * (2.0 * math.sqrt(max(mean - apart, 0.0)) + half)
        found.append(seen / min(ring, ellipse))
    return sum(found) / len(found)


def place_across(spec: dict) -> float:
    """How far across the place is that an emitter's pictures fill, in cm at the effect's scale of one: twice the distance from their middle within
    which nineteen of twenty of them lie when they are furthest apart, and one picture more. Raises `NotWorkedOut`."""
    life = sum(spec["life"]) / 2
    drag, falls = float(spec.get("drag", 0.0)), float(spec.get("falls", 0.0))
    found = []
    for places, speeds, ages in _thrown(str(spec.get("at", "float3(0.0, 0.0, 0.0)")), str(spec.get("speed", "float3(0.0, 0.0, 0.0)")), max(int(round(many_of(spec))), 8)):
        here = []
        for place, speed, part in zip(places, speeds, ages, strict=True):
            age = OF_THE_LIFE * life if spec.get("burst") else part * life
            gone = (1.0 - math.exp(-drag * age)) / drag if drag else age
            spot = place + speed * gone
            here.append((spot.x, spot.y, spot.z + 0.5 * falls * age * age))
        middle = [sum(one[axis] for one in here) / len(here) for axis in range(3)]
        far = sorted(math.dist(one, middle) for one in here)
        found.append(2.0 * _hundredth(far, 0.95))
    return sum(found) / len(found) + _size_at(spec, OF_THE_LIFE, random.Random(SEED + 1))[0]


def spread(spec: dict) -> tuple[tuple[float, float], tuple[float, float]]:
    """How far the places of an emitter lie apart along their longer and their shorter way, in cm (twice their spread each way, seen from above): soon
    after they were made and at `OF_THE_LIFE`. A row is long and narrow at both moments, a ring as long as it is narrow. Raises `NotWorkedOut`."""
    life, drag = sum(spec["life"]) / 2, float(spec.get("drag", 0.0))
    found = []
    for part in (0.05, OF_THE_LIFE):
        age = part * life
        gone = (1.0 - math.exp(-drag * age)) / drag if drag else age
        flat = [(place.x + speed.x * gone, place.y + speed.y * gone) for places, speeds, _ in
                _thrown(str(spec.get("at", "float3(0.0, 0.0, 0.0)")), str(spec.get("speed", "float3(0.0, 0.0, 0.0)")), max(int(round(many_of(spec))), 8))
                for place, speed in zip(places, speeds, strict=True)]
        mx, my = sum(x for x, _ in flat) / len(flat), sum(y for _, y in flat) / len(flat)
        xx, yy = sum((x - mx) ** 2 for x, _ in flat) / len(flat), sum((y - my) ** 2 for _, y in flat) / len(flat)
        xy = sum((x - mx) * (y - my) for x, y in flat) / len(flat)
        mean, apart = (xx + yy) / 2.0, math.sqrt(((xx - yy) / 2.0) ** 2 + xy * xy)
        found.append((2.0 * math.sqrt(max(mean + apart, 0.0)), 2.0 * math.sqrt(max(mean - apart, 0.0))))
    return found[0], found[1]


def cover(spec: dict, slower: float = 1.0) -> float:
    """The least cover of an emitter over what is seen of it. Raises `NotWorkedOut`."""
    if not spec.get("burst"):
        return cover_when(spec, None, slower)
    life = sum(spec["life"]) / 2
    return min(cover_when(spec, when, slower) for when in sorted({t for t in (*WHEN, OF_THE_LIFE * life) if t <= life}))


def _most_opaque(spec: dict) -> float | None:
    """The most a picture's own share of opacity reaches over its life, or None where that is not worked out."""
    chance = random.Random(SEED + 2)
    try:
        return max(float(worked_out(spec["alpha"], number, chance, step / 20.0)) for step in range(21) for number in range(3))
    except NotWorkedOut:
        return None


def _larger(spec: dict, times: float) -> dict:
    middle = sum(spec["wide"]) / 2
    taller = max(min(times, TALLEST / max(spec["tall"])), 1.0)
    made = spec | {"wide": tuple(round(one * times, 1) for one in spec["wide"]), "tall": tuple(round(one * taller, 1) for one in spec["tall"])}
    if not (spec.get("floor") or spec.get("flat") or "plane" in spec):
        # LIFTED by a part of what it grew, as a mass is: its body stays where the smaller one's was and is not under the floor.
        made["at"] = f"{spec['at']} + float3(0.0, 0.0, {0.3 * middle * (times - 1.0):.1f})"
    return made


#: What the rule has made already, so that an emitter one script takes from another is not slowed twice.
_MADE: dict = {}


def covered(spec: dict, opaque: bool = True) -> tuple[dict, str | None]:
    """The emitter as the rule makes it, and what is to be said of it: None where it holds, else why it does not. `opaque` False leaves its opacity."""
    if not under_the_rule(spec):
        return spec, None
    if id(spec) in _MADE and _MADE[id(spec)][0] is spec:
        return _MADE[id(spec)]
    made, said = _covered(spec, opaque)
    _MADE[id(made)] = (made, said)
    return made, said


def _covered(spec: dict, opaque: bool) -> tuple[dict, str | None]:
    made = dict(spec)
    most = _most_opaque(spec)
    if opaque and spec["material"] != "MI_FX_Burst" and (most is None or most > OPAQUE + 0.005):
        made["alpha"] = f"min({OPAQUE}, {spec['alpha']})"
    try:
        now = cover(made)
    except NotWorkedOut as error:
        return made, f"not worked out ({error})"
    if now >= LEAST:
        return made, None
    # FIRST LARGER, in five even steps up to `WIDEST`, and no further than is needed.
    middle = sum(spec["wide"]) / 2
    if middle < WIDEST - 1.0:
        for step in range(1, 6):
            larger = _larger(made, (WIDEST / middle) ** (step / 5.0))
            now = cover(larger)
            if now >= LEAST or step == 5:
                made = larger
                break
    # THEN THE PLACE NARROWER: less speed.
    slower = 1.0
    if now < LEAST and "speed" in spec:
        for slower in (0.9, 0.8, 0.7, 0.6, SLOWEST):
            now = cover(made, slower)
            if now >= LEAST:
                break
        made["speed"] = f"({spec['speed']}) * {slower}"
    # THEN MORE OF THEM.
    many = "burst" if spec.get("burst") else "rate"
    for _ in range(3):
        count = many_of(made)
        if now >= LEAST or count >= MOST:
            break
        more = min(MOST, math.ceil(count * LEAST / now + 0.5)) / count
        made[many] = math.ceil(made[many] * more) if many == "burst" else round(made[many] * more, 1)
        now = cover(made, 1.0)
    return made, None if now >= LEAST else f"still {now:.2f} of {LEAST}"
