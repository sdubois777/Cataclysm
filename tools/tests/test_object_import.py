"""The things that dungeon rules place, on their way into the game: the game's tables, the places the export wrote down and the import script agree."""

from __future__ import annotations

import ast
import importlib
import json
import math
import pathlib
import re
import sys
import types
from unittest import mock

import numpy as np
import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
MODELS, DUNGEON = ROOT / "tools" / "models", ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
PLACES = json.loads((MODELS / "object_places.json").read_text(encoding="utf-8"))
ROWS = (DUNGEON / "CataclysmPlacedThingRows.cpp").read_text(encoding="utf-8")
WAGON = (DUNGEON / "CataclysmSupplyWagonLook.cpp").read_text(encoding="utf-8")
#: Which of a thing's states each of the game's is, in the order Unused, Awake, Damaged, Gone.
STATES = {
    "RiftAltar": ("whole", "whole", "cracked", "broken"),
    "AbyssalRift": ("narrow", "narrow", "narrow", "closed"),
    "InfernalBeacon": ("unlit", "unlit", "unlit", "lit"),
    "PactAltar": ("offering", "offering", "offering", "taken"),
}
SEEN = {"Always": (1, 1, 1, 1), "Standing": (1, 1, 1, 0), "Whole": (1, 1, 0, 0), "Damaged": (0, 0, 1, 0), "Gone": (0, 0, 0, 1)}
NUMBER = r"(-?[\d.]+)f?"
THREE = rf"\({NUMBER}, {NUMBER}, {NUMBER}\)"


def row(name):
    text = re.search(rf'FRow (\w+)\((?:Of|TEXT\("Void"\)), TEXT\("{name}"\).*?Add\(Out, \1\);', ROWS, re.S)
    assert text, f"the game has no row for {name}"
    return text[0]


def parts_of(name):
    """Each part of a row: when it is seen, and the text that places and moves it."""
    found = re.split(r'\.Part\(TEXT\("(\w+)"\), (\w+)', row(name))[1:]
    return {part: (seen, rest) for part, seen, rest in zip(found[::3], found[1::3], found[2::3], strict=True)}


def three(match):
    return [float(number) for number in match.groups()] if match else [0.0, 0.0, 0.0]


@pytest.mark.parametrize("thing", STATES)
def test_the_game_shows_in_each_state_the_parts_the_model_has_in_it(thing):
    parts = parts_of(thing)
    for number, state in enumerate(STATES[thing]):
        assert {part for part, (seen, _) in parts.items() if SEEN[seen][number]} == set(PLACES[f"Demonic_{thing}"][state]["parts"]), state


@pytest.mark.parametrize("thing", ["InfernalBeacon", "PactAltar", "AbyssalRift"])
def test_every_part_begins_where_the_model_has_it(thing):
    first = PLACES[f"Demonic_{thing}"][STATES[thing][0]]["parts"]
    for part, (_, text) in parts_of(thing).items():
        if part in first:
            assert three(re.match(rf", ModelAt{THREE}", text)) == first[part]["at"], part


@pytest.mark.parametrize("thing", STATES)
def test_a_thing_glows_as_much_unused_and_used_up_as_the_model_was_judged_with(thing):
    unused, _, _, gone = (float(number) for number in re.search(rf"\.Life\({NUMBER}, {NUMBER}, {NUMBER}, {NUMBER}\)", row(thing)).groups())
    states = PLACES[f"Demonic_{thing}"]
    assert (unused, gone) == (states[STATES[thing][0]]["life"], states[STATES[thing][-1]]["life"])


def test_the_altars_heads_hang_where_the_model_has_them_and_one_falls():
    whole, broken = (PLACES["Demonic_RiftAltar"][state]["parts"] for state in ("whole", "broken"))
    text, parts = row("RiftAltar"), parts_of("RiftAltar")
    assert three(re.search(rf"HeadAt = ModelAt{THREE}", text)) == whole["head_right"]["at"]
    assert three(re.search(rf"HeadTurned = ModelTurned{THREE}", text)) == whole["head_right"]["turned"]
    assert three(re.search(rf"ModelAt{THREE} - HeadAt", parts["head_right"][1])) == broken["head_right"]["at"]
    assert three(re.search(rf"ModelTurned{THREE} \* HeadTurned.Inverse", parts["head_right"][1])) == broken["head_right"]["turned"]
    assert three(re.search(rf"ModelAt{THREE}", parts["head_left"][1])) == whole["head_left"]["at"]
    assert three(re.search(rf"ModelTurned{THREE}", parts["head_left"][1])) == whole["head_left"]["turned"]
    assert PLACES["Demonic_RiftAltar"]["cracked"]["parts"]["head_left"] == whole["head_left"]


