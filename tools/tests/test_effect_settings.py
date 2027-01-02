"""A made effect is not taken for current when its settings have changed since (`tools/effect_settings.py`)."""
from __future__ import annotations

import concurrent.futures
import importlib.util
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("effect_settings", ROOT / "tools" / "effect_settings.py")
SETTINGS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(SETTINGS)
#: HOW MANY WERE MADE BEFORE THE MARKS BEGAN (`null` in the file), counted when the looks of the four Cataclysms came together. IT ONLY GETS LOWER: an effect
#: that is made again gets its mark by itself, and this number follows.
WITHOUT_A_MARK = 116


def test_no_made_effect_is_older_than_its_settings():
    older, unknown = SETTINGS.judged(SETTINGS.settings())
    assert not older, "delete these files with `python tools/effect_settings.py delete-older` and make them again"
    listed = sorted(name for name, one in SETTINGS.recorded().items() if one is None)
    assert unknown == listed, "an effect made without the shared `build()`: compare its settings and `python tools/effect_settings.py record` it, or make it again"
    assert len(listed) <= WITHOUT_A_MARK, "the list of those made before the marks only gets shorter"
    assert set(SETTINGS.recorded()) <= set(SETTINGS.settings()), "a mark of an effect that no script makes"


def test_the_effects_of_enemies_are_read_too_and_no_two_effects_share_a_name():
    """The marks of 31 effects of Death's last boss and War's Commander belonged to no script until 2027-01-01, because those of enemies were not read."""
    assert {"NS_Abomination_Fall", "NS_Commander_Line", "NS_Mortar_Fire", "NS_Trebuchet_Strike"} <= set(SETTINGS.settings())
    names = [file.stem for folder in SETTINGS.FILES for file in folder.glob("*.uasset")]
    assert len(names) == len(set(names)) > 300


def test_no_effect_keeps_a_word_that_was_to_be_filled_in():
    """`torn` leaves UPWARD for `rising` to fill in. One effect was made without it on 2026-12-24: the engine could not compile it, and drew nothing at all."""
    left = [(name, emitter) for name, emitters in SETTINGS.settings().items() for emitter, spec in emitters.items() if "UPWARD" in str(spec)]
    assert not left, "give it to `rising` with how fast it goes up"


def test_a_changed_number_makes_a_made_effect_older(tmp_path):
    made, old, new = tmp_path / "made.json", {"Dust": {"burst": 3}}, {"Dust": {"burst": 4}}
    (tmp_path / "NS_One.uasset").touch()
    assert SETTINGS.judged({"NS_One": old, "NS_Not_Made": old}, (tmp_path,), made) == ([], ["NS_One"])
    assert not SETTINGS.is_older("NS_One", new, made), "nobody knows what it was made from"
    made.write_text('{"NS_One": null}', encoding="utf-8")
    assert SETTINGS.judged({"NS_One": new}, (tmp_path,), made) == ([], ["NS_One"]) and not SETTINGS.is_older("NS_One", new, made), "made before the marks began"
    SETTINGS.record({"NS_One": SETTINGS.mark(old)}, made)
    assert SETTINGS.judged({"NS_One": old}, (tmp_path,), made) == ([], []) and not SETTINGS.is_older("NS_One", old, made)
    assert SETTINGS.judged({"NS_One": new}, (tmp_path,), made) == (["NS_One"], []) and SETTINGS.is_older("NS_One", new, made)
    assert SETTINGS.mark({"A": {}, "B": {}}) != SETTINGS.mark({"B": {}, "A": {}}), "an effect is built in the order of its emitters"


def test_editors_that_write_at_the_same_moment_lose_no_mark(tmp_path):
    made = tmp_path / "made.json"
    with concurrent.futures.ThreadPoolExecutor(8) as several:
        list(several.map(lambda number: SETTINGS.record({f"NS_{number}": "x"}, made), range(40)))
    assert len(SETTINGS.recorded(made)) == 40 and not made.with_suffix(".lock").exists()


def test_an_editor_that_reads_while_another_writes_never_finds_half_a_file(tmp_path):
    made = tmp_path / "made.json"
    SETTINGS.record({f"NS_{number}": "x" * 16 for number in range(400)}, made)
    with concurrent.futures.ThreadPoolExecutor(2) as several:
        writing = several.submit(lambda: [SETTINGS.record({"NS_0": str(turn)}, made) for turn in range(60)])
        read = [len(SETTINGS.recorded(made))]
        while not writing.done():
            read.append(len(SETTINGS.recorded(made)))
    writing.result()
    assert set(read) == {400} and len(read) > 20
    assert [path.name for path in tmp_path.iterdir()] == ["made.json"]


def test_the_maker_refuses_an_older_file_and_records_what_it_makes():
    maker = (ROOT / "tools/generate_skill_effects.py").read_text(encoding="utf-8")
    build = maker[maker.index("def build() -> None:"):]
    assert build.index("effect_settings.is_older(") < build.index("is there already.") < build.index("system.save()") < build.index("effect_settings.record(")
