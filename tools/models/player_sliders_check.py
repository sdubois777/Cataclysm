"""The sliders of the player's body, checked on the five ends of each sex before anything is built on them.

    python tools/models/player_sliders_check.py <the folder tools/metahuman_bodies.py wrote> [--blender] [--no-pictures]

THE GAME MIXES FIVE BODIES OF A SEX POINT BY POINT (`mixed`): figure = Middle + w x (its end of Weight - Middle) + m x (its end of
Muscle - Middle), w and m from -1 to 1. The five were worked out one by one (`player_slider_ends.py`) and nobody saw two ends added,
so this script looks at what the sum gives at the NINE PLACES where each slider stands at -1, 0 or 1: the middle, the four ends and
the FOUR CORNERS. It reads `<folder>/shapes/<Sex>_ends.npz` and the told Base of each sex's first face in `<folder>/shapes/parts/`
(for the skin's weights, the edges and the joints) and writes `<folder>/shapes/sliders/`:
  sliders.json    for each sex the trunk at the nine places, the neck's seam and the skull of each face, and THE RULES with every
                  place that breaks one; with `--blender` also the limbs' girths and how deep one part stands inside another.
  sliders.txt     the same as tables, to read.
  <Sex>.jpg       with `--blender`: the nine places in plain grey, front and side: weight across, muscle up and down. For judging.

THE TRUNK IS MEASURED LEVEL WITH THE FLOOR, without Blender (`trunk_shape`): width, depth and the length of a tape at the bust, under
it, at the narrowest waist, 7.5 and 15 cm under that, and at the widest hip; arms left out by the skin's own weights. These are the
measures the rules were set by (the coordinator's table of 2026-12-31), so they are taken the same way: every point within SLAB cm
of the level counts.

THE RULES (`rules`), each a test of `tools/tests/test_player_sliders_check.py` on the ends that stand on this machine:
  a woman's ribs are RIBS times as wide as deep, under the bust, at every place (told girths gave 1.4 to 1.6: "way too wide");
  waist, 7.5 and 15 cm under it and the hip all grow with weight, at every muscle;
  with more muscle none of those four gets smaller by more than AGAINST_MUSCLE cm, at every weight (`muscle_faults` has the ruling);
  a man's hip is at most MANS_HIP of his waist at the middle, and narrower than the woman's at every place;
  the neck's seam is closed within SEAM cm at every place, for every face;
  one skull a face: the crown moves less than SKULL cm against the ears between the five ends.

WITH `--blender`: THE LIMBS, cut square to the bone on the told Base's joints brought to the ends' height (the fitted skeleton comes
with the bodies of the game; until then a limb's cut may lie a little off its bone), and INSIDE ANOTHER PART: the body is cut into
trunk, two arms and two legs by the bone that holds each point most. A point of one part is
inside another when the nearest place of that part's skin faces away from it AND that part's skin closes round it: of six rays along
the three axes at least ENCLOSED leave through the skin from behind (a part is open where the next part begins, so not all six can be
asked for; a point that only stands beside such an opening is enclosed by two at the most). A point counts as NEWLY inside when it stands more than
NEW_DEPTH cm inside and more than NEW_DEPTH cm deeper than at the middle. Epic's rest pose holds the arms away from the body, so an arm
in the trunk shows here only at its top, by the armpit; the hanging arm is the posture's question (stage 3 of the order).

Epic's MetaHuman files: the folder must lie outside every repository, and nothing of it goes into git.
It starts Blender itself, through `blender_slot.py`, with this same file.
"""

from __future__ import annotations

import json
import pathlib
import subprocess
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import player_slider_ends as ends  # noqa: E402

try:
    import bpy
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
except ImportError:         # outside Blender the tables are written and the pictures laid on a sheet
    bpy = None

