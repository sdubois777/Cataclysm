"""Death's silent village: two numbers for a picture from the game's camera, so that a view is judged by them before it is judged by eye.

    python tools/models/village_measure.py <picture> <its .npz of `cast`> [more pairs ...]      the two numbers of each picture

THE SHARE of the picture that is a standing thing, a hole, or the shadow of a thing: `share`. A picture in which the player stands in an
empty place has a small one. THE SPREAD of the ground's brightness at a scale of 1 to 2 m: `spread`. A ground of one grey has a small one;
frost and brown earth in torn patches have a large one.

Both are read from the SCENE and not guessed from the colours of the picture: `cast` (in Blender) sends a ray through every fourth or fifth
point of the picture and says what it meets, and whether the moon reaches that place. The same is done with the scene of the pictures the
owner was shown (`village_reference.py`), so that a view and those pictures are measured by one tool. The player and their shadow are in
every picture; they are left out of both numbers.
"""

from __future__ import annotations

import sys

import numpy as np

#: What a point of the picture shows
LIT, THING, HOLE, SHADOW, NOTHING, PLAYER = range(6)
WORDS = ("lit ground", "a standing thing", "a hole", "a shadow", "nothing", "the player")
#: Objects that are the ground, and objects a ray passes through: mist, tufts of grass and the marks of feet are not things that stand
GROUND, PASSED = ("ground", "fine ground", "open graves", "ice"), ("mist", "grass", "prints")
#: WHAT THE GAME DOES NOT DRAW NEAR ITS CAMERA: the bark of the trees, nothing of it nearer than the first of these metres, all of it
#: from the second on. The camera hangs in the crown of every grown tree the player walks past. The shadow stays.
NOT_DRAWN, NOT_DRAWN_OF = (5.0, 6.2), ("bark",)
#: Ground steeper than this (the normal's height) is the wall of a hole
STEEP = 0.6
#: THE SPREAD: the ground in squares of this many metres; a square counts when so many points of lit ground lie in it; squares are
#: compared within blocks of `BLOCK` squares a side, so that a slow change over the whole picture is not counted
SQUARE, LEAST_POINTS, BLOCK = 1.5, 120, 4


def cast(wide, high):
    """What every point of a picture `wide` by `high` shows, from the scene's camera: `kind`, and the place in metres (x to the right, y away)."""
    import bpy
    from mathutils import Vector

    scene = bpy.context.scene
    bpy.context.view_layer.update()
    graph = bpy.context.evaluated_depsgraph_get()
    camera = scene.camera
    frame = [camera.matrix_world.to_3x3() @ v for v in camera.data.view_frame(scene=scene)]
    # The frame's corners: top right, bottom right, bottom left, top left.
    top_right, bottom_right, bottom_left, top_left = frame
    eye = camera.matrix_world.translation
    sun = max((o for o in scene.objects if o.type == "LIGHT" and o.data.type == "SUN"), key=lambda o: o.data.energy)
    to_moon = -(sun.matrix_world.to_3x3() @ Vector((0, 0, -1))).normalized()
    people = {o.name for c in bpy.data.collections if c.name.startswith("person") for o in c.all_objects}

    def meet(start, way, skip_people=False, seen=False):
        """The first thing a ray meets that is not passed through: the object's name, the place, the normal; or None. `seen`: the ray
        comes from the camera, and what is not drawn near it is passed through."""
        near = 100 * sum(NOT_DRAWN) / 2
        for _ in range(64):
            hit, place, normal, _, thing, _ = scene.ray_cast(graph, start, way)
            if not hit:
                return None
            if thing.name.startswith(PASSED) or (skip_people and thing.name in people) or (seen and thing.name.startswith(NOT_DRAWN_OF) and (place - eye).length < near):
                start = place + 0.05 * way
                continue
            return thing.name, place, normal
        return None

    kind = np.full((high, wide), NOTHING, np.uint8)
    place = np.zeros((high, wide, 2), np.float32)
    bark = np.zeros((high, wide), bool)
    for row in range(high):
        t = (row + 0.5) / high
        left, right = top_left.lerp(bottom_left, t), top_right.lerp(bottom_right, t)
        for column in range(wide):
            way = left.lerp(right, (column + 0.5) / wide).normalized()
            met = meet(eye, way, seen=True)
            if met is None:
                continue
            name, at, normal = met
            place[row, column] = (at.x / 100, at.y / 100)
            bark[row, column] = name.startswith(NOT_DRAWN_OF)
            if name in people:
                kind[row, column] = PLAYER
            elif not name.startswith(GROUND):
                kind[row, column] = THING
            else:
                above = at + 0.5 * normal
                shade = meet(above, to_moon)
                if shade is not None and shade[0] in people:
                    kind[row, column] = PLAYER if meet(above, to_moon, True) is None else SHADOW
                elif shade is not None and not shade[0].startswith(GROUND):
                    kind[row, column] = SHADOW
                elif shade is not None or normal.z < STEEP:
                    # The ground's own shadow, or a wall of earth: a hole, if it is large enough to be one (`holes`).
                    kind[row, column] = HOLE
                else:
                    kind[row, column] = LIT
    return {"kind": holes(kind), "place": place, "bark": bark}


