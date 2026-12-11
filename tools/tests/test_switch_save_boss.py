"""tools/switch_save_boss.py: a copy of a run save made to face another Cataclysm's boss, and nothing else changed.

The fixture is laid out as the game writes a run save: tabs, CRLF, no byte-order mark, an object opened on the line
after its key (`"QuestObjectivesByCataclysm":` then `{`), and a float the game prints with more digits than Python
would (`16.110799789428711`), which a parse-and-dump rewrite would change. The object's layout is the one a first
version of the tool did not read: its dry run on a copy of the Psyker run's save refused with "'QuestObjectivesByCataclysm'
is not in the file", 2026-12-11.
"""

from __future__ import annotations

import json
import re
import subprocess
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

import switch_save_boss as ssb  # noqa: E402

REPO_ROOT = Path(__file__).resolve().parent.parent.parent

WEIGHTS = {
    "Death_Grave_Tide": ("Death", 10.0),
    "Death_Soul_Chains": ("Death", 10.0),
    "Death_Half": ("Death", 2.5),
    "Demonic_Blood_Bond": ("Demonic", 20.0),
}

FIXTURE = "\r\n".join([
    "{",
    '\t"SchemaVersion": 23,',
    '\t"Day": 557,',
    '\t"Dungeons": [',
    "\t\t{",
    '\t\t\t"DungeonId": 12,',
    '\t\t\t"Type": "Quest",',
    '\t\t\t"Cataclysm": "Demonic",',
    '\t\t\t"ResolveDays": 16.110799789428711,',
    '\t\t\t"Modifiers": [',
    '\t\t\t\t"Demonic_Blood_Bond"',
    "\t\t\t],",
    '\t\t\t"ModifierScore": 20',
    "\t\t},",
    "\t\t{",
    '\t\t\t"DungeonId": 246,',
    '\t\t\t"Type": "Cataclysm",',
    '\t\t\t"SubType": "Sacrificial",',
    '\t\t\t"Cataclysm": "Demonic",',
    '\t\t\t"CityId": -1,',
    '\t\t\t"Modifiers": [',
    '\t\t\t\t"Demonic_Blood_Bond",',
    '\t\t\t\t"Demonic_Demonic_Guide"',
    "\t\t\t],",
    '\t\t\t"ModifierScore": 30,',
    '\t\t\t"bBonus": false',
    "\t\t}",
    "\t],",
    '\t"QuestObjectivesByCataclysm":',
    "\t{",
    '\t\t"Demonic": 10',
    "\t},",
    '\t"ActiveCataclysms": [',
    '\t\t"Demonic"',
    "\t],",
    '\t"LastRunWonCataclysm": "None"',
    "}",
])


def switched(text: str = FIXTURE, modifiers=("Death_Grave_Tide", "Death_Soul_Chains")):
    return ssb.switch_text(text, "Death", list(modifiers), WEIGHTS)


def test_the_boss_dungeon_and_the_run_now_face_death():
    out, s = switched()
    data = json.loads(out)
    boss = next(d for d in data["Dungeons"] if d["Type"] == "Cataclysm")
    assert boss["Cataclysm"] == "Death"
    assert boss["Arenas"] == ["Death"]
    assert boss["Modifiers"] == ["Death_Grave_Tide", "Death_Soul_Chains"]
    assert boss["ModifierScore"] == 20
    assert data["ActiveCataclysms"] == ["Death"]
    assert data["QuestObjectivesByCataclysm"] == {"Death": 10}
    assert (s.dungeon_id, s.old_cataclysm, s.quests, s.other_dungeons) == (246, "Demonic", 10, 1)
    assert (s.old_score, s.new_score) == (30, 20)


@pytest.fixture
def plain():
    return FIXTURE


