"""Which settings each made effect was made from, so that one whose settings have changed since is not taken for current.

    python tools/effect_settings.py list                  # every made effect that is older than its settings, or not recorded
    python tools/effect_settings.py delete-older          # delete the files of those that are older, so the next run makes them again
    python tools/effect_settings.py record NAME [NAME..]  # write down that these files were made from the settings of now

WHY. `build()` in `tools/generate_skill_effects.py` leaves out every effect whose file is there. Six of Death's effects were changed after they had been made
and kept their old files, and nobody was told (found on 2026-12-23). Now `build()` writes the mark of the settings beside the name of each effect it makes
(`MADE`), and refuses to go on when a file is older than its settings. `tools/tests/test_effect_settings.py` says it on GitHub too.

AN EFFECT WITHOUT A MARK, `null` in that file, was made before the marks began. Nobody knows from which settings, and none is given a mark for having a
file: it gets one when it is made again, or when somebody has compared its settings and writes `record`. That list was written once, on 2026-12-24, when the
looks of the four Cataclysms came together, and only gets shorter.

WHAT THE MARK COVERS: the emitters of the effect, as the scripts state them. Not the materials, and not the code that turns settings into an effect.

Pure Python, because the tests and the editor both use it. Only the command line loads the scripts with the settings, with nothing behind `unreal`.
"""
from __future__ import annotations

import contextlib
import hashlib
import importlib
import json
import pathlib
import sys
import time
from collections.abc import Callable, Iterable, Iterator, Mapping
from typing import Any
from unittest import mock

ROOT = pathlib.Path(__file__).resolve().parents[1]
#: The mark of every made effect, one line for each, so that two branches that made different ones can be merged.
MADE = ROOT / "tools" / "skill_effects_made_from.json"
#: Where the made effects lie: those of skills, and since 2027-01-01 those of enemies. No two effects share a name.
FILES = tuple(ROOT / "game" / "Content" / "Effects" / "Systems" / kind for kind in ("Skills", "Enemies"))
#: The scripts that make effects with the shared `build()`: seven for skills, two for enemies.
SCRIPTS = ("generate_skill_effects", "generate_void_effects", "generate_void_dagger", "generate_death_effects", "generate_war_effects", "generate_war_greatsword", "generate_war_spear",
           "generate_enemy_effects", "generate_siege_effects")
#: How long one editor waits for another that writes its own mark. Writing takes a few thousandths of a second.
WAITS_SECONDS = 20.0


def mark(emitters: Mapping) -> str:
    """The same for the same settings, on every machine. THE ORDER OF THE EMITTERS COUNTS: the effect is built in it."""
    return hashlib.sha256(json.dumps(list(emitters.items()), sort_keys=True, default=repr).encode("utf-8")).hexdigest()[:16]


def when_windows_lets(do: Callable[[], Any]) -> Any:
    """WINDOWS REFUSES a file that another program opens or puts in its place at that moment."""
    until = time.monotonic() + WAITS_SECONDS
    while True:
        try:
            return do()
        except PermissionError:
            if time.monotonic() > until:
                raise
            time.sleep(0.01)


def recorded(made: pathlib.Path = MADE) -> dict[str, str | None]:
    """The mark of each effect, and None for one that was made before the marks began."""
    return json.loads(when_windows_lets(lambda: made.read_text(encoding="utf-8"))) if made.is_file() else {}


def is_older(name: str, emitters: Mapping, made: pathlib.Path = MADE) -> bool:
    """Whether its file was made from other settings than these. False for one that nobody recorded: then nobody knows."""
    return recorded(made).get(name) not in (None, mark(emitters))


@contextlib.contextmanager
def alone(made: pathlib.Path) -> Iterator[None]:
    """Up to three editors make effects at once, and each writes into the same file."""
    lock, until = made.with_suffix(".lock"), time.monotonic() + WAITS_SECONDS
    while True:
        try:
            lock.open("x").close()
            break
        # WINDOWS REFUSES a file that another program is deleting at that moment, with the second of these.
        except (FileExistsError, PermissionError):
            if time.monotonic() > until:
                raise TimeoutError(f"{lock} is still there after {WAITS_SECONDS:.0f} seconds. Delete it if nothing makes effects now.") from None
            time.sleep(0.05)
    try:
        yield
    finally:
        lock.unlink()


def record(marks: Mapping[str, str], made: pathlib.Path = MADE) -> None:
    with alone(made):
        # BESIDE IT AND THEN IN ITS PLACE, so that an editor that reads at this moment never finds half a file.
        whole = made.with_suffix(".new")
        whole.write_text(json.dumps({**recorded(made), **marks}, indent=1, sort_keys=True) + "\n", encoding="utf-8")
        when_windows_lets(lambda: whole.replace(made))


def settings() -> dict[str, Mapping]:
    """The emitters of every effect, read from the scripts without an editor."""
    sys.path.insert(0, str(ROOT / "tools"))
    # THE SCRIPTS ARE LET GO AGAIN: loaded with nothing behind `unreal` they are of no use to anybody else.
    with mock.patch.dict(sys.modules, {"unreal": mock.MagicMock()}):
        for name in ("generate_effect_materials", *SCRIPTS):
            sys.modules.pop(name, None)
        # A SCRIPT BY A SCRIPT, because each of them is free to put its own table in the shared one's place.
        return {name: emitters for script in SCRIPTS for name, emitters in importlib.import_module(script).SYSTEMS.items()}


def file_of(name: str, files: Iterable[pathlib.Path] = FILES) -> pathlib.Path | None:
    """The made file of an effect, None where none is made yet."""
    return next((file for folder in files if (file := folder / f"{name}.uasset").is_file()), None)


def judged(systems: Mapping[str, Mapping], files: Iterable[pathlib.Path] = FILES, made: pathlib.Path = MADE) -> tuple[list[str], list[str]]:
    """The made effects that are older than their settings, and those that nobody recorded."""
    there = [name for name in systems if file_of(name, files)]
    marks = recorded(made)
    return (sorted(name for name in there if marks.get(name) not in (None, mark(systems[name]))), sorted(name for name in there if marks.get(name) is None))


def main(words: Iterable[str]) -> int:
    words = list(words)
    systems = settings()
    if words[:1] == ["record"] and len(words) > 1:
        wrong = [name for name in words[1:] if name not in systems or not file_of(name)]
        if wrong:
            print(f"No settings or no file: {', '.join(wrong)}")
            return 2
        record({name: mark(systems[name]) for name in words[1:]})
        print(f"{len(words) - 1} recorded")
        return 0
    if words not in (["list"], ["delete-older"]):
        print(__doc__)
        return 2
    older, unknown = judged(systems)
    for name in older:
        print(f"{name}: older than its settings")
        if words == ["delete-older"]:
            file_of(name).unlink()
    for name in unknown:
        print(f"{name}: nobody recorded what it was made from")
    print(f"{len(older)} older{' and deleted' if words == ['delete-older'] else ''}, {len(unknown)} not recorded")
    return 0 if words == ["delete-older"] or not older else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
