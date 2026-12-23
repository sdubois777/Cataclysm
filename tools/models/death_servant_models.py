"""The four servants of Death in Blender: their pictures, a look at them in a pose, and one file each with the player's bones.

    blender --background --factory-startup -t 4 --python death_servant_models.py -- pictures <folder> [<part> ...]
    blender --background --factory-startup -t 4 --python death_servant_models.py -- look|export <folder> <the Mannequin's .fbx> [<servant> ...]

The shapes are in `death_servant_shapes.py`. THE SKELETON COMES OUT OF THE MANNEQUIN'S FILE, with every bone as Unreal wrote it, so that
the bodies fit `SK_Mannequin` and play its clips. That file is the engine's and is not in git. `pictures` writes `servant_colour.png`,
`servant_normal.png` and `servant_rough_shade_cover.png`; the blue of the last says where there is linen or skin at all.
"""

from __future__ import annotations

import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import death_body_shapes as body_shapes  # noqa: E402
import death_models as death  # noqa: E402
import death_servant_masses as masses  # noqa: E402
import death_servant_shapes as shapes  # noqa: E402
import death_shapes  # noqa: E402
import numpy as np  # noqa: E402
import skill_models as shared  # noqa: E402
import skill_shapes  # noqa: E402
from field import noise, ridges  # noqa: E402

bpy = kit.bpy


def grave_stone():
    """Weathered stone, black in what was cut into it, with pale lichen."""
    n = kit.Nodes("fine_grave_stone")
    fine, wide = n.noise(0.6, 6, 0.65), n.noise(9, 5, 0.6)
    colour = n.mix((0.090, 0.086, 0.080), (0.215, 0.207, 0.190), n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.6), n.math("MULTIPLY", fine, 0.4)), 0.36, 0.64))
    colour = n.mix(colour, (0.300, 0.290, 0.265), n.math("MULTIPLY", n.layer("rim"), n.fit(fine, 0.35, 0.65, 0.1, 0.6)))
    colour = n.mix(colour, (0.225, 0.220, 0.165), n.math("MULTIPLY", n.layer("wet"), n.fit(n.noise(1.2, 5), 0.42, 0.58, 0.0, 0.75)))
    n.set(Base_Color=n.mix((0.014, 0.012, 0.010), colour, n.layer("open")), Roughness=n.fit(fine, 0.3, 0.7, 0.82, 0.97), Specular_IOR_Level=0.25, Normal=n.bump(fine, 0.06), **death.THERE)
    return n.material


def old_iron():
    """The scythe's blade: brown-black iron, dull, darker rust than the armour has, and grey where a stone passed over the edge."""
    n = kit.Nodes("fine_old_iron")
    fine = n.noise(0.5, 6, 0.65)
    metal = n.mix((0.017, 0.0145, 0.0130), (0.046, 0.041, 0.037), n.math("MULTIPLY", n.layer("wet"), n.fit(fine, 0.3, 0.7, 0.3, 1.0)))
    metal = n.mix(metal, (0.030, 0.0165, 0.0110), n.fit(n.layer("iron"), 0.0, 0.5))
    metal = n.mix(metal, (0.052, 0.0265, 0.0155), n.math("MULTIPLY", n.fit(n.layer("iron"), 0.4, 1.0), n.fit(fine, 0.36, 0.64)))
    ground = n.mix((0.060, 0.057, 0.054), (0.190, 0.184, 0.174), n.math("MULTIPLY", n.layer("rim"), n.fit(fine, 0.3, 0.7, 0.6, 1.0)))
    n.set(Base_Color=n.mix((0.007, 0.005, 0.004), n.mix(metal, ground, n.layer("edge")), n.layer("open")), Roughness=n.fit(fine, 0.3, 0.7, 0.66, 0.90), Normal=n.bump(fine, 0.04), **death.THERE)
    return n.material


