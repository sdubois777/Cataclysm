"""The ornament of the rest of the player's set, each piece on its own surface in centimetres: the pictures a material reads.

    python tools/models/set_ornament.py <folder outside the repository> [names of pictures ...]

`cuirass_ornament.py` makes the breast and the back; this makes what the other pieces name as their `picture`
(`player_armour.py`): the strap all straps share, and then helm, shoulders, neck, hands and belt. Every piece is drawn in
the centimetres of its own plate, so it goes along when the plate is laid on another body. No Blender.
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import crests  # noqa: E402
import cuirass_ornament  # noqa: E402
import ornament  # noqa: E402
import player_armour  # noqa: E402
import player_armour_arms  # noqa: E402
import player_armour_low  # noqa: E402


def strap(step: float = 0.02) -> ornament.Field:
    """A strap of 2.2 cm, 24 cm of it: edges pressed round, a creased line and a row of stitches along each, three holes."""
    wide, _, long = player_armour.STRAP
    f = ornament.Field(long, wide, step)
    y = (np.arange(f.h.shape[0])[:, None] + 0.5) * step
    f.h -= 0.5 * np.clip(1.0 - np.minimum(y, wide - y) / 0.14, 0.0, 1.0) ** 2            # the edges, pressed round
    for at in (0.34, wide - 0.34):
        ornament.cut(f, [(0.0, at), (long, at)], 0.16, 0.3)
        for x in np.arange(0.15, long, 0.46):                                          # the stitches lie slanted in the crease
            ornament.blob(f, (x, at), 0.17, 0.055, 0.4, angle=0.4, base=-0.2)
    for x in (2.4, 4.3, 6.2):
        ornament.blob(f, (x, 0.5 * wide), 0.3, 0.3, 0.25, gold=0.0, power=0.3)          # the leather stands up round a punched hole
        got = f.box(x - 0.2, 0.5 * wide - 0.2, x + 0.2, 0.5 * wide + 0.2)
        part, px, py = got
        inside = np.hypot(px - x, py - 0.5 * wide) < 0.15
        f.h[part] = np.where(inside, -2.0, f.h[part])
        f.ground[part] = np.maximum(f.ground[part], inside)
    return f


def lines(f, at: float, wide: float, cord: bool = True) -> None:
    """A narrow gold edging along a straight edge of a field: a twisted cord and a row of beads. `wide` is signed: the
    side the beads lie on."""
    way = 1.0 if wide > 0 else -1.0
    if cord:
        ornament.wire(f, [(0.0, at + way * 0.3), (f.wide, at + way * 0.3)], 0.15, 1.6, twist=0.55)
    ornament.beads(f, [(0.0, at + way * 0.72), (f.wide, at + way * 0.72)], 0.11, 0.3, 1.2)
    ornament.cut(f, [(0.0, at + way * 0.98), (f.wide, at + way * 0.98)], 0.07, 0.3)


def helm(m, across: int = 2048) -> dict:
    """The helm's bowl and wall. The bowl is known as a form, so every point of the picture knows where it lies on the
    helm: nothing is drawn under a horn's seat, and a line is engraved beside the comb. The first helm has a filigree
    band of the brow's height round the brow and a border along the tail's lower edge. A helm that follows its head has
    ONE gold edge (`player_armour.HELM_GOLD`): the set's filigree in a band over the sight, from one of the visor's
    pivots round the brow to the other, its two halves mirrored at the comb and each narrowed to a point at its end;
    everything else of it is dark iron."""
    piece = piece_of(m, "helm")
    marks, bowl = piece["marks"], player_armour.Bowl(m)
    wide, tall = marks["wide"], marks["tall"]
    sheet = ornament.Field(wide, tall, wide / across)
    step = sheet.step
    brow_low, brow_high = marks["brow"]
    dome = slice(int((brow_low - 1.5) / step), sheet.h.shape[0])                # the rows of the picture that lie on the bowl
    x = (np.arange(sheet.h.shape[1]) + 0.5) * step
    y = (np.arange(sheet.h.shape[0])[dome] + 0.5) * step
    rows = marks["rows"][:len(player_armour.DOME)]
    phi = np.radians(np.interp(y, rows[::-1], player_armour.DOME[::-1]))
    place = bowl.at((x[None, :] / wide - 0.5) * 2 * np.pi, phi[:, None])        # [rows, columns, 3]
    root = bowl.at(*np.radians(bowl.horn_at))                           # nothing is drawn under a horn's root and its leaves
    near = np.minimum(np.linalg.norm(place - root, axis=-1), np.linalg.norm(place - root * np.array((-1.0, 1.0, 1.0)), axis=-1))
    sheet.taken[dome] = near < player_armour.HORN_THICK[0] + 1.6
    beside = np.abs(np.abs(place[..., 0]) - 2.0)                                 # an engraved line on each side of the comb
    sheet.h[dome] -= 0.45 * np.clip(1.0 - beside / 0.06, 0.0, 1.0) * (phi[:, None] < np.radians(58.0)) * ~sheet.taken[dome]
    if bowl.fitted:
        high, reach, point = player_armour.HELM_GOLD
        middle, half = 0.5 * wide, wide * reach / 360.0
        rose = (middle, brow_low + 0.5 * high + 0.25)                           # where the two halves meet under the comb's foot
        got = sheet.box(rose[0] - 1.0, rose[1] - 1.0, rose[0] + 1.0, rose[1] + 1.0)
        sheet.taken[got[0]] |= np.hypot(got[1] - rose[0], got[2] - rose[1]) < 0.62
        cuirass_ornament.boss(sheet, rose, 0.58)
        ornament.lay(sheet, ornament.etched(half, high, 61, step=step, like=3.2, point=point).mirrored(), [(middle - half, brow_low), (middle + half, brow_low)], inner=1.0)
        return ornament.worn(sheet, 43, dents=14, scratches=220)
    for at, size in (((0.0, 0.5 * (brow_low + brow_high)), 1.0), ((wide, 0.5 * (brow_low + brow_high)), 1.0), ((0.0, 1.7), 0.8), ((wide, 1.7), 0.8)):
        got = sheet.box(at[0] - 1.2 * size, at[1] - 1.2 * size, at[0] + 1.2 * size, at[1] + 1.2 * size)
        if got is not None:                                                     # the rose that closes a band where its two ends meet, at the nape
            part, px, py = got
            sheet.taken[part] |= np.hypot(px - at[0], py - at[1]) < 1.1 * size
        cuirass_ornament.boss(sheet, at, size)
    ornament.lay(sheet, ornament.band(wide, brow_high - brow_low, 61, step=step), [(0.0, brow_low), (wide, brow_low)], inner=1.0)
    ornament.lay(sheet, ornament.band(wide, 3.0, 67, step=step), [(0.0, 0.1), (wide, 0.1)], inner=1.0)
    return ornament.worn(sheet, 43, dents=14, scratches=220)


def breaths(f, net, across, down) -> int:
    """Small round breath holes punched into a visor's picture, in an ordered field on the wearer's right half alone
    (`player_armour.BREATHS`). The field is laid out on the plate itself, in centimetres, so that the holes are round
    and evenly apart there however the picture is stretched over the plate. `net` is the visor [across, down, 3],
    `across` and `down` its corners' places in the picture, cm. Answers how many holes were punched."""
    (at_i, at_j), rows, pitch, radius = player_armour.BREATHS
    fine_i, fine_j = np.meshgrid(np.linspace(at_i - 4.5, at_i + 4.5, 181), np.linspace(max(0.0, at_j - 2.5), min(net.shape[1] - 1.0, at_j + 2.5), 121), indexing="ij")

    def on_plate(i, j):
        low_i, low_j = np.clip(np.floor(i).astype(int), 0, net.shape[0] - 2), np.clip(np.floor(j).astype(int), 0, net.shape[1] - 2)
        a, b = (i - low_i)[..., None], (j - low_j)[..., None]
        return (net[low_i, low_j] * (1 - a) + net[low_i + 1, low_j] * a) * (1 - b) + (net[low_i, low_j + 1] * (1 - a) + net[low_i + 1, low_j + 1] * a) * b

    middle = on_plate(np.array(at_i), np.array(at_j))
    beside = on_plate(np.array(at_i + 0.5), np.array(at_j)) - on_plate(np.array(at_i - 0.5), np.array(at_j))
    below = on_plate(np.array(at_i), np.array(at_j + 0.25)) - on_plate(np.array(at_i), np.array(at_j - 0.25))
    beside = beside / np.linalg.norm(beside)
    below = below - beside * float(below @ beside)
    below = below / np.linalg.norm(below)
    off = on_plate(fine_i, fine_j) - middle
    s, t = off @ beside, off @ below                                           # every fine point's place on the plate, cm from the field's middle
    punched = 0
    for row, count in enumerate(rows):
        for k in range(count):
            want = ((k - 0.5 * (count - 1)) * pitch, (row - 0.5 * (len(rows) - 1)) * pitch * 0.866)
            n = np.unravel_index(np.argmin((s - want[0]) ** 2 + (t - want[1]) ** 2), s.shape)
            if not (0 < n[0] < s.shape[0] - 1 and 0 < n[1] < s.shape[1] - 1):
                continue                                                       # the plate ends before the field does
            i, j = fine_i[n], fine_j[n]
            x, y = float(np.interp(i, np.arange(len(across)), across)), f.tall - float(np.interp(j, np.arange(len(down)), down))
            # the plate's (s, t) for a step in the picture: so a round on the plate is drawn as what it is in the picture
            di, dj = fine_i[1, 0] - fine_i[0, 0], fine_j[0, 1] - fine_j[0, 0]
            plate = np.array((((s[n[0] + 1, n[1]] - s[n[0] - 1, n[1]]) / (2 * di), (s[n[0], n[1] + 1] - s[n[0], n[1] - 1]) / (2 * dj)),
                              ((t[n[0] + 1, n[1]] - t[n[0] - 1, n[1]]) / (2 * di), (t[n[0], n[1] + 1] - t[n[0], n[1] - 1]) / (2 * dj))))
            picture = np.array(((float(np.interp(i + 0.5, np.arange(len(across)), across) - np.interp(i - 0.5, np.arange(len(across)), across)), 0.0),
                                (0.0, -float(np.interp(j + 0.25, np.arange(len(down)), down) - np.interp(j - 0.25, np.arange(len(down)), down)) / 0.5)))
            back = plate @ np.linalg.inv(picture)
            got = f.box(x - 1.2, y - 1.2, x + 1.2, y + 1.2)
            if got is None:
                continue
            part, px, py = got
            far = np.hypot(back[0, 0] * (px - x) + back[0, 1] * (py - y), back[1, 0] * (px - x) + back[1, 1] * (py - y))
            f.h[part] += 0.3 * np.clip(1.0 - np.abs(far - radius) / 0.12, 0.0, 1.0)      # the iron stands up round a punched hole
            f.h[part] = np.where(far < radius, -3.0, f.h[part])
            f.ground[part] = np.maximum(f.ground[part], (far < radius).astype(np.float32))
            punched += 1
    return punched


