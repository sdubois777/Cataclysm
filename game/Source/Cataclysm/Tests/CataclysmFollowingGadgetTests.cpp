// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"

/**
 * FOLLOWING GADGETS, 2026-12-03: the owner's report of that morning, verbatim, "2. My gadgets are now floating below the
 * floor for some reason. 3. With gadgets follow you and Cat's Cradle there's never enough space inbetween the gadgets for
 * the tripwire to actually matter." A gadget following its player (Walking Arsenal) walks to its own place on a ring
 * round the player rather than straight at the player, and a gadget is stood on the floor under it as it is placed and as
 * it walks. `docs/DECISIONS.md`, "Following gadgets take places on a ring round the player".
 *
 * FLOORS, STEPS AND WALLS ARE BUILT HERE as the effect placement and War skills tests build theirs: a box of the world's
 * static geometry blocking every channel, which is what the floor search (`CataclysmEffectPlacement::FloorSurfaceUnder`)
 * and the wall trace ask for. Neither cause of the owner's item 2 was reproduced on the owner's floor; both were read
 * from the code, and these tests build their own steps.
 *
 * Helper types and functions are named after the subject, so no unity build meets two of one name.
 */
namespace CataclysmFollowingGadgetTest
{
	/** One step of a device and the quarter of a second of frames after it, in which it moves. */
	void FollowingGadgetStepAndFrames(ACataclysmMinion* Device)
	{
		ACataclysmMinion::GadgetStep(Device);
		for (int32 Frame = 0; Frame < 15 && IsValid(Device); ++Frame)
		{
			Device->Tick(ACataclysmMinion::DeviceStepSeconds / 15.0f);
		}
	}

	constexpr float FollowingGadgetMetre = 100.0f;