SEXES = ends.SEXES
ENDS = ends.ENDS[1:]
#: The nine places: (weight, muscle), each -1, 0 or 1. The four with neither at 0 are the corners.
PLACES = tuple((weight, muscle) for muscle in (1, 0, -1) for weight in (-1, 0, 1))
NEW_DEPTH = 1.0             # cm a point may stand inside another part, and deeper than at the middle, before it is counted
REACH = 6.0                 # cm round a point in which another part's skin is looked for
ENCLOSED = 4                # of six rays along the axes, how many must leave through the other part's skin from behind
RAYS = ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1))
BLENDER_SLOT = pathlib.Path("C:/Projects/Cataclysm/.claude/windows/blender_slot.py")
#: Cuts square to a bone: from which joint to which, how far along, and which bones' points count. The coordinator's of
#: `limb_girths.py` (2026-12-30), so that these figures and its own are the same measure. The left side.
CUTS = {"neck": ("neck_01", "head", 0.55, None),
        "upper arm": ("upperarm_l", "lowerarm_l", 0.5, ("upperarm_", "lowerarm_l", "bicep", "tricep", "clavicle_l")),
        "forearm": ("lowerarm_l", "hand_l", 0.25, ("lowerarm", "upperarm")), "wrist": ("lowerarm_l", "hand_l", 0.93, ("lowerarm", "hand", "wrist")),
        "thigh": ("thigh_l", "calf_l", 0.30, ("thigh", "calf")), "knee": ("thigh_l", "calf_l", 1.0, ("thigh", "calf")),
        "calf": ("calf_l", "foot_l", 0.28, ("calf", "thigh")), "ankle": ("calf_l", "foot_l", 0.9, ("calf", "foot", "ankle"))}
CUT_REACH = 22.0            # cm from the cut's middle within which a point counts
ARM = ("upperarm", "lowerarm", "hand", "index_", "middle_", "ring_", "pinky_", "thumb_", "bicep", "tricep", "wrist", "elbow")
LEG = ("thigh", "calf", "foot", "ball", "toe", "knee", "ankle")
#: Which part's points are looked for inside which other part.
PAIRS = (("arm_l", "trunk"), ("arm_r", "trunk"), ("arm_l", "leg_l"), ("arm_r", "leg_r"), ("leg_l", "leg_r"), ("leg_r", "leg_l"))


def place_name(weight: int, muscle: int) -> str:
    return f"weight {weight:+d}, muscle {muscle:+d}"


def is_corner(weight: int, muscle: int) -> bool:
    return bool(weight) and bool(muscle)


def mixed(shapes: dict, weight: float, muscle: float) -> np.ndarray:
    """The points of the figure at this place of the two sliders, as the game's morph targets give it: a slider above 0 adds its high
    end's difference from the middle, below 0 its low end's, each by the slider's distance from 0. `shapes` holds the five (N, 3) arrays."""
    middle = shapes["Middle"]
    return (middle + max(weight, 0.0) * (shapes["Weight_High"] - middle) + max(-weight, 0.0) * (shapes["Weight_Low"] - middle)
            + max(muscle, 0.0) * (shapes["Muscle_High"] - middle) + max(-muscle, 0.0) * (shapes["Muscle_Low"] - middle))


def hull_length(flat) -> float:
    """How long a tape is that lies round these points of a plane: the length of their convex hull."""
    points = sorted({(round(float(x), 5), round(float(y), 5)) for x, y in flat})
    if len(points) < 3:
        return 0.0

    def half(row):
        kept = []
        for point in row:
            while len(kept) > 1 and (kept[-1][0] - kept[-2][0]) * (point[1] - kept[-2][1]) - (kept[-1][1] - kept[-2][1]) * (point[0] - kept[-2][0]) <= 0:
                kept.pop()
            kept.append(point)
        return kept

    ring = half(points)[:-1] + half(points[::-1])[:-1]
    return float(sum(((ring[i][0] - ring[i - 1][0]) ** 2 + (ring[i][1] - ring[i - 1][1]) ** 2) ** 0.5 for i in range(len(ring))))


def cut(points: np.ndarray, edges: np.ndarray, centre, along, counts: np.ndarray | None = None, reach: float | None = CUT_REACH) -> np.ndarray:
    """Where the plane through `centre`, square to `along`, cuts the skin: (K, 3) places, measured from `centre`. `edges` is (E, 2) of
    point numbers; `counts` says which points may be cut at all, `reach` how far from the centre a point may lie."""
    centre, along = np.asarray(centre, dtype=float), np.asarray(along, dtype=float)
    along = along / np.linalg.norm(along)
    kept = np.ones(len(points), dtype=bool) if counts is None else counts.copy()
    if reach is not None:
        kept &= np.linalg.norm(points - centre, axis=1) <= reach
    side = (points - centre) @ along
    first, second = edges[:, 0], edges[:, 1]
    met = kept[first] & kept[second] & ((side[first] < 0) != (side[second] < 0))
    share = (side[first[met]] / (side[first[met]] - side[second[met]]))[:, None]
    return points[first[met]] + (points[second[met]] - points[first[met]]) * share - centre


