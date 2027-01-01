"""Cuts the skin of the player's body into twelve named places, so that the game does not draw skin a worn piece covers.

Plain numpy, no Blender: `tools/models/player_slider_bodies.py` asks it for the place of every triangle and writes each place as
a material place of its own, `PlayerBodySkin_<Place>`. The game hides a place by that name (`CataclysmPlayerFigure::HideSkin`,
table `WornMeshes`) and puts the body's skin material on every place whose name holds `PlayerBodySkin`.

THE PLACES, in this order on both sexes, all five bodies and every level (the coordinator, 2026-12-31):
    Neck, Chest, Trunk, Hips, UpperArms, Forearms, Wrists, Hands, Thighs, Knees, Shins, Feet
WHAT HIDES WHAT TODAY: the linen trousers hide Hips, Thighs and Knees, the shirt hides Trunk only, THE WRAPS HIDE NOTHING: their
upper edge lies on the cut between Knees and Shins, so the shins stay drawn under them (the coordinator, 2026-12-31).

HOW A TRIANGLE FINDS ITS PLACE (`places_of`), on the MIDDLE body as it stands at rest on the game's skeleton. The four ends of the
sliders are morph targets of the same triangles, so they have the same places.
  - AN ARM is the skin an arm's bones hold by half or more, from the shoulder seat down. Its places are told by how far along
    the line shoulder joint, elbow joint, wrist joint a triangle's middle lies (`along_the_arm`).
  - A LEG is everything under the level just below the crotch, told by height: at rest the legs stand upright.
  - THE TRUNK is the rest, told by height; the ring along the body's upper rim is the Neck.
THE BODY'S OWN MESH HAS NO NECK: it ends at the collar bones and the shoulders' tops, and everything above is the head's mesh.
`Neck` is therefore the ring of skin within NECK_RING_CM of that rim. It is drawn under every piece, so that no worn collar ever
shows the body's rim.
THE MESH HAS NO RINGS OF EDGES TO CUT ALONG (it is one of Epic's reduced levels, all triangles), so a cut follows the triangles'
edges nearest the number: `evened` then gives a triangle that stands out into the neighbouring place to that place, which leaves
the shortest line. `cut_lines` measures where each cut came to lie.
A COARSER LEVEL TAKES ITS PLACES FROM THE LEVEL ABOVE IT (`places_from_above`): each triangle the place of the finer skin its
middle lies on.

NOTHING HERE MOVES A POINT. A cut only says which triangles belong together; points, weights, morph targets, directions and
picture places stay as they are, so a body that hides nothing shows no line.
"""

from __future__ import annotations

import numpy as np

