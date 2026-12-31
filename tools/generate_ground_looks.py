"""Build what the Warhammer's and the Greataxe's skills break out of the ground: pit, bowl, crack, lava, slag, burnt floor and stones. Runs inside the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_ground_looks.py

It makes the pictures (`ground_pictures.py`) in a temporary folder, imports them and builds
- `M_FX_BrokenGround`, a decal whose material follows the line of sight down into the height picture, so that flat floor looks broken
  open; and `MI_FX_Ground_Pit`, `_Bowl`, `_Crack`, `_Lava`, `_Slag` and `_Burnt`;
- `M_FX_Rock`, with which stones rise, fly, lie and sink, and the seventeen `SM_FX_Stone_<name>` that wear it. `Glows` keeps heat in their
  seams for as long as they are worn (Unbroken's plates);
- `M_FX_HotIron`, for weapons that break out of the ground and sink again as those stones do: hot as they come, then dark iron.
PIT, BOWL, CRACKS AND STONES COME FROM MODELS: `tools/models/broken_ground.py` and `broken_stones.py` write them into a folder, and
`CATACLYSM_GROUND_PICTURES` names it. Without it those the game has are kept. Everything else is built anew. It also builds a sprite material that is new in `generate_effect_materials.py`.
`CataclysmGroundLook.cpp` places them and says WHEN each opened and closes; the materials work out the rest from the time, so nothing is
told to them each frame.
"""
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402

MESHES = "/Game/Effects/Meshes"
FIRE = (1.0, 0.194618, 0.027321)
NEVER = 1.0e9
ROCK = "T_Ground_Rock"
#: What `generate_body_materials.py` draws a hot weapon's lines from.
NOISE = "T_FX_Noise"
#: The stones, and about how far each reaches at its longest, in cm (they are broken at random, so one may be a quarter shorter): six that fly, six slabs that lay in the floor, five tall ones for a ridge.
#: `CataclysmGroundLooksDemonic.cpp` names them.
STONES = {"Flying_1": 11, "Flying_2": 15, "Flying_3": 20, "Flying_4": 26, "Flying_5": 33, "Flying_6": 40,
          "Slab_1": 42, "Slab_2": 60, "Slab_3": 78, "Slab_4": 100, "Slab_5": 128, "Slab_6": 158,
          "Tall_1": 440, "Tall_2": 385, "Tall_3": 340, "Tall_4": 290, "Tall_5": 245}
#: The one set of pictures all of them wear.
STONES_N, STONES_S = "T_Stones_N", "T_Stones_S"
#: The lava of Infernal Plunge fills the same broken pit.
SAME_PICTURE = {"Lava": "Pit", "Singed": "Burnt"}
#: What `CataclysmGroundLook.cpp` sets. `Spread` is how long the break takes to reach the edge, `Steps` how finely the sight is followed.
SCALARS = {"DepthCm": 80.0, "RadiusCm": 500.0, "BornAt": 0.0, "HotAt": 0.0, "ClosesAt": NEVER, "Turn": 0.0, "Spread": 0.12, "Steps": 32.0, "Lava": 0.0,
           "Char": 0.0, "Stays": 0.14, "Cools": 1.0, "Even": 0.0, "Shines": 1.0}
