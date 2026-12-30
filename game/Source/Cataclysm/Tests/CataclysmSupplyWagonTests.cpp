// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AssetCompilingManager.h"
#include "Character/CataclysmBeaconCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmSupplyWagon.h"
#include "Dungeon/CataclysmSupplyWagonLook.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Interface/CataclysmFloorMap.h"
#include "Items/CataclysmDroppedItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/SoftObjectPath.h"

/**
 * War_Supply_Lines: "A supply cart must be escorted to the end of the dungeon. If the cart is destroyed, you lose." The
 * coordinating session's figures of 2026-12-23, recorded in `docs/DECISIONS.md` under that date.
 *
 * NO WORLD HERE IS TICKED. The wagon rolls because a test calls its `Step`, the rules' beat is `ACataclysmDungeonGameMode::Tick`,
 * and nobody walks or thinks unless a test says so.
 *
 * Helper names carry the subject, so no unity build meets two of one name.
 */
namespace CataclysmSupplyWagonTest
{
	using Wagon = ACataclysmSupplyWagon;
	const FName WagonRow(UCataclysmDungeonModifierEffects::SupplyLinesKey);

	/** A begun world with a possessed player and the dungeon game mode, and an empire's run when a test asks for one. */
	struct FWagonScene
	{
		UWorld* World = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;
		UCataclysmEmpireRun* Run = nullptr;

		~FWagonScene()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}

		Wagon* Now() const { return Mode ? Mode->SupplyWagonNow() : nullptr; }
		void Beat() const { Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks); }
	};

	bool BuildWagonScene(FAutomationTestBase& Test, FWagonScene& Scene)
	{
		Scene.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("set-up: a test world"), Scene.World))
		{
			return false;
		}
		ACataclysmPlayerState* PlayerState = Scene.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Scene.World->SpawnActor<APlayerController>();
		Scene.Player = Scene.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		Scene.Mode = Scene.World->SpawnActor<ACataclysmDungeonGameMode>();
		if (!Test.TestTrue(TEXT("set-up: a player and a dungeon"), PlayerState && Controller && Scene.Player && Scene.Mode))
		{
			return false;
		}
		Controller->SetPlayerState(PlayerState);
		Controller->Possess(Scene.Player);
		Scene.Mode->StartPlay();
		Scene.Mode->ImpRarityStep = 0;
		return true;
	}

	/** Floor 2 of a dungeon with no end that carries `Rows`, its own creatures cleared. */
	bool BuildWagonFloor(FAutomationTestBase& Test, FWagonScene& Scene, const TArray<FName>& Rows = {WagonRow})
	{
		if (!BuildWagonScene(Test, Scene))
		{
			return false;
		}
		Scene.Mode->DungeonModifiers = Rows;
		if (!Test.TestTrue(TEXT("set-up: floor 2 was reached"), Scene.Mode->GoToFloor(2))
			|| !Test.TestNotNull(TEXT("set-up: it has a wagon"), Scene.Now())
			|| !Test.TestNotNull(TEXT("set-up: that can be struck"), Scene.Now()->BodyNow()))
		{
			return false;
		}
		Scene.Mode->ClearFloorEnemies();
		return true;
	}

	/** An ordinary dungeon of `Floors` floors on an empire's map that carries Supply Lines, entered. */
	bool EnterWagonDungeon(FAutomationTestBase& Test, FWagonScene& Scene, int32 Floors)
	{
		if (!BuildWagonScene(Test, Scene))
		{
			return false;
		}
		Scene.Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
		Scene.Run->Begin(1, ECataclysmSurgeMode::Static, 0);
		Scene.Run->AdvanceDay();
		Scene.Run->Dungeons.Empty();
		if (!Test.TestTrue(TEXT("set-up: the run has a map and a clock"), Scene.Run->Map && Scene.Run->Clock))
		{
			return false;
		}
		Scene.Run->Clock->Timers.Empty();
		Scene.Mode->SetEmpireRunForTests(Scene.Run);
		const FCataclysmCity* City = Scene.Run->Map->Cities.FindByPredicate([](const FCataclysmCity& One)
		{
			return One.Tier == ECataclysmCityTier::Outpost && !One.bFallen;
		});
		if (!Test.TestNotNull(TEXT("set-up: an Outpost stands"), City))
		{
			return false;
		}
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = Scene.Run->NextDungeonId++;
		Dungeon.Type = ECataclysmDungeonType::Basic;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		Dungeon.CityId = City->CityId;
		Dungeon.CityTier = City->Tier;
		Dungeon.Floors = Floors;
		Dungeon.ResolveDays = 40.0f;
		Dungeon.SpawnedDay = Scene.Run->Day();
		Dungeon.DefenceDamage = 1.0f;
		Dungeon.PopulationDamage = 1.0f;
		Dungeon.Modifiers = {WagonRow};
		Scene.Run->Dungeons.Add(Dungeon);
		return Test.TestTrue(TEXT("set-up: with its timer"),
							 Scene.Run->Clock->AddDungeon(Dungeon.DungeonId, Dungeon.Floors)
								 && Scene.Run->Clock->SetResolveDays(Dungeon.DungeonId, Dungeon.ResolveDays))
			&& Test.TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(Dungeon.DungeonId))
			&& Test.TestNotNull(TEXT("set-up: its first floor has a wagon"), Scene.Now());
	}

	/** `Seconds` of the wagon. The player goes with it, or stands where they are. */
	void RollTheWagon(const FWagonScene& Scene, float Seconds, bool bWithIt = true)
	{
		constexpr float StepSeconds = 0.1f;
		for (int32 Step = FMath::RoundToInt(Seconds / StepSeconds); Step > 0 && Scene.Now(); --Step)
		{
			if (bWithIt)
			{
				Scene.Player->SetActorLocation(Scene.Now()->GroundPlace() + FVector(0.0, 0.0, 100.0));
			}
			Scene.Now()->Step(StepSeconds, Scene.Player);
		}
	}

	/** Goes with the wagon until it does `Wanted`, five minutes at most. */
	bool RollTheWagonUntil(const FWagonScene& Scene, ECataclysmWagonState Wanted)
	{
		for (int32 Second = 0; Second < 300 && Scene.Now() && Scene.Now()->StateNow() != Wanted; ++Second)
		{
			RollTheWagon(Scene, 1.0f);
		}
		return Scene.Now() && Scene.Now()->StateNow() == Wanted;
	}

	/** A point on the ground `Cm` before the wagon's middle. */
	FVector BeforeTheWagon(const FWagonScene& Scene, float Cm)
	{
		return Scene.Now()->GroundPlace() + Scene.Now()->GetActorForwardVector() * Cm;
	}

	/** An ordinary creature of the monsters' side with this much health and a blow of nought. */
	ACataclysmEnemyCharacter* WagonStandIn(UWorld* World, const FVector& Ground)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made =
			World->SpawnActor<ACataclysmEnemyCharacter>(Ground + FVector(0.0, 0.0, 95.0), FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(1000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	float WagonReads(const AActor* Whom, const FGameplayAttribute& What)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Whom);
		return Its ? Its->GetNumericAttribute(What) : -1.0f;
	}
	float WagonHealthOf(const AActor* Whom) { return WagonReads(Whom, UCataclysmVitalAttributeSet::GetHealthAttribute()); }

	void SetTheWagonsShare(const FWagonScene& Scene, float Share)
	{
		UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Scene.Now()->BodyNow());
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
									 Share * Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
	}

	/** A monster destroys the wagon, which is told of it by its next step. */
	bool DestroyTheWagon(FAutomationTestBase& Test, const FWagonScene& Scene)
	{
		ACataclysmEnemyCharacter* By = WagonStandIn(Scene.World, BeforeTheWagon(Scene, 300.0f));
		if (!Test.TestNotNull(TEXT("set-up: a monster"), By))
		{
			return false;
		}
		ACataclysmSupplyWagonCharacter* Body = Scene.Now()->BodyNow();
		UCataclysmTargeting::AbilitySystemOf(Body)->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
		UCataclysmSkillEffects::ApplyDirectDamage(By, Body, 100000.0f);
		RollTheWagon(Scene, 0.1f);
		return Test.TestTrue(TEXT("the wagon is destroyed"), Scene.Now()->StateNow() == ECataclysmWagonState::Destroyed);
	}

	FString WagonPanelLine(const FWagonScene& Scene) { return Scene.Mode->LiveCountsForTheFloor().FindRef(WagonRow); }

	/** What the panel says of the way it takes. */
	FString WagonWayWords(const FWagonScene& Scene)
	{
		const TCHAR* Names[3] = {TEXT("shortest"), TEXT("middle"), TEXT("longest")};
		return FString::Printf(TEXT("it takes the %s way, %d m"), Names[static_cast<int32>(Scene.Mode->SupplyWagonWayNow())],
							   FMath::RoundToInt(Scene.Now()->WayLengthCm() / 100.0f));
	}
	bool WagonHoldsTheStairs(const FWagonScene& Scene) { return Scene.Mode->StairsSealedBy().Contains(WagonRow); }

	int32 WagonRewardLying(UWorld* World)
	{
		int32 Lying = 0;
		for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
		{
			Lying += It->bAPlacedBossesGuaranteedItem ? 1 : 0;
		}
		return Lying;
	}
}

