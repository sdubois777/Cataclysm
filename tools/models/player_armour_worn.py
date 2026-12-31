"""The outfit on all ten of the sliders' bodies, on their mixes, and in poses: what stands through what, in numbers.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_armour_worn.py --
    B fit <work> [Man Woman]                 the smith's work for each of the five bodies of a sex, then the mixes
    B poses <work> [Man Woman]               the middle body in every pose, with breast and back on each of three spine bones
    P = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_armour_worn.py --
    P pictures <work> <Sex>_<which> <pose> [<pose> ...]      the posed figure in plain grey, front and half side

THE BODIES are the linen's small files (`player_clothes_body.Body`: skin with the first head, weights, joints), the
places are `player_set_bodies.py sliders`'. Both lie in work folders outside git.

HOW A PIECE MOVES: a plate is stiff on its one bone; cloth and mail take the weights of the skin next to them (four bones
at most); corners a piece names as `held` take that bone. THE SHOULDER HAS NO HELPER BONE on these bodies: the cup and its
first lame ride on the collar bone, the other lames on the upper arm (the coordinator's ruling of 2026-12-31).

A MIX is what the game shows between the ends: the middle plus a share of each end's difference, point by point, for the
body and for every piece alike.
"""

from __future__ import annotations

import json
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import gear_fit  # noqa: E402
import player_armour as pa  # noqa: E402
import player_armour_low as low  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_clothes_worn as worn  # noqa: E402
import player_set_bodies as bodies  # noqa: E402

ENDS = ("Weight_Low", "Weight_High", "Muscle_Low", "Muscle_High")
MIXES = tuple({a: share, b: share} for share in (1.0, 0.5) for a in ENDS[:2] for b in ENDS[2:])
SPINES = ("spine_04", "spine_03")      # spine_05 is not tried apart: no pose here turns it, so it gives spine_04's numbers to the last digit
HELPER = ("arms up", "swing 1", "swing 2", "run 1", "both hands")      # the poses in which the shoulder's helper bone is tried as well
DEEP = 2.0           # how far under a skin a plate is looked for, cm: further in, a thin limb's far side answers
X, Y, Z = worn.X, worn.Y, worn.Z
STAND = worn.both("upperarm", Y, 20) + worn.both("lowerarm", X, 6)
POSES = dict(worn.POSES)
POSES.update({
    "arms up": worn.both("clavicle", Y, -16) + worn.both("upperarm", Y, -112) + worn.both("lowerarm", X, -12),
    "lunge": [("spine_01", X, 12), ("thigh_l", X, -88), ("calf_l", X, 96), ("thigh_r", X, 42), ("calf_r", X, 58), ("foot_r", X, 32)] + STAND,
    "head turned": [("neck_01", Z, 12), ("head", Z, 23), ("head", X, 20)] + STAND,
})
CLOTH = ("cloth", "mail")
UNDER = ("sabaton", "cuisse", "knee", "breastplate", "backplate")      # plates over skin that is not drawn while they are worn (see the slots' rows)
THROUGH = 0.5        # a corner that stands less than this far through a cover is not counted in a pose, cm


def bone_of(name: str, chest: str, helper: bool = False) -> str:
    """The bone a piece rides on: the chest's pieces on the spine bone tried, the shoulder's on the collar bone unless the
    helper bone is tried."""
    name = name if helper else name.replace("clavicle_out", "clavicle")
    return chest if name == pa.CHEST_BONE else name


def half_turn(q):
    """Half of a turn [3, 3]."""
    angle = float(np.arccos(np.clip((np.trace(q) - 1.0) / 2.0, -1.0, 1.0)))
    if angle < 1e-6:
        return np.eye(3)
    axis = np.array((q[2, 1] - q[1, 2], q[0, 2] - q[2, 0], q[1, 0] - q[0, 1])) / (2.0 * np.sin(angle))
    return worn.turned(tuple(axis), np.degrees(angle) / 2.0)


