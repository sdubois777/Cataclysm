// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCenturionCharacter.h"
#include "Character/CataclysmDiverCharacter.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGunnerCharacter.h"
#include "Character/CataclysmLegionaryCharacter.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHAT A CREATURE'S BODY SHOWS OF ITS ATTACK: two rules of 2026-12-21.
 *
 * A WIND-UP IS AT LEAST AS LONG AS THE ANIMATION THAT SHOWS IT, for the Gunner's The Eleven, whose clip was played at 2.5
 * times its speed. The Brute's rock throw has a file of its own, CataclysmBruteThrowTests.cpp. The Hellhound's charge is the
 * one exception, by the owner's choice, and CataclysmQuickCastTests.cpp holds its 0.83 seconds.
 * `tools/tests/test_war_creatures_match_the_model.py` reads every creature's figures for the same rule.
 *
 * WHAT IS LEFT OF A CLIP AFTER THE BLOW GIVES WAY TO WALKING, for an attack its creature stands still for.
 */
namespace CataclysmWarnedAsShownTest
{
	/** What a marker this wide asks for by itself: 0.4 seconds and one for every 3.5 metres. */
	float MarkersOwnSeconds(float RadiusCm)
	{
		return 0.4f + RadiusCm / 100.0f / 3.5f;
	}

