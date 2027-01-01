"""Mail and wool FOR THE GAME: the light nets of the whole set, cut out of the fine pieces, their places in the pictures, their weights, and the
same nets on the other four bodies of the sex.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_mail_light.py --
    B <bodies' folder> <work folder> <Sex> [tag=_f]

reads `laid_<Sex>_Middle<tag>.npz` and `mail_<Sex>_Middle<tag>.npz`, and writes into `<work folder>/game` what `player_robes_bake.py` writes for the
robes, under the same names: `light_<Sex>.npz` (triangles, places, weights), `light_<Sex>_<which>.npz` (the points on each body), `flat_<Sex>.npz`
(the points the bake lies on).

EVERY PIECE IS A GRID, so its light net is some of its rows and columns (`picked`: those that the rest lies nearest to) and its place in the picture is
a rectangle. What only lies on a piece is left to that piece's pictures: rivets, rolled rims, buckles, the towers, the plates of the belt. A
thing of thickness has its cut edge, and what one can look into or behind has an inside.

ONE FALL, FIVE BODIES. The cloth fell on the middle body alone. The other four get its nets, carried by the skin under them: so the folds are the
same folds on all five, and no slider crumples one into another. What hangs on the skull is carried as one piece.
LAYER UNDER LAYER: where a net lies wholly under another it is pressed in (`pressed`): a light net cuts the corners of a fold, and mail came through wool.
"""

from __future__ import annotations

import dataclasses
import itertools
import pathlib
import re
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_both_sliders as both  # noqa: E402
import player_clothes as pc  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_mail as pm  # noqa: E402
import player_mail_laid as pl  # noqa: E402
import player_robes_bake as bake  # noqa: E402
import player_robes_laid as laid  # noqa: E402
import player_robes_light as light  # noqa: E402
import player_skin_places as skin_places  # noqa: E402

SOFT, SOLID = light.SOFT, light.SOLID
SLOTS = {"CHEST": "Chest", "SHOULDERS": "Shoulders", "HANDS": "Hands", "BELT": "Belt", "PANTS": "Pants", "BOOTS": "Boots", "HEAD": "Head"}
METAL = ("mail", "links", "iron")
#: What has no net of its own: it is in the pictures of what it lies on, {the net: how the names of what lies on it begin} with the piece's number.
LIES_ON = ((r"rivets|lame_rim|lame_edge|cap_tower|bracer_edge|bracer_buckle|hand_edge|shaft_edge|mask_edge|mask_dark|crown_rivets|ankle_buckle|plate\d|fall_edge|tower|buckle_tower|hem_|fall_hem|panel_\w+_hem"), )
#: A net's coarseness: how far in cm its fine piece may stand off it between its rows and columns, and the fewest and most of each.
FINE = {"wool": (0.17, 9, 30), "mail": (0.20, 8, 28), "padding": (0.25, 3, 16), "charcoal": (0.35, 3, 20), "iron": (0.10, 3, 16), "leather": (0.16, 3, 20), "strap": (0.10, 3, 30), "brass": (0.08, 3, 8)}
OWN = {"mask": (0.07, 12, 30), "crown": (0.12, 8, 24), "fall": (0.15, 14, 48), "band": (0.06, 4, 30), "belt": (0.10, 4, 44), "collar": (0.15, 4, 36), "under_": (0.6, 3, 12),
       "trousers_band": (0.5, 2, 28), "mail_under": (0.5, 2, 28), "index": (0.10, 6, 7), "middle": (0.10, 6, 7), "ring": (0.10, 6, 7), "pinky": (0.10, 6, 7), "thumb": (0.10, 6, 7),
       "bracer_strap": (0.08, 2, 20), "shin_strap": (0.08, 2, 22), "ankle": (0.08, 2, 22), "splint": (0.07, 3, 7), "shin": (0.07, 3, 8), "instep": (0.07, 2, 7), "panel_left_wool": (0.5, 4, 12),
       "panel_right_wool": (0.5, 4, 12), "sole": (0.10, 3, 24), "foot": (0.14, 10, 20), "shaft": (0.18, 8, 16), "edge_": (0.2, 3, 20), "glove": (0.14, 6, 16), "bracer": (0.10, 4, 18), "hand_mail": (0.12, 4, 8)}
INSIDE = ("panel_front", "panel_back", "panel_left_wool", "panel_right_wool", "edge_", "pad")           # what is seen from within as well
#: How much of the picture a centimetre gets: what is mostly covered gets less.
SHARE = {"under_": 0.35, "trousers_band": 0.3, "mail_under": 0.4, "collar": 0.6, "panel_left_wool": 0.4, "panel_right_wool": 0.4, "mask": 1.5, "buckle": 1.6, "sole": 0.5, "pad": 0.6}
STIFF = ("lame", "splint", "shin1", "shin-", "instep", "buckle", "belt_tip")
SKULL = ("mask", "crown", "band")
#: The side of each picture while it is baked: twice what the game gets.
SIDES = {("Chest", SOLID): 4096, ("Chest", SOFT): 4096, ("Belt", SOLID): 1024}
MORE = 1.0                       # all of `FINE` at once: larger is lighter


def told_by(table, name, plain):
    """The entry of `table` with the longest beginning that fits `name`."""
    fits = [k for k in table if name.startswith(k)]
    return table[max(fits, key=len)] if fits else plain


