"""THE PICTURE OF A WEAPON'S SWING: a sheet of sixteen moments drawn round the blade's front (2026-12-31).

    python tools/swing_sheet.py pack                     writes game/SourceArt/Effects/T_FX_Swing_<kind>_<band>.png for every entry of SHEETS
    python tools/swing_sheet.py check                    draws them again and says whether the files there are the same pictures; writes nothing
    python tools/swing_sheet.py show <out.jpg> [<sheet>] the band on its strip from the game's camera, the body facing four ways, six moments
    python tools/swing_sheet.py numbers [<sheet>]        what can be counted in each moment: how white, how long, how far the heads stand apart

numpy and PIL, so it is run by this machine's Python and NEVER read by the editor's, which has neither: the pictures wait in
`game/SourceArt/Effects` beside the library's other sheets, and `tools/generate_swing_bands.py` only brings them in. What both need is in
`tools/swing_layout.py`.

THE BAND IS THE ONE THAT WAS FILMED IN THE GAME ON 2026-12-31 (a level arc of slivers along the path, pointed at both ends, torn at its end),
with what the coordinating session ruled after that film:
- THE FRONT IS AT THE BLADE. Every moment is drawn ROUND ITS FRONT: the blade's own line stands at `FRONT_AT` in the picture, and the game
  lays the picture on the strip so that this line is where the weapon's tip is seen (its angle from above). The front is no edge: the
  slivers' heads end up to 20 degrees apart, a few of the outer half reach the blade's line while their neighbours end behind it.
- THE INNER SIDE REACHES THE BLADE: single slivers of very different length run on inward to 65 cm from the body's axis.
- THE TONE: white only at the outer edge and the front (and, in the first 0.05 s, on the front half of three slivers of the outer third);
  the rest is steel grey matter, lighter and darker along the path, and its gaps are a third wider from 0.04 s after the blade passed.
- IT GROWS: no longer than 110 degrees behind the front, and before the front has gone 25 degrees only the outer line. The strip itself
  begins where the fast part begins, so the band can never be longer than the way the blade has gone.

`u` runs along the tip's way (0 where the fast part begins, 1 where it ends), `v` from the band's inner end (0) to the tip (1); a picture
reaches 1.2 of each. A MOMENT IS A TIME OF THE CLIP, counted from where the blade's fast part begins, at the speed the clip was made at:
each place ages from when the blade passed it. While the blade runs, the game takes the moment whose front is nearest to where the tip is seen.

THE THREE COLOURS OF THE PICTURE ARE NUMBERS (`swing_layout.py`): red the white light, green how light the covering matter is, blue how much
it covers.
"""
from __future__ import annotations

import json
import math
import pathlib
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
# THE LAYOUT IS IN A FILE OF ITS OWN, without numpy and Pillow, because the editor's script reads it too.
from swing_layout import BANDS, CELL, COLOURS, COLUMNS, EDGE_WEIGHT, FOLDER, FRONT_AT, LASTS, MOMENTS, MOST_LIGHT, REACH, ROWS, SHEETS, STEP  # noqa: E402, F401

#: The drawing's own blade needs this long for its way, and its front runs so: 1 - (1 - t / RUNS) ** 1.6.
RUNS = 0.07
#: The band is at its width this many metres behind the front (it was half a metre: the hand's end of the front stood 50 degrees back).
OPENS_M = 0.10
#: THE HEADS: how far behind the blade's line a sliver's head may end, and how far the hand's end may (degrees).
HEADS_APART_DEG, HAND_END_DEG = 20.0, 15.0
#: SINGLE SLIVERS INWARD OF THE DENSE PART: (v of its head, degrees long, cm wide, how opaque, grey of 255, cm it drifts inward to its tail).
#: The innermost is 65 cm from the body's axis; no two are alike or evenly apart.
INNER = ((0.06, 38.0, 2.0, 0.36, 180, 2.0), (0.13, 86.0, 2.8, 0.30, 166, 5.0), (0.24, 17.0, 1.6, 0.40, 188, 1.0), (0.31, 61.0, 2.2, 0.28, 158, -3.0),
         (0.37, 28.0, 3.0, 0.37, 182, 4.0), (0.49, 74.0, 1.8, 0.32, 170, -2.0), (0.55, 45.0, 2.5, 0.39, 186, 3.0))