	template <typename T>
	T* SpawnedAt(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<T>(T::StaticClass(), Where, FRotator::ZeroRotator, Params);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarnedAsShownTest,
	"Cataclysm.WarnedAsShown.TheElevenLandsWhenItsAnimationReachesTheShot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Gunner begins its long shot at a target 12 metres ahead and fires as its animation reaches the shot, its lane on the
 * ground until then. Prints "WARNED AS SHOWN".
 */
bool FCataclysmWarnedAsShownTest::RunTest(const FString&)
{
	using namespace CataclysmWarnedAsShownTest;
	using Gunner_t = ACataclysmGunnerCharacter;
	constexpr double StepSeconds = 0.01;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	Gunner_t* Gunner = SpawnedAt<Gunner_t>(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Target = SpawnedAt<ACataclysmEnemyCharacter>(World, FVector(1200.0f, 0.0f, 0.0f));
	ACataclysmEnemyController* Brain = Gunner ? Cast<ACataclysmEnemyController>(Gunner->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a target"), Target) || !TestNotNull(TEXT("set-up: the Gunner's brain"), Brain))
	{
		return false;
	}
	Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	Target->SetHealth(100000.0f);
	Target->SetAttackDamage(0.0f);

	Brain->Think();
	const int32 LongShot = Gunner_t::TheElevenAbility;
	if (!TestEqual(TEXT("set-up: it begins The Eleven at 12 metres"), Brain->WindingUpAbility, LongShot))
	{
		return false;
	}

	const float Own = MarkersOwnSeconds(Gunner_t::TheElevenRadiusCm);
	const double Began = World->GetTimeSeconds();
	float FiredAfter = -1.0f;
	bool bMarkedPastItsOwnRule = false;
	for (int32 Step = 0; Step < 400 && FiredAfter < 0.0f; ++Step)
	{
		World->TimeSeconds += StepSeconds;
		const float Elapsed = static_cast<float>(World->GetTimeSeconds() - Began);
		if (Brain->LandWindUpIfDue())
		{
			FiredAfter = Elapsed;
		}
		else if (Elapsed > Own + 0.02f)
		{
			bMarkedPastItsOwnRule = Brain->WindUpMarker.IsValid();
		}
	}
	const float AnimationSeconds = Gunner_t::TheElevenReleaseSeconds;
	AddInfo(FString::Printf(TEXT("WARNED AS SHOWN: The Eleven is fired %.2f s after its lane appears; its animation takes %.3f s "
								 "to the shot, and the marker's own rule asks for %.3f"),
							FiredAfter, AnimationSeconds, Own));
	TestTrue(TEXT("**the lane is marked for as long as the animation takes to the shot**"),
			 FiredAfter >= AnimationSeconds - 0.011f && FiredAfter <= AnimationSeconds + 0.021f);
	TestTrue(TEXT("CONTROL: that is longer than the marker's own rule"), AnimationSeconds > Own + 0.1f);
	TestTrue(TEXT("and the lane is still on the ground after that rule's time"), bMarkedPastItsOwnRule);
	TestTrue(TEXT("**so the animation is played at the speed it was made at, from the wind-up's first moment**"),
			 FMath::IsNearlyEqual(ACataclysmEnemyCharacter::StrikeAlignedPlayRate(
									  AnimationSeconds, Gunner_t::TheElevenWindUpSeconds, Gunner_t::MinimumPlayRate,
									  Gunner_t::MaximumPlayRate),
								  1.0f, 0.001f) &&
				 FMath::IsNearlyZero(ACataclysmEnemyCharacter::StrikeAlignedDelaySeconds(
										 AnimationSeconds, Gunner_t::TheElevenWindUpSeconds, Gunner_t::MinimumPlayRate,
										 Gunner_t::MaximumPlayRate),
									 0.001f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWalksOutOfItsClipTest,
	"Cataclysm.WarnedAsShown.WhatIsLeftOfAShotsAnimationGivesWayToWalking",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Each creature is given a second of its attack's clip still to play. Walking ends it, after a blow the creature stood still
 * for; standing does not, a wind-up under way does not, and neither does walking after an attack that carries the creature
 * or during a hit reaction. Two of the mannequin's clips, which are in git, stand in for the art. Prints "WALKED OUT".
 */
bool FCataclysmWalksOutOfItsClipTest::RunTest(const FString&)
{
	using namespace CataclysmWarnedAsShownTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UAnimSequence* Clip = LoadObject<UAnimSequence>(
		nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"));
	UAnimSequence* HitReaction = LoadObject<UAnimSequence>(
		nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02"));
	if (!TestNotNull(TEXT("set-up: a clip"), Clip) || !TestNotNull(TEXT("set-up: another clip"), HitReaction))
	{
		return false;
	}

	// A TIME WHOSE `float` IS A LITTLE LATER THAN IT IS. A clip ended by writing down that `float` counts as playing for one
	// more step: the Rift Duelist's did, in the first whole run of the second joined branch (2026-12-21).
	World->TimeSeconds = 0.1;
	if (!TestTrue(TEXT("set-up: the world's time is later as a float than it is"),
				  static_cast<float>(World->GetTimeSeconds()) > World->GetTimeSeconds()))
	{
		return false;
	}

	/** Whether `Playing` still plays after one frame at `Speed`, when it is the clip of `Ability` or a hit reaction. */
	const auto StillPlaysAfterAFrame = [World, Clip](ACataclysmDressedCreatureCharacter* Creature, int32 Ability,
													 UAnimSequence* Playing, float Speed)
	{
		Creature->AbilityAnimations.Reset();
		Creature->AbilityAnimations.SetNum(2);
		Creature->AbilityAnimations[Ability] = Clip;
		Creature->LastPlayedAnimation = Playing;
		Creature->OneShotEndsAtSeconds = static_cast<float>(World->GetTimeSeconds()) + 1.0f;
		Creature->GetCharacterMovement()->Velocity = FVector(Speed, 0.0f, 0.0f);
		Creature->Tick(0.01f);
		return Creature->IsPlayingAOneShot();
	};

	ACataclysmGunnerCharacter* Gunner = SpawnedAt<ACataclysmGunnerCharacter>(World, FVector::ZeroVector);
	ACataclysmCenturionCharacter* Centurion =
		SpawnedAt<ACataclysmCenturionCharacter>(World, FVector(0.0f, 1000.0f, 0.0f));
	ACataclysmDiverCharacter* Diver = SpawnedAt<ACataclysmDiverCharacter>(World, FVector(0.0f, 2000.0f, 0.0f));
	ACataclysmLegionaryCharacter* Legionary =
		SpawnedAt<ACataclysmLegionaryCharacter>(World, FVector(0.0f, 3000.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: four creatures"), Gunner && Centurion && Diver && Legionary))
	{
		return false;
	}

	struct FCase
	{
		const TCHAR* Attack;
		ACataclysmDressedCreatureCharacter* Creature;
		int32 Ability;
		bool bItStandsForIt;
	};
	const FCase Cases[] = {
		{TEXT("the Gunner's The Eleven"), Gunner, ACataclysmGunnerCharacter::TheElevenAbility, true},
		{TEXT("the Gunner's Spread Shot"), Gunner, ACataclysmGunnerCharacter::SpreadShotAbility, true},
		{TEXT("the Centurion's Return to the Sword"), Centurion, ACataclysmCenturionCharacter::ReturnAbility, true},
		{TEXT("the Centurion's Sword Throw"), Centurion, ACataclysmCenturionCharacter::ThrowAbility, true},
		{TEXT("the Diver's Wing Flap"), Diver, ACataclysmDiverCharacter::WingFlapAbility, true},
		{TEXT("the Diver's Dive, which carries it"), Diver, ACataclysmDiverCharacter::DiveAbility, false},
		{TEXT("the Legionary's Lunge, which carries it"), Legionary, 0, false},
	};
	int32 EndedByWalking = 0;
	for (const FCase& Case : Cases)
	{
		TestTrue(FString::Printf(TEXT("CONTROL: %s: standing, its clip goes on"), Case.Attack),
				 StillPlaysAfterAFrame(Case.Creature, Case.Ability, Clip, 0.0f));
		const bool bGoesOn = StillPlaysAfterAFrame(Case.Creature, Case.Ability, Clip, 200.0f);
		EndedByWalking += bGoesOn ? 0 : 1;
		if (Case.bItStandsForIt)
		{
			TestFalse(FString::Printf(TEXT("**%s: walking ends what is left of it**"), Case.Attack), bGoesOn);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("%s: its clip runs to its end"), Case.Attack), bGoesOn);
		}
	}
	AddInfo(FString::Printf(TEXT("WALKED OUT: walking ended the clip of %d of the %d attacks"), EndedByWalking,
							static_cast<int32>(UE_ARRAY_COUNT(Cases))));

	// CONTROLS, on the Gunner's long shot.
	const int32 LongShot = ACataclysmGunnerCharacter::TheElevenAbility;
	TestTrue(TEXT("CONTROL: a hit reaction that replaced the clip plays on while it walks"),
			 StillPlaysAfterAFrame(Gunner, LongShot, HitReaction, 200.0f));
	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Gunner->GetController());
	if (!TestNotNull(TEXT("set-up: the Gunner's brain"), Brain))
	{
		return false;
	}
	Brain->WindingUpAbility = LongShot;
	Brain->WindUpLandsAt = static_cast<float>(World->GetTimeSeconds()) + 1.0f; // A second still to go, or this frame would land it.
	TestTrue(TEXT("CONTROL: a Gunner still winding up is pushed and its clip goes on"),
			 StillPlaysAfterAFrame(Gunner, LongShot, Clip, 200.0f));
	Brain->WindingUpAbility = INDEX_NONE;
	return true;
}

#endif // WITH_AUTOMATION_TESTS