def black_earth():
    n = kit.Nodes("fine_black_earth")
    fine = n.noise(0.4, 6, 0.7)
    colour = n.mix((0.012, 0.009, 0.007), (0.052, 0.040, 0.030), n.fit(fine, 0.32, 0.68))
    colour = n.mix(colour, (0.165, 0.148, 0.120), n.math("MULTIPLY", n.layer("rim"), 0.8))
    n.set(Base_Color=n.mix((0.004, 0.003, 0.003), colour, n.layer("open")), Roughness=0.96, Specular_IOR_Level=0.15, Normal=n.bump(fine, 0.06), **death.THERE)
    return n.material


def buried_bone(light=1.0, long=1.0):
    """Bone out of the ground: brown and grey, stained where the body rotted on it, black earth in all that is deep.

    `long`: below 1 its stains are drawn out along X, for a picture that is pressed together on a short bone.
    """
    n = kit.Nodes("fine_buried_bone")
    drawn = (long, 1, 1)
    fine, wide, blots = n.noise(0.6, 6, 0.65, (0.25 * long, 1, 1)), n.noise(7, 5, 0.6, drawn), n.noise(4.2, 6, 0.65, drawn)
    colour = n.mix([k * light for k in (0.150, 0.112, 0.068)], [k * light for k in (0.330, 0.282, 0.200)], n.fit(wide, 0.34, 0.66))
    colour = n.mix(colour, [k * light for k in (0.450, 0.405, 0.312)], n.math("MULTIPLY", n.layer("rim"), n.fit(fine, 0.35, 0.65, 0.05, 0.6)))
    colour = n.mix(colour, [k * light for k in (0.215, 0.200, 0.172)], n.math("MULTIPLY", n.layer("inside"), 0.7))
    colour = n.mix(colour, [k * light for k in (0.088, 0.052, 0.027)], n.fit(blots, 0.50, 0.66, 0.0, 0.85))
    earth = n.mix((0.010, 0.008, 0.006), (0.046, 0.034, 0.024), n.fit(fine, 0.35, 0.65))
    colour = n.mix(colour, earth, n.math("MULTIPLY", n.layer("wet"), n.fit(n.noise(1.3, 5), 0.30, 0.52, 0.35, 1.0)))
    n.set(Base_Color=n.mix((0.007, 0.005, 0.004), colour, n.fit(n.layer("open"), 0.25, 0.95)), Roughness=n.fit(fine, 0.3, 0.7, 0.76, 0.95), Specular_IOR_Level=0.3, Normal=n.bump(fine, 0.04), **death.THERE)
    return n.material


def black_hide():
    """Skin that dried on the bone: brown-black, grey where it is stretched, a little shine as old leather has."""
    n = kit.Nodes("fine_black_hide")
    fine, wide = n.noise(0.5, 6, 0.65), n.noise(5, 5, 0.6)
    colour = n.mix((0.034, 0.027, 0.022), (0.095, 0.079, 0.064), n.fit(wide, 0.34, 0.66))
    colour = n.mix(colour, (0.215, 0.188, 0.150), n.math("MULTIPLY", n.layer("rim"), n.fit(fine, 0.3, 0.7, 0.25, 0.95)))
    colour = n.mix(colour, (0.060, 0.032, 0.020), n.math("MULTIPLY", n.layer("wet"), 0.7))
    n.set(Base_Color=n.mix((0.004, 0.003, 0.003), colour, n.layer("open")), Roughness=n.fit(fine, 0.3, 0.7, 0.50, 0.82), Specular_IOR_Level=0.4, Normal=n.bump(fine, 0.05), **death.THERE)
    return n.material


