"""The five ends of each sex's two sliders, worked out point by point from the parts that `tools/metahuman_bodies.py --shapes S` wrote.

    python tools/models/player_slider_ends.py <folder>/shapes [Man|Woman] [--skull-of-each-end] [--faces=ManB,ManE]
    python tools/models/player_slider_ends.py <folder>/shapes --scalp=<the folder of Epic's hair paints>     # once: <folder>/shapes/scalp.npy

THE GAME MIXES FIVE BODIES OF A SEX POINT BY POINT: figure = Middle + w x (its end of Weight - Middle) + m x (its end of Muscle -
Middle). This script makes those five, and for each face of the sex a head on each of them. It needs numpy and nothing else: no
Blender, no engine (`--scalp` alone reads pictures, with Pillow).

WHY NOT FIVE TOLD BODIES. Until 2026-12-31 each end was a list of girths told to Epic's body tool. Whatever their values, told girths
give that tool's own rib cage, too wide and too flat (width over depth 1.4 to 1.6 for women; Epic's own ready-made people have 1.18 to
1.29). The owner, 2026-12-30, 23:26: "now their ribs are way too wide? it's weird, especially on the skinnier ones." So:

  BODIES  thin, normal and heavy ARE Epic's own tall people of the plug-in (`Epic_thin`, `Epic_normal`, `Epic_heavy`), and MUSCLE IS A
          DIFFERENCE OF TWO TOLD BODIES laid on top (`high - Base`, `low - Base`):
            Middle       normal + 0.3 (high - Base)
            Weight_Low   thin + 0.3 (high - Base)
            Weight_High  0.2 normal + 0.8 heavy + 0.3 (high - Base)
            Muscle_Low   normal + (low - Base)
            Muscle_High  normal + (high - Base)
          For women thin and normal carry a little more bust first, differences of told bodies again: thin + 0.6 (thin_b - thin),
          normal + 0.5 (Base_b - Base). The owner, 2026-12-30, of the first women: "small breasts. They don't look feminine I guess?"
  HEADS   a told body's head has a neck as thick as that end wants. Its lower rim (92 points, the same as the body's upper rim) is laid
          onto the new body's rim, the skull and the face move as ONE STIFF PIECE, and the neck between them is bent evenly: the
          smoothest displacement (least sum of squared distances from the neighbours' mean) that also meets the body below the rim
          without a kink. Epic's tool, left to fit a head to a body, leaves a dent in the back of the skull when the person's neck is
          another than the face's.
  ONE SKULL A FACE (`ONE_SKULL`, the coordinator, 2026-12-31). Epic's tool gives each told body a head of another size (crown over
          the ears: 10.6 to 11.0 cm among a woman's five, 12.7 to 12.9 among a man's), and scaling a finished end to one height changed
          it again. So the stiff piece of every end is the face's own Base head, moved onto where that end's head stands but
          never turned or scaled, and THE BODY ALONE is scaled so that the whole stands 180.5 cm. Hair, helms and circlets are then fitted
          once. `--skull-of-each-end` leaves each end the skull Epic's tool gave it and scales the whole end, as the trial did whose
          drawings the owner was sent; its file has a name of its own and nothing reads it.

  ONE SKULL A SEX FOR THE FACES ADDED LATER (`OWN_SKULL`, `with_the_first_skull`; the coordinator, 2026-12-31). The first three faces
          of a sex have three skulls, and every hair has a morph target that lays it on each. With all 29 of Epic's people that is 15
          targets on a man's hair and 12 on a woman's, and the largest hair would be over 30 MB. So each face after the third wears
          the skull of the sex's FIRST face under its hair: where Epic's hair paints lie on the scalp (`scalp`) and SCALP[0] cm round
          that, the ears with it, the head is the first face's, point for point (all heads have the same points); over the next
          SCALP[1] cm it becomes the face's own, and brows, eyes, nose, cheeks, mouth, chin and neck are untouched. No hair needs a
          target for them. The first three keep their own skulls.

  ONE PAIR OF SHOULDER TOPS A SEX (`SHOULDERS_OF`, `shoulder_share`; the coordinator, 2026-12-31, after the owner's "it seems like the
          clothes aren't adjusting as you change things"). A head file brings its own neck AND the tops of the shoulders, down to 143
          cm, and each person of Epic's has others: up to 1.7 cm higher and 0.9 further forward. Clothes and armor are fitted once,
          so the other faces' shoulders stood through the straps. Now every face of a sex has ONE face's skin there, at all
          five ends, and becomes its own over the last SHOULDERS_FADE cm under the jaw and the back of the skull. THE WOMEN HAVE
          WomanA's. THE MEN HAVE ManC's: a smooth line from the skull to the back at every weight. ManA's, on which the first
          gear was made, have a hump and a step behind the neck on the men's body, which is ManB's, and the neck sinks between
          them (the coordinator, 2026-12-31, for the owner's "hunched monkey shoulders" of the day before). A face's
          own skull, jaw and ears do not move.

It reads `<folder>/parts/<Face>/<Shape>_Body.fbx` and `_Head.fbx` and writes `<folder>/<Sex>_ends.npz`, in metres, in the tool's own
order of points: `<End>_body`, `<End>_head_<Face>` for every face, `rim_body` and `rim_head_<Face>` (the 92 points of the neck's
seam, pair by pair), `neck_<Face>` (the head's points that bend), `stiff_<Face>` (those that move as one piece), `face_<Face>` (those
of the face that its own soft change moves, `SOFT`), and `floors` and `scales`, which a joint needs to come along.

Epic's MetaHuman files: the folder must lie outside every repository, and nothing of it goes into git.
"""

from __future__ import annotations

import heapq
import pathlib
import re
import struct
import sys
import zlib

import numpy as np

SEXES = ("Man", "Woman")
ENDS = ("Middle", "Weight_Low", "Weight_High", "Muscle_Low", "Muscle_High")
#: The faces of each sex; the first is the one whose character the BODIES are made on (`metahuman_bodies.SLIDER_FACES`).
FACES = {"Man": ("ManB", "ManA", "ManC", *(f"Man{letter}" for letter in "DEFGHIJKLMNOP")),
         "Woman": ("WomanB", "WomanA", "WomanC", *(f"Woman{letter}" for letter in "DEFGHIJKLM"))}