	/** A possessed player at `Where` with a pool of 100 holding 100. */
	struct FFollowingGadgetPlayer
	{
		FFollowingGadgetPlayer(UWorld* World, const FVector& Where)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			System = State->GetCataclysmAbilitySystemComponent();
			if (System)
			{
				System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
												100.0f);
				System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
			}
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				Movement->MaxWalkSpeed = 600.0f;
			}
		}
		bool IsUsable() const { return Character && System && Character->GetCharacterMovement(); }

		/**
		 * Walking Arsenal's reach of 8 m, and Cat's Cradle's three figures (10 m, 1 s, 4 s) when `bCradle`. Replaces the
		 * whole stat line, so both are set in one call.
		 */
		void Holds(bool bFollows, bool bCradle) const
		{
			TMap<FName, FCataclysmStatInputs> Stats;
			TArray<TPair<const TCHAR*, float>> Rows;
			if (bFollows)
			{
				Rows.Emplace(ACataclysmMinion::GadgetFollowWithinMetresStat, 8.0f);
			}
			if (bCradle)
			{
				Rows.Emplace(ACataclysmMinion::DeviceWireReachMetresStat, 10.0f);
				Rows.Emplace(ACataclysmMinion::DeviceWirePinSecondsStat, 1.0f);
				Rows.Emplace(ACataclysmMinion::DeviceWireRepinSecondsStat, 4.0f);
			}
			for (const TPair<const TCHAR*, float>& Each : Rows)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = ECataclysmStatBucket::Flat;
				Row.Source = ECataclysmModifierSource::PassiveKeystone;
				Row.Value = Each.Value;
				Stats.FindOrAdd(FName(Each.Key)).Modifiers.Add(Row);
			}
			System->SetStatInputs(MoveTemp(Stats));
		}

		/** The player's capsule centre standing with its bottom at `SurfaceZ`, at `X`, `Y`. */
		void StandAt(float X, float Y, float SurfaceZ) const
		{
			Character->SetActorLocation(
				FVector(X, Y, SurfaceZ + Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
		}

		/** How far the player walks in one device step: its walking speed now times a quarter second. */
		float OneStepCm() const
		{
			return Character->GetCharacterMovement()->MaxWalkSpeed * ACataclysmMinion::DeviceStepSeconds;
		}

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	ACataclysmMinion* FollowingGadgetTurretAt(AActor* Player, const FVector& Where)
	{
		ACataclysmMinion* const Made =
			ACataclysmMinion::Spawn(Player, Where, /*Lifetime=*/600.0f, /*bBurns=*/false, TEXT("BoltTurret"));
		if (Made)
		{
			// IT ACTS FROM THE FIRST MOMENT: how it rises or unfolds is no matter of these tests.
			Made->StandsReady();
		}
		return Made;
	}

	/** A box of the world's static geometry, centred at `Centre`, blocking everything. */
	AActor* FollowingGadgetBlock(UWorld* World, const FVector& Centre, const FVector& HalfExtent)
	{
		AActor* Block = World->SpawnActor<AActor>(Centre, FRotator::ZeroRotator);
		if (!Block)
		{
			return nullptr;
		}
		UBoxComponent* Body = NewObject<UBoxComponent>(Block);
		Body->InitBoxExtent(HalfExtent);
		Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Body->SetCollisionObjectType(ECC_WorldStatic);
		Body->SetCollisionResponseToAllChannels(ECR_Block);
		Block->SetRootComponent(Body);
		Body->RegisterComponent();
		Block->SetActorLocation(Centre);
		return Block;
	}

	/**
	 * A floor 80 m square with its top at nought, and a step 50 cm high over x from 10 m to 35 m. THE STEP'S EDGE IS AT
	 * 10 m SO THAT ONLY THE HEIGHT DECIDES THE TWO STEP TESTS: with the player 20 m east on the step, both the turret's
	 * ring place (24 m) and the old target 8 m short of the player (12 m) are on the step; with the player at the origin,
	 * both the ring place (4 m) and the old target (8 m) are on the low floor. So a break of the ring changes neither.
	 */
	bool FollowingGadgetFloorAndStep(UWorld* World)
	{
		return FollowingGadgetBlock(World, FVector(0.0f, 0.0f, -20.0f), FVector(4000.0f, 4000.0f, 20.0f))
			&& FollowingGadgetBlock(World, FVector(2250.0f, 0.0f, 25.0f), FVector(1250.0f, 4000.0f, 25.0f));
	}

	/** Where `Gadget`'s capsule bottom is. */
	float FollowingGadgetBottomZ(const ACataclysmMinion* Gadget)
	{
		return static_cast<float>(Gadget->GetActorLocation().Z)
			- Gadget->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}

	/** The nearest two of `Gadgets` are, along the floor. */
	float FollowingGadgetNearestPairCm(const TArray<ACataclysmMinion*>& Gadgets)
	{
		float Nearest = TNumericLimits<float>::Max();
		for (int32 First = 0; First < Gadgets.Num(); ++First)
		{
			for (int32 Second = First + 1; Second < Gadgets.Num(); ++Second)
			{
				Nearest = FMath::Min(Nearest, static_cast<float>(FVector::Dist2D(Gadgets[First]->GetActorLocation(),
																				 Gadgets[Second]->GetActorLocation())));
			}
		}
		return Nearest;
	}

	/**
	 * Four Bolt Turrets placed within a metre of the player's feet at the origin; then the player walks 30 m east in
	 * quarter-second steps, every turret stepping after each, and stands for 60 more steps. Returns the four.
	 */
	TArray<ACataclysmMinion*> FollowingGadgetFourAfterAWalk(const FFollowingGadgetPlayer& Player)
	{
		TArray<ACataclysmMinion*> Turrets;
		const FVector Corners[] = {FVector(-50.0f, -50.0f, 0.0f), FVector(-50.0f, 50.0f, 0.0f),
								   FVector(50.0f, -50.0f, 0.0f), FVector(50.0f, 50.0f, 0.0f)};
		for (const FVector& Corner : Corners)
		{
			if (ACataclysmMinion* Made = FollowingGadgetTurretAt(Player.Character, Corner))
			{
				Turrets.Add(Made);
			}
		}
		const float Step = Player.OneStepCm();
		const int32 WalkSteps = FMath::CeilToInt(30.0f * FollowingGadgetMetre / Step);
		for (int32 Index = 0; Index < WalkSteps + 60; ++Index)
		{
			if (Index < WalkSteps)
			{
				Player.Character->SetActorLocation(Player.Character->GetActorLocation() + FVector(Step, 0.0f, 0.0f));
			}
			for (ACataclysmMinion* Each : Turrets)
			{
				FollowingGadgetStepAndFrames(Each);
			}
		}
		return Turrets;
	}

	ACataclysmEnemyCharacter* FollowingGadgetCreatureAt(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(100000.0f);
		}
		return Made;
	}

	/**
	 * `Creature` walked from where it stands straight at `Toward` in 25 cm steps, a Cat's Cradle step after each, until
	 * it is pinned or within a metre of `Toward`. Returns how far from `Toward` it was when it was pinned, or a negative
	 * figure when it never was.
	 */
	float FollowingGadgetPinnedAtCm(const FFollowingGadgetPlayer& Player, ACataclysmEnemyCharacter* Creature,
									const FVector& Toward)
	{
		for (int32 Step = 0; Step < 400; ++Step)
		{
			Player.System->StepCatsCradle();
			const float Left = static_cast<float>(FVector::Dist2D(Creature->GetActorLocation(), Toward));
			// THE CREATURE STAYS ON THE GROUND THE WIRES STAND ON: everything here is at the height it was placed at.
			if (UCataclysmSkillEffects::IsPinned(Creature))
			{
				return Left;
			}
			if (Left <= FollowingGadgetMetre)
			{
				return -1.0f;
			}
			FVector Next = Creature->GetActorLocation();
			const FVector Along = (Toward - Next).GetSafeNormal2D();
			Next += Along * FMath::Min(25.0f, Left - FollowingGadgetMetre);
			Creature->SetActorLocation(Next);
		}
		return -1.0f;
	}
}

