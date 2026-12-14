// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Batch 1 of session C's skill enchantments, ruled by the coordinating session on 2026-12-14. Each is CODE BUILT: the
 * stat is in the game and its workbook row waits, so each test gives the row by hand, scoped by the skill's three tags,
 * as the workbook's row will be.
 *
 * - DEM-SPR-S-1, Skewer: "Skewer deals 15%-25% more damage to each enemy for every enemy it has already run through".
 *   `projectile_more_damage_per_enemy_pierced` 20, counted to five enemies (the coordinating session's cap).
 * - WAR-GAX-S-5, Spinning Axe: "Your Spinning Axe turns back at your cursor instead of at the end of its 12 metre
 *   range". `projectile_lands_at_aim` 1, never nearer than 2 m (the coordinating session's floor).
 * - WAR-2HXB-U-5, Artillery Strike: "Your Artillery Strike is fired straight up and comes down 1.5 seconds later where
 *   you stood when you fired it, dealing 40% more damage". `projectile_lands_where_cast_after_seconds` 1.5 and
 *   `attack_damage` more 40, with the landing drawn for the 1.5 seconds.
 * - WAR-HAM-U-3, Worldbreaker: "Your Worldbreaker no longer holds you, but its blast deals 30% less damage".
 *   `cast_delay_does_not_hold` 1 and `attack_damage` more -30.
 * - WAR-GS-S-3, Sundering Throw: "Your Sundering Throw no longer disarms you; the sword is back in your hand at once and
 *   its ground lasts 3 seconds". `throw_does_not_disarm` 1 and `persistent_area_duration` more -40.
 *
 * EVERY CASE HAS ITS OWN LANE, 60 m from the next, and a user at the lane's start facing along +X. A skill used with no
 * player controller is aimed at what `ClickedTarget` names, or along its user's facing. Each skill is its Weapon Skills
 * cell, verbatim, with its tag cell.
 */
namespace CataclysmWarEnchantC1Test
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;
	constexpr float LaneApart = 60.0f * Metre;

	constexpr const TCHAR* SkewerCell = TEXT(
		"Range=14; Radius=1.5; Pierce=99; Speed=1800; Burn=1; ForcedMovement=Pin; ForcedMovementDuration=4; "
		"OnDeath=Release");
	constexpr const TCHAR* SkewerTags = TEXT("Item.Weapon.Spear, Element.Demonic, Type.Projectile, Keyword.CC, "
											 "Keyword.DoT.Burn, Trigger.OnDeath, Type.Ranged, Slot.Special");
	constexpr const TCHAR* SkewerRowTags = TEXT("Item.Weapon.Spear, Element.Demonic, Slot.Special");
	/** The same skill as War's: a spear's special the Demonic row must not reach. */
	constexpr const TCHAR* WarSpearSpecialTags =
		TEXT("Item.Weapon.Spear, Element.War, Type.Projectile, Type.Ranged, Slot.Special");

	constexpr const TCHAR* SpinningAxeCell = TEXT("Range=12; Radius=1.5; Pierce=99; Returns=1; Speed=1800; Ailment=Bleed");
	constexpr const TCHAR* SpinningAxeTags = TEXT("Item.Weapon.Greataxe, Element.War, Type.Projectile, "
												  "Keyword.DoT.Bleed, Type.Ranged, Slot.Special");
	constexpr const TCHAR* SpinningAxeRowTags = TEXT("Item.Weapon.Greataxe, Element.War, Slot.Special");

	constexpr const TCHAR* ThrownAxeCell =
		TEXT("Range=10; Radius=1; Speed=2000; Bounces=2; Ailment=Bleed; AilmentChance=40");
	constexpr const TCHAR* ThrownAxeTags =
		TEXT("Item.Weapon.Axe, Element.War, Type.Projectile, Keyword.DoT.Bleed, Type.Ranged, Slot.Special");

	constexpr const TCHAR* ArtilleryStrikeCell = TEXT("Range=14; Radius=6; Speed=1400; Arc=0.25; Ailment=Bleed");
	constexpr const TCHAR* ArtilleryStrikeTags = TEXT("Item.Weapon.2HCrossbow, Element.War, Type.Projectile, "
													  "Type.AOE.PointBlank, Keyword.DoT.Bleed, Type.Ranged, Slot.Ultimate");
	constexpr const TCHAR* ArtilleryStrikeRowTags = TEXT("Item.Weapon.2HCrossbow, Element.War, Slot.Ultimate");

	constexpr const TCHAR* CatapultStoneCell =
		TEXT("Range=12; Radius=4; Speed=1400; Arc=0.25; ArmourRemoved=25; ArmourRemovedDuration=8");
	constexpr const TCHAR* CatapultStoneTags = TEXT("Item.Weapon.Warhammer, Element.War, Type.Projectile, "
													"Type.AOE.PointBlank, Stat.Defense.Armor, Type.Ranged, Slot.Special");

	constexpr const TCHAR* WorldbreakerCell = TEXT(
		"Range=8; Radius=8; Speed=0; CastDelay=1.5; HoldsDuringDelay=1; ForcedMovement=Knockdown; "
		"ForcedMovementDuration=3; ArmourRemoved=100; ArmourRemovedDuration=6; GroundRadius=2; GroundDuration=10; "
		"GroundPercent=10");
	constexpr const TCHAR* WorldbreakerTags = TEXT("Item.Weapon.Warhammer, Element.War, Type.AOE.PointBlank, "
												   "Type.AOE.Persistent, Keyword.CC, Stat.Defense.Armor, "
												   "Type.Projectile, Type.Ranged, Slot.Ultimate");
	constexpr const TCHAR* WorldbreakerRowTags = TEXT("Item.Weapon.Warhammer, Element.War, Slot.Ultimate");

	constexpr const TCHAR* SunderingThrowCell = TEXT(
		"Range=12; Radius=1.5; Pierce=99; Speed=1800; LandsAtAim=1; GroundRadius=2; GroundDuration=5; "
		"GroundPercent=20; GroundAilment=Bleed; DisarmsUntilRecalled=1");
	constexpr const TCHAR* SunderingThrowTags = TEXT("Item.Weapon.Greatsword, Element.War, Type.Projectile, "
													 "Type.AOE.Persistent, Keyword.DoT.Bleed, Type.Ranged, Slot.Special");
	constexpr const TCHAR* SunderingThrowRowTags = TEXT("Item.Weapon.Greatsword, Element.War, Slot.Special");

	constexpr const TCHAR* ExecutionersArcCell =
		TEXT("Radius=4; Angle=180; KillsBelowPercent=5; Stagger=1.5; StaggerAbovePercent=90");
	constexpr const TCHAR* ExecutionersArcTags = TEXT("Item.Weapon.Greatsword, Element.War, Type.AOE.PointBlank, "
													  "Type.Strike, Type.Melee, Keyword.CC, Keyword.Stagger, Slot.Heavy");

	/** One stat line of a row: which stat, its bucket, how much, the tag cell that scopes it, and the stat's base. */
	struct FLine
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
		ECataclysmStatBucket Bucket = ECataclysmStatBucket::Flat;
		float Base = 0.0f;
	};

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

		/** Replace the stat lines with these, as a row's, each scoped by its tag cell. */
		void Carry(const TArray<FLine>& Lines) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const FLine& Line : Lines)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = Line.Bucket;
				Row.Source = ECataclysmModifierSource::Enchantment;
				Row.Value = Line.Value;
				Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Line.Tags);
				FCataclysmStatInputs& Stat = Inputs.FindOrAdd(FName(Line.Stat));
				Stat.Base = Line.Base;
				Stat.Modifiers.Add(Row);
			}
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		/** A skill of class `T` in `Slot`, given this cell, these tags and this name, or null. */
		template <typename T>
		T* Grant(ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name) const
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
				Granted->DamagePercentOverride = 100.0f;
				// AN ULTIMATE COSTS 50 FERVOUR (`game/Data/SkillSlots.csv`), which this body has none of; the cost is not
				// what these tests are about.
				Granted->FervourCostOverride = 0.0f;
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

	/** A point to aim at that nothing strikes: an actor with no collision. */
	AActor* MarkAt(UWorld* World, const FVector& Where)
	{
		AActor* Mark = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
		check(Mark);
		USceneComponent* Root = NewObject<USceneComponent>(Mark);
		Mark->SetRootComponent(Root);
		Root->RegisterComponent();
		Mark->SetActorLocation(Where);
		return Mark;
	}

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

	/** Tick the whole world for `Seconds` at 60 a second, `GFrameCounter` first, as `CataclysmThrowAndReturnTests.cpp` does. */
	void Wait(UWorld* World, float Seconds)
	{
		const int32 Frames = FMath::CeilToInt(Seconds * 60.0f);
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			++GFrameCounter;
			World->Tick(LEVELTICK_All, 1.0f / 60.0f);
		}
	}

	/** Tick the world a frame at a time, up to `Seconds`, until `Struck` has lost health. Its loss, or nought. */
	float WaitUntilStruck(UWorld* World, const FBody& Struck, UCataclysmProjectileSkill* Skill, float Seconds)
	{
		const int32 Frames = FMath::CeilToInt(Seconds * 60.0f);
		for (int32 Frame = 0; Frame < Frames && Struck.Lost() <= 0.0f; ++Frame)
		{
			++GFrameCounter;
			World->Tick(LEVELTICK_All, 1.0f / 60.0f);
			// A SHOT THE RELEASE PUT IN THE AIR IS FLOWN OUT HERE, whether or not it ticks itself.
			if (Skill && Skill->InFlight)
			{
				FlyOut(Skill->InFlight);
			}
		}
		return Struck.Lost();
	}

	/** The ground zones standing within `WithinCm` of `Where`. */
	int32 ZonesNear(UWorld* World, const FVector& Where, float WithinCm)
	{
		int32 Found = 0;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && !It->IsActorBeingDestroyed()
				&& FVector::Dist2D(It->GetActorLocation(), Where) <= WithinCm)
			{
				++Found;
			}
		}
		return Found;
	}
}

