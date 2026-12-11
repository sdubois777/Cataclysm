"""Resolve a conflict at the top of docs/DECISIONS.md, or insert a new first entry.

    python tools/resolve_decisions_log.py resolve --first <a word in the NEWER heading>
    python tools/resolve_decisions_log.py insert <a file holding the entry>
    python tools/resolve_decisions_log.py check-order
    python tools/resolve_decisions_log.py move <a word in ONE heading>
    python tools/resolve_decisions_log.py --help

WHY THIS EXISTS. `docs/DECISIONS.md` is the most conflict-prone file in this
repository and every resolution is by hand.
`tools/tests/test_decisions_entries_are_separated.py` measured the cost directly
out of git across five commits -- 60 bad entry boundaries, then 61, 62, 63, then
61 after a repair -- which is roughly **one new bad boundary per hand
resolution**. On 2026-09-12 three changes were in flight at once, each adding a
new FIRST entry, so two of them had to resolve this same conflict.

=== THE THREE RULES IT ENCODES, NONE OF WHICH IS OBVIOUS ===

**1. A REBASE INVERTS THE CONFLICT SIDES.** The `<<<<<<<` half is the UPSTREAM's
entry, not yours, because a rebase replays your commit onto the upstream. A
resolver taking "ours" and "theirs" is right for a merge and backwards for a
rebase. That happened, and put an older entry above a newer one until somebody
undid it by hand. **So `resolve` takes the ORDER to write the entries in**, chosen
from a word that appears in one heading and not the other -- an interface that
cannot be got wrong in either direction.

**WHICH ENTRY GOES FIRST IS THE NEWER ONE, AND IT IS NOT ALWAYS YOURS.** Entries
of one day are ordered newest first by the author date of the branch commit that
first writes each entry, never by a squash commit's date, and a merged entry
never moves: the coordinating session's clarification of 2026-09-23, recorded in
`docs/DECISIONS.md` in the entry about this flag. When the other session's entry
is the newer, the word comes from ITS heading. The flag was called `--mine`, and
its help said "a word appearing in YOUR heading", which gives the wrong order in
exactly that case; it is `--first` since issues #1964 and #1990, and `--mine` is
still accepted so older notes keep working.

**2. A NEW FIRST ENTRY REMOVES THE OLD FIRST ENTRY'S EXEMPTION.** The separator
test requires `---` and a blank line above every dated entry EXCEPT the first. So
putting an entry on top means the entry that used to be first now needs a rule it
did not need a moment ago. **Appending and stopping breaks a check that was green
before you started**, and nothing about the conflict hints at it. Both functions
here write that rule.

**3. THE FILE IS CRLF THROUGHOUT.** Anything writing LF makes the whole file look
changed and buries the real entry in the diff. Everything here works in bytes.

=== ONE TRAP FOR CALLERS, WHICH THIS MODULE CANNOT FIX ===

**Do not feed it text from `git show`.** Git stores every file marked `text` with
LF, so `git show <rev>:docs/DECISIONS.md` returns LF whatever the working copy
holds -- splitting that on CRLF yields the whole file as one element. Measured
2026-09-12: the working copy held 40,134 CRLF pairs and `git show` returned zero.
Read the working tree.
"""

from __future__ import annotations

import argparse
import dataclasses
import pathlib
import re
import subprocess
import sys

#: The log, relative to the repository root.
DEFAULT_PATH = pathlib.Path("docs/DECISIONS.md")

#: What every file in `docs/` uses. Kept as bytes so nothing can translate it.
CRLF = b"\r\n"

#: The rule and blank line that must sit above every dated entry but the first.
RULE = [b"", b"---", b""]

#: The three lines the log opens with, before its first dated entry.
PREAMBLE = [
    b"# Design decisions",
    b"",
    b"Decisions made outside the Google Drive documents, newest first.",
    b"",
]

#: A dated entry heading, which is what both operations arrange.
HEADING = re.compile(rb"^## 20\d\d-\d\d-\d\d ")