def girth(points: np.ndarray, edges: np.ndarray, centre, along, counts: np.ndarray | None = None, reach: float | None = CUT_REACH) -> float:
    """The tape's length round the skin where the plane through `centre`, square to `along`, cuts it (`cut`)."""
    where, along = cut(points, edges, centre, along, counts, reach), np.asarray(along, dtype=float)
    if not len(where):
        return 0.0
    along = along / np.linalg.norm(along)
    across = np.cross(along, (1.0, 0.0, 0.0) if abs(along[0]) < 0.9 else (0.0, 1.0, 0.0))
    across = across / np.linalg.norm(across)
    return hull_length(np.stack([where @ across, where @ np.cross(along, across)], axis=1))


def limb_girths(points: np.ndarray, edges: np.ndarray, joints: dict, held_by: list) -> dict:
    """Neck, arm and leg in cm, each cut square to its bone (CUTS). `held_by` names, for each point, the bone that holds it most."""
    found = {}
    for name, (start, end, share, words) in CUTS.items():
        if start not in joints or end not in joints:
            found[name] = None
            continue
        a, b = np.asarray(joints[start], dtype=float), np.asarray(joints[end], dtype=float)
        counts = None if words is None else np.array([any(bone.startswith(word) or word in bone for word in words) and not bone.endswith("_r") for bone in held_by])
        found[name] = round(girth(points, edges, a + (b - a) * share, b - a, counts), 1)
    return found


# ------------------------------------------------------------------------------------------------ the trunk, level with the floor

SLAB = 0.6                  # cm above and below a level within which a point counts for it
NO_ARM = 0.35               # a point held by the arm's bones by this share or more is the arm's, and no tape goes round it
UNDER_THE_BUST = 7.9        # cm under the bust's point: where the ribs are measured
#: Where the line from waist to hip is measured: at the belt and a hand under it (cm under the waist), between the waist and the hip.
UNDER_THE_WAIST = {"7.5 under": 7.5, "15 under": 15.0}
LINE = ("waist", "7.5 under", "15 under", "hip")
TRUNK = ("bust", "under the bust", *LINE)
RIBS = (1.10, 1.35)         # a woman's ribs under the bust: width over depth
AGAINST_MUSCLE = 2.0        # cm a girth of the line may get smaller with more muscle (the coordinator, 2026-12-31: see `muscle_faults`)
MANS_HIP = 1.27             # a man's hip at the middle, as a share of his waist, at the most
SEAM = 0.02                 # cm the neck's seam may gape
SKULL = 0.1                 # cm the crown may move against the ears between the five ends of a face


def arm_share(skin: dict, count: int) -> np.ndarray:
    """For each of `count` points, how much of it the bones of an arm hold (0 to 1). `skin` is {bone: (point numbers, weights)}."""
    share = np.zeros(count)
    for bone, (numbers, weights) in skin.items():
        if part_name(bone).startswith("arm"):
            np.add.at(share, numbers, weights)
    return share


def level(points: np.ndarray, counts: np.ndarray, height: float) -> list:
    """[width across the body, depth from front to back, the length of a tape] in cm at this height over the floor: of every point
    of `counts` within SLAB cm of it. Three times `nan` where fewer than 13 points lie."""
    here = points[counts & (np.abs(points[:, 2] - height) < SLAB)]
    if len(here) <= 12:
        return [float("nan")] * 3
    return [float(np.ptp(here[:, 0])), float(np.ptp(here[:, 1])), hull_length(here[:, :2])]


def trunk_shape(points: np.ndarray, no_arm: np.ndarray, sex: str, tall: float = ends.TALL) -> dict:
    """The trunk of a body that stands `tall` cm on the floor, its face towards -Y: for each of TRUNK [width, depth, tape, height],
    and "hip width", the width at 0.515 of the height, where a man's and a woman's hips are compared.

    THE BUST'S POINT is, for a woman, the foremost point of the trunk off the middle line between 0.66 and 0.78 of the height; for a
    man 0.728 of the height. THE WAIST is the shortest tape from 0.60 of the height to 6 cm under the bust's point, THE HIP the longest
    between 0.49 and 0.55 of the height. `no_arm` says which points a tape may go round."""
    if sex == "Woman":
        chest = np.flatnonzero(no_arm & (np.abs(points[:, 0]) > 3) & (points[:, 2] > 0.66 * tall) & (points[:, 2] < 0.78 * tall))
        bust = float(points[chest[np.argmin(points[chest, 1])], 2])
    else:
        bust = 0.728 * tall

    def at(height: float) -> list:
        return [*level(points, no_arm, height), float(height)]

    waists = [at(height) for height in np.arange(0.60 * tall, bust - 6, 0.4)]
    waist = waists[int(np.nanargmin([one[2] for one in waists]))]
    hips = [at(height) for height in np.arange(0.49 * tall, 0.55 * tall, 0.5)]
    return {"bust": at(bust), "under the bust": at(bust - UNDER_THE_BUST), "waist": waist,
            **{name: at(waist[3] - under) for name, under in UNDER_THE_WAIST.items()},
            "hip": hips[int(np.nanargmax([one[2] for one in hips]))], "hip width": level(points, no_arm, 0.515 * tall)[0]}