// ==========================================================================
// Skewer (DEM-SPR-S-1)
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkewerMorePerEnemyTest,
	"Cataclysm.WarEnchantC1.SkewerDealsMoreToEachEnemyForEveryEnemyAlreadyRunThrough",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Four enemies in a line, 2 m apart. With the row at 20 the second takes 1.2 times the first hit, the third 1.4, the
 * fourth 1.6: the count ADDS (judgement A). THE CONTROLS: with no row the four hits are equal, and the same skill tagged
 * as War's spear special, carrying the same Demonic row, also deals four equal hits, so the row's scope is the skill's.
 */
bool FCataclysmSkewerMorePerEnemyTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC1Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const TArray<FLine> Row = {{UCataclysmProjectileSkill::ProjectileMoreDamagePerEnemyPiercedStat, 20.0f, SkewerRowTags}};
	const auto ThrowDownALine = [&](float LaneY, const TCHAR* Tags, bool bCarries, TArray<float>& Hits) -> bool
	{
		FBody User(World, FVector(0.0f, LaneY, 0.0f));
		TArray<TUniquePtr<FBody>> Line;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Line.Add(MakeUnique<FBody>(World, FVector((3.0f + 2.0f * Index) * Metre, LaneY, 0.0f)));
		}
		if (bCarries)
		{
			User.Carry(Row);
		}
		UCataclysmProjectileSkill* Skewer =
			User.Grant<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Special, SkewerCell, Tags, TEXT("Skewer"));
		if (!User.Use(Skewer) || !Skewer->InFlight)
		{
			return false;
		}
		FlyOut(Skewer->InFlight);
		for (const TUniquePtr<FBody>& One : Line)
		{
			Hits.Add(One->Lost());
		}
		return true;
	};

	TArray<float> WithRow;
	TArray<float> NoRow;
	TArray<float> OutOfScope;
	if (!TestTrue(TEXT("set-up: Skewer was thrown in each lane"),
				  ThrowDownALine(0.0f, SkewerTags, true, WithRow) && ThrowDownALine(LaneApart, SkewerTags, false, NoRow)
				  && ThrowDownALine(2.0f * LaneApart, WarSpearSpecialTags, true, OutOfScope)))
	{
		return false;
	}
	if (!TestTrue(TEXT("set-up: every enemy in every lane was struck"),
				  WithRow[0] > 0.0f && NoRow[0] > 0.0f && OutOfScope[0] > 0.0f && WithRow[3] > 0.0f && NoRow[3] > 0.0f
				  && OutOfScope[3] > 0.0f))
	{
		return false;
	}

	for (int32 Index = 1; Index < 4; ++Index)
	{
		const float Expected = 1.0f + 0.2f * Index;
		TestEqual(*FString::Printf(TEXT("WITH THE ROW, enemy %d takes %.1f times the first hit"), Index + 1, Expected),
				  WithRow[Index] / WithRow[0], Expected, 0.01f);
		TestEqual(*FString::Printf(TEXT("control: with no row, enemy %d takes the first hit"), Index + 1),
				  NoRow[Index] / NoRow[0], 1.0f, 0.01f);
		TestEqual(*FString::Printf(TEXT("control: War's spear special carrying the Demonic row: enemy %d takes the first hit"),
								   Index + 1),
				  OutOfScope[Index] / OutOfScope[0], 1.0f, 0.01f);
	}
	TestEqual(TEXT("and the first hit is the plain one: the row adds nothing before an enemy is run through"),
			  WithRow[0], NoRow[0], 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkewerCountsFiveTest,
	"Cataclysm.WarEnchantC1.SkewerCountsAtMostFiveEnemiesAlreadyRunThrough",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Seven enemies in a line, 1.5 m apart. The coordinating session's cap, 2026-12-14: five enemies already run through
 * are counted at most, so at 20% the sixth and the seventh both take twice the first hit.
 */
bool FCataclysmSkewerCountsFiveTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC1Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	TArray<TUniquePtr<FBody>> Line;
	for (int32 Index = 0; Index < 7; ++Index)
	{
		Line.Add(MakeUnique<FBody>(World, FVector((2.0f + 1.5f * Index) * Metre, 0.0f, 0.0f)));
	}
	User.Carry({{UCataclysmProjectileSkill::ProjectileMoreDamagePerEnemyPiercedStat, 20.0f, SkewerRowTags}});
	UCataclysmProjectileSkill* Skewer =
		User.Grant<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Special, SkewerCell, SkewerTags, TEXT("Skewer"));
	if (!TestTrue(TEXT("set-up: Skewer was thrown"), User.Use(Skewer)) || !TestNotNull(TEXT("a shot"), Skewer->InFlight.Get()))
	{
		return false;
	}
	FlyOut(Skewer->InFlight);
	const float First = Line[0]->Lost();
	if (!TestTrue(TEXT("set-up: the first and the seventh were struck"), First > 0.0f && Line[6]->Lost() > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the fifth takes 1.8 times the first hit, four counted"), Line[4]->Lost() / First, 1.8f, 0.01f);
	TestEqual(TEXT("the sixth takes 2.0 times, five counted"), Line[5]->Lost() / First, 2.0f, 0.01f);
	TestEqual(TEXT("THE SEVENTH TAKES THE SAME AS THE SIXTH: no more than five are counted"),
			  Line[6]->Lost() / First, 2.0f, 0.01f);
	return true;
}

// ==========================================================================
// Spinning Axe (WAR-GAX-S-5)
// ==========================================================================

namespace CataclysmWarEnchantC1Test
{
	/** How far from its thrower a returning shot got before it finished, in centimetres. */
	float FurthestOut(const FBody& User, UCataclysmProjectileSkill* Skill, bool& bTurnedBack)
	{
		float Furthest = 0.0f;
		bTurnedBack = false;
		if (!Skill || !Skill->InFlight)
		{
			return 0.0f;
		}
		FlyOut(Skill->InFlight, [&](ACataclysmProjectile& Shot)
		{
			Furthest = FMath::Max(Furthest, FVector::Dist2D(Shot.GetActorLocation(), User.Actor->GetActorLocation()));
			bTurnedBack = bTurnedBack || Shot.bReturning;
		});
		return Furthest;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSpinningAxeTurnsAtTheCursorTest,
	"Cataclysm.WarEnchantC1.SpinningAxeTurnsBackAtTheCursor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Aimed at a point 5 m out, Spinning Axe with the row turns back there: it gets about 5 m from its thrower, strikes an
 * enemy at 3 m and not one at 8 m. THE CONTROLS: without the row it flies its whole 12 m and strikes the enemy at 8 m;
 * and Thrown Axe, carrying the same Greataxe row and aimed at 5 m, still flies its own whole 10 m.
 */
bool FCataclysmSpinningAxeTurnsAtTheCursorTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC1Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const TArray<FLine> Row = {{UCataclysmProjectileSkill::ProjectileLandsAtAimStat, 1.0f, SpinningAxeRowTags}};

	FBody User(World, FVector::ZeroVector);
	FBody Near(World, FVector(3.0f * Metre, 0.0f, 0.0f));
	FBody Far(World, FVector(8.0f * Metre, 0.0f, 0.0f));
	User.Carry(Row);
	UCataclysmProjectileSkill* Axe = User.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Special, SpinningAxeCell, SpinningAxeTags, TEXT("Spinning Axe"));
	if (!TestNotNull(TEXT("set-up: Spinning Axe"), Axe))
	{
		return false;
	}
	Axe->ClickedTarget = MarkAt(World, FVector(5.0f * Metre, 0.0f, 0.0f));

	FBody Plain(World, FVector(0.0f, LaneApart, 0.0f));
	FBody PlainFar(World, FVector(8.0f * Metre, LaneApart, 0.0f));
	UCataclysmProjectileSkill* PlainAxe = Plain.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Special, SpinningAxeCell, SpinningAxeTags, TEXT("Spinning Axe"));
	if (!TestNotNull(TEXT("set-up: Spinning Axe with no row"), PlainAxe))
	{
		return false;
	}
	PlainAxe->ClickedTarget = MarkAt(World, FVector(5.0f * Metre, LaneApart, 0.0f));

	FBody Other(World, FVector(0.0f, 2.0f * LaneApart, 0.0f));
	Other.Carry(Row);
	UCataclysmProjectileSkill* ThrownAxe = Other.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Special, ThrownAxeCell, ThrownAxeTags, TEXT("Thrown Axe"));
	if (!TestNotNull(TEXT("set-up: Thrown Axe"), ThrownAxe))
	{
		return false;
	}
	ThrownAxe->ClickedTarget = MarkAt(World, FVector(5.0f * Metre, 2.0f * LaneApart, 0.0f));

	if (!TestTrue(TEXT("set-up: all three were thrown"), User.Use(Axe) && Plain.Use(PlainAxe) && Other.Use(ThrownAxe)))
	{
		return false;
	}
	bool bTurned = false;
	const float WithRow = FurthestOut(User, Axe, bTurned);
	bool bPlainTurned = false;
	const float NoRow = FurthestOut(Plain, PlainAxe, bPlainTurned);
	bool bThrownTurned = false;
	const float Neighbour = FurthestOut(Other, ThrownAxe, bThrownTurned);

	TestTrue(*FString::Printf(TEXT("WITH THE ROW IT TURNED BACK AT THE CURSOR, 5 m out: furthest %.0f cm"), WithRow),
			 bTurned && WithRow > 4.5f * Metre && WithRow < 5.5f * Metre);
	TestTrue(TEXT("and struck the enemy at 3 m"), Near.Lost() > 0.0f);
	TestEqual(TEXT("and not the one at 8 m"), Far.Lost(), 0.0f);
	TestTrue(*FString::Printf(TEXT("control: with no row it flew its whole 12 m: furthest %.0f cm"), NoRow),
			 bPlainTurned && NoRow > 11.5f * Metre);
	TestTrue(TEXT("control: and struck the enemy at 8 m"), PlainFar.Lost() > 0.0f);
	TestTrue(*FString::Printf(TEXT("control: Thrown Axe carrying the Greataxe row flew its own 10 m: furthest %.0f cm"),
							  Neighbour),
			 Neighbour > 9.5f * Metre);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSpinningAxeTwoMetreFloorTest,
	"Cataclysm.WarEnchantC1.SpinningAxeNeverTurnsBackNearerThanTwoMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's floor, 2026-12-14: aimed 1 m out, Spinning Axe with the row still flies 2 m before it
 * turns back, so it never turns back on the spot. AND AIMED AT THE THROWER'S OWN FEET, in a second lane, it flies 2 m
 * along the facing, not its whole 12 m (ruled the same day). A user with no cursor and nothing clicked aims at its own
 * place (`AimPoint`).
 */