#: THE FACES THAT KEEP THE SKULL EPIC GAVE THEM: the three of each sex that stood before the others came. A hair has a morph target
#: for each of them that is not its sex's first. Every other face wears the first face's skull under its hair (`with_the_first_skull`).
OWN_SKULL = ("ManA", "ManB", "ManC", "WomanA", "WomanB", "WomanC")
#: How far round the scalp a face that shares a skull IS the sex's first face, in cm, and over how many more it becomes its own.
#: The coordinator asked for "about 3 cm in front of the hairline"; SEEN ON THE POINTS (2026-12-31): the distance is measured
#: straight through the head, and at 3 the outer corner of the eye and the corner of the jaw were the first face's too. A judgement.
SCALP = (1.5, 4.0)
#: The face whose shoulder tops and lower neck every face of the sex has: gear is fitted on them. And over how many cm of skin, down from
#: where a head stops bending with the neck, a face's own neck becomes that one: longer for the men, whose ManC has a wide neck, so that
#: no edge is seen under the jaw. SEEN: at 4.5 there is one, at 7 none, and below 153 cm of height all sixteen are still one to the point.
SHOULDERS_OF, SHOULDERS_FADE = {"Man": "ManC", "Woman": "WomanA"}, {"Man": 7.0, "Woman": 4.5}
TOLD = ("Base", "high", "low", "thin", "heavy")       # the told bodies every face has, each with its head
EPIC = ("thin", "normal", "heavy")                    # Epic's own people, as `Epic_<name>`, on the sex's first face
TALL = 180.5                                          # cm every end stands, with the head of the sex's first face
MIDDLE_MUSCLE = 0.3                                   # how much of `high - Base` the middle and both ends of Weight carry
HEAVY = 0.8                                           # how much of Epic's heavy person the heavy end is; the rest is the normal one
MORE_BUST = {"thin": ("thin_b", 0.6), "normal": ("Base_b", 0.5)}     # women: which told difference, and how much of it
RIM = 92                                              # points of the neck's seam, on the head and on the body
ONE_SKULL = True
#: THE FACE'S OWN SOFT CHANGE with the sliders, in cm where each place changes most (`soft_places`). With one skull a face every end
#: wears the same face, and a heavy body under a lean face reads as a head set on another body. Fuller by 3 to 8 mm heavy, hollower by
#: 2 to 4 mm thin, the jaw 1 to 2 mm with muscle; nothing behind the ears or above the cheekbones moves, so the skull stays one.
SOFT = {"Weight_High": {"cheeks": 0.5, "jaw": 0.5, "under the chin": 0.8}, "Weight_Low": {"cheeks": -0.35, "jaw": -0.2, "under the chin": -0.2},
        "Muscle_High": {"jaw": 0.15}, "Muscle_Low": {"jaw": -0.1}}
#: A FACE THAT IS ROUND AND HEAVY AS EPIC MADE IT is its own HEAVY end, and leaner by this much, in cm, for each step towards thin
#: (`LEANER_STEPS`): the middle one step, the thin end two. The coordinator, 2026-12-31, of the third man: "a round-faced, heavy man
#: at every place of the weight slider; on the thin body that looks wrong ... the middle is about 5 mm leaner in cheeks and under
#: the chin, the thin end about 10 mm, the skull untouched". The jaw line's share is a judgement: less than the cheeks', because
#: there is bone close under it.
#: THE FIFTH MAN (Epic's Bo) LIKEWISE: "Bo stands at the HEAVY end, as Jorge does" (the coordinator, 2026-12-31).
LEANER = {"ManC": {"cheeks": 0.5, "jaw": 0.35, "under the chin": 0.5}, "ManE": {"cheeks": 0.5, "jaw": 0.35, "under the chin": 0.5}}
LEANER_STEPS = {"Weight_High": 0, "Middle": 1, "Muscle_Low": 1, "Muscle_High": 1, "Weight_Low": 2}
#: THE CHANGE BEGINS AND ENDS OVER 4 TO 5 CM, everywhere (the coordinator, 2026-12-31: "The added fullness must begin and end over
#: 4 to 5 cm, with one smooth surface over chin and jaw"). In cm, each (where it begins, where it is whole) of `rising`: towards the
#: ears (before the ear's outer rim), under the cheekbones (shares of the face's length over the chin), beside mouth and nose
#: (from the middle), up the front of the chin to the lower lip and down the neck (over the chin), and out along the neck's side.
TO_THE_EARS, TO_THE_CHEEKBONES, FROM_THE_MOUTH = (-6.0, -1.5), (0.20, 0.40), (2.0, 6.0)
UP_THE_CHIN, DOWN_THE_NECK, OUT_ON_THE_NECK, UNDER_THE_JAW = (-1.5, 3.0), (-6.5, -2.0), (4.0, 8.0), (-1.0, 2.0)
#: Which place a height over the chin belongs to: under the chin below, the jaw between, the cheeks above; each pair one soft step.
UNDER_TO_JAW, JAW_TO_CHEEKS = (-1.0, 1.5), (1.5, 5.0)
#: The inside of the mouth is skin too, and takes nothing. It is told from the face by where it looks: the face's skin looks away from
#: an upright line AXIS cm before the ears' rims (by LOOKS_AWAY of a length of 1, seen from above), the mouth's inside does not. Asked
#: only from INSIDE_OVER cm over the chin (the skin under the chin looks down, and belongs to the face) and within INSIDE_WITHIN cm
#: of the middle (a fold of the ear's lobe looks at the head as well).
AXIS, LOOKS_AWAY, INSIDE_OVER, INSIDE_WITHIN = -4.5, (0.0, 0.35), (1.0, 2.5), (3.5, 5.0)
#: How many times a direction out of the skin is evened with its neighbours': a lip's or a nostril's own would fold the skin.
EVEN = 40
#: Where the head stops being stiff, in cm on a head whose crown stands at TALL: a plane from under the chin to under the back of the
#: skull. The chin is looked for within CHIN cm of the head's front and not lower than CHIN_FROM under the crown; the back of the skull
#: within BACK_FROM under it; the plane lies CHIN_UNDER below the chin, FRONT_IN behind the head's front, and BACK_UNDER below the
#: farthest point behind.
CHIN, CHIN_FROM, BACK_FROM, CHIN_UNDER, FRONT_IN, BACK_UNDER = 4.5, 25.0, 14.0, 0.8, 3.0, 5.5


