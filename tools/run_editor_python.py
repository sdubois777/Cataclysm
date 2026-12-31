"""Run a Python script inside the Unreal editor, and say why when it cannot.

    python tools/run_editor_python.py tools/generate_datatable_assets.py

WHY THIS EXISTS. Issue #279. `tools/generate_datatable_assets.py` and
`tools/generate_input_assets.py` do not run in the system Python. They run inside
the editor's interpreter, launched through the `pythonscript` commandlet. Loading
this project needs its three compiled C++ modules in `game/Binaries/Win64/`, and
that directory is gitignored, so a **git worktree does not have one**.

Started against a worktree, the editor runs for about twenty seconds, prints an
ordinary-looking startup log ending in

    LogShaderCompilers: Display: Exiting ShaderCompilingThread

and exits. Nothing is written, nothing says the script did not run, and
`git status` shows no change. The CSV files then disagree with the DataTable
assets built from them, and the only thing that notices is
`tools/tests/test_datatable_assets_are_current.py`, which reports it as stale
assets rather than as a generator that never ran.

WHAT THIS DOES. Two checks either side of the editor.

**Before**: refuse to start unless the engine, the `.uproject` and the project's
compiled modules are all present. A missing `game/Binaries/Win64/` is reported as
what it is, and the message says outright when this checkout is a git worktree.

**After**: read the run's log and fail unless the commandlet reported both
starting this script and finishing without errors. That is what catches the
silent case: an editor that gave up before reaching the Python plugin never logs
`Running Python script:` at all. The log is this runner's own file,
`game/Saved/Logs/run_editor_python.log`, not the editor's default
`Cataclysm.log` — see RUN_LOG for why that matters.

    IT IS NOT ENOUGH TO LOOK FOR THE `LogPython` CATEGORY. Engine plugins run
    their own start-up scripts and log 40 lines under it before the `-script=`
    file is reached, so a run in which the script raised still has plenty of
    them. The first version of this file checked exactly that and reported a
    script that called `unreal.log_error` and raised `SystemExit(1)` as a
    success. See SCRIPT_STARTED.

**AFTER, SECOND**: report every file the run left changed. Issue #414. Running the
editor dirties the working tree in ways the script did not ask for: it re-saves
assets it merely happened to load. `.uasset` is stored in git LFS, so an
incidental re-save is a new binary object rather than a readable diff. Somebody
who runs a generator and then types `git add -A` commits an engine version bump
to a Blueprint they never opened, inside a pull request about something else, and
no reviewer can read it.

    IT USED TO REPORT `game/Config/DefaultEditor.ini` AS WELL, which the editor
    rewrites with about 57 kilobytes of asset-viewer preview scene profiles. That
    file is gitignored as of issue #427, so it can no longer appear in the report
    at all: `git status --porcelain --untracked-files=all` does not list ignored
    files. Ignoring it was held up until #427 because its one committed line,
    `bAllowMultiplePIEInstances=True`, would have gone with it. That line did
    nothing -- the name appears nowhere in Unreal 5.8's source.

    IT REPORTS RATHER THAN REVERTS, and that is deliberate. The script's own
    output is a change to the working tree as well, and this runner has no way of
    telling the two apart -- the generators exist precisely to write assets. The
    person who ran it does know. What was missing was a list to look at.

WHAT THIS DOES NOT DO. It does not make a worktree work. Sharing the ordinary
checkout's `game/Binaries/` through a junction would let the editor start, but
those binaries are built from `game/Source/`, and a worktree exists precisely to
hold a different version of that tree. The editor would then load C++ that does
not match the source beside it and report nothing. That is a worse silent failure
than the one this replaces, so the answer here is to name the cause and stop.
Run the generator in the ordinary checkout instead; `game/README.md` says how.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys

from unreal_build import (
    BELOW_NORMAL,
    EDITOR_CMD,
    ENGINE_ROOT,
    GAME_DIR,
    MCP_SERVER_OFF,
    PROJECT_FILE,
    REPO_ROOT,
    EngineMismatch,
    refuse_a_different_engine,
)

#: Where UnrealBuildTool puts this project's compiled editor modules. Gitignored,
#: because it is build output regenerated from `game/Source/`.
PROJECT_BINARIES = GAME_DIR / "Binaries" / "Win64"

#: This runner's own log, passed to the editor with `-abslog=`.
#:
#: NOT `Cataclysm.log`, THE DEFAULT, and it cannot be. An editor that is already
#: open holds that file, so deleting it first raises
#: `PermissionError: [WinError 32] The process cannot access the file because it
#: is being used by another process`, and reading it afterwards would give this
#: runner the interactive editor's output rather than the commandlet's. A
#: dedicated file avoids both. The generators are normally run with the editor
#: open, so this is the ordinary case and not an edge one.
RUN_LOG = GAME_DIR / "Saved" / "Logs" / "run_editor_python.log"

#: One editor module DLL per entry in the `.uproject`'s Modules list. Checking
#: for named files rather than for a non-empty directory matters: a worktree that
#: has had an editor pointed at it once has a `Binaries/Win64/` holding only
#: `UnrealEditor.modules` and a `D3D12/` folder, and that is not a built project.
REQUIRED_MODULE_LIBRARIES = (
    "UnrealEditor-Cataclysm.dll",
    "UnrealEditor-CataclysmEmpire.dll",
    "UnrealEditor-CataclysmEditor.dll",
)

#: What the commandlet logs when it starts the script it was given. The path it
#: names is checked against the script that was asked for, so a `-script=` the
#: engine could not resolve is reported as the script not running rather than as
#: a success.
#:
#: NOT `LogPython`, WHICH IS NOT EVIDENCE OF ANYTHING. Several engine plugins run
#: their own `init_unreal.py` at start-up and log under `LogPython`, so that
#: category appears in the log of a run whose script never executed. Checked
#: against a real run: an editor loading this project writes 40 `LogPython` lines
#: before it reaches the `-script=` file at all.
SCRIPT_STARTED = "LogPythonScriptCommandlet: Display: Running Python script:"

#: What the commandlet logs when the script returned without raising.
SCRIPT_SUCCEEDED = ("LogPythonScriptCommandlet: Display: "
                    "Python script executed successfully")

#: What it logs when the script raised or called `unreal.log_error`. Both
#: generators call `unreal.log_error` and then `raise SystemExit(1)` on any
#: failure, which produces exactly this line.
SCRIPT_FAILED = ("LogPythonScriptCommandlet: Error: "
                 "Python script executed with errors")


class CannotRunEditorScript(RuntimeError):
    """A precondition failed, or the script did not run. The message says which."""


def working_tree_state() -> dict[str, str]:
    """Every path git considers changed, against its status code.

    Untracked files are included, because an asset the editor wrote for the first
    time is exactly as easy to commit by accident as one it modified.

    An empty result when git cannot be run at all is deliberate: this is a
    reporting aid, and a missing git must not stop a generator from running.
    """
    try:
        finished = subprocess.run(
            ["git", "status", "--porcelain", "--untracked-files=all"],
            capture_output=True, text=True, cwd=REPO_ROOT, check=False)
    except OSError:
        return {}

    if finished.returncode != 0:
        return {}

    state: dict[str, str] = {}
    for line in finished.stdout.splitlines():
        if len(line) < 4:
            continue
        # Porcelain format is two status characters, a space, then the path. A
        # renamed entry is "old -> new"; the new name is what is on disk.
        code, path = line[:2], line[3:].strip()
        if " -> " in path:
            path = path.split(" -> ", 1)[1]
        state[path.strip('"')] = code
    return state


def changes_between(before: dict[str, str],
                    after: dict[str, str]) -> list[tuple[str, str]]:
    """Paths whose git status is not what it was, with the status they now have.

    A path that was already modified before the run and is still modified is not
    reported: the run did not do that. A path whose status CHANGED is, because
    modified-then-also-staged is a different fact from untouched.
    """
    return sorted((path, code) for path, code in after.items()
                  if before.get(path) != code)


def describe_changes(changes: list[tuple[str, str]]) -> str:
    """The report printed after a run. Empty when the run changed nothing."""
    if not changes:
        return ""

    lines = [f"The editor run left {len(changes)} file(s) changed:"]
    for path, code in changes:
        note = "   <- binary, stored in git LFS" if path.endswith(
            (".uasset", ".umap")) else ""
        lines.append(f"  {code} {path}{note}")

    lines += [
        "",
        "Some of these are what the script was for. Check the rest before",
        "committing: the editor re-saves assets it merely loaded, and a .uasset",
        "change cannot be reviewed by reading it. Issue #414.",
        "",
    ]

    # TWO DIFFERENT COMMANDS, BECAUSE NEITHER WORKS ON THE OTHER CASE.
    # `git checkout --` restores a tracked file and does nothing whatever to an
    # untracked one, which is what a newly written asset is. Printing only that
    # would send somebody to a command that reports success and leaves the file
    # exactly where it was.
    if any(code != "??" for _, code in changes):
        lines.append(
            "  git checkout -- <path>   to discard a change to a tracked file")
    if any(code == "??" for _, code in changes):
        lines.append(
            "  git clean -f <path>      to remove one that is untracked (??)")

    return "\n".join(lines)


def is_worktree(path: pathlib.Path | None = None) -> bool:
    """Whether this checkout is a linked git worktree rather than the original.

    A worktree's `.git` is a FILE holding a `gitdir:` line. An ordinary
    checkout's is a directory. This is only used to make the message specific,
    so a repository with no `.git` at all answers False.
    """
    return ((path or REPO_ROOT) / ".git").is_file()


def missing_module_libraries() -> list[str]:
    """Which of this project's compiled editor modules are not on disk."""
    return [name for name in REQUIRED_MODULE_LIBRARIES
            if not (PROJECT_BINARIES / name).is_file()]