bool FCataclysmSpinningAxeTwoMetreFloorTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC1Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody User(World, FVector::ZeroVector);
	User.Carry({{UCataclysmProjectileSkill::ProjectileLandsAtAimStat, 1.0f, SpinningAxeRowTags}});
	UCataclysmProjectileSkill* Axe = User.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Special, SpinningAxeCell, SpinningAxeTags, TEXT("Spinning Axe"));
	if (!TestNotNull(TEXT("set-up: Spinning Axe"), Axe))
	{
		return false;
	}
	Axe->ClickedTarget = MarkAt(World, FVector(1.0f * Metre, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: it was thrown"), User.Use(Axe)))
	{
		return false;
	}
	bool bTurned = false;
	const float Furthest = FurthestOut(User, Axe, bTurned);
	TestTrue(*FString::Printf(TEXT("AIMED 1 m OUT, IT FLEW 2 m BEFORE TURNING BACK: furthest %.0f cm"), Furthest),
			 bTurned && Furthest > 1.8f * Metre && Furthest < 2.5f * Metre);

	FBody AtFeet(World, FVector(0.0f, CataclysmWarEnchantC1Test::LaneApart, 0.0f));
	AtFeet.Carry({{UCataclysmProjectileSkill::ProjectileLandsAtAimStat, 1.0f, SpinningAxeRowTags}});
	UCataclysmProjectileSkill* FeetAxe = AtFeet.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Special, SpinningAxeCell, SpinningAxeTags, TEXT("Spinning Axe"));
	if (!TestTrue(TEXT("set-up: the second Spinning Axe, aimed at its thrower's feet, was thrown"), AtFeet.Use(FeetAxe)))
	{
		return false;
	}
	bool bFeetTurned = false;
	const float FromFeet = FurthestOut(AtFeet, FeetAxe, bFeetTurned);
	TestTrue(*FString::Printf(TEXT("AIMED AT THE THROWER'S FEET, IT FLEW 2 m, NOT 12: furthest %.0f cm"), FromFeet),
			 bFeetTurned && FromFeet > 1.8f * Metre && FromFeet < 2.5f * Metre);
	return true;
}

