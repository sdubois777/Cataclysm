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

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import shader_words  # noqa: E402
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
EFFECTS = read(SOURCE + "Dungeon/CataclysmDungeonModifierEffects.cpp")
MODE = read(SOURCE + "Dungeon/CataclysmDungeonGameMode.cpp")


def number(text: str, name: str) -> float:
    found = re.search(rf"constexpr \w+ {name} = ([0-9.]+)f?;", text)
    assert found, f"no constant {name}; renamed?"
    return float(found.group(1))


def body(text: str, signature: str) -> str:
    """One function of a C++ file, from its signature to the brace that closes it."""
    found = text[text.index(signature):]
    return found[:found.index("\n}\n")]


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
    assert "Glow = Violet * Hole * Far * {shapes.GLIMMER} * " in words("CHASM") and words("CHASM").count("Glow") == 1


def test_what_glimmers_in_the_hole_is_dim_and_has_no_edge_from_any_place():
    """The build of 2026-12-30 had a bright patch with a hard dark edge in the hole's lower right. The light is worked out here from the words themselves."""
    said = words("CHASM")
    said = said[said.index("float Even = "):said.index("// THE FLOOR ROUND IT")]
    said = eval(f'f"""{said}"""', {"shapes": shapes, "DEEPEST": shapes.SHAFT_STEPS * shapes.SHAFT_STEP_CM, "noise": lambda at: "0.9"})  # noqa: S307 -- our own text
    step = 2.0
    x, y = np.meshgrid(np.arange(-210.0, 211.0, step), np.arange(-210.0, 211.0, step))
    out, place, brightest = np.hypot(x, y), shader_words.V(x, y), {}
    # FROM STRAIGHT ABOVE TO THE FLATTEST LOOK the words know (`max(V.z, 0.35)`), and from every side.
    for lean in (0.0, 0.3, 0.58, 1.0, 2.7):
        for turn in (0.0, 0.9, 2.3, 4.0, 5.5):
            leans = shader_words.V(lean * math.cos(turn), lean * math.sin(turn))
            glow = shader_words.work_out(said, P=place, Leans=leans, Out=out, Open=1.0, Half=shader_words.V(200.0, 200.0), Hole=1.0, Violet=1.0)["Glow"] / shapes.GLIMMER
            steepest = max(np.abs(np.diff(glow, axis=axis)).max() for axis in (0, 1)) / step
            assert steepest < 0.03, f"an edge: {steepest:.3f} of its light within a centimetre, looking {lean} aside to {turn}"
            # NOTHING AT THE TORN EDGE, so that the hole's own rim cuts nothing off.
            assert glow[out > 200.0 * min(shapes.edge_share(at / 100.0) for at in range(629))].max() < 0.05
            brightest[lean] = max(brightest.get(lean, 0.0), glow.max())
    # CONTROL: there is a light to be seen, straight down and from the game's camera.
    assert brightest[0.0] > 0.95 and brightest[0.58] > 0.3
    # THE DARKEST PURPLE THAT IS STILL SEEN: under half of what the lowest folds gave in that build (0.05, drawn at (43, 17, 68) of 255).
    assert 0.01 <= shapes.GLIMMER <= 0.025


def test_a_chasm_pulls_within_eight_metres_as_fast_as_deaths_boss_and_every_frame():
    headstones = read(SOURCE + "Dungeon/CataclysmGraveyardHeadstones.h")
    assert number(EFFECTS_H, "ThoseInTheDarkPullWithinCm") == shapes.PULL_CM == 800.0
    assert number(EFFECTS_H, "ThoseInTheDarkPullCmPerSecond") == number(headstones, "ReapingPullCmPerSecond") == 350.0
    assert number(LOOKS_H, "PastThePullCm") > 0.0
    tick = body(MODE, "void ACataclysmDungeonGameMode::Tick(float DeltaSeconds)")
    # BEFORE THE BEAT IS WAITED FOR: a quarter second's worth at once would be a jerk.
    assert 0 < tick.index("PullTowardsTheChasms(DeltaSeconds);") < tick.index("if (SinceWaveCheckSeconds < SecondsBetweenWaveChecks)")
    pull = body(MODE, "void ACataclysmDungeonGameMode::PullTowardsTheChasms(float DeltaSeconds)")
    assert "UCataclysmSkillEffects::DrawSteadily(" in pull and "TActorIterator<ACataclysmPlayerCharacter>" in pull
    assert "ThoseInTheDarkFallsNoted != 0" in pull
    # THE FIELD IS SEEN AS FAR AS IT PULLS and no further: nothing at its edge, nothing in the hole.
    assert "saturate((Half.x - Out) / max(Half.x - HoleCm, 1.0))" in words("PULL")
    assert "Effects::ThoseInTheDarkPullWithinCm, PastThePullCm" in LOOKS


