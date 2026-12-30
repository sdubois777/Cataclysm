// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The fifth batch of War skill enchantments that change how a skill is delivered, approved by the coordinating session
 * on 2026-12-19 (code only: no item rolls them until the design workbook's rows are written):
 *
 * - WAR-WHP-U-6, "Your Whirlwind of Steel is left as a 7 meter storm where you cast it for 4 seconds, and you act freely
 *   meanwhile, but its lashes deal 78% less damage". `strike_spin_left_where_cast`; the 78% is a second, generic row.
 * - WAR-FST-U-1, "During Unchained Fury every punch also hits the nearest other enemy within 4 metres for 50% damage".
 *   `buff_melee_hits_chain_metres`.
 * - WAR-GS-P-2, "Your War Shout plants your greatsword's banner where you shout for its 10 seconds: you and your allies
 *   (minions) within 6 meters of the banner get the full bonus, and nobody gets it anywhere else".
 *   `buff_planted_as_banner_metres`.
 * - WAR-ALL-A-2, "Every 2 seconds Blood and Iron strikes the enemy inside it with the most armour for 40% weapon damage
 *   with 100% bleed chance". `aura_strikes_most_armoured_percent`.
 * - WAR-SHD-S-3, "Your Shield Wall is 8 meters long and bends around you in a half circle".
 *   `wall_bends_into_half_ring_metres`.
 *
 * All under `Cataclysm.WarDeliveryFive.`. EACH SKILL IS ITS `game/Data/WeaponSkills.csv` SHAPE AND TAG CELLS, VERBATIM,
 * with the row's own damage figure (-1, none stated); the punch Unchained Fury chains is a plain melee strike of this
 * file's, since no fist row strikes two enemies without knocking them away. Each row is scoped by the skill's weapon,
 * element and slot, as the workbook's row will be. The helpers are `CataclysmWarDeliveryFourTests.cpp`'s, in a namespace
 * of this file's own, since a unity build joins .cpp files.
 */
namespace CataclysmWarDeliveryFiveTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 80.0f * M;

	constexpr const TCHAR* WhirlwindCell = TEXT("Radius=7; Angle=360; Duration=4; Interval=0.5; Ailment=Bleed; "
												"Effect=Cripple; EffectMagnitude=30; EffectDuration=1");
	constexpr const TCHAR* WhirlwindTags = TEXT("Item.Weapon.Whip, Element.War, Type.AOE.Aura, Keyword.DoT.Bleed, "
												"Type.Melee, Keyword.CC, Slot.Ultimate");
	constexpr const TCHAR* WhirlwindRowTags = TEXT("Item.Weapon.Whip, Element.War, Slot.Ultimate");

	constexpr const TCHAR* FuryCell = TEXT("Duration=6; Immune=Stun, Slow, Displacement; EveryBlow=1; Ailment=Bleed; "
										   "AilmentChance=50; HitBonusOfMaximumHealth=10");
	constexpr const TCHAR* FuryTags = TEXT("Item.Weapon.Fist, Element.War, Stat.Defense.Life, Keyword.DoT.Bleed, "
										   "Type.Buff, Slot.Ultimate");
	constexpr const TCHAR* FuryRowTags = TEXT("Item.Weapon.Fist, Element.War, Slot.Ultimate");
	constexpr const TCHAR* PunchCell = TEXT("Radius=2; Angle=90");
	constexpr const TCHAR* PunchTags = TEXT("Item.Weapon.Fist, Element.War, Type.Strike, Type.Melee, Slot.Basic");

	constexpr const TCHAR* WarShoutCell =
		TEXT("Duration=10; Grants=damage:increased:20,armor:increased:15; AllyRadius=10; AllySharePercent=50");
	constexpr const TCHAR* WarShoutTags = TEXT("Item.Weapon.Greatsword, Element.War, Stat.Offense.Global, "
											   "Stat.Defense.Armor, Type.Buff, Slot.Support");
	constexpr const TCHAR* WarShoutRowTags = TEXT("Item.Weapon.Greatsword, Element.War, Slot.Support");

	constexpr const TCHAR* BloodAndIronCell = TEXT("Radius=10; Interval=1; EnemyArmourRemoved=10; "
												   "EnemyMovementSpeedReduced=15; AllyMovementSpeed=15; Immune=Slow; "
												   "AllyImmune=Slow");
	constexpr const TCHAR* BloodAndIronTags = TEXT("Element.War, Type.AOE.Aura, Stat.Defense.Armor, Stat.Offense.Global, "
												   "Stat.Utility.Movespeed, Stat.Resource.Mana, Slot.Aura");
	constexpr const TCHAR* BloodAndIronRowTags = TEXT("Element.War, Slot.Aura");

	constexpr const TCHAR* ShieldWallCell =
		TEXT("Duration=8; Terrain=Wall; TerrainSize=4; TerrainDuration=8; WallSheltersPercent=50");
	constexpr const TCHAR* ShieldWallTags = TEXT("Item.Weapon.Shield, Element.War, Stat.Defense.Global, "
												 "Stat.Defense.Ranged, Type.Buff, Slot.Special");
	constexpr const TCHAR* ShieldWallRowTags = TEXT("Item.Weapon.Shield, Element.War, Slot.Special");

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

	/** Set `Who`'s armour attribute. */
	void ArmourOf(const AActor* Who, float Armour)
	{
		if (UCataclysmAbilitySystemComponent* System = SystemOf(Who))
		{
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), Armour);
		}
	}

	/** What `Actor` has lost: its maximum health less its health. */
	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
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
			 float DamagePercent = -1.0f)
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

	/** Whether the buff's own stat lines hold a line on `Stat` now: what `LayGrants` laid and `LiftGrants` has not. */
	bool BuffLineOn(const AActor* Who, const TCHAR* Stat)
	{
		const UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System && System->SkillBuffStatModifiers().Contains(FName(Stat));
	}

	/** How much more armour an ally's buff has laid on `Who` now, in percent. */
	float ArmourLaidOn(const AActor* Who)
	{
		const UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System ? System->ArmourIncreasedPercentNow() : -1.0f;
	}

	/** Run the clock in twentieths of a second until `Done` says so, or `Seconds` pass. Whether it said so. */
	template <typename TDone>
	bool RunUntil(UWorld* World, TDone Done, float Seconds = 2.0f)
	{
		for (float Run = 0.0f; Run < Seconds; Run += 0.05f)
		{
			if (Done())
			{
				return true;
			}
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		return Done();
	}
}