def missing_binaries_message(missing: list[str], worktree: bool) -> str:
    """What to say when the project's compiled modules are not there.

    Separate from check_preconditions() so it can be tested anywhere. The engine
    is not installed on the continuous integration runner, so a test that reached
    this through check_preconditions() would get the "editor is not at" message
    instead and pass or fail for the wrong reason.
    """
    message = [
        "The editor cannot be started.",
        f"This project's compiled modules are not in {PROJECT_BINARIES}.",
        "  Missing: " + ", ".join(missing),
        "",
        "The editor cannot load a project whose C++ modules are not built. It",
        "would start, run for about twenty seconds, write nothing, and exit",
        "without saying why. That is issue #279.",
    ]
    if worktree:
        message += [
            "",
            f"THIS CHECKOUT IS A GIT WORKTREE ({REPO_ROOT}).",
            "game/Binaries/ is gitignored, so a worktree never has one, and",
            "building one here is not the answer either: see the note at the top",
            "of tools/run_editor_python.py. Run the generator in the ordinary",
            "checkout and copy the result back. game/README.md says how.",
        ]
    else:
        message += [
            "",
            "Build the editor target first:",
            '  "$UE_ROOT/Engine/Build/BatchFiles/Build.bat" CataclysmEditor '
            f"Win64 Development -Project={PROJECT_FILE} -WaitMutex",
        ]
    return "\n".join(message)


