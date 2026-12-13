// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The sixth batch of skill enchantments that change how a skill is delivered, accepted by the coordinating session on
 * 2026-12-13:
 *
 * - WAR-HAM-M-4, "Your Shockwave Leap ploughs along the ground instead of leaping: you charge 9 meters, striking every
 *   enemy in your path, and the shockwave goes off where you stop". `movement_ploughs`: `Cataclysm.ShockwavePlough.`.
 * - DEM-GAX-M-6, "Infernal Plunge throws the greataxe instead of you: it lands at the aimed point within 12 meters with
 *   the same slam and lava, and you stay where you are". `movement_throws_the_weapon` and `skill_range`:
 *   `Cataclysm.ThrownPlunge.`.
 * - DTH-WHP-S-6, "Your Gallows Chain is swung once around you instead of thrown: it hooks every enemy within 6 meters
 *   with 100% Cripple chance and hauls each to your feet, but its cooldown is 4 seconds". `projectile_swung_around_metres`
 *   and `skill_cooldown_seconds`: `Cataclysm.GallowsSwing.`.
 *
 * EVERY TEST HAS ITS OWN WORLD and a user at the origin facing along +X, so a skill used with no player controller is
 * aimed along +X at its whole range. Each skill is its Weapon Skills cell, verbatim, with its tag cell, so a line scoped
 * as the workbook's row is reaches it as the worn row will. Two users sharing a world stand 60 m apart along Y, beyond
 * every reach here. NO BLOW CRITS. A projectile is stepped a sixtieth of a second at a time; the world is ticked only
 * where a test waits.
 */