#define CATACLYSM_WAGON_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

/**
 * IT ROLLS AT 2.5 M A SECOND WHILE THE PLAYER IS WITHIN 12 M, STANDS OTHERWISE, AND THE STAIRS OPEN ONCE IT IS WITHIN 12 M
 * OF THEM. The panel says what it does, the map marks it and the bar over it has its name.
 */
CATACLYSM_WAGON_TEST(FCataclysmWagonRollsTest,
	"Cataclysm.SupplyWagon.ItRollsWhileThePlayerIsWithTheWagonAndTheStairsOpenWhenItIsThere")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	if (!BuildWagonFloor(*this, Scene))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: the row counts as built"),
			 UCataclysmDungeonModifierEffects::BuiltStateOf(WagonRow) == ECataclysmModifierBuilt::Built);
	TestTrue(TEXT("its way is longer than the stairs ask for"), Scene.Now()->WayLengthCm() > 2.0f * Wagon::AtTheWayOutWithinCm);
	TestTrue(TEXT("it holds the stairs"), WagonHoldsTheStairs(Scene));
	TestEqual(TEXT("the bar over it names it"), UCataclysmCombatOverlay::SupplyWagonTextFor(Scene.Now()->BodyNow()),
			  FString(TEXT("Supply Wagon")));

	// THIRTEEN METRES OFF IT STANDS, ELEVEN OFF IT ROLLS.
	const FVector Begins = Scene.Now()->GroundPlace();
	Scene.Player->SetActorLocation(Begins + FVector(1300.0, 0.0, 100.0));
	RollTheWagon(Scene, 2.0f, /*bWithIt=*/false);
	TestEqual(TEXT("**with the player 13 m off it stands**"), Scene.Now()->WalkedCm(), 0.0f, 0.1f);
	TestEqual(TEXT("and the panel says why"), WagonPanelLine(Scene),
			  TEXT("supply lines: the wagon waits for you to come within 12 m, 100% of its health left; ") + WagonWayWords(Scene)
				  + TEXT("; the stairs open when it is there"));
	Scene.Player->SetActorLocation(Begins + FVector(1100.0, 0.0, 100.0));
	RollTheWagon(Scene, 0.4f, /*bWithIt=*/false);
	TestEqual(TEXT("**with the player 11 m off it rolls**"), Scene.Now()->WalkedCm(), 100.0f, 1.0f);

	FVector2D Before;
	FVector2D After;
	TestTrue(TEXT("the map marks it"), UCataclysmFloorMap::SupplyWagonToMark(*Scene.Mode, Before));
	RollTheWagon(Scene, 4.0f);
	TestEqual(TEXT("**four seconds are ten metres**"), Scene.Now()->WalkedCm(), 1100.0f, 5.0f);
	TestTrue(TEXT("what can be struck goes with it"),
			 FVector::Dist2D(Scene.Now()->BodyNow()->GetActorLocation(), Scene.Now()->GroundPlace()) < 5.0);
	TestTrue(TEXT("and so does its mark"), UCataclysmFloorMap::SupplyWagonToMark(*Scene.Mode, After)
				 && FVector2D::Distance(Before, After) > 1.0);

	// TO THE WAY OUT.
	for (int32 Step = 0; Step < 3000 && !Scene.Now()->IsAtTheWayOut(); ++Step)
	{
		TestTrue(TEXT("the stairs stay shut on the way"), WagonHoldsTheStairs(Scene));
		RollTheWagon(Scene, 0.5f);
	}
	TestTrue(TEXT("it came within 12 m of the way out"), Scene.Now()->IsAtTheWayOut());
	TestFalse(TEXT("**and the stairs are open**"), WagonHoldsTheStairs(Scene));
	TestTrue(TEXT("it goes on to the end"), RollTheWagonUntil(Scene, ECataclysmWagonState::AtTheWayOut));
	TestFalse(TEXT("where the panel names no way any more"), WagonPanelLine(Scene).Contains(TEXT("it takes")));
	return true;
}

/**
 * IT TAKES ONE OF THE FLOOR'S WAYS AND NOT ALWAYS THE SHORTEST, the panel names it and the map draws what is left of it. The
 * owner, 2026-12-24. Which ways a floor has, and that each has the same chance: `Cataclysm.FloorWays`.
 */