def pairs():
    """What the servants share with Death's other models, moved to its place here and dirtier, and parts of their own."""
    bones = {"shaft": 1.0, "skull": 1.25, "horn": 0.9, "marrow": 0.6, "teeth": 1.15}
    for name, fine, material, light, reach in death.pairs():
        if name in shapes.BOXES and name != "linen":
            yield name, fine, buried_bone(bones[name], 0.22 if name in ("shaft", "horn") else 1.0) if name in bones else material, shapes.moved(light), reach
    linen = ((0.105, 0.099, 0.088), (0.290, 0.279, 0.252), (0.038, 0.029, 0.021), (0.420, 0.406, 0.370))
    yield "linen", shapes.fine_shroud(), death.grey_cloth(*linen), shapes.shroud_skin(), 1.6
    yield "hide", shapes.fine_hide(), black_hide(), shapes.flat_skin("hide", *shapes.TILE), 1.8
    yield "bone", shapes.fine_buried_bone(), buried_bone(), shapes.flat_skin("bone", *shapes.TILE), 1.2
    yield "plate", shapes.fine_plate(), death.rusted(), shapes.flat_skin("plate", 40, 40), 1.2
    half = shapes.BLADE_HALF
    yield "blade", shapes.fine_blade(), old_iron(), shapes.flat_skin("blade", half, half), 0.9
    yield "stone", shapes.fine_stone(), grave_stone(), shapes.flat_skin("stone", 60, 60), 2.6
    yield "earth", shapes.fine_earth(), black_earth(), shapes.flat_skin("earth", 40, 20), 1.6


def light_skin(mass):
    """A volume's surface as one of the servant's pieces: few triangles, at its true size in the picture, on its bones."""
    corners, faces = kit.quads_of(mass.field)
    away = mass.field.slope(corners)
    corners = corners + away * (mass.rough * (1.3 * (ridges(corners, 3.6, 551, 2) - 0.62) + 0.8 * noise(corners, 2.6, 552)))[:, None]
    thing = kit.new_mesh(mass.name, corners, faces)
    bpy.context.view_layer.objects.active = thing
    thing.select_set(True)
    for kind, values in (("SMOOTH", {"factor": 0.5, "iterations": 1}), ("DECIMATE", {"ratio": min(1.0, mass.most / (2 * len(faces))), "use_collapse_triangulate": True})):
        change = thing.modifiers.new(kind, kind)
        for name, value in values.items():
            setattr(change, name, value)
        bpy.ops.object.modifier_apply(modifier=change.name)
    thing.data.validate()
    uv = kit.unfolded(thing)
    corners = np.array([k.co[:] for k in thing.data.vertices])
    faces = np.array([k.vertices[:] for k in thing.data.polygons])
    away = np.array([k.normal[:] for k in thing.data.vertices])
    bpy.data.objects.remove(thing)
    box = shapes.BOXES[mass.box]
    places = kit.laid(corners, faces, uv, box, box[2] * shared.SIZE / (40.0 if mass.box == "earth" else shapes.TILE[0]), shared.SIZE)
    one = skill_shapes.body(corners, corners, [tuple(map(int, f)) for f in faces], [tuple(map(tuple, p)) for p in places])
    one.part[:], one.late[:], one.sway[:] = mass.hung(corners)
    one.fold[:] = mass.black(corners, away)
    return one


def whole(name, joints):
    """A servant with its volumes, every piece with a number of its own."""
    one = shapes.MODELS[name](joints)
    rng, last = np.random.default_rng(77), int(np.floor(one.phase.max())) + 1
    solid = [death_shapes.numbered(light_skin(mass), last + k, rng) for k, mass in enumerate(masses.MASSES.get(name, lambda _: [])(joints))]
    one = skill_shapes.join([one, *solid])
    print("SM1 servant", name, "triangles", one.triangles(), "of them in volumes", sum(k.triangles() for k in solid), flush=True)
    return one


