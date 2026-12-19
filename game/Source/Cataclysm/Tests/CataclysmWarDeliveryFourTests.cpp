// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The fourth batch of War skill enchantments that change how a skill is delivered, approved by the coordinating session
 * on 2026-12-19 (code only: no item rolls them until the design workbook's rows are written):
 *
 * - WAR-AXE-M-4, "Enemies your Headlong Charge knocks aside are thrown into one another: each one they land on takes 50%
 *   of the hit and is knocked back as well". `knockback_throws_into_others_percent`, Molten Crush's stat, at 50.
 * - WAR-GAX-H-1, "Using Sundering Arc while your Spinning Axe is in flight pulls the axe back into your hands at once, and
 *   the arc reaches as far as the axe was from you, up to 12 metres". `strike_recalls_the_thrown_axe_metres`.
 * - WAR-SHD-P-2, "Your Braced Guard's store is spread over your next 3 non-spell hits, a third on each, instead of riding
 *   one". `buff_store_spread_over_hits`.
 * - WAR-FST-P-1, "While Iron Skin runs, each time it turns a stagger into its bonus damage, it also releases a 4 metre
 *   shockwave that staggers enemies for 1 second". `buff_stagger_shockwave_metres`.
 * - WAR-2HXB-P-4, "Fortify no longer has a duration and no longer stops you moving: it lasts until you move or are moved,
 *   by any means, and its cooldown starts when it ends". `buff_lasts_until_you_move`.
 *
 * All under `Cataclysm.WarDeliveryFour.`. EACH SKILL IS ITS `game/Data/WeaponSkills.csv` SHAPE AND TAG CELLS, VERBATIM,
 * except Headlong Charge's shape, which drops its bleed and its growth with distance as `Cataclysm.ChargeKnocksAside.`'s
 * does, so every hit of a lane is the same size. Each row is scoped by the skill's weapon, element and slot, as the
 * workbook's row will be. The helpers are `CataclysmWarDeliveryThreeTests.cpp`'s, in a namespace of this file's own,
 * since a unity build joins .cpp files.
 */
namespace CataclysmWarDeliveryFourTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 80.0f * M;

	constexpr const TCHAR* HeadlongShape = TEXT("Mode=Charge; Range=10; Radius=2; Duration=1; Knockback=2");
	constexpr const TCHAR* HeadlongTags = TEXT("Item.Weapon.Axe, Element.War, Type.Strike, Type.Melee, Keyword.DoT.Bleed, "
											   "Keyword.CC, Keyword.Charge, Slot.Movement");
	constexpr const TCHAR* HeadlongRowTags = TEXT("Item.Weapon.Axe, Element.War, Slot.Movement");

	constexpr const TCHAR* SunderingArcCell = TEXT("Radius=4; Angle=120; Ailment=Bleed; MoreAgainstHeavilyArmoured=20");
	constexpr const TCHAR* SunderingArcTags = TEXT("Item.Weapon.Greataxe, Element.War, Type.AOE.PointBlank, Type.Strike, "
												   "Type.Melee, Keyword.DoT.Bleed, Stat.Defense.Armor, Slot.Heavy");
	constexpr const TCHAR* SunderingArcRowTags = TEXT("Item.Weapon.Greataxe, Element.War, Slot.Heavy");

	constexpr const TCHAR* SpinningAxeCell = TEXT("Range=12; Radius=1.5; Pierce=99; Returns=1; Speed=1800; Ailment=Bleed");
	constexpr const TCHAR* SpinningAxeTags = TEXT("Item.Weapon.Greataxe, Element.War, Type.Projectile, Keyword.DoT.Bleed, "
												  "Type.Ranged, Slot.Special");

	constexpr const TCHAR* BracedGuardCell =
		TEXT("Duration=3; Grants=block_chance:flat:100; StoresBlockedDamage=1; StoreCapPercent=200");
	constexpr const TCHAR* BracedGuardTags =
		TEXT("Item.Weapon.Shield, Element.War, Stat.Defense.Block, Stat.Offense.Global, Type.Buff, Slot.Support");
	constexpr const TCHAR* BracedGuardRowTags = TEXT("Item.Weapon.Shield, Element.War, Slot.Support");

	constexpr const TCHAR* IronSkinCell =
		TEXT("Duration=10; Grants=armor:increased:30,debuff_duration_taken:increased:-60:scope=State.Staggered; "
			 "StaggerBecomesDamage=10; StaggerBecomesDamageSeconds=3");
	constexpr const TCHAR* IronSkinTags =
		TEXT("Item.Weapon.Fist, Element.War, Stat.Defense.Armor, Stat.Offense.Global, Type.Buff, Slot.Support");
	constexpr const TCHAR* IronSkinRowTags = TEXT("Item.Weapon.Fist, Element.War, Slot.Support");

	constexpr const TCHAR* FortifyCell =
		TEXT("Duration=10; Grants=armor:increased:25,damage:increased:20:scope=Element.War,attack_speed:increased:50,"
			 "cannot_walk:flat:1");
	constexpr const TCHAR* FortifyTags =
		TEXT("Item.Weapon.2HCrossbow, Element.War, Stat.Defense.Armor, Stat.Offense.Global, Type.Buff, Slot.Support");
	constexpr const TCHAR* FortifyRowTags = TEXT("Item.Weapon.2HCrossbow, Element.War, Slot.Support");

	/** One flat stat line a body carries, scoped by a tag cell. */
	struct FRow
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
	};

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/**
	 * A character on `Team`'s side at `Where`, facing +X, with `Health`, 100 attack damage for the user and a mana pool,
	 * and no critical strikes. ITS BRAIN STOPPED (`Brain->UnPossess()`), as batch 2's tests found a user's must be, so no
	 * blow lands that no skill dealt; every enemy's too.
	 */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(Health);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
			if (AController* Brain = Made->GetController())
			{
				Brain->UnPossess();
			}
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			}
		}
		return Made;
	}

	ACataclysmEnemyCharacter* UserAt(UWorld* World, const FVector& Where)
	{
		return BodyAt(World, Where, ECataclysmTeam::Players);
	}

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		return BodyAt(World, Where, ECataclysmTeam::Monsters);
	}

	/** What `Actor` has lost: its maximum health less its health. */
	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	float ManaOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute()) : -1.0f;
	}

	/** Every row in `Rows` on `Who`, at once, since setting the inputs replaces what was set before. No base. */
	void Carry(const AActor* Who, std::initializer_list<FRow> Rows)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const FRow& Each : Rows)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Each.Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Each.Tags);
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Each.Stat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** A skill of class `T` on `Who` in `Slot`, given this cell, these tags, this name and this percent, or null. */
	template <typename T>
	T* Grant(const AActor* Who, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name,
			 float DamagePercent = 100.0f)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle =
			System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, const_cast<AActor*>(Who));
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = Name;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			Granted->DamagePercentOverride = DamagePercent;
			Granted->FervourCostOverride = 0.0f;
		}
		return Granted;
	}

	bool Use(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System && Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/** Use `Skill` aimed at `Point`, through an `ATargetPoint` set as its `ClickedTarget`. */
	bool UseAimedAt(const AActor* Who, UCataclysmSkillTemplate* Skill, const FVector& Point)
	{
		UWorld* World = Who ? Who->GetWorld() : nullptr;
		ATargetPoint* There = World ? World->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator) : nullptr;
		if (!Skill || !There)
		{
			return false;
		}
		Skill->ClickedTarget = There;
		return Use(Who, Skill);
	}

	/** The key let go and pressed again while `Skill` runs, the path a second key press takes (batch 3's `PressAgain`). */
	void PressAgain(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		FGameplayAbilitySpec* Spec =
			System && Skill ? System->FindAbilitySpecFromHandle(Skill->GetCurrentAbilitySpecHandle()) : nullptr;
		if (Spec)
		{
			System->AbilitySpecInputReleased(*Spec);
			System->AbilitySpecInputPressed(*Spec);
		}
	}

	/** The seconds left on the cooldown kept under `Slot`'s tag on `Who`, or nought for none. */
	float CooldownLeft(const AActor* Who, ECataclysmAbilitySlot Slot)
	{
		const UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(Slot);
		if (!System || !Tag.IsValid())
		{
			return 0.0f;
		}
		float Longest = 0.0f;
		for (const TPair<float, float>& Wait : System->GetActiveEffectsTimeRemainingAndDuration(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag))))
		{
			Longest = FMath::Max(Longest, Wait.Key);
		}
		return Longest;
	}

	/** Whether the buff's own stat lines hold a line on `Stat` now: what `LayGrants` laid and `EndAbility` has not lifted. */
	bool BuffLineOn(const AActor* Who, const TCHAR* Stat)
	{
		const UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System && System->SkillBuffStatModifiers().Contains(FName(Stat));
	}

	/** Fly `Shot` in sixtieths of a second until it stands `Cm` from `From` along the ground, or it has finished. */
	void FlyOutTo(ACataclysmProjectile* Shot, const FVector& From, float Cm)
	{
		for (int32 Steps = 0; Shot && Steps < 900 && !Shot->bFinished
			 && FVector::Dist2D(Shot->GetActorLocation(), From) < Cm;
			 ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
		}
	}
}

