// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmCreatureMovement.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/UObjectIterator.h"

/**
 * A CREATURE STANDING STILL KEEPS THE GROUND IT FOUND, AND LOSES IT IN THE FRAME THE GROUND GOES. Issue #3032.
 *
 * NO TEST WORLD TICKS ITSELF, so each frame here is one `TickComponent` of the creature's movement on a floor that was
 * really built, with the world's clock moved by hand. The engine's own search, fall and landing run as in play.
 */
namespace CataclysmCreatureGroundTest
{
	constexpr float FrameSeconds = 1.0f / 60.0f;

	/** A floor of rooms, and a creature that has settled on its entrance. */
	struct FStanding
	{
		explicit FStanding(UWorld* InWorld) : World(InWorld)
		{
			// THE ENGINE LETS NOBODY FALL IN A WORLD'S FIRST SECOND IN THE EDITOR (`UCharacterMovementComponent::StartFalling`).
			CataclysmTestWorld::RunClock(World, 1.1f);
			FCataclysmFloorRequest Request;
			Request.DungeonSeed = 1;
			Request.FloorNumber = 1;
			Request.Layout = static_cast<ECataclysmFloorLayout>(0);
			Floor = World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (Floor && Floor->Build(FCataclysmFloorGenerator::Generate(Request)))
			{
				StandAt(Floor->EntranceWorld());
			}
		}

		void StandAt(const FVector& Ground)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Creature = World->SpawnActor<ACataclysmEnemyCharacter>(
				ACataclysmEnemyCharacter::StaticClass(), Ground + FVector(0.0f, 0.0f, 200.0f), FRotator::ZeroRotator, Params);
			Movement = Creature ? Cast<UCataclysmCreatureMovement>(Creature->GetCharacterMovement()) : nullptr;
			if (!Movement)
			{
				return;
			}
			Movement->bRunPhysicsWithNoController = true;
			const float Half = Creature->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			Creature->SetActorLocation(Ground + FVector(0.0f, 0.0f, Half + 2.0f));
			Movement->SetMovementMode(MOVE_Walking);
			Frames(3);
		}

		void Frames(int32 Count)
		{
			for (int32 Frame = 0; Frame < Count; ++Frame)
			{
				++GFrameCounter;
				Movement->TickComponent(FrameSeconds, LEVELTICK_All, nullptr);
			}
		}

		bool IsReady(FAutomationTestBase& Test) const
		{
			return Test.TestNotNull(TEXT("set-up: a creature with a movement of its own class"), Movement)
				&& Test.TestTrue(TEXT("set-up: it stands on the floor"), StandsOnGround());
		}

		bool StandsOnGround() const { return Movement->IsMovingOnGround() && Movement->CurrentFloor.IsWalkableFloor(); }

		UWorld* World = nullptr;
		ACataclysmDungeonFloor* Floor = nullptr;
		ACataclysmEnemyCharacter* Creature = nullptr;
		UCataclysmCreatureMovement* Movement = nullptr;
	};
}

