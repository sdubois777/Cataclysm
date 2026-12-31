"""Lays EPIC'S HAIR, BEARDS AND BROWS on the heads of the sliders' faces, as cards with morph targets. Run in Blender:

    python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry -b --python tools/models/player_hair.py -- C:/pc1_shots/bodies
    ... -- C:/pc1_shots/bodies S_Updo,LongFull,Brows      (only these again: hairs and beards by name, "Brows" for every face's)

The folder is the one `tools/metahuman_bodies.py` wrote (`hair/<groom>/`: each groom's card meshes as Epic made them, `hair/heads/`:
the heads Epic made them on, `shapes/`: the sliders' ends) and must lie OUTSIDE every git repository: nothing of MetaHuman goes into
this public one. It writes `game/Hair/`, `game/Beards/`, `game/Brows/` and `game/hair.json` there, which
`tools/generate_player_looks.py` brings into the engine.

A HAIR IS CARRIED, NOT FITTED: Epic made each hair on a head of the same points as every face's finest head, so each point of a card
moves the way the eight points of that head nearest to it move from Epic's head to ours (`player_body_sums.carried`). The heads on the
game's skeleton are those of `player_slider_bodies.one_sex`, asked for here and not written again.

ONE MESH OF A HAIR FOR A SEX, WITH A MORPH TARGET FOR EACH FACE. The three faces of a sex have three skulls (`hair.json` says how far
apart), so a hair is laid on each: the mesh is the hair on the sex's first face, and `Face_<Face>` moves it onto each other one. The
four morph targets of the sliders are the first face's; a skull does not move with them (`slider_bodies.json`, "the crown"), so
they only move what hangs at the neck, and a beard with the jaw and the cheeks.

A BEARD is one or two of Epic's grooms in one mesh (a beard and a moustache), each with a material place of its own, because each
has its own two card pictures. BROWS belong to a face: each face has the brows Epic's preset of it wears, on that face alone.

NOT CHECKED HERE: how it looks. `tools/player_body_film.py --people` films that in the game.
"""

from __future__ import annotations

import json
import pathlib
import sys
import time

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import player_bodies as pb  # noqa: E402
import player_body_sums as sums  # noqa: E402
import player_slider_bodies as sliders  # noqa: E402

try:
    import bpy
    from mathutils import kdtree
except ImportError:         # outside Blender only the tables below are of use
    bpy = kdtree = None

MIDDLE, ENDS, FACES, SEXES = sliders.MIDDLE, sliders.ENDS, sliders.FACES, sliders.SEXES
#: THE HAIRSTYLES, by the names a character's look holds (`CataclysmCharacterLook.cpp`: Epic's own without `Hair_`), that have card
#: meshes in the folder. A hairstyle that is paint on the scalp only (a buzz cut) has no mesh and is not here.
HAIRS = ("S_BrushCut", "S_HairLoss", "S_RecedeMessy", "S_Clean", "S_Casual", "S_Messy", "S_SweptUp", "S_SlickBack", "S_PulledBack", "S_SideSweptFringe", "S_Pixie",
         "S_AfroFade", "S_CurlyFade", "S_Coil", "S_Cornrows", "S_LowPonytail", "S_BobLayered", "S_Updo", "S_UpdoBraids", "S_UpdoBuns", "M_FauxMohawk", "M_Mohawk",
         "M_SideSweptFringe", "M_Layered", "M_BobStraight", "M_BobBangs", "M_BobSlick", "M_BobMessy", "M_BobCurly", "M_TwistedBraids", "L_Straight", "L_StraightBangs",
         "L_MessyClumps", "L_AfroCurly")
#: The hairstyles Epic made no cards of: paint in the skin of the head and nothing else. A look's list does not hold them.
PAINTED = ("S_BuzzCut", "S_CoilBuzzCut", "S_360Waves", "S_BaldingStubble")
#: THE BEARDS, by the names a look holds, and the grooms of Epic's each is made of. Men's only.
BEARDS = {"ShortFull": ("Beard_S_Full", "Mustache_S_Full"), "LongFull": ("Beard_L_Full", "Mustache_L_Full"), "Goatee": ("Goatee_M_Pointed",),
          "MustacheAndGoatee": ("Goatee_L_Wavy", "Mustache_L_Wavy"), "MuttonChops": ("Beard_M_MuttonChops",), "LongMustache": ("Mustache_L_Handlebar",)}