#: WHITE: from this v outward, and this many degrees behind the front; elsewhere the slivers are grey matter between these two (as light).
WHITE_FROM_V, WHITE_FRONT_DEG = 0.66, 20.0
GREY_LOW, GREY_HIGH = 0.235, 0.50
#: THREE SLIVERS OF THE OUTER THIRD ARE FULLY BRIGHT OVER THEIR FRONT HALF while the band is young: (v, degrees long, cm wide). Not beside
#: each other. Full until BRIGHT_UNTIL seconds, gone at BRIGHT_GONE.
BRIGHT = ((0.71, 62.0, 1.3), (0.83, 46.0, 1.0), (0.94, 70.0, 1.5))
BRIGHT_UNTIL, BRIGHT_GONE = 0.05, 0.10
#: The gaps that are there are this much wider from this long after the blade passed.
GAPS_FROM, WIDER = 0.04, 4.0 / 3.0
#: No longer than this behind the front; before the front has gone this far only the outer line.
LONGEST_DEG, LINE_ONLY_DEG = 110.0, 25.0
#: LOOSE THIN LINES OUTSIDE THE BAND: (cm outside the edge, begins at u, degrees long).
LOOSE = ((4.5, 0.30, 44.0), (7.0, 0.62, 26.0))

# WHAT EACH KIND IS MADE OF, as the accepted drawing has it. body: how it is built; hangs: matter that goes later than light does; streaks: how
# many slivers; edge_wide (m), edge_lasts (s); glow: how far the light spreads. The colours are in tools/swing_layout.py.
KINDS = {
    "War": {"most": 0.78, "built": "bands", "streaks": 92, "edge_wide": 0.014, "edge_lasts": 0.1, "glow": 0.35},
}
# THE SAME SLIVERS AS THE DRAWING'S: the same numbers drawn in the same order from the same seed.
rng = np.random.default_rng(7)
STREAKS = [dict(v=1.0 - rng.random() ** 1.9 * 0.97, wide=10 ** rng.uniform(math.log10(0.004), math.log10(0.03)), start=rng.uniform(-0.1, 0.8),
                long=rng.uniform(0.3, 1.3), strong=rng.random() ** 3.0, lives=rng.uniform(0.07, 0.17), drift=rng.normal(0.0, 0.11)) for _ in range(92)]
MASS = [dict(v=rng.uniform(0.45, 0.97), wide=rng.uniform(0.05, 0.09), start=rng.uniform(0.0, 0.5), long=rng.uniform(0.9, 1.6), strong=0.10, lives=rng.uniform(0.05, 0.08),
             drift=rng.normal(0.0, 0.05)) for _ in range(6)]
_FLECKS = [(rng.uniform(0.005, RUNS), rng.uniform(3.0, 9.0), rng.uniform(0.1, 0.7), rng.uniform(-0.6, 1.2), rng.uniform(0.1, 0.3), rng.random(), rng.uniform(0.0, 1.0),
            rng.uniform(0.25, 1.0), rng.uniform(-0.08, 0.03), rng.random()) for _ in range(40)]     # the drawing's flecks: sprites in the game, drawn here only to keep the order
BREAKS = sorted(rng.uniform(0.15, 0.95, 4))


def smooth(x):
    x = np.clip(x, 0.0, 1.0)
    return x * x * (3 - 2 * x)


def noise(u, v, nu, nv, seed):
    """Value noise over (u, v) in 0..1, nu cells along and nv across: drawn out along the path when nu is small against nv."""
    g = np.random.default_rng(seed).random((nv + 2, nu + 2)).astype(np.float32)
    x, y = np.clip(u, 0, 1) * nu, np.clip(v, 0, 1) * nv
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    a, b = smooth(x - i), smooth(y - j)
    return (g[j, i] * (1 - a) + g[j, i + 1] * a) * (1 - b) + (g[j + 1, i] * (1 - a) + g[j + 1, i + 1] * a) * b


def bands() -> dict:
    return json.loads(BANDS.read_text(encoding="utf-8"))


def share_at(band: dict, second: float) -> float:
    """How much of its way the tip has gone this long after the fast part began."""
    return float(np.interp(second, np.linspace(0.0, band["ends"] - band["begins"], len(band["share"])), band["share"]))


def lanes(which: int, band_cm: float = 85.0):
    """THE SLIVERS' HEADS: the band across, cut into lanes of 2 to 9 cm, and how many degrees behind the blade's line each lane's head ends.

    Irregular: 7 to 20 degrees, drawn anew for each lane; three or four lanes of the outer half reach to within 2 degrees of the line and so
    stand 5 to 10 degrees before their neighbours; the lane at the tip ends on the line itself. Returns (the lanes' edges in v, their degrees).
    """
    drawn = np.random.default_rng(71 + which)
    edges = [0.0]
    while edges[-1] < 1.0:
        edges.append(edges[-1] + drawn.uniform(2.0, 9.0) / band_cm)
    edges[-1] = 1.0
    if edges[-1] - edges[-2] < 2.0 / band_cm:
        del edges[-2]
    edges = np.asarray(edges)
    behind = drawn.uniform(7.0, HEADS_APART_DEG, len(edges) - 1)
    middles = (edges[:-1] + edges[1:]) / 2.0
    outer = [index for index in range(1, len(behind) - 2) if middles[index] > 0.5]
    # THREE OR FOUR OF THEM, never two beside each other, one or two lanes between.
    leading, index = [], outer[0] + int(drawn.integers(0, 2))
    while index <= outer[-1] and len(leading) < 3 + which % 2:
        leading.append(index)
        index += 2 + int(drawn.integers(0, 2))
    if len(leading) < 3:
        leading = outer[::2][:3]
    for index in leading:
        behind[index] = max(min(behind[index - 1], behind[index + 1]) - drawn.uniform(5.0, 10.0), drawn.uniform(0.0, 2.0))
    behind[-1] = 0.0
    behind[middles < 0.3] = np.minimum(behind[middles < 0.3], HAND_END_DEG - 3.0)
    return edges, behind


