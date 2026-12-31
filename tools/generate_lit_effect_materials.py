"""Import the simulated effect pictures and build the material that plays them and turns their light right.

    python tools/run_editor_python.py --allow-rendering tools/generate_lit_effect_materials.py

It runs inside the editor's interpreter, after `tools/generate_effect_materials.py`. UNLIKE THAT SCRIPT IT BUILDS EVERYTHING
AGAIN each time it runs, in place: the pictures are imported over the old ones, `M_FX_Lit` is emptied and written anew, and
each instance is given this parent and these values whatever it had. So the instances that were `M_FX_Sprite`'s keep their
paths, and every effect that wears one (they hold a material by its path) changes without being made again.

THE PICTURES are the sheets of `tools/effect_sheets.py`; `tools/effect_sheet_table.py` says what a sheet is and what its two
pictures hold.

M_FX_Lit, for dust, smoke, stones and blood: what is matter and is lit by the place it is in. Unlit, alpha composite.

- A SHEET HOLDS SEVERAL SEQUENCES. A particle takes one by its own random number and keeps it, and half of them are
  mirrored. Its age picks the frame, and two neighbouring frames are blended. `Played` is the share of a sequence that a
  whole life shows. With `Still` the sheet's cells are single pictures (stones): one is taken, and nothing is blended.
- THE SUN STANDS WHERE THE DUNGEON'S STANDS, however the sprite is turned. `SunFrom` is where it stands in the camera's own
  picture (`effect_sheet_table.sun_in_the_picture`). It is brought into the sprite's own directions (the engine's
  tangent space: along the picture, down the picture, toward the eye), so it is right for a sprite that is turned, one that
  follows its speed and one that lies on the floor. Each of the four sides then counts by the square of the sun's share
  on it (`effect_sheet_table.side_weights`), which adds up to one.
- THE COLOUR COMES FROM THE PARTICLE and is what the matter is seen in: `Sun` times it on the lit side, `Sky` times it in
  its own shade. The hue of the two lights is only a part of the dungeon's (`SunColour`, `SkyColour`), because the colours
  the effects give are no bare stone's but already seen ones.
- THE PARTICLE'S ALPHA IS HOW MUCH IS LEFT. It thins all of it evenly, and opens its holes a little further (`Opens`):
  it never eats the shape away from outside at once, as `M_FX_Sprite` does. `Holds` above 1 keeps a thing whole for
  longer: a stone is all there until a third of its alpha.
- `Glow` adds the sheet's heat in the particle's colour. No sheet has heat yet; the fire's own ramp comes with its sheets.
- `Thick` (chosen when the material is compiled): the sheet's third number is no heat but HOW THICK A LIQUID IS. A place thinner than `OpaqueAt` is up
  to `1 + ThinBright` times as bright and only `ThinClear` of it is seen: light comes through a thin skin of blood, and so does the floor. Seven
  sums more for blood, and nothing for the rest (`effect_sheets.thin_as_the_material_does` is the same arithmetic).
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import effect_sheet_table as table  # noqa: E402
import generate_effect_materials as fx  # noqa: E402

LIBRARY = unreal.MaterialEditingLibrary
MASTER = "M_FX_Lit"

#: M_FX_Lit's numbers and their defaults.
SCALARS = {
    "Across": 8.0,     # cells along one side of the sheet
    "Frames": 16.0,    # pictures of one sequence
    "Variants": 4.0,   # sequences in the sheet, of which a particle takes one by its own random number
    "First": 0.0,      # the first sequence it may take: with `Variants` 1 every particle shows this one
    "Played": 1.0,     # the share of a sequence that a whole life shows
    "Mirrors": 1.0,    # 1: half of the particles show their picture mirrored
    "Sun": 0.96,       # the lit side, in the particle's colour
    "Sky": 0.4,        # the sky's light, which is all the shaded side has
    "Steep": 1.0,      # above 1: the sun's light falls off faster toward the shaded side
    "Opens": 0.35,     # how far a falling alpha opens the holes, of the coverage
    "Holds": 1.0,      # above 1: all of it is there until the alpha is below one in so many
    "Cover": 1.0,      # 1 hides what is behind as much as it covers
    "Glow": 0.0,       # how brightly the sheet's heat shines
    "ThinBright": 0.0, # with `Thick`: by how much a place of no thickness is brighter than a thick one
    "ThinClear": 1.0,  # with `Thick`: how much of a covered place of no thickness is still seen
    "OpaqueAt": 0.3,   # with `Thick`: the stored thickness from which a place is as thick ones are
    "FadeNear": 25.0,  # fades within this many cm of a floor or a wall behind it
}


SUN_RIGHT, SUN_UP, SUN_TOWARD = table.sun_in_the_picture()
#: In the camera's own directions as the engine counts them: to the right, up, INTO the picture.
VECTORS = {
    "SunFrom": (round(SUN_RIGHT, 4), round(SUN_UP, 4), round(-SUN_TOWARD, 4)),
    "SunColour": table.SUN_HUE,
    "SkyColour": table.SKY_HUE,
}

#: WHAT THE TWO LIGHTS ARE SET BY. The rule (2026-12-30): at a cloud's strongest moment, where it covers more than 60%, its brightest twentieth is at 145 to 155
#: of 255 on the dungeon's floor and its darkest at 85 to 95. In the pictures of that day an unlit sprite of 0.061 was seen at 90 and one of 0.122 at 130
#: (`tools/tests/test_general_effects.py`), so what a material gives is seen about 1.75 times as light. For dust in the middle of its colours (0.16) the
#: sheets then ask for: the puff `Sun` 0.96, `Sky` 0.4, `Steep` 1 (89 and 149); the burst `Sun` 0.95, `Sky` 0.3, `Steep` 3 (its own light differs by too
#: little between its sides). `tools/effect_sheets.py measure` prints these. NOT YET SEEN IN THE GAME: the first pictures say whether 1.75 holds.
#: Each instance: its sheet, and what differs from the defaults. `Across`, `Frames`, `Variants` and `Still` come from the sheet.
INSTANCES = {
    # DUST in the colour its effect gives it: a lit side and a shaded one. The first three kept their paths (2026-12-30).
    "MI_FX_Dust": ("Puff", {"Played": 0.8}),
    # SMOKE OF A FIRE STAYS DARK: less of both lights, and its holes open further.
    "MI_FX_Smoke": ("Puff", {"Played": 0.85, "Sun": 0.55, "Sky": 0.25, "Opens": 0.5}),
    # DEATH'S DUST: soft and grey, and what is behind it shows through a little.
    "MI_Death_Dust": ("Puff", {"Played": 0.8, "Sun": 0.85, "Sky": 0.4, "Opens": 0.25, "Cover": 0.8}),
    # A BROKEN STONE IN ITS OWN COLOUR. `M_FX_Sprite` never let a chip leave its darkest shade: they were black dots. THE SUN 0.85 AND THE SKY 0.33 since
    # the game's first pictures of it (2026-12-30): with 1.3 and 0.7 a stone's lit side was half again as light as the colour it was told and its shaded
    # side a third of it, so stones stood pale over the floor they came out of. Now the lit side is 0.8 of the colour and the shaded side 0.15, which
    # for a stone told the floor's own colour is seen at about 100 and about 42 of 255 (the coordinating session: at most 105, and 40 to 50).
    "MI_FX_Chunk": ("Stones", {"Sun": 0.85, "Sky": 0.33, "Opens": 0.0, "Holds": 3.0, "FadeNear": 2.0}),
    # ONE LUMP THAT IS MADE ANEW MANY TIMES A SECOND as it flies (the Mortar's pitch), or that is three emitters' pictures of one thing (the stones it
    # breaks into): always the same stone, the seventh, a blunt block. A chip would take another stone at each birth and flicker.
    "MI_FX_Lump": ("Stones", {"Variants": 1.0, "First": 6.0, "Mirrors": 0.0, "Sun": 0.85, "Sky": 0.33, "Opens": 0.0, "Holds": 3.0, "FadeNear": 2.0}),
    # A CHIP OF BONE, PLASTER OR RIME. Death's scripts tell these colours up to 0.70, for a picture that showed about a seventh of them; a broken stone's lit
    # side shows all of its light. So this one is given a third of the stone's light: the palest bone's lit side is then seen near 200 of 255 and not white,
    # and its shaded side near 115. Their colours stay as they are told.
    "MI_Death_Chip": ("Stones", {"Sun": 0.45, "Sky": 0.27, "Opens": 0.0, "Holds": 3.0, "FadeNear": 2.0}),
    # ONE SPLINTER OF BONE THAT FLIES is made anew forty times a second (the Wand's, the Skeletal Mage's), and each birth would take another of the sixteen
    # stones: it would flicker. This one is always the same stone, the second, which is long and pointed at both ends, and never mirrored.
    "MI_Death_Bone": ("Stones", {"Variants": 1.0, "First": 1.0, "Mirrors": 0.0, "Sun": 0.45, "Sky": 0.27, "Opens": 0.0, "Holds": 3.0, "FadeNear": 2.0}),
    # WHAT A BLUNT BLOW THROWS OUT OF A STONE FLOOR, whole, as one sprite THAT LIES LEVEL a shin's height above the floor (`flat` in an emitter, 30 to 40
    # cm up), so that it hides the feet of whoever stands in it and fades softly where it meets them: a sprite that faces the camera is under the floor
    # with its lower half. It may be turned any way there; the light is worked out again. Never two of one variant within 3 m.
    "MI_FX_Burst": ("Burst", {"Played": 0.9, "Sun": 0.95, "Sky": 0.3, "Steep": 3.0, "FadeNear": 30.0}),
    # THE WAVE OF DUST THAT A BLOW ON THE GROUND DRIVES OUTWARD ALONG THE FLOOR, one sprite that lies level as the burst does and is lit as it is
    # (`wave` in `generate_skill_effects.py`). Either of the two full ones, turned any way; and the one of 120 degrees, the sheet's third, which
    # points up its picture. THE ONLY SEQUENCES OF WHICH AN INSTANCE TAKES FEWER THAN THE SHEET HOLDS: a full wave must never be drawn where an arc is asked for.
    "MI_FX_Wave": ("Wave", {"Variants": 2.0, "Sun": 0.95, "Sky": 0.3, "Steep": 3.0, "FadeNear": 30.0}),
    # THE VEIL: one thin, low sheet of dust, closed all round (`veil` in `generate_skill_effects.py`), which lies level a hand over the floor. It has
    # no shaded side as a cloud has: its lightest twentieth is seen at 142 of 255 and its darkest at 132, for dust in the middle of its colours.
    # WHAT A SCYTHE DRAGS OFF THE FLOOR: one sprite that lies level, the user at its pivot, never mirrored: the blade comes from the right.
    "MI_Death_Drag": ("Drag", {"Mirrors": 0.0, "Sun": 0.95, "Sky": 0.3, "FadeNear": 20.0}),
    # THICK BLOOD THROWN OUT OF A BODY BY A BLOW (a liquid simulation), flying toward its picture's top: on a sprite that follows its speed (`along`),
    # which lives 0.53 to 0.59 s (the sheet shows 0.58 s). Never mirrored. `Sun` 1.1 and `Sky` 0.85 (the coordinating session, 2026-12-31): with the
    # colour its emitters give it, its shaded side is seen at about (64, 5, 4) of 255, its lit side at (104, 12, 8) and the wet light on it at most at
    # (116, 15, 10); never black. A thin skin is up to 1.9 times as bright and covers down to 35%.
    "MI_War_Spray": ("Blood", {"Played": 0.95, "Mirrors": 0.0, "Sun": 1.1, "Sky": 0.85, "Opens": 0.15, "FadeNear": 4.0, "ThinBright": 0.9, "ThinClear": 0.35}),
}


class Lit(fx.Graph):
    """`generate_effect_materials.Graph` with this material's own numbers and pictures."""

    def scalar(self, name: str):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=SCALARS[name])

    def vector(self, name: str):
        return self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*VECTORS[name], 1.0))

    def one(self, kind, value):
        """A node with one input."""
        made = self.node(kind)
        self.wire(value, made, "")
        return made

    def floor(self, value):
        return self.one(unreal.MaterialExpressionFloor, value)

    def part(self, value, r=False, g=False, b=False, a=False):
        made = self.node(unreal.MaterialExpressionComponentMask, r=r, g=g, b=b, a=a)
        self.wire(value, made, "")
        return made

    def most(self, a, b):
        return self.two(unreal.MaterialExpressionMax, a, b)

    def least(self, a, b):
        return self.two(unreal.MaterialExpressionMin, a, b)

    def sheet(self, name: str, texture, where):
        made = self.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name, texture=texture,
                         sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        self.wire(where, made, "UVs")
        return made

    def either(self, name: str, default: bool, when_true, when_false):
        """A choice that is made when the material is compiled: the side not taken costs nothing."""
        made = self.node(unreal.MaterialExpressionStaticSwitchParameter, parameter_name=name, default_value=default)
        self.wire(when_true, made, "True")
        self.wire(when_false, made, "False")
        return made


