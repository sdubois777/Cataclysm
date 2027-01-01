// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Misc/App.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmWraithCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameplayTagsManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Death's Wraith, 2026-11-26: the design the project owner approved that day. Its numbers are held to the model by
 * `tools/tests/test_wraith_matches_the_model.py`; these hold what the numbers do in a world.
 *
 * Helpers are named after the subject, so no unity build meets two of one name.
 */
namespace CataclysmWraithTest
{
	using Wraith_t = ACataclysmWraithCharacter;

	/** One frame at sixty frames a second, the slice every charge test advances by. */
	constexpr float WraithTestFrameSeconds = 1.0f / 60.0f;

	ACataclysmWraithCharacter* SpawnWraith(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<ACataclysmWraithCharacter>(ACataclysmWraithCharacter::StaticClass(), Where,
															 FRotator::ZeroRotator, Params);
	}

	/** A plain creature on the players' side, which the Wraith's searches find, put exactly where it is wanted: spawned
	 *  far away and then moved, so two capsules at contact do not shove each other first. */
	ACataclysmEnemyCharacter* WraithTestTarget(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Target = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), FVector(20000.0f, 20000.0f, 0.0f), FRotator::ZeroRotator);
		if (!Target)
		{
			return nullptr;
		}
		Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		Target->SetHealth(100000.0f);
		Target->SetActorLocation(Where);
		return Target;
	}

	float WraithTestHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Actor);
		return AbilitySystem ? AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
							 : -1.0f;
	}

	const FCataclysmEnemyAbility* WraithTestAbilityNamed(const TArray<FCataclysmEnemyAbility>& Abilities,
														 const TCHAR* Name)
	{
		return Abilities.FindByPredicate([Name](const FCataclysmEnemyAbility& One) { return One.Name == FName(Name); });
	}
}

#define CATACLYSM_WRAITH_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_WRAITH_TEST(FCataclysmWraithHelmLayersTest, "Cataclysm.Wraith.WhatLiesOnItsBodyLiesOnItsHelmAndItsOutlineComesBack")
{
	using namespace CataclysmWraithTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmWraithCharacter* Wraith = SpawnWraith(World, FVector::ZeroVector);
	UMaterialInterface* const Any = UMaterial::GetDefaultMaterial(MD_Surface);
	if (!TestNotNull(TEXT("a Wraith"), Wraith) || !TestNotNull(TEXT("a material"), Any))
	{
		return false;
	}
	// AS THE REAPER'S LOOK PUTS ITS OUTLINE ON ALL THREE.
	UMaterialInterface* const Outline = UMaterialInstanceDynamic::Create(Any, Wraith);
	Wraith->GetMesh()->SetOverlayMaterial(Outline);
	Wraith->Helm->SetOverlayMaterial(Outline);
	Wraith->Scythe->SetOverlayMaterial(Outline);
	const FName Why(TEXT("Test"));
	UCataclysmBodyLayers::PutOn(*Wraith->GetMesh(), *Any, Why);
	const UMaterialInterface* const Laid = Wraith->GetMesh()->GetOverlayMaterial();
	TestTrue(TEXT("**what is laid on its body lies on its helm**"), Laid && Laid != Outline && Wraith->Helm->GetOverlayMaterial() == Laid);
	TestTrue(TEXT("its scythe is no part of its body"), Wraith->Scythe->GetOverlayMaterial() == Outline);
	UCataclysmBodyLayers::TakeOff(*Wraith->GetMesh(), Why);
	TestTrue(TEXT("**AND THE HELM HAS ITS OUTLINE AGAIN**, as the body has"),
			 Wraith->GetMesh()->GetOverlayMaterial() == Outline && Wraith->Helm->GetOverlayMaterial() == Outline);
	return true;
}

CATACLYSM_WRAITH_TEST(FCataclysmWraithProfileTest, "Cataclysm.Wraith.ItCarriesItsDesignedProfile")
{
	using namespace CataclysmWraithTest;
	// WHAT THE CONSTRUCTOR SETS, read off a spawned Wraith rather than the header: its archetype row, reach, interval,
	// evasion and walk. THE CONTROL: the walk is not Unreal's default 600, which an enemy that forgot to set it keeps.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmWraithCharacter* Wraith = SpawnWraith(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Wraith"), Wraith))
	{
		return false;
	}
	TestEqual(TEXT("it is the Wraith row of EnemyArchetypes"), Wraith->ArchetypeRow, FName(TEXT("Wraith")));
	TestEqual(TEXT("its scythe reaches 1.6 metres"), Wraith->AttackReachCm(), Wraith_t::DesignedMeleeReachCm, 0.01f);
	TestEqual(TEXT("it swings every 1.25 seconds"), Wraith->DesignedSecondsBetweenAttacks(),
			  Wraith_t::DesignedAttackIntervalSeconds, 0.001f);
	TestEqual(TEXT("with 13% evasion"), Wraith->EvasionPercent, Wraith_t::DesignedEvasionPercent, 0.001f);
	const UCharacterMovementComponent* Movement = Wraith->GetCharacterMovement();
	if (!TestNotNull(TEXT("a movement component"), Movement))
	{
		return false;
	}
	TestEqual(TEXT("and walks at 5 metres a second"), Movement->MaxWalkSpeed, Wraith_t::DesignedWalkSpeedCmPerSecond,
			  0.01f);
	TestNotEqual(TEXT("CONTROL: not Unreal's default walk"), Movement->MaxWalkSpeed, 600.0f);
	TestFalse(TEXT("and it is no Reaper"), Wraith->bIsTheReaper);
	return true;
}

