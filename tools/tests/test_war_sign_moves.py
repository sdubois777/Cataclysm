"""The shader words of War's signs compile, checked with Microsoft's shader compiler where it is installed."""

import pathlib
import re
import subprocess
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import war_sign_moves as moves  # noqa: E402

KITS = pathlib.Path("C:/Program Files (x86)/Windows Kits/10/bin")


def kind(many):
    return "float" if many == 1 else f"float{many}"


def function(called, body, asks, gives, pictures=()):
    handed = [f"{kind(many)} {what}" for what, many in asks.items()]
    handed += [f"Texture2D {what}, SamplerState {what}Sampler" for what in pictures] + [f"out {kind(many)} {what}" for what, many in gives.items()]
    return f"float3 {called}({', '.join(['Told_ Parameters', *handed])})\n{{\n{body}\n}}\n"


BEGIN = """
#define DDX ddx
#define DDY ddy
struct Told_ { float4 SvPosition; };
struct View_ { uint StateFrameIndexMod8; };
static const View_ View = { 0 };
float InterleavedGradientNoise(float2 At, float Frame) { return frac(dot(At, float2(0.06711056, 0.00583715)) + Frame); }
"""


def words(name):
    _, move, skin, _ = moves.ALL[name]
    return BEGIN + f"""
cbuffer All {{ {' '.join(f'{kind(many)} In{what};' for what, many in (moves.MOVE_ASKS | moves.SKIN_ASKS).items())} }};
{' '.join(f'Texture2D In{what}; SamplerState In{what}Sampler;' for what in moves.SKIN_PICTURES)}
{function('Move', move, moves.MOVE_ASKS, moves.MOVE_GIVES)}
{function('Skins_', skin, moves.SKIN_ASKS, moves.SKIN_GIVES, moves.SKIN_PICTURES)}
float4 main(float4 At : SV_Position) : SV_Target
{{
    Told_ Parameters = {{ At }};
    float3 Bent, Glow, Skin; float4 Told; float Rough, Metal, Cover;
    float3 a = Move(Parameters, {', '.join('In' + what for what in moves.MOVE_ASKS)}, Bent, Told);
    float3 b = Skins_(Parameters, {', '.join('In' + what for what in moves.SKIN_ASKS)}, {', '.join(f'In{what}, In{what}Sampler' for what in moves.SKIN_PICTURES)}, Glow, Skin, Rough, Metal, Cover);
    return float4(a + b + Bent + Glow + Skin, Told.x + Rough + Metal + Cover);
}}
"""


LAYERS = {"Stripe": (moves.STRIPE, {"P": 3, "N": 3, "Now": 1} | dict.fromkeys(moves.STRIPE_NUMBERS, 1)),
          "Dents": (moves.DENTS, {"P": 3, "N": 3, "AcrossW": 3, "UpW": 3} | dict.fromkeys(moves.DENTS_NUMBERS, 1) | dict.fromkeys(moves.DENTS_WAYS, 3))}


def layer(name):
    its, asks = LAYERS[name]
    return BEGIN + f"""
cbuffer All {{ {' '.join(f'{kind(many)} In{what};' for what, many in asks.items())} }};
Texture2D InNoise; SamplerState InNoiseSampler;
{function('Layer', its, asks, moves.SKIN_GIVES, ('Noise',))}
float4 main(float4 At : SV_Position) : SV_Target
{{
    Told_ Parameters = {{ At }};
    float3 Glow, Skin; float Rough, Metal, Cover;
    float3 a = Layer(Parameters, {', '.join('In' + what for what in asks)}, InNoise, InNoiseSampler, Glow, Skin, Rough, Metal, Cover);
    return float4(a + Glow + Skin, Rough + Metal + Cover);
}}
"""


@pytest.mark.parametrize("name", [*moves.ALL, *LAYERS])
def test_the_words_compile(name, tmp_path):
    compilers = sorted(KITS.glob("*/x64/dxc.exe"))
    if not compilers:
        pytest.skip(f"no dxc.exe under {KITS}")
    file = tmp_path / f"{name}.hlsl"
    file.write_text(layer(name) if name in LAYERS else words(name), encoding="utf-8")
    ran = subprocess.run([str(compilers[-1]), "-T", "ps_6_0", "-E", "main", "-WX", "-Fo", str(tmp_path / "out"), str(file)], capture_output=True, text=True, check=False)
    assert ran.returncode == 0, ran.stderr[:3000]


@pytest.mark.parametrize("name", moves.ALL)
def test_every_sign_ends_within_its_closing_time(name):
    """A wait written into the words must not be longer than the game keeps the model."""
    assert 0.3 <= moves.CLOSING[name] <= 2.0
    assert moves.REACH >= 600
    assert not re.search(r"[^\x00-\x7f]", moves.ALL[name][1] + moves.ALL[name][2]), "the shader compiler takes plain letters only"


def test_the_models_are_the_ones_that_are_made():
    pytest.importorskip("numpy")
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
    import war_gear
    import war_signs

    assert sorted(model for models, *_ in moves.SIGNS.values() for model in models) == sorted(war_signs.MOST)
    assert sorted(model for models, *_ in moves.GEAR.values() for model in models) == sorted(war_gear.MOST)
    assert f"k / {war_gear.HEAP_PIECES};" in moves.HEAP, "the heap's words and its model count the same pieces"
