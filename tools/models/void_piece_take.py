"""Takes one set of pictures from panels of fine forms: the way of `void_piece_atlas.py`, for any set.

A set is a table of panels (`void_piece_atlas.Panel`) and a maker for each, which gives a list of `Fine`: what lies there, in the panel's own
centimetres, seen straight from above. Pictures: `<set>_colour.png`, `<set>_normal.png` (green up), `<set>_orm.png` (red: how open to light,
green: roughness, blue: how much it glows; 0 where nothing does).
"""

from __future__ import annotations

import pathlib
import sys
from dataclasses import dataclass, field

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_piece_atlas as atlas  # noqa: E402
from void_piece_atlas import FINE, POINTS, RIM  # noqa: E402


@dataclass
class Fine:
    """One thing on a panel. `where` is the place its formulas read, `low` the light body's normal (x, y, z) at its corners where the thing is round."""

    look: str
    corners: np.ndarray
    faces: np.ndarray
    where: np.ndarray
    layers: dict = field(default_factory=dict)
    low: tuple | None = None  # corners, faces, normals of the light body that will wear it


def of_blocks(made, number):
    """What the makers of the houses' set give, as `Fine`."""
    return [Fine(look, c, f, atlas.round_the(w, 1000.0 * number), {"tone": t, "void": np.zeros(len(c))} | ({"grain": g} if g is not None else {})) for look, c, f, t, w, g in made]


