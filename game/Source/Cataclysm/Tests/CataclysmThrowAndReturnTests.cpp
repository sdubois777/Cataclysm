// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmLodgedWeapon.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Three skill enchantments that change how a skill is delivered, ruled by the coordinating session on 2026-12-12:
 *
 * - WAR-AXE-S-1, "Your Thrown Axe returns to your hand after its last ricochet, hitting every enemy on the way back for
 *   50% damage". `shape_returns` and `projectile_return_damage_percent`. The return now steers to the thrower's hand
 *   (`ACataclysmProjectile::TurnTowardWhereItReturns`), which brings Carom to its own sentence, "then returns to your
 *   hand": `Cataclysm.ReturnToHand.`. A shot bent on its way out by a Singularity Well is tested there too (#3249).
 * - DTH-DAG-H-6, "Gravepoint can be thrown at an enemy up to 10 meters away, still dealing 40% more if it faces away; the
 *   dagger stays in the wound and Gravepoint cannot be used again until it returns 4 seconds later".
 *   `strike_thrown_metres` and `strike_thrown_lodges_seconds`, and a thrown contact that applies the firing row's
 *   `MoreDamageFromBehind`: `Cataclysm.Gravepoint.`.
 * - DEM-AXE-M-3, "Emberhaul can be thrown at a wall or the ground within 12 meters when no enemy is in line, hauling you
 *   to that point; the line of fire still burns behind you". `movement_goes_to_aim_without_target`:
 *   `Cataclysm.Emberhaul.`.
 *
 * EVERY CASE HAS ITS OWN LANE, 60 m from the next, and a user at the lane's start facing along +X. A skill used with no
 * player controller is aimed along its user's facing. Each skill is its Weapon Skills cell, verbatim, with its tag cell,
 * so a row scoped as the workbook's row is reaches it as the worn row will.
 */