// ==========================================================================
// WAR-AXE-M-4: Headlong Charge throws what it knocks aside into others.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarDeliveryFourHeadlongChargeTest,
	"Cataclysm.WarDeliveryFour.HeadlongChargeThrowsWhatItKnocksAsideIntoOthersForHalfTheHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Headlong Charge, 10 m east, walked 25 cm a step as `Cataclysm.ChargeKnocksAside.` walks it, with an enemy on its line
 * 3 m out that it knocks aside to +Y, and an enemy on the line 7 m out.
 *
 * - LANE 0, THE ROW AT 50: a third enemy stands beside the lane at (3 m, 2.9 m), outside the charge's 2 m radius, where
 *   the first lands. It takes one chained hit, half the blow the charge sent, and no charge hit; the chain struck exactly
 *   one. The two on the line each lose one charge hit.
 * - LANE 1, THE ROW, THE CASE TO WATCH FOR A DOUBLE STRIKE: the third enemy stands INSIDE the lane at (3.5 m, 1.4 m),
 *   ahead of the first, so the first lands on it before the charge reaches it. It is struck at most once in all (the
 *   coordinating session, 2026-12-19: "if the test shows an enemy struck twice, report before fixing"). THE FIRST WINDOW
 *   MEASURED (2026-12-19): the first enemy's push aside stops against that enemy's body, inside the lane, and the
 *   charge goes no further, so the enemy on the line 7 m out is not struck. That is the knock aside rule of 2026-12-13
 *   (a push that is stopped short leaves its enemy where it stopped), not the row, which LANE 3 shows.
 * - LANE 2, THE CONTROL, NO ROW: the enemy beside the lane loses nothing and the chain strikes none.
 * - LANE 3, THE CONTROL ON LANE 1'S GROUND, NO ROW: the chain strikes none, the first enemy stops where lane 1's
 *   stopped, within 5 cm, and the enemy on the line 7 m out loses what lane 1's lost. So the row does not change where
 *   the charge stops.
 */
