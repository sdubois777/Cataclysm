"""Films of the Nexus's light body in its room, from 12 m at the angle of the game's camera: each movement as the game gets it from `nexus_moves.py`.

    -- <folder of the light body> <folder for the films> <pictures a second> <film> ...

A film is one movement or several one after the other, joined by `+`: `Smash`, `Devour_In+Devour_Pull+Spent`, `Idle+Turn_Right+Turn_Left`. A turning
movement is played as the game plays it: the body turns `TURNS` degrees a second, and the clip goes once round for every `A_ROUND` degrees of that, so
the film shows whether what holds the floor stays where it is.

FIRST IT DRAWS THE BODY AS IT STANDS from two places of the game's stills, `room_near.png` and `room_back.png`, and from the game's camera,
`room_12m.png`: the game's own stills are measured against the first two (`tools/void_nexus_film.py`), how bright the skin is against the floor.

It writes `<film>/0001.png` and so on, `<film>.mp4` where ffmpeg is there, and `<film>_sheet.jpg`: the middle of twelve of its pictures in their order, for a reader
who cannot play a film. Each line `VN1 <film>` says how far the lowest point of the body is from the floor over the whole film, and the longest edge
against its length at rest.
"""
import pathlib
import shutil
import subprocess
import sys

sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent), str(pathlib.Path(__file__).resolve().parents[1])]
import blender_kit as kit  # noqa: E402
import nexus_moves as nm  # noqa: E402
import nexus_new as nx  # noqa: E402
import nexus_room  # noqa: E402
import numpy as np  # noqa: E402
import today_far as far  # noqa: E402
import voidling_game as vg  # noqa: E402

folder, out, rate, *films = sys.argv[sys.argv.index("--") + 1:]
folder, out, rate = pathlib.Path(folder), pathlib.Path(out), float(rate)
bpy, G, nr = kit.bpy, nm.G, nm.nr
#: How fast the game turns it, in degrees a second (`FCataclysmVoidNexusFight::TurnDegreesPerSecond`).
TURNS = 120.0
#: Where the player stands, and the picture's size: the game's shape, small enough for a film.
PLAYER, SIZE = (0, -500, 0), (960, 404)
#: What the films' camera looks at: between the player and the boss, a little above the floor. The game's camera looks at the player, and from
#: there everything of him above his eyes is outside the picture; a film made to judge a movement shows the whole of him, arms raised.
LOOKS_AT = (0, -220, 190)
#: The two stills the game's are measured against: from where, at what (the body's centimetres), how wide in degrees.
STILLS = {"near": ((-420, -1180, 620), (0, -60, 290), 56), "back": ((620, 1000, 700), (0, 0, 270), 52)}