// ==========================================================================
// Artillery Strike (WAR-2HXB-U-5)
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArtilleryStrikeFallsWhereYouStoodTest,
	"Cataclysm.WarEnchantC1.ArtilleryStrikeFallsWhereYouStoodAfterItsDelay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, Artillery Strike aimed 12 m out marks the caster's own place at the press and comes down there after the
 * 1.5 seconds, though the caster has walked 8 m away: the enemy 1 m from where the caster stood is struck, the enemy at
 * the aimed point is not, and nothing is struck before the delay ends. Nothing is drawn where it will fall (the owner,
 * 2026-12-14). THE CONTROL: Catapult Stone carrying the same row lands at its aim at once.
 */
bool FCataclysmArtilleryStrikeFallsWhereYouStoodTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC1Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const TArray<FLine> Row = {
		{UCataclysmProjectileSkill::ProjectileLandsWhereCastAfterSecondsStat, 1.5f, ArtilleryStrikeRowTags}};

	FBody User(World, FVector::ZeroVector);
	FBody Beside(World, FVector(1.0f * Metre, 0.0f, 0.0f));
	FBody AtTheAim(World, FVector(12.0f * Metre, 0.0f, 0.0f));
	User.Carry(Row);
	UCataclysmProjectileSkill* Strike = User.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate, ArtilleryStrikeCell, ArtilleryStrikeTags, TEXT("Artillery Strike"));
	if (!TestNotNull(TEXT("set-up: Artillery Strike"), Strike))
	{
		return false;
	}
	Strike->ClickedTarget = AtTheAim.Actor;
	const FVector StoodAt = User.Actor->GetActorLocation();
	if (!TestTrue(TEXT("set-up: it was used"), User.Use(Strike)))
	{
		return false;
	}

	TestTrue(*FString::Printf(TEXT("IT MARKED WHERE THE CASTER STOOD, not the aim: %.0f cm from there"),
							  FVector::Dist2D(Strike->MarkedPoint, StoodAt)),
			 FVector::Dist2D(Strike->MarkedPoint, StoodAt) < 1.0f);

	// THE CASTER WALKS AWAY, as the sentence's "lead enemies into it" means: the shell still falls where they stood.
	User.Actor->SetActorLocation(FVector(0.0f, -8.0f * Metre, 0.0f));
	Wait(World, 1.2f);
	TestEqual(TEXT("nothing is struck before the delay ends: the enemy beside where the caster stood"), Beside.Lost(), 0.0f);
	TestEqual(TEXT("nor the enemy at the aim"), AtTheAim.Lost(), 0.0f);

	const float Struck = WaitUntilStruck(World, Beside, Strike, 1.0f);
	TestTrue(TEXT("AFTER THE DELAY IT CAME DOWN WHERE THE CASTER STOOD: the enemy 1 m from there was struck"), Struck > 0.0f);
	TestEqual(TEXT("and the enemy at the aimed point was not"), AtTheAim.Lost(), 0.0f);

	// THE CONTROL: Catapult Stone carrying the Artillery Strike row lands at its aim at once.
	FBody Other(World, FVector(0.0f, LaneApart, 0.0f));
	FBody ItsAim(World, FVector(10.0f * Metre, LaneApart, 0.0f));
	Other.Carry(Row);
	UCataclysmProjectileSkill* Stone = Other.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Special, CatapultStoneCell, CatapultStoneTags, TEXT("Catapult Stone"));
	if (!TestNotNull(TEXT("set-up: Catapult Stone"), Stone))
	{
		return false;
	}
	Stone->ClickedTarget = ItsAim.Actor;
	if (!TestTrue(TEXT("set-up: Catapult Stone was thrown"), Other.Use(Stone)))
	{
		return false;
	}
	FlyOut(Stone->InFlight);
	TestTrue(TEXT("control: Catapult Stone with the row landed at its aim at once"), ItsAim.Lost() > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArtilleryStrikeSeenComingDownTest,
	"Cataclysm.WarEnchantC1.ArtilleryStrikeFiredStraightUpIsSeenComingDown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, the shot fired straight up is seen coming down: a shot only seen, pointing along its fall, starts 0.75
 * seconds before the strike resolves, 15 m above the marked point and from the side the caster walked to, and lands on
 * the point as the enemy there is struck. A USE CANCELLED WHILE IT FALLS takes it away, and strikes nothing. The owner,
 * 2026-12-14: "Artillery strike and barrage ... should show actual projectiles falling from the sky as well".
 */
bool FCataclysmArtilleryStrikeSeenComingDownTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC1Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const TArray<FLine> Row = {
		{UCataclysmProjectileSkill::ProjectileLandsWhereCastAfterSecondsStat, 1.5f, ArtilleryStrikeRowTags}};
	const auto Frame = [World]()
	{
		++GFrameCounter;
		World->Tick(LEVELTICK_All, 1.0f / 60.0f);
	};

	FBody User(World, FVector::ZeroVector);
	FBody Beside(World, FVector(1.0f * Metre, 0.0f, 0.0f));
	FBody AtTheAim(World, FVector(12.0f * Metre, 0.0f, 0.0f));
	User.Carry(Row);
	UCataclysmProjectileSkill* Strike = User.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate, ArtilleryStrikeCell, ArtilleryStrikeTags, TEXT("Artillery Strike"));
	if (!TestNotNull(TEXT("set-up: Artillery Strike"), Strike))
	{
		return false;
	}
	Strike->ClickedTarget = AtTheAim.Actor;
	if (!TestTrue(TEXT("set-up: it was used"), User.Use(Strike)))
	{
		return false;
	}
	User.Actor->SetActorLocation(FVector(0.0f, -8.0f * Metre, 0.0f));

	// FRAME BY FRAME: when the fall starts, and when the enemy beside the marked point is struck.
	// A FINISHED SHOT LINGERS ONE HUNDREDTH OF A SECOND, so where and when it landed is heard as it lands.
	int32 FallFrame = -1;
	int32 StruckFrame = -1;
	int32 LandedFrame = -1;
	int32 Index = 0;
	ACataclysmProjectile* Falling = nullptr;
	FVector FallStart = FVector::ZeroVector;
	FVector LandedAt = FVector::ZeroVector;
	bool bWasOnlySeen = false;
	bool bPointedAlong = false;
	for (; Index < 4 * 60 && (StruckFrame < 0 || LandedFrame < 0); ++Index)
	{
		Frame();
		if (FallFrame < 0 && Strike->FallingShot.IsValid())
		{
			FallFrame = Index;
			Falling = Strike->FallingShot.Get();
			FallStart = Falling->GetActorLocation();
			bWasOnlySeen = Falling->IsOnlySeen();
			bPointedAlong = Falling->PointsAlongItsFlight();
			Falling->OnFinished.AddLambda([&LandedFrame, &LandedAt, &Index](ACataclysmProjectile* Shot)
			{
				LandedFrame = Index;
				LandedAt = Shot->GetActorLocation();
			});
		}
		if (StruckFrame < 0 && Beside.Lost() > 0.0f)
		{
			StruckFrame = Index;
		}
	}
	if (!TestTrue(*FString::Printf(TEXT("set-up: a fall started (frame %d) and the enemy was struck (frame %d)"),
								   FallFrame, StruckFrame),
				  FallFrame >= 0 && StruckFrame >= 0 && Falling != nullptr))
	{
		return false;
	}
	const float Between = (StruckFrame - FallFrame) / 60.0f;
	TestTrue(*FString::Printf(TEXT("IT STARTED FALLING 0.75 s BEFORE THE STRIKE: %.3f s before"), Between),
			 FMath::Abs(Between - ACataclysmProjectile::SecondsToFall) <= 3.0f / 60.0f);
	TestTrue(TEXT("it is only seen"), bWasOnlySeen);
	TestTrue(TEXT("and points along its fall"), bPointedAlong);
	// READ AFTER THE FRAME THAT MADE IT, in which it has already taken its first step: the shot is seen here up to one
	// frame's fall below its 15 m start (measured 1473 cm, 2026-12-14; a 1500 cm fall in 0.75 s less the arc's rise is
	// about 27 cm in a sixtieth). Its exact start is `Cataclysm.FallingShot.`'s, read from `FallOnto` itself.
	const float StartHeight = FallStart.Z - Strike->MarkedPoint.Z;
	TestTrue(*FString::Printf(TEXT("FROM 15 m ABOVE THE MARKED POINT, less at most one frame's fall: %.0f cm"), StartHeight),
			 StartHeight <= 1500.0f + 1.0f && StartHeight >= 1500.0f - 1500.0f / ACataclysmProjectile::SecondsToFall / 60.0f);
	TestTrue(*FString::Printf(TEXT("AND FROM THE SIDE THE CASTER WALKED TO, -Y: start Y %.0f"), FallStart.Y),
			 FallStart.Y < Strike->MarkedPoint.Y - 250.0f);
	TestTrue(*FString::Printf(TEXT("IT LANDED AS THE ENEMY WAS STRUCK: landed frame %d, struck frame %d"), LandedFrame,
							  StruckFrame),
			 LandedFrame >= 0 && FMath::Abs(LandedFrame - StruckFrame) <= 2);
	TestTrue(*FString::Printf(TEXT("ON THE MARKED POINT: %.1f cm off"), FVector::Dist2D(LandedAt, Strike->MarkedPoint)),
			 LandedFrame >= 0 && FVector::Dist2D(LandedAt, Strike->MarkedPoint) < 5.0f);
	TestEqual(TEXT("and the enemy at the aim was not struck"), AtTheAim.Lost(), 0.0f);

	// A USE CANCELLED WHILE ITS SHOT FALLS: the shot is taken away and nothing is struck.
	FBody Other(World, FVector(0.0f, LaneApart, 0.0f));
	FBody OtherBeside(World, FVector(1.0f * Metre, LaneApart, 0.0f));
	FBody OtherAim(World, FVector(12.0f * Metre, LaneApart, 0.0f));
	Other.Carry(Row);
	UCataclysmProjectileSkill* Cancelled = Other.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate, ArtilleryStrikeCell, ArtilleryStrikeTags, TEXT("Artillery Strike"));
	if (!TestNotNull(TEXT("set-up: the second Artillery Strike"), Cancelled))
	{
		return false;
	}
	Cancelled->ClickedTarget = OtherAim.Actor;
	if (!TestTrue(TEXT("set-up: the second was used"), Other.Use(Cancelled)))
	{
		return false;
	}
	for (int32 Waited = 0; Waited < 4 * 60 && !Cancelled->FallingShot.IsValid(); ++Waited)
	{
		Frame();
	}
	const TWeakObjectPtr<ACataclysmProjectile> WasFalling = Cancelled->FallingShot;
	if (!TestTrue(TEXT("set-up: its shot is falling"), WasFalling.IsValid()))
	{
		return false;
	}
	Other.AbilitySystem->CancelAbilityHandle(Cancelled->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("CANCELLED, ITS FALLING SHOT IS TAKEN AWAY"), WasFalling.IsValid());
	for (int32 After = 0; After < 60; ++After)
	{
		Frame();
	}
	TestEqual(TEXT("and nothing is struck"), OtherBeside.Lost(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArtilleryStrikeFortyMoreTest,
	"Cataclysm.WarEnchantC1.ArtilleryStrikeFallingWhereYouStoodDealsFortyPercentMore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The enchantment's two rows together: the shell that falls where the caster stood strikes an enemy there for 1.4
 * times what the plain Artillery Strike, landing at its aim, strikes an enemy there for. The 40% more is the generic
 * `attack_damage` more, scoped to Artillery Strike.
 */
bool FCataclysmArtilleryStrikeFortyMoreTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC1Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody Beside(World, FVector(1.0f * Metre, 0.0f, 0.0f));
	FBody AimedAt(World, FVector(12.0f * Metre, 0.0f, 0.0f));
	User.Carry({{UCataclysmProjectileSkill::ProjectileLandsWhereCastAfterSecondsStat, 1.5f, ArtilleryStrikeRowTags},
				{TEXT("attack_damage"), 40.0f, ArtilleryStrikeRowTags, ECataclysmStatBucket::More, 100.0f}});
	UCataclysmProjectileSkill* Strike = User.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate, ArtilleryStrikeCell, ArtilleryStrikeTags, TEXT("Artillery Strike"));

	FBody Plain(World, FVector(0.0f, LaneApart, 0.0f));
	FBody PlainAimed(World, FVector(12.0f * Metre, LaneApart, 0.0f));
	UCataclysmProjectileSkill* PlainStrike = Plain.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate, ArtilleryStrikeCell, ArtilleryStrikeTags, TEXT("Artillery Strike"));
	if (!TestTrue(TEXT("set-up: both granted"), Strike && PlainStrike))
	{
		return false;
	}
	Strike->ClickedTarget = AimedAt.Actor;
	PlainStrike->ClickedTarget = PlainAimed.Actor;
	if (!TestTrue(TEXT("set-up: both were used"), User.Use(Strike) && Plain.Use(PlainStrike)))
	{
		return false;
	}
	FlyOut(PlainStrike->InFlight);
	const float PlainHit = PlainAimed.Lost();
	const float FallingHit = WaitUntilStruck(World, Beside, Strike, 2.5f);
	if (!TestTrue(TEXT("set-up: both shells struck their enemy"), PlainHit > 0.0f && FallingHit > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("THE FALLING SHELL DEALS 40% MORE than the plain one"), FallingHit / PlainHit, 1.4f, 0.02f);
	return true;
}