# ------------------------------------------------------------------------------------------------ reading a binary FBX


def _array(data: bytes, at: int) -> np.ndarray:
    """The array property that begins at `at`: its type letter, count, whether it is packed, its size, and the numbers."""
    kind = data[at:at + 1].decode()
    count, packed, size = struct.unpack("<III", data[at + 1:at + 13])
    raw = data[at + 13:at + 13 + (size if packed else count * {"d": 8, "f": 4, "i": 4, "l": 8}[kind])]
    return np.frombuffer(zlib.decompress(raw) if packed else raw, {"d": "<f8", "f": "<f4", "i": "<i4", "l": "<i8"}[kind], count)


def mesh(path: pathlib.Path) -> tuple:
    """(points, polygons) of the mesh with the most points in a binary FBX: (N, 3) in the file's own units and axes (Epic's export: cm,
    Z up, the face towards -Y), and the corners of all polygons in a row, the last corner of each written as -(number + 1)."""
    data, best, at = pathlib.Path(path).read_bytes(), None, 0
    while True:
        at = data.find(b"\x08Vertices", at)
        if at < 0:
            break
        at += 9
        if data[at:at + 1] == b"d":
            points = _array(data, at).reshape(-1, 3)
            if best is None or len(points) > len(best[0]):
                best = (points, _array(data, data.find(b"\x12PolygonVertexIndex", at) + 19))
    if best is None:
        raise ValueError(f"{path} holds no mesh")
    return best


def picture_places(path: pathlib.Path, count: int) -> np.ndarray:
    """(count, 2): where in its picture each point of the mesh of `count` points in a binary FBX lies, across and UP (the file's way;
    a picture's rows run down). A point on a seam of the picture has several places; one of them is given."""
    data, at = pathlib.Path(path).read_bytes(), 0
    while True:
        at = data.find(b"\x08Vertices", at)
        if at < 0:
            raise ValueError(f"{path} holds no mesh of {count} points")
        at += 9
        if data[at:at + 1] == b"d" and len(_array(data, at)) == 3 * count:
            break
    corners = _array(data, data.find(b"\x12PolygonVertexIndex", at) + 19)
    places_at = data.find(b"\x02UV", at)
    places, which = _array(data, places_at + 3).reshape(-1, 2), _array(data, data.find(b"\x07UVIndex", places_at) + 8)
    made = np.zeros((count, 2))
    made[np.where(corners < 0, -corners - 1, corners)] = places[which]
    return made


def scalp_file(folder: pathlib.Path) -> pathlib.Path:
    return folder / "scalp.npy"


def scalp_of(paints: pathlib.Path, head: pathlib.Path) -> np.ndarray:
    """The numbers of the head's points that lie under hair: where any of Epic's hair paints (`Hair_*.png` in `paints`, the picture
    Epic's skin lays on the scalp under a hair, whose fourth channel is how much it covers) covers more than half, and of those
    only what hangs together with the crown: the inside of the mouth lies in a corner of the same picture. Every head of Epic's has
    the same points, so one list serves both sexes and every face. It needs Pillow, which nothing else here does."""
    from PIL import Image

    points, polygons = mesh(head)
    places, covered = picture_places(head, len(points)), None
    for picture in sorted(pathlib.Path(paints).glob("Hair_*.png")):
        cover = np.asarray(Image.open(picture).convert("RGBA").resize((1024, 1024)))[:, :, 3]
        covered = cover if covered is None else np.maximum(covered, cover)
    if covered is None:
        raise ValueError(f"{paints} holds no Hair_*.png")
    across, down = np.clip((places[:, 0] * 1024).astype(int), 0, 1023), np.clip(((1.0 - places[:, 1]) * 1024).astype(int), 0, 1023)
    under = covered[down, across] > 127
    joined, _ = edges(polygons)
    joined = joined[under[joined].all(1)]
    reached = np.zeros(len(points), bool)
    reached[np.flatnonzero(under)[points[under][:, 2].argmax()]] = True
    while True:
        new = reached[joined].any(1) & ~reached[joined].all(1)
        if not new.any():
            return np.flatnonzero(reached)
        reached[joined[new].ravel()] = True


def skull_share(head: np.ndarray, skin: np.ndarray, scalp: np.ndarray) -> np.ndarray:
    """(N,) how much of each point of a head is the sex's first face's, for a face that shares its skull: 1 on the `scalp` and within
    SCALP[0] cm of it, falling softly to 0 over the next SCALP[1]; 0 for whatever is not `skin` (eyes, teeth, lashes). `head` is the
    first face's own, in cm: the distance is the straight one to the nearest point of the scalp."""
    far = np.concatenate([np.linalg.norm(head[skin[at:at + 2000]][:, None] - head[scalp][None], axis=2).min(1) for at in range(0, len(skin), 2000)])
    share = np.zeros(len(head))
    share[skin] = 1.0 - rising(SCALP[0], SCALP[0] + SCALP[1], far)
    return share


def with_the_first_skull(head: np.ndarray, first: np.ndarray, share: np.ndarray) -> tuple:
    """(a face's head wearing the first face's skull, how far the first face's head was moved for it, the largest and the middle
    distance in cm between the two where they are mixed). Both heads stand as their parts stand. THE FACE STAYS WHERE IT IS, so that
    its neck still meets its body, and the first face's head is brought to it without a turn: by the mean of what lies between them
    where the two are mixed half and half, so that the skin there has the least way to go."""
    mixed = share * (1.0 - share)
    moved = ((first - head) * mixed[:, None]).sum(0) / mixed.sum()
    moved[0] = 0.0
    apart = np.linalg.norm(first - moved - head, axis=1)[mixed > 0.09]
    return head + share[:, None] * (first - moved - head), moved, float(apart.max()), float(np.median(apart))


