"""Draw four more pictures of our own, and build the materials the general effects and the enemies' effects wear beside `MI_FX_*`'s first ten.

    python tools/generate_matter_materials.py            # draw the pictures into game/SourceArt/Effects/
    python tools/generate_matter_materials.py --check    # compare the files with what this draws
    python tools/run_editor_python.py --allow-rendering tools/generate_matter_materials.py

IN THE EDITOR it imports the pictures and builds the instances of `M_FX_Sprite`. It builds from nothing: remove what it says exists.
`generate_effect_materials.py` has to have run: the parent material and the noise are its own.

    MI_FX_Billow    SMOKE AND DUST THAT IS SOFT. `MI_FX_Smoke` is eaten away as it grows old, which gives it a hard, grainy edge; at a
                    distance of eight metres it looked like splashed paint (the coordinating session, 2026-12-24). This one only thins
                    out, and one billow alone hides less than half of what is behind it.
    MI_FX_Murk      the same billows, dense: a ball of black smoke.
    MI_FX_Slag      a lump of molten stone: large plates of dark crust, and what still glows only in the cracks between them.
    MI_FX_Splash    a drop of molten stone that came down on the floor, long in the direction it flew. It cools from its edge inward.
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


#: DUST THAT IS THE COLOUR OF THE FLOOR IT CAME FROM: at its lightest 110 of 255, or it looks like torn paper (2026-12-24).
DUST = "(float3(0.088, 0.081, 0.072) * (0.7 + rand(0.4)))"
#: What one picture needs more of than the others: its lines are two centimetres wide in a circle of two metres.
FINER = {"T_FX_Break": 512}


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
    """A FEW LARGE PLATES OF CRUST: two thirds of it are dark. The seams between them differ in width, and some are closed."""
    on, noise = plates(14, 11), drawing.clouds(31, 6, 6, 3)

    def at(x: float, y: float) -> float:
        far = drawing.angular(x, y, 17, 9)
        torn = at_spot(noise, x, y)
        body = smoothly(1.0, 0.95, far + 0.12 * (torn - 0.5))
        seam, plate = on(x + 0.20 * (torn - 0.5), y - 0.20 * (torn - 0.5))
        wide = 0.065 + 0.04 * (plate % 3)
        # DEEP: hottest in its middle, and the crust beside it still warm.
        glows = (1.0 - smoothly(0.25 * wide, wide, seam)) * (0.62 + 0.38 * torn)
        crust = 0.03 + 0.10 * torn * torn + 0.035 * (plate % 2) + 0.04 * max(0.0, y)
        return body * max(crust, glows)
    return drawing.drawn(at)


def splash() -> list[float]:
    """A DROP THAT RAN ON where it came down: heavy above, torn below, with two that came off it. Hottest in its middle, so the crust
    grows from its edge inward as it cools. It is drawn long: `tall` lies in the direction it flew."""
    edge, noise = drawing.clouds(47, 5, 4, 3), drawing.clouds(43, 6, 6, 4)

    def at(x: float, y: float) -> float:
        torn = at_spot(noise, x, y)
        up = (y + 0.94) / 1.88
        width = (0.22 + 0.52 * smoothly(0.0, 0.75, up)) * math.sqrt(max(0.0, 1.0 - max(0.0, (up - 0.62) / 0.38) ** 2)) * smoothly(0.0, 0.22, up)
        inside = 1.0 - abs(x + 0.30 * (at_spot(edge, 0.0, y) - 0.5)) / max(1e-6, width * (0.55 + 0.9 * at_spot(edge, x, y)))
        for dx, dy, size in ((0.42, -0.62, 0.13), (-0.38, -0.30, 0.10)):
            inside = max(inside, 1.0 - math.hypot(x - dx, (y - dy) * 0.7) / size)
        return smoothly(0.0, 0.12, inside) * drawing.fall(math.hypot(x, y) * 0.96, 0.12) * (0.22 + 0.62 * smoothly(0.05, 0.75, inside)) * (0.8 + 0.4 * (torn - 0.5))
    return drawing.drawn(at)


def cracked() -> list[float]:
    """BROKEN GROUND AND NO LIGHTNING: eleven cracks from the middle to 0.96 of the picture's half width, each between two dark, broken rims.
    They run out to nothing; only near the middle does anything glow in them, and in the outer third hardly a trace."""
    rng = random.Random(59)
    lines = []

    def run(x: float, y: float, turn: float, far: float, wide: float, branches: int) -> None:
        begin = math.hypot(x, y)
        while math.hypot(x, y) < far:
            step = 0.05 + 0.09 * rng.random()
            to = turn + rng.uniform(-0.75, 0.75)
            nx, ny = x + step * math.cos(to), y + step * math.sin(to)
            if math.hypot(nx, ny) > 0.955:
                nx, ny = nx * 0.955 / math.hypot(nx, ny), ny * 0.955 / math.hypot(nx, ny)
            left = 1.0 - (math.hypot(x, y) - begin) / max(0.05, far - begin)
            lines.append((x, y, nx, ny, wide * (0.30 + 0.70 * left) * rng.uniform(0.7, 1.35)))
            x, y = nx, ny
            if branches and math.hypot(x, y) > 0.18 and rng.random() < 0.45:
                branches -= 1
                run(x, y, turn + rng.choice((-0.9, 0.9)), min(0.93, math.hypot(x, y) + rng.uniform(0.12, 0.3)), wide * 0.55, 0)
            if math.hypot(x, y) > 0.94:
                return
    for n in range(11):
        turn = (n + rng.uniform(-0.35, 0.35)) / 11 * math.tau
        run(0.0, 0.0, turn, 0.945 if n % 3 else 0.80, 0.0135, 3)
    size, broken, fine = drawing.SIZE, drawing.clouds(61, 11, 11, 3), drawing.clouds(67, 5, 5, 2)
    # EACH LINE IS DRAWN ONLY WHERE IT CAN BE SEEN: a whole picture for each of two hundred would take minutes.
    made = [0.0] * (size * size)
    for ax, ay, bx, by, wide in lines:
        about = wide * 2.0 + 0.065
        left, right = (max(0, int((v + 1.0) / 2.0 * size) + d) for v, d in ((min(ax, bx) - about, 0), (max(ax, bx) + about, 2)))
        top, low = (max(0, int((1.0 - v) / 2.0 * size) + d) for v, d in ((max(ay, by) + about, 0), (min(ay, by) - about, 2)))
        for row in range(top, min(size, low)):
            for column in range(left, min(size, right)):
                x, y = (column + 0.5) / size * 2.0 - 1.0, 1.0 - (row + 0.5) / size * 2.0
                out = math.hypot(x, y)
                if out > 0.97:
                    continue
                t = min(1.0, max(0.0, ((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / max((bx - ax) ** 2 + (by - ay) ** 2, 1e-9)))
                away = math.hypot(x - ax - t * (bx - ax), y - ay - t * (by - ay))
                spot = row * size + column
                hot = math.exp(-1.6 * (away / wide) ** 2) * (0.13 + 0.67 * smoothly(0.66, 0.12, out)) * (0.55 + 0.55 * fine[spot])
                rim = smoothly(0.0, 0.010, wide * 1.0 + 0.10 * max(0.0, broken[spot] - 0.42) * (1.15 - out) - away)
                made[spot] = max(made[spot], hot, rim * (0.105 - 0.03 * out))
    return made


#: What each picture shows, and the material that wears it with what differs from `M_FX_Sprite`'s own numbers.
PICTURES = {"T_FX_Billow": billow, "T_FX_Slag": slag, "T_FX_Splash": splash, "T_FX_Break": cracked}
INSTANCES = {
    "MI_FX_Billow": ("T_FX_Billow", "T_FX_Noise", {"NoiseSpeed": 0.15, "NoiseAmount": 0.25, "Wobble": 0.12, "Softness": 1.0, "Heat": 1.6, "Cover": 0.6}),
    # A BALL OF BLACK SMOKE that cannot be seen through: the same billows, each of which hides what is behind it.
    "MI_FX_Murk": ("T_FX_Billow", "T_FX_Noise", {"NoiseSpeed": 0.2, "NoiseAmount": 0.35, "Wobble": 0.14, "Softness": 1.0, "Heat": 4.0, "Cover": 1.0, "Falloff": 0.7}),
    "MI_FX_Slag": ("T_FX_Slag", "T_FX_Noise", {"NoiseScale": 0.8, "NoiseSpeed": 0.35, "NoiseAmount": 0.2, "Wobble": 0.0, "Softness": 0.1, "Heat": 24.0,
                                               "Cover": 1.0, "Falloff": 0.05, "FadeNear": 2.0}),
    "MI_FX_Splash": ("T_FX_Splash", "T_FX_Noise", {"NoiseScale": 0.7, "NoiseSpeed": 0.0, "NoiseAmount": 0.3, "Wobble": 0.0, "Softness": 1.0, "Heat": 1.0,
                                                   "Cover": 0.95, "Ramp": 1.0, "MainAt": 0.7, "FadeNear": 0.5}),
    "MI_FX_Break": ("T_FX_Break", "T_FX_Noise", {"NoiseAmount": 0.0, "NoiseSpeed": 0.0, "Wobble": 0.0, "Softness": 0.12, "Heat": 1.0,
                                                 "Cover": 0.95, "Ramp": 1.0, "MainAt": 0.62, "FadeNear": 0.5}),
}


def picture(name: str):
    usual, drawing.SIZE = drawing.SIZE, FINER.get(name, drawing.SIZE)
    try:
        return drawing.picture(name)
    finally:
        drawing.SIZE = usual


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
        path, made = drawing.FOLDER / f"{name}.png", picture(name)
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