def test_the_fangs_turn_about_their_feet_as_far_as_the_model_does_and_the_tear_opens_as_wide():
    states = [PLACES["Demonic_AbyssalRift"][state]["parts"] for state in ("narrow", "wide", "closed")]
    for part in ("fang_left", "fang_right"):
        text = parts_of("AbyssalRift")[part][1]
        assert three(re.search(rf"Fang{THREE}", text)) == [state[part]["turned"][0] for state in states]
        assert three(re.search(rf"ModelTurned{THREE}", text)) == states[0][part]["turned"]
        assert all(state[part]["at"] == states[0][part]["at"] and state[part]["turned"][1:] == [0, 0] for state in states)
    for name, state in (("TearNarrow", states[0]), ("TearWide", states[1])):
        assert float(re.search(rf"{name} = {NUMBER};", row("AbyssalRift"))[1]) == state["tear"]["size"][1]


def constant(thing, name):
    return float(re.search(rf"constexpr double {name} = {NUMBER};", row(thing))[1])


def models_of(thing, cataclysm="Demonic"):
    return {part for state in PLACES[f"{cataclysm}_{thing}"].values() for part in state["parts"]}


def test_the_blood_altars_basin_is_as_full_at_the_half_and_at_the_end_as_the_model_was_made():
    states, parts = PLACES["Demonic_BloodAltar"], parts_of("BloodAltar")
    assert set(parts) == models_of("BloodAltar")
    assert constant("BloodAltar", "Half") == states["half"]["parts"]["blood"]["at"][2]
    assert constant("BloodAltar", "Full") == states["full"]["parts"]["blood_full"]["at"][2]
    # EACH STATE'S PARTS are seen at its share of the count: 0, a half, 1.
    for share, state in ((0.0, "dry"), (0.5, "half"), (1.0, "full")):
        seen = set()
        for part, (_, text) in parts.items():
            within = re.search(rf"\.While\({NUMBER}(?:, {NUMBER})?\)", text)
            first, last = within.groups() if within else (0, None)
            seen |= {part} if float(first) <= share < float(last or 2) else set()
        assert seen == set(states[state]["parts"]), state


def test_the_wings_of_the_blood_gates_lie_fill_and_open_as_the_model_does():
    states, parts = PLACES["Demonic_BloodGates"], parts_of("BloodGates")
    assert set(parts) == models_of("BloodGates")
    for state, number in (("shut", 0), ("open", 3)):
        assert {part for part, (seen, _) in parts.items() if SEEN[seen][number]} == set(states[state]["parts"])
    assert constant("BloodGates", "Hinge") == states["shut"]["parts"]["wing_left"]["at"][1] == -states["shut"]["parts"]["wing_right"]["at"][1]
    assert constant("BloodGates", "Empty") == states["shut"]["parts"]["blood_left"]["at"][2]
    assert constant("BloodGates", "Brimful") == states["full"]["parts"]["blood_right"]["at"][2]
    # OPEN THEY LIE ON THE FLOOR, and stand upright where a wall is in the way. The row turns each about its hinges' pins.
    high, hinge = constant("BloodGates", "Pins"), constant("BloodGates", "Hinge")
    assert "Swings(-1.0, 0)" in parts["wing_left"][1] and "Swings(1.0, 1)" in parts["wing_right"][1]
    for state, wing, side, way, degrees in (("open", "wing_left", 1, -1, "Opened"), ("open", "wing_right", -1, 1, "Opened"), ("walled", "wing_right", -1, 1, "Upright")):
        turned = way * constant("BloodGates", degrees)
        assert states[state]["parts"][wing]["turned"] == [turned, 0, 0]
        at = [0, side * hinge + high * math.sin(math.radians(turned)), high * (1 - math.cos(math.radians(turned)))]
        at[2] -= constant("BloodGates", "Sunk") if degrees == "Opened" else 0
        assert states[state]["parts"][wing]["at"] == pytest.approx(at, abs=0.06)
    # WHAT IS MADE IN ITS PLACE needs none: what the row moves it by brings it to nought.
    assert states["open"]["parts"]["bolts_burst"]["at"] == [0, 0, 0]


