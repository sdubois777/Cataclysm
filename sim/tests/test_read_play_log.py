"""Known answers for `read_play_log.py` on a log written by hand in the game's line formats.

THE LINES ARE THE GAME'S WORDS: the COMBAT SUMMARY line as `ACataclysmDungeonGameMode::CombatSummaryLine` writes it
(pull request #3464), the boss's spawn line with and without the tier and the level, and the boss's stop, health,
blow, death and run-lost lines as a packaged game's log of 2026-12-19 says them.
"""
import math

import pytest

import read_play_log as reader

HAND_WRITTEN_LOG = """\
[2026.12.21-10.00.00:000][  1]LogCataclysm: Floor 1 cleared: 900 floor cells, 30.0 seconds after it was placed
[2026.12.21-10.00.00:000][  1]LogCataclysm: COMBAT SUMMARY: floor 1 of 10, tier 2, character level 20, 10.00 seconds with a creature in combat, landed 300 by the player's skills and 700 by minions (900 of it to health), creature health removed 1000
[2026.12.21-10.00.00:100][  2]LogAutomationController: COMBAT SUMMARY: floor 1 of 10, tier 2, character level 20, 10.00 seconds with a creature in combat, landed 300 by the player's skills and 700 by minions (900 of it to health), creature health removed 1000
[2026.12.21-10.01.00:000][  3]LogCataclysm: COMBAT SUMMARY: floor 2 of 10, tier 2, character level 20, 0.00 seconds with a creature in combat, landed 0 by the player's skills and 0 by minions (0 of it to health), creature health removed 0 (left with 12 creatures alive)
[2026.12.21-10.02.00:000][  4]LogCataclysm: COMBAT SUMMARY: floor 3 of 10, tier 2, character level 21, 20.00 seconds with a creature in combat, landed 600 by the player's skills and 1600 by minions (2000 of it to health), creature health removed 2200
[2026.12.21-10.03.00:000][  5]LogCataclysm: COMBAT SUMMARY: floor 4 of 10, tier 2, character level 22, 10.00 seconds with a creature in combat, landed 400 by the player's skills and 800 by minions (1100 of it to health), creature health removed 1210 (a Horde wave, 3 left standing)
[2026.12.21-10.04.00:000][  6]LogCataclysm: Cataclysm boss BossA_1: 50000 health (the arena's x1.89 at tier 2 included), and a hit of 100% sends 40 before the target's defences (the arena's damage x0.095 included); the character is level 22
[2026.12.21-10.04.10:000][  7]LogCataclysm: Cataclysm boss BossA_1 stops waiting on floor 1: the player moved 50 cm; 0 other creature(s) stop waiting with it
[2026.12.21-10.04.20:000][  8]LogCataclysm: Display: HIT OUT: Compel on BossA_1 (Cataclysm Boss): sent 900, landed 20000, 20000 to health
[2026.12.21-10.04.30:000][  9]LogCataclysm: Display: MINION BLOW: Imp (CataclysmMinion_9) struck BossA_1: sent 900.0, landed 30000.0, 30000.0 to health
[2026.12.21-10.04.40:000][ 10]LogCataclysm: BOSS HEALTH (every 5 s in combat): BossA_1 in phase 2 of 3: health 25000 of 50000, 50.0%
[2026.12.21-10.05.50:000][ 11]LogCataclysm: BossA_1 died carrying nothing.
[2026.12.21-10.06.00:000][ 12]LogCataclysm: Cataclysm boss BossB_2: 40000 health (the arena's x5.0 included), and a hit of 100% sends 415 before the target's defences
[2026.12.21-10.06.10:000][ 13]LogCataclysm: Cataclysm boss BossB_2 stops waiting on floor 1: the player moved 50 cm; 0 other creature(s) stop waiting with it
[2026.12.21-10.06.20:000][ 14]LogCataclysm: BOSS HEALTH (every 5 s in combat): BossB_2 in phase 1 of 3: health 30000 of 40000, 75.0%
[2026.12.21-10.07.00:000][ 15]LogCataclysm: Run lost on day 1 at tier 1: the character died in arena 1 of 1 of the Cataclysm dungeon.
"""


@pytest.fixture
def read(tmp_path):
    """The reader's floors, fights and tiers for a log holding `text`."""
    def run(text):
        log = tmp_path / "Cataclysm.log"
        log.write_text(text, encoding="utf-8")
        return reader.report([str(log)], say=lambda *_: None)
    return run


def test_each_floor_is_read_once_though_the_automation_controller_repeats_it(read):
    floors, _, _ = read(HAND_WRITTEN_LOG)
    assert [f["level"] for f in floors] == [20, 20, 21, 22]
    assert [f["wave"] for f in floors] == [False, False, False, True]
    assert [f["left_standing"] for f in floors] == [None, None, None, 3]
    assert [f["left_alive"] for f in floors] == [None, 12, None, None]


