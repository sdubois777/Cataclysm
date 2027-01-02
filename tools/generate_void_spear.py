"""Build what the looks of the Void's spear need that no other look has: the hooks of bone, the column of flesh, the floor that turns, the dark that begins five meters away and
the outline of who stands in it. Inside the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_void_spear.py

It replaces what it built before, or only what is named in `CATACLYSM_VOID_SPEAR_ONLY` (`Column`, or several with commas). The shapes are in `void_spear_shapes.py`, what the
materials work out in `void_spear_texts.py`; `CataclysmVoidSpearLook.cpp` stands them where they belong. It runs after `tools/generate_void_staff.py`, whose cloth the turning
floor lies on, and wears the pictures of the Void's mouth, which `tools/models/skill_import.py` brings into `/Game/Models/VoidForms`.
"""
from __future__ import annotations

import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import generate_void_forms as forms  # noqa: E402
import void_spear_shapes as shapes  # noqa: E402
import void_spear_texts as texts  # noqa: E402
import void_staff_texts  # noqa: E402
from generate_ground_looks import NEVER, ONE, THREE, code, replace  # noqa: E402
from generate_void_dagger import coat, from_camera, told  # noqa: E402
from generate_void_staff import clear, moved  # noqa: E402

PARTS = ("Hooks", "Column", "Turns", "LongDark", "FarEdge")


def found(path: str):
    return unreal.EditorAssetLibrary.load_asset(path) or fx.stop(f"{path} is not there")