CATACLYSM_WRAITH_TEST(FCataclysmWraithAbilitiesTest, "Cataclysm.Wraith.ItsDashAndItsGrabCoverTheGroundBeyondItsReach")
{
	using namespace CataclysmWraithTest;
	// TWO ABILITIES BESIDE ITS SWING, IN BANDS THAT MEET AND DO NOT OVERLAP: Soul Grab from Reap's 1.6 metres to 4, the
	// dash from 4 to 8. Both marked, the dash as a lane and the grab as a ring.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmWraithCharacter* Wraith = SpawnWraith(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Wraith"), Wraith))
	{
		return false;
	}
	const TArray<FCataclysmEnemyAbility> Abilities = Wraith->EnemyAbilities();
	TestEqual(TEXT("two abilities beside its swing, three in all"), Abilities.Num(), 2);
	const FCataclysmEnemyAbility* Dash = WraithTestAbilityNamed(Abilities, TEXT("Phase Dash"));
	const FCataclysmEnemyAbility* Grab = WraithTestAbilityNamed(Abilities, TEXT("Soul Grab"));
	if (!TestNotNull(TEXT("Phase Dash"), Dash) || !TestNotNull(TEXT("Soul Grab"), Grab))
	{
		return false;
	}
	TestEqual(TEXT("Soul Grab begins where Reap ends"), Grab->MinRangeCm, Wraith->AttackReachCm(), 0.01f);
	TestEqual(TEXT("and the dash where Soul Grab ends"), Dash->MinRangeCm, Grab->MaxRangeCm, 0.01f);
	TestEqual(TEXT("the dash reaches 8 metres"), Dash->MaxRangeCm, Wraith_t::PhaseDashRangeCm, 0.01f);
	TestTrue(TEXT("the dash is a marked lane"),
			 Dash->Shape == ECataclysmSkillShape::Movement && Dash->MarkerRadiusCm >= 100.0f && Dash->WindUpSeconds > 0.0f);
	TestTrue(TEXT("the grab is a marked ring"),
			 Grab->Shape == ECataclysmSkillShape::Strike && Grab->MarkerRadiusCm == Wraith_t::SoulGrabRadiusCm
			 && Grab->WindUpSeconds > 0.0f);
	return true;
}

CATACLYSM_WRAITH_TEST(FCataclysmWraithDashTest, "Cataclysm.Wraith.PhaseDashRunsThroughThePlayerAndOutTheOtherSide")
{
	using namespace CataclysmWraithTest;
	// A TARGET 6 METRES AHEAD, IN THE LANE. The dash aimed at the lane's far end runs its whole 8 metres, through the
	// target, and ends 2 metres beyond it; the target is hit once and NOT SHOVED (it goes through, not into).
	// THE CONTROL: a second target 2 metres off the lane's side is neither hit nor moved.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmWraithCharacter* Wraith = SpawnWraith(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* InTheLane = WraithTestTarget(World, FVector(600.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* OffTheLane = WraithTestTarget(World, FVector(300.0f, 300.0f, 0.0f));
	if (!TestNotNull(TEXT("a Wraith"), Wraith) || !TestNotNull(TEXT("a target in the lane"), InTheLane)
		|| !TestNotNull(TEXT("a target off it"), OffTheLane))
	{
		return false;
	}
	// A BLOW WORTH SOMETHING, set as the Hellhound's tests set theirs: a fresh creature's attack is not a design.
	Wraith->SetAttackDamage(50.0f);
	const FVector InLaneStood = InTheLane->GetActorLocation();
	const FVector OffLaneStood = OffTheLane->GetActorLocation();
	const float InLaneBefore = WraithTestHealthOf(InTheLane);
	const float OffLaneBefore = WraithTestHealthOf(OffTheLane);

	Wraith->UseEnemyAbility(Wraith_t::PhaseDashAbility, InTheLane, FVector(Wraith_t::PhaseDashRangeCm, 0.0f, 0.0f));
	if (!TestTrue(TEXT("the dash started"), Wraith->IsCharging()))
	{
		return false;
	}
	int32 Frames = 0;
	while (Wraith->IsCharging() && Frames < 400)
	{
		Wraith->AdvanceCharge(WraithTestFrameSeconds);
		++Frames;
	}
	const float PerFrame = Wraith_t::PhaseDashSpeedCmPerSecond * WraithTestFrameSeconds;
	TestTrue(*FString::Printf(TEXT("it ran its 8 metres: %.1f cm"), Wraith->ChargeTravelledCm),
			 FMath::Abs(Wraith->ChargeTravelledCm - Wraith_t::PhaseDashRangeCm) <= PerFrame);
	TestTrue(*FString::Printf(TEXT("and came out beyond the target: x=%.1f against its %.1f"),
							  static_cast<float>(Wraith->GetActorLocation().X), static_cast<float>(InLaneStood.X)),
			 Wraith->GetActorLocation().X > InLaneStood.X + 150.0);
	TestTrue(*FString::Printf(TEXT("the target in the lane was hit: %.1f to %.1f"), InLaneBefore,
							  WraithTestHealthOf(InTheLane)),
			 WraithTestHealthOf(InTheLane) < InLaneBefore);
	TestTrue(TEXT("and not shoved"),
			 FVector::Dist2D(InTheLane->GetActorLocation(), InLaneStood) < 1.0);
	TestEqual(TEXT("CONTROL: the target off the lane took nothing"), WraithTestHealthOf(OffTheLane), OffLaneBefore,
			  0.01f);
	TestTrue(TEXT("CONTROL: and did not move"), FVector::Dist2D(OffTheLane->GetActorLocation(), OffLaneStood) < 1.0);
	return true;
}

