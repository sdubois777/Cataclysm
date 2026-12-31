"""The first set on the player's six bodies: their places, the fit, and the sheet that shows all six.

    blender --background --factory-startup --python tools/models/player_set_bodies.py -- places <bodies> <work> [<small>]
    blender --background --factory-startup --python tools/models/player_set_bodies.py -- fit <work> [<build> ...]
    python tools/models/player_set_bodies.py reliefs <work>                (the reliefs are the same net on all six, or it says where not)
    python tools/models/player_set_bodies.py sheet <work> <out.jpg>
    python tools/models/player_set_bodies.py helm <work> <out.jpg> <build> ...   (helm and collar in plain grey: the named bodies whole and near, all six
                                                                                 from the side, the table; the pictures: player_armour_sheet.py -- <work>/<Build>)

`places` reads each body's FBX file (`<bodies>/<Build>/<Build>_L0.fbx`, as `player_bodies.py` on feat/player-body writes
them) and writes `<work>/<Build>/places.json`: the body's places, the places of the body the set was first made on
(`master`), and the helm's box. One helm serves all six: it sits at one place on the head's joint and is as large as
the largest of the six heads needs, with room for hair tied back. `<small>` gets one small file a body, numbers only:
its places and joints and the five fitting lines (neck, shoulder seat, waist, forearm, shin). The bodies are Epic's
MetaHuman files: neither they nor a picture of them nor a cloud of points measured from them goes into git, so the
work folder lies outside the repository. THE SMALL FILES LIE OUTSIDE IT TOO since 2026-12-31 (`C:/pc1_shots/work/six`, where
`tools/tests/test_gear_fit.py` looks for them): an outline of 24 radii and a joint's place are geometry of theirs as well,
and `places` refuses a `<small>` inside the repository. The small files hold no net.

`fit` puts the set on each body (`player_armour.whole`, whose plates are the master's own, forged larger or smaller
and never bent), measures it with `gear_fit`, and lets the smith work on a plate the skin comes through: he moves it
off the skin by as much as stood through and makes it a little larger, until nothing does. It writes what he did into the body's places (`forge`) and what it measured to `fit.json`.
"""
from __future__ import annotations

import json
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import gear_fit  # noqa: E402
import player_armour  # noqa: E402
import player_armour_low  # noqa: E402
import player_body  # noqa: E402

BUILDS = ("ManLean", "ManAthletic", "ManHeavy", "WomanLean", "WomanAthletic", "WomanHeavy")
MASTER = pathlib.Path(__file__).resolve().parents[1] / "tests" / "player_places_male.json"
HAIR = (0.8, 0.3)         # room in the helm for hair tied back: behind the head and over it, cm
NOT_SKIN = ("Eye", "Teeth", "Lashes")
MOST = 1.06               # and never larger than this: beyond it the piece is another person's
GROWS, STEP, PUSH = 22, 1.004, 0.5    # the smith works on a plate at most this often: each time a little larger, and off the skin by what stood through (this much at most, cm)
HAND_MASTER = "ManAthletic"      # the hand's plates were first made on this body's hand
THROAT = 4.6              # the lowest neck lame ends this far over the lowest of the six breastplates' necks, cm: 5 cm of mail at most on any body
SMALL = ("bones", "lines")


def skin_of(path):
    """A body's file as (corners, its skin's faces, joints): the eyes, teeth and lashes are no skin."""
    corners, faces, kinds, joints = player_body.read_file(path)
    return corners, [face for face, kind in zip(faces, kinds, strict=True) if not any(word in kind for word in NOT_SKIN)], joints


#: THE SLIDERS' BODIES (2026-12-31): five of each sex, the middle and the four ends of the weight's and the muscle's slider, all
#: on the same joints with the same points; the game mixes them point by point. A body's file holds no head: the heads are
#: three faces a sex, each with the four ends as morph targets.
SEXES, ENDS, FACES = ("Man", "Woman"), ("Middle", "Weight_Low", "Weight_High", "Muscle_Low", "Muscle_High"), "ABC"
SLIDERS = tuple(f"{sex}_{end}" for sex in SEXES for end in ENDS)