def mannequin(path):
    """The Mannequin's bones without its body, and where each joint is, in centimetres."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(path), automatic_bone_orientation=False, ignore_leaf_bones=False)
    new = [k for k in bpy.data.objects if k not in before]
    bones = next(k for k in new if k.type == "ARMATURE")
    # THE ROOT BONE is the armature itself and has to keep that name. `fresh_scene` measures in centimetres, so its size is 1 there.
    place = bones.matrix_world.copy()
    bones.parent = None
    bones.matrix_world = place
    for thing in new:
        if thing is not bones:
            bpy.data.objects.remove(thing)
    bones.animation_data_clear()
    joints = {bone.name: np.array(bone.matrix_local.translation) for bone in bones.data.bones}
    if bones.name != "root" or abs(place.to_scale().x - 1) > 1e-6 or not 90 < joints["pelvis"][2] < 100:
        raise RuntimeError(f"this is not the Mannequin as Unreal writes it: {bones.name}, {place.to_scale()}, pelvis at {joints['pelvis']}")
    return bones, joints


def dress(name, bones, joints):
    """The servant as one mesh on those bones, with all that the game's material reads."""
    one = whole(name, joints)
    thing = shared.light_thing(f"SK_{name}", one)
    if len(thing.data.polygons) != len(one.faces):
        raise RuntimeError(f"{name}: Blender dropped a face, so its picture places no longer fit")
    for number, bone in enumerate(body_shapes.BONES):
        for whose, share in ((one.part, 1 - one.sway), (one.late, one.sway)):
            mine = np.flatnonzero((whose == number) & (share > 0))
            if len(mine):
                group = thing.vertex_groups.get(bone) or thing.vertex_groups.new(name=bone)
                for k in mine:
                    group.add([int(k)], float(share[k]), "ADD")
    which = np.empty(len(thing.data.loops), int)
    thing.data.loops.foreach_get("vertex_index", which)
    for k, pair in enumerate(death_shapes.further_places(one), 1):
        layer = thing.data.uv_layers.new(name=f"More{k}")
        # UNREAL TURNS THE SECOND NUMBER of a picture place round as it reads the file: it keeps 1 minus it.
        layer.uv.foreach_set("vector", np.stack((pair[which, 0], 1 - pair[which, 1]), 1).astype(np.float32).ravel())
    colour = thing.data.color_attributes.new("Col", "FLOAT_COLOR", "CORNER")
    colour.data.foreach_set("color", death_shapes.corner_colours(one)[which].astype(np.float32).ravel())
    thing.parent = bones
    thing.modifiers.new("Armature", "ARMATURE").object = bones
    return thing, one


def turn(bones, name, axis, degrees):
    """Turn a bone about a direction of the room, on top of what the bones above it did."""
    bpy.context.view_layer.update()
    bone = bones.pose.bones[name]
    where = bone.matrix.translation.copy()
    move = kit.Matrix.Translation(where)
    bone.matrix = move @ kit.Matrix.Rotation(np.radians(degrees), 4, kit.Vector(axis)) @ move.inverted() @ bone.matrix