def picked(lines, most_off, fewest, most, closed=False):
    """Which of the lines [n, k, 3] of a grid are kept, so that none of the others stands further than `most_off` from the plane between its
    neighbours; the ends always. A closed grid begins and ends with the same line."""
    n = len(lines)
    way = np.concatenate([[0], np.cumsum(np.maximum(np.linalg.norm(np.diff(lines, axis=0), axis=2).mean(1), 1e-6))])
    kept = [0, n - 1] if not closed else [0, n // 3, 2 * n // 3, n - 1]
    while len(kept) < min(most, n):
        worst, at = 0.0, None
        for a, b in zip(kept[:-1], kept[1:], strict=True):
            if b - a < 2:
                continue
            t = ((way[a + 1:b] - way[a]) / (way[b] - way[a]))[:, None, None]
            off = np.linalg.norm(lines[a + 1:b] - lines[a] * (1 - t) - lines[b] * t, axis=2)
            off = np.sqrt((off ** 2).mean(1)) + 0.5 * off.max(1)
            k = int(off.argmax())
            value = off[k] + (1e-3 * (b - a) / n)
            if len(kept) < fewest:                               # until there are enough of them, the longest stretch counts as well
                value += (way[b] - way[a]) / way[-1]
                k = k if off[k] > most_off else (b - a) // 2 - 1
            if value > worst:
                worst, at = value, a + 1 + k
        if at is None or (len(kept) >= fewest and worst < 1.5 * most_off):
            break
        kept = sorted([*kept, at])
    return np.array(kept)


@dataclasses.dataclass
class Piece:
    name: str
    grid: np.ndarray             # numbers of the fine piece's points, a closed one's first column again at its end
    closed: bool


def grid_of(name, part, told, pants):
    """The fine piece's grids: [(name of the rectangle, numbers)]. The coat and the trousers are several that share their points."""
    count = len(part["points"])
    if name == "mail":
        half, around, ring = told["coat_front"].shape[1] // 2, told["coat_ring"].shape[1], told["coat_ring"]
        quarter = around // 4
        out = {"front": laid.trunk(told), "back": laid.back_of(told), "side_left": ring[:, half: 2 * quarter - half + 1], "side_right": ring[:, 2 * quarter + half: around - half + 1]}
        return out | {f"sleeve_{s}": np.column_stack([told[f"coat_sleeve_{s}"], told[f"coat_sleeve_{s}"][:, 0]]) for s in ("left", "right")}
    if name == "trousers":
        return {k: np.column_stack([pants[f"trousers_{k}"], pants[f"trousers_{k}"][:, 0]]) for k in ("ring", "left", "right")}
    if name.startswith("foot"):                                  # a grid between two points that close its ends
        first = sorted(int(k) for k in part["faces"][0])          # [1, 2, 73, 74]: the heel's point is 0, the toe's the last, rings of 72 between them
        n = np.arange(1, count - 1).reshape(-1, first[2] - first[0])
        n = np.vstack([np.full((1, n.shape[1]), 0), n, np.full((1, n.shape[1]), count - 1)])
        return {name: np.column_stack([n, n[:, 0]])}
    rows, columns, closed = light.shape_of(part["points"], part["faces"])
    n = np.arange(rows * columns).reshape(rows, columns)
    return {name: np.column_stack([n, n[:, 0]]) if closed else n}


def net_of(name, part, told, pants, fine):
    """The light net of one fine piece, and which fine point each of its points is (-1: an inside's)."""
    points, kind, thick = np.asarray(part["points"], float), str(part["kind"]), float(part["thick"])
    off, few, many = told_by(OWN, name, FINE[kind])
    grids = grid_of(name, part, told, pants)
    even = points
    if kind in ("mail", "wool", "charcoal") and name not in ("crown", "fall"):           # no single fold's top is taken for the cloth's middle
        for _ in range(2):
            even = even + 0.5 * (pc.evened(even, part["faces"], np.ones(len(even)), 1) - even)
    cut = {}
    if name == "mail":                                         # the nets of the trunk share their rims, so they share their rows and columns
        rows, around = picked(even[grids["side_left"]], 0.6 * off, 10, 13), 3
        up = np.unique(np.concatenate([rows, len(told["coat_ring"]) - 1 + picked(even[told["coat_front"]], 0.6 * off, 10, 13)]))
        cut = {k: even_cut(grids[k], up if k in ("front", "back") else rows, around) for k in ("front", "back", "side_left", "side_right")}
        cut |= {k: grids[k][np.ix_(picked(even[grids[k]], 0.6 * off, 20, 24), np.unique(np.append(np.arange(0, 64, 3), 64)))] for k in ("sleeve_left", "sleeve_right")}
    elif name == "trousers":
        cut = {"ring": grids["ring"][np.ix_(np.unique(np.append(np.arange(0, 37, 9), 36)), np.arange(0, 225, 7))]}
        for k in ("left", "right"):
            around = np.append(np.arange(0, 140, 5), 140)
            high = [r for r in range(129) if points[grids[k][r]][:, 2].max() > pl.BOOT_TOP - 7.0]
            cut[k] = grids[k][np.ix_(np.unique(np.concatenate([high[::5], [high[0], high[-1]]])), around)]
    else:
        for k, g in grids.items():
            closed = bool((g[:, 0] == g[:, -1]).all())
            rows = picked(even[g], off * MORE, min(few, len(g)), many)
            columns = picked(even[g].transpose(1, 0, 2), off * MORE, min(few, g.shape[1]), many, closed)
            cut[k] = g[np.ix_(rows, columns)]
    own = np.unique(np.concatenate([g.ravel() for g in cut.values()]))
    number = np.full(len(points), -1)
    number[own] = np.arange(len(own))
    share = told_by(SHARE, name, 1.0)
    charts, at, source = [light.Chart(k, number[g], share) for k, g in cut.items()], [even[own]], [own]
    looks = pb.normals_of(points, part["faces"])
    count = len(own)
    if thick and name not in ("mail", "trousers", "crown", "fall", "hand_mail1", "hand_mail-1", "trousers_band", "mail_under_the_belt", "panel_left", "panel_right") and not name.startswith(("under_", "index", "middle", "ring", "pinky", "thumb", "glove", "foot")):
        g = next(iter(cut.values()))
        closed = bool((g[:, 0] == g[:, -1]).all())
        inner = even[g] - looks[g] * thick
        n = np.arange(g.size).reshape(g.shape) + count
        if closed:
            n[:, -1] = n[:, 0]
        inside = name.startswith(INSIDE)
        at.append(inner.reshape(-1, 3))
        source.append(g.ravel())
        count += g.size
        if inside:
            charts.append(light.Chart(f"{name}_inside", n[:, ::-1], 0.35 * share))
        outer = number[g]
        if closed:
            charts += [light.Chart(f"{name}_low_edge", np.stack([outer[0], n[0]], 1), 0.6 * share), light.Chart(f"{name}_high_edge", np.stack([outer[-1], n[-1]], 1), 0.6 * share)]
        else:
            rim = lambda a: np.concatenate([a[:, 0], a[-1, 1:-1], a[::-1, -1], a[0, -2::-1]])  # noqa: E731
            charts.append(light.Chart(f"{name}_edge", np.stack([rim(outer), rim(n)], 1), 0.6 * share))
    hem = {"mail": ("sleeve_left", "sleeve_right"), "panel_left": ("panel_left",), "panel_right": ("panel_right",), "fall": ("fall",)}.get(name, ())
    for k in hem:                                              # the last rows of rings hang below the cloth's own rim: a strip of their pictures
        g = cut[k]
        low = g[-1] if even[g[-1]][:, 2].mean() < even[g[0]][:, 2].mean() else g[0]
        before = g[-2] if low is g[-1] else g[1]
        way = laid.unit(even[low] - even[before])
        n = np.arange(len(low)) + count
        if low[0] == low[-1]:
            n[-1] = n[0]
        at.append(even[low] + way * 1.05 + laid.unit(looks[low]) * 0.1)
        source.append(low)
        count += len(low)
        charts.append(light.Chart(f"{k}_hem", np.stack([number[low], n], 0), share))
    slot = SLOTS[str(part["slot"])]
    net = light.Net(name, slot, SOLID if kind in METAL or name in ("buckle",) else SOFT, np.vstack(at), charts, tuple(fine), np.concatenate(source))
    return net


def parted(net, most_cm=46.0):
    """The net with its long rectangles cut into shorter ones that share their points: a strip as long as a belt would set the measure of a whole picture."""
    charts = []
    for chart in net.charts:
        g, share = chart.grid, chart.share
        for axis in (1, 0):
            p = net.points[g]
            long = np.percentile(np.linalg.norm(np.diff(p, axis=axis), axis=2).sum(axis), 80)
            pieces = int(min(np.ceil(long / most_cm), g.shape[axis] - 1))
            if pieces > 1:
                at = np.unique(np.round(np.linspace(0, g.shape[axis] - 1, pieces + 1)).astype(int))
                rest = [np.take(g, np.arange(a, b + 1), axis) for a, b in zip(at[:-1], at[1:], strict=True)]
                end = next((e for e in ("_inside", "_edge") if chart.name.endswith(e)), "")
                charts += [light.Chart(f"{chart.name.removesuffix(end)}_part{k}{end}", own, share) for k, own in enumerate(rest)]
                break
        else:
            charts.append(chart)
    net.charts = charts
    return net


def facing_out(net, corners, which, fine):
    """`corners` with each rectangle turned the way the fine surface looks, and which were turned. An inside looks the other way, a cut edge from the
    surface's own middle line outwards: the way its two rims do not say, the nearest outer points do."""
    points, looks = fine
    corners, turned = corners.copy(), np.zeros(len(corners), bool)
    p = net.points[corners]
    way, middle = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), p.mean(1)
    outer = np.unique(np.concatenate([c.grid.ravel() for c in net.charts if not c.name.endswith(("_inside", "_edge"))]))
    body = net.points[outer]
    for k, chart in enumerate(net.charts):
        own = np.flatnonzero(which == k)
        some = own[:: max(1, len(own) // 120)]
        if chart.name.endswith("_edge"):                         # away from the piece beside it
            out = np.array([(q - body[np.argsort(((body - q) ** 2).sum(1))[:max(6, len(body) // 8)]]).mean(0) for q in middle[some]])
        else:
            out = looks[[((points - q) ** 2).sum(1).argmin() for q in middle[some]]] * (-1 if chart.name.endswith("_inside") else 1)
        if len(own) and (laid.unit(way[some] + 1e-12) * laid.unit(out + 1e-12)).sum() < 0:
            corners[own] = corners[own][:, ::-1]
            turned[own] = True
    return corners, turned


def middle_of(name, points):
    """Of a kilt's panel the body's middle line, of a shoulder's pad a place under it in the shoulder."""
    return np.zeros(3) if name.startswith("panel") else np.append(points[:, :2].mean(0) * 0.55, points[:, 2].mean() - 8.0)


def looking_out(net, fine):
    """The faces of a net without its cut edges, every one turned the way the cloth looks out, an inside's too: the way a place of it goes when it is pressed in."""
    corners, which, _ = light.corners_of(net)
    corners, _ = facing_out(net, corners, which, fine)
    for k, chart in enumerate(net.charts):
        if chart.name.endswith("_inside"):
            corners[which == k] = corners[which == k][:, ::-1]
        own = which == k
        if net.name.startswith(("panel", "pad")):                # two sides close together, the nearest fine place says either: away from the limb's middle is out
            p = net.points[corners[own]]
            away = (p.mean(1) - middle_of(net.name, net.points)) * ((1, 1, 0) if net.name.startswith("panel") else (1, 1, 1))
            if (np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]) * away).sum() < 0:
                corners[own] = corners[own][:, ::-1]
    return corners[np.isin(which, [k for k, c in enumerate(net.charts) if not c.name.endswith("_edge")])]


def even_cut(grid, rows, step):
    columns = np.unique(np.append(np.arange(0, grid.shape[1], step), grid.shape[1] - 1))
    return grid[np.ix_(rows, columns)]


def what_lies_on(parts):
    """{a net: the fine pieces its pictures are taken from}."""
    bare = [n for n, p in parts.items() if not re.search(LIES_ON[0], n) and str(p["kind"]) != "void"]
    out = {n: [n] for n in bare}
    for n in parts:
        if n in out:
            continue
        number = re.search(r"(-?1)(\d?)(\d?)", n)
        side, k = (number.group(1), number.group(2)) if number else ("", "")
        home = ("stripe_front" if n == "tower" else "buckle" if n == "buckle_tower" else "belt" if re.match(r"plate\d", n) else "crown_rib" if n == "crown_rivets" else f"ankle{side}" if n.startswith("ankle_b")
                else "mask" if n.startswith("mask") else "fall" if n.startswith("fall") else "mail" if n.startswith("hem_") else n[:-4] if n.startswith("panel") else f"lame{side}0" if n.startswith("cap_tower")
                else f"{n.split('_')[0]}{side}{k}" if n.startswith(("lame_", "splint_", "shin_")) else f"bracer_strap{side}{k}" if n.startswith("bracer_buckle") else f"bracer{side}" if n.startswith("bracer_edge")
                else f"hand_mail{side}" if n.startswith("hand_edge") else f"shaft{side}" if n.startswith("shaft_edge") else None)
        if home not in out:
            raise ValueError(f"{n} lies on nothing: {home}")
        out[home].append(n)
    return out


def weights_near(points, skin, held, many=12, soft=2.0):
    """What the nearest places of the skin are held by, evened."""
    out = np.zeros((len(points), held.shape[1]), np.float32)
    for rows in np.array_split(np.arange(len(points)), len(points) // 300 + 1):
        far = np.sqrt(((points[rows, None] - skin[None]) ** 2).sum(2))
        near = np.argpartition(far, many, axis=1)[:, :many]
        d = np.take_along_axis(far, near, 1)
        share = np.exp(-(d ** 2 - d.min(1, keepdims=True) ** 2) / (2 * soft ** 2))
        out[rows] = (held[near] * (share / share.sum(1, keepdims=True))[..., None]).sum(1)
    return out


SHARED = 4.0                     # cm beside the middle: so far a front or back panel belongs to both thighs
WITH_THEM = (12.0, 26.0)         # cm under the belt: from here to there a panel stops going with the trousers and goes with its thigh alone


def weights_of(net, body, under=None):
    """[points, bones]: a cloth by the skin under it, a plate by one place, a panel by the thighs under it, a helm by the head. `under`: the trousers' net, for the panels."""
    p, smooth, row = net.points, pc.smooth, {b: i for i, b in enumerate(body.bones)}
    limb = {"Hands": body.arm > 0.5, "Boots": body.corners[:, 2] < 60, "Pants": body.arm < 0.3, "Belt": body.arm < 0.3, "Head": body.corners[:, 2] > 130}.get(net.slot, np.ones(len(body.corners), bool))
    skin, held = body.corners[limb], body.weights[limb]
    if net.slot in ("Hands", "Boots", "Shoulders"):
        side = np.sign(skin[:, 0]) == np.sign(p[:, 0].mean())
        skin, held = skin[side], held[side]
    belt = pm.BELT_AT[body.sex]
    w = weights_near(p, skin, held, 24 if net.name.startswith(("stripe", "mail", "pad")) else 12, 2.6 if net.slot in ("Chest", "Shoulders") else 1.6)
    if net.name.startswith(STIFF):
        return np.repeat(w.mean(0, keepdims=True), len(p), 0)
    alone = np.zeros(len(row))
    alone[row["head"]] = 1
    if net.slot == "Head":
        on = smooth(p[:, 2], body.at["head"][2] - 7.0, body.at["head"][2] + 1.5)[:, None] if net.name == "fall" else 1.0
        return w * (1 - on) + alone * on
    waist = np.zeros(len(row))
    near_belt = (np.abs(skin[:, 2] - belt) < 3) if net.slot in ("Belt", "Pants") else (np.abs(body.corners[:, 2] - belt) < 3) & (body.arm < 0.3)
    waist = (held if net.slot in ("Belt", "Pants") else body.weights)[near_belt].mean(0)
    if net.slot == "Belt":
        return np.repeat(waist[None], len(p), 0)
    if net.slot == "Pants":
        if net.name.startswith("panel"):                          # it hangs from the belt and is pushed by the thighs: each of them its own half, in the middle both
            down, across = smooth(belt - p[:, 2], 3.0, 17.0)[:, None] * 0.95, smooth(p[:, 0], -SHARED, SHARED)[:, None]
            # A RAISED THIGH LIFTS IT FROM THE HIP ON: as much as it lifts the skin there, from close under the belt (a thigh came 5 cm through the wool)
            thighs = [i for b, i in row.items() if b.startswith("thigh")]
            down = np.maximum(down, np.minimum(1.15 * w[:, thighs].sum(1), 1.0)[:, None] * smooth(belt - p[:, 2], 1.5, 6.0)[:, None])
            leg = np.zeros((2, len(row)))
            leg[0, row["thigh_l"]] = leg[1, row["thigh_r"]] = 1
            w = waist * (1 - down) + down * (leg[0] * across + leg[1] * (1 - across))
            # AT THE HIP'S FOLD IT GOES WITH THE TROUSERS UNDER IT, point for point: turned more than they are it sinks into them, turned less they come through it
            if under is not None:
                with_them = 1 - smooth(belt - p[:, 2], *WITH_THEM)[:, None]
                w = w * (1 - with_them) + weights_near(p, under.points, weights_of(under, body), 12, 1.6) * with_them
            return w
        on = smooth(p[:, 2], belt - 10.0, belt - 1.0)[:, None]
        return w * (1 - on) + waist * on
    if net.slot == "Chest" and not net.name.startswith(("under_", "edge_")):
        sleeve = np.zeros(len(p), bool)
        sleeve[[i for c in net.charts if c.name.startswith("sleeve") for i in c.grid.ravel()]] = True
        sleeve[[i for c in net.charts if not c.name.startswith("sleeve") for i in c.grid.ravel()]] = False
        on = (1 - smooth(p[:, 2], belt + 3.0, belt + 14.0))[:, None] * ~sleeve[:, None]           # a hanging sleeve is not held by the belt beside it
        w = w * (1 - on) + waist * on
        for side in (-1, 1):                                      # and by its own arm alone, from a hand under the armpit on
            own, arm = sleeve & (np.sign(p[:, 0]) == side), (body.arm > 0.5) & (np.sign(body.corners[:, 0]) == side)
            if own.any():
                on = smooth(p[own][:, 2].max() - p[own][:, 2], 14.0, 22.0)[:, None]
                w[own] = w[own] * (1 - on) + weights_near(p[own], body.corners[arm], body.weights[arm], 24, 2.6) * on
    if net.name.startswith(("under_", "edge_")):
        arm = (body.arm > 0.5) & (np.sign(body.corners[:, 0]) == np.sign(p[:, 0].mean()))
        w = weights_near(p, body.corners[arm], body.weights[arm], 24, 2.6)
    return w


PANELS = ("panel_front", "panel_back", "panel_left", "panel_right")
HIDDEN = (7.0, 13.0)             # cm from a panel: so near the trousers go with it, so far with the leg alone


def with_the_panels(points, held, panels):
    """The trousers' weights where a panel hangs over them: the panel's own, so that the two move alike and cross in no movement (a raised
    thigh came through the wool). Nobody sees them there; clear of every panel they go with the leg. `panels`: each one's points and weights."""
    at, by = np.vstack([p for p, _ in panels]), np.vstack([w for _, w in panels])
    far = np.concatenate([np.sqrt(((points[rows, None] - at[None]) ** 2).sum(2)).min(1) for rows in np.array_split(np.arange(len(points)), len(points) // 300 + 1)])
    on = 1 - pc.smooth(far, *HIDDEN)[:, None]
    return held * (1 - on) + weights_near(points, at, by, 6, 0.8) * on


def pressed(nets, pairs, ways, reach=2.6):
    """Presses each net in under what covers it: a point with the other net before it, less than `ROOM` says away or even behind it, goes back. `pairs`: (how
    the lower one's name begins, how the upper ones' begin). Only the middle of what is covered moves: the other's rim is asked `step` further
    (1 cm; the mail at the band, which is narrow, less), and no net goes deeper than `MOST_IN` (a shoe is thin: its toes went flat). `ways`:
    every net's faces as `looking_out` has them (the woman's trousers were drawn the other way, and came through the panels)."""
    from mathutils.bvhtree import BVHTree

    went = {}
    for low, high in pairs:
        deepest, wide = told_by(MOST_IN, low, (1.6, 1.0))
        least = ROOM.get((low, high[0]), 0.30)
        for net in [n for n in nets if n.name.startswith(low)]:
            over = [n for n in nets if n is not net and n.name.startswith(high)]
            points, corners, start = [], [], 0
            for n in over:
                outer = [k for k, c in enumerate(n.charts) if not c.name.endswith(("_inside", "_edge"))]
                own, which, _ = light.corners_of(n)
                corners.append(own[np.isin(which, outer)] + start)
                points.append(n.points)
                start += len(n.points)
            if not over:
                continue
            tree = BVHTree.FromPolygons(np.vstack(points).tolist(), np.vstack(corners).tolist())
            own = ways[net.name]
            looks = both.normals_of(net.points, own)
            out = np.array([np.zeros(3)] * len(net.points))
            far = np.zeros(len(net.points))
            for i, (p, n) in enumerate(zip(net.points, looks, strict=True)):
                if not n.any():
                    continue
                side = laid.unit(np.cross(n, (0, 0, 1.0)) + 1e-6)
                up = np.cross(side, n)
                hits = []
                for step in (0 * n, side, -side, up, -up):
                    hit = tree.ray_cast((p + wide * step - n * reach).tolist(), n.tolist(), 2 * reach)[3]
                    hits.append(None if hit is None else hit - reach)          # how far before the point the other lies
                if all(h is not None and h > -0.9 for h in hits):
                    far[i] = max(0.0, least - min(hits))
                    out[i] = -n
            if far.any():
                far, out = np.minimum(far, deepest), np.where(out.any(1)[:, None], out, -looks)
                edges = np.unique(np.sort(np.vstack([own[:, [0, 1]], own[:, [1, 2]], own[:, [2, 0]]]), 1), axis=0)
                many = np.maximum(np.bincount(edges.ravel(), minlength=len(far)), 1)
                for _ in range(3):                               # no dent of a single point: its neighbours go some of the way with it
                    beside = (np.bincount(edges[:, 0], far[edges[:, 1]], len(far)) + np.bincount(edges[:, 1], far[edges[:, 0]], len(far))) / many
                    far = 0.5 * far + 0.5 * beside
                net.points = net.points + out * far[:, None]
                went[net.name] = round(float(far.max()), 2)
    return went


MOST_IN = {"trousers": (2.4, 1.0), "foot": (0.35, 1.0), "glove": (0.35, 1.0), "fall": (1.6, 0.35)}         # (how deep at most, how far inside the upper one's rim), cm
#: How far under the other a net lies, cm, where the two bend: mail under its wool, trousers under the panels; everywhere else 0.3.
ROOM = {("mail", "stripe_"): 1.2, ("trousers", "panel_"): 2.0, ("panel_left_wool", "panel_left"): 0.9, ("panel_right_wool", "panel_right"): 0.9, ("pad", "lame"): 0.8}
#: What lies under what, from the outside in.
UNDER = (("mail", ("stripe_", "lame", "pad")), ("stripe_", ("lame", "pad")), ("pad", ("lame",)), ("panel_left_wool", ("panel_left",)), ("panel_right_wool", ("panel_right",)), ("trousers", ("panel_", "shaft")), ("bracer1", ("splint", "bracer_strap")),
         ("bracer-1", ("splint", "bracer_strap")), ("splint", ("bracer_strap",)), ("shaft", ("shin", "shin_strap", "ankle")), ("shin1", ("shin_strap",)), ("shin-1", ("shin_strap",)), ("foot", ("instep", "shaft", "ankle")), ("crown", ("crown_rib", "band")), ("glove", ("hand_mail", "bracer")), ("fall", ("band", "mask")), ("collar", ("mail", "stripe_")))


def carried_to(nets, body, end, faces, skulls):
    """The nets' points on another body of the sex, moved as the skin under them is. THE HELM GROWS WITH THE OUTERMOST OF ALL FACES (`skulls`: that head on both
    bodies, `player_mail_laid.headed`): moved as one piece it let the chin of a heavy, muscular face 1.5 cm through the mask."""
    out, head = {}, slice(body.of_body, None)
    helm = [n for n in nets if n.slot == "Head"]
    own = faces[(faces >= body.of_body).all(1)] - body.of_body
    grown = both.following({both.MIDDLE: np.vstack([n.points for n in helm])}, {both.MIDDLE: skulls[0][head]}, {both.MIDDLE: skulls[1][head]}, own, full=12.0, soft=3.0)[both.MIDDLE]
    grown = dict(zip([n.name for n in helm], np.split(grown, np.cumsum([len(n.points) for n in helm])[:-1]), strict=True))
    for soft, some in ((2.4, [n for n in nets if not n.name.startswith(("panel", "belt", "buckle"))]), (6.0, [n for n in nets if n.name.startswith(("panel", "belt", "buckle"))])):
        mask = (body.arm < 0.3) if soft > 3 else np.ones(len(body.corners), bool)
        own = faces[mask[faces].all(1)]
        kept, own = np.unique(own, return_inverse=True)
        moved = both.following({both.MIDDLE: np.vstack([n.points for n in some])}, {both.MIDDLE: body.corners[kept]}, {both.MIDDLE: end.corners[kept]}, own.reshape(-1, faces.shape[1]), full=24.0, soft=soft)[both.MIDDLE]
        for n, points in zip(some, np.split(moved, np.cumsum([len(n.points) for n in some])[:-1]), strict=True):
            out[n.name] = points
    for n in nets:
        if n.slot == "Head":
            on = pc.smooth(n.points[:, 2], body.at["head"][2] - 6.0, body.at["head"][2] + 1.0)[:, None] if n.name == "fall" else 1.0
            out[n.name] = out[n.name] * (1 - on) + grown[n.name] * on
        elif n.name.startswith(STIFF):                           # a plate stays the plate it is: turned a little and moved, never bent
            a, b = n.points.mean(0), out[n.name].mean(0)
            u, _, v = np.linalg.svd((n.points - a).T @ (out[n.name] - b))
            turn = u @ np.diag([1, 1, np.sign(np.linalg.det(u @ v))]) @ v
            larger = np.linalg.norm(out[n.name] - b) / max(np.linalg.norm(n.points - a), 1e-6)
            out[n.name] = (n.points - a) @ turn * larger + b
    return out


#: What only lines another net and is seen from below or at its rim, and what it lines; and the trousers, where a panel hangs close.
LININGS = (("trousers", ("panel_front", "panel_back")), ("trousers_band", ("panel_front", "panel_back")), ("panel_left_wool", ("panel_left",)), ("panel_right_wool", ("panel_right",)), ("pad1", ("lame1",)), ("pad-1", ("lame-1",)))


def unfolded(points, corners, rounds=16, most=3.5):
    """The points of a net with every place evened out where a face lies turned over against the faces round it (a lining pinched in a deep fold),
    none further than `most`, cm."""
    given, points = points, points.copy()
    edges = np.unique(np.sort(np.vstack([corners[:, [0, 1]], corners[:, [1, 2]], corners[:, [2, 0]]]), 1), axis=0)
    for _ in range(rounds):
        looks = both.normals_of(points, corners)
        own = np.cross(points[corners[:, 1]] - points[corners[:, 0]], points[corners[:, 2]] - points[corners[:, 0]])
        over = (own * looks[corners].mean(1)).sum(1) < -0.3 * np.linalg.norm(own, axis=1) * np.linalg.norm(looks[corners].mean(1), axis=1)
        if not over.any():
            break
        moved = np.unique(corners[over])
        total, many = np.zeros_like(points), np.zeros(len(points))
        for a, b in ((0, 1), (1, 0)):
            np.add.at(total, edges[:, a], points[edges[:, b]])
            np.add.at(many, edges[:, a], 1)
        points[moved] = 0.5 * points[moved] + 0.5 * (total[moved] / many[moved, None])
    went = points - given
    return given + went * np.minimum(1.0, most / np.maximum(np.linalg.norm(went, axis=1, keepdims=True), 1e-9))


def linings_in(nets, points, ways, room=0.3, reach=3.0, rounds=12, parts=5):
    """Draws each of the `LININGS` in until no place of its faces, asked in `parts` steps along each side, stands out of what it lines: `pressed` asks its points
    alone, and the few wide faces of a lining cut through the folds and the curve of what lies over it. Answers the worst before and after, cm."""
    from mathutils.bvhtree import BVHTree

    by_name, told = {n.name: n for n in nets}, []
    shares = np.array([(a, b, parts - a - b) for a in range(parts + 1) for b in range(parts + 1 - a)]) / parts
    for low, high in LININGS:
        over = [n for n in nets if n.name.startswith(high) and n.name != low]
        start = np.cumsum([0] + [len(n.points) for n in over])
        tree = BVHTree.FromPolygons(np.vstack([points[n.name] for n in over]).tolist(), np.vstack([light.corners_of(n)[0] + k for n, k in zip(over, start, strict=False)]).tolist())
        net = by_name[low]
        p, own, centre = unfolded(points[low], light.corners_of(net)[0]), ways[low], None
        if low.startswith(("panel", "pad")):     # a cloth with two sides close together: the nearest fine place says either, away from the limb's middle is out
            own, which, _ = light.corners_of(net)
            own = own[np.isin(which, [k for k, c in enumerate(net.charts) if not c.name.endswith(("_inside", "_edge"))])]
            centre = middle_of(low, points[low])
        worst = []
        for turn in range(rounds + 1):
            looks = both.normals_of(p, own)
            if centre is not None:
                looks *= np.sign(((p - centre) * looks * ((1, 1, 0) if low.startswith("panel") else (1, 1, 1))).sum(1))[:, None]
            at, way = np.einsum("sk,fkd->fsd", shares, p[own]), np.einsum("sk,fkd->fsd", shares, looks[own])
            step, most = np.zeros(len(p)), 0.0
            for f in range(len(own)):
                for s, share in enumerate(shares):
                    n = way[f, s] / max(np.linalg.norm(way[f, s]), 1e-9)
                    before = tree.ray_cast((at[f, s] - reach * n).tolist(), n.tolist(), reach + 0.1)[3]
                    after = tree.ray_cast((at[f, s] + 0.1 * n).tolist(), n.tolist(), reach)[0]
                    if before is not None and after is None:
                        most = max(most, reach - before)
                        step[own[f]] = np.maximum(step[own[f]], (reach - before + room) * (share > 0.15))
            worst.append(most)
            if most <= 0 or turn == rounds:
                break
            p = p - looks * (0.8 * step)[:, None]
        points[low] = p
        told.append((low, round(worst[0], 2), round(worst[-1], 2)))
    return told


def over_every_face(nets, points, body, heads, which, room=0.45, soft=1.6, rounds=12):
    """Pushes the helm's nets out where the drawn part of any face stands through them (jaw and chin; `heads`: every face as points of this body's head),
    all of them in one smooth field, so that mail stays under its mask. Answers the worst before and after, cm."""
    from mathutils.bvhtree import BVHTree

    helm = [n for n in nets if n.slot == "Head"]
    start = np.cumsum([0] + [len(n.points) for n in helm])
    corners = np.vstack([light.corners_of(n)[0] + k for n, k in zip(helm, start, strict=False)])
    head = body.faces.max(1) >= body.of_body
    own = body.faces[head]
    drawn = own[skin_places.head_neck(body.corners, own, np.ones(len(own), bool), float(body.at["neck_01"][2]))]
    drawn = np.unique(drawn[drawn >= body.of_body]) - body.of_body
    own = body.faces[(body.faces >= body.of_body).all(1)] - body.of_body
    faces = [heads[k].astype(float) for k in heads if k.endswith(f"_{which}")]
    looks = [pb.normals_of(face, own) for face in faces]
    told = []
    for turn in range(rounds + 1):
        p = np.vstack([points[n.name] for n in helm])
        tree = BVHTree.FromPolygons(p.tolist(), corners.tolist())
        at, step = [], []
        for face, look in zip(faces, looks, strict=True):
            for i in drawn[face[drawn, 2] > body.at["neck_01"][2] - 1]:
                q, n = face[i], look[i]
                if tree.ray_cast((q + 0.02 * n).tolist(), n.tolist(), 9.0)[0] is not None:
                    continue
                far = tree.ray_cast((q - 0.02 * n).tolist(), (-n).tolist(), 2.5)[3]
                if far is not None:
                    at.append(q)
                    step.append(n * (far + room))
        told.append(max((float(np.linalg.norm(s)) - room for s in step), default=0.0))
        if not at or turn == rounds:
            break
        at, step = np.array(at), np.array(step)
        d = np.sqrt(((p[:, None] - at[None]) ** 2).sum(2))
        share = np.exp(-(d ** 2) / (2 * soft ** 2))
        most = np.exp(-np.maximum(d.min(1) - 0.8, 0) ** 2 / (2 * soft ** 2))[:, None]
        p = p + most * (share @ step) / np.maximum(share.sum(1), 1e-9)[:, None]
        for n, own_points in zip(helm, np.split(p, start[1:-1]), strict=True):
            points[n.name] = own_points
    return told[0], told[-1]


def main(words):
    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, sex = (w for w in words if "=" not in w)
    work, tag = pathlib.Path(work), options.get("tag", "_f")
    to = work / "game"
    to.mkdir(exist_ok=True)
    parts, told = pl.parts_of(work / f"laid_{sex}_Middle{tag}.npz"), np.load(work / f"mail_{sex}_Middle{tag}.npz")
    pants = np.load(pathlib.Path(options.get("robes", "C:/gr1_shots/w")) / f"robe_{sex}_Middle_m.npz")
    body = pb.body_now(pathlib.Path(bodies), sex, "Middle")
    fine = what_lies_on(parts)
    nets = [parted(net_of(name, parts[name], told, pants, own)) for name, own in fine.items()]
    bake.SIDES = SIDES
    sets, flat = bake.sets_of(nets), [dataclasses.replace(n, points=n.points.copy()) for n in nets]
    fine_of = {n.name: (np.vstack([np.asarray(parts[k]["points"]) for k in n.fine[:1]]), np.vstack([pb.normals_of(np.asarray(parts[k]["points"], float), parts[k]["faces"]) for k in n.fine[:1]])) for n in flat}
    ways = {n.name: looking_out(n, fine_of[n.name]) for n in flat}
    print("## pressed in:", pressed(nets, UNDER, ways), flush=True)
    np.savez_compressed(to / f"flat_{sex}.npz", **{n.name: n.points.astype(np.float32) for n in flat})
    every = np.load(to / f"heads_{sex}.npz")
    points = {n.name: n.points for n in nets}
    print(f"## {sex} Middle: the faces stood out of the helm {' cm, now '.join(f'{v:.2f}' for v in over_every_face(nets, points, body, every, 'Middle'))} cm", flush=True)
    print(f"## {sex} Middle: linings drawn in (cm out before, now): {linings_in(nets, points, ways)}", flush=True)
    for net in nets:
        net.points = points[net.name]
    np.savez_compressed(to / f"light_{sex}_Middle.npz", **{n.name: n.points.astype(np.float32) for n in nets})
    kept, total, trousers = {}, {}, next(n for n in flat if n.name == "trousers")
    held = [weights_of(net, body, trousers) for net in flat]
    panels = [(net.points, w) for net, w in zip(flat, held, strict=True) if net.name in PANELS]
    held = [with_the_panels(net.points, w, panels) if net.name.startswith("trousers") else w for net, w in zip(flat, held, strict=True)]
    for k, net in enumerate(nets):
        corners, which, places = light.corners_of(flat[k])
        corners, turned = facing_out(flat[k], corners, which, fine_of[net.name])
        places[turned] = places[turned][:, ::-1]
        _, rects, side = sets[net.slot, net.material]
        kept |= {f"{net.name}/corners": corners, f"{net.name}/uv": bake.places_of(flat[k], k, rects, side, which, places).astype(np.float32),
                 f"{net.name}/weights": fewest(held[k]).astype(np.float32), f"{net.name}/slot": np.array([net.slot, net.material]), f"{net.name}/fine": np.array(net.fine)}
        total.setdefault(net.slot, {})[net.name] = len(corners)
    np.savez_compressed(to / f"light_{sex}.npz", names=np.array([n.name for n in nets]), bones=np.array(body.bones), **kept)
    counts = {slot: sum(own.values()) for slot, own in total.items()}
    print(f"## {sex}: {sum(counts.values())} triangles of at most {light.MOST}: {counts}", flush=True)
    print("##   the largest:", sorted(((v, k) for own in total.values() for k, v in own.items()), reverse=True)[:16], flush=True)
    ends, helm = {}, [n.name for n in nets if n.slot == "Head"]
    for which in both.ENDS:
        end = pb.body_now(pathlib.Path(bodies), sex, which)
        heads = [pl.headed(pb.body_now(pathlib.Path(bodies), sex, one), to / f"heads_{sex}.npz").corners for one in ("Middle", which)]
        points = carried_to(nets, body, end, body.faces, heads)
        print(f"## {sex} {which}: the faces stood out of the helm {' cm, now '.join(f'{v:.2f}' for v in over_every_face(nets, points, end, every, which))} cm", flush=True)
        print(f"## {sex} {which}: furthest moved {max(np.linalg.norm(points[n.name] - n.points, axis=1).max() for n in nets):.1f} cm", flush=True)
        print(f"## {sex} {which}: linings drawn in (cm out before, now): {linings_in(nets, points, ways)}", flush=True)
        ends[which] = points
    # WHERE BOTH SLIDERS STAND AT AN END the game adds the two ends up: what a face still lacks there, each of the two gives half of
    middle, faces = {n.name: n.points for n in nets}, sorted(k.removesuffix("_Middle") for k in every.files if k.endswith("_Middle"))
    for weight, muscle in itertools.product(("Weight_Low", "Weight_High"), ("Muscle_Low", "Muscle_High")):
        points = {name: ends[weight][name] + ends[muscle][name] - middle[name] for name in middle}
        was = {name: points[name].copy() for name in helm}
        there = {f"{f}_mixed": every[f"{f}_{weight}"].astype(float) + every[f"{f}_{muscle}"] - every[f"{f}_Middle"] for f in faces}
        out = over_every_face(nets, points, body, there, "mixed")
        print(f"## {sex} {weight} and {muscle}: the faces stood out of the helm {' cm, now '.join(f'{v:.2f}' for v in out)} cm", flush=True)
        for which, name in itertools.product((weight, muscle), helm):
            ends[which][name] = ends[which][name] + (points[name] - was[name]) / 2
    for which, points in ends.items():
        np.savez_compressed(to / f"light_{sex}_{which}.npz", **{k: v.astype(np.float32) for k, v in points.items()})


def fewest(w):
    """At most four bones a point."""
    import player_clothes_worn as pw

    return pw.fewest(w)


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1:])