// ==========================================================================
// Worldbreaker (WAR-HAM-U-3)
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWorldbreakerFreedTest,
	"Cataclysm.WarEnchantC1.WorldbreakerWithTheRowDoesNotHoldItsCaster",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, Worldbreaker waits out its 1.5 seconds without holding its caster: the movement gate's question
 * (`IsHoldingACast`) answers no, the use keeps no other skill waiting for its whole run, and the blast still lands at the
 * marked point when the delay ends. A death would still lose the cast: `ChannelledCastOn` still finds it. THE CONTROLS:
 * with no row the caster is held, and Worldbreaker's own cell tagged as the Warhammer's special, carrying the same
 * Ultimate row, is held too.
 */
bool FCataclysmWorldbreakerFreedTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC1Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const TArray<FLine> Row = {{UCataclysmSkillTemplate::CastDelayDoesNotHoldStat, 1.0f, WorldbreakerRowTags}};

	FBody User(World, FVector::ZeroVector);
	FBody Target(World, FVector(6.0f * Metre, 0.0f, 0.0f));
	User.Carry(Row);
	UCataclysmProjectileSkill* Freed = User.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate, WorldbreakerCell, WorldbreakerTags, TEXT("Worldbreaker"));

	FBody Plain(World, FVector(0.0f, LaneApart, 0.0f));
	FBody PlainTarget(World, FVector(6.0f * Metre, LaneApart, 0.0f));
	UCataclysmProjectileSkill* Held = Plain.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate, WorldbreakerCell, WorldbreakerTags, TEXT("Worldbreaker"));

	FBody Other(World, FVector(0.0f, 2.0f * LaneApart, 0.0f));
	FBody OtherTarget(World, FVector(6.0f * Metre, 2.0f * LaneApart, 0.0f));
	Other.Carry(Row);
	UCataclysmProjectileSkill* OutOfScope = Other.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Special, WorldbreakerCell, CatapultStoneTags, TEXT("Worldbreaker as a special"));
	if (!TestTrue(TEXT("set-up: all three granted"), Freed && Held && OutOfScope))
	{
		return false;
	}
	Freed->ClickedTarget = Target.Actor;
	Held->ClickedTarget = PlainTarget.Actor;
	OutOfScope->ClickedTarget = OtherTarget.Actor;
	if (!TestTrue(TEXT("set-up: all three were used"), User.Use(Freed) && Plain.Use(Held) && Other.Use(OutOfScope)))
	{
		return false;
	}
	if (!TestTrue(TEXT("set-up: all three are waiting out their delay"),
				  Freed->IsWaitingOutItsCastDelay() && Held->IsWaitingOutItsCastDelay()
				  && OutOfScope->IsWaitingOutItsCastDelay()))
	{
		return false;
	}

	TestFalse(TEXT("WITH THE ROW THE CASTER IS NOT HELD during the delay"), UCataclysmProjectileSkill::IsHoldingACast(User.Actor));
	TestFalse(TEXT("and the use keeps no other skill waiting for its whole run"), Freed->ItsWholeRunBlocksOtherSkills());
	TestTrue(TEXT("and a death would still lose the cast: it is still found as channelled"),
			 UCataclysmProjectileSkill::ChannelledCastOn(User.Actor) == Freed);
	TestTrue(TEXT("control: with no row the caster is held"), UCataclysmProjectileSkill::IsHoldingACast(Plain.Actor));
	TestTrue(TEXT("control: and the use keeps the others waiting for its whole run"), Held->ItsWholeRunBlocksOtherSkills());
	TestTrue(TEXT("control: the same cell tagged as the Warhammer's special, carrying the Ultimate row, is held"),
			 UCataclysmProjectileSkill::IsHoldingACast(Other.Actor));

	Wait(World, 1.7f);
	TestTrue(TEXT("AND THE FREED BLAST STILL LANDED at the marked point after the delay"), Target.Lost() > 0.0f);
	TestTrue(TEXT("control: as the held one did"), PlainTarget.Lost() > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWorldbreakerThirtyLessTest,
	"Cataclysm.WarEnchantC1.WorldbreakerWithTheRowDealsThirtyPercentLess",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The enchantment's two rows together: the freed Worldbreaker's blast strikes an enemy for 0.7 times what the plain
 * one's does. The 30% less is the generic `attack_damage` more at -30, scoped to Worldbreaker.
 */
bool FCataclysmWorldbreakerThirtyLessTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC1Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody Target(World, FVector(6.0f * Metre, 0.0f, 0.0f));
	User.Carry({{UCataclysmSkillTemplate::CastDelayDoesNotHoldStat, 1.0f, WorldbreakerRowTags},
				{TEXT("attack_damage"), -30.0f, WorldbreakerRowTags, ECataclysmStatBucket::More, 100.0f}});
	UCataclysmProjectileSkill* Freed = User.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate, WorldbreakerCell, WorldbreakerTags, TEXT("Worldbreaker"));
	FBody Plain(World, FVector(0.0f, LaneApart, 0.0f));
	FBody PlainTarget(World, FVector(6.0f * Metre, LaneApart, 0.0f));
	UCataclysmProjectileSkill* Held = Plain.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate, WorldbreakerCell, WorldbreakerTags, TEXT("Worldbreaker"));
	if (!TestTrue(TEXT("set-up: both granted"), Freed && Held))
	{
		return false;
	}
	Freed->ClickedTarget = Target.Actor;
	Held->ClickedTarget = PlainTarget.Actor;
	if (!TestTrue(TEXT("set-up: both were used"), User.Use(Freed) && Plain.Use(Held)))
	{
		return false;
	}
	// BOTH BLASTS LAND IN THE SAME FRAME, and are read in that frame, before the ground left behind deals anything more.
	const float FreedHit = WaitUntilStruck(World, Target, nullptr, 2.0f);
	const float HeldHit = PlainTarget.Lost();
	if (!TestTrue(TEXT("set-up: both blasts struck"), FreedHit > 0.0f && HeldHit > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("THE FREED BLAST DEALS 30% LESS than the held one"), FreedHit / HeldHit, 0.7f, 0.02f);
	return true;
}