def heads(which: int, v):
    """How many degrees behind the blade's line the band's front stands at each v: each lane's head is a point, 3 degrees long."""
    edges, behind = lanes(which)
    lane = np.clip(np.searchsorted(edges, np.clip(v, 0.0, 1.0), side="right") - 1, 0, len(behind) - 1)
    middle, half = (edges[lane] + edges[lane + 1]) / 2.0, (edges[lane + 1] - edges[lane]) / 2.0
    pointed = 3.0 * np.abs(v - middle) / half
    # THE TIP'S OWN LANE ENDS ON THE LINE at the edge itself, and is pointed inward only.
    pointed = np.where(lane == len(behind) - 1, 3.0 * np.clip(edges[-1] - v, 0.0, None) / (2.0 * half), pointed)
    return np.clip(behind[lane] + pointed, 0.0, HEADS_APART_DEG).astype(np.float32)


def widen_gaps(light, in_band, cm, seen=0.12):
    """THE GAPS THAT ARE THERE ALREADY, A THIRD WIDER: a gap is where the slivers' light is under `seen` between two places where it is not.

    How far each side gives way is found by measuring, because thin slivers go out as their gaps grow and two gaps become one: the first
    reach at which the gaps' mean width is a third more is taken, mixed with the one before so that the mean is a third more. Returns the
    light, and (the gaps' mean width before, after) in cm.
    """
    def widths(mask):
        found = []
        for column in mask.T[::4]:
            where = np.flatnonzero(column)
            if len(where) > 1:
                runs = np.diff(where) - 1
                found.extend(runs[runs > 0])
        return float(np.mean(found)) if found else 0.0
    inside = in_band > 0.3
    before = widths((light > seen) & inside)
    if before <= 0.0:
        return light, (0.0, 0.0)
    out, was, was_width = light.copy(), light, before
    for shift in range(1, 8):
        out[shift:] = np.minimum(out[shift:], light[:-shift])
        out[:-shift] = np.minimum(out[:-shift], light[shift:])
        now = widths((out > seen) & inside)
        if now >= before * WIDER:
            part = (before * WIDER - was_width) / max(now - was_width, 1e-6)
            mixed = was + (out - was) * part
            return mixed, (before * cm, widths((mixed > seen) & inside) * cm)
        was, was_width = out.copy(), now
    return out, (before * cm, was_width * cm)


def moment(kind: str, band: dict, second: float, which: int = 0, cell=CELL):
    """One moment of the sheet, drawn round its front: (how much is covered, how light what covers is as 0..1 between the kind's `Dark` and
    `Pale`, the white light in slivers' units), each `cell[1]` high and `cell[0]` wide. The blade's line is at `FRONT_AT` of u."""
    return drawn(kind, band, second, which, cell)[:3]


#: How many times finer than a cell the band is drawn across before it is laid together: a gap is only a few of a cell's points wide.
FINER = 3


def drawn(kind: str, band: dict, second: float, which: int = 0, cell=CELL):
    """`matter`, drawn `FINER` times finer across and laid together into the cell's own points."""
    cover, value, light, gaps = matter(kind, band, second, which, (cell[0], cell[1] * FINER))
    def together(a):
        return a.reshape(cell[1], FINER, cell[0]).mean(axis=1)
    covered = together(cover)
    return covered, np.where(covered > 0.004, together(value * cover) / np.maximum(covered, 1e-4), 0.5), together(light), gaps


