"""Works out a material's shader words with numpy, so that a test measures the words that go into the material and not a copy of them.

It knows what `generate_void_dungeons.py` and `warlord_granite.py` write and no more: declarations, `=`, `+=`, `*=`, a counted `for` and an `if` round a
block, swizzles, `(a ? b : c)` in its brackets, and the functions below. A word it does not know raises. A `struct` is left out and handed in instead.
"""
from __future__ import annotations

import re

import numpy as np

_AXES = {letter: at for letters in ("xyzw", "rgba") for at, letter in enumerate(letters)}


class V:
    """A float2, float3 or float4: one array for each of its parts."""

    def __init__(self, *parts):
        self.parts = [part for one in parts for part in (one.parts if isinstance(one, V) else [np.asarray(one, dtype=float)])]

    def __getattr__(self, name):
        if not name or any(letter not in _AXES for letter in name):
            raise AttributeError(name)
        taken = [self.parts[_AXES[letter]] for letter in name]
        return taken[0] if len(taken) == 1 else V(*taken)


def each(what):
    """`what` for numbers, done part by part where a vector is among them."""
    def done(*args):
        many = [len(one.parts) for one in args if isinstance(one, V)]
        if not many:
            return what(*args)
        return V(*(what(*(one.parts[at] if isinstance(one, V) else one for one in args)) for at in range(min(many))))
    return done


for _name, _what in {"add": np.add, "sub": np.subtract, "mul": np.multiply, "truediv": np.divide}.items():
    setattr(V, f"__{_name}__", (lambda what: lambda self, other: each(what)(self, other))(_what))
    setattr(V, f"__r{_name}__", (lambda what: lambda self, other: each(what)(other, self))(_what))
V.__neg__ = lambda self: self * -1.0


def dot(a, b):
    return sum(one * two for one, two in zip(a.parts, b.parts, strict=True))


def smoothstep(low, high, at):
    share = np.clip((at - low) / (high - low), 0.0, 1.0)
    return share * share * (3.0 - 2.0 * share)


FUNCTIONS = {
    "float2": V, "float3": V, "float4": V, "dot": dot, "length": lambda a: np.sqrt(dot(a, a)), "normalize": lambda a: a / np.sqrt(dot(a, a)),
    "frac": each(lambda a: a - np.floor(a)), "floor": each(np.floor), "abs": each(np.abs), "sin": each(np.sin), "cos": each(np.cos), "exp": each(np.exp),
    "sqrt": each(np.sqrt), "atan2": np.arctan2, "pow": each(np.power), "saturate": each(lambda a: np.clip(a, 0.0, 1.0)), "smoothstep": each(smoothstep),
    "min": each(np.minimum), "max": each(np.maximum), "step": each(lambda edge, at: np.where(np.asarray(at) >= edge, 1.0, 0.0)),
    "lerp": each(lambda a, b, share: a + (b - a) * share), "both": np.logical_and,
    "float2x2": lambda a, b, c, d: ((a, b), (c, d)), "mul": lambda rows, at: V(*(one * at.x + two * at.y for one, two in rows)),
}


def _apart(line: str) -> list[str]:
    """`a = f(x, y), b = 2` at the commas that stand in no bracket."""
    parts, deep = [""], 0
    for letter in line:
        deep += (letter in "([") - (letter in ")]")
        if letter == "," and deep == 0:
            parts.append("")
        else:
            parts[-1] += letter
    return parts


def _statements(words: str) -> list[str]:
    """Each `...;`, each `for (...)` and `if (...)`, and each brace of a block."""
    found, deep = [""], 0
    for letter in re.sub(r"\[(?:unroll|branch)\]", "", words):
        deep += (letter == "(") - (letter == ")")
        found[-1] += letter
        if deep == 0 and (letter in ";{}" or (letter == ")" and re.match(r"\s*(?:for|if) \(", found[-1]))):
            found.append("")
    return [one for one in found if one.strip()]


