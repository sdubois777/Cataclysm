"""The scene `-CataclysmBenchmark=boss` plays the owner's fight against War's last boss by itself.

WHY THIS EXISTS. The project owner, 2026-12-27, of that fight in tier 4: "he glitched out and went invisible and the
telegraph textures were tearing and weird looking." Reading the code did not find why he went invisible, so the fight
is played by itself for as long as is asked, with his body's place written the whole time and pictures of every
Reforged, until the log or a picture shows it.

WHAT IS CHECKED HERE is what the scene and the rest of the game have to agree on and nothing compiles together: the
skills the owner had on each key are rows of the skill table under those names, the health the scene puts the boss to
lies under his own thresholds, the words the scene looks for in the log are the words the game writes, and the last
line is the one `package_try.sh` waits for.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++. The automation tests named at the end check the
scene's deciding parts in the editor. WHAT IS NOT CHECKED HERE, NOR ANYWHERE WITHOUT THE MACHINE: that the scene runs.
"""

from __future__ import annotations

import csv
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
BENCH_H = SOURCE / "Dungeon" / "CataclysmFrameBenchmark.h"
BENCH_CPP = SOURCE / "Dungeon" / "CataclysmFrameBenchmark.cpp"
WARLORD_CPP = SOURCE / "Character" / "CataclysmWarlordCharacter.cpp"
WARLORD_H = SOURCE / "Character" / "CataclysmWarlordCharacter.h"
ENEMY_CPP = SOURCE / "Character" / "CataclysmEnemyCharacter.cpp"
HIT_LOG_CPP = SOURCE / "Character" / "CataclysmHitLog.cpp"
TESTS = SOURCE / "Tests" / "CataclysmFrameBenchmarkTests.cpp"
SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

#: The owner's keys in that fight, from its own log line "Weapons and keys: hand 1 Weapon_Whip, hand 2 Weapon_Axe;
#: Heavy Void_Whip_Special (bar: Snatch ...), Special War_All_Aura (bar: Blood and Iron ...), ...".
OWNERS_KEYS = {
    "Heavy": ("Void_Whip_Special", "Snatch"),
    "Special": ("War_All_Aura", "Blood and Iron"),
    "Support": ("Demonic_All_Aura", "Conflagration"),
    "Aura": ("Void_All_Aura", "Feeding Dark"),
    "Ultimate": ("Void_Whip_Ultimate", "Many Arms"),
    "Movement": ("Demonic_Axe_Movement", "Emberhaul"),
}


def read(path: pathlib.Path) -> str:
    return path.read_text(encoding="utf-8")


def number(source: str, name: str) -> float:
    found = re.search(rf"constexpr (?:float|int32) {name} = ([0-9.]+)f?;", source)
    assert found, f"{name} is not a constant of the scene any more"
    return float(found.group(1))


def test_the_owners_skills_are_on_the_owners_keys_and_are_rows_of_the_skill_table() -> None:
    source = read(BENCH_CPP)
    with SKILLS.open(encoding="utf-8-sig", newline="") as handle:
        names = {row["Name"]: row["SkillName"] for row in csv.DictReader(handle)}
    for key, (row, skill) in OWNERS_KEYS.items():
        assert names.get(row) == skill, f"{row} is not the skill {skill} in WeaponSkills.csv any more"
        assert f'{{ECataclysmAbilitySlot::{key}, TEXT("{row}")}}' in source, f"the scene does not put {skill} on {key}"
        assert skill in source, f"the scene's own line about the player does not name {skill}"
    # THE HANDS THOSE SKILLS NEED: a whip that carries Void, an axe that carries Demonic, and War for Blood and Iron.
    assert 'HoldAWeapon(Player, TEXT("Whip"), {FName(TEXT("Void")), FName(TEXT("War"))}, ECataclysmGearSlot::Weapon1)' in source
    assert 'HoldAWeapon(Player, TEXT("Axe"), {FName(TEXT("Demonic"))}, ECataclysmGearSlot::Weapon2)' in source


