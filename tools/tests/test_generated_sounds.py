"""The sounds this project makes itself: the files are what the script makes, the game's table states what was measured from
them, and a blow is loudest as it lands."""
import pathlib
import re
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import generate_sounds as sounds  # noqa: E402
import package_game  # noqa: E402

ROW = re.compile(r'\{TEXT\("(\w+)"\),\s*ECataclysmSoundBus::Combat,\s*TEXT\("/Game/Sounds/(\w+)"\),\s*TEXT\("([^"]+)"\),'
                 r'\s*([\d.]+)f, (-[\d.]+)f,')


def held(name):
    path = sounds.FOLDER / f"{name}.wav"
    if path.read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip(f"{path.name} is a Git LFS pointer in this checkout, not the recording")
    return sounds.read(path)


def rows():
    text = (ROOT / "game" / package_game.SOUND_TABLE).read_text(encoding="utf-8")
    return {name: ([start + end for end in ends.split()], float(seconds), float(loudest))
            for name, start, ends, seconds, loudest in ROW.findall(text)}


@pytest.mark.parametrize("name", sorted(sounds.SOUNDS))
def test_the_file_is_what_the_script_makes(name):
    assert sounds.same(held(name), sounds.recording(name))


def test_the_game_plays_every_one_of_them_and_no_other():
    assert all(len(files) >= 4 for files, _, _ in rows().values()), "one file repeated three times a second is heard as a repeat"
    assert sorted(name for files, _, _ in rows().values() for name in files) == sorted(sounds.SOUNDS)


@pytest.mark.parametrize("cue", sorted(rows()))
def test_the_table_states_what_the_files_measure(cue):
    files, seconds, loudest = rows()[cue]
    recordings = [held(name) for name in files]
    assert max(len(r) for r in recordings) / sounds.RATE == pytest.approx(seconds, abs=0.006)
    assert max(sounds.loudest(r, 0.1)[0] for r in recordings) == pytest.approx(loudest, abs=0.06)


@pytest.mark.parametrize("name", rows()["Combat_Hit"][0])
def test_a_blow_is_loudest_within_three_hundredths_of_a_second(name):
    """The loudest five thousandths of a second end within 0.03 s of the start, so the sound comes with the blow."""
    assert sounds.loudest(held(name), 0.005)[1] <= 0.03
