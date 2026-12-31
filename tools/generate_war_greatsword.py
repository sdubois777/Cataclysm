"""Build what War's Greatsword leaves in the air and on the floor: fifteen effects of steel, dust, torn earth, blood and one chain (`SYSTEMS`), and six
materials (`SURFACES`). In the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_war_greatsword.py     # again until its last line says nothing is left

It runs after `generate_war_effects.py`, `generate_war_signs.py` and `generate_war_heavy.py`, whose materials, pictures
and words it uses, and makes no picture and no model. It builds what has no file: to build one anew, remove its `.uasset` and run it again.

NOTHING HERE GLOWS (`docs/Skill_Looks.md`, "War"), and none of it lays a floor. The slabs, the ring that is ripped open and the split are stones and pictures
of the ground (`ACataclysmGroundLook`), the banner and the sword are models (`CataclysmWarGreatswordLooks.cpp`).

HOW LARGE EACH IS: `_Long`, `_Sentence`, `_Neck_Bar` and `_Chain` run along their own X or reach round their middle, 250, 400, 800 and 1000 cm; `_Decree` and
`_Cleft` reach 800 and 400 cm from their middle, `_Banner_Dust` and `_Cloth_Dust` 1000 and 500; `_Point_Drags` and `_Gash` are made for a body 180 cm high.
`CataclysmSkillVisualsWarGreatsword.cpp` holds these sizes.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_skill_effects as effects  # noqa: E402
import generate_war_effects as war  # noqa: E402
import generate_war_heavy as heavy  # noqa: E402
import generate_war_signs as signs  # noqa: E402
import war_lying_cloth as lying  # noqa: E402

ALONG, EASE, NUMBER, OUT, ROUND, S, THICK = effects.ALONG, effects.EASE, effects.NUMBER, effects.OUT, effects.ROUND, effects.S, effects.THICK
on_the_floor, rising, torn = effects.on_the_floor, effects.rising, effects.torn
CHIP, DUST, EARTH, FADES, STEEL = war.CHIP, war.DUST, war.EARTH, war.FADES, war.STEEL
crumbs, drops, dust, glint, sparks, ON = war.crumbs, war.drops, war.dust, war.glint, war.sparks, war.ON
PALE, kick, splinters = heavy.PALE, heavy.kick, heavy.splinters

#: THE NECK OF WHO STANDS UPRIGHT, over the floor, however far the blow reaches: 150 cm. A blow is drawn from the middle of a body, 96 cm up.
NECK_CM = 150.0
AT_THE_NECK = f"float3(0.0, 0.0, {NECK_CM - 96.0} / {S})"
#: To one side of the split and to the other by turns, more or less straight away from it.
SIDE = f"(4.0 * frac({NUMBER} * 0.5) - 1.0)"
#: Where one of fifteen pictures on each side lies along the crack, -1 to 1, in uneven steps.
HERE = f"((fmod(floor({NUMBER} * 0.5), 15.0) + 0.1 + 0.8 * frac({NUMBER} * 0.6180340)) / 7.5 - 1.0)"
#: THICKER HERE AND THINNER THERE, so that what rolls out is no even ring.
UNEVEN = f"(0.62 + 0.38 * sin({ROUND} * 3.0 + 1.3) * sin({ROUND} * 2.0))"

#: EARTH THAT ONE SEES AGAINST THE DARK FLOOR: the shared one was black there (the films of 2026-12-26).
BROWN = "lerp(float3(0.105, 0.078, 0.052), float3(0.290, 0.225, 0.155), rand(1.0))"
#: A CLOD IS SEEN IN THE COLOUR IT IS TOLD since 2026-12-30 (`MI_FX_Chunk` is a broken stone lit from four sides; before, its picture never reached its
#: own colour, and a clod was told up to (0.52, 0.61, 0.74) to be seen at all: with the new material those are pale blue clods). No part above about 0.22.
CLOD = f"({BROWN} * 0.74)"
#: ONE HARD GLINT is a line and no ball of light.
HARD = {"tall": (13.0, 13.0)}

LINKS = 44.0
LINK = f"((fmod({NUMBER}, {LINKS}) + 0.5) / {LINKS})"
#: IT SAGS WHILE IT IS SLACK and is a straight line as it pulls: `User.Strength`.
SAG = "-90.0 * 4.0 * {a} * (1.0 - {a}) * (1.0 - User.Strength)"


def at_the_neck(emitters: dict) -> dict:
    return {name: spec | {"at": f"{spec['at']} + {AT_THE_NECK}"} for name, spec in emitters.items()}


def jumps(reach: float, tufts: int) -> dict:
    """THE WHOLE FLOOR JUMPS ONCE, as a drum's skin does: one low, thin film of dust over all of it, knee-high, and gone within a second. No ring, and nothing runs outward."""
    # IT WAS FIVE THICK, PALE CLOUDS TO A TUFT, and on the game's floor those were white clouds in a sky, seen from above (2026-12-31). THIN, LOW AND WIDE
    # PICTURES NOW, in the floor's own hue, evenly over the circle, each a little out of its place, begun at its own moment, half over the next.
    many = round(tufts * 1.5)
    nth = f"fmod({NUMBER}, {many}.0)"
    lot = f"frac({NUMBER} * 0.7548777)"
    turn = f"({nth} * 2.399963 + 0.5 * sin({nth} * 12.9))"
    at = f"float3(cos({turn}), sin({turn}), 0.0) * ({reach * 0.9:.1f} * sqrt(({nth} + 0.5) / {many}.0)) + "
    return {
        "Kick": kick(250, 90, on_the_floor("26.0")),
        "Film": {"material": "MI_FX_Dust", "burst": many, "life": (0.6, 0.8), "wide": (220, 320), "tall": (110, 160), "at": at + on_the_floor("24.0"),
                 "speed": f"{OUT} * rand(24.0) + float3(0.0, 0.0, 40.0 + 50.0 * {lot})", "falls": -120, "drag": 1.0, "tilt": 40, "colour": DUST,
                 "alpha": f"(Particles.Age < frac({NUMBER} * 0.37) * 0.08 ? 0.0 : 0.22 + 0.12 * {lot}) * (1.0 - {{age}} * {{age}})", "grow": f"0.6 + 0.5 * {EASE}", "behind": True},
        "Grit": crumbs(3 * tufts, f"{OUT} * ({reach * 0.96:.1f} * sqrt(rand(1.0))) + " + on_the_floor("4.0"), f"{OUT} * rand(30.0) + float3(0.0, 0.0, 130.0 + rand(170.0))", CLOD, (4, 11)),
    }