#: The places in the order of the mesh's material places. The game reads the part of a name behind `PlayerBodySkin_`, case ignored.
PLACES = ("Neck", "Chest", "Trunk", "Hips", "UpperArms", "Forearms", "Wrists", "Hands", "Thighs", "Knees", "Shins", "Feet")
PREFIX = "PlayerBodySkin_"
NAMES = tuple(PREFIX + place for place in PLACES)
#: Which places lie on an arm, from the shoulder down, and on a leg, from the hip down.
ARM_PLACES, LEG_PLACES = ("UpperArms", "Forearms", "Wrists", "Hands"), ("Thighs", "Knees", "Shins", "Feet")
#: The bones whose skin is an arm's (each with its side behind it), and how much of a triangle they must hold.
ARM_BONES, BY_AN_ARM = ("upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky"), 0.5
#: The ring of body skin under the body's upper rim that is the Neck, in cm along the skin.
NECK_RING_CM = 2.75
#: THE CUTS, in cm, on the middle body at rest. Heights are over the soles; an arm's are along the line shoulder, elbow, wrist
#: from the shoulder joint. EACH HEIGHT IS ONE AT WHICH THE MESH'S OWN EDGES RUN NEARLY LEVEL ROUND THE BODY (the straightest
#: within the room a cut has), so the line that follows the triangles stays within LINE_CM of its number. Why each lies there:
#:   chest|trunk     its line lies 2 cm or more under the lowest point of the linen shirt's neck slit and armholes ON EVERY ONE of
#:                   the five bodies (each was draped by itself; the edge's lowest point differs by 4 cm between them, and the
#:                   skin's own height by 3)
#:   trunk|hips      under the linen trousers' upper edge on every one of the five bodies: 4.6 cm (man) and 3.1 (woman) on the
#:                   middle, 1.5 and 1.3 on the thinnest, whose waist skin lies 3.4 cm higher. A FITTING LINE FOR LATER GEAR: a
#:                   chest piece that hides Trunk reaches down to this line and 2 cm past it
#:   hips|thighs     5.5 cm under the crotch, where each thigh is a ring of its own
#:   thighs|knees    6.5 cm over the knee joint
#:   knees|shins     on the ring of edges 1 to 3 cm over the trousers' ends. THE LINEN'S WRAPS END ON THAT SAME RING (their upper
#:                   edge lies at 39.3 to 41.4 round the leg), so the wraps do not cover Shins whole: see `LINEN`
#:   shins|feet      2 cm and more over the height from which the wraps close round the leg
#:   shoulder seat   where the arm's skin has come free of the trunk all the way round
#:   upper|forearm   11.5 cm above the elbow joint: THE ELBOW IS THE FOREARM'S (a sleeve ends a hand's width above the elbow)
#:   forearm|wrist   10.5 cm above the wrist joint: 2.5 cm inside the forearm fitting line, on which a glove's cuff ends
#:   wrist|hand      at the wrist joint
CUTS = {
    "Man": {"chest|trunk": 120.0, "trunk|hips": 102.7, "hips|thighs": 78.1, "thighs|knees": 56.8, "knees|shins": 41.4, "shins|feet": 14.9,
            "shoulder seat": 12.0, "above the elbow": 11.5, "above the wrist": 10.5},
    "Woman": {"chest|trunk": 123.9, "trunk|hips": 106.5, "hips|thighs": 78.1, "thighs|knees": 56.8, "knees|shins": 41.4, "shins|feet": 15.0,
              "shoulder seat": 11.0, "above the elbow": 11.5, "above the wrist": 10.5},
}
#: How far from its number a cut's line may lie, in cm: `lines_wrong` refuses a body whose lines lie further off.
LINE_CM = 1.5
#: THE LINEN'S EDGES the cuts were laid by, in cm over the soles on the middle body (measured on the draped pieces, 2026-12-31).
#: A piece that is made anew moves these, and the test of the cuts then says which cut no longer lies inside it.
LINEN = {
    "Man": {"shirt's neck slit, lowest": 131.5, "shirt's armholes, lowest": 125.7, "shirt's hem, highest": 91.3, "trousers' upper edge": 108.6, "trousers' ends": 39.5,
            "wraps' upper edge, lowest": 39.3, "wraps close round the leg from": 11.5, "crotch": 83.9, "knee joint": 50.3},
    "Woman": {"shirt's neck slit, lowest": 133.7, "shirt's armholes, lowest": 129.6, "shirt's hem, highest": 100.9, "trousers' upper edge": 110.0, "trousers' ends": 39.5,
              "wraps' upper edge, lowest": 39.3, "wraps close round the leg from": 10.0, "crotch": 83.6, "knee joint": 50.3},
}
#: THE HEAD'S MESH HOLDS THE NECK, ITS BASE AND THE SHOULDERS' TOPS. Shoulder tops, neck and throat are a place of their own, the one a
#: closed helm leaves drawn: the name of the head's skin place with `_Neck` behind it (the game puts the head's skin on every place
#: whose name holds `PlayerHeadSkin`). IT REACHES NECK_UP_TO cm over the joint neck_01 on every level, because a closed head piece
#: ends at most 7 cm over that joint: a place that ended under the collar's line left a hole between a shirt and the helm (the
#: coordinator, 2026-12-31). So NO WORN PIECE HIDES THE PLACE NECK: the throat would go with it. The neck fitting line lies
#: NECK_LINE_OVER cm over the joint (`gear_line.md`: a chest piece's collar ends on it).
HEAD_NECK = "PlayerHeadSkin_Neck"
NECK_LINE_OVER, NECK_UP_TO = 2.0, 8.0
#: How far a corner is drawn in towards its triangle's middle when a coarser level asks which places a triangle reaches into.
NEAR_A_CORNER = 0.25
EVENED_ROUNDS = 400         # at most so many rounds of giving a triangle that stands out to the place it stands in; it ends when a round changes nothing