def game_look(folder, sheet):
    """The set's material as the game draws it, with the sheen `void_nexus_import.py` gives it there."""
    made = vg.game_material(folder, f"nexus_{sheet}")
    next(n for n in made.node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Specular IOR Level"].default_value = nm.SHINES[str(sheet)]
    return made


def times(film):
    """Each picture of a film: the movement, its time in the clip, and how far the body has turned by then (degrees)."""
    rows, turned = [], 0.0
    for clip in film.split("+"):
        row = nm.CLIPS[clip]
        side = {"Turn_Left": 1.0, "Turn_Right": -1.0}.get(clip, 0.0)
        # A TURN IS FILMED FOR A QUARTER OF A ROUND OF THE BODY, which is what it turns to face a player who ran past it.
        long = 90.0 / TURNS if side else row.seconds
        for k in range(int(round(long * rate))):
            t = k / rate
            at = (t * TURNS / nr.old.A_ROUND * row.seconds) % row.seconds if side else t
            rows.append((clip, at, turned + side * TURNS * t))
        turned += side * 90.0
    return rows


def main():
    kit.fresh_scene()
    nx.room_light()
    for thing in [k for k in bpy.context.scene.objects if k.type == "LIGHT" or k.name.startswith("floor")]:
        bpy.data.objects.remove(thing)
    nexus_room.room(0.35)
    kit.use_graphics_card(24)
    kit.person(height=186, place=PLAYER, colour=(0.45, 0.43, 0.42))
    kit.camera((0, PLAYER[1] - 50 * 12, 90 + 86.6 * 12), (0, PLAYER[1], 90), far.WIDE)

    q = np.load(folder / "nexus.npz")
    names = [str(b) for b in q["bones"]]
    moves = nm.Moves(folder)
    rest_at, share, faces = q["corners"] / G, q["weights"].astype(float), q["faces"]
    rest = np.maximum(np.linalg.norm(np.diff(q["corners"][faces][:, [0, 1, 2, 0]], axis=1), axis=2), 1.5)
    body = kit.new_mesh("light", q["corners"], faces.tolist())
    body.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", q["uv"].astype(np.float32).ravel())
    for sheet in q["sheets"]:
        body.data.materials.append(game_look(folder, sheet))
    body.data.polygons.foreach_set("material_index", q["sheet_of"].astype(np.int32))
    for polygon in body.data.polygons:
        polygon.use_smooth = True
    data = bpy.data.lights.new("throat", "POINT")
    data.energy, data.color, data.shadow_soft_size = 16e4, (0.36, 0.10, 1.0), 26
    throat = bpy.data.objects.new("throat", data)
    bpy.context.scene.collection.objects.link(throat)
    in_the_chest = nx.MOUTH - nx.OUT * 98 - moves.r.place["chest"]

    def put(x, in_body, spin):
        body.data.vertices.foreach_set("co", x.astype(np.float32).ravel())
        body.data.update()
        turn, at = in_body["chest"]
        throat.location = spin @ ((at + turn @ in_the_chest) * G)

    # AS IT STANDS, from the places of the game's stills (`CataclysmVoidNexusFilm.cpp`), each 1920 by 1080 as the game's are.
    out.mkdir(parents=True, exist_ok=True)
    standing = {n: (turn, at / G) for n, (turn, at) in moves.bones("Idle", 0.0).items()}
    put(moves.r.moved(rest_at, names, share, standing) * G, standing, np.eye(3))
    kit.picture(out / "room_12m.png", (1920, 810))
    for name, (place, at, wide) in STILLS.items():
        kit.camera(place, at, wide)
        kit.picture(out / f"room_{name}.png", (1920, 1080))
    kit.camera((LOOKS_AT[0], LOOKS_AT[1] - 50 * 12, LOOKS_AT[2] + 86.6 * 12), LOOKS_AT, far.WIDE)

    for film in films:
        where = out / film.replace("+", "_")
        where.mkdir(parents=True, exist_ok=True)
        lowest, highest, longest, made = 1e9, -1e9, 0.0, []
        for k, (clip, t, turned) in enumerate(times(film)):
            bones = moves.bones(clip, t)
            in_body = {n: (turn, at / G) for n, (turn, at) in bones.items()}
            spin = nr.turned(0, 0, turned)
            x = (moves.r.moved(rest_at, names, share, in_body) * G) @ spin.T
            put(x, in_body, spin)
            edges = np.linalg.norm(np.diff(x[faces][:, [0, 1, 2, 0]], axis=1), axis=2) / rest
            lowest, highest, longest = min(lowest, x[:, 2].min()), max(highest, x[:, 2].min()), max(longest, edges.max())
            file = where / f"{k + 1:04d}.png"
            kit.picture(file, SIZE)
            made.append(file)
        print(f"VN1 {film}: {len(made)} pictures, its lowest point between {lowest:.0f} and {highest:.0f} cm, longest edge {longest:.1f} times", flush=True)
        if shutil.which("ffmpeg"):
            subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-framerate", str(rate), "-i", str(where / "%04d.png"), "-pix_fmt", "yuv420p",
                            "-crf", "20", str(where.with_suffix(".mp4"))], check=False)
        # TWELVE OF THEM ON ONE SHEET, four in a row: the middle half of each, dot for dot.
        chosen = [made[int(round(i * (len(made) - 1) / 11))] for i in range(12)]
        wide, high = SIZE[0] // 2, SIZE[1]
        sheet = np.zeros((high * 3, wide * 4, 4), np.float32)
        for i, file in enumerate(chosen):
            picture = bpy.data.images.load(str(file))
            small = np.asarray(picture.pixels[:], np.float32).reshape(SIZE[1], SIZE[0], 4)[:, SIZE[0] // 4:SIZE[0] // 4 + wide]
            row, column = 2 - i // 4, i % 4                                       # Blender's pictures begin at the bottom
            sheet[row * high:(row + 1) * high, column * wide:(column + 1) * wide] = small
            bpy.data.images.remove(picture)
        joined = bpy.data.images.new("sheet", wide * 4, high * 3)
        joined.pixels.foreach_set(sheet.ravel())
        joined.filepath_raw, joined.file_format = str(where.parent / f"{where.name}_sheet.jpg"), "JPEG"
        joined.save()
        bpy.data.images.remove(joined)
        print(f"VN1 written {where.name}_sheet.jpg", flush=True)


main()