def test_the_infernal_seals_quarters_and_halves_come_to_lie_where_the_model_has_them():
    states, text = PLACES["Demonic_InfernalSeal"], row("InfernalSeal")
    assert set(re.findall(r'TEXT\("(\w+)"\)', text)) - {"InfernalSeal"} == models_of("InfernalSeal")
    whole, split = states["four"]["parts"], states["split"]["parts"]
    for k in range(4):
        assert (whole[f"quarter{k + 1}"]["at"], whole[f"quarter{k + 1}"]["turned"]) == ([0, 0, 0], [0, 0, 90 * k])
    assert "ModelTurned(0.0, 0.0, 90.0 * Index)" in text
    for half in ("half_near", "half_far"):
        slid = re.search(rf'TEXT\("{half}"\).*?Half\(ModelAt{THREE}, ModelAt{THREE}, ModelTurned{THREE}\)', text, re.S)
        numbers = three(slid)
        assert (numbers[3:6], numbers[6:]) == (split[half]["at"], split[half]["turned"])


def test_the_conduits_horns_stand_and_fall_where_the_model_has_them():
    states, text = PLACES["Demonic_PsychicConduit"], row("PsychicConduit")
    text = ROWS[ROWS.index("const FHorn Horns[]"):ROWS.index(text)] + text
    assert set(re.findall(r'TEXT\("(\w+)"\)', text)) - {"PsychicConduit", "CataclysmPsychicConduitCharacter"} == models_of("PsychicConduit")
    whole, fallen = states["whole"]["parts"], states["fallen"]["parts"]
    horns = re.findall(rf'{{TEXT\("(horn\d)"\), ModelAt{THREE}, {NUMBER}, {NUMBER}, {NUMBER}}}', text)
    assert len(horns) == 3
    for name, *numbers in horns:
        x, y, z, faces, falls, toward = map(float, numbers)
        assert ([x, y, z], [0, 0, faces]) == (whole[name]["at"], whole[name]["turned"])
        assert ([x, y, 20], [0, falls, toward]) == (fallen[name]["at"], fallen[name]["turned"])
    x, y, up = whole["ember"]["at"]
    assert f"ModelAt({x}, {y}, {up} - Buried)" in text
    # THE BROKEN FLOOR stays when the horns have fallen, and the ember does not.
    assert set(whole) - set(fallen) == {"ember"}


@pytest.mark.parametrize("relic", ["RelicFury", "RelicHaste", "RelicBulwark"])
def test_a_relic_of_war_has_the_two_models_the_game_asks_for(relic):
    assert {part for state in PLACES[f"War_{relic}"].values() for part in state["parts"]} == {"whole", "broken"}
    assert f'Relic(TEXT("{relic}")' in ROWS


def test_a_bearers_quarter_is_held_by_its_middle():
    game = (DUNGEON / "CataclysmRuleModel.h").read_text(encoding="utf-8")
    x, y, z = three(re.search(rf"SealQuartersMiddle = FVector{THREE};", game))
    sys.path.insert(0, str(MODELS))
    import gate_shapes
    import numpy as np

    corners = np.vstack(gate_shapes.quarter(0).corners)
    middle = (corners.min(axis=0) + corners.max(axis=0)) / 2
    # LEFT IS +Y IN THE MODEL and right in the game.
    assert np.allclose((x, -y), middle[:2], atol=12) and 0 < z < 31


def test_the_wagons_parts_are_where_the_model_has_them():
    table = re.findall(rf'{{TEXT\("(\w+)"\), \w+, FVector(?:{THREE}|::ZeroVector), FVector(?:{THREE}|::ZeroVector), {NUMBER}(?:, \d)?}}', WAGON)
    wagon = PLACES["War_SupplyWagon"]
    assert {part for part, *_ in table} == {part for state in wagon.values() for part in state["parts"]}
    for part, *numbers, _ in table:
        # LEFT IS -Y IN THE ENGINE.
        at = [float(number or 0) for number in numbers]
        for state, (ahead, right, up) in (("whole", at[:3]), ("damaged", at[3:])):
            if part in wagon[state]["parts"]:
                assert [ahead, -right, up] == wagon[state]["parts"][part]["at"], (part, state)
    pitch, yaw, roll = three(re.search(rf"WagonLeans{THREE}", WAGON))
    assert {tuple(one["turned"]) for part, one in wagon["damaged"]["parts"].items() if part.startswith("wheel")} == {(roll, -pitch, -yaw)}