namespace CataclysmPloughPlungeSwingTest
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;
	constexpr float LaneApart = 60.0f * Metre;

	/** Shockwave Leap, the War Warhammer's movement, verbatim from the Weapon Skills sheet. */
	constexpr const TCHAR* ShockwaveLeapCell = TEXT("Mode=Leap; Range=9; Radius=5; Knockback=3; Effect=Stun; "
													"StunSeconds=1");
	constexpr const TCHAR* ShockwaveLeapTags = TEXT("Item.Weapon.Warhammer, Element.War, Type.AOE.PointBlank, "
													"Keyword.CC, Type.Melee, Slot.Movement");
	constexpr const TCHAR* ShockwaveLeapRowTags = TEXT("Item.Weapon.Warhammer, Element.War, Slot.Movement");

	/** Savage Leap, the War Greataxe's movement, verbatim: a leap no Shockwave Leap row reaches. */
	constexpr const TCHAR* SavageLeapCell = TEXT("Mode=Leap; Range=10; Radius=5; Ailment=Bleed; Stagger=1");
	constexpr const TCHAR* SavageLeapTags = TEXT("Item.Weapon.Greataxe, Element.War, Type.AOE.PointBlank, "
												 "Keyword.DoT.Bleed, Type.Melee, Slot.Movement");

	/** Infernal Plunge, the Demonic Greataxe's movement, verbatim. */
	constexpr const TCHAR* InfernalPlungeCell = TEXT("Mode=Leap; Range=10; Radius=5; Burn=1; GroundRadius=5; "
													 "GroundDuration=5; GroundPercent=20.0");
	constexpr const TCHAR* InfernalPlungeTags = TEXT("Item.Weapon.Greataxe, Element.Demonic, Type.AOE.PointBlank, "
													 "Keyword.DoT.Burn, Type.AOE.Persistent, Type.Melee, "
													 "Slot.Movement");
	constexpr const TCHAR* InfernalPlungeRowTags = TEXT("Item.Weapon.Greataxe, Element.Demonic, Slot.Movement");

	/** Gallows Chain, the Death Whip's special, verbatim. Its sheet cooldown is 0.9 s. */
	constexpr const TCHAR* GallowsCell = TEXT("Range=14; Radius=0.5; Pierce=0; Speed=2400; ForcedMovement=Pull; "
											  "ForcedMovementDistance=12; Effect=Cripple; EffectMagnitude=30; "
											  "EffectDuration=3");
	constexpr const TCHAR* GallowsTags = TEXT("Item.Weapon.Whip, Element.Death, Type.Projectile, Keyword.CC, "
											  "Type.Debuff, Type.Ranged, Slot.Special");
	constexpr const TCHAR* GallowsRowTags = TEXT("Item.Weapon.Whip, Element.Death, Slot.Special");
	constexpr float GallowsSheetCooldown = 0.9f;

	/** One stat line of a row: which stat, how much, the tag cell that scopes it, and its bucket. */
	struct FLine
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
		ECataclysmStatBucket Bucket = ECataclysmStatBucket::Flat;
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

		/** Where it stands now, on the ground plane. */
		FVector Where() const
		{
			return Actor->GetActorLocation();
		}

		/** Replace the stat lines with these, as a row's, each scoped by its tag cell. No base on any stat. */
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
				Stat.Base = 0.0f;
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

	/**
	 * Tick the whole world for `Seconds` at 60 a second, so its clock and its timers run. `GFrameCounter` first, for the
	 * reason `CataclysmThrowAndReturnTests.cpp`'s `Wait` gives: the timer manager ticks at most once a frame number.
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

	/** How many patches of ground `Owner` has left in `World`. */
	int32 GroundLeftBy(UWorld* World, const AActor* Owner)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Owner)
			{
				++Count;
			}
		}
		return Count;
	}

	/** The nearest patch of ground `Owner` has left to `Where` in `World`, on the ground plane, or null. */
	const ACataclysmGroundZone* GroundNearest(UWorld* World, const AActor* Owner, const FVector& Where)
	{
		const ACataclysmGroundZone* Nearest = nullptr;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Owner
				&& (!Nearest || FVector::Dist2D(It->GetActorLocation(), Where)
									< FVector::Dist2D(Nearest->GetActorLocation(), Where)))
			{
				Nearest = *It;
			}
		}
		return Nearest;
	}

	/** Infernal Plunge's row's lines: the throw, and its 20% increased range when `bRange`. */
	TArray<FLine> PlungeLines(bool bRange)
	{
		TArray<FLine> Lines = {{UCataclysmMovementSkill::MovementThrowsTheWeaponStat, 1.0f, InfernalPlungeRowTags}};
		if (bRange)
		{
			Lines.Add({TEXT("skill_range"), 20.0f, InfernalPlungeRowTags, ECataclysmStatBucket::Increased});
		}
		return Lines;
	}

	/** Gallows Chain's row's lines: the 6 m swing and the 4 s cooldown. */
	TArray<FLine> SwingLines()
	{
		return {{UCataclysmProjectileSkill::ProjectileSwungAroundMetresStat, 6.0f, GallowsRowTags},
				{UCataclysmGameplayAbility::SkillCooldownSecondsStat, 4.0f, GallowsRowTags}};
	}

	/** The tag a named Cripple grants. */
	FGameplayTag CrippleTag()
	{
		return UCataclysmSkillShapes::StatusTagFor(TEXT("Cripple"));
	}
}

// ---------------------------------------------------------------------------
// Shockwave Leap (WAR-HAM-M-4)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShockwavePloughPathTest,
	"Cataclysm.ShockwavePlough.ThePloughStrikesEveryEnemyOnItsPathAndTheShockwaveGoesOffWhereItStops",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the line, Shockwave Leap ploughs 9 m along the aim. The enemy 2 m along the line and the one 3 m along and 1 m to
 * the side, within the path's 1.5 m, are struck though no leap's landing reaches them; the one 3 m along and 2.5 m to the
 * side, beyond the path's 1.5 m and beyond the 5 m shockwave, is not. The user ends 9 m along, and the enemy 8 m along
 * and 2 m to the side, within the 5 m shockwave where it stopped, is struck and knocked away.
 */
