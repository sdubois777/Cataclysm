"""Puts the player's two bodies with sliders, and every face's head, onto the game's own skeleton: the ends of the sliders as morph targets.

    python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_slider_bodies.py --
        <the folder tools/metahuman_bodies.py wrote> [--only=Man,Woman] [--faces=ManB,WomanB]

IT READS `shapes/<Sex>_ends.npz`, the five bodies of a sex and the head of each of its faces on each of the five, as
`tools/models/player_slider_ends.py` summed them (the finest level only, no joints), the parts they were summed from
(`shapes/parts/<Face>/`, as `tools/metahuman_bodies.py --shapes S` wrote them) and the mannequin's rest pose out of `bodies.json`.
WHAT THE SUMS DO NOT HOLD IS BROUGHT ALONG HERE: the coarser levels lie on the finest skin, each point on its triangle, and go where
that goes (`lies_on`, `laid_on`); the MIDDLE body's joints are summed, stood and scaled as its skin was (`joints_of`). Epic's own
people come without joints that can be used: theirs are those of the told body of the same build, gone along with the skin
(`joints_with_the_skin`). An end needs no joints of its own.
IT WRITES, into `<folder>/game_places` (FILES), which lies outside every repository (Epic's MetaHuman files never go into git):
  <Sex>/<Sex>_L0.fbx .. _L3.fbx          the body WITHOUT a head, one mesh a level, on a skeleton whose every bone stands where the
                                         mannequin's stands, with the morph targets Weight_Low, Weight_High, Muscle_Low, Muscle_High.
                                         Its points' colour says where the underclothes are (`underclothes`, `painted`). ITS SKIN IS
                                         TWELVE MATERIAL PLACES, `PlayerBodySkin_<Place>` (`player_skin_places.py`), the same on
                                         every level, so that the game does not draw skin a worn piece covers.
  <Face>/<Face>_L0.fbx .. _L3.fbx        that face's head (skin, eyes, teeth, lashes), one mesh a level, with the same four morph targets;
                                         its shoulder tops, neck and throat are a place of their own behind them, `PlayerHeadSkin_Neck`.
  <Sex>_<which>/<Sex>_<which>_L0.fbx     each of the five bodies alone, as it stands at that end: for whoever fits armour to them.
  slider_bodies.json                     every number.

THE DRAWING IS THE SHAPE, AND A JOINT IS ONLY A PLACE TO TURN ABOUT (the coordinator, 2026-12-31). The first bodies were laid onto
the mannequin's joints bone by bone, and its collar bones lie 1.3 cm higher and its head's joint 3.3 cm lower than the middle man's:
he lost 4.6 cm of neck and his shoulders stood at his mouth. So:
  - ONE SKELETON FOR ALL FIVE (`common`), which no slider moves: the mannequin's, with seven bones of another LENGTH (`own_lengths`),
    so that the shoulder joints stand as wide and as high and the head's joint as high as the middle body's own. Only a length of
    its own shows in movement (`lengthened`); the spine, the legs and the arms' lengths stay the mannequin's, the fingers are eased.
  - THE MIDDLE'S TRUNK, COLLAR BONES, NECK AND HEAD KEEP THE SHAPE THEY WERE DRAWN IN (`turned_and_drawn`, DRAWN): their skin is
    moved onto the skeleton, by its height between the hip joints and the shoulder joints, and never turned or stretched to meet a
    joint. Only an arm's, a leg's, a hand's and a foot's skin is turned to where the skeleton holds that bone at rest. The soles
    stand on the floor, whatever the ankle's height.
  - AN END IS THE MIDDLE'S SKIN WITH THE DRAWN DIFFERENCE LAID ON, stood as the middle stands (`leans`). At its shoulders and hips
    it is as it was drawn, wherever its own joints would lie; from under the armpit and the groin down the difference is taken out
    again, so that its elbows, knees, hands and feet lie on the middle's joints (`on_the_joints`): both hands keep their distance
    for a two-handed grip, the feet their place on the floor and the skull its place on its joint, wherever the sliders stand.
WHAT IS HELD: at all five ends the neck, the shoulders' height and width, the chest at three heights and the upper arm, each at the
same points of skin in the drawing and on the skeleton (`marks_of`, `shape_of`, LIMITS_OF_SHAPE), the height and the soles.

THE NECK STAYS CLOSED WHEREVER THE SLIDERS STAND, because it is closed in each of the five and the mixing is a straight line: every point
of the head's neck rim lies ON the body's rim in each (`seam`, `closed`): on the body's point where the two rims share one, with that
point's weights, and where the head's rim is finer on the body's edge between two, at the same share of it in all five.

STILL MISSING: one scalp for a sex, hair, and the game's side (`tools/generate_player_bodies.py` imports with
`import_morph_targets` and the names of `.claude/windows/briefs_2026-12-30/character_look_interface.md`). NOT SEEN YET IN MOVEMENT:
whether the left palm still lies on a two-handed weapon's shaft for a woman, whose shoulder joints stand nearer each other than
the mannequin's (the record says by how much): no length can give that back, because the direction of every bone is the clip's.
"""

from __future__ import annotations

import itertools
import json
import pathlib
import sys
import time

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import player_bodies as pb  # noqa: E402
import player_body_sums as sums  # noqa: E402
import player_skin_places as skin_places  # noqa: E402
import player_slider_ends as ends  # noqa: E402

try:
    import bpy
except ImportError:         # outside Blender only the sums below are of use
    bpy = None

SEXES = ends.SEXES
MIDDLE, ENDS = ends.ENDS[0], ends.ENDS[1:]
#: The names a character's look holds (`CataclysmCharacterLook.cpp`); a sex's first face is the one its bodies were made with.
FACES = ends.FACES
#: The told Base carries the body's levels, weights and bones' turns, and each face's told Base its head's.
BODY_OF, HEAD_OF = "Base", "Base"
#: Which told body's joints go to which of Epic's people, with the skin (`joints_with_the_skin`). THE FILES OF EPIC'S PEOPLE HOLD NO
#: JOINTS THAT CAN BE USED: the tool fits its skin onto them and leaves the bones elsewhere (the man's third spine joint under his
#: pelvis, his head's joint 4 cm over the neck's instead of 10; measured 2026-12-31).
JOINTS_FROM = {"Epic_thin": "thin", "Epic_normal": "Base", "Epic_heavy": "heavy"}
NEAR_CM, SKIN_AT_LEAST = 8.0, 150       # a joint goes with the skin within so many cm of it, and with at least so many points of it
RELAXED_AT_MOST = 40        # rounds of relaxing skin that the move turned over; the heavy man's upper arm needs more than the six builds' 12
#: What relaxing leaves in the fold of a heavy or a muscular armpit, where the arm's skin is turned and the trunk's is not: one or
#: two triangles of 0.16 to 0.29 cm2 (measured 2026-12-31), pinched between their neighbours. Up to this size they are laid flat.
SPLINTER_CM2 = 0.35
RELAXED_RINGS = (2, 4, 7, 11, 16, 22)       # and a wider piece of skin round it: his armpit's fold is wider than eleven edges
AXES_CM = 0.01              # cm within which Blender's points are the file's points, in the file's order
#: The bones whose skin keeps the shape it was drawn in: it is moved onto the skeleton and never turned (`turned_and_drawn`).
DRAWN = ("pelvis", "spine_", "neck_", "head", "clavicle_")
HIPS, SHOULDERS, FEET = ("thigh_l", "thigh_r"), ("upperarm_l", "upperarm_r"), ("foot_l", "foot_r")
LIMBS = {"arm": ("upperarm", "lowerarm", "hand"), "leg": ("thigh", "calf", "foot")}
UNDER_THE_FOLD = 0.35               # the share of an upper arm or a thigh, from its joint down, that stays as the end was drawn
RING_CM, ON_A_LIMB = 2.5, 0.9       # the skin within so many cm of an elbow or knee, and how much of a point a limb must hold
LENGTHS = (0.6, 1.5)                # how many times the mannequin's a bone of the shoulders or the neck may be
#: Where the chest is measured, as a share of the way down from the shoulder joints to the hip joints.
CHEST = {"at the armpits": 0.14, "at the nipples": 0.27, "under the bust": 0.40}
#: How far the finished mesh may be from the drawing, in cm (the coordinator, 2026-12-31): by the first words of what `shape_of` names.
LIMITS_OF_SHAPE = {"the neck": 0.5, "the shoulders' tops": 0.8, "across the shoulders": 1.0, "the chest": 0.7, "round the upper arm": 1.0}
TALL_CM, TALL_WITHIN, SOLES_WITHIN = 180.5, 0.3, 0.3
#: The nine places where each slider stands at -1, 0 or 1: (weight, muscle).
PLACES = tuple((weight, muscle) for muscle in (1, 0, -1) for weight in (-1, 0, 1))
RIMS_MEET = 0.3             # cm within which a point of the body's neck rim and one of the head's are the same point
RIM_ON_EDGE = 1.0           # cm a point of the head's rim may lie from the body's rim edge it is set onto
LIMITS = {"joint cm": 0.05, "seam cm": 0.02, "morph read back cm": 0.01, "crown against the head's joint cm": 0.1, "a level off the finest skin cm": 1.5}


