"""The stage every look of gear is judged on: the dungeon's sun, sky and floor, fitted to a film of the running game.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/gear_stage.py --
    B fit <the linen's work folder> <a folder for the pictures>       finds SUN, SKY and FLOOR anew and prints them
    B check <the linen's work folder> <a folder for the pictures>     photographs the stage as it stands, writes tools/tests/gear_stage.json
    python tools/models/gear_stage.py film <the two frames' folder>    reads the three fixed points off the film (no Blender)

WHY: until 2026-12-31 the stage (`player_cuirass_sheet.game_light`) had a floor of albedo 0.13 that read 72 and a warm sky.
The first film of the dressed player showed cloth two to four times brighter than the stage did, and a shade that is cooler
than the sun: the game's floor is much darker than 0.13, so its lights are much stronger for the same 72, and its sky light
is a blue sky under a warm tint, nearly without colour. Gold and iron judged on the old stage were judged too dark.

THE SUN CAME OUT WARMER than the game's own colour (1, 0.88, 0.66 against `dungeon_light.SUN_COLOUR` 1, 0.93, 0.84). The level
has a sky atmosphere (`generate_dungeon_map.py`), and the engine dims a sun that shines through one, blue most: at 45 degrees
by about 1, 0.92, 0.75, which with the game's colour gives 1, 0.86, 0.63. The sky came out a little cool, as the film's
shade is: the shade's light, picture over albedo, has more blue than red.

THE THREE FIXED POINTS (`FIXED`) are read off two frames of that film (`C:/pc1_shots/bodies/player_in_play/man_1b/Greatsword/
after/in_play_near`, 0288 and 0180, 1280 x 720; pictures of the player's body never go into git, the numbers do), each by
a function below that reads a render in the same way: the linen shirt in the sun, the same shirt in shade, the floor in the
sun. The shirt's picture is the linen's own (`T_Linen_Man_Color.png`, albedo about 0.40, 0.34, 0.27). The stage is right
when the shirt on the middle man reads the two shirt points and the floor the third, each within `NEAR` of 255.

THE SKY IS A PHOTOGRAPHED ROOM (`surround`, since 2026-12-31): until then it was one even colour, so metal and smooth leather had
nothing to mirror and every gloss was a grey smear. The room is Blender's own (`studiolights/world/interior.exr`), multiplied so
that what it sends down on average is the fitted sky's strength, in the sky's colour (its own is a warm room's), and it turns
with the sun, so the camera always sees the figure under the same light. The camera itself still sees the dark wall. ONLY `SURROUND`
OF THE SKY IS THE ROOM, the rest stays even: under the whole room the two readers of the shirt in the sun (its own points, and the
box round it as the film is read) part by 6 to 11 of 255 where they agreed within 2, because windows light cloth past `SUNLIT` that
the sun does not reach; no sun and sky then read the film's three points both ways.

`light` is the one place a look gets its sun, sky, floor and exposure from. After any change of SUN, SKY, FLOOR, EXPOSURE
or LOOK run `check` again: `tools/tests/test_gear_stage.py` fails while the numbers kept in `gear_stage.json` are another
stage's or lie further than `NEAR` from the fixed points.
"""

from __future__ import annotations

import json
import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import dungeon_light  # noqa: E402

#: The sun's and the sky's strength for red, green and blue, and the floor's albedo: found by `fit`, 2026-12-31.
SUN = (8.636, 7.542, 5.543)
SKY = (0.932, 1.232, 1.471)
FLOOR = (0.0442, 0.0362, 0.0289)
EXPOSURE = 0.0
#: The way from light to picture. The engine's own is built on ACES; Blender's AgX, which the old stage used, is flatter: under
#: it a floor that reads 70 beside a shirt that reads 200 needs an albedo of 0.03 where the game's is 0.03 to 0.045 (ACES: 0.041).
VIEW, LOOK = "ACES 1.3", "None"
#: The stage as it was until 2026-12-31, for pictures that lay old beside new: sun 3.0 in the game's sun colour, the sky 0.6 in the
#: sky light's TINT, floor 0.13, exposure -1.25.
OLD = {"sun": tuple(3.0 * c for c in dungeon_light.SUN_COLOUR), "sky": tuple(0.6 * c for c in dungeon_light.SKY_COLOUR),
       "floor": (0.13, 0.13 * 0.97, 0.13 * 0.92), "exposure": -1.25, "view": "AgX", "glint": 0.5}