X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)
#: A stand for each, only to look at: bone, direction and degrees. The front is -Y; plus about X leans back.
STANDS = {
    "BarrowGuard": (("pelvis", X, 18), ("spine_01", X, 10), ("spine_03", X, 14), ("spine_05", X, 10), ("spine_03", Z, -10), ("neck_01", X, -14), ("head", X, -34), ("head", Z, 4), ("upperarm_l", X, -74), ("upperarm_l", Z, 26), ("upperarm_r", Y, 24), ("upperarm_r", X, 8), ("lowerarm_r", X, -34),
                    ("thigh_l", X, -86), ("thigh_l", Y, -10), ("calf_l", X, 82), ("foot_l", X, -14), ("thigh_r", X, -20), ("thigh_r", Y, 20), ("calf_r", X, 62), ("foot_r", X, -22)),
    "Husk": (("pelvis", X, 26), ("spine_01", X, 14), ("spine_03", X, 18), ("spine_05", X, 18), ("spine_03", Y, -7), ("neck_01", X, -10), ("neck_02", X, -18), ("head", X, -58), ("head", Y, 12), ("upperarm_l", Y, 26), ("upperarm_l", X, -88), ("lowerarm_l", X, -22), ("upperarm_r", Y, 14), ("upperarm_r", X, -76), ("lowerarm_r", X, -8), ("lowerarm_r", Z, 18),
             ("index_01_r", X, -16), ("middle_01_r", X, 6), ("pinky_01_r", X, 22), ("index_02_r", X, 18), ("middle_02_r", X, 26), ("pinky_02_r", X, 30), ("thigh_l", X, -84), ("thigh_l", Y, -8), ("calf_l", X, 74), ("foot_l", X, -16), ("thigh_r", X, -22), ("thigh_r", Y, 20), ("calf_r", X, 48), ("foot_r", X, -4), ("foot_r", Z, -28)),
    "BoneReaper": (("pelvis", X, 16), ("spine_01", X, 10), ("spine_03", X, 14), ("spine_05", X, 14), ("spine_03", Z, -14), ("neck_01", X, -16), ("neck_02", X, -12), ("head", X, -44), ("head", Z, 10), ("upperarm_r", X, -14), ("upperarm_r", Y, 16), ("lowerarm_r", X, -26), ("upperarm_l", X, -44), ("upperarm_l", Y, 20), ("lowerarm_l", X, -30),
                   ("thigh_l", X, -62), ("thigh_l", Y, -7), ("calf_l", X, 50), ("foot_l", X, -4), ("thigh_r", X, -8), ("thigh_r", Y, 15), ("calf_r", X, 36), ("foot_r", X, -14)),
    "SkeletalMage": (("pelvis", X, 12), ("spine_01", X, 12), ("spine_03", X, 16), ("spine_05", X, 14), ("spine_03", Y, 6), ("neck_01", X, -12), ("neck_02", X, -10), ("head", X, -62), ("head", Y, -26), ("upperarm_l", X, -46), ("upperarm_l", Y, -4), ("lowerarm_l", X, -34), ("upperarm_r", X, -70), ("upperarm_r", Y, 8), ("lowerarm_r", X, -36), ("lowerarm_r", Z, 14),
                     ("thigh_l", X, -34), ("thigh_l", Y, -4), ("calf_l", X, 30), ("foot_l", X, -8), ("thigh_r", X, -2), ("thigh_r", Y, 10), ("calf_r", X, 26), ("foot_r", X, -12)),
}
PLACES = {"BarrowGuard": (-250, 20), "Husk": (-120, -40), "BoneReaper": (20, 60), "SkeletalMage": (170, 0)}


#: Where the scythe's shaft runs from the hand toward the blade, in the picture: out to its right, back and down.
DRAGGED = (-0.45, 0.68, -0.55)


#: Where the Guard's slab looks in the picture, and where its top is.
SLAB = ((0.30, -1.0, 0.10), (0.10, 0.16, 1.0))


def cold_light():
    n = kit.Nodes("cold_light")
    n.set(Base_Color=(0, 0, 0), Emission_Color=(0.22, 0.52, 1.0), Emission_Strength=1.5)
    return n.material


