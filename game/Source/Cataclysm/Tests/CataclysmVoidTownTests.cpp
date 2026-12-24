// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Dungeon/CataclysmTownGround.h"
#include "Dungeon/CataclysmTownPlan.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Items/CataclysmDroppedItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The Void's town, step 1 of 4: a floor over a depth (`docs/DECISIONS.md`, 2026-12-23). The plan over 200 seeds, what is
 * put up from it, the edge that stops bodies and lets shots and leaps over, and the console line `Cataclysm.VoidTown`.
 *
 * WHAT THESE CANNOT SAY. The harness draws nothing, so whether a town reads as one is for a picture and for the owner's
 * walk. That a character can walk one from end to end on the navigation mesh is the editor module's
 * `Cataclysm.DungeonFloor.ACharacterCanPathFromTheArrivalPointToTheStairs`, which asks every layout.
 */
namespace CataclysmVoidTownTest
{
	FCataclysmFloorPlan Town(int32 Seed, int32 FloorNumber = 1, bool bBossRoom = false)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.FloorNumber = FloorNumber;
		Request.Layout = ECataclysmFloorLayout::VoidTown;
		Request.bBossRoom = bBossRoom;
		Request.bExitAlongTheWalk = true;
		return FCataclysmFloorGenerator::Generate(Request);
	}

	/** Whether the cell and the eight round it are all walked on: a circle of 12 m. */
	bool HasRoomForAFight(const FCataclysmFloorPlan& Plan, FIntPoint Cell)
	{
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			for (int32 X = -1; X <= 1; ++X)
			{
				if (!Plan.IsFloor(Cell + FIntPoint(X, Y)))
				{
					return false;
				}
			}
		}
		return true;
	}

	/** Whether a body two cells wide can stand with its corner here. */
	bool TwoWideAt(const FCataclysmFloorPlan& Plan, FIntPoint Cell)
	{
		return Plan.IsFloor(Cell) && Plan.IsFloor(Cell + FIntPoint(1, 0)) && Plan.IsFloor(Cell + FIntPoint(0, 1))
			&& Plan.IsFloor(Cell + FIntPoint(1, 1));
	}

	/** How many of the places where a body two cells wide can stand it cannot walk to from the first of them. */
	int32 TwoWideCutOff(const FCataclysmFloorPlan& Plan)
	{
		TSet<FIntPoint> All;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			if (TwoWideAt(Plan, Plan.CellAt(Index)))
			{
				All.Add(Plan.CellAt(Index));
			}
		}
		if (All.IsEmpty())
		{
			return 1;
		}
		TArray<FIntPoint> Open = {*All.CreateConstIterator()};
		TSet<FIntPoint> Reached(Open);
		while (!Open.IsEmpty())
		{
			const FIntPoint Here = Open.Pop();
			for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				if (All.Contains(Here + Step) && !Reached.Contains(Here + Step))
				{
					Reached.Add(Here + Step);
					Open.Add(Here + Step);
				}
			}
		}
		return All.Num() - Reached.Num();
	}

	/** Whether two blocks share a street for two cells or more. */
	bool SideBySide(const FIntRect& A, const FIntRect& B)
	{
		const int32 GapX = FMath::Max(A.Min.X, B.Min.X) - FMath::Min(A.Max.X, B.Max.X);
		const int32 GapY = FMath::Max(A.Min.Y, B.Min.Y) - FMath::Min(A.Max.Y, B.Max.Y);
		return (GapX <= 4 && GapY <= -2) || (GapY <= 4 && GapX <= -2);
	}

	/** A town built in a world, and a break in its ground: walked ground, one to three cells of depth, walked ground. */
	struct FBrokenGround
	{
		UWorld* World = nullptr;
		ACataclysmDungeonFloor* Floor = nullptr;
		FIntPoint Near = FIntPoint(-1, -1);
		FIntPoint Over = FIntPoint(-1, -1);
		FIntPoint Far = FIntPoint(-1, -1);
		bool bFound = false;

		FBrokenGround()
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			Floor = World ? World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator) : nullptr;
			for (int32 Seed = 1; Floor && Seed <= 40 && !bFound; ++Seed)
			{
				const FCataclysmFloorPlan Plan = Town(Seed);
				Find(Plan);
				if (bFound)
				{
					Floor->Build(Plan);
				}
			}
		}

		~FBrokenGround()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}

		/** The cell and the one on each side of it across the line, so a body's width has room. */
		static bool Wide(const FCataclysmFloorPlan& Plan, FIntPoint Cell, FIntPoint Across)
		{
			return Plan.IsFloor(Cell) && Plan.IsFloor(Cell + Across) && Plan.IsFloor(Cell - Across);
		}

		static bool Deep(const FCataclysmFloorPlan& Plan, FIntPoint Cell)
		{
			const int32 Index = Plan.IndexOf(Cell);
			return Index != INDEX_NONE && Plan.Town.Cells[Index] == ECataclysmTownCell::Depth;
		}

		void Find(const FCataclysmFloorPlan& Plan)
		{
			for (int32 Index = 0; Index < Plan.Cells.Num() && !bFound; ++Index)
			{
				const FIntPoint Cell = Plan.CellAt(Index);
				for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(0, 1)})
				{
					const FIntPoint Across(Step.Y, Step.X);
					// NO WALKED GROUND BESIDE THE FIRST CELL OF DEPTH: it would be as near to its middle as the ground before
					// it, and a leap aimed there would rightly go to it.
					if (bFound || !Wide(Plan, Cell, Across) || !Deep(Plan, Cell + Step) || !Deep(Plan, Cell + Step * 2)
						|| Plan.IsFloor(Cell + Step + Across) || Plan.IsFloor(Cell + Step - Across)
						|| !Wide(Plan, Cell + Step * 3, Across))
					{
						continue;
					}
					Near = Cell;
					Over = Cell + Step;
					Far = Cell + Step * 3;
					bFound = true;
				}
			}
		}

		/** The middle of a cell, `Height` above the ground. */
		FVector At(FIntPoint Cell, float Height) const
		{
			return Floor->WorldOfCell(Cell) + FVector(0.0f, 0.0f, Height);
		}

		/** Puts a character on a cell and gives where it stands. */
		FVector Stand(ACharacter* Who, FIntPoint Cell) const
		{
			// 2 CM CLEAR OF THE GROUND, so no sweep begins inside it.
			const FVector Place = At(Cell, Who->GetSimpleCollisionHalfHeight() + 2.0f);
			Who->SetActorLocation(Place, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
			return Place;
		}
	};

	/**
	 * A player with the game's own controller, 1,000 mana, and a leap of 10 m that costs mana and has a cooldown. The
	 * player state is the controller's, as in the game: without that the skill finds no cursor.
	 */
	struct FLeapingPlayer
	{
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Body = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmMovementSkill* Leap = nullptr;

		FLeapingPlayer(UWorld* World, const FVector& Place)
		{
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			FActorSpawnParameters Owned;
			Owned.Owner = Controller;
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>(Owned);
			Body = World->SpawnActor<ACataclysmPlayerCharacter>(Place, FRotator::ZeroRotator);
			if (!Controller || !State || !Body)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Body);
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System)
			{
				return;
			}
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Movement, /*Level=*/1, Body);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			Leap = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Leap)
			{
				Leap->SkillName = TEXT("A leap");
				Leap->Params = UCataclysmSkillShapes::ParseParams(TEXT("Mode=Leap; Range=10; Radius=3"));
				Leap->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Slot.Movement"));
				Leap->ManaCostOverride = 40.0f;
				Leap->CooldownOverride = 4.0f;
			}
		}

		bool IsUsable() const { return Leap && Body->GetController() == Controller; }
		float Mana() const { return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute()); }
		bool IsOnCooldown() const
		{
			return System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Movement));
		}

		/** The movement key pressed with the cursor at `Point`. */
		void PressAt(const FVector& Point) const
		{
			Controller->PointCursorForTest(nullptr, Point);
			System->TryActivateAbility(Leap->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}
	};

	bool IsSolid(const FCataclysmFloorPlan& Plan, FIntPoint Cell)
	{
		return Plan.IndexOf(Cell) != INDEX_NONE && !Plan.IsFloor(Cell) && !FBrokenGround::Deep(Plan, Cell);
	}

	/** The longest unbroken part of the straight line between two places that lies in solid cells, in cm. */
	int32 SolidCmBetween(const ACataclysmDungeonFloor& Floor, const FVector& From, const FVector& To)
	{
		const int32 Steps = FMath::Max(1, FMath::CeilToInt32(FVector::Dist2D(From, To)));
		int32 Longest = 0;
		int32 Running = 0;
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const FIntPoint Cell = Floor.CellOfWorld(FMath::Lerp(From, To, static_cast<double>(Step) / Steps));
			Running = IsSolid(Floor.GetPlan(), Cell) ? Running + 1 : 0;
			Longest = FMath::Max(Longest, Running);
		}
		return Longest;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownPlanTest,
	"Cataclysm.VoidTown.TwoHundredSeedsGiveTownsThatKeepEveryRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The rules of the plan over 200 seeds, one floor in four with a boss room: every walked cell reached from the arrival,
 * no passage under two cells, the stairs inside the chapel, no two places of one kind side by side, at least ten places on
 * a ridge and twelve on the others, 600 cells or more, at most 420 m to the stairs, no corner farther than 75 cells from
 * the opposite one, and room for twenty groups. Over the 200, the middle town has 920 to 1,020 walked cells. Prints
 * "TOWNS".
 */
bool FCataclysmVoidTownPlanTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	constexpr int32 Seeds = 200;
	TArray<int32> Cells;
	TArray<int32> Walks;
	TArray<int32> Places;
	int32 ByOutline[static_cast<int32>(ECataclysmTownOutline::Count)] = {};
	for (int32 Seed = 1; Seed <= Seeds; ++Seed)
	{
		const FCataclysmFloorPlan Plan = Town(Seed, 1, Seed % 4 == 0);
		const FString Which = FString::Printf(TEXT("town %d"), Seed);
		if (!TestTrue(Which + TEXT(" is made"), Plan.IsBuilt() && !Plan.Town.IsEmpty()))
		{
			return false;
		}
		const TArray<int32> Distance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
		int32 Unreached = 0;
		int32 Narrow = 0;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell))
			{
				continue;
			}
			Unreached += Distance[Index] == INDEX_NONE ? 1 : 0;
			Narrow += TwoWideAt(Plan, Cell) || TwoWideAt(Plan, Cell - FIntPoint(1, 0))
				|| TwoWideAt(Plan, Cell - FIntPoint(0, 1)) || TwoWideAt(Plan, Cell - FIntPoint(1, 1)) ? 0 : 1;
		}
		int32 Alike = 0;
		for (int32 A = 0; A < Plan.Town.Blocks.Num(); ++A)
		{
			for (int32 B = 0; B < A; ++B)
			{
				Alike += Plan.Town.Blocks[A].Kind == Plan.Town.Blocks[B].Kind
					&& SideBySide(Plan.Town.Blocks[A].Rect, Plan.Town.Blocks[B].Rect) ? 1 : 0;
			}
		}
		TArray<FIntPoint> Sites;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			const bool bFar = !Sites.ContainsByPredicate([&Cell](const FIntPoint& Other)
				{ return FMath::Abs(Other.X - Cell.X) + FMath::Abs(Other.Y - Cell.Y) < 4; });
			if (bFar && Distance[Index] >= FCataclysmFloorPopulator::LeastCellsFromEntrance && HasRoomForAFight(Plan, Cell)
				&& !Plan.IsInBossRoomOrItsWall(Cell))
			{
				Sites.Add(Cell);
			}
		}
		const int32 Walk = Distance[Plan.IndexOf(Plan.Exit)];
		TestEqual(Which + TEXT(": walked cells not reached from the arrival"), Unreached, 0);
		TestEqual(Which + TEXT(": walked cells in no square of two by two"), Narrow, 0);
		TestEqual(Which + TEXT(": places cut off by a passage under two cells"), TwoWideCutOff(Plan), 0);
		TestTrue(Which + TEXT(": the stairs are inside the chapel"), Plan.Town.ChapelRoom.Contains(Plan.Exit));
		TestEqual(Which + TEXT(": places of one kind side by side"), Alike, 0);
		TestTrue(Which + TEXT(": enough places"),
				 Plan.Town.PlacesReached() >= (Plan.Town.Outline == ECataclysmTownOutline::Ridge ? 10 : 12));
		TestTrue(Which + TEXT(": 600 walked cells or more"), Plan.FloorCount() >= 600);
		TestTrue(Which + FString::Printf(TEXT(": at most 420 m to the stairs (%d cells)"), Walk), Walk > 0 && Walk <= 105);
		TestTrue(Which + TEXT(": 75 cells or fewer from corner to corner"),
				 Plan.Width * Plan.Width + Plan.Height * Plan.Height <= 75 * 75);
		TestTrue(Which + FString::Printf(TEXT(": room for twenty groups (%d)"), Sites.Num()), Sites.Num() >= 20);
		Cells.Add(Plan.FloorCount());
		Walks.Add(Walk * 4);
		Places.Add(Plan.Town.PlacesReached());
		++ByOutline[static_cast<int32>(Plan.Town.Outline)];
		if (HasAnyErrors())
		{
			return false;
		}
	}
	Cells.Sort();
	Walks.Sort();
	Places.Sort();
	AddInfo(FString::Printf(TEXT("TOWNS: %d seeds; walked cells %d, middle %d, %d; to the stairs %d m, middle %d, %d; places "
								 "%d, middle %d, %d; whole %d, torn %d, round a hole %d, ridge %d"),
							Seeds, Cells[0], Cells[Seeds / 2], Cells.Last(), Walks[0], Walks[Seeds / 2], Walks.Last(),
							Places[0], Places[Seeds / 2], Places.Last(), ByOutline[0], ByOutline[1], ByOutline[2],
							ByOutline[3]));
	TestTrue(TEXT("**the middle town has 920 to 1,020 walked cells**"),
			 Cells[Seeds / 2] >= 920 && Cells[Seeds / 2] <= 1020);
	for (const int32 Count : ByOutline)
	{
		TestTrue(TEXT("each of the four outlines is among them"), Count > 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownFollowingFloorsTest,
	"Cataclysm.VoidTown.TwoFollowingFloorsNeverHaveTheSameOutline",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Thirty dungeons, ten floors down each: the outline of a floor is not the one above it, and the floor is as told. */
bool FCataclysmVoidTownFollowingFloorsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	int32 Same = 0;
	int32 NotAsTold = 0;
	for (int32 Seed = 1; Seed <= 30; ++Seed)
	{
		for (int32 Floor = 1; Floor <= 10; ++Floor)
		{
			const ECataclysmTownOutline Here = FCataclysmTownMaker::OutlineOf(Seed, Floor);
			Same += Here == FCataclysmTownMaker::OutlineOf(Seed, Floor + 1) ? 1 : 0;
			// THE FIRST TWO FLOORS ARE MADE, so the rule asked above is the one the floors are made by.
			NotAsTold += Floor <= 2 && Town(Seed, Floor).Town.Outline != Here ? 1 : 0;
		}
	}
	TestEqual(TEXT("**two following floors with the same outline**"), Same, 0);
	TestEqual(TEXT("floors made with another outline than the rule's"), NotAsTold, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownGroupsTest,
	"Cataclysm.VoidTown.ABigGroupHasAFreeCircleAndAStreetHoldsThreeAtMost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Sixty towns with the Void's creatures: no group whose middle has no free circle of 12 m has more than three creatures
 * and the one that may join it, and the towns hold what their area asks for as today's floors do. THE CONTROL: some group
 * of more than four stands in each town, so the rule is not kept by placing none.
 */
bool FCataclysmVoidTownGroupsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	int32 TooManyInAStreet = 0;
	int32 TownsWithNoBigGroup = 0;
	int32 Wanted = 0;
	int32 Placed = 0;
	int32 InTheChapel = 0;
	float Worst = 1.0f;
	FCataclysmFloorBrief Brief;
	Brief.Cataclysm = ECataclysmType::Void;
	for (int32 Seed = 1; Seed <= 60; ++Seed)
	{
		const FCataclysmFloorPlan Plan = Town(Seed, 1, /*bBossRoom=*/true);
		const FCataclysmFloorPopulation People = FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief);
		TArray<int32> InGroup;
		InGroup.SetNumZeroed(People.PackSites.Num());
		for (const FCataclysmEnemyPlacement& Enemy : People.Enemies)
		{
			if (InGroup.IsValidIndex(Enemy.Pack))
			{
				++InGroup[Enemy.Pack];
			}
			InTheChapel += Plan.IsInBossRoomOrItsWall(Enemy.Cell) ? 1 : 0;
		}
		bool bABigGroup = false;
		for (int32 Group = 0; Group < InGroup.Num(); ++Group)
		{
			bABigGroup |= InGroup[Group] > 4;
			TooManyInAStreet += InGroup[Group] > 4 && !HasRoomForAFight(Plan, People.PackSites[Group]) ? 1 : 0;
		}
		TownsWithNoBigGroup += bABigGroup ? 0 : 1;
		Wanted += People.Wanted;
		Placed += People.Enemies.Num();
		Worst = FMath::Min(Worst, static_cast<float>(People.Enemies.Num()) / FMath::Max(1, People.Wanted));
	}
	AddInfo(FString::Printf(TEXT("TOWN GROUPS: 60 towns, wanted %d, placed %d, the emptiest %.2f of its number; %d with no "
								 "group of more than four"),
							Wanted, Placed, Worst, TownsWithNoBigGroup));
	TestEqual(TEXT("**groups of more than four where there is no free circle**"), TooManyInAStreet, 0);
	TestTrue(TEXT("control: most towns have a group of more than four"), TownsWithNoBigGroup <= 6);
	TestEqual(TEXT("nothing waits in a chapel kept for a boss"), InTheChapel, 0);
	TestTrue(TEXT("**the emptiest holds three quarters of its number**"), Worst >= 0.75f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownPiecesTest,
	"Cataclysm.VoidTown.ItsPiecesStandOnlyOnATownsFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A floor actor built as a town, as another town, and as Halls. The town's actor is there for the two towns, the same one,
 * and gone for the Halls; its edge has a piece for every side and corner where walked ground ends; nothing of it may move
 * or is told to the navigation but what stops a body; the floor's own ground is hidden in a town and drawn in the Halls;
 * and a thing with walked ground straight behind it, as the camera sees it, is low. Prints "TOWN PIECES".
 */
bool FCataclysmVoidTownPiecesTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmDungeonFloor* Floor =
		World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a floor"), Floor))
	{
		return false;
	}
	const auto TownActors = [World]()
	{
		int32 Found = 0;
		for (TActorIterator<ACataclysmTownGround> It(World); It; ++It)
		{
			Found += IsValid(*It) ? 1 : 0;
		}
		return Found;
	};

	const FCataclysmFloorPlan First = Town(1);
	if (!TestTrue(TEXT("a town is built"), Floor->Build(First) && Floor->TownGround() != nullptr))
	{
		return false;
	}
	ACataclysmTownGround* Pieces = Floor->TownGround();
	// THE SAME CELLS AS ANOTHER LAYOUT need this many pieces of wall.
	FCataclysmFloorPlan AsHalls = First;
	AsHalls.Layout = ECataclysmFloorLayout::Halls;
	TestEqual(TEXT("**its edge has a piece for every side and corner where walked ground ends**"),
			  Pieces->Edge->GetInstanceCount(), ACataclysmDungeonFloor::WallPiecesFor(AsHalls));
	TestEqual(TEXT("and there is no wall of the floor's own"), Floor->WallBlockCount(), 0);
	TestFalse(TEXT("the floor's own ground is not drawn"), Floor->Ground->IsVisible());
	TestEqual(TEXT("and is still there to walk on, a block a cell"), Floor->GroundBlockCount(), First.FloorCount());
	TestFalse(TEXT("the aiming surface is not told to the navigation"), Pieces->AimSurface->CanEverAffectNavigation());
	int32 MayMove = 0;
	TInlineComponentArray<UPrimitiveComponent*> Parts(Pieces);
	for (const UPrimitiveComponent* Part : Parts)
	{
		MayMove += Part->Mobility == EComponentMobility::Static ? 0 : 1;
	}
	TestEqual(TEXT("**none of its pieces may move**"), MayMove, 0);
	int32 HighBefore = 0;
	for (const FCataclysmTownSolid& Solid : ACataclysmTownGround::SolidsOf(First))
	{
		// THE CAMERA LOOKS ALONG PLUS X AND DOWN, and the floor's middle is the world's.
		const FVector Behind =
			Solid.Foot + FVector(Solid.Size.X * 0.5f + FCataclysmFloorGenerator::CellSizeCm * 0.5f, 0.0f, 0.0f);
		HighBefore += Solid.Size.Z > ACataclysmTownGround::LowCm + 1.0f && First.IsFloor(Floor->CellOfWorld(Behind)) ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("TOWN PIECES: %d of the edge, %d solid, %lld triangles, %d high things with walked ground "
								 "behind them"),
							Pieces->Edge->GetInstanceCount(), Pieces->Solids->GetInstanceCount(), Pieces->TriangleCount(),
							HighBefore));
	TestEqual(TEXT("**high things with walked ground straight behind them**"), HighBefore, 0);

	const FCataclysmFloorPlan Second = Town(2);
	Floor->Build(Second);
	TestTrue(TEXT("a following town keeps the actor and its models"), Floor->TownGround() == Pieces);
	FCataclysmFloorPlan SecondAsHalls = Second;
	SecondAsHalls.Layout = ECataclysmFloorLayout::Halls;
	TestEqual(TEXT("with its own edge and nothing of the first"), Pieces->Edge->GetInstanceCount(),
			  ACataclysmDungeonFloor::WallPiecesFor(SecondAsHalls));

	FCataclysmFloorRequest Request;
	Request.DungeonSeed = 3;
	Request.FloorNumber = 1;
	Request.Layout = ECataclysmFloorLayout::Halls;
	Floor->Build(FCataclysmFloorGenerator::Generate(Request));
	TestNull(TEXT("**Halls have no town**"), Floor->TownGround());
	TestEqual(TEXT("and none is left in the world"), TownActors(), 0);
	TestTrue(TEXT("their ground is drawn"), Floor->Ground->IsVisible());
	TestTrue(TEXT("and their walls stand"), Floor->WallBlockCount() > 0);
	TestNull(TEXT("and the world has no floor with a depth"), ACataclysmDungeonFloor::FindTown(World));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownEdgeTest,
	"Cataclysm.VoidTown.TheEdgeStopsAWalkAndAPushAndLetsAShotAndALeapOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Across a break two cells wide, for the player's character and for a creature: the move a dash, a push, a pull and a drag
 * all make stops at the edge with the body on ground; the same distance as a leap lands on the ground beyond; a leap aimed
 * at the depth lands on ground; and a leap whose reach holds no ground but where its user stands is not one. A line drawn
 * as a shot flies crosses the break, and the cursor over the depth finds a place at the ground's height. Prints "EDGE".
 */
bool FCataclysmVoidTownEdgeTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	const FBrokenGround Break;
	if (!TestTrue(TEXT("set-up: a town with ground on both sides of two cells of depth"), Break.bFound))
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = Break.World->SpawnActor<ACataclysmPlayerCharacter>(
		Break.At(Break.Near, 100.0f), FRotator::ZeroRotator);
	ACataclysmEnemyCharacter* Creature = Break.World->SpawnActor<ACataclysmEnemyCharacter>(
		Break.At(Break.Far, 100.0f), FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: a player and a creature"), Player && Creature))
	{
		return false;
	}
	ACharacter* const Both[] = {Player, Creature};
	for (ACharacter* Who : Both)
	{
		// THE OTHER OUT OF THE WAY, so nothing but the edge can stop the move.
		ACharacter* Other = Who == Player ? static_cast<ACharacter*>(Creature) : Player;
		Other->SetActorLocation(Break.Floor->EntranceWorld() + FVector(0.0f, 0.0f, 200.0f), false, nullptr,
								ETeleportType::TeleportPhysics);
		const TCHAR* Name = Who == Player ? TEXT("the player") : TEXT("a creature");
		const float Radius = UCataclysmTargeting::BodyRadiusOf(Who);

		const FVector From = Break.Stand(Who, Break.Near);
		const FVector Across = Break.At(Break.Far, From.Z - Break.Floor->GetActorLocation().Z) - From;
		const bool bStopped = UCataclysmMovement::MoveWithoutSticking(Who, Across);
		const FVector Walked = Who->GetActorLocation();
		TestTrue(FString::Printf(TEXT("**%s, moved over the ground, is stopped**"), Name), bStopped);
		TestTrue(FString::Printf(TEXT("**and its whole body is on ground**, %s"), *Walked.ToCompactString()),
				 Break.Floor->HasTownGroundUnder(Walked, Radius - 5.0f));
		TestTrue(TEXT("after going as far as the edge"), FVector::Dist2D(From, Walked) > 50.0f);

		Break.Stand(Who, Break.Near);
		UCataclysmMovement::LeapWithoutSticking(Who, Across);
		const FVector Leapt = Who->GetActorLocation();
		TestTrue(FString::Printf(TEXT("**the same distance as a leap takes %s to the ground beyond** (%.1f cm short)"), Name,
								 FVector::Dist2D(Leapt, From + Across)),
				 FVector::Dist2D(Leapt, From + Across) < 5.0f);

		Break.Stand(Who, Break.Near);
		UCataclysmMovement::LeapWithoutSticking(Who, Break.At(Break.Over, 0.0f) - Break.At(Break.Near, 0.0f));
		TestTrue(FString::Printf(TEXT("**a leap of %s that ends over the depth ends on ground**"), Name),
				 Break.Floor->HasTownGroundUnder(Who->GetActorLocation(), Radius));

		Break.Stand(Who, Break.Near);
		Who->SetActorLocation(Break.At(Break.Over, From.Z), false, nullptr, ETeleportType::TeleportPhysics);
		UCataclysmMovement::NoteRelocatedInstantly(Who, From);
		TestTrue(FString::Printf(TEXT("**%s put over the depth by any other move is brought to ground**"), Name),
				 Break.Floor->HasTownGroundUnder(Who->GetActorLocation(), Radius));
	}

	// THE LANDING ASKED BEFORE A SKILL IS PAID FOR. The user stands as near the edge as a body can.
	const FVector Middle = Break.Stand(Player, Break.Near);
	UCataclysmMovement::MoveWithoutSticking(Player, Break.At(Break.Far, 0.0f) - Break.At(Break.Near, 0.0f));
	const FVector AtTheEdge = Player->GetActorLocation();
	FVector Lands = Break.At(Break.Over, AtTheEdge.Z);
	TestFalse(TEXT("**with no ground in reach but its own, a leap does not happen**"),
			  UCataclysmMovement::LandingInReach(Player, AtTheEdge, 20.0f, Lands));
	Lands = Break.At(Break.Far, AtTheEdge.Z);
	const FVector Asked = Lands;
	TestTrue(TEXT("aimed at ground it lands where it was aimed"),
			 UCataclysmMovement::LandingInReach(Player, AtTheEdge, 2000.0f, Lands) && Lands.Equals(Asked, 0.1));
	Lands = Break.At(Break.Over + (Break.Over - Break.Near), AtTheEdge.Z);
	TestTrue(TEXT("aimed at the depth it lands on the ground nearest to that"),
			 UCataclysmMovement::LandingInReach(Player, AtTheEdge, 2000.0f, Lands)
				 && Break.Floor->HasTownGroundUnder(Lands, UCataclysmTargeting::BodyRadiusOf(Player))
				 // HALF A CELL TO THE NEAREST GROUND, and a body's width into it.
				 && FVector::Dist2D(Lands, Break.At(Break.Over + (Break.Over - Break.Near), 0.0f)) < 300.0);
	TestFalse(TEXT("a move the player did not choose may not end over the depth"),
			  UCataclysmMovement::AutomaticMoveMayEndAt(Player, Break.At(Break.Over, AtTheEdge.Z)));
	TestTrue(TEXT("and may end on ground"), UCataclysmMovement::AutomaticMoveMayEndAt(Player, Middle));

	// BOTH OUT OF THE LINE, so nothing but the edge could stop the shot.
	for (ACharacter* Who : Both)
	{
		Who->SetActorLocation(Break.Floor->EntranceWorld() + FVector(0.0f, 0.0f, 200.0f), false, nullptr,
							  ETeleportType::TeleportPhysics);
	}
	FHitResult Hit;
	TestFalse(TEXT("**a shot crosses the break**"),
			  Break.World->LineTraceSingleByChannel(Hit, Break.At(Break.Near, 90.0f), Break.At(Break.Far, 90.0f),
													ECC_Visibility));
	const bool bFound = Break.World->LineTraceSingleByChannel(Hit, Break.At(Break.Over, 1000.0f),
															  Break.At(Break.Over, -1000.0f), ECC_Visibility);
	AddInfo(FString::Printf(TEXT("EDGE: near %s, over %s, far %s; at the edge %.1f cm from the cell's middle; the cursor over "
								 "the depth finds %.1f cm"),
							*Break.Near.ToString(), *Break.Over.ToString(), *Break.Far.ToString(),
							FVector::Dist2D(Middle, AtTheEdge), Hit.ImpactPoint.Z));
	TestTrue(TEXT("**the cursor over the depth finds a place at the ground's height**"),
			 bFound && FMath::Abs(Hit.ImpactPoint.Z - Break.Floor->GetActorLocation().Z) < 5.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownHouseTest,
	"Cataclysm.VoidTown.AHouseStopsALeapAsAWallDoesAndNoLeapEndsBehindOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A LEAP AIMED AT A HOUSE FROM BESIDE IT IS PAID FOR AND ENDS AT ITS WALL, through a real press. ONE AIMED AT A HOUSE ACROSS
 * THE DEPTH ends on ground with nothing solid between. And over the towns of ten seeds, for every ground cell with one to four
 * cells of depth and then a solid one straight ahead, the ground a body stopped there is put on has nothing solid before it.
 * The nearest ground, which it was put on before 2026-12-23, is behind something solid for some of them, or this would prove
 * nothing.
 */
bool FCataclysmVoidTownHouseTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	const FIntPoint Steps[4] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};
	FBrokenGround Break;
	if (!TestTrue(TEXT("set-up: a town"), Break.bFound))
	{
		return false;
	}
	const FLeapingPlayer Player(Break.World, Break.At(Break.Near, 100.0f));
	if (!TestTrue(TEXT("set-up: a player with a leap"), Player.IsUsable()))
	{
		return false;
	}
	ACataclysmDungeonFloor* Floor = Break.Floor;
	const auto IsHouse = [](const FCataclysmFloorPlan& Plan, FIntPoint Cell)
	{
		const int32 Index = Plan.IndexOf(Cell);
		return Index != INDEX_NONE && Plan.Town.Cells[Index] == ECataclysmTownCell::House;
	};

	bool bBesideTried = false;
	bool bAcrossTried = false;
	int32 Tried = 0;
	int32 BehindBefore = 0;
	int32 BehindNow = 0;
	int32 OffTheGround = 0;
	double LongestMicroseconds = 0.0;
	double AllMicroseconds = 0.0;
	for (int32 Seed = 1; Seed <= 10; ++Seed)
	{
		const FCataclysmFloorPlan Plan = Town(Seed);
		if (!TestTrue(TEXT("set-up: the town is built"), Floor->Build(Plan)))
		{
			return false;
		}
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			for (const FIntPoint& Step : Steps)
			{
				const FIntPoint Across(Step.Y, Step.X);
				const FVector Way(Step.X, Step.Y, 0.0);
				if (!Plan.IsFloor(Cell))
				{
					continue;
				}
				// HOW FAR AHEAD THE FIRST CELL IS THAT IS NOT DEPTH, and whether something solid stands on it.
				int32 Ahead = 1;
				while (Ahead <= 4 && FBrokenGround::Deep(Plan, Cell + Step * Ahead))
				{
					++Ahead;
				}
				const bool bSolidOverTheDepth = Ahead > 1 && IsSolid(Plan, Cell + Step * Ahead);
				if (bSolidOverTheDepth)
				{
					// JUST BEFORE THE SOLID CELL, and a little inside it, where a house that stands inside its cells stops a body.
					for (const float Past : {-40.0f, 30.0f})
					{
						const FVector Last = Break.At(Cell + Step * (Ahead - 1), 100.0f);
						const FVector Stopped = Last + Way * (200.0f + Past);
						const FVector Outside = Last + Way * FMath::Min(200.0f + Past, 199.0f);
						const FVector CameFrom = Break.At(Cell, 100.0f);
						const double Began = FPlatformTime::Seconds();
						const FVector Now = Floor->NearestTownGroundInTheOpen(Stopped, 36.0f, CameFrom);
						const double Took = (FPlatformTime::Seconds() - Began) * 1000000.0;
						LongestMicroseconds = FMath::Max(LongestMicroseconds, Took);
						AllMicroseconds += Took;
						++Tried;
						// 10 CM OF SLACK: the line is looked at every 10 cm, so a corner narrower than that may be cut.
						BehindNow += SolidCmBetween(*Floor, Outside, Now) > 10 ? 1 : 0;
						BehindBefore += SolidCmBetween(*Floor, Outside, Floor->NearestTownGround(Stopped, 36.0f)) > 10 ? 1 : 0;
						OffTheGround += Floor->HasTownGroundUnder(Now, 35.0f) ? 0 : 1;
					}
				}
				if (!FBrokenGround::Wide(Plan, Cell, Across))
				{
					continue;
				}
				if (!bBesideTried && IsHouse(Plan, Cell + Step) && IsHouse(Plan, Cell + Step + Across)
					&& IsHouse(Plan, Cell + Step - Across))
				{
					bBesideTried = true;
					Break.Stand(Player.Body, Cell);
					UCataclysmMovement::MoveWithoutSticking(Player.Body, Way * 400.0f);
					const FVector AtTheHouse = Player.Body->GetActorLocation();
					const float ManaWas = Player.Mana();
					Player.PressAt(Break.At(Cell + Step, 0.0f));
					const FVector Ended = Player.Body->GetActorLocation();
					AddInfo(FString::Printf(TEXT("TOWN HOUSE: seed %d, from %s toward %s: ended %.1f cm away; mana %.1f, then %.1f"),
											Seed, *Cell.ToString(), *(Cell + Step).ToString(),
											FVector::Dist2D(AtTheHouse, Ended), ManaWas, Player.Mana()));
					TestTrue(TEXT("**a leap aimed at a house from beside it is not refused: its mana is paid**"),
							 Player.Mana() < ManaWas);
					TestTrue(TEXT("and its cooldown runs"), Player.IsOnCooldown());
					TestTrue(TEXT("**and it ends at the house's wall**"), FVector::Dist2D(AtTheHouse, Ended) < 80.0);
					TestTrue(TEXT("on ground"), Floor->HasTownGroundUnder(Ended, 30.0f));
					FVector Lands = Break.At(Cell + Step, AtTheHouse.Z);
					const FVector Asked = Lands;
					TestTrue(TEXT("and where it is aimed is left alone"),
							 UCataclysmMovement::LandingInReach(Player.Body, AtTheHouse, 1000.0f, Lands)
								 && Lands.Equals(Asked, 0.1));
				}
				if (!bAcrossTried && bSolidOverTheDepth && IsHouse(Plan, Cell + Step * Ahead))
				{
					bAcrossTried = true;
					const FVector From = Break.Stand(Player.Body, Cell);
					const float ReachCm = Ahead * 400.0f;
					FVector Lands = From + Way * ReachCm;
					const FVector Asked = Lands;
					TestTrue(TEXT("a leap aimed at a house across the depth is not turned"),
							 UCataclysmMovement::LandingInReach(Player.Body, From, ReachCm, Lands)
								 && Lands.Equals(Asked, 0.1));
					TestTrue(TEXT("**the house stops it**"),
							 UCataclysmMovement::LeapWithoutSticking(Player.Body, Lands - From));
					const FVector Ended = Player.Body->GetActorLocation();
					AddInfo(FString::Printf(TEXT("TOWN HOUSE: seed %d, from %s over the depth toward %s: ended on %s"), Seed,
											*Cell.ToString(), *(Cell + Step * Ahead).ToString(),
											*Floor->CellOfWorld(Ended).ToString()));
					TestTrue(TEXT("**and it ends on ground**"), Floor->HasTownGroundUnder(Ended, 30.0f));
					TestTrue(TEXT("**with nothing solid between the house's wall and there**"),
							 SolidCmBetween(*Floor, Break.At(Cell + Step * (Ahead - 1), 100.0f) + Way * 199.0f, Ended)
								 <= 10);
				}
			}
		}
	}
	TestTrue(TEXT("set-up: a house beside ground was found"), bBesideTried);
	TestTrue(TEXT("set-up: a house across the depth was found"), bAcrossTried);
	AddInfo(FString::Printf(TEXT("TOWN HOUSE: %d places before a solid thing over the depth; the nearest ground is behind it for "
								 "%d, the ground a stopped body is put on for %d; the longest question took %.1f microseconds, the "
								 "average %.1f"),
							Tried, BehindBefore, BehindNow, LongestMicroseconds, AllMicroseconds / FMath::Max(1, Tried)));
	TestTrue(TEXT("set-up: for some places the nearest ground is behind a solid thing"), BehindBefore > 0);
	TestEqual(TEXT("**a stopped body is never put behind one**"), BehindNow, 0);
	TestEqual(TEXT("and always on ground"), OffTheGround, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownRefusedLeapTest,
	"Cataclysm.VoidTown.ALeapWithNoGroundInReachCostsNothingAndAShortClickOverTheDepthWalksToGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THROUGH A REAL PRESS: aimed at the depth before the player's feet, with no ground nearer than their own, the leap spends no
 * mana, starts no cooldown and moves nobody; the same press aimed over the break pays and lands beyond it. AND A SHORT CLICK
 * over the depth sends the character to the ground nearest to the click, while a click on ground sends it exactly there.
 */
bool FCataclysmVoidTownRefusedLeapTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	const FBrokenGround Break;
	if (!TestTrue(TEXT("set-up: a town with ground on both sides of two cells of depth"), Break.bFound))
	{
		return false;
	}
	const FLeapingPlayer Player(Break.World, Break.At(Break.Near, 100.0f));
	if (!TestTrue(TEXT("set-up: a player with a leap"), Player.IsUsable()))
	{
		return false;
	}
	Break.Stand(Player.Body, Break.Near);
	UCataclysmMovement::MoveWithoutSticking(Player.Body, Break.At(Break.Far, 0.0f) - Break.At(Break.Near, 0.0f));
	const FVector AtTheEdge = Player.Body->GetActorLocation();
	const float ManaWas = Player.Mana();

	Player.PressAt(Break.At(Break.Over, 0.0f));
	AddInfo(FString::Printf(TEXT("TOWN REFUSED LEAP: from %s on %s, aimed over %s: ended on %s, %.1f cm away"),
							*AtTheEdge.ToCompactString(), *Break.Near.ToString(), *Break.Over.ToString(),
							*Break.Floor->CellOfWorld(Player.Body->GetActorLocation()).ToString(),
							FVector::Dist2D(AtTheEdge, Player.Body->GetActorLocation())));
	TestEqual(TEXT("**a leap with no ground in reach but its user's own spends no mana**"), Player.Mana(), ManaWas);
	TestFalse(TEXT("**and starts no cooldown**"), Player.IsOnCooldown());
	TestTrue(TEXT("and moves nobody"), Player.Body->GetActorLocation().Equals(AtTheEdge, 0.1));

	// THE CONTROL: the same press, aimed at ground.
	Player.PressAt(Break.At(Break.Far, 0.0f));
	TestTrue(TEXT("the same press aimed at the ground beyond spends mana"), Player.Mana() < ManaWas);
	TestTrue(TEXT("starts the cooldown"), Player.IsOnCooldown());
	TestTrue(TEXT("and lands there"), Break.Floor->CellOfWorld(Player.Body->GetActorLocation()) == Break.Far);

	// THE CLICK. The button let go of at once, with the cursor where it is given.
	const auto Click = [&Player](const FVector& Point)
	{
		Player.Controller->SetCachedDestinationForTest(Point);
		Player.Controller->ReleaseTheButtonForTest();
		return Player.Controller->LastClickWalkDestinationForTest();
	};
	const FVector OverTheDepth = Break.At(Break.Over, 0.0f);
	const FVector Ordered = Click(OverTheDepth);
	TestTrue(FString::Printf(TEXT("**a short click over the depth orders a walk to ground**, %s"), *Ordered.ToCompactString()),
			 Break.Floor->HasTownGroundUnder(Ordered, UCataclysmTargeting::BodyRadiusOf(Player.Body) - 1.0f));
	TestTrue(TEXT("and to the ground nearest to the click"), FVector::Dist2D(Ordered, OverTheDepth) < 300.0);
	const FVector OnGround = Break.At(Break.Near, 0.0f);
	TestTrue(TEXT("a click on ground orders a walk exactly there"), Click(OnGround).Equals(OnGround, 0.1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownThingsTest,
	"Cataclysm.VoidTown.WhatIsDroppedOrSummonedOverTheDepthLiesOnGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Gold dropped, a minion and a creature called over the depth are on the nearest ground; on ground each is where asked. */
bool FCataclysmVoidTownThingsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	const FBrokenGround Break;
	if (!TestTrue(TEXT("set-up: a town with ground on both sides of two cells of depth"), Break.bFound))
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = Break.World->SpawnActor<ACataclysmPlayerCharacter>(
		Break.At(Break.Near, 100.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), Player))
	{
		return false;
	}
	for (const FIntPoint& Cell : {Break.Over, Break.Far})
	{
		const bool bOver = Cell == Break.Over;
		const FVector Asked = Break.At(Cell, 60.0f);
		const ACataclysmDroppedItem* Gold =
			UCataclysmDropSpawner::PutOnTheFloor(Break.World, Asked, FCataclysmItem(), NAME_None, 0, /*Gold=*/10);
		const ACataclysmMinion* Minion = ACataclysmMinion::Spawn(Player, Asked, 30.0f, false);
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const ACataclysmEnemyCharacter* Creature = Break.World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Break.At(Cell, 100.0f), FRotator::ZeroRotator, Always);
		if (!TestTrue(TEXT("a pile of gold, a minion and a creature"), Gold && Minion && Creature))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("**gold dropped %s lies on ground**"), bOver ? TEXT("over the depth") : TEXT("on it")),
				 Break.Floor->HasTownGroundUnder(Gold->GetActorLocation()));
		TestTrue(FString::Printf(TEXT("**a minion called %s stands on ground**"), bOver ? TEXT("over the depth") : TEXT("on it")),
				 Break.Floor->HasTownGroundUnder(Minion->GetActorLocation()));
		TestTrue(FString::Printf(TEXT("**a creature called %s stands on ground**"), bOver ? TEXT("over the depth") : TEXT("on it")),
				 Break.Floor->HasTownGroundUnder(Creature->GetActorLocation()));
		if (!bOver)
		{
			TestTrue(TEXT("control: on ground the gold lies where it was dropped"),
					 FVector::Dist2D(Gold->GetActorLocation(), Asked) < 1.0f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownLineTest,
	"Cataclysm.VoidTown.TheConsoleLineWalksATownAndNoOtherVoidDungeonIsOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "2 77" begins a run that faces only the Void and walks a dungeon of it whose every floor is a town, with creatures on
 * the floor; the dungeon itself carries the mark, so a save does. "Cataclysm.OpenDungeon void 2 77" walks one that is
 * none. A line that is not understood is answered with how this one is written. Prints "TOWN LINE".
 */
bool FCataclysmVoidTownLineTest::RunTest(const FString&)
{
	for (const bool bTown : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();
		World->SetGameInstance(Instance);
		ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
		if (!TestNotNull(TEXT("set-up: a dungeon game mode"), Mode))
		{
			return false;
		}
		if (bTown)
		{
			const FString Why = FCataclysmOpenDungeon::OpenATown(World, {TEXT("nine")});
			TestTrue(FString::Printf(TEXT("a word it does not know is named, and how the line is written: %s"), *Why),
					 Why.Contains(TEXT("nine")) && Why.Contains(FCataclysmOpenDungeon::TownUsageText()));
		}
		const FString Said = bTown ? FCataclysmOpenDungeon::OpenATown(World, {TEXT("2"), TEXT("77")})
								   : FCataclysmOpenDungeon::Open(World, {TEXT("void"), TEXT("2"), TEXT("77")});
		const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone=*/false);
		const FCataclysmDungeon* Walked = Run ? Run->FindDungeon(Mode->EmpireDungeonId) : nullptr;
		if (!TestNotNull(TEXT("a dungeon is walked"), Walked))
		{
			return false;
		}
		TestTrue(TEXT("the Void sent it"), Walked->Cataclysm == ECataclysmType::Void);
		TestEqual(TEXT("**the dungeon is marked as a town when the line asked for one**"), Walked->bVoidTown, bTown);
		int32 Towns = 0;
		for (int32 Floor = 1; Floor <= Walked->Floors; ++Floor)
		{
			Towns += FCataclysmDungeonFloorRules::BriefFor(Mode->DungeonIdentity(), Floor).Layout
				== ECataclysmFloorLayout::VoidTown ? 1 : 0;
		}
		TestEqual(TEXT("**every floor of it is a town, or none is**"), Towns, bTown ? Walked->Floors : 0);
		const ACataclysmDungeonFloor* Built = ACataclysmDungeonFloor::FindTown(World);
		TestEqual(TEXT("and so is the floor that was built"), Built != nullptr, bTown);
		int32 Creatures = 0;
		int32 OffTheGround = 0;
		for (TActorIterator<ACataclysmEnemyCharacter> It(World); It; ++It)
		{
			++Creatures;
			OffTheGround += Built && !Built->HasTownGroundUnder(It->GetActorLocation()) ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("TOWN LINE: %s | %d creatures"), *Said, Creatures));
		TestTrue(TEXT("with creatures on it"), Creatures > 0);
		TestEqual(TEXT("**none of them over the depth**"), OffTheGround, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownSavedTest,
	"Cataclysm.VoidTown.ASavedTownIsLoadedAsATownAndAnOlderFileHasNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The mark is on the dungeon and in the run's file, so a walk saved in a town is loaded in one; with the dungeon's seed the
 * same floor is made, which `Cataclysm.Dungeon.TheSameSeedGivesTheSameFloor` asks of every layout. A file from before
 * 2026-12-23 has no such line: it loads, and its dungeon is no town. No save version was raised.
 */
bool FCataclysmVoidTownSavedTest::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	Text.ReplaceInline(TEXT("\r\n"), TEXT("\n"));
	const FString Line = TEXT(",\n\t\t\t\"bVoidTown\": false");
	if (!TestTrue(TEXT("set-up: the example file has the line"), Text.Contains(Line)))
	{
		return false;
	}
	const auto MarkIn = [this](const FString& File, const TCHAR* What) -> TOptional<bool>
	{
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
		FString Message;
		const UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
			File, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Message));
		if (!TestTrue(FString::Printf(TEXT("%s loads with its dungeon: %s"), What, *Message),
					  Read != nullptr && Read->Dungeons.Num() > 0))
		{
			return {};
		}
		return Read->Dungeons[0].bVoidTown;
	};
	TestTrue(TEXT("**a town is loaded as one**"),
			 MarkIn(Text.Replace(*Line, TEXT(",\n\t\t\t\"bVoidTown\": true")), TEXT("a run with a town")).Get(false));
	TestFalse(TEXT("**a file without the line has none**"), MarkIn(Text.Replace(*Line, TEXT("")), TEXT("an older run")).Get(true));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