#: The beard that is paint in the skin alone, and Epic's two grooms whose pictures are that paint.
PAINTED_BEARDS = {"Stubble": ("Beard_M_Stubble", "Mustache_M_Stubble")}
#: THE LEVELS OF A MESH OF CARDS: a near one and a far one of Epic's five, because a hairstyle may take 8 MB on disk at most (the
#: order of 2026-12-30) and Epic's finest level alone is 20,000 to 50,000 triangles with six morph targets on each point. The near
#: level is the finest whose points, with the far level's, stay under POINTS; the far one is Epic's coarsest; where no two
#: go together it is one level, the finest within POINTS. A hair named in
#: COARSER takes a near level that many steps coarser than that: its file was over the limit in the engine all the same.
LEVELS, POINTS = (0, 1, 2, 3, 4), 20000
#: How far the middle one of a hair's points may lie from the head it was made on, by how its name begins, the longest name that
#: fits: hair that stands up or hangs lies farther off than hair that is short (measured 2026-12-31: the short ones 0.2 to 1.35 cm,
#: the bobs and long ones 1.1 to 1.9, the mohawk 2.4, the long afro 3.8). For every other it is ON_ITS_HEAD_CM. The measure is
#: there to catch a hair laid on a head it was not made on, which hung 13 cm too low once; each groom names its own head now.
STANDS_OFF = {"M_": 2.2, "L_": 2.6, "M_Mohawk": 3.0, "L_AfroCurly": 4.5}
#: Measured in the engine on 2026-12-31: the two meshes of each of these were 8.3 to 15.1 MB on the disk, over the 8 MB a hairstyle may
#: have. `S_Cornrows` (8.8 MB) is made of Epic's coarsest level already and cannot be laid coarser.
COARSER: dict = {"M_TwistedBraids": 1, "S_SideSweptFringe": 1, "S_SweptUp": 1, "S_Casual": 1, "S_Coil": 1}
#: The brows of each face. Of the six that stood first, the ones Epic's preset of that face wears. THE 23 THAT CAME AFTER WEAR ONE OF
#: THOSE FOUR KINDS, which are laid as cards and copied into the project: the preset's own where it is one of them (ManG, ManK, ManM,
#: ManO, WomanD, WomanF, WomanL), else the nearest. Epic's other kinds (Messy, Slit, Unruly, Wide, FlatThin) are a backlog item
#: (the owner, 2026-12-31: "for all nitpicky stuff let's just add a backlog item and move on").
BROWS = {"ManA": "Eyebrows_M_Dense", "ManB": "Eyebrows_M_FlatThick", "ManC": "Eyebrows_M_FlatThick", "WomanA": "Eyebrows_L_Shaded",
         "WomanB": "Eyebrows_M_SlightArch", "WomanC": "Eyebrows_L_Shaded",
         "ManD": "Eyebrows_M_Dense", "ManE": "Eyebrows_M_FlatThick", "ManF": "Eyebrows_M_Dense", "ManG": "Eyebrows_M_FlatThick",
         "ManH": "Eyebrows_M_Dense", "ManI": "Eyebrows_M_FlatThick", "ManJ": "Eyebrows_M_Dense", "ManK": "Eyebrows_M_FlatThick",
         "ManL": "Eyebrows_M_Dense", "ManM": "Eyebrows_M_FlatThick", "ManN": "Eyebrows_M_Dense", "ManO": "Eyebrows_M_Dense",
         "ManP": "Eyebrows_M_FlatThick", "WomanD": "Eyebrows_L_Shaded", "WomanE": "Eyebrows_M_SlightArch", "WomanF": "Eyebrows_M_SlightArch",
         "WomanG": "Eyebrows_L_Shaded", "WomanH": "Eyebrows_M_SlightArch", "WomanI": "Eyebrows_L_Shaded", "WomanJ": "Eyebrows_L_Shaded",
         "WomanK": "Eyebrows_M_SlightArch", "WomanL": "Eyebrows_M_SlightArch", "WomanM": "Eyebrows_L_Shaded"}