def test_the_pull_grows_to_the_hole_and_a_wall_or_a_movement_skill_ends_it():
    """Ruled 2026-12-30: at 350 against a walk of 400 everybody walked out. So 350 at 8 metres grows evenly to 600 at the hole's edge."""
    far, near = number(EFFECTS_H, "ThoseInTheDarkPullCmPerSecond"), number(EFFECTS_H, "ThoseInTheDarkPullAtTheHoleCmPerSecond")
    reach, hole = number(EFFECTS_H, "ThoseInTheDarkPullWithinCm"), number(EFFECTS_H, "ThoseInTheDarkMarkRadiusCm")
    assert (far, near, reach, hole) == (350.0, 600.0, 800.0, 200.0)
    curve = body(EFFECTS, "float UCataclysmDungeonModifierEffects::ThoseInTheDarkPullCmPerSecondAt(float CmFromTheMiddle)")
    assert "(ThoseInTheDarkPullWithinCm - CmFromTheMiddle) / (ThoseInTheDarkPullWithinCm - ThoseInTheDarkMarkRadiusCm), 0.0f, 1.0f)" in curve
    assert "FMath::Lerp(ThoseInTheDarkPullCmPerSecond, ThoseInTheDarkPullAtTheHoleCmPerSecond, Nearer)" in curve

    def at(cm: float) -> float:
        return far + (near - far) * min(max((reach - cm) / (reach - hole), 0.0), 1.0)

    # WHOEVER WALKS AT THE ORDINARY 400 NEEDS A MOVEMENT SKILL NEARER THAN ABOUT 6.8 METRES, and with 30% more speed nearer than about 3.9.
    assert at(680.0) == 400.0 and at(681.0) < 400.0 < at(679.0)
    assert at(392.0) == 520.0 and at(393.0) < 520.0 < at(391.0)
    # THE CONSOLE'S VALUE IS THE SPEED AT 8 METRES AND SCALES THE WHOLE CURVE; nought is no pull.
    chasm = body(LOOKS, "float ACataclysmChasm::PullCmPerSecondAt(float CmFromTheMiddle)")
    assert "Tried >= 0.0f ? Tried / Effects::ThoseInTheDarkPullCmPerSecond : 1.0f" in chasm
    assert "Share * Effects::ThoseInTheDarkPullCmPerSecondAt(CmFromTheMiddle)" in chasm
    pull = body(MODE, "void ACataclysmDungeonGameMode::PullTowardsTheChasms(float DeltaSeconds)")
    assert "ACataclysmChasm::PullCmPerSecondAt(" in pull
    # NOT WHILE A MOVEMENT SKILL CARRIES THEM, and not through a wall.
    assert "AMovementSkillCarries(**It)" in pull
    carries = body(MODE, "bool ACataclysmDungeonGameMode::AMovementSkillCarries(const ACataclysmPlayerCharacter& Player)")
    for asked in ("UCataclysmMovementSkill::IsCarriedByASkill(&Player)", "UCataclysmMovementSkill::IsInTheAir(&Player)", "HasRootMotionSources()"):
        assert asked in carries, asked
    assert "ThoseInTheDarkAWallIsBetween(" in body(MODE, "bool ACataclysmDungeonGameMode::AChasmPullsAt(")
    assert "AChasmPullsAt(It->GetActorLocation(), &Middle)" in pull


