"""Where the burnt strip round Conflagration and Living Pyre can glow: sixteen places on its middle line.

The picture (`tools/generate_effect_textures.py`) is widest at them and draws its cracks round them, and the effects
(`tools/generate_skill_effects.py`) put the glow, the flames and the smoke there. Both read them HERE, so that light never lies beside its crack.
No imports but the standard library, because the editor's Python reads it too.
"""
from __future__ import annotations

import math

PLACES = 16
#: How far out every place lies, in cm, for an aura of 400 cm.
OUT_CM = 379.0
#: The next place to glow is so many further round, so that sixteen in a row are all different ones and none is beside the one before.
NEXT = 5


def direction(place: int) -> float:
    """In radians, from the world's X toward its Y. Not at equal distances."""
    return 0.392699 * place + 0.096 * math.sin(2.7 * place + 1.0)


def middle_line(turned: float, along: float) -> float:
    """How far out the strip's middle lies there, in cm. It goes in and out by up to 8, and not at a place; `along` is how far the next one is."""
    return OUT_CM + (5.0 * math.sin(7.0 * turned + 2.0) + 3.0 * math.sin(17.0 * turned)) * (1.0 - math.exp(-(along / 34.0) ** 2))


# THE SAME FOR A PARTICLE. `glow` is an expression: which glow it is, counted from the aura's start, and below nought for those that burn at once.
def place_in_hlsl(glow: str) -> str:
    return f"fmod(({glow} + 1600.0) * {NEXT}.0, {PLACES}.0)"


def direction_in_hlsl(glow: str) -> str:
    place = place_in_hlsl(glow)
    return f"(0.392699 * {place} + 0.096 * sin(2.7 * {place} + 1.0))"


def at_in_hlsl(glow: str, along: str) -> str:
    """So many cm along the strip from the middle of a place."""
    turned = direction_in_hlsl(glow)
    return f"(float3(cos({turned}), sin({turned}), 0.0) * {OUT_CM} + float3(-sin({turned}), cos({turned}), 0.0) * ({along}))"