#: THE FACES THAT HAVE A SKULL OF THEIR OWN (`player_slider_ends.OWN_SKULL`): hair has a morph target for each of them but the sex's
#: first. Every face that came later wears the first face's skull under its hair, so the hair as it is made fits it. A BEARD lies on
#: the jaw, which is every face's own, and has a morph target for every man.
OWN_SKULL = sliders.ends.OWN_SKULL
#: The material places of a mesh of cards, one for each groom in it.
PLACES = ("PlayerCards0", "PlayerCards1")
#: How far the middle one of a groom's points may lie from the head Epic made it on. Brows and beards lie in the skin.
ON_ITS_HEAD_CM = pb.HAIR_OFF_ITS_HEAD_CM
#: A file of a mesh may be this large (the order of 2026-12-30: a hairstyle at most 8 MB in the game).
LIMITS = {"a face's skull from the first face's, cm": 1.2}


def face_morph(face: str) -> str:
    """The morph target that moves a sex's hair from its first face onto another."""
    return f"Face_{face}"


def may_lie_off(name: str) -> float:
    """How far the middle one of the points of the mesh `name` may lie from the head its hair was made on (STANDS_OFF)."""
    fits = [begins for begins in STANDS_OFF if name.startswith(begins)]
    return STANDS_OFF[max(fits, key=len)] if fits else ON_ITS_HEAD_CM


def levels_of(points: dict, coarser: int = 0) -> list:
    """Which of Epic's levels a mesh is made of, the near one first: {level: its points} gives [near, far], or [the only one]."""
    order = sorted(points)
    if not order:
        return []
    far = order[-1]
    fits = [level for level in order[:-1] if points[level] + points[far] <= POINTS]
    if not fits:        # nothing goes with the far one: the finest that is within the points by itself, else the far one
        alone = [level for level in order if points[level] <= POINTS]
        return [order[min(order.index(alone[0]) + coarser, len(order) - 1)]] if alone else [far]
    near = order[min(order.index(fits[0]) + coarser, len(order) - 1)]
    return [near, far] if near != far else [far]


def plan(folder: pathlib.Path) -> dict:
    """What is made of which files: {"hair": {hair: [groom]}, "beards": {beard: [grooms]}, "brows": {face: [groom]}, "missing": [...]}."""
    made = {"hair": {hair: [f"Hair_{hair}"] for hair in HAIRS}, "beards": {beard: list(grooms) for beard, grooms in BEARDS.items()},
            "brows": {face: [groom] for face, groom in BROWS.items()}}
    grooms = sorted({groom for kind in made.values() for here in kind.values() for groom in here})
    made["missing"] = [groom for groom in grooms if not any((folder / "hair" / groom).glob("*_LOD*.fbx"))]
    return made


# ------------------------------------------------------------------------------------------------ inside Blender


def made_on(folder, file: str, fine: np.ndarray) -> tuple:
    """A head Epic made hair on: (its points in the file's order, a tree of them, how far its points lie from `fine`, a head of ours as
    Epic's file has it, once the two are laid on each other). It must be that head's mesh, point by point."""
    source = pb.read(folder / "hair" / "heads" / file)[2][0]
    if len(source["points"]) != len(fine):
        raise RuntimeError(f"{file}, a head hair was made on, is not our head's mesh, point by point: {len(source['points'])} and {len(fine)} points")
    way = fine - source["points"]
    tree = kdtree.KDTree(len(source["points"]))
    for number, point in enumerate(source["points"].tolist()):
        tree.insert(point, number)
    tree.balance()
    return source["points"], tree, float(np.median(np.linalg.norm(way - way.mean(axis=0), axis=1)))


def nearest(points: np.ndarray, tree) -> tuple:
    near, how_far = np.zeros((len(points), 8), np.int64), np.zeros((len(points), 8))
    for number, point in enumerate(points.tolist()):
        for place, (_, index, distance) in enumerate(tree.find_n(point, 8)):
            near[number, place], how_far[number, place] = index, distance
    return near, how_far


def cards_of(folder, grooms: list, level: int) -> dict | None:
    """The cards of one level of one or several grooms as one mesh, each groom in a material place of its own; None when a groom has
    no such level. The cards of one groom's level come in groups, one file each (an updo's knot and the rest)."""
    parts = []
    for place, groom in enumerate(grooms):
        files = sorted((folder / "hair" / groom).glob(f"*_LOD{level}.fbx"))
        if not files:
            return None
        one = sums.joined([next(iter(pb.read(file)[2].values())) for file in files])
        one["slot"] = np.full(len(one["corners"]), place, np.int64)
        parts.append(one)
    return parts[0] if len(parts) == 1 else sums.joined(parts)