#define CATACLYSM_FOLLOWING_GADGET_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_FOLLOWING_GADGET_TEST(FCataclysmFollowingGadgetRadiusTest,
	"Cataclysm.FollowingGadgets.TheRingRadiusKeepsNeighboursThreeMetresApartWithinTheFollowReach")
{
	using namespace CataclysmFollowingGadgetTest;
	// R(N) = min(8 m, max(4 m, 3 m / (2 sin(pi / N)))), and one gadget at 4 m. The figures were worked by hand and checked
	// by the coordinating session: 5.80 m at twelve, 7.69 m at sixteen, and the 8 m cap first reached at seventeen.
	const float Cap = 8.0f * FollowingGadgetMetre;
	const TPair<int32, float> Expected[] = {{1, 400.0f}, {2, 400.0f}, {4, 400.0f}, {8, 400.0f}, {12, 579.6f},
											{16, 768.9f}, {17, 800.0f}, {20, 800.0f}};
	for (const TPair<int32, float>& Each : Expected)
	{
		TestEqual(*FString::Printf(TEXT("the ring for %d gadgets"), Each.Key),
				  ACataclysmMinion::GadgetRingRadiusCm(Each.Key, Cap), Each.Value, 0.5f);
	}
	// AND NEIGHBOURS AT LEAST 3 m APART FROM TWO TO SIXTEEN: the chord between neighbours is 2 R sin(pi / N).
	for (int32 Count = 2; Count <= 16; ++Count)
	{
		const float Chord = 2.0f * ACataclysmMinion::GadgetRingRadiusCm(Count, Cap) * FMath::Sin(UE_PI / Count);
		TestTrue(*FString::Printf(TEXT("%d gadgets: neighbours %.1f cm apart, at least 300"), Count, Chord),
				 Chord >= ACataclysmMinion::GadgetRingNeighbourGapCm - 0.01f);
	}
	return true;
}