class RefusedError(Exception):
    """The file is not in a shape this module is willing to rewrite.

    RAISED RATHER THAN GUESSED, in every case. A resolver that does something
    plausible with an unexpected file is worse than one that stops: the result
    looks resolved and the damage is found later, in a 39,000-line file whose
    diff nobody reads in full.
    """


def _split(data: bytes) -> list[bytes]:
    """The file as CRLF-separated lines, refusing anything that is not CRLF."""
    if CRLF not in data:
        raise RefusedError("the log has no CRLF line endings at all. If this "
                           "text came from `git show`, read the working tree "
                           "instead: git stores it LF-normalised.")
    return data.split(CRLF)


def conflict_headings(data: bytes) -> tuple[str, str]:
    """The two headings in the conflict, as (upstream side, other side).

    THE NAMES SAY WHICH MARKER, NOT WHOSE WORK. During a rebase the `<<<<<<<`
    half is the upstream's and the `>>>>>>>` half is the commit being replayed;
    during a merge it is the other way round. Callers should decide by reading
    the headings, which is what `resolve` makes them do.
    """
    lines = _split(data)
    starts = [i for i, line in enumerate(lines) if line.startswith(b"<<<<<<< ")]
    mids = [i for i, line in enumerate(lines) if line == b"======="]
    ends = [i for i, line in enumerate(lines) if line.startswith(b">>>>>>> ")]
    if not (len(starts) == len(mids) == len(ends) == 1):
        raise RefusedError(
            f"expected exactly one conflict hunk, found {len(starts)} start, "
            f"{len(mids)} middle and {len(ends)} end markers")
    return (lines[starts[0] + 1].decode("utf-8"),
            lines[mids[0] + 1].decode("utf-8"))


def _trim_end(side: list[bytes]) -> list[bytes]:
    """Drop trailing blank and rule lines, so the rule is written exactly once.

    ONLY FROM THE END. A side holding two entries carries a rule BETWEEN them,
    and that one must survive: trimming from anywhere else would join two
    entries into one and produce exactly the defect this module exists to stop.
    """
    side = list(side)
    while side and side[-1] in (b"", b"---"):
        side.pop()
    return side


def resolve(data: bytes, first: bytes, second: bytes) -> bytes:
    """Write the conflict's two sides out in the ORDER given, newest first.

    `first` and `second` are matched against whichever side actually holds them,
    so which marker a heading sits behind does not matter. See rule 1 above.
    """
    lines = _split(data)
    starts = [i for i, line in enumerate(lines) if line.startswith(b"<<<<<<< ")]
    mids = [i for i, line in enumerate(lines) if line == b"======="]
    ends = [i for i, line in enumerate(lines) if line.startswith(b">>>>>>> ")]
    if not (len(starts) == len(mids) == len(ends) == 1):
        raise RefusedError(
            f"expected exactly one conflict hunk, found {len(starts)} start, "
            f"{len(mids)} middle and {len(ends)} end markers")

    start, mid, end = starts[0], mids[0], ends[0]
    above = list(lines[start + 1:mid])
    below = list(lines[mid + 1:end])

    def opens_with(side: list[bytes], heading: bytes) -> bool:
        return bool(side) and side[0].startswith(heading)

    if opens_with(above, first) and opens_with(below, second):
        ordered = [above, below]
    elif opens_with(below, first) and opens_with(above, second):
        ordered = [below, above]
    else:
        raise RefusedError(
            f"the two headings are not one on each side.\n"
            f"  <<<<<<< side starts: {above[:1]!r}\n"
            f"  >>>>>>> side starts: {below[:1]!r}\n"
            f"  asked for first:     {first!r}\n"
            f"  asked for second:    {second!r}")

    rest = list(lines[end + 1:])
    while rest and rest[0] == b"":
        rest.pop(0)
    if rest and rest[0] == b"---":
        rest.pop(0)
        while rest and rest[0] == b"":
            rest.pop(0)
    if not rest or not HEADING.match(rest[0]):
        raise RefusedError(
            f"after the hunk comes {rest[:1]!r}, not a dated entry heading")

    out = (lines[:start] + _trim_end(ordered[0]) + RULE
           + _trim_end(ordered[1]) + RULE + rest)
    return CRLF.join(out)


