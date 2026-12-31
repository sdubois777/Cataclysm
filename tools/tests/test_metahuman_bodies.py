"""What tools/metahuman_bodies.py promises, as far as it can be kept without the editor: the search that brings a body to its
measures, the order of the run, what it never calls, where it writes, and that it always ends.

The engine is a stand-in here (`engine`). It has a body whose measures follow the three shape values, so `shape` really has
something to find. NOTHING IN THIS FILE SAYS THAT A PICTURE OR A TEXTURE OF THE REAL RUN IS RIGHT.
"""

from __future__ import annotations

import json
import math
import pathlib
import re
import sys
import types
from unittest.mock import MagicMock

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(REPO_ROOT / "tools"), str(REPO_ROOT / "tools" / "models")]

import metahuman_bodies as bodies  # noqa: E402
import third_party_content  # noqa: E402
import unreal_build  # noqa: E402

SOURCE = (REPO_ROOT / "tools" / "metahuman_bodies.py").read_text(encoding="utf-8")
PLUGIN = unreal_build.ENGINE_ROOT / "Engine/Plugins/MetaHuman/MetaHumanCharacter/Content/Optional"

# ------------------------------------------------------------------------------------------------ a stand-in for the engine

PARENTS = {"pelvis": "root", "spine_01": "pelvis", "neck_01": "spine_01", "head": "neck_01", "upperarm_l": "spine_01", "lowerarm_l": "upperarm_l",
           "hand_l": "lowerarm_l", "thigh_l": "pelvis", "calf_l": "thigh_l", "foot_l": "calf_l"}
OURS = {"Height": 172.0, "Inseam": 74.0, "Rise": 88.0, "Upper Arm Length": 31.0, "Lower Arm Length": 29.0, "Across Shoulder": 36.0,
        "Shoulder Height": 146.0, "Neck to Waist": 40.0, "Neck Length": 12.0}
MANNEQUIN = {"Height": 180.0, "Inseam": 80.0, "Rise": 95.0, "Upper Arm Length": 28.0, "Lower Arm Length": 26.0, "Across Shoulder": 40.0,
             "Shoulder Height": 150.0, "Neck to Waist": 42.0, "Neck Length": 9.0}


#: Girths the real tool has and the stand-in's body does not measure: it answers each with this, or with what it was pinned at.
OTHERS = dict.fromkeys(("Underbust", "High Hip", "Neck Base", "Elbow", "Forearm", "Wrist", "Hand Circumference", "Knee", "Calf"), 30.0)
#: The widest girth the stand-in's body tool takes; what is told beyond it is kept at it.
GIRTH_MOST = 230.0
#: The stand-in's body: what a man and a woman measure with no fat and no muscle, and what a whole range of each adds (cm).
MAN = ((40.9, 48.3, 64.1, 15.9, 25.1, 35.0, 27.7), (42.9, 90.1, 43.7, 18.3, 3.6, 28.5, 8.1), (70.3, 17.8, 37.0, 19.9, 20.1, 22.5, 11.6))
WOMAN = ((37.7, 33.0, 83.2, 11.2, 24.8, 37.5, 20.2), (49.9, 84.2, 58.1, 19.7, 12.2, 27.9, 7.7), (50.6, -0.7, 3.8, 15.1, -0.9, 20.3, 8.5))


def measures_of(shares) -> list[float]:
    """The seven measures of the stand-in's body for three shares of the shape's ranges. Not straight: fat on muscle adds more."""
    feminine, fat, muscle = shares
    return [(1 - feminine) * (m[0] + m[1] * fat + m[2] * muscle) + feminine * (w[0] + w[1] * fat + w[2] * muscle) + 6.0 * fat * muscle * muscle
            for m, w in zip(zip(*MAN, strict=True), zip(*WOMAN, strict=True), strict=True)]


def counted(reached, target) -> float:
    return sum((2.0 if title in bodies.DOUBLE else 1.0) * (a - b) ** 2 for title, a, b in zip(bodies.MEASURED, reached, target, strict=True))


def the_best_of_a_grid(target, steps=40) -> float:
    grid = [number / steps for number in range(steps + 1)]
    return min(counted(measures_of((a, b, c)), target) for a in grid for b in grid for c in grid)


def searched(target, start, **more):
    """Runs `nearest` against the stand-in's body; gives what it returns and every value it tried."""
    search, tried = bodies.nearest(target, [2.0 if title in bodies.DOUBLE else 1.0 for title in bodies.MEASURED], start, **more), []
    values = next(search)
    while True:
        tried.append(values)
        try:
            values = search.send(measures_of(values))
        except StopIteration as done:
            return done.value, tried


def joints_of(lengths: dict, down: float) -> dict:
    """A body from its lengths. `down` is how far the arm hangs, in degrees: the two rest poses do not agree on that."""
    side, drop = math.cos(math.radians(down)), math.sin(math.radians(down))
    shoulder = (lengths["Across Shoulder"] / 2, 0.0, lengths["Shoulder Height"])
    elbow = (shoulder[0] + side * lengths["Upper Arm Length"], 0.0, shoulder[2] - drop * lengths["Upper Arm Length"])
    hand = (elbow[0] + side * lengths["Lower Arm Length"], 0.0, elbow[2] - drop * lengths["Lower Arm Length"])
    head = lengths["Height"] - 18.0
    return {"root": (0, 0, 0), "pelvis": (0, 0, lengths["Rise"]), "spine_01": (0, 0, lengths["Rise"] + 5), "neck_01": (0, 0, head - lengths["Neck Length"]),
            "head": (0, 0, head), "upperarm_l": shoulder, "lowerarm_l": elbow, "hand_l": hand, "thigh_l": (9, 0, lengths["Rise"] - 3),
            "calf_l": (9, 0, lengths["Inseam"] * 0.6), "foot_l": (9, 0, 8.0)}


class Vector:
    def __init__(self, x=0.0, y=0.0, z=0.0):
        self.x, self.y, self.z = x, y, z


class Material:
    def __init__(self, name, textures=()):
        self.name, self.textures = name, dict(textures)

    def get_name(self):
        return self.name

    def get_texture_parameter_value(self, title):
        return self.textures[title]

    def get_scalar_parameter_value(self, _):
        return 0.123456789

    def get_vector_parameter_value(self, _):
        return types.SimpleNamespace(r=0.1, g=0.2, b=0.3, a=1.0)


class Texture:
    def __init__(self, path, source, srgb=True):
        self.path, self.source, self.srgb = path, source, srgb

    def get_path_name(self):
        return self.path

    def get_name(self):
        return self.path.rsplit(".", 1)[-1]

    def get_editor_property(self, name):
        return getattr(self, name)

    def blueprint_get_size_x(self):
        return 1024

    blueprint_get_size_y = blueprint_get_size_x

    def set_force_mip_levels_to_be_resident(self, *_):
        pass


class Groom:
    """Hair stands where the figure stood when the hair was set up, as in the engine."""

    def __init__(self, slot, mesh, binding):
        self.slot, self.actor, self.stands_at = slot, None, None
        card = MagicMock()
        card.get_editor_property.side_effect = {"imported_mesh": mesh, "lod_index": 0, "group_index": 0, "textures": MagicMock(
            get_editor_property=lambda _: [])}.__getitem__
        self.asset = MagicMock(get_name=lambda: f"Groom_{slot}_{'Woman' if binding and 'Legacy01' in binding.get_editor_property('').get_name() else 'Man'}",
                               get_editor_property=lambda _: [card])
        self.binding = binding

    def get_name(self):
        return self.slot

    def get_editor_property(self, name):
        return {"groom_asset": self.asset, "binding_asset": self.binding}[name]

    def get_materials(self):
        return []

    def set_groom_asset(self, _):
        self.stands_at = self.actor.x


class Body:
    """The body's mesh of one character: its joints follow the constraints that are set."""

    def __init__(self, name):
        self.name, self.lengths, self.shape, self.active = name, dict(OURS), dict.fromkeys(bodies.SHAPE, 0.0), set()
        self.pinned = {}        # girths pinned as the body tool pins them: it answers each with what it was told

    def measures(self) -> dict:
        return dict(zip(bodies.MEASURED, measures_of([(self.shape[title] + 2.0) / 4.0 for title in bodies.SHAPE]), strict=True))

    def get_name(self):
        return self.name

    def joints(self):
        return joints_of(self.lengths, 45.0)


class Actor:
    def __init__(self, name, body, face, grooms):
        self.name, self.x, self.parts, self.grooms = name, 0.0, [body, face], grooms
        for groom in grooms:
            groom.actor, groom.stands_at = self, 0.0

    def get_components_by_class(self, kind):
        return self.grooms if kind == "groom" else self.parts

    def set_actor_location_and_rotation(self, at, *_):
        self.x = at.x

    def prestream_textures(self, *_):
        pass


