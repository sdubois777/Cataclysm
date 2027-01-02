"""python light.py <picture prefix>   how bright skin in the sun, shoulders, hands and floor are in the fight's picture"""
import sys
sys.dont_write_bytecode = True
import numpy as np
from PIL import Image
u = sys.argv[1]
a = np.asarray(Image.open(u + "ids.png").convert("RGB")).astype(int)
L = np.asarray(Image.open(u + "game.png").convert("L")).astype(float)
it = a[..., 2] > 200
ys, xs = np.nonzero(it)
x0, x1, y0, y1 = xs.min(), xs.max(), ys.min(), ys.max()
box = lambda a_, b_, c, d: (slice(int(y0 + c * (y1 - y0)), int(y0 + d * (y1 - y0))), slice(int(x0 + a_ * (x1 - x0)), int(x0 + b_ * (x1 - x0))))
for name, b in (("shoulder left in the picture", box(.16, .34, .22, .40)), ("shoulder right", box(.66, .84, .22, .40)), ("hand left", box(.02, .22, .75, .98)), ("hand right", box(.76, .97, .75, .98))):
    k = it[b]
    print(name, "average", round(L[b][k].mean()), "without gaps under 30:", round(L[b][k & (L[b] > 30)].mean()), "brightest tenth", round(np.percentile(L[b][k], 90)))
b = L[~it & (a[..., 2] < 20)]
print("floor", round(np.median(b)), "| giant 1 5 50 95 99 of 100:", np.percentile(L[it], (1, 5, 50, 95, 99)).round())
red, green, blue = (a[..., i] for i in range(3))
face = it & (abs(red - 168) < 5) & (abs(green - 248) < 5) & (np.arange(len(a))[:, None] < y0 + .5 * (y1 - y0))
hips = it & (blue < 243) & ~face
for name, k in (("the giant's own head", face), ("hip cloths", hips)):
    if k.any():
        print(name, "dots", int(k.sum()), "average", round(L[k].mean()), "without gaps under 30:", round(L[k & (L > 30)].mean()), "brightest tenth", round(np.percentile(L[k], 90)))
