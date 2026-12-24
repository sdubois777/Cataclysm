"""Every cell or position the dungeon game mode keeps for later is held from obstacles, or named harmless with a reason.

Issues #1820 and #41. A runtime floor obstacle (`ACataclysmFloorObstacle`) closes cells of the floor plan during play,
and the placement rule refuses every cell `ACataclysmDungeonGameMode::CellsTheFloorHolds` returns. Some of the game mode
keeps cells chosen earlier and uses them later without asking the plan again -- `SpawnPlacedCreature` puts a creature
on whatever cell it is handed -- so a kept cell an obstacle could close would put a creature, the player or a zone into
it. The automation test `FloorObstacleRefusesEveryCellTheFloorStillHoldsAUseFor` places sources that exist today; it
cannot notice a list added tomorrow. This does.

WHAT COUNTS AS KEEPING A CELL, read from the header: a member whose type is a cell (`FIntPoint`), a TArray, TSet or
TMap of them, a container of a struct carrying one, or a TArray or TSet of positions (`FVector`) or of a struct
carrying a position field named `Location`, `Where`, `At`, `Point` or `Middle`. Positions are counted as well as cells
because Luxury Hoarders, Raw Sewage and the Infection Bloom keep positions, and a pin limited to cells could not see
them -- wider than the ruling asked, and said so.
"""
import re
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
DUNGEON = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
HEADER = DUNGEON / "CataclysmDungeonGameMode.h"
SOURCE = DUNGEON / "CataclysmDungeonGameMode.cpp"
HOLDS = "TSet<FIntPoint> ACataclysmDungeonGameMode::CellsTheFloorHolds() const"

# EVERY KEPT CELL OR POSITION THAT IS NOT HELD, AND WHY THAT IS SAFE. A name here must be a member the search finds, and
# must not also be read by CellsTheFloorHolds.
HARMLESS = {
    "HollowMarks": "the drawn marks on the cracks of a Hollow's seals, by cell; the creatures that climb out there are in "
                   "HollowRising, whose cells are held",
    "LuxuryHoards": "read only by the floor panel's count; nothing is placed or routed from it",
    "PlagueHarbingerTrails": "LastPatchAt is where a Harbinger last laid a patch; it lays new ones only where it "
                             "walks, and it cannot walk into an obstacle",
    "PandorasBoxWaves": "At is a box's own position, already held through the floor object standing there; its waves "
                        "arrive through BringCreaturesNear, which reads the plan",
    "GatedShortcuts": "a shortcut's corridor is held from pillars and pits by CellsHeldOrWarned, which every obstacle "
                      "placement asks; it is not in CellsTheFloorHolds because a gate asks that when it closes, and "
                      "would then refuse its own cells",
    "FloorSections": "ruled 2026-10-08: a closed section barrier's cells are Solid in the plan, which the placement "
                     "rule refuses before it asks what is held, and an opened barrier's cells are ordinary floor, so "
                     "they are not added to the cells the floor holds; nothing is placed from this list",
    "SiegeLineStrips": "which strip between two trenches of a War field each cell lies in, read only to tell which side of an "
                       "open way is the far one when the creatures are placed; the open ways and the barricades are "
                       "SiegeLineGaps and SiegeLineCells, which are held",
    "AngelicStatues": "ruled 2026-10-08: a standing statue's cell is Solid in the plan, which the placement rule refuses "
                      "before it asks what is held; a woken statue's cell is ordinary floor, and the warden raised "
                      "on it is held as any living creature's cell is",
    "WaveAsPopulated": "issue #3213: the arriving wave as decided, kept so a load can queue the part not yet tried; its "
                       "untried placements are the same entries as WaveStillToArrive, which is held, and its tried "
                       "ones are never placed again in this world; a load queues from it into WaveStillToArrive",
    "HallowedGroundfallChosen": "falling projectiles part 3b: where the next three craters fall, kept for at most "
                                "0.75 s so a comet is seen falling onto each; a crater is a burning ground zone that "
                                "has never been placed by the plan (it was drawn at a random angle and distance before "
                                "this list existed), so a crater on an obstacle's cell is what an unchosen crater could "
                                "already be; nothing is routed from it",
    "CellsTakenBeforeTheWays": "the cells this floor's solid things took when it was built, kept so that a loaded floor "
                               "finds the same way for the procession and the wagon; both ways go ROUND them, so none "
                               "of them has to stay open",
}

