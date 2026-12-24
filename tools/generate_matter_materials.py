"""Draw four more pictures of our own, and build the materials the general effects and the enemies' effects wear beside `MI_FX_*`'s first ten.

    python tools/generate_matter_materials.py            # draw the pictures into game/SourceArt/Effects/
    python tools/generate_matter_materials.py --check    # compare the files with what this draws
    python tools/run_editor_python.py --allow-rendering tools/generate_matter_materials.py

IN THE EDITOR it imports the pictures and builds the instances of `M_FX_Sprite`. It builds from nothing: remove what it says exists.
`generate_effect_materials.py` has to have run: the parent material and the noise are its own.

    MI_FX_Billow    SMOKE AND DUST THAT IS SOFT. `MI_FX_Smoke` is eaten away as it grows old, which gives it a hard, grainy edge; at a
                    distance of eight metres it looked like splashed paint (the coordinating session, 2026-12-24). This one only thins
                    out, and one billow alone hides less than half of what is behind it.
    MI_FX_Slag      a lump of molten stone: plates of dark crust, and between them what still glows.
    MI_FX_Splash    molten stone that came down on the floor. It cools as its alpha falls: orange, dark red, black.
    MI_FX_Break     cracks that run out from the middle to the edge of a struck circle. ITS ALPHA IS HOW FAR THEY HAVE COME: the picture is
                    darker the farther out, and the material eats its darkest parts first.
"""
from __future__ import annotations

import argparse
import math
import pathlib
import random
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
try:
    import unreal
except ImportError:
    unreal = None
# THE EDITOR'S PYTHON HAS NO PILLOW and draws nothing. It lies beside this file, where the editor does not look by itself.
if unreal is None:
    import generate_effect_textures as drawing  # noqa: E402

SIZE = 256


def smoothly(low: float, high: float, value: float) -> float:
    t = min(1.0, max(0.0, (value - low) / (high - low)))
    return t * t * (3.0 - 2.0 * t)


def at_spot(noise: list[float], x: float, y: float) -> float:
    return noise[int((y + 1.0) / 2.0 * (SIZE - 1)) * SIZE + int((x + 1.0) / 2.0 * (SIZE - 1))]


def billow() -> list[float]:
    """Balls of three sizes that grow into one another, each lit from above, soft all round."""
    rng = random.Random(83)
    balls = [(0.0, -0.05, 0.62)]
    for count, out, size in ((6, 0.36, 0.40), (10, 0.52, 0.25)):
        for n in range(count):
            turn = (n + 0.6 * rng.random()) / count * math.tau
            balls.append((out * math.cos(turn), out * math.sin(turn), size * (0.8 + 0.4 * rng.random())))
    noise = drawing.clouds(97, 5, 5, 3)

    def at(x: float, y: float) -> float:
        thin, light, weight = 1.0, 0.0, 1e-6
        for bx, by, size in balls:
            dx, dy = (x - bx) / size, (y - by) / size
            inside = max(0.0, 1.0 - dx * dx - dy * dy)
            thin *= 1.0 - 0.75 * inside ** 1.3
            light += inside * inside * (0.62 + 0.38 * dy)
            weight += inside * inside
        there = (1.0 - thin) * drawing.fall(math.hypot(x, y), 0.6)
        return there * (0.35 + 0.65 * light / weight) * (0.55 + 0.8 * at_spot(noise, x, y))
    return drawing.drawn(at)


def plates(seed: int, count: int):
    """How far a place lies from the seam between the two nearest of so many plates, and which plate it is on."""
    rng = random.Random(seed)
    middles = [(rng.uniform(-0.9, 0.9), rng.uniform(-0.9, 0.9)) for _ in range(count)]

    def at(x: float, y: float) -> tuple[float, int]:
        near = sorted((math.hypot(x - mx, y - my), n) for n, (mx, my) in enumerate(middles))
        return near[1][0] - near[0][0], near[0][1]
    return at


