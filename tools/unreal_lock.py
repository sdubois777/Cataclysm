"""Hold and release the right to run the Unreal editor, across every worktree.

WHY THIS EXISTS. Several Claude sessions now work on this repository at the same
time, each in its own git worktree. Most of what they do is independent. Three
things are not, because they all start the Unreal editor on this one machine:

    opening the interactive editor
    running the automation tests, which start one headless editor, or up to four
    regenerating the DataTable assets, which runs inside the editor

Two sessions doing any of those at once collide. tools/unreal_build.py says so in
its own docstring for the first case: the build refuses to start while the editor
is open, because Live Coding holds the binaries.

WHAT THIS DOES NOT PROTECT, because the engine already does. Compiling is
serialised by Unreal itself. UnrealBuildTool.cs line 446 builds its lock name
from the location of the UnrealBuildTool assembly -- the engine install path, not
the project path -- and BuildMode.cs line 51 asks for that lock. Every worktree
uses the same engine, so every build takes the same lock. tools/unreal_build.py
passes -WaitMutex, which makes a second build WAIT rather than fail. That is
correct behaviour and needs nothing from this module. It is worth knowing about,
though: a build that appears to hang for minutes is usually waiting for another
session's build, not stuck.

WHERE THE LOCK FILE LIVES, and why not in a worktree. The constraint is one
editor per machine, so a lock inside any single worktree's .claude/ would be
invisible to the others. It goes in the shared git directory instead, which
git rev-parse --git-common-dir reports identically from every worktree, and which
is never committed.

WHY THE HOLDER'S PROCESS IS NOT CHECKED FOR LIFE. The obvious way to ask whether
a recorded process is still running is os.kill(pid, 0). On Windows that does not
probe anything: Python's os.kill supports only CTRL_C_EVENT and CTRL_BREAK_EVENT,
and for any other signal it calls TerminateProcess. Written the obvious way, a
liveness check would kill the holder it was asking about. So the lock records
when it was taken and status reports the age, and taking a lock away from
somebody is a separate command that makes you name them.
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

#: Overrides where the lock file lives. Tests set this; nothing else should.
LOCK_PATH_VARIABLE = "CATACLYSM_UNREAL_LOCK"

#: How old a held lock must be before status calls it out as suspicious. A full
#: build and automation run is minutes, not hours, so anything past this is much
#: more likely a session that died than a session still working.
STALE_AFTER_HOURS = 3.0


def lock_path(environment: dict[str, str] | None = None) -> Path:
    """Where the lock file is, the same answer from every worktree."""
    env = os.environ if environment is None else environment
    override = env.get(LOCK_PATH_VARIABLE)
    if override:
        return Path(override)
    common = subprocess.run(
        ["git", "rev-parse", "--git-common-dir"],
        capture_output=True, text=True, check=True).stdout.strip()
    return Path(common).resolve() / "cataclysm-unreal-editor.lock"


#: Overrides where the engine marker lives. Tests set this; nothing else should.
ENGINE_MARKER_VARIABLE = "CATACLYSM_UNREAL_ENGINE_MARKER"


def engine_marker_path(environment: dict[str, str] | None = None) -> Path:
    """Where the engine marker is: beside the lock, the same answer from every worktree.

    WHAT IT IS FOR. The plan for moving from Unreal Engine 5.8 to 5.9
    (approved by the coordinating session 2026-12-18). UnrealBuildTool names
    its build lock from the engine's install path, so a 5.8 build and a 5.9
    build take different locks and neither waits for the other. Each checkout
    builds with the engine its own copy of `tools/unreal_build.py` names, so
    during a switch a checkout that has not caught up would build with the old
    engine while others build with the new one. This file holds the engine
    version the machine is on, for example `5.9`, and
    `unreal_build.refuse_a_different_engine` refuses to build or run an editor
    with any other. No file means no claim, and nothing is refused.
    """
    env = os.environ if environment is None else environment
    override = env.get(ENGINE_MARKER_VARIABLE)
    if override:
        return Path(override)
    return lock_path(environment).with_name("cataclysm-unreal-engine.txt")


def read_engine_marker(path: Path) -> str | None:
    """The engine version the marker names, such as `5.9`, or None when there is no marker.

    AN UNREADABLE OR EMPTY MARKER IS RETURNED AS WHAT IT HOLDS, an empty
    string, and not as None: a marker somebody wrote and that cannot be read
    must refuse every engine rather than allow every engine, as an unreadable
    lock counts as held (`read_holder`).
    """
    if not path.is_file():
        return None
    try:
        return path.read_text(encoding="utf-8").strip()
    except OSError:
        return ""


def set_engine_marker(version: str, path: Path) -> str:
    """Write the marker. The coordinating session does this once, at the switch."""
    version = version.strip()
    if not version:
        raise ValueError("an engine version such as 5.9 is required")
    path.write_text(version + "\n", encoding="utf-8")
    record_transition(path, "engine set {}".format(version))
    return "The machine is on Unreal Engine {}. Builds with any other engine are refused.".format(version)


def clear_engine_marker(path: Path) -> str:
    """Remove the marker, so every engine is allowed again."""
    if path.is_file():
        path.unlink()
        record_transition(path, "engine cleared")
        return "The engine marker is removed. Every engine is allowed."
    return "There is no engine marker. Every engine is allowed."


def history_path(path: Path) -> Path:
    """The append-only history beside the lock: the same name with `.log`.

    WHY THIS EXISTS. Issue #1654. The lock file holds only its current holder,
    so once the next session takes over nothing says whether the previous one
    released or was stolen from. On 2026-09-12 that cost two interruptions to
    working sessions to answer a question two lines here would have answered.
    Same directory as the lock, so every worktree sees one copy and it is
    never committed.
    """
    return path.with_suffix(".log")


def record_transition(path: Path, what: str) -> None:
    """Append one line to the history. NEVER A REASON TO FAIL THE LOCK: the
    lock is the thing that matters and the history is diagnostics, so a
    history that cannot be written is silently not written."""
    line = "{} {}\n".format(datetime.now(timezone.utc).isoformat(timespec="seconds"), what)
    try:
        with open(history_path(path), "a", encoding="utf-8") as handle:
            handle.write(line)
    except OSError:
        pass


def history(path: Path, last: int = 5) -> str:
    """The last `last` transitions, oldest first, or a line saying there are none.

    A coordinating session reads this instead of asking two working sessions
    whether a handover was a release or a steal. A `release X` followed by
    `acquire Y` was clean; a `steal Y from X` was not.
    """
    try:
        lines = history_path(path).read_text(encoding="utf-8").splitlines()
    except OSError:
        return "No lock history recorded."
    lines = [line for line in lines if line.strip()]
    if not lines:
        return "No lock history recorded."
    return "\n".join(lines[-last:])


def read_holder(path: Path) -> dict[str, str] | None:
    """Who holds the lock, or None if it is free.

    A lock file that cannot be parsed counts as held by an unknown session
    rather than as free. Treating unreadable as free is how two editors get
    opened.
    """
    if not path.is_file():
        return None
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (json.JSONDecodeError, OSError):
        return {"holder": "unknown (lock file is unreadable)", "taken": ""}


def age_hours(record: dict[str, str]) -> float | None:
    """How long the lock has been held, or None if the record does not say."""
    taken = record.get("taken")
    if not taken:
        return None
    try:
        when = datetime.fromisoformat(taken)
    except ValueError:
        return None
    return (datetime.now(timezone.utc) - when).total_seconds() / 3600.0


def acquire(holder: str, path: Path) -> tuple[bool, str]:
    """Take the lock, or report who already has it.

    The file is created with O_CREAT | O_EXCL, so two sessions asking at the same
    moment cannot both succeed. Reading first and writing second would let them.
    """
    record = json.dumps({
        "holder": holder,
        "taken": datetime.now(timezone.utc).isoformat(),
        "pid": os.getpid(),
    })
    try:
        descriptor = os.open(path, os.O_CREAT | os.O_EXCL | os.O_WRONLY)
    except FileExistsError:
        current = read_holder(path) or {}
        return False, (
            "The Unreal editor is held by {} since {}. Wait, or ask them to run "
            "python tools/unreal_lock.py release <their name>.".format(
                current.get("holder", "unknown"),
                current.get("taken") or "an unrecorded time"))
    with os.fdopen(descriptor, "w", encoding="utf-8") as handle:
        handle.write(record)
    record_transition(path, "acquire {}".format(holder))
    return True, "{} holds the Unreal editor.".format(holder)


def release(holder: str, path: Path) -> tuple[bool, str]:
    """Give the lock back. Only the session that took it may.

    Letting anybody release it turns the lock into a suggestion: a session that
    wrongly believes itself the holder would free an editor somebody else is
    using.
    """
    current = read_holder(path)
    if current is None:
        return False, "The Unreal editor lock is already free."
    if current.get("holder") != holder:
        return False, (
            "{} does not hold the lock; {} does. To take it anyway: "
            "python tools/unreal_lock.py steal {} --from {}".format(
                holder, current.get("holder"), holder, current.get("holder")))
    path.unlink()
    record_transition(path, "release {}".format(holder))
    return True, "{} released the Unreal editor.".format(holder)


def steal(holder: str, expected: str, path: Path) -> tuple[bool, str]:
    """Take the lock from a session that is gone.

    Naming the current holder is the whole safeguard. It fails if they are not
    who you thought, which is the case where you are about to interrupt somebody
    still working.
    """
    current = read_holder(path)
    if current is None:
        return acquire(holder, path)
    if current.get("holder") != expected:
        return False, (
            "Refusing to steal: you named {}, but {} holds it. Check again "
            "before taking it.".format(expected, current.get("holder")))
    path.unlink()
    record_transition(path, "steal {} from {}".format(holder, expected))
    return acquire(holder, path)


def status(path: Path) -> str:
    """One line saying whether the editor is free, and for how long if not."""
    current = read_holder(path)
    if current is None:
        return "The Unreal editor is free."
    hours = age_hours(current)
    if hours is None:
        return "Held by {} (start time not recorded).".format(current.get("holder"))
    warning = ""
    if hours >= STALE_AFTER_HOURS:
        warning = (
            " That is over {:g} hours, which is longer than any build and test "
            "run takes. The session may be gone; confirm before stealing "
            "it.".format(STALE_AFTER_HOURS))
    return "Held by {} for {:.1f} hours.{}".format(
        current.get("holder"), hours, warning)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = parser.add_subparsers(dest="command", required=True)
    for name in ("acquire", "release"):
        one = sub.add_parser(name)
        one.add_argument("holder", help="a name for your session")
    stealer = sub.add_parser("steal")
    stealer.add_argument("holder", help="a name for your session")
    stealer.add_argument("--from", dest="expected", required=True,
                         help="who you believe currently holds it")
    stat = sub.add_parser("status")
    stat.add_argument("--history", type=int, default=0, metavar="N",
                      help="also print the last N transitions (issue #1654)")
    engine = sub.add_parser("engine", help="show, set or clear the engine version the machine is on")
    engine.add_argument("action", nargs="?", choices=("show", "set", "clear"), default="show")
    engine.add_argument("version", nargs="?", help="with set: the version, such as 5.9")

    args = parser.parse_args(argv)
    if args.command == "engine":
        marker = engine_marker_path()
        if args.action == "set":
            if not args.version:
                parser.error("engine set needs a version, such as 5.9")
            print(set_engine_marker(args.version, marker))
        elif args.action == "clear":
            print(clear_engine_marker(marker))
        else:
            named = read_engine_marker(marker)
            print("There is no engine marker. Every engine is allowed." if named is None
                  else "The machine is on Unreal Engine {!r} ({}).".format(named, marker))
        return 0
    path = lock_path()

    if args.command == "status":
        print(status(path))
        if args.history:
            print(history(path, args.history))
        return 0
    if args.command == "acquire":
        ok, message = acquire(args.holder, path)
    elif args.command == "release":
        ok, message = release(args.holder, path)
    else:
        ok, message = steal(args.holder, args.expected, path)
    print(message)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
