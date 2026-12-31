"""Make what shows a weapon's swing: the strips of mesh, their one material, and an instance for every sheet of moments.

    python tools/run_editor_python.py --allow-rendering tools/generate_swing_bands.py

This runs inside the editor's interpreter, not the system Python. See `tools/run_editor_python.py`. Before it, outside the editor:
`python tools/swing_bands.py write` (the strips' corners, from the clips' key poses) and `python tools/swing_sheet.py pack` (the pictures).

THE PICTURES AND THE MATERIAL ARE MADE ANEW IN PLACE: the pictures are brought in over the old ones, the material is emptied and built again, its
instances are set again. A STRIP THAT IS THERE IS LEFT AS IT IS, as the effects' scripts leave an effect: to build one anew, remove its `.uasset`
and run this again.

WHY A MODEL AND NOT A SPRITE OR A RIBBON. A swing is ONE band along the blade's path (`docs/Skill_Looks.md`), and it is over in a quarter of a second:
at sixty pictures a second the blade's fast part is four to eight pictures long at the speed its clip was made at and two at the fastest attack, so a
ribbon fed from the blade's place each picture is a few straight pieces. The strip has the path's shape from the start, and its material shows the
moment the game tells it. `CataclysmSwingBand.cpp` shows it: one `UStaticMeshComponent` of the player that is used again for every blow and is told
the moment as the first of its own numbers (custom primitive data), which costs two messages to the drawing thread a picture and no material of its
own. NIAGARA'S MESH RENDERER WAS LOOKED UP AND NOT TAKEN (2026-12-31, the engine's source): its time is the effect's own clock; to follow a clip it
needs a number set from outside each picture anyway, and a whole effect ticking for one piece.

THE MATERIAL: the picture's three colours are numbers (`tools/swing_layout.py`): red the white light, green how light the matter is that
covers (between the kind's `Dark` and `Pale`), blue how much it covers. Two neighbouring moments are mixed. What it gives is the matter's colour
where it covers plus the light, laid over what is behind as far as it covers (`BLEND_ALPHA_COMPOSITE`), so the light adds and never darkens.
Not lit by the scene: a swing lasts a quarter of a second.

THE FRONT IS WHERE THE GAME SAYS THE BLADE IS. Every moment is drawn round its front, which stands at `FRONT_AT` of the picture, and the
strip's third number is how much of its way the weapon's tip has gone AS IT IS SEEN in this picture of the game: the material lays the picture
on the strip so that the two meet. Until 2026-12-31 the front was part of each moment's picture; the nearest of sixteen moments stood up to
22 degrees from the blade (the Sword's tip turns up to 51 degrees in one picture at sixty a second), and a clip that is still blending in
from the stance has its blade elsewhere than the clip's time says.
"""
from __future__ import annotations

import json
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import generate_effect_materials as fx  # noqa: E402 -- it lies beside this script
import swing_layout  # noqa: E402 -- and so does this: NEVER `swing_sheet`, which needs numpy and Pillow, and the editor has neither
from generate_ground_looks import MESHES, ONE, THREE, code  # noqa: E402

MATERIAL = "M_FX_Swing"
#: The game's numbers of a strip (`UCataclysmSwingBandComponent`): the moment, counted in cells of the sheet, how full it is shown, and how
#: much of its way the weapon's tip has gone as it is seen.
MOMENT_INDEX, STRENGTH_INDEX, FRONT_INDEX = 0, 1, 2

#: WHAT EACH KIND'S SWING IS MADE OF: the darkest and the palest of the matter that covers, and the light (`tools/swing_layout.py`).
KINDS = swing_layout.COLOURS