def insert_first(data: bytes, entry: bytes) -> bytes:
    """Put a new first entry at the top, giving the old first entry its rule.

    THE RULE IS THE WHOLE POINT OF USING THIS RATHER THAN AN EDITOR. See rule 2
    above: the entry that used to be first stops being exempt the moment this
    one goes in front of it.
    """
    lines = _split(data)
    if lines[:4] != PREAMBLE:
        raise RefusedError(f"the preamble is {lines[:4]!r}, not {PREAMBLE!r}")

    entry_lines = entry.replace(CRLF, b"\n").rstrip(b"\n").split(b"\n")
    # A RULE AT THE END OF THE ENTRY IS DROPPED, because the rule below is
    # written here, and an entry file that ended with one gave the log two in a
    # row. That happened three times on 2026-09-23 before a check saw it.
    while entry_lines and entry_lines[-1].strip() in (b"", b"---"):
        entry_lines.pop()
    if not HEADING.match(entry_lines[0]):
        raise RefusedError(
            f"the entry opens with {entry_lines[0]!r}, not a dated heading")
    if entry_lines[0] in lines:
        raise RefusedError(f"{entry_lines[0]!r} is already in the log")

    rest = lines[len(PREAMBLE):]
    while rest and rest[0] == b"":
        rest.pop(0)
    if not rest or not HEADING.match(rest[0]):
        raise RefusedError(
            f"after the preamble comes {rest[:1]!r}, not a dated entry heading")

    return CRLF.join(PREAMBLE + entry_lines + RULE + rest)


# === ORDER: check-order AND move ===
#
# WHY THESE EXIST. A merge with NO conflict can still leave an entry below an
# older one: git merges the two sides silently whenever the entries were inserted
# at different places, so `resolve` never runs. That happened twice on 2026-12-10
# and both were moved by hand.
#
# THE ORDER IS THE AUTHOR DATE OF THE COMMIT THAT FIRST WROTE THE HEADING, newest
# first, as `resolve --first` describes. Read here out of the history of the
# revision checked out, so on `development` that is usually a SQUASH commit: the
# branch commits are not in its history once their branch is deleted. Two limits
# follow, and neither is guessed around: an entry whose heading was reworded is
# dated by the reword, and an entry whose heading is in no commit yet (written in
# the working tree only) counts as the newest of all.
#
# A HELPER, NOT A GATE. On `development`, and on a branch after a catch-up merge,
# every entry that has already merged is dated by its SQUASH commit, and GitHub
# gives a squash commit the merge time as its author date, not the date of the
# branch commit that first wrote the entry. Measured on 443e90ea5 (#3280): author
# date and committer date both 2026-12-10T15:53:19, while that pull request's
# branch commits were authored from 11:54Z onward. So a count from `check-order`
# on `development` -- 149 of 1590 on 443e90ea5 -- is mostly merge order and is
# NOT a count of breaks of the rule. What it is right for is placing ONE new
# entry on a branch against the entries that have already merged. Neither
# continuous integration nor any test runs it on the real log, on purpose.

#: Sorts after every ISO 8601 date git prints, so an uncommitted entry is newest.
UNCOMMITTED = "~ not yet committed"


@dataclasses.dataclass(frozen=True)
class Entry:
    """One dated entry: its heading, the line it starts at, and its date."""

    heading: str
    line: int
    written: str


def first_written(path: pathlib.Path) -> dict[str, str]:
    """Every heading git has seen added to `path`, with its first author date.

    ONE `git log` FOR THE WHOLE HISTORY, oldest commit first, rather than one
    `git log -S` per heading: the log has hundreds of entries and each `-S` walks
    the whole history again. A heading seen added a second time (moved, or
    re-added after a revert) keeps the date it was first added.
    """
    path = path.resolve()
    done = subprocess.run(
        ["git", "log", "--reverse", "--no-renames", "--no-color", "--no-ext-diff",
         "--unified=0", "--format=%x01%aI", "--", path.name],
        cwd=path.parent, capture_output=True, check=True)
    dates: dict[str, str] = {}
    date = ""
    for raw in done.stdout.split(b"\n"):
        if raw.startswith(b"\x01"):
            date = raw[1:].decode("ascii").strip()
        elif raw.startswith(b"+## "):
            heading = raw[1:].rstrip(b"\r").decode("utf-8", errors="replace")
            if HEADING.match(heading.encode("utf-8")):
                dates.setdefault(heading, date)
    return dates