#: What the film shows, of 255, read by `shirt_in_sun`, `shirt_in_shade` and `floor_in_sun` (`film` prints them anew).
FIXED = {"sun": (197, 188, 168), "shade": (109, 115, 109), "floor": (70, 62, 50)}
#: Where in the film's frames each is read: (frame, left, top, right, bottom).
FILM = {"sun": ("0288.png", 615, 305, 690, 400), "shade": ("0180.png", 612, 315, 670, 392), "floor": ("0288.png", 100, 420, 560, 700)}
SURROUND = 0.4                      # how much of the sky is the photographed room; the rest is even, as the whole was (see the opening text)
BEHIND = (0.07, 0.06, 0.05)         # what the camera sees where the sky is: a dark wall; the sky lights and is mirrored all the same
FILM_SKIN = (0.12, 0.06, 0.04)      # the film's man is dark: the linen's lighter stand-in skin read as cloth in the sun
NEAR = 4.0            # the stage is right when each of the nine numbers lies this near its fixed point, of 255
DISTANCE = 600.0      # the film's near camera shows the man about as large as the game's camera does from here, cm
#: (pose of the linen's, where the figure looks as the game's camera sees it): in 0288 the man bends forward, his back to the
#: sun; in 0180 he walks away from the camera, his back in shade
VIEWS = {"sun": ("swing 3", 270.0), "shade": ("standing", 180.0)}
KEPT = pathlib.Path(__file__).resolve().parents[1] / "tests" / "gear_stage.json"


def cloth(points):
    """The points of a box that are bright and without colour: the linen, not skin, floor or trousers. `points` is (n, 3) of 255."""
    points = np.asarray(points, dtype=float).reshape(-1, 3)
    bright = points.max(axis=1)
    return points, bright, bright - points.min(axis=1)


SUNLIT = 150.0        # cloth without colour that is brighter than this is linen in the sun: the film's lightest stones reach 112, its shade 125


def shirt_in_sun(box):
    """The linen's faces in the sun: the middle colour of the box's points without colour that are brighter than `SUNLIT`.
    (Until the film's box was looked at enlarged this was a band of all bright points; a light stone beside the man was
    among them, and on the stage, whose floor is darker, skin and trousers were.)"""
    points, bright, colour = cloth(box)
    own = (bright > SUNLIT) & (colour < 40.0)
    if own.sum() < 20:                  # a stage so far off that nothing reads as linen in the sun: all the points, so that `fit` finds its way
        own = bright > -1.0
    return np.percentile(points[own], 50.0, axis=0)


def shirt_in_shade(box):
    """The linen's faces in shade: of the box's points without colour that are neither dark nor in the sun (the shoulders' tops
    are, and without the upper limit a shade a little too dark was read off them alone), the 75th of a hundred of each colour."""
    points, bright, colour = cloth(box)
    own = (bright > 90.0) & (bright < SUNLIT) & (colour < 30.0)
    return np.percentile(points[own if own.sum() >= 20 else bright > -1.0], 75.0, axis=0)


def floor_in_sun(box):
    """The floor in the sun: the mean colour of the brighter half of the box, which on the game's floor is its stones without
    the joints between them."""
    points, bright, _ = cloth(box)
    return points[bright >= np.median(bright)].mean(axis=0)


READ = {"sun": shirt_in_sun, "shade": shirt_in_shade, "floor": floor_in_sun}


def film(folder) -> dict:
    """The three fixed points, read off the film's two frames."""
    from PIL import Image

    out = {}
    for name, (frame, left, top, right, bottom) in FILM.items():
        seen = np.asarray(Image.open(pathlib.Path(folder) / frame).convert("RGB"), dtype=float)
        out[name] = [round(float(c), 1) for c in READ[name](seen[top:bottom, left:right])]
    return out