def engine(hair_has_a_head=True):
    """`unreal`, as far as the order uses it. `said` is every call that matters for the order, in turn."""
    fake = MagicMock()
    fake.said = said = []
    fake.Vector, fake.Texture2D = Vector, Texture
    fake.MaterialInstanceDynamic, fake.MaterialInstanceConstant = Material, type("Constant", (), {})
    fake.SkeletalMeshComponent, fake.GroomComponent = "skeletal", "groom"
    system, actors, meshes, state = MagicMock(), MagicMock(), {}, {"shows": None}
    system.shapes, fake.system = {}, system

    def constraints(character, _):
        body = character.body
        now = {**body.lengths, **OTHERS, **body.measures(), **body.shape, **{name: value for name, value in body.pinned.items() if name in body.active}}
        return [types.SimpleNamespace(name=name, is_active=name in body.active, target_measurement=now[name], min_measurement=low, max_measurement=high)
                for name, low, high in [*((name, 4.0, GIRTH_MOST) for name in {**OURS, **OTHERS, **body.measures()}), *((name, -2.0, 2.0) for name in bodies.SHAPE)]]

    def constrain(character, given):
        body = character.body
        body.active = {one.name for one in given if one.is_active}
        for one in given:
            if one.is_active and one.name in body.shape:
                body.shape[one.name] = one.target_measurement
            elif one.is_active and one.name in OURS:
                body.lengths[one.name] = one.target_measurement
            elif one.is_active:
                body.pinned[one.name] = one.target_measurement
        said.append("constraints")
        system.shapes.setdefault(character.title, []).append(tuple(body.shape.values()))

    def character(title, *_):
        made = MagicMock()
        made.body, made.title = Body(title), title
        return made

    def figure(character):
        said.append(f"figure {character.title}")
        skin = [Material("M_Skin", {"Basecolor": Texture(f"/Engine/Transient.{character.title}_skin", source=False), "Normal": Texture("/MH/T.T_Normal", True, False)})]
        body, face = (MagicMock(get_name=lambda part=part: part, get_materials=lambda: skin, get_material_slot_names=lambda slot=slot: [slot],
                                get_skeletal_mesh_asset=lambda: character.body) for part, slot in (("Body", "body_shader_shader"), ("Face", "head_shader_shader")))
        mesh = MagicMock(get_name=lambda: "Cards", get_num_triangles=lambda _: 4321,
                         get_bounding_box=lambda: types.SimpleNamespace(min=Vector(-9, -9, 150), max=Vector(9, 9, 175)))
        # EPIC MADE ITS HAIR ON SEVERAL HEADS: here the women's on another than the men's. A head's path is a value JSON does not know.
        made_on = MagicMock(get_name=lambda: "Head <Legacy01>" if "Woman" in character.title else "Head_Legacy02")
        binding = MagicMock(get_editor_property=lambda _: made_on) if hair_has_a_head else None
        return Actor(character.title, body, face, [Groom("Hair", mesh, binding)])

    # EPIC'S OWN PEOPLE: the tool gives its archetype in the engine's axes (the file's y and z the other way round), names a file's
    # joints, and fits its body onto the points it is handed. `system.fitted` is every such fitting: who, the points, and how.
    fake.Vector3f, system.fitted, system.archetype, system.fits = Vector, [], [], True
    system.get_mesh_for_body_conforming_from_dna.side_effect = lambda who, file, _: ("SUCCESS", [Vector(x, z, y) for x, y, z in system.archetype])
    system.get_joints_for_body_conforming_from_dna.side_effect = lambda file: ("SUCCESS", [f"place of {pathlib.Path(file).stem}"] * 342, ["turn"] * 342)

    def conform(character, points, turns, **how):
        system.fitted.append((character.title, [(point.x, point.y, point.z) for point in points], len(turns), how))
        said.append("fitted")
        return system.fits

    system.conform_body_to_target.side_effect = conform
    system.get_body_constraints.side_effect, system.set_body_constraints.side_effect = constraints, constrain
    system.spawn_meta_human_actor.side_effect = figure
    fake.get_editor_subsystem.side_effect = lambda kind: {fake.MetaHumanCharacterEditorSubsystem: system, fake.EditorActorSubsystem: actors}.get(kind, MagicMock())
    fake.AssetToolsHelpers.get_asset_tools.return_value.duplicate_asset.side_effect = character
    ruler = MagicMock()

    def measures(mesh):
        meshes["now"] = joints_of(MANNEQUIN, 60.0) if mesh is None or not isinstance(mesh, Body) else mesh.joints()

    ruler.set_skinned_asset_and_update.side_effect = measures
    ruler.get_num_bones.side_effect = lambda: len(meshes["now"])
    ruler.get_bone_name.side_effect = lambda number: list(meshes["now"])[number]
    ruler.get_parent_bone.side_effect = lambda name: PARENTS.get(name, "None")
    ruler.get_bone_location_by_name.side_effect = lambda name, _: Vector(*meshes["now"][name])
    ruler.get_bone_transform_by_name.side_effect = lambda name, _: types.SimpleNamespace(
        translation=Vector(*meshes["now"][name]), rotation=types.SimpleNamespace(x=0.0, y=0.6, z=0.0, w=0.8))
    holder = actors.spawn_actor_from_class.return_value
    holder.get_component_by_class.side_effect = lambda kind: ruler if kind is fake.PoseableMeshComponent else eye
    eye = MagicMock()
    eye.show_only_component.side_effect = lambda part: state.update(shows=part)
    holder.set_actor_location_and_rotation.side_effect = lambda at, *_: state.update(looks_at=at.x)
    fake.SubobjectDataSubsystem = "subobjects"
    fake.get_engine_subsystem.return_value.add_new_subobject.return_value = (None, "")
    fake.GeometryScript_MeshQueries.get_mesh_bounding_box.return_value = types.SimpleNamespace(min=Vector(0, 0, 0), max=Vector(0, 0, 180.0))
    fake.MaterialEditingLibrary.get_texture_parameter_names.side_effect = lambda material: list(material.textures)
    fake.MaterialEditingLibrary.get_scalar_parameter_names.return_value = ["Tone"]
    fake.MaterialEditingLibrary.get_vector_parameter_names.return_value = ["Tint"]
    fake.RenderingLibrary.begin_draw_canvas_to_render_target.return_value = (MagicMock(), Vector(), MagicMock())

    def writes(task):
        if isinstance(task.object, Texture) and not task.object.source:
            return False
        said.append(f"wrote {pathlib.Path(task.filename).name}")
        pathlib.Path(task.filename).write_bytes(b"x")
        return True

    def draws(_, __, folder, name):
        said.append(f"drew {name}")
        (pathlib.Path(folder) / name).write_bytes(b"x")

    def reads(_, __, ___, ____, wide, high, _plain):
        return [types.SimpleNamespace(r=70.0, g=70.0, b=70.0)] * min(wide * high, 500)

    fake.AssetExportTask.side_effect = types.SimpleNamespace
    fake.Exporter.run_asset_export_task.side_effect = writes
    fake.RenderingLibrary.export_render_target.side_effect = draws
    fake.RenderingLibrary.read_render_target_raw_pixel_area.side_effect = reads
    fake.flags = []
    fake.EditorPythonScripting.set_keep_python_script_alive.side_effect = fake.flags.append
    return fake


def the_whole_order(monkeypatch, folder, fake):
    monkeypatch.setattr(bodies, "unreal", fake)
    order = bodies.Bodies(folder)
    bodies.Ticks(order).begin()
    tick = fake.register_ticker_callback.call_args[0][0]
    for _ in range(20000):
        if not tick(0.5):
            return order
    raise AssertionError("it never stopped")


@pytest.fixture(scope="module")
def ran(tmp_path_factory):
    with pytest.MonkeyPatch.context() as monkeypatch:
        folder, fake = tmp_path_factory.mktemp("bodies"), engine()
        return the_whole_order(monkeypatch, folder, fake), folder, fake


# ------------------------------------------------------------------------------------------------ the order of the run


def test_every_step_of_the_order_works_on_the_stand_in_and_the_editor_may_close(ran):
    order, folder, fake = ran
    assert [entry for entry in order.steps if entry["result"] != "worked"] == []
    assert order.steps[-1]["step"] == "ended" and fake.flags == [True, False] and not (folder / "crash.txt").exists()


def test_the_textures_are_out_before_a_body_is_changed_or_a_second_character_is_opened(ran):
    order, _, fake = ran
    first = next(number for number, said in enumerate(fake.said) if said.startswith(("drew", "wrote")))
    assert fake.said[first] == "drew ManLean_Face_Basecolor.png" and fake.said[0] == "figure MHC_ManLean"
    assert "constraints" not in fake.said[:first] and "figure MHC_ManAthletic" not in fake.said[:first]
    assert next(number for number, entry in enumerate(order.steps) if entry["step"].startswith("POINT 1")) < 9


