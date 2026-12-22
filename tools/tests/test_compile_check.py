"""`tools/compile_check.py` reads the C++ with the compiler and without the Unreal lock. A stand-in takes the compiler's place and
Unreal Header Tool's, so these tests run where neither is installed."""
from __future__ import annotations

import json
import pathlib
import subprocess

import compile_check
import pytest
from compile_check import FULL, Group, grouped, reached

MODULES = ("Empire", "Game")
CLEAN = "Module.Game.1.unity.cpp\n"
FAULT = ("Module.Game.1.unity.cpp\n"
         "C:\\here\\game\\Source\\Game\\Sword.cpp(3,9): error C2065: 'Blade': undeclared identifier\n"
         "  C:\\here\\game\\Source\\Game\\Sword.cpp(3,9): note: see something else\n"
         "C:\\here\\game\\Source\\Game\\Sword.cpp(3,9): error C2065: 'Blade': undeclared identifier\n")
WARNING = "C:\\engine\\MaterialTypes.h(5): warning C4996: please use another header\n"


def names(groups):
    return [[path.name for path in group.files] for group in groups]


# ---------------------------------------------------------------------------
# The groups: the rules read off a real build
# ---------------------------------------------------------------------------

def many(count, folder="game/Source/Game"):
    return [pathlib.Path(folder, f"File{number:03}.cpp") for number in range(count)]


