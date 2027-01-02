"""What the Nexus's baked pictures need after the bake, without baking them again (that takes most of an hour): `<folder of the light body>`.

It needs no Blender. The pictures as the bake wrote them are kept beside them as `<name>_baked.png` the first time, and every run starts from those.

1. THE SKIN IS AS DULL AS THE FINE ONE LOOKS. The fine skin's own roughness is low, 0.16 to 0.47, and it looks dull because its grain, finer than
   a centimetre, breaks every highlight. A picture of 2048 for a body of 7 m holds about one dot a centimetre, so the grain is gone and what is left
   shines like wet plastic (seen beside the fine one, 2027-01-01). The roughness of skin, plates and lids is raised by what the lost grain did.
2. THE EYES GLOW AND HAVE A SURFACE. The bake met the clear front of each eye and not the iris under it: no light in the third picture, and a normal
   that points along the surface on more than a third of the eyes' dots, which draws them black. Where an eye's colour is violet it glows as much
   as it is violet, and a normal that points along the surface is laid flat.
   AN IRIS IS READ FROM 12 M, 2027-01-01: in the first engine runs of the Void's other creatures the iris was darker than the floor at play
   distance. Its colour is therefore raised until three quarters of it are 150 of 255 bright, and it glows by how violet it is, `IRIS_GLOWS` of
   255 where it is violet through and through. Its first run in the game, 2027-01-02, had it glow at least 150 of 255 everywhere: the material
   draws that six times as strong, and every eye was a white spot without rays. The pupil and the white are left.
3. NOTHING EMPTY IS LEFT BETWEEN THE ISLANDS. From 12 m the graphics card reads the pictures reduced to 512 and 256 dots, where a dot at an
   island's border is mixed with whatever lies beside the island (the coordinator, 2027-01-01). Blender's bake wrote a margin round every island
   by itself, and left black only what is farther off: 9 % of the skin's pictures and 5 % of the mouth's. Every dot that is not on an island
   takes the nearest dot that is, in all three pictures and after the two changes above, so that the margin is as dull as the skin beside it.
"""
import pathlib
import shutil
import sys

import numpy as np
from PIL import Image, ImageDraw

#: The parts whose roughness is raised: all the skin, inside the mouth too, and what was eaten (the face and the hand are skin). Teeth and claws keep theirs.
DULL = ("body", "maw", "arm_", "floor_", "front_", "back_", "plates", "lids", "eaten")
#: The new roughness is this much and this share of the old on top: 0.16 becomes 0.62 and 0.47 becomes 0.81.
DULL_FROM, DULL_SHARE = 0.52, 0.62
#: How much an eye glows for how violet its colour is (its blue over the larger of red and green, 0 to 1).
GLOW_FOR_VIOLET = 3.2
#: An eye's dot is iris from this much violet, and the light an iris has at least, of 255, in the brightest of its colour's three numbers on
#: three quarters of its dots.
IRIS_FROM, IRIS_AT_LEAST = 0.1, 150
#: How much an iris would glow, of 255, where it is violet through and through. The baked one is at most half as violet, and glows 15 to 78: as
#: much as its throat, which the game draws in a violet of 134, 76, 183 in the middle and nearly white where it is brightest.
IRIS_GLOWS = 150
#: A normal whose third number lies under this points along the surface.
ALONG = 0.3


def where(q, names, sheet, size):
    """The dots of the picture `sheet` that faces of the parts `names` lie on."""
    sheets = [str(s) for s in q["sheets"]]
    mask, first = Image.new("L", (size, size), 0), 0
    draw = ImageDraw.Draw(mask)
    for name, _, faces in q["parts"]:
        faces = int(faces)
        if str(name).startswith(names) and sheets[int(q["sheet_of"][first])] == sheet:
            for corners in q["uv"][first:first + faces]:
                draw.polygon([(float(u) * size, (1.0 - float(v)) * size) for u, v in corners], fill=255, outline=255)
        first += faces
    return np.asarray(mask) > 0