def slag() -> list[float]:
    on, noise = plates(6, 24), drawing.clouds(31, 6, 6, 3)

    def at(x: float, y: float) -> float:
        far = drawing.angular(x, y, 17, 9)
        torn = at_spot(noise, x, y)
        body = smoothly(1.0, 0.94, far + 0.12 * (torn - 0.5))
        seam, plate = on(x + 0.24 * (torn - 0.5), y - 0.24 * (torn - 0.5))
        # WIDE SEAMS: about a third of the lump glows. The plates do not lie equally high, so some hide their seam.
        glows = 1.0 - smoothly(0.02, 0.065 + 0.035 * (plate % 3), seam)
        crust = 0.12 + 0.10 * torn + 0.05 * max(0.0, y)
        return body * max(crust, glows * (0.75 + 0.25 * torn))
    return drawing.drawn(at)


def splash() -> list[float]:
    """A flat patch with an uneven edge, and the drops that landed beside it. Longer tongues made it a leaf."""
    rng = random.Random(41)
    drops = [(out * math.cos(t), out * math.sin(t), size) for t, out, size in
             ((rng.random() * math.tau, 0.60 + 0.26 * rng.random(), 0.03 + 0.08 * rng.random()) for _ in range(12))]
    round_it, noise = drawing.clouds(47, 9, 9, 2), drawing.clouds(43, 6, 6, 4)

    def at(x: float, y: float) -> float:
        out, torn = math.hypot(x, y), at_spot(noise, x, y)
        # READ ALONG A CIRCLE, so that each direction has a length of its own.
        reach = 0.36 + 0.30 * at_spot(round_it, 0.62 * x / max(out, 1e-6), 0.62 * y / max(out, 1e-6)) + 0.34 * (torn - 0.5)
        inside = 1.0 - out / min(0.92, reach)
        for dx, dy, size in drops:
            inside = max(inside, 1.0 - math.hypot(x - dx, (y - dy) * 1.3) / size)
        return smoothly(0.0, 0.22, inside) * (0.40 + 0.25 * smoothly(0.0, 0.6, inside) + 0.75 * (torn - 0.35))
    return drawing.drawn(at)


