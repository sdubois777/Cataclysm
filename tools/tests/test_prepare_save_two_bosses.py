"""tools/prepare_save_two_bosses.py: copies of one character's saves facing two bosses, its items one level up.

The fixtures are laid out as the game writes its saves: tabs, CRLF, no byte-order mark, and a float printed with more
digits than Python would (`52.482868194580078`), which a parse-and-dump rewrite would change.
"""

from __future__ import annotations

import json
import re
import subprocess
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

import prepare_save_two_bosses as psb  # noqa: E402
from switch_save_boss import SwitchError  # noqa: E402

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
CRLF = "\r\n"

WEIGHTS = {
    "War_Royal_Guard": ("War", 10.0),
    "War_War_Banner": ("War", 10.0),
    "War_Forced_March": ("War", 5.0),
    "Death_Grave_Tide": ("Death", 10.0),
    "Death_Soul_Chains": ("Death", 10.0),
    "Demonic_Blood_Bond": ("Demonic", 20.0),
}
MODIFIERS = {"War": ["War_Royal_Guard", "War_War_Banner"], "Death": ["Death_Grave_Tide", "Death_Soul_Chains"]}


def _item(base: str, level: int, indent: str) -> list[str]:
    return [
        f'{indent}"Item":',
        f"{indent}{{",
        f'{indent}\t"base": "{base}",',
        f'{indent}\t"GearLevel": {level},',
        f'{indent}\t"Affixes": [],',
        f'{indent}\t"GearLevelAtDrop": 0,',
        f'{indent}\t"TierAtDrop": 1',
        f"{indent}}}",
    ]


def character_text(worn=(("Head_Circlet", 4), ("Weapon_Wand", 5)), carried=(("Ring_Loop", 3), ("None", 0)),
                   tier=2, schema=19) -> str:
    lines = ["{", f'\t"SchemaVersion": {schema},', '\t"CharacterName": "turret",', f'\t"DifficultyTier": {tier},',
             '\t"Experience": 962541.125,', '\t"CarriedSlots": [']
    for i, (base, level) in enumerate(carried):
        lines += ["\t\t{"] + _item(base, level, "\t\t\t")
        lines += ["\t\t}," if i < len(carried) - 1 else "\t\t}"]
    lines += ["\t],", '\t"WornGear": [']
    for i, (base, level) in enumerate(worn):
        lines += ["\t\t{", f'\t\t\t"Slot": "S{i}",'] + _item(base, level, "\t\t\t")
        lines += ["\t\t}," if i < len(worn) - 1 else "\t\t}"]
    lines += ["\t],", '\t"PrivateStash": [],', '\t"RememberedDefaults":', "\t{", '\t\t"GearLevel": 7', "\t},",
              '\t"CurrentRunId": "R1"', "}"]
    return CRLF.join(lines)


def _dungeon(dungeon_id: int, kind: str, cataclysm: str, resolve: str = "52.482868194580078") -> list[str]:
    values = [("DungeonId", dungeon_id), ("Type", f'"{kind}"'), ("SubType", '"Horde"'), ("Cataclysm", f'"{cataclysm}"'),
              ("Arenas", "[]"), ("CityId", 3), ("CityTier", '"Outpost"'), ("Floors", 8), ("UpgradeFloors", 0),
              ("HollowFrom", 0), ("HollowFloorsFinished", 0),
              ("HollowLastFloorThatCostAStack", 0), ("ResolveDays", resolve), ("WalkDays", 8), ("Bosses", 1), ("DefenceDamage", 0),
              ("PopulationDamage", 0), ("SpawnedDay", 0), ("ArrivedDay", -1), ("CitiesFallenBefore", 0)]
    lines = ["\t\t{"] + [f'\t\t\t"{k}": {v},' for k, v in values]
    lines += ['\t\t\t"Modifiers": [', '\t\t\t\t"Demonic_Blood_Bond",', '\t\t\t\t"War_Forced_March"', "\t\t\t],",
              '\t\t\t"ModifierScore": 25,', '\t\t\t"bBonus": false', "\t\t}"]
    return lines