def check_preconditions() -> None:
    """Raise CannotRunEditorScript unless the editor can actually load the project."""
    try:
        refuse_a_different_engine("run an editor script")
    except EngineMismatch as mismatch:
        raise CannotRunEditorScript(str(mismatch)) from None

    if not EDITOR_CMD.is_file():
        raise CannotRunEditorScript(
            f"The Unreal editor is not at {EDITOR_CMD}.\n"
            f"  Set UE_ROOT to the engine installation directory. It is "
            f"currently {ENGINE_ROOT}.")

    if not PROJECT_FILE.is_file():
        raise CannotRunEditorScript(f"{PROJECT_FILE} does not exist.")

    missing = missing_module_libraries()
    if missing:
        raise CannotRunEditorScript(missing_binaries_message(missing, is_worktree()))


def _comparable(path: str) -> str:
    """A path in a form two spellings of the same file agree on.

    The engine logs Windows separators and its own capitalisation, and the
    caller's path came from the command line, so neither the slashes nor the
    case can be relied on to match.
    """
    return path.replace("\\", "/").casefold().strip()


def script_started(log_text: str, script: pathlib.Path) -> bool:
    """Whether the commandlet reported starting THIS script.

    Naming the script matters. A `-script=` path the engine cannot resolve
    produces a log that still has the plugins' own start-up chatter in it, so
    any looser check reports a run that did nothing as a success.
    """
    wanted = _comparable(str(script))
    return any(SCRIPT_STARTED in line and wanted in _comparable(line)
               for line in log_text.splitlines())