def slider_body(bodies: pathlib.Path, build: str):
    """One of the sliders' bodies WITH ALL THREE HEADS of its sex on it, as `player_body.read_file` answers a body: what is
    measured on it is the widest of the three, so one helm and one collar a sex go over every face."""
    sex, end = build.split("_", 1)
    corners, faces, kinds, joints = player_body.read_file(bodies / build / f"{build}_L0.fbx")
    corners, count = [corners], len(corners)
    for face in FACES:
        more, their, names, _ = player_body.read_file(bodies / f"{sex}{face}" / f"{sex}{face}_L0.fbx", "" if end == "Middle" else end)
        faces += [[i + count for i in one] for one in their]
        kinds += names
        corners.append(more)
        count += len(more)
    return np.vstack(corners), faces, kinds, joints


def skin_of_build(m):
    """The skin of the body whose places are `m`: (corners, faces, joints)."""
    if "sliders" not in m:
        return skin_of(m["body"])
    corners, faces, kinds, joints = slider_body(pathlib.Path(m["sliders"]), m["build"])
    return corners, [face for face, kind in zip(faces, kinds, strict=True) if not any(word in kind for word in NOT_SKIN)], joints


def smooth(line):
    line = np.asarray(line, dtype=float)
    known = np.isfinite(line)
    line = np.interp(np.arange(len(line)), np.where(known)[0], line[known])
    return np.convolve(np.pad(line, 2, mode="edge"), np.ones(5) / 5.0, mode="valid")


def head_shape(corners, faces, kinds, m) -> dict:
    """The head a helm has to follow, read off the body: at heights half a centimetre apart from over the shoulders to
    the crown (`head_zs`) its half width without the ears (`head_half`: the widest place in front of the head's middle)
    with them (`head_ears`), and where its front and its back lie on the middle line (`head_front`, `head_back`); the eyes' height (`head_eye`)
    and the chin's (`head_chin`: the lowest place where the face stands well before the throat)."""
    skin = np.array(sorted({i for face in faces for i in face}))
    head = corners[skin]
    head = head[(head[:, 2] > m["shoulder_top"] + 0.5) & (np.abs(head[:, 0]) < 13.0)]
    zs = np.arange(float(m["shoulder_top"]) + 1.0, float(head[:, 2].max()) + 1e-6, 0.5)
    zs[-1] = float(head[:, 2].max())
    bands = [head[np.abs(head[:, 2] - z) < 0.6] for z in zs]
    line = [band[np.abs(band[:, 0]) < 1.5] for band in bands]
    front = smooth([one[:, 1].min() if len(one) else np.nan for one in line])
    nape = [band[np.abs(band[:, 0]) < 4.5] for band in bands]             # beside the nape's groove the neck stands further back
    back = smooth([one[:, 1].max() if len(one) else np.nan for one in nape])
    middle = 0.5 * (front.min() + back.max())
    half = smooth([np.abs(band[band[:, 1] < middle][:, 0]).max() if (band[:, 1] < middle).any() else np.nan for band in bands])
    ears = smooth([np.abs(band[:, 0]).max() if len(band) else np.nan for band in bands])
    throat = float(np.median(front[(zs > m["shoulder_top"] + 3.0) & (zs < m["shoulder_top"] + 5.5)]))
    chin = float(zs[np.argmax((front < throat - 3.5) & (zs > m["shoulder_top"] + 3.0))]) + 0.5
    eyes = np.array([corners[i] for face, kind in zip(faces, kinds, strict=True) if "eye" in kind.lower() for i in face])
    return {"head_zs": zs, "head_half": half, "head_front": front, "head_back": back, "head_ears": ears, "head_eye": float(eyes[:, 2].mean()), "head_chin": chin}


COLLAR_CLEAR = 0.9                       # the collar's upper rim stands this far off all skin, cm
COLLAR_HEIGHTS = (-3.0, -0.25, 1.5)      # the collar's upper rim is read off the neck at these heights from the chin: in front, between, beside and behind