def with_helpers(bones, joints, frames):
    """The bones and their frames with the shoulders' helper bones added: `clavicle_out_l/_r` hangs on the collar bone at
    the shoulder's joint and takes half the upper arm's turn."""
    bones, more = list(bones), []
    for side in ("l", "r"):
        collar, arm = bones.index(f"clavicle_{side}"), bones.index(f"upperarm_{side}")
        half, joint = half_turn(frames[collar, :, :3].T @ frames[arm, :, :3]), joints[arm]
        more.append(np.hstack((frames[collar, :, :3] @ half, (frames[collar, :, :3] @ (joint - half @ joint) + frames[collar, :, 3])[:, None])))
    return bones + ["clavicle_out_l", "clavicle_out_r"], np.vstack((frames, more))


def weights_of(bones, pieces, chest: str = pa.CHEST_BONE, skin=None, helper: bool = False) -> list:
    """Each piece's weights [its corners, `bones`]. `skin` (corners, weights) is asked where a piece rides on the skin."""
    row = {bone: i for i, bone in enumerate(bones)}
    tree, out = None, []
    for piece in pieces:
        w = np.zeros((len(piece["corners"]), len(bones)))
        if piece["bone"] == pa.SKIN:
            if tree is None:
                from mathutils import kdtree

                tree = kdtree.KDTree(len(skin[0]))
                for i, point in enumerate(skin[0]):
                    tree.insert(point.tolist(), i)
                tree.balance()
            for i, point in enumerate(piece["corners"]):
                near = tree.find_n(point.tolist(), 4)
                share = np.array([1.0 / (far + 0.05) for _, _, far in near])
                w[i, :skin[1].shape[1]] = (share[:, None] * skin[1][[index for _, index, _ in near]]).sum(axis=0) / share.sum()
            w = worn.fewest(w)
        else:
            w[:, row[bone_of(piece["bone"], chest, helper)]] = 1.0
        for bone, held in (piece["held"] or {}).items():
            w[held] = 0.0
            w[held, row[bone_of(bone, chest, helper)]] = 1.0
        out.append(w)
    return out


def linen_of(sex: str, which: str, m, pieces) -> dict:
    """The linen that stays on under the outfit, as it is worn there: {name: (corners, faces, weights)}; the trousers pressed."""
    game, held = np.load(bodies.LINEN / f"game_{sex}_{which}.npz"), np.load(bodies.LINEN / f"held_{sex}.npz")
    out = {}
    for name in ("trousers", "wraps"):
        points = low.under_plates(m, game[name], pieces)[0] if name == "trousers" else game[name]
        out[name] = (points, game[f"{name}_faces"].tolist(), held[name][game[f"{name}_source"]])
    return out


def stands_through(corners, faces, pieces, least: float = 0.0, covers=gear_fit.COVERS):
    """How many corners of a skin or a cloth stand through the pieces that cover, how deep the deepest, and through which."""
    net = gear_fit.Net(corners, faces)
    normals = gear_fit.corner_normals(np.asarray(corners, dtype=float), [tuple(face) for face in faces])
    out, deep, which = gear_fit.through(net, normals, [piece for piece in pieces if piece["kind"] in covers], DEEP)
    names = [piece["name"] for piece in pieces if piece["kind"] in covers]
    out &= deep >= least
    by = {}
    for n in sorted(set(which[out].tolist())):
        by[names[n]] = (int((out & (which == n)).sum()), round(float(deep[out & (which == n)].max()), 2))
    return int(out.sum()), round(float(deep[out].max()) if out.any() else 0.0, 2), dict(sorted(by.items(), key=lambda one: -one[1][0])[:8])


def drawn(by: dict) -> tuple:
    """Of what stands through, by piece: (how many corners, how deep the deepest) where the skin is drawn while the outfit is worn."""
    seen = [one for name, one in by.items() if not name.startswith(UNDER)]
    return sum(count for count, _ in seen), max((deep for _, deep in seen), default=0.0)