def parts_seen(name, places):
    """The parts a row shows in each of these states of the model, given as the game's state, its count and its signs."""
    states = ("Unused", "Awake", "Damaged", "Gone", "Other")
    kinds = {"Always": states, "Standing": states[:3], **{state: (state,) for state in states}}
    seen = {}
    for model, state in places.items():
        seen[model] = {part for part, when, _ in re.findall(r'\bPart\(TEXT\("(\w+)"\), ([\w |]+?)([,)])', row(name)) if any(state in kinds[one.strip()] for one in when.split("|"))}
    return seen


def test_the_totems_lantern_hangs_and_lies_where_the_model_has_it():
    states, text = PLACES["Death_GrimTotem"], row("GrimTotem")
    assert parts_seen("GrimTotem", {"stands": "Unused", "cleansed": "Other"}) == {state: set(one["parts"]) for state, one in states.items()}
    hangs, lies = (states[state]["parts"]["lantern"] for state in ("stands", "cleansed"))
    assert (three(re.search(rf"Hangs = ModelAt{THREE}", text)), three(re.search(rf"Turned = ModelTurned{THREE}", text))) == (hangs["at"], hangs["turned"])
    assert (three(re.search(rf"ModelAt{THREE} - Hangs", text)), three(re.search(rf"Between\(Turned, ModelTurned{THREE}\)", text))) == (lies["at"], lies["turned"])


def test_the_blooms_petals_open_tear_off_and_lie_as_the_model_does():
    states, text = PLACES["Death_NecroticBloom"], row("NecroticBloom")
    closed, opened, torn, flat = (states[state]["parts"] for state in ("closed", "open", "torn", "flat"))
    assert three(re.search(rf"Heart = ModelAt{THREE}", text)) == closed["heart"]["at"] == opened["heart"]["at"] == torn["heart"]["at"]
    assert three(re.search(rf"ModelAt{THREE} - Heart", text)) == flat["heart"]["at"]
    assert three(re.search(rf"- Heart, ModelTurned{THREE}", text)) == flat["heart"]["turned"]
    more = constant("NecroticBloom", "TornOpensMore")
    petals = re.findall(rf'{{TEXT\("(petal\d)"\), {NUMBER}, (true|false), ModelAt{THREE}, {NUMBER}, ModelAt{THREE}, {NUMBER}, {NUMBER}}}', text)
    assert {"stalk", "stump", "heart"} | {name for name, *_ in petals} == models_of("NecroticBloom", "Death")
    for name, way, off, *numbers in petals:
        way, x, y, z, opens, a, b, c, tipped, lies_way = map(float, (way, *numbers))
        hinge, lying = {"at": [x, y, z]}, {"at": [a, b, c], "turned": [0, tipped, lies_way]}
        assert closed[name] | hinge | {"turned": [0, constant("NecroticBloom", "Closed"), way]} == closed[name]
        assert opened[name] | hinge | {"turned": [0, opens, way]} == opened[name]
        assert flat[name] | lying == flat[name]
        assert torn[name] | (lying if off == "true" else hinge | {"turned": [0, opens + more, way]}) == torn[name]


