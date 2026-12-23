"""Makes the pictures of the skill bar again from nothing: Blender for the forms, then numpy and Pillow for fire, light and edge, then the sheet.

    python tools/models/skillpic_make.py <folder outside the repository> [<name> ...]

Without names it makes all of them. `pictures/<name>.png` in that folder are the results, 256 dots each way, and `sheet.png` shows them large and on
the bar. BLENDER_COMMAND says how to start Blender, words apart; on the shared desktop that is the script that hands out places for it.
"""

from __future__ import annotations

import os
import pathlib
import shlex
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
NAMES = ("slipstream", "emberpierce", "everywhere_at_once", "ashwalk", "echo", "pall_of_ending", "groundbreaker", "molten_crush", "break_the_world", "crater", "upthrust", "conflagration")
#: Dots each way and samples of what Blender renders; how many Blenders and how many finishers run beside each other.
DOTS, SAMPLES, BLENDERS, FINISHERS = 768, 96, 2, 3


def beside_each_other(command, names, many):
    """The same command with the names shared out; the first that fails stops all with its number."""
    parts = [names[k::many] for k in range(many) if names[k::many]]
    quiet = {**os.environ, "OMP_NUM_THREADS": "1", "OPENBLAS_NUM_THREADS": "1"}
    ends = [k.wait() for k in [subprocess.Popen([*command, *part], env=quiet) for part in parts]]
    if any(ends):
        sys.exit(next(k for k in ends if k))


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    folder, names = pathlib.Path(sys.argv[1]).resolve(), sys.argv[2:] or list(NAMES)
    if unknown := set(names) - set(NAMES):
        sys.exit(f"no such picture: {', '.join(sorted(unknown))}")
    blender = shlex.split(os.environ.get("BLENDER_COMMAND", "blender"))
    beside_each_other([*blender, "--background", "--factory-startup", "--python-exit-code", "1", "--python", str(HERE / "skillpic_scenes.py"), "--", str(folder / "seen"), str(DOTS), str(SAMPLES)], names, BLENDERS)
    beside_each_other([sys.executable, str(HERE / "skillpic_finish.py"), str(folder / "seen"), str(folder / "pictures")], names, FINISHERS)
    if all((folder / "pictures" / f"{k}.png").exists() for k in NAMES):
        subprocess.run([sys.executable, str(HERE / "skillpic_sheet.py"), str(folder / "pictures"), str(folder / "sheet.png")], check=True)


if __name__ == "__main__":
    main()