def weights_of(sliders: tuple) -> dict:
    """{morph target: its weight} at (weight, muscle), as `CataclysmCharacterLook::MorphWeights` gives it."""
    weight, muscle = sliders
    return {"Weight_Low": max(-weight, 0.0), "Weight_High": max(weight, 0.0), "Muscle_Low": max(-muscle, 0.0), "Muscle_High": max(muscle, 0.0)}


def mixed(shapes: dict, sliders: tuple) -> np.ndarray:
    """The points at this place of the sliders: the middle's, and each end's difference from it by that end's weight."""
    middle = shapes[MIDDLE]
    return middle + sum(share * (shapes[end] - middle) for end, share in weights_of(sliders).items())


def axes_of(file: np.ndarray, blender: np.ndarray, within: float = AXES_CM) -> np.ndarray:
    """The table that turns a place of the file into Blender's (blender = file @ table.T): one of the 48 orders and signs of the axes.
    Raises when none brings every point within `within` cm: then the points are not the same points in the same order."""
    if len(file) == len(blender):
        for order in itertools.permutations(range(3)):
            for signs in itertools.product((1.0, -1.0), repeat=3):
                table = np.zeros((3, 3))
                table[np.arange(3), order] = signs
                if np.abs(file[:200] @ table.T - blender[:200]).max() < within and np.abs(file @ table.T - blender).max() < within:
                    return table
    raise RuntimeError(f"Blender's {len(blender)} points are not the file's {len(file)} in the file's order, whichever way the axes are turned")


def lies_on(points: np.ndarray, fine: np.ndarray, corners: np.ndarray, triangles: np.ndarray, places: np.ndarray) -> dict:
    """Where each point of a coarser level lies on the finest skin: on `triangles` (numbers into `corners`), at `places` on them.
    Answers the three points of its triangle, its share of each, and how far off the skin it stands, told along the triangle's two
    edges and its own direction: so it goes along when the triangle moves, turns or grows."""
    a, b, c = (fine[corners[triangles][:, number]] for number in range(3))
    first, second, there = b - a, c - a, places - a
    d00, d01, d11 = (first * first).sum(1), (first * second).sum(1), (second * second).sum(1)
    d20, d21 = (there * first).sum(1), (there * second).sum(1)
    under = np.maximum(d00 * d11 - d01 * d01, 1e-18)
    v, w = (d11 * d20 - d01 * d21) / under, (d00 * d21 - d01 * d20) / under
    up = np.cross(first, second)
    up /= np.maximum(np.linalg.norm(up, axis=1, keepdims=True), 1e-12)
    off = np.linalg.solve(np.stack([first, second, up], axis=2) + 1e-12 * np.eye(3), (points - places)[:, :, None])[:, :, 0]
    return {"corners": corners[triangles], "shares": np.stack([1.0 - v - w, v, w], axis=1), "off": off,
            "farthest cm": round(float(np.linalg.norm(points - places, axis=1).max()), 4)}


def laid_on(lies: dict, fine: np.ndarray) -> np.ndarray:
    """The points of a coarser level where the finest skin, now at `fine`, carries them (`lies_on`)."""
    a, b, c = (fine[lies["corners"][:, number]] for number in range(3))
    first, second = b - a, c - a
    up = np.cross(first, second)
    up /= np.maximum(np.linalg.norm(up, axis=1, keepdims=True), 1e-12)
    shares, off = lies["shares"], lies["off"]
    return shares[:, :1] * a + shares[:, 1:2] * b + shares[:, 2:] * c + off[:, :1] * first + off[:, 1:2] * second + off[:, 2:] * up


def stands_as(mesh: dict, was: np.ndarray, now: np.ndarray) -> np.ndarray:
    """The directions at a mesh's corners for skin that moved from `was` to `now`: Epic's own, changed as the skin's own changed."""
    change = sums.point_normals(now, mesh["corners"]) - sums.point_normals(was, mesh["corners"])
    stands = mesh["normals"] + change[mesh["corners"]]
    return stands / np.maximum(np.linalg.norm(stands, axis=2, keepdims=True), 1e-12)


def joints_with_the_skin(joints: np.ndarray, was: np.ndarray, now: np.ndarray, near: float = NEAR_CM, most: float = 40.0) -> np.ndarray:
    """(bones, 3): the joints of a body whose skin lay at `was`, for the same skin lying at `now`.

    A joint goes with the skin round it: every point within `near` cm (and further, until SKIN_AT_LEAST are found), the nearer
    counting more. It is moved, turned and grown as that skin is, never sheared: a knee stays in the middle of its knee however much
    thicker the thigh is, and the spine stays with the back when only the belly grows. A joint with no skin within `most` cm stays."""
    made = np.array(joints, float)
    for number, joint in enumerate(joints):
        far, reach = np.linalg.norm(was - joint, axis=1), near
        while (far < reach).sum() < SKIN_AT_LEAST and reach < most:
            reach *= 1.25
        numbers = np.flatnonzero(far < reach)
        if len(numbers) < SKIN_AT_LEAST:
            continue
        share = (1.0 - far[numbers] / reach) ** 2
        share /= share.sum()
        from_middle, to_middle = share @ was[numbers], share @ now[numbers]
        before, after = was[numbers] - from_middle, now[numbers] - to_middle
        left, sizes, right = np.linalg.svd((after * share[:, None]).T @ before)
        mirror = np.array([1.0, 1.0, np.sign(np.linalg.det(left @ right))])
        grown = float((sizes * mirror).sum() / max(float(share @ (before * before).sum(1)), 1e-12))
        made[number] = grown * (left * mirror) @ right @ (joint - from_middle) + to_middle
    return made


def middle_joints(places: dict, stood: dict, floor: float, scale: float) -> np.ndarray:
    """(bones, 3): the middle body's joints, summed, stood and scaled as `player_slider_ends` did its skin.

    `places` is {a part: (bones, 3)}, `stood` {a part: (its floor, its scale)}, `floor` and `scale` what the file of the ends holds
    for the middle. ONLY THE MIDDLE HAS JOINTS: an end is the middle's skin with the drawn difference laid on (`on_the_joints`)."""
    parts = {part: (here - (0.0, 0.0, stood[part][0])) * stood[part][1] for part, here in places.items()}
    made = ends.new_bodies({name: parts[f"Epic_{name}"] for name in ends.EPIC}, {shape: parts[shape] for shape in ends.TOLD},
                           {shape: parts[shape] for shape, _ in ends.MORE_BUST.values() if shape in parts})
    return (made[MIDDLE] - (0.0, 0.0, floor)) * scale


def shifted(tables: dict, parents: dict, ways: dict) -> dict:
    """The tables with some bones moved by `ways` {bone: (3,)}, and everything that hangs on them moved along. A bone is named after the one it hangs on."""
    made, moved = {}, {}
    for bone, table in tables.items():
        moved[bone] = moved.get(parents.get(bone), np.zeros(3)) + ways.get(bone, 0.0)
        made[bone] = table.copy()
        made[bone][:3, 3] += moved[bone]
    return made


def lengthened(tables: dict, parents: dict, shares: dict) -> dict:
    """The tables with some bones `shares` {bone: share} times as far from the bone each hangs on, in the same direction.

    ONLY A LENGTH OF ITS OWN SHOWS IN MOVEMENT. The game's skeleton takes the place of every bone of the body out of the clip and
    scales it by the mesh's own length ("AnimationScaled", read out of `SK_Mannequin.uasset` for all but the root, the balls of the
    feet and the bones that only lead a hand or a foot): the direction is always the clip's."""
    return shifted(tables, parents, {bone: (share - 1.0) * (tables[bone][:3, 3] - tables[parents[bone]][:3, 3]) for bone, share in shares.items()})


def own_lengths(theirs: dict, parents: dict, ours: dict) -> dict:
    """{a bone: how many times as far from the bone it hangs on as the mannequin's}, for the seven bones that set where the shoulders
    and the head stand: both collar bones' roots and both collar bones, so that the shoulder joints stand as wide apart and as high
    as the middle body's own, and both neck joints and the head's, so that the head's joint stands as high as its own.

    The mannequin's collar bones lie 1.3 cm higher and its head's joint 3.3 cm lower than the middle man's: laid onto those, the body
    lost 4.6 cm of neck and its shoulders stood at its mouth (seen 2026-12-31). The spine, the legs and the arms' lengths stay."""
    spine = theirs["spine_05"][:3, 3]
    root = np.mean([np.abs(theirs[f"clavicle_{side}"][:3, 3] - spine)[[0, 2]] for side in "lr"], axis=0)
    bone = np.mean([(theirs[f"upperarm_{side}"][:3, 3] - theirs[f"clavicle_{side}"][:3, 3])[[0, 2]] * (np.sign(theirs[f"clavicle_{side}"][0, 3] - spine[0]), 1.0)
                    for side in "lr"], axis=0)
    wide = abs(ours["upperarm_l"][0, 3] - ours["upperarm_r"][0, 3]) / 2.0
    high = (ours["upperarm_l"][2, 3] + ours["upperarm_r"][2, 3]) / 2.0 - spine[2]
    of_root, of_bone = np.linalg.solve(np.array([[root[0], bone[0]], [root[1], bone[1]]]), np.array([wide, high]))
    of_neck = (ours["head"][2, 3] - spine[2]) / (theirs["head"][2, 3] - spine[2])
    made = {"clavicle_l": of_root, "clavicle_r": of_root, "upperarm_l": of_bone, "upperarm_r": of_bone, "neck_01": of_neck, "neck_02": of_neck, "head": of_neck}
    if not all(LENGTHS[0] <= share <= LENGTHS[1] for share in made.values()):
        raise RuntimeError(f"the middle body's shoulders or head ask for a bone {made} times the mannequin's: outside {LENGTHS}")
    return {name: float(share) for name, share in made.items()}


