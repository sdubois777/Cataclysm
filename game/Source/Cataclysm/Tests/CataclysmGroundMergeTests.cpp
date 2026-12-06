// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * MERGE AND GROW. The owner's ruling of 2026-12-06 on overlapping ground of one skill: "A new patch on an existing one
 * of the same skill makes it bigger and restarts its timer, up to a cap". The figures were ruled by the coordinating
 * session the same day: +50% area a merge, capped at +100% (radius times sqrt(1.5), then sqrt(2)); the damage a sweep
 * deals unchanged; the timer restarted to the newest cast's whole duration; lines merge when the new line's midpoint
 * is inside a live line; the key is the owner, the skill's row and the source. See `ACataclysmGroundZone::TakeOverFrom`.
 *
 * MOST CASES LAY ZONES THROUGH `UCataclysmSkillTemplate::LeaveAZoneFor`, the function every skill's zone, every row's
 * zone, the lingering rot and the chaos pool pass through, with a key of the test's own. The two rows' zones (case 6)
 * and the chaos pools (case 9) are laid by the real callers.
 */
namespace GroundMergeTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using Combat = UCataclysmCombatAttributeSet;

	constexpr float RadiusCm = 300.0f;
	constexpr float Seconds = 6.0f;
	constexpr float PerSweep = 50.0f;
	constexpr float HealthPool = 10'000.0f;

	/** A key of the test's own, as a skill's row and source make one. */
	const FName SkillKey(TEXT("A test skill|OwnGround"));

	/**
	 * A character a sweep and a skill's own search can find, carrying health, mana and the attribute sets a blow and a
	 * cast read. The shape the stat exemption probes give their own.
	 */
	struct FGroundMergeFighter
	{
		FGroundMergeFighter(UWorld* World, const FVector& Where)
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
			Actor->SetActorLocation(Where);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmAllResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), HealthPool);
			AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), HealthPool);
			AbilitySystem->SetNumericAttributeBase(Vital::GetMaxManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(Vital::GetManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(Combat::GetAttackDamageAttribute(), 100.0f);
		}

		~FGroundMergeFighter()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		float Health() const { return AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute()); }

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** One stat line per flat figure, replacing whatever the character held. */
	void HoldFlats(UCataclysmAbilitySystemComponent* System, const TMap<FString, float>& Flats)
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<FString, float>& Each : Flats)
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::Enchantment;
			Flat.Value = Each.Value;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(*Each.Key));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Flat);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** A round zone of `Owner`'s laid at `Where` through `LeaveAZoneFor`, merging by `Key`. */
	ACataclysmGroundZone* Lay(AActor* Owner, const FVector& Where, FName Key = SkillKey, float Radius = RadiusCm)
	{
		return UCataclysmSkillTemplate::LeaveAZoneFor(Owner, Where, Where, Radius, Seconds, PerSweep,
													  FGameplayTagContainer(), NAME_None, NAME_None, nullptr,
													  NAME_None, Key);
	}

	/** A long zone of `Owner`'s laid from `Start` to `End` through `LeaveAZoneFor`, merging by `SkillKey`. */
	ACataclysmGroundZone* LayLine(AActor* Owner, const FVector& Start, const FVector& End)
	{
		return UCataclysmSkillTemplate::LeaveAZoneFor(Owner, Start, End, RadiusCm, Seconds, PerSweep,
													  FGameplayTagContainer(), NAME_None, NAME_None, nullptr,
													  NAME_None, SkillKey);
	}

	/** The zones `Owner` has standing in `World`. */
	TArray<ACataclysmGroundZone*> LiveZonesOf(UWorld* World, const AActor* Owner)
	{
		TArray<ACataclysmGroundZone*> Live;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Owner)
			{
				Live.Add(*It);
			}
		}
		return Live;
	}

	/**
	 * What one enemy standing 1 m from the casts' point took from one sweep of the patch standing there after `Casts`
	 * casts of one skill, all at that point. -1 when the world or the zone could not be made.
	 */
	float TakenFromOneSweepAfter(int32 Casts)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return -1.0f;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		CataclysmTestWorld::FScopedCritRoll NoCriticalStrikes(100.0f);
		FGroundMergeFighter Owner(World, FVector(0.0f, 0.0f, 0.0f));
		FGroundMergeFighter Enemy(World, FVector(100.0f, 0.0f, 0.0f));
		ACataclysmGroundZone* Zone = nullptr;
		for (int32 Cast = 0; Cast < Casts; ++Cast)
		{
			Zone = Lay(Owner.Actor, FVector::ZeroVector);
		}
		if (!Zone)
		{
			return -1.0f;
		}
		const float Before = Enemy.Health();
		Zone->Sweep();
		return Before - Enemy.Health();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundMergeGrowsAndRestartsTest,
	"Cataclysm.GroundMerge.ASecondCastInsideALivePatchGrowsItsRadiusAndRestartsItsTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A patch laid, 2.5 seconds pass, and a second cast of the same skill is laid 1 m from its centre, inside it. One
 * patch stands: the second, at the second cast's centre, its radius the cast's own times sqrt(1.5), its time the full
 * 6 seconds again, one merge taken. The first is gone.
 */