def script_outcome(log_text: str) -> str:
    """"succeeded", "failed", or "unknown", from the commandlet's own report."""
    if SCRIPT_FAILED in log_text:
        return "failed"
    if SCRIPT_SUCCEEDED in log_text:
        return "succeeded"
    return "unknown"


#: THE ENGINE'S SWITCH THAT GIVES A COMMANDLET A RENDERER, added to the editor's command line only when a run asks for
#: it (`--allow-rendering`). Unreal 5.9 refuses to compile a material in a commandlet without one:
#: `MaterialEditingLibrary.recompile_material` raises "this editor has no renderer, so materials can't be compiled. Run
#: without -nullrhi, or pass -AllowCommandletRendering to a commandlet." (measured on the 5.9 trial branch,
#: 2026-12-17, building M_EchoGhost). The generators that build a material need it, and the skill effects have only been run with it; the other generators
#: stay renderer-free so they start no GPU work. 5.8 declares the same switch (`IsAllowCommandletRendering`,
#: CoreGlobals.h).
ALLOW_RENDERING = "-AllowCommandletRendering"

#: FBX FILES COME IN THROUGH THE OLDER IMPORTER, `FbxFactory`, WHICH READS THE SETTINGS OUR SCRIPTS GIVE IT. Over a file that is there already Unreal 5.9
#: hands the work to its newer one, Interchange, without a word, and that does not read them: a movement of the Voidling came in with its forearms turned by 90 degrees
#: between two pictures. Measured 2026-12-24: with this switch a movement brought in over the old one is the same as one brought in with the old file moved away, 0.000 cm
#: apart. `FbxFactory.cpp` asks for the switch (`Interchange.FeatureFlags.Import.FBX`).
OLDER_FBX_IMPORTER = "-dpcvars=Interchange.FeatureFlags.Import.FBX=0"


def editor_command(script: pathlib.Path, log: pathlib.Path, allow_rendering: bool, plugins: tuple = ()) -> list[str]:
    """What starts an editor that runs `script` and writes its log to `log`. `run_editor_shares.py` starts its editors
    with this too. `plugins` are engine plug-ins the project leaves off and this one run needs (`-EnablePlugins=`)."""
    # `-script=` MUST be absolute. A relative path resolves from the engine's own
    # binaries directory, not from here, and fails with `Could not load Python
    # file 'C:/Program Files/.../Engine/Binaries/tools/...'`.
    return [str(EDITOR_CMD), str(PROJECT_FILE), "-run=pythonscript",
            f"-script={script}", f"-abslog={log}",
            "-unattended", "-nopause", "-nosplash",
            # NO MCP SERVER IN THIS EDITOR EITHER: it started one on port 8000 like the test editor (the forge's asset
            # run, 2026-11-19). `unreal_build.MCP_SERVER_OFF` says why. Issue #2745.
            MCP_SERVER_OFF, OLDER_FBX_IMPORTER, *([ALLOW_RENDERING] if allow_rendering else []),
            *([f"-EnablePlugins={','.join(plugins)}"] if plugins else [])]