namespace CataclysmThrowAndReturnTest
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;
	constexpr float LaneApart = 60.0f * Metre;

	/** Carom, the Demonic Axe's heavy, verbatim from the Weapon Skills sheet. */
	constexpr const TCHAR* CaromCell = TEXT(
		"Range=11; Radius=1.2; Bounces=3; Returns=1; Speed=2000; Burn=1; IncreasedDamagePer=20; ScalingSource=Bounce");
	constexpr const TCHAR* CaromTags = TEXT("Item.Weapon.Axe, Element.Demonic, Type.Projectile, Keyword.DoT.Burn, "
											"Stat.Offense.Global, Type.Ranged, Slot.Heavy");

	/** Emberhurl, the Demonic Greataxe's special, verbatim. */
	constexpr const TCHAR* EmberhurlCell = TEXT("Range=12; Radius=1.5; Pierce=99; Returns=1; Speed=1800; Burn=1; "
												"GroundRadius=1.5; GroundDuration=4; GroundPercent=25.0");
	constexpr const TCHAR* EmberhurlTags = TEXT("Item.Weapon.Greataxe, Element.Demonic, Type.Projectile, "
												"Keyword.DoT.Burn, Type.AOE.Persistent, Type.Ranged, Slot.Special");

	/** Thrown Axe, the War Axe's special, verbatim. */
	constexpr const TCHAR* ThrownAxeCell =
		TEXT("Range=10; Radius=1; Speed=2000; Bounces=2; Ailment=Bleed; AilmentChance=40");
	constexpr const TCHAR* ThrownAxeTags =
		TEXT("Item.Weapon.Axe, Element.War, Type.Projectile, Keyword.DoT.Bleed, Type.Ranged, Slot.Special");
	constexpr const TCHAR* ThrownAxeRowTags = TEXT("Item.Weapon.Axe, Element.War, Slot.Special");

	/** Gravepoint, the Death Dagger's heavy, verbatim. */
	constexpr const TCHAR* GravepointCell =
		TEXT("Radius=2.5; Angle=60; MaxTargets=1; Ailment=Necrosis; MoreDamageFromBehind=40");
	constexpr const TCHAR* GravepointTags = TEXT("Item.Weapon.Dagger, Element.Death, Type.Strike, Type.Melee, "
												 "Stat.Offense.Global, Keyword.DoT.Necrosis, Slot.Heavy");
	constexpr const TCHAR* GravepointRowTags = TEXT("Item.Weapon.Dagger, Element.Death, Slot.Heavy");
	constexpr float GravepointDamagePercent = 282.0f;

	/** Emberhaul, the Demonic Axe's movement, verbatim. */
	constexpr const TCHAR* EmberhaulCell = TEXT("Mode=Charge; Range=12; Radius=1.5; Burn=1; GroundRadius=1.5; "
												"GroundDuration=4; GroundPercent=25.0; Requires=Target; "
												"RefundsCooldown=Self");
	constexpr const TCHAR* EmberhaulTags = TEXT("Item.Weapon.Axe, Element.Demonic, Type.Strike, Type.Melee, "
												"Keyword.Charge, Keyword.DoT.Burn, Type.AOE.Persistent, "
												"Trigger.OnKill, Slot.Movement");
	constexpr const TCHAR* EmberhaulRowTags = TEXT("Item.Weapon.Axe, Element.Demonic, Slot.Movement");

	/** One stat line of a row: which stat, how much, and the tag cell that scopes it. Flat. */
	struct FLine
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
	};

	/** A character an overlap finds, standing where it was spawned, with health, mana and 100 attack damage. */
	struct FBody
	{
		FBody(UWorld* World, const FVector& Where, const FRotator& Facing = FRotator::ZeroRotator)
		{
			Actor = World->SpawnActor<AActor>(Where, Facing);
			check(Actor);
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();
			Actor->SetActorLocationAndRotation(Where, Facing);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Pool);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Pool);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FBody()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		float Lost() const
		{
			return Pool - AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		/** Replace the stat lines with these, as a row's, each scoped by its tag cell. No base on any stat. */
		void Carry(const TArray<FLine>& Lines) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const FLine& Line : Lines)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = ECataclysmStatBucket::Flat;
				Row.Source = ECataclysmModifierSource::Enchantment;
				Row.Value = Line.Value;
				Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Line.Tags);
				FCataclysmStatInputs& Stat = Inputs.FindOrAdd(FName(Line.Stat));
				Stat.Base = 0.0f;
				Stat.Modifiers.Add(Row);
			}
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		/** A skill of class `T` in `Slot`, given this cell, these tags and this name, or null. */
		template <typename T>
		T* Grant(ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name,
				 float DamagePercent = 100.0f) const
		{
			const FGameplayAbilitySpecHandle Handle =
				AbilitySystem->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillName = Name;
				Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
				Granted->DamagePercentOverride = DamagePercent;
			}
			return Granted;
		}

		bool Use(UGameplayAbility* Skill) const
		{
			return Skill && AbilitySystem->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(),
															  /*bAllowRemoteActivation=*/false);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** Step `Shot` at 60 a second until it says it has finished, calling `EachStep` after each step. */
	void FlyOut(ACataclysmProjectile* Shot, TFunctionRef<void(ACataclysmProjectile&)> EachStep)
	{
		for (int32 Steps = 0; Shot && Steps < 900 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
			EachStep(*Shot);
		}
	}

	void FlyOut(ACataclysmProjectile* Shot)
	{
		FlyOut(Shot, [](ACataclysmProjectile&) {});
	}

	/**
	 * Tick the whole world for `Seconds` at 60 a second, so its clock and its timers run. `GFrameCounter` FIRST, as
	 * `CataclysmBossFloorTests.cpp` and `CataclysmResumeHoldTests.cpp` do: the timer manager ticks at most once a frame
	 * number, so without it the world's clock ran on and no timer fired. The first run of this file, 2026-12-12, showed
	 * it: the dagger was still in the wound at 4.2 seconds and Gravepoint's cooldown had not ended.
	 */
	void Wait(UWorld* World, float Seconds)
	{
		const int32 Frames = FMath::CeilToInt(Seconds * 60.0f);
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			++GFrameCounter;
			World->Tick(LEVELTICK_All, 1.0f / 60.0f);
		}
	}

	/** The lines Thrown Axe's row carries: the return, and the share on the way back when `Share` is above nought. */
	TArray<FLine> ThrownAxeLines(float Share)
	{
		TArray<FLine> Lines = {{TEXT("shape_returns"), 1.0f, ThrownAxeRowTags}};
		if (Share > 0.0f)
		{
			Lines.Add({UCataclysmProjectileSkill::ProjectileReturnDamagePercentStat, Share, ThrownAxeRowTags});
		}
		return Lines;
	}

	/** The lines Gravepoint's row carries: thrown 10 m, and lodged for `Seconds` when that is above nought. */
	TArray<FLine> GravepointLines(float Seconds)
	{
		TArray<FLine> Lines = {{UCataclysmStrikeSkill::StrikeThrownMetresStat, 10.0f, GravepointRowTags}};
		if (Seconds > 0.0f)
		{
			Lines.Add({UCataclysmStrikeSkill::StrikeThrownLodgesSecondsStat, Seconds, GravepointRowTags});
		}
		return Lines;
	}
}

