// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmArcherCharacter.h"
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
 * War's first three creatures, slice 1a of the War creatures plan (2026-12-10): the Shieldbearer, the Archer and the
 * Legionary. Their numbers are held to the model by `tools/tests/test_war_creatures_match_the_model.py`; these hold what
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
	// ITS ORDINARY ATTACK, unmeasured so far, so the blow lands at once. THE CONTROL: a second target beside the first,
	// which a swing at one target leaves alone.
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
	TestTrue(TEXT("its target was struck"), WarCreatureTestHealthOf(Target) < TargetBefore);
	TestEqual(TEXT("CONTROL: the one beside it was not"), WarCreatureTestHealthOf(Beside), BesideBefore, 0.01f);
	if (Shieldbearer->SwingAnimations.Num() > 0)
	{
		TestNotEqual(TEXT("and the next swing is another clip"), Shieldbearer->NextSwing, SwingBefore);
	}
	return true;
}

CATACLYSM_WAR_CREATURE_TEST(FCataclysmShieldbearerDressedTest,
	"Cataclysm.Shieldbearer.ItWearsTerraAndHidesThePlaceholder")
{
	using namespace CataclysmWarCreatureTest;
	using Shieldbearer_t = ACataclysmShieldbearerCharacter;
	// THE PARAGON TERRA PACK, WHICH ONLY THE MAIN CHECKOUT HAS. With it: the skin, four swings, the wide swing's clip,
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
	CheckWarCreatureIsDressed(*this, *Shieldbearer, /*Swings=*/4, /*AbilityClips=*/1, /*Deaths=*/1);
	if (Shieldbearer->SwingAnimations.Num() == 4)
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

#undef CATACLYSM_WAR_CREATURE_TEST

#endif // WITH_AUTOMATION_TESTS
