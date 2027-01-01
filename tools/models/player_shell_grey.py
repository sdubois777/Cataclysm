"""Shell and thorns in plain grey: the whole figure with all seven pieces, or some of them.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_shell_grey.py --
    B <bodies' folder> <the leather's work folder> <work folder> <Sex>_<which> [views=front,side,back,head,game,...] [slots=HEAD,...] [under=<the linen's folder>] [iron=<files of another set's pieces>,...] [coarse=1.6] [wide=900] [word=_x]

Each stuff has its own grey, as light or dark as it will be, and no colour. The views, the lamps and the floor are the mail's (`player_mail_grey`), `game`
and `gameback` the game's camera on the calibrated stage. `under` dresses the body in the plain linen, for a piece that is worn alone.
"""

from __future__ import annotations

import math
import pathlib
import sys
import time

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import blender_kit as kit  # noqa: E402
import gear_stage  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_mail_grey as mg  # noqa: E402
import player_shell as ps  # noqa: E402
import player_shell_real as real  # noqa: E402
import player_shell_worn as worn  # noqa: E402

GREY = {"skin": (0.34, 0.6), "shell": (0.14, 0.45), "horn": (0.40, 0.5), "jaw": (0.13, 0.4), "leather": (0.07, 0.6), "strap": (0.05, 0.6), "linen": (0.20, 0.95), "hair": (0.07, 0.9), "bronze": (0.26, 0.42), "void": (0.0, 1.0), "shirt": (0.45, 0.95), "iron": (0.22, 0.42)}


def trousers_of(folder, name):
    """The close leather trousers as they fell (the leather outfit's), without what the boot hides: (points, faces)."""
    told = np.load(pathlib.Path(folder) / f"leather_{name}_s5.npz")
    return np.asarray(told["trousers"], float), np.asarray(told["trousers_faces"])


def main(words):
    import bpy

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, leather, work, name = (w for w in words if "=" not in w)
    wide, word, slots = int(options.get("wide", 900)), options.get("word", ""), tuple(options.get("slots", ",".join(worn.SLOTS)).split(","))
    ps.COARSE = float(options.get("coarse", 1.6))
    body = pb.body_now(pathlib.Path(bodies), *name.split("_", 1))
    points, faces = trousers_of(leather, name)
    began = time.time()
    parts = worn.build(body, (points, faces), slots)
    if "trousers" in parts:
        parts["trousers"]["faces"] = faces[points[faces][..., 2].max(1) > worn.BOOT_TOP - 4.0] if "BOOTS" in slots else faces
    print("## built", len(parts), "parts,", sum(len(p["points"]) for p in parts.values()), "points in", round(time.time() - began), "s", flush=True)
    kit.fresh_scene()
    kit.use_graphics_card(int(options.get("samples", 48)))
    looks = {k: kit.plain(k, (c, c, c), rough) for k, (c, rough) in GREY.items()}
    next(n for n in looks["void"].node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Specular IOR Level"].default_value = 0.0
    kit.new_mesh("skin", body.corners, body.faces).data.materials.append(looks["skin"])
    real.others(options, name, looks["shirt"], looks["iron"])
    nodes = looks["shell"].node_tree                         # where a shell runs on into its horn the grey runs on too
    mixed, told = nodes.nodes.new("ShaderNodeMix"), nodes.nodes.new("ShaderNodeAttribute")
    mixed.data_type, told.attribute_name = "RGBA", "horn"
    mixed.inputs["A"].default_value, mixed.inputs["B"].default_value = ((*[GREY[k][0]] * 3, 1.0) for k in ("shell", "horn"))
    nodes.links.new(told.outputs["Fac"], mixed.inputs["Factor"])
    nodes.links.new(mixed.outputs["Result"], next(n for n in nodes.nodes if n.type == "BSDF_PRINCIPLED").inputs["Base Color"])
    for key, part in parts.items():
        four = part["faces"].shape[1] == 4
        thing = (real.mesh_of if four else kit.new_mesh)(key, part["points"], part["faces"])
        thing.data.materials.append(looks[part["kind"]])
        if part["marks"] is not None:
            real.rs.painted(thing, "horn", part["marks"]["horn"])
    fixed = set(bpy.data.objects)
    for view in options.get("views", "front,side,back").split(","):
        for thing in set(bpy.data.objects) - fixed:
            bpy.data.objects.remove(thing)
        out = pathlib.Path(work) / f"grey_{name}{word}_{view}.png"
        if view.startswith("game"):
            far, steep, degrees, dots = mg.GAME
            turn = {"game": 25.0, "gameback": 205.0}[view]
            aim = gear_stage.light()
            kit.camera(mg.turned((0, -far * math.cos(math.radians(steep)), 90 + far * math.sin(math.radians(steep))), turn), (0, 0, 90), degrees)
            aim(40.0 - turn)
            kit.picture(out, (dots, dots), look=gear_stage.LOOK)
            bpy.context.scene.world = None
            shown = bpy.context.scene.view_settings
            shown.view_transform, shown.exposure = "AgX", 0.0
            continue
        turn, high, far, over, width, tall = real.STAND[view]
        kit.new_mesh("floor", [(-3000, -3000, 0), (3000, -3000, 0), (3000, 3000, 0), (-3000, 3000, 0)], [(0, 1, 2, 3)], False).data.materials.append(kit.plain("floor", (0.05,) * 3, 0.9))
        kit.background((0.5, 0.5, 0.5), 0.25)
        for at, aim_at, size, watts in (((-230, -260, 300), 95, 150, 230), ((300, -120, 120), 80, 220, 60), ((120, 320, 260), 110, 160, 150)):
            kit.lamp(mg.turned(at, turn), (0, 0, aim_at), size, watts, (1.0, 1.0, 1.0))
        shift = (38.0, 4.0, 0.0) if view == "arm" else (0.0, 0.0, 0.0)
        kit.camera(np.array(mg.turned((0, -far, high + over), turn)) + shift, (shift[0], shift[1], high), 2 * math.degrees(math.atan(0.5 * width / far)))
        kit.picture(out, (wide, int(wide * tall)))
        print("## made", out.name, flush=True)


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1:])