def trunk_way(ours: dict, theirs: dict) -> dict:
    """How the skin that stays as drawn is moved: at the height of the hip joints by what brings the middle between them onto the
    skeleton's, at the height of the shoulder joints likewise, in a straight line between, and no further below or above."""
    (low, high), (low_there, high_there) = ([np.mean([tables[bone][:3, 3] for bone in pair], axis=0) for pair in (HIPS, SHOULDERS)] for tables in (ours, theirs))
    return {"from": float(low[2]), "to": float(high[2]), "low": low_there - low, "high": high_there - high}


def lifted(heights: np.ndarray, way: dict) -> tuple:
    """((n, 3) how far skin at these heights is moved, (n, 3) how much that changes with each cm of height)."""
    long = way["to"] - way["from"]
    share = np.clip((heights - way["from"]) / long, 0.0, 1.0)
    inside = (heights > way["from"]) & (heights < way["to"])
    return way["low"] + share[:, None] * (way["high"] - way["low"]), np.where(inside[:, None], (way["high"] - way["low"]) / long, 0.0)


def turned_and_drawn(points: np.ndarray, bones: np.ndarray, shares: np.ndarray, stack: np.ndarray, drawn: np.ndarray, way: dict) -> tuple:
    """((n, 3) the middle's skin on the skeleton, (n, 3, 3) how skin round each point was turned and stretched).

    A JOINT IS ONLY A PLACE TO TURN ABOUT. The skin of an arm, a leg, a hand or a foot is turned to where the skeleton holds that
    bone at rest (`stack`, the bones' own moves). The skin of `drawn` bones, the trunk, the collar bones, the neck and the head, is
    never turned: it keeps the shape it was drawn in and is only moved (`trunk_way`), wherever its joints lie inside it."""
    ways, slopes = lifted(points[:, 2], way)
    shear = np.broadcast_to(np.eye(3), (len(points), 3, 3)).copy()
    shear[:, :, 2] += slopes
    as_drawn = drawn[bones]
    there = np.einsum("pkij,pj->pki", stack[bones][:, :, :3, :3], points) + stack[bones][:, :, :3, 3]
    there = np.where(as_drawn[:, :, None], (points + ways)[:, None, :], there)
    turns = np.where(as_drawn[:, :, None, None], shear[:, None], stack[bones][:, :, :3, :3])
    return (there * shares[:, :, None]).sum(axis=1), (turns * shares[:, :, None, None]).sum(axis=1)


def stands_turned(normals: np.ndarray, corners: np.ndarray, turns: np.ndarray) -> np.ndarray:
    """The directions at a mesh's corners (triangles, 3, 3) for skin turned and stretched by `turns` (points, 3, 3)."""
    upright = np.linalg.inv(turns).transpose(0, 2, 1)[corners]
    stands = np.einsum("tcij,tcj->tci", upright, normals)
    return stands / np.maximum(np.linalg.norm(stands, axis=2, keepdims=True), 1e-12)


def share_on(bones: np.ndarray, shares: np.ndarray, which: np.ndarray) -> np.ndarray:
    """(n,): how much of each point the bones marked in `which` hold."""
    return (shares * which[bones]).sum(axis=1)


def along(points: np.ndarray, first: np.ndarray, second: np.ndarray) -> np.ndarray:
    """(n,): how far along the way from `first` to `second` each point lies, 0 at or before the first and 1 at or beyond the second."""
    way = second - first
    return np.clip((points - first) @ way / float(way @ way), 0.0, 1.0)


def limbs_of(order: list, parents: dict, joints: dict) -> dict:
    """{"arm_l", "arm_r", "leg_l", "leg_r": its bones above the elbow or knee, from there down, the hand's or foot's, whether it stands
    on the floor, and its three joints}."""
    def below(bone: str) -> np.ndarray:
        found = []
        for name in order:
            above = name
            while above is not None and above != bone:
                above = parents.get(above)
            found.append(above == bone)
        return np.array(found)

    made = {}
    for kind, (first, second, last) in LIMBS.items():
        for side in "lr":
            whole, lower = below(f"{first}_{side}"), below(f"{second}_{side}")
            made[f"{kind}_{side}"] = {"upper": whole & ~lower, "lower": lower, "end": below(f"{last}_{side}"), "stands": kind == "leg",
                                      "joints": np.array([joints[f"{bone}_{side}"][:3, 3] for bone in (first, second, last)])}
    return made


def leans(points: np.ndarray, lean: dict) -> np.ndarray:
    """An end's points, stood as the middle stands: its feet where the middle's are and its skull where the middle's is, and
    everything between moved by its height. The drawings do not all stand alike (the heavy man's shoulders lie 3 cm further forward
    over his feet than the middle man's), and the game's skeleton holds feet and head in one place for all five."""
    share = np.clip(points[:, 2] / lean["high"], 0.0, 1.0)
    return points - (lean["feet"] + share[:, None] * (lean["skull"] - lean["feet"]))


def limb_offsets(delta: np.ndarray, points: np.ndarray, bones: np.ndarray, shares: np.ndarray, limb: dict) -> tuple:
    """(how far an end's skin round the elbow or knee lies from the middle's, how far its hand or foot): each one move, in cm.

    A FOOT IS HELD BY ITS SOLE: how much higher it lies is how much higher its lowest point lies, not its middle, or a thinner foot
    would be lifted off the floor by half of what it is thinner."""
    on = share_on(bones, shares, limb["upper"]) + share_on(bones, shares, limb["lower"])
    _, middle, last = limb["joints"]
    line = (last - middle) / np.linalg.norm(last - middle)
    ring = (on > ON_A_LIMB) & (np.abs((points - middle) @ line) < RING_CM)
    end = share_on(bones, shares, limb["end"]) > ON_A_LIMB
    if not ring.any() or not end.any():
        raise RuntimeError("a limb without skin round its middle joint or on its end")
    at_end = delta[end].mean(axis=0)
    if limb["stands"]:
        at_end[2] = float((points + delta)[end, 2].min() - points[end, 2].min())
    return delta[ring].mean(axis=0), at_end


def on_the_joints(delta: np.ndarray, points: np.ndarray, bones: np.ndarray, shares: np.ndarray, limbs: dict, offsets: dict) -> np.ndarray:
    """How an end's skin lies against the middle's, with its elbows, knees, hands and feet kept on the middle's joints.

    AT THE SHOULDER AND THE HIP AN END IS AS IT WAS DRAWN, also where its own joint would lie centimetres from the middle's: that
    difference stays inside the flesh. FROM UNDER THE ARMPIT OR THE GROIN DOWN (UNDER_THE_FOLD) the difference is taken out again in
    a straight line along the upper arm or the thigh, so that the elbow's skin lies round the elbow's joint, and from there to the
    wrist or ankle likewise. Begun at the joint itself, it moved the arm's side of the heavy man's armpit 4 mm against the trunk's
    side of it and turned the small triangles in the fold over. The game holds
    both hands at one distance for a two-handed grip and both feet on one place, wherever the sliders stand. `offsets` is
    {a limb: `limb_offsets`}, `points` the middle's as drawn."""
    kept = delta.copy()
    for name, limb in limbs.items():
        first, middle, last = limb["joints"]
        at_middle, at_end = offsets[name]
        upper, lower = share_on(bones, shares, limb["upper"]), share_on(bones, shares, limb["lower"])
        down = np.clip((along(points, first, middle) - UNDER_THE_FOLD) / (1.0 - UNDER_THE_FOLD), 0.0, 1.0)
        kept -= (upper * down)[:, None] * at_middle + lower[:, None] * (at_middle + along(points, middle, last)[:, None] * (at_end - at_middle))
    return kept


def round_of(points: np.ndarray) -> float:
    """How far it is round a ring of skin, in cm: round the outline of its points, seen along the ring's own axis."""
    flat = points - points.mean(axis=0)
    _, _, ways = np.linalg.svd(flat, full_matrices=False)
    flat = flat @ ways[:2].T
    flat = flat[np.lexsort((flat[:, 1], flat[:, 0]))]

    def half(row) -> list:
        kept = []
        for point in row:
            while len(kept) >= 2 and (kept[-1][0] - kept[-2][0]) * (point[1] - kept[-2][1]) - (kept[-1][1] - kept[-2][1]) * (point[0] - kept[-2][0]) <= 0:
                kept.pop()
            kept.append(point)
        return kept[:-1]

    outline = np.array(half(flat) + half(flat[::-1]))
    return float(np.linalg.norm(outline - np.roll(outline, -1, axis=0), axis=1).sum())


