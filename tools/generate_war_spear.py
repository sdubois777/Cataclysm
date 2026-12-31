"""Build what War's Spear leaves in the air and on the floor: fourteen effects of dust, grit, a little dark blood, one streak of pale steel and a hemp rope, and
the two floors its furrows and cracks are. In the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_war_spear.py     # again until its last line says nothing is left

It runs after `generate_war_effects.py`, whose materials and words it uses. It builds what has no file: to build one anew, remove its `.uasset` and run it
again.

THE THIRD ROUND, 2026-12-30. The second was filmed that afternoon and the coordinating session sent back four things, which are why this file reads as it
does. THE DUST WAS WHITE WITH HARD CURLS, and the material of its own that it was given for that (`M_War_Dust`) was seen in the game on 2026-12-31 as
cream-white lumps: IT IS THE SIMULATED DUST OF EVERY OTHER BLOW NOW (`MI_FX_Dust`, lit from the side the dungeon's sun stands on), in the colour of War's
other dust, and the rule against leaves and the cover rule hold for it (`effects.without_leaves`). THE CHIPS WERE PAPER CUT-OUTS: nothing here throws a stone or a clod any more, only grit below 7 cm; the stones are models that the game throws to
one side (`ACataclysmGroundLook::ThrowAFew`) and the collar of broken floor round a stake is a model too. THE THRUST STRUCK BEHIND ITS ENEMY: its streak is
part of what is played ON the enemy and ends there (`NS_War_Thrust_In`, `_Glances`), and the jet of dust is played only when nobody was struck
(`NS_War_Jab_Air`). THE LINES IN THE FLOOR WERE BLACK WIRE: `M_War_TornGround` and its two pictures (`tools/war_ground_pictures.py`). The measure is one picture
of 1280 by 720 from the game's camera, halved, in which a stranger names the thing, on a floor whose brightness is 72 of 255.

NOTHING HERE GLOWS, and none of it lays a floor or draws a ring (`docs/Skill_Looks.md`, "War"). The machines, the stakes, the shields and the bolts are models
(`CataclysmMinionBodiesWar.cpp`, `CataclysmWarSpearLooks.cpp`), and the floor that breaks is the floor itself (`CataclysmWarGround.cpp`).

HOW LARGE EACH IS: `_Jab` and `_Jab_Air` run along their own X for 300 cm, `_Hemp` for 400, and `_Bolt_Wake` and `_Dragged` for 1000; `_Stakes`, `_Stakes_Grown`,
`_Upheaved` and `_Clap` reach 200, 200, 100 and 40 cm from their middle; `_Gallop`, `_Thrown_Down`, `_Spear_Bleeds`, `_Thrust_In` and `_Thrust_Glances` are made for a
body 180 cm high.
`CataclysmSkillVisualsWarSpear.cpp` holds these sizes. THE GAME DRAWS ONE LARGER OR SMALLER BY ITS SCALE, places and speeds alike. A PUFF, A GRAIN AND A DROP KEEP
THEIR SIZE HOWEVER LARGE THE EFFECT IS DRAWN (`"size": "1.0"`): a trap that had grown to five metres threw chips like plates and one cloud three metres wide.
"""
from __future__ import annotations

import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import generate_ground_looks as looks  # noqa: E402
import generate_skill_effects as effects  # noqa: E402
import generate_war_effects as war  # noqa: E402
import generate_war_heavy as heavy  # noqa: E402

ALONG, BESIDE, EASE, NUMBER, OUT, S, THICK = effects.ALONG, effects.BESIDE, effects.EASE, effects.NUMBER, effects.OUT, effects.S, effects.THICK
on_the_floor = effects.on_the_floor
FADES, IRON, STEEL = war.FADES, war.IRON, war.STEEL

#: THE DUST OF THIS FLOOR, in the colour War's heavy blows give theirs and a little darker: its lit side is seen at about 120 of 255 over a floor of 72. NEVER
#: CREAM-WHITE (it was told (0.31, 0.265, 0.185) on a material of its own, and was seen as pale lumps) AND NEVER BLUE.
DUSTY = "MI_FX_Dust"
DUST = f"({heavy.PALE} * 0.85)"
#: THE BRIGHT MOMENT WHERE THE POINT MEETS A BODY, hot white-gold as Haymaker's (`effects.bright_moment`): the basic attack's blow was hardly seen.
HOT = "float3(1.0, 0.86, 0.55)"
#: GRIT THAT IS SEEN AS BROWN EARTH, in the colour it is told since 2026-12-30 (`MI_FX_Chunk` is a broken stone lit from four sides; before, a grain's
#: picture never reached its own colour and it was told up to (0.64, 0.63, 0.59): with the new material that is nearly white). No part above 0.13, as
#: a stone of this floor (`generate_war_effects.STONE`): 0.290 x 0.44 = 0.128.
GRIT = "(lerp(float3(0.105, 0.078, 0.052), float3(0.290, 0.225, 0.155), rand(1.0)) * 0.44)"
#: DARK OLD BLOOD, about (70, 14, 10) of 255: the second round's was the shared one times 2.4, and in the film it was red strokes.
OLD_BLOOD = "(float3(0.055, 0.0055, 0.0035) * (0.75 + rand(0.5)))"
#: A SPARK OF IRON ON IRON, pale and short.
PALE_SPARK = "(float3(1.0, 0.9, 0.72) * (2.0 + rand(2.5)))"


