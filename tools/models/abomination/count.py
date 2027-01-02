"""python count.py [small]   how many corpses can be seen as people from the fight's camera: at least 35 of 100 of its own outline and 40 of 100 of its trunk are not covered. Writes stand_seen.json"""
import json, pickle, sys
sys.dont_write_bytecode = True
import numpy as np
import man as m
small = "small" in sys.argv
q = pickle.load(open("stand_parts.pickle", "rb"))
five_ = pickle.load(open("five.pickle", "rb"))
trunk = {k: np.isin(d["weights"].argmax(1), [m.NAMES.index(n) for n in ("pelvis", "waist", "chest", "neck", "head")]) for k, d in five_.items()}
cam = m.unit(np.array((0, -.62, .78)))
right, size, s = np.array((1., 0, 0)), 1000, 1.25
up = np.cross(cam, right)
parts = [r for r in q["parts"] if not (small and r["group"])]
deep, who, mine = np.full(size * size, -1e9), np.full(size * size, -1), {}
for i, r in enumerate(parts):
    f = r["corners"][r["faces"]]
    ok = np.zeros(len(r["corners"]), bool)
    ok[:r["own"]] = trunk[r["kind"]]
    t = ok[r["faces"]].all(1)
    P = np.concatenate([(f * np.array(w)[None, :, None]).sum(1) for w in ((.25, .25, .25, .25), (.7, .1, .1, .1), (.1, .7, .1, .1), (.1, .1, .7, .1), (.1, .1, .1, .7))])
    T = np.tile(t, 5)
    k = (size / 2 - (P @ up - 180) * s).astype(int) * size + (P @ right * s + size / 2).astype(int)
    z = P @ cam
    o = np.argsort(z)
    near = np.full(size * size, -1e9)
    near[k[o]] = z[o]
    mine[i] = (np.unique(k), np.unique(k[T]))
    win = near > deep
    deep[win], who[win] = near[win], i
people = [i for i, r in enumerate(parts) if r["what"] in ("whole", "top") and not r["name"].startswith("inner")]
good = {parts[i]["name"]: [round(float((who[a] == i).mean()), 2) for a in mine[i]] for i in people}
seen = [n for n, (a, t) in good.items() if a > .35 and t > .40]
head = [n for n, (a, t) in good.items() if a > .80]
print("small" if small else "full", "corpses seen as people", len(seen), "of", len(people), "| four fifths uncovered:", head)
json.dump(seen, open("stand_seen.json", "w"))