def holes(kind, reach=2):
    """A hole is a place and not a line: the ground's own shadow in a wheel rut or in the mark of a foot is lit ground."""
    hole = kind == HOLE
    padded = np.pad(hole, reach)
    worn = np.ones_like(hole)
    for dx in range(-reach, reach + 1):
        for dy in range(-reach, reach + 1):
            worn &= padded[reach + dx : reach + dx + hole.shape[0], reach + dy : reach + dy + hole.shape[1]]
    padded = np.pad(worn, reach)
    grown = np.zeros_like(hole)
    for dx in range(-reach, reach + 1):
        for dy in range(-reach, reach + 1):
            grown |= padded[reach + dx : reach + dx + hole.shape[0], reach + dy : reach + dy + hole.shape[1]]
    return np.where(hole & ~grown, LIT, kind).astype(np.uint8)


def share(kind):
    """The share of the picture, the player left out, that is a standing thing, a hole or a shadow; and each of the three."""
    counted = kind != PLAYER
    each = [float(((kind == k) & counted).sum() / counted.sum()) for k in (THING, HOLE, SHADOW)]
    return sum(each), each


def brightness(picture, shape):
    """The picture's brightness, 0 to 255, as the mean over the points each ray stands for."""
    from PIL import Image

    image = Image.open(picture).convert("RGB")
    high, wide = shape
    grey = np.asarray(image.resize((wide * (image.width // wide), high * (image.height // high))), float) @ (0.2126, 0.7152, 0.0722)
    return grey.reshape(high, grey.shape[0] // high, wide, grey.shape[1] // wide).mean((1, 3))


def spread(grey, kind, place):
    """How far the lit ground's squares of 1.5 m differ in brightness from the mean of their block of 6 m: the root of the mean square, in
    steps of 255. Also the mean brightness of the lit ground, and how many squares were counted."""
    lit = kind == LIT
    square = np.floor(place[lit] / SQUARE).astype(int)
    square -= square.min(0)
    key = square[:, 0] * (square[:, 1].max() + 1) + square[:, 1]
    count = np.bincount(key)
    mean = np.bincount(key, grey[lit]) / np.maximum(count, 1)
    full = np.flatnonzero(count >= LEAST_POINTS)
    block = (full // (square[:, 1].max() + 1) // BLOCK) * 100000 + (full % (square[:, 1].max() + 1)) // BLOCK
    squares, blocks = 0.0, 0
    for b in np.unique(block):
        values = mean[full[block == b]]
        if len(values) >= 4:
            squares += float(((values - values.mean()) ** 2).sum())
            blocks += len(values) - 1
    return (float(np.sqrt(squares / blocks)) if blocks else 0.0), float(grey[lit].mean()) if lit.any() else 0.0, len(full)


def both(picture, cast_file):
    """The two numbers of a picture and what else is told with them."""
    told = np.load(cast_file)
    whole, (thing, hole, shadow) = share(told["kind"])
    wide, mean, squares = spread(brightness(picture, told["kind"].shape), told["kind"], told["place"])
    return {"share": whole, "thing": thing, "hole": hole, "shadow": shadow, "spread": wide, "ground": mean, "squares": squares}


def words(name, m):
    return (f"{name}: {100 * m['share']:.1f}% is a thing, a hole or a shadow (things {100 * m['thing']:.1f}, holes {100 * m['hole']:.1f}, shadows {100 * m['shadow']:.1f}); "
            f"the lit ground's brightness is {m['ground']:.0f} of 255 and spreads by {m['spread']:.1f} over {m['squares']} squares")


def main():
    for picture, cast_file in zip(sys.argv[1::2], sys.argv[2::2], strict=True):
        print(words(picture, both(picture, cast_file)))


if __name__ == "__main__":
    main()