bool FCataclysmWarDeliveryFourHeadlongChargeTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryFourTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FVector Beside[] = {FVector(3.0f * M, 2.9f * M, 0.0f), FVector(3.5f * M, 1.4f * M, 0.0f),
							  FVector(3.0f * M, 2.9f * M, 0.0f), FVector(3.5f * M, 1.4f * M, 0.0f)};
	// LANE 1 AND LANE 3, THE SAME GROUND WITH AND WITHOUT THE ROW: where the first enemy stopped, and what the enemy on the
	// line 7 m out lost.
	FVector FirstStopped[4];
	float FurtherLost[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* Charger = UserAt(World, Origin);
		ACataclysmEnemyCharacter* First = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* LandedOn = EnemyAt(World, Origin + Beside[Lane]);
		ACataclysmEnemyCharacter* Further = EnemyAt(World, Origin + FVector(7.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a charger and three enemies"), Charger && First && LandedOn && Further))
		{
			return false;
		}
		const bool bRow = Lane == 0 || Lane == 1;
		if (bRow)
		{
			Carry(Charger, {{UCataclysmSkillTemplate::KnockbackThrowsIntoOthersPercentStat, 50.0f, HeadlongRowTags}});
		}
		UCataclysmMovementSkill* Move = Grant<UCataclysmMovementSkill>(
			Charger, ECataclysmAbilitySlot::Movement, HeadlongShape, HeadlongTags, TEXT("Headlong Charge"));
		if (!TestNotNull(TEXT("set-up: Headlong Charge"), Move))
		{
			return false;
		}
		Move->bFreeRepeat = true;
		Move->FreeRepeatAim = Origin + FVector(10.0f * M, 0.0f, 0.0f);
		if (!TestTrue(TEXT("set-up: it is used"), Use(Charger, Move)))
		{
			return false;
		}
		for (int32 Step = 0; Step < 40; ++Step)
		{
			UCataclysmMovement::MoveWithoutSticking(Charger, FVector(25.0f, 0.0f, 0.0f));
			Move->AdvanceOneStep();
		}
		const FVector FirstAt = First->GetActorLocation() - Origin;
		const FVector LandedOnAt = LandedOn->GetActorLocation() - Origin;
		AddInfo(FString::Printf(TEXT("LANE %d: first lost %.2f ended (%.0f, %.0f); landed on lost %.2f ended (%.0f, %.0f); "
									 "further lost %.2f; sent %.2f, chained %.2f, chain struck %d"),
								Lane, LostBy(First), FirstAt.X, FirstAt.Y, LostBy(LandedOn), LandedOnAt.X, LandedOnAt.Y,
								LostBy(Further), Move->LastThrowingBlowSent, Move->LastThrownIntoOthersHit,
								Move->ThrownIntoOthersStruck));
		const float OneHit = LostBy(First);
		if (!TestTrue(FString::Printf(TEXT("LANE %d set-up: the charge struck the first enemy (%.2f)"), Lane, OneHit),
					  OneHit > 0.0f))
		{
			return false;
		}
		FirstStopped[Lane] = FirstAt;
		FurtherLost[Lane] = LostBy(Further);
		// WHERE THE PUSH ASIDE IS CLEAR (lanes 0 and 2), the first is knocked out of the lane and the charge goes on.
		if (Lane == 0 || Lane == 2)
		{
			TestTrue(FString::Printf(TEXT("LANE %d: the first was knocked aside"), Lane), FirstAt.Y > 1.0f * M);
			TestEqual(FString::Printf(TEXT("LANE %d: the enemy further on the line is struck once, as the first is"), Lane),
					  LostBy(Further), OneHit, OneHit * 0.02f);
		}
		if (!bRow)
		{
			TestEqual(FString::Printf(TEXT("CONTROL LANE %d: and the chain strikes none"), Lane), Move->ThrownIntoOthersStruck,
					  0);
			if (Lane == 2)
			{
				TestEqual(TEXT("CONTROL LANE 2: with no row the enemy beside the lane loses nothing"), LostBy(LandedOn),
						  0.0f);
			}
			continue;
		}
		TestEqual(FString::Printf(TEXT("LANE %d: the chained hit is half what the charge sent"), Lane),
				  Move->LastThrownIntoOthersHit, Move->LastThrowingBlowSent * 0.5f, 0.01f);
		TestEqual(FString::Printf(TEXT("LANE %d: the chain struck the one enemy the first landed on"), Lane),
				  Move->ThrownIntoOthersStruck, 1);
		TestTrue(FString::Printf(TEXT("LANE %d: the enemy landed on lost something"), Lane), LostBy(LandedOn) > 0.0f);
		TestTrue(FString::Printf(TEXT("LANE %d: NOBODY IS STRUCK TWICE: the enemy landed on lost no more than a charge hit "
									  "(%.2f of %.2f)"),
								 Lane, LostBy(LandedOn), OneHit),
				 LostBy(LandedOn) <= OneHit * 1.02f);
		if (Lane == 0)
		{
			TestTrue(FString::Printf(TEXT("LANE 0: and about half of one, the chained hit alone (%.2f of %.2f)"),
									 LostBy(LandedOn), OneHit),
					 LostBy(LandedOn) >= OneHit * 0.4f && LostBy(LandedOn) <= OneHit * 0.6f);
			TestTrue(TEXT("LANE 0: and it was knocked back, away from the lane"), LandedOnAt.Y > Beside[0].Y + 0.5f * M);
		}
	}

	// THE ROW DOES NOT CHANGE WHERE THE CHARGE STOPS: lane 1 against lane 3, the same ground with no row.
	TestTrue(FString::Printf(TEXT("LANE 1 AND LANE 3: the first enemy stops in the same place, with and without the row "
								  "((%.0f, %.0f) and (%.0f, %.0f))"),
							 FirstStopped[1].X, FirstStopped[1].Y, FirstStopped[3].X, FirstStopped[3].Y),
			 FVector::Dist2D(FirstStopped[1], FirstStopped[3]) <= 5.0f);
	TestEqual(TEXT("LANE 1 AND LANE 3: and the enemy on the line 7 m out loses the same"), FurtherLost[1], FurtherLost[3],
			  0.01f);
	return true;
}

// ==========================================================================
// WAR-GAX-H-1: Sundering Arc recalls the Spinning Axe and reaches as far as it was.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarDeliveryFourSunderingArcTest,
	"Cataclysm.WarDeliveryFour.SunderingArcRecallsTheSpinningAxeAndReachesAsFarAsItWasUpToTwelveMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A user throws Spinning Axe east, then swings Sundering Arc east (its 120 degree cone, 4 m).
 *
 * - LANE 0, THE ROW AT 12, THE AXE FLOWN 8 M OUT: the axe's flight ends at the press and the arc strikes an enemy 7 m out,
 *   50 degrees off its line, and not one 9.5 m out, 30 degrees to the other side.
 * - LANE 1, THE ROW, THE AXE MOVED 20 M OUT BY THE TEST: the reach is capped at 12 m; an enemy 11 m out is struck and one
 *   13 m out is not.
 * - LANE 2, THE ROW, NO AXE THROWN: the arc reaches its own 4 m; an enemy 3 m out is struck, one 6 m out is not.
 * - LANE 3, THE CONTROL, NO ROW, THE AXE FLOWN 8 M OUT: the axe flies on, the enemy 7 m out is not struck and the one 3 m
 *   out is.
 *
 * The near enemies stand 50 degrees off the axe's line and the far ones 30 degrees, at least 2.3 m from it, so the axe's
 * own flight, 1.5 m wide each side, strikes none: every near enemy loses what lane 2's loses, where no axe is thrown.
 * (The first window, 2026-12-19, had the near enemies at 30 degrees, and the control's 3 m one, 1.5 m from the line,
 * lost 200, struck by the axe as well as the arc.)
 */
bool FCataclysmWarDeliveryFourSunderingArcTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryFourTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// At `Metres` from the user, `Degrees` off east.
	auto Off = [](float Metres, float Degrees)
	{
		const float Radians = FMath::DegreesToRadians(Degrees);
		return FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0f) * Metres * M;
	};
	struct FLane
	{
		bool bRow;
		bool bThrows;
		float AxeMetres;
		float NearMetres;
		float FarMetres;
		float Reach;
	};
	const FLane Lanes[] = {
		{true, true, 8.0f, 7.0f, 9.5f, -1.0f},
		{true, true, 20.0f, 11.0f, 13.0f, 1200.0f},
		{true, false, 0.0f, 3.0f, 6.0f, 0.0f},
		{false, true, 8.0f, 3.0f, 7.0f, 0.0f},
	};
	float NearLost[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		const FLane& Is = Lanes[Lane];
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Near = EnemyAt(World, Origin + Off(Is.NearMetres, 50.0f));
		ACataclysmEnemyCharacter* Far = EnemyAt(World, Origin + Off(Is.FarMetres, -30.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && Near && Far))
		{
			return false;
		}
		if (Is.bRow)
		{
			Carry(User, {{UCataclysmStrikeSkill::StrikeRecallsTheThrownAxeMetresStat, 12.0f, SunderingArcRowTags}});
		}
		UCataclysmProjectileSkill* Axe = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Special, SpinningAxeCell, SpinningAxeTags, TEXT("Spinning Axe"));
		UCataclysmStrikeSkill* Arc = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, SunderingArcCell, SunderingArcTags, TEXT("Sundering Arc"));
		if (!TestTrue(TEXT("set-up: Spinning Axe and Sundering Arc"), Axe && Arc))
		{
			return false;
		}
		ACataclysmProjectile* Shot = nullptr;
		float AxeCm = 0.0f;
		if (Is.bThrows)
		{
			if (!TestTrue(TEXT("set-up: the axe is thrown"), UseAimedAt(User, Axe, Origin + FVector(12.0f * M, 0.0f, 0.0f))))
			{
				return false;
			}
			Shot = Axe->InFlight;
			if (!TestNotNull(TEXT("set-up: the axe is in flight"), Shot))
			{
				return false;
			}
			if (Is.AxeMetres > 12.0f)
			{
				Shot->SetActorLocation(Origin + FVector(Is.AxeMetres * M, 0.0f, Shot->GetActorLocation().Z));
			}
			else
			{
				FlyOutTo(Shot, Origin, Is.AxeMetres * M);
			}
			AxeCm = static_cast<float>(FVector::Dist2D(Shot->GetActorLocation(), Origin));
			if (!TestTrue(FString::Printf(TEXT("LANE %d set-up: the axe is out %.0f cm and still flying"), Lane, AxeCm),
						  !Shot->bFinished && AxeCm >= Is.AxeMetres * M - 1.0f))
			{
				return false;
			}
		}
		if (!TestTrue(TEXT("set-up: Sundering Arc is swung east"), UseAimedAt(User, Arc, Origin + FVector(5.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("LANE %d: axe out %.0f cm; recalled %d, reach %.0f cm; near lost %.2f, far lost %.2f"),
								Lane, AxeCm, Arc->bAxeRecalledThisUse ? 1 : 0, Arc->SwingReachCm(), LostBy(Near),
								LostBy(Far)));
		if (Is.bRow && Is.bThrows)
		{
			TestTrue(FString::Printf(TEXT("LANE %d: THE AXE IS RECALLED: its flight has ended"), Lane), Shot->bFinished);
			TestTrue(FString::Printf(TEXT("LANE %d: for the recall"), Lane), Arc->bAxeRecalledThisUse);
			TestEqual(FString::Printf(TEXT("LANE %d: the arc reaches %s"), Lane,
									  Is.Reach > 0.0f ? TEXT("12 m, the cap") : TEXT("as far as the axe was")),
					  Arc->SwingReachCm(), Is.Reach > 0.0f ? Is.Reach : AxeCm, 1.0f);
		}
		else if (Is.bRow)
		{
			TestFalse(TEXT("LANE 2: with no axe out nothing is recalled"), Arc->bAxeRecalledThisUse);
			TestEqual(TEXT("LANE 2: and the arc reaches its own 4 m"), Arc->SwingReachCm(), 400.0f, 1.0f);
		}
		else
		{
			TestFalse(TEXT("CONTROL: with no row the axe flies on"), Shot->bFinished);
			TestFalse(TEXT("CONTROL: and nothing is recalled"), Arc->bAxeRecalledThisUse);
			TestEqual(TEXT("CONTROL: the arc reaches its own 4 m"), Arc->SwingReachCm(), 400.0f, 1.0f);
		}
		TestTrue(FString::Printf(TEXT("LANE %d: the enemy %.1f m out is struck"), Lane, Is.NearMetres),
				 LostBy(Near) > 0.0f);
		TestEqual(FString::Printf(TEXT("LANE %d: the enemy %.1f m out is not"), Lane, Is.FarMetres), LostBy(Far), 0.0f);
		NearLost[Lane] = LostBy(Near);
	}
	// BY THE ARC ALONE: each near enemy loses what lane 2's loses, where no axe is thrown.
	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		TestEqual(FString::Printf(TEXT("LANE %d: the near enemy is struck by the arc alone, as lane 2's is"), Lane),
				  NearLost[Lane], NearLost[2], 0.01f);
	}
	return true;
}