def drag_the_scythe(bones, joints):
    """Its hand turns until the shaft runs back and down, and the blade lies low behind it with its flat side to the camera above."""
    bpy.context.view_layer.update()  # or the hand is read as it was before its last turn
    known, flip = shapes.scythe_places(joints), np.array((1, -1, 1))
    hand = np.array(bones.pose.bones["hand_r"].matrix.to_3x3() @ bones.data.bones["hand_r"].matrix_local.to_3x3().inverted())
    way, tip, flat = (hand @ (np.array(known[k]) * flip) for k in ("shaft_toward_blade", "blade_root_to_tip", "blade_flat_side_up"))
    where = kit.Vector(DRAGGED).normalized()
    first = kit.Vector(way).rotation_difference(where).to_matrix()

    def worth(a):
        about = np.array(kit.Matrix.Rotation(np.radians(a), 3, where) @ first)
        return 2 * abs(about @ flat @ (0, -0.5, 0.87)) + about @ tip @ (-0.9, 0.2, -0.3)

    best = max(range(-180, 180, 5), key=worth)
    axis, angle = (kit.Matrix.Rotation(np.radians(best), 3, where) @ first).to_quaternion().to_axis_angle()
    turn(bones, "hand_r", tuple(axis), np.degrees(angle))
    # ITS FINGERS close round the shaft.
    bpy.context.view_layer.update()
    place = {k: np.array(bones.pose.bones[f"{k}_r"].matrix.translation) for k in ("index_01", "pinky_01", "middle_01", "hand", "thumb_03")}
    across = place["pinky_01"] - place["index_01"]
    palm = np.cross(across, place["middle_01"] - place["hand"])
    sign = np.sign(np.cross(across, place["middle_01"] - place["hand"]) @ (place["thumb_03"] - place["middle_01"])) or 1.0
    for finger in ("index", "middle", "ring", "pinky"):
        for joint, bend in (("01", 48), ("02", 62), ("03", 40)):
            turn(bones, f"{finger}_{joint}_r", tuple(across / np.linalg.norm(across)), sign * bend * np.sign(np.linalg.norm(palm)))
    print("SM1 the hand turned by", round(np.degrees(angle)), "degrees, worth", round(worth(best), 2))


def raise_the_slab(bones, joints):
    """Its forearm turns until the slab stands upright before it, leaning a little toward it."""
    bpy.context.view_layer.update()
    arm_ = np.array(bones.pose.bones["lowerarm_l"].matrix.to_3x3() @ bones.data.bones["lowerarm_l"].matrix_local.to_3x3().inverted())
    _, look, up = (arm_ @ k for k in shapes.slab_ways(joints))
    want_up = np.array(SLAB[1]) / np.linalg.norm(SLAB[1])
    want = np.array(SLAB[0]) - (np.array(SLAB[0]) @ want_up) * want_up
    want /= np.linalg.norm(want)
    now, then = (np.stack((a, b, np.cross(a, b)), 1) for a, b in ((look, up), (want, want_up)))
    axis, angle = kit.Matrix((then @ now.T).tolist()).to_quaternion().to_axis_angle()
    turn(bones, "lowerarm_l", tuple(axis), np.degrees(angle))


def stand(name, path, material, place=(0, 0), turned=0.0, stance=True):
    """A servant in its stand, as tall as in the game, its lowest corner on the floor."""
    bones, joints = mannequin(path)
    thing, _ = dress(name, bones, joints)
    thing.data.materials.append(material)
    for step_ in STANDS[name] if stance else ():
        turn(bones, *step_)
    if name == "BoneReaper" and stance:
        drag_the_scythe(bones, joints)
    if name == "BarrowGuard" and stance:
        raise_the_slab(bones, joints)
    bones.scale = (shapes.HEIGHTS[name] / 180,) * 3  # what this file measures in is the centimetre, and so is the stage
    bones.location, bones.rotation_euler = (*place, 0), (0, 0, np.radians(turned))
    bones.name = f"bones_{name}"
    bpy.context.view_layer.update()
    seen = thing.evaluated_get(bpy.context.evaluated_depsgraph_get())
    feet = {thing.vertex_groups[f"{b}_{s}"].index for b in ("foot", "ball") for s in "lr"}
    low = min((seen.matrix_world @ seen.data.vertices[k.index].co).z for k in thing.data.vertices if any(g.group in feet for g in k.groups))
    bones.location.z = -low
    # THE EYES: the game puts a small cold light there. Here a dot stands for it, only in the picture.
    spots = [(np.array(v["at"]), 1.0) for k, v in shapes.sockets(joints).items() if k.startswith("eye")]
    if name == "SkeletalMage":  # and in its throat, from where its bolts come
        spots.append((np.array(shapes.sockets(joints)["mouth"]["at"]) - (0, 5.0, -1.5), 1.8))
    for spot, large in spots:
        corners, faces, _ = kit.tube_mesh(spot * (1, -1, 1) + large * np.linspace(-0.30, 0.30, 5)[:, None] * (1.0, 0, 0), large * np.array((0.12, 0.26, 0.31, 0.26, 0.12)), 8)
        eye = kit.new_mesh("eye", corners, faces)
        eye.vertex_groups.new(name="head").add(list(range(len(corners))), 1.0, "REPLACE")
        eye.data.materials.append(cold_light())
        eye.parent = bones
        eye.modifiers.new("Armature", "ARMATURE").object = bones
    return thing