def test_chasms_are_few_and_far_from_each_other_the_stairs_and_the_only_way():
    """Ruled 2026-12-30: with one in 25 cells a third of the ground lay inside a pull."""
    assert number(EFFECTS_H, "ThoseInTheDarkWalkableCellsPerChasm") == 60
    assert number(EFFECTS_H, "ThoseInTheDarkApartCm") == 2000.0
    assert number(EFFECTS_H, "ThoseInTheDarkClearOfTheStairsCm") == 1200.0
    assert number(EFFECTS_H, "ThoseInTheDarkClearOfTheEntranceCm") == 2000.0
    # 13 MIDDLES OF CELLS LIE WITHIN 8 METRES OF A CHASM'S, so at most 13 of every 60 cells lie in a pull.
    cell = number(read(SOURCE + "Dungeon/CataclysmFloorGenerator.h"), "CellSizeCm")
    assert sum(1 for x in range(-3, 4) for y in range(-3, 4) if math.hypot(x, y) * cell <= shapes.PULL_CM) == 13
    placed = body(EFFECTS, "TArray<FIntPoint> UCataclysmDungeonModifierEffects::ThoseInTheDarkChasmCellsOn(")
    assert "CmBetween(Cell, Plan.Exit) < ThoseInTheDarkClearOfTheStairsCm" in placed
    assert "CmBetween(Cell, Other) < ThoseInTheDarkApartCm" in placed
    # THE CROSSING IS ASKED OF THE THREE BY THREE CELLS ROUND IT, and those of every chasm chosen stay closed for the next.
    assert "CataclysmFloorCanBlockBesideBarriers(Crossing, Block, Plan.Entrance, TSet<FIntPoint>(), Ground.ClosedBarriers)" in placed
    assert placed.count("ThoseInTheDarkBlockOf(Crossing, Cell)") == 2
    # ONE PLACE HOLDS THE RULES: the floor that is played and a bare plan are asked the same.
    assert "return Effects::ThoseInTheDarkChasmCellsOn(Floor.GetPlan(), Ground, RulesApplied, OutWalkable, OutRefusedByRule);" in MODE
    # AND WHAT COMES LATER IS ASKED THE SAME: for an obstacle and for a solid thing those cells are no way either.
    later = body(MODE, "bool ACataclysmDungeonGameMode::AnObstacleMayClose(")
    assert "UCataclysmDungeonModifierEffects::ThoseInTheDarkBlockOf(Plan, Chasm)" in later
    # THE ONES THE PLAYER STANDS IN STAY OPEN, all but the chasm's own cell, or no obstacle could rise while they stand there.
    assert "if (Cell != From && (!bFromIsInIt || Cell == Chasm))" in later
    room = read(SOURCE + "Dungeon/CataclysmPlacedThingRoom.cpp")
    ways = room[room.index("bool WaysStayOpen("):]
    assert "UCataclysmDungeonModifierEffects::ThoseInTheDarkBlockOf(Floor.GetPlan(), Chasm)" in ways[:ways.index("\n\t}\n")]


def test_every_enemy_placed_on_the_dark_floor_is_raised_where_it_is_made():
    """The owner, 2026-12-26: "every enemy in there should be a Herald". Until 2026-12-30 what a floor rule added there stayed Common."""
    made = body(MODE, "ACataclysmEnemyCharacter* ACataclysmDungeonGameMode::SpawnPlacedCreature(")
    assert "if (bOnTheDarkFloor && !bOnThePlayersSide)\n\t{\n\t\tRaiseForTheDarkFloor(Enemy, Placement.Cell, DarkFloorModifierSeedNow);" in made
    # NOWHERE ELSE, and only the guide and War's allies stand on the player's side.
    assert MODE.count("RaiseForTheDarkFloor(") == 2
    assert MODE.count("/*bOnThePlayersSide=*/true") == 2
    assert "/*bOnThePlayersSide=*/true" in body(MODE, "void ACataclysmDungeonGameMode::PlaceTheGuide()")
    assert "/*bOnThePlayersSide=*/true" in body(MODE, "int32 ACataclysmDungeonGameMode::BringWarzoneAllies(")


