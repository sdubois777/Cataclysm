// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/CataclysmArcherCharacter.h"
#include "Character/CataclysmCenturionCharacter.h"
#include "Character/CataclysmDiverCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGunnerCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmLegionaryCharacter.h"
#include "Character/CataclysmShieldbearerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * War's creatures, slices 1a and 1b of the War creatures plan (2026-12-10): the Shieldbearer, the Archer, the
 * Legionary, the Gunner, the Diver and the Centurion. Their numbers are held to the model by `tools/tests/test_war_creatures_match_the_model.py`; these hold what
 * the numbers do in a world.
 *
 * Helpers are named after the subject, so no unity build meets two of one name.
 */
namespace CataclysmWarCreatureTest
{
	/** One frame at sixty frames a second, the slice the lunge test advances by. */
	constexpr float WarCreatureTestFrameSeconds = 1.0f / 60.0f;

	template <typename T>
	T* SpawnWarCreature(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<T>(T::StaticClass(), Where, FRotator::ZeroRotator, Params);
	}

	/** A plain creature on the players' side, which the War creatures' searches find, put exactly where it is wanted:
	 *  spawned far away and then moved, so two capsules at contact do not shove each other first. */
	ACataclysmEnemyCharacter* WarCreatureTestTarget(UWorld* World, const FVector& Where)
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

	float WarCreatureTestHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Actor);
		return AbilitySystem ? AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
							 : -1.0f;
	}

	/** Everything the body test asks of any War creature once it has resolved: the body, its loops, its clips. */
	void CheckWarCreatureIsDressed(FAutomationTestBase& Test, const ACataclysmWarCreatureCharacter& Creature,
								   int32 Swings, int32 AbilityClips, int32 Deaths)
	{
		Test.TestNotNull(TEXT("it wears its skin"), Creature.GetMesh()->GetSkeletalMeshAsset());
		Test.TestEqual(TEXT("the skin it was told to wear"),
					   Creature.GetMesh()->GetSkeletalMeshAsset()
						   ? Creature.GetMesh()->GetSkeletalMeshAsset()->GetPathName()
						   : FString(),
					   FString(Creature.GetBodyMeshPath()));
		Test.TestNotNull(TEXT("its idle"), Creature.IdleAnimation.Get());
		Test.TestNotNull(TEXT("its jog"), Creature.JogAnimation.Get());
		Test.TestEqual(TEXT("its swings"), Creature.SwingAnimations.Num(), Swings);
		for (const TObjectPtr<UAnimSequence>& Swing : Creature.SwingAnimations)
		{
			Test.TestNotNull(TEXT("each swing loaded"), Swing.Get());
		}
		Test.TestEqual(TEXT("one clip per ability"), Creature.AbilityAnimations.Num(), AbilityClips);
		for (const TObjectPtr<UAnimSequence>& Clip : Creature.AbilityAnimations)
		{
			Test.TestNotNull(TEXT("each ability clip loaded"), Clip.Get());
		}
		Test.TestEqual(TEXT("its deaths"), Creature.DeathAnimations.Num(), Deaths);
		Test.TestEqual(TEXT("four hit reactions"), Creature.HitReactionAnimations.Num(), 4);
		for (const TObjectPtr<UAnimSequence>& Clip : Creature.HitReactionAnimations)
		{
			Test.TestNotNull(TEXT("each hit reaction loaded"), Clip.Get());
		}
	}
}

#define CATACLYSM_WAR_CREATURE_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ===================================================================================================================
// The Shieldbearer
// ===================================================================================================================

CATACLYSM_WAR_CREATURE_TEST(FCataclysmShieldbearerProfileTest, "Cataclysm.Shieldbearer.ItCarriesItsDesignedProfile")
{
	using namespace CataclysmWarCreatureTest;
	using Shieldbearer_t = ACataclysmShieldbearerCharacter;
	// WHAT THE CONSTRUCTOR SETS, read off a spawned one. THE CONTROL: the walk is not Unreal's default 600.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Shieldbearer_t* Shieldbearer = SpawnWarCreature<Shieldbearer_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Shieldbearer"), Shieldbearer))
	{
		return false;
	}
	TestEqual(TEXT("it is the Shieldbearer row of EnemyArchetypes"), Shieldbearer->ArchetypeRow,
			  FName(TEXT("Shieldbearer")));
	TestEqual(TEXT("it swings at contact"), Shieldbearer->AttackReachCm(), Shieldbearer_t::DesignedMeleeReachCm, 0.01f);
	TestEqual(TEXT("every 1.4 seconds"), Shieldbearer->DesignedSecondsBetweenAttacks(),
			  Shieldbearer_t::DesignedAttackIntervalSeconds, 0.001f);
	TestEqual(TEXT("with 20% resistance"), Shieldbearer->ResistancePercent, Shieldbearer_t::DesignedResistancePercent,
			  0.001f);
	TestEqual(TEXT("and walks at the fastest class's 4.6 metres a second"),
			  Shieldbearer->GetCharacterMovement()->MaxWalkSpeed, Shieldbearer_t::DesignedWalkSpeedCmPerSecond, 0.01f);
	TestNotEqual(TEXT("CONTROL: not Unreal's default walk"), Shieldbearer->GetCharacterMovement()->MaxWalkSpeed, 600.0f);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmShieldbearerAbilitiesTest,
	"Cataclysm.Shieldbearer.ItsWideSwingIsAMarkedHalfCircle")
{
	using namespace CataclysmWarCreatureTest;
	using Shieldbearer_t = ACataclysmShieldbearerCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Shieldbearer_t* Shieldbearer = SpawnWarCreature<Shieldbearer_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Shieldbearer"), Shieldbearer))
	{
		return false;
	}
	const TArray<FCataclysmEnemyAbility> Abilities = Shieldbearer->EnemyAbilities();
	if (!TestEqual(TEXT("one ability beside its axe swing"), Abilities.Num(), 1))
	{
		return false;
	}
	const FCataclysmEnemyAbility& Wide = Abilities[Shieldbearer_t::WideSwingAbility];
	TestEqual(TEXT("the Wide Swing"), Wide.Name, FName(TEXT("Wide Swing")));
	TestTrue(TEXT("a Strike"), Wide.Shape == ECataclysmSkillShape::Strike);
	TestEqual(TEXT("marked 2.5 metres deep"), Wide.MarkerRadiusCm, Shieldbearer_t::WideSwingRadiusCm, 0.01f);
	TestEqual(TEXT("as a half circle"), Wide.ConeAngleDegrees, 180.0f, 0.01f);
	TestFalse(TEXT("which is drawn"), Wide.bDrawsNoMarker);
	TestTrue(TEXT("with a wind-up"), Wide.WindUpSeconds > 0.0f);
	TestEqual(TEXT("every 8 seconds"), Wide.CooldownSeconds, Shieldbearer_t::WideSwingCooldownSeconds, 0.001f);
	TestFalse(TEXT("and not its basic attack"), Wide.bIsBasicAttack);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmShieldbearerWideSwingTest,
	"Cataclysm.Shieldbearer.TheWideSwingCatchesWhatIsInFrontAndNothingBehindOrBeyond")
{
	using namespace CataclysmWarCreatureTest;
	using Shieldbearer_t = ACataclysmShieldbearerCharacter;
	// AIMED ALONG +X: one target dead ahead and one 56 degrees off it, both inside the half circle and both hit.
	// THE CONTROLS: one within reach BEHIND it, and one ahead but BEYOND 2.5 metres, neither hit.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Shieldbearer_t* Shieldbearer = SpawnWarCreature<Shieldbearer_t>(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Ahead = WarCreatureTestTarget(World, FVector(200.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Aside = WarCreatureTestTarget(World, FVector(100.0f, 150.0f, 0.0f));
	ACataclysmEnemyCharacter* Behind = WarCreatureTestTarget(World, FVector(-150.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Beyond = WarCreatureTestTarget(World, FVector(320.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("a Shieldbearer"), Shieldbearer) || !TestNotNull(TEXT("a target ahead"), Ahead)
		|| !TestNotNull(TEXT("one aside"), Aside) || !TestNotNull(TEXT("one behind"), Behind)
		|| !TestNotNull(TEXT("one beyond"), Beyond))
	{
		return false;
	}
	// A BLOW WORTH SOMETHING, set as the Hellhound's tests set theirs: a fresh creature's attack is not a design.
	Shieldbearer->SetAttackDamage(50.0f);
	const float AheadBefore = WarCreatureTestHealthOf(Ahead);
	const float AsideBefore = WarCreatureTestHealthOf(Aside);
	const float BehindBefore = WarCreatureTestHealthOf(Behind);
	const float BeyondBefore = WarCreatureTestHealthOf(Beyond);

	Shieldbearer->UseEnemyAbility(Shieldbearer_t::WideSwingAbility, Ahead, FVector(500.0f, 0.0f, 0.0f));
	TestEqual(TEXT("it caught two"), Shieldbearer->LastWideSwingCaught, 2);
	TestTrue(TEXT("the one ahead was struck"), WarCreatureTestHealthOf(Ahead) < AheadBefore);
	TestTrue(TEXT("and the one aside, inside the half circle"), WarCreatureTestHealthOf(Aside) < AsideBefore);
	TestEqual(TEXT("CONTROL: the one behind was not"), WarCreatureTestHealthOf(Behind), BehindBefore, 0.01f);
	TestEqual(TEXT("CONTROL: nor the one beyond its reach"), WarCreatureTestHealthOf(Beyond), BeyondBefore, 0.01f);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmShieldbearerAxeSwingTest,
	"Cataclysm.Shieldbearer.ItsAxeSwingStrikesItsTargetAndOnlyItsTarget")
{
	using namespace CataclysmWarCreatureTest;
	using Shieldbearer_t = ACataclysmShieldbearerCharacter;
	// ITS ORDINARY ATTACK, WHOSE BLOW WAITS FOR THE SWING TO CONNECT: its first swing, `Primary_Melee_A_slow`, strikes
	// 0.509 s in, measured 2026-12-10, and plays at its authored speed inside the 1.4 s interval (and is read as that
	// speed without the art). THE CONTROLS: nothing lands a hundredth of a second early, and a second target beside the
	// first, which a swing at one target leaves alone.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Shieldbearer_t* Shieldbearer = SpawnWarCreature<Shieldbearer_t>(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Target = WarCreatureTestTarget(World, FVector(90.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Beside = WarCreatureTestTarget(World, FVector(80.0f, 60.0f, 0.0f));
	if (!TestNotNull(TEXT("a Shieldbearer"), Shieldbearer) || !TestNotNull(TEXT("a target"), Target)
		|| !TestNotNull(TEXT("one beside it"), Beside))
	{
		return false;
	}
	Shieldbearer->SetAttackDamage(50.0f);
	const float TargetBefore = WarCreatureTestHealthOf(Target);
	const float BesideBefore = WarCreatureTestHealthOf(Beside);
	const int32 SwingBefore = Shieldbearer->NextSwing;

	Shieldbearer->AttackTarget(Target);
	TestEqual(TEXT("CONTROL: the swing deals nothing when it starts"), WarCreatureTestHealthOf(Target), TargetBefore,
			  0.01f);
	TestTrue(TEXT("and leaves its blow waiting"), Shieldbearer->HasPendingBasicAttack());
	TestEqual(TEXT("due when the first swing strikes, 0.509 s in"),
			  Shieldbearer->PendingBasicAttackLandsAtSeconds - static_cast<float>(World->GetTimeSeconds()),
			  Shieldbearer_t::AxeSwingAStrikeSeconds, 0.001f);
	World->TimeSeconds += Shieldbearer_t::AxeSwingAStrikeSeconds - 0.01;
	TestFalse(TEXT("CONTROL: a hundredth of a second before, nothing lands"), Shieldbearer->LandPendingBasicAttack());
	World->TimeSeconds += 0.02;
	TestTrue(TEXT("a hundredth after, it lands"), Shieldbearer->LandPendingBasicAttack());
	TestTrue(TEXT("its target was struck"), WarCreatureTestHealthOf(Target) < TargetBefore);
	TestEqual(TEXT("CONTROL: the one beside it was not"), WarCreatureTestHealthOf(Beside), BesideBefore, 0.01f);
	TestNotEqual(TEXT("and the next swing is another"), Shieldbearer->NextSwing, SwingBefore);

	// THE SECOND SWING WAITS FOR ITS OWN STRIKE, `Primary_Melee_B_slow`'s 0.381 s, and not the first one's.
	Shieldbearer->AttackTarget(Target);
	TestEqual(TEXT("the second swing is due at its own strike, 0.381 s in"),
			  Shieldbearer->PendingBasicAttackLandsAtSeconds - static_cast<float>(World->GetTimeSeconds()),
			  Shieldbearer_t::AxeSwingBStrikeSeconds, 0.001f);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmShieldbearerDressedTest,
	"Cataclysm.Shieldbearer.ItWearsTerraAndHidesThePlaceholder")
{
	using namespace CataclysmWarCreatureTest;
	using Shieldbearer_t = ACataclysmShieldbearerCharacter;
	// THE PARAGON TERRA PACK, WHICH ONLY THE MAIN CHECKOUT HAS. With it: the skin, three swings (`_D_slow` dropped
	// 2026-12-10, its strike unmeasurable), the wide swing's clip,
	// one death, four hit reactions, and the placeholder hidden. Without it: the placeholder kept, the half reported.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasNotBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Shieldbearer_t* Shieldbearer = SpawnWarCreature<Shieldbearer_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Shieldbearer"), Shieldbearer)
		|| !TestNotNull(TEXT("a placeholder to hide"), Shieldbearer->PlaceholderBody.Get()))
	{
		return false;
	}
	const bool bDressed = Shieldbearer->ResolveBody(/*bIncludeAnimation=*/true);
	TestEqual(TEXT("the placeholder is hidden exactly when the body resolved"),
			  Shieldbearer->PlaceholderBody->IsVisible(), !bDressed);
	if (!bDressed)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Paragon Terra pack is not present, so what was checked is that the placeholder is KEPT; the skin "
				 "and clips were not loaded."));
		return true;
	}
	CheckWarCreatureIsDressed(*this, *Shieldbearer, /*Swings=*/3, /*AbilityClips=*/1, /*Deaths=*/1);
	if (Shieldbearer->SwingAnimations.Num() == 3)
	{
		float Longest = 0.0f;
		for (const TObjectPtr<UAnimSequence>& Swing : Shieldbearer->SwingAnimations)
		{
			Longest = FMath::Max(Longest, Swing ? Swing->GetPlayLength() : 0.0f);
		}
		TestEqual(TEXT("its longest swing is the 1.333 seconds the header records"), Longest,
				  Shieldbearer_t::LongestAxeSwingSeconds, 0.01f);
	}
	return true;
}