def test_it_is_the_practice_fight_against_wars_boss_in_tier_4_begun_again_for_every_round() -> None:
    source = read(BENCH_CPP)
    assert "BeginPracticeFight(ECataclysmType::War, 4)" in source
    assert source.count("BeginABossRound(Fight, ") >= 3, "the first round, the next one and one after a boss that died"
    assert 'Set(TEXT("Cataclysm.PlayerLevel"), bBoss ? TEXT("50") : TEXT("100"))' in source


def test_the_health_the_scene_puts_him_to_begins_each_life_and_no_hit_begins_the_next() -> None:
    header = read(BENCH_H)
    thresholds = re.search(r"PhaseHealthFractions = \{([0-9.]+)f, ([0-9.]+)f\};", read(WARLORD_CPP))
    assert thresholds, "the Warlord's two thresholds are not written as they were"
    second, third = float(thresholds.group(1)), float(thresholds.group(2))
    put_second = number(header, "BossSecondLifeHealthShare")
    put_third = number(header, "BossThirdLifeHealthShare")
    band = number(header, "BossHealthBandShare")
    assert put_second <= second and put_third <= third, "his health is not put under his thresholds"
    assert 1.0 - band > second, "a hit in his first life could begin his second before its time"
    assert put_second - band > third, "a hit in his second life could begin his third before its time"
    assert put_third - band > 0.0, "he could die"
    # A ROUND HOLDS BOTH REFORGED WHOLE: the leap and the stone after the third life begins.
    warlord = read(WARLORD_H)
    whole = number(warlord, "ReforgeLeapSeconds") + number(warlord, "ReforgeStoneSeconds")
    assert number(header, "BossThirdLifeAtSeconds") + whole < number(header, "BossRoundSeconds")
    assert number(header, "BossReforgedFilmSeconds") > whole, "the film ends before he breaks out"
    assert "FMath::Max(Round, 75) * 60" in read(BENCH_CPP), "a shorter round would cut the second Reforged"


def test_the_words_the_scene_looks_for_in_the_log_are_the_words_the_game_writes() -> None:
    source = read(BENCH_CPP)
    enemy = read(ENEMY_CPP)
    hit_log = read(HIT_LOG_CPP)
    # THE BODY'S LINE.
    assert 'TEXT("BOSS BODY (out of place)")' in source
    assert 'TEXT("BOSS BODY (%s): ' in enemy and 'TEXT("out of place")' in enemy
    # A BOSS BEGINNING AN ABILITY.
    assert 'AbilityStartPrefix = TEXT("ABILITY: ")' in hit_log
    assert 'TEXT("%s%s began %s on %s, %s"), AbilityStartPrefix' in hit_log
    # "(Boss) began" in a dungeon and "(Cataclysm Boss) began" in the practice fight the scene plays: the second run of
    # 2026-12-30 counted none of his abilities, because only the first was looked for.
    assert 'TEXT("Boss) began ")' in source and 'TEXT("ABILITY: ")' in source and 'TEXT(" on ")' in source
    # AND THE LINE THE BOSS WRITES EACH SECOND IS HIS OWN, whole.
    assert 'Boss.BossBodyLine(TEXT("each second of the played fight"))' in source


def test_it_ends_with_the_line_the_packaged_test_waits_for_and_takes_its_values_from_the_command_line() -> None:
    source = read(BENCH_CPP)
    assert "End(0, BossFightSummary(Fight.Count));" in source
    assert 'TEXT("FRAME BENCHMARK DONE: %s")' in source
    for switch in ("Seconds", "Round", "DrawEvery", "Pictures", "Out"):
        assert f'TEXT("-CataclysmBenchmark{switch}=")' in source, f"-CataclysmBenchmark{switch}= is not read"
    assert 'Scene != TEXT("fight") && !bBoss' in source
    # ONE FRAME OF `DrawEvery` IS DRAWN, and every frame while pictures are taken; never fewer than one in eight.
    assert "Fight.DrawEvery > 1 && !bPictureAsked && Fight.Film.FramesLeft <= 0 && Fight.Frame % Fight.DrawEvery != 0" in source
    assert "FMath::Clamp(Fight.DrawEvery, 1, BossMostDrawEvery)" in source
    # THE LOG IS NOT READ ANY MORE WHEN THE GAME CLOSES, whichever way the run ends.
    end = source[source.index("\tvoid End(uint8 Code, const FString& Why)"):]
    assert "StopReadingTheLog();" in end[: end.index("RequestExitWithStatus")]


