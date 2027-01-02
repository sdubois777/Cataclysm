"""Materials for the dead and their cloth in Blender: grey, or skin from the colours of the corners with fine wrinkles."""
import sys
sys.dont_write_bytecode = True
sys.path[:0] = ["C:/om1/tools/models", "C:/od1_shots/boss"]
import blender_kit as kit
import bpy
import numpy as np


def look(name, rough, bump, size, folds=False, bright=1.0):
    k = kit.Nodes(name)
    t = k.tree
    add = t.nodes.new
    c = add("ShaderNodeAttribute")
    c.attribute_name = "tone"
    r = add("ShaderNodeAttribute")
    r.attribute_name = "rest"
    n = add("ShaderNodeTexNoise")
    n.inputs["Scale"].default_value = 1 / size
    n.inputs["Detail"].default_value = 6
    t.links.new(r.outputs["Vector"], n.inputs["Vector"])
    h = n.outputs[0]
    if folds:                                                    # threads of the linen
        stretch = add("ShaderNodeVectorMath")
        stretch.operation = "MULTIPLY"
        stretch.inputs[1].default_value = (1, 1, .4)
        t.links.new(r.outputs["Vector"], stretch.inputs[0])
        t.links.new(stretch.outputs[0], n.inputs["Vector"])
    b = add("ShaderNodeBump")
    b.inputs["Strength"].default_value = bump
    b.inputs["Distance"].default_value = .004
    t.links.new(h, b.inputs["Height"])
    shade = add("ShaderNodeMapRange")
    shade.inputs["From Min"].default_value, shade.inputs["From Max"].default_value = .25, .75
    shade.inputs["To Min"].default_value, shade.inputs["To Max"].default_value = (.86 if folds else .78) * bright, (1.12 if folds else 1.18) * bright
    t.links.new(h, shade.inputs["Value"])
    mul = add("ShaderNodeVectorMath")
    mul.operation = "SCALE"
    t.links.new(c.outputs["Color"], mul.inputs[0])
    t.links.new(shade.outputs[0], mul.inputs["Scale"])
    s = k.skin
    t.links.new(mul.outputs[0], s.inputs["Base Color"])
    t.links.new(b.outputs[0], s.inputs["Normal"])
    s.inputs["Roughness"].default_value = rough
    s.inputs["Specular IOR Level"].default_value = .25
    return k.material


def thing(name, corners, faces, tone, rest, material):
    f = np.asarray(faces)
    if f.shape[1] == 4:
        f = [tuple(q[:3]) if q[2] == q[3] else tuple(q) for q in f.tolist()]
    else:
        f = f.tolist()
    o = kit.new_mesh(name, corners, f)
    d = o.data
    if len(d.vertices) == len(corners):
        a = d.attributes.new("tone", "FLOAT_COLOR", "POINT")
        a.data.foreach_set("color", np.c_[tone, np.ones(len(tone))].astype(np.float32).ravel())
        a = d.attributes.new("rest", "FLOAT_VECTOR", "POINT")
        a.data.foreach_set("vector", np.asarray(rest, np.float32).ravel())
    d.materials.append(material)
    return o


def grey():
    k = kit.Nodes("clay")
    k.set(Base_Color=(.27, .27, .27), Roughness=.9, Specular_IOR_Level=.15)
    return k.material


def flat(name, colour, glow=None, power=0.0):
    k = kit.Nodes(name)
    k.set(Base_Color=colour, Roughness=.95, Specular_IOR_Level=.1)
    if glow:
        k.skin.inputs["Emission Color"].default_value = (*glow, 1)
        k.skin.inputs["Emission Strength"].default_value = power
    return k.material


__all__ = ["bpy", "flat", "grey", "look", "thing"]
