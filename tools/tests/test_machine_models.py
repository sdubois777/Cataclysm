"""The models of War's machines and of the common devices: the import script, the table and the picture script name the same."""
from __future__ import annotations

import ast
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import body_shots  # noqa: E402

CODE = ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"


def named_by_the_import(constant: str) -> set[str]:
    """Read out of the script's text: it runs only inside the editor."""
    for line in ast.parse((ROOT / "tools" / "import_machines.py").read_text(encoding="utf-8")).body:
        if isinstance(line, ast.Assign) and line.targets[0].id == constant:
            return {f"{thing}_{part}" for thing, parts in ast.literal_eval(line.value).items() for part in parts.split()}
    raise AssertionError(f"import_machines.py has no {constant}")


def named_in(files: list[str], macro: str) -> set[str]:
    return {name for file in files for name in re.findall(rf'{macro}\("(\w+)"\)', (CODE / file).read_text(encoding="utf-8"))}


def test_every_model_of_war_the_code_shows_is_imported_and_none_is_left_over():
    # THE PICTURE COMMAND SHOWS THE THREE THINGS no skill's code puts on the floor yet.
    shown = named_in(["CataclysmMinionBodiesWar.cpp", "CataclysmBodyShots.cpp"], "CATACLYSM_WAR")
    assert shown == named_by_the_import("MACHINES")
    assert len(shown) == 63


def test_every_common_device_the_code_shows_is_imported_and_none_is_left_over():
    assert named_in(["CataclysmMinionBodiesCommon.cpp"], "CATACLYSM_DEVICE") == named_by_the_import("HAND_DEVICES")


def test_the_light_of_the_devices_has_the_name_the_code_sets():
    script = (ROOT / "tools" / "import_machines.py").read_text(encoding="utf-8")
    code = (CODE / "CataclysmMinionBodies.cpp").read_text(encoding="utf-8")
    name = re.search(r'LightParameter\(TEXT\("(\w+)"\)\)', code)
    assert name and f'LIGHT_PARAMETER = "{name[1]}"' in script


def test_the_models_are_in_the_packaged_game():
    config = (ROOT / "game" / "Config" / "DefaultGame.ini").read_text(encoding="utf-8")
    assert '+DirectoriesToAlwaysCook=(Path="/Game/Models")' in config


def waited(played_for: float) -> tuple[bool, float]:
    """Whether pictures may be taken, and after how many seconds, when the game is closed after `played_for`."""
    clock = [0.0]

    def sleep(seconds: float) -> None:
        clock[0] += seconds

    return body_shots.wait_until_nobody_plays(lambda: clock[0] < played_for, lambda: clock[0], sleep), clock[0]


def test_pictures_wait_until_nobody_has_played_for_a_minute():
    may, after = waited(played_for=100.0)
    assert may and 155.0 <= after <= 165.0


def test_pictures_are_given_up_while_somebody_goes_on_playing():
    may, after = waited(played_for=100_000.0)
    assert not may and after < 920.0