CATACLYSM_WRAITH_TEST(FCataclysmWraithSoulGrabTest, "Cataclysm.Wraith.SoulGrabHitsAndPullsWhoeverIsInTheRing")
{
	using namespace CataclysmWraithTest;
	// A TARGET 3 METRES AWAY, INSIDE THE 4 METRE RING: Soul Grab hits it and pulls it to within Reap's reach.
	// THE CONTROL: a target 5 metres away, outside the ring, is neither hit nor moved.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmWraithCharacter* Wraith = SpawnWraith(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Inside = WraithTestTarget(World, FVector(300.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Outside = WraithTestTarget(World, FVector(0.0f, 500.0f, 0.0f));
	if (!TestNotNull(TEXT("a Wraith"), Wraith) || !TestNotNull(TEXT("a target inside"), Inside)
		|| !TestNotNull(TEXT("a target outside"), Outside))
	{
		return false;
	}
	// A BLOW WORTH SOMETHING, set as the Hellhound's tests set theirs: a fresh creature's attack is not a design.
	Wraith->SetAttackDamage(50.0f);
	const float InsideBefore = WraithTestHealthOf(Inside);
	const float OutsideBefore = WraithTestHealthOf(Outside);
	const FVector OutsideStood = Outside->GetActorLocation();

	Wraith->UseEnemyAbility(Wraith_t::SoulGrabAbility, Inside, Inside->GetActorLocation());
	TestEqual(TEXT("it caught one"), Wraith->LastSoulGrabCaught, 1);
	TestTrue(*FString::Printf(TEXT("the one inside was hit: %.1f to %.1f"), InsideBefore, WraithTestHealthOf(Inside)),
			 WraithTestHealthOf(Inside) < InsideBefore);
	const float Gap = static_cast<float>(FVector::Dist2D(Inside->GetActorLocation(), Wraith->GetActorLocation()));
	TestTrue(*FString::Printf(TEXT("and pulled to within Reap's reach: %.1f cm"), Gap),
			 Gap <= Wraith_t::DesignedMeleeReachCm);
	TestEqual(TEXT("CONTROL: the one outside took nothing"), WraithTestHealthOf(Outside), OutsideBefore, 0.01f);
	TestTrue(TEXT("CONTROL: and was not moved"), FVector::Dist2D(Outside->GetActorLocation(), OutsideStood) < 1.0);
	return true;
}

/**
 * "Each enemy you move" counts an enemy Soul Grab leaves standing because it is at the Wraith's side already, as it
 * counts one Soul Grab pulls there. The Singularity's tree, 2026-12-21: a Wraith that follows a player who holds the
 * Ritualist's Conduit pulls in that player's name, so a gap of a few centimetres may not decide whether it pays. Asked
 * here of the Wraith itself, which is its own mover without that keystone.
 */
