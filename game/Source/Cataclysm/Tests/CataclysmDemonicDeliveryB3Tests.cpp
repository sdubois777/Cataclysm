// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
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
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Demonic's third delivery batch, accepted by the coordinating session on 2026-12-18 (code only: no item rolls them until
 * the design workbook's rows are written):
 *
 * - DEM-HAM-H-1, "Enemies Molten Crush knocks back are thrown into one another: each one they land on takes 50% of the
 *   hit and is knocked back as well". `knockback_throws_into_others_percent`.
 * - DEM-AXE-P-6, "During your Butcher's Heat, kills no longer add time by themselves: each drops a burning cut, and
 *   walking over one within 5 seconds adds 2 seconds and 1% more". `kill_drops_a_cut_seconds`.
 * - DEM-SW-U-5, "Extinction puts every fire out into one enemy: the burning enemy with the most health takes the hit of
 *   every burn consumed, and the others take none". `consumed_into_one_enemy`.
 * - DEM-WHP-P-6, "While Coil of Embers lasts, an enemy projectile that comes within 3 meters of you is caught in the
 *   coils and thrown back at the nearest enemy within 15 meters for 40% weapon damage".
 *   `buff_catches_projectiles_metres`.
 * - DEM-STF-P-1, "Marking a quarry brings every creature you command to its side at once". `quarry_brings_commanded`.
 *
 * All under `Cataclysm.DemonicDeliveryB3.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row is
 * scoped by the skill's three tags, as the workbook's row will be. EVERY BODY IS A REAL CHARACTER, the user on the
 * players' side and the enemies on the monsters', each with no armour, evasion or block, so every blow lands and a loss
 * reads as what was sent. A skill used with no player controller is aimed along its user's facing, which is +X here.
 * `CataclysmDemonicDeliveryTests.cpp`'s helpers, in a namespace of this file's own, since a unity build joins .cpp files.
 * Criticals are pinned off after each world is made.
 */
namespace CataclysmDemonicDeliveryB3Test
{
	constexpr float M = 100.0f;
	constexpr float Health = 1000.0f;
	constexpr float LaneApart = 60.0f * M;

	/** Molten Crush, the Demonic Warhammer's heavy, verbatim, and its 300%. */
	constexpr const TCHAR* MoltenCrushCell = TEXT("Radius=3.5; Angle=80; Knockback=3; Burn=1");
	constexpr const TCHAR* MoltenCrushTags = TEXT("Item.Weapon.Warhammer, Element.Demonic, Type.Strike, Type.Melee, "
												  "Keyword.Stagger, Keyword.DoT.Burn, Keyword.CC, Slot.Heavy");
	constexpr const TCHAR* MoltenCrushRowTags = TEXT("Item.Weapon.Warhammer, Element.Demonic, Slot.Heavy");
	constexpr float MoltenCrushPercent = 300.0f;

	/** Butcher's Heat, the Demonic Axe's support, verbatim. */
	constexpr const TCHAR* ButchersHeatCell = TEXT("Duration=8; MoreDamagePer=1; DurationPer=1; ScalingSource=Kill");
	constexpr const TCHAR* ButchersHeatTags =
		TEXT("Item.Weapon.Axe, Element.Demonic, Type.Buff, Stat.Offense.Global, Trigger.OnKill, Slot.Support");
	constexpr const TCHAR* ButchersHeatRowTags = TEXT("Item.Weapon.Axe, Element.Demonic, Slot.Support");

	/** Extinction, the Demonic Sword's ultimate, verbatim, and its 350%. */
	constexpr const TCHAR* ExtinctionCell = TEXT("Radius=15; Angle=360; Burn=1; ConsumeBurn=1; IncreasedDamagePer=15; "
												 "ScalingSource=Consumed; MaxDamagePercent=500");
	constexpr const TCHAR* ExtinctionTags = TEXT("Item.Weapon.Sword, Element.Demonic, Type.AOE.PointBlank, Keyword.Consume, "
												 "Stat.Offense.Global, Keyword.DoT.Burn, Type.Melee, Slot.Ultimate");
	constexpr const TCHAR* ExtinctionRowTags = TEXT("Item.Weapon.Sword, Element.Demonic, Slot.Ultimate");
	constexpr float ExtinctionPercent = 350.0f;

	/** Coil of Embers, the Demonic Whip's support, verbatim. */
	constexpr const TCHAR* CoilCell = TEXT("Duration=10; Interval=1; Radius=3; RangeIncrease=30; Knockback=3");
	constexpr const TCHAR* CoilTags = TEXT("Item.Weapon.Whip, Element.Demonic, Type.Buff, Stat.Offense.Range, Keyword.CC, "
										   "Keyword.Stagger, Slot.Support");
	constexpr const TCHAR* CoilRowTags = TEXT("Item.Weapon.Whip, Element.Demonic, Slot.Support");

	/** Quarry, the Demonic Staff's support, verbatim. */
	constexpr const TCHAR* QuarryCell =
		TEXT("Range=15; MaxTargets=1; EffectDuration=12; Effect=Quarry; OnDeath=SpreadDebuff; OnDeathRange=8");
	constexpr const TCHAR* QuarryTags = TEXT("Item.Weapon.Staff, Element.Demonic, Type.Spell, Type.Debuff, Keyword.Summon, "
											 "Stat.Offense.Speed, Trigger.OnDeath, Type.Ranged, Slot.Support");
	constexpr const TCHAR* QuarryRowTags = TEXT("Item.Weapon.Staff, Element.Demonic, Slot.Support");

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

	ACataclysmEnemyCharacter* UserAt(UWorld* World, const FVector& Where)
	{
		return BodyAt(World, Where, ECataclysmTeam::Players);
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

	uint32 BlowsResolvedBy(const AActor* Actor)
	{
		const UCataclysmAbilitySystemComponent* System = SystemOf(Actor);
		return System ? System->GetResolvedHitStamp() : 0;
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

	bool Has(const AActor* Actor, const FGameplayTag& Tag)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System && Tag.IsValid() && System->HasMatchingGameplayTag(Tag);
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
	 * and the clock run the same sixtieth, until `Done` answers true or `Seconds` have passed. A shot fired during a step
	 * is stepped from the next one.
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

	/** A plain shot of `Shooter`'s, as an archer's arrow is fired: 30 cm, 1800 cm a second, 100% weapon damage. */
	ACataclysmProjectile* ShotOf(AActor* Shooter, const FVector& From, const FVector& To)
	{
		return ACataclysmProjectile::Fire(Shooter, From, To, /*InRadiusCm=*/30.0f, /*InSpeed=*/1800.0f, /*InPierce=*/0,
										  /*bInReturns=*/false, /*InDamagePercent=*/100.0f,
										  UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Projectile, Type.Ranged")),
										  /*bInBurns=*/false, /*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.0f,
										  /*InCritChancePercent=*/-1.0f, /*InSkillHealthCostPercent=*/-1.0f,
										  /*InFiringSkill=*/nullptr, /*bInQuickCast=*/true);
	}

	bool WasCaught(const ACataclysmProjectile* Shot)
	{
		return Shot && Shot->bFinished && FString(Shot->WhyItStopped()) == TEXT("a coil caught it");
	}

	/** A solid box, blocking everything, centred at `Centre` with these half extents. As `CataclysmClearsBodiesTests`. */
	AActor* WallAt(UWorld* World, const FVector& Centre, const FVector& HalfExtent)
	{
		AActor* Wall = World->SpawnActor<AActor>(Centre, FRotator::ZeroRotator);
		if (!Wall)
		{
			return nullptr;
		}
		UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
		Solid->InitBoxExtent(HalfExtent);
		Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Solid->SetCollisionObjectType(ECC_WorldStatic);
		Solid->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Solid);
		Solid->RegisterComponent();
		Wall->SetActorLocation(Centre);
		return Wall;
	}

	// ----------------------------------------------------------------------
	// Molten Crush
	// ----------------------------------------------------------------------

	/** What one crush down a line did: each enemy's loss and how far it moved, and what the skill sent. */
	struct FCrushLine
	{
		bool bRan = false;
		float LostA = 0.0f;
		float LostB = 0.0f;
		float LostC = 0.0f;
		float MovedA = 0.0f;
		float MovedB = 0.0f;
		float MovedC = 0.0f;
		int32 ChainedHits = 0;
		float BlowSent = 0.0f;
		float ChainedHit = 0.0f;
	};

	/**
	 * A user at `Origin` facing +X, and enemies in a line straight ahead of it: A 2 m away, inside the 3.5 m arc, B at
	 * `BAtMetres`, and C 8.5 m away, both beyond the arc. With `bWall`, a wall whose near face is 3.3 m out stands between A
	 * and B. One Molten Crush, its first swing connected.
	 */
	FCrushLine CrushALine(FAutomationTestBase& Test, UWorld* World, const FVector& Origin, bool bRow, bool bWall,
						  float BAtMetres = 5.0f)
	{
		FCrushLine Line;
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* A = EnemyAt(World, Origin + FVector(2.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* B = EnemyAt(World, Origin + FVector(BAtMetres * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* C = EnemyAt(World, Origin + FVector(8.5f * M, 0.0f, 0.0f));
		if (!Test.TestTrue(TEXT("set-up: a user and three enemies"), User && A && B && C))
		{
			return Line;
		}
		if (bWall && !Test.TestNotNull(TEXT("set-up: a wall"),
									   WallAt(World, Origin + FVector(3.5f * M, 0.0f, 0.0f), FVector(20.0f, 2.0f * M, 2.0f * M))))
		{
			return Line;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmSkillTemplate::KnockbackThrowsIntoOthersPercentStat, 50.0f, MoltenCrushRowTags}});
		}
		UCataclysmStrikeSkill* Crush = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, MoltenCrushCell, MoltenCrushTags, TEXT("Molten Crush"), MoltenCrushPercent);
		const FVector AWas = A->GetActorLocation();
		const FVector BWas = B->GetActorLocation();
		const FVector CWas = C->GetActorLocation();
		if (!Test.TestTrue(TEXT("set-up: Molten Crush is used"), Use(User, Crush))
			|| !Test.TestTrue(TEXT("set-up: its swing connects"),
							  RunUntil(World, [Crush]() { return Crush->SwingsMade > 0; }, 3.0f)))
		{
			return Line;
		}
		Line.bRan = true;
		Line.LostA = LostBy(A);
		Line.LostB = LostBy(B);
		Line.LostC = LostBy(C);
		Line.MovedA = Apart(A, AWas);
		Line.MovedB = Apart(B, BWas);
		Line.MovedC = Apart(C, CWas);
		Line.ChainedHits = Crush->ThrownIntoOthersStruck;
		Line.BlowSent = Crush->LastThrowingBlowSent;
		Line.ChainedHit = Crush->LastThrownIntoOthersHit;
		Test.AddInfo(FString::Printf(TEXT("MOLTEN CRUSH %s%s: A lost %.1f and moved %.1f cm; B lost %.1f and moved %.1f cm; "
										  "C lost %.1f and moved %.1f cm; %d chained hits of %.1f, from a blow that sent %.1f"),
									 bRow ? TEXT("row") : TEXT("control"), bWall ? TEXT(", wall") : TEXT(""), Line.LostA,
									 Line.MovedA, Line.LostB, Line.MovedB, Line.LostC, Line.MovedC, Line.ChainedHits,
									 Line.ChainedHit, Line.BlowSent));
		return Line;
	}

	// ----------------------------------------------------------------------
	// Butcher's Heat
	// ----------------------------------------------------------------------

	/** A user at `Origin` with Butcher's Heat running for half a second, and an enemy 5 m ahead to be killed. */
	struct FHeat
	{
		ACataclysmEnemyCharacter* User = nullptr;
		ACataclysmEnemyCharacter* Victim = nullptr;
		UCataclysmSelfBuffSkill* Heat = nullptr;
	};

	FHeat HeatAt(FAutomationTestBase& Test, UWorld* World, const FVector& Origin, bool bRow)
	{
		FHeat Made;
		Made.User = UserAt(World, Origin);
		Made.Victim = EnemyAt(World, Origin + FVector(5.0f * M, 0.0f, 0.0f));
		if (!Test.TestTrue(TEXT("set-up: a user and an enemy"), Made.User && Made.Victim))
		{
			return FHeat();
		}
		if (bRow)
		{
			Carry(Made.User, {{UCataclysmSelfBuffSkill::KillDropsACutSecondsStat, 5.0f, ButchersHeatRowTags}});
		}
		Made.Heat = Grant<UCataclysmSelfBuffSkill>(Made.User, ECataclysmAbilitySlot::Support, ButchersHeatCell,
												   ButchersHeatTags, TEXT("Butcher's Heat"));
		if (!Test.TestTrue(TEXT("set-up: Butcher's Heat is used"), Use(Made.User, Made.Heat)))
		{
			return FHeat();
		}
		CataclysmTestWorld::RunClock(World, 0.5f);
		if (!Test.TestTrue(TEXT("set-up: Butcher's Heat runs"), Made.Heat->IsActive()))
		{
			return FHeat();
		}
		return Made;
	}

	/** The enemy dies to the user, as `ACataclysmEnemyCharacter::HandleDeath` tells it, and its body is carried off. */
	void Kill(const FHeat& Heat)
	{
		UCataclysmSkillTemplate::NoteKill(Heat.User, Heat.Victim);
		Heat.Victim->SetActorLocation(Heat.Victim->GetActorLocation() + FVector(0.0f, 30.0f * M, 0.0f));
	}

	/** Put the user on the cut the last kill dropped. */
	void StepOntoTheCut(const FHeat& Heat)
	{
		Heat.User->SetActorLocation(FVector(Heat.Heat->LastCutAt.X, Heat.Heat->LastCutAt.Y,
											Heat.User->GetActorLocation().Z));
	}

	// ----------------------------------------------------------------------
	// Extinction
	// ----------------------------------------------------------------------

	/** Three burning enemies at different health, and what one Extinction did to each. */
	struct FExtinction
	{
		bool bRan = false;
		ACataclysmEnemyCharacter* Most = nullptr;
		ACataclysmEnemyCharacter* Least = nullptr;
		ACataclysmEnemyCharacter* Middle = nullptr;
		float LostMost = 0.0f;
		float LostLeast = 0.0f;
		float LostMiddle = 0.0f;
		uint32 BlowsOnMost = 0;
		uint32 BlowsOnLeast = 0;
		uint32 BlowsOnMiddle = 0;
		int32 OneHits = 0;
		const AActor* HitAlone = nullptr;
	};

	/**
	 * A user at `Origin`, and three enemies of 10,000 maximum health within its 15 m: the one with the MOST health left
	 * (10,000) the farthest, 6 m ahead; the LEAST (6,000) the nearest, 3 m ahead; and one between (8,000) 4.5 m out to the
	 * side. Each set alight by the user just before the strike with a burn of a hundredth, so no tick moves a figure, and
	 * the swing connects inside the burn's first second, so no tick resolves either. One Extinction.
	 */
	FExtinction ExtinguishThree(FAutomationTestBase& Test, UWorld* World, const FVector& Origin, bool bRow)
	{
		FExtinction Out;
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		Out.Most = EnemyAt(World, Origin + FVector(6.0f * M, 0.0f, 0.0f), 10000.0f);
		Out.Least = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f), 10000.0f);
		Out.Middle = EnemyAt(World, Origin + FVector(2.0f * M, 4.0f * M, 0.0f), 10000.0f);
		if (!Test.TestTrue(TEXT("set-up: a user and three enemies"), User && Out.Most && Out.Least && Out.Middle))
		{
			return Out;
		}
		SystemOf(Out.Least)->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 6000.0f);
		SystemOf(Out.Middle)->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 8000.0f);
		if (bRow)
		{
			Carry(User, {{UCataclysmSkillTemplate::ConsumedIntoOneEnemyStat, 1.0f, ExtinctionRowTags}});
		}
		UCataclysmStrikeSkill* Strike = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Ultimate, ExtinctionCell, ExtinctionTags, TEXT("Extinction"), ExtinctionPercent);
		if (!Test.TestNotNull(TEXT("set-up: Extinction is granted"), Strike))
		{
			return Out;
		}
		const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
		for (ACataclysmEnemyCharacter* Each : {Out.Most, Out.Least, Out.Middle})
		{
			UCataclysmSkillEffects::ApplyBurn(User, Each, /*HitDamage=*/0.01f, /*bScalesWithInstigator=*/false,
											  /*bBurnIsDesigned=*/true);
		}
		if (!Test.TestTrue(TEXT("set-up: all three burn"), Has(Out.Most, Burn) && Has(Out.Least, Burn) && Has(Out.Middle, Burn)))
		{
			return Out;
		}
		const float WasMost = HealthOf(Out.Most);
		const float WasLeast = HealthOf(Out.Least);
		const float WasMiddle = HealthOf(Out.Middle);
		const uint32 StampMost = BlowsResolvedBy(Out.Most);
		const uint32 StampLeast = BlowsResolvedBy(Out.Least);
		const uint32 StampMiddle = BlowsResolvedBy(Out.Middle);
		if (!Test.TestTrue(TEXT("set-up: Extinction is used"), Use(User, Strike))
			|| !Test.TestTrue(TEXT("set-up: its swing connects inside the burns' first second"),
							  RunUntil(World, [Strike]() { return Strike->SwingsMade > 0; }, 0.9f)))
		{
			return Out;
		}
		Out.bRan = true;
		Out.LostMost = WasMost - HealthOf(Out.Most);
		Out.LostLeast = WasLeast - HealthOf(Out.Least);
		Out.LostMiddle = WasMiddle - HealthOf(Out.Middle);
		Out.BlowsOnMost = BlowsResolvedBy(Out.Most) - StampMost;
		Out.BlowsOnLeast = BlowsResolvedBy(Out.Least) - StampLeast;
		Out.BlowsOnMiddle = BlowsResolvedBy(Out.Middle) - StampMiddle;
		Out.OneHits = Strike->ConsumedIntoOneHits;
		Out.HitAlone = Strike->ConsumedIntoOneLastTarget.Get();
		Test.AddInfo(FString::Printf(TEXT("EXTINCTION %s: most-health lost %.1f in %u blows, least-health %.1f in %u, the "
										  "middle %.1f in %u; %d one-enemy hits, on %s"),
									 bRow ? TEXT("row") : TEXT("control"), Out.LostMost, Out.BlowsOnMost, Out.LostLeast,
									 Out.BlowsOnLeast, Out.LostMiddle, Out.BlowsOnMiddle, Out.OneHits,
									 *GetNameSafe(Out.HitAlone)));
		return Out;
	}

	// ----------------------------------------------------------------------
	// Coil of Embers
	// ----------------------------------------------------------------------

	/** Coil of Embers on `Who`, with the row if asked, used; or null. */
	UCataclysmSelfBuffSkill* CoilOn(FAutomationTestBase& Test, const AActor* Who, bool bRow)
	{
		if (bRow)
		{
			Carry(Who, {{UCataclysmSelfBuffSkill::BuffCatchesProjectilesMetresStat, 3.0f, CoilRowTags}});
		}
		UCataclysmSelfBuffSkill* Coil =
			Grant<UCataclysmSelfBuffSkill>(Who, ECataclysmAbilitySlot::Support, CoilCell, CoilTags, TEXT("Coil of Embers"));
		if (!Test.TestTrue(TEXT("set-up: Coil of Embers is used"), Use(Who, Coil)) || !Coil->IsActive())
		{
			return nullptr;
		}
		return Coil;
	}

	/** A monster archer at `Where` with 100 attack damage, so its shot would harm what it reaches. */
	ACataclysmEnemyCharacter* ShooterAt(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Shooter = EnemyAt(World, Where);
		if (Shooter)
		{
			Shooter->SetAttackDamage(100.0f);
		}
		return Shooter;
	}

	// ----------------------------------------------------------------------
	// Quarry
	// ----------------------------------------------------------------------

	/** Three creatures of `Commander`'s, 30 m behind `Origin`, 2 m apart. */
	TArray<AActor*> ArmyOf(AActor* Commander, const FVector& Origin)
	{
		TArray<AActor*> Army;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Army.Add(ACataclysmMinion::Spawn(Commander, Origin + FVector(-30.0f * M, (Index - 1) * 2.0f * M, 0.0f),
											 /*Lifetime=*/600.0f, /*bBurns=*/false));
		}
		return Army;
	}

	/** Quarry on `User`, with the row if asked, or null. */
	UCataclysmDebuffSkill* QuarryOn(const AActor* User, bool bRow)
	{
		if (bRow)
		{
			Carry(User, {{UCataclysmDebuffSkill::QuarryBringsCommandedStat, 1.0f, QuarryRowTags}});
		}
		return Grant<UCataclysmDebuffSkill>(User, ECataclysmAbilitySlot::Support, QuarryCell, QuarryTags, TEXT("Quarry"));
	}
}

// ==========================================================================
// Molten Crush: DEM-HAM-H-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3KnockedBackStrikesTheOneBehindTest,
	"Cataclysm.DemonicDeliveryB3.AKnockedBackEnemyStrikesTheOneBehindItForHalfTheHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Three enemies in a line ahead of the user, only the first inside the crush. With the row, the second, which the first
 * is shoved into, loses health, and the hit it was sent is half of what the shoving blow sent. CONTROL, the same line
 * with no row in a second lane: the second loses nothing.
 */
bool FCataclysmB3KnockedBackStrikesTheOneBehindTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FCrushLine Row = CrushALine(*this, World, FVector::ZeroVector, /*bRow=*/true, /*bWall=*/false);
	const FCrushLine Control = CrushALine(*this, World, FVector(0.0f, LaneApart, 0.0f), /*bRow=*/false, /*bWall=*/false);
	if (!Row.bRan || !Control.bRan)
	{
		return false;
	}
	TestTrue(TEXT("set-up: the crush struck the first enemy"), Row.LostA > 0.0f && Row.BlowSent > 0.0f);
	TestTrue(TEXT("THE ENEMY THE FIRST WAS THROWN INTO LOSES HEALTH"), Row.LostB > 0.0f);
	TestEqual(TEXT("AND THE HIT IT WAS SENT IS HALF THE SHOVING BLOW'S"), Row.ChainedHit, Row.BlowSent * 0.5f, 0.01f);
	TestEqual(TEXT("control: with no row the second enemy loses nothing"), Control.LostB, 0.0f, 0.01f);
	TestEqual(TEXT("control: and no chained hit is struck"), Control.ChainedHits, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3StruckEnemyIsKnockedOnTest,
	"Cataclysm.DemonicDeliveryB3.TheEnemyItStrikesIsKnockedBackInTurnAndStrikesTheNext",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The same line, with the row: the second enemy is moved by the throw, and the third, which it is thrown into, loses what
 * the second lost (the same chained hit against the same defences) and moves in turn.
 */
bool FCataclysmB3StruckEnemyIsKnockedOnTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FCrushLine Row = CrushALine(*this, World, FVector::ZeroVector, /*bRow=*/true, /*bWall=*/false);
	if (!Row.bRan)
	{
		return false;
	}
	TestTrue(TEXT("THE SECOND ENEMY IS KNOCKED BACK IN TURN"), Row.MovedB > 1.0f * M);
	TestTrue(TEXT("THE THIRD, WHICH IT WAS THROWN INTO, LOSES HEALTH"), Row.LostC > 0.0f);
	TestEqual(TEXT("AND LOSES WHAT THE SECOND LOST: THE SAME HALF OF THE ONE BLOW"), Row.LostC, Row.LostB, 0.5f);
	TestTrue(TEXT("AND MOVES IN TURN"), Row.MovedC > 1.0f * M);
	TestEqual(TEXT("two chained hits, one on each"), Row.ChainedHits, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3NoEnemyStruckTwiceTest,
	"Cataclysm.DemonicDeliveryB3.NoEnemyIsStruckTwiceByOneCrush",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two enemies side by side inside the crush, 3 m ahead and 1 m apart, and a third 5.5 m ahead between their lines, which
 * nothing can knock back. Both are shoved past it, and each path touches it (checked with the skill's own measure, from
 * where each stood), yet it takes one chained hit and not two. This is the proof that the once-per-use record is kept.
 */
bool FCataclysmB3NoEnemyStruckTwiceTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Left = EnemyAt(World, FVector(3.0f * M, -0.5f * M, 0.0f));
	ACataclysmEnemyCharacter* Right = EnemyAt(World, FVector(3.0f * M, 0.5f * M, 0.0f));
	ACataclysmEnemyCharacter* Crossed = EnemyAt(World, FVector(5.5f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a user and three enemies"), User && Left && Right && Crossed))
	{
		return false;
	}
	Carry(User, {{UCataclysmSkillTemplate::KnockbackThrowsIntoOthersPercentStat, 50.0f, MoltenCrushRowTags}});
	Carry(Crossed, {{UCataclysmSkillEffects::KnockbackSuppressedStat, 1.0f, TEXT("")}});
	UCataclysmStrikeSkill* Crush = Grant<UCataclysmStrikeSkill>(
		User, ECataclysmAbilitySlot::Heavy, MoltenCrushCell, MoltenCrushTags, TEXT("Molten Crush"), MoltenCrushPercent);
	const FVector LeftWas = Left->GetActorLocation();
	const FVector RightWas = Right->GetActorLocation();
	const FVector CrossedWas = Crossed->GetActorLocation();
	if (!TestTrue(TEXT("set-up: Molten Crush is used"), Use(User, Crush))
		|| !TestTrue(TEXT("set-up: its swing connects"), RunUntil(World, [Crush]() { return Crush->SwingsMade > 0; }, 3.0f)))
	{
		return false;
	}
	const TArray<AActor*> LeftLandedOn = UCataclysmSkillTemplate::EnemiesAMoveLandedOn(User, Left, LeftWas);
	const TArray<AActor*> RightLandedOn = UCataclysmSkillTemplate::EnemiesAMoveLandedOn(User, Right, RightWas);
	AddInfo(FString::Printf(TEXT("left lost %.1f and moved %.1f cm; right lost %.1f and moved %.1f cm; the crossed one "
								 "lost %.1f and moved %.1f cm; %d chained hits"),
							LostBy(Left), Apart(Left, LeftWas), LostBy(Right), Apart(Right, RightWas), LostBy(Crossed),
							Apart(Crossed, CrossedWas), Crush->ThrownIntoOthersStruck));
	TestTrue(TEXT("set-up: the crush struck both of the pair"), LostBy(Left) > 0.0f && LostBy(Right) > 0.0f);
	TestTrue(TEXT("set-up: the left one's shove crossed the third"), LeftLandedOn.Contains(Crossed));
	TestTrue(TEXT("set-up: the right one's shove crossed the third"), RightLandedOn.Contains(Crossed));
	TestTrue(TEXT("set-up: nothing moved the third"), Apart(Crossed, CrossedWas) < 5.0f);
	TestTrue(TEXT("the third was struck by the chain"), LostBy(Crossed) > 0.0f);
	TestEqual(TEXT("ONCE, NOT TWICE: one chained hit in the whole crush"), Crush->ThrownIntoOthersStruck, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3WallShortenedShoveTest,
	"Cataclysm.DemonicDeliveryB3.AWallShortenedShoveSweepsOnlyThePathItMoved",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, an enemy 2 m ahead is shoved toward one 4.5 m ahead, and a wall stands between them: the shove stops at
 * the wall and the enemy beyond it loses nothing. CONTROL, the same line without the wall in a second lane: the shove
 * reaches the enemy at 4.5 m and it is struck, so it is the wall-shortened path that spares it.
 */
bool FCataclysmB3WallShortenedShoveTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FCrushLine Walled = CrushALine(*this, World, FVector::ZeroVector, /*bRow=*/true, /*bWall=*/true, 4.5f);
	const FCrushLine Open = CrushALine(*this, World, FVector(0.0f, LaneApart, 0.0f), /*bRow=*/true, /*bWall=*/false, 4.5f);
	if (!Walled.bRan || !Open.bRan)
	{
		return false;
	}
	TestTrue(TEXT("set-up: the wall cut the shove short of its 3 m"), Walled.MovedA < 1.5f * M);
	TestEqual(TEXT("THE ENEMY BEYOND THE WALL-SHORTENED END LOSES NOTHING"), Walled.LostB, 0.0f, 0.01f);
	TestEqual(TEXT("and no chained hit is struck"), Walled.ChainedHits, 0);
	TestTrue(TEXT("control: with no wall the same shove strikes it"), Open.LostB > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3CrushControlTest,
	"Cataclysm.DemonicDeliveryB3.WithNoRowMoltenCrushMovesTheFirstEnemyAndLeavesTheOthersWhole",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL: the line with no row, and with the row scoped to the Demonic Warhammer's special slot instead. The first enemy
 * is struck and shoved; the second and third lose nothing and do not move.
 */
bool FCataclysmB3CrushControlTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FCrushLine Control = CrushALine(*this, World, FVector::ZeroVector, /*bRow=*/false, /*bWall=*/false);
	if (!Control.bRan)
	{
		return false;
	}
	TestTrue(TEXT("the first enemy is struck"), Control.LostA > 0.0f);
	TestTrue(TEXT("and shoved"), Control.MovedA > 1.0f * M);
	TestEqual(TEXT("THE SECOND LOSES NOTHING"), Control.LostB, 0.0f, 0.01f);
	TestEqual(TEXT("THE THIRD LOSES NOTHING"), Control.LostC, 0.0f, 0.01f);
	TestTrue(TEXT("and the third does not move"), Control.MovedC < 5.0f);

	// AND A ROW ON ANOTHER SLOT DOES NOT REACH MOLTEN CRUSH.
	const FVector Origin(0.0f, LaneApart, 0.0f);
	ACataclysmEnemyCharacter* User = UserAt(World, Origin);
	ACataclysmEnemyCharacter* A = EnemyAt(World, Origin + FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* B = EnemyAt(World, Origin + FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a user and two enemies"), User && A && B))
	{
		return false;
	}
	Carry(User, {{UCataclysmSkillTemplate::KnockbackThrowsIntoOthersPercentStat, 50.0f,
				  TEXT("Item.Weapon.Warhammer, Element.Demonic, Slot.Special")}});
	UCataclysmStrikeSkill* Crush = Grant<UCataclysmStrikeSkill>(
		User, ECataclysmAbilitySlot::Heavy, MoltenCrushCell, MoltenCrushTags, TEXT("Molten Crush"), MoltenCrushPercent);
	if (!TestTrue(TEXT("set-up: Molten Crush is used"), Use(User, Crush))
		|| !TestTrue(TEXT("set-up: its swing connects"), RunUntil(World, [Crush]() { return Crush->SwingsMade > 0; }, 3.0f)))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the first enemy is struck"), LostBy(A) > 0.0f);
	TestEqual(TEXT("A ROW ON THE SPECIAL SLOT THROWS NOBODY"), LostBy(B), 0.0f, 0.01f);
	return true;
}

// ==========================================================================
// Butcher's Heat: DEM-AXE-P-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3KillAddsNothingUntilTheCutTest,
	"Cataclysm.DemonicDeliveryB3.AKillWithTheRowAddsNoTimeAndNoBonusUntilItsCutIsTaken",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A kill 5 m from the user, well beyond the cut's reach. With the row: the buff's time left and its bonus are unchanged
 * and a cut lies where the enemy died. CONTROL, no row, in a second lane: the same kill adds 1 second and 1% at once.
 */
bool FCataclysmB3KillAddsNothingUntilTheCutTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FHeat Heat = HeatAt(*this, World, FVector(0.0f, LaneApart * Lane, 0.0f), bRow);
		if (!Heat.Heat)
		{
			return false;
		}
		const FVector DiedAt = Heat.Victim->GetActorLocation();
		const float Left = Heat.Heat->SecondsLeft();
		Kill(Heat);
		CataclysmTestWorld::RunClock(World, 0.15f);
		AddInfo(FString::Printf(TEXT("BUTCHER'S HEAT %s: %.2f s left before the kill, %.2f s after 0.15 s; %d kills counted, "
									 "%.1f%% granted, %d cuts held"),
								bRow ? TEXT("row") : TEXT("control"), Left, Heat.Heat->SecondsLeft(),
								Heat.Heat->KillsCounted, Heat.Heat->GrantedIncrease, Heat.Heat->CutsHeld()));
		if (bRow)
		{
			TestEqual(TEXT("THE KILL ADDS NO TIME BY ITSELF"), Heat.Heat->SecondsLeft(), Left - 0.15f, 0.06f);
			TestEqual(TEXT("AND COUNTS NO KILL"), Heat.Heat->KillsCounted, 0);
			TestEqual(TEXT("AND GRANTS NO BONUS"), Heat.Heat->GrantedIncrease, 0.0f, 0.01f);
			TestEqual(TEXT("IT DROPS ONE CUT"), Heat.Heat->CutsHeld(), 1);
			TestTrue(TEXT("WHERE THE ENEMY DIED"), FVector::Dist2D(Heat.Heat->LastCutAt, DiedAt) < 1.0f);
		}
		else
		{
			TestEqual(TEXT("control: the kill adds a second at once"), Heat.Heat->SecondsLeft(), Left - 0.15f + 1.0f, 0.06f);
			TestEqual(TEXT("control: and counts one kill"), Heat.Heat->KillsCounted, 1);
			TestEqual(TEXT("control: and grants 1%"), Heat.Heat->GrantedIncrease, 1.0f, 0.01f);
			TestEqual(TEXT("control: and drops no cut"), Heat.Heat->CutsHeld(), 0);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3WalkingOverTheCutTest,
	"Cataclysm.DemonicDeliveryB3.WalkingOverTheCutAddsTwoSecondsAndOnePercent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row: a kill, then the user steps onto its cut. The buff gains 2 seconds and 1%, and the cut is gone. */
bool FCataclysmB3WalkingOverTheCutTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FHeat Heat = HeatAt(*this, World, FVector::ZeroVector, /*bRow=*/true);
	if (!Heat.Heat)
	{
		return false;
	}
	Kill(Heat);
	CataclysmTestWorld::RunClock(World, 0.15f);
	if (!TestEqual(TEXT("set-up: a cut lies untaken"), Heat.Heat->CutsHeld(), 1))
	{
		return false;
	}
	StepOntoTheCut(Heat);
	const float Left = Heat.Heat->SecondsLeft();
	CataclysmTestWorld::RunClock(World, 0.15f);
	AddInfo(FString::Printf(TEXT("%.2f s left on stepping onto the cut, %.2f s 0.15 s later; %d kills counted, %.1f%%"),
							Left, Heat.Heat->SecondsLeft(), Heat.Heat->KillsCounted, Heat.Heat->GrantedIncrease));
	TestEqual(TEXT("WALKING OVER THE CUT ADDS 2 SECONDS"), Heat.Heat->SecondsLeft(), Left - 0.15f + 2.0f, 0.06f);
	TestEqual(TEXT("AND 1% MORE"), Heat.Heat->GrantedIncrease, 1.0f, 0.01f);
	TestEqual(TEXT("as one kill counted"), Heat.Heat->KillsCounted, 1);
	TestEqual(TEXT("and the cut is taken"), Heat.Heat->CutsHeld(), 0);
	TestEqual(TEXT("once"), Heat.Heat->CutsTaken, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3EachCutIsDrawnTest,
	"Cataclysm.DemonicDeliveryB3.EachCutIsDrawnWhereItLiesUntilItIsTakenOrGone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: each cut is drawn as a gold ring of the pick-up reach where it lies, and the ring is taken away when
 * the cut is taken, when its 5 seconds are up, and when the buff ends. Ruled by the coordinating session 2026-12-18.
 */
bool FCataclysmB3EachCutIsDrawnTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FHeat Heat = HeatAt(*this, World, FVector::ZeroVector, /*bRow=*/true);
	if (!Heat.Heat)
	{
		return false;
	}

	// TAKEN: the ring is there while the cut is, and gone with it.
	Kill(Heat);
	TArray<ACataclysmTelegraphMarker*> Marks = Heat.Heat->CutMarks();
	if (!TestEqual(TEXT("A CUT IS DRAWN"), Marks.Num(), 1) || !TestNotNull(TEXT("its ring"), Marks[0]))
	{
		return false;
	}
	const TWeakObjectPtr<ACataclysmTelegraphMarker> Taken(Marks[0]);
	TestTrue(TEXT("as a ring that warns of nothing"), Marks[0]->bIsAuraRing && !Marks[0]->bIsGroundHazard);
	TestEqual(TEXT("in the cut's gold"), Marks[0]->AuraColourHex,
			  FString(UCataclysmSelfBuffSkill::CutMarkColourHex));
	TestEqual(TEXT("of the pick-up reach"), Marks[0]->RadiusCm, UCataclysmSelfBuffSkill::CutPickUpCm);
	TestEqual(TEXT("where the cut lies"), FVector::Dist2D(Marks[0]->GetActorLocation(), Heat.Heat->LastCutAt), 0.0,
			  1.0);
	CataclysmTestWorld::RunClock(World, 0.15f);
	TestTrue(TEXT("set-up: the cut still lies untaken"), Heat.Heat->CutsHeld() == 1 && Taken.IsValid());
	StepOntoTheCut(Heat);
	CataclysmTestWorld::RunClock(World, 0.15f);
	TestEqual(TEXT("set-up: the cut is taken"), Heat.Heat->CutsTaken, 1);
	TestFalse(TEXT("THE RING IS GONE WHEN THE CUT IS TAKEN"), Taken.IsValid());

	// GONE: a cut left for its 5 seconds takes its ring with it.
	Heat.User->SetActorLocation(Heat.User->GetActorLocation() + FVector(0.0f, -30.0f * M, 0.0f));
	Heat.Victim->SetActorLocation(Heat.User->GetActorLocation() + FVector(5.0f * M, 0.0f, 0.0f));
	Kill(Heat);
	Marks = Heat.Heat->CutMarks();
	if (!TestEqual(TEXT("set-up: a second cut is drawn"), Marks.Num(), 1))
	{
		return false;
	}
	const TWeakObjectPtr<ACataclysmTelegraphMarker> LeftLying(Marks[0]);
	CataclysmTestWorld::RunClock(World, 4.8f);
	TestTrue(TEXT("at 4.8 seconds the ring is still there"), Heat.Heat->CutsHeld() == 1 && LeftLying.IsValid());
	CataclysmTestWorld::RunClock(World, 0.4f);
	TestTrue(TEXT("set-up: the buff still runs"), Heat.Heat->IsActive());
	TestEqual(TEXT("set-up: the cut is gone"), Heat.Heat->CutsHeld(), 0);
	TestFalse(TEXT("THE RING IS GONE WHEN THE CUT'S TIME IS UP"), LeftLying.IsValid());

	// ENDED: the buff's end takes every ring.
	Heat.Victim->SetActorLocation(Heat.User->GetActorLocation() + FVector(5.0f * M, 0.0f, 0.0f));
	Kill(Heat);
	Marks = Heat.Heat->CutMarks();
	if (!TestEqual(TEXT("set-up: a third cut is drawn"), Marks.Num(), 1))
	{
		return false;
	}
	const TWeakObjectPtr<ACataclysmTelegraphMarker> AtTheEnd(Marks[0]);
	TestTrue(TEXT("set-up: the buff ends"), RunUntil(World, [&Heat]() { return !Heat.Heat->IsActive(); }, 10.0f));
	TestFalse(TEXT("THE RING IS GONE WHEN THE BUFF ENDS"), AtTheEnd.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3CutGoesAfterFiveSecondsTest,
	"Cataclysm.DemonicDeliveryB3.ACutNotTakenWithinFiveSecondsIsGone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row: a kill, then 5.2 seconds away from its cut. The cut is gone; stepping where it lay then adds nothing. */
bool FCataclysmB3CutGoesAfterFiveSecondsTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FHeat Heat = HeatAt(*this, World, FVector::ZeroVector, /*bRow=*/true);
	if (!Heat.Heat)
	{
		return false;
	}
	Kill(Heat);
	CataclysmTestWorld::RunClock(World, 4.8f);
	TestEqual(TEXT("set-up: at 4.8 seconds the cut still lies there"), Heat.Heat->CutsHeld(), 1);
	CataclysmTestWorld::RunClock(World, 0.4f);
	TestTrue(TEXT("set-up: the buff still runs"), Heat.Heat->IsActive());
	TestEqual(TEXT("A CUT NOT TAKEN WITHIN 5 SECONDS IS GONE"), Heat.Heat->CutsHeld(), 0);
	StepOntoTheCut(Heat);
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestEqual(TEXT("AND STEPPING WHERE IT LAY COUNTS NOTHING"), Heat.Heat->KillsCounted, 0);
	TestEqual(TEXT("and takes nothing"), Heat.Heat->CutsTaken, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3EachCutTakenOnceTest,
	"Cataclysm.DemonicDeliveryB3.EachCutIsTakenOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row: the user stands on a cut for a whole second. It adds 2 seconds and one kill, once. */
bool FCataclysmB3EachCutTakenOnceTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FHeat Heat = HeatAt(*this, World, FVector::ZeroVector, /*bRow=*/true);
	if (!Heat.Heat)
	{
		return false;
	}
	Kill(Heat);
	StepOntoTheCut(Heat);
	const float Left = Heat.Heat->SecondsLeft();
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("STANDING ON IT FOR A SECOND ADDS 2 SECONDS ONCE"), Heat.Heat->SecondsLeft(), Left - 1.0f + 2.0f, 0.06f);
	TestEqual(TEXT("AND ONE KILL"), Heat.Heat->KillsCounted, 1);
	TestEqual(TEXT("one cut taken"), Heat.Heat->CutsTaken, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3CutsEndWithTheBuffTest,
	"Cataclysm.DemonicDeliveryB3.CutsEndWithTheBuff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: a kill 7 seconds into the 8 second buff, so its cut would last past the buff's end. When the buff ends
 * the cut is gone, and stepping where it lay afterwards counts nothing.
 */
bool FCataclysmB3CutsEndWithTheBuffTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FHeat Heat = HeatAt(*this, World, FVector::ZeroVector, /*bRow=*/true);
	if (!Heat.Heat)
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 6.5f);
	if (!TestTrue(TEXT("set-up: the buff still runs at 7 seconds"), Heat.Heat->IsActive()))
	{
		return false;
	}
	Kill(Heat);
	TestEqual(TEXT("set-up: a cut lies there"), Heat.Heat->CutsHeld(), 1);
	TestTrue(TEXT("set-up: the buff ends"), RunUntil(World, [&Heat]() { return !Heat.Heat->IsActive(); }, 2.0f));
	TestEqual(TEXT("THE CUTS END WITH THE BUFF"), Heat.Heat->CutsHeld(), 0);
	StepOntoTheCut(Heat);
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestEqual(TEXT("and stepping where it lay counts nothing"), Heat.Heat->KillsCounted, 0);
	TestEqual(TEXT("and takes nothing"), Heat.Heat->CutsTaken, 0);
	return true;
}

// ==========================================================================
// Extinction: DEM-SW-U-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3MostHealthTakesTheSumTest,
	"Cataclysm.DemonicDeliveryB3.TheBurningEnemyWithTheMostHealthTakesTheSumAndTheOthersTakeNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Three burning enemies at 10,000, 8,000 and 6,000 health, the one with the most the farthest. With the row it alone
 * loses health, three times what each of the three loses in the CONTROL lane with no row; the other two lose nothing.
 */
bool FCataclysmB3MostHealthTakesTheSumTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FExtinction Row = ExtinguishThree(*this, World, FVector::ZeroVector, /*bRow=*/true);
	const FExtinction Control = ExtinguishThree(*this, World, FVector(0.0f, LaneApart, 0.0f), /*bRow=*/false);
	if (!Row.bRan || !Control.bRan)
	{
		return false;
	}
	const float EachInControl = Control.LostMost;
	TestTrue(TEXT("set-up: in the control each of the three is struck alike"),
			 EachInControl > 0.0f && FMath::IsNearlyEqual(Control.LostLeast, EachInControl, 0.5f)
				 && FMath::IsNearlyEqual(Control.LostMiddle, EachInControl, 0.5f));
	TestTrue(TEXT("THE ONE WITH THE MOST HEALTH IS THE ONE STRUCK"), Row.HitAlone == Row.Most);
	TestEqual(TEXT("IT TAKES THE HIT OF EVERY BURN CONSUMED: THREE TIMES EACH CONTROL HIT"), Row.LostMost,
			  3.0f * EachInControl, 1.0f);
	TestEqual(TEXT("THE ONE WITH THE LEAST TAKES NOTHING"), Row.LostLeast, 0.0f, 0.01f);
	TestEqual(TEXT("THE ONE BETWEEN TAKES NOTHING"), Row.LostMiddle, 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3EveryBurnIsPutOutTest,
	"Cataclysm.DemonicDeliveryB3.EveryBurnInReachIsStillPutOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, every burn in reach still goes out: the two enemies not struck no longer burn, and the one struck took
 * the hit of all three burns, which it could only have done if all three were consumed.
 */
bool FCataclysmB3EveryBurnIsPutOutTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FExtinction Row = ExtinguishThree(*this, World, FVector::ZeroVector, /*bRow=*/true);
	const FExtinction Control = ExtinguishThree(*this, World, FVector(0.0f, LaneApart, 0.0f), /*bRow=*/false);
	if (!Row.bRan || !Control.bRan)
	{
		return false;
	}
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	TestFalse(TEXT("THE LEAST-HEALTH ENEMY'S FIRE IS OUT"), Has(Row.Least, Burn));
	TestFalse(TEXT("THE MIDDLE ENEMY'S FIRE IS OUT"), Has(Row.Middle, Burn));
	TestEqual(TEXT("AND ALL THREE WERE CONSUMED: the one struck took three burns' worth"), Row.LostMost,
			  3.0f * Control.LostMost, 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3OneHitNotThreeTest,
	"Cataclysm.DemonicDeliveryB3.TheOneEnemyTakesOneHitNotThree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, the one enemy struck resolves one blow in the strike, not three, and the use deals one such hit. */
bool FCataclysmB3OneHitNotThreeTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FExtinction Row = ExtinguishThree(*this, World, FVector::ZeroVector, /*bRow=*/true);
	if (!Row.bRan)
	{
		return false;
	}
	TestEqual(TEXT("ONE BLOW RESOLVED ON THE ONE ENEMY"), static_cast<int32>(Row.BlowsOnMost), 1);
	TestEqual(TEXT("none on the others"), static_cast<int32>(Row.BlowsOnLeast + Row.BlowsOnMiddle), 0);
	TestEqual(TEXT("one hit of the gathered fires in the use"), Row.OneHits, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3SurvivorIsRelitTest,
	"Cataclysm.DemonicDeliveryB3.ASurvivingTargetIsRelitAndTheOthersAreNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, the enemy struck survives (10,000 health) and is set alight again; the other two are not, their fire
 * having gone into it. CONTROL, no row: all three survive and all three are set alight again.
 */
bool FCataclysmB3SurvivorIsRelitTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FExtinction Row = ExtinguishThree(*this, World, FVector::ZeroVector, /*bRow=*/true);
	const FExtinction Control = ExtinguishThree(*this, World, FVector(0.0f, LaneApart, 0.0f), /*bRow=*/false);
	if (!Row.bRan || !Control.bRan)
	{
		return false;
	}
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	TestTrue(TEXT("set-up: the one struck survives"), HealthOf(Row.Most) > 0.0f);
	TestTrue(TEXT("THE ENEMY WITH THE MOST HEALTH IS SET ALIGHT AGAIN"), Has(Row.Most, Burn));
	TestFalse(TEXT("THE LEAST-HEALTH ENEMY IS NOT"), Has(Row.Least, Burn));
	TestFalse(TEXT("THE MIDDLE ENEMY IS NOT"), Has(Row.Middle, Burn));
	TestTrue(TEXT("control: with no row all three are set alight again"),
			 Has(Control.Most, Burn) && Has(Control.Least, Burn) && Has(Control.Middle, Burn));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3ExtinctionControlTest,
	"Cataclysm.DemonicDeliveryB3.WithNoRowExtinctionStrikesEveryBurningEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** CONTROL: with no row, each of the three burning enemies is struck once, alike, and no one-enemy hit is dealt. */
bool FCataclysmB3ExtinctionControlTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FExtinction Control = ExtinguishThree(*this, World, FVector::ZeroVector, /*bRow=*/false);
	if (!Control.bRan)
	{
		return false;
	}
	TestTrue(TEXT("ALL THREE ARE STRUCK"), Control.LostMost > 0.0f && Control.LostLeast > 0.0f && Control.LostMiddle > 0.0f);
	TestEqual(TEXT("each once"),
			  static_cast<int32>(Control.BlowsOnMost + Control.BlowsOnLeast + Control.BlowsOnMiddle), 3);
	TestEqual(TEXT("and no one-enemy hit"), Control.OneHits, 0);
	return true;
}

// ==========================================================================
// Coil of Embers: DEM-WHP-P-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3ShotCaughtHarmsNobodyTest,
	"Cataclysm.DemonicDeliveryB3.AnEnemyShotWithinThreeMetresIsCaughtAndHarmsNobody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, an archer 10 m ahead shoots at the user. The shot is caught within 3 m of the user, ends there for the
 * coil's reason, and the user loses nothing.
 */
bool FCataclysmB3ShotCaughtHarmsNobodyTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Shooter = ShooterAt(World, FVector(10.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a user and an archer"), User && Shooter))
	{
		return false;
	}
	UCataclysmSelfBuffSkill* Coil = CoilOn(*this, User, /*bRow=*/true);
	ACataclysmProjectile* Shot = ShotOf(Shooter, Shooter->GetActorLocation(), User->GetActorLocation());
	if (!TestNotNull(TEXT("set-up: Coil of Embers runs"), Coil) || !TestNotNull(TEXT("set-up: the archer shoots"), Shot))
	{
		return false;
	}
	StepEveryShotUntil(World, [Shot]() { return Shot->bFinished; }, 1.5f);
	AddInfo(FString::Printf(TEXT("the shot stopped %.1f cm from the user because %s; the user lost %.1f"),
							Apart(Shot, User->GetActorLocation()), Shot->WhyItStopped(), LostBy(User)));
	TestTrue(TEXT("THE SHOT IS CAUGHT"), WasCaught(Shot));
	TestTrue(TEXT("WITHIN 3 METRES OF THE USER"), Apart(Shot, User->GetActorLocation()) <= 3.0f * M + 1.0f);
	TestEqual(TEXT("one shot caught"), Coil->ShotsCaught, 1);
	TestEqual(TEXT("AND THE USER LOSES NOTHING"), LostBy(User), 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3CaughtShotGoesToTheNearestTest,
	"Cataclysm.DemonicDeliveryB3.TheCaughtShotIsThrownAtTheNearestEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, an archer 10 m ahead shoots at the user, and another enemy stands 4 m off to the side of where the shot
 * is caught, nearer it than the archer. The shot thrown back strikes that nearer enemy, and not the archer.
 */
bool FCataclysmB3CaughtShotGoesToTheNearestTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Shooter = ShooterAt(World, FVector(10.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Near = EnemyAt(World, FVector(2.5f * M, 4.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user, an archer and a nearer enemy"), User && Shooter && Near))
	{
		return false;
	}
	UCataclysmSelfBuffSkill* Coil = CoilOn(*this, User, /*bRow=*/true);
	ACataclysmProjectile* Shot = ShotOf(Shooter, Shooter->GetActorLocation(), User->GetActorLocation());
	if (!TestNotNull(TEXT("set-up: Coil of Embers runs"), Coil) || !TestNotNull(TEXT("set-up: the archer shoots"), Shot))
	{
		return false;
	}
	StepEveryShotUntil(World, [Near]() { return LostBy(Near) > 0.0f; }, 2.0f);
	AddInfo(FString::Printf(TEXT("%d caught, %d thrown back; the nearer enemy lost %.1f, the archer %.1f, the user %.1f"),
							Coil->ShotsCaught, Coil->ShotsThrownBack.Num(), LostBy(Near), LostBy(Shooter), LostBy(User)));
	TestTrue(TEXT("set-up: the shot was caught"), WasCaught(Shot));
	TestEqual(TEXT("one shot thrown back"), Coil->ShotsThrownBack.Num(), 1);
	TestTrue(TEXT("THE NEARER ENEMY IS STRUCK"), LostBy(Near) > 0.0f);
	TestEqual(TEXT("THE ARCHER, FARTHER, IS NOT"), LostBy(Shooter), 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3ShotBeyondIsNotCaughtTest,
	"Cataclysm.DemonicDeliveryB3.AShotBeyondThreeMetresIsNotCaught",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, an archer's shot passes 4 m to the user's side. It flies past uncaught. */
bool FCataclysmB3ShotBeyondIsNotCaughtTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Shooter = ShooterAt(World, FVector(10.0f * M, 4.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user and an archer"), User && Shooter))
	{
		return false;
	}
	UCataclysmSelfBuffSkill* Coil = CoilOn(*this, User, /*bRow=*/true);
	ACataclysmProjectile* Shot =
		ShotOf(Shooter, Shooter->GetActorLocation(), Shooter->GetActorLocation() + FVector(-20.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: Coil of Embers runs"), Coil) || !TestNotNull(TEXT("set-up: the archer shoots"), Shot))
	{
		return false;
	}
	StepEveryShotUntil(World, [Shot]() { return Shot->bFinished || Shot->GetActorLocation().X < -2.0f * M; }, 1.5f);
	TestTrue(TEXT("set-up: the shot flew past the user"), Shot->GetActorLocation().X < -2.0f * M);
	TestFalse(TEXT("A SHOT 4 M AWAY IS NOT CAUGHT"), WasCaught(Shot));
	TestEqual(TEXT("none caught"), Coil->ShotsCaught, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3OwnShotsNeverCaughtTest,
	"Cataclysm.DemonicDeliveryB3.TheCastersOwnShotsAreNeverCaught",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row, the user's own shot and an ally's, both fired from within 3 m of it, fly on uncaught. */
bool FCataclysmB3OwnShotsNeverCaughtTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Ally = UserAt(World, FVector(0.0f, 1.5f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user and an ally"), User && Ally))
	{
		return false;
	}
	UCataclysmSelfBuffSkill* Coil = CoilOn(*this, User, /*bRow=*/true);
	ACataclysmProjectile* Own = ShotOf(User, User->GetActorLocation(), User->GetActorLocation() + FVector(10.0f * M, 0.0f, 0.0f));
	ACataclysmProjectile* Allys =
		ShotOf(Ally, Ally->GetActorLocation(), Ally->GetActorLocation() + FVector(10.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: Coil of Embers runs"), Coil) || !TestTrue(TEXT("set-up: both shoot"), Own && Allys))
	{
		return false;
	}
	StepEveryShotUntil(World, []() { return false; }, 0.3f);
	TestFalse(TEXT("THE USER'S OWN SHOT IS NOT CAUGHT"), WasCaught(Own));
	TestFalse(TEXT("NOR AN ALLY'S"), WasCaught(Allys));
	TestEqual(TEXT("none caught"), Coil->ShotsCaught, 0);
	TestTrue(TEXT("and both fly on"), Apart(Own, User->GetActorLocation()) > 3.0f * M
										  && Apart(Allys, Ally->GetActorLocation()) > 3.0f * M);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3CaughtShotNotCaughtAgainTest,
	"Cataclysm.DemonicDeliveryB3.ACaughtShotIsNotCaughtAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The user and an enemy 8 m away both run Coil of Embers with the row. An archer 14 m off shoots at the user; the user
 * catches it and throws it at the enemy, the nearest, whose coils do not catch it: it strikes that enemy. CONTROL, after:
 * a shot of the user's fired at that enemy IS caught by its coils, so they were catching.
 */
bool FCataclysmB3CaughtShotNotCaughtAgainTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Coiled = EnemyAt(World, FVector(8.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Shooter = ShooterAt(World, FVector(0.0f, -14.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a user, a coiled enemy and an archer"), User && Coiled && Shooter))
	{
		return false;
	}
	UCataclysmSelfBuffSkill* Mine = CoilOn(*this, User, /*bRow=*/true);
	UCataclysmSelfBuffSkill* Theirs = CoilOn(*this, Coiled, /*bRow=*/true);
	ACataclysmProjectile* Shot = ShotOf(Shooter, Shooter->GetActorLocation(), User->GetActorLocation());
	if (!TestTrue(TEXT("set-up: both coils run"), Mine && Theirs) || !TestNotNull(TEXT("set-up: the archer shoots"), Shot))
	{
		return false;
	}
	StepEveryShotUntil(World, [Coiled]() { return LostBy(Coiled) > 0.0f; }, 3.0f);
	AddInfo(FString::Printf(TEXT("the user caught %d and threw back %d; the coiled enemy caught %d and lost %.1f"),
							Mine->ShotsCaught, Mine->ShotsThrownBack.Num(), Theirs->ShotsCaught, LostBy(Coiled)));
	TestEqual(TEXT("set-up: the user caught the archer's shot"), Mine->ShotsCaught, 1);
	TestEqual(TEXT("set-up: and threw it back"), Mine->ShotsThrownBack.Num(), 1);
	TestEqual(TEXT("THE SHOT THROWN BACK IS NOT CAUGHT AGAIN"), Theirs->ShotsCaught, 0);
	TestTrue(TEXT("IT STRIKES THE COILED ENEMY"), LostBy(Coiled) > 0.0f);

	ACataclysmProjectile* Ordinary =
		ShotOf(User, User->GetActorLocation() + FVector(1.0f * M, 0.0f, 0.0f), Coiled->GetActorLocation());
	if (!TestNotNull(TEXT("set-up: control: the user shoots at the coiled enemy"), Ordinary))
	{
		return false;
	}
	StepEveryShotUntil(World, [Ordinary]() { return Ordinary->bFinished; }, 1.5f);
	TestTrue(TEXT("control: an ordinary shot IS caught by the enemy's coils"), WasCaught(Ordinary));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3CoilControlTest,
	"Cataclysm.DemonicDeliveryB3.WithNoRowAnEnemyShotStrikesTheCaster",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** CONTROL: Coil of Embers with no row, and an archer 10 m ahead shooting at the user. The shot strikes the user. */
bool FCataclysmB3CoilControlTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Shooter = ShooterAt(World, FVector(10.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a user and an archer"), User && Shooter))
	{
		return false;
	}
	UCataclysmSelfBuffSkill* Coil = CoilOn(*this, User, /*bRow=*/false);
	ACataclysmProjectile* Shot = ShotOf(Shooter, Shooter->GetActorLocation(), User->GetActorLocation());
	if (!TestNotNull(TEXT("set-up: Coil of Embers runs"), Coil) || !TestNotNull(TEXT("set-up: the archer shoots"), Shot))
	{
		return false;
	}
	StepEveryShotUntil(World, [User]() { return LostBy(User) > 0.0f; }, 1.5f);
	TestFalse(TEXT("WITH NO ROW THE SHOT IS NOT CAUGHT"), WasCaught(Shot));
	TestTrue(TEXT("AND STRIKES THE USER"), LostBy(User) > 0.0f);
	TestEqual(TEXT("none caught"), Coil->ShotsCaught, 0);
	return true;
}

// ==========================================================================
// Quarry: DEM-STF-P-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3QuarryBringsTheArmyTest,
	"Cataclysm.DemonicDeliveryB3.MarkingBringsEveryCommandedCreatureBesideTheMark",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Three creatures of the user's 30 m behind it, and an enemy 5 m ahead. With the row, marking that enemy puts all three
 * within 4 m of it at once. CONTROL, no row, in a second lane: the mark is laid and the creatures stay where they were.
 */
bool FCataclysmB3QuarryBringsTheArmyTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Marked = EnemyAt(World, Origin + FVector(5.0f * M, 0.0f, 0.0f));
		const TArray<AActor*> Army = ArmyOf(User, Origin);
		if (!TestTrue(TEXT("set-up: a user, an enemy and three creatures"),
					  User && Marked && Army.Num() == 3 && !Army.Contains(nullptr)))
		{
			return false;
		}
		TArray<FVector> Were;
		for (const AActor* Each : Army)
		{
			Were.Add(Each->GetActorLocation());
		}
		UCataclysmDebuffSkill* Quarry = QuarryOn(User, bRow);
		if (!TestTrue(TEXT("set-up: Quarry is used"), UseAimedAt(User, Quarry, Marked->GetActorLocation()))
			|| !TestTrue(TEXT("set-up: the enemy is marked"), Has(Marked, UCataclysmCommand::QuarryTag())))
		{
			return false;
		}
		for (int32 Index = 0; Index < Army.Num(); ++Index)
		{
			const float FromMark = Apart(Army[Index], Marked->GetActorLocation());
			AddInfo(FString::Printf(TEXT("QUARRY %s: creature %d stands %.1f cm from the mark, %.1f cm from where it was"),
									bRow ? TEXT("row") : TEXT("control"), Index, FromMark, Apart(Army[Index], Were[Index])));
			if (bRow)
			{
				TestTrue(TEXT("EACH CREATURE IS BROUGHT WITHIN 4 M OF THE MARK"), FromMark <= 4.0f * M);
			}
			else
			{
				TestTrue(TEXT("control: with no row each creature stays where it was"), Apart(Army[Index], Were[Index]) < 5.0f);
			}
		}
		TestEqual(bRow ? TEXT("all three brought") : TEXT("control: none brought"), Quarry->CreaturesBrought, bRow ? 3 : 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3QuarryPlacesNobodyInsideTest,
	"Cataclysm.DemonicDeliveryB3.NoCreatureIsPlacedInsideABodyOrWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, the mark 5 m ahead, an ally of the user's (not commanded) standing on the ring point toward the user,
 * and a wall over the ring point 120 degrees round from it. No creature is put inside the marked enemy, the ally, the
 * wall or another creature, and the one whose point is clear is brought.
 */
bool FCataclysmB3QuarryPlacesNobodyInsideTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Marked = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	const float RingCm = UCataclysmTargeting::BodyRadiusOf(Marked) + UCataclysmDebuffSkill::BroughtRingCm;
	const FVector Centre = Marked ? Marked->GetActorLocation() : FVector::ZeroVector;
	ACataclysmEnemyCharacter* Ally = UserAt(World, Centre + FVector(-RingCm, 0.0f, 0.0f));
	const FVector WallCentre = Centre + FVector(-1.0f, 0.0f, 0.0f).RotateAngleAxis(120.0f, FVector::UpVector) * RingCm;
	const FVector WallHalf(40.0f, 40.0f, 2.0f * M);
	const TArray<AActor*> Army = ArmyOf(User, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a user, an enemy, an ally and three creatures"),
				  User && Marked && Ally && Army.Num() == 3 && !Army.Contains(nullptr))
		|| !TestNotNull(TEXT("set-up: a wall"), WallAt(World, WallCentre, WallHalf)))
	{
		return false;
	}
	UCataclysmDebuffSkill* Quarry = QuarryOn(User, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: Quarry is used"), UseAimedAt(User, Quarry, Centre))
		|| !TestTrue(TEXT("set-up: the enemy is marked"), Has(Marked, UCataclysmCommand::QuarryTag())))
	{
		return false;
	}
	TestTrue(TEXT("set-up: at least one creature is brought"), Quarry->CreaturesBrought >= 1);
	TArray<const AActor*> Bodies = {Marked, Ally};
	for (const AActor* Each : Army)
	{
		Bodies.Add(Each);
	}
	for (int32 Index = 0; Index < Army.Num(); ++Index)
	{
		const AActor* Creature = Army[Index];
		const FVector At = Creature->GetActorLocation();
		const float Radius = UCataclysmTargeting::BodyRadiusOf(Creature);
		AddInfo(FString::Printf(TEXT("creature %d stands at %s, %.1f cm from the mark"), Index, *At.ToString(),
								Apart(Creature, Centre)));
		for (const AActor* Other : Bodies)
		{
			if (Other != Creature)
			{
				TestTrue(*FString::Printf(TEXT("CREATURE %d IS NOT INSIDE %s"), Index, *GetNameSafe(Other)),
						 Apart(Creature, Other->GetActorLocation())
							 >= Radius + UCataclysmTargeting::BodyRadiusOf(Other) - 2.0f);
			}
		}
		// MEASURED FROM THE BOX'S NEAREST POINT, along the floor, so a body beside a corner is not read as inside.
		const float OutX = FMath::Max(0.0f, static_cast<float>(FMath::Abs(At.X - WallCentre.X)) - static_cast<float>(WallHalf.X));
		const float OutY = FMath::Max(0.0f, static_cast<float>(FMath::Abs(At.Y - WallCentre.Y)) - static_cast<float>(WallHalf.Y));
		const bool bOutsideTheWall = FMath::Sqrt(OutX * OutX + OutY * OutY) >= Radius - 2.0f;
		TestTrue(*FString::Printf(TEXT("CREATURE %d IS NOT INSIDE THE WALL"), Index), bOutsideTheWall);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3QuarryJumpBringsNobodyTest,
	"Cataclysm.DemonicDeliveryB3.AJumpOfTheMarkBringsNobody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, the mark is laid and the creatures brought; they are then sent 30 m back. When the marked enemy dies the
 * mark jumps to an enemy 5 m from it, and the creatures stay where they were sent.
 */
bool FCataclysmB3QuarryJumpBringsNobodyTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Marked = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Next = EnemyAt(World, FVector(5.0f * M, 5.0f * M, 0.0f));
	const TArray<AActor*> Army = ArmyOf(User, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a user, two enemies and three creatures"),
				  User && Marked && Next && Army.Num() == 3 && !Army.Contains(nullptr)))
	{
		return false;
	}
	UCataclysmDebuffSkill* Quarry = QuarryOn(User, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: Quarry is used"), UseAimedAt(User, Quarry, Marked->GetActorLocation()))
		|| !TestTrue(TEXT("set-up: the nearer enemy is marked"), Has(Marked, UCataclysmCommand::QuarryTag()))
		|| !TestEqual(TEXT("set-up: and the creatures brought"), Quarry->CreaturesBrought, 3))
	{
		return false;
	}
	TArray<FVector> SentTo;
	for (int32 Index = 0; Index < Army.Num(); ++Index)
	{
		const FVector Back(-30.0f * M, (Index - 1) * 2.0f * M, Army[Index]->GetActorLocation().Z);
		Army[Index]->SetActorLocation(Back);
		SentTo.Add(Army[Index]->GetActorLocation());
	}
	TestTrue(TEXT("set-up: the marked enemy dies"), UCataclysmSkillEffects::MarkDead(Marked));
	TestTrue(TEXT("set-up: the mark jumps to the enemy 5 m from it"), Has(Next, UCataclysmCommand::QuarryTag()));
	for (int32 Index = 0; Index < Army.Num(); ++Index)
	{
		TestTrue(*FString::Printf(TEXT("THE JUMP BRINGS NOBODY: creature %d stays where it was sent"), Index),
				 Apart(Army[Index], SentTo[Index]) < 5.0f);
	}
	TestEqual(TEXT("and nothing more is brought"), Quarry->CreaturesBrought, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3QuarryLeavesEnemyCreaturesTest,
	"Cataclysm.DemonicDeliveryB3.AnEnemysCreaturesAreNotBrought",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, the user has one creature and an enemy commander has another, both 30 m away. Marking brings the user's
 * creature, and the enemy's creature stays where it was.
 */
bool FCataclysmB3QuarryLeavesEnemyCreaturesTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Marked = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Commander = EnemyAt(World, FVector(-20.0f * M, 20.0f * M, 0.0f));
	ACataclysmMinion* Ours = ACataclysmMinion::Spawn(User, FVector(-30.0f * M, 0.0f, 0.0f), 600.0f, false);
	ACataclysmMinion* Theirs = ACataclysmMinion::Spawn(Commander, FVector(-30.0f * M, 20.0f * M, 0.0f), 600.0f, false);
	if (!TestTrue(TEXT("set-up: a user, an enemy, an enemy commander and a creature each"),
				  User && Marked && Commander && Ours && Theirs))
	{
		return false;
	}
	const FVector TheirsWas = Theirs->GetActorLocation();
	UCataclysmDebuffSkill* Quarry = QuarryOn(User, /*bRow=*/true);
	if (!TestTrue(TEXT("set-up: Quarry is used"), UseAimedAt(User, Quarry, Marked->GetActorLocation()))
		|| !TestTrue(TEXT("set-up: the enemy is marked"), Has(Marked, UCataclysmCommand::QuarryTag())))
	{
		return false;
	}
	TestTrue(TEXT("the user's creature is brought"), Apart(Ours, Marked->GetActorLocation()) <= 4.0f * M);
	TestTrue(TEXT("AN ENEMY'S CREATURE IS NOT BROUGHT"), Apart(Theirs, TheirsWas) < 5.0f);
	TestEqual(TEXT("one brought"), Quarry->CreaturesBrought, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmB3QuarryRowElsewhereTest,
	"Cataclysm.DemonicDeliveryB3.ARowOnAnotherSkillBringsNobody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** CONTROL: the row scoped to the Demonic Staff's special slot instead. Marking lays the mark and brings nobody. */
bool FCataclysmB3QuarryRowElsewhereTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryB3Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Marked = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	const TArray<AActor*> Army = ArmyOf(User, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a user, an enemy and three creatures"),
				  User && Marked && Army.Num() == 3 && !Army.Contains(nullptr)))
	{
		return false;
	}
	Carry(User, {{UCataclysmDebuffSkill::QuarryBringsCommandedStat, 1.0f,
				  TEXT("Item.Weapon.Staff, Element.Demonic, Slot.Special")}});
	UCataclysmDebuffSkill* Quarry = QuarryOn(User, /*bRow=*/false);
	TArray<FVector> Were;
	for (const AActor* Each : Army)
	{
		Were.Add(Each->GetActorLocation());
	}
	if (!TestTrue(TEXT("set-up: Quarry is used"), UseAimedAt(User, Quarry, Marked->GetActorLocation()))
		|| !TestTrue(TEXT("set-up: the enemy is marked"), Has(Marked, UCataclysmCommand::QuarryTag())))
	{
		return false;
	}
	for (int32 Index = 0; Index < Army.Num(); ++Index)
	{
		TestTrue(TEXT("A ROW ON THE SPECIAL SLOT BRINGS NOBODY"), Apart(Army[Index], Were[Index]) < 5.0f);
	}
	TestEqual(TEXT("none brought"), Quarry->CreaturesBrought, 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
