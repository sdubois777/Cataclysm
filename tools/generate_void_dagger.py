"""Build what the looks of the Void's dagger need that no other look has: three coats, three skins of the Void's forms and five effects of slime. Inside the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_void_dagger.py

START IT AGAIN UNTIL ITS LOG NO LONGER SAYS `GOES_ON` (`tools/generate_skill_effects.py`). It runs after `tools/generate_void_effects.py`, whose three instances
of slime it uses, and after `tools/generate_void_forms.py`, whose eye it copies. An effect is built when it has no file, and so is each material: delete a file to
have that one made anew. WHEN `M_Void_Eye` IS MADE ANEW, DELETE `M_Void_EyeInSkin` TOO, or it keeps the old eye's look.

`M_Void_Swells` LIES OVER AN ENEMY SOMEBODY IS INSIDE OF and pushes itself out in large soft lumps. HOW FAR A POINT GOES DEPENDS ON ITS PLACE ON THE BODY alone and
not on the way its skin faces: two points at one place go together, so no hard edge tears open. Away from the body's upright middle line, most at belly and back,
nothing at feet, hands and what they hold, and at most `OutCm`, which the game sets to 8% of its height.

`M_Void_Outline` LIES OVER THE DAGGER: a hull a little wider than the blade. Where the dagger itself is close behind a pixel of it, it is black; where nothing is,
that pixel is beside the blade, and is the outline. So the line is there whichever way the dagger is turned.

`M_Void_WetAll` MAKES A FIGURE BLACK AND WET from head to foot with its hair and all it wears: the runner of Slip Out, the copy that dives or steps back, and whom the
smear takes in. `M_Void_Slime` of the forms creeps from the hands and reads places on the body, which clothes do not have in the same size.

`M_Void_EyeInSkin` is the forms' eye with its strands drawn in to a sixth of the eye: one that sits in a body and hangs in no air. `M_Void_StabHole` is their tear with a rim a
quarter as thick, dark violet, its teeth small and uneven. `M_Void_ShardsIn` are their shards, at most 12 cm out of a body of human size and 20 out of a giant, with dull
edges: EVERY WEAPON'S VOID SPLINTER wears these (`CataclysmVoidForm.cpp`).

NS_Void_Slips runs 400 cm along its own X, in the air: slime that shoots from one body into another.
NS_Void_BackBursts reaches 100 cm from its middle, which is at a body's middle: slime thrown to all sides out of its back. NO DISC AND NO RING ON THE FLOOR: it is up
to 12 m wide, and what the enemies mean to do must be seen.
NS_Void_Spurts is made for a body 180 cm high and flies along its own +X: what a stab throws out of the far side.
NS_Void_Smear hangs on a body that runs: black, from between its hip and its head, as wide as the body and 2.5 to 3 m long, torn at its edge; and one thin violet line from
the eyes, half as long. NS_Void_SmearOn is what makes it longer.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_body_materials as bodies  # noqa: E402
import generate_effect_materials as fx  # noqa: E402
import generate_skill_effects as effects  # noqa: E402
import generate_void_effects as void  # noqa: E402
import generate_void_forms as forms  # noqa: E402
from generate_death_signs import place_on_the_body  # noqa: E402
from generate_ground_looks import NEVER, ONE, THREE, code, replace  # noqa: E402

ALONG, EASE, OUT, PASSED, S, THICK, VIOLET = (effects.ALONG, effects.EASE, effects.OUT, effects.PASSED, effects.S, effects.THICK, effects.FIRE)
DROP, CLOT, FILM, SLIME, GLINT, AHEAD = void.DROP, void.CLOT, void.FILM, void.SLIME, void.GLINT, void.AHEAD
#: So thick in the air, whatever the way is long, as in `NS_Void_Stain`.
AS_THICK = f"float2({THICK}, {THICK})"


def beside(wide: str, high: str) -> str:
    """To both sides of a way and up and down, in cm whatever the way's scale."""
    return f"float3({ALONG} * 400.0, (rand(2.0) - 1.0) * {wide} * {effects.BESIDE}, (rand(2.0) - 1.0) * {high} * {effects.BESIDE})"


def at_a_body(low: str, more: str) -> str:
    """Out of a body's middle, and as high on it as said, whatever the effect's scale."""
    return f"{OUT} * 8.0 + float3(0.0, 0.0, ({low} + rand({more})) / {S})"


