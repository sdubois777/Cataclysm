"""python sheet4.py <picture prefix> <out.jpg>   the four colour pictures on one sheet; and check.png with belly and game picture enlarged"""
import sys
from PIL import Image, ImageDraw, ImageFont
u, out = sys.argv[1:]
f, z, h, g = (Image.open(f"{u}{n}.png").convert("RGB") for n in ("front", "zoom", "head", "game"))
font = ImageFont.truetype("arial.ttf", 26)
s = Image.new("RGB", (2110, 2010), (18, 18, 18))
d = ImageDraw.Draw(s)
for t, p, x, y in (("1  The fight's camera, real size on a 2560 wide screen", g.crop((755, 120, 1805, 1080)), 0, 0), ("2  The fight's camera, enlarged", z.crop((0, 40, 1200, 1137)).resize((1050, 960), 3), 1060, 0), ("3  The front, turned 30 degrees towards the sun", f.crop((0, 110, 1200, 1207)).resize((1050, 960), 3), 0, 1004), ("4  The head alone, from the fight's camera", h.crop((80, 200, 1130, 1160)), 1060, 1004)):
    d.text((x + 12, y + 8), t, (235, 235, 235), font)
    s.paste(p, (x, y + 44))
s.save(out, quality=92)
o = Image.new("RGB", (2000, 1000))
o.paste(f.crop((420, 540, 800, 920)).resize((1000, 1000), 3), (0, 0))
o.paste(g.crop((1060, 280, 1500, 720)).resize((1000, 1000), 0), (1000, 0))
o.save("check.png")
