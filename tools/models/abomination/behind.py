"""Every corpse alone from behind and from the front, to see whether a cloth shows the body under it.   -- <parts name> <samples>   Writes behind.png and before.png, ten in a row"""
import pickle, sys
sys.dont_write_bytecode = True
sys.path[:0] = ["C:/om1/tools/models", "C:/od1_shots/boss"]
import blender_kit as kit
import bpy
import numpy as np
import dress
from man import I
what, n = sys.argv[sys.argv.index("--") + 1:]
q = pickle.load(open(f"C:/od1_shots/boss/{what}_parts.pickle", "rb"))
kit.fresh_scene()
skin, cloth = dress.flat("s", (.32, .29, .25)), dress.flat("c", (.16, .10, .05))
for way, name in ((1, "behind"), (-1, "before")):
    for o in [o for o in bpy.data.objects if o.type == "MESH"]:
        bpy.data.objects.remove(o)
    k = 0
    for i, p in enumerate(q["parts"]):
        if p["what"] != "whole":
            continue
        t = p["turn"]
        turn = np.stack([t[:, 0] * way, t[:, 1] * way, t[:, 2]])                      # his back to the camera
        mid = p["points"][[I["hip_L"], I["hip_R"]]].mean(0)
        place = np.array((k % 10 * 95 - 430, 0, 310 - k // 10 * 103))
        for r in [dict(corners=p["corners"], faces=p["faces"], m=skin)] + [dict(corners=r["corners"], faces=r["faces"], m=cloth) for r in q["laid"] if r["part"] == i and r["stuff"] == "cloth"]:
            use, back = np.unique(r["faces"], return_inverse=True)
            x = (r["corners"][use] - mid) @ turn.T
            keep = np.linalg.norm(x, axis=1) < 47
            f = back.reshape(r["faces"].shape)
            f = f[keep[f].all(1)]
            if len(f):
                dress.thing(f"{k}", x + place, f, np.ones(x.shape), x, r["m"])
        k += 1
    print("OM1", name, k)
    s = bpy.context.scene
    s.world = bpy.data.worlds.new("w")
    s.world.use_nodes = True
    s.world.node_tree.nodes["Background"].inputs[0].default_value = (.25, .25, .27, 1)
    kit.lamp((-500, 900, 900), (0, 0, 0), 900, 300, (1, 1, 1))
    kit.camera((0, 2600, 0), (0, 0, -5), 22)
    s.cycles.samples = int(n)
    kit.picture(f"C:/od1_shots/boss/{name}.png", (1800, 1330))