def visor(m, across: int = 1024) -> dict:
    """The visor. The first helm's: two groups of six breathing slots, a keel down its middle, a gold cord and beads
    along its edges. A helm that follows its head has a quiet one: no gold in its picture (its upper edge at the sight
    bears the helm's one gold bead), an engraved line inside its upper and its lower edge, and small round breath holes
    in an ordered field on the wearer's right half alone."""
    marks = piece_of(m, "helm visor")["marks"]
    wide, tall = marks["wide"], marks["tall"]
    f = ornament.Field(wide, tall, wide / across)
    if "net" in marks:
        for y in (tall - 1.05, 0.8):
            ornament.cut(f, [(0.0, y), (wide, y)], 0.07, 0.35)
        breaths(f, marks["net"], marks["across"], marks["down"])
        return ornament.worn(f, 47, dents=5, scratches=70)
    lines(f, tall - 0.1, -1.0)
    lines(f, 0.1, 1.0)
    ornament.wire(f, [(0.5 * wide, 1.3), (0.5 * wide, tall - 1.3)], 0.4, 1.2, gold=0.0, edge=0.7)
    for side in (-1.0, 1.0):
        for k, long in enumerate((2.0, 2.7, 3.2, 3.2, 2.7, 2.0)):
            foot = np.array((0.5 * wide + side * (3.6 + 1.0 * k), 0.47 * tall - 0.5 * long - 0.2 * side * 0))
            lean = np.array((side * 0.34, 0.94))
            slot = np.array((foot - lean * 0.0, foot + lean * long))
            ornament.wire(f, slot, 0.42, 0.8, gold=0.0)                          # the iron stands up round a slot that was punched
            hole = ornament.Field(f.wide, f.tall, f.step)
            ornament.wire(hole, slot, 0.2, 1.0)
            f.h = np.where(hole.gold > 0.5, -3.0, f.h)
            f.ground = np.maximum(f.ground, (hole.gold > 0.5).astype(np.float32))
    return ornament.worn(f, 47, dents=5, scratches=70)