def arm_share(bones: np.ndarray, shares: np.ndarray, order: list, side: str) -> np.ndarray:
    """(points,): how much of each point the bones of the arm on `side` ("l" or "r") hold. `bones` and `shares` are (points, k):
    the numbers of the bones that hold a point, into `order`, and how much each holds."""
    of_arm = np.array([name.startswith(ARM_BONES) and name.endswith("_" + side) for name in order])
    return (shares * of_arm[bones]).sum(axis=1)


def along_the_arm(points: np.ndarray, shoulder: np.ndarray, elbow: np.ndarray, wrist: np.ndarray) -> np.ndarray:
    """(n,): how far along the line shoulder, elbow, wrist each point lies, in cm from the shoulder joint: where the nearest point
    of that line is. Before the shoulder it is negative and beyond the wrist it goes on along the forearm."""
    upper, fore = elbow - shoulder, wrist - elbow
    long_upper, long_fore = float(np.linalg.norm(upper)), float(np.linalg.norm(fore))
    on_upper = (points - shoulder) @ upper / long_upper
    on_fore = (points - elbow) @ fore / long_fore
    near_upper = shoulder + np.minimum(on_upper, long_upper)[:, None] * upper / long_upper
    near_fore = elbow + np.maximum(on_fore, 0.0)[:, None] * fore / long_fore
    by_upper = np.linalg.norm(points - near_upper, axis=1) <= np.linalg.norm(points - near_fore, axis=1)
    return np.where(by_upper, np.minimum(on_upper, long_upper), long_upper + np.maximum(on_fore, 0.0))


def beside(corners: np.ndarray) -> tuple:
    """((edges, 2) the two triangles at each edge that has two, (edges, 2) that edge's two points)."""
    edges = np.sort(np.concatenate([corners[:, [0, 1]], corners[:, [1, 2]], corners[:, [2, 0]]]), axis=1)
    owner = np.tile(np.arange(len(corners)), 3)
    order = np.lexsort((edges[:, 1], edges[:, 0]))
    edges, owner = edges[order], owner[order]
    same = (edges[1:] == edges[:-1]).all(axis=1)
    return np.stack([owner[:-1][same], owner[1:][same]], axis=1), edges[:-1][same]


def rim_points(corners: np.ndarray) -> np.ndarray:
    """The points on an open edge of the mesh."""
    edges = np.sort(np.concatenate([corners[:, [0, 1]], corners[:, [1, 2]], corners[:, [2, 0]]]), axis=1)
    found, many = np.unique(edges, axis=0, return_counts=True)
    return np.unique(found[many == 1])


def along_the_skin(points: np.ndarray, corners: np.ndarray, start: np.ndarray, far: float) -> np.ndarray:
    """(points,): how far each point lies from the nearest of the points `start`, in cm along the mesh's edges; beyond `far` it
    says `far`. The mesh's edges are short against `far`, so the way along them is the way along the skin within a few mm."""
    edges = np.unique(np.sort(np.concatenate([corners[:, [0, 1]], corners[:, [1, 2]], corners[:, [2, 0]]]), axis=1), axis=0)
    long = np.linalg.norm(points[edges[:, 0]] - points[edges[:, 1]], axis=1)
    reach = np.full(len(points), float(far))
    reach[start] = 0.0
    for _ in range(len(points)):
        nearer = np.minimum(reach[edges[:, 1]] + long, reach[edges[:, 0]]), np.minimum(reach[edges[:, 0]] + long, reach[edges[:, 1]])
        new = reach.copy()
        np.minimum.at(new, edges[:, 0], nearer[0])
        np.minimum.at(new, edges[:, 1], nearer[1])
        if np.array_equal(new, reach):
            break
        reach = new
    return reach