def test_a_group_is_closed_by_the_file_that_takes_it_past_full():
    files = many(40)
    sizes = dict.fromkeys(files, FULL // 4)
    groups = grouped("Game", [], files, sizes.__getitem__)
    # The first group holds the module's own inline file as well, which counts and is not read.
    assert [len(group.files) for group in groups] == [4, *[5] * 7, 1]
    assert names(groups)[1] == ["File004.cpp", "File005.cpp", "File006.cpp", "File007.cpp", "File008.cpp"]


def test_a_file_bigger_than_a_full_group_stands_alone_after_the_others():
    files = many(33)
    sizes = dict.fromkeys(files, 1000) | {files[2]: FULL + 1, files[30]: FULL + 1}
    groups = grouped("Game", [], files, sizes.__getitem__)
    assert names(groups)[1:] == [["File002.cpp"], ["File030.cpp"]]
    assert len(groups[0].files) == 31
    assert [group.name for group in groups] == ["Module.Game.1", "Module.Game.2", "Module.Game.3"]


def test_generated_files_come_first_and_count_the_same_whatever_their_size():
    generated = [pathlib.Path("Inc/Game/UHT", f"File{number:03}.gen.cpp") for number in range(120)]
    groups = grouped("Game", generated, many(32), lambda path: 1000)
    # 96 times 4,096 bytes is a full group exactly, and the 97th closes it. A build of 2026-12-21 had 97 in each.
    assert [len(group.files) for group in groups] == [97, 23 + 32]


def test_a_module_with_few_files_is_read_one_file_at_a_time():
    groups = grouped("Empire", [pathlib.Path("Inc/Empire/UHT/A.gen.cpp"), pathlib.Path("Inc/Empire/UHT/B.gen.cpp")], many(31))
    assert groups[0] == Group("Module.Empire.gen", (pathlib.Path("Inc/Empire/UHT/A.gen.cpp"), pathlib.Path("Inc/Empire/UHT/B.gen.cpp")))
    assert [len(group.files) for group in groups[1:]] == [1] * 31


# ---------------------------------------------------------------------------
# What a change reaches
# ---------------------------------------------------------------------------

SOURCES = {
    "game/Source/Empire/Day.h": "#pragma once\n",
    "game/Source/Game/Items/Sword.h": '#pragma once\n#include "Day.h"\n',
    "game/Source/Game/Items/Sword.cpp": '#include "Items/Sword.h"\n#include "CoreMinimal.h"\n',
    "game/Source/Game/Items/Bow.cpp": '#include "Bow.h"\n',
    "game/Source/Game/Items/Bow.h": "#pragma once\n",
    "game/Source/Game/Forge.cpp": '  #  include "Items/Sword.h"\n',
    "game/Source/Game/Alone.cpp": '// #include-free: Items/Sword.h is named here and not included\n',
}


@pytest.mark.parametrize("changed, others", [
    ("game/Source/Empire/Day.h", {"game/Source/Game/Items/Sword.h", "game/Source/Game/Items/Sword.cpp", "game/Source/Game/Forge.cpp"}),
    ("game/Source/Game/Items/Bow.h", {"game/Source/Game/Items/Bow.cpp"}),  # beside it, with no folder in the name
    ("game/Source/Game/Items/Sword.cpp", set()),
])
def test_a_changed_header_reaches_whatever_includes_it_directly_or_not(changed, others):
    assert reached([changed], SOURCES, MODULES) == {changed} | others


def test_a_deleted_header_reaches_the_files_that_still_include_it():
    left = {name: text for name, text in SOURCES.items() if name != "game/Source/Game/Items/Bow.h"}
    assert "game/Source/Game/Items/Bow.cpp" in reached(["game/Source/Game/Items/Bow.h"], left, MODULES)


# ---------------------------------------------------------------------------
# The whole command, on a small checkout and a small built one
# ---------------------------------------------------------------------------

class Desktop:
    """Stands for git, Unreal Header Tool and the compiler."""

    def __init__(self, root, built):
        self.root, self.built = root, built
        self.changed = ["game/Source/Game/Sword.h"]
        self.says = {}  # part of a group's text -> what the compiler prints for it
        self.header_tool = 0
        self.read = []

    def run(self, command, **more):
        said, code = "", 0
        if command[0] == "git":
            said = {"diff": "\n".join(self.changed), "ls-files": "", "merge-base": "a" * 40 + "\n", "rev-parse": f"{self.root}\n",
                    "worktree": f"worktree {self.root}\nHEAD 1\n\nworktree {self.built}\nHEAD 2\n"}[command[1]]
        elif "-Mode=UnrealHeaderTool" in command:
            code = self.header_tool
            said = "Sword.h(4): Error: Unrecognized type 'FBlade'" if code else ""
            for one in json.loads(pathlib.Path(command[4]).read_text(encoding="utf-8"))["Modules"]:
                if one["Name"] in MODULES:
                    assert all(str(self.root) in path.replace("\\", "/") or str(self.root) in path for path in one["PrivateHeaders"])
                    for header in one["PrivateHeaders"]:
                        stem = header.replace("\\", "/").rsplit("/", 1)[-1][:-2]
                        folder = pathlib.Path(one["OutputDirectory"].replace("\\", "/"))
                        (folder / f"{stem}.gen.cpp").write_text("//\n", encoding="utf-8")
        else:
            rsp = pathlib.Path(command[1][1:]).read_text(encoding="utf-8")
            text = pathlib.Path(rsp.splitlines()[0].strip('"')).read_text(encoding="utf-8")
            self.read.append(text)
            said = next((says for part, says in self.says.items() if part in text), CLEAN)
            code = 2 if "error" in said else 0
        return subprocess.CompletedProcess(command, code, said, "")


@pytest.fixture
def desktop(tmp_path, monkeypatch):
    root, built, engine = (tmp_path / name for name in ("here", "built", "engine"))
    compiler = tmp_path / "VS/MSVC/14.1/bin/Hostx64/x64/cl.exe"
    dotnet = engine / "Binaries/ThirdParty/DotNet/10/win-x64/dotnet.exe"
    (engine / "Source").mkdir(parents=True)
    for path in (compiler, dotnet):
        path.parent.mkdir(parents=True)
        path.touch()
    for checkout in (root, built):
        for name, text in {"Empire/Empire.Build.cs": "rules", "Game/Game.Build.cs": "rules", "Empire/Day.cpp": "", "Game/Sword.h": "UCLASS()\n",
                           "Game/Sword.cpp": '#include "Sword.h"\n', "Game/Alone.cpp": ""}.items():
            path = checkout / "game/Source" / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")
    precompiled = built / "game/Intermediate/Engine.h.pch"
    for module in MODULES:
        folder = built / compile_check.OBJECTS / module
        folder.mkdir(parents=True)
        (folder / f"{module}.Shared.rsp").write_text(
            f'/c\n/I "{built.as_posix()}/game/Source/{module}"\n/I "{(built / compile_check.HEADERS).as_posix()}/{module}/UHT"\n'
            f'/I "{tmp_path.as_posix()}/VS/MSVC/14.1/INCLUDE"\n', encoding="utf-8")
        (folder / "One.cpp.obj.rsp").write_text(f'"One.cpp"\n/Fp"{precompiled.as_posix()}"\n/Fo"One.obj"\n/std:c++20\n', encoding="utf-8")
    precompiled.touch()
    manifest = {"Modules": [{"Name": name, "BaseDirectory": compile_check.windows(built / "game/Source" / name), "IncludePaths": [],
                             "PrivateHeaders": []} for name in MODULES]
                + [{"Name": "Core", "BaseDirectory": "C:\\engine\\Core", "IncludePaths": [], "PrivateHeaders": ["C:\\engine\\Core\\A.h"]}]}
    path = built / compile_check.MANIFEST
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(manifest), encoding="utf-8-sig")
    monkeypatch.setattr(compile_check, "REPO_ROOT", root)
    monkeypatch.setattr(compile_check, "ENGINE", engine)
    one = Desktop(root, built)
    monkeypatch.setattr(compile_check.subprocess, "run", one.run)
    return one


