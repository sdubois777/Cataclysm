"""What the Void's dungeons lay on the floor: the script that makes it, the measures it is made from and the game that lays it say the same.

The project owner, after playing, 2026-12-26 and 2026-12-27: chasms nobody could see, a dark floor without atmosphere, seals that were "some super
bright purple spot", lights that were "like impact spots on the ground", and "make the seals in void quest dungeons only require 90 seconds. Still 3
waves, but the third wave will happen at the end".

`generate_void_dungeons.py` runs inside the editor, so it is read here and not run; `void_dungeon_shapes.py` is pure and is run. How each looks is
judged in the game. THE MADE FILES ARE NOT ASKED FOR HERE: the game marks a chasm and a seal flat and draws a light as ground until they are there.
"""
from __future__ import annotations

import math
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import void_dungeon_shapes as shapes  # noqa: E402


def read(path: str) -> str:
    return (ROOT / path).read_text(encoding="utf-8").replace("\r\n", "\n")


SCRIPT = read("tools/generate_void_dungeons.py")
#: `decal`, with which the four on the floor are made, and what it tells each of them.
FLOOR = read("tools/generate_hurting_floor.py")
SOURCE = "game/Source/Cataclysm/"
LOOKS = read(SOURCE + "Dungeon/CataclysmVoidFloorLooks.cpp")
LOOKS_H = read(SOURCE + "Dungeon/CataclysmVoidFloorLooks.h")
SEALS = read(SOURCE + "Dungeon/CataclysmHollowSeals.cpp")
SEALS_H = read(SOURCE + "Dungeon/CataclysmHollowSeals.h")
EFFECTS_H = read(SOURCE + "Dungeon/CataclysmDungeonModifierEffects.h")
MODE = read(SOURCE + "Dungeon/CataclysmDungeonGameMode.cpp")


def number(text: str, name: str) -> float:
    found = re.search(rf"constexpr \w+ {name} = ([0-9.]+)f?;", text)
    assert found, f"no constant {name}; renamed?"
    return float(found.group(1))


def words(name: str) -> str:
    """One material's shader words, as the script holds them."""
    found = re.search(rf'^{name} = (?:HEAD \+ )?f"""(.*?)"""', SCRIPT, re.MULTILINE | re.DOTALL)
    assert found, f"the script has no words named {name}"
    return found.group(1)


def test_the_game_lays_only_what_the_script_builds():
    built = {f"M_FX_{name}" for name in re.findall(r'^    "(\w+)": \((?:CHASM|PULL|SEAL|POOL), ', SCRIPT, re.MULTILINE)}
    built |= set(re.findall(r'fx\.create\("(M_FX_\w+)"', SCRIPT))
    laid = set(re.findall(r'TEXT\("/Game/Effects/Materials/(M_FX_\w+)\.', LOOKS))
    assert laid == built
    assert laid == {"M_FX_VoidChasm", "M_FX_VoidChasmPull", "M_FX_VoidSeal", "M_FX_CleansingPool", "M_FX_CleansingBeam", "M_FX_VoidDarkFog"}
    # ALL OR NONE: half of them made is a run of the script that stopped.
    there = [(ROOT / "game/Content/Effects/Materials" / f"{name}.uasset").is_file() for name in sorted(laid)]
    assert all(there) or not any(there), dict(zip(sorted(laid), there, strict=True))