def laid(folder, out, name: str, grooms: list, numbers: dict, skulls: dict, first: str, others: tuple, holder, heads: dict) -> dict:
    """One mesh of cards on the face `first`, with the sliders' four morph targets and one for each face of `others`: its files
    `<out>/<name>_L<n>.fbx` and what was done."""
    files = {pb.head_of(numbers, groom) for groom in grooms}
    if len(files) != 1:
        raise RuntimeError(f"{name}: its grooms {grooms} were made on different heads {sorted(files)}")
    file = files.pop()
    if file not in heads:
        heads[file] = made_on(folder, file, skulls[first]["was"])
    source, tree, apart = heads[file]
    order, wears = skulls["order"], [bpy.data.materials.get(place) or bpy.data.materials.new(place) for place in PLACES[:len(grooms)]]
    here = {"grooms": grooms, "made on": file, "our head's points from that head's, cm": round(apart, 2), "files": [], "triangles": [], "points": [],
            "morph targets": [*ENDS, *(face_morph(face) for face in others)]}
    out.mkdir(parents=True, exist_ok=True)
    for stale in out.glob(f"{name}_L*.fbx"):       # a run before may have made more levels, and the engine would bring those in too
        stale.unlink()
    there = {level: cards for level in LEVELS if (cards := cards_of(folder, grooms, level)) is not None}
    chosen = levels_of({level: len(cards["points"]) for level, cards in there.items()}, COARSER.get(name.rsplit("_", 1)[0] if name.endswith(("_Man", "_Woman")) else name, 0))
    here["Epic's levels"] = chosen
    for level in chosen:
        cards = there[level]
        number = len(here["files"])
        near, how_far = nearest(cards["points"], tree)
        if not number:
            off = float(np.median(how_far[:, 0]))
            if off > may_lie_off(name):
                raise RuntimeError(f"{name} does not lie on {file}, the head it is said to be made on: the middle one of its points is {off:.2f} cm from it")
            here["cm from the head it was made on"] = round(off, 2)
        on = {which: sums.carried(cards["points"], near, how_far, source, skulls[first][which]) for which in (MIDDLE, *ENDS)}
        on.update({face_morph(face): sums.carried(cards["points"], near, how_far, source, skulls[face][MIDDLE]) for face in others})
        mesh = {**cards, "points": on[MIDDLE], "bones": np.full((len(cards["points"]), 1), order.index("head")), "shares": np.ones((len(cards["points"]), 1))}
        thing = pb.thing_of(f"{name}_L{number}", mesh, order, holder, wears)
        sliders.with_morphs(thing, {which: points for which, points in on.items() if which != MIDDLE})
        pb.write(out / f"{name}_L{number}.fbx", [thing], holder)
        bpy.data.objects.remove(thing)
        if not number:
            here["morph targets reach, cm"] = {which: round(float(np.linalg.norm(points - on[MIDDLE], axis=1).max()), 2) for which, points in on.items() if which != MIDDLE}
        here["files"].append(f"{name}_L{number}.fbx")
        here["triangles"].append(len(cards["corners"]))
        here["points"].append(len(cards["points"]))
        here["megabytes"] = round(max(here.get("megabytes", 0.0), (out / f"{name}_L{number}.fbx").stat().st_size / 1e6), 2)
    if not here["files"]:
        raise RuntimeError(f"{name}: none of {grooms} has cards of a level in {LEVELS}")
    return here


def skulls_apart(skulls: dict, sex: str) -> dict:
    """How far each other face's skull lies from the first face's, in cm, over the points higher than the brows: [the middle one,
    the farthest]. Hair is laid on each face for it (`Face_<Face>`)."""
    first = skulls[FACES[sex][0]][MIDDLE]
    high = first[:, 2] > first[:, 2].max() - 9.0
    return {face: [round(float(np.median(np.linalg.norm(skulls[face][MIDDLE][high] - first[high], axis=1))), 2),
                   round(float(np.linalg.norm(skulls[face][MIDDLE][high] - first[high], axis=1).max()), 2)] for face in FACES[sex][1:]}