#: `Char` blackens the broken stone. `Stays` is what is left of the heat for as long as the ground is open, `Cools` how fast it gets there.
#: `HotAt`: when a later blow made it hot again. `Even`: as hot at the rim as in the middle. `Shines`: how brightly the lava's shore glows.
#: Each look: its spread, its steps, and how deep the lava stands in it that rises from its bottom, as a part of its depth; 0 is none.
#: FIRE SHOWS BETWEEN BREAK THE WORLD'S SLABS FOR ALL ITS 12 SECONDS, Groundbreaker's crack keeps glowing edges and Crater glowing stone below, as
#: `docs/Skill_Looks.md` says: at the 0.14 they had until the film of 2026-12-23 all three were dark after two seconds, and at half of these a dull red.
LOOKS = {"Pit": {"Spread": 0.12, "Steps": 32.0, "Stays": 0.65}, "Bowl": {"Spread": 0.35, "Steps": 32.0, "Stays": 0.85},
         "Crack": {"Spread": 0.1, "Steps": 20.0, "Stays": 0.7}, "Crack_2": {"Spread": 0.1, "Steps": 20.0, "Stays": 0.7},
         "Crack_3": {"Spread": 0.1, "Steps": 20.0, "Stays": 0.7},
         "Lava": {"Spread": 0.12, "Steps": 24.0, "Lava": 0.42, "Stays": 0.7, "Cools": 0.5, "Shines": 0.5},
         "Slag": {"Spread": 0.2, "Steps": 14.0, "Lava": 0.35, "Stays": 0.3, "Cools": 1.0, "Even": 1.0, "Shines": 0.0},
         "Burnt": {"Spread": 0.4, "Steps": 6.0, "Char": 0.85, "Stays": 0.34, "Cools": 0.8, "Even": 1.0},
         "Tear": {"Spread": 0.2, "Steps": 28.0, "Stays": 0.6, "Cools": 0.8},
         # UNDER A WHOLE WOOD OF SPEARS THE FLOOR STAYS STONE: black over 24 m, dark spears on it were not to be seen (the film of 2026-12-24).
         "Singed": {"Spread": 0.4, "Steps": 6.0, "Char": 0.22, "Stays": 0.2, "Cools": 0.9, "Even": 1.0}}