def light(yaw: float = dungeon_light.SUN_YAW, stage: dict | None = None):
    """The dungeon's sun and sky, and its floor, in the scene. `yaw` is where the light goes: 0 is up in the game's picture
    (+Y), 90 right. `stage` is another stage's numbers (`OLD`); without it the fitted one. Answers a function that turns the
    sun, and holds `.set(sun, sky, floor)` to change the strengths afterwards."""
    import blender_kit as kit
    import bpy
    import player_cuirass_sheet as cuirass_sheet
    from mathutils import Vector

    stage = stage or {"sun": SUN, "sky": SKY, "floor": FLOOR, "exposure": EXPOSURE, "view": VIEW, "glint": 0.0}
    floor = kit.new_mesh("floor", [(-3000, -3000, 0), (3000, -3000, 0), (3000, 3000, 0), (-3000, 3000, 0)], [(0, 1, 2, 3)], False)
    material = cuirass_sheet.clouded(kit.plain("floor", stage["floor"], 0.85), stage["floor"], 0.85, 0.0, 0.35, grain=0.02)
    # NO GLINT on the fitted stage: the game's camera looks towards the sun, and a rough floor's glint alone read 84 here on a
    # floor of albedo 0; the film's floor in the sun is 70 and brown, so what it mirrors of the sun is little
    next(node for node in material.node_tree.nodes if node.type == "BSDF_PRINCIPLED").inputs["Specular IOR Level"].default_value = stage["glint"]
    floor.data.materials.append(material)
    data = bpy.data.lights.new("sun", "SUN")
    data.angle = math.radians(2.5)
    sun = bpy.data.objects.new("sun", data)
    bpy.context.scene.collection.objects.link(sun)
    kit.background((1.0, 1.0, 1.0), 1.0)
    tree = bpy.context.scene.world.node_tree           # the camera itself sees a dark wall where the sky is: a near view is not a view of the sky
    sky_, path, wall, both = tree.nodes["Background"], tree.nodes.new("ShaderNodeLightPath"), tree.nodes.new("ShaderNodeBackground"), tree.nodes.new("ShaderNodeMixShader")
    room, mean = surround()
    place, turned, photo, tint, grey, share = (tree.nodes.new(kind) for kind in ("ShaderNodeTexCoord", "ShaderNodeMapping", "ShaderNodeTexEnvironment", "ShaderNodeMix", "ShaderNodeRGBToBW", "ShaderNodeMapRange"))
    share.inputs["From Min"].default_value, share.inputs["From Max"].default_value = 0.0, mean          # the room's light over its average ...
    share.inputs["To Min"].default_value, share.inputs["To Max"].default_value, share.clamp = 1.0 - SURROUND, 1.0, False      # ... laid over an even sky; its windows stay as bright as they are
    photo.image, tint.data_type, tint.blend_type = room, "RGBA", "MULTIPLY"
    tint.inputs["Factor"].default_value = 1.0
    for a, b in ((place.outputs["Generated"], turned.inputs["Vector"]), (turned.outputs["Vector"], photo.inputs["Vector"]), (photo.outputs["Color"], grey.inputs["Color"]), (grey.outputs["Val"], share.inputs["Value"]), (share.outputs["Result"], tint.inputs["A"]),
                 (tint.outputs["Result"], sky_.inputs["Color"])):
        tree.links.new(a, b)
    wall.inputs[0].default_value, wall.inputs[1].default_value = (*BEHIND, 1.0), 1.0
    for a, b in ((path.outputs["Is Camera Ray"], both.inputs[0]), (sky_.outputs[0], both.inputs[1]), (wall.outputs[0], both.inputs[2]),
                 (both.outputs[0], next(node for node in tree.nodes if node.type == "OUTPUT_WORLD").inputs["Surface"])):
        tree.links.new(a, b)
    bpy.context.scene.view_settings.view_transform, bpy.context.scene.view_settings.exposure = stage["view"], stage["exposure"]

    def aim(to: float):
        fall, turn = math.radians(dungeon_light.SUN_PITCH), math.radians(to)
        way = Vector((math.sin(turn) * math.cos(fall), math.cos(turn) * math.cos(fall), -math.sin(fall)))
        sun.rotation_euler = way.to_track_quat("-Z", "Y").to_euler()
        turned.inputs["Rotation"].default_value = (0.0, 0.0, math.radians(to - dungeon_light.SUN_YAW))       # the room turns with the sun

    def set_(sun_, sky, ground):
        data.energy, data.color = max(sun_), tuple(c / max(sun_) for c in sun_)
        sky_ = bpy.context.scene.world.node_tree.nodes["Background"]
        tint.inputs["B"].default_value, sky_.inputs[1].default_value = (*(c / max(sky) for c in sky), 1.0), max(sky)
        mix = next(node for node in material.node_tree.nodes if node.type == "MIX")
        mix.inputs["A"].default_value, mix.inputs["B"].default_value = (*(c * 0.65 for c in ground), 1.0), (*(c * 1.35 for c in ground), 1.0)

    set_(stage["sun"], stage["sky"], stage["floor"])
    aim(yaw)
    aim.set = set_
    return aim