// ===================================================================================================================
// The Archer
// ===================================================================================================================

CATACLYSM_WAR_CREATURE_TEST(FCataclysmArcherProfileTest, "Cataclysm.Archer.ItCarriesItsDesignedProfile")
{
	using namespace CataclysmWarCreatureTest;
	using Archer_t = ACataclysmArcherCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Archer_t* Archer = SpawnWarCreature<Archer_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("an Archer"), Archer))
	{
		return false;
	}
	TestEqual(TEXT("it is the Archer row of EnemyArchetypes"), Archer->ArchetypeRow, FName(TEXT("Archer")));
	TestEqual(TEXT("it holds at its arrow's 10 metres"), Archer->AttackReachCm(), Archer_t::ArrowRangeCm, 0.01f);
	TestFalse(TEXT("which is not a contact reach"), Archer->AttackReachIsAContactReach());
	TestTrue(TEXT("and it notices the player from at least that far"), Archer->SightRadiusCm() >= Archer->AttackReachCm());
	TestEqual(TEXT("an arrow every second"), Archer->DesignedSecondsBetweenAttacks(),
			  Archer_t::DesignedAttackIntervalSeconds, 0.001f);
	TestEqual(TEXT("with 15% evasion"), Archer->EvasionPercent, Archer_t::DesignedEvasionPercent, 0.001f);
	TestEqual(TEXT("and walks at 4 metres a second"), Archer->GetCharacterMovement()->MaxWalkSpeed,
			  Archer_t::DesignedWalkSpeedCmPerSecond, 0.01f);
	TestNotEqual(TEXT("CONTROL: not Unreal's default walk"), Archer->GetCharacterMovement()->MaxWalkSpeed, 600.0f);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmArcherAbilitiesTest, "Cataclysm.Archer.ItsArrowIsAnUnmarkedQuickCastBasicAttack")
{
	using namespace CataclysmWarCreatureTest;
	using Archer_t = ACataclysmArcherCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Archer_t* Archer = SpawnWarCreature<Archer_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("an Archer"), Archer))
	{
		return false;
	}
	const TArray<FCataclysmEnemyAbility> Abilities = Archer->EnemyAbilities();
	if (!TestEqual(TEXT("one ability, its arrow"), Abilities.Num(), 1))
	{
		return false;
	}
	const FCataclysmEnemyAbility& Arrow = Abilities[Archer_t::ArrowAbility];
	TestEqual(TEXT("the Arrow"), Arrow.Name, FName(TEXT("Arrow")));
	TestTrue(TEXT("a Projectile"), Arrow.Shape == ECataclysmSkillShape::Projectile);
	TestTrue(TEXT("its basic attack"), Arrow.bIsBasicAttack);
	TestTrue(TEXT("drawing no marker"), Arrow.bDrawsNoMarker);
	TestEqual(TEXT("loosed half a second after it decides to"), Arrow.WindUpSeconds,
			  FCataclysmEnemyAbility::QuickCastSeconds, 0.001f);
	TestEqual(TEXT("out to 10 metres"), Arrow.MaxRangeCm, Archer_t::ArrowRangeCm, 0.01f);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmArcherArrowTest, "Cataclysm.Archer.TheArrowLeavesAsAQuickCastProjectile")
{
	using namespace CataclysmWarCreatureTest;
	using Archer_t = ACataclysmArcherCharacter;
	// THE ARROW IS A PROJECTILE IN FLIGHT, NOT A BLOW: it leaves the Archer at its designed size and speed, drawn as a
	// quick cast. THE CONTROLS: nothing was fired before, and `AttackTarget`, which a melee creature hits with, deals
	// nothing at 10 metres.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Archer_t* Archer = SpawnWarCreature<Archer_t>(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Target = WarCreatureTestTarget(World, FVector(800.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("an Archer"), Archer) || !TestNotNull(TEXT("a target"), Target))
	{
		return false;
	}
	Archer->SetAttackDamage(50.0f);
	const float TargetBefore = WarCreatureTestHealthOf(Target);
	Archer->AttackTarget(Target);
	TestEqual(TEXT("CONTROL: its AttackTarget deals nothing"), WarCreatureTestHealthOf(Target), TargetBefore, 0.01f);
	TestNull(TEXT("CONTROL: nothing fired yet"), Archer->LastShotFired.Get());

	Archer->UseEnemyAbility(Archer_t::ArrowAbility, Target, Target->GetActorLocation());
	const ACataclysmProjectile* Shot = Archer->LastShotFired.Get();
	if (!TestNotNull(TEXT("the Arrow fired a projectile"), Shot))
	{
		return false;
	}
	TestEqual(TEXT("40 cm in radius"), Shot->RadiusCm, Archer_t::ArrowRadiusCm, 0.01f);
	TestEqual(TEXT("at 15 metres a second"), Shot->SpeedCmPerSecond, Archer_t::ArrowSpeedCmPerSecond, 0.01f);
	TestTrue(TEXT("drawn as a quick cast"), Shot->bQuickCast);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmArcherDressedTest, "Cataclysm.Archer.ItWearsSparrowAndHidesThePlaceholder")
{
	using namespace CataclysmWarCreatureTest;
	using Archer_t = ACataclysmArcherCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasNotBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Archer_t* Archer = SpawnWarCreature<Archer_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("an Archer"), Archer)
		|| !TestNotNull(TEXT("a placeholder to hide"), Archer->PlaceholderBody.Get()))
	{
		return false;
	}
	const bool bDressed = Archer->ResolveBody(/*bIncludeAnimation=*/true);
	TestEqual(TEXT("the placeholder is hidden exactly when the body resolved"), Archer->PlaceholderBody->IsVisible(),
			  !bDressed);
	if (!bDressed)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Paragon Sparrow pack is not present, so what was checked is that the placeholder is KEPT; the skin "
				 "and clips were not loaded."));
		return true;
	}
	CheckWarCreatureIsDressed(*this, *Archer, /*Swings=*/0, /*AbilityClips=*/1, /*Deaths=*/2);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmArcherDrawsBeforeSheLoosesTest, "Cataclysm.Archer.SheDrawsHerBowFirstAndLoosesAtTheEndOfTheDraw")
{
	using namespace CataclysmWarCreatureTest;
	using Archer_t = ACataclysmArcherCharacter;
	// THE CLIP BEGINS WITH THE STRING LET GO, so what is played before the arrow leaves is its second half.
	TestEqual(TEXT("the arrow leaves as the clip reaches its end"),
			  Archer_t::ArrowDrawBeginsSeconds + Archer_t::ArrowReleaseSeconds, Archer_t::ArrowClipSeconds, 0.001f);
	TestTrue(TEXT("and the draw is shorter than the wind-up, so it is played at its own speed"),
			 Archer_t::ArrowReleaseSeconds < Archer_t::ArrowWindUpSeconds);
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Archer_t* Archer = SpawnWarCreature<Archer_t>(World, FVector::ZeroVector);
	ACataclysmEnemyController* Brain = Archer ? Cast<ACataclysmEnemyController>(Archer->GetController()) : nullptr;
	if (!TestNotNull(TEXT("an Archer with her brain"), Brain))
	{
		return false;
	}
	if (!Archer->ResolveBody(/*bIncludeAnimation=*/true))
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Paragon Sparrow pack is not present, so what was checked is the two times; the clip was not played."));
		return true;
	}
	Archer->BeginEnemyAbilityWindUp(Archer_t::ArrowAbility, nullptr);
	Brain->WindingUpAbility = Archer_t::ArrowAbility;
	const float Waits = Archer_t::ArrowWindUpSeconds - Archer_t::ArrowReleaseSeconds;
	Brain->WindUpLandsAt = static_cast<float>(World->GetTimeSeconds()) + 10.0f;
	World->TimeSeconds += Waits - 0.02f;
	Archer->Tick(0.0f);
	TestEqual(TEXT("CONTROL: just before the draw must begin, no clip has been begun"), Archer->LastPlayedRate, 0.0f);
	World->TimeSeconds += 0.03f;
	Archer->Tick(0.0f);
	const UAnimInstance* Playing = Archer->GetMesh()->GetAnimInstance();
	const UAnimMontage* Shot = Playing ? Playing->GetCurrentActiveMontage() : nullptr;
	if (!TestNotNull(TEXT("her shot is playing"), Shot))
	{
		return false;
	}
	TestEqual(TEXT("at its own speed"), Archer->LastPlayedRate, 1.0f, 0.001f);
	TestEqual(TEXT("the clip is as long as the header says, twice in a row"), Shot->GetPlayLength(),
			  2.0f * Archer_t::ArrowClipSeconds, 0.002f);
	TestEqual(TEXT("BEGUN WHERE SHE STARTS TO DRAW"), Playing->Montage_GetPosition(Shot), Archer_t::ArrowDrawBeginsSeconds, 0.001f);
	TestEqual(TEXT("AND IT BLENDS OUT BEFORE SHE DRAWS A SECOND TIME"), Shot->BlendOutTriggerTime,
			  Archer_t::ArrowClipSeconds - Archer_t::ArrowDrawBeginsSeconds, 0.002f);
	return true;
}