def test_every_number_the_game_sets_is_one_the_materials_read():
    told = set(re.findall(r'ParameterValue\(TEXT\("(\w+)"\)', LOOKS + SEALS))
    # `Opacity` and `Colour` are the red warnings' material's, which the flat mark is drawn with.
    assert told - {"Opacity", "Colour"} == {"Middle", "Way", "Half", "Fire", "BornAt", "HoleCm", "Held", "Here", "Sight", "Clear", "Core"}
    # WHAT EVERY DECAL IS TOLD, by `decal`.
    for name in ("Middle", "Way", "Half"):
        assert f'vector(g, "{name}", ' in FLOOR, name
    assert '"Fire": fire(g)' in FLOOR and "asked = {**times(g), " in FLOOR
    # WHAT ONE OF THEM IS TOLD, and that its words read it.
    for name, reads in (("HoleCm", "PULL"), ("Held", "SEAL")):
        assert re.search(rf'\((?:{reads}), \{{"{name}": ', SCRIPT), name
        assert re.search(rf"\b{name}\b", words(reads)), name
    for name, reads in (("Core", "BEAM"), ("Sight", "FOG"), ("Clear", "FOG")):
        assert f'scalar(g, "{name}", ' in SCRIPT and re.search(rf"\b{name}\b", words(reads)), name
    for name in ("Middle", "Here"):
        assert f'vector(g, "{name}", ' in SCRIPT, name
    assert re.search(r"\bHere\b", words("FOG")) and '"Fire": fire(g)' in SCRIPT and re.search(r"\bFire\b", words("BEAM"))


def test_the_hole_that_is_seen_never_reaches_past_the_ring_that_falls():
    assert shapes.HOLE_CM == number(EFFECTS_H, "ThoseInTheDarkMarkRadiusCm") == 200.0
    assert shapes.LIP_CM == number(LOOKS_H, "LipCm")
    shares = [shapes.edge_share(2.0 * math.pi * step / 3600) for step in range(3600)]
    assert max(shares) <= 1.0 + 1.0e-9 and min(shares) >= 0.8, (min(shares), max(shares))
    # CONTROL: an edge two hundredths wider would lie past it somewhere.
    assert max(shares) + 0.02 > 1.0
    # THE SAME EDGE at the top and for the shaft's walls, and the chips only ever take away.
    assert SCRIPT.count("shapes.edge_words(") == 2 and "- abs(B - 0.62) * 36.0" in words("CHASM")
    # DEPTH: steps down the line of sight, and light only far below.
    assert shapes.SHAFT_STEPS * shapes.SHAFT_STEP_CM >= 400.0
    assert "Glow = Violet * Hole * ((1.0 - Wall) * " in words("CHASM")


def test_a_chasm_pulls_within_eight_metres_as_fast_as_deaths_boss_and_every_frame():
    headstones = read(SOURCE + "Dungeon/CataclysmGraveyardHeadstones.h")
    assert number(EFFECTS_H, "ThoseInTheDarkPullWithinCm") == shapes.PULL_CM == 800.0
    assert number(EFFECTS_H, "ThoseInTheDarkPullCmPerSecond") == number(headstones, "ReapingPullCmPerSecond") == 350.0
    assert number(LOOKS_H, "PastThePullCm") > 0.0
    tick = MODE[MODE.index("void ACataclysmDungeonGameMode::Tick(float DeltaSeconds)"):]
    tick = tick[:tick.index("\n}\n")]
    # BEFORE THE BEAT IS WAITED FOR: a quarter second's worth at once would be a jerk.
    assert 0 < tick.index("PullTowardsTheChasms(DeltaSeconds);") < tick.index("if (SinceWaveCheckSeconds < SecondsBetweenWaveChecks)")
    pull = MODE[MODE.index("void ACataclysmDungeonGameMode::PullTowardsTheChasms(float DeltaSeconds)"):]
    pull = pull[:pull.index("\n}\n")]
    assert "UCataclysmSkillEffects::DrawSteadily(" in pull and "TActorIterator<ACataclysmPlayerCharacter>" in pull
    assert "ThoseInTheDarkFallsNoted != 0" in pull
    # THE FIELD IS SEEN AS FAR AS IT PULLS and no further: nothing at its edge, nothing in the hole.
    assert "saturate((Half.x - Out) / max(Half.x - HoleCm, 1.0))" in words("PULL")
    assert "Effects::ThoseInTheDarkPullWithinCm, PastThePullCm" in LOOKS


