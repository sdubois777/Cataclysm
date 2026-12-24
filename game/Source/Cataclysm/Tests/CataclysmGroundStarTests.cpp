// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Items/CataclysmItem.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"

/**
 * EARTHQUAKE'S STAR, WAR-HAM-H-1: "Your Earthquake opens 3 fissures that run 8 meters outward in a star". Accepted by the
 * coordinating session on 2026-12-10 with seven judgements, K1 to K7, which `docs/DECISIONS.md` carries:
 * - K1, the centre circle stays and the star is added to it;
 * - K2, an enemy standing in several patches of one cast is damaged once a second between them;
 * - K3, the fissures of one cast never merge into each other, only into patches an earlier cast laid;
 * - K4, under "You can only have 1 persistent AOE effect active at a time" the newest cast's circle and fissures stay;
 * - K5, area of effect makes the fissures wider and never longer. Until 2026-12-23 it lengthened them too;
 * - K6, Colossus's Earthquake opens the star, at its radius share of the length;
 * - K7, a second Earthquake's star merges into the first's (here, through K3's second half and test 7).
 *
 * EARTHQUAKE IS THE DESIGNED ROW (`War_Warhammer_Heavy`, found as Colossus finds it), cast from the caster's own place
 * by a free start, which does not wait for an attack clip in a world that is never ticked. The worn row is held as
 * the workbook row will state it: both stats flat, requiring `Item.Weapon.Warhammer, Element.War, Slot.Heavy`.
 */