def broad_arc(reach: float, half: float, run: float, deep: float, count: int, long: float) -> dict:
    """A blade seen as it goes round: a band as wide as the blade is long, dull, with a harder outer edge and the streaks its flat leaves. Each place of it stays for a
    fifth of a second, so that it is seen in ten frames and not in two. IT IS LIT BY NOTHING, so its greys are darker than steel's own: at those it was white
    paint (films of 2026-12-26)."""
    share, turn = effects.swept(count, half)

    def band(at: float, wide: float, colour: str, stays: float, strong: float, **more) -> dict:
        since = f"(Particles.Age - {share} * {run})"
        # WHOLE FOR THE FIRST HALF of its time and then quickly gone.
        return effects.sweep(at, half, run, stays, wide, colour, count) | {
            "material": STEEL, "tall": (long, long), "alpha": f"({since} < 0.0 ? 0.0 : 1.0) * {strong} * saturate(2.0 * (1.0 - {since} / {stays})) * (1.0 - 0.1 * {{age}})"} | more

    streaks = {f"Streak{n}": band(reach - deep * at, wide, f"{war.IRON} * {bright}", stays, 0.9)
               for n, (at, wide, bright, stays) in enumerate(((0.21, 5.0, 0.34, 0.17), (0.46, 7.0, 0.24, 0.15), (0.74, 4.0, 0.28, 0.13)), 1)}
    return {"Outer": band(reach - deep * 0.28, deep * 0.95, "float3(0.082, 0.088, 0.098)", 0.18, 0.80, behind=True),
            "Inner": band(reach - deep * 0.70, deep * 0.95, "float3(0.050, 0.054, 0.061)", 0.15, 0.62, behind=True),
            **streaks, "Edge": band(reach, 9.0, f"{war.IRON} * 0.75", 0.2, 1.0)}



