"""The shader words of the stones War's Warhammer throws up: they compile, and what they do to a stone is what the game relies on.

The words are run here as Python, line by line the same arithmetic, because what matters is seen in numbers: a plate is down before it sinks, it
sinks and does not jump, and nothing of it is left in the end.
"""
import math
import pathlib
import re
import subprocess
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import war_heavy_moves as moves  # noqa: E402
from test_war_sign_moves import BEGIN, KITS, function, kind  # noqa: E402


def words():
    asks = moves.MOVE_ASKS | moves.STONE_ASKS
    return BEGIN + f"""
cbuffer All {{ {' '.join(f'{kind(many)} In{what};' for what, many in asks.items())} }};
{function('Move', moves.MOVES, moves.MOVE_ASKS, moves.MOVE_GIVES)}
{function('Stone_', moves.STONE, moves.STONE_ASKS, moves.STONE_GIVES)}
float4 main(float4 At : SV_Position) : SV_Target
{{
    Told_ Parameters = {{ At }};
    float3 Turned, Skin;
    float3 a = Move(Parameters, {', '.join('In' + what for what in moves.MOVE_ASKS)}, Turned);
    float3 b = Stone_(Parameters, {', '.join('In' + what for what in moves.STONE_ASKS)}, Skin);
    return float4(a + b + Turned + Skin, 1);
}}
"""


def test_the_words_compile(tmp_path):
    compilers = sorted(KITS.glob("*/x64/dxc.exe"))
    if not compilers:
        pytest.skip(f"no dxc.exe under {KITS}")
    file = tmp_path / "rock.hlsl"
    file.write_text(words(), encoding="utf-8")
    ran = subprocess.run([str(compilers[-1]), "-T", "ps_6_0", "-E", "main", "-WX", "-Fo", str(tmp_path / "out"), str(file)], capture_output=True, text=True, check=False)
    assert ran.returncode == 0, ran.stderr[:3000]
    assert not re.search(r"[^\x00-\x7f]", moves.MOVES + moves.STONE), "the shader compiler takes plain letters only"


def smoothstep(low, high, at):
    share = min(max((at - low) / (high - low), 0.0), 1.0)
    return share * share * (3 - 2 * share)


def first_branch() -> str:
    """The lines of a plate that drops back, as Python: its height `Off.z` and its turn `A`."""
    body = moves.MOVES[moves.MOVES.index("float Lies"):moves.MOVES.index("else if (Its.y > 0)")]
    body = re.sub(r"//.*", "", body)
    lines = []
    for line in body.replace("\n", " ").split(";"):
        line = line.strip().removeprefix("float ").strip()
        line = line.replace("Off.z", "Off_z").replace("Its.z", "0.5").replace("Its.y", "Its_y").replace("Fly.z", "Fly_z").replace("length(Fly.xy)", "Tips_")
        if not line or line.startswith(("Axis", "}")):
            continue
        if line.startswith("if"):
            line = "Off_z = Off_z - 0.0"
        # SEVERAL NUMBERS IN ONE LINE, each on its own.
        lines += [part.strip() for part in re.split(r",\s*(?=\w+ = )", line)]
    return "\n".join(lines)


def plate(t, high=45.0, whole=0.8, tips=0.7):
    names = {"t": t, "Its_y": high, "Fly_z": whole, "Tips_": tips, "pow": pow, "max": max, "saturate": lambda x: min(max(x, 0.0), 1.0), "smoothstep": smoothstep}
    exec(first_branch(), names)
    return names["Off_z"], names["A"]


def test_a_plate_rises_drops_back_flat_and_slides_under_without_a_jump():
    """The coordinator's wish of 2026-12-23: in the last 0.2 seconds they sink, not vanish."""
    whole = 0.8
    steps = [n * 0.005 for n in range(1, 160)]
    assert max(plate(t)[0] for t in steps) == pytest.approx(47.5, abs=1.0)
    down = whole - 0.2
    assert plate(down)[0] == pytest.approx(2.5, abs=0.2) and plate(down)[1] == pytest.approx(0.0, abs=1e-6)
    assert max(plate(t)[1] for t in steps) == pytest.approx(0.7, abs=0.01)
    # WHAT IS STILL SEEN OF ITS TOP, from edge to edge of a plate 90 cm wide: less with every picture at 60 a second, never more than a third of it at once.
    seen = []
    for n in range(14):
        high, turn = plate(down + n / 60)
        if down + n / 60 < whole:
            seen.append(sum(high - x * math.sin(turn) > 0 for x in range(-45, 46)) / 91)
    assert seen[0] == 1.0 and all(0 <= before - later < 0.34 for before, later in zip(seen, seen[1:], strict=False)), seen
    # AND NOTHING of the largest is left above the floor at its end.
    high, turn = plate(whole - 1e-6)
    assert high + 85 * math.sin(turn) < 0


def test_the_brightness_the_new_dungeon_light_asks_for():
    """Tops lighter than the floor, broken sides darker than the tops but no dark cubes, at the stones' middle shade."""
    broken = [float(n) for n in re.search(r"Broken = float3\(([\d., ]+)\)", moves.STONE).group(1).split(",")]
    top = [float(n) for n in re.search(r"Top = float3\(([\d., ]+)\)", moves.STONE).group(1).split(",")]
    assert min(top) * (0.5 + 0.45) > 3.0 * max(broken) * (0.25 + 0.85) * 0.8
    # A SMALL STONE'S SIDES ARE SEEN AT MORE THAN TWICE THAT COLOUR since 2026-12-30, and still under its top. The Greatsword's plates ask for five times.
    assert f"Broken * max(Sides, {moves.SIDES_AT_LEAST})" in moves.STONE and "SIDES_AT_LEAST" not in moves.STONE
    assert 2.0 <= moves.SIDES_AT_LEAST < 5.0 and min(top) * (0.5 + 0.45) > 1.3 * moves.SIDES_AT_LEAST * max(broken) * (0.25 + 0.85) * 0.8
    assert "Fire" not in moves.STONE and "Glow" not in moves.STONE