bool FCataclysmGroundMergeGrowsAndRestartsTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	GroundMergeTest::FGroundMergeFighter Owner(World, FVector(0.0f, 0.0f, 0.0f));

	ACataclysmGroundZone* First = GroundMergeTest::Lay(Owner.Actor, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: the first patch"), First))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 2.5f);
	TestEqual(TEXT("set-up: the first patch has 3.5 seconds left"), First->GetLifeSpan(), GroundMergeTest::Seconds - 2.5f, 0.06f);

	const FVector SecondAt(100.0f, 0.0f, 0.0f);
	ACataclysmGroundZone* Second = GroundMergeTest::Lay(Owner.Actor, SecondAt);
	if (!TestNotNull(TEXT("the second cast left a patch"), Second))
	{
		return false;
	}
	TestFalse(TEXT("the first patch is gone"), IsValid(First));
	TestEqual(TEXT("one patch stands"), GroundMergeTest::LiveZonesOf(World, Owner.Actor).Num(), 1);
	TestEqual(TEXT("it has taken one merge"), Second->MergesTaken, 1);
	TestEqual(TEXT("its radius is the cast's own times sqrt(1.5)"), Second->RadiusCm,
		GroundMergeTest::RadiusCm * FMath::Sqrt(1.5f), 0.01f);
	TestEqual(TEXT("and its time is the full 6 seconds again"), Second->GetLifeSpan(), GroundMergeTest::Seconds, 0.01f);
	TestTrue(TEXT("and it stands where the newest cast put it"),
		Second->GetActorLocation().Equals(SecondAt, 0.01f));
	AddInfo(FString::Printf(TEXT("MERGE: radius %.3f, life %.3f, merges %d"),
		Second->RadiusCm, Second->GetLifeSpan(), Second->MergesTaken));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundMergeCapTest,
	"Cataclysm.GroundMerge.AThirdMergeReachesTheCapAndAFourthStaysThere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Four casts at one point. The third patch has taken two merges and its radius is the cast's own times sqrt(2), +100%
 * area; the fourth has taken three and its radius is still sqrt(2) times the cast's own, not grown on the third's.
 */
bool FCataclysmGroundMergeCapTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	GroundMergeTest::FGroundMergeFighter Owner(World, FVector(0.0f, 0.0f, 0.0f));

	GroundMergeTest::Lay(Owner.Actor, FVector::ZeroVector);
	GroundMergeTest::Lay(Owner.Actor, FVector::ZeroVector);
	ACataclysmGroundZone* Third = GroundMergeTest::Lay(Owner.Actor, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: the third patch"), Third))
	{
		return false;
	}
	TestEqual(TEXT("the third has taken two merges"), Third->MergesTaken, 2);
	TestEqual(TEXT("and its radius is the cast's own times sqrt(2)"), Third->RadiusCm, GroundMergeTest::RadiusCm * FMath::Sqrt(2.0f),
		0.01f);
	const float ThirdRadius = Third->RadiusCm;

	ACataclysmGroundZone* Fourth = GroundMergeTest::Lay(Owner.Actor, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: the fourth patch"), Fourth))
	{
		return false;
	}
	TestEqual(TEXT("the fourth has taken three merges"), Fourth->MergesTaken, 3);
	TestEqual(TEXT("and its radius stays the cast's own times sqrt(2)"), Fourth->RadiusCm,
		GroundMergeTest::RadiusCm * FMath::Sqrt(2.0f), 0.01f);
	TestEqual(TEXT("one patch stands"), GroundMergeTest::LiveZonesOf(World, Owner.Actor).Num(), 1);
	AddInfo(FString::Printf(TEXT("CAP: third %.3f, fourth %.3f"), ThirdRadius, Fourth->RadiusCm));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundMergeDamageTest,
	"Cataclysm.GroundMerge.ASweepDealsWhatOnePatchDealsAfterMerges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * One enemy, one sweep, after one cast and after three casts at one point: the same damage. A merge adds area
 * and time and never damage.
 */
bool FCataclysmGroundMergeDamageTest::RunTest(const FString&)
{
	const float AfterOne = GroundMergeTest::TakenFromOneSweepAfter(1);
	const float AfterThree = GroundMergeTest::TakenFromOneSweepAfter(3);
	AddInfo(FString::Printf(TEXT("ONE SWEEP: after one cast %.3f, after three casts %.3f"), AfterOne, AfterThree));
	if (!TestTrue(TEXT("set-up: one patch's sweep dealt something"), AfterOne > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("and three casts merged deal the same"), AfterThree, AfterOne, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundMergeOneSweepASecondTest,
	"Cataclysm.GroundMerge.AnEnemyUnderMergedCastsIsSweptOnceASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Five casts at one point, 0.6 seconds apart, and the clock run to 3.5 seconds. The patch keeps the first cast's sweep
 * timing, so it sweeps at 1, 2 and 3 seconds: the enemy takes three sweeps' worth. Stacked patches would sweep
 * it far more often; a merged patch that restarted its own sweep timer at every cast would never sweep it, because a
 * timer restarted every 0.6 seconds never reaches its first second.
 */
bool FCataclysmGroundMergeOneSweepASecondTest::RunTest(const FString&)
{
	// MEASURED AGAINST ONE LONE PATCH'S SWEEP, in a world of its own made first, so the enemy's defences cancel out.
	const float OneSweep = GroundMergeTest::TakenFromOneSweepAfter(1);
	if (!TestTrue(TEXT("set-up: one lone patch's sweep dealt something"), OneSweep > 0.0f))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	CataclysmTestWorld::FScopedCritRoll NoCriticalStrikes(100.0f);
	GroundMergeTest::FGroundMergeFighter Owner(World, FVector(0.0f, 0.0f, 0.0f));
	GroundMergeTest::FGroundMergeFighter Enemy(World, FVector(100.0f, 0.0f, 0.0f));

	const float Before = Enemy.Health();
	ACataclysmGroundZone* Last = nullptr;
	for (int32 Cast = 0; Cast < 5; ++Cast)
	{
		Last = GroundMergeTest::Lay(Owner.Actor, FVector::ZeroVector);
		CataclysmTestWorld::RunClock(World, 0.6f);
	}
	// FIVE CASTS AND FIVE 0.6 SECOND STEPS: 3.0 seconds. Half a second more puts the third sweep inside the run and
	// the fourth well outside it.
	CataclysmTestWorld::RunClock(World, 0.5f);
	if (!TestNotNull(TEXT("set-up: the last patch"), Last) || !TestTrue(TEXT("and it still stands"), IsValid(Last)))
	{
		return false;
	}
	const float Taken = Before - Enemy.Health();
	AddInfo(FString::Printf(TEXT("SWEEPS: taken %.3f, the patch's sweeps %d, patches standing %d"),
		Taken, Last->TicksElapsed, GroundMergeTest::LiveZonesOf(World, Owner.Actor).Num()));
	TestEqual(TEXT("one patch stands"), GroundMergeTest::LiveZonesOf(World, Owner.Actor).Num(), 1);
	TestEqual(TEXT("the merged patch has swept three times"), Last->TicksElapsed, 3);
	TestEqual(TEXT("and the enemy took three sweeps' worth"), Taken, 3.0f * OneSweep, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundMergeTwoSkillsTest,
	"Cataclysm.GroundMerge.TwoSkillsPatchesDoNotMergeAndBothDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two skills of one owner lay a patch each at one point. Both stand at their own radius with no merge, and one sweep
 * of each deals the enemy between them two patches' worth.
 */
bool FCataclysmGroundMergeTwoSkillsTest::RunTest(const FString&)
{
	// MEASURED AGAINST ONE LONE PATCH'S SWEEP, in a world of its own made first, so the enemy's defences cancel out.
	const float OneSweep = GroundMergeTest::TakenFromOneSweepAfter(1);
	if (!TestTrue(TEXT("set-up: one lone patch's sweep dealt something"), OneSweep > 0.0f))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	CataclysmTestWorld::FScopedCritRoll NoCriticalStrikes(100.0f);
	GroundMergeTest::FGroundMergeFighter Owner(World, FVector(0.0f, 0.0f, 0.0f));
	GroundMergeTest::FGroundMergeFighter Enemy(World, FVector(100.0f, 0.0f, 0.0f));

	ACataclysmGroundZone* OneSkills = GroundMergeTest::Lay(Owner.Actor, FVector::ZeroVector, FName(TEXT("One skill|OwnGround")));
	ACataclysmGroundZone* AnothersSkills =
		GroundMergeTest::Lay(Owner.Actor, FVector::ZeroVector, FName(TEXT("Another skill|OwnGround")));
	if (!TestNotNull(TEXT("set-up: the first skill's patch"), OneSkills)
		|| !TestNotNull(TEXT("set-up: the second skill's patch"), AnothersSkills))
	{
		return false;
	}
	TestTrue(TEXT("the first skill's patch still stands"), IsValid(OneSkills));
	TestEqual(TEXT("two patches stand"), GroundMergeTest::LiveZonesOf(World, Owner.Actor).Num(), 2);
	TestEqual(TEXT("neither has taken a merge"), OneSkills->MergesTaken + AnothersSkills->MergesTaken, 0);
	TestEqual(TEXT("the first is its own size"), OneSkills->RadiusCm, GroundMergeTest::RadiusCm, 0.01f);
	TestEqual(TEXT("and the second too"), AnothersSkills->RadiusCm, GroundMergeTest::RadiusCm, 0.01f);

	const float Before = Enemy.Health();
	OneSkills->Sweep();
	AnothersSkills->Sweep();
	const float Taken = Before - Enemy.Health();
	AddInfo(FString::Printf(TEXT("TWO SKILLS: taken %.3f"), Taken));
	TestEqual(TEXT("and both damage: the enemy took two patches' worth"), Taken, 2.0f * OneSweep, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundMergeTwoRowsTest,
	"Cataclysm.GroundMerge.TwoRowsZonesOnOneSkillDoNotMerge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A blink that states no ground, by a caster holding both rows that give a skill a zone: "both start and end"
 * (`zone_at_start_and_end_seconds`) and "at the impact point" (`zone_at_impact_seconds`). The first blink leaves three
 * zones, two of them where it arrived, one of each row, and those two do not merge. A second blink of the same skill
 * from there leaves its start zone where the first arrived: that one merges into the first blink's start-and-end zone
 * and not into its impact zone, so five zones stand, one of them merged. Without merging there would be six.
 */
bool FCataclysmGroundMergeTwoRowsTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	GroundMergeTest::FGroundMergeFighter Caster(World, FVector(0.0f, 0.0f, 0.0f));
	GroundMergeTest::HoldFlats(Caster.AbilitySystem, {
		{UCataclysmDamageCalculation::ZoneAtStartAndEndSecondsStat, 4.0f},
		{UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, 4.0f},
	});

	const auto Blink = [&Caster](ECataclysmAbilitySlot Slot) -> bool
	{
		const FGameplayAbilitySpecHandle Handle = Caster.AbilitySystem->GiveAbilityInSlot(
			UCataclysmMovementSkill::StaticClass(), Slot, /*Level=*/100, Caster.Actor);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Caster.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmMovementSkill* Skill = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Skill)
		{
			return false;
		}
		// ONE SKILL IN TWO SLOTS, so the second blink is not refused by the first's cooldown: one name, one key.
		Skill->SkillName = TEXT("A blink two rows give zones");
		Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Mode=Blink; Range=8"));
		Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Item.Weapon.Wand, Element.Demonic, Slot.Movement"));
		return Caster.AbilitySystem->TryActivateAbility(Handle);
	};

	if (!TestTrue(TEXT("set-up: the first blink ran"), Blink(ECataclysmAbilitySlot::Movement)))
	{
		return false;
	}
	const FVector FirstArrival = Caster.Actor->GetActorLocation();
	if (!TestTrue(TEXT("set-up: the first blink moved its caster"), FirstArrival.Size2D() > 400.0f))
	{
		return false;
	}
	const auto AtTheFirstArrival = [World, &Caster, FirstArrival]()
	{
		TArray<ACataclysmGroundZone*> There;
		for (ACataclysmGroundZone* Zone : GroundMergeTest::LiveZonesOf(World, Caster.Actor))
		{
			if (FVector::Dist2D(Zone->GetActorLocation(), FirstArrival) < 50.0f)
			{
				There.Add(Zone);
			}
		}
		return There;
	};
	TestEqual(TEXT("the first blink leaves three zones"), GroundMergeTest::LiveZonesOf(World, Caster.Actor).Num(), 3);
	TestEqual(TEXT("two of them where it arrived, one of each row, not merged"), AtTheFirstArrival().Num(), 2);

	if (!TestTrue(TEXT("set-up: the second blink ran"), Blink(ECataclysmAbilitySlot::Special)))
	{
		return false;
	}
	const TArray<ACataclysmGroundZone*> Live = GroundMergeTest::LiveZonesOf(World, Caster.Actor);
	int32 Merged = 0;
	for (const ACataclysmGroundZone* Zone : Live)
	{
		Merged += Zone->MergesTaken;
	}
	const TArray<ACataclysmGroundZone*> There = AtTheFirstArrival();
	int32 MergedThere = 0;
	for (const ACataclysmGroundZone* Zone : There)
	{
		MergedThere += Zone->MergesTaken > 0 ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("TWO ROWS: first arrival %s, zones %d, merges %d, at the first arrival %d"),
		*FirstArrival.ToString(), Live.Num(), Merged, There.Num()));
	TestEqual(TEXT("after the second blink five zones stand, not six"), Live.Num(), 5);
	TestEqual(TEXT("one merge was taken in all"), Merged, 1);
	TestEqual(TEXT("two zones still stand where the first blink arrived"), There.Num(), 2);
	TestEqual(TEXT("and only one of them is merged, the start-and-end row's"), MergedThere, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundMergeLinesTest,
	"Cataclysm.GroundMerge.ALineMergesWhenItsMidpointIsInsideALiveLineAndACrossingLineDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A line 10 m long. A second line 6 m long laid along it, its midpoint inside the first: it merges, takes the newest
 * path, and its half-width grows by sqrt(1.5). Then a line crossing the merged line with its midpoint 8 m off it does
 * not merge, and neither does a round patch laid on the line.
 */
bool FCataclysmGroundMergeLinesTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	GroundMergeTest::FGroundMergeFighter Owner(World, FVector(0.0f, 0.0f, 0.0f));

	ACataclysmGroundZone* First = GroundMergeTest::LayLine(Owner.Actor, FVector(0.0f, 0.0f, 0.0f), FVector(1000.0f, 0.0f, 0.0f));
	const FVector SecondStart(200.0f, 0.0f, 0.0f);
	const FVector SecondEnd(800.0f, 0.0f, 0.0f);
	ACataclysmGroundZone* Second = GroundMergeTest::LayLine(Owner.Actor, SecondStart, SecondEnd);
	if (!TestNotNull(TEXT("set-up: the first line"), First) || !TestNotNull(TEXT("set-up: the second line"), Second))
	{
		return false;
	}
	TestFalse(TEXT("the first line is gone"), IsValid(First));
	TestEqual(TEXT("the second line has taken one merge"), Second->MergesTaken, 1);
	TestEqual(TEXT("its half-width is its own times sqrt(1.5)"), Second->RadiusCm, GroundMergeTest::RadiusCm * FMath::Sqrt(1.5f), 0.01f);
	TestTrue(TEXT("and it lies along the newest path"),
		Second->GetActorLocation().Equals(SecondStart, 0.01f) && Second->FarEnd.Equals(SecondEnd, 0.01f));

	// ITS MIDPOINT IS (500, 800): OUTSIDE THE MERGED LINE, whose half-width is about 3.7 m, while the line crosses it.
	ACataclysmGroundZone* Crossing =
		GroundMergeTest::LayLine(Owner.Actor, FVector(500.0f, -200.0f, 0.0f), FVector(500.0f, 1800.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: the crossing line"), Crossing))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the crossing line does cross the merged one"),
		Second->Covers(FVector(500.0f, 0.0f, 0.0f)) && Crossing->Covers(FVector(500.0f, 0.0f, 0.0f)));
	TestTrue(TEXT("a crossing line leaves the merged line standing"), IsValid(Second));
	TestEqual(TEXT("and takes no merge"), Crossing->MergesTaken, 0);
	TestEqual(TEXT("and keeps its own half-width"), Crossing->RadiusCm, GroundMergeTest::RadiusCm, 0.01f);

	ACataclysmGroundZone* Round = GroundMergeTest::Lay(Owner.Actor, FVector(500.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: the round patch"), Round))
	{
		return false;
	}
	TestTrue(TEXT("a round patch laid on a line leaves the line standing"), IsValid(Second) && IsValid(Crossing));
	TestEqual(TEXT("and takes no merge"), Round->MergesTaken, 0);
	TestEqual(TEXT("three zones stand"), GroundMergeTest::LiveZonesOf(World, Owner.Actor).Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundMergeOnlyOneTest,
	"Cataclysm.GroundMerge.OnlyOnePersistentAreaStillEndsTheEarlierPatch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An owner holding "You can only have 1 persistent AOE effect active at a time" (`only_one_persistent_area`) casts
 * twice at one point. The earlier patch is ended before the new one is laid, so there is nothing to merge into: one
 * patch stands, at its own radius, with no merge taken.
 */
bool FCataclysmGroundMergeOnlyOneTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	GroundMergeTest::FGroundMergeFighter Owner(World, FVector(0.0f, 0.0f, 0.0f));
	GroundMergeTest::HoldFlats(Owner.AbilitySystem, {{UCataclysmDamageCalculation::OnlyOnePersistentAreaStat, 1.0f}});

	ACataclysmGroundZone* First = GroundMergeTest::Lay(Owner.Actor, FVector::ZeroVector);
	ACataclysmGroundZone* Second = GroundMergeTest::Lay(Owner.Actor, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: the first patch"), First) || !TestNotNull(TEXT("set-up: the second patch"), Second))
	{
		return false;
	}
	TestFalse(TEXT("the earlier patch is ended"), IsValid(First));
	TestEqual(TEXT("one patch stands"), GroundMergeTest::LiveZonesOf(World, Owner.Actor).Num(), 1);
	TestEqual(TEXT("the new one took no merge"), Second->MergesTaken, 0);
	TestEqual(TEXT("and is its own size"), Second->RadiusCm, GroundMergeTest::RadiusCm, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundMergeChaosPoolsTest,
	"Cataclysm.GroundMerge.ChaosPoolsFromTwoMinionDeathsMerge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A summoner holding "minions leave chaos pools" and two imps standing at one point. Each leaves its pool
 * (`ACataclysmMinion::LeaveChaosPool`, what its death calls): the second pool merges into the first, so one pool stands,
 * one merge taken, at the pool's radius times sqrt(1.5).
 */
bool FCataclysmGroundMergeChaosPoolsTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	GroundMergeTest::FGroundMergeFighter Summoner(World, FVector(0.0f, 0.0f, 0.0f));
	GroundMergeTest::HoldFlats(Summoner.AbilitySystem, {{UCataclysmDamageCalculation::MinionsLeaveChaosPoolsStat, 1.0f}});

	const FVector Where(100.0f, 0.0f, 0.0f);
	ACataclysmMinion* First = ACataclysmMinion::Spawn(Summoner.Actor, Where, /*Lifetime=*/20.0f, /*bBurns=*/false,
													  TEXT("Imp"));
	ACataclysmMinion* Second = ACataclysmMinion::Spawn(Summoner.Actor, Where, /*Lifetime=*/20.0f, /*bBurns=*/false,
													   TEXT("Imp"));
	if (!TestNotNull(TEXT("set-up: the first imp. If missing, DT_MinionTypes may be older than "
						  "game/Data/MinionTypes.csv"), First)
		|| !TestNotNull(TEXT("set-up: the second imp"), Second))
	{
		return false;
	}
	// BOTH STAND AT ONE POINT, whatever the spawn did to keep them apart.
	First->SetActorLocation(Where);
	Second->SetActorLocation(Where);

	ACataclysmGroundZone* FirstPool = First->LeaveChaosPool();
	ACataclysmGroundZone* SecondPool = Second->LeaveChaosPool();
	if (!TestNotNull(TEXT("set-up: the first imp left a pool"), FirstPool)
		|| !TestNotNull(TEXT("set-up: the second imp left a pool"), SecondPool))
	{
		return false;
	}
	TestFalse(TEXT("the first pool is gone"), IsValid(FirstPool));
	TestEqual(TEXT("one pool stands"), GroundMergeTest::LiveZonesOf(World, Summoner.Actor).Num(), 1);
	TestEqual(TEXT("it has taken one merge"), SecondPool->MergesTaken, 1);
	TestEqual(TEXT("its radius is the pool's own times sqrt(1.5)"), SecondPool->RadiusCm,
		ACataclysmMinion::ChaosPoolRadiusCm * FMath::Sqrt(1.5f), 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundMergeMonstersTest,
	"Cataclysm.GroundMerge.AMonstersGroundStillStacks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Enemy ground is untouched (ruled 2026-12-06). A creature on the monsters' side lays two patches with one key at one
 * point: both stand, neither merged, each at its own radius.
 */
bool FCataclysmGroundMergeMonstersTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmEnemyCharacter* Creature =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a creature"), Creature))
	{
		return false;
	}
	Creature->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));

	ACataclysmGroundZone* First = GroundMergeTest::Lay(Creature, FVector::ZeroVector);
	ACataclysmGroundZone* Second = GroundMergeTest::Lay(Creature, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: the first patch"), First) || !TestNotNull(TEXT("set-up: the second patch"), Second))
	{
		return false;
	}
	TestTrue(TEXT("the first patch still stands"), IsValid(First));
	TestEqual(TEXT("two patches stand"), GroundMergeTest::LiveZonesOf(World, Creature).Num(), 2);
	TestEqual(TEXT("neither has taken a merge"), First->MergesTaken + Second->MergesTaken, 0);
	TestEqual(TEXT("and the second is its own size"), Second->RadiusCm, GroundMergeTest::RadiusCm, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
