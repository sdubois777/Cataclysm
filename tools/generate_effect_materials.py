"""Import the effect pictures and build the materials our own skill effects are drawn with.

    python tools/run_editor_python.py --allow-rendering tools/generate_effect_materials.py

`--allow-rendering` is needed from Unreal 5.9, which compiles no material without a renderer
(`run_editor_python.ALLOW_RENDERING`).

This runs inside the editor's interpreter, not the system Python. See `tools/run_editor_python.py`. IT BUILDS WHAT HAS NO FILE
and leaves the rest as it is (2026-12-23, when two pictures were added): to build one again, remove its file from
`game/Content/Effects/Materials/` (`M_FX_*`, `MI_FX_*`) or `game/Content/Effects/Textures/` (`T_FX_*`) first.

NINETEEN PICTURES from `game/SourceArt/Effects/`, which `tools/generate_effect_textures.py` makes.

M_FX_Sprite, for every sprite that is seen. `docs/Niagara_Conventions.md`, "Movement inside a particle", has the reasons:

- a noise is read twice, the second time twice as fine and at another speed, and the two are multiplied, so what moves never
  seems to repeat. Each particle starts at a place of its own in it (`ParticleRandom`);
- the particle's alpha is not a fade but AN EDGE THAT EATS THE SHAPE: at 1 all of it is there, toward 0 only its brightest
  parts are left;
- the blend is alpha composite: `Cover` 0 only adds light, `Cover` 1 also hides what is behind, so an effect shows on a light
  floor and many over each other do not turn white;
- the colour comes from the particle, so one material serves every damage type;
- FIRE HAS A TEMPERATURE. With `Ramp` 1 a place is black where it is coldest, then the colour's own deep shade (the colour
  times itself: orange gives a dark red), then the colour, then nearly white, and all of it cools as the particle's alpha
  falls. One flat colour was what made the first flames look like a drawing (2026-12-22);
- the shape is bent more the older it is, so a sprite that stands still still burns;
- with `Slide` 1 the alpha is not the edge but A PLACE: the shape runs through the sprite from below to above as the alpha
  falls from 1 to 0. That is a stroke: a head, and a tail behind it.

M_FX_Haze bends what is behind it and draws nothing.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

SOURCE = pathlib.Path(__file__).resolve().parents[1] / "game" / "SourceArt" / "Effects"
TEXTURES = "/Game/Effects/Textures"
MATERIALS = "/Game/Effects/Materials"

#: Each picture, and whether it repeats at its edges.
PICTURES = {"T_FX_Noise": True, "T_FX_Streaks": True, "T_FX_Flame": False, "T_FX_Soft": False, "T_FX_Ember": False,
            "T_FX_Ring": False, "T_FX_Comet": False, "T_FX_Chunk": False, "T_FX_Scorch": False,
            "T_FX_Claws": False, "T_FX_Chain": False, "T_FX_Sign": False, "T_FX_SignRing": False, "T_FX_BurntRing": True,
            "T_FX_FlameLow": False, "T_FX_Arc": False, "T_FX_ArcEdge": False, "T_FX_ArcThin": False, "T_FX_ArcLine": False}

#: M_FX_Sprite's numbers and their defaults.
SCALARS = {
    "NoiseScale": 1.0,    # how many times the first noise repeats across the sprite
    "NoiseSpeed": 0.6,    # how many repeats it slides up in a second
    "NoiseAmount": 1.0,   # 0: the shape alone, 1: the shape times the noise
    "Wobble": 0.15,       # how far the noise pushes the shape's edge sideways, in sprite widths
    "Softness": 0.25,     # how wide the edge is that eats the shape
    "Heat": 2.0,          # how much brighter the middle is than the edge
    "Cover": 0.5,         # 0 adds light only, 1 hides what is behind
    "Ramp": 0.0,          # 1: coloured by temperature
    "MainAt": 0.35,       # the temperature, 0 to 1, at which the colour itself is reached; nearly white begins 0.18 above it
    "Slide": 0.0,         # 1: the alpha moves the shape along the sprite
    "Falloff": 1.0,       # of a soft light: the higher, the more it gathers in the middle
    "Chars": 0.0,         # 1: its cool parts are dark brown and it goes out through orange and brown to black, as fire does
    "FadeNear": 25.0,     # fades within this many cm of a floor or a wall behind it
}

#: Each instance: its shape, its noise, and what differs from the defaults.
INSTANCES = {
    "MI_FX_Flame": ("T_FX_Flame", "T_FX_Noise", {"NoiseScale": 1.15, "NoiseSpeed": 1.5, "Wobble": 0.45, "Softness": 0.34,
                                                   "Heat": 3.4, "Cover": 0.95, "Ramp": 1.0, "MainAt": 0.42, "Chars": 1.0}),
    # ITS OWN COLOUR TO THE CORE, where the flame above turns white: for a dark fire, and where many flames lie over one another.
    "MI_FX_FlameDeep": ("T_FX_Flame", "T_FX_Noise", {"NoiseScale": 1.15, "NoiseSpeed": 1.5, "Wobble": 0.45, "Softness": 0.34,
                                                     "Heat": 2.0, "Cover": 0.95, "Ramp": 1.0, "MainAt": 0.8, "Chars": 1.0}),
    "MI_FX_Smoke": ("T_FX_Soft", "T_FX_Noise", {"NoiseSpeed": 0.3, "NoiseAmount": 0.7, "Wobble": 0.35, "Softness": 0.6, "Heat": 0.3,
                                                "Cover": 1.0}),
    # DUST AND NOT SMOKE: soft, lighter, and still there when it is half transparent, where the smoke's edge is eaten away.
    "MI_FX_Dust": ("T_FX_Soft", "T_FX_Noise", {"NoiseSpeed": 0.25, "NoiseAmount": 0.45, "Wobble": 0.3, "Softness": 0.5, "Heat": 1.0,
                                               "Cover": 1.0, "Falloff": 0.8}),
    "MI_FX_Glow": ("T_FX_Soft", "T_FX_Noise", {"NoiseAmount": 0.3, "Wobble": 0.0, "Softness": 1.0, "Heat": 1.0,
                                               "Cover": 0.15, "Falloff": 2.2}),
    "MI_FX_Ember": ("T_FX_Ember", "T_FX_Noise", {"NoiseAmount": 0.0, "Wobble": 0.0, "Softness": 1.0, "Heat": 4.0,
                                                 "Cover": 0.6, "FadeNear": 4.0}),
    "MI_FX_Ring": ("T_FX_Ring", "T_FX_Noise", {"NoiseScale": 1.5, "NoiseAmount": 0.7, "Wobble": 0.08, "Softness": 0.2,
                                               "Heat": 4.0, "Cover": 0.9, "Ramp": 1.0, "MainAt": 0.5, "FadeNear": 0.5}),
    "MI_FX_Slash": ("T_FX_Comet", "T_FX_Streaks", {"NoiseSpeed": 2.5, "NoiseAmount": 0.95, "Wobble": 0.2, "Softness": 0.2,
                                                   "Heat": 4.5, "Cover": 0.9, "Ramp": 1.0, "MainAt": 0.3, "Slide": 1.0,
                                                   "Chars": 1.0}),
    # A CUT'S ARC, 2026-12-30: ONE SPRITE in the plane of the cut (`arc` in `tools/generate_skill_effects.py`). The body's own colour stays to its
    # core and the noise tears its inner side; the edge is hardly torn and is pale where it is hottest. `Softness` 0.2 IS COUNTED ON: with the
    # picture's tail it says how much tail an alpha shows. Hardly any wobble, or the outer edge is not a clean part of a circle.
    "MI_FX_Arc": ("T_FX_Arc", "T_FX_Noise", {"NoiseScale": 3.0, "NoiseSpeed": 1.2, "NoiseAmount": 0.75, "Wobble": 0.004, "Softness": 0.2,
                                             "Heat": 2.6, "Cover": 0.9, "Ramp": 1.0, "MainAt": 0.55, "Chars": 1.0, "FadeNear": 8.0}),
    "MI_FX_ArcEdge": ("T_FX_ArcEdge", "T_FX_Noise", {"NoiseScale": 3.0, "NoiseSpeed": 1.2, "NoiseAmount": 0.25, "Wobble": 0.004, "Softness": 0.2,
                                                     "Heat": 4.0, "Cover": 0.6, "Ramp": 1.0, "MainAt": 0.3, "Chars": 1.0, "FadeNear": 8.0}),
    "MI_FX_ArcThin": ("T_FX_ArcThin", "T_FX_Noise", {"NoiseScale": 3.0, "NoiseSpeed": 1.2, "NoiseAmount": 0.5, "Wobble": 0.004, "Softness": 0.2,
                                                     "Heat": 2.6, "Cover": 0.9, "Ramp": 1.0, "MainAt": 0.55, "Chars": 1.0, "FadeNear": 8.0}),
    "MI_FX_ArcLine": ("T_FX_ArcLine", "T_FX_Noise", {"NoiseScale": 3.0, "NoiseSpeed": 1.2, "NoiseAmount": 0.25, "Wobble": 0.004, "Softness": 0.2,
                                                     "Heat": 4.0, "Cover": 0.6, "Ramp": 1.0, "MainAt": 0.3, "Chars": 1.0, "FadeNear": 8.0}),
    "MI_FX_Chunk": ("T_FX_Chunk", "T_FX_Noise", {"NoiseAmount": 0.0, "Wobble": 0.0, "Softness": 0.1, "Heat": 3.0,
                                                 "Cover": 1.0, "Ramp": 1.0, "MainAt": 1.1, "FadeNear": 2.0}),
    "MI_FX_Scorch": ("T_FX_Scorch", "T_FX_Noise", {"NoiseAmount": 0.4, "NoiseSpeed": 0.0, "Wobble": 0.0, "Softness": 0.3,
                                                   "Heat": 5.0, "Cover": 0.9, "Ramp": 1.0, "MainAt": 0.55, "Chars": 1.0, "FadeNear": 0.5}),
    # THE STAFF'S, 2026-12-23: three torn strokes that hang over an enemy, and links that hold one. Both stay dark at their edges.
    "MI_FX_Claws": ("T_FX_Claws", "T_FX_Noise", {"NoiseScale": 1.2, "NoiseSpeed": 0.9, "NoiseAmount": 0.55, "Wobble": 0.06, "Softness": 0.22,
                                                 "Heat": 2.4, "Cover": 0.95, "Ramp": 1.0, "MainAt": 0.55, "Chars": 1.0}),
    "MI_FX_Chain": ("T_FX_Chain", "T_FX_Noise", {"NoiseSpeed": 0.7, "NoiseAmount": 0.4, "Wobble": 0.0, "Softness": 0.15,
                                                 "Heat": 2.2, "Cover": 1.0, "Ramp": 1.0, "MainAt": 0.65, "FadeNear": 2.0}),
    # THE WAND'S, 2026-12-23: the letters of a curse. THE NOISE MAY NOT EAT A STROKE AWAY, or no letter is read.
    "MI_FX_Sign": ("T_FX_Sign", "T_FX_Noise", {"NoiseSpeed": 0.8, "NoiseAmount": 0.35, "Wobble": 0.02, "Softness": 0.2,
                                               "Heat": 2.4, "Cover": 0.95, "Ramp": 1.0, "MainAt": 0.55, "FadeNear": 2.0}),
    "MI_FX_SignRing": ("T_FX_SignRing", "T_FX_Noise", {"NoiseScale": 3.0, "NoiseSpeed": 0.8, "NoiseAmount": 0.35, "Wobble": 0.005,
                                                       "Softness": 0.2, "Heat": 2.4, "Cover": 0.95, "Ramp": 1.0, "MainAt": 0.55,
                                                       "FadeNear": 0.5}),
    # CONFLAGRATION'S, 2026-12-25. A LOW, DARK FLAME: orange in its core, dark red-brown from half its height, and its point is soot. The picture says so.
    "MI_FX_FlameLow": ("T_FX_FlameLow", "T_FX_Noise", {"NoiseScale": 1.15, "NoiseSpeed": 1.5, "Wobble": 0.45, "Softness": 0.34,
                                                       "Heat": 2.0, "Cover": 1.0, "Ramp": 1.0, "MainAt": 1.15, "Chars": 1.0}),
}

LIBRARY = unreal.MaterialEditingLibrary


def stop(why: str) -> None:
    unreal.log_error(why)
    raise SystemExit(1)


def set_and_check(thing, name: str, value) -> None:
    thing.set_editor_property(name, value)
    if thing.get_editor_property(name) != value:
        stop(f"{thing.get_name()}: {name} did not take the value {value!r}")


def create(name: str, folder: str, kind, factory):
    if unreal.EditorAssetLibrary.does_asset_exist(f"{folder}/{name}"):
        stop(f"{folder}/{name} already exists. Remove its file and run this again.")
    made = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, kind, factory)
    return made if made is not None else stop(f"Could not create {folder}/{name}")


def save(thing) -> None:
    if not unreal.EditorAssetLibrary.save_loaded_asset(thing, only_if_is_dirty=False):
        stop(f"Could not save {thing.get_path_name()}")


def there(folder: str, name: str):
    """What is built already, or None."""
    path = f"{folder}/{name}"
    return unreal.EditorAssetLibrary.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None


def import_pictures() -> dict[str, unreal.Texture2D]:
    found = {name: made for name in PICTURES if (made := there(TEXTURES, name)) is not None}
    missing = [name for name in PICTURES if name not in found]
    tasks = []
    for name in missing:
        task = unreal.AssetImportTask()
        for key, value in {"filename": str(SOURCE / f"{name}.png"), "destination_path": TEXTURES,
                           "destination_name": name, "automated": True, "save": False}.items():
            task.set_editor_property(key, value)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for name in missing:
        repeats = PICTURES[name]
        texture = unreal.EditorAssetLibrary.load_asset(f"{TEXTURES}/{name}")
        if texture is None:
            stop(f"{SOURCE / name}.png was not imported")
        edge = unreal.TextureAddress.TA_WRAP if repeats else unreal.TextureAddress.TA_CLAMP
        set_and_check(texture, "address_x", edge)
        set_and_check(texture, "address_y", edge)
        # NUMBERS AND NOT COLOURS, so the middle grey of the picture is one half in the material.
        set_and_check(texture, "srgb", False)
        set_and_check(texture, "compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        # WHOLE FROM THE START: a mesh made in code tells the engine nothing of how sharp its picture has to be, and the strip's cracks were a blur.
        set_and_check(texture, "never_stream", name == "T_FX_BurntRing")
        save(texture)
        found[name] = texture
    return found


class Graph:
    """A material's nodes, written as arithmetic. Each method answers a node and, where it matters, its output's name."""

    def __init__(self, material):
        self.material, self.count = material, 0

    def node(self, kind, **properties):
        self.count += 1
        made = LIBRARY.create_material_expression(self.material, kind, -200 * (20 - self.count // 5),
                                                  160 * (self.count % 5))
        if made is None:
            stop(f"Could not create a {kind} node")
        for name, value in properties.items():
            made.set_editor_property(name, value)
        return made

    def wire(self, source, target, to: str) -> None:
        source, out = source if isinstance(source, tuple) else (source, "")
        if not LIBRARY.connect_material_expressions(source, out, target, to):
            stop(f"Could not connect {source.get_name()} {out!r} to {target.get_name()} {to!r}")

    def two(self, kind, a, b, names=("A", "B")):
        made = self.node(kind)
        for value, name in zip((a, b), names, strict=True):
            self.wire(self.number(value) if isinstance(value, (int, float)) else value, made, name)
        return made

    def number(self, value: float):
        return self.node(unreal.MaterialExpressionConstant, r=float(value))

    def add(self, a, b):
        return self.two(unreal.MaterialExpressionAdd, a, b)

    def times(self, a, b):
        return self.two(unreal.MaterialExpressionMultiply, a, b)

    def minus(self, a, b):
        return self.two(unreal.MaterialExpressionSubtract, a, b)

    def over(self, a, b):
        return self.two(unreal.MaterialExpressionDivide, a, b)

    def pair(self, a, b):
        return self.two(unreal.MaterialExpressionAppendVector, a, b)

    def triple(self, a: float, b: float, c: float):
        return self.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(a, b, c, 1.0))

    def dot(self, a, b):
        return self.two(unreal.MaterialExpressionDotProduct, a, b)

    def held(self, value):
        """Kept between 0 and 1."""
        made = self.node(unreal.MaterialExpressionSaturate)
        self.wire(value, made, "")
        return made

    def between(self, a, b, how_far):
        made = self.two(unreal.MaterialExpressionLinearInterpolate, a, b)
        self.wire(self.number(how_far) if isinstance(how_far, (int, float)) else how_far, made, "Alpha")
        return made

    def scalar(self, name: str):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=SCALARS[name])

    def picture(self, name: str, texture, where):
        made = self.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name, texture=texture,
                         sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        self.wire(where, made, "UVs")
        return (made, "R")

    def out(self, value, where) -> None:
        value, name = value if isinstance(value, tuple) else (value, "")
        if not LIBRARY.connect_material_property(value, name, where):
            stop(f"Could not connect {value.get_name()} to {where}")


def sprite_material(pictures):
    material = create("M_FX_Sprite", MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    set_and_check(material, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    set_and_check(material, "blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    set_and_check(material, "two_sided", True)
    set_and_check(material, "used_with_niagara_sprites", True)
    g = Graph(material)
    across = g.node(unreal.MaterialExpressionTextureCoordinate)
    now = g.node(unreal.MaterialExpressionTime)
    own = g.node(unreal.MaterialExpressionParticleRandom)
    colour = g.node(unreal.MaterialExpressionParticleColor)

    # TWO COPIES OF ONE NOISE, the second twice as fine, half a step aside and slower by a fifth. Neither is near still.
    first = g.times(across, g.scalar("NoiseScale"))
    slide = g.times(now, g.scalar("NoiseSpeed"))
    one = g.picture("Noise", pictures["T_FX_Noise"],
                    g.add(first, g.pair(g.times(own, 7.31), g.add(g.times(own, 3.17), slide))))
    other = g.picture("Noise", pictures["T_FX_Noise"],
                      g.add(g.times(first, 2.0), g.pair(g.add(g.times(own, 5.93), 0.5), g.times(slide, 1.6))))
    # TIMES THREE: two middle greys multiplied are a quarter, and a flame needs gaps in it.
    noise = g.held(g.times(g.times(one, other), 3.0))

    # BENT BOTH WAYS, and three times as far at the end of its life as at the start.
    gone = g.minus(1.0, (colour, "A"))
    slides = g.scalar("Slide")
    far = g.times(g.scalar("Wobble"), g.between(g.add(1.0, g.times(gone, 2.0)), 1.0, slides))
    push = g.pair(g.times(g.minus(one, 0.5), far), g.times(g.minus(other, 0.5), far))
    # SLID ALONG: at alpha 1 the head stands at the lower end, at one half at the upper, and at 0 the tail has left.
    run = g.times(g.minus(g.times(gone, 2.0), 1.0), slides)
    shape = g.picture("Shape", pictures["T_FX_Soft"], g.add(g.add(across, push), g.pair(0.0, run)))
    body = g.times(shape, g.between(1.0, noise, g.scalar("NoiseAmount")))

    # THE EDGE THAT EATS THE SHAPE. At alpha 1 it stands below nought, so nothing is eaten; at 0 above everything. What
    # slides is eaten a little all the time, which tears its tail.
    soft = g.scalar("Softness")
    eaten = g.between(gone, 0.3, slides)
    edge = g.minus(g.times(eaten, g.add(1.0, soft)), soft)
    left = g.held(g.over(g.minus(body, edge), soft))
    near = g.node(unreal.MaterialExpressionDepthFade)
    g.wire(g.scalar("FadeNear"), near, "FadeDistance")
    ramp = g.scalar("Ramp")
    # A soft light falls off by a power, or its edge can be seen as a circle once it is bright.
    fades = g.two(unreal.MaterialExpressionPower, shape, g.scalar("Falloff"), ("Base", "Exp"))
    seen = g.times(g.times(left, g.between(fades, g.held(g.times(shape, 6.0)), ramp)), near)
    # WHAT SLIDES fades in at the sprite's lower end and out at its upper, or it is cut off square there.
    height = g.node(unreal.MaterialExpressionComponentMask, r=False, g=True, b=False, a=False)
    g.wire(across, height, "")
    ends = g.times(g.held(g.times(g.minus(1.0, height), 5.0)), g.held(g.times(height, 16.0)))
    seen = g.times(seen, g.between(1.0, ends, slides))

    own_colour = (colour, "")
    heat = g.scalar("Heat")
    plain = g.times(own_colour, g.add(0.5, g.times(g.times(body, body), heat)))
    warm = g.times(g.times(body, left), g.between(1.0, 0.2, g.between(gone, 0.0, slides)))
    main_at = g.scalar("MainAt")
    deep = g.times(g.times(own_colour, own_colour), 0.5)
    low = g.held(g.over(warm, g.times(main_at, 0.5)))
    middle = g.held(g.over(g.minus(warm, g.times(main_at, 0.5)), g.times(main_at, 0.5)))
    high = g.held(g.over(g.minus(warm, g.add(main_at, 0.18)), 0.4))
    # The colour itself gets brighter toward the white, or a large flame has flat patches in it.
    body_heat = g.held(g.over(warm, g.add(main_at, 0.3)))
    white = g.times(g.between(own_colour, g.number(1.0), 0.6), heat)
    # A FLAME THAT DIES GETS DARKER ALL THE WAY (2026-12-24). `deep` is the colour times itself, and of an orange that leaves a flat bright red,
    # which is the colour of warnings. So its cool parts are the colour made dark, with a little soot; what is white shrinks away first, and the
    # rest has lost its heat well before the last of it is eaten. What slides is as hot at its end as it was.
    chars, dies = g.scalar("Chars"), g.between(gone, 0.0, slides)
    soot = g.times(g.dot(own_colour, g.triple(0.35, 0.55, 0.1)), g.triple(0.1, 0.055, 0.03))
    deep = g.between(deep, g.add(g.times(own_colour, 0.3), soot), chars)
    high = g.times(high, g.between(1.0, g.held(g.minus(1.0, g.times(dies, 2.6))), chars))
    white = g.times(white, g.between(g.number(1.0), g.add(g.times(own_colour, 0.55), 0.45), chars))
    keeps = g.two(unreal.MaterialExpressionPower, g.held(g.minus(1.0, g.times(dies, 1.3))), g.number(1.5), ("Base", "Exp"))
    fire = g.between(g.between(g.times(deep, low), g.times(own_colour, g.between(0.5, 1.7, body_heat)), middle), white, high)
    fire = g.times(fire, g.between(1.0, keeps, chars))
    g.out(g.times(g.between(plain, fire, ramp), seen), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.times(seen, g.scalar("Cover")), unreal.MaterialProperty.MP_OPACITY)
    LIBRARY.recompile_material(material)
    save(material)
    return material


def haze_material(pictures) -> None:
    material = create("M_FX_Haze", MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    set_and_check(material, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    set_and_check(material, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    # A SHIFT ACROSS THE SCREEN. The physical mode bends by the surface's direction, and a sprite always faces the camera.
    set_and_check(material, "refraction_method", unreal.RefractionMode.RM_2D_OFFSET)
    set_and_check(material, "used_with_niagara_sprites", True)
    g = Graph(material)
    across = g.node(unreal.MaterialExpressionTextureCoordinate)
    now = g.node(unreal.MaterialExpressionTime)
    own = g.node(unreal.MaterialExpressionParticleRandom)
    colour = g.node(unreal.MaterialExpressionParticleColor)
    noise = g.picture("Noise", pictures["T_FX_Noise"],
                      g.add(across, g.pair(g.times(own, 7.31), g.times(now, 0.7))))
    shape = g.picture("Shape", pictures["T_FX_Soft"], across)
    strength = g.times(g.times(g.minus(noise, 0.5), shape), (colour, "A"))
    # At most a hundredth of the screen to each side.
    g.out(g.times(g.pair(strength, strength), 0.02), unreal.MaterialProperty.MP_REFRACTION)
    g.out(g.number(0.0), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.number(0.0), unreal.MaterialProperty.MP_OPACITY)
    LIBRARY.recompile_material(material)
    save(material)


def instances(parent, pictures) -> int:
    missing = {name: said for name, said in INSTANCES.items() if there(MATERIALS, name) is None}
    for name, (shape, noise, numbers) in missing.items():
        made = create(name, MATERIALS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        LIBRARY.set_material_instance_parent(made, parent)
        for parameter, value in {"Shape": pictures[shape], "Noise": pictures[noise]}.items():
            LIBRARY.set_material_instance_texture_parameter_value(made, parameter, value)
            if LIBRARY.get_material_instance_texture_parameter_value(made, parameter) != value:
                stop(f"{name}: {parameter} was not set")
        for parameter, value in numbers.items():
            LIBRARY.set_material_instance_scalar_parameter_value(made, parameter, value)
            if abs(LIBRARY.get_material_instance_scalar_parameter_value(made, parameter) - value) > 0.0001:
                stop(f"{name}: {parameter} was not set")
        LIBRARY.update_material_instance(made)
        save(made)
    return len(missing)


def build() -> None:
    pictures = import_pictures()
    parent = there(MATERIALS, "M_FX_Sprite") or sprite_material(pictures)
    if there(MATERIALS, "M_FX_Haze") is None:
        haze_material(pictures)
    unreal.log(f"Built {instances(parent, pictures)} of {len(INSTANCES)} instances; the rest were there already.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the effect materials raised: {error}")
        sys.exit(1)