def fit(work: pathlib.Path, sexes) -> None:
    """Step 3: every body of a sex gets the smith's work it needs; then the mixes are measured with it."""
    for sex in sexes or bodies.SEXES:
        ms = {end: bodies.read_places(work / f"{sex}_{end}") for end in bodies.ENDS}
        for m in ms.values():
            m.pop("forge", None)
        masters = pa.whole(ms["Middle"]).pieces
        skins, made, said = {}, {}, {}
        for end, m in ms.items():
            body = skins[end] = pb.Body(bodies.LINEN, sex, end)
            faces = body.faces.tolist()
            forge, told = bodies.smith(f"{sex}_{end}", m, gear_fit.Net(body.corners, faces), gear_fit.corner_normals(body.corners, faces), masters)
            whole = json.loads((work / f"{sex}_{end}" / "places.json").read_text())
            whole["forge"] = forge
            (work / f"{sex}_{end}" / "places.json").write_text(json.dumps(whole))
            (work / f"{sex}_{end}" / "fit.json").write_text(json.dumps(told, indent=1))
            made[end] = pa.whole(dict(m, forge=forge)).pieces
            assert [piece["name"] for piece in made[end]] == [piece["name"] for piece in masters]
            said[end] = {name: told[name] for name in ("through", "through, by piece", "deepest", "stretch", "stretched most", "forge", "triangles", "pieces")}
            count, deep, by = stands_through(body.corners, faces, made[end], covers=("plate",))
            said[end].update({"plates, by piece": by, "where the skin is drawn": drawn(by)})
            print("BODY", sex, end, said[end]["where the skin is drawn"], by, flush=True)
        for mix in MIXES:
            skin = skins["Middle"].corners + sum(share * (skins[end].corners - skins["Middle"].corners) for end, share in mix.items())
            pieces = [dict(piece, corners=piece["corners"] + sum(share * (made[end][n]["corners"] - piece["corners"]) for end, share in mix.items()))
                      for n, piece in enumerate(made["Middle"])]
            count, deep, by = stands_through(skin, skins["Middle"].faces.tolist(), pieces, covers=("plate",))
            name = " + ".join(f"{share:g} {end}" for end, share in mix.items())
            said[name] = {"through": count, "deepest": deep, "plates, by piece": by, "where the skin is drawn": drawn(by)}
            print("MIX", sex, name, said[name], flush=True)
        (work / f"fit_{sex}.json").write_text(json.dumps(said, indent=1))


def posed_figure(sex: str, which: str, work: pathlib.Path, pose: str, chest: str = pa.CHEST_BONE, helper: bool = False):
    """(the body posed, its faces, the outfit's pieces posed, the linen posed)."""
    m = bodies.read_places(work / f"{sex}_{which}")
    body, pieces = pb.Body(bodies.LINEN, sex, which), pa.whole(m).pieces
    frames = worn.frames_of(body, pose) if pose else None
    if frames is None:
        return body.corners, body.faces.tolist(), pieces, {name: one[:2] for name, one in linen_of(sex, which, m, pieces).items()}
    bones = body.bones
    if helper:
        bones, frames = with_helpers(bones, body.joints, frames)
    weights = weights_of(bones, pieces, chest, (body.corners, body.weights), helper)
    frames_of_body = frames[:len(body.bones)]
    linen = {name: (worn.posed(points, held, frames_of_body), faces) for name, (points, faces, held) in linen_of(sex, which, m, pieces).items()}
    pieces = [dict(piece, corners=worn.posed(piece["corners"], w, frames)) for piece, w in zip(pieces, weights, strict=True)]
    return worn.posed(body.corners, body.weights, frames_of_body), body.faces.tolist(), pieces, linen