#: a horn's gilding: it lies where a ring's relief is higher than these shares of its crest; round the outer bend it is
#: rubbed off within this share of the whole turn; at the point over these last centimetres; and the tone of what is left
HORN_RIDGE, HORN_BEND, HORN_TIP, HORN_TONE = (0.3, 0.5), 0.07, (7.0, 3.0), 0.95


def horn(m, step: float = 0.04) -> dict:
    """A horn's skin, unrolled: the rings a ram's horn grows, each steep towards the root and flat towards the point,
    where the helm's horn has them as relief (`player_armour.horn_ribs`). HEAVY OLD METAL, NOT BRIGHT YELLOW (the
    coordinator, 2026-12-30 22:21): the gold lies on the ridges alone, the grooves are bare dark iron, and round the
    outer bend and at the point it is rubbed off to the iron with a ragged edge. The shoulder head's two horns wear
    the same picture at half its length: their bare side lies where this picture has it, not on their own bend."""
    f = ornament.Field(player_armour.HORN_PICTURE, 10.0, step)
    x = (np.arange(f.h.shape[1])[None, :] + 0.5) * step
    bowl = player_armour.Bowl(m)
    _, _, run = player_armour.horn_line(bowl, np.linspace(0.0, 1.0, 240))      # its true length, round the turn
    grooves = player_armour.HORN_UNDER + player_armour.horn_ribs() * (run[-1] - player_armour.HORN_UNDER)
    ends = np.concatenate((grooves[1:], [run[-1] + 0.5]))
    which = np.clip(np.searchsorted(grooves, x[0]) - 1, 0, len(grooves) - 1)
    part = np.clip((x[0] - grooves[which]) / (ends[which] - grooves[which]), 0.0, 1.0)[None, :]
    relief = np.minimum(part / 0.22, 1.0) * (1.0 - 0.75 * np.clip((part - 0.22) / 0.78, 0.0, 1.0))
    rng = np.random.default_rng(53)
    f.h += 0.4 + 2.6 * relief + 0.1 * ornament.grain(f.h.shape, 6, rng)
    along, outer = player_armour.horn_outer(bowl)
    turn = 2 * math.pi * ((np.arange(f.h.shape[0])[:, None] + 0.5) / f.h.shape[0])
    bend = np.arctan2(np.interp(x[0], along, np.sin(2 * math.pi * outer)), np.interp(x[0], along, np.cos(2 * math.pi * outer)))[None, :]
    off = np.abs((turn - bend + math.pi) % (2 * math.pi) - math.pi) / (2 * math.pi)                # how far round from the outer bend, in turns
    bare = np.maximum(np.exp(-(off / HORN_BEND) ** 2), ornament.step(run[-1] - HORN_TIP[0], run[-1] - HORN_TIP[1], x))
    bare = ornament.step(0.4, 0.62, bare + 0.16 * ornament.grain(f.h.shape, 9, rng) + 0.12 * ornament.grain(f.h.shape, 30, rng))      # a ragged edge
    f.gold += ornament.step(*HORN_RIDGE, relief) * (1.0 - bare)
    return ornament.worn(f, 53, dents=14, scratches=160, rust=0.0, tone=HORN_TONE)


def comb(m, step: float = 0.03) -> dict:
    """The comb's two sides. The first helm's: embossed flutes that stand upright on the skull like a shell's ribs, a
    gold line under the cord. A fitted helm's comb is gilded along its ridge alone, which is geometry: its sides are
    dark iron with one engraved line that follows the ridge."""
    marks = piece_of(m, "helm comb")["marks"]
    f = ornament.Field(marks["wide"], marks["tall"], step)
    if player_armour.Bowl(m).fitted:
        ornament.cut(f, [(0.0, 0.62 * f.tall), (f.wide, 0.62 * f.tall)], 0.07, 0.4)
        return ornament.worn(f, 71, dents=6, scratches=80)
    x, y = (np.arange(f.h.shape[1])[None, :] + 0.5) * step, (np.arange(f.h.shape[0])[:, None] + 0.5) * step
    f.h += 1.3 * np.abs(np.sin(np.pi * x / 1.7)) ** 0.6 * ornament.step(0.6, 2.2, y) * (1.0 - ornament.step(f.tall - 1.1, f.tall - 0.8, y))
    ornament.wire(f, [(0.0, f.tall - 0.55), (f.wide, f.tall - 0.55)], 0.13, 1.2)
    ornament.beads(f, [(0.0, f.tall - 0.9), (f.wide, f.tall - 0.9)], 0.1, 0.28, 1.0)
    return ornament.worn(f, 71, dents=6, scratches=80)