// ==========================================================================
// WAR-SHD-P-2: Braced Guard's store is paid over three hits.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarDeliveryFourBracedGuardTest,
	"Cataclysm.WarDeliveryFour.BracedGuardsStoreIsSpreadOverTheNextThreeHitsAThirdOnEach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Braced Guard is cast and a block of one and a half weapon damage fills its store, under its ceiling of two.
 *
 * - LANE 0, THE ROW AT 3: the next three hits are paid half a weapon's damage each, a third of the store; the fourth
 *   nothing.
 * - LANE 1, THE ROW, A BLOCK BETWEEN THE HITS: after the first third is paid, a block of half a weapon's damage joins
 *   the two shares still due: the second and third hits are paid three quarters each, and the fourth nothing.
 * - LANE 2, THE CONTROL, NO ROW: the first hit is paid the whole store, the second nothing.
 */
bool FCataclysmWarDeliveryFourBracedGuardTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryFourTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector(0.0f, LaneApart * Lane, 0.0f));
		UCataclysmAbilitySystemComponent* System = SystemOf(User);
		if (!TestTrue(TEXT("set-up: a user"), User && System))
		{
			return false;
		}
		if (Lane != 2)
		{
			Carry(User, {{UCataclysmSelfBuffSkill::BuffStoreSpreadOverHitsStat, 3.0f, BracedGuardRowTags}});
		}
		UCataclysmSelfBuffSkill* Braced = Grant<UCataclysmSelfBuffSkill>(
			User, ECataclysmAbilitySlot::Support, BracedGuardCell, BracedGuardTags, TEXT("Braced Guard"), -1.0f);
		if (!TestTrue(TEXT("set-up: Braced Guard is cast"), Braced && Use(User, Braced) && Braced->IsActive()))
		{
			return false;
		}
		const float Weapon = UCataclysmSkillEffects::WeaponDamageOf(System);
		if (!TestTrue(FString::Printf(TEXT("set-up: the user deals something (%.2f) and the ceiling is twice it (%.2f)"),
									  Weapon, Braced->StoreCeiling()),
					  Weapon > 0.0f && FMath::IsNearlyEqual(Braced->StoreCeiling(), Weapon * 2.0f, 0.01f)))
		{
			return false;
		}
		System->NoteBlocked(nullptr, Weapon * 1.5f);
		TestEqual(FString::Printf(TEXT("LANE %d: the block stores one and a half weapon damage"), Lane),
				  System->BlockedDamageForNextAttackStored(), Weapon * 1.5f, 0.01f);
		TestEqual(FString::Printf(TEXT("LANE %d: to be paid over %d hits"), Lane, Lane == 2 ? 1 : 3),
				  System->BlockedDamageHitsLeftNow(), Lane == 2 ? 1 : 3);

		TArray<float> Paid;
		Paid.Add(System->SpendStoredAbsorbedDamage(1.0f));
		if (Lane == 1)
		{
			System->NoteBlocked(nullptr, Weapon * 0.5f);
			TestEqual(TEXT("LANE 1: the block between the hits joins the store"), System->BlockedDamageForNextAttackStored(),
					  Weapon * 1.5f, 0.01f);
			TestEqual(TEXT("LANE 1: which still has two hits due"), System->BlockedDamageHitsLeftNow(), 2);
		}
		for (int32 Hit = 1; Hit < 4; ++Hit)
		{
			Paid.Add(System->SpendStoredAbsorbedDamage(1.0f));
		}
		AddInfo(FString::Printf(TEXT("LANE %d: weapon %.2f; paid %.2f, %.2f, %.2f, %.2f"), Lane, Weapon, Paid[0], Paid[1],
								Paid[2], Paid[3]));
		const float Expected[3][4] = {{0.5f, 0.5f, 0.5f, 0.0f}, {0.5f, 0.75f, 0.75f, 0.0f}, {1.5f, 0.0f, 0.0f, 0.0f}};
		for (int32 Hit = 0; Hit < 4; ++Hit)
		{
			TestEqual(FString::Printf(TEXT("LANE %d: hit %d is paid %.2f weapon damage"), Lane, Hit + 1, Expected[Lane][Hit]),
					  Paid[Hit], Weapon * Expected[Lane][Hit], 0.01f);
		}
		TestEqual(FString::Printf(TEXT("LANE %d: and nothing is left"), Lane), System->BlockedDamageForNextAttackStored(),
				  0.0f);
	}
	return true;
}