def marks_of(body: np.ndarray, head: np.ndarray, weights: tuple, head_weights: tuple, order: list, joints: dict, limbs: dict, drawn: np.ndarray) -> dict:
    """Which points of the middle body and of its head the shape is measured at: {a mark: numbers of points}.

    Found once, on the middle as it was drawn, and held for every end and for the finished meshes: the same points of skin are
    measured in the drawing and on the skeleton. `weights` and `head_weights` are (bones, shares) of the body and the head."""
    front = np.sign(joints["ball_l"][1, 3] - joints["foot_l"][1, 3])
    shoulder, hip = (np.mean([joints[bone][:3, 3] for bone in pair], axis=0) for pair in (SHOULDERS, HIPS))
    reach = abs(joints["upperarm_l"][0, 3] - joints["upperarm_r"][0, 3]) / 2.0
    numbers, head_numbers = np.arange(len(body)), np.arange(len(head))
    skull = (share_on(*head_weights, np.array([bone == "head" for bone in order])) > 0.99) & (np.abs(head[:, 0]) < 1.0) & (front * (head[:, 1] - joints["head"][1, 3]) > 0)
    # THE NOTCH BETWEEN THE COLLAR BONES is where the body's skin ends in front, in the middle: the head's file holds the neck from there up.
    middle = (np.abs(body[:, 0]) < 1.0) & (front * (body[:, 1] - shoulder[1]) > 0)
    made = {"chin": head_numbers[skull][[head[skull, 2].argmin()]], "notch": numbers[middle][[body[middle, 2].argmax()]]}
    trunk = share_on(*weights, drawn) >= 0.75
    for side, sign in (("l", np.sign(joints["upperarm_l"][0, 3])), ("r", np.sign(joints["upperarm_r"][0, 3]))):
        far = sign * body[:, 0]
        top = (far > 0.70 * reach) & (far < 0.85 * reach) & (body[:, 2] > shoulder[2] - 4.0)
        made[f"top_{side}"] = numbers[top][[body[top, 2].argmax()]]
        level = (far > 0) & (np.abs(body[:, 2] - shoulder[2]) < 2.5)
        made[f"out_{side}"] = numbers[level][[far[level].argmax()]]
        limb = limbs[f"arm_{side}"]
        lies = along(body, limb["joints"][0], limb["joints"][1])
        made[f"arm_{side}"] = numbers[(share_on(*weights, limb["upper"]) >= 0.75) & (lies > 0.2) & (lies < 0.3)]
    for name, share in CHEST.items():
        made[name] = numbers[trunk & (np.abs(body[:, 2] - (shoulder[2] - share * (shoulder[2] - hip[2]))) < 0.6)]
    return made


def shape_of(body: np.ndarray, head: np.ndarray, marks: dict) -> dict:
    """What `LIMITS_OF_SHAPE` holds, measured at the marks, in cm."""
    chin = float(head[marks["chin"], 2].mean())
    made = {"the neck, from the chin down to the notch between the collar bones": chin - float(body[marks["notch"], 2].mean()),
            "the shoulders' tops under the chin": chin - float(np.mean([body[marks[f"top_{side}"], 2].mean() for side in "lr"])),
            "across the shoulders": float(abs(body[marks["out_l"], 0].mean() - body[marks["out_r"], 0].mean())),
            "round the upper arm at its top": float(np.mean([round_of(body[marks[f"arm_{side}"]]) for side in "lr"]))}
    for name in CHEST:
        made[f"the chest's width {name}"], made[f"the chest's depth {name}"] = (float(np.ptp(body[marks[name], axis])) for axis in (0, 1))
    return {name: round(value, 3) for name, value in made.items()}


def seam(body: np.ndarray, body_corners: np.ndarray, head: np.ndarray, head_corners: np.ndarray) -> dict:
    """How the head's neck rim lies on the body's, found where both stand as Epic made them.

    `same`: {a point of the head's rim: the body's point it is}; `on`: {a point of the head's rim that has no such partner: (a, b, share),
    the body's rim edge it lies on and how far along}. The head's other open edges (eyes, mouth) are not the neck: the neck's rim is what
    can be reached from a shared point along open edges. ValueError when the rims do not meet or a point lies off the other rim.
    """
    body_rim, head_rim = pb.rim_of(body_corners), pb.rim_of(head_corners)
    body_points = np.array(sorted({point for edge in body_rim for point in edge}))
    head_points = np.array(sorted({point for edge in head_rim for point in edge}))
    far = np.linalg.norm(body[body_points][:, None, :] - head[head_points][None, :, :], axis=2)
    same, apart = {}, []
    for row, point in enumerate(body_points.tolist()):
        if far[row].min() < RIMS_MEET:
            same[int(head_points[far[row].argmin()])] = point
            apart.append(float(far[row].min()))
    if not same:
        raise ValueError(f"the neck's two rims do not meet: the nearest points of body and head lie {far.min():.2f} cm apart")
    beside = {}
    for a, b in head_rim:
        beside.setdefault(a, set()).add(b)
        beside.setdefault(b, set()).add(a)
    neck, front = set(same), list(same)
    while front:
        for other in beside.get(front.pop(), ()):
            if other not in neck:
                neck.add(other)
                front.append(other)
    of_neck = set(same.values())
    edges = [(a, b) for a, b in body_rim if a in of_neck or b in of_neck]
    on = {}
    for point in sorted(neck - set(same)):
        best = None
        for a, b in edges:
            way = body[b] - body[a]
            share = float(np.clip((head[point] - body[a]) @ way / max(way @ way, 1e-12), 0.0, 1.0))
            off = float(np.linalg.norm(body[a] + share * way - head[point]))
            if best is None or off < best[0]:
                best = (off, a, b, share)
        if best[0] > RIM_ON_EDGE:
            raise ValueError(f"a point of the head's neck rim lies {best[0]:.2f} cm from the body's rim")
        on[point], _ = best[1:], apart.append(best[0])
    return {"same": same, "on": on, "farthest cm": round(max(apart), 4)}


def closed(head: np.ndarray, body: np.ndarray, lies: dict) -> np.ndarray:
    """The head's points with its neck rim laid on the body's rim (`seam`): a straight sum of the body's points, so it holds in every mix."""
    points = head.copy()
    for mine, yours in lies["same"].items():
        points[mine] = body[yours]
    for mine, (a, b, share) in lies["on"].items():
        points[mine] = body[a] + share * (body[b] - body[a])
    return points


def gap(head: np.ndarray, body: np.ndarray, lies: dict) -> float:
    """How far, in cm, the head's neck rim lies from the body's at the worst point."""
    return float(np.abs(closed(head, body, lies) - head).max()) if lies["same"] or lies["on"] else 0.0


def rim_weights(bones: np.ndarray, shares: np.ndarray, body_bones: np.ndarray, body_shares: np.ndarray, lies: dict, most: int) -> tuple:
    """The head's weights with those of its neck rim taken from the body: the body point's own, or both ends' of the body's edge by the
    share, the `most` largest kept. A rim point then follows every bone as the body's rim does."""
    wide = max(bones.shape[1], most)
    bones, shares = (np.pad(table, ((0, 0), (0, wide - table.shape[1]))) for table in (bones, shares))

    def laid(parts: list) -> tuple:
        total = {}
        for point, share in parts:
            for bone, held in zip(body_bones[point].tolist(), body_shares[point].tolist(), strict=True):
                if held > 0:
                    total[bone] = total.get(bone, 0.0) + share * held
        best = sorted(total.items(), key=lambda entry: -entry[1])[:most]
        whole = sum(held for _, held in best)
        return [bone for bone, _ in best] + [0] * (wide - len(best)), [held / whole for _, held in best] + [0.0] * (wide - len(best))

    for mine, yours in lies["same"].items():
        bones[mine], shares[mine] = laid([(yours, 1.0)])
    for mine, (a, b, share) in lies["on"].items():
        bones[mine], shares[mine] = laid([(a, 1.0 - share), (b, share)])
    return bones, shares


def only_parts(mesh: dict, slot_of: np.ndarray) -> tuple[dict, np.ndarray]:
    """A head with only the triangles whose part has a place (slot_of >= 0), its points counted anew: (the mesh, which old points stay)."""
    keep = slot_of[mesh["slot"]] >= 0
    used = np.unique(mesh["corners"][keep])
    number = np.full(len(mesh["points"]), -1, np.int64)
    number[used] = np.arange(len(used))
    cut = {**mesh, "corners": number[mesh["corners"][keep]], "slot": slot_of[mesh["slot"]][keep]}
    for key in ("points", "was", "bones", "shares"):
        cut[key] = mesh[key][used]
    for key in (*pb.AT_CORNERS, "uv2"):
        if mesh.get(key) is not None:
            cut[key] = mesh[key][keep]
    return cut, used


# ------------------------------------------------------------------------------------------------ inside Blender


