"""WHERE A CLIP'S BLADE GOES, and the strip of mesh that lies there: the numbers behind a weapon's swing (2026-12-31).

    python tools/swing_bands.py show            what each band measures, as text
    python tools/swing_bands.py write           writes game/SourceArt/Effects/swing_bands.json and the game's CataclysmSwingBandNumbers.inl

Plain Python without Unreal. A SWING IS ONE BAND ALONG THE BLADE'S OWN PATH (`docs/Skill_Looks.md`). What the band takes from the clip's blade, read
from the key poses the clip was made from (`tools/own_movements.py`) and the pose they are bent from (`game/Saved/PlayerMovements/standing.json`,
which `tools/generate_own_movements.py` writes in the editor and git does not hold; `write` needs it, the tests that compare the two written files
do not): WHEN it begins and ends (the blade's fast part), WHERE ITS FRONT IS at every moment (the direction of the tip seen from above, so the front
and the blade never part for the game's camera), WHICH WAY ROUND it goes and how far, and part of its height.

WHAT IT DOES NOT TAKE: the tip's own height and distance. TRIED FIRST, 2026-12-31, and seen from the game's camera before anything was built
(`swing_sheet.py show`, kept as band_seen_2.jpg): a band whose outer edge is the tip's true way. The Sword's cut comes down from above the right
shoulder (its tip falls from 184 to 114 cm and goes from 81 to 139 cm out before the blow lands), so that way lies in a plane 47 degrees steep, and
the camera, 60 degrees down, sees it edge-on when the body's right side is toward it: a line where the accepted drawing has a band. So the band is the
drawing's: a level arc `tip_cm` out (the binding size of its weapon), at the height the blow lands, raised or lowered by `KEEPS_HEIGHT` of what the tip
is above or below that.

THE SPACE IS THE MESH'S, as in `own_movements.py`: cm, +Y forward, +Z up, the right hand on the side of negative X, the feet's middle at nought. The
game hangs the strip on the character's mesh with no turn of its own, and mirrors X for a blow of the left hand.

THE FAST PART of a clip is the unbroken time round its fastest moment in which its tip is faster than a quarter of its fastest: for the Sword's cut
from the right 0.15 to 0.30 s of the clip, through the moment the blow lands (0.23 s); the raising of the weapon before it is not in it.
`u` is the share of the tip's turn through the fast part (0 where it begins, 1 where it ends, and a little beyond for what goes on after the blade
has stopped); `v` is 0 at the band's inner end and 1 at its outer edge, and a little beyond for the light outside the edge.

THE GRIP is taken as the middle between `hand_r` and `middle_01_r`: the socket `HandGrip_R` is not in `standing.json`, so the tip is right to about
5 cm (not measured against the socket; the first machine turn films the blade over the band).
"""
from __future__ import annotations

import json
import math
import pathlib
import sys

sys.dont_write_bytecode = True
HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import own_movements as om  # noqa: E402 -- it lies beside this script

REPO = HERE.parent
STANDING = REPO / "game" / "Saved" / "PlayerMovements" / "standing.json"
WRITTEN = REPO / "game" / "SourceArt" / "Effects" / "swing_bands.json"
NUMBERS = REPO / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmSwingBandNumbers.inl"

#: Each band: the clip whose blade it follows, how far the weapon's tip is from the grip (`game/Data/WeaponMeshes.csv`: GripZ times Scale), and how
#: far out the band's outer edge runs (BINDING by weapon: dagger 100 to 120, sword and axe 140 to 165, two-handed 220 to 260 cm).
BANDS = {
    "Sword_CutRight": {"clip": "PM_Own_Sword_CutRight", "blade_cm": 69.5, "tip_cm": 145.0},
    "Sword_CutLeft": {"clip": "PM_Own_Sword_CutLeft", "blade_cm": 69.5, "tip_cm": 145.0},
}
#: How wide the band is from its inner end to its outer edge, as the accepted drawing has it, and how much of the tip's height over the blow's it keeps.
BAND_CM, KEEPS_HEIGHT = 85.0, 0.35
#: The tip is in its fast part while it is faster than this share of its fastest.
FAST_FROM = 0.25
#: How finely a clip is read, a second.
READ = 480
#: The strip's corners: this many steps along the way for u from 0 to 1, and where across it they lie (v).
ALONG, ACROSS = 48, (0.0, 0.2, 0.4, 0.6, 0.8, 1.0, 1.2)
#: How far beyond the end of the fast part the strip goes on (u), for the slivers that go on after the blade has stopped.
BEYOND = 1.2
#: At how many equal steps of the clip's time the game is told how much of its way the tip has gone.
STEPS = 16


