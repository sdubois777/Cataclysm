"""Build what the Warhammer's and the Greataxe's skills break out of the ground: pit, bowl, crack, lava, slag, burnt floor and rocks. Runs inside the editor:

    python tools/run_editor_python.py tools/generate_ground_looks.py

It makes the pictures (`ground_pictures.py`) in a temporary folder, imports them and builds
- `M_FX_BrokenGround`, a decal whose material follows the line of sight down into the height picture, so that flat floor looks broken
  open; and `MI_FX_Ground_Pit`, `_Bowl`, `_Crack`, `_Lava`, `_Slag` and `_Burnt`;
- `SM_FX_Rock_1` to `_4`, broken rocks one metre high, and `M_FX_Rock`, with which they rise, fly, lie and sink.
It replaces what it built before, and builds a sprite material that is new in `generate_effect_materials.py`.
`CataclysmGroundLook.cpp` places them and says WHEN each opened and closes; the materials work out the rest from the time, so nothing is
told to them each frame.
"""
import pathlib
import subprocess
import sys
import tempfile

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import ground_rocks  # noqa: E402

MESHES = "/Game/Effects/Meshes"
FIRE = (1.0, 0.194618, 0.027321)
NEVER = 1.0e9
ROCK = "T_Ground_Rock"
#: The lava of Infernal Plunge fills the same broken pit.
SAME_PICTURE = {"Lava": "Pit"}
#: What `CataclysmGroundLook.cpp` sets. `Spread` is how long the break takes to reach the edge, `Steps` how finely the sight is followed.
SCALARS = {"DepthCm": 80.0, "RadiusCm": 500.0, "BornAt": 0.0, "ClosesAt": NEVER, "Turn": 0.0, "Spread": 0.12, "Steps": 32.0, "Lava": 0.0,
           "Char": 0.0}
#: `Char` blackens the broken stone.
#: Each look: its spread, its steps, and how deep the lava stands in it that rises from its bottom, as a part of its depth; 0 is none.
LOOKS = {"Pit": {"Spread": 0.12, "Steps": 32.0}, "Bowl": {"Spread": 0.35, "Steps": 32.0}, "Crack": {"Spread": 0.1, "Steps": 20.0},
         "Lava": {"Spread": 0.12, "Steps": 24.0, "Lava": 0.42}, "Slag": {"Spread": 0.2, "Steps": 14.0, "Lava": 0.35},
         "Burnt": {"Spread": 0.4, "Steps": 6.0, "Char": 0.85}}