namespace CataclysmGroundStarTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using Combat = UCataclysmCombatAttributeSet;

	constexpr float M = 100.0f;
	constexpr float Pool = 1000.0f;
	constexpr float EnemyPool = 1000000.0f;

	/** The row's figures: three fissures of eight metres. */
	constexpr float Fissures = 3.0f;
	constexpr float LengthMetres = 8.0f;

	/** The row's Required Tags. */
	const TCHAR* const RowScope[] = {TEXT("Item.Weapon.Warhammer"), TEXT("Element.War"), TEXT("Slot.Heavy")};

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	float HealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(Vital::GetHealthAttribute()) : -1.0f;
	}

	void SetAttribute(const AActor* Actor, const FGameplayAttribute& Attribute, float Value)
	{
		if (UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor))
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}
	}

	/** A player pawn with its ability system on a player state, at a thousand health, with a weapon damage of 100. */
	ACataclysmPlayerCharacter* SpawnCaster(UWorld* World, const FVector& Where)
	{
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		ACataclysmPlayerCharacter* Actor = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
		if (!State || !Actor)
		{
			return nullptr;
		}
		Actor->SetPlayerState(State);
		Actor->OnRep_PlayerState();
		SetAttribute(Actor, Vital::GetMaxHealthAttribute(), Pool);
		SetAttribute(Actor, Vital::GetHealthAttribute(), Pool);
		SetAttribute(Actor, Combat::GetAttackDamageAttribute(), 100.0f);
		SetAttribute(Actor, Vital::GetMaxManaAttribute(), 1000.0f);
		SetAttribute(Actor, Vital::GetManaAttribute(), 1000.0f);
		return Actor;
	}

	/** A creature of the monsters' side at `Where`, too healthy for any test to kill. */
	ACataclysmEnemyCharacter* SpawnEnemy(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Actor = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Actor)
		{
			Actor->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			SetAttribute(Actor, Vital::GetMaxHealthAttribute(), EnemyPool);
			SetAttribute(Actor, Vital::GetHealthAttribute(), EnemyPool);
		}
		return Actor;
	}

	/** One stat line a worn row gives. */
	struct FHeld
	{
		const TCHAR* Stat = nullptr;
		float Value = 0.0f;
		ECataclysmStatBucket Bucket = ECataclysmStatBucket::Flat;
		bool bInTheRowsScope = true;
		/** The stat's base. Nought for the star's stats; a hundred for area of effect, whose baseline is 100%, a hundred
		 * meaning unchanged (`UCataclysmSkillTemplate::AreaOfEffectMultiplier`). A base of nought there lays no ground. */
		float Base = 0.0f;
	};

	/** Give the caster these lines, replacing any it held. Each in the row's scope unless it says otherwise. */
	void Hold(const AActor* Caster, const TArray<FHeld>& Lines)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Caster);
		if (!System)
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const FHeld& Line : Lines)
		{
			FCataclysmStatModifier Modifier;
			Modifier.Bucket = Line.Bucket;
			Modifier.Source = ECataclysmModifierSource::Enchantment;
			Modifier.Value = Line.Value;
			if (Line.bInTheRowsScope)
			{
				for (const TCHAR* Tag : RowScope)
				{
					Modifier.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(FName(Tag), /*ErrorIfNotFound=*/false));
				}
			}
			FCataclysmStatInputs& Input = Inputs.FindOrAdd(FName(Line.Stat));
			Input.Base = Line.Base;
			Input.Modifiers.Add(Modifier);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** The row worn: three fissures of eight metres, plus any other lines. */
	void WearTheRow(const AActor* Caster, TArray<FHeld> Others = {})
	{
		Others.Add({UCataclysmDamageCalculation::GroundStarFissuresStat, Fissures});
		Others.Add({UCataclysmDamageCalculation::GroundStarLengthMetresStat, LengthMetres});
		Hold(Caster, Others);
	}

	/** Earthquake's designed row, found as Colossus finds it. */
	bool FindEarthquake(FCataclysmWeaponSkill& Out)
	{
		return UCataclysmTriggeredSkill::FindSkillRowNamed(
			FName(UCataclysmAbilitySystemComponent::ColossusSkillRow), TEXT("War"), Out);
	}

	/** One use of `Skill` from `Where`, aimed one metre along +X, so the first fissure runs along +X. */
	bool CastAt(AActor* Caster, const FCataclysmWeaponSkill& Skill, const FVector& Where)
	{
		const FVector Aim = Where + FVector(1.0f * M, 0.0f, 0.0f);
		return UCataclysmTriggeredSkill::Trigger(Caster, Skill, Aim, /*DamageShare=*/1.0f, /*bPaysCost=*/false, &Where);
	}

	/** Every live zone `Owner` has, circles first, then lines by heading from -180 to 180 degrees. */
	TArray<ACataclysmGroundZone*> ZonesOf(UWorld* World, const AActor* Owner)
	{
		TArray<ACataclysmGroundZone*> Zones;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Owner)
			{
				Zones.Add(*It);
			}
		}
		Zones.Sort([](const ACataclysmGroundZone& A, const ACataclysmGroundZone& B)
		{
			if (A.IsLong() != B.IsLong())
			{
				return !A.IsLong();
			}
			const FVector DA = A.FarEnd - A.GetActorLocation();
			const FVector DB = B.FarEnd - B.GetActorLocation();
			return FMath::Atan2(DA.Y, DA.X) < FMath::Atan2(DB.Y, DB.X);
		});
		return Zones;
	}

	int32 CirclesIn(const TArray<ACataclysmGroundZone*>& Zones)
	{
		return Zones.FilterByPredicate([](const ACataclysmGroundZone* Zone) { return !Zone->IsLong(); }).Num();
	}

	/** A line's heading in degrees, from -180 to 180. */
	float HeadingOf(const ACataclysmGroundZone* Zone)
	{
		const FVector Along = Zone->FarEnd - Zone->GetActorLocation();
		return FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X));
	}

	/** What every enemy in `Enemies` lost to one sweep of each zone in `Zones`, in that order, summed per enemy. */
	TArray<float> LostToOneSweepOfEach(const TArray<ACataclysmGroundZone*>& Zones, const TArray<AActor*>& Enemies)
	{
		TArray<float> Before;
		for (const AActor* Enemy : Enemies)
		{
			Before.Add(HealthOf(Enemy));
		}
		for (ACataclysmGroundZone* Zone : Zones)
		{
			Zone->Sweep();
		}
		TArray<float> Lost;
		for (int32 Each = 0; Each < Enemies.Num(); ++Each)
		{
			Lost.Add(Before[Each] - HealthOf(Enemies[Each]));
		}
		return Lost;
	}
}

#define CATACLYSM_GROUND_STAR_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

// 1. -------------------------------------------------------------------------------------------------------------------

CATACLYSM_GROUND_STAR_TEST(FCataclysmGroundStarNoRowTest,
	"Cataclysm.GroundStar.WithNoRowEarthquakeLaysOneCircleAsBefore")
{
	using namespace CataclysmGroundStarTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerCharacter* Caster = SpawnCaster(World, FVector::ZeroVector);
	FCataclysmWeaponSkill Earthquake;
	if (!TestNotNull(TEXT("set-up: a caster"), Caster) || !TestTrue(TEXT("set-up: Earthquake's row"), FindEarthquake(Earthquake))
		|| !TestTrue(TEXT("set-up: Earthquake is cast"), CastAt(Caster, Earthquake, FVector::ZeroVector)))
	{
		return false;
	}
	const TArray<ACataclysmGroundZone*> Zones = ZonesOf(World, Caster);
	if (!TestEqual(TEXT("one ground patch"), Zones.Num(), 1))
	{
		return false;
	}
	TestFalse(TEXT("and it is a circle"), Zones[0]->IsLong());
	TestEqual(TEXT("of Earthquake's 2 m"), Zones[0]->RadiusCm, 2.0f * M, 0.5f);
	return true;
}