def entries(data: bytes, path: pathlib.Path) -> list[Entry]:
    """The log's dated entries, top to bottom, each with its first author date."""
    dates = first_written(path)
    out = []
    for index, line in enumerate(_split(data)):
        if HEADING.match(line):
            heading = line.decode("utf-8")
            out.append(Entry(heading, index, dates.get(heading, UNCOMMITTED)))
    return out


def out_of_order(data: bytes, path: pathlib.Path) -> list[tuple[Entry, Entry]]:
    """Each entry written later than the entry directly above it, with that one.

    ADJACENT PAIRS, because that is where a merge leaves the fault: an entry put
    too low is newer than the one above it. An entry put too HIGH shows as the
    entry below it being newer, so it is named as the `above` of that pair.
    """
    found = entries(data, path)
    return [(below, above) for above, below in zip(found, found[1:], strict=False)
            if below.written > above.written]


def move(data: bytes, word: str, path: pathlib.Path) -> bytes:
    """Move the one entry whose heading holds `word` to its place by date.

    ITS PLACE IS ABOVE THE FIRST ENTRY, FROM THE TOP, THAT WAS WRITTEN BEFORE IT.
    The block moved is every line from its heading to the next heading, so it
    carries the rule below it, and goes in front of a heading, which that rule
    then separates. NOTHING IS REWRITTEN: the result is the same lines in a
    different order, which is why the last entry, with no rule below it, is
    refused rather than given one.
    """
    lines = _split(data)
    found = entries(data, path)
    holding = [e for e in found if word.lower() in e.heading.lower()]
    if len(holding) != 1:
        raise RefusedError(
            f"{word!r} appears in {len(holding)} headings, not exactly one")
    moving = holding[0]
    position = found.index(moving)
    if position == len(found) - 1:
        raise RefusedError(
            f"{moving.heading!r} is the last entry, which has no rule below it "
            f"to carry; move it by hand")
    end = found[position + 1].line
    block = lines[moving.line:end]
    if block[-3:] != RULE:
        raise RefusedError(
            f"{moving.heading!r} does not end with exactly a blank line, a rule "
            f"and a blank line, so it is not moved: {block[-3:]!r}")

    others = [e for e in found if e is not moving]
    older = [e for e in others if e.written < moving.written]
    if not older:
        raise RefusedError(
            f"no entry is older than {moving.heading!r}, so its place would be "
            f"the end of the log; move it by hand")
    target = older[0]
    if others.index(target) == position:
        raise RefusedError(f"{moving.heading!r} is already in its place")

    rest = lines[:moving.line] + lines[end:]
    at = target.line if target.line < moving.line else target.line - len(block)
    return CRLF.join(rest[:at] + block + rest[at:])