def matter(kind: str, band: dict, second: float, which: int = 0, cell=CELL):
    """`moment`, and what was measured while drawing it: the gaps' mean width before and after they were widened (cm)."""
    k = KINDS[kind]
    wide_m, arc, turn = band["band_cm"] / 100.0, band["length_cm"] / 100.0, abs(band["turns_deg"])
    last = band["ends"] - band["begins"]
    f = share_at(band, min(second, last))
    after = max(second - last, 0.0)                            # since the blade stopped
    go = 0.16 * (1.0 - math.exp(-after * 14.0))                # after the blade has stopped the slivers go on a little
    # ROUND THE FRONT: the picture's own u, and the strip's u of the same place at this moment.
    upic, v = np.meshgrid((np.arange(cell[0], dtype=np.float32) + 0.5) / cell[0] * REACH, (np.arange(cell[1], dtype=np.float32) + 0.5) / cell[1] * REACH)
    u = upic - FRONT_AT + f
    there = smooth(u / 0.03)                                   # the strip begins where the fast part begins
    out = (v - 1.0) * wide_m                                   # metres outside the tip's own line (inside it below nought)
    vv, uu = np.clip(v, 0, 1), np.clip(u, 0, 1)
    # EACH PLACE'S OWN TIME in the drawing: the drawing's time when its front was here, and on from there.
    passed = np.interp(uu, band["share"], np.linspace(0.0, last, len(band["share"])))
    t = second - (passed - RUNS * (1.0 - (1.0 - uu) ** (1.0 / 1.6)))
    age = second - passed                                      # seconds since the blade passed this place
    behind_deg = (FRONT_AT - upic) * turn - heads(which, vv)   # degrees behind this lane's head
    behind = behind_deg / turn * arc                           # the same in metres along the outer edge
    tail = smooth((LONGEST_DEG - behind_deg - go * turn) / 30.0)       # cut to a point: never longer than 110 degrees
    thins = 1.0 - 0.8 * smooth((t - 0.075) / 0.1)
    wide = wide_m * smooth(behind / OPENS_M) ** 0.8 * (0.12 + 0.88 * smooth(u / 0.6) ** 1.3) * thins * tail ** 0.7
    seeds = 100 * which
    torn = noise(u / REACH, vv, 26, 7, 3 + seeds)
    in_band = smooth((out + wide + 0.10 * (torn - 0.5)) / 0.05) * smooth((0.012 - out) / 0.02) * (behind > 0) * (u > -0.02)
    along = noise(u / REACH, vv, 4, 80, 11 + seeds) * 0.6 + noise(u / REACH, vv, 11, 34, 12 + seeds) * 0.4      # drawn out along the path: threads, no slabs
    eaten = (t - 0.075) / 0.1 + 0.5 * (1.0 - uu) - 0.12
    left = smooth((along - eaten) / 0.16)
    # SOFT BANDS ALONG THE PATH ITSELF: its inner side frays into threads.
    made = smooth((noise(u / REACH, vv, 3, 22, 31 + seeds) * 0.65 + noise(u / REACH, vv, 5, 60, 32 + seeds) * 0.35 - 0.62 + 0.55 * vv ** 1.5) / 0.12) * (0.10 + 0.50 * vv ** 2.0)
    body = in_band * left * made * smooth((0.2 - t) / 0.09) * (0.55 + 0.45 * np.exp(-np.clip(behind, 0, None) / 0.8))
    # AT THE FRONT THE OUTER THIRD IS A THING AND NOT LINES: 0.6 to 0.8 opaque.
    dense = in_band * smooth((vv - 0.62) / 0.1) * np.exp(-np.clip(behind, 0, None) / 0.7) * (0.6 + 0.2 * along) * left * smooth((0.13 - t) / 0.06)
    cover = np.clip(np.maximum(body, dense), 0, k["most"])
    light = np.zeros(u.shape, np.float32)
    thinnest = 0.6 * REACH * wide_m / cell[1]                  # no sliver is thinner than the picture can hold
    slivers = STREAKS[which * 37:] + STREAKS[:which * 37]
    lead = f - heads(which, vv) / turn
    for s in slivers[:k["streaks"]] + (MASS if k["streaks"] else []):
        a, b = s["start"] + go, s["start"] + s["long"] / arc + go
        part = np.clip((u - a) / (b - a), 0.0, 1.0)            # 0 at its tail, 1 at its head
        lies = -wide_m * (1.0 - s["v"]) * (0.5 + 0.5 * thins) + 0.10 * go + s["drift"] * (part - 0.5) * s["long"] / 1.5
        # IT GOES OUT BY GETTING THINNER, never by breaking into short pieces; pointed at both ends, its head the brighter.
        fade = np.clip(1.0 - np.clip(t - 0.05, 0.0, None) / s["lives"], 0.0, 1.0)
        shape = np.clip(4.0 * part ** 1.4 * (1.0 - part ** 1.4), 0.0, 1.0) ** 0.8 * (u > a) * (u < np.minimum(b, lead + go))
        across = np.exp(-0.5 * ((out - lies) / np.maximum(s["wide"] * shape * fade ** 0.8, thinnest)) ** 2)
        near = 0.45 + 1.3 * np.exp(-np.clip(behind, 0, None) / 0.45) if after <= 0.02 else 1.0      # the mass of light is just behind the front
        light += shape ** 0.5 * across * (0.05 + 1.5 * s["strong"]) * fade ** 0.5 * near * (in_band > 0.02 if after < 0.02 else 1.0)
    light *= tail * there
    wider, gaps = widen_gaps(light, in_band, REACH * band["band_cm"] / cell[1])
    light = light + (wider - light) * smooth((age - GAPS_FROM) / 0.012)
    cover = cover * (0.3 + 0.7 * smooth(light / 0.12)) * tail ** 0.5
    # SINGLE SLIVERS RUN ON INWARD TO 65 CM, their heads on the front, of very different length.
    single, single_grey = np.zeros(u.shape, np.float32), np.zeros(u.shape, np.float32)
    for at, long, wide_cm, opaque, value, drifts in INNER:
        long = long * (1.0 - float(smooth(after / 0.10)))
        part = np.clip(1.0 - behind_deg / max(long, 0.01), 0.0, 1.0)                    # 1 at its head, 0 at its tail
        lies = at * wide_m - wide_m + drifts / 100.0 * (1.0 - part) + 0.012 * np.sin(u * 37.0 + at * 50.0)
        thick = wide_cm / 100.0 * part ** 0.6 * (0.55 + 0.45 * smooth(behind_deg / 5.0)) * np.clip(1.0 - (age - 0.05) / 0.11, 0.0, 1.0)
        one = np.exp(-0.5 * ((out - lies) / np.maximum(thick, thinnest * 0.5)) ** 2) * (behind_deg > 0) * (part > 0) * (thick > 0) * opaque * there
        single_grey = np.where(one > single, lin(value / 255.0), single_grey)
        single = np.maximum(single, one)
    # ONE HARD LIGHT AT THE OUTER EDGE, brightest at the front, broken in four places; a second faint line outside it; loose thin lines.
    gone = np.clip(1.0 - t / k["edge_lasts"], 0.0, 1.0)
    broken = np.ones_like(u)
    for at in BREAKS:
        broken *= smooth((np.abs(u - (at + 0.13 * which) % 1.0) - 0.012) / 0.012)
    hard = np.exp(-0.5 * (out / k["edge_wide"]) ** 2) * (behind > 0) * (u > 0) * np.exp(-np.clip(behind, 0, None) / 0.9) * broken * gone ** 0.7 * tail * smooth(u / 0.1)
    second_line = (np.exp(-0.5 * ((out - 0.115) / 0.008) ** 2) * (behind > 0.18) * (u > 0.05) * np.exp(-np.clip(behind - 0.18, 0, None) / 0.7)
                   * np.clip(1.0 - t / 0.14, 0.0, 1.0))
    loose = np.zeros(u.shape, np.float32)
    for off, begins, long in LOOSE[:2 - which % 2]:
        part = np.clip((u - begins) * turn / long, 0.0, 1.0)
        shape = (4.0 * part * (1.0 - part)) ** 0.6 * (part > 0) * (part < 1)
        loose += np.exp(-0.5 * ((out - off / 100.0 - 0.01 * part) / 0.006) ** 2) * shape * (u < f) * np.clip(1.0 - age / 0.14, 0.0, 1.0) * 0.55
    edge = hard + (0.16 * second_line + loose) * tail
    # THE TONE. White where the outer edge is and at the front; elsewhere the slivers are matter, as solid as the filmed band was white, in
    # a grey that follows how much light the filmed band had there and its own grain along the path: threads, never an even sheet.
    white = np.maximum(smooth((vv - WHITE_FROM_V) / 0.3) ** 1.3, smooth((WHITE_FRONT_DEG - behind_deg) / 15.0) * (behind_deg > 0) * smooth((vv - 0.25) / 0.3))
    white = white * smooth((0.12 - age) / 0.06)
    mass = (1.0 - np.exp(-light / 0.09)) * 0.94 * (0.66 + 0.34 * smooth((along - 0.38) / 0.25))
    mass_grey = GREY_LOW + (GREY_HIGH - GREY_LOW) * np.clip(0.55 * np.log(np.maximum(light, 1e-4) / 0.3) / np.log(3.2 / 0.3) + 1.5 * (along - 0.42), 0.0, 1.0)
    lit = light * white
    # THREE SLIVERS OF THE OUTER THIRD, FULLY BRIGHT OVER THEIR FRONT HALF WHILE THE BAND IS YOUNG.
    young = float(smooth((BRIGHT_GONE - second) / (BRIGHT_GONE - BRIGHT_UNTIL)))
    for at, long, wide_cm in BRIGHT:
        part = np.clip(1.0 - behind_deg / long, 0.0, 1.0)
        thick = wide_cm / 100.0 * (0.35 + 0.65 * smooth((part - 0.5) / 0.25))
        lit = lit + 3.4 * young * smooth((part - 0.5) / 0.1) * np.exp(-0.5 * ((out - (at - 1.0) * wide_m) / thick) ** 2) * (behind_deg > 0) * there * (mass > 0.3)
    # BEFORE THE FRONT HAS GONE 25 DEGREES ONLY THE OUTER LINE.
    if f * turn < LINE_ONLY_DEG:
        cover, mass, lit, single = cover * 0, mass * 0, lit * 0, single * 0
    ends = float(smooth((LASTS - second) / 0.03))              # nothing is left in the last moment
    if k["glow"]:
        edge = edge + k["glow"] * blur(edge, 2.0)
        lit = lit + 0.5 * k["glow"] * blur(lit, 4.0)
    cover, mass, single = cover * ends, mass * ends, single * ends
    # WHAT COVERS, laid over each other: the body, the slivers as matter, the single slivers. Its grey is what is left on top.
    covered = 1.0 - (1.0 - cover) * (1.0 - mass) * (1.0 - single)
    grey = (BODY_GREY * cover * (1.0 - mass) + mass_grey * mass) * (1.0 - single) + single_grey * single
    dark, pale = GREYS
    value = np.clip((grey / np.maximum(covered, 1e-4) - dark) / (pale - dark), 0.0, 1.0)
    return covered, np.where(covered > 0.004, value, 0.5), np.clip((lit + EDGE_WEIGHT * edge) * ends, 0.0, MOST_LIGHT), gaps