// 2. -------------------------------------------------------------------------------------------------------------------

CATACLYSM_GROUND_STAR_TEST(FCataclysmGroundStarLayoutTest,
	"Cataclysm.GroundStar.TheRowAddsThreeEightMetreFissuresAHundredAndTwentyDegreesApartOneAlongTheAim")
{
	using namespace CataclysmGroundStarTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerCharacter* Caster = SpawnCaster(World, FVector::ZeroVector);
	FCataclysmWeaponSkill Earthquake;
	if (!TestNotNull(TEXT("set-up: a caster"), Caster) || !TestTrue(TEXT("set-up: Earthquake's row"), FindEarthquake(Earthquake)))
	{
		return false;
	}
	WearTheRow(Caster);
	if (!TestTrue(TEXT("set-up: Earthquake is cast"), CastAt(Caster, Earthquake, FVector::ZeroVector)))
	{
		return false;
	}
	const TArray<ACataclysmGroundZone*> Zones = ZonesOf(World, Caster);
	if (!TestEqual(TEXT("four ground patches"), Zones.Num(), 4) || !TestEqual(TEXT("one of them a circle"), CirclesIn(Zones), 1))
	{
		return false;
	}
	TestTrue(TEXT("the circle where Earthquake was cast (K1)"), Zones[0]->GetActorLocation().Size2D() < 1.0f);
	// HEADINGS, SORTED: -120, 0 and +120 degrees, the 0 along the aim.
	const float Expected[] = {-120.0f, 0.0f, 120.0f};
	for (int32 Each = 1; Each < 4; ++Each)
	{
		const ACataclysmGroundZone* Line = Zones[Each];
		const FString Which = FString::Printf(TEXT("fissure %d"), Each);
		TestTrue(*(Which + TEXT(" starts at the centre")), Line->GetActorLocation().Size2D() < 1.0f);
		TestEqual(*(Which + TEXT(" is 8 m long")), static_cast<float>((Line->FarEnd - Line->GetActorLocation()).Size2D()), 8.0f * M, 0.5f);
		TestEqual(*(Which + TEXT(" is as wide as the ground, 2 m either side")), Line->RadiusCm, 2.0f * M, 0.5f);
		TestEqual(*FString::Printf(TEXT("%s runs at %.0f degrees"), *Which, Expected[Each - 1]), HeadingOf(Line),
				  Expected[Each - 1], 0.1f);
	}
	return true;
}

// 3. -------------------------------------------------------------------------------------------------------------------

namespace CataclysmGroundStarTest
{
	/** What a cast's zones deal a sweep and how long they last: the circle first. Empty when the cast failed. */
	struct FZoneFigures
	{
		TArray<float> PerSweep;
		TArray<float> LastsSeconds;
	};

	FZoneFigures FiguresOfOneCast(bool bWearTheRow)
	{
		FZoneFigures Figures;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Figures;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmPlayerCharacter* Caster = SpawnCaster(World, FVector::ZeroVector);
		FCataclysmWeaponSkill Earthquake;
		if (!Caster || !FindEarthquake(Earthquake))
		{
			return Figures;
		}
		if (bWearTheRow)
		{
			WearTheRow(Caster);
		}
		if (!CastAt(Caster, Earthquake, FVector::ZeroVector))
		{
			return Figures;
		}
		for (const ACataclysmGroundZone* Zone : ZonesOf(World, Caster))
		{
			Figures.PerSweep.Add(Zone->DamagePerTick);
			Figures.LastsSeconds.Add(Zone->GetLifeSpan());
		}
		return Figures;
	}
}

