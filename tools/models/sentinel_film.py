"""The Corrupted Sentinel's movements in Blender: sheets to judge them by, and films from the game's camera.

    python blender_slot.py --background --factory-startup -t 4 --python sentinel_film.py -- sheet <folder> <clip>[:<pictures>] ...
    ... -- film <folder> [<every so many pictures>] [<at most so many>]

The pictures of the imps' skin and of the Sentinel's iron have to lie in the folder. The movements are in `sentinel_clips.py`. The finished body is kept in the
folder as `sentinel_body.pkl`: take that file away when the shapes change.
"""

from __future__ import annotations

import pathlib
import pickle
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import imp_models  # noqa: E402
import imp_moves  # noqa: E402
import numpy as np  # noqa: E402
import sentinel_clips as clips  # noqa: E402
import sentinel_models as models  # noqa: E402
import sentinel_rig as rig  # noqa: E402
import sentinel_shapes as shapes  # noqa: E402
import skill_models as shared  # noqa: E402

bpy = kit.bpy


def numbers(folder):
    """The body cold and with the whole warning lit, and at which moment of the warning each corner lights up."""
    kept = folder / "sentinel_body.pkl"
    if kept.exists():
        return pickle.loads(kept.read_bytes())
    cold, lit, m = models.body(0.0), models.body(1.0), shapes.made()
    when = []
    for part in lit:
        best, first = np.zeros(len(part[0])), np.zeros(len(part[0]))
        for place, far, _, begins, then in m.hot:
            here = then * np.clip(1.25 - np.linalg.norm(part[0] - place, axis=1) / far, 0, 1)
            first, best = np.where(here > best, begins, first), np.maximum(here, best)
        when.append(first)
    kept.write_bytes(pickle.dumps((cold, lit, when)))
    return cold, lit, when


class Actor:
    """One Sentinel whose corners are moved from picture to picture, and whose cracks light up."""

    def __init__(self, folder, made=None):
        self.cold, self.lit, self.when = made or numbers(folder)
        bones = rig.solve(rig.STANDS["bolt"])
        stuff = imp_models.material(folder, calm=models.CALM), models.forged(folder)
        self.things = [models.put(name, part, one, bones) for name, part, one in zip(("flesh", "iron"), self.cold, stuff, strict=True)]
        self.corner = []
        for thing in self.things:
            which = np.empty(len(thing.data.loops), int)
            thing.data.loops.foreach_get("vertex_index", which)
            self.corner.append(which)
        self.state = None

    def stands(self, pose, place=(0, 0, 0), turn=0.0, glow=(0.0, 1.0)):
        bones = rig.solve(pose)
        for k, thing in enumerate(self.things):
            thing.data.vertices.foreach_set("co", rig.moved(self.cold[k][0], self.cold[k][4], bones).astype(np.float32).ravel())
            if glow != self.state:
                share = np.clip((glow[0] * 1.12 - self.when[k]) / 0.12, 0, 1) * glow[1]
                known = self.cold[k][3] + (self.lit[k][3] - self.cold[k][3]) * share[:, None]
                known = known * (1, glow[2] if len(glow) > 2 else 1, 1, 1)  # a dead one goes dark
                thing.data.color_attributes["Col"].data.foreach_set("color", known[self.corner[k]].astype(np.float32).ravel())
            thing.data.update()
            thing.location, thing.rotation_euler = place, (0, 0, np.radians(turn))
        self.state = glow

    def shown(self, yes):
        for thing in self.things:
            thing.hide_render = not yes


def moment(clip, t):
    make, whole, goes_round, _ = clips.CLIPS[clip]
    return make(t % whole if goes_round else min(max(t, 0), whole))


def sheet(folder, wanted):
    """Each movement in some pictures, from the side and from half in front, in plain light: quick, to judge the poses."""
    shared.stage(True)
    actor = Actor(folder)
    bpy.context.scene.cycles.samples = 10
    for clip in wanted:
        clip, _, count = clip.partition(":")
        whole, count = clips.CLIPS[clip][1], int(count or 8)
        for k in range(count):
            t = whole * k / (count if clips.CLIPS[clip][2] else count - 1)
            actor.stands(moment(clip, t), glow=clips.warning(clip, t))
            for view, place in (("side", (-900, 30, 180)), ("front", (420, -760, 330))):
                kit.camera(place, (0, 60, 120), 34)
                kit.picture(folder / f"{clip}_{view}_{k:02}.png", (460, 400))


# the film -----------------------------------------------------------------------------------------------------------------

RATE = 30
#: Each part: how long, at what speed, and how much of the screen is shown.
PARTS = (("fight", 7.0, 1.0, 0.66), ("bolt", 2.4, 0.5, 0.38), ("mortar", 4.0, 0.6, 0.50), ("struck", 2.1, 1.0, 0.62), ("stunned", 3.4, 1.0, 0.56), ("afraid", 1.6, 1.0, 0.60), ("deaths", 2.4, 1.0, 0.80))
#: The first part: where the Sentinel stands still, which way it looks, how long it walks until then, and what it does after that.
STANDS_AT, LOOKS, WALKS = np.array((-165.0, 45.0, 0)), 62.0, 1.9
FIGHTS = (("Walk", WALKS), ("Bolt", 1.0), ("Bolt", 1.0), ("Mortar", 2.3), ("Wait", 9.0))
MAN = (215, -120, 0)
#: The imps that run past it at the man: which, how far beside the Sentinel's line, when each arrives, and on which side of the man it stops, in degrees.
RUNNERS = ((5, 130, 1.55, 60), (7, -110, 2.0, -75), (2, 215, 2.35, 125))
NEAR = 100
#: Which Sentinel, where, which way it looks, clip after clip, and when it begins.
SCENES = {
    "bolt": ((0, -10, 0, 60, ("Bolt", "Wait"), 0.1),),
    "mortar": ((0, -30, -80, 60, ("Mortar", "Wait"), 0.05),),
    "struck": tuple((k, x, y, 40, (f"Struck_{way}", "Wait"), 0.15 + 0.45 * k) for k, (x, y, way) in enumerate(((-250, 60, "Front"), (-30, 20, "Back"), (190, 60, "Left")))),
    "stunned": ((0, -150, 40, 40, ("Stun", "Stunned"), 0.15), (1, 130, 30, 40, ("Fall", "Down", "GetUp", "Wait"), 0.15)),
    "deaths": ((0, -330, 0, 40, ("Death_Slumps",), 0.15), (1, 40, -70, 20, ("Death_Backfires",), 0.45), (2, 300, 40, 55, ("Death_Topples",), 0.3)),
}
BLENDS = 0.18