POSITION_FIELD = re.compile(r"\bFVector\s+\w*(Location|Where|At|Point|Middle)\b")
DECLARATION = re.compile(r"^\s*(?:mutable\s+)?((?:TArray|TSet|TMap)<[^;()]*>|F\w+)\s+(\w+)\s*(?:=[^;]*)?;", re.M)


def struct_blocks(text):
    """(name, start, end, body) of every struct definition, nested or not, by brace matching."""
    for found in re.finditer(r"\bstruct\s+(?:CATACLYSM_API\s+)?(F\w+)[^;{(]*\{", text):
        depth, index = 1, found.end()
        while depth:
            depth += {"{": 1, "}": -1}.get(text[index], 0)
            index += 1
        yield found.group(1), found.start(), index, text[found.end():index]


def without_comments(text):
    """The text with every `//` and `/* */` comment removed, found by reading it in order rather than by pattern.

    Issue #2995: the struct bodies used to be read with their comments, so a comment inside `FCataclysmFloorBrief` that
    named `FCataclysmFloorPopulation::Wanted` made the brief count as carrying cells. A pattern cannot strip comments
    safely: `//` inside a string literal is not a comment, and `/*` inside a `//` comment opens nothing. So this reads
    the text one character at a time, skipping string and character literals whole. A line comment ends before its
    newline; a block comment becomes one space, so the tokens either side of it stay apart. A code line that begins
    with `*`, a dereference, is code.
    """
    out, index, length = [], 0, len(text)
    while index < length:
        char = text[index]
        pair = text[index:index + 2]
        if pair == "//":
            end = text.find("\n", index)
            index = length if end == -1 else end
        elif pair == "/*":
            end = text.find("*/", index + 2)
            index = length if end == -1 else end + 2
            out.append(" ")
        elif char in "\"'":
            end = index + 1
            while end < length and text[end] != char:
                end += 2 if text[end] == "\\" else 1
            out.append(text[index:end + 1])
            index = end + 1
        else:
            out.append(char)
            index += 1
    return "".join(out)


def carriers_in(texts):
    """The struct names, across the given header texts, that carry a cell or a position, to any depth."""
    carriers = set()
    bodies = {}
    for text in texts:
        for name, _, _, body in struct_blocks(without_comments(text)):
            bodies[name] = body
            if re.search(r"\bFIntPoint\b", body) or POSITION_FIELD.search(body):
                carriers.add(name)
    # AND A STRUCT THAT CARRIES A CARRIER, to any depth: `FGatedShortcut` holds an `FCataclysmFloorShortcut`, which
    # holds the cells. Without this the game mode's list of shortcuts was invisible to the check.
    grew = True
    while grew:
        grew = False
        for name, body in bodies.items():
            if name not in carriers and any(re.search(rf"\b{carrier}\b", body) for carrier in carriers):
                carriers.add(name)
                grew = True
    return carriers


def kept_members():
    """The game mode's members that keep a cell or a position, by name."""
    carriers = carriers_in(header.read_text(encoding="utf-8") for header in DUNGEON.glob("*.h"))
    text = without_comments(HEADER.read_text(encoding="utf-8"))
    outside, cursor = [], 0
    for _, start, end, _ in struct_blocks(text):
        if start >= cursor:
            outside.append(text[cursor:start])
            cursor = end
    outside.append(text[cursor:])
    members = {}
    for found in DECLARATION.finditer("".join(outside)):
        kind, name = found.group(1), found.group(2)
        if (re.search(r"\bFIntPoint\b", kind) or re.match(r"(TArray|TSet)<FVector>", kind)
                or any(re.search(rf"\b{carrier}\b", kind) for carrier in carriers)):
            members[name] = kind
    return members


