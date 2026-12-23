// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmPrimaryAttributeSet.h"
#include "Character/CataclysmCorruptedStalkerCharacter.h"
#include "DayClock/CataclysmDayClock.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmHoard.h"
#include "Items/CataclysmMawGear.h"
#include "Player/CataclysmGameInstance.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmMawTestPlayer.h"
#include "Tests/CataclysmTestRun.h"

/**
 * The Maw's passive tree, step 4 of 4 (2026-12-22): "Each dropped piece of Legendary or better gear has a 1.5% chance to be eaten
 * too, and gives permanent attribute points."
 *
 * The roll is set by the test, so that each side of the chance is asked once and not a thousand times.
 */
namespace CataclysmMawGearTest
{
	using namespace CataclysmMawTestPlayer;
	using FPrimary = UCataclysmPrimaryAttributeSet;

	int32 MawGearLying(UWorld* World)
	{
		int32 Found = 0;
		for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
		{
			++Found;
		}
		return Found;
	}

	/** `Count` pieces of exactly this rarity drop, with the Maw's roll at `Roll` of 1. How many reach the floor. */
	int32 MawGearDrops(UWorld* World, ECataclysmRarity Rarity, float Roll, int32 Count = 1)
	{
		const TGuardValue<TOptional<float>> Rolled(UCataclysmMawGear::RollForTests, Roll);
		FRandomStream Stream(41);
		const int32 Before = MawGearLying(World);
		UCataclysmDropSpawner::SpawnDropsFor(World, 0, 0.0f, 0.0f, FVector::ZeroVector, Stream, false, false, Count, 0, 0.0f, Rarity,
											 1.0f, false, 1.0f, Rarity, false, 1, /*RarityTierGiven=*/8);
		return MawGearLying(World) - Before;
	}

	/** What `SpawnDropsFor` answers for one such piece: how many it gave. */
	int32 MawGearGiven(UWorld* World, float Roll)
	{
		const TGuardValue<TOptional<float>> Rolled(UCataclysmMawGear::RollForTests, Roll);
		FRandomStream Stream(41);
		return UCataclysmDropSpawner::SpawnDropsFor(World, 0, 0.0f, 0.0f, FVector::ZeroVector, Stream, false, false, 1, 0, 0.0f,
													ECataclysmRarity::Legendary, 1.0f, false, 1.0f, ECataclysmRarity::Legendary, false, 1,
													/*RarityTierGiven=*/8);
	}

	int32 MawGearPoints(const FSingularityPlayer& Player) { return Player.State->GetEatenAttributePoints().Total(); }
}