CATACLYSM_FOLLOWING_GADGET_TEST(FCataclysmFollowingGadgetApartTest,
	"Cataclysm.FollowingGadgets.FourFollowingGadgetsStayThreeMetresApartWhileThePlayerWalks")
{
	using namespace CataclysmFollowingGadgetTest;
	// FOUR TURRETS PUT DOWN WITHIN A METRE OF THE PLAYER'S FEET. THE CONTROL: eight steps with the player standing move
	// none of them, because none is beyond the reach. Then the player walks 30 m east and stands: every pair ends at
	// least 3 m apart, and every turret within 8 m. Walking straight at the player, they ended bunched behind it.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFollowingGadgetPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Holds(/*bFollows=*/true, /*bCradle=*/false);

	TArray<ACataclysmMinion*> Standing;
	const FVector Corners[] = {FVector(-50.0f, -50.0f, 0.0f), FVector(-50.0f, 50.0f, 0.0f)};
	for (const FVector& Corner : Corners)
	{
		Standing.Add(FollowingGadgetTurretAt(Player.Character, Corner));
	}
	if (!TestTrue(TEXT("set-up: two turrets for the control"), Standing[0] && Standing[1]))
	{
		return false;
	}
	for (int32 Step = 0; Step < 8; ++Step)
	{
		FollowingGadgetStepAndFrames(Standing[0]);
		FollowingGadgetStepAndFrames(Standing[1]);
	}
	TestEqual(TEXT("control: a turret within the reach stays where it was put while the player stands"),
			  static_cast<float>(FVector::Dist2D(Standing[0]->GetActorLocation(), Corners[0])), 0.0f, 0.01f);
	TestEqual(TEXT("control: and the other"),
			  static_cast<float>(FVector::Dist2D(Standing[1]->GetActorLocation(), Corners[1])), 0.0f, 0.01f);
	Standing[0]->Destroy();
	Standing[1]->Destroy();

	const TArray<ACataclysmMinion*> Turrets = FollowingGadgetFourAfterAWalk(Player);
	if (!TestEqual(TEXT("set-up: four turrets"), Turrets.Num(), 4))
	{
		return false;
	}
	const float Nearest = FollowingGadgetNearestPairCm(Turrets);
	TestTrue(*FString::Printf(TEXT("every pair is at least 3 m apart: the nearest %.0f cm"), Nearest), Nearest >= 300.0f);
	for (const ACataclysmMinion* Each : Turrets)
	{
		const float From = static_cast<float>(FVector::Dist2D(Each->GetActorLocation(), Player.Character->GetActorLocation()));
		TestTrue(*FString::Printf(TEXT("and each within 8 m of the player: %.0f cm"), From), From <= 800.0f);
	}
	return true;
}

CATACLYSM_FOLLOWING_GADGET_TEST(FCataclysmFollowingGadgetCradleTest,
	"Cataclysm.FollowingGadgets.WithCatsCradleAnEnemyWalkingAtThePlayerIsPinnedOnTheWayIn")
{
	using namespace CataclysmFollowingGadgetTest;
	// CAT'S CRADLE AND WALKING ARSENAL HELD. THE CONTROL: with no gadget standing, a creature walked at the player from
	// 12 m north reaches a metre from it unpinned. Then four turrets follow the player 30 m east, and a creature walked in
	// from 12 m north of where the player stands is pinned before it comes within a metre.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFollowingGadgetPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Holds(/*bFollows=*/true, /*bCradle=*/true);

	ACataclysmEnemyCharacter* Unwired = FollowingGadgetCreatureAt(World, FVector(0.0f, 12.0f * FollowingGadgetMetre, 0.0f));
	if (!TestNotNull(TEXT("set-up: a creature for the control"), Unwired))
	{
		return false;
	}
	TestTrue(TEXT("control: with no gadget standing it reaches the player unpinned"),
			 FollowingGadgetPinnedAtCm(Player, Unwired, FVector::ZeroVector) < 0.0f);
	Unwired->Destroy();

	const TArray<ACataclysmMinion*> Turrets = FollowingGadgetFourAfterAWalk(Player);
	if (!TestEqual(TEXT("set-up: four turrets"), Turrets.Num(), 4))
	{
		return false;
	}
	const FVector Stands = Player.Character->GetActorLocation();
	ACataclysmEnemyCharacter* Walker =
		FollowingGadgetCreatureAt(World, Stands + FVector(0.0f, 12.0f * FollowingGadgetMetre, 0.0f));
	if (!TestNotNull(TEXT("set-up: a creature 12 m north of the player"), Walker))
	{
		return false;
	}
	const float PinnedAt = FollowingGadgetPinnedAtCm(Player, Walker, Stands);
	TestTrue(*FString::Printf(TEXT("it is pinned before it comes within a metre of the player: at %.0f cm"), PinnedAt),
			 PinnedAt > FollowingGadgetMetre);
	return true;
}

