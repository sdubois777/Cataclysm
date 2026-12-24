// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHICH OF DEATH'S SIGNS A SKILL SHOWS, HOW LARGE AND HOW LONG (`CataclysmSkillVisualsDeath.cpp`), 2026-12-23. How it looks is judged in pictures.
 */
namespace CataclysmDeathLooksTest
{
	using EMoment = ECataclysmVisualMoment;

	/** What is drawn with this sign's model in the world and is not ending. */
	TArray<const UInstancedStaticMeshComponent*> Drawn(UWorld& World, ECataclysmDeathSign Sign)
	{
		TArray<const UInstancedStaticMeshComponent*> All;
		for (TActorIterator<ACataclysmModelLook> It(&World); It; ++It)
		{
			const UInstancedStaticMeshComponent* Its = It->IsEnding() ? nullptr : It->DrawnWith(FCataclysmDeathSigns::ModelOf(Sign));
			if (Its)
			{
				All.Add(Its);
			}
		}
		return All;
	}

	bool HasRot(const ACharacter& Body)
	{
		return UCataclysmBodyLayers::Has(*Body.GetMesh(), FCataclysmDeathSigns::OnTheBody);
	}
}

#define CATACLYSM_DEATH_LOOKS_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksClothTest, "Cataclysm.DeathLooks.VeilstepsClothReachesAsFarAsItCuts")
{
	using namespace CataclysmDeathLooksTest;
	// HOW LONG A PIECE IS stands fourth in what its material is told.
	constexpr int32 Reach = 3;
	for (const float RadiusCm : {100.0f, 200.0f, 400.0f})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("set-up: a player"), User))
		{
			return false;
		}
		FCataclysmVisualPlace Place;
		Place.At = Place.Toward = FVector(300.0, 0.0, 96.0);
		Place.RadiusCm = RadiusCm;
		for (const EMoment Moment : {EMoment::Leave, EMoment::Arrive})
		{
			FCataclysmDeathLooks::Look.Play(*User, TEXT("Death_Dagger_Movement"), Moment, TEXT("Death"), Place);
		}
		const TArray<const UInstancedStaticMeshComponent*> Cloths = Drawn(*World, ECataclysmDeathSign::Cloth);
		TestEqual(TEXT("one cloth drops and one rises"), Cloths.Num(), 2);
		for (const UInstancedStaticMeshComponent* Cloth : Cloths)
		{
			TestEqual(*FString::Printf(TEXT("its hem lies %.0f cm away"), RadiusCm), Cloth->PerInstanceSMCustomData[Reach], RadiusCm, 0.01f);
		}
	}
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksDeviceTest, "Cataclysm.DeathLooks.ADevicesArmStrikesAnEnemyAndNotItsOwner")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), User))
	{
		return false;
	}
	FCataclysmVisualPlace Place;
	Place.At = FVector(500.0, 0.0, 30.0);
	Place.bFromADevice = true;
	Place.Toward = User->GetActorLocation();
	FCataclysmDeathLooks::Look.Play(*User, TEXT("Death_Device"), EMoment::DeviceStrikes, TEXT("Death"), Place);
	TestEqual(TEXT("what it gives its owner brings no arm"), Drawn(*World, ECataclysmDeathSign::Arm).Num(), 0);
	Place.Toward = FVector(700.0, 0.0, 96.0);
	FCataclysmDeathLooks::Look.Play(*User, TEXT("Death_Device"), EMoment::DeviceStrikes, TEXT("Death"), Place);
	TestEqual(TEXT("a blow at an enemy does"), Drawn(*World, ECataclysmDeathSign::Arm).Num(), 1);
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksWoundTest, "Cataclysm.DeathLooks.RotGoesWithItsWoundAndAtMostTwelveShowIt")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), User))
	{
		return false;
	}
	TArray<ACharacter*> Enemies;
	TArray<AActor*> Wounds;
	for (int32 Index = 0; Index < 15; ++Index)
	{
		ACharacter* Enemy = World->SpawnActor<ACataclysmImpCharacter>(FVector(300.0, Index * 200.0, 96.0), FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("set-up: an enemy"), Enemy) || !TestNotNull(TEXT("set-up: with a model"), Enemy->GetMesh()->GetSkeletalMeshAsset()))
		{
			return false;
		}
		FCataclysmVisualPlace Place;
		Place.At = Enemy->GetActorLocation();
		Place.Toward = User->GetActorLocation();
		Place.Body = Enemy;
		Enemies.Add(Enemy);
		Wounds.Add(FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Dagger_Heavy"), EMoment::Wound, TEXT("Death"), Place, Enemy->GetRootComponent()));
	}
	int32 Rotten = 0;
	for (int32 Index = 0; Index < Enemies.Num(); ++Index)
	{
		Rotten += HasRot(*Enemies[Index]) ? 1 : 0;
		TestEqual(*FString::Printf(TEXT("enemy %d: struck in one frame, so the first twelve show it"), Index), HasRot(*Enemies[Index]), Index < 12);
	}
	TestEqual(TEXT("twelve of fifteen"), Rotten, 12);
	if (!TestNotNull(TEXT("the first has a wound"), Wounds[0]))
	{
		return false;
	}
	TestTrue(TEXT("it is one of this kind, and is told to end"), FCataclysmDeathLooks::Look.End(*Wounds[0]));
	CataclysmTestWorld::RunClock(World, FCataclysmDeathSigns::RotGoesSeconds + 0.3f);
	TestFalse(TEXT("THE ROT IS GONE WITH ITS WOUND"), HasRot(*Enemies[0]));
	TestTrue(TEXT("and stays on the others"), HasRot(*Enemies[1]));
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksShroudTest, "Cataclysm.DeathLooks.GraveShroudHangsRoundItsWearerUntilItEnds")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	AActor* Minion = World->SpawnActor<ACataclysmImpCharacter>(FVector(0.0, 400.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), User) || !TestNotNull(TEXT("set-up: one beside them"), Minion))
	{
		return false;
	}
	FCataclysmVisualPlace Place;
	Place.At = Place.Toward = User->GetActorLocation();
	Place.RadiusCm = 400.0f;
	AActor* OnTheUser = FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Dagger_Support"), EMoment::While, TEXT("Death"), Place, User->GetRootComponent());
	const int32 Strips = Drawn(*World, ECataclysmDeathSign::Linen).Num();
	TestTrue(TEXT("linen hangs from both arms and round the body"), Strips >= 5);
	Place.At = Place.Toward = Minion->GetActorLocation();
	const AActor* OnTheMinion = FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Dagger_Support"), EMoment::While, TEXT("Death"), Place, Minion->GetRootComponent());
	TestTrue(TEXT("and round one that carries it for the user"), Drawn(*World, ECataclysmDeathSign::Linen).Num() > Strips);
	if (!TestNotNull(TEXT("the first"), OnTheUser) || !TestNotNull(TEXT("and the second"), OnTheMinion))
	{
		return false;
	}
	FCataclysmDeathLooks::Look.End(*OnTheUser);
	Minion->Destroy();
	CataclysmTestWorld::RunClock(World, 0.4f);
	TestEqual(TEXT("ENDED, AND ITS WEARER GONE, no linen stays"), Drawn(*World, ECataclysmDeathSign::Linen).Num(), 0);
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksGrassTest, "Cataclysm.DeathLooks.GrimSwathMowsTheGrassThatStoodAndATrapsGrassIsItsOwn")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), User))
	{
		return false;
	}
	const FName Swath(TEXT("Death_Greataxe_Heavy"));
	FCataclysmVisualPlace Place;
	Place.At = User->GetActorLocation();
	Place.Toward = Place.At + FVector(400.0, 0.0, 0.0);
	Place.RadiusCm = 400.0f;
	// WHAT A SWING THAT BEGINS TELLS is the middle of its strike (`UCataclysmStrikeSkill::ShowTheStrikeToCome`).
	FCataclysmVisualPlace ToCome = Place;
	ToCome.At = (Place.At + Place.Toward) * 0.5;
	FCataclysmDeathLooks::Look.Play(*User, Swath, EMoment::Cast, TEXT("Death"), ToCome);
	TestEqual(TEXT("grass stands before the user as the swing begins"), Drawn(*World, ECataclysmDeathSign::Grass).Num(), 1);
	FCataclysmVisualPlace FromATrap = Place;
	FromATrap.At = Place.At + FVector(0.0, 900.0, 0.0);
	FromATrap.Toward = FromATrap.At + FVector(400.0, 0.0, 0.0);
	FromATrap.bFromADevice = true;
	FCataclysmDeathLooks::Look.Play(*User, Swath, EMoment::Way, TEXT("Death"), FromATrap);
	TestEqual(TEXT("A TRAP'S BLOW has grass of its own and leaves the user's standing"), Drawn(*World, ECataclysmDeathSign::Grass).Num(), 2);
	FCataclysmDeathLooks::Look.Play(*User, Swath, EMoment::Way, TEXT("Death"), Place);
	TestEqual(TEXT("the user's blow mows what stood there and grows no more"), Drawn(*World, ECataclysmDeathSign::Grass).Num(), 2);
	CataclysmTestWorld::RunClock(World, 2.8f);
	TestEqual(TEXT("and all of it goes"), Drawn(*World, ECataclysmDeathSign::Grass).Num(), 0);
	FCataclysmDeathLooks::Look.Play(*User, Swath, EMoment::Cast, TEXT("Death"), ToCome);
	CataclysmTestWorld::RunClock(World, 2.8f);
	TestEqual(TEXT("GRASS THAT NO BLOW COMES FOR goes too"), Drawn(*World, ECataclysmDeathSign::Grass).Num(), 0);
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksPaleHandTest, "Cataclysm.DeathLooks.APaleHandStabsWithGravepointsSecondBlowOnly")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	ACharacter* Enemy = World->SpawnActor<ACataclysmImpCharacter>(FVector(150.0, 0.0, 96.0), FRotator(0.0, 180.0, 0.0));
	ACharacter* Trapped = World->SpawnActor<ACataclysmImpCharacter>(FVector(900.0, 0.0, 96.0), FRotator(0.0, 180.0, 0.0));
	if (!TestNotNull(TEXT("set-up: a player"), User) || !TestNotNull(TEXT("set-up: an enemy"), Enemy) || !TestNotNull(TEXT("set-up: another"), Trapped))
	{
		return false;
	}
	const auto Stab = [User](ACharacter& Who, bool bFromADevice)
	{
		FCataclysmVisualPlace Place;
		Place.At = Who.GetActorLocation();
		Place.Toward = Place.At - FVector(150.0, 0.0, 0.0);
		Place.Body = &Who;
		Place.bFromADevice = bFromADevice;
		FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Dagger_Heavy"), EMoment::Wound, TEXT("Death"), Place, Who.GetRootComponent());
	};
	Stab(*Enemy, false);
	TestEqual(TEXT("one blow brings no second hand"), Drawn(*World, ECataclysmDeathSign::Arm).Num(), 0);
	CataclysmTestWorld::RunClock(World, 0.3f);
	Stab(*Enemy, false);
	TestEqual(TEXT("A SECOND BLOW OF THE SAME USE does"), Drawn(*World, ECataclysmDeathSign::Arm).Num(), 1);
	CataclysmTestWorld::RunClock(World, 0.8f);
	TestEqual(TEXT("and it is gone at once"), Drawn(*World, ECataclysmDeathSign::Arm).Num(), 0);
	Stab(*Trapped, true);
	Stab(*Trapped, true);
	TestEqual(TEXT("A TRAP'S SECOND BLOW brings none: a trap strikes with an arm of its own"), Drawn(*World, ECataclysmDeathSign::Arm).Num(), 0);
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksAnklesTest, "Cataclysm.DeathLooks.AHusksHandsHoldAPinnedEnemysAnklesUntilItIsFree")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	AActor* Pinned = World->SpawnActor<ACataclysmImpCharacter>(FVector(600.0, 0.0, 96.0), FRotator::ZeroRotator);
	AActor* Free = World->SpawnActor<ACataclysmImpCharacter>(FVector(600.0, 900.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), User) || !TestNotNull(TEXT("set-up: an enemy"), Pinned) || !TestNotNull(TEXT("set-up: another"), Free))
	{
		return false;
	}
	const auto RisesUnder = [User](const AActor& Who)
	{
		FCataclysmVisualPlace Place;
		Place.At = Place.Toward = Who.GetActorLocation();
		FCataclysmDeathLooks::Look.Play(*User, TEXT("Death_Greataxe_Special"), EMoment::Rises, TEXT("Death"), Place);
	};
	RisesUnder(*Free);
	RisesUnder(*Pinned);
	// AFTER THE HUSK HAS RISEN, as the skill does it. PINNED BY ITSELF: this player has no player state and so no ability
	// system, and a pin from such a one is refused.
	if (!TestTrue(TEXT("set-up: it is pinned"), UCataclysmSkillEffects::ApplyPin(Pinned, Pinned, 1.0f, 0.0f)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 0.2f);
	const TArray<const UInstancedStaticMeshComponent*> Hands = Drawn(*World, ECataclysmDeathSign::Arm);
	if (!TestEqual(TEXT("hands come for the pinned enemy only"), Hands.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("one at each ankle"), Hands[0]->GetInstanceCount(), 2);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("they hold as long as it is held"), Drawn(*World, ECataclysmDeathSign::Arm).Num(), 1);
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("set-up: it is free again"), UCataclysmSkillEffects::IsPinned(Pinned));
	TestEqual(TEXT("AND LET GO WHEN IT IS FREE"), Drawn(*World, ECataclysmDeathSign::Arm).Num(), 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
