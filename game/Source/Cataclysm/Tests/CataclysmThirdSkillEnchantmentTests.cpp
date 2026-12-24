// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTether.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The third batch of skill enchantments (2026-12-21), one for each of seven skills of the War, Death and Demonic elements.
 * Six of the seven change how the skill reaches enemies:
 *
 * - DEM-SW-M-1, "Flashpoint carries on through enemies to the next burning enemy within 8 meters, 2-3 more times,
 *   bursting at each". `movement_leap_chain_reach_metres` and `movement_leap_chain_leaps`.
 * - WAR-SPR-H-2, "Your Impaler's spike circle grows by 0.5 meters for each second it waits armed, up to 5 meters".
 *   `trap_blast_grows_metres_per_second`.
 * - DEM-SPR-H-4, "Impaling an enemy that is already pinned tears the spear out: it deals 150%-250% weapon damage to
 *   everything within 3 meters and ends the pin". `strike_tears_out_of_pinned_percent`.
 * - DEM-WHP-S-2, "Tether binds up to 3-4 enemies into one burning web instead of 2". `tether_most_enemies`.
 * - DTH-FST-U-1, "Quietus's strike also deals the enemy you strike 30%-50% of everything its cash-in dealt; that added
 *   damage cannot be a critical strike". `cash_in_dealt_to_struck_percent`.
 * - DEM-WHP-H-5, "Searing Lash cracks behind you as well, for 70% of its damage". `strike_cracks_back_percent`.
 * - Armor Piercing Bolt, "Your Armor Piercing Bolt is fired from your gadget nearest your aim, if one stands, and flies 14
 *   meters from there". `projectile_fired_from_a_gadget`.
 *
 * All under `Cataclysm.ThirdSkillEnchantment.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row
 * is scoped by the skill's three tags, as the workbook's row will be. The helpers are
 * `CataclysmSecondSkillEnchantmentTests.cpp`'s, in a namespace of this file's own, since a unity build joins .cpp files.
 * AN ENEMY'S BODY IS 48 CM IN RADIUS, and some searches reach to its near edge and some to its centre, so every distance
 * below that must be inside or outside a reach is so by both measures.
 */
namespace CataclysmThirdSkillEnchantmentTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 80.0f * M;

	/** Flashpoint, the Demonic Sword's movement skill, verbatim. */
	constexpr const TCHAR* FlashpointCell =
		TEXT("Mode=Charge; Range=14; Radius=3; Burn=1; Requires=Burning; ConsumeBurn=1");
	constexpr const TCHAR* FlashpointTags =
		TEXT("Item.Weapon.Sword, Element.Demonic, Type.Strike, Type.Melee, Keyword.Charge, Keyword.Consume, "
			 "Keyword.DoT.Burn, Type.AOE.PointBlank, Slot.Movement");
	constexpr const TCHAR* FlashpointRowTags = TEXT("Item.Weapon.Sword, Element.Demonic, Slot.Movement");

	/** Impaler, the War Spear's heavy, verbatim, and its 212%. */
	constexpr const TCHAR* ImpalerCell =
		TEXT("PlacesTrap=1; TriggerRadius=1.5; Radius=2; Angle=360; ForcedMovement=Pin; ForcedMovementDuration=2");
	constexpr const TCHAR* ImpalerTags = TEXT("Item.Weapon.Spear, Element.War, Type.Strike, Type.Melee, Keyword.CC, "
											  "Stat.Offense.Global, Type.Trap, Slot.Heavy");
	constexpr const TCHAR* ImpalerRowTags = TEXT("Item.Weapon.Spear, Element.War, Slot.Heavy");

	/** Impale, the Demonic Spear's heavy, verbatim, and its 190%. */
	constexpr const TCHAR* ImpaleCell =
		TEXT("Radius=4; Angle=30; MaxTargets=1; Burn=1; ForcedMovement=Pin; ForcedMovementDuration=4; EffectMagnitude=30");
	constexpr const TCHAR* ImpaleTags = TEXT("Item.Weapon.Spear, Element.Demonic, Type.Strike, Type.Melee, Keyword.CC, "
											 "Stat.Offense.Global, Keyword.DoT.Burn, Slot.Heavy");
	constexpr const TCHAR* ImpaleRowTags = TEXT("Item.Weapon.Spear, Element.Demonic, Slot.Heavy");

	/** Tether, the Demonic Whip's special, verbatim. */
	constexpr const TCHAR* TetherCell =
		TEXT("Range=12; Radius=1.5; Speed=2000; Burn=1; TetherTargets=2; TetherLength=5; TetherDuration=8");
	constexpr const TCHAR* TetherTags =
		TEXT("Item.Weapon.Whip, Element.Demonic, Type.Projectile, Keyword.CC, Type.AOE.Persistent, Keyword.DoT.Burn, "
			 "Type.Ranged, Slot.Special");
	constexpr const TCHAR* TetherRowTags = TEXT("Item.Weapon.Whip, Element.Demonic, Slot.Special");

	/** Quietus, the Death Fist's ultimate, verbatim, and its 400%. */
	constexpr const TCHAR* QuietusCell = TEXT("Radius=2.5; Angle=60; MaxTargets=1; CashInRadius=10");
	constexpr const TCHAR* QuietusTags =
		TEXT("Item.Weapon.Fist, Element.Death, Type.Strike, Type.Melee, Keyword.Consume, Keyword.DoT.Poison, "
			 "Keyword.DoT.Bleed, Keyword.DoT.Necrosis, Slot.Ultimate");
	constexpr const TCHAR* QuietusRowTags = TEXT("Item.Weapon.Fist, Element.Death, Slot.Ultimate");

	/** Searing Lash, the Demonic Whip's heavy, verbatim, and its 282%. */
	constexpr const TCHAR* SearingLashCell = TEXT("Radius=5; Angle=45; Burn=1");
	constexpr const TCHAR* SearingLashTags =
		TEXT("Item.Weapon.Whip, Element.Demonic, Type.Strike, Type.Melee, Keyword.DoT.Burn, Slot.Heavy");
	constexpr const TCHAR* SearingLashRowTags = TEXT("Item.Weapon.Whip, Element.Demonic, Slot.Heavy");

	/** Armor Piercing Bolt, the War Crossbow's heavy, verbatim, and its 329%. */
	constexpr const TCHAR* PiercingBoltCell = TEXT("Range=14; Radius=0.5; Speed=3000; ArmourIgnored=40");
	constexpr const TCHAR* PiercingBoltTags =
		TEXT("Item.Weapon.Crossbow, Element.War, Type.Projectile, Stat.Defense.Armor, Stat.Offense.Global, Type.Ranged, "
			 "Slot.Heavy");
	constexpr const TCHAR* PiercingBoltRowTags = TEXT("Item.Weapon.Crossbow, Element.War, Slot.Heavy");

	/** One line of a worn enchantment, scoped by a tag cell. Flat, as every row of this batch is. */
	struct FRow
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
	};

	FCataclysmStatModifier LineOf(const FRow& Row)
	{
		FCataclysmStatModifier Line;
		Line.Bucket = ECataclysmStatBucket::Flat;
		Line.Source = ECataclysmModifierSource::Enchantment;
		Line.Value = Row.Value;
		Line.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Row.Tags);
		return Line;
	}

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	void Set(const AActor* Who, const FGameplayAttribute& Attribute, float Value)
	{
		if (UCataclysmAbilitySystemComponent* System = SystemOf(Who))
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}
	}

	float Read(const AActor* Who, const FGameplayAttribute& Attribute)
	{
		const UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System ? System->GetNumericAttribute(Attribute) : -1.0f;
	}

	/**
	 * A character on `Team`'s side at `Where`, facing +X, with no defence of any kind, 100 attack damage for a user, mana
	 * and 150 Fervour. ITS BRAIN'S TIMER STOPPED, so no blow lands that no skill dealt.
	 */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		UAbilitySystemComponent* System = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!System)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
		Made->SetHealth(Health);
		Made->SetArmour(0.0f);
		Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
		if (const AController* Brain = Made->GetController())
		{
			World->GetTimerManager().ClearAllTimersForObject(Brain);
		}
		Set(Made, UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Set(Made, UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Set(Made, UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		Set(Made, UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), 0.0f);
		Set(Made, UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
		Set(Made, UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
		Set(Made, UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		if (!System->GetSet<UCataclysmClassResourceAttributeSet>())
		{
			System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Made));
		}
		Set(Made, UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
		Set(Made, UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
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
		return Read(Actor, UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
			- Read(Actor, UCataclysmVitalAttributeSet::GetHealthAttribute());
	}

	/** How far `Actor` stands from `Where` along the ground, in centimetres; a very large figure for none. */
	float Apart(const AActor* Actor, const FVector& Where)
	{
		return IsValid(Actor) ? static_cast<float>(FVector::Dist2D(Actor->GetActorLocation(), Where)) : 1.0e9f;
	}

	/** Every row in `Rows` on a creature, at once, since setting the inputs replaces what was set before. No base. */
	void Wear(const AActor* Who, std::initializer_list<FRow> Rows)
	{
		if (UCataclysmAbilitySystemComponent* System = SystemOf(Who))
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const FRow& Row : Rows)
			{
				Inputs.FindOrAdd(FName(Row.Stat)).Modifiers.Add(LineOf(Row));
			}
			System->SetStatInputs(MoveTemp(Inputs));
		}
	}

	/** A skill of class `T` on `Who` in `Slot`, given this cell, these tags, this name and this percent, or null. */
	template <typename T>
	T* Grant(const AActor* Who, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name,
			 float DamagePercent)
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
			// AN ULTIMATE COSTS 50 FERVOUR (`game/Data/SkillSlots.csv`); the cost is not what these tests are about.
			Granted->FervourCostOverride = 0.0f;
		}
		return Granted;
	}

	/** Use `Skill` with its mana paid for and no cooldown standing in the way, so a second use is not refused. */
	bool UseAfresh(AActor* Who, const UGameplayAbility* Skill, ECataclysmAbilitySlot Slot)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		Set(Who, UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		UCataclysmSkillEffects::RemoveEffectsGranting(Who, UCataclysmSkillSlots::CooldownTag(Slot));
		return System && Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/** Use `Skill` aimed at `Point`, through an `ATargetPoint` set as its `ClickedTarget`. */
	bool UseAimedAt(const AActor* Who, UCataclysmSkillTemplate* Skill, const FVector& Point)
	{
		UWorld* World = Who ? Who->GetWorld() : nullptr;
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		ATargetPoint* There = World ? World->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator) : nullptr;
		if (!System || !Skill || !There)
		{
			return false;
		}
		Skill->ClickedTarget = There;
		return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/** Run the clock in twentieths of a second until `Done` answers true, for at most `Seconds`. */
	template <typename F>
	bool RunUntil(UWorld* World, F Done, float Seconds)
	{
		for (float Spent = 0.0f; Spent < Seconds; Spent += 0.05f)
		{
			if (Done())
			{
				return true;
			}
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		return Done();
	}

	/** Set `Target` alight, as a skill whose own sentence says it burns does. Its first tick comes a second later. */
	bool SetAlight(AActor* User, AActor* Target)
	{
		return UCataclysmSkillEffects::ApplyBurn(User, Target, 100.0f, /*bScalesWithInstigator=*/true,
												 /*bBurnIsDesigned=*/true);
	}

	bool Burns(const AActor* Actor)
	{
		return UCataclysmSkillEffects::HasTag(Actor, UCataclysmSkillEffects::BurnTag());
	}

	/**
	 * Lay the ailment a skill row writes as `Name` on `On` in `By`'s name, ten ticks a second apart of `PerTick` each,
	 * unscaled, as `CataclysmDeathSkillsTests.cpp` lays one for a cash-in.
	 */
	bool LayAilment(AActor* By, AActor* On, const TCHAR* Name, float PerTick)
	{
		const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamedInASkillRow(Name);
		const FGameplayTag Granted =
			Kind ? FGameplayTag::RequestGameplayTag(FName(Kind->TagName), /*ErrorIfNotFound=*/false) : FGameplayTag();
		return Granted.IsValid()
			&& UCataclysmSkillEffects::ApplyDamageOverTime(By, On, PerTick, /*DurationSeconds=*/10.0f, Granted,
														   /*bScalesWithInstigator=*/false);
	}
}

// ==========================================================================
// Flashpoint: DEM-SW-M-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFlashpointCarriesOnTest,
	"Cataclysm.ThirdSkillEnchantment.FlashpointCarriesOnToTheNextBurningEnemyWithin8MetresTwiceBurstingAtEach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A burns 6 m ahead of the user, B 6 m straight beyond A, C 6 m to B's side and D 6 m beyond C; N stands 5 m to A's other
 * side and does not burn. LANE 0, the rows (8 m, 2 more times): the first burst strikes A alone. It carries on to B, whose
 * way lies through A's body, and not to N, which is nearer and does not burn; then to C; and there it stops, with D burning
 * 7 m away. B's burst and C's, each read in the frame it lands, are the whole of A's; each strikes its enemy once and
 * leaves it burning; and the user ends beside C. LANE 1, the rows and B 10 m beyond A, with no C or D: no burning enemy is
 * within 8 m, so the use ends at its first arrival. LANE 2, CONTROL, no rows, lane 0's bodies: A alone is struck.
 */
bool FCataclysmFlashpointCarriesOnTest::RunTest(const FString&)
{
	using namespace CataclysmThirdSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bRows = Lane != 2;
		const bool bNobodyNear = Lane == 1;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* A = EnemyAt(World, Origin + FVector(6.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* B = EnemyAt(World, Origin + FVector((bNobodyNear ? 16.0f : 12.0f) * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* C =
			bNobodyNear ? nullptr : EnemyAt(World, Origin + FVector(12.0f * M, 6.0f * M, 0.0f));
		ACataclysmEnemyCharacter* D =
			bNobodyNear ? nullptr : EnemyAt(World, Origin + FVector(12.0f * M, 12.0f * M, 0.0f));
		ACataclysmEnemyCharacter* N = EnemyAt(World, Origin + FVector(6.0f * M, -5.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and the enemies"), User && A && B && N && (bNobodyNear || (C && D))))
		{
			return false;
		}
		if (bRows)
		{
			Wear(User, {{UCataclysmMovementSkill::MovementLeapChainReachMetresStat, 8.0f, FlashpointRowTags},
						{UCataclysmMovementSkill::MovementLeapChainLeapsStat, 2.0f, FlashpointRowTags}});
		}
		UCataclysmMovementSkill* Dart = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, FlashpointCell, FlashpointTags, TEXT("Flashpoint"), 100.0f);
		const bool bAllAlight =
			SetAlight(User, A) && SetAlight(User, B) && (bNobodyNear || (SetAlight(User, C) && SetAlight(User, D)));
		if (!TestTrue(TEXT("set-up: every enemy but one burns"), bAllAlight && Burns(A) && Burns(B) && !Burns(N))
			|| !TestTrue(TEXT("set-up: Flashpoint is used"), UseAfresh(User, Dart, ECataclysmAbilitySlot::Movement)))
		{
			return false;
		}

		// EACH BURST READ IN THE FRAME IT LANDS. All of them land within the first second, before any fire has ticked.
		const float OnA = LostBy(A);
		const float OnTheRestAtFirst = LostBy(B) + LostBy(N) + (C ? LostBy(C) : 0.0f);
		const bool bGoesOn = Dart->IsActive();
		RunUntil(World, [Dart]() { return Dart->LeapsChained >= 1 || !Dart->IsActive(); }, 0.5f);
		const float OnB = LostBy(B);
		RunUntil(World, [Dart]() { return Dart->LeapsChained >= 2 || !Dart->IsActive(); }, 0.5f);
		const float OnC = C ? LostBy(C) : 0.0f;
		const float AAfter = LostBy(A);
		const float BAfter = LostBy(B);
		const float OnD = D ? LostBy(D) : 0.0f;
		const float OnN = LostBy(N);
		const bool bEnded = !Dart->IsActive();
		AddInfo(FString::Printf(TEXT("FLASHPOINT lane %d: %d chained; A lost %.1f then %.1f, B %.1f then %.1f, C %.1f, D %.1f, "
									 "N %.1f; the user ends %.0f cm from C"),
								Lane, Dart->LeapsChained, OnA, AAfter, OnB, BAfter, OnC, OnD, OnN,
								C ? Apart(User, C->GetActorLocation()) : -1.0f));

		if (!TestTrue(TEXT("the first burst strikes A"), OnA > 0.0f))
		{
			return false;
		}
		TestEqual(TEXT("and nobody else"), OnTheRestAtFirst, 0.0f, 0.01f);
		TestTrue(TEXT("the use has ended"), bEnded);
		TestEqual(TEXT("the enemy that does not burn is never struck, though it stands nearest"), OnN, 0.0f, 0.01f);
		TestEqual(TEXT("A is struck once"), AAfter, OnA, 0.01f);
		if (Lane == 0)
		{
			TestTrue(TEXT("the use runs on after its first burst"), bGoesOn);
			TestEqual(TEXT("IT CARRIES ON TWICE"), Dart->LeapsChained, 2);
			TestEqual(TEXT("FIRST TO B, THE NEXT BURNING ENEMY, WITH THE WHOLE OF THE FIRST BURST"), OnB / OnA, 1.0f, 0.01f);
			TestEqual(TEXT("THEN TO C, WITH THE WHOLE OF IT AGAIN"), OnC / OnA, 1.0f, 0.01f);
			TestEqual(TEXT("and B, by the start of that line, is not struck a second time"), BAfter, OnB, 0.01f);
			TestEqual(TEXT("D, 7 m away and burning, is a third time too many"), OnD, 0.0f, 0.01f);
			TestTrue(TEXT("each enemy burst at is left burning"), Burns(A) && Burns(B) && Burns(C));
			TestTrue(TEXT("and the user ends beside C, within 2 m"), Apart(User, C->GetActorLocation()) < 2.0f * M);
		}
		else
		{
			TestFalse(bRows ? TEXT("WITH NO OTHER BURNING ENEMY WITHIN 8 M THE USE ENDS AT ITS FIRST ARRIVAL")
							: TEXT("control: without the rows the use ends at its arrival"),
					  bGoesOn);
			TestEqual(TEXT("nothing is chained"), Dart->LeapsChained, 0);
			TestEqual(TEXT("and no other enemy is struck"), BAfter + OnC + OnD, 0.0f, 0.01f);
		}
	}
	return true;
}

// ==========================================================================
// Impaler: WAR-SPR-H-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmImpalerCircleGrowsTest,
	"Cataclysm.ThirdSkillEnchantment.ImpalersCircleGrowsHalfAMetreForEachSecondItsTrapWaitsArmedUpTo5Metres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Impaler is pressed, which places its trap at the user's feet; the trap arms after its second and waits; then three
 * enemies come: one 1 m from the trap, which sets it off and is the middle of the circle, one NEAR it and one FAR.
 * LANE 0, the row (0.5 m a second), 4 seconds armed: a circle of 4 m. The one at 3.5 m is struck as the first is, and
 * pinned; the one at 4.8 m is not. LANE 1, the row, 10 seconds: 7 m by the seconds, 5 m by the most it grows to: the one
 * at 4.6 m is struck, the one at 6 m is not. LANE 2, CONTROL, no row, 10 seconds: Impaler's own 2 m: the one at 3.5 m is
 * not struck.
 *
 * AND THE COUNT, on a trap of its own with nobody near it: nought while it arms, 4 m after 4 seconds armed; armed again,
 * the skill's own 2 m, and 3 m after 2 seconds more. Another skill's circle on the same trap does not grow.
 */
bool FCataclysmImpalerCircleGrowsTest::RunTest(const FString&)
{
	using namespace CataclysmThirdSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	/** Presses Impaler at `Origin`, with the row or without, and answers the trap it placed, or null. */
	const auto TrapOfAPressAt = [this, World](const FVector& Origin, bool bRow) -> ACataclysmMinion*
	{
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return nullptr;
		}
		if (bRow)
		{
			Wear(User, {{ACataclysmMinion::TrapBlastGrowsMetresPerSecondStat, 0.5f, ImpalerRowTags}});
		}
		UCataclysmStrikeSkill* Impaler = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, ImpalerCell,
																	   ImpalerTags, TEXT("Impaler"), 212.0f);
		if (!TestTrue(TEXT("set-up: Impaler is pressed"), UseAfresh(User, Impaler, ECataclysmAbilitySlot::Heavy)))
		{
			return nullptr;
		}
		const TArray<ACataclysmMinion*> Placed = ACataclysmMinion::SkillTrapsOf(User);
		return TestEqual(TEXT("set-up: and places one trap"), Placed.Num(), 1) ? Placed[0] : nullptr;
	};

	struct FLane
	{
		bool bRow;
		float SecondsArmed;
		float NearMetres;
		float FarMetres;
		bool bNearIsStruck;
	};
	const FLane Lanes[] = {
		{true, 4.0f, 3.5f, 4.8f, true},
		{true, 10.0f, 4.6f, 6.0f, true},
		{false, 10.0f, 3.5f, 6.0f, false},
	};
	constexpr int32 LaneCount = UE_ARRAY_COUNT(Lanes);
	for (int32 Index = 0; Index < LaneCount; ++Index)
	{
		const FLane& Lane = Lanes[Index];
		const FVector Origin(0.0f, LaneApart * Index, 0.0f);
		ACataclysmMinion* Trap = TrapOfAPressAt(Origin, Lane.bRow);
		if (!Trap)
		{
			return false;
		}
		// ONE SECOND TO ARM, THEN THE WAIT. A test world does not run a trap's own quarter-second step, so it is stepped by
		// hand once the enemies stand there, as `Cataclysm.WarSkills.`'s trap tests do.
		CataclysmTestWorld::RunClock(World, 1.0f + Lane.SecondsArmed);
		const float Waited = Trap->SecondsWaitedArmed();
		const FVector Middle = Origin + FVector(1.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* First = EnemyAt(World, Middle);
		ACataclysmEnemyCharacter* Near = EnemyAt(World, Middle + FVector(Lane.NearMetres * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Far = EnemyAt(World, Middle + FVector(0.0f, Lane.FarMetres * M, 0.0f));
		if (!TestTrue(TEXT("set-up: three enemies come"), First && Near && Far)
			|| !TestTrue(TEXT("set-up: the trap stands armed"), IsValid(Trap) && Trap->bSkillTrapArmed)
			|| !TestTrue(TEXT("set-up: and the first enemy sets it off"), Trap->StepSkillTrap()))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("IMPALER lane %d: %.2f s armed; the first lost %.1f, the one at %.1f m %.1f, the one at "
									 "%.1f m %.1f"),
								Index, Waited, LostBy(First), Lane.NearMetres, LostBy(Near), Lane.FarMetres, LostBy(Far)));
		if (!TestTrue(TEXT("the enemy that set it off is struck and pinned"),
					  LostBy(First) > 0.0f && UCataclysmSkillEffects::IsPinned(First)))
		{
			return false;
		}
		if (Lane.bNearIsStruck)
		{
			TestEqual(FString::Printf(TEXT("AFTER %.0f SECONDS ARMED THE ENEMY %.1f M FROM IT IS STRUCK AS IT IS"),
									  Lane.SecondsArmed, Lane.NearMetres),
					  LostBy(Near) / LostBy(First), 1.0f, 0.01f);
			TestTrue(TEXT("AND PINNED"), UCataclysmSkillEffects::IsPinned(Near));
		}
		else
		{
			TestEqual(TEXT("control: without the row the circle is Impaler's 2 m however long the trap has waited"),
					  LostBy(Near), 0.0f, 0.01f);
			TestFalse(TEXT("control: and the enemy outside it is not pinned"), UCataclysmSkillEffects::IsPinned(Near));
		}
		TestEqual(FString::Printf(TEXT("the enemy %.1f m from it is not struck"), Lane.FarMetres), LostBy(Far), 0.0f, 0.01f);
	}

	// THE COUNT ITSELF.
	ACataclysmMinion* Trap = TrapOfAPressAt(FVector(0.0f, LaneApart * LaneCount, 0.0f), /*bRow=*/true);
	if (!Trap)
	{
		return false;
	}
	const FGameplayTagContainer Impalers = UCataclysmSkillShapes::TagsFromCell(ImpalerTags);
	const FGameplayTagContainer AnotherSkills = UCataclysmSkillShapes::TagsFromCell(ImpaleTags);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestFalse(TEXT("set-up: half a second in, it is arming"), Trap->bSkillTrapArmed);
	TestEqual(TEXT("while it arms the circle is the skill's own"), Trap->GrownBlastRadiusCm(200.0f, Impalers), 200.0f, 0.01f);
	CataclysmTestWorld::RunClock(World, 4.5f);
	const float AfterFour = Trap->GrownBlastRadiusCm(200.0f, Impalers);
	TestEqual(TEXT("after four seconds armed it is 4 m"), AfterFour, 400.0f, 5.0f);
	TestEqual(TEXT("and another skill's circle is its own, whatever the wait"),
			  Trap->GrownBlastRadiusCm(200.0f, AnotherSkills), 200.0f, 0.01f);
	Trap->BeginSkillTrapArming(1.0f);
	TestEqual(TEXT("ARMED AGAIN IT WAITS AGAIN FROM NOUGHT"), Trap->GrownBlastRadiusCm(200.0f, Impalers), 200.0f, 0.01f);
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestEqual(TEXT("and is 3 m after two seconds armed"), Trap->GrownBlastRadiusCm(200.0f, Impalers), 300.0f, 5.0f);
	return true;
}

// ==========================================================================
// Impale: DEM-SPR-H-4
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmImpaleTearsOutTest,
	"Cataclysm.ThirdSkillEnchantment.ImpalingAPinnedEnemyTearsTheSpearOutWithin3MetresAndEndsItsPin",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A target 2 m ahead of the user, X 2 m beyond it and Y 5 m from it to the side. LANE 0, CONTROL, no row, the target
 * pinned by something else first: the blow lands, it stays pinned and X is untouched. LANE 1, the row (200% of weapon
 * damage), the target pinned the same way: it takes the same blow and the tear, X takes the tear, which is what a hit of
 * 200% takes, and neither burns nor is pinned by it, Y takes nothing, and the target's pin is gone. LANE 2, the row and
 * nobody pinned: the first use pins the target and tears nothing; the second tears, and the target takes the blow and the
 * tear with the 30% more its own pin adds, since the pin ends after the damage; the third pins it again. LANE 3, the row,
 * the target pinned first and evading the blow: nothing is torn out and it stays pinned.
 */
bool FCataclysmImpaleTearsOutTest::RunTest(const FString&)
{
	using namespace CataclysmThirdSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	float PlainBlow = 0.0f;
	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		const bool bRow = Lane != 0;
		const bool bEvades = Lane == 3;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector At = Origin + FVector(2.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Target = EnemyAt(World, At);
		ACataclysmEnemyCharacter* X = EnemyAt(World, At + FVector(2.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Y = EnemyAt(World, At + FVector(0.0f, 5.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Reference = EnemyAt(World, Origin + FVector(-20.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and four enemies"), User && Target && X && Y && Reference))
		{
			return false;
		}
		if (bRow)
		{
			Wear(User, {{UCataclysmStrikeSkill::StrikeTearsOutOfPinnedPercentStat, 200.0f, ImpaleRowTags}});
		}
		if (bEvades)
		{
			Set(Target, UCataclysmCombatAttributeSet::GetEvasionAttribute(), 50.0f);
		}
		const CataclysmTestWorld::FScopedEvasionRoll Evasion(bEvades ? 0.0f : 100.0f);
		UCataclysmStrikeSkill* Impale = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, ImpaleCell,
																	  ImpaleTags, TEXT("Impale"), 190.0f);
		if (Lane != 2
			&& !TestTrue(TEXT("set-up: something else pins the target"),
						 UCataclysmSkillEffects::ApplyPin(User, Target, /*DurationSeconds=*/30.0f)
							 && UCataclysmSkillEffects::IsPinned(Target)))
		{
			return false;
		}
		// WHAT A HIT OF 200% OF THE USER'S WEAPON DAMAGE TAKES, measured on an enemy far from everything else.
		UCataclysmSkillEffects::ApplyHit(User, Reference, 200.0f, UCataclysmSkillShapes::TagsFromCell(ImpaleTags));
		const float Tear = LostBy(Reference);
		if (!TestTrue(TEXT("set-up: a hit of 200% takes something"), Tear > 0.0f)
			|| !TestTrue(TEXT("set-up: Impale is used"), UseAfresh(User, Impale, ECataclysmAbilitySlot::Heavy)))
		{
			return false;
		}
		const float OnTarget = LostBy(Target);
		const float OnX = LostBy(X);
		const int32 Torn = Impale->TimesTornOut;
		const bool bPinnedAfter = UCataclysmSkillEffects::IsPinned(Target);
		AddInfo(FString::Printf(TEXT("IMPALE lane %d: the target lost %.1f, X %.1f, Y %.1f; a 200%% hit takes %.1f; torn out %d "
									 "times; the target is %s"),
								Lane, OnTarget, OnX, LostBy(Y), Tear, Torn, bPinnedAfter ? TEXT("pinned") : TEXT("free")));
		TestEqual(TEXT("the enemy 5 m from the target is never struck"), LostBy(Y), 0.0f, 0.01f);
		switch (Lane)
		{
		case 0:
			PlainBlow = OnTarget;
			TestTrue(TEXT("control: the blow lands"), PlainBlow > 0.0f);
			TestEqual(TEXT("control: without the row nothing is torn out"), Torn, 0);
			TestEqual(TEXT("control: and the enemy beside the target loses nothing"), OnX, 0.0f, 0.01f);
			TestTrue(TEXT("control: and the target stays pinned"), bPinnedAfter);
			break;
		case 1:
			TestEqual(TEXT("THE SPEAR IS TORN OUT ONCE"), Torn, 1);
			TestEqual(TEXT("THE ENEMY 2 M FROM THE TARGET TAKES 200% WEAPON DAMAGE"), OnX / Tear, 1.0f, 0.01f);
			TestEqual(TEXT("THE TARGET TAKES THE SAME BLOW AND THE TEAR"), OnTarget / (PlainBlow + Tear), 1.0f, 0.01f);
			TestFalse(TEXT("AND IS PINNED NO MORE"), bPinnedAfter);
			TestFalse(TEXT("the tear pins nobody"), UCataclysmSkillEffects::IsPinned(X));
			TestFalse(TEXT("and sets nobody alight"), Burns(X));
			break;
		case 2:
		{
			TestEqual(TEXT("an enemy not pinned is torn from by nothing"), Torn, 0);
			TestEqual(TEXT("and X loses nothing"), OnX, 0.0f, 0.01f);
			TestTrue(TEXT("it is pinned"), bPinnedAfter);
			// THE SECOND USE, IN THE SAME FRAME, so the fire the first laid has not ticked.
			TestTrue(TEXT("set-up: Impale is used again"), UseAfresh(User, Impale, ECataclysmAbilitySlot::Heavy));
			TestEqual(TEXT("IMPALE'S OWN PIN COUNTS: THE SECOND USE TEARS IT OUT"), Impale->TimesTornOut, 1);
			TestEqual(TEXT("X takes the tear"), LostBy(X) / Tear, 1.0f, 0.01f);
			TestEqual(TEXT("THE TARGET TAKES THE BLOW AND THE TEAR WITH THE 30% ITS PIN ADDS"),
					  (LostBy(Target) - OnTarget) / (1.3f * (PlainBlow + Tear)), 1.0f, 0.01f);
			TestFalse(TEXT("and its pin is gone"), UCataclysmSkillEffects::IsPinned(Target));
			TestTrue(TEXT("set-up: and a third time"), UseAfresh(User, Impale, ECataclysmAbilitySlot::Heavy));
			TestEqual(TEXT("which tears nothing out"), Impale->TimesTornOut, 0);
			TestTrue(TEXT("and pins it again"), UCataclysmSkillEffects::IsPinned(Target));
			TestEqual(TEXT("with nothing more on X"), LostBy(X) / Tear, 1.0f, 0.01f);
			break;
		}
		default:
			TestEqual(TEXT("AN EVADED BLOW TEARS NOTHING OUT"), Torn, 0);
			TestEqual(TEXT("it takes nothing from the target or from X"), OnTarget + OnX, 0.0f, 0.01f);
			TestTrue(TEXT("and the pin stands"), bPinnedAfter);
			break;
		}
	}
	return true;
}

// ==========================================================================
// Quietus: DTH-FST-U-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmQuietusSharesItsCashInTest,
	"Cataclysm.ThirdSkillEnchantment.QuietusDealsTheStruckEnemyAShareOfAllItsCashInTookAndNeverAsACriticalStrike",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * S, with no ailment on it, stands 2 m ahead of the user and is the enemy struck. F, 6 m behind, carries the user's Poison
 * and Bleed; G, 6 m to the side, has 50 health and a Poison with more than that left. LANE 0, CONTROL, no row: S loses
 * the blow; F loses what its ailments had left and G its 50 health. LANE 1, the row (40%): S loses the same blow and 40% of
 * what F lost and those 50 together, so what was left past G's last point is not counted. LANES 2 AND 3, the same two with
 * every critical strike roll a success: the blow is a critical strike in both, and what the row adds is 40% of the cash-in
 * still, not that and a half. LANE 4, the row, and S evades the blow: F's ailments are cashed in all the same and S loses
 * nothing.
 */
bool FCataclysmQuietusSharesItsCashInTest::RunTest(const FString&)
{
	using namespace CataclysmThirdSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	constexpr float DyingHealth = 50.0f;
	float PlainBlow = 0.0f;
	float WithoutTheRow = 0.0f;
	for (int32 Lane = 0; Lane < 5; ++Lane)
	{
		const bool bRow = Lane == 1 || Lane == 3 || Lane == 4;
		const bool bCrits = Lane == 2 || Lane == 3;
		const bool bEvades = Lane == 4;
		const CataclysmTestWorld::FScopedCritRoll Crits(bCrits ? 0.0f : 100.0f);
		const CataclysmTestWorld::FScopedEvasionRoll Evasion(bEvades ? 0.0f : 100.0f);
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* S = EnemyAt(World, Origin + FVector(2.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* F = EnemyAt(World, Origin + FVector(-6.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* G = EnemyAt(World, Origin + FVector(0.0f, 6.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and three enemies"), User && S && F && G))
		{
			return false;
		}
		G->SetHealth(DyingHealth);
		// A CRITICAL STRIKE OF ITS DEALS HALF AS MUCH AGAIN, stated here so lanes 2 and 3 have one to tell apart.
		Set(User, UCataclysmCombatAttributeSet::GetCritMultiplierAttribute(), 150.0f);
		if (bEvades)
		{
			Set(S, UCataclysmCombatAttributeSet::GetEvasionAttribute(), 50.0f);
		}
		if (bRow)
		{
			Wear(User, {{UCataclysmStrikeSkill::CashInDealtToStruckPercentStat, 40.0f, QuietusRowTags}});
		}
		UCataclysmStrikeSkill* Quietus = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Ultimate, QuietusCell,
																	   QuietusTags, TEXT("Quietus"), 400.0f);
		if (!TestTrue(TEXT("set-up: F carries a Poison and a Bleed of the user's, and G a Poison"),
					  LayAilment(User, F, TEXT("Poison"), 40.0f) && LayAilment(User, F, TEXT("Bleed"), 20.0f)
						  && LayAilment(User, G, TEXT("Poison"), 40.0f))
			|| !TestTrue(TEXT("set-up: Quietus is used"), UseAfresh(User, Quietus, ECataclysmAbilitySlot::Ultimate)))
		{
			return false;
		}
		const float OnS = LostBy(S);
		const float CashedIn = LostBy(F) + DyingHealth;
		AddInfo(FString::Printf(TEXT("QUIETUS lane %d: S lost %.1f, F %.1f; %d ailments cashed in for %.1f; %.1f sent at S"),
								Lane, OnS, LostBy(F), Quietus->AilmentsCashedIn, Quietus->DamageCashedIn,
								Quietus->CashInSentAtTheStruck));
		if (!TestTrue(TEXT("set-up: F's ailments are cashed in for more than a hundred"), LostBy(F) > 100.0f))
		{
			return false;
		}
		TestEqual(TEXT("set-up: three ailments are cashed in"), Quietus->AilmentsCashedIn, 3);
		TestEqual(TEXT("what the cash-in dealt is what F lost and the 50 health G had"), Quietus->DamageCashedIn, CashedIn,
				  0.5f);
		switch (Lane)
		{
		case 0:
			PlainBlow = OnS;
			WithoutTheRow = OnS;
			TestTrue(TEXT("control: the blow lands"), OnS > 0.0f);
			TestEqual(TEXT("control: without the row nothing more is sent at S"), Quietus->CashInSentAtTheStruck, 0.0f, 0.01f);
			break;
		case 2:
			WithoutTheRow = OnS;
			TestTrue(TEXT("set-up: with every roll a success the blow is a critical strike"), OnS > 1.2f * PlainBlow);
			break;
		case 1:
		case 3:
			TestEqual(bCrits ? TEXT("BESIDE A CRITICAL STRIKE THE SHARE IS 40% OF THE CASH-IN STILL")
							 : TEXT("THE ENEMY STRUCK ALSO LOSES 40% OF ALL THE CASH-IN DEALT"),
					  (OnS - WithoutTheRow) / (0.4f * CashedIn), 1.0f, 0.02f);
			break;
		default:
			TestEqual(TEXT("AN ENEMY THAT EVADES THE BLOW LOSES NOTHING, THE SHARE INCLUDED"), OnS, 0.0f, 0.01f);
			break;
		}
	}
	return true;
}

// ==========================================================================
// Searing Lash: DEM-WHP-H-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSearingLashCracksBehindTest,
	"Cataclysm.ThirdSkillEnchantment.SearingLashCracksBehindAsWellFor70PercentOfItsDamageAndSetsAlightThere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Searing Lash cracked along +X. An enemy 3 m ahead and one 3 m straight behind; one 3 m away and 60 degrees off straight
 * behind, outside the lash's own 45 degrees turned round and inside a half circle; one 8 m straight behind, past its 5 m.
 * LANE 0, the row (70): the one behind loses 70% of what the one ahead does and is set alight, and the other two lose
 * nothing. LANE 1, CONTROL, no row: only the one ahead is struck. The one ahead loses the same in both: the swing's whole
 * blow, once.
 */
bool FCataclysmSearingLashCracksBehindTest::RunTest(const FString&)
{
	using namespace CataclysmThirdSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	float AheadWithTheRow = 0.0f;
	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Ahead = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Behind = EnemyAt(World, Origin + FVector(-3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Aslant = EnemyAt(World, Origin + FVector(-1.5f * M, 2.6f * M, 0.0f));
		ACataclysmEnemyCharacter* FarBehind = EnemyAt(World, Origin + FVector(-8.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and four enemies"), User && Ahead && Behind && Aslant && FarBehind))
		{
			return false;
		}
		if (bRow)
		{
			Wear(User, {{UCataclysmStrikeSkill::StrikeCracksBackPercentStat, 70.0f, SearingLashRowTags}});
		}
		UCataclysmStrikeSkill* Lash = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, SearingLashCell,
																	SearingLashTags, TEXT("Searing Lash"), 282.0f);
		if (!TestTrue(TEXT("set-up: Searing Lash is used"), UseAfresh(User, Lash, ECataclysmAbilitySlot::Heavy)))
		{
			return false;
		}
		const float OnAhead = LostBy(Ahead);
		AddInfo(FString::Printf(TEXT("SEARING LASH lane %d: ahead lost %.1f, behind %.1f, 60 degrees off %.1f, 8 m behind %.1f"),
								Lane, OnAhead, LostBy(Behind), LostBy(Aslant), LostBy(FarBehind)));
		if (!TestTrue(TEXT("the enemy ahead is struck and set alight"), OnAhead > 0.0f && Burns(Ahead)))
		{
			return false;
		}
		TestEqual(TEXT("an enemy outside the lash's own 45 degrees turned round is not struck"), LostBy(Aslant), 0.0f, 0.01f);
		TestEqual(TEXT("nor one past its 5 m"), LostBy(FarBehind), 0.0f, 0.01f);
		if (bRow)
		{
			AheadWithTheRow = OnAhead;
			TestEqual(TEXT("THE ENEMY STRAIGHT BEHIND LOSES 70% OF WHAT THE ONE AHEAD DOES"), LostBy(Behind) / OnAhead, 0.7f,
					  0.01f);
			TestTrue(TEXT("AND IS SET ALIGHT, as the lash's own sentence says"), Burns(Behind));
		}
		else
		{
			TestEqual(TEXT("control: without the row nobody behind is struck"), LostBy(Behind), 0.0f, 0.01f);
			TestFalse(TEXT("control: or set alight"), Burns(Behind));
			TestEqual(TEXT("the enemy ahead loses the same with the row and without"), AheadWithTheRow / OnAhead, 1.0f, 0.01f);
		}
	}
	return true;
}

// ==========================================================================
// Armor Piercing Bolt
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPiercingBoltFromAGadgetTest,
	"Cataclysm.ThirdSkillEnchantment.ArmorPiercingBoltIsFiredFromTheGadgetNearestTheAimAndFlies14MetresFromIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy 32 m ahead, aimed at: far past the bolt's 14 m from the user. LANE 0, the row and two Bolt Turrets of the
 * user's, one 20 m ahead, which is 12 m from the enemy, and one 2 m ahead: the enemy is struck, so the bolt left the
 * turret nearest the aim. LANE 1, CONTROL, no row, the same turrets: the bolt stops 14 m from the user and the enemy
 * loses nothing. LANE 2, the row and nothing standing, the enemy 10 m ahead: the bolt leaves the user and strikes, for
 * what it took in lane 0: it is the user's own shot, wherever it leaves. LANE 3, the row, and where the far turret stood
 * an imp and a Spike Trap instead: neither is a gadget, so the bolt leaves the user and the enemy loses nothing.
 *
 * Each lane also reads where the bolt was fired from and how far along the line it got, so no lane passes with a bolt that
 * never flew.
 */
bool FCataclysmPiercingBoltFromAGadgetTest::RunTest(const FString&)
{
	using namespace CataclysmThirdSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	float FromTheTurret = 0.0f;
	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		const bool bRow = Lane != 1;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector EnemyAtPoint = Origin + FVector((Lane == 2 ? 10.0f : 32.0f) * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, EnemyAtPoint);
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Enemy))
		{
			return false;
		}
		const auto Stand = [User, &Origin](float Ahead, float Aside, const TCHAR* Type)
		{
			return ACataclysmMinion::Spawn(User, Origin + FVector(Ahead * M, Aside * M, 0.0f), /*Lifetime=*/60.0f,
										   /*bBurns=*/false, Type);
		};
		if (Lane < 2)
		{
			const ACataclysmMinion* NearTheAim = Stand(20.0f, 0.0f, TEXT("BoltTurret"));
			const ACataclysmMinion* NearTheUser = Stand(2.0f, 3.0f, TEXT("BoltTurret"));
			if (!TestTrue(TEXT("set-up: two gadgets stand"),
						  NearTheAim && NearTheUser && NearTheAim->IsGadget() && NearTheUser->IsGadget()))
			{
				return false;
			}
		}
		else if (Lane == 3)
		{
			const ACataclysmMinion* Creature = Stand(20.0f, 0.0f, TEXT(""));
			const ACataclysmMinion* Trap = Stand(20.0f, 3.0f, TEXT("SpikeTrap"));
			if (!TestTrue(TEXT("set-up: a creature and a trap stand, neither a gadget"),
						  Creature && Trap && !Creature->IsGadget() && !Trap->IsGadget() && Trap->IsTrap()))
			{
				return false;
			}
		}
		if (bRow)
		{
			Wear(User, {{UCataclysmProjectileSkill::ProjectileFiredFromAGadgetStat, 1.0f, PiercingBoltRowTags}});
		}
		UCataclysmProjectileSkill* Bolt = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Heavy, PiercingBoltCell, PiercingBoltTags, TEXT("Armor Piercing Bolt"), 329.0f);
		if (!TestTrue(TEXT("set-up: Armor Piercing Bolt is used, aimed at the enemy"), UseAimedAt(User, Bolt, EnemyAtPoint)))
		{
			return false;
		}
		// THE TEST CLOCK MOVES NO ACTOR, so the bolt is stepped here as its own tick would step it. Where it was fired
		// from and where it got to are read from it, in metres ahead of the user.
		float FiredFrom = -1.0f;
		float GotTo = -1.0f;
		RunUntil(World, [Bolt, &Origin, &FiredFrom, &GotTo]()
		{
			if (ACataclysmProjectile* Shot = Bolt->InFlight.Get(); IsValid(Shot) && !Shot->bFinished)
			{
				Shot->Step(0.05f);
				FiredFrom = static_cast<float>(Shot->StartedAt.X - Origin.X) / M;
				GotTo = static_cast<float>(Shot->FurthestReached.X - Origin.X) / M;
			}
			return !Bolt->IsActive();
		}, 3.0f);
		TestFalse(TEXT("set-up: the bolt's flight ended"), Bolt->IsActive());
		const float Took = LostBy(Enemy);
		AddInfo(FString::Printf(TEXT("ARMOR PIERCING BOLT lane %d: fired %.2f m ahead of the user, it got to %.2f m; the enemy "
									 "%.1f m away lost %.1f"),
								Lane, FiredFrom, GotTo, Apart(Enemy, Origin) / M, Took));
		TestEqual(*FString::Printf(TEXT("lane %d: the bolt left %s"), Lane,
								   Lane == 0 ? TEXT("THE TURRET NEAREST THE AIM") : TEXT("the user")),
				  FiredFrom, Lane == 0 ? 20.0f : 0.0f, 0.05f);
		if (Lane == 1 || Lane == 3)
		{
			TestEqual(*FString::Printf(TEXT("lane %d: with no enemy on its way the bolt flew 14 m"), Lane), GotTo - FiredFrom,
					  14.0f, 0.05f);
		}
		switch (Lane)
		{
		case 0:
			FromTheTurret = Took;
			TestTrue(TEXT("THE BOLT FROM THE TURRET NEAREST THE AIM STRIKES THE ENEMY 32 M AWAY"), Took > 0.0f);
			break;
		case 1:
			TestEqual(TEXT("control: without the row it stops 14 m from the user and the enemy loses nothing"), Took, 0.0f,
					  0.01f);
			break;
		case 2:
			TestTrue(TEXT("with nothing standing the bolt leaves the user and strikes"), Took > 0.0f);
			TestEqual(TEXT("FOR THE SAME AS FROM THE TURRET: IT IS THE USER'S OWN SHOT"),
					  Took > 0.0f ? FromTheTurret / Took : 0.0f, 1.0f, 0.01f);
			break;
		default:
			TestEqual(TEXT("NEITHER A CREATURE NOR A TRAP IS A GADGET: THE BOLT LEAVES THE USER AND FALLS SHORT"), Took, 0.0f,
					  0.01f);
			break;
		}
	}
	return true;
}

// ==========================================================================
// Tether: DEM-WHP-S-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTetherBindsMoreTest,
	"Cataclysm.ThirdSkillEnchantment.TetherBindsEachPairOfUpTo4EnemiesAndADeathTakesOnlyItsOwnLines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Tether used among enemies standing 4 to 10 m ahead, the nearest four within 5 m of each other. No row and four enemies,
 * CONTROL: one line. A row of 3: three lines, one between each pair of the nearest three, and none to the fourth. A row of
 * 4: six lines; the nearest enemy dies, and at the next check its three lines are gone and the other three hold. A row of
 * 4 and two enemies: one line, as without the row. A row of 4 and one enemy: none. Rows of 3 and of 4 on two items, and six
 * enemies: six lines, so the larger row counts and not the seven the two would add up to.
 */
bool FCataclysmTetherBindsMoreTest::RunTest(const FString&)
{
	using namespace CataclysmThirdSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	struct FLane
	{
		TArray<float> Rows;
		int32 Enemies;
		int32 Lines;
		const TCHAR* Says;
	};
	const TArray<FLane> Lanes = {
		{{}, 4, 1, TEXT("control: without the row two of four enemies are bound, by one line")},
		{{3.0f}, 4, 3, TEXT("THREE ENEMIES, A LINE BETWEEN EACH PAIR")},
		{{4.0f}, 4, 6, TEXT("FOUR ENEMIES, A LINE BETWEEN EACH PAIR")},
		{{4.0f}, 2, 1, TEXT("with two enemies the row binds the two")},
		{{4.0f}, 1, 0, TEXT("with one it binds nothing")},
		{{3.0f, 4.0f}, 6, 6, TEXT("OF TWO ROWS THE LARGER COUNTS: FOUR ENEMIES OF SIX")},
	};
	const FVector Places[] = {
		FVector(4.0f * M, 0.0f, 0.0f),		  FVector(5.5f * M, 2.0f * M, 0.0f),  FVector(5.5f * M, -2.0f * M, 0.0f),
		FVector(7.5f * M, 0.0f, 0.0f),		  FVector(10.0f * M, 1.5f * M, 0.0f), FVector(10.0f * M, -1.5f * M, 0.0f),
	};
	for (int32 Index = 0; Index < Lanes.Num(); ++Index)
	{
		const FLane& Lane = Lanes[Index];
		const FVector Origin(0.0f, LaneApart * Index, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		TArray<ACataclysmEnemyCharacter*> Enemies;
		for (int32 Each = 0; Each < Lane.Enemies; ++Each)
		{
			Enemies.Add(EnemyAt(World, Origin + Places[Each]));
		}
		if (!TestTrue(TEXT("set-up: a user and the enemies"), User && !Enemies.Contains(nullptr)))
		{
			return false;
		}
		if (Lane.Rows.Num() == 1)
		{
			Wear(User, {{UCataclysmProjectileSkill::TetherMostEnemiesStat, Lane.Rows[0], TetherRowTags}});
		}
		else if (Lane.Rows.Num() == 2)
		{
			Wear(User, {{UCataclysmProjectileSkill::TetherMostEnemiesStat, Lane.Rows[0], TetherRowTags},
						{UCataclysmProjectileSkill::TetherMostEnemiesStat, Lane.Rows[1], TetherRowTags}});
		}
		UCataclysmProjectileSkill* Tether = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Special, TetherCell, TetherTags, TEXT("Tether"), 100.0f);
		if (!TestTrue(TEXT("set-up: Tether is used, aimed at the nearest enemy"),
					  UseAimedAt(User, Tether, Enemies[0]->GetActorLocation())))
		{
			return false;
		}
		/** The lines of this use that still hold, and how many of them have `End` at one end. */
		const auto Holding = [Tether](const AActor* End)
		{
			int32 Count = 0;
			for (const TWeakObjectPtr<ACataclysmTether>& Line : Tether->TethersBound)
			{
				const ACataclysmTether* Held = Line.Get();
				Count += Held && Held->IsHolding() && (!End || Held->First.Get() == End || Held->Second.Get() == End) ? 1 : 0;
			}
			return Count;
		};
		AddInfo(FString::Printf(TEXT("TETHER lane %d: %d enemies, %d lines"), Index, Lane.Enemies, Holding(nullptr)));
		TestEqual(Lane.Says, Holding(nullptr), Lane.Lines);
		TestEqual(TEXT("the first line is the one the use names"), Tether->Tethered.Get(),
				  Tether->TethersBound.IsEmpty() ? nullptr : Tether->TethersBound[0].Get());
		if (Index == 1)
		{
			TestEqual(TEXT("each of the nearest three is at one end of two lines"),
					  FMath::Min3(Holding(Enemies[0]), Holding(Enemies[1]), Holding(Enemies[2])), 2);
			TestEqual(TEXT("and the fourth of none"), Holding(Enemies[3]), 0);
		}
		if (Index == 2)
		{
			TestEqual(TEXT("each of the four is at one end of three lines"),
					  FMath::Min(FMath::Min3(Holding(Enemies[0]), Holding(Enemies[1]), Holding(Enemies[2])),
								 Holding(Enemies[3])),
					  3);
			// ONE DIES, AND EVERY LINE MEASURES ITSELF.
			UCataclysmSkillEffects::MarkDead(Enemies[0]);
			const TArray<TWeakObjectPtr<ACataclysmTether>> Bound = Tether->TethersBound;
			int32 Standing = 0;
			for (const TWeakObjectPtr<ACataclysmTether>& Line : Bound)
			{
				if (ACataclysmTether* Held = Line.Get())
				{
					Held->Check();
				}
				Standing += Line.IsValid() ? 1 : 0;
			}
			TestEqual(TEXT("ITS THREE LINES GO AND THE OTHER THREE STAND"), Standing, 3);
			TestEqual(TEXT("and hold"), Holding(nullptr), 3);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