def test_a_row_that_chooses_by_rank_finds_a_herald_on_the_dark_floor():
    """The run of 2026-12-30: the dark floor, where every enemy is a Herald, had no Plaguebearer, which takes an Elite or else a Common."""
    assert "return bOnTheDarkFloor ? UCataclysmDungeonModifierEffects::ThoseInTheDarkRungOnTheDarkFloor(Asked) : Asked;" in body(
        MODE, "int32 ACataclysmDungeonGameMode::RankAskedOnThisFloor(int32 Asked) const")
    bearer = body(MODE, "void ACataclysmDungeonGameMode::ChooseThePlaguebearer()")
    assert "Enemy->RarityStep == RankAskedOnThisFloor(Effects::PlaguebearerRung)" in bearer
    assert "Enemy->RarityStep == RankAskedOnThisFloor(0)" in bearer
    assert "Enemy->NoticesFromCm(), RankAskedOnThisFloor(Effects::BloodBondRung))" in body(
        MODE, "void ACataclysmDungeonGameMode::StepBloodBond(ACataclysmPlayerCharacter* Player)")
    assert "return Rung == RungAsked && !bIsAFloorsBoss" in EFFECTS
    # THESE TWO ARE THE ONLY ROWS THAT ASK FOR AN EXACT RANK: no other comparison of a creature's rank with `==` is in the game mode.
    exact = [line.strip() for line in MODE.splitlines() if re.search(r"(Enemy|Creature|Bearer|Leader)->RarityStep == ", line)]
    assert len(exact) == 2 and all("RankAskedOnThisFloor(" in line for line in exact), exact


def test_the_looks_are_asked_for_as_the_floor_is_built():
    """Until 2026-12-30 nothing asked for them ahead, so each came a moment late the first time it was seen."""
    assert "FCataclysmReadyAssets::LoadAhead(FCataclysmVoidFloorLooks::Files(), /*bWait=*/false);" in body(
        MODE, "int32 ACataclysmDungeonGameMode::PopulateFloor()")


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
    # AND NEAR THE PLAYER ONLY A THIN VEIL, on the lowest sheet: between a tenth and a seventh.
    assert 0.10 <= shapes.FOG_VEIL_AT_LEAST < shapes.FOG_MIST_AT_MOST <= 1 / 7
    assert "float Mist = step(Sheet, 0.25) * lerp({shapes.FOG_VEIL_AT_LEAST}, {shapes.FOG_MIST_AT_MOST}, Billow);" in words("FOG")
    # IT IS FOG THAT IS SEEN, which the owner's build of 2026-12-30 did not have: billows 3 to 6 metres large, their light side more than twice
    # their dark side, the same on all three sheets but for a step aside.
    assert all(300.0 <= size <= 600.0 for size in shapes.FOG_BILLOWS_CM) and shapes.FOG_LIGHT >= 2.0 * shapes.FOG_DARK
    assert "Lies / {shapes.NOISE_CLOUDS_ACROSS * shapes.FOG_BILLOWS_CM[0]}" in words("FOG") and "Sheet * 0.37" not in words("FOG")
    assert "return Fog * lerp({shapes.FOG_DARK}, {shapes.FOG_LIGHT}, max(Billow, " in words("FOG")
    assert f"lambda: clouds(11, {shapes.NOISE_CLOUDS_ACROSS}, {shapes.NOISE_CLOUDS_ACROSS}, 5)" in read("tools/generate_effect_textures.py")
    # AN UNEVEN EDGE, 1.5 METRES IN AND OUT, AND NEARER ONLY ON THE LOWEST SHEET: the two above never begin nearer than they did, so
    # nobody is hidden nearer than before.
    assert shapes.FOG_EDGE_CM == 150.0 and "float Away = length(Floor) + min(Ragged, 0.0) + max(Ragged, 0.0) * Lowest;" in words("FOG")
    # WISPS REACH 2 TO 3 METRES INTO THE CLEAR GROUND, at a creature's knee, and hide less than the fog itself.
    assert 200.0 <= shapes.FOG_WISPS_REACH_CM <= 300.0 and shapes.FOG_WISPS_AT_MOST < shapes.FOG_COVERS[0]
    assert "float Wisps = Lowest * {shapes.FOG_WISPS_AT_MOST} * Tongue * smoothstep(Clear * Sight - {shapes.FOG_WISPS_REACH_CM}, Clear * Sight, " in words("FOG")
    # THE HIGHEST SHEET IS OVER A CREATURE'S HEAD, the lowest at its knee.
    highest = number(LOOKS_H, "LowestSheetCm") + number(LOOKS_H, "BetweenSheetsCm") * (shapes.FOG_SHEETS - 1)
    assert number(LOOKS_H, "LowestSheetCm") <= 80.0 and 200.0 <= highest <= 300.0
    # DEEP PURPLE, darker than the floor: most blue, then red, least green.
    red, green, blue = shapes.FOG_COLOUR
    assert green < red < blue < 0.1 and shapes.FOG_LIGHT * blue < 0.15
    # AND NO BLACK: its darkest is still a purple that is seen.
    assert shapes.FOG_DARK * blue > 0.03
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
    # THE CORE FADES OUT TOWARD ITS OUTLINE and is as bright in its middle as it was; the shaft is warm white with a little gold and no
    # brighter than the light's own colour. In the owner's build of 2026-12-30 the core was a hard white bar and the shaft khaki.
    assert "float Within = Through * Through * Through;" in words("BEAM") and " * 1.5 * Within * smoothstep(" in words("BEAM")
    assert "float3 Warm = lerp(Fire, float3(1.0, 0.95, 0.84) * max(Fire.r, max(Fire.g, Fire.b)), 0.75);" in words("BEAM")
    assert "float3 Shaft = Warm * (" in words("BEAM")
    assert number(LOOKS_H, "ShaftHeightCm") >= 2000.0, "seen from afar"
    assert number(LOOKS_H, "ShaftTopRadiusCm") < number(EFFECTS_H, "VoidParasiteLightRadiusCm") * number(LOOKS_H, "ShaftFootShare")
    # THE VOIDLINGS' LIGHTS, which are the only lights a floor has.
    assert MODE.count("FCataclysmCleansingLight::Raise(*Light, Effects::VoidParasiteLightRadiusCm)") == 1 and MODE.count("FCataclysmCleansingLight::Raise(") == 1
    assert "Column->SetTranslucentSortPriority(FCataclysmEnemyVisuals::DrawnBeforeWarnings);" in LOOKS
    # ITS LIGHT ON THE FLOOR ENDS WHERE THE LIGHT STOPS WORKING: the true edge, 7 cm inside it.
    assert "smoothstep(4.5, 1.5, abs(In - 7.0))" in words("POOL")