# ------------------------------------------------------------------------------------------------ the rules


def ribs_faults(women: dict) -> list:
    """Where a woman's ribs are flatter or rounder than RIBS. `women` is {(weight, muscle): `trunk_shape`'s answer}."""
    flat = {place: here["under the bust"][0] / here["under the bust"][1] for place, here in women.items()}
    return [f"{place_name(*place)}: the ribs are {share:.2f} as wide as deep, not {RIBS[0]:.2f} to {RIBS[1]:.2f}" for place, share in flat.items()
            if not RIBS[0] <= share <= RIBS[1]]


def weight_faults(places: dict) -> list:
    """Where a girth of the line from waist to hip does not grow with weight, at each muscle."""
    faults = []
    for name in LINE:
        for muscle in (-1, 0, 1):
            row = [round(places[(weight, muscle)][name][2], 1) for weight in (-1, 0, 1)]
            if not row[0] < row[1] < row[2]:
                faults.append(f"{name}: does not grow with weight at muscle {muscle:+d}: {row}")
    return faults


def muscle_faults(places: dict) -> list:
    """Where a girth of the line from waist to hip gets smaller with more muscle by more than AGAINST_MUSCLE cm, at each weight.

    DECIDED 2026-12-31 (the coordinator): 2.0 cm at every measure. The woman with little muscle is a little softer just above the hip
    than the middle one (15 cm under the waist, thin: 88.3, 86.5, 89.5 cm for little, middle and much muscle); "that is natural and
    was looked at in the pictures", and that end is not eased: it changes little enough already."""
    faults = []
    for name in LINE:
        for weight in (-1, 0, 1):
            row = [round(places[(weight, muscle)][name][2], 1) for muscle in (-1, 0, 1)]
            if row[0] - row[1] > AGAINST_MUSCLE or row[1] - row[2] > AGAINST_MUSCLE or row[0] - row[2] > AGAINST_MUSCLE:
                faults.append(f"{name}: gets smaller with muscle by more than {AGAINST_MUSCLE} cm at weight {weight:+d}: {row}")
    return faults


def mens_hip_faults(men: dict, women: dict) -> list:
    """Where a man's hips are not narrower: his hip's tape over his waist's at the middle, and his hip's width against the woman's at
    every place."""
    share = men[(0, 0)]["hip"][2] / men[(0, 0)]["waist"][2]
    faults = [f"the man's hip is {share:.3f} of his waist at the middle, more than {MANS_HIP}"] if share > MANS_HIP else []
    return faults + [f"{place_name(*place)}: the man's hips are {men[place]['hip width']:.1f} cm wide, the woman's {women[place]['hip width']:.1f}"
                     for place in men if not men[place]["hip width"] < women[place]["hip width"]]


def seam_faults(seams: dict) -> list:
    """Where the neck gapes. `seams` is {face: {(weight, muscle): cm}}."""
    return [f"{face}, {place_name(*place)}: the neck's seam gapes {gap:.3f} cm" for face, here in seams.items() for place, gap in here.items() if not gap < SEAM]


def skull_moved(heads: dict, stiff: np.ndarray) -> float:
    """How far, in cm, the crown moves against the ears between the heads of `heads` ({end: (N, 3)}): the crown is the highest of the
    `stiff` points of the first head, the ears its outermost to the left and to the right."""
    first = next(iter(heads.values()))
    crown = stiff[np.argmax(first[stiff, 2])]
    left, right = stiff[np.argmin(first[stiff, 0])], stiff[np.argmax(first[stiff, 0])]
    stands = [head[crown] - (head[left] + head[right]) / 2 for head in heads.values()]
    return float(max(np.linalg.norm(one - stands[0]) for one in stands))


def skull_faults(skulls: dict) -> list:
    """Which face has more than one skull. `skulls` is {face: cm from `skull_moved`}."""
    return [f"{face}: the crown moves {moved:.2f} cm against the ears between the five ends" for face, moved in skulls.items() if not moved < SKULL]


RULES = ("a woman's ribs are 1.10 to 1.35 as wide as deep", "the line from waist to hip grows with weight", "muscle takes at most 2 cm off the line from waist to hip",
         "a man's hips are narrower", "the neck's seam is closed", "one skull a face")