GROUND = """
float Age = max(Now - BornAt, 0), Closing = Now - ClosesAt, Burns = max(Now - max(BornAt, HotAt), 0);
float Grow = 1.7 * saturate(Age / Spread);
Cover = 0; N = float3(0, 0, 1); Glow = 0;
float Out = length(UV - 0.5) / 0.4;
if (Out > Grow || Out > 1.56) return 0;
// EVERY SLAB HAS ITS TURN, `Order`: it gives way within a tenth of a second when the break reaches it, from the middle outward, and rises
// again when its turn comes, from the rim inward.
#define GONE(Order) (saturate((Age + 0.02 - (Order) * Spread) * 9) * saturate(1 - (Closing - 0.9 * (1 - (Order))) * 2.8))
// THE DECAL'S AXES, turned round by `Turn`, lie along the floor.
float2 Across = float2(cos(Turn), sin(Turn)), Down = float2(-Across.y, Across.x);
float Deep = DepthCm;
float2 Along = -V.xy / max(V.z, 0.25) * Deep / (2.5 * RadiusCm);
float2 Shift = float2(dot(Along, Across), dot(Along, Down));
// LAVA RISES FROM THE BOTTOM and stands level: the sight goes no deeper than it. When the ground closes it sinks away.
float Level = Lava > 0 ? lerp(1.0, Lava, smoothstep(0.02, 0.55, Age)) : 2;
// THE LINE OF SIGHT IS FOLLOWED DOWN into the height picture until it meets it.
float Before = 0, After = 1;
[loop] for (int i = 1; i <= int(Steps); ++i)
{
    float At = i / Steps;
    float4 Here = A.SampleLevel(ASampler, UV + Shift * At, 0);
    if (min(Here.r * GONE(Here.b), Level) <= At) { After = At; break; }
    Before = At;
}
[loop] for (int k = 0; k < 5; ++k)
{
    float Mid = 0.5 * (Before + After);
    float4 Here = A.SampleLevel(ASampler, UV + Shift * Mid, 0);
    if (min(Here.r * GONE(Here.b), Level) <= Mid) After = Mid; else Before = Mid;
}
float2 Q = UV + Shift * After;
float4 a = A.SampleLevel(ASampler, Q, 0), b = B.SampleLevel(BSampler, Q, 0);
float Still = GONE(a.b), Low = a.r, High = a.r * Still, Top = b.a;
float Front = 1 - smoothstep(Grow - 0.18, Grow, Out);
// THE STONE'S OWN SURFACE, 90 cm across and once more 40: broken faces are rough, and no two are lit alike.
float2 W = Q * RadiusCm / 150;
float2 Fine = W * 4.2, Finer = W * 9.4 + 0.37;
float4 q = Crust.SampleLevel(CrustSampler, Fine, 1), q2 = Crust.SampleLevel(CrustSampler, Finer, 1);
const float Aside = 0.006;
float2 Rough = float2(Crust.SampleLevel(CrustSampler, Fine + float2(Aside, 0), 1).r - q.r, Crust.SampleLevel(CrustSampler, Fine + float2(0, Aside), 1).r - q.r) * 4.5
    + float2(Crust.SampleLevel(CrustSampler, Finer + float2(Aside, 0), 1).r - q2.r, Crust.SampleLevel(CrustSampler, Finer + float2(0, Aside), 1).r - q2.r) * 3;
// THE HEAT LIES DEEP: none in the upper half of a wall. That it is strongest where the blow came down is in the pictures.
// IN A SHALLOW CRACK DEEPER STILL: seen from above its walls are most of its width, and they made it a red smear (the film of 2026-12-24).
float From = lerp(0.45, 0.2, saturate((DepthCm - 16) / 34));
float Lot = Noise.SampleLevel(NoiseSampler, Q * 3.1 + Turn, 0).r;
float Heat = saturate(pow(a.g, 1.2) * 1.2) * lerp(smoothstep(From, From + 0.35, Low), 1, Even);
// A CRUST GROWS OVER IT within half a second; what stays open are thin uneven veins.
float Veins = smoothstep(0.10, 0.65, q.g) * (0.45 + 0.8 * Lot) + 0.6 * smoothstep(0.25, 0.85, q2.g) * smoothstep(0.4, 0.7, Lot) + 0.10 * (1.1 - q.b);
float Bare = lerp(1, saturate(Veins), smoothstep(0.08, 0.45, Burns));
// IT COOLS: about a half after 0.4 seconds, a third after one, a twentieth after three; from its edges inward, and each place at its own speed.
float s = max(Burns - 0.1, 0) * (0.7 + 0.7 * Lot) * (1.5 - 0.6 * Heat) * Cools;
float Alive = 1 - smoothstep(0.0, 0.7, Closing);
float Left = max(exp(-0.35 * s) / (1 + 2 * s), Stays * (1 - 0.8 * smoothstep(0.15, 0.7, Out) * (1 - Even))) * (0.9 + 0.1 * sin(Now * (2.0 + 2.5 * Lot) + Lot * 40)) * Alive;
float T = Heat * Bare * Left;
// WHAT THE MELT LIGHTS AND CHARS, 40 cm round it: the picture of the heat once more, small and soft.
float Wide, High_;
A.GetDimensions(Wide, High_);
float Soft = 4.6 + log2(Wide / 1024);
float Around = saturate((A.SampleLevel(ASampler, Q, Soft).g + A.SampleLevel(ASampler, Q, Soft + 1).g) * 1.6) * (Even > 0 ? 0.6 : 1);
float Soot = 0.72 * smoothstep(0.03, 0.45, Around) * smoothstep(0.0, 0.2, Age) * (1 - smoothstep(1.5, 3.3, Closing));
// WHERE THE OLD FLOOR'S TOP STILL LIES, THE FLOOR ITSELF IS SEEN, only shaded: with a grey of ours over it a slab looked like a sheet of glass.
float Own = a.a * lerp(0.38, 0.9, smoothstep(0.04, 0.35, High)) * (1 - Top) * saturate(Still * 3);
float Dim = lerp(1, (0.14 + 0.86 * b.b) * (1 - lerp(0.85, 0.4, Top) * smoothstep(0.12, 0.92, High)) * (1 - 0.28 * a.a * (1 - Top)), Still);
Dim = lerp(1, Dim, saturate(a.a * 1.5));
// A SLAB THAT LEANS AWAY FROM THE LIGHT IS DARKER: what is drawn into a floor bends its light only as far as it covers it.
float2 Leans = (b.rg - 0.5) * 16 * Deep / RadiusCm * Still;
Dim *= lerp(1, clamp(dot(normalize(float3(Leans.x * Across + Leans.y * Down, 1)), float3(-0.5, 0.45, 0.74)) / 0.74, 0.45, 1), Top * a.a);
// THE FLOOR'S OWN COLOUR SHOWS THROUGH, darker; the broken stone is a plain dark grey, hardly warmer.
float Light = (0.6 + 0.6 * Lot) * (0.35 + 0.95 * q.b * (0.55 + 0.45 * q2.b));
float3 Stone = float3(0.088, 0.083, 0.078) * Light * (1 - Char) * (1 - 0.8 * Soot);
Cover = 1 - (1 - Own) * (1 - Soot) * Dim;
float3 Base = (Stone * Own * Dim + float3(0.006, 0.005, 0.005) * (1 - Own) * Soot) / max(Cover, 0.001);
float2 Slope = (b.rg - 0.5) * 16 * Deep / RadiusCm * Still + Rough * Own * smoothstep(0.02, 0.14, High);
N = normalize(float3(Slope.x * Across + Slope.y * Down, 1));
float Warm = Around * pow(Left, 1.2) * (0.25 + Light) * (0.45 + 1.3 * (1 - N.z));
if (Lava > 0)
{
    // THE POOL: a dark crust of broken plates, the rocks' own picture, that drifts slowly, with the melt between them, hottest where the
    // heat wanders and along the shore.
    float Bend = Noise.SampleLevel(NoiseSampler, W * 0.6 + float2(Now * 0.021, 0), 0).r;
    float n = Noise.SampleLevel(NoiseSampler, W * 0.45 + float2(0, 0.37 - Now * 0.03) + Bend * 0.3, 0).r;
    float2 Drift = float2(Now * 0.012, Now * -0.008);
    float4 c = Crust.SampleLevel(CrustSampler, W * 0.62 + Drift + (float2(Bend, n) - 0.6) * 0.3, 0);
    float4 c2 = Crust.SampleLevel(CrustSampler, W * 1.7 + Drift * 1.6 + (float2(n, Bend) - 0.6) * 0.2, 0);
    float Shore = Low + (c2.r - 0.5) * 0.1;
    float Pool = smoothstep(Level - 0.012, Level + 0.008, Shore) * a.a;
    float Hot = smoothstep(0.36, 0.78, n), Rim = 1 - smoothstep(0.0, 0.07, Shore - Level);
    float Melt = 0.003 + smoothstep(0.12, 0.75, c.g) * (0.3 + 1.1 * Hot) + smoothstep(0.3, 0.9, c2.g) * 0.5 * Hot * Hot + Shines * Rim * Rim
        + 0.25 * smoothstep(0.6, 0.88, Hot * (1.1 - c.b));
    // SLAG HAS ITS DARK CRUST FROM THE FIRST PICTURE and begins orange-red: all yellow it was one flat shape.
    float First = lerp(saturate(0.35 + c.b * c2.b), 0.07 + 0.62 * smoothstep(0.08, 0.55, 0.7 * c.g + 0.5 * c2.g + 0.3 * Hot), Even);
    Melt = lerp(First, Melt, smoothstep(0.1, 0.5, Age));
    T = lerp(T * Shines, saturate(Melt) * Left, Pool);
    Base = lerp(Base, float3(0.016, 0.013, 0.012) * (0.15 + 1.2 * c.b * (0.5 + 0.5 * c2.b)), Pool * Still);
    Cover = max(Cover, Pool * Still);
    Warm *= 1 - Pool;
    N = normalize(lerp(N, float3((c.r - 0.5) * 0.6, (c2.r - 0.5) * 0.5, 1), Pool));
}
// BY HEAT: black, dark brown, orange, and pale yellow only in the hottest. NEVER WEAKER BY COVER: over bare floor it turned pink. NOT THE COLOUR
// TIMES ITSELF, which of an orange is a flat red (2026-12-24).
T = saturate(T);
Glow = Fire * 0.65 * smoothstep(0.01, 0.30, T) * (0.3 + T) + Fire * float3(3.0, 2.6, 2.0) * pow(smoothstep(0.22, 0.85, T), 1.5)
    + lerp(Fire, 1, 0.25) * 4 * smoothstep(0.86, 1.0, T) + Fire * float3(0.26, 0.22, 0.2) * Warm;
Cover = max(Cover, smoothstep(0.0, 0.12, T)) * Front;
return Base;
"""
#: ONE FOR ALL ROCKS. `Its.x`: how late it comes, in seconds. `Its.y`: how far it rises, in cm, or 0 for one that is thrown, and then
#: `Fly` is the speed it leaves with; it bounces once and lies where its instance stands. `Its.z`, 0 to 1, is its own lot. A sunk one is gone below the floor.
MOVES = """
float t = max(Now - BornAt - Its.x, 0), Closing = Now - ClosesAt - (Its.y > 0 ? Its.x * 3 : Its.z * 0.6);
// ONE AFTER ANOTHER.
float Sinks = smoothstep(0.0, 0.55, Closing);
float3 Off = 0;
if (Its.y > 0)
{
    // UP IN A SEVENTH OF A SECOND, a little too far, and back.
    float r = saturate(t / 0.2) - 1;
    float Up = 1 + 2.2 * r * r * r + 1.2 * r * r;
    Off.z = -(Its.y + 40) * (1 - Up);
    Off.z -= (Its.y + 40) * Sinks;
}
else
{
    float Lands = max(Fly.z / 490, 0.05), f = min(t, Lands), Hop = Lands * 0.28, h = clamp(t - Lands, 0, Hop);
    Off = float3(Fly.xy * (f - Lands + 0.35 * (h - Hop)), Fly.z * f - 490 * f * f + 490 * h * (Hop - h));
    // IT TUMBLES until it lies.
    float a = (Lands - f) * 11 + (Hop - h) * 6, c = cos(a), s = sin(a);
    float3 Axis = normalize(float3(-Fly.y, Fly.x, 1));
    Off += P * c + cross(Axis, P) * s + Axis * dot(Axis, P) * (1 - c) - P;
    Off.z -= 60 * Sinks + (t <= 0 ? 300 : 0);
}
return Off;
"""
#: `S` is the stones' picture: R its own shade, G where the old floor's top is still on it, B how open to the light, A thin seams.
IRON = """
float Age = max(Now - BornAt - Its.x, 0), Cold = 1 - smoothstep(0.0, 0.5, Now - ClosesAt);
float Rough = Noise.Sample(NoiseSampler, P.xz / 24 + Its.z).r * 0.6 + Noise.Sample(NoiseSampler, P.yz / 13 + Its.z).r * 0.4;
float Lines = max(smoothstep(0.86, 0.99, 1 - abs(2 * Noise.Sample(NoiseSampler, P.xz / 15 + Its.z).r - 1)),
                  smoothstep(0.88, 0.99, 1 - abs(2 * Noise.Sample(NoiseSampler, P.yz / 11 - Its.z).r - 1)));
// HOT ALL ALONG AS IT BREAKS OUT. THEN IT BURNS ON for as long as it stands: its head hot, the shaft below it with glowing cracks.
float Comes = exp(-3.2 * Age) * Cold, Far = length(P - Head), AtTheHead = smoothstep(75.0, 20.0, Far);
float Embers = (AtTheHead * 0.75 + 0.22 * smoothstep(190.0, 60.0, Far)) * (0.85 + 0.15 * sin(Now * 1.7 + Its.z * 40)) * Cold;
Glow = Fire * Lines * (2.8 * Comes + Embers * 2.2) + Fire * (0.25 * Comes + 0.5 * AtTheHead * Cold) * Rough + float3(1.0, 0.7, 0.35) * 1.6 * Lines * Comes * Comes;
return float3(0.085, 0.080, 0.077) * (0.45 + 1.1 * Rough);
"""
STONE = """
float Age = max(Now - BornAt - Its.x, 0);
// ITS SEAMS STILL GLOW, thin and dull: at the foot of one that rose, dark brown after a second; on one that was thrown, on one in three, cold after
// half a second. Nothing else of it glows.
float Heat = Its.y > 0 ? lerp(1.0, 0.22, smoothstep(0.15, 1.2, Age)) * (1 - 0.6 * smoothstep(1.2, 3.0, Age))
    : (Its.z > 0.66 ? 0.62 * (1 - smoothstep(0.1, 0.5, Age)) : 0);
Heat = max(Heat, Glows);
float Hot = saturate(S.a * 1.6) * Heat * (1 - smoothstep(0.0, 0.5, Now - ClosesAt));
Glow = Fire * 0.65 * smoothstep(0.01, 0.30, Hot) * (0.3 + Hot) + Fire * float3(3.0, 2.6, 2.0) * pow(smoothstep(0.22, 0.85, Hot), 1.5);
// BROKEN STONE IS DARKER THAN THE FLOOR'S OLD TOP, and grey as it is.
float3 Broken = float3(0.072, 0.068, 0.064) * (0.25 + 1.9 * S.r), Top = float3(0.105, 0.102, 0.098) * (0.45 + S.r);
return lerp(Broken, Top, 0.9 * S.g) * (0.35 + 0.65 * S.b);
"""


