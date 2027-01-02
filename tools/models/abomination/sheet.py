"""python sheet.py <grey|colour>   the views of step 2 on one sheet, as sheet_step_2_<kind>.jpg"""
import sys
sys.dont_write_bytecode = True
import numpy as np
from PIL import Image, ImageDraw, ImageFont
O = "C:/od1_shots/boss/"
kind = sys.argv[1]
W = 2400
big = ImageFont.truetype("C:/Windows/Fonts/segoeuib.ttf", 40)
font = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 27)


def I(name):
    return Image.open(O + name + ".png").convert("RGB")


def cut(p, c, w):
    return p.crop(c).resize((w, round(w * (c[3] - c[1]) / (c[2] - c[0]))), Image.LANCZOS)


u = "g_f_" if kind == "grey" else "c_f_"
a = np.asarray(I(u + "ids")).astype(int)
ys, xs = np.nonzero(a[..., 2] > 200)
line = Image.fromarray(np.where(a[..., 2] > 200, 0, 215).astype("uint8")).convert("RGB")
line.save(O + "outline_2.png")
half = 350
mx, my = (xs.min() + xs.max()) // 2 + 60, (ys.min() + ys.max()) // 2
C = (mx - half, my - 300, mx + half, my + 300)
game = I(u + ("grey" if kind == "grey" else "game"))
near = (40, 20, 1160, 1180)
rows = [[("1  the fight's camera, whole picture, 12 m, beside the player", game.resize((W, 1012), Image.LANCZOS))],
        [("2  cut out of picture 1, enlarged 1.7 times", cut(game, C, 1190)), ("3  black outline of picture 2", cut(line, C, 1190))],
        [("4  front, camera at 4.2 m", cut(I(u + "front"), near, 1190)), ("5  back", cut(I(u + "back"), near, 1190))]]
if kind == "colour":
    top = np.unravel_index(np.argmax(a[ys.min():, :, 2] > 200), a[ys.min():, :, 2].shape)[1]
    x0, y0 = int(top) - 200, int(ys.min()) - 25                                       # the head, 400 x 170 points of picture 1
    rows.append([("6  the head, cut out of picture 1, enlarged 3 times", cut(game, (x0, y0, x0 + 400, y0 + 170), 1200)), ("7  skin beside the Unburied, same light", cut(I(u + "beside"), (0, 150, 1200, 660), 1180))])
h = 130 + sum(max(p.height for _, p in r) + 50 for r in rows)
s = Image.new("RGB", (W, h), (24, 24, 26))
d = ImageDraw.Draw(s)
d.text((20, 14), "Death's boss, step 2, corrected: the full form in fine shape, " + ("plain grey" if kind == "grey" else "with skin, cloth and light"), font=big, fill="white")
d.text((20, 72), sys.argv[2] if len(sys.argv) > 2 else "", font=font, fill=(200, 200, 200))
y = 120
for r in rows:
    x = 0
    for t, p in r:
        d.text((x + 16, y + 6), t, font=font, fill="white")
        s.paste(p, (x, y + 46))
        x += p.width + 20
    y += max(p.height for _, p in r) + 50
s.save(O + f"sheet_step_2_{kind}.jpg", quality=88)
print(s.size, "outline", xs.min(), ys.min(), xs.max(), ys.max())