def surround():
    """Blender's photographed room as a picture, and its average light from above (each point of the upper half weighed by the sky
    it stands for and by how steeply it shines down): dividing by it makes the room as strong as an even sky of 1. ONLY ITS LIGHT AND
    DARK ARE TAKEN, its colour is the sky's: the room is a warm room, and with its own colour the fitted sun came out white
    (10.3, 10.1, 9.8) where the game's sun is warm, because the room had taken the sun's colour."""
    import bpy

    path = pathlib.Path(bpy.utils.resource_path("LOCAL")) / "datafiles" / "studiolights" / "world" / "interior.exr"
    image = bpy.data.images.load(str(path), check_existing=True)
    pixels = np.empty(image.size[0] * image.size[1] * image.channels, dtype=np.float32)
    image.pixels.foreach_get(pixels)
    pixels = pixels.reshape(image.size[1], image.size[0], image.channels)[:, :, :3]          # rows from the bottom: the upper half is above
    up = (np.arange(image.size[1]) + 0.5) / image.size[1] * np.pi - np.pi / 2                  # each row's height over the horizon, radians
    weight = np.where(up > 0, np.cos(up) * np.sin(up), 0.0)
    mean = float(((pixels * (0.2126, 0.7152, 0.0722)).sum(2).mean(1) * weight).sum() / weight.sum())
    return image, mean


def seen(path):
    """A written picture as (rows from the top, columns, 3) of 255, inside Blender, which has no PIL."""
    import bpy

    image = bpy.data.images.load(str(path))
    image.colorspace_settings.name = "Non-Color"
    out = np.array(image.pixels[:], dtype=float).reshape(image.size[1], image.size[0], -1)[::-1, :, :3] * 255.0
    bpy.data.images.remove(image)
    return out


def camera_at(turn: float, distance: float = DISTANCE):
    """The game's camera, sixty degrees down, with the figure turned by `turn` (the camera goes round it instead)."""
    import blender_kit as kit

    angle = math.radians(turn)
    back = np.array((math.sin(angle) * math.cos(math.radians(60)), -math.cos(angle) * math.cos(math.radians(60)), math.sin(math.radians(60)))) * distance
    kit.camera(np.array((0.0, 0.0, 90.0)) + back, (0, 0, 90))