#: THE UNDERCLOTHES ARE PAINTED INTO THE BODY'S POINTS, as a colour the game's material reads (`CLOTH`: red above a half is cloth): no
#: picture of a figure that could reach the owner shows it bare (the coordinator's rules). Told by height on the MIDDLE body, as
#: shares of its own lengths, so that every end wears the same skin as cloth and the cloth goes along with the sliders. Shorts from
#: under the hip joints by SHORTS[0] of their height over the floor up to SHORTS[1] over them; for a woman a band round the chest as
#: well, from TOP[0] to TOP[1] of the way from the shoulder joints down to the hip joints. An arm's skin is never cloth (ARMS_SKIN:
#: what carries a point by more than BY_AN_ARM). THE COLOUR IS HOW FAR INSIDE THE CLOTH A POINT LIES, a half at its hem and whole
#: HEM (a share of the hip joints' height) inside it: between two points the game draws the hem as a straight line at its own
#: height. As a place of triangles of its own the hem was a row of teeth three centimetres long (seen 2026-12-31).
CLOTH = "Cloth"
SHORTS, TOP, HEM = (-0.18, 0.09), (0.49, 0.17), 0.03
ARMS_SKIN, BY_AN_ARM = ("upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky"), 0.3


def underclothes(points: np.ndarray, bones: np.ndarray, shares: np.ndarray, order: list, joints: dict, woman: bool) -> np.ndarray:
    """(N,) how far inside the underclothes each point of a body lies: 0 for skin, 0.5 at a hem, 1 for cloth. `joints` is {bone: its
    4x4 table}; up is +Z."""
    hip = float(np.mean([joints[bone][2, 3] for bone in ("thigh_l", "thigh_r")]))
    shoulder = float(np.mean([joints[bone][2, 3] for bone in ("upperarm_l", "upperarm_r")]))
    high = points[:, 2]
    inside = np.minimum(high - (hip + SHORTS[0] * hip), hip + SHORTS[1] * hip - high)
    if woman:
        inside = np.maximum(inside, np.minimum(high - (shoulder - TOP[0] * (shoulder - hip)), shoulder - TOP[1] * (shoulder - hip) - high))
    of_an_arm = np.array([name.startswith(ARMS_SKIN) for name in order])
    by_an_arm = (shares * of_an_arm[bones]).sum(1)
    inside = np.minimum(inside, (BY_AN_ARM - by_an_arm) / BY_AN_ARM * 4.0 * HEM * hip)
    return np.clip(0.5 + inside / (2.0 * HEM * hip), 0.0, 1.0)


def painted(thing, cloth: np.ndarray, corners: np.ndarray) -> None:
    """Paints `cloth` (a value a point) into the colours of a mesh in Blender, red, green and blue alike, at every corner."""
    layer = thing.data.color_attributes.new(CLOTH, "FLOAT_COLOR", "CORNER")
    at_corners = cloth[corners.ravel()]
    layer.data.foreach_set("color", np.column_stack([at_corners, at_corners, at_corners, np.ones(len(at_corners))]).astype(np.float32).ravel())
    thing.data.color_attributes.active_color = layer


def settled(mesh: dict, order: list) -> dict:
    """What is done to a mesh once it is carried over: skin the move has turned over is relaxed, splinters are laid flat."""
    stands, stood = pb.at_points(mesh), pb.at_points(mesh, "normals_was")

    def over(points, stands=stands):
        return sums.turned_over(points, stands, mesh["corners"], mesh["was"], stood)[0]

    said = {"turned over before the skin was relaxed": int(over(mesh["points"]).sum())}
    lay = mesh["points"]
    mesh["points"], said["rounds of relaxing"], _ = sums.relaxed(mesh["points"], mesh["corners"], over, rounds=RELAXED_AT_MOST, rings=RELAXED_RINGS)
    shifted = (np.linalg.norm(mesh["points"] - lay, axis=1) > 1e-6)[mesh["corners"]]
    mesh["normals"][shifted] = sums.point_normals(mesh["points"], mesh["corners"])[mesh["corners"][shifted]]
    stands = pb.at_points(mesh)
    mesh["points"], said["splinters laid flat"], _ = sums.slivers_flat(mesh["points"], mesh["corners"], lambda points: over(points, stands), most_cm2=SPLINTER_CM2)
    still = over(mesh["points"], stands)
    where = np.array(order)[mesh["bones"][mesh["corners"][still][:, 0], 0]].tolist()
    said["turned over"], said["turned over at"] = int(still.sum()), {bone: where.count(bone) for bone in sorted(set(where))}
    at = mesh["points"][mesh["corners"][still]]
    said["turned over, each in cm2"] = np.round(np.linalg.norm(np.cross(at[:, 1] - at[:, 0], at[:, 2] - at[:, 0]), axis=1) / 2.0, 3).tolist()
    said["turned over, how each faced before and faces now"] = np.round(np.stack([sums.facing(mesh["was"], stood, mesh["corners"])[still], sums.facing(mesh["points"], stands, mesh["corners"])[still]], axis=1), 2).tolist()
    return said


def carried(mesh: dict, bones: np.ndarray, shares: np.ndarray, stack: np.ndarray) -> dict:
    """A mesh as Epic made it, carried onto the common skeleton by its own body's moves, with the weights given (the middle's)."""
    points, _ = sums.skinned(mesh["was"], None, bones, shares, stack)
    at = mesh["corners"].ravel()
    _, stands = sums.skinned(mesh["was"][at], mesh["normals"].reshape(-1, 3), bones[at], shares[at], stack)
    return {**mesh, "points": points, "normals": stands.reshape(-1, 3, 3), "normals_was": mesh["normals"], "bones": bones, "shares": shares}


def with_morphs(thing, ends: dict) -> None:
    """The four ends as shape keys of the mesh: Blender writes them into the FBX as morph targets."""
    thing.shape_key_add(name="Basis", from_mix=False)
    for name, points in ends.items():
        key = thing.shape_key_add(name=name, from_mix=False)
        key.data.foreach_set("co", points.astype(np.float32).ravel())