def standing():
    told = json.loads(STANDING.read_text(encoding="utf-8"))
    return {bone: (tuple(place), tuple(turn)) for bone, (place, turn) in told["base"].items()}, told["parents"], tuple(told["blade"])


def blade_at(clip, second, pose_from, blade_cm):
    """The grip and the tip at one moment of a clip."""
    base, parents, blade = pose_from
    pose = om.pose(base, parents, clip["keys"], second, blade)
    hand, turn = pose["hand_r"]
    grip = om.times(om.add(hand, pose["middle_01_r"][0]), 0.5)
    return grip, om.add(grip, om.times(om.unit(om.turned(turn, blade)), blade_cm))


def measure(name, pose_from=None):
    """Everything of one band: when its fast part is, how much of its turn the tip has made at each step of time, and the strip's corners."""
    wanted = BANDS[name]
    clip = om.every_clip()[wanted["clip"]]
    pose_from = pose_from or standing()
    count = round(clip["seconds"] * READ)
    read = [blade_at(clip, index / READ, pose_from, wanted["blade_cm"]) for index in range(count + 1)]
    # THE SPEED OVER A SIXTIETH OF A SECOND, as the clip's own pictures have it: a pose that snaps by a few cm from one reading to the next (the
    # first reading after a key, where the wrist is laid anew) is no speed of the blade.
    wide = READ // 120
    speed = [om.size(om.less(read[min(i + wide, count)][1], read[max(i - wide, 0)][1])) * READ / (min(i + wide, count) - max(i - wide, 0))
             for i in range(count + 1)]
    # THE UNBROKEN TIME ROUND ITS FASTEST MOMENT: raising the weapon before the cut is fast too, and no band is drawn for that.
    first = last = speed.index(max(speed))
    while first > 0 and speed[first - 1] > FAST_FROM * max(speed):
        first -= 1
    while last < count and speed[last + 1] > FAST_FROM * max(speed):
        last += 1
    # WHERE THE TIP IS, SEEN FROM ABOVE: degrees to the left of straight ahead, counted on without a jump.
    turned = []
    for _, tip in read[first:last + 1]:
        at = math.degrees(math.atan2(tip[0], tip[1]))
        turned.append(at if not turned else at + 360.0 * round((turned[-1] - at) / 360.0))
    whole = turned[-1] - turned[0]
    strike = read[min(max(round(clip["strike"] * READ), first), last)][1][2]

    # NEVER BACK: a tip that wavers is held where it was.
    made = [max((at - turned[0]) / whole for at in turned[:index + 1]) for index in range(len(turned))]
    rows, shares, blades = [], [], []
    for step in range(round(ALONG * BEYOND) + 1):
        share = step / ALONG
        at = math.radians(turned[0] + whole * share)
        # ITS HEIGHT: the blow's own, and `KEEPS_HEIGHT` of what the tip is above or below that where it passes here.
        # THE BLADE WHEN ITS TIP PASSES HERE, between the two readings on either side of it.
        index = next((i for i, one in enumerate(made) if one >= min(share, 1.0)), len(made) - 1)
        part = 0.0 if index == 0 or made[index] <= made[index - 1] else (made[index] - min(share, 1.0)) / (made[index] - made[index - 1])
        blade = [om.add(om.times(now, 1.0 - part), om.times(before, part)) for now, before in zip(read[first + index], read[first + max(index - 1, 0)], strict=True)]
        high = strike + KEEPS_HEIGHT * (blade[1][2] - strike)
        tip = (wanted["tip_cm"] * math.sin(at), wanted["tip_cm"] * math.cos(at), high)
        inner = ((wanted["tip_cm"] - BAND_CM) * math.sin(at), (wanted["tip_cm"] - BAND_CM) * math.cos(at), high)
        rows.append([[round(c, 2) for c in om.add(inner, om.times(om.less(tip, inner), across))] for across in ACROSS])
        blades.append([[round(c, 2) for c in end] for end in blade])
        shares.append(round(share, 5))
    begins, ends = first / READ, last / READ
    share_at = []
    for step in range(STEPS + 1):
        index = (last - first) * step / STEPS
        low = min(int(index), last - first - 1)
        share_at.append(round(made[low] + (made[low + 1] - made[low]) * (index - low), 4))
    corners = [corner for row in rows for corner in row]
    return {"clip": wanted["clip"], "blade_cm": wanted["blade_cm"], "seconds": clip["seconds"], "strike": clip["strike"],
            "begins": round(begins, 4), "ends": round(ends, 4), "length_cm": round(abs(math.radians(whole)) * wanted["tip_cm"], 1),
            "from_deg": round(turned[0], 1), "turns_deg": round(whole, 1), "tip_cm": wanted["tip_cm"], "fastest_cm_s": round(max(speed), 0),
            "tip_heights_cm": [round(min(tip[2] for _, tip in read[first:last + 1]), 1), round(max(tip[2] for _, tip in read[first:last + 1]), 1)],
            "tip_radii_cm": [round(min(math.hypot(tip[0], tip[1]) for _, tip in read[first:last + 1]), 1),
                             round(max(math.hypot(tip[0], tip[1]) for _, tip in read[first:last + 1]), 1)],
            "band_cm": BAND_CM, "share": share_at, "along": shares, "across": list(ACROSS), "rows": rows, "blades": blades,
            "least": [min(c[k] for c in corners) for k in range(3)], "most": [max(c[k] for c in corners) for k in range(3)]}


