"""The durable save write flushes each file it writes before it renames the new one over the save.

WHY THIS EXISTS. On 2026-12-15 the power went out while the packaged game was saving, and three save files kept their
sizes but held only zero bytes (`docs/DECISIONS.md`, 2026-12-16). The engine's own write put the bytes straight onto
the save's file with no flush. `FCataclysmDurableFile::Write` (game/Source/Cataclysm/Save/CataclysmDurableFile.cpp)
now writes the new bytes to `<name>_Writing`, flushes them with `FlushFileBuffers`, and only then renames that file over
the save with `MoveFileExW(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`.

WHAT THIS CHECKS, AND WHAT IT CANNOT. No automation test can see a missing flush: without a power cut the file reads
back the same either way. So this reads the code and checks that the calls are there and in that order. It does NOT
show that the bytes reached the disk -- Microsoft's page for `FlushFileBuffers` says it writes the buffered data "to
the device" and says nothing about the drive's own cache -- and it does not show that the rename is atomic, which no
Microsoft page read for this says either.

IT CHECKS CALLS, NOT MENTIONS. The comments in that file name every one of these calls, so the source is stripped of
comments first, and `test_the_comment_stripper_ran` proves it was.
"""

from __future__ import annotations

import pathlib
import re

from check_hidden_members import without_comments

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SAVE = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Save"
DURABLE_CPP = SAVE / "CataclysmDurableFile.cpp"
STORAGE_CPP = SAVE / "CataclysmSaveStorage.cpp"

#: A comment in the durable file that names `FlushFileBuffers`; it must be gone once comments are stripped.
A_COMMENT_IN_THE_DURABLE_FILE = "THE FLUSH IS WHAT THIS IS FOR."


def code(path: pathlib.Path) -> str:
    return without_comments(path.read_text(encoding="utf-8"))


def body_of(text: str, signature: str) -> str:
    """The text between the braces of the one function whose definition begins with `signature`."""
    assert text.count(signature) == 1, f"expected one definition beginning {signature!r}, found {text.count(signature)}"
    start = text.index("{", text.index(signature))
    depth = 0
    for index in range(start, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[start + 1:index]
    raise AssertionError(f"the body of {signature!r} never closes")


def position(body: str, call: str) -> int:
    assert body.count(call) >= 1, f"{call!r} is not called"
    return body.index(call)


def test_the_comment_stripper_ran():
    raw = DURABLE_CPP.read_text(encoding="utf-8")
    assert A_COMMENT_IN_THE_DURABLE_FILE in raw, "the comment this test relies on was reworded; choose another"
    assert A_COMMENT_IN_THE_DURABLE_FILE not in code(DURABLE_CPP)


def test_each_file_written_is_flushed_before_it_is_closed():
    body = body_of(code(DURABLE_CPP), "bool WriteAndFlush(")
    assert position(body, "::WriteFile(") < position(body, "::FlushFileBuffers(") < position(body, "::CloseHandle(")
    # A FLUSH THAT FAILED FAILS THE WRITE, or the rename that follows would point the save at unflushed bytes.
    assert re.search(r"if\s*\(\s*!bWrote\s*\|\|\s*!bFlushed\b", body), "a failed flush no longer fails the write"


def test_nothing_else_in_the_file_writes_a_file():
    text = code(DURABLE_CPP)
    assert text.count("::CreateFileW(") == 1
    assert text.count("::WriteFile(") == 1
    assert "ReplaceFileW(" not in text, "ReplaceFileW was rejected: one of its documented errors leaves no save file"


def test_both_copies_are_flushed_before_the_rename_over_the_save():
    body = body_of(code(DURABLE_CPP), "bool FCataclysmDurableFile::Write(")
    rename = position(body, "::MoveFileExW(")
    assert position(body, "WriteAndFlush(PreviousPathOf(Path)") < rename
    assert position(body, "WriteAndFlush(Writing,") < rename


def test_the_rename_replaces_the_save_and_writes_through():
    body = body_of(code(DURABLE_CPP), "bool FCataclysmDurableFile::Write(")
    call = body[position(body, "::MoveFileExW("):]
    call = call[:call.index(")") + 1]
    flags = {flag.strip() for flag in call[call.rindex(",") + 1:-1].split("|")}
    assert flags == {"MOVEFILE_REPLACE_EXISTING", "MOVEFILE_WRITE_THROUGH"}, f"the rename's flags are {flags}"


def test_both_save_write_routes_go_through_the_one_write():
    text = code(STORAGE_CPP)
    assert "SaveDataToSlot(" not in text, "a save record is written in place again, with no flush"
    assert text.count("CataclysmSaveStorageFiles::WriteBytes(") == 2, "the synchronous and asynchronous routes"
    assert "FCataclysmDurableFile::Write(" in body_of(text, "bool WriteBytes(")