def morphs_read_back(path) -> dict:
    """The file as it was written, read again: {a morph target or `Basis`: its points in cm}."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(path), automatic_bone_orientation=False, ignore_leaf_bones=False, use_custom_normals=True, use_anim=False)
    new = [thing for thing in bpy.data.objects if thing not in before]
    found = {}
    for thing in (one for one in new if one.type == "MESH" and one.data.shape_keys):
        world = np.array(thing.matrix_world)
        size = float(np.linalg.norm(world[:3, 0]))
        for key in thing.data.shape_keys.key_blocks:
            flat = np.empty(len(key.data) * 3, np.float32)
            key.data.foreach_get("co", flat)
            found[key.name] = (flat.reshape(-1, 3).astype(float) @ world[:3, :3].T + world[:3, 3]) / size
    data = [thing.data for thing in new if thing.data is not None]
    bpy.data.batch_remove(new)
    bpy.data.batch_remove([one for one in data if one.users == 0])
    return found


def skull_moves(cut: dict, order: list, over_the_joint: float = 9.0) -> dict:
    """How far the ends move a head's skull from where the middle has it, in cm: the points only the head's joint carries, and
    every point higher than `over_the_joint` cm over where the lowest of those lies (the crown, whatever carries it)."""
    middle = cut[MIDDLE]
    head = (np.array(order)[middle["bones"]] == "head") & (middle["shares"] > 0.0)
    alone = head.any(1) & (np.where(head, middle["shares"], 0.0).sum(1) > 0.999)
    if not alone.any():
        return {"only the head's joint": -1.0, "the crown": -1.0}
    high = middle["points"][:, 2] > middle["points"][alone, 2].min() + over_the_joint
    moved = {which: np.linalg.norm(cut[which]["points"] - middle["points"], axis=1) for which in ENDS}
    return {"only the head's joint": round(max(float(far[alone].max()) for far in moved.values()), 4),
            "the crown": round(max(float(far[high].max()) for far in moved.values()), 4), "points only the head's joint carries": int(alone.sum())}


def nearest_on(points: np.ndarray, fine: np.ndarray, corners: np.ndarray) -> tuple:
    """(the triangle of the finest skin each point lies nearest to, the place on it)."""
    from mathutils.bvhtree import BVHTree

    tree = BVHTree.FromPolygons([tuple(point) for point in fine.tolist()], [tuple(corner) for corner in corners.tolist()])
    found = [tree.find_nearest(tuple(point)) for point in points.tolist()]
    return np.array([one[2] for one in found], np.int64), np.array([tuple(one[0]) for one in found], float)


def levels_of(carrier: dict, finest: dict, levels) -> tuple:
    """({an end: {a level: its mesh}}, {a level: how far its points stood off the finest skin as Epic made it}): every level of the
    `carrier` (a file of Epic's, read whole) for each of the five, whose finest points are `finest`."""
    made, off = {which: {} for which in finest}, {}
    for level in sorted(levels):
        here = carrier[level]
        lies = lies_on(here["was"], carrier[0]["was"], carrier[0]["corners"], *nearest_on(here["was"], carrier[0]["was"], carrier[0]["corners"]))
        off[level] = lies["farthest cm"]
        for which, fine in finest.items():
            points = laid_on(lies, fine)
            made[which][level] = {**here, "points": points, "was": points.copy(), "normals": stands_as(here, here["was"], points)}
    return made, off


def joints_of(parts, sex: str, made, table: np.ndarray, carrier: dict, parents: dict) -> tuple:
    """({a bone: its 4x4 table}, what was measured): the told Base's bones, each where the sums put the MIDDLE body's joint."""
    own = FACES[sex][0]
    told = list(ends.TOLD) + ([shape for shape, _ in ends.MORE_BUST.values()] if sex == "Woman" else [])
    frames = {shape: (carrier if shape == BODY_OF else pb.read(parts / own / f"{shape}_Body.fbx", set())[0]) for shape in told}
    order = [bone for bone in carrier if all(bone in here for here in frames.values())]
    skins = {shape: ends.mesh(parts / own / f"{shape}_Body.fbx")[0] for shape in (*told, *JOINTS_FROM)}
    stood = {shape: ends.stood(skin, ends.mesh(parts / own / f"{shape}_Head.fbx")[0]) for shape, skin in skins.items()}
    # IN THE FILE'S AXES, where the skins are: a place of Blender's is the file's turned by `table`.
    places = {shape: np.array([here[bone][:3, 3] for bone in order]) @ table for shape, here in frames.items()}
    for person, shape in JOINTS_FROM.items():
        places[person] = joints_with_the_skin(places[shape], skins[shape], skins[person])
    # HOW WELL A JOINT GOES ALONG WITH THE SKIN, tried where the answer is known: the Base's joints taken to another told body.
    tried = {shape: np.linalg.norm(joints_with_the_skin(places[BODY_OF], skins[BODY_OF], skins[shape]) - places[shape], axis=1) for shape in ("thin", "heavy", "high")}
    said = {"joints taken with the skin from the told Base to a told body, against that body's own: farthest cm":
            {shape: [order[int(far.argmax())], round(float(far.max()), 2), "middle of all", round(float(np.median(far)), 2)] for shape, far in tried.items()}}
    middle = middle_joints(places, stood, float(made["floors"][0]), float(made["scales"][0]))
    found = {bone: carrier[bone].copy() for bone in order}
    for bone, place in zip(order, middle @ table.T, strict=True):
        found[bone][:3, 3] = place
    return found, said


def one_sex(folder, out, sex: str, faces: tuple, numbers: dict, skulls: dict | None = None) -> dict:
    """`skulls`, when given, is filled for whoever lays hair on the heads (`player_hair.py`): {a face: {"was": the points of its
    finest head as Epic's file has them, in the file's order, and for the middle and each end those points on the skeleton},
    "order", "common", "hangs": the skeleton}. Nothing that is written changes by it."""
    began = time.monotonic()
    body_levels, head_levels = {level[0] for level in pb.LEVELS}, {level[1] for level in pb.LEVELS}
    source, own, made = folder / "shapes" / "parts", FACES[sex][0], np.load(ends.file_of(folder / "shapes", sex))
    carrier_frames, hung, carrier = pb.read(source / own / f"{BODY_OF}_Body.fbx", {0, *body_levels})
    table = axes_of(ends.mesh(source / own / f"{BODY_OF}_Body.fbx")[0], carrier[0]["was"])
    if not np.array_equal(table[2], (0.0, 0.0, 1.0)):
        raise RuntimeError(f"Blender's up is not the file's up: {table.tolist()}")
    ours, joints_said = joints_of(source, sex, made, table, carrier_frames, hung)
    bodies, body_off = levels_of(carrier, {which: made[f"{which}_body"] * 100.0 @ table.T for which in (MIDDLE, *ENDS)}, body_levels)
    mannequin, hangs, exact = pb.theirs_of(numbers, ours, hung)
    # ONE SKELETON FOR ALL FIVE, which no slider moves: the mannequin's, with the shoulders and the head where the MIDDLE body has them
    # (as far as a length can put them there) and the fingers eased as the middle's hand asks.
    lengths = own_lengths(mannequin, hangs, ours)
    common, fingers_off = sums.fingers_eased(ours, lengthened(mannequin, hangs, lengths), hangs)
    order = list(common)
    kept = {bone for bone in common if bone in ours}
    drawn = np.array([bone.startswith(DRAWN) for bone in order])
    way, limbs = trunk_way(ours, common), limbs_of(order, hangs, ours)
    first = bodies[MIDDLE][pb.LEVELS[0][0]]
    first_weights = sums.weights_onto(first["bones"], first["shares"], first["names"], sums.folded(first["names"], hung, kept), order, pb.LEVELS[0][2])

    def stack_for(goal: dict) -> np.ndarray:
        tables = sums.moves(ours, goal, sums.stretches(ours, goal, hangs))
        return np.array([tables.get(bone, np.eye(4)) for bone in order])

    # THE SOLES STAND ON THE FLOOR. The mannequin's ankle lies lower over its sole than these people's, so a foot turned about the
    # skeleton's ankle would stand that far under the floor: the foot's skin, and the end of the calf's, is set that much higher.
    sunk = -float(turned_and_drawn(first["was"], *first_weights, stack_for(common), drawn, way)[0][:, 2].min())
    stack = stack_for(shifted(common, hangs, dict.fromkeys(FEET, np.array((0.0, 0.0, sunk)))))
    # HOW EACH END STANDS AGAINST THE MIDDLE, and how far its elbows, knees, hands and feet lie from the middle's: from the finest level.
    stiff = made[f"stiff_{own}"]
    skull = {which: made[f"{which}_head_{own}"][stiff].mean(0) * 100.0 @ table.T for which in (MIDDLE, *ENDS)}
    feet = share_on(*first_weights, limbs["leg_l"]["end"] | limbs["leg_r"]["end"]) > ON_A_LIMB
    lean, offsets, on_the_floor = {}, {}, turned_and_drawn(first["was"], *first_weights, stack, drawn, way)
    for which in ENDS:
        raw = bodies[which][pb.LEVELS[0][0]]["was"] - first["was"]
        lean[which] = {"feet": raw[feet].mean(axis=0), "skull": skull[which] - skull[MIDDLE], "high": float(skull[MIDDLE][2])}
        lean[which]["feet"][2] = float(bodies[which][pb.LEVELS[0][0]]["was"][feet, 2].min() - first["was"][feet, 2].min())        # both stand on their soles
        delta = leans(bodies[which][pb.LEVELS[0][0]]["was"], lean[which]) - first["was"]
        offsets[which] = {name: limb_offsets(delta, first["was"], *first_weights, limb) for name, limb in limbs.items()}
        # ITS SOLES ON THE FLOOR ON THE SKELETON TOO: a foot turned to where the skeleton holds it stands a little otherwise than drawn.
        for _ in range(2):
            stands = on_the_floor[0] + np.einsum("pij,pj->pi", on_the_floor[1], on_the_joints(delta, first["was"], *first_weights, limbs, offsets[which]))
            for side in "lr":
                foot = share_on(*first_weights, limbs[f"leg_{side}"]["end"]) > ON_A_LIMB
                low = np.array((0.0, 0.0, float(stands[foot, 2].min())))
                offsets[which][f"leg_{side}"] = (offsets[which][f"leg_{side}"][0], offsets[which][f"leg_{side}"][1] + np.linalg.solve(stack[order.index(f"foot_{side}")][:3, :3], low))
    said = {"exact": exact, "bones": len(order), "axes": table.tolist(), **joints_said, "a level's points off the finest skin, cm": {"body": body_off, "heads": {}},
            "bones as many times as far from the bone they hang on as the mannequin's": {bone: round(share, 4) for bone, share in lengths.items()},
            "collar bones shorter than the mannequin's, cm": round(max(0.0, sums.collar_bone_shorter(common, mannequin)), 3),
            "the shoulder joints nearer each other than the mannequin's, cm": round(float(abs(mannequin["upperarm_l"][0, 3] - mannequin["upperarm_r"][0, 3]) - abs(common["upperarm_l"][0, 3] - common["upperarm_r"][0, 3])), 3),
            "the head's joint higher than the mannequin's, cm": round(float(common["head"][2, 3] - mannequin["head"][2, 3]), 3),
            "the trunk's skin is moved, cm, at the hip joints and at the shoulder joints": [np.round(way["low"], 3).tolist(), np.round(way["high"], 3).tolist()],
            "the feet's skin set higher than the ankle asks, cm": round(sunk, 3),
            "how an end stands against the middle, cm, at its feet and at its skull": {which: [np.round(here["feet"], 3).tolist(), np.round(here["skull"], 3).tolist()] for which, here in lean.items()},
            "an end's elbows, knees, hands and feet from the middle's, taken out again, cm":
                {which: {name: [round(float(np.linalg.norm(at)), 2) for at in here] for name, here in found.items()} for which, found in offsets.items()},
            "finger joints off the mannequin's, cm": round(max(fingers_off.values(), default=0.0), 3), "levels": [], "faces": {}}
    left_is_plus = bool(ours["clavicle_l"][0, 3] > ours["clavicle_r"][0, 3])
    holder = pb.skeleton(common, hangs, "Armature")
    # THE SKIN IS TWELVE MATERIAL PLACES (`player_skin_places.py`), named alike for both sexes: the game hides a place by its name
    skin = [bpy.data.materials.get(name) or bpy.data.materials.new(name) for name in skin_places.NAMES]
    placed = []                             # the levels whose places are found, finest first
    fitted = {}                             # {level number: {which: the body's mesh on the skeleton}}
    for number, (body_level, _, most) in enumerate(pb.LEVELS):
        middle = bodies[MIDDLE][body_level]
        bones, shares = sums.weights_onto(middle["bones"], middle["shares"], middle["names"], sums.folded(middle["names"], hung, kept), order, most)
        moved, turns = turned_and_drawn(middle["was"], bones, shares, stack, drawn, way)
        cloth = underclothes(moved, bones, shares, order, common, sex == "Woman")
        level = {"triangles": len(middle["corners"]), "points": len(middle["points"]), "points of underclothes": int((cloth > 0.5).sum()), "shapes": {}}
        first = not placed
        place = skin_places.of_a_level(placed, moved, middle["corners"], bones, shares, order, {bone: at[:3, 3] for bone, at in common.items()}, skin_places.CUTS[sex])
        fitted[number] = {}
        for which in (MIDDLE, *ENDS):
            mesh = bodies[which][body_level]
            if len(mesh["points"]) != len(middle["points"]) or not np.array_equal(mesh["corners"], middle["corners"]):
                raise RuntimeError(f"{sex}_{which}, level {body_level}: not the middle's points in the middle's order")
            points = moved.copy()
            if which != MIDDLE:         # THE MIDDLE'S SKIN WITH THE DRAWN DIFFERENCE LAID ON, turned as the skin under it was
                points += np.einsum("pij,pj->pi", turns, on_the_joints(leans(mesh["was"], lean[which]) - middle["was"], middle["was"], bones, shares, limbs, offsets[which]))
            mesh = {**mesh, "points": points, "normals": stands_turned(mesh["normals"], mesh["corners"], turns), "normals_was": mesh["normals"],
                    "bones": bones, "shares": shares, "slot": place}
            level["shapes"][which] = settled(mesh, order)
            fitted[number][which] = mesh
        level["skin places"] = skin_places.said(place, moved, middle["corners"], [fitted[number][MIDDLE]["normals"], fitted[number][MIDDLE]["uv"]],
                                                 skin_places.CUTS[sex] if first else None)
        if level["skin places"]["wrong"]:
            raise RuntimeError(f"{sex}, level {number}: the skin's places: {level['skin places']['wrong']}")
        level["morph targets reach, cm"] = {which: round(float(np.linalg.norm(fitted[number][which]["points"] - fitted[number][MIDDLE]["points"], axis=1).max()), 2) for which in ENDS}
        (out / sex).mkdir(parents=True, exist_ok=True)
        thing = pb.thing_of(f"{sex}_L{number}", fitted[number][MIDDLE], order, holder, skin)
        with_morphs(thing, {which: fitted[number][which]["points"] for which in ENDS})
        painted(thing, cloth, middle["corners"])
        pb.write(out / sex / f"{sex}_L{number}.fbx", [thing], holder, colours=True)
        level["read back"] = pb.read_back(out / sex / f"{sex}_L{number}.fbx", common)
        level["read back"]["farthest from the mannequin's, cm"] = round(max(float(np.linalg.norm(common[bone][:3, 3] - mannequin[bone][:3, 3])) for bone in common if bone in mannequin), 3)
        back = morphs_read_back(out / sex / f"{sex}_L{number}.fbx")
        level["morph targets in the file"] = sorted(name for name in back if name != "Basis")
        level["morph targets off what was written, cm"] = round(max((float(np.abs(back[which] - fitted[number][which]["points"]).max()) for which in ENDS if which in back), default=-1.0), 5)
        bpy.data.objects.remove(thing)
        if number == 0:
            for which in (MIDDLE, *ENDS):           # each of the five alone, for whoever fits armour to them
                (out / f"{sex}_{which}").mkdir(parents=True, exist_ok=True)
                alone = pb.thing_of(f"{sex}_{which}_L0", fitted[0][which], order, holder, skin)
                pb.write(out / f"{sex}_{which}" / f"{sex}_{which}_L0.fbx", [alone], holder)
                bpy.data.objects.remove(alone)
        said["levels"].append(level)
    wears = [bpy.data.materials.new(name) for name in pb.SLOTS[1:]]
    # A HEAD'S SKIN UNDER THE NECK FITTING LINE is a place of its own behind the others, so that a collar or a shoulder piece can hide it
    neck_place = bpy.data.materials.get(skin_places.HEAD_NECK) or bpy.data.materials.new(skin_places.HEAD_NECK)
    for face in faces:
        here = {"levels": []}
        _, face_parents, head_carrier = pb.read(source / face / f"{HEAD_OF}_Head.fbx", {0, *head_levels})
        head_table = axes_of(ends.mesh(source / face / f"{HEAD_OF}_Head.fbx")[0], head_carrier[0]["was"])
        heads, said["a level's points off the finest skin, cm"]["heads"][face] = levels_of(
            head_carrier, {which: made[f"{which}_head_{face}"] * 100.0 @ head_table.T for which in (MIDDLE, *ENDS)}, head_levels)
        if not np.allclose(head_table, table):
            raise RuntimeError(f"{face}: the head's file does not stand as the body's: {head_table.tolist()}")
        all_parents = {**face_parents, **hung}
        if skulls is not None:
            # THE FINEST HEAD, WHOLE AND IN THE FILE'S ORDER: Epic made its hair on a head of these points, and hair is carried
            # from that head to this one point by point. Moved as the levels below are; the neck's rim is not closed here.
            fine = levels_of(head_carrier, {which: made[f"{which}_head_{face}"] * 100.0 @ head_table.T for which in (MIDDLE, *ENDS)}, {0})[0]
            bones, shares = sums.weights_onto(fine[MIDDLE][0]["bones"], fine[MIDDLE][0]["shares"], fine[MIDDLE][0]["names"],
                                              sums.folded(fine[MIDDLE][0]["names"], all_parents, kept), order, pb.LEVELS[0][2])
            moved, turns = turned_and_drawn(fine[MIDDLE][0]["was"], bones, shares, stack, drawn, way)
            skulls[face] = {"was": fine[MIDDLE][0]["was"], "corners": fine[MIDDLE][0]["corners"], MIDDLE: moved,
                            **{which: moved + np.einsum("pij,pj->pi", turns, leans(fine[which][0]["was"], lean[which]) - fine[MIDDLE][0]["was"]) for which in ENDS}}
            skulls.update({"order": order, "common": common, "hangs": hangs})
        for number, (_, head_level, most) in enumerate(pb.LEVELS):
            middle = heads[MIDDLE][head_level]
            bones, shares = sums.weights_onto(middle["bones"], middle["shares"], middle["names"], sums.folded(middle["names"], all_parents, kept), order, most)
            parts, _ = sums.head_parts(middle["was"], middle["corners"], middle["slot"], left_is_plus)
            slot_of = np.array([pb.HEAD_SLOTS.get(parts.get(slot), 0) - 1 for slot in range(len(middle["slots"]))])
            cut, lies = {}, None
            for which in (MIDDLE, *ENDS):
                mesh = heads[which][head_level]
                if len(mesh["points"]) != len(middle["points"]) or not np.array_equal(mesh["corners"], middle["corners"]):
                    raise RuntimeError(f"{face} on {sex}_{which}, level {head_level}: not the middle's points in the middle's order")
                cut[which], _ = only_parts({**mesh, "bones": bones, "shares": shares, "normals_was": mesh["normals"]}, slot_of)
                if lies is None:        # found once, on the middle as Epic made it, and held for all five
                    of_skin = cut[which]["corners"][cut[which]["slot"] == 0]
                    lies = seam(fitted[number][MIDDLE]["was"], fitted[number][MIDDLE]["corners"], cut[which]["was"], of_skin)
                    rim = (fitted[number][MIDDLE]["bones"], fitted[number][MIDDLE]["shares"])
                cut[which]["bones"], cut[which]["shares"] = rim_weights(cut[which]["bones"], cut[which]["shares"], *rim, lies, most)
                if which == MIDDLE:
                    moved, turns = turned_and_drawn(cut[which]["was"], cut[which]["bones"], cut[which]["shares"], stack, drawn, way)
                    cut[which]["normals"] = stands_turned(cut[which]["normals"], cut[which]["corners"], turns)
                    cut[which]["points"] = moved.copy()
                else:
                    cut[which]["points"] = moved + np.einsum("pij,pj->pi", turns, leans(cut[which]["was"], lean[which]) - cut[MIDDLE]["was"])
                before = gap(cut[which]["points"], fitted[number][which]["points"], lies)
                cut[which]["points"] = closed(cut[which]["points"], fitted[number][which]["points"], lies)
                cut[which]["open before it was closed, cm"] = round(before, 4)
            if number == 0 and face == own:
                # THE SHAPE AGAINST THE DRAWING: the same points of skin, as summed and on the skeleton, [drawn, finished, the difference].
                marks = marks_of(fitted[0][MIDDLE]["was"], cut[MIDDLE]["was"], (fitted[0][MIDDLE]["bones"], fitted[0][MIDDLE]["shares"]),
                                 (cut[MIDDLE]["bones"], cut[MIDDLE]["shares"]), order, ours, limbs, drawn)
                said["the shape against the drawing, cm"] = {}
                for which in (MIDDLE, *ENDS):
                    was, now = shape_of(fitted[0][which]["was"], cut[which]["was"], marks), shape_of(fitted[0][which]["points"], cut[which]["points"], marks)
                    said["the shape against the drawing, cm"][which] = {name: [was[name], now[name], round(now[name] - was[name], 3)] for name in was}
                said["tall, cm"] = {which: round(float(cut[which]["points"][:, 2].max()), 3) for which in cut}
                said["the soles from the floor, cm"] = {which: round(float(fitted[0][which]["points"][:, 2].min()), 3) for which in cut}
            # ONE LIGHT ACROSS THE NECK: a rim point of the head stands as the body's skin stands there.
            stands = pb.at_points(fitted[number][MIDDLE])
            stands /= np.maximum(np.linalg.norm(stands, axis=1, keepdims=True), 1e-12)
            for mine, yours in lies["same"].items():
                cut[MIDDLE]["normals"][cut[MIDDLE]["corners"] == mine] = stands[yours]
            for mine, (a, b, share) in lies["on"].items():
                both = (1.0 - share) * stands[a] + share * stands[b]
                cut[MIDDLE]["normals"][cut[MIDDLE]["corners"] == mine] = both / max(np.linalg.norm(both), 1e-12)
            (out / face).mkdir(parents=True, exist_ok=True)
            neck = skin_places.head_neck(cut[MIDDLE]["points"], cut[MIDDLE]["corners"], cut[MIDDLE]["slot"] == 0, float(common["neck_01"][2, 3]))
            if not neck.any():
                raise RuntimeError(f"{face}, level {number}: no triangle of the head's skin is its neck")
            thing = pb.thing_of(f"{face}_L{number}", {**cut[MIDDLE], "slot": np.where(neck, len(wears), cut[MIDDLE]["slot"])}, order, holder, [*wears, neck_place])
            with_morphs(thing, {which: cut[which]["points"] for which in ENDS})
            pb.write(out / face / f"{face}_L{number}.fbx", [thing], holder)
            bpy.data.objects.remove(thing)
            head_back, body_back = morphs_read_back(out / face / f"{face}_L{number}.fbx"), morphs_read_back(out / sex / f"{sex}_L{number}.fbx")
            names = {MIDDLE: "Basis", **{which: which for which in ENDS}}
            # THE SEAM, MEASURED ON THE TWO FILES AS THEY WERE WRITTEN, at each of the nine places of the sliders.
            open_at = {f"{weight:+d} {muscle:+d}": round(gap(mixed({which: head_back[names[which]] for which in names}, (weight, muscle)),
                                                             mixed({which: body_back[names[which]] for which in names}, (weight, muscle)), lies), 5)
                       for weight, muscle in PLACES} if all(name in head_back and name in body_back for name in names.values()) else {}
            here["levels"].append({
                "triangles": len(cut[MIDDLE]["corners"]), "points": len(cut[MIDDLE]["points"]),
                "triangles by material": {pb.SLOTS[slot + 1]: int((cut[MIDDLE]["slot"] == slot).sum()) for slot in range(len(pb.SLOTS) - 1)},
                "triangles of the neck's place": int(neck.sum()), "rim points that are the body's": len(lies["same"]), "rim points on a body's edge": len(lies["on"]),
                "farthest a rim point lay from the body's rim as Epic made them, cm": lies["farthest cm"],
                "open before it was closed, cm": {which: cut[which]["open before it was closed, cm"] for which in cut},
                "morph targets reach, cm": {which: round(float(np.linalg.norm(cut[which]["points"] - cut[MIDDLE]["points"], axis=1).max()), 2) for which in ENDS},
                # ONE SKULL: all that lies higher than the brow stays where it is. What the head's joint alone carries holds the
                # face too, whose cheeks and jaw are fuller or hollower by design (`player_slider_ends.SOFT`): told, not limited.
                "the skull moves against its joint, cm": skull_moves(cut, order),
                "read back": pb.read_back(out / face / f"{face}_L{number}.fbx", common),
                "open at the nine places (weight, muscle), cm": open_at, "most open, cm": max(open_at.values(), default=-1.0)})
        said["faces"][face] = here
    said["seconds"] = round(time.monotonic() - began, 1)
    bpy.data.objects.remove(holder)
    return said


def outside_the_limits(record: dict) -> list:
    """Every number of the record that is not what the game needs, in words."""
    bad = []
    for sex, here in record["sexes"].items():
        bad += [f"{sex}: NOT EXACT, the mannequin's rest pose is not in bodies.json"] if not here["exact"] else []
        for number, level in enumerate(here["levels"]):
            back = level["read back"]
            if back["farthest cm"][1] > LIMITS["joint cm"] + here["collar bones shorter than the mannequin's, cm"] + here["finger joints off the mannequin's, cm"] or back["missing"]:
                bad.append(f"{sex} L{number}: a joint {back['farthest cm']} cm off, missing {back['missing']}")
            if level["morph targets in the file"] != sorted(ENDS) or not 0 <= level["morph targets off what was written, cm"] <= LIMITS["morph read back cm"]:
                bad.append(f"{sex} L{number}: morph targets {level['morph targets in the file']}, {level['morph targets off what was written, cm']} cm off what was written")
            bad += [f"{sex} L{number} {which}: {shape['turned over']} triangles turned over at {shape['turned over at']}" for which, shape in level["shapes"].items() if shape["turned over"]]
        for face, head in here["faces"].items():
            if "missing" in head:
                bad.append(f"{face}: {head['missing']} is not there")
            bad += [f"{face} L{number}: the neck is open by {level['most open, cm']} cm" for number, level in enumerate(head["levels"])
                    if not 0 <= level["most open, cm"] <= LIMITS["seam cm"]]
            bad += [f"{face} L{number}: the skull moves {level['the skull moves against its joint, cm']} cm against its joint" for number, level in enumerate(head["levels"])
                    if not 0 <= level["the skull moves against its joint, cm"]["the crown"] <= LIMITS["crown against the head's joint cm"]]
        shape = here.get("the shape against the drawing, cm")
        if shape is None:
            bad.append(f"{sex}: the shape was not measured against the drawing, because the sex's first face was not made")
        else:
            for which, found in shape.items():
                for name, (was, now, apart) in found.items():
                    limit = next(value for words, value in LIMITS_OF_SHAPE.items() if name.startswith(words))
                    bad += [f"{sex} {which}: {name} is {now} cm on the skeleton and {was} in the drawing, more than {limit} apart"] if abs(apart) > limit else []
            bad += [f"{sex} {which}: stands {tall} cm tall, not {TALL_CM} within {TALL_WITHIN}" for which, tall in here["tall, cm"].items() if abs(tall - TALL_CM) > TALL_WITHIN]
            bad += [f"{sex} {which}: the soles lie {soles} cm from the floor" for which, soles in here["the soles from the floor, cm"].items() if abs(soles) > SOLES_WITHIN]
        off = here["a level's points off the finest skin, cm"]
        far = max([*off["body"].values(), *(value for head in off["heads"].values() for value in head.values())], default=0.0)
        bad += [f"{sex}: a level's point stood {far} cm off the finest skin as Epic made it, more than {LIMITS['a level off the finest skin cm']}"] if far > LIMITS["a level off the finest skin cm"] else []
    return bad


#: THE FOLDER THE FILES GO INTO, beside the one that holds the bodies made before their skin had places (`game`), which stays.
FILES = "game_places"


def main(arguments: list) -> int:
    import blender_kit as kit

    folder = pathlib.Path(arguments[0]).resolve()
    only = next((word.split("=", 1)[1].split(",") for word in arguments if word.startswith("--only=")), list(SEXES))
    faces = next((word.split("=", 1)[1].split(",") for word in arguments if word.startswith("--faces=")), None)
    if any((place / ".git").exists() for place in (folder, *folder.parents)):
        pb.say(f"REFUSED: {folder} lies inside a git repository, and MetaHuman files never go into one.")
        return 2
    numbers = json.loads((folder / "bodies.json").read_text(encoding="utf-8"))
    out = folder / FILES
    kit.fresh_scene()
    record = {"sexes": {}, "limits": LIMITS}
    for sex in only:
        record["sexes"][sex] = one_sex(folder, out, sex, tuple(face for face in FACES[sex] if faces is None or face in faces), numbers)
        (out / "slider_bodies.json").write_text(json.dumps(record, indent=1), encoding="utf-8")
        here = record["sexes"][sex]
        collar, fingers = here["collar bones shorter than the mannequin's, cm"], here["finger joints off the mannequin's, cm"]
        pb.say(f"{sex}: {here['seconds']} s; collar bones {collar} cm shorter; fingers off by at most {fingers} cm")
        for number, level in enumerate(here["levels"]):
            pb.say(f"{sex} L{number}: {level['points']} points, morph targets reach {level['morph targets reach, cm']}, read back {level['read back']['farthest cm']}")
        for face, head in here["faces"].items():
            pb.say(f"{face}: " + (head.get("missing") or "; ".join(f"L{number} {level['points']} points, most open {level['most open, cm']} cm" for number, level in enumerate(head["levels"]))))
    record["outside the limits"] = outside_the_limits(record)
    (out / "slider_bodies.json").write_text(json.dumps(record, indent=1), encoding="utf-8")
    pb.say("OUTSIDE THE LIMITS:", record["outside the limits"] or "nothing")
    pb.say("SLIDER BODIES: DONE")
    return 0


if __name__ == "__main__" and bpy is not None:
    main(sys.argv[sys.argv.index("--") + 1:])