def pieces_of(labels: np.ndarray, pairs: np.ndarray) -> np.ndarray:
    """(triangles,): a number for each piece of triangles that hang together and have one label."""
    piece = np.arange(len(labels))
    joined = pairs[labels[pairs[:, 0]] == labels[pairs[:, 1]]]
    while True:
        low = np.minimum(piece[joined[:, 0]], piece[joined[:, 1]])
        new = piece.copy()
        np.minimum.at(new, joined[:, 0], low)
        np.minimum.at(new, joined[:, 1], low)
        new = new[new]
        if np.array_equal(new, piece):
            return piece
        piece = new


def evened(labels: np.ndarray, corners: np.ndarray, points: np.ndarray, rounds: int = EVENED_ROUNDS) -> tuple:
    """(the labels with every loose piece and every triangle that stands out given to its neighbour, how many triangles changed).

    A LOOSE PIECE is a group of triangles of one label that does not hang together with the largest group of that label: it is
    given to the label it shares the longest edge with. A TRIANGLE STANDS OUT when more of its edge length borders one other
    label than its own: given to that label the line between the two is shorter. Both leave every triangle with one label."""
    labels = labels.copy()
    pairs, edges = beside(corners)
    long = np.linalg.norm(points[edges[:, 0]] - points[edges[:, 1]], axis=1)
    changed = 0
    for _ in range(rounds):
        before = labels.copy()
        piece = pieces_of(labels, pairs)
        size = np.bincount(piece, minlength=len(labels))
        largest = {}
        for number in np.flatnonzero(size):
            label = int(labels[number])
            if label not in largest or size[number] > size[largest[label]]:
                largest[label] = int(number)
        loose = np.array([largest[int(labels[number])] != number for number in piece])
        # how much edge each triangle shares with each label
        many = int(labels.max()) + 1
        shared = np.zeros((len(labels), many))
        np.add.at(shared, (pairs[:, 0], labels[pairs[:, 1]]), long)
        np.add.at(shared, (pairs[:, 1], labels[pairs[:, 0]]), long)
        own = shared[np.arange(len(labels)), labels]
        for number in np.unique(piece[loose]):
            inside = piece == number
            others = shared[inside].sum(axis=0)
            others[int(labels[number])] = 0.0
            if others.max() > 0.0:
                labels[inside] = int(others.argmax())
        other = shared.copy()
        other[np.arange(len(labels)), before] = 0.0
        out = (other.max(axis=1) > own) & (labels == before)
        # one of two neighbours that both stand out moves in a round, or the pair would change places for ever
        blocked = np.zeros(len(labels), bool)
        both = out[pairs[:, 0]] & out[pairs[:, 1]]
        blocked[pairs[both].max(axis=1)] = True
        move = out & ~blocked
        labels[move] = other[move].argmax(axis=1)
        if np.array_equal(labels, before):
            break
        changed += int((labels != before).sum())
    return labels, changed


def places_of(points: np.ndarray, corners: np.ndarray, bones: np.ndarray, shares: np.ndarray, order: list, joints: dict, cuts: dict) -> np.ndarray:
    """(triangles,): the number in PLACES of each triangle of the middle body at rest.

    `points` (n, 3) in cm with the soles at height 0 and the body's left at +X or -X; `corners` (triangles, 3); `bones`, `shares`
    (n, k) and `order` say which bones hold a point; `joints` is {bone: its place (3,)}; `cuts` is CUTS of the sex."""
    middle = points[corners].mean(axis=1)
    high = middle[:, 2]
    place = np.full(len(corners), PLACES.index("Chest"))
    place[high < cuts["chest|trunk"]] = PLACES.index("Trunk")
    place[high < cuts["trunk|hips"]] = PLACES.index("Hips")
    for name, under in (("Thighs", "hips|thighs"), ("Knees", "thighs|knees"), ("Shins", "knees|shins"), ("Feet", "shins|feet")):
        place[high < cuts[under]] = PLACES.index(name)
    side_of = np.zeros(len(corners), np.int64)
    for number, side in enumerate("lr"):
        shoulder, elbow, wrist = (np.asarray(joints[f"{bone}_{side}"], float)[:3] for bone in ("upperarm", "lowerarm", "hand"))
        held = arm_share(bones, shares, order, side)[corners].mean(axis=1)
        far = along_the_arm(middle, shoulder, elbow, wrist)
        long_upper, long_fore = float(np.linalg.norm(elbow - shoulder)), float(np.linalg.norm(wrist - elbow))
        arm = (held >= BY_AN_ARM) & (far >= cuts["shoulder seat"])
        place[arm] = PLACES.index("UpperArms")
        place[arm & (far >= long_upper - cuts["above the elbow"])] = PLACES.index("Forearms")
        place[arm & (far >= long_upper + long_fore - cuts["above the wrist"])] = PLACES.index("Wrists")
        place[arm & (far >= long_upper + long_fore)] = PLACES.index("Hands")
        side_of[arm] = number + 1
    # a leg is the left or the right one by where it stands
    legs = np.isin(place, [PLACES.index(name) for name in LEG_PLACES])
    side_of[legs] = np.where(middle[legs, 0] > 0.0, 1, 2)
    neck = along_the_skin(points, corners, rim_points(corners), 4.0 * NECK_RING_CM)[corners].mean(axis=1) < NECK_RING_CM
    place[neck & (place == PLACES.index("Chest"))] = PLACES.index("Neck")
    # EACH PLACE OF EACH SIDE HANGS TOGETHER and no triangle stands out of it: the left and the right of a place are evened apart
    labels, _ = evened(place * 3 + side_of, corners, points)
    return labels // 3


