"""python share.py <picture prefix, as c_f_>   from the pictures with one colour for each part: how much of the giant is neither body nor body part, and how bright it is. Writes numbers.json"""
import sys, json; sys.dont_write_bytecode = True; import numpy as np; from PIL import Image
out = {}
for name, pic, form in (("full", sys.argv[1] + "ids", sys.argv[1] + "game"),):
    a = np.asarray(Image.open(pic + ".png").convert("RGB")).astype(int); L = np.asarray(Image.open(form + ".png").convert("L")).astype(float); it = a[..., 2] > 200; core = it & (a[..., 0] < 4) & (a[..., 1] < 4); ys, xs = np.nonzero(it); skin = L[it & ~core]; floor = L[(a[..., 2] < 20)]
    out[name] = dict(area=int(it.sum()), neither=round(100 * core.sum() / it.sum(), 2), box=[int(k) for k in (xs.min(), ys.min(), xs.max(), ys.max())], wide=int(np.ptp(xs)), skin_10_50_90_99=[int(k) for k in np.percentile(skin, (10, 50, 90, 99))], brighter_than_95=round(100 * (skin > 95).mean(), 1), darker_than_25=round(100 * (skin < 25).mean(), 1), floor=int(np.median(floor)))
    print(name, out[name])
json.dump(out, open("numbers.json", "w"), indent=1)