class Shirt:
    """The middle man in the linen on the stage, twice (`VIEWS`), and what the three readers say of him. `read` answers what
    the readers say of the box round the shirt, as they read the film's box, and under `"<name> of the shirt"` what they say
    of the shirt's own points alone (`fit` goes by those: under a stage that is far off, a bright floor reads as cloth)."""

    SIZE, PART = (1280, 720), (0.36, 0.26, 0.64, 0.80)

    def __init__(self, linen, out, samples=48, stage=None):
        import blender_kit as kit
        import bpy
        import player_clothes_look as look

        self.out, self.things, self.own, self.box = pathlib.Path(out), {}, {}, {}
        self.out.mkdir(parents=True, exist_ok=True)
        kit.fresh_scene()
        kit.use_graphics_card(samples)
        for name, (pose, _) in VIEWS.items():
            self.things[name] = look.dressed(pathlib.Path(linen), "Man_Middle", pose)
            skin = next(node for node in self.things[name]["skin"].data.materials[0].node_tree.nodes if node.type == "BSDF_PRINCIPLED")
            skin.inputs["Base Color"].default_value = (*FILM_SKIN, 1.0)
        shown = bpy.context.scene.view_settings
        glow = kit.Nodes("the shirt alone")
        glow.set(Base_Color=(0, 0, 0), Emission_Color=(1, 1, 1), Emission_Strength=1.0)
        for name, (_, turn) in VIEWS.items():             # which points are the shirt's: it alone glows, before any light is in the scene
            shirt = self.things[name]["shirt"]
            cloth_, shown.view_transform = shirt.data.materials[0], "Raw"
            shirt.data.materials[0] = glow.material
            self.show(name)
            camera_at(turn)
            kit.picture(self.out / f"stage_{name}_shirt.png", self.SIZE, part=self.PART, look="None")
            self.own[name] = seen(self.out / f"stage_{name}_shirt.png")[..., 0] > 127.0
            rows, columns = np.where(self.own[name])                  # the box round the shirt, as the film's box lies round it
            self.box[name] = (slice(max(rows.min() - 3, 0), rows.max() + 4), slice(max(columns.min() - 3, 0), columns.max() + 4))
            shirt.data.materials[0] = cloth_
        self.aim, self.look = light(stage=stage), LOOK

    def show(self, name) -> None:
        for other, things in self.things.items():
            for thing in things.values():
                thing.hide_render = other != name

    def read(self, sun=None, sky=None, floor=None, word="") -> dict:
        import blender_kit as kit

        if sun is not None:
            self.aim.set(sun, sky, floor)
        said = {}
        for name, (_, turn) in VIEWS.items():
            self.show(name)
            camera_at(turn)
            self.aim(dungeon_light.SUN_YAW - turn)
            path = self.out / f"stage_{name}{word}.png"
            kit.picture(path, self.SIZE, part=self.PART, look=self.look)
            picture = seen(path)
            said[name], said[f"{name} of the shirt"] = READ[name](picture[self.box[name]]), READ[name](picture[self.own[name]])
            if name == "shade":
                _, bright, colour = cloth(picture[self.own[name]])
                said["share of the shirt that reads as cloth in shade"] = float(((bright > 90.0) & (colour < 30.0))[bright < SUNLIT].mean())
            if name == "shade":            # the floor to the figure's left, where neither the figure nor its shade lies
                said["floor"] = said["floor of the shirt"] = floor_in_sun(picture[:, : picture.shape[1] // 5])
        return said


def off(said) -> np.ndarray:
    return np.array([np.asarray(said[name], dtype=float) - FIXED[name] for name in ("sun", "shade", "floor")])


def fit(linen, out, view: str = "", look: str = "", turns: int = 12) -> None:
    """Finds the sun, the sky and the floor under which the readers say `FIXED`: the sun's three colours by the shirt in the
    sun, the sky's by the shirt in shade, the floor's by the floor in the sun. Each number is moved by what its own reading
    lacks, in logarithms, so the nine never pull against each other. It begins with the sun in the game's own colour
    (`dungeon_light.SUN_COLOUR`) and says at the end how far the fitted sun's colour lies from it: the nearer, the better the
    way from light to picture (`view`, `look`; without them `VIEW` and `LOOK`) stands for the game's."""
    import bpy

    shirt = Shirt(linen, out, samples=48)
    if view:
        bpy.context.scene.view_settings.view_transform = view
    shirt.look = look or (LOOK if not view else "None")
    tint = np.array(dungeon_light.SUN_COLOUR) / max(dungeon_light.SUN_COLOUR)
    sun, sky, floor = max(SUN) * tint, np.array(SKY, dtype=float), np.array(FLOOR, dtype=float)
    aims = {name: np.array(FIXED[name], dtype=float) for name in FIXED}
    for turn in range(turns):
        said = shirt.read(sun.tolist(), sky.tolist(), floor.tolist())
        reads = {name: np.maximum(said[f"{name} of the shirt"], 1.0) for name in FIXED}
        print("FIT", view or VIEW, turn, "sun", np.round(sun, 3).tolist(), "sky", np.round(sky, 3).tolist(), "floor", np.round(floor, 4).tolist(),
              "reads", {name: np.round(value).tolist() for name, value in reads.items()}, "whole picture", {name: np.round(said[name]).tolist() for name in FIXED},
              "cloth in shade", round(said["share of the shirt that reads as cloth in shade"], 2), flush=True)
        # a picture's number goes with about the square root of the light, less where it is bright: steps a little short of that
        sun = sun * (aims["sun"] / reads["sun"]) ** 2.0
        if said["share of the shirt that reads as cloth in shade"] < 0.25:      # too dark to read: only what borders on the sun passes for cloth
            sky = sky * 1.3
        else:
            sky = sky * (aims["shade"] / reads["shade"]) ** 2.0
        floor = floor * (aims["floor"] / reads["floor"]) ** 1.6
    print("FITTED", view or VIEW, shirt.look, "\nSUN =", tuple(np.round(sun, 3).tolist()), "\nSKY =", tuple(np.round(sky, 3).tolist()),
          "\nFLOOR =", tuple(np.round(floor, 4).tolist()), "\nthe sun's colour", np.round(sun / sun.max(), 3).tolist(), "the game's", np.round(tint, 3).tolist(), flush=True)


def check(linen, out) -> None:
    """Photographs the stage as its numbers stand and keeps what the readers say, for the test."""
    said = Shirt(linen, out, samples=96).read()
    kept = {"stage": {"sun": list(SUN), "sky": list(SKY), "floor": list(FLOOR), "exposure": EXPOSURE, "view": VIEW, "look": LOOK},
            "fixed": {name: list(value) for name, value in FIXED.items()},
            "read": {name: [round(float(c), 1) for c in said[name]] for name in FIXED},
            "read of the shirt's own points": {name: [round(float(c), 1) for c in said[f"{name} of the shirt"]] for name in FIXED}}
    KEPT.write_text(json.dumps(kept, indent=1) + "\n")
    print("CHECK", kept["read"], "the shirt's own points", kept["read of the shirt's own points"], "furthest off", round(float(np.abs(off(said)).max()), 1))


if __name__ == "__main__":
    words = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    if words[0] == "film":
        print(film(words[1]))
    elif words[0] == "fit":
        for way in words[3:] or [""]:
            fit(words[1], words[2], *way.split("/"))
    else:
        check(words[1], words[2])