#: The body's own grey, and the two greys the picture's green runs between (as light, the middle one of the kind's three colours).
BODY_GREY = 0.31
GREYS = (COLOURS["War"]["Dark"][1], COLOURS["War"]["Pale"][1])


def blur(a, most):
    """Spread by about 3 cm, as the drawing's glow is."""
    return np.asarray(Image.fromarray(np.uint8(np.clip(a / most, 0, 1) * 255)).filter(ImageFilter.GaussianBlur(4))).astype(np.float32) / 255 * most


def times() -> list[float]:
    return [STEP * (index + 1) for index in range(MOMENTS)]


def sheet(name: str) -> Image.Image:
    kind, band, which = SHEETS[name]
    measured = bands()[band]
    whole = Image.new("RGB", (CELL[0] * COLUMNS, CELL[1] * ROWS))
    for index, second in enumerate(times()):
        cover, value, light = moment(kind, measured, second, which)
        cell = np.stack([np.sqrt(light / MOST_LIGHT), value, cover], -1)
        # v = 0 IS THE PICTURE'S TOP ROW, as a model's second coordinate counts.
        whole.paste(Image.fromarray(np.uint8(np.clip(cell, 0, 1) * 255 + 0.5)), (index % COLUMNS * CELL[0], index // COLUMNS * CELL[1]))
    return whole


def cell_shown(band: dict, second: float) -> float:
    """Which moment the game shows this long after the blade became fast, counted in cells: `FCataclysmSwingBand::CellShownAt`.

    WHILE THE FRONT RUNS, ONE MOMENT AND NOT TWO MIXED: the slivers lie where they were left, so in two neighbouring moments they stand
    differently to the front, and a mix would draw each twice. After it nothing moves any more, and what thins is mixed from one moment to
    the next.
    """
    cell = second / STEP - 1.0
    return float(math.floor(cell + 0.5)) if second < band["ends"] - band["begins"] else cell


def read(picture: Image.Image, at: float):
    """What the material shows at a moment that is no whole number: the two neighbouring cells, mixed. `at` counts cells, 0 the first.
    (how much is covered, how light it is as 0..1, the white light)."""
    def one(index):
        if not 0 <= index < MOMENTS:
            return np.zeros((CELL[1], CELL[0], 3), np.float32)
        x, y = index % COLUMNS * CELL[0], index // COLUMNS * CELL[1]
        return np.asarray(picture.crop((x, y, x + CELL[0], y + CELL[1]))).astype(np.float32) / 255
    low = math.floor(at)
    mixed = one(low) * (1 - (at - low)) + one(low + 1) * (at - low)
    return mixed[..., 2], mixed[..., 1], mixed[..., 0] ** 2 * MOST_LIGHT


def on_strip(band: dict, front: float, u):
    """Where the strip's place `u` lies in the picture when the tip has gone `front` of its way: `M_FX_Swing`'s own sum."""
    return u - front + FRONT_AT


def lin(a): return np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)
def srgb(a): return np.where(a <= 0.0031308, a * 12.92, 1.055 * np.clip(a, 0, None) ** (1 / 2.4) - 0.055)


def colours(kind: str, cover, value, light, under):
    """What the material makes of the three numbers over what is behind, as light: `LOOK` of `tools/generate_swing_bands.py`."""
    look = COLOURS[kind]
    dark, pale, lit = (np.asarray(look[key], np.float32) for key in ("Dark", "Pale", "Light"))
    return under * (1.0 - cover[..., None]) + cover[..., None] * (dark + (pale - dark) * value[..., None]) + light[..., None] * lit


def numbers(name: str) -> list[dict]:
    """WHAT CAN BE COUNTED IN EACH MOMENT of a sheet as it is drawn: how much of what is seen is white (above 220 of 255 over the film's
    floor), how many degrees long it is in its outer half, the gaps' mean width before and after, and how far its heads stand apart."""
    kind, band_name, which = SHEETS[name]
    band = bands()[band_name]
    turn = abs(band["turns_deg"])
    floor = lin(np.array([88.0, 80.0, 72.0], np.float32) / 255.0)
    found = []
    for second in times():
        cover, value, light, gaps = drawn(kind, band, second, which)
        seen_as = srgb(np.clip(colours(kind, cover, value, light, floor), 0, 1)).mean(axis=2) * 255.0
        seen = seen_as > 88.0 + 14.0
        rows = np.arange(CELL[1])
        outer = seen[(rows >= CELL[1] * 0.5 / REACH) & (rows < CELL[1] / REACH)]
        columns = np.flatnonzero(outer.any(axis=0))
        found.append({"second": second, "front_deg": share_at(band, min(second, band["ends"] - band["begins"])) * turn,
                      "white": float((seen_as > 220.0).sum()) / max(int(seen.sum()), 1), "seen": int(seen.sum()),
                      "long_deg": float((columns[-1] - columns[0] + 1) / CELL[0] * REACH * turn) if len(columns) else 0.0, "gaps_cm": gaps})
    return found


# ------------------------------------------------------------------ SEEN FROM THE GAME'S CAMERA, before anything is in the engine
#: The player's camera looks 60 degrees down (`CataclysmPlayerCharacter.cpp`, the boom's turn). Points a metre in the picture; a panel.
DOWN, PPM, PANEL = math.radians(60.0), 160.0, (720, 560)


def seen(name: str, picture: Image.Image, second: float, faces: float) -> Image.Image:
    """The band `second` after the fast part began (at the clip's own speed), the body facing `faces` degrees (0 away from the camera, 90 to the
    picture's right), with the blade where the clip has it then."""
    kind, band_name, _ = SHEETS[name]
    band = bands()[band_name]
    front = share_at(band, min(second, band["ends"] - band["begins"]))
    cover, value, light = read(picture, cell_shown(band, second))
    rows = np.asarray(band["rows"], np.float32)                               # (along, across, 3), the mesh's space
    across, along = np.asarray(band["across"], np.float32), np.asarray(band["along"], np.float32)
    dense = 2
    u, v = np.meshgrid((np.arange(CELL[0] * dense) + 0.5) / (CELL[0] * dense) * REACH, (np.arange(CELL[1] * dense) + 0.5) / (CELL[1] * dense) * REACH)
    fi = np.clip(np.interp(u, along, np.arange(len(along))), 0, len(along) - 1.001)
    fj = np.clip(np.interp(v, across, np.arange(len(across))), 0, len(across) - 1.001)
    i, j = fi.astype(int), fj.astype(int)
    a, b = (fi - i)[..., None], (fj - j)[..., None]
    place = (rows[i, j] * (1 - a) + rows[i + 1, j] * a) * (1 - b) + (rows[i, j + 1] * (1 - a) + rows[i + 1, j + 1] * a) * b

    def to_picture(points):
        # THE MESH'S +Y IS FORWARD AND ITS -X THE RIGHT; the world's X is where the camera looks, its Y the picture's right.
        turn = math.radians(faces)
        forward, right, up = points[..., 1] / 100.0, -points[..., 0] / 100.0, points[..., 2] / 100.0
        x, y = forward * math.cos(turn) - right * math.sin(turn), forward * math.sin(turn) + right * math.cos(turn)
        return PANEL[0] * 0.5 + y * PPM, PANEL[1] * 0.62 - (x * math.sin(DOWN) + up * math.cos(DOWN)) * PPM

    floor = lin(np.array([90, 82, 75], np.float32) / 255)
    img = np.broadcast_to(floor, (PANEL[1], PANEL[0], 3)).copy()
    # THE BODY: a dark shape where it stands, a line to where it faces, and the blade as a pale line.
    marks = Image.new("L", PANEL, 0)
    pen = ImageDraw.Draw(marks)
    feet = to_picture(np.array([0.0, 0.0, 0.0]))
    head = to_picture(np.array([0.0, 0.0, 175.0]))
    pen.line((*feet, *head), fill=200, width=26)
    pen.line((*to_picture(np.array([0.0, 0.0, 140.0])), *to_picture(np.array([0.0, 45.0, 140.0]))), fill=255, width=6)
    img = img * (1 - 0.85 * np.asarray(marks, np.float32)[..., None] / 255) + 0.85 * np.asarray(marks, np.float32)[..., None] / 255 * np.array([0.03, 0.03, 0.035])
    x, y = to_picture(place)
    px, py = np.round(x).astype(int), np.round(y).astype(int)
    # THE PICTURE'S PLACE OF EACH PLACE OF THE STRIP, as the material lays it: round the front.
    in_picture = on_strip(band, front, u)
    ok = (px >= 0) & (px < PANEL[0]) & (py >= 0) & (py < PANEL[1]) & (in_picture >= 0.0) & (in_picture < REACH)
    take = (np.clip(v / REACH * CELL[1], 0, CELL[1] - 1).astype(int), np.clip(in_picture / REACH * CELL[0], 0, CELL[0] - 1).astype(int))
    sums = np.zeros((PANEL[1], PANEL[0], 4), np.float32)
    for channel, what in enumerate((cover[take], value[take] * cover[take], light[take], np.ones_like(u, np.float32))):
        np.add.at(sums[..., channel], (py[ok], px[ok]), what[ok])
    count = np.maximum(sums[..., 3], 1.0)
    covers, lit = sums[..., 0] / count, sums[..., 2] / count
    img = colours(kind, covers, sums[..., 1] / count / np.maximum(covers, 1e-4), lit, img)
    out = Image.fromarray(np.uint8(np.clip(srgb(np.clip(img, 0, 1)), 0, 1) * 255))
    # THE BLADE where the clip has it at this time: its grip and its tip.
    at = min(front * (len(along) - 1) / along[-1], len(along) - 1.001)
    low = int(at)
    blades = np.asarray(band["blades"], np.float32)
    grip, tip = (blades[low, c] * (1 - (at - low)) + blades[low + 1, c] * (at - low) for c in (0, 1))
    ImageDraw.Draw(out).line((*to_picture(grip), *to_picture(tip)), fill=(235, 235, 240), width=3)
    ImageDraw.Draw(out).text((8, 6), f"{name}  {second:.2f} s  faces {faces:.0f}", fill=(255, 228, 150))
    return out


def show(out: str, name: str) -> None:
    picture = sheet(name)
    moments, facings = (0.03, 0.06, 0.1, 0.15, 0.2, 0.3), (90.0, 0.0, -90.0, 180.0)
    whole = Image.new("RGB", (PANEL[0] * len(moments), PANEL[1] * len(facings)))
    for row, faces in enumerate(facings):
        for column, second in enumerate(moments):
            whole.paste(seen(name, picture, second, faces), (column * PANEL[0], row * PANEL[1]))
    whole.save(out, quality=92)
    whole.resize((whole.width // 3, whole.height // 3), Image.LANCZOS).save(out.replace(".jpg", "_small.jpg"), quality=90)


if __name__ == "__main__":
    if sys.argv[1:2] == ["pack"]:
        for name in SHEETS:
            sheet(name).save(FOLDER / f"T_FX_Swing_{name}.png")
            print(f"wrote T_FX_Swing_{name}.png: {MOMENTS} moments of {CELL[0]} x {CELL[1]}, one every {STEP * 1000:.2f} ms")
    elif sys.argv[1:2] == ["check"]:
        other = []
        for name in SHEETS:
            file = FOLDER / f"T_FX_Swing_{name}.png"
            if not file.is_file() or not np.array_equal(np.asarray(Image.open(file).convert("RGB")), np.asarray(sheet(name).convert("RGB"))):
                other.append(file.name)
        print(f"{len(SHEETS) - len(other)} of {len(SHEETS)} pictures are what this draws" + (f"; NOT: {', '.join(other)}" if other else ""))
        sys.exit(1 if other else 0)
    elif sys.argv[1:2] == ["show"]:
        show(sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else next(iter(SHEETS)))
    elif sys.argv[1:2] == ["numbers"]:
        for name in sys.argv[2:] or SHEETS:
            edges, behind = lanes(SHEETS[name][2])
            print(f"{name}: {len(behind)} lanes, heads {behind.min():.0f} to {behind.max():.0f} degrees behind the blade's line: {' '.join(f'{one:.0f}' for one in behind)}")
            for one in numbers(name):
                print(f"   {one['second']:.4f} s  front {one['front_deg']:5.1f} deg  white {one['white'] * 100:4.1f}%  long {one['long_deg']:5.1f} deg  "
                      f"gaps {one['gaps_cm'][0]:.1f} -> {one['gaps_cm'][1]:.1f} cm")
    else:
        sys.exit(__doc__)
