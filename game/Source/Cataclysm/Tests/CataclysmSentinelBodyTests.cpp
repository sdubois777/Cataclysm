// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCorruptedSentinelCharacter.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The Corrupted Sentinel's own body, its movements and the warning of its mortar. WHAT THEY LOOK LIKE IS NOT CHECKED: that is for
 * eyes. Its figures and rules are in `Cataclysm.Sentinel.`; how a Herald of it gets round a corner is in the editor module's
 * `CataclysmDungeonNavigationTests.cpp`.
 */
namespace CataclysmSentinelBodyTest
{
	using Sentinel_t = ACataclysmCorruptedSentinelCharacter;

	Sentinel_t* SpawnSentinel(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<Sentinel_t>(Sentinel_t::StaticClass(), Where, FRotator::ZeroRotator, Params);
	}

	bool SkippedWithoutFiles(FAutomationTestBase& Test, const Sentinel_t* Sentinel, const TCHAR* NotChecked)
	{
		if (Sentinel && Sentinel->GetMesh() && Sentinel->GetMesh()->GetSkeletalMeshAsset() && Sentinel->IdleAnimation)
		{
			return false;
		}
		CataclysmTestSkip::ReportSkippedHalf(Test, FString::Printf(TEXT("the Sentinel's own files are not present: %s"), NotChecked));
		return true;
	}

	ACataclysmEnemyController* BrainOf(const Sentinel_t* Sentinel)
	{
		return Sentinel ? Cast<ACataclysmEnemyController>(Sentinel->GetController()) : nullptr;
	}

	/** What its first material says of a number. */
	float Says(const Sentinel_t* Sentinel, FName Number)
	{
		float Is = -1.0f;
		const UMaterialInterface* const Paint = Sentinel->GetMesh()->GetMaterial(0);
		return Paint && Paint->GetScalarParameterValue(Number, Is) ? Is : -1.0f;
	}

	/** The brain begins one of its two, as `ACataclysmEnemyController::UseAbilitiesOn` does: first it is winding up, then the creature is told. */
	void BeginsToLoad(Sentinel_t* Sentinel, int32 Ability)
	{
		BrainOf(Sentinel)->WindingUpAbility = Ability;
		// NEVER DUE BY ITSELF: the brain runs with the clock, and without a time of its own it would fire in the next frame.
		BrainOf(Sentinel)->WindUpLandsAt = 1.0e6f;
		Sentinel->BeginEnemyAbilityWindUp(Ability, nullptr);
	}

	/** And the wind-up is over. */
	void Fires(Sentinel_t* Sentinel, int32 Ability, const FVector& At)
	{
		BrainOf(Sentinel)->WindingUpAbility = INDEX_NONE;
		Sentinel->UseEnemyAbility(Ability, nullptr, At);
	}