def test_the_first_builds_colours_are_drawn_once_more_at_the_very_end(ran):
    """They were the grey checker on 2026-12-30: drawn first, before the skin of that build was calculated."""
    _, _, fake = ran
    drawn = [said for said in fake.said if said.startswith("drew")]
    assert drawn[-1].startswith("drew ManLean_") and drawn[-1].endswith("_colour.png")
    assert drawn.count("drew ManLean_Face_Basecolor.png") == 2 and drawn.count("drew ManHeavy_Face_Basecolor.png") == 1
    last_of_the_others = max(number for number, said in enumerate(drawn) if not said.startswith("drew ManLean_"))
    assert all(said.startswith("drew ManLean_") for said in drawn[last_of_the_others + 1:]) and len(drawn) - last_of_the_others > 2


def test_every_texture_is_in_the_numbers_with_its_size_and_the_way_it_came_out(ran):
    _, folder, _ = ran
    numbers = json.loads((folder / "bodies.json").read_text(encoding="utf-8"))
    files = {entry["file"]: entry for entry in numbers["files"]}
    assert files["T_Normal.png"] | {"twice": None} == {"file": "T_Normal.png", "size": "1024x1024", "way": "its source", "colour": False, "engine": "/MH/T.T_Normal", "twice": None}
    assert all(files[f"{name}_Face_Basecolor.png"]["way"] == "drawn" for name in bodies.BUILDS)
    assert set(numbers["textures"]) == set(bodies.BUILDS)
    assert numbers["textures"]["ManLean"]["Face head_shader_shader"]["values"] == {"Tone": 0.12346, "Tint": [0.1, 0.2, 0.3, 1.0]}


def test_every_build_has_its_files_and_every_picture_is_there(ran):
    _, folder, _ = ran
    for name in bodies.BUILDS:
        assert {path.name for path in (folder / name).iterdir()} == {f"{name}_{part}.fbx" for part in ("Body", "Head", "FullBody")}
    assert (folder / "mannequin" / "SKM_Manny_Simple.fbx").is_file()
    worn = {name: build["worn"] for name, build in json.loads((folder / "bodies.json").read_text(encoding="utf-8"))["builds"].items()}
    assert worn == {name: {"Hair": f"Groom_Hair_{'Woman' if name.startswith('Woman') else 'Man'}"} for name in bodies.BUILDS}
    assert {path.stem for path in (folder / "look").iterdir()} == {"row_front", "row_side", "row_game_8m", "row_game_5m", *(f"head_{name}" for name in bodies.BUILDS)}
    hair = json.loads((folder / "bodies.json").read_text(encoding="utf-8"))["hair"]
    assert (folder / "hair" / "Groom_Hair_Man" / "Cards.fbx").is_file() and hair["Groom_Hair_Man"]["levels"]["0 group 0"]["triangles"] == 4321


def test_each_hair_names_the_head_it_was_made_on_and_each_such_head_is_written_once(ran):
    """The three women's hair hung at the chin until 2026-12-30: made on other heads than the men's, and carried from the men's."""
    _, folder, fake = ran
    hair = json.loads((folder / "bodies.json").read_text(encoding="utf-8"))["hair"]
    assert {groom: here["head"] for groom, here in hair.items()} == {"Groom_Hair_Man": "Head_Legacy02.fbx", "Groom_Hair_Woman": "Head__Legacy01_.fbx"}
    assert sorted(path.name for path in (folder / "hair" / "heads").iterdir()) == ["Head_Legacy02.fbx", "Head__Legacy01_.fbx"]
    assert [said for said in fake.said if said.startswith("wrote Head_")].count("wrote Head_Legacy02.fbx") == 1
    assert not (folder / "hair" / "source_head.fbx").exists() and "source_head" not in SOURCE and "hair_seen" not in SOURCE


def test_hair_whose_binding_names_no_head_stops_the_step(tmp_path, monkeypatch):
    order = the_whole_order(monkeypatch, tmp_path, engine(hair_has_a_head=False))
    failed = [entry for entry in order.steps if entry["result"] != "worked"]
    assert [entry["step"] for entry in failed] == ["the hair as card meshes"]
    assert "names no head it was made on: ['Groom_Hair_Man']" in failed[0]["note"]


# ------------------------------------------------------------------------------------------------ the joints


def test_every_build_gets_its_shape_by_measure_read_back_from_the_plug_in(ran):
    order, folder, fake = ran
    numbers = json.loads((folder / "bodies.json").read_text(encoding="utf-8"))["builds"]
    for name, target in bodies.TARGETS.items():
        here = numbers[name]
        assert here["target"] == dict(zip(bodies.MEASURED, target, strict=True)) and 1 < here["tries"] <= bodies.SHAPE_TRIES
        shares = [here["shape"][title] for title in bodies.SHAPE]
        # What the record says was reached IS what the stand-in's plug-in measures at those values, and it is what stayed set.
        assert [here["reached"][title] for title in bodies.MEASURED] == pytest.approx(measures_of(shares), abs=0.05)
        assert fake.system.shapes[f"MHC_{name}"][-1] == pytest.approx([share * 4.0 - 2.0 for share in shares], abs=1e-3)
        assert len(fake.system.shapes[f"MHC_{name}"]) == here["tries"] + 1
        assert counted(here["reached"].values(), target) <= the_best_of_a_grid(target, 20) + 0.5, here
        assert here["outside"] == [title for title in bodies.MEASURED if abs(here["off"][title]) > bodies.TOLERANCE]
        assert here["measures"]["Height"] == 180.0 and "lengths" not in here
        said = next(entry["note"] for entry in order.steps if entry["step"] == f"{name}: its shape by measure")
        assert all(word in said for word in ("target {'Chest'", "reached {'Chest'", "values {'Masculine/Feminine'", "tries in"))
        assert all(here["joints"][joint]["cm"] >= 0 and "turned" in here["joints"][joint] for joint in bodies.KEY_JOINTS)


def test_a_womans_shape_is_told_with_the_slider_fixed_and_never_searched(ran):
    """The owner, 2026-12-30: "They don't look feminine I guess?" The search had left the three at 0.21, 0.31 and 0.50 of the slider."""
    order, folder, fake = ran
    numbers = json.loads((folder / "bodies.json").read_text(encoding="utf-8"))["builds"]
    assert set(bodies.TOLD) == {name for name in bodies.BUILDS if name.startswith("Woman")} and not set(bodies.TOLD) & set(bodies.TARGETS)
    for name, told in bodies.TOLD.items():
        here = numbers[name]
        # ALL THREE SHAPE VALUES ARE FIXED, Fat too: left free it came out alike for all three, and so did their necks, arms and legs.
        assert set(told) == {*bodies.SHAPE, "Chest", "Underbust", "Waist", "Hip"} and told["Masculine/Feminine"] >= 0.7
        assert here["told"] == {"Height": 180.0, **told} and "tries" not in here and "shape" not in here
        # ONE CALL OF THE BODY TOOL, with the sliders where they were told and every girth pinned: nothing was tried on the way.
        assert fake.system.shapes[f"MHC_{name}"] == [pytest.approx(tuple(told[title] * 4.0 - 2.0 for title in bodies.SHAPE))]
        assert here["taken"] == {**here["told"], **{title: pytest.approx(told[title] * 4.0 - 2.0, abs=0.01) for title in bodies.SHAPE}}
        assert here["kept inside its range"] == [] and {"Neck", "Across Shoulder", "Bicep", "Thigh"} <= set(here["measures"]) - set(here["told"])
        assert [entry["step"] for entry in order.steps if entry["step"].startswith(f"{name}: its shape")] == [f"{name}: its shape as told"]
    # A fighter with a clear waist, hips wider than the chest's under side, and each heavier than the one before.
    lean, athletic, heavy = (bodies.TOLD[name] for name in ("WomanLean", "WomanAthletic", "WomanHeavy"))
    assert all(one["Waist"] < one["Underbust"] < one["Chest"] < one["Hip"] for one in (lean, athletic, heavy))
    assert all(lean[title] < athletic[title] < heavy[title] for title in ("Fat", "Chest", "Underbust", "Waist", "Hip"))
    assert athletic["Muscularity"] > heavy["Muscularity"] > lean["Muscularity"]      # the athletic one is the one "who fights for a living"


def test_a_girth_the_body_tool_cannot_take_is_named(tmp_path, monkeypatch):
    monkeypatch.setitem(bodies.TOLD, "WomanHeavy", {**bodies.TOLD["WomanHeavy"], "Hip": GIRTH_MOST + 20.0})
    order = the_whole_order(monkeypatch, tmp_path, engine())
    assert order.numbers["builds"]["WomanHeavy"]["kept inside its range"] == ["Hip"] and order.numbers["builds"]["WomanHeavy"]["taken"]["Hip"] == GIRTH_MOST
    assert "kept inside its range: ['Hip']" in next(entry["note"] for entry in order.steps if entry["step"] == "WomanHeavy: its shape as told")
    assert order.numbers["builds"]["WomanLean"]["kept inside its range"] == []