CATACLYSM_MAW_TEST(FCataclysmMawGearChanceTest, "Cataclysm.MawGear.ALegendaryOrBetterPieceIsEatenAtOneAndAHalfPercentAndFourWithBothNodes")
{
	using namespace CataclysmMawGearTest;
	CATACLYSM_MAW_PLAYER();
	Player.Take({});
	TestEqual(TEXT("control: a character without the Maw leaves a Legendary piece on the floor whatever the roll"),
			  MawGearDrops(World, ECataclysmRarity::Legendary, 0.0f), 1);

	const auto Check = [&](const TCHAR* What, float Percent)
	{
		TestEqual(FString::Printf(TEXT("**%s: %.2f%%**"), What, Percent), UCataclysmMawGear::ChancePercent(Player.State), Percent, 0.001f);
		TestEqual(TEXT("**a roll just under it eats the piece before it reaches the floor**"),
				  MawGearDrops(World, ECataclysmRarity::Legendary, Percent / 100.0f - 0.0001f), 0);
		TestEqual(TEXT("**and one just over it leaves it**"),
				  MawGearDrops(World, ECataclysmRarity::Legendary, Percent / 100.0f + 0.0001f), 1);
	};
	const TCHAR* const Taste = TEXT("TheMaw_basic_spine_005");
	const TCHAR* const Gold = TEXT("TheMaw_basic_c_a0");
	Player.Take({{MawFervour, 1, 0}});
	Check(TEXT("the starting node"), 1.5f);
	Player.Take({{MawFervour, 1, 0}, {Taste, 1, 0}});
	Check(TEXT("a point in Particular Taste"), 1.6f);
	Player.Take({{MawFervour, 1, 0}, {Gold, 1, 0}});
	Check(TEXT("a point in Taste for Gold"), 1.65f);
	Player.Take({{MawFervour, 1, 0}, {Taste, 10, 0}, {Gold, 10, 0}});
	Check(TEXT("both full"), 4.0f);

	const int32 Before = MawGearPoints(Player);
	TestEqual(TEXT("**nothing below Legendary is eaten whatever the roll**"),
			  MawGearDrops(World, ECataclysmRarity::Masterful, 0.0f, 3), 3);
	TestEqual(TEXT("and it gives no point"), MawGearPoints(Player), Before);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawGearPointsTest, "Cataclysm.MawGear.ARarerPieceGivesMorePointsInOneAttributeAndTheScreenSaysSo")
{
	using namespace CataclysmMawGearTest;
	CATACLYSM_MAW_PLAYER();
	Player.Take({{MawFervour, 1, 0}});
	const TPair<ECataclysmRarity, int32> Rarities[] = {{ECataclysmRarity::Legendary, 1}, {ECataclysmRarity::Mythical, 2},
													   {ECataclysmRarity::Ascendant, 3}, {ECataclysmRarity::Cataclysmic, 4}};
	for (const TPair<ECataclysmRarity, int32>& Each : Rarities)
	{
		const FCataclysmAttributePoints Before = Player.State->GetEatenAttributePoints();
		TestEqual(TEXT("set-up: the piece is eaten"), MawGearDrops(World, Each.Key, 0.0f), 0);
		int32 Raised = 0;
		FString Which;
		for (const FString& Name : FCataclysmAttributePoints::Names())
		{
			const int32 More = Player.State->GetEatenAttributePoints().PointsIn(Name) - Before.PointsIn(Name);
			Raised += More > 0 ? 1 : 0;
			Which = More > 0 ? Name : Which;
			TestTrue(TEXT("no attribute loses a point"), More >= 0);
		}
		TestEqual(FString::Printf(TEXT("**%d points for this rarity**"), Each.Value),
				  Player.State->GetEatenAttributePoints().Total() - Before.Total(), Each.Value);
		TestEqual(TEXT("**all of them in one attribute**"), Raised, 1);
		const FString Line = UCataclysmMawGear::DisplayLine(Player.System);
		TestTrue(FString::Printf(TEXT("**the screen names the piece, the points and the attribute: '%s'**"), *Line),
				 Line.StartsWith(TEXT("Ate ")) && Line.EndsWith(FString::Printf(TEXT(": +%d %s"), Each.Value, *Which)));
		World->TimeSeconds += UCataclysmMawGear::LineSeconds + 0.5f;
		TestTrue(TEXT("and no longer after eight seconds"), UCataclysmMawGear::DisplayLine(Player.System).IsEmpty());
	}

	// AND IT IS A RANDOM ONE: forty Legendary pieces do not all go into one attribute.
	const FCataclysmAttributePoints Before = Player.State->GetEatenAttributePoints();
	TestEqual(TEXT("set-up: forty pieces are eaten"), MawGearDrops(World, ECataclysmRarity::Legendary, 0.0f, 40), 0);
	int32 Raised = 0;
	for (const FString& Name : FCataclysmAttributePoints::Names())
	{
		Raised += Player.State->GetEatenAttributePoints().PointsIn(Name) > Before.PointsIn(Name) ? 1 : 0;
	}
	TestTrue(FString::Printf(TEXT("**forty pieces raise several attributes: %d of eight**"), Raised), Raised >= 2);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawGearCountsTest, "Cataclysm.MawGear.ThePointsStayButCountOnlyWhileTheMawIsTheVoidClass")
{
	using namespace CataclysmMawGearTest;
	CATACLYSM_MAW_PLAYER();
	const auto Ferocity = [&] { return Player.Get(FPrimary::GetFerocityAttribute()); };
	Player.Take({{MawFervour, 1, 0}});
	const float Without = Ferocity();
	const int32 ToSpend = Player.State->AttributePointsUnspent();
	Player.State->EatAttributePoints(TEXT("ferocity"), 7, TEXT("a sword"));
	TestEqual(TEXT("**the character has them at once**"), Ferocity() - Without, 7.0f, 0.01f);
	TestEqual(TEXT("and has no fewer or more points of its own to spend"), Player.State->AttributePointsUnspent(), ToSpend);

	FString Why;
	TestTrue(TEXT("set-up: two points are spent beside them"), Player.State->SpendAttributePoints(TEXT("ferocity"), 2, Why));
	TestEqual(TEXT("**the character sheet says them apart**"), UCataclysmMawGear::SheetText(Player.State, TEXT("ferocity")),
			  FString(TEXT("ferocity 2 + 7 eaten")));
	TestEqual(TEXT("**a reset gives back the two and not the seven**"), Player.State->GiveBackAttributePoints(), 2);
	TestEqual(TEXT("**and leaves the seven where they are**"), Ferocity() - Without, 7.0f, 0.01f);

	Player.Take({{TEXT("Singularity_basic_spine_000"), 1, 0}});
	TestEqual(TEXT("**with another class for Void they do not count**"), Ferocity() - Without, 0.0f, 0.01f);
	TestEqual(TEXT("nor does the sheet name them"), UCataclysmMawGear::SheetText(Player.State, TEXT("ferocity")),
			  FString(TEXT("ferocity 0")));
	TestEqual(TEXT("**but they are kept**"), MawGearPoints(Player), 7);
	Player.Take({{MawFervour, 1, 0}});
	TestEqual(TEXT("**and count again with The Maw**"), Ferocity() - Without, 7.0f, 0.01f);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawGearPlacesTest, "Cataclysm.MawGear.TheHoardAndAStalkersPiecesAreEatenAndWhatIsPutDownIsNot")
{
	using namespace CataclysmMawGearTest;
	CATACLYSM_MAW_PLAYER();
	const auto Hoard = [&](float Roll)
	{
		const TGuardValue<TOptional<float>> Rolled(UCataclysmMawGear::RollForTests, Roll);
		FRandomStream Stream(3037);
		return UCataclysmDropSpawner::SpawnTheHoardFor(World, /*DifficultyTier=*/8, /*Items=*/3, TArray<FCataclysmHoardUpgrade>(),
													   FVector::ZeroVector, Stream).Items;
	};
	Player.Take({{MawFervour, 1, 0}});
	TestEqual(TEXT("control: a high roll leaves the hoard's three pieces"), Hoard(0.9f), 3);
	const int32 Before = MawGearPoints(Player);
	TestEqual(TEXT("**a low one eats all three**"), Hoard(0.0f), 0);
	TestEqual(TEXT("**each at a Cataclysmic piece's four points**"), MawGearPoints(Player) - Before, 12);
	// A PIECE EATEN WAS GIVEN, so whoever asked for one, as the hidden chamber's reward does, gives no other in its place.
	TestEqual(TEXT("control: a piece that lies on the floor counts as one"), MawGearGiven(World, 0.9f), 1);
	TestEqual(TEXT("**and so does one that is eaten**"), MawGearGiven(World, 0.0f), 1);

	// WHAT A CORRUPTED STALKER WORE, on the same draw with and without.
	FCataclysmStalkerEntry Entry;
	for (const FCataclysmStalkerEntry& Each : ACataclysmCorruptedStalkerCharacter::AuthoredEntries())
	{
		Entry = Each.IsAuthored() ? Each : Entry;
	}
	ACataclysmCorruptedStalkerCharacter* Stalker = World->SpawnActor<ACataclysmCorruptedStalkerCharacter>(
		ACataclysmCorruptedStalkerCharacter::StaticClass(), FVector(3000.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	FRandomStream Rolls(6);
	if (!TestNotNull(TEXT("set-up: a Stalker"), Stalker)
		|| !TestTrue(TEXT("set-up: it wears a build of tier 8"), Stalker->WearTheBuild(Entry, 8, Rolls)))
	{
		return false;
	}
	int32 Eatable = 0;
	FRandomStream Same(11);
	const TArray<int32> Dropping = ACataclysmCorruptedStalkerCharacter::WornPiecesThatDrop(Stalker->WornPieces().Num(), Same);
	for (const int32 Index : Dropping)
	{
		const FCataclysmItem& Piece = Stalker->WornPieces()[Index];
		ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
		UCataclysmItemValues::RarityOf(Piece.EnchantmentCount, Piece.Affixes.Num(), Rarity);
		Eatable += UCataclysmMawGear::PointsFor(Rarity) > 0 ? 1 : 0;
	}
	TestTrue(TEXT("set-up: at least one piece that drops is Legendary or better"), Eatable > 0);
	const auto Falls = [&](float Roll)
	{
		const TGuardValue<TOptional<float>> Rolled(UCataclysmMawGear::RollForTests, Roll);
		FRandomStream Stream(11);
		const int32 Lying = MawGearLying(World);
		Stalker->DropWhatItWore(World, FVector::ZeroVector, Stream);
		return MawGearLying(World) - Lying;
	};
	TestEqual(TEXT("control: a high roll leaves all it drops"), Falls(0.9f), Dropping.Num());
	TestEqual(TEXT("**a low one eats those that are Legendary or better**"), Falls(0.0f), Dropping.Num() - Eatable);

	// WHAT IS PUT ON THE FLOOR IS NO DROP: from the bag, or by a saved floor.
	const TGuardValue<TOptional<float>> Rolled(UCataclysmMawGear::RollForTests, 0.0f);
	const int32 Points = MawGearPoints(Player);
	for (const int32 Index : Dropping)
	{
		TestNotNull(TEXT("**a piece put down is there**"), UCataclysmDropSpawner::PutOnTheFloor(
			World, FVector::ZeroVector, Stalker->WornPieces()[Index], NAME_None, 0));
	}
	TestEqual(TEXT("**and feeds nobody**"), MawGearPoints(Player), Points);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawGearSavedFloorTest, "Cataclysm.MawGear.AFloorBuiltAgainFromASaveFeedsNobodyASecondTime")
{
	using namespace CataclysmMawGearTest;
	CATACLYSM_MAW_PLAYER();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten;
	UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();
	World->SetGameInstance(Instance);
	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestNotNull(TEXT("set-up: a dungeon"), Mode))
	{
		return false;
	}
	Mode->StartPlay();
	Player.State->SetCataclysmOrderSeed(24681357);
	Player.State->SetDifficultyTier(8);
	UCataclysmEmpireRun* Run = Instance->BeginACharactersEmpireRun(31, Player.State->GetCataclysmOrderSeed(),
																   ECataclysmSurgeMode::Static, /*LethalityRung=*/0, /*Tier=*/8);
	const FCataclysmCity* Outpost = Run && Run->Map ? Run->Map->Cities.FindByPredicate([](const FCataclysmCity& City)
		{ return City.Tier == ECataclysmCityTier::Outpost && !City.bFallen; }) : nullptr;
	if (!TestNotNull(TEXT("set-up: a city for the dungeon"), Outpost))
	{
		return false;
	}
	// A DUNGEON OF THREE FLOORS WHOSE ONE MODIFIER LAYS TWO PILES OF GEAR ON EACH: Luxury Hoarders.
	Run->AdvanceDay();
	Run->Dungeons.Empty();
	Run->Clock->Timers.Empty();
	FCataclysmDungeon Placed;
	Placed.DungeonId = Run->NextDungeonId++;
	Placed.Type = ECataclysmDungeonType::Basic;
	Placed.SpawnedDay = Run->Day();
	Placed.CityId = Outpost->CityId;
	Placed.CityTier = Outpost->Tier;
	Placed.Floors = 3;
	Placed.WalkDays = 3.0f;
	Placed.ResolveDays = 100.0f;
	Placed.Modifiers = {FName(UCataclysmDungeonModifierEffects::LuxuryHoardersKey)};
	Run->Dungeons.Add(Placed);
	if (!TestTrue(TEXT("set-up: its clock runs"), Run->Clock->AddDungeon(Placed.DungeonId, Placed.Floors)
				&& Run->Clock->SetResolveDays(Placed.DungeonId, Placed.ResolveDays)))
	{
		return false;
	}

	// SO MUCH MORE LOOT OF SO MUCH BETTER A RARITY that the first floor holds some piece the Maw can eat, whatever the seed.
	Player.Take({{MawFervour, 1, 0}});
	const auto MuchLoot = [&Player]
	{
		Player.Set(NodeCombat::GetMagicFindAttribute(), 1000.0f);
		Player.Set(NodeCombat::GetLootQuantityAttribute(), 1000.0f);
	};
	MuchLoot();
	const TGuardValue<TOptional<float>> Rolled(UCataclysmMawGear::RollForTests, 0.0f);
	if (!TestTrue(TEXT("set-up: the dungeon is entered"), Mode->EnterEmpireDungeon(Placed.DungeonId))
		|| !TestEqual(TEXT("set-up: two piles are laid"), Mode->LuxuryHoardsNow().Num(), 2))
	{
		return false;
	}
	const int32 Eaten = MawGearPoints(Player);
	const int32 Lying = MawGearLying(World);
	TestTrue(TEXT("control: pieces of a floor entered for the first time are eaten"), Eaten > 0);

	const FCataclysmSavedWalk Walk = Mode->WalkStateNow();
	Mode->LeaveEmpireDungeon();
	const int32 Kept = MawGearPoints(Player);
	MuchLoot();
	if (!TestTrue(TEXT("set-up: and the walk is taken up again on that floor"),
				  Mode->ResumeEmpireDungeon(Placed.DungeonId, 1, false, 0, &Walk))
		|| !TestEqual(TEXT("set-up: with its two piles"), Mode->LuxuryHoardsNow().Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("**a floor built again from a save feeds nobody**"), MawGearPoints(Player), Kept);
	TestTrue(TEXT("**what would have been eaten lies there**"), MawGearLying(World) > Lying);
	TestFalse(TEXT("and only while it is built"), Mode->IsBuildingASavedFloor());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