CATACLYSM_WAGON_TEST(FCataclysmWagonWaysTest,
	"Cataclysm.SupplyWagon.TheWagonTakesTheShortestTheMiddleOrTheLongestWayAndTheMapDrawsIt")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	if (!BuildWagonFloor(*this, Scene))
	{
		return false;
	}
	TSet<int32> Seen;
	for (int32 Floor = 3; Floor <= 40 && Seen.Num() < 3; ++Floor)
	{
		if (!TestTrue(TEXT("set-up: the next floor"), Scene.Mode->GoToFloor(Floor))
			|| !TestNotNull(TEXT("set-up: with the wagon"), Scene.Now()))
		{
			return false;
		}
		const int32 Which = static_cast<int32>(Scene.Mode->SupplyWagonWayNow());
		if (Seen.Contains(Which))
		{
			continue;
		}
		Seen.Add(Which);
		Scene.Mode->ClearFloorEnemies();
		RollTheWagon(Scene, 0.4f);
		TestTrue(TEXT("the panel names the way"), WagonPanelLine(Scene).Contains(WagonWayWords(Scene)));

		// THE LINE ON THE MAP BEGINS AT THE WAGON, ENDS AT THE WAY OUT AND IS AS LONG AS THE WAY THAT IS LEFT.
		const TArray<FVector2D> Line = UCataclysmFloorMap::SupplyWagonWayToMark(*Scene.Mode);
		FVector2D Marked;
		if (!TestTrue(TEXT("the map draws its way"), Line.Num() >= 2 && UCataclysmFloorMap::SupplyWagonToMark(*Scene.Mode, Marked)))
		{
			continue;
		}
		TestTrue(TEXT("from where it is"), Line[0].Equals(Marked, 0.05));
		TestTrue(TEXT("to the way out"), Line.Last().Equals(FVector2D(Scene.Mode->CurrentFloor->GetPlan().Exit), 0.05));
		TestEqual(TEXT("all that is left"), FCataclysmFloorWay::LengthOf(Line) * FCataclysmFloorGenerator::CellSizeCm,
				  static_cast<double>(Scene.Now()->WayLengthCm() - Scene.Now()->WalkedCm()), 10.0);
	}
	TestEqual(TEXT("**within 38 floors it took the shortest, the middle and the longest**"), Seen.Num(), 3);

	// A LINE IS CUT AT THE MAP'S SQUARE.
	const FCataclysmFloorMapLayout Layout = UCataclysmFloorMap::LayoutFor(FVector2D(1920.0, 1080.0));
	FVector2D From = Layout.Centre;
	FVector2D To = Layout.Centre + FVector2D(Layout.HalfSide * 4.0, Layout.HalfSide * 2.0);
	TestTrue(TEXT("from inside to outside"), UCataclysmFloorMap::ClipLineToArea(From, To, Layout));
	TestTrue(TEXT("it ends on the edge"), To.Equals(Layout.Centre + FVector2D(Layout.HalfSide, Layout.HalfSide * 0.5), 0.01));
	From = Layout.Centre + FVector2D(Layout.HalfSide * 2.0, -10.0);
	To = Layout.Centre + FVector2D(Layout.HalfSide * 2.0, 10.0);
	TestFalse(TEXT("beside it there is nothing"), UCataclysmFloorMap::ClipLineToArea(From, To, Layout));
	return true;
}

/**
 * SHUT STAIRS NEVER HOLD THE PLAYER: a creature that stands in the wagon's way, and then a set-down object, holds it ten
 * seconds, and then it is set past it. The coordinating session, 2026-12-23.
 */
CATACLYSM_WAGON_TEST(FCataclysmWagonHeldUpTest,
	"Cataclysm.SupplyWagon.ACreatureOrAnObjectInItsWayHoldsTheWagonTenSecondsAtMost")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	if (!BuildWagonFloor(*this, Scene))
	{
		return false;
	}
	RollTheWagon(Scene, 2.0f);

	for (const bool bCreature : {true, false})
	{
		const FString Which = bCreature ? TEXT("a creature") : TEXT("a set-down object");
		const FVector Ahead = BeforeTheWagon(Scene, 400.0f);
		AActor* InTheWay = nullptr;
		if (bCreature)
		{
			InTheWay = WagonStandIn(Scene.World, Ahead);
		}
		else if (AActor* Thing = Scene.World->SpawnActor<AActor>())
		{
			UBoxComponent* Solid = NewObject<UBoxComponent>(Thing);
			Solid->InitBoxExtent(FVector(60.0f, 60.0f, 100.0f));
			Solid->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Solid->SetCollisionObjectType(ECC_WorldStatic);
			Solid->SetCollisionResponseToAllChannels(ECR_Block);
			Thing->SetRootComponent(Solid);
			Solid->RegisterComponent();
			Thing->SetActorLocation(Ahead + FVector(0.0, 0.0, 100.0));
			InTheWay = Thing;
		}
		if (!TestNotNull(Which + TEXT(" was set in its way"), InTheWay))
		{
			return false;
		}

		RollTheWagon(Scene, 2.0f);
		const float HeldAt = Scene.Now()->WalkedCm();
		TestTrue(Which + TEXT(": **it is held up**"), Scene.Now()->StateNow() == ECataclysmWagonState::Blocked);
		RollTheWagon(Scene, 7.0f);
		TestEqual(Which + TEXT(": nine seconds on it stands there still"), Scene.Now()->WalkedCm(), HeldAt, 0.1f);
		RollTheWagon(Scene, 3.0f);
		TestTrue(FString::Printf(TEXT("%s: **twelve seconds on it is past it** (%.0f cm further)"), *Which,
								 Scene.Now()->WalkedCm() - HeldAt), Scene.Now()->WalkedCm() - HeldAt > 300.0f);
		InTheWay->Destroy();
	}
	TestTrue(TEXT("**and it arrives**"), RollTheWagonUntil(Scene, ECataclysmWagonState::AtTheWayOut));
	return true;
}

/**
 * A CREATURE BESIDE ITS WAY HOLDS IT WITH AN ARM, though its capsule is clear of it. Issue #3032: the arms are in no physics
 * scene, so the wagon asks for them itself. The same creature at the same place without a model does not hold it.
 */
CATACLYSM_WAGON_TEST(FCataclysmWagonHeldByAnArmTest, "Cataclysm.SupplyWagon.AnArmInItsWayHoldsTheWagonAsABodyDoes")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	USkeletalMesh* const Model = Cast<USkeletalMesh>(FSoftObjectPath(ACataclysmPlayerCharacter::BodyMeshPath).TryLoad());
	FAssetCompilingManager::Get().FinishAllCompilation();
	if (!TestNotNull(TEXT("set-up: the mannequin"), Model) || !BuildWagonFloor(*this, Scene))
	{
		return false;
	}
	RollTheWagon(Scene, 2.0f);

	for (const bool bWithArms : {false, true})
	{
		const FString Which = bWithArms ? TEXT("with arms") : TEXT("without a model");
		ACataclysmEnemyCharacter* const Beside = WagonStandIn(Scene.World, BeforeTheWagon(Scene, 250.0f));
		if (!TestNotNull(TEXT("set-up: a creature"), Beside))
		{
			return false;
		}
		Beside->GetCapsuleComponent()->SetCapsuleSize(10.0f, 10.0f);
		Beside->GetMesh()->SetSkeletalMesh(Model);

		// ITS HAND HALF A METRE FROM THE MIDDLE OF THE WAY, and the rest of it farther out on the wagon's right. The wagon looks
		// 80 cm to each side.
		const FVector Right = Scene.Now()->GetActorRightVector();
		const auto Arm = [Beside]() { return Beside->GetMesh()->GetSocketLocation(TEXT("hand_r")) - Beside->GetActorLocation(); };
		Beside->SetActorRotation(FRotator(0.0, (-Right).Rotation().Yaw - Arm().Rotation().Yaw, 0.0));
		const FVector Hand = BeforeTheWagon(Scene, 250.0f) + Right * 50.0 + FVector(0.0, 0.0, 95.0);
		Beside->SetActorLocation(Hand - Arm());
		const double AsideCm = FVector::DotProduct(Beside->GetActorLocation() - Scene.Now()->GroundPlace(), Right);
		TestTrue(FString::Printf(TEXT("set-up: its capsule stands clear of the way (%.0f cm aside)"), AsideCm), AsideCm > 95.0);
		if (!bWithArms)
		{
			Beside->GetMesh()->SetSkeletalMesh(nullptr);
		}

		const float From = Scene.Now()->WalkedCm();
		RollTheWagon(Scene, 1.0f);
		const float Rolled = Scene.Now()->WalkedCm() - From;
		TestEqual(FString::Printf(TEXT("%s: whether it holds the wagon (%.0f cm rolled)"), *Which, Rolled),
				  Scene.Now()->StateNow() == ECataclysmWagonState::Blocked, bWithArms);
		TestEqual(FString::Printf(TEXT("%s: whether the wagon rolled two metres"), *Which), Rolled > 200.0f, !bWithArms);
		Beside->Destroy();
	}
	return true;
}