// ==========================================================================
// Cataclysm.ReturnToHand.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCaromReturnsToTheHandTest,
	"Cataclysm.ReturnToHand.CaromComesBackToTheHandAfterItsLastGlanceNotAlongItsLastHeading",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Carom's sentence: "It glances from them to the next nearest and onward through three more, setting each one alight,
 * then returns to your hand". A at 6 m along the aim and B 4 m to the side of A: the axe strikes A, glances to B, finds
 * nothing more within its 11 m and turns back. UNTIL 2026-12-12 IT REVERSED ITS LAST HEADING, the glance from A to B,
 * and flew the distance to where it was thrown from that way, ending about 7 m from the thrower. Now it ends in the
 * hand.
 */
bool FCataclysmCaromReturnsToTheHandTest::RunTest(const FString&)
{
	using namespace CataclysmThrowAndReturnTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody A(World, FVector(6.0f * Metre, 0.0f, 0.0f));
	FBody B(World, FVector(6.0f * Metre, 4.0f * Metre, 0.0f));
	UCataclysmProjectileSkill* Carom =
		User.Grant<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Heavy, CaromCell, CaromTags, TEXT("Carom"));
	if (!TestTrue(TEXT("set-up: Carom was thrown"), User.Use(Carom)) || !TestNotNull(TEXT("a shot"), Carom->InFlight.Get()))
	{
		return false;
	}
	ACataclysmProjectile* Shot = Carom->InFlight;
	FlyOut(Shot);

	TestTrue(TEXT("set-up: A, along the aim, was struck"), A.Lost() > 0.0f);
	TestTrue(TEXT("set-up: and B, 4 m to its side, by the glance, so the axe turned away from the aim"), B.Lost() > 0.0f);
	TestTrue(TEXT("it turned round"), Shot->bReturning);
	TestTrue(TEXT("and has finished"), Shot->bFinished);
	const float FromHand = FVector::Dist2D(Shot->GetActorLocation(), User.Actor->GetActorLocation());
	TestTrue(*FString::Printf(TEXT("IT ENDED IN THE THROWER'S HAND, within 1 m of them: %.0f cm"), FromHand),
			 FromHand < Metre);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAReturnFollowsTheThrowerTest,
	"Cataclysm.ReturnToHand.AReturningShotFollowsAThrowerWhoMoves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The hand is where the thrower is, not where they threw from: once Carom has turned back, its thrower steps 5 m to the
 * side, and the axe ends in their hand there. THE CONTROL is where it was thrown from, which it does not end at.
 */
bool FCataclysmAReturnFollowsTheThrowerTest::RunTest(const FString&)
{
	using namespace CataclysmThrowAndReturnTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody A(World, FVector(6.0f * Metre, 0.0f, 0.0f));
	UCataclysmProjectileSkill* Carom =
		User.Grant<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Heavy, CaromCell, CaromTags, TEXT("Carom"));
	if (!TestTrue(TEXT("set-up: Carom was thrown"), User.Use(Carom)) || !TestNotNull(TEXT("a shot"), Carom->InFlight.Get()))
	{
		return false;
	}
	ACataclysmProjectile* Shot = Carom->InFlight;
	const FVector ThrownFrom = User.Actor->GetActorLocation();
	const FVector SteppedTo = ThrownFrom + FVector(0.0f, -5.0f * Metre, 0.0f);
	bool bStepped = false;
	FlyOut(Shot, [&](ACataclysmProjectile& InAir)
	{
		if (InAir.bReturning && !bStepped)
		{
			User.Actor->SetActorLocation(SteppedTo);
			bStepped = true;
		}
	});

	if (!TestTrue(TEXT("set-up: the axe turned round and the thrower stepped aside"), bStepped && Shot->bFinished))
	{
		return false;
	}
	const float FromHand = FVector::Dist2D(Shot->GetActorLocation(), SteppedTo);
	TestTrue(*FString::Printf(TEXT("IT ENDED IN THE HAND WHERE THE THROWER NOW STANDS: %.0f cm away"), FromHand),
			 FromHand < Metre);
	TestTrue(TEXT("control: not where it was thrown from, 5 m away"),
			 FVector::Dist2D(Shot->GetActorLocation(), ThrownFrom) > 4.0f * Metre);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReturnPastAWellTest,
	"Cataclysm.ReturnToHand.AShotBentByASingularityWellOnItsWayOutFliesStraightBackToTheHand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #3249. Emberhurl is thrown 12 m along +X past a Singularity Well, which turns a shot inside it toward its centre by
 * 120 degrees a second. The way out is bent; the way back is the straight line from where the axe turned round to the hand,
 * although the well stands across it, and it ends in the hand. UNTIL 2026-12-12 THE RETURN REVERSED THE LAST HEADING, so the
 * axe came back along the bent way it had gone out, and no test had a well in it.
 *
 * WHERE THE WAY BACK LIES IS WHAT TELLS THE RULES APART, and not only where it ends. Worked out at this well's figures: with
 * the last heading reversed, the way back stands 1.5 m from the straight line and ends half a metre from the hand; aimed at
 * the hand once and then turned by the well, 3.4 m from the line and 3.5 m from the hand. CONTROL, no well: the way out is
 * straight. Prints "RETURN PAST A WELL".
 */
