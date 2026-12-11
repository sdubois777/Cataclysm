"""`resolve_decisions_log.py check-order` and `move`: newest first by author date.

WHY. Twice on 2026-12-10 a merge with no conflict left an entry of
`docs/DECISIONS.md` one or more places below an entry that is older than it, and
the entry was moved by hand. Git merges the two sides without a conflict whenever
the entries were inserted at different places, so `resolve` never runs and
nothing reported the order. These tests build a small real git repository, with
author dates set on each commit, so the dates the tool reads are the ones git
records and not a stub's idea of them.

EVERY LOG HERE IS WRITTEN AS BYTES WITH EXPLICIT CRLF, as in
`test_resolve_decisions_log.py`, because the real file is CRLF and the tool
refuses anything else.
"""

import os
import pathlib
import shutil
import subprocess
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import resolve_decisions_log as resolver  # noqa: E402
from test_decisions_entries_are_separated import (  # noqa: E402
    boundaries_missing_the_separator,
)

pytestmark = pytest.mark.skipif(shutil.which("git") is None,
                                reason="these tests build a git repository")

CRLF = b"\r\n"
SCRIPT = pathlib.Path(__file__).resolve().parents[1] / "resolve_decisions_log.py"
PREAMBLE = [
    b"# Design decisions",
    b"",
    b"Decisions made outside the Google Drive documents, newest first.",
    b"",
]
RULE = [b"", b"---", b""]


def entry(title: str) -> list[bytes]:
    return [f"## 2026-12-10 — {title}".encode("utf-8"), b"",
            f"**Affects:** {title.lower()}.".encode("utf-8")]


ALPHA = entry("Alpha is decided")
BRAVO = entry("Bravo is decided")
CHARLIE = entry("Charlie is decided")
DELTA = entry("Delta is decided")


def log(*entries: list[bytes]) -> bytes:
    lines = list(PREAMBLE)
    for index, one in enumerate(entries):
        if index:
            lines += RULE
        lines += one
    return CRLF.join(lines) + CRLF


class Repo:
    """A git repository holding docs/DECISIONS.md, committed at chosen dates."""

    def __init__(self, root: pathlib.Path):
        self.root = root
        self.path = root / "docs" / "DECISIONS.md"
        self.path.parent.mkdir(parents=True)
        self.git("init", "-q")
        # THE REPOSITORY'S OWN ATTRIBUTES ARE NOT HERE, so say the file is
        # binary to git's line-ending conversion: a fixture that git rewrote
        # would test git's settings rather than the tool.
        (root / ".gitattributes").write_bytes(b"*.md -text\n")

    def git(self, *args: str, date: str | None = None) -> str:
        env = dict(os.environ)
        if date is not None:
            env["GIT_AUTHOR_DATE"] = date
            env["GIT_COMMITTER_DATE"] = date
        return subprocess.run(
            ["git", "-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid",
             "-c", "commit.gpgsign=false", *args],
            cwd=self.root, env=env, check=True, capture_output=True,
            text=True, encoding="utf-8").stdout

    def commit(self, data: bytes, date: str) -> None:
        self.path.write_bytes(data)
        self.git("add", "-A")
        self.git("commit", "-q", "-m", f"at {date}", date=date)


@pytest.fixture
def repo(tmp_path):
    """Alpha at 01:00, Bravo at 02:00, Charlie at 03:00, each on top: in order."""
    made = Repo(tmp_path / "repo")
    made.commit(log(ALPHA), "2026-12-10T01:00:00+00:00")
    made.commit(log(BRAVO, ALPHA), "2026-12-10T02:00:00+00:00")
    made.commit(log(CHARLIE, BRAVO, ALPHA), "2026-12-10T03:00:00+00:00")
    return made


def headings(data: bytes) -> list[str]:
    return [line.decode("utf-8") for line in data.split(CRLF)
            if resolver.HEADING.match(line)]


def test_a_log_in_order_reports_nothing(repo):
    assert resolver.out_of_order(repo.path.read_bytes(), repo.path) == []


def test_an_entry_merged_below_an_older_one_is_reported(repo):
    # Delta is the newest, written at 04:00, but put below Bravo, as a merge
    # with no conflict can leave it.
    repo.commit(log(CHARLIE, BRAVO, DELTA, ALPHA), "2026-12-10T04:00:00+00:00")
    found = resolver.out_of_order(repo.path.read_bytes(), repo.path)
    assert [(late.heading, above.heading) for late, above in found] == [
        (DELTA[0].decode("utf-8"), BRAVO[0].decode("utf-8"))]


def test_the_date_is_the_commit_that_first_wrote_the_heading(repo):
    # Delta is written at 04:00 below Bravo, then MOVED to the top at 05:00,
    # which removes its heading and adds it again. Its date stays 04:00: a
    # moved entry is dated by when it was written, not by the move. Alpha's
    # body is edited in the same commit, which adds no heading at all.
    repo.commit(log(CHARLIE, BRAVO, DELTA, ALPHA), "2026-12-10T04:00:00+00:00")
    edited = list(ALPHA) + [b"", b"Edited later."]
    repo.commit(log(DELTA, CHARLIE, BRAVO, edited), "2026-12-10T05:00:00+00:00")
    dates = resolver.first_written(repo.path)
    assert dates[DELTA[0].decode("utf-8")].startswith("2026-12-10T04:00:00")
    assert dates[ALPHA[0].decode("utf-8")].startswith("2026-12-10T01:00:00")
    assert resolver.out_of_order(repo.path.read_bytes(), repo.path) == []