def look(folder, path, names):
    names = names or list(shapes.MODELS)
    for name in names:
        tall = shapes.HEIGHTS[name]
        shared.stage(False)
        stand(name, path, death.worn(folder, "servant"))
        for view, place, at, wide in (("front", (0.62, -1.55, 1.05), 0.44, 42), ("side", (-1.75, -0.25, 0.75), 0.44, 42), ("back", (-0.75, 1.45, 1.25), 0.44, 42), ("near", (0.42, -0.95, 1.10), 0.62, 38)):
            kit.camera(np.array(place) * tall, (0, 0, at * tall), wide)
            kit.picture(folder / f"{name}_{view}_dark.png", (1000, 1100))
    for floor in ("dark", "light"):
        shared.stage(floor == "light")
        material = death.worn(folder, "servant")
        for name in names:
            stand(name, path, material, PLACES[name] if len(names) != 2 or "Husk" in names else {"BarrowGuard": (-110, 20), "SkeletalMage": (60, 0)}[name], -12)
        kit.person(place=(290 if len(names) > 2 else 190, 40, 0))
        kit.game_camera(800, (0 if len(names) > 2 else 20, 0, 60))
        kit.picture(folder / f"servants_game_{floor}.png", (2560, 1440) if len(names) > 2 else (3840, 2160), None if len(names) > 2 else (0.30, 0.30, 0.70, 0.88))


#: How the pictures of these bodies were judged: what the game's material should do with the darkness in the corners and in the third picture.
DARKNESS = {
    "corner_blue": "0 is clean, 1 is a deep fold or black earth: multiply the colour by 1 - 0.9 * blue",
    "picture_green": "the shade in cracks: multiply the colour by 0.25 at 0, by 1 from 0.8 up, and straight between",
}


def export(folder, path, names):
    for name in names or shapes.MODELS:
        kit.fresh_scene()
        bones, joints = mannequin(path)
        thing, one = dress(name, bones, joints)
        thing.data.materials.append(kit.plain("death_servants", (0.4, 0.4, 0.4)))
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{name}.fbx"), object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, mesh_smooth_type="FACE",
                                 use_mesh_modifiers=False, primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL", axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
        print("SM1 file", name, "triangles", one.triangles(), "bones", len(bones.data.bones), "size", np.ptp(one.open, 0).round(1))
    for one in folder.glob("servant_*.png"):  # taken at 2048, for the game 1024
        picture = bpy.data.images.load(str(one))
        picture.colorspace_settings.name = "sRGB" if one.stem.endswith("colour") else "Non-Color"
        if picture.size[0] > 1024:
            picture.scale(1024, 1024)
            picture.filepath_raw, picture.file_format = str(one), "PNG"
            picture.save()
        print("SM1 picture", one.name, tuple(picture.size), one.stat().st_size)
    hinge = body_shapes.jaw_hinge(joints) * (1, -1, 1)
    known = {"tall": shapes.HEIGHTS, "sockets": shapes.sockets(joints), "jaw_hinge": [round(float(k), 3) for k in hinge], "scythe": shapes.scythe_places(joints), "darkness": DARKNESS}
    (folder / "servant_places.json").write_text(json.dumps(known, indent=1), encoding="utf-8")


def main():
    what, folder, *rest = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    if what == "pictures":
        shared.pictures(folder, rest, pairs, shapes.BOXES, "servant", "rough_shade_cover")
    else:
        {"look": look, "export": export}[what](folder, *rest[:1], rest[1:])


if __name__ == "__main__":
    main()
