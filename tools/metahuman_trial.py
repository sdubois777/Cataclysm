"""One trial of Epic's MetaHuman plug-in and of its own tool for fitting clothes, by script, in one start of the editor.

    python tools/metahuman_trial.py --project <a built checkout>/game/Cataclysm.uproject [--folder C:/pc1_shots/metahuman]

IT TRIES, step by step, and writes after every step what worked (`steps.json`, `steps.txt`, and `api.txt` with the
functions this engine really has): a character with a head from the presets; three builds; a skin; one card
hairstyle; the "UE Optimized" build at medium quality; body and head written out as FBX; ONE cloth piece of ours (a
padded coat cut from the first body's own skin and laid 1.2 cm over it) made into a Cloth Asset and a resizable Outfit
Asset; that outfit resized by the engine to the two other builds; skin through cloth measured; pictures from the
game's camera beside the mannequin.

IT NEVER SIGNS IN AND NEVER SENDS ANYTHING. Two steps of the plug-in go to Epic's service on the net and need a
sign-in: the rig (`request_auto_rigging`) and the textures (`request_texture_sources`). This script does not call
them: it asks the plug-in whether the build could run, writes the answer down, and goes on with what needs no net.

NOTHING IS SAVED INTO THE PROJECT. Every asset is made in memory under `/Game/_MetaHumanTrial` and never saved; the
start refuses when that folder already exists on the disk, and whatever a step wrote there anyway is deleted after the
run and named. Results go only to the folder given, which must lie outside every git repository.

WHAT HAS RUN: the first turn (2026-12-30 15:11, as a commandlet) made a character from a preset, set build, height,
skin and one card hairstyle, assembled it for the preview and was refused the build; then export_geometry ended the
editor, because it tells the content browser of its assets and a commandlet has no windows. So this runs the whole
editor off the screen, takes the pictures of the three builds first and writes the geometry out last. Everything from
"the figure stands beside the mannequin" on has NOT run yet; every step stands alone, so a wrong call costs one step.
"""

from __future__ import annotations

import json
import os
import pathlib
import sys
import traceback

FOLDER = "CATACLYSM_METAHUMAN_TRIAL_FOLDER"
PLUGINS = ("MetaHumanCharacter", "ChaosClothAssetEditor", "ChaosClothAssetDataflowNodes", "ChaosOutfitAsset",
           "MeshResizing", "GeometryScripting")
TRIAL = "_MetaHumanTrial"
ROOT = f"/Game/{TRIAL}"
HEAD = "Kelvin"
MANNEQUIN = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"
EPIC_GARMENT = "/MetaHumanCharacter/Optional/Clothing/OA_DefaultGarment"
#: name: (masculine 0 .. feminine 1, fat, muscle, height in cm). The first is the body the coat is made on.
BUILDS = {"Athletic": (0.20, 0.25, 0.80, 178.0), "Heavy": (0.20, 0.75, 0.40, 183.0), "LeanWoman": (0.80, 0.15, 0.35, 166.0)}
CONSTRAINTS = ("Masculine/Feminine", "Fat", "Muscularity", "Height")
COAT_OVER_SKIN = 1.2
COAT_ROW = -300.0     # where the bodies in our coat stand: 3 m behind the figures, seen from the game's camera
GROOMS = "/MetaHumanCharacter/Optional/Grooms"
GROOMS_ON_DISK = "MetaHuman/MetaHumanCharacter/Content/Optional/Grooms"
HAIRSTYLE = "S_Messy"
#: Read in the engine's plug-in folders, for when the engine does not list its templates.
KNOWN_TEMPLATES = {"SkeletalMesh": "/ChaosClothAsset/DF_SkeletalMeshClothTemplate",
                   "Resizable": "/ChaosOutfitAsset/MakeResizableOutfitTemplate",
                   "ResizeOutfit": "/ChaosOutfitAsset/ResizeOutfitTemplate"}
BIG = 50000.0

try:
    import unreal
except ImportError:
    unreal = None


# ------------------------------------------------------------------------------------------------ inside the editor


class Stop(Exception):
    """A step that would need a sign-in or a service on the net: it is not taken."""