/** A SHUT BARRIER OF LIGHTFORGED WALLS HOLDS IT FOR AS LONG AS IT IS SHUT: it is never set past one. */
CATACLYSM_WAGON_TEST(FCataclysmWagonBarrierTest,
	"Cataclysm.SupplyWagon.TheWagonWaitsBeforeAShutBarrierAndIsNeverSetPastIt")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	if (!BuildWagonScene(*this, Scene))
	{
		return false;
	}
	Scene.Mode->DungeonModifiers = {FName(UCataclysmDungeonModifierEffects::LightforgedWallsKey), WagonRow};
	bool bWaits = false;
	for (int32 Seed = 1; Seed <= 20 && !bWaits; ++Seed)
	{
		Scene.Mode->DungeonSeed = Seed;
		if (!Scene.Mode->GoToFloor(2) || !Scene.Now() || Scene.Mode->FloorSectionsNow().SectionCount() < 2)
		{
			continue;
		}
		Scene.Mode->ClearFloorEnemies();
		bWaits = RollTheWagonUntil(Scene, ECataclysmWagonState::WaitsForABarrier);
	}
	if (!TestTrue(TEXT("**on one of twenty floors a shut barrier is before it**"), bWaits))
	{
		return false;
	}
	const float WaitsAt = Scene.Now()->WalkedCm();
	RollTheWagon(Scene, 30.0f);
	TestEqual(TEXT("**half a minute later it stands there still**"), Scene.Now()->WalkedCm(), WaitsAt, 0.1f);
	TestTrue(TEXT("and it has not reached the way out"), WaitsAt < Scene.Now()->WayLengthCm());
	return true;
}

/**
 * ONE BLOW TAKES A TENTH OF ITS HEALTH AT MOST, and only a monster's: neither the floor's dangers, nor damage over time, nor
 * the player take any. Its health is what three ordinary enemies deal in twenty seconds.
 */
CATACLYSM_WAGON_TEST(FCataclysmWagonBlowTest,
	"Cataclysm.SupplyWagon.OneBlowTakesATenthAtMostAndOnlyAMonstersBlowTakesAny")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	if (!BuildWagonFloor(*this, Scene))
	{
		return false;
	}
	ACataclysmSupplyWagonCharacter* Body = Scene.Now()->BodyNow();
	const float Most = WagonReads(Body, UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	TestEqual(TEXT("it has the health the rule gives it"), Most, Scene.Mode->SupplyWagonFullHealth(), 1.0f);
	TestTrue(TEXT("which is some"), Most > 100.0f);
	TestEqual(TEXT("and is whole"), WagonHealthOf(Body), Most, 1.0f);

	ACataclysmEnemyCharacter* Monster = WagonStandIn(Scene.World, BeforeTheWagon(Scene, 300.0f));
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmBeaconCharacter* Danger = Scene.World->SpawnActor<ACataclysmBeaconCharacter>(
		BeforeTheWagon(Scene, 600.0f), FRotator::ZeroRotator, Spawn);
	if (!TestTrue(TEXT("set-up: a monster and a floor's danger"), Monster && Danger))
	{
		return false;
	}
	Danger->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));

	UCataclysmSkillEffects::ApplyDirectDamage(Monster, Body, 100.0f * Most);
	TestEqual(TEXT("**a blow of a hundred times its health takes a tenth**"), WagonHealthOf(Body), 0.9f * Most, 1.0f);
	const float Small = WagonHealthOf(Body);
	UCataclysmSkillEffects::ApplyDirectDamage(Monster, Body, 0.02f * Most);
	TestTrue(TEXT("CONTROL: a small one takes what it deals"),
			 WagonHealthOf(Body) < Small && WagonHealthOf(Body) > Small - 0.05f * Most);

	const float Left = WagonHealthOf(Body);
	UCataclysmSkillEffects::ApplyDirectDamage(Danger, Body, Most);
	TestEqual(TEXT("**the floor's own danger takes nothing**"), WagonHealthOf(Body), Left, 0.1f);
	UCataclysmSkillEffects::ApplyDirectDamage(Scene.Player, Body, Most);
	TestEqual(TEXT("**nor does the player**"), WagonHealthOf(Body), Left, 0.1f);
	UCataclysmSkillEffects::ApplyBurn(Monster, Body, /*HitDamage=*/Most, /*bScalesWithInstigator=*/false);
	CataclysmTestWorld::RunClock(Scene.World, 1.5f);
	TestEqual(TEXT("**nor does a burn a monster laid**"), WagonHealthOf(Body), Left, 0.1f);

	const float MonstersHealth = WagonHealthOf(Monster);
	UCataclysmSkillEffects::ApplyDirectDamage(Scene.Player, Monster, 400.0f);
	TestTrue(TEXT("CONTROL: a blow on anybody else is not limited"), WagonHealthOf(Monster) < MonstersHealth - 150.0f);
	return true;
}

/**
 * AN ENEMY GOES FOR THE NEAREST, THE WAGON INCLUDED; ONE THE PLAYER STRUCK IN THE LAST FIVE SECONDS GOES FOR THE PLAYER; A
 * BOSS NEVER GOES FOR THE WAGON, NOR DOES THE ENEMY BLOOD BOND BINDS; AND NOBODY DOES WHERE IT CANNOT BE HURT.
 */
CATACLYSM_WAGON_TEST(FCataclysmWagonChosenTest,
	"Cataclysm.SupplyWagon.AnEnemyGoesForTheWagonUntilThePlayerStrikesItAndABossNever")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	if (!BuildWagonFloor(*this, Scene))
	{
		return false;
	}
	RollTheWagon(Scene, 6.0f);
	// ALONG ITS OWN WAY, WHERE NO WALL STANDS BETWEEN: the enemy 3 m behind its middle, the player 8 m behind it.
	ACataclysmEnemyCharacter* Enemy = WagonStandIn(Scene.World, BeforeTheWagon(Scene, -300.0f));
	ACataclysmEnemyController* Brain = Enemy ? Cast<ACataclysmEnemyController>(Enemy->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: an enemy with a brain"), Brain))
	{
		return false;
	}
	Scene.Player->SetActorLocation(BeforeTheWagon(Scene, -800.0f) + FVector(0.0, 0.0, 100.0));
	AActor* const Body = Scene.Now()->BodyNow();
	TestTrue(TEXT("**it goes for the wagon, which is nearer**"), Brain->ChooseTarget() == Body);

	UCataclysmSkillEffects::ApplyDirectDamage(Scene.Player, Enemy, 10.0f);
	TestTrue(TEXT("**struck by the player, it goes for the player**"), Brain->ChooseTarget() == Scene.Player);
	Scene.World->TimeSeconds += 4.5;
	TestTrue(TEXT("4.5 seconds on it still does"), Brain->ChooseTarget() == Scene.Player);
	Scene.World->TimeSeconds += 1.0;
	TestTrue(TEXT("**5.5 seconds on it goes for the wagon again**"), Brain->ChooseTarget() == Body);

	Enemy->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
	if (TestTrue(TEXT("set-up: it is a boss now"), Enemy->IsBoss()))
	{
		TestTrue(TEXT("**a boss goes for the player**"), Brain->ChooseTarget() != Body);
	}
	Enemy->SetRarityStep(0);
	TestTrue(TEXT("CONTROL: no boss any more, it goes for the wagon"), Brain->ChooseTarget() == Body);
	Enemy->bBloodBonded = true;
	TestTrue(TEXT("**bound by Blood Bond, it leaves the wagon it was going for**"), Brain->ChooseTarget() != Body);
	Enemy->bBloodBonded = false;
	TestTrue(TEXT("CONTROL: bound no more, it goes for the wagon"), Brain->ChooseTarget() == Body);
	Scene.Now()->Deliver();
	TestTrue(TEXT("**nobody goes for it where nobody can hurt it**"), Brain->ChooseTarget() != Body);
	return true;
}