// ===================================================================================================================
// The Legionary
// ===================================================================================================================

CATACLYSM_WAR_CREATURE_TEST(FCataclysmLegionaryProfileTest, "Cataclysm.Legionary.ItCarriesItsDesignedProfile")
{
	using namespace CataclysmWarCreatureTest;
	using Legionary_t = ACataclysmLegionaryCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Legionary_t* Legionary = SpawnWarCreature<Legionary_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Legionary"), Legionary))
	{
		return false;
	}
	TestEqual(TEXT("it is the Legionary row of EnemyArchetypes"), Legionary->ArchetypeRow, FName(TEXT("Legionary")));
	TestEqual(TEXT("its sword reaches 1.2 metres"), Legionary->AttackReachCm(), Legionary_t::DesignedMeleeReachCm,
			  0.01f);
	TestEqual(TEXT("it cuts every second"), Legionary->DesignedSecondsBetweenAttacks(),
			  Legionary_t::DesignedAttackIntervalSeconds, 0.001f);
	TestEqual(TEXT("with 15% evasion"), Legionary->EvasionPercent, Legionary_t::DesignedEvasionPercent, 0.001f);
	TestEqual(TEXT("and walks at 5 metres a second"), Legionary->GetCharacterMovement()->MaxWalkSpeed,
			  Legionary_t::DesignedWalkSpeedCmPerSecond, 0.01f);
	TestNotEqual(TEXT("CONTROL: not Unreal's default walk"), Legionary->GetCharacterMovement()->MaxWalkSpeed, 600.0f);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmLegionaryAbilitiesTest,
	"Cataclysm.Legionary.ItLungesOnlyFromFurtherThanItCouldWalkInTheWindUp")
{
	using namespace CataclysmWarCreatureTest;
	using Legionary_t = ACataclysmLegionaryCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Legionary_t* Legionary = SpawnWarCreature<Legionary_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Legionary"), Legionary))
	{
		return false;
	}
	const TArray<FCataclysmEnemyAbility> Abilities = Legionary->EnemyAbilities();
	if (!TestEqual(TEXT("one ability beside its sword cut"), Abilities.Num(), 1))
	{
		return false;
	}
	const FCataclysmEnemyAbility& Lunge = Abilities[Legionary_t::LungeAbility];
	TestEqual(TEXT("the Lunge"), Lunge.Name, FName(TEXT("Lunge")));
	TestTrue(TEXT("a marked lane"), Lunge.Shape == ECataclysmSkillShape::Movement && Lunge.MarkerRadiusCm >= 100.0f
										 && !Lunge.bDrawsNoMarker && Lunge.WindUpSeconds > 0.0f);
	const float WalkedInTheWindUp = Legionary->GetCharacterMovement()->MaxWalkSpeed * Lunge.WindUpSeconds;
	TestEqual(*FString::Printf(TEXT("it begins where walking the wind-up would cover: %.1f cm"), WalkedInTheWindUp),
			  Lunge.MinRangeCm, WalkedInTheWindUp, 0.5f);
	TestTrue(TEXT("which is beyond its sword"), Lunge.MinRangeCm > Legionary->AttackReachCm());
	TestEqual(TEXT("and ends at 6 metres"), Lunge.MaxRangeCm, Legionary_t::LungeRangeCm, 0.01f);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmLegionaryLungeTest,
	"Cataclysm.Legionary.TheLungeRunsItsLaneAndHitsWhatItCrosses")
{
	using namespace CataclysmWarCreatureTest;
	using Legionary_t = ACataclysmLegionaryCharacter;
	// A TARGET 4 METRES AHEAD, IN THE LANE. The lunge aimed at the lane's far end runs its whole 6 metres through the
	// target, which is hit once and NOT SHOVED. THE CONTROL: a target 3 metres off the lane's side is neither hit nor
	// moved.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Legionary_t* Legionary = SpawnWarCreature<Legionary_t>(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* InTheLane = WarCreatureTestTarget(World, FVector(400.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* OffTheLane = WarCreatureTestTarget(World, FVector(200.0f, 300.0f, 0.0f));
	if (!TestNotNull(TEXT("a Legionary"), Legionary) || !TestNotNull(TEXT("a target in the lane"), InTheLane)
		|| !TestNotNull(TEXT("a target off it"), OffTheLane))
	{
		return false;
	}
	Legionary->SetAttackDamage(50.0f);
	const FVector InLaneStood = InTheLane->GetActorLocation();
	const FVector OffLaneStood = OffTheLane->GetActorLocation();
	const float InLaneBefore = WarCreatureTestHealthOf(InTheLane);
	const float OffLaneBefore = WarCreatureTestHealthOf(OffTheLane);

	Legionary->UseEnemyAbility(Legionary_t::LungeAbility, InTheLane, FVector(Legionary_t::LungeRangeCm, 0.0f, 0.0f));
	if (!TestTrue(TEXT("the lunge started"), Legionary->IsCharging()))
	{
		return false;
	}
	int32 Frames = 0;
	while (Legionary->IsCharging() && Frames < 400)
	{
		Legionary->AdvanceCharge(WarCreatureTestFrameSeconds);
		++Frames;
	}
	const float PerFrame = Legionary_t::LungeSpeedCmPerSecond * WarCreatureTestFrameSeconds;
	TestTrue(*FString::Printf(TEXT("it ran its 6 metres: %.1f cm"), Legionary->ChargeTravelledCm),
			 FMath::Abs(Legionary->ChargeTravelledCm - Legionary_t::LungeRangeCm) <= PerFrame);
	TestTrue(*FString::Printf(TEXT("the target in the lane was hit: %.1f to %.1f"), InLaneBefore,
							  WarCreatureTestHealthOf(InTheLane)),
			 WarCreatureTestHealthOf(InTheLane) < InLaneBefore);
	TestTrue(TEXT("and not shoved"), FVector::Dist2D(InTheLane->GetActorLocation(), InLaneStood) < 1.0);
	TestEqual(TEXT("CONTROL: the target off the lane took nothing"), WarCreatureTestHealthOf(OffTheLane), OffLaneBefore,
			  0.01f);
	TestTrue(TEXT("CONTROL: and did not move"), FVector::Dist2D(OffTheLane->GetActorLocation(), OffLaneStood) < 1.0);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmLegionaryDressedTest, "Cataclysm.Legionary.ItWearsFengMaoAndHidesThePlaceholder")
{
	using namespace CataclysmWarCreatureTest;
	using Legionary_t = ACataclysmLegionaryCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasNotBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Legionary_t* Legionary = SpawnWarCreature<Legionary_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Legionary"), Legionary)
		|| !TestNotNull(TEXT("a placeholder to hide"), Legionary->PlaceholderBody.Get()))
	{
		return false;
	}
	const bool bDressed = Legionary->ResolveBody(/*bIncludeAnimation=*/true);
	TestEqual(TEXT("the placeholder is hidden exactly when the body resolved"), Legionary->PlaceholderBody->IsVisible(),
			  !bDressed);
	if (!bDressed)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Paragon Feng Mao pack is not present, so what was checked is that the placeholder is KEPT; the "
				 "skin and clips were not loaded."));
		return true;
	}
	CheckWarCreatureIsDressed(*this, *Legionary, /*Swings=*/3, /*AbilityClips=*/1, /*Deaths=*/2);
	return true;
}