def test_a_round_is_known_by_its_boss_and_the_wait_for_it_ends_after_half_a_minute() -> None:
    """The second run of 2026-12-30 played one round and then stood idle for nine minutes: the next round was waited for
    by another floor actor, and a practice fight begun again builds on the same one. A round is now known by a living boss
    that is not the one of the round before, and the wait fails after 30 s of real time and says what is missing."""
    header = read(BENCH_H)
    source = read(BENCH_CPP)
    assert number(header, "BossRoundWaitSeconds") == 30.0
    assert "Fight.BossBefore = Fight.Boss;" in source, "the boss of the round before is not remembered"
    waits = source[source.index("if (Fight.Stage == EBossStage::WaitsForTheBoss)"):]
    waits = waits[: waits.index("Fight.Stage = EBossStage::Fights;")]
    assert "Boss && Boss == Fight.BossBefore.Get()" in waits
    assert "CurrentFloor != Fight.Arena" not in waits, "the round is known by its floor again, which is built on again"
    assert "FPlatformTime::Seconds() - Fight.WaitsSince > BossRoundWaitSeconds" in waits
    assert 'TEXT("round %d did not begin within %.0f s of real time: %s")' in waits
    for missing in ("no floor is built", "the floor is not a colosseum", "no living boss stands on the colosseum",
                    "the only boss on the colosseum is the one of the round before"):
        assert f'TEXT("{missing}")' in source, f"the wait no longer says: {missing}"


def test_the_run_fails_when_the_boss_is_not_drawn_for_two_seconds_though_he_stands_within_the_screen() -> None:
    """What the owner saw: "he glitched out and went invisible". The scene now ends with a failure that says so."""
    header = read(BENCH_H)
    source = read(BENCH_CPP)
    assert number(header, "BossLostSeconds") == 2.0
    assert ("return !bHidden && NotDrawnForSeconds > BossLostSeconds && WithinTheScreenForSeconds > BossLostSeconds;"
            in source)
    assert "IsBossLostFromSight(Seen.UnseenForSeconds, Seen.OnScreenForSeconds, Seen.bActorHidden || Seen.bMeshHidden)" in source
    lost = source[source.index("if (IsBossLostFromSight("):]
    lost = lost[: lost.index("return false;")]
    assert "End(ExitSceneBroke," in lost and "THE BOSS WAS LOST FROM SIGHT" in lost
    assert "BossFightSummary(Fight.Count)" in lost, "what was counted until then is no longer said with the failure"
    # AND THE LINE MEASURES THE DRAWN BODY: where the middle of his bones is, and for how long he has been within the screen.
    enemy = read(ENEMY_CPP)
    assert "their middle %.0f cm from where it was made" in enemy
    assert "within the screen for %.1f s" in enemy
    assert "BossBodyTargetNearCm" not in enemy, "not drawn is judged by the screen, not by a target within 12 m"


def test_the_automation_tests_of_its_deciding_parts_are_there() -> None:
    tests = read(TESTS)
    for name in (
        "Cataclysm.FrameBenchmark.TheBossSceneChangesHisLifeWhenTheOwnersDidHoldsThreeKeysAndTurnsEachAuraOnOnce",
        "Cataclysm.FrameBenchmark.TheBossScenesPlayerWalksTowardHimAwayAcrossTheCentreStoneAndRoundHimAndNeverIntoTheWall",
        "Cataclysm.FrameBenchmark.TheBossScenesLastLineCountsWhatTheBossBeganAndSnatchAndTheFirstFiveOutOfPlaceLines",
    ):
        assert f'"{name}"' in tests