// ==========================================================================
// WAR-WHP-U-6: Whirlwind of Steel is left as a storm where it is cast.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarDeliveryFiveWhirlwindTest,
	"Cataclysm.WarDeliveryFive.WhirlwindOfSteelIsLeftAsAStormWhereItIsCastAndLetsItsUserGo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A user spins Whirlwind of Steel with an enemy 3 m east of it, the "cast" enemy. Once the first swing has landed the
 * test moves the user 30 m east, where a second enemy, the "moved" one, stands 3 m further on, 33 m from the cast point
 * and far outside the storm's 7 m.
 *
 * - LANE 0, THE ROW: the cast enemy keeps losing health after the move, the moved enemy loses nothing; the spin has let
 *   its user go (`bStormLetItsUserGo`) and a hit no longer cuts it short (`CanBeInterruptedByAHit`).
 * - LANE 1, THE CONTROL, NO ROW: the spin goes with its user. The cast enemy loses nothing after the move and the moved
 *   enemy is struck; the spin has not let its user go and a hit would cut it short.
 * - BOTH LANES: the cooldown is running once the first swing has landed, and the same in both, within a twentieth of a
 *   second: it starts at the cast, row or no row (ruled 2026-12-19).
 */
bool FCataclysmWarDeliveryFiveWhirlwindTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryFiveTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	float CooldownAfterFirst[2] = {0.0f, 0.0f};
	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* AtCast = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* AtMove = EnemyAt(World, Origin + FVector(33.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && AtCast && AtMove))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmStrikeSkill::StrikeSpinLeftWhereCastStat, 1.0f, WhirlwindRowTags}});
		}
		UCataclysmStrikeSkill* Spin = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Ultimate, WhirlwindCell, WhirlwindTags, TEXT("Whirlwind of Steel"));
		if (!TestTrue(TEXT("set-up: Whirlwind of Steel is used"), Spin && Use(User, Spin))
			|| !TestTrue(TEXT("set-up: its first swing is made"),
						 RunUntil(World, [Spin]() { return Spin->SwingsMade > 0; })))
		{
			return false;
		}
		const float CastLostAtFirst = LostBy(AtCast);
		CooldownAfterFirst[Lane] = CooldownLeft(User, ECataclysmAbilitySlot::Ultimate);
		if (!TestTrue(FString::Printf(TEXT("LANE %d set-up: the first swing struck the enemy at the cast (%.2f)"), Lane,
									  CastLostAtFirst),
					  CastLostAtFirst > 0.0f))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("LANE %d: the spin is a storm left where it was cast exactly when the row is worn"),
								  Lane),
				  Spin->bLeftAsAStormThisUse, bRow);
		TestEqual(FString::Printf(TEXT("LANE %d: and has let its user go exactly then"), Lane), Spin->bStormLetItsUserGo,
				  bRow);
		TestEqual(FString::Printf(TEXT("LANE %d: and a hit cuts it short exactly when it has not"), Lane),
				  Spin->CanBeInterruptedByAHit(), !bRow);

		// THE FIRST SWING'S BLEED TAKEN OFF, since it ticks on an enemy that stands still (issue #2929) and only the
		// swings after the move are asked about below.
		UCataclysmAbilitySystemComponent* AtCastSystem =
			Cast<UCataclysmAbilitySystemComponent>(AtCast->GetAbilitySystemComponent());
		if (!TestNotNull(TEXT("set-up: the ability system of the enemy at the cast"), AtCastSystem))
		{
			return false;
		}
		AtCastSystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(UCataclysmDebuffs::BleedTag()));

		User->SetActorLocation(Origin + FVector(30.0f * M, 0.0f, User->GetActorLocation().Z));
		const int32 SwingsAtTheMove = Spin->SwingsMade;
		RunUntil(World, [Spin]() { return !Spin->IsActive(); }, 6.0f);
		AddInfo(FString::Printf(TEXT("LANE %d: %d swings, %d after the move; the cast enemy lost %.2f, %.2f of it at the "
									 "first swing; the moved enemy lost %.2f; cooldown after the first swing %.2f s"),
								Lane, Spin->SwingsMade, Spin->SwingsMade - SwingsAtTheMove, LostBy(AtCast),
								CastLostAtFirst, LostBy(AtMove), CooldownAfterFirst[Lane]));
		TestFalse(FString::Printf(TEXT("LANE %d set-up: the spin has ended"), Lane), Spin->IsActive());
		TestTrue(FString::Printf(TEXT("LANE %d set-up: it swung again after the move"), Lane),
				 Spin->SwingsMade > SwingsAtTheMove);
		TestTrue(FString::Printf(TEXT("LANE %d: the cooldown runs once the first swing has landed"), Lane),
				 CooldownAfterFirst[Lane] > 0.0f);
		if (bRow)
		{
			TestTrue(TEXT("THE STORM STAYS: the enemy at the cast point keeps losing health after its user has gone"),
					 LostBy(AtCast) > CastLostAtFirst);
			TestEqual(TEXT("and the enemy where the user went loses nothing"), LostBy(AtMove), 0.0f);
		}
		else
		{
			TestEqual(TEXT("CONTROL: the spin goes with its user: the enemy at the cast point loses nothing more"),
					  LostBy(AtCast), CastLostAtFirst, 0.01f);
			TestTrue(TEXT("CONTROL: and the enemy where the user went is struck"), LostBy(AtMove) > 0.0f);
		}
	}
	TestEqual(TEXT("THE COOLDOWN STARTS AT THE CAST, ROW OR NO ROW: the same in both lanes after the first swing"),
			  CooldownAfterFirst[0], CooldownAfterFirst[1], 0.05f);
	return true;
}