LOOK = f"""
// TWO NEIGHBOURING MOMENTS, MIXED. Before the first and after the last there is nothing.
float Low = floor(Moment), Part = Moment - Low;
float2 Cells = float2({swing_layout.COLUMNS}.0, {swing_layout.ROWS}.0);
// NEVER INTO THE NEIGHBOURING CELL: half a point of the picture is kept from each edge.
// THE PICTURE IS DRAWN ROUND THE FRONT: what stands at {swing_layout.FRONT_AT:.1f} of it lies where the weapon's tip is seen, `Front` of the way along the strip.
float Way = UV.x * {swing_layout.REACH:.1f};
float Along = (Way - Front + {swing_layout.FRONT_AT:.1f}) / {swing_layout.REACH:.1f};
float2 In = clamp(float2(Along, UV.y), float2({0.5 / swing_layout.CELL[0]:.6f}, {0.5 / swing_layout.CELL[1]:.6f}), float2({1.0 - 0.5 / swing_layout.CELL[0]:.6f}, {1.0 - 0.5 / swing_layout.CELL[1]:.6f}));
float First = clamp(Low, 0.0, {swing_layout.MOMENTS - 1}.0), Next = clamp(Low + 1.0, 0.0, {swing_layout.MOMENTS - 1}.0);
float3 A = Sheet.Sample(SheetSampler, (float2(fmod(First, Cells.x), floor(First / Cells.x)) + In) / Cells).rgb;
float3 B = Sheet.Sample(SheetSampler, (float2(fmod(Next, Cells.x), floor(Next / Cells.x)) + In) / Cells).rgb;
A *= (Low >= 0.0 && Low <= {swing_layout.MOMENTS - 1}.0) ? 1.0 : 0.0;
B *= (Low + 1.0 >= 0.0 && Low + 1.0 <= {swing_layout.MOMENTS - 1}.0) ? 1.0 : 0.0;
float3 Of = lerp(A, B, Part);
// NOTHING OF THE PICTURE LIES BEYOND ITS OWN ENDS. THE STRIP'S BEGINNING IS A POINT at the tip's side and no straight end: the hand's side
// begins {swing_layout.BEGINS[0]:.2f} of the way later.
float Shown = Strength * ((Along >= 0.0 && Along <= 1.0) ? 1.0 : 0.0)
    * saturate((Way - {swing_layout.BEGINS[0]:.2f} * saturate(1.0 - UV.y * {swing_layout.REACH:.1f})) / {swing_layout.BEGINS[1]:.2f});
// THE LIGHT IS KEPT AS A SQUARE ROOT, so that the faint is not lost in eight bits.
float White = Of.r * Of.r * {swing_layout.MOST_LIGHT:.1f};
Cover = saturate(Of.b * Shown);
return (lerp(Dark, Pale, Of.g) * Of.b + Light * White) * Shown;
"""


def pictures() -> dict[str, unreal.Texture2D]:
    """Each sheet's picture, over what was there. Numbers and not colours, all of it there from the first blow."""
    tasks = []
    for name in swing_layout.SHEETS:
        file = swing_layout.FOLDER / f"T_FX_Swing_{name}.png"
        if not file.is_file():
            fx.stop(f"{file} is not there: tools/swing_sheet.py pack makes it")
        task = unreal.AssetImportTask()
        for key, value in {"filename": str(file), "destination_path": fx.TEXTURES, "destination_name": file.stem, "automated": True,
                           "replace_existing": True, "save": False}.items():
            task.set_editor_property(key, value)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    found = {}
    for name in swing_layout.SHEETS:
        texture = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/T_FX_Swing_{name}") or fx.stop(f"T_FX_Swing_{name} was not imported")
        for key, value in {"address_x": unreal.TextureAddress.TA_CLAMP, "address_y": unreal.TextureAddress.TA_CLAMP, "srgb": False,
                           "compression_settings": unreal.TextureCompressionSettings.TC_BC7, "never_stream": True}.items():
            fx.set_and_check(texture, key, value)
        fx.save(texture)
        found[name] = texture
    return found