// ==========================================================================
// Sundering Throw (WAR-GS-S-3)
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSunderingThrowKeepsTheSwordTest,
	"Cataclysm.WarEnchantC1.SunderingThrowLeavesTheSwordInHandAndItsGroundLastsThreeSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With both rows, Sundering Throw plants no sword, so the Greatsword's heavy, Executioner's Arc, can be used at once,
 * and the ground it leaves at the landing lasts 3 seconds: still there at 2.8, gone at 3.3. The 3 seconds are
 * `persistent_area_duration` at more -40 on its base of 100, which this measures. THE CONTROL: with no row the sword is
 * planted, Executioner's Arc is refused, and the ground is still there at 3.3 seconds.
 */
bool FCataclysmSunderingThrowKeepsTheSwordTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC1Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FVector Landing(6.0f * Metre, 0.0f, 0.0f);
	const FVector PlainLanding(6.0f * Metre, LaneApart, 0.0f);

	FBody User(World, FVector::ZeroVector);
	User.Carry({{UCataclysmProjectileSkill::ThrowDoesNotDisarmStat, 1.0f, SunderingThrowRowTags},
				{TEXT("persistent_area_duration"), -40.0f, SunderingThrowRowTags, ECataclysmStatBucket::More, 100.0f}});
	UCataclysmProjectileSkill* Throw = User.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Special, SunderingThrowCell, SunderingThrowTags, TEXT("Sundering Throw"));
	UCataclysmStrikeSkill* Arc = User.Grant<UCataclysmStrikeSkill>(
		ECataclysmAbilitySlot::Heavy, ExecutionersArcCell, ExecutionersArcTags, TEXT("Executioner's Arc"));

	FBody Plain(World, FVector(0.0f, LaneApart, 0.0f));
	UCataclysmProjectileSkill* PlainThrow = Plain.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Special, SunderingThrowCell, SunderingThrowTags, TEXT("Sundering Throw"));
	UCataclysmStrikeSkill* PlainArc = Plain.Grant<UCataclysmStrikeSkill>(
		ECataclysmAbilitySlot::Heavy, ExecutionersArcCell, ExecutionersArcTags, TEXT("Executioner's Arc"));
	if (!TestTrue(TEXT("set-up: all four granted"), Throw && Arc && PlainThrow && PlainArc))
	{
		return false;
	}
	Throw->ClickedTarget = MarkAt(World, Landing);
	PlainThrow->ClickedTarget = MarkAt(World, PlainLanding);
	if (!TestTrue(TEXT("set-up: both were thrown"), User.Use(Throw) && Plain.Use(PlainThrow)))
	{
		return false;
	}
	FlyOut(Throw->InFlight);
	FlyOut(PlainThrow->InFlight);

	TestNull(TEXT("WITH THE ROWS NO SWORD IS IN THE GROUND"), ACataclysmPlantedWeapon::HeldBy(User.Actor));
	TestTrue(TEXT("control: with no row the sword is planted"), ACataclysmPlantedWeapon::HeldBy(Plain.Actor) != nullptr);
	TestTrue(TEXT("and the ground was left at the landing"), ZonesNear(World, Landing, 1.0f * Metre) > 0);
	TestTrue(TEXT("control: there too"), ZonesNear(World, PlainLanding, 1.0f * Metre) > 0);

	TestTrue(TEXT("WITH THE ROWS THE GREATSWORD'S HEAVY CAN BE USED AT ONCE"), User.Use(Arc));
	TestFalse(TEXT("control: with no row it is refused, the character fighting unarmed"), Plain.Use(PlainArc));

	Wait(World, 2.8f);
	TestTrue(TEXT("the ground is still there at 2.8 seconds"), ZonesNear(World, Landing, 1.0f * Metre) > 0);
	Wait(World, 0.5f);
	TestEqual(TEXT("AND GONE AT 3.3 SECONDS: it lasts 3, not 5"), ZonesNear(World, Landing, 1.0f * Metre), 0);
	TestTrue(TEXT("control: with no row it is still there at 3.3 seconds"),
			 ZonesNear(World, PlainLanding, 1.0f * Metre) > 0);
	return true;
}