// ==========================================================================
// WAR-FST-U-1: during Unchained Fury every melee hit chains to the nearest other enemy.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarDeliveryFiveUnchainedFuryTest,
	"Cataclysm.WarDeliveryFive.UnchainedFuryChainsEachMeleeHitToTheNearestOtherEnemyWithinFourMetresForHalf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A user casts Unchained Fury and punches east (a 2 m, 90 degree melee strike). Every enemy's armour is nought, so a hit
 * and half of it are reduced alike.
 *
 * - LANE 0, THE ROW AT 4: one enemy is punched, 1.5 m east. A second stands 3 m from it, outside the punch, and a third
 *   5 m from it on the other side. The second loses half of what the first lost, the chained hit is half the hit as it
 *   was dealt, the chain struck it once, and the third loses nothing.
 * - LANE 1, THE CONTROL, NO ROW: the same ground. Only the first loses anything; nothing is chained.
 * - LANE 2, THE ROW, TWO ENEMIES PUNCHED TOGETHER: both stand inside the punch; a third stands 5.5 m from the first and
 *   4.5 m from the second, outside either's reach. Neither punched enemy chains onto the other, one blow struck both,
 *   so nothing is chained and each loses one punch, the same.
 */
bool FCataclysmWarDeliveryFiveUnchainedFuryTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryFiveTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bRow = Lane != 1;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* First = EnemyAt(World, Origin + FVector(1.5f * M, 0.0f, 0.0f));
		const FVector SecondAt = Lane == 2 ? FVector(1.5f * M, 1.0f * M, 0.0f) : FVector(1.5f * M, 3.0f * M, 0.0f);
		const FVector ThirdAt = Lane == 2 ? FVector(1.5f * M, 5.5f * M, 0.0f) : FVector(1.5f * M, -5.0f * M, 0.0f);
		ACataclysmEnemyCharacter* Second = EnemyAt(World, Origin + SecondAt);
		ACataclysmEnemyCharacter* Third = EnemyAt(World, Origin + ThirdAt);
		if (!TestTrue(TEXT("set-up: a user and three enemies"), User && First && Second && Third))
		{
			return false;
		}
		for (const AActor* Each : {static_cast<AActor*>(First), static_cast<AActor*>(Second), static_cast<AActor*>(Third)})
		{
			ArmourOf(Each, 0.0f);
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmSelfBuffSkill::BuffMeleeHitsChainMetresStat, 4.0f, FuryRowTags}});
		}
		UCataclysmSelfBuffSkill* Fury = Grant<UCataclysmSelfBuffSkill>(
			User, ECataclysmAbilitySlot::Ultimate, FuryCell, FuryTags, TEXT("Unchained Fury"));
		UCataclysmStrikeSkill* Punch = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::BasicAttack, PunchCell, PunchTags, TEXT("a punch"), 100.0f);
		if (!TestTrue(TEXT("set-up: Unchained Fury is cast"), Fury && Punch && Use(User, Fury) && Fury->IsActive()))
		{
			return false;
		}
		if (!TestTrue(TEXT("set-up: the punch is thrown"), Use(User, Punch)))
		{
			return false;
		}
		const float FirstLost = LostBy(First);
		AddInfo(FString::Printf(TEXT("LANE %d: first lost %.2f, second %.2f, third %.2f; chained %d, last %.2f onto %s"),
								Lane, FirstLost, LostBy(Second), LostBy(Third), Fury->HitsChained,
								Fury->LastChainedAmount, *GetNameSafe(Fury->LastChainedOnto.Get())));
		if (!TestTrue(FString::Printf(TEXT("LANE %d set-up: the punch struck the first enemy (%.2f)"), Lane, FirstLost),
					  FirstLost > 0.0f))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("LANE %d: the enemy outside every reach loses nothing"), Lane), LostBy(Third), 0.0f);
		if (Lane == 0)
		{
			TestEqual(TEXT("THE HIT CHAINS ONCE"), Fury->HitsChained, 1);
			TestTrue(TEXT("onto the enemy 3 m from the one punched"), Fury->LastChainedOnto.Get() == Second);
			TestEqual(TEXT("FOR HALF THE HIT: the chained hit is half what the first lost"), Fury->LastChainedAmount,
					  FirstLost * 0.5f, FirstLost * 0.02f);
			TestEqual(TEXT("and the second loses that half"), LostBy(Second), FirstLost * 0.5f, FirstLost * 0.02f);
		}
		else if (Lane == 1)
		{
			TestEqual(TEXT("CONTROL: with no row nothing is chained"), Fury->HitsChained, 0);
			TestEqual(TEXT("CONTROL: and the second enemy loses nothing"), LostBy(Second), 0.0f);
		}
		else
		{
			TestEqual(TEXT("LANE 2: ONE BLOW STRUCK BOTH, SO NEITHER CHAINS ONTO THE OTHER: nothing is chained"),
					  Fury->HitsChained, 0);
			TestEqual(TEXT("LANE 2: and the two punched enemies lose one punch each, the same"), LostBy(Second), FirstLost,
					  FirstLost * 0.02f);
		}
	}
	return true;
}