def rosette(step: float = 0.015) -> dict:
    """The visor's pivot, 4.5 cm: eight petals with a vein each round a rivet's head, gilded, dark between the petals."""
    f = ornament.Field(4.5, 4.5, step)
    middle = np.array((2.25, 2.25))
    ornament.blob(f, middle, 2.2, 2.2, 0.5)
    for k in range(8):
        way = np.array((math.cos(k * math.pi / 4), math.sin(k * math.pi / 4)))
        ornament.leaf(f, middle + way * 0.45, k * math.pi / 4, 1.75, 1.05, 1.7, base=0.5, lobes=0)
        ornament.cut(f, [middle + way * 0.7, middle + way * 1.9], 0.07, 0.5)
        between = np.array((math.cos((k + 0.5) * math.pi / 4), math.sin((k + 0.5) * math.pi / 4)))
        ornament.cut(f, [middle + between * 0.6, middle + between * 2.3], 0.12, 1.3)
    ornament.blob(f, middle, 0.5, 0.5, 1.6, base=1.0)
    f.gold[:] = 1.0
    return ornament.worn(f, 97, dents=1, scratches=30, rust=0.0)


MAIL_RING, MAIL_WIRE = 0.375, 0.085      # a ring of mail: the radius of its wire's middle line and the wire's half width, cm: 9.2 mm across, as wide as high


def mail(step: float = 0.02) -> dict:
    """Mail, 6 cm of it that comes again on every side: rows of round rings of 9 mm, each row half a ring beside the
    one over it and lying the other way, dark between the rings. Real rings in relief, not a grey cloth."""
    size = player_armour.MAIL
    f = ornament.Field(size, size, step)
    turns = np.linspace(0, 2 * math.pi, 17)
    for row in range(-1, int(size / 0.5) + 2):
        lean = 0.12 if row % 2 else -0.12
        for column in range(-1, int(size) + 2):
            middle = np.array((column + 0.5 * (row % 2), 0.5 * row))
            ring = middle + MAIL_RING * np.stack((np.cos(turns), np.sin(turns)), 1) + lean * np.stack((np.sin(turns), np.zeros(17)), 1) * 0.3
            ornament.wire(f, ring, MAIL_WIRE, 0.9 + 0.25 * (row % 2), gold=0.0)
    f.ground = (f.h < 0.15).astype(np.float32)
    f.h -= 1.2 * f.ground
    return ornament.worn(f, 101, dents=0, scratches=0, rust=0.5)


IRON_DARK = 0.62      # the picture `iron` (finger plates, the helm's tail) is this share as light as the plates' iron: blackened


def etched(size, lines, seed: int, step: float = 0.04, dents: int = 8, scratches: int = 120, dark: float = 1.0) -> dict:
    """Iron without gold, `size` cm (round, up from a plate's lower edge): engraved lines along it at heights `lines`, worn.
    `dark` below 1 is blackened iron: small plates in the sun (a finger's) were paler than the cuff they hang from."""
    f = ornament.Field(*size, step)
    for y in lines:
        ornament.cut(f, [(0.0, y), (f.wide, y)], 0.07, 0.4)
    made = ornament.worn(f, seed, dents=dents, scratches=scratches)
    made["colour"] = made["colour"] * dark
    return made


def collar(step: float = 0.035) -> dict:
    """The standing collar, unrolled, its upper rim at the picture's top: THE CHEST PIECE'S ONE GOLD EDGE AT THE NECK.
    Under the roped bead that is forged on the rim lies a flat gilt strip with a punched line and a thin twisted wire:
    `player_armour.COLLAR_GOLD` cm of gold in all with the bead, no more. Below it dark iron and one engraved line."""
    f = ornament.Field(*player_armour.COLLAR_PICTURE, step)
    top = f.tall - player_armour.BEAD[True][0]                                # the bead hides the plate's uppermost 9 mm
    low = f.tall - player_armour.COLLAR_GOLD
    ornament.shape(f, [(0.0, low + 0.3), (f.wide, low + 0.3), (f.wide, top + 0.1), (0.0, top + 0.1)], 0.5, 0.05)
    for x in np.arange(0.2, f.wide, 0.4):
        got = f.box(x - 0.08, 0.5 * (low + 0.3 + top) - 0.08, x + 0.08, 0.5 * (low + 0.3 + top) + 0.08)
        f.h[got[0]] -= 0.35 * (np.hypot(got[1] - x, got[2] - 0.5 * (low + 0.3 + top)) < 0.06)
    ornament.wire(f, [(0.0, low + 0.13), (f.wide, low + 0.13)], 0.11, 0.8, twist=0.5)
    ornament.cut(f, [(0.0, low - 1.5), (f.wide, low - 1.5)], 0.07, 0.4)
    return ornament.worn(f, 113, dents=8, scratches=120)


def hand(m, across: int = 384):
    """The plate over the back of the hand: the beast's head, 5 cm, in relief in its middle; a gold line along its two
    sides; an embossed ridge before the knuckles. Answers (layers, what the npz keeps)."""
    marks = piece_of(m, "gauntlet left hand plate")["marks"]
    sheet = ornament.Field(marks["wide"], marks["tall"], marks["wide"] / across)
    kept = relief_on(sheet, marks, crests.beast(size=5.0, step=sheet.step), (0.5 * sheet.wide - 0.4, 0.5 * sheet.tall), 0.33, like=crests.beast(size=5.0))
    for y in (0.45, sheet.tall - 0.45):
        ornament.wire(sheet, [(0.3, y), (sheet.wide - 0.3, y)], 0.09, 0.8)
    ornament.wire(sheet, [(sheet.wide - 1.5, 1.0), (sheet.wide - 1.5, sheet.tall - 1.0)], 0.4, 1.8, gold=0.0, edge=0.6)
    return ornament.worn(sheet, 103, dents=4, scratches=60), kept