def rules(found: dict) -> dict:
    """{rule: every place that breaks it} for what `measured` found."""
    trunks = {sex: here["trunk"] for sex, here in found.items()}
    both = len(trunks) == 2
    return dict(zip(RULES, (
        ribs_faults(trunks["Woman"]) if "Woman" in trunks else [],
        [f"{sex}, {fault}" for sex, trunk in trunks.items() for fault in weight_faults(trunk)],
        [f"{sex}, {fault}" for sex, trunk in trunks.items() for fault in muscle_faults(trunk)],
        mens_hip_faults(trunks["Man"], trunks["Woman"]) if both else [],
        [fault for here in found.values() for fault in seam_faults(here["seam"])],
        [fault for here in found.values() for fault in skull_faults(here["skull"])]), strict=True))


def measured(shapes: pathlib.Path, sexes: tuple = SEXES, ends_made: dict | None = None) -> dict:
    """{sex: {"trunk": {(weight, muscle): `trunk_shape`}, "seam": {face: {(weight, muscle): cm}}, "skull": {face: cm}}} of the ends
    in `shapes`, the folder that holds `<Sex>_ends.npz` and `parts/`. `ends_made` is {sex: what the file would hold} for ends that
    are in no file: what `player_slider_ends.ends_of` has just made."""
    found = {}
    for sex in sexes:
        made, own = (ends_made or {}).get(sex) or np.load(ends.file_of(shapes, sex)), ends.FACES[sex][0]
        bodies = {end: made[f"{end}_body"] * 100.0 for end in ends.ENDS}
        base = shapes / "parts" / own / "Base_Body.fbx"
        no_arm = arm_share(ends.skin(base, len(bodies["Middle"])), len(bodies["Middle"])) < NO_ARM
        here = {"trunk": {}, "seam": {face: {} for face in ends.FACES[sex]}, "skull": {}}
        for place in PLACES:
            body = mixed(bodies, *place)
            here["trunk"][place] = trunk_shape(body, no_arm, sex)
            for face in ends.FACES[sex]:
                head = mixed({end: made[f"{end}_head_{face}"] * 100.0 for end in ends.ENDS}, *place)
                here["seam"][face][place] = float(np.linalg.norm(head[made[f"rim_head_{face}"]] - body[made["rim_body"]], axis=1).max())
        for face in ends.FACES[sex]:
            here["skull"][face] = skull_moved({end: made[f"{end}_head_{face}"] * 100.0 for end in ends.ENDS}, made[f"stiff_{face}"])
        found[sex] = here
    return found


def part_name(bone: str) -> str:
    """trunk, arm_l, arm_r, leg_l or leg_r: the part a bone belongs to."""
    side = bone[-2:] if bone.endswith(("_l", "_r")) else ""
    if side and any(word in bone for word in ARM) and "clavicle" not in bone:
        return f"arm{side}"
    if side and any(word in bone for word in LEG):
        return f"leg{side}"
    return "trunk"


def outward(points: np.ndarray, triangles: np.ndarray) -> np.ndarray:
    """The triangles with their fronts turned outward: a skin whose corners are named the other way round encloses a volume below nothing,
    and `depths` would take every near point for one inside."""
    a, b, c = (points[triangles[:, corner]] for corner in range(3))
    return triangles if float(np.einsum("ij,ij->i", a, np.cross(b, c)).sum()) >= 0.0 else triangles[:, ::-1].copy()


def newly_inside(depth: np.ndarray, before: np.ndarray, limit: float = NEW_DEPTH) -> np.ndarray:
    """Which points stand more than `limit` cm inside another part and more than `limit` cm deeper than they stood before."""
    return (depth > limit) & (depth > before + limit)


def table(rows: dict, titles: list, first: str) -> str:
    """A table of text: a row for each name of `rows`, a column for each of `titles`."""
    wide = max(len(first), *(len(name) for name in rows))
    lines = [f"{first:<{wide}}  " + "  ".join(f"{title:>10}" for title in titles)]
    for name, values in rows.items():
        lines.append(f"{name:<{wide}}  " + "  ".join(f"{values.get(title) if values.get(title) is not None else '-':>10}" for title in titles))
    return "\n".join(lines)


