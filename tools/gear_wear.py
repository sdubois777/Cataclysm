"""HOW WORN A PIECE OF GEAR IS, as nodes of the two parents of all gear, `M_Gear_Soft` and `M_Gear_Solid` (`generate_player_clothes.soft`,
`generate_player_gear.solid`).

The owner, 2026-12-31: "Could we "paint" items based on their quality? So like an everyday whatever could be beat up and rusty/chipped while a masterful
could be pristine and shiny with minimal damage". So a look's Color, Normal and Masks are the CLEAN piece, and one more picture says how
early each place of it wears:
  `Wear`       red = rubbed bare (edges, touch), green = dirty (hollows, hem), blue = rusted (metal) or cracked and dry (leather, cloth),
               alpha = where NO gold lies (a picture without an alpha has none). A place is worn where its number is above the condition, and wholly so three tenths above it.
  `Condition`  0 beaten to 1 pristine; 0.6 until the game sets it by an item's quality. NOTHING IN THE GAME SETS IT YET.
  `Bare`       what shows where a place is rubbed: its colour, and in the alpha what is added to the roughness there
  `Beaten`     how much of its light each colour of the piece keeps at condition 0 (1, 1, 1: all of it, as before there was this step)
  `Faded`      what its CLEAN colour comes back as, and in the alpha in which share of it, at condition 0 (alpha 0: none of it)
               Both fade in from 0.6 down to 0 and are nothing above: without them beaten iron is white and orange, and pale wool black.
  `Worn`       a static switch, OFF in the parents and on in the instance of a piece that has a `Wear` picture

A PIECE WITHOUT A `Wear` PICTURE (the iron set, the linen) IS DRAWN AS BEFORE, WHATEVER THE CONDITION: with the switch off none of this is compiled.
The same steps and numbers as `tools/models/real_surfaces.py` lays on in Blender, where the looks were judged; that has the material's own
height to break an edge with, and here the picture has it already.
"""

from __future__ import annotations

WEAR, CONDITION, BARE, WORN, BEATEN, FADED = "Wear", "Condition", "Bare", "Worn", "Beaten", "Faded"
STARTS = 0.6                     # the condition of everything until the game sets it
OVER = 0.3                       # a place is wholly worn this far above the condition
DIRT = (0.020, 0.015, 0.011)
RUST = (0.115, 0.047, 0.020)
#: `Bare` where a look names none: leather, and steel.
NEGLECT = {BEATEN: (1.0, 1.0, 1.0, 1.0), FADED: (1.0, 1.0, 1.0, 0.0)}       # of every look that names none: nothing changes
BARES = {True: (0.24, 0.15, 0.09, -0.16), False: (0.55, 0.54, 0.52, 0.0)}


def wear_of(told: dict) -> dict:
    """{a look's name: its `Wear` picture} of a gear page: named beside a place's other pictures, or under `wear`."""
    page = told["wear"] if isinstance(told.get("wear"), dict) else {}
    places = [place for mesh in told["meshes"].values() for place in mesh.get("places", [])]
    found = {place.get("look"): place.get("pictures", {}).get(WEAR) or page.get(place.get("look")) for place in places}
    return {look: picture for look, picture in found.items() if picture}


def lacks(fx, look) -> list:
    """What a parent made before this lacks of it: then its nodes are made anew."""
    library = fx.LIBRARY
    have = {str(name) for names in (library.get_texture_parameter_names(look), library.get_scalar_parameter_names(look), library.get_vector_parameter_names(look),
                                    library.get_static_switch_parameter_names(look)) for name in names}
    return [f"the parameter {name}" for name in (WEAR, CONDITION, BARE, WORN, BEATEN, FADED) if name not in have]