def test_a_changed_header_has_its_generated_file_and_its_includers_read(desktop, capsys):
    assert compile_check.main([]) == 0
    text = "".join(desktop.read)
    assert "Sword.gen.cpp" in text and "Sword.cpp" in text
    assert "Alone.cpp" not in text and "Day.cpp" not in text
    printed = capsys.readouterr().out
    assert "1 files of game/Source differ from aaaaaaaaa; 2 files are reached by them" in printed
    assert f"the build of {desktop.built}" in printed
    assert "COMPILE CHECK PASSED: 2 of 4 groups read, 0 errors, 0 warnings" in printed


def test_the_compiler_is_given_this_checkouts_source_and_headers_and_makes_no_object_file(desktop):
    assert compile_check.main(["--all"]) == 0
    out = desktop.root / "game/Intermediate/CompileCheck"
    asked = (out / "Sword.cpp.rsp").read_text(encoding="utf-8")
    assert asked.endswith("/Zs") and "/Fo" not in asked and "/Fp" in asked
    shared = (out / "Game.Shared.rsp").read_text(encoding="utf-8")
    assert f'/I "{desktop.root.as_posix()}/game/Source/Game"' in shared
    assert f'/I "{out.as_posix()}/Inc/Game/UHT"' in shared
    assert desktop.built.as_posix() not in shared


def test_an_error_fails_and_is_printed_once_and_a_warning_does_not_fail(desktop, capsys):
    desktop.says = {"Sword.cpp": FAULT, "Alone.cpp": WARNING}
    assert compile_check.main(["--all"]) == 1
    printed = capsys.readouterr().out
    assert printed.count("error C2065: 'Blade'") == 1 and "note:" not in printed
    assert "COMPILE CHECK FAILED: 4 of 4 groups read, 1 errors, 1 warnings" in printed
    desktop.says.pop("Sword.cpp")
    assert compile_check.main(["--all"]) == 0
    assert "COMPILE CHECK PASSED: 4 of 4 groups read, 0 errors, 1 warnings" in capsys.readouterr().out


def test_a_fault_unreal_header_tool_names_fails_the_check(desktop, capsys):
    desktop.header_tool = 6
    assert compile_check.main([]) == 1
    printed = capsys.readouterr().out
    assert "Unrecognized type 'FBlade'" in printed and "no file was read" in printed
    assert desktop.read == []


def test_a_compiler_that_ends_badly_and_names_no_error_is_not_a_statement_about_the_source(desktop, capsys, monkeypatch):
    run = desktop.run

    def out_of_memory(command, **more):
        done = run(command, **more)
        if str(command[0]).endswith("cl.exe"):
            return subprocess.CompletedProcess(command, 3, "the precompiled header could not be mapped", "")
        return done
    monkeypatch.setattr(compile_check.subprocess, "run", out_of_memory)
    assert compile_check.main([]) == 2
    assert "NOTHING WAS CHECKED: the compiler ended with 3" in capsys.readouterr().out


def test_nothing_changed_nothing_found_and_no_build_to_read_from_are_not_the_same_answer(desktop, capsys):
    desktop.changed = []
    assert compile_check.main([]) == 0
    assert "Nothing to check." in capsys.readouterr().out
    desktop.changed = ["game/Source/Game/Sword.cpp"]
    assert compile_check.main(["--only", "NoSuchFile"]) == 2
    assert "NOTHING WAS CHECKED: none of the 4 groups holds a file that was asked for" in capsys.readouterr().out
    (desktop.built / compile_check.MANIFEST).unlink()
    assert compile_check.main([]) == 2
    assert "no checkout on this machine has been built" in capsys.readouterr().out


def test_a_second_check_waits_until_the_first_has_ended(desktop, capsys, monkeypatch):
    place = desktop.root / "cataclysm-compile-check"
    place.touch()
    waited = []

    def the_other_ends(seconds):
        assert desktop.read == [], "nothing is read while it waits"
        waited.append(seconds)
        if len(waited) == 3:
            place.unlink()
    monkeypatch.setattr(compile_check.time, "sleep", the_other_ends)
    assert compile_check.main([]) == 0
    assert len(waited) == 3 and desktop.read and not place.exists()
    assert capsys.readouterr().out.count("Another compile check runs") == 1

    desktop.header_tool = 6
    assert compile_check.main([]) == 1
    assert not place.exists(), "a check that fails gives its place back"


def test_other_build_rules_than_the_built_ones_are_named(desktop, capsys):
    (desktop.root / "game/Source/Game/Game.Build.cs").write_text("rules, and one module more", encoding="utf-8")
    assert compile_check.main([]) == 0
    assert "NOTE: game/Source/Game/Game.Build.cs differ" in capsys.readouterr().out