def test_each_death_breaks_the_band_the_model_shows_broken():
    states, text = PLACES["Death_ObsidianSarcophagus"], row("ObsidianSarcophagus")
    sealed, three_broken, opened = (states[state]["parts"] for state in ("sealed", "three_broken", "open"))
    halves = re.findall(rf'{{TEXT\("(band\d_\w+)"\), (\d), ModelAt{THREE}, ModelAt{THREE}, {NUMBER}}}', text)
    assert {"box", "lid"} | {name for name, *_ in halves} == set(sealed) == set(opened)
    assert sorted(int(after) for _, after, *_ in halves) == sorted([*range(8)] * 2)
    for name, after, *numbers in halves:
        x, y, z, a, b, c, way = map(float, numbers)
        holds, lies = sealed[name] | {"at": [x, y, z], "turned": [0, 0, 0]}, sealed[name] | {"at": [a, b, c], "turned": [90, 0, way]}
        assert (sealed[name], three_broken[name], opened[name]) == (holds, lies if int(after) < 3 else holds, lies), name
    assert three(re.search(rf"LidLies = ModelAt{THREE}", text)) == sealed["lid"]["at"]
    assert (three(re.search(rf"ModelAt{THREE} - LidLies", text)), three(re.search(rf"- LidLies, ModelTurned{THREE}", text))) == (opened["lid"]["at"], opened["lid"]["turned"])


def test_the_pyres_bones_lie_stand_and_fly_where_the_model_has_them():
    states, text = PLACES["Death_BonePyre"], row("BonePyre")
    bundles = re.findall(r'{TEXT\("(bones\d)"\),\s+' + r",\s+".join([rf"ModelAt{THREE}, ModelTurned{THREE}"] * 3) + "}", text)
    assert {name for name, *_ in bundles} == models_of("BonePyre", "Death")
    for name, *numbers in bundles:
        numbers = [float(number) for number in numbers]
        for k, state in enumerate(("loose", "gathered", "scattered")):
            assert [numbers[6 * k:6 * k + 3], numbers[6 * k + 3:6 * k + 6]] == [states[state]["parts"][name][what] for what in ("at", "turned")], (name, state)


def test_the_banners_cloths_hang_where_the_model_has_them_and_its_flags_mark_its_reach():
    states, text = PLACES["War_WarBanner"], row("WarBanner")
    seen = parts_seen("WarBanner", {"rolled": "Unused", "planted": "Gone", "held": "Other"})
    flags = set(states["flag"]["parts"])
    assert seen == {"rolled": set(states["rolled"]["parts"]), **{state: set(states[state]["parts"]) | flags for state in ("planted", "held")}}
    hang = {name: three(re.search(rf"{name} = ModelAt{THREE}", text)) for name in ("Wide", "Second")}
    for state in ("rolled", "planted", "held"):
        for part, one in states[state]["parts"].items():
            where = re.search(rf'TEXT\("{part}"\), [\w |]+?(?:, (Wide|Second))?[,)]', text)[1]
            assert one["at"] == (hang[where] if where else [0, 0, 0]), part
    assert "Effects::WarBannerRadiusCm * FMath::Cos(Way)" in text
    assert three(re.search(rf"Foot \+ ModelAt{THREE}", text)) == states["flag"]["parts"]["flag_cloth"]["at"]


def test_the_portals_skin_eye_and_arms_are_where_the_model_has_them():
    states, text = PLACES["Void_Portal"], row("Portal")
    assert set(re.findall(r'TEXT\("(\w+)"\)', text)) - {"Portal", "Void", "CataclysmPortalCharacter"} == models_of("Portal", "Void")
    parts = {part: one for state in states.values() for part, one in state["parts"].items()}
    for side, name in (("Left", "left"), ("Right", "right")):
        root = three(re.search(rf"Row.Part\({side}, Always, ModelAt{THREE}", text))
        assert all(parts[f"skin_{state}_{name}"]["at"] == root for state in ("shut", "bulged", "pushed"))
        assert three(re.search(rf'TEXT\("arm_{name}"\), Always, ModelAt{THREE} - Reaches', text)) == parts[f"arm_{name}"]["at"]
    assert three(re.search(rf'TEXT\("eye"\), Always, ModelAt{THREE} - OutOfTheDark', text)) == parts["eye"]["at"]
    assert three(re.search(rf"-OutOfTheDark\)}}, ModelTurned{THREE}", text)) == parts["eye"]["turned"]


def test_the_cracks_slabs_come_to_lie_where_the_model_has_them():
    parts, text = PLACES["Void_GraspingTentacles"]["there"]["parts"], row("GraspingTentacles")
    assert set(parts) == {"inside", "slab1", "slab2", "slab3", "slab4", "slab5"} and 'TEXT("inside"), Always, FVector::ZeroVector' in text
    slabs = re.findall(rf'Slab\(TEXT\("(slab\d)"\), ModelAt{THREE}, {NUMBER}, ', text)
    assert {name: ([float(x), float(y), float(z)], float(turned)) for name, x, y, z, turned in slabs} == {
        name: (one["at"], one["turned"][2]) for name, one in parts.items() if name != "inside"}