def test_what_muscle_changes_is_told_as_a_difference_from_the_base_and_nothing_else_moves():
    """The way that is decided (2026-12-31): thin, normal and heavy are Epic's own people; what is TOLD are the bodies whose differences
    carry muscle and whose heads carry the necks."""
    assert set(bodies.TOLD_PEOPLE) == set(bodies.MUSCLE) == set(bodies.SLIDER_FACES) == {"Man", "Woman"}
    for sex in ("Man", "Woman"):
        told = bodies.told_bodies(sex)
        assert list(told) == [*bodies.FIVE, *(bodies.MORE_BUST if sex == "Woman" else ())] and bodies.FIVE == ("Base", "high", "low", "thin", "heavy")
        base, free = told["Base"], ({"Underbust"} if sex == "Man" else set())
        assert all(set(one) == set(bodies.SLIDER_TITLES) - free for one in told.values())      # a man's underbust is the tool's own
        for end in ("high", "low"):
            change = bodies.MUSCLE[sex][end]
            assert told[end]["Muscularity"] == change["Muscularity"] and told[end]["Masculine/Feminine"] == base["Masculine/Feminine"]
            assert all(told[end][title] == pytest.approx(base[title] + change[title], abs=1e-9) for title in base if title not in ("Muscularity", "Masculine/Feminine"))
        # MUSCLE MAKES EVERY LIMB AND THE CHEST LARGER and the body a little leaner; little muscle the other way round.
        limbs = ("Chest", "Neck", "Bicep", "Elbow", "Forearm", "Wrist", "Hand Circumference", "Thigh", "Knee", "Calf")
        assert all(told["low"][title] < base[title] < told["high"][title] for title in limbs)
        assert told["high"]["Fat"] < base["Fat"] < told["low"]["Fat"] and told["low"]["Muscularity"] < base["Muscularity"] < told["high"]["Muscularity"]
        assert all(told["thin"][title] < base[title] < told["heavy"][title] for title in ("Chest", "Waist", "High Hip", "Hip", "Bicep", "Thigh", "Calf"))
        assert all(0.0 <= one[title] <= 1.0 for one in told.values() for title in bodies.SHAPE)
    women = bodies.told_bodies("Woman")
    for name, (of, more) in bodies.MORE_BUST.items():
        assert {title for title in women[name] if women[name][title] != women[of][title]} == {"Chest"} and women[name]["Chest"] == pytest.approx(women[of]["Chest"] + more)
    # A MAN'S HIPS ARE NARROWER (the owner, 2026-12-31): told, his hip is a smaller share over his waist than hers.
    men = bodies.told_bodies("Man")
    assert men["Base"]["Hip"] / men["Base"]["Waist"] < women["Base"]["Hip"] / women["Base"]["Waist"]


def the_sliders_parts(monkeypatch, folder, fake, sex="", archetype=None, faces=()):
    """Runs `--shapes S` on the stand-in. Epic's people lie beside the results as numbers, as `main` writes them: each file's points
    are its own number in every place, so that a test can tell whose points the tool was handed."""
    import array

    monkeypatch.setattr(bodies, "unreal", fake)
    monkeypatch.setenv(bodies.ENGINE, "C:/Engine")
    fake.system.archetype = [(float(point), point + 0.25, point + 0.5) for point in range(500)]
    (folder / bodies.POINTS).mkdir(parents=True)
    files = {"archetype": archetype or [value for point in fake.system.archetype for value in point],
             **{bodies.epic_file(one, shape): [number + 1.0, -(number + 1.0), 0.5] * 40
                for number, (one, shape) in enumerate((one, shape) for one in bodies.SLIDER_FACES for shape in bodies.EPIC_PEOPLE)}}
    for name, numbers in files.items():
        (folder / bodies.POINTS / f"{name}.bin").write_bytes(array.array("f", numbers).tobytes())
    order = bodies.Bodies(folder, shapes=("S",), sex=sex, faces=faces)
    bodies.Ticks(order).begin()
    tick = fake.register_ticker_callback.call_args[0][0]
    while tick(0.5):
        pass
    return order, files


def test_the_shapes_called_s_are_epics_own_people_and_the_told_bodies_with_every_face_of_their_sex(tmp_path, monkeypatch):
    import character_look_lists as look_lists

    fake = engine()
    order, files = the_sliders_parts(monkeypatch, tmp_path, fake)
    assert [entry for entry in order.steps if entry["result"] != "worked"] == [] and order.steps[-1]["step"] == "ended"
    # THE FACES ARE THE ONES A CHARACTER'S LOOK HOLDS (`CataclysmCharacterLook.cpp`), three of each sex, each one of Epic's presets.
    # EVERY FACE OF THE LOOK'S LISTS IS ONE OF EPIC'S PEOPLE, none twice; the six that stood first are the ones a whole run makes.
    assert sorted(bodies.FACES) == sorted([*look_lists.names("MensFaces"), *look_lists.names("WomensFaces")]) and len(set(bodies.FACES.values())) == 29
    assert list(bodies.FACES)[:6] == list(bodies.FIRST_FACES) and len(set(bodies.FIRST_FACES.values())) == 6
    assert bodies.SLIDER_FACES == {"Man": "ManB", "Woman": "WomanB"} and all(bodies.sex_of(face) == sex for sex, face in bodies.SLIDER_FACES.items())
    plan = bodies.slider_plan()
    assert [key for key, _, _ in plan] == ["ManB", "ManB_Epic", "ManA", "ManC", "WomanB", "WomanB_bust", "WomanB_Epic", "WomanA", "WomanC"]
    wanted = {face: [] for face in bodies.FIRST_FACES}
    for _, face, shapes in plan:
        wanted[face] += shapes
    # EVERY FACE HAS A HEAD ON EACH OF THE FIVE TOLD BODIES (thirty heads); only the sex's own face carries Epic's people and the bust.
    assert all(wanted[face][:5] == list(bodies.FIVE) for face in bodies.FIRST_FACES) and sum(len(shapes) for shapes in wanted.values()) == 30 + 3 + 3 + 2
    assert wanted["ManB"][5:] == list(bodies.EPIC_PEOPLE) and wanted["WomanB"][5:] == [*bodies.MORE_BUST, *bodies.EPIC_PEOPLE] and wanted["ManA"][5:] == []
    assert sorted(path.name for path in (tmp_path / "parts").iterdir()) == sorted(bodies.FIRST_FACES)
    for face, shapes in wanted.items():
        assert {path.name for path in (tmp_path / "parts" / face).iterdir()} == {f"{shape}_{part}.fbx" for shape in shapes for part in ("Body", "Head")}
        told = bodies.told_bodies(bodies.sex_of(face))
        for shape in shapes:
            here = order.numbers["builds"][f"{face}_{shape}"]
            if shape in bodies.EPIC_PEOPLE:
                assert here["fitted onto"] == bodies.epic_file(bodies.sex_of(face), shape) and here["points"] == 40 and here["joints"] == 342 and "Waist" in here["measures"]
            else:
                assert here["told"] == pytest.approx({"Height": bodies.HEIGHT, **told[shape]}, abs=1e-4) and here["kept inside its range"] == []
    # ONE CHARACTER CARRIES ITS SHAPES ONE AFTER ANOTHER, each told once, and wears its face's preset.
    for key, face, shapes in plan:
        assert order.numbers["builds"][key]["face"] == bodies.FACES[face]
        if shapes[0] not in bodies.EPIC_PEOPLE:
            told = bodies.told_bodies(bodies.sex_of(face))
            assert fake.system.shapes[f"MHC_{key}"] == [pytest.approx(tuple(told[shape][title] * 4.0 - 2.0 for title in bodies.SHAPE)) for shape in shapes]
    # EPIC'S PEOPLE: the tool is handed the file's own points in the ENGINE'S axes (found by the archetype: y and z change places),
    # with the file's joints, as a body that stands in a pose; six fittings, three a sex, on the character made for them.
    assert order.numbers["axes"] == {"order": [0, 2, 1], "signs": [1, 1, 1], "cm off": 0.0, "points": 500}
    assert [who for who, _, _, _ in fake.system.fitted] == ["MHC_ManB_Epic"] * 3 + ["MHC_WomanB_Epic"] * 3
    for (_, points, turns, how), (sex, shape) in zip(fake.system.fitted, ((sex, shape) for sex in bodies.SLIDER_FACES for shape in bodies.EPIC_PEOPLE), strict=True):
        x, y, z = files[bodies.epic_file(sex, shape)][:3]
        assert points == [(x, z, y)] * 40 and turns == 342 and how == {"target_is_in_a_pose": True, "estimate_joints_from_mesh": False}
    assert fake.system.get_joints_for_body_conforming_from_dna.call_args_list[0].args == (str(pathlib.Path("C:/Engine") / bodies.EPIC_BODIES / "m_tal_unw.dna"),)
    assert {name: bodies.epic_file("Woman", name) for name in bodies.EPIC_PEOPLE} == {"Epic_thin": "f_tal_unw", "Epic_normal": "f_tal_nrw", "Epic_heavy": "f_tal_ovw"}
    # NO FIGURE, NO SKIN, NO HAIR, NO PICTURE: a character's own meshes are what the body tool changes and what is written.
    assert not [said for said in fake.said if said.startswith(("figure", "drew"))]
    assert len([said for said in fake.said if said.startswith("wrote")]) == 2 * 38 and fake.system.remove_object_to_edit.call_count == len(plan)
    asked = fake.MetaHumanCharacterExportBlueprintLibrary.export_geometry.call_args[0][1].set_editor_property.call_args_list
    assert {call.args for call in asked} == {("body_skeletal_mesh", True), ("head_skeletal_mesh", True), ("full_body_skeletal_mesh", False), ("overwrite_existing_assets", True)}


