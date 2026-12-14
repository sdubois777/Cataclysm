"""Every tracked text file is stored in git with LF line endings only.

WHY THIS EXISTS. `.gitattributes` sets `* text=auto`, and `text` for `.cpp`, `.h`, `.py`, `.md`, `.json`, `.csv` and
the rest, so git stores text with LF and a Windows checkout turns it into CRLF. On 2026-12-13
`game/Source/Cataclysm/Character/CataclysmWarCreatureCharacter.cpp` was found stored with one CRLF line among 1041 LF
ones (`git ls-files --eol` said `i/mixed`). Commit `5ebbeb454`, in the War squads pull request #3346, inserted an include
after line 16, and line 16 ended up with a carriage return in the stored file. The most likely cause is an edit script
that wrote "\\r\\n" text in text mode on Windows, giving "\\r\\r\\n".

Nothing noticed, and nothing could have. In a Windows checkout that file is CRLF on every line, so a scan of the bytes
on disk sees nothing wrong. What showed it was a fresh worktree listing the file as modified when nobody had edited
it: git normalised the checkout to all LF, which differed from the stored copy. A session staging by path could have
committed that difference into an unrelated pull request.

WHAT IT READS. The index column of `git ls-files --eol`, which describes the copy git stores and is the same on every
platform. `i/mixed` and `i/crlf` are refused. `i/lf` is the rule; `i/none` is a file with no line ending at all, and
`i/-text` is a file git treats as binary. Neither breaks the rule.
"""

from __future__ import annotations

import pathlib
import shutil
import subprocess

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]

#: The index states that mean a text file is stored with a carriage return in it.
REFUSED = ("i/mixed", "i/crlf")


def stored_with_carriage_returns(listing: str) -> list[tuple[str, str]]:
    """(path, index state) for each file `git ls-files --eol` lists as stored with a carriage return.

    A line reads `i/<index> w/<worktree> attr/<attributes><TAB><path>`. Only the first column is read.
    """
    found = []
    for line in listing.splitlines():
        columns, _, path = line.partition("\t")
        if not path:
            continue
        index_state = columns.split()[0]
        if index_state in REFUSED:
            found.append((path, index_state))
    return found


def test_the_reader_refuses_a_mixed_or_crlf_file_and_passes_the_rest() -> None:
    listing = "\n".join([
        "i/lf    w/crlf  attr/text             \tgame/Source/Cataclysm/Clean.cpp",
        "i/mixed w/crlf  attr/text             \tgame/Source/Cataclysm/Mixed.cpp",
        "i/crlf  w/crlf  attr/text=auto        \tdocs/Windows.md",
        "i/none  w/none  attr/text             \ttools/tests/__init__.py",
        "i/-text w/-text attr/text=auto        \tdocs/All_Things_Cataclysm.xlsx",
    ])
    assert stored_with_carriage_returns(listing) == [
        ("game/Source/Cataclysm/Mixed.cpp", "i/mixed"),
        ("docs/Windows.md", "i/crlf"),
    ]


def test_every_tracked_text_file_is_stored_with_lf_only() -> None:
    if shutil.which("git") is None:
        pytest.skip("git is not on the PATH, so the stored line endings cannot be read")
    listing = subprocess.run(["git", "ls-files", "--eol"], cwd=REPO_ROOT,
                             capture_output=True, text=True, check=True).stdout
    assert listing.strip(), "git ls-files listed nothing, so this check read no file"
    found = stored_with_carriage_returns(listing)
    assert not found, (
        "these files are stored in git with a carriage return in them, so every checkout shows them as modified "
        "although nobody edited them: "
        + ", ".join(f"{path} ({state})" for path, state in found)
        + ". Store each again with LF: `git add --renormalize <path>` in a checkout whose copy has one kind of ending, "
          "then commit.")