// ===================================================================================================================
// The Gunner
// ===================================================================================================================

CATACLYSM_WAR_CREATURE_TEST(FCataclysmGunnerProfileTest, "Cataclysm.Gunner.ItCarriesItsDesignedProfile")
{
	using namespace CataclysmWarCreatureTest;
	using Gunner_t = ACataclysmGunnerCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Gunner_t* Gunner = SpawnWarCreature<Gunner_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Gunner"), Gunner))
	{
		return false;
	}
	TestEqual(TEXT("it is the Gunner row of EnemyArchetypes"), Gunner->ArchetypeRow, FName(TEXT("Gunner")));
	TestEqual(TEXT("it holds at its spread shot's 6 metres"), Gunner->AttackReachCm(), Gunner_t::SpreadShotRangeCm, 0.01f);
	TestFalse(TEXT("which is not a contact reach"), Gunner->AttackReachIsAContactReach());
	TestTrue(TEXT("and it notices the player from at least its long shot's 14 metres"),
			 Gunner->SightRadiusCm() >= Gunner_t::TheElevenRangeCm);
	TestEqual(TEXT("a shot every 1.5 seconds"), Gunner->DesignedSecondsBetweenAttacks(),
			  Gunner_t::DesignedAttackIntervalSeconds, 0.001f);
	TestEqual(TEXT("with 15% resistance"), Gunner->ResistancePercent, Gunner_t::DesignedResistancePercent, 0.001f);
	TestEqual(TEXT("and walks at 3 metres a second"), Gunner->GetCharacterMovement()->MaxWalkSpeed,
			  Gunner_t::DesignedWalkSpeedCmPerSecond, 0.01f);
	TestNotEqual(TEXT("CONTROL: not Unreal's default walk"), Gunner->GetCharacterMovement()->MaxWalkSpeed, 600.0f);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmGunnerAbilitiesTest,
	"Cataclysm.Gunner.ItsLongShotIsAMarkedLaneAndItsSpreadShotAQuickCast")
{
	using namespace CataclysmWarCreatureTest;
	using Gunner_t = ACataclysmGunnerCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Gunner_t* Gunner = SpawnWarCreature<Gunner_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Gunner"), Gunner))
	{
		return false;
	}
	const TArray<FCataclysmEnemyAbility> Abilities = Gunner->EnemyAbilities();
	if (!TestEqual(TEXT("two abilities: the long shot, then the spread shot"), Abilities.Num(), 2))
	{
		return false;
	}
	const FCataclysmEnemyAbility& Eleven = Abilities[Gunner_t::TheElevenAbility];
	TestEqual(TEXT("The Eleven first"), Eleven.Name, FName(TEXT("The Eleven")));
	TestTrue(TEXT("a flat Projectile"), Eleven.Shape == ECataclysmSkillShape::Projectile && !Eleven.bArcsOntoItsTarget);
	TestFalse(TEXT("whose lane its brain draws"), Eleven.bDrawsNoMarker);
	TestEqual(TEXT("1 metre either side"), Eleven.MarkerRadiusCm, Gunner_t::TheElevenRadiusCm, 0.01f);
	TestEqual(TEXT("for 0.80 seconds"), Eleven.WindUpSeconds, Gunner_t::TheElevenWindUpSeconds, 0.001f);
	TestEqual(TEXT("out to 14 metres"), Eleven.MaxRangeCm, Gunner_t::TheElevenRangeCm, 0.01f);
	TestEqual(TEXT("every 8 seconds"), Eleven.CooldownSeconds, Gunner_t::TheElevenCooldownSeconds, 0.001f);
	TestFalse(TEXT("and not its basic attack"), Eleven.bIsBasicAttack);

	const FCataclysmEnemyAbility& Spread = Abilities[Gunner_t::SpreadShotAbility];
	TestEqual(TEXT("Spread Shot second"), Spread.Name, FName(TEXT("Spread Shot")));
	TestTrue(TEXT("its basic attack"), Spread.bIsBasicAttack);
	TestTrue(TEXT("drawing no marker"), Spread.bDrawsNoMarker);
	TestEqual(TEXT("fired half a second after it decides to"), Spread.WindUpSeconds,
			  FCataclysmEnemyAbility::QuickCastSeconds, 0.001f);
	TestEqual(TEXT("out to 6 metres"), Spread.MaxRangeCm, Gunner_t::SpreadShotRangeCm, 0.01f);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmGunnerSpreadShotTest, "Cataclysm.Gunner.TheSpreadShotFansThreeQuickCastPellets")
{
	using namespace CataclysmWarCreatureTest;
	using Gunner_t = ACataclysmGunnerCharacter;
	// AIMED ALONG +X: three pellets, the middle one down the aim and one 15 degrees either side of it, each a quick
	// cast at its designed size and speed. THE CONTROLS: `AttackTarget` deals nothing, and before the shot nothing flew.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Gunner_t* Gunner = SpawnWarCreature<Gunner_t>(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Target = WarCreatureTestTarget(World, FVector(400.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("a Gunner"), Gunner) || !TestNotNull(TEXT("a target"), Target))
	{
		return false;
	}
	Gunner->SetAttackDamage(50.0f);
	const float TargetBefore = WarCreatureTestHealthOf(Target);
	Gunner->AttackTarget(Target);
	TestEqual(TEXT("CONTROL: its AttackTarget deals nothing"), WarCreatureTestHealthOf(Target), TargetBefore, 0.01f);
	TestEqual(TEXT("CONTROL: nothing fired yet"), Gunner->LastPelletsFired.Num(), 0);

	Gunner->UseEnemyAbility(Gunner_t::SpreadShotAbility, Target, FVector(Gunner_t::SpreadShotRangeCm, 0.0f, 0.0f));
	if (!TestEqual(TEXT("three pellets"), Gunner->LastPelletsFired.Num(), Gunner_t::SpreadShotPellets))
	{
		return false;
	}
	TArray<float> Headings;
	for (const TWeakObjectPtr<ACataclysmProjectile>& Pellet : Gunner->LastPelletsFired)
	{
		if (!TestTrue(TEXT("each pellet flies"), Pellet.IsValid()))
		{
			return false;
		}
		TestEqual(TEXT("40 cm"), Pellet->RadiusCm, Gunner_t::SpreadShotRadiusCm, 0.01f);
		TestEqual(TEXT("at 15 metres a second"), Pellet->SpeedCmPerSecond, Gunner_t::SpreadShotSpeedCmPerSecond, 0.01f);
		TestTrue(TEXT("drawn as a quick cast"), Pellet->bQuickCast);
		const FVector Heading = Pellet->TravelDirection();
		Headings.Add(FMath::RadiansToDegrees(FMath::Atan2(Heading.Y, Heading.X)));
	}
	Headings.Sort();
	TestEqual(TEXT("one 15 degrees to one side"), Headings[0], -Gunner_t::SpreadShotDegreesBetweenPellets, 0.1f);
	TestEqual(TEXT("one down the aim"), Headings[1], 0.0f, 0.1f);
	TestEqual(TEXT("and one 15 degrees to the other"), Headings[2], Gunner_t::SpreadShotDegreesBetweenPellets, 0.1f);
	TestNull(TEXT("CONTROL: and no long shot"), Gunner->LastLongShotFired.Get());
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmGunnerTheElevenTest, "Cataclysm.Gunner.TheElevenIsOnePiercingShotAsWideAsItsLane")
{
	using namespace CataclysmWarCreatureTest;
	using Gunner_t = ACataclysmGunnerCharacter;
	// ONE SHOT, A METRE IN RADIUS AND PIERCING, so it hits along the lane its brain marked, and as far as it aimed. Not
	// a quick cast: the lane was the warning. THE CONTROL: no pellet flies.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Gunner_t* Gunner = SpawnWarCreature<Gunner_t>(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Target = WarCreatureTestTarget(World, FVector(1200.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("a Gunner"), Gunner) || !TestNotNull(TEXT("a target"), Target))
	{
		return false;
	}
	Gunner->UseEnemyAbility(Gunner_t::TheElevenAbility, Target, FVector(1200.0f, 0.0f, 0.0f));
	const ACataclysmProjectile* Shot = Gunner->LastLongShotFired.Get();
	if (!TestNotNull(TEXT("The Eleven fired a projectile"), Shot))
	{
		return false;
	}
	TestEqual(TEXT("a metre in radius"), Shot->RadiusCm, Gunner_t::TheElevenRadiusCm, 0.01f);
	TestEqual(TEXT("and a metre wide in the air, because it pierces"), Shot->BodyRadiusCm, Gunner_t::TheElevenRadiusCm,
			  0.01f);
	TestTrue(TEXT("piercing"), Shot->bPierces);
	TestEqual(TEXT("at 30 metres a second"), Shot->SpeedCmPerSecond, Gunner_t::TheElevenSpeedCmPerSecond, 0.01f);
	TestEqual(TEXT("as far as it aimed"), Shot->RemainingRangeCm, 1200.0f, 0.5f);
	TestFalse(TEXT("not drawn as a quick cast"), Shot->bQuickCast);
	TestEqual(TEXT("CONTROL: no pellets"), Gunner->LastPelletsFired.Num(), 0);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmGunnerDressedTest, "Cataclysm.Gunner.ItWearsMurdockAndHidesThePlaceholder")
{
	using namespace CataclysmWarCreatureTest;
	using Gunner_t = ACataclysmGunnerCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasNotBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Gunner_t* Gunner = SpawnWarCreature<Gunner_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Gunner"), Gunner) || !TestNotNull(TEXT("a placeholder to hide"), Gunner->PlaceholderBody.Get()))
	{
		return false;
	}
	const bool bDressed = Gunner->ResolveBody(/*bIncludeAnimation=*/true);
	TestEqual(TEXT("the placeholder is hidden exactly when the body resolved"), Gunner->PlaceholderBody->IsVisible(),
			  !bDressed);
	if (!bDressed)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Paragon Murdock pack is not present, so what was checked is that the placeholder is KEPT; the skin "
				 "and clips were not loaded."));
		return true;
	}
	CheckWarCreatureIsDressed(*this, *Gunner, /*Swings=*/0, /*AbilityClips=*/2, /*Deaths=*/2);
	return true;
}