def every(pose_from=None):
    pose_from = pose_from or standing()
    return {name: measure(name, pose_from) for name in BANDS}


def number(value: float) -> str:
    """A figure as C++ takes it in a header: no digit separator (the header tool stops at one), always a point."""
    text = f"{value:.4f}".rstrip("0")
    return (text + "0" if text.endswith(".") else text) + "f"


def numbers_text(made: dict) -> str:
    """The figures the game needs of each band, as rows for `CataclysmSwingBand.cpp`. WRITTEN BY `tools/swing_bands.py write`, never by hand."""
    lines = ["// WRITTEN BY `python tools/swing_bands.py write` from the clips' key poses. Do not edit: tools/tests/test_swing_bands.py compares it",
             "// with game/SourceArt/Effects/swing_bands.json. Each row: the band's name, the clip's path, the seconds of the clip between which",
             "// its blade is fast, how far the band's outer edge runs (cm), where the tip is seen from above when the fast part begins (degrees",
             f"// to the left of straight ahead) and how far it turns from there, and how much of that turn it has made at {STEPS + 1} equal steps of",
             "// the fast part's time."]
    for name, one in made.items():
        clip = one["clip"]
        if len(one["share"]) != STEPS + 1:
            raise ValueError(f"{name} has {len(one['share'])} shares, the game's rows hold {STEPS + 1}")
        lines.append(f"CATACLYSM_SWING_BAND({name}, \"/Game/Characters/Mannequins/Anims/Skills/{clip}.{clip}\", {number(one['begins'])}, {number(one['ends'])}, "
                     f"{number(one['length_cm'])}, {number(one['from_deg'])}, {number(one['turns_deg'])}, "
                     f"{', '.join(number(share) for share in one['share'])})")
    return "\n".join(lines) + "\n"


def show(made: dict) -> None:
    for name, one in made.items():
        print(f"{name} ({one['clip']}, {one['seconds']} s, the blow lands at {one['strike']} s): the blade is fast from {one['begins']:.3f} to {one['ends']:.3f} s, "
              f"up to {one['fastest_cm_s'] / 100:.0f} m/s")
        print(f"   seen from above its tip turns from {one['from_deg']:.0f} degrees left of ahead by {one['turns_deg']:.0f}; the tip itself is "
              f"{one['tip_radii_cm'][0]:.0f} to {one['tip_radii_cm'][1]:.0f} cm out and {one['tip_heights_cm'][0]:.0f} to {one['tip_heights_cm'][1]:.0f} cm high")
        print(f"   the band: {one['tip_cm']:.0f} cm out, {one['length_cm'] / 100:.2f} m along its edge, {one['least'][2]:.0f} to {one['most'][2]:.0f} cm high")
        print(f"   turned at {STEPS + 1} equal steps of time: {' '.join(f'{share:.2f}' for share in one['share'])}")


if __name__ == "__main__":
    found = every()
    if sys.argv[1:] == ["write"]:
        WRITTEN.write_text(json.dumps(found, separators=(",", ":")) + "\n", encoding="utf-8", newline="\n")
        NUMBERS.write_text(numbers_text(found), encoding="utf-8", newline="\n")
        print(f"wrote {WRITTEN} and {NUMBERS}")
    show(found)
