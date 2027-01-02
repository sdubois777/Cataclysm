"""The skull and the head of the free base meshes (CC0), as they are.   -- writes head/base.npz and says what is in them"""
import sys; sys.dont_write_bytecode = True
import bpy, glob, numpy as np
path = glob.glob("C:/anatomy/human_base_meshes/**/human_base_meshes_bundle.blend", recursive=True)[0]
bpy.ops.wm.open_mainfile(filepath=path, use_scripts=False, load_ui=False); out = {}
names = [o.name for o in bpy.data.objects if ("skull" in o.name.lower() or "head" in o.name.lower())]
print("OM1", names)
for n in names:
    o = bpy.data.objects[n]
    if o.type != "MESH" or "planar" in n or "primitive" in n or "stylized" in n or "styl" in n: continue
    sc = bpy.data.scenes.new(n); bpy.context.window.scene = sc; sc.collection.objects.link(o); o.hide_set(False); o.hide_viewport = False
    top = 0
    for q in o.modifiers:
        if q.type == "MULTIRES": top = q.total_levels; q.levels = min(top, 3)
    bpy.context.view_layer.update(); e = o.evaluated_get(bpy.context.evaluated_depsgraph_get()); k = e.to_mesh(); v = np.empty(len(k.vertices) * 3); k.vertices.foreach_get("co", v); v = v.reshape(-1, 3); m = np.array(o.matrix_world); v = (v @ m[:3, :3].T + m[:3, 3]) * 100
    f = np.empty(len(k.loops), int); k.loops.foreach_get("vertex_index", f); c = np.array([p.loop_total for p in k.polygons])
    out[n + "|v"], out[n + "|f"], out[n + "|c"] = v, f, c
    if k.attributes.get(".sculpt_face_set"):
        s = np.empty(len(k.polygons), int); k.attributes[".sculpt_face_set"].data.foreach_get("value", s); out[n + "|s"] = s
    print("OM1", n, "parent", o.parent and o.parent.name, [(q.type) for q in o.modifiers], top, len(v), len(c), v.min(0).round(1), v.max(0).round(1), flush=True)
np.savez_compressed("C:/od1_shots/boss/head/base.npz", **out)