def rolls(burst: int, at: str, speed: str, wide: tuple = (60, 95), strong: float = 0.9, **more) -> dict:
    """Dust that is seen as dust in one picture: simulated clouds with soft edges, a side in the sun and one in shade. Gone after 0.8 to 1.2 s."""
    return {"material": DUSTY, "burst": burst, "life": (0.8, 1.2), "wide": wide, "tall": wide, "at": at, "speed": speed, "drag": 3.0, "size": "1.0",
            "colour": DUST, "alpha": f"{strong} * (1.0 - {{age}} * {{age}})", "grow": f"0.55 + 0.6 * {EASE}", "behind": True} | more


def jolt(wide: float, at: str, **more) -> dict:
    """The first three frames: the floor's dust jumps where something came through it. As small as what came."""
    return {"material": DUSTY, "burst": 1, "life": (0.1, 0.1), "wide": (wide, wide), "tall": (wide * 0.6, wide * 0.6), "at": at, "size": "1.0",
            "colour": DUST, "alpha": "0.7 * (1.0 - {age})", "grow": "0.6 + 0.6 * {age}"} | more


def grit(burst: int, at: str, speed: str, **more) -> dict:
    """Grains of 3 to 7 cm that jump and fall: what a stone floor gives off beside its stones, which are models."""
    return {"material": "MI_FX_Chunk", "burst": burst, "life": (0.3, 0.55), "wide": (3, 6), "tall": (4, 7), "at": at, "speed": speed, "falls": -980, "drag": 0.3,
            "tilt": 180, "spin": 460, "size": "1.0", "colour": GRIT, "alpha": FADES, "grow": "1.0 - 0.2 * {age}"} | more


def blood(burst: int, at: str, speed: str, **more) -> dict:
    """Drops of 2 to 5 cm, dark."""
    return {"material": war.DROP, "burst": burst, "life": (0.3, 0.5), "wide": (2, 5), "tall": (3, 8), "at": at, "speed": speed, "falls": -950, "drag": 0.5,
            "along": True, "size": "1.0", "colour": OLD_BLOOD, "alpha": FADES, "grow": "1.0 - 0.3 * {age}"} | more