def test_a_wave_left_before_its_hand_over_is_a_wave_with_creatures_alive(read):
    floors, _, _ = read(
        "[2026.12.21-10.03.00:000][  5]LogCataclysm: COMBAT SUMMARY: floor 4 of 10, tier 2, character level 22, 10.00 "
        "seconds with a creature in combat, landed 400 by the player's skills and 800 by minions (1100 of it to "
        "health), creature health removed 1210 (a Horde wave, left with 40 creatures alive)\n")
    assert [(f["wave"], f["left_standing"], f["left_alive"]) for f in floors] == [(True, None, 40)]


def test_a_wave_logged_before_it_said_its_survivors_is_still_a_wave(read):
    """Before 2026-12-20 a wave's line ended "(a Horde wave)" with no count, and only a dungeon's last wave said one."""
    floors, _, _ = read(
        "[2026.12.21-10.03.00:000][  5]LogCataclysm: COMBAT SUMMARY: floor 4 of 10, tier 2, character level 22, 10.00 "
        "seconds with a creature in combat, landed 400 by the player's skills and 800 by minions (1100 of it to "
        "health), creature health removed 1210 (a Horde wave)\n")
    assert [(f["wave"], f["left_standing"], f["left_alive"]) for f in floors] == [(True, None, None)]


def test_the_waves_words_are_the_words_the_game_writes():
    """The reader's words for each ending are the game's format strings, read out of the C++ that writes them, so a
    change to one is caught here rather than by a summary silently read as no wave or as a floor cleared."""
    import pathlib
    import re
    cpp = (pathlib.Path(__file__).resolve().parents[2] / "game" / "Source" / "Cataclysm" / "Dungeon"
           / "CataclysmDungeonGameMode.cpp").read_text(encoding="utf-8")
    body = cpp[cpp.index("FString ACataclysmDungeonGameMode::CombatSummaryEnding("):]
    body = body[:body.index("\n}")]
    formats = re.findall(r'TEXT\("( \([^"]*\))"\)', body)
    assert sorted(formats) == sorted([" (a Horde wave, %d left standing)", " (a Horde wave, left with %d creatures alive)",
                                      " (left with %d creatures alive)"]), formats
    # AND THE READER READS EACH, filled as the game fills it, after a summary's figures.
    head = ("[2026.12.21-10.03.00:000][  5]LogCataclysm: COMBAT SUMMARY: floor 4 of 10, tier 2, character level 22, "
            "10.00 seconds with a creature in combat, landed 400 by the player's skills and 800 by minions (1100 of it "
            "to health), creature health removed 1210")
    read = [reader.floors_in([head + f % 7]) for f in formats]
    assert sorted(str((f[0]["wave"], f[0]["left_standing"], f[0]["left_alive"])) for f in read) == \
        sorted(str(t) for t in [(False, None, 7), (True, None, 7), (True, 7, None)])


def test_a_tiers_rates_leave_out_the_floor_with_no_combat(read):
    _, _, tiers = read(HAND_WRITTEN_LOG)
    t = tiers[2]
    assert (t["floors"], t["seconds"]) == (3, 40.0)
    assert math.isclose(t["player_rate"], 1300 / 40)
    assert math.isclose(t["minion_rate"], 3100 / 40)
    assert math.isclose(t["removed_rate"], 4410 / 40)


def test_damage_over_time_is_what_health_removed_holds_beyond_the_blows(read):
    _, _, tiers = read(HAND_WRITTEN_LOG)
    assert math.isclose(tiers[2]["over_time_share"], 410 / 4410)


def test_the_rate_by_level_and_its_growth_per_level(read):
    _, _, tiers = read(HAND_WRITTEN_LOG)
    t = tiers[2]
    assert {lv: round(rate, 6) for lv, (rate, _) in t["by_level"].items()} == {20: 100.0, 21: 110.0, 22: 121.0}
    assert math.isclose(t["growth"], 1.1)


def test_one_level_gives_no_growth_rather_than_a_number(read):
    one = "\n".join(line for line in HAND_WRITTEN_LOG.splitlines() if "character level 21" not in line
                    and "character level 22" not in line)
    _, _, tiers = read(one)
    assert tiers[2]["growth"] is None


def test_a_boss_fight_won_is_timed_from_its_stop_to_its_death(read):
    _, fights, _ = read(HAND_WRITTEN_LOG)
    won = fights[0]
    assert (won["tier"], won["level"], won["how"], won["removed"], won["seconds"]) == (2, 22, "boss died", 50000, 100.0)
    assert won["sources"] == {"player: Compel": 20000.0, "minions": 30000.0}


def test_a_boss_line_from_before_the_tier_and_level_were_said_still_reads(read):
    _, fights, _ = read(HAND_WRITTEN_LOG)
    lost = fights[1]
    assert (lost["tier"], lost["level"], lost["how"], lost["removed"], lost["seconds"]) == (None, None, "run lost",
                                                                                            10000, 50.0)


def test_control_a_log_with_neither_kind_of_line_gives_nothing(read):
    floors, fights, tiers = read("[2026.12.21-10.00.00:000][  1]LogCataclysm: nothing\n")
    assert (floors, fights, tiers) == ([], [], {})