bool FCataclysmShockwavePloughPathTest::RunTest(const FString&)
{
	using namespace CataclysmPloughPlungeSwingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody OnThePath(World, FVector(2.0f * Metre, 0.0f, 0.0f));
	FBody BesideThePath(World, FVector(3.0f * Metre, 1.0f * Metre, 0.0f));
	FBody OffThePath(World, FVector(3.0f * Metre, 2.5f * Metre, 0.0f));
	FBody AtTheStop(World, FVector(8.0f * Metre, 2.0f * Metre, 0.0f));
	User.Carry({{UCataclysmMovementSkill::MovementPloughsStat, 1.0f, ShockwaveLeapRowTags}});
	UCataclysmMovementSkill* Leap = User.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, ShockwaveLeapCell, ShockwaveLeapTags, TEXT("Shockwave Leap"));
	if (!TestTrue(TEXT("set-up: Shockwave Leap was used"), User.Use(Leap)))
	{
		return false;
	}

	TestEqual(TEXT("THE USER ENDS 9 M ALONG THE AIM"), static_cast<float>(User.Where().X), 9.0f * Metre, 5.0f);
	TestTrue(TEXT("THE ENEMY 2 M ALONG THE PATH IS STRUCK"), OnThePath.Lost() > 0.0f);
	TestTrue(TEXT("and the one 1 m beside it, within the 1.5 m path"), BesideThePath.Lost() > 0.0f);
	TestEqual(TEXT("the one 2.5 m beside it, beyond the path and the shockwave, is not"), OffThePath.Lost(), 0.0f);
	TestTrue(TEXT("THE ENEMY WITHIN 5 M OF THE STOP IS STRUCK BY THE SHOCKWAVE"), AtTheStop.Lost() > 0.0f);
	TestTrue(TEXT("and knocked away from where the user stopped"),
			 FVector::Dist2D(AtTheStop.Where(), User.Where()) > 2.5f * Metre);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShockwavePloughOnceTest,
	"Cataclysm.ShockwavePlough.AnEnemyOnThePathAndInTheShockwaveIsStruckOnceByTheShockwave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ruled 2026-12-13: an enemy both on the path and inside the shockwave is struck once, by the shockwave. The enemy 7 m
 * along the line is on the path and 2 m from the stop; the enemy 8 m along and 2 m to the side is in the shockwave and
 * off the path. Each loses one shockwave's blow: the first loses no more than half again what the second loses, where
 * a path hit on top would make it twice. The first is knocked back from the stop, as the shockwave knocks.
 */
bool FCataclysmShockwavePloughOnceTest::RunTest(const FString&)
{
	using namespace CataclysmPloughPlungeSwingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody OnBoth(World, FVector(7.0f * Metre, 0.0f, 0.0f));
	FBody ShockwaveOnly(World, FVector(8.0f * Metre, 2.0f * Metre, 0.0f));
	User.Carry({{UCataclysmMovementSkill::MovementPloughsStat, 1.0f, ShockwaveLeapRowTags}});
	UCataclysmMovementSkill* Leap = User.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, ShockwaveLeapCell, ShockwaveLeapTags, TEXT("Shockwave Leap"));
	if (!TestTrue(TEXT("set-up: Shockwave Leap was used"), User.Use(Leap))
		|| !TestTrue(TEXT("set-up: the enemy in the shockwave alone was struck"), ShockwaveOnly.Lost() > 0.0f))
	{
		return false;
	}

	TestTrue(TEXT("THE ENEMY ON THE PATH AND IN THE SHOCKWAVE IS STRUCK"), OnBoth.Lost() > 0.0f);
	TestTrue(FString::Printf(TEXT("ONCE: it lost %.1f, the enemy in the shockwave alone %.1f"), OnBoth.Lost(),
							 ShockwaveOnly.Lost()),
			 OnBoth.Lost() < 1.5f * ShockwaveOnly.Lost());
	TestTrue(TEXT("and it was knocked back from the stop, as the shockwave knocks"), OnBoth.Where().X < 6.0f * Metre);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShockwavePloughControlTest,
	"Cataclysm.ShockwavePlough.WithoutTheLineTheLeapStrikesOnlyWhereItLandsAndAnotherLeapIsNotReached",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL. Without the line, Shockwave Leap leaps 9 m: the enemy 2 m along the line is not struck, and the enemy 8 m along
 * and 2 m to the side, within the landing's 5 m, is. AND A LEAP THE LINE DOES NOT NAME: a second user carrying Shockwave
 * Leap's line uses Savage Leap, the War Greataxe's movement, and the enemy 2 m along its line is not struck either.
 */