def _python(words: str) -> str:
    """The words as Python: every value set inside an `if` is kept where the question is false."""
    words = re.sub(r"//[^\n]*", "", words)
    words = re.sub(r"\(([^()?;]+) \? ([^()?;]*(?:\([^()]*\))?) : ([^()?;]*(?:\([^()]*\))?)\)", r"kept(\1, \2, \3)", words)
    lines, deep, asks = [], 0, []
    for one in _statements(words):
        one, pad = " ".join(one.split()), "    " * deep
        if one == "{":
            continue
        if one == "}":
            deep, _ = deep - 1, asks.pop()
        elif one.startswith("for"):
            name, first, sign, last, by = re.fullmatch(r"for \(int (\w+) = (\d+); \1 ([<>]=?) (\d+); ([+-])[+-]\1\)", one).groups()
            lines.append(f"{pad}for {name} in range({first}, {int(last) + {'<': 0, '<=': 1, '>': 0, '>=': -1}[sign]}, {by}1):")
            deep, asks = deep + 1, [*asks, None]
        elif one.startswith("if"):
            name = f"asked{len(lines)}"
            question = one[4:-1]
            if "&&" in question:
                question = f"both({', '.join(question.split('&&'))})"
            lines += [f"{pad}{name} = {question}", f"{pad}if True:"]
            deep, asks = deep + 1, [*asks, name]
        elif one.startswith("return "):
            lines.append(f"{pad}returned = {one[7:-1]}")
        else:
            declared = re.match(r"(?:const )?float[234]? (?=\w+ ?=)", one)
            for part in _apart(one[declared.end() if declared else 0:-1]):
                name, by, value = re.fullmatch(r"\s*(\w+) ([+*]?)= (.*)", part).groups()
                value = f"{name} {by} ({value})" if by else value
                asked = [ask for ask in asks if ask]
                lines.append(f"{pad}{name} = {value if declared or not asked else f'kept({asked[-1]}, {value}, {name})'}")
    return "\n".join(lines)


def work_out(words: str, **given) -> dict:
    """Every name the words set, and what they return as `returned`. What they ask for is handed in by name, numbers or arrays."""
    names = {**FUNCTIONS, "kept": lambda ask, new, old: each(lambda a, b: np.where(ask, a, b))(new, old), **given}
    # The words are this repository's own.
    exec(_python(words), names)  # noqa: S102
    return names


class Granite:
    """`warlord_granite`'s own struct `Its`, which the words are worked out with: its noise and its seams, line for line."""

    @staticmethod
    def one(x, y, z, by=(127.1, 311.7, 74.7)):
        whole = np.sin(x * by[0] + y * by[1] + z * by[2]) * 43758.5453
        return whole - np.floor(whole)

    def Soft(self, at):
        x, y, z = at.parts
        i, j, k = np.floor(x), np.floor(y), np.floor(z)
        f, g, h = ((part - low) ** 2 * (3 - 2 * (part - low)) for part, low in ((x, i), (y, j), (z, k)))
        sum_ = 0.0
        for a in (0, 1):
            for b in (0, 1):
                for c in (0, 1):
                    sum_ = sum_ + self.one(i + a, j + b, k + c) * (f if a else 1 - f) * (g if b else 1 - g) * (h if c else 1 - h)
        return sum_

    def Seam(self, at):
        low = [np.floor(part) for part in at.parts]
        inside = [part - one for part, one in zip(at.parts, low, strict=True)]
        ways = []
        for cell in np.ndindex(3, 3, 3):
            c = [one - 1 for one in cell]
            of = [one + by for one, by in zip(low, c, strict=True)]
            lot = [self.one(*of, by) for by in ((127.1, 311.7, 74.7), (269.5, 183.3, 246.1), (113.5, 271.9, 124.6))]
            ways.append(np.stack([by + much - here for by, much, here in zip(c, lot, inside, strict=True)]))
        ways = np.stack(ways)
        far = (ways ** 2).sum(axis=1)
        first, second = np.argsort(far, axis=0)[:2]
        a, b = (np.take_along_axis(ways, which[None, None], axis=0)[0] for which in (first, second))
        return ((b ** 2).sum(axis=0) - (a ** 2).sum(axis=0)) / (2 * np.maximum(np.sqrt(((b - a) ** 2).sum(axis=0)), 0.001))