CATACLYSM_FOLLOWING_GADGET_TEST(FCataclysmFollowingGadgetWallTest,
	"Cataclysm.FollowingGadgets.ARingPlaceBeyondAWallIsDrawnBackToThePlayersSide")
{
	using namespace CataclysmFollowingGadgetTest;
	// A WALL WITH ITS NEAR FACE 1.5 m EAST OF THE PLAYER. One turret starts 10 m north, with nothing between it and the
	// player, so it walks; alone, its place is 4 m east, beyond the wall. Drawn back to the player's side by its capsule
	// radius, the place is 1.2 m east, and the turret ends there and never past the wall's face.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFollowingGadgetPlayer Player(World, FVector::ZeroVector);
	AActor* Wall = FollowingGadgetBlock(World, FVector(170.0f, 0.0f, 0.0f), FVector(20.0f, 300.0f, 300.0f));
	if (!TestTrue(TEXT("set-up: a possessed player and a wall"), Player.IsUsable() && Wall))
	{
		return false;
	}
	Player.Holds(/*bFollows=*/true, /*bCradle=*/false);
	ACataclysmMinion* Turret = FollowingGadgetTurretAt(Player.Character, FVector(0.0f, 10.0f * FollowingGadgetMetre, 0.0f));
	if (!TestNotNull(TEXT("set-up: a turret 10 m north"), Turret))
	{
		return false;
	}
	float FarthestEast = static_cast<float>(Turret->GetActorLocation().X);
	for (int32 Step = 0; Step < 40; ++Step)
	{
		FollowingGadgetStepAndFrames(Turret);
		FarthestEast = FMath::Max(FarthestEast, static_cast<float>(Turret->GetActorLocation().X));
	}
	const FVector Place(150.0f - Turret->GetCapsuleComponent()->GetScaledCapsuleRadius(), 0.0f, 0.0f);
	TestEqual(TEXT("it ends at its place drawn back to the player's side of the wall, 1.2 m east"),
			  static_cast<float>(FVector::Dist2D(Turret->GetActorLocation(), Place)), 0.0f,
			  ACataclysmMinion::GadgetRingArriveWithinCm);
	TestTrue(*FString::Printf(TEXT("and never past the wall's near face: at most %.0f cm east"), FarthestEast),
			 FarthestEast < 150.0f);
	return true;
}