def test_one_sex_of_the_sliders_again_leaves_the_other_sexs_numbers(tmp_path, monkeypatch):
    (tmp_path / "bodies.json").write_text(json.dumps({"builds": {"WomanB_Base": {"told": {"Hip": 101.92}}, "ManB_Base": {"told": "old"}},
                                                      "ranges": {"WomanB": {"Hip": [60.0, 160.0]}}}), encoding="utf-8")
    order, _ = the_sliders_parts(monkeypatch, tmp_path, engine(), sex="Man")
    assert [key for key, _, _ in bodies.slider_plan("Man")] == ["ManB", "ManB_Epic", "ManA", "ManC"] and order.steps[-1]["step"] == "ended"
    assert sorted(path.name for path in (tmp_path / "parts").iterdir()) == ["ManA", "ManB", "ManC"]
    written = json.loads((tmp_path / "bodies.json").read_text(encoding="utf-8"))
    assert written["builds"]["WomanB_Base"] == {"told": {"Hip": 101.92}} and written["ranges"]["WomanB"] == {"Hip": [60.0, 160.0]}
    assert written["builds"]["ManB_Base"]["told"]["Hip"] == 94.32 and "ManB_Epic_heavy" in written["builds"] and "WomanB_Epic_heavy" not in written["builds"]


@pytest.mark.parametrize("fault", ["the axes cannot be found", "another number of points", "the tool does not fit"])
def test_a_fitting_that_cannot_be_trusted_stops_its_step_and_writes_no_file_of_it(tmp_path, monkeypatch, fault):
    fake = engine()
    fake.system.fits = fault != "the tool does not fit"
    archetype = {"the axes cannot be found": [float(number % 7) * (number % 5) for number in range(1500)], "another number of points": [1.0] * 30}.get(fault)
    order, _ = the_sliders_parts(monkeypatch, tmp_path, fake, sex="Man", archetype=archetype)
    failed = {entry["step"]: entry["note"] for entry in order.steps if entry["result"] != "worked"}
    assert list(failed) == [f"ManB_{shape}: Epic's own person, the tool's body fitted onto it" for shape in bodies.EPIC_PEOPLE]
    words = {"the axes cannot be found": "no order of the axes", "another number of points": "the archetype read outside has 10 points, the tool's 500",
             "the tool does not fit": "did not fit its body onto m_tal_unw"}[fault]
    assert words in failed["ManB_Epic_thin: Epic's own person, the tool's body fitted onto it"]
    # NO FILE OF A FITTING THAT FAILED, and the told bodies of every face are there all the same: the run goes on.
    assert not list((tmp_path / "parts" / "ManB").glob("Epic_*")) and len(list((tmp_path / "parts").glob("*/*.fbx"))) == 30 and order.steps[-1]["step"] == "ended"


def a_dna(path: pathlib.Path, places, normals=None):
    """A file as Epic's body files hold a mesh: some bytes, then x, y and z of every point, each row led by the count, big-endian; and
    the normals after them the same way."""
    import struct

    def rows(points):
        return b"".join(struct.pack(f">I{len(points)}f", len(points), *(point[axis] for point in points)) for axis in range(3))

    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b"DNA\x00\x01" + rows(places) + b"\x07" + rows(normals or [(0.0, 0.0, 1.0)] * len(places)))


def test_epics_people_are_read_as_numbers_the_places_and_not_the_normals(tmp_path):
    places = [(number * 0.01, -number * 0.02, 100.0 + number * 0.005) for number in range(9000)]
    a_dna(tmp_path / "one.dna", places)
    read = bodies.points_of_dna(tmp_path / "one.dna")
    assert read.shape == (9000, 3) and read.dtype.str == "<f4" and read[1234].tolist() == pytest.approx(places[1234], rel=1e-6)
    (tmp_path / "none.dna").write_bytes(b"DNA" * 4000)
    with pytest.raises(ValueError, match="no mesh"):
        bodies.points_of_dna(tmp_path / "none.dna")


def test_the_faces_named_are_made_alone_each_on_the_five_told_bodies(tmp_path, monkeypatch):
    # THE OTHER 23 OF EPIC'S 29 READY-MADE PEOPLE: no face twice, no preset twice, sixteen men and thirteen women in all.
    assert len(bodies.MORE_FACES) == 23 and not set(bodies.MORE_FACES) & set(bodies.FIRST_FACES) and len(set(bodies.FACES.values())) == 29
    assert [sum(bodies.sex_of(face) == sex for face in bodies.FACES) for sex in bodies.SLIDER_FACES] == [16, 13]
    assert bodies.slider_plan(faces=("ManE", "WomanJ")) == [("ManE", "ManE", bodies.FIVE), ("WomanJ", "WomanJ", bodies.FIVE)]
    fake = engine()
    order, _ = the_sliders_parts(monkeypatch, tmp_path, fake, faces=("ManE", "WomanJ"))
    assert [entry for entry in order.steps if entry["result"] != "worked"] == [] and order.steps[-1]["step"] == "ended"
    assert sorted(path.name for path in (tmp_path / "parts").iterdir()) == ["ManE", "WomanJ"]
    for face, preset in (("ManE", "Bo"), ("WomanJ", "Sook-ja")):
        assert {path.name for path in (tmp_path / "parts" / face).iterdir()} == {f"{shape}_{part}.fbx" for shape in bodies.FIVE for part in ("Body", "Head")}
        assert order.numbers["builds"][face]["face"] == preset
        told = bodies.told_bodies(bodies.sex_of(face))
        assert fake.system.shapes[f"MHC_{face}"] == [pytest.approx(tuple(told[shape][title] * 4.0 - 2.0 for title in bodies.SHAPE)) for shape in bodies.FIVE]
    # NONE OF EPIC'S OWN PEOPLE AND NO BODY OF THE SEX'S OWN FACE: the bodies stand, only heads are added.
    assert fake.system.fitted == [] and fake.system.remove_object_to_edit.call_count == 2


def test_the_command_for_faces_touches_only_their_parts_and_sums_nothing(tmp_path, monkeypatch):
    import subprocess
    import types

    import player_slider_ends

    an_engine(tmp_path, monkeypatch)
    out, started = tmp_path / "out", []
    monkeypatch.setattr(subprocess, "run", lambda line, **more: started.append(more["env"]) or types.SimpleNamespace(returncode=0))
    monkeypatch.setattr(player_slider_ends, "main", lambda arguments: pytest.fail("the ends are not summed for a portion of the faces"))
    kept = [out / "shapes" / "parts" / "ManB" / "Base_Body.fbx", out / "shapes" / "parts" / "ManD" / "Base_Head.fbx", out / "shapes" / "Man_ends.npz", out / "shapes" / "bodies.json"]
    stale = [out / "shapes" / "parts" / "ManE" / "Base_Body.fbx", out / "shapes" / "parts" / "WomanJ" / "heavy_Head.fbx", out / "shapes" / "steps.txt"]
    for path in kept + stale:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b"x")
    line = ["--project", str(a_project(tmp_path)), "--folder", str(out), "--shapes", "S"]
    assert bodies.main([*line, "--faces", "ManE,WomanJ"]) == 1      # the stand-in recorded no step
    assert [path.exists() for path in kept] == [True] * len(kept) and [path.exists() for path in stale] == [False] * len(stale)
    assert started[0][bodies.ONLY_FACES] == "ManE,WomanJ" and started[0][bodies.SHAPES] == "S" and not (out / "shapes" / bodies.POINTS).exists()
    # A NAME THAT IS NO FACE, A FACE TWICE, OR WITH --sex: refused before the editor starts.
    for wrong in (["--faces", "ManQ"], ["--faces", "ManE,ManE"], ["--faces", "ManE", "--sex", "Man"]):
        assert bodies.main([*line, *wrong]) == 2
    assert bodies.main([*line[:4], "--faces", "ManE"]) == 2 and len(started) == 1