def holds_body():
    text = SOURCE.read_text(encoding="utf-8")
    start = text.index(HOLDS)
    return without_comments(text[start:text.index("\n}\n", start)])


def test_every_kept_cell_is_held_from_obstacles_or_named_harmless():
    members = kept_members()
    # A POSITIVE CONTROL FIRST: lists known to keep cells and positions are found, so "nothing missing" below means
    # something rather than a search that found nothing at all.
    for known in ("WaveStillToArrive", "RealityRiftCells", "VoidlingLightCells", "InfestedVeins", "LuxuryHoards",
                  "GatedShortcuts"):
        assert known in members, f"the search no longer finds {known}; it is blind and the check below proves nothing"
    body = holds_body()
    read = {name for name in members if re.search(rf"\b{name}\b", body)}
    missing = sorted(set(members) - read - set(HARMLESS))
    assert not missing, (
        f"{HEADER.name} keeps {missing} for later, and CellsTheFloorHolds does not read them. An obstacle raised "
        f"during play could close one of their cells. Hold them in CellsTheFloorHolds, or add each to HARMLESS in "
        f"this file with the reason it is safe.")
    stale = sorted(set(HARMLESS) - set(members))
    assert not stale, f"HARMLESS names {stale}, which the header no longer keeps; remove them."
    both = sorted(set(HARMLESS) & read)
    assert not both, f"{both} are both held and named harmless; say which."


# ISSUE #2995: WHAT DECIDES A CARRIER IS CODE, NEVER A COMMENT. Each case below is a pair of made-up headers: the
# control has the type in a member and must count, the case under test has the same name only in a comment.
CELL_CARRIER = "struct FCataclysmPackSites\n{\n\tTArray<FIntPoint> Sites;\n};\n"


def test_a_real_member_of_a_carrier_type_still_makes_a_carrier():
    brief = "struct FCataclysmBrief\n{\n\tFCataclysmPackSites Wanted;\n};\n"
    assert carriers_in([CELL_CARRIER, brief]) == {"FCataclysmPackSites", "FCataclysmBrief"}


def test_a_line_comment_naming_a_carrier_type_does_not_make_a_carrier():
    brief = "struct FCataclysmBrief\n{\n\t// The count FCataclysmPackSites::Sites is given.\n\tint32 Wanted = 0;\n};\n"
    assert carriers_in([CELL_CARRIER, brief]) == {"FCataclysmPackSites"}


def test_a_block_comment_naming_a_carrier_type_does_not_make_a_carrier():
    brief = ("struct FCataclysmBrief\n{\n\t/** As FCataclysmPackSites, a FIntPoint\n\t * for each pack.\n\t */\n"
             "\tint32 Wanted = 0;\n};\n")
    assert carriers_in([CELL_CARRIER, brief]) == {"FCataclysmPackSites"}


def test_a_line_that_begins_with_a_star_is_code_and_not_a_comment():
    # A dereference opening a line, as the issue warns: stripping by line prefix would drop it.
    text = "void F()\n{\n\t*Out = FIntPoint(1, 2); // a cell\n}\n"
    assert without_comments(text) == "void F()\n{\n\t*Out = FIntPoint(1, 2); \n}\n"


def test_a_slash_pair_inside_a_string_is_not_a_comment():
    text = 'const TCHAR* Url = TEXT("http://a/*b*/"); FIntPoint Cell;\n'
    assert without_comments(text) == text


def test_a_block_opener_inside_a_line_comment_opens_nothing():
    text = "// see a/*\nFIntPoint Cell;\n// */\n"
    assert without_comments(text) == "\nFIntPoint Cell;\n\n"