#define CREATURE_GROUND_TEST_BEGINS() \
	using namespace CataclysmCreatureGroundTest; \
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay(); \
	if (!TestNotNull(TEXT("a world"), World)) \
	{ \
		return false; \
	} \
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreatureGroundKeptTest,
	"Cataclysm.CreatureGround.AStandingCreatureSearchesItsGroundAFewTimesASecondAndNotInEveryFrame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreatureGroundKeptTest::RunTest(const FString&)
{
	CREATURE_GROUND_TEST_BEGINS();
	FStanding Standing(World);
	if (!Standing.IsReady(*this))
	{
		return false;
	}
	const FVector Stood = Standing.Creature->GetActorLocation();
	int32 Before = Standing.Movement->GroundSearchCount();
	Standing.Frames(10);
	TestEqual(TEXT("**ten frames at one moment, no search**"), Standing.Movement->GroundSearchCount() - Before, 0);

	// THE LONGEST WAIT IS OVER, so exactly one of the next ten frames searches.
	CataclysmTestWorld::RunClock(World, static_cast<float>(UCataclysmCreatureMovement::LongestWithoutASearchSeconds) + 0.01f, 0.01f);
	Before = Standing.Movement->GroundSearchCount();
	Standing.Frames(10);
	TestEqual(TEXT("**after the longest wait, one search**"), Standing.Movement->GroundSearchCount() - Before, 1);
	TestTrue(TEXT("and it stands"), Standing.StandsOnGround());
	TestEqual(TEXT("**where it stood**"), Standing.Creature->GetActorLocation(), Stood, 0.001f);

	// CONTROL: WITH THE SWITCH OFF EVERY FRAME SEARCHES, as the engine does, and the creature stands in the same place.
	IConsoleVariable* Switch = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.KeepTheGroundFound"));
	if (!TestNotNull(TEXT("the switch"), Switch))
	{
		return false;
	}
	const int32 Was = Switch->GetInt();
	Switch->Set(0, ECVF_SetByConsole);
	ON_SCOPE_EXIT { Switch->Set(Was, ECVF_SetByConsole); };
	Before = Standing.Movement->GroundSearchCount();
	Standing.Frames(10);
	TestEqual(TEXT("CONTROL: with the switch off, ten searches"), Standing.Movement->GroundSearchCount() - Before, 10);
	TestEqual(TEXT("CONTROL: and the same place"), Standing.Creature->GetActorLocation(), Stood, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreatureGroundTakenTest,
	"Cataclysm.CreatureGround.GroundTakenAwayDropsAStandingCreatureInTheSameFrame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreatureGroundTakenTest::RunTest(const FString&)
{
	using namespace CataclysmCreatureGroundTest;
	struct FWay
	{
		const TCHAR* Name;
		TFunction<void(ACataclysmDungeonFloor&)> Take;
	};
	const FWay Ways[] = {
		{TEXT("the floor built again without that ground"),
		 [](ACataclysmDungeonFloor& Floor) { Floor.Build(FCataclysmFloorPlan()); }},
		{TEXT("the floor destroyed"), [](ACataclysmDungeonFloor& Floor) { Floor.Destroy(); }},
		{TEXT("the ground no longer solid"),
		 [](ACataclysmDungeonFloor& Floor) { Floor.Ground->SetCollisionEnabled(ECollisionEnabled::NoCollision); }},
		{TEXT("the whole floor no longer solid"),
		 [](ACataclysmDungeonFloor& Floor) { Floor.SetActorEnableCollision(false); }},
		{TEXT("the ground no longer in a creature's way"),
		 [](ACataclysmDungeonFloor& Floor)
		 {
			 Floor.Ground->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			 // THE ENGINE TELLS ONLY THE COMPONENT, not the bodies of the tiles that stand already: they are made again to answer so.
			 Floor.Ground->RecreatePhysicsState();
		 }},
	};
	for (const FWay& Way : Ways)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FStanding Standing(World);
		if (!Standing.IsReady(*this))
		{
			return false;
		}
		Standing.Frames(1);
		TestTrue(FString::Printf(TEXT("CONTROL: %s: before it, the creature stands"), Way.Name), Standing.StandsOnGround());
		Way.Take(*Standing.Floor);
		Standing.Frames(1);
		TestTrue(FString::Printf(TEXT("**%s: it falls in the next frame**"), Way.Name), Standing.Movement->IsFalling());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreatureGroundMovedTest,
	"Cataclysm.CreatureGround.ACreatureThatIsMovedFindsItsGroundAtOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreatureGroundMovedTest::RunTest(const FString&)
{
	CREATURE_GROUND_TEST_BEGINS();
	FStanding Standing(World);
	if (!Standing.IsReady(*this))
	{
		return false;
	}
	const FVector Stood = Standing.Creature->GetActorLocation();

	// PUT ASIDE, as a push, a pull and a direct placement do it: the actor's location is set from outside the movement.
	int32 Before = Standing.Movement->GroundSearchCount();
	Standing.Creature->SetActorLocation(Stood + FVector(40.0f, 0.0f, 0.0f));
	Standing.Frames(1);
	TestEqual(TEXT("**put 40 cm aside, it searches in the next frame**"), Standing.Movement->GroundSearchCount() - Before, 1);
	TestTrue(TEXT("and stands there"), Standing.StandsOnGround());

	// GROWN: the capsule is another size, so the ground is at another distance from its middle.
	Before = Standing.Movement->GroundSearchCount();
	Standing.Creature->SetActorScale3D(FVector(1.2f));
	Standing.Frames(1);
	TestTrue(TEXT("**grown, it searches in the next frame**"), Standing.Movement->GroundSearchCount() > Before);
	Standing.Creature->SetActorScale3D(FVector(1.0f));

	// LIFTED, and then put past the edge of everything.
	Standing.Creature->SetActorLocation(Stood);
	Standing.Movement->SetMovementMode(MOVE_Walking);
	Standing.Frames(2);
	TestTrue(TEXT("set-up: it stands again"), Standing.StandsOnGround());
	Standing.Creature->SetActorLocation(Stood + FVector(0.0f, 0.0f, 150.0f));
	Standing.Frames(1);
	TestTrue(TEXT("**lifted a metre and a half, it falls in the next frame**"), Standing.Movement->IsFalling());

	Standing.Creature->SetActorLocation(Stood);
	Standing.Movement->Velocity = FVector::ZeroVector;
	Standing.Movement->SetMovementMode(MOVE_Walking);
	Standing.Frames(2);
	TestTrue(TEXT("set-up: it stands once more"), Standing.StandsOnGround());
	Standing.Creature->SetActorLocation(FVector(-100000.0f, -100000.0f, Stood.Z));
	Standing.Frames(1);
	TestTrue(TEXT("**put where there is no ground, it falls in the next frame**"), Standing.Movement->IsFalling());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreatureGroundWhichTest,
	"Cataclysm.CreatureGround.OnlyTheFloorsOwnGroundIsKeptAndOnlyByCreatures",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreatureGroundWhichTest::RunTest(const FString&)
{
	CREATURE_GROUND_TEST_BEGINS();
	FStanding Standing(World);
	if (!Standing.IsReady(*this))
	{
		return false;
	}
	const ACataclysmDungeonFloor* Floor = Standing.Floor;
	TestTrue(TEXT("the ground stays"), Floor->IsGroundThatStays(Floor->Ground));
	TestTrue(TEXT("a boss room's round floor stays"), Floor->IsGroundThatStays(Floor->RoundRoom));
	TestFalse(TEXT("a wall is not ground that stays"), Floor->IsGroundThatStays(Floor->Walls));
	TestFalse(TEXT("**nor is the hidden chamber's ground**"), Floor->IsGroundThatStays(Floor->ChamberGround));
	TestFalse(TEXT("nor its walls"), Floor->IsGroundThatStays(Floor->ChamberWalls));
	TestFalse(TEXT("nor nothing"), Floor->IsGroundThatStays(nullptr));

	// ON THE HIDDEN CHAMBER EVERY FRAME SEARCHES, as before this change.
	const FIntPoint Origin(-20, -20);
	if (!TestTrue(TEXT("set-up: a hidden chamber"), Standing.Floor->BuildHiddenChamber(Origin, 3)))
	{
		return false;
	}
	Standing.StandAt(Floor->WorldOfCell(Origin + FIntPoint(1, 1)));
	if (!Standing.IsReady(*this))
	{
		return false;
	}
	const int32 Before = Standing.Movement->GroundSearchCount();
	Standing.Frames(5);
	TestEqual(TEXT("**on the hidden chamber, five frames search five times**"),
			  Standing.Movement->GroundSearchCount() - Before, 5);

	// EVERY KIND OF CREATURE HAS THIS MOVEMENT, and the player's character and a minion keep the engine's.
	int32 Kinds = 0;
	for (TObjectIterator<UClass> It; It; ++It)
	{
		if (It->IsChildOf(ACataclysmEnemyCharacter::StaticClass()) && !It->HasAnyClassFlags(CLASS_NewerVersionExists))
		{
			++Kinds;
			TestTrue(FString::Printf(TEXT("%s has it"), *It->GetName()),
					 It->GetDefaultObject<ACataclysmEnemyCharacter>()->GetCharacterMovement()->IsA<UCataclysmCreatureMovement>());
		}
	}
	TestTrue(TEXT("CONTROL: several kinds were asked"), Kinds > 10);
	TestFalse(TEXT("**the player's character has not**"),
			  GetDefault<ACataclysmPlayerCharacter>()->GetCharacterMovement()->IsA<UCataclysmCreatureMovement>());
	TestFalse(TEXT("nor has a minion"),
			  GetDefault<ACataclysmMinion>()->GetCharacterMovement()->IsA<UCataclysmCreatureMovement>());
	return true;
}

#undef CREATURE_GROUND_TEST_BEGINS

#endif // WITH_AUTOMATION_TESTS
