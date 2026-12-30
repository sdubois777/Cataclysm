"""The banner's cloth on the floor: its shader words compile, it lies in folds with one edge up, and it sinks wholly and without a jump."""
import math
import pathlib
import re
import subprocess
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import war_lying_cloth as lying  # noqa: E402
from test_war_heavy_moves import smoothstep  # noqa: E402
from test_war_sign_moves import BEGIN, KITS, function, kind  # noqa: E402


def words():
    return BEGIN + f"""
cbuffer All {{ {' '.join(f'{kind(many)} In{what};' for what, many in lying.SKIN_ASKS.items())} }};
Texture2D InColour; SamplerState InColourSampler;
{function('Move', lying.MOVE, lying.MOVE_ASKS, {})}
{function('Skin_', lying.SKIN, lying.SKIN_ASKS, lying.SKIN_GIVES, ('Colour',))}
float4 main(float4 At : SV_Position) : SV_Target
{{
    Told_ Parameters = {{ At }};
    float3 Skin;
    float3 a = Move(Parameters, {', '.join('In' + what for what in lying.MOVE_ASKS)});
    float3 b = Skin_(Parameters, {', '.join('In' + what for what in lying.SKIN_ASKS)}, InColour, InColourSampler, Skin);
    return float4(a + b + Skin, 1);
}}
"""


def test_the_words_compile(tmp_path):
    compilers = sorted(KITS.glob("*/x64/dxc.exe"))
    if not compilers:
        pytest.skip(f"no dxc.exe under {KITS}")
    file = tmp_path / "cloth.hlsl"
    file.write_text(words(), encoding="utf-8")
    ran = subprocess.run([str(compilers[-1]), "-T", "ps_6_0", "-E", "main", "-WX", "-Fo", str(tmp_path / "out"), str(file)], capture_output=True, text=True, check=False)
    assert ran.returncode == 0, ran.stderr[:3000]


def high(a, c, gone=0.0):
    """The words themselves, reckoned here."""
    names = {"a": a, "c": c, "Gone": gone, "sin": math.sin, "smoothstep": smoothstep, "saturate": lambda x: min(max(x, 0.0), 1.0)}
    exec(re.sub(r";", "", lying.HEIGHT), names)
    return names["h"]


PLACES = [(a, c) for a in range(0, 166, 5) for c in range(-66, 67, 3)]


def test_it_lies_on_the_floor_in_folds_with_one_edge_higher():
    lies = [high(*at) for at in PLACES]
    assert min(lies) >= 0 and max(lies) < 36
    one, other = (sum(high(a, c) for a in range(0, 166, 5)) / 34 for c in (66, -66))
    assert one > other + 8, (one, other)


def test_it_sinks_the_torn_ends_first_never_rises_and_is_wholly_gone():
    steps = [n / 30 for n in range(31)]
    for at in PLACES:
        falls = [high(*at, gone) for gone in steps]
        assert all(later <= before + 1e-9 for before, later in zip(falls, falls[1:], strict=False)), at
        # THE MODEL'S OWN FOLDS, pressed flat, and the 2 cm it is held above the floor come on top.
        assert falls[-1] < -2.0 - 0.12 * 15.0, at
    under = [sum(high(a, c, 0.45) < 0 for c in range(-66, 67, 3)) for a in (160, 5)]
    assert under[0] > under[1]
    # NEVER ALL AT ONCE: at 60 pictures a second half a second is thirty of them.
    seen = [sum(high(*at, gone) > 0 for at in PLACES) / len(PLACES) for gone in steps]
    assert max(before - later for before, later in zip(seen, seen[1:], strict=False)) < 0.2, seen