def test_every_other_member_and_dungeon_is_left_as_it_was(plain):
    out, _ = switched(plain)
    before, after = json.loads(plain), json.loads(out)
    for key in before:
        if key not in ("Dungeons", "ActiveCataclysms", "QuestObjectivesByCataclysm"):
            assert after[key] == before[key], key
    assert after["Dungeons"][0] == before["Dungeons"][0]
    untouched = {"SubType", "CityId", "bBonus", "DungeonId", "Type"}
    boss_before, boss_after = before["Dungeons"][1], after["Dungeons"][1]
    assert {k: boss_after[k] for k in untouched} == {k: boss_before[k] for k in untouched}


def test_bytes_outside_the_edited_members_are_kept_including_the_games_float(plain):
    out, _ = switched(plain)
    assert "16.110799789428711" in out
    assert out.split("\r\n")[:14] == plain.split("\r\n")[:14]  # the other dungeon, byte for byte
    assert out.endswith('\t"LastRunWonCataclysm": "None"\r\n}')


def test_the_layout_is_the_games_crlf_tabs_and_no_byte_order_mark(plain):
    out, _ = switched(plain)
    assert not out.startswith("﻿")
    assert "\n" not in out.replace("\r\n", "")
    assert '\r\n\t\t\t"Arenas": [\r\n\t\t\t\t"Death"\r\n\t\t\t],\r\n' in out
    assert '\r\n\t"ActiveCataclysms": [\r\n\t\t"Death"\r\n\t],\r\n' in out


def test_arenas_are_inserted_after_the_cataclysm_when_the_save_has_none(plain):
    out, _ = switched(plain)
    lines = out.split("\r\n")
    at = lines.index('\t\t\t"Cataclysm": "Death",')
    assert lines[at + 1] == '\t\t\t"Arenas": ['


def test_an_object_is_written_back_opened_on_the_line_after_its_key(plain):
    out, _ = switched(plain)
    assert '\r\n\t"QuestObjectivesByCataclysm":\r\n\t{\r\n\t\t"Death": 10\r\n\t},\r\n' in out
    assert '"QuestObjectivesByCataclysm": {' not in out


def test_an_object_opened_on_the_keys_own_line_is_read_too(plain):
    text = plain.replace('\t"QuestObjectivesByCataclysm":\r\n\t{', '\t"QuestObjectivesByCataclysm": {')
    out, _ = switched(text)
    assert json.loads(out)["QuestObjectivesByCataclysm"] == {"Death": 10}


@pytest.mark.parametrize("arenas", ['[]', '[\r\n\t\t\t\t"Demonic"\r\n\t\t\t]'])
def test_arenas_the_save_already_holds_are_replaced_not_repeated(plain, arenas):
    text = plain.replace('\t\t\t"CityId": -1,', f'\t\t\t"Arenas": {arenas},\r\n\t\t\t"CityId": -1,')
    out, _ = switched(text)
    assert out.count('"Arenas"') == 1
    assert json.loads(out)["Dungeons"][1]["Arenas"] == ["Death"]


def test_a_fractional_weight_sum_is_written_as_a_fraction(plain):
    out, s = switched(plain, ("Death_Grave_Tide", "Death_Half"))
    assert s.new_score == 12.5
    assert json.loads(out)["Dungeons"][1]["ModifierScore"] == 12.5


@pytest.mark.parametrize("change, why", [
    (lambda t: "﻿" + t, "byte-order mark"),
    (lambda t: t.replace("\r\n", "\n"), "not CRLF"),
    (lambda t: t.replace('"SchemaVersion": 23', '"SchemaVersion": 22'), "schema version 22"),
    (lambda t: t.replace('\t\t"Demonic"\r\n\t],', '\t\t"Demonic",\r\n\t\t"War"\r\n\t],'), "exactly one Cataclysm"),
    (lambda t: t.replace('"Type": "Cataclysm"', '"Type": "Basic"'), "0 Cataclysm boss dungeons"),
    (lambda t: t.replace('\t\t"Demonic"\r\n\t],', '\t\t"Death"\r\n\t],'), "already faces Death"),
])
def test_a_save_it_cannot_switch_safely_is_refused(plain, change, why):
    with pytest.raises(ssb.SwitchError, match=why):
        switched(change(plain))


