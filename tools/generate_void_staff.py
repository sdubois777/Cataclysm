"""Build the forms that only the Void's Staff and its Greatsword have: `SM_Void_Ball`, `Lens`, `Stones`, `Sack`, `Fold` and `Page`, and `Clot`, `Cloth` and `BladeEye`, with their materials. Runs inside the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_void_staff.py

`--allow-rendering` is required from Unreal 5.9: without a renderer it refuses to compile a material.

It replaces what it built before, or only the forms named in `CATACLYSM_VOID_STAFF_ONLY` (`Page`, or several with commas). The shapes are in `void_staff_shapes.py`, what the materials work out in `void_staff_texts.py`, and `CataclysmVoidForm.cpp`
stands them where they belong. The ball, the stones and the sack are wet black skin as every form is; THE LENS, THE FOLD, THE PAGE AND THE CLOTH ARE CLEAR: they only show
what is behind them, or the floor under them, in another place.
"""
import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import generate_void_forms as forms  # noqa: E402
import void_staff_shapes as shapes  # noqa: E402
import void_staff_texts as texts  # noqa: E402
from generate_ground_looks import ONE, THREE, code, replace  # noqa: E402

#: How far each may be drawn outside its own box. A sack stands ten metres from its middle, and further with a larger area.
REACHES = {"Ball": 600.0, "Lens": 900.0, "Stones": 1500.0, "Sack": 3000.0, "Fold": 2600.0, "Page": 1600.0, "Clot": 400.0, "Cloth": 3000.0, "BladeEye": 60.0}
SOLID = {"Ball": (texts.BALL, texts.BALL_SKIN, False), "Stones": (texts.STONES, forms.WET + texts.STONES_SKIN, False),
         "Clot": (texts.CLOT, forms.WET + texts.CLOT_SKIN, False),
         "BladeEye": (texts.BLADE_EYE, forms.WET + texts.BLADE_EYE_SKIN, False),
         "Sack": (texts.SACK, forms.WET + texts.SACK_SKIN, True)}