def skin(path: pathlib.Path, count: int) -> dict:
    """{bone: (point numbers, weights)} of the first mesh in a binary FBX, which is the finest level: its clusters stand first, and
    the next level begins where a bone's name comes again. `count` is that mesh's number of points, to check it by."""
    data, found = pathlib.Path(path).read_bytes(), {}
    for here in re.finditer(rb"S(.{4})([A-Za-z0-9_]+)\x00\x01SubDeformerS\x07\x00\x00\x00Cluster", data, re.DOTALL):
        bone = here.group(2).decode().removeprefix("DefaultSkin_")
        if bone in found:
            break
        after = data.find(b"SubDeformerS\x07\x00\x00\x00Cluster", here.end())
        numbers, weights = data.find(b"\x07Indexes", here.end()), data.find(b"\x07Weights", here.end())
        if numbers < 0 or weights < 0 or (after >= 0 and (numbers > after or weights > after)):
            found[bone] = (np.zeros(0, np.int32), np.zeros(0))
            continue
        found[bone] = (_array(data, numbers + 8), _array(data, weights + 8))
    if not found or max(int(numbers.max()) for numbers, _ in found.values() if len(numbers)) >= count:
        raise ValueError(f"{path}: the first clusters are not those of a mesh with {count} points")
    return found


def edges(polygons: np.ndarray) -> tuple:
    """(every edge once, the edges only one polygon has: the open rims), each (E, 2) of point numbers, the smaller first."""
    ends = np.flatnonzero(polygons < 0)
    corners = np.where(polygons < 0, -polygons - 1, polygons)
    following = np.arange(len(polygons)) + 1
    following[ends] = np.concatenate([[0], ends[:-1] + 1])
    both = np.sort(np.stack([corners, corners[following]], axis=1), axis=1)
    once, times = np.unique(both, axis=0, return_counts=True)
    return once, once[times == 1]


# ------------------------------------------------------------------------------------------------ the neck


def loop_of(points: np.ndarray, open_edges: np.ndarray, size: int) -> np.ndarray:
    """The open rim of exactly `size` points that is wider than 15 cm: the neck's seam (an eye's or a mouth's rim is smaller)."""
    beside = {}
    for a, b in open_edges:
        beside.setdefault(int(a), []).append(int(b))
        beside.setdefault(int(b), []).append(int(a))
    seen, loops = set(), []
    for start in beside:
        if start in seen:
            continue
        todo, one = [start], []
        while todo:
            point = todo.pop()
            if point not in seen:
                seen.add(point)
                one.append(point)
                todo += beside[point]
        loops.append(one)
    right = [one for one in loops if len(one) == size and np.ptp(points[one][:, 0]) > 15]
    if len(right) != 1:
        raise ValueError(f"{len(right)} open rims of {size} points wider than 15 cm; the rims have {sorted(len(one) for one in loops)[-8:]}")
    return np.array(right[0])


def stiffly(piece: np.ndarray, onto: np.ndarray) -> np.ndarray:
    """`piece` MOVED, never turned, scaled or bent, so that its middle lies on the middle of `onto`. Not turned: a slider then moves
    the skull along a straight line, which the game's mixing of two ends gives exactly, and every end looks the way the Base looks."""
    return piece + (onto.mean(0) - piece.mean(0))


def triangles_of(polygons: np.ndarray) -> np.ndarray:
    """(T, 3): a file's polygons as triangles, each polygon a fan from its first corner."""
    corners = np.where(polygons < 0, ~polygons, polygons)
    last = np.flatnonzero(polygons < 0)
    first = np.concatenate([[0], last[:-1] + 1])
    long, made = last - first + 1, []
    for size in np.unique(long):
        rows = corners[first[long == size][:, None] + np.arange(size)]
        made += [rows[:, [0, place, place + 1]] for place in range(1, size - 1)]
    return np.vstack(made)


def outward(points: np.ndarray, triangles: np.ndarray) -> np.ndarray:
    """(N, 3): the direction that stands on the skin at each point, out of the head; nothing where no triangle meets it."""
    a, b, c = (points[triangles[:, number]] for number in range(3))
    faces, made = np.cross(b - a, c - a), np.zeros_like(points)
    for number in range(3):
        np.add.at(made, triangles[:, number], faces)
    used = np.unique(triangles)
    if (made[used] * (points[used] - points[used].mean(0))).sum() < 0:
        made = -made
    return made / np.maximum(np.linalg.norm(made, axis=1, keepdims=True), 1e-12)


def rising(low: float, high: float, value: np.ndarray) -> np.ndarray:
    """0 at `low` and below, 1 at `high` and above, and softly between them."""
    share = np.clip((value - low) / (high - low), 0.0, 1.0)
    return share * share * (3.0 - 2.0 * share)


