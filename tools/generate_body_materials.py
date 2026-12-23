"""Build the two materials that change the look of a body itself: made of embers, and a glow on its outline.

    python tools/run_editor_python.py --allow-rendering tools/generate_body_materials.py

`--allow-rendering` is needed from Unreal 5.9, which compiles no material without a renderer
(`run_editor_python.ALLOW_RENDERING`).

This runs inside the editor's interpreter, not the system Python. See `tools/run_editor_python.py`. It builds the one that has no
file: remove `M_FX_BodyEmbers.uasset` or `M_FX_BodyHeat.uasset` from `game/Content/Effects/Materials/` and run it again.

`FCataclysmSkillBodies` (`CataclysmSkillBodies.cpp`) sets their numbers. Both take the time from the world's clock.

M_FX_BodyEmbers: charcoal with glowing veins. From `FallsAt` on, within `FallsIn` seconds, it is eaten from the head down with a
burning edge, and what is left sinks to the floor.
M_FX_BodyHeat: laid over the body's own material. Light on the outline only, so that the body stays to be seen: strong at `StartedAt`
and thin half a second later.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402

#: The defaults. `FallsAt` lies so far ahead that a body nobody lets fall stands.
SCALARS = {"FallsAt": 1.0e8, "FallsIn": 1.0, "FloorZ": 0.0, "StartedAt": -100.0, "Strong": 3.0, "Thin": 1.7}
BODY_CM = 190.0


class Graph(fx.Graph):
    def scalar(self, name: str):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=SCALARS[name])

    def colour(self, name: str):
        return (self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name,
                          default_value=unreal.LinearColor(1.0, 0.35, 0.05, 1.0)), "")

    def one_of(self, value, axis: str):
        made = self.node(unreal.MaterialExpressionComponentMask, r=axis == "x", g=axis == "y", b=axis == "z", a=False)
        self.wire(value, made, "")
        return made

    def outline(self, power: float):
        return self.node(unreal.MaterialExpressionFresnel, exponent=power, base_reflect_fraction=0.0)


def material(name: str, blend):
    made = fx.create(name, fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    fx.set_and_check(made, "blend_mode", blend)
    fx.set_and_check(made, "used_with_skeletal_mesh", True)
    return made


def embers(noise) -> None:
    made = material("M_FX_BodyEmbers", unreal.BlendMode.BLEND_MASKED)
    fx.set_and_check(made, "two_sided", True)
    g = Graph(made)
    now = g.node(unreal.MaterialExpressionTime)
    # WHERE THE POINT WAS BEFORE IT SANK, or the pattern would slide over a falling body.
    place = g.node(unreal.MaterialExpressionWorldPosition,
                   world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    x, y, z = (g.one_of(place, axis) for axis in "xyz")
    across = g.times(g.add(x, g.times(y, 0.7)), 1.0 / 55.0)
    up = g.times(z, 1.0 / 55.0)
    one = g.picture("Noise", noise, g.pair(across, g.add(up, g.times(now, 0.10))))
    other = g.picture("Noise", noise, g.pair(g.times(across, 2.3), g.add(g.times(up, 2.3), g.times(now, 0.17))))
    rough = g.add(g.times(one, 0.6), g.times(other, 0.4))
    height = g.held(g.times(g.minus(z, g.scalar("FloorZ")), 1.0 / BODY_CM))
    gone = g.held(g.over(g.minus(now, g.scalar("FallsAt")), g.scalar("FallsIn")))
    # HOW FAR THE EDGE IS FROM HERE: the head goes first, along a torn line.
    left = g.minus(g.add(g.times(rough, 0.45), g.times(g.minus(1.0, height), 0.55)), g.minus(g.times(gone, 1.15), 0.12))
    burning = g.times(g.held(g.minus(1.0, g.times(left, 7.0))), g.held(g.times(gone, 12.0)))
    vein = g.held(g.times(g.minus(rough, 0.56), 6.0))
    hot = g.times(vein, vein)
    colour, dark = g.colour("ElementColour"), g.colour("ElementColourDark")
    glow = g.add(g.add(g.times(hot, 2.6), g.times(g.outline(3.0), 0.7)), g.times(burning, 3.5))
    white = g.times(g.times(hot, hot), 0.35)
    g.out(g.add(g.add(g.times(colour, glow), g.times(dark, 0.06)), white), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.add(left, 0.3333), unreal.MaterialProperty.MP_OPACITY_MASK)
    down = g.times(g.times(g.times(gone, gone), height), -0.65 * BODY_CM)
    g.out(g.pair(g.pair(g.number(0.0), g.number(0.0)), down), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def heat(noise) -> None:
    made = material("M_FX_BodyHeat", unreal.BlendMode.BLEND_TRANSLUCENT)
    g = Graph(made)
    now = g.node(unreal.MaterialExpressionTime)
    where = g.times(g.node(unreal.MaterialExpressionTextureCoordinate), 3.0)
    moving = g.picture("Noise", noise, g.add(where, g.pair(g.number(0.0), g.times(now, 0.5))))
    later = g.held(g.times(g.minus(now, g.scalar("StartedAt")), 2.0))
    strength = g.between(g.scalar("Strong"), g.scalar("Thin"), later)
    # AT ITS STRONGEST the glow covers more of the body, and afterwards the outline alone.
    outline = g.between(g.outline(1.2), g.outline(3.0), later)
    # COVERING AND NOT ONLY ADDED: light added to a pale body is not seen.
    g.out(g.times(g.colour("ElementColour"), strength), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.held(g.times(outline, g.add(0.5, g.times(moving, 1.4)))), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def build() -> None:
    noise = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/T_FX_Noise")
    if noise is None:
        fx.stop("T_FX_Noise is not there: run tools/generate_effect_materials.py first")
    for name, make in (("M_FX_BodyEmbers", embers), ("M_FX_BodyHeat", heat)):
        if unreal.EditorAssetLibrary.does_asset_exist(f"{fx.MATERIALS}/{name}"):
            unreal.log(f"{name} is there already.")
            continue
        make(noise)
        unreal.log(f"Built {fx.MATERIALS}/{name}")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the body materials raised: {error}")
        sys.exit(1)