def run_text(tier=2, active=("Demonic", "War"), extra_dungeon=None, current=-1, schema=23) -> str:
    dungeons = _dungeon(6, "Quest", "War") + _dungeon(43, "Basic", "Demonic")
    if extra_dungeon is not None:
        dungeons += extra_dungeon
    joined = []
    for i, line in enumerate(dungeons):
        if line == "\t\t}" and i < len(dungeons) - 1:
            line += ","
        joined.append(line)
    lines = ["{", f'\t"SchemaVersion": {schema},', '\t"RunId": "R1",', '\t"Day": 220,', '\t"PartialDay": 0.125,',
             '\t"Dungeons": ['] + joined + ["\t],", '\t"DungeonTimers": [',
             "\t\t{", '\t\t\t"DungeonId": 6,', '\t\t\t"Floors": 8,', '\t\t\t"DaysUntilResolve": 15.482868194580078,',
             '\t\t\t"ResolveDays": 52.482868194580078,', '\t\t\t"TimesResolved": 3', "\t\t},",
             "\t\t{", '\t\t\t"DungeonId": 43,', '\t\t\t"Floors": 8,', '\t\t\t"DaysUntilResolve": 1.5,',
             '\t\t\t"ResolveDays": 9.5,', '\t\t\t"TimesResolved": 0', "\t\t}", "\t],",
             f'\t"CurrentDungeonId": {current},', '\t"QuestObjectives": 3,', '\t"QuestObjectivesByCataclysm":', "\t{",
             '\t\t"Demonic": 2,', '\t\t"War": 1', "\t},", '\t"NextDungeonId": 111,',
             '\t"bCataclysmDungeonOpened": false,', '\t"CataclysmDungeonOpenedDay": 0,',
             '\t"CataclysmDungeonBaseFloors": 0,', f'\t"DifficultyTier": {tier},', '\t"ActiveCataclysms": [']
    lines += [f'\t\t"{c}",' for c in active[:-1]] + [f'\t\t"{active[-1]}"', "\t],", '\t"StoppedCataclysms": []', "}"]
    return CRLF.join(lines)


def opened(text=None, tier=2, bosses=("War", "Death"), modifiers=None):
    return psb.open_bosses_text(run_text() if text is None else text, tier, list(bosses),
                                MODIFIERS if modifiers is None else modifiers, WEIGHTS)


# --- the character ---------------------------------------------------------------------------------------------------

def test_every_worn_and_carried_item_is_one_level_up_and_an_empty_slot_is_left():
    out = json.loads(psb.raise_gear_text(character_text(), 2))
    assert [w["Item"]["GearLevel"] for w in out["WornGear"]] == [5, 6]
    assert [c["Item"]["GearLevel"] for c in out["CarriedSlots"]] == [4, 0]


def test_a_gear_level_outside_the_item_lists_is_left_and_nothing_else_moves():
    before = json.loads(character_text())
    after = json.loads(psb.raise_gear_text(character_text(), 2))
    assert after["RememberedDefaults"] == {"GearLevel": 7}
    for key in before:
        if key not in ("WornGear", "CarriedSlots"):
            assert after[key] == before[key], key


def test_only_the_gear_level_lines_of_items_change_and_the_layout_is_kept():
    text = character_text()
    out = psb.raise_gear_text(text, 2)
    old, new = text.split(CRLF), out.split(CRLF)
    assert len(old) == len(new)
    changed = [(a, b) for a, b in zip(old, new, strict=True) if a != b]
    assert changed == [('\t\t\t\t"GearLevel": 3,', '\t\t\t\t"GearLevel": 4,'),
                       ('\t\t\t\t"GearLevel": 4,', '\t\t\t\t"GearLevel": 5,'),
                       ('\t\t\t\t"GearLevel": 5,', '\t\t\t\t"GearLevel": 6,')]
    assert '"Experience": 962541.125,' in out
    assert not out.startswith("﻿")


def test_the_report_names_each_item_raised_and_counts_the_empty_slots():
    report = psb.Prepared()
    psb.raise_gear_text(character_text(), 2, report)
    assert report.gear == [("CarriedSlots", 0, "Ring_Loop", 3, 4), ("WornGear", 0, "Head_Circlet", 4, 5),
                           ("WornGear", 1, "Weapon_Wand", 5, 6)]
    assert report.empty_slots == 1


