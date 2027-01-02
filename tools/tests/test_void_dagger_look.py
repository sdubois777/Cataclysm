"""The looks of the Void's dagger agree with what was approved and ordered: how far a body swells, where, and that each skill enchantment is filmed beside its skill without it.

The materials and the C++ are read here and not run: what they do in the game is `CataclysmVoidDaggerLookTests.cpp`, and how it looks is judged in the film.
"""
from __future__ import annotations

import ast
import csv
import math
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import void_form_shapes as shapes  # noqa: E402

ABILITY = ROOT / "game/Source/Cataclysm/AbilitySystem"
ROWS = (ABILITY / "CataclysmSkillVisualsVoid.cpp").read_text(encoding="utf-8")
MOVES = (ABILITY / "CataclysmSkillMovementsVoid.cpp").read_text(encoding="utf-8")
LOOK = (ABILITY / "CataclysmVoidDaggerLook.h").read_text(encoding="utf-8")
FILM = (ABILITY / "CataclysmVoidDaggerFilm.cpp").read_text(encoding="utf-8")
MADE = (ROOT / "tools/generate_void_dagger.py").read_text(encoding="utf-8")


def said(name: str) -> str:
    """A text of the generator, which only an editor can import."""
    return next(ast.literal_eval(node.value) for node in ast.parse(MADE).body if isinstance(node, ast.Assign) and getattr(node.targets[0], "id", "") == name)


SWELLING = said("SWELLING")
FORMS = (ROOT / "tools/generate_void_forms.py").read_text(encoding="utf-8")
CHANGES = ("HOLE_MOVES", "HOLE_LOOKS", "SHARDS_MOVES", "SHARDS_LOOKS", "EYE_MOVES")


def smooth(low: float, high: float, value: float) -> float:
    t = min(max((value - low) / (high - low), 0.0), 1.0)
    return t * t * (3.0 - 2.0 * t)


def there(height: float, off: float, hand: float = 1.0) -> float:
    """`There` of SWELLING, worked out with the four pairs of numbers it has: shares of the body's height."""
    pairs = [(float(low), float(high)) for low, high in re.findall(r"smoothstep\(([\d.]+), ([\d.]+), ", re.search(r"float There = ([^;]+);", SWELLING)[1])]
    assert len(pairs) == 4
    up, top, side, hands = pairs
    return smooth(*up, height) * (1.0 - smooth(*top, height)) * (1.0 - smooth(*side, off)) * smooth(*hands, hand)


def test_a_body_swells_by_at_most_eight_percent_of_its_height():
    """The coordinating session, 2027-01-01. `Share` is never more than 1, so the game's `OutCm` is the most a point goes."""
    assert float(re.search(r"SwellsShare = ([\d.]+)f;", LOOK)[1]) <= 0.08
    share = re.search(r"float Share = ([^;]+);", SWELLING)[1]
    assert share == "There * Comes * lerp(0.5, 1.0, saturate(t / max(FullIn, 0.01))) * (0.45 + 0.55 * Lump)"
    assert MADE.count("* Share * OutCm *") == 1
    lump = re.search(r"float Lump = ([^;]+);", SWELLING)[1]
    assert sum(float(one) for one in re.findall(r"(?:^|\+ )(0\.\d+)", lump)) <= 1.0


def test_it_swells_at_belly_and_back_and_not_at_feet_head_or_hands():
    assert there(0.55, 0.08) == 1.0
    assert there(0.099, 0.0) == 0.0 and there(0.97, 0.0) == 0.0
    assert there(0.55, 0.31) == 0.0
    assert there(0.55, 0.08, hand=0.07) == 0.0


def test_it_swells_by_the_place_on_the_body_and_not_by_the_way_its_skin_faces():
    """Two points at one place must go together, or a body of many parts comes apart at every hard edge."""
    moves = MADE[MADE.index("SWELLS_MOVES = "):MADE.index("SWELLS_SKIN = ")]
    assert "Normal" not in moves and not re.search(r"\b(N|Nn|Own|facing)\b", moves)
    handed = re.search(r"g\.out\(code\(g, SWELLS_MOVES, where \| \{([^}]*)\}", MADE)[1]
    assert re.findall(r'"(\w+)":', handed) == ["Now", "P", "FromCamera", "FromMiddle"]
    # THE ENGINE'S CAMERA VECTOR IS THERE FOR PIXELS ALONE: a material that asks it while it moves its points does not compile, and is drawn grey.
    # The swelling and the wet coat each ask for it once, for how they shine.
    assert MADE.count("MaterialExpressionCameraVectorWS") == 2 and 'code(g, WET_MOVES, {"FromCamera": from_camera(g)}, THREE)' in MADE
    assert '"V": view' not in moves and '"V": view' not in MADE[MADE.index("def outline("):]
    # SOFT LUMPS, EACH A QUARTER OF THE BODY HIGH AT LEAST: half a wave of the fastest part along the height.
    fastest = float(re.search(r"\* ([\d.]+);\nfloat Lump", SWELLING)[1])
    assert math.pi / fastest >= 0.2499


def test_every_skill_has_movements_of_its_own():
    made = {skill: re.findall(rf'\{{TEXT\("Void_Dagger_{skill}"\), EPart::(\w+), OURS\("(\w+)"\)', MOVES) for skill in ("Support", "Heavy", "Ultimate", "Movement", "Special")}
    # THE COPY IN THE SLIME has one beside the character's own.
    assert {part for part, _ in made["Ultimate"]} == {part for part, _ in made["Special"]} == {"End", "Otherwise"}
    clips = [clip for rows in made.values() for part, clip in rows if part not in ("Wide", "Round")]
    assert len(set(clips)) == len(clips) == 7


