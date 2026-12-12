// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmRecallMarker.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmShapeParamRows.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The second batch of skill enchantments that change how a skill is delivered, accepted by the coordinating session on
 * 2026-12-12:
 *
 * - WAR-FST-S-4, "Your Bolas are lobbed to the aimed spot and wrap every enemy within 2.5 metres of where they land".
 *   `projectile_lobbed_radius_metres`: `Cataclysm.LobbedBolas.`.
 * - DTH-WND-S-5, "Your Restless Spirits are loosed all at once in a ring around you". `projectile_ring_at_once`:
 *   `Cataclysm.SpiritRing.`.
 * - DEM-DAG-S-4, "Echo places its after-image where you aim, up to 10 meters away, instead of where you stand".
 *   `movement_mark_at_aim_metres`, and the mark drawn for every Recall mark: `Cataclysm.EchoAtAim.`.
 *
 * EVERY CASE HAS ITS OWN LANE, 60 m from the next, and a user at the lane's start facing along +X. A skill used with no
 * player controller is aimed along its user's facing, so an aimed point within R is R along +X. Each skill is its Weapon
 * Skills cell, verbatim, with its tag cell, so a row scoped as the workbook's row is reaches it as the worn row will.
 */
namespace CataclysmBolasSpiritsEchoTest
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;
	constexpr float LaneApart = 60.0f * Metre;

	/** Bolas, the War Fist's special, verbatim from the Weapon Skills sheet. */
	constexpr const TCHAR* BolasCell = TEXT("Range=12; Radius=1; Speed=2000; ForcedMovement=Pin; "
											"ForcedMovementDuration=3; Ailment=Bleed; AilmentChance=40");
	constexpr const TCHAR* BolasTags = TEXT("Item.Weapon.Fist, Element.War, Type.Projectile, Keyword.CC, "
											"Keyword.DoT.Bleed, Type.Ranged, Slot.Special");
	constexpr const TCHAR* BolasRowTags = TEXT("Item.Weapon.Fist, Element.War, Slot.Special");

	/** Restless Spirits, the Death Wand's special, verbatim. */
	constexpr const TCHAR* SpiritsCell = TEXT("Range=12; Radius=1; Speed=1800; Count=6; Duration=2; Interval=0.33; "
											  "TargetMode=Nearest; Ailment=Necrosis; KillFervour=1");
	constexpr const TCHAR* SpiritsTags = TEXT("Item.Weapon.Wand, Element.Death, Type.Spell, Type.Projectile, "
											  "Keyword.DoT.Necrosis, Stat.Resource.ClassResource, Trigger.OnKill, "
											  "Type.Ranged, Slot.Special");
	constexpr const TCHAR* SpiritsRowTags = TEXT("Item.Weapon.Wand, Element.Death, Slot.Special");
	constexpr float SpiritsDamagePercent = 25.0f;

	/** Echo, the Demonic Dagger's special, verbatim. */
	constexpr const TCHAR* EchoCell = TEXT("Mode=Recall; Range=14; Radius=3; Burn=1; EffectDuration=8; GroundRadius=3; "
										   "GroundDuration=4; GroundPercent=25.0");
	constexpr const TCHAR* EchoTags = TEXT("Item.Weapon.Dagger, Element.Demonic, Type.AOE.PointBlank, "
										   "Type.AOE.Persistent, Keyword.DoT.Burn, Slot.Special");
	constexpr const TCHAR* EchoRowTags = TEXT("Item.Weapon.Dagger, Element.Demonic, Slot.Special");

	/** A character an overlap finds, standing where it was spawned, with health, mana and 100 attack damage. */
	struct FBody
	{
		FBody(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
			check(Actor);
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();
			Actor->SetActorLocationAndRotation(Where, FRotator::ZeroRotator);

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

		/** One flat stat line, as a worn row's, scoped by `Tags`. No base. */
		void Carry(const TCHAR* Stat, float Value, const TCHAR* Tags) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		/** A skill of class `T` in the special slot, given this cell, these tags and this name, or null. */
		template <typename T>
		T* Grant(const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name, float DamagePercent = 100.0f) const
		{
			const FGameplayAbilitySpecHandle Handle =
				AbilitySystem->GiveAbilityInSlot(T::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/1, Actor);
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

	/** Step `Shot` at 60 a second until it says it has finished. */
	void FlyOut(ACataclysmProjectile* Shot)
	{
		for (int32 Steps = 0; Shot && Steps < 900 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
		}
	}

	/** Tick the whole world for `Seconds` at 60 a second, `GFrameCounter` first, as `CataclysmThrowAndReturnTests.cpp`
	 *  does: the timer manager ticks at most once a frame number. */
	void Wait(UWorld* World, float Seconds)
	{
		const int32 Frames = FMath::CeilToInt(Seconds * 60.0f);
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			++GFrameCounter;
			World->Tick(LEVELTICK_All, 1.0f / 60.0f);
		}
	}

	/** How many projectiles stand within 20 m of `Where` along Y, so one lane's count is not another's. */
	int32 ProjectilesInTheLane(UWorld* World, const FVector& Where)
	{
		int32 Found = 0;
		for (TActorIterator<ACataclysmProjectile> Shot(World); Shot; ++Shot)
		{
			if (IsValid(*Shot) && !Shot->bFinished && FMath::Abs(Shot->GetActorLocation().Y - Where.Y) < 20.0f * Metre)
			{
				++Found;
			}
		}
		return Found;
	}

	/** Every recall marker within 20 m of `Where` along Y. */
	TArray<ACataclysmRecallMarker*> MarkersInTheLane(UWorld* World, const FVector& Where)
	{
		TArray<ACataclysmRecallMarker*> Found;
		for (TActorIterator<ACataclysmRecallMarker> Marker(World); Marker; ++Marker)
		{
			if (IsValid(*Marker) && FMath::Abs(Marker->GetActorLocation().Y - Where.Y) < 20.0f * Metre)
			{
				Found.Add(*Marker);
			}
		}
		return Found;
	}
}

// ==========================================================================
// Cataclysm.LobbedBolas.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLobbedBolasPinsTheLandingTest,
	"Cataclysm.LobbedBolas.EveryEnemyWithinTwoAndAHalfMetresOfTheLandingIsPinned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The first test of this batch, as the coordinating session asked. Bolas lobbed at its whole 12 m along the aim lands at
 * (12, 0). Four enemies stand within 2.5 m of that point: under it, 2 m to either side, and 2 m beyond it. One stands 3.5 m
 * to the side. Every one of the four is pinned and the fifth is not. THE PATH TO EACH TARGET, traced before relying on
 * it: `ACataclysmProjectile::Finish` strikes every enemy in its blast radius when a shot that does not pierce stops;
 * a landed blow that carries damage asks `LayWhatALandedShotCarries`, then `LayTheLandedBlowsHolds`, which pins.
 *
 * A LOB CAN STOP ON THE ENEMY UNDER ITS LANDING a little short of it, as its last low stretch reaches that enemy's body,
 * and then its blast is centred there. Each enemy kept within 2.5 m is at most 2.3 m from (11.6, 0), so the test holds
 * either way. CONTROL, no row: the same skill flies flat, stops on the enemy on its line, and its one metre blast
 * pins only that enemy, not the two 2 m beside it.
 */
bool FCataclysmLobbedBolasPinsTheLandingTest::RunTest(const FString&)
{
	using namespace CataclysmBolasSpiritsEchoTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// THE ROW.
	{
		FBody User(World, FVector::ZeroVector);
		FBody Under(World, FVector(12.0f * Metre, 0.0f, 0.0f));
		FBody Left(World, FVector(12.0f * Metre, -2.0f * Metre, 0.0f));
		FBody Right(World, FVector(12.0f * Metre, 2.0f * Metre, 0.0f));
		FBody Beyond(World, FVector(14.0f * Metre, 0.0f, 0.0f));
		FBody Outside(World, FVector(12.0f * Metre, 3.5f * Metre, 0.0f));
		User.Carry(UCataclysmShapeParamRows::ProjectileLobbedRadiusMetresStat, 2.5f, BolasRowTags);
		UCataclysmProjectileSkill* Bolas = User.Grant<UCataclysmProjectileSkill>(BolasCell, BolasTags, TEXT("Bolas"));
		if (!TestTrue(TEXT("set-up: Bolas is used with the row"), User.Use(Bolas)))
		{
			return false;
		}
		ACataclysmProjectile* Shot = Bolas->InFlight;
		if (!TestNotNull(TEXT("set-up: a shot is in the air"), Shot))
		{
			return false;
		}
		TestTrue(TEXT("the shot is lobbed: it has a flight time and an apex"),
				 Shot->FlightSeconds > 0.0f && Shot->ApexHeightCm > 0.0f);
		TestEqual(TEXT("and its blast is the row's 2.5 m"), Shot->RadiusCm, 250.0f, 1.0f);
		FlyOut(Shot);
		TestTrue(TEXT("set-up: the shot has landed"), Shot->bFinished);
		AddInfo(FString::Printf(TEXT("the lob ended at (%.0f, %.0f, %.0f)"), Shot->GetActorLocation().X,
								Shot->GetActorLocation().Y, Shot->GetActorLocation().Z));

		TestTrue(TEXT("THE ENEMY UNDER THE LANDING IS PINNED"), UCataclysmSkillEffects::IsPinned(Under.Actor));
		TestTrue(TEXT("THE ENEMY 2 M TO ONE SIDE IS PINNED"), UCataclysmSkillEffects::IsPinned(Left.Actor));
		TestTrue(TEXT("THE ENEMY 2 M TO THE OTHER SIDE IS PINNED"), UCataclysmSkillEffects::IsPinned(Right.Actor));
		TestTrue(TEXT("THE ENEMY 2 M BEYOND THE LANDING IS PINNED"), UCataclysmSkillEffects::IsPinned(Beyond.Actor));
		TestFalse(TEXT("control: the enemy 3.5 m to the side is not"), UCataclysmSkillEffects::IsPinned(Outside.Actor));
	}

	// CONTROL: NO ROW.
	{
		const FVector Start(0.0f, LaneApart, 0.0f);
		FBody User(World, Start);
		FBody OnTheLine(World, Start + FVector(6.0f * Metre, 0.0f, 0.0f));
		FBody Left(World, Start + FVector(6.0f * Metre, -2.0f * Metre, 0.0f));
		FBody Right(World, Start + FVector(6.0f * Metre, 2.0f * Metre, 0.0f));
		UCataclysmProjectileSkill* Bolas = User.Grant<UCataclysmProjectileSkill>(BolasCell, BolasTags, TEXT("Bolas"));
		if (!TestTrue(TEXT("set-up: the control's Bolas is used"), User.Use(Bolas)))
		{
			return false;
		}
		ACataclysmProjectile* Shot = Bolas->InFlight;
		if (!TestNotNull(TEXT("set-up: the control's shot is in the air"), Shot))
		{
			return false;
		}
		TestEqual(TEXT("control: without the row the shot is not lobbed"), Shot->FlightSeconds, 0.0f, 0.0001f);
		FlyOut(Shot);
		TestTrue(TEXT("control: the enemy on the line is pinned"), UCataclysmSkillEffects::IsPinned(OnTheLine.Actor));
		TestFalse(TEXT("control: the enemy 2 m to one side is not"), UCataclysmSkillEffects::IsPinned(Left.Actor));
		TestFalse(TEXT("control: nor the one 2 m to the other side"), UCataclysmSkillEffects::IsPinned(Right.Actor));
	}
	return true;
}

// ==========================================================================
// Cataclysm.SpiritRing.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSpiritRingIsLoosedAtOnceTest,
	"Cataclysm.SpiritRing.TheWholeRackIsLoosedAtOnceEvenlyRoundTheCircle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row and no enemy, one use of Restless Spirits puts all six spirits in the air at once, the first along the
 * aim and each 60 degrees from the next, and each flies straight out its whole 12 m (ruled YES 2026-12-12: they do not
 * seek). CONTROL, no row, with an enemy for the rack to throw at: the rack's first spirit goes at once
 * (`BeginEmptyingTheRack`) and the rest follow at its interval.
 */
bool FCataclysmSpiritRingIsLoosedAtOnceTest::RunTest(const FString&)
{
	using namespace CataclysmBolasSpiritsEchoTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// THE ROW.
	{
		FBody User(World, FVector::ZeroVector);
		User.Carry(UCataclysmProjectileSkill::ProjectileRingAtOnceStat, 1.0f, SpiritsRowTags);
		UCataclysmProjectileSkill* Spirits = User.Grant<UCataclysmProjectileSkill>(
			SpiritsCell, SpiritsTags, TEXT("Restless Spirits"), SpiritsDamagePercent);
		if (!TestTrue(TEXT("set-up: Restless Spirits is used with the row"), User.Use(Spirits)))
		{
			return false;
		}
		TestEqual(TEXT("ALL SIX SPIRITS ARE IN THE AIR AT ONCE"), ProjectilesInTheLane(World, FVector::ZeroVector), 6);
		TestEqual(TEXT("and the use lists six"), Spirits->FiredThisUse.Num(), 6);

		TArray<float> Bearings;
		for (ACataclysmProjectile* Shot : Spirits->FiredThisUse)
		{
			if (!Shot)
			{
				continue;
			}
			FlyOut(Shot);
			const FVector Flown = Shot->FurthestReached - Shot->StartedAt;
			TestEqual(TEXT("each flies straight out its whole 12 m"),
					  static_cast<float>(FVector(Flown.X, Flown.Y, 0.0f).Size()), 12.0f * Metre, 0.25f * Metre);
			float Degrees = FMath::RadiansToDegrees(FMath::Atan2(Flown.Y, Flown.X));
			Bearings.Add(Degrees < -0.5f ? Degrees + 360.0f : Degrees);
		}
		Bearings.Sort();
		if (TestEqual(TEXT("set-up: six bearings were read"), Bearings.Num(), 6))
		{
			TestEqual(TEXT("THE FIRST FLIES ALONG THE AIM"), Bearings[0], 0.0f, 1.0f);
			for (int32 Index = 1; Index < Bearings.Num(); ++Index)
			{
				TestEqual(FString::Printf(TEXT("AND SPIRIT %d IS 60 DEGREES ROUND FROM THE ONE BEFORE"), Index + 1),
						  Bearings[Index] - Bearings[Index - 1], 60.0f, 1.0f);
			}
		}
	}

	// CONTROL: NO ROW.
	{
		const FVector Start(0.0f, LaneApart, 0.0f);
		FBody User(World, Start);
		FBody Enemy(World, Start + FVector(6.0f * Metre, 0.0f, 0.0f));
		UCataclysmProjectileSkill* Spirits = User.Grant<UCataclysmProjectileSkill>(
			SpiritsCell, SpiritsTags, TEXT("Restless Spirits"), SpiritsDamagePercent);
		if (!TestTrue(TEXT("set-up: the control's Restless Spirits is used"), User.Use(Spirits)))
		{
			return false;
		}
		TestEqual(TEXT("control: without the row the rack throws one spirit at once and holds the rest for its interval"),
				  ProjectilesInTheLane(World, Start), 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSpiritRingStrikesRoundTheCircleTest,
	"Cataclysm.SpiritRing.AnEnemyInEachOfTheSixDirectionsIsStruck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Six enemies 6 m out, one on each of the ring's bearings. With the row, one use strikes every one of them: a nova, as
 * the pool line's "Rack becomes a nova" says. CONTROL: an enemy 6 m out between two bearings, at 30 degrees, is struck by
 * none of them, so the strikes are the ring's straight flights and not a blast round the user.
 */
bool FCataclysmSpiritRingStrikesRoundTheCircleTest::RunTest(const FString&)
{
	using namespace CataclysmBolasSpiritsEchoTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	TArray<TUniquePtr<FBody>> Enemies;
	for (int32 Index = 0; Index < 6; ++Index)
	{
		const float Radians = FMath::DegreesToRadians(60.0f * Index);
		Enemies.Add(MakeUnique<FBody>(World, FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0f) * 6.0f * Metre));
	}
	const float Between = FMath::DegreesToRadians(30.0f);
	FBody Gap(World, FVector(FMath::Cos(Between), FMath::Sin(Between), 0.0f) * 6.0f * Metre);

	User.Carry(UCataclysmProjectileSkill::ProjectileRingAtOnceStat, 1.0f, SpiritsRowTags);
	UCataclysmProjectileSkill* Spirits = User.Grant<UCataclysmProjectileSkill>(
		SpiritsCell, SpiritsTags, TEXT("Restless Spirits"), SpiritsDamagePercent);
	if (!TestTrue(TEXT("set-up: Restless Spirits is used with the row"), User.Use(Spirits)))
	{
		return false;
	}
	const TArray<TObjectPtr<ACataclysmProjectile>> Fired = Spirits->FiredThisUse;
	for (ACataclysmProjectile* Shot : Fired)
	{
		FlyOut(Shot);
	}
	for (int32 Index = 0; Index < Enemies.Num(); ++Index)
	{
		TestTrue(FString::Printf(TEXT("THE ENEMY AT %d DEGREES IS STRUCK"), 60 * Index), Enemies[Index]->Lost() > 0.0f);
	}
	TestEqual(TEXT("control: the enemy between two bearings is struck by none"), Gap.Lost(), 0.0f, 0.01f);
	return true;
}

// ==========================================================================
// Cataclysm.EchoAtAim.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEchoMarksTheAimTest,
	"Cataclysm.EchoAtAim.TheMarkIsPlacedAtTheAimDrawnThereAndReturnedTo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, Echo's first press leaves its mark 10 m along the aim rather than at its user's feet, a marker is drawn
 * there with its disc shown, and the second press takes its user to the mark, after which the marker is gone.
 */
bool FCataclysmEchoMarksTheAimTest::RunTest(const FString&)
{
	using namespace CataclysmBolasSpiritsEchoTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody User(World, FVector::ZeroVector);
	User.Carry(UCataclysmMovementSkill::MovementMarkAtAimMetresStat, 10.0f, EchoRowTags);
	UCataclysmMovementSkill* Echo = User.Grant<UCataclysmMovementSkill>(EchoCell, EchoTags, TEXT("Echo"));
	if (!TestTrue(TEXT("set-up: Echo's first press is used with the row"), User.Use(Echo)))
	{
		return false;
	}
	const FVector Aimed(10.0f * Metre, 0.0f, 0.0f);
	TestEqual(TEXT("THE MARK IS 10 M ALONG THE AIM, NOT AT THE USER'S FEET"),
			  static_cast<float>(FVector::Dist2D(Echo->MarkedAt, Aimed)), 0.0f, 1.0f);

	ACataclysmRecallMarker* Drawn = Echo->DrawnMark();
	if (TestNotNull(TEXT("A MARKER IS DRAWN FOR THE MARK"), Drawn))
	{
		TestEqual(TEXT("at the mark"), static_cast<float>(FVector::Dist2D(Drawn->GetActorLocation(), Aimed)), 0.0f,
				  1.0f);
		TestTrue(TEXT("with its disc shown and a mesh on it"),
				 Drawn->Disc && Drawn->Disc->IsVisible() && Drawn->Disc->GetStaticMesh() != nullptr);
		TestEqual(TEXT("and it is the one marker in the lane"), MarkersInTheLane(World, FVector::ZeroVector).Num(), 1);
	}

	if (!TestTrue(TEXT("set-up: Echo's second press is used"), User.Use(Echo)))
	{
		return false;
	}
	Wait(World, 0.5f);
	TestEqual(TEXT("THE RETURN TAKES THE USER TO THE AIMED MARK"),
			  static_cast<float>(FVector::Dist2D(User.Actor->GetActorLocation(), Aimed)), 0.0f, 5.0f);
	TestNull(TEXT("AND THE MARKER IS GONE WITH THE MARK"), Echo->DrawnMark());
	TestEqual(TEXT("and none is left standing in the lane"), MarkersInTheLane(World, FVector::ZeroVector).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEchoMarkIsDrawnWithoutTheRowTest,
	"Cataclysm.EchoAtAim.WithoutTheRowTheMarkIsAtTheFeetAndStillDrawn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL for the aimed mark, and the ruling that the mark is drawn with or without the row (2026-12-12). With no row,
 * Echo's mark is where its user stands, and a marker is drawn there. It lasts the mark's 8 second window: still there at
 * 7.5 seconds and gone at 8.5.
 */
bool FCataclysmEchoMarkIsDrawnWithoutTheRowTest::RunTest(const FString&)
{
	using namespace CataclysmBolasSpiritsEchoTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody User(World, FVector::ZeroVector);
	UCataclysmMovementSkill* Echo = User.Grant<UCataclysmMovementSkill>(EchoCell, EchoTags, TEXT("Echo"));
	if (!TestTrue(TEXT("set-up: Echo's first press is used"), User.Use(Echo)))
	{
		return false;
	}
	TestEqual(TEXT("control: without the row the mark is at the user's feet"),
			  static_cast<float>(FVector::Dist2D(Echo->MarkedAt, FVector::ZeroVector)), 0.0f, 1.0f);
	ACataclysmRecallMarker* Drawn = Echo->DrawnMark();
	if (TestNotNull(TEXT("A MARKER IS DRAWN FOR THE MARK WITHOUT THE ROW TOO"), Drawn))
	{
		TestEqual(TEXT("at the mark"),
				  static_cast<float>(FVector::Dist2D(Drawn->GetActorLocation(), FVector::ZeroVector)), 0.0f, 1.0f);
	}
	Wait(World, 7.5f);
	TestNotNull(TEXT("it is still drawn at 7.5 seconds, inside the 8 second window"), Echo->DrawnMark());
	Wait(World, 1.0f);
	TestNull(TEXT("and gone at 8.5 seconds, when the mark can no longer be returned to"), Echo->DrawnMark());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