@pytest.mark.parametrize("kwargs, why", [
    ({"worn": (("Weapon_Wand", 10),)}, "past the most"),
    ({"tier": 1}, "tier 1, not 2"),
    ({"schema": 18}, "schema version 18"),
    ({"worn": (("None", 0),), "carried": (("None", 0),)}, "no item to raise"),
])
def test_a_character_it_cannot_raise_safely_is_refused(kwargs, why):
    with pytest.raises(SwitchError, match=why):
        psb.raise_gear_text(character_text(**kwargs), 2)


def test_a_level_of_nine_goes_to_ten_the_most_an_item_takes():
    out = json.loads(psb.raise_gear_text(character_text(worn=(("Weapon_Wand", 9),)), 2))
    assert out["WornGear"][0]["Item"]["GearLevel"] == 10


# --- the run ---------------------------------------------------------------------------------------------------------

def test_the_run_faces_both_and_each_counts_as_complete_at_two_faced():
    out = json.loads(opened())
    assert out["ActiveCataclysms"] == ["War", "Death"]
    assert out["QuestObjectivesByCataclysm"] == {"War": 8, "Death": 4}
    assert out["QuestObjectives"] == 12
    assert out["NextDungeonId"] == 113
    assert out["bCataclysmDungeonOpened"] is True
    assert out["CataclysmDungeonOpenedDay"] == 220
    assert out["CataclysmDungeonBaseFloors"] == 125


def test_each_boss_dungeon_is_made_as_the_game_opens_one():
    bosses = json.loads(opened())["Dungeons"][2:]
    assert bosses == [
        {"DungeonId": 111, "Type": "Cataclysm", "SubType": "None", "Cataclysm": "War", "Arenas": ["War"],
         "CityId": -1, "CityTier": "Pillar", "Floors": 125, "UpgradeFloors": 0, "HollowFrom": 0,
         "HollowFloorsFinished": 0, "HollowLastFloorThatCostAStack": 0,
         "ResolveDays": 1000000000, "WalkDays": 1, "Bosses": 1, "DefenceDamage": 0, "PopulationDamage": 0,
         "SpawnedDay": 220, "ArrivedDay": -1, "CitiesFallenBefore": 0,
         "Modifiers": ["War_Royal_Guard", "War_War_Banner"], "ModifierScore": 20, "bBonus": False},
        {"DungeonId": 112, "Type": "Cataclysm", "SubType": "None", "Cataclysm": "Death", "Arenas": ["Death"],
         "CityId": -1, "CityTier": "Pillar", "Floors": 125, "UpgradeFloors": 0, "HollowFrom": 0,
         "HollowFloorsFinished": 0, "HollowLastFloorThatCostAStack": 0,
         "ResolveDays": 1000000000, "WalkDays": 1, "Bosses": 1, "DefenceDamage": 0, "PopulationDamage": 0,
         "SpawnedDay": 220, "ArrivedDay": -1, "CitiesFallenBefore": 0,
         "Modifiers": ["Death_Grave_Tide", "Death_Soul_Chains"], "ModifierScore": 20, "bBonus": False},
    ]


def test_each_boss_dungeon_has_a_timer_that_never_runs_out():
    timers = json.loads(opened())["DungeonTimers"]
    assert timers[2:] == [
        {"DungeonId": 111, "Floors": 125, "DaysUntilResolve": 1000000000, "ResolveDays": 1000000000,
         "TimesResolved": 0},
        {"DungeonId": 112, "Floors": 125, "DaysUntilResolve": 1000000000, "ResolveDays": 1000000000,
         "TimesResolved": 0},
    ]


def test_the_dungeons_and_timers_already_standing_and_every_other_member_are_left():
    before, after = json.loads(run_text()), json.loads(opened())
    assert after["Dungeons"][:2] == before["Dungeons"]
    assert after["DungeonTimers"][:2] == before["DungeonTimers"]
    edited = {"Dungeons", "DungeonTimers", "ActiveCataclysms", "QuestObjectivesByCataclysm", "QuestObjectives",
              "NextDungeonId", "bCataclysmDungeonOpened", "CataclysmDungeonOpenedDay", "CataclysmDungeonBaseFloors"}
    assert set(after) == set(before)
    for key in set(before) - edited:
        assert after[key] == before[key], key


def test_the_games_floats_and_layout_are_kept_in_the_run():
    out = opened()
    assert '"ResolveDays": 52.482868194580078,' in out
    assert '"DaysUntilResolve": 15.482868194580078,' in out
    assert "\n" not in out.replace(CRLF, "")
    assert "\t\t},\r\n\t\t{\r\n\t\t\t\"DungeonId\": 111," in out