@pytest.mark.parametrize("modifiers, why", [
    (("Death_Grave_Tide", "Demonic_Blood_Bond"), "a Demonic row, not a Death one"),
    (("Death_Not_A_Row",), "not a row of DungeonModifiers.csv"),
    ((), "name the modifier rows"),
])
def test_modifier_rows_that_are_not_the_new_cataclysms_are_refused(plain, modifiers, why):
    with pytest.raises(ssb.SwitchError, match=why):
        switched(plain, modifiers)


@pytest.mark.parametrize("folder", ["SaveGames", "Packaged", "savegames"])
def test_a_path_through_a_live_save_folder_is_refused_either_way_round(tmp_path, plain, folder):
    live = tmp_path / folder
    live.mkdir()
    copy = tmp_path / "Run_copy.sav"
    copy.write_bytes(plain.encode())
    with pytest.raises(ssb.SwitchError, match="copies only"):
        ssb.switch_file(copy, live / "Run_out.sav", "Death", ["Death_Grave_Tide"])
    (live / "Run_in.sav").write_bytes(plain.encode())
    with pytest.raises(ssb.SwitchError, match="copies only"):
        ssb.switch_file(live / "Run_in.sav", tmp_path / "Run_out.sav", "Death", ["Death_Grave_Tide"])
    assert not (tmp_path / "Run_out.sav").exists()


def test_it_never_writes_over_a_file(tmp_path, plain):
    copy, target = tmp_path / "in.sav", tmp_path / "out.sav"
    copy.write_bytes(plain.encode())
    target.write_bytes(b"keep me")
    with pytest.raises(ssb.SwitchError, match="already exists"):
        ssb.switch_file(copy, target, "Death", ["Death_Grave_Tide"])
    assert target.read_bytes() == b"keep me"


def test_the_source_copy_is_left_byte_for_byte(tmp_path, plain):
    copy, target = tmp_path / "in.sav", tmp_path / "out.sav"
    copy.write_bytes(plain.encode())
    ssb.switch_file(copy, target, "Death", ["Death_Grave_Tide", "Death_Soul_Chains"])
    assert copy.read_bytes() == plain.encode()
    assert json.loads(target.read_bytes())["ActiveCataclysms"] == ["Death"]


def test_the_command_reports_what_it_changed_and_exits_one_on_a_refusal(tmp_path, plain):
    copy = tmp_path / "in.sav"
    copy.write_bytes(plain.encode())
    tool = REPO_ROOT / "tools" / "switch_save_boss.py"
    ok = subprocess.run([sys.executable, str(tool), str(copy), str(tmp_path / "out.sav"), "--to", "Death",
                         "--modifiers", "Death_Grave_Tide,Death_Soul_Chains"], capture_output=True, text=True)
    assert ok.returncode == 0, ok.stderr
    assert "boss dungeon 246: Demonic -> Death" in ok.stdout
    assert "the 1 other dungeons are unchanged" in ok.stdout
    again = subprocess.run([sys.executable, str(tool), str(copy), str(tmp_path / "out.sav"), "--to", "Death",
                            "--modifiers", "Death_Grave_Tide"], capture_output=True, text=True)
    assert again.returncode == 1
    assert again.stderr.startswith("REFUSED: ")


def test_the_schema_version_is_the_run_saves_own():
    header = (REPO_ROOT / "game/Source/Cataclysm/Save/CataclysmSaveRecords.h").read_text(encoding="utf-8")
    run_save = header[header.index("class CATACLYSM_API UCataclysmRunSave"):]
    version = re.search(r"static constexpr int32 SchemaVersionNow = (\d+);", run_save)
    assert version is not None
    assert int(version.group(1)) == ssb.RUN_SCHEMA_VERSION


def test_the_ruled_death_rows_are_death_rows_of_weight_ten_in_the_real_table():
    weights = ssb.modifier_weights()
    assert weights["Death_Grave_Tide"] == ("Death", 10.0)
    assert weights["Death_Soul_Chains"] == ("Death", 10.0)
    assert weights["Demonic_Blood_Bond"] == ("Demonic", 20.0)