def blended(a, b, share):
    return clips.from_row(clips.as_row(a) * (1 - share) + clips.as_row(b) * share)


def in_turn(row, t):
    """One clip after another, each let into the next as the game does it, and the glow that belongs to them."""
    begins = 0.0
    for k, (clip, whole) in enumerate(row):
        if t < begins + whole or k == len(row) - 1:
            pose = moment(clip, t - begins)
            if k and t - begins < BLENDS and row[k - 1][0] in ("Walk", "Down"):
                before, long = row[k - 1]
                pose = blended(moment(before, long + t - begins), pose, float(clips.ease((t - begins) / BLENDS)))
            return pose, clips.warning(clip, t - begins)
        begins += whole
    return None


def play(what, t, sentinels, imps):
    for one in sentinels:
        one.shown(False)
    for imp in imps.values():
        imp.thing.hide_render = True
    if what in ("fight", "afraid"):
        way = np.array((np.sin(np.radians(LOOKS)), -np.cos(np.radians(LOOKS)), 0))
        aside = np.array((way[1], -way[0], 0))
        sentinels[0].shown(True)
        if what == "afraid":
            sentinels[0].stands(moment("Afraid", t), way * clips.WALK_SPEED * 1.2 * (t - 0.8), LOOKS)
            return
        pose, glow = in_turn(FIGHTS, t)
        sentinels[0].stands(pose, STANDS_AT - way * clips.WALK_SPEED * max(WALKS - t, 0), LOOKS, glow)
        for which, beside, arrives, side in RUNNERS:
            imp = imps[which]
            imp.thing.hide_render = False
            out = np.radians(side)
            there = np.array(MAN) + NEAR * (-way * np.cos(out) + aside * np.sin(out))
            to = there - (STANDS_AT + aside * beside)
            to /= np.linalg.norm(to)
            turn = np.degrees(np.arctan2(to[0], -to[1]))
            faces = np.degrees(np.arctan2(MAN[0] - there[0], there[1] - MAN[1]))
            turn += ((faces - turn + 180) % 360 - 180) * float(clips.ease((t - arrives) / 0.2))
            if t < arrives:
                imp.stands(imp_moves.moment("Run", t + 0.13 * which), there - to * imp_moves.rig.RUN_SPEED * (arrives - t), turn)
            else:
                n = int((t - arrives) / 0.8)
                imp.stands(imp_moves.moment(f"Swipe_{(n + which) % 3 + 1}", (t - arrives) - 0.8 * n), there, turn)
        return
    for which, x, y, turn, names, begins in SCENES[what]:
        sentinels[which].shown(True)
        pose, glow = in_turn([(name, 1.8 if name == "Down" else clips.CLIPS[name][1]) for name in names], t - begins)
        if what == "deaths":
            glow = (0.0, 1.0, 1 - float(np.clip((t - begins) / clips.CLIPS[names[0]][1], 0, 1)))
        sentinels[which].stands(pose, (x, y, 0), turn, glow)


def film(folder, rest):
    """Pictures `film_0000.png` and on, for ffmpeg. What lies there already is not made again."""
    shared.stage("middle")
    made = numbers(folder)
    sentinels = [Actor(folder, made) for _ in range(3)]
    imps = {which: imp_moves.Actor(folder, which, 0.94 + 0.03 * (which * 7 % 5)) for which, *_ in RUNNERS}
    person = {"fight": kit.person(place=MAN), "stunned": kit.person(place=(-10, -120, 0)), "deaths": kit.person(place=(-120, -190, 0)), "struck": kit.person(place=(80, -150, 0))}
    kit.game_camera(800, (0, 0, 60))
    bpy.context.scene.cycles.samples = 24
    bpy.context.scene.render.use_persistent_data = True
    n, count = 0, 0
    for what, long, speed, shown in PARTS:
        for k in range(round(long * RATE)):
            path = folder / f"film_{n:04}.png"
            n += 1
            if path.exists() or (rest and n % int(rest[0])):
                continue
            if len(rest) > 1 and count >= int(rest[1]):
                return
            count += 1
            play(what, k / RATE * speed, sentinels, imps)
            for name, things in person.items():
                for thing in things:
                    thing.hide_render = name != what
            kit.picture(path, (round(1440 / shown), round(810 / shown)), tuple(0.5 + way * shown / 2 for way in (-1, -1, 1, 1)))


def main():
    what, folder, *rest = sys.argv[sys.argv.index("--") + 1 :]
    {"sheet": sheet, "film": film}[what](pathlib.Path(folder), rest)


if __name__ == "__main__":
    main()
