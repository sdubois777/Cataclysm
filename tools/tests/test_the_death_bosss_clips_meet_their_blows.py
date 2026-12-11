"""The Death boss's clips start early enough that each strikes on its blow, and no blow moves.

WHY THIS EXISTS. The clip measurement of 2026-12-11 (`tools/measure_sevarog_clips.py`) found where three of the Death
boss's clips strike, and the coordinating session ruled the same day that each clip start earlier, waiting in idle as
Dread Cleave's does, rather than move any blow:

* Grave Grasp's `Cast` releases about 0.574 s in, a judgement (the hand's furthest reach), so it waits 0.526 s into the
  1.1 s warning. `test_the_death_bosss_grave_grasp_matches_the_proposal.py` holds that one.
* `Ultimate_Swing_120fps` strikes about 0.801 s in. The Harvest starts it 0.801 s before its blow at 4.3 s, after
  `Travel_Mode_Start` for the hover and `Ultimate_Targeting_Loop` held through the wind-up. The Reaping starts each
  blow's swing 0.801 s before that blow, and holds its loop only until the first swing.
* Two names were wrong: `Ultimate_Loop` and `Soul_Siphon_Loop` are not in the pack; `Ultimate_Targeting_Loop` and
  `Soul_Siphon_Targeting_Loop` are. `test_every_sevarog_clip_the_gatekeepers_load_exists.py` holds every name.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests never run on a pull
request. WHAT IS NOT: that the clips start on those seconds in a world. The automation tests
`Cataclysm.BossFloor.TheHarvestHoversOnItsTravelClip...` and `...TheReapingStartsEachSwingSoTheHammerFallsOnItsBlow`
check that where the Paragon Sevarog pack is.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
GRAVE_CPP = SOURCE / "Character" / "CataclysmGraveGatekeeperCharacter.cpp"
LISTING = pathlib.Path(__file__).resolve().parent / "sevarog_clip_names.txt"


def code(path: pathlib.Path) -> str:
    return path.read_text(encoding="utf-8")


def braced(text: str, opening: str) -> str:
    start = text.index(opening)
    depth = 0
    for index in range(text.index("{", start), len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[start:index + 1]
    raise AssertionError(f"no closing brace after {opening}")


def constant(body: str, name: str) -> float:
    match = re.search(rf"static constexpr float {name} = (-?[0-9.]+)f?;", body)
    assert match, f"no longer states {name}"
    return float(match.group(1))


def harvest() -> str:
    return braced(code(RULE_H), "struct CATACLYSM_API FCataclysmGraveHarvest")


def attacks() -> str:
    return braced(code(RULE_H), "struct CATACLYSM_API FCataclysmDeathBossAttacks")


def clip_seconds(name: str) -> float:
    for line in code(LISTING).splitlines():
        if line.startswith(f"{name} "):
            return float(line.split()[1])
    raise AssertionError(f"{name} is not in the clip listing")


def test_the_swings_figures_are_the_measured_ones():
    body = harvest()
    assert constant(body, "SwingClipStrikeSeconds") == 0.801
    assert constant(body, "SwingClipSeconds") == clip_seconds("Ultimate_Swing_120fps")
    assert constant(body, "TravelClipSeconds") == clip_seconds("Travel_Mode_Start")
    assert constant(body, "WindUpLoopClipSeconds") == clip_seconds("Ultimate_Targeting_Loop")
    assert "SwingStartsAtSeconds = TravelSeconds + WindUpSeconds - SwingClipStrikeSeconds;" in body
    swing_starts = constant(body, "TravelSeconds") + constant(body, "WindUpSeconds") - 0.801
    assert round(swing_starts, 3) == 3.499
    assert "static_assert(SwingClipStrikeSeconds < SwingClipSeconds && SwingClipStrikeSeconds < WindUpSeconds," in body
    # The Reaping swings the same clip, so it uses the same figure rather than a second copy of it.
    assert ("ReapingSwingClipStrikeSeconds = FCataclysmGraveHarvest::SwingClipStrikeSeconds;" in attacks())


def test_the_harvest_starts_its_swing_before_the_blow_and_its_blow_does_not_move():
    source = code(GRAVE_CPP)
    step = braced(source, "void ACataclysmGraveGatekeeperCharacter::StepTheHarvest(float NowSeconds, float DeltaSeconds)")
    swing = step.index("Elapsed + UE_KINDA_SMALL_NUMBER >= Rule::SwingStartsAtSeconds")
    assert "PlayOneShotAtRate(UltimateAnimation.Get(), 1.0f);" in step[swing:swing + 200]
    assert "PlayOneShotAtRate(ReapingLoopAnimation.Get(), 1.0f);" in step
    # The blow is still at the end of the wind-up.
    assert "Elapsed + UE_KINDA_SMALL_NUMBER >= Rule::TravelSeconds + Rule::WindUpSeconds" in step
    begin = braced(source, "void ACataclysmGraveGatekeeperCharacter::BeginTheHarvest()")
    assert "PlayOneShotAtRate(ReapingTravelAnimation.Get(), 1.0f);" in begin
    strike = braced(source, "void ACataclysmGraveGatekeeperCharacter::StrikeWithTheHarvest()")
    assert "PlayOneShot(UltimateAnimation.Get())" not in strike, "the blow starts the swing again, 0.801 s late"
    assert "if (!bHarvestSwingStarted)" in strike


def test_each_reaping_swing_starts_before_its_blow():
    rule = attacks()
    assert "ReapingTravelSeconds + ReapingLightSeconds + ReapingBlowSeconds * static_cast<float>(Blow)" in rule
    assert "- ReapingSwingClipStrikeSeconds;" in rule
    step = braced(code(GRAVE_CPP),
                  "void ACataclysmGraveGatekeeperCharacter::StepTheReaping(float NowSeconds, float DeltaSeconds)")
    assert "Elapsed + UE_KINDA_SMALL_NUMBER >= Attacks::ReapingSwingStartsAtSeconds(ReapingSwingsStarted)" in step
    assert "NextReapingLoopAt < ReapingBeganAt + Attacks::ReapingSwingStartsAtSeconds(0)" in step
    # Each blow is still on its second.
    assert "Elapsed + UE_KINDA_SMALL_NUMBER >= FirstBlowAt + Attacks::ReapingBlowSeconds * ReapingBlowsDone" in step
    strike = braced(code(GRAVE_CPP), "void ACataclysmGraveGatekeeperCharacter::StrikeWithTheReaping()")
    assert "if (ReapingSwingsStarted <= ReapingBlowsDone)" in strike


def test_the_two_loop_names_are_the_packs():
    source = code(GRAVE_CPP)
    assert 'ReapingLoopAnimationName = TEXT("Ultimate_Targeting_Loop");' in source
    assert 'SiphonLoopAnimationName = TEXT("Soul_Siphon_Targeting_Loop");' in source