/**
 * ON A FLOOR WITH A BOSS IT STANDS BEFORE THE BOSS'S ROOM, WHERE NOBODY CAN HURT IT, UNTIL THE BOSS IS DEAD, AND ROLLS ON
 * THEN. The coordinating session, 2026-12-23: "so that nobody has to guard it during that fight".
 */
CATACLYSM_WAGON_TEST(FCataclysmWagonBossTest,
	"Cataclysm.SupplyWagon.TheWagonWaitsUnhurtBeforeTheRoomOfAFloorsBoss")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	if (!BuildWagonScene(*this, Scene))
	{
		return false;
	}
	Scene.Mode->DungeonModifiers = {WagonRow};
	Scene.Mode->DungeonSubType = ECataclysmDungeonSubType::Elite;
	if (!TestTrue(TEXT("set-up: an Elite floor was reached"), Scene.Mode->GoToFloor(2))
		|| !TestTrue(TEXT("set-up: its boss stands"), Scene.Mode->FloorBossSealsTheStairs())
		|| !TestTrue(TEXT("set-up: in a room of its own"), Scene.Mode->CurrentFloor->GetPlan().HasBossRoom())
		|| !TestNotNull(TEXT("set-up: and there is a wagon"), Scene.Now()))
	{
		return false;
	}
	// THE OTHER CREATURES ARE TAKEN AWAY, so that the boss alone is what it waits for.
	for (ACataclysmEnemyCharacter* One : TArray<ACataclysmEnemyCharacter*>(ObjectPtrDecay(Scene.Mode->FloorEnemies)))
	{
		if (IsValid(One) && One != Scene.Mode->FloorBossNow())
		{
			One->Destroy();
		}
	}
	Scene.Beat();
	if (!TestTrue(TEXT("**it comes to stand before the room**"), RollTheWagonUntil(Scene, ECataclysmWagonState::WaitsForTheBoss)))
	{
		return false;
	}
	const FCataclysmFloorPlan& Plan = Scene.Mode->CurrentFloor->GetPlan();
	TestFalse(TEXT("outside it"), Plan.IsInBossRoomOrItsWall(Scene.Mode->CurrentFloor->CellOfWorld(Scene.Now()->GroundPlace())));
	TestTrue(TEXT("**nobody can hurt it there**"), Scene.Now()->BodyNow()->bCannotBeHurt);
	TestTrue(TEXT("the stairs are shut"), WagonHoldsTheStairs(Scene));

	Scene.Mode->ClearFloorEnemies();
	Scene.Beat();
	TestFalse(TEXT("set-up: the boss is gone"), Scene.Mode->FloorBossSealsTheStairs());
	RollTheWagon(Scene, 0.5f);
	TestFalse(TEXT("**and with the boss gone it can be hurt again**"), Scene.Now()->BodyNow()->bCannotBeHurt);
	TestTrue(TEXT("**and rolls to the way out**"), RollTheWagonUntil(Scene, ECataclysmWagonState::AtTheWayOut));
	return true;
}

/** IT COMES ALONG BY THE STAIRS AS HURT AS IT WAS, AND A SAVE KEEPS ITS HEALTH AND ITS PLACE. */
CATACLYSM_WAGON_TEST(FCataclysmWagonFloorsTest,
	"Cataclysm.SupplyWagon.TheWagonKeepsItsDamageBetweenFloorsAndASaveKeepsItsHealthAndPlace")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	if (!BuildWagonFloor(*this, Scene))
	{
		return false;
	}
	SetTheWagonsShare(Scene, 0.4f);
	if (!TestTrue(TEXT("floor 3 was reached"), Scene.Mode->GoToFloor(3)) || !TestNotNull(TEXT("with the wagon"), Scene.Now()))
	{
		return false;
	}
	TestEqual(TEXT("**0.4 stayed 0.4**"), Scene.Now()->HealthShare(), 0.4f, 0.01f);
	TestEqual(TEXT("at the beginning of its way"), Scene.Now()->WalkedCm(), 0.0f, 0.1f);
	SetTheWagonsShare(Scene, 0.9f);
	if (!TestTrue(TEXT("floor 4 was reached"), Scene.Mode->GoToFloor(4)) || !TestNotNull(TEXT("with the wagon still"), Scene.Now()))
	{
		return false;
	}
	TestEqual(TEXT("**0.9 stayed 0.9**"), Scene.Now()->HealthShare(), 0.9f, 0.01f);

	Scene.Mode->ClearFloorEnemies();
	RollTheWagon(Scene, 4.0f);
	SetTheWagonsShare(Scene, 0.3f);
	const float Rolled = Scene.Now()->WalkedCm();
	const TArray<FVector> Way = Scene.Now()->WayYetToRoll();
	const FCataclysmSavedWalk Walk = Scene.Mode->WalkStateNow();
	TestTrue(TEXT("set-up: it has rolled"), Rolled > 500.0f);
	SetTheWagonsShare(Scene, 1.0f);
	RollTheWagon(Scene, 2.0f);
	Scene.Mode->RestoreWalkState(Walk);
	if (!TestNotNull(TEXT("the loaded floor has it"), Scene.Now()))
	{
		return false;
	}
	TestEqual(TEXT("**with the health it was saved with**"), Scene.Now()->HealthShare(), 0.3f, 0.01f);
	TestEqual(TEXT("**where it was saved**"), Scene.Now()->WalkedCm(), Rolled, 0.5f);
	const TArray<FVector> WayAgain = Scene.Now()->WayYetToRoll();
	bool bTheSame = Way.Num() == WayAgain.Num() && Way.Num() >= 2;
	for (int32 Index = 0; bTheSame && Index < Way.Num(); ++Index)
	{
		bTheSame = Way[Index].Equals(WayAgain[Index], 1.0);
	}
	TestTrue(TEXT("**on the way it was on**"), bTheSame);
	int32 Standing = 0;
	for (TActorIterator<ACataclysmSupplyWagonCharacter> It(Scene.World); It; ++It)
	{
		Standing += IsValid(*It) ? 1 : 0;
	}
	TestEqual(TEXT("and there is one of it"), Standing, 1);
	return true;
}

/** A HORDE ARENA HAS NO WAGON AND NOTHING THERE WAITS FOR ONE. CONTROL: the same dungeon with ordinary floors has one. */
CATACLYSM_WAGON_TEST(FCataclysmWagonHordeTest,
	"Cataclysm.SupplyWagon.AHordeArenaHasNoWagon")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	if (!BuildWagonScene(*this, Scene))
	{
		return false;
	}
	Scene.Mode->DungeonModifiers = {WagonRow};
	Scene.Mode->EnemyScale = 0.2f;
	if (!TestTrue(TEXT("set-up: an ordinary floor was reached"), Scene.Mode->GoToFloor(2)))
	{
		return false;
	}
	TestNotNull(TEXT("CONTROL: it has the wagon"), Scene.Now());

	Scene.Mode->DungeonSubType = ECataclysmDungeonSubType::Horde;
	if (!TestTrue(TEXT("a Horde floor was reached"), Scene.Mode->GoToFloor(3))
		|| !TestTrue(TEXT("set-up: it is one"), Scene.Mode->FloorBrief.bWaveWalksIn))
	{
		return false;
	}
	TestNull(TEXT("**it has no wagon**"), Scene.Now());
	TestFalse(TEXT("**and no stairs wait for one**"), WagonHoldsTheStairs(Scene));
	return true;
}