// ==========================================================================
// WAR-GS-P-2: War Shout is planted as a banner.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarDeliveryFiveWarShoutTest,
	"Cataclysm.WarDeliveryFive.WarShoutPlantsABannerWhoseWholeBonusReachesOnlyThoseWithinSixMetresAsTheyMove",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A user shouts War Shout with an ally 4 m east and one 8 m east.
 *
 * - LANE 0, THE ROW AT 6: a banner is planted where the user stands, its reach drawn as a ring of 6 m. The near ally
 *   carries the whole 15% more armour, not half; the far ally nothing. Then, a quarter second apart: the far ally walks
 *   in to 3 m and carries the whole 15%; the near ally walks out to 10 m and carries nothing; the user walks out to 10 m
 *   and holds no armour line of its own; the user walks back and holds it again. When the shout ends the ring is gone
 *   and nobody carries anything.
 * - LANE 1, THE CONTROL, NO ROW: no banner and no ring; both allies, within the row's own 10 m, carry half, 7.5%; the
 *   user walking 10 m off keeps its line.
 */
bool FCataclysmWarDeliveryFiveWarShoutTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryFiveTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float Tend = UCataclysmSelfBuffSkill::BannerCheckEverySeconds + 0.1f;

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Near = UserAt(World, Origin + FVector(4.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Far = UserAt(World, Origin + FVector(8.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two allies"), User && Near && Far))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmSelfBuffSkill::BuffPlantedAsBannerMetresStat, 6.0f, WarShoutRowTags}});
		}
		UCataclysmSelfBuffSkill* Shout = Grant<UCataclysmSelfBuffSkill>(
			User, ECataclysmAbilitySlot::Support, WarShoutCell, WarShoutTags, TEXT("War Shout"));
		if (!TestTrue(TEXT("set-up: War Shout is cast"), Shout && Use(User, Shout) && Shout->IsActive()))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("LANE %d at the cast: banner %d, reach %.0f cm; near carries %.2f%%, far %.2f%%; the "
									 "user's armour line %d"),
								Lane, Shout->bBannerThisUse ? 1 : 0, Shout->BannerReachCm, ArmourLaidOn(Near),
								ArmourLaidOn(Far), BuffLineOn(User, TEXT("armor")) ? 1 : 0));
		TestTrue(FString::Printf(TEXT("LANE %d: the user holds its own armour line at the cast"), Lane),
				 BuffLineOn(User, TEXT("armor")));
		if (!bRow)
		{
			TestFalse(TEXT("CONTROL: no banner"), Shout->bBannerThisUse);
			TestFalse(TEXT("CONTROL: and no ring"), Shout->BannerRing.IsValid());
			TestEqual(TEXT("CONTROL: the near ally carries half the armour"), ArmourLaidOn(Near), 7.5f, 0.01f);
			TestEqual(TEXT("CONTROL: and so does the far one, within the row's own 10 m"), ArmourLaidOn(Far), 7.5f, 0.01f);
			User->SetActorLocation(Origin + FVector(-10.0f * M, 0.0f, User->GetActorLocation().Z));
			CataclysmTestWorld::RunClock(World, Tend);
			TestTrue(TEXT("CONTROL: walking 10 m off, the user keeps its own armour line"), BuffLineOn(User, TEXT("armor")));
			continue;
		}

		TestTrue(TEXT("A BANNER IS PLANTED"), Shout->bBannerThisUse);
		TestEqual(TEXT("reaching 6 m"), Shout->BannerReachCm, 600.0f, 0.01f);
		TestTrue(TEXT("where the user stood"), FVector::Dist2D(Shout->BannerAt, Origin) < 1.0f);
		// AS THE COMMON RING, OR AS THE SKILL'S OWN BANNER once its files are read in (`Cataclysm.WarGreatswordLooks.` tests that one), and never both.
		TestTrue(TEXT("ITS REACH IS DRAWN, ONCE"), Shout->BannerRing.IsValid() != FCataclysmSkillVisuals::IsAnySeen(Shout->BannerLooks));
		TestEqual(TEXT("THE NEAR ALLY CARRIES THE WHOLE 15% MORE ARMOUR, NOT HALF"), ArmourLaidOn(Near), 15.0f, 0.01f);
		TestEqual(TEXT("and the ally outside the banner's 6 m nothing"), ArmourLaidOn(Far), 0.0f, 0.01f);

		Far->SetActorLocation(Origin + FVector(3.0f * M, 2.0f * M, Far->GetActorLocation().Z));
		CataclysmTestWorld::RunClock(World, Tend);
		TestEqual(TEXT("AN ALLY THAT WALKS IN CARRIES THE WHOLE BONUS"), ArmourLaidOn(Far), 15.0f, 0.01f);
		TestTrue(TEXT("and is helped"), Shout->IsHelpingAtTheCast(Far));

		Near->SetActorLocation(Origin + FVector(10.0f * M, 0.0f, Near->GetActorLocation().Z));
		CataclysmTestWorld::RunClock(World, Tend);
		TestEqual(TEXT("AN ALLY THAT WALKS OUT CARRIES NOTHING"), ArmourLaidOn(Near), 0.0f, 0.01f);
		TestFalse(TEXT("and is helped no more"), Shout->IsHelpingAtTheCast(Near));

		User->SetActorLocation(Origin + FVector(-10.0f * M, 0.0f, User->GetActorLocation().Z));
		CataclysmTestWorld::RunClock(World, Tend);
		TestFalse(TEXT("THE USER WALKING OUT HOLDS NO ARMOUR LINE OF ITS OWN"), BuffLineOn(User, TEXT("armor")));
		TestTrue(TEXT("while the banner still stands"), Shout->IsActive());
		User->SetActorLocation(Origin + FVector(1.0f * M, 0.0f, User->GetActorLocation().Z));
		CataclysmTestWorld::RunClock(World, Tend);
		TestTrue(TEXT("AND WALKING BACK HOLDS IT AGAIN"), BuffLineOn(User, TEXT("armor")));

		RunUntil(World, [Shout]() { return !Shout->IsActive(); }, 11.0f);
		TestFalse(TEXT("set-up: the shout has ended"), Shout->IsActive());
		TestTrue(TEXT("WHEN IT ENDS THE RING IS TAKEN DOWN"), !Shout->BannerRing.IsValid() && Shout->BannerLooks.IsEmpty());
		TestEqual(TEXT("and the ally inside carries nothing"), ArmourLaidOn(Far), 0.0f, 0.01f);
		TestFalse(TEXT("and the user holds no line"), BuffLineOn(User, TEXT("armor")));
	}
	return true;
}