def laid_on(g, first, soft: bool, colour, rough, metal) -> tuple:
    """(colour, roughness, metal) with the wear laid on where `Worn` is on. `g`: the graph of `generate_effect_materials`; `first`: any picture of numbers,
    which `Wear` reads where no instance names one (never drawn)."""
    import unreal

    def node(kind, **properties):
        return g.node(getattr(unreal, f"MaterialExpression{kind}"), **properties)

    seen = node("TextureSampleParameter2D", parameter_name=WEAR, texture=first, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    state = node("ScalarParameter", parameter_name=CONDITION, default_value=STARTS)
    bare = node("VectorParameter", parameter_name=BARE, default_value=unreal.LinearColor(*BARES[soft]))

    def step(value, low, over: float):
        """Nothing at `low`, all at `low` + `over`, softly between."""
        t = g.held(g.over(g.minus(value, low), over))
        return g.times(g.times(t, t), g.minus(3.0, g.times(t, 2.0)))

    rubbed, dirty, broken = (step((seen, channel), state, OVER) for channel in "RGB")
    polish = g.times(step(state, 0.5, 0.5), 0.12)
    if soft:
        new = g.between(colour, bare, g.times(rubbed, 0.7))
        new = g.times(new, g.minus(1.0, g.times(broken, 0.55)))
        dull = g.add(rough, g.add(g.times(rubbed, (bare, "A")), g.times(broken, 0.12)))
        gone = g.times(g.minus(1.0, (seen, "A")), g.held(g.add(rubbed, broken)))           # gold thread that is rubbed through or broken is gone
        shine = g.times(metal, g.minus(1.0, gone))
    else:
        new = g.between(g.between(colour, bare, g.times(rubbed, 0.6)), g.triple(*RUST), broken)
        dull = g.between(g.between(rough, 0.28, g.times(rubbed, 0.7)), 0.92, broken)
        shine = g.times(g.times(metal, g.minus(1.0, broken)), g.minus(1.0, g.times(dirty, 0.8)))
    new, dull = g.between(new, g.triple(*DIRT), g.times(dirty, 0.75)), g.between(dull, 0.93, g.times(dirty, 0.75))
    if soft:                                     # a neglected hide or cloth is dry: greyer and duller all over, nothing of it from 0.6 on
        dry = g.minus(1.0, step(state, 0.0, 0.6))
        grey = g.times(g.dot(new, g.triple(0.2126, 0.7152, 0.0722)), g.triple(1.0, 0.95, 0.88))
        new, dull = g.between(new, grey, g.times(dry, 0.4)), g.add(dull, g.times(dry, 0.1))
    old = g.minus(1.0, step(state, 0.0, 0.6))
    beaten, faded = (node("VectorParameter", parameter_name=name, default_value=unreal.LinearColor(*NEGLECT[name])) for name in (BEATEN, FADED))
    new = g.times(new, g.between(g.triple(1.0, 1.0, 1.0), beaten, old))
    new = g.between(new, g.times(colour, faded), g.times(old, (faded, "A")))
    dull = g.held(g.minus(dull, polish))

    def switched(worn, clean):
        made = node("StaticSwitchParameter", parameter_name=WORN, default_value=False)
        g.wire(worn, made, "True")
        g.wire(clean, made, "False")
        return made

    return switched(new, colour), switched(dull, rough), switched(shine, metal)


def put_on(fx, one, picture, bare=None, neglect=None) -> None:
    """Gives a piece's look its `Wear` picture, its `Bare`, its `Beaten` and `Faded` ({name: four numbers}) and the switch, and reads each back."""
    import unreal

    library, name = fx.LIBRARY, one.get_name()
    library.set_material_instance_static_switch_parameter_value(one, WORN, True)
    if not library.get_material_instance_static_switch_parameter_value(one, WORN):
        fx.stop(f"GEAR WEAR: {name} did not take the switch {WORN}")
    library.set_material_instance_texture_parameter_value(one, WEAR, picture)
    if library.get_material_instance_texture_parameter_value(one, WEAR) != picture:
        fx.stop(f"GEAR WEAR: {name} did not take its picture {WEAR}")
    for vector, value in {**({} if bare is None else {BARE: bare}), **(neglect or {})}.items():
        library.set_material_instance_vector_parameter_value(one, vector, unreal.LinearColor(*value))
        took = library.get_material_instance_vector_parameter_value(one, vector)
        if max(abs(a - b) for a, b in zip((took.r, took.g, took.b, took.a), value, strict=True)) > 0.0005:
            fx.stop(f"GEAR WEAR: {name} did not take its {vector}: it has {took}")