def replace(path: str) -> None:
    if unreal.EditorAssetLibrary.does_asset_exist(path) and not unreal.EditorAssetLibrary.delete_asset(path):
        fx.stop(f"could not remove {path}")


def models() -> pathlib.Path | None:
    """The folder with what was made from models, or None when nothing new of it is to be brought in."""
    named = os.environ.get("CATACLYSM_GROUND_PICTURES")
    return pathlib.Path(named) if named else None


def pictures() -> dict[str, unreal.Texture2D]:
    folder = pathlib.Path(tempfile.mkdtemp(prefix="ground_"))
    # BY THE PYTHON OF THIS MACHINE: the editor's own has neither numpy nor Pillow.
    from_models = [str(models())] if models() else []
    made = subprocess.run(["python", str(pathlib.Path(__file__).with_name("ground_pictures.py")), str(folder), *from_models],
                          capture_output=True, text=True, check=False)
    if made.returncode:
        fx.stop(f"the pictures were not made: {made.stderr[-600:]}")
    names = [f"T_Ground_{look}_{letter}" for look in LOOKS if look not in SAME_PICTURE for letter in "AB"] + [ROCK]
    if models():
        for name in (STONES_N, STONES_S):
            shutil.copyfile(models() / f"{name[2:].lower()[:-1]}{name[-1]}.png", folder / f"{name}.png")
    names += [STONES_N, STONES_S]
    tasks = []
    for name in names:
        if not (folder / f"{name}.png").is_file():
            continue
        replace(f"{fx.TEXTURES}/{name}")
        task = unreal.AssetImportTask()
        for key, value in {"filename": str(folder / f"{name}.png"), "destination_path": fx.TEXTURES, "destination_name": name,
                           "automated": True, "save": False, "replace_existing": True}.items():
            task.set_editor_property(key, value)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    found = {}
    for name in names:
        made = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{name}") or fx.stop(
            f"{name} is not there: name the folder of the models' pictures in CATACLYSM_GROUND_PICTURES")
        kinds, edge = unreal.TextureCompressionSettings, unreal.TextureAddress.TA_WRAP if name == ROCK else unreal.TextureAddress.TA_CLAMP
        for key, value in {"srgb": False, "compression_settings": kinds.TC_NORMALMAP if name == STONES_N else kinds.TC_BC7,
                           "address_x": edge, "address_y": edge}.items():
            fx.set_and_check(made, key, value)
        fx.save(made)
        found[name] = made
    return found