bool FCataclysmReturnPastAWellTest::RunTest(const FString&)
{
	using namespace CataclysmThrowAndReturnTest;
	using Effects = UCataclysmDungeonModifierEffects;

	/** The furthest of `Places` from the line between `A` and `B`, along the ground. */
	const auto FurthestOff = [](const TArray<FVector>& Places, const FVector& A, const FVector& B)
	{
		float Most = 0.0f;
		for (const FVector& Place : Places)
		{
			Most = FMath::Max(Most, FMath::PointDistToSegment(FVector(Place.X, Place.Y, 0.0), FVector(A.X, A.Y, 0.0),
															  FVector(B.X, B.Y, 0.0)));
		}
		return Most;
	};

	for (const bool bWell : {true, false})
	{
		const TCHAR* Which = bWell ? TEXT("past a well") : TEXT("control, no well");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		FBody User(World, FVector::ZeroVector);
		if (bWell)
		{
			// AS THE FLOOR RULE PLACES ONE (`PlaceASingularityWellAt`), at its own radius and its own turn, dealing nothing.
			const FVector Centre(6.0f * Metre, 1.5f * Metre, 0.0f);
			ATargetPoint* Source = World->SpawnActor<ATargetPoint>(Centre, FRotator::ZeroRotator);
			ACataclysmGroundZone* Well =
				Source ? ACataclysmGroundZone::Spawn(Source, Centre, Effects::SingularityWellsRadiusCm, /*Duration=*/60.0f,
													 /*DamagePerTick=*/0.0f)
					   : nullptr;
			if (!TestNotNull(TEXT("set-up: a well"), Well))
			{
				return false;
			}
			Well->SetProjectilePull(Effects::SingularityWellsProjectileTurnDegreesPerSecond);
		}

		UCataclysmProjectileSkill* Emberhurl = User.Grant<UCataclysmProjectileSkill>(
			ECataclysmAbilitySlot::Special, EmberhurlCell, EmberhurlTags, TEXT("Emberhurl"));
		if (!TestTrue(FString::Printf(TEXT("set-up: Emberhurl was thrown, %s"), Which), User.Use(Emberhurl))
			|| !TestNotNull(TEXT("a shot"), Emberhurl->InFlight.Get()))
		{
			return false;
		}
		ACataclysmProjectile* Shot = Emberhurl->InFlight;
		const FVector ThrownFrom = Shot->GetActorLocation();
		TArray<FVector> Out = {ThrownFrom};
		TArray<FVector> Back;
		FlyOut(Shot, [&](ACataclysmProjectile& InAir)
		{
			// THE STEP IT TURNS ROUND ON ENDS WHERE IT TURNED, so that place is the first of the way back.
			(InAir.bReturning ? Back : Out).Add(InAir.GetActorLocation());
		});
		if (!TestTrue(FString::Printf(TEXT("set-up: it turned round and finished, %s"), Which),
					  Back.Num() > 1 && Shot->bFinished))
		{
			return false;
		}

		const FVector Hand = User.Actor->GetActorLocation();
		const FVector TurnedAt = Back[0];
		const float OutOff = FurthestOff(Out, ThrownFrom, TurnedAt);
		const float BackOff = FurthestOff(Back, TurnedAt, Hand);
		const float FromHand = FVector::Dist2D(Shot->GetActorLocation(), Hand);
		AddInfo(FString::Printf(TEXT("RETURN PAST A WELL: %s: turned round at (%.0f, %.0f); the way out %.0f cm off its own "
									 "straight line, the way back %.0f cm off the line to the hand; ended %.0f cm from the "
									 "hand (%s)"),
								Which, TurnedAt.X, TurnedAt.Y, OutOff, BackOff, FromHand, Shot->WhyItStopped()));

		TestTrue(FString::Printf(TEXT("**THE WAY BACK IS THE STRAIGHT LINE TO THE HAND, %s**: %.0f cm off it"), Which, BackOff),
				 BackOff < 10.0f);
		TestTrue(FString::Printf(TEXT("and it ended in the hand, %s: %.0f cm away"), Which, FromHand), FromHand < Metre);
		if (bWell)
		{
			TestTrue(FString::Printf(TEXT("set-up: the well bent the way out: %.0f cm off its own straight line"), OutOff),
					 OutOff > Metre);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("control: with no well the way out is straight: %.1f cm off"), OutOff), OutOff < 1.0f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownAxeReturnsAtHalfTest,
	"Cataclysm.ReturnToHand.ThrownAxeComesBackAfterItsLastRicochetStrikingEveryEnemyOnTheWayForHalf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * WAR-AXE-S-1, "Your Thrown Axe returns to your hand after its last ricochet, hitting every enemy on the way back for
 * 50% damage", with its two lines granted directly. A, B and C in a row along the aim, at 6, 10 and 14 m: Thrown Axe
 * strikes A, ricochets to B and on to C, its last ricochet, and with the row comes back along the row of them to the
 * hand, through B and then A.
 *
 * - A LANE WITH NO ROW: Thrown Axe does not return, and A and B each lose one blow. THE MEASURE the others are read
 *   against.
 * - THE RETURN ALONE: it comes back to the hand, and B and A each lose a second whole blow. A, THE SECOND IT TOUCHES ON
 *   THE WAY BACK, shows it flew on past B: until 2026-12-12 a return that does not pierce stopped at the first enemy
 *   it touched.
 * - THE ROW, both lines: B and A each lose one and a half blows, the half on the way back.
 */
bool FCataclysmThrownAxeReturnsAtHalfTest::RunTest(const FString&)
{
	using namespace CataclysmThrowAndReturnTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const CataclysmTestWorld::FScopedAilmentRoll NoBleeds(100.0f);

	struct FLane
	{
		float ALost = 0.0f;
		float BLost = 0.0f;
		float CLost = 0.0f;
		float FromHand = 0.0f;
		bool bReturned = false;
		bool bRan = false;
	};
	int32 LanesUsed = 0;
	const auto Throw = [&](const TArray<FLine>& Lines) -> FLane
	{
		const float Y = LaneApart * LanesUsed++;
		FBody User(World, FVector(0.0f, Y, 0.0f));
		FBody A(World, FVector(6.0f * Metre, Y, 0.0f));
		FBody B(World, FVector(10.0f * Metre, Y, 0.0f));
		FBody C(World, FVector(14.0f * Metre, Y, 0.0f));
		User.Carry(Lines);
		UCataclysmProjectileSkill* Axe = User.Grant<UCataclysmProjectileSkill>(
			ECataclysmAbilitySlot::Special, ThrownAxeCell, ThrownAxeTags, TEXT("Thrown Axe"));
		FLane Lane;
		Lane.bRan = User.Use(Axe) && Axe->InFlight;
		if (!Lane.bRan)
		{
			return Lane;
		}
		ACataclysmProjectile* Shot = Axe->InFlight;
		FlyOut(Shot);
		Lane.ALost = A.Lost();
		Lane.BLost = B.Lost();
		Lane.CLost = C.Lost();
		Lane.bReturned = Shot->bReturning;
		Lane.FromHand = FVector::Dist2D(Shot->GetActorLocation(), User.Actor->GetActorLocation());
		return Lane;
	};

	const FLane NoRow = Throw({});
	const FLane ReturnOnly = Throw(ThrownAxeLines(0.0f));
	const FLane Row = Throw(ThrownAxeLines(50.0f));
	if (!TestTrue(TEXT("set-up: all three lanes threw"), NoRow.bRan && ReturnOnly.bRan && Row.bRan)
		|| !TestTrue(TEXT("set-up: with no row, A, B and C, the last ricochet, are each struck"),
					 NoRow.ALost > 0.0f && NoRow.BLost > 0.0f && NoRow.CLost > 0.0f))
	{
		return false;
	}
	TestFalse(TEXT("control: with no row, Thrown Axe does not return"), NoRow.bReturned);

	TestTrue(TEXT("with the return, it turned round after its last ricochet"), ReturnOnly.bReturned);
	TestTrue(*FString::Printf(TEXT("and ended in the hand: %.0f cm"), ReturnOnly.FromHand), ReturnOnly.FromHand < Metre);
	TestEqual(TEXT("B, the first it touches on the way back, loses a second whole blow"),
			  ReturnOnly.BLost / NoRow.BLost, 2.0f, 0.001f);
	TestEqual(TEXT("AND A, THE SECOND, DOES TOO: a return that does not pierce strikes every enemy it touches"),
			  ReturnOnly.ALost / NoRow.ALost, 2.0f, 0.001f);
	TestEqual(TEXT("control: C, where it turned, is struck once"), ReturnOnly.CLost / NoRow.CLost, 1.0f, 0.001f);

	TestTrue(TEXT("with the row, it turned round"), Row.bReturned);
	TestTrue(*FString::Printf(TEXT("and ended in the hand: %.0f cm"), Row.FromHand), Row.FromHand < Metre);
	TestEqual(TEXT("THE ROW'S 50%: B loses one and a half blows, the half on the way back"),
			  Row.BLost / NoRow.BLost, 1.5f, 0.001f);
	TestEqual(TEXT("and so does A"), Row.ALost / NoRow.ALost, 1.5f, 0.001f);
	TestEqual(TEXT("control: the share is the way back's alone; C, struck going out, loses one whole blow"),
			  Row.CLost / NoRow.CLost, 1.0f, 0.001f);
	return true;
}

// ==========================================================================
// Cataclysm.Gravepoint.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGravepointThrownFromBehindTest,
	"Cataclysm.Gravepoint.ThrownItStrikesTenMetresAwayAndStillDealsFortyPerCentMoreFromBehind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * DTH-DAG-H-6, "Gravepoint can be thrown at an enemy up to 10 meters away, still dealing 40% more if it faces away",
 * with its lines granted directly. An enemy 8 m along the aim, beyond the 2.5 m a swing reaches.
 *
 * - CONTROL: with no row it is not struck.
 * - FACING AWAY from the thrower it loses 1.4 times what one facing the thrower loses. UNTIL 2026-12-12 A THROWN
 *   CONTACT DID NOT APPLY THE FIRING ROW'S `MoreDamageFromBehind`, and the two lost the same.
 */
bool FCataclysmGravepointThrownFromBehindTest::RunTest(const FString&)
{
	using namespace CataclysmThrowAndReturnTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	int32 LanesUsed = 0;
	const auto Throw = [&](const TArray<FLine>& Lines, const FRotator& EnemyFacing) -> float
	{
		const float Y = LaneApart * LanesUsed++;
		FBody User(World, FVector(0.0f, Y, 0.0f));
		FBody Enemy(World, FVector(8.0f * Metre, Y, 0.0f), EnemyFacing);
		User.Carry(Lines);
		UCataclysmStrikeSkill* Gravepoint = User.Grant<UCataclysmStrikeSkill>(
			ECataclysmAbilitySlot::Heavy, GravepointCell, GravepointTags, TEXT("Gravepoint"), GravepointDamagePercent);
		if (!User.Use(Gravepoint))
		{
			return -1.0f;
		}
		FlyOut(Gravepoint->LastThrown.Get());
		return Enemy.Lost();
	};

	const FRotator FacingAway = FRotator::ZeroRotator;
	const FRotator FacingTheThrower(0.0f, 180.0f, 0.0f);
	const float Unthrown = Throw({}, FacingAway);
	const float Behind = Throw(GravepointLines(0.0f), FacingAway);
	const float Facing = Throw(GravepointLines(0.0f), FacingTheThrower);
	if (!TestTrue(TEXT("set-up: all three lanes used Gravepoint"), Unthrown >= 0.0f && Behind >= 0.0f && Facing >= 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("control: with no row, an enemy 8 m away is not struck"), Unthrown, 0.0f, 0.001f);
	TestTrue(TEXT("thrown, the enemy 8 m away is struck"), Behind > 0.0f && Facing > 0.0f);
	if (Facing > 0.0f)
	{
		TestEqual(TEXT("AND ONE FACING AWAY LOSES 1.4 TIMES WHAT ONE FACING THE THROWER LOSES: still 40% more"),
				  Behind / Facing, 1.4f, 0.001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGravepointLodgesTest,
	"Cataclysm.Gravepoint.TheDaggerStaysInTheWoundAndOnlyGravepointWaitsFourSecondsForIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * DTH-DAG-H-6, "the dagger stays in the wound and Gravepoint cannot be used again until it returns 4 seconds later",
 * ruled (b) on 2026-12-12: a fixed lock on Gravepoint alone, and the dagger drawn in the wound.
 *
 * - Right after the throw the dagger is lodged in the enemy, Gravepoint waits 4 seconds and is refused, and another
 *   strike of the same user is used freely.
 * - A FREE REPEAT IS NOT REFUSED: it is the same use's second strike (DTH-DAG-H-7) or another source's copy.
 * - AT 3.5 SECONDS it is still refused, past the 1.5 second cooldown the sheet gives Gravepoint.
 * - AT 4.2 SECONDS the dagger is out of the wound and Gravepoint is used again.
 * - CONTROL: thrown without the lodging line, nothing is lodged and nothing waits.
 */
bool FCataclysmGravepointLodgesTest::RunTest(const FString&)
{
	using namespace CataclysmThrowAndReturnTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// CONTROL: thrown, not lodged.
	{
		FBody User(World, FVector(0.0f, LaneApart, 0.0f));
		FBody Enemy(World, FVector(8.0f * Metre, LaneApart, 0.0f));
		User.Carry(GravepointLines(0.0f));
		UCataclysmStrikeSkill* Gravepoint = User.Grant<UCataclysmStrikeSkill>(
			ECataclysmAbilitySlot::Heavy, GravepointCell, GravepointTags, TEXT("Gravepoint"), GravepointDamagePercent);
		if (!TestTrue(TEXT("set-up: the control's Gravepoint was thrown"), User.Use(Gravepoint)))
		{
			return false;
		}
		FlyOut(Gravepoint->LastThrown.Get());
		TestTrue(TEXT("set-up: the control's throw struck"), Enemy.Lost() > 0.0f);
		TestNull(TEXT("control: with no lodging line, no dagger is lodged"), UCataclysmLodgedWeapon::In(Enemy.Actor));
		TestEqual(TEXT("control: and Gravepoint waits for nothing"), Gravepoint->LodgedSecondsLeft(), 0.0f, 0.001f);
	}

	FBody User(World, FVector::ZeroVector);
	FBody Enemy(World, FVector(8.0f * Metre, 0.0f, 0.0f));
	User.Carry(GravepointLines(4.0f));
	UCataclysmStrikeSkill* Gravepoint = User.Grant<UCataclysmStrikeSkill>(
		ECataclysmAbilitySlot::Heavy, GravepointCell, GravepointTags, TEXT("Gravepoint"), GravepointDamagePercent);
	UCataclysmStrikeSkill* Other = User.Grant<UCataclysmStrikeSkill>(
		ECataclysmAbilitySlot::Special, TEXT("Radius=2.5; Angle=60"),
		TEXT("Item.Weapon.Dagger, Element.Death, Type.Strike, Type.Melee, Slot.Special"), TEXT("Another strike"));
	if (!TestTrue(TEXT("set-up: Gravepoint was thrown"), User.Use(Gravepoint)) || !TestNotNull(TEXT("and another"), Other))
	{
		return false;
	}
	FlyOut(Gravepoint->LastThrown.Get());
	TestTrue(TEXT("set-up: the throw struck the enemy 8 m away"), Enemy.Lost() > 0.0f);

	const UCataclysmLodgedWeapon* Lodged = UCataclysmLodgedWeapon::In(Enemy.Actor);
	TestNotNull(TEXT("THE DAGGER STAYS IN THE WOUND"), Lodged);
	TestEqual(TEXT("Gravepoint waits 4 seconds for it"), Gravepoint->LodgedSecondsLeft(), 4.0f, 0.05f);
	TestFalse(TEXT("AND GRAVEPOINT IS REFUSED"), User.Use(Gravepoint));
	TestTrue(TEXT("control: another strike of the same user is used freely"), User.Use(Other));

	Gravepoint->bFreeRepeat = true;
	const bool bRepeatMay =
		Gravepoint->CanActivateAbility(Gravepoint->GetCurrentAbilitySpecHandle(), Gravepoint->GetCurrentActorInfo());
	Gravepoint->bFreeRepeat = false;
	TestTrue(TEXT("a free repeat of Gravepoint is not refused"), bRepeatMay);

	if (Lodged && Lodged->DrawnWeapon)
	{
		TestTrue(TEXT("and the dagger is drawn in the enemy, attached to it"),
				 Lodged->DrawnWeapon->GetOwner() == Enemy.Actor
					 && Lodged->DrawnWeapon->GetAttachParent() && Lodged->DrawnWeapon->GetAttachParent()->GetOwner() == Enemy.Actor);
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the dagger's mesh did not load, so nothing is drawn and where "
			"it is drawn is not checked; that the dagger lodges and Gravepoint waits is. game/Content/Medieval_Weapons/ "
			"is not on this machine; see game/docs/weapon-source-assets.md."));
	}

	Wait(World, 3.5f);
	TestTrue(TEXT("at 3.5 seconds the dagger is still in the wound"), UCataclysmLodgedWeapon::In(Enemy.Actor) != nullptr);
	TestFalse(TEXT("and Gravepoint is still refused, past its 1.5 second cooldown"), User.Use(Gravepoint));

	Wait(World, 0.7f);
	TestNull(TEXT("AT 4.2 SECONDS THE DAGGER HAS RETURNED: it is out of the wound"), UCataclysmLodgedWeapon::In(Enemy.Actor));
	TestEqual(TEXT("and Gravepoint waits for nothing"), Gravepoint->LodgedSecondsLeft(), 0.0f, 0.001f);
	TestTrue(TEXT("AND GRAVEPOINT IS USED AGAIN"), User.Use(Gravepoint));
	return true;
}

// ==========================================================================
// Cataclysm.Emberhaul.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmberhaulToThePointTest,
	"Cataclysm.Emberhaul.WithNoEnemyInReachItHaulsToTheAimedPointAndStillBurnsItsLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * DEM-AXE-M-3, "Emberhaul can be thrown at a wall or the ground within 12 meters when no enemy is in line, hauling you
 * to that point; the line of fire still burns behind you", with its line granted directly.
 *
 * - CONTROL: with no row and no enemy within 12 m, Emberhaul is refused and its user stays where they are.
 * - WITH THE ROW AND NO ENEMY, it is used, and its user arrives at the aimed point: with no player controller, its whole
 *   12 m along the facing. A line of fire is left on the ground of its lane.
 * - WITH THE ROW AND AN ENEMY 6 m to the side of the aim, it still goes to the enemy: the row changes only the case with
 *   none.
 *
 * WHERE A WALL STOPS IT is the swept move every charge already makes, and is not this row's.
 */
bool FCataclysmEmberhaulToThePointTest::RunTest(const FString&)
{
	using namespace CataclysmThrowAndReturnTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const TArray<FLine> RowLines = {
		{UCataclysmMovementSkill::MovementGoesToAimWithoutTargetStat, 1.0f, EmberhaulRowTags}};

	// CONTROL: no row, no enemy.
	{
		FBody User(World, FVector::ZeroVector);
		UCataclysmMovementSkill* Haul = User.Grant<UCataclysmMovementSkill>(
			ECataclysmAbilitySlot::Movement, EmberhaulCell, EmberhaulTags, TEXT("Emberhaul"));
		TestNotNull(TEXT("set-up: the control's Emberhaul"), Haul);
		TestFalse(TEXT("control: with no row and no enemy within 12 m, Emberhaul is refused"), User.Use(Haul));
		TestEqual(TEXT("control: and its user stays where they are"),
				  static_cast<float>(FVector::Dist2D(User.Actor->GetActorLocation(), FVector::ZeroVector)), 0.0f, 1.0f);
	}

	// THE ROW, NO ENEMY.
	{
		const FVector Start(0.0f, LaneApart, 0.0f);
		FBody User(World, Start);
		User.Carry(RowLines);
		UCataclysmMovementSkill* Haul = User.Grant<UCataclysmMovementSkill>(
			ECataclysmAbilitySlot::Movement, EmberhaulCell, EmberhaulTags, TEXT("Emberhaul"));
		if (!TestTrue(TEXT("WITH THE ROW AND NO ENEMY, EMBERHAUL IS USED"), User.Use(Haul)))
		{
			return false;
		}
		TestEqual(TEXT("and hauls its user to the aimed point, its whole 12 m along the facing"),
				  static_cast<float>(FVector::Dist2D(Haul->ArrivedAt, Start)), 12.0f * Metre, 1.0f);
		int32 FireInTheLane = 0;
		for (TActorIterator<ACataclysmGroundZone> Zone(World); Zone; ++Zone)
		{
			if (FMath::Abs(Zone->GetActorLocation().Y - Start.Y) < 5.0f * Metre)
			{
				++FireInTheLane;
			}
		}
		TestTrue(TEXT("AND THE LINE OF FIRE STILL BURNS BEHIND: ground is left burning in its lane"), FireInTheLane > 0);
	}

	// THE ROW, AND AN ENEMY TO THE SIDE.
	{
		const FVector Start(0.0f, 2.0f * LaneApart, 0.0f);
		FBody User(World, Start);
		FBody Enemy(World, Start + FVector(0.0f, 6.0f * Metre, 0.0f));
		User.Carry(RowLines);
		UCataclysmMovementSkill* Haul = User.Grant<UCataclysmMovementSkill>(
			ECataclysmAbilitySlot::Movement, EmberhaulCell, EmberhaulTags, TEXT("Emberhaul"));
		if (!TestTrue(TEXT("set-up: with the row and an enemy within 12 m, Emberhaul is used"), User.Use(Haul)))
		{
			return false;
		}
		TestEqual(TEXT("control: it still goes to the enemy, not to the aim"),
				  static_cast<float>(FVector::Dist2D(Haul->ArrivedAt, Enemy.Actor->GetActorLocation())), 0.0f, 1.0f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