// ===================================================================================================================
// The Diver
// ===================================================================================================================

CATACLYSM_WAR_CREATURE_TEST(FCataclysmDiverProfileTest, "Cataclysm.Diver.ItCarriesItsDesignedProfile")
{
	using namespace CataclysmWarCreatureTest;
	using Diver_t = ACataclysmDiverCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Diver_t* Diver = SpawnWarCreature<Diver_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Diver"), Diver))
	{
		return false;
	}
	TestEqual(TEXT("it is the Diver row of EnemyArchetypes"), Diver->ArchetypeRow, FName(TEXT("Diver")));
	TestEqual(TEXT("its blades reach 1.2 metres"), Diver->AttackReachCm(), Diver_t::DesignedMeleeReachCm, 0.01f);
	TestEqual(TEXT("it cuts every 1.1 seconds"), Diver->DesignedSecondsBetweenAttacks(),
			  Diver_t::DesignedAttackIntervalSeconds, 0.001f);
	TestEqual(TEXT("with 20% evasion"), Diver->EvasionPercent, Diver_t::DesignedEvasionPercent, 0.001f);
	TestEqual(TEXT("and walks at 5 metres a second"), Diver->GetCharacterMovement()->MaxWalkSpeed,
			  Diver_t::DesignedWalkSpeedCmPerSecond, 0.01f);
	TestNotEqual(TEXT("CONTROL: not Unreal's default walk"), Diver->GetCharacterMovement()->MaxWalkSpeed, 600.0f);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmDiverAbilitiesTest,
	"Cataclysm.Diver.ItDivesOnlyFromFurtherThanItCouldWalkAndFlapsWhenReached")
{
	using namespace CataclysmWarCreatureTest;
	using Diver_t = ACataclysmDiverCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Diver_t* Diver = SpawnWarCreature<Diver_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Diver"), Diver))
	{
		return false;
	}
	const TArray<FCataclysmEnemyAbility> Abilities = Diver->EnemyAbilities();
	if (!TestEqual(TEXT("two abilities beside its blade cut"), Abilities.Num(), 2))
	{
		return false;
	}
	const FCataclysmEnemyAbility& Dive = Abilities[Diver_t::DiveAbility];
	TestEqual(TEXT("the Dive first"), Dive.Name, FName(TEXT("Dive")));
	TestTrue(TEXT("a Movement"), Dive.Shape == ECataclysmSkillShape::Movement);
	TestTrue(TEXT("whose circle it draws itself, not its brain's lane"), Dive.bDrawsNoMarker);
	TestEqual(TEXT("2.5 metres round where it lands"), Dive.MarkerRadiusCm, Diver_t::DiveRadiusCm, 0.01f);
	const float WalkedInTheWindUp = Diver->GetCharacterMovement()->MaxWalkSpeed * Dive.WindUpSeconds;
	TestEqual(*FString::Printf(TEXT("it begins where walking the wind-up would cover: %.1f cm"), WalkedInTheWindUp),
			  Dive.MinRangeCm, WalkedInTheWindUp, 0.5f);
	TestEqual(TEXT("and ends at 8 metres"), Dive.MaxRangeCm, Diver_t::DiveRangeCm, 0.01f);

	const FCataclysmEnemyAbility& Flap = Abilities[Diver_t::WingFlapAbility];
	TestEqual(TEXT("the Wing Flap second"), Flap.Name, FName(TEXT("Wing Flap")));
	TestTrue(TEXT("a Strike"), Flap.Shape == ECataclysmSkillShape::Strike);
	TestFalse(TEXT("whose circle its brain draws"), Flap.bDrawsNoMarker);
	TestEqual(TEXT("2 metres round it"), Flap.MarkerRadiusCm, Diver_t::WingFlapRadiusCm, 0.01f);
	TestEqual(TEXT("as a whole circle"), Flap.ConeAngleDegrees, 0.0f, 0.01f);
	TestEqual(TEXT("used when the player is inside it"), Flap.MaxRangeCm, Diver_t::WingFlapRadiusCm, 0.01f);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmDiverDiveTest,
	"Cataclysm.Diver.TheDiveMarksWhereItLandsCannotBeHitInTheAirAndStrikesTheCircle")
{
	using namespace CataclysmWarCreatureTest;
	using Diver_t = ACataclysmDiverCharacter;
	// A TARGET 7 METRES AHEAD, INSIDE THE DIVE'S RANGE. The wind-up draws a 2.5 metre circle at the target's feet and
	// makes the Diver untargetable; the landing puts it in that circle, strikes what is in it and takes the circle
	// away. THE CONTROLS: before the wind-up it can be hit, and a second target 4 metres to the circle's side is not.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Diver_t* Diver = SpawnWarCreature<Diver_t>(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Target = WarCreatureTestTarget(World, FVector(700.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Aside = WarCreatureTestTarget(World, FVector(700.0f, 400.0f, 0.0f));
	if (!TestNotNull(TEXT("a Diver"), Diver) || !TestNotNull(TEXT("a target"), Target)
		|| !TestNotNull(TEXT("one aside"), Aside))
	{
		return false;
	}
	Diver->SetAttackDamage(50.0f);
	const float TargetBefore = WarCreatureTestHealthOf(Target);
	const float AsideBefore = WarCreatureTestHealthOf(Aside);
	TestFalse(TEXT("CONTROL: on the ground it can be hit"), UCataclysmSkillEffects::IsUntargetable(Diver));

	Diver->BeginEnemyAbilityWindUp(Diver_t::DiveAbility, Target);
	TestTrue(TEXT("in the air it cannot be hit"), UCataclysmSkillEffects::IsUntargetable(Diver));
	if (!TestEqual(TEXT("it drew one circle"), Diver->OwnMarkers.Num(), 1))
	{
		return false;
	}
	const ACataclysmTelegraphMarker* Circle = Diver->OwnMarkers[0].Get();
	if (!TestNotNull(TEXT("which stands"), Circle))
	{
		return false;
	}
	TestEqual(TEXT("2.5 metres in radius"), Circle->RadiusCm, Diver_t::DiveRadiusCm, 0.01f);
	const double CircleOff = FVector::Dist2D(Circle->GetActorLocation(), Target->GetActorLocation());
	TestTrue(*FString::Printf(TEXT("at the target's feet: %.1f cm off"), CircleOff), CircleOff < 1.0);
	TestTrue(TEXT("and the landing is that point"),
			 FVector::Dist2D(Diver->DiveLandsAt, Target->GetActorLocation()) < 1.0);

	Diver->UseEnemyAbility(Diver_t::DiveAbility, Target, Target->GetActorLocation());
	const double LandedFromCentre = FVector::Dist2D(Diver->GetActorLocation(), Diver->DiveLandsAt);
	TestTrue(*FString::Printf(TEXT("it came down inside its circle: %.1f cm from the centre"), LandedFromCentre),
			 LandedFromCentre <= Diver_t::DiveRadiusCm);
	TestEqual(TEXT("it struck one"), Diver->LastDiveCaught, 1);
	TestTrue(TEXT("the target in the circle"), WarCreatureTestHealthOf(Target) < TargetBefore);
	TestEqual(TEXT("CONTROL: not the one beside it"), WarCreatureTestHealthOf(Aside), AsideBefore, 0.01f);
	TestEqual(TEXT("and the circle is gone"), Diver->OwnMarkers.Num(), 0);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmDiverWingFlapTest,
	"Cataclysm.Diver.TheWingFlapPushesWhatItHitsUnlessItCannotBeKnockedBack")
{
	using namespace CataclysmWarCreatureTest;
	using Diver_t = ACataclysmDiverCharacter;
	// TWO TARGETS INSIDE THE 2 METRE CIRCLE: both are hit, the plain one is pushed away and the one holding
	// `knockback_suppressed` is not moved (the coordinating session's check of 2026-12-10). THE CONTROL: one beyond the
	// circle is neither hit nor moved.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Diver_t* Diver = SpawnWarCreature<Diver_t>(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Plain = WarCreatureTestTarget(World, FVector(150.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Held = WarCreatureTestTarget(World, FVector(0.0f, 150.0f, 0.0f));
	ACataclysmEnemyCharacter* Beyond = WarCreatureTestTarget(World, FVector(-320.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("a Diver"), Diver) || !TestNotNull(TEXT("a plain target"), Plain)
		|| !TestNotNull(TEXT("a held one"), Held) || !TestNotNull(TEXT("one beyond"), Beyond))
	{
		return false;
	}
	UCataclysmAbilitySystemComponent* HeldSystem =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Held));
	if (!TestNotNull(TEXT("set-up: the held target has the project's ability system"), HeldSystem))
	{
		return false;
	}
	// IMMUNE TO BEING KNOCKED BACK, given as the stat exemption test gives it: a flat 1 on `knockback_suppressed`.
	FCataclysmStatModifier Suppressed;
	Suppressed.Bucket = ECataclysmStatBucket::Flat;
	Suppressed.Source = ECataclysmModifierSource::PassiveKeystone;
	Suppressed.Value = 1.0f;
	TMap<FName, FCataclysmStatInputs> Inputs;
	FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmSkillEffects::KnockbackSuppressedStat));
	Line.Base = 0.0f;
	Line.Modifiers = {Suppressed};
	HeldSystem->SetStatInputs(MoveTemp(Inputs));

	Diver->SetAttackDamage(50.0f);
	const FVector PlainStood = Plain->GetActorLocation();
	const FVector HeldStood = Held->GetActorLocation();
	const FVector BeyondStood = Beyond->GetActorLocation();
	const float PlainBefore = WarCreatureTestHealthOf(Plain);
	const float HeldBefore = WarCreatureTestHealthOf(Held);
	const float BeyondBefore = WarCreatureTestHealthOf(Beyond);

	Diver->UseEnemyAbility(Diver_t::WingFlapAbility, Plain, Plain->GetActorLocation());
	TestEqual(TEXT("it caught two"), Diver->LastWingFlapCaught, 2);
	TestEqual(TEXT("and moved one"), Diver->LastWingFlapShoved, 1);
	TestTrue(TEXT("the plain target was hit"), WarCreatureTestHealthOf(Plain) < PlainBefore);
	const double PlainMoved = FVector::Dist2D(Plain->GetActorLocation(), PlainStood);
	TestTrue(*FString::Printf(TEXT("and pushed away: %.1f cm"), PlainMoved), PlainMoved > 100.0);
	TestTrue(TEXT("away from the Diver"), Plain->GetActorLocation().X > PlainStood.X);
	TestTrue(TEXT("the held one was hit"), WarCreatureTestHealthOf(Held) < HeldBefore);
	TestTrue(TEXT("and not moved"), FVector::Dist2D(Held->GetActorLocation(), HeldStood) < 1.0);
	TestEqual(TEXT("CONTROL: the one beyond took nothing"), WarCreatureTestHealthOf(Beyond), BeyondBefore, 0.01f);
	TestTrue(TEXT("CONTROL: and did not move"), FVector::Dist2D(Beyond->GetActorLocation(), BeyondStood) < 1.0);
	return true;
}

