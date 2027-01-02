"""A sheet of plain drawings of one clip: 8 moments from the side and the same 8 from the game's camera.

    python light_sheet.py <folder> <out folder> <clip> [<clip> ...]

Drawn with numpy alone (no renderer, no graphics card), so it shows shape, weight and timing, not the look. The floor
has a line every metre that runs with the ground of a walk; a green dot marks a hand or foot that carries, a red one a
free one; the grey figure is 1.8 m high. Reads <folder>/body_1.npz and <folder>/moves/<clip>.npz (light_moves.py).
"""

import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parent))
import light_moves as lm  # noqa: E402

SUN = np.array((.35, -.6, .72)) / np.linalg.norm((.35, -.6, .72))
FRAME = {}
CELL = (640, 470)
GROUND = (52, 52, 56)


def camera(place, at, wide, size):
    place, at = np.asarray(place, float), np.asarray(at, float)
    z = (at - place) / np.linalg.norm(at - place)
    x = np.cross(z, (0, 0, 1))
    x /= np.linalg.norm(x)
    y = np.cross(x, z)
    focal = size[0] / 2 / np.tan(np.radians(wide) / 2)

    def project(p):
        q = np.atleast_2d(np.asarray(p, float)) - place
        depth = q @ z
        return np.c_[size[0] / 2 + focal * (q @ x) / depth, size[1] / 2 - focal * (q @ y) / depth, depth]
    return project, z


def draw(x, faces, project, way, image, colour):
    """Triangles onto a picture (height x width x 3, changed in place), the nearest in front. A triangle seen from behind is darker."""
    size = (image.shape[1], image.shape[0])
    a, b, c = (x[faces[:, k]] for k in range(3))
    n = np.cross(b - a, c - a)
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    behind = n @ way > 0
    col = colour * (.35 + .65 * np.clip(np.where(behind, -1, 1) * (n @ SUN), 0, 1))[:, None]
    col[behind] *= .35
    deep = np.full((size[1], size[0]), np.inf)
    t = project(x)[faces]
    lo, hi = np.floor(t[:, :, :2].min(1)).astype(int), np.ceil(t[:, :, :2].max(1)).astype(int)
    for i in np.flatnonzero((hi[:, 0] >= 0) & (hi[:, 1] >= 0) & (lo[:, 0] < size[0]) & (lo[:, 1] < size[1]) & (t[:, :, 2].min(1) > 1)):
        x0, y0, x1, y1 = max(lo[i, 0], 0), max(lo[i, 1], 0), min(hi[i, 0], size[0] - 1), min(hi[i, 1], size[1] - 1)
        if x1 < x0 or y1 < y0:
            continue
        xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + .5, np.arange(y0, y1 + 1) + .5)
        (ax, ay, az), (bx, by, bz), (cx, cy, cz) = t[i]
        area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay)
        if abs(area) < 1e-9:
            continue
        w1 = ((bx - xs) * (cy - ys) - (cx - xs) * (by - ys)) / area
        w2 = ((cx - xs) * (ay - ys) - (ax - xs) * (cy - ys)) / area
        w3 = 1 - w1 - w2
        z = w1 * az + w2 * bz + w3 * cz
        inside = (w1 >= -1e-6) & (w2 >= -1e-6) & (w3 >= -1e-6) & (z < deep[y0:y1 + 1, x0:x1 + 1])
        deep[y0:y1 + 1, x0:x1 + 1][inside] = z[inside]
        image[y0:y1 + 1, x0:x1 + 1][inside] = col[i] * 255


def font(size):
    try:
        return ImageFont.truetype("arial.ttf", size)
    except OSError:
        return ImageFont.load_default()


def figure(place):
    """A plain figure 1.8 m high: corners and triangles."""
    boxes = [((-22, -12, 0), (22, 12, 90)), ((-26, -14, 90), (26, 14, 150)), ((-11, -11, 150), (11, 11, 180))]
    x, f = [], []
    for lo, hi in boxes:
        k = len(x)
        x += [(a, b, c) for a in (lo[0], hi[0]) for b in (lo[1], hi[1]) for c in (lo[2], hi[2])]
        f += [(k + a, k + b, k + c) for a, b, c in ((0, 1, 3), (0, 3, 2), (4, 6, 7), (4, 7, 5), (0, 4, 5), (0, 5, 1), (2, 3, 7), (2, 7, 6), (0, 2, 6), (0, 6, 4), (1, 5, 7), (1, 7, 3))]
    return np.array(x, float) + place, np.array(f)


