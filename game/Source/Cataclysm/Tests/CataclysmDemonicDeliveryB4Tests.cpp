// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMovement.h"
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
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmOneOnOneArena.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Demonic's fourth delivery batch, accepted by the coordinating session on 2026-12-19 (code only: no item rolls them until
 * the design workbook's rows are written):
 *
 * - DEM-SW-S-6, "Touch Off's bursts are thrown away from you: each one fires a 6 meter cone pointing away from you
 *   instead of a 3 meter circle". `consume_spread_cone_metres`. THE AREA IS ASKED DIRECTLY HERE (`BurstIsACone`,
 *   `EnemiesTheConeReaches`); the bursts' damage through it is tested in `Cataclysm.TouchOffBursts.`.
 * - DEM-DAG-H-2, "An Emberpierce from behind moves you behind the nearest other enemy you can see within 6 meters".
 *   `rear_hit_moves_behind_next_metres`.
 * - DEM-DAG-U-1, "Everywhere at Once goes where you point: each arrival is at the enemy nearest your cursor, not the next
 *   one in turn". `flicker_arrives_nearest_aim`.
 * - DEM-GAX-P-5, "Burning Wrath becomes an aura you hold: no duration and no cooldown, reserving mana while it is on".
 *   `buff_held_as_aura`.
 * - DEM-STF-U-5, "For 8 seconds after Subjugate takes it, a thrall is still counted one of its old pack: they do not
 *   attack it while it strikes them". `thrall_ignored_by_old_pack_seconds`.
 *
 * All under `Cataclysm.DemonicDeliveryB4.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row is
 * scoped by the skill's three tags, as the workbook's row will be. EVERY BODY IS A REAL CHARACTER, the user on the
 * players' side and the enemies on the monsters', each with no armour, evasion or block. A skill used with no player
 * controller is aimed along its user's facing, which is +X here. `CataclysmDemonicDeliveryB3Tests.cpp`'s helpers, in a
 * namespace of this file's own, since a unity build joins .cpp files. Criticals are pinned off after each world is made.
 */
namespace CataclysmDemonicDeliveryB4Test
{
	constexpr float M = 100.0f;
	constexpr float Health = 1000.0f;

	/** Touch Off, the Demonic Sword's special, verbatim. */
	constexpr const TCHAR* TouchOffCell =
		TEXT("Radius=8; Angle=360; Burn=1; ConsumeBurn=1; ConsumeRadius=3; Requires=Burning");
	constexpr const TCHAR* TouchOffTags = TEXT("Item.Weapon.Sword, Element.Demonic, Type.AOE.PointBlank, Keyword.Consume, "
											   "Keyword.DoT.Burn, Type.Melee, Slot.Special");
	constexpr const TCHAR* TouchOffRowTags = TEXT("Item.Weapon.Sword, Element.Demonic, Slot.Special");

	/** Emberpierce, the Demonic Dagger's heavy, verbatim, and its 261%. */
	constexpr const TCHAR* EmberpierceCell = TEXT("Radius=2.5; Angle=60; MaxTargets=1; Burn=1; MoreDamageFromBehind=40");
	constexpr const TCHAR* EmberpierceTags = TEXT("Item.Weapon.Dagger, Element.Demonic, Type.Strike, Type.Melee, "
												  "Stat.Offense.Global, Keyword.DoT.Burn, Slot.Heavy");
	constexpr const TCHAR* EmberpierceRowTags = TEXT("Item.Weapon.Dagger, Element.Demonic, Slot.Heavy");
	constexpr float EmberpiercePercent = 261.0f;

	/** Everywhere at Once, the Demonic Dagger's ultimate, verbatim, and its 140%. */
	constexpr const TCHAR* FlickerCell =
		TEXT("Mode=Flicker; Range=10; Duration=4; Interval=0.33; Burn=1; RearHits=1; Untargetable=1");
	constexpr const TCHAR* FlickerTags = TEXT("Item.Weapon.Dagger, Element.Demonic, Type.Strike, Type.Melee, "
											  "Stat.Defense.Evasion, Keyword.DoT.Burn, Slot.Ultimate");
	constexpr const TCHAR* FlickerRowTags = TEXT("Item.Weapon.Dagger, Element.Demonic, Slot.Ultimate");
	constexpr float FlickerPercent = 140.0f;

	/** Burning Wrath, the Demonic Greataxe's support, verbatim. */
	constexpr const TCHAR* WrathCell =
		TEXT("Duration=10; Radius=15; Burn=1; BurnsAttackers=1; MoreDamagePer=4; ScalingSource=Burning");
	constexpr const TCHAR* WrathTags = TEXT("Item.Weapon.Greataxe, Element.Demonic, Type.Buff, Stat.Offense.Global, "
											"Keyword.DoT.Burn, Trigger.OnHit, Slot.Support");
	constexpr const TCHAR* WrathRowTags = TEXT("Item.Weapon.Greataxe, Element.Demonic, Slot.Support");

	/** Subjugate, the Demonic Staff's ultimate, verbatim, and its 300%. */
	constexpr const TCHAR* SubjugateCell =
		TEXT("Range=15; MaxTargets=1; Burn=1; Possess=1; FervourReserve=30; HealthThresholdPercent=50");
	constexpr const TCHAR* SubjugateTags = TEXT("Item.Weapon.Staff, Element.Demonic, Type.Spell, Type.Minion, Type.Summon, "
												"Keyword.Summon, Keyword.DoT.Burn, Stat.Resource.ClassResource, "
												"Type.Ranged, Slot.Ultimate");
	constexpr const TCHAR* SubjugateRowTags = TEXT("Item.Weapon.Staff, Element.Demonic, Slot.Ultimate");
	constexpr float SubjugatePercent = 300.0f;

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
	 * The user, on the players' side, WITH NO AI CONTROLLER. A spawned enemy character is possessed by its AI, and a user
	 * left with it attacks and walks toward a nearby enemy whenever a test runs the clock: Demonic batch 5's first window
	 * found an enemy behind a held Backswing 100 down from the user's own blow. Its skills are used through its ability
	 * system, which needs no controller. The enemies keep their AI: Subjugate's old pack chooses its targets with it.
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

	/** Use `Skill` aimed at `Point`, through an `ATargetPoint` set as its `ClickedTarget`, which is returned. */
	ATargetPoint* UseAimedAt(const AActor* Who, UCataclysmSkillTemplate* Skill, const FVector& Point)
	{
		UWorld* World = Who ? Who->GetWorld() : nullptr;
		ATargetPoint* There = World ? World->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator) : nullptr;
		if (!Skill || !There)
		{
			return nullptr;
		}
		Skill->ClickedTarget = There;
		return Use(Who, Skill) ? There : nullptr;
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

	/** The key let go and pressed again while `Skill` runs, the path a second key press takes. */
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

	/** Which of `Among` stands nearest `Who`, or null. */
	const AActor* NearestOf(const AActor* Who, std::initializer_list<const AActor*> Among)
	{
		const AActor* Nearest = nullptr;
		float NearestCm = TNumericLimits<float>::Max();
		for (const AActor* Each : Among)
		{
			const float Cm = Each && Who ? Apart(Each, Who->GetActorLocation()) : TNumericLimits<float>::Max();
			if (Cm < NearestCm)
			{
				Nearest = Each;
				NearestCm = Cm;
			}
		}
		return Nearest;
	}

	// ----------------------------------------------------------------------
	// Touch Off
	// ----------------------------------------------------------------------

	/**
	 * A user at `Origin` facing +X, the burst's enemy 3 m ahead of it, and Touch Off granted, with the row or without.
	 * Nothing is used: the cone is asked directly.
	 */
	struct FTouchOff
	{
		ACataclysmEnemyCharacter* User = nullptr;
		ACataclysmEnemyCharacter* Burst = nullptr;
		UCataclysmStrikeSkill* Skill = nullptr;
		bool IsReady() const { return User && Burst && Skill; }
	};

	FTouchOff TouchOffAt(UWorld* World, const FVector& Origin, bool bRow)
	{
		FTouchOff Made;
		Made.User = UserAt(World, Origin);
		Made.Burst = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		if (!Made.User || !Made.Burst)
		{
			return Made;
		}
		if (bRow)
		{
			Carry(Made.User, {{UCataclysmSkillTemplate::ConsumeSpreadConeMetresStat, 6.0f, TouchOffRowTags}});
		}
		Made.Skill = Grant<UCataclysmStrikeSkill>(Made.User, ECataclysmAbilitySlot::Special, TouchOffCell, TouchOffTags,
												  TEXT("Touch Off"));
		return Made;
	}

	/** An enemy `Offset` from the burst's enemy, and whether the burst's cone reaches it. */
	bool ConeReaches(UWorld* World, const FTouchOff& Scene, const FVector& OffsetMetres)
	{
		const ACataclysmEnemyCharacter* Other =
			EnemyAt(World, Scene.Burst->GetActorLocation() + OffsetMetres * M);
		return Other && Scene.Skill->EnemiesTheConeReaches(Scene.Burst).Contains(Other);
	}

	// ----------------------------------------------------------------------
	// Emberpierce
	// ----------------------------------------------------------------------

	/** What one Emberpierce did: whom it moved its user behind, how far the user went, and the stab's damage. */
	struct FStab
	{
		bool bRan = false;
		const AActor* MovedBehind = nullptr;
		float UserMovedCm = 0.0f;
		float UserFromOtherCm = 0.0f;
		bool bUserBehindOther = false;
		float LostByTarget = 0.0f;
		float WalkedMetres = 0.0f;
	};

	/**
	 * A user at `Origin` facing +X and the target 2 m ahead, facing +X (so the stab is from behind) or, with `bFront`,
	 * turned to face the user; and other enemies at each of `OthersMetres`, offsets from the user. One Emberpierce. The
	 * other the stab moved its user behind is compared with the first of `OthersMetres`.
	 *
	 * WITH `ArenaAtMetres`, an offset from the user, a 1 On 1 arena of 8 metres round that point holds the user. Its carrier
	 * stands 20 metres off, out of the row's reach. ITS RING STOPS NO BODY HERE, so what refuses a place is the check and
	 * not the ring. WITH `WallAtMetres`, another offset, a wall a metre square and 6 tall stands there.
	 */
	FStab Stab(FAutomationTestBase& Test, UWorld* World, const FVector& Origin, bool bRow, bool bFront,
			   std::initializer_list<FVector> OthersMetres, const FVector* ArenaAtMetres = nullptr,
			   const FVector* WallAtMetres = nullptr)
	{
		FStab Made;
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Target = EnemyAt(World, Origin + FVector(2.0f * M, 0.0f, 0.0f));
		TArray<ACataclysmEnemyCharacter*> Others;
		for (const FVector& Each : OthersMetres)
		{
			Others.Add(EnemyAt(World, Origin + Each * M));
		}
		if (!Test.TestTrue(TEXT("set-up: a user and a target"), User && Target)
			|| !Test.TestFalse(TEXT("set-up: every other enemy"), Others.Contains(nullptr)))
		{
			return Made;
		}
		if (ArenaAtMetres)
		{
			ACataclysmEnemyCharacter* Carrier = EnemyAt(World, Origin + FVector(0.0f, 20.0f * M, 0.0f));
			ACataclysmOneOnOneArena* Arena = Carrier
				? ACataclysmOneOnOneArena::Raise(Carrier, User, Origin + *ArenaAtMetres * M, 8.0f * M)
				: nullptr;
			if (!Test.TestTrue(TEXT("set-up: an arena that the user is inside"),
							   Arena && Arena->IsInside(User->GetActorLocation())))
			{
				return Made;
			}
			Arena->Segments->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		if (WallAtMetres)
		{
			const FVector WallAt = Origin + *WallAtMetres * M;
			AActor* Wall = World->SpawnActor<AActor>(WallAt, FRotator::ZeroRotator);
			if (!Test.TestNotNull(TEXT("set-up: the wall"), Wall))
			{
				return Made;
			}
			UBoxComponent* Body = NewObject<UBoxComponent>(Wall);
			Body->InitBoxExtent(FVector(0.5f * M, 0.5f * M, 3.0f * M));
			Body->SetCollisionProfileName(FName(TEXT("BlockAll")));
			Wall->SetRootComponent(Body);
			Body->RegisterComponent();
			Wall->SetActorLocation(WallAt);
		}
		if (bFront)
		{
			Target->SetActorRotation(FRotator(0.0f, 180.0f, 0.0f));
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmStrikeSkill::RearHitMovesBehindNextMetresStat, 6.0f, EmberpierceRowTags}});
		}
		UCataclysmStrikeSkill* Skill = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, EmberpierceCell, EmberpierceTags, TEXT("Emberpierce"), EmberpiercePercent);
		UCataclysmAbilitySystemComponent* System = SystemOf(User);
		if (!Test.TestTrue(TEXT("set-up: Emberpierce and its user's ability system"), Skill && System))
		{
			return Made;
		}
		UCataclysmMovement::SampleStep(User);
		const float WalkedBefore = System->MetresWalkedTotal();
		const FVector UserWas = User->GetActorLocation();
		if (!Test.TestTrue(TEXT("set-up: Emberpierce is used"), Use(User, Skill))
			|| !Test.TestTrue(TEXT("set-up: its swing connects"),
							  RunUntil(World, [Skill]() { return Skill->SwingsMade > 0; }, 3.0f)))
		{
			return Made;
		}
		UCataclysmMovement::SampleStep(User);
		Made.bRan = true;
		Made.MovedBehind = Skill->MovedBehindLastSwing.Get();
		Made.UserMovedCm = Apart(User, UserWas);
		Made.LostByTarget = LostBy(Target);
		Made.WalkedMetres = System->MetresWalkedTotal() - WalkedBefore;
		if (Others.Num() > 0)
		{
			const FVector OtherAt = Others[0]->GetActorLocation();
			Made.UserFromOtherCm = Apart(User, OtherAt);
			// BEHIND IT: every other enemy faces +X, so behind is the side of lower X.
			Made.bUserBehindOther = User->GetActorLocation().X < OtherAt.X;
			if (Made.MovedBehind && Made.MovedBehind != Others[0])
			{
				Made.MovedBehind = nullptr;
				Test.AddInfo(TEXT("it moved its user behind an enemy other than the one compared"));
			}
		}
		Test.AddInfo(FString::Printf(TEXT("EMBERPIERCE %s%s: the user moved %.1f cm, %.1f cm from the first other, walked "
										  "%.2f m; the target lost %.1f"),
									 bRow ? TEXT("row") : TEXT("control"), bFront ? TEXT(", front") : TEXT(""),
									 Made.UserMovedCm, Made.UserFromOtherCm, Made.WalkedMetres, Made.LostByTarget));
		return Made;
	}

	// ----------------------------------------------------------------------
	// Everywhere at Once
	// ----------------------------------------------------------------------

	/** A user at `Origin` facing +X, three enemies 3, 6 and 9 m ahead, and Everywhere at Once granted. */
	struct FFlicker
	{
		ACataclysmEnemyCharacter* User = nullptr;
		ACataclysmEnemyCharacter* Near = nullptr;
		ACataclysmEnemyCharacter* Middle = nullptr;
		ACataclysmEnemyCharacter* Far = nullptr;
		UCataclysmMovementSkill* Skill = nullptr;
		bool IsReady() const { return User && Near && Middle && Far && Skill; }
	};

	FFlicker FlickerAt(UWorld* World, const FVector& Origin, bool bRow)
	{
		FFlicker Made;
		Made.User = UserAt(World, Origin);
		Made.Near = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		Made.Middle = EnemyAt(World, Origin + FVector(6.0f * M, 0.0f, 0.0f));
		Made.Far = EnemyAt(World, Origin + FVector(9.0f * M, 0.0f, 0.0f));
		if (!Made.User)
		{
			return Made;
		}
		if (bRow)
		{
			Carry(Made.User, {{UCataclysmMovementSkill::FlickerArrivesNearestAimStat, 1.0f, FlickerRowTags}});
		}
		Made.Skill = Grant<UCataclysmMovementSkill>(Made.User, ECataclysmAbilitySlot::Ultimate, FlickerCell, FlickerTags,
													TEXT("Everywhere at Once"), FlickerPercent);
		return Made;
	}

	/** Which of the three the user last arrived at: the one it stands nearest. */
	const AActor* ArrivedAt(const FFlicker& Scene)
	{
		return NearestOf(Scene.User, {Scene.Near, Scene.Middle, Scene.Far});
	}

	// ----------------------------------------------------------------------
	// Burning Wrath
	// ----------------------------------------------------------------------

	/** A user at `Origin` with 1,000 mana, and Burning Wrath granted, with the row or without. */
	struct FWrath
	{
		ACataclysmEnemyCharacter* User = nullptr;
		UCataclysmSelfBuffSkill* Skill = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		bool IsReady() const { return User && Skill && System; }
	};

	FWrath WrathAt(UWorld* World, const FVector& Origin, bool bRow)
	{
		FWrath Made;
		Made.User = UserAt(World, Origin);
		Made.System = SystemOf(Made.User);
		if (!Made.User || !Made.System)
		{
			return Made;
		}
		Made.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
		Made.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		if (bRow)
		{
			Carry(Made.User, {{UCataclysmSelfBuffSkill::BuffHeldAsAuraStat, 1.0f, WrathRowTags}});
		}
		Made.Skill = Grant<UCataclysmSelfBuffSkill>(Made.User, ECataclysmAbilitySlot::Support, WrathCell, WrathTags,
													TEXT("Burning Wrath"));
		return Made;
	}

	bool CoolingDown(const FWrath& Scene)
	{
		const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Support);
		return Scene.System && Tag.IsValid() && Scene.System->HasMatchingGameplayTag(Tag);
	}

	// ----------------------------------------------------------------------
	// Subjugate
	// ----------------------------------------------------------------------

	/** The pack every scene's thrall and its mate belong to, and the other pack's. */
	constexpr int32 OldPack = 7;
	constexpr int32 OtherPack = 8;

	/**
	 * A user at `Origin` facing +X with a 150 Fervour pool; the creature to take 3 m ahead (pack `ThrallPack`, 10000
	 * health hurt to 5200, so the 300% blow leaves it under half; 100 attack damage), a mate of `OldPack` 6 m ahead, and a
	 * stranger of `OtherPack` at (3, 3) m. One Subjugate, which takes the creature.
	 */
	struct FTake
	{
		ACataclysmEnemyCharacter* User = nullptr;
		ACataclysmEnemyCharacter* Thrall = nullptr;
		ACataclysmEnemyCharacter* Mate = nullptr;
		ACataclysmEnemyCharacter* Stranger = nullptr;
		bool bTaken = false;
	};

	FTake TakeAt(FAutomationTestBase& Test, UWorld* World, const FVector& Origin, bool bRow, int32 ThrallPack = OldPack)
	{
		FTake Made;
		Made.User = UserAt(World, Origin);
		Made.Thrall = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f), 10000.0f);
		Made.Mate = EnemyAt(World, Origin + FVector(6.0f * M, 0.0f, 0.0f));
		Made.Stranger = EnemyAt(World, Origin + FVector(3.0f * M, 3.0f * M, 0.0f));
		UCataclysmAbilitySystemComponent* System = SystemOf(Made.User);
		UAbilitySystemComponent* ThrallSystem = UCataclysmTargeting::AbilitySystemOf(Made.Thrall);
		if (!Test.TestTrue(TEXT("set-up: a user, a creature to take, its mate and a stranger"),
						   Made.User && Made.Thrall && Made.Mate && Made.Stranger && System && ThrallSystem))
		{
			return Made;
		}
		// A FERVOUR POOL, which a creature's body has none of and a thrall's reserve is held from.
		System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Made.User));
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
		// ATTACK DAMAGE BEFORE THE HURT, because `SetAttackDamage` re-applies the creature's starting attributes, which
		// write its health to the full maximum: written after, it put the creature back at 10000 and every take was
		// refused, above half (batch 4's first window, 2026-12-19).
		Made.Thrall->SetAttackDamage(100.0f);
		ThrallSystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 5200.0f);
		Made.Thrall->PackGroup = ThrallPack;
		Made.Mate->PackGroup = OldPack;
		Made.Stranger->PackGroup = OtherPack;
		if (!Test.TestEqual(TEXT("set-up: the creature is hurt to 5200 before the cast"), HealthOf(Made.Thrall), 5200.0f,
							1.0f))
		{
			return Made;
		}
		if (bRow)
		{
			Carry(Made.User, {{UCataclysmSummonSkill::ThrallIgnoredByOldPackSecondsStat, 8.0f, SubjugateRowTags}});
		}
		UCataclysmSummonSkill* Skill = Grant<UCataclysmSummonSkill>(
			Made.User, ECataclysmAbilitySlot::Ultimate, SubjugateCell, SubjugateTags, TEXT("Subjugate"), SubjugatePercent);
		if (!Test.TestNotNull(TEXT("set-up: Subjugate"), Skill)
			|| !Test.TestTrue(TEXT("set-up: Subjugate is used"), Use(Made.User, Skill))
			|| !Test.TestTrue(TEXT("set-up: it takes the creature"), Skill->bTookIt)
			|| !Test.TestTrue(TEXT("set-up: which is now on its user's side"),
							  UCataclysmTeams::TeamOf(Made.Thrall) == UCataclysmTeams::TeamOf(Made.User)))
		{
			return Made;
		}
		Made.bTaken = true;
		return Made;
	}

	/** Whom `Creature`'s brain would attack now, or null. */
	const AActor* ChoiceOf(const ACataclysmEnemyCharacter* Creature)
	{
		const ACataclysmEnemyController* Brain =
			Creature ? Cast<ACataclysmEnemyController>(Creature->GetController()) : nullptr;
		return Brain ? Brain->ChooseTarget() : nullptr;
	}

	FString NameOf(const AActor* Actor)
	{
		return Actor ? Actor->GetName() : FString(TEXT("nobody"));
	}
}

// ==========================================================================
// Touch Off: DEM-SW-S-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4ConeReachesBeyondTest,
	"Cataclysm.DemonicDeliveryB4.TouchOffsConeReachesAnEnemyFiveMetresBeyondTheBurst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, a burst is a cone, and an enemy 5 m beyond the burst's enemy, away from the user, is in it. */
bool FCataclysmB4ConeReachesBeyondTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FTouchOff Scene = TouchOffAt(World, FVector::ZeroVector, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: a user, the burst's enemy and Touch Off"), Scene.IsReady()))
	{
		return false;
	}
	TestTrue(TEXT("set-up: with the row a burst is a cone"), Scene.Skill->BurstIsACone());
	TestTrue(TEXT("AN ENEMY 5 M BEYOND THE BURST, AWAY FROM THE USER, IS REACHED"),
			 ConeReaches(World, Scene, FVector(5.0f, 0.0f, 0.0f)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4ConeNotTowardUserTest,
	"Cataclysm.DemonicDeliveryB4.TouchOffsConeDoesNotReachAnEnemyOnTheUsersSide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, an enemy 2 m from the burst's enemy on the user's side of it, which the 3 m circle reached, is not. */
bool FCataclysmB4ConeNotTowardUserTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FTouchOff Scene = TouchOffAt(World, FVector::ZeroVector, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: a user, the burst's enemy and Touch Off"), Scene.IsReady()))
	{
		return false;
	}
	TestFalse(TEXT("AN ENEMY ON THE USER'S SIDE OF THE BURST IS NOT REACHED"),
			  ConeReaches(World, Scene, FVector(-2.0f, 0.0f, 0.0f)));
	TestTrue(TEXT("and one as far on the far side is"), ConeReaches(World, Scene, FVector(2.0f, 0.0f, 0.0f)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4ConeAngleTest,
	"Cataclysm.DemonicDeliveryB4.TouchOffsConeDoesNotReachAnEnemyOutsideSixtyDegrees",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, an enemy 3.6 m from the burst's enemy and 56 degrees off the line away from the user is not reached. */
bool FCataclysmB4ConeAngleTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FTouchOff Scene = TouchOffAt(World, FVector::ZeroVector, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: a user, the burst's enemy and Touch Off"), Scene.IsReady()))
	{
		return false;
	}
	TestFalse(TEXT("AN ENEMY OUTSIDE THE 60 DEGREES IS NOT REACHED"),
			  ConeReaches(World, Scene, FVector(2.0f, 3.0f, 0.0f)));
	TestTrue(TEXT("and one inside them, as far away, is"), ConeReaches(World, Scene, FVector(3.5f, 0.8f, 0.0f)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4ConeLengthTest,
	"Cataclysm.DemonicDeliveryB4.TouchOffsConeIsSixMetresLong",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, an enemy 5.5 m beyond the burst's enemy is reached and one 6.5 m beyond is not. */
bool FCataclysmB4ConeLengthTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FTouchOff Scene = TouchOffAt(World, FVector::ZeroVector, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: a user, the burst's enemy and Touch Off"), Scene.IsReady()))
	{
		return false;
	}
	TestTrue(TEXT("AN ENEMY 5.5 M BEYOND IS REACHED"), ConeReaches(World, Scene, FVector(5.5f, 0.0f, 0.0f)));
	TestFalse(TEXT("AND ONE 6.5 M BEYOND IS NOT"), ConeReaches(World, Scene, FVector(6.5f, 0.0f, 0.0f)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4ConeIncludesBurstTest,
	"Cataclysm.DemonicDeliveryB4.TouchOffsConeIncludesTheBurstItself",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, the enemy the burst comes from is among those its cone reaches. */
bool FCataclysmB4ConeIncludesBurstTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FTouchOff Scene = TouchOffAt(World, FVector::ZeroVector, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: a user, the burst's enemy and Touch Off"), Scene.IsReady()))
	{
		return false;
	}
	TestTrue(TEXT("THE BURST'S OWN ENEMY IS REACHED"), Scene.Skill->EnemiesTheConeReaches(Scene.Burst).Contains(Scene.Burst));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4NoRowNoConeTest,
	"Cataclysm.DemonicDeliveryB4.WithoutTheRowTouchOffsBurstIsNoCone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** CONTROL: Touch Off with no row. A burst is not a cone, and the cone reaches nobody, the burst's own enemy included. */
bool FCataclysmB4NoRowNoConeTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FTouchOff Scene = TouchOffAt(World, FVector::ZeroVector, /*bRow=*/false);
	if (!TestTrue(TEXT("set-up: a user, the burst's enemy and Touch Off"), Scene.IsReady()))
	{
		return false;
	}
	TestFalse(TEXT("WITHOUT THE ROW A BURST IS NOT A CONE"), Scene.Skill->BurstIsACone());
	TestEqual(TEXT("and the cone reaches nobody"), Scene.Skill->EnemiesTheConeReaches(Scene.Burst).Num(), 0);
	return true;
}

// ==========================================================================
// Emberpierce: DEM-DAG-H-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4RearStabMovesTest,
	"Cataclysm.DemonicDeliveryB4.AnEmberpierceFromBehindMovesYouBehindTheNearestOtherEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A stab from behind, with another enemy 4.5 m away outside the stab's arc. With the row the user is put behind that
 * enemy, touching it, and the move is announced as an instant relocation: nothing of it is counted as walked.
 */
bool FCataclysmB4RearStabMovesTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FStab Row = Stab(*this, World, FVector::ZeroVector, /*bRow=*/true, /*bFront=*/false, {FVector(2.0f, 4.0f, 0.0f)});
	if (!Row.bRan)
	{
		return false;
	}
	TestTrue(TEXT("set-up: the stab dealt damage"), Row.LostByTarget > 0.0f);
	TestNotNull(TEXT("A STAB FROM BEHIND MOVES ITS USER BEHIND THE OTHER ENEMY"), Row.MovedBehind);
	TestTrue(TEXT("and the user stands touching it"), Row.UserFromOtherCm < 1.5f * M);
	TestTrue(TEXT("behind it"), Row.bUserBehindOther);
	TestTrue(TEXT("AND THE MOVE IS NOT COUNTED AS WALKED"), Row.WalkedMetres < 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4FrontStabTest,
	"Cataclysm.DemonicDeliveryB4.AnEmberpierceFromTheFrontMovesNobody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, the same stab at a target turned to face the user moves nobody. */
bool FCataclysmB4FrontStabTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FStab Front = Stab(*this, World, FVector::ZeroVector, /*bRow=*/true, /*bFront=*/true, {FVector(2.0f, 4.0f, 0.0f)});
	if (!Front.bRan)
	{
		return false;
	}
	TestTrue(TEXT("set-up: the stab dealt damage"), Front.LostByTarget > 0.0f);
	TestNull(TEXT("A STAB FROM THE FRONT MOVES NOBODY"), Front.MovedBehind);
	TestTrue(TEXT("and the user is still where it stood"), Front.UserMovedCm < 1.0f * M);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4NoneWithinReachTest,
	"Cataclysm.DemonicDeliveryB4.WithNoOtherEnemyWithinSixMetresEmberpierceMovesNobody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, a stab from behind whose only other enemy stands 7 m from the user moves nobody, and still lands. */
bool FCataclysmB4NoneWithinReachTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FStab Far = Stab(*this, World, FVector::ZeroVector, /*bRow=*/true, /*bFront=*/false, {FVector(0.0f, 7.0f, 0.0f)});
	if (!Far.bRan)
	{
		return false;
	}
	TestNull(TEXT("AN ENEMY 7 M AWAY IS NOT CHOSEN"), Far.MovedBehind);
	TestTrue(TEXT("so the user is still where it stood"), Far.UserMovedCm < 1.0f * M);
	TestTrue(TEXT("AND THE STAB STILL DEALT DAMAGE"), Far.LostByTarget > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4NearerOfTwoTest,
	"Cataclysm.DemonicDeliveryB4.EmberpierceGoesBehindTheNearerOfTwoOtherEnemies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, two other enemies within 6 m, at 4.5 m and 5.5 m: the user goes behind the nearer. */
bool FCataclysmB4NearerOfTwoTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FStab Two = Stab(*this, World, FVector::ZeroVector, /*bRow=*/true, /*bFront=*/false,
						   {FVector(2.0f, 4.0f, 0.0f), FVector(0.0f, -5.5f, 0.0f)});
	if (!Two.bRan)
	{
		return false;
	}
	TestNotNull(TEXT("IT GOES BEHIND THE NEARER OF THE TWO"), Two.MovedBehind);
	TestTrue(TEXT("and stands touching it"), Two.UserFromOtherCm < 1.5f * M);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4StabStaysInTheArenaTest,
	"Cataclysm.DemonicDeliveryB4.EmberpiercePassesOverAPlaceOutsideTheArenaThatHoldsYou",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE PLAYER PRESSED AN ATTACK AND NOT A MOVE, so the step never takes them out of a 1 On 1 arena they are inside: ruled
 * by the coordinating session on 2026-12-21. Two other enemies, at 4.5 m and 5.5 m. THE CONTROL, first: with no arena the
 * user goes behind the nearer. With an arena that leaves the nearer outside, it goes behind the farther; with no farther
 * one the user stays, and the stab still lands. AND THE PLACE ITSELF, not only the enemy: one 4.4 m off stands inside its
 * arena by 0.6 m, and the place behind it is outside. With no arena the user goes there, and with it the user stays.
 */
bool FCataclysmB4StabStaysInTheArenaTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// EACH STAB 60 METRES FROM THE LAST. The nearer is 10.2 m from the first arena's centre and the farther half a metre.
	const auto Place = [](int32 Index) { return FVector(60.0f * M * Index, 0.0f, 0.0f); };
	const FVector Nearer(2.0f, 4.0f, 0.0f);
	const FVector Farther(0.0f, -5.5f, 0.0f);
	const FVector ArenaAt(0.0f, -6.0f, 0.0f);
	const FStab Open = Stab(*this, World, Place(0), /*bRow=*/true, /*bFront=*/false, {Nearer, Farther});
	const FStab Passed = Stab(*this, World, Place(1), /*bRow=*/true, /*bFront=*/false, {Farther, Nearer}, &ArenaAt);
	const FStab Alone = Stab(*this, World, Place(2), /*bRow=*/true, /*bFront=*/false, {Nearer}, &ArenaAt);

	// FACING +X, 7.4 M WEST OF THE SECOND ARENA'S CENTRE: a user behind it stands 8.4 m from that centre.
	const FVector ByTheEdge(-4.4f, 0.0f, 0.0f);
	const FVector EdgeArenaAt(3.0f, 0.0f, 0.0f);
	const FStab EdgeOpen = Stab(*this, World, Place(3), /*bRow=*/true, /*bFront=*/false, {ByTheEdge});
	const FStab Edge = Stab(*this, World, Place(4), /*bRow=*/true, /*bFront=*/false, {ByTheEdge}, &EdgeArenaAt);
	if (!Open.bRan || !Passed.bRan || !Alone.bRan || !EdgeOpen.bRan || !Edge.bRan)
	{
		return false;
	}
	TestNotNull(TEXT("control: with no arena the user goes behind the nearer"), Open.MovedBehind);
	TestNotNull(TEXT("**ONE OUTSIDE THE ARENA IS PASSED OVER FOR THE NEXT NEAREST, INSIDE**"), Passed.MovedBehind);
	TestTrue(TEXT("and the user stands touching it"), Passed.UserFromOtherCm < 1.5f * M);
	TestNull(TEXT("**WITH NO OTHER NOBODY IS MOVED BEHIND**"), Alone.MovedBehind);
	TestTrue(TEXT("and the user is still where it stood"), Alone.UserMovedCm < 1.0f * M);
	TestTrue(TEXT("and the stab still dealt damage"), Alone.LostByTarget > 0.0f);
	TestNotNull(TEXT("control: with no arena the user goes behind the one by the edge"), EdgeOpen.MovedBehind);
	TestTrue(TEXT("control: to its far side"), EdgeOpen.bUserBehindOther);
	TestNull(TEXT("**A PLACE OUTSIDE IS REFUSED THOUGH THE ENEMY IS INSIDE**"), Edge.MovedBehind);
	TestTrue(TEXT("and the user is still where it stood"), Edge.UserMovedCm < 1.0f * M);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4StabNeedsSightTest,
	"Cataclysm.DemonicDeliveryB4.EmberpiercePassesOverAnEnemyBehindAWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "THE NEAREST OTHER ENEMY YOU CAN SEE", ruled by the coordinating session on 2026-12-21: no step goes through a wall. Two
 * other enemies, at 4.5 m and 5.5 m. THE CONTROL, first: with no wall the user goes behind the nearer. With a wall half way
 * to the nearer, off the line to the one it stabs, it goes behind the farther; with no farther one the user stays, and the
 * stab still lands.
 */
bool FCataclysmB4StabNeedsSightTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// EACH STAB 60 METRES FROM THE LAST.
	const auto Place = [](int32 Index) { return FVector(60.0f * M * Index, 0.0f, 0.0f); };
	const FVector Nearer(2.0f, 4.0f, 0.0f);
	const FVector Farther(0.0f, -5.5f, 0.0f);
	const FVector WallAt(1.0f, 2.0f, 0.0f);
	const FStab Open = Stab(*this, World, Place(0), /*bRow=*/true, /*bFront=*/false, {Nearer, Farther});
	const FStab Passed =
		Stab(*this, World, Place(1), /*bRow=*/true, /*bFront=*/false, {Farther, Nearer}, /*ArenaAtMetres=*/nullptr, &WallAt);
	const FStab Alone =
		Stab(*this, World, Place(2), /*bRow=*/true, /*bFront=*/false, {Nearer}, /*ArenaAtMetres=*/nullptr, &WallAt);
	if (!Open.bRan || !Passed.bRan || !Alone.bRan)
	{
		return false;
	}
	TestNotNull(TEXT("control: with no wall the user goes behind the nearer"), Open.MovedBehind);
	TestNotNull(TEXT("**ONE BEHIND A WALL IS PASSED OVER FOR THE NEXT NEAREST IN SIGHT**"), Passed.MovedBehind);
	TestTrue(TEXT("and the user stands touching it"), Passed.UserFromOtherCm < 1.5f * M);
	TestNull(TEXT("**WITH NO OTHER NOBODY IS MOVED BEHIND**"), Alone.MovedBehind);
	TestTrue(TEXT("and the user is still where it stood"), Alone.UserMovedCm < 1.0f * M);
	TestTrue(TEXT("and the stab still dealt damage"), Alone.LostByTarget > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4StabNoRowTest,
	"Cataclysm.DemonicDeliveryB4.WithoutTheRowARearEmberpierceMovesNobody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** CONTROL: the first test's stab from behind, with no row. Nobody moves. */
bool FCataclysmB4StabNoRowTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FStab Control =
		Stab(*this, World, FVector::ZeroVector, /*bRow=*/false, /*bFront=*/false, {FVector(2.0f, 4.0f, 0.0f)});
	if (!Control.bRan)
	{
		return false;
	}
	TestTrue(TEXT("set-up: the stab dealt damage"), Control.LostByTarget > 0.0f);
	TestNull(TEXT("WITHOUT THE ROW A STAB FROM BEHIND MOVES NOBODY"), Control.MovedBehind);
	TestTrue(TEXT("and the user is still where it stood"), Control.UserMovedCm < 1.0f * M);
	return true;
}

// ==========================================================================
// Everywhere at Once: DEM-DAG-U-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4ArrivesAtAimTest,
	"Cataclysm.DemonicDeliveryB4.EachArrivalGoesToTheEnemyNearestTheAim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Three enemies 3, 6 and 9 m ahead, aimed at the farthest. With the row the first arrival, and the next, are at the
 * farthest, where the circuit would have gone to the nearest and then the middle one.
 */
bool FCataclysmB4ArrivesAtAimTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FFlicker Scene = FlickerAt(World, FVector::ZeroVector, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: a user, three enemies and Everywhere at Once"), Scene.IsReady())
		|| !TestNotNull(TEXT("set-up: it is used, aimed at the farthest"),
						UseAimedAt(Scene.User, Scene.Skill, Scene.Far->GetActorLocation())))
	{
		return false;
	}
	TestTrue(TEXT("THE FIRST ARRIVAL IS AT THE ENEMY NEAREST THE AIM"), ArrivedAt(Scene) == Scene.Far);
	TestTrue(TEXT("and it was chosen by the aim"), Scene.Skill->bLastArrivalChoseByAim);
	Scene.Skill->FlickerOnce();
	TestTrue(TEXT("AND SO IS THE NEXT, NOT THE NEXT IN TURN"), ArrivedAt(Scene) == Scene.Far);
	TestEqual(TEXT("two arrivals"), Scene.Skill->Arrivals, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4AimMovesTest,
	"Cataclysm.DemonicDeliveryB4.MovingTheAimMovesTheNextArrival",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, the aim moved from the farthest enemy to the middle one between arrivals: the next arrival follows it. */
bool FCataclysmB4AimMovesTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FFlicker Scene = FlickerAt(World, FVector::ZeroVector, /*bRow=*/true);
	ATargetPoint* Aim =
		Scene.IsReady() ? UseAimedAt(Scene.User, Scene.Skill, Scene.Far->GetActorLocation()) : nullptr;
	if (!TestTrue(TEXT("set-up: a user, three enemies and Everywhere at Once"), Scene.IsReady())
		|| !TestNotNull(TEXT("set-up: it is used, aimed at the farthest"), Aim)
		|| !TestTrue(TEXT("set-up: the first arrival is at the farthest"), ArrivedAt(Scene) == Scene.Far))
	{
		return false;
	}
	Aim->SetActorLocation(Scene.Middle->GetActorLocation());
	Scene.Skill->FlickerOnce();
	TestTrue(TEXT("THE NEXT ARRIVAL FOLLOWS THE AIM TO THE MIDDLE ENEMY"), ArrivedAt(Scene) == Scene.Middle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4NoneNearAimTest,
	"Cataclysm.DemonicDeliveryB4.WithNoEnemyNearTheAimTheArrivalTakesTheNextInTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, aimed 8 m to the side, more than 4 m from every enemy: the arrivals take the circuit, nearest first. */
bool FCataclysmB4NoneNearAimTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FFlicker Scene = FlickerAt(World, FVector::ZeroVector, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: a user, three enemies and Everywhere at Once"), Scene.IsReady())
		|| !TestNotNull(TEXT("set-up: it is used, aimed 8 m to the side"),
						UseAimedAt(Scene.User, Scene.Skill, FVector(0.0f, 8.0f * M, 0.0f))))
	{
		return false;
	}
	TestTrue(TEXT("THE FIRST ARRIVAL IS THE CIRCUIT'S FIRST, THE NEAREST"), ArrivedAt(Scene) == Scene.Near);
	TestFalse(TEXT("and was not chosen by the aim"), Scene.Skill->bLastArrivalChoseByAim);
	Scene.Skill->FlickerOnce();
	TestTrue(TEXT("AND THE NEXT IS THE NEXT IN TURN"), ArrivedAt(Scene) == Scene.Middle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4AimBeyondReachTest,
	"Cataclysm.DemonicDeliveryB4.AnEnemyNearTheAimBeyondTheRunsReachIsNotChosen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, a fourth enemy 14 m ahead, beyond the run's 10 m, and the aim on it: it is never arrived at, and with
 * no enemy within reach near the aim the arrival takes the circuit's first.
 */
bool FCataclysmB4AimBeyondReachTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FFlicker Scene = FlickerAt(World, FVector::ZeroVector, /*bRow=*/true);
	ACataclysmEnemyCharacter* Beyond = EnemyAt(World, FVector(14.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a user, four enemies and Everywhere at Once"), Scene.IsReady() && Beyond)
		|| !TestNotNull(TEXT("set-up: it is used, aimed at the one beyond reach"),
						UseAimedAt(Scene.User, Scene.Skill, Beyond->GetActorLocation())))
	{
		return false;
	}
	TestTrue(TEXT("THE ENEMY BEYOND THE RUN'S REACH IS NOT ARRIVED AT"),
			 NearestOf(Scene.User, {Scene.Near, Scene.Middle, Scene.Far, Beyond}) != Beyond);
	TestFalse(TEXT("nor is any arrival chosen by the aim"), Scene.Skill->bLastArrivalChoseByAim);
	TestTrue(TEXT("the arrival is the circuit's first"), ArrivedAt(Scene) == Scene.Near);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4FlickerNoRowTest,
	"Cataclysm.DemonicDeliveryB4.WithoutTheRowArrivalsVisitInTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** CONTROL: aimed at the farthest, with no row. The arrivals go nearest, middle, farthest, in turn. */
bool FCataclysmB4FlickerNoRowTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FFlicker Scene = FlickerAt(World, FVector::ZeroVector, /*bRow=*/false);
	if (!TestTrue(TEXT("set-up: a user, three enemies and Everywhere at Once"), Scene.IsReady())
		|| !TestNotNull(TEXT("set-up: it is used, aimed at the farthest"),
						UseAimedAt(Scene.User, Scene.Skill, Scene.Far->GetActorLocation())))
	{
		return false;
	}
	TestTrue(TEXT("WITHOUT THE ROW THE FIRST ARRIVAL IS THE NEAREST"), ArrivedAt(Scene) == Scene.Near);
	Scene.Skill->FlickerOnce();
	TestTrue(TEXT("then the middle one"), ArrivedAt(Scene) == Scene.Middle);
	Scene.Skill->FlickerOnce();
	TestTrue(TEXT("then the farthest"), ArrivedAt(Scene) == Scene.Far);
	return true;
}

// ==========================================================================
// Burning Wrath: DEM-GAX-P-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4WrathHeldTest,
	"Cataclysm.DemonicDeliveryB4.BurningWrathHeldAsAnAuraHasNoDurationAndReservesTheAuraSlotsFigure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, a press turns Burning Wrath on: it reserves the Aura slot's 25% of 1,000 mana, starts no cooldown, and is
 * still on 11 seconds later, past its row's 10.
 */
bool FCataclysmB4WrathHeldTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FWrath Scene = WrathAt(World, FVector::ZeroVector, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: a user and Burning Wrath"), Scene.IsReady())
		|| !TestTrue(TEXT("set-up: it is used"), Use(Scene.User, Scene.Skill)))
	{
		return false;
	}
	TestTrue(TEXT("IT IS ON AS AN AURA"), Scene.Skill->IsHeldAsAura());
	TestEqual(TEXT("RESERVING THE AURA SLOT'S 25% OF 1,000 MANA"), Scene.System->AuraReservationOf(Scene.Skill), 250.0f, 0.01f);
	TestFalse(TEXT("AND STARTING NO COOLDOWN"), CoolingDown(Scene));
	CataclysmTestWorld::RunClock(World, 11.0f);
	TestTrue(TEXT("AND IT IS STILL ON 11 SECONDS LATER"), Scene.Skill->IsActive() && Scene.Skill->IsHeldAsAura());
	TestEqual(TEXT("still reserving 250"), Scene.System->AuraReservationOf(Scene.Skill), 250.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4WrathOffTest,
	"Cataclysm.DemonicDeliveryB4.PressingBurningWrathAgainTurnsItOffAndFreesTheReservation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, a second press after a release turns it off and gives the reservation back. */
bool FCataclysmB4WrathOffTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FWrath Scene = WrathAt(World, FVector::ZeroVector, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: a user and Burning Wrath"), Scene.IsReady())
		|| !TestTrue(TEXT("set-up: it is used"), Use(Scene.User, Scene.Skill))
		|| !TestTrue(TEXT("set-up: it reserves mana"), Scene.System->ManaReserved() > 0.0f))
	{
		return false;
	}
	PressAgain(Scene.User, Scene.Skill);
	TestFalse(TEXT("A SECOND PRESS TURNS IT OFF"), Scene.Skill->IsActive());
	TestFalse(TEXT("it is no longer held"), Scene.Skill->IsHeldAsAura());
	TestEqual(TEXT("AND THE RESERVATION IS GIVEN BACK"), Scene.System->ManaReserved(), 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4WrathAgainTest,
	"Cataclysm.DemonicDeliveryB4.BurningWrathTurnsOnAgainAtOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, turned on and off, it turns on again at once: there is no cooldown to wait for. */
bool FCataclysmB4WrathAgainTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FWrath Scene = WrathAt(World, FVector::ZeroVector, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: a user and Burning Wrath"), Scene.IsReady())
		|| !TestTrue(TEXT("set-up: it is used"), Use(Scene.User, Scene.Skill)))
	{
		return false;
	}
	PressAgain(Scene.User, Scene.Skill);
	if (!TestFalse(TEXT("set-up: a second press turns it off"), Scene.Skill->IsActive()))
	{
		return false;
	}
	TestTrue(TEXT("IT TURNS ON AGAIN AT ONCE"), Use(Scene.User, Scene.Skill));
	TestEqual(TEXT("reserving 250 again"), Scene.System->AuraReservationOf(Scene.Skill), 250.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4WrathFollowsFireTest,
	"Cataclysm.DemonicDeliveryB4.HeldBurningWrathsBonusFollowsTheFire",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, turned on with nothing burning near it: no bonus. An enemy 5 m away set alight while it is on is counted
 * within the next second, and the bonus rises to match.
 */
bool FCataclysmB4WrathFollowsFireTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FWrath Scene = WrathAt(World, FVector::ZeroVector, /*bRow=*/true);
	ACataclysmEnemyCharacter* Nearby = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a user, Burning Wrath and an enemy"), Scene.IsReady() && Nearby)
		|| !TestTrue(TEXT("set-up: it is used"), Use(Scene.User, Scene.Skill)))
	{
		return false;
	}
	TestEqual(TEXT("set-up: nothing burns when it is turned on"), Scene.Skill->BurningEnemiesAtCast, 0);
	const float Before = Scene.Skill->GrantedIncrease;
	UCataclysmSkillEffects::ApplyBurn(Scene.User, Nearby, /*HitDamage=*/0.01f, /*bScalesWithInstigator=*/false,
									  /*bBurnIsDesigned=*/true);
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestEqual(TEXT("THE ENEMY SET ALIGHT WHILE IT IS ON IS COUNTED"), Scene.Skill->BurningEnemiesAtCast, 1);
	TestTrue(TEXT("AND THE BONUS RISES"), Scene.Skill->GrantedIncrease > Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4WrathNoRoomTest,
	"Cataclysm.DemonicDeliveryB4.WithNoRoomForTheReservationBurningWrathIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row and 800 of 1,000 mana already held, too little is left for the 250 it would reserve: it is refused and
 * reserves nothing.
 */
bool FCataclysmB4WrathNoRoomTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FWrath Scene = WrathAt(World, FVector::ZeroVector, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: a user and Burning Wrath"), Scene.IsReady()))
	{
		return false;
	}
	Scene.System->HoldAuraReservation(Scene.User, FGameplayAbilitySpecHandle(), 800.0f, /*bFromHealth=*/false);
	TestFalse(TEXT("WITH NO ROOM IT IS REFUSED"), Use(Scene.User, Scene.Skill));
	TestFalse(TEXT("it is not on"), Scene.Skill->IsActive());
	TestEqual(TEXT("and it reserves nothing of its own"), Scene.System->ManaReserved(), 800.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4WrathRepriceTest,
	"Cataclysm.DemonicDeliveryB4.ARepriceKeepsBurningWrathsAuraFigure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, on: the stat inputs set again, which reprices every reservation, leave it reserving 250 of 1,000. */
bool FCataclysmB4WrathRepriceTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FWrath Scene = WrathAt(World, FVector::ZeroVector, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: a user and Burning Wrath"), Scene.IsReady())
		|| !TestTrue(TEXT("set-up: it is used"), Use(Scene.User, Scene.Skill)))
	{
		return false;
	}
	Carry(Scene.User, {{UCataclysmSelfBuffSkill::BuffHeldAsAuraStat, 1.0f, WrathRowTags}});
	TestTrue(TEXT("set-up: it is still on"), Scene.Skill->IsActive());
	TestEqual(TEXT("A REPRICE KEEPS THE AURA SLOT'S 25%, 250"), Scene.System->AuraReservationOf(Scene.Skill), 250.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4WrathNoRowTest,
	"Cataclysm.DemonicDeliveryB4.WithoutTheRowBurningWrathIsTimedAndStartsItsCooldown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** CONTROL: Burning Wrath with no row starts its cooldown, reserves nothing, and ends after its 10 seconds. */
bool FCataclysmB4WrathNoRowTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FWrath Scene = WrathAt(World, FVector::ZeroVector, /*bRow=*/false);
	if (!TestTrue(TEXT("set-up: a user and Burning Wrath"), Scene.IsReady())
		|| !TestTrue(TEXT("set-up: it is used"), Use(Scene.User, Scene.Skill)))
	{
		return false;
	}
	TestFalse(TEXT("WITHOUT THE ROW IT IS NOT HELD"), Scene.Skill->IsHeldAsAura());
	TestTrue(TEXT("ITS COOLDOWN STARTS"), CoolingDown(Scene));
	TestEqual(TEXT("and it reserves nothing"), Scene.System->ManaReserved(), 0.0f, 0.01f);
	CataclysmTestWorld::RunClock(World, 10.5f);
	TestFalse(TEXT("AND IT ENDS AFTER ITS 10 SECONDS"), Scene.Skill->IsActive());
	return true;
}

// ==========================================================================
// Subjugate: DEM-STF-U-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4OldPackHoldsOffTest,
	"Cataclysm.DemonicDeliveryB4.ItsOldPackDoesNotChooseTheThrallForEightSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, a creature taken from pack 7: its mate, which stands 3 m from it and 6 m from the user, chooses the
 * user, at once and 7.5 seconds on.
 */
bool FCataclysmB4OldPackHoldsOffTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FTake Scene = TakeAt(*this, World, FVector::ZeroVector, /*bRow=*/true);
	if (!Scene.bTaken)
	{
		return false;
	}
	const AActor* AtOnce = ChoiceOf(Scene.Mate);
	AddInfo(FString::Printf(TEXT("the mate chooses %s at once"), *NameOf(AtOnce)));
	TestTrue(TEXT("ITS OLD PACK DOES NOT CHOOSE THE THRALL"), AtOnce == Scene.User);
	CataclysmTestWorld::RunClock(World, 7.5f);
	TestTrue(TEXT("NOR 7.5 SECONDS ON"), ChoiceOf(Scene.Mate) == Scene.User);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4OldPackAfterTest,
	"Cataclysm.DemonicDeliveryB4.AfterEightSecondsItsOldPackChoosesTheThrall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, 8.2 seconds after the take, the mate chooses the thrall, which stands nearer it than the user. */
bool FCataclysmB4OldPackAfterTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FTake Scene = TakeAt(*this, World, FVector::ZeroVector, /*bRow=*/true);
	if (!Scene.bTaken)
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 8.2f);
	const AActor* After = ChoiceOf(Scene.Mate);
	AddInfo(FString::Printf(TEXT("the mate chooses %s after 8.2 seconds"), *NameOf(After)));
	TestTrue(TEXT("AFTER 8 SECONDS ITS OLD PACK CHOOSES THE THRALL"), After == Scene.Thrall);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4OtherPackTest,
	"Cataclysm.DemonicDeliveryB4.AnotherPackChoosesTheThrallAtOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, a creature of pack 8 standing 3 m from the thrall and 4.2 m from the user chooses the thrall at once. */
bool FCataclysmB4OtherPackTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FTake Scene = TakeAt(*this, World, FVector::ZeroVector, /*bRow=*/true);
	if (!Scene.bTaken)
	{
		return false;
	}
	const AActor* Choice = ChoiceOf(Scene.Stranger);
	AddInfo(FString::Printf(TEXT("the stranger chooses %s"), *NameOf(Choice)));
	TestTrue(TEXT("ANOTHER PACK CHOOSES THE THRALL AT ONCE"), Choice == Scene.Thrall);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4NoPackTest,
	"Cataclysm.DemonicDeliveryB4.AThrallWithNoPackIsPassedOverByEveryPack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, a creature taken from no pack: the creatures of pack 7 and of pack 8 both choose the user. */
bool FCataclysmB4NoPackTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FTake Scene = TakeAt(*this, World, FVector::ZeroVector, /*bRow=*/true, /*ThrallPack=*/INDEX_NONE);
	if (!Scene.bTaken)
	{
		return false;
	}
	TestTrue(TEXT("A THRALL WITH NO PACK IS PASSED OVER BY PACK 7"), ChoiceOf(Scene.Mate) == Scene.User);
	TestTrue(TEXT("AND BY PACK 8"), ChoiceOf(Scene.Stranger) == Scene.User);
	return true;
}

// A NEIGHBOUR CHECK, NOT A PROOF OF THE ROW: it passes with or without Subjugate's old-pack row. It pins only that
// the row changes whom the old pack chooses and leaves the thrall's own blows landing on that pack.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4ThrallStrikesTest,
	"Cataclysm.DemonicDeliveryB4.TheThrallsBlowsOnItsOldPackLand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, while its old pack holds off, a blow of the thrall's on its mate lands. */
bool FCataclysmB4ThrallStrikesTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FTake Scene = TakeAt(*this, World, FVector::ZeroVector, /*bRow=*/true);
	if (!Scene.bTaken
		|| !TestTrue(TEXT("set-up: its old pack holds off"), ChoiceOf(Scene.Mate) == Scene.User))
	{
		return false;
	}
	const float MateWas = HealthOf(Scene.Mate);
	UCataclysmSkillEffects::ApplyHit(Scene.Thrall, Scene.Mate, 100.0f);
	TestTrue(TEXT("ITS BLOW ON ITS OLD PACK LANDS"), HealthOf(Scene.Mate) < MateWas);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB4SubjugateNoRowTest,
	"Cataclysm.DemonicDeliveryB4.WithoutTheRowItsOldPackChoosesTheThrallAtOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** CONTROL: the take with no row. Its mate chooses the thrall at once. */
bool FCataclysmB4SubjugateNoRowTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB4Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FTake Scene = TakeAt(*this, World, FVector::ZeroVector, /*bRow=*/false);
	if (!Scene.bTaken)
	{
		return false;
	}
	const AActor* Choice = ChoiceOf(Scene.Mate);
	AddInfo(FString::Printf(TEXT("the mate chooses %s with no row"), *NameOf(Choice)));
	TestTrue(TEXT("WITHOUT THE ROW ITS OLD PACK CHOOSES THE THRALL AT ONCE"), Choice == Scene.Thrall);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
