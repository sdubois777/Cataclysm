// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmMovement.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmDungeonModifierTable.h"
#include "Dungeon/CataclysmFieldPlan.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Empire/CataclysmDungeonModifier.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Tests/CataclysmOpenGroundFixture.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The floor modifiers on open ground, the Void's town, War's field and Demonic's islands (`docs/DECISIONS.md`, 2026-12-23
 * and 2026-12-25): which are drawn there,
 * what falls near the player landing on ground, what needs a wall standing at one, and Siege Lines over the trenches.
 *
 * WHAT THESE CANNOT SAY: how any of it looks, and that a creature walks round a barricade, which needs a navigation mesh.
 */
namespace CataclysmOpenGroundModifiersTest
{
	using namespace CataclysmOpenGroundFixture;
	using FRules = UCataclysmDungeonModifierRules;
	using FEffects = UCataclysmDungeonModifierEffects;

	const ECataclysmFloorLayout OpenLayouts[] = {ECataclysmFloorLayout::VoidTown, ECataclysmFloorLayout::WarField,
												 ECataclysmFloorLayout::LavaIslands};

	/**
	 * The rows that work on both open places, each read in the code on 2026-12-23. A ROW IS ADDED HERE ONLY AFTER SOMEBODY HAS
	 * READ WHAT IT DOES ON A FLOOR WITH NO WALLS ROUND IT; one that does nothing there goes on `LeftOutOf` instead.
	 */
	const TCHAR* const WorksOnOpenGround[] = {
		TEXT("Celestial_Edict_of_Silence"),
		TEXT("Celestial_Forced_Tithes"),
		TEXT("Celestial_Eternal_Chorus"),
		TEXT("Celestial_Angelic_Wardens"),
		TEXT("Celestial_Divine_Resurgence"),
		TEXT("Celestial_Divine_Wrath"),
		TEXT("Celestial_Golden_Spires"),
		TEXT("Celestial_Hallowed_Groundfall"),
		TEXT("Celestial_Heaven_s_Quake"),
		TEXT("Celestial_Holy_Repercussions"),
		TEXT("Celestial_Trial_of_Endurance"),
		TEXT("Celestial_Judgment_Zones"),
		TEXT("Celestial_Sanctioned_Passage"),
		TEXT("Celestial_Wings_of_the_Host"),
		TEXT("Celestial_Edict_of_Temperance"),
		TEXT("Celestial_Edict_of_Patience"),
		TEXT("Celestial_Edict_of_Stillness"),
		TEXT("Celestial_Edict_of_Abstinence"),
		TEXT("Celestial_Edict_of_Vigil"),
		TEXT("Celestial_Edict_of_Humility"),
		TEXT("Chaos_Unstable_Portal"),
		TEXT("Chaos_Reality_Twister"),
		TEXT("Chaos_Rule_of_Chaos"),
		TEXT("Chaos_Chaos_Touched"),
		TEXT("Chaos_Chaotic_Loot"),
		TEXT("Chaos_Pandora_s_Box"),
		TEXT("Chaos_Trick_or_Treat"),
		TEXT("Chaos_Unstable_Dimensions"),
		TEXT("Chaos_Volatile_Evolution"),
		TEXT("Chaos_Wild_Magic"),
		TEXT("Chaos_Echo_Chamber"),
		TEXT("Chaos_Illusory_Enemies"),
		TEXT("Chaos_Reality_Rifts"),
		TEXT("Death_The_Reaper"),
		TEXT("Death_Echoes_of_the_Past"),
		TEXT("Death_Mortal_Decay"),
		TEXT("Death_Cryptquake"),
		TEXT("Death_Dead_Rising"),
		TEXT("Death_Death_s_Embrace"),
		TEXT("Death_Dirge_Resonance"),
		TEXT("Death_Funereal_Procession"),
		TEXT("Death_Grave_Tide"),
		TEXT("Death_Grim_Totems"),
		TEXT("Death_Necrotic_Bloom"),
		TEXT("Death_Obsidian_Sarcophagi"),
		TEXT("Death_Vengful_Wraiths"),
		TEXT("Death_Necrotic_Ground"),
		TEXT("Demonic_Brand_of_the_Aggressor"),
		TEXT("Demonic_Blood_Bond"),
		TEXT("Demonic_Infernal_Rain"),
		TEXT("Demonic_Abyssal_Rifts"),
		TEXT("Demonic_Blood_Altar"),
		TEXT("Demonic_Blood_Gates"),
		TEXT("Demonic_Blood_Price"),
		TEXT("Demonic_Demonic_Guide"),
		TEXT("Demonic_Hellfire"),
		TEXT("Demonic_Infernal_Beacons"),
		TEXT("Demonic_Infernal_Seals"),
		TEXT("Demonic_Pact_of_Temptation"),
		TEXT("Demonic_Soul_Harvest"),
		TEXT("Demonic_Demon_Prince"),
		TEXT("Famine_Scarcity"),
		TEXT("Famine_Desperate_Measures"),
		TEXT("Famine_Dehydration"),
		TEXT("Famine_Diminishing_Returns"),
		TEXT("Famine_Famished_Beasts"),
		TEXT("Famine_Hard_Mode"),
		TEXT("Famine_Luxury_Hoarders"),
		TEXT("Famine_Ravenous_Hoard"),
		TEXT("Famine_Recession"),
		TEXT("Famine_Starvation"),
		TEXT("Famine_Starvation_Curse"),
		TEXT("Famine_Suffering_Aura"),
		TEXT("Famine_Swarm_of_Locusts"),
		TEXT("Famine_Wasting_Sickness"),
		TEXT("Famine_Withered_Ground"),
		TEXT("Pestilence_Plague_Convergence"),
		TEXT("Pestilence_The_Plaguebearer"),
		TEXT("Pestilence_Fungal_Overgrowth"),
		TEXT("Pestilence_Carrion_Feast"),
		TEXT("Pestilence_Contagious_Touch"),
		TEXT("Pestilence_Epidemic"),
		TEXT("Pestilence_Infection_Bloom"),
		TEXT("Pestilence_Infested_Veins"),
		TEXT("Pestilence_Leech_Spores"),
		TEXT("Pestilence_Pestilent_Empowerment"),
		TEXT("Pestilence_Plague_Harbingers"),
		TEXT("Pestilence_Quarantine_Breach"),
		TEXT("Pestilence_Raw_Sewage"),
		TEXT("Pestilence_Spore_Clouds"),
		TEXT("Pestilence_The_Infested_Hoard"),
		TEXT("Void_The_Blackest_Shadow"),
		TEXT("Void_Singularity_Wells"),
		TEXT("Void_Nothing_Is_Forgotten"),
		TEXT("Void_Anti_Magic_Zones"),
		TEXT("Void_Insanity_Bursts"),
		TEXT("Void_Mind_Shattering_Illusions"),
		TEXT("Void_Portal_Unleashing"),
		TEXT("Void_Shadowy_Enemies"),
		TEXT("Void_The_Nihil_s_Embrace"),
		TEXT("Void_Those_in_the_Dark"),
		TEXT("Void_Void_Parasite"),
		TEXT("Void_Grasping_Tentacles"),
		TEXT("War_Supply_Lines"),
		TEXT("War_Royal_Guard"),
		TEXT("War_Forced_March"),
		TEXT("War_Battlefield_Relics"),
		TEXT("War_Blood_Debt"),
		TEXT("War_Blood_Forged_Champions"),
		TEXT("War_Commander_s_Aura"),
		TEXT("War_Field_Medic"),
		TEXT("War_March_of_Progress"),
		TEXT("War_Morale_Break"),
		TEXT("War_War_Banner"),
		TEXT("War_Artillery_Strike"),
		TEXT("War_Fog_of_War"),
		TEXT("War_Warzone_Control_Points"),
		TEXT("Generic_Corrupted_Stalker"),
	};