/**
 * Up to 2.75 seconds of the Wide Swing's clip are left after its blow. Until 2026-12-23 it slid over the floor in them.
 */
CATACLYSM_WAR_CREATURE_TEST(FCataclysmShieldbearerWalksOutOfItsWideSwingTest,
	"Cataclysm.Shieldbearer.ItWalksOutOfItsWideSwingInsteadOfSlidingInIt")
{
	using namespace CataclysmWarCreatureTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmShieldbearerCharacter* Shieldbearer = SpawnWarCreature<ACataclysmShieldbearerCharacter>(World, FVector::ZeroVector);
	ACataclysmEnemyController* Brain = Shieldbearer ? Cast<ACataclysmEnemyController>(Shieldbearer->GetController()) : nullptr;
	if (!TestNotNull(TEXT("one with its brain"), Brain))
	{
		return false;
	}
	// THE CLIPS ARE EMPTY ONES MADE HERE, so this needs no art pack: the rule asks which clip plays and never looks inside it.
	UAnimSequence* Spell = NewObject<UAnimSequence>(Shieldbearer);
	UAnimSequence* Flinch = NewObject<UAnimSequence>(Shieldbearer);
	constexpr int32 WideSwing = ACataclysmShieldbearerCharacter::WideSwingAbility;
	Shieldbearer->AbilityAnimations.SetNum(FMath::Max(Shieldbearer->AbilityAnimations.Num(), WideSwing + 1));
	Shieldbearer->AbilityAnimations[WideSwing] = Spell;
	const auto EndsWhen = [&](UAnimSequence* Playing, float WalkCm, int32 WindingUp)
	{
		Shieldbearer->LastPlayedAnimation = Playing;
		Shieldbearer->OneShotEndsAtSeconds = static_cast<float>(World->GetTimeSeconds()) + 5.0f;
		Shieldbearer->GetCharacterMovement()->Velocity = FVector(WalkCm, 0.0f, 0.0f);
		Brain->WindingUpAbility = WindingUp;
		Brain->WindUpLandsAt = static_cast<float>(World->GetTimeSeconds()) + 1.0f; // OR ITS OWN STEP LANDS IT AT ONCE.
		Shieldbearer->Tick(0.0f);
		return Shieldbearer->OneShotEndsAtSeconds <= 0.0f;
	};
	TestFalse(TEXT("CONTROL: standing still, it plays its clip to the end"), EndsWhen(Spell, 0.0f, INDEX_NONE));
	TestFalse(TEXT("CONTROL: pushed while it still winds up, the clip goes on"), EndsWhen(Spell, 200.0f, WideSwing));
	TestFalse(TEXT("CONTROL: a hit reaction is left alone"), EndsWhen(Flinch, 200.0f, INDEX_NONE));
	TestTrue(TEXT("WALKING AFTER THE BLOW, WHAT IS LEFT OF THE CLIP ENDS"), EndsWhen(Spell, 200.0f, INDEX_NONE));
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmDiverAndCenturionSwingTest,
	"Cataclysm.WarCreatures.TheDiversAndTheCenturionsBlowsLandWhenTheirSwingsConnect")
{
	using namespace CataclysmWarCreatureTest;
	// UNTIL 2026-12-23 EACH BLOW LANDED AS ITS SWING BEGAN, before the player could see it. Every swing in turn, and once
	// round to the first again. THE CONTROL is a hundredth of a second before each.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const auto Swings = [this, World](ACataclysmDressedCreatureCharacter* Who, const FVector& At, const TArray<float>& Strikes)
	{
		ACataclysmEnemyCharacter* Target = WarCreatureTestTarget(World, At + FVector(90.0f, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a creature and its target"), Who && Target))
		{
			return;
		}
		Who->SetAttackDamage(50.0f);
		for (int32 Swing = 0; Swing <= Strikes.Num(); ++Swing)
		{
			const FString Which = FString::Printf(TEXT("%s, swing %d"), *Who->GetClass()->GetName(), Swing + 1);
			const float Before = WarCreatureTestHealthOf(Target);
			Who->AttackTarget(Target);
			TestEqual(*(Which + TEXT(": NOTHING LANDS AS IT BEGINS")), WarCreatureTestHealthOf(Target), Before, 0.01f);
			const float Rate = Who->LastPlayedRate > 0.0f ? Who->LastPlayedRate : 1.0f;
			const float Due = Strikes[Swing % Strikes.Num()] / Rate;
			World->TimeSeconds += Due - 0.01;
			TestFalse(*(Which + TEXT(": control: nor just before it connects")), Who->LandPendingBasicAttack());
			World->TimeSeconds += 0.02;
			TestTrue(*(Which + TEXT(": IT LANDS WHEN IT CONNECTS")), Who->LandPendingBasicAttack());
			TestTrue(*(Which + TEXT(": and hurts")), WarCreatureTestHealthOf(Target) < Before);
			World->TimeSeconds += 2.0;
		}
	};
	using Diver = ACataclysmDiverCharacter;
	using Centurion = ACataclysmCenturionCharacter;
	const FVector Away(0.0f, 3000.0f, 0.0f);
	Swings(SpawnWarCreature<Diver>(World, FVector::ZeroVector), FVector::ZeroVector,
		   {Diver::BladeCutAStrikeSeconds, Diver::BladeCutBStrikeSeconds});
	Swings(SpawnWarCreature<Centurion>(World, Away), Away,
		   {Centurion::GreatswordAStrikeSeconds, Centurion::GreatswordBStrikeSeconds, Centurion::GreatswordCStrikeSeconds,
			Centurion::GreatswordDStrikeSeconds});
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmTakenMidSwingTest,
	"Cataclysm.WarCreatures.ACreatureTakenInTheMiddleOfItsSwingDoesNotStrikeItsNewSide")
{
	using namespace CataclysmWarCreatureTest;
	// UNTIL 2026-12-23 THE BLOW STILL LANDED on the one it now fights for. THE CONTROL is the same swing with nobody taking it.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const auto Hurts = [this, World](bool bTaken, const FVector& At)
	{
		ACataclysmCenturionCharacter* Centurion = SpawnWarCreature<ACataclysmCenturionCharacter>(World, At);
		ACataclysmEnemyCharacter* Target = WarCreatureTestTarget(World, At + FVector(90.0f, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a Centurion and its target"), Centurion && Target))
		{
			return false;
		}
		Centurion->SetAttackDamage(50.0f);
		const float Before = WarCreatureTestHealthOf(Target);
		Centurion->AttackTarget(Target);
		TestTrue(TEXT("set-up: its blow waits for its swing"), Centurion->HasPendingBasicAttack());
		if (bTaken)
		{
			TestTrue(TEXT("set-up: its target takes it"), UCataclysmCommand::Subjugate(Target, Centurion));
		}
		World->TimeSeconds += 1.0;
		Centurion->LandPendingBasicAttack();
		return WarCreatureTestHealthOf(Target) < Before;
	};
	TestTrue(TEXT("CONTROL: left alone, its blow lands"), Hurts(false, FVector::ZeroVector));
	TestFalse(TEXT("TAKEN IN THE MIDDLE OF ITS SWING, IT DOES NOT STRIKE"), Hurts(true, FVector(0.0f, 3000.0f, 0.0f)));
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmDiverDressedTest, "Cataclysm.Diver.ItWearsSerathAndHidesThePlaceholder")
{
	using namespace CataclysmWarCreatureTest;
	using Diver_t = ACataclysmDiverCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasNotBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Diver_t* Diver = SpawnWarCreature<Diver_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Diver"), Diver) || !TestNotNull(TEXT("a placeholder to hide"), Diver->PlaceholderBody.Get()))
	{
		return false;
	}
	const bool bDressed = Diver->ResolveBody(/*bIncludeAnimation=*/true);
	TestEqual(TEXT("the placeholder is hidden exactly when the body resolved"), Diver->PlaceholderBody->IsVisible(),
			  !bDressed);
	if (!bDressed)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Paragon Serath pack is not present, so what was checked is that the placeholder is KEPT; the skin "
				 "and clips were not loaded."));
		return true;
	}
	CheckWarCreatureIsDressed(*this, *Diver, /*Swings=*/2, /*AbilityClips=*/2, /*Deaths=*/1);
	return true;
}

// ===================================================================================================================
// The Centurion
// ===================================================================================================================

CATACLYSM_WAR_CREATURE_TEST(FCataclysmCenturionProfileTest, "Cataclysm.Centurion.ItCarriesItsDesignedProfile")
{
	using namespace CataclysmWarCreatureTest;
	using Centurion_t = ACataclysmCenturionCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Centurion_t* Centurion = SpawnWarCreature<Centurion_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Centurion"), Centurion))
	{
		return false;
	}
	TestEqual(TEXT("it is the Centurion row of EnemyArchetypes"), Centurion->ArchetypeRow, FName(TEXT("Centurion")));
	TestEqual(TEXT("it swings at contact"), Centurion->AttackReachCm(), Centurion_t::DesignedMeleeReachCm, 0.01f);
	TestEqual(TEXT("every 1.6 seconds"), Centurion->DesignedSecondsBetweenAttacks(),
			  Centurion_t::DesignedAttackIntervalSeconds, 0.001f);
	TestEqual(TEXT("with 25% resistance"), Centurion->ResistancePercent, Centurion_t::DesignedResistancePercent, 0.001f);
	TestEqual(TEXT("and walks at the fastest class's 4.6 metres a second"),
			  Centurion->GetCharacterMovement()->MaxWalkSpeed, Centurion_t::DesignedWalkSpeedCmPerSecond, 0.01f);
	TestNotEqual(TEXT("CONTROL: not Unreal's default walk"), Centurion->GetCharacterMovement()->MaxWalkSpeed, 600.0f);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmCenturionAbilitiesTest,
	"Cataclysm.Centurion.ItThrowsOnlyWithItsSwordInHandAndReturnsOnlyToASwordInTheGround")
{
	using namespace CataclysmWarCreatureTest;
	using Centurion_t = ACataclysmCenturionCharacter;
	// THREE STATES, AND WHAT ITS BRAIN MAY CHOOSE IN EACH: sword in hand, the throw and not the return; sword in the
	// air, neither; sword in the ground, the return and not the throw. And then a sword never returned to is gone after
	// its eight seconds, and the throw comes back.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Centurion_t* Centurion = SpawnWarCreature<Centurion_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Centurion"), Centurion))
	{
		return false;
	}
	TArray<FCataclysmEnemyAbility> Abilities = Centurion->EnemyAbilities();
	if (!TestEqual(TEXT("two abilities beside its greatsword"), Abilities.Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("the return first"), Abilities[Centurion_t::ReturnAbility].Name, FName(TEXT("Return to the Sword")));
	TestTrue(TEXT("a Movement whose circle it draws itself"),
			 Abilities[Centurion_t::ReturnAbility].Shape == ECataclysmSkillShape::Movement
				 && Abilities[Centurion_t::ReturnAbility].bDrawsNoMarker);
	const FCataclysmEnemyAbility& Throw = Abilities[Centurion_t::ThrowAbility];
	TestEqual(TEXT("the throw second"), Throw.Name, FName(TEXT("Sword Throw")));
	TestTrue(TEXT("a lobbed Projectile, marked by its brain where it lands"),
			 Throw.Shape == ECataclysmSkillShape::Projectile && Throw.bArcsOntoItsTarget && !Throw.bDrawsNoMarker);
	TestEqual(TEXT("2 metres round"), Throw.MarkerRadiusCm, Centurion_t::ThrowRadiusCm, 0.01f);
	TestEqual(TEXT("from beyond its own circle"), Throw.MinRangeCm, Centurion_t::ThrowMinimumRangeCm, 0.01f);

	TestEqual(TEXT("SWORD IN HAND: it may throw, out to 10 metres"), Throw.MaxRangeCm, Centurion_t::ThrowRangeCm, 0.01f);
	TestTrue(TEXT("and has nothing to return to"), Abilities[Centurion_t::ReturnAbility].MaxRangeCm < 0.0f);

	Centurion->UseEnemyAbility(Centurion_t::ThrowAbility, nullptr, FVector(600.0f, 0.0f, 0.0f));
	TestTrue(TEXT("the throw put a sword out"), Centurion->IsSwordOut());
	TestFalse(TEXT("still in the air"), Centurion->IsSwordInTheGround());
	Abilities = Centurion->EnemyAbilities();
	TestTrue(TEXT("SWORD IN THE AIR: no throw"), Abilities[Centurion_t::ThrowAbility].MaxRangeCm < 0.0f);
	TestTrue(TEXT("and no return yet"), Abilities[Centurion_t::ReturnAbility].MaxRangeCm < 0.0f);

	World->TimeSeconds = Centurion->SwordLandsAtSeconds + 0.01;
	TestTrue(TEXT("it lands"), Centurion->IsSwordInTheGround());
	Abilities = Centurion->EnemyAbilities();
	TestEqual(TEXT("SWORD IN THE GROUND: it may return, within 10 metres of the player"),
			  Abilities[Centurion_t::ReturnAbility].MaxRangeCm, Centurion_t::ReturnRangeCm, 0.01f);
	TestTrue(TEXT("and still no throw"), Abilities[Centurion_t::ThrowAbility].MaxRangeCm < 0.0f);

	World->TimeSeconds = Centurion->SwordGoneAtSeconds + 0.01;
	TestFalse(TEXT("EIGHT SECONDS ON, the sword is gone"), Centurion->IsSwordOut());
	Abilities = Centurion->EnemyAbilities();
	TestTrue(TEXT("nothing to return to"), Abilities[Centurion_t::ReturnAbility].MaxRangeCm < 0.0f);
	TestEqual(TEXT("and it may throw again"), Abilities[Centurion_t::ThrowAbility].MaxRangeCm, Centurion_t::ThrowRangeCm,
			  0.01f);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmCenturionThrowAndReturnTest,
	"Cataclysm.Centurion.ItThrowsItsSwordAndAppearsAtItStrikingTheMarkedCircle")
{
	using namespace CataclysmWarCreatureTest;
	using Centurion_t = ACataclysmCenturionCharacter;
	// THE THROW: one lobbed sword, 2 metres round, landing where it was aimed. THE RETURN: a circle drawn round the
	// sword, the Centurion inside it, what is in it struck, the circle taken away and the sword back in hand. THE
	// CONTROL: a target 4 metres to the sword's side is not struck.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Centurion_t* Centurion = SpawnWarCreature<Centurion_t>(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Target = WarCreatureTestTarget(World, FVector(600.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Aside = WarCreatureTestTarget(World, FVector(600.0f, 400.0f, 0.0f));
	if (!TestNotNull(TEXT("a Centurion"), Centurion) || !TestNotNull(TEXT("a target"), Target)
		|| !TestNotNull(TEXT("one aside"), Aside))
	{
		return false;
	}
	Centurion->SetAttackDamage(50.0f);
	const FVector Aim(600.0f, 0.0f, 0.0f);
	Centurion->UseEnemyAbility(Centurion_t::ThrowAbility, Target, Aim);
	const ACataclysmProjectile* Sword = Centurion->LastSwordThrown.Get();
	if (!TestNotNull(TEXT("the throw flies"), Sword))
	{
		return false;
	}
	TestEqual(TEXT("2 metres round where it lands"), Sword->RadiusCm, Centurion_t::ThrowRadiusCm, 0.01f);
	TestTrue(TEXT("lobbed, with a flight time"), Sword->FlightSeconds > 0.0f);
	TestTrue(TEXT("the sword stays where it was aimed"), FVector::Dist2D(Centurion->SwordAt, Aim) < 0.01);
	TestEqual(TEXT("and lands when the lob does"),
			  Centurion->SwordLandsAtSeconds - static_cast<float>(World->GetTimeSeconds()), Sword->FlightSeconds, 0.001f);

	World->TimeSeconds = Centurion->SwordLandsAtSeconds + 0.01;
	const float TargetBefore = WarCreatureTestHealthOf(Target);
	const float AsideBefore = WarCreatureTestHealthOf(Aside);
	Centurion->BeginEnemyAbilityWindUp(Centurion_t::ReturnAbility, Target);
	if (!TestEqual(TEXT("it drew one circle"), Centurion->OwnMarkers.Num(), 1)
		|| !TestTrue(TEXT("which stands"), Centurion->OwnMarkers[0].IsValid()))
	{
		return false;
	}
	TestEqual(TEXT("2 metres in radius"), Centurion->OwnMarkers[0]->RadiusCm, Centurion_t::ReturnRadiusCm, 0.01f);
	TestTrue(TEXT("round the sword"), FVector::Dist2D(Centurion->OwnMarkers[0]->GetActorLocation(), Aim) < 1.0);

	Centurion->UseEnemyAbility(Centurion_t::ReturnAbility, Target, Target->GetActorLocation());
	const double FromTheSword = FVector::Dist2D(Centurion->GetActorLocation(), Aim);
	TestTrue(*FString::Printf(TEXT("it appeared inside the circle: %.1f cm from the sword"), FromTheSword),
			 FromTheSword <= Centurion_t::ReturnRadiusCm);
	TestEqual(TEXT("it struck one"), Centurion->LastReturnCaught, 1);
	TestTrue(TEXT("the target by the sword"), WarCreatureTestHealthOf(Target) < TargetBefore);
	TestEqual(TEXT("CONTROL: not the one to its side"), WarCreatureTestHealthOf(Aside), AsideBefore, 0.01f);
	TestEqual(TEXT("the circle is gone"), Centurion->OwnMarkers.Num(), 0);
	TestFalse(TEXT("and the sword is back in hand"), Centurion->IsSwordOut());
	return true;
}

/**
 * AN ECHO OF A DEAD CREATURE (Echoes of the Past) MAKES ITS LAST ATTACK WITH NO WIND-UP BEFORE IT, so no wind-up has fixed
 * where a Diver lands and an echo of a Centurion has thrown no sword. Each strikes round its target's feet. Until
 * 2026-12-22 both went to the middle of the map and struck there. EVERYTHING STANDS 30 M FROM THE MIDDLE, and somebody
 * stands at the middle who must lose nothing.
 */
CATACLYSM_WAR_CREATURE_TEST(FCataclysmEchoWithNoWindUpTest,
	"Cataclysm.EchoWithNoWindUp.ADiverAndACenturionStrikeAtTheirTargetAndNotTheMiddleOfTheMap")
{
	using namespace CataclysmWarCreatureTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FVector Stands(3000.0f, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Middle = WarCreatureTestTarget(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Target = WarCreatureTestTarget(World, Stands + FVector(150.0f, 0.0f, 0.0f));
	ACataclysmDiverCharacter* Diver = SpawnWarCreature<ACataclysmDiverCharacter>(World, Stands);
	ACataclysmCenturionCharacter* Centurion =
		SpawnWarCreature<ACataclysmCenturionCharacter>(World, Stands + FVector(150.0f, 300.0f, 0.0f));
	if (!TestTrue(TEXT("two creatures, a target and somebody at the middle"), Middle && Target && Diver && Centurion))
	{
		return false;
	}
	Diver->SetAttackDamage(50.0f);
	Centurion->SetAttackDamage(50.0f);
	const float MiddleBefore = WarCreatureTestHealthOf(Middle);

	float Before = WarCreatureTestHealthOf(Target);
	Diver->UseEnemyAbility(ACataclysmDiverCharacter::DiveAbility, Target, Target->GetActorLocation());
	TestTrue(TEXT("THE DIVER LANDS BESIDE ITS TARGET"),
			 FVector::Dist2D(Diver->GetActorLocation(), Target->GetActorLocation())
				 <= ACataclysmDiverCharacter::DiveRadiusCm);
	TestEqual(TEXT("and strikes one"), Diver->LastDiveCaught, 1);
	TestTrue(TEXT("its target"), WarCreatureTestHealthOf(Target) < Before);

	// AND A DIVE WITH A WIND-UP STILL LANDS WHERE IT MARKED, though its target has gone: the landing before did not leave
	// the next one unfixed.
	Diver->BeginEnemyAbilityWindUp(ACataclysmDiverCharacter::DiveAbility, Target);
	const FVector Marked = Diver->DiveLandsAt;
	Diver->UseEnemyAbility(ACataclysmDiverCharacter::DiveAbility, Middle, Middle->GetActorLocation());
	TestTrue(TEXT("control: a marked dive lands where it marked"), Diver->DiveLandsAt.Equals(Marked, 0.1));

	// THE DIVER LEAVES FIRST. It stands against the target, and the engine's teleport, which looks for room, may find none
	// between two bodies; a creature with no room stays where it was and strikes its circle all the same.
	Diver->SetActorLocation(Stands + FVector(0.0f, -2000.0f, 0.0f));
	Before = WarCreatureTestHealthOf(Target);
	Centurion->UseEnemyAbility(ACataclysmCenturionCharacter::ReturnAbility, Target, Target->GetActorLocation());
	const double CenturionOff = FVector::Dist2D(Centurion->GetActorLocation(), Target->GetActorLocation());
	TestTrue(*FString::Printf(TEXT("THE CENTURION ARRIVES BESIDE ITS TARGET: %.1f cm off"), CenturionOff),
			 CenturionOff <= ACataclysmCenturionCharacter::ReturnRadiusCm);
	TestEqual(TEXT("and strikes one"), Centurion->LastReturnCaught, 1);
	TestTrue(TEXT("its target"), WarCreatureTestHealthOf(Target) < Before);

	TestEqual(TEXT("NOBODY AT THE MIDDLE OF THE MAP IS STRUCK"), WarCreatureTestHealthOf(Middle), MiddleBefore);
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmCenturionReturnHoldsTheSwordTest,
	"Cataclysm.Centurion.AReturnThatHasBegunHoldsTheSwordUntilItLands")
{
	using namespace CataclysmWarCreatureTest;
	using Centurion_t = ACataclysmCenturionCharacter;
	// A RETURN BEGUN HALF A SECOND BEFORE THE SWORD WOULD GO still finds it when its 0.97 s wind-up lands, appears at it
	// and strikes the circle, because its brain does not ask again (committed means committed). THE CONTROL: a second
	// Centurion whose sword was thrown at the same moment, and which began no return, has no sword in the ground then.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Centurion_t* Centurion = SpawnWarCreature<Centurion_t>(World, FVector::ZeroVector);
	Centurion_t* Control = SpawnWarCreature<Centurion_t>(World, FVector(0.0f, 1000.0f, 0.0f));
	ACataclysmEnemyCharacter* Target = WarCreatureTestTarget(World, FVector(600.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("a Centurion"), Centurion) || !TestNotNull(TEXT("a control Centurion"), Control)
		|| !TestNotNull(TEXT("a target"), Target))
	{
		return false;
	}
	Centurion->SetAttackDamage(50.0f);
	const FVector Aim(600.0f, 0.0f, 0.0f);
	Centurion->UseEnemyAbility(Centurion_t::ThrowAbility, Target, Aim);
	Control->UseEnemyAbility(Centurion_t::ThrowAbility, nullptr, FVector(600.0f, 1000.0f, 0.0f));
	const float WouldGoAt = Centurion->SwordGoneAtSeconds;
	if (!TestTrue(TEXT("both swords are out"), Centurion->IsSwordOut() && Control->IsSwordOut()))
	{
		return false;
	}

	World->TimeSeconds = WouldGoAt - 0.5;
	if (!TestTrue(TEXT("the sword is in the ground half a second before it would go"), Centurion->IsSwordInTheGround()))
	{
		return false;
	}
	const float TargetBefore = WarCreatureTestHealthOf(Target);
	Centurion->BeginEnemyAbilityWindUp(Centurion_t::ReturnAbility, Target);

	// THE WIND-UP LANDS, past the moment the sword would have gone.
	World->TimeSeconds = WouldGoAt - 0.5 + Centurion_t::ReturnWindUpSeconds + 0.01;
	TestTrue(TEXT("CONTROL: past that moment"), World->GetTimeSeconds() > WouldGoAt);
	TestFalse(TEXT("CONTROL: the sword nobody returned to is gone"), Control->IsSwordInTheGround());
	TestTrue(TEXT("the sword a return has begun on is still in the ground"), Centurion->IsSwordInTheGround());

	Centurion->UseEnemyAbility(Centurion_t::ReturnAbility, Target, Target->GetActorLocation());
	const double FromTheSword = FVector::Dist2D(Centurion->GetActorLocation(), Aim);
	TestTrue(*FString::Printf(TEXT("it appeared inside the circle: %.1f cm from the sword"), FromTheSword),
			 FromTheSword <= Centurion_t::ReturnRadiusCm);
	TestEqual(TEXT("it struck one"), Centurion->LastReturnCaught, 1);
	TestTrue(TEXT("the target by the sword"), WarCreatureTestHealthOf(Target) < TargetBefore);
	TestFalse(TEXT("and the sword is back in hand"), Centurion->IsSwordOut());
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmCenturionDressedTest, "Cataclysm.Centurion.ItWearsKwangAndHidesThePlaceholder")
{
	using namespace CataclysmWarCreatureTest;
	using Centurion_t = ACataclysmCenturionCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasNotBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Centurion_t* Centurion = SpawnWarCreature<Centurion_t>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Centurion"), Centurion)
		|| !TestNotNull(TEXT("a placeholder to hide"), Centurion->PlaceholderBody.Get()))
	{
		return false;
	}
	const bool bDressed = Centurion->ResolveBody(/*bIncludeAnimation=*/true);
	TestEqual(TEXT("the placeholder is hidden exactly when the body resolved"), Centurion->PlaceholderBody->IsVisible(),
			  !bDressed);
	if (!bDressed)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Paragon Kwang pack is not present, so what was checked is that the placeholder is KEPT; the skin "
				 "and clips were not loaded."));
		return true;
	}
	CheckWarCreatureIsDressed(*this, *Centurion, /*Swings=*/4, /*AbilityClips=*/2, /*Deaths=*/1);
	if (Centurion->SwingAnimations.Num() == 4)
	{
		float Longest = 0.0f;
		for (const TObjectPtr<UAnimSequence>& Swing : Centurion->SwingAnimations)
		{
			Longest = FMath::Max(Longest, Swing ? Swing->GetPlayLength() : 0.0f);
		}
		TestEqual(TEXT("its longest swing is the 1.467 seconds the header records"), Longest,
				  Centurion_t::LongestGreatswordSwingSeconds, 0.01f);
	}
	return true;
}

#undef CATACLYSM_WAR_CREATURE_TEST

#endif // WITH_AUTOMATION_TESTS