CATACLYSM_FOLLOWING_GADGET_TEST(FCataclysmFollowingGadgetClimbTest,
	"Cataclysm.FollowingGadgets.AFollowingGadgetClimbsAStepAndStandsOnIt")
{
	using namespace CataclysmFollowingGadgetTest;
	// THE OWNER'S ITEM 2. A FLOOR AT NOUGHT AND A STEP 50 cm HIGH FROM 10 m EAST. A turret stands on the low floor at the
	// origin and the player on the step 20 m east. The turret follows onto the step and ends with its bottom on the step's
	// top. Moved across the flat alone, it kept its first height and ended 50 cm inside the step.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFollowingGadgetPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player, a floor and a step"),
				  Player.IsUsable() && FollowingGadgetFloorAndStep(World)))
	{
		return false;
	}
	ACataclysmMinion* Turret = FollowingGadgetTurretAt(Player.Character, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: a turret"), Turret))
	{
		return false;
	}
	Turret->SetActorLocation(FVector(0.0f, 0.0f, Turret->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	if (!TestEqual(TEXT("set-up: it stands on the low floor"), FollowingGadgetBottomZ(Turret), 0.0f, 0.5f))
	{
		return false;
	}
	Player.Holds(/*bFollows=*/true, /*bCradle=*/false);
	Player.StandAt(20.0f * FollowingGadgetMetre, 0.0f, 50.0f);
	for (int32 Step = 0; Step < 60; ++Step)
	{
		FollowingGadgetStepAndFrames(Turret);
	}
	TestTrue(*FString::Printf(TEXT("set-up: it walked onto the step: %.0f cm east"), Turret->GetActorLocation().X),
			 Turret->GetActorLocation().X > 1100.0f);
	TestEqual(TEXT("it stands on the step's top, 50 cm up"), FollowingGadgetBottomZ(Turret), 50.0f, 5.0f);
	return true;
}

CATACLYSM_FOLLOWING_GADGET_TEST(FCataclysmFollowingGadgetDescendTest,
	"Cataclysm.FollowingGadgets.AFollowingGadgetWalksDownAStepAndStandsOnIt")
{
	using namespace CataclysmFollowingGadgetTest;
	// THE SAME FLOOR AND STEP. A turret stands on the step 20 m east and the player on the low floor at the origin. The
	// turret follows down and ends with its bottom on the low floor. A test world does not tick the gadget's movement, so
	// nothing else brings it down.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFollowingGadgetPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player, a floor and a step"),
				  Player.IsUsable() && FollowingGadgetFloorAndStep(World)))
	{
		return false;
	}
	Player.StandAt(0.0f, 0.0f, 0.0f);
	ACataclysmMinion* Turret = FollowingGadgetTurretAt(Player.Character, FVector(20.0f * FollowingGadgetMetre, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a turret"), Turret))
	{
		return false;
	}
	Turret->SetActorLocation(
		FVector(20.0f * FollowingGadgetMetre, 0.0f, 50.0f + Turret->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	if (!TestEqual(TEXT("set-up: it stands on the step"), FollowingGadgetBottomZ(Turret), 50.0f, 0.5f))
	{
		return false;
	}
	Player.Holds(/*bFollows=*/true, /*bCradle=*/false);
	for (int32 Step = 0; Step < 60; ++Step)
	{
		FollowingGadgetStepAndFrames(Turret);
	}
	TestTrue(*FString::Printf(TEXT("set-up: it walked off the step: %.0f cm east"), Turret->GetActorLocation().X),
			 Turret->GetActorLocation().X < 1000.0f);
	TestEqual(TEXT("it stands on the low floor"), FollowingGadgetBottomZ(Turret), 0.0f, 5.0f);
	return true;
}

CATACLYSM_FOLLOWING_GADGET_TEST(FCataclysmFollowingGadgetPlacedTest,
	"Cataclysm.FollowingGadgets.AGadgetPlacedAboveRaisedGroundStandsOnItsTop")
{
	using namespace CataclysmFollowingGadgetTest;
	// A FLOOR AT NOUGHT AND A PLATFORM WITH ITS TOP 80 cm UP. Two turrets are placed at the caster's height, their centres
	// 96 cm up, as a placing held at the caster's height puts them: their bottoms at 51 cm. The one over the platform,
	// 29 cm inside it, stands on its top; the one over the bare floor stands on the floor.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFollowingGadgetPlayer Player(World, FVector::ZeroVector);
	const bool bBuilt =
		FollowingGadgetBlock(World, FVector(0.0f, 0.0f, -20.0f), FVector(4000.0f, 4000.0f, 20.0f))
		&& FollowingGadgetBlock(World, FVector(1000.0f, 0.0f, 40.0f), FVector(200.0f, 200.0f, 40.0f));
	if (!TestTrue(TEXT("set-up: a possessed player, a floor and a platform"), Player.IsUsable() && bBuilt))
	{
		return false;
	}
	ACataclysmMinion* OnPlatform = FollowingGadgetTurretAt(Player.Character, FVector(1000.0f, 0.0f, 96.0f));
	ACataclysmMinion* OnFloor = FollowingGadgetTurretAt(Player.Character, FVector(-1000.0f, 0.0f, 96.0f));
	if (!TestTrue(TEXT("set-up: two turrets"), OnPlatform && OnFloor))
	{
		return false;
	}
	TestEqual(TEXT("the one over the platform stands on its top, 80 cm up"), FollowingGadgetBottomZ(OnPlatform), 80.0f,
			  5.0f);
	TestEqual(TEXT("the one over the bare floor stands on the floor"), FollowingGadgetBottomZ(OnFloor), 0.0f, 5.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
