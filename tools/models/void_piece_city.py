"""The city far below the last floor's hole, as one picture on a level sheet (`city_colour.png`, 2048).

    blender --background --factory-startup --python void_piece_city.py -- <folder>

The game's camera never turns, and the city lies 65 m below the floor: what stands on its ground is a hundredth of the way to it. So the approved
city (`void_town_city.build`) is drawn once as that camera sees it, without perspective, and the drawing is laid on the ground of the city. From the
camera it is the same view, and it moves behind the hole's rim as the real one would. The sheet goes on as plain dark land far beyond the picture.
Its origin is the middle of the hole, on the floor. It gives its own light and takes none.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from void_piece_house import Body  # noqa: E402

DEEP, SIZE, POINTS = 6500.0, 10.4, 2048
#: The camera looks 60 degrees down and stands 783 cm over the ground, 950 cm before the hole's middle when the hole is what one looks at.
DOWN = np.radians(60.0)
MIDDLE = np.array((0.0, 950.0 * DEEP / 783.0))
#: Half of the ground that the picture shows, across and into the screen: square as the camera sees it.
WIDE = 430.0 * SIZE
FAR = WIDE / np.sin(DOWN)
#: Beyond the picture the land goes on for so many cm.
LAND = 26000.0
#: Where the two city arms come down, each set on the hole's rim as in the approved scene.
SET = ((0.50, "arm_city_1", 0), (1.45, "arm_city_1", -49), (2.40, "arm_city_2", 0), (3.25, "arm_city_2", -53), (5.78, "arm_city_1", 52))
HOLE = np.array((470.0, 430.0))


def sheet():
    """The picture's rectangle and a frame round it that wears the picture's own rim."""
    body = Body()
    xs, ys = (MIDDLE[k] + np.array((-half - LAND, -half, half, half + LAND)) for k, half in ((0, WIDE), (1, FAR)))
    laid = (0.3, 1.0, 818.2, 818.9)
    for i in range(3):
        for j in range(3):
            four = [(xs[i + a], ys[j + b], -DEEP) for a, b in ((0, 0), (1, 0), (1, 1), (0, 1))]
            body.quad("city", four, np.array([(laid[i + a], laid[j + b]) for a, b in ((0, 0), (1, 0), (1, 1), (0, 1))]), 0.5)
    return body


def piece(name="city"):
    return sheet().all()


def approved():
    """The dice of the approved picture's own city: what `Town.end` hands to `void_town_city.build` in plan 1."""
    import void_town as town
    import void_town_brood as brood
    import void_town_looks as looks
    import void_town_plan as planning

    plan = planning.make_plan(1)
    materials = looks.all_looks()
    materials["earth_loose"], materials["egg"], materials["flesh_end"], materials["*"] = materials["earth"], brood.material(), materials["flesh"], materials["wall"]
    given, build = [], town.city.build
    town.city.build = lambda rng, *more: given.append(rng.bit_generator.state) or (0, 0)
    try:
        town.Town(plan, town.View(town.place_of(plan, "end")), materials).end()
    finally:
        town.city.build = build
    rng = np.random.default_rng()
    rng.bit_generator.state = given[0]
    return rng


def touched():
    """Where the arms meet the city, in its own metres from its middle."""
    import void_piece_living as living

    out = []
    for turn, name, more in SET:
        way = np.array((np.cos(turn), np.sin(turn)))
        angle = np.arctan2(way[1], way[0]) + np.pi / 2 + np.radians(more)
        c, s = np.cos(angle), np.sin(angle)
        end = living.CITY[name]().path
        end = end[np.argmin(end[:, 2])][:2]
        out.append((way * HOLE * 1.02 + (c * end[0] - s * end[1], s * end[0] + c * end[1]) - MIDDLE) / SIZE)
    return np.array(out)


def draw(folder):
    import blender_kit as kit
    import void_town as town
    import void_town_city as city

    bpy = kit.bpy
    kit.fresh_scene()
    dice = approved()
    kit.fresh_scene()
    scene = bpy.context.scene
    kit.use_graphics_card(256)
    spots = touched()
    print("THE ARMS COME DOWN at", spots.round().tolist(), flush=True)
    print("CITY", city.build(dice, np.zeros(2), -DEEP, SIZE, town.fast_mesh, spots), flush=True)
    town.light(town.View(np.zeros(2)), False)
    eye = bpy.data.cameras.new("eye")
    eye.type, eye.ortho_scale, eye.clip_start, eye.clip_end = "ORTHO", 2 * WIDE, 10, 30000
    over = bpy.data.objects.new("eye", eye)
    back = 7300.0
    over.matrix_world = kit.Matrix.Translation((0, -np.cos(DOWN) * back, -DEEP + np.sin(DOWN) * back)) @ kit.Matrix.Rotation(np.pi / 2 - DOWN, 4, "X")
    scene.collection.objects.link(over)
    scene.camera = over
    scene.view_settings.view_transform = "Raw"
    scene.render.resolution_x = scene.render.resolution_y = POINTS
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format, scene.render.image_settings.color_depth = "OPEN_EXR", "32"
    scene.render.filepath = str(folder / "city.exr")
    bpy.ops.render.render(write_still=True)
    image = bpy.data.images.load(scene.render.filepath)
    got = np.empty(POINTS * POINTS * 4, np.float32)
    image.pixels.foreach_get(got)
    got = got.reshape(POINTS, POINTS, 4)[..., :3]
    pathlib.Path(scene.render.filepath).unlink()
    # ITS RIM IS ONE COLOUR, so that the land beyond it goes on without a seam.
    n = 60
    rim = np.median(np.concatenate([got[:n].reshape(-1, 3), got[-n:].reshape(-1, 3), got[:, :n].reshape(-1, 3), got[:, -n:].reshape(-1, 3)]), 0)
    x = np.minimum(np.arange(POINTS), np.arange(POINTS)[::-1])
    share = np.clip((np.minimum(x[:, None], x[None]) - 8) / 380, 0, 1)[..., None]
    share = share * share * (3 - 2 * share)
    got = rim + (got - rim) * share
    print("LIGHT: rim", rim.round(4), "mean", got.mean((0, 1)).round(4), "brightest", np.percentile(got, 99.9).round(3), got.max().round(2), flush=True)
    np.save(folder / "city_light.npy", got.astype(np.float16))
    import village_bake as bake

    # The picture holds its light up to `MOST`; the material takes it that much brighter again.
    bake.write(folder / "city_colour.png", np.clip(got / MOST, 0, 1), colour=True)


#: The brightest light the picture can hold.
MOST = 2.0


if __name__ == "__main__":
    folder = pathlib.Path(sys.argv[sys.argv.index("--") + 1])
    draw(folder)
