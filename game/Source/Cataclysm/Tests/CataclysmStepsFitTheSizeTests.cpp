// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmAbyssalWardenCharacter.h"
#include "Character/CataclysmArcherCharacter.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmCenturionCharacter.h"
#include "Character/CataclysmChampionCharacter.h"
#include "Character/CataclysmCorruptedSentinelCharacter.h"
#include "Character/CataclysmCorruptedStalkerCharacter.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmCryptSkeletonCharacter.h"
#include "Character/CataclysmDiverCharacter.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Character/CataclysmGraveRisenCharacter.h"
#include "Character/CataclysmGunnerCharacter.h"
#include "Character/CataclysmHellhoundBodies.h"
#include "Character/CataclysmHellhoundCharacter.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmKneel.h"
#include "Character/CataclysmLegionaryCharacter.h"
#include "Character/CataclysmLichCharacter.h"
#include "Character/CataclysmPsykerBodyCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmRiftDuelistCharacter.h"
#include "Character/CataclysmShieldbearerCharacter.h"
#include "Character/CataclysmSuccubusCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "Character/CataclysmWarlordCharacter.h"
#include "Character/CataclysmWatcherCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A creature's feet keep to the floor at every size. An enemy grows with its rarity (`BodyScale` in game/Data/EnemyRarities.csv)
 * and its stride with it; its speed stays. Until 2026-12-24 the walking clip kept the rate that fits a Common one, so that a Boss's
 * feet ran 2.07 times too fast over the floor.
 *
 * The Brute and the Corrupted Stalker, whose legs an animation Blueprint moves, have a test of their own below. NOT HERE: the Wraith,
 * which hovers; the Angler, which another change works on; and every creature that stands still.
 */
namespace CataclysmStepsFitTheSizeTest
{
	constexpr float Lowest = 0.2f;
	constexpr float Highest = 2.5f;

	struct FWalker
	{
		UClass* Class = nullptr;
		/** The speed its walking clip was made for at the size a Common one wears it; 0 where nobody has measured it: it plays as made. */
		float MadeForCmPerSecond = 0.0f;
		const TCHAR* WalkingClip = TEXT("JogAnimation");
	};

	TArray<FWalker> EveryWalker()
	{
		using FHounds = FCataclysmHellhoundBodies;
		const FCataclysmVoidBody& Watcher = FCataclysmVoidBodies::Watcher();
		return {
			{ACataclysmImpCharacter::StaticClass(), ACataclysmImpCharacter::AuthoredJogSpeedCmPerSecond * ACataclysmImpCharacter::ImpMeshScale},
			{ACataclysmHellhoundCharacter::StaticClass(), FHounds::ProwlCmPerSecond, TEXT("ProwlAnimation")},
			{ACataclysmAbyssalWardenCharacter::StaticClass(), ACataclysmAbyssalWardenCharacter::AuthoredJogSpeedCmPerSecond},
			{ACataclysmCorruptedSentinelCharacter::StaticClass(), ACataclysmCorruptedSentinelCharacter::AuthoredWalkSpeedCmPerSecond},
			{ACataclysmSuccubusCharacter::StaticClass(), ACataclysmSuccubusCharacter::AuthoredJogSpeedCmPerSecond},
			{ACataclysmVoidlingCharacter::StaticClass(),
			 ACataclysmVoidlingCharacter::OwnRunSpeedCmPerSecond * ACataclysmVoidlingCharacter::VoidlingMeshScale},
			{ACataclysmWatcherCharacter::StaticClass(), Watcher.WalkSpeedCmPerSecond * Watcher.MeshScale},
			{ACataclysmRiftDuelistCharacter::StaticClass()},
			{ACataclysmArcherCharacter::StaticClass()},
			{ACataclysmCenturionCharacter::StaticClass()},
			{ACataclysmChampionCharacter::StaticClass()},
			{ACataclysmDiverCharacter::StaticClass()},
			{ACataclysmGunnerCharacter::StaticClass(), ACataclysmGunnerCharacter::MeasuredJogCmPerSecond},
			{ACataclysmLegionaryCharacter::StaticClass(), ACataclysmLegionaryCharacter::MeasuredJogCmPerSecond},
			{ACataclysmShieldbearerCharacter::StaticClass()},
			{ACataclysmGatekeeperCharacter::StaticClass()},
			{ACataclysmGraveGatekeeperCharacter::StaticClass()},
			{ACataclysmPsykerCharacter::StaticClass()},
			{ACataclysmPsykerBodyCharacter::StaticClass()},
			{ACataclysmWarlordCharacter::StaticClass()},
			{ACataclysmGraveRisenCharacter::StaticClass(), ACataclysmLichCharacter::AuthoredJogSpeedCmPerSecond},
			{ACataclysmCryptSkeletonCharacter::StaticClass(), ACataclysmLichCharacter::AuthoredJogSpeedCmPerSecond},
			{ACataclysmLichCharacter::StaticClass(), ACataclysmLichCharacter::AuthoredJogSpeedCmPerSecond},
		};
	}

