"""Build the material an Echo of the Past is drawn with: ghostly and partly see-through.

    rm game/Content/Effects/M_EchoGhost.uasset
    python tools/run_editor_python.py --allow-rendering tools/generate_ghost_material.py

**`--allow-rendering` is required from Unreal 5.9.** It gives the editor a renderer, without which 5.9's
`recompile_material` refuses to compile a material in a commandlet. See `run_editor_python.ALLOW_RENDERING`.

**Remove the asset first.** Like `tools/generate_telegraph_material.py`, this only
builds from nothing and refuses to run over an existing asset; that script's
`build()` records why a delete or an in-place edit inside the editor both fail.

This runs inside the editor's interpreter, not the system Python. See
`tools/run_editor_python.py`.

WHY THIS EXISTS. Issue #3041, split from #3033. The project owner ruled on
2026-12-02 that Echoes of the Past are "drawn at a ghostly, partly see-through
opacity". No creature mesh in the game has an opacity parameter, so the echo's
every material slot is given a dynamic instance of this one instead
(`ACataclysmEnemyCharacter::WearTheGhostLook`), the way the Corrupted Stalker's
copies are tinted.

WHAT IT MAKES. One material, unlit and translucent, with two parameters. The
game sets both on every instance; the defaults below are what an instance shows
if it is not told.

  Tint     vector, wired to Emissive Colour
  Opacity  scalar, the opacity facing the camera. The edges of the body, where
           its surface turns away from the camera, are drawn more opaque than
           that, up to Opacity / EDGE_FLOOR at the rim, never above 1

    Opacity out = min(1, Opacity * lerp(1, 1 / EDGE_FLOOR, Fresnel))

**A BRIGHTER RIM AND A FAINTER MIDDLE, A JUDGEMENT.** A single flat opacity
turns a body into a uniform pale smear in which its shape is hard to read; a
Fresnel term, which is 0 where the surface faces the camera and 1 at its
silhouette, keeps the outline of the creature readable while the middle shows
the floor behind it. This is the common way a "spectral" or "ghost" look is
built in a real-time engine, and the parameters are the game's own choice, not
read off another game.

**UNLIT**, so the echo is the same pale colour in a dark room and a bright one,
which is what makes it read as not a living creature. It loses the body's own
textures; an echo is drawn as a pale silhouette of the creature that died.

**USED WITH SKELETAL MESHES AND STATIC MESHES.** A material without the
skeletal mesh usage is drawn as the engine's default material on a skeletal
mesh in a packaged game, though the editor sets the flag itself when it first
meets one. Static meshes are the weapons and props an echo carries.
"""

from __future__ import annotations

import sys

import unreal

PACKAGE_PATH = "/Game/Effects"
ASSET_NAME = "M_EchoGhost"
ASSET_PATH = f"{PACKAGE_PATH}/{ASSET_NAME}"

TINT_PARAMETER_NAME = "Tint"
OPACITY_PARAMETER_NAME = "Opacity"

#: The default tint, sRGB: a pale blue grey. The game sets its own, which is the same.
DEFAULT_TINT_SRGB = (0xB4, 0xC8, 0xDC)

#: The default opacity facing the camera. The game sets its own, which is the same.
DEFAULT_OPACITY = 0.35

#: How much fainter the middle is than the rim: the rim is drawn at Opacity / EDGE_FLOOR.
EDGE_FLOOR = 0.5

#: The Fresnel term's exponent: how quickly it falls away from the silhouette. The engine's default is 5.
FRESNEL_EXPONENT = 3.0


def srgb_to_linear(channel: int) -> float:
    """One 0-255 sRGB channel as linear 0-1, the same curve the engine uses."""
    c = channel / 255.0
    if c <= 0.04045:
        return c / 12.92
    return ((c + 0.055) / 1.055) ** 2.4


def add(material, kind, x: int, y: int):
    """One expression node, positioned so the built graph can be read."""
    node = unreal.MaterialEditingLibrary.create_material_expression(material, kind, x, y)
    if node is None:
        unreal.log_error(f"Could not create a {kind} node.")
        raise SystemExit(1)
    return node


def wire(source, target, to_input: str = "", from_output: str = "") -> None:
    """Connect one expression's output to another's input, or stop.

    `connect_material_expressions` returns False for a pin name it does not
    recognise rather than raising, so a mistyped name would leave the node
    unwired and the material would still compile. See the same function in
    tools/generate_telegraph_material.py.
    """
    if not unreal.MaterialEditingLibrary.connect_material_expressions(source, from_output, target, to_input):
        unreal.log_error(f"Could not connect to the {to_input or 'first'!r} input. The pin name is wrong.")
        raise SystemExit(1)


