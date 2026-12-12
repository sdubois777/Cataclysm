"""`tools/measure_greystone_clips.py`, checked without the editor.

WHY THIS EXISTS. That script measures the War boss's Greystone body, helm and clips inside the Unreal
editor (`docs/Proposal_War_Cataclysm_Boss.md`, "What happens next", item 2). The editor never runs in
continuous integration, and the Greystone pack is gitignored, so nothing else would notice:

* a clip the proposal's attack table names that the script does not measure, so the run comes back
  without the one figure the Warlord's attack needs;
* the script starting to write, save or set something, when the run is scheduled on the promise that
  it reads and writes nothing in the project;
* `tools/measure_attack_impact.py` losing a function the script borrows by name, which would surface
  only as a FAILED line in the editor's log after the lock had been taken;
* its pure helpers (which bone is near the head, how far the root travels, where the helm was
  modelled) giving a wrong answer that reads like a measurement.

The helpers are run here in the system Python: the script is read without its last line, `main()`,
with a stand-in for the `unreal` module, the same way the script itself reads
`tools/measure_attack_impact.py`.
"""

from __future__ import annotations

import ast
import pathlib
import re
import sys
import types

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPT = REPO_ROOT / "tools" / "measure_greystone_clips.py"
RULES = REPO_ROOT / "tools" / "measure_attack_impact.py"
PROPOSAL = REPO_ROOT / "docs" / "Proposal_War_Cataclysm_Boss.md"
PACK = REPO_ROOT / "game" / "Content" / "ParagonGreystone"

#: Calls that change an asset, a file or a property. The script may make none of them.
WRITING_CALLS = {
    "save_asset", "save_loaded_asset", "save_loaded_assets", "save_directory", "save_package",
    "set_editor_property", "set_editor_properties", "delete_asset", "delete_directory", "rename_asset",
    "duplicate_asset", "import_asset_tasks", "write_text", "write_bytes", "mkdir", "unlink",
    "rmtree", "copy", "copyfile", "move", "remove", "add_socket", "set_material",
}


@pytest.fixture(scope="module")
def script():
    """The script's names, read without running `main()`, with a stand-in `unreal` module."""
    source = SCRIPT.read_text(encoding="utf-8").rstrip()
    assert source.endswith("main()"), "the script must end with main() so it can be read without running"
    saved = sys.modules.get("unreal")
    sys.modules["unreal"] = types.ModuleType("unreal")
    try:
        names = {"__name__": "measure_greystone_clips"}
        exec(compile(source[: -len("main()")], str(SCRIPT), "exec"), names)  # noqa: S102 - this repository's file
    finally:
        if saved is None:
            del sys.modules["unreal"]
        else:
            sys.modules["unreal"] = saved
    return types.SimpleNamespace(**{k: v for k, v in names.items() if not k.startswith("__")})


# ---- the pure helpers ----

@pytest.mark.parametrize("name", ["head", "neck_01", "mask_geo", "Helm_Socket", "jaw", "FX_Head"])
def test_a_name_near_the_head_is_recognised(script, name):
    assert script.is_near_the_head(name)


@pytest.mark.parametrize("name", ["root", "pelvis", "hand_r", "weapon_r", "spine_03", "shield_l", "rear_cloth_1_l"])
def test_a_name_away_from_the_head_is_not(script, name):
    assert not script.is_near_the_head(name)


def test_ground_travel_leaves_height_out(script):
    # Up 80 cm and back down, and 30 cm forward then 40 cm sideways: 50 cm from the start across the ground.
    net, furthest = script.ground_travel([(0.0, 0.0, 0.0), (30.0, 0.0, 80.0), (30.0, 40.0, 0.0)])
    assert net == pytest.approx(50.0)
    assert furthest == pytest.approx(50.0)


def test_ground_travel_reports_a_body_that_goes_out_and_comes_back(script):
    net, furthest = script.ground_travel([(0.0, 0.0, 0.0), (120.0, 0.0, 0.0), (5.0, 0.0, 0.0)])
    assert net == pytest.approx(5.0)
    assert furthest == pytest.approx(120.0)


def test_ground_travel_of_nothing_is_nothing(script):
    assert script.ground_travel([]) == (0.0, 0.0)


HEAD = {"bone head": (0.0, 2.0, 170.0), "bone neck_01": (0.0, 0.0, 155.0), "bone mask_geo": (0.0, 12.0, 172.0)}