def cuff(m, step: float = 0.035) -> dict:
    """A gauntlet's cuff, unrolled: a gilded filigree border of 3 cm round its wide end, a gold line and beads at the wrist."""
    marks = piece_of(m, "gauntlet left cuff")["marks"]
    f = ornament.Field(marks["wide"], marks["tall"], step)
    ornament.lay(f, ornament.etched(f.wide, 1.7, 107, step=step), [(0.0, 0.1), (f.wide, 0.1)], inner=1.0)
    ornament.wire(f, [(0.0, f.tall - 0.7), (f.wide, f.tall - 0.7)], 0.1, 0.8)
    ornament.cut(f, [(0.0, f.tall - 1.05), (f.wide, f.tall - 1.05)], 0.1, 0.5)
    return ornament.worn(f, 109, dents=6, scratches=90)


def belt(step: float = 0.02) -> dict:
    """The belt's leather, 24 cm of it: a tooled edge (two lines and a row of punched points between) along both sides."""
    f = ornament.Field(24.0, 4.8, step)
    for edge in (0.3, 0.75, f.tall - 0.75, f.tall - 0.3):
        ornament.cut(f, [(0.0, edge), (f.wide, edge)], 0.07, 0.5)
    x, y = (np.arange(f.h.shape[1])[None, :] + 0.5) * step, (np.arange(f.h.shape[0])[:, None] + 0.5) * step
    for row in (0.525, f.tall - 0.525):
        f.h -= 0.45 * (np.hypot((x % 0.4) - 0.2, y - row) < 0.08)
    return ornament.leathern(f, 5)


def cord(step: float = 0.02, gold: bool = True) -> dict:
    """A twisted cord's skin, unrolled: 12 cm of it, a turn every 5 mm. Gilded, or of plain iron (a horn's collar)."""
    f = ornament.Field(12.0, 3.0, step)
    x, y = (np.arange(f.h.shape[1])[None, :] + 0.5) * step, (np.arange(f.h.shape[0])[:, None] + 0.5) * step
    f.h += 1.1 * np.abs(np.sin(np.pi * (x / player_armour.ROPE[1] + y / 3.0))) ** 0.6
    if not gold:
        return ornament.worn(f, 67, dents=0, scratches=30, rust=0.3)
    f.gold += 1.0
    return ornament.worn(f, 59, dents=0, scratches=30, rust=0.0, tone=0.85)


def bead(step: float = 0.02) -> dict:
    """A plain gilded half-round's skin, unrolled: what every edge bears that is not a rope. No grain along it: small
    dents and short scratches across it, worn bright on its top and dark in the corners where it meets the plate."""
    f = ornament.Field(12.0, 3.0, step)
    x, y = (np.arange(f.h.shape[1])[None, :] + 0.5) * step, (np.arange(f.h.shape[0])[:, None] + 0.5) * step
    f.h += 0.2 + 1.3 * np.abs(np.sin(np.pi * y / 1.5)) ** 0.7                  # the picture holds the half-round twice
    rng = np.random.default_rng(61)
    for _ in range(70):
        at, size = rng.uniform((0.0, 0.0), (f.wide, f.tall)), rng.uniform(0.05, 0.14)
        f.h -= rng.uniform(0.1, 0.3) * np.exp(-((x - at[0]) ** 2 + (y - at[1]) ** 2) / size ** 2)
    for _ in range(70):
        at, lean, long = rng.uniform((0.0, 0.0), (f.wide, f.tall)), rng.uniform(-0.5, 0.5), rng.uniform(0.25, 0.6)
        ornament.cut(f, [at, at + long * np.array((math.sin(lean), math.cos(lean)))], 0.03, 0.3)
    f.gold[:] = 1.0
    return ornament.worn(f, 61, dents=0, scratches=0, rust=0.0, tone=0.85)


def piece_of(m, name: str) -> dict:
    return next(piece for piece in player_armour.whole(m).pieces if piece["name"] == name)


def onto(net, origins, way):
    """Where rays from `origins`, all going `way`, first meet a net of points: (which corners of the net and their
    weights [k, 3] and [k, 3], which rays met it at all [k])."""
    n, m = net.shape[:2]
    index = np.arange(n * m).reshape(n, m)
    a, b, c, d = index[:-1, :-1].ravel(), index[1:, :-1].ravel(), index[1:, 1:].ravel(), index[:-1, 1:].ravel()
    corners = np.concatenate((np.stack((a, b, c), 1), np.stack((a, c, d), 1)))
    flat = net.reshape(-1, 3)
    v0, e1, e2 = flat[corners[:, 0]], flat[corners[:, 1]] - flat[corners[:, 0]], flat[corners[:, 2]] - flat[corners[:, 0]]
    h = np.cross(way, e2)
    det = (e1 * h).sum(1)
    inv = 1.0 / np.where(np.abs(det) < 1e-12, np.inf, det)
    s = origins[:, None, :] - v0[None]
    u = (s * h[None]).sum(2) * inv
    q = np.cross(s, e1[None])
    v, far = (q * way).sum(2) * inv, (q * e2[None]).sum(2) * inv
    far = np.where((u >= -1e-6) & (v >= -1e-6) & (u + v <= 1 + 1e-6) & (far > 0), far, np.inf)
    best = far.argmin(1)
    rows = np.arange(len(origins))
    return corners[best], np.stack((1 - u[rows, best] - v[rows, best], u[rows, best], v[rows, best]), 1), np.isfinite(far[rows, best])