#: THE STREAK OF PALE STEEL along the last 1.4 m of the shaft, for a seventh of a second, whose far end is at `ends` on the effect's own X. HALF AS WIDE AGAIN
#: AND NEARLY TWICE AS BRIGHT as it was until 2026-12-31: the basic attack was hardly seen.
def streak(ends: str, follows: bool) -> dict:
    return {
        "Streak": {"material": STEEL, "burst": 1, "life": (0.14, 0.14), "wide": (14, 14), "tall": (140, 140), "at": f"float3({ends} - 70.0 / {S}, 0.0, 14.0 / {S})", "speed": "float3(5, 0, 0)",
                   "follows": follows, "along": True, "size": f"float2({THICK}, 1.0)", "colour": f"{IRON} * 2.6", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
        "Sheen": {"material": STEEL, "burst": 2, "life": (0.1, 0.12), "wide": (20, 28), "tall": (120, 140),
                  "at": f"float3({ends} - 72.0 / {S}, (rand(2.0) - 1.0) * 3.0 / {S}, (12.0 + rand(4.0)) / {S})", "speed": "float3(5, 0, 0)", "follows": follows, "along": True,
                  "size": f"float2({THICK}, 1.0)", "colour": f"{IRON} * 0.6", "alpha": "0.7 * (1.0 - {age})", "grow": "1.0 - 0.2 * {age}", "behind": True},
    }


#: WHERE IMPALER'S FIVE STAKES COME OUT ROUND WHOEVER STEPPED ON IT: about a fifth of a turn apart and 34 to 46 cm from that enemy
#: (`StakesStand` in `CataclysmMinionBodiesWar.cpp`), each of a strength of its own, so that five are seen and no ring. NOT FARTHER OUT WHERE THE BLOW REACHES
#: FARTHER: the stakes stand where they stand, so the place is divided by the scale.
STAKE = f"floor(fmod({NUMBER}, 5.0))"
LOT = f"frac(sin({STAKE} * 78.233 + 1.7) * 437.58)"
STAKE_WAY = f"float3(cos(0.14 + {STAKE} * 1.26), sin(0.14 + {STAKE} * 1.26), 0.0)"
AT_A_STAKE = f"{STAKE_WAY} * ((34.0 + 12.0 * {LOT} + rand(8.0)) / {S})"
STRONG = f"(0.55 + 0.45 * {LOT})"
#: AND WHERE THE TWENTY-FOUR OF ONE THAT GREW WHILE IT WAITED STAND, round its plate: `ACataclysmSpearPiece::MakeTips`, to the figure. The effect is turned as the
#: trap's own lot turns them, and is as large as the trap has grown: a tip farther out than that has not come, and gives off nothing.
TIPS, TIPS_FROM, TIPS_TO = 24.0, 220.0, 480.0
TIP = f"floor(fmod({NUMBER}, {TIPS}))"


def lot_of(number: str, salt: float) -> str:
    """`Lot` in `CataclysmWarSpearLooks.cpp`: differs for each number and is the same every time."""
    return f"frac(abs(sin(({number} + 1.0) * 12.9898 + {salt}) * 437.585))"


TIP_OUT = f"sqrt(lerp({TIPS_FROM ** 2}, {TIPS_TO ** 2}, ({TIP} + 0.15 + 0.7 * {lot_of(TIP, 3.1)}) / {TIPS}))"
TIP_ROUND = f"radians(137.5 * {TIP} + 34.0 * ({lot_of(TIP, 7.7)} - 0.5))"
AT_A_TIP = f"float3(cos({TIP_ROUND}), sin({TIP_ROUND}), 0.0) * ({TIP_OUT} / {S})"
TIP_HAS_COME = f"step({TIP_OUT}, 200.0 * {S} + 1.0)"
#: Where each of the eight pictures of the ring's dust stands round the plate, in turn, none exactly opposite another.
RING_ROUND = f"radians(45.0 * {NUMBER} + 20.0 * frac({NUMBER} * 0.618034))"
#: AS HIGH AS IT WAS MADE under a small machine too, or nearly: what rises is faster by this where the game draws the effect smaller.
RISES = BESIDE
#: WHEN A BOLT PASSES A PLACE ON ITS WAY: it flies 4,000 cm a second (`game/Data/MinionTypes.csv`, Ballista), and the way is 1,000 cm long at scale one.
BOLT_PASSES = f"({ALONG} * {S} * 0.25)"
#: HEMP, pale and dry: about (170, 156, 128) of 255 on the floor's 72.
HEMP = "float3(0.40, 0.33, 0.22)"
#: How taut a rope is, from 0 to 1 (`FCataclysmVisualPlace::Strength`): it sags to the floor while it is slack.
TAUT = effects.FULL
ROPE_AT = f"float3({ALONG} * 400.0, 0.0, -88.0 * 4.0 * {ALONG} * (1.0 - {ALONG}) * (1.0 - {TAUT}))"
ROPE_LEANS = f"float3(4.0, 0.0, -3.5 * (1.0 - 2.0 * {ALONG}) * (1.0 - {TAUT}))"
#: WHEN A MACHINE THAT IS DRAGGED PASSES A PLACE ON ITS WAY: its rope is taut for 0.15 seconds first (`UCataclysmMinionBodyComponent::RopeIsTautSeconds`), then
#: it slides a tenth of a second and a fortieth more for each metre, 0.35 at most (`IsPulledHere`). The way is 1,000 cm long at scale one.
DRAG_PASSES = f"(0.15 + {ALONG} * min(0.1 + 0.25 * {S}, 0.35))"
#: TO ONE SIDE: what a thing that breaks through the floor throws up leaves along the effect's own X, which the game turns another way for each.
ASIDE = "float3(1.0, (rand(2.0) - 1.0) * 0.35, 0.0)"

SYSTEMS = {
    # THE BASIC ATTACK, EVERY THRUST, 300 cm along X: only the half step that goes with it. What the point does is played where it ends: on the enemy, or in the air.
    "NS_War_Jab": {
        # NO CLOUD: the place of a jab is under 0.6 m, and there only grit is thrown (the coordinating session, 2026-12-31). Its two puffs were "small
        # clumps". The jolt of its first three pictures stays.
        "Scuff": jolt(40, "float3(46.0, 10.0, 0.0) + " + on_the_floor("8.0"), follows=True),
        # THIRTY OF 5 TO 9 cm: of eighteen half as large nothing was seen in the game (2026-12-31).
        "Grains": grit(30, "float3(46.0, 10.0, 0.0) + " + on_the_floor("4.0"), f"{OUT} * (40.0 + rand(60.0)) + float3(50.0, 0.0, 60.0 + rand(60.0))", follows=True, wide=(5, 9), tall=(6, 11)),
    },
    # A THRUST THAT STRUCK NOBODY, 300 cm along X, which is as far as the spear reaches: the streak of steel along its last 1.4 m, THEN a jet of dust from the POINT,
    # about a metre long, that stops as hard as the arm does.
    "NS_War_Jab_Air": streak("300.0", True) | {
        "Jet": rolls(5, f"float3(300.0 - (4.0 + rand(34.0)) / {S}, (rand(2.0) - 1.0) * 7.0, 12.0 + (rand(2.0) - 1.0) * 6.0)",
                     "float3(420.0 + rand(380.0), (rand(2.0) - 1.0) * 30.0, (rand(2.0) - 1.0) * 24.0)", (30, 50), 0.8, after=0.07, life=(0.3, 0.5), drag=7.0, follows=True),
        "Grains": grit(6, "float3(292.0, (rand(2.0) - 1.0) * 6.0, 12.0)", "float3(360.0 + rand(380.0), (rand(2.0) - 1.0) * 80.0, 20.0 + rand(80.0))", after=0.07, follows=True, drag=1.8),
    },
    # THE POINT GOES INTO FLESH, on a body 180 cm high, +X away from whoever thrusts: THE STREAK ENDS AT THE BODY, 26 cm before its middle, and on its far side ten to fourteen dark drops and
    # two short strings that tear leave in a narrow fan; a few small dark spots lie on the floor behind it for a second. NO DUST: nothing struck the floor.
    # WHERE THE POINT GOES IN, Haymaker's bright moment: seven torn rays and a small hot middle, full for 0.05 s and gone at 0.12 s.
    # EVERY PLACE IN IT IS IN THE EFFECT'S OWN SPACE (`follows`): without that the streak lay along the world's X whichever way the thrust went, behind the enemy
    # again for a thrust to the left, and the spots of blood on the wrong side of it (the readers of 2026-12-30).
    "NS_War_Thrust_In": streak("-26.0", True) | effects.bright_moment("float3(-26.0, 0.0, 14.0)", HOT, level=False) | {
        "Drops": blood(12, "float3(26.0, (rand(2.0) - 1.0) * 4.0, 12.0 + rand(6.0))", "float3(150.0 + rand(260.0), (rand(2.0) - 1.0) * 70.0, 40.0 + rand(140.0))", follows=True),
        "Strings": blood(2, "float3(28.0, (rand(2.0) - 1.0) * 3.0, 14.0)", "float3(240.0 + rand(90.0), (rand(2.0) - 1.0) * 40.0, 60.0 + rand(60.0))", wide=(1.6, 2.4),
                         tall=(22, 34), life=(0.22, 0.3), drag=3.0, alpha="1.0 - {age}", grow="1.0 - 0.6 * {age}", follows=True),
        "Spots": {"material": war.DROP, "burst": 5, "after": 0.22, "life": (1.0, 1.2), "wide": (3, 7), "tall": (3, 6), "floor": True, "follows": True, "tilt": 180, "size": "1.0",
                  "at": "float3(70.0 + rand(120.0), (rand(2.0) - 1.0) * 40.0, 0.6)", "colour": f"{OLD_BLOOD} * 0.8", "alpha": FADES, "grow": "1.0 + 0.0 * {age}"},
    },
    # THE POINT MEETS HEAVY ARMOR, the same body: the streak ends there, and in place of blood a short pale spark leaves on the far side.
    "NS_War_Thrust_Glances": streak("-26.0", True) | effects.bright_moment("float3(-26.0, 0.0, 14.0)", HOT, level=False) | {
        "Sparks": war.sparks(7, "float3(-22.0, 0.0, 14.0)", "float3(160.0 + rand(300.0), (rand(2.0) - 1.0) * 170.0, 20.0 + rand(170.0))", life=(0.1, 0.22), wide=(2, 4),
                             tall=(12, 26), size="1.0", colour=PALE_SPARK, follows=True),
    },
    # WHERE A STAKE OR A CHARGE'S POINT GOES INTO FLESH, on a body 180 cm high, +X away from where it came: a little dark blood, most of it back the way it came. For
    # the stakes of the Impaler and for the moment in which a Cavalry Charge catches its load. IT STAYS WHERE IT WAS SHED when the body is carried on.
    "NS_War_Spear_Bleeds": {
        "Spurt": blood(11, f"float3(-18.0, (rand(2.0) - 1.0) * 5.0, 12.0) / {S}", "float3(-(120.0 + rand(230.0)), (rand(2.0) - 1.0) * 110.0, 50.0 + rand(150.0))", follows=True),
        "Through": blood(4, f"float3(16.0, 0.0, 14.0) / {S}", "float3(90.0 + rand(160.0), (rand(2.0) - 1.0) * 70.0, 30.0 + rand(90.0))", drag=2.0, follows=True),
        "Start": blood(3, f"float3(-14.0, 0.0, 12.0) / {S}", "float3(-(200.0 + rand(100.0)), (rand(2.0) - 1.0) * 60.0, 30.0 + rand(40.0))", life=(0.08, 0.12), follows=True),
    },
    # IMPALER GOES OFF, 200 cm, ROUND THE ENEMY THAT STEPPED ON IT: where each of the five stakes breaks out, a puff of dust 60 to 80 cm high and grit. Its middle is
    # that enemy. The stones that fly are models (`FCataclysmWarSpearLooks`).
    "NS_War_Stakes": {
        "Jolts": jolt(92, f"{AT_A_STAKE} + " + on_the_floor("10.0"), follows=True) | {"burst": 5},
        "Puffs": rolls(10, f"{AT_A_STAKE} + {OUT} * rand(9.0) / {S} + " + on_the_floor("24.0"),
                       f"({STAKE_WAY} * (20.0 + rand(40.0)) + float3(0.0, 0.0, (80.0 + rand(50.0)) * {STRONG})) / {S}", (92, 120), 0.9, drag=3.4, follows=True),
        "Grit": grit(25, f"{AT_A_STAKE} + {OUT} * rand(8.0) / {S} + " + on_the_floor("6.0"), f"({STAKE_WAY} * (30.0 + rand(90.0)) + float3(0.0, 0.0, 190.0 + rand(150.0))) / {S}",
                     follows=True),
        # WHAT FALLS BACK as they sink again, 0.8 seconds after they came (`StakesSinkBackAfterSeconds`).
        "Settles": rolls(5, f"{AT_A_STAKE} + " + on_the_floor("14.0"), f"{OUT} * (20.0 + rand(30.0)) + float3(0.0, 0.0, 16.0 + rand(30.0))", (92, 120), 0.55, after=0.8,
                         life=(0.4, 0.7), follows=True),
    },
    # THE TWENTY-FOUR OF AN IMPALER THAT GREW, 200 cm, round its plate: EACH STAKE HAS ITS OWN SMALL ONE AT ITS FOOT as it comes out whole, a puff 60 to 80 cm high and
    # grit to one side, of the size it would have at any other trap. Nothing in the middle.
    "NS_War_Stakes_Grown": {
        "Jolts": jolt(92, f"{AT_A_TIP} + " + on_the_floor("10.0"), follows=True) | {"burst": 24, "alpha": f"0.7 * {TIP_HAS_COME} * (1.0 - {{age}})"},
        # ONE CLOUD ALONG THE RING and none at each stake: eight of the wall's pictures, half over each other, in the middle of the ring that came out
        # (from 220 cm to the 200 cm the effect is played for). Forty-eight small puffs were "popcorn", and four pictures over a ring of 4 m stood
        # each alone, "a lump cut out with scissors" (the coordinating session, 2026-12-31).
        "Puffs": {"material": DUSTY, "burst": 8, "life": (0.7, 0.7), "wide": (120, 180), "tall": (96, 144), "size": "1.0", "follows": True,
                  "at": f"float3(cos({RING_ROUND}), sin({RING_ROUND}), 0.0) * ((220.0 + 200.0 * {S}) * 0.5 / {S}) + " + on_the_floor("40.0"),
                  "speed": f"float3(0.0, 0.0, 30.0 + rand(30.0)) / {S}", "drag": 3.4, "tilt": 35, "colour": DUST, "behind": True,
                  "alpha": f"{effects.ONE_CLOUD_SHOWS} * (1.0 - {{age}} * {{age}})", "grow": f"0.7 + 0.4 * {EASE}"},
        "Grit": grit(96, f"{AT_A_TIP} + {OUT} * rand(8.0) / {S} + " + on_the_floor("6.0"), f"({ASIDE} * (40.0 + rand(110.0)) + float3(0.0, 0.0, 190.0 + rand(150.0))) / {S}",
                     follows=True)
        | {"alpha": f"{TIP_HAS_COME} * ({FADES})"},
    },
    # THE FLOOR HEAVES WHERE A MACHINE COMES UP, 100 cm: dust stands 2 m high over it for 0.8 seconds, rolled shapes one over another, and more of it low and to
    # one side (+X): the game turns each another way, so that no two of the five of Iron Fortress are the same. The stones are models. THAT SIDE TURNS WITH
    # THE EFFECT (`follows`) since the fourth round: without it all five were thrown toward the world's +X, however each was turned.
    "NS_War_Upheaved": {
        "Jolt": jolt(120, on_the_floor("24.0")),
        "Stands": rolls(8, f"{OUT} * (10.0 + rand(50.0)) + " + on_the_floor("30.0"), f"{OUT} * (30.0 + rand(60.0)) + float3(rand(90.0), 0.0, (430.0 + rand(260.0)) * {RISES})",
                        (70, 110), 0.9, drag=3.0, follows=True),
        "Low": rolls(4, f"{OUT} * (30.0 + rand(50.0)) + " + on_the_floor("22.0"), f"{OUT} * (120.0 + rand(120.0)) + float3(60.0 + rand(120.0), 0.0, 20.0 + rand(40.0))", (60, 90),
                     0.75, life=(0.6, 0.9), follows=True),
        "Grit": grit(16, f"{OUT} * (14.0 + rand(58.0)) + " + on_the_floor("5.0"), f"{OUT} * (50.0 + rand(130.0)) + float3(rand(150.0), 0.0, (220.0 + rand(280.0)) * {RISES})",
                     follows=True),
    },
    # A PLANK SHIELD CLAPS UP, 40 cm: dust is pressed out ahead of it (+X) and rolls up to the knee.
    "NS_War_Clap": {
        "Jolt": jolt(60, "float3(8.0, 0.0, 0.0) + " + on_the_floor("12.0"), follows=True),
        # ITS PLACE IS UNDER 1.2 m, SO THERE IS NO CLOUD: the dust jumps for the first pictures only, and grit and flecks of oak are what is seen
        # (nothing but six grains was left of it; the coordinating session, 2026-12-31).
        "Ahead": jolt(105, f"float3(38.0, 0.0, 0.0) / {S} + " + on_the_floor("16.0"), follows=True, life=(0.12, 0.12)),
        "Oak": grit(9, f"float3(4.0, (rand(2.0) - 1.0) * 24.0, 0.0) / {S} + " + on_the_floor("34.0 + rand(40.0)"), "float3(60.0 + rand(150.0), (rand(2.0) - 1.0) * 120.0, 30.0 + rand(130.0))",
                    follows=True, colour="lerp(float3(0.110, 0.070, 0.038), float3(0.260, 0.176, 0.102), rand(1.0))", wide=(3, 6), tall=(8, 17)),
        "Grit": grit(36, f"float3(4.0, (rand(2.0) - 1.0) * 26.0, 0.0) / {S} + " + on_the_floor("4.0"), "float3(30.0 + rand(190.0), (rand(2.0) - 1.0) * 110.0, 80.0 + rand(170.0))",
                     follows=True, wide=(5, 10), tall=(6, 12)),
    },
    # CAVALRY CHARGE, as long as it runs: dust from under the feet, about a metre high, that stays behind the runner, and grit. SIZED BY HAND: the rule
    # against leaves would make three a second of it, 2 m wide, and a runner leaves those behind as single clouds 3 m apart.
    "NS_War_Gallop": {
        "Dust": {"material": DUSTY, "rate": 14, "life": (0.7, 1.0), "wide": (92, 125), "tall": (92, 125), "at": f"{OUT} * rand(24.0) + " + on_the_floor("30.0"),
                 "speed": f"{OUT} * (30.0 + rand(60.0)) + float3(0.0, 0.0, 70.0 + rand(60.0))", "drag": 1.6, "size": "1.0", "colour": DUST,
                 "alpha": "0.85 * (1.0 - {age} * {age})", "grow": f"0.55 + 0.6 * {EASE}", "behind": True},
        "Grit": {"material": "MI_FX_Chunk", "rate": 30, "life": (0.3, 0.55), "wide": (3, 6), "tall": (4, 7), "at": f"{OUT} * rand(18.0) + " + on_the_floor("5.0"),
                 "speed": f"{OUT} * (40.0 + rand(110.0)) + float3(0.0, 0.0, 110.0 + rand(170.0))", "falls": -900, "tilt": 180, "spin": 460, "size": "1.0", "colour": GRIT,
                 "alpha": FADES, "grow": "1.0 - 0.2 * {age}"},
    },
    # ITS LOAD IS SLAMMED ONTO ITS BACK, once the body is down: dust shoots out from under it to the sides, flat, grit jumps, and a little dark blood. The stones that
    # jump are models, and the stone under it is the floor itself. THE DUST IS THE RECIPE'S (`effects.thrown_dust`), 2.4 m far: it was ten single clouds in a ring, then one wave.
    "NS_War_Thrown_Down": {
        "Jolt": jolt(170, on_the_floor("20.0")),
        "Pressed": effects.thrown_dust(240.0, heavy.WAVE_DUST),
        "Grit": grit(22, f"{OUT} * (24.0 + rand(40.0)) + " + on_the_floor("6.0"), f"{OUT} * (80.0 + rand(240.0)) + float3(0.0, 0.0, 200.0 + rand(300.0))"),
        "Drops": blood(10, f"{OUT} * 8.0 + " + on_the_floor("34.0"), f"{OUT} * (50.0 + rand(140.0)) + float3(0.0, 0.0, 90.0 + rand(130.0))"),
    },
    # A BALLISTA'S BOLT FLIES, 1000 cm along X from the bow to what it is shot at: A LOW VEIL OF DUST is drawn up from the floor under its way, no faster than the bolt
    # passes, and hangs there for less than a second. NO SINGLE PUFFS: each piece of it is four times as long as it is high and lies over the next. The bolt itself is
    # a model (`FCataclysmMinionBody::ShotFliesAs`).
    "NS_War_Bolt_Wake": {
        # ONE THIN STREAK ALONG THE WAY (`effects.one_trail`), each piece of it there when the bolt has passed it. Eighteen flat pictures were "eight stacked
        # stripes", five soft ones "round blurred spots", and seven of 1.2 to 1.6 m "a row of dots" (the coordinating session, 2026-12-31).
        "Veil": {"material": DUSTY, "burst": 26, "life": (0.5, 0.8), "wide": (50, 90), "tall": (40, 70), "at": f"float3({ALONG} * 1000.0, (rand(2.0) - 1.0) * 14.0 * {BESIDE}, 0.0) + " + on_the_floor("30.0"),
                 "follows": True, "speed": f"float3(30.0, (frac({NUMBER} * 0.7548777) - 0.5) * 90.0, 16.0)", "drag": 2.0, "size": THICK, "colour": DUST,
                 "alpha": f"(Particles.Age < {ALONG} * {S} * 0.25 ? 0.0 : 0.7) * (1.0 - {{age}})", "grow": f"0.7 + 0.4 * {EASE}", "behind": True},
        "Start": jolt(60, "float3(20.0, 0.0, 0.0) + " + on_the_floor("14.0"), follows=True),
        "Grit": {"material": "MI_FX_Chunk", "burst": 22, "life": (0.6, 0.9), "wide": (3, 6), "tall": (4, 7),
                 # IT NEITHER JUMPS NOR FALLS: every grain is made as the bolt leaves and shown as it passes, up to a quarter of a second later, and one that
                 # fell was under the floor by then, so the far half of the way had none.
                 "at": f"float3({ALONG} * 1000.0, (rand(2.0) - 1.0) * 10.0 * {BESIDE}, 0.0) + " + on_the_floor("4.0"), "speed": "float3(20.0 + rand(40.0), (rand(2.0) - 1.0) * 20.0, 2.0 + rand(5.0))",
                 "drag": 2.0, "tilt": 180, "follows": True, "size": "1.0", "colour": GRIT, "alpha": f"(Particles.Age < {BOLT_PASSES} ? 0.0 : 1.0 - {{age}} * {{age}})",
                 "grow": "1.0 - 0.2 * {age}"},
        # CHIPS OF THE FLOOR ALONG THE WAY, thrown up and aside as the bolt passes each: the grit alone was too fine to be seen from the game's camera.
        "Chips": {"material": "MI_FX_Chunk", "burst": 14, "life": (0.7, 0.95), "wide": (8, 15), "tall": (9, 17),
                  "at": f"float3({ALONG} * 1000.0, (rand(2.0) - 1.0) * 14.0 * {BESIDE}, 0.0) + " + on_the_floor("6.0"),
                  "speed": "float3(30.0 + rand(60.0), (rand(2.0) - 1.0) * 70.0, 6.0 + rand(10.0))", "drag": 2.0, "tilt": 180, "spin": 300, "follows": True, "size": "1.0",
                  "colour": GRIT, "alpha": f"(Particles.Age < {BOLT_PASSES} ? 0.0 : 1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.2 * {age}"},
    },
    # THE ROPE A MACHINE IS DRAGGED BY, 400 cm along X, from the machine to its player's hands: PALE HEMP, 5 cm THICK however long it is, there at once and
    # straight while it pulls. `User.Strength`: how taut it is.
    "NS_War_Hemp": {
        "First": {"material": STEEL, "burst": 34, "life": (0.3, 0.4), "wide": (5, 5.5), "tall": (30, 30), "at": ROPE_AT, "speed": ROPE_LEANS, "follows": True, "along": True,
                  "size": f"float2(1.0, {S})", "colour": f"{HEMP} * (0.75 + rand(0.4))", "alpha": "1.0 - pow({age}, 4.0)", "grow": "1.01 - 0.02 * {age}"},
        "Rope": {"material": STEEL, "rate": 110, "life": (0.4, 0.42), "wide": (5, 5.5), "tall": (30, 30), "at": ROPE_AT, "speed": ROPE_LEANS, "follows": True, "along": True,
                 "size": f"float2(1.0, {S})", "colour": f"{HEMP} * (0.75 + rand(0.4))", "alpha": "min(1.0, {age} * 5.0) * (1.0 - pow({age}, 4.0))", "grow": "1.01 - 0.02 * {age}"},
        # AS IT GOES TAUT, a little dust springs off it along its whole length, and falls.
        "Springs": {"material": DUSTY, "burst": 8, "life": (0.3, 0.5), "wide": (14, 24), "tall": (14, 24), "at": ROPE_AT, "speed": "float3(0.0, (rand(2.0) - 1.0) * 30.0, 20.0 - rand(50.0))",
                    "follows": True, "drag": 0.8, "falls": -120, "size": "1.0", "colour": DUST, "alpha": f"0.7 * pow({TAUT}, 6.0) * (1.0 - {{age}})",
                    "grow": f"0.6 + 0.5 * {EASE}"},
        "Jolt": jolt(30, "float3(396.0, 0.0, 0.0)", follows=True),
    },
    # A MACHINE IS DRAGGED OVER THE FLOOR, 1000 cm along X from where it stood to where it is hauled: dust rises BEHIND it as it passes, knee high, and
    # grit is thrown aside out of the furrow its feet tear, low over the floor. Nothing before it.
    "NS_War_Dragged": {
        "Behind": {"material": DUSTY, "burst": 16, "life": (1.1, 1.5), "wide": (50, 80), "tall": (50, 80),
                   "at": f"float3({ALONG} * 1000.0, (rand(2.0) - 1.0) * 26.0 * {BESIDE}, 0.0) + " + on_the_floor("22.0"),
                   "speed": "float3(60.0 + rand(120.0), (rand(2.0) - 1.0) * 50.0, 30.0 + rand(50.0))", "drag": 2.4, "follows": True, "size": "1.0",
                   "colour": DUST, "alpha": f"(Particles.Age < {DRAG_PASSES} ? 0.0 : 0.85 * (1.0 - {{age}} * {{age}}))", "grow": f"0.55 + 0.6 * {EASE}",
                   "behind": True},
        "Start": jolt(70, "float3(10.0, 0.0, 0.0) + " + on_the_floor("14.0"), follows=True) | {"after": 0.15},
        "Grit": {"material": "MI_FX_Chunk", "burst": 26, "life": (0.8, 1.1), "wide": (3, 6), "tall": (4, 7),
                 "at": f"float3({ALONG} * 1000.0, (rand(2.0) - 1.0) * 24.0 * {BESIDE}, 0.0) + " + on_the_floor("4.0"),
                 # NOR HERE, for the same reason: shown up to half a second after it was made.
                 "speed": "float3(40.0 + rand(90.0), (rand(2.0) - 1.0) * 70.0, 3.0 + rand(6.0))", "drag": 1.6, "tilt": 180, "follows": True, "size": "1.0",
                 "colour": GRIT, "alpha": f"(Particles.Age < {DRAG_PASSES} ? 0.0 : 1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.2 * {age}"},
    },
}

# the floor its furrows and cracks are --------------------------------------------------------------------------------------------------------------------------

TORN = "M_War_TornGround"
#: One band of a picture of a whole way, as a share of the picture's height (`BAND_ROWS` of 1024 in `tools/war_ground_pictures.py`), and of the decal's width,
#: which the game makes as narrow (`ACataclysmGroundLook::BandShare`).
BAND_STEP = 328 / 1024
#: WHAT `M_War_TornGround` ASKS BESIDE THE NUMBERS OF `M_FX_BrokenGround`. `Scratched`: how light the stone is where it is only scratched or just below the floor, and
#: `Deepest` at its bottom, between `DarkFrom` and `DarkTo` of its depth. `Shallow`: how much of a shallow place is that stone and not the floor seen through it.
#: `Band` -1, 0 or 1 and `Mirror` 0 or 1: which of the picture's three ways is drawn, and whether its sides are changed over. The game sets both, and `Spread`,
#: the seconds what tears it takes from one end of this piece to the other.
TORN_SCALARS = {"Scratched": 0.17, "Deepest": 0.025, "DarkFrom": 0.30, "DarkTo": 0.72, "Shallow": 0.78, "Band": 0.0, "Mirror": 0.0}
#: THE TWO FLOORS. Lit stone comes out in the films about 1.3 times as bright as it is said (the tops of the grey slabs, 0.13, were 125 of 255), and the floor of
#: 72 is then about 0.07.
#: `Furrow`: PALE SCRATCHED STONE, 110 to 130 of 255, and only its deepest third dark, 30 to 45 and never black.
#: `Crack`: darker than the floor from its edge on; the wall toward the sun 50 to 70, only its bottom 20 to 30.
#: ALL FOUR COLOURS ARE JUDGEMENTS until a film shows them.
TORN_LOOKS = {"Furrow": {"Steps": 20.0, "Char": 0.0, "Scratched": 0.17, "Deepest": 0.025, "DarkFrom": 0.30, "DarkTo": 0.72, "Shallow": 0.78},
              "Crack": {"Steps": 28.0, "Char": 0.0, "Scratched": 0.042, "Deepest": 0.0085, "DarkFrom": 0.5, "DarkTo": 0.92, "Shallow": 0.6}}
#: WHAT IS SAID OTHERWISE THAN IN `M_FX_BrokenGround`, each once (twice, the slopes): the words before and after.
TORN_DIFFERS = (
    # IT DOES NOT GROW FROM ITS MIDDLE: it runs from one end to the other, which the picture's order says.
    ("float Grow = 1.7 * saturate(Age / Spread);", "float Grow = 1.7;", 1),
    ("Cover = 0; N = float3(0, 0, 1); Glow = 0;",
     f"Cover = 0; N = float3(0, 0, 1); Glow = 0;\n// ONE OF THE PICTURE'S THREE BANDS, its sides changed over or not: the decal is as narrow as a band.\n"
     f"float Flip = Mirror > 0.5 ? -1.0 : 1.0;\nUV.y = 0.5 + (UV.y - 0.5) * {BAND_STEP} * Flip + Band * {BAND_STEP};", 1),
    ("float Out = length(UV - 0.5) / 0.4;", "float Out = abs(UV.x - 0.5) / 0.4;", 1),
    ("float2 Shift = float2(dot(Along, Across), dot(Along, Down));", "float2 Shift = float2(dot(Along, Across), dot(Along, Down) * Flip);", 1),
    ("(b.rg - 0.5)", "((b.rg - 0.5) * float2(1, Flip))", 2),
    # SCRATCHED STONE IS PALER THAN THE FLOOR and only what is deep is dark: all one dark grey, a furrow a hand wide was a black wire from the game's camera.
    ("float Own = a.a * lerp(0.38, 0.9, smoothstep(0.04, 0.35, High)) * (1 - Top) * saturate(Still * 3);",
     "float Own = a.a * lerp(Shallow, 1.0, smoothstep(0.03, 0.3, High)) * (1 - Top) * saturate(Still * 3);", 1),
    ("float Dim = lerp(1, (0.14 + 0.86 * b.b) * (1 - lerp(0.85, 0.4, Top) * smoothstep(0.12, 0.92, High)) * (1 - 0.28 * a.a * (1 - Top)), Still);",
     "float Dim = lerp(1, (0.5 + 0.5 * b.b) * (1 - 0.4 * Top * smoothstep(0.12, 0.92, High)), Still);", 1),
    ("float3 Stone = float3(0.088, 0.083, 0.078) * Light * (1 - Char) * (1 - 0.8 * Soot);",
     "float3 Stone = lerp(float3(1.0, 0.92, 0.80) * Scratched, float3(1.0, 0.90, 0.78) * Deepest, smoothstep(DarkFrom, DarkTo, High)) * (0.78 + 0.44 * q.b) * (1 - 0.8 * Soot);", 1),
)


def torn_words() -> str:
    """The broken ground's own words with what differs for a way that is torn. A STOP if one of them is no longer there: it would be the old floor under a new name."""
    words = looks.GROUND
    for was, now, times in TORN_DIFFERS:
        if words.count(was) != times:
            fx.stop(f"the broken ground's words are not as they were: {was!r} is there {words.count(was)} times and not {times}")
        words = words.replace(was, now)
    return words


def needed() -> list[str]:
    return [f"{fx.MATERIALS}/{name}" for name in (TORN, *(f"MI_War_Ground_{look}" for look in TORN_LOOKS))]


def torn_ground() -> None:
    """`M_War_TornGround`, built as `generate_ground_looks.ground` builds the broken ground, and its two floors with their pictures."""
    for look in TORN_LOOKS:
        looks.replace(f"{fx.MATERIALS}/MI_War_Ground_{look}")
    looks.replace(f"{fx.MATERIALS}/{TORN}")
    found = heavy.pictures(TORN_LOOKS)
    made = fx.create(TORN, fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    # TRANSLUCENT FIRST, A DECAL SECOND, as `generate_burning_floor.soot` does: a decal that is still opaque does not compile, and for that
    # moment the material was counted as a fault of the run that made it (2026-12-30).
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    fx.set_and_check(made, "material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    fx.set_and_check(made, "tangent_space_normal", False)
    g = fx.Graph(made)
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "V": g.node(unreal.MaterialExpressionCameraVectorWS), "Now": g.node(unreal.MaterialExpressionTime),
             "Fire": looks.fire(g)}
    for letter in "AB":
        asked[letter] = g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=letter, texture=found[f"T_Ground_War_Furrow_{letter}"],
                               sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    for name, picture, kind in (("Noise", "T_FX_Noise", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS), ("Crust", looks.ROCK, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)):
        asked[name] = g.node(unreal.MaterialExpressionTextureObject, texture=unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{picture}") or fx.stop(f"{picture} is not there"),
                             sampler_type=kind)
    for name, value in (looks.SCALARS | TORN_SCALARS).items():
        asked[name] = g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)
    its = looks.code(g, torn_words(), asked, looks.THREE, (("Cover", looks.ONE), ("N", looks.THREE), ("Glow", looks.THREE)))
    g.out((its, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((its, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    g.out((its, "N"), unreal.MaterialProperty.MP_NORMAL)
    g.out((its, "Glow"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.number(0.92), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.2), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    for look, values in TORN_LOOKS.items():
        one = fx.create(f"MI_War_Ground_{look}", fx.MATERIALS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        fx.LIBRARY.set_material_instance_parent(one, made)
        for letter in "AB":
            picture = found[f"T_Ground_War_{look}_{letter}"]
            fx.LIBRARY.set_material_instance_texture_parameter_value(one, letter, picture)
            if fx.LIBRARY.get_material_instance_texture_parameter_value(one, letter) != picture:
                fx.stop(f"MI_War_Ground_{look}: the picture {letter} was not set")
        for name, value in values.items():
            fx.LIBRARY.set_material_instance_scalar_parameter_value(one, name, value)
            if abs(fx.LIBRARY.get_material_instance_scalar_parameter_value(one, name) - value) > 1e-4:
                fx.stop(f"MI_War_Ground_{look}: {name} did not take {value}")
        fx.LIBRARY.update_material_instance(one)
        fx.save(one)


#: ONE AT EACH STAKE: a puff where each of the Impaler's five stakes breaks out, and where each of the twenty-four of one that grew does. They are
#: 92 cm and more, sized by hand, so that no simulated cloud is drawn as a scrap.
#: NO LEAVES: a simulated cloud drawn small becomes fewer, larger pictures (`generate_skill_effects.massed`).
SYSTEMS = effects.without_leaves(SYSTEMS)


def build() -> None:
    if os.environ.get("CATACLYSM_WAR_SPEAR_ANEW") or not all(unreal.EditorAssetLibrary.does_asset_exist(path) for path in needed()):
        # ONE OF SEVERAL EDITORS makes them, as it does an effect (`CATACLYSM_CLAIMS`, `run_editor_shares.py`).
        if not effects.claim("WarSpearMaterials"):
            unreal.log(effects.GOES_ON + "all of War's Spear, whose torn floors another editor is making")
            return
        torn_ground()
        unreal.log(f"Built {TORN} and {len(TORN_LOOKS)} floors of a way that is torn.")
    effects.SYSTEMS = SYSTEMS
    effects.build()


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building War's Spear raised {type(error).__name__}: {error}")
        sys.exit(1)
