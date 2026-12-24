"""The enemy that is struck in the skill bar's pictures: our own Imp, finer than in the game and in a pose for each picture.

    blender --background --factory-startup --python skillpic_imp.py -- <folder with imp_models.py> <folder with imp_colour.png> <folder for the results> [poses]

It asks the Imp's own scripts for the body, the bones and the material and writes `imp_<pose>.blend` with one collection, `imp`. The Imp's folder
is only read. NOTHING HERE USES AN ART PACK.
"""

from __future__ import annotations

import pathlib
import sys

sys.dont_write_bytecode = True
SCRIPTS, PICTURES, OUT = (pathlib.Path(k) for k in sys.argv[sys.argv.index("--") + 1:][:3])
ONLY = sys.argv[sys.argv.index("--") + 4:]
sys.path.insert(0, str(SCRIPTS))
import blender_kit as kit  # noqa: E402
import imp_models as imps  # noqa: E402
import imp_rig as rig  # noqa: E402

bpy = kit.bpy
#: The game's Imp has 6,200 triangles; near by, its cords and plates need these.
FINE = 90000

POSES = {
    # RUN THROUGH from its right side to its left: thrown up from the floor, the back arched, the head torn back, the arms wide.
    "pierced": rig.Pose(body=(0, 10, 58), lean=(-8, 0, 8), back=(-26, 0, 0), head=(-10, 6, -14), jaw=34, hand_l=(48, -20, 50), hand_r=(-46, -34, 38), foot_l=(16, 2, 0), foot_r=(-17, 22, 0), hands=(-20, -10), claws=(20, 25), feet=(10, 30),
                        tail=(20, 0, -20, 20, 30, 30)),
    # IT STANDS upright, turned to us, the head pulled aside from what struck its right shoulder.
    "stands": rig.Pose(body=(0, 8, 57), lean=(0, 3, 0), back=(-16, 3, 0), head=(2, 14, 14), jaw=34, hand_l=(44, -24, 34), hand_r=(-40, -26, 30), foot_l=(17, 0, 0), foot_r=(-18, 14, 0), hands=(-10, -10), claws=(25, 25), feet=(10, 20), tail=(20, 0, -20, 20, 30, 30)),
    # BOUND: the head forced down, the arms pulled to its back.
    "bound": rig.Pose(body=(0, 8, 55), lean=(8, 0, 0), back=(-6, 0, 0), head=(26, 0, 6), jaw=26, hand_l=(25, 18, 46), hand_r=(-25, 18, 46), foot_l=(17, 0, 0), foot_r=(-18, 12, 0), hands=(-10, -10), claws=(40, 40), feet=(10, 20), tail=(20, 0, -20, 20, 30, 30)),
    # IT CLIMBS out of something: both hands on the edge before it, the head up.
    "climbs": rig.Pose(body=(0, 8, 55), lean=(8, 0, 0), back=(-10, 0, 0), head=(4, 0, 6), jaw=36, hand_l=(37, -30, 44), hand_r=(-37, -30, 44), foot_l=(17, 0, 0), foot_r=(-18, 12, 0), hands=(20, 20), claws=(35, 35), feet=(10, 20), tail=(20, 0, -20, 20, 30, 30)),
    # IT CROUCHES and does not know what comes down on it.
    "crouches": rig.changed(rig.STAND, lean=(34, 0, 0), back=(8, 0, 0), head=(-52, 0, -4), jaw=22),
}


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    imps.SKIN = FINE
    imps.ROUND.update(horn=(20, 24), claw=(14, 12), tooth=(12, 8), eye=(24, 14))
    one = imps.FIRST[1]
    kit.fresh_scene()
    corners, faces, places, known, share = imps.body(one)
    for name, pose in POSES.items():
        if ONLY and name not in ONLY:
            continue
        kit.fresh_scene()
        bones = rig.solve(pose)
        bones = bones if one.heavy == "r" else rig.turned_over(bones)
        thing = imps.put("imp", (rig.moved(corners, share, bones), faces, places, known, share), imps.material(PICTURES, one.tone))
        thing.data.shade_smooth()
        group = bpy.data.collections.new("imp")
        bpy.context.scene.collection.children.link(group)
        for k in list(bpy.context.scene.collection.objects):
            bpy.context.scene.collection.objects.unlink(k)
            group.objects.link(k)
        bpy.ops.file.pack_all()
        bpy.ops.wm.save_as_mainfile(filepath=str(OUT / f"imp_{name}.blend"), compress=True)
        kit.use_graphics_card(48)
        kit.lamp((-160, -220, 220), (0, 0, 50), 90, 120, (1.0, 0.95, 0.88))
        kit.lamp((200, 120, 160), (0, 0, 50), 80, 60, (0.75, 0.85, 1.0))
        kit.background((0.4, 0.42, 0.46), 0.35)
        for view, place in (("front", (0, -330, 90)), ("side", (330, 0, 90)), ("back", (0, 330, 90))):
            kit.camera(place, (0, 0, 52), 27)
            kit.picture(OUT / f"imp_{name}_{view}.png", (700, 700))


if __name__ == "__main__":
    main()