def soft_places(head: np.ndarray, skin: np.ndarray, chin: float, stands: np.ndarray) -> dict:
    """{a place of the face: (N,) how much of the change each point of the head takes, 0 to 1}, for a head that faces -Y, whose skin
    is `skin`, whose chin lies at the height `chin` and whose skin looks along `stands` at each point.

    ONE SMOOTH FIELD, SHARED OUT BY HEIGHT: under the chin below, the jaw line between, the cheeks above; at every point the three
    shares add up to that field, which is 1 in the middle of the lower face and falls to nothing over 4 to 5 cm towards the ears,
    the cheekbones, the mouth and nose, the lower lip and down the neck. Nothing behind the ears or above the cheekbones is
    touched, so forehead, temples, ears and the whole skull are the same in every end; the inside of the mouth takes nothing."""
    x, y, z = head[skin].T
    across, over, long = np.abs(x), z - chin, z.max() - chin
    beside = (z > chin + 0.35 * long) & (z < chin + 0.62 * long)
    ear = float(np.median(y[beside][across[beside] >= 0.9 * across[beside].max()]))
    field = (1.0 - rising(ear + TO_THE_EARS[0], ear + TO_THE_EARS[1], y)) * (1.0 - rising(TO_THE_CHEEKBONES[0] * long, TO_THE_CHEEKBONES[1] * long, over))
    # BESIDE MOUTH AND NOSE THE CHANGE BEGINS SLOWLY, and the front of the chin takes less and less up to the lower lip: begun at
    # 1.2 cm from the middle and whole at 3.2, the heavy face had a hard fold at each corner of the mouth (2026-12-31).
    field *= 1.0 - (1.0 - rising(*FROM_THE_MOUTH, across)) * rising(*UP_THE_CHIN, over)
    field *= rising(*DOWN_THE_NECK, over) * (1.0 - rising(*OUT_ON_THE_NECK, across) * (1.0 - rising(*UNDER_THE_JAW, over)))
    # THE INSIDE OF THE MOUTH looks towards the head's own middle, or up and down; the face's skin looks away from it.
    away = np.column_stack([x, y - (ear + AXIS)])
    looks = (stands[skin][:, :2] * away).sum(1) / np.maximum(np.linalg.norm(away, axis=1), 1e-9)
    field *= 1.0 - (1.0 - rising(*LOOKS_AWAY, looks)) * rising(*INSIDE_OVER, over) * (1.0 - rising(*INSIDE_WITHIN, across))
    under, cheeks = 1.0 - rising(*UNDER_TO_JAW, over), rising(*JAW_TO_CHEEKS, over)
    made = {}
    for name, share in (("cheeks", cheeks), ("jaw", 1.0 - under - cheeks), ("under the chin", under)):
        made[name] = np.zeros(len(head))
        made[name][skin] = share * field
    return made


def evened(stands: np.ndarray, joined: np.ndarray, times: int = EVEN) -> np.ndarray:
    """Directions of length 1, each evened `times` times with those of the points it shares an edge of `joined` with."""
    both = np.concatenate([joined, joined[:, ::-1]])
    for _ in range(times):
        mean = stands.copy()
        np.add.at(mean, both[:, 0], stands[both[:, 1]])
        stands = mean / np.maximum(np.linalg.norm(mean, axis=1, keepdims=True), 1e-12)
    return stands


def amounts_of(face: str, end: str) -> dict:
    """{a place: cm} that `face` is fuller (or, below 0, hollower) at `end` than Epic made it."""
    soft, lean = SOFT.get(end, {}), LEANER.get(face)
    if lean is None:
        return soft
    weight = {} if end.startswith("Weight") else soft      # his weight is told by LEANER alone: his own face is the heavy end
    told = {place: weight.get(place, 0.0) - LEANER_STEPS[end] * cm for place, cm in lean.items()}
    return {place: cm for place, cm in told.items() if cm}


def softened(head: np.ndarray, places: dict, stands: np.ndarray, amounts: dict) -> np.ndarray:
    """The head with its face fuller (or hollower) by `amounts` ({a place: cm}): each point moves along `stands`, the direction out
    of the skin, by what its places ask together. Their shares add up to 1 at the most, so no point moves further than the
    largest amount."""
    if not amounts:
        return head
    return head + sum(cm * places[name] for name, cm in amounts.items())[:, None] * stands