def clear(name: str):
    """A material that has no light and no colour of its own, told what every form is told."""
    replace(f"{fx.MATERIALS}/M_Void_{name}")
    made = fx.create(f"M_Void_{name}", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    fx.set_and_check(made, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    g = fx.Graph(made)
    return made, g, forms.told_to_all(g)


def moved(g, has, words: str):
    """The text that moves its corners, and what it hands on to the pixels."""
    its = code(g, forms.AGE + words, {"UV": g.node(unreal.MaterialExpressionTextureCoordinate),
                                      **{key: has[key] for key in ("P", "N", "When", "Shape", "See", "Now", "BornAt", "ClosesAt", "Drawn")}}, THREE,
               (("Bent", THREE), ("On", forms.TWO), ("Told", forms.FOUR)))
    g.out(forms.turned(g, (its, "return"), True), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    return its


def lens():
    made, g, has = clear("Lens")
    # A SHIFT ACROSS THE SCREEN, as the hot air of `M_FX_Haze` is.
    fx.set_and_check(made, "refraction_method", unreal.RefractionMode.RM_2D_OFFSET)
    its = moved(g, has, texts.LENS)
    bends = code(g, texts.LENS_BENDS, {"N": forms.carried(g, forms.turned(g, (its, "Bent"), True)), "Told": forms.carried(g, (its, "Told")),
                                       "Drawn": forms.carried(g, has["Drawn"]), "V": has["V"]}, forms.TWO)
    g.out(bends, unreal.MaterialProperty.MP_REFRACTION)
    # ITS OWN +X IS THE WAY IT FLIES, seen in the world: the arc lies before it.
    flies = forms.turned(g, g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(1.0, 0.0, 0.0, 0.0)), True)
    light = code(g, texts.LENS_LIGHT, {"N": forms.carried(g, forms.turned(g, (its, "Bent"), True)), "Told": forms.carried(g, (its, "Told")),
                                       "Flies": forms.carried(g, flies), **{key: has[key] for key in ("V", "Now", "Violet", "Sheen")}}, THREE, (("Clear", ONE),))
    g.out((light, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((light, "Clear"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def fold():
    made, g, has = clear("Fold")
    fx.set_and_check(made, "two_sided", True)
    its = moved(g, has, texts.FOLD)
    told, on = forms.carried(g, (its, "Told")), forms.carried(g, (its, "On"))
    where = code(g, texts.FOLD_WHERE, {"Where": has["Where"], "Told": told}, forms.TWO)
    floor = g.node(unreal.MaterialExpressionSceneColor, input_mode=unreal.MaterialSceneAttributeInputMode.COORDINATES)
    g.wire(where, floor, "")
    seen = code(g, texts.FOLD_SKIN, {"Floor": floor, "Told": told, "On": on, "Violet": has["Violet"]}, THREE, (("Clear", ONE),))
    g.out((seen, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((seen, "Clear"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def page():
    made, g, has = clear("Page")
    fx.set_and_check(made, "two_sided", True)
    its = moved(g, has, texts.PAGE)
    told, on = forms.carried(g, (its, "Told")), forms.carried(g, (its, "On"))
    where = code(g, texts.PAGE_WHERE, {"Where": has["Where"], "Moves": forms.carried(g, forms.turned(g, (its, "Bent"), True))}, forms.TWO)
    floor = g.node(unreal.MaterialExpressionSceneColor, input_mode=unreal.MaterialSceneAttributeInputMode.COORDINATES)
    g.wire(where, floor, "")
    seen = code(g, texts.PAGE_SKIN, {"Floor": floor, "Told": told, "On": on, "Violet": has["Violet"]}, THREE, (("Clear", ONE),))
    g.out((seen, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((seen, "Clear"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def cloth():
    made, g, has = clear("Cloth")
    its = moved(g, has, texts.CLOTH)
    told, on = forms.carried(g, (its, "Told")), forms.carried(g, (its, "On"))
    moves = forms.carried(g, forms.turned(g, (its, "Bent"), True))
    that = code(g, texts.CLOTH_WHERE, {"Where": has["Where"], "Moves": moves}, forms.TWO)
    # HOW FAR AWAY IS WHAT THE GAME DREW behind this pixel, and at the place the picture would be taken from.
    behind = g.node(unreal.MaterialExpressionSceneDepth)
    behind_that = g.node(unreal.MaterialExpressionSceneDepth, input_mode=unreal.MaterialSceneAttributeInputMode.COORDINATES)
    g.wire(that, behind_that, "")
    # OUT OF THE PLANE IT LIES IN, seen in the world.
    up = forms.carried(g, forms.turned(g, g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.0, 0.0, 1.0, 0.0)), True))
    takes = code(g, texts.CLOTH_TAKES, {"Up": up, "Where": has["Where"], "Told": told, "Moves": moves, "Behind": behind, "BehindThat": behind_that, "That": that}, forms.TWO, (("Is", ONE),))
    floor = g.node(unreal.MaterialExpressionSceneColor, input_mode=unreal.MaterialSceneAttributeInputMode.COORDINATES)
    g.wire((takes, "return"), floor, "")
    seen = code(g, texts.CLOTH_SKIN, {"Floor": floor, "Is": (takes, "Is"), "Told": told, "On": on, "Violet": has["Violet"]}, THREE, (("Clear", ONE),))
    g.out((seen, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((seen, "Clear"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def build() -> None:
    wanted = {one.strip() for one in os.environ.get("CATACLYSM_VOID_STAFF_ONLY", "").split(",") if one.strip()} or set(REACHES)
    if wanted - set(REACHES):
        fx.stop(f"there is no such form: {sorted(wanted - set(REACHES))}")
    noise = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/T_FX_Noise") or fx.stop("T_FX_Noise is not there")
    looks = {name: forms.material(name, forms.AGE + moves, skin, both_sides, noise) for name, (moves, skin, both_sides) in SOLID.items()
             if name in wanted}
    looks |= {name: make() for name, make in {"Lens": lens, "Fold": fold, "Page": page, "Cloth": cloth}.items() if name in wanted}
    for name, look in looks.items():
        forms.model(f"SM_Void_{name}", shapes.SHAPES[f"SM_Void_{name}"](), look, REACHES[name])
    unreal.log(f"Built {len(looks)} forms of the Void's Staff.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the forms of the Void's Staff raised {type(error).__name__}: {error}")
        sys.exit(1)