def _main(argv: list[str] | None = None) -> int:
    # WRITES UTF-8 WHATEVER THE CONSOLE CODE PAGE IS. Every heading printed here
    # contains an EM DASH, and a child Python on Windows writes cp1252, which
    # encodes it as one byte that is not valid UTF-8. A caller capturing with
    # `encoding="utf-8"` then fails inside subprocess's reader thread and sees
    # `AttributeError: 'NoneType' object has no attribute 'strip'` -- naming
    # nothing about the cause -- while the EXIT CODE IS STILL 0.
    #
    # BOTH STREAMS, AND STDERR IS THE ONE THAT MATTERS MORE. The first version of
    # this reconfigured stdout alone, which fixed the path being tested and left
    # the path that was not: every REFUSED message goes to stderr and quotes the
    # two headings. Measured -- with stdout alone reconfigured, a refusing run
    # gives the caller `stderr is None` and no reason at all. The message you
    # need when something has gone wrong is exactly the one that was lost.
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.stderr.reconfigure(encoding="utf-8", errors="replace")

    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--path", type=pathlib.Path, default=DEFAULT_PATH,
                        help="the log to rewrite (default docs/DECISIONS.md)")
    parser.add_argument("--check", action="store_true",
                        help="report what would change and write nothing")
    sub = parser.add_subparsers(dest="command", required=True)

    resolving = sub.add_parser(
        "resolve", help="resolve one conflict at the top of the log")
    choosing = resolving.add_mutually_exclusive_group(required=True)
    choosing.add_argument(
        "--first", dest="first",
        help="a word appearing in the heading to write FIRST and not in the other "
             "one. That is the NEWER entry, which is not always yours: entries of "
             "one day go newest first by the author date of the branch commit "
             "that first wrote each (find it with git log -S on the heading, "
             "never the squash's date), and a merged entry never moves. check-order "
             "compares against merge times for entries that have already merged. "
             "Chosen by "
             "word rather than by conflict side because a rebase inverts the "
             "sides; see rule 1 in this module's docstring.")
    # THE OLD NAME, KEPT SO NOTES AND HABITS THAT USE IT STILL WORK, and hidden
    # because its name says "yours" where the rule says "newer". Issues #1964
    # and #1990.
    choosing.add_argument("--mine", dest="first", help=argparse.SUPPRESS)

    inserting = sub.add_parser(
        "insert", help="insert a new first entry, with no conflict present")
    inserting.add_argument("entry", type=pathlib.Path,
                           help="a file holding the entry, opening with its heading")

    order_help = (
        "list every entry written later than the entry above it, by the "
        "author date of the commit that first wrote its heading; exits 1 "
        "when there is one. A HELPER, NOT A GATE: on development and after "
        "a catch-up merge, entries that have already merged are dated by "
        "their squash (merge) time, not by the branch commit that first "
        "wrote them, so a count on development is not a count of rule "
        "breaks")
    sub.add_parser("check-order", help=order_help, description=order_help)

    moving = sub.add_parser(
        "move", help="move one entry to its place by date, as a whole block")
    moving.add_argument("word", help="a word appearing in that heading only")

    args = parser.parse_args(argv)
    data = args.path.read_bytes()

    if args.command == "check-order":
        found = out_of_order(data, args.path)
        for late, above in found:
            print(f"  {late.written}  {late.heading}")
            print(f"    is below {above.written}  {above.heading}")
        noun = "entry" if len(found) == 1 else "entries"
        print(f"  {len(found)} {noun} out of order")
        return 1 if found else 0

    if args.command == "move":
        out = move(data, args.word, args.path)
        print(f"  moved: {[e.heading for e in entries(data, args.path) if args.word.lower() in e.heading.lower()][0][:90]}")
    elif args.command == "resolve":
        upstream, other = conflict_headings(data)
        word = args.first.lower()
        holding = [h for h in (upstream, other) if word in h.lower()]
        if len(holding) != 1:
            raise RefusedError(
                f"{args.first!r} appears in {len(holding)} of the two headings, "
                f"not exactly one.\n  <<<<<<< side: {upstream}\n"
                f"  >>>>>>> side: {other}")
        first = holding[0]
        second = other if first == upstream else upstream
        print(f"  <<<<<<< side: {upstream}")
        print(f"  >>>>>>> side: {other}")
        print(f"  writing FIRST:  {first}")
        print(f"  writing SECOND: {second}")
        out = resolve(data, first.encode("utf-8"), second.encode("utf-8"))
    else:
        out = insert_first(data, args.entry.read_bytes())
        print(f"  inserted: {args.entry.read_bytes().split(CRLF)[0][:90]!r}")

    if args.check:
        print("  --check given: nothing written")
        return 0

    args.path.write_bytes(out)
    back = args.path.read_bytes()
    bare = back.count(b"\n") - back.count(CRLF)
    markers = sum(back.count(m) for m in (b"<<<<<<< ", b"=======", b">>>>>>> "))
    print(f"  written: {len(back):,} bytes, bare LF {bare}, markers left {markers}")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(_main())
    except RefusedError as refusal:
        sys.exit(f"REFUSED: {refusal}")