	int32 HowManyOf(const TArray<FName>& Here, const TArray<FName>& Rows)
	{
		return Here.FilterByPredicate([&Rows](const FName& Row) { return Rows.Contains(Row); }).Num();
	}

	int32 HowManyOf(const TArray<FCataclysmDungeonModifier>& Here, const TArray<FName>& Rows)
	{
		return HowManyOf(FRules::KeysOf(Here), Rows);
	}

	/** How many rows of `LeftOut` 300 floors carry when every floor draws its own and Reality Twister adds one more. */
	int32 DrawnOverManyFloors(FCataclysmDungeonIdentity Dungeon, const TArray<FName>& LeftOut)
	{
		Dungeon.SubType = ECataclysmDungeonSubType::Volatile;
		Dungeon.DifficultyTier = 8;
		Dungeon.TotalFloors = 400;
		int32 Drawn = 0;
		for (int32 Floor = 1; Floor <= 300; ++Floor)
		{
			Drawn += HowManyOf(FCataclysmDungeonFloorRules::BriefFor(Dungeon, Floor).Modifiers, LeftOut);
		}
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		Dungeon.Modifiers = {FName(FCataclysmDungeonFloorRules::RealityTwisterKey)};
		for (int32 Floor = 1; Floor <= 300; ++Floor)
		{
			Drawn += HowManyOf(FCataclysmDungeonFloorRules::BriefFor(Dungeon, Floor).Modifiers, LeftOut);
		}
		return Drawn;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenGroundEveryRowTest,
	"Cataclysm.OpenGroundModifiers.EveryRowEitherWorksOnAPlaceOrIsLeftOutOfIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Every row of the table is on the list of those that work on open ground or on the place's own list, and on one of them. */
bool FCataclysmOpenGroundEveryRowTest::RunTest(const FString&)
{
	using namespace CataclysmOpenGroundModifiersTest;

	const UDataTable* Table = UCataclysmDungeonModifierTable::LoadDungeonModifierTable();
	if (!TestNotNull(TEXT("set-up: the table of the dungeon modifiers"), Table))
	{
		return false;
	}
	TSet<FName> Works;
	for (const TCHAR* Key : WorksOnOpenGround)
	{
		Works.Add(FName(Key));
		TestTrue(FString::Printf(TEXT("%s is a row of the table"), Key), Table->GetRowMap().Contains(FName(Key)));
	}
	// SIEGE LINES HAS A FORM OF ITS OWN ON THE FIELD ONLY.
	TSet<FName> WorksOnTheField = Works;
	WorksOnTheField.Add(FName(FEffects::SiegeLinesKey));
	for (const ECataclysmDungeonPlace Place :
		 {ECataclysmDungeonPlace::VoidTown, ECataclysmDungeonPlace::WarField, ECataclysmDungeonPlace::LavaIslands})
	{
		const TSet<FName>& Here = Place == ECataclysmDungeonPlace::WarField ? WorksOnTheField : Works;
		const TArray<FName>& LeftOut = FRules::LeftOutOf(Place);
		for (const FName& Row : Table->GetRowNames())
		{
			TestTrue(FString::Printf(TEXT("**%s on the %s: works there or is left out, and not both. A new row: read what it does on "
										  "open ground, then put it on one of the two lists**"),
									 *Row.ToString(), *UEnum::GetValueAsString(Place)),
					 Here.Contains(Row) != LeftOut.Contains(Row));
		}
		for (const FName& Row : LeftOut)
		{
			TestTrue(FString::Printf(TEXT("%s, left out, is a row of the table"), *Row.ToString()),
					 Table->GetRowMap().Contains(Row));
		}
	}
	TestEqual(TEXT("control: a carved dungeon leaves out nothing"), FRules::LeftOutOf(ECataclysmDungeonPlace::Carved).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenGroundDrawsTest,
	"Cataclysm.OpenGroundModifiers.ARowThatDoesNothingOnAPlaceIsNeverDrawnForItByAnyRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * 400 dungeons of each place drawn by a run that faces every Cataclysm: none carries a row its place leaves out, and carved
 * ones carry each of them. 400 Horde dungeons of each place: none carries a row a Horde never has. 400 Cataclysm dungeons
 * of each place: none carries any row at all, since 2026-12-30.
 * Then the game mode's own pools for a town, a field, islands and a carved dungeon, and 600 floors drawn from
 * each, half by a Volatile dungeon's rule and half by Reality Twister's. Prints "PLACES".
 */
bool FCataclysmOpenGroundDrawsTest::RunTest(const FString&)
{
	using namespace CataclysmOpenGroundModifiersTest;

	const TArray<FName>& Five = FRules::RowsThatNeedHalls();
	UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();
	UCataclysmEmpireRun* Run = Instance->BeginEmpireRunFacing(
		77, {ECataclysmType::Celestial, ECataclysmType::Chaos, ECataclysmType::Death, ECataclysmType::War, ECataclysmType::Void}, 8);
	if (!TestTrue(TEXT("set-up: a run with dungeons"), Run && !Run->Dungeons.IsEmpty()))
	{
		return false;
	}
	for (const ECataclysmDungeonPlace Place : {ECataclysmDungeonPlace::Carved, ECataclysmDungeonPlace::VoidTown, ECataclysmDungeonPlace::WarField,
											   ECataclysmDungeonPlace::LavaIslands, ECataclysmDungeonPlace::DeathVillage})
	{
		TMap<FName, int32> Seen;
		int32 Fewest = MAX_int32;
		for (int32 Number = 0; Number < 400; ++Number)
		{
			FCataclysmDungeon Dungeon = Run->Dungeons[0];
			Dungeon.SubType = ECataclysmDungeonSubType::None;
			Dungeon.Type = ECataclysmDungeonType::Basic;
			// A CARVED DUNGEON THAT DEATH SENT IS GIVEN THE VILLAGE AS ITS PLACE in two cases of three when its rows are drawn
			// (`FCataclysmDungeon::PlaceItIsMadeAs`), and Death is in this run: the dungeon is one Celestial sent, which has no place of its own.
			Dungeon.Cataclysm = ECataclysmType::Celestial;
			Dungeon.Place = Place;
			Run->GiveModifiers(Dungeon);
			Fewest = FMath::Min(Fewest, Dungeon.Modifiers.Num());
			for (const FName& Row : Five)
			{
				Seen.FindOrAdd(Row) += Dungeon.Modifiers.Contains(Row) ? 1 : 0;
			}
		}
		for (const FName& Row : Five)
		{
			const bool bLeftOut = FRules::LeftOutOf(Place).Contains(Row);
			AddInfo(FString::Printf(TEXT("PLACES: place %d, %s: drawn for %d of 400"), static_cast<int32>(Place), *Row.ToString(),
									Seen[Row]));
			TestEqual(FString::Printf(TEXT("**%s is drawn for place %d only when it works there**"), *Row.ToString(),
									  static_cast<int32>(Place)),
					  Seen[Row] > 0, !bLeftOut);
		}
		TestTrue(TEXT("and every dungeon still carries its number of rows"), Fewest >= FRules::CountFor(8, ECataclysmDungeonSubType::None));
	}

	// A HORDE CARRIES NONE OF ITS SEVENTEEN, whatever its place, and a last boss's dungeon carries nothing.
	const TArray<FName>& NeverInAHorde = FRules::RowsAHordeNeverHas();
	const UDataTable* EveryRow = UCataclysmDungeonModifierTable::LoadDungeonModifierTable();
	if (!TestNotNull(TEXT("set-up: the modifiers' table"), EveryRow))
	{
		return false;
	}
	for (const FName& Row : NeverInAHorde)
	{
		TestTrue(FString::Printf(TEXT("%s, never in a Horde, is a row of the table"), *Row.ToString()),
				 EveryRow->GetRowMap().Contains(Row));
	}
	for (const bool bHorde : {true, false})
	{
		for (const ECataclysmDungeonPlace Place : {ECataclysmDungeonPlace::Carved, ECataclysmDungeonPlace::VoidTown, ECataclysmDungeonPlace::WarField,
												   ECataclysmDungeonPlace::LavaIslands, ECataclysmDungeonPlace::DeathVillage})
		{
			int32 Carried = 0;
			int32 Fewest = MAX_int32;
			for (int32 Number = 0; Number < 400; ++Number)
			{
				FCataclysmDungeon Arenas = Run->Dungeons[0];
				Arenas.SubType = bHorde ? ECataclysmDungeonSubType::Horde : ECataclysmDungeonSubType::None;
				Arenas.Type = bHorde ? ECataclysmDungeonType::Basic : ECataclysmDungeonType::Cataclysm;
				Arenas.Place = Place;
				Run->GiveModifiers(Arenas);
				Fewest = FMath::Min(Fewest, Arenas.Modifiers.Num());
				Carried += bHorde ? HowManyOf(Arenas.Modifiers, NeverInAHorde) : Arenas.Modifiers.Num();
			}
			TestEqual(FString::Printf(TEXT("**none of 400 %s dungeons of place %d carries a row that cannot work there**"),
									  bHorde ? TEXT("Horde") : TEXT("Cataclysm"), static_cast<int32>(Place)),
					  Carried, 0);
			if (bHorde)
			{
				TestTrue(TEXT("and every one still carries its number of rows"),
						 Fewest >= FRules::CountFor(8, ECataclysmDungeonSubType::None));
			}
		}
	}

	// WHAT THE GAME MODE DRAWS A FLOOR'S ROWS FROM.
	for (const ECataclysmDungeonPlace Place :
		 {ECataclysmDungeonPlace::VoidTown, ECataclysmDungeonPlace::WarField, ECataclysmDungeonPlace::LavaIslands})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		World->SetGameInstance(NewObject<UCataclysmGameInstance>());
		ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
		FCataclysmOpenDungeon::OpenAPlace(World, Place, {TEXT("2"), TEXT("77")});
		const FCataclysmDungeonIdentity Dungeon = Mode->DungeonIdentity();
		const TArray<FName>& LeftOut = FRules::LeftOutOf(Place);
		if (!TestTrue(TEXT("set-up: the place is walked, with rows to draw from"),
					  Dungeon.Place == Place && Dungeon.ModifierPool.Num() > 0 && Dungeon.EveryBuiltModifier.Num() > 100))
		{
			return false;
		}
		TestEqual(TEXT("**the dungeon opened by the console line carries none**"), HowManyOf(Dungeon.Modifiers, LeftOut), 0);
		TestEqual(TEXT("**nor do its pools**"),
				  HowManyOf(Dungeon.ModifierPool, LeftOut) + HowManyOf(Dungeon.EveryBuiltModifier, LeftOut), 0);
		TestEqual(TEXT("**nor do 600 floors drawn from them**"), DrawnOverManyFloors(Dungeon, LeftOut), 0);
		TestEqual(TEXT("control: Siege Lines may be added on a field and not in a town"),
				  HowManyOf(Dungeon.EveryBuiltModifier, {FName(FEffects::SiegeLinesKey)}),
				  Place == ECataclysmDungeonPlace::WarField ? 1 : 0);
	}

	// A CARVED DUNGEON: caverns leave the five out of what a floor draws, halls do not.
	bool bCaverns = false;
	bool bHalls = false;
	for (int32 Seed = 1; Seed <= 30 && !(bCaverns && bHalls); ++Seed)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			break;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		World->SetGameInstance(NewObject<UCataclysmGameInstance>());
		ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
		FCataclysmOpenDungeon::Open(World, {TEXT("Void"), TEXT("2"), FString::FromInt(Seed)});
		const FCataclysmDungeonIdentity Dungeon = Mode->DungeonIdentity();
		const ECataclysmFloorLayout Layout = FCataclysmDungeonFloorRules::LayoutFor(Dungeon, 1);
		const bool bOfHalls = Layout == ECataclysmFloorLayout::Halls;
		bool& bDone = bOfHalls ? bHalls : bCaverns;
		if (bDone || Dungeon.EveryBuiltModifier.IsEmpty() || (!bOfHalls && Layout != ECataclysmFloorLayout::Caverns))
		{
			continue;
		}
		bDone = true;
		TestEqual(bOfHalls ? TEXT("control: a dungeon of halls may be given all five") : TEXT("**one of caverns none of them**"),
				  HowManyOf(Dungeon.EveryBuiltModifier, Five), bOfHalls ? 5 : 0);
		TestEqual(bOfHalls ? TEXT("control: and 600 floors of halls draw some") : TEXT("**nor do 600 floors of caverns**"),
				  DrawnOverManyFloors(Dungeon, Five) > 0, bOfHalls);
	}
	TestTrue(TEXT("set-up: a dungeon of halls and one of caverns were found"), bCaverns && bHalls);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenGroundHazardsTest,
	"Cataclysm.OpenGroundModifiers.WhatFallsNearThePlayerFallsOnGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmMovement::GroundRound`, which places the hazards of seven rows, asked 1,000 times by a player at an edge: always on
 * ground, though some of the points of the plain draw are not, and never pulled under the player's feet. In halls the answer is
 * the plain draw. Prints "NEAR THE PLAYER".
 */
bool FCataclysmOpenGroundHazardsTest::RunTest(const FString&)
{
	using namespace CataclysmOpenGroundModifiersTest;

	constexpr float Least = 200.0f;
	constexpr float Most = 1000.0f;
	for (const ECataclysmFloorLayout Layout : OpenLayouts)
	{
		const FBrokenGround Break(Layout);
		if (!TestTrue(TEXT("set-up: ground on both sides of a break"), Break.bFound))
		{
			return false;
		}
		const FVector Player = Break.At(Break.Near, 0.0f);
		int32 PlainMisses = 0;
		int32 Misses = 0;
		int32 TooNear = 0;
		for (int32 Number = 0; Number < 1000; ++Number)
		{
			const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
			const float Away = FMath::FRandRange(Least, Most);
			PlainMisses += Break.Floor->HasGroundUnder(Player + FVector(Away * FMath::Cos(Angle), Away * FMath::Sin(Angle), 0.0f))
				? 0 : 1;
			const FVector Where = UCataclysmMovement::GroundRound(Break.World, Player, Least, Most);
			Misses += Break.Floor->HasGroundUnder(Where) ? 0 : 1;
			TooNear += FVector::Dist2D(Where, Player) < Least - 1.0f ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("NEAR THE PLAYER: layout %d, the plain draw misses the ground %d times of 1,000, this one %d, and "
									 "%d are nearer than asked"),
								static_cast<int32>(Layout), PlainMisses, Misses, TooNear));
		TestTrue(TEXT("control: the plain draw misses the ground"), PlainMisses > 100);
		TestEqual(TEXT("**what falls near the player always falls on ground**"), Misses, 0);
		TestTrue(TEXT("**and is not pulled under their feet**"), TooNear <= 5);
	}

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { if (World) { World->DestroyWorld(false); } };
	ACataclysmDungeonFloor* Halls = World ? World->SpawnActor<ACataclysmDungeonFloor>() : nullptr;
	if (!TestNotNull(TEXT("set-up: a floor of halls"), Halls))
	{
		return false;
	}
	Halls->Build(Made(ECataclysmFloorLayout::Halls, 5));
	// BESIDE A WALL, because the arrival's room can be wider than the farthest draw.
	const FCataclysmFloorPlan& Rooms = Halls->GetPlan();
	FIntPoint AtAWall = FIntPoint(-1, -1);
	for (int32 Index = 0; Index < Rooms.Cells.Num() && AtAWall.X < 0; ++Index)
	{
		const FIntPoint Cell = Rooms.CellAt(Index);
		AtAWall = Rooms.IsFloor(Cell) && !Rooms.IsFloor(Cell + FIntPoint(-1, 0)) ? Cell : AtAWall;
	}
	if (!TestTrue(TEXT("set-up: a cell beside a wall"), Rooms.IsFloor(AtAWall)))
	{
		return false;
	}
	const FVector Beside = Halls->WorldOfCell(AtAWall);
	int32 InRock = 0;
	for (int32 Number = 0; Number < 1000; ++Number)
	{
		const FVector Where = UCataclysmMovement::GroundRound(World, Beside, Least, Most);
		const double Cm = FVector::Dist2D(Where, Beside);
		TestTrue(TEXT("in halls it lies as far as asked"), Cm > Least - 1.0 && Cm < Most + 1.0);
		InRock += Rooms.IsFloor(Halls->CellOfWorld(Where)) ? 0 : 1;
	}
	AddInfo(FString::Printf(TEXT("IN HALLS: %d of 1,000 places round a cell beside a wall lie in rock"), InRock));
	TestTrue(TEXT("control: and in halls it still falls in rock at times, as before"), InRock > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenGroundWallsTest,
	"Cataclysm.OpenGroundModifiers.AnEdgeIsNoWallToGrowOnAndHidesNobody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * On 20 towns and 20 fields a vein's cell has something solid beside it, and there are enough of them; across a trench or a depth
 * one cell sees the other, and through what stands there it does not. The hidden chamber beside a town is not drawn until
 * `ShowHiddenChamber`, and beside halls it is. Prints "WALLS".
 */
bool FCataclysmOpenGroundWallsTest::RunTest(const FString&)
{
	using namespace CataclysmOpenGroundModifiersTest;
	using FMode = ACataclysmDungeonGameMode;

	for (const ECataclysmFloorLayout Layout : OpenLayouts)
	{
		int32 Fewest = MAX_int32;
		int32 AtAnEdgeOnly = 0;
		int32 SeenAcross = 0;
		int32 HiddenBehind = 0;
		for (int32 Seed = 1; Seed <= 20; ++Seed)
		{
			const FCataclysmFloorPlan Plan = Made(Layout, Seed);
			int32 Places = 0;
			for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
			{
				const FIntPoint Cell = Plan.CellAt(Index);
				if (!Plan.IsFloor(Cell))
				{
					continue;
				}
				bool bSolid = false;
				bool bAnyEdge = false;
				for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
				{
					bSolid |= Plan.HasASolidOn(Cell + Step);
					bAnyEdge |= Deep(Plan, Cell + Step);
					if (!Plan.IsFloor(Cell + Step * 2) || Plan.IsFloor(Cell + Step))
					{
						continue;
					}
					const bool bSees = FMode::CellSeesCell(Plan, Cell, Cell + Step * 2);
					if (Deep(Plan, Cell + Step))
					{
						++SeenAcross;
						TestTrue(TEXT("**over the depth one sees the other side**"), bSees);
					}
					else
					{
						++HiddenBehind;
						TestFalse(TEXT("**through what stands there one does not**"), bSees);
					}
				}
				TestEqual(TEXT("**a vein grows only beside something solid**"), FMode::InfestedVeinsCellIsBesideAWall(Plan, Cell), bSolid);
				Places += bSolid ? 1 : 0;
				AtAnEdgeOnly += bAnyEdge && !bSolid ? 1 : 0;
			}
			Fewest = FMath::Min(Fewest, Places);
		}
		AddInfo(FString::Printf(TEXT("WALLS: layout %d, at least %d cells beside something solid, %d at an edge alone, %d pairs of "
									 "cells across a depth, %d across a thing"),
								static_cast<int32>(Layout), Fewest, AtAnEdgeOnly, SeenAcross, HiddenBehind));
		TestTrue(TEXT("with room for every vein and statue"), Fewest >= 60);
		TestTrue(TEXT("control: some cells lie at an edge alone, and some pairs across a depth and a thing"),
				 AtAnEdgeOnly > 0 && SeenAcross > 0 && HiddenBehind > 0);
	}

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { if (World) { World->DestroyWorld(false); } };
	ACataclysmDungeonFloor* Floor = World ? World->SpawnActor<ACataclysmDungeonFloor>() : nullptr;
	if (!TestNotNull(TEXT("set-up: a floor"), Floor))
	{
		return false;
	}
	for (const ECataclysmFloorLayout Layout :
		 {ECataclysmFloorLayout::VoidTown, ECataclysmFloorLayout::WarField, ECataclysmFloorLayout::LavaIslands,
		  ECataclysmFloorLayout::Halls})
	{
		const FCataclysmFloorPlan Plan = Made(Layout, 3);
		Floor->Build(Plan);
		if (!TestTrue(TEXT("set-up: a hidden chamber"),
					  Floor->BuildHiddenChamber(FEffects::RealityChamberOriginFor(Plan.Width, Plan.Height), FEffects::RealityChamberSide)))
		{
			return false;
		}
		TestEqual(TEXT("**a hidden chamber no rock hides is not drawn**"), Floor->HiddenChamberIsShown(),
				  Layout == ECataclysmFloorLayout::Halls);
		TestEqual(TEXT("though its ground is there"), Floor->HiddenChamberGroundBlockCount(), 9);
		Floor->ShowHiddenChamber(true);
		TestTrue(TEXT("and it is drawn once it is shown"), Floor->HiddenChamberIsShown());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenGroundChamberTest,
	"Cataclysm.OpenGroundModifiers.InATownTheHiddenChamberIsSeenOnlyFromInside",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A town whose floor has the chamber, walked: not drawn from the town, drawn once its rift has carried the player in, and not again after. */
bool FCataclysmOpenGroundChamberTest::RunTest(const FString&)
{
	using namespace CataclysmOpenGroundModifiersTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeapingPlayer Player(World, FVector(0.0f, 0.0f, 100.0f));
	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestTrue(TEXT("set-up: a player and a game mode"), Player.IsUsable() && Mode))
	{
		return false;
	}
	Mode->Layout = ECataclysmFloorLayout::VoidTown;
	Mode->StartPlay();
	Mode->DungeonModifiers = {FName(FEffects::RealityRiftsKey)};
	bool bFound = false;
	for (int32 Seed = 1; Seed <= 40 && !bFound; ++Seed)
	{
		Mode->DungeonSeed = Seed;
		bFound = Mode->GoToFloor(2) && Mode->RealityChamberStands();
	}
	if (!TestTrue(TEXT("set-up: a town with a hidden chamber"),
				  bFound && Mode->CurrentFloor->GetPlan().Layout == ECataclysmFloorLayout::VoidTown))
	{
		return false;
	}
	Mode->ClearFloorEnemies();
	const auto Beat = [Mode]() { Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks); };
	const auto Stand = [Mode, &Player](FIntPoint Cell)
	{
		const FVector Where = Mode->CurrentFloor->WorldOfCell(Cell);
		Player.Body->SetActorLocation(FVector(Where.X, Where.Y, Player.Body->GetActorLocation().Z));
	};
	Beat();
	TestFalse(TEXT("**from the town the chamber is not seen**"), Mode->CurrentFloor->HiddenChamberIsShown());
	Stand(Mode->RealityChamberRiftCellNow());
	Beat();
	TestTrue(TEXT("set-up: the rift carried the player in"), Mode->PlayerIsInTheRealityChamber());
	TestTrue(TEXT("**inside it is**"), Mode->CurrentFloor->HiddenChamberIsShown());
	Stand(Mode->CurrentFloor->HiddenChamberCells()[0]);
	Beat();
	Stand(Mode->RealityChamberArrivalCellNow());
	Beat();
	TestFalse(TEXT("set-up: and out again"), Mode->PlayerIsInTheRealityChamber());
	TestFalse(TEXT("**and it is not seen any more**"), Mode->CurrentFloor->HiddenChamberIsShown());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenGroundSiegePlanTest,
	"Cataclysm.OpenGroundModifiers.OnAFieldSiegeLinesCloseTwoWaysOverEveryTrenchAndCutOffNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * 200 fields: at every trench two ways are closed whole and the third is open whole; every cell left is reached from the arrival,
 * and by a body two cells wide too; the great sword's way stays open; each of the three ways is the open one about as often. The
 * walk to the stairs is measured before and after. Prints "SIEGE".
 */
bool FCataclysmOpenGroundSiegePlanTest::RunTest(const FString&)
{
	using namespace CataclysmOpenGroundModifiersTest;

	int32 Trenches = 0;
	int32 KeptAll = 0;
	int32 OpenOnes[3] = {0, 0, 0};
	int32 Swords = 0;
	int32 LongestBefore = 0;
	int32 LongestAfter = 0;
	int64 Before = 0;
	int64 After = 0;
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		FCataclysmFloorPlan Plan = Made(ECataclysmFloorLayout::WarField, Seed, 1 + Seed % 4, Seed % 4 == 0);
		TArray<FIntPoint> Shut;
		TArray<FIntPoint> Gaps;
		FCataclysmFloorSections Strips;
		const int32 Closed = FEffects::SiegeLinesOnAField(Plan, {}, Shut, Gaps, Strips);
		const auto ToTheStairs = [&Plan]()
		{
			return CataclysmFloorDistancesFrom(Plan, Plan.Entrance)[Plan.IndexOf(Plan.Exit)];
		};
		const int32 WasSteps = ToTheStairs();
		Trenches += Plan.Field.Trenches.Num();
		KeptAll += Plan.Field.Trenches.Num() - Closed;
		TestEqual(TEXT("a pair of cells for each open way"), Gaps.Num(), Closed * 2);
		TestEqual(TEXT("and two pairs closed for each"), Shut.Num(), Closed * 4);
		for (const FCataclysmFieldTrench& Trench : Plan.Field.Trenches)
		{
			int32 Whole = 0;
			for (int32 Way = 0; Way < 3; ++Way)
			{
				const FIntPoint First(Trench.X, Trench.Ways[Way]);
				const FIntPoint Second = First + FIntPoint(0, 1);
				const bool bOpen = Gaps.Contains(First) && Gaps.Contains(Second);
				Whole += Shut.Contains(First) && Shut.Contains(Second) ? 1 : 0;
				OpenOnes[Way] += bOpen ? 1 : 0;
				if (Plan.Field.HasSword() && Plan.Field.Sword.Contains(First))
				{
					++Swords;
					TestTrue(TEXT("**the sword's way is never closed**"), bOpen || !Shut.Contains(First));
				}
			}
			TestTrue(TEXT("**two ways are closed whole, or none**"), Whole == 2 || Whole == 0);
		}
		TestEqual(TEXT("the arrival is in the first strip"), Strips.SectionOf(Plan, Plan.Entrance), 0);
		TestEqual(TEXT("the stairs in the last"), Strips.SectionOf(Plan, Plan.Exit), Plan.Field.Trenches.Num());
		TestEqual(TEXT("a trench's cells in none"), Gaps.IsEmpty() ? INDEX_NONE : Strips.SectionOf(Plan, Gaps[0]),
				  static_cast<int32>(INDEX_NONE));

		for (const FIntPoint& Cell : Shut)
		{
			Plan.Cells[Plan.IndexOf(Cell)] = ECataclysmFloorCell::Solid;
		}
		const TArray<int32> Steps = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
		int32 CutOff = 0;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			CutOff += Plan.IsFloor(Plan.CellAt(Index)) && Steps[Index] == INDEX_NONE ? 1 : 0;
		}
		TestEqual(TEXT("**no ground is cut off**"), CutOff, 0);
		TestEqual(TEXT("**nor for a body two cells wide**"), TwoWideCutOff(Plan), 0);
		const int32 NowSteps = ToTheStairs();
		Before += WasSteps;
		After += NowSteps;
		LongestBefore = FMath::Max(LongestBefore, WasSteps);
		LongestAfter = FMath::Max(LongestAfter, NowSteps);
	}
	AddInfo(FString::Printf(TEXT("SIEGE: %d trenches on 200 fields, %d left as they are; open way %d / %d / %d; %d swords; the walk to the "
								 "stairs %.1f cells before and %.1f after, the longest %d and %d"),
							Trenches, KeptAll, OpenOnes[0], OpenOnes[1], OpenOnes[2], Swords, Before / 200.0, After / 200.0,
							LongestBefore, LongestAfter));
	// 61 OF 902 WERE COUNTED: there the ground beside the trench is joined, for a body two cells wide, only over two of the ways.
	TestTrue(TEXT("**at most one trench in ten keeps all three ways**"), KeptAll * 10 <= Trenches);
	TestTrue(TEXT("control: some fields have the sword"), Swords > 0);
	for (const int32 Open : OpenOnes)
	{
		TestTrue(TEXT("each of the three ways is the open one at least once in five"), Open * 5 >= Trenches - KeptAll);
	}
	// CONTROL: halls have no trench.
	TArray<FIntPoint> Shut;
	TArray<FIntPoint> Gaps;
	FCataclysmFloorSections Strips;
	TestEqual(TEXT("control: in halls it closes nothing"),
			  FEffects::SiegeLinesOnAField(Made(ECataclysmFloorLayout::Halls, 5), {}, Shut, Gaps, Strips) + Shut.Num() + Gaps.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenGroundSiegeHeldTest,
	"Cataclysm.OpenGroundModifiers.OnAFieldASquadHoldsTheOpenWayOverEveryTrench",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ten fields walked by the game mode with Siege Lines alone: a pillar on every closed cell, the open ways walkable and nobody
 * standing in one, and behind it the middle of a group on the far side, no farther than two cells; the panel says how many
 * trenches. The same field without the row has every way open. Prints "HELD".
 */
bool FCataclysmOpenGroundSiegeHeldTest::RunTest(const FString&)
{
	using namespace CataclysmOpenGroundModifiersTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeapingPlayer Player(World, FVector(0.0f, 0.0f, 100.0f));
	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestTrue(TEXT("set-up: a player and a game mode"), Player.IsUsable() && Mode))
	{
		return false;
	}
	Mode->Layout = ECataclysmFloorLayout::WarField;
	Mode->DungeonCataclysm = ECataclysmType::War;
	Mode->StartPlay();
	int32 Ways = 0;
	int32 Held = 0;
	for (int32 Seed = 1; Seed <= 10; ++Seed)
	{
		Mode->DungeonSeed = Seed;
		Mode->DungeonModifiers = {FName(FEffects::SiegeLinesKey)};
		if (!TestTrue(TEXT("set-up: a field"),
					  Mode->GoToFloor(2) && Mode->CurrentFloor->GetPlan().Layout == ECataclysmFloorLayout::WarField))
		{
			return false;
		}
		const FCataclysmFloorPlan& Plan = Mode->CurrentFloor->GetPlan();
		const TArray<FIntPoint> Shut = Mode->SiegeLinesBarricadedNow();
		const TArray<FIntPoint>& Gaps = Mode->SiegeLinesGapsNow();
		const TArray<int32>& Groups = Mode->SiegeLinesGroupAtGapNow();
		TestTrue(TEXT("set-up: ways are closed"), Shut.Num() > 0);
		TestEqual(TEXT("**a pillar on every closed cell**"), Mode->SiegeLinePillarsStanding(), Shut.Num());
		TestEqual(TEXT("one group asked for each open way"), Groups.Num() * 2, Gaps.Num());
		for (const FIntPoint& Cell : Shut)
		{
			TestFalse(TEXT("a closed cell is not walked on"), Plan.IsFloor(Cell));
		}
		TSet<FIntPoint> Stands;
		TSet<FIntPoint> Middles;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Creature : Mode->FloorEnemies)
		{
			if (IsValid(Creature))
			{
				Stands.Add(Mode->CurrentFloor->CellOfWorld(Creature->GetActorLocation()));
				Middles.Add(Creature->PackMiddleCell);
			}
		}
		for (int32 Gap = 0; Gap < Groups.Num(); ++Gap)
		{
			++Ways;
			const FIntPoint First = Gaps[Gap * 2];
			TestTrue(TEXT("an open way is walked on, whole"), Plan.IsFloor(First) && Plan.IsFloor(Gaps[Gap * 2 + 1]));
			TestFalse(TEXT("and nobody stands in it"), Stands.Contains(First) || Stands.Contains(Gaps[Gap * 2 + 1]));
			if (Groups[Gap] == INDEX_NONE)
			{
				continue;
			}
			bool bBehind = false;
			for (const FIntPoint& Middle : Middles)
			{
				bBehind |= Middle.X > First.X
					&& FMath::Abs(Middle.X - First.X) + FMath::Abs(Middle.Y - First.Y) <= FEffects::SiegeLinesMostCellsBeyondAGap;
			}
			Held += bBehind ? 1 : 0;
		}
		const TMap<FName, FString> Panel = Mode->LiveCountsForTheFloor();
		const FString* Line = Panel.Find(FName(FEffects::SiegeLinesKey));
		TestEqual(TEXT("the panel names the trenches"), Line ? *Line : FString(),
				  FString::Printf(TEXT("siege lines: %d trenches, each with one way open"), Mode->SiegeLinesBarricadesNow()));

		Mode->DungeonModifiers = {};
		if (!Mode->GoToFloor(2))
		{
			return false;
		}
		for (const FIntPoint& Cell : Shut)
		{
			TestTrue(TEXT("control: without the row the way is open"), Mode->CurrentFloor->GetPlan().IsFloor(Cell));
		}
	}
	AddInfo(FString::Printf(TEXT("HELD: %d of %d open ways have a group behind them"), Held, Ways));
	TestTrue(TEXT("**nine open ways in ten are held**"), Ways > 0 && Held * 10 >= Ways * 9);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