// ==========================================================================
// Both freed skills stay out of the free casts
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFreedSkillsStayOutOfFreeCastsTest,
	"Cataclysm.WarEnchantC1.WorldbreakerAndSunderingThrowStayOutOfRepeatsAndWildMagic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's judgement, 2026-12-14: with its enchantment, each of the two still stays out of
 * `repeat_skill` and of Wild Magic. Both rules read the skill's own row (`WildMagicLeavesOut` takes a Weapon Skills row
 * and no character), which the enchantment's stat does not change; this pins that, so a later change that let the stat
 * reach the rule would fail here. Each row is read from its cell as the table gives it.
 */
bool FCataclysmFreedSkillsStayOutOfFreeCastsTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC1Test;

	const auto Row = [](const TCHAR* Name, const TCHAR* Cell, const TCHAR* Tags)
	{
		FCataclysmWeaponSkill Skill;
		Skill.Name = Name;
		Skill.Shape = ECataclysmSkillShape::Projectile;
		Skill.Params = UCataclysmSkillShapes::ParseParams(Cell);
		Skill.Tags = UCataclysmSkillShapes::TagsFromCell(Tags);
		return Skill;
	};
	const FCataclysmWeaponSkill Worldbreaker = Row(TEXT("Worldbreaker"), WorldbreakerCell, WorldbreakerTags);
	const FCataclysmWeaponSkill Sundering = Row(TEXT("Sundering Throw"), SunderingThrowCell, SunderingThrowTags);
	const FCataclysmWeaponSkill Catapult = Row(TEXT("Catapult Stone"), CatapultStoneCell, CatapultStoneTags);

	TestEqual(TEXT("Worldbreaker is left out of Wild Magic as a held cast"),
			  static_cast<int32>(UCataclysmDungeonModifierEffects::WildMagicLeavesOut(Worldbreaker)),
			  static_cast<int32>(ECataclysmWildMagicLeftOut::ChannelledOrHeld));
	TestEqual(TEXT("Sundering Throw is left out of Wild Magic as a throw that disarms"),
			  static_cast<int32>(UCataclysmDungeonModifierEffects::WildMagicLeavesOut(Sundering)),
			  static_cast<int32>(ECataclysmWildMagicLeftOut::DisarmsTheCaster));
	TestFalse(TEXT("and repeat_skill repeats neither: Worldbreaker"), UCataclysmTriggeredSkill::RepeatsFromARow(Worldbreaker));
	TestFalse(TEXT("and repeat_skill repeats neither: Sundering Throw"), UCataclysmTriggeredSkill::RepeatsFromARow(Sundering));
	TestTrue(TEXT("control: Catapult Stone, a War Warhammer projectile that neither holds nor disarms, is repeated"),
			 UCataclysmTriggeredSkill::RepeatsFromARow(Catapult));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
