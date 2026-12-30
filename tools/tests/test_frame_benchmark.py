"""tools/frame_benchmark.py: what it reads out of the engine's CSV, and when it says a run is no good.

NOTHING HERE STARTS THE GAME OR TOUCHES THE REAL LOCK. The game is a small
Python script that writes the log a run would.
"""

from __future__ import annotations

import pathlib
import re
import sys

import frame_benchmark as bench
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]

HEADER = "EVENTS,FrameTime,GameThreadTime,GPUTime,CataclysmBenchmark/Measured,Exclusive/GameThread/Animation"


def write(path: pathlib.Path, lines: list[str]) -> pathlib.Path:
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return path


@pytest.fixture
def capture(tmp_path: pathlib.Path) -> bench.Capture:
    """Two warm-up frames, then a hundred measured ones of 1 to 100 ms, with a column first seen on the last."""
    rows = [",500,400,9,0,1", "a event,300,200,9,0,1"]
    rows += [f",{number},{number / 2},4,1,2" for number in range(1, 100)]
    rows.append(",100,50,4,1,22,7")
    end = [HEADER + ",Exclusive/GameThread/Physics", "[Platform],Windows,[HasHeaderRowAtEnd],1"]
    return bench.read_capture(write(tmp_path / "a.csv", [HEADER, *rows, *end]))


def test_the_warm_up_is_kept_out_of_the_measured_figures(capture: bench.Capture) -> None:
    assert len(capture.part(True)) == 100
    assert len(capture.part(False)) == 2
    assert bench.headline(capture)["FrameTime"].worst == 100
    assert bench.headline(capture, measured=False)["FrameTime"].worst == 500


def test_the_percentiles_are_between_neighbours(capture: bench.Capture) -> None:
    frame = bench.headline(capture)["FrameTime"]
    assert frame.median == pytest.approx(50.5)
    assert frame.p95 == pytest.approx(95.05)
    assert frame.p99 == pytest.approx(99.01)


def test_a_column_first_seen_late_is_nought_before_it(capture: bench.Capture) -> None:
    physics = capture.column("Exclusive/GameThread/Physics")
    assert physics is not None
    assert physics[-1] == 7
    assert set(physics[:-1]) == {0.0}
    assert capture.metadata["platform"] == "Windows"


def test_a_missing_column_is_said_to_be_missing(capture: bench.Capture) -> None:
    assert bench.headline(capture)["RenderThreadTime"] is None
    assert re.search(r"render thread\s+not in this capture", bench.report(capture))


def test_costs_are_ranked_by_their_mean(capture: bench.Capture) -> None:
    assert [name for name, _, _ in bench.costs(capture)] == [
        "Exclusive/GameThread/Animation", "Exclusive/GameThread/Physics"]


def test_the_interfaces_parts_are_costs_and_its_count_of_creatures_is_not(tmp_path: pathlib.Path) -> None:
    """`CataclysmHud/NearTheScreen` is a number of creatures, so among the costs it would read as milliseconds."""
    header = HEADER + ",CataclysmHud/GameThread/StatusLines,CataclysmHud/NearTheScreen"
    parts = bench.read_capture(write(tmp_path / "h.csv", [header, ",20,10,4,1,2,3,40"]))
    assert [name for name, _, _ in bench.costs(parts)] == [
        "CataclysmHud/GameThread/StatusLines", "Exclusive/GameThread/Animation"]


def test_a_cost_met_in_few_frames_is_also_given_for_those_frames(capture: bench.Capture) -> None:
    """A save is in few frames, so its mean over all of them hides what it does to the ones it is in."""
    line = next(line for line in bench.report(capture).splitlines() if line.startswith("Exclusive/GameThread/Physics"))
    assert line.split()[1:] == ["0.070", "0.070", "1", "7.000"]


def test_a_stall_names_the_cost_that_was_above_its_usual(capture: bench.Capture) -> None:
    number, length, over = bench.stalls(capture)[-1]
    assert (number, length) == (99, 100)
    assert over[0] == ("Exclusive/GameThread/Animation", 20.0)