// ==========================================================================
// WAR-FST-P-1: Iron Skin's turned stagger releases a shockwave.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarDeliveryFourIronSkinTest,
	"Cataclysm.WarDeliveryFour.IronSkinReleasesAShockwaveThatStaggersEnemiesEachTimeItTurnsAStagger",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Iron Skin is cast and an enemy staggers the user, which it turns into its 10% bonus.
 *
 * - LANE 0, THE ROW AT 4: the bonus is still granted and the user is not staggered. One shockwave: the enemy 3 m away is
 *   staggered, for 1 second (still at 0.8 s, not at 1.3 s); the one 5 m away is not; and one 2 m away carrying
 *   `immune_to_stagger` is not, since the shockwave's stagger takes the one path every stagger takes. A second stagger
 *   while the bonus runs lands on the user and releases no shockwave.
 * - LANE 1, THE CONTROL, NO ROW: the bonus is granted and no shockwave is released; the enemy 3 m away is not staggered.
 */
bool FCataclysmWarDeliveryFourIronSkinTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryFourTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	TArray<ACataclysmEnemyCharacter*> Users;
	TArray<ACataclysmEnemyCharacter*> Attackers;
	TArray<ACataclysmEnemyCharacter*> Nears;
	TArray<UCataclysmSelfBuffSkill*> Skins;
	ACataclysmEnemyCharacter* Far = nullptr;
	ACataclysmEnemyCharacter* Immune = nullptr;
	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Attacker = EnemyAt(World, Origin + FVector(-20.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Near = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user, an attacker and an enemy 3 m away"), User && Attacker && Near))
		{
			return false;
		}
		if (Lane == 0)
		{
			Far = EnemyAt(World, Origin + FVector(-5.0f * M, 0.0f, 0.0f));
			Immune = EnemyAt(World, Origin + FVector(0.0f, 2.0f * M, 0.0f));
			if (!TestTrue(TEXT("set-up: an enemy 5 m away and an immune one 2 m away"), Far && Immune))
			{
				return false;
			}
			Carry(Immune, {{TEXT("immune_to_stagger"), 1.0f, TEXT("")}});
			Carry(User, {{UCataclysmSelfBuffSkill::BuffStaggerShockwaveMetresStat, 4.0f, IronSkinRowTags}});
		}
		UCataclysmSelfBuffSkill* Skin = Grant<UCataclysmSelfBuffSkill>(
			User, ECataclysmAbilitySlot::Support, IronSkinCell, IronSkinTags, TEXT("Iron Skin"), -1.0f);
		if (!TestTrue(TEXT("set-up: Iron Skin is cast"), Skin && Use(User, Skin) && Skin->IsActive()))
		{
			return false;
		}
		const bool bLanded = UCataclysmSkillEffects::ApplyStagger(Attacker, User, 1.0f);
		AddInfo(FString::Printf(TEXT("LANE %d: stagger landed %d; turned %d, shockwaves %d, enemies staggered %d"), Lane,
								bLanded ? 1 : 0, Skin->StaggersTurnedIntoDamage, Skin->StaggerShockwavesReleased,
								Skin->EnemiesStaggeredByShockwaves));
		TestFalse(FString::Printf(TEXT("LANE %d: the stagger does not land on the user"), Lane),
				  bLanded || UCataclysmSkillEffects::IsStaggered(User));
		TestTrue(FString::Printf(TEXT("LANE %d: it is turned into the bonus, which runs"), Lane),
				 Skin->StaggersTurnedIntoDamage == 1 && Skin->IsStaggerBonusRunning());
		TestEqual(FString::Printf(TEXT("LANE %d: shockwaves released"), Lane), Skin->StaggerShockwavesReleased,
				  Lane == 0 ? 1 : 0);
		TestTrue(FString::Printf(TEXT("LANE %d: the enemy 3 m away is %s"), Lane,
								 Lane == 0 ? TEXT("staggered") : TEXT("not staggered")),
				 UCataclysmSkillEffects::IsStaggered(Near) == (Lane == 0));
		Users.Add(User);
		Attackers.Add(Attacker);
		Nears.Add(Near);
		Skins.Add(Skin);
	}
	TestFalse(TEXT("LANE 0: the enemy 5 m away is not staggered"), UCataclysmSkillEffects::IsStaggered(Far));
	TestFalse(TEXT("LANE 0: the enemy immune to stagger 2 m away is not staggered"),
			  UCataclysmSkillEffects::IsStaggered(Immune));
	TestEqual(TEXT("LANE 0: so the shockwave staggered one enemy"), Skins[0]->EnemiesStaggeredByShockwaves, 1);

	CataclysmTestWorld::RunClock(World, 0.8f);
	TestTrue(TEXT("LANE 0: the enemy 3 m away is still staggered at 0.8 s"), UCataclysmSkillEffects::IsStaggered(Nears[0]));
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestFalse(TEXT("LANE 0: and not at 1.3 s: the shockwave staggers for 1 second"),
			  UCataclysmSkillEffects::IsStaggered(Nears[0]));

	// A SECOND STAGGER WHILE THE BONUS RUNS lands, and releases no shockwave (ruled 2026-12-19).
	TestTrue(TEXT("LANE 0 set-up: the bonus still runs at 1.3 s"), Skins[0]->IsStaggerBonusRunning());
	const bool bSecondLanded = UCataclysmSkillEffects::ApplyStagger(Attackers[0], Users[0], 1.0f);
	TestTrue(TEXT("LANE 0: a second stagger while the bonus runs lands on the user"), bSecondLanded);
	TestEqual(TEXT("LANE 0: and releases no shockwave"), Skins[0]->StaggerShockwavesReleased, 1);
	TestFalse(TEXT("LANE 0: so the enemy 3 m away is not staggered again"), UCataclysmSkillEffects::IsStaggered(Nears[0]));
	return true;
}