def take(folder, name, panels, makers, looks_of, fade=(), only=(), ao=14.0, blue="glow"):
    """`fade`: panels drawn `FADE` cm longer than they are, whose end runs over into their beginning, so that they come again without a seam.

    `blue`: what the third picture's blue holds, "glow" or "metal"."""
    import blender_kit as kit
    import village_bake as bake
    import void_town as town

    bpy = kit.bpy
    kit.fresh_scene()
    scene = bpy.context.scene

    def place(self, scale=(1, 1, 1)):
        where, node = self.tree.nodes.new("ShaderNodeAttribute"), self.tree.nodes.new("ShaderNodeMapping")
        where.attribute_name = "where"
        self.put(node.inputs["Vector"], where.outputs["Vector"])
        self.put(node.inputs["Scale"], scale)
        return node.outputs[0]

    before, kit.Nodes.place = kit.Nodes.place, place
    try:
        made = looks_of()
    finally:
        kit.Nodes.place = before

    def shown(material, what):
        tree = material.node_tree
        skin = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
        end = next(n for n in tree.nodes if n.type == "OUTPUT_MATERIAL")
        light = tree.nodes.get("shown") or tree.nodes.new("ShaderNodeEmission")
        light.name = "shown"
        for link in list(light.inputs[0].links):
            tree.links.remove(link)
        source = None
        if what in ("normal", "low"):
            bend = tree.nodes.new("ShaderNodeVectorMath")
            bend.operation = "MULTIPLY_ADD"
            bend.inputs[1].default_value = bend.inputs[2].default_value = (0.5, 0.5, 0.5)
            given = skin.inputs["Normal"].links
            if given:
                tree.links.new(given[0].from_socket, bend.inputs[0])
            else:
                tree.links.new(tree.nodes.new("ShaderNodeNewGeometry").outputs["Normal"], bend.inputs[0])
            source = bend.outputs[0]
        elif what == "open":
            node = tree.nodes.new("ShaderNodeAmbientOcclusion")
            node.samples = 16
            node.inputs["Distance"].default_value = ao
            source = node.outputs["AO"]
        else:
            socket = skin.inputs[{"colour": "Base Color", "rough": "Roughness", "glow": "Emission Strength", "metal": "Metallic"}[what]]
            source = socket.links[0].from_socket if socket.links else None
            if source is None:
                v = socket.default_value
                light.inputs[0].default_value = tuple(v) if what == "colour" else (v, v, v, 1)
        if source is not None:
            tree.links.new(source, light.inputs[0])
        tree.links.new(light.outputs[0], end.inputs["Surface"])

    plain = bpy.data.materials.new("plain low")
    plain.use_nodes = True
    kinds = ("colour", "normal", "rough", "open", blue)
    keep = folder / f"{name}_kept.npz"
    full = {what: np.zeros((POINTS, POINTS, 3), np.float32) for what in kinds}
    full["normal"][:] = (0.5, 0.5, 1)
    full["rough"][:], full["open"][:] = 0.85, 1
    if only and keep.exists():
        got = np.load(keep)
        full = {what: got[what].astype(np.float32) for what in kinds}
    kit.use_graphics_card(48)
    scene.cycles.use_denoising = False
    scene.cycles.filter_width = 1.1
    scene.view_settings.view_transform = "Raw"
    scene.render.image_settings.file_format, scene.render.image_settings.color_depth = "OPEN_EXR", "32"

    def render(wide, high):
        scene.render.filepath = str(folder / "panel.exr")
        bpy.ops.render.render(write_still=True)
        image = bpy.data.images.load(scene.render.filepath)
        got = np.empty(wide * high * 4, np.float32)
        image.pixels.foreach_get(got)
        bpy.data.images.remove(image)
        pathlib.Path(scene.render.filepath).unlink()
        return got.reshape(high, wide, 4)[..., :3]

    for number, (key, make) in enumerate(makers.items()):
        if only and key not in only:
            continue
        panel, things, lows, count = panels[key], [], [], 0
        more = FADE if key in fade else 0.0
        for k, fine in enumerate(make(number)):
            thing = town.fast_mesh(f"{key}_{k}", fine.corners, fine.faces, made[fine.look], 48, **{a: v for a, v in fine.layers.items() if a != "grain"})
            thing.data.attributes.new("where", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", fine.where.astype(np.float32).ravel())
            if "grain" in fine.layers:
                thing.data.attributes.new("grain", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", fine.layers["grain"].astype(np.float32).ravel())
            things.append(thing)
            count += 2 * len(fine.faces)
            if fine.low:
                lows.append(town.fast_mesh(f"{key}_{k}_low", fine.low[0], fine.low[1], plain, 0))
        print(f"PANEL {key}: {count:,} triangles, {panel.wide:.0f} x {panel.high:.0f} cm", flush=True)
        across = panel.wide + 2 * RIM + more
        eye = bpy.data.cameras.new("eye")
        eye.type, eye.sensor_fit, eye.ortho_scale = "ORTHO", "HORIZONTAL" if across >= panel.high + 2 * RIM else "VERTICAL", max(across, panel.high + 2 * RIM)
        eye.clip_start, eye.clip_end = 1, 1000
        over = bpy.data.objects.new("eye", eye)
        over.location = ((panel.wide + more) / 2, panel.high / 2, 300)
        scene.collection.objects.link(over)
        scene.camera = over
        wide, high = round(across * FINE), round((panel.high + 2 * RIM) * FINE)
        scene.render.resolution_x, scene.render.resolution_y, scene.render.resolution_percentage = wide, high, 100
        x, y = round((panel.left - RIM) * FINE), round((panel.low - RIM) * FINE)
        got = {}
        for thing in lows:
            thing.hide_render = True
        for what in kinds:
            for look in {t.data.materials[0].name for t in things}:
                shown(bpy.data.materials[look], what)
            got[what] = render(wide, high)
        if lows:
            shown(plain, "low")
            for thing in things:
                thing.hide_render = True
            for thing in lows:
                thing.hide_render = False
            # WHAT THE LIGHT BODY ITSELF shows of the form is taken out: the picture holds the rest, in the light body's own directions.
            there = got["normal"].sum(-1) > 0.2
            n, low = got["normal"] * 2 - 1, render(wide, high) * 2 - 1
            there &= np.linalg.norm(low, axis=-1) > 0.5
            low = low / np.maximum(np.linalg.norm(low, axis=-1, keepdims=True), 1e-6)
            side = np.array((1.0, 0, 0)) - low * low[..., :1]
            side /= np.maximum(np.linalg.norm(side, axis=-1, keepdims=True), 1e-6)
            own = np.stack([(n * v).sum(-1) for v in (side, np.cross(low, side), low)], -1)
            own[..., 2] = np.maximum(own[..., 2], 0.25)
            own[~there] = (0, 0, 1)
            got["normal"] = own * 0.5 + 0.5
        for what in kinds:
            image = got[what]
            if more:
                w = round((panel.wide + 2 * RIM) * FINE)
                rim, f, one = round(RIM * FINE), round(FADE * FINE), round(panel.wide * FINE)
                part = image[:, :w].copy()
                share = np.linspace(0, 1, f)[None, :, None]
                share = share * share * (3 - 2 * share)
                part[:, rim : rim + f] = share * image[:, rim : rim + f] + (1 - share) * image[:, rim + one : rim + one + f]
                part[:, :rim] = image[:, one : one + rim]
                image = part
            full[what][y : y + high, x : x + image.shape[1]] = image
        for thing in things + lows:
            bpy.data.objects.remove(thing)
    np.savez(keep, **{what: v.astype(np.float16) for what, v in full.items()})
    way = full["normal"] * 2 - 1
    normal = way / np.maximum(np.linalg.norm(way, axis=-1, keepdims=True), 1e-6) / 2 + 0.5
    bake.write(folder / f"{name}_colour.png", full["colour"], colour=True)
    bake.write(folder / f"{name}_normal.png", normal)
    bake.write(folder / f"{name}_orm.png", np.stack((full["open"][..., 0], full["rough"][..., 0], np.clip(full[blue][..., 0], 0, 1)), -1))
    for key, p in panels.items():
        part = tuple(slice(round(a * FINE), round((a + b) * FINE)) for a, b in ((p.low, p.high), (p.left, p.wide)))
        print(f"TAKEN {key}: colour {full['colour'][part].mean((0, 1)).round(3)}, open {full['open'][part].mean():.2f}, rough {full['rough'][part].mean():.2f}, {blue} {full[blue][part].max():.2f}")


FADE = 60.0