/**
 * DESTROYED, "YOU LOSE": four seconds later the walk is over, its days have run and the dungeon has resolved, as on a death,
 * and no day of a death is charged and no death is kept. CONTROL: until then the walk stands and the player has been told.
 */
CATACLYSM_WAGON_TEST(FCataclysmWagonLostTest,
	"Cataclysm.SupplyWagon.TheWagonsEndEndsTheDungeonWithoutTheCostOfADeath")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	if (!EnterWagonDungeon(*this, Scene, /*Floors=*/20)
		|| !TestTrue(TEXT("set-up: floor 3 was reached"), Scene.Mode->GoToFloor(3)) || !TestNotNull(TEXT("with the wagon"), Scene.Now()))
	{
		return false;
	}
	Scene.Mode->ClearFloorEnemies();
	const int32 DungeonId = Scene.Mode->EmpireDungeonId;
	const int32 DayItWillBe = Scene.Run->Day() + Scene.Run->DaysOwed();
	if (!TestTrue(TEXT("set-up: a death would cost days"), Scene.Run->DeathDayCost() > 0) || !DestroyTheWagon(*this, Scene))
	{
		return false;
	}
	TestTrue(TEXT("a wreck lies there"), Scene.Now()->Drawn()->ConditionNow() == ECataclysmWagonCondition::Broken);
	TestTrue(TEXT("the stairs are shut"), WagonHoldsTheStairs(Scene));

	Scene.Beat();
	TestEqual(TEXT("**the player is told**"), Scene.Player->DeathCostNoticeAt(static_cast<float>(Scene.World->GetTimeSeconds()) + 0.1f),
			  FString(TEXT("The supply wagon was destroyed. This dungeon is lost, and you return to the capital.")));
	TestEqual(TEXT("CONTROL: the walk stands for a moment"), Scene.Mode->EmpireDungeonId, DungeonId);

	CataclysmTestWorld::RunClock(Scene.World, ACataclysmDungeonGameMode::SupplyWagonLossSeconds + 0.5f);
	TestEqual(TEXT("**then it is over**"), Scene.Mode->EmpireDungeonId, static_cast<int32>(INDEX_NONE));
	TestNull(TEXT("**the dungeon has resolved and is off the map**"), Scene.Run->FindDungeon(DungeonId));
	TestEqual(TEXT("**its days have run and no more**"), Scene.Run->Day(), DayItWillBe);
	TestEqual(TEXT("**no death is kept**"), Scene.Run->LastDeathDaysCost, 0);
	TestFalse(TEXT("and the player lives"), UCataclysmSkillEffects::IsDead(Scene.Player));
	TestEqual(TEXT("the next dungeon has a whole wagon"), Scene.Mode->SupplyWagonHealthNow(), 1.0f, 0.001f);
	return true;
}

/**
 * A LOAD AFTER THE WAGON'S END FINDS THE DUNGEON AS LOST AS IT WAS: no wagon is placed, the last floor's stairs, which would
 * clear the dungeon, stay shut, and four seconds later it is over.
 */
CATACLYSM_WAGON_TEST(FCataclysmWagonLostAfterALoadTest,
	"Cataclysm.SupplyWagon.AfterALoadADungeonThatLostItsWagonCannotBeCleared")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	if (!EnterWagonDungeon(*this, Scene, /*Floors=*/2)
		|| !TestTrue(TEXT("set-up: the last floor was reached"), Scene.Mode->GoToFloor(2))
		|| !TestNotNull(TEXT("with the wagon"), Scene.Now()))
	{
		return false;
	}
	Scene.Mode->ClearFloorEnemies();
	const int32 DungeonId = Scene.Mode->EmpireDungeonId;
	if (!DestroyTheWagon(*this, Scene))
	{
		return false;
	}
	Scene.Mode->RestoreWalkState(Scene.Mode->WalkStateNow());
	Scene.Mode->ClearFloorEnemies();
	TestNull(TEXT("a load places no wagon"), Scene.Now());
	TestEqual(TEXT("set-up: it had no health left"), Scene.Mode->SupplyWagonHealthNow(), 0.0f);
	TestTrue(TEXT("**the stairs are shut**"), WagonHoldsTheStairs(Scene));

	Scene.Beat();
	TestTrue(TEXT("**and stay shut until the end**"), WagonHoldsTheStairs(Scene));
	TestEqual(TEXT("CONTROL: the walk stands for a moment"), Scene.Mode->EmpireDungeonId, DungeonId);
	CataclysmTestWorld::RunClock(Scene.World, ACataclysmDungeonGameMode::SupplyWagonLossSeconds + 0.5f);
	TestEqual(TEXT("**then it is over**"), Scene.Mode->EmpireDungeonId, static_cast<int32>(INDEX_NONE));
	TestNull(TEXT("**and the dungeon has resolved**"), Scene.Run->FindDungeon(DungeonId));
	return true;
}

/** WITH NO DUNGEON OF THE EMPIRE BOUND NOTHING ENDS: the stairs open, and the next floor has no wagon. */
CATACLYSM_WAGON_TEST(FCataclysmWagonLostNowhereTest,
	"Cataclysm.SupplyWagon.WhereNoWalkCanEndADestroyedWagonHoldsNoStairs")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	if (!BuildWagonFloor(*this, Scene) || !DestroyTheWagon(*this, Scene))
	{
		return false;
	}
	Scene.Beat();
	CataclysmTestWorld::RunClock(Scene.World, ACataclysmDungeonGameMode::SupplyWagonLossSeconds + 0.5f);
	TestFalse(TEXT("**the stairs are open**"), WagonHoldsTheStairs(Scene));
	TestEqual(TEXT("the panel says what happened"), WagonPanelLine(Scene), FString(TEXT("supply lines: the wagon was destroyed")));
	TestTrue(TEXT("floor 3 was reached"), Scene.Mode->GoToFloor(3));
	TestNull(TEXT("**and has none**"), Scene.Now());
	return true;
}

/** ON THE LAST FLOOR, ITS BOSS DEAD, IT IS DELIVERED, AND LEAVES TWO PIECES. Once. */
CATACLYSM_WAGON_TEST(FCataclysmWagonDeliveredTest,
	"Cataclysm.SupplyWagon.BroughtToTheEndOfTheDungeonTheWagonLeavesTwoPieces")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	if (!EnterWagonDungeon(*this, Scene, /*Floors=*/2))
	{
		return false;
	}
	Scene.Mode->ClearFloorEnemies();
	TestTrue(TEXT("on floor 1 it comes to the way out"), RollTheWagonUntil(Scene, ECataclysmWagonState::AtTheWayOut));
	Scene.Beat();
	TestEqual(TEXT("CONTROL: and leaves nothing there"), WagonRewardLying(Scene.World), 0);

	if (!TestTrue(TEXT("the last floor was reached"), Scene.Mode->GoToFloor(2)) || !TestNotNull(TEXT("with the wagon"), Scene.Now()))
	{
		return false;
	}
	Scene.Mode->ClearFloorEnemies();
	Scene.Beat();
	TestTrue(TEXT("until it is there it holds the stairs"), WagonHoldsTheStairs(Scene));
	for (int32 Second = 0; Second < 300 && Scene.Now()->StateNow() != ECataclysmWagonState::Delivered; ++Second)
	{
		RollTheWagon(Scene, 1.0f);
		Scene.Beat();
	}
	TestTrue(TEXT("**it is delivered**"), Scene.Now()->StateNow() == ECataclysmWagonState::Delivered);
	TestEqual(TEXT("**two pieces lie there**"), WagonRewardLying(Scene.World), 2);
	TestFalse(TEXT("**and the stairs are open**"), WagonHoldsTheStairs(Scene));
	TestTrue(TEXT("nobody can hurt it any more"), Scene.Now()->BodyNow()->bCannotBeHurt);
	Scene.Beat();
	TestEqual(TEXT("no more come"), WagonRewardLying(Scene.World), 2);

	// A LOAD FINDS IT DELIVERED AND PAYS NOTHING AGAIN.
	Scene.Mode->RestoreWalkState(Scene.Mode->WalkStateNow());
	Scene.Beat();
	TestTrue(TEXT("a load finds it delivered"), Scene.Now() && Scene.Now()->StateNow() == ECataclysmWagonState::Delivered);
	TestEqual(TEXT("**and pays nothing again**"), WagonRewardLying(Scene.World), 2);
	return true;
}

