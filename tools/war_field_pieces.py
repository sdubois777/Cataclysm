"""Every piece of War's battlefield in the game, each picture beside its drawing and the approved one, how light each piece is, and ten seconds of the fires.

    python tools/war_field_pieces.py <worktree root> <a new or empty folder> --drawn <folder of drawings> --approved <folder of the approved pictures>

It needs a build, the ground of `tools/generate_war_field.py` and what `tools/generate_war_pieces.py` makes. `CataclysmFieldPiecesFilm.cpp` is the game's half.
A drawing is `<scene>.png`, made in Blender from the same pieces and seen from the same camera, so a piece lies at the same place on both, except at the brow. Then

- `beside_<scene>.jpg`: the drawing, the game, and the approved picture where there is one;
- `FIELD PIECES TONE`: how light each piece is as a part of the bare ground round it, in the drawing and in the game: what has to agree is this share;
- `walk.mp4`: five seconds of the camp's fires, then five of the plain's.

Exit code 0: the game ended by itself, every picture is there, no model was missing and no material failed.
"""
from __future__ import annotations

import argparse
import math
import pathlib
import re

from effect_shots import outside_the_repository
from village_film import VILLAGE_MAP, broken, join_the_walk, play

DUNGEON = pathlib.Path(__file__).resolve().parents[1] / "game" / "Source" / "Cataclysm" / "Dungeon"
SAID = re.compile(r"FIELD PIECES(?: VIEW)?: .*")
WRONG = re.compile(r"[^\n]*LogCataclysm: Error: FIELD PIECES[^\n]*")
#: A scene whose drawing has another name, and the approved picture beside it, each with the part of it that shows the same (left, top, right, bottom of 2560 by 1440).
DRAWN = {"trench": "view_1", "trench_2": "view_2", "edge": "camp_brow"}
ONE, TWO, THREE = "final4/war_1_trench_and_great_sword.png", "final4/war_2_row_of_engines.png", "final/war_3_table_above_the_city.png"
APPROVED = {"trench": ONE, "trench_2": ONE, "large_sword": ONE, "large_row": TWO, "edge": THREE}
WIDE, HIGH = 2560, 1440


def scenes() -> dict[str, dict]:
    """What the film shows: each scene's stretch of ground, its camera and its pieces (name, away, right, yaw)."""
    text = (DUNGEON / "CataclysmFieldPiecesFilm.cpp").read_text(encoding="utf-8")
    found = {}
    for name, stage, body, camera, focus, rest in re.findall(r'\{TEXT\("(\w+)"\), EStage::(\w+), FVector2D\(([^)]*)\), ([\d.]+), FVector\(([^)]*)\), \{(.*?)\}\}', text, re.S):
        numbers = [float(v) for v in focus.split(",")]
        pieces = [(piece, float(away), float(right), float(yaw)) for piece, away, right, yaw in re.findall(r'\{TEXT\("(\w+)"\), (-?[\d.]+), (-?[\d.]+), (-?[\d.]+)', rest)]
        found[name] = {"stage": stage, "body": tuple(float(v) for v in body.split(",")), "camera": float(camera), "focus": numbers, "pieces": pieces}
    return found


def measures() -> dict[str, tuple[tuple[float, ...], tuple[float, ...]]]:
    """From where to where each piece reaches."""
    text = (DUNGEON / "CataclysmFieldPieceRows.inl").read_text(encoding="utf-8")
    return {name: (tuple(float(v) for v in low.split(",")), tuple(float(v) for v in high.split(","))) for name, low, high in re.findall(r'^\{TEXT\("(\w+)"\).*?FVector\(([^)]*)\), FVector\(([^)]*)\)', text, re.M)}


def on_the_screen(scene: dict, away: float, right: float, up: float) -> tuple[float, float]:
    """A place of a scene on a picture of 2560 by 1440, for the camera that looks down by 60 degrees and is 90 wide."""
    down = math.radians(60)
    fx, fy, fz = scene["focus"]
    x, y, z = away - fx + scene["camera"] * math.cos(down), right - fy, up - fz - scene["camera"] * math.sin(down)
    far = max(1.0, x * math.cos(down) - z * math.sin(down))
    return WIDE / 2 + WIDE / 2 * y / far, HIGH / 2 - WIDE / 2 * (x * math.sin(down) + z * math.cos(down)) / far