class Neck:
    """The even bending of one face's neck, set up once on its told Base: body and head in cm, the head's crown at TALL."""

    def __init__(self, body: np.ndarray, head: np.ndarray, body_polygons: np.ndarray, head_polygons: np.ndarray) -> None:
        body_edges, body_open = edges(body_polygons)
        head_edges, head_open = edges(head_polygons)
        rim_body, self.rim_head = loop_of(body, body_open, RIM), loop_of(head, head_open, RIM)
        apart = np.linalg.norm(head[self.rim_head][:, None] - body[rim_body][None], axis=2)
        self.rim_body = rim_body[apart.argmin(1)]
        if len(set(self.rim_body.tolist())) != RIM or apart.min(1).max() >= 0.3:
            raise ValueError(f"the head's rim does not lie on the body's, point for point: {len(set(self.rim_body.tolist()))} pairs, {apart.min(1).max():.2f} cm apart")
        self.heads = heads = len(head)
        # ONE GRAPH: the head's points first, then the body's; the head's rim IS the body's rim.
        same = np.arange(heads + len(body))
        same[self.rim_head] = heads + self.rim_body
        joined = same[np.vstack([head_edges, body_edges + heads])]
        joined = np.unique(np.sort(joined[joined[:, 0] != joined[:, 1]], axis=1), axis=0)
        both = np.vstack([head, body])
        # THE SKIN OF HEAD AND NECK: whatever hangs together with the rim (eyes, teeth and lashes do not).
        reached = np.zeros(len(both), bool)
        reached[heads + self.rim_body] = True
        of_the_head = joined[((joined < heads) | np.isin(joined, heads + self.rim_body)).all(1)]
        while True:
            new = reached[of_the_head].any(1) & ~reached[of_the_head].all(1)
            if not new.any():
                break
            reached[of_the_head[new].ravel()] = True
        self.skin = skin_points = np.flatnonzero(reached[:heads])
        skin_at = head[skin_points]
        # BELOW A PLANE under the chin and under the back of the skull the skin bends; above it the head is stiff.
        front = head[:, 1].min()
        self.chin = chin = skin_at[(abs(skin_at[:, 0]) < 1.0) & (skin_at[:, 1] < front + CHIN) & (skin_at[:, 2] > TALL - CHIN_FROM)][:, 2].min()
        behind = skin_at[(abs(skin_at[:, 0]) < 1.2) & (skin_at[:, 2] > TALL - BACK_FROM) & (skin_at[:, 1] > 0)]
        back = behind[behind[:, 1].argmax()]
        y0, z0, y1, z1 = front + FRONT_IN, chin - CHIN_UNDER, back[1], back[2] - BACK_UNDER
        level = z0 + (both[:, 1] - y0) * (z1 - z0) / (y1 - y0)
        on_the_rim = set(self.rim_head.tolist())
        self.free = np.array([point for point in skin_points if both[point, 2] < level[point] and point not in on_the_rim])
        bends = np.zeros(len(both), bool)
        bends[self.free] = True
        self.stiff = np.flatnonzero(~bends[:heads] & ~np.isin(np.arange(heads), self.rim_head))
        # THE FACE'S OWN SOFT CHANGE: which way is out of the skin, and where. The seam takes none of it.
        of_skin = triangles_of(head_polygons)
        looks = outward(head, of_skin[np.isin(of_skin, skin_points).all(1)])
        self.out = evened(looks, head_edges[np.isin(head_edges, skin_points).all(1)])
        self.places = soft_places(head, skin_points, chin, looks)
        for share in self.places.values():
            share[self.rim_head] = 0.0
        self.said = f"chin {chin:.1f}, back of the skull at {back.round(1)}; {len(self.free)} points of the neck bend, {len(skin_points)} of skin"
        # THE EQUATIONS: for every point that bends or lies beside one, its displacement's distance from the weighted mean of its
        # neighbours' (a shorter edge counts more).
        weight = 1.0 / np.maximum(np.linalg.norm(both[joined[:, 0]] - both[joined[:, 1]], axis=1), 0.02)
        touched = bends.copy()
        touched[joined[bends[joined].any(1)].ravel()] = True
        rows = np.flatnonzero(touched)
        row_of = -np.ones(len(both), int)
        row_of[rows] = np.arange(len(rows))
        ways = np.vstack([np.column_stack([joined, np.arange(len(joined))]), np.column_stack([joined[:, ::-1], np.arange(len(joined))])])
        ways = ways[touched[ways[:, 0]]]
        total = np.bincount(ways[:, 0], weights=weight[ways[:, 2]], minlength=len(both))
        self.columns = np.unique(np.concatenate([rows, ways[:, 1]]))
        column_of = -np.ones(len(both), int)
        column_of[self.columns] = np.arange(len(self.columns))
        matrix = np.zeros((len(rows), len(self.columns)))
        matrix[np.arange(len(rows)), column_of[rows]] = 1.0
        np.add.at(matrix, (row_of[ways[:, 0]], column_of[ways[:, 1]]), -weight[ways[:, 2]] / total[ways[:, 0]])
        self.bending = np.flatnonzero(bends[self.columns])
        self.known = np.flatnonzero(~bends[self.columns])
        self.of_bending, self.of_known = matrix[:, self.bending], matrix[:, self.known]
        self.normal = self.of_bending.T @ self.of_bending + 1e-9 * np.eye(len(self.bending))

    def laid(self, told_body: np.ndarray, told_head: np.ndarray, new_body: np.ndarray, skull: np.ndarray | None = None, stands: np.ndarray | None = None) -> tuple:
        """(the told head on the new body, how far its stiff piece moved). `told_head` stands on `told_body`. With `skull`, a whole
        head of this face, the stiff piece is that head's, moved onto the told head's (`stiffly`), or, with `stands`, so that its
        middle lies there."""
        moved = new_body - told_body
        shift = moved[self.rim_body].mean(0)
        shift[0] = 0.0
        every = np.vstack([np.tile(shift, (self.heads, 1)), moved])
        if skull is not None:
            there = told_head[self.stiff].mean(0) + shift if stands is None else np.asarray(stands, float)
            every[self.stiff] = skull[self.stiff] + (there - skull[self.stiff].mean(0)) - told_head[self.stiff]
        every[self.rim_head] = moved[self.rim_body]
        every[self.columns[self.bending]] = np.linalg.solve(self.normal, -self.of_bending.T @ (self.of_known @ every[self.columns[self.known]]))
        return told_head + every[:self.heads], shift

    def gap(self, body: np.ndarray, head: np.ndarray) -> float:
        """The widest distance between a point of the head's rim and its own point of the body's rim."""
        return float(np.linalg.norm(head[self.rim_head] - body[self.rim_body], axis=1).max())


def along_the_skin(points: np.ndarray, joined: np.ndarray, starts: np.ndarray, most: float) -> np.ndarray:
    """(N,) how far each point lies from the nearest of `starts` along the edges `joined`, in cm; `most` where it is that or more."""
    beside, far = {}, np.full(len(points), float(most))
    for (a, b), long in zip(joined.tolist(), np.linalg.norm(points[joined[:, 0]] - points[joined[:, 1]], axis=1).tolist(), strict=True):
        beside.setdefault(a, []).append((b, long))
        beside.setdefault(b, []).append((a, long))
    far[starts] = 0.0
    todo = [(0.0, int(start)) for start in starts]
    while todo:
        here, point = heapq.heappop(todo)
        if here > far[point]:
            continue
        for other, long in beside.get(point, ()):
            if here + long < far[other]:
                far[other] = here + long
                heapq.heappush(todo, (here + long, other))
    return far


def shoulder_share(head: np.ndarray, polygons: np.ndarray, neck: Neck, other: Neck, fade: float) -> np.ndarray:
    """(N,) how much of each point of a face's head is that of the face in `SHOULDERS_OF`: 0 on all that is stiff on either of the two, rising softly
    over `fade` cm of skin down the neck, 1 on the rest of the neck and the shoulder tops. `head` is that one's own, `neck` its
    bending, `other` the face's. The same at every end: the game mixes the ends in a straight line, and so it mixes these."""
    joined, _ = edges(polygons)
    joined = joined[np.isin(joined, neck.skin).all(1)]
    bends = np.concatenate([np.intersect1d(neck.free, other.free), neck.rim_head])
    share = np.zeros(len(head))
    share[bends] = rising(0.0, fade, along_the_skin(head, joined, np.setdiff1d(neck.skin, bends), 2 * fade))[bends]
    return share


# ------------------------------------------------------------------------------------------------ the sums


