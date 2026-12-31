"""The five whips: a stiff handle and a lash of 3.5 m, which the game moves as a rope.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/weapon_whips.py --
    B make <folder> [row names]

Each is baked like every other weapon (`weapon_kit.Weapon`) while its lash stands straight up, and is then written twice: `<row name>.fbx` with the lash
coiled, which the inventory's picture shows and what is thrown, planted or buried is drawn with, and `<row name>_rope.fbx` on the row of bones of
`whip_model.py`, which the hand draws. Both take the same three pictures. THE BONES, THE LENGTHS AND THE TWO MATERIAL PLACES ARE `whip_model.py`'s,
because `CataclysmWhipRope.cpp` counts on them.
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import weapon_kit as wk  # noqa: E402
from weapon_kit import bar, cloud, grip, ring, smooth, turned  # noqa: E402
from weapon_recipes import collar, filigree, fluted, grip_cord, rings_cut  # noqa: E402
from weapon_recipes_hafted import spike  # noqa: E402
from whip_model import BONES, HIGH, LENGTH, PIECE_CM, PIECES, TAIL, half_thick  # noqa: E402

END = HIGH + LENGTH


def lash(name, look, low, high, thick, detail, sides=12, every=5.6, **more):
    """A piece of the lash between two heights; `thick` is half its thickness at a height, or None for the thickness every lash has."""
    q = np.linspace(0, 1, 40)
    wide = list(zip(q, (thick or (lambda z: half_thick(z - HIGH)))(low + q * (high - low)), strict=True))
    return bar(name, look, [(0, 0, low), (0, 0, high)], wide, wide, sides=sides, every=every, curve=False, detail=detail, **({"ends": (0.6, 0.6)} | more))


def braided(strands=4, stitch=5.2, deep=0.28):
    """Flat strands, two families, each over two of the other and then under two: long slanting stitches (`whip_model.braid`)."""
    def detail(s, a, xyz):
        v = np.arctan2(xyz[..., 1], xyz[..., 0]) / (2 * np.pi) + 0.5
        p, q = strands * v + s / stitch, strands * v - s / stitch
        top = (np.floor(p) + np.floor(q)) % 4 < 2
        across, along = np.where(top, p % 1, q % 1), np.where(top, (np.floor(p) + q) % 4, (np.floor(q) + p) % 4 - 2) / 2
        edge, end = np.abs(2 * across - 1), np.abs(2 * along - 1)
        high = 0.62 * np.sqrt(np.clip(1 - edge**2, 0, 1)) + 0.38 * (1 - end**3)
        which = np.where(top, np.floor(p), 31 + np.floor(q)).astype(int) % 61
        luck = np.random.default_rng(5).uniform(-1, 1, 61)[which]
        return {"h": deep * (high - 0.8), "deep": np.clip(0.9 * smooth(0.80, 1.0, edge) + 0.5 * smooth(0.86, 1.0, end), 0, 1), "tint": 0.5 * luck + 0.35 * cloud(s, 8, 14.0) + 0.5 * smooth(0.75, 1.0, high)}
    return detail


def handle(look="leather", wound="leather", iron="iron", pitch=1.6, detail=None):
    """A knob, a wound grip and the ring that holds the lash, which ends at `HIGH`."""
    return [grip("grip", look, -8.0, 14.6, 1.72, 1.66, wound=wound, pitch=pitch, seed=501, every=1.8),
            turned("knob", iron, [(1.5, 3.4), (1.9, 2.8), (1.7, 2.2), (2.35, 1.0), (2.45, 0.0), (2.0, -1.2), (1.1, -1.9), (0.001, -2.1)], at=(0, 0, -9.0), sides=14, soft=True, detail=detail),
            turned("ring", iron, [(1.8, -2.8), (2.3, -2.5), (2.35, -1.9), (2.05, -1.5), (2.2, -0.4), (2.9, 0.2), (3.0, 0.9), (2.6, 1.4), (1.9, 1.5)], at=(0, 0, HIGH - 0.5), sides=16, detail=rings_cut((0.9, 4.0)))]


def tail(look="leather", low=None, thick=1.15):
    """One thin strand after a knot, frayed at its end."""
    at = END - TAIL if low is None else low
    return [turned("knot", look, [(1.2, -2.6), (2.05, -1.7), (2.35, 0.0), (1.95, 1.7), (1.1, 2.8)], at=(0, 0, at), sides=10, soft=True, detail=grip_cord(0.7)),
            lash("tail", look, at + 0.5, END, lambda z: np.interp(z, (at, END - 8, END), (thick, 0.85 * thick, 0.35 * thick)), grip_cord(0.75), sides=6, every=5.0)]


def whip():
    return [*handle(), lash("lash", "leather", HIGH, END - TAIL, None, braided()), *tail()]


def scourge():
    """Three thongs after a short braid, and in every knot of them a splinter of bone."""
    split = HIGH + 6 * PIECE_CM
    out = [*handle("linen", "cord", "iron", pitch=0.5), lash("lash", "strap", HIGH, split, None, braided(3, 5.6)),
           turned("binding", "linen", [(2.6, -4.4), (3.5, -3.6), (3.7, 0), (3.5, 3.6), (2.9, 4.4)], at=(0, 0, split), sides=14, soft=True, detail=grip_cord(0.8))]
    for k in range(3):
        turn = 2 * np.pi * k / 3 + 0.5
        ends = END - (0, 26.0, 12.0)[k]
        z = np.linspace(split, ends, 26)
        around = turn + 0.021 * (z - split)
        far = np.interp(z, (split, split + 12, ends), (1.0, 2.0, 2.3))
        line = np.stack((far * np.cos(around), far * np.sin(around), z), 1)
        thick = [(0, 1.5), (0.6, 1.25), (1, 0.7)]
        out.append(bar(f"thong {k}", "strap", line, thick, thick, sides=10, every=4.0, ends=(0.3, 0.3), curve=False, detail=braided(2, 3.4, 0.1)))
        for n, at in enumerate(np.arange(split + 14 + 9 * k, ends - 3, 27.0)):
            here = np.array([np.interp(at, z, line[:, j]) for j in range(3)])
            way = here * (1, 1, 0) / np.linalg.norm(here[:2])
            out.append(turned(f"knot {k} {n}*", "strap", [(1.2, -1.7), (1.95, -0.9), (2.05, 0), (1.95, 0.9), (1.2, 1.7)], at=tuple(here), sides=8, sharp=80, detail=grip_cord(0.6)))
            out.append(spike(f"splinter {k} {n}*", "bone", [here + way * 0.6 - (0, 0, 0.4), here + way * 3.0 + (0, 0, 0.6), here + way * 5.4 + (0, 0, 3.4)], 0.95, flat=0.6, sides=6, every=2.0, curve=False))
    return out


def barbed_lash():
    """A band of iron winds round the braid and carries hooks that look back to the hand; its last metre is dark with old blood."""
    def bloody(s, a, xyz):
        out = braided(4, 5.2)(s, a, xyz)
        return out | {"blood": 0.9 * smooth(150, 265, s + 26 * cloud(s + 3 * a, 77, 9.0))}
    out = [*handle("red leather", iron="iron"), lash("lash", "strap", HIGH, END - TAIL, None, bloody), *tail("strap", thick=1.0)]
    n = 0
    for z in np.arange(HIGH + 20, END - TAIL - 4, 13.0):
        r = float(half_thick(z - HIGH))
        out.append(turned(f"hoop {n}*", "iron", [(r * 0.96, -1.0), (r + 0.42, -0.8), (r + 0.5, 0), (r + 0.42, 0.8), (r * 0.96, 1.0)], at=(0, 0, z), sides=8))
        for k in range(3):
            turn = 2 * np.pi * k / 3 + 1.1 * n
            way = np.array((math.cos(turn), math.sin(turn), 0.0))
            at = np.array((0, 0, z))
            out.append(spike(f"barb {n} {k}*", "blade", [at + way * (r - 0.1), at + way * (r + 2.4) + (0, 0, -0.5), at + way * (r + 3.7) + (0, 0, -3.4)], 0.85, flat=0.7, sides=6, every=2.8))
        n += 1
    return out


def chain_whip():
    """Links of black iron that stand across each other, and at their end a weight with four edges."""
    link = 8.6
    out = [*handle("leather", iron="black"), turned("eye", "black", [(1.9, 0), (1.7, 1.0), (1.0, 1.8), (0.001, 2.0)], at=(0, 0, HIGH + 0.6), sides=12)]
    long = END - HIGH - 23.0
    count = round(long / (link - 2.4))
    step = long / count
    for k in range(count):
        z = HIGH + 2.4 + (k + 0.5) * step
        out.append(ring(f"link {k}*", "iron", (0, 0, z), (2.5, 0.5 * step + 1.35), 0.82, axis="y" if k % 2 else "x", sides=6, count=8, detail=lambda s, a, xyz: {"h": 0.05 * cloud(s + 2 * a, 9, 1.4)}))
    at = END - 21.0
    out += [turned("weight neck", "iron", [(0.9, -1.6), (1.7, -1.2), (1.8, 0), (1.5, 1.4)], at=(0, 0, at), sides=10),
            bar("weight", "blade", [(0, 0, at + 1.0), (0, 0, at + 9.0), (0, 0, END)], [(0, 1.5), (0.22, 2.7), (0.4, 2.5), (1, 0.05)], [(0, 1.5), (0.22, 2.7), (0.4, 2.5), (1, 0.05)], power=1.15, sides=8, every=2.4, ends=(0.2, 0), curve=False)]
    return out


def quicklash():
    """Fine oxblood leather held by ferrules of gold, slender all along, and a tip of gold."""
    slim = lambda z: 0.72 * half_thick(z - HIGH)  # noqa: E731
    out = [*handle("red leather", "cord", "gold", pitch=0.5, detail=fluted(8, 0.2)), collar(-6.4, 2.0, 1.95, 0.8, look="gold"), collar(3.2, 1.98, 1.92, 0.7, look="gold"),
           bar("sleeve", "black", [(0, 0, 4.4), (0, 0, 14.0)], 1.98, 1.94, sides=14, every=3.0, ends=(0.3, 0.3), curve=False, detail=filigree(9.6, 5.4, 507)),
           lash("lash", "red leather", HIGH, END - TAIL - 14, slim, braided(4, 3.8, 0.2)), *tail("red leather", END - TAIL - 14, thick=0.95)]
    for n, z in enumerate((HIGH + 9, HIGH + 12.4, HIGH + 62, HIGH + 125, HIGH + 188, HIGH + 251)):
        r = float(slim(z))
        out.append(turned(f"ferrule {n}", "gold", [(r * 0.95, -1.5), (r + 0.4, -1.3), (r + 0.34, -0.4), (r + 0.6, 0), (r + 0.34, 0.4), (r + 0.4, 1.3), (r * 0.95, 1.5)], at=(0, 0, z), sides=12, detail=rings_cut((0.9, 2.9))))
    return [*out, turned("tip", "gold", [(0.5, -3.0), (0.95, -2.4), (1.1, -0.6), (0.7, 1.4), (0.001, 2.6)], at=(0, 0, END - 2.6), sides=10)]


RECIPES = {"Weapon_Whip": (whip, 1024), "Weapon_Whip_Scourge": (scourge, 1024), "Weapon_Whip_Barbed_Lash": (barbed_lash, 1024), "Weapon_Whip_Chain_Whip": (chain_whip, 1024),
           "Weapon_Whip_Quicklash": (quicklash, 1024)}

#: What bends with the lash; every other part is stiff and hangs on the bone at its own middle.
BENDS = ("lash", "tail", "thong")


# on the bones --------------------------------------------------------------------------------------------------------


def shares(z, stiff):
    """For each corner the two bones that hold it and how much the second does. The handle is one stiff thing, and a hook, a link or a knot is another."""
    z = np.full(len(z), z.mean()) if stiff else z
    x = np.clip((z - HIGH) / PIECE_CM - 0.5, 0, PIECES - 1)
    k = np.minimum(np.floor(x).astype(int), PIECES - 2)
    first, second, share = k + 1, k + 2, x - k
    in_hand = z <= HIGH + 1.0 if stiff else z < HIGH
    return np.where(in_hand, 0, first), np.where(in_hand, 0, second), np.where(in_hand, 0.0, share)


def coiled():
    """Where the ends of the lash's pieces lie when it is rolled up: from the handle's top in four rounds beside it, each a little narrower."""
    t = np.linspace(0, 1, 4000)
    far = 19.0 - 5.0 * t
    turn = 8.2 * np.pi * t
    line = np.stack((19.0 - far * np.cos(turn), 5.2 * np.sin(turn / 2 + 0.3) * np.minimum(1, 6 * t), HIGH + far * np.sin(turn)), 1)
    run = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))))
    return np.stack([np.interp(np.arange(PIECES + 1) * PIECE_CM, run, line[:, j]) for j in range(3)], 1)


def bent(at, hold, points):
    """The corners with the lash along `points`: what the game does with the bones."""
    turns, places, rest = [np.eye(3)], [np.zeros(3)], [np.zeros(3)]
    turn, way = np.eye(3), np.array((0.0, 0.0, 1.0))
    for k in range(PIECES):
        to = points[k + 1] - points[k]
        to /= np.linalg.norm(to)
        axis, c = np.cross(way, to), way @ to
        x = np.array(((0, -axis[2], axis[1]), (axis[2], 0, -axis[0]), (-axis[1], axis[0], 0)))
        turn, way = (np.eye(3) + x + x @ x / (1 + c)) @ turn, to
        turns.append(turn)
        places.append(points[k])
        rest.append(np.array((0, 0, HIGH + k * PIECE_CM)))
    turns, places, rest = np.array(turns), np.array(places), np.array(rest)
    first, second, share = hold
    one, two = (np.einsum("nij,nj->ni", turns[b], at - rest[b]) + places[b] for b in (first, second))
    return one * (1 - share[:, None]) + two * share[:, None]


class Whip(wk.Weapon):
    def held(self):
        """The bones that hold each corner of the light model, in its own order, and whether it is of the lash."""
        out, soft = [], []
        for part in self.parts:
            z = part.light[..., 2].ravel()
            out.append(shares(z, not part.name.startswith(BENDS)))
            soft.append(z > HIGH + 1.0 if part.name.startswith(BENDS) else np.full(len(z), z.mean() > HIGH + 1.0))
        return [np.concatenate(k) for k in zip(*out, strict=True)], np.concatenate(soft)

    def built(self, corners, look):
        """The light model with its corners there, and two material places: the handle's and the lash's."""
        at, faces, uv, _ = self.light_arrays()
        used, faces2 = np.unique(faces, return_inverse=True)
        thing = wk.raw_mesh(self.name, corners[used], faces2.reshape(-1, 3), uv)
        thing.data.set_sharp_from_angle(angle=math.radians(48))
        hold, soft = self.held()
        for word in look:
            thing.data.materials.append(wk.bpy.data.materials.new(word))
        if len(look) > 1:
            thing.data.polygons.foreach_set("material_index", soft[faces[:, 0]].astype(np.int32))
        return thing, [one[used] for one in hold]

    def made(self, folder):
        import voidling_export

        bpy = wk.bpy
        super().made(folder)
        at = self.light_arrays()[0]
        for one in list(bpy.data.objects):
            bpy.data.objects.remove(one)
        self.built(bent(at, self.held()[0], coiled()), ["Weapon"])[0].select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{self.name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="FACE",
                                 use_tspace=False, apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE")
        for one in list(bpy.data.objects):
            bpy.data.objects.remove(one)
        thing, (first, second, share) = self.built(at, ["handle", "lash"])
        # THIS NAME ONLY: Unreal leaves out a node called Armature, and makes one more bone out of any other.
        bones = bpy.data.objects.new("Armature", bpy.data.armatures.new("Armature"))
        bpy.context.scene.collection.objects.link(bones)
        bpy.context.view_layer.objects.active = bones
        bpy.ops.object.mode_set(mode="EDIT")
        before = None
        for k, name in enumerate(BONES):
            bone = bones.data.edit_bones.new(name)
            z = 0.0 if k == 0 else HIGH + (k - 1) * PIECE_CM
            bone.head, bone.tail, bone.roll, bone.parent = (0, 0, z), (0, 5, z), 0, before
            before = bone
        bpy.ops.object.mode_set(mode="OBJECT")
        for k, name in enumerate(BONES):
            group = thing.vertex_groups.new(name=name)
            for which, much in ((first == k, 1 - share), ((second == k) & (second != first), share)):
                for corner in np.flatnonzero(which & (much > 1e-3)):
                    group.add([int(corner)], float(much[corner]), "ADD")
        voidling_export.hang(thing, bones)
        voidling_export.write_fbx(folder / f"{self.name}_rope.fbx")
        print(f"WEAPON {self.name}: its rope is written, {len(thing.data.vertices)} corners", flush=True)


def main():
    what, folder, *names = sys.argv[sys.argv.index("--") + 1 :]
    # A LASH IS TEN TIMES AS LONG AS ITS PICTURE IS WIDE, so its fine surface has fewer points a centimetre.
    wk.FINE = 0.10
    wk.ROWS, wk.ROUND = 0.62, 1.0
    for name in names or RECIPES:
        recipe, size = RECIPES[name]
        weapon = Whip(name, recipe(), size)
        if what == "make":
            weapon.made(pathlib.Path(folder).resolve())
        else:
            low, high = weapon.reach()
            print(f"WEAPON {name}: {weapon.triangles()} triangles, {len(weapon.parts)} parts, from {low:.1f} to {high:.1f}", flush=True)


if __name__ == "__main__":
    main()