def code(g, words: str, asked: dict, returns, extra: tuple = ()):
    """A node of our own shader words, its inputs wired."""
    made = g.node(unreal.MaterialExpressionCustom)
    inputs, outputs = [], []
    for name in asked:
        one = unreal.CustomInput()
        one.set_editor_property("input_name", name)
        inputs.append(one)
    for name, kind in extra:
        one = unreal.CustomOutput()
        one.set_editor_property("output_name", name)
        one.set_editor_property("output_type", kind)
        outputs.append(one)
    for key, value in {"inputs": inputs, "additional_outputs": outputs, "output_type": returns, "code": words}.items():
        made.set_editor_property(key, value)
    for name, source in asked.items():
        g.wire(source, made, name)
    return made


def fire(g):
    colour = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Fire", default_value=unreal.LinearColor(*FIRE, 1.0))
    only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
    g.wire(colour, only, "")
    return only


ONE, THREE = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3


def ground(found) -> None:
    for look in LOOKS:
        replace(f"{fx.MATERIALS}/MI_FX_Ground_{look}")
    replace(f"{fx.MATERIALS}/M_FX_BrokenGround")
    made = fx.create("M_FX_BrokenGround", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    # TRANSLUCENT FIRST, A DECAL SECOND, as `generate_burning_floor.soot` does: a decal that is still opaque does not compile, and for that
    # moment the material is counted as a fault of the run that makes it (seen of `M_War_TornGround`, 2026-12-30).
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    fx.set_and_check(made, "material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    fx.set_and_check(made, "tangent_space_normal", False)
    g = fx.Graph(made)
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "V": g.node(unreal.MaterialExpressionCameraVectorWS),
             "Now": g.node(unreal.MaterialExpressionTime), "Fire": fire(g)}
    for letter in "AB":
        asked[letter] = g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=letter,
                               texture=found[f"T_Ground_Pit_{letter}"], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    noise = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/T_FX_Noise") or fx.stop("T_FX_Noise is not there")
    asked["Noise"] = g.node(unreal.MaterialExpressionTextureObject, texture=noise,
                            sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    asked["Crust"] = g.node(unreal.MaterialExpressionTextureObject, texture=found[ROCK],
                            sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    for name, value in SCALARS.items():
        asked[name] = g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)
    its = code(g, GROUND, asked, THREE, (("Cover", ONE), ("N", THREE), ("Glow", THREE)))
    g.out((its, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((its, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    g.out((its, "N"), unreal.MaterialProperty.MP_NORMAL)
    g.out((its, "Glow"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.number(0.92), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.2), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    for look, values in LOOKS.items():
        one = fx.create(f"MI_FX_Ground_{look}", fx.MATERIALS, unreal.MaterialInstanceConstant,
                        unreal.MaterialInstanceConstantFactoryNew())
        fx.LIBRARY.set_material_instance_parent(one, made)
        for letter in "AB":
            fx.LIBRARY.set_material_instance_texture_parameter_value(one, letter, found[f"T_Ground_{SAME_PICTURE.get(look, look)}_{letter}"])
        for name, value in values.items():
            fx.LIBRARY.set_material_instance_scalar_parameter_value(one, name, value)
            if abs(fx.LIBRARY.get_material_instance_scalar_parameter_value(one, name) - value) > 1e-4:
                fx.stop(f"MI_FX_Ground_{look}: {name} did not take {value}")
        fx.save(one)


def that_rises(name: str):
    """A new material that `MOVES` moves, its graph, what was told about each instance, and where a point lies from its middle."""
    replace(f"{fx.MATERIALS}/{name}")
    made = fx.create(name, fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    g = fx.Graph(made)
    now = g.node(unreal.MaterialExpressionTime)
    times = {name: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=SCALARS[name])
             for name in ("BornAt", "ClosesAt")}
    first = g.node(unreal.MaterialExpressionPerInstanceCustomData3Vector, data_index=0,
                   const_default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
    fly = g.node(unreal.MaterialExpressionPerInstanceCustomData3Vector, data_index=3,
                 const_default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
    # WHERE THE POINT LIES FROM THE ROCK'S MIDDLE, in the world's directions.
    here = g.node(unreal.MaterialExpressionWorldPosition,
                  world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE_NO_OFFSETS)
    middle = g.node(unreal.MaterialExpressionTransformPosition,
                    transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE,
                    transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_TRANSLATED_WORLD)
    g.wire(g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.0, 0.0, 0.0, 0.0)), middle, "")
    beside = g.minus(here, middle)
    moves = code(g, MOVES, {"Now": now, "Its": first, "Fly": fly, "P": beside, **times}, THREE)
    g.out(moves, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    return made, g, now, times, first, fly, beside


def from_the_corners(g, value):
    told = g.node(unreal.MaterialExpressionVertexInterpolator)
    g.wire(value, told, "")
    return told


def iron_material(noise) -> None:
    made, g, now, times, first, fly, beside = that_rises("M_FX_HotIron")
    look = code(g, IRON, {"P": from_the_corners(g, beside), "Head": from_the_corners(g, fly), "Its": from_the_corners(g, first), "Now": now,
                          "Noise": g.node(unreal.MaterialExpressionTextureObject, texture=noise,
                                          sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS),
                          "Fire": fire(g), **times}, THREE, (("Glow", THREE),))
    g.out((look, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((look, "Glow"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.number(0.52), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.35), unreal.MaterialProperty.MP_METALLIC)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def stone_material(bends, surface):
    made, g, now, times, first, _, _ = that_rises("M_FX_Rock")
    told = from_the_corners(g, first)
    glows = g.node(unreal.MaterialExpressionScalarParameter, parameter_name="Glows", default_value=0.0)
    normal = g.node(unreal.MaterialExpressionTextureSample, texture=bends, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    skin = g.node(unreal.MaterialExpressionTextureSample, texture=surface,
                  sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    look = code(g, STONE, {"S": (skin, "RGBA"), "Now": now, "Its": told, "Fire": fire(g), "Glows": glows, **times}, THREE, (("Glow", THREE),))
    g.out((normal, "RGB"), unreal.MaterialProperty.MP_NORMAL)
    g.out((look, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((look, "Glow"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.number(0.88), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.25), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def stone(name: str, long: int, look) -> None:
    """One of the broken stones, in its true size. Brought in anew when the models' folder is named, and always given its material."""
    path = f"{MESHES}/SM_FX_Stone_{name}"
    if models():
        replace(path)
        ui = unreal.FbxImportUI()
        ui.import_as_skeletal = ui.import_materials = ui.import_textures = ui.import_animations = False
        ui.import_mesh, ui.automated_import_should_detect_type = True, False
        ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        for key, value in {"combine_meshes": True, "auto_generate_collision": False, "generate_lightmap_u_vs": False,
                           "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS}.items():
            ui.static_mesh_import_data.set_editor_property(key, value)
        task = unreal.AssetImportTask()
        for key, value in {"filename": str(models() / f"{name.lower()}.fbx"), "destination_path": MESHES,
                           "destination_name": f"SM_FX_Stone_{name}", "automated": True, "save": False, "replace_existing": True,
                           "options": ui, "factory": unreal.FbxFactory()}.items():
            task.set_editor_property(key, value)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    made = unreal.EditorAssetLibrary.load_asset(path) or fx.stop(f"{path} is not there: CATACLYSM_GROUND_PICTURES names the models' folder")
    made.set_material(0, look)
    box = made.get_bounding_box()
    size = [getattr(box.max, one) - getattr(box.min, one) for one in "xyz"]
    unreal.log(f"STONE| {name}: {made.get_num_triangles(0)} triangles, {size[0]:.0f} x {size[1]:.0f} x {size[2]:.0f} cm, from {box.min.z:.0f}")
    # A TALL ONE STANDS UP and 40 cm of it are below the floor; a slab lies, with the floor's old top at nought.
    lies_wrong = {"T": size[2] < max(size[:2]) or not -48 < box.min.z < -32, "S": size[2] > min(size[:2]) or abs(box.max.z) > 8, "F": False}
    # WIDE, for it is to find a wrong unit and not a small stone: the third is 16 cm long and not 20.
    if not 0.7 * long < max(size) < 1.3 * long or lies_wrong[name[0]]:
        fx.stop(f"{name} is {size} and lies from {box.min} to {box.max}")
    fx.save(made)


def missing_sprites() -> None:
    """The sprite materials that `generate_effect_materials.py` names and that are not there yet: a new one, without the rest again."""
    fx.INSTANCES = {name: spec for name, spec in fx.INSTANCES.items()
                    if not unreal.EditorAssetLibrary.does_asset_exist(f"{fx.MATERIALS}/{name}")}
    if fx.INSTANCES:
        shapes = {shape for spec in fx.INSTANCES.values() for shape in spec[:2]}
        fx.instances(unreal.EditorAssetLibrary.load_asset(f"{fx.MATERIALS}/M_FX_Sprite"),
                     {name: unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{name}") for name in shapes})


def build() -> None:
    missing_sprites()
    found = pictures()
    ground(found)
    iron_material(unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{NOISE}") or fx.stop(f"{NOISE} is not there"))
    look = stone_material(found[STONES_N], found[STONES_S])
    for name, long in STONES.items():
        stone(name, long, look)
    unreal.log("Built the ground looks and the stones.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the ground looks raised {type(error).__name__}: {error}")
        sys.exit(1)