def stood(body: np.ndarray, head: np.ndarray) -> tuple:
    """(how high over the file's floor a part's lowest point lies, by how much it is scaled so that its crown is at TALL). Whoever
    brings a part's JOINTS along stands and scales them the same way."""
    floor = float(body[:, 2].min())
    return floor, TALL / (float(head[:, 2].max()) - floor)


def person(parts: pathlib.Path, face: str, shape: str) -> tuple:
    """(body, head, the body's polygons, the head's) of one part, in cm, standing on the floor and scaled so that its crown is at TALL."""
    body, body_polygons = mesh(parts / face / f"{shape}_Body.fbx")
    head, head_polygons = mesh(parts / face / f"{shape}_Head.fbx")
    floor, scale = stood(body, head)
    return (body - (0.0, 0.0, floor)) * scale, (head - (0.0, 0.0, floor)) * scale, body_polygons, head_polygons


def new_bodies(epic: dict, told: dict, bust: dict) -> dict:
    """The five ends' bodies from Epic's three people (`epic`: thin, normal, heavy), the told bodies (`told`: Base, high, low and the
    others) and, for a woman, the told bodies with more bust (`bust`: thin_b, Base_b; empty for a man). Every value is (N, 3)."""
    more, less = told["high"] - told["Base"], told["low"] - told["Base"]
    people = dict(epic)
    for name, (shape, share) in MORE_BUST.items():
        if shape in bust:
            people[name] = people[name] + share * (bust[shape] - told["thin" if name == "thin" else "Base"])
    heavy = (1 - HEAVY) * people["normal"] + HEAVY * people["heavy"]
    return {"Middle": people["normal"] + MIDDLE_MUSCLE * more, "Weight_Low": people["thin"] + MIDDLE_MUSCLE * more,
            "Weight_High": heavy + MIDDLE_MUSCLE * more, "Muscle_Low": people["normal"] + less, "Muscle_High": people["normal"] + more}


def told_under(told: dict) -> dict:
    """For each end, the told thing of ONE face that stands under it: `told` holds either its five bodies or its five heads. A head's
    neck is as thick as that mix of told bodies wants, and the head stands on that mix."""
    more = told["high"] - told["Base"]
    return {"Middle": told["Base"] + MIDDLE_MUSCLE * more, "Weight_Low": told["thin"] + MIDDLE_MUSCLE * more,
            "Weight_High": told["heavy"] + MIDDLE_MUSCLE * more, "Muscle_Low": told["low"], "Muscle_High": told["high"]}


def ends_of(parts: pathlib.Path, sex: str, one_skull: bool = ONE_SKULL, faces: tuple = ()) -> tuple:
    """({name: array} as the file holds it, the lines of the report) for one sex; with `faces`, for those of its faces alone (the
    sex's first is always made: the bodies are its; and the one whose shoulder tops all have)."""
    own = FACES[sex][0]
    faces = tuple(face for face in FACES[sex] if not faces or face in (own, SHOULDERS_OF[sex]) or face in faces)
    people = {face: {shape: person(parts, face, shape) for shape in TOLD} for face in faces}
    shared, lines, brought = [face for face in faces if face not in OWN_SKULL], [], {}
    if shared and one_skull:
        # THE FACES THAT WEAR THE FIRST FACE'S SKULL: each of their five told heads is mixed with the first face's of the same shape.
        first = Neck(*people[own]["Base"])
        share = skull_share(people[own]["Base"][1], first.skin, np.load(scalp_file(parts.parent)))
        for face in shared:
            for shape in TOLD:
                body, head, body_polygons, head_polygons = people[face][shape]
                head, moved, most, middle = with_the_first_skull(head, people[own][shape][1], share)
                people[face][shape] = (body, head, body_polygons, head_polygons)
                if shape == "Base":
                    brought[face] = moved
                    lines.append(f"{sex}, {face}: wears {own}'s skull, brought {moved.round(2)} cm to it; where the two are mixed they lay {middle:.2f} cm apart in the "
                                 f"middle and {most:.2f} at the most")
    epic = {name: person(parts, own, f"Epic_{name}")[0] for name in EPIC}
    bust = {shape: person(parts, own, shape)[0] for shape, _ in MORE_BUST.values()} if sex == "Woman" else {}
    bodies = new_bodies(epic, {shape: one[0] for shape, one in people[own].items()}, bust)
    necks = {face: Neck(*people[face]["Base"]) for face in faces}
    under = {face: (told_under({shape: one[0] for shape, one in people[face].items()}), told_under({shape: one[1] for shape, one in people[face].items()}))
             for face in faces}
    made = {"rim_body": necks[own].rim_body, **{f"rim_head_{face}": neck.rim_head for face, neck in necks.items()},
            **{f"face_{face}": np.flatnonzero(np.max(list(neck.places.values()), axis=0) > 0.0) for face, neck in necks.items()},
            **{f"neck_{face}": neck.free for face, neck in necks.items()}, **{f"stiff_{face}": neck.stiff for face, neck in necks.items()}}
    lines += [f"{sex}, {face}: {neck.said}" for face, neck in necks.items()]
    for face, neck in necks.items():
        if not np.array_equal(np.sort(neck.rim_body), np.sort(necks[own].rim_body)):
            raise ValueError(f"{face}'s head meets other points of the body than {own}'s")
    of_all = SHOULDERS_OF[sex]
    shoulders = {face: shoulder_share(people[of_all]["Base"][1], people[of_all]["Base"][3], necks[of_all], neck, SHOULDERS_FADE[sex]) for face, neck in necks.items()}
    floors, scales, own_at, first_at = [], [], {}, {}
    for end in ENDS:
        floors.append(float(bodies[end][:, 2].min()))
        body = bodies[end] - np.array([0.0, 0.0, floors[-1]])
        skull = people[own]["Base"][1] if one_skull else None
        first, _ = necks[own].laid(under[own][0][end], under[own][1][end], body, skull)
        if one_skull:
            # THE BODY ALONE IS SCALED: the stiff piece keeps its size and follows the rim, whose mean height grows with the scale.
            rim = body[necks[own].rim_body][:, 2].mean()
            scale = (TALL - (first[:, 2].max() - rim)) / rim
            body = body * scale
        else:
            scale = TALL / first[:, 2].max()
        scales.append(float(scale))
        made[f"{end}_body"], said, heads, shifts = (body if one_skull else body * scale) / 100.0, [], {}, {}
        for face, neck in necks.items():
            # EVERY FACE'S SKULL MOVES AS THE SEX'S FIRST FACE'S DOES, from the middle body to an end: the head's joint then follows
            # one skull, and each face's hair, which hangs on that joint, lies on its scalp wherever the sliders stand.
            stands = first_at[face] + (own_at[end] - own_at[ENDS[0]]) if one_skull and face != own and end != ENDS[0] else None
            if one_skull and face in brought:
                # ITS SKULL IS THE FIRST FACE'S AND STANDS WHERE THE FIRST FACE'S STANDS, at the middle as well: the hair is made there.
                base = people[face]["Base"][1]
                stands = base[neck.stiff].mean(0) + brought[face] + (own_at[end] - people[own]["Base"][1][necks[own].stiff].mean(0))
            head, shift = neck.laid(under[face][0][end], under[face][1][end], body, people[face]["Base"][1] if one_skull else None, stands)
            head = head if one_skull else head * scale
            if face == own:
                own_at[end] = head[neck.stiff].mean(0)
            if end == ENDS[0]:
                first_at[face] = head[neck.stiff].mean(0)
            if one_skull:
                head = softened(head, neck.places, neck.out, amounts_of(face, end))
            heads[face], shifts[face] = head, shift
        for face, neck in necks.items():
            apart = shoulders[face][:, None] * (heads[of_all] - heads[face])
            head = heads[face] + apart
            made[f"{end}_head_{face}"] = head / 100.0
            if end == ENDS[0] and face != of_all:
                lines.append(f"{sex}, {face}: wears {of_all}'s shoulder tops, up to {np.linalg.norm(apart, axis=1).max():.2f} cm from its own")
            said.append(f"{face} moved {shifts[face].round(2)}, stands {head[:, 2].max():.2f}, gap {neck.gap(made[f'{end}_body'] * 100.0, head):.4f}")
        lines.append(f"{sex}_{end}: scaled {scale:.4f} | " + " | ".join(said))
    # WHAT A JOINT NEEDS TO COME ALONG: an end's body is the sum of the parts, less `floors` in height, times `scales` (in ENDS' order).
    made["floors"], made["scales"] = np.array(floors), np.array(scales)
    return made, lines