def test_an_uncommitted_entry_counts_as_the_newest(repo):
    data = log(CHARLIE, DELTA, BRAVO, ALPHA)
    repo.path.write_bytes(data)
    found = resolver.out_of_order(data, repo.path)
    assert [late.heading for late, _ in found] == [DELTA[0].decode("utf-8")]


def test_move_puts_the_entry_above_the_first_older_one(repo):
    repo.commit(log(CHARLIE, BRAVO, DELTA, ALPHA), "2026-12-10T04:00:00+00:00")
    before = repo.path.read_bytes()
    after = resolver.move(before, "Delta", repo.path)
    assert headings(after) == [e[0].decode("utf-8")
                               for e in (DELTA, CHARLIE, BRAVO, ALPHA)]
    assert after == log(DELTA, CHARLIE, BRAVO, ALPHA)


def test_move_is_a_permutation_of_whole_lines(repo):
    # BYTE-EXACT: every line that left comes back, none is rewritten, and the
    # file is the same length.
    long_entry = entry("Delta is decided") + [
        b"", b"- a list line", b"  ```", b"## not a dated heading", b"  ```"]
    repo.commit(log(CHARLIE, BRAVO, long_entry, ALPHA), "2026-12-10T04:00:00+00:00")
    before = repo.path.read_bytes()
    after = resolver.move(before, "Delta", repo.path)
    assert len(after) == len(before)
    assert sorted(after.split(CRLF)) == sorted(before.split(CRLF))
    assert after.count(CRLF) == before.count(CRLF)


def test_a_moved_entry_leaves_every_boundary_separated(repo):
    repo.commit(log(CHARLIE, BRAVO, DELTA, ALPHA), "2026-12-10T04:00:00+00:00")
    after = resolver.move(repo.path.read_bytes(), "Delta", repo.path)
    lines = after.decode("utf-8").split("\r\n")
    dated = [(index, line) for index, line in enumerate(lines)
             if resolver.HEADING.match(line.encode("utf-8"))]
    assert len(dated) == 4
    assert boundaries_missing_the_separator(lines, dated) == []


def test_move_to_the_top_gives_the_old_first_entry_its_rule(repo):
    repo.commit(log(CHARLIE, DELTA, BRAVO, ALPHA), "2026-12-10T04:00:00+00:00")
    after = resolver.move(repo.path.read_bytes(), "Delta", repo.path)
    assert after == log(DELTA, CHARLIE, BRAVO, ALPHA)


def test_move_refuses_a_word_in_more_than_one_heading(repo):
    with pytest.raises(resolver.RefusedError, match="3 headings, not exactly one"):
        resolver.move(repo.path.read_bytes(), "is decided", repo.path)


def test_move_refuses_an_entry_already_in_place(repo):
    with pytest.raises(resolver.RefusedError, match="already in its place"):
        resolver.move(repo.path.read_bytes(), "Bravo", repo.path)


def test_move_refuses_the_last_entry_rather_than_guessing_its_end(repo):
    # The last entry has no rule below it, so its block is not like the others.
    repo.commit(log(CHARLIE, BRAVO, ALPHA, DELTA), "2026-12-10T04:00:00+00:00")
    with pytest.raises(resolver.RefusedError, match="last entry"):
        resolver.move(repo.path.read_bytes(), "Delta", repo.path)


def run_cli(repo: Repo, *args: str) -> subprocess.CompletedProcess:
    return subprocess.run(
        [sys.executable, str(SCRIPT), "--path", str(repo.path), *args],
        capture_output=True, encoding="utf-8")


def test_check_order_exits_one_and_names_both_headings(repo):
    repo.commit(log(CHARLIE, BRAVO, DELTA, ALPHA), "2026-12-10T04:00:00+00:00")
    done = run_cli(repo, "check-order")
    assert done.returncode == 1, done
    assert "Delta is decided" in done.stdout and "Bravo is decided" in done.stdout
    assert "1 entry out of order" in done.stdout


def test_check_order_exits_zero_on_a_log_in_order(repo):
    done = run_cli(repo, "check-order")
    assert done.returncode == 0, done
    assert "0 entries out of order" in done.stdout


def test_move_with_check_writes_nothing(repo):
    repo.commit(log(CHARLIE, BRAVO, DELTA, ALPHA), "2026-12-10T04:00:00+00:00")
    before = repo.path.read_bytes()
    done = run_cli(repo, "--check", "move", "Delta")
    assert done.returncode == 0, done
    assert repo.path.read_bytes() == before
    done = run_cli(repo, "move", "Delta")
    assert done.returncode == 0, done
    assert repo.path.read_bytes() == log(DELTA, CHARLIE, BRAVO, ALPHA)