def neck_shape(body, joints, m) -> dict:
    """What the chest piece's standing collar closes round: the neck's reach from its own line (between the joints
    neck_01 and head) at three heights (`collar_heights`, the points on that line `collar_axis`), level, in 48 directions
    round (the first to the front, then to the body's left), and from there outwards to where a rim stands `COLLAR_CLEAR`
    off all the skin round it: `collar_reach` [heights, directions]."""
    low, high = joints["neck_01"], joints["head"]
    heights = float(m["head_chin"]) + np.array(COLLAR_HEIGHTS)
    axis = np.array([(0.0, float(np.interp(z, [low[2], high[2]], [low[1], high[1]])), z) for z in heights])
    turns = 2 * np.pi * np.arange(48) / 48
    ways = np.array([(np.sin(a), -np.cos(a), 0.0) for a in turns])
    reach = np.array([body.first(np.tile(at, (len(turns), 1)), ways, 20.0) for at in axis])
    for at, row in zip(axis, reach, strict=True):
        known = np.isfinite(row)                    # a line that found nothing takes its neighbours' reach
        row[:] = np.interp(np.arange(len(turns)), np.where(known)[0], row[known], period=len(turns))
        for _ in range(24):                         # and from there outwards, to where a rim stands clear of all skin round it
            tight = body.near(at + ways * row[:, None]) < COLLAR_CLEAR
            if not tight.any():
                break
            row[tight] += 0.15
    return {"collar_axis": axis, "collar_heights": heights, "collar_reach": reach}


LINEN = pathlib.Path("C:/pc1_shots/work/linen")      # the linen clothes' work folder (`player_clothes.py`): the light nets on each body
HELM_MORE = 1.0      # room at cheeks and chin for the 23 faces not measured yet, cm (the coordinator, 2026-12-31)


