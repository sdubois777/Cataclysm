"""The MetaHuman trial's promises that can be kept without the editor: where it writes, what it never calls, and that a
step which fails costs only itself. Its editor part has not run anywhere; nothing here says it works."""

import json
import pathlib
import re
import sys
import types

import pytest

TOOLS = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))

import metahuman_trial  # noqa: E402
import unreal_build  # noqa: E402

SOURCE = (TOOLS / "metahuman_trial.py").read_text(encoding="utf-8")


def test_it_refuses_a_folder_inside_a_repository(capsys):
    assert metahuman_trial.main(["--folder", str(TOOLS / "tests" / "metahuman_out")]) == 2
    assert "inside a git repository" in capsys.readouterr().out
    assert not (TOOLS / "tests" / "metahuman_out").exists()


def test_it_refuses_a_checkout_that_is_not_built(tmp_path, capsys):
    project = tmp_path / "game" / "Cataclysm.uproject"
    project.parent.mkdir()
    project.write_text("{}", encoding="utf-8")
    assert metahuman_trial.main(["--project", str(project), "--folder", str(tmp_path / "out")]) == 2
    assert "no built editor module" in capsys.readouterr().out
    assert not (tmp_path / "out").exists()


def test_it_refuses_when_its_content_folder_is_already_there(tmp_path, capsys):
    project = tmp_path / "game" / "Cataclysm.uproject"
    (project.parent / "Binaries" / "Win64").mkdir(parents=True)
    (project.parent / "Binaries" / "Win64" / "UnrealEditor-Cataclysm.dll").write_bytes(b"")
    (project.parent / "Content" / metahuman_trial.TRIAL).mkdir(parents=True)
    assert metahuman_trial.main(["--project", str(project), "--folder", str(tmp_path / "out")]) == 2
    assert "exists already" in capsys.readouterr().out
    assert (project.parent / "Content" / metahuman_trial.TRIAL).is_dir()


def test_the_command_switches_the_plugins_on_by_the_command_line_and_sets_no_time_limit(tmp_path):
    line = metahuman_trial.command(tmp_path / "Cataclysm.uproject", tmp_path, unreal_build.EDITOR_CMD, unreal_build.MCP_SERVER_OFF)
    assert f"-EnablePlugins={','.join(metahuman_trial.PLUGINS)}" in line
    assert f"-ExecutePythonScript={TOOLS / 'metahuman_trial.py'}" in line and "-unattended" in line and "-RenderOffscreen" in line
    assert not [part for part in line if part.startswith("-run=")]      # a commandlet has no windows, and export_geometry needs them
    assert not [part for part in line if "timeout" in part.lower()]
    assert "timeout=" not in SOURCE.split("def main(")[1]


def test_every_plugin_it_switches_on_is_in_this_engine():
    plugins = unreal_build.ENGINE_ROOT / "Engine" / "Plugins"
    if not plugins.is_dir():
        pytest.skip(f"no engine at {plugins}")
    there = {path.stem for path in plugins.rglob("*.uplugin")}
    assert not [name for name in metahuman_trial.PLUGINS if name not in there]


def test_it_never_calls_the_net_never_signs_in_and_never_saves():
    code = re.sub(r'"""(?:.|\n)*?"""', "", SOURCE)
    for call in ("request_auto_rigging(", "request_texture_sources(", "login(", "sign_in(", "save_asset(", "save_loaded_asset(",
                 "save_directory(", "save_packages(", "save_dirty_packages(", "save_current_level(", "urlopen(", "requests."):
        assert call not in code, call


def test_a_step_that_fails_or_stops_is_written_down_and_the_next_one_still_runs(tmp_path, monkeypatch):
    monkeypatch.setattr(metahuman_trial, "unreal", types.SimpleNamespace(log=lambda *_: None))
    trial = metahuman_trial.Trial(tmp_path)

    def stops():
        raise metahuman_trial.Stop("needs a sign-in")

    assert trial.step("one", lambda: "fine") is True
    assert trial.step("two", lambda: 1 / 0) is False
    assert trial.step("three", stops) is False
    assert trial.step("four", lambda: None) is True
    record = json.loads((tmp_path / "steps.json").read_text(encoding="utf-8"))
    assert [entry["result"] for entry in record] == ["worked", "failed", "STOPPED, needs a sign-in or the net", "worked"]
    assert "ZeroDivisionError" in record[1]["note"] and record[1]["trace"]
    text = (tmp_path / "steps.txt").read_text(encoding="utf-8")
    assert "2. two: FAILED" in text and "3. three: STOPPED" in text and "needs a sign-in" in text


def test_the_build_step_stops_instead_of_asking_epics_service(tmp_path, monkeypatch):
    """A character that is not rigged: the plug-in says no, and the step stops without a build and without a request."""
    asked = []

    class Subsystem:
        def can_build_meta_human(self, *arguments):
            asked.append("can")
            return False

        def __getattr__(self, name):
            asked.append(name)
            raise AttributeError(name)

    parameters = types.SimpleNamespace()
    fake = types.SimpleNamespace(
        log=lambda *_: None, MetaHumanCharacterEditorBuildParameters=lambda: parameters,
        MetaHumanDefaultPipelineType=types.SimpleNamespace(OPTIMIZED="optimized"),
        MetaHumanQualityLevel=types.SimpleNamespace(MEDIUM="medium"))
    monkeypatch.setattr(metahuman_trial, "unreal", fake)
    trial = metahuman_trial.Trial(tmp_path)
    trial.sub, trial.characters = Subsystem(), {"Athletic": object()}
    assert trial.step("built", lambda: trial.the_build("Athletic")) is False
    assert trial.steps[-1]["result"].startswith("STOPPED")
    assert parameters.pipeline_type == "optimized" and parameters.pipeline_quality == "medium"
    assert not [name for name in asked if name.startswith(("request", "build"))]