GROUND = """
float Age = max(Now - BornAt, 0), Closing = Now - ClosesAt;
float Closed = smoothstep(0.25, 1.05, Closing);
float Grow = 1.7 * saturate(Age / Spread);
Cover = 0; N = float3(0, 0, 1); Glow = 0;
float Out = length(UV - 0.5) / 0.4;
if (Out > Grow || Out > 1.56) return 0;
// THE DECAL'S AXES, turned round by `Turn`, lie along the floor.
float2 Across = float2(cos(Turn), sin(Turn)), Down = float2(-Across.y, Across.x);
float Deep = DepthCm * max(0.02, smoothstep(-0.05, 0.16, Age) * (1 - Closed));
float2 Along = -V.xy / max(V.z, 0.25) * Deep / (2.5 * RadiusCm);
float2 Shift = float2(dot(Along, Across), dot(Along, Down));
// LAVA RISES FROM THE BOTTOM and stands level: the sight goes no deeper than it. When the ground closes it sinks away.
float Level = Lava > 0 ? lerp(1.0, Lava, smoothstep(0.02, 0.55, Age)) : 2;
// THE LINE OF SIGHT IS FOLLOWED DOWN into the height picture until it meets it.
float Before = 0, After = 1;
[loop] for (int i = 1; i <= int(Steps); ++i)
{
    float At = i / Steps;
    if (min(A.SampleLevel(ASampler, UV + Shift * At, 0).r, Level) <= At) { After = At; break; }
    Before = At;
}
[loop] for (int k = 0; k < 5; ++k)
{
    float Mid = 0.5 * (Before + After);
    if (min(A.SampleLevel(ASampler, UV + Shift * Mid, 0).r, Level) <= Mid) After = Mid; else Before = Mid;
}
float2 Q = UV + Shift * After;
float4 a = A.SampleLevel(ASampler, Q, 0), b = B.SampleLevel(BSampler, Q, 0);
float There = a.a * (1 - smoothstep(Grow - 0.18, Grow, Out)) * (1 - smoothstep(0.8, 1.4, Closing));
// WHITE HOT AS IT BREAKS, then an ember's glow that is never quite still; it goes out before the stone rises.
float Hot = (1 + 3 * exp(-5 * Age)) * (1 - smoothstep(0.0, 0.5, Closing)) * (0.88 + 0.12 * sin(Now * 2.6 + Q.x * 23 + Q.y * 17));
float Own = smoothstep(0.05, 0.6, a.r);
float Dim = (0.12 + 0.88 * b.b) * (1 - 0.85 * smoothstep(0.1, 0.95, a.r));
float3 Stone = float3(0.105, 0.085, 0.075) * (0.45 + 1.3 * a.b) * (1 - Char);
Cover = 1 - (1 - Own) * Dim;
float3 Base = Stone * Own * Dim / max(Cover, 0.001);
Cover *= There;
float2 Slope = (b.rg - 0.5) * 16 * Deep / RadiusCm;
N = normalize(float3(Slope.x * Across + Slope.y * Down, 1));
Glow = pow(a.g, 1.6) * Hot * There * Fire * float3(2.6, 1.85, 1.1);
if (Lava > 0)
{
    // THE POOL: a dark crust of broken plates, the rocks' own picture, that drifts slowly, with the melt between them, hottest where the
    // heat wanders and along the shore.
    float2 W = Q * RadiusCm / 150;
    float Bend = Noise.SampleLevel(NoiseSampler, W * 0.6 + float2(Now * 0.021, 0), 0).r;
    float n = Noise.SampleLevel(NoiseSampler, W * 0.45 + float2(0, 0.37 - Now * 0.03) + Bend * 0.3, 0).r;
    float2 Drift = float2(Now * 0.012, Now * -0.008);
    float4 q = Crust.SampleLevel(CrustSampler, W * 0.62 + Drift + (float2(Bend, n) - 0.6) * 0.3, 0);
    float4 q2 = Crust.SampleLevel(CrustSampler, W * 1.7 + Drift * 1.6 + (float2(n, Bend) - 0.6) * 0.2, 0);
    float Shore = a.r + (q2.r - 0.5) * 0.1;
    float Pool = smoothstep(Level - 0.012, Level + 0.008, Shore) * There;
    float Heat = smoothstep(0.36, 0.78, n), Rim = 1 - smoothstep(0.0, 0.07, Shore - Level);
    float Melt = 0.003 + smoothstep(0.12, 0.75, q.g) * (0.3 + 1.1 * Heat) + smoothstep(0.3, 0.9, q2.g) * 0.5 * Heat * Heat + 0.5 * Rim * Rim
        + 0.25 * smoothstep(0.6, 0.88, Heat * (1.1 - q.b)) + 2.0 * exp(-3 * Age) * q.b * q2.b;
    float Alive = 1 - smoothstep(0.0, 0.7, Closing);
    Glow = lerp(Glow, Melt * Alive * Fire * float3(2.9, 1.9, 1.0), Pool);
    Base = lerp(Base, float3(0.016, 0.013, 0.012) * (0.15 + 1.2 * q.b * (0.5 + 0.5 * q2.b)), Pool);
    Cover = max(Cover, Pool);
    N = normalize(lerp(N, float3((q.r - 0.5) * 0.6, (q2.r - 0.5) * 0.5, 1), Pool));
}
return Base;
"""
#: ONE FOR ALL ROCKS. `Its.x`: how late it comes, in seconds. `Its.y`: how far it rises, in cm, or 0 for one that is thrown, and then
#: `Fly` is the speed it leaves with; it lands where its instance stands. A sunk one is gone below the floor.
MOVES = """
float t = max(Now - BornAt - Its.x, 0), Closing = Now - ClosesAt - Its.x * 0.5;
float Sinks = smoothstep(0.0, 0.9, Closing);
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
    float Lands = max(Fly.z / 490, 0.05), f = min(t, Lands);
    Off = float3(Fly.xy * (f - Lands), Fly.z * f - 490 * f * f);
    // IT TUMBLES until it lies.
    float a = (Lands - f) * 9, c = cos(a), s = sin(a);
    float3 Axis = normalize(float3(-Fly.y, Fly.x, 1));
    Off += P * c + cross(Axis, P) * s + Axis * dot(Axis, P) * (1 - c) - P;
    Off.z -= 60 * Sinks + (t <= 0 ? 300 : 0);
}
return Off;
"""
#: THE SURFACE OF THE PICTURE `T_Ground_Rock`, coarse and once more fine, laid on from the side a face looks to and in its own size: laid
#: round the rock it was drawn out on tall ones and ran together in a star on their tops (seen 2026-12-23). Its height bends the light as
#: if the face were as broken as the picture, worked out from the height's own slope on the screen, so the rock needs no more faces for it.
STONE = """
float3 M = abs(N), Px = DDX(P), Py = DDY(P);
int Side = M.x > M.y && M.x > M.z ? 0 : (M.y > M.z ? 1 : 2);
float2 U = Side == 0 ? P.yz : (Side == 1 ? P.xz : P.xy);
float2 Ux = Side == 0 ? Px.yz : (Side == 1 ? Px.xz : Px.xy), Uy = Side == 0 ? Py.yz : (Side == 1 ? Py.xz : Py.xy);
const float Coarse = 1 / 170.0, Fine = 1 / 53.0;
const float2 Moved = float2(0.3, 0.2);
float4 c = T.SampleGrad(TSampler, U * Coarse, Ux * Coarse, Uy * Coarse), f = T.SampleGrad(TSampler, U * Fine + Moved, Ux * Fine, Uy * Fine);
float H = c.r + 0.35 * f.r;
float Hx = T.SampleGrad(TSampler, (U + Ux) * Coarse, Ux * Coarse, Uy * Coarse).r
    + 0.35 * T.SampleGrad(TSampler, (U + Ux) * Fine + Moved, Ux * Fine, Uy * Fine).r - H;
float Hy = T.SampleGrad(TSampler, (U + Uy) * Coarse, Ux * Coarse, Uy * Coarse).r
    + 0.35 * T.SampleGrad(TSampler, (U + Uy) * Fine + Moved, Ux * Fine, Uy * Fine).r - H;
float3 A = cross(Py, N), B = cross(N, Px);
float Area = dot(Px, A);
// 9 CM DEEP at the coarse size.
Bent = normalize(abs(Area) * N - 9 * sign(Area) * (Hx * A + Hy * B) + N * 0.0000001);
float Open = c.b * (0.5 + 0.5 * f.b);
float Age = max(Now - BornAt - Its.x, 0);
float Hot = (0.75 + 2.5 * exp(-3 * Age)) * (1 - smoothstep(0.0, 0.5, Now - ClosesAt));
// FIRE IN ITS CRACKS, most at the foot, and none at the top.
float Foot = 1 - smoothstep(0.05, 0.62, UV.y);
Glow = (pow(c.g, 1.5) * Foot + 0.5 * (1 - smoothstep(0.0, 0.2, UV.y)) * (1.2 - Open)) * Hot * Fire * float3(2.6, 1.85, 1.1);
return float3(0.062, 0.052, 0.046) * (0.3 + 1.6 * Open) * (0.4 + 0.6 * smoothstep(0.0, 0.5, UV.y));
"""