def nearest_triangles(places: np.ndarray, points: np.ndarray, corners: np.ndarray, tried: int = 24) -> np.ndarray:
    """(n,): the triangle of the mesh each place (n, 3) lies nearest to. The `tried` triangles whose middles are nearest are
    measured exactly, each by the nearest point on it."""
    a, b, c = (points[corners[:, number]] for number in range(3))
    middles = (a + b + c) / 3.0
    found = np.empty(len(places), np.int64)
    for start in range(0, len(places), 512):
        here = places[start:start + 512]
        far = ((here[:, None, :] - middles[None, :, :]) ** 2).sum(axis=2)
        near = np.argpartition(far, min(tried, far.shape[1] - 1), axis=1)[:, :tried]
        best = np.full(len(here), np.inf)
        for column in range(near.shape[1]):
            which = near[:, column]
            off = _off_a_triangle(here, a[which], b[which], c[which])
            better = off < best
            best[better], found[start:start + 512][better] = off[better], which[better]
    return found


def _off_a_triangle(p: np.ndarray, a: np.ndarray, b: np.ndarray, c: np.ndarray) -> np.ndarray:
    """(n,): how far each point p lies from its triangle a, b, c (Ericson, Real-Time Collision Detection, 5.1.5)."""
    ab, ac, ap = b - a, c - a, p - a
    d1, d2 = (ab * ap).sum(1), (ac * ap).sum(1)
    bp = p - b
    d3, d4 = (ab * bp).sum(1), (ac * bp).sum(1)
    cp = p - c
    d5, d6 = (ab * cp).sum(1), (ac * cp).sum(1)
    va, vb, vc = d3 * d6 - d5 * d4, d5 * d2 - d1 * d6, d1 * d4 - d3 * d2
    under = np.maximum(va + vb + vc, 1e-18)
    near = a + ab * (vb / under)[:, None] + ac * (vc / under)[:, None]

    def on_edge(first, way, share):
        return first + way * np.clip(share, 0.0, 1.0)[:, None]

    near = np.where(((vc <= 0) & (d1 >= 0) & (d3 <= 0))[:, None], on_edge(a, ab, d1 / np.maximum(d1 - d3, 1e-18)), near)
    near = np.where(((vb <= 0) & (d2 >= 0) & (d6 <= 0))[:, None], on_edge(a, ac, d2 / np.maximum(d2 - d6, 1e-18)), near)
    near = np.where(((va <= 0) & (d4 - d3 >= 0) & (d5 - d6 >= 0))[:, None], on_edge(b, c - b, (d4 - d3) / np.maximum((d4 - d3) + (d5 - d6), 1e-18)), near)
    near = np.where(((d1 <= 0) & (d2 <= 0))[:, None], a, near)
    near = np.where(((d3 >= 0) & (d4 <= d3))[:, None], b, near)
    near = np.where(((d6 >= 0) & (d5 <= d6))[:, None], c, near)
    return np.linalg.norm(p - near, axis=1)