def report(found: dict, broken: dict, limbs: dict | None = None) -> str:
    """Everything measured, as tables to read: `found` from `measured`, `broken` from `rules`, `limbs` what Blender wrote, if it ran."""
    lines = []
    for sex, here in found.items():
        lines += [f"==== {sex}", "THE TRUNK AT THE NINE PLACES, level with the floor, cm: width x depth = tape at the bust and under it (and how flat the ribs are: "
                                 "width over depth); tape / width at the waist, 7.5 and 15 cm under it and at the widest hip; the hips' width at 0.515 of the height:"]
        rows = {}
        for place, trunk in here["trunk"].items():
            under = trunk["under the bust"]
            rows[place_name(*place)] = {"bust": f"{trunk['bust'][0]:.1f}x{trunk['bust'][1]:.1f}={trunk['bust'][2]:.1f}",
                                        "under the bust": f"{under[0]:.1f}x{under[1]:.1f}={under[2]:.1f}", "ribs flat": f"{under[0] / under[1]:.2f}",
                                        **{name: f"{trunk[name][2]:.1f}/{trunk[name][0]:.1f}" for name in LINE}, "waist at": f"{trunk['waist'][3]:.1f}",
                                        "hip at": f"{trunk['hip'][3]:.1f}", "hip width": f"{trunk['hip width']:.1f}"}
        lines += [table(rows, ["bust", "under the bust", "ribs flat", *LINE, "waist at", "hip at", "hip width"], "place"), "",
                  "THE NECK'S SEAM, the widest gap over the nine places, cm: " + ", ".join(f"{face} {max(gaps.values()):.4f}" for face, gaps in here["seam"].items()),
                  "THE SKULL, how far the crown moves against the ears between the five ends, cm: " + ", ".join(f"{face} {moved:.3f}" for face, moved in here["skull"].items()), ""]
        if limbs and sex in limbs:
            lines += ["THE LIMBS AT THE NINE PLACES, cut square to the told Base's bones (cm):", table(limbs[sex]["places"], list(CUTS), "place"), "",
                      f"INSIDE ANOTHER PART: points more than {NEW_DEPTH:.0f} cm inside and more than {NEW_DEPTH:.0f} cm deeper than at the middle / the deepest of them, cm "
                      "(and, after the stroke, triangles that cut triangles they do not touch)"]
            for place, inside in limbs[sex]["inside"].items():
                parts = ", ".join(f"{pair}: {count['newly']} / {count['deepest']}" for pair, count in inside["pairs"].items() if count["newly"])
                lines.append(f"  {place}{' (corner)' if inside['corner'] else ''}: {parts or 'none'} | {inside['triangles that cut']}")
            lines.append("")
    lines.append("==== THE RULES")
    lines += [f"{'HOLDS ' if not faults else 'BROKEN'}  {rule}" + "".join(f"\n          {fault}" for fault in faults) for rule, faults in broken.items()]
    return "\n".join(lines) + "\n"


# ------------------------------------------------------------------------------------------------ inside Blender


def brought(folder: pathlib.Path, sex: str) -> dict:
    """The told Base of the sex's first face, whose meshes carry every place: the scene holds its finest levels; and the five ends'
    points in cm and where the Base's joints stand once it is brought to the ends' height."""
    import player_shapes_sheet as sheet

    bpy.ops.wm.read_factory_settings(use_empty=True)
    own, shapes = ends.FACES[sex][0], folder / "shapes"
    files = [shapes / "parts" / own / f"Base_{part}.fbx" for part in ("Body", "Head")]
    things, joints = sheet.bring(files)
    for thing, file in zip(things, files, strict=True):
        flat = np.empty(len(thing.data.vertices) * 3)
        thing.data.vertices.foreach_get("co", flat)
        world = np.array(thing.matrix_world)
        here = (flat.reshape(-1, 3) @ world[:3, :3].T + world[:3, 3]) * 100.0
        if np.abs(here - ends.mesh(file)[0]).max() > 0.01:      # or the ends' points, which lie in the file's order, would land on other points
            raise RuntimeError(f"{file}: Blender holds its points in another order or other axes than the file")
    body, head = (ends.mesh(file)[0] for file in files)
    floor, scale = body[:, 2].min(), ends.TALL / (head[:, 2].max() - body[:, 2].min())
    made = np.load(ends.file_of(shapes, sex))
    return {"things": things, "joints": {bone: tuple((np.array(place) * 100.0 - (0.0, 0.0, floor)) * scale) for bone, place in joints.items()},
            "body": {end: made[f"{end}_body"] * 100.0 for end in ends.ENDS}, "head": {end: made[f"{end}_head_{own}"] * 100.0 for end in ends.ENDS}}