def test_a_seal_is_held_ninety_seconds_and_its_light_reaches_a_ring_as_each_wave_comes():
    assert number(SEALS_H, "FullHoldSeconds") == 90.0
    assert number(SEALS_H, "WavesASeal") == shapes.SEAL_WAVES == 3
    assert number(SEALS_H, "RadiusCm") == 200.0, "4 metres across, as the owner had it"
    assert "TheWaves[WavesASeal] = {{30, 6, 2, 0}, {40, 8, 4, 0}, {50, 10, 4, 1}};" in SEALS_H
    # NONE AS IT IS STEPPED ON, one after each third, the last asked by the shutting itself.
    assert "while (Waves < WavesASeal && (bShuts || Held >= Hold * (Waves + 1) / WavesASeal))" in SEALS
    assert [round(shapes.filled_at(ring), 6) for ring in shapes.SEAL_RINGS] == [0.0, round(1 / 3, 6), round(2 / 3, 6)]
    assert "float F = 1.0 - Out / (Half.x * {shapes.SEAL_OUTER_RING});" in words("SEAL")
    assert 'SetScalarParameterValue(TEXT("Held"), Shown);' in SEALS
    # NO RING OF EQUAL THINGS: no two channels of a ring lie the same way apart.
    for bearings in shapes.SEAL_CHANNELS:
        gaps = [round((after - before) % (2.0 * math.pi), 2) for before, after in zip(bearings, bearings[1:] + bearings[:1], strict=True)]
        assert len(set(gaps)) == len(gaps), gaps
    assert len(shapes.SEAL_CHANNELS[0]) > len(shapes.SEAL_CHANNELS[1])
    # NOT A BRIGHT SPOT: only what is carved gives light, and the stone is darker than the floor (about 0.065).
    seal = words("SEAL")
    assert "Glow = (Light * (Carved * " in seal and "float3(0.030, 0.029, 0.033)" in seal
    assert 0.0 < shapes.SEAL_EYE_OPEN < shapes.SEAL_EYE_WIDE < shapes.SEAL_RINGS[-1] and shapes.SEAL_EYE_SHUTS_FROM > 2 / 3


def test_the_dark_floor_lies_in_fog_that_leaves_what_is_near_and_the_warnings_seen():
    assert number(LOOKS_H, "SheetCount") == shapes.FOG_SHEETS == len(shapes.FOG_COVERS) == 3
    clear = number(LOOKS_H, "ClearShare")
    assert 0.5 <= clear < shapes.FOG_HIGHEST_FROM < 1.0 <= shapes.FOG_HIGHEST_WHOLE
    # THICK: beyond what is seen the three together leave less than a fiftieth of what is behind them.
    assert math.prod(1.0 - cover for cover in shapes.FOG_COVERS) < 0.02
    # AND NEAR THE PLAYER ONLY A THIN MIST, on the lowest sheet.
    assert shapes.FOG_MIST_AT_MOST <= 0.15 and "float Mist = step(Sheet, 0.25) * {shapes.FOG_MIST_AT_MOST}" in words("FOG")
    # THE HIGHEST SHEET IS OVER A CREATURE'S HEAD, the lowest at its knee.
    highest = number(LOOKS_H, "LowestSheetCm") + number(LOOKS_H, "BetweenSheetsCm") * (shapes.FOG_SHEETS - 1)
    assert number(LOOKS_H, "LowestSheetCm") <= 80.0 and 200.0 <= highest <= 300.0
    # DEEP PURPLE, darker than the floor: most blue, then red, least green.
    red, green, blue = shapes.FOG_COLOUR
    assert green < red < blue < 0.1 and 1.8 * blue < 0.15
    # BEFORE EVERY EFFECT AND EVERY RED WARNING, which are so drawn over it.
    assert "Sheets->SetTranslucentSortPriority(FCataclysmEnemyVisuals::DrawnBeforeWarnings - 3);" in LOOKS
    assert "ACataclysmDarkFog::Keep(DarkFog, Player, PlayerSightRadius);" in MODE
    assert number(EFFECTS_H, "ThoseInTheDarkLootMore") == 2.0
    assert "ThoseInTheDarkHeraldRung = VolatileEvolutionHighestRung;" in EFFECTS_H
    dies = read(SOURCE + "Character/CataclysmEnemyCharacter.cpp")
    assert 0 < dies.index("LootQuantity *= CityRewards.LootMore;") < dies.index("LootQuantity *= ACataclysmDungeonGameMode::DarkFloorLootMoreIn(World);")