@pytest.mark.parametrize(("thing", "states"), [
    ("Death_GrimTotem", ("stands", "stands", "stands", "cleansed")), ("Death_NecroticBloom", ("closed", "open", "torn", "flat")),
    ("Death_ObsidianSarcophagus", ("sealed", "sealed", "sealed", "open")), ("Death_BonePyre", ("loose", "loose", "loose", "scattered")),
    ("War_WarBanner", ("rolled", "rolled", "rolled", "planted"))])
def test_the_last_six_glow_as_much_as_they_were_judged_with(thing, states):
    lives = re.search(rf"\.Life\({NUMBER}, {NUMBER}, {NUMBER}, {NUMBER}", row(thing.split("_")[1])).groups()
    assert [float(life) for life in lives] == [PLACES[thing][state]["life"] for state in states]


def test_a_part_with_the_same_name_is_the_same_model_in_every_state():
    """The export writes one file for each name, so a second model under a name would be lost."""
    for thing, states in PLACES.items():
        sizes = {}
        for state in states.values():
            for part, one in state["parts"].items():
                assert sizes.setdefault(part, one["triangles"]) == one["triangles"], f"{thing} {part}"


CORNERS = [(-10.0, -2.0, 0.0), (30.0, 5.0, 40.0)]
FILES = [f"{thing}_{part}" for thing, states in PLACES.items() for part in {part: 0 for state in states.values() for part in state["parts"]}]


@pytest.fixture
def imports(tmp_path, monkeypatch):
    """The import script with every file from Blender in its folder. `unreal` answers anything it is asked."""
    unreal = mock.MagicMock()
    monkeypatch.setitem(sys.modules, "unreal", unreal)
    monkeypatch.setattr(sys, "path", list(sys.path))
    for name in ("object_import", "import_machines"):
        monkeypatch.delitem(sys.modules, name, raising=False)
    sys.path.insert(0, str(MODELS))
    script = importlib.import_module("object_import")
    monkeypatch.setenv("CATACLYSM_MODEL_FOLDER", str(tmp_path))
    monkeypatch.setattr(script.shared.fbx_size, "corners", lambda file: tuple(map(tuple, CORNERS)))
    for name in FILES:
        (tmp_path / f"{name}.fbx").write_bytes(b"")
    for first in script.MATERIALS:
        for name in ("colour", "normal", "orm"):
            (tmp_path / f"{first}_{name}.png").write_bytes(b"")
    script.there = {script.CLOUDS}
    script.brought = []
    script.importer = "FbxStaticMeshImportData"
    script.assets.does_asset_exist.side_effect = lambda path: path in script.there
    script.shared.tools.create_asset.side_effect = lambda name, place, *_: script.there.add(f"{place}/{name}") or mock.MagicMock()

    def load(path):
        script.there.add(path)
        script.brought.append(path)
        one = mock.MagicMock()
        one.get_bounding_box.return_value = types.SimpleNamespace(min=types.SimpleNamespace(x=-10.0, y=-5.0, z=0.0), max=types.SimpleNamespace(x=30.0, y=2.0, z=40.0))
        one.get_editor_property.side_effect = lambda _: type(script.importer, (), {})()
        return one

    unreal.load_asset.side_effect = load
    meshes = unreal.get_editor_subsystem.return_value
    meshes.set_lods.return_value, meshes.get_simple_collision_count.return_value, meshes.get_lod_screen_sizes.return_value = 3, 0, [1.0, 0.4, 0.1]
    yield script
    for name in ("object_import", "import_machines"):
        monkeypatch.delitem(sys.modules, name, raising=False)