// ==========================================================================
// WAR-ALL-A-2: Blood and Iron strikes the most armoured enemy inside every 2 seconds.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarDeliveryFiveBloodAndIronTest,
	"Cataclysm.WarDeliveryFive.BloodAndIronStrikesTheMostArmouredEnemyInsideEveryTwoSecondsAndBleedsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A user switches on Blood and Iron (10 m). Its own pulse deals nothing, since its row states no damage (issue #2875).
 *
 * - LANE 0, THE ROW AT 40: enemies inside at 3 m with 1000 armour and at 5 m with 2000, and one outside at 12 m with
 *   5000. At 2.1 seconds one strike has been made, on the enemy with 2000; it has lost something and bleeds, and the
 *   others have lost nothing. The 2000 is read as 1800 then, less the aura's own 10%. At 4.1 seconds the second strike.
 * - LANE 1, THE ROW, A TIE: two enemies inside with 1500 armour each, at 6 m and at 3 m: the nearer is struck.
 * - LANE 2, THE ROW, NOBODY INSIDE: one enemy outside, at 12 m. At 4.1 seconds no strike has been made and it has lost
 *   nothing.
 * - LANE 3, THE CONTROL, NO ROW: lane 0's ground. At 4.1 seconds nobody has lost anything and no strike was made.
 */