def main(arguments: list) -> int:
    import blender_kit as kit
    import tempfile

    folder = pathlib.Path(arguments[0]).resolve()
    if any((place / ".git").exists() for place in (folder, *folder.parents)):
        pb.say(f"REFUSED: {folder} lies inside a git repository, and MetaHuman files never go into one.")
        return 2
    wanted = plan(folder)
    if wanted["missing"]:
        pb.say(f"REFUSED: these grooms have no card meshes in {folder / 'hair'}: {wanted['missing']}")
        return 2
    numbers, out, began = json.loads((folder / "bodies.json").read_text(encoding="utf-8")), folder / "game", time.monotonic()
    # THE HEAD EACH GROOM WAS MADE ON: of the six's own hair in `bodies.json`, of every other in what `--looks grooms` wrote.
    every = folder / "looks" / "grooms.json"
    if every.is_file():
        numbers["hair"] = {**json.loads(every.read_text(encoding="utf-8")), **numbers.get("hair", {})}
    only = set(arguments[1].split(",")) if len(arguments) > 1 else None
    before = json.loads((out / "hair.json").read_text(encoding="utf-8")) if only and (out / "hair.json").is_file() else {}
    kit.fresh_scene()
    record = {"limits": LIMITS, "hair": before.get("hair", {}), "beards": before.get("beards", {}), "brows": before.get("brows", {}),
              "skulls from the first face's, cm [middle, farthest]": {}}
    for sex in SEXES:
        skulls, heads = {}, {}
        # THE HEADS ON THE SKELETON ARE ASKED OF THE SCRIPT THAT MAKES THEM; what it writes meanwhile goes to a folder that is thrown away.
        with tempfile.TemporaryDirectory() as scratch:
            sliders.one_sex(folder, pathlib.Path(scratch), sex, FACES[sex], numbers, skulls)
        holder = pb.skeleton(skulls["common"], skulls["hangs"], "Armature")
        first, others = FACES[sex][0], FACES[sex][1:]
        with_own_skull = tuple(face for face in others if face in OWN_SKULL)
        record["skulls from the first face's, cm [middle, farthest]"][sex] = skulls_apart(skulls, sex)
        for hair, grooms in wanted["hair"].items():
            if only is not None and hair not in only:
                continue
            try:
                record["hair"].setdefault(hair, {})[sex] = laid(folder, out / "Hair" / hair, f"{hair}_{sex}", grooms, numbers, skulls, first, with_own_skull, holder, heads)
            except RuntimeError as problem:     # ONE HAIR THAT CANNOT BE LAID does not take the others with it; the record names it
                record["hair"].pop(hair, None)
                record.setdefault("not laid", {})[f"{hair} on {sex}"] = str(problem)
                pb.say(f"NOT LAID: {hair} on {sex}: {problem}")
                continue
            pb.say(f"{hair} on {sex}: {record['hair'][hair][sex]['triangles']} triangles, {record['hair'][hair][sex]['megabytes']} MB at most")
        if sex == "Man":
            for beard, grooms in wanted["beards"].items():
                if only is not None and beard not in only:
                    continue
                record["beards"][beard] = laid(folder, out / "Beards" / beard, beard, grooms, numbers, skulls, first, others, holder, heads)
        for face in FACES[sex]:
            if only is not None and "Brows" not in only:
                continue
            record["brows"][face] = laid(folder, out / "Brows", f"Brows_{face}", wanted["brows"][face], numbers, skulls, face, (), holder, heads)
        bpy.data.objects.remove(holder)
        (out / "hair.json").write_text(json.dumps(record, indent=1), encoding="utf-8")
    record["seconds"] = round(time.monotonic() - began, 1)
    record["outside the limits"] = [f"{face}'s skull lies {apart[0]} cm from the first face's" for found in record["skulls from the first face's, cm [middle, farthest]"].values()
                                    for face, apart in found.items() if apart[0] > LIMITS["a face's skull from the first face's, cm"]]
    (out / "hair.json").write_text(json.dumps(record, indent=1), encoding="utf-8")
    pb.say("OUTSIDE THE LIMITS:", record["outside the limits"] or "nothing")
    pb.say("NOT LAID:", record.get("not laid") or "nothing")
    pb.say("PLAYER HAIR: DONE")
    return 0


if __name__ == "__main__" and bpy is not None:
    main(sys.argv[sys.argv.index("--") + 1:])