def test_the_import_makes_every_model_the_game_asks_for(imports):
    imports.main()
    asked = {f"/Game/Models/DemonicThings/SM_Demonic_{thing}_{part}" for thing in STATES for part in parts_of(thing)}
    asked |= {f"/Game/Models/DemonicThings/SM_Demonic_{thing}_{part}" for thing in ("BloodAltar", "BloodGates", "InfernalSeal") for part in models_of(thing)}
    asked |= {f"/Game/Models/WarThings/SM_War_SupplyWagon_{part}" for part in re.findall(r'{TEXT\("(\w+)"\), Wagon', WAGON)}
    assert len(asked) == 46
    assert asked <= imports.there
    assert "/Game/Models/%sThings/SM_%s_%s_" in ROWS and "/Game/Models/WarThings/%s.%s" in WAGON


def test_nothing_is_made_over_a_model_that_is_there(imports):
    imports.there.add("/Game/Models/DemonicThings/SM_Demonic_RiftAltar_whole")
    with pytest.raises(RuntimeError, match="Move their .uasset files away first.*RiftAltar_whole"):
        imports.main()
    assert not imports.brought


def test_a_missing_picture_ends_the_import_before_anything_is_made(imports, tmp_path):
    (tmp_path / "rift_orm.png").unlink()
    with pytest.raises(RuntimeError, match="nothing was made.*rift_orm"):
        imports.main()
    assert not imports.brought


def test_a_model_that_the_newer_importer_made_is_refused(imports):
    imports.importer = "InterchangeAssetImportData"
    with pytest.raises(RuntimeError, match="another importer"):
        imports.main()


def test_a_further_thing_comes_in_alone_with_the_pictures_that_are_there(imports, tmp_path):
    imports.main()
    for file in tmp_path.glob("*.fbx"):
        file.unlink()
    (tmp_path / "Demonic_ThingOfLater_whole.fbx").write_bytes(b"")
    imports.brought.clear()
    imports.main()
    assert imports.brought == ["/Game/Models/DemonicThings/SM_Demonic_ThingOfLater_whole"]


def test_a_file_wears_the_pictures_it_was_judged_in(imports):
    """`object_models.py` runs only in Blender, so its tables are read out of its text."""
    tables = {line.targets[0].id: line.value for line in ast.parse((MODELS / "object_models.py").read_text(encoding="utf-8")).body
              if isinstance(line, ast.Assign) and isinstance(line.targets[0], ast.Name) and line.targets[0].id in ("THINGS", "SECOND")}
    things, second = (ast.literal_eval(tables[name]) for name in ("THINGS", "SECOND"))
    worn = {name: first for name, _, _, first, *_ in things.values()}
    for thing, states in PLACES.items():
        word, other = second.get(worn[thing], ("cloth", f"{worn[thing]}_cloth"))
        for part in {part for state in states.values() for part in state["parts"]}:
            assert imports.set_of(f"{thing}_{part}") == (other if word in part else worn[thing]), (thing, part)


def test_a_sets_light_has_one_colour_in_the_game_and_in_the_preview(imports):
    """An orange lantern hung on Death's totem in the first pictures: every set without colours of its own burns like embers."""
    texts = [(MODELS / name).read_text(encoding="utf-8") for name in ("object_import.py", "object_models.py")]
    found = [re.search(r"^COLD, PALE, EMBERS = (.+)$", text, re.M) for text in texts]
    assert all(found) and found[0][1] == found[1][1]
    assert imports.LIGHTS == {"death": imports.COLD, "void": imports.PALE}
    for weak, strong in (imports.COLD, imports.PALE):
        assert max(weak) != weak[0] and max(strong) != strong[0], "neither red nor orange"


def test_the_portal_is_lighter_and_the_banner_greyer_in_the_game_as_in_the_preview(imports):
    """In the game's first pictures the portal's front measured 14 to 17 of 255 and the cloth was blue."""
    from void_arch_surfaces import STRIPS

    preview = {line.targets[0].id: line.value for line in ast.parse((MODELS / "object_models.py").read_text(encoding="utf-8")).body
               if isinstance(line, ast.Assign) and isinstance(line.targets[0], ast.Name)}
    for name in ("GLOWS", "SAME_PICTURES", "LIGHTER", "WET", "SEAM", "FADED"):
        assert ast.literal_eval(preview[name]) == getattr(imports, name), name
    # NOT THE BLACK OF THE TEAR, and nothing that lies between two strips. They are counted from the picture's foot.
    parts = dict(zip(("horn", "skin", "stone"), imports.LIGHTER["void_arch"], strict=True))
    assert {word: (round(1 - bottom, 6), round(1 - top, 6)) for word, (top, bottom, *_) in parts.items()} == {word: STRIPS[word] for word in parts}
    assert imports.WET["void_arch"][:2] == parts["skin"][:2]
    assert min(*parts["stone"][2], *parts["horn"][2]) > 1 and min(parts["stone"][3], parts["horn"][3]) > 0
    # ITS SKIN IS THE VOIDLING'S: dark, and bluer than it is red. As light as the stone it looked like plaster in the game.
    red, green, blue = parts["skin"][2]
    assert red < green < blue < 1 and parts["skin"][3] == 0
    assert imports.set_of("Void_Portal_arch") == "void_arch" != imports.set_of("Void_GraspingTentacles_slab1")


