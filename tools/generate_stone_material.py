"""Build a plain stone: opaque, one colour its wearer sets, and drawn on a skeletal mesh. The Brute's rock and the Void Nexus's room wear it.

    rm game/Content/Effects/M_WarlordStone.uasset
    python tools/run_editor_python.py --allow-rendering tools/generate_stone_material.py

**`--allow-rendering` is required from Unreal 5.9.** It gives the editor a renderer, without which 5.9's
`recompile_material` refuses to compile a material in a commandlet. See `run_editor_python.ALLOW_RENDERING`.

**Remove the asset first.** Like `tools/generate_ghost_material.py`, this only builds from nothing and refuses to
run over an existing asset; `tools/generate_telegraph_material.py`'s `build()` records why a delete or an in-place
edit inside the editor both fail.

This runs inside the editor's interpreter, not the system Python. See `tools/run_editor_python.py`.

WHY THIS EXISTS. The owner's play of the packaged game on 2026-12-12. During Reforged the Warlord turns to stone for
4.4 s (`ACataclysmWarlordCharacter::WearTheStone`), and until this branch the stone was a dynamic instance of the
engine's `/Engine/BasicShapes/BasicShapeMaterial`. That material is not marked for skeletal meshes, so the packaged
game logged "missing usage flag SkeletalMesh! Default Material will be used in game" and drew his body with the
engine's default material. The editor sets the flag on its own when it first meets the combination, which is why no
play in the editor showed it. The engine's own asset cannot be resaved, so the stone gets a project material. The
coordinator's ruling of 2026-12-12 on branch fix/warlord-play-1.

WHAT IT MAKES. One material, lit and opaque, with one parameter the game sets:

  Color  vector, wired to Base Colour. Named as BasicShapeMaterial names its own, so the game's call is unchanged.

Roughness is a constant ROUGHNESS and Metallic is 0: dull, unpolished stone. A judgement, not read off another game.

**USED WITH SKELETAL MESHES.** His body is a skeletal mesh. Static meshes (his helm, his placeholder body) need no
flag.

THE BRUTE'S ROCK WEARS IT, in the hand, in the air and in the hole it came out of, painted `RockColourHex` in
`CataclysmBruteCharacter.cpp`, since the pack's own rock material does not compile for a packaged game (issue #2975).
So do the stone of the Void Nexus's room (`CataclysmDungeonFloor.cpp`) and three film scenes.

THE WARLORD DOES NOT WEAR IT ANY MORE (2026-12-30). On him it was one flat, nearly white grey, "unpainted plaster" in
the film of that day; his stone is dark granite of his own, `tools/generate_warlord_granite.py`. The name stays, since
the asset is the same file and four places load it by that name.
"""

from __future__ import annotations

import sys

import unreal

PACKAGE_PATH = "/Game/Effects"
ASSET_NAME = "M_WarlordStone"
ASSET_PATH = f"{PACKAGE_PATH}/{ASSET_NAME}"

COLOUR_PARAMETER_NAME = "Color"

#: The default colour, sRGB: the grey the Warlord's stone was until 2026-12-30. Every wearer sets its own.
DEFAULT_COLOUR_SRGB = (0x8C, 0x8C, 0x8C)

#: How rough the stone is: near the top of the 0-1 range, so it shows no sharp highlight.
ROUGHNESS = 0.9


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

    set_and_check(material, "shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    set_and_check(material, "blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    # DRAWN ON HIS BODY, A SKELETAL MESH. See the module docstring.
    set_and_check(material, "used_with_skeletal_mesh", True)

    colour = add(material, unreal.MaterialExpressionVectorParameter, -600, 0)
    colour.set_editor_property("parameter_name", COLOUR_PARAMETER_NAME)
    colour.set_editor_property("default_value", unreal.LinearColor(
        srgb_to_linear(DEFAULT_COLOUR_SRGB[0]),
        srgb_to_linear(DEFAULT_COLOUR_SRGB[1]),
        srgb_to_linear(DEFAULT_COLOUR_SRGB[2]),
        1.0,
    ))
    unreal.MaterialEditingLibrary.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)
    unreal.MaterialEditingLibrary.connect_material_property(
        constant(material, ROUGHNESS, -600, 250), "", unreal.MaterialProperty.MP_ROUGHNESS)
    unreal.MaterialEditingLibrary.connect_material_property(
        constant(material, 0.0, -600, 350), "", unreal.MaterialProperty.MP_METALLIC)

    unreal.MaterialEditingLibrary.recompile_material(material)

    if not unreal.EditorAssetLibrary.save_asset(ASSET_PATH):
        unreal.log_error(f"Could not save {ASSET_PATH}.")
        raise SystemExit(1)

    unreal.log(f"Built {ASSET_PATH}: lit, opaque, used with skeletal meshes, a vector parameter named "
               f"{COLOUR_PARAMETER_NAME!r} wired to base colour, roughness {ROUGHNESS}, metallic 0.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building {ASSET_PATH} raised: {error}")
        sys.exit(1)
