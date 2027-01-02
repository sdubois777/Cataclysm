"""The five dead side by side.   -- <samples> <out> <grey|colour> view...   views: front back heads heads2"""
import pickle, sys
sys.dont_write_bytecode = True
sys.path[:0] = ["C:/om1/tools/models", "C:/om1_shots/work", "C:/om1_shots/work/void", "C:/od1_shots/boss"]
import numpy as np
import dress, five, man as m, room
n, out, how, *views = sys.argv[sys.argv.index("--") + 1:]
room.enter(int(n), wall=False)
DEAD = pickle.load(open("C:/od1_shots/boss/five.pickle", "rb"))
clay = dress.grey()
skin, cloth = dress.look("skin", .62, .55, 1.1), dress.look("cloth", .95, .8, .8, True)
for i, k in enumerate(five.KINDS):
    d = DEAD[k]
    p = m.REST + 0.
    for s, q in (("L", 1), ("R", -1)):
        p[m.I["wr_" + s]] += (8 * q, 0, 2)
    G, at = m.bones(p, None, 16)
    x = five.posed(d, G, at) + ((i - 2) * 72, 0, 0)
    c = d["colour"] if d["colour"] is not None else np.full(x.shape, .25)
    rest = d.get("rest", d["corners"])
    for name in np.unique(d["stuff"]):
        f = d["faces"][d["stuff"] == name]
        use, back = np.unique(f, return_inverse=True)
        tone = c[use] if name != "cloth" else np.full((len(use), 3), (.34, .29, .21))
        dress.thing(f"{k}_{name}", x[use], back.reshape(f.shape), tone, rest[use], clay if how == "grey" else cloth if name == "cloth" else skin)
room.stand(0)
for v in views:
    place, look, wide, size = {"front": ((40, -560, 230), (0, 0, 82), 40, (2000, 1000)), "back": ((-60, 560, 260), (0, 0, 82), 40, (2000, 1000)), "heads": ((20, -240, 190), (0, 0, 142), 74, (2400, 700)), "high": ((0, -420, 560), (0, 0, 90), 36, (2000, 1000))}[v]
    room.shot(f"{out}{v}.png", size, place, look, wide)