def outline(scene: dict, piece, reach) -> list[tuple[float, float]]:
    """The four corners of what stands on the ground, halfway up, a little within its box."""
    _, away, right, yaw = piece
    (x0, y0, _), (x1, y1, high) = reach
    c, s, up = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), max(high, 0.0) / 2
    middle, half = ((x0 + x1) / 2, (y0 + y1) / 2), (0.4 * (x1 - x0), 0.4 * (y1 - y0))
    corners = [(middle[0] + a * half[0], middle[1] + b * half[1]) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    return [on_the_screen(scene, away + c * x - s * y, right + s * x + c * y, up) for x, y in corners]


def tones(scene: dict, picture, reaches) -> dict[str, float]:
    """How light each piece is as a part of the ground that nothing stands on: the mean light of both, straightened out."""
    from PIL import Image, ImageDraw, ImageFilter

    small = picture.convert("L").resize((WIDE // 4, HIGH // 4))
    straight = [(v / 255) ** 2.2 for v in range(256)]
    masks, all_of_it = {}, Image.new("L", small.size)
    for number, piece in enumerate(scene["pieces"]):
        if piece[0] == "far_end":
            continue
        mask = Image.new("L", small.size)
        ImageDraw.Draw(mask).polygon([(x / 4, y / 4) for x, y in outline(scene, piece, reaches[piece[0]])], fill=255)
        masks[f"{piece[0]}#{number}"] = mask
        all_of_it.paste(255, mask=mask)
    # THE GROUND BESIDE THEM: 15 to 45 points of the small picture away from what stands there.
    near, wide = all_of_it.filter(ImageFilter.MaxFilter(31)), all_of_it.filter(ImageFilter.MaxFilter(91))
    values = list(small.tobytes())

    def mean(mask, without=None):
        seen = [straight[v] for v, a, b in zip(values, mask.tobytes(), without.tobytes() if without else bytes(len(values)), strict=True) if a and not b]
        return sum(seen) / len(seen) if seen else 0.0

    ground = mean(wide, near)
    return {name: mean(mask) / ground for name, mask in masks.items()} if ground else {}


def beside(folder: pathlib.Path, drawn: pathlib.Path, approved: pathlib.Path) -> None:
    from PIL import Image, ImageDraw

    reaches = measures()
    for name, scene in scenes().items():
        ours = Image.open(folder / f"{name}.png").convert("RGB")
        row = [("IN THE GAME", ours)]
        drawing = drawn / f"{DRAWN.get(name, name)}.png"
        game = tones(scene, ours, reaches)
        theirs = {}
        if drawing.is_file():
            picture = Image.open(drawing).convert("RGB").resize((WIDE, HIGH))
            row.insert(0, ("DRAWN", picture))
            # AT THE BROW the drawing's edge leans, so nothing lies at the same place.
            theirs = tones(scene, picture, reaches) if scene["stage"] != "Brow" else {}
        if name in APPROVED and (approved / APPROVED[name]).is_file():
            row.append(("APPROVED", Image.open(approved / APPROVED[name]).convert("RGB").resize((WIDE, HIGH))))
        made = Image.new("RGB", (len(row) * 1284 - 4, 720), (90, 90, 90))
        for at, (title, one) in enumerate(row):
            made.paste(one.resize((1280, 720), Image.Resampling.LANCZOS), (at * 1284, 0))
            ImageDraw.Draw(made).text((at * 1284 + 12, 8), f"{name}: {title}", fill=(240, 240, 240), font_size=24, stroke_width=2, stroke_fill=(0, 0, 0))
        made.save(folder / f"beside_{name}.jpg", quality=90)
        said = []
        for key, share in game.items():
            piece, number = key.split("#")
            # A BRIDGE lies over the trench's last cell in the drawing.
            same = key in theirs and not (scene["stage"] == "Trench" and scene["pieces"][int(number)][2] > 440)
            said.append(f"{piece} {share:.2f}" + (f" ({theirs[key]:.2f})" if same else ""))
        print(f"FIELD PIECES TONE: {name}: in the game (drawn), as a part of the ground beside them: {', '.join(said)}")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("root", type=pathlib.Path)
    parser.add_argument("folder", type=pathlib.Path)
    parser.add_argument("--drawn", type=pathlib.Path, required=True, help="the folder with the drawings")
    parser.add_argument("--approved", type=pathlib.Path, required=True, help="the folder that holds final/ and final4/")
    asked = parser.parse_args(argv)
    root, folder = asked.root.resolve(), asked.folder.resolve()
    if not outside_the_repository(folder):
        parser.error("the folder must lie outside the repository")
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "walk").mkdir(exist_ok=True)
    log = play(root, folder, VILLAGE_MAP, f"Cataclysm.FieldPieces {folder.as_posix()}", high=HIGH)
    lines = list(dict.fromkeys(match.group(0).strip() for match in SAID.finditer(log)))
    wrong = list(dict.fromkeys(broken(log) + [match.group(0).strip()[:400] for match in WRONG.finditer(log)]))
    print("\n".join(lines + wrong) or "THE GAME SAID NOTHING.")
    ended = any(line.startswith("FIELD PIECES: ended with") and ", as it should" in line for line in lines)
    names = list(scenes())
    missing = [name for name in names if not (folder / f"{name}.png").is_file()]
    walk = join_the_walk(folder)
    print(f"{len(names) - len(missing)} of {len(names)} pictures{' (missing: ' + ', '.join(missing) + ')' if missing else ''}, {walk} pictures of the film, in {folder}")
    if not missing:
        beside(folder, asked.drawn, asked.approved)
    if not ended:
        print("THE GAME DID NOT END AS IT SHOULD.")
    return 0 if ended and not wrong and not missing and walk > 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