/**
 * ONLY ITS OWN WALK MOVES THE WAGON: a push, a pull and a steady pull of a monster and of the player leave it where it stands,
 * and nobody may change places with it. CONTROLS: a creature beside it is moved by each, and the wagon still rolls.
 */
CATACLYSM_WAGON_TEST(FCataclysmWagonUnmovedTest,
	"Cataclysm.SupplyWagon.NothingButItsOwnWalkMovesTheWagon")
{
	using namespace CataclysmSupplyWagonTest;
	using Effects = UCataclysmSkillEffects;
	FWagonScene Scene;
	if (!BuildWagonFloor(*this, Scene))
	{
		return false;
	}
	AActor* const Body = Scene.Now()->BodyNow();
	const FVector Aside = Scene.Now()->GroundPlace() + Scene.Now()->GetActorRightVector() * 300.0f;
	ACataclysmEnemyCharacter* Monster = WagonStandIn(Scene.World, Aside);
	ACataclysmEnemyCharacter* Other = WagonStandIn(Scene.World, BeforeTheWagon(Scene, 300.0f));
	if (!TestNotNull(TEXT("set-up: a monster"), Monster) || !TestNotNull(TEXT("set-up: another"), Other))
	{
		return false;
	}
	Other->SetHealth(100.0f);
	Other->SetRarityStep(0);
	const auto MovedBy = [](AActor* Whom, TFunctionRef<void()> What)
	{
		const FVector Was = Whom->GetActorLocation();
		What();
		return !Whom->GetActorLocation().Equals(Was, 0.1);
	};
	for (AActor* const By : {static_cast<AActor*>(Monster), static_cast<AActor*>(Scene.Player)})
	{
		const FString Whose = By == Monster ? TEXT("a monster's ") : TEXT("the player's ");
		TestFalse(*(Whose + TEXT("**push leaves it**")), MovedBy(Body, [&] { Effects::ApplyKnockback(By, Body, 200.0f); }));
		TestFalse(*(Whose + TEXT("**pull leaves it**")), MovedBy(Body, [&] { Effects::ApplyPull(By, Body, 200.0f); }));
		TestFalse(*(Whose + TEXT("**steady pull leaves it**")),
				  MovedBy(Body, [&] { Effects::DrawSteadily(By, Body, Aside, 50.0f); }));
	}
	TestFalse(TEXT("a plain shove leaves it"),
			  MovedBy(Body, [&] { UCataclysmMovement::MoveWithoutSticking(Body, FVector(0.0, 0.0, 50.0)); }));
	TestFalse(TEXT("**nobody may change places with it**"), UCataclysmMovementSkill::CanBeRelocatedByARow(Body));

	TestTrue(TEXT("CONTROL: the same shove moves a creature"),
			 MovedBy(Other, [&] { UCataclysmMovement::MoveWithoutSticking(Other, FVector(0.0, 0.0, 50.0)); }));
	TestTrue(TEXT("CONTROL: a push of the player's moves it"),
			 MovedBy(Other, [&] { Effects::ApplyKnockback(Scene.Player, Other, 50.0f); }));
	TestTrue(TEXT("CONTROL: and places may be changed with it"), UCataclysmMovementSkill::CanBeRelocatedByARow(Other));

	Monster->Destroy();
	Other->Destroy();
	TestTrue(TEXT("CONTROL: the wagon still rolls"), MovedBy(Body, [&] { RollTheWagon(Scene, 1.0f); }));
	return true;
}

/**
 * THE WHEELS TURN AS FAR AS THE WAGON ROLLS, FORWARD, and each condition has its own parts: the files' names are those
 * `tools/models/wagon_shapes.py` makes. No file is needed for it.
 */
CATACLYSM_WAGON_TEST(FCataclysmWagonPartsTest,
	"Cataclysm.SupplyWagon.ItsWheelsTurnAsFarAsItRollsAndEachConditionHasItsOwnParts")
{
	using Look = UCataclysmSupplyWagonLook;
	using ECondition = ECataclysmWagonCondition;
	const auto SeenIn = [](ECondition Condition)
	{
		TArray<FString> Names;
		for (const FCataclysmWagonPart& Part : Look::AllParts())
		{
			if (Part.SeenIn & (1u << static_cast<uint8>(Condition)))
			{
				Names.Add(Part.Name);
			}
		}
		// THEIR ORDER IN THE TABLE means nothing.
		Names.Sort();
		return FString::Join(Names, TEXT(" "));
	};
	TestEqual(TEXT("whole"), SeenIn(ECondition::Whole),
			  FString(TEXT("body cloth rope_left rope_right wheel_back_left wheel_back_right wheel_front_left wheel_front_right")));
	TestEqual(TEXT("damaged"), SeenIn(ECondition::Damaged),
			  FString(TEXT("body_damaged cloth_damaged rope_left rope_right wheel_back_left wheel_back_right_broken wheel_front_left wheel_front_right")));
	TestEqual(TEXT("broken"), SeenIn(ECondition::Broken), FString(TEXT("broken cloth_broken")));

	int32 Wheels = 0;
	for (const FCataclysmWagonPart& Part : Look::AllParts())
	{
		const FString Name(Part.Name);
		TestEqual(*(Name + TEXT(": its file")), Look::PathOf(Part),
				  FString::Printf(TEXT("/Game/Models/WarThings/SM_War_SupplyWagon_%s.SM_War_SupplyWagon_%s"), Part.Name, Part.Name));
		if (Name.Contains(TEXT("left")) || Name.Contains(TEXT("right")))
		{
			// LEFT IS -Y IN THE ENGINE.
			const double Side = Part.Whole.Y != 0.0 ? Part.Whole.Y : Part.Damaged.Y;
			TestTrue(*(Name + TEXT(": on its side")), Name.Contains(TEXT("left")) ? Side < 0.0 : Side > 0.0);
		}
		if (Part.WheelRadiusCm <= 0.0f)
		{
			TestTrue(*(Name + TEXT(": does not turn")), Look::PlaceOf(Part, ECondition::Whole, 100.0f).GetRotation().Equals(
														   Look::PlaceOf(Part, ECondition::Whole, 0.0f).GetRotation()));
			continue;
		}
		++Wheels;
		// A QUARTER OF ITS RIM ROLLED: what was its top is in front.
		const float Quarter = UE_PI * 0.5f * Part.WheelRadiusCm;
		TestTrue(*(Name + TEXT(": **its top goes forward**")),
				 Look::PlaceOf(Part, ECondition::Whole, Quarter).GetRotation().RotateVector(FVector::UpVector)
					 .Equals(FVector::ForwardVector, 0.001));
		TestEqual(*(Name + TEXT(": it stands on the floor")), Look::PlaceOf(Part, ECondition::Whole, Quarter).GetLocation().Z,
				  static_cast<double>(Part.WheelRadiusCm), 0.001);
	}
	TestEqual(TEXT("four wheels"), Wheels, 4);
	return true;
}

