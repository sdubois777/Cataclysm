"""Build what Feeding Dark is seen as: the body under the stone, the jaws, the broken floor and what runs beneath it. Runs inside the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_feeding_dark.py

`--allow-rendering` is required from Unreal 5.9: without a renderer it refuses to compile a material.

It makes `SM_Void_Jaws` and `SM_Void_Break` (`feeding_dark_shapes.py`) with their materials, and the two materials of its decals, `M_Void_Swims` and
`M_Void_Runs`, and replaces what it built before. What they work out is in `feeding_dark_texts.py`; `CataclysmFeedingDarkLook.cpp` places them.

THE JAWS WEAR THE PICTURES OF THE VOID'S MOUTH, which `tools/models/skill_import.py` brings into `/Game/Models/VoidForms`.
"""
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import feeding_dark_shapes  # noqa: E402
import feeding_dark_texts as texts  # noqa: E402
import generate_effect_materials as fx  # noqa: E402
import generate_void_forms as forms  # noqa: E402
from generate_ground_looks import NEVER, ONE, THREE, code, replace  # noqa: E402

PICTURES = ("colour", "normal", "rough_shade_glow")


def found(path: str):
    return unreal.EditorAssetLibrary.load_asset(path) or fx.stop(f"{path} is not there")


def jaws() -> None:
    made, g, has = forms.begun("Jaws", False)
    its = code(g, forms.AGE + texts.JAWS, {"UV": g.node(unreal.MaterialExpressionTextureCoordinate),
                                           **{key: has[key] for key in ("P", "N", "When", "Shape", "See", "Now", "BornAt", "ClosesAt")}}, THREE,
               (("Bent", THREE), ("Told", forms.FOUR)))
    # THE OTHER JAW'S PLACES in the picture lie 2 further, and the picture repeats.
    colour, normals, mask = (found(f"{forms.MODELS}/T_Void_Forms_{one}") for one in PICTURES)
    told = forms.carried(g, (its, "Told"))
    fold = g.node(unreal.MaterialExpressionComponentMask, r=False, g=False, b=True, a=False)
    g.wire(told, fold, "")
    look = code(g, forms.FLESH_SKIN, {
        "N": forms.carried(g, forms.turned(g, (its, "Bent"), True)), "UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Told": told,
        "Open": g.number(1.0), "Fold": fold, **{key: has[key] for key in ("V", "Violet", "Sheen", "Edge", "Where")},
        "Colour": forms.picture(g, colour, "COLOR"), "Normals": forms.picture(g, normals, "NORMAL"), "Mask": forms.picture(g, mask, "MASKS")},
        THREE, forms.LOOKS)
    forms.model("SM_Void_Jaws", feeding_dark_shapes.jaws(), forms.ended(made, g, (its, "return"), look))


def decal(name: str, text: str, numbers: dict, colours: tuple, noise) -> None:
    replace(f"{fx.MATERIALS}/M_Void_{name}")
    made = fx.create(f"M_Void_{name}", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    # TRANSLUCENT FIRST, A DECAL SECOND, as `generate_burning_floor.soot` does: a decal that is still opaque does not compile, and for that
    # moment the material is counted as a fault of the run that makes it (seen of `M_War_TornGround`, 2026-12-30).
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    fx.set_and_check(made, "material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    g = fx.Graph(made)

    def told(parameter):
        return g.node(unreal.MaterialExpressionVectorParameter, parameter_name=parameter, default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0))

    def flat(source):
        only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=False, a=False)
        g.wire(source, only, "")
        return only

    # THE PLACE FROM THE DECAL'S OWN MIDDLE IS WORKED OUT HERE: far from nought a place in the world is too large a number for the text's arithmetic.
    off = g.node(unreal.MaterialExpressionSubtract)
    g.wire(g.node(unreal.MaterialExpressionWorldPosition), off, "A")
    g.wire(told("Middle"), off, "B")
    near = g.node(unreal.MaterialExpressionTruncateLWC)
    g.wire(off, near, "")
    asks = {name_: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name_, default_value=value) for name_, value in numbers.items()}
    for one in colours:
        # ALL FOUR NUMBERS of a pair of places, and only two of a way.
        asks[one] = flat(told(one)) if one in ("Way", "Looks") else (told(one), "RGBA")
    look = code(g, text, asks | {"At": flat(near), "Now": g.node(unreal.MaterialExpressionTime), "Noise": forms.picture(g, noise, "MASKS")}, THREE,
                (("Cover", ONE), ("Rough", ONE)))
    g.out((look, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((look, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    g.out((look, "Rough"), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.2), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def build() -> None:
    noise = found(f"{fx.TEXTURES}/T_FX_Noise")
    jaws()
    forms.model("SM_Void_Break", feeding_dark_shapes.broken(),
                forms.material("Break", forms.AGE + texts.BREAK, texts.BREAK_SKIN, False, noise))
    decal("Swims", texts.SWIMS, {"Long": 550.0, "Wide": 52.0, "Shown": 0.0, "Seed": 0.0}, ("Looks", *(f"P{one}" for one in range(texts.PLACES // 2))), noise)
    decal("Runs", texts.RUNS, {"Long": 100.0, "Wide": 100.0, "Lasts": 0.3, "Kind": 0.0, "BornAt": -NEVER}, ("Way",), noise)
    unreal.log("Built the body under the stone, the jaws, the broken floor and what runs beneath it.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building Feeding Dark's look raised {type(error).__name__}: {error}")
        sys.exit(1)