	/** The clock, and what it does each frame. */
	void Pass(UWorld* World, Sentinel_t* Sentinel, float Seconds)
	{
		for (float Done = 0.0f; Done < Seconds - KINDA_SMALL_NUMBER; Done += 0.05f)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
			Sentinel->UpdateLoopingAnimation();
			Sentinel->ShowTheWarning();
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelBodyWornTest,
	"Cataclysm.SentinelBody.ItWearsItsOwnBodyWithItsChestOverTheMiddleOfItsCapsule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSentinelBodyWornTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelBodyTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Sentinel_t* const Sentinel = SpawnSentinel(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Sentinel"), Sentinel) || !TestNotNull(TEXT("its placeholder"), Sentinel->PlaceholderBody.Get()))
	{
		return false;
	}
	const bool bDressed = Sentinel->GetMesh() && Sentinel->GetMesh()->GetSkeletalMeshAsset();
	TestEqual(TEXT("the placeholder is hidden exactly when its body is on"), Sentinel->PlaceholderBody->IsVisible(), !bDressed);
	const float OverTheFloor =
		UCataclysmCombatOverlay::AnchorHeightFor(Sentinel) + Sentinel->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (SkippedWithoutFiles(*this, Sentinel, TEXT("its body, its place, its movements and its health bar were not checked.")))
	{
		return true;
	}
	for (const FString& File : Sentinel_t::Files())
	{
		TestNotNull(FString::Printf(TEXT("%s is there"), *File), FSoftObjectPath(File).TryLoad());
	}
	TestTrue(TEXT("**IT STANDS BACK BY 40 CM, ITS FEET ON THE CAPSULE'S BOTTOM**"),
			 Sentinel->GetMesh()->GetRelativeLocation().Equals(
				 FVector(-Sentinel_t::BodyLiesBackCm, 0.0, -Sentinel_t::SentinelCapsuleHalfHeight), 0.01));
	TestEqual(TEXT("and faces where the creature faces"), Sentinel->GetMesh()->GetRelativeRotation().Yaw, -90.0, 0.01);
	TestTrue(TEXT("its barrel has a mouth"), Sentinel->GetMesh()->DoesSocketExist(Sentinel_t::MuzzleBone));
	TestEqual(TEXT("**ITS HEALTH BAR HANGS 2.45 M OVER THE FLOOR**"), OverTheFloor, 245.0f, 0.1f);

	TestEqual(TEXT("its bolt is seen for one interval"), Sentinel->BoltAnimation ? Sentinel->BoltAnimation->GetPlayLength() : 0.0f,
			  Sentinel_t::BoltAnimationSeconds, 0.02f);
	TestTrue(TEXT("its mortar for longer than it loads"),
			 Sentinel->MortarAnimation && Sentinel->MortarAnimation->GetPlayLength() > Sentinel_t::MortarLeavesAtSeconds);
	TestEqual(TEXT("three deaths"), Sentinel->DeathAnimations.Num(), Sentinel_t::DeathAnimationCount);
	for (const TObjectPtr<UAnimSequence>& Death : Sentinel->DeathAnimations)
	{
		TestTrue(TEXT("each inside the four seconds a body is kept"), Death && Death->GetPlayLength() < 4.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelBodyShotsTest,
	"Cataclysm.SentinelBody.EachShotHasItsOwnMovementWhichEndsWhenItWalksOrIsStopped",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSentinelBodyShotsTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelBodyTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Sentinel_t* const Sentinel = SpawnSentinel(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Sentinel's brain"), BrainOf(Sentinel))
		|| SkippedWithoutFiles(*this, Sentinel, TEXT("what it is seen to do as it shoots was not checked.")))
	{
		return true;
	}
	const FVector Far(1000.0, 0.0, 0.0);
	Sentinel->UpdateLoopingAnimation();
	TestTrue(TEXT("set-up: it stands"), Sentinel->CurrentLoopingAnimation == Sentinel->IdleAnimation);

	BeginsToLoad(Sentinel, Sentinel_t::SiegeBoltAbility);
	TestTrue(TEXT("**THE BOLT'S MOVEMENT**"), Sentinel->LastPlayedAnimation == Sentinel->BoltAnimation);
	Pass(World, Sentinel, Sentinel_t::SiegeBoltWindUpSeconds);
	TestTrue(TEXT("it goes on while it loads"), Sentinel->IsPlayingAOneShot());
	Fires(Sentinel, Sentinel_t::SiegeBoltAbility, Far);
	Pass(World, Sentinel, 0.3f);
	TestTrue(TEXT("CONTROL: standing, it ends its movement after the bolt has left"), Sentinel->IsPlayingAOneShot());
	Pass(World, Sentinel, 0.3f);
	TestTrue(TEXT("and stands again"),
			 !Sentinel->IsPlayingAOneShot() && Sentinel->CurrentLoopingAnimation == Sentinel->IdleAnimation);

	BeginsToLoad(Sentinel, Sentinel_t::BrimstoneMortarAbility);
	TestTrue(TEXT("**THE MORTAR'S MOVEMENT**"), Sentinel->LastPlayedAnimation == Sentinel->MortarAnimation);
	Pass(World, Sentinel, Sentinel_t::BrimstoneMortarWindUpSeconds);
	Fires(Sentinel, Sentinel_t::BrimstoneMortarAbility, Far);
	Sentinel->GetCharacterMovement()->Velocity = FVector(Sentinel_t::DesignedWalkSpeedCmPerSecond, 0.0, 0.0);
	Sentinel->UpdateLoopingAnimation();
	TestTrue(TEXT("**IT WALKS AFTER THE SHELL, AND ITS LEGS WALK**"),
			 !Sentinel->IsPlayingAOneShot() && Sentinel->CurrentLoopingAnimation == Sentinel->JogAnimation);
	TestEqual(TEXT("at the pace its walk was made for"), UCataclysmCreatureAnimInstance::LoopPlayRate(Sentinel->GetMesh()), 1.0f, 0.001f);

	Sentinel->GetCharacterMovement()->Velocity = FVector::ZeroVector;
	Sentinel->UpdateLoopingAnimation();
	BeginsToLoad(Sentinel, Sentinel_t::BrimstoneMortarAbility);
	Pass(World, Sentinel, 0.5f);
	BrainOf(Sentinel)->WindingUpAbility = INDEX_NONE;
	Sentinel->UpdateLoopingAnimation();
	TestTrue(TEXT("**STOPPED BEFORE THE SHELL LEFT, IT IS NOT SEEN TO FIRE ONE**"),
			 !Sentinel->IsPlayingAOneShot() && Sentinel->CurrentLoopingAnimation == Sentinel->IdleAnimation);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelBodyWarningTest,
	"Cataclysm.SentinelBody.TheMortarsWarningRisesAsItLoadsAndDiesAfterTheShellOrWhenItIsStopped",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSentinelBodyWarningTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelBodyTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Sentinel_t* const Sentinel = SpawnSentinel(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Sentinel's brain"), BrainOf(Sentinel))
		|| SkippedWithoutFiles(*this, Sentinel, TEXT("whether its cracks light up was not checked.")))
	{
		return true;
	}
	const auto Warning = [Sentinel]() { return Says(Sentinel, Sentinel_t::WarningNumber); };
	const auto Left = [Sentinel]() { return Says(Sentinel, Sentinel_t::WarningLeftNumber); };
	const FVector Far(1000.0, 0.0, 0.0);
	TestEqual(TEXT("set-up: no warning, and all of it left"), Warning() * 10.0f + Left(), 1.0f, 0.001f);

	BeginsToLoad(Sentinel, Sentinel_t::SiegeBoltAbility);
	Pass(World, Sentinel, 0.3f);
	TestEqual(TEXT("CONTROL: a bolt lights nothing"), Warning(), 0.0f, 0.001f);
	Fires(Sentinel, Sentinel_t::SiegeBoltAbility, Far);
	Pass(World, Sentinel, 1.0f);

	BeginsToLoad(Sentinel, Sentinel_t::BrimstoneMortarAbility);
	Pass(World, Sentinel, 0.6f);
	TestEqual(TEXT("**THE LIGHT RISES WITH THE TIME IT LOADS**"), Warning(), 0.6f / Sentinel_t::BrimstoneMortarWindUpSeconds, 0.01f);
	Pass(World, Sentinel, 0.65f);
	TestEqual(TEXT("and is in the barrel as the shell leaves"), Warning(), 1.0f, 0.01f);
	Fires(Sentinel, Sentinel_t::BrimstoneMortarAbility, Far);
	Pass(World, Sentinel, 0.45f);
	TestEqual(TEXT("**THEN IT DIES**"), Left(), 0.5f, 0.01f);
	Pass(World, Sentinel, 0.45f);
	TestEqual(TEXT("**AND IS GONE WITHIN 0.85 S**"), Warning(), 0.0f, 0.001f);
	TestEqual(TEXT("ready for the next"), Left(), 1.0f, 0.001f);

	BeginsToLoad(Sentinel, Sentinel_t::BrimstoneMortarAbility);
	Pass(World, Sentinel, 0.6f);
	BrainOf(Sentinel)->WindingUpAbility = INDEX_NONE;
	Pass(World, Sentinel, 0.05f);
	TestTrue(TEXT("set-up: stopped, and still lit"), Warning() > 0.1f);
	Pass(World, Sentinel, 0.25f);
	TestEqual(TEXT("**STOPPED, IT GOES BACK WITHIN 0.2 S**"), Warning(), 0.0f, 0.001f);

	BeginsToLoad(Sentinel, Sentinel_t::BrimstoneMortarAbility);
	Pass(World, Sentinel, 0.6f);
	Sentinel->SetHealth(0.0f);
	Sentinel->HandleDeath();
	if (!TestNotNull(TEXT("set-up: it died with a movement"), Sentinel->DiedWith.Get()))
	{
		return false;
	}
	// NOTHING OF THE CREATURE IS ASKED EACH FRAME NOW: only the clock runs.
	CataclysmTestWorld::RunClock(World, 0.4f);
	TestEqual(TEXT("**DEAD, IT GOES BACK TOO**"), Warning(), 0.0f, 0.001f);
	TestEqual(TEXT("**AND ALL ITS GLOW IS OUT WITH ITS LAST MOVEMENT**"), Says(Sentinel, FCataclysmMinionBodies::BurnsOutInNumber),
			  Sentinel->DiedWith->GetPlayLength(), 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelBodyMuzzleTest,
	"Cataclysm.SentinelBody.BothShotsAreSeenToLeaveTheBarrelAndFlyWhereTheyDid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSentinelBodyMuzzleTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelBodyTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Sentinel_t* const Sentinel = SpawnSentinel(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Sentinel's brain"), BrainOf(Sentinel)))
	{
		return false;
	}
	const bool bDressed = Sentinel->GetMesh()->GetSkeletalMeshAsset() != nullptr;
	for (const int32 Ability : {Sentinel_t::SiegeBoltAbility, Sentinel_t::BrimstoneMortarAbility})
	{
		const TCHAR* const Name = Ability == Sentinel_t::SiegeBoltAbility ? TEXT("the bolt") : TEXT("the shell");
		Fires(Sentinel, Ability, FVector(1000.0, 0.0, 0.0));
		ACataclysmProjectile* const Shot = Sentinel->LastShotFired;
		if (!TestNotNull(Name, Shot))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("CONTROL: %s begins where the rule says, in its middle"), Name),
				 Shot->GetActorLocation().Equals(Sentinel->GetActorLocation(), 0.1));
		if (bDressed)
		{
			TestTrue(FString::Printf(TEXT("**%s IS SEEN AT THE BARREL'S MOUTH**"), Name),
					 (Shot->GetActorLocation() + Shot->DrawnBesideBy())
						 .Equals(Sentinel->GetMesh()->GetSocketLocation(Sentinel_t::MuzzleBone), 0.1));
		}
		for (int32 Step = 0; Step < 30 && FVector::Dist(Shot->GetActorLocation(), Sentinel->GetActorLocation()) < 500.0; ++Step)
		{
			Shot->Step(0.05f);
		}
		TestTrue(FString::Printf(TEXT("**AND ON %s'S OWN LINE FIVE METRES ON**"), Name), Shot->DrawnBesideBy().IsNearlyZero(0.1));
		Shot->Destroy();
	}
	if (!bDressed)
	{
		SkippedWithoutFiles(*this, Sentinel, TEXT("where its shots are seen to leave was not checked."));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelBodyHeldTest,
	"Cataclysm.SentinelBody.StunnedItKneelsAndKnockedDownItFallsLiesAndGetsUpInTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSentinelBodyHeldTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelBodyTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Sentinel_t* const Sentinel = SpawnSentinel(World, FVector::ZeroVector);
	Sentinel_t* const Other = SpawnSentinel(World, FVector(900.0, 0.0, 0.0));
	if (!TestNotNull(TEXT("a Sentinel's brain"), BrainOf(Sentinel)) || !TestNotNull(TEXT("and who holds it"), Other)
		|| SkippedWithoutFiles(*this, Sentinel, TEXT("what it shows while it is stunned or knocked down was not checked.")))
	{
		return true;
	}
	const auto Loops = [Sentinel]() { return GetNameSafe(Sentinel->CurrentLoopingAnimation); };
	const auto Played = [Sentinel]() { return GetNameSafe(Sentinel->LastPlayedAnimation); };

	Sentinel->UpdateLoopingAnimation();
	const FTransform Stood = Sentinel->GetMesh()->GetRelativeTransform();
	if (!TestTrue(TEXT("set-up: it is stunned"), UCataclysmSkillEffects::ApplyStun(Other, Sentinel, 1.0f, 0.0f, /*bStunIsDesigned=*/true)))
	{
		return false;
	}
	Sentinel->UpdateLoopingAnimation();
	TestEqual(TEXT("**IT GOES DOWN, AND STAYS**"), Played() + TEXT(" ") + Loops(), FString(TEXT("Sentinel_Stun Sentinel_Stunned")));
	Pass(World, Sentinel, 0.5f);
	TestTrue(TEXT("**NOTHING ELSE STOPS IT OR LEANS IT**, as a body with no movement for it is"), Sentinel->GetMesh()->GlobalAnimRateScale == 1.0f
			 && Sentinel->GetMesh()->GetRelativeTransform().Equals(Stood, 0.001));
	Pass(World, Sentinel, 0.7f);
	TestFalse(TEXT("set-up: the stun is over"), UCataclysmSkillEffects::IsStunned(Sentinel));
	TestEqual(TEXT("**THEN IT STANDS AGAIN**"), Loops(), FString(TEXT("Sentinel_Wait")));

	// WHAT WAS JUST STUNNED CANNOT BE KNOCKED DOWN until the time after a stun is over.
	Pass(World, Sentinel, UCataclysmSkillEffects::StunImmunityWindowSeconds);
	if (!TestTrue(TEXT("set-up: it is knocked down"),
				  UCataclysmSkillEffects::ApplyKnockdown(Other, Sentinel, 2.0f, 0.0f, /*bKnockdownIsDesigned=*/true)))
	{
		return false;
	}
	Sentinel->UpdateLoopingAnimation();
	TestEqual(TEXT("**IT FALLS, AND LIES**"), Played() + TEXT(" ") + Loops(), FString(TEXT("Sentinel_Fall Sentinel_Down")));
	Pass(World, Sentinel, 1.3f);
	TestTrue(TEXT("set-up: still held"), UCataclysmSkillEffects::IsKnockedDown(Sentinel));
	TestEqual(TEXT("**IT GETS UP BEFORE THE RULE LETS IT GO**"), Played(), FString(TEXT("Sentinel_GetUp")));
	Pass(World, Sentinel, 0.8f);
	TestFalse(TEXT("set-up: it is free"), UCataclysmSkillEffects::IsKnockedDown(Sentinel));
	TestEqual(TEXT("**AND STANDS THEN**"), Loops(), FString(TEXT("Sentinel_Wait")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelBodyShortKnockdownTest,
	"Cataclysm.SentinelBody.KnockedDownForLessTimeThanItNeedsItDoesBothFasterAndStandsWhenItMayAct",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSentinelBodyShortKnockdownTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelBodyTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Sentinel_t* const Other = SpawnSentinel(World, FVector(0.0, 3000.0, 0.0));
	if (!TestNotNull(TEXT("who knocks it down"), Other)
		|| SkippedWithoutFiles(*this, Other, TEXT("whether it stands in time after a short knockdown was not checked.")))
	{
		return true;
	}
	constexpr float Step = 0.02f;
	for (const float Held : {1.0f, 0.5f})
	{
		// A NEW ONE EACH TIME, so that nothing is left of the last.
		Sentinel_t* const Sentinel = SpawnSentinel(World, FVector(Held * 2000.0f, 0.0, 0.0));
		if (!TestNotNull(TEXT("a Sentinel"), Sentinel)
			|| !TestTrue(TEXT("set-up: it is knocked down"),
						 UCataclysmSkillEffects::ApplyKnockdown(Other, Sentinel, Held, 0.0f, /*bKnockdownIsDesigned=*/true)))
		{
			return false;
		}
		const auto Played = [Sentinel]() { return Sentinel->LastPlayedAnimation ? Sentinel->LastPlayedAnimation->GetName() : FString(); };
		Sentinel->UpdateLoopingAnimation();
		TestEqual(TEXT("it falls"), Played(), FString(TEXT("Sentinel_Fall")));
		float Down = 0.0f;
		float RoseAfter = -1.0f;
		while (UCataclysmSkillEffects::IsKnockedDown(Sentinel) && Down < 3.0f)
		{
			CataclysmTestWorld::RunClock(World, Step, Step);
			Down += Step;
			Sentinel->UpdateLoopingAnimation();
			if (RoseAfter < 0.0f && Played() == TEXT("Sentinel_GetUp"))
			{
				RoseAfter = Down;
			}
		}
		TestEqual(TEXT("set-up: it was held that long"), Down, Held, 0.05f);
		// FALLING TAKES 0.6 S AND GETTING UP 0.9, so two fifths of a time too short for both.
		TestEqual(FString::Printf(TEXT("**HELD FOR %.1f S IT GETS UP AFTER ITS SHARE OF THEM**"), Held), RoseAfter, Held * 0.4f, 0.05f);
		TestTrue(TEXT("**AND IS UP WHEN IT MAY ACT AGAIN**"),
				 Sentinel->OneShotEndsAtSeconds <= static_cast<float>(World->GetTimeSeconds()) + Step + UE_KINDA_SMALL_NUMBER);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSentinelBodyBurstTest,
	"Cataclysm.SentinelBody.AsItsBarrelBurstsTheLightRunsBackDownTheTailAndInNoOtherDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSentinelBodyBurstTest::RunTest(const FString&)
{
	using namespace CataclysmSentinelBodyTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	for (const bool bBursts : {true, false})
	{
		Sentinel_t* const Sentinel = SpawnSentinel(World, FVector(bBursts ? 0.0 : 2000.0, 0.0, 0.0));
		if (!TestNotNull(TEXT("a Sentinel"), Sentinel)
			|| SkippedWithoutFiles(*this, Sentinel, TEXT("whether its light runs back as its barrel bursts was not checked.")))
		{
			return true;
		}
		if (!TestTrue(TEXT("set-up: the death in which it bursts is the second"),
					  Sentinel->DeathAnimations.IsValidIndex(Sentinel_t::BackfiresDeath)
						  && Sentinel->DeathAnimations[Sentinel_t::BackfiresDeath]
						  && Sentinel->DeathAnimations[Sentinel_t::BackfiresDeath]->GetName().EndsWith(TEXT("Death_Backfires"))))
		{
			return false;
		}
		// WHICHEVER IS DRAWN IS THE ONE THIS IS ABOUT.
		for (int32 Index = 0; Index < Sentinel->DeathAnimations.Num(); ++Index)
		{
			if (bBursts)
			{
				Sentinel->DeathAnimations[Index] = Sentinel->DeathAnimations[Sentinel_t::BackfiresDeath];
			}
			else if (Index == Sentinel_t::BackfiresDeath)
			{
				Sentinel->DeathAnimations[Index] = nullptr;
			}
		}
		Sentinel->SetHealth(0.0f);
		Sentinel->HandleDeath();
		const auto Warning = [Sentinel]() { return Says(Sentinel, Sentinel_t::WarningNumber); };
		const float Lit = bBursts ? 1.0f : 0.0f;
		CataclysmTestWorld::RunClock(World, 0.5f, 0.02f);
		TestEqual(TEXT("before the burst no light runs"), Warning(), 0.0f, 0.001f);
		CataclysmTestWorld::RunClock(World, 0.1f, 0.02f);
		TestEqual(TEXT("**IT STANDS IN THE BARREL AS THAT BURSTS**, and in no other death"), Warning(), Lit * 0.94f, 0.05f);
		CataclysmTestWorld::RunClock(World, 0.4f, 0.02f);
		TestEqual(TEXT("**THEN IT RUNS BACK**"), Warning(), Lit * 0.47f, 0.05f);
		CataclysmTestWorld::RunClock(World, 0.5f, 0.02f);
		TestEqual(TEXT("**AND IS GONE**"), Warning(), 0.0f, 0.001f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