def test_the_report_counts_the_dungeons_left_standing_by_kind_and_cataclysm():
    report = psb.Prepared()
    psb.open_bosses_text(run_text(), 2, ["War", "Death"], MODIFIERS, WEIGHTS, report)
    assert report.standing == {"Quest War": 1, "Basic Demonic": 1}
    assert report.old_active == ["Demonic", "War"]
    assert report.old_quests == {"Demonic": 2, "War": 1}


@pytest.mark.parametrize("cataclysm, faced, expected", [
    ("War", 1, 10), ("War", 2, 8), ("Death", 1, 5), ("Death", 2, 4), ("Demonic", 4, 5), ("Chaos", 3, 5),
])
def test_the_quest_count_is_the_full_count_over_the_root_of_how_many_are_faced(cataclysm, faced, expected):
    assert psb.quest_count(cataclysm, faced) == expected


BOSS = _dungeon(246, "Cataclysm", "Demonic")


@pytest.mark.parametrize("text, bosses, modifiers, why", [
    (run_text(tier=1), ("War", "Death"), None, "tier 1, not 2"),
    (run_text(schema=22), ("War", "Death"), None, "schema version 22"),
    (run_text(), ("War",), {"War": MODIFIERS["War"]}, "faces 2 Cataclysms; 1 were named"),
    (run_text(), ("War", "War"), {"War": MODIFIERS["War"]}, "not a list of different"),
    (run_text(extra_dungeon=BOSS), ("War", "Death"), None, "already holds a boss dungeon"),
    (run_text(current=6), ("War", "Death"), None, "saved inside dungeon 6"),
    (run_text(), ("War", "Death"), {"War": MODIFIERS["War"]}, "modifiers were named for"),
    (run_text(), ("War", "Death"), {"War": ["War_Royal_Guard"], "Death": MODIFIERS["Death"]}, "was given 1"),
    (run_text(), ("War", "Death"), {"War": ["War_Royal_Guard", "Death_Grave_Tide"], "Death": MODIFIERS["Death"]},
     "is a Death row, not a War one"),
    (run_text(), ("War", "Death"), {"War": ["War_Royal_Guard", "War_Nope"], "Death": MODIFIERS["Death"]},
     "not a row of DungeonModifiers.csv"),
    (run_text().replace('\t\t\t"bBonus": false', '\t\t\t"bBonus": false,\r\n\t\t\t"Extra": 1', 1),
     ("War", "Death"), None, "not the known set"),
])
def test_a_run_it_cannot_prepare_safely_is_refused(text, bosses, modifiers, why):
    with pytest.raises(SwitchError, match=re.escape(why)):
        opened(text, bosses=bosses, modifiers=modifiers)


# --- the folder ------------------------------------------------------------------------------------------------------

@pytest.fixture
def source(tmp_path):
    folder = tmp_path / "copied"
    folder.mkdir()
    (folder / "Character_C1.sav").write_bytes(character_text().encode("utf-8"))
    (folder / "Run_R1.sav").write_bytes(run_text().encode("utf-8"))
    (folder / "Account_Offline_Standard.sav").write_bytes(b'{\r\n\t"Gold": 11014451\r\n}')
    (folder / "Character_OTHER.sav").write_bytes(b'{\r\n\t"Level": 16\r\n}')
    return folder


def _prepare(source, target):
    return psb.prepare_folder(source, target, "C1", 2, ["War", "Death"], MODIFIERS)


def test_the_new_folder_holds_both_prepared_saves_and_every_other_file_byte_for_byte(source, tmp_path, monkeypatch):
    monkeypatch.setattr(psb, "modifier_weights", lambda: WEIGHTS)
    target = tmp_path / "prepared"
    report = _prepare(source, target)
    assert sorted(p.name for p in target.iterdir()) == sorted(p.name for p in source.iterdir())
    for name in ("Account_Offline_Standard.sav", "Character_OTHER.sav"):
        assert (target / name).read_bytes() == (source / name).read_bytes()
    assert report.copied == ["Account_Offline_Standard.sav", "Character_OTHER.sav"]
    assert json.loads((target / "Run_R1.sav").read_bytes())["ActiveCataclysms"] == ["War", "Death"]
    assert json.loads((target / "Character_C1.sav").read_bytes())["WornGear"][1]["Item"]["GearLevel"] == 6