def test_a_light_is_a_beam_that_only_adds_light_and_begins_over_a_creatures_head():
    beam = SCRIPT[SCRIPT.index("def beam() -> None:"):SCRIPT.index("def fog() -> None:")]
    assert '"blend_mode": unreal.BlendMode.BLEND_ADDITIVE' in beam and "MSM_UNLIT" in beam
    assert shapes.BEAM_CORE_BEGINS * number(LOOKS_H, "CoreHeightCm") >= 150.0
    assert shapes.BEAM_SHAFT_AT_MOST <= 0.3
    assert number(LOOKS_H, "ShaftHeightCm") >= 2000.0, "seen from afar"
    assert number(LOOKS_H, "ShaftTopRadiusCm") < number(EFFECTS_H, "VoidParasiteLightRadiusCm") * number(LOOKS_H, "ShaftFootShare")
    # THE VOIDLINGS' LIGHTS, which are the only lights a floor has.
    assert MODE.count("FCataclysmCleansingLight::Raise(*Light, Effects::VoidParasiteLightRadiusCm)") == 1 and MODE.count("FCataclysmCleansingLight::Raise(") == 1
    assert "Column->SetTranslucentSortPriority(FCataclysmEnemyVisuals::DrawnBeforeWarnings);" in LOOKS
    # ITS LIGHT ON THE FLOOR ENDS WHERE THE LIGHT STOPS WORKING: the true edge, 7 cm inside it.
    assert "smoothstep(4.5, 1.5, abs(In - 7.0))" in words("POOL")


def test_each_lies_where_its_kind_lies_on_the_floor():
    """From below: floor, ground that hurts, what opens, what stands, red warnings on top."""
    opens = "FCataclysmEnemyVisuals::DrawnBeforeWarnings - 1"
    assert re.search(rf"Hole = FLooks::Lay\(\*this, FLooks::ChasmDecal, .*?\n\s*{re.escape(opens)},", LOOKS)
    assert re.search(r"Field = FLooks::Lay\(\*this, FLooks::ChasmPullDecal, .*?\n\s*FCataclysmEnemyVisuals::BurningGround,", LOOKS)
    assert re.search(rf"FLooks::Lay\(Ground, FLooks::PoolDecal, RadiusCm, PoolPastCm, {re.escape(opens)},", LOOKS)
    assert re.search(rf"Slab = FLooks::Lay\(\*this, FLooks::SealDecal, .*?\n\s*{re.escape(opens)},", SEALS)


def test_the_documents_say_it():
    decisions = read("docs/DECISIONS.md")
    entry = decisions[decisions.index("## 2026-12-30 — The Void's dungeons after the owner played them"):]
    entry = entry[:entry.index("\n---\n")]
    for said in ("you can't see the chasms?", "deeeep purple fog", "every enemy in there should be a Herald", "within 8 meters",
                 "super bright purple spot", "actual beams of searing light", "the third wave will happen at the end",
                 "FCataclysmDeathBossAttacks::ReapingPullCmPerSecond", "twice as much", "https://poedb.tw/us/Maps"):
        assert said in " ".join(entry.split()), said
    looks = read("docs/Enemy_Looks.md")
    for row in ("| **Those in the Dark, chasm** |", "| **Those in the Dark, the floor you fall to** |", "| **The Hollow's seals** (the Void's Quest dungeon) |"):
        assert row in looks, row
    assert "A beam of searing light from above, seen from afar" in looks
    design = read("docs/Cataclysm_GDD_v2.md")
    assert "toward it at 3.5 metres a second" in design and "what dies there drops twice as much" in design