def file_of(folder: pathlib.Path, sex: str, one_skull: bool = ONE_SKULL) -> pathlib.Path:
    return folder / (f"{sex}_ends.npz" if one_skull else f"{sex}_ends_skull_of_each_end.npz")


def missing(folder: pathlib.Path, sex: str, faces: tuple = ()) -> list:
    """The parts of one sex that are not there; with `faces`, of those faces, the sex's first and the one whose shoulder tops all have."""
    own = FACES[sex][0]
    wanted = [*((face, shape) for face in FACES[sex] if not faces or face in (own, SHOULDERS_OF[sex]) or face in faces for shape in TOLD), *((own, f"Epic_{name}") for name in EPIC),
              *(((own, shape) for shape, _ in MORE_BUST.values()) if sex == "Woman" else ())]
    return [f"{face}/{shape}_{part}.fbx" for face, shape in wanted for part in ("Body", "Head") if not (folder / "parts" / face / f"{shape}_{part}.fbx").is_file()]


def main(arguments: list) -> int:
    places = [value for value in arguments if not value.startswith("--") and value not in SEXES]
    if len(places) != 1:
        print(__doc__)
        return 2
    folder, one_skull = pathlib.Path(places[0]).resolve(), "--skull-of-each-end" not in arguments
    if any((place / ".git").exists() for place in (folder, *folder.parents)):
        print(f"REFUSED: {folder} lies inside a git repository, and MetaHuman files never go into one.")
        return 2
    sexes = [sex for sex in SEXES if sex in arguments] or list(SEXES)
    paints = [value.split("=", 1)[1] for value in arguments if value.startswith("--scalp=")]
    if paints:      # ONCE: which points of a head lie under hair, for the faces that wear the first face's skull
        scalp = scalp_of(pathlib.Path(paints[0]), folder / "parts" / FACES[SEXES[0]][0] / "Base_Head.fbx")
        np.save(scalp_file(folder), scalp)
        print(f"{scalp_file(folder)}: {len(scalp):,} points of a head lie under hair.")
        return 0
    faces = tuple(face for value in arguments if value.startswith("--faces=") for face in value.split("=", 1)[1].split(",") if face)
    if any(face not in FACES[sex] for face in faces for sex in SEXES if face.startswith(sex)) or any(not face.startswith(SEXES) for face in faces):
        print(f"REFUSED: --faces names faces of {FACES}.")
        return 2
    if one_skull and not scalp_file(folder).is_file() and any(face not in OWN_SKULL for sex in sexes for face in FACES[sex] if not faces or face in faces):
        print(f"NO {scalp_file(folder)}: the faces after the third wear the first face's skull under their hair. --scalp=<Epic's hair paints> writes it.")
        return 1
    gone = {sex: missing(folder, sex, faces) for sex in sexes}
    if any(gone.values()):
        print(f"NO PARTS in {folder / 'parts'}: {[name for names in gone.values() for name in names][:12]} ... tools/metahuman_bodies.py --shapes S makes them.")
        return 1
    for sex in sexes:
        made, lines = ends_of(folder / "parts", sex, one_skull, faces)
        np.savez(file_of(folder, sex, one_skull), **made)
        print("\n".join(lines))
        print(f"{file_of(folder, sex, one_skull)}: {len(ENDS)} bodies of {len(made['Middle_body']):,} points, a head of {len(made[f'Middle_head_{FACES[sex][0]}']):,} "
              f"for each of {', '.join(face for face in FACES[sex] if f'Middle_head_{face}' in made)}; {'one skull a face, the body alone scaled' if one_skull else 'the skull of each end, the whole end scaled'}.")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