def test_the_skins_of_some_faces_leave_every_other_faces_pictures(tmp_path, monkeypatch):
    import subprocess
    import types

    an_engine(tmp_path, monkeypatch)
    out, started = tmp_path / "out", []
    monkeypatch.setattr(subprocess, "run", lambda line, **more: started.append(more["env"]) or types.SimpleNamespace(returncode=0))
    looks = out / "looks"
    kept = [looks / "skins" / "ManD_Tone1_Basecolor.png", looks / "textures" / "ManD_Face_Normal.png", looks / "skins.json", looks / "faces.json",
            looks / "paint" / "Hair_S_Updo.png"]
    stale = [looks / "skins" / "ManE_Tone1_Basecolor.png", looks / "textures" / "ManE_Face_Normal.png", looks / "steps.txt"]
    for path in kept + stale:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b"{}")
    line = ["--project", str(a_project(tmp_path)), "--folder", str(out)]
    # 29 FACES ARE MORE THAN ONE RUN OF THE EDITOR HOLDS: a run of some faces takes away their own pictures and tones, and no other's.
    assert bodies.main([*line, "--looks", "skins", "--faces", "ManE"]) == 1      # the stand-in recorded no step
    assert [path.exists() for path in kept] == [True] * len(kept) and [path.exists() for path in stale] == [False] * len(stale)
    assert started[0][bodies.LOOKS] == "skins" and started[0][bodies.ONLY_FACES] == "ManE"
    # ONLY THE SKINS ARE MADE FACE BY FACE: the other looks of `--looks` take no faces.
    assert bodies.main([*line, "--looks", "hair", "--faces", "ManE"]) == 2 and bodies.main([*line, "--faces", "ManE"]) == 2 and len(started) == 1
    # A FACE THAT CAME AFTER THE SIX HAS NO BUILD, so its head's own pictures are written before its tones; the six have a build each.
    assert set(bodies.FIRST_FACES) | set(bodies.MORE_FACES) == set(bodies.FACES) and bodies.EPICS_OWN == ("/MetaHumanCharacter/", "/MetaHumanCrowd/")


def an_engine(tmp_path, monkeypatch, without=()):
    """A folder that stands for the engine's root, with Epic's people of the plug-in in it as far as `without` leaves them."""
    root = tmp_path / "engine"
    monkeypatch.setattr(unreal_build, "ENGINE_ROOT", root)
    for number, name in enumerate(["archetype", *(bodies.epic_file(sex, shape) for sex in bodies.SLIDER_FACES for shape in bodies.EPIC_PEOPLE)]):
        if name not in without:
            a_dna(root / (bodies.ARCHETYPE if name == "archetype" else f"{bodies.EPIC_BODIES}/{name}.dna"), [(float(number), 2.0, 3.0)] * 8000)
    return root


def test_a_run_of_the_sliders_takes_away_only_its_own_old_files_and_hands_the_editor_epics_people(tmp_path, monkeypatch, capsys):
    import subprocess

    import numpy as np
    import player_slider_ends

    root, out, started = an_engine(tmp_path, monkeypatch), tmp_path / "out", []

    def editor(line, **more):
        started.append(more["env"])
        handed = pathlib.Path(more["env"][bodies.FOLDER]) / bodies.POINTS
        started.append({path.stem: np.fromfile(path, "<f4").reshape(-1, 3)[0].tolist() for path in handed.iterdir()})
        return types.SimpleNamespace(returncode=0)

    monkeypatch.setattr(subprocess, "run", editor)
    kept = [out / "bodies.json", out / "WomanLean" / "WomanLean_Body.fbx", out / "shapes" / "sheets" / "Woman.fbx", out / "shapes" / "Woman_Middle" / "Woman_Middle_Body.fbx",
            out / "shapes" / "parts" / "WomanB" / "Base_Body.fbx", out / "shapes" / "Woman_ends.npz"]
    stale = [out / "shapes" / "parts" / "ManB" / "Base_Body.fbx", out / "shapes" / "parts" / "ManC" / "heavy_Head.fbx", out / "shapes" / "Man_ends.npz",
             out / "shapes" / "Man_ends_skull_of_each_end.npz", out / "shapes" / "steps.txt"]
    for path in kept + stale:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b"x")
    assert bodies.main(["--project", str(a_project(tmp_path)), "--folder", str(out), "--shapes", "S", "--sex", "Man"]) == 1      # the stand-in recorded no step
    assert [path.exists() for path in kept] == [True] * len(kept) and [path.exists() for path in stale] == [False] * len(stale)
    world, handed = started
    assert world[bodies.SHAPES] == "S" and world[bodies.SEX] == "Man" and pathlib.Path(world[bodies.FOLDER]) == out / "shapes" and world[bodies.ENGINE] == str(root)
    # THE MAN'S THREE AND THE ARCHETYPE, read out of the engine's own folder: nothing of them is in the repository.
    assert handed == {"archetype": [0.0, 2.0, 3.0], "m_tal_unw": [1.0, 2.0, 3.0], "m_tal_nrw": [2.0, 2.0, 3.0], "m_tal_ovw": [3.0, 2.0, 3.0]}
    capsys.readouterr()
    # WHEN THE EDITOR'S RUN ENDED AS IT SHOULD, the ends are worked out of the parts at once, and the numbers of Epic's people are gone.
    summed = []
    monkeypatch.setattr(player_slider_ends, "main", lambda arguments: summed.append(arguments) or 0)

    def ended(line, **more):
        (pathlib.Path(more["env"][bodies.FOLDER]) / "steps.json").write_text(json.dumps([{"step": "ended", "result": "worked", "note": ""}]), encoding="utf-8")
        (pathlib.Path(more["env"][bodies.FOLDER]) / "steps.txt").write_text("1. ended: WORKED\n", encoding="utf-8")
        return types.SimpleNamespace(returncode=0)

    monkeypatch.setattr(subprocess, "run", ended)
    assert bodies.main(["--project", str(a_project(tmp_path / "again")), "--folder", str(out), "--shapes", "S"]) == 0
    assert summed == [[str(out / "shapes"), "Man", "Woman"]] and not (out / "shapes" / bodies.POINTS).exists()


@pytest.mark.parametrize(("arguments", "words"), [(["--shapes", "A,B"], "REFUSED: --shapes takes S"), (["--shapes", "N"], "REFUSED: --shapes takes S"),
                                                  (["--sex", "Man"], "REFUSED: --sex"), (["--shapes", "S"], "REFUSED: this engine has no")])
def test_the_sliders_are_refused_before_anything_starts(tmp_path, monkeypatch, capsys, arguments, words):
    import subprocess

    monkeypatch.setattr(subprocess, "run", lambda *_, **__: pytest.fail("the editor was started"))
    an_engine(tmp_path, monkeypatch, without=("f_tal_ovw",))
    out = tmp_path / "out"
    assert bodies.main(["--project", str(a_project(tmp_path)), "--folder", str(out), *arguments]) == 2
    said = capsys.readouterr().out
    assert words in said and not out.exists() and ("f_tal_ovw.dna" in said) == (arguments == ["--shapes", "S"])


def test_the_tables_of_told_people_that_the_way_replaced_are_gone():
    """The ten told ends, the trial with the main sliders alone, the six told whole and their limbs: nothing reads them any more."""
    assert not [name for name in ("SLIDERS", "NATURAL", "WHOLE", "LIMBS", "AS_FOUND", "slider_of", "slider_keys", "build_of") if hasattr(bodies, name)]
    assert bodies.LETTERS == ("S",) and "shapes_natural" not in SOURCE


@pytest.mark.parametrize("name", list(bodies.TARGETS))
def test_the_search_finds_what_a_fine_grid_finds_from_a_far_start(name):
    target = bodies.TARGETS[name]
    (values, reached, tries), tried = searched(target, (0.5, 0.5, 0.5))
    assert counted(reached, target) <= the_best_of_a_grid(target) * 1.02 + 0.3
    assert reached == measures_of(values) and tries == len(tried) <= bodies.SHAPE_TRIES
    assert all(0.0 <= value <= 1.0 for values in tried for value in values)


def test_the_search_stays_inside_the_range_when_the_measures_lie_beyond_it():
    (values, reached, _), tried = searched([value + 60.0 for value in measures_of((0.1, 1.0, 1.0))], (0.2, 0.6, 0.6))
    assert values[1:] == pytest.approx((1.0, 1.0), abs=0.02) and all(0.0 <= value <= 1.0 for values in tried for value in values)
    assert counted(reached, measures_of((0.1, 1.0, 1.0))) < counted(measures_of((0.2, 0.6, 0.6)), measures_of((0.1, 1.0, 1.0)))