def relief_on(sheet, marks, made, middle, high: float = 1.0, turn: float = 0.0, lift: float = 0.0, like=None):
    """A crest on a curved plate of the set, laid on it as a seal is pressed on: flat and true where it is looked at
    straight (`middle`, the plate's own (x, y) in cm), and round the plate from there. A sunk bed round it, its coarse form
    as real geometry, its fine form in the height. Answers what `<picture>.npz` keeps: corners, places in the picture, faces."""
    net, out = marks["net"], marks["out"]
    xs, ys = marks["x"][0], marks["y"][:, 0]
    order = slice(None) if ys[-1] > ys[0] else slice(None, None, -1)

    def across(y):                                                            # the net's own row number at a height of the picture
        return np.interp(y, ys[order], np.arange(len(ys))[order])

    def along(x):
        return np.interp(x, xs, np.arange(len(xs)))

    def at(layer, y, x):
        return np.stack([ornament.sample(np.ascontiguousarray(layer[..., k], dtype=np.float32), across(y).astype(np.float32), along(x).astype(np.float32)) for k in range(3)], -1)

    spot = (np.array([middle[1]]), np.array([middle[0]]))
    heart, face = at(net, *spot)[0].astype(float), at(out, *spot)[0].astype(float)
    face = face / np.linalg.norm(face) + np.array((0.0, 0.0, lift))           # looked at from a little above, as the game's camera does
    face /= np.linalg.norm(face)
    top = np.array((0.0, 0.0, 1.0)) - face * face[2]                          # the head stands upright as the world does
    top /= np.linalg.norm(top)
    side = np.cross(top, face)
    top, side = top * np.cos(turn) + side * np.sin(turn), side * np.cos(turn) - top * np.sin(turn)
    lattice, tall, keep = crests.relief(made, like=like)                      # `high` raises the coarse form only: its fine form stays what the chisel made
    rows, cols = np.mgrid[0:made.h.shape[0], 0:made.h.shape[1]].astype(np.float32)
    cell_y, cell_x = made.tall / (tall.shape[0] - 1), made.wide / (tall.shape[1] - 1)
    used = np.zeros(tall.shape, bool)
    for part in ((slice(None, -1), slice(None, -1)), (slice(1, None), slice(None, -1)), (slice(None, -1), slice(1, None)), (slice(1, None), slice(1, None))):
        used[part] |= keep
    coarse = ornament.blur(ornament.sample(np.where(used, tall, 0.0).astype(np.float32), (rows + 0.5) * made.step / cell_y, (cols + 0.5) * made.step / cell_x),
                           0.5 * cell_x / made.step)
    # the picture: every point of the plate asks the crest what lies over it
    y, x = np.broadcast_arrays((np.arange(sheet.h.shape[0], dtype=np.float32)[:, None] + 0.5) * sheet.step, (np.arange(sheet.h.shape[1], dtype=np.float32)[None, :] + 0.5) * sheet.step)
    off = at(net, y, x) - heart
    cx, cy = off @ side + 0.5 * made.wide, off @ top + 0.5 * made.tall
    turned = at(out, y, x) @ face                                             # only what looks the crest's way bears it: not the plate's far side
    under = (cx > 0) & (cx < made.wide) & (cy > 0) & (cy < made.tall) & (off @ face > -0.6 * made.tall) & (turned > 0.3)
    laid = ornament.Field(sheet.wide, sheet.tall, sheet.step)
    for name, layer in (("h", made.h - coarse), ("gold", made.gold), ("ground", made.ground)):
        setattr(laid, name, np.where(under, ornament.sample(layer, cy / made.step - 0.5, cx / made.step - 0.5), 0.0).astype(np.float32))
    cuirass_ornament.bedded(sheet, laid, (0.0, 0.0), np.random.default_rng(5))
    ornament.set_in(sheet, laid, (0.0, 0.0))
    # the geometry: the crest's coarse net, pressed on along the same line of sight
    where = lattice.reshape(-1, 2)
    start = heart + side * (where[:, :1] - 0.5 * made.wide) + top * (where[:, 1:] - 0.5 * made.tall) + face * 30.0
    corners, weights, met = onto(net, start, -face)
    place = (net.reshape(-1, 3)[corners] * weights[..., None]).sum(1)
    away = (out.reshape(-1, 3)[corners] * weights[..., None]).sum(1)
    away /= np.linalg.norm(away, axis=1, keepdims=True)
    uv = (np.stack((marks["x"], marks["y"]), -1).reshape(-1, 2)[corners] * weights[..., None]).sum(1) / (sheet.wide, sheet.tall)
    columns = tall.shape[1]
    met = met.reshape(tall.shape)
    met = met & ((away @ face) > 0.3).reshape(tall.shape)                     # as in the picture: nothing on the plate's far side
    faces = [(r * columns + c, r * columns + c + 1, (r + 1) * columns + c + 1, (r + 1) * columns + c) for r, c in zip(*np.where(keep), strict=True)
             if met[r, c] and met[r, c + 1] and met[r + 1, c] and met[r + 1, c + 1]]
    return {"crest": place + away * (high * tall.reshape(-1, 1) / 10.0 + 0.04), "crest_uv": uv, "faces": np.array(faces)}