CATACLYSM_WRAITH_TEST(FCataclysmWraithSoulGrabNearTest,
					  "Cataclysm.SingularityTree.SoulGrabCountsAnEnemyAtItsSideAsItCountsOneItPullsThere")
{
	using namespace CataclysmWraithTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const float AtItsSide = Wraith_t::SoulGrabLeavesAtCm - 5.0f;
	for (const TPair<const TCHAR*, float>& Case :
		 {TPair<const TCHAR*, float>(TEXT("one at its side already"), AtItsSide),
		  TPair<const TCHAR*, float>(TEXT("one it pulls there"), 300.0f)})
	{
		ACataclysmWraithCharacter* Wraith = SpawnWraith(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Caught = WraithTestTarget(World, FVector(Case.Value, 0.0f, 0.0f));
		UCataclysmAbilitySystemComponent* System =
			Wraith ? Cast<UCataclysmAbilitySystemComponent>(Wraith->GetAbilitySystemComponent()) : nullptr;
		if (!TestNotNull(TEXT("a Wraith's ability system"), System) || !TestNotNull(TEXT("a target"), Caught))
		{
			return false;
		}
		TestTrue(TEXT("CONTROL: it has moved nobody yet"), System->SecondsSinceEnemyMoved() < 0.0f);
		const FVector Stood = Caught->GetActorLocation();
		Wraith->UseEnemyAbility(Wraith_t::SoulGrabAbility, Caught, Stood);
		TestEqual(*FString::Printf(TEXT("%s: Soul Grab caught it"), Case.Key), Wraith->LastSoulGrabCaught, 1);
		TestEqual(*FString::Printf(TEXT("%s: whether it was moved"), Case.Key),
				  FVector::Dist2D(Caught->GetActorLocation(), Stood) > 1.0, Case.Value > AtItsSide);
		TestTrue(*FString::Printf(TEXT("%s: it counts as moved"), Case.Key), System->SecondsSinceEnemyMoved() >= 0.0f);
		// THE NEXT CASE STARTS ON EMPTY GROUND.
		Wraith->Destroy();
		Caught->Destroy();
	}
	return true;
}

CATACLYSM_WRAITH_TEST(FCataclysmWraithReapTest, "Cataclysm.Wraith.ReapCatchesWhatIsInItsArcAndNothingBehindIt")
{
	using namespace CataclysmWraithTest;
	// TWO TARGETS IN THE SCYTHE'S ARC IN FRONT: its target and a second beside it, both struck. THE CONTROL: a third
	// within reach but BEHIND the Wraith is not.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmWraithCharacter* Wraith = SpawnWraith(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Ahead = WraithTestTarget(World, FVector(120.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Beside = WraithTestTarget(World, FVector(110.0f, 60.0f, 0.0f));
	ACataclysmEnemyCharacter* Behind = WraithTestTarget(World, FVector(-120.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("a Wraith"), Wraith) || !TestNotNull(TEXT("a target ahead"), Ahead)
		|| !TestNotNull(TEXT("one beside it"), Beside) || !TestNotNull(TEXT("one behind"), Behind))
	{
		return false;
	}
	// A BLOW WORTH SOMETHING, set as the Hellhound's tests set theirs: a fresh creature's attack is not a design.
	Wraith->SetAttackDamage(50.0f);
	const float AheadBefore = WraithTestHealthOf(Ahead);
	const float BesideBefore = WraithTestHealthOf(Beside);
	const float BehindBefore = WraithTestHealthOf(Behind);

	Wraith->AttackTarget(Ahead);
	TestEqual(TEXT("it caught two"), Wraith->LastReapCaught, 2);
	TestTrue(TEXT("its target was struck"), WraithTestHealthOf(Ahead) < AheadBefore);
	TestTrue(TEXT("and the one beside it in the arc"), WraithTestHealthOf(Beside) < BesideBefore);
	TestEqual(TEXT("CONTROL: the one behind it was not"), WraithTestHealthOf(Behind), BehindBefore, 0.01f);
	return true;
}

/**
 * Every hit of Reap is a melee hit, its two arc targets as well as its own target, and Soul Grab's hit is a melee area
 * hit, from a tag list carrying `Keyword.CC`. The coordinating session's ruling of 2026-12-20, under the owner's rule of one ability, one kind
 * of hit: until then the arc targets and Soul Grab's ring passed no tags and were neither melee, ranged nor a spell.
 * CONTROL: a hit from the same Wraith passed no tags, as those two were, is not melee, so the check reads the flag; and
 * Reap's hits are not area hits, so the area check on Soul Grab reads that flag. `Keyword.CC` is read off Soul Grab's
 * parsed tag list, not off the hit notice: a notice carries the tags of a blow that names no skill only when the blow is
 * named (`UCataclysmSkillEffects::SkillTagsOfABlowWithNoSkill`), and a creature ability's hit is not, so the notice's
 * skill tags are null for it. The first window of this change, 2026-12-20, read them there and failed for that reason.
 */
CATACLYSM_WRAITH_TEST(FCataclysmWraithBlowFlagsTest, "Cataclysm.Wraith.EveryReapHitAndSoulGrabIsAMeleeHit")
{
	using namespace CataclysmWraithTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmWraithCharacter* Wraith = SpawnWraith(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Ahead = WraithTestTarget(World, FVector(120.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Left = WraithTestTarget(World, FVector(110.0f, 60.0f, 0.0f));
	ACataclysmEnemyCharacter* Right = WraithTestTarget(World, FVector(110.0f, -60.0f, 0.0f));
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestNotNull(TEXT("a Wraith"), Wraith) || !TestNotNull(TEXT("a target ahead"), Ahead)
		|| !TestNotNull(TEXT("one to its left"), Left) || !TestNotNull(TEXT("one to its right"), Right)
		|| !TestNotNull(TEXT("the notices"), Events))
	{
		return false;
	}
	// A BLOW WORTH SOMETHING, set as the Hellhound's tests set theirs: a fresh creature's attack is not a design.
	Wraith->SetAttackDamage(50.0f);
	const FGameplayTag CrowdControl =
		UGameplayTagsManager::Get().RequestGameplayTag(FName(TEXT("Keyword.CC")), false);

	// EVERY HIT THE WRAITH LANDS: on whom, whether melee, and whether its tags held `Keyword.CC`.
	struct FWraithHit
	{
		const AActor* Target;
		bool bMelee;
		bool bArea;
	};
	TArray<FWraithHit> Hits;
	const FDelegateHandle Handle = Events->OnHit.AddLambda(
		[&Hits, Wraith](const FCataclysmHitNotice& Notice)
		{
			if (Notice.Attacker == Wraith && !Notice.bDamageOverTime)
			{
				Hits.Add({Notice.Target, Notice.bIsMelee, Notice.bArea});
			}
		});
	ON_SCOPE_EXIT { Events->OnHit.Remove(Handle); };

	// CONTROL: a hit passed no tags, as Reap's arc targets and Soul Grab were, is not melee.
	UCataclysmSkillEffects::ApplyHit(Wraith, Ahead, 100.0f);
	if (TestEqual(TEXT("set-up: the untagged hit landed"), Hits.Num(), 1))
	{
		TestFalse(TEXT("**CONTROL: a hit passed no tags is not melee**"), Hits[0].bMelee);
	}

	// REAP: its target and both in the arc, each a melee hit.
	Hits.Reset();
	Wraith->AttackTarget(Ahead);
	TestEqual(TEXT("set-up: Reap caught three"), Wraith->LastReapCaught, 3);
	TestEqual(TEXT("set-up: three hits landed"), Hits.Num(), 3);
	for (const ACataclysmEnemyCharacter* Struck : {Ahead, Left, Right})
	{
		const FWraithHit* On = Hits.FindByPredicate([Struck](const FWraithHit& Hit) { return Hit.Target == Struck; });
		if (TestNotNull(*FString::Printf(TEXT("set-up: Reap struck %s"), *Struck->GetName()), On))
		{
			TestTrue(*FString::Printf(TEXT("**Reap's hit on %s is melee**"), *Struck->GetName()), On->bMelee);
			TestFalse(*FString::Printf(TEXT("CONTROL: and not an area hit on %s"), *Struck->GetName()), On->bArea);
		}
	}

	// SOUL GRAB: everything in its ring, each a melee area hit; and its tag list carries `Keyword.CC`.
	TestTrue(TEXT("set-up: Keyword.CC is in the vocabulary"), CrowdControl.IsValid());
	TestTrue(TEXT("**Soul Grab's tags carry Keyword.CC**"),
		UCataclysmSkillShapes::TagsFromCell(Wraith_t::SoulGrabTags).HasTagExact(CrowdControl));
	Hits.Reset();
	Wraith->UseEnemyAbility(Wraith_t::SoulGrabAbility, Ahead, Ahead->GetActorLocation());
	TestEqual(TEXT("set-up: Soul Grab caught three"), Wraith->LastSoulGrabCaught, 3);
	if (TestEqual(TEXT("set-up: three hits landed"), Hits.Num(), 3))
	{
		for (const FWraithHit& Hit : Hits)
		{
			TestTrue(TEXT("**Soul Grab's hit is melee**"), Hit.bMelee);
			TestTrue(TEXT("**and an area hit**"), Hit.bArea);
		}
	}
	return true;
}

CATACLYSM_WRAITH_TEST(FCataclysmWraithReaperTest, "Cataclysm.Wraith.AsTheReaperItWalksSlowlyAndNeitherDashesNorGrabs")
{
	using namespace CataclysmWraithTest;
	// THE REAPER'S FORM (the owner's ruling that the Wraith art plays The Reaper, kept to the row's "slowly"): slower than
	// the slowest class's 3.5 metres a second, and no dash or pull. THE CONTROL: before it, the same Wraith walks at 5
	// and has both.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmWraithCharacter* Wraith = SpawnWraith(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Wraith"), Wraith))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: an ordinary Wraith has its dash and its grab"), Wraith->EnemyAbilities().Num(), 2);
	TestTrue(TEXT("CONTROL: and walks faster than any class"), Wraith->GetCharacterMovement()->MaxWalkSpeed > 460.0f);

	Wraith->BecomeTheReaper();
	// ITS WALK IS HALF THE PLAYER'S SINCE ISSUE #2988, set on every beat by the game mode; here from the player's default.
	Wraith->FollowThePlayersWalk(ACataclysmPlayerCharacter::DefaultWalkSpeedCmPerSecond);
	TestTrue(TEXT("it is the Reaper"), Wraith->bIsTheReaper);
	// ITS ONE ABILITY IS ITS SCYTHE, since 2026-12-23 raised for a second over a half circle; before it had none.
	const TArray<FCataclysmEnemyAbility> Of = Wraith->EnemyAbilities();
	if (!TestEqual(TEXT("with neither, and one ability"), Of.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("which is Reap"), Of[Wraith_t::TheReapersReap].Name, FName(TEXT("Reap")));
	TestEqual(TEXT("**marked as a half circle**"), Of[0].ConeAngleDegrees, 180.0f, 0.01f);
	TestEqual(TEXT("**of 2.1 m**"), Of[0].MarkerRadiusCm, 210.0f, 0.01f);
	TestFalse(TEXT("**that is drawn**"), Of[0].bDrawsNoMarker);
	TestEqual(TEXT("**for one second**"), Of[0].WindUpSeconds, 1.0f, 0.001f);
	TestTrue(TEXT("and its basic attack still"), Of[0].bIsBasicAttack);
	TestTrue(TEXT("begun nearer than the half circle's edge"), Of[0].MaxRangeCm < Of[0].MarkerRadiusCm);
	TestTrue(TEXT("and wherever its brain stops walking"), Of[0].MaxRangeCm
		>= ACataclysmEnemyController::ReachAgainstCm(Wraith, nullptr) + ACataclysmEnemyController::ContactToleranceCm);
	TestEqual(*FString::Printf(TEXT("walking at half the player's walk: %.1f cm/s"), Wraith->GetCharacterMovement()->MaxWalkSpeed),
			  Wraith->GetCharacterMovement()->MaxWalkSpeed,
			  ACataclysmPlayerCharacter::DefaultWalkSpeedCmPerSecond * ACataclysmWraithCharacter::ReaperShareOfPlayersWalk, 0.5f);
	TestTrue(TEXT("slower than the slowest class"), Wraith->GetCharacterMovement()->MaxWalkSpeed < 350.0f);
	return true;
}

CATACLYSM_WRAITH_TEST(FCataclysmWraithReaperReapTest, "Cataclysm.Wraith.TheReapersBlowFallsOnItsMarkedHalfCircleAndNowhereElse")
{
	using namespace CataclysmWraithTest;
	// THE OWNER, 2026-12-23: "He raises the scythe for one second over a marked half circle. Step out and he misses." Four
	// stand in the half circle, one more than an ordinary Reap may catch, and all are struck; one behind it, and one 2.3 m
	// ahead, are not, though the Reaper is turned round and pushed forward in between. CONTROLS: an ordinary Wraith still
	// strikes at once by `AttackTarget`, which the Reaper's no longer does.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmWraithCharacter* Reaper = SpawnWraith(World, FVector::ZeroVector);
	ACataclysmWraithCharacter* Ordinary = SpawnWraith(World, FVector(0.0f, 3000.0f, 0.0f));
	ACataclysmEnemyCharacter* OrdinarysTarget = WraithTestTarget(World, FVector(120.0f, 3000.0f, 0.0f));
	const FVector Within[] = {{200.0, 0.0, 0.0}, {120.0, 100.0, 0.0}, {30.0, 190.0, 0.0}, {30.0, -190.0, 0.0}};
	const FVector Without[] = {{-120.0, 0.0, 0.0}, {230.0, 0.0, 0.0}};
	TArray<ACataclysmEnemyCharacter*> In;
	TArray<ACataclysmEnemyCharacter*> Out;
	for (const FVector& Where : Within)
	{
		In.Add(WraithTestTarget(World, Where));
	}
	for (const FVector& Where : Without)
	{
		Out.Add(WraithTestTarget(World, Where));
	}
	if (!TestNotNull(TEXT("a Reaper"), Reaper) || !TestNotNull(TEXT("an ordinary Wraith"), Ordinary)
		|| !TestNotNull(TEXT("its target"), OrdinarysTarget) || !TestFalse(TEXT("everybody round it"), In.Contains(nullptr) || Out.Contains(nullptr)))
	{
		return false;
	}
	Reaper->BecomeTheReaper();
	Reaper->SetAttackDamage(50.0f);
	Ordinary->SetAttackDamage(50.0f);
	const float Whole = WraithTestHealthOf(In[0]);

	Ordinary->AttackTarget(OrdinarysTarget);
	TestTrue(TEXT("CONTROL: the ordinary Wraith's swing lands at once"), WraithTestHealthOf(OrdinarysTarget) < Whole);
	Reaper->AttackTarget(In[0]);
	TestEqual(TEXT("**the Reaper's does not**"), WraithTestHealthOf(In[0]), Whole, 0.01f);

	Reaper->BeginEnemyAbilityWindUp(Wraith_t::TheReapersReap, In[0]);
	const float RaisedAt = Reaper->LastPlayedRate;
	TestEqual(TEXT("raising it strikes nobody"), WraithTestHealthOf(In[0]), Whole, 0.01f);
	World->TimeSeconds += Wraith_t::ReaperReapWindUpSeconds;
	Reaper->SetActorLocationAndRotation(FVector(60.0, 0.0, 0.0), FRotator(0.0, 180.0, 0.0));
	Reaper->UseEnemyAbility(Wraith_t::TheReapersReap, In[0], FVector(200.0, 0.0, 0.0));
	TestEqual(TEXT("**it caught the four in the half circle**"), Reaper->LastReapCaught, In.Num());
	for (int32 Index = 0; Index < In.Num(); ++Index)
	{
		TestTrue(*FString::Printf(TEXT("**struck: %s**"), *Within[Index].ToString()), WraithTestHealthOf(In[Index]) < Whole);
	}
	for (int32 Index = 0; Index < Out.Num(); ++Index)
	{
		TestEqual(*FString::Printf(TEXT("**missed: %s**"), *Without[Index].ToString()), WraithTestHealthOf(Out[Index]), Whole, 0.01f);
	}
	if (Reaper->ReapAnimations.Num() > 0 && Reaper->ReapAnimations[0])
	{
		TestEqual(TEXT("the swing was slowed so that it comes down on the blow"), RaisedAt,
				  Wraith_t::ReaperStrikeSecondsIntoClip / Wraith_t::ReaperReapWindUpSeconds, 0.001f);
		TestEqual(TEXT("and runs at its own speed after it"), Reaper->GetMesh()->GetPlayRate(), 1.0f, 0.001f);
		TestTrue(TEXT("for the rest of the clip"), Reaper->IsPlayingAOneShot());
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the owner's Wraith pack is not present, so no swing was played and its "
														 "slower raise was not checked; whom the blow strikes was."));
	}
	return true;
}

CATACLYSM_WRAITH_TEST(FCataclysmWraithReaperLookTest, "Cataclysm.Wraith.OnlyTheReaperWearsTheBlackSkinAndTheGlow")
{
	using namespace CataclysmWraithTest;
	// ISSUE #3502, the owner: "indistinguishable from other wraiths". THE CONTROL is an ordinary Wraith beside it.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmWraithCharacter* Ordinary = SpawnWraith(World, FVector::ZeroVector);
	ACataclysmWraithCharacter* Reaper = SpawnWraith(World, FVector(500.0, 0.0, 0.0));
	if (!TestNotNull(TEXT("a Wraith"), Ordinary) || !TestNotNull(TEXT("and another"), Reaper))
	{
		return false;
	}
	Reaper->BecomeTheReaper();

	// OUR OWN TWO FILES, which every checkout has.
	const UObject* Outline = FSoftObjectPath(ACataclysmWraithCharacter::ReaperOutlinePath).TryLoad();
	TestNotNull(TEXT("the light on its outline is there"), Outline);
	TestNotNull(TEXT("and the light round it"), FSoftObjectPath(ACataclysmWraithCharacter::ReaperGlowPath).TryLoad());
	TestNull(TEXT("CONTROL: an ordinary Wraith has no light round it"), Ordinary->ReaperGlow.Get());
	// WHAT IS ASKED FOR BEFORE IT APPEARS: twenty-three files, each named once, and its own among them.
	const TArray<FString> Asked = ACataclysmWraithCharacter::WhatTheReaperAppearsWith();
	TestEqual(TEXT("every file it appears with is asked for early"), TSet<FString>(Asked).Num(), 23);
	TestEqual(TEXT("and none twice"), Asked.Num(), 23);
	TestTrue(TEXT("the light round it among them"), Asked.Contains(ACataclysmWraithCharacter::ReaperGlowPath));
	// NO TEST GAME DRAWS, and the engine makes no effect in one.
	if (FApp::CanEverRender())
	{
		TestNotNull(TEXT("the Reaper has"), Reaper->ReaperGlow.Get());
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("no effect component exists under -nullrhi (issue #559), so the light round the Reaper was not seen to be put on"));
	}
	if (!Reaper->GetMesh()->GetSkeletalMeshAsset())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Wraith pack is not here, so no skin is worn"));
		return true;
	}

	const auto Wears = [](const ACataclysmWraithCharacter& Who, const FString& Path)
	{
		const TArray<const UMeshComponent*> Parts = {Who.GetMesh(), Who.Helm, Who.Scythe};
		for (const UMeshComponent* Part : Parts)
		{
			for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
			{
				const UMaterialInterface* Worn = Part->GetMaterial(Slot);
				if (Worn && Worn->GetPathName() == Path)
				{
					return true;
				}
			}
		}
		return false;
	};
	TestEqual(TEXT("four materials: armour, body, helm and scythe"), ACataclysmWraithCharacter::ReaperSkinPaths().Num(), 4);
	for (const TCHAR* Path : ACataclysmWraithCharacter::ReaperSkinPaths())
	{
		TestTrue(*FString::Printf(TEXT("the Reaper wears %s"), Path), Wears(*Reaper, Path));
		TestFalse(*FString::Printf(TEXT("CONTROL: an ordinary Wraith does not wear %s"), Path), Wears(*Ordinary, Path));
	}
	const TArray<const UMeshComponent*> Parts = {Reaper->GetMesh(), Reaper->Helm, Reaper->Scythe};
	for (const UMeshComponent* Part : Parts)
	{
		TestTrue(*FString::Printf(TEXT("the light lies on its %s"), *Part->GetName()), Part->GetOverlayMaterial() == Outline);
	}
	TestNull(TEXT("CONTROL: and on no ordinary Wraith"), Ordinary->GetMesh()->GetOverlayMaterial());
	return true;
}