/**
 * IT LOOKS DAMAGED BELOW HALF ITS HEALTH and whole again above it, and of a floor's wagon only what belongs to its condition
 * is seen: the model where its files are, a box where they are not.
 */
CATACLYSM_WAGON_TEST(FCataclysmWagonLookTest,
	"Cataclysm.SupplyWagon.ItLooksDamagedBelowHalfItsHealthAndItsSoldiersFallWithIt")
{
	using namespace CataclysmSupplyWagonTest;
	FWagonScene Scene;
	if (!BuildWagonFloor(*this, Scene))
	{
		return false;
	}
	const auto LooksAt = [&](float Share)
	{
		SetTheWagonsShare(Scene, Share);
		RollTheWagon(Scene, 0.1f);
		return Scene.Now()->Drawn()->ConditionNow();
	};
	TestTrue(TEXT("CONTROL: whole at 51%"), LooksAt(0.51f) == ECataclysmWagonCondition::Whole);
	TestTrue(TEXT("**damaged at 49%**"), LooksAt(0.49f) == ECataclysmWagonCondition::Damaged);
	TestTrue(TEXT("whole again once it has mended"), LooksAt(0.8f) == ECataclysmWagonCondition::Whole);

	const UCataclysmSupplyWagonLook* Look = Scene.Now()->Drawn();
	TestEqual(TEXT("a box is seen where the model is not"), Look->StandInBox()->IsVisible(), !Look->HasItsModel());
	const auto OnlyItsOwnParts = [&](ECataclysmWagonCondition Condition)
	{
		for (int32 Which = 0; Which < UCataclysmSupplyWagonLook::AllParts().Num(); ++Which)
		{
			const FCataclysmWagonPart& Part = UCataclysmSupplyWagonLook::AllParts()[Which];
			// A ROPE ONLY WITH THE ONE WHO PULLS IT.
			const bool bExpected = (Part.SeenIn & (1u << static_cast<uint8>(Condition))) != 0
				&& (Part.PulledBy == INDEX_NONE || Look->Soldier(Part.PulledBy));
			TestTrue(*FString::Printf(TEXT("%s is seen or not, as its condition says"), Part.Name),
					 Look->PartMesh(Which) && Look->PartMesh(Which)->IsVisible() == bExpected);
		}
	};
	if (Look->HasItsModel())
	{
		OnlyItsOwnParts(ECataclysmWagonCondition::Whole);
	}
	for (int32 Which = 0; Which < UCataclysmSupplyWagonLook::AllParts().Num(); ++Which)
	{
		// EACH ROPE ENDS AT ITS SOLDIER'S SHOULDER, wherever his step has it.
		const FCataclysmWagonPart& Part = UCataclysmSupplyWagonLook::AllParts()[Which];
		if (Part.PulledBy != INDEX_NONE && Look->Soldier(Part.PulledBy))
		{
			const FVector End = Look->PartMesh(Which)->GetComponentTransform().TransformPosition(
				FVector(UCataclysmSupplyWagonLook::RopeLongCm, 0.0, 0.0));
			TestEqual(*FString::Printf(TEXT("%s ends at the shoulder of the one who pulls it"), Part.Name), End,
					  Look->ShoulderOf(Part.PulledBy), 6.0f);
		}
	}
	if (!DestroyTheWagon(*this, Scene))
	{
		return false;
	}
	TestTrue(TEXT("**a heap once it is destroyed**"), Look->ConditionNow() == ECataclysmWagonCondition::Broken);
	if (!Look->HasItsModel())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the wagon's model is not in this checkout, so its parts and its "
														  "soldiers are not checked"));
		return true;
	}
	OnlyItsOwnParts(ECataclysmWagonCondition::Broken);
	if (!Look->Soldier(0))
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the ParagonGreystone pack is absent, so the two soldiers are not "
														  "checked"));
		return true;
	}
	for (int32 Which = 0; Which < UCataclysmSupplyWagonLook::Soldiers; ++Which)
	{
		TestTrue(TEXT("a soldier has a body"), Look->Soldier(Which) && Look->Soldier(Which)->GetSkeletalMeshAsset());
		TestTrue(TEXT("**and can be struck by nothing**"),
				 Look->Soldier(Which)
					 && Look->Soldier(Which)->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		if (USkeletalMeshComponent* Man = const_cast<USkeletalMeshComponent*>(Look->Soldier(Which)))
		{
			// NOTHING OF SWORD OR SHIELD IS DRAWN: each corner that moves with one of their bones wears a hidden material or
			// moves with a hidden bone. In the pictures of 2026-12-24 Feng Mao's weapon was still there.
			TSet<FName> Hidden;
			int32 Corners = 0;
			int32 Drawn = 0;
			const FSkeletalMeshRenderData* Render = Man->GetSkeletalMeshRenderData();
			for (int32 Level = 0; Render && Level < Render->LODRenderData.Num(); ++Level)
			{
				const FSkeletalMeshLODRenderData& Lod = Render->LODRenderData[Level];
				const TArray<int32>& Map = Man->GetSkeletalMeshAsset()->GetLODInfo(Level)->LODMaterialMap;
				const FSkinWeightVertexBuffer* Weights = Man->GetSkinWeightBuffer(Level);
				for (int32 Section = 0; Weights && Section < Lod.RenderSections.Num(); ++Section)
				{
					const FSkelMeshRenderSection& Piece = Lod.RenderSections[Section];
					const int32 Slot = Map.IsValidIndex(Section) && Map[Section] != INDEX_NONE ? Map[Section] : Piece.MaterialIndex;
					const bool bWorn = Man->IsMaterialSectionShown(Slot, Level);
					for (uint32 Corner = Piece.BaseVertexIndex; Corner < Piece.BaseVertexIndex + Piece.NumVertices; ++Corner)
					{
						for (uint32 Pull = 0; Pull < Weights->GetMaxBoneInfluences(); ++Pull)
						{
							const int32 Bone = Piece.BoneMap[Weights->GetBoneIndex(Corner, Pull)];
							if (Weights->GetBoneWeight(Corner, Pull) > 0
								&& UCataclysmSupplyWagonLook::IsHeld(Man->GetBoneName(Bone).ToString()))
							{
								++Corners;
								Drawn += bWorn && !Man->IsBoneHidden(Bone) ? 1 : 0;
								if (bWorn)
								{
									Hidden.Add(Man->GetBoneName(Bone));
								}
							}
						}
					}
				}
			}
			TestTrue(TEXT("set-up: his body has a sword and a shield to hide"), Corners > 0);
			TestEqual(TEXT("**nothing in his hands, near or far**"), Drawn, 0);
			// WHAT ONLY THE BONES HIDE is said, because the bone alone did not do it before.
			for (const FName& Bone : Hidden)
			{
				AddInfo(FString::Printf(TEXT("%s is hidden by its bone and not by its material"), *Bone.ToString()));
			}
		}
	}
	return true;
}

#undef CATACLYSM_WAGON_TEST

#endif // WITH_AUTOMATION_TESTS