def test_a_helm_centred_on_its_own_origin_goes_on_a_bone_as_it_is(script):
    verdict, nearest, _ = script.where_the_helm_was_modelled((1.0, -2.0, 3.0), HEAD)
    assert verdict.startswith("at its own origin")
    assert nearest == "bone neck_01"


def test_a_helm_modelled_at_head_height_names_the_nearest_bone(script):
    verdict, nearest, gap = script.where_the_helm_was_modelled((0.0, 10.0, 173.0), HEAD)
    assert verdict.startswith("in the body's space")
    assert nearest == "bone mask_geo"
    assert gap == pytest.approx((4.0 + 1.0) ** 0.5)


def test_a_helm_away_from_its_origin_with_no_head_bone_says_so(script):
    verdict, nearest, gap = script.where_the_helm_was_modelled((0.0, 0.0, 170.0), {})
    assert "no head bone" in verdict
    assert nearest is None and gap is None


# ---- what it measures ----

def clip_column_names():
    """Every clip name in the Clip column of the proposal's table "The attacks and mechanics"."""
    text = PROPOSAL.read_text(encoding="utf-8")
    start = text.index("## The attacks and mechanics")
    table = text[start: text.index("**Each mechanic in more detail.**", start)]
    rows = [line for line in table.splitlines() if line.startswith("| ") and not line.startswith("| #")]
    names = set()
    for row in rows:
        cells = [cell.strip() for cell in row.strip().strip("|").split("|")]
        if len(cells) < 7 or set(cells[0]) <= {"-"}:
            continue
        clip = cells[6]
        # A name with an underscore (Attack_A_Med, TravelMode_Fwd_Start), or any capitalised name followed by a
        # length (Cast 1.133). The pack's effects (P_Greystone_...) are not clips.
        names.update(re.findall(r"\b[A-Z][A-Za-z0-9]*(?:_[A-Za-z0-9]+)+\b", clip))
        names.update(re.findall(r"\b([A-Z][A-Za-z0-9_]*) \d+\.\d+", clip))
    return {name for name in names if not name.startswith("P_")}


def test_the_proposal_table_is_read():
    names = clip_column_names()
    # Fifteen named in the table on 2026-12-11. Fewer means the reading above broke, not that the table shrank.
    assert len(names) >= 15, sorted(names)
    assert {"Attack_A_Med", "Cast", "TravelMode_Fwd_Start", "Ultimate_Part2"} <= names


def test_every_clip_the_proposal_names_is_measured(script):
    measured = set(script.ATTACKS) | set(script.MOVERS) | {script.CONTROL}
    missing = sorted(clip_column_names() - measured)
    assert not missing, "the proposal's attack table names clips the script does not measure: {0}".format(missing)


def test_no_clip_is_measured_twice(script):
    names = list(script.ATTACKS) + list(script.MOVERS) + [script.CONTROL]
    assert len(names) == len(set(names))


# ---- what it changes ----

def test_the_script_writes_saves_and_sets_nothing():
    tree = ast.parse(SCRIPT.read_text(encoding="utf-8"))
    found = []
    for node in ast.walk(tree):
        if isinstance(node, ast.Call):
            func = node.func
            name = func.attr if isinstance(func, ast.Attribute) else getattr(func, "id", None)
            if name in WRITING_CALLS:
                found.append("{0} on line {1}".format(name, node.lineno))
            if name == "open":
                found.append("open on line {0}".format(node.lineno))
    assert not found, "the script must read and report only: {0}".format(found)


def test_the_borrowed_rules_still_exist():
    source = RULES.read_text(encoding="utf-8").rstrip()
    assert source.endswith("main()")
    defined = {node.name for node in ast.parse(source).body if isinstance(node, ast.FunctionDef)}
    script = SCRIPT.read_text(encoding="utf-8")
    borrowed = set(re.findall(r'rules\["(\w+)"\]', script))
    assert borrowed == {"report", "control", "positions"}, borrowed
    assert borrowed <= defined, sorted(borrowed - defined)


# ---- the pack, where it is ----

def test_every_asset_and_clip_it_loads_is_in_the_pack(script):
    if not PACK.is_dir():
        pytest.skip("the ParagonGreystone pack is not in this checkout ({0}); it is gitignored".format(PACK))
    content = REPO_ROOT / "game" / "Content"
    for path in (script.BODY, script.HELM):
        package = path.split(".")[0]
        assert (content / (package[len("/Game/"):] + ".uasset")).is_file(), path
    folder = content / script.FOLDER[len("/Game/"):]
    for name in list(script.ATTACKS) + list(script.MOVERS) + [script.CONTROL]:
        assert (folder / (name + ".uasset")).is_file(), name