def head_on_cup(sheet, cup, made, like=None):
    """The beast's face on the crown of a shoulder's cup, pressed on along the way it looks, as a seal is: a sunk bed
    round it, its coarse form as real geometry that stands `player_armour.HEAD_OUT` mm out, its fine form in the height.
    Answers what `<picture>.npz` keeps: corners, places in the picture, faces."""
    middle, looks, side, top = cup.head()
    lattice, tall, keep = crests.relief(made, like=like)
    rows, cols = np.mgrid[0:made.h.shape[0], 0:made.h.shape[1]].astype(np.float32)
    cell_y, cell_x = made.tall / (tall.shape[0] - 1), made.wide / (tall.shape[1] - 1)
    used = np.zeros(tall.shape, bool)
    for part in ((slice(None, -1), slice(None, -1)), (slice(1, None), slice(None, -1)), (slice(None, -1), slice(1, None)), (slice(1, None), slice(1, None))):
        used[part] |= keep
    coarse = ornament.blur(ornament.sample(np.where(used, tall, 0.0).astype(np.float32), (rows + 0.5) * made.step / cell_y, (cols + 0.5) * made.step / cell_x),
                           0.5 * cell_x / made.step)
    at = (np.arange(sheet.h.shape[0], dtype=np.float32) + 0.5) * sheet.step - cup.half
    place = cup.at(at[None, :], at[:, None])                                   # every point of the picture on the cup
    off = place - middle
    cx, cy = off @ side + 0.5 * made.wide, off @ top + 0.5 * made.tall
    under = (cx > 0) & (cx < made.wide) & (cy > 0) & (cy < made.tall) & ((place - cup.centre) @ looks > 0.35 * cup.radius)
    laid = ornament.Field(sheet.wide, sheet.tall, sheet.step)
    for name, layer in (("h", made.h - coarse), ("gold", made.gold), ("ground", made.ground)):
        setattr(laid, name, np.where(under, ornament.sample(layer, cy / made.step - 0.5, cx / made.step - 0.5), 0.0).astype(np.float32))
    k = made.tall / 17.5                                                      # inside the ring it bites, and so at 8 m in its mouth, is black
    mouth = under & (np.hypot(cx - 0.5 * made.wide, cy - 3.55 * k) < 2.3 * k) & (laid.gold < 0.3)
    laid.ground = np.maximum(laid.ground, mouth.astype(np.float32))
    laid.h = np.where(mouth, -ornament.SUNK, laid.h)
    cuirass_ornament.bedded(sheet, laid, (0.0, 0.0), np.random.default_rng(5))
    ornament.set_in(sheet, laid, (0.0, 0.0))
    where = lattice.reshape(-1, 2) - (0.5 * made.wide, 0.5 * made.tall)
    foot = cup.under(where[:, 0], where[:, 1])
    met = (np.hypot(where[:, 0], where[:, 1]) < 0.93 * cup.least).reshape(tall.shape)      # within the smallest cup a body gets: the same faces on all
    columns = tall.shape[1]
    faces = [(r * columns + c, r * columns + c + 1, (r + 1) * columns + c + 1, (r + 1) * columns + c) for r, c in zip(*np.where(keep), strict=True)
             if met[r, c] and met[r, c + 1] and met[r + 1, c] and met[r + 1, c + 1]]
    stands = player_armour.HEAD_OUT / float(tall.max()) * tall.reshape(-1, 1) / 10.0
    return {"crest": foot + looks * (stands + 0.04), "crest_uv": (cup.place(foot) + cup.half) / (2 * cup.half), "faces": np.array(faces)}


def shoulder(m, show: bool, across: int = 1400):
    """A shoulder's cup, as a square picture with the crown in its middle: a filigree band inside the bead all round its
    edge. The left one bears the beast's face on its crown (the horns are real ones, `player_armour.pauldron`); the right
    one a round embossed plate with a rosette of eight round petals. Answers (layers, what the npz keeps)."""
    cup = player_armour.Cup(m, player_armour.LEFT_SHOULDER if show else player_armour.RIGHT_SHOULDER)
    sheet = ornament.Field(2 * cup.half, 2 * cup.half, 2 * cup.half / across)
    step, seed, kept, half = sheet.step, (0 if show else 200), {}, cup.half
    at = (np.arange(sheet.h.shape[0], dtype=np.float32) + 0.5) * step - half
    far, turn = np.hypot(at[None, :], at[:, None]), np.arctan2(at[:, None], at[None, :])
    inside = far <= cup.radius * cup.edge(turn)
    if show:
        kept = head_on_cup(sheet, cup, crests.beast(size=player_armour.HEAD, step=step, horns=False), like=crests.beast(size=player_armour.HEAD, horns=False))
    else:
        sheet.h += 2.2 * np.sqrt(np.clip(1.0 - (far / 6.6) ** 2, 0.0, 1.0)) * (far < 6.6)     # the round plate, embossed
        ring = np.array([(half + 5.9 * math.cos(a), half + 5.9 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 73)])
        ornament.wire(sheet, ring, 0.2, 1.4, base=0.6, twist=0.6)
        ornament.beads(sheet, (ring - half) * (5.3 / 5.9) + half, 0.11, 0.3, 1.0)
        cuirass_ornament.rose(sheet, (half, half), 2.4)
    turns = np.linspace(-0.5 * math.pi, 1.5 * math.pi, 145)                      # the band's two ends meet under the neck guard
    rim = np.stack((half + (cup.radius * cup.edge(turns) - 0.85) * np.cos(turns), half + (cup.radius * cup.edge(turns) - 0.85) * np.sin(turns)), 1)
    long = float(np.linalg.norm(np.diff(rim, axis=0), axis=1).sum())
    ornament.lay(sheet, ornament.etched(long, 1.7, 81 + seed, step=step), rim, inner=1.0)
    return ornament.worn(sheet, 89 + seed, inside=inside, dents=12, scratches=200), kept


def lame() -> dict:
    """What all shoulder lames share: a gilded edge of 1 cm along the lower edge (a flat gilt strip with a punched line,
    under a twisted cord) and a shallow embossed line across the middle."""
    f = ornament.Field(*player_armour.LAME, 0.03)
    ornament.shape(f, [(0.0, 0.08), (f.wide, 0.08), (f.wide, 0.78), (0.0, 0.78)], 0.5, 0.05)
    for x in np.arange(0.2, f.wide, 0.4):
        got = f.box(x - 0.08, 0.35, x + 0.08, 0.51)
        f.h[got[0]] -= 0.35 * (np.hypot(got[1] - x, got[2] - 0.43) < 0.06)
    ornament.wire(f, [(0.0, 0.92), (f.wide, 0.92)], 0.12, 0.8, twist=0.5)
    ornament.wire(f, [(0.0, 2.7), (f.wide, 2.7)], 0.34, 1.0, gold=0.0, edge=0.3)
    return ornament.worn(f, 97, dents=10, scratches=160)