def laid_out(things: list) -> dict:
    """What does not change with a slider: the edges of body and head as one list, the body's triangles, and the bone that holds each point most."""
    body, head = things
    edges, held_by = [], []
    for thing, first in ((body, 0), (head, len(body.data.vertices))):
        flat = np.empty(len(thing.data.edges) * 2, dtype=np.int32)
        thing.data.edges.foreach_get("vertices", flat)
        edges.append(flat.reshape(-1, 2) + first)
        names = {group.index: group.name for group in thing.vertex_groups}
        held_by += [names[max(point.groups, key=lambda entry: entry.weight).group] if point.groups else "" for point in thing.data.vertices]
    body.data.calc_loop_triangles()
    triangles = np.empty(len(body.data.loop_triangles) * 3, dtype=np.int32)
    body.data.loop_triangles.foreach_get("vertices", triangles)
    return {"edges": np.concatenate(edges), "held by": held_by, "triangles": triangles.reshape(-1, 3).copy(), "body points": len(body.data.vertices)}


def depths(points: np.ndarray, triangles: np.ndarray, part_of: np.ndarray) -> dict:
    """For each pair of PAIRS: how deep, in cm, each point of the first part stands inside the second (0 where it does not)."""
    found, trees = {}, {}
    for inner, outer in PAIRS:
        if outer not in trees:
            faces = triangles[(part_of[triangles] == outer).all(axis=1)]
            trees[outer] = BVHTree.FromPolygons([tuple(point) for point in points], [tuple(int(corner) for corner in face) for face in faces])
        deep = np.zeros(len(points))
        for number in np.nonzero(part_of == inner)[0]:
            here = Vector(points[number])
            where, normal, _, far = trees[outer].find_nearest(here, REACH)
            # BEHIND THE SKIN, and the skin closes round it: a point beside the open rim where two parts join is behind nothing.
            if where is not None and far > 1e-6 and (here - where).dot(normal) < 0.0 and enclosed(trees[outer], here) >= ENCLOSED:
                deep[number] = far
        found[f"{inner} in {outer}"] = deep
    return found


def enclosed(tree, here) -> int:
    """Of the six rays along the axes, how many meet this skin first from behind."""
    count = 0
    for way in RAYS:
        _, normal, _, far = tree.ray_cast(here, Vector(way), 120.0)
        count += far is not None and normal.dot(Vector(way)) > 0.0
    return count


def cutting(points: np.ndarray, triangles: np.ndarray) -> int:
    """How many pairs of the body's triangles cut each other without sharing a corner."""
    tree = BVHTree.FromPolygons([tuple(point) for point in points], [tuple(int(corner) for corner in face) for face in triangles])
    return sum(1 for a, b in tree.overlap(tree) if a < b and not set(triangles[a]) & set(triangles[b]))


def in_blender(arguments: list) -> None:
    import player_shapes_sheet as sheet

    folder, with_pictures = pathlib.Path(arguments[0]), "--no-pictures" not in arguments
    out = folder / "shapes" / "sliders"
    out.mkdir(parents=True, exist_ok=True)
    said = {}
    for sex in SEXES:
        base, here = brought(folder, sex), {"places": {}, "inside": {}}
        fixed = laid_out(base["things"])
        part_of = np.array([part_name(bone) for bone in fixed["held by"]])
        body_part = part_of[:fixed["body points"]]
        fixed["triangles"] = outward(base["body"]["Middle"], fixed["triangles"])
        before = depths(base["body"]["Middle"], fixed["triangles"], body_part)
        cut_before = cutting(base["body"]["Middle"], fixed["triangles"])
        for weight, muscle in PLACES:
            name = place_name(weight, muscle)
            body, head = mixed(base["body"], weight, muscle), mixed(base["head"], weight, muscle)
            here["places"][name] = limb_girths(np.concatenate([body, head]), fixed["edges"], base["joints"], fixed["held by"])
            now = depths(body, fixed["triangles"], body_part)
            pairs = {}
            for pair, deep in now.items():
                new = newly_inside(deep, before[pair])
                pairs[pair] = {"newly": int(new.sum()), "deepest": round(float(deep[new].max()), 2) if new.any() else 0.0,
                               "inside at all": int((deep > 0).sum()), "deepest at all": round(float(deep.max()), 2)}
            here["inside"][name] = {"corner": is_corner(weight, muscle), "pairs": pairs,
                                    "triangles that cut": f"{cutting(body, fixed['triangles'])} against {cut_before} at the middle"}
            print("SLIDERS:", sex, name, here["places"][name], {pair: count for pair, count in pairs.items() if count["newly"]}, flush=True)
            if with_pictures:
                for thing, points in zip(base["things"], (body, head), strict=True):
                    world = np.array(thing.matrix_world)
                    local = (points / 100.0 - world[:3, 3]) @ np.linalg.inv(world[:3, :3]).T
                    thing.data.vertices.foreach_set("co", local.ravel())
                    thing.data.update()
                sheet.pictures(base["things"], {}, out, f"{sex}_w{weight + 1}_m{muscle + 1}")
        said[sex] = here
    (out / "limbs.json").write_text(json.dumps(said, indent=1), encoding="utf-8")
    print("SLIDERS: DONE", flush=True)