CATACLYSM_WRAITH_TEST(FCataclysmWraithDressedTest, "Cataclysm.Wraith.ItWearsItsBodyHelmAndScytheAndHidesThePlaceholder")
{
	using namespace CataclysmWraithTest;
	// THE OWNER'S WRAITH PACK, WHICH ONLY THE MAIN CHECKOUT HAS. With it: the body, Helm1 following its pose, the scythe
	// on the `scythe` bone, its clips, and the placeholder hidden. Without it: the placeholder kept, the half reported.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasNotBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmWraithCharacter* Wraith = SpawnWraith(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Wraith"), Wraith) || !TestNotNull(TEXT("a placeholder to hide"), Wraith->PlaceholderBody.Get()))
	{
		return false;
	}
	const bool bDressed = Wraith->ResolveBody(/*bIncludeAnimation=*/true);
	TestEqual(TEXT("the placeholder is hidden exactly when the body resolved"), Wraith->PlaceholderBody->IsVisible(),
			  !bDressed);
	if (!bDressed)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the owner's Wraith pack is not present (only the main checkout has it), so what was checked is that the "
				 "placeholder is KEPT; the body, helm, scythe and clips were not loaded."));
		return true;
	}
	TestNotNull(TEXT("it wears its body"), Wraith->GetMesh()->GetSkeletalMeshAsset());
	TestNotNull(TEXT("and its helm"), Wraith->Helm ? Wraith->Helm->GetSkeletalMeshAsset() : nullptr);
	TestNotNull(TEXT("and its scythe"), Wraith->Scythe ? Wraith->Scythe->GetStaticMesh().Get() : nullptr);
	TestEqual(TEXT("on the scythe bone"), Wraith->Scythe ? Wraith->Scythe->GetAttachSocketName() : NAME_None,
			  FName(Wraith_t::ScytheBoneName));
	TestEqual(TEXT("two swings to alternate"), Wraith->ReapAnimations.Num(), 2);
	TestNotNull(TEXT("its standing clip"), Wraith->IdleAnimation.Get());
	TestNotNull(TEXT("its flying clip"), Wraith->FlyAnimation.Get());
	TestNotNull(TEXT("its dash clip"), Wraith->PhaseDashAnimation.Get());
	TestNotNull(TEXT("its grab clip"), Wraith->SoulGrabAnimation.Get());
	TestEqual(TEXT("two death clips"), Wraith->DeathAnimations.Num(), 2);
	if (Wraith->ReapAnimations.Num() == 2 && Wraith->ReapAnimations[0])
	{
		TestEqual(TEXT("a swing is the 1.6667 seconds the header records"), Wraith->ReapAnimations[0]->GetPlayLength(),
				  Wraith_t::ReapAnimationSeconds, 0.01f);
	}
	return true;
}

