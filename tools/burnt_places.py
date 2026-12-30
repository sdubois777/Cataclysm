"""Where the burnt strip round Conflagration and Living Pyre can glow, and when: sixteen places on its middle line.

The picture (`tools/generate_effect_textures.py`) is widest at them and draws its cracks round them, the strip's one material
(`tools/generate_burnt_ring.py`) lets those cracks glow, and the effects (`tools/generate_skill_effects.py`) put flames and smoke over them. All three read
them HERE, so that no flame stands where nothing glows.
No imports but the standard library, because the editor's Python reads it too.
"""
from __future__ import annotations

import math

PLACES = 16
#: How far out every place lies, in cm, for an aura of 400 cm.
OUT_CM = 379.0
#: The next place to glow is so many further round, so that sixteen in a row are all different ones and none is beside the one before.
NEXT = 5
#: So many new glows a second, and on how many of the youngest something burns. `CataclysmBurntRing.cpp` tells the material the same.
CONFLAGRATION, LIVING_PYRE = (1.15, 4), (1.8, 6)
#: The strip's flat model, from its inner to its outer edge, soot and all.
INNER_CM, OUTER_CM = 318.0, 424.0


def shortest(rate: float, burning: int) -> float:
    """How long a glow lasts at least, in seconds, so that none dies while something still burns on it. It may last `LONGER` seconds more."""
    return 0.2 + burning / rate


LONGER = 1.0


def direction(place: int) -> float:
    """In radians, from the world's X toward its Y. Not at equal distances."""
    return 0.392699 * place + 0.096 * math.sin(2.7 * place + 1.0)


def middle_line(turned: float, along: float) -> float:
    """How far out the strip's middle lies there, in cm. It goes in and out by up to 8, and not at a place; `along` is how far the next one is."""
    return OUT_CM + (5.0 * math.sin(7.0 * turned + 2.0) + 3.0 * math.sin(17.0 * turned)) * (1.0 - math.exp(-(along / 34.0) ** 2))


# THE SAME FOR A PARTICLE. Glow number k begins (k + 1) / rate seconds after the aura. `glow` is an expression: which glow it is, counted from the aura's start, and below nought for those that burn at once.
def place_in_hlsl(glow: str) -> str:
    return f"fmod(({glow} + 1600.0) * {NEXT}.0, {PLACES}.0)"


def direction_in_hlsl(glow: str) -> str:
    place = place_in_hlsl(glow)
    return f"(0.392699 * {place} + 0.096 * sin(2.7 * {place} + 1.0))"


def at_in_hlsl(glow: str, along: str) -> str:
    """So many cm along the strip from the middle of a place."""
    turned = direction_in_hlsl(glow)
    return f"(float3(cos({turned}), sin({turned}), 0.0) * {OUT_CM} + float3(-sin({turned}), cos({turned}), 0.0) * ({along}))"