def cracked() -> list[float]:
    """Eleven cracks from the middle to 0.96 of the picture's half width, each with side branches: hot and thin in the heart, dark beside it."""
    rng = random.Random(59)
    lines = []

    def run(x: float, y: float, turn: float, far: float, wide: float, branches: int) -> None:
        while math.hypot(x, y) < far:
            step = 0.07 + 0.05 * rng.random()
            to = turn + rng.uniform(-0.55, 0.55)
            nx, ny = x + step * math.cos(to), y + step * math.sin(to)
            if math.hypot(nx, ny) > 0.96:
                nx, ny = nx * 0.96 / math.hypot(nx, ny), ny * 0.96 / math.hypot(nx, ny)
            lines.append((x, y, nx, ny, wide * (1.0 - 0.55 * math.hypot(x, y))))
            x, y = nx, ny
            if branches and math.hypot(x, y) > 0.25 and rng.random() < 0.3:
                branches -= 1
                run(x, y, turn + rng.choice((-0.8, 0.8)), min(0.95, math.hypot(x, y) + 0.3), wide * 0.6, 0)
            if math.hypot(x, y) > 0.94:
                return
    for n in range(11):
        turn = (n + rng.uniform(-0.3, 0.3)) / 11 * math.tau
        run(0.0, 0.0, turn, 0.95, 0.026, 2)
    # EACH LINE IS DRAWN ONLY WHERE IT CAN BE SEEN: a whole picture for each of two hundred would take minutes.
    made = [0.0] * (SIZE * SIZE)
    for ax, ay, bx, by, wide in lines:
        about = wide * 2.6
        left, right = (max(0, int((v + 1.0) / 2.0 * SIZE) + d) for v, d in ((min(ax, bx) - about, 0), (max(ax, bx) + about, 2)))
        top, low = (max(0, int((1.0 - v) / 2.0 * SIZE) + d) for v, d in ((max(ay, by) + about, 0), (min(ay, by) - about, 2)))
        for row in range(top, min(SIZE, low)):
            for column in range(left, min(SIZE, right)):
                x, y = (column + 0.5) / SIZE * 2.0 - 1.0, 1.0 - (row + 0.5) / SIZE * 2.0
                t = min(1.0, max(0.0, ((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / max((bx - ax) ** 2 + (by - ay) ** 2, 1e-9)))
                away = math.hypot(x - ax - t * (bx - ax), y - ay - t * (by - ay)) / wide
                hot, dark = math.exp(-3.0 * away * away), smoothly(2.4, 1.2, away)
                value = max(0.92 * hot, 0.13 * dark) * (1.0 - 0.55 * math.hypot(x, y))
                made[row * SIZE + column] = max(made[row * SIZE + column], value)
    return made


#: What each picture shows, and the material that wears it with what differs from `M_FX_Sprite`'s own numbers.
PICTURES = {"T_FX_Billow": billow, "T_FX_Slag": slag, "T_FX_Splash": splash, "T_FX_Break": cracked}
INSTANCES = {
    "MI_FX_Billow": ("T_FX_Billow", "T_FX_Noise", {"NoiseSpeed": 0.15, "NoiseAmount": 0.25, "Wobble": 0.12, "Softness": 1.0, "Heat": 1.6, "Cover": 0.6}),
    "MI_FX_Slag": ("T_FX_Slag", "T_FX_Noise", {"NoiseScale": 0.8, "NoiseSpeed": 0.35, "NoiseAmount": 0.35, "Wobble": 0.0, "Softness": 0.1, "Heat": 24.0,
                                               "Cover": 1.0, "Falloff": 0.05, "FadeNear": 2.0}),
    "MI_FX_Splash": ("T_FX_Splash", "T_FX_Noise", {"NoiseScale": 0.7, "NoiseSpeed": 0.0, "NoiseAmount": 0.3, "Wobble": 0.0, "Softness": 1.0, "Heat": 1.0,
                                                   "Cover": 0.95, "Ramp": 1.0, "MainAt": 0.7, "FadeNear": 0.5}),
    "MI_FX_Break": ("T_FX_Break", "T_FX_Noise", {"NoiseAmount": 0.0, "NoiseSpeed": 0.0, "Wobble": 0.0, "Softness": 0.12, "Heat": 1.0,
                                                 "Cover": 0.95, "Ramp": 1.0, "MainAt": 0.62, "FadeNear": 0.5}),
}


def build() -> None:
    import generate_effect_materials as fx

    parent, noise = (unreal.EditorAssetLibrary.load_asset(path) or fx.stop(f"{path} is not there")
                     for path in (f"{fx.MATERIALS}/M_FX_Sprite", f"{fx.TEXTURES}/T_FX_Noise"))
    fx.PICTURES, fx.INSTANCES = dict.fromkeys(PICTURES, False), INSTANCES
    fx.instances(parent, fx.import_pictures() | {"T_FX_Noise": noise})
    unreal.log(f"Built {len(PICTURES)} textures and {len(INSTANCES)} instances.")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; fail if a file is not what this draws")
    check = parser.parse_args().check
    drawing.PICTURES = PICTURES
    wrong = []
    for name in PICTURES:
        path, made = drawing.FOLDER / f"{name}.png", drawing.picture(name)
        if not check:
            made.save(path)
            print(f"wrote {path.name}")
        elif not path.is_file() or drawing.Image.open(path).tobytes() != made.tobytes():
            wrong.append(path.name)
    print("Not what tools/generate_matter_materials.py draws: " + ", ".join(wrong) if wrong else f"{len(PICTURES)} pictures.")
    return 1 if wrong else 0


if __name__ == "__main__":
    if unreal is None:
        sys.exit(main())
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the materials raised {type(error).__name__}: {error}")
        sys.exit(1)