# ------------------------------------------------------------------------------------------------ outside Blender


def sheets(out: pathlib.Path) -> list:
    """One sheet a sex: the nine places from the front and, beside them, from the side; weight across, muscle up and down."""
    from PIL import Image, ImageDraw, ImageFont

    import player_shapes_sheet as sheet

    try:
        letters = ImageFont.truetype("arial.ttf", 20)
    except OSError:
        letters = ImageFont.load_default()
    cell, made = (sheet.CELL[0] * 3 // 4, sheet.CELL[1] * 3 // 4), []
    for sex in SEXES:
        page = Image.new("RGB", (cell[0] * 6 + 20, (cell[1] + 28) * 3), (20, 20, 22))
        draw = ImageDraw.Draw(page)
        for row, muscle in enumerate((1, 0, -1)):
            for column, weight in enumerate((-1, 0, 1)):
                for block, view in enumerate(("front", "side")):
                    file = out / f"{sex}_w{weight + 1}_m{muscle + 1}_{view}.png"
                    left, top = block * (cell[0] * 3 + 20) + column * cell[0], row * (cell[1] + 28)
                    if file.is_file():
                        with Image.open(file) as picture:
                            page.paste(picture.convert("RGB").resize(cell), (left, top + 28))
                    draw.text((left + 8, top + 4), f"{sex}: {place_name(weight, muscle)}", fill=(255, 235, 170), font=letters)
        page.save(out / f"{sex}.jpg", quality=90)
        made.append(out / f"{sex}.jpg")
    return made


def main(arguments: list) -> int:
    if not arguments or arguments[0].startswith("--"):
        print(__doc__)
        return 2
    folder = pathlib.Path(arguments[0]).resolve()
    if any((place / ".git").exists() for place in (folder, *folder.parents)):
        print(f"REFUSED: {folder} lies inside a git repository, and MetaHuman files never go into one.")
        return 2
    shapes = folder / "shapes"
    missing = [str(file.relative_to(shapes)) for sex in SEXES for file in (ends.file_of(shapes, sex), shapes / "parts" / ends.FACES[sex][0] / "Base_Body.fbx")
               if not file.is_file()]
    if missing:
        print(f"NO ENDS of the sliders in {shapes}: {missing} are missing. tools/metahuman_bodies.py --shapes S makes them.")
        return 1
    out, limbs = shapes / "sliders", None
    out.mkdir(parents=True, exist_ok=True)
    found = measured(shapes)
    broken = rules(found)
    pictures = "--no-pictures" not in arguments
    if "--blender" in arguments:
        ran = subprocess.run([sys.executable, "-u", str(BLENDER_SLOT), *(() if pictures else ("--geometry",)), "--background", "--factory-startup", "--python",
                              str(pathlib.Path(__file__).resolve()), "--", str(folder), *(() if pictures else ("--no-pictures",))],
                             capture_output=True, text=True, errors="replace", check=False)
        print("\n".join(line for line in ran.stdout.splitlines() if line.startswith(("SLIDERS:", "blender_slot:"))))
        if ran.returncode or "SLIDERS: DONE" not in ran.stdout:
            print(f"BLENDER ENDED WITH {ran.returncode} and did not finish:", "\n".join((ran.stdout + ran.stderr).splitlines()[-15:]))
            return 1
        limbs = json.loads((out / "limbs.json").read_text(encoding="utf-8"))
    named = {sex: {"trunk": {place_name(*place): trunk for place, trunk in here["trunk"].items()},
                   "seam": {face: {place_name(*place): gap for place, gap in gaps.items()} for face, gaps in here["seam"].items()}, "skull": here["skull"]}
             for sex, here in found.items()}
    (out / "sliders.json").write_text(json.dumps({"measured": named, "rules": broken, "limbs": limbs}, indent=1), encoding="utf-8")
    text = report(found, broken, limbs)
    (out / "sliders.txt").write_text(text, encoding="utf-8")
    print(text)
    if limbs and pictures:
        print("\n".join(str(page) for page in sheets(out)))
    return 1 if any(broken.values()) else 0


if __name__ == "__main__":
    if bpy is not None:
        in_blender(sys.argv[sys.argv.index("--") + 1:])
    else:
        sys.exit(main(sys.argv[1:]))