def places_from_above(points: np.ndarray, corners: np.ndarray, fine_points: np.ndarray, fine_corners: np.ndarray, fine_places: np.ndarray) -> np.ndarray:
    """(triangles,): the place of each triangle of a coarser level: that of the finer level's triangle its middle lies on. Both
    levels are the middle body at rest. A left and a right arm or leg are told apart by the side the middle lies on.

    A NARROW PLACE CAN FALL BETWEEN THE MIDDLES OF A COARSE LEVEL'S TRIANGLES (the Neck's ring and the upper arm's band are narrower
    than a triangle of the coarsest level). A place that came out with fewer pieces than it must have then takes every triangle
    that REACHES into it: one of whose corners, drawn in by NEAR_A_CORNER towards the middle, lies on that place of the finer level.
    """
    middle = points[corners].mean(axis=1)
    place = fine_places[nearest_triangles(middle, fine_points, fine_corners)]
    limbs = [PLACES.index(name) for name in (*ARM_PLACES, *LEG_PLACES)]
    side = np.where(np.isin(place, limbs), np.where(middle[:, 0] > 0.0, 1, 2), 0)
    labels, _ = evened(place * 3 + side, corners, points)
    place = labels // 3
    pairs, _ = beside(corners)
    reach = None
    for number in range(len(PLACES)):
        if len(np.unique(pieces_of(place, pairs)[place == number])) >= (2 if number in limbs else 1):
            continue
        if reach is None:
            drawn_in = points[corners] * (1.0 - NEAR_A_CORNER) + middle[:, None, :] * NEAR_A_CORNER
            reach = fine_places[nearest_triangles(drawn_in.reshape(-1, 3), fine_points, fine_corners)].reshape(-1, 3)
        place[(reach == number).any(axis=1)] = number
    return place


def head_neck(points: np.ndarray, corners: np.ndarray, skin: np.ndarray, neck_01_high: float) -> np.ndarray:
    """(triangles,) of yes or no: which triangles of a head's mesh are its neck, on any level. `skin` says which triangles are the
    head's skin (not eyes, teeth or lashes); `points` are the middle body's head at rest, `neck_01_high` the height of the joint
    neck_01. A triangle is the neck's when ANY corner of it lies under NECK_UP_TO: a coarse level's large triangles then leave no gap under
    that height, and reach past it only where the helm is. What lies as low without hanging together with it, as the mouth's floor, is the head's."""
    own = np.flatnonzero(skin)
    labels, _ = evened((points[corners[own]][:, :, 2].min(axis=1) < neck_01_high + NECK_UP_TO).astype(np.int64), corners[own], points)
    neck = np.zeros(len(corners), bool)
    neck[own] = labels == 1
    return neck


def wrong_with(place: np.ndarray, corners: np.ndarray) -> list:
    """What is not as it must be with a mesh's places, as sentences: every triangle has one place, every place has triangles, and
    a place is one piece on the trunk and two on the limbs."""
    wrong = []
    if len(place) != len(corners):
        wrong.append(f"{len(place)} places for {len(corners)} triangles")
        return wrong
    if place.min() < 0 or place.max() >= len(PLACES):
        wrong.append(f"a triangle has the place {int(place.min())} or {int(place.max())}, which is none of the {len(PLACES)}")
        return wrong
    pairs, _ = beside(corners)
    piece = pieces_of(place, pairs)
    for number, name in enumerate(PLACES):
        pieces = len(np.unique(piece[place == number]))
        wanted = 2 if name in (*ARM_PLACES, *LEG_PLACES) else 1
        if pieces != wanted:
            wrong.append(f"{name} is {pieces} pieces of triangles and not {wanted}")
    return wrong