CATACLYSM_WRAITH_TEST(FCataclysmWraithAppearsTest, "Cataclysm.Wraith.ARaisedWraithAppearsBeforeItActs")
{
	using namespace CataclysmWraithTest;
	// A WRAITH A RULE RAISED (`bRisenFromTheDead`, set after its spawn as every rule sets it) appears on its next tick
	// and does not swing until the appearance's 1.96 seconds have passed; then its swing lands. THE CONTROL: an ordinary
	// Wraith does not appear and its first swing lands at once.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmWraithCharacter* Risen = SpawnWraith(World, FVector::ZeroVector);
	ACataclysmWraithCharacter* Ordinary = SpawnWraith(World, FVector(0.0f, 3000.0f, 0.0f));
	ACataclysmEnemyCharacter* RisensTarget = WraithTestTarget(World, FVector(120.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* OrdinarysTarget = WraithTestTarget(World, FVector(120.0f, 3000.0f, 0.0f));
	if (!TestNotNull(TEXT("a raised Wraith"), Risen) || !TestNotNull(TEXT("an ordinary one"), Ordinary)
		|| !TestNotNull(TEXT("a target for each"), RisensTarget) || !TestNotNull(TEXT("and the other"), OrdinarysTarget))
	{
		return false;
	}
	Risen->SetAttackDamage(50.0f);
	Ordinary->SetAttackDamage(50.0f);

	Risen->bRisenFromTheDead = true;
	Risen->AppearIfRisen();
	Ordinary->AppearIfRisen();
	TestTrue(TEXT("the raised Wraith appears"), Risen->bAppeared && Risen->IsAppearing());
	TestFalse(TEXT("CONTROL: the ordinary one does not"), Ordinary->bAppeared || Ordinary->IsAppearing());
	if (Risen->AppearAnimation)
	{
		TestTrue(TEXT("playing Ghost_Appear"), Risen->LastPlayedAnimation == Risen->AppearAnimation);
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the owner's Wraith pack is not present, so the appearance's clip was not loaded; its window, which "
				 "does not depend on the clip, was checked."));
	}

	const float RisensBefore = WraithTestHealthOf(RisensTarget);
	const float OrdinarysBefore = WraithTestHealthOf(OrdinarysTarget);
	Risen->AttackTarget(RisensTarget);
	Ordinary->AttackTarget(OrdinarysTarget);
	TestEqual(TEXT("while it appears, its swing does not land"), WraithTestHealthOf(RisensTarget), RisensBefore, 0.01f);
	TestTrue(TEXT("CONTROL: the ordinary Wraith's lands at once"), WraithTestHealthOf(OrdinarysTarget) < OrdinarysBefore);

	World->TimeSeconds += Wraith_t::AppearSeconds + 0.1f;
	TestFalse(TEXT("its appearance is over"), Risen->IsAppearing());
	Risen->AppearIfRisen();
	TestFalse(TEXT("and it appears once, not again"), Risen->IsAppearing());
	Risen->AttackTarget(RisensTarget);
	TestTrue(TEXT("then its swing lands"), WraithTestHealthOf(RisensTarget) < RisensBefore);
	return true;
}

#undef CATACLYSM_WRAITH_TEST

#endif // WITH_AUTOMATION_TESTS