def hooks(_) -> None:
    """A PLAIN SOLID MATERIAL: the teeth of the jaws and of the mouth are of one that moves its corners, which no spear in flight can wear."""
    replace(f"{fx.MATERIALS}/M_Void_Bone")
    made = fx.create("M_Void_Bone", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    g = fx.Graph(made)
    colour, normals, mask = (found(f"{forms.MODELS}/T_Void_Forms_{one}") for one in ("colour", "normal", "rough_shade_glow"))

    def sample(texture, kind):
        return g.node(unreal.MaterialExpressionTextureSample, texture=texture, sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))

    pale, of = sample(colour, "COLOR"), sample(mask, "MASKS")
    # OLD BONE and not new ivory, dark where it is deep.
    g.out(code(g, "return Pale * float3(0.80, 0.74, 0.66) * lerp(0.35, 1.0, Of.g);", {"Pale": (pale, "RGB"), "Of": (of, "RGB")}, THREE), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((sample(normals, "NORMAL"), "RGB"), unreal.MaterialProperty.MP_NORMAL)
    g.out(code(g, "return clamp(Of.r, 0.34, 0.8);", {"Of": (of, "RGB")}, ONE), unreal.MaterialProperty.MP_ROUGHNESS)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    forms.model("SM_Void_Hooks", shapes.hooks(), made, reaches=5.0)


def column(noise) -> None:
    forms.model("SM_Void_Column", shapes.column(), forms.material("Column", forms.AGE + texts.COLUMN, forms.ARM_SKIN, False, noise), reaches=500.0)


def turns(noise) -> None:
    """The cloth's own graph (`generate_void_staff.cloth`) with another text at its corners and another skin: only the floor's picture, never that of a place where somebody
    stands."""
    made, g, has = clear("Turns")
    its = moved(g, has, texts.TURNS)
    its_told, on = forms.carried(g, (its, "Told")), forms.carried(g, (its, "On"))
    moves = forms.carried(g, forms.turned(g, (its, "Bent"), True))
    that = code(g, void_staff_texts.CLOTH_WHERE, {"Where": has["Where"], "Moves": moves}, forms.TWO)
    behind = g.node(unreal.MaterialExpressionSceneDepth)
    behind_that = g.node(unreal.MaterialExpressionSceneDepth, input_mode=unreal.MaterialSceneAttributeInputMode.COORDINATES)
    g.wire(that, behind_that, "")
    up = forms.carried(g, forms.turned(g, g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.0, 0.0, 1.0, 0.0)), True))
    takes = code(g, void_staff_texts.CLOTH_TAKES, {"Up": up, "Where": has["Where"], "Told": its_told, "Moves": moves, "Behind": behind, "BehindThat": behind_that,
                                                   "That": that}, forms.TWO, (("Is", ONE),))
    floor = g.node(unreal.MaterialExpressionSceneColor, input_mode=unreal.MaterialSceneAttributeInputMode.COORDINATES)
    g.wire((takes, "return"), floor, "")
    stays = forms.carried(g, code(g, texts.TURNS_STAYS, {key: has[key] for key in ("When", "Now", "BornAt", "ClosesAt")}, ONE))
    seen = code(g, texts.TURNS_SKIN, {"Floor": floor, "Is": (takes, "Is"), "Told": its_told, "On": on, "Violet": has["Violet"], "Stays": stays,
                                      "Noise": forms.picture(g, noise, "MASKS")}, THREE, (("Clear", ONE),))
    g.out((seen, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((seen, "Clear"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def long_dark(noise) -> None:
    replace(f"{fx.MATERIALS}/M_Void_LongDark")
    made = fx.create("M_Void_LongDark", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    # TRANSLUCENT FIRST, A DECAL SECOND, as `generate_burning_floor.soot` does: a decal that is still opaque does not compile.
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    fx.set_and_check(made, "material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    g = fx.Graph(made)
    asked = told(g, {"BornAt": -NEVER, "ClosesAt": NEVER}, {"Middle": (0.0, 0.0, 0.0), "DrawnAt": (0.0, 0.0, 0.0)})
    del asked["Violet"]
    # THE PLACE FROM THE USER IS WORKED OUT HERE, as in `generate_feeding_dark.decal`: far from nought a place in the world is too large a number for the text's arithmetic.
    off = g.node(unreal.MaterialExpressionSubtract)
    g.wire(g.node(unreal.MaterialExpressionWorldPosition), off, "A")
    g.wire(asked["Middle"], off, "B")
    near = g.node(unreal.MaterialExpressionTruncateLWC)
    g.wire(off, near, "")
    look = code(g, texts.LONG_DARK, asked | {"At": near, "Now": g.node(unreal.MaterialExpressionTime), "Noise": forms.picture(g, noise, "MASKS")}, THREE,
                (("Cover", ONE), ("Rough", ONE)))
    g.out((look, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((look, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    g.out((look, "Rough"), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.2), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def far_edge(_) -> None:
    made, g = coat("M_Void_FarEdge", lit=False)
    asked = told(g, {"BornAt": 0.0, "Fills": 0.0}, {})
    now = g.node(unreal.MaterialExpressionTime)
    g.out(code(g, texts.FAR_MOVES, {"BornAt": asked["BornAt"], "Now": now, "N": g.node(unreal.MaterialExpressionVertexNormalWS), "FromCamera": from_camera(g)}, THREE),
          unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    behind = g.two(unreal.MaterialExpressionSubtract, g.node(unreal.MaterialExpressionSceneDepth), g.node(unreal.MaterialExpressionPixelDepth))
    look = code(g, texts.FAR_SKIN, asked | {"Now": now, "Behind": behind, "Where": g.node(unreal.MaterialExpressionWorldPosition,
                                                                                         world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)}, THREE,
                (("Glow", THREE), ("Cover", ONE)))
    g.out((look, "Glow"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((look, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def build() -> None:
    wanted = {one.strip() for one in os.environ.get("CATACLYSM_VOID_SPEAR_ONLY", "").split(",") if one.strip()} or set(PARTS)
    if wanted - set(PARTS):
        fx.stop(f"there is no such part: {sorted(wanted - set(PARTS))}")
    noise = found(f"{fx.TEXTURES}/T_FX_Noise")
    for name, make in zip(PARTS, (hooks, column, turns, long_dark, far_edge), strict=True):
        if name in wanted:
            make(noise)
    unreal.log(f"Built {len(wanted)} parts of the Void's spear.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the looks of the Void's spear raised {type(error).__name__}: {error}")
        sys.exit(1)