def cut_lines(place: np.ndarray, corners: np.ndarray, points: np.ndarray) -> dict:
    """{"Chest|Trunk": {"points": the numbers of the points on the line between the two places, "low", "high": the lowest and the
    highest of them in cm, "long": the line's length in cm}}, for every two places that touch. `points` may be any of the five
    bodies, at rest or in a pose: the line is where its points are."""
    pairs, edges = beside(corners)
    first, second = place[pairs[:, 0]], place[pairs[:, 1]]
    found = {}
    for a, b in sorted({(int(min(x, y)), int(max(x, y))) for x, y in zip(first.tolist(), second.tolist(), strict=True) if x != y}):
        on = ((first == a) & (second == b)) | ((first == b) & (second == a))
        numbers = np.unique(edges[on])
        found[f"{PLACES[a]}|{PLACES[b]}"] = {
            "points": numbers, "low": float(points[numbers, 2].min()), "high": float(points[numbers, 2].max()),
            "long": float(np.linalg.norm(points[edges[on, 0]] - points[edges[on, 1]], axis=1).sum())}
    return found


def lines_wrong(lines: dict, cuts: dict) -> list:
    """What is wrong with where the cuts of the trunk and the legs came to lie (`cut_lines`): a line further than LINE_CM from its number."""
    wrong = []
    for name, number in cuts.items():
        if "|" not in name:
            continue
        above, below = (PLACES[[place.lower() for place in PLACES].index(part)] for part in name.split("|"))
        line = lines.get(f"{above}|{below}")
        if line is None:
            wrong.append(f"{above} and {below} do not touch")
        elif line["low"] < number - LINE_CM or line["high"] > number + LINE_CM:
            wrong.append(f"the cut {above}|{below} lies from {line['low']:.1f} to {line['high']:.1f} cm and not within {LINE_CM} of {number}")
    return wrong


def of_a_level(known: list, points: np.ndarray, corners: np.ndarray, bones: np.ndarray, shares: np.ndarray, order: list, joints: dict, cuts: dict) -> np.ndarray:
    """(triangles,): the places of one level of a body, and `known` (the levels found so far, finest first) grown by it. The first
    level is cut by the numbers (`places_of`); a level with the triangles of one before it has that level's places; any other
    takes them from the level before it (`places_from_above`)."""
    same = next((level for level in known if np.array_equal(level["corners"], corners)), None)
    if same is not None:
        return same["place"]
    if not known:
        place = places_of(points, corners, bones, shares, order, joints, cuts)
    else:
        place = places_from_above(points, corners, known[-1]["points"], known[-1]["corners"], known[-1]["place"])
    known.append({"points": points.copy(), "corners": corners.copy(), "place": place})
    return place


def said(place: np.ndarray, points: np.ndarray, corners: np.ndarray, at_corners: list, cuts: dict | None = None) -> dict:
    """What a record holds of a level's places: the triangles of each, where each cut lies, the points the engine will hold, and
    what is wrong (`wrong_with`, and with `cuts` given, which the first level gives, `lines_wrong`)."""
    lines = cut_lines(place, corners, points)
    return {"triangles by place": {name: int((place == number).sum()) for number, name in enumerate(PLACES)},
            "cuts, cm: lowest, highest, length": {name: [round(line["low"], 2), round(line["high"], 2), round(line["long"], 1)] for name, line in lines.items()},
            "points the engine holds": engine_points(place, corners, at_corners),
            "wrong": wrong_with(place, corners) + (lines_wrong(lines, cuts) if cuts else [])}


def engine_points(place: np.ndarray, corners: np.ndarray, at_corners: list) -> dict:
    """How many points the engine holds: it keeps one for every different (point, direction, picture place, ...) at a corner, and
    one more for each further PLACE that corner is used in. `at_corners` is a list of (triangles, 3, k) tables of what a corner
    carries. Answers {"as one place": ..., "in places": ..., "more": ...}."""
    told = np.concatenate([corners.reshape(-1, 1).astype(float), *(np.asarray(table, float).reshape(len(corners) * 3, -1) for table in at_corners)], axis=1)
    one = len(np.unique(np.round(told, 6), axis=0))
    with_place = np.concatenate([np.repeat(place, 3).reshape(-1, 1).astype(float), told], axis=1)
    many = len(np.unique(np.round(with_place, 6), axis=0))
    return {"as one place": one, "in places": many, "more": many - one}