def test_the_light_out_of_the_tear_lies_on_its_edge_and_nowhere_else():
    """A corner's alpha below 1 is where the material puts it."""
    import portal_shapes

    def lit(pile):
        corners = np.vstack(pile.corners)
        spots = [(corners[at], 1 - float(colour[3])) for face, colours in zip(pile.faces, pile.colours, strict=True) for at, colour in zip(face, colours, strict=True)]
        return np.array([spot for spot, _ in spots]), np.array([light for _, light in spots])

    for state in portal_shapes.TEAR:
        for side in (-1, 1):
            places, light = lit(portal_shapes.curtain(side, state))
            off = side * places[:, 1] + portal_shapes.ROOT
            assert light.max() > 0.8 and light.min() == 0 and np.all(light <= 1)
            # THE STONE'S SIDE of the skin is dark, whatever the tear does.
            assert np.all(light[off > 0.93 * portal_shapes.INNER] == 0)
    # THE ARCH is thinned by Blender and cannot be asked here.
    for pile in (portal_shapes.dark(), portal_shapes.arm(1)):
        assert np.all(lit(pile)[1] == 0)


def test_no_set_takes_pictures_that_another_script_made(imports):
    """`pictures` uses one that is in the game already: Death's own set had the name of the graves' pictures, and would have worn those."""
    content = ROOT / "game" / "Content" / "Models"
    places = {"war": "WarThings", "wagon": "WarThings", "death": "DeathThings", "void": "VoidThings", "demon": "DemonicThings", "rift": "DemonicThings"}
    for first, title in imports.MATERIALS.items():
        begins = f"T_{title.removeprefix('M_')}_"
        there = {file.stem.removeprefix(begins) for file in (content / places[first.split("_")[0]]).glob(f"{begins}*.uasset")}
        assert there in (set(), {"colour", "normal", "orm"}), first


def test_the_sign_of_life_has_the_name_and_the_place_the_code_sets(imports):
    code = (DUNGEON / "CataclysmPlacedThingLook.h").read_text(encoding="utf-8")
    assert f'LifeParameter = TEXT("{imports.LIFE_PARAMETER}")' in code
    assert f"LifeDataIndex = {imports.LIFE_INDEX};" in code


def test_blood_is_red_where_the_games_camera_sees_it_mirror_the_sun():
    """The altar's full basin was white there, and half full light brown: a flat pool, and the camera stands where it throws the sun back."""
    import demon_surfaces

    texts = [(MODELS / name).read_text(encoding="utf-8") for name in ("object_import.py", "object_models.py")]
    found = [re.search(r"^BLOOD_ROUGHER, WET_SMOOTHER, BLOOD_TAKES, WET_GIVES_BACK = (.+)$", text, re.M) for text in texts]
    assert all(found) and found[0][1] == found[1][1], "the game and the preview show the same blood"
    rougher, smoother, takes, back = ast.literal_eval(found[0][1])
    colour, _, rough, _ = demon_surfaces.blood()
    red, green = float(np.median(colour[..., 0])), float(np.median(colour[..., 1]))
    for wet in (0.0, 1.0):
        # Per unit of sunlight, straight in the mirrored ray: the base colour's share, and Unreal's highlight (GGX, 0.08 times the specular).
        width = (float(rough.min()) + rougher - wet * smoother) ** 2
        mirrored = 0.08 * (0.5 - takes * (1.0 - wet * back)) / (math.pi * width**2) / 4
        seen = [share / math.pi + mirrored for share in (red, green)]
        assert seen[0] > 3 * seen[1], f"wetness {wet}: {seen}"
