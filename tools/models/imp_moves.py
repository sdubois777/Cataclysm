"""The Imp's movements in Blender: sheets to judge them by, and films from the game's camera.

    python blender_slot.py --background --factory-startup -t 4 --python imp_moves.py -- sheet <folder> <clip>[:<pictures>] ...
    python blender_slot.py --background --factory-startup -t 4 --python imp_moves.py -- film <folder> [<only every so many> [<at most so many pictures>]]

The pictures of `imp_pictures.py` have to lie in the folder. The movements are in `imp_rig.py`; the bodies are moved here as the game moves them.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import imp_models as models  # noqa: E402
import imp_rig as rig  # noqa: E402
import numpy as np  # noqa: E402
import skill_models as shared  # noqa: E402

bpy = kit.bpy


class Actor:
    """One imp whose corners are moved from picture to picture."""

    def __init__(self, folder, which, size=1.0):
        self.one = models.PACK[which]
        self.made = models.body(self.one)
        self.thing = models.put(f"imp_{which}", self.made, models.material(folder, self.one.tone).copy(), size=size)

    def stands(self, bones, place=(0, 0, 0), turn=0.0):
        if self.one.heavy == "l":
            bones = rig.turned_over(bones)
        self.thing.data.vertices.foreach_set("co", rig.moved(self.made[0], self.made[4], bones).astype(np.float32).ravel())
        self.thing.data.update()
        self.thing.location, self.thing.rotation_euler = place, (0, 0, np.radians(turn))


    def glows(self, much):
        for node in self.thing.data.materials[0].node_tree.nodes:
            if node.type == "BSDF_PRINCIPLED":
                node.inputs["Emission Strength"].default_value = much


def moment(clip, t):
    make, whole, goes_round, _ = rig.CLIPS[clip]
    return rig.solve(make(t % whole if goes_round else min(max(t, 0), whole)))


def sheet(folder, clips):
    """Each movement in some pictures, from the side and from half in front, in plain light: quick, to judge the poses."""
    shared.stage(True)
    actor = Actor(folder, 5)
    bpy.context.scene.cycles.samples = 12
    for clip in clips:
        clip, _, count = clip.partition(":")
        whole, count = rig.CLIPS[clip][1], int(count or 8)
        for k in range(count):
            actor.stands(moment(clip, whole * k / (count if rig.CLIPS[clip][2] else count - 1)))
            for view, place in (("side", (-420, -10, 70)), ("front", (190, -360, 150))):
                kit.camera(place, (0, -14, 48), 30)
                kit.picture(folder / f"{clip}_{view}_{k:02}.png", (420, 420))


#: The film: how long each part is, at what speed it is shown, and how much of the screen. Twenty-five seconds at most.
RATE = 30
#: The last of each is how much of the screen is shown: half of it, or a smaller piece enlarged.
PARTS = (("run", 1.9, 1.0, 0.5), ("run", 2.0, 0.5, 0.5), ("swipes", 2.7, 1.0, 0.5), ("slow swipes", 3.6, 0.5, 0.28), ("climb", 2.5, 1.0, 0.5), ("wait", 2.0, 1.0, 0.5), ("trot", 1.6, 1.0, 0.5),
         ("struck", 1.7, 1.0, 0.5), ("stunned", 2.4, 1.0, 0.5), ("afraid", 1.3, 1.0, 0.5), ("deaths", 3.0, 0.8, 0.40))
#: Who stands where in the other parts: which imp, place, turn; then what it does, clip after clip, and when it begins.
SCENES = {
    "wait": ((5, -120, 20, 40, ("Wait",), 0.0), (0, 10, 75, -10, ("Wait",), -0.9), (2, 100, -40, 75, ("Wait",), -1.7)),
    "struck": tuple((which, x, y, 40, (f"Struck_{way}",), 0.15 + 0.38 * k) for k, (which, x, y, way) in enumerate(((5, -170, 40, "Front"), (0, -55, 0, "Back"), (2, 60, 40, "Left"), (7, 175, 0, "Right")))),
    "stunned": ((5, -100, 20, 35, ("Stun", "Stunned"), 0.15), (0, 90, 10, 60, ("Fall", "Down", "GetUp"), 0.15)),
    "deaths": ((5, -125, 25, 35, ("Death_BurntOut",), 0.15), (4, 10, 50, 40, ("Death_Thrown",), 0.45), (2, 125, -20, 60, ("Death_Crawls",), 0.15)),
}
#: Who runs: which imp, when it is in the middle of the picture, how far beside the line, and where in its bound it is.
RUNNERS = ((5, 0.55, -95, 0.00), (0, 0.80, 60, 0.17), (2, 1.02, -20, 0.31), (7, 1.24, -130, 0.09), (4, 1.42, 95, 0.24))
WAY = 68.0
HOLES = ((5, -150, 30, 20, 0.05), (0, 30, 95, -15, 0.38), (2, 95, -80, 5, 0.75))


def blended(a, b, share):
    return rig.from_row(rig.as_row(a) * (1 - share) + rig.as_row(b) * share)


def play(what, t, actors, holes):
    """Put every imp where it is at this time of this part, and hide the others."""
    for actor in actors.values():
        actor.thing.hide_render = True
        actor.glows(1.0)
    for hole in holes:
        hole.hide_render = what != "climb"
    ahead = np.array((np.sin(np.radians(WAY)), -np.cos(np.radians(WAY)), 0))
    aside = np.array((ahead[1], -ahead[0], 0))
    if what == "run":
        for which, middle, beside, first in RUNNERS:
            actors[which].thing.hide_render = False
            actors[which].stands(rig.solve(rig.CLIPS["Run"][0](t + first)), ahead * rig.RUN_SPEED * (t - middle) + aside * beside, WAY)
    elif what.endswith("swipes"):
        n, one = min(int(t / 0.9), 2), actors[0 if what.startswith("slow") else 5]
        one.thing.hide_render = False
        one.stands(moment(f"Swipe_{n + 1}", t - 0.9 * n), (0, 0, 0), 62)
    elif what in ("trot", "afraid"):
        clip, speed = ("Trot", rig.TROT_SPEED) if what == "trot" else ("Afraid", rig.RUN_SPEED)
        for which, beside, first in ((5, -135, 0.0), (0, 0, 0.2), (7, 130, 0.33)):
            actors[which].thing.hide_render = False
            actors[which].stands(moment(clip, t + first), ahead * speed * (t - 0.75 + 0.3 * first) + aside * beside, WAY)
    elif what in SCENES:
        for which, x, y, turn, clips, begins in SCENES[what]:
            actors[which].thing.hide_render = False
            actors[which].stands(in_turn(clips, t - begins), (x, y, 0), turn)
            if what == "deaths":  # the glow goes out over the whole clip
                own = (t - begins) / rig.CLIPS[clips[0]][1]
                actors[which].glows(1 - float(np.clip(own, 0, 1)))
    else:
        for (which, x, y, turn, begins), hole in zip(HOLES, holes, strict=True):
            own = t - begins
            if own < 0:
                hole.scale = (0.001,) * 3
                continue
            hole.scale = (min(own / 0.10, 1.0),) * 3
            actors[which].thing.hide_render = False
            whole = rig.CLIPS["Climb"][1]
            pose, gone = rig.CLIPS["Climb"][0](min(own, whole)), 0.0
            if own > whole:
                after = own - whole
                pose = blended(pose, rig.CLIPS["Run"][0](after + 0.30), float(rig.ease(after / 0.16)))
                gone = rig.RUN_SPEED * (after - 0.10 * (1 - np.exp(-after / 0.10)))
            way = np.radians(turn)
            actors[which].stands(rig.solve(pose), (x + np.sin(way) * gone, y - np.cos(way) * gone, 0), turn)


def in_turn(clips, t):
    """One clip after another; the last goes on."""
    for clip in clips[:-1]:
        whole = rig.CLIPS[clip][1]
        if t < whole:
            return moment(clip, t)
        t -= whole
    return moment(clips[-1], t)


def hole_at(x, y, seed):
    """Black, with a torn edge: only for the film. In the game the ground breaks with an effect of its own."""
    rng = np.random.default_rng(seed)
    a = np.linspace(0, 2 * np.pi, 22, endpoint=False)
    far = 42 * rng.uniform(0.78, 1.12, 22)
    thing = kit.new_mesh("hole", np.stack((far * np.cos(a), 0.85 * far * np.sin(a), np.full(22, 0.35)), 1), [tuple(range(22))])
    thing.data.materials.append(kit.plain("hole", (0.0, 0.0, 0.0), 1.0))
    thing.location = (x, y, 0)
    return thing


def film(folder, rest):
    """Pictures `film_0000.png` and on, for ffmpeg. What lies there already is not made again."""
    shared.stage("middle")
    actors = {which: Actor(folder, which, 0.94 + 0.03 * (which * 7 % 5)) for which in (5, 0, 2, 7, 4)}
    holes = [hole_at(x, y + 22, k) for k, (_, x, y, _, _) in enumerate(HOLES)]
    person = {what: kit.person(place=place) for what, place in (("run", (40, 150, 0)), ("swipes", (118, -58, 0)), ("climb", (-60, -185, 0)), ("others", (-215, -75, 0)))}
    kit.game_camera(800, (0, 0, 45))
    bpy.context.scene.cycles.samples = 24
    bpy.context.scene.render.use_persistent_data = True
    n, made = 0, 0
    for what, long, speed, shown in PARTS:
        for k in range(round(long * RATE)):
            path = folder / f"film_{n:04}.png"
            n += 1
            if path.exists() or (rest and n % int(rest[0])):
                continue
            if len(rest) > 1 and made >= int(rest[1]):
                return
            made += 1
            play(what, k / RATE * speed, actors, holes)
            for name, things in person.items():
                for thing in things:
                    thing.hide_render = not (what.endswith(name) or (name == "others" and (what in SCENES or what in ("trot", "afraid"))))
            size = (round(1440 / shown), round(810 / shown))
            kit.picture(path, size, tuple(0.5 + way * shown / 2 for way in (-1, -1, 1, 1)))


def main():
    what, folder, *rest = sys.argv[sys.argv.index("--") + 1 :]
    {"sheet": sheet, "film": film}[what](pathlib.Path(folder), rest)


if __name__ == "__main__":
    main()