def constant(material, value: float, x: int, y: int):
    node = add(material, unreal.MaterialExpressionConstant, x, y)
    node.set_editor_property("r", value)
    return node


def set_and_check(material, name: str, value) -> None:
    """Set an editor property and read it back, so a name the engine does not know stops the run."""
    material.set_editor_property(name, value)
    if material.get_editor_property(name) != value:
        unreal.log_error(f"{name} did not take the value {value!r}.")
        raise SystemExit(1)


def build() -> None:
    if unreal.EditorAssetLibrary.does_asset_exist(ASSET_PATH):
        unreal.log_error(
            f"{ASSET_PATH} already exists. This script only builds from nothing. Remove the file and run it "
            f"again:\n    rm game/Content/Effects/{ASSET_NAME}.uasset\n"
            "See tools/generate_telegraph_material.py for why it does not delete or edit in place.")
        raise SystemExit(1)

    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        asset_name=ASSET_NAME,
        package_path=PACKAGE_PATH,
        asset_class=unreal.Material,
        factory=unreal.MaterialFactoryNew(),
    )
    if material is None:
        unreal.log_error(f"Could not create {ASSET_PATH}.")
        raise SystemExit(1)

    set_and_check(material, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    set_and_check(material, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    # DRAWN ON A CREATURE'S BODY AND ON WHAT IT CARRIES. See the module docstring.
    set_and_check(material, "used_with_skeletal_mesh", True)
    # OUR OWN BODIES ARE MOVED BY MORPH TARGETS: without this the engine draws its grey material on them in a packaged game.
    set_and_check(material, "used_with_morph_targets", True)
    set_and_check(material, "used_with_static_lighting", False)

    tint = add(material, unreal.MaterialExpressionVectorParameter, -600, 0)
    tint.set_editor_property("parameter_name", TINT_PARAMETER_NAME)
    tint.set_editor_property("default_value", unreal.LinearColor(
        srgb_to_linear(DEFAULT_TINT_SRGB[0]),
        srgb_to_linear(DEFAULT_TINT_SRGB[1]),
        srgb_to_linear(DEFAULT_TINT_SRGB[2]),
        1.0,
    ))
    unreal.MaterialEditingLibrary.connect_material_property(tint, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    # Opacity out = min(1, Opacity * lerp(1, 1 / EDGE_FLOOR, Fresnel))
    opacity = add(material, unreal.MaterialExpressionScalarParameter, -600, 250)
    opacity.set_editor_property("parameter_name", OPACITY_PARAMETER_NAME)
    opacity.set_editor_property("default_value", DEFAULT_OPACITY)

    fresnel = add(material, unreal.MaterialExpressionFresnel, -600, 400)
    fresnel.set_editor_property("exponent", FRESNEL_EXPONENT)
    fresnel.set_editor_property("base_reflect_fraction", 0.0)

    rim = add(material, unreal.MaterialExpressionLinearInterpolate, -350, 400)
    wire(constant(material, 1.0, -600, 550), rim, "A")
    wire(constant(material, 1.0 / EDGE_FLOOR, -600, 620), rim, "B")
    wire(fresnel, rim, "Alpha")

    scaled = add(material, unreal.MaterialExpressionMultiply, -150, 300)
    wire(opacity, scaled, "A")
    wire(rim, scaled, "B")

    capped = add(material, unreal.MaterialExpressionMin, 50, 300)
    wire(scaled, capped, "A")
    wire(constant(material, 1.0, -150, 450), capped, "B")

    unreal.MaterialEditingLibrary.connect_material_property(capped, "", unreal.MaterialProperty.MP_OPACITY)

    unreal.MaterialEditingLibrary.recompile_material(material)

    if not unreal.EditorAssetLibrary.save_asset(ASSET_PATH):
        unreal.log_error(f"Could not save {ASSET_PATH}.")
        raise SystemExit(1)

    unreal.log(f"Built {ASSET_PATH}: unlit, translucent, used with skeletal meshes, a vector parameter named "
               f"{TINT_PARAMETER_NAME!r} wired to emissive colour and a scalar named {OPACITY_PARAMETER_NAME!r} "
               f"raised toward the silhouette by a Fresnel term, wired to opacity.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building {ASSET_PATH} raised: {error}")
        sys.exit(1)