def test_the_search_tries_the_start_and_nothing_more_when_its_time_is_over():
    (values, reached, tries), tried = searched(bodies.TARGETS["ManHeavy"], (0.3, 0.3, 0.3), go_on=lambda: False)
    assert (values, tries, tried) == ((0.3, 0.3, 0.3), 1, [(0.3, 0.3, 0.3)]) and reached == measures_of((0.3, 0.3, 0.3))
    asked = []
    (_, _, tries), tried = searched(bodies.TARGETS["ManHeavy"], (0.3, 0.3, 0.3), go_on=lambda: asked.append(1) or len(asked) < 3)
    assert 1 < tries == len(tried) < bodies.SHAPE_TRIES


def test_the_searches_of_all_six_share_one_minute(tmp_path, monkeypatch):
    """With no time at all every build keeps the values its search starts from, and the run still ends with its files."""
    assert bodies.SHAPE_SECONDS == 60.0
    monkeypatch.setattr(bodies, "SHAPE_SECONDS", 0.0)
    order = the_whole_order(monkeypatch, tmp_path, engine())
    for name in bodies.TARGETS:
        here = order.numbers["builds"][name]
        assert here["tries"] == 1 and list(here["shape"].values()) == pytest.approx(bodies.BUILDS[name][1:]), name
    assert order.steps[-1]["step"] == "ended" and order.shape_took >= 0.0


def test_the_skin_is_less_red_than_on_the_first_sheet():
    assert bodies.SKIN == (0.35, 0.30)
    source = (REPO_ROOT / "tools" / "metahuman_bodies.py").read_text(encoding="utf-8")
    assert "tone.u, tone.v = SKIN" in source


def test_no_build_wears_make_up(ran):
    _, _, fake = ran
    calls = fake.system.commit_makeup_settings.call_args_list
    assert [call.args[0].title for call in calls] == [f"MHC_{name}" for name in bodies.BUILDS]
    for call in calls:
        settings = call.args[1]
        assert settings.foundation.apply_foundation is False
        assert settings.eyes.type is fake.MetaHumanCharacterEyeMakeupType.NONE and settings.blush.type is fake.MetaHumanCharacterBlushMakeupType.NONE
        assert settings.lips.type is fake.MetaHumanCharacterLipsMakeupType.NONE


def test_the_mannequins_whole_rest_pose_is_written_for_blender(ran):
    _, folder, _ = ran
    mannequin = json.loads((folder / "bodies.json").read_text(encoding="utf-8"))["mannequin"]
    assert set(mannequin["rest"]) == set(joints_of(MANNEQUIN, 60.0)) and "root" in mannequin["rest"] and "root" not in mannequin["joints"]
    assert mannequin["rest"]["hand_l"] == {"parent": "lowerarm_l", "at": [round(v, 4) for v in joints_of(MANNEQUIN, 60.0)["hand_l"]], "turned": [0.0, 0.6, 0.0, 0.8]}


def test_the_equations_are_solved_and_a_constraint_that_moves_nothing_stays():
    assert bodies.solve([[0.0, 2.0], [4.0, 1.0]], [6.0, 11.0]) == pytest.approx([2.0, 3.0])
    step = bodies.next_step([[2.0, 0.0], [0.0, 0.0]], [6.0, 1.0], damping=1e-6)
    assert step == pytest.approx([-3.0, 0.0], abs=1e-3)


def test_turned_keeps_our_lengths_and_takes_their_directions():
    ours = {"a": (0.0, 0.0, 0.0), "b": (3.0, 0.0, 0.0), "c": (3.0, 4.0, 0.0)}
    theirs = {"a": (1.0, 0.0, 0.0), "b": (1.0, 0.0, 5.0), "c": (1.0, 0.0, 7.0)}
    assert bodies.turned(ours, theirs, {"b": "a", "c": "b", "a": "root"}) == {"a": (0.0, 0.0, 0.0), "b": (0.0, 0.0, 3.0), "c": (0.0, 0.0, 7.0)}


def test_a_constraint_the_plug_in_does_not_have_stops_the_step_with_the_real_names(tmp_path):
    order = bodies.Bodies(tmp_path)
    order.characters, order.sub = {"x": None}, MagicMock()
    order.sub.get_body_constraints.return_value = [types.SimpleNamespace(name="Height")]
    with pytest.raises(RuntimeError, match="Arm.*Height"):
        order.constrain("x", {"Arm": 1.0})
    order.sub.set_body_constraints.assert_not_called()


# ------------------------------------------------------------------------------------------------ the six


def test_the_six_builds_are_the_ordered_ones_and_wear_six_faces():
    """The table of the coordinating session, 2026-12-30: chest, waist, hip, upper arm, neck, thigh, across the shoulders."""
    assert bodies.MEASURED == ("Chest", "Waist", "Hip", "Bicep", "Neck", "Thigh", "Across Shoulder") and bodies.DOUBLE == ("Waist", "Bicep")
    assert bodies.TARGETS == {"ManLean": (94, 76, 93, 32, 38, 54, 37), "ManAthletic": (106, 81, 101, 36, 41, 59, 39), "ManHeavy": (122, 105, 115, 42, 44, 68, 42)}
    assert list(bodies.BUILDS) == [*bodies.TARGETS, *bodies.TOLD] and bodies.TOLERANCE == 3.0
    assert all(len(bodies.BUILDS[name]) == (4 if name in bodies.TARGETS else 1) for name in bodies.BUILDS)      # a told shape has no search to start
    faces = [values[0] for values in bodies.BUILDS.values()]
    assert len(set(faces)) == 6 and "Vivian" not in faces      # she wears eye shadow and a stud in the nose
    assert bodies.BUILDS["WomanHeavy"][0] == "Tuya"            # Grace looked too old, the coordinating session on 2026-12-30
    assert all(0.0 <= share <= 1.0 for values in bodies.BUILDS.values() for share in values[1:])
    assert not [name for name, worn in bodies.HAIR.items() if name.startswith("Woman") and {"Beard", "Mustache"} & set(worn)]


def test_every_face_and_every_hair_is_in_this_engine():
    if not PLUGIN.is_dir():
        pytest.skip(f"no MetaHuman content at {PLUGIN}")
    assert not [values[0] for values in bodies.BUILDS.values() if not (PLUGIN / "Presets" / f"{values[0]}.uasset").is_file()]
    for slot, wish in {pair for worn in bodies.HAIR.values() for pair in worn.items()}:
        assert (PLUGIN / "Grooms/Bindings" / bodies.SLOTS[slot] / f"{wish}.uasset").is_file(), wish
        folder = PLUGIN / "Grooms/GroomAssets" / bodies.SLOTS[slot] / wish.removeprefix("WI_")
        # A buzz cut is paint on the scalp and nothing else; every other hair has cards.
        assert list(folder.glob("*CardsMesh*")) or wish == "WI_Hair_S_BuzzCut", wish
        # EVERY HAIRSTYLE HAS A PICTURE FOR THE SCALP UNDER IT: without one, the sky shows between the cards (`Hair_S_SlickBack`, 2026-12-30).
        assert slot != "Hair" or list(folder.glob("*_baked.uasset")), wish
    assert len({worn["Hair"] for worn in bodies.HAIR.values()}) == 6          # nobody shares a hairstyle


# ------------------------------------------------------------------------------------------------ what it never does, and its end


def test_it_never_signs_in_never_uses_the_net_and_never_saves():
    code = re.sub(r'"""(?:.|\n)*?"""', "", SOURCE)
    for call in ("request_auto_rigging", "request_texture_sources", "login", "sign_in(", "save_asset(", "save_loaded_asset(", "save_directory(",
                 "save_packages(", "save_dirty_packages(", "save_current_level(", "urlopen(", "requests."):
        assert call not in code, call


def test_the_bodies_folder_of_the_game_is_kept_out_of_git():
    assert third_party_content.is_third_party(pathlib.Path("PlayerBodies/ManLean/SKM_ManLean.uasset"))


def a_project(tmp_path, built=True):
    project = tmp_path / "game" / "Cataclysm.uproject"
    (project.parent / "Binaries" / "Win64").mkdir(parents=True)
    if built:
        (project.parent / "Binaries" / "Win64" / "UnrealEditor-Cataclysm.dll").write_bytes(b"")
    return project


@pytest.mark.parametrize("reason", ["inside a git repository", "no built editor module", "exists already"])
def test_it_refuses_before_it_writes_or_starts_anything(tmp_path, capsys, monkeypatch, reason):
    import subprocess

    monkeypatch.setattr(subprocess, "run", lambda *_, **__: pytest.fail("the editor was started"))
    project, out = a_project(tmp_path, built=reason != "no built editor module"), tmp_path / "out"
    if reason == "inside a git repository":
        (tmp_path / ".git").mkdir()
    if reason == "exists already":
        (project.parent / "Content" / bodies.OWN).mkdir(parents=True)
    assert bodies.main(["--project", str(project), "--folder", str(out)]) == 2
    assert reason in capsys.readouterr().out and not out.exists()