def cell(body, limbs, x, made, f, view):
    size = CELL
    if view == "side":
        y, z, wide = FRAME["side"]
        project, way = camera((1750, y, z + 10), (0, y, z), 27 * wide, size)
    else:                                                            # the fight's camera: 12 m away, sixty degrees down, from its front left
        at, wide = FRAME["game"]
        project, way = camera(at + 1200 * np.array((.5 * np.sin(.6), -.5 * np.cos(.6), .866)), at, 41 * wide, size)
    picture = Image.new("RGB", size, GROUND)
    pen = ImageDraw.Draw(picture)
    ran = made["travel"] * made["times"][f] / made["seconds"]
    for k in range(-12, 13):                                         # a line across the floor every metre, and one along its middle
        y = k * 100 + ran % 100
        a, b = project((-600, y, 0))[0], project((600, y, 0))[0]
        pen.line((a[0], a[1], b[0], b[1]), fill=(84, 84, 90), width=1)
    a, b = project((0, -1200, 0))[0], project((0, 1200, 0))[0]
    pen.line((a[0], a[1], b[0], b[1]), fill=(84, 84, 90), width=1)
    image = np.asarray(picture).astype(float)
    px, pf = figure((300, -380, 0))
    draw(px, pf, project, way, image, np.full((len(pf), 3), .34))
    draw(x, body["faces"], project, way, image, np.full((len(body["faces"]), 3), .62))
    picture = Image.fromarray(np.clip(image, 0, 255).astype(np.uint8))
    pen = ImageDraw.Draw(picture)
    for limb, (_, _, _, end) in lm.LIMBS.items():
        p = project(made["place"][f, limbs[end]])[0]
        on = bool(made["carries_" + limb][f])
        pen.ellipse((p[0] - 5, p[1] - 5, p[0] + 5, p[1] + 5), fill=(60, 230, 90) if on else (235, 70, 60))
    pen.text((6, 4), f"{made['times'][f]:.2f} s", fill=(255, 255, 255), font=font(20))
    return picture


def sheet(folder, out, name):
    body = np.load(f"{folder}/body_1.npz")
    skeleton = lm.Body(folder)
    made = dict(np.load(f"{folder}/moves/{name}.npz"))
    seconds, loops, blow, metres = lm.CLIPS[name]
    made["seconds"] = seconds
    n = len(made["times"])
    moments = np.unique(np.round(np.linspace(0, n - 1, 8) if not loops else np.arange(8) * n / 8).astype(int))
    if blow is not None:                                             # the blow itself is one of the moments, with what leads up to it and what follows
        moments = np.unique(np.round(np.array([0, .45 * blow, blow - .3, blow - .1, blow, min(blow + .17, seconds), (blow + seconds) / 2, seconds]) * lm.FPS).astype(int) % n if loops
                            else np.round(np.array([0, .45 * blow, blow - .3, blow - .1, blow, blow + .17, (blow + seconds) / 2, seconds]) * lm.FPS).astype(int))
    low, high = np.full(3, 1e9), np.full(3, -1e9)                    # both cameras take in everything the clip reaches
    for f in moments:
        x = lm.moved(body["corners"], body["bone"], body["weight"], skeleton, made["turn"][f], made["place"][f])
        low, high = np.minimum(low, x.min(0)), np.maximum(high, x.max(0))
    low[2] = max(low[2], 0)
    middle, room = (low + high) / 2, high - low
    FRAME["side"] = (middle[1], max(middle[2], 235) if room[2] < 520 else middle[2], max(1.0, (room[1] + 90) / 830, (room[2] + 80) / 610))
    FRAME["game"] = (np.array((middle[0], middle[1], min(middle[2], 235.0))), max(1.0, (max(room) + 400) / 900))
    page = Image.new("RGB", (CELL[0] * 4, CELL[1] * 4 + 44), (20, 20, 22))                 # two rows from the side, then two from the fight's camera
    for k, f in enumerate(moments):
        x = lm.moved(body["corners"], body["bone"], body["weight"], skeleton, made["turn"][f], made["place"][f])
        for row, view in enumerate(("side", "game")):
            page.paste(cell(body, skeleton.index, x, made, f, view), (k % 4 * CELL[0], 44 + (2 * row + k // 4) * CELL[1]))
    text = f"{name}: {seconds} s" + (", loops" if loops else "") + (f", blow at {blow} s" if blow is not None else "") + (f", {metres} m a loop" if metres else "")
    ImageDraw.Draw(page).text((10, 8), text + ".  Upper half from its left side, lower half the fight's camera (12 m, sixty degrees down). Green dot: carries; red: free.", fill=(255, 255, 255), font=font(24))
    page.save(f"{out}/{name}.jpg", quality=88)
    print("SHEET", f"{out}/{name}.jpg", flush=True)


def main():
    folder, out, *names = sys.argv[1:]
    Path(out).mkdir(exist_ok=True)
    for name in names:
        sheet(folder, out, name)


if __name__ == "__main__":
    main()
