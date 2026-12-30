"""The game's code that places War's signs, the script that builds their files and the script that makes their models name the same things.

`generate_war_signs.py` runs inside the editor, so it is read here and not run. How the signs look is judged in pictures.
"""
from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tools/models")]
import model_look_shots as shots  # noqa: E402
import war_sign_moves as moves  # noqa: E402
import war_signs as signs  # noqa: E402

PLACED = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmWarSign.cpp").read_text(encoding="utf-8")
SCRIPT = (ROOT / "tools/generate_war_signs.py").read_text(encoding="utf-8")
#: WHAT A SKILL PUTS ON A BODY IN THE SAME WAY and is no sign: the small shield of Combat Stance, and the sword that sticks after Skirmish.
WORN = {name: moves.GEAR[name] for name in ("RoundShield", "Blade")}
PUT_ON = moves.SIGNS | WORN


def number(name):
    return float(re.search(rf"constexpr \w+ {name} = ([\d.]+);", PLACED)[1])


def pieces(name):
    return {int(told[0, 0]) for told in signs.signs()[name][0].pieces}


def test_the_game_asks_for_exactly_the_files_that_are_built():
    models = {model for these, *_ in PUT_ON.values() for model in these}
    assert set(re.findall(r'/Game/Effects/Meshes/SM_War_(\w+)\.', PLACED)) == models == set(signs.signs()) | {"RoundShield", "ThrownSword"}
    assert set(re.findall(r'/Game/Effects/Materials/M_War_(\w+)\.', PLACED)) == set(PUT_ON)
    assert '"/Game/Effects/Meshes"' in SCRIPT and 'f"SM_War_{name}"' in SCRIPT and 'f"M_War_{name}"' in SCRIPT


def test_each_model_gets_the_material_that_moves_it():
    of = {}
    for name, model, material in re.findall(r"FFiles (\w+)\{TEXT\(\"[^\"]*SM_War_(\w+)\"\), (.*?)\};", PLACED):
        of[name] = (model, re.search(r"M_War_(\w+)\"", material)[1] if "M_War" in material else of[material.split(".")[0]][1])
    assert {model: material for model, material in of.values()} == {model: name for name, (these, *_) in PUT_ON.items() for model in these}


def test_the_counts_of_plates_and_clay_are_the_models_own():
    assert pieces("PlatesIron") == pieces("PlatesHide") == pieces("PlatesShell") == set(range(int(number("AllPlates"))))
    assert pieces("EarthShin") == set(range(int(number("ToTheKnee")))) and pieces("EarthThigh") == set(range(int(number("OnTheThigh"))))
    # TO THE ANKLE AND NO HIGHER: the first ones hang lower than all the rest.
    high = {}
    for told in signs.signs()["EarthShin"][0].pieces:
        high.setdefault(int(told[0, 0]), set()).add(round(float(told[0, 4]) * 100, 1))
    ankle = int(number("ToTheAnkle"))
    assert max(max(high[k]) for k in range(ankle)) < min(min(high[k]) for k in range(ankle, len(high)))


def test_the_game_keeps_each_sign_as_long_as_its_material_needs_to_end_it():
    told = re.search(r"float ClosingSecondsOf\(.*?\n\t\}\n", PLACED, re.DOTALL)[0]
    found, waiting = {}, []
    for sign, seconds in re.findall(r"case ECataclysmWarSign::(\w+):|return ([\d.]+)f;", told):
        if sign:
            waiting.append(sign)
        else:
            found |= dict.fromkeys(waiting or ["others"], float(seconds))
            waiting = []
    kinds = {"Plates": "Plates", "OnePlate": "Plates", "Earth": "Earth", "Bolt": "Iron", "Stake": "Iron", "Spike": "Iron", "RoundShield": "RoundShield", "StuckSword": "Blade"}
    assert set(found) == set(kinds) | {"others"}
    assert all(found[sign] == moves.CLOSING[kind] for sign, kind in kinds.items())
    assert {moves.CLOSING[kind] for kind in ("Leather", "Cloth", "Cut")} == {found["others"]}


def test_the_picture_run_measures_each_sign_while_it_is_there():
    said = (ROOT / "game/Source/Cataclysm/AbilitySystem/CataclysmWarSignShots.cpp").read_text(encoding="utf-8")
    begins = {name: float(at) for at, name in re.findall(r"\{([\d.]+)f, &(\w+)\}", re.search(r"Moments\[\] = \{(.*?)\};", said)[1])}
    kind, found = shots.KINDS["War"], set()
    for scene, begin in begins.items():
        body = re.search(rf"void {scene}\(FStage& Stage\)\n\t\{{(.*?)\n\t\}}", said, re.DOTALL)[1]
        for seconds, name in re.findall(r"([\d.]+)f\)[^;]*;\s+(?:Stage\.)?SayWhere\(TEXT\(\"(\w+)\"\)", body):
            found.add(name)
            # BEFORE THE FIRST OF ITS ENDINGS BEGINS, and once it has come.
            closing = moves.CLOSING["Plates"] if name.startswith("plates") else 0.9
            assert begin + 0.4 <= kind.measured[name] <= begin + float(seconds) - closing + 0.01, name
        # THE STRIPE AND THE KNEE are no models: each is put on by a call of its own, and stands until its time is over.
        for call, name in (("FCataclysmWarPaint::Stripe", "stripe"), ("ApplyStun", "knee")):
            lasts = re.search(rf"{call}\([^;{{]*?([\d.]+)f", body)
            if lasts:
                assert f'SayWhere(TEXT("{name}")' in body
                found.add(name)
                assert begin + 0.4 <= kind.measured[name] <= begin + float(lasts[1]), name
    assert found == set(kind.measured) and len(kind.moments) % 3 == 0
    assert kind.before < min(begins.values()) and max(kind.moments) < float(re.search(r"Moments, ([\d.]+)f", said)[1])