class Trial:
    def __init__(self, folder: pathlib.Path) -> None:
        self.folder, self.steps, self.api = folder, [], []
        self.sub = self.flow = None
        self.characters, self.bodies, self.whole = {}, {}, {}
        self.coat = self.cloth = self.outfit = None
        self.grooms, self.placed = {}, {}
        self.fitted, self.epic_fitted = {}, {}

    # ------------------------------------------------------------------------------------------------ the record

    def step(self, name: str, work) -> bool:
        try:
            self.steps.append({"step": name, "result": "worked", "note": str(work() or "")})
        except Stop as stop:
            self.steps.append({"step": name, "result": "STOPPED, needs a sign-in or the net", "note": str(stop)})
        except Exception as error:  # noqa: BLE001 - every step stands alone, and its failure is the finding
            last = traceback.format_exc().strip().splitlines()[-6:]
            self.steps.append({"step": name, "result": "failed", "note": f"{type(error).__name__}: {error}", "trace": last})
        done = self.steps[-1]
        unreal.log(f"TRIAL STEP {len(self.steps)}: {name}: {done['result']}: {done['note']}")
        (self.folder / "steps.json").write_text(json.dumps(self.steps, indent=1), encoding="utf-8")
        (self.folder / "steps.txt").write_text("".join(
            f"{number}. {entry['step']}: {entry['result'].upper()}\n   {entry['note']}\n"
            + "".join(f"      {line}\n" for line in entry.get("trace", []))
            for number, entry in enumerate(self.steps, 1)), encoding="utf-8")
        (self.folder / "api.txt").write_text("\n".join(self.api) + "\n", encoding="utf-8")
        return done["result"] == "worked"

    def know(self, title: str, thing) -> None:
        """Writes down what a class or an object of this engine offers, for the turn after this one."""
        names = [name for name in dir(thing) if not name.startswith("_")]
        self.api.append(f"== {title}: {', '.join(names)}")
        for name in names:
            text = (getattr(getattr(thing, name, None), "__doc__", None) or "").strip().splitlines()
            if text and "(" in text[0]:
                self.api.append(f"   {text[0][:300]}")

    # ------------------------------------------------------------------------------------------------ the steps

    def what_is_there(self) -> str:
        wanted = ("MetaHumanCharacter", "MetaHumanCharacterEditorSubsystem", "MetaHumanCharacterExportBlueprintLibrary",
                  "MetaHumanGeneratorSubsystemWrapper", "ChaosClothAsset", "ChaosOutfitAsset", "ChaosClothComponent",
                  "DataflowScriptingSubsystem", "DataflowBlueprintLibrary", "GeometryScript_AssetUtils",
                  "GeometryScript_NewAssetUtils", "GeometryScript_MeshQueries", "GeometryScript_MeshSelection", "GeometryScript_MeshEdits",
                  "GeometryScript_MeshModeling", "MetaHumanWardrobeItem", "MetaHumanCharacterInstance")
        absent = [name for name in wanted if not hasattr(unreal, name)]
        for name in wanted:
            if name not in absent:
                self.know(f"unreal.{name}", getattr(unreal, name))
        self.sub = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
        self.flow = unreal.get_editor_subsystem(unreal.DataflowScriptingSubsystem) if hasattr(unreal, "DataflowScriptingSubsystem") else None
        return f"engine {unreal.SystemLibrary.get_engine_version()}; absent from Python: {absent or 'nothing'}"

    def a_character(self, name: str) -> str:
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        preset = unreal.load_asset(f"/MetaHumanCharacter/Optional/Presets/{HEAD}")
        made = tools.duplicate_asset(f"MHC_{name}", ROOT, preset) if preset else None
        head = f"the preset {HEAD}'s head" if made else "the DEFAULT head, because the preset could not be copied"
        if not made:
            made = tools.create_asset(asset_name=f"MHC_{name}", package_path=ROOT, asset_class=unreal.MetaHumanCharacter,
                                      factory=unreal.new_object(type=unreal.MetaHumanCharacterFactoryNew))
        if not made:
            raise RuntimeError("neither a copy of a preset nor a new character could be made")
        if not self.sub.try_add_object_to_edit(made):
            raise RuntimeError("the character could not be opened for editing")
        self.characters[name] = made
        return f"{made.get_path_name()} with {head}"

    def build_of(self, name: str) -> str:
        character, values = self.characters[name], dict(zip(CONSTRAINTS, BUILDS[name], strict=True))
        constraints = list(self.sub.get_body_constraints(character, False))
        seen = []
        for constraint in constraints:
            label = str(constraint.name)
            low, high = constraint.min_measurement, constraint.max_measurement
            seen.append(f"{label} [{low:.2f}..{high:.2f}]")
            if label in values:
                value = values[label]
                if label != "Height" and high > 1.5:    # a share of the range, where the plug-in does not count 0 .. 1
                    value = low + (high - low) * value
                constraint.is_active = True
                constraint.target_measurement = min(max(value, low), high)
        missing = [label for label in values if label not in [str(c.name) for c in constraints]]
        self.sub.set_body_constraints(character, constraints)
        self.sub.commit_body_state(character)
        neck = "neck joined again"
        try:
            unreal.MetaHumanGeneratorSubsystemWrapper.reset_neck_to_body(character)
        except Exception as error:  # noqa: BLE001
            neck = f"NECK NOT JOINED AGAIN ({error})"
        if name == next(iter(BUILDS)):
            self.api.append("== body constraints of this plug-in: " + "; ".join(seen))
        return f"{values}; {neck}; constraints not found: {missing or 'none'}"

    def skin(self, name: str) -> str:
        character = self.characters[name]
        settings = character.skin_settings
        tone = settings.skin
        tone.u, tone.v = 0.35, 0.45
        tone.show_top_underwear = True      # the figure keeps its underclothes on, whatever else it wears
        settings.skin = tone
        self.sub.commit_skin_settings(character, settings)
        return "skin tone set from the plug-in's own model on this machine (lightness 0.35, redness 0.45)"

    def grooms_here(self) -> str:
        """What hair this PC has without the net, by kind, and which of it brings card meshes (the game's camera needs cards)."""
        unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([GROOMS], True)
        listed = [str(path) for path in unreal.EditorAssetLibrary.list_assets(f"{GROOMS}/Bindings", recursive=True)]
        disk = pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.engine_plugins_dir())) / GROOMS_ON_DISK
        said = []
        for kind in sorted(folder.name for folder in (disk / "Bindings").iterdir() if folder.is_dir()):
            items = sorted(file.stem for file in (disk / "Bindings" / kind).glob("WI_*.uasset"))
            cards = [item for item in items if any((disk / "GroomAssets" / kind / item[3:]).glob("*CardsMesh*"))]
            known = sum(f"/Bindings/{kind}/WI_" in path for path in listed)
            self.grooms[kind] = cards
            without = [item[3:] for item in items if item not in cards]
            said.append(f"{kind}: {len(items)} on the disk, {known} the editor lists, {len(cards)} with card meshes"
                        + (f" (without: {', '.join(without)})" if without and len(without) <= 6 else ""))
        return "all of it is on this PC, none needs the net; " + "; ".join(said)

    def hair(self, name: str) -> str:
        character = self.characters[name]
        cards = self.grooms.get("Hair") or ["WI_Hair_S_CurlyFade"]
        wanted = next((item for item in cards if item.endswith(HAIRSTYLE)), cards[0])
        item = unreal.load_asset(f"{GROOMS}/Bindings/Hair/{wanted}")
        if not item:
            raise RuntimeError(f"{wanted} could not be loaded")
        key = character.internal_collection.try_add_item_from_wardrobe_item("Hair", item)
        character.internal_collection.default_instance.try_add_slot_selection(
            unreal.MetaHumanPipelineSlotSelection(slot_name="Hair", selected_item=key))
        cards = "cards asked for"
        try:
            view = character.viewport_settings
            view.always_use_hair_cards = True
            character.viewport_settings = view
        except Exception as error:  # noqa: BLE001
            cards = f"CARDS NOT ASKED FOR ({error})"
        return f"{wanted}; {cards}"

    def preview(self, name: str) -> str:
        self.sub.assemble_for_preview(self.characters[name])
        return "assembled at preview quality, on this machine"

    def the_build(self, name: str) -> str:
        character = self.characters[name]
        parameters = unreal.MetaHumanCharacterEditorBuildParameters()
        parameters.pipeline_type = unreal.MetaHumanDefaultPipelineType.OPTIMIZED
        parameters.pipeline_quality = unreal.MetaHumanQualityLevel.MEDIUM
        answers, can = [], None
        for arguments in ((character,), (character, False), (character, parameters)):
            try:
                can = self.sub.can_build_meta_human(*arguments)
                answers.append(f"can_build_meta_human{tuple(type(a).__name__ for a in arguments)} = {can!r}")
                break
            except Exception as error:  # noqa: BLE001
                answers.append(f"({error})")
        for ask in ("get_rigging_state", "get_rigged_state"):
            try:
                answers.append(f"{ask} = {getattr(self.sub, ask)(character)!r}")
            except Exception:  # noqa: BLE001, S110 - a question this engine may not have
                pass
        if can is True or (isinstance(can, tuple) and can and can[0] is True):
            self.sub.build_meta_human(character, parameters)
            return "the plug-in said the build can run as the character stands, and it ran: " + "; ".join(answers)
        raise Stop("'UE Optimized' at medium quality was NOT built. The engine's own code (MetaHumanCharacterEditorSubsystem.cpp, "
                   "CanBuildMetaHuman) refuses a character that is not rigged and has no high-resolution textures, and both "
                   "come only from Epic's service after a sign-in (request_auto_rigging, request_texture_sources). Neither "
                   "was called. What the plug-in answered here: " + "; ".join(answers))

    def geometry(self, name: str) -> str:
        character = self.characters[name]
        parameters = unreal.MetaHumanGeometryExportParams()
        parameters.project_path = f"{ROOT}/Geo"
        for part in ("head_skeletal_mesh", "body_skeletal_mesh", "full_body_skeletal_mesh", "overwrite_existing_assets"):
            parameters.set_editor_property(part, True)
        answer = unreal.MetaHumanCharacterExportBlueprintLibrary.export_geometry(character, parameters)
        written = []
        for part in ("Body", "Head", "FullBody"):
            mesh = unreal.load_asset(f"{ROOT}/Geo/MHC_{name}_{part}")
            if not mesh:
                continue
            written.append(f"{part}: {self.fbx(mesh, f'{name}_{part}')}")
        if not written:
            raise RuntimeError(f"export_geometry answered {answer!r} and left no mesh under {ROOT}/Geo")
        return f"export_geometry answered {answer!r}; " + "; ".join(written)

    def fbx(self, mesh, name: str) -> str:
        task = unreal.AssetExportTask()
        task.object, task.filename = mesh, str(self.folder / f"{name}.fbx")
        task.automated, task.prompt, task.replace_identical = True, False, True
        task.options = unreal.FbxExportOption()
        worked = unreal.Exporter.run_asset_export_task(task)
        size = (self.folder / f"{name}.fbx").stat().st_size if (self.folder / f"{name}.fbx").is_file() else 0
        return f"{name}.fbx {'written' if worked and size else 'NOT WRITTEN'} ({size:,} bytes)"

    def our_coat(self) -> str:
        """Our one cloth piece: the first body's own skin from above the knee to the neck and to above the elbow."""
        first = next(iter(BUILDS))
        body = self.bodies[first]
        mesh = unreal.DynamicMesh()
        unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(
            body, mesh, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
        box = unreal.GeometryScript_MeshQueries.get_mesh_bounding_box(mesh)
        tall = box.max.z - box.min.z
        keep = unreal.Box(min=unreal.Vector(-0.19 * tall, -200, box.min.z + 0.36 * tall),
                          max=unreal.Vector(0.19 * tall, 200, box.min.z + 0.845 * tall))
        before = mesh.get_triangle_count()
        away = unreal.GeometryScript_MeshSelection.select_mesh_elements_in_box(
            mesh, keep, unreal.GeometryScriptMeshSelectionType.TRIANGLES, True, 3)
        away = next((part for part in (away if isinstance(away, tuple) else (away,))
                     if isinstance(part, unreal.GeometryScriptMeshSelection)), away)
        unreal.GeometryScript_MeshEdits.delete_selected_triangles_from_mesh(mesh, away)
        offset = unreal.GeometryScriptMeshOffsetOptions()
        offset.offset_distance, offset.fixed_boundary = COAT_OVER_SKIN, False
        unreal.GeometryScript_MeshModeling.apply_mesh_offset(mesh, offset)
        kept = mesh.get_triangle_count()
        if not 0 < kept < before:
            raise RuntimeError(f"the cut kept {kept} of {before} triangles")
        unreal.GeometryScript_NewAssetUtils.create_new_skeletal_mesh_asset_from_mesh(
            mesh, body.skeleton, f"{ROOT}/Coat/SK_TrialCoat", unreal.GeometryScriptCreateNewSkeletalMeshAssetOptions())
        self.coat = unreal.load_asset(f"{ROOT}/Coat/SK_TrialCoat")
        if not self.coat:
            raise RuntimeError("the coat's skeletal mesh was not made")
        return f"{kept} of the body's {before} triangles, {COAT_OVER_SKIN} cm over the skin, bound as the skin is; {self.fbx(self.coat, 'coat_on_' + first)}"

    def template(self, of_class, word: str) -> str:
        """The graph a new asset starts from: the registered one named like the word, else the one read in the engine."""
        try:
            found = [str(entry.template_path) for entry in self.flow.list_dataflow_templates(of_class)]
        except Exception as error:  # noqa: BLE001
            found = [f"(not listed: {error})"]
        self.api.append(f"== templates of {of_class.__name__}: {found}")
        fitting = [path for path in found if word.lower() in path.lower()]
        return fitting[0] if fitting else KNOWN_TEMPLATES[word]

    def graph(self, asset, title: str):
        flow = self.flow.get_dataflow_from_asset(asset)
        info = self.flow.get_dataflow_info(flow)
        self.api.append(f"== graph of {title}: variables " + "; ".join(
            f"{v.name}: {v.data_type} = {v.default_value}" for v in info.variables))
        nodes = self.flow.get_graph_info(flow, "").nodes
        for node in nodes:
            self.api.append(f"   node {node.path} ({node.node_type}): " + "; ".join(
                f"{p.name}: {p.type} = {str(p.value)[:80]}" for p in node.properties))
        return flow, info.variables, nodes

    def override(self, asset, variables, values: dict) -> list[str]:
        """Sets the graph's variables whose TYPE holds a word, since the names differ from template to template."""
        done = []
        for variable in variables:
            for word, value in values.items():
                if word.lower() in f"{variable.name}|{variable.data_type}".lower() and variable.name not in [d.split(" = ")[0] for d in done]:
                    self.flow.set_variable_override(asset, str(variable.name), value)
                    done.append(f"{variable.name} = {value}")
        return done

    @staticmethod
    def stands(asset) -> float:
        """The radius of what an asset draws, in cm: 0 says the graph built nothing."""
        try:
            return float(asset.get_bounds().sphere_radius)
        except Exception:  # noqa: BLE001
            return -1.0

    def cloth_asset(self) -> str:
        path = self.template(unreal.ChaosClothAsset, "SkeletalMesh")
        self.cloth = self.flow.create_asset_with_dataflow(unreal.ChaosClothAsset, f"{ROOT}/Coat/CA_TrialCoat", path)
        flow, variables, nodes = self.graph(self.cloth, "the cloth asset")
        coat = self.coat.get_path_name()
        done = self.override(self.cloth, variables, {"SkeletalMesh": coat})
        for node in nodes:
            if any(str(p.name) == "SkeletalMesh" for p in node.properties):
                self.flow.set_node_properties(flow, str(node.path), {"SkeletalMesh": coat})
                done.append(f"node {node.path}.SkeletalMesh")
        if not done:
            raise RuntimeError(f"the template {path} has no place for a skeletal mesh; its graph is in api.txt")
        unreal.DataflowBlueprintLibrary.regenerate_asset_from_dataflow(self.cloth, False)
        radius = self.stands(self.cloth)
        if radius == 0:
            raise RuntimeError(f"set {done}, but the cloth asset is empty after its graph ran")
        return f"from the template {path}; set {done}; it draws {radius:.0f} cm (-1 = could not be asked)"

    def resizable_outfit(self) -> str:
        path = self.template(unreal.ChaosOutfitAsset, "Resizable")
        first = next(iter(BUILDS))
        tried = []
        for parts in ((self.bodies[first],),):
            self.outfit = self.flow.create_asset_with_dataflow(
                unreal.ChaosOutfitAsset, f"{ROOT}/Coat/OA_TrialCoat{len(tried)}", path)
            _, variables, _ = self.graph(self.outfit, "the resizable outfit")
            bodies = ",".join(f'"{part.get_path_name()}"' for part in parts)
            source = f'((SourceAsset="{self.cloth.get_path_name()}",SizeName="{first}",SourceBodyParts=({bodies})))'
            done = self.override(self.outfit, variables, {"SizedOutfit": source})
            unreal.DataflowBlueprintLibrary.regenerate_asset_from_dataflow(self.outfit, False)
            tried.append(f"body parts {[part.get_name() for part in parts]}: set {done}, draws {self.stands(self.outfit):.0f} cm")
            if done and self.stands(self.outfit) != 0:
                return f"from the template {path}; " + "; ".join(tried)
        self.outfit = None
        raise RuntimeError("no resizable outfit came of our cloth asset: " + "; ".join(tried))

    def resized(self, outfit, name: str, into: dict, label: str) -> str:
        path = self.template(unreal.ChaosOutfitAsset, "ResizeOutfit")
        fitted = self.flow.create_asset_with_dataflow(unreal.ChaosOutfitAsset, f"{ROOT}/Coat/OA_{label}_{name}", path)
        _, variables, _ = self.graph(fitted, f"the resize to {name}")
        done = self.override(fitted, variables, {"TargetBody": self.whole[name].get_path_name(), "ResizableOutfit": outfit.get_path_name(),
                                                 "TransferSkinWeights": "True", "GenerateLOD0Only": "True"})
        if len(done) < 2:
            done += self.override(fitted, variables, {"SkeletalMesh": self.whole[name].get_path_name(), "OutfitAsset": outfit.get_path_name()})
        unreal.DataflowBlueprintLibrary.regenerate_asset_from_dataflow(fitted, False)
        radius = self.stands(fitted)
        if len(done) < 2 or radius == 0:
            raise RuntimeError(f"set {done}; the fitted outfit draws {radius:.0f} cm")
        into[name] = fitted
        baked = [name for name in dir(fitted) if "skeletal" in name.lower() or "export" in name.lower()]
        return (f"set {done}; draws {radius:.0f} cm. NOT WRITTEN OUT AS A MESH: Python has no way to bake an outfit to a skeletal "
                f"mesh (UChaosClothAssetBase::ExportToSkeletalMesh is C++ only; what the object offers: {baked or 'nothing'})")

    # ------------------------------------------------------------------------------------------------ the pictures

    def studio(self) -> str:
        unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
        self.actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        self.world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        for pitch, yaw, strength in ((-50, -60, 4.0), (-25, 130, 2.0), (-10, 40, 1.0)):
            sun = self.actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), unreal.Rotator(roll=0, pitch=pitch, yaw=yaw))
            light = sun.get_component_by_class(unreal.DirectionalLightComponent)
            light.set_mobility(unreal.ComponentMobility.MOVABLE)
            light.set_intensity(strength)
        floor = self.actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -5))
        floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
        floor.set_actor_scale3d(unreal.Vector(30, 30, 0.1))
        self.floor = floor
        self.camera = self.actors.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, 0))
        self.eye = self.camera.get_component_by_class(unreal.SceneCaptureComponent2D)
        self.eye.set_editor_property("capture_every_frame", False)
        self.colour = unreal.RenderingLibrary.create_render_target2d(self.world, 1280, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
        self.depth = unreal.RenderingLibrary.create_render_target2d(self.world, 384, 384, unreal.TextureRenderTargetFormat.RTF_R32F)
        return "an empty level that is never saved, three lights, a floor, one camera"

    def stand(self, key: str, asset, at_x: float, of_class=None):
        """One mesh or outfit on an actor of its own, in its rest pose, at a place in the row."""
        holder = self.actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(at_x, 0 if key == "mannequin" else COAT_ROW, 0))
        subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
        root = subsystem.k2_gather_subobject_data_for_instance(holder)[0]
        kind = of_class or unreal.PoseableMeshComponent
        _, why = subsystem.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=root, new_class=kind))
        part = holder.get_component_by_class(kind)
        if not part:
            raise RuntimeError(f"no {kind.__name__} could be made: {why}")
        if of_class and hasattr(part, "set_asset"):
            part.set_asset(asset)
        else:
            part.set_skinned_asset_and_update(asset)
        self.placed[key] = holder
        return holder

    def figure(self, name: str) -> str:
        """The plug-in's own preview character (skin, head, hair, Epic's garment) in the row, and its body's mesh for the coat."""
        x = list(BUILDS).index(name) * 110 - 40
        actor = self.sub.spawn_meta_human_actor(self.characters[name])
        actor.set_actor_location(unreal.Vector(x, 0, 0), False, False)
        self.placed[f"figure {name}"] = actor
        parts = {str(part.get_name()): part.get_skeletal_mesh_asset() for part in actor.get_components_by_class(unreal.SkeletalMeshComponent)}
        body = next((mesh for label, mesh in parts.items() if mesh and "body" in label.lower()), None)
        if body:
            self.bodies[name] = self.whole[name] = body
        return (f"stands at x {x}; its parts: " + ", ".join(f"{label} = {mesh.get_name() if mesh else None}" for label, mesh in parts.items())
                + ("" if body else "; NO BODY MESH FOUND AMONG THEM, so no coat can be cut or fitted for this build"))

    def coats(self) -> str:
        """A second row, 3 m behind the figures: each body alone, in its rest pose, wearing our coat."""
        said = []
        for number, name in enumerate(BUILDS):
            x = number * 110 - 40
            if name in self.bodies:
                self.stand(f"body {name}", self.bodies[name], x)
            worn = self.outfit if number == 0 else self.fitted.get(name)
            if worn:
                self.stand(f"coat {name}", worn, x, unreal.ChaosClothComponent)
            elif number == 0 and self.coat:
                self.stand(f"coat {name}", self.coat, x)
            said.append(f"{name}: body {'yes' if f'body {name}' in self.placed else 'NO'}, coat {'yes' if f'coat {name}' in self.placed else 'NO'}")
        unreal.AutomationLibrary.finish_loading_before_screenshot()
        return "; ".join(said)

    def shoot(self, name: str, at, eye, wide: float = 90.0) -> None:
        self.eye.set_editor_property("projection_type", unreal.CameraProjectionMode.PERSPECTIVE)
        self.eye.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        self.eye.set_editor_property("primitive_render_mode", unreal.SceneCapturePrimitiveRenderMode.PRM_RENDER_SCENE_PRIMITIVES)
        self.eye.set_editor_property("fov_angle", wide)
        settings = self.eye.get_editor_property("post_process_settings")
        settings.set_editor_property("override_auto_exposure_method", True)
        settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
        settings.set_editor_property("override_auto_exposure_apply_physical_camera_exposure", True)
        settings.set_editor_property("auto_exposure_apply_physical_camera_exposure", False)
        self.eye.set_editor_property("post_process_settings", settings)
        self.eye.set_editor_property("texture_target", self.colour)
        self.camera.set_actor_location_and_rotation(eye, unreal.MathLibrary.find_look_at_rotation(eye, at), False, True)
        self.eye.capture_scene()
        unreal.RenderingLibrary.export_render_target(self.world, self.colour, str(self.folder), name)

    def pictures(self, label: str) -> str:
        middle = unreal.Vector(60, 0, 90)
        for metres in (5, 8, 12):   # the game's camera: 60 degrees down, 90 degrees wide
            self.shoot(f"{label}_game_{metres}m.png", middle, unreal.Vector(60, metres * 50.0, 90 + metres * 86.6))
        for number, name in enumerate(BUILDS):
            x = number * 110 - 40
            if label == "figures":
                self.shoot(f"figures_near_{name}.png", unreal.Vector(x, 0, 105), unreal.Vector(x, 330, 115), 40.0)
            else:
                self.shoot(f"coats_near_{name}_front.png", unreal.Vector(x, COAT_ROW, 105), unreal.Vector(x, COAT_ROW + 330, 115), 40.0)
                self.shoot(f"coats_near_{name}_back.png", unreal.Vector(x, COAT_ROW, 105), unreal.Vector(x, COAT_ROW - 330, 115), 40.0)
        written = sorted(path.name for path in self.folder.glob(f"{label}_*.png"))
        if len(written) < 3:
            raise RuntimeError(f"only {written} were written")
        return f"{len(written)} pictures: {written}"

    def far(self, actor, eye, at) -> list[float]:
        """How far each point of ONE actor is from a flat camera, in cm: BIG where the actor is not."""
        self.eye.set_editor_property("projection_type", unreal.CameraProjectionMode.ORTHOGRAPHIC)
        self.eye.set_editor_property("ortho_width", 230.0)
        self.eye.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_SCENE_DEPTH)
        self.eye.set_editor_property("primitive_render_mode", unreal.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
        self.eye.set_editor_property("show_only_actors", [actor])
        self.eye.set_editor_property("texture_target", self.depth)
        self.camera.set_actor_location_and_rotation(eye, unreal.MathLibrary.find_look_at_rotation(eye, at), False, True)
        self.eye.capture_scene()
        points = unreal.RenderingLibrary.read_render_target_raw_pixel_area(self.world, self.depth, 0, 0, 383, 383, False)
        return [point.r if 1.0 < point.r < 2000.0 else BIG for point in points]

    def skin_through_cloth(self, name: str) -> str:
        """Seen flat from the front and from the back, where the coat is: is the body nearer than the coat?

        One point is 0.6 cm wide. In the rest pose nothing uncovered stands before the coat from these two sides, so a
        body nearer than the cloth is skin through cloth. The sides and the arms' insides are NOT seen by this measure.
        """
        body, coat = self.placed.get(f"body {name}"), self.placed.get(f"coat {name}")
        if not body or not coat:
            raise RuntimeError("the body or its coat does not stand in the level")
        x = body.get_actor_location().x
        said = []
        for side, y in (("front", COAT_ROW + 400.0), ("back", COAT_ROW - 400.0)):
            eye, at = unreal.Vector(x, y, 115), unreal.Vector(x, COAT_ROW, 115)
            skin, cloth = self.far(body, eye, at), self.far(coat, eye, at)
            where = [(s, c) for s, c in zip(skin, cloth, strict=True) if c < BIG and s < BIG]
            if len(where) < 200:
                raise RuntimeError(f"from the {side} the coat covers only {len(where)} points of the body: the measure saw nothing")
            through = [c - s for s, c in where if s < c - 0.1]
            gaps = sorted(s - c for s, c in where if s >= c - 0.1)
            said.append(f"{side}: {len(where)} points under the coat, skin through cloth at {len(through)} "
                        f"({100.0 * len(through) / len(where):.1f} %, deepest {max(through, default=0.0):.1f} cm), gap median "
                        f"{gaps[len(gaps) // 2] if gaps else 0.0:.1f} cm, largest {gaps[-1] if gaps else 0.0:.1f} cm")
        return "; ".join(said)

    # ------------------------------------------------------------------------------------------------ the order

    def run(self) -> None:
        """What we most need to know comes first; what stopped the first turn's editor (export_geometry) comes last."""
        if not self.step("what this engine offers to Python", self.what_is_there):
            return
        self.step("the hair this PC has without the net", self.grooms_here)
        if not self.step("a level for the pictures", self.studio):
            return
        self.stand("mannequin", unreal.load_asset(MANNEQUIN), -150)
        first, *others = BUILDS
        for name in BUILDS:
            if not self.step(f"a character for the build {name}, its head from the presets", lambda name=name: self.a_character(name)):
                continue
            self.step(f"{name}: build and height", lambda name=name: self.build_of(name))
            self.step(f"{name}: skin", lambda name=name: self.skin(name))
            self.step(f"{name}: one card hairstyle", lambda name=name: self.hair(name))
            if self.step(f"{name}: assembled for the preview", lambda name=name: self.preview(name)):
                self.step(f"{name}: the figure stands beside the mannequin", lambda name=name: self.figure(name))
        unreal.AutomationLibrary.finish_loading_before_screenshot()
        self.step("pictures of the three builds beside the mannequin, from the game's camera at 5, 8 and 12 m", lambda: self.pictures("figures"))
        if first in self.characters:
            self.step(f"{first}: built as 'UE Optimized', medium quality", lambda: self.the_build(first))
        if self.flow is None:
            self.step("Epic's tool for fitting clothes", lambda: (_ for _ in ()).throw(RuntimeError("unreal.DataflowScriptingSubsystem is absent")))
        elif first in self.bodies:
            if self.step("our coat, cut from the first body", self.our_coat) and self.step("our coat as a Cloth Asset", self.cloth_asset) \
                    and self.step("our coat as a resizable Outfit Asset", self.resizable_outfit):
                for name in others:
                    if name in self.whole:
                        self.step(f"our coat resized by the engine to {name}", lambda name=name: self.resized(self.outfit, name, self.fitted, "Ours"))
            if self.step("the bodies alone in our coat, in a second row", self.coats):
                self.step("pictures of the coats", lambda: self.pictures("coats"))
                for name in BUILDS:
                    if f"coat {name}" in self.placed and f"body {name}" in self.placed:
                        self.step(f"skin through cloth, {name}", lambda name=name: self.skin_through_cloth(name))
        for name in self.characters:      # LAST: this call ended the first turn's editor, then a commandlet without windows
            self.step(f"{name}: body and head written out", lambda name=name: self.geometry(name))
        for character in self.characters.values():
            try:
                self.sub.remove_object_to_edit(character)
            except Exception:  # noqa: BLE001, S110
                pass
        self.step("ended", lambda: "nothing was saved, nothing was sent, no sign-in was tried")


def in_the_editor() -> None:
    folder = pathlib.Path(os.environ[FOLDER])
    try:
        Trial(folder).run()
    except Exception:  # noqa: BLE001 - the record must say so, whatever broke
        (folder / "crash.txt").write_text(traceback.format_exc(), encoding="utf-8")
        raise


# ----------------------------------------------------------------------------------------------- outside the editor


def in_a_repository(folder: pathlib.Path) -> bool:
    return any((place / ".git").exists() for place in [folder.resolve(), *folder.resolve().parents])


def command(project: pathlib.Path, folder: pathlib.Path, editor: pathlib.Path, switch_off: str) -> list[str]:
    """THE WHOLE EDITOR, not the commandlet: export_geometry tells the content browser of its new assets, and a commandlet
    has no Slate application for that (the first turn ended there with "Assertion failed: CurrentApplication.IsValid()").
    `-ExecutePythonScript` runs the script once the asset registry has loaded and then closes the editor by itself
    (EditorPythonExecuter.cpp); `-RenderOffscreen` keeps every window off the screen."""
    return [str(editor), str(project), f"-ExecutePythonScript={pathlib.Path(__file__).resolve()}", f"-abslog={folder / 'editor.log'}",
            f"-EnablePlugins={','.join(PLUGINS)}", "-RenderOffscreen", "-unattended", "-nopause", "-nosplash", "-nosound", switch_off]


def main(arguments: list[str]) -> int:
    import argparse
    import shutil
    import subprocess

    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    import unreal_build

    here = pathlib.Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--project", type=pathlib.Path, default=here / "game" / "Cataclysm.uproject")
    parser.add_argument("--folder", type=pathlib.Path, default=pathlib.Path("C:/pc1_shots/metahuman"))
    given = parser.parse_args(arguments)
    project, folder = given.project.resolve(), given.folder.resolve()
    if in_a_repository(folder):
        print(f"REFUSED: {folder} lies inside a git repository, and MetaHuman files never go into one.")
        return 2
    if not (project.parent / "Binaries" / "Win64" / "UnrealEditor-Cataclysm.dll").is_file():
        print(f"REFUSED: {project.parent} has no built editor module. Give --project a checkout that is built.")
        return 2
    left = project.parent / "Content" / TRIAL
    if left.exists():
        print(f"REFUSED: {left} exists already. This script never saves there, so it is not this script's: look at it first.")
        return 2
    folder.mkdir(parents=True, exist_ok=True)
    for old in ("steps.json", "steps.txt", "api.txt", "crash.txt", "editor.log"):
        (folder / old).unlink(missing_ok=True)
    line = command(project, folder, unreal_build.ENGINE_ROOT / "Engine" / "Binaries" / "Win64" / "UnrealEditor.exe", unreal_build.MCP_SERVER_OFF)
    print("Starting:", " ".join(f'"{part}"' if " " in part else part for part in line), flush=True)
    # NO TIMEOUT, as for every start of the editor here: a killed editor leaves its workers behind.
    ended = subprocess.run(line, env={**os.environ, FOLDER: str(folder)}, creationflags=unreal_build.BELOW_NORMAL, check=False)
    print(f"The editor ended with {ended.returncode}.")
    if left.exists():
        files = sorted(str(path.relative_to(left)) for path in left.rglob("*") if path.is_file())
        shutil.rmtree(left)
        print(f"DELETED {left}, which a step wrote although nothing was saved by this script: {files}")
    steps = folder / "steps.txt"
    if not steps.is_file():
        print(f"NO STEP WAS RECORDED: the script did not start inside the editor. Read {folder / 'editor.log'}.")
        return 1
    print(steps.read_text(encoding="utf-8"))
    record = json.loads((folder / "steps.json").read_text(encoding="utf-8"))
    print(f"{sum(entry['result'] == 'worked' for entry in record)} of {len(record)} steps worked. "
          f"Everything is in {folder}: steps.txt, api.txt, editor.log, the FBX files and the pictures.")
    return 0 if record and record[-1]["step"] == "ended" else 1


if __name__ == "__main__":
    if unreal is not None and FOLDER in os.environ:
        in_the_editor()
    else:
        raise SystemExit(main(sys.argv[1:]))