bool FCataclysmWarDeliveryFiveBloodAndIronTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryFiveTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	struct FStands
	{
		float Metres;
		float Armour;
	};
	const TArray<FStands> Ground[4] = {
		{{3.0f, 1000.0f}, {5.0f, 2000.0f}, {12.0f, 5000.0f}},
		{{6.0f, 1500.0f}, {3.0f, 1500.0f}},
		{{12.0f, 5000.0f}},
		{{3.0f, 1000.0f}, {5.0f, 2000.0f}, {12.0f, 5000.0f}},
	};
	// Which of each lane's enemies the strikes are made on: none is -1.
	const int32 Struck[4] = {1, 1, -1, -1};
	UCataclysmAuraSkill* Auras[4] = {nullptr, nullptr, nullptr, nullptr};
	TArray<ACataclysmEnemyCharacter*> Enemies[4];
	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		for (int32 Index = 0; Index < Ground[Lane].Num(); ++Index)
		{
			// Each a little off the line, so no two stand where another does.
			ACataclysmEnemyCharacter* Enemy =
				EnemyAt(World, Origin + FVector(Ground[Lane][Index].Metres * M, 0.5f * M * Index, 0.0f));
			if (!TestNotNull(TEXT("set-up: an enemy"), Enemy))
			{
				return false;
			}
			ArmourOf(Enemy, Ground[Lane][Index].Armour);
			Enemies[Lane].Add(Enemy);
		}
		if (Lane != 3)
		{
			Carry(User, {{UCataclysmAuraSkill::AuraStrikesMostArmouredPercentStat, 40.0f, BloodAndIronRowTags}});
		}
		Auras[Lane] = Grant<UCataclysmAuraSkill>(User, ECataclysmAbilitySlot::Aura, BloodAndIronCell, BloodAndIronTags,
												 TEXT("Blood and Iron"));
		if (!TestTrue(TEXT("set-up: Blood and Iron is switched on"), Auras[Lane] && Use(User, Auras[Lane])
						  && Auras[Lane]->IsActive()))
		{
			return false;
		}
	}

	CataclysmTestWorld::RunClock(World, 2.1f);
	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		ACataclysmEnemyCharacter* Chosen = Enemies[Lane][Struck[Lane]];
		AddInfo(FString::Printf(TEXT("LANE %d at 2.1 s: %d strike(s), the last on %s; the chosen enemy lost %.2f and reads "
									 "%.1f armour"),
								Lane, Auras[Lane]->MostArmouredStrikes,
								*GetNameSafe(Auras[Lane]->LastMostArmouredStruck.Get()), LostBy(Chosen),
								UCataclysmAuraSkill::ArmourNowOf(Chosen)));
		TestEqual(FString::Printf(TEXT("LANE %d: ONE STRIKE AT 2 SECONDS"), Lane), Auras[Lane]->MostArmouredStrikes, 1);
		TestTrue(FString::Printf(TEXT("LANE %d: ON THE %s"), Lane,
								 Lane == 0 ? TEXT("MOST ARMOURED ENEMY INSIDE") : TEXT("NEARER OF TWO TIED")),
				 Auras[Lane]->LastMostArmouredStruck.Get() == Chosen);
		TestTrue(FString::Printf(TEXT("LANE %d: which lost something"), Lane), LostBy(Chosen) > 0.0f);
		TestTrue(FString::Printf(TEXT("LANE %d: AND BLEEDS"), Lane), UCataclysmDebuffs::IsBleeding(SystemOf(Chosen)));
		for (int32 Index = 0; Index < Enemies[Lane].Num(); ++Index)
		{
			if (Index != Struck[Lane])
			{
				TestEqual(FString::Printf(TEXT("LANE %d: enemy %d, not chosen, loses nothing: the pulse deals none"), Lane,
										  Index),
						  LostBy(Enemies[Lane][Index]), 0.0f);
			}
		}
	}
	TestEqual(TEXT("LANE 0: THE ARMOUR COMPARED IS AS THE ENEMY HAS IT NOW, LESS THE AURA'S OWN 10%"),
			  UCataclysmAuraSkill::ArmourNowOf(Enemies[0][1]), 1800.0f, 1.0f);

	CataclysmTestWorld::RunClock(World, 2.0f);
	TestEqual(TEXT("LANE 0: and a second strike at 4 seconds"), Auras[0]->MostArmouredStrikes, 2);
	TestEqual(TEXT("LANE 2: WITH NOBODY INSIDE, NO STRIKE"), Auras[2]->MostArmouredStrikes, 0);
	TestEqual(TEXT("LANE 2: and the enemy outside loses nothing"), LostBy(Enemies[2][0]), 0.0f);
	TestEqual(TEXT("CONTROL: with no row no strike"), Auras[3]->MostArmouredStrikes, 0);
	for (int32 Index = 0; Index < Enemies[3].Num(); ++Index)
	{
		TestEqual(FString::Printf(TEXT("CONTROL: enemy %d loses nothing"), Index), LostBy(Enemies[3][Index]), 0.0f);
	}
	return true;
}