def test_no_basic_attack_of_the_dagger_is_given_a_look_here():
    """The basic attacks are somebody else's work."""
    assert "Void_Dagger_Basic" not in ROWS + MOVES + LOOK


def test_the_film_shows_each_enchantment_beside_the_skill_without_it():
    worn = re.findall(r'To\.Add\(TEXT\("worn_(\w+)"\)', FILM)
    assert len(worn) == 7 and [f"plain_{one}" for one in worn] == re.findall(r'AndPlain\(TEXT\("(\w+)"\)\)', FILM)
    with open(ROOT / "game/Data/EnchantmentsPositive.csv", encoding="utf-8-sig", newline="") as table:
        known = {row["Name"] for row in csv.DictReader(table) if {"Item.Weapon.Dagger", "Element.Void"} <= {tag.strip() for tag in row["Tags"].split(",")}}
    assert set(re.findall(r'TEXT\("(Positive_\w+)"\)', FILM)) == known and len(known) == 7
    # ON THE LONGEST DAGGER AND THE THINNEST, on a small enemy and a giant, and while running.
    assert {"Dagger_Athame", "Dagger_Stiletto"} == set(re.findall(r'TEXT\("(Dagger_\w+)"\)', FILM)) - {"Dagger_Dagger"}
    assert "Giant(" in FILM and len(re.findall(r'To\.Runs\(TEXT\("runs_', FILM)) == 2


def form(name: str) -> str:
    """One text of the shared forms, as it stands in that script after what is put before it."""
    return re.search(rf'^{name} = \w+ \+ """\n(.*?)\n"""$', FORMS, re.S | re.M)[1]


def test_what_the_dagger_says_otherwise_stands_once_in_the_texts_of_the_forms():
    """The generator stops in the editor when a word is not there, which is late: the forms' script is somebody else's to change."""
    texts = {"HOLE_MOVES": form("SLIT"), "HOLE_LOOKS": form("TEAR_SKIN"), "SHARDS_MOVES": form("STUCK"), "SHARDS_LOOKS": form("SHARD_SKIN"),
             "EYE_MOVES": re.search(r'^GROWN = .*?\}$', FORMS, re.S | re.M)[0]}
    assert set(texts) == set(CHANGES)
    for name, text in texts.items():
        for was in said(name):
            assert text.count(was) == 1, f"{name}: {was}"


def test_no_shard_stands_far_out_of_a_body():
    """The owner, 2027-01-01, of spikes on enemies: "It looks terrible". At most 12 cm out of a body of human size and 20 out of a giant."""
    changed = said("SHARDS_MOVES")
    words = next(iter(changed.values()))
    # `Tall` is 1 on a body of human size.
    assert "clamp(12 * Tall, 5, 20)" in words
    # THE LONGEST SHARE OF THAT and how far the model itself reaches.
    share = max(float(a) + float(b) for a, b in re.findall(r"([\d.]+) \+ ([\d.]+) \* Lot\.z", words))
    reach = max(corner[0][0] for face in shapes.shards() for corner in face if corner[1][0] < shapes.SPLINTERS)
    per = float(re.search(r"\* Most / (\d+) :", words)[1])
    assert share <= 1.0 and reach <= per
    # AND NO EDGE OF ONE IS LIGHTER than 90 of 255, which is 0.102 of light, with every light on it at once.
    lights = [float(one) for one in re.findall(r"([\d.]+) \* (?:pow|Own|Edges)", list(said("SHARDS_LOOKS").values())[1])]
    sheen = float(re.search(r'"Sheen": ([\d.]+)', FORMS)[1])
    assert len(lights) == 4 and sum(lights) * 0.95 * sheen <= 0.102


def test_an_eye_in_a_body_has_no_long_strands():
    """At most a quarter of the eye, whose ball ends 39 cm from its middle on a model 100 cm wide, and whose longest strand 140 cm."""
    words = next(iter(said("EYE_MOVES").values()))
    from_cm, share = (float(one) for one in re.search(r"\((\d+) \+ \(Far - \d+\) \* ([\d.]+)\)", words).groups())
    assert from_cm + (140.0 - from_cm) * share - 39.0 <= 25.0


def test_the_violet_line_of_the_runner_is_short_and_the_second_effect_has_none():
    """Ordered 2027-01-01: 1.5 to 2 m from the eyes, where a straight beam 5 m long had been; the smear 2.5 to 3 m. The run is 9 m in 0.6 seconds."""
    smear = MADE[MADE.index('"NS_Void_Smear": {'):MADE.index('"NS_Void_SmearOn": {')]
    on = MADE[MADE.index('"NS_Void_SmearOn": {'):MADE.index("#: NO LEAVES")]
    def long(name: str) -> float:
        found = re.search(rf'"{name}": \{{.*?"life": \(([\d.]+), ([\d.]+)\).*?"tall": \((\d+), (\d+)\), *\n? *"at": "float3\((-?[\d.]+)', smear, re.S)
        return 1500.0 * float(found[2]) + 0.5 * float(found[4])
    assert 150.0 <= long("Eyes") <= 200.0
    assert 250.0 <= long("Body") <= 310.0
    assert '"Eyes"' not in on