bool FCataclysmShockwavePloughControlTest::RunTest(const FString&)
{
	using namespace CataclysmPloughPlungeSwingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody Bare(World, FVector::ZeroVector);
	FBody BareOnThePath(World, FVector(2.0f * Metre, 0.0f, 0.0f));
	FBody BareAtTheStop(World, FVector(8.0f * Metre, 2.0f * Metre, 0.0f));
	FBody Other(World, FVector(0.0f, LaneApart, 0.0f));
	FBody OtherOnThePath(World, FVector(2.0f * Metre, LaneApart, 0.0f));
	Other.Carry({{UCataclysmMovementSkill::MovementPloughsStat, 1.0f, ShockwaveLeapRowTags}});
	UCataclysmMovementSkill* Leap = Bare.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, ShockwaveLeapCell, ShockwaveLeapTags, TEXT("Shockwave Leap"));
	UCataclysmMovementSkill* Savage = Other.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, SavageLeapCell, SavageLeapTags, TEXT("Savage Leap"));
	if (!TestTrue(TEXT("set-up: Shockwave Leap was used without the line"), Bare.Use(Leap))
		|| !TestTrue(TEXT("set-up: Savage Leap was used with Shockwave Leap's line"), Other.Use(Savage)))
	{
		return false;
	}

	TestEqual(TEXT("CONTROL: THE ENEMY 2 M ALONG IS NOT STRUCK"), BareOnThePath.Lost(), 0.0f);
	TestTrue(TEXT("and the one within 5 m of the landing is"), BareAtTheStop.Lost() > 0.0f);
	TestEqual(TEXT("AND SAVAGE LEAP DOES NOT PLOUGH: the enemy 2 m along its line is not struck"),
			  OtherOnThePath.Lost(), 0.0f);
	return true;
}

// ---------------------------------------------------------------------------
// Infernal Plunge (DEM-GAX-M-6)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownPlungeLandsTest,
	"Cataclysm.ThrownPlunge.TheGreataxeLandsTwelveMetresOutWithTheSlamAndTheLavaAndTheUserStays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With both lines, Infernal Plunge throws instead of leaping. The use is over in the frame it threw and keeps no other
 * skill waiting. Nothing lies on the floor while the axe flies. The enemy 12 m along the aim, where it lands, is struck
 * and burning; the enemies 1 m and 6 m along, under its flight, are passed over. The user did not move, and the lava
 * lies where it landed, 12 m out.
 */