def material(any_sheet):
    made = fx.there(fx.MATERIALS, MATERIAL)
    if made is None:
        made = fx.create(MATERIAL, fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    else:
        fx.LIBRARY.delete_all_material_expressions(made)
    # TWO-SIDED: the camera sees a strip from above and, for a blow of the left hand, mirrored.
    for key, value in {"blend_mode": unreal.BlendMode.BLEND_ALPHA_COMPOSITE, "shading_model": unreal.MaterialShadingModel.MSM_UNLIT,
                       "two_sided": True}.items():
        fx.set_and_check(made, key, value)
    g = fx.Graph(made)

    def colour(name: str, default):
        whole = g.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*default, 1.0))
        only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
        g.wire(whole, only, "")
        return only

    def told(name: str, index: int, default: float):
        """One of the strip's own numbers, which the game writes each picture without a material of its own."""
        return g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=default, use_custom_primitive_data=True,
                      primitive_data_index=index)

    war = KINDS["War"]
    look = code(g, LOOK, {
        "UV": g.node(unreal.MaterialExpressionTextureCoordinate),
        "Sheet": g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name="Sheet", texture=any_sheet,
                        sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),
        "Moment": told("Moment", MOMENT_INDEX, 3.0), "Strength": told("Strength", STRENGTH_INDEX, 1.0),
        "Front": told("Front", FRONT_INDEX, swing_layout.FRONT_AT),
        "Dark": colour("Dark", war["Dark"]), "Pale": colour("Pale", war["Pale"]), "Light": colour("Light", war["Light"])}, THREE, (("Cover", ONE),))
    g.out((look, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((look, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def instance(name: str, parent, sheets) -> None:
    kind, _, _ = swing_layout.SHEETS[name]
    made = fx.there(fx.MATERIALS, f"MI_Swing_{name}")
    if made is None:
        made = fx.create(f"MI_Swing_{name}", fx.MATERIALS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    else:
        fx.LIBRARY.clear_all_material_instance_parameters(made)
    fx.LIBRARY.set_material_instance_parent(made, parent)
    fx.LIBRARY.set_material_instance_texture_parameter_value(made, "Sheet", sheets[name])
    if fx.LIBRARY.get_material_instance_texture_parameter_value(made, "Sheet") != sheets[name]:
        fx.stop(f"MI_Swing_{name}: its sheet was not set")
    for parameter, value in KINDS[kind].items():
        fx.LIBRARY.set_material_instance_vector_parameter_value(made, parameter, unreal.LinearColor(*value, 1.0))
    fx.LIBRARY.update_material_instance(made)
    fx.save(made)


def strip(name: str, band: dict, look) -> None:
    """The strip of one band, its corners where `tools/swing_bands.py` measured them, in the mesh's own space; once along it is once across a cell."""
    if fx.there(MESHES, f"SM_Swing_{name}") is not None:
        unreal.log(f"SM_Swing_{name} is there already")
        return
    made = unreal.AssetToolsHelpers.get_asset_tools().create_asset(f"SM_Swing_{name}", MESHES, unreal.StaticMesh, None) or fx.stop(f"no SM_Swing_{name}")
    told = unreal.StaticMesh.create_static_mesh_description(made)
    group = told.create_polygon_group()
    # THE SLOT FIRST. A mesh made in code has none, `set_material` says nothing about it, and the game then draws nothing at all.
    told.set_polygon_group_material_slot_name(group, made.add_material(look))
    along, across = band["along"], band["across"]
    corners = {}
    for i, row in enumerate(band["rows"]):
        for j, place in enumerate(row):
            point = told.create_vertex()
            told.set_vertex_position(point, unreal.Vector(*place))
            corners[i, j] = (point, unreal.Vector2D(along[i] / swing_layout.REACH, across[j] / swing_layout.REACH))
    for i in range(len(along) - 1):
        for j in range(len(across) - 1):
            for face in (((i, j), (i + 1, j), (i + 1, j + 1)), ((i, j), (i + 1, j + 1), (i, j + 1))):
                built = []
                for corner in face:
                    point, on = corners[corner]
                    one = told.create_vertex_instance(point)
                    told.set_vertex_instance_uv(one, on, 0)
                    built.append(one)
                told.create_triangle(group, built)
    made.build_from_static_mesh_descriptions([told], False, False)
    faces = 2 * (len(along) - 1) * (len(across) - 1)
    if [one.get_editor_property("material_interface") for one in made.static_materials] != [look]:
        fx.stop(f"SM_Swing_{name} was built without its material")
    if made.get_num_triangles(0) != faces:
        fx.stop(f"SM_Swing_{name}: {made.get_num_triangles(0)} faces instead of {faces}")
    # WHERE IT LIES, read back from what was built: a strip that is turned or mirrored on the way lies beside the blade and nothing says so.
    box = made.get_bounding_box()
    lowest, highest = (box.min.x, box.min.y, box.min.z), (box.max.x, box.max.y, box.max.z)
    for axis, (least, most) in enumerate(zip(band["least"], band["most"], strict=True)):
        if abs(lowest[axis] - least) > 0.5 or abs(highest[axis] - most) > 0.5:
            fx.stop(f"SM_Swing_{name} lies from {box.min} to {box.max}, measured was {band['least']} to {band['most']}")
    fx.save(made)


def build() -> None:
    bands = json.loads(swing_layout.BANDS.read_text(encoding="utf-8"))
    sheets = pictures()
    look = material(next(iter(sheets.values())))
    for name in swing_layout.SHEETS:
        instance(name, look, sheets)
    for name, band in bands.items():
        strip(name, band, look)
    unreal.log(f"Built the swing bands: {len(bands)} strips, {MATERIAL} and {len(sheets)} instances.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the swing bands raised {type(error).__name__}: {error}")
        sys.exit(1)