def struck(name: str, at: str, back: str) -> dict:
    """War's own hit, without its ball of light: at the game's camera that was as large as a head, soft and white. A few thin needles of iron in its place."""
    return {part: spec for part, spec in war.SYSTEMS[name].items() if part != "Glint"} | {
        "Needles": sparks(5, at, back, follows=True, life=(0.07, 0.12), wide=(2.5, 4.0), tall=(34, 70), drag=0.8)}


SYSTEMS = {
    # A STEEL BLADE MEETS A BODY, for the three kinds of blow this weapon deals: a cut, a slam and a landing.
    "NS_War_Blade_Nick": struck("NS_War_Nick", "float3(20.0, 0.0, 60.0)", f"{ON} * (420.0 + rand(380.0))"),
    "NS_War_Blade_Slam": struck("NS_War_Slam", "float3(-26.0, 0.0, 30.0)", "float3(-260.0 - rand(240.0), (rand(2.0) - 1.0) * 420.0, (rand(2.0) - 0.6) * 300.0)"),
    "NS_War_Blade_Lands": struck("NS_War_Bash", "float3(-14.0, 0.0, 62.0)", "float3((rand(2.0) - 1.0) * 260.0, (rand(2.0) - 1.0) * 480.0, 200.0 + rand(380.0))"),
    # THE BASIC ATTACK, 250 cm: longer than the sword's cut, dull, with ONE hard glint. It can be turned half round, so it has no height of its own.
    "NS_War_Long": {
        **broad_arc(240.0, 1.0, 0.08, 130.0, 30, 150.0),
        "Glint": glint("float3(238, 0, 0)", 105.0, 0.045, follows=True, **HARD),
    },
    # EXECUTIONER'S ARC, 400 cm, half round at the height of a neck: one rough sweep. Its outer edge is torn, and a few grains fly on from it.
    "NS_War_Sentence": at_the_neck({
        **broad_arc(384.0, 1.57, 0.12, 150.0, 60, 190.0),
        "Rags": rising(torn(34, 392.0, 1.57, 0.14, 90.0, 520.0, material=STEEL, life=(0.1, 0.2), wide=(8, 17), tall=(60, 150), drag=2.6, colour=war.DULL,
                            alpha="0.8 * (1.0 - {age})", grow="1.0 - 0.3 * {age}"), "0.0"),
        "Dust": rising(torn(26, 360.0, 1.57, 0.14, 120.0, 340.0, material="MI_FX_Dust", life=(0.3, 0.55), wide=(60, 110), tall=(26, 46), drag=3.0, colour=DUST,
                            alpha="0.5 * (1.0 - {age})", grow=f"0.5 + 0.7 * {EASE}", behind=True), "-20.0"),
        "Grains": rising(torn(16, 396.0, 1.57, 0.14, 260.0, 480.0, material="MI_FX_Chunk", life=(0.3, 0.5), wide=(4, 9), tall=(5, 11), drag=0.6, falls=-820, colour=EARTH,
                              alpha=FADES, grow="1.0 - 0.2 * {age}"), "30.0 + rand(60.0)"),
        "Glint": glint("float3(376, 0, 0)", 120.0, 0.07, follows=True, **HARD),
    }),
    # AND THE BLADE WAVE OF ITS ENCHANTMENT, 800 cm along X in a quarter of a second: a flat bar of dust as wide as it strikes, 2 m. NO BOX: it is thin at both ends.
    "NS_War_Neck_Bar": {
        "Snap": kick(170, 40, "float3(60.0, 0.0, 0.0) + " + on_the_floor(f"{NECK_CM}"), follows=True),
        "Bar": dust(30, f"float3(30.0 + rand(40.0), ({ALONG} - 0.5) * 176.0, 0.0) + " + on_the_floor(f"{NECK_CM - 9.0} + rand(18.0)"), "float3(3900.0 + rand(400.0), 0.0, 0.0)",
                    (80, 135), 0.8, life=(0.27, 0.36), drag=3.0, tall=(20, 34), tilt=5, follows=True, colour=PALE)
        | {"alpha": f"0.85 * sin((0.12 + 0.76 * {ALONG}) * 3.14159) * (1.0 - {{age}} * {{age}})"},
        "Edge": {"material": STEEL, "burst": 9, "life": (0.2, 0.26), "wide": (7, 12), "tall": (150, 260), "at": f"float3(40.0, ({ALONG} - 0.5) * 130.0, 0.0) + " + on_the_floor(f"{NECK_CM}"),
                 "speed": "float3(4100.0 + rand(300.0), 0.0, 0.0)", "drag": 3.0, "follows": True, "along": True, "colour": "float3(0.30, 0.27, 0.22)", "alpha": "0.7 * (1.0 - {age})",
                 "grow": "1.0 - 0.3 * {age}"},
        "Hangs": dust(26, f"float3(90.0 + {ALONG} * 660.0, (rand(2.0) - 1.0) * 66.0, 0.0) + " + on_the_floor(f"{NECK_CM - 6.0}"), "float3(130.0 + rand(120.0), (rand(2.0) - 1.0) * 24.0, 0.0)",
                      (70, 125), 0.34, after=0.14, life=(0.35, 0.65), drag=2.0, tall=(18, 32), tilt=6, falls=-60, follows=True),
        "Grains": crumbs(20, "float3(60.0, (rand(2.0) - 1.0) * 80.0, 0.0) + " + on_the_floor(f"{NECK_CM}"), "float3(1500.0 + rand(1500.0), 0.0, 20.0 + rand(60.0))", wide=(4, 9), follows=True,
                         drag=1.6, falls=-620),
    },
    # WAR SHOUT: as far as it is heard, 1000 cm; and once more round the banner that slaps onto the floor, 500 cm.
    "NS_War_Banner_Dust": jumps(1000.0, 52),
    "NS_War_Cloth_Dust": jumps(500.0, 18),
    # AND WHERE THE CLOTH LAY it sinks between the stones under a little dust of its own. The code sets it going in the middle of the cloth.
    "NS_War_Cloth_Goes": {
        "Low": dust(12, "float3((rand(2.0) - 1.0) * 75.0, (rand(2.0) - 1.0) * 60.0, 0.0) + " + on_the_floor("12.0"), f"{OUT} * (20.0 + rand(50.0)) + float3(0.0, 0.0, 6.0 + rand(14.0))",
                    (60, 105), 0.5, life=(0.45, 0.75), drag=1.6, tall=(34, 60), tilt=16),
    },
    # A HEAD COMES OFF: dark blood jumps out of the neck three times in a third of a second, each time lower. All of it has fallen after one second.
    "NS_War_Neck_Blood": {
        f"Beat{n}": drops(count, f"{OUT} * rand(4.0)", f"{OUT} * ({12 + 14 * n}.0 + rand(58.0)) + float3(0.0, 0.0, {up}.0 + rand({up * 0.7:.0f}.0))", wide=(7, 15), tall=(26, 62), life=(0.42, 0.72),
                          falls=-880, after=late)
        for n, (count, up, late) in enumerate(((26, 250, 0.0), (17, 170, 0.15), (10, 95, 0.31)))
    } | {
        # THE STEEL AS IT GOES THROUGH, for three frames.
        "Steel": glint("float3(0.0, 0.0, 5.0)", 60.0, **HARD),
        "Mist": {"material": "MI_FX_Dust", "burst": 5, "life": (0.16, 0.3), "wide": (26, 48), "tall": (24, 44), "at": f"{OUT} * 5.0 + float3(0.0, 0.0, 8.0)",
                  "speed": f"{OUT} * 40.0 + float3(0.0, 0.0, 90.0 + rand(80.0))", "drag": 2.0, "tilt": 180, "colour": f"{war.BLOOD} * 1.2", "alpha": "0.7 * (1.0 - {age})",
                  "grow": f"0.5 + 0.8 * {EASE}", "behind": True}},
    # WARLORD'S DECREE, THE SECOND BEFORE THE BLOW: a thin line of dust where the point went over the floor behind the crouched body. IT HANGS NEAR THE POINT, which
    # is on the floor by then, and so asks for no floor of its own.
    "NS_War_Point_Drags": {
        "Line": {"material": "MI_FX_Dust", "rate": 42, "life": (0.45, 0.8), "wide": (16, 30), "tall": (20, 38), "at": f"{OUT} * rand(4.0)", "speed": "float3(0.0, 0.0, 8.0 + rand(20.0))", "drag": 1.4,
                 "tilt": 30, "colour": PALE, "alpha": "0.6 * (1.0 - {age})", "grow": f"0.5 + 0.9 * {EASE}"},
        "Grit": {"material": "MI_FX_Chunk", "rate": 26, "life": (0.25, 0.45), "wide": (3, 7), "tall": (4, 9), "at": f"{OUT} * rand(5.0)",
                 "speed": f"{OUT} * rand(50.0) + float3(0.0, 0.0, 40.0 + rand(70.0))", "falls": -760, "tilt": 180, "spin": 460, "colour": EARTH, "alpha": FADES, "grow": "1.0 - 0.2 * {age}"},
    },
    # AND THE BLOW, 800 cm: the dust of the ring that is ripped at 230 cm rolls out from there in three tenths of a second, low, with clods in it.
    "NS_War_Decree": {
        "Kick": kick(420, 90, on_the_floor("30.0")),
        "Runs": dust(58, f"{OUT} * (215.0 + rand(40.0)) + " + on_the_floor("24.0"), f"{OUT} * (2500.0 + rand(420.0))", (170, 280), 0.7, life=(0.42, 0.62), drag=4.4, tall=(60, 112), tilt=12, colour=PALE)
        | {"alpha": f"0.8 * {UNEVEN} * (1.0 - {{age}})"},
        "Ripped": crumbs(44, f"{OUT} * (205.0 + rand(60.0)) + " + on_the_floor("6.0"), f"{OUT} * (170.0 + rand(330.0)) + float3(0.0, 0.0, 180.0 + rand(260.0))", wide=(8, 22)),
        "Clods": crumbs(48, f"{OUT} * (230.0 + rand(60.0)) + " + on_the_floor("8.0"), f"{OUT} * (1150.0 + rand(900.0)) + float3(0.0, 0.0, 60.0 + rand(150.0))", wide=(7, 18), drag=1.7,
                        life=(0.45, 0.75)),
        "Hangs": dust(30, f"{OUT} * (260.0 + rand(500.0)) + " + on_the_floor("26.0"), f"{OUT} * (40.0 + rand(70.0)) + float3(0.0, 0.0, 14.0 + rand(26.0))", (150, 250), 0.34, after=0.26,
                      life=(0.6, 1.1), drag=1.1, tall=(60, 105), tilt=16),
    },
    # LEAPING CLEAVE, 400 cm: the split lies along X, and everything goes to its two SIDES: splinters, then dust, as the two slabs tip.
    "NS_War_Cleft": {
        "Kick": kick(250, 200, on_the_floor("66.0")),
        # TWO TORN WALLS, one along each side of the crack, highest over its middle: each one body of the recipe's pictures, thrown sideways and braked at once.
        # Level strips on both sides were "two stacks like combs", and what the slabs left at 0.8 s two brown clumps (the coordinating session, 2026-12-31).
        "Sides": {"material": "MI_FX_Dust", "burst": 30, "life": (0.75, 0.9), "wide": (140, 200), "tall": (110, 160), "follows": True,
                  "at": f"float3({HERE} * 185.0, {SIDE} * (22.0 + rand(24.0)), 0.0) + " + on_the_floor("30.0"),
                  "speed": f"float3({HERE} * 60.0 + (rand(2.0) - 1.0) * 70.0, {SIDE} * (330.0 + 520.0 * frac({NUMBER} * 0.5698403)), (40.0 + rand(130.0)) * (1.0 - 0.8 * {HERE} * {HERE}))",
                  "drag": 4.6, "tilt": 180, "spin": 16, "colour": f"{PALE} * 0.85", "behind": True, "grow": f"0.5 + 0.6 * {EASE}",
                  "alpha": f"(0.36 + 0.1 * frac({NUMBER} * 0.7548777)) * lerp(1.0, 0.55, saturate(({{age}} * 0.82 - 0.2) / 0.15)) * (1.0 - {{age}} * {{age}})"},
        "Splinters": splinters(34, f"float3((rand(2.0) - 1.0) * 150.0, {SIDE} * 24.0, 0.0) + " + on_the_floor("16.0 + rand(50.0)"),
                               f"float3((rand(2.0) - 1.0) * 220.0, {SIDE} * (620.0 + rand(700.0)), 60.0 + rand(230.0))", colour=CLOD, follows=True),
        "Clods": crumbs(34, f"float3((rand(2.0) - 1.0) * 190.0, {SIDE} * 30.0, 0.0) + " + on_the_floor("8.0"),
                        f"float3((rand(2.0) - 1.0) * 90.0, {SIDE} * (120.0 + rand(300.0)), 220.0 + rand(320.0))", CLOD, (8, 24), follows=True),
    },
    # SUNDERING THROW IN THE AIR: the sword rips the floor below it open. Earth is flung low out of it, and the dark rut lies until the picture of one does.
    "NS_War_Gash": {
        "Bites": {"material": "MI_FX_Dust", "rate": 18, "life": (0.08, 0.12), "wide": (50, 80), "tall": (26, 44), "at": on_the_floor("14.0"), "follows": True, "colour": f"{PALE} * 1.2",
                  "alpha": "0.8 * (1.0 - {age})", "grow": "0.6 + 0.7 * {age}"},
        "Flung": {"material": "MI_FX_Chunk", "rate": 105, "life": (0.3, 0.55), "wide": (7, 19), "tall": (9, 24), "at": f"{OUT} * 9.0 + " + on_the_floor("6.0"),
                  "speed": f"{OUT} * (110.0 + rand(240.0)) + float3(0.0, 0.0, 80.0 + rand(190.0))", "falls": -900, "tilt": 180, "spin": 560, "colour": EARTH,
                  "alpha": FADES, "grow": "1.0 - 0.2 * {age}"},
        "Dust": {"material": "MI_FX_Dust", "rate": 52, "life": (0.4, 0.75), "wide": (60, 110), "tall": (34, 62), "at": f"{OUT} * rand(16.0) + " + on_the_floor("18.0"),
                 "speed": f"{OUT} * (60.0 + rand(90.0)) + float3(0.0, 0.0, 14.0 + rand(30.0))", "drag": 1.9, "tilt": 30, "colour": DUST, "alpha": "0.6 * (1.0 - {age})",
                 "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
        # LAID CLOSE ENOUGH TO TOUCH at 18 metres a second.
        "Torn": {"material": "MI_FX_Chunk", "rate": 90, "life": (0.7, 1.0), "wide": (22, 34), "tall": (22, 34), "at": f"{OUT} * rand(5.0) + " + on_the_floor("1.0"), "floor": True, "tilt": 180,
                 "colour": "float3(0.020, 0.016, 0.012) * (0.7 + rand(0.7))", "alpha": "0.9 * (1.0 - {age} * {age} * {age})", "grow": "1.0 - 0.15 * {age}", "behind": True},
    },
    # WAR'S CHAIN, 1000 cm along X, for as long as it holds the sword: `FCataclysmLineBetween` moves its ends. EACH LINK IS MADE ANEW AT ITS PLACE ten times a second,
    # so that the chain is there at once and gone at once.
    "NS_War_Chain": {
        "Links": {"material": "MI_FX_Chain", "rate": int(LINKS * 10), "life": (0.1, 0.11), "wide": (15, 15), "tall": (29, 29), "at": f"float3({LINK} * 1000.0, 0.0, {SAG.format(a=LINK)})",
                  "speed": "float3(4.0, 0.0, 0.0)", "follows": True, "along": True, "size": f"float2({THICK}, {S})", "colour": f"{war.IRON} * 0.75", "alpha": "1.0 - 0.1 * {age}",
                  "grow": "1.01 - 0.02 * {age}"},
        "Shakes": {"material": "MI_FX_Dust", "rate": 16, "life": (0.3, 0.55), "wide": (14, 26), "tall": (12, 22), "at": f"float3({ALONG} * 1000.0, 0.0, {SAG.format(a=ALONG)})",
                   "speed": "float3(0.0, 0.0, -10.0)", "falls": -120, "drag": 1.0, "tilt": 180, "size": THICK, "colour": DUST, "alpha": "0.4 * (1.0 - {age})", "grow": f"0.5 + 0.7 * {EASE}",
                   "behind": True},
    },
}


#: A NECK WITHOUT ITS HEAD: dark, wet, torn. Brown-black in its folds, and never so red that it could be read as a warning.
STUMP = """
float A = Noise.Sample(NoiseSampler, P.xy / 23 + P.z / 17).r, B = Noise.Sample(NoiseSampler, P.yz / 8 + P.x / 11).r;
float Folds = smoothstep(0.32, 0.62, A * 0.65 + B * 0.35);
Skin = normalize(N + (float3(A, B, Noise.Sample(NoiseSampler, P.zx / 9).r) - 0.5) * 1.1);
Rough = lerp(0.34, 0.15, Folds);
return lerp(float3(0.016, 0.0035, 0.0030), float3(0.074, 0.0125, 0.0095), Folds * (0.6 + 0.6 * B));
"""


def stump() -> None:
    signs.replace(f"{signs.fx.MATERIALS}/M_War_Stump")
    made = signs.fx.create("M_War_Stump", signs.fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    signs.fx.set_and_check(made, "tangent_space_normal", False)
    g = signs.fx.Graph(made)
    noise = g.node(unreal.MaterialExpressionTextureObject, texture=signs.found(f"{signs.fx.TEXTURES}/T_FX_Noise"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    look = signs.code(g, STUMP, {
        "P": g.node(unreal.MaterialExpressionLocalPosition, included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS, local_origin=unreal.LocalPositionOrigin.INSTANCE),
        "N": g.node(unreal.MaterialExpressionVertexNormalWS), "Noise": noise}, signs.KINDS[3], (("Skin", signs.KINDS[3]), ("Rough", signs.KINDS[1])))
    for out, where in (("return", unreal.MaterialProperty.MP_BASE_COLOR), ("Skin", unreal.MaterialProperty.MP_NORMAL), ("Rough", unreal.MaterialProperty.MP_ROUGHNESS)):
        g.out((look, out), where)
    signs.fx.LIBRARY.recompile_material(made)
    signs.fx.save(made)


def trodden() -> None:
    """The one ground of `tools/generate_war_heavy.py` that is this weapon's, and none of the others."""
    everything, heavy.LOOKS = heavy.LOOKS, {"Trodden": heavy.LOOKS["Trodden"]}
    try:
        heavy.grounds()
    finally:
        heavy.LOOKS = everything


#: WHAT IS NO EFFECT, by its file: it is made when that is not there, as an effect is. The chalk stripe is one of War's signs, and any skill's.
def held_cloth() -> None:
    """The banner's own cloth, lighter and greyer: held up, the side one sees is turned from the light and was nearly black. At 2.4 times it was too blue."""
    path = f"{signs.fx.MATERIALS}/M_War_Cloth_Held"
    made = unreal.EditorAssetLibrary.duplicate_asset("/Game/Models/War/M_War_Cloth", path)
    if not made:
        signs.fx.stop("the banner's cloth could not be copied")
    colour, library = unreal.MaterialProperty.MP_BASE_COLOR, signs.fx.LIBRARY
    was, out = library.get_material_property_input_node(made, colour), library.get_material_property_input_node_output_name(made, colour)
    lighter = library.create_material_expression(made, unreal.MaterialExpressionMultiply, 0, 0)
    by = library.create_material_expression(made, unreal.MaterialExpressionConstant3Vector, 0, 0)
    by.set_editor_property("constant", unreal.LinearColor(1.9, 1.75, 1.5, 1.0))
    if not was or not library.connect_material_expressions(was, out, lighter, "A") or not library.connect_material_expressions(by, "", lighter, "B") or not library.connect_material_property(lighter, "", colour):
        signs.fx.stop("the banner's cloth did not take its lighter colour")
    library.recompile_material(made)
    signs.fx.save(made)


def lying_cloth() -> None:
    """The cloth on the floor, solid, dull and in folds: `tools/war_lying_cloth.py`."""
    made = signs.fx.create("M_War_Cloth_Lies", signs.fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    for key, value in {"blend_mode": unreal.BlendMode.BLEND_OPAQUE, "two_sided": True, "tangent_space_normal": False, "max_world_position_offset_displacement": 40.0}.items():
        signs.fx.set_and_check(made, key, value)
    g = signs.fx.Graph(made)

    def its_own(x, y, z):
        return signs.turned(g, g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(x, y, z, 0.0)), True)

    asked = {"P": g.node(unreal.MaterialExpressionLocalPosition, included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS, local_origin=unreal.LocalPositionOrigin.INSTANCE),
             "Up": its_own(1.0, 0.0, 0.0), "Along": its_own(0.0, 0.0, -1.0), "Across": its_own(0.0, 1.0, 0.0),
             "Gone": g.node(unreal.MaterialExpressionScalarParameter, parameter_name="Gone", default_value=0.0)}
    g.out(signs.code(g, lying.MOVE, asked, signs.KINDS[3]), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    seen = asked | {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Colour": g.node(
        unreal.MaterialExpressionTextureObject, texture=signs.found("/Game/Models/War/T_War_colour"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)}
    look = signs.code(g, lying.SKIN, seen, signs.KINDS[3], (("Skin", signs.KINDS[3]),))
    g.out((look, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((look, "Skin"), unreal.MaterialProperty.MP_NORMAL)
    g.out(g.number(0.98), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.1), unreal.MaterialProperty.MP_SPECULAR)
    signs.fx.LIBRARY.recompile_material(made)
    signs.fx.save(made)


def slab() -> None:
    """`M_War_Rock` once more for the two slabs that stand on their edge. THE SIDE THAT FACES AWAY FROM THE LIGHT is fourteen times as light as a small stone's: it
    was at 21 where the floor beside it is at 77 (measured in the film of 2026-12-26). The side the sun is on is only five times as light, as it was."""
    stone, name = heavy.moves.STONE, heavy.ROCK
    lit = "Broken *= 0.6 + 0.4 * saturate(Skin.z + 0.6);"
    # ITS SIDES STAY AS THEY WERE MEASURED: what lightens a small stone's sides since 2026-12-30 is not laid over the slab's own.
    small = f"max(Sides, {heavy.moves.SIDES_AT_LEAST})"
    if stone.count(small) != 1:
        signs.fx.stop("the stone's words are not as they were: M_War_Slab's sides would be lighter than they were measured")
    stone_of_the_slab = stone.replace(small, "Sides")
    if stone.count(lit) != 1:
        signs.fx.stop("the stone's words are not as they were: M_War_Slab would look like M_War_Rock")
    heavy.moves.STONE, heavy.ROCK = stone_of_the_slab.replace(lit, lit + "\nBroken *= lerp(14.0, 5.0, saturate(Skin.z * 2.0 + 0.2));"), "M_War_Slab"
    try:
        heavy.rock()
    finally:
        heavy.moves.STONE, heavy.ROCK = stone, name


SURFACES = {"M_War_Stump": stump, "M_War_Slab": slab, "M_War_Cloth_Held": held_cloth, "M_War_Cloth_Lies": lying_cloth, "MI_War_Ground_Trodden": trodden,
            "M_War_Stripe": lambda: signs.layer("Stripe", signs.moves.STRIPE, signs.moves.STRIPE_NUMBERS, signs.of_the_stripe)}


#: NO LEAVES: a simulated cloud drawn small becomes fewer, larger pictures (`generate_skill_effects.massed`).
SYSTEMS = effects.without_leaves(SYSTEMS)


def build() -> None:
    # ONE OF SEVERAL EDITORS looks after the surfaces, as it does an effect (`CATACLYSM_CLAIMS`, `run_editor_shares.py`). It makes only what is
    # missing; an editor that did not take them does not wait for them, so start several only when the surfaces are there.
    if effects.claim("WarGreatswordSurfaces"):
        for name, make in SURFACES.items():
            if not unreal.EditorAssetLibrary.does_asset_exist(f"{signs.fx.MATERIALS}/{name}"):
                make()
    effects.SYSTEMS = SYSTEMS
    effects.build()


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building War's Greatsword raised {type(error).__name__}: {error}")
        sys.exit(1)