bool FCataclysmThrownPlungeLandsTest::RunTest(const FString&)
{
	using namespace CataclysmPloughPlungeSwingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody Close(World, FVector(1.0f * Metre, 0.0f, 0.0f));
	FBody Under(World, FVector(6.0f * Metre, 0.0f, 0.0f));
	FBody Landing(World, FVector(12.0f * Metre, 0.0f, 0.0f));
	User.Carry(PlungeLines(/*bRange=*/true));
	UCataclysmMovementSkill* Plunge = User.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, InfernalPlungeCell, InfernalPlungeTags, TEXT("Infernal Plunge"));
	if (!TestTrue(TEXT("set-up: Infernal Plunge was used"), User.Use(Plunge)))
	{
		return false;
	}
	TestFalse(TEXT("THE USE IS OVER IN THE FRAME IT THREW"), Plunge->IsActive());
	TestFalse(TEXT("and keeps no other skill waiting"), Plunge->ItsWholeRunBlocksOtherSkills());
	ACataclysmProjectile* Axe = Plunge->LastThrownWeapon.Get();
	if (!TestNotNull(TEXT("THE GREATAXE WAS THROWN"), Axe))
	{
		return false;
	}
	TestTrue(TEXT("and strikes only where it lands"), Axe->bStrikesOnlyWhereItLands);
	TestEqual(TEXT("no lava lies while it flies"), GroundLeftBy(World, User.Actor), 0);
	FlyOut(Axe);

	TestEqual(TEXT("THE USER DID NOT MOVE"), static_cast<float>(User.Where().Size2D()), 0.0f, 1.0f);
	TestTrue(TEXT("THE ENEMY 12 M OUT, WHERE IT LANDS, IS STRUCK"), Landing.Lost() > 0.0f);
	TestTrue(TEXT("and burning"), UCataclysmSkillEffects::HasTag(Landing.Actor, UCataclysmSkillEffects::BurnTag()));
	TestEqual(TEXT("THE ENEMY 1 M OUT, UNDER THE THROW AS IT LEAVES, IS PASSED OVER"), Close.Lost(), 0.0f);
	TestEqual(TEXT("and the one 6 m out, under its flight"), Under.Lost(), 0.0f);
	const ACataclysmGroundZone* Lava = GroundNearest(World, User.Actor, FVector(12.0f * Metre, 0.0f, 0.0f));
	if (TestNotNull(TEXT("THE LAVA LIES WHERE IT LANDED"), Lava))
	{
		TestEqual(TEXT("12 m out"), static_cast<float>(FVector::Dist2D(Lava->GetActorLocation(),
																		FVector(12.0f * Metre, 0.0f, 0.0f))),
				  0.0f, 0.5f * Metre);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownPlungeRangeTest,
	"Cataclysm.ThrownPlunge.TheRangeLineCarriesItFromTenMetresToTwelve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two users throw, one with the 20% increased range and one without. The enemy 16 m along each aim is 4 m from a landing
 * 12 m out and 6 m from one 10 m out, so it is struck by the slam of the first user's axe alone.
 */
bool FCataclysmThrownPlungeRangeTest::RunTest(const FString&)
{
	using namespace CataclysmPloughPlungeSwingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody Ranged(World, FVector::ZeroVector);
	FBody RangedFar(World, FVector(16.0f * Metre, 0.0f, 0.0f));
	FBody Plain(World, FVector(0.0f, LaneApart, 0.0f));
	FBody PlainFar(World, FVector(16.0f * Metre, LaneApart, 0.0f));
	Ranged.Carry(PlungeLines(/*bRange=*/true));
	Plain.Carry(PlungeLines(/*bRange=*/false));
	for (FBody* User : {&Ranged, &Plain})
	{
		UCataclysmMovementSkill* Plunge = User->Grant<UCataclysmMovementSkill>(
			ECataclysmAbilitySlot::Movement, InfernalPlungeCell, InfernalPlungeTags, TEXT("Infernal Plunge"));
		if (!TestTrue(TEXT("set-up: Infernal Plunge was used"), User->Use(Plunge))
			|| !TestNotNull(TEXT("set-up: a thrown greataxe"), Plunge->LastThrownWeapon.Get()))
		{
			return false;
		}
		FlyOut(Plunge->LastThrownWeapon.Get());
	}

	TestTrue(TEXT("WITH THE RANGE LINE, THE AXE LANDS 12 M OUT AND ITS SLAM REACHES THE ENEMY 16 M OUT"),
			 RangedFar.Lost() > 0.0f);
	TestEqual(TEXT("WITHOUT IT, THE AXE LANDS 10 M OUT AND DOES NOT"), PlainFar.Lost(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownPlungeControlTest,
	"Cataclysm.ThrownPlunge.WithoutTheLineInfernalPlungeStillLeapsAndThrowsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL. Without the lines, Infernal Plunge leaps: the user ends 10 m along the aim, the enemy there is struck, and no
 * greataxe was thrown.
 */
bool FCataclysmThrownPlungeControlTest::RunTest(const FString&)
{
	using namespace CataclysmPloughPlungeSwingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody Landing(World, FVector(11.0f * Metre, 0.0f, 0.0f));
	UCataclysmMovementSkill* Plunge = User.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, InfernalPlungeCell, InfernalPlungeTags, TEXT("Infernal Plunge"));
	if (!TestTrue(TEXT("set-up: Infernal Plunge was used without the lines"), User.Use(Plunge)))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: THE USER LEAPT 10 M ALONG THE AIM"), static_cast<float>(User.Where().X), 10.0f * Metre,
			  5.0f);
	TestTrue(TEXT("and the enemy where it landed is struck"), Landing.Lost() > 0.0f);
	TestNull(TEXT("and no greataxe was thrown"), Plunge->LastThrownWeapon.Get());
	return true;
}

// ---------------------------------------------------------------------------
// Gallows Chain (DTH-WHP-S-6)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGallowsSwingHooksTest,
	"Cataclysm.GallowsSwing.TheSwingHooksEveryEnemyWithinSixMetresCripplesEachAndHaulsEachIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With both lines, Gallows Chain is swung around the user. The use is over in that frame, and nothing was thrown. The
 * enemies 2 m ahead, 4 m to the left and 5.5 m behind are each struck, Crippled, and hauled to within 1.5 m of the user;
 * the enemy 7 m ahead, beyond the 6 m, is untouched and stays where it stood. The circle the swing reached is drawn.
 */
bool FCataclysmGallowsSwingHooksTest::RunTest(const FString&)
{
	using namespace CataclysmPloughPlungeSwingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody Ahead(World, FVector(2.0f * Metre, 0.0f, 0.0f));
	FBody Left(World, FVector(0.0f, 4.0f * Metre, 0.0f));
	FBody Behind(World, FVector(-5.5f * Metre, 0.0f, 0.0f));
	FBody Beyond(World, FVector(7.0f * Metre, 0.0f, 0.0f));
	User.Carry(SwingLines());
	UCataclysmProjectileSkill* Chain = User.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Special, GallowsCell, GallowsTags, TEXT("Gallows Chain"));
	if (!TestTrue(TEXT("set-up: Gallows Chain was used"), User.Use(Chain)))
	{
		return false;
	}
	TestFalse(TEXT("THE USE IS OVER IN THE FRAME IT WAS SWUNG"), Chain->IsActive());
	TestNull(TEXT("and no chain was thrown"), Chain->InFlight.Get());
	TestEqual(TEXT("THE SWING STRUCK THREE"), Chain->EnemiesSwungAt, 3);
	const FGameplayTag Cripple = CrippleTag();
	if (!TestTrue(TEXT("set-up: the vocabulary has the Cripple curse"), Cripple.IsValid()))
	{
		return false;
	}
	for (const FBody* Hooked : {&Ahead, &Left, &Behind})
	{
		TestTrue(TEXT("EACH WITHIN 6 M IS STRUCK"), Hooked->Lost() > 0.0f);
		TestTrue(TEXT("and Crippled"), Hooked->AbilitySystem->HasMatchingGameplayTag(Cripple));
		TestTrue(FString::Printf(TEXT("and hauled to within 1.5 m of the user (%.0f cm)"),
								 FVector::Dist2D(Hooked->Where(), User.Where())),
				 FVector::Dist2D(Hooked->Where(), User.Where()) <= 1.5f * Metre);
	}
	TestEqual(TEXT("THE ENEMY 7 M AHEAD, BEYOND THE 6 M, IS UNTOUCHED"), Beyond.Lost(), 0.0f);
	TestEqual(TEXT("and stays where it stood"), static_cast<float>(Beyond.Where().X), 7.0f * Metre, 1.0f);
	TestFalse(TEXT("and is not Crippled"), Beyond.AbilitySystem->HasMatchingGameplayTag(Cripple));
	TestNotNull(TEXT("THE CIRCLE THE SWING REACHED IS DRAWN"), Chain->SwingMarker.Get());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGallowsSwingCooldownTest,
	"Cataclysm.GallowsSwing.ItsCooldownIsFourSecondsInsteadOfTheSheetsNineTenths",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With both lines, Gallows Chain's base cooldown is 4 s; a second user's, without them, is the sheet's 0.9 s. After the
 * swing the chain is refused at 3 s and used again at 4.25 s. The second user's thrown chain is used again at 1 s.
 */
bool FCataclysmGallowsSwingCooldownTest::RunTest(const FString&)
{
	using namespace CataclysmPloughPlungeSwingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody Swinger(World, FVector::ZeroVector);
	FBody Thrower(World, FVector(0.0f, LaneApart, 0.0f));
	Swinger.Carry(SwingLines());
	UCataclysmProjectileSkill* Swung = Swinger.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Special, GallowsCell, GallowsTags, TEXT("Gallows Chain"));
	UCataclysmProjectileSkill* Thrown = Thrower.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Special, GallowsCell, GallowsTags, TEXT("Gallows Chain"));
	if (!TestNotNull(TEXT("set-up: a swung chain"), Swung) || !TestNotNull(TEXT("set-up: a thrown chain"), Thrown))
	{
		return false;
	}
	Swung->CooldownOverride = GallowsSheetCooldown;
	Thrown->CooldownOverride = GallowsSheetCooldown;
	TestEqual(TEXT("WITH THE LINES, ITS BASE COOLDOWN IS 4 S"), Swung->GetBaseCooldown(), 4.0f, 0.0001f);
	TestEqual(TEXT("and without them, the sheet's 0.9 s"), Thrown->GetBaseCooldown(), GallowsSheetCooldown, 0.0001f);

	if (!TestTrue(TEXT("set-up: the chain was swung"), Swinger.Use(Swung))
		|| !TestTrue(TEXT("set-up: and the other thrown"), Thrower.Use(Thrown)))
	{
		return false;
	}
	FlyOut(Thrown->InFlight.Get());
	Wait(World, 1.0f);
	TestTrue(TEXT("CONTROL: THE THROWN CHAIN IS USED AGAIN AT 1 S"), Thrower.Use(Thrown));
	Wait(World, 2.0f);
	TestFalse(TEXT("THE SWUNG CHAIN IS REFUSED AT 3 S"), Swinger.Use(Swung));
	Wait(World, 1.25f);
	TestTrue(TEXT("AND USED AGAIN AT 4.25 S"), Swinger.Use(Swung));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGallowsSwingWinsTest,
	"Cataclysm.GallowsSwing.TheSwingWinsOverTheRowThatHooksTheFarthest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ruled 2026-12-13. With both lines and Gallows Chain's other enchantment's line, "hooks the farthest enemy within 14
 * meters instead of the first" (DTH-WHP-S-7), also worn, the chain is still swung: nothing is thrown, the enemy 3 m ahead
 * is struck, and the enemy 10 m ahead, the farthest within 14 m, is not.
 */
bool FCataclysmGallowsSwingWinsTest::RunTest(const FString&)
{
	using namespace CataclysmPloughPlungeSwingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody Near(World, FVector(3.0f * Metre, 0.0f, 0.0f));
	FBody Farthest(World, FVector(10.0f * Metre, 0.0f, 0.0f));
	TArray<FLine> Lines = SwingLines();
	Lines.Add({UCataclysmProjectileSkill::ProjectileHooksFurthestStat, 1.0f, GallowsRowTags});
	User.Carry(Lines);
	UCataclysmProjectileSkill* Chain = User.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Special, GallowsCell, GallowsTags, TEXT("Gallows Chain"));
	if (!TestTrue(TEXT("set-up: Gallows Chain was used"), User.Use(Chain)))
	{
		return false;
	}
	TestNull(TEXT("THE CHAIN IS SWUNG: NOTHING IS THROWN"), Chain->InFlight.Get());
	TestTrue(TEXT("the enemy 3 m ahead is struck"), Near.Lost() > 0.0f);
	TestEqual(TEXT("and the farthest, 10 m ahead, is not"), Farthest.Lost(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGallowsSwingControlTest,
	"Cataclysm.GallowsSwing.WithoutTheLinesTheChainIsThrownAndHooksTheFirstEnemyAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL. Without the lines, Gallows Chain is thrown: a chain flies, it strikes the enemy 3 m ahead and not the one 3 m
 * behind, and no swing struck anyone.
 */
bool FCataclysmGallowsSwingControlTest::RunTest(const FString&)
{
	using namespace CataclysmPloughPlungeSwingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody Ahead(World, FVector(3.0f * Metre, 0.0f, 0.0f));
	FBody Behind(World, FVector(-3.0f * Metre, 0.0f, 0.0f));
	UCataclysmProjectileSkill* Chain = User.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Special, GallowsCell, GallowsTags, TEXT("Gallows Chain"));
	if (!TestTrue(TEXT("set-up: Gallows Chain was used without the lines"), User.Use(Chain)))
	{
		return false;
	}
	ACataclysmProjectile* Shot = Chain->InFlight.Get();
	if (!TestNotNull(TEXT("CONTROL: A CHAIN IS THROWN"), Shot))
	{
		return false;
	}
	FlyOut(Shot);
	TestTrue(TEXT("it strikes the enemy 3 m ahead"), Ahead.Lost() > 0.0f);
	TestEqual(TEXT("and not the one 3 m behind"), Behind.Lost(), 0.0f);
	TestEqual(TEXT("and no swing struck anyone"), Chain->EnemiesSwungAt, 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
