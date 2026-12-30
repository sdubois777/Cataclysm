// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTaunt.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Demonic's fifth delivery batch, accepted by the coordinating session on 2026-12-19 (code only: no item rolls them until
 * the design workbook's rows are written):
 *
 * - DEM-HAM-U-4, "Break the World opens three 6 meter bowls one after another in a line ahead of you".
 *   `slam_opens_bowls_in_a_line`.
 * - DEM-FST-S-5, "Blood Pyre leaves no pyre: its impact erupts 3 more times, once a second, for 50% of the impact damage
 *   each". `impact_erupts_again_percent`.
 * - DEM-WND-M-1, "Foul Wake leaves a burning after-image at your start that every enemy within 8 meters attacks for 3
 *   seconds, then it bursts for 80% weapon damage". `blink_leaves_a_decoy_seconds`.
 * - DEM-GS-H-5, "While you hold Backswing, each enemy that strikes you in melee is cut at once for 30% of the damage
 *   gathered so far, and the hold goes on". `hold_cuts_melee_attackers_percent`.
 * - DEM-FST-P-3, "Each hit that spends Martyr's Ember's store also strikes the nearest other enemy within 4 meters for
 *   the same amount". `store_spend_strikes_nearest_other_metres`.
 *
 * All under `Cataclysm.DemonicDeliveryB5.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row is
 * scoped by the skill's three tags, as the workbook's row will be. EVERY BODY IS A REAL CHARACTER, the user on the
 * players' side and the enemies on the monsters', each with no armour, evasion or block. A skill used with no player
 * controller is aimed along its user's facing, which is +X here, or at the point it is given. EVERY WORLD HAS BEGUN
 * PLAY, since Foul Wake's decoy is a minion of a named type. Criticals are pinned off after each world is made.
 *
 * DAMAGE IS READ AS "AT LEAST": several of these skills set their targets alight or leave burning ground, whose ticks may
 * add to a loss between two readings. Each test reads the skill's own count of what it struck for the exact figure.
 *
 * `CataclysmDemonicDeliveryB3Tests.cpp`'s helpers, in a namespace of this file's own, since a unity build joins files.
 */
namespace CataclysmDemonicDeliveryB5Test
{
	constexpr float M = 100.0f;
	constexpr float Health = 5000.0f;
	constexpr float LaneApart = 80.0f * M;

	/** Break the World, the Demonic Warhammer's ultimate, verbatim, and its 450%. */
	constexpr const TCHAR* BreakCell =
		TEXT("Radius=12; Angle=360; Burn=1; ForcedMovement=Knockdown; Terrain=Pit; TerrainSize=12; TerrainDuration=12");
	constexpr const TCHAR* BreakTags = TEXT("Item.Weapon.Warhammer, Element.Demonic, Type.AOE.PointBlank, "
											"Type.AOE.Persistent, Keyword.Stagger, Keyword.CC, Keyword.DoT.Burn, "
											"Type.Melee, Slot.Ultimate");
	constexpr const TCHAR* BreakRowTags = TEXT("Item.Weapon.Warhammer, Element.Demonic, Slot.Ultimate");
	constexpr float BreakPercent = 450.0f;

	/** Blood Pyre, the Demonic Fist's special, verbatim; 200% so its half is a round figure. */
	constexpr const TCHAR* PyreCell = TEXT("Range=12; Radius=3; Speed=1400; LandsAtAim=1; Burn=1; GroundRadius=3; "
										   "GroundDuration=8; GroundPercent=12.5; HealthCostPercent=8; "
										   "OwnGroundRegenPercent=200");
	constexpr const TCHAR* PyreTags = TEXT("Item.Weapon.Fist, Element.Demonic, Type.Projectile, Type.AOE.PointBlank, "
										   "Type.AOE.Persistent, Keyword.DoT.Burn, Stat.Resource.HP, "
										   "Stat.Recovery.Regen, Type.Ranged, Slot.Special");
	constexpr const TCHAR* PyreRowTags = TEXT("Item.Weapon.Fist, Element.Demonic, Slot.Special");
	constexpr float PyrePercent = 200.0f;

	/** Foul Wake, the Demonic Wand's movement, verbatim. */
	constexpr const TCHAR* WakeCell = TEXT("Mode=Blink; Range=8; Radius=3.5; Burn=1; GroundRadius=3.5; GroundDuration=6; "
										   "GroundPercent=16.7; GroundAtStartOnly=1; Effect=Shred; Backward=1");
	constexpr const TCHAR* WakeTags = TEXT("Item.Weapon.Wand, Element.Demonic, Type.Spell, Type.AOE.Persistent, "
										   "Type.Debuff, Stat.Defense.Resist, Keyword.DoT.Burn, Slot.Movement");
	constexpr const TCHAR* WakeRowTags = TEXT("Item.Weapon.Wand, Element.Demonic, Slot.Movement");

	/** Backswing, the Demonic Greatsword's heavy, verbatim. */
	constexpr const TCHAR* BackswingCell = TEXT("Radius=4.5; Angle=140; Burn=1; ChargeTime=2; MinDamagePercent=191; "
												"MaxDamagePercent=382; ChargeBreaksOn=Stagger");
	constexpr const TCHAR* BackswingTags = TEXT("Item.Weapon.Greatsword, Element.Demonic, Type.Strike, Type.Melee, "
												"Type.AOE.PointBlank, Keyword.DoT.Burn, Slot.Heavy");
	constexpr const TCHAR* BackswingRowTags = TEXT("Item.Weapon.Greatsword, Element.Demonic, Slot.Heavy");

	/** Martyr's Ember, the Demonic Fist's support, verbatim. */
	constexpr const TCHAR* EmberCell = TEXT("Duration=10; StoresFromHitTaken=40; StoreCapPercent=200; StoreSpentPerHit=50");
	constexpr const TCHAR* EmberTags = TEXT("Item.Weapon.Fist, Element.Demonic, Type.Buff, Stat.Defense.Retaliation, "
											"Stat.Offense.Global, Trigger.OnHit, Slot.Support");
	constexpr const TCHAR* EmberRowTags = TEXT("Item.Weapon.Fist, Element.Demonic, Slot.Support");

	/** One flat stat line a body carries, scoped by a tag cell (empty for every skill). */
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
	 * A character on `Team`'s side at `Where`, facing +X, with `MaxHealth`, 100 attack damage on the players' side and none
	 * on the monsters', a mana pool, and no armour, evasion or block.
	 */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team, float MaxHealth = Health)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(MaxHealth);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
			Made->SetArmour(0.0f);
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
				System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			}
		}
		return Made;
	}

	/**
	 * The user, on the players' side, WITH NO AI CONTROLLER. A spawned enemy character is possessed by its AI, and a
	 * user with 100 attack damage left with it attacks a nearby enemy whenever these tests run the clock: Backswing's
	 * first window found an enemy 1.5 m behind a held Backswing 100 down, with no row and nothing cut. Its skills are
	 * used through its ability system, which needs no controller. The enemies keep their AI: Foul Wake's decoy is
	 * chosen by it.
	 */
	ACataclysmEnemyCharacter* UserAt(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = BodyAt(World, Where, ECataclysmTeam::Players);
		if (Made)
		{
			Made->DetachFromControllerPendingDestroy();
		}
		return Made;
	}

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where, float MaxHealth = Health)
	{
		return BodyAt(World, Where, ECataclysmTeam::Monsters, MaxHealth);
	}

	float HealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** What `Actor` has lost: its maximum health less its health. */
	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) - HealthOf(Actor)
					  : -1.0f;
	}

	float Apart(const AActor* Actor, const FVector& Where)
	{
		return Actor ? static_cast<float>(FVector::Dist2D(Actor->GetActorLocation(), Where)) : -1.0f;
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

	/**
	 * A Fervour pool of `Maximum` on `Who`, held full. AN ENEMY CHARACTER'S ABILITY SYSTEM HOLDS NO CLASS RESOURCE SET, so
	 * one is added first, as `CataclysmSkillTemplateTests.cpp`'s fighter adds its sets.
	 */
	void GiveAPool(const AActor* Who, float Maximum)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return;
		}
		if (!System->HasAttributeSetForAttribute(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute()))
		{
			UCataclysmClassResourceAttributeSet* Resource =
				NewObject<UCataclysmClassResourceAttributeSet>(const_cast<AActor*>(Who));
			System->AddAttributeSetSubobject(Resource);
		}
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), Maximum);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Maximum);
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
			// AN ULTIMATE COSTS 50 FERVOUR, which these bodies have none of; the cost is not what these tests are about.
			Granted->FervourCostOverride = 0.0f;
		}
		return Granted;
	}

	bool Use(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System && Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/** Use `Skill` aimed at `Point`, through an `ATargetPoint` set as its `ClickedTarget`, as the first batch aims. */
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

	/** Run the clock in twentieths of a second until `Done` answers true, for at most `Seconds`. */
	template <typename F>
	bool RunUntil(UWorld* World, F Done, float Seconds = 2.0f)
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

	/**
	 * THE TEST CLOCK MOVES NO ACTOR, so every shot in the world is stepped here at sixty steps a second, as its tick would,
	 * and the clock run the same sixtieth, until `Done` answers true or `Seconds` have passed.
	 */
	template <typename F>
	bool StepEveryShotUntil(UWorld* World, F Done, float Seconds)
	{
		const float Sixtieth = 1.0f / 60.0f;
		for (float Spent = 0.0f; Spent < Seconds; Spent += Sixtieth)
		{
			if (Done())
			{
				return true;
			}
			TArray<ACataclysmProjectile*> Flying;
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				if (IsValid(*It) && !It->bFinished)
				{
					Flying.Add(*It);
				}
			}
			for (ACataclysmProjectile* Shot : Flying)
			{
				if (IsValid(Shot) && !Shot->bFinished)
				{
					Shot->Step(Sixtieth);
				}
			}
			CataclysmTestWorld::RunClock(World, Sixtieth, Sixtieth);
		}
		return Done();
	}

	/** Every terrain `Owner` has standing, nearest the world's origin along +X first. */
	TArray<ACataclysmTerrain*> TerrainOf(UWorld* World, const AActor* Owner)
	{
		TArray<ACataclysmTerrain*> Found;
		for (TActorIterator<ACataclysmTerrain> It(World); It; ++It)
		{
			if (IsValid(*It) && !It->IsActorBeingDestroyed() && It->GetOwner() == Owner)
			{
				Found.Add(*It);
			}
		}
		Found.Sort([](const ACataclysmTerrain& A, const ACataclysmTerrain& B)
		{
			return A.GetActorLocation().X < B.GetActorLocation().X;
		});
		return Found;
	}

	/** How many ground zones `Owner` has standing. */
	int32 GroundZonesOf(UWorld* World, const AActor* Owner)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && !It->IsActorBeingDestroyed() && It->GetOwner() == Owner)
			{
				++Count;
			}
		}
		return Count;
	}

	/** Every Foul Wake decoy in the world, alive and not going. */
	TArray<ACataclysmMinion*> DecoysIn(UWorld* World)
	{
		TArray<ACataclysmMinion*> Found;
		for (TActorIterator<ACataclysmMinion> It(World); It; ++It)
		{
			if (IsValid(*It) && !It->IsActorBeingDestroyed() && It->bIsFoulWakeDecoy
				&& !UCataclysmSkillEffects::IsDead(*It))
			{
				Found.Add(*It);
			}
		}
		return Found;
	}
}

namespace CataclysmDemonicDeliveryB5Test
{
	/** What a body on the players' side deals: 100, so a percent of weapon damage is that many points. */
	constexpr float WeaponDamage = 100.0f;

	/** Seconds of the test clock, in twentieths, until `Done` answers true; -1 if it has not within `Seconds`. */
	template <typename F>
	float SecondsUntil(UWorld* World, F Done, float Seconds)
	{
		for (float Spent = 0.0f; Spent <= Seconds; Spent += 0.05f)
		{
			if (Done())
			{
				return Spent;
			}
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		return -1.0f;
	}

	/** The can_shotgun row, on every skill. */
	FRow ShotgunRow()
	{
		return FRow{UCataclysmSkillTemplate::CanShotgunStat, 1.0f, TEXT("")};
	}

	// ----------------------------------------------------------------------
	// Break the World
	// ----------------------------------------------------------------------

	FRow BowlRow()
	{
		return FRow{UCataclysmStrikeSkill::SlamOpensBowlsInALineStat, 3.0f, BreakRowTags};
	}

	/** A user at `Where` carrying `Rows`, holding Break the World at its 450%. */
	UCataclysmStrikeSkill* BreakTheWorldOn(UWorld* World, const FVector& Where, std::initializer_list<FRow> Rows,
										   ACataclysmEnemyCharacter*& OutUser)
	{
		OutUser = UserAt(World, Where);
		if (!OutUser)
		{
			return nullptr;
		}
		Carry(OutUser, Rows);
		return Grant<UCataclysmStrikeSkill>(OutUser, ECataclysmAbilitySlot::Ultimate, BreakCell, BreakTags,
											TEXT("Break the World"), BreakPercent);
	}

	/** Where the bowl numbered `Index` (from nought) of a user at `From` facing +X is centred. */
	FVector BowlCentre(const FVector& From, int32 Index)
	{
		return From + FVector(UCataclysmStrikeSkill::BowlFirstCentreCm + UCataclysmStrikeSkill::BowlSpacingCm * Index,
							  0.0f, 0.0f);
	}

	// ----------------------------------------------------------------------
	// Blood Pyre
	// ----------------------------------------------------------------------

	FRow EruptionRow()
	{
		return FRow{UCataclysmProjectileSkill::ImpactEruptsAgainPercentStat, 50.0f, PyreRowTags};
	}

	/** A projectile_count row of one, on every skill: a second shot, fanned. */
	FRow SecondShotRow()
	{
		return FRow{UCataclysmProjectileSkill::ProjectileCountStat, 1.0f, TEXT("")};
	}

	/** A user at `Where` carrying `Rows`, holding Blood Pyre at 200%. */
	UCataclysmProjectileSkill* PyreOn(UWorld* World, const FVector& Where, std::initializer_list<FRow> Rows,
									  ACataclysmEnemyCharacter*& OutUser)
	{
		OutUser = UserAt(World, Where);
		if (!OutUser)
		{
			return nullptr;
		}
		Carry(OutUser, Rows);
		return Grant<UCataclysmProjectileSkill>(OutUser, ECataclysmAbilitySlot::Special, PyreCell, PyreTags,
												TEXT("Blood Pyre"), PyrePercent);
	}

	/**
	 * Runs the clock until `Pyre` has erupted `Count` times in its use. What `Enemy` lost in the twentieth it did, and
	 * through `OutAfterSeconds` how long that took; -1 for both when it did not within `Seconds`.
	 */
	float LossAtEruption(UWorld* World, const UCataclysmProjectileSkill* Pyre, const AActor* Enemy, int32 Count,
						 float Seconds, float& OutAfterSeconds)
	{
		OutAfterSeconds = -1.0f;
		for (float Spent = 0.0f; Spent < Seconds; Spent += 0.05f)
		{
			const float Before = LostBy(Enemy);
			CataclysmTestWorld::RunClock(World, 0.05f);
			if (Pyre->EruptionsThisUse >= Count)
			{
				OutAfterSeconds = Spent + 0.05f;
				return LostBy(Enemy) - Before;
			}
		}
		return -1.0f;
	}

	// ----------------------------------------------------------------------
	// Foul Wake
	// ----------------------------------------------------------------------

	FRow DecoyRow()
	{
		return FRow{UCataclysmMovementSkill::BlinkLeavesADecoySecondsStat, 3.0f, WakeRowTags};
	}

	/** Where every Foul Wake test aims, from a user at the origin, and where the blink goes: its 8 m AWAY from there. */
	const FVector WakeAim(6.0f * M, 0.0f, 0.0f);
	const FVector WakeArrival(-8.0f * M, 0.0f, 0.0f);

	/** A user at the origin carrying `Rows`, with a Fervour pool of `Pool` (none for 0), holding Foul Wake. */
	UCataclysmMovementSkill* WakeOn(UWorld* World, std::initializer_list<FRow> Rows, float Pool,
									ACataclysmEnemyCharacter*& OutUser)
	{
		OutUser = UserAt(World, FVector::ZeroVector);
		if (!OutUser)
		{
			return nullptr;
		}
		Carry(OutUser, Rows);
		if (Pool > 0.0f)
		{
			GiveAPool(OutUser, Pool);
		}
		return Grant<UCataclysmMovementSkill>(OutUser, ECataclysmAbilitySlot::Movement, WakeCell, WakeTags,
											  TEXT("Foul Wake"));
	}

	/** Aims `Wake` at `WakeAim`; whether it was used and `User` arrived within a metre of `WakeArrival`. */
	bool BlinkAway(UWorld* World, ACataclysmEnemyCharacter* User, UCataclysmMovementSkill* Wake)
	{
		return UseAimedAt(User, Wake, WakeAim)
			&& RunUntil(World, [User]() { return Apart(User, WakeArrival) < M; }, 1.0f);
	}

	float ReservedBy(const AActor* User)
	{
		return UCataclysmCommand::ReservedFervourOf(User);
	}

	// ----------------------------------------------------------------------
	// Backswing
	// ----------------------------------------------------------------------

	FRow CutRow()
	{
		return FRow{UCataclysmStrikeSkill::HoldCutsMeleeAttackersPercentStat, 30.0f, BackswingRowTags};
	}

	/** A user at the origin carrying `Rows`, holding Backswing. */
	UCataclysmStrikeSkill* BackswingOn(UWorld* World, std::initializer_list<FRow> Rows, ACataclysmEnemyCharacter*& OutUser)
	{
		OutUser = UserAt(World, FVector::ZeroVector);
		if (!OutUser)
		{
			return nullptr;
		}
		Carry(OutUser, Rows);
		return Grant<UCataclysmStrikeSkill>(OutUser, ECataclysmAbilitySlot::Heavy, BackswingCell, BackswingTags,
											TEXT("Backswing"));
	}

	/** An enemy 1.5 m BEHIND the user, outside Backswing's 140 degrees, so its release can never reach it. */
	ACataclysmEnemyCharacter* StrikerBehind(UWorld* World)
	{
		return EnemyAt(World, FVector(-1.5f * M, 0.0f, 0.0f));
	}

	/** A blow `Striker` lands on `User`: in melee or not, a tick of damage over time or not. */
	void StrikeTheUser(AActor* User, AActor* Striker, bool bMelee, bool bOverTime)
	{
		UCataclysmSkillTemplate::NoteBlowTaken(User, Striker, bMelee, bOverTime, /*DealtToHealth=*/50.0f);
	}

	// ----------------------------------------------------------------------
	// Martyr's Ember
	// ----------------------------------------------------------------------

	FRow EchoRow()
	{
		return FRow{UCataclysmSelfBuffSkill::StoreSpendStrikesNearestOtherMetresStat, 4.0f, EmberRowTags};
	}

	/** A narrow swing, 2.5 m and 60 degrees, that strikes the one enemy 2 m ahead. */
	constexpr const TCHAR* NarrowSwingCell = TEXT("Radius=2.5; Angle=60");

	/** A wide swing, 4 m all round. */
	constexpr const TCHAR* WideSwingCell = TEXT("Radius=4; Angle=360");

	constexpr const TCHAR* SwingTags = TEXT("Element.Demonic, Type.Strike, Type.Melee, Slot.Heavy");

	/** A user at the origin carrying `Rows`, with Martyr's Ember up and holding its full 200, and a swing to spend it. */
	struct FEmberUser
	{
		ACataclysmEnemyCharacter* User = nullptr;
		UCataclysmSelfBuffSkill* Ember = nullptr;
		UCataclysmStrikeSkill* Swing = nullptr;
		/** What one blow spends. */
		float Spend = 0.0f;

		FEmberUser(UWorld* World, std::initializer_list<FRow> Rows, const TCHAR* SwingCell)
		{
			User = UserAt(World, FVector::ZeroVector);
			if (!User)
			{
				return;
			}
			Carry(User, Rows);
			Ember = Grant<UCataclysmSelfBuffSkill>(User, ECataclysmAbilitySlot::Support, EmberCell, EmberTags,
												   TEXT("Martyr's Ember"));
			Swing = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, SwingCell, SwingTags,
												 TEXT("Molten Cleave"));
			if (!Ember || !Swing || !Use(User, Ember))
			{
				Ember = nullptr;
				return;
			}
			// FILLED BY A BLOW OF 500 FROM AN ENEMY 30 M BEHIND, which no echo can reach: 40% of it, cut to the 200 cap.
			ACataclysmEnemyCharacter* Filler = EnemyAt(World, FVector(-30.0f * M, 0.0f, 0.0f));
			UCataclysmSkillTemplate::NoteBlowTaken(User, Filler, /*bWasMelee=*/true, /*bWasDamageOverTime=*/false,
												   /*DealtToHealth=*/500.0f);
			Spend = Ember->StoreSpendPerBlow();
		}

		bool IsUsable() const { return User && Ember && Swing && Spend > 0.0f && Ember->Stored > 0.0f; }

		/** Swings, and runs the clock until `First` has lost health; whether it did. */
		bool SwingAt(UWorld* World, const AActor* First) const
		{
			return Use(User, Swing) && RunUntil(World, [First]() { return LostBy(First) > 0.0f; }, 1.0f);
		}
	};

	/** A second and a third skill to be told: Martyr's Ember in `Slot`, used and running, its store empty; or null. */
	UCataclysmSelfBuffSkill* EmberRunningIn(const AActor* User, ECataclysmAbilitySlot Slot)
	{
		UCataclysmSelfBuffSkill* Ember =
			Grant<UCataclysmSelfBuffSkill>(User, Slot, EmberCell, EmberTags, TEXT("Martyr's Ember"));
		return Ember && Use(User, Ember) && Ember->IsActive() ? Ember : nullptr;
	}

	/**
	 * While it lives, the first blow landed on `Struck` gives `User` one further ability, as a gadget's cast does, WITH THE
	 * LIST MADE FULL FIRST so that it has to move. THE MEMORY IT LEFT IS TAKEN AND FILLED WITH NOUGHTS until this goes: the
	 * editor leaves given back memory as it was, so a walk still reading there would otherwise read the old list and pass.
	 */
	struct FGivesASkillAtTheFirstBlow
	{
		bool bGiven = false;
		bool bMoved = false;

		FGivesASkillAtTheFirstBlow(UWorld* World, const AActor* User, const AActor* Struck)
			: Events(UCataclysmCombatEvents::In(World))
		{
			UCataclysmAbilitySystemComponent* System = SystemOf(User);
			if (!Events.IsValid() || !System)
			{
				return;
			}
			System->GetActivatableAbilities().Shrink();
			Heard = Events->OnHit.AddLambda([this, System, Struck](const FCataclysmHitNotice& Notice)
			{
				if (bGiven || Notice.Target != Struck)
				{
					return;
				}
				bGiven = true;
				TArray<FGameplayAbilitySpec>& List = System->GetActivatableAbilities();
				const void* const Was = List.GetData();
				const SIZE_T Bytes = List.GetAllocatedSize();
				System->GiveAbility(FGameplayAbilitySpec(UCataclysmStrikeSkill::StaticClass(), /*Level=*/1));
				bMoved = List.GetData() != Was;
				for (int32 Block = 0; Block < 16; ++Block)
				{
					Taken.Add(FMemory::MallocZeroed(Bytes, alignof(FGameplayAbilitySpec)));
				}
			});
		}

		~FGivesASkillAtTheFirstBlow()
		{
			if (Events.IsValid())
			{
				Events->OnHit.Remove(Heard);
			}
			for (void* Block : Taken)
			{
				FMemory::Free(Block);
			}
		}

		FGivesASkillAtTheFirstBlow(const FGivesASkillAtTheFirstBlow&) = delete;
		FGivesASkillAtTheFirstBlow& operator=(const FGivesASkillAtTheFirstBlow&) = delete;

	private:
		TWeakObjectPtr<UCataclysmCombatEvents> Events;
		FDelegateHandle Heard;
		TArray<void*> Taken;
	};
}

// ==========================================================================
// Break the World: DEM-HAM-U-4
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5BowlsOpenInALineTest,
	"Cataclysm.DemonicDeliveryB5.BreakTheWorldOpensThreeSixMetreBowlsOneAfterAnotherInALine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, the slam opens a 6 m pit 6 m ahead as it connects, a second 18 m ahead half a second later and a third
 * 30 m ahead half a second after that, and the use ends with the third. Each pit is Break the World's own at half its
 * 12 m.
 */
bool FCataclysmB5BowlsOpenInALineTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmStrikeSkill* Break = BreakTheWorldOn(World, FVector::ZeroVector, {BowlRow()}, User);
	if (!TestNotNull(TEXT("set-up: Break the World granted"), Break)
		|| !TestTrue(TEXT("set-up: it was used"), Use(User, Break))
		|| !TestTrue(TEXT("set-up: the slam connected and opened its first bowl"),
					 SecondsUntil(World, [Break]() { return Break->BowlsOpened >= 1; }, 2.0f) >= 0.0f))
	{
		return false;
	}
	TArray<ACataclysmTerrain*> Pits = TerrainOf(World, User);
	TestEqual(TEXT("THE FIRST BOWL OPENS AS THE SLAM CONNECTS: one pit"), Pits.Num(), 1);
	if (Pits.Num() == 1)
	{
		TestTrue(TEXT("6 m ahead"), Apart(Pits[0], BowlCentre(FVector::ZeroVector, 0)) < 1.0f);
		TestEqual(TEXT("6 m wide, half Break the World's 12"), Pits[0]->RadiusCm, UCataclysmStrikeSkill::BowlRadiusCm,
				  1.0f);
	}
	TestTrue(TEXT("and the use goes on for the rest"), Break->IsActive());

	const float Second = SecondsUntil(World, [Break]() { return Break->BowlsOpened >= 2; }, 2.0f);
	TestEqual(TEXT("THE SECOND HALF A SECOND LATER"), Second, UCataclysmStrikeSkill::BowlEverySeconds, 0.1f);
	const float Third = SecondsUntil(World, [Break]() { return Break->BowlsOpened >= 3; }, 2.0f);
	TestEqual(TEXT("AND THE THIRD HALF A SECOND AFTER THAT"), Third, UCataclysmStrikeSkill::BowlEverySeconds, 0.1f);

	Pits = TerrainOf(World, User);
	if (TestEqual(TEXT("three pits"), Pits.Num(), 3))
	{
		for (int32 Index = 0; Index < 3; ++Index)
		{
			TestTrue(FString::Printf(TEXT("IN A LINE AHEAD: pit %d is %.0f cm ahead"), Index + 1,
									 BowlCentre(FVector::ZeroVector, Index).X),
					 Apart(Pits[Index], BowlCentre(FVector::ZeroVector, Index)) < 1.0f);
			TestEqual(FString::Printf(TEXT("pit %d is 6 m wide"), Index + 1), Pits[Index]->RadiusCm,
					  UCataclysmStrikeSkill::BowlRadiusCm, 1.0f);
		}
	}
	TestFalse(TEXT("AND THE USE ENDS WITH THE THIRD"), Break->IsActive());
	TestEqual(TEXT("with no fourth"), Break->BowlsOpened, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5BowlStrikesWhenItOpensTest,
	"Cataclysm.DemonicDeliveryB5.AnEnemyInTheSecondBowlIsStruckWhenItOpensNotAtTheCast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy 18 m ahead, in the second bowl and in no other: it has lost nothing when the first bowl opens, and loses at
 * least the slam's 450% when the second does.
 */
bool FCataclysmB5BowlStrikesWhenItOpensTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmStrikeSkill* Break = BreakTheWorldOn(World, FVector::ZeroVector, {BowlRow()}, User);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, BowlCentre(FVector::ZeroVector, 1));
	if (!TestTrue(TEXT("set-up: a user, its slam and an enemy"), Break && Enemy)
		|| !TestTrue(TEXT("set-up: it was used"), Use(User, Break))
		|| !TestTrue(TEXT("set-up: the first bowl opened"),
					 SecondsUntil(World, [Break]() { return Break->BowlsOpened >= 1; }, 2.0f) >= 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("NOT STRUCK AT THE CAST: nothing lost as the first bowl opens"), LostBy(Enemy), 0.0f, 0.01f);
	TestEqual(TEXT("and no blow struck"), Break->BowlBlowsStruck, 0);
	if (!TestTrue(TEXT("set-up: the second bowl opened"),
				  SecondsUntil(World, [Break]() { return Break->BowlsOpened >= 2; }, 2.0f) >= 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("STRUCK WHEN THE SECOND OPENS"), Break->BowlBlowsStruck, 1);
	// AT LEAST, NOT EQUAL: Break the World sets alight what it strikes, and a burn tick from this strike may land in the
	// same step the second bowl opens in, adding to the slam (ruled by the coordinating session, 2026-12-19).
	TestTrue(FString::Printf(TEXT("for at least the slam's 450%% (%.1f)"), LostBy(Enemy)),
			 LostBy(Enemy) >= BreakPercent * WeaponDamage / 100.0f - 1.0f);
	return true;
}

namespace CataclysmDemonicDeliveryB5Test
{
	/** What one enemy carried from the first bowl's centre to the second's, between their openings, went through. */
	struct FCarriedThroughBowls
	{
		bool bRan = false;
		/** What the first bowl took from it. */
		float FirstSlam = 0.0f;
		/** What it lost in the twentieth the second bowl opened. */
		float AtSecond = 0.0f;
		int32 Blows = 0;
	};

	/**
	 * An enemy at the first bowl's centre, 6 m ahead. Once the first bowl has struck it, and before the second opens, it
	 * is moved to the second bowl's centre, 18 m ahead; the clock then runs past the second bowl. The bowls touch edge to
	 * edge, so no point stands clearly inside two of them: moving the enemy is what puts it in both.
	 */
	FCarriedThroughBowls CarryThroughTwoBowls(FAutomationTestBase& Test, UWorld* World, bool bShotgun)
	{
		FCarriedThroughBowls Out;
		ACataclysmEnemyCharacter* User = nullptr;
		UCataclysmStrikeSkill* Break = bShotgun
			? BreakTheWorldOn(World, FVector::ZeroVector, {BowlRow(), ShotgunRow()}, User)
			: BreakTheWorldOn(World, FVector::ZeroVector, {BowlRow()}, User);
		const FVector First = BowlCentre(FVector::ZeroVector, 0);
		const FVector Second = BowlCentre(FVector::ZeroVector, 1);
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, First);
		if (!Test.TestTrue(TEXT("set-up: a user, its slam and an enemy"), Break && Enemy)
			|| !Test.TestTrue(TEXT("set-up: the slam can shotgun only in the shotgun lane"), Break->CanShotgun() == bShotgun)
			|| !Test.TestTrue(TEXT("set-up: it was used"), Use(User, Break))
			|| !Test.TestTrue(TEXT("set-up: the first bowl opened"),
							  SecondsUntil(World, [Break]() { return Break->BowlsOpened >= 1; }, 2.0f) >= 0.0f))
		{
			return Out;
		}
		Test.TestTrue(TEXT("set-up: it stood within 1 m of the first bowl's centre as that bowl opened"),
					  Apart(Enemy, First) < M);
		CataclysmTestWorld::RunClock(World, 0.1f);
		Out.FirstSlam = LostBy(Enemy);
		if (!Test.TestTrue(FString::Printf(TEXT("set-up: the first bowl struck it for the slam (%.1f)"), Out.FirstSlam),
						   Out.FirstSlam >= BreakPercent * WeaponDamage / 100.0f - 1.0f)
			|| !Test.TestEqual(TEXT("set-up: and the second has not opened yet"), Break->BowlsOpened, 1))
		{
			return Out;
		}

		Enemy->SetActorLocation(Second, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
		for (int32 Step = 0; Step < 40 && Break->BowlsOpened < 2; ++Step)
		{
			const float Before = LostBy(Enemy);
			CataclysmTestWorld::RunClock(World, 0.05f);
			Out.AtSecond = LostBy(Enemy) - Before;
		}
		if (!Test.TestEqual(TEXT("set-up: the second bowl opened"), Break->BowlsOpened, 2))
		{
			return Out;
		}
		Test.TestTrue(TEXT("set-up: it stood within 1 m of the second bowl's centre as that bowl opened"),
					  Apart(Enemy, Second) < M);
		CataclysmTestWorld::RunClock(World, 0.6f);
		Out.Blows = Break->BowlBlowsStruck;
		Out.bRan = true;
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5BowlsStrikeOnceTest,
	"Cataclysm.DemonicDeliveryB5.AnEnemyInTwoBowlsIsStruckOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy struck by the first bowl and moved into the second before it opens: the bowls are copies in space (ruled
 * 2026-12-19), so the second does not strike it. One blow in the whole use, and nothing like a second slam lost as the
 * second bowl opens (only a burn tick may fall in that twentieth).
 */
bool FCataclysmB5BowlsStrikeOnceTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FCarriedThroughBowls Run = CarryThroughTwoBowls(*this, World, /*bShotgun=*/false);
	if (!Run.bRan)
	{
		return false;
	}
	TestEqual(TEXT("ONCE: one blow in the whole use"), Run.Blows, 1);
	TestTrue(FString::Printf(TEXT("and the second bowl takes no second slam (%.1f lost as it opened)"), Run.AtSecond),
			 Run.AtSecond < Run.FirstSlam * 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5BowlsShotgunTest,
	"Cataclysm.DemonicDeliveryB5.WithCanShotgunAnEnemyInTwoBowlsIsStruckTwice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The same enemy carried from the first bowl into the second, and the user also carries can_shotgun: every copy may
 * strike the same enemy, so the second bowl strikes it again for the slam. Two blows in the use.
 */
bool FCataclysmB5BowlsShotgunTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FCarriedThroughBowls Run = CarryThroughTwoBowls(*this, World, /*bShotgun=*/true);
	if (!Run.bRan)
	{
		return false;
	}
	TestEqual(TEXT("TWICE: the first bowl and the second both strike it"), Run.Blows, 2);
	// AT LEAST, NOT EQUAL: the first bowl set the enemy alight, and `AtSecond` is its loss across the gap between the
	// bowls, which includes the burn (ruled by the coordinating session, 2026-12-19).
	TestTrue(FString::Printf(TEXT("the second for at least the slam again (%.1f)"), Run.AtSecond),
			 Run.AtSecond >= Run.FirstSlam - 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5BowlsAreOneAreaTest,
	"Cataclysm.DemonicDeliveryB5.UnderOnlyOnePersistentAreaAllThreeBowlsRemain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The user also carries `only_one_persistent_area`. The three bowls are ONE area for it (ruled 2026-12-19), so the second
 * and third pits do not end the first: all three stand when the use ends.
 */
bool FCataclysmB5BowlsAreOneAreaTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FRow OnlyOne{UCataclysmDamageCalculation::OnlyOnePersistentAreaStat, 1.0f, TEXT("")};
	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmStrikeSkill* Break = BreakTheWorldOn(World, FVector::ZeroVector, {BowlRow(), OnlyOne}, User);
	if (!TestNotNull(TEXT("set-up: Break the World granted"), Break)
		|| !TestTrue(TEXT("set-up: it was used"), Use(User, Break))
		|| !TestTrue(TEXT("set-up: the use ran to its end"),
					 SecondsUntil(World, [Break]() { return Break->BowlsOpened >= 3 && !Break->IsActive(); }, 3.0f)
						 >= 0.0f))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestEqual(TEXT("ALL THREE PITS STAND: the bowls are one area"), TerrainOf(World, User).Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5BowlsControlTest,
	"Cataclysm.DemonicDeliveryB5.ControlWithNoRowBreakTheWorldLeavesOnePitAtItsFeet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE CONTROL: with no row, one pit, at the user's feet, Break the World's whole 12 m, no bowl, and the enemy 18 m ahead
 * is not struck.
 */
bool FCataclysmB5BowlsControlTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmStrikeSkill* Break = BreakTheWorldOn(World, FVector::ZeroVector, {}, User);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, BowlCentre(FVector::ZeroVector, 1));
	if (!TestTrue(TEXT("set-up: a user, its slam and an enemy"), Break && Enemy)
		|| !TestTrue(TEXT("set-up: it was used"), Use(User, Break))
		|| !TestTrue(TEXT("set-up: the slam left its pit"),
					 SecondsUntil(World, [World, User]() { return TerrainOf(World, User).Num() >= 1; }, 2.0f) >= 0.0f))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	const TArray<ACataclysmTerrain*> Pits = TerrainOf(World, User);
	if (TestEqual(TEXT("ONE PIT"), Pits.Num(), 1))
	{
		TestTrue(TEXT("at the user's feet"), Apart(Pits[0], FVector::ZeroVector) < 1.0f);
		TestEqual(TEXT("Break the World's whole 12 m"), Pits[0]->RadiusCm, 12.0f * M, 1.0f);
	}
	TestEqual(TEXT("no bowl"), Break->BowlsOpened, 0);
	TestEqual(TEXT("and the enemy 18 m ahead is not struck"), LostBy(Enemy), 0.0f, 0.01f);
	return true;
}

// ==========================================================================
// Blood Pyre: DEM-FST-S-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5PyreLeavesNoPyreTest,
	"Cataclysm.DemonicDeliveryB5.BloodPyreLeavesNoGroundZoneAfterItsImpact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, the shot lands 6 m ahead and leaves no ground of the user's there, at once or while it erupts. */
bool FCataclysmB5PyreLeavesNoPyreTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmProjectileSkill* Pyre = PyreOn(World, FVector::ZeroVector, {EruptionRow()}, User);
	if (!TestNotNull(TEXT("set-up: Blood Pyre granted"), Pyre)
		|| !TestTrue(TEXT("set-up: it was used"), UseAimedAt(User, Pyre, FVector(6.0f * M, 0.0f, 0.0f)))
		|| !TestTrue(TEXT("set-up: the shot landed and its eruptions were set"),
					 StepEveryShotUntil(World, [Pyre]() { return Pyre->EruptionsPending > 0; }, 3.0f)))
	{
		return false;
	}
	TestEqual(TEXT("NO GROUND ZONE AT THE IMPACT"), GroundZonesOf(World, User), 0);
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestEqual(TEXT("nor while it erupts"), GroundZonesOf(World, User), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5PyreEruptsThreeTimesTest,
	"Cataclysm.DemonicDeliveryB5.AnEnemyAtTheImpactLosesHalfTheImpactAtOneTwoAndThreeSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy at the impact point. It loses the impact, then at 1, 2 and 3 seconds after it at least half of what the impact
 * took (the shot set it alight, whose ticks may fall in the same twentieth), and the skill counts one blow at each.
 */
bool FCataclysmB5PyreEruptsThreeTimesTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmProjectileSkill* Pyre = PyreOn(World, FVector::ZeroVector, {EruptionRow()}, User);
	const FVector Point(6.0f * M, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Point);
	if (!TestTrue(TEXT("set-up: a user, its pyre and an enemy"), Pyre && Enemy)
		|| !TestTrue(TEXT("set-up: it was used"), UseAimedAt(User, Pyre, Point))
		|| !TestTrue(TEXT("set-up: the impact struck the enemy"),
					 StepEveryShotUntil(World, [Enemy]() { return LostBy(Enemy) > 0.0f; }, 3.0f)))
	{
		return false;
	}
	const float Impact = LostBy(Enemy);
	TestEqual(TEXT("set-up: three eruptions were set as it struck"), Pyre->EruptionsPending,
			  UCataclysmProjectileSkill::EruptionsAfterImpact);
	for (int32 Count = 1; Count <= UCataclysmProjectileSkill::EruptionsAfterImpact; ++Count)
	{
		float After = -1.0f;
		const float Lost = LossAtEruption(World, Pyre, Enemy, Count, 2.0f, After);
		TestEqual(FString::Printf(TEXT("ERUPTION %d COMES A SECOND AFTER THE LAST"), Count), After,
				  UCataclysmProjectileSkill::EruptionEverySeconds, 0.1f);
		// AT LEAST, NOT EQUAL: the impact set the enemy alight, and a burn tick may fall in the same twentieth as an
		// eruption, adding to it (ruled by the coordinating session, 2026-12-19).
		TestTrue(FString::Printf(TEXT("AND TAKES AT LEAST HALF THE IMPACT'S %.1f (%.1f)"), Impact, Lost),
				 Lost >= Impact * 0.5f - 0.5f);
		TestEqual(FString::Printf(TEXT("one blow at eruption %d"), Count), Pyre->EruptionBlowsThisUse, Count);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5PyreStrikesWhatIsThereTest,
	"Cataclysm.DemonicDeliveryB5.AnEnemyWalkingIntoTheImpactAfterItIsStruckByTheLaterEruptions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The shot lands on empty ground 6 m ahead. An enemy that walks onto the point 1.5 seconds after the impact is struck by
 * the eruptions at 2 and 3 seconds (a repeat in time strikes whatever is there, ruled 2026-12-19): two blows, each at
 * least the 100 that half of the 200% impact is.
 */
bool FCataclysmB5PyreStrikesWhatIsThereTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmProjectileSkill* Pyre = PyreOn(World, FVector::ZeroVector, {EruptionRow()}, User);
	const FVector Point(6.0f * M, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Walker = EnemyAt(World, FVector(6.0f * M, 20.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user, its pyre and an enemy away from the point"), Pyre && Walker)
		|| !TestTrue(TEXT("set-up: it was used"), UseAimedAt(User, Pyre, Point))
		|| !TestTrue(TEXT("set-up: the shot landed"),
					 StepEveryShotUntil(World, [Pyre]() { return Pyre->EruptionsPending > 0; }, 3.0f)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("set-up: the first eruption has come"), Pyre->EruptionsThisUse, 1);
	TestEqual(TEXT("and struck nothing"), Pyre->EruptionBlowsThisUse, 0);
	TestEqual(TEXT("and the enemy has lost nothing"), LostBy(Walker), 0.0f, 0.01f);

	Walker->SetActorLocation(Point, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	RunUntil(World, [Pyre]() { return !Pyre->IsActive(); }, 3.0f);
	TestEqual(TEXT("THE ERUPTIONS AT 2 AND 3 SECONDS STRIKE IT: two blows"), Pyre->EruptionBlowsThisUse, 2);
	const float Each = PyrePercent * 0.5f * WeaponDamage / 100.0f;
	// AT LEAST, NOT EQUAL: each eruption applies Blood Pyre's named effects, so the eruption at 2 seconds sets the enemy
	// alight and it burns before and after the one at 3 (ruled by the coordinating session, 2026-12-19).
	TestTrue(FString::Printf(TEXT("for at least %.0f each (%.1f)"), Each, LostBy(Walker)),
			 LostBy(Walker) >= 2.0f * Each - 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5PyreNoFourthTest,
	"Cataclysm.DemonicDeliveryB5.BloodPyreEruptsNoFourthTimeAndItsUseEndsWithTheThird",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** An enemy at the point, six seconds after the impact: three eruptions, three blows, none still set, the use ended. */
bool FCataclysmB5PyreNoFourthTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmProjectileSkill* Pyre = PyreOn(World, FVector::ZeroVector, {EruptionRow()}, User);
	const FVector Point(6.0f * M, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Point);
	if (!TestTrue(TEXT("set-up: a user, its pyre and an enemy"), Pyre && Enemy)
		|| !TestTrue(TEXT("set-up: it was used"), UseAimedAt(User, Pyre, Point))
		|| !TestTrue(TEXT("set-up: the shot landed"),
					 StepEveryShotUntil(World, [Pyre]() { return Pyre->EruptionsPending > 0; }, 3.0f)))
	{
		return false;
	}
	TestTrue(TEXT("THE USE STAYS OPEN FOR ITS ERUPTIONS"), Pyre->IsActive());
	CataclysmTestWorld::RunClock(World, 6.0f);
	TestEqual(TEXT("THREE ERUPTIONS AND NO FOURTH"), Pyre->EruptionsThisUse,
			  UCataclysmProjectileSkill::EruptionsAfterImpact);
	TestEqual(TEXT("three blows"), Pyre->EruptionBlowsThisUse, 3);
	TestEqual(TEXT("none still set"), Pyre->EruptionsPending, 0);
	TestFalse(TEXT("AND THE USE ENDED"), Pyre->IsActive());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5PyreTwoShotsTest,
	"Cataclysm.DemonicDeliveryB5.AnEnemyBetweenTwoShotsPointsIsStruckByOneShotsEruptionsOnly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A projectile_count row adds a second shot, fanned 10 degrees from the first: aimed 10 m ahead, they land 1.7 m apart
 * and an enemy on the aim is within 3 m of both points. Six eruptions in the use, but the enemy is struck by one shot's
 * three only: the eruptions of two shots are copies in space (ruled 2026-12-19).
 */
bool FCataclysmB5PyreTwoShotsTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmProjectileSkill* Pyre = PyreOn(World, FVector::ZeroVector, {EruptionRow(), SecondShotRow()}, User);
	const FVector Point(10.0f * M, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Point);
	if (!TestTrue(TEXT("set-up: a user, its pyre and an enemy"), Pyre && Enemy)
		|| !TestTrue(TEXT("set-up: it was used"), UseAimedAt(User, Pyre, Point))
		|| !TestTrue(TEXT("set-up: both shots landed"),
					 StepEveryShotUntil(World, [Pyre]() { return Pyre->EruptionsPending >= 6; }, 3.0f)))
	{
		return false;
	}
	RunUntil(World, [Pyre]() { return !Pyre->IsActive(); }, 5.0f);
	TestEqual(TEXT("set-up: six eruptions, three from each shot"), Pyre->EruptionsThisUse, 6);
	TestEqual(TEXT("THE ENEMY BETWEEN THEM IS STRUCK BY ONE SHOT'S THREE ONLY"), Pyre->EruptionBlowsThisUse, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5PyreTwoShotsShotgunTest,
	"Cataclysm.DemonicDeliveryB5.WithCanShotgunAnEnemyBetweenTwoShotsPointsIsStruckByBoth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The two shots again, and the user also carries can_shotgun: the enemy between them is struck by all six. */
bool FCataclysmB5PyreTwoShotsShotgunTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmProjectileSkill* Pyre =
		PyreOn(World, FVector::ZeroVector, {EruptionRow(), SecondShotRow(), ShotgunRow()}, User);
	const FVector Point(10.0f * M, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Point);
	if (!TestTrue(TEXT("set-up: a user, its pyre and an enemy"), Pyre && Enemy)
		|| !TestTrue(TEXT("set-up: the pyre can shotgun"), Pyre->CanShotgun())
		|| !TestTrue(TEXT("set-up: it was used"), UseAimedAt(User, Pyre, Point))
		|| !TestTrue(TEXT("set-up: both shots landed"),
					 StepEveryShotUntil(World, [Pyre]() { return Pyre->EruptionsPending >= 6; }, 3.0f)))
	{
		return false;
	}
	RunUntil(World, [Pyre]() { return !Pyre->IsActive(); }, 5.0f);
	TestEqual(TEXT("set-up: six eruptions"), Pyre->EruptionsThisUse, 6);
	TestEqual(TEXT("ALL SIX STRIKE THE ENEMY BETWEEN THEM"), Pyre->EruptionBlowsThisUse, 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5PyreControlTest,
	"Cataclysm.DemonicDeliveryB5.ControlWithNoRowBloodPyreLaysItsPyreAndDoesNotErupt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** THE CONTROL: with no row, the shot lays its pyre, one ground zone, and nothing erupts in the four seconds after. */
bool FCataclysmB5PyreControlTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmProjectileSkill* Pyre = PyreOn(World, FVector::ZeroVector, {}, User);
	if (!TestNotNull(TEXT("set-up: Blood Pyre granted"), Pyre)
		|| !TestTrue(TEXT("set-up: it was used"), UseAimedAt(User, Pyre, FVector(6.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	TestTrue(TEXT("THE PYRE IS LAID"),
			 StepEveryShotUntil(World, [World, User]() { return GroundZonesOf(World, User) > 0; }, 3.0f));
	TestEqual(TEXT("one ground zone"), GroundZonesOf(World, User), 1);
	CataclysmTestWorld::RunClock(World, 4.0f);
	TestEqual(TEXT("and nothing erupts"), Pyre->EruptionsThisUse, 0);
	TestEqual(TEXT("nor is set to"), Pyre->EruptionsPending, 0);
	return true;
}

// ==========================================================================
// Foul Wake: DEM-WND-M-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5DecoyTauntsTest,
	"Cataclysm.DemonicDeliveryB5.FoulWakesDecoyTauntsAnEnemyAtSevenMetresAndNotOneAtNine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row and a pool of 100, the blink leaves a decoy where the user stood, reserving its 5 Fervour. An enemy 7 m
 * from it is taunted by it; one 9 m from it is not: "every enemy within 8 meters".
 */
bool FCataclysmB5DecoyTauntsTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmMovementSkill* Wake = WakeOn(World, {DecoyRow()}, 100.0f, User);
	ACataclysmEnemyCharacter* Near = EnemyAt(World, FVector(0.0f, 7.0f * M, 0.0f));
	ACataclysmEnemyCharacter* Far = EnemyAt(World, FVector(0.0f, -9.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user, its Foul Wake and two enemies"), Wake && Near && Far)
		|| !TestTrue(TEXT("set-up: the blink took the user 8 m back"), BlinkAway(World, User, Wake)))
	{
		return false;
	}
	const TArray<ACataclysmMinion*> Decoys = DecoysIn(World);
	if (!TestEqual(TEXT("A DECOY IS LEFT. If not, DT_MinionTypes may be older than the CSV"), Decoys.Num(), 1))
	{
		return false;
	}
	ACataclysmMinion* Decoy = Decoys[0];
	TestTrue(TEXT("where the user stood"), Apart(Decoy, FVector::ZeroVector) < 0.5f * M);
	TestTrue(TEXT("and the skill knows it"), Wake->DecoyLeft.Get() == Decoy);
	// ITS OWN KIND, NOT AN EFFIGY (ruled by the coordinating session 2026-12-19: what a log names must say what it is),
	// and not placed or a gadget, so no device count sees it. Its row is `FoulWakeDecoy` in MinionTypes.csv.
	TestEqual(TEXT("IT IS ITS OWN KIND, A FOUL WAKE DECOY"), Decoy->TypeName, FString(TEXT("FoulWakeDecoy")));
	TestFalse(TEXT("not a deployable"), Decoy->IsDeployable());
	TestFalse(TEXT("not a gadget"), Decoy->IsGadget());
	TestEqual(TEXT("IT RESERVES ITS 5 FERVOUR"), ReservedBy(User), ACataclysmMinion::FoulWakeDecoyFervourReserve, 0.01f);
	TestTrue(TEXT("THE ENEMY 7 M FROM IT IS TAUNTED BY IT"), UCataclysmTaunt::TaunterOf(Near) == Decoy);
	TestTrue(TEXT("THE ONE 9 M FROM IT IS NOT"), UCataclysmTaunt::TaunterOf(Far) != Decoy);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5WakeGoesBackwardTest,
	"Cataclysm.DemonicDeliveryB5.FoulWakesOwnRowSlipsEightMetresAwayFromTheAimAndLeavesItsFireAndItsDecoyOnlyBehind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Slip backward 8 meters and leave your curse behind you." THE ROW'S OWN CELL, out of the imported table: until 2026-12-23
 * it had no `Backward=1` and took the user TOWARD the aim. Aimed 6 m ahead, the user ends 8 m behind where they stood; one
 * of the user's grounds lies where they stood, and so does the decoy. NO GROUND LIES WHERE THEY ARRIVED: "The ground you
 * fled burns". THE CONTROL: the same cell without `Backward=1` and `GroundAtStartOnly=1` goes toward the aim and burns both
 * ends, as every other blink does, so the two settings are what differ.
 */
bool FCataclysmB5WakeGoesBackwardTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const FCataclysmWeaponSkillRow* Row =
		Skills ? Skills->FindRow<FCataclysmWeaponSkillRow>(TEXT("Demonic_Wand_Movement"), TEXT("Foul Wake")) : nullptr;
	if (!TestNotNull(TEXT("set-up: Foul Wake's row"), Row))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmMovementSkill* Wake = WakeOn(World, {DecoyRow()}, 100.0f, User);
	if (!TestNotNull(TEXT("set-up: a user and its Foul Wake"), Wake))
	{
		return false;
	}
	Wake->Params = UCataclysmSkillShapes::ParseParams(Row->ShapeParams);
	if (!TestTrue(TEXT("set-up: it was used"), UseAimedAt(User, Wake, WakeAim)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 0.5f);
	const FVector Ended = User->GetActorLocation();
	TestEqual(TEXT("AIMED 6 M AHEAD, THE USER ENDS 8 M BEHIND WHERE THEY STOOD. If ahead, DT_WeaponSkills may be older than "
				   "the CSV"), static_cast<float>(Ended.X), -8.0f * M, 10.0f);
	TestEqual(TEXT("and to neither side"), static_cast<float>(Ended.Y), 0.0f, 10.0f);
	const auto GroundOfLiesAt = [World](const AActor* Whose, const FVector& Where)
	{
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Whose && Apart(*It, Where) < 0.5f * M)
			{
				return true;
			}
		}
		return false;
	};
	TestTrue(TEXT("THE GROUND THEY FLED BURNS"), GroundOfLiesAt(User, FVector::ZeroVector));
	TestFalse(TEXT("AND THE GROUND THEY ARRIVED ON DOES NOT"), GroundOfLiesAt(User, Ended));
	const TArray<ACataclysmMinion*> Decoys = DecoysIn(World);
	if (TestEqual(TEXT("a decoy is left"), Decoys.Num(), 1))
	{
		TestTrue(TEXT("AND IT STANDS WHERE THEY STOOD"), Apart(Decoys[0], FVector::ZeroVector) < 0.5f * M);
	}

	// THE CONTROL, a lane away: without the setting the same blink goes toward the aim.
	const FVector Lane(0.0f, LaneApart, 0.0f);
	ACataclysmEnemyCharacter* Other = UserAt(World, Lane);
	const FString ForwardCell = Row->ShapeParams.Replace(TEXT("Backward=1"), TEXT("Backward=0"))
									.Replace(TEXT("GroundAtStartOnly=1; "), TEXT(""));
	UCataclysmMovementSkill* Forward = Grant<UCataclysmMovementSkill>(
		Other, ECataclysmAbilitySlot::Movement, *ForwardCell, WakeTags, TEXT("Foul Wake, forward"));
	if (TestTrue(TEXT("control: used"), Forward && UseAimedAt(Other, Forward, Lane + WakeAim)))
	{
		CataclysmTestWorld::RunClock(World, 0.5f);
		TestTrue(TEXT("control: without the setting it goes toward the aim"), Other->GetActorLocation().X > 1.0f * M);
		TestTrue(TEXT("control: and both its ends burn"),
				 GroundOfLiesAt(Other, Lane) && GroundOfLiesAt(Other, Other->GetActorLocation()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5DecoyBurstsTest,
	"Cataclysm.DemonicDeliveryB5.AfterThreeSecondsTheDecoyBurstsForEightyPercentAndIsGone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy 2 m from the decoy, inside Foul Wake's 3.5 m, and one 5 m from it, outside. Three seconds after the blink the
 * decoy bursts: the near enemy loses at least the 80% (Foul Wake's burning ground may tick in the same twentieth), the
 * other nothing, one blow is counted, and the decoy is gone.
 */
bool FCataclysmB5DecoyBurstsTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmMovementSkill* Wake = WakeOn(World, {DecoyRow()}, 100.0f, User);
	ACataclysmEnemyCharacter* Near = EnemyAt(World, FVector(0.0f, 2.0f * M, 0.0f));
	ACataclysmEnemyCharacter* Outside = EnemyAt(World, FVector(0.0f, -5.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user, its Foul Wake and two enemies"), Wake && Near && Outside)
		|| !TestTrue(TEXT("set-up: the blink took the user 8 m back"), BlinkAway(World, User, Wake))
		|| !TestEqual(TEXT("set-up: a decoy was left"), DecoysIn(World).Num(), 1))
	{
		return false;
	}
	float NearInBurst = -1.0f;
	float OutsideInBurst = -1.0f;
	float Spent = 0.0f;
	while (Spent < 5.0f && Wake->DecoysBurst == 0)
	{
		const float NearBefore = LostBy(Near);
		const float OutsideBefore = LostBy(Outside);
		CataclysmTestWorld::RunClock(World, 0.05f);
		Spent += 0.05f;
		NearInBurst = LostBy(Near) - NearBefore;
		OutsideInBurst = LostBy(Outside) - OutsideBefore;
	}
	if (!TestEqual(TEXT("THE DECOY BURST"), Wake->DecoysBurst, 1))
	{
		return false;
	}
	TestEqual(TEXT("AFTER ITS 3 SECONDS"), Spent, 3.0f, 0.15f);
	TestTrue(FString::Printf(TEXT("THE ENEMY 2 M FROM IT LOSES AT LEAST THE 80%% (%.1f)"), NearInBurst),
			 NearInBurst >= UCataclysmMovementSkill::DecoyBurstPercent * WeaponDamage / 100.0f - 0.5f);
	TestEqual(TEXT("THE ONE 5 M FROM IT NOTHING"), OutsideInBurst, 0.0f, 0.01f);
	TestEqual(TEXT("one blow"), Wake->DecoyBurstBlows, 1);
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestEqual(TEXT("AND THE DECOY IS GONE"), DecoysIn(World).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5DecoyKilledBurstsTest,
	"Cataclysm.DemonicDeliveryB5.ADecoyKilledAtOneSecondBurstsThenAndNotAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The decoy is killed one second after the blink (ruled 2026-12-19: it bursts when killed early). The enemy 2 m from it
 * loses at least the 80% as it dies, and at four seconds it has burst once and not again.
 */
bool FCataclysmB5DecoyKilledBurstsTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmMovementSkill* Wake = WakeOn(World, {DecoyRow()}, 100.0f, User);
	ACataclysmEnemyCharacter* Near = EnemyAt(World, FVector(0.0f, 2.0f * M, 0.0f));
	ACataclysmEnemyCharacter* Killer = EnemyAt(World, FVector(0.0f, -30.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user, its Foul Wake and two enemies"), Wake && Near && Killer)
		|| !TestTrue(TEXT("set-up: the blink took the user 8 m back"), BlinkAway(World, User, Wake))
		|| !TestEqual(TEXT("set-up: a decoy was left"), DecoysIn(World).Num(), 1))
	{
		return false;
	}
	ACataclysmMinion* Decoy = DecoysIn(World)[0];
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("set-up: not burst at one second"), Wake->DecoysBurst, 0);

	const float Before = LostBy(Near);
	UCataclysmSkillEffects::ApplyDirectDamage(Killer, Decoy, 100000.0f);
	if (!TestTrue(TEXT("set-up: the decoy was killed"), !IsValid(Decoy) || UCataclysmSkillEffects::IsDead(Decoy)))
	{
		return false;
	}
	TestEqual(TEXT("IT BURST AS IT DIED"), Wake->DecoysBurst, 1);
	TestTrue(FString::Printf(TEXT("THE ENEMY 2 M FROM IT LOSES AT LEAST THE 80%% (%.1f)"), LostBy(Near) - Before),
			 LostBy(Near) - Before >= UCataclysmMovementSkill::DecoyBurstPercent * WeaponDamage / 100.0f - 0.5f);
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestEqual(TEXT("AND NOT AGAIN AT ITS 3 SECONDS"), Wake->DecoysBurst, 1);
	TestEqual(TEXT("one blow in all"), Wake->DecoyBurstBlows, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5DecoyFoolsNoBossTest,
	"Cataclysm.DemonicDeliveryB5.FoulWakesDecoyDoesNotTauntABoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A boss 3 m from the decoy is not taunted by it; an ordinary enemy 3 m from it on the other side is, the control. */
bool FCataclysmB5DecoyFoolsNoBossTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmMovementSkill* Wake = WakeOn(World, {DecoyRow()}, 100.0f, User);
	ACataclysmEnemyCharacter* Boss = EnemyAt(World, FVector(0.0f, 3.0f * M, 0.0f));
	ACataclysmEnemyCharacter* Ordinary = EnemyAt(World, FVector(0.0f, -3.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user, its Foul Wake and two enemies"), Wake && Boss && Ordinary))
	{
		return false;
	}
	Boss->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
	if (!TestTrue(TEXT("set-up: one of them is a boss"), Boss->IsBoss())
		|| !TestTrue(TEXT("set-up: the blink took the user 8 m back"), BlinkAway(World, User, Wake))
		|| !TestEqual(TEXT("set-up: a decoy was left"), DecoysIn(World).Num(), 1))
	{
		return false;
	}
	ACataclysmMinion* Decoy = DecoysIn(World)[0];
	TestTrue(TEXT("THE BOSS IS NOT TAUNTED BY IT"), UCataclysmTaunt::TaunterOf(Boss) != Decoy);
	TestTrue(TEXT("control: the ordinary enemy is"), UCataclysmTaunt::TaunterOf(Ordinary) == Decoy);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5DecoyNeedsRoomTest,
	"Cataclysm.DemonicDeliveryB5.WithTooLittleFervourTheBlinkStillMovesTheUserAndLeavesNoDecoy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The decoy reserves its Fervour like any minion (ruled 2026-12-19). With the row and a pool of 3, too little for its 5,
 * the blink still takes the user 8 m back, no decoy is left and nothing is reserved.
 */
bool FCataclysmB5DecoyNeedsRoomTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmMovementSkill* Wake = WakeOn(World, {DecoyRow()}, 3.0f, User);
	if (!TestNotNull(TEXT("set-up: a user and its Foul Wake"), Wake))
	{
		return false;
	}
	TestTrue(TEXT("THE BLINK STILL TAKES THE USER 8 M BACK"), BlinkAway(World, User, Wake));
	TestEqual(TEXT("NO DECOY IS LEFT"), DecoysIn(World).Num(), 0);
	TestFalse(TEXT("and the skill holds none"), Wake->DecoyLeft.IsValid());
	TestEqual(TEXT("nothing is reserved"), ReservedBy(User), 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5DecoyControlTest,
	"Cataclysm.DemonicDeliveryB5.ControlWithNoRowFoulWakeLeavesNoDecoy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** THE CONTROL: with no row and a pool of 100, the blink moves the user and leaves no decoy, reserving nothing. */
bool FCataclysmB5DecoyControlTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmMovementSkill* Wake = WakeOn(World, {}, 100.0f, User);
	ACataclysmEnemyCharacter* Near = EnemyAt(World, FVector(0.0f, 7.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user, its Foul Wake and an enemy"), Wake && Near))
	{
		return false;
	}
	TestTrue(TEXT("the blink takes the user 8 m back"), BlinkAway(World, User, Wake));
	TestEqual(TEXT("NO DECOY"), DecoysIn(World).Num(), 0);
	TestEqual(TEXT("nothing reserved"), ReservedBy(User), 0.0f, 0.01f);
	TestTrue(TEXT("and the enemy 7 m from where it stood is not taunted"), UCataclysmTaunt::TaunterOf(Near) == nullptr);
	CataclysmTestWorld::RunClock(World, 4.0f);
	TestEqual(TEXT("nothing bursts"), Wake->DecoysBurst, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5DecoyBurstFreesItsReserveTest,
	"Cataclysm.DemonicDeliveryB5.TheDecoysReservationIsReleasedWhenItBurstsAtThreeSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's addition of 2026-12-19: the Fervour reserved is what it was before the blink once the decoy
 * has burst at its 3 seconds, having been 5 more while it stood.
 */
bool FCataclysmB5DecoyBurstFreesItsReserveTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmMovementSkill* Wake = WakeOn(World, {DecoyRow()}, 100.0f, User);
	if (!TestNotNull(TEXT("set-up: a user and its Foul Wake"), Wake))
	{
		return false;
	}
	const float Before = ReservedBy(User);
	if (!TestTrue(TEXT("set-up: the blink took the user 8 m back"), BlinkAway(World, User, Wake))
		|| !TestEqual(TEXT("set-up: a decoy was left"), DecoysIn(World).Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("WHILE IT STANDS, 5 MORE IS RESERVED"), ReservedBy(User) - Before,
			  ACataclysmMinion::FoulWakeDecoyFervourReserve, 0.01f);
	const float Burst = SecondsUntil(World, [Wake]() { return Wake->DecoysBurst > 0; }, 5.0f);
	TestEqual(TEXT("set-up: it burst at its 3 seconds"), Burst, 3.0f, 0.15f);
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestEqual(TEXT("AND ONCE IT HAS BURST THE RESERVE IS WHAT IT WAS BEFORE THE BLINK"), ReservedBy(User), Before, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5DecoyKilledFreesItsReserveTest,
	"Cataclysm.DemonicDeliveryB5.TheDecoysReservationIsReleasedWhenItIsKilledEarly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's addition of 2026-12-19: the decoy killed at one second, and the Fervour reserved is back to
 * what it was before the blink.
 */
bool FCataclysmB5DecoyKilledFreesItsReserveTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmMovementSkill* Wake = WakeOn(World, {DecoyRow()}, 100.0f, User);
	ACataclysmEnemyCharacter* Killer = EnemyAt(World, FVector(0.0f, -30.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user, its Foul Wake and an enemy"), Wake && Killer))
	{
		return false;
	}
	const float Before = ReservedBy(User);
	if (!TestTrue(TEXT("set-up: the blink took the user 8 m back"), BlinkAway(World, User, Wake))
		|| !TestEqual(TEXT("set-up: a decoy was left"), DecoysIn(World).Num(), 1))
	{
		return false;
	}
	ACataclysmMinion* Decoy = DecoysIn(World)[0];
	TestEqual(TEXT("WHILE IT STANDS, 5 MORE IS RESERVED"), ReservedBy(User) - Before,
			  ACataclysmMinion::FoulWakeDecoyFervourReserve, 0.01f);
	CataclysmTestWorld::RunClock(World, 1.0f);
	UCataclysmSkillEffects::ApplyDirectDamage(Killer, Decoy, 100000.0f);
	if (!TestTrue(TEXT("set-up: the decoy was killed"), !IsValid(Decoy) || UCataclysmSkillEffects::IsDead(Decoy)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestEqual(TEXT("KILLED AT ONE SECOND, THE RESERVE IS BACK TO WHAT IT WAS BEFORE THE BLINK"), ReservedBy(User), Before,
			  0.01f);
	return true;
}

// ==========================================================================
// Backswing: DEM-GS-H-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5HoldCutsAMeleeAttackerTest,
	"Cataclysm.DemonicDeliveryB5.AMeleeBlowWhileHoldingBackswingCostsTheStrikerThirtyPercentOfWhatIsGathered",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, Backswing held for one second, and an enemy behind the user strikes it in melee: the striker is cut at
 * once for 30% of what the hold has gathered, Backswing's charged figure at one second, and the hold goes on.
 */
bool FCataclysmB5HoldCutsAMeleeAttackerTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmStrikeSkill* Backswing = BackswingOn(World, {CutRow()}, User);
	ACataclysmEnemyCharacter* Striker = StrikerBehind(World);
	if (!TestTrue(TEXT("set-up: a user, its Backswing and an enemy behind it"), Backswing && Striker)
		|| !TestTrue(TEXT("set-up: it was used"), Use(User, Backswing))
		|| !TestTrue(TEXT("set-up: and is held"), Backswing->IsHoldingASwing()))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.0f);
	const float Gathered = Backswing->ChargedDamagePercent(1.0f);
	StrikeTheUser(User, Striker, /*bMelee=*/true, /*bOverTime=*/false);
	TestEqual(TEXT("THE STRIKER IS CUT"), Backswing->MeleeAttackersCut, 1);
	TestEqual(FString::Printf(TEXT("FOR 30%% OF THE %.1f%% GATHERED"), Gathered), Backswing->LastCutPercent,
			  Gathered * 0.3f, 1.5f);
	TestEqual(TEXT("AND LOSES THAT, AND NOTHING ELSE"), LostBy(Striker),
			  Backswing->LastCutPercent * WeaponDamage / 100.0f, 0.5f);
	TestTrue(TEXT("AND THE HOLD GOES ON"), Backswing->IsHoldingASwing() && Backswing->IsActive());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5HoldCutsOnlyMeleeTest,
	"Cataclysm.DemonicDeliveryB5.ARangedBlowOrADamageOverTimeTickWhileHoldingCutsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** While the hold runs, a ranged blow and a tick of damage over time from the same enemy cut nothing; the hold goes on. */
bool FCataclysmB5HoldCutsOnlyMeleeTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmStrikeSkill* Backswing = BackswingOn(World, {CutRow()}, User);
	ACataclysmEnemyCharacter* Striker = StrikerBehind(World);
	if (!TestTrue(TEXT("set-up: a user, its Backswing and an enemy behind it"), Backswing && Striker)
		|| !TestTrue(TEXT("set-up: it was used"), Use(User, Backswing))
		|| !TestTrue(TEXT("set-up: and is held"), Backswing->IsHoldingASwing()))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 0.5f);
	StrikeTheUser(User, Striker, /*bMelee=*/false, /*bOverTime=*/false);
	TestEqual(TEXT("A RANGED BLOW CUTS NOTHING"), Backswing->MeleeAttackersCut, 0);
	StrikeTheUser(User, Striker, /*bMelee=*/true, /*bOverTime=*/true);
	TestEqual(TEXT("NOR DOES A TICK OF DAMAGE OVER TIME"), Backswing->MeleeAttackersCut, 0);
	TestEqual(TEXT("the striker has lost nothing"), LostBy(Striker), 0.0f, 0.01f);
	TestTrue(TEXT("and the hold goes on"), Backswing->IsHoldingASwing());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5NoHoldNoCutTest,
	"Cataclysm.DemonicDeliveryB5.AMeleeBlowWhenBackswingIsNotHeldCutsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row and Backswing not in use, a melee blow on the user cuts nothing: "while you hold". */
bool FCataclysmB5NoHoldNoCutTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmStrikeSkill* Backswing = BackswingOn(World, {CutRow()}, User);
	ACataclysmEnemyCharacter* Striker = StrikerBehind(World);
	if (!TestTrue(TEXT("set-up: a user, its Backswing and an enemy behind it"), Backswing && Striker)
		|| !TestFalse(TEXT("set-up: Backswing is not held"), Backswing->IsHoldingASwing()))
	{
		return false;
	}
	StrikeTheUser(User, Striker, /*bMelee=*/true, /*bOverTime=*/false);
	TestEqual(TEXT("NOTHING IS CUT"), Backswing->MeleeAttackersCut, 0);
	TestEqual(TEXT("and the striker has lost nothing"), LostBy(Striker), 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5HoldCutsWhatIsGatheredSoFarTest,
	"Cataclysm.DemonicDeliveryB5.ALaterMeleeBlowInTheSameHoldIsCutForMore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two melee blows in one hold, at half a second and at one and a half: both are cut, each for 30% of what was gathered
 * when it landed, so the second for more, and the hold goes on after both.
 */
bool FCataclysmB5HoldCutsWhatIsGatheredSoFarTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmStrikeSkill* Backswing = BackswingOn(World, {CutRow()}, User);
	ACataclysmEnemyCharacter* Striker = StrikerBehind(World);
	if (!TestTrue(TEXT("set-up: a user, its Backswing and an enemy behind it"), Backswing && Striker)
		|| !TestTrue(TEXT("set-up: it was used"), Use(User, Backswing))
		|| !TestTrue(TEXT("set-up: and is held"), Backswing->IsHoldingASwing()))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 0.5f);
	StrikeTheUser(User, Striker, /*bMelee=*/true, /*bOverTime=*/false);
	const float First = Backswing->LastCutPercent;
	CataclysmTestWorld::RunClock(World, 1.0f);
	StrikeTheUser(User, Striker, /*bMelee=*/true, /*bOverTime=*/false);
	const float Later = Backswing->LastCutPercent;
	TestEqual(TEXT("BOTH ARE CUT"), Backswing->MeleeAttackersCut, 2);
	TestEqual(TEXT("the first for 30% of what half a second gathered"), First,
			  Backswing->ChargedDamagePercent(0.5f) * 0.3f, 1.5f);
	TestEqual(TEXT("the second for 30% of what one and a half gathered"), Later,
			  Backswing->ChargedDamagePercent(1.5f) * 0.3f, 1.5f);
	TestTrue(FString::Printf(TEXT("SO THE LATER FOR MORE (%.1f%% against %.1f%%)"), Later, First), Later > First + 1.0f);
	TestTrue(TEXT("and the hold goes on after both"), Backswing->IsHoldingASwing());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5HoldControlTest,
	"Cataclysm.DemonicDeliveryB5.ControlWithNoRowAMeleeBlowWhileHoldingCutsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** THE CONTROL: with no row, Backswing held a second and struck in melee cuts nothing, and the hold goes on. */
bool FCataclysmB5HoldControlTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = nullptr;
	UCataclysmStrikeSkill* Backswing = BackswingOn(World, {}, User);
	ACataclysmEnemyCharacter* Striker = StrikerBehind(World);
	if (!TestTrue(TEXT("set-up: a user, its Backswing and an enemy behind it"), Backswing && Striker)
		|| !TestTrue(TEXT("set-up: it was used"), Use(User, Backswing))
		|| !TestTrue(TEXT("set-up: and is held"), Backswing->IsHoldingASwing()))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.0f);
	StrikeTheUser(User, Striker, /*bMelee=*/true, /*bOverTime=*/false);
	TestEqual(TEXT("NOTHING IS CUT"), Backswing->MeleeAttackersCut, 0);
	TestEqual(TEXT("the striker has lost nothing"), LostBy(Striker), 0.0f, 0.01f);
	TestTrue(TEXT("and the hold goes on"), Backswing->IsHoldingASwing());
	return true;
}

// ==========================================================================
// Martyr's Ember: DEM-FST-P-3
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5SpendEchoesTest,
	"Cataclysm.DemonicDeliveryB5.ASpendStrikesTheNearestOtherEnemyWithinFourMetresForTheSameAmount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row and the store full, a narrow swing strikes the one enemy 2 m ahead and spends on it. An enemy 3 m from
 * the struck one loses the same amount; one 5 m from it loses nothing.
 */
bool FCataclysmB5SpendEchoesTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FEmberUser Holder(World, {EchoRow()}, NarrowSwingCell);
	ACataclysmEnemyCharacter* Struck = EnemyAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Within = EnemyAt(World, FVector(2.0f * M, 3.0f * M, 0.0f));
	ACataclysmEnemyCharacter* Beyond = EnemyAt(World, FVector(2.0f * M, -5.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user with its ember full and a swing"), Holder.IsUsable())
		|| !TestTrue(TEXT("set-up: three enemies"), Struck && Within && Beyond)
		|| !TestTrue(TEXT("set-up: the swing struck the enemy ahead"), Holder.SwingAt(World, Struck)))
	{
		return false;
	}
	TestEqual(TEXT("ONE ECHO"), Holder.Ember->SpendsEchoed, 1);
	TestTrue(TEXT("ONTO THE ENEMY 3 M FROM THE STRUCK ONE"), Holder.Ember->LastEchoedOnto.Get() == Within);
	TestEqual(TEXT("FOR THE SAME AMOUNT"), Holder.Ember->LastEchoAmount, Holder.Spend, 0.01f);
	TestEqual(TEXT("which it lost"), LostBy(Within), Holder.Spend, 0.5f);
	TestEqual(TEXT("THE ONE 5 M FROM IT LOSES NOTHING"), LostBy(Beyond), 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5SpendWithNoOtherTest,
	"Cataclysm.DemonicDeliveryB5.ASpendWithNoOtherEnemyWithinFourMetresEchoesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, the swing spends on the enemy ahead and the only other enemy is 5 m from it: no echo, nothing lost. */
bool FCataclysmB5SpendWithNoOtherTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FEmberUser Holder(World, {EchoRow()}, NarrowSwingCell);
	ACataclysmEnemyCharacter* Struck = EnemyAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Beyond = EnemyAt(World, FVector(2.0f * M, -5.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user with its ember full and a swing"), Holder.IsUsable())
		|| !TestTrue(TEXT("set-up: two enemies"), Struck && Beyond)
		|| !TestTrue(TEXT("set-up: the swing struck the enemy ahead"), Holder.SwingAt(World, Struck)))
	{
		return false;
	}
	TestTrue(TEXT("set-up: it spent on the struck one"), Holder.Ember->StoreSpent > 0.0f);
	TestEqual(TEXT("NO ECHO"), Holder.Ember->SpendsEchoed, 0);
	TestEqual(TEXT("and the enemy 5 m off loses nothing"), LostBy(Beyond), 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5EchoSpendsNoStoreTest,
	"Cataclysm.DemonicDeliveryB5.TheEchoDoesNotSpendTheStoreAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** One spend and its echo take one blow's spend from the store, not two: the full store less one spend is left. */
bool FCataclysmB5EchoSpendsNoStoreTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FEmberUser Holder(World, {EchoRow()}, NarrowSwingCell);
	ACataclysmEnemyCharacter* Struck = EnemyAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Within = EnemyAt(World, FVector(2.0f * M, 3.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user with its ember full and a swing"), Holder.IsUsable())
		|| !TestTrue(TEXT("set-up: two enemies"), Struck && Within))
	{
		return false;
	}
	const float Full = Holder.Ember->Stored;
	if (!TestTrue(TEXT("set-up: the swing struck the enemy ahead"), Holder.SwingAt(World, Struck)))
	{
		return false;
	}
	TestEqual(TEXT("set-up: it echoed"), Holder.Ember->SpendsEchoed, 1);
	TestEqual(TEXT("ONE SPEND PAID OUT"), Holder.Ember->StoreSpent, Holder.Spend, 0.01f);
	TestEqual(TEXT("AND THE STORE HOLDS ITS FULL LESS ONE SPEND"), Holder.Ember->Stored, Full - Holder.Spend, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5EchoSkipsTheStruckTest,
	"Cataclysm.DemonicDeliveryB5.OneWideHitOnTwoEnemiesEchoesOntoNeither",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A wide swing strikes two enemies 2 m apart and spends on each. Each is the nearest other to the other, but the use has
 * already struck both, so neither spend echoes (ruled 2026-12-19): each loses its blow and one spend.
 */
bool FCataclysmB5EchoSkipsTheStruckTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FEmberUser Holder(World, {EchoRow()}, WideSwingCell);
	ACataclysmEnemyCharacter* A = EnemyAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* B = EnemyAt(World, FVector(2.0f * M, 2.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user with its ember full and a swing"), Holder.IsUsable())
		|| !TestTrue(TEXT("set-up: two enemies"), A && B)
		|| !TestTrue(TEXT("set-up: the swing struck"), Holder.SwingAt(World, A))
		|| !TestTrue(TEXT("set-up: both"), LostBy(B) > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("set-up: two spends"), Holder.Ember->StoreSpent, 2.0f * Holder.Spend, 0.01f);
	TestEqual(TEXT("NEITHER ECHOES"), Holder.Ember->SpendsEchoed, 0);
	TestEqual(TEXT("each loses the same: its blow and one spend"), LostBy(A), LostBy(B), 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5EchoShotgunTest,
	"Cataclysm.DemonicDeliveryB5.WithCanShotgunTheEchoMayLandOnAnEnemyTheUseAlreadyStruck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The wide swing on the two enemies again, and the user also carries can_shotgun: each spend echoes onto the other, which
 * the swing already struck. Two echoes, still two spends from the store, and each enemy loses the same.
 */
bool FCataclysmB5EchoShotgunTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FEmberUser Holder(World, {EchoRow(), ShotgunRow()}, WideSwingCell);
	ACataclysmEnemyCharacter* A = EnemyAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* B = EnemyAt(World, FVector(2.0f * M, 2.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user with its ember full and a swing"), Holder.IsUsable())
		|| !TestTrue(TEXT("set-up: the swing can shotgun"), Holder.Swing->CanShotgun())
		|| !TestTrue(TEXT("set-up: two enemies"), A && B)
		|| !TestTrue(TEXT("set-up: the swing struck"), Holder.SwingAt(World, A))
		|| !TestTrue(TEXT("set-up: both"), LostBy(B) > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("TWO ECHOES: EACH SPEND ONTO THE OTHER"), Holder.Ember->SpendsEchoed, 2);
	TestEqual(TEXT("still two spends from the store"), Holder.Ember->StoreSpent, 2.0f * Holder.Spend, 0.01f);
	TestEqual(TEXT("each loses the same"), LostBy(A), LostBy(B), 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5EchoControlTest,
	"Cataclysm.DemonicDeliveryB5.ControlWithNoRowASpendStrikesNoOtherEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** THE CONTROL: with no row, the swing spends on the enemy ahead and the enemy 3 m from it loses nothing. */
bool FCataclysmB5EchoControlTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FEmberUser Holder(World, {}, NarrowSwingCell);
	ACataclysmEnemyCharacter* Struck = EnemyAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Within = EnemyAt(World, FVector(2.0f * M, 3.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user with its ember full and a swing"), Holder.IsUsable())
		|| !TestTrue(TEXT("set-up: two enemies"), Struck && Within)
		|| !TestTrue(TEXT("set-up: the swing struck the enemy ahead"), Holder.SwingAt(World, Struck)))
	{
		return false;
	}
	TestTrue(TEXT("set-up: it spent on the struck one"), Holder.Ember->StoreSpent > 0.0f);
	TestEqual(TEXT("NO ECHO"), Holder.Ember->SpendsEchoed, 0);
	TestEqual(TEXT("and the enemy 3 m from it loses nothing"), LostBy(Within), 0.0f, 0.01f);
	return true;
}

// ==========================================================================
// Both: a blow whose answer gives a further ability, 2026-12-24
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB5EverySkillIsToldOnceTest,
	"Cataclysm.DemonicDeliveryB5.EveryRunningSkillIsToldOnceWhenABlowsAnswerGivesAFurtherSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A blow taken: Backswing is held and cuts the striker, and the cut gives its user a further ability, for which the full
 * list moves. The two buffs after it in the list each store 40% of the one blow of 50. A blow landed: the first of two full
 * buffs spends its store in a blow of its own, that blow gives the ability, and the second spends once as well.
 */
bool FCataclysmB5EverySkillIsToldOnceTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB5Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// A BLOW TAKEN. Backswing is granted first, so it is told first.
	{
		ACataclysmEnemyCharacter* User = nullptr;
		UCataclysmStrikeSkill* Backswing = BackswingOn(World, {CutRow()}, User);
		ACataclysmEnemyCharacter* Striker = StrikerBehind(World);
		if (!TestTrue(TEXT("set-up: a user, its Backswing and an enemy behind it"), Backswing && Striker))
		{
			return false;
		}
		const UCataclysmSelfBuffSkill* Second = EmberRunningIn(User, ECataclysmAbilitySlot::Support);
		const UCataclysmSelfBuffSkill* Third = EmberRunningIn(User, ECataclysmAbilitySlot::Special);
		if (!TestTrue(TEXT("set-up: two buffs run"), Second && Third)
			|| !TestTrue(TEXT("set-up: Backswing is held"), Use(User, Backswing) && Backswing->IsHoldingASwing()))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 0.5f);
		const FGivesASkillAtTheFirstBlow Gives(World, User, Striker);
		const int32 Told = UCataclysmSkillTemplate::NoteBlowTaken(User, Striker, /*bWasMelee=*/true,
																  /*bWasDamageOverTime=*/false, /*DealtToHealth=*/50.0f);
		TestTrue(TEXT("set-up: the cut gave an ability in the middle, and the list moved"), Gives.bGiven && Gives.bMoved);
		TestEqual(TEXT("A BLOW TAKEN: three are told"), Told, 3);
		TestEqual(TEXT("the held swing once"), Backswing->BlowsTakenWhileHolding, 1);
		TestEqual(TEXT("THE SECOND ONCE: 40% of the 50"), Second->Stored, 20.0f, 0.01f);
		TestEqual(TEXT("AND THE THIRD ONCE"), Third->Stored, 20.0f, 0.01f);
	}

	// A BLOW LANDED, 60 m away, so neither half reaches the other.
	{
		const FVector There(60.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, There);
		ACataclysmEnemyCharacter* Struck = EnemyAt(World, There + FVector(2.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Struck))
		{
			return false;
		}
		const UCataclysmSelfBuffSkill* First = EmberRunningIn(User, ECataclysmAbilitySlot::Support);
		const UCataclysmSelfBuffSkill* Second = EmberRunningIn(User, ECataclysmAbilitySlot::Special);
		if (!TestTrue(TEXT("set-up: two buffs run"), First && Second))
		{
			return false;
		}
		UCataclysmSkillTemplate::NoteBlowTaken(User, Struck, /*bWasMelee=*/true, /*bWasDamageOverTime=*/false,
											   /*DealtToHealth=*/500.0f);
		const float Spend = First->StoreSpendPerBlow();
		if (!TestTrue(TEXT("set-up: both hold more than one spend"),
					  Spend > 0.0f && First->Stored > Spend && Second->Stored > Spend))
		{
			return false;
		}
		const FGivesASkillAtTheFirstBlow Gives(World, User, Struck);
		const int32 Told = UCataclysmSkillTemplate::NoteBlowLanded(User, Struck, Struck->GetActorLocation(),
																   /*bFromBehind=*/false, /*bCritical=*/false,
																   /*BySkill=*/nullptr, /*ByUse=*/0);
		TestTrue(TEXT("set-up: the spend gave an ability in the middle, and the list moved"), Gives.bGiven && Gives.bMoved);
		TestEqual(TEXT("A BLOW LANDED: two are told"), Told, 2);
		TestEqual(TEXT("the first spends once"), First->StoreSpent, Spend, 0.01f);
		TestEqual(TEXT("AND THE SECOND ONCE"), Second->StoreSpent, Spend, 0.01f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