def poses(work: pathlib.Path, sexes) -> None:
    """Step 4: the middle body of a sex in every pose: skin through plates, cloth through plates, with breast and back on
    each of the three spine bones."""
    worn.POSES.update(POSES)
    for sex in sexes or bodies.SEXES:
        said = {}
        for chest, helper in ((SPINES[0], False), (SPINES[1], False), (SPINES[0], True)):
            for pose in POSES:
                if chest != SPINES[0] and pose not in ("swing 1", "swing 2", "swing 3", "both hands"):
                    continue                       # the other spine bone is tried in the four poses that turn the trunk
                if helper and pose not in HELPER:
                    continue
                skin, faces, pieces, linen = posed_figure(sex, "Middle", work, pose, chest, helper)
                count, deep, by = stands_through(skin, faces, pieces, THROUGH, ("plate",))
                cloth = {}
                cloth["trousers"] = stands_through(*linen["trousers"], pieces, THROUGH, ("plate",))[:2]      # the wraps are not drawn under the boots
                for piece in pieces:
                    if piece["kind"] in CLOTH:                 # the skirt hangs OVER the thigh plates: those are not under it by mistake
                        others = [other for other in pieces if other is not piece and not (piece["name"] == "skirt" and other["name"].startswith(("cuisse", "knee")))]
                        found = stands_through(piece["corners"], piece["faces"], others, THROUGH, ("plate",))[:2]
                        if found[0]:
                            cloth[piece["name"]] = found
                chest = f"{chest} with the helper" if helper else chest
                said[f"{chest}, {pose}"] = {"skin through plates": count, "deepest": deep, "by piece": by, "where the skin is drawn": drawn(by), "cloth through plates": cloth}
                print("POSE", sex, chest, pose, said[f"{chest}, {pose}"], flush=True)
                chest = chest.split(" ")[0]
        (work / f"poses_{sex}.json").write_text(json.dumps(said, indent=1))


def pictures(work: pathlib.Path, name: str, wanted) -> None:
    """The posed figure in plain grey: front and half side, whole figures."""
    import blender_kit as kit
    import player_armour_sheet as sheet

    worn.POSES.update(POSES)
    sex, which = name.split("_", 1)
    for pose in wanted:
        pose = pose.replace("_", " ")
        kit.fresh_scene()
        kit.use_graphics_card(samples=32)
        materials = {kind: kit.plain(kind, (grey, grey, grey), rough, metal) for kind, (grey, rough, metal) in sheet.GREYS.items()}
        for kind in ("plate", "coat", "cloth", "hose"):
            materials[kind].use_backface_culling = False
        helper = pose.endswith(" helper")
        skin, faces, pieces, linen = posed_figure(sex, which, work, "" if pose == "rest" else pose.replace(" helper", ""), helper=helper)
        lowest = min(float(skin[:, 2].min()), *(float(piece["corners"][:, 2].min()) for piece in pieces))
        kit.new_mesh("skin", skin - (0, 0, lowest), faces).data.materials.append(materials["leather"])       # what is seen of it is the gloves
        for cloth, (points, their) in linen.items():
            kit.new_mesh(cloth, points - (0, 0, lowest), their, smooth=True).data.materials.append(materials["hose" if cloth == "trousers" else "coat"])
        for piece in pieces:
            thing = kit.new_mesh(piece["name"], piece["corners"] - (0, 0, lowest), piece["faces"], smooth=piece["kind"] in ("plate", "rim", "rivet", "gilt", "mail"))
            thing.data.materials.append(materials[piece["kind"]])
        floor = kit.new_mesh("floor", [(-3000, -3000, 0), (3000, -3000, 0), (3000, 3000, 0), (-3000, 3000, 0)], [(0, 1, 2, 3)], False)
        floor.data.materials.append(kit.plain("floor", (0.09, 0.09, 0.09), 0.9))
        kit.lamp((-260, -420, 420), (0, 0, 110), 240, 900)
        kit.lamp((380, 300, 300), (0, 0, 110), 260, 420)
        kit.lamp((120, -300, 60), (0, 0, 90), 200, 160)
        kit.background((0.5, 0.5, 0.5), 0.35)
        middle = np.array((float(skin[:, 0].mean()), float(skin[:, 1].mean()), 0.5 * float(skin[:, 2].max() - lowest) + 8.0))
        for view, off in (("front", (0, -760, 0)), ("half", (540, -540, 0)), ("back", (-300, 700, 0))):
            kit.camera(tuple(middle + np.array(off)), tuple(middle), 15.0)
            kit.picture(work / name / f"pose_{pose.replace(' ', '_')}_{view}.png", (700, 900))


if __name__ == "__main__":
    words = sys.argv[sys.argv.index("--") + 1:]
    if words[0] == "fit":
        fit(pathlib.Path(words[1]), words[2:])
    elif words[0] == "poses":
        poses(pathlib.Path(words[1]), words[2:])
    elif words[0] == "pictures":
        pictures(pathlib.Path(words[1]), words[2], words[3:])
