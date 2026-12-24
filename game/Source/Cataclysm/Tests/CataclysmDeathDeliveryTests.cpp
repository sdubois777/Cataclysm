// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBuriedWeapon.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmRecallMarker.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWoundBurst.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "EngineUtils.h"
#include "Player/CataclysmPlayerState.h"
#include "Engine/TargetPoint.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The first batch of Death skill enchantments that change how a skill is delivered, accepted by the coordinating
 * session on 2026-12-14 (session B, code only: no item rolls them until the design workbook's rows are written):
 *
 * - DTH-WND-M-3, "Returning leaves a new shade where you were, so you may return again within 8 seconds".
 *   `movement_return_leaves_a_mark`.
 * - DTH-WND-M-6, "When you return to your Grave Return's shade, every enemy within 4 meters of where you left is
 *   dragged with you and dropped around the shade, inside its arrival burst". `movement_return_carries_metres`.
 * - DTH-SW-M-5, "Your Pale Stride swaps places with its target, cutting and Crippling it where you stood" (reworded
 *   2026-12-14). `movement_swaps_with_target`.
 * - DTH-WHP-H-2, "Your Soul Lash drags you to the farthest enemy it struck instead of dragging them to you".
 *   `strike_pulls_you_to_farthest`.
 * - DTH-WND-U-2, "Your Requiem rolls out as a ring that travels 20 meters over 1 second, striking each enemy once as it
 *   passes". `strike_rolls_out_as_a_ring`.
 *
 * The second batch, accepted 2026-12-14:
 *
 * - DTH-WHP-M-1, "Your Soul Herd drags every enemy within 6 meters of where you leave along with you to where you land".
 *   `movement_leap_carries_metres`.
 * - DTH-STF-M-5, "Your Wraithwalk drifts back to where it began once it stops, passing through everything again".
 *   `movement_drifts_back`.
 * - DTH-SPR-M-4, "Aim your Pale Vault at an enemy within 10 meters and you vault over it, landing 3 meters beyond and
 *   striking it from behind for 50% more damage". `movement_vaults_over_metres`.
 * - DTH-DAG-S-2, "Casting Wraith Knife again while it is out takes you to the knife". `projectile_recast_goes_to_it`.
 * - DTH-SPR-S-1, "Your Soul Lance stays in the ground where it stops for 6 seconds; using Soul Lance again pulls it
 *   back to you, striking everything between". `projectile_stays_seconds`.
 *
 * The fourth batch, accepted 2026-12-14:
 *
 * - DTH-GS-H-2, "Your Gravebell is thrown: the greatsword spins 10 meters out and back, striking everything it passes
 *   with 100% Necrosis chance and detonating every minion of yours on its path". `strike_thrown_returns`, with
 *   `strike_thrown_metres`.
 * - DTH-GAX-H-3, "Grim Swath sends a wave of grave-cold on through its arc, striking everything up to 10 meters away for
 *   50% of the swing's damage". `strike_wave_metres` and `strike_wave_damage_percent`.
 * - DTH-WND-H-4, "With no enemy in reach, your Hungering Soul returns to you and lodges in the next enemy you hit".
 *   `projectile_soul_returns`.
 * - DTH-SW-H-3, "Your Mercy Stroke is dealt by your nearest minion within 10 meters, at that minion's target, instead of
 *   by you; a kill still refunds Mercy Stroke's mana cost" (reworded 2026-12-16, when Heavy skills lost their
 *   cooldowns). `strike_dealt_by_minion_metres`.
 *
 * All under `Cataclysm.DeathDelivery.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row is
 * scoped by the skill's three tags, as the workbook's row will be, so a row reaches the skill as the worn row will. EVERY
 * BODY IS A REAL CHARACTER, because a swap's fit, a carry's free spot and a pass through bodies all ask about capsules:
 * the user on the players' side, the enemies on the monsters' side. A skill used with no player controller is aimed
 * along its user's facing, which is +X here.
 */
namespace CataclysmDeathDeliveryTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 1000.0f;
	constexpr float LaneApart = 60.0f * M;

	/** Grave Return, the Death Wand's movement, verbatim. */
	constexpr const TCHAR* GraveReturnCell =
		TEXT("Mode=Recall; Range=14; Radius=3; EffectDuration=8; Knockback=3; Detonates=1");
	constexpr const TCHAR* GraveReturnTags = TEXT("Item.Weapon.Wand, Element.Death, Type.Spell, Type.AOE.PointBlank, "
												  "Keyword.Summon, Keyword.CC, Slot.Movement");
	constexpr const TCHAR* GraveReturnRowTags = TEXT("Item.Weapon.Wand, Element.Death, Slot.Movement");

	/** Pale Stride, the Death Sword's movement, verbatim. */
	constexpr const TCHAR* PaleStrideCell =
		TEXT("Mode=Charge; Range=12; Radius=1.5; MaxTargets=1; Requires=Target; RefundsCooldown=Self; Effect=Cripple; "
			 "EffectMagnitude=30; EffectDuration=3");
	constexpr const TCHAR* PaleStrideTags = TEXT("Item.Weapon.Sword, Element.Death, Type.Strike, Type.Melee, "
												 "Keyword.Charge, Type.Debuff, Trigger.OnKill, Keyword.CC, "
												 "Slot.Movement");
	constexpr const TCHAR* PaleStrideRowTags = TEXT("Item.Weapon.Sword, Element.Death, Slot.Movement");

	/** Soul Lash, the Death Whip's heavy, verbatim, and its 233%. */
	constexpr const TCHAR* SoulLashCell =
		TEXT("Radius=5; Angle=45; Ailment=Necrosis; ForcedMovement=Pull; ForcedMovementDistance=2");
	constexpr const TCHAR* SoulLashTags = TEXT("Item.Weapon.Whip, Element.Death, Type.Strike, Type.Melee, "
											   "Keyword.DoT.Necrosis, Keyword.CC, Slot.Heavy");
	constexpr const TCHAR* SoulLashRowTags = TEXT("Item.Weapon.Whip, Element.Death, Slot.Heavy");
	constexpr float SoulLashPercent = 233.0f;

	/** Requiem, the Death Wand's ultimate, verbatim, and its 400%. */
	constexpr const TCHAR* RequiemCell =
		TEXT("Radius=14; Angle=360; Effect=Cripple; EffectMagnitude=40; EffectDuration=6; SpendsAllFervour=1; "
			 "MoreDamagePer=1; ScalingSource=FervourSpent; MaxDamagePercent=1100");
	constexpr const TCHAR* RequiemTags = TEXT("Item.Weapon.Wand, Element.Death, Type.Spell, Type.AOE.PointBlank, "
											  "Type.Debuff, Stat.Offense.Global, Stat.Resource.ClassResource, "
											  "Keyword.CC, Slot.Ultimate");
	constexpr const TCHAR* RequiemRowTags = TEXT("Item.Weapon.Wand, Element.Death, Slot.Ultimate");
	constexpr float RequiemPercent = 400.0f;

	/** Soul Herd, the Death Whip's movement, verbatim. */
	constexpr const TCHAR* SoulHerdCell = TEXT("Mode=Leap; Range=12; Radius=6; ForcedMovement=Pull; ForcedMovementDistance=3");
	constexpr const TCHAR* SoulHerdTags = TEXT("Item.Weapon.Whip, Element.Death, Type.AOE.PointBlank, Keyword.CC, "
											   "Type.Melee, Slot.Movement");
	constexpr const TCHAR* SoulHerdRowTags = TEXT("Item.Weapon.Whip, Element.Death, Slot.Movement");

	/** Wraithwalk, the Death Staff's movement, verbatim. */
	constexpr const TCHAR* WraithwalkCell =
		TEXT("Mode=Charge; Range=12; Duration=1; Radius=1.5; Untargetable=1; PassesThroughEnemies=1; Effect=Cripple; "
			 "EffectMagnitude=30; EffectDuration=3");
	constexpr const TCHAR* WraithwalkTags = TEXT("Item.Weapon.Staff, Element.Death, Type.Spell, Keyword.Charge, "
												 "Type.Debuff, Stat.Defense.Evasion, Keyword.CC, Slot.Movement");
	constexpr const TCHAR* WraithwalkRowTags = TEXT("Item.Weapon.Staff, Element.Death, Slot.Movement");

	/** Pale Vault, the Death Spear's movement, verbatim, and its 150%. */
	constexpr const TCHAR* PaleVaultCell =
		TEXT("Mode=Leap; Range=10; Radius=3; Effect=Cripple; EffectMagnitude=30; EffectDuration=4");
	constexpr const TCHAR* PaleVaultTags = TEXT("Item.Weapon.Spear, Element.Death, Type.AOE.PointBlank, Type.Debuff, "
												"Type.Melee, Keyword.CC, Slot.Movement");
	constexpr const TCHAR* PaleVaultRowTags = TEXT("Item.Weapon.Spear, Element.Death, Slot.Movement");
	constexpr float PaleVaultPercent = 150.0f;

	/** Wraith Knife, the Death Dagger's special, verbatim. */
	constexpr const TCHAR* WraithKnifeCell =
		TEXT("Range=12; Radius=1; Pierce=99; Returns=1; Speed=2400; Effect=Shred; EffectMagnitude=20");
	constexpr const TCHAR* WraithKnifeTags = TEXT("Item.Weapon.Dagger, Element.Death, Type.Projectile, Type.Debuff, "
												  "Stat.Defense.Resist, Type.Ranged, Slot.Special");
	constexpr const TCHAR* WraithKnifeRowTags = TEXT("Item.Weapon.Dagger, Element.Death, Slot.Special");

	/** Soul Lance, the Death Spear's special, verbatim. */
	constexpr const TCHAR* SoulLanceCell =
		TEXT("Range=14; Radius=1; Pierce=99; Speed=2400; HitFervour=1; HitFervourPerCast=4");
	constexpr const TCHAR* SoulLanceTags = TEXT("Item.Weapon.Spear, Element.Death, Type.Projectile, "
												"Stat.Resource.ClassResource, Trigger.OnHit, Type.Ranged, "
												"Slot.Special");
	constexpr const TCHAR* SoulLanceRowTags = TEXT("Item.Weapon.Spear, Element.Death, Slot.Special");

	/** Open Grave, the Death Greataxe's movement, verbatim. */
	constexpr const TCHAR* OpenGraveCell = TEXT("Mode=Leap; Range=9; Radius=5; Terrain=Pit; TerrainSize=5; "
												"TerrainDuration=6; ForcedMovement=Knockdown; ForcedMovementDuration=1; "
												"Detonates=1");
	constexpr const TCHAR* OpenGraveTags = TEXT("Item.Weapon.Greataxe, Element.Death, Type.AOE.PointBlank, "
												"Type.AOE.Persistent, Keyword.Stagger, Keyword.CC, Keyword.Summon, "
												"Type.Melee, Slot.Movement");
	constexpr const TCHAR* OpenGraveRowTags = TEXT("Item.Weapon.Greataxe, Element.Death, Slot.Movement");

	/** Parting Shot, the Death Crossbow's movement, verbatim. */
	constexpr const TCHAR* PartingShotCell =
		TEXT("Mode=Leap; Range=10; Radius=10; MaxTargets=1; Effect=Cripple; EffectMagnitude=30; EffectDuration=3");
	constexpr const TCHAR* PartingShotTags = TEXT("Item.Weapon.Crossbow, Element.Death, Type.Debuff, Type.Ranged, "
												  "Keyword.CC, Slot.Movement");
	constexpr const TCHAR* PartingShotRowTags = TEXT("Item.Weapon.Crossbow, Element.Death, Slot.Movement");

	/** Marrow Lance, the Death Staff's Heavy, verbatim. */
	constexpr const TCHAR* MarrowLanceCell = TEXT("Range=14; Radius=1.2; Pierce=99; Speed=2400; Ailment=Necrosis; "
												  "Detonates=1");
	constexpr const TCHAR* MarrowLanceTags = TEXT("Item.Weapon.Staff, Element.Death, Type.Spell, Type.Projectile, "
												  "Keyword.DoT.Necrosis, Keyword.Summon, Type.Ranged, Slot.Heavy");
	constexpr const TCHAR* MarrowLanceRowTags = TEXT("Item.Weapon.Staff, Element.Death, Slot.Heavy");

	/** Nightshade, the Death Fist's Special, verbatim. */
	constexpr const TCHAR* NightshadeCell = TEXT("Range=12; Radius=2; Speed=2000; LandsAtAim=1; Ailment=Poison; "
												 "Effect=Cripple; EffectMagnitude=20; EffectDuration=4");
	constexpr const TCHAR* NightshadeTags = TEXT("Item.Weapon.Fist, Element.Death, Type.Projectile, Keyword.DoT.Poison, "
												 "Type.Debuff, Type.Ranged, Keyword.CC, Slot.Special");
	constexpr const TCHAR* NightshadeRowTags = TEXT("Item.Weapon.Fist, Element.Death, Slot.Special");

	/** Severing Rush, the Death Fist's movement, verbatim. */
	constexpr const TCHAR* SeveringRushCell =
		TEXT("Mode=Charge; Range=12; Radius=2; Knockback=2; Ailment=Bleed; PassesThroughEnemies=1");
	constexpr const TCHAR* SeveringRushTags = TEXT("Item.Weapon.Fist, Element.Death, Type.Strike, Type.Melee, "
												   "Keyword.Charge, Keyword.DoT.Bleed, Keyword.CC, Slot.Movement");
	constexpr const TCHAR* SeveringRushRowTags = TEXT("Item.Weapon.Fist, Element.Death, Slot.Movement");

	// THE FOURTH BATCH, accepted 2026-12-14. Each cell and tag cell is the skill's own WeaponSkills row, verbatim.
	constexpr const TCHAR* GravebellCell = TEXT("Radius=4.5; Angle=140; Ailment=Necrosis; Detonates=1; CommandStrike=1");
	constexpr const TCHAR* GravebellTags = TEXT("Item.Weapon.Greatsword, Element.Death, Type.Strike, Type.Melee, "
												"Type.AOE.PointBlank, Keyword.DoT.Necrosis, Keyword.Summon, Slot.Heavy");
	constexpr const TCHAR* GravebellRowTags = TEXT("Item.Weapon.Greatsword, Element.Death, Slot.Heavy");
	constexpr float GravebellPercent = 197.0f;
	constexpr const TCHAR* GrimSwathCell = TEXT("Radius=4; Angle=160; MoreDamagePer=0.5; ScalingSource=Fervour; "
												"MaxDamagePercent=364; KillFervour=2");
	constexpr const TCHAR* GrimSwathTags = TEXT("Item.Weapon.Greataxe, Element.Death, Type.Strike, Type.Melee, "
												"Type.AOE.PointBlank, Stat.Offense.Global, Stat.Resource.ClassResource, "
												"Trigger.OnKill, Slot.Heavy");
	constexpr const TCHAR* GrimSwathRowTags = TEXT("Item.Weapon.Greataxe, Element.Death, Slot.Heavy");
	constexpr float GrimSwathPercent = 208.0f;
	constexpr const TCHAR* HungeringSoulCell =
		TEXT("Range=14; Radius=1; Speed=2600; Ailment=Necrosis; OnDeath=Leap; OnDeathRange=8; KillFervour=2");
	constexpr const TCHAR* HungeringSoulTags = TEXT("Item.Weapon.Wand, Element.Death, Type.Spell, Type.Projectile, "
													"Keyword.DoT.Necrosis, Stat.Resource.ClassResource, "
													"Trigger.OnDeath, Type.Ranged, Slot.Heavy");
	constexpr const TCHAR* HungeringSoulRowTags = TEXT("Item.Weapon.Wand, Element.Death, Slot.Heavy");
	constexpr float HungeringSoulPercent = 275.0f;
	// THE ROW SINCE 2026-12-16: a Heavy has no cooldown to make ready, so a kill refunds the stroke's mana cost instead.
	constexpr const TCHAR* MercyStrokeCell = TEXT("Radius=2.5; Angle=60; MaxTargets=1; RefundsMana=1");
	constexpr const TCHAR* MercyStrokeTags = TEXT("Item.Weapon.Sword, Element.Death, Type.Strike, Type.Melee, "
												  "Trigger.OnKill, Slot.Heavy");
	constexpr const TCHAR* MercyStrokeRowTags = TEXT("Item.Weapon.Sword, Element.Death, Slot.Heavy");
	constexpr float MercyStrokePercent = 281.0f;

	/** Whether `Actor` carries Necrosis, by the tag its ailment gives. */
	bool CarriesNecrosis(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		const FGameplayTag Necrosis =
			FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Necrosis")), /*ErrorIfNotFound=*/false);
		return System && Necrosis.IsValid() && System->HasMatchingGameplayTag(Necrosis);
	}

	/** A minion of `Summoner`'s, an Imp, at `Where`, told a 3 m explosion radius as Summon Imp states. */
	ACataclysmMinion* ImpOf(AActor* Summoner, const FVector& Where)
	{
		ACataclysmMinion* Imp =
			ACataclysmMinion::Spawn(Summoner, Where, /*Lifetime=*/60.0f, /*bBurns=*/false, FString(TEXT("Imp")));
		if (Imp)
		{
			Imp->RecordExplosionRadius(3.0f * M);
			// UP ALREADY, for one that still climbs out of the ground is not ordered to strike.
			Imp->StandsReady();
		}
		return Imp;
	}

	/** Set `Actor`'s health, its maximum left as it was, so one blow kills it. */
	void LeaveHealth(const AActor* Actor, float Left)
	{
		if (UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor))
		{
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Left);
		}
	}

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

	/** A character on `Team`'s side at `Where`, facing +X, with `Health`, 100 attack damage and a mana pool. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team, int32 Rung = 0)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			if (Rung > 0)
			{
				Made->SetRarityStep(Rung);
			}
			Made->SetHealth(Health);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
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

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where, int32 Rung = 0)
	{
		return BodyAt(World, Where, ECataclysmTeam::Monsters, Rung);
	}

	/**
	 * What `Actor` has lost: its maximum health less its health, NOT `Health` less its health, because a rarity step
	 * multiplies the health `SetHealth` gives (a Boss starts far above 1000).
	 */
	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	bool IsCrippled(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System && System->HasMatchingGameplayTag(UCataclysmDebuffs::CrippleTag());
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
		}
		return Granted;
	}

	bool Use(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System && Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/**
	 * Use `Skill` aimed 20 m along +X from where `Who` stands. A test body has no player controller, and with none a
	 * skill aims at its user's own place (`UCataclysmSkillTemplate::AimPoint`), so a throw or a walked charge used
	 * unaimed goes nowhere. The point is a `ATargetPoint` set as the skill's `ClickedTarget`, as the blink tests aim.
	 */
	bool UseAimedAhead(const AActor* Who, UCataclysmSkillTemplate* Skill)
	{
		UWorld* World = Who ? Who->GetWorld() : nullptr;
		ATargetPoint* Ahead = World
			? World->SpawnActor<ATargetPoint>(Who->GetActorLocation() + FVector(20.0f * M, 0.0f, 0.0f),
											  FRotator::ZeroRotator)
			: nullptr;
		if (!Skill || !Ahead)
		{
			return false;
		}
		Skill->ClickedTarget = Ahead;
		return Use(Who, Skill);
	}

	/** `UseAimedAhead`, aimed at `Point` instead of 20 m along +X. */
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

	/**
	 * THE TEST CLOCK MOVES NO ACTOR. `CataclysmTestWorld::RunClock` ticks timers only, so a flying shot, which moves in
	 * its own tick, stands still under it, as `CataclysmDeathSkillsTests.cpp` found (`DeathSkillFlyToTheEnd`). This steps
	 * whichever shot `Skill` has in the air at sixty steps a second, as its tick would, and runs the clock the same
	 * sixtieth, until `Done` answers true or `Seconds` have passed.
	 */
	template <typename F>
	bool FlyUntil(UWorld* World, UCataclysmProjectileSkill* Skill, F Done, float Seconds)
	{
		const float Sixtieth = 1.0f / 60.0f;
		for (float Spent = 0.0f; Spent < Seconds; Spent += Sixtieth)
		{
			if (Done())
			{
				return true;
			}
			ACataclysmProjectile* Shot = Skill ? Skill->InFlight.Get() : nullptr;
			if (IsValid(Shot) && !Shot->bFinished)
			{
				Shot->Step(Sixtieth);
			}
			CataclysmTestWorld::RunClock(World, Sixtieth, Sixtieth);
		}
		return Done();
	}

	/** `FlyUntil` for a stated time and no condition. */
	void Fly(UWorld* World, UCataclysmProjectileSkill* Skill, float Seconds)
	{
		FlyUntil(World, Skill, []() { return false; }, Seconds);
	}

	/** What `WalkUntilTheUseEnds` saw of the force the game put on the walker for its way back. */
	struct FWayBackSeen
	{
		/** True once the skill said it drifts back and a movement tick had run since. */
		bool bLooked = false;
		/** The root motion source named "CataclysmAdvance" was on the walker's movement component then. */
		bool bFound = false;
		/** Its force, centimetres a second along the ground. */
		FVector Force = FVector::ZeroVector;
		/** Where the way back was to end, the skill's `WalkStart`, and where the walker stood when it looked. */
		FVector Start = FVector::ZeroVector;
		FVector From = FVector::ZeroVector;
	};

	/**
	 * A WALKED CHARGE, MOVED BY THE GAME'S OWN ROOT MOTION. The skill puts a constant force named "CataclysmAdvance" on
	 * the walker's character movement component (`UCataclysmMovementSkill::BeginAdvance`, and `BeginDriftBack` for the
	 * way back), which moves it in that component's tick. The test clock ticks timers only, and ticking the whole world
	 * does not suit this test world: it has no floor, so every body without a root motion falls, and every body's AI
	 * controller runs. So this ticks the WALKER'S OWN MOVEMENT COMPONENT at sixty a second, which applies whatever force
	 * the game set and nothing else, and runs the clock each twentieth of a second, so the skill's step and stop timers
	 * fire as in play. The test never steers the walker. The first time the skill says it drifts back, after a movement
	 * tick has run, the force on the component is recorded in `Seen`. Until the use ends or `Seconds` have passed.
	 */
	bool WalkUntilTheUseEnds(UWorld* World, ACharacter* User, UCataclysmMovementSkill* Skill, float Seconds,
							 FWayBackSeen& Seen)
	{
		UCharacterMovementComponent* Moves = User ? User->GetCharacterMovement() : nullptr;
		if (!Moves)
		{
			return false;
		}
		const float Sixtieth = 1.0f / 60.0f;
		for (float Spent = 0.0f; Spent < Seconds; Spent += 3.0f * Sixtieth)
		{
			if (!Skill->IsActive())
			{
				return true;
			}
			for (int32 Tick = 0; Tick < 3; ++Tick)
			{
				Moves->TickComponent(Sixtieth, LEVELTICK_All, &Moves->PrimaryComponentTick);
			}
			if (Skill->bDriftingBack && !Seen.bLooked)
			{
				Seen.bLooked = true;
				Seen.Start = Skill->WalkStart;
				Seen.From = User->GetActorLocation();
				const TSharedPtr<FRootMotionSource> Source = Moves->GetRootMotionSource(FName(TEXT("CataclysmAdvance")));
				if (Source.IsValid() && Source->GetScriptStruct() == FRootMotionSource_ConstantForce::StaticStruct())
				{
					Seen.bFound = true;
					Seen.Force = static_cast<const FRootMotionSource_ConstantForce*>(Source.Get())->Force;
				}
			}
			CataclysmTestWorld::RunClock(World, 3.0f * Sixtieth, 3.0f * Sixtieth);
		}
		return !Skill->IsActive();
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

	/** Grave Return on `User`, its first press made where `User` stands. Null if it was not granted or not pressed. */
	UCataclysmMovementSkill* MarkGraveReturn(FAutomationTestBase& Test, AActor* User)
	{
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, GraveReturnCell, GraveReturnTags, TEXT("Grave Return"));
		if (!Test.TestTrue(TEXT("set-up: Grave Return's first press is made"), Use(User, Skill))
			|| !Test.TestTrue(TEXT("set-up: it holds a mark"), Skill->HasMark()))
		{
			return nullptr;
		}
		return Skill;
	}

	/**
	 * The key let go and pressed again while `Skill` runs, the path a second key press takes
	 * (`Cataclysm.Skills.PressingAnAuraAgainSwitchesItOff` drives it the same way).
	 */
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

	float ManaOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute()) : -1.0f;
	}

	/** The key pressed while `Skill` runs, NOT let go first: another frame of a held key. */
	void PressHeld(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		FGameplayAbilitySpec* Spec =
			System && Skill ? System->FindAbilitySpecFromHandle(Skill->GetCurrentAbilitySpecHandle()) : nullptr;
		if (Spec)
		{
			System->AbilitySpecInputPressed(*Spec);
		}
	}

	/**
	 * Step `Shot` until it has finished, and then every projectile it split into, at sixty steps a second and with NO
	 * CLOCK, so no damage over time ticks and nothing finished is taken away. Returns the projectiles it split into.
	 */
	TArray<ACataclysmProjectile*> FlyWithItsSplits(UWorld* World, ACataclysmProjectile* Shot)
	{
		for (int32 Steps = 0; IsValid(Shot) && Steps < 600 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
		}
		TArray<ACataclysmProjectile*> Split;
		// ONLY THIS SHOT'S FIRER'S: an earlier lane's splits stay in the world.
		const AActor* Firer = IsValid(Shot) ? Shot->GetOwner() : nullptr;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (It->IsASplitSword() && It->GetOwner() == Firer)
			{
				Split.Add(*It);
			}
		}
		for (ACataclysmProjectile* One : Split)
		{
			for (int32 Steps = 0; IsValid(One) && Steps < 600 && !One->bFinished; ++Steps)
			{
				One->Step(1.0f / 60.0f);
			}
		}
		return Split;
	}

	/** The key let go while `Skill` runs. */
	void LetGo(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		FGameplayAbilitySpec* Spec =
			System && Skill ? System->FindAbilitySpecFromHandle(Skill->GetCurrentAbilitySpecHandle()) : nullptr;
		if (Spec)
		{
			System->AbilitySpecInputReleased(*Spec);
		}
	}

	/**
	 * Step every projectile in `World` that has not finished, at sixty steps a second and with NO CLOCK, until none is
	 * left in the air: one a finishing projectile fires (a bounce) is stepped from the next round. THE CLOCK MOVES NO
	 * SHOT (`FlyUntil`). Returns the highest `BounceNumber` among those `Firer` owns: how many bounces it flew.
	 */
	int32 FlyEveryShot(UWorld* World, const AActor* Firer)
	{
		int32 Bounces = 0;
		for (int32 Steps = 0; Steps < 1200; ++Steps)
		{
			bool bAnyInTheAir = false;
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				if (It->GetOwner() == Firer)
				{
					Bounces = FMath::Max(Bounces, It->BounceNumber);
				}
				if (!It->bFinished)
				{
					bAnyInTheAir = true;
					It->Step(1.0f / 60.0f);
				}
			}
			if (!bAnyInTheAir)
			{
				break;
			}
		}
		return Bounces;
	}

	/** `Firer`'s bounce of `Number` in `World` (`ACataclysmProjectile::BounceNumber`), or null. */
	ACataclysmProjectile* BounceIn(UWorld* World, const AActor* Firer, int32 Number)
	{
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (It->GetOwner() == Firer && It->BounceNumber == Number)
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** How many pieces of terrain stand in `World`: Open Grave's pits. */
	int32 TerrainIn(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmTerrain> It(World); It; ++It)
		{
			++Count;
		}
		return Count;
	}

	/** Put `Who` at `Where` at once, as a test moves a body between presses. */
	void PutAt(AActor* Who, const FVector& Where)
	{
		Who->SetActorLocation(Where, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	}
}

// ==========================================================================
// Grave Return: DTH-WND-M-3 and DTH-WND-M-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveReturnLeavesAFreshMarkTest,
	"Cataclysm.DeathDelivery.GraveReturnLeavesAFreshMarkWhereItReturnedFromAndGoesBackToIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: the first press marks the origin; the user is put 10 m along +X and returns to the origin. A fresh mark
 * now stands where it returned from, 10 m along, drawn there. Once the cooldown has passed, a second return takes the
 * user back to that point, and leaves a mark at the origin in its turn.
 */
bool FCataclysmGraveReturnLeavesAFreshMarkTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: a user"), User))
	{
		return false;
	}
	Carry(User, {{UCataclysmMovementSkill::MovementReturnLeavesAMarkStat, 1.0f, GraveReturnRowTags}});
	UCataclysmMovementSkill* Skill = MarkGraveReturn(*this, User);
	if (!Skill)
	{
		return false;
	}
	const FVector Origin = User->GetActorLocation();
	const FVector Away = Origin + FVector(10.0f * M, 0.0f, 0.0f);
	PutAt(User, Away);

	if (!TestTrue(TEXT("set-up: the return is made"), Use(User, Skill)))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the user is back at the origin"), Apart(User, Origin) < 10.0f);
	TestTrue(TEXT("A MARK IS HELD AFTER THE RETURN"), Skill->HasMark());
	TestTrue(TEXT("AT THE POINT THE USER RETURNED FROM"),
			 static_cast<float>(FVector::Dist2D(Skill->MarkedAt, Away)) < 1.0f);
	ACataclysmRecallMarker* Drawn = Skill->DrawnMark();
	if (TestNotNull(TEXT("AND IT IS DRAWN"), Drawn))
	{
		TestTrue(TEXT("there"), FVector::Dist2D(Drawn->GetActorLocation(), Away) < 1.0f);
	}

	// PAST GRAVE RETURN'S 4.8 SECOND COOLDOWN AND INSIDE THE MARK'S 8 SECOND WINDOW.
	CataclysmTestWorld::RunClock(World, 5.5f);
	TestTrue(TEXT("the mark is still held at 5.5 seconds"), Skill->HasMark());
	if (!TestTrue(TEXT("set-up: the second return is made"), Use(User, Skill)))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("after the second return the user stood %.1f cm from the point it returned from"),
							Apart(User, Away)));
	TestTrue(TEXT("THE SECOND RETURN TAKES THE USER BACK TO THAT POINT"), Apart(User, Away) < 10.0f);
	TestTrue(TEXT("and leaves a mark at the origin in its turn"),
			 Skill->HasMark() && FVector::Dist2D(Skill->MarkedAt, Origin) < 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveReturnLeavesNoMarkWithoutTheRowTest,
	"Cataclysm.DeathDelivery.GraveReturnLeavesNoMarkWithoutTheRowOrWithARowForAnotherSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL: with no row, and with the same row scoped to the Death Wand's special slot instead, a return spends its mark
 * and holds none afterwards, and no marker is drawn.
 */
bool FCataclysmGraveReturnLeavesNoMarkWithoutTheRowTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		const TCHAR* Which = Lane == 0 ? TEXT("with no row") : TEXT("with the row on the special slot");
		if (Lane == 1)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementReturnLeavesAMarkStat, 1.0f,
						  TEXT("Item.Weapon.Wand, Element.Death, Slot.Special")}});
		}
		UCataclysmMovementSkill* Skill = MarkGraveReturn(*this, User);
		if (!Skill)
		{
			return false;
		}
		PutAt(User, Origin + FVector(10.0f * M, 0.0f, 0.0f));
		if (!TestTrue(FString::Printf(TEXT("set-up: the return is made, %s"), Which), Use(User, Skill)))
		{
			return false;
		}
		TestFalse(FString::Printf(TEXT("control: %s no mark is held after the return"), Which), Skill->HasMark());
		TestNull(FString::Printf(TEXT("control: %s no marker is drawn"), Which), Skill->DrawnMark());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveReturnCarriesTheEnemiesNearWhereItLeftTest,
	"Cataclysm.DeathDelivery.GraveReturnCarriesTheEnemiesWithinFourMetresOfWhereItLeftIntoItsBurst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row at 4 m: the first press marks the origin and the user is put 10 m along +X. Around that point stand an
 * enemy 3 m to one side (carried), one 6 m to the other side (too far), a Boss 3 m behind (refused), and an enemy 3 m
 * ahead that is immune to crowd control and so to displacement (refused). The return carries the first alone: it ends
 * within 6 m of the mark, having been put 2 m from it and then thrown by the arrival's 3 m burst, so further than 2 m.
 * The other three have not moved. CONTROL, no row, in a second lane: the enemy 3 m away stays where it stood.
 */
bool FCataclysmGraveReturnCarriesTheEnemiesNearWhereItLeftTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// THE ROW.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		Carry(User, {{UCataclysmMovementSkill::MovementReturnCarriesMetresStat, 4.0f, GraveReturnRowTags}});
		UCataclysmMovementSkill* Skill = MarkGraveReturn(*this, User);
		if (!Skill)
		{
			return false;
		}
		const FVector Mark = Skill->MarkedAt;
		const FVector Left = FVector(10.0f * M, 0.0f, Mark.Z);
		PutAt(User, Left);

		ACataclysmEnemyCharacter* Near = EnemyAt(World, Left + FVector(0.0f, 3.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Far = EnemyAt(World, Left + FVector(0.0f, -6.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Boss =
			EnemyAt(World, Left + FVector(-3.0f * M, 0.5f * M, 0.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
		ACataclysmEnemyCharacter* Immune = EnemyAt(World, Left + FVector(3.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: four enemies"), Near && Far && Boss && Immune)
			|| !TestTrue(TEXT("set-up: the Boss is a Boss"), Boss->IsBoss()))
		{
			return false;
		}
		Carry(Immune, {{TEXT("immune_to_crowd_control"), 1.0f, TEXT("")}});
		const FVector FarWas = Far->GetActorLocation();
		const FVector BossWas = Boss->GetActorLocation();
		const FVector ImmuneWas = Immune->GetActorLocation();

		if (!TestTrue(TEXT("set-up: the return is made"), Use(User, Skill)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("the user stood %.1f cm from the mark; the carried enemy %.1f cm from it"),
								Apart(User, Mark), Apart(Near, Mark)));
		TestTrue(TEXT("set-up: the user is at the mark"), Apart(User, Mark) < 10.0f);
		TestTrue(TEXT("THE ENEMY 3 M FROM WHERE THE USER LEFT IS CARRIED"),
				 Skill->EnemiesCarried.Num() == 1 && Skill->EnemiesCarried[0].Get() == Near);
		TestTrue(TEXT("AND ENDS WITHIN 6 M OF THE MARK"), Apart(Near, Mark) < 6.0f * M);
		TestTrue(TEXT("AND FURTHER THAN THE 2 M IT WAS PUT DOWN AT, SO THE ARRIVAL'S BURST THREW IT"),
				 Apart(Near, Mark) > UCataclysmMovementSkill::CarriedDropCm + 50.0f);
		TestTrue(TEXT("control: the enemy 6 m away has not moved"), Apart(Far, FarWas) < 5.0f);
		TestTrue(TEXT("THE BOSS 3 M AWAY IS NOT CARRIED"), Apart(Boss, BossWas) < 5.0f);
		TestTrue(TEXT("THE ENEMY IMMUNE TO DISPLACEMENT IS NOT CARRIED"), Apart(Immune, ImmuneWas) < 5.0f);
	}

	// CONTROL: NO ROW.
	{
		const FVector Origin(0.0f, LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: the control's user"), User))
		{
			return false;
		}
		UCataclysmMovementSkill* Skill = MarkGraveReturn(*this, User);
		if (!Skill)
		{
			return false;
		}
		const FVector Left = Origin + FVector(10.0f * M, 0.0f, 0.0f);
		PutAt(User, Left);
		ACataclysmEnemyCharacter* Near = EnemyAt(World, Left + FVector(0.0f, 3.0f * M, 0.0f));
		if (!TestNotNull(TEXT("set-up: the control's enemy"), Near))
		{
			return false;
		}
		const FVector NearWas = Near->GetActorLocation();
		if (!TestTrue(TEXT("set-up: the control's return is made"), Use(User, Skill)))
		{
			return false;
		}
		TestTrue(TEXT("control: without the row the enemy 3 m away stays where it stood"), Apart(Near, NearWas) < 5.0f);
		TestEqual(TEXT("control: and nothing is carried"), Skill->EnemiesCarried.Num(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveReturnRowsCombineTest,
	"Cataclysm.DeathDelivery.GraveReturnBothRowsEachReturnCarriesFromItsOwnStartAndLeavesItsOwnMark",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Both Grave Return rows worn together (the owner's rule of 2026-12-05: enchantments combine; asked for by the
 * coordinating session 2026-12-14). The first press marks the origin; from 10 m along +X the first return carries the
 * enemy 3 m from there to the origin, and leaves a mark 10 m along. After the cooldown, an enemy stands 3 m from the
 * origin on the far side; the second return carries THAT enemy to the point 10 m along, from its own start, and leaves
 * its own mark at the origin.
 */
bool FCataclysmGraveReturnRowsCombineTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: a user"), User))
	{
		return false;
	}
	Carry(User, {{UCataclysmMovementSkill::MovementReturnLeavesAMarkStat, 1.0f, GraveReturnRowTags},
				 {UCataclysmMovementSkill::MovementReturnCarriesMetresStat, 4.0f, GraveReturnRowTags}});
	UCataclysmMovementSkill* Skill = MarkGraveReturn(*this, User);
	if (!Skill)
	{
		return false;
	}
	const FVector Origin = Skill->MarkedAt;
	const FVector Away = Origin + FVector(10.0f * M, 0.0f, 0.0f);
	PutAt(User, Away);
	ACataclysmEnemyCharacter* First = EnemyAt(World, Away + FVector(0.0f, 3.0f * M, 0.0f));
	if (!TestNotNull(TEXT("set-up: the first enemy"), First) || !TestTrue(TEXT("set-up: the first return"), Use(User, Skill)))
	{
		return false;
	}
	TestTrue(TEXT("THE FIRST RETURN CARRIES THE ENEMY NEAR ITS START"),
			 Skill->EnemiesCarried.Num() == 1 && Skill->EnemiesCarried[0].Get() == First);
	TestTrue(TEXT("to within 6 m of the origin"), Apart(First, Origin) < 6.0f * M);
	TestTrue(TEXT("AND LEAVES A MARK WHERE IT STARTED"),
			 Skill->HasMark() && FVector::Dist2D(Skill->MarkedAt, Away) < 1.0f);

	CataclysmTestWorld::RunClock(World, 5.5f);
	ACataclysmEnemyCharacter* Second = EnemyAt(World, Origin + FVector(0.0f, -3.0f * M, 0.0f));
	if (!TestNotNull(TEXT("set-up: the second enemy"), Second)
		|| !TestTrue(TEXT("set-up: the second return"), Use(User, Skill)))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("the second enemy ended %.1f cm from the second mark"), Apart(Second, Away)));
	TestTrue(TEXT("THE SECOND RETURN CARRIES THE ENEMY NEAR ITS OWN START"),
			 Skill->EnemiesCarried.ContainsByPredicate([Second](const TWeakObjectPtr<AActor>& Each)
			 {
				 return Each.Get() == Second;
			 }));
	TestTrue(TEXT("to within 6 m of the point it returned to"), Apart(Second, Away) < 6.0f * M);
	TestTrue(TEXT("AND LEAVES ITS OWN MARK AT THE ORIGIN"),
			 Skill->HasMark() && FVector::Dist2D(Skill->MarkedAt, Origin) < 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveReturnPutsNobodyBehindAWallTest,
	"Cataclysm.DeathDelivery.GraveReturnPutsTheEnemyItCarriesDownOnTheMarksSideOfAWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Since 2026-12-21 an enemy is carried only to a spot that the mark can see. The user returns to the mark from 10 m along
 * +X, so the first spot tried for the one enemy carried is 2 m beyond the mark, along -X. A wall stands 1 m beyond the
 * mark: the enemy is carried all the same, and ends on the mark's side of it. CONTROL, the same with no wall in a second
 * lane: it ends beyond the place where the wall stood, so it is the wall that sends it elsewhere.
 */
bool FCataclysmGraveReturnPutsNobodyBehindAWallTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (const bool bWall : {true, false})
	{
		const TCHAR* Which = bWall ? TEXT("with a wall") : TEXT("with no wall");
		ACataclysmEnemyCharacter* User = UserAt(World, FVector(0.0f, bWall ? 0.0f : LaneApart, 0.0f));
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		Carry(User, {{UCataclysmMovementSkill::MovementReturnCarriesMetresStat, 4.0f, GraveReturnRowTags}});
		UCataclysmMovementSkill* Skill = MarkGraveReturn(*this, User);
		if (!Skill)
		{
			return false;
		}
		const FVector Mark = Skill->MarkedAt;
		const FVector WallAt = Mark - FVector(1.0f * M, 0.0f, 0.0f);
		if (bWall)
		{
			AActor* Wall = World->SpawnActor<AActor>(WallAt, FRotator::ZeroRotator);
			UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
			Solid->InitBoxExtent(FVector(20.0f, 6.0f * M, 3.0f * M));
			Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Solid->SetCollisionObjectType(ECC_WorldStatic);
			Solid->SetCollisionResponseToAllChannels(ECR_Block);
			Wall->SetRootComponent(Solid);
			Solid->RegisterComponent();
			Wall->SetActorLocation(WallAt);
		}
		const FVector Left = Mark + FVector(10.0f * M, 0.0f, 0.0f);
		PutAt(User, Left);
		ACataclysmEnemyCharacter* Near = EnemyAt(World, Left + FVector(0.0f, 3.0f * M, 0.0f));
		if (!TestNotNull(TEXT("set-up: an enemy"), Near)
			|| !TestTrue(FString::Printf(TEXT("set-up: the return is made, %s"), Which), Use(User, Skill)))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("set-up: the user is at the mark, %s"), Which), Apart(User, Mark) < 10.0f);
		TestTrue(FString::Printf(TEXT("THE ENEMY IS CARRIED, %s"), Which),
				 Skill->EnemiesCarried.Num() == 1 && Skill->EnemiesCarried[0].Get() == Near);
		const double PastTheWallCm = WallAt.X - Near->GetActorLocation().X;
		if (bWall)
		{
			TestTrue(FString::Printf(TEXT("AND ENDS ON THE MARK'S SIDE OF THE WALL (%.0f cm before it)"), -PastTheWallCm),
					 PastTheWallCm < 0.0);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("control: with none it ends beyond where the wall stood (%.0f cm past it)"),
									 PastTheWallCm),
					 PastTheWallCm > 0.0);
		}
	}
	return true;
}

// ==========================================================================
// Pale Stride: DTH-SW-M-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPaleStrideSwapsWithItsTargetTest,
	"Cataclysm.DeathDelivery.PaleStrideTradesPlacesWithItsTargetAndCutsAndCripplesItWhereTheUserStood",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: an enemy 6 m along +X; Pale Stride puts the user where the enemy stood and the enemy where the user
 * stood, each within 50 cm, and the stride's cut strikes the enemy and Cripples it. CONTROL, no row, in a second lane:
 * the stride lunges, so the enemy is not moved, and is still cut.
 */
bool FCataclysmPaleStrideSwapsWithItsTargetTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Target = EnemyAt(World, Origin + FVector(6.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Target))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementSwapsWithTargetStat, 1.0f, PaleStrideRowTags}});
		}
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, PaleStrideCell, PaleStrideTags, TEXT("Pale Stride"));
		const FVector UserWas = User->GetActorLocation();
		const FVector TargetWas = Target->GetActorLocation();
		// ITS BODY IS STILL ON THE WAY FROM AN EARLIER PUSH. An exchange of places is seen at once and never slides.
		FCataclysmBodySlide::From(Target, TargetWas + FVector(0.0f, 2.0f * M, 0.0f));
		TestFalse(TEXT("set-up: the enemy's body slides"), FCataclysmBodySlide::OffsetNow(Target).IsZero());
		if (!TestTrue(TEXT("set-up: Pale Stride is used"), Use(User, Skill)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("%s: the user ended %.1f cm from where the enemy stood; the enemy %.1f cm from "
									 "where the user stood"),
								bRow ? TEXT("row") : TEXT("control"), Apart(User, TargetWas), Apart(Target, UserWas)));
		if (bRow)
		{
			TestTrue(TEXT("THE USER STANDS WHERE THE ENEMY STOOD"), Apart(User, TargetWas) < 50.0f);
			TestTrue(TEXT("AND THE ENEMY WHERE THE USER STOOD"), Apart(Target, UserWas) < 50.0f);
			TestTrue(TEXT("and the skill says it swapped with that enemy"), Skill->StrideSwappedWith.Get() == Target);
			TestTrue(TEXT("AND ITS BODY IS SEEN THERE AT ONCE"), FCataclysmBodySlide::OffsetNow(Target).IsZero());
			TestTrue(TEXT("THE ENEMY IS CUT"), LostBy(Target) > 0.0f);
			TestTrue(TEXT("AND CRIPPLED"), IsCrippled(Target));
		}
		else
		{
			TestTrue(TEXT("control: without the row the enemy is not moved"), Apart(Target, TargetWas) < 5.0f);
			TestTrue(TEXT("control: and it is still cut"), LostBy(Target) > 0.0f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPaleStrideDoesNotSwapABossOrAnImmuneEnemyTest,
	"Cataclysm.DeathDelivery.PaleStrideDoesNotSwapABossAnEnemyImmuneToDisplacementOrForARowOnAnotherSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, three lanes: the target is a Boss; the target is immune to crowd control and so to displacement; and
 * the row is scoped to the Death Sword's special slot instead of its movement. In each the target is not moved, and the
 * stride still lunges and cuts it.
 */
bool FCataclysmPaleStrideDoesNotSwapABossOrAnImmuneEnemyTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const TCHAR* Which = Lane == 0 ? TEXT("a Boss") : Lane == 1 ? TEXT("an immune enemy")
																	: TEXT("a row on another skill");
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Target = EnemyAt(World, Origin + FVector(6.0f * M, 0.0f, 0.0f),
												   Lane == 0 ? ACataclysmEnemyCharacter::FirstBossRarityStep : 0);
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Target))
		{
			return false;
		}
		if (Lane == 0 && !TestTrue(TEXT("set-up: the Boss is a Boss"), Target->IsBoss()))
		{
			return false;
		}
		if (Lane == 1)
		{
			Carry(Target, {{TEXT("immune_to_crowd_control"), 1.0f, TEXT("")}});
		}
		Carry(User, {{UCataclysmMovementSkill::MovementSwapsWithTargetStat, 1.0f,
					  Lane == 2 ? TEXT("Item.Weapon.Sword, Element.Death, Slot.Special") : PaleStrideRowTags}});
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, PaleStrideCell, PaleStrideTags, TEXT("Pale Stride"));
		const FVector TargetWas = Target->GetActorLocation();
		if (!TestTrue(FString::Printf(TEXT("set-up: Pale Stride is used at %s"), Which), Use(User, Skill)))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s IS NOT SWAPPED: it has not moved"), Which), Apart(Target, TargetWas) < 5.0f);
		TestNull(FString::Printf(TEXT("and the skill swapped with nothing, for %s"), Which),
				 Skill->StrideSwappedWith.Get());
		TestTrue(FString::Printf(TEXT("and %s is still cut"), Which), LostBy(Target) > 0.0f);
	}
	return true;
}

// ==========================================================================
// Soul Lash: DTH-WHP-H-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulLashTakesYouToTheFarthestTest,
	"Cataclysm.DeathDelivery.SoulLashTakesTheUserToTheFarthestEnemyStruckThroughTheOneOnTheLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: enemies 2 m and 4.5 m along +X, the near one on the line between the user and the far one. Soul Lash
 * strikes both and moves neither; the user passes through the near one's body and ends within 2 m of the far one.
 * CONTROL, no row, in a second lane: both are pulled toward the user and the user does not move.
 */
bool FCataclysmSoulLashTakesYouToTheFarthestTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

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
		ACataclysmEnemyCharacter* Near = EnemyAt(World, Origin + FVector(2.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Far = EnemyAt(World, Origin + FVector(4.5f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && Near && Far))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmStrikeSkill::StrikePullsYouToFarthestStat, 1.0f, SoulLashRowTags}});
		}
		UCataclysmStrikeSkill* Lash = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, SoulLashCell, SoulLashTags, TEXT("Soul Lash"), SoulLashPercent);
		const FVector UserWas = User->GetActorLocation();
		const FVector NearWas = Near->GetActorLocation();
		const FVector FarWas = Far->GetActorLocation();
		if (!TestTrue(TEXT("set-up: Soul Lash is used"), Use(User, Lash))
			|| !TestTrue(TEXT("set-up: its swing lands"), RunUntil(World, [Lash]() { return Lash->SwingsMade > 0; })))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("%s: the user moved %.1f cm and ended %.1f cm from the far enemy; the near enemy "
									 "moved %.1f cm, the far one %.1f cm"),
								bRow ? TEXT("row") : TEXT("control"), Apart(User, UserWas), Apart(User, Far->GetActorLocation()),
								Apart(Near, NearWas), Apart(Far, FarWas)));
		TestTrue(TEXT("both enemies are struck"), LostBy(Near) > 0.0f && LostBy(Far) > 0.0f);
		if (bRow)
		{
			TestTrue(TEXT("THE USER ENDS WITHIN 2 M OF THE FAR ENEMY"), Apart(User, Far->GetActorLocation()) < 2.0f * M);
			TestTrue(TEXT("PAST THE NEAR ONE, THROUGH ITS BODY"),
					 User->GetActorLocation().X - Origin.X > Near->GetActorLocation().X - Origin.X);
			TestTrue(TEXT("AND NEITHER ENEMY IS MOVED"), Apart(Near, NearWas) < 5.0f && Apart(Far, FarWas) < 5.0f);
		}
		else
		{
			TestTrue(TEXT("control: without the row the far enemy is pulled toward the user"),
					 Far->GetActorLocation().X < FarWas.X - 50.0f);
			TestTrue(TEXT("control: and the user does not move"), Apart(User, UserWas) < 5.0f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulLashStrikingNothingDoesNotMoveTest,
	"Cataclysm.DeathDelivery.SoulLashMovesNobodyWhenItStrikesNothingOrForARowOnAnotherSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row and no enemy in reach, Soul Lash does not move its user. And with the row scoped to the Death Whip's
 * special slot instead, an enemy 4.5 m along is pulled toward the user as it always was and the user does not move.
 */
bool FCataclysmSoulLashStrikingNothingDoesNotMoveTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// NOTHING IN REACH: one enemy 8 m along, beyond the 5 m lash.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Beyond = EnemyAt(World, FVector(8.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy out of reach"), User && Beyond))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikePullsYouToFarthestStat, 1.0f, SoulLashRowTags}});
		UCataclysmStrikeSkill* Lash = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, SoulLashCell, SoulLashTags, TEXT("Soul Lash"), SoulLashPercent);
		const FVector UserWas = User->GetActorLocation();
		if (!TestTrue(TEXT("set-up: Soul Lash is used"), Use(User, Lash))
			|| !TestTrue(TEXT("set-up: its swing is made"), RunUntil(World, [Lash]() { return Lash->SwingsMade > 0; })))
		{
			return false;
		}
		TestEqual(TEXT("set-up: nothing is struck"), LostBy(Beyond), 0.0f, 0.01f);
		TestTrue(TEXT("STRIKING NOTHING, THE USER DOES NOT MOVE"), Apart(User, UserWas) < 5.0f);
	}

	// A ROW FOR ANOTHER SKILL.
	{
		const FVector Origin(0.0f, LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Far = EnemyAt(World, Origin + FVector(4.5f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Far))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikePullsYouToFarthestStat, 1.0f,
					  TEXT("Item.Weapon.Whip, Element.Death, Slot.Special")}});
		UCataclysmStrikeSkill* Lash = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, SoulLashCell, SoulLashTags, TEXT("Soul Lash"), SoulLashPercent);
		const FVector UserWas = User->GetActorLocation();
		const FVector FarWas = Far->GetActorLocation();
		if (!TestTrue(TEXT("set-up: Soul Lash is used"), Use(User, Lash))
			|| !TestTrue(TEXT("set-up: its swing lands"), RunUntil(World, [Lash]() { return Lash->SwingsMade > 0; })))
		{
			return false;
		}
		TestTrue(TEXT("control: a row on the special slot leaves the pull: the enemy is pulled"),
				 Far->GetActorLocation().X < FarWas.X - 50.0f);
		TestTrue(TEXT("control: and the user does not move"), Apart(User, UserWas) < 5.0f);
	}
	return true;
}

// ==========================================================================
// Requiem: DTH-WND-U-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRequiemRollsOutAsARingTest,
	"Cataclysm.DeathDelivery.RequiemRollsOutAsARingThatStrikesNearBeforeFarAndReachesTwentyMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: enemies 3 m, 17 m and 18 m from the user, on three bearings. Once the ring is out, at 0.3 seconds its
 * edge has passed 3 m and not 17 m: the near enemy is struck and Crippled, and the two far ones are not. At the end of
 * its second, it has struck all three, the 18 m one beyond Requiem's own 14 m among them, each Crippled, and the use has
 * ended. CONTROL, no row, in a second lane: Requiem strikes its 14 m at once, so the 3 m enemy is struck in the frame it
 * connects and the 18 m one never is.
 */
bool FCataclysmRequiemRollsOutAsARingTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// THE ROW.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Three = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Seventeen = EnemyAt(World, FVector(0.0f, 17.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Eighteen = EnemyAt(World, FVector(-18.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and three enemies"), User && Three && Seventeen && Eighteen))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikeRollsOutAsARingStat, 1.0f, RequiemRowTags}});
		UCataclysmStrikeSkill* Requiem = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, RequiemCell, RequiemTags, TEXT("Requiem"), RequiemPercent);
		if (!TestTrue(TEXT("set-up: Requiem is used"), Use(User, Requiem))
			|| !TestTrue(TEXT("set-up: its ring goes out"),
						 RunUntil(World, [Requiem]() { return Requiem->IsRingTravelling(); })))
		{
			return false;
		}
		TestEqual(TEXT("NOTHING IS STRUCK AS THE RING SETS OUT"), LostBy(Three) + LostBy(Seventeen) + LostBy(Eighteen),
				  0.0f, 0.01f);

		CataclysmTestWorld::RunClock(World, 0.3f);
		AddInfo(FString::Printf(TEXT("at 0.3 s: lost %.1f, %.1f and %.1f"), LostBy(Three), LostBy(Seventeen),
								LostBy(Eighteen)));
		TestTrue(TEXT("AT 0.3 SECONDS THE ENEMY 3 M AWAY IS STRUCK"), LostBy(Three) > 0.0f);
		TestTrue(TEXT("and Crippled"), IsCrippled(Three));
		TestEqual(TEXT("AND THE ONE 17 M AWAY IS NOT YET"), LostBy(Seventeen), 0.0f, 0.01f);
		TestEqual(TEXT("nor the one 18 m away"), LostBy(Eighteen), 0.0f, 0.01f);

		CataclysmTestWorld::RunClock(World, 1.0f);
		TestTrue(TEXT("BY ITS END THE RING HAS STRUCK THE ENEMY 17 M AWAY"), LostBy(Seventeen) > 0.0f);
		TestTrue(TEXT("AND THE ONE 18 M AWAY, BEYOND REQUIEM'S OWN 14 M"), LostBy(Eighteen) > 0.0f);
		TestTrue(TEXT("each Crippled"), IsCrippled(Seventeen) && IsCrippled(Eighteen));
		TestFalse(TEXT("the ring is no longer travelling"), Requiem->IsRingTravelling());
		TestFalse(TEXT("and the use has ended"), Requiem->IsActive());
	}

	// CONTROL: NO ROW.
	{
		const FVector Origin(0.0f, 2.0f * LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Three = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Eighteen = EnemyAt(World, Origin + FVector(-18.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: the control's user and two enemies"), User && Three && Eighteen))
		{
			return false;
		}
		UCataclysmStrikeSkill* Requiem = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, RequiemCell, RequiemTags, TEXT("Requiem"), RequiemPercent);
		if (!TestTrue(TEXT("set-up: the control's Requiem is used"), Use(User, Requiem))
			|| !TestTrue(TEXT("set-up: its swing lands"), RunUntil(World, [Requiem]() { return Requiem->SwingsMade > 0; })))
		{
			return false;
		}
		TestTrue(TEXT("control: without the row the enemy 3 m away is struck in the frame the swing lands"),
				 LostBy(Three) > 0.0f);
		TestFalse(TEXT("control: and no ring travels"), Requiem->IsRingTravelling());
		CataclysmTestWorld::RunClock(World, 1.5f);
		TestEqual(TEXT("control: the enemy 18 m away is never struck"), LostBy(Eighteen), 0.0f, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRequiemRingStrikesEachOnceTest,
	"Cataclysm.DeathDelivery.RequiemRingStrikesEachEnemyOnceEvenOneThatMovesOutAheadOfIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: an enemy 5 m away is struck as the edge passes it, then put 15 m out, ahead of the edge, which passes it
 * again; an enemy standing 15 m away from the start is struck once. The two lose the same: the moved one was struck
 * once. And a row scoped to the Death Wand's movement slot instead leaves Requiem a 14 m blast at once.
 */
bool FCataclysmRequiemRingStrikesEachOnceTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// THE ROW.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Walker = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Stander = EnemyAt(World, FVector(0.0f, 15.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && Walker && Stander))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikeRollsOutAsARingStat, 1.0f, RequiemRowTags}});
		UCataclysmStrikeSkill* Requiem = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, RequiemCell, RequiemTags, TEXT("Requiem"), RequiemPercent);
		if (!TestTrue(TEXT("set-up: Requiem is used"), Use(User, Requiem))
			|| !TestTrue(TEXT("set-up: its ring goes out"),
						 RunUntil(World, [Requiem]() { return Requiem->IsRingTravelling(); })))
		{
			return false;
		}
		if (!TestTrue(TEXT("set-up: the enemy 5 m away is struck as the edge passes"),
					  RunUntil(World, [Walker]() { return LostBy(Walker) > 0.0f; }, 1.0f)))
		{
			return false;
		}
		const float FirstBlow = LostBy(Walker);
		PutAt(Walker, FVector(-15.0f * M, 0.0f, Walker->GetActorLocation().Z));
		CataclysmTestWorld::RunClock(World, 1.0f);
		AddInfo(FString::Printf(TEXT("the moved enemy lost %.1f (%.1f at the first blow); the standing one %.1f"),
								LostBy(Walker), FirstBlow, LostBy(Stander)));
		TestTrue(TEXT("set-up: the enemy standing 15 m away is struck"), LostBy(Stander) > 0.0f);
		TestEqual(TEXT("THE ENEMY THAT MOVED OUT AHEAD OF THE EDGE IS NOT STRUCK AGAIN"), LostBy(Walker), FirstBlow,
				  0.01f);
		TestEqual(TEXT("and it lost what the standing one lost, one blow"), LostBy(Walker), LostBy(Stander), 0.5f);
	}

	// A ROW FOR ANOTHER SKILL.
	{
		const FVector Origin(0.0f, 2.0f * LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Three = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Seventeen = EnemyAt(World, Origin + FVector(-17.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && Three && Seventeen))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikeRollsOutAsARingStat, 1.0f,
					  TEXT("Item.Weapon.Wand, Element.Death, Slot.Movement")}});
		UCataclysmStrikeSkill* Requiem = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, RequiemCell, RequiemTags, TEXT("Requiem"), RequiemPercent);
		if (!TestTrue(TEXT("set-up: Requiem is used"), Use(User, Requiem))
			|| !TestTrue(TEXT("set-up: its swing lands"), RunUntil(World, [Requiem]() { return Requiem->SwingsMade > 0; })))
		{
			return false;
		}
		TestTrue(TEXT("control: a row on the movement slot leaves Requiem a blast: the 3 m enemy is struck at once"),
				 LostBy(Three) > 0.0f);
		TestFalse(TEXT("control: and no ring travels"), Requiem->IsRingTravelling());
		CataclysmTestWorld::RunClock(World, 1.5f);
		TestEqual(TEXT("control: the enemy 17 m away, beyond 14 m, is never struck"), LostBy(Seventeen), 0.0f, 0.01f);
	}
	return true;
}

// ==========================================================================
// Soul Herd: DTH-WHP-M-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulHerdCarriesThePackTest,
	"Cataclysm.DeathDelivery.SoulHerdCarriesTheEnemiesNearWhereItLeapedToTwoMetresFromWhereItLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row at 6 m, the leap going 12 m along +X: an enemy 3 m to the side of where the user leaps from is carried,
 * and ENDS 2 M FROM THE LANDING, NOT PULLED AGAIN by the landing's own 3 m pull (which would leave it against the user).
 * An enemy 8 m away (too far), a Boss (refused) and an enemy immune to crowd control and so to displacement (refused)
 * have not moved.
 *
 * AND THE ROW CHANGES NOTHING FOR AN ENEMY IT DID NOT CARRY: an enemy 4 m to the side of the landing, off the line the
 * carried enemy is set down on, ends where the same enemy ends in a CONTROL lane laid out the same with no row, within
 * 10 cm; and the landing's pull moved it at all, at least 50 cm (a threshold). Off that line because a carried enemy is
 * set down 2 m past the landing along the leap: an enemy 4 m past the landing ON the line was pulled from 400 cm to
 * 297.3 cm and stopped against the carried enemy's body (measured 2026-12-14), which no row of this batch decides.
 */
bool FCataclysmSoulHerdCarriesThePackTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// Where the enemy the leap does not carry ends, from the landing, in each lane: [0] with the row, [1] the control.
	float WaitingEndsCm[2] = {-1.0f, -1.0f};
	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const TCHAR* Which = bRow ? TEXT("with the row") : TEXT("control, no row");
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Carried = EnemyAt(World, Origin + FVector(0.0f, 3.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Far = EnemyAt(World, Origin + FVector(0.0f, -8.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Boss = EnemyAt(World, Origin + FVector(-3.0f * M, 0.5f * M, 0.0f),
												 ACataclysmEnemyCharacter::FirstBossRarityStep);
		ACataclysmEnemyCharacter* Immune = EnemyAt(World, Origin + FVector(2.0f * M, -2.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Waiting = EnemyAt(World, Origin + FVector(12.0f * M, 4.0f * M, 0.0f));
		if (!TestTrue(FString::Printf(TEXT("set-up: a user and five enemies, %s"), Which),
					  User && Carried && Far && Boss && Immune && Waiting)
			|| !TestTrue(TEXT("set-up: the Boss is a Boss"), Boss->IsBoss()))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementLeapCarriesMetresStat, 6.0f, SoulHerdRowTags}});
		}
		Carry(Immune, {{TEXT("immune_to_crowd_control"), 1.0f, TEXT("")}});
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, SoulHerdCell, SoulHerdTags, TEXT("Soul Herd"));
		const FVector CarriedWas = Carried->GetActorLocation();
		const FVector FarWas = Far->GetActorLocation();
		const FVector BossWas = Boss->GetActorLocation();
		const FVector ImmuneWas = Immune->GetActorLocation();
		const FVector WaitingWas = Waiting->GetActorLocation();

		if (!TestTrue(FString::Printf(TEXT("set-up: Soul Herd is used, %s"), Which), Use(User, Skill)))
		{
			return false;
		}
		const FVector Landing = User->GetActorLocation();
		WaitingEndsCm[Lane] = Apart(Waiting, Landing);
		AddInfo(FString::Printf(TEXT("%s: the user landed %.1f cm along; the enemy 3 m from the start stood %.1f cm from "
									 "the landing; the enemy 4 m beside the landing ended %.1f cm from it, from %.1f"),
								Which, Landing.X - Origin.X, Apart(Carried, Landing), WaitingEndsCm[Lane],
								static_cast<float>(FVector::Dist2D(WaitingWas, Landing))));
		TestTrue(FString::Printf(TEXT("set-up: the leap went 12 m along +X, %s"), Which),
				 Apart(User, Origin + FVector(12.0f * M, 0.0f, 0.0f)) < 50.0f);
		TestTrue(FString::Printf(TEXT("%s: the landing's pull moved the enemy beside it at least 50 cm (a threshold)"),
								 Which),
				 WaitingEndsCm[Lane] < static_cast<float>(FVector::Dist2D(WaitingWas, Landing)) - 50.0f);
		TestTrue(FString::Printf(TEXT("%s: the enemy 8 m away is not carried"), Which), Apart(Far, FarWas) < 5.0f);
		TestTrue(FString::Printf(TEXT("%s: a Boss is not carried"), Which), Apart(Boss, BossWas) < 5.0f);
		TestTrue(FString::Printf(TEXT("%s: an enemy immune to displacement is not carried"), Which),
				 Apart(Immune, ImmuneWas) < 5.0f);
		if (bRow)
		{
			TestTrue(TEXT("THE ENEMY 3 M FROM WHERE THE USER LEAPED FROM IS CARRIED"),
					 Skill->EnemiesCarried.Num() == 1 && Skill->EnemiesCarried[0].Get() == Carried);
			TestTrue(TEXT("AND IT ENDS 2 M FROM THE LANDING, NOT PULLED A SECOND TIME"),
					 Apart(Carried, Landing) > 150.0f && Apart(Carried, Landing) < 250.0f);
		}
		else
		{
			TestEqual(TEXT("control: nothing is carried"), Skill->EnemiesCarried.Num(), 0);
			TestTrue(TEXT("control: the enemy 3 m from the start stays where it stood"),
					 Apart(Carried, CarriedWas) < 5.0f);
		}
	}
	AddInfo(FString::Printf(TEXT("the enemy beside the landing ended %.1f cm from it with the row, %.1f with none"),
							WaitingEndsCm[0], WaitingEndsCm[1]));
	TestEqual(TEXT("AND THE ROW CHANGES NOTHING FOR AN ENEMY IT DID NOT CARRY: it ends where the control's does"),
			  WaitingEndsCm[0], WaitingEndsCm[1], 10.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulHerdCarriesNothingWithoutTheRowTest,
	"Cataclysm.DeathDelivery.SoulHerdCarriesNothingWithoutTheRowOrWithARowForAnotherSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** CONTROL: with no row, and with the row scoped to the Death Whip's special slot, the enemy 3 m away stays put. */
bool FCataclysmSoulHerdCarriesNothingWithoutTheRowTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Near = EnemyAt(World, Origin + FVector(0.0f, 3.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Near))
		{
			return false;
		}
		const TCHAR* Which = Lane == 0 ? TEXT("with no row") : TEXT("with the row on the special slot");
		if (Lane == 1)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementLeapCarriesMetresStat, 6.0f,
						  TEXT("Item.Weapon.Whip, Element.Death, Slot.Special")}});
		}
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, SoulHerdCell, SoulHerdTags, TEXT("Soul Herd"));
		const FVector NearWas = Near->GetActorLocation();
		if (!TestTrue(FString::Printf(TEXT("set-up: Soul Herd is used, %s"), Which), Use(User, Skill)))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("set-up: the leap went 12 m, %s"), Which),
				 Apart(User, Origin + FVector(12.0f * M, 0.0f, 0.0f)) < 50.0f);
		TestTrue(FString::Printf(TEXT("control: %s the enemy is not carried"), Which), Apart(Near, NearWas) < 5.0f);
		TestEqual(FString::Printf(TEXT("control: %s the skill carried nothing"), Which), Skill->EnemiesCarried.Num(), 0);
	}
	return true;
}

// ==========================================================================
// Wraithwalk: DTH-STF-M-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWraithwalkDriftsBackTest,
	"Cataclysm.DeathDelivery.WraithwalkDriftsBackToWhereItBeganStrikingEachEnemyOnEachPass",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy 5 m along +X, on the drift's line. With the row: the drift goes 12 m out, then back to where it began,
 * passing through the enemy both ways, and the walk struck it twice, once on each pass. CONTROL, with no row and with
 * the row on the Death Staff's special slot: the drift ends 12 m out and struck it once.
 */
bool FCataclysmWraithwalkDriftsBackTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* OnTheLine = EnemyAt(World, Origin + FVector(5.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && OnTheLine))
		{
			return false;
		}
		const TCHAR* Which = Lane == 0 ? TEXT("with the row")
			: Lane == 1				   ? TEXT("with no row")
									   : TEXT("with the row on the special slot");
		if (Lane == 0)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementDriftsBackStat, 1.0f, WraithwalkRowTags}});
		}
		else if (Lane == 2)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementDriftsBackStat, 1.0f,
						  TEXT("Item.Weapon.Staff, Element.Death, Slot.Special")}});
		}
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, WraithwalkCell, WraithwalkTags, TEXT("Wraithwalk"));
		FWayBackSeen Seen;
		if (!TestTrue(FString::Printf(TEXT("set-up: Wraithwalk is used, %s"), Which), UseAimedAhead(User, Skill))
			|| !TestTrue(FString::Printf(TEXT("set-up: the drift ends, %s"), Which),
						 WalkUntilTheUseEnds(World, User, Skill, 4.0f, Seen)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("%s: the user ended %.1f cm from where it began; the walk struck %d"), Which,
								Apart(User, Origin), Skill->EnemiesHit));
		TestTrue(FString::Printf(TEXT("%s: the enemy on the line is Crippled"), Which), IsCrippled(OnTheLine));
		if (bRow)
		{
			TestTrue(TEXT("THE DRIFT ENDS BACK WHERE IT BEGAN"), Apart(User, Origin) < 100.0f);
			TestTrue(TEXT("by its way back"), Skill->bDriftingBack);
			// THE GAME'S OWN FORCE TOOK IT BACK: the root motion on the walker's movement component pointed from where
			// the way back began toward where the walk began, at the walk's own speed, 12 m over its 1 second.
			AddInfo(FString::Printf(TEXT("the way back: force found %d, (%.1f, %.1f) cm/s, from %.1f cm along"),
									Seen.bFound ? 1 : 0, Seen.Force.X, Seen.Force.Y, Seen.From.X - Origin.X));
			FVector Back = Seen.Start - Seen.From;
			Back.Z = 0.0f;
			TestTrue(TEXT("THE GAME PUT A FORCE ON THE WALKER FOR ITS WAY BACK"), Seen.bFound);
			TestTrue(TEXT("pointing back toward where the walk began"),
					 Seen.bFound && FVector::DotProduct(Seen.Force.GetSafeNormal2D(), Back.GetSafeNormal()) > 0.99f);
			TestEqual(TEXT("at the walk's own speed"), static_cast<float>(Seen.Force.Size2D()), 12.0f * M, 1.0f);
			TestEqual(TEXT("AND THE ENEMY IT PASSED WAS STRUCK ONCE ON EACH PASS"), Skill->EnemiesHit, 2);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("control: %s the drift ends 12 m out"), Which),
					 Apart(User, Origin + FVector(12.0f * M, 0.0f, 0.0f)) < 100.0f);
			TestFalse(FString::Printf(TEXT("control: %s there is no way back"), Which), Skill->bDriftingBack);
			TestEqual(FString::Printf(TEXT("control: %s the enemy was struck once"), Which), Skill->EnemiesHit, 1);
		}
	}
	return true;
}

// ==========================================================================
// Pale Vault: DTH-SPR-M-4
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPaleVaultVaultsOverTest,
	"Cataclysm.DeathDelivery.PaleVaultVaultsOverTheEnemyAimedAtAndStrikesItForHalfAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row at 3 m, aimed at an enemy 6 m along +X: the user lands 3 m past it, 9 m along. The enemy vaulted takes
 * half as much again as an enemy 2 m from the landing takes from the same landing; both are Crippled; the enemy vaulted
 * has not moved. A SECOND LANE VAULTS A BOSS, which the coordinating session allowed on 2026-12-14: the user lands past
 * it and it has not moved.
 */
bool FCataclysmPaleVaultVaultsOverTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bBoss = Lane == 1;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Aimed = EnemyAt(World, Origin + FVector(6.0f * M, 0.0f, 0.0f),
												  bBoss ? ACataclysmEnemyCharacter::FirstBossRarityStep : 0);
		ACataclysmEnemyCharacter* Beside = EnemyAt(World, Origin + FVector(9.0f * M, 2.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && Aimed && Beside))
		{
			return false;
		}
		const TCHAR* Which = bBoss ? TEXT("over a Boss") : TEXT("over an enemy");
		Carry(User, {{UCataclysmMovementSkill::MovementVaultsOverMetresStat, 3.0f, PaleVaultRowTags}});
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, PaleVaultCell, PaleVaultTags, TEXT("Pale Vault"), PaleVaultPercent);
		if (!Skill)
		{
			return false;
		}
		Skill->ClickedTarget = Aimed;
		const FVector AimedWas = Aimed->GetActorLocation();
		if (!TestTrue(FString::Printf(TEXT("set-up: Pale Vault is used, %s"), Which), Use(User, Skill)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("%s: the user landed %.1f cm along; the enemy vaulted lost %.1f, the one beside the "
									 "landing %.1f"),
								Which, User->GetActorLocation().X - Origin.X, LostBy(Aimed), LostBy(Beside)));
		TestTrue(FString::Printf(TEXT("%s: THE VAULT GOES OVER THE ENEMY AIMED AT"), Which),
				 Skill->VaultedOver.Get() == Aimed);
		TestTrue(FString::Printf(TEXT("%s: AND LANDS 3 M PAST IT"), Which),
				 Apart(User, Origin + FVector(9.0f * M, 0.0f, 0.0f)) < 60.0f);
		TestTrue(FString::Printf(TEXT("%s: the enemy vaulted has not moved"), Which), Apart(Aimed, AimedWas) < 5.0f);
		TestTrue(FString::Printf(TEXT("%s: both are Crippled"), Which), IsCrippled(Aimed) && IsCrippled(Beside));
		if (!bBoss && TestTrue(TEXT("set-up: the enemy beside the landing was struck"), LostBy(Beside) > 0.0f))
		{
			TestEqual(TEXT("THE ENEMY VAULTED TAKES 50% MORE THAN THE LANDING'S OWN BLOW"),
					  LostBy(Aimed) / LostBy(Beside), 1.5f, 0.02f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPaleVaultLeapsAsBeforeTest,
	"Cataclysm.DeathDelivery.PaleVaultLeapsAsBeforeWithoutTheRowOrWithARowForAnotherSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL: with no row, and with the row on the Death Spear's special slot, aimed at the same enemy 6 m along +X, the
 * user lands at that enemy rather than past it, vaults over nothing, and the enemy aimed at takes what an enemy beside
 * it takes from the same landing.
 */
bool FCataclysmPaleVaultLeapsAsBeforeTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Aimed = EnemyAt(World, Origin + FVector(6.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Beside = EnemyAt(World, Origin + FVector(6.5f * M, 2.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && Aimed && Beside))
		{
			return false;
		}
		const TCHAR* Which = Lane == 0 ? TEXT("with no row") : TEXT("with the row on the special slot");
		if (Lane == 1)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementVaultsOverMetresStat, 3.0f,
						  TEXT("Item.Weapon.Spear, Element.Death, Slot.Special")}});
		}
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, PaleVaultCell, PaleVaultTags, TEXT("Pale Vault"), PaleVaultPercent);
		if (!Skill)
		{
			return false;
		}
		Skill->ClickedTarget = Aimed;
		if (!TestTrue(FString::Printf(TEXT("set-up: Pale Vault is used, %s"), Which), Use(User, Skill)))
		{
			return false;
		}
		TestNull(FString::Printf(TEXT("control: %s the leap vaults over nothing"), Which), Skill->VaultedOver.Get());
		TestTrue(FString::Printf(TEXT("control: %s the user does not land past the enemy"), Which),
				 User->GetActorLocation().X - Origin.X < 8.0f * M);
		if (TestTrue(TEXT("set-up: both enemies were struck"), LostBy(Aimed) > 0.0f && LostBy(Beside) > 0.0f))
		{
			TestEqual(FString::Printf(TEXT("control: %s the enemy aimed at takes the landing's own blow"), Which),
					  LostBy(Aimed) / LostBy(Beside), 1.0f, 0.02f);
		}
	}
	return true;
}

// ==========================================================================
// Wraith Knife: DTH-DAG-S-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWraithKnifeGoesToTheKnifeTest,
	"Cataclysm.DeathDelivery.WraithKnifeSecondPressTakesTheThrowerToTheKnifeAndCatchesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: the knife is thrown along +X; a quarter of a second later, about 6 m out, the key is let go and pressed
 * again. The thrower is put where the knife was, the knife is caught (the use ends), and the press cost no mana.
 */
bool FCataclysmWraithKnifeGoesToTheKnifeTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: a user"), User))
	{
		return false;
	}
	Carry(User, {{UCataclysmProjectileSkill::ProjectileRecastGoesToItStat, 1.0f, WraithKnifeRowTags}});
	UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(
		User, ECataclysmAbilitySlot::Special, WraithKnifeCell, WraithKnifeTags, TEXT("Wraith Knife"));
	if (!TestTrue(TEXT("set-up: Wraith Knife is thrown"), UseAimedAhead(User, Skill)))
	{
		return false;
	}
	Fly(World, Skill, 0.25f);
	ACataclysmProjectile* Knife = Skill->InFlight.Get();
	if (!TestNotNull(TEXT("set-up: the knife is out"), Knife))
	{
		return false;
	}
	const FVector KnifeAt = Knife->GetActorLocation();
	const float ManaBefore = ManaOf(User);
	TestTrue(TEXT("set-up: the knife is a few metres out"), FVector::Dist2D(KnifeAt, FVector::ZeroVector) > 3.0f * M);

	PressAgain(User, Skill);
	AddInfo(FString::Printf(TEXT("the knife was %.1f cm out; the thrower ended %.1f cm from it"),
							FVector::Dist2D(KnifeAt, FVector::ZeroVector), Apart(User, KnifeAt)));
	TestTrue(TEXT("THE SECOND PRESS WENT TO THE KNIFE"), Skill->bWentToTheShot);
	TestTrue(TEXT("AND THE THROWER STANDS WHERE THE KNIFE WAS"), Apart(User, KnifeAt) < 60.0f);
	TestFalse(TEXT("AND THE KNIFE IS CAUGHT: the use has ended"), Skill->IsActive());
	TestEqual(TEXT("AND THE PRESS COST NOTHING"), ManaOf(User), ManaBefore, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWraithKnifePressAsBeforeTest,
	"Cataclysm.DeathDelivery.WraithKnifePressBehavesAsBeforeWithoutTheRowOrOnceTheKnifeIsCaught",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL, the coordinating session's two lanes of 2026-12-14. Without the row, a press during the flight moves nobody,
 * the knife flies on, and a fresh use is refused. With the row, a press once the knife has come back and the cooldown
 * has passed is an ordinary throw: the thrower stays where it is and a new knife is out.
 */
bool FCataclysmWraithKnifePressAsBeforeTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// WITHOUT THE ROW.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Special, WraithKnifeCell, WraithKnifeTags, TEXT("Wraith Knife"));
		if (!TestTrue(TEXT("set-up: Wraith Knife is thrown"), UseAimedAhead(User, Skill)))
		{
			return false;
		}
		Fly(World, Skill, 0.25f);
		ACataclysmProjectile* Knife = Skill->InFlight.Get();
		if (!TestNotNull(TEXT("set-up: the knife is out"), Knife))
		{
			return false;
		}
		PressAgain(User, Skill);
		TestTrue(TEXT("control: without the row a press during the flight moves nobody"),
				 Apart(User, FVector::ZeroVector) < 5.0f);
		TestFalse(TEXT("control: and goes to nothing"), Skill->bWentToTheShot);
		TestTrue(TEXT("control: and the knife flies on"), Skill->InFlight.Get() == Knife);
		TestFalse(TEXT("control: and a fresh use is refused"), Use(User, Skill));
	}

	// WITH THE ROW, A PRESS AFTER THE CATCH.
	{
		const FVector Origin(0.0f, LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a second user"), User))
		{
			return false;
		}
		Carry(User, {{UCataclysmProjectileSkill::ProjectileRecastGoesToItStat, 1.0f, WraithKnifeRowTags}});
		UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Special, WraithKnifeCell, WraithKnifeTags, TEXT("Wraith Knife"));
		if (!TestTrue(TEXT("set-up: Wraith Knife is thrown"), UseAimedAhead(User, Skill))
			|| !TestTrue(TEXT("set-up: the knife comes back to the hand"),
						 FlyUntil(World, Skill, [Skill]() { return !Skill->IsActive(); }, 3.0f)))
		{
			return false;
		}
		// PAST THE SKILL'S OWN COOLDOWN, read from it: this grant takes the Special slot's 5 seconds, not the 1.5 the
		// shipped Wraith Knife row states, and 1.6 seconds after the catch was 2.6 after the throw.
		CataclysmTestWorld::RunClock(World, Skill->GetBaseCooldown() + 0.1f);
		if (!TestTrue(TEXT("control: with the row, a press after the catch is a use"), UseAimedAhead(User, Skill)))
		{
			return false;
		}
		TestNotNull(TEXT("control: an ordinary throw: a new knife is out"), Skill->InFlight.Get());
		TestTrue(TEXT("control: and the thrower has not moved"), Apart(User, Origin) < 5.0f);
		TestFalse(TEXT("control: and the press went to nothing"), Skill->bWentToTheShot);
	}
	return true;
}

// ==========================================================================
// Soul Lance: DTH-SPR-S-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulLanceRecalledTest,
	"Cataclysm.DeathDelivery.SoulLanceStaysWhereItStopsAndASecondPressRecallsItThroughWhatIsBetween",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row at 6 s: the lance is thrown 14 m along +X and stops; the use runs on, the lance stands there and is drawn.
 * An enemy is then put 7 m along, between the lance and the thrower, so only the recall can strike it. A second press
 * recalls the lance: the marker goes, the recall strikes that enemy, and the use ends when the lance arrives.
 *
 * FERVOUR, a second lane 30 m off along +Y: a user given a Fervour pool throws through five enemies 2 to 10 m along and
 * is paid 4, Soul Lance's cap a throw; the recall back through the same five pays 4 more, 8 in all, because the recall
 * counts as a throw of its own for the cap (accepted by the coordinating session, 2026-12-14). Were the recall counted
 * in the throw's cap it would pay nothing, and the pool would hold 4.
 */
bool FCataclysmSoulLanceRecalledTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: a user"), User))
	{
		return false;
	}
	Carry(User, {{UCataclysmProjectileSkill::ProjectileStaysSecondsStat, 6.0f, SoulLanceRowTags}});
	UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(
		User, ECataclysmAbilitySlot::Special, SoulLanceCell, SoulLanceTags, TEXT("Soul Lance"));
	if (!TestTrue(TEXT("set-up: Soul Lance is thrown"), UseAimedAhead(User, Skill))
		|| !TestTrue(TEXT("THE LANCE STANDS WHERE IT STOPPED"),
					 FlyUntil(World, Skill, [Skill]() { return Skill->bLanceStands; }, 2.0f)))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("the lance stands %.1f cm along"), Skill->LanceStandsAt.X));
	TestTrue(TEXT("about 14 m along"), FVector::Dist2D(Skill->LanceStandsAt, FVector(14.0f * M, 0.0f, 0.0f)) < 150.0f);
	TestTrue(TEXT("AND THE USE RUNS ON"), Skill->IsActive());
	TestNotNull(TEXT("AND THE LANCE IS DRAWN THERE"), Skill->DrawnLance.Get());

	ACataclysmEnemyCharacter* Between = EnemyAt(World, FVector(7.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: an enemy between"), Between))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("set-up: nothing has struck it yet"), LostBy(Between), 0.0f, 0.01f);

	PressAgain(User, Skill);
	TestEqual(TEXT("THE SECOND PRESS RECALLS THE LANCE"), Skill->Recalls, 1);
	TestFalse(TEXT("it no longer stands"), Skill->bLanceStands);
	TestNull(TEXT("and its marker is gone"), Skill->DrawnLance.Get());
	if (!TestTrue(TEXT("AND THE USE ENDS WHEN THE LANCE ARRIVES"),
				  FlyUntil(World, Skill, [Skill]() { return !Skill->IsActive(); }, 2.0f)))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("the enemy between lost %.1f"), LostBy(Between)));
	TestTrue(TEXT("AND THE RECALL STRUCK THE ENEMY BETWEEN"), LostBy(Between) > 0.0f);

	// FERVOUR: THE RECALL PAYS TO ITS OWN CAP.
	{
		const FVector Lane(0.0f, 30.0f * M, 0.0f);
		ACataclysmEnemyCharacter* Fervent = UserAt(World, Lane);
		UAbilitySystemComponent* Pool = Fervent ? UCataclysmTargeting::AbilitySystemOf(Fervent) : nullptr;
		if (!TestNotNull(TEXT("set-up: a second user, with an ability system"), Pool))
		{
			return false;
		}
		Pool->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Fervent));
		Pool->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
		Pool->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);
		const auto FervourOf = [Pool]()
		{ return Pool->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()); };
		for (int32 Index = 1; Index <= 5; ++Index)
		{
			if (!TestNotNull(TEXT("set-up: an enemy in the line"),
							 EnemyAt(World, Lane + FVector(2.0f * Index * M, 0.0f, 0.0f))))
			{
				return false;
			}
		}
		Carry(Fervent, {{UCataclysmProjectileSkill::ProjectileStaysSecondsStat, 6.0f, SoulLanceRowTags}});
		UCataclysmProjectileSkill* Thrown = Grant<UCataclysmProjectileSkill>(
			Fervent, ECataclysmAbilitySlot::Special, SoulLanceCell, SoulLanceTags, TEXT("Soul Lance"));
		if (!TestTrue(TEXT("set-up: the second lance is thrown"), UseAimedAhead(Fervent, Thrown))
			|| !TestTrue(TEXT("set-up: and stands"),
						 FlyUntil(World, Thrown, [Thrown]() { return Thrown->bLanceStands; }, 2.0f)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("Fervour after the throw: %.2f"), FervourOf()));
		TestEqual(TEXT("THE THROW THROUGH FIVE PAID 4, ITS CAP"), FervourOf(), 4.0f, 0.01f);
		PressAgain(Fervent, Thrown);
		if (!TestTrue(TEXT("set-up: the recall arrives"),
					  FlyUntil(World, Thrown, [Thrown]() { return !Thrown->IsActive(); }, 2.0f)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("Fervour after the recall: %.2f"), FervourOf()));
		TestEqual(TEXT("THE RECALL THROUGH THE SAME FIVE PAID 4 MORE, A CAP OF ITS OWN"), FervourOf(), 8.0f, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulLanceStaysItsSecondsTest,
	"Cataclysm.DeathDelivery.SoulLanceGoesAfterSixSecondsThenAPressIsAThrowAndWithoutTheRowNothingStays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row and no second press: the lance stands, and once its 6 seconds are up it goes and the use ends; a press
 * after that is an ordinary throw (the coordinating session's R2, 2026-12-14). CONTROL, no row: nothing stands, and the
 * use ends when the lance stops.
 */
bool FCataclysmSoulLanceStaysItsSecondsTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// WITH THE ROW AND NO SECOND PRESS.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		Carry(User, {{UCataclysmProjectileSkill::ProjectileStaysSecondsStat, 6.0f, SoulLanceRowTags}});
		UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Special, SoulLanceCell, SoulLanceTags, TEXT("Soul Lance"));
		if (!TestTrue(TEXT("set-up: Soul Lance is thrown"), UseAimedAhead(User, Skill))
			|| !TestTrue(TEXT("set-up: the lance stands"),
						 FlyUntil(World, Skill, [Skill]() { return Skill->bLanceStands; }, 2.0f)))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 5.0f);
		TestTrue(TEXT("it still stands at 5 seconds"), Skill->bLanceStands && Skill->IsActive());
		CataclysmTestWorld::RunClock(World, 1.2f);
		TestFalse(TEXT("ONCE ITS 6 SECONDS ARE UP IT GOES"), Skill->bLanceStands);
		TestNull(TEXT("with its marker"), Skill->DrawnLance.Get());
		TestFalse(TEXT("AND THE USE HAS ENDED"), Skill->IsActive());
		if (!TestTrue(TEXT("A PRESS AFTER THAT IS A USE"), UseAimedAhead(User, Skill)))
		{
			return false;
		}
		TestNotNull(TEXT("an ordinary throw: a new lance is out"), Skill->InFlight.Get());
		TestEqual(TEXT("and nothing was recalled"), Skill->Recalls, 0);
	}

	// CONTROL, NO ROW.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector(0.0f, LaneApart, 0.0f));
		if (!TestNotNull(TEXT("set-up: a second user"), User))
		{
			return false;
		}
		UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Special, SoulLanceCell, SoulLanceTags, TEXT("Soul Lance"));
		if (!TestTrue(TEXT("set-up: Soul Lance is thrown"), UseAimedAhead(User, Skill))
			|| !TestTrue(TEXT("control: without the row the use ends when the lance stops"),
						 FlyUntil(World, Skill, [Skill]() { return !Skill->IsActive(); }, 2.0f)))
		{
			return false;
		}
		TestFalse(TEXT("control: and nothing stands"), Skill->bLanceStands);
		TestNull(TEXT("control: and nothing is drawn"), Skill->DrawnLance.Get());
	}
	return true;
}

// --------------------------------------------------------------------------
// Open Grave's skill enchantment, DTH-GAX-M-5: "Within 6 seconds you may cast Open Grave again to leap back to where
// you started, leaving the pit behind." `movement_returns_within_seconds`.
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenGraveLeapsBackTest,
	"Cataclysm.DeathDelivery.OpenGraveSecondPressLeapsBackWithinSixSecondsLeavingThePitAndNothingElse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * WITH THE ROW: Open Grave leaps 9 m along +X and the use stays running. A held key is not a press. A hit taken does
 * not close the window. A press 1 s after the landing puts the user back where it began; the pit stays; an enemy near
 * the start takes nothing; no mana is spent; the move's end was noted at the landing and not again; and the press
 * started no cooldown: at 5.1 s after the leap, past the slot's 5 s, a press is an ordinary leap again. A SECOND USER
 * leaps and waits 6.1 s: the window closes with the user where it landed, and the next press is an ordinary leap that
 * goes 9 m further. CONTROL, NO ROW: the use ends at the landing.
 */
bool FCataclysmOpenGraveLeapsBackTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// WITH THE ROW, PRESSED AGAIN.
	{
		const FVector Origin = FVector::ZeroVector;
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* NearTheStart = EnemyAt(World, Origin + FVector(-1.0f * M, 2.0f * M, 0.0f));
		if (!TestNotNull(TEXT("set-up: a user"), User) || !TestNotNull(TEXT("set-up: an enemy near the start"),
																	   NearTheStart))
		{
			return false;
		}
		Carry(User, {{UCataclysmMovementSkill::MovementReturnsWithinSecondsStat, 6.0f, OpenGraveRowTags}});
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, OpenGraveCell, OpenGraveTags, TEXT("Open Grave"));
		const int32 PitsBefore = TerrainIn(World);
		if (!TestTrue(TEXT("set-up: Open Grave is used"), UseAimedAhead(User, Skill)))
		{
			return false;
		}
		const float LandedAlongCm = static_cast<float>(User->GetActorLocation().X - Origin.X);
		AddInfo(FString::Printf(TEXT("with the row: landed %.1f cm along; pits %d to %d"), LandedAlongCm, PitsBefore,
								TerrainIn(World)));
		TestEqual(TEXT("set-up: the leap lands 9 m along"), LandedAlongCm, 9.0f * M, 1.0f);
		TestTrue(TEXT("**THE USE RUNS ON AFTER THE LANDING**"), Skill->IsActive());
		TestTrue(TEXT("with the window open"), Skill->bMayReturn);
		TestTrue(TEXT("to where the leap began"), FVector::Dist2D(Skill->ReturnTo, Origin) < 1.0f);
		TestEqual(TEXT("and the landing opened its pit"), TerrainIn(World), PitsBefore + 1);
		UCataclysmAbilitySystemComponent* System = SystemOf(User);
		TestEqual(TEXT("THE MOVE'S END IS NOTED AT THE LANDING, as for every leap"),
				  System->SecondsSinceMovementSkillEnded(), 0.0f, 0.01f);

		PressHeld(User, Skill);
		TestTrue(TEXT("a held key is not a press: the user stays where it landed"),
				 FVector::Dist2D(User->GetActorLocation(), Origin) > 8.0f * M);

		System->NoteHitTaken(true);
		TestTrue(TEXT("**A HIT TAKEN DOES NOT CLOSE THE WINDOW**"), Skill->IsActive() && Skill->bMayReturn);

		CataclysmTestWorld::RunClock(World, 1.0f);
		const float LostBefore = LostBy(NearTheStart);
		const float ManaBefore = ManaOf(User);
		PressAgain(User, Skill);
		AddInfo(FString::Printf(TEXT("after the press: the user %.1f cm from the start; pits %d"),
								Apart(User, Origin), TerrainIn(World)));
		TestTrue(TEXT("**THE PRESS PUTS THE USER BACK WHERE IT BEGAN**"), Apart(User, Origin) < 5.0f);
		TestFalse(TEXT("and the use ends"), Skill->IsActive());
		TestEqual(TEXT("THE PIT STAYS"), TerrainIn(World), PitsBefore + 1);
		TestEqual(TEXT("the enemy near the start takes nothing from the return"), LostBy(NearTheStart), LostBefore,
				  0.01f);
		TestEqual(TEXT("the return costs nothing"), ManaOf(User), ManaBefore, 0.01f);
		TestEqual(TEXT("and the move's end is not noted again"), System->SecondsSinceMovementSkillEnded(), 1.0f, 0.05f);

		const float SecondsLeft = Skill->GetBaseCooldown() + 0.1f - 1.0f;
		CataclysmTestWorld::RunClock(World, SecondsLeft);
		const FVector BeforeTheNext = User->GetActorLocation();
		TestTrue(TEXT("THE RETURN STARTED NO COOLDOWN: past the leap's own, a press is a use"),
				 UseAimedAhead(User, Skill));
		TestEqual(TEXT("and an ordinary leap, 9 m along"),
				  static_cast<float>(User->GetActorLocation().X - BeforeTheNext.X), 9.0f * M, 1.0f);
	}

	// WITH THE ROW, LEFT ALONE PAST ITS SECONDS.
	{
		const FVector Origin(0.0f, LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a second user"), User))
		{
			return false;
		}
		Carry(User, {{UCataclysmMovementSkill::MovementReturnsWithinSecondsStat, 6.0f, OpenGraveRowTags}});
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, OpenGraveCell, OpenGraveTags, TEXT("Open Grave"));
		if (!TestTrue(TEXT("set-up: Open Grave is used"), UseAimedAhead(User, Skill)))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 5.9f);
		TestTrue(TEXT("at 5.9 s the window is still open"), Skill->IsActive() && Skill->bMayReturn);
		CataclysmTestWorld::RunClock(World, 0.2f);
		TestFalse(TEXT("**AT 6.1 S THE USE HAS ENDED**"), Skill->IsActive());
		TestFalse(TEXT("with the window shut"), Skill->bMayReturn);
		TestEqual(TEXT("and the user where it landed"), Apart(User, Origin), 9.0f * M, 1.0f);
		TestTrue(TEXT("A PRESS AFTER THAT IS A USE"), UseAimedAhead(User, Skill));
		TestEqual(TEXT("an ordinary leap: 9 m further on"), Apart(User, Origin), 18.0f * M, 1.0f);
	}

	// CONTROL, NO ROW.
	{
		const FVector Origin(0.0f, 2.0f * LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a third user"), User))
		{
			return false;
		}
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, OpenGraveCell, OpenGraveTags, TEXT("Open Grave"));
		if (!TestTrue(TEXT("set-up: Open Grave is used"), UseAimedAhead(User, Skill)))
		{
			return false;
		}
		TestFalse(TEXT("control: without the row the use ends at the landing"), Skill->IsActive());
		TestFalse(TEXT("control: with no window"), Skill->bMayReturn);
		TestEqual(TEXT("control: the user where it landed"), Apart(User, Origin), 9.0f * M, 1.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenGraveWindowBlocksNothingTest,
	"Cataclysm.DeathDelivery.OpenGraveReturnWindowKeepsNoOtherSkillWaitingAndSlowsNoWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A PLAYER, because only a player's presses wait for one another and slow the walk (`CommitAndBegin`). Open Grave with
 * the row is used: while its window is open the walking speed is what it was before, nothing counts as slowing the
 * player, and a Heavy strike is used at once. The strike's own swing then slows the walk as any swing does.
 */
bool FCataclysmOpenGraveWindowBlocksNothingTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// BUILT AS `CataclysmSkillUseSlowTests.cpp`'s `FSlowedPlayer` is: the stat lines and the speeds written before the
	// pawn takes its state, the attack speed again after, since taking it equips the default weapon.
	constexpr float WalkBase = 600.0f;
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	UCataclysmAbilitySystemComponent* System = State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!TestNotNull(TEXT("set-up: a player state with an ability system"), System))
	{
		return false;
	}
	System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetMovementSpeedAttribute(), WalkBase);
	System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 2.0f);
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.FindOrAdd(FName(TEXT("movement_speed"))).Base = WalkBase;
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = 6.0f;
		Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(OpenGraveRowTags);
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmMovementSkill::MovementReturnsWithinSecondsStat));
		Line.Base = 0.0f;
		Line.Modifiers.Add(Row);
		System->SetStatInputs(MoveTemp(Inputs));
	}
	ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	const UCharacterMovementComponent* Walk = Player ? Player->GetCharacterMovement() : nullptr;
	if (!TestNotNull(TEXT("set-up: a player with a movement component"), Walk))
	{
		return false;
	}
	Player->SetPlayerState(State);
	Player->OnRep_PlayerState();
	System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 2.0f);
	System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
	System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
	auto GrantOn = [System, Player](UClass* Class, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags,
									const TCHAR* Name) -> UCataclysmSkillTemplate*
	{
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(Class, Slot, /*Level=*/1, Player);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSkillTemplate* Granted = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = Name;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
		}
		return Granted;
	};
	UCataclysmMovementSkill* Grave = Cast<UCataclysmMovementSkill>(GrantOn(
		UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Movement, OpenGraveCell, OpenGraveTags,
		TEXT("Open Grave")));
	UCataclysmSkillTemplate* Strike = GrantOn(UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy,
											  TEXT("Radius=3; Angle=120"), TEXT("Element.Death, Type.Melee, Slot.Heavy"),
											  TEXT("Strike"));
	if (!TestNotNull(TEXT("set-up: Open Grave"), Grave) || !TestNotNull(TEXT("set-up: a Heavy strike"), Strike))
	{
		return false;
	}
	const float WalkBefore = Walk->MaxWalkSpeed;
	TestTrue(TEXT("set-up: the player walks"), WalkBefore > 0.0f);
	if (!TestTrue(TEXT("set-up: Open Grave is used"), UseAimedAhead(Player, Grave)))
	{
		return false;
	}
	// A PLAYER'S LEAP TAKES ITS TIME IN THE AIR (2026-12-23).
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestTrue(TEXT("set-up: its window is open"), Grave->IsActive() && Grave->bMayReturn);
	AddInfo(FString::Printf(TEXT("walking speed %.1f before, %.1f in the window"), WalkBefore, Walk->MaxWalkSpeed));
	TestEqual(TEXT("**IN THE WINDOW THE PLAYER WALKS AT ITS FULL SPEED**"), Walk->MaxWalkSpeed, WalkBefore, 0.01f);
	TestFalse(TEXT("and nothing counts as slowing it"), System->IsSlowedBySkillUse());
	CataclysmTestWorld::RunClock(World, 0.5f);
	System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
	TestTrue(TEXT("**AND ANOTHER SKILL IS USED AT ONCE**"),
			 System->TryActivateAbility(Strike->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false));
	TestTrue(TEXT("while the window stays open"), Grave->IsActive() && Grave->bMayReturn);
	return true;
}

// --------------------------------------------------------------------------
// Parting Shot's skill enchantment, DTH-XB-M-3: "Parting Shot leaps backward, away from where you aim, and looses its
// bolt at the nearest enemy to where you left." `movement_leaps_backward`.
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPartingShotLeapsBackwardTest,
	"Cataclysm.DeathDelivery.PartingShotLeapsAwayFromTheAimAndShootsTheNearestEnemyToWhereItLeft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Each lane: the user at its origin aims 20 m along +X. Three enemies: one 4 m to the side of the start, one 11 m
 * behind the start, one 11 m ahead of it. So the one beside the start is more than 10 m from either landing, and each
 * of the other two is 1 m from one landing and 11 m from the start. PARTING SHOT LOOSES ITS BOLT AS IT LANDS AND THE
 * BOLT FLIES (the owner's ruling of 2026-12-14; `UCataclysmMovementSkill::LoosesBolts`): as the use lands nobody has
 * lost anything and nobody is Crippled, and one bolt is in the air, priced as the skill's own blow and flying at 3000 cm
 * a second; stepped with no clock, it strikes and Cripples its enemy after the flight its distance takes, and no other.
 * WITH THE ROW the user lands 10 m BEHIND the start and the bolt goes to the enemy beside the start. CONTROL, NO ROW:
 * the user lands 10 m ahead and the bolt goes to the enemy ahead. A ROW RAISING ITS TARGETS BY 2, no backward row, two
 * more enemies 3 m either side of the enemy ahead: three bolts, each striking its own enemy.
 */
bool FCataclysmPartingShotLeapsBackwardTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bRow = Lane == 0;
		const bool bThree = Lane == 2;
		const TCHAR* Which = bRow ? TEXT("with the row") : bThree ? TEXT("with two more targets") : TEXT("with no row");
		const FVector Origin(0.0f, Lane * LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Beside = EnemyAt(World, Origin + FVector(0.0f, 4.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Behind = EnemyAt(World, Origin + FVector(-11.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Ahead = EnemyAt(World, Origin + FVector(11.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* AheadLeft =
			bThree ? EnemyAt(World, Origin + FVector(11.0f * M, 3.0f * M, 0.0f)) : nullptr;
		ACataclysmEnemyCharacter* AheadRight =
			bThree ? EnemyAt(World, Origin + FVector(11.0f * M, -3.0f * M, 0.0f)) : nullptr;
		if (!TestTrue(FString::Printf(TEXT("set-up: a user and its enemies, %s"), Which),
					  User && Beside && Behind && Ahead && (!bThree || (AheadLeft && AheadRight))))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementLeapsBackwardStat, 1.0f, PartingShotRowTags}});
		}
		if (bThree)
		{
			Carry(User, {{TEXT("shape_max_targets"), 2.0f, PartingShotRowTags}});
		}
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, PartingShotCell, PartingShotTags, TEXT("Parting Shot"));
		if (!TestTrue(FString::Printf(TEXT("set-up: Parting Shot is used, %s"), Which), UseAimedAhead(User, Skill)))
		{
			return false;
		}
		ACataclysmEnemyCharacter* Target = bRow ? Beside : Ahead;
		const float AlongCm = static_cast<float>(User->GetActorLocation().X - Origin.X);
		const float LostAtTheLanding = LostBy(Beside) + LostBy(Behind) + LostBy(Ahead)
			+ (bThree ? LostBy(AheadLeft) + LostBy(AheadRight) : 0.0f);
		const bool bCrippledAtTheLanding = IsCrippled(Target);
		const int32 Bolts = Skill->LastPartingBolts.Num();
		ACataclysmProjectile* Bolt = Bolts > 0 ? Skill->LastPartingBolts[0].Get() : nullptr;
		const float BoltSpeed = Bolt ? Bolt->SpeedCmPerSecond : 0.0f;
		const float BoltPercent = Bolt ? Bolt->DamagePercentOfAHit() : 0.0f;
		const float DistanceCm = static_cast<float>(FVector::Dist2D(User->GetActorLocation(), Target->GetActorLocation()));

		// THE BOLTS FLY, stepped at sixty steps a second with no clock (`FlyUntil`): the clock moves no shot.
		int32 FirstBoltSteps = 0;
		for (int32 Steps = 0; Steps < 600; ++Steps)
		{
			bool bAnyInTheAir = false;
			for (const TWeakObjectPtr<ACataclysmProjectile>& One : Skill->LastPartingBolts)
			{
				if (One.IsValid() && !One->bFinished)
				{
					bAnyInTheAir = true;
					One->Step(1.0f / 60.0f);
				}
			}
			if (Bolt && !Bolt->bFinished)
			{
				FirstBoltSteps = Steps + 1;
			}
			if (!bAnyInTheAir)
			{
				break;
			}
		}
		const float FlightSeconds = FirstBoltSteps / 60.0f;
		AddInfo(FString::Printf(TEXT("%s: landed %.1f cm along; at the landing lost %.1f; bolts %d at %.0f cm/s and %.1f%% "
									 "(the skill's %.1f%%); the first flew %.3f s for %.1f cm; lost: beside %.1f, behind "
									 "%.1f, ahead %.1f, ahead left %.1f, ahead right %.1f"),
								Which, AlongCm, LostAtTheLanding, Bolts, BoltSpeed, BoltPercent,
								Skill->GetDamagePercent(), FlightSeconds, DistanceCm, LostBy(Beside), LostBy(Behind),
								LostBy(Ahead), AheadLeft ? LostBy(AheadLeft) : 0.0f,
								AheadRight ? LostBy(AheadRight) : 0.0f));

		TestEqual(TEXT("**AS IT LANDS NOBODY HAS LOST ANYTHING**"), LostAtTheLanding, 0.0f, 0.01f);
		TestFalse(TEXT("**AND ITS ENEMY IS NOT YET CRIPPLED**"), bCrippledAtTheLanding);
		TestEqual(TEXT("**ITS BOLT FLIES AT 3000 CM A SECOND**"), BoltSpeed, 3000.0f, 0.01f);
		TestEqual(TEXT("priced as the skill's own blow"), BoltPercent, Skill->GetDamagePercent(), 0.01f);
		// IT STOPS AT CONTACT, its body and the enemy's capsule short of the enemy's centre, and steps in sixtieths.
		TestTrue(TEXT("**AND ARRIVES AFTER THE FLIGHT ITS DISTANCE TAKES**"),
				 FlightSeconds >= (DistanceCm - 150.0f) / 3000.0f && FlightSeconds <= DistanceCm / 3000.0f + 2.0f / 60.0f);
		TestTrue(TEXT("**WHERE IT STRIKES ITS ENEMY**"), LostBy(Target) > 0.0f);
		TestTrue(TEXT("**AND CRIPPLES IT**"), IsCrippled(Target));
		if (bRow)
		{
			TestEqual(TEXT("one bolt"), Bolts, 1);
			TestEqual(TEXT("**WITH THE ROW THE LEAP GOES 10 M AWAY FROM THE AIM**"), AlongCm, -10.0f * M, 1.0f);
			TestEqual(TEXT("not the enemy 1 m from where it landed"), LostBy(Behind), 0.0f, 0.01f);
			TestEqual(TEXT("nor the enemy ahead"), LostBy(Ahead), 0.0f, 0.01f);
		}
		else if (!bThree)
		{
			TestEqual(TEXT("control: one bolt"), Bolts, 1);
			TestEqual(TEXT("control: without the row the leap goes 10 m toward the aim"), AlongCm, 10.0f * M, 1.0f);
			TestEqual(TEXT("control: not the enemy beside the start"), LostBy(Beside), 0.0f, 0.01f);
			TestFalse(TEXT("control: which is not Crippled"), IsCrippled(Beside));
		}
		else
		{
			TestEqual(TEXT("**THREE TARGETS, THREE BOLTS**"), Bolts, 3);
			TestTrue(TEXT("**EACH STRIKES ITS OWN ENEMY: the one to the left**"), LostBy(AheadLeft) > 0.0f);
			TestTrue(TEXT("**and the one to the right**"), LostBy(AheadRight) > 0.0f);
			TestEqual(TEXT("each struck once: the enemy ahead lost what the one to the left did"), LostBy(Ahead),
					  LostBy(AheadLeft), 0.01f);
			TestEqual(TEXT("and the enemy beside the start, out of reach, nothing"), LostBy(Beside), 0.0f, 0.01f);
		}
	}
	return true;
}

// --------------------------------------------------------------------------
// Marrow Lance's skill enchantment, DTH-STF-H-3: "Your Marrow Lance splinters where it ends into 5 shards in a fan, each
// dealing 40% of its damage." `projectile_splinters_at_end` and `projectile_splinter_damage`.
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMarrowLanceSplintersTest,
	"Cataclysm.DeathDelivery.MarrowLanceSplintersWhereItEndsIntoFiveShardsAtFortyPercentThatDetonateNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Each lane: the user at its origin throws Marrow Lance along +X; it flies its 14 m. An enemy 3 m along is on its line;
 * three enemies stand 4 m past its end, at 0 and at 20 degrees either side; one stands 8 m past its end on the line;
 * the user's minion 7 m along, half a metre aside, is on the lance's line; its minion 3 m past the end is on the middle
 * shard's. WITH THE ROWS: five shards fly from where the lance ended, at -20, -10, 0, +10 and +20 degrees; each carries
 * 40% of the lance's damage and pierces as it does; the three enemies past the end are struck and carry Necrosis; the
 * enemy 8 m past is beyond a shard's 5 m; the enemy the lance struck is not struck again; the lance's minion explodes and
 * the shards' does not, so one detonation in all. CONTROL, NO ROW: no shard, nothing past the end struck, and the
 * lance's minion explodes as before.
 */
bool FCataclysmMarrowLanceSplintersTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FGameplayTag Necrosis =
		FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Necrosis")), /*ErrorIfNotFound=*/false);
	if (!TestTrue(TEXT("set-up: the vocabulary has Necrosis's tag"), Necrosis.IsValid()))
	{
		return false;
	}

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const TCHAR* Which = bRow ? TEXT("with the rows") : TEXT("with no row");
		const FVector Origin(0.0f, Lane * LaneApart, 0.0f);
		const FVector End = Origin + FVector(14.0f * M, 0.0f, 0.0f);
		const FVector Left = FVector(FMath::Cos(FMath::DegreesToRadians(20.0f)),
									 FMath::Sin(FMath::DegreesToRadians(20.0f)), 0.0f);
		const FVector Right(Left.X, -Left.Y, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* OnTheLine = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* PastMiddle = EnemyAt(World, End + FVector(4.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* PastLeft = EnemyAt(World, End + Left * 4.0f * M);
		ACataclysmEnemyCharacter* PastRight = EnemyAt(World, End + Right * 4.0f * M);
		ACataclysmEnemyCharacter* FarPast = EnemyAt(World, End + FVector(8.0f * M, 0.0f, 0.0f));
		ACataclysmMinion* LanceMinion = User
			? ACataclysmMinion::Spawn(User, Origin + FVector(7.0f * M, 0.5f * M, 0.0f), 20.0f, false, TEXT("Imp"))
			: nullptr;
		ACataclysmMinion* ShardMinion = User
			? ACataclysmMinion::Spawn(User, End + FVector(3.0f * M, 0.0f, 0.0f), 20.0f, false, TEXT("Imp"))
			: nullptr;
		if (!TestTrue(FString::Printf(TEXT("set-up: a user, six enemies and two minions, %s"), Which),
					  User && OnTheLine && PastMiddle && PastLeft && PastRight && FarPast && LanceMinion
						  && ShardMinion))
		{
			return false;
		}
		LanceMinion->RecordExplosionRadius(3.0f * M);
		ShardMinion->RecordExplosionRadius(3.0f * M);
		if (bRow)
		{
			Carry(User, {{UCataclysmProjectileSkill::ProjectileSplintersAtEndStat, 5.0f, MarrowLanceRowTags},
						 {UCataclysmProjectileSkill::ProjectileSplinterDamageStat, 40.0f, MarrowLanceRowTags}});
		}
		UCataclysmProjectileSkill* Lance = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Heavy, MarrowLanceCell, MarrowLanceTags, TEXT("Marrow Lance"));
		if (!TestTrue(FString::Printf(TEXT("set-up: Marrow Lance is thrown, %s"), Which), UseAimedAhead(User, Lance)))
		{
			return false;
		}
		ACataclysmProjectile* Shot = Lance->InFlight.Get();
		if (!TestNotNull(FString::Printf(TEXT("set-up: the lance is in the air, %s"), Which), Shot))
		{
			return false;
		}
		const float LanceDamagePercent = Shot->DamagePercentOfAHit();
		const float OnTheLineBefore = 0.0f;
		const TArray<ACataclysmProjectile*> Shards = FlyWithItsSplits(World, Shot);
		const float LanceEndedAlongCm = static_cast<float>(Shot->FurthestReached.X - Origin.X);
		const float OnTheLineLost = LostBy(OnTheLine);
		AddInfo(FString::Printf(TEXT("%s: the lance ended %.1f cm along (%s); %d shards; lost: on the line %.1f, past "
									 "middle %.1f, left %.1f, right %.1f, far %.1f; minions detonated %d"),
								Which, LanceEndedAlongCm, Shot->WhyItStopped(), Shards.Num(), OnTheLineLost,
								LostBy(PastMiddle), LostBy(PastLeft), LostBy(PastRight), LostBy(FarPast),
								Lance->MinionsDetonated));
		TestEqual(TEXT("set-up: the lance flies its 14 m"), LanceEndedAlongCm, 14.0f * M, 5.0f);
		TestTrue(TEXT("set-up: and strikes the enemy on its line"), OnTheLineLost > OnTheLineBefore);
		TestFalse(TEXT("set-up: whose minion on its line has exploded"), IsValid(LanceMinion));

		if (!bRow)
		{
			TestEqual(TEXT("control: without the rows the lance splinters into nothing"), Shards.Num(), 0);
			TestEqual(TEXT("control: and nothing past its end is struck"),
					  LostBy(PastMiddle) + LostBy(PastLeft) + LostBy(PastRight), 0.0f, 0.01f);
			TestEqual(TEXT("control: one minion exploded"), Lance->MinionsDetonated, 1);
			continue;
		}

		if (!TestEqual(TEXT("**WITH THE ROWS THE LANCE SPLINTERS INTO FIVE SHARDS**"), Shards.Num(), 5))
		{
			return false;
		}
		TArray<float> Degrees;
		for (const ACataclysmProjectile* Shard : Shards)
		{
			const FVector Way = Shard->TravelDirection().GetSafeNormal2D();
			Degrees.Add(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)));
			TestEqual(TEXT("each from where the lance ended"),
					  static_cast<float>(Shard->StartedAt.X - Origin.X), LanceEndedAlongCm, 5.0f);
			TestEqual(TEXT("**EACH CARRIES 40% OF THE LANCE'S DAMAGE**"), Shard->DamagePercentOfAHit(),
					  LanceDamagePercent * 0.4f, 0.01f);
			TestTrue(TEXT("and detonates nothing"), Shard->bDetonatesNoMinions);
		}
		Degrees.Sort();
		AddInfo(FString::Printf(TEXT("shard headings: %.1f, %.1f, %.1f, %.1f, %.1f degrees"), Degrees[0], Degrees[1],
								Degrees[2], Degrees[3], Degrees[4]));
		const float Fan[] = {-20.0f, -10.0f, 0.0f, 10.0f, 20.0f};
		for (int32 Index = 0; Index < 5; ++Index)
		{
			TestEqual(TEXT("**IN A FAN 40 DEGREES ACROSS, EVENLY**"), Degrees[Index], Fan[Index], 0.5f);
		}
		TestTrue(TEXT("**THE ENEMY 4 M PAST THE END, ON THE LINE, IS STRUCK**"), LostBy(PastMiddle) > 0.0f);
		TestTrue(TEXT("and the one 20 degrees to the left"), LostBy(PastLeft) > 0.0f);
		TestTrue(TEXT("and the one 20 degrees to the right"), LostBy(PastRight) > 0.0f);
		TestTrue(TEXT("THE SHARDS CARRY NECROSIS"), SystemOf(PastMiddle)->HasMatchingGameplayTag(Necrosis)
					 && SystemOf(PastLeft)->HasMatchingGameplayTag(Necrosis)
					 && SystemOf(PastRight)->HasMatchingGameplayTag(Necrosis));
		TestEqual(TEXT("a shard flies 5 m: the enemy 8 m past the end is not struck"), LostBy(FarPast), 0.0f, 0.01f);
		TestEqual(TEXT("the enemy the lance struck is not struck again"), LostBy(OnTheLine), OnTheLineLost, 0.01f);
		TestTrue(TEXT("**THE SHARDS' MINION STANDS**"), IsValid(ShardMinion));
		TestEqual(TEXT("one minion exploded in all, the lance's"), Lance->MinionsDetonated, 1);
	}
	return true;
}

// --------------------------------------------------------------------------
// Nightshade's skill enchantment, DTH-FST-S-2: "Nightshade's vial bounces on from where it breaks 2-3 times, 4 meters
// each toward the nearest enemy, breaking again each time." `projectile_break_bounces` and
// `projectile_break_bounce_metres`.
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNightshadeBouncesTest,
	"Cataclysm.DeathDelivery.NightshadeBreaksAgainOnTheNearestEnemyNotYetBrokenOnWithinFourMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Each lane: the user at its origin throws Nightshade at enemy A, 8 m along +X. The vial breaks where it first touches A,
 * which is short of A by its 2 m radius and A's body, so the break is somewhere from about 5.4 m to 8 m along the line;
 * the enemies it bounces to stand in a column beside A so that their distances hold for any break in that stretch.
 * CHAIN, rows of 2 bounces and 4 m: B 3 m aside of A (3 to 3.6 m from the break), C 3.5 m further aside (6.5 m or more
 * from the break), D 3.5 m further still. The vial breaks on A, bounces to B (the nearest within 4 m not yet broken on),
 * then to C, and stops at its 2: A, B and C are struck and Crippled, D is not, 2 breaks after the first. EACH BOUNCE
 * FLIES (the owner's ruling of 2026-12-14): when the thrown vial has broken, B has lost nothing, and the first bounce is
 * a vial in the air from where it broke; it reaches B only after its flight. ONE ENEMY, the same rows: exactly one break. REACH, the same rows: one more enemy 5 m aside of A, 5 m or more from the break: not
 * reached, one break. CONTROL, NO ROW, the chain's layout: only A is struck.
 */
bool FCataclysmNightshadeBouncesTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	enum class ELane : uint8 { Chain, OneEnemy, Reach, NoRow };
	for (const ELane Lane : {ELane::Chain, ELane::OneEnemy, ELane::Reach, ELane::NoRow})
	{
		const TCHAR* Which = Lane == ELane::Chain ? TEXT("the chain")
			: Lane == ELane::OneEnemy			   ? TEXT("one enemy")
			: Lane == ELane::Reach				   ? TEXT("reach")
												   : TEXT("no row");
		const FVector Origin(0.0f, static_cast<float>(static_cast<int32>(Lane)) * LaneApart, 0.0f);
		const FVector BreakAt = Origin + FVector(8.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* A = EnemyAt(World, BreakAt);
		ACataclysmEnemyCharacter* B = nullptr;
		ACataclysmEnemyCharacter* C = nullptr;
		ACataclysmEnemyCharacter* D = nullptr;
		ACataclysmEnemyCharacter* OutOfReach = nullptr;
		if (Lane == ELane::Chain || Lane == ELane::NoRow)
		{
			B = EnemyAt(World, BreakAt + FVector(0.0f, 3.0f * M, 0.0f));
			C = EnemyAt(World, BreakAt + FVector(0.0f, 6.5f * M, 0.0f));
			D = EnemyAt(World, BreakAt + FVector(0.0f, 10.0f * M, 0.0f));
		}
		if (Lane == ELane::Reach)
		{
			OutOfReach = EnemyAt(World, BreakAt + FVector(0.0f, 5.0f * M, 0.0f));
		}
		if (!TestTrue(FString::Printf(TEXT("set-up: a user and its enemies, %s"), Which),
					  User && A && (Lane == ELane::OneEnemy || Lane == ELane::Reach ? true : B && C && D)
						  && (Lane != ELane::Reach || OutOfReach)))
		{
			return false;
		}
		if (Lane != ELane::NoRow)
		{
			Carry(User, {{UCataclysmProjectileSkill::ProjectileBreakBouncesStat, 2.0f, NightshadeRowTags},
						 {UCataclysmProjectileSkill::ProjectileBreakBounceMetresStat, 4.0f, NightshadeRowTags}});
		}
		UCataclysmProjectileSkill* Vial = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Special, NightshadeCell, NightshadeTags, TEXT("Nightshade"));
		if (!TestTrue(FString::Printf(TEXT("set-up: Nightshade is thrown, %s"), Which), UseAimedAt(User, Vial, BreakAt)))
		{
			return false;
		}
		ACataclysmProjectile* Shot = Vial->InFlight.Get();
		if (!TestNotNull(FString::Printf(TEXT("set-up: the vial is in the air, %s"), Which), Shot))
		{
			return false;
		}
		for (int32 Steps = 0; IsValid(Shot) && Steps < 600 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
		}
		const ACataclysmProjectile* FirstBounce = BounceIn(World, User, 1);
		const bool bFirstBounceInTheAir = FirstBounce && !FirstBounce->bFinished;
		const float BLostAtTheFirstBreak = B ? LostBy(B) : 0.0f;
		const int32 Bounces = FlyEveryShot(World, User);
		const float FirstBounceFlewCm =
			FirstBounce ? static_cast<float>(FVector::Dist2D(FirstBounce->StartedAt, FirstBounce->FurthestReached)) : 0.0f;
		AddInfo(FString::Printf(TEXT("%s: broke %.1f cm short of A (%s); bounces %d, the first flew %.1f cm; lost: A "
									 "%.1f, B %.1f (%.1f at the first break), C %.1f, D %.1f, out of reach %.1f"),
								Which, FVector::Dist2D(Shot->GetActorLocation(), BreakAt), Shot->WhyItStopped(), Bounces,
								FirstBounceFlewCm, LostBy(A), B ? LostBy(B) : 0.0f, BLostAtTheFirstBreak,
								C ? LostBy(C) : 0.0f, D ? LostBy(D) : 0.0f, OutOfReach ? LostBy(OutOfReach) : 0.0f));
		TestTrue(FString::Printf(TEXT("set-up: the vial breaks on the enemy at its aim, %s"), Which), LostBy(A) > 0.0f);
		TestTrue(FString::Printf(TEXT("set-up: and Cripples it, %s"), Which), IsCrippled(A));

		switch (Lane)
		{
		case ELane::Chain:
			TestEqual(TEXT("**WITH THE ROWS IT BREAKS TWICE MORE**"), Bounces, 2);
			TestTrue(TEXT("**THE FIRST BOUNCE IS A VIAL IN THE AIR WHEN THE THROWN ONE HAS BROKEN**"),
					 bFirstBounceInTheAir);
			TestEqual(TEXT("and B has lost nothing then"), BLostAtTheFirstBreak, 0.0f, 0.01f);
			TestTrue(TEXT("the first bounce flew more than a metre to reach B"), FirstBounceFlewCm > 1.0f * M);
			TestTrue(TEXT("**ON B, THE NEAREST WITHIN 4 M NOT YET BROKEN ON**"), LostBy(B) > 0.0f);
			TestTrue(TEXT("and Cripples it"), IsCrippled(B));
			TestTrue(TEXT("**THEN ON C, 3.5 M FROM B**"), LostBy(C) > 0.0f);
			TestTrue(TEXT("and Cripples it"), IsCrippled(C));
			TestEqual(TEXT("and stops at its two bounces: D is not struck"), LostBy(D), 0.0f, 0.01f);
			break;
		case ELane::OneEnemy:
			TestEqual(TEXT("**ONE ENEMY: EXACTLY ONE BREAK**"), Bounces, 0);
			break;
		case ELane::Reach:
			TestEqual(TEXT("**AN ENEMY 5 M OR MORE FROM THE BREAK IS NOT REACHED**"), Bounces, 0);
			TestEqual(TEXT("and loses nothing"), LostBy(OutOfReach), 0.0f, 0.01f);
			break;
		case ELane::NoRow:
			TestEqual(TEXT("control: without the rows it breaks once"), Bounces, 0);
			TestEqual(TEXT("control: B, C and D lose nothing"), LostBy(B) + LostBy(C) + LostBy(D), 0.0f, 0.01f);
			break;
		}
	}
	return true;
}

// --------------------------------------------------------------------------
// Severing Rush's skill enchantment, DTH-FST-M-1: "Hold Severing Rush to rush 3 times in a row, each 6 meters toward
// where you aim." `movement_rushes_while_held` and `movement_rush_metres`. The cooldown starts at the press, as today.
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSeveringRushThreeRushesTest,
	"Cataclysm.DeathDelivery.SeveringRushHeldRushesThreeTimesSixMetresEachAndALetGoEndsTheChain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Each lane: the user at its origin aims at a point 50 m along +X. HELD, rows of 3 rushes and 6 m: the press rushes 6 m
 * and the use runs on; 0.2 s later a second rush reaches 12 m and 0.2 s after that a third reaches 18 m, and the use
 * ends. Enemies 3, 9 and 15 m along, one on each rush's line, are all struck; one 21 m along is not. Mana is spent once,
 * at the press. The cooldown started at the press: at the slot's cooldown and 0.1 s after the press, a press is a use
 * again. LET GO AFTER THE SECOND, the same rows: the key comes up after the second rush, and the use ends there at 12 m,
 * with no third rush after. CONTROL, NO ROW: one charge of 12 m that ends at once.
 */
bool FCataclysmSeveringRushThreeRushesTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const float Between = UCataclysmMovementSkill::SecondsBetweenRushes;
	// EACH CHECK RUNS ONE CLOCK STEP (0.05 S) PAST THE GAP, and stays short of the rush after it (twice the gap): a timer
	// set before the world's timer manager has first ticked starts counting a step late, which is the first lane's.
	const float Check = Between + 0.06f;
	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bHeld = Lane == 0;
		const bool bLetGo = Lane == 1;
		const bool bRow = Lane < 2;
		const TCHAR* Which = bHeld ? TEXT("held") : bLetGo ? TEXT("let go after the second") : TEXT("no row");
		const FVector Origin(0.0f, Lane * LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* First = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Second = EnemyAt(World, Origin + FVector(9.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Third = EnemyAt(World, Origin + FVector(15.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Beyond = EnemyAt(World, Origin + FVector(21.0f * M, 0.0f, 0.0f));
		if (!TestTrue(FString::Printf(TEXT("set-up: a user and four enemies, %s"), Which),
					  User && First && Second && Third && Beyond))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementRushesWhileHeldStat, 3.0f, SeveringRushRowTags},
						 {UCataclysmMovementSkill::MovementRushMetresStat, 6.0f, SeveringRushRowTags}});
		}
		UCataclysmMovementSkill* Rush = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, SeveringRushCell, SeveringRushTags, TEXT("Severing Rush"));
		const float ManaBefore = ManaOf(User);
		if (!TestTrue(FString::Printf(TEXT("set-up: Severing Rush is used, %s"), Which),
					  UseAimedAt(User, Rush, Origin + FVector(50.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		const float AfterOneCm = static_cast<float>(User->GetActorLocation().X - Origin.X);
		const float ManaAfterThePress = ManaOf(User);
		if (!bRow)
		{
			AddInfo(FString::Printf(TEXT("no row: charged %.1f cm"), AfterOneCm));
			TestEqual(TEXT("control: without the rows one charge goes the skill's 12 m"), AfterOneCm, 12.0f * M, 1.0f);
			TestFalse(TEXT("control: and the use ends at once"), Rush->IsActive());
			continue;
		}
		TestEqual(TEXT("**THE PRESS RUSHES 6 M**"), AfterOneCm, 6.0f * M, 1.0f);
		TestTrue(TEXT("and the use runs on"), Rush->IsActive());
		TestTrue(TEXT("having spent its mana"), ManaAfterThePress < ManaBefore);

		CataclysmTestWorld::RunClock(World, Check);
		const float AfterTwoCm = static_cast<float>(User->GetActorLocation().X - Origin.X);
		TestEqual(TEXT("**0.2 S LATER A SECOND RUSH REACHES 12 M**"), AfterTwoCm, 12.0f * M, 1.0f);
		TestEqual(TEXT("for no more mana"), ManaOf(User), ManaAfterThePress, 0.01f);

		if (bLetGo)
		{
			LetGo(User, Rush);
			TestFalse(TEXT("**LETTING GO AFTER THE SECOND RUSH ENDS THE USE**"), Rush->IsActive());
			CataclysmTestWorld::RunClock(World, 1.0f);
			AddInfo(FString::Printf(TEXT("let go: %.1f cm, then %.1f cm a second later; %d rushes"), AfterTwoCm,
									static_cast<float>(User->GetActorLocation().X - Origin.X), Rush->RushesMade));
			TestEqual(TEXT("and no third rush follows"), static_cast<float>(User->GetActorLocation().X - Origin.X),
					  12.0f * M, 1.0f);
			TestEqual(TEXT("two rushes made"), Rush->RushesMade, 2);
			continue;
		}

		CataclysmTestWorld::RunClock(World, Check);
		const float AfterThreeCm = static_cast<float>(User->GetActorLocation().X - Origin.X);
		AddInfo(FString::Printf(TEXT("held: %.1f, %.1f, %.1f cm; lost: %.1f, %.1f, %.1f, beyond %.1f; mana %.1f to %.1f"),
								AfterOneCm, AfterTwoCm, AfterThreeCm, LostBy(First), LostBy(Second), LostBy(Third),
								LostBy(Beyond), ManaBefore, ManaOf(User)));
		TestEqual(TEXT("**AND A THIRD REACHES 18 M**"), AfterThreeCm, 18.0f * M, 1.0f);
		TestFalse(TEXT("**AFTER WHICH THE USE ENDS**"), Rush->IsActive());
		TestEqual(TEXT("three rushes made"), Rush->RushesMade, 3);
		TestEqual(TEXT("mana spent once, at the press"), ManaOf(User), ManaAfterThePress, 0.01f);
		TestTrue(TEXT("the enemy on the first rush's line is struck"), LostBy(First) > 0.0f);
		TestTrue(TEXT("**AND THE ONE ON THE SECOND'S**"), LostBy(Second) > 0.0f);
		TestTrue(TEXT("**AND THE ONE ON THE THIRD'S**"), LostBy(Third) > 0.0f);
		TestEqual(TEXT("and none 21 m along"), LostBy(Beyond), 0.0f, 0.01f);

		CataclysmTestWorld::RunClock(World, Rush->GetBaseCooldown() + 0.1f - 2.0f * Check);
		TestTrue(TEXT("**THE COOLDOWN STARTED AT THE PRESS: past it, counted from the press, a press is a use**"),
				 UseAimedAt(User, Rush, Origin + FVector(50.0f * M, 0.0f, 0.0f)));
		LetGo(User, Rush);
	}
	return true;
}

// Gravebell's skill enchantment, DTH-GS-H-2: "Your Gravebell is thrown: the greatsword spins 10 meters out and back,
// striking everything it passes with 100% Necrosis chance and detonating every minion of yours on its path".
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGravebellThrownTest,
	"Cataclysm.DeathDelivery.GravebellThrownStrikesEverythingOutAndBackAndSetsOffTheMinionsOnItsPath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE ROW, `strike_thrown_metres` 10 and `strike_thrown_returns` 1 on Gravebell's tags: the user throws along +X with
 * enemies 3 m and 5 m along the throw, its Imp 9.5 m along it, and a second Imp 6 m off to the side. When the throw turns
 * back both enemies have been struck once, for the same figure, and carry Necrosis, and nothing has exploded; when it is
 * back each has been struck twice, the enemy 3 m along also by the Imp ordered onto it, the Imp on the path has exploded (judgement: as the throw finishes, as Marrow Lance's
 * lance sets them off), the Imp beside it has not, and it alone has been ordered onto the enemy the throw landed on first
 * (Q1, ruled 2026-12-14). CONTROL, a second lane, `strike_thrown_metres` alone: the throw strikes the enemy 3 m along and
 * stops, the enemy 5 m along is untouched, and its Imp on the path stands.
 */
bool FCataclysmGravebellThrownTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// THE ROW.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Three = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Five = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
		ACataclysmMinion* OnThePath = ImpOf(User, FVector(9.5f * M, 0.0f, 0.0f));
		ACataclysmMinion* Beside = ImpOf(User, FVector(0.0f, 6.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user, two enemies and two Imps"), User && Three && Five && OnThePath && Beside))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikeThrownMetresStat, 10.0f, GravebellRowTags},
					 {UCataclysmStrikeSkill::StrikeThrownReturnsStat, 1.0f, GravebellRowTags}});
		UCataclysmStrikeSkill* Bell = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, GravebellCell, GravebellTags, TEXT("Gravebell"), GravebellPercent);
		const int32 BesideAttacksBefore = Beside->AttacksMade;
		if (!TestTrue(TEXT("set-up: Gravebell is used"), UseAimedAhead(User, Bell))
			|| !TestTrue(TEXT("set-up: and thrown"), Bell->LastThrown.IsValid()))
		{
			return false;
		}
		ACataclysmProjectile* Shot = Bell->LastThrown.Get();
		for (int32 Steps = 0; IsValid(Shot) && Steps < 600 && !Shot->bFinished && !Shot->bReturning; ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
		}
		if (!TestTrue(TEXT("set-up: the throw turns back"), IsValid(Shot) && Shot->bReturning && !Shot->bFinished))
		{
			return false;
		}
		const float OneHit = LostBy(Three);
		AddInfo(FString::Printf(TEXT("at the turn: lost %.1f and %.1f"), LostBy(Three), LostBy(Five)));
		TestTrue(TEXT("GOING OUT THE THROW STRIKES THE ENEMY 3 M ALONG"), OneHit > 0.0f);
		TestEqual(TEXT("AND THE ONE 5 M ALONG, FOR THE SAME: it passes through everything"), LostBy(Five), OneHit, 0.5f);
		TestTrue(TEXT("each carries Necrosis"), CarriesNecrosis(Three) && CarriesNecrosis(Five));
		TestTrue(TEXT("and nothing has exploded yet"), IsValid(OnThePath));

		for (int32 Steps = 0; IsValid(Shot) && Steps < 600 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
		}
		AddInfo(FString::Printf(TEXT("back: lost %.1f and %.1f"), LostBy(Three), LostBy(Five)));
		// THE ENEMY 5 M ALONG IS STRUCK BY THE THROW ALONE. The one 3 m along, the first the throw landed on, is also the
		// enemy the commanded Imp is ordered onto, so it has taken that Imp's blow as well (measured 2026-12-16: 530.5 lost,
		// against twice the throw's 197).
		TestEqual(TEXT("ON THE WAY BACK EACH IS STRUCK AGAIN: the enemy 5 m along has lost twice the one hit"),
				  LostBy(Five), 2.0f * OneHit, 1.0f);
		TestTrue(TEXT("and the enemy 3 m along more than twice: both passes and the commanded Imp's blow"),
				 LostBy(Three) > 2.0f * OneHit + 1.0f);
		TestFalse(TEXT("THE IMP ON ITS PATH HAS EXPLODED"), IsValid(OnThePath));
		TestEqual(TEXT("one minion exploded"), Bell->MinionsDetonated, 1);
		TestEqual(TEXT("THE IMP BESIDE THE PATH IS ORDERED ONTO THE FIRST ENEMY STRUCK, alone"), Bell->CommandedStrikes,
				  1);
		TestEqual(TEXT("and swung once"), IsValid(Beside) ? Beside->AttacksMade : -1, BesideAttacksBefore + 1);
	}

	// CONTROL: THROWN, NOT RETURNING.
	{
		const FVector Origin(0.0f, 2.0f * LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Three = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Five = EnemyAt(World, Origin + FVector(5.0f * M, 0.0f, 0.0f));
		ACataclysmMinion* OnThePath = ImpOf(User, Origin + FVector(9.5f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: the control's user, two enemies and an Imp"), User && Three && Five && OnThePath))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikeThrownMetresStat, 10.0f, GravebellRowTags}});
		UCataclysmStrikeSkill* Bell = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, GravebellCell, GravebellTags, TEXT("Gravebell"), GravebellPercent);
		if (!TestTrue(TEXT("set-up: the control's Gravebell is thrown"), UseAimedAhead(User, Bell))
			|| !TestTrue(TEXT("set-up: and is in the air"), Bell->LastThrown.IsValid()))
		{
			return false;
		}
		ACataclysmProjectile* Shot = Bell->LastThrown.Get();
		for (int32 Steps = 0; IsValid(Shot) && Steps < 600 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
		}
		TestTrue(TEXT("control: the throw strikes the enemy 3 m along"), LostBy(Three) > 0.0f);
		TestEqual(TEXT("control: and stops there, so the enemy 5 m along is untouched"), LostBy(Five), 0.0f, 0.01f);
		TestTrue(TEXT("control: and the Imp on the line stands"), IsValid(OnThePath));
	}
	return true;
}

// Grim Swath's skill enchantment, DTH-GAX-H-3: "Grim Swath sends a wave of grave-cold on through its arc, striking
// everything up to 10 meters away for 50% of the swing's damage".
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGrimSwathWaveTest,
	"Cataclysm.DeathDelivery.GrimSwathSendsAWaveOnThroughItsArcToTenMetresForHalfTheSwing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE ROW, `strike_wave_metres` 10 and `strike_wave_damage_percent` 50 on Grim Swath's tags: enemies 3 m, 7 m and 12 m
 * along the swing, and one 7 m behind. The swing strikes the enemy 3 m along and nothing else; the wave has struck
 * nothing yet. Half a second on (the wave goes 6 m in 0.3 s, judgement 1, so it has reached its 10 m), the enemy 7 m along
 * has lost half what the 3 m one lost (judgement 2: half the swing's figure, which Fervour scales; this user holds none),
 * the 3 m one has lost nothing more, the 12 m one and the one behind nothing, and the use has ended. CONTROL, no row, a
 * second lane: the enemy 7 m along is never struck, and the use ends with the swing.
 */
bool FCataclysmGrimSwathWaveTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// THE ROW.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Three = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Seven = EnemyAt(World, FVector(7.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Twelve = EnemyAt(World, FVector(12.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Behind = EnemyAt(World, FVector(-7.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and four enemies"), User && Three && Seven && Twelve && Behind))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikeWaveMetresStat, 10.0f, GrimSwathRowTags},
					 {UCataclysmStrikeSkill::StrikeWaveDamagePercentStat, 50.0f, GrimSwathRowTags}});
		UCataclysmStrikeSkill* Swath = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, GrimSwathCell, GrimSwathTags, TEXT("Grim Swath"), GrimSwathPercent);
		if (!TestTrue(TEXT("set-up: Grim Swath is used"), UseAimedAhead(User, Swath))
			|| !TestTrue(TEXT("set-up: its swing lands"), RunUntil(World, [Swath]() { return Swath->SwingsMade > 0; })))
		{
			return false;
		}
		const float Swing = LostBy(Three);
		TestTrue(TEXT("THE SWING STRIKES THE ENEMY 3 M ALONG"), Swing > 0.0f);
		TestEqual(TEXT("AND THE WAVE HAS STRUCK NOTHING AS IT SETS OUT"), LostBy(Seven) + LostBy(Twelve), 0.0f, 0.01f);
		TestTrue(TEXT("the wave is travelling"), Swath->IsWaveTravelling());
		TestTrue(TEXT("and the use runs on while it does"), Swath->IsActive());

		CataclysmTestWorld::RunClock(World, 0.5f);
		AddInfo(FString::Printf(TEXT("swing %.1f; at 0.5 s: 3 m %.1f, 7 m %.1f, 12 m %.1f, behind %.1f"), Swing,
								LostBy(Three), LostBy(Seven), LostBy(Twelve), LostBy(Behind)));
		TestEqual(TEXT("THE WAVE STRIKES THE ENEMY 7 M ALONG FOR HALF THE SWING"), LostBy(Seven), 0.5f * Swing, 0.5f);
		TestEqual(TEXT("NOT THE ONE THE SWING STRUCK, AGAIN"), LostBy(Three), Swing, 0.01f);
		TestEqual(TEXT("NOR THE ONE 12 M ALONG, BEYOND ITS 10 M"), LostBy(Twelve), 0.0f, 0.01f);
		TestEqual(TEXT("NOR THE ONE BEHIND, OUTSIDE ITS ARC"), LostBy(Behind), 0.0f, 0.01f);
		TestFalse(TEXT("the wave has stopped"), Swath->IsWaveTravelling());
		TestFalse(TEXT("and the use has ended"), Swath->IsActive());
	}

	// CONTROL: NO ROW.
	{
		const FVector Origin(0.0f, 2.0f * LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Three = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Seven = EnemyAt(World, Origin + FVector(7.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: the control's user and two enemies"), User && Three && Seven))
		{
			return false;
		}
		UCataclysmStrikeSkill* Swath = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, GrimSwathCell, GrimSwathTags, TEXT("Grim Swath"), GrimSwathPercent);
		if (!TestTrue(TEXT("set-up: the control's Grim Swath is used"), UseAimedAhead(User, Swath))
			|| !TestTrue(TEXT("set-up: its swing lands"), RunUntil(World, [Swath]() { return Swath->SwingsMade > 0; })))
		{
			return false;
		}
		TestTrue(TEXT("control: the swing strikes the enemy 3 m along"), LostBy(Three) > 0.0f);
		TestFalse(TEXT("control: no wave travels"), Swath->IsWaveTravelling());
		CataclysmTestWorld::RunClock(World, 0.5f);
		TestEqual(TEXT("control: the enemy 7 m along is never struck"), LostBy(Seven), 0.0f, 0.01f);
	}
	return true;
}

// Hungering Soul's skill enchantment, DTH-WND-H-4: "With no enemy in reach, your Hungering Soul returns to you and
// lodges in the next enemy you hit".
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHungeringSoulReturnsTest,
	"Cataclysm.DeathDelivery.HungeringSoulWithNobodyInReachReturnsAndLodgesInTheNextEnemyYouHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Each lane's user throws Hungering Soul along +X and holds two narrow 6 m strikes for its blows, one aimed along +X and
 * one along -X. THROWN AT NOTHING, with the row: the soul strikes nobody, and comes back (14 m at the soul's 26 m a second,
 * a judgement) to wait on the user; the backward strike then lands on an enemy 2 m behind, and that enemy holds the soul
 * and carries Necrosis. ITS HOST DIES WITH NOBODY IN REACH, with the row: the soul lodges in an enemy 5 m along, which the
 * forward strike then kills while the only other enemy is 4 m behind the user, 9 m from it and beyond the soul's 8 m; the
 * soul comes back to wait. Ten and a half seconds later (Q3: it waits 10 s, then is gone) the backward strike lands on
 * that other enemy, which holds nothing, and nothing waits. CONTROL, no row, thrown at nothing: nothing comes back, and
 * the backward strike leaves nothing in the enemy it lands on.
 */
bool FCataclysmHungeringSoulReturnsTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	constexpr const TCHAR* StabCell = TEXT("Radius=6; Angle=20");
	constexpr const TCHAR* StabTags = TEXT("Item.Weapon.Wand, Element.Death, Type.Strike, Type.Melee");

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bRow = Lane < 2;
		const bool bHostDies = Lane == 1;
		const FVector Origin(0.0f, 2.0f * LaneApart * Lane, 0.0f);
		const FString Name = Lane == 0 ? TEXT("thrown at nothing") : Lane == 1 ? TEXT("its host dies") : TEXT("control");
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Host = bHostDies ? EnemyAt(World, Origin + FVector(5.0f * M, 0.0f, 0.0f)) : nullptr;
		ACataclysmEnemyCharacter* Next = EnemyAt(World, Origin + FVector((bHostDies ? -4.0f : -2.0f) * M, 0.0f, 0.0f));
		if (!TestTrue(*FString::Printf(TEXT("set-up (%s): a user and its enemies"), *Name),
					  User && Next && (!bHostDies || Host)))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmProjectileSkill::ProjectileSoulReturnsStat, 1.0f, HungeringSoulRowTags}});
		}
		UCataclysmProjectileSkill* Soul = Grant<UCataclysmProjectileSkill>(User, ECataclysmAbilitySlot::Heavy,
			HungeringSoulCell, HungeringSoulTags, TEXT("Hungering Soul"), HungeringSoulPercent);
		UCataclysmStrikeSkill* Forward = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Special, StabCell, StabTags, TEXT("Forward"));
		UCataclysmStrikeSkill* Backward = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Ultimate, StabCell, StabTags, TEXT("Backward"));
		if (!TestTrue(*FString::Printf(TEXT("set-up (%s): two strikes"), *Name), Forward && Backward)
			|| !TestTrue(*FString::Printf(TEXT("set-up (%s): the soul is thrown"), *Name), UseAimedAhead(User, Soul)))
		{
			return false;
		}
		// ITS 14 M TAKE 0.54 S AT 26 M A SECOND; A SECOND OF FLIGHT FINISHES IT, wherever it stops.
		Fly(World, Soul, 1.0f);

		if (bHostDies)
		{
			if (!TestNotNull(TEXT("set-up (its host dies): the soul lodged in the enemy 5 m along"),
							 Host->FindComponentByClass<UCataclysmBuriedWeapon>()))
			{
				return false;
			}
			TestNull(TEXT("NOTHING COMES BACK WHILE IT IS IN A LIVING HOST"), UCataclysmWaitingWeapon::On(User));
			LeaveHealth(Host, 1.0f);
			if (!TestTrue(TEXT("set-up (its host dies): the forward strike is used"),
						  UseAimedAt(User, Forward, Origin + FVector(20.0f * M, 0.0f, 0.0f)))
				|| !TestTrue(TEXT("set-up (its host dies): and kills the host"),
							 RunUntil(World, [Host]() { return UCataclysmSkillEffects::IsDead(Host); })))
			{
				return false;
			}
		}

		UCataclysmWaitingWeapon* Waiting = UCataclysmWaitingWeapon::On(User);
		if (!bRow)
		{
			TestNull(TEXT("control: without the row nothing comes back"), Waiting);
		}
		else if (!TestNotNull(*FString::Printf(TEXT("THE SOUL COMES BACK (%s)"), *Name), Waiting))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 0.6f);
		if (bRow)
		{
			TestTrue(*FString::Printf(TEXT("AND IS BACK, WAITING, AFTER 0.6 S (%s)"), *Name),
					 IsValid(Waiting) && Waiting->IsWaiting());
		}
		if (bHostDies)
		{
			CataclysmTestWorld::RunClock(World, 10.5f);
		}
		else
		{
			CataclysmTestWorld::RunClock(World, 4.0f);
		}

		// THE NEXT BLOW THE USER LANDS.
		if (!TestTrue(*FString::Printf(TEXT("set-up (%s): the backward strike is used"), *Name),
					  UseAimedAt(User, Backward, Origin - FVector(20.0f * M, 0.0f, 0.0f)))
			|| !TestTrue(*FString::Printf(TEXT("set-up (%s): and lands on the enemy behind"), *Name),
						 RunUntil(World, [Next]() { return LostBy(Next) > 0.0f; })))
		{
			return false;
		}
		const UCataclysmBuriedWeapon* Lodged = Next->FindComponentByClass<UCataclysmBuriedWeapon>();
		if (Lane == 0)
		{
			TestNotNull(TEXT("THE NEXT ENEMY YOU HIT HOLDS THE SOUL"), Lodged);
			TestEqual(TEXT("Hungering Soul's"), Lodged ? Lodged->SkillName : FString(), FString(TEXT("Hungering Soul")));
			TestTrue(TEXT("and carries Necrosis"), CarriesNecrosis(Next));
			TestNull(TEXT("and nothing waits on the user any more"), UCataclysmWaitingWeapon::On(User));
		}
		else
		{
			TestTrue(*FString::Printf(TEXT("%s: THE ENEMY THE STRIKE LANDED ON HOLDS NO SOUL"),
									  bHostDies ? TEXT("AFTER ITS 10 S") : TEXT("control")),
					 !Lodged || Lodged->RangeCm <= 0.0f);
			TestNull(*FString::Printf(TEXT("%s: and nothing waits on the user"), *Name),
					 UCataclysmWaitingWeapon::On(User));
		}
	}
	return true;
}

// Mercy Stroke's skill enchantment, DTH-SW-H-3: "Your Mercy Stroke is dealt by your nearest minion within 10 meters, at
// that minion's target, instead of by you; a kill still refunds Mercy Stroke's mana cost". Until 2026-12-16 the last
// clause was "a kill still makes Mercy Stroke ready at once"; Heavy skills lost their cooldowns that day.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMercyStrokeByMinionTest,
	"Cataclysm.DeathDelivery.MercyStrokeIsDealtByTheNearestMinionAtItsTargetAndAKillRefundsItsMana",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE ROW, `strike_dealt_by_minion_metres` 10 on Mercy Stroke's tags: the user's Imp stands 6 m along +X and the one enemy
 * near it 8 m along and 2 m aside, far beyond the stroke's own 2.5 m, at 1 health. The stroke is dealt by the Imp, kills
 * that enemy, and its mana cost is refunded: the user's mana is back where it was. NO MINION, the same row (judgement 3):
 * the user strikes the enemy 2 m ahead as usual; it lives, so the cost stays paid, which is what shows the first lane's
 * refund is the kill's. CONTROL, no row, an Imp and an enemy placed as in the first lane: the enemy is untouched.
 *
 * "MAKES IT READY" UNTIL 2026-12-16, when Heavy skills lost their cooldowns (the owner: "No cooldown, slower swing
 * (Recommended)") and Mercy Stroke's kill came to refund its mana instead. Mana regeneration is held at 0 on each user,
 * so the mana read is what the use took and gave back.
 */
bool FCataclysmMercyStrokeByMinionTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// The mana a user holds, with its regeneration held at 0 first so the reading is the use's own.
	const auto NoRegen = [](const AActor* Who)
	{
		if (UCataclysmAbilitySystemComponent* System = SystemOf(Who))
		{
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaRegenAttribute(), 0.0f);
		}
	};
	const auto ManaOf = [](const AActor* Who)
	{
		const UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute()) : -1.0f;
	};

	// THE ROW.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		ACataclysmMinion* Imp = ImpOf(User, FVector(6.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Target = EnemyAt(World, FVector(8.0f * M, 2.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user, its Imp and an enemy"), User && Imp && Target))
		{
			return false;
		}
		LeaveHealth(Target, 1.0f);
		NoRegen(User);
		Carry(User, {{UCataclysmStrikeSkill::StrikeDealtByMinionMetresStat, 10.0f, MercyStrokeRowTags}});
		UCataclysmStrikeSkill* Mercy = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, MercyStrokeCell, MercyStrokeTags, TEXT("Mercy Stroke"),
			MercyStrokePercent);
		const float Before = ManaOf(User);
		if (!TestTrue(TEXT("set-up: Mercy Stroke is used"), UseAimedAhead(User, Mercy))
			|| !TestTrue(TEXT("set-up: its swing lands"), RunUntil(World, [Mercy]() { return Mercy->SwingsMade > 0; })))
		{
			return false;
		}
		TestTrue(TEXT("THE STROKE IS DEALT BY THE IMP"), Mercy->LastDealtBy.Get() == Imp);
		TestTrue(TEXT("AT ITS TARGET, 8 M AWAY, WHICH IT KILLS"), UCataclysmSkillEffects::IsDead(Target));
		TestEqual(TEXT("AND THE KILL REFUNDS MERCY STROKE'S MANA COST: the user's mana is back where it was"),
				  ManaOf(User), Before, 0.01f);
	}

	// NO MINION: THE USER STRIKES AS USUAL.
	{
		const FVector Origin(0.0f, 2.0f * LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Ahead = EnemyAt(World, Origin + FVector(2.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up (no minion): a user and an enemy"), User && Ahead))
		{
			return false;
		}
		NoRegen(User);
		Carry(User, {{UCataclysmStrikeSkill::StrikeDealtByMinionMetresStat, 10.0f, MercyStrokeRowTags}});
		UCataclysmStrikeSkill* Mercy = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, MercyStrokeCell, MercyStrokeTags, TEXT("Mercy Stroke"),
			MercyStrokePercent);
		const float Before = ManaOf(User);
		if (!TestTrue(TEXT("set-up (no minion): Mercy Stroke is used"), UseAimedAhead(User, Mercy))
			|| !TestTrue(TEXT("set-up (no minion): its swing lands"),
						 RunUntil(World, [Mercy]() { return Mercy->SwingsMade > 0; })))
		{
			return false;
		}
		TestFalse(TEXT("no minion: no minion dealt it"), Mercy->LastDealtBy.IsValid());
		TestTrue(TEXT("no minion: the user strikes the enemy 2 m ahead"), LostBy(Ahead) > 0.0f);
		TestTrue(TEXT("no minion: it lives, so the stroke's mana cost stays paid"), ManaOf(User) < Before - 0.01f);
	}

	// CONTROL: NO ROW.
	{
		const FVector Origin(0.0f, 4.0f * LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmMinion* Imp = ImpOf(User, Origin + FVector(6.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Target = EnemyAt(World, Origin + FVector(8.0f * M, 2.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up (control): a user, its Imp and an enemy"), User && Imp && Target))
		{
			return false;
		}
		UCataclysmStrikeSkill* Mercy = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, MercyStrokeCell, MercyStrokeTags, TEXT("Mercy Stroke"),
			MercyStrokePercent);
		if (!TestTrue(TEXT("set-up (control): Mercy Stroke is used"), UseAimedAhead(User, Mercy))
			|| !TestTrue(TEXT("set-up (control): its swing is made"),
						 RunUntil(World, [Mercy]() { return Mercy->SwingsMade > 0; })))
		{
			return false;
		}
		TestFalse(TEXT("control: no minion dealt it"), Mercy->LastDealtBy.IsValid());
		TestEqual(TEXT("control: the enemy 8 m away is untouched"), LostBy(Target), 0.0f, 0.01f);
	}
	return true;
}

namespace CataclysmLastTollAndGravetouchTest
{
	/** Last Toll, the Death Whip's ultimate, verbatim, and its 350%. Granted in the heavy slot, as Requiem is, so it costs
	 * no Fervour; its tags still name its ultimate slot, which is what the row is scoped to. */
	constexpr const TCHAR* LastTollCell =
		TEXT("Radius=12; Angle=360; ForcedMovement=Pull, Knockdown; ForcedMovementDuration=1.5; Ailment=Necrosis; "
			 "KillFervour=5");
	constexpr const TCHAR* LastTollTags = TEXT("Item.Weapon.Whip, Element.Death, Type.Strike, Type.Melee, "
											   "Type.AOE.PointBlank, Keyword.CC, Keyword.Stagger, Keyword.DoT.Necrosis, "
											   "Stat.Resource.ClassResource, Trigger.OnKill, Slot.Ultimate");
	constexpr const TCHAR* LastTollRowTags = TEXT("Item.Weapon.Whip, Element.Death, Slot.Ultimate");
	constexpr float LastTollPercent = 350.0f;

	/** Gravetouch, the Death Fist's heavy, verbatim, and its 278%. */
	constexpr const TCHAR* GravetouchCell = TEXT("Radius=2; Angle=60; MaxTargets=1; Ailment=Bleed; OnDeath=Burst; "
												 "BurstPercentOfMaximumHealth=10; OnDeathRange=4");
	constexpr const TCHAR* GravetouchTags = TEXT("Item.Weapon.Fist, Element.Death, Type.Strike, Type.Melee, "
												 "Keyword.DoT.Bleed, Trigger.OnDeath, Slot.Heavy");
	constexpr const TCHAR* GravetouchRowTags = TEXT("Item.Weapon.Fist, Element.Death, Slot.Heavy");
	constexpr float GravetouchPercent = 278.0f;

	/** Strip an enemy's defences, so a burst's figure is what it takes. */
	void Bare(ACataclysmEnemyCharacter* Enemy)
	{
		if (UAbilitySystemComponent* System = Enemy ? Enemy->GetAbilitySystemComponent() : nullptr)
		{
			Enemy->SetArmour(0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		}
	}

	/** Every hit and death a world announces while it lives, kept for the test to read. */
	struct FHeard
	{
		explicit FHeard(UWorld* InWorld)
			: World(InWorld)
		{
			if (UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World))
			{
				HitHandle = Events->OnHit.AddLambda([this](const FCataclysmHitNotice& Notice)
				{
					Hits.Add({Notice.Target, Notice.SkillName, Notice.bDamageOverTime, Notice.bConsequenceOfADeath,
							  World->GetTimeSeconds()});
				});
				DeathHandle = Events->OnDeath.AddLambda([this](const FCataclysmDeathNotice& Notice)
				{
					Deaths.Add(Notice.Victim);
				});
			}
		}

		~FHeard()
		{
			if (UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World))
			{
				Events->OnHit.Remove(HitHandle);
				Events->OnDeath.Remove(DeathHandle);
			}
		}

		struct FHit
		{
			const AActor* Target;
			FName SkillName;
			bool bDamageOverTime;
			bool bConsequenceOfADeath;
			double Seconds;
		};

		/** The blows, not ticks, `Skill` struck `Target` with. */
		TArray<double> BlowsOf(const AActor* Target, FName Skill) const
		{
			TArray<double> Found;
			for (const FHit& Hit : Hits)
			{
				if (Hit.Target == Target && Hit.SkillName == Skill && !Hit.bDamageOverTime)
				{
					Found.Add(Hit.Seconds);
				}
			}
			return Found;
		}

		/** How many blows that were a death's consequence struck `Target`. */
		int32 DeathBlowsOn(const AActor* Target) const
		{
			int32 Found = 0;
			for (const FHit& Hit : Hits)
			{
				Found += Hit.Target == Target && Hit.bConsequenceOfADeath && !Hit.bDamageOverTime ? 1 : 0;
			}
			return Found;
		}

		int32 DeathsOf(const AActor* Victim) const
		{
			int32 Found = 0;
			for (const AActor* Dead : Deaths)
			{
				Found += Dead == Victim ? 1 : 0;
			}
			return Found;
		}

		UWorld* World;
		FDelegateHandle HitHandle;
		FDelegateHandle DeathHandle;
		TArray<FHit> Hits;
		TArray<const AActor*> Deaths;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLastTollHaulsOneAtATimeTest,
	"Cataclysm.LastTollAndGravetouch.LastTollStrikesItsCatchOneAtATimeNearestFirstOverTwoSecondsEvenOneThePullMovesShort",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * DTH-WHP-U-4. With the row at 2 seconds: enemies 3 m, 4.5 m, 6 m and 9 m from the user, on four bearings, the 9 m one
 * hauled a metre toward the user just before, so Last Toll's own pull on it is halved and moves it short. As the whip
 * cracks nobody is struck, and the 4.5 m one is then killed, before its turn. The other three are each struck by Last
 * Toll exactly once, nearest first, at the times four turns give: about 0.5, 1.5 and 2 seconds. THE DEAD ONE'S TURN IS
 * SKIPPED AND THE LATER TURNS DO NOT SPEED UP (ruled 2026-12-19): the 6 m one is struck at 1.5 s, not at 1. The one the
 * pull moved short is still struck at its turn, and ends farther from the user than the 3 m one. Then the use has
 * ended. CONTROL, no row, in a second lane: all three are struck in the frame the swing lands.
 */
bool FCataclysmLastTollHaulsOneAtATimeTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;
	using namespace CataclysmLastTollAndGravetouchTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	FHeard Heard(World);
	const FName LastToll(TEXT("Last Toll"));

	// THE ROW.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Nine = EnemyAt(World, FVector(9.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Three = EnemyAt(World, FVector(0.0f, 3.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Six = EnemyAt(World, FVector(-6.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Dies = EnemyAt(World, FVector(0.0f, -4.5f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and four enemies"), User && Nine && Three && Six && Dies))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikeHaulsOneAtATimeSecondsStat, 2.0f, LastTollRowTags}});
		UCataclysmStrikeSkill* Toll = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, LastTollCell,
																	LastTollTags, TEXT("Last Toll"), LastTollPercent);
		if (!TestNotNull(TEXT("set-up: Last Toll"), Toll))
		{
			return false;
		}
		TestEqual(TEXT("the row is read with Last Toll's tags"), Toll->HaulsOneAtATimeSeconds(), 2.0f, 0.01f);

		// THE ENEMY THE PULL WILL MOVE SHORT: displaced once inside the window, so the next pull is halved.
		TestTrue(TEXT("set-up: the 9 m enemy is hauled a metre first"),
				 UCataclysmSkillEffects::ApplyPull(User, Nine, 1.0f * M));
		CataclysmTestWorld::RunClock(World, 0.3f);

		if (!TestTrue(TEXT("set-up: Last Toll is used"), Use(User, Toll))
			|| !TestTrue(TEXT("set-up: its hauls begin"), RunUntil(World, [Toll]() { return Toll->IsHauling(); })))
		{
			return false;
		}
		const double Began = World->GetTimeSeconds();
		TestEqual(TEXT("NOBODY IS STRUCK AS THE WHIP CRACKS"),
				  Heard.BlowsOf(Three, LastToll).Num() + Heard.BlowsOf(Six, LastToll).Num()
					  + Heard.BlowsOf(Nine, LastToll).Num() + Heard.BlowsOf(Dies, LastToll).Num(),
				  0);

		// THE 4.5 M ENEMY DIES BEFORE ITS TURN, the second of four, which would come at 1 second.
		LeaveHealth(Dies, 0.0f);
		if (!TestTrue(TEXT("set-up: the 4.5 m enemy is dead before its turn"), UCataclysmSkillEffects::IsDead(Dies)))
		{
			return false;
		}

		CataclysmTestWorld::RunClock(World, 4.0f);
		const TArray<double> AtThree = Heard.BlowsOf(Three, LastToll);
		const TArray<double> AtSix = Heard.BlowsOf(Six, LastToll);
		const TArray<double> AtNine = Heard.BlowsOf(Nine, LastToll);
		AddInfo(FString::Printf(TEXT("blows: 3 m %d, 6 m %d, 9 m %d; first at %.2f, %.2f, %.2f s after the crack; the 9 m "
									 "one ends %.0f cm from the user, the 3 m one %.0f cm"),
								AtThree.Num(), AtSix.Num(), AtNine.Num(), AtThree.IsEmpty() ? -1.0 : AtThree[0] - Began,
								AtSix.IsEmpty() ? -1.0 : AtSix[0] - Began, AtNine.IsEmpty() ? -1.0 : AtNine[0] - Began,
								Apart(Nine, User->GetActorLocation()), Apart(Three, User->GetActorLocation())));
		TestEqual(TEXT("THE ENEMY DEAD BEFORE ITS TURN IS SKIPPED"), Heard.BlowsOf(Dies, LastToll).Num(), 0);
		if (!TestEqual(TEXT("EACH IS STRUCK EXACTLY ONCE: the 3 m one"), AtThree.Num(), 1)
			|| !TestEqual(TEXT("the 6 m one"), AtSix.Num(), 1)
			|| !TestEqual(TEXT("AND THE 9 M ONE, WHICH THE PULL MOVED SHORT"), AtNine.Num(), 1))
		{
			return false;
		}
		TestTrue(TEXT("NEAREST FIRST: 3 m before 6 m"), AtThree[0] < AtSix[0]);
		TestTrue(TEXT("and 6 m before 9 m"), AtSix[0] < AtNine[0]);
		TestEqual(TEXT("the first at half a second, a quarter of 2 seconds for four caught"), AtThree[0] - Began, 0.5,
				  0.1);
		TestEqual(TEXT("THE LATER TURNS DO NOT SPEED UP: the 6 m one at its own 1.5 seconds, not the dead one's 1"),
				  AtSix[0] - Began, 1.5, 0.1);
		TestEqual(TEXT("THE LAST AT THE ROW'S 2 SECONDS"), AtNine[0] - Began, 2.0, 0.1);
		TestTrue(TEXT("the 9 m one was moved short: it ends a metre or more farther out than the 3 m one"),
				 Apart(Nine, User->GetActorLocation()) > Apart(Three, User->GetActorLocation()) + 1.0f * M);
		TestFalse(TEXT("the hauls are over"), Toll->IsHauling());
		TestFalse(TEXT("and the use has ended"), Toll->IsActive());
	}

	// CONTROL: NO ROW.
	{
		const FVector Origin(0.0f, 2.0f * LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Nine = EnemyAt(World, Origin + FVector(9.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Three = EnemyAt(World, Origin + FVector(0.0f, 3.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Six = EnemyAt(World, Origin + FVector(-6.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: the control's user and three enemies"), User && Nine && Three && Six))
		{
			return false;
		}
		UCataclysmStrikeSkill* Toll = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, LastTollCell,
																	LastTollTags, TEXT("Last Toll"), LastTollPercent);
		if (!TestTrue(TEXT("set-up: the control's Last Toll is used"), Use(User, Toll))
			|| !TestTrue(TEXT("set-up: its swing lands"), RunUntil(World, [Toll]() { return Toll->SwingsMade > 0; })))
		{
			return false;
		}
		TestFalse(TEXT("control: without the row nothing is hauled"), Toll->IsHauling());
		TestTrue(TEXT("control: all three are struck in the frame the swing lands"),
				 LostBy(Three) > 0.0f && LostBy(Six) > 0.0f && LostBy(Nine) > 0.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGravetouchBurstOpensTheWoundTest,
	"Cataclysm.LastTollAndGravetouch.GravetouchsBurstOpensItsWoundOnEveryEnemyItHitsAndAChainThatWouldLoopBurstsEachOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * DTH-FST-H-1. With the row: four enemies in a ring 2 m round a fifth, each within 4 m of its neighbours, the four left
 * with 10 health so one burst kills them and the fifth whole. Gravetouch wounds the ring's near enemy; it is killed and
 * bursts, and the wound its burst opens on its neighbours makes each death burst in turn. A ring that would loop: every
 * burst reaches enemies already dying or dead. Each of the four dies once, so the fifth, inside every burst, is struck by
 * exactly four bursts and lives, carrying Gravetouch's own wound, in the user's name. CONTROL, no row, in a second lane:
 * the near enemy's burst kills its neighbours, which carry no wound and burst nothing, so the fifth is struck once.
 */
bool FCataclysmGravetouchBurstOpensTheWoundTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;
	using namespace CataclysmLastTollAndGravetouchTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	FHeard Heard(World);

	for (const bool bRow : {true, false})
	{
		const FVector Origin(0.0f, bRow ? 0.0f : 2.0f * LaneApart, 0.0f);
		const TCHAR* Lane = bRow ? TEXT("") : TEXT("control: ");
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Centre = EnemyAt(World, Origin + FVector(3.5f * M, 0.0f, 0.0f));
		TArray<ACataclysmEnemyCharacter*> Ring = {
			EnemyAt(World, Origin + FVector(1.5f * M, 0.0f, 0.0f)), EnemyAt(World, Origin + FVector(3.5f * M, 2.0f * M, 0.0f)),
			EnemyAt(World, Origin + FVector(5.5f * M, 0.0f, 0.0f)), EnemyAt(World, Origin + FVector(3.5f * M, -2.0f * M, 0.0f))};
		if (!TestTrue(FString::Printf(TEXT("%sset-up: a user, a centre and a ring of four"), Lane),
					  User && Centre && !Ring.Contains(nullptr)))
		{
			return false;
		}
		Bare(Centre);
		for (ACataclysmEnemyCharacter* One : Ring)
		{
			Bare(One);
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmWoundBurst::BurstOpensTheWoundStat, 1.0f, GravetouchRowTags}});
		}
		UCataclysmStrikeSkill* Touch = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, GravetouchCell,
																	 GravetouchTags, TEXT("Gravetouch"), GravetouchPercent);
		if (!TestNotNull(FString::Printf(TEXT("%sset-up: Gravetouch"), Lane), Touch))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%sthe row is read with Gravetouch's tags, and only with it"), Lane),
				 UCataclysmWoundBurst::OpensTheWound(Touch) == bRow);

		// THE TOUCH WOUNDS THE NEAR ENEMY, AT FULL HEALTH SO ITS BLOW DOES NOT KILL IT.
		TestEqual(FString::Printf(TEXT("%sset-up: the touch strikes the near enemy alone"), Lane), Touch->SwingOnce(), 1);
		if (!TestTrue(FString::Printf(TEXT("%sset-up: and opens its wound there"), Lane),
					  UCataclysmWoundBurst::WoundThatBursts(Ring[0]) == Touch)
			|| !TestTrue(FString::Printf(TEXT("%sset-up: and nowhere else"), Lane),
						 UCataclysmWoundBurst::WoundThatBursts(Centre) == nullptr
							 && UCataclysmWoundBurst::WoundThatBursts(Ring[1]) == nullptr))
		{
			return false;
		}
		for (int32 Index = 1; Index < Ring.Num(); ++Index)
		{
			LeaveHealth(Ring[Index], 10.0f);
		}
		LeaveHealth(Ring[0], 0.0f);
		CataclysmTestWorld::RunClock(World, 0.1f);

		AddInfo(FString::Printf(TEXT("%sdeaths %d %d %d %d; bursts on the centre %d; the centre lost %.0f"), Lane,
								Heard.DeathsOf(Ring[0]), Heard.DeathsOf(Ring[1]), Heard.DeathsOf(Ring[2]),
								Heard.DeathsOf(Ring[3]), Heard.DeathBlowsOn(Centre), LostBy(Centre)));
		// WITH THE ROW EVERY ONE OF THE FOUR DIES, AND ONCE. Without it the far side of the ring, 4 m from the near enemy,
		// may stand outside that one burst, so it is asked only never to die twice.
		for (int32 Index = 0; Index < Ring.Num(); ++Index)
		{
			if (bRow || Index != 2)
			{
				TestEqual(FString::Printf(TEXT("%sring enemy %d dies exactly once"), Lane, Index),
						  Heard.DeathsOf(Ring[Index]), 1);
			}
			else
			{
				TestTrue(TEXT("control: the far side of the ring dies at most once"), Heard.DeathsOf(Ring[Index]) <= 1);
			}
		}
		TestFalse(FString::Printf(TEXT("%sthe centre lives"), Lane), UCataclysmSkillEffects::IsDead(Centre));
		if (bRow)
		{
			TestEqual(TEXT("EVERY ONE OF THE FOUR BURST, EACH ONCE: the centre took four bursts"),
					  Heard.DeathBlowsOn(Centre), 4);
			TestTrue(TEXT("AND IT CARRIES GRAVETOUCH'S OWN WOUND, laid by the user and naming Gravetouch"),
					 UCataclysmWoundBurst::WoundThatBursts(Centre) == Touch);
		}
		else
		{
			TestEqual(TEXT("control: only the near enemy burst, so the centre took one"), Heard.DeathBlowsOn(Centre), 1);
			TestTrue(TEXT("control: and carries no wound of Gravetouch's"),
					 UCataclysmWoundBurst::WoundThatBursts(Centre) == nullptr);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