@pytest.mark.parametrize("late", [0, 1])
def test_a_stall_names_the_costs_of_its_own_frame(tmp_path: pathlib.Path, late: int) -> None:
    """Unreal 5.8 writes a frame's length one row below its costs; a version that does not is read rightly too."""
    animation = [10.0, 12.0, 80.0, 12.0, 12.0, 10.0]
    # A LENGTH IS ITS FRAME'S COSTS AND A LITTLE MORE. One row late, the first is the time before the recording began.
    lengths = [2000.0] * late + [cost + 0.2 for cost in animation]
    rows = [f",{length},9,4,1,{cost}" for length, cost in zip(lengths, animation, strict=False)]
    read = bench.read_capture(write(tmp_path / "l.csv", [HEADER, *rows]))
    assert read.column("FrameTime") == [cost + 0.2 for cost in animation][:len(animation) - late]
    assert bench.stalls(read) == [(2, 80.2, [("Exclusive/GameThread/Animation", 68.0)])]


def test_a_comparison_gives_the_change_and_its_share(tmp_path: pathlib.Path) -> None:
    before = bench.read_capture(write(tmp_path / "b.csv", [HEADER, ",20,10,4,1,2", ",20,10,4,1,2"]))
    after = bench.read_capture(write(tmp_path / "c.csv", [HEADER, ",15,10,4,1,1", ",15,10,4,1,1"]))
    text = bench.compare(before, after)
    assert re.search(r"whole frame, median\s+20\.00\s+15\.00\s+-5\.00\s+-25\.0%", text)
    assert re.search(r"Exclusive/GameThread/Animation\s+2\.000\s+1\.000\s+-1\.000", text)


def test_a_file_that_is_not_the_benchmarks_is_refused(tmp_path: pathlib.Path) -> None:
    with pytest.raises(ValueError, match="FrameTime"):
        bench.read_capture(write(tmp_path / "d.csv", ["a,b", "1,2"]))
    other = bench.read_capture(write(tmp_path / "e.csv", ["FrameTime", "16"]))
    with pytest.raises(ValueError, match="Measured"):
        other.part(True)


def fake_game(tmp_path: pathlib.Path, log: str, code: int) -> tuple[list[str], pathlib.Path]:
    """A command that writes `log` where a run's log goes and exits with `code`."""
    folder = tmp_path / "run1"
    script = write(tmp_path / "game.py", [
        "import pathlib, sys",
        f"at = pathlib.Path({str(folder)!r}) / 'user' / 'Saved' / 'Logs'",
        "at.mkdir(parents=True)",
        f"(at / 'Cataclysm.log').write_text({log!r})",
        f"sys.exit({code})",
    ])
    return [sys.executable, str(script)], folder


SETTINGS = " ".join(f"{name}={value}" for name, value in bench.OWNERS_SETTINGS.items()) + " render_percent=66.1"
GOOD = f"LogCataclysm: FRAME BENCHMARK SETTINGS: {SETTINGS}\nLogCataclysm: FRAME BENCHMARK DONE: 5400 frames"


@pytest.mark.parametrize(("log", "code", "wrong"), [
    (GOOD, 0, None),
    (GOOD, 4, "exited with 4"),
    ("nothing", 0, "does not say the benchmark finished"),
    (GOOD.replace("2560x1080", "1280x720"), 0, "1280x720"),
    (GOOD.replace("window_mode=1", "window_mode=2"), 0, "window_mode was 2 and not 1"),
    (GOOD.replace("sg.ResolutionQuality=0", "sg.ResolutionQuality=100"), 0, "sg.ResolutionQuality was 100 and not 0"),
    (GOOD.replace("sg.ResolutionQuality=0", "sg.ResolutionQuality=0.000000"), 0, None),
    (GOOD.replace(" r.VSync=0", ""), 0, "r.VSync was not logged"),
])
def test_a_run_is_good_only_when_its_exit_its_log_and_its_settings_all_say_so(
        tmp_path: pathlib.Path, log: str, code: int, wrong: str | None) -> None:
    command, folder = fake_game(tmp_path, log, code)
    said = bench.run_once(command, folder)
    if wrong is None:
        assert said is None
    else:
        assert wrong in said


def test_a_run_says_what_the_game_saved_for(tmp_path: pathlib.Path, capsys: pytest.CaptureFixture[str]) -> None:
    saved = "\nLogCataclysm: The run record was written for {}: the character at X=1 Y=2 Z=3 facing 0 on floor 1."
    log = GOOD + saved.format("a fight starting") * 3 + saved.format("a creature dying")
    command, folder = fake_game(tmp_path, log, 0)
    assert bench.run_once(command, folder) is None
    printed = capsys.readouterr().out
    assert "saved 3 times for a fight starting" in printed
    assert "saved 1 times for a creature dying" in printed