def slider_places(bodies: pathlib.Path, work: pathlib.Path, builds) -> None:
    """The places of the sliders' bodies. Nothing here has a master: every plate is made to its own body's measure with the
    same points, so that between two ends the plain field of a plate grows and its rims, its thickness and its ornament
    keep their size (the coordinator's ruling of 2026-12-31). ONE helm a sex: its box is the heads' of all five bodies."""
    found = {}
    for build in builds or SLIDERS:
        corners, every, kinds, joints = slider_body(bodies, build)
        faces = [face for face, kind in zip(every, kinds, strict=True) if not any(word in kind for word in NOT_SKIN)]
        m = found[build] = player_body.landmarks(corners, faces, joints)
        m.update(head_shape(corners, every, kinds, m))
        m.update(neck_shape(gear_fit.Net(corners, faces), joints, m))
        m.update(sliders=str(bodies).replace("\\", "/"), build=build, woman=build.startswith("Woman"), helm_more=HELM_MORE, linen=str(LINEN).replace("\\", "/"))
        worn = np.load(LINEN / f"game_{build}.npz")                # the linen that stays on under gear: the leg plates lie on it
        m.update(player_armour_low.measure(corners, faces, joints, m, [(worn[piece], worn[f"{piece}_faces"].tolist()) for piece in ("trousers", "wraps")]))
        print("PLACES", build, {name: round(float(m["lines"][name]["girth"]), 1) for name in m["lines"]}, flush=True)
    first = player_armour.Bowl(player_body.places_of(json.loads(MASTER.read_text())))
    for sex in SEXES:
        own = [m for build, m in found.items() if build.startswith(sex)]
        if not own:
            continue
        low = np.min([m["head_low"] for m in own], axis=0)
        high = np.max([m["head_high"] for m in own], axis=0) + np.array((0.0, HAIR[0], HAIR[1]))
        ours = player_armour.Bowl({"head_low": low, "head_high": high})
        tall = min(ours.wide / first.wide, ours.deep / first.deep) / 1.02
        print("HELM", sex, "against the first:", round(ours.wide / first.wide, 3), "wide,", round(ours.deep / first.deep, 3), "deep,", round(tall, 3), "tall; box", np.round(low, 1), np.round(high, 1))
        for m in own:
            m.update(own_head_low=m["head_low"], own_head_high=m["head_high"], head_low=low, head_high=high, helm_tall=tall)
        throat = min(float(player_armour.breast_net(m)[player_armour.BREAST[0] // 2, -1, 2]) for m in own) + THROAT
        nape = min(float(player_armour.back_net(m)[player_armour.BACK[0] // 2, -1, 2]) for m in own) + THROAT
        for m in own:
            m["throat"], m["nape"] = throat, nape
    for build, m in found.items():
        (work / build).mkdir(parents=True, exist_ok=True)
        (work / build / "places.json").write_text(json.dumps(player_body.plain(m)))


def places(bodies: pathlib.Path, work: pathlib.Path, small: pathlib.Path | None) -> None:
    found = {}
    for build in BUILDS:
        path = bodies / build / f"{build}_L0.fbx"
        corners, every, kinds, joints = player_body.read_file(path)
        faces = [face for face, kind in zip(every, kinds, strict=True) if not any(word in kind for word in NOT_SKIN)]
        found[build] = player_body.landmarks(corners, faces, joints)
        found[build].update(head_shape(corners, every, kinds, found[build]))
        found[build].update(neck_shape(gear_fit.Net(corners, faces), joints, found[build]))
        found[build].update(body=str(path).replace("\\", "/"), woman=build.startswith("Woman"))
        print("PLACES", build, {name: round(float(found[build]["lines"][name]["girth"]), 1) for name in found[build]["lines"]}, flush=True)
    low = np.min([m["head_low"] for m in found.values()], axis=0)
    high = np.max([m["head_high"] for m in found.values()], axis=0) + np.array((0.0, HAIR[0], HAIR[1]))
    master = player_body.places_of(json.loads(MASTER.read_text()))
    hand = {name: found[HAND_MASTER][name] for name in ("hand_axis", "hand_stations", "hand_reach", "hand_room", "finger_axis", "finger_back", "finger_reach", "finger_room", "finger_centre",
                                                     "thumb_axis", "thumb_back", "thumb_reach", "thumb_room", "thumb_centre")}
    first, ours = player_armour.Bowl(master), player_armour.Bowl({"head_low": low, "head_high": high})
    tall = min(ours.wide / first.wide, ours.deep / first.deep) / 1.02       # the helm grows in height nearly as it does in width
    print("HELM against the first:", round(ours.wide / first.wide, 3), "wide,", round(ours.deep / first.deep, 3), "deep,", round(tall, 3), "tall")
    for m in found.values():
        m.update(own_head_low=m["head_low"], own_head_high=m["head_high"], head_low=low, head_high=high, helm_tall=tall, master=master, hand_master=hand)
    throat = min(float(player_armour.breast_net(m)[player_armour.BREAST[0] // 2, -1, 2]) for m in found.values()) + THROAT
    nape = min(float(player_armour.back_net(m)[player_armour.BACK[0] // 2, -1, 2]) for m in found.values()) + THROAT
    for build, m in found.items():
        m["throat"], m["nape"] = throat, nape
        if small is not None:
            if pathlib.Path(__file__).resolve().parents[2] in small.resolve().parents:
                raise SystemExit(f"{small} lies inside the repository: outlines and joints of the bodies are kept outside it")
            kept = {name: value for name, value in m.items() if name in SMALL or (name not in ("body", "master", "hand_master") and np.size(value) <= 3)}
            (small / f"player_body_{build}.json").write_text(json.dumps(player_body.plain(kept), indent=1) + "\n")
        (work / build).mkdir(parents=True, exist_ok=True)
        (work / build / "places.json").write_text(json.dumps(player_body.plain(m)))
    print("HELM for all six: the heads' box", np.round(low, 1), np.round(high, 1))


def reliefs(work: pathlib.Path) -> dict:
    """The reliefs that are real geometry (the beast on breast, shoulder and hand; the pictures' `.npz` files), compared
    over the six bodies: {picture: (points, faces)} when every body has the same points and the same faces in the same
    order. Raises where one differs."""
    found = {}
    for build in BUILDS:
        for path in sorted((work / build).glob("*.npz")):
            kept = np.load(path)
            if "faces" not in kept.files:
                continue
            first = found.setdefault(path.stem, (build, len(kept["crest"]), kept["faces"]))
            if len(kept["crest"]) != first[1] or kept["faces"].shape != first[2].shape or (kept["faces"] != first[2]).any():
                raise ValueError(f"the relief {path.stem} is another net on {build} than on {first[0]}: {len(kept['crest'])} points, "
                                 f"{len(kept['faces'])} faces against {first[1]} and {len(first[2])}")
    return {name: (points, len(faces)) for name, (_, points, faces) in found.items()}


def read_places(folder: pathlib.Path) -> dict:
    return player_body.places_of(json.loads((folder / "places.json").read_text()))


TO_MEASURE = ("helm", "collar")      # these follow each build's own head and neck: they are made to its measure, not one plate moved


def measured(m, body, normals, masters) -> dict:
    """The set on one body, measured: what `fit.json` keeps. `masters` are the pieces each piece is compared with."""
    made = player_armour.whole(m)
    out, deep, which = gear_fit.through(body, normals, made.pieces)
    by_piece, soft, push = {}, 0, {}
    for n in set(which[out].tolist()):
        piece, here = made.pieces[n], out & (which == n)
        if piece["kind"] != "plate":
            soft += int(here.sum())
            continue
        by_piece[piece["name"]] = int(here.sum())
        side = np.array((-1.0, 1.0, 1.0)) if "right" in piece["name"] else np.ones(3)      # a right piece is the left one's mirror picture
        way = (normals[here] * side).mean(axis=0)
        name = piece["name"].replace("right", "left")
        if player_armour.can_grow(name) and np.linalg.norm(way) > 0.2:      # off the skin: the way the skin looks where it stands through
            step = way / np.linalg.norm(way) * min(PUSH, float(deep[here].max()) + 0.06)
            push[name] = step if name not in push or np.linalg.norm(step) > np.linalg.norm(push[name]) else push[name]
    rims, near = gear_fit.rim_gaps(body, made.pieces)
    too_near = {}
    for n, (count, move) in near.items():           # a rim that cuts into the body is moved clear of it as well
        name = made.pieces[n]["name"].replace("right", "left")
        too_near[name] = too_near.get(name, 0) + count
        if player_armour.can_grow(name):
            push[name] = push.get(name, np.zeros(3)) + move * (np.array((-1.0, 1.0, 1.0)) if "right" in made.pieces[n]["name"] else 1.0)
    worst, bent, most, bent_most, to_measure = 0.0, 0.0, "", "", 0.0
    for piece, first in zip(made.pieces, masters, strict=True):
        same = [sorted(face) for face in piece["faces"]] == [sorted(face) for face in first["faces"]]       # a face may be wound the other way
        assert len(piece["corners"]) == len(first["corners"]) and same, f"{piece['name']} is another net on this body"
        if piece["kind"] == "plate" and piece["name"].startswith(TO_MEASURE):
            to_measure = max(to_measure, gear_fit.stretch(first["corners"], piece["corners"])[0])
        elif piece["kind"] == "plate":
            spread, left = gear_fit.stretch(first["corners"], piece["corners"])
            if spread > worst:
                worst, most = spread, piece["name"]
            if left > bent:
                bent, bent_most = left, piece["name"]
    lame = next((piece["corners"] for piece in made.pieces if piece["name"] == "neck lame 3"), None)
    off = {word: [piece["corners"] for piece in made.pieces if piece["kind"] == "plate" and piece["name"].startswith(word)] for word in ("collar", "helm tail")}
    breast = next(piece for piece in made.pieces if piece["name"] == "breastplate")["corners"].reshape(*player_armour.BREAST, 3)
    return {"through": sum(by_piece.values()), "through, by piece": by_piece, "rim too near, by piece": too_near,
            "push": {name: np.asarray(step).tolist() for name, step in push.items()}, "under mail": soft, "deepest": round(float(deep.max()), 2),
            "rims": {name: (round(a, 2), round(b, 2)) for name, (a, b) in rims.items()},
            "stretch": round(worst, 4), "stretched most": most, "bend": round(bent, 3), "bent most": bent_most,
            "mail at the throat": 0.0 if lame is None else round(float(lame[np.abs(lame[:, 0]) < 3.0][:, 2].min() - breast[24, -1, 2]), 2),
            "collar off the body": round(float(max(body.near(one).max() for one in off["collar"])), 2) if off["collar"] else 0.0,
            "tail off the body": round(float(max(body.near(one).max() for one in off["helm tail"])), 2) if off["helm tail"] else 0.0,
            "made to measure, against the first": round(to_measure, 4),
            "triangles": made.triangles(), "pieces": len(made.pieces)}


def smith(build: str, m, body, normals, masters, quiet: bool = False):
    """The smith's work for one body: each plate the skin stands through is moved off it and made a little larger, until
    none does or `GROWS` turns are done. Answers (the work: {plate: (how much larger, moved by x, y, z)}, what was measured)."""
    forge, best = {}, {}
    for turn in range(GROWS + 1):
        said = measured(dict(m, forge=forge), body, normals, masters)
        if not quiet:
            print("FIT", build, turn, {name: value for name, value in said.items() if name not in ("rims", "push")}, flush=True)
        now = {name: count for name, count in said["rim too near, by piece"].items() if player_armour.can_grow(name)}
        for name, count in said["through, by piece"].items():
            if player_armour.can_grow(name):
                now[name.replace("right", "left")] = now.get(name.replace("right", "left"), 0) + count
        for name in set(now) | set(forge):          # each plate keeps the work under which the least skin stood through it
            if now.get(name, 0) < best.get(name, (1e9,))[0]:
                best[name] = (now.get(name, 0), forge.get(name, (1.0, 0.0, 0.0, 0.0)))
        tight = [name for name in now if name in said["push"]]
        if not tight or turn == GROWS:
            break
        for name in tight:
            grow, *moved = forge.get(name, (1.0, 0.0, 0.0, 0.0))
            still = np.linalg.norm(said["push"][name]) < 0.15            # a ring pushed from all sides goes nowhere: it is made larger instead
            forge[name] = (round(min(MOST, grow * (STEP ** 4 if still else STEP)), 4), *np.round(np.array(moved) + said["push"][name], 3).tolist())
    forge = {name: work for name, (_, work) in best.items() if tuple(work) != (1.0, 0.0, 0.0, 0.0)}
    said = measured(dict(m, forge=forge), body, normals, masters)
    print("FIT", build, "kept", {name: value for name, value in said.items() if name not in ("rims", "push")}, flush=True)
    said["forge"] = {name: list(work) for name, work in forge.items()}
    said.pop("push")
    if not quiet:
        print("RIMS", build, said["rims"], flush=True)
    return forge, said


def fit(work: pathlib.Path, builds) -> None:
    first = player_body.places_of(json.loads(MASTER.read_text()))
    by_sex = {woman: player_armour.whole(dict(first, woman=woman)).pieces for woman in (False, True)}      # a woman's breastplate has its own master
    hand = read_places(work / HAND_MASTER)
    hand.pop("forge", None)
    hands = set(player_armour.HAND_FORGED)                # the hand's plates are compared with the first measured hand's
    hand = player_armour.whole(hand).pieces
    for build in builds or BUILDS:
        m = read_places(work / build)
        names = [piece["name"] for piece in by_sex[bool(m["woman"])]]
        firsts = {piece["name"]: piece for piece in by_sex[bool(m["woman"])] if names.count(piece["name"]) == 1}
        # the hand's plates, and the helm and collar that follow a measured head and neck, are compared with the first measured body's
        masters = [there if there["name"].replace("right", "left") in hands or there["name"].startswith(("helm", "collar")) else firsts.get(there["name"], there)
                   for there in hand]
        m.pop("forge", None)
        corners, faces, _ = skin_of(m["body"])
        forge, said = smith(build, m, gear_fit.Net(corners, faces), gear_fit.corner_normals(corners, faces), masters)
        whole = json.loads((work / build / "places.json").read_text())
        whole["forge"] = forge
        (work / build / "places.json").write_text(json.dumps(whole))
        (work / build / "fit.json").write_text(json.dumps(said, indent=1))


def cut(pieces, z):
    """Where the pieces' edges cross a height: the points there."""
    first, second = [], []
    for piece in pieces:
        corners = np.asarray(piece["corners"]).reshape(-1, 3)
        for face in piece["faces"]:
            first += [corners[i] for i in face]
            second += [corners[i] for i in face[1:] + face[:1]]
    first, second = np.array(first), np.array(second)
    cross = (first[:, 2] - z) * (second[:, 2] - z) < 0
    share = (z - first[cross, 2]) / (second[cross, 2] - first[cross, 2])
    return first[cross] + (second[cross] - first[cross]) * share[:, None]


def helm_measures(work: pathlib.Path, build: str) -> dict:
    """A fitted helm against its head, in numbers (cm): their widths at five heights, where the sight lies against the
    eyes, how far the ridge, the nape and the collar stand from the body. The head's width at the temples is with its
    ears, elsewhere without; under the helm's lower edge it is the neck's narrowest place."""
    m, said = read_places(work / build), json.loads((work / build / "fit.json").read_text())
    m["forge"] = {name: tuple(work) for name, work in said.get("forge", {}).items()}
    bowl, made = player_armour.Bowl(m), player_armour.whole(m)
    shell = [piece for piece in made.pieces if piece["name"] in ("helm", "helm visor")]
    zs, half, ears, back = (np.asarray(m[name], dtype=float) for name in ("head_zs", "head_half", "head_ears", "head_back"))
    eye, chin, crown = float(m["head_eye"]), float(m["head_chin"]), float(zs[-1])
    neck = (zs > m["shoulder_top"] + 3.0) & (zs < chin - 0.5)
    widths = {}
    for name, z, head in (("crown", crown - 4.0, half), ("temples", eye + 2.0, ears), ("cheekbones", eye - 3.5, half), ("chin", chin + 0.5, half),
                          ("neck", bowl.low[1] + 0.2, None)):
        of_head = float(ears[neck].min()) if head is None else float(np.interp(z, zs, head))
        widths[name] = (round(2.0 * float(np.abs(cut(shell, z)[:, 0]).max()), 1), round(2.0 * of_head, 1))
    net = shell[0]["corners"].reshape(player_armour.TURNS, -1, 3)
    visor = player_armour.fitted_visor(bowl)
    named = {piece["name"]: np.asarray(piece["corners"]) for piece in made.pieces}
    comb = named["helm comb"].reshape(8, -1, 3)
    tall = np.linalg.norm(comb[3] - 0.5 * (comb[0] + comb[7]), axis=1) - 0.3           # its top over its foot, which lies 0.3 in the bowl
    seam = named["helm back plate 2"].reshape(-1, 3, 3)[:, 2, 2]
    return {"widths": widths, "sight": (round(float(net[0, 8, 2]), 1), round(float(net[0, 7, 2]), 1)), "eyes": round(eye, 1),
            "skull over the head": round(float(net[0, 0, 2]) - crown, 1), "ridge before the nose": round(float(bowl.nose[1] - visor[12, :, 1].min()), 1),
            "wall behind the nape": round(float(bowl.level(np.pi, bowl.low[2])[1] - np.interp(bowl.low[2], zs, back)), 1),
            "tail over the shoulders": round(float(bowl.tail - m["shoulder_top"]), 1),
            "collar under the chin": round(chin - float(np.asarray(m["collar_heights"])[0]), 1), "collar rim off the neck": said["rims"]["collar"],
            "collar off the body": said["collar off the body"], "tail off the body": said["tail off the body"], "through": said["through"],
            "comb": (round(float(tall[1]), 1), round(float(tall[8]), 1), round(float(tall[-1]), 1)),
            "comb wide": (round(float(comb[7, 8, 0] - comb[0, 8, 0]), 1), round(float(comb[4, 8, 0] - comb[3, 8, 0]), 1)),
            "comb over the horns": (round(float(comb[..., 2].max() - bowl.at(*np.radians(bowl.horn_at))[2]), 1), round(float(comb[..., 2].max() - named["helm horn left"][:, 2].max()), 1)),
            "back plates": sum(name.startswith("helm back plate") and "rolled" not in name for name in named),
            "seam under the eyes": round(eye - float(seam[len(seam) // 2]), 1),
            "triangles": {word: sum(sum(len(face) - 2 for face in piece["faces"]) for piece in made.pieces if piece["name"].startswith(word)) for word in ("helm", "collar")},
            "set": made.triangles()}


def main() -> None:
    words = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    if words[0] == "sliders":
        slider_places(pathlib.Path(words[1]), pathlib.Path(words[2]), words[3:])
    elif words[0] == "places":
        places(pathlib.Path(words[1]), pathlib.Path(words[2]), pathlib.Path(words[3]) if len(words) > 3 else None)
    elif words[0] == "fit":
        fit(pathlib.Path(words[1]), words[2:])
    elif words[0] == "reliefs":
        print(reliefs(pathlib.Path(words[1])))
    elif words[0] == "sheet":
        import player_set_bodies_sheet

        player_set_bodies_sheet.join(pathlib.Path(words[1]), pathlib.Path(words[2]))
    elif words[0] == "helm":
        import player_set_bodies_sheet

        measures = {build: helm_measures(pathlib.Path(words[1]), build) for build in BUILDS}
        print(json.dumps(measures))
        player_set_bodies_sheet.helm(pathlib.Path(words[1]), pathlib.Path(words[2]), measures, words[3:])


if __name__ == "__main__":
    main()
