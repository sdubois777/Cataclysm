"""Every piece of the Void's town in the game, each beside its drawing, one eye in five states and ten seconds of two arms.

    python tools/void_town_pieces.py <worktree root> <a new or empty folder> [--beside <folder of drawings> ...]

It needs a build and what `tools/generate_void_pieces.py` makes. `CataclysmTownPiecesFilm.cpp` is the game's half. A drawing is `t_<piece>.png` or
`s1_<piece>.png` in one of the folders, as `void_piece_2_sheet.py` and `void_piece_houses_sheet.py` leave them. The sheets are `houses.jpg`, `chapel.jpg`,
`arms.jpg`, `growth.jpg`, `things.jpg` and `eye.jpg`, the film is `walk.mp4`.

Exit code 0: the game ended by itself, every picture is there, no model was missing and no material failed.
"""
from __future__ import annotations

import argparse
import pathlib
import re

from effect_shots import outside_the_repository
from village_film import VILLAGE_MAP, broken, join_the_walk, play

ROWS = pathlib.Path(__file__).resolve().parents[1] / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmTownPieceRows.inl"
EYES = ("eye_open", "eye_half", "eye_shut", "eye_left", "eye_right")
SAID = re.compile(r"TOWN PIECES: .*")
#: The sheets: which pieces by the beginning of their names, and the part of a picture 2560 by 1440 that is shown (left, top, right, bottom).
WIDE, NEAR = (480, 120, 2080, 1320), (760, 330, 1800, 1110)
SHEETS = {"houses": (("house", "ruin", "low", "heap"), WIDE), "chapel": (("wall", "corner", "buttress", "door", "column", "drum", "altar", "tomb", "rafters"), WIDE), "arms": (("arm",), WIDE),
          "growth": (("growth", "sac_", "slime"), NEAR),
          "things": (("fountain", "well", "stall", "cart", "bench", "barrel", "crate", "sack", "jar", "wheel", "planks", "stone", "fallen", "fill", "bed", "hearth", "drift", "sunken", "city"), WIDE)}
SMALL = ("heap", "column_broken", "drum", "altar", "tomb", "bench", "barrel", "crate", "jar", "wheel", "planks", "stone", "fallen", "bed")


def names() -> list[str]:
    return re.findall(r'^\{TEXT\("(\w+)"\)', ROWS.read_text(encoding="utf-8"), re.M)


def sheet(pairs, path: pathlib.Path, across: int, size=(470, 352)) -> None:
    """Pictures in rows, each with its name, cut to one shape."""
    from PIL import Image, ImageDraw, ImageOps

    wide, high = size
    made = Image.new("RGB", (across * (wide + 4), -(-len(pairs) // across) * (high + 4)), (90, 90, 90))
    for number, (name, one) in enumerate(pairs):
        at = (number % across * (wide + 4), number // across * (high + 4))
        made.paste(ImageOps.fit(one, size, Image.Resampling.LANCZOS) if one else Image.new("RGB", size), at)
        ImageDraw.Draw(made).text((at[0] + 8, at[1] + 6), name, fill=(240, 240, 240), font_size=20, stroke_width=2, stroke_fill=(0, 0, 0))
    made.save(path, quality=88)
    print(f"{path}: {made.width} by {made.height}")


def sheets(folder: pathlib.Path, drawn: list[pathlib.Path]) -> None:
    from PIL import Image

    for title, (starts, part) in SHEETS.items():
        pairs = []
        for name in (one for one in names() if one.startswith(starts)):
            old = next((place / f"{head}_{name}.png" for place in drawn for head in ("t", "s1") if (place / f"{head}_{name}.png").is_file()), None)
            pairs += [(f"{name}: drawn" if old else f"{name}: no drawing", Image.open(old).convert("RGB") if old else None),
                      (f"{name}: in the game", Image.open(folder / f"{name}.png").convert("RGB").crop(NEAR if name.startswith(SMALL) else part))]
        sheet(pairs, folder / f"{title}.jpg", 4)
    sheet([(name, Image.open(folder / f"{name}.png").convert("RGB").crop((640, 180, 1920, 1140))) for name in EYES], folder / "eye.jpg", 5)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("root", type=pathlib.Path)
    parser.add_argument("folder", type=pathlib.Path)
    parser.add_argument("--beside", type=pathlib.Path, nargs="*", default=[], help="folders with the drawings")
    asked = parser.parse_args(argv)
    root, folder = asked.root.resolve(), asked.folder.resolve()
    if not outside_the_repository(folder):
        parser.error("the folder must lie outside the repository")
    folder.mkdir(parents=True, exist_ok=True)
    log = play(root, folder, VILLAGE_MAP, f"Cataclysm.TownPieces {folder.as_posix()}", high=1440)
    lines, wrong = list(dict.fromkeys(match.group(0).strip() for match in SAID.finditer(log))), broken(log)
    print("\n".join(lines + wrong) or "THE GAME SAID NOTHING.")
    ended = any(line.startswith("TOWN PIECES: ended with") and ", as it should" in line for line in lines)
    missing = [name for name in (*names(), *EYES) if not (folder / f"{name}.png").is_file()]
    walk = join_the_walk(folder)
    print(f"{len(names()) + len(EYES) - len(missing)} of {len(names()) + len(EYES)} pictures{' (missing: ' + ', '.join(missing) + ')' if missing else ''}, {walk} pictures of the film, in {folder}")
    if not missing:
        sheets(folder, asked.beside)
    if not ended:
        print("THE GAME DID NOT END AS IT SHOULD.")
    return 0 if ended and not wrong and not missing and walk > 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