def test_a_run_never_writes_over_another(tmp_path: pathlib.Path) -> None:
    command, folder = fake_game(tmp_path, GOOD, 0)
    folder.mkdir()
    write(folder / "kept.txt", ["x"])
    assert "not empty" in bench.run_once(command, folder)


def test_the_command_starts_the_benchmark_in_a_user_folder_of_its_own(tmp_path: pathlib.Path) -> None:
    command = bench.command_for(pathlib.Path("Cataclysm.exe"), tmp_path, ["Cataclysm.ShowSkillBar=0"])
    assert "-CataclysmBenchmark=fight" in command
    assert "-FixedSeed" in command
    assert f"-UserDir={tmp_path.as_posix()}/user/" in command
    assert "-dpcvars=Cataclysm.ShowSkillBar=0" in command
    assert not any(part.startswith("-trace") for part in command)
    assert not any(part.startswith("-CataclysmBenchmarkWeapon") or part == "-nosound" for part in command)


def test_a_named_weapon_and_quiet_reach_the_game(tmp_path: pathlib.Path) -> None:
    command = bench.command_for(pathlib.Path("Cataclysm.exe"), tmp_path, weapon="Demonic_Dagger", quiet=True)
    assert "-CataclysmBenchmarkWeapon=Demonic_Dagger" in command
    assert "-nosound" in command
    assert not any("ChangeTo" in word or "Rest" in word for word in command)


def test_a_change_of_weapon_in_the_fight_reaches_the_game(tmp_path: pathlib.Path) -> None:
    command = bench.command_for(pathlib.Path("Cataclysm.exe"), tmp_path, change_to="Demonic_Dagger", rest=240)
    assert "-CataclysmBenchmarkChangeTo=Demonic_Dagger" in command
    assert "-CataclysmBenchmarkRest=240" in command


def test_the_packs_size_reaches_the_game_only_when_asked_for(tmp_path: pathlib.Path) -> None:
    assert "-CataclysmBenchmarkPack=60" in bench.command_for(pathlib.Path("Cataclysm.exe"), tmp_path, pack=60)
    assert not any("Pack=" in word for word in bench.command_for(pathlib.Path("Cataclysm.exe"), tmp_path))


def test_a_named_floor_reaches_the_game(tmp_path: pathlib.Path) -> None:
    source = (REPO_ROOT / "game/Source/Cataclysm/Dungeon/CataclysmFrameBenchmark.cpp").read_text(encoding="utf-8")
    for floor in ("town", "field", "islands"):
        assert f"-CataclysmBenchmarkFloor={floor}" in bench.command_for(pathlib.Path("Cataclysm.exe"), tmp_path, floor=floor)
        assert f'TEXT("{floor}")' in source
    assert not any("Floor" in word for word in bench.command_for(pathlib.Path("Cataclysm.exe"), tmp_path))


def test_the_tool_and_the_game_spell_the_switches_and_the_file_alike() -> None:
    """The two halves meet only on these words, and a run that misses one records nothing."""
    source = (REPO_ROOT / "game/Source/Cataclysm/Dungeon/CataclysmFrameBenchmark.cpp").read_text(encoding="utf-8")
    for word in ('TEXT("-CataclysmBenchmark=")', 'TEXT("-CataclysmBenchmarkWeapon=")', 'TEXT("-CataclysmBenchmarkOut=")',
                 'TEXT("-CataclysmBenchmarkFloor=")', 'TEXT("-CataclysmBenchmarkChangeTo=")', 'TEXT("-CataclysmBenchmarkRest=")',
                 'TEXT("-CataclysmBenchmarkPack=")', f'TEXT("{bench.CSV_NAME}")',
                 'Scene != TEXT("fight")', "FRAME BENCHMARK SETTINGS: %s", "FRAME BENCHMARK DONE", 'TEXT("-UserDir=")'):
        assert word in source
    for name in bench.OWNERS_SETTINGS:
        assert f'"{name}"' in source or f"{name}=%d" in source, f"the game does not log {name}"
    category, stat = bench.MEASURED.split("/")
    assert f"CSV_CUSTOM_STAT({category}, {stat}," in source
