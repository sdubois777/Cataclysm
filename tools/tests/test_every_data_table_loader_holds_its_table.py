"""Every C++ loader of a data table keeps the table it loads in memory. Issue #2969.

A packaged game holds a data table only while something refers to it. A loader that calls `LoadObject<UDataTable>` and keeps
nothing has its table freed by the next garbage collection, and its next call reads the file again during play. The editor
keeps assets loaded, so nothing there shows it. This reads each such call in the game's own code: it must be the shared
loader's (`Data/CataclysmHeldTable.cpp`) or be followed at once by `AddToRoot`.
"""

import pathlib
import re

SOURCE = pathlib.Path(__file__).resolve().parents[2] / "game" / "Source"
#: How many lines after the load may pass before the table is rooted.
WITHIN_LINES = 20
LOAD = re.compile(r"LoadObject<UDataTable>\(")


def without_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def loads_not_held(name: str, text: str) -> list[str]:
    lines = without_comments(text).split("\n")
    return [
        f"{name}:{index + 1}"
        for index, line in enumerate(lines)
        if LOAD.search(line) and not any("->AddToRoot()" in after for after in lines[index : index + WITHIN_LINES])
    ]


def game_files() -> list[pathlib.Path]:
    return [p for p in sorted(SOURCE.rglob("*.cpp")) if "Tests" not in p.parts and "CataclysmEditor" not in p.parts]


def test_every_loader_of_a_data_table_holds_it():
    files = [(p, p.read_text(encoding="utf-8")) for p in game_files()]
    loading = [p.name for p, text in files if LOAD.search(without_comments(text))]
    # The shared loader and the four files that root their own.
    assert "CataclysmHeldTable.cpp" in loading, "the shared loader was not found, so this read the wrong files"
    loose = [found for p, text in files for found in loads_not_held(p.relative_to(SOURCE).as_posix(), text)]
    assert not loose, (
        "these load a data table and keep nothing that holds it, so the packaged game reads it from disk again after "
        f"each garbage collection. Use CataclysmHeldTable::Load: {loose}"
    )


def test_the_check_reports_a_load_that_holds_nothing():
    held = "const UDataTable* T = LoadObject<UDataTable>(nullptr, P);\nT->AddToRoot();\n"
    loose = "const UDataTable* T = LoadObject<UDataTable>(nullptr, P);\n// T->AddToRoot();\nreturn T;\n"
    assert loads_not_held("a.cpp", held) == []
    assert loads_not_held("a.cpp", loose) == ["a.cpp:1"]