def read_log_of_success(script: pathlib.Path, log: pathlib.Path) -> str:
    """The log of an editor that has ended, or CannotRunEditorScript unless it says that `script` ran without errors."""
    if not log.is_file():
        raise CannotRunEditorScript(
            f"{log} was not written. The editor produced no log at all, "
            "which usually means it failed to start.")

    log_text = log.read_text(encoding="utf-8", errors="replace")

    if not script_started(log_text, script):
        raise CannotRunEditorScript(
            f"The editor ran and exited without ever starting {script.name}.\n"
            f"  Read {log} for what it did instead.\n"
            "  The usual causes are a project whose C++ modules are not built "
            "(issue #279) and a -script= path the engine could not resolve.")

    outcome = script_outcome(log_text)
    if outcome == "failed":
        raise CannotRunEditorScript(
            f"{script.name} ran and reported errors.\n"
            f"  Read {log}; the failing lines are logged under LogPython.")
    if outcome == "unknown":
        raise CannotRunEditorScript(
            f"{script.name} started but the commandlet reported neither success "
            f"nor failure.\n  Read {log}. The editor may have been killed "
            "part way through.")
    return log_text


def run(script: pathlib.Path, timeout: float = 1800.0,
        changes: list[tuple[str, str]] | None = None, allow_rendering: bool = False, plugins: tuple = ()) -> str:
    """Run one script inside the editor and return what the log said.

    The log is deleted first, so a run that writes nothing cannot be mistaken for
    the previous run's output.

    @param changes  filled in, if given, with every path whose git status the run
        changed. A list rather than a second return value so that callers which
        only want the log are unaffected, and so that a run which raises still
        leaves the caller holding what it dirtied before it failed.
    @param allow_rendering  give the editor a renderer (`ALLOW_RENDERING`), which
        a script that compiles a material needs.
    """
    check_preconditions()

    before = working_tree_state()

    script = script.resolve()
    if not script.is_file():
        raise CannotRunEditorScript(f"{script} does not exist.")

    RUN_LOG.parent.mkdir(parents=True, exist_ok=True)
    try:
        RUN_LOG.unlink(missing_ok=True)
    except OSError as locked:
        raise CannotRunEditorScript(
            f"{RUN_LOG} could not be deleted: {locked}\n"
            "  Another process is holding it. Close whatever is reading it and "
            "run this again.") from locked

    subprocess.run(
        editor_command(script, RUN_LOG, allow_rendering, plugins),
        capture_output=True, text=True, cwd=GAME_DIR, timeout=timeout, check=False,
        creationflags=BELOW_NORMAL)

    # BEFORE THE LOG IS JUDGED, so that a run which started the editor, dirtied
    # the tree and then failed still reports what it dirtied. That is the case
    # where the reader most needs the list, because a failed run is one nobody
    # expects to have changed anything.
    if changes is not None:
        changes[:] = changes_between(before, working_tree_state())

    return read_log_of_success(script, RUN_LOG)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Run a Python script inside the Unreal editor.")
    parser.add_argument("script",
                        help="path to the script, relative to the repository "
                             "root or absolute")
    parser.add_argument("--timeout", type=float, default=1800.0,
                        help="seconds to wait for the editor (default 1800)")
    parser.add_argument("--allow-rendering", action="store_true",
                        help="give the editor a renderer (-AllowCommandletRendering); "
                             "the material generators need it")
    parser.add_argument("--enable-plugins", default="",
                        help="engine plug-ins this run needs and the project leaves off, with commas between them "
                             "(-EnablePlugins=); generate_player_bodies.py reads Epic's materials out of two")
    args = parser.parse_args(argv)

    script = pathlib.Path(args.script)
    if not script.is_absolute():
        script = REPO_ROOT / script

    changes: list[tuple[str, str]] = []
    try:
        plugins = tuple(one for one in args.enable_plugins.split(",") if one)
        run(script, timeout=args.timeout, changes=changes, allow_rendering=args.allow_rendering, **({"plugins": plugins} if plugins else {}))
    except CannotRunEditorScript as failure:
        # Not prefixed with "did not run": one of the three failures is a script
        # that ran and reported errors, and saying it did not run would be false.
        print(failure, file=sys.stderr)
        # PRINTED ON THE FAILING PATH TOO. A run that failed part way through may
        # still have left assets rewritten, and that is the case where nobody
        # thinks to look.
        report = describe_changes(changes)
        if report:
            print("", file=sys.stderr)
            print(report, file=sys.stderr)
        return 2

    print(f"{script.name} ran. Read {RUN_LOG} for what it did.")

    report = describe_changes(changes)
    if report:
        print("")
        print(report)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