#: Pictures of `M_FX_Sprite` that `tools/generate_effect_textures.py` draws otherwise than it did. That script's own importer leaves a
#: picture alone that has a file, so they are brought in again here: the spark, whose core is twice as wide since 2026-12-30.
DRAWN_AGAIN = ("T_FX_Ember",)


def import_sheets() -> dict[str, unreal.Texture2D]:
    """Both pictures of every sheet, over what was there. Numbers and not colours, eight bits kept as well as a card can (BC7)."""
    names = [f"T_FX_Seq_{sheet}_{which}" for sheet in table.SHEETS for which in ("Sides", "Body")]
    tasks = []
    for name in (*names, *DRAWN_AGAIN):
        if not (fx.SOURCE / f"{name}.png").is_file():
            fx.stop(f"{fx.SOURCE / name}.png is not there: tools/effect_sheets.py pack makes it")
        task = unreal.AssetImportTask()
        for key, value in {"filename": str(fx.SOURCE / f"{name}.png"), "destination_path": fx.TEXTURES, "destination_name": name,
                           "automated": True, "replace_existing": True, "save": False}.items():
            task.set_editor_property(key, value)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    found = {}
    for name in names:
        texture = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{name}")
        if texture is None:
            fx.stop(f"{fx.SOURCE / name}.png was not imported")
        fx.set_and_check(texture, "address_x", unreal.TextureAddress.TA_CLAMP)
        fx.set_and_check(texture, "address_y", unreal.TextureAddress.TA_CLAMP)
        fx.set_and_check(texture, "srgb", False)
        fx.set_and_check(texture, "compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        # ALL OF IT IS THERE FROM THE FIRST BLOW: a streamed picture begins as 64 x 64 points, and a sheet of 64 cells is mush until the rest has come in.
        fx.set_and_check(texture, "never_stream", True)
        fx.save(texture)
        found[name] = texture
    for name in DRAWN_AGAIN:
        texture = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{name}")
        if texture is None:
            fx.stop(f"{fx.SOURCE / name}.png was not imported")
        fx.set_and_check(texture, "address_x", unreal.TextureAddress.TA_CLAMP)
        fx.set_and_check(texture, "address_y", unreal.TextureAddress.TA_CLAMP)
        fx.set_and_check(texture, "srgb", False)
        fx.set_and_check(texture, "compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        fx.save(texture)
    return found


def lit_material(sheets):
    material = fx.there(fx.MATERIALS, MASTER)
    if material is None:
        material = fx.create(MASTER, fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    else:
        LIBRARY.delete_all_material_expressions(material)
    fx.set_and_check(material, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    fx.set_and_check(material, "blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    fx.set_and_check(material, "two_sided", True)
    fx.set_and_check(material, "used_with_niagara_sprites", True)
    g = Lit(material)
    across = g.node(unreal.MaterialExpressionTextureCoordinate)
    own = g.node(unreal.MaterialExpressionParticleRandom)
    colour = g.node(unreal.MaterialExpressionParticleColor)
    age = g.node(unreal.MaterialExpressionParticleRelativeTime)
    cells, frames = g.scalar("Across"), g.scalar("Frames")

    # WHICH SEQUENCE, and whether mirrored: two numbers out of the particle's one.
    variant = g.add(g.floor(g.times(g.times(own, g.scalar("Variants")), 0.9999)), g.scalar("First"))
    mirrored = g.times(g.floor(g.times(g.one(unreal.MaterialExpressionFrac, g.times(own, 7.31)), 1.9999)), g.scalar("Mirrors"))
    along, down = g.part(across, r=True), g.part(across, g=True)
    inside = g.pair(g.between(along, g.minus(1.0, along), mirrored), down)

    def cell(number):
        """Where the cell with this number lies in the sheet, counted row by row from the upper left."""
        row = g.floor(g.over(g.add(number, 0.5), cells))
        return g.over(g.add(g.pair(g.minus(number, g.times(row, cells)), row), inside), cells)

    # WHICH FRAME. The last one has no neighbour after it and is blended with itself.
    at = g.times(g.times(g.held(age), g.scalar("Played")), g.minus(frames, 1.0))
    first = g.floor(at)
    share = g.minus(at, first)
    base = g.times(variant, frames)
    here, next_one = cell(g.add(base, first)), cell(g.add(base, g.least(g.add(first, 1.0), g.minus(frames, 1.0))))
    sides, body = (g.either("Still", False, (g.sheet(name, sheets[f"T_FX_Seq_Puff_{name}"], cell(variant)), out),
                            g.between((g.sheet(name, sheets[f"T_FX_Seq_Puff_{name}"], here), out),
                                      (g.sheet(name, sheets[f"T_FX_Seq_Puff_{name}"], next_one), out), share))
                   for name, out in (("Sides", "RGBA"), ("Body", "RGB")))

    # WHERE THE SUN STANDS IN THE SPRITE'S OWN PICTURE: along it, and DOWN it, which is turned round to up.
    sun = g.node(unreal.MaterialExpressionTransform, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_VIEW,
                 transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_TANGENT)
    g.wire(g.vector("SunFrom"), sun, "")
    right = g.times(g.part(sun, r=True), g.minus(1.0, g.times(mirrored, 2.0)))
    up = g.times(g.part(sun, g=True), -1.0)
    long = g.add(g.add(g.times(right, right), g.times(up, up)), 0.0001)

    def counts(value):
        """The square of the sun's share on one side."""
        on_it = g.most(value, 0.0)
        return g.over(g.times(on_it, on_it), long)

    weights = g.pair(g.pair(counts(right), counts(up)), g.pair(counts(g.times(right, -1.0)), counts(g.times(up, -1.0))))
    lit = g.dot(sides, weights)
    sky, cover, heat = g.part(body, r=True), g.part(body, g=True), g.part(body, b=True)

    # HOW MUCH IS LEFT: thinner all over, and its holes a little wider.
    left = g.held((colour, "A"))
    hole = g.times(g.minus(1.0, left), g.scalar("Opens"))
    kept = g.times(g.held(g.over(g.minus(cover, hole), g.minus(1.0, hole))), g.held(g.times(left, g.scalar("Holds"))))
    near = g.node(unreal.MaterialExpressionDepthFade)
    g.wire(g.scalar("FadeNear"), near, "FadeDistance")
    # THE LIGHTS ARE STORED MULTIPLIED BY THE COVERAGE. Taken out of it again, the sun's can be made steeper (`Steep`): a low cloud seen from above is lit
    # nearly alike all over, and only a steeper curve shows its folds. What is left of the coverage is then what is seen of the light.
    there = g.most(cover, 0.0001)
    sunlit = g.two(unreal.MaterialExpressionPower, g.least(g.over(lit, there), 1.5), g.scalar("Steep"), ("Base", "Exponent"))
    light = g.add(g.times(g.times(g.vector("SunColour"), g.scalar("Sun")), sunlit), g.times(g.times(g.vector("SkyColour"), g.scalar("Sky")), g.over(sky, there)))
    # THE THIRD NUMBER IS HEAT, OR HOW THICK A LIQUID IS (`Thick`). Heat is added. A thin place of a liquid is brighter, and less of it is kept.
    full = g.held(g.over(g.held(g.over(heat, there)), g.scalar("OpaqueAt")))
    full = g.times(g.times(full, full), g.minus(3.0, g.times(full, 2.0)))
    thin = g.minus(1.0, full)
    light = g.either("Thick", False, g.times(light, g.add(g.times(thin, g.scalar("ThinBright")), 1.0)), g.add(light, g.times(g.over(heat, there), g.scalar("Glow"))))
    kept = g.either("Thick", False, g.times(kept, g.between(g.scalar("ThinClear"), 1.0, full)), kept)
    g.out(g.times(g.times((colour, ""), light), g.times(kept, near)), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.times(g.times(kept, near), g.scalar("Cover")), unreal.MaterialProperty.MP_OPACITY)
    # WHAT THE COMPILER COMPLAINED OF comes back as a list, and an empty one means it compiled (`MaterialEditingLibrary.h`). A graph that does not compile
    # is drawn as the grey default material on every dust cloud of the game, and saving it would hide that until somebody looks.
    complaints = list(LIBRARY.recompile_material(material) or [])
    if complaints:
        fx.stop(f"{MASTER} does not compile: {' | '.join(str(one) for one in complaints)}")
    fx.save(material)
    return material


def instance(name: str, parent, sheets) -> None:
    """The instance with this parent and these values, whatever it was before."""
    sheet_name, numbers = INSTANCES[name]
    sheet = table.SHEETS[sheet_name]
    made = fx.there(fx.MATERIALS, name)
    if made is None:
        made = fx.create(name, fx.MATERIALS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    else:
        LIBRARY.clear_all_material_instance_parameters(made)
    LIBRARY.set_material_instance_parent(made, parent)
    for parameter in ("Sides", "Body"):
        texture = sheets[f"T_FX_Seq_{sheet_name}_{parameter}"]
        LIBRARY.set_material_instance_texture_parameter_value(made, parameter, texture)
        if LIBRARY.get_material_instance_texture_parameter_value(made, parameter) != texture:
            fx.stop(f"{name}: {parameter} was not set")
    values = {"Across": float(sheet["across"]), "Frames": float(sheet["frames"]), "Variants": float(sheet["variants"])} | numbers
    for parameter, value in values.items():
        LIBRARY.set_material_instance_scalar_parameter_value(made, parameter, value)
        if abs(LIBRARY.get_material_instance_scalar_parameter_value(made, parameter) - value) > 0.0001:
            fx.stop(f"{name}: {parameter} was not set")
    for switch, on in (("Still", sheet["frames"] == 1), ("Thick", bool(sheet.get("thick")))):
        LIBRARY.set_material_instance_static_switch_parameter_value(made, switch, on)
        if LIBRARY.get_material_instance_static_switch_parameter_value(made, switch) != on:
            fx.stop(f"{name}: {switch} was not set")
    LIBRARY.update_material_instance(made)
    fx.save(made)


def build() -> None:
    sheets = import_sheets()
    parent = lit_material(sheets)
    for name in INSTANCES:
        instance(name, parent, sheets)
    unreal.log(f"Built {MASTER}, {len(sheets)} pictures and {len(INSTANCES)} instances.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the lit effect materials raised: {error}")
        sys.exit(1)