	/** What `Creature` holds in its property of that name, whoever may call it. */
	const UObject* Holds(FAutomationTestBase& Test, const ACataclysmEnemyCharacter* Creature, const TCHAR* Name)
	{
		const FObjectPropertyBase* const Property = FindFProperty<FObjectPropertyBase>(Creature->GetClass(), Name);
		return Test.TestNotNull(FString::Printf(TEXT("set-up: %s has %s"), *Creature->GetClass()->GetName(), Name), Property)
			? Property->GetObjectPropertyValue_InContainer(Creature)
			: nullptr;
	}

	ACataclysmEnemyCharacter* Spawn(UWorld* World, UClass* Class, int32 RarityStep)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* const Creature =
			World->SpawnActor<ACataclysmEnemyCharacter>(Class, FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (Creature)
		{
			Creature->SetRarityStep(RarityStep);
		}
		return Creature;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStepsFitTheSizeWalkTest,
	"Cataclysm.StepsFitTheSize.EveryWalkingClipCarriesTheBodyAtItsSpeedOnEveryRung",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Rate x the speed the clip was made for x the actor's size = the speed it walks at, on the rungs Common, Legendary and Boss. */
bool FCataclysmStepsFitTheSizeWalkTest::RunTest(const FString&)
{
	using namespace CataclysmStepsFitTheSizeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	TSet<FString> Bodiless;
	for (const FWalker& Walker : EveryWalker())
	{
		for (const TPair<int32, float>& Rung : {TPair<int32, float>(0, 1.0f), TPair<int32, float>(2, 1.44f), TPair<int32, float>(4, 2.0736f)})
		{
			ACataclysmEnemyCharacter* const Creature = Spawn(World, Walker.Class, Rung.Key);
			const FString Who = FString::Printf(TEXT("%s on rung %d"), *Walker.Class->GetName(), Rung.Key);
			if (!TestNotNull(FString::Printf(TEXT("set-up: %s"), *Who), Creature))
			{
				continue;
			}
			ON_SCOPE_EXIT { Creature->Destroy(); };
			const float Size = static_cast<float>(Creature->GetActorScale3D().X);
			TestEqual(FString::Printf(TEXT("set-up: %s has its rung's size"), *Who), Size, Rung.Value, 0.0001f);
			const float Speed = Creature->GetCharacterMovement()->MaxWalkSpeed;
			if (!TestTrue(FString::Printf(TEXT("set-up: %s walks"), *Who), Speed > 0.0f))
			{
				continue;
			}

			const float AtCommonSize = Walker.MadeForCmPerSecond > 0.0f ? Speed / Walker.MadeForCmPerSecond : 1.0f;
			const float Fits = AtCommonSize / Size;
			const float Expected = FMath::Clamp(Fits, Lowest, Highest);
			if (Expected != Fits)
			{
				AddInfo(FString::Printf(TEXT("A LIMIT HOLDS %s: its steps ask for %.3f and it plays at %.3f."), *Who, Fits, Expected));
			}
			// WITHOUT ANY ART: the function that every one of them asks.
			TestEqual(FString::Printf(TEXT("%s: the rate for its size"), *Who),
					  Creature->StepRateAtItsSize(AtCommonSize, Lowest, Highest), Expected, 0.001f);
			if (const ACataclysmDressedCreatureCharacter* const Dressed = Cast<ACataclysmDressedCreatureCharacter>(Creature))
			{
				TestEqual(FString::Printf(TEXT("%s: the rate it works out for its jog"), *Who), Dressed->JogPlayRateNow(), Expected, 0.001f);
			}

			// WITH ITS ART: what its body plays.
			const UObject* const Walk = Holds(*this, Creature, Walker.WalkingClip);
			if (!Walk)
			{
				Bodiless.Add(Walker.Class->GetName());
				continue;
			}
			Creature->GetCharacterMovement()->Velocity = FVector(Speed, 0.0f, 0.0f);
			static_cast<AActor*>(Creature)->Tick(0.01f);
			TestTrue(FString::Printf(TEXT("set-up: %s plays its walking clip"), *Who),
					 Holds(*this, Creature, TEXT("CurrentLoopingAnimation")) == Walk);
			const float Rate = UCataclysmCreatureAnimInstance::LoopPlayRate(Creature->GetMesh());
			TestEqual(FString::Printf(TEXT("**%s: its feet keep to the floor**"), *Who), Rate, Expected, 0.001f);
			if (Walker.Class == ACataclysmWatcherCharacter::StaticClass() && Rung.Key == 4)
			{
				TestEqual(TEXT("**the Watcher walks as it was made on the Boss rung**"), Rate, 1.0f, 0.001f);
			}
		}
	}
	if (!Bodiless.IsEmpty())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(
			TEXT("these have no walking clip on this machine, so THE RATE THEIR BODIES PLAY AT IS NOT CHECKED: %s"),
			*FString::Join(Bodiless.Array(), TEXT(", "))));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStepsFitTheSizeChargeTest,
	"Cataclysm.StepsFitTheSize.AChargeIsHeldToItsLimitOnlyAfterItsSizeIsCounted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A charge at 3000 cm/s asks 4.6 of a run made for 650: more than the limit for a Common body, and less than it for a Boss's. */
bool FCataclysmStepsFitTheSizeChargeTest::RunTest(const FString&)
{
	using namespace CataclysmStepsFitTheSizeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	constexpr float ChargeSpeed = 3000.0f;
	constexpr float Designed = ACataclysmImpCharacter::DesignedWalkSpeedCmPerSecond;
	const auto RateOn = [this, World](int32 RarityStep)
	{
		ACataclysmEnemyCharacter* const Creature = Spawn(World, ACataclysmImpCharacter::StaticClass(), RarityStep);
		if (!TestNotNull(TEXT("set-up: a creature"), Creature))
		{
			return 0.0f;
		}
		ON_SCOPE_EXIT { Creature->Destroy(); };
		Creature->BeginCharge(FVector(1000.0f, 0.0f, 0.0f), ChargeSpeed, /*HalfWidthCm=*/50.0f, /*DamagePercent=*/0.0f);
		TestTrue(TEXT("set-up: the charge set off"), Creature->IsCharging());
		return Creature->JogPlayRateAtItsWalkingSpeed(1.0f, Designed, Lowest, Highest);
	};
	TestEqual(TEXT("a Common one is held at the limit"), RateOn(0), Highest, 0.001f);
	TestEqual(TEXT("**a Boss's steps fit the charge, and no limit holds them**"), RateOn(4), ChargeSpeed / Designed / 2.0736f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStepsFitTheSizeGraphTest,
	"Cataclysm.StepsFitTheSize.ABodyThatAGraphMovesStepsAtItsSizeAndNotWhileItIsStunned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The Brute and the Corrupted Stalker. In the player's body under another name, which has no kneeling clip, so that no pack is needed.
 * A LEGENDARY ONE: no Boss can be stunned. */
bool FCataclysmStepsFitTheSizeGraphTest::RunTest(const FString&)
{
	using namespace CataclysmStepsFitTheSizeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	const USkeletalMesh* const Like = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (!TestNotNull(TEXT("set-up: a world"), World) || !TestNotNull(TEXT("set-up: a body"), Like))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	USkeletalMesh* const Wears = DuplicateObject<USkeletalMesh>(Like, GetTransientPackage(), TEXT("ABodyThatStepsAndCannotKneel"));
	ACataclysmEnemyCharacter* const By = Spawn(World, ACataclysmImpCharacter::StaticClass(), 0);
	for (UClass* const Class : {ACataclysmBruteCharacter::StaticClass(), ACataclysmCorruptedStalkerCharacter::StaticClass()})
	{
		ACataclysmEnemyCharacter* const Creature = Spawn(World, Class, 2);
		if (!TestNotNull(TEXT("set-up: a creature"), Creature) || !TestNotNull(TEXT("set-up: who stuns it"), By))
		{
			return false;
		}
		ON_SCOPE_EXIT { Creature->Destroy(); };
		By->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		Creature->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		USkeletalMeshComponent* const Mesh = Creature->GetMesh();
		Mesh->SetAnimInstanceClass(nullptr);
		Mesh->SetSkeletalMesh(Wears);
		const FString Who = Class->GetName();
		const auto PaceAt = [Creature, Mesh](double SpeedCmPerSecond)
		{
			Creature->GetCharacterMovement()->Velocity = FVector(SpeedCmPerSecond, 0.0, 0.0);
			Creature->LetItsGraphStepAtItsSize();
			return Mesh->GlobalAnimRateScale;
		};
		TestEqual(FString::Printf(TEXT("**%s of a Legendary one's size walks at the rate for its size**"), *Who), PaceAt(250.0), 1.0f / 1.44f, 0.001f);
		TestEqual(FString::Printf(TEXT("%s stands at its own pace"), *Who), PaceAt(0.0), 1.0f, 0.001f);

		PaceAt(250.0);
		TestTrue(FString::Printf(TEXT("set-up: the stun lands on %s"), *Who),
				 UCataclysmSkillEffects::ApplyStun(By, Creature, 1.5f, 1.0f, /*bStunIsDesigned=*/true));
		CataclysmTestWorld::RunClock(World, FCataclysmKneel::StopsSeconds + 0.1f);
		TestEqual(FString::Printf(TEXT("**%s, stunned and dragged, stands still**"), *Who), PaceAt(250.0), 0.0f, 0.001f);
		FGameplayTagContainer Stun;
		Stun.AddTag(UCataclysmSkillEffects::StunnedTag());
		UCataclysmTargeting::AbilitySystemOf(Creature)->RemoveActiveEffectsWithGrantedTags(Stun);
		CataclysmTestWorld::RunClock(World, FCataclysmKneel::UpSeconds + 0.1f);
		TestEqual(FString::Printf(TEXT("%s walks on at the rate for its size"), *Who), PaceAt(250.0), 1.0f / 1.44f, 0.001f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