CATACLYSM_GROUND_STAR_TEST(FCataclysmGroundStarFiguresTest,
	"Cataclysm.GroundStar.EachFissureDealsAndLastsWhatTheSkillsOwnGroundDoes")
{
	using namespace CataclysmGroundStarTest;
	const FZoneFigures Plain = FiguresOfOneCast(/*bWearTheRow=*/false);
	const FZoneFigures Worn = FiguresOfOneCast(/*bWearTheRow=*/true);
	if (!TestEqual(TEXT("set-up: a plain cast lays one patch"), Plain.PerSweep.Num(), 1)
		|| !TestEqual(TEXT("set-up: a cast under the row lays four"), Worn.PerSweep.Num(), 4)
		|| !TestTrue(*FString::Printf(TEXT("set-up: the plain circle deals something a sweep: %.3f"), Plain.PerSweep[0]),
					 Plain.PerSweep[0] > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("control: the circle under the row deals what the plain circle deals"), Worn.PerSweep[0],
			  Plain.PerSweep[0], 0.001f);
	TestEqual(TEXT("control: and lasts Earthquake's 5 s"), Worn.LastsSeconds[0], 5.0f, 0.01f);
	for (int32 Each = 1; Each < 4; ++Each)
	{
		TestEqual(*FString::Printf(TEXT("fissure %d deals the ground's own figure a sweep"), Each), Worn.PerSweep[Each],
				  Plain.PerSweep[0], 0.001f);
		TestEqual(*FString::Printf(TEXT("fissure %d lasts the ground's 5 s"), Each), Worn.LastsSeconds[Each], 5.0f, 0.01f);
	}
	return true;
}

// 4. -------------------------------------------------------------------------------------------------------------------

CATACLYSM_GROUND_STAR_TEST(FCataclysmGroundStarOnceASecondTest,
	"Cataclysm.GroundStar.AnEnemyInTheCircleAndEveryFissureIsSweptOnceNotFourTimes")
{
	using namespace CataclysmGroundStarTest;
	// ENEMY A STANDS 1 M ALONG +X AND 0.3 M TO THE SIDE, inside the circle and all three fissures: it is 1.04 m from
	// the centre, where the two other fissures begin. ENEMY B STANDS 5 M ALONG THE +120 DEGREE FISSURE, inside it alone,
	// the control that this fissure damages what stands in it.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	CataclysmTestWorld::FScopedCritRoll NoCriticalStrikes(100.0f);
	ACataclysmPlayerCharacter* Caster = SpawnCaster(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* A = SpawnEnemy(World, FVector(1.0f * M, 0.3f * M, 0.0f));
	const FVector AlongTheSecond = FVector(1.0f, 0.0f, 0.0f).RotateAngleAxis(120.0f, FVector::UpVector);
	ACataclysmEnemyCharacter* B = SpawnEnemy(World, AlongTheSecond * 5.0f * M);
	FCataclysmWeaponSkill Earthquake;
	if (!TestTrue(TEXT("set-up: a caster and two enemies"), Caster && A && B)
		|| !TestTrue(TEXT("set-up: Earthquake's row"), FindEarthquake(Earthquake)))
	{
		return false;
	}
	WearTheRow(Caster);
	if (!TestTrue(TEXT("set-up: Earthquake is cast"), CastAt(Caster, Earthquake, FVector::ZeroVector)))
	{
		return false;
	}
	const TArray<ACataclysmGroundZone*> Zones = ZonesOf(World, Caster);
	if (!TestEqual(TEXT("set-up: four ground patches"), Zones.Num(), 4))
	{
		return false;
	}
	// Zones: the circle, then -120, 0 and +120 degrees. THE +X FISSURE SWEEPS FIRST.
	const TArray<float> First = LostToOneSweepOfEach({Zones[2]}, {A, B});
	const TArray<float> Rest = LostToOneSweepOfEach({Zones[0], Zones[1], Zones[3]}, {A, B});
	AddInfo(FString::Printf(TEXT("GROUND STAR ONCE A SECOND: A lost %.3f to the +X fissure and %.3f to the other three; "
								 "B lost %.3f to the +120 degree fissure"),
							First[0], Rest[0], Rest[1]));
	TestTrue(TEXT("enemy A is damaged by the first patch of the cast that sweeps it"), First[0] > 0.0f);
	TestEqual(TEXT("and by none of the other three in the same second (K2)"), Rest[0], 0.0f, 0.001f);
	TestTrue(TEXT("control: the +120 degree fissure, among those three, damages enemy B, which stands in it alone"),
			 Rest[1] > 0.0f);
	return true;
}

// 5. -------------------------------------------------------------------------------------------------------------------

CATACLYSM_GROUND_STAR_TEST(FCataclysmGroundStarNoSelfMergeTest,
	"Cataclysm.GroundStar.WideFissuresOfOneCastStayThreeAndASecondCastMergesIntoTheFirst")
{
	using namespace CataclysmGroundStarTest;
	FCataclysmWeaponSkill Earthquake;
	if (!TestTrue(TEXT("set-up: Earthquake's row"), FindEarthquake(Earthquake)))
	{
		return false;
	}
	// K3: EARTHQUAKE'S OWN ROW WITH ITS GROUND RAISED TO 5 M EITHER SIDE, nothing else changed. Each 8 m fissure's
	// midpoint then lies 4 m out, and 4 m from where the other two start, so inside both: where lines of one cast
	// would merge. A large enough area increase reaches this too, since it widens the fissures and not their length (K5).
	FCataclysmWeaponSkill Wide = Earthquake;
	Wide.Params.GroundRadiusCm = 5.0f * M;
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmPlayerCharacter* Caster = SpawnCaster(World, FVector::ZeroVector);
		if (!TestNotNull(TEXT("set-up: a caster"), Caster))
		{
			return false;
		}
		WearTheRow(Caster);
		if (!TestTrue(TEXT("set-up: the wide strike is cast"), CastAt(Caster, Wide, FVector::ZeroVector)))
		{
			return false;
		}
		const TArray<ACataclysmGroundZone*> First = ZonesOf(World, Caster);
		if (!TestEqual(TEXT("one cast leaves four patches"), First.Num(), 4))
		{
			return false;
		}
		// THE CHECK REPORTS ITS OWN SCOPE: every fissure's midpoint is inside both other fissures, or this tests
		// nothing about K3.
		for (int32 Each = 1; Each < 4; ++Each)
		{
			const FVector Midpoint = (First[Each]->GetActorLocation() + First[Each]->FarEnd) * 0.5f;
			for (int32 Other = 1; Other < 4; ++Other)
			{
				if (Other != Each
					&& !TestTrue(*FString::Printf(TEXT("set-up: fissure %d's midpoint is inside fissure %d"), Each, Other),
								 First[Other]->Covers(Midpoint)))
				{
					return false;
				}
			}
			TestEqual(*FString::Printf(TEXT("fissure %d merged into nothing of its own cast (K3)"), Each),
					  First[Each]->MergesTaken, 0);
		}

		// AND A SECOND CAST ON THE SAME SPOT MERGES INTO THE FIRST, as ground of one skill does (ruled 2026-12-06; K7).
		if (!TestTrue(TEXT("set-up: the wide strike is cast again"), CastAt(Caster, Wide, FVector::ZeroVector)))
		{
			return false;
		}
		const TArray<ACataclysmGroundZone*> Second = ZonesOf(World, Caster);
		if (!TestEqual(TEXT("two casts on one spot leave four patches"), Second.Num(), 4))
		{
			return false;
		}
		for (int32 Each = 0; Each < 4; ++Each)
		{
			TestEqual(*FString::Printf(TEXT("patch %d of the second cast took over one of the first"), Each),
					  Second[Each]->MergesTaken, 1);
		}
	}

	// K5: 200% INCREASED AREA OF EFFECT, on Earthquake's own row, makes each fissure three times as wide and leaves it 8 m
	// long.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerCharacter* Caster = SpawnCaster(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: a caster"), Caster))
	{
		return false;
	}
	WearTheRow(Caster, {{UCataclysmItemModifiers::AreaOfEffectStat, 200.0f, ECataclysmStatBucket::Increased,
						 /*bInTheRowsScope=*/false, /*Base=*/100.0f}});
	if (!TestTrue(TEXT("set-up: Earthquake is cast"), CastAt(Caster, Earthquake, FVector::ZeroVector)))
	{
		return false;
	}
	const TArray<ACataclysmGroundZone*> Zones = ZonesOf(World, Caster);
	if (!TestEqual(TEXT("one cast under the area increase leaves four patches"), Zones.Num(), 4))
	{
		return false;
	}
	for (int32 Each = 1; Each < 4; ++Each)
	{
		TestEqual(*FString::Printf(TEXT("fissure %d is as long as its row states, 8 m (K5)"), Each),
				  static_cast<float>((Zones[Each]->FarEnd - Zones[Each]->GetActorLocation()).Size2D()), LengthMetres * M, 1.0f);
		TestEqual(*FString::Printf(TEXT("and fissure %d is three times as wide (K5)"), Each), Zones[Each]->RadiusCm,
				  3.0f * Earthquake.Params.GroundRadiusCm, 1.0f);
	}
	return true;
}

// 6. -------------------------------------------------------------------------------------------------------------------

CATACLYSM_GROUND_STAR_TEST(FCataclysmGroundStarOnlyOneTest,
	"Cataclysm.GroundStar.UnderOnlyOnePersistentAreaTheNewestCastsCircleAndFissuresAllStay")
{
	using namespace CataclysmGroundStarTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerCharacter* Caster = SpawnCaster(World, FVector::ZeroVector);
	FCataclysmWeaponSkill Earthquake;
	if (!TestNotNull(TEXT("set-up: a caster"), Caster) || !TestTrue(TEXT("set-up: Earthquake's row"), FindEarthquake(Earthquake)))
	{
		return false;
	}
	WearTheRow(Caster, {{UCataclysmDamageCalculation::OnlyOnePersistentAreaStat, 1.0f, ECataclysmStatBucket::Flat,
						 /*bInTheRowsScope=*/false}});
	const FVector Far(30.0f * M, 0.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: Earthquake is cast"), CastAt(Caster, Earthquake, FVector::ZeroVector)))
	{
		return false;
	}
	TestEqual(TEXT("the first cast's circle and three fissures all stay (K4)"), ZonesOf(World, Caster).Num(), 4);
	if (!TestTrue(TEXT("set-up: Earthquake is cast 30 m away"), CastAt(Caster, Earthquake, Far)))
	{
		return false;
	}
	const TArray<ACataclysmGroundZone*> Left = ZonesOf(World, Caster);
	if (!TestEqual(TEXT("after a second cast, four still stand"), Left.Num(), 4))
	{
		return false;
	}
	for (const ACataclysmGroundZone* Zone : Left)
	{
		TestTrue(TEXT("each of them the second cast's, which began 30 m away"),
				 FVector::Dist2D(Zone->GetActorLocation(), Far) < 1.0f);
	}
	return true;
}

// 7. -------------------------------------------------------------------------------------------------------------------

namespace CataclysmGroundStarTest
{
	/** The caster's Fervour full, so Colossus's share is the whole of its 25-to-100 line. */
	void FillFervour(const AActor* Caster)
	{
		SetAttribute(Caster, UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
		SetAttribute(Caster, UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
	}

	/** Colossus's cast at `Landing`, made as `UCataclysmAbilitySystemComponent::CastEarthquakeByFervour`'s timer makes it. */
	bool ColossusAt(AActor* Caster, const FVector& Landing, float Share)
	{
		FCataclysmWeaponSkill Earthquake;
		return FindEarthquake(Earthquake)
			&& UCataclysmTriggeredSkill::Trigger(Caster, Earthquake, Landing, /*DamageShare=*/Share, /*bPaysCost=*/false,
												 /*CastFrom=*/&Landing, /*CastBy=*/nullptr, /*RadiusShare=*/Share);
	}

	/** The coordinating session's four figures for one wearer, with the row or without it. Ruled 2026-12-10. */
	struct FColossusFigures
	{
		bool bMade = false;
		float AlongAFissure = -1.0f;
		float OnTheRing = -1.0f;
		float AtTheLanding = -1.0f;
		int32 LiveAfterFiveOnOnePoint = -1;
		int32 LiveAfterFiveAlongALine = -1;
	};

	/** Live patches after five Colossus casts, each `StepCm` further along +X. */
	int32 LiveAfterFiveCasts(bool bWearTheRow, float StepCm)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return -1;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmPlayerCharacter* Caster = SpawnCaster(World, FVector::ZeroVector);
		if (!Caster)
		{
			return -1;
		}
		FillFervour(Caster);
		if (bWearTheRow)
		{
			WearTheRow(Caster);
		}
		const float Share = SystemOf(Caster) ? SystemOf(Caster)->ColossusShare(25.0f) : 1.0f;
		// FIVE LANDINGS. The world's clock does not move, so every patch is still alive, as five landings a second
		// apart leave all five within Earthquake's 5 s.
		for (int32 Landing = 0; Landing < 5; ++Landing)
		{
			if (!ColossusAt(Caster, FVector(Landing * StepCm, 0.0f, 0.0f), Share))
			{
				return -1;
			}
		}
		return ZonesOf(World, Caster).Num();
	}

	FColossusFigures ReadColossus(bool bWearTheRow)
	{
		FColossusFigures Read;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Read;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		CataclysmTestWorld::FScopedCritRoll NoCriticalStrikes(100.0f);
		ACataclysmPlayerCharacter* Caster = SpawnCaster(World, FVector::ZeroVector);
		// EIGHT ON A 5 M RING, the first along +X, which is where the first fissure runs; AND ONE AT THE LANDING,
		// 0.3 m off it so it is not on a ring line.
		TArray<AActor*> Ring;
		for (int32 Each = 0; Each < 8; ++Each)
		{
			Ring.Add(SpawnEnemy(World, FVector(5.0f * M, 0.0f, 0.0f).RotateAngleAxis(45.0f * Each, FVector::UpVector)));
		}
		AActor* AtTheLanding = SpawnEnemy(World, FVector(0.3f * M, 0.0f, 0.0f).RotateAngleAxis(22.5f, FVector::UpVector));
		if (!Caster || !AtTheLanding)
		{
			return Read;
		}
		for (const AActor* Each : Ring)
		{
			if (!Each)
			{
				return Read;
			}
		}
		FillFervour(Caster);
		if (bWearTheRow)
		{
			WearTheRow(Caster);
		}
		const float Share = SystemOf(Caster) ? SystemOf(Caster)->ColossusShare(25.0f) : 1.0f;
		if (!ColossusAt(Caster, FVector::ZeroVector, Share))
		{
			return Read;
		}
		TArray<AActor*> Everyone = Ring;
		Everyone.Add(AtTheLanding);
		// ONE SWEEP OF EVERY PATCH IS ONE SECOND OF GROUND.
		const TArray<float> Lost = LostToOneSweepOfEach(ZonesOf(World, Caster), Everyone);
		Read.AlongAFissure = Lost[0];
		Read.OnTheRing = 0.0f;
		for (int32 Each = 0; Each < 8; ++Each)
		{
			Read.OnTheRing += Lost[Each];
		}
		Read.AtTheLanding = Lost[8];
		Read.bMade = true;
		return Read;
	}

	/** The four figures: three from one world, then the patch counts, each from a world of its own made after it. */
	FColossusFigures ReadColossusAndCount(bool bWearTheRow)
	{
		FColossusFigures Read = ReadColossus(bWearTheRow);
		Read.LiveAfterFiveOnOnePoint = LiveAfterFiveCasts(bWearTheRow, 0.0f);
		Read.LiveAfterFiveAlongALine = LiveAfterFiveCasts(bWearTheRow, 8.0f * M);
		return Read;
	}
}

CATACLYSM_GROUND_STAR_TEST(FCataclysmGroundStarColossusTest,
	"Cataclysm.GroundStar.ColossussEarthquakeOpensTheStarAndPrintsWhatItAddsAtALanding")
{
	using namespace CataclysmGroundStarTest;

	// COLOSSUS ITSELF FIRST: `CastEarthquakeByFervour`, whose cast waits for the next tick, which the timer manager is
	// then given, with the frame counter moved first so the manager does not refuse a second tick in one frame.
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmPlayerCharacter* Caster = SpawnCaster(World, FVector::ZeroVector);
		if (!TestNotNull(TEXT("set-up: a caster"), Caster) || !TestNotNull(TEXT("set-up: its ability system"), SystemOf(Caster)))
		{
			return false;
		}
		FillFervour(Caster);
		WearTheRow(Caster);
		TestEqual(TEXT("set-up: a full pool casts at a share of 1"), SystemOf(Caster)->ColossusShare(25.0f), 1.0f, 0.0001f);
		if (!TestTrue(TEXT("Colossus casts"), SystemOf(Caster)->CastEarthquakeByFervour(25.0f)))
		{
			return false;
		}
		++GFrameCounter;
		World->GetTimerManager().Tick(0.1f);
		const TArray<ACataclysmGroundZone*> Zones = ZonesOf(World, Caster);
		TestEqual(TEXT("and its Earthquake opens the star: a circle and three fissures (K6)"), Zones.Num(), 4);
		TestEqual(TEXT("one of them a circle"), CirclesIn(Zones), 1);
	}

	// AND AT A SHARE BELOW ONE, THE FISSURES ARE SHORTER BY IT. An empty pool casts at 0.25: 2 m fissures.
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmPlayerCharacter* Caster = SpawnCaster(World, FVector::ZeroVector);
		if (!TestNotNull(TEXT("set-up: a caster"), Caster))
		{
			return false;
		}
		WearTheRow(Caster);
		if (!TestTrue(TEXT("set-up: Colossus's cast at a share of 0.25"), ColossusAt(Caster, FVector::ZeroVector, 0.25f)))
		{
			return false;
		}
		const TArray<ACataclysmGroundZone*> Zones = ZonesOf(World, Caster);
		if (TestEqual(TEXT("a quarter-share cast still opens three fissures"), Zones.Num(), 4))
		{
			TestEqual(TEXT("each a quarter of 8 m long (K6)"), static_cast<float>((Zones[1]->FarEnd - Zones[1]->GetActorLocation()).Size2D()),
					  2.0f * M, 0.5f);
		}
	}

	// THE FOUR FIGURES THE COORDINATING SESSION JUDGES BEFORE THE PULL REQUEST OPENS (accepted 2026-12-10).
	const FColossusFigures Without = ReadColossusAndCount(/*bWearTheRow=*/false);
	const FColossusFigures With = ReadColossusAndCount(/*bWearTheRow=*/true);
	if (!TestTrue(TEXT("set-up: both readings were made"), Without.bMade && With.bMade))
	{
		return false;
	}
	AddInfo(FString::Printf(
		TEXT("COLOSSUS STAR FIGURES (without -> with the row): (a) ground damage a second 5 m along a fissure %.3f -> "
			 "%.3f; (b) ground damage a second to 8 enemies on a 5 m ring %.3f -> %.3f; (c) ground damage a second at the "
			 "landing %.3f -> %.3f; (d) live patches after 5 landings on one point %d -> %d, and 8 m apart along a line "
			 "%d -> %d"),
		Without.AlongAFissure, With.AlongAFissure, Without.OnTheRing, With.OnTheRing, Without.AtTheLanding,
		With.AtTheLanding, Without.LiveAfterFiveOnOnePoint, With.LiveAfterFiveOnOnePoint, Without.LiveAfterFiveAlongALine,
		With.LiveAfterFiveAlongALine));
	TestEqual(TEXT("(a) without the row nothing 5 m out takes ground damage"), Without.AlongAFissure, 0.0f, 0.001f);
	TestTrue(TEXT("(a) with it, the enemy 5 m along a fissure does"), With.AlongAFissure > 0.0f);
	TestEqual(TEXT("(c) at the landing, the row adds nothing: once a second between the patches (K2)"),
			  With.AtTheLanding, Without.AtTheLanding, 0.001f);
	return true;
}

// 8. -------------------------------------------------------------------------------------------------------------------

CATACLYSM_GROUND_STAR_TEST(FCataclysmGroundStarScopeTest,
	"Cataclysm.GroundStar.AWarhammerStrikeThatIsNotHeavyLaysNoStar")
{
	using namespace CataclysmGroundStarTest;
	// EARTHQUAKE'S OWN ROW TWICE, ONE COPY WITH ITS SLOT TAG TURNED TO `Slot.Special`. The row requires `Slot.Heavy`.
	FCataclysmWeaponSkill Heavy;
	if (!TestTrue(TEXT("set-up: Earthquake's row"), FindEarthquake(Heavy)))
	{
		return false;
	}
	FCataclysmWeaponSkill Special = Heavy;
	Special.Tags.RemoveTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Slot.Heavy")), /*ErrorIfNotFound=*/false));
	Special.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Slot.Special")), /*ErrorIfNotFound=*/false));
	Special.Slot = ECataclysmAbilitySlot::Special;
	if (!TestTrue(TEXT("set-up: Earthquake's row carries Slot.Heavy"),
				  Heavy.Tags.HasTagExact(FGameplayTag::RequestGameplayTag(FName(TEXT("Slot.Heavy")), false)))
		|| !TestFalse(TEXT("set-up: and its copy does not"),
					  Special.Tags.HasTagExact(FGameplayTag::RequestGameplayTag(FName(TEXT("Slot.Heavy")), false))))
	{
		return false;
	}
	for (const bool bHeavy : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmPlayerCharacter* Caster = SpawnCaster(World, FVector::ZeroVector);
		if (!TestNotNull(TEXT("set-up: a caster"), Caster))
		{
			return false;
		}
		WearTheRow(Caster);
		if (!TestTrue(TEXT("set-up: the strike is cast"), CastAt(Caster, bHeavy ? Heavy : Special, FVector::ZeroVector)))
		{
			return false;
		}
		TestEqual(bHeavy ? TEXT("control: the Heavy strike lays its circle and three fissures")
						 : TEXT("the same strike in the Special slot lays its circle alone"),
				  ZonesOf(World, Caster).Num(), bHeavy ? 4 : 1);
	}
	return true;
}

#undef CATACLYSM_GROUND_STAR_TEST

#endif // WITH_AUTOMATION_TESTS