def test_the_editor_is_started_with_the_plug_ins_and_without_a_time_limit(tmp_path):
    line = bodies.command(tmp_path / "Cataclysm.uproject", tmp_path, unreal_build.EDITOR_CMD, unreal_build.MCP_SERVER_OFF)
    assert f"-EnablePlugins={','.join(bodies.PLUGINS)}" in line and "-RenderOffscreen" in line and "-unattended" in line
    assert not [part for part in line if part.startswith("-run=")]      # a commandlet has no windows, and export_geometry needs them
    assert "timeout=" not in SOURCE.split("def main(")[1]


def test_the_run_ends_itself_within_eight_minutes(tmp_path, monkeypatch):
    fake = engine()
    monkeypatch.setattr(bodies, "unreal", fake)
    order = bodies.Bodies(tmp_path)

    def forever():
        while True:
            yield

    monkeypatch.setattr(order, "run", forever)
    ticks = bodies.Ticks(order, 100.0)
    ticks.begin()
    assert ticks.tick(0.1) is True
    ticks.began -= 101.0
    assert ticks.tick(0.1) is False
    assert fake.flags == [True, False] and order.steps[-1]["step"] == "THE TIME WAS UP"
    assert bodies.SOFT_LIMIT < bodies.HARD_LIMIT <= 480


@pytest.mark.parametrize("error", [ValueError("broken"), SystemExit(3)])
def test_the_editor_may_close_when_the_order_itself_breaks(tmp_path, monkeypatch, error):
    fake = engine()
    monkeypatch.setattr(bodies, "unreal", fake)
    order = bodies.Bodies(tmp_path)

    def breaks():
        yield
        raise error

    monkeypatch.setattr(order, "run", breaks)
    ticks = bodies.Ticks(order)
    ticks.begin()
    assert [ticks.tick(0.1), ticks.tick(0.1)] == [True, False]
    assert fake.flags == [True, False] and type(error).__name__ in (tmp_path / "crash.txt").read_text(encoding="utf-8")


def test_a_watchdog_that_needs_no_tick_is_set_before_the_run_begins(tmp_path, monkeypatch):
    calls = []
    monkeypatch.setenv(bodies.FOLDER, str(tmp_path))
    monkeypatch.setattr(bodies.faulthandler, "dump_traceback_later", lambda seconds, **more: calls.append((seconds, more["exit"])))
    monkeypatch.setattr(bodies, "Ticks", lambda _: types.SimpleNamespace(begin=lambda: calls.append("begun")))
    bodies.in_the_editor()
    bodies.in_the_editor.kept.close()
    assert calls == [(bodies.HARD_LIMIT, True), "begun"]


# ------------------------------------------------------------------------------------------------ after the editor


def test_the_finished_files_are_compared_and_a_turned_colour_is_laid_right(tmp_path):
    from PIL import Image

    place = tmp_path / "textures"
    place.mkdir()
    raw = Image.new("RGB", (256, 256))
    raw.putdata([(x, y, 40) for y in range(256) for x in range(256)])
    raw.save(place / "raw.png")
    raw.save(place / "check_raw.png")
    raw.transpose(Image.Transpose.ROTATE_90).save(place / "ManLean_head_colour.png")
    (tmp_path / "bodies.json").write_text(json.dumps({
        "files": [{"file": "raw.png", "twice": "check_raw.png", "colour": True}],
        "textures": {"ManLean": {"Face head_shader_shader": {"textures": {"Basecolor": "raw.png"}}}}}), encoding="utf-8")
    said = bodies.compared(tmp_path)
    assert "drawn against its source: 0.0" in said[0] and "ROTATE_270" in said[1]
    assert not (place / "check_raw.png").exists()
    with Image.open(place / "ManLean_head_colour.png") as right:
        assert right.convert("RGB").getpixel((200, 10)) == (200, 10, 40)


def test_a_second_run_takes_away_its_own_old_files_and_nobody_elses(tmp_path, monkeypatch, capsys):
    import subprocess

    monkeypatch.setattr(subprocess, "run", lambda *_, **__: types.SimpleNamespace(returncode=0))
    out = tmp_path / "out"
    ours = [out / "ManLean" / "old.fbx", out / "look" / "old.png", out / "hair" / "Groom" / "old.fbx", out / "hair" / "heads" / "Head.fbx"]
    theirs = [out / "blender" / "work.fbx", out / "blender" / "work.png", out / "turn.log"]
    for path in ours + theirs:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b"x")
    assert bodies.main(["--project", str(a_project(tmp_path)), "--folder", str(out)]) == 1
    assert "NO STEP WAS RECORDED" in capsys.readouterr().out
    assert [path.exists() for path in ours] == [False] * 4 and [path.exists() for path in theirs] == [True] * 3



# ------------------------------------------------------------------------------------------------ one build again


def test_one_build_again_keeps_the_numbers_of_the_others_and_the_rows_pictures(tmp_path, monkeypatch):
    """The heavy woman got another face on 2026-12-30, and making all six again for it took five minutes."""
    before = {"builds": {"ManLean": {"reached": "then"}, "WomanHeavy": {"reached": "then"}}, "textures": {"ManLean": {"then": 1}}, "hair": {"Old_Groom": {}},
              "files": [{"file": "ManLean_Face_Basecolor.png", "way": "then"}, {"file": "WomanHeavy_Face_Basecolor.png", "way": "then"}]}
    (tmp_path / "bodies.json").write_text(json.dumps(before), encoding="utf-8")
    monkeypatch.setattr(bodies, "unreal", engine())
    order = bodies.Bodies(tmp_path, ("WomanHeavy",))
    bodies.Ticks(order).begin()
    tick = bodies.unreal.register_ticker_callback.call_args[0][0]
    assert not all(tick(0.5) for _ in range(20000)), "it never stopped"
    steps = [entry["step"] for entry in order.steps]
    assert [step for step in steps if "a character with a face" in step] == ["WomanHeavy: a character with a face from the presets"]
    assert "pictures: each head" in steps and not [step for step in steps if "the row" in step] and steps[-1] == "ended"
    numbers = json.loads((tmp_path / "bodies.json").read_text(encoding="utf-8"))
    assert numbers["builds"]["ManLean"] == {"reached": "then"} and numbers["builds"]["WomanHeavy"] != {"reached": "then"}
    assert numbers["textures"]["ManLean"] == {"then": 1} and "WomanHeavy" in numbers["textures"] and "Old_Groom" in numbers["hair"] and "mannequin" in numbers
    ways = [entry["way"] for entry in numbers["files"] if entry["file"] in ("ManLean_Face_Basecolor.png", "WomanHeavy_Face_Basecolor.png")]
    assert ways[0] == "then" and len(ways) == 2 and ways[1] != "then"
    assert {path.stem for path in (tmp_path / "look").iterdir()} == {"head_WomanHeavy"}


def test_one_build_again_has_its_share_of_the_searches_minute(tmp_path, monkeypatch):
    monkeypatch.setattr(bodies, "unreal", engine())
    order = bodies.Bodies(tmp_path, ("WomanHeavy", "ManLean"))
    assert order.order == ["ManLean", "WomanHeavy"] and bodies.Bodies(tmp_path).order == list(bodies.BUILDS)
    assert "share = SHAPE_SECONDS * len(self.order) / len(BUILDS)" in pathlib.Path(bodies.__file__).read_text(encoding="utf-8")


def test_one_build_again_takes_away_that_builds_old_files_and_no_others(tmp_path, monkeypatch, capsys):
    import subprocess

    started = []
    monkeypatch.setattr(subprocess, "run", lambda *_, **more: started.append(more["env"]) or types.SimpleNamespace(returncode=0))
    project, out = a_project(tmp_path), tmp_path / "out"
    assert bodies.main(["--project", str(project), "--folder", str(out), "--only", "WomanHeavy"]) == 2
    assert "no bodies.json" in capsys.readouterr().out and not started and not out.exists()
    gone = [out / "WomanHeavy" / "body.fbx", out / "textures" / "WomanHeavy_Face_Basecolor.png", out / "look" / "head_WomanHeavy.png"]
    kept = [out / "ManLean" / "body.fbx", out / "textures" / "ManLean_Face_Basecolor.png", out / "textures" / "T_Normal.png", out / "look" / "row_front.png",
            out / "look" / "head_ManLean.png", out / "hair" / "Groom" / "cards.fbx", out / "mannequin" / "mannequin.fbx", out / "bodies.json"]
    for path in gone + kept:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b"{}")
    assert bodies.main(["--project", str(project), "--folder", str(out), "--only", "WomanHeavy"]) == 1
    assert [path.exists() for path in gone] == [False] * 3 and [path.exists() for path in kept] == [True] * 8
    assert started[0][bodies.ONLY] == "WomanHeavy" and started[0][bodies.FOLDER] == str(out.resolve())