def replace(path: str) -> None:
    if unreal.EditorAssetLibrary.does_asset_exist(path) and not unreal.EditorAssetLibrary.delete_asset(path):
        fx.stop(f"could not remove {path}")


def pictures() -> dict[str, unreal.Texture2D]:
    folder = pathlib.Path(tempfile.mkdtemp(prefix="ground_"))
    # BY THE PYTHON OF THIS MACHINE: the editor's own has neither numpy nor Pillow.
    made = subprocess.run(["python", str(pathlib.Path(__file__).with_name("ground_pictures.py")), str(folder)], capture_output=True,
                          text=True, check=False)
    if made.returncode:
        fx.stop(f"the pictures were not made: {made.stderr[-600:]}")
    names = [f"T_Ground_{look}_{letter}" for look in LOOKS if look not in SAME_PICTURE for letter in "AB"] + [ROCK]
    tasks = []
    for name in names:
        replace(f"{fx.TEXTURES}/{name}")
        task = unreal.AssetImportTask()
        for key, value in {"filename": str(folder / f"{name}.png"), "destination_path": fx.TEXTURES, "destination_name": name,
                           "automated": True, "save": False, "replace_existing": True}.items():
            task.set_editor_property(key, value)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    found = {}
    for name in names:
        made = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{name}") or fx.stop(f"{name} was not imported")
        edge = unreal.TextureAddress.TA_WRAP if name == ROCK else unreal.TextureAddress.TA_CLAMP
        for key, value in {"srgb": False, "compression_settings": unreal.TextureCompressionSettings.TC_BC7,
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
    fx.set_and_check(made, "material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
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


def rock_material(picture):
    replace(f"{fx.MATERIALS}/M_FX_Rock")
    made = fx.create("M_FX_Rock", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    fx.set_and_check(made, "tangent_space_normal", False)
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
    told = g.node(unreal.MaterialExpressionVertexInterpolator)
    g.wire(first, told, "")
    lies = g.node(unreal.MaterialExpressionVertexInterpolator)
    g.wire(beside, lies, "")
    look = code(g, STONE, {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Now": now, "Its": told, "Fire": fire(g),
                           "T": g.node(unreal.MaterialExpressionTextureObject, texture=picture,
                                       sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),
                           "N": g.node(unreal.MaterialExpressionVertexNormalWS), "P": lies, **times}, THREE,
                (("Glow", THREE), ("Bent", THREE)))
    g.out((look, "Bent"), unreal.MaterialProperty.MP_NORMAL)
    g.out((look, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((look, "Glow"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.number(0.88), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.25), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def rock(name: str, seed: int, sides: int, look) -> None:
    """The broken rock of `ground_rocks.py`, one metre high, its foot 50 cm across."""
    faces = ground_rocks.faces(seed, sides)
    replace(f"{MESHES}/{name}")
    made = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, MESHES, unreal.StaticMesh, None) or fx.stop(f"no {name}")
    told = unreal.StaticMesh.create_static_mesh_description(made)
    group = told.create_polygon_group()
    vertices = {}
    for face in faces:
        corners = []
        # THE ENGINE'S FRONT is the other way round from the order there.
        for at, on_the_picture, number in reversed(face):
            if number not in vertices:
                vertices[number] = told.create_vertex()
                told.set_vertex_position(vertices[number], unreal.Vector(*at))
            one = told.create_vertex_instance(vertices[number])
            told.set_vertex_instance_uv(one, unreal.Vector2D(*on_the_picture), 0)
            corners.append(one)
        told.create_triangle(group, corners)
    made.build_from_static_mesh_descriptions([told], False, False)
    made.set_material(0, look)
    size = made.get_bounding_box()
    if made.get_num_triangles(0) != len(faces) or not 80 < size.max.z < 130:
        fx.stop(f"{name}: {made.get_num_triangles(0)} faces instead of {len(faces)}, {size.max.z:.0f} cm high")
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
    look = rock_material(found[ROCK])
    for i, (seed, sides) in enumerate(((3, 6), (11, 5), (29, 6), (47, 7)), 1):
        rock(f"SM_FX_Rock_{i}", seed, sides, look)
    unreal.log("Built the ground looks and the rocks.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the ground looks raised {type(error).__name__}: {error}")
        sys.exit(1)