def repeats(seen: np.ndarray, cm: float) -> float:
    """How alike a picture is to itself moved along its second side, at the worst distance from 12 cm to 3 metres: 1 is a perfect repeat."""
    seen = seen - seen.mean()
    alike = np.fft.irfft(np.abs(np.fft.rfft(seen, n=2 * seen.shape[1], axis=1)) ** 2, axis=1).sum(axis=0)
    return float(alike[int(12.0 / cm):int(300.0 / cm)].max() / alike[0])


def test_no_distance_repeats_among_the_motes_in_the_light(monkeypatch):
    """The build of 2026-12-30: white flecks in clear rows, all alike. The motes are worked out here from the words that go into the material."""
    assert "[branch] if (Up < {shapes.MOTES_UP_TO} && Core < 0.5)\n{{{shapes.mote_words()}" in words("BEAM")
    assert (shapes.BEAM_FOOT_CM, shapes.BEAM_TOP_CM, shapes.BEAM_HIGH_CM) == (
        number(EFFECTS_H, "VoidParasiteLightRadiusCm") * number(LOOKS_H, "ShaftFootShare"), number(LOOKS_H, "ShaftTopRadiusCm"), number(LOOKS_H, "ShaftHeightCm"))
    cm = 1.0
    round_it = 2.0 * math.pi * shapes.BEAM_FOOT_CM
    turn, up = np.meshgrid(np.arange(0.5 * cm, round_it, cm) / round_it, np.arange(0.5 * cm, 600.0, cm) / shapes.BEAM_HIGH_CM)

    def motes(facing: float, now: float) -> np.ndarray:
        return shader_words.work_out(shapes.mote_words(), UV=shader_words.V(turn, up), Up=up, Facing=facing, Now=now)["Motes"]

    for facing in (1.0, -1.0):
        # ALSO WHILE THEY RISE, and after an hour.
        for now in (0.0, 7.3, 3600.0):
            seen = motes(facing, now)
            assert 0.001 < (seen > 0.1).mean() < 0.02, "few and small, and there are some"
            assert max(repeats(seen, cm), repeats(seen.T, cm)) < 0.25, (facing, now)
    # 2 TO 6 CM, and none is cut off at its cell's side.
    for around, tall, least in shapes.MOTE_LAYERS:
        assert 1.0 <= least < least + shapes.MOTES_VARY <= 3.0
        narrowest = 2.0 * math.pi * (shapes.BEAM_FOOT_CM - (shapes.BEAM_FOOT_CM - shapes.BEAM_TOP_CM) * shapes.MOTES_UP_TO) / around
        assert 0.5 * (1.0 - shapes.MOTE_STRAYS) * min(tall, narrowest) >= least + shapes.MOTES_VARY
    assert shapes.MOTES_FILL < 0.5 and math.gcd(*(layer[0] for layer in shapes.MOTE_LAYERS)) == 1
    # CONTROL: a mote in every cell's middle makes columns of equal steps, and is found.
    monkeypatch.setattr(shapes, "MOTE_STRAYS", 0.0)
    monkeypatch.setattr(shapes, "MOTES_FILL", 50.0)
    assert repeats(motes(1.0, 0.0).T, cm) > 0.4