def blackened(f, strip, line, inner: float = 1.0) -> None:
    """An etched border WITHOUT gold: its leaves are the plate's own iron, the ground between them lies deeper and is black."""
    strip.gold[:] = 0.0
    strip.h -= ornament.STANDS
    ornament.lay(f, strip, line, inner=inner)


def cannon() -> dict:
    """The lames of the upper arm and under the elbow: dark iron, a flat step along the lower edge and one engraved line over it."""
    f = ornament.Field(*player_armour_arms.CANNON_PICTURE, 0.03)
    for at, wide, deep in ((0.95, 0.09, 0.5), (1.25, 0.06, 0.35)):
        ornament.cut(f, [(0.0, at), (f.wide, at)], wide, deep)
    return ornament.worn(f, 151, dents=6, scratches=90)


def elbow() -> dict:
    """The elbow's cup: seven grooves that spread from its point to both sides, as on a fluted harness, and a line inside its edge."""
    f = ornament.Field(*player_armour_arms.CUP_PICTURE, 0.025)
    middle = np.array((0.5 * f.wide, 0.5 * f.tall))
    for side in (-1.0, 1.0):
        for lean in (-0.5, -0.25, 0.0, 0.25, 0.5):
            way = np.array((side * math.cos(lean), math.sin(lean)))
            ornament.cut(f, [middle + 2.0 * way, middle + (7.6 - 3.0 * abs(lean)) * way], 0.16, 0.9)
    return ornament.worn(f, 157, dents=5, scratches=60)


def wing() -> dict:
    """The elbow's wing: a shell's grooves from its middle, and inside its edge a gilded strip with a punched line."""
    size = player_armour_arms.WING_PICTURE
    f = ornament.Field(size, size, 0.02)
    middle, turns = np.array((0.5 * size, 0.5 * size)), np.linspace(0, 2 * math.pi, 97)
    for k in range(18):
        way = np.array((math.cos(2 * math.pi * k / 18), math.sin(2 * math.pi * k / 18)))
        ornament.cut(f, [middle + 1.3 * way, middle + 2.9 * way], 0.15, 0.8)
    for radius, wide, high in ((3.25, 0.1, 0.7), (4.1, 0.1, 0.7)):
        ornament.wire(f, middle + radius * np.stack((np.cos(turns), np.sin(turns)), 1), wide, high)
    ornament.beads(f, middle + 3.68 * np.stack((np.cos(turns), np.sin(turns)), 1), 0.17, 0.44, 0.7)
    return ornament.worn(f, 163, dents=2, scratches=40)


def cuisse(size, seed: int, low: bool = True) -> dict:
    """A leg's plate: two engraved lines beside its low ridge, and a narrow etched border along its edges, iron on black, without gold."""
    f = ornament.Field(*size, 0.03)
    blackened(f, ornament.etched(f.wide, 1.5, seed, step=f.step), [(0.0, 0.75), (f.wide, 0.75)])
    blackened(f, ornament.etched(f.wide, 1.5, seed + 1, step=f.step), [(0.0, f.tall - 0.75), (f.wide, f.tall - 0.75)], -1.0)
    for side in (-1.0, 1.0):
        ornament.cut(f, [(0.5 * f.wide + side * 1.6, 2.8), (0.5 * f.wide + side * 1.0, 0.5 * f.tall), (0.5 * f.wide + side * 1.6, f.tall - 2.8)], 0.09, 0.5)
    return ornament.worn(f, seed, dents=8, scratches=120)


def pictures(folder: pathlib.Path, names=()) -> dict:
    """Write the pictures asked for (all of them without names); answers what each one says of itself."""
    m = cuirass_ornament.places(folder)
    made = {"strap": lambda: ornament.leathern(strap(), 3), "helm": lambda: helm(m), "visor": lambda: visor(m), "horn": lambda: horn(m), "cord": cord, "cord_iron": lambda: cord(gold=False), "comb": lambda: comb(m), "mail": mail, "bead": bead, "hand": lambda: hand(m), "cuff": lambda: cuff(m), "belt": belt}
    made.update({"cannon": cannon, "elbow": elbow, "wing": wing, "cuisse": lambda: cuisse(player_armour_low.CUISSE_PICTURE, 167), "knee": lambda: cuisse(player_armour_low.KNEE_PICTURE, 173)})
    made.update({"shoulder_left": lambda: shoulder(m, True), "shoulder_right": lambda: shoulder(m, False), "lame": lame})
    if player_armour.Bowl(m).fitted:           # what a helm that follows its head and the chest piece's collar read
        made.update({"helm_back": lambda: etched(player_armour.BACK_PICTURE, player_armour.BACK_LINES, 127),
                     "collar": collar, "collar_low": lambda: etched(player_armour.SLOPE_PICTURE, player_armour.SLOPE_LINES, 131, step=0.05, dents=12, scratches=200),
                     "iron": lambda: etched(player_armour.IRON_PICTURE, (), 137, dents=10, scratches=110, dark=IRON_DARK)})
    else:
        made["rosette"] = rosette              # the first helm's pivots
    said = {}
    for name in names or made:
        layers = made[name]()
        if isinstance(layers, tuple):                                           # a plate that bears a relief keeps it beside its pictures
            layers, kept = layers
            if kept:
                np.savez(folder / f"{name}.npz", **kept)
        ornament.pictures(layers, folder, name)
        said[name] = {"picture": layers["metal"].shape[::-1], "gold share": round(float(layers["gold"].mean()), 3)}
    return said


if __name__ == "__main__":
    for picture, facts in pictures(pathlib.Path(sys.argv[1]), sys.argv[2:]).items():
        print(picture, facts)