// ==========================================================================
// WAR-2HXB-P-4: Fortify lasts until you move.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarDeliveryFourFortifyTest,
	"Cataclysm.WarDeliveryFour.FortifyLastsUntilYouMoveAndItsCooldownStartsWhenItEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Fortify, with the cell's 10 s cooldown and 30 mana.
 *
 * - LANE 0, THE ROW: its other grants are laid and `cannot_walk` is not. No cooldown at the cast; the mana is paid. Still
 *   running at 20 s, standing. A second press does nothing (ruled 2026-12-19): it still runs, no mana is paid and no
 *   cooldown starts. Moved 1 m, it ends within 0.3 s and its 10 s cooldown starts then.
 * - LANE 1, THE ROW, MOVED 5 CM AND THEN 50 CM: 5 cm leaves it running; 50 cm more ends it.
 * - LANE 2, THE ROW, CANCELLED: it ends and its cooldown starts at the cancel.
 * - LANE 3, THE CONTROL, NO ROW: `cannot_walk` is laid; the 10 s cooldown starts at the cast; it ends at 10 s.
 */
bool FCataclysmWarDeliveryFourFortifyTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryFourTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	constexpr ECataclysmAbilitySlot Support = ECataclysmAbilitySlot::Support;

	TArray<ACataclysmEnemyCharacter*> Users;
	TArray<UCataclysmSelfBuffSkill*> Forts;
	TArray<float> ManaAfterCast;
	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector(0.0f, LaneApart * Lane, 0.0f));
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		if (Lane != 3)
		{
			Carry(User, {{UCataclysmSelfBuffSkill::BuffLastsUntilYouMoveStat, 1.0f, FortifyRowTags}});
		}
		UCataclysmSelfBuffSkill* Fort =
			Grant<UCataclysmSelfBuffSkill>(User, Support, FortifyCell, FortifyTags, TEXT("Fortify"), -1.0f);
		if (!TestNotNull(TEXT("set-up: Fortify"), Fort))
		{
			return false;
		}
		Fort->CooldownOverride = 10.0f;
		Fort->ManaCostOverride = 30.0f;
		const float ManaBefore = ManaOf(User);
		if (!TestTrue(TEXT("set-up: it is cast"), Use(User, Fort) && Fort->IsActive()))
		{
			return false;
		}
		const float Paid = ManaBefore - ManaOf(User);
		AddInfo(FString::Printf(TEXT("LANE %d: paid %.2f mana; cooldown at the cast %.3f; armour line %d, cannot_walk line %d"),
								Lane, Paid, CooldownLeft(User, Support), BuffLineOn(User, TEXT("armor")) ? 1 : 0,
								BuffLineOn(User, TEXT("cannot_walk")) ? 1 : 0));
		TestTrue(FString::Printf(TEXT("LANE %d: the cast pays its mana (%.2f)"), Lane, Paid), Paid > 0.0f);
		TestTrue(FString::Printf(TEXT("LANE %d: its armour grant is laid"), Lane), BuffLineOn(User, TEXT("armor")));
		if (Lane == 3)
		{
			TestTrue(TEXT("CONTROL: cannot_walk is laid"), BuffLineOn(User, TEXT("cannot_walk")));
			TestEqual(TEXT("CONTROL: the 10 s cooldown starts at the cast"), CooldownLeft(User, Support), 10.0f, 0.1f);
		}
		else
		{
			TestFalse(FString::Printf(TEXT("LANE %d: FORTIFY NO LONGER STOPS YOU MOVING: cannot_walk is not laid"), Lane),
					  BuffLineOn(User, TEXT("cannot_walk")));
			TestEqual(FString::Printf(TEXT("LANE %d: no cooldown at the cast"), Lane), CooldownLeft(User, Support), 0.0f);
		}
		Users.Add(User);
		Forts.Add(Fort);
		ManaAfterCast.Add(ManaOf(User));
	}

	// LANE 2: CANCELLED.
	SystemOf(Users[2])->CancelAbilityHandle(Forts[2]->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("LANE 2: cancelled, it has ended"), Forts[2]->IsActive());
	TestEqual(TEXT("LANE 2: and its 10 s cooldown starts at the cancel"), CooldownLeft(Users[2], Support), 10.0f, 0.1f);

	// LANE 1: 5 CM IS NOT MOVING; 50 CM MORE IS.
	Users[1]->SetActorLocation(Users[1]->GetActorLocation() + FVector(5.0f, 0.0f, 0.0f));
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestTrue(TEXT("LANE 1: moved 5 cm, it still runs"), Forts[1]->IsActive());
	Users[1]->SetActorLocation(Users[1]->GetActorLocation() + FVector(0.0f, 50.0f, 0.0f));
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestFalse(TEXT("LANE 1: moved 50 cm more, it has ended"), Forts[1]->IsActive());
	TestEqual(TEXT("LANE 1: and its cooldown has started"), CooldownLeft(Users[1], Support), 10.0f, 0.35f);

	// THE CONTROL ENDS AT ITS 10 S; THE ROW'S RUNS ON.
	CataclysmTestWorld::RunClock(World, 9.6f);
	TestFalse(TEXT("CONTROL: it has ended at 10.2 s"), Forts[3]->IsActive());
	CataclysmTestWorld::RunClock(World, 10.0f);
	TestTrue(TEXT("LANE 0: FORTIFY HAS NO DURATION: standing, it still runs at 20.2 s"), Forts[0]->IsActive());
	TestEqual(TEXT("LANE 0: with no cooldown"), CooldownLeft(Users[0], Support), 0.0f);

	// A SECOND PRESS DOES NOTHING.
	PressAgain(Users[0], Forts[0]);
	TestTrue(TEXT("LANE 0: A SECOND PRESS DOES NOTHING: it still runs"), Forts[0]->IsActive());
	TestEqual(TEXT("LANE 0: no mana is paid"), ManaOf(Users[0]), ManaAfterCast[0], 0.01f);
	TestEqual(TEXT("LANE 0: and no cooldown starts"), CooldownLeft(Users[0], Support), 0.0f);

	// MOVED 1 M.
	Users[0]->SetActorLocation(Users[0]->GetActorLocation() + FVector(100.0f, 0.0f, 0.0f));
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestFalse(TEXT("LANE 0: MOVED 1 M, IT HAS ENDED"), Forts[0]->IsActive());
	TestEqual(TEXT("LANE 0: AND ITS 10 S COOLDOWN STARTS WHEN IT ENDS"), CooldownLeft(Users[0], Support), 10.0f, 0.35f);
	TestFalse(TEXT("LANE 0: and its armour grant is lifted"), BuffLineOn(Users[0], TEXT("armor")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