def test_each_lies_where_its_kind_lies_on_the_floor():
    """From below: floor, ground that hurts, a light's pale stone, what opens, what stands, red warnings on top.

    A SEAL THAT IS SHUT IS ALSO A LIGHT, so the stone and the slab lie at one place. Until 2026-12-30 they had one order there, and the
    stone could hide the closed eye.
    """
    visuals = read(SOURCE + "AbilitySystem/CataclysmEnemyVisuals.h")
    before_warnings = int(re.search(r"constexpr int32 DrawnBeforeWarnings = (-\d+);", visuals).group(1))
    assert "constexpr int32 BurningGround = DrawnBeforeWarnings - 2;" in visuals
    assert "const int32 FCataclysmVoidFloorLooks::LitStoneOrder = FCataclysmEnemyVisuals::BurningGround + 1;" in LOOKS
    assert "const int32 FCataclysmVoidFloorLooks::OpenedOrder = FCataclysmEnemyVisuals::DrawnBeforeWarnings;" in LOOKS
    burning, stone, opened, warning = before_warnings - 2, before_warnings - 2 + 1, before_warnings, 0
    assert burning < stone < opened < warning
    assert re.search(r"Hole = FLooks::Lay\(\*this, FLooks::ChasmDecal, [^;]*?, FLooks::OpenedOrder,", LOOKS)
    assert re.search(r"Field = FLooks::Lay\(\*this, FLooks::ChasmPullDecal, .*?\n\s*FCataclysmEnemyVisuals::BurningGround,", LOOKS)
    assert "FLooks::Lay(Ground, FLooks::PoolDecal, RadiusCm, PoolPastCm, FLooks::LitStoneOrder," in LOOKS
    assert re.search(r"Slab = FLooks::Lay\(\*this, FLooks::SealDecal, [^;]*?, FLooks::OpenedOrder,", SEALS)


def test_the_documents_say_it():
    decisions = read("docs/DECISIONS.md")
    entry = decisions[decisions.index("## 2026-12-30 — The Void's dungeons after the owner played them"):]
    entry = entry[:entry.index("\n---\n")]
    for said in ("you can't see the chasms?", "deeeep purple fog", "every enemy in there should be a Herald", "within 8 meters",
                 "super bright purple spot", "actual beams of searing light", "the third wave will happen at the end",
                 "FCataclysmDeathBossAttacks::ReapingPullCmPerSecond", "twice as much", "https://poedb.tw/us/Maps",
                 "growing evenly to 6 metres a second at the hole's edge", "One chasm for every 60 walkable cells, no two nearer than 20 metres",
                 "A steady pull moves the body and does not turn it", "those a floor rule adds while it is played",
                 "so it sends 10 to 30 creatures more, once", "the stone lies under the slab",
                 "An obstacle raised later and a solid thing are asked the same",
                 "reads the rank as the dark floor raised it", "billows 3 to 6 metres large"):
        assert said in " ".join(entry.split()), said
    looks = read("docs/Enemy_Looks.md")
    for row in ("| **Those in the Dark, chasm** |", "| **Those in the Dark, the floor you fall to** |", "| **The Hollow's seals** (the Void's Quest dungeon) |"):
        assert row in looks, row
    assert "A beam of searing light from above, seen from afar" in looks
    design = read("docs/Cataclysm_GDD_v2.md")
    for said in ("at 3.5 metres a second where it begins", "growing evenly to 6 metres a second at the hole's edge", "only from further than 6.8 metres",
                 "Nothing pulls while a movement skill carries the player, and nothing pulls through a wall",
                 "One chasm stands for every 60 walkable cells, no two nearer than 20 metres, none within 12 metres of the stairs",
                 "Every enemy placed on the dark floor is a Herald, the floor's own and those a floor rule adds while it is played",
                 "What dies there drops twice as much"):
        assert said in design, said