SYSTEMS = {
    "NS_Void_Slips": {
        # A LUMP FLIES, and behind it the way is full of torn slime for a fifth of a second. It falls a little, as what is wet and heavy does.
        "Head": {"material": CLOT, "burst": 5, "life": (0.12, 0.12), "wide": (42, 60), "tall": (80, 110), "at": f"float3(0.0, (rand(2.0) - 1.0) * 12.0 * {effects.BESIDE}, (rand(2.0) - 1.0) * 14.0 * {effects.BESIDE})",
                 "speed": "float3(3300.0, 0.0, 0.0)", "follows": True, "along": True, "size": AS_THICK, "colour": SLIME, "alpha": "1.0 - 0.3 * {age}",
                 "grow": "1.0 - 0.25 * {age}"},
        "Body": {"material": CLOT, "burst": 30, "life": (0.18, 0.34), "wide": (20, 36), "tall": (70, 120), "at": beside("11.0", "13.0"), "speed": "float3(260.0, 0.0, 0.0)",
                 "drag": 2.0, "falls": -260, "follows": True, "along": True, "size": AS_THICK, "colour": SLIME, "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})",
                 "grow": "1.0 - 0.6 * {age}"},
        "Strings": {"material": DROP, "burst": 16, "life": (0.2, 0.36), "wide": (6, 11), "tall": (70, 130), "at": beside("17.0", "20.0"), "speed": "float3(200.0, 0.0, 20.0)",
                    "drag": 2.0, "falls": -380, "follows": True, "along": True, "size": AS_THICK, "colour": SLIME, "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})",
                    "grow": "1.0 - 0.5 * {age}"},
        "Threads": {"material": "MI_FX_Ember", "burst": 7, "life": (0.16, 0.26), "wide": (3, 5), "tall": (60, 110), "at": beside("15.0", "18.0"), "speed": "float3(240.0, 0.0, 0.0)",
                    "drag": 2.0, "falls": -200, "follows": True, "along": True, "size": AS_THICK, "colour": f"{VIOLET} * 1.4", "alpha": f"{PASSED} * (1.0 - {{age}})",
                    "grow": "1.0 - 0.5 * {age}"},
        "Glints": {"material": "MI_FX_Ember", "burst": 10, "life": (0.16, 0.3), "wide": (2, 4), "tall": (8, 16), "at": beside("14.0", "18.0"), "speed": "float3(200.0, 0.0, 30.0)",
                   "drag": 1.5, "falls": -500, "follows": True, "along": True, "size": AS_THICK, "colour": f"{GLINT} * 0.9", "alpha": f"{PASSED} * (1.0 - {{age}})",
                   "grow": "1.0 - 0.5 * {age}"},
    },
    "NS_Void_BackBursts": {
        # LUMPS AND STRINGS FLY TO ALL SIDES as far as it strikes, high at the body and low where they land. EACH FOR ITSELF, with the floor between them.
        "Clap": {"material": CLOT, "burst": 4, "life": (0.10, 0.12), "wide": (70, 100), "tall": (60, 84), "at": at_a_body("0.0", "40.0"), "size": THICK, "tilt": 180,
                 "colour": SLIME, "alpha": "1.0 - 0.8 * {age} * {age}", "grow": f"0.4 + 0.7 * {EASE}"},
        "Lumps": {"material": CLOT, "burst": 34, "life": (0.3, 0.46), "wide": (16, 30), "tall": (26, 46), "at": at_a_body("-10.0", "70.0"), "size": THICK,
                  "speed": f"{OUT} * (170.0 + rand(150.0)) + float3(0.0, 0.0, (60.0 + rand(200.0)) / {S})", "drag": 2.0, "falls": -420, "along": True, "colour": SLIME,
                  "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.4 * {age}"},
        "Strings": {"material": DROP, "burst": 30, "life": (0.24, 0.4), "wide": (7, 12), "tall": (70, 140), "at": at_a_body("0.0", "60.0"), "size": THICK,
                    "speed": f"{OUT} * (230.0 + rand(130.0)) + float3(0.0, 0.0, (40.0 + rand(200.0)) / {S})", "drag": 2.6, "falls": -420, "along": True, "colour": SLIME,
                    "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
        "Threads": {"material": "MI_FX_Ember", "burst": 12, "life": (0.2, 0.34), "wide": (3, 5), "tall": (50, 100), "at": at_a_body("0.0", "60.0"), "size": THICK,
                    "speed": f"{OUT} * (220.0 + rand(130.0)) + float3(0.0, 0.0, (50.0 + rand(160.0)) / {S})", "drag": 2.6, "falls": -360, "along": True,
                    "colour": f"{VIOLET} * 1.3", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
        "Glints": {"material": "MI_FX_Ember", "burst": 16, "life": (0.2, 0.36), "wide": (2, 4), "tall": (8, 16), "at": at_a_body("0.0", "60.0"), "size": THICK,
                   "speed": f"{OUT} * (140.0 + rand(200.0)) + float3(0.0, 0.0, (80.0 + rand(200.0)) / {S})", "drag": 1.8, "falls": -700, "along": True,
                   "colour": f"{GLINT} * 0.9", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
        "Spots": {"material": FILM, "burst": 26, "after": 0.26, "life": (0.35, 0.6), "wide": (22, 52), "tall": (16, 36), "at": f"{OUT} * (22.0 + rand(78.0)) + float3(0, 0, 1)",
                  "floor": True, "tilt": 180, "size": THICK, "colour": SLIME, "alpha": "0.55 * (1.0 - {age} * {age})", "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
    },
    "NS_Void_Spurts": {
        # OUT OF THE FAR SIDE OF A BODY, all of it one narrow way: a stab and not a burst.
        "Strings": {"material": DROP, "burst": 9, "life": (0.16, 0.28), "wide": (6, 11), "tall": (60, 120), "at": "float3(14.0, 0.0, 22.0)",
                    "speed": "float3(320.0 + rand(260.0), (rand(2.0) - 1.0) * 70.0, 30.0 + rand(90.0))", "drag": 3.2, "falls": -420, "along": True, "colour": SLIME,
                    "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
        "Lumps": {"material": CLOT, "burst": 7, "life": (0.26, 0.46), "wide": (12, 22), "tall": (14, 26), "at": "float3(14.0, 0.0, 20.0)",
                  "speed": "float3(140.0 + rand(240.0), (rand(2.0) - 1.0) * 80.0, 50.0 + rand(130.0))", "drag": 0.9, "falls": -980, "tilt": 180, "spin": 360, "colour": SLIME,
                  "alpha": "1.0 - 0.8 * {age} * {age}", "grow": "1.0 - 0.45 * {age}"},
        "Threads": {"material": "MI_FX_Ember", "burst": 4, "life": (0.14, 0.22), "wide": (3, 5), "tall": (50, 95), "at": "float3(12.0, 0.0, 22.0)",
                    "speed": "float3(340.0 + rand(200.0), (rand(2.0) - 1.0) * 60.0, 20.0 + rand(70.0))", "drag": 3.2, "falls": -300, "along": True, "colour": f"{VIOLET} * 1.4",
                    "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
        "Spots": {"material": FILM, "burst": 4, "after": 0.3, "life": (0.5, 0.9), "wide": (14, 30), "tall": (12, 24), "at": f"{AHEAD} * float3(1.0, 0.35, 0.0) * (55.0 + rand(75.0)) + float3(0, 0, 1)",
                  "floor": True, "tilt": 180, "colour": SLIME, "alpha": "1.0 - {age} * {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
    },
    "NS_Void_Smear": {
        # IT LIES IN THE WORLD, where the body was, and so follows every curve. The run is 15 m in a second: what lives a sixth of a second ends 2.5 m behind. It begins at the
        # back between hip and head, as wide as the body, and gets narrower; the strings beside it tear its edge. Over the waist, but gone in a fifth of a second.
        "Body": {"material": CLOT, "rate": 120, "life": (0.13, 0.165), "wide": (46, 62), "tall": (90, 120), "at": "float3(-24.0, (rand(2.0) - 1.0) * 10.0, -12.0 + rand(34.0))",
                 "speed": "float3(-70.0, 0.0, 0.0)", "along": True, "colour": SLIME, "alpha": "0.97 * (1.0 - {age} * {age} * {age})", "grow": "1.0 - 0.72 * {age}"},
        "Strings": {"material": DROP, "rate": 90, "life": (0.13, 0.2), "wide": (6, 11), "tall": (70, 130), "at": "float3(-26.0, (rand(2.0) - 1.0) * 31.0, -14.0 + rand(42.0))",
                    "speed": "float3(-60.0, (rand(2.0) - 1.0) * 26.0, (rand(2.0) - 1.0) * 20.0)", "falls": -160, "along": True, "colour": SLIME, "alpha": "1.0 - {age} * {age}",
                    "grow": "1.0 - 0.5 * {age}"},
        # WHERE THE EYES ARE in a body that runs bent low (`PM_Own_Dagger_Smear`): 14 cm over its middle and 30 ahead of it. 1.5 to 2 m long, in one slow wave that stands in
        # the world where it was laid, each picture turned the way the wave runs there; it gets thinner and fades.
        "Eyes": {"material": "MI_FX_Ember", "rate": 120, "life": (0.1, 0.1), "wide": (5, 5), "tall": (46, 46),
                 "at": "float3(26.0, sin(Engine.System.Age * 41.0) * 4.0, 14.0 + sin(Engine.System.Age * 47.0) * 4.5)",
                 "speed": "float3(-60.0, cos(Engine.System.Age * 41.0) * -6.5, cos(Engine.System.Age * 47.0) * -8.5)", "along": True, "colour": f"{VIOLET} * 1.5",
                 "alpha": "1.0 - {age}", "grow": "1.0 - 0.5 * {age}"},
        "Glints": {"material": "MI_FX_Ember", "rate": 30, "life": (0.1, 0.18), "wide": (2, 4), "tall": (12, 24), "at": "float3(-26.0, (rand(2.0) - 1.0) * 22.0, 4.0 + rand(24.0))",
                   "speed": "float3(-90.0, 0.0, 10.0)", "falls": -240, "along": True, "colour": f"{GLINT} * 0.7", "alpha": "1.0 - {age}", "grow": "1.0 - 0.5 * {age}"},
        "Spots": {"material": FILM, "rate": 8, "life": (0.4, 0.6), "wide": (18, 36), "tall": (14, 26), "at": "float3(0.0, (rand(2.0) - 1.0) * 20.0, 1.0)", "floor": True,
                  "tilt": 180, "colour": SLIME, "alpha": "0.5 * (1.0 - {age} * {age})", "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
    },
    "NS_Void_SmearOn": {
        # AND WITH ONE IT TOOK IN it is thicker and nearly twice as long behind the body, with lumps that fall out of it. NO SECOND LINE: it was a straight beam 5 m long.
        "Body": {"material": CLOT, "rate": 90, "life": (0.27, 0.34), "wide": (54, 76), "tall": (100, 140), "at": "float3(-26.0, (rand(2.0) - 1.0) * 14.0, -14.0 + rand(38.0))",
                 "speed": "float3(-60.0, 0.0, 0.0)", "along": True, "colour": SLIME, "alpha": "0.95 * (1.0 - {age} * {age})", "grow": "1.0 - 0.7 * {age}"},
        "Strings": {"material": DROP, "rate": 60, "life": (0.24, 0.36), "wide": (7, 12), "tall": (80, 140), "at": "float3(-28.0, (rand(2.0) - 1.0) * 38.0, -16.0 + rand(46.0))",
                    "speed": "float3(-50.0, (rand(2.0) - 1.0) * 30.0, (rand(2.0) - 1.0) * 24.0)", "falls": -200, "along": True, "colour": SLIME, "alpha": "1.0 - {age} * {age}",
                    "grow": "1.0 - 0.5 * {age}"},
        "Lumps": {"material": CLOT, "rate": 26, "life": (0.3, 0.5), "wide": (16, 30), "tall": (16, 30), "at": "float3(-26.0, (rand(2.0) - 1.0) * 34.0, -10.0 + rand(30.0))",
                  "speed": "float3(-40.0, (rand(2.0) - 1.0) * 60.0, 40.0 + rand(60.0))", "falls": -420, "tilt": 180, "spin": 240, "colour": SLIME, "alpha": "1.0 - {age} * {age}",
                  "grow": "1.0 - 0.4 * {age}"},
    },
}
#: NO LEAVES, as in `generate_void_effects.py`.
SYSTEMS = effects.without_leaves(SYSTEMS)

#: HOW FAR A PLACE ON THE BODY GOES OUT, from 0 to 1, and whether the coat is there at all (`There`). `P` is the place on the model as it was made; `Tall` is the
#: model's height. THE LUMPS ARE A QUARTER OF THE BODY HIGH AND WIDE AT LEAST: a wave is half its height long. A hand, and all that is farther from the middle line
#: than a trunk is wide, stays as it is.
SWELLING = """
float Tall = max(MadeHigh, 1.0), h = P.z / Tall, t = Now - BornAt;
float2 Off = (P.xy - MadeMiddle.xy) / Tall;
float Hands = min(length(P - HandR), length(P - HandL)) / Tall;
float There = smoothstep(0.10, 0.34, h) * (1 - smoothstep(0.80, 0.96, h)) * (1 - smoothstep(0.17, 0.30, length(Off))) * smoothstep(0.08, 0.22, Hands);
float3 Q = float3(Off, h) * 12.566;
float Lump = 0.5 + 0.25 * sin(Q.z + 2.1 * sin(Q.x * 0.5) + t * 2.3) + 0.25 * sin(Q.x * 0.9 - Q.y * 0.9 + Q.z * 0.45 - t * 1.6);
float Comes = smoothstep(0.0, 0.22, t) * saturate((ClosesAt + 0.3 - Now) / 0.3);
float Share = There * Comes * lerp(0.5, 1.0, saturate(t / max(FullIn, 0.01))) * (0.45 + 0.55 * Lump);
"""
#: AWAY FROM THE BODY'S UPRIGHT MIDDLE LINE, in the world: the line stands in the middle of its capsule. THE SAME HAIR TOWARD THE CAMERA EVERYWHERE, so that where it
#: does not swell it lies in front of the body's own skin.
#: THE WAY TO THE CAMERA IS WORKED OUT HERE, from where the point lies seen from it: the engine's own node for it (Camera Vector) is there for pixels alone,
#: and a material that asks it while its points are moved does not compile (5.9, seen 2027-01-01).
TO_CAMERA = "\nfloat3 V = -FromCamera / max(length(FromCamera), 1.0);"
SWELLS_MOVES = SWELLING + TO_CAMERA + """
float2 Away = FromMiddle.xy;
return float3(Away / max(length(Away), 0.5), 0) * Share * OutCm * smoothstep(0.5, 5.0, length(Away)) + V * 0.5;
"""
#: THE SLIME'S OWN SKIN (`generate_void_forms.COAT_SKIN`), its folds deeper where it is thick, and torn at its edge. Violet only deep in the folds.
SWELLS_SKIN = forms.WET_ONLY.replace(forms.FOLDS, forms.COAT_FOLDS) + SWELLING + """
float Ragged = There - 0.16 + (Noise.SampleGrad(NoiseSampler, On * 1.7 + 0.3, Ux * 1.7, Uy * 1.7).r - 0.5) * 0.42;
Cover = smoothstep(0.0, 0.05, Ragged) * Comes;
float Runs = smoothstep(0.35, 0.75, H / 1.5);
Rough = 0.10 + 0.16 * (1 - Runs);
Skin = normalize(lerp(Nn, Skin, 0.7));
float Lights = saturate(dot(reflect(-V, Skin), normalize(float3(0.1, -0.25, 0.95))));
float Inside = smoothstep(0.62, 0.15, H / 1.5) * (0.5 + 0.5 * sin(t * 3.0 + Q.z));
Glow = float3(0.78, 0.84, 0.95) * (0.9 * pow(Lights, 60) + 0.12 * pow(Lights, 7) * Runs) * Sheen + float3(0.30, 0.38, 0.50) * pow(Rim, 1.5) * 0.06 + Violet * Inside * 0.10;
return float3(0.005, 0.005, 0.007);
"""
SWELLS_SCALARS = {"MadeHigh": 180.0, "OutCm": 0.0, "FullIn": 2.0}
SWELLS_PLACES = {"MadeMiddle": (0.0, 0.0, 90.0), "HandR": (0.0, 0.0, -10000.0), "HandL": (0.0, 0.0, -10000.0)}

#: A HULL 2.2 cm WIDER THAN THE BLADE, away from the blade's own long middle, and a hair toward the camera, or its flat sides would flicker in those of the dagger.
OUTLINE_MOVES = TO_CAMERA + """
float Comes = smoothstep(0.0, 0.16, Now - BornAt) * saturate((ClosesAt + 0.3 - Now) / 0.3);
return To * 2.2 * Comes + V * 0.8;
"""
OUTLINE_AWAY = "float3 Off = float3(P.xy - Middle.xy, 0.12 * (P.z - Middle.z)); return Off / max(length(Off), 0.01);"
#: BLACK WHERE THE DAGGER IS CLOSE BEHIND IT, and the line where it is not: `Behind` is how many cm farther the next solid thing is. Dark inside, with a little that
#: drifts deep in it, or it would be a flat hole in the picture.
OUTLINE_SKIN = """
float Comes = smoothstep(0.0, 0.16, Now - BornAt) * saturate((ClosesAt + 0.3 - Now) / 0.3);
float Beside = smoothstep(4.5, 8.0, Behind);
float Drifts = Noise.Sample(NoiseSampler, float2((P.x + P.y) / 23, P.z / 41 - Now * 0.12)).r;
Glow = Violet * (Beside * (0.75 + 0.35 * sin(Now * 5.0 + P.z * 0.2)) + (1 - Beside) * 0.10 * smoothstep(0.55, 0.9, Drifts));
Cover = Comes * lerp(0.97, 0.85, Beside);
return float3(0.0, 0.0, 0.0);
"""

#: BLACK AND WET EVERYWHERE, with strong lights that run with the folds, and a grey edge that shows its shape on a dark floor.
WET_MOVES = TO_CAMERA + "\nreturn V * 0.4;"
WET_SKIN = forms.WET_ONLY.replace(forms.FOLDS, forms.COAT_FOLDS) + """
Cover = 0.98 * smoothstep(0.0, 0.07, Now - BornAt) * saturate((ClosesAt + 0.25 - Now) / 0.25);
float Runs = smoothstep(0.35, 0.75, H / 1.5);
Rough = 0.10 + 0.16 * (1 - Runs);
Skin = normalize(lerp(Nn, Skin, 0.65));
float Lights = saturate(dot(reflect(-V, Skin), normalize(float3(0.1, -0.25, 0.95))));
Glow = float3(0.78, 0.84, 0.95) * (0.9 * pow(Lights, 60) + 0.16 * pow(Lights, 7) * Runs) * Sheen + float3(0.30, 0.38, 0.50) * pow(Rim, 1.5) * 0.09;
return float3(0.005, 0.005, 0.007);
"""

#: WHAT IS SAID OTHERWISE IN THE TEXTS OF THE FORMS (`generate_void_forms.py`): each stands there exactly once, or this stops. THE HOLE OF A STAB: a round one and no
#: pointed eye, its teeth a tenth of its width and uneven, its rim a quarter as thick, in a violet that is never brighter than 0.35, with no wet light on it.
HOLE_MOVES = {
    "sin(c * 9 + Seed * 40) * sin(c * 23 + Seed * 11 + (s > 0 ? 2 : 0))": "sin(c * 13 + Seed * 40) * sin(c * 31 + Seed * 11 + (s > 0 ? 2 : 0))",
    "float Jag = 1 + 0.35 * ": "float Jag = 1 + 0.10 * ",
    "pow(abs(s), 1.4) * Half * Jag": "pow(abs(s), 1.1) * Half * Jag",
    "float Fat = Shape.y * 0.09 * ": "float Fat = max(Shape.y * 0.0225, 0.5) * ",
}
HOLE_LOOKS = {"    Glow += Violet * (0.35 + 0.35 * Deep);": "    Glow = Violet * (0.16 + 0.22 * Deep);\n    Rough = 0.8;\n    Spec = 0.1;"}
#: THE SHARDS: `Most` is how far the longest stands out of the skin, 12 cm on a body of human size (`Tall` is 1 there), 20 at most and 5 at least; all of them are sunk as
#: deep again, for a skin that lies a little lower than the game thinks. The crater and its violet veins stay as large as the body asks.
SHARDS_MOVES = {
    "Long *= Crater ? 1 : 1.33;\nWide *= Crater ? 1 : 1.33;": """float Most = clamp(12 * Tall, 5, 20) / max(Tall, 0.01);
if (!Crater)
{
    Long = P.x > 0 ? (Nth < 0.5 ? 0.85 + 0.15 * Lot.z : 0.5 + 0.3 * Lot.z) * Most / 35 : 0.7 * Most / 9;
    Wide = (Nth < 0.5 ? 0.65 + 0.25 * Lot.y : 0.45 + 0.2 * Lot.y) * Most / 12;
    // EACH FROM A PLACE OF ITS OWN in the crater: so short, out of one root they were one lump.
    float Round = Nth * 2.6 + Lot.x * 6.2832;
    float3 Aside = normalize(cross(Out, float3(0.13, 0.31, 0.94)));
    Root += (Nth < 0.5 ? 0.1 : 0.42) * Most * Tall * (Aside * cos(Round) + cross(Out, Aside) * sin(Round));
}""",
}
SHARDS_LOOKS = {
    "Rough = 0.34;\nSpec = 0.2;": "Rough = 0.6;\nSpec = 0.08;",
    "(0.13 * pow(Light, 24) + 0.03 * pow(Light, 3) + 0.012 * Own + 0.54 * Edges)": "(0.04 * pow(Light, 24) + 0.015 * pow(Light, 3) + 0.008 * Own + 0.085 * Edges)",
}
#: THE EYE IN A BODY: what reaches farther than 44 cm from the middle of an eye 100 cm wide (its ball ends at 39) is drawn in to an eighth of that. The longest strand, 140 cm, then
#: ends 17 cm outside the ball. Only the strands have a number in their row, so lids and ball stay as they are.
EYE_MOVES = {"return To * (Shape.y / 100) * Big - P;": "float Far = length(To);\nif (Feel.x > 0.0001 && Far > 44) To *= (44 + (Far - 44) * 0.125) / Far;\nreturn To * (Shape.y / 100) * Big - P;"}


def otherwise(text: str, changes: dict) -> str:
    """A text of the forms with these words changed."""
    for was, now in changes.items():
        if text.count(was) != 1:
            fx.stop(f"The text of the forms has this {text.count(was)} times and not once: {was}")
        text = text.replace(was, now)
    return text


def coat(name: str, lit: bool):
    """A see-through material over a body or a weapon, and the numbers and places it is told."""
    replace(f"{fx.MATERIALS}/{name}")
    made = fx.create(name, fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    # BOTH, FOR WHAT LIES ON A FIGURE: without the second the engine draws its grey material on a body of sliders in a packaged game.
    fx.set_and_check(made, "used_with_skeletal_mesh", True)
    fx.set_and_check(made, "used_with_morph_targets", True)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    if lit:
        fx.set_and_check(made, "tangent_space_normal", False)
        fx.set_and_check(made, "translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    else:
        fx.set_and_check(made, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    return made, fx.Graph(made)


def told(g, numbers: dict, places: dict) -> dict:
    asked = {name: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value) for name, value in numbers.items()}
    for name, value in ({"Violet": forms.VIOLET} | places).items():
        whole = g.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*value, 0.0))
        asked[name] = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
        g.wire(whole, asked[name], "")
    return asked


def from_camera(g):
    """Where a point lies, seen from the camera, before the material moves it."""
    return g.node(unreal.MaterialExpressionWorldPosition, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE_NO_OFFSETS)


def swells(noise) -> None:
    made, g = coat("M_Void_Swells", lit=True)
    asked = told(g, {"BornAt": 0.0, "ClosesAt": NEVER, "Sheen": forms.SCALARS["Sheen"], "Edge": forms.SCALARS["Edge"]} | SWELLS_SCALARS, SWELLS_PLACES)
    now, place, facing, view = (g.node(kind) for kind in (unreal.MaterialExpressionTime, unreal.MaterialExpressionPreSkinnedPosition,
                                                          unreal.MaterialExpressionVertexNormalWS, unreal.MaterialExpressionCameraVectorWS))
    where = {name: asked[name] for name in ("BornAt", "ClosesAt", *SWELLS_SCALARS, *SWELLS_PLACES)}
    # BEFORE IT IS MOVED, or it would push itself on and on.
    from_middle = g.two(unreal.MaterialExpressionSubtract, g.node(unreal.MaterialExpressionWorldPosition,
                                                                  world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS),
                        g.node(unreal.MaterialExpressionActorPositionWS))
    g.out(code(g, SWELLS_MOVES, where | {"Now": now, "P": place, "FromCamera": from_camera(g), "FromMiddle": from_middle}, THREE),
          unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    look = slime(g, SWELLS_SKIN, asked, now, place, facing, view, noise)
    g.out((look, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def slime(g, words: str, asked: dict, now, place, facing, view, noise):
    """The wet skin of a coat, all of it wired but for how much it covers."""
    on = code(g, forms.COAT_ON, {"P": place, "Now": now}, forms.TWO)
    look = code(g, words, asked | {"Now": now, "P": forms.carried(g, place), "Own": forms.carried(g, g.node(unreal.MaterialExpressionPreSkinnedNormal)),
                                   "On": forms.carried(g, on), "N": facing, "V": view, "Where": g.node(unreal.MaterialExpressionWorldPosition,
                                                   world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE),
                                   "Noise": forms.picture(g, noise, "MASKS")}, THREE, forms.LOOKS)
    for out, into in (("return", unreal.MaterialProperty.MP_BASE_COLOR), ("Glow", unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                      ("Skin", unreal.MaterialProperty.MP_NORMAL), ("Rough", unreal.MaterialProperty.MP_ROUGHNESS), ("Spec", unreal.MaterialProperty.MP_SPECULAR)):
        g.out((look, out), into)
    return look


def wet_all(noise) -> None:
    made, _ = coat(WET, lit=True)
    # HAIR IS STRIPS that are seen from both sides.
    fx.set_and_check(made, "two_sided", True)
    g = bodies.Graph(made)
    asked = told(g, {"BornAt": 0.0, "ClosesAt": NEVER, "Sheen": forms.SCALARS["Sheen"], "Edge": forms.SCALARS["Edge"]}, {})
    now, facing, view = (g.node(kind) for kind in (unreal.MaterialExpressionTime, unreal.MaterialExpressionVertexNormalWS, unreal.MaterialExpressionCameraVectorWS))
    g.out(code(g, WET_MOVES, {"FromCamera": from_camera(g)}, THREE), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    look = slime(g, WET_SKIN, asked, now, place_on_the_body(g), facing, view, noise)
    # ON HAIR ONLY WHERE A STRIP HAS HAIR: `MI_Void_WetAll_Cards`, which the game finds by its name (`CataclysmPlayerFigure::ForCards`).
    g.out(g.on_cards((look, "Cover"), noise, g.times), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    replace(f"{fx.MATERIALS}/{WET_ON_CARDS}")
    bodies.cards_instance(made, WET_ON_CARDS)


def eye_in_skin(_noise) -> None:
    """The forms' eye, whose model and text lie outside the repository: copied, and the one line of its text that grows it changed."""
    path, of = f"{fx.MATERIALS}/M_Void_EyeInSkin", f"{fx.MATERIALS}/M_Void_Eye"
    replace(path)
    made = unreal.EditorAssetLibrary.duplicate_asset(of, path) or fx.stop(f"{of} was not copied: `tools/generate_void_forms.py` makes it")
    asked, seen = [fx.LIBRARY.get_material_property_input_node(made, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)], set()
    found = None
    while asked and not found:
        node = asked.pop()
        if node is None or node.get_path_name() in seen:
            continue
        seen.add(node.get_path_name())
        if isinstance(node, unreal.MaterialExpressionCustom) and all(was in node.get_editor_property("code") for was in EYE_MOVES):
            found = node
        asked += list(fx.LIBRARY.get_inputs_for_material_expression(made, node))
    if not found:
        fx.stop(f"{of} has no node with the text that grows it, among {len(seen)}")
    found.set_editor_property("code", otherwise(found.get_editor_property("code"), EYE_MOVES))
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def stab_hole(noise) -> None:
    forms.material("StabHole", otherwise(forms.SLIT, HOLE_MOVES), otherwise(forms.TEAR_SKIN, HOLE_LOOKS), True, noise)


def shards_in(noise) -> None:
    forms.material("ShardsIn", otherwise(forms.STUCK, SHARDS_MOVES), otherwise(forms.SHARD_SKIN, SHARDS_LOOKS), False, noise)


def outline(noise) -> None:
    made, g = coat("M_Void_Outline", lit=False)
    asked = told(g, {"BornAt": 0.0, "ClosesAt": NEVER}, {"Middle": (0.0, 0.0, 0.0)})
    now, place = (g.node(kind) for kind in (unreal.MaterialExpressionTime, unreal.MaterialExpressionPreSkinnedPosition))
    away = forms.turned(g, code(g, OUTLINE_AWAY, {"P": place, "Middle": asked["Middle"]}, THREE), True)
    times = {name: asked[name] for name in ("BornAt", "ClosesAt")} | {"Now": now}
    g.out(code(g, OUTLINE_MOVES, times | {"To": away, "FromCamera": from_camera(g)}, THREE), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    behind = g.two(unreal.MaterialExpressionSubtract, g.node(unreal.MaterialExpressionSceneDepth), g.node(unreal.MaterialExpressionPixelDepth))
    look = code(g, OUTLINE_SKIN, times | {"Violet": asked["Violet"], "P": forms.carried(g, place), "Behind": behind, "Noise": forms.picture(g, noise, "MASKS")}, THREE,
                (("Glow", THREE), ("Cover", ONE)))
    g.out((look, "Glow"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((look, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


WET, WET_ON_CARDS = "M_Void_WetAll", "MI_Void_WetAll_Cards"
#: Each material and what makes it.
COATS = {"M_Void_Swells": swells, "M_Void_Outline": outline, WET: wet_all, "M_Void_EyeInSkin": eye_in_skin, "M_Void_StabHole": stab_hole, "M_Void_ShardsIn": shards_in}


def build() -> None:
    # THE MATERIALS ARE ONE EDITOR'S, as an effect is. ONLY WHAT IS NOT THERE: one that was accepted is not made anew with the others.
    missing = [name for name in COATS if not unreal.EditorAssetLibrary.does_asset_exist(f"{fx.MATERIALS}/{name}")]
    if missing and effects.claim("VoidDaggerCoats"):
        noise = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/T_FX_Noise") or fx.stop("T_FX_Noise is not there")
        for name in missing:
            COATS[name](noise)
        unreal.log(f"Built of the materials of the Void's dagger: {', '.join(missing)}.")
    effects.SYSTEMS = SYSTEMS
    effects.build()


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the looks of the Void's dagger raised {type(error).__name__}: {error}")
        sys.exit(1)
