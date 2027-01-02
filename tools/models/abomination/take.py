"""The man and the woman of the free base meshes (CC0) at one subdivision, in the same order of corners, with uv.   -- writes base.npz"""
import sys; sys.dont_write_bytecode = True
import bpy, glob, numpy as np
path = glob.glob("C:/anatomy/human_base_meshes/**/human_base_meshes_bundle.blend", recursive=True)[0]
bpy.ops.wm.open_mainfile(filepath=path, use_scripts=False, load_ui=False); out = {}
for who in ("male", "female"):
    o = bpy.data.objects[f"GEO-body_{who}_realistic"]
    sc = bpy.data.scenes.new(who); bpy.context.window.scene = sc; sc.collection.objects.link(o); o.hide_set(False); o.hide_viewport = False
    for level in (0, 1, 3):
        for q in o.modifiers:
            if q.type == "MULTIRES": q.levels = level
        bpy.context.view_layer.update(); e = o.evaluated_get(bpy.context.evaluated_depsgraph_get()); k = e.to_mesh(); v = np.empty(len(k.vertices) * 3); k.vertices.foreach_get("co", v); out[f"{who}_{level}"] = v.reshape(-1, 3) * 100 * np.array(o.scale); print("OM1", who, level, len(k.vertices), len(k.polygons), {len(p.vertices) for p in k.polygons}, v.reshape(-1, 3).min(0), v.reshape(-1, 3).max(0), [u.name for u in k.uv_layers])
        if level < 3:
            q = np.empty(len(k.loops), int); k.loops.foreach_get("vertex_index", q); out[f"{who}_faces_{level}"] = q.reshape(-1, 4)
            if k.uv_layers: u = np.empty(len(k.loops) * 2); k.uv_layers[0].uv.foreach_get("vector", u); out[f"{who}_uv_{level}"] = u.reshape(-1, 4, 2)
        e.to_mesh_clear()
    for s in "LR":
        eye = bpy.data.objects[f"GEO-body_{who}_realistic.eye.{s}"]; out[f"{who}_eye_{s}"] = np.array(eye.matrix_local.translation if eye.parent else eye.location) * 100
np.savez_compressed("C:/od1_shots/boss/base.npz", **out)