def nearest(written):
    """For every dot the place of the nearest written one, found by growing the written area a dot at a time: first to the four sides, then across."""
    high, wide = written.shape
    row, column = np.indices((high, wide))
    done = written.copy()
    while not done.all():
        for down, right in ((0, 1), (0, -1), (1, 0), (-1, 0), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            from_done = np.roll(done, (down, right), (0, 1))
            if down:
                from_done[0 if down > 0 else -1] = False
            if right:
                from_done[:, 0 if right > 0 else -1] = False
            new = from_done & ~done
            if new.any():
                row[new] = np.roll(row, (down, right), (0, 1))[new]
                column[new] = np.roll(column, (down, right), (0, 1))[new]
                done |= new
    return row, column


def main(folder):
    folder = pathlib.Path(folder)
    q = np.load(folder / "nexus.npz")
    for sheet in (str(s) for s in q["sheets"]):
        files = {kind: folder / f"nexus_{sheet}_{kind}.png" for kind in ("colour", "normal", "rough_shade_glow")}
        for file in files.values():
            kept = file.with_name(file.stem + "_baked.png")
            if not kept.is_file():
                shutil.copyfile(file, kept)
        baked = {kind: Image.open(file.with_name(file.stem + "_baked.png")) for kind, file in files.items()}
        colour = np.asarray(baked["colour"].convert("RGB"), float) / 255.0
        third, normal = np.array(baked["rough_shade_glow"].convert("RGBA")), np.array(baked["normal"].convert("RGBA"))
        size = third.shape[0]
        dull, eyes = where(q, DULL, sheet, size), where(q, ("eyes",), sheet, size)
        third[dull, 0] = np.round(255.0 * np.clip(DULL_FROM + DULL_SHARE * third[dull, 0] / 255.0, 0.0, 1.0))
        violet = np.clip((colour[..., 2] - colour[..., :2].max(-1)) * GLOW_FOR_VIOLET, 0.0, 1.0)
        third[eyes, 2] = np.maximum(third[eyes, 2], np.round(255.0 * violet[eyes]))
        iris = eyes & (violet > IRIS_FROM)
        shown = np.array(baked["colour"].convert("RGBA"))
        if iris.any():
            third[iris, 2] = np.round(IRIS_GLOWS * violet[iris])
            brightest = 255.0 * colour[iris].max(-1)
            times = max(1.0, IRIS_AT_LEAST / max(1.0, float(np.percentile(brightest, 25))))
            shown[iris, :3] = np.round(np.clip(255.0 * colour[iris] * times, 0.0, 255.0))
            print(f"{sheet}: {int(iris.sum())} dots of iris glow {int(third[iris, 2].min())} to {int(third[iris, 2].max())} of 255, and their colour is "
                  f"{times:.2f} times as bright: its brightest number was {int(np.median(brightest))} in the middle and is {int(np.median(shown[iris, :3].max(-1)))}")
        along = eyes & (normal[..., 2] < ALONG * 255)
        normal[along] = (128, 128, 255, 255)
        # A DOT THE BAKE WROTE has a roughness, and one it did not is black in the third picture. (Its normal is no sign: the maker lays
        # every empty normal flat.)
        written = np.asarray(baked["rough_shade_glow"].convert("RGB")).any(-1)
        # ONLY A DOT OF AN ISLAND COUNTS: the margin the bake wrote by itself was not dulled above, and would shine along every seam from far.
        good = written & where(q, ("",), sheet, size)
        assert good.any(), f"the bake wrote nothing into {files['rough_shade_glow'].name}"
        row, column = nearest(good)
        for kind, dots in (("colour", shown), ("normal", normal), ("rough_shade_glow", third)):
            Image.fromarray(dots[row, column], "RGBA").convert(baked[kind].mode).save(files[kind])
        print(f"{sheet}: {int(dull.sum())} dots duller, {int((eyes & (violet > 0.1)).sum())} dots of the eyes glow, {int(along.sum())} normals laid flat, "
              f"{int((~good).sum())} dots beside the islands filled from the {int(good.sum())} on them, {int((~written).sum())} of them empty before")


if __name__ == "__main__":
    main(sys.argv[1])
