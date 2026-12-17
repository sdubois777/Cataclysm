// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A CHARGE WITH A KNOCKBACK KNOCKS ITS ENEMIES ASIDE, OUT OF ITS LANE, AND KEEPS GOING. The owner, 2026-12-13, asked
 * "Should a charge with a knockback push enemies out to the side of its path, so the charge keeps going?": "yes". Square
 * to the charge's line, to the side the enemy stands on, the left of travel for one on the line; by the row's
 * `Knockback`, or as far as clears the lane. A push that is refused or shortened, or a blow that is evaded, leaves the
 * enemy where it is, and the charge is held against it as before.
 *
 * HOW THESE REACH A REAL WALKED CHARGE. The skill is activated as the game activates it, which begins its advance
 * (`UCataclysmMovementSkill::BeginAdvance`). In the game the movement component then carries the character by a root
 * motion source, which a test world does not run. So the test plays that part: it moves the charger 25 cm at a time
 * with `UCataclysmMovement::MoveWithoutSticking`, a swept move that stops at a capsule as the movement component's does,
 * and calls `AdvanceOneStep` after each, as the world's timer does. The search, the blow, the knockback and the push are
 * the game's own. `Cataclysm.Skills.AnAdvanceHandsItsMovementToTheMovementComponent` is the test that the advance does
 * hand the character to the movement component.
 */
namespace CataclysmChargeKnocksAsideTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	constexpr float M = 100.0f;

	/** Headlong Charge's tags, as `game/Data/WeaponSkills.csv` holds them for `War_Axe_Movement`: a direct blow. */
	const TCHAR* const ChargeTags = TEXT("Item.Weapon.Axe, Element.War, Type.Strike, Type.Melee, Keyword.DoT.Bleed, "
										"Keyword.CC, Keyword.Charge, Slot.Movement");

	/** Headlong Charge's shape, as the same row holds it, less its bleed and its growth with distance. */
	const TCHAR* const HeadlongShape = TEXT("Mode=Charge; Range=10; Radius=2; Duration=1; Knockback=2");

	/** A character on `Team`'s side at `Where`, with a mana pool and no critical strikes; a creature deals nothing. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team, float Health = 100000.0f)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(Health);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 10.0f : 0.0f);
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
			}
		}
		return Made;
	}

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	float RadiusOf(const AActor* Actor)
	{
		const ACharacter* Body = Cast<ACharacter>(Actor);
		return Body && Body->GetCapsuleComponent() ? Body->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.0f;
	}

	/** One flat line of `Value` for the stat `Stat` on `Actor`, and nothing else. */
	void FlatLine(const AActor* Actor, const TCHAR* Stat, float Value)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Actor);
		if (!System)
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Lines;
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::PassiveKeystone;
		Row.Value = Value;
		Lines.FindOrAdd(FName(Stat)).Modifiers.Add(Row);
		System->SetStatInputs(MoveTemp(Lines));
	}

	/** What one charge did: where the charger ended along X, and where each creature started and ended. */
	struct FChargeResult
	{
		bool bMade = false;
		float ChargerX = 0.0f;
		float ChargerRadius = 0.0f;
		TArray<FVector> Started;
		TArray<FVector> Ended;
		TArray<float> Radii;
	};

	/**
	 * A charger on the player's side at the origin uses a charge of `Shape` aimed 10 m east, with a creature at each of
	 * `Creatures`. `Prepare` is given each creature before the charge, to make it immune, evasive or larger. With
	 * `bOldWay` the charge's knockback goes straight away from it, as before 2026-12-13 (the test seam). A walked charge
	 * is carried 25 cm at a time to 10 m, with a search after each step; an instant one has moved by the time it is used.
	 */
	FChargeResult Charge(const TCHAR* Shape, const TArray<FVector>& Creatures, bool bOldWay,
						 TFunctionRef<void(ACataclysmEnemyCharacter*)> Prepare)
	{
		FChargeResult Result;
		UWorld* World = MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Result;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Charger = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
		if (!Charger)
		{
			return Result;
		}
		TArray<ACataclysmEnemyCharacter*> Made;
		for (const FVector& Where : Creatures)
		{
			ACataclysmEnemyCharacter* One = BodyAt(World, Where, ECataclysmTeam::Monsters);
			if (!One)
			{
				return Result;
			}
			Prepare(One);
			Made.Add(One);
			Result.Started.Add(One->GetActorLocation());
			Result.Radii.Add(RadiusOf(One));
		}
		UCataclysmAbilitySystemComponent* System = SystemOf(Charger);
		const FGameplayAbilitySpecHandle Handle = System
			? System->GiveAbilityInSlot(UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Movement,
										/*Level=*/100, Charger)
			: FGameplayAbilitySpecHandle();
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmMovementSkill* Move = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Move)
		{
			return Result;
		}
		Move->SkillName = TEXT("A test charge");
		Move->Params = UCataclysmSkillShapes::ParseParams(Shape);
		Move->SkillTags = UCataclysmSkillShapes::TagsFromCell(ChargeTags);
		Move->DamagePercentOverride = 100.0f;
		Move->bKnockAsideOffForTest = bOldWay;
		Move->bFreeRepeat = true;
		Move->FreeRepeatAim = FVector(10.0f * M, 0.0f, 0.0f);
		Result.bMade = System->TryActivateAbility(Handle);
		if (Result.bMade && Move->Params.Duration > 0.0f)
		{
			for (int32 Step = 0; Step < 40; ++Step)
			{
				UCataclysmMovement::MoveWithoutSticking(Charger, FVector(25.0f, 0.0f, 0.0f));
				Move->AdvanceOneStep();
			}
		}
		Result.ChargerX = static_cast<float>(Charger->GetActorLocation().X);
		Result.ChargerRadius = RadiusOf(Charger);
		for (const ACataclysmEnemyCharacter* One : Made)
		{
			Result.Ended.Add(One->GetActorLocation());
		}
		return Result;
	}

	void Nothing(ACataclysmEnemyCharacter*)
	{
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChargeKnocksAsideOnTheLineTest,
	"Cataclysm.ChargeKnocksAside.AWalkedChargeKnocksACreatureOnItsLineAsideAndKeepsGoing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Headlong Charge's shape, 10 m east, and a creature on its line 3 m out. The creature is pushed to the left of travel
 * (+Y), its capsule clear of the charger's lane, and no more than 30 cm along it; the charger arrives at 10 m. CONTROL:
 * the same charge with the knockback going straight away from the charger, as before the owner's ruling: the creature
 * is pushed ahead, and the charger is held short of 9 m. Prints "CHARGE ASIDE".
 */
bool FCataclysmChargeKnocksAsideOnTheLineTest::RunTest(const FString&)
{
	using namespace CataclysmChargeKnocksAsideTest;
	const TArray<FVector> OnTheLine = {FVector(3.0f * M, 0.0f, 0.0f)};
	const FChargeResult Aside = Charge(HeadlongShape, OnTheLine, /*bOldWay=*/false, Nothing);
	const FChargeResult OldWay = Charge(HeadlongShape, OnTheLine, /*bOldWay=*/true, Nothing);
	if (!TestTrue(TEXT("set-up: both charges were made"), Aside.bMade && OldWay.bMade && Aside.Ended.Num() == 1
				  && OldWay.Ended.Num() == 1))
	{
		return false;
	}
	const float Lane = Aside.ChargerRadius + Aside.Radii[0] + 10.0f;
	AddInfo(FString::Printf(TEXT("CHARGE ASIDE: the creature from (%.0f, %.0f) to (%.0f, %.0f), the lane needs %.1f cm off "
								 "the line, the charger arrived at %.0f cm; CONTROL, straight away: the creature to (%.0f, "
								 "%.0f), the charger at %.0f cm"),
							Aside.Started[0].X, Aside.Started[0].Y, Aside.Ended[0].X, Aside.Ended[0].Y, Lane,
							Aside.ChargerX, OldWay.Ended[0].X, OldWay.Ended[0].Y, OldWay.ChargerX));
	TestTrue(TEXT("**the creature on the line is pushed to the left of travel, clear of the lane**"),
			 Aside.Ended[0].Y >= Lane - 1.0f);
	TestTrue(TEXT("and no more than 30 cm along the line"), FMath::Abs(Aside.Ended[0].X - Aside.Started[0].X) <= 30.0f);
	TestEqual(TEXT("**the charge keeps going, to 10 metres**"), Aside.ChargerX, 10.0f * M, 5.0f);
	TestTrue(TEXT("CONTROL: straight away, the creature is pushed ahead"), OldWay.Ended[0].X > OldWay.Started[0].X + 100.0f);
	TestTrue(TEXT("CONTROL: and the charger is held short of 9 metres"), OldWay.ChargerX < 9.0f * M);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChargeKnocksToItsOwnSideTest,
	"Cataclysm.ChargeKnocksAside.ACreatureBesideTheLineIsKnockedFurtherToItsOwnSide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Headlong Charge's shape, 10 m east, a creature 60 cm to the left of its line 3 m out and another 60 cm to the right 6 m
 * out: each is pushed further to its own side, at least 1.5 m, and the charger arrives at 10 m. Prints "CHARGE OWN SIDE".
 */
bool FCataclysmChargeKnocksToItsOwnSideTest::RunTest(const FString&)
{
	using namespace CataclysmChargeKnocksAsideTest;
	const FChargeResult Result = Charge(
		HeadlongShape, {FVector(3.0f * M, 60.0f, 0.0f), FVector(6.0f * M, -60.0f, 0.0f)}, /*bOldWay=*/false, Nothing);
	if (!TestTrue(TEXT("set-up: the charge was made"), Result.bMade && Result.Ended.Num() == 2))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("CHARGE OWN SIDE: the left creature from y %.0f to %.0f, the right from y %.0f to %.0f; "
								 "the charger at %.0f cm"),
							Result.Started[0].Y, Result.Ended[0].Y, Result.Started[1].Y, Result.Ended[1].Y,
							Result.ChargerX));
	TestTrue(TEXT("**the creature on the left goes further left**"), Result.Ended[0].Y >= Result.Started[0].Y + 150.0f);
	TestTrue(TEXT("**the creature on the right goes further right**"), Result.Ended[1].Y <= Result.Started[1].Y - 150.0f);
	TestEqual(TEXT("and the charge keeps going, to 10 metres"), Result.ChargerX, 10.0f * M, 5.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShieldChargeClearsTheLaneTest,
	"Cataclysm.ChargeKnocksAside.AShieldChargesOneMetreStillClearsTheLane",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Shield Charge's `Knockback=1` against a creature on the line whose capsule is 70 cm in radius, so the two radii and the
 * 10 cm clearance come to more than the row's one metre. The creature is pushed as far as the lane needs, more than
 * the row's metre, and the charger arrives at 10 m. A judgement of 2026-12-13: the row's push, or as far as clears the
 * lane. Prints "SHIELD CHARGE LANE".
 */
bool FCataclysmShieldChargeClearsTheLaneTest::RunTest(const FString&)
{
	using namespace CataclysmChargeKnocksAsideTest;
	const FChargeResult Result = Charge(
		TEXT("Mode=Charge; Range=10; Radius=2; Duration=1; Knockback=1"), {FVector(3.0f * M, 0.0f, 0.0f)},
		/*bOldWay=*/false, [](ACataclysmEnemyCharacter* One) { One->GetCapsuleComponent()->SetCapsuleRadius(70.0f); });
	if (!TestTrue(TEXT("set-up: the charge was made"), Result.bMade && Result.Ended.Num() == 1))
	{
		return false;
	}
	const float Lane = Result.ChargerRadius + Result.Radii[0] + 10.0f;
	AddInfo(FString::Printf(TEXT("SHIELD CHARGE LANE: radii %.1f and %.1f, the lane needs %.1f cm; the creature pushed to y "
								 "%.1f; the charger at %.0f cm"),
							Result.ChargerRadius, Result.Radii[0], Lane, Result.Ended[0].Y, Result.ChargerX));
	TestTrue(TEXT("set-up: the lane needs more than the row's metre"), Lane > 100.0f);
	TestTrue(TEXT("**the creature is pushed as far as the lane needs**"), Result.Ended[0].Y >= Lane - 1.0f);
	TestEqual(TEXT("**and the charge keeps going, to 10 metres**"), Result.ChargerX, 10.0f * M, 5.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInstantChargeKnocksAsideTest,
	"Cataclysm.ChargeKnocksAside.AnInstantChargeKnocksAsideRatherThanBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Severing Rush's shape ("knocking each enemy 2 meters aside"), 12 m east through a creature on the line 3 m out: the
 * creature is pushed to the left of travel and no more than 30 cm along the line. CONTROL: straight away from the
 * charger, which has arrived 12 m out by its blow, pushes the creature back toward where the charge began. Prints
 * "INSTANT CHARGE ASIDE".
 */
bool FCataclysmInstantChargeKnocksAsideTest::RunTest(const FString&)
{
	using namespace CataclysmChargeKnocksAsideTest;
	const TCHAR* const Severing = TEXT("Mode=Charge; Range=12; Radius=2; Knockback=2; PassesThroughEnemies=1");
	const TArray<FVector> OnTheLine = {FVector(3.0f * M, 0.0f, 0.0f)};
	const FChargeResult Aside = Charge(Severing, OnTheLine, /*bOldWay=*/false, Nothing);
	const FChargeResult OldWay = Charge(Severing, OnTheLine, /*bOldWay=*/true, Nothing);
	if (!TestTrue(TEXT("set-up: both charges were made"), Aside.bMade && OldWay.bMade && Aside.Ended.Num() == 1
				  && OldWay.Ended.Num() == 1))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("INSTANT CHARGE ASIDE: the creature to (%.0f, %.0f), the charger at %.0f cm; CONTROL, "
								 "straight away: the creature to (%.0f, %.0f)"),
							Aside.Ended[0].X, Aside.Ended[0].Y, Aside.ChargerX, OldWay.Ended[0].X, OldWay.Ended[0].Y));
	TestTrue(TEXT("**the creature is pushed to the left of travel**"), Aside.Ended[0].Y >= 150.0f);
	TestTrue(TEXT("and no more than 30 cm along the line"), FMath::Abs(Aside.Ended[0].X - Aside.Started[0].X) <= 30.0f);
	TestTrue(TEXT("CONTROL: straight away, it is pushed back toward the start"), OldWay.Ended[0].X < OldWay.Started[0].X - 100.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmImmuneHoldsTheChargeTest,
	"Cataclysm.ChargeKnocksAside.AnImmuneCreatureIsNotMovedAndTheChargeIsHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Headlong Charge's shape and a creature on the line 3 m out that is immune to crowd control: it is not moved, and the
 * charger is held against it short of 3 m, as before the owner's ruling. Prints "CHARGE IMMUNE".
 */
bool FCataclysmImmuneHoldsTheChargeTest::RunTest(const FString&)
{
	using namespace CataclysmChargeKnocksAsideTest;
	const FChargeResult Result = Charge(HeadlongShape, {FVector(3.0f * M, 0.0f, 0.0f)}, /*bOldWay=*/false,
										[](ACataclysmEnemyCharacter* One)
										{ FlatLine(One, TEXT("immune_to_crowd_control"), 1.0f); });
	if (!TestTrue(TEXT("set-up: the charge was made"), Result.bMade && Result.Ended.Num() == 1))
	{
		return false;
	}
	const float Moved = FVector::Dist2D(Result.Started[0], Result.Ended[0]);
	AddInfo(FString::Printf(TEXT("CHARGE IMMUNE: the creature moved %.1f cm; the charger at %.0f cm"), Moved,
							Result.ChargerX));
	TestTrue(TEXT("**an immune creature is not moved**"), Moved < 1.0f);
	TestTrue(TEXT("**and the charger is held against it, short of 3 metres**"), Result.ChargerX < 3.0f * M);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEvadedHoldsTheChargeTest,
	"Cataclysm.ChargeKnocksAside.AnEvadedChargeBlowMovesNothingAndTheChargeIsHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Headlong Charge's shape and a creature on the line 3 m out whose evasion is 1000, so it evades every direct blow: a
 * shove is something the blow carries, so it is not moved, and the charger is held short of 3 m. Ruled by the
 * coordinating session, 2026-12-13: as before. Prints "CHARGE EVADED".
 */
bool FCataclysmEvadedHoldsTheChargeTest::RunTest(const FString&)
{
	using namespace CataclysmChargeKnocksAsideTest;
	// EVASION IS CAPPED AT 60 SINCE 2026-12-16, so high evasion alone no longer makes an evade certain: the roll is pinned at 0.
	const CataclysmTestWorld::FScopedEvasionRoll EvadesWhatItCan(0.0f);
	const FChargeResult Result = Charge(HeadlongShape, {FVector(3.0f * M, 0.0f, 0.0f)}, /*bOldWay=*/false,
										[](ACataclysmEnemyCharacter* One)
										{
											if (UAbilitySystemComponent* System = One->GetAbilitySystemComponent())
											{
												System->SetNumericAttributeBase(
													UCataclysmCombatAttributeSet::GetEvasionAttribute(), 1000.0f);
											}
										});
	if (!TestTrue(TEXT("set-up: the charge was made"), Result.bMade && Result.Ended.Num() == 1))
	{
		return false;
	}
	const float Moved = FVector::Dist2D(Result.Started[0], Result.Ended[0]);
	AddInfo(FString::Printf(TEXT("CHARGE EVADED: the creature moved %.1f cm; the charger at %.0f cm"), Moved,
							Result.ChargerX));
	TestTrue(TEXT("**a creature that evades the blow is not moved**"), Moved < 1.0f);
	TestTrue(TEXT("**and the charger is held against it, short of 3 metres**"), Result.ChargerX < 3.0f * M);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSetStanceHoldsTheChargeTest,
	"Cataclysm.ChargeKnocksAside.ASetStanceTargetIsNotPushedAsideByAChargeOrAWave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A target that cannot be knocked back (`knockback_suppressed`, Set Stance, issue #1755) is not pushed aside either
 * (2026-12-13): Headlong Charge's shape leaves it where it is and the charger is held short of 3 m; and a push aside, the
 * one Cinder Rush's wave makes (`UCataclysmSkillEffects::ApplyPushAside`), is refused. CONTROL: the same push aside
 * moves a target without it 2 m. Prints "SET STANCE ASIDE".
 */
bool FCataclysmSetStanceHoldsTheChargeTest::RunTest(const FString&)
{
	using namespace CataclysmChargeKnocksAsideTest;
	const FChargeResult Result = Charge(HeadlongShape, {FVector(3.0f * M, 0.0f, 0.0f)}, /*bOldWay=*/false,
										[](ACataclysmEnemyCharacter* One)
										{ FlatLine(One, UCataclysmSkillEffects::KnockbackSuppressedStat, 1.0f); });
	if (!TestTrue(TEXT("set-up: the charge was made"), Result.bMade && Result.Ended.Num() == 1))
	{
		return false;
	}
	const float ChargeMoved = FVector::Dist2D(Result.Started[0], Result.Ended[0]);

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmEnemyCharacter* Pusher = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* Standing = BodyAt(World, FVector(3.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Ordinary = BodyAt(World, FVector(3.0f * M, 10.0f * M, 0.0f), ECataclysmTeam::Monsters);
	if (!TestTrue(TEXT("set-up: a pusher and two creatures"), Pusher && Standing && Ordinary))
	{
		return false;
	}
	FlatLine(Standing, UCataclysmSkillEffects::KnockbackSuppressedStat, 1.0f);
	const FVector StandingWas = Standing->GetActorLocation();
	const FVector OrdinaryWas = Ordinary->GetActorLocation();
	const bool bStandingPushed =
		UCataclysmSkillEffects::ApplyPushAside(Pusher, Standing, FVector(0.0f, 1.0f, 0.0f), 2.0f * M);
	const bool bOrdinaryPushed =
		UCataclysmSkillEffects::ApplyPushAside(Pusher, Ordinary, FVector(0.0f, 1.0f, 0.0f), 2.0f * M);
	const float StandingMoved = FVector::Dist2D(StandingWas, Standing->GetActorLocation());
	const float OrdinaryMoved = FVector::Dist2D(OrdinaryWas, Ordinary->GetActorLocation());

	AddInfo(FString::Printf(TEXT("SET STANCE ASIDE: the charge moved it %.1f cm and reached %.0f cm; a push aside moved it "
								 "%.1f cm (%s); CONTROL: one without it %.1f cm (%s)"),
							ChargeMoved, Result.ChargerX, StandingMoved, bStandingPushed ? TEXT("pushed") : TEXT("refused"),
							OrdinaryMoved, bOrdinaryPushed ? TEXT("pushed") : TEXT("refused")));
	TestTrue(TEXT("**the charge does not move it**"), ChargeMoved < 1.0f);
	TestTrue(TEXT("and the charger is held short of 3 metres"), Result.ChargerX < 3.0f * M);
	TestFalse(TEXT("**a push aside is refused**"), bStandingPushed);
	TestTrue(TEXT("and does not move it"), StandingMoved < 1.0f);
	TestTrue(TEXT("CONTROL: a push aside moves a target without it"), bOrdinaryPushed);
	TestEqual(TEXT("CONTROL: by 2 metres"), OrdinaryMoved, 2.0f * M, 5.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