// ==========================================================================
// WAR-SHD-S-3: Shield Wall bends into a half ring.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarDeliveryFiveShieldWallTest,
	"Cataclysm.WarDeliveryFive.ShieldWallBendsIntoAnEightMetreHalfRingAroundItsUserFacingItsAim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A user raises Shield Wall facing east.
 *
 * - LANE 0, THE ROW AT 8: the wall stands as half a ring round the user, 8 m along its bend, so its radius is 8/pi m,
 *   254.6 cm; eight of a whole ring's sixteen pieces; lets nobody through, its raiser included. The user inside it is
 *   sheltered 50% from a blow from 10 m east and from one 10 m east and 3 m north, and not from one 10 m west, behind.
 * - LANE 1, THE CONTROL, NO ROW: the wall along a line 1 m in front, 4 m long, no ring. The user behind it is sheltered
 *   50% from 10 m east and not from 10 m west.
 */
bool FCataclysmWarDeliveryFiveShieldWallTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryFiveTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmSkillTemplate::WallBendsIntoHalfRingMetresStat, 8.0f, ShieldWallRowTags}});
		}
		UCataclysmSelfBuffSkill* Wall = Grant<UCataclysmSelfBuffSkill>(
			User, ECataclysmAbilitySlot::Special, ShieldWallCell, ShieldWallTags, TEXT("Shield Wall"));
		if (!TestTrue(TEXT("set-up: Shield Wall is raised"), Wall && Use(User, Wall) && Wall->IsActive()))
		{
			return false;
		}
		ACataclysmTerrain* Raised = nullptr;
		for (TActorIterator<ACataclysmTerrain> It(World); It; ++It)
		{
			if (It->GetOwner() == User)
			{
				Raised = *It;
			}
		}
		if (!TestNotNull(TEXT("set-up: the wall stands"), Raised))
		{
			return false;
		}
		const FVector Here = User->GetActorLocation();
		const float FromFront = ACataclysmTerrain::ShelterLessPercentFor(User, Here + FVector(10.0f * M, 0.0f, 0.0f));
		const float FromFrontAside =
			ACataclysmTerrain::ShelterLessPercentFor(User, Here + FVector(10.0f * M, 3.0f * M, 0.0f));
		const float FromBehind = ACataclysmTerrain::ShelterLessPercentFor(User, Here + FVector(-10.0f * M, 0.0f, 0.0f));
		AddInfo(FString::Printf(TEXT("LANE %d: ring radius %.1f cm, arc %.0f degrees, %d pieces; sheltered %.1f%% from the "
									 "front, %.1f%% from the front aside, %.1f%% from behind"),
								Lane, Raised->RingRadiusCm, Raised->RingArcDegrees, Raised->WallPieces(), FromFront,
								FromFrontAside, FromBehind));
		TestEqual(FString::Printf(TEXT("LANE %d: SHELTERED 50%% FROM A BLOW IN FRONT"), Lane), FromFront, 50.0f, 0.01f);
		TestEqual(FString::Printf(TEXT("LANE %d: AND NOT FROM ONE BEHIND"), Lane), FromBehind, 0.0f, 0.01f);
		if (!bRow)
		{
			TestEqual(TEXT("CONTROL: a wall along a line, no ring"), Raised->RingRadiusCm, 0.0f);
			continue;
		}
		TestEqual(TEXT("A HALF RING 8 M ALONG ITS BEND: ITS RADIUS IS 8/PI M"), Raised->RingRadiusCm, 800.0f / UE_PI, 0.1f);
		TestEqual(TEXT("ON HALF THE CIRCLE"), Raised->RingArcDegrees, 180.0f, 0.01f);
		TestFalse(TEXT("not a whole ring"), Raised->IsWholeRing());
		TestEqual(TEXT("EIGHT OF A WHOLE RING'S SIXTEEN PIECES"), Raised->WallPieces(), 8);
		TestTrue(TEXT("ROUND THE USER"), FVector::Dist2D(Raised->GetActorLocation(), Here) < 1.0f);
		TestFalse(TEXT("IT LETS NOBODY THROUGH, ITS RAISER INCLUDED"), Raised->LetsThrough(User));
		TestEqual(TEXT("AND SHELTERS FROM A BLOW FROM THE FRONT, ASIDE"), FromFrontAside, 50.0f, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarDeliveryFiveBentWallBodyTest,
	"Cataclysm.WarDeliveryFive.TheBentShieldWallIsSeenAsItsOwnModelAndAsItsBlocksWhereItHasNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Bent both times: once where only the straight wall has a model, and once where the bent one has. ONLY THE LOOK DIFFERS. */
bool FCataclysmWarDeliveryFiveBentWallBodyTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryFiveTest;
	const TCHAR* const Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TStrongObjectPtr<UStaticMesh> Here(LoadObject<UStaticMesh>(nullptr, Cube));
	const FCataclysmBodyPart Parts[] = {{.Mesh = Cube}};
	for (const bool bHasOne : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FCataclysmMinionBody Bodies[] = {
			{.SkillRow = TEXT("War_Shield_Special"), .TypeName = bHasOne ? FCataclysmMinionBodies::ShieldWallRound : FCataclysmMinionBodies::ShieldWall,
			 .Parts = Parts}};
		const FCataclysmMinionBodies::FScopedRows Scoped(Bodies);
		ACataclysmEnemyCharacter* const User = UserAt(World, FVector::ZeroVector);
		Carry(User, {{UCataclysmSkillTemplate::WallBendsIntoHalfRingMetresStat, 8.0f, ShieldWallRowTags}});
		UCataclysmSelfBuffSkill* const Skill =
			Grant<UCataclysmSelfBuffSkill>(User, ECataclysmAbilitySlot::Special, ShieldWallCell, ShieldWallTags, TEXT("Shield Wall"));
		if (!TestNotNull(TEXT("set-up: the skill"), Skill))
		{
			return false;
		}
		Skill->SkillRow = TEXT("War_Shield_Special");
		ACataclysmTerrain* const Wall = Use(User, Skill) ? Skill->WallRaisedThisCast() : nullptr;
		const UInstancedStaticMeshComponent* const Blocks = Wall ? Wall->FindComponentByClass<UInstancedStaticMeshComponent>() : nullptr;
		if (!TestTrue(TEXT("set-up: a bent wall stands"), Blocks && Wall->RingRadiusCm > 0.0f))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 0.1f);
		const UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(Wall);
		const bool bShown = Shown && Shown->GetBody();
		TestEqual(FString::Printf(TEXT("with a model %d: it is seen as that"), bHasOne), bShown, bHasOne);
		TestEqual(FString::Printf(TEXT("with a model %d: its blocks are seen"), bHasOne), Blocks->IsVisible(), !bHasOne);
		TestEqual(FString::Printf(TEXT("with a model %d: they stop everything"), bHasOne), static_cast<int32>(Blocks->GetCollisionEnabled()),
				  static_cast<int32>(ECollisionEnabled::QueryAndPhysics));
		if (bShown && bHasOne)
		{
			TestTrue(TEXT("it stands where the caster stood"), FVector::Dist2D(Shown->GetStand()->GetComponentLocation(), User->GetActorLocation()) < 1.0);
			TestTrue(TEXT("facing what the wall faces"), Shown->GetStand()->GetForwardVector().Equals(Wall->ShelterFront, 0.01));
		}
		// AND A BLOW LANDED WHILE IT STANDS RAISES NO OTHER.
		ACataclysmEnemyCharacter* const Struck = UserAt(World, FVector(3.0f * M, 0.0f, 0.0f));
		if (TestNotNull(TEXT("set-up: somebody to strike"), Struck))
		{
			Skill->NoteBlowLanded(Struck, Struck->GetActorLocation(), /*bFromBehind=*/false, /*bCritical=*/false);
		}
		int32 Walls = 0;
		for (TActorIterator<ACataclysmTerrain> It(World); It; ++It)
		{
			++Walls;
		}
		TestEqual(TEXT("**A BLOW RAISES NO SECOND WALL**"), Walls, 1);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