def test_the_source_folder_is_left_byte_for_byte(source, tmp_path, monkeypatch):
    monkeypatch.setattr(psb, "modifier_weights", lambda: WEIGHTS)
    before = {p.name: p.read_bytes() for p in source.iterdir()}
    _prepare(source, tmp_path / "prepared")
    assert {p.name: p.read_bytes() for p in source.iterdir()} == before


def test_it_never_writes_into_a_folder_that_exists(source, tmp_path):
    target = tmp_path / "prepared"
    target.mkdir()
    with pytest.raises(SwitchError, match="already exists"):
        _prepare(source, target)


@pytest.mark.parametrize("folder", ["SaveGames", "Packaged"])
def test_a_path_through_a_live_save_folder_is_refused_either_way_round(source, tmp_path, folder):
    with pytest.raises(SwitchError, match=folder.lower()):
        _prepare(source, tmp_path / folder / "prepared")
    live = tmp_path / folder / "copied"
    live.mkdir(parents=True)
    with pytest.raises(SwitchError, match=folder.lower()):
        _prepare(live, tmp_path / "prepared")


def test_a_refusal_writes_no_folder(source, tmp_path):
    (source / "Run_R1.sav").write_bytes(run_text(tier=1).encode("utf-8"))
    with pytest.raises(SwitchError):
        _prepare(source, tmp_path / "prepared")
    assert not (tmp_path / "prepared").exists()


def test_the_command_exits_one_with_the_reason_on_a_refusal(source, tmp_path):
    tool = REPO_ROOT / "tools" / "prepare_save_two_bosses.py"
    done = subprocess.run([sys.executable, str(tool), str(source), str(tmp_path / "out"), "--character", "C1",
                           "--tier", "3", "--bosses", "War,Death", "--modifiers", "War=War_Royal_Guard,War_War_Banner",
                           "--modifiers", "Death=Death_Grave_Tide,Death_Soul_Chains"], capture_output=True, text=True)
    assert done.returncode == 1
    assert done.stderr.startswith("REFUSED: the character is tier 2, not 3")
    assert not (tmp_path / "out").exists()


# --- the figures it copies from the game -----------------------------------------------------------------------------

def _source(path: str) -> str:
    return (REPO_ROOT / path).read_text(encoding="utf-8")


def test_the_character_schema_version_is_the_character_saves_own():
    header = _source("game/Source/Cataclysm/Save/CataclysmSaveRecords.h")
    character = header[header.index("class CATACLYSM_API UCataclysmCharacterSave"):]
    version = re.search(r"static constexpr int32 SchemaVersionNow = (\d+);", character)
    assert version is not None
    assert int(version.group(1)) == psb.CHARACTER_SCHEMA_VERSION == 19


def test_the_most_gear_level_is_the_items_own():
    assert re.search(r"static constexpr int32 MaxGearLevel = (\d+);",
                     _source("game/Source/Cataclysm/Items/CataclysmItem.h")).group(1) == "10"
    assert psb.MAX_GEAR_LEVEL == 10


def test_the_full_quest_counts_are_the_rosters_own():
    roster = _source("game/Source/CataclysmEmpire/Empire/CataclysmRoster.cpp")
    body = roster[roster.index("int32 UCataclysmRoster::QuestObjectivesFor"):]
    counts = dict(re.findall(r"case ECataclysmType::(\w+):\s+return (\d+);", body[:body.index("default:")]))
    assert {k: int(v) for k, v in counts.items()} == psb.FULL_QUEST_COUNTS


def test_the_arena_depth_and_the_timer_that_never_runs_out_are_the_schedulers_own():
    surge = _source("game/Source/CataclysmEmpire/Empire/CataclysmSurge.h")
    assert "static constexpr int32 ArenaScoredAsFloors = 125;" in surge
    assert "static constexpr float NeverResolveDays = 1.0e9f;" in surge
    assert (psb.ARENA_SCORED_AS_FLOORS, psb.NEVER_RESOLVE_DAYS) == (125, 1000000000)


def test_the_proposed_rows_are_rows_of_their_own_cataclysm_in_the_real_table():
    weights = psb.modifier_weights()
    for boss, rows in MODIFIERS.items():
        for row in rows:
            assert weights[row] == (boss, 10.0), row
