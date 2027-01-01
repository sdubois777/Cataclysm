"""The mail set's pictures in the inventory, from the finished meshes in the pictures written for them.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_mail_items.py --
    B <work folder> <out folder> [Slot ...]     `<out>/items/T_Item_<base>.png` and `<out>/items/T_Grid_<base>.png`, as `player_robes_items.py` has them

The hauberk's sleeves hang as on a standing figure, of the vambraces one is shown, upright, the hand below, and the two shoulder
caps lie close together, each with its outside to the eye.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import gear_look_mail as look  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_clothes_worn as pw  # noqa: E402
import player_gear_export as export  # noqa: E402
import player_robes_items as drawn  # noqa: E402

#: slot: (turned about the upright, leaned toward the eye) in degrees
POSE = {"Head": (30, 8), "Shoulders": (0, 18), "Chest": (-20, 6), "Hands": (20, 4), "Belt": (-30, 22), "Pants": (-20, 6), "Boots": (38, 20)}
#: how far each shoulder cap is turned toward the eye, in degrees, and the room between the two, cm
TO_THE_EYE, APART = 52.0, 2.0


def hanging(net):
    """The hauberk with its arms down, moved by its own weights: turned about one place its sleeves came off at the armpit."""
    pw.POSES["hang"] = pw.both("upperarm", pw.Y, 36) + pw.both("lowerarm", pw.X, -8)
    return pw.posed(net["points"][export.MIDDLE], net["weights"], pw.frames_of(pb.Body(look.LINEN, "Man", export.MIDDLE), "hang"))


def side_by_side(at):
    """The two shoulder caps, each turned with its outside to the eye, beside one another."""
    out = at.copy()
    for side in (-1, 1):
        own = np.sign(at[:, 0]) == side
        a = np.radians(-side * TO_THE_EYE)
        cap = at[own] @ np.array(((np.cos(a), -np.sin(a), 0), (np.sin(a), np.cos(a), 0), (0, 0, 1))).T
        cap -= (cap.min(0) + cap.max(0)) / 2
        out[own] = cap + (side * (np.ptp(cap[:, 0]) + APART) / 2, 0, 0)
    return out


def main(words):
    import blender_kit as kit
    import bmesh
    import bpy

    work, to, *only = words
    work, to, cells = pathlib.Path(work), pathlib.Path(to), drawn.cells()
    (to / "items").mkdir(parents=True, exist_ok=True)
    for slot, base in look.ITEMS.items():
        if only and slot not in only:
            continue
        kit.fresh_scene()
        kit.use_graphics_card(128)
        bpy.context.scene.render.film_transparent = True
        bpy.context.scene.view_settings.view_transform = "ACES 1.3"
        made = {export.MIDDLE: look.pieces(work, "Man", export.MIDDLE)}
        sets = export.sets_of(look, work, "Man", made[export.MIDDLE])
        thing = drawn.worn_as_written(look, work, to, "Man", made, sets, slot)
        if slot == "Hands":
            cut = bmesh.new()
            cut.from_mesh(thing.data)
            bmesh.ops.delete(cut, geom=[face for face in cut.faces if face.calc_center_median().x < 0.0], context="FACES")
            bmesh.ops.delete(cut, geom=[point for point in cut.verts if not point.link_faces], context="VERTS")
            cut.to_mesh(thing.data)
            cut.free()
        first = np.array([v.co for v in thing.data.vertices])
        if slot == "Chest":
            first = hanging(export.joined(look, work, "Man", made, sets, slot))
        elif slot in ("Hands", "Shoulders"):
            first = drawn.one_upright(first) if slot == "Hands" else side_by_side(first)
        drawn.pictured(thing, first, POSE[slot], base, cells[base], to)


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1:])
