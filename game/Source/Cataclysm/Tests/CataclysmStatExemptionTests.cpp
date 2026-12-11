// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmAllyDamageShare.h"
#include "AbilitySystem/CataclysmAreaShareOnAllies.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
// For the eleven probes that prove every scaled stat is asked for. #1973.
#include "AbilitySystem/CataclysmBasicAttack.h"
// For the split of a buried weapon, its three stats. Ruled 2026-12-10.
#include "AbilitySystem/CataclysmBuriedWeapon.h"
#include "AbilitySystem/CataclysmChorus.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmDelayedDamage.h"
#include "AbilitySystem/CataclysmDeployableSelfBlast.h"
#include "AbilitySystem/CataclysmDetonation.h"
#include "AbilitySystem/CataclysmHordeAscendant.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmFervour.h"
// For the War classes' Fervour rates and decay. Slice C of plan_death_and_war.md, 2026-11-24.
#include "AbilitySystem/CataclysmWarFervour.h"
#include "AbilitySystem/CataclysmBerserkerStates.h"
#include "AbilitySystem/CataclysmFollowThrough.h"
#include "AbilitySystem/CataclysmGroundPound.h"
#include "AbilitySystem/CataclysmPotions.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmReaperSoul.h"
#include "AbilitySystem/CataclysmBoneGiants.h"
#include "AbilitySystem/CataclysmRemains.h"
#include "AbilitySystem/CataclysmRisenImps.h"
#include "AbilitySystem/CataclysmRetaliation.h"
#include "AbilitySystem/CataclysmSecondSelf.h"
#include "AbilitySystem/CataclysmSharedBuffs.h"
#include "AbilitySystem/CataclysmSiphon.h"
#include "AbilitySystem/CataclysmShoulderThrough.h"
#include "AbilitySystem/CataclysmLeech.h"
#include "AbilitySystem/CataclysmShapeParamRows.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStacks.h"
// For Stigmata's self-burn, the Masochist tree rework of 2026-11-24.
#include "AbilitySystem/CataclysmStigmata.h"
// For the Warhound's taunt. Warlord's Will's six-piece, ruled 2026-10-18.
#include "AbilitySystem/CataclysmTaunt.h"
// For Brute's Heart's taunt aura. Its six-piece, ruled 2026-10-18.
#include "AbilitySystem/CataclysmTauntAura.h"
#include "AbilitySystem/CataclysmTimeLockRift.h"
#include "AbilitySystem/CataclysmDamageTakenMultiplier.h"
// For the stat a worn row grants class points on, and its reader.
#include "Character/CataclysmPassivePoints.h"
#include "Character/CataclysmPassiveTree.h"
#include "Data/CataclysmDataRows.h"
// For damage_types_carried, which the drop reads off an item. Ruled 2026-10-25.
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
// For socket_fits_any_gem and socketed_gem_effect, which the gem code reads off a piece. Issue #46 slice G10.
#include "Items/CataclysmGems.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmVoidAura.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmMinionThreat.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerClassStats.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameplayEffect.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
// The Shadow's last vows, the Death line's finishing slice E (2026-11-26).
#include "AbilitySystem/CataclysmShadowImages.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The promise `UCataclysmPlayerClassStats::StatsWithNoAttribute()` makes, kept.
 * Issues #898, #1025, #1733 and #1791.
 *
 * WHAT THE LIST CLAIMS. The stats on it deliberately have no gameplay attribute,
 * and bespoke code reads them directly instead: the three minion stats for their
 * increases, and `mana_on_hit` for whether it is removed. Several checks stop
 * refusing a row that names them because of that claim: the data generator's
 * vocabulary, `test_every_stat_is_one_the_game_supplies`, and the engine tests
 * that every stat a passive node, an enchantment or an affix grants has an
 * attribute behind it.
 *
 * AN EXEMPTION IS A PROMISE AND A PROMISE CAN GO UNKEPT, WHICH IS ISSUE #1025.
 * `ENGINE_SUPPLIED_BASES` once exempted `damage_to_bleeding_window` and named the
 * code supplying its base. No code ever applied it. The stat's base really was
 * zero, The Breaking Point opened a conversion window of zero seconds and
 * converted nothing for as long as the node existed, and five further nodes that
 * counted on it were starved. **One inert exemption, six dead nodes.** Nothing
 * held the other side of the bargain.
 *
 * THIS IS THAT OTHER SIDE, AND IT HAS TO OBSERVE BEHAVIOUR RATHER THAN EXISTENCE.
 * `test_every_engine_supplied_base_names_code_that_exists` says in its own words
 * why a source search is not enough: "It CANNOT check that the code is ever
 * called, which is exactly what went wrong -- `BaseWindowSeconds` existed the
 * whole time." So every probe below grants the stat and asserts that the reading
 * code's ANSWER CHANGES.
 *
 * THE DISCRIMINATING STEP IS THE MISSING PROBE. A name added to the shared list
 * with nothing reading it fails here, by name, before any probe runs. That is the
 * check #1025 lacked, and adding a name that nothing reads is how this test is
 * proved to work.
 *
 * WHY NOT A CHECK THAT A TEST EXISTS FOR EACH NAME. Because a test existing is
 * not a test covering: a suite can hold a test whose name mentions a stat and
 * whose body never grants it. The probes are here, in this file, where what they
 * measure can be read.
 */
namespace CataclysmStatExemptionTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using Combat = UCataclysmCombatAttributeSet;

	/** Centimetres in a metre, so a case can place a character in metres. */
	constexpr float M = 100.0f;

	/** What each minion probe grants; the mana on hit probe removes its stat
	 *  instead. Not any affix's top roll, so a reading that matched one could
	 *  only have come from the data. */
	constexpr float IncreasePercent = 40.0f;

	/** Small enough that a blow can be read as a difference of two health
	 *  readings. A float near 1,000,000 steps in units of 0.0625 and cannot
	 *  resolve one; 10,000 steps in 0.0009766. Issue #1728. */
	constexpr float TargetHealthPool = 10'000.0f;

	/** A character carrying the attributes a blow needs at both ends. */
	struct FScopedFighter
	{
		FScopedFighter(UWorld* World, float AttackDamage)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();

			// Raw pointers on purpose: AddAttributeSetSubobject is a template and
			// a TObjectPtr deduces the wrapper rather than the set.
			UCataclysmVitalAttributeSet* NewVitals =
				NewObject<UCataclysmVitalAttributeSet>(Actor);
			UCataclysmCombatAttributeSet* NewCombat =
				NewObject<UCataclysmCombatAttributeSet>(Actor);
			UCataclysmResistanceAttributeSet* NewResist =
				NewObject<UCataclysmResistanceAttributeSet>(Actor);
			UCataclysmAllResistanceAttributeSet* NewAllResist =
				NewObject<UCataclysmAllResistanceAttributeSet>(Actor);
			AbilitySystem->AddAttributeSetSubobject(NewVitals);
			AbilitySystem->AddAttributeSetSubobject(NewCombat);
			AbilitySystem->AddAttributeSetSubobject(NewResist);
			AbilitySystem->AddAttributeSetSubobject(NewAllResist);
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);

			AbilitySystem->SetNumericAttributeBase(
				Vital::GetMaxHealthAttribute(), TargetHealthPool);
			AbilitySystem->SetNumericAttributeBase(
				Vital::GetHealthAttribute(), TargetHealthPool);
			AbilitySystem->SetNumericAttributeBase(
				Combat::GetAttackDamageAttribute(), AttackDamage);
		}

		~FScopedFighter()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		float Health() const
		{
			const UAbilitySystemComponent* System =
				UCataclysmTargeting::AbilitySystemOf(Actor);
			return System
				? System->GetNumericAttribute(Vital::GetHealthAttribute())
				: 0.0f;
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/**
	 * Give a character the stat line a player would have after equipping gear
	 * granting one of the exempt stats.
	 *
	 * A BASE OF NOTHING, DELIBERATELY. These stats have no base and can have
	 * none. Giving one a base here would let a probe pass against code that read
	 * the stat's VALUE, which is the mistake the whole exemption exists around.
	 */
	void Grant(AActor* Who, const FString& Stat, float Percent)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Who));
		if (!System)
		{
			return;
		}

		FCataclysmStatModifier Increase;
		Increase.Bucket = ECataclysmStatBucket::Increased;
		Increase.Source = ECataclysmModifierSource::GearAffix;
		Increase.Value = Percent;

		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(*Stat));
		Line.Base = 0.0f;
		Line.Modifiers = {Increase};
		System->SetStatInputs(MoveTemp(Inputs));
	}

	float MaxHealthOf(const ACataclysmMinion* Minion)
	{
		const UAbilitySystemComponent* System =
			UCataclysmTargeting::AbilitySystemOf(Minion);
		return System
			? System->GetNumericAttribute(Vital::GetMaxHealthAttribute())
			: -1.0f;
	}

	/** Summon an imp and assert it really came from the Imp row, because a
	 *  minion whose row was not found keeps the defaults and falls back to a
	 *  different damage rule entirely. */
	ACataclysmMinion* SummonImp(FAutomationTestBase& Test, UWorld* World,
								AActor* Summoner)
	{
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
			Summoner, FVector(1 * M, 0, 0), /*Lifetime=*/20.0f,
			/*bBurns=*/false, TEXT("Imp"));
		if (!Test.TestNotNull(TEXT("an imp"), Imp))
		{
			return nullptr;
		}
		if (Imp->TypeName != FString(TEXT("Imp")))
		{
			Test.AddError(TEXT("DT_MinionTypes could not supply the Imp row. Run "
							   "tools/generate_datatable_assets.py"));
			return nullptr;
		}
		return Imp;
	}

	/** What a probe does: grant the stat, then show the reading code answers
	 *  differently. It reports its own reason for failing. */
	using FProbe = TFunction<void(FAutomationTestBase&)>;

	void ProbeAttackSpeed(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmEnemyCharacter* Commander =
			World->SpawnActor<ACataclysmEnemyCharacter>(
				FVector::ZeroVector, FRotator::ZeroRotator);
		ACataclysmEnemyCharacter* Enemy =
			World->SpawnActor<ACataclysmEnemyCharacter>(
				FVector(6 * M, 0, 0), FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("a commander"), Commander)
			|| !Test.TestNotNull(TEXT("an enemy"), Enemy))
		{
			return;
		}
		Commander->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));

		ACataclysmMinion* Imp = SummonImp(Test, World, Commander);
		if (!Imp)
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };

		const float Plain =
			UCataclysmCommand::AttackIntervalScaleFor(Imp, Enemy);
		Grant(Commander, TEXT("minion_attack_speed"), IncreasePercent);
		const float Geared =
			UCataclysmCommand::AttackIntervalScaleFor(Imp, Enemy);

		Test.TestTrue(
			TEXT("minion_attack_speed shortens a commanded creature's interval, "
				 "so UCataclysmCommand::AttackIntervalScaleFor really reads it"),
			Geared < Plain - 0.001f);
	}

	void ProbeDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Summoner(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Target(World, /*AttackDamage=*/0.0f);

		ACataclysmMinion* Imp = SummonImp(Test, World, Summoner.Actor);
		if (!Imp)
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };

		const float Before = Target.Health();
		Imp->AttackTarget(Target.Actor);
		const float Plain = Before - Target.Health();

		Grant(Summoner.Actor, TEXT("minion_damage"), IncreasePercent);

		const float BeforeGeared = Target.Health();
		Imp->AttackTarget(Target.Actor);
		const float Geared = BeforeGeared - Target.Health();

		// THE FIRST READING IS A SPECIFIC NUMBER RATHER THAN "MORE THAN ZERO",
		// so a build where a minion deals nothing at all fails here rather than
		// passing the comparison below with two zeroes.
		Test.TestTrue(TEXT("the imp deals something without the gear"),
					  Plain > 0.0f);
		Test.TestTrue(
			TEXT("minion_damage raises a minion's blow, so "
				 "ACataclysmMinion::AttackTarget really reads it"),
			Geared > Plain + 0.001f);
	}

	void ProbeHealth(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		// TWO SUMMONERS RATHER THAN ONE MEASURED TWICE, because health is written
		// once at the summoning and cannot be re-read after a change the way a
		// blow can.
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Geared(World, /*AttackDamage=*/0.0f);
		Grant(Geared.Actor, TEXT("minion_health"), IncreasePercent);

		ACataclysmMinion* PlainImp = SummonImp(Test, World, Plain.Actor);
		ACataclysmMinion* GearedImp = SummonImp(Test, World, Geared.Actor);
		if (!PlainImp || !GearedImp)
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(PlainImp)) { PlainImp->Destroy(); } };
		ON_SCOPE_EXIT { if (IsValid(GearedImp)) { GearedImp->Destroy(); } };

		Test.TestTrue(TEXT("the plain imp has health at all"),
					  MaxHealthOf(PlainImp) > 0.0f);
		Test.TestTrue(
			TEXT("minion_health raises a minion's maximum health, so "
				 "ACataclysmMinion::Spawn really reads it"),
			MaxHealthOf(GearedImp) > MaxHealthOf(PlainImp) + 0.001f);
	}

	/**
	 * `minion_duration`, read by `ACataclysmMinion::Spawn` on the lifetime the
	 * summoning states. Issue #1515, the Kept Longer node.
	 *
	 * TWO SUMMONERS, for the reason health gives: the lifetime is set once, at
	 * the summoning. A test world's clock does not move, so a fresh minion's
	 * remaining lifespan is the whole of what it was given.
	 */
	void ProbeDuration(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Geared(World, /*AttackDamage=*/0.0f);
		Grant(Geared.Actor, TEXT("minion_duration"), IncreasePercent);

		ACataclysmMinion* PlainImp = SummonImp(Test, World, Plain.Actor);
		ACataclysmMinion* GearedImp = SummonImp(Test, World, Geared.Actor);
		if (!PlainImp || !GearedImp)
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(PlainImp)) { PlainImp->Destroy(); } };
		ON_SCOPE_EXIT { if (IsValid(GearedImp)) { GearedImp->Destroy(); } };

		Test.TestTrue(TEXT("the plain imp has a lifespan at all"),
					  PlainImp->GetLifeSpan() > 0.0f);
		Test.TestTrue(
			TEXT("minion_duration lengthens a minion's lifespan, so "
				 "ACataclysmMinion::Spawn really reads it"),
			GearedImp->GetLifeSpan() > PlainImp->GetLifeSpan() + 0.001f);
	}

	/**
	 * `cripple_and_weaken_duration`, read by `UCataclysmAilments::Apply` where
	 * a Cripple or a Weaken is created. Issue #1515, the Deeper Hurt node.
	 *
	 * THE SAME CRIPPLE FROM TWO APPLIERS, one granted the stat, each on its own
	 * target, and the time left on each compared. A test world's clock does not
	 * move, so a fresh debuff's time left is the whole of what it was given.
	 */
	/**
	 * A summoner holding Summon Imp, with these stats on its line, and the
	 * living count its skill holds after one of its imps dies. Issue #1515.
	 */
	int32 LivingAfterALoss(FAutomationTestBase& Test, UWorld* World,
						   const TMap<FName, float>& Stats)
	{
		FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
		UCataclysmAbilitySystemComponent* System = Summoner.AbilitySystem;
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
			UCataclysmSummonSkill::StaticClass(), ECataclysmAbilitySlot::Special,
			/*Level=*/100, Summoner.Actor);
		FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Handle);
		UCataclysmSummonSkill* Skill =
			Spec ? Cast<UCataclysmSummonSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Test.TestNotNull(TEXT("a summon skill"), Skill))
		{
			return -1;
		}
		Skill->Params = UCataclysmSkillShapes::ParseParams(
			TEXT("Count=1; Duration=20; Radius=3; Minions=Imp:1"));

		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<FName, float>& Stat : Stats)
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::PassiveKeystone;
			Flat.Value = Stat.Value;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(Stat.Key);
			Line.Base = 0.0f;
			Line.Modifiers = {Flat};
		}
		System->SetStatInputs(MoveTemp(Inputs));

		ACataclysmMinion* Imp = Skill->SummonOne();
		UAbilitySystemComponent* ImpSystem = UCataclysmTargeting::AbilitySystemOf(Imp);
		if (!Test.TestNotNull(TEXT("an imp with an ability system"), ImpSystem))
		{
			return -1;
		}
		ImpSystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 0.0f);
		const int32 Living = Skill->LivingMinionCount();
		for (ACataclysmMinion* Left : Skill->Minions)
		{
			if (IsValid(Left))
			{
				Left->Destroy();
			}
		}
		return Living;
	}

	/**
	 * `minion_death_replaced_every_seconds`, read by
	 * `UCataclysmSummonSkill::ReplaceLost` after a commanded death. Issue #1515,
	 * Press-Ganged. A summoner holding it has its dead imp replaced; a plain one
	 * does not.
	 */
	void ProbeReplacedOnDeath(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const int32 Plain = LivingAfterALoss(Test, World, {});
		const int32 Held = LivingAfterALoss(Test, World,
			{{FName(UCataclysmSummonSkill::ReplacedOnDeathStat), 10.0f}});
		Test.TestEqual(TEXT("a plain summoner's dead imp is not replaced"), Plain, 0);
		Test.TestEqual(
			TEXT("minion_death_replaced_every_seconds replaces it, so "
				 "UCataclysmSummonSkill::ReplaceLost really reads it"),
			Held, 1);
	}

	/**
	 * `minion_explosion_replaced_every_seconds`, the same for an imp whose
	 * death is an explosion. Issue #1515, Rekindled.
	 */
	void ProbeReplacedOnExplosion(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FName Explodes(TEXT("minion_explodes_on_death"));
		const int32 Plain = LivingAfterALoss(Test, World, {{Explodes, 1.0f}});
		const int32 Held = LivingAfterALoss(Test, World,
			{{Explodes, 1.0f},
			 {FName(UCataclysmSummonSkill::ReplacedOnExplosionStat), 5.0f}});
		Test.TestEqual(TEXT("a plain summoner's exploded imp is not replaced"),
			Plain, 0);
		Test.TestEqual(
			TEXT("minion_explosion_replaced_every_seconds replaces it, so "
				 "UCataclysmSummonSkill::ReplaceLost really reads it"),
			Held, 1);
	}

	/**
	 * A reach stat, read by `UCataclysmSkillTemplate::MeleeReachBonusCm` into a
	 * melee strike's reach. The same melee strike on two fighters, one granted
	 * `Granted` of `Stat` flat: its reach is longer.
	 */
	void ProbeMeleeReachBy(FAutomationTestBase& Test, const TCHAR* Stat, float Granted);

	/** `melee_reach_metres`, Overreach's stat. Issue #1515. A metre and a half. */
	void ProbeMeleeReach(FAutomationTestBase& Test)
	{
		ProbeMeleeReachBy(Test, UCataclysmSkillTemplate::MeleeReachMetresStat, 1.5f);
	}

	/** `melee_reach_centimetres`, the reach enchantment's stat since issue
	 *  #2883 (D8). Seventy-five centimetres. */
	void ProbeMeleeReachCentimetres(FAutomationTestBase& Test)
	{
		ProbeMeleeReachBy(Test, UCataclysmSkillTemplate::MeleeReachCentimetresStat, 75.0f);
	}

	void ProbeMeleeReachBy(FAutomationTestBase& Test, const TCHAR* Stat, float Granted)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const auto ReachOfAMeleeStrike = [&Test, World, Stat](float GrantedAmount)
		{
			FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
			UCataclysmAbilitySystemComponent* System = Fighter.AbilitySystem;
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Special,
				/*Level=*/100, Fighter.Actor);
			FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Handle);
			UCataclysmSkillTemplate* Strike = Spec
				? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance())
				: nullptr;
			if (!Test.TestNotNull(TEXT("a strike"), Strike))
			{
				return -1.0f;
			}
			Strike->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=2"));
			Strike->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee"));

			if (GrantedAmount > 0.0f)
			{
				FCataclysmStatModifier Flat;
				Flat.Bucket = ECataclysmStatBucket::Flat;
				Flat.Source = ECataclysmModifierSource::PassiveKeystone;
				Flat.Value = GrantedAmount;
				TMap<FName, FCataclysmStatInputs> Inputs;
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
				Line.Base = 0.0f;
				Line.Modifiers = {Flat};
				System->SetStatInputs(MoveTemp(Inputs));
			}
			return Strike->ScaledRadiusCm();
		};

		const float Plain = ReachOfAMeleeStrike(0.0f);
		const float Longer = ReachOfAMeleeStrike(Granted);
		Test.TestTrue(TEXT("the plain strike reaches at all"), Plain > 0.0f);
		Test.TestTrue(
			FString::Printf(TEXT("%s lengthens a melee strike, so "
								 "UCataclysmSkillTemplate::MeleeReachBonusCm really reads it"), Stat),
			Longer > Plain + 0.001f);
	}

	void ProbeCrippleAndWeakenDuration(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FCataclysmAilmentKind* Cripple =
			UCataclysmAilments::KindNamed(TEXT("Cripple"));
		if (!Test.TestNotNull(TEXT("Cripple is an ailment"), Cripple))
		{
			return;
		}
		const FGameplayTag Tag = UGameplayTagsManager::Get().RequestGameplayTag(
			FName(Cripple->TagName), /*ErrorIfNotFound=*/false);

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Geared(World, /*AttackDamage=*/0.0f);
		Grant(Geared.Actor, UCataclysmAilments::CrippleAndWeakenDurationStat,
			  IncreasePercent);
		FScopedFighter PlainTarget(World, /*AttackDamage=*/0.0f);
		FScopedFighter GearedTarget(World, /*AttackDamage=*/0.0f);

		UCataclysmAilments::Apply(Plain.Actor, PlainTarget.Actor, *Cripple,
								  /*Magnitude=*/1.0f);
		UCataclysmAilments::Apply(Geared.Actor, GearedTarget.Actor, *Cripple,
								  /*Magnitude=*/1.0f);

		const auto SecondsLeftOn = [&Tag](const FScopedFighter& Target)
		{
			float Longest = 0.0f;
			for (const float Seconds :
				 Target.AbilitySystem->GetActiveEffectsTimeRemaining(
					 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
						 FGameplayTagContainer(Tag))))
			{
				Longest = FMath::Max(Longest, Seconds);
			}
			return Longest;
		};

		Test.TestTrue(TEXT("the plain applier's Cripple lasts at all"),
					  SecondsLeftOn(PlainTarget) > 0.0f);
		Test.TestTrue(
			TEXT("cripple_and_weaken_duration lengthens a Cripple its holder "
				 "applies, so UCataclysmAilments::Apply really reads it"),
			SecondsLeftOn(GearedTarget) > SecondsLeftOn(PlainTarget) + 0.001f);
	}

	/**
	 * An actor a skill's sphere overlap can find, carrying health and mana.
	 * Issue #1791.
	 *
	 * THE SHAPE `CataclysmSkillTemplateTests.cpp` GIVES ITS OWN FIGHTER, for the
	 * reason it gives: a strike finds what it hits by overlap, so a fighter with
	 * no collision is never struck and a swing at it never lands.
	 */
	struct FScopedSwinger
	{
		FScopedSwinger(UWorld* World, const FVector& Where)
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

			// Raw pointers on purpose, for the reason `FScopedFighter` gives.
			UCataclysmVitalAttributeSet* NewVitals =
				NewObject<UCataclysmVitalAttributeSet>(Actor);
			UCataclysmCombatAttributeSet* NewCombat =
				NewObject<UCataclysmCombatAttributeSet>(Actor);
			UCataclysmClassResourceAttributeSet* NewResource =
				NewObject<UCataclysmClassResourceAttributeSet>(Actor);
			UCataclysmResistanceAttributeSet* NewResist =
				NewObject<UCataclysmResistanceAttributeSet>(Actor);
			AbilitySystem->AddAttributeSetSubobject(NewVitals);
			AbilitySystem->AddAttributeSetSubobject(NewCombat);
			AbilitySystem->AddAttributeSetSubobject(NewResource);
			AbilitySystem->AddAttributeSetSubobject(NewResist);
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);

			Set(Vital::GetMaxHealthAttribute(), TargetHealthPool);
			Set(Vital::GetHealthAttribute(), TargetHealthPool);
			Set(Vital::GetMaxManaAttribute(), 1000.0f);
			Set(Vital::GetManaAttribute(), 1000.0f);
			Set(Combat::GetAttackDamageAttribute(), 100.0f);
		}

		~FScopedSwinger()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value)
		{
			AbilitySystem->SetNumericAttributeBase(Attribute, Value);
		}

		float Get(const FGameplayAttribute& Attribute) const
		{
			return AbilitySystem->GetNumericAttribute(Attribute);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/**
	 * Grant a flat figure, which is how a flag arrives.
	 *
	 * `Grant` ABOVE MAKES AN INCREASE, which is right for a stat that scales
	 * something and useless for one that is either set or not:
	 * `minion_explodes_on_death` is a flag a passive row sets to one, and an
	 * increase of forty per cent of nothing is still nothing.
	 */
	void GrantFlat(AActor* Who, const FString& Stat, float Value)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Who));
		if (!System)
		{
			return;
		}

		FCataclysmStatModifier Flat;
		Flat.Bucket = ECataclysmStatBucket::Flat;
		Flat.Source = ECataclysmModifierSource::PassiveKeystone;
		Flat.Value = Value;

		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(*Stat));
		Line.Base = 0.0f;
		Line.Modifiers = {Flat};
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/**
	 * Take a stat away, as "You cannot regenerate mana through any means" does.
	 *
	 * FROM AN ENCHANTMENT, because only a source that may grant a More multiplier
	 * may remove a stat: the same removal from a gear affix is ignored, and a
	 * probe granting one would measure the refusal rather than the reader.
	 */
	void Remove(AActor* Who, const FString& Stat)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Who));
		if (!System)
		{
			return;
		}

		FCataclysmStatModifier Removal;
		Removal.Bucket = ECataclysmStatBucket::Removed;
		Removal.Source = ECataclysmModifierSource::Enchantment;
		Removal.Value = 1.0f;

		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(*Stat));
		Line.Base = 0.0f;
		Line.Modifiers = {Removal};
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** A basic swing striking everything around the caster, granted at level 100. */
	UCataclysmStrikeSkill* GrantSwing(FScopedSwinger& Caster)
	{
		const FGameplayAbilitySpecHandle Handle =
			Caster.AbilitySystem->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(),
				ECataclysmAbilitySlot::BasicAttack, /*Level=*/100, Caster.Actor);
		FGameplayAbilitySpec* Spec =
			Handle.IsValid()
				? Caster.AbilitySystem->FindAbilitySpecFromHandle(Handle)
				: nullptr;
		UCataclysmStrikeSkill* Swing =
			Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Swing)
		{
			Swing->SkillName = TEXT("A basic swing");
			Swing->Params =
				UCataclysmSkillShapes::ParseParams(TEXT("Radius=20; Angle=360"));
		}
		return Swing;
	}

	void ProbeManaOnHit(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		// TWO CASTERS RATHER THAN ONE SWINGING TWICE, as `ProbeHealth` has two
		// summoners: each swings once, so nothing about a second activation can
		// be what the reading measures. A hundred metres apart, so neither swing
		// reaches the other pair.
		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger PlainTarget(World, FVector(2 * M, 0, 0));
		FScopedSwinger Removed(World, FVector(0, 100 * M, 0));
		FScopedSwinger RemovedTarget(World, FVector(2 * M, 100 * M, 0));
		Remove(Removed.Actor, UCataclysmSkillSlots::ManaOnHitStat);

		UCataclysmStrikeSkill* PlainSwing = GrantSwing(Plain);
		UCataclysmStrikeSkill* RemovedSwing = GrantSwing(Removed);
		if (!Test.TestNotNull(TEXT("a plain swing"), PlainSwing)
			|| !Test.TestNotNull(TEXT("a swing under the removal"), RemovedSwing))
		{
			return;
		}

		// THE SLOT REALLY PAYS, checked first, or both readings below would
		// compare nothing with nothing.
		const float Paid = PlainSwing->GetManaOnHit();
		if (!Test.TestTrue(
				FString::Printf(TEXT("the basic slot pays mana on hit: %.2f"), Paid),
				Paid > 0.0f))
		{
			return;
		}

		// SPENT DOWN FIRST, because a payment to a full pool is clamped away.
		const FGameplayAttribute Mana = Vital::GetManaAttribute();
		const FGameplayAttribute Health = Vital::GetHealthAttribute();
		Plain.Set(Mana, 500.0f);
		Removed.Set(Mana, 500.0f);

		const auto Swing = [](FScopedSwinger& Caster, UGameplayAbility* Ability)
		{
			return Caster.AbilitySystem->TryActivateAbility(
				Ability->GetCurrentAbilitySpecHandle(),
				/*bAllowRemoteActivation=*/false);
		};
		Test.TestTrue(TEXT("the plain swing goes off"), Swing(Plain, PlainSwing));
		Test.TestTrue(TEXT("and so does the swing under the removal"),
					  Swing(Removed, RemovedSwing));

		// BOTH LANDED, or "paid nothing" below could be a swing that missed.
		Test.TestTrue(TEXT("the plain swing landed"),
					  PlainTarget.Get(Health) < TargetHealthPool - 0.001f);
		Test.TestTrue(TEXT("and so did the swing under the removal"),
					  RemovedTarget.Get(Health) < TargetHealthPool - 0.001f);

		Test.TestEqual(TEXT("the plain swing paid its mana on hit"),
					   Plain.Get(Mana), 500.0f + Paid, 0.01f);
		Test.TestEqual(
			TEXT("with mana_on_hit removed the same swing paid nothing, so "
				 "UCataclysmSkillTemplate::ApplyManaOnHit really reads it"),
			Removed.Get(Mana), 500.0f, 0.01f);
	}

	/**
	 * The radius a summoning skill states for the explosions these probes use.
	 *
	 * WHAT AN EXPLOSION IS WORTH IS NO LONGER STATED HERE. Since issue #1515
	 * it is the minion's own blow times the share its type row gives, so an
	 * imp spawned with its type carries the figure already and these probes
	 * measure one against the other rather than against a number.
	 */
	constexpr float ProbeExplosionRadiusCm = 300.0f;

	/** An imp of the authored type, told how wide its explosion would be. */
	ACataclysmMinion* ImpToldItsExplosion(FAutomationTestBase& Test,
										  AActor* Summoner, const FVector& Where)
	{
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
			Summoner, Where, /*Lifetime=*/20.0f, /*bBurns=*/false, TEXT("Imp"));
		if (!Test.TestNotNull(TEXT("an imp"), Imp))
		{
			return nullptr;
		}
		Imp->RecordExplosionRadius(ProbeExplosionRadiusCm);
		return Imp;
	}

	/** Write a minion's health to nothing, which is how anything else dies. */
	void KillMinion(ACataclysmMinion* Minion)
	{
		if (UAbilitySystemComponent* System =
				UCataclysmTargeting::AbilitySystemOf(Minion))
		{
			System->SetNumericAttributeBase(Vital::GetHealthAttribute(), 0.0f);
		}
	}

	void ProbeExplodesOnDeath(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		// TWO SUMMONERS A HUNDRED METRES APART, as `ProbeManaOnHit` has: each
		// loses one minion, so nothing about a second death can be what the
		// reading measures.
		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Flagged(World, FVector(0, 100 * M, 0));
		GrantFlat(Flagged.Actor, TEXT("minion_explodes_on_death"), 1.0f);

		ACataclysmMinion* PlainImp =
			ImpToldItsExplosion(Test, Plain.Actor, FVector(1 * M, 0, 0));
		ACataclysmMinion* FlaggedImp =
			ImpToldItsExplosion(Test, Flagged.Actor, FVector(1 * M, 100 * M, 0));
		if (!PlainImp || !FlaggedImp)
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(PlainImp)) { PlainImp->Destroy(); } };

		KillMinion(PlainImp);
		KillMinion(FlaggedImp);

		// THE BODY IS THE READING. An explosion destroys the minion at once,
		// and a quiet death leaves the body for half a second (issue #1528),
		// so the difference between the two deaths is visible without a
		// target at the moment of death.
		Test.TestTrue(
			TEXT("a minion whose summoner lacks the flag leaves its body"),
			IsValid(PlainImp));
		Test.TestFalse(
			TEXT("and one whose summoner has it is destroyed by its own "
				 "explosion, so ACataclysmMinion::HandleDeath really reads "
				 "minion_explodes_on_death"),
			IsValid(FlaggedImp));
	}

	void ProbeExplosionDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger PlainTarget(World, FVector(2 * M, 0, 0));
		FScopedSwinger Raised(World, FVector(0, 100 * M, 0));
		FScopedSwinger RaisedTarget(World, FVector(2 * M, 100 * M, 0));
		Grant(Raised.Actor, TEXT("minion_explosion_damage"), IncreasePercent);

		ACataclysmMinion* PlainImp =
			ImpToldItsExplosion(Test, Plain.Actor, FVector(1 * M, 0, 0));
		ACataclysmMinion* RaisedImp =
			ImpToldItsExplosion(Test, Raised.Actor, FVector(1 * M, 100 * M, 0));
		if (!PlainImp || !RaisedImp)
		{
			return;
		}

		// NO FLAG ON EITHER, because this stat belongs to the explosion rather
		// than to the death: the summon cap sets one off the same way, and this
		// calls what the cap calls.
		const FGameplayAttribute Health = Vital::GetHealthAttribute();
		PlainImp->Explode();
		RaisedImp->Explode();

		const float PlainLost = TargetHealthPool - PlainTarget.Get(Health);
		const float RaisedLost = TargetHealthPool - RaisedTarget.Get(Health);

		// THE PLAIN EXPLOSION MUST HURT FIRST, or "more" below would hold with
		// both of them dealing nothing at all.
		if (!Test.TestTrue(
				FString::Printf(TEXT("the plain explosion hurt its target: %.2f"),
								PlainLost),
				PlainLost > 0.0f))
		{
			return;
		}
		Test.TestTrue(
			FString::Printf(
				TEXT("and the one under minion_explosion_damage hurt more "
					 "(%.2f against %.2f), so ACataclysmMinion::Explode really "
					 "reads it"),
				RaisedLost, PlainLost),
			RaisedLost > PlainLost + 0.001f);
	}

	/**
	 * Grant several flat figures at once. `GrantFlat` above replaces the whole
	 * stat line, so two stats that only work together must arrive together.
	 */
	void GrantFlats(AActor* Who, const TMap<FName, float>& Stats)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Who));
		if (!System)
		{
			return;
		}

		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<FName, float>& Stat : Stats)
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::PassiveKeystone;
			Flat.Value = Stat.Value;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(Stat.Key);
			Line.Base = 0.0f;
			Line.Modifiers = {Flat};
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/**
	 * Shared Ruin's two stats, read by `ACataclysmMinion::DeathBlast`. Issue
	 * #1515. Two summoners a hundred metres apart each lose an imp that does
	 * not explode; a target two metres from each imp. Both hold `Held`, and
	 * only the second holds `Probed` as well: the blast needs both figures, so
	 * the first target must lose nothing and the second something.
	 */
	void ProbeDeathBlastStat(FAutomationTestBase& Test, const TCHAR* Probed,
							 float ProbedValue, const TCHAR* Held, float HeldValue)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Without(World, FVector::ZeroVector);
		FScopedSwinger WithoutTarget(World, FVector(3 * M, 0, 0));
		FScopedSwinger With(World, FVector(0, 100 * M, 0));
		FScopedSwinger WithTarget(World, FVector(3 * M, 100 * M, 0));
		GrantFlats(Without.Actor, {{FName(Held), HeldValue}});
		GrantFlats(With.Actor, {{FName(Held), HeldValue}, {FName(Probed), ProbedValue}});

		ACataclysmMinion* WithoutImp =
			ImpToldItsExplosion(Test, Without.Actor, FVector(1 * M, 0, 0));
		ACataclysmMinion* WithImp =
			ImpToldItsExplosion(Test, With.Actor, FVector(1 * M, 100 * M, 0));
		if (!WithoutImp || !WithImp)
		{
			return;
		}
		ON_SCOPE_EXIT
		{
			for (ACataclysmMinion* Imp : {WithoutImp, WithImp})
			{
				if (IsValid(Imp))
				{
					Imp->Destroy();
				}
			}
		};

		KillMinion(WithoutImp);
		KillMinion(WithImp);

		const FGameplayAttribute Health = Vital::GetHealthAttribute();
		Test.TestEqual(
			FString::Printf(TEXT("with %s alone a dying imp hurts nobody"), Held),
			TargetHealthPool - WithoutTarget.Get(Health), 0.0f, 0.001f);
		Test.TestTrue(
			FString::Printf(
				TEXT("and with %s as well it does, so ACataclysmMinion::DeathBlast "
					 "really reads it"),
				Probed),
			TargetHealthPool - WithTarget.Get(Health) > 0.001f);
	}

	void ProbeDeathBlastPercent(FAutomationTestBase& Test)
	{
		ProbeDeathBlastStat(Test,
			ACataclysmMinion::DeathBlastPercentOfMaximumHealthStat, 20.0f,
			ACataclysmMinion::DeathBlastRadiusMetresStat, 4.0f);
	}

	void ProbeDeathBlastRadius(FAutomationTestBase& Test)
	{
		ProbeDeathBlastStat(Test,
			ACataclysmMinion::DeathBlastRadiusMetresStat, 4.0f,
			ACataclysmMinion::DeathBlastPercentOfMaximumHealthStat, 20.0f);
	}

	/**
	 * `shield_break_destroys_minion_every_seconds`, read in
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`. Issue #1515,
	 * Sacrificial Ward. Two shielded summoners, each with an imp, take a blow
	 * worth three times the shield: the plain one's shield breaks, and the one
	 * holding the stat keeps its shield and loses its imp instead.
	 */
	void ProbeShieldWard(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const auto ShieldLeft = [&Test, World](bool bHeld, const FVector& Where)
		{
			FScopedFighter Attacker(World, /*AttackDamage=*/0.0f);
			// NO LOCATION TO SET: `FScopedFighter` has no root component, so it
			// stands at the origin. The ward does not look at distance.
			FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
			Summoner.AbilitySystem->SetNumericAttributeBase(
				Vital::GetMaxEnergyShieldAttribute(), 100.0f);
			Summoner.AbilitySystem->SetNumericAttributeBase(
				Vital::GetEnergyShieldAttribute(), 100.0f);
			if (bHeld)
			{
				GrantFlats(Summoner.Actor,
					{{FName(UCataclysmAbilitySystemComponent::
								ShieldBreakDestroysMinionEverySecondsStat),
					  3.0f}});
			}
			ACataclysmMinion* Imp =
				ImpToldItsExplosion(Test, Summoner.Actor, Where + FVector(1 * M, 0, 0));
			ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
			UCataclysmSkillEffects::ApplyDirectDamage(
				Attacker.Actor, Summoner.Actor, 300.0f);
			return Summoner.AbilitySystem->GetNumericAttribute(
				Vital::GetEnergyShieldAttribute());
		};

		const float Plain = ShieldLeft(false, FVector::ZeroVector);
		const float Held = ShieldLeft(true, FVector(0, 100 * M, 0));
		Test.TestEqual(TEXT("a plain summoner's shield breaks"), Plain, 0.0f, 0.001f);
		Test.TestEqual(
			TEXT("and one holding shield_break_destroys_minion_every_seconds keeps "
				 "it, so PostGameplayEffectExecute really reads it"),
			Held, 100.0f, 0.001f);
	}

	/**
	 * `skill_cost_paid_from_energy_shield`, read by
	 * `UCataclysmGameplayAbility::PoolPaying`. Issue #1515, Cast from Ward. A
	 * character with no mana and a full shield: a cost of 20 finds no pool to pay
	 * it, and with the stat held the shield pays.
	 */
	void ProbeCostPaidFromShield(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const auto Paying = [World](bool bHeld)
		{
			FScopedFighter Caster(World, /*AttackDamage=*/0.0f);
			Caster.AbilitySystem->SetNumericAttributeBase(Vital::GetManaAttribute(), 0.0f);
			Caster.AbilitySystem->SetNumericAttributeBase(
				Vital::GetMaxEnergyShieldAttribute(), 100.0f);
			Caster.AbilitySystem->SetNumericAttributeBase(
				Vital::GetEnergyShieldAttribute(), 100.0f);
			if (bHeld)
			{
				GrantFlats(Caster.Actor,
					{{FName(UCataclysmGameplayAbility::CostPaidFromEnergyShieldStat), 1.0f}});
			}
			return UCataclysmGameplayAbility::PoolPaying(Caster.AbilitySystem, 20.0f);
		};

		Test.TestFalse(TEXT("with no mana, a plain caster finds nothing to pay 20 from"),
					   Paying(false).IsValid());
		Test.TestTrue(
			TEXT("and one holding skill_cost_paid_from_energy_shield pays it from the "
				 "shield, so UCataclysmGameplayAbility::PoolPaying really reads it"),
			Paying(true) == Vital::GetEnergyShieldAttribute());
	}

	/**
	 * Four landed melee blows from `Holder` on a defender with 1,000 armour, and
	 * what the fourth took compared with the third. Rendering Blows, issue #1515:
	 * the third blow removes the holder's share of the armour, so the fourth
	 * takes more than the third exactly when both of its stats are read.
	 */
	float RendingBlowsFourthOverThird(UWorld* World, const FScopedFighter& Holder)
	{
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		Defender.AbilitySystem->SetNumericAttributeBase(
			Combat::GetArmorAttribute(), 1000.0f);

		FGameplayTagContainer Melee;
		Melee.AddTag(UCataclysmDamageCalculation::MeleeTag());

		float Taken[4] = {};
		for (float& Reading : Taken)
		{
			const float Before = Defender.Health();
			UCataclysmSkillEffects::ApplyHit(Holder.Actor, Defender.Actor, 100.0f, Melee);
			Reading = Before - Defender.Health();
		}
		return Taken[3] - Taken[2];
	}

	/**
	 * `third_melee_hit_armour_removed_percent`, read by
	 * `UCataclysmAbilitySystemComponent::NoteLandedMeleeHitFrom`. Issue #1515,
	 * Rendering Blows. With both stats the fourth blow takes more than the
	 * third; with only the seconds it takes the same.
	 */
	void ProbeRendPercent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Held(World, 1000.0f);
		GrantFlats(Held.Actor,
			{{FName(UCataclysmAbilitySystemComponent::RendPercentStat), 20.0f},
			 {FName(UCataclysmAbilitySystemComponent::RendSecondsStat), 6.0f}});
		FScopedFighter SecondsOnly(World, 1000.0f);
		GrantFlats(SecondsOnly.Actor,
			{{FName(UCataclysmAbilitySystemComponent::RendSecondsStat), 6.0f}});

		Test.TestEqual(TEXT("without third_melee_hit_armour_removed_percent the "
							"fourth blow takes what the third did"),
					   RendingBlowsFourthOverThird(World, SecondsOnly), 0.0f, 0.01f);
		Test.TestTrue(TEXT("and with it the fourth takes more, so "
						   "NoteLandedMeleeHitFrom really reads it"),
					  RendingBlowsFourthOverThird(World, Held) > 0.01f);
	}

	/**
	 * `third_melee_hit_armour_removed_seconds`, read by the same function. With
	 * both stats the fourth blow takes more than the third; with only the share
	 * it takes the same, because a removal of no seconds is none.
	 */
	void ProbeRendSeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Held(World, 1000.0f);
		GrantFlats(Held.Actor,
			{{FName(UCataclysmAbilitySystemComponent::RendPercentStat), 20.0f},
			 {FName(UCataclysmAbilitySystemComponent::RendSecondsStat), 6.0f}});
		FScopedFighter PercentOnly(World, 1000.0f);
		GrantFlats(PercentOnly.Actor,
			{{FName(UCataclysmAbilitySystemComponent::RendPercentStat), 20.0f}});

		Test.TestEqual(TEXT("without third_melee_hit_armour_removed_seconds the "
							"fourth blow takes what the third did"),
					   RendingBlowsFourthOverThird(World, PercentOnly), 0.0f, 0.01f);
		Test.TestTrue(TEXT("and with it the fourth takes more, so "
						   "NoteLandedMeleeHitFrom really reads it"),
					  RendingBlowsFourthOverThird(World, Held) > 0.01f);
	}

	/**
	 * The speed multiplier of an Imp two metres from `Holder` after one Ground
	 * Down step. Issue #1515: 1 when the step slows nothing.
	 */
	float GroundDownImpSpeed(UWorld* World, const FScopedSwinger& Holder)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride =
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmImpCharacter* Imp = World->SpawnActor<ACataclysmImpCharacter>(
			ACataclysmImpCharacter::StaticClass(),
			Holder.Actor->GetActorLocation() + FVector(2 * M, 0, 0),
			FRotator::ZeroRotator, Params);
		if (!Imp)
		{
			return -1.0f;
		}
		UCataclysmDebuffs::GroundDownStep(Holder.Actor, 0.25f);
		const float Speed = Imp->SpeedMultiplier();
		Imp->Destroy();
		return Speed;
	}

	/** Ground Down with both of its stats, or with only `Stat`. */
	void ProbeGroundDown(FAutomationTestBase& Test, const TCHAR* Stat, const TCHAR* Other)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Held(World, FVector::ZeroVector);
		GrantFlats(Held.Actor, {{FName(Stat), 15.0f}, {FName(Other), 15.0f}});
		FScopedSwinger Without(World, FVector(0, 100 * M, 0));
		GrantFlats(Without.Actor, {{FName(Other), 15.0f}});

		Test.TestEqual(FString::Printf(TEXT("without %s a creature near the holder "
											"is not slowed"), Stat),
					   GroundDownImpSpeed(World, Without), 1.0f, 0.001f);
		Test.TestTrue(FString::Printf(TEXT("and with it the creature is slowed, so "
										   "GroundDownStep really reads %s"), Stat),
					  GroundDownImpSpeed(World, Held) < 0.999f);
	}

	/** `enemies_near_slowed_within_metres`, read by `UCataclysmDebuffs::GroundDownStep`. */
	void ProbeGroundDownMetres(FAutomationTestBase& Test)
	{
		ProbeGroundDown(Test, UCataclysmDebuffs::GroundDownMetresStat,
						UCataclysmDebuffs::GroundDownPercentStat);
	}

	/** `enemies_near_slowed_percent`, read by the same function. */
	void ProbeGroundDownPercent(FAutomationTestBase& Test)
	{
		ProbeGroundDown(Test, UCataclysmDebuffs::GroundDownPercentStat,
						UCataclysmDebuffs::GroundDownMetresStat);
	}

	/**
	 * `two_handed_weapon_in_each_hand`, read by
	 * `UCataclysmEquipmentComponent::MayHoldTwoTwoHanded`. Issue #1515, Both
	 * Hands Full. A wearer holding it keeps a greatsword in each hand; one
	 * without it keeps only the second put on.
	 */
	void ProbeBothHandsFull(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, 0.0f);
		FScopedFighter Held(World, 0.0f);
		GrantFlats(Held.Actor,
				   {{FName(UCataclysmEquipmentComponent::BothHandsFullStat), 1.0f}});

		const auto WeaponsKept = [](const FScopedFighter& Wearer)
		{
			UCataclysmEquipmentComponent* Equipment =
				NewObject<UCataclysmEquipmentComponent>(Wearer.Actor);
			Equipment->RegisterComponent();
			FCataclysmItem Greatsword;
			Greatsword.Base = FName(TEXT("Weapon_Greatsword"));
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			Equipment->EquipInto(Greatsword, ECataclysmGearSlot::Weapon1,
								 Removed, AlsoRemoved);
			Equipment->EquipInto(Greatsword, ECataclysmGearSlot::Weapon2,
								 Removed, AlsoRemoved);
			return Equipment->NumEquipped();
		};
		Test.TestEqual(TEXT("a wearer without two_handed_weapon_in_each_hand keeps "
							"one greatsword"),
					   WeaponsKept(Plain), 1);
		Test.TestEqual(TEXT("and one holding it keeps both, so MayHoldTwoTwoHanded "
							"really reads it"),
					   WeaponsKept(Held), 2);
	}

	/**
	 * `melee_kill_repeats_attack_every_seconds`, read by
	 * `UCataclysmFollowThrough::NoteMeleeKill`. Issue #1515, Follow Through. A
	 * melee kill by a fighter holding it waits to repeat its strike; one by a
	 * fighter without it does not.
	 */
	void ProbeFollowThrough(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const auto WaitsToRepeat = [&Test](FScopedFighter& Fighter)
		{
			UCataclysmAbilitySystemComponent* System = Fighter.AbilitySystem;
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy,
				/*Level=*/100, Fighter.Actor);
			FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Handle);
			UCataclysmSkillTemplate* Strike = Spec
				? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance())
				: nullptr;
			if (!Test.TestNotNull(TEXT("a strike"), Strike))
			{
				return false;
			}
			Strike->SkillName = TEXT("Probe Strike");
			return UCataclysmFollowThrough::NoteMeleeKill(
				Fighter.Actor, FName(TEXT("Probe Strike")));
		};

		FScopedFighter Plain(World, 0.0f);
		FScopedFighter Held(World, 0.0f);
		GrantFlats(Held.Actor, {{FName(UCataclysmFollowThrough::EverySecondsStat), 3.0f}});
		Test.TestFalse(TEXT("a melee kill by a fighter without "
							"melee_kill_repeats_attack_every_seconds earns no repeat"),
					   WaitsToRepeat(Plain));
		Test.TestTrue(TEXT("and one by a fighter holding it waits to repeat, so "
						   "NoteMeleeKill really reads it"),
					  WaitsToRepeat(Held));
	}

	/**
	 * `enemies_cannot_move_away_within_metres`, read by
	 * `UCataclysmDebuffs::NowhereToRunStep`. Issue #1515, Nowhere to Run. An
	 * Imp near a holder is held; near a fighter without the stat it is not.
	 */
	void ProbeNowhereToRun(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride =
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const auto HoldsAnImp = [&](FScopedFighter& Fighter)
		{
			ACataclysmImpCharacter* Imp = World->SpawnActor<ACataclysmImpCharacter>(
				ACataclysmImpCharacter::StaticClass(),
				Fighter.Actor->GetActorLocation() + FVector(300.0f, 0.0f, 0.0f),
				FRotator::ZeroRotator, Params);
			if (!Test.TestNotNull(TEXT("an Imp"), Imp))
			{
				return false;
			}
			UCataclysmDebuffs::NowhereToRunStep(Fighter.Actor, 0.25f);
			const bool bHeld = Imp->IsHeld();
			Imp->Destroy();
			return bHeld;
		};

		FScopedFighter Plain(World, 0.0f);
		FScopedFighter Holder(World, 0.0f);
		GrantFlats(Holder.Actor, {{FName(UCataclysmDebuffs::NowhereToRunMetresStat), 8.0f}});
		Test.TestFalse(TEXT("an Imp near a fighter without "
							"enemies_cannot_move_away_within_metres is not held"),
					   HoldsAnImp(Plain));
		Test.TestTrue(TEXT("and one near a fighter holding it is, so "
						   "NowhereToRunStep really reads it"),
					  HoldsAnImp(Holder));
	}

	/**
	 * `moving_into_enemy_pushes_aside`, read by `UCataclysmShoulderThrough::Step`.
	 * Issue #1515, Shoulder Through. A walker holding it pushes the enemy it
	 * walks into; one without it does not.
	 */
	void ProbeShoulderThrough(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		// 60 cm apart, inside the 34 + 34 + 10 that touches.
		FScopedSwinger Plain(World, FVector(0, 100 * M, 0));
		FScopedSwinger PlainsEnemy(World, FVector(0.6f * M, 100 * M, 0));
		FScopedSwinger Held(World, FVector::ZeroVector);
		FScopedSwinger HeldsEnemy(World, FVector(0.6f * M, 0, 0));
		GrantFlats(Held.Actor, {{FName(UCataclysmShoulderThrough::Stat), 1.0f}});

		Test.TestNull(TEXT("a walker without moving_into_enemy_pushes_aside pushes "
						   "nothing"),
					  UCataclysmShoulderThrough::Step(Plain.Actor, FVector::ForwardVector));
		Test.TestTrue(TEXT("and one holding it pushes the enemy it walks into, so "
						   "Step really reads it"),
					  UCataclysmShoulderThrough::Step(Held.Actor, FVector::ForwardVector)
						  == HeldsEnemy.Actor);
	}

	/**
	 * `knockback_suppressed`, read by `UCataclysmSkillEffects::ApplyKnockback`.
	 * Issue #1755, Set Stance. A target holding it is not knocked back; one
	 * without it is.
	 */
	void ProbeSetStance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Shover(World, FVector::ZeroVector);
		FScopedSwinger Plain(World, FVector(2.0f * M, 0, 0));
		FScopedSwinger Held(World, FVector(0, 2.0f * M, 0));
		GrantFlats(Held.Actor,
				   {{FName(UCataclysmSkillEffects::KnockbackSuppressedStat), 1.0f}});

		Test.TestTrue(TEXT("a target without knockback_suppressed is knocked back"),
					  UCataclysmSkillEffects::ApplyKnockback(Shover.Actor, Plain.Actor,
															 150.0f));
		Test.TestFalse(TEXT("and one holding it is not, so ApplyKnockback really "
							"reads it"),
					   UCataclysmSkillEffects::ApplyKnockback(Shover.Actor, Held.Actor,
															  150.0f));
	}

	/**
	 * `pin_suppressed`, read by `UCataclysmSkillEffects::ApplyPin`. The War vow options' second slice, 2026-11-25,
	 * Unstoppable's "cannot be ... rooted", a pin counted as the root. A target holding it is not pinned; one without
	 * it is.
	 */
	void ProbePinSuppressed(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Pinner(World, FVector::ZeroVector);
		FScopedSwinger Plain(World, FVector(2.0f * M, 0, 0));
		FScopedSwinger Held(World, FVector(0, 2.0f * M, 0));
		GrantFlats(Held.Actor, {{FName(UCataclysmSkillEffects::PinSuppressedStat), 1.0f}});

		Test.TestTrue(TEXT("a target without pin_suppressed is pinned"),
					  UCataclysmSkillEffects::ApplyPin(Pinner.Actor, Plain.Actor, 2.0f));
		Test.TestFalse(TEXT("and one holding it is not, so ApplyPin really reads it"),
					   UCataclysmSkillEffects::ApplyPin(Pinner.Actor, Held.Actor, 2.0f));
	}

	/**
	 * `minions_repeat_your_skills`, read by `UCataclysmChorus::Repeat`. Issue
	 * #1515, Chorus. A caster holding it with an imp has the imp repeat a skill's
	 * hit; one without it, with an imp too, does not.
	 */
	void ProbeChorus(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Target(World, 0.0f);
		const auto RepeatsFor = [&Test, World, &Target](FScopedFighter& Caster)
		{
			if (!SummonImp(Test, World, Caster.Actor))
			{
				return -1;
			}
			const FGameplayAbilitySpecHandle Handle = Caster.AbilitySystem->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy,
				/*Level=*/100, Caster.Actor);
			FGameplayAbilitySpec* Spec = Caster.AbilitySystem->FindAbilitySpecFromHandle(Handle);
			const UGameplayAbility* Strike = Spec ? Spec->GetPrimaryInstance() : nullptr;
			if (!Test.TestNotNull(TEXT("a strike"), Strike))
			{
				return -1;
			}
			return UCataclysmChorus::Repeat(Caster.Actor, Target.Actor, 1000.0f, Strike);
		};

		FScopedFighter Plain(World, 0.0f);
		FScopedFighter Held(World, 0.0f);
		GrantFlats(Held.Actor, {{FName(UCataclysmChorus::Stat), 1.0f}});
		Test.TestEqual(TEXT("an imp of a caster without minions_repeat_your_skills "
							"repeats nothing"),
					   RepeatsFor(Plain), 0);
		Test.TestEqual(TEXT("and one of a caster holding it repeats the hit, so "
							"Repeat really reads it"),
					   RepeatsFor(Held), 1);
	}

	/**
	 * `minion_held_longest_becomes_your_equal`, read by
	 * `UCataclysmSecondSelf::Step`. Issue #1515, A Second Self. A summoner
	 * holding it has its imp chosen; one without it, with an imp too, does not.
	 */
	void ProbeSecondSelf(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, 0.0f);
		FScopedFighter Held(World, 0.0f);
		GrantFlats(Held.Actor, {{FName(UCataclysmSecondSelf::Stat), 1.0f}});
		if (!SummonImp(Test, World, Plain.Actor) || !SummonImp(Test, World, Held.Actor))
		{
			return;
		}
		Test.TestNull(TEXT("a summoner without minion_held_longest_becomes_your_equal "
						   "chooses no Second Self"),
					  UCataclysmSecondSelf::Step(Plain.Actor));
		Test.TestNotNull(TEXT("and one holding it chooses its imp, so Step really "
							  "reads it"),
						 UCataclysmSecondSelf::Step(Held.Actor));
	}

	/**
	 * `minion_energy_shield_percent_of_yours`, read by
	 * `UCataclysmRegeneration::SharedBloodStep`. Issue #1515, Shared Blood. An
	 * imp summoned by a summoner holding it has a shield; one summoned by a
	 * summoner without it has none.
	 */
	void ProbeSharedBlood(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, 0.0f);
		FScopedFighter Held(World, 0.0f);
		for (const FScopedFighter* Summoner : {&Plain, &Held})
		{
			Summoner->AbilitySystem->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), 500.0f);
		}
		GrantFlats(Held.Actor, {{FName(UCataclysmRegeneration::SharedBloodStat), 20.0f}});

		const auto ShieldOfImpFrom = [&Test, World](const FScopedFighter& Summoner)
		{
			ACataclysmMinion* Imp = SummonImp(Test, World, Summoner.Actor);
			if (!Imp)
			{
				return -1.0f;
			}
			const float Maximum = UCataclysmTargeting::AbilitySystemOf(Imp)->GetNumericAttribute(
				UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute());
			Imp->Destroy();
			return Maximum;
		};
		Test.TestEqual(TEXT("an imp of a summoner without "
							"minion_energy_shield_percent_of_yours has no shield"),
					   ShieldOfImpFrom(Plain), 0.0f);
		Test.TestTrue(TEXT("and one of a summoner holding it has one, so "
						   "SharedBloodStep really reads it"),
					  ShieldOfImpFrom(Held) > 0.0f);
	}

	/**
	 * `mitigated_damage_added_to_next_melee_cap_percent`, read by
	 * `UCataclysmAbilitySystemComponent::NoteMitigatedDamage`. Issue #1515,
	 * Nothing Wasted. Two defenders with 1,000 armour take the same blow; only
	 * the one holding the stat stores what the armour removed.
	 */
	void ProbeMitigatedAdded(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Attacker(World, 1000.0f);
		FScopedFighter Plain(World, 0.0f);
		FScopedFighter Held(World, 0.0f);
		for (const FScopedFighter* Defender : {&Plain, &Held})
		{
			Defender->AbilitySystem->SetNumericAttributeBase(
				Combat::GetArmorAttribute(), 1000.0f);
		}
		GrantFlats(Held.Actor,
			{{FName(UCataclysmAbilitySystemComponent::MitigatedAddedCapStat), 100.0f}});

		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Plain.Actor, 100.0f,
										 FGameplayTagContainer());
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Held.Actor, 100.0f,
										 FGameplayTagContainer());

		Test.TestEqual(TEXT("a defender without "
							"mitigated_damage_added_to_next_melee_cap_percent stores nothing"),
					   Plain.AbilitySystem->StoredMitigatedDamageNow(), 0.0f);
		Test.TestTrue(TEXT("and one holding it stores what its armour removed, so "
						   "NoteMitigatedDamage really reads it"),
					  Held.AbilitySystem->StoredMitigatedDamageNow() > 0.0f);
	}

	/**
	 * `applied_cripple_and_weaken_held_within_metres`, read by
	 * `UCataclysmDebuffs::HoldAppliedNearbyStep`. Issue #1515, No Second Wind.
	 * Two appliers a hundred metres apart each cripple an enemy two metres away
	 * for three seconds; after a second of the clock and a step, the plain one's
	 * has two left and the one holding the stat still has three.
	 */
	void ProbeAppliedHeldNearby(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger PlainsEnemy(World, FVector(2 * M, 0, 0));
		FScopedSwinger Held(World, FVector(0, 100 * M, 0));
		FScopedSwinger HeldsEnemy(World, FVector(2 * M, 100 * M, 0));
		GrantFlats(Held.Actor,
			{{FName(UCataclysmDebuffs::AppliedHeldWithinMetresStat), 4.0f}});

		const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
		UCataclysmSkillEffects::ApplyTagForDuration(Plain.Actor, PlainsEnemy.Actor,
			Cripple, 3.0f, 30.0f);
		UCataclysmSkillEffects::ApplyTagForDuration(Held.Actor, HeldsEnemy.Actor,
			Cripple, 3.0f, 30.0f);

		World->TimeSeconds += 1.0f;
		UCataclysmDebuffs::HoldAppliedNearbyStep(Plain.Actor, 1.0f);
		UCataclysmDebuffs::HoldAppliedNearbyStep(Held.Actor, 1.0f);

		const auto Left = [&Cripple](const FScopedSwinger& Who)
		{
			FGameplayTagContainer Tags;
			Tags.AddTag(Cripple);
			float Longest = -1.0f;
			for (const float Seconds : Who.AbilitySystem->GetActiveEffectsTimeRemaining(
					 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(Tags)))
			{
				Longest = FMath::Max(Longest, Seconds);
			}
			return Longest;
		};
		Test.TestEqual(TEXT("a plain applier's Cripple runs down to two"),
					   Left(PlainsEnemy), 2.0f, 0.01f);
		Test.TestEqual(
			TEXT("and one holding applied_cripple_and_weaken_held_within_metres keeps "
				 "three, so HoldAppliedNearbyStep really reads it"),
			Left(HeldsEnemy), 3.0f, 0.01f);
	}

	/**
	 * Nothing Stops It's two stats, read in
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`. Issue #1515.
	 * `Blows` are dealt in turn to a fighter holding `Stats`, and what it has
	 * left after each is answered.
	 */
	TArray<float> HealthAfterBlows(UWorld* World, const TMap<FName, float>& Stats,
								   const TArray<float>& Blows)
	{
		FScopedFighter Attacker(World, /*AttackDamage=*/0.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		GrantFlats(Defender.Actor, Stats);

		TArray<float> Left;
		for (const float Blow : Blows)
		{
			UCataclysmSkillEffects::ApplyDirectDamage(
				Attacker.Actor, Defender.Actor, Blow);
			Left.Add(Defender.Health());
		}
		return Left;
	}

	/** The interval: above zero, a blow worth twice the pool leaves one health. */
	void ProbeLethalHitSurvived(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const float Lethal = TargetHealthPool * 2.0f;
		const TArray<float> Plain = HealthAfterBlows(World, {}, {Lethal});
		const TArray<float> Held = HealthAfterBlows(World,
			{{FName(UCataclysmAbilitySystemComponent::LethalHitSurvivedEverySecondsStat),
			  20.0f}},
			{Lethal});
		Test.TestEqual(TEXT("a plain fighter is killed by the blow"), Plain[0], 0.0f,
					   0.001f);
		Test.TestEqual(
			TEXT("and one holding lethal_hit_survived_every_seconds is left at one, "
				 "so PostGameplayEffectExecute really reads it"),
			Held[0], 1.0f, 0.001f);
	}

	/**
	 * The window: both fighters survive a lethal blow, and only the one holding
	 * the seconds takes nothing from the blow after it.
	 */
	void ProbeImmuneAfterLethalHit(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FName Every(UCataclysmAbilitySystemComponent::LethalHitSurvivedEverySecondsStat);
		const FName Immune(UCataclysmAbilitySystemComponent::ImmuneAfterLethalHitSecondsStat);
		const TArray<float> Blows = {TargetHealthPool * 2.0f, 0.5f};
		const TArray<float> Plain = HealthAfterBlows(World, {{Every, 20.0f}}, Blows);
		const TArray<float> Held =
			HealthAfterBlows(World, {{Every, 20.0f}, {Immune, 2.0f}}, Blows);
		Test.TestEqual(TEXT("without the window, the second blow hurts"), Plain[1],
					   0.5f, 0.001f);
		Test.TestEqual(
			TEXT("and with damage_immunity_after_lethal_hit_seconds it does not, so "
				 "PostGameplayEffectExecute really reads it"),
			Held[1], 1.0f, 0.001f);
	}

	/**
	 * One probe per exempt stat.
	 *
	 * A NAME WITH NO ENTRY HERE IS THE FAILURE THIS FILE EXISTS FOR. It is not a
	 * gap to be filled by adding an empty probe: an empty probe would pass and
	 * put the exemption straight back into the state issue #1025 describes.
	 */
	/**
	 * Scale a stat, as "Your spells cost 10%-20% less mana" does.
	 *
	 * A MORE MULTIPLIER FROM AN ENCHANTMENT, for the reason `Remove` above gives:
	 * an ordinary affix may not grant one, so a probe that used one would measure
	 * the refusal rather than the reader.
	 */
	void Scale(AActor* Who, const FString& Stat, float Percent)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Who));
		if (!System)
		{
			return;
		}

		FCataclysmStatModifier Multiplier;
		Multiplier.Bucket = ECataclysmStatBucket::More;
		Multiplier.Source = ECataclysmModifierSource::Enchantment;
		Multiplier.Value = Percent;

		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(*Stat));
		Line.Base = 0.0f;
		Line.Modifiers = {Multiplier};
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** A Heavy strike costing 40 mana, a figure no slot in the sheet states. */
	UCataclysmStrikeSkill* GrantCostingSkill(FScopedSwinger& Caster)
	{
		const FGameplayAbilitySpecHandle Handle =
			Caster.AbilitySystem->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(),
				ECataclysmAbilitySlot::Heavy, /*Level=*/100, Caster.Actor);
		FGameplayAbilitySpec* Spec =
			Handle.IsValid()
				? Caster.AbilitySystem->FindAbilitySpecFromHandle(Handle)
				: nullptr;
		UCataclysmStrikeSkill* Skill =
			Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Skill)
		{
			Skill->SkillName = TEXT("A skill that costs something");
			Skill->ManaCostOverride = 40.0f;
		}
		return Skill;
	}

	void ProbeManaCost(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		// TWO CHARACTERS RATHER THAN ONE WITH THE ROW ADDED HALFWAY, as the probes
		// above use two: the reading is asked once of each, so nothing about the
		// order can be what it measures.
		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Cheaper(World, FVector(0, 100 * M, 0));
		Scale(Cheaper.Actor, UCataclysmSkillSlots::ManaCostStat, -50.0f);

		UCataclysmStrikeSkill* PlainSkill = GrantCostingSkill(Plain);
		UCataclysmStrikeSkill* CheaperSkill = GrantCostingSkill(Cheaper);
		if (!Test.TestNotNull(TEXT("a skill that costs mana"), PlainSkill)
			|| !Test.TestNotNull(TEXT("and one under the row"), CheaperSkill))
		{
			return;
		}

		// THE SKILL REALLY COSTS SOMETHING, checked first, or both readings below
		// would compare nothing with nothing.
		const float Base = PlainSkill->GetManaCost();
		if (!Test.TestTrue(
				FString::Printf(TEXT("the skill costs mana: %.1f"), Base),
				Base > 0.0f))
		{
			return;
		}

		Test.TestEqual(TEXT("a character with no row pays the skill's own cost"),
					   PlainSkill->ManaCostFor(Plain.AbilitySystem), Base, 0.01f);
		Test.TestEqual(TEXT("and one carrying a row that halves it pays half"),
					   CheaperSkill->ManaCostFor(Cheaper.AbilitySystem),
					   Base * 0.5f, 0.01f);
	}

	/**
	 * `mana_cost_as_current_health_percent` is read by
	 * `UCataclysmGameplayAbility::ManaCostPaidAsHealthPercent`. Issues #1820 and
	 * #41.
	 *
	 * TWO CHARACTERS, one carrying a flat row of 5 with no condition, each asked
	 * about the same 40-mana skill. The dungeon floor rule writes this row under
	 * `mana_below`; the condition is not what is being probed here, so it is left
	 * off and the reading is asked directly.
	 */
	void ProbeManaCostAsCurrentHealthPercent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Converted(World, FVector(0, 100 * M, 0));
		GrantFlat(Converted.Actor,
				  UCataclysmGameplayAbility::ManaCostAsCurrentHealthPercentStat, 5.0f);

		UCataclysmStrikeSkill* PlainSkill = GrantCostingSkill(Plain);
		UCataclysmStrikeSkill* ConvertedSkill = GrantCostingSkill(Converted);
		if (!Test.TestNotNull(TEXT("a skill that costs mana"), PlainSkill)
			|| !Test.TestNotNull(TEXT("and one under the row"), ConvertedSkill))
		{
			return;
		}

		Test.TestEqual(TEXT("a character with no row pays no share of health"),
			PlainSkill->ManaCostPaidAsHealthPercent(Plain.AbilitySystem), 0.0f,
			0.001f);
		Test.TestEqual(TEXT("and one carrying a row of 5 pays 5% of current health"),
			ConvertedSkill->ManaCostPaidAsHealthPercent(Converted.AbilitySystem),
			5.0f, 0.001f);
	}

	/**
	 * `mana_cost_also_taken_from_health_percent` is read by `UCataclysmGameplayAbility::ApplyCost`, which records the
	 * health a cast also owes beside the mana it took. 2026-10-23, G7c, the Edict of Abstinence.
	 *
	 * TWO CHARACTERS, one carrying a flat row of 25, each casting the same 40-mana skill once. The one carrying it
	 * records a quarter of the 40 it paid; the plain one records nothing.
	 */
	void ProbeManaCostAlsoTakenFromHealthPercent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Taxed(World, FVector(0, 100 * M, 0));
		GrantFlat(Taxed.Actor, UCataclysmGameplayAbility::ManaCostAlsoTakenFromHealthPercentStat, 25.0f);

		UCataclysmStrikeSkill* PlainSkill = GrantCostingSkill(Plain);
		UCataclysmStrikeSkill* TaxedSkill = GrantCostingSkill(Taxed);
		if (!Test.TestNotNull(TEXT("a skill that costs mana"), PlainSkill)
			|| !Test.TestNotNull(TEXT("and one under the row"), TaxedSkill))
		{
			return;
		}
		const bool bPlainCast = Plain.AbilitySystem->TryActivateAbility(PlainSkill->GetCurrentAbilitySpecHandle());
		const bool bTaxedCast = Taxed.AbilitySystem->TryActivateAbility(TaxedSkill->GetCurrentAbilitySpecHandle());
		if (!Test.TestTrue(TEXT("both casts went off"), bPlainCast && bTaxedCast))
		{
			return;
		}

		Test.TestEqual(TEXT("a character with no row owes no health beside its mana"),
			PlainSkill->ManaAlsoTakenAsHealthThisCast(), 0.0f, 0.001f);
		Test.TestEqual(TEXT("and one carrying a row of 25 owes a quarter of the 40 it paid"),
			TaxedSkill->ManaAlsoTakenAsHealthThisCast(), 10.0f, 0.001f);
	}

	/**
	 * `critical_strikes_deal_no_extra_damage` is read beside the critical multiplier in CataclysmVitalAttributeSet.cpp,
	 * which holds the multiplier at 100 while it is above nought. 2026-10-23, G7c, the Edict of Humility.
	 *
	 * TWO ATTACKERS of 1,000 attack damage at a 50% chance and the attribute's 150, the roll pinned so both critically
	 * strike; one carries a flat row of 1. Its critical strike must be two thirds of the other's.
	 */
	void ProbeCriticalStrikesDealNoExtraDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const CataclysmTestWorld::FScopedCritRoll AlwaysCrits(0.0f);

		FScopedFighter Plain(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Humbled(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		Plain.AbilitySystem->SetNumericAttributeBase(Combat::GetCritChanceAttribute(), 50.0f);
		Humbled.AbilitySystem->SetNumericAttributeBase(Combat::GetCritChanceAttribute(), 50.0f);
		GrantFlat(Humbled.Actor, UCataclysmDamageCalculation::CriticalStrikesDealNoExtraDamageStat, 1.0f);

		FCataclysmDamageResult Full;
		UCataclysmSkillEffects::ApplyHit(Plain.Actor, Defender.Actor, 100.0f, FGameplayTagContainer(),
										 FCataclysmHitDelivery(), &Full);
		FCataclysmDamageResult Held;
		UCataclysmSkillEffects::ApplyHit(Humbled.Actor, Defender.Actor, 100.0f, FGameplayTagContainer(),
										 FCataclysmHitDelivery(), &Held);

		if (!Test.TestTrue(TEXT("both blows landed and both critically struck"),
				Full.DealtToHealth > 0.0f && Full.bWasCritical && Held.bWasCritical))
		{
			return;
		}
		Test.TestEqual(TEXT("the carrying attacker's critical strike deals the hit and no more: two thirds of the other's"),
			Held.DealtToHealth, Full.DealtToHealth / 1.5f, 0.01f);
	}

	/**
	 * `cooldown_lengthening` is read by
	 * `UCataclysmGameplayAbility::CooldownAfterReduction`. Issue #1994.
	 *
	 * TWO CHARACTERS, one carrying a flat row of 100, asked for the same four
	 * second cooldown. A bare actor is enough: the lookup needs only an ability
	 * system with the combat set, which is what decides that a cooldown is
	 * worked out at all.
	 */
	void ProbeCooldownLengthening(FAutomationTestBase& Test)
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game,
										   /*bInformEngineOfWorld=*/false);
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const auto Make = [World]()
		{
			AActor* Actor = World->SpawnActor<AActor>();
			check(Actor);
			UCataclysmAbilitySystemComponent* System =
				NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			UCataclysmCombatAttributeSet* Combat =
				NewObject<UCataclysmCombatAttributeSet>(Actor);
			System->AddAttributeSetSubobject(Combat);
			System->InitAbilityActorInfo(Actor, Actor);
			return System;
		};
		UCataclysmAbilitySystemComponent* Plain = Make();
		UCataclysmAbilitySystemComponent* Longer = Make();

		FCataclysmStatModifier Flat;
		Flat.Bucket = ECataclysmStatBucket::Flat;
		Flat.Source = ECataclysmModifierSource::Enchantment;
		Flat.Value = 100.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line =
			Inputs.FindOrAdd(FName(UCataclysmSkillSlots::CooldownLengtheningStat));
		Line.Base = 0.0f;
		Line.Modifiers = {Flat};
		Longer->SetStatInputs(MoveTemp(Inputs));

		Test.TestEqual(TEXT("a character with no row keeps a four second cooldown"),
			UCataclysmGameplayAbility::CooldownAfterReduction(Plain, 4.0f),
			4.0f, 0.001f);
		Test.TestEqual(TEXT("and one carrying a row of 100 waits eight"),
			UCataclysmGameplayAbility::CooldownAfterReduction(Longer, 4.0f),
			8.0f, 0.001f);
	}

	/**
	 * `cooldown_recovery` is read by `UCataclysmGameplayAbility::CooldownAfterReduction`. Issues #1820 and #41.
	 *
	 * FOUR CHARACTERS asked for the same four second cooldown: one with no row, one carrying a flat 50 of the stat,
	 * one carrying a flat 100 of `cooldown_reduction`, and one carrying both. The stat divides by 1.5 beside
	 * whatever the reduction divides by. Bare actors, as `ProbeCooldownLengthening` uses; none stands anywhere.
	 */
	void ProbeCooldownRecovery(FAutomationTestBase& Test)
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game,
										   /*bInformEngineOfWorld=*/false);
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const auto Make = [World](float RecoveryPercent, float ReductionPercent)
		{
			AActor* Actor = World->SpawnActor<AActor>();
			check(Actor);
			UCataclysmAbilitySystemComponent* System =
				NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			UCataclysmCombatAttributeSet* Combat =
				NewObject<UCataclysmCombatAttributeSet>(Actor);
			System->AddAttributeSetSubobject(Combat);
			System->InitAbilityActorInfo(Actor, Actor);

			TMap<FName, FCataclysmStatInputs> Inputs;
			const auto Carry = [&Inputs](const TCHAR* Stat, float Value)
			{
				if (Value <= 0.0f)
				{
					return;
				}
				FCataclysmStatModifier Flat;
				Flat.Bucket = ECataclysmStatBucket::Flat;
				Flat.Source = ECataclysmModifierSource::Enchantment;
				Flat.Value = Value;
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
				Line.Base = 0.0f;
				Line.Modifiers = {Flat};
			};
			Carry(UCataclysmSkillSlots::CooldownRecoveryStat, RecoveryPercent);
			Carry(TEXT("cooldown_reduction"), ReductionPercent);
			System->SetStatInputs(MoveTemp(Inputs));
			return System;
		};
		UCataclysmAbilitySystemComponent* Plain = Make(0.0f, 0.0f);
		UCataclysmAbilitySystemComponent* Faster = Make(50.0f, 0.0f);
		UCataclysmAbilitySystemComponent* Reduced = Make(0.0f, 100.0f);
		UCataclysmAbilitySystemComponent* Both = Make(50.0f, 100.0f);

		const float PlainSeconds = UCataclysmGameplayAbility::CooldownAfterReduction(Plain, 4.0f);
		const float ReducedSeconds = UCataclysmGameplayAbility::CooldownAfterReduction(Reduced, 4.0f);
		Test.TestEqual(TEXT("a character with no row keeps a four second cooldown"), PlainSeconds, 4.0f, 0.001f);
		Test.TestEqual(TEXT("set-up: one carrying 100 of cooldown_reduction waits two"), ReducedSeconds, 2.0f, 0.001f);
		Test.TestEqual(TEXT("one carrying 50 of cooldown_recovery waits four divided by 1.5"),
			UCataclysmGameplayAbility::CooldownAfterReduction(Faster, 4.0f), PlainSeconds / 1.5f, 0.001f);
		Test.TestEqual(TEXT("and one carrying both waits the reduced two divided by 1.5, so the stat divides beside "
							"the reduction and is not added to it"),
			UCataclysmGameplayAbility::CooldownAfterReduction(Both, 4.0f), ReducedSeconds / 1.5f, 0.001f);
	}

	/**
	 * `skill_charges_bonus` is read by
	 * `UCataclysmAbilitySystemComponent::SkillChargesMaximum`. Issue #1833,
	 * skill charges. Two characters, one carrying a flat row of 2: a skill
	 * holds one use on the first and three on the second.
	 */
	void ProbeSkillCharges(FAutomationTestBase& Test)
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game,
										   /*bInformEngineOfWorld=*/false);
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const auto Make = [World]()
		{
			AActor* Actor = World->SpawnActor<AActor>();
			check(Actor);
			UCataclysmAbilitySystemComponent* System =
				NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			System->InitAbilityActorInfo(Actor, Actor);
			return System;
		};
		UCataclysmAbilitySystemComponent* Plain = Make();
		UCataclysmAbilitySystemComponent* Charged = Make();

		FCataclysmStatModifier Flat;
		Flat.Bucket = ECataclysmStatBucket::Flat;
		Flat.Source = ECataclysmModifierSource::Enchantment;
		Flat.Value = 2.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(
			FName(UCataclysmAbilitySystemComponent::SkillChargesBonusStat));
		Line.Base = 0.0f;
		Line.Modifiers = {Flat};
		Charged->SetStatInputs(MoveTemp(Inputs));

		Test.TestEqual(TEXT("a character with no row holds one use"),
			Plain->SkillChargesMaximum(FGameplayTagContainer()), 1);
		Test.TestEqual(TEXT("and one carrying a row of 2 holds three"),
			Charged->SkillChargesMaximum(FGameplayTagContainer()), 3);
	}

	/**
	 * `resistance_cap` is read by `UCataclysmDamageCalculation::ResistanceCapOf`.
	 * Issue #1833, the kill counter. Two characters, one carrying a flat row of
	 * 10: the first's cap is 70 and the second's 80.
	 */
	void ProbeResistanceCap(FAutomationTestBase& Test)
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game,
										   /*bInformEngineOfWorld=*/false);
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const auto Make = [World]()
		{
			AActor* Actor = World->SpawnActor<AActor>();
			check(Actor);
			UCataclysmAbilitySystemComponent* System =
				NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			System->InitAbilityActorInfo(Actor, Actor);
			return System;
		};
		UCataclysmAbilitySystemComponent* Plain = Make();
		UCataclysmAbilitySystemComponent* Raised = Make();

		FCataclysmStatModifier Flat;
		Flat.Bucket = ECataclysmStatBucket::Flat;
		Flat.Source = ECataclysmModifierSource::Enchantment;
		Flat.Value = 10.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(
			FName(UCataclysmDamageCalculation::ResistanceCapStat));
		Line.Base = 0.0f;
		Line.Modifiers = {Flat};
		Raised->SetStatInputs(MoveTemp(Inputs));

		Test.TestEqual(TEXT("a character with no row is held to 70"),
			UCataclysmDamageCalculation::ResistanceCapOf(Plain), 70.0f, 0.001f);
		Test.TestEqual(TEXT("and one carrying a row of 10 to 80"),
			UCataclysmDamageCalculation::ResistanceCapOf(Raised), 80.0f, 0.001f);
	}

	void ProbeHitsCountAsYours(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		// TWO SUMMONERS, ONE HOLDING THE KEYSTONE FLAG, each with its own imp
		// and its own target, so neither reading can be the other's.
		FScopedFighter Plain(World, /*AttackDamage=*/1000.0f);
		FScopedFighter PlainTarget(World, /*AttackDamage=*/0.0f);
		FScopedFighter Flagged(World, /*AttackDamage=*/1000.0f);
		FScopedFighter FlaggedTarget(World, /*AttackDamage=*/0.0f);
		GrantFlat(Flagged.Actor, TEXT("minion_hits_count_as_yours"), 1.0f);

		ACataclysmMinion* PlainImp = SummonImp(Test, World, Plain.Actor);
		ACataclysmMinion* FlaggedImp = SummonImp(Test, World, Flagged.Actor);
		if (!PlainImp || !FlaggedImp)
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(PlainImp)) { PlainImp->Destroy(); } };
		ON_SCOPE_EXIT { if (IsValid(FlaggedImp)) { FlaggedImp->Destroy(); } };

		PlainImp->AttackTarget(PlainTarget.Actor);
		FlaggedImp->AttackTarget(FlaggedTarget.Actor);

		// THE RECORD THE TARGET KEEPS IS THE READING, rather than a listener:
		// `UCataclysmCombatEvents::NoteBlow` writes the same attacker into the
		// target's last blow as it puts on the notice, and a death reads the
		// killer out of that record.
		UCataclysmAbilitySystemComponent* PlainHit =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(PlainTarget.Actor));
		UCataclysmAbilitySystemComponent* FlaggedHit =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(FlaggedTarget.Actor));
		if (!Test.TestNotNull(TEXT("the plain target records what hit it"), PlainHit)
			|| !Test.TestNotNull(TEXT("and so does the other"), FlaggedHit))
		{
			return;
		}

		// A BLOW MUST HAVE LANDED FIRST, or both readings below would be null
		// and the comparison would hold for the wrong reason.
		if (!Test.TestTrue(TEXT("the plain imp's blow was recorded"),
						   PlainHit->GetLastBlow().DealtBy == PlainImp))
		{
			return;
		}

		Test.TestTrue(
			TEXT("a minion's blow is credited to the minion by default"),
			PlainHit->GetLastBlow().Attacker == PlainImp);
		Test.TestTrue(
			TEXT("and to the summoner that holds the flag, so "
				 "UCataclysmCombatEvents::NoteBlow really reads "
				 "minion_hits_count_as_yours"),
			FlaggedHit->GetLastBlow().Attacker == Flagged.Actor);
	}

	/**
	 * Behind the Veil's two numbers, granted together.
	 *
	 * TOGETHER BECAUSE `GrantFlat` ABOVE REPLACES THE WHOLE STAT MAP. Calling it
	 * once per stat would leave only the second, and the probe would then
	 * measure a character missing the other half.
	 */
	void GrantTheVeil(AActor* Who, float Metres, float Minimum)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Who));
		if (!System)
		{
			return;
		}

		auto Flat = [](float Value)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::PassiveKeystone;
			Row.Value = Value;

			FCataclysmStatInputs Line;
			Line.Base = 0.0f;
			Line.Modifiers = {Row};
			return Line;
		};

		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.Add(FName(TEXT("minions_draw_nearby_enemies_metres")),
				   Flat(Metres));
		Inputs.Add(FName(TEXT("minions_draw_nearby_enemies_minimum")),
				   Flat(Minimum));
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/**
	 * A character on the players' side and a creature standing `Metres` away.
	 *
	 * REAL CHARACTERS AND NOT `FScopedFighter`, because both probes below turn
	 * on the distance between the two, and a bare actor with no root component
	 * stands at the origin whatever it is told.
	 */
	bool AVeilPair(FAutomationTestBase& Test, UWorld* World, float Metres,
				   ACataclysmEnemyCharacter*& Summoner,
				   ACataclysmEnemyCharacter*& Hunting)
	{
		Summoner = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector::ZeroVector, FRotator::ZeroRotator);
		Hunting = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(Metres * M, 0, 0), FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("a summoner"), Summoner)
			|| !Test.TestNotNull(TEXT("a creature hunting it"), Hunting))
		{
			return false;
		}

		Summoner->SetGenericTeamId(
			UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		return true;
	}

	void ProbeMinionsDrawNearbyEnemiesMetres(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmEnemyCharacter* Summoner = nullptr;
		ACataclysmEnemyCharacter* Hunting = nullptr;
		if (!AVeilPair(Test, World, /*Metres=*/8.0f, Summoner, Hunting))
		{
			return;
		}

		ACataclysmMinion* Imp = SummonImp(Test, World, Summoner);
		if (!Imp)
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };

		// THE ONLY THING THAT MOVES IS THE REACH ROW. The creature stands eight
		// metres away throughout, so a reader that ignored this stat would
		// answer the same both times.
		GrantTheVeil(Summoner, /*Metres=*/6.0f, /*Minimum=*/1.0f);
		Test.TestNull(
			TEXT("a reach of six does not reach a creature eight metres away"),
			UCataclysmCommand::MinionDrawingEnemyFrom(Summoner, Hunting));

		GrantTheVeil(Summoner, /*Metres=*/10.0f, /*Minimum=*/1.0f);
		Test.TestTrue(
			TEXT("and a reach of ten does, so "
				 "UCataclysmCommand::MinionDrawingEnemyFrom really reads "
				 "minions_draw_nearby_enemies_metres"),
			UCataclysmCommand::MinionDrawingEnemyFrom(Summoner, Hunting) == Imp);
	}

	void ProbeMinionsDrawNearbyEnemiesMinimum(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmEnemyCharacter* Summoner = nullptr;
		ACataclysmEnemyCharacter* Hunting = nullptr;
		if (!AVeilPair(Test, World, /*Metres=*/4.0f, Summoner, Hunting))
		{
			return;
		}

		ACataclysmMinion* Imp = SummonImp(Test, World, Summoner);
		if (!Imp)
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };

		// AND HERE ONLY THE COUNT MOVES. One minion stands there throughout and
		// the reach is the same both times.
		GrantTheVeil(Summoner, /*Metres=*/10.0f, /*Minimum=*/1.0f);
		Test.TestTrue(
			TEXT("a row asking for one is satisfied by one minion"),
			UCataclysmCommand::MinionDrawingEnemyFrom(Summoner, Hunting) == Imp);

		GrantTheVeil(Summoner, /*Metres=*/10.0f, /*Minimum=*/5.0f);
		Test.TestNull(
			TEXT("and one asking for five is not, so "
				 "UCataclysmCommand::MinionDrawingEnemyFrom really reads "
				 "minions_draw_nearby_enemies_minimum"),
			UCataclysmCommand::MinionDrawingEnemyFrom(Summoner, Hunting));
	}

	// ------------------------------------------------------------------
	// THE SECOND PROMISE THIS FILE KEEPS, AND IT IS A DIFFERENT ONE. Issue
	// #1973. Above: every stat with no gameplay attribute is read by bespoke
	// code. Below: every stat the shipped data SCALES is asked for through the
	// pipeline. A scaled row is never folded into its attribute -- it is worked
	// out when something asks -- so a scaled row on a stat nothing asks for
	// grants nothing, with no error and no warning. That is what
	// `Ritualist_capstone_200#3` did for as long as it existed.
	// ------------------------------------------------------------------

	/**
	 * A modifier on `Stat` worth `Percent` per unit of `Scale`, over `Base`.
	 *
	 * THE BASE IS NOT OPTIONAL AND THAT COST A BUILD. `StatForSkill`'s third
	 * argument is a FALLBACK, used only when the character has no line for the
	 * stat; once a line exists the pipeline multiplies the LINE'S base. A line
	 * recorded with a base of nothing therefore answers nothing however large
	 * the increase, and every probe reading such a stat measured 0 against 0 --
	 * ten of the twelve, on the first run of this test. Each probe passes the
	 * figure its subject really holds.
	 */
	void ScaledBy(AActor* Who, const FString& Stat, float Percent,
				  ECataclysmStatScale Scale, float Base,
				  float ReachMetres = -1.0f)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Who));
		if (!System)
		{
			return;
		}

		// INCREASED RATHER THAN MORE, because that is the bucket every scaled
		// row in the sheet uses but one, and a bucket a probe invented would
		// measure a path no row takes.
		FCataclysmStatModifier Modifier;
		Modifier.Bucket = ECataclysmStatBucket::Increased;
		Modifier.Source = ECataclysmModifierSource::PassiveKeystone;
		Modifier.Value = Percent;
		Modifier.Scale = Scale;
		Modifier.ScaleStep = 1.0f;

		// AND HOW FAR IT LOOKS, WHICH IS NOT DECORATION FOR ONE OF THESE.
		// `WithEnemiesInReach` walks the world only for a modifier that states
		// a reach; one that states none counts nobody, and the probe reading
		// enemies nearby measured 1.000 against 1.000 until this was passed.
		Modifier.ReachMetres = ReachMetres;

		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(*Stat));
		Line.Base = Base;
		Line.Modifiers = {Modifier};
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** Two debuffs on a character, which is what `debuffs_carried` counts. */
	void GiveTwoDebuffs(AActor* Who)
	{
		UCataclysmSkillEffects::ApplyTagForDuration(
			Who, Who, UCataclysmDebuffs::BleedTag(), 30.0f);
		UCataclysmSkillEffects::ApplyTagForDuration(
			Who, Who, UCataclysmDebuffs::WeakenTag(), 30.0f);
	}

	/**
	 * `attack_damage`, scaled by debuffs carried, asked by
	 * `UCataclysmAbilitySystemComponent::AttackDamageIncreasesForSkill`.
	 *
	 * FIVE SHIPPED ROWS PAIR THOSE TWO, which is why this probe uses that scale
	 * rather than whichever is easiest to drive.
	 */
	void ProbeScaledAttackDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Attacker(World, /*AttackDamage=*/1000.0f);
		ScaledBy(Attacker.Actor, TEXT("attack_damage"), 50.0f,
				 ECataclysmStatScale::PerDebuffCarried, /*Base=*/1000.0f);

		const UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Attacker.Actor));
		if (!Test.TestNotNull(TEXT("an ability system"),
							  const_cast<UCataclysmAbilitySystemComponent*>(System)))
		{
			return;
		}

		const float Clean = System->AttackDamageIncreasesForSkill(
			FGameplayTagContainer(), 0.0f, 0.0f, -1.0f, false, nullptr, 0);
		GiveTwoDebuffs(Attacker.Actor);
		const float Carrying = System->AttackDamageIncreasesForSkill(
			FGameplayTagContainer(), 0.0f, 0.0f, -1.0f, false, nullptr, 0);

		Test.TestTrue(
			FString::Printf(TEXT("attack_damage is asked for, so two debuffs "
								 "raise its increases: %.2f against %.2f"),
							Carrying, Clean),
			Carrying > Clean + 0.001f);
	}

	/**
	 * `spell_damage`, scaled by debuffs carried, asked by
	 * `UCataclysmSkillEffects::SpellDamageOf`. Five shipped rows pair them.
	 */
	void ProbeScaledSpellDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Caster(World, /*AttackDamage=*/0.0f);
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Caster.Actor));
		if (!Test.TestNotNull(TEXT("an ability system"), System))
		{
			return;
		}
		System->SetNumericAttributeBase(
			UCataclysmCombatAttributeSet::GetSpellDamageAttribute(), 100.0f);
		ScaledBy(Caster.Actor, TEXT("spell_damage"), 50.0f,
				 ECataclysmStatScale::PerDebuffCarried, /*Base=*/100.0f);

		const float Clean = UCataclysmSkillEffects::SpellDamageOf(
			System, FGameplayTagContainer());
		GiveTwoDebuffs(Caster.Actor);
		const float Carrying = UCataclysmSkillEffects::SpellDamageOf(
			System, FGameplayTagContainer());

		Test.TestTrue(
			FString::Printf(TEXT("spell_damage is asked for, so two debuffs "
								 "raise it: %.2f against %.2f"),
							Carrying, Clean),
			Carrying > Clean + 0.001f);
	}

	/**
	 * `class_resource`, scaled by maximum mana, asked by
	 * `UCataclysmAbilitySystemComponent::MaximumClassResource`. Issue #1515:
	 * `Ritualist_keystone_d_kC` Vessel is the pairing, and it granted nothing
	 * until that lookup existed.
	 */
	void ProbeScaledMaximumClassResource(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Caster(World, /*AttackDamage=*/0.0f);
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Caster.Actor));
		if (!Test.TestNotNull(TEXT("an ability system"), System))
		{
			return;
		}

		// A CLASS RESOURCE SET FIRST, which the fighter does not carry: only a
		// player class has a bar. Without it the write below is refused with an
		// engine error and the lookup answers nothing both times -- which is how
		// this probe failed the first time it ran, on 2026-09-23, five days after
		// it was written.
		System->AddAttributeSetSubobject(
			NewObject<UCataclysmClassResourceAttributeSet>(Caster.Actor));

		// A HUNDRED OF EACH: the bar this scales, and the mana it scales by.
		// `Ritualist_keystone_d_kC` Vessel reads "1 Fervour for every 20 maximum
		// mana", so a hundred mana is five steps.
		System->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
			100.0f);
		ScaledBy(Caster.Actor, TEXT("class_resource"), 1.0f,
				 ECataclysmStatScale::PerPointOfMaximumMana, /*Base=*/100.0f);

		// THE READING MOVES FROM NOTHING TO A HUNDRED, so the scale's own answer
		// moves with it rather than the probe reading a figure that was always
		// there.
		System->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 0.0f);
		const float Without = System->MaximumClassResource();
		System->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100.0f);
		const float With = System->MaximumClassResource();

		Test.TestTrue(
			FString::Printf(TEXT("class_resource is asked for, so maximum mana "
								 "raises the bar: %.2f against %.2f"),
							With, Without),
			With > Without);
	}

	/**
	 * `max_energy_shield`, scaled by minions held, asked by
	 * `UCataclysmAbilitySystemComponent::MaximumEnergyShield`. Issue #1973: this
	 * is the pairing that granted nothing until that lookup existed.
	 */
	/**
	 * `health_reserved`, scaled by minions held, asked by
	 * `UCataclysmAbilitySystemComponent::HealthReserved`, which every heal's
	 * ceiling and the regeneration step's hold read. Issue #1833: "Each minion
	 * reserves 100-500 hp" is a flat 100-500 scaled by `minions_held`.
	 *
	 * A FLAT ROW RATHER THAN `ScaledBy`'S INCREASE, because a reservation has no
	 * base for an increase to act on: the row states points.
	 */
	void ProbeScaledHealthReserved(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Summoner.Actor));
		if (!Test.TestNotNull(TEXT("an ability system"), System))
		{
			return;
		}
		System->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000.0f);

		FCataclysmStatModifier Points;
		Points.Bucket = ECataclysmStatBucket::Flat;
		Points.Source = ECataclysmModifierSource::Enchantment;
		Points.Value = 100.0f;
		Points.Scale = ECataclysmStatScale::PerMinionHeld;
		Points.ScaleStep = 1.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(
			FName(UCataclysmAbilitySystemComponent::HealthReservedStat));
		Line.Base = 0.0f;
		Line.Modifiers = {Points};
		System->SetStatInputs(MoveTemp(Inputs));

		const float Alone = System->UnreservedMaximumHealth();
		ACataclysmMinion* Imp = SummonImp(Test, World, Summoner.Actor);
		if (!Imp)
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
		const float Holding = System->UnreservedMaximumHealth();

		Test.TestTrue(
			FString::Printf(TEXT("health_reserved is asked for, so a minion lowers "
								 "the health that may be held: %.2f against %.2f"),
							Holding, Alone),
			Holding < Alone - 0.001f);
	}

	void ProbeScaledMaximumEnergyShield(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Summoner.Actor));
		if (!Test.TestNotNull(TEXT("an ability system"), System))
		{
			return;
		}
		System->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), 100.0f);
		ScaledBy(Summoner.Actor, TEXT("max_energy_shield"), 25.0f,
				 ECataclysmStatScale::PerMinionHeld, /*Base=*/100.0f);

		const float Alone = System->MaximumEnergyShield();
		ACataclysmMinion* Imp = SummonImp(Test, World, Summoner.Actor);
		if (!Imp)
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
		const float Holding = System->MaximumEnergyShield();

		Test.TestTrue(
			FString::Printf(TEXT("max_energy_shield is asked for, so a minion "
								 "raises it: %.2f against %.2f"),
							Holding, Alone),
			Holding > Alone + 0.001f);
	}

	/**
	 * `retaliation`, scaled by health missing, asked by `StatOfRetaliator` in
	 * `CataclysmRetaliation.cpp` and reachable through `AmountFor`.
	 */
	void ProbeScaledRetaliation(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Defender.Actor));
		if (!Test.TestNotNull(TEXT("an ability system"), System))
		{
			return;
		}
		System->SetNumericAttributeBase(
			UCataclysmCombatAttributeSet::GetRetaliationAttribute(), 10.0f);
		System->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000.0f);
		System->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000.0f);
		ScaledBy(Defender.Actor, TEXT("retaliation"), 1.0f,
				 ECataclysmStatScale::PerPercentOfMaximumHealthMissing,
				 /*Base=*/10.0f);

		const float Whole = UCataclysmRetaliation::AmountFor(System, 100.0f);
		System->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetHealthAttribute(), 400.0f);
		const float Hurt = UCataclysmRetaliation::AmountFor(System, 100.0f);

		Test.TestTrue(
			FString::Printf(TEXT("retaliation is asked for, so missing health "
								 "raises it: %.2f against %.2f"), Hurt, Whole),
			Hurt > Whole + 0.001f);
	}

	/**
	 * `attack_speed`, scaled by momentum, asked by
	 * `UCataclysmBasicAttack::SecondsBetweenSwingsFor`.
	 *
	 * THE ANSWER FALLS RATHER THAN RISES, because it is seconds between swings:
	 * more attack speed is less time, so the assertion is the other way round
	 * from every other probe here and says so.
	 */
	void ProbeScaledAttackSpeed(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Swinger(World, /*AttackDamage=*/100.0f);
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Swinger.Actor));
		if (!Test.TestNotNull(TEXT("an ability system"), System))
		{
			return;
		}
		System->SetNumericAttributeBase(
			UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 1.0f);
		ScaledBy(Swinger.Actor, TEXT("attack_speed"), 50.0f,
				 ECataclysmStatScale::PerStackOfSanguineMomentum, /*Base=*/1.0f);

		const float Still = UCataclysmBasicAttack::SecondsBetweenSwingsFor(System);

		// THE STACK IS GRANTED DIRECTLY, NOT THROUGH THE EVENT THAT USUALLY
		// GRANTS IT. `UCataclysmStacks::NoteHealthCostPaid` refuses unless the
		// character paid a health cost within the stack's own window, which a
		// probe has not: it returned false twice here and the reading never
		// moved. What this case is about is whether the SWING GAP asks for the
		// stat, not how a Masochist earns momentum.
		System->GrantStack(
			ECataclysmStackKind::SanguineMomentum,
			UCataclysmStacks::WindowSecondsFor(ECataclysmStackKind::SanguineMomentum),
			UCataclysmStacks::CapFor(ECataclysmStackKind::SanguineMomentum));
		System->GrantStack(
			ECataclysmStackKind::SanguineMomentum,
			UCataclysmStacks::WindowSecondsFor(ECataclysmStackKind::SanguineMomentum),
			UCataclysmStacks::CapFor(ECataclysmStackKind::SanguineMomentum));

		const float Moving = UCataclysmBasicAttack::SecondsBetweenSwingsFor(System);

		Test.TestTrue(
			FString::Printf(TEXT("attack_speed is asked for, so momentum "
								 "shortens the gap between swings: %.3f "
								 "against %.3f"), Moving, Still),
			Moving < Still - 0.0001f);
	}

	/** A character that can hold Fervour, which the three rate probes need. */
	void GiveAFervourPool(FScopedFighter& Who)
	{
		Who.AbilitySystem->AddAttributeSetSubobject(
			NewObject<UCataclysmClassResourceAttributeSet>(Who.Actor));
		Who.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
			100.0f);
		Who.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);
	}

	/**
	 * `armor`, scaled by debuffs carried, asked by `DefenderStat` in
	 * `CataclysmDamageCalculation.cpp` when a blow is worked out.
	 *
	 * A REAL HIT, BECAUSE THE ASKER IS FILE-LOCAL. Nothing outside that file can
	 * call it, so the probe drives a blow and reads what reached health.
	 */
	void ProbeScaledArmour(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Attacker(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		Defender.AbilitySystem->SetNumericAttributeBase(
			Combat::GetArmorAttribute(), 800.0f);
		ScaledBy(Defender.Actor, TEXT("armor"), 200.0f,
				 ECataclysmStatScale::PerDebuffCarried, /*Base=*/800.0f);

		const float Before = Defender.Health();
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer());
		const float Clean = Before - Defender.Health();
		if (!Test.TestTrue(TEXT("the unshielded blow landed"), Clean > 0.0f))
		{
			return;
		}

		GiveTwoDebuffs(Defender.Actor);
		const float Middle = Defender.Health();
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer());
		const float Carrying = Middle - Defender.Health();

		Test.TestTrue(
			FString::Printf(TEXT("armor is asked for, so debuffs raise it and "
								 "less lands: %.2f against %.2f"),
							Carrying, Clean),
			Carrying < Clean - 0.001f);
	}

	/**
	 * `damage_reduction`, scaled by debuffs carried, asked by the same
	 * `DefenderStat` at a later step of the same blow.
	 *
	 * ITS OWN DEFENDER, NOT THE ARMOUR ONE. A single defender carrying both
	 * scaled lines would still take less when only one of the two reads worked,
	 * so each stat gets its own subject and its own assertion.
	 */
	void ProbeScaledDamageReduction(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Attacker(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		Defender.AbilitySystem->SetNumericAttributeBase(
			Combat::GetDamageReductionAttribute(), 10.0f);
		ScaledBy(Defender.Actor, TEXT("damage_reduction"), 100.0f,
				 ECataclysmStatScale::PerDebuffCarried, /*Base=*/10.0f);

		const float Before = Defender.Health();
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer());
		const float Clean = Before - Defender.Health();
		if (!Test.TestTrue(TEXT("the blow landed"), Clean > 0.0f))
		{
			return;
		}

		GiveTwoDebuffs(Defender.Actor);
		const float Middle = Defender.Health();
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer());
		const float Carrying = Middle - Defender.Health();

		Test.TestTrue(
			FString::Printf(TEXT("damage_reduction is asked for, so debuffs "
								 "raise it and less lands: %.2f against %.2f"),
							Carrying, Clean),
			Carrying < Clean - 0.001f);
	}

	/**
	 * `damage_taken`, scaled by debuffs carried, asked by `DefenderStat` in
	 * `UCataclysmDamageCalculation` on every blow the defender takes. Issue
	 * #1815: "You take 10%-20% increased damage for each second you have been
	 * in combat, up to 10 stacks" is the first scaled row on this stat.
	 *
	 * DEBUFFS AND NOT SECONDS IN COMBAT, because this probe measures the ask
	 * and not the reading, and debuffs are the reading the probes beside it
	 * already know how to move.
	 */
	void ProbeScaledDamageTaken(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Attacker(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		Defender.AbilitySystem->SetNumericAttributeBase(
			Combat::GetDamageTakenAttribute(), 100.0f);
		ScaledBy(Defender.Actor, TEXT("damage_taken"), 100.0f,
				 ECataclysmStatScale::PerDebuffCarried, /*Base=*/100.0f);

		const float Before = Defender.Health();
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer());
		const float Clean = Before - Defender.Health();
		if (!Test.TestTrue(TEXT("the blow landed"), Clean > 0.0f))
		{
			return;
		}

		GiveTwoDebuffs(Defender.Actor);
		const float Middle = Defender.Health();
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer());
		const float Carrying = Middle - Defender.Health();

		Test.TestTrue(
			FString::Printf(TEXT("damage_taken is asked for, so debuffs raise it "
								 "and more lands: %.2f against %.2f"),
							Carrying, Clean),
			Carrying > Clean + 0.001f);
	}

	/**
	 * `crit_chance`, scaled by debuffs carried, asked through `StatForSkill` at
	 * the critical strike site in `UCataclysmVitalAttributeSet` on every blow.
	 * Issue #1815: "Each unique debuff on an enemy increases your crit chance
	 * against them by 5%-10%" is the first scaled row on this stat.
	 *
	 * THE ROLL IS PINNED AT 30, set at the console's own priority and restored
	 * after, so a chance of 20 misses and one of 60 lands. The chance is 20 with
	 * no debuff and 60 with two, at 100% increased a debuff.
	 */
	void ProbeScaledCritChance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		IConsoleVariable* Roll =
			IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.CritRoll"));
		if (!Test.TestNotNull(TEXT("the critical strike roll can be pinned"), Roll))
		{
			return;
		}
		const float PreviousRoll = Roll->GetFloat();
		Roll->Set(30.0f, ECVF_SetByConsole);
		ON_SCOPE_EXIT { Roll->Set(PreviousRoll, ECVF_SetByConsole); };

		FScopedFighter Attacker(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		ScaledBy(Attacker.Actor, TEXT("crit_chance"), 100.0f,
				 ECataclysmStatScale::PerDebuffCarried, /*Base=*/20.0f);

		FCataclysmDamageResult Clean;
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer(),
										 FCataclysmHitDelivery(), &Clean);
		GiveTwoDebuffs(Attacker.Actor);
		FCataclysmDamageResult Carrying;
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer(),
										 FCataclysmHitDelivery(), &Carrying);

		if (!Test.TestTrue(TEXT("both blows landed"),
						   Clean.DealtToHealth > 0.0f && Carrying.DealtToHealth > 0.0f))
		{
			return;
		}
		Test.TestFalse(TEXT("at 20% the pinned roll of 30 is not a critical strike"),
					   Clean.bWasCritical);
		Test.TestTrue(TEXT("crit_chance is asked for, so two debuffs raise it to 60% "
						   "and the same roll is"),
					  Carrying.bWasCritical);
	}

	/**
	 * `max_health`, scaled by debuffs carried, asked by
	 * `UCataclysmAbilitySystemComponent::RefreshLiveMaximumHealth`, which each
	 * regeneration step calls for a character whose `max_health` line moves with
	 * its state. Issue #1815: "Each active minion reduces your maximum HP by
	 * 3%-6%" is the first scaled row on this stat.
	 *
	 * THE ATTRIBUTE IS WHAT MOVES, because every reader of maximum health reads
	 * the attribute; the refresh is what writes the scaled line onto it.
	 */
	void ProbeScaledMaximumHealth(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Character(World, /*AttackDamage=*/0.0f);
		Character.AbilitySystem->SetNumericAttributeBase(
			Vital::GetMaxHealthAttribute(), 1000.0f);
		ScaledBy(Character.Actor, TEXT("max_health"), 100.0f,
				 ECataclysmStatScale::PerDebuffCarried, /*Base=*/1000.0f);

		const auto MaximumOf = [&]()
		{
			return Character.AbilitySystem->GetNumericAttribute(
				Vital::GetMaxHealthAttribute());
		};

		UCataclysmRegeneration::ApplyStep(Character.Actor, 1.0f, 100.0f);
		const float Clean = MaximumOf();
		GiveTwoDebuffs(Character.Actor);
		UCataclysmRegeneration::ApplyStep(Character.Actor, 1.0f, 100.0f);
		const float Carrying = MaximumOf();

		Test.TestTrue(
			FString::Printf(TEXT("max_health is asked for, so two debuffs raise the "
								 "maximum: %.2f against %.2f"), Carrying, Clean),
			Carrying > Clean + 0.001f);
	}

	/**
	 * `health_regen`, scaled by debuffs carried, asked by `RateOf` inside
	 * `UCataclysmRegeneration::ApplyStep`.
	 *
	 * THE CHARACTER STARTS HURT, or a full pool would hide the gain behind its
	 * own maximum and both readings would be nothing.
	 */
	void ProbeScaledHealthRegen(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Hurt(World, /*AttackDamage=*/0.0f);
		Hurt.AbilitySystem->SetNumericAttributeBase(
			Vital::GetHealthRegenAttribute(), 10.0f);
		Hurt.AbilitySystem->SetNumericAttributeBase(
			Vital::GetHealthAttribute(), TargetHealthPool / 2.0f);
		ScaledBy(Hurt.Actor, TEXT("health_regen"), 100.0f,
				 ECataclysmStatScale::PerDebuffCarried, /*Base=*/10.0f);

		const float Before = Hurt.Health();
		UCataclysmRegeneration::ApplyStep(Hurt.Actor, 1.0f, 100.0f);
		const float Clean = Hurt.Health() - Before;
		if (!Test.TestTrue(TEXT("a hurt character regenerates something"),
						   Clean > 0.0f))
		{
			return;
		}

		GiveTwoDebuffs(Hurt.Actor);
		const float Middle = Hurt.Health();
		UCataclysmRegeneration::ApplyStep(Hurt.Actor, 1.0f, 100.0f);
		const float Carrying = Hurt.Health() - Middle;

		Test.TestTrue(
			FString::Printf(TEXT("health_regen is asked for, so debuffs raise "
								 "what a step restores: %.3f against %.3f"),
							Carrying, Clean),
			Carrying > Clean + 0.0001f);
	}

	/**
	 * `fervour_per_second`, scaled by debuffs carried, asked inside
	 * `UCataclysmFervour::GainPerSecondStep`.
	 */
	void ProbeScaledFervourPerSecond(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Holder(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Holder);
		ScaledBy(Holder.Actor, TEXT("fervour_per_second"), 1.0f,
				 ECataclysmStatScale::PerDebuffCarried, /*Base=*/1.0f);

		const float Clean =
			UCataclysmFervour::GainPerSecondStep(Holder.AbilitySystem, 1.0f);
		GiveTwoDebuffs(Holder.Actor);
		const float Carrying =
			UCataclysmFervour::GainPerSecondStep(Holder.AbilitySystem, 1.0f);

		Test.TestTrue(
			FString::Printf(TEXT("fervour_per_second is asked for, so debuffs "
								 "raise the step's gain: %.3f against %.3f"),
							Carrying, Clean),
			Carrying > Clean + 0.0001f);
	}

	/**
	 * `fervour_from_minions`, scaled by minions held, asked in the same step.
	 */
	void ProbeScaledFervourFromMinions(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Summoner);
		ScaledBy(Summoner.Actor, TEXT("fervour_from_minions"), 1.0f,
				 ECataclysmStatScale::PerMinionHeld, /*Base=*/1.0f);

		const float Alone =
			UCataclysmFervour::GainPerSecondStep(Summoner.AbilitySystem, 1.0f);
		ACataclysmMinion* Imp = SummonImp(Test, World, Summoner.Actor);
		if (!Imp)
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
		const float Holding =
			UCataclysmFervour::GainPerSecondStep(Summoner.AbilitySystem, 1.0f);

		Test.TestTrue(
			FString::Printf(TEXT("fervour_from_minions is asked for, so a "
								 "minion raises the step's gain: %.3f against "
								 "%.3f"), Holding, Alone),
			Holding > Alone + 0.0001f);
	}

	/**
	 * `fervour_per_enemy_in_reach`, scaled by enemies in reach, asked in the
	 * same step.
	 *
	 * THE CREATURE STANDS WHERE THE CHARACTER DOES, because a bare actor has no
	 * root component and cannot be moved off the origin; nothing here depends on
	 * the distance beyond its being inside reach.
	 */
	void ProbeScaledFervourPerEnemyInReach(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		// A REAL CHARACTER HOLDS THE LINE, NOT A BARE ACTOR. The walk that counts
		// nearby enemies measures from the avatar and refuses anything that is
		// not an `ACataclysmCharacterBase`, so a bare actor counts nobody however
		// many creatures stand on it. That is why this probe alone builds its
		// subject as a character.
		ACataclysmEnemyCharacter* Holder =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector::ZeroVector,
														FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("a character to hold the line"), Holder))
		{
			return;
		}
		Holder->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		ON_SCOPE_EXIT { if (IsValid(Holder)) { Holder->Destroy(); } };

		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(
				Holder->GetAbilitySystemComponent());
		if (!Test.TestNotNull(TEXT("with an ability system"), System))
		{
			return;
		}
		System->AddAttributeSetSubobject(
			NewObject<UCataclysmClassResourceAttributeSet>(Holder));
		System->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
			100.0f);
		System->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);

		// FIVE METRES, WHICH IS A REACH THE SHIPPED ROWS STATE. A modifier with
		// no reach is skipped by the walk entirely.
		ScaledBy(Holder, TEXT("fervour_per_enemy_in_reach"), 1.0f,
				 ECataclysmStatScale::PerEnemyInReach, /*Base=*/1.0f,
				 /*ReachMetres=*/5.0f);

		const float Alone = UCataclysmFervour::GainPerSecondStep(System, 1.0f);

		ACataclysmEnemyCharacter* Creature =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(1 * M, 0, 0),
														FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("a hostile creature to stand near"), Creature))
		{
			return;
		}
		Creature->SetGenericTeamId(
			UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		ON_SCOPE_EXIT { if (IsValid(Creature)) { Creature->Destroy(); } };

		const float Crowded = UCataclysmFervour::GainPerSecondStep(System, 1.0f);

		Test.TestTrue(
			FString::Printf(TEXT("fervour_per_enemy_in_reach is asked for, so "
								 "an enemy near raises the step's gain: %.3f "
								 "against %.3f"), Crowded, Alone),
			Crowded > Alone + 0.0001f);
	}

	/**
	 * Every stat the shipped data scales, and the probe that proves the engine
	 * asks for it.
	 *
	 * THE PYTHON SIDE READS THIS BLOCK. `tools/tests/` parses the literals here
	 * and requires them to equal `STATS_WITH_AN_ASKER` in
	 * `tools/generate_datatables.py`, so a stat added to one and not the other
	 * fails. The parse is anchored on this table's opening line and raises if its
	 * shape changes, rather than silently reading nothing.
	 */
	/**
	 * `mana_regen`, scaled by maximum mana, asked by the same `RateOf` inside
	 * `UCataclysmRegeneration::ApplyStep` that the health rate uses.
	 *
	 * IT ARRIVED WITH THE ENCHANTMENT ROWS OF 2026-09-18 and is the twelfth
	 * stat the shipped data scales. This test found it by name on the first run
	 * after that merge, which is what it is for.
	 *
	 * THE POOL STARTS HALF EMPTY, or a full one would hide the gain behind its
	 * own maximum and both readings would be nothing.
	 */
	void ProbeScaledManaRegen(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Caster(World, /*AttackDamage=*/0.0f);
		Caster.AbilitySystem->SetNumericAttributeBase(
			Vital::GetManaRegenAttribute(), 10.0f);
		Caster.AbilitySystem->SetNumericAttributeBase(
			Vital::GetMaxManaAttribute(), 200.0f);
		Caster.AbilitySystem->SetNumericAttributeBase(
			Vital::GetManaAttribute(), 100.0f);
		ScaledBy(Caster.Actor, TEXT("mana_regen"), 1.0f,
				 ECataclysmStatScale::PerPointOfMaximumMana, /*Base=*/10.0f);

		const auto ManaOf = [&Caster]()
		{
			return Caster.AbilitySystem->GetNumericAttribute(
				Vital::GetManaAttribute());
		};

		const float Before = ManaOf();
		UCataclysmRegeneration::ApplyStep(Caster.Actor, 1.0f, 100.0f);
		const float Restored = ManaOf() - Before;

		// THE SCALE IS ALREADY IN THE FIRST READING, because maximum mana is a
		// standing figure rather than something a probe turns on. So this one
		// compares against the SAME step with the scaled line taken away, which
		// is the only way round for a reading no probe can set to nothing.
		Caster.AbilitySystem->SetNumericAttributeBase(
			Vital::GetManaAttribute(), Before);
		Remove(Caster.Actor, TEXT("mana_regen"));
		const float Middle = ManaOf();
		UCataclysmRegeneration::ApplyStep(Caster.Actor, 1.0f, 100.0f);
		const float Unscaled = ManaOf() - Middle;

		Test.TestTrue(
			FString::Printf(TEXT("mana_regen is asked for, so a line scaled by "
								 "maximum mana restores more than none: %.3f "
								 "against %.3f"), Restored, Unscaled),
			Restored > Unscaled + 0.0001f);
	}

	/**
	 * `non_critical_damage` is read beside the critical multiplier in
	 * CataclysmVitalAttributeSet.cpp and applied by
	 * `UCataclysmDamageCalculation::Resolve` when the roll fails. Issue #1686.
	 *
	 * TWO ATTACKERS, the roll pinned so neither critically strikes, one carrying
	 * the stat at its base of 100 with 50% less on it. Its blow must be half.
	 */
	void ProbeNonCriticalDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		IConsoleVariable* Roll =
			IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.CritRoll"));
		if (!Test.TestNotNull(TEXT("the critical strike roll can be pinned"), Roll))
		{
			return;
		}
		const float PreviousRoll = Roll->GetFloat();
		Roll->Set(100.0f, ECVF_SetByConsole);
		ON_SCOPE_EXIT { Roll->Set(PreviousRoll, ECVF_SetByConsole); };

		FScopedFighter Plain(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Carrying(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);

		FCataclysmStatModifier Half;
		Half.Bucket = ECataclysmStatBucket::More;
		Half.Source = ECataclysmModifierSource::Enchantment;
		Half.Value = -50.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line =
			Inputs.FindOrAdd(FName(UCataclysmDamageCalculation::NonCriticalDamageStat));
		Line.Base = UCataclysmDamageCalculation::NormalNonCriticalDamage;
		Line.Modifiers = {Half};
		Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(Carrying.Actor))
			->SetStatInputs(MoveTemp(Inputs));

		FCataclysmDamageResult Clean;
		UCataclysmSkillEffects::ApplyHit(Plain.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer(),
										 FCataclysmHitDelivery(), &Clean);
		FCataclysmDamageResult Cut;
		UCataclysmSkillEffects::ApplyHit(Carrying.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer(),
										 FCataclysmHitDelivery(), &Cut);

		if (!Test.TestTrue(TEXT("both blows landed and neither critically struck"),
				Clean.DealtToHealth > 0.0f && !Clean.bWasCritical && !Cut.bWasCritical))
		{
			return;
		}
		Test.TestEqual(TEXT("the carrying attacker's non-critical blow is half"),
			Cut.DealtToHealth, Clean.DealtToHealth * 0.5f, 0.01f);
	}

	/**
	 * `projectile_later_hit_damage` is read by `ACataclysmProjectile::HitOne` for
	 * every landed contact after the first. Issue #1686.
	 *
	 * TWO CASTERS each fire a piercing shot through two enemies, the roll pinned
	 * so nothing critically strikes; one carries the stat at its base of 100 with
	 * 50% less on it. Its second contact must be half the plain one's.
	 */
	void ProbeProjectileLaterHitDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		const auto SecondContact = [&](bool bCarries, float Y)
		{
			FScopedSwinger Caster(World, FVector(0, Y, 0));
			FScopedSwinger Near(World, FVector(2 * M, Y, 0));
			FScopedSwinger Far(World, FVector(4 * M, Y, 0));
			if (bCarries)
			{
				FCataclysmStatModifier Half;
				Half.Bucket = ECataclysmStatBucket::More;
				Half.Source = ECataclysmModifierSource::Enchantment;
				Half.Value = -50.0f;
				TMap<FName, FCataclysmStatInputs> Inputs;
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(
					FName(UCataclysmDamageCalculation::ProjectileLaterHitDamageStat));
				Line.Base = UCataclysmDamageCalculation::NormalProjectileLaterHitDamage;
				Line.Modifiers = {Half};
				Caster.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
			}

			ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(
				Caster.Actor, FVector(0, Y, 0), FVector(6 * M, Y, 0),
				/*InRadiusCm=*/100.0f, /*InSpeed=*/2000.0f, /*InPierce=*/99,
				/*bInReturns=*/false, /*InDamagePercent=*/100.0f,
				FGameplayTagContainer(), /*bInBurns=*/false);
			if (!Shot)
			{
				return -1.0f;
			}
			const float Before = Far.Get(Vital::GetHealthAttribute());
			for (int32 Steps = 0; Steps < 200 && !Shot->bFinished; ++Steps)
			{
				Shot->Step(1.0f / 60.0f);
			}
			const float Taken = Before - Far.Get(Vital::GetHealthAttribute());
			Shot->Destroy();
			return Taken;
		};

		const float Plain = SecondContact(false, 0.0f);
		const float Cut = SecondContact(true, 50 * M);
		if (!Test.TestTrue(TEXT("both second contacts landed"), Plain > 0.0f && Cut > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("the carrying caster's second contact is half"),
			Cut, Plain * 0.5f, 0.01f);
	}

	/**
	 * `zone_first_sweep_damage` is read by
	 * `UCataclysmSkillTemplate::LeaveGroundAlong` where a zone is priced, and
	 * handed to the zone as its first sweep's figure. Issue #1686.
	 *
	 * TWO CASTERS, each in its own world, blink and leave ground; one carries
	 * the stat at its base of 100 with 50% less on it. Its zone's first sweep
	 * must be half a tick, where the plain caster's is a whole one.
	 */
	void ProbeZoneFirstSweepDamage(FAutomationTestBase& Test)
	{
		const auto FirstSweepShare = [&Test](bool bCarries) -> float
		{
			UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!World)
			{
				return -1.0f;
			}
			ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

			FScopedSwinger Caster(World, FVector::ZeroVector);
			if (bCarries)
			{
				FCataclysmStatModifier Half;
				Half.Bucket = ECataclysmStatBucket::More;
				Half.Source = ECataclysmModifierSource::Enchantment;
				Half.Value = -50.0f;
				TMap<FName, FCataclysmStatInputs> Inputs;
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(
					FName(UCataclysmDamageCalculation::ZoneFirstSweepDamageStat));
				Line.Base = UCataclysmDamageCalculation::NormalZoneFirstSweepDamage;
				Line.Modifiers = {Half};
				Caster.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
			}

			const FGameplayAbilitySpecHandle Handle =
				Caster.AbilitySystem->GiveAbilityInSlot(
					UCataclysmMovementSkill::StaticClass(),
					ECataclysmAbilitySlot::Movement, /*Level=*/100, Caster.Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid()
				? Caster.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmMovementSkill* Slip = Spec
				? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (!Slip)
			{
				return -1.0f;
			}
			Slip->SkillName = TEXT("A blink leaving ground");
			Slip->Params = UCataclysmSkillShapes::ParseParams(
				TEXT("Mode=Blink; Range=8; Radius=3.5; GroundRadius=3.5; "
					 "GroundDuration=6; GroundPercent=16.7"));
			Slip->SkillTags = UCataclysmSkillShapes::TagsFromCell(
				TEXT("Item.Weapon.Wand, Element.Demonic, Type.AOE.Persistent"));
			if (!Caster.AbilitySystem->TryActivateAbility(Handle))
			{
				return -1.0f;
			}

			for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
			{
				if (It->DamagePerTick > 0.0f)
				{
					return It->FirstSweepDamage / It->DamagePerTick;
				}
			}
			return -1.0f;
		};

		const float Plain = FirstSweepShare(false);
		const float Cut = FirstSweepShare(true);
		if (!Test.TestTrue(TEXT("both casters left ground that deals something"),
						   Plain > 0.0f && Cut > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("the plain caster's first sweep is a whole tick"), Plain, 1.0f, 0.001f);
		Test.TestEqual(TEXT("and the carrying caster's is half of one"), Cut, 0.5f, 0.001f);
	}

	/**
	 * What one blink that leaves ground gave, for the four stats a persistent area reads. Ruled 2026-10-06.
	 *
	 * A CASTER AT THE ORIGIN WITH AN ENEMY 2 M TO EACH SIDE blinks 8 m. A blink leaves ground where it began and
	 * where it arrived, so two zones; the one where it began covers both enemies, and is swept once here.
	 */
	struct FZoneReading
	{
		bool bMade = false;
		int32 LiveZones = 0;
		float LastsSeconds = -1.0f;
		float TakenByOneEnemy = -1.0f;
		bool bEnemyIsSlowed = false;
		float SlowStatedOnTheEnemy = -1.0f;
		float CreatureSpeedBefore = -1.0f;
		float CreatureSpeedAfter = -1.0f;
		float TakenByTheCreature = -1.0f;
		bool bCreatureCarriesTheSlow = false;
		int32 FoundByTheSweep = -1;
		FName ZonesOwnAilment;
		bool bBurningAfterTheSweep = false;
		int32 BurnsOnTheEnemyAfterTwoSweeps = -1;
		bool bStaggeredByTheFirstSweep = false;
		bool bStaggeredAgainWhileStaying = false;
		bool bStaggeredOnComingBack = false;
		int32 LiveZonesAfterASecondBlink = 0;
	};

	FZoneReading ReadABlinksZones(TFunctionRef<void(TMap<FName, FCataclysmStatInputs>&)> Carry,
								  bool bWithACreature = false, const TCHAR* Element = TEXT("Element.Demonic"))
	{
		FZoneReading Read;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Read;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		// NO CRITICAL STRIKES, so two sweeps can be compared. Pinned here by hand: `FPinnedRoll` is declared further down.
		IConsoleVariable* CritRoll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.CritRoll"));
		const float CritRollWas = CritRoll ? CritRoll->GetFloat() : -1.0f;
		if (CritRoll)
		{
			CritRoll->Set(100.0f, ECVF_SetByConsole);
		}
		ON_SCOPE_EXIT
		{
			if (CritRoll)
			{
				CritRoll->Set(CritRollWas, ECVF_SetByConsole);
			}
		};

		FScopedSwinger Caster(World, FVector::ZeroVector);
		FScopedSwinger Left(World, FVector(0.0f, 200.0f, 0.0f));
		FScopedSwinger Right(World, FVector(0.0f, -200.0f, 0.0f));
		// AND A REAL CREATURE 1.5 M BEHIND THE CASTER, when the caller reads a speed: only a creature has one. It is
		// a third body inside the zone, so the probe that counts enemies does not ask for it.
		ACataclysmEnemyCharacter* Creature = bWithACreature
			? World->SpawnActor<ACataclysmEnemyCharacter>(FVector(-150.0f, 0.0f, 0.0f), FRotator::ZeroRotator)
			: nullptr;
		if (Creature)
		{
			// ON THE MONSTERS' SIDE AND WITH HEALTH, as `SpawnEnemy` in CataclysmApplyStatusTests.cpp and
			// `SpawnEnemyAt` in CataclysmBasicAttackTests.cpp make one. The first version of this probe did neither,
			// and a creature spawned with no health set is counted dead, so no sweep found it.
			Creature->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Creature->SetHealth(1000.0f);
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		Carry(Inputs);
		if (Inputs.Num() > 0)
		{
			Caster.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		const auto Blink = [&Caster, Element](ECataclysmAbilitySlot Slot) -> bool
		{
			const FGameplayAbilitySpecHandle Handle = Caster.AbilitySystem->GiveAbilityInSlot(
				UCataclysmMovementSkill::StaticClass(), Slot, /*Level=*/100, Caster.Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid()
				? Caster.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmMovementSkill* Slip = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (!Slip)
			{
				return false;
			}
			Slip->SkillName = TEXT("A blink leaving ground");
			Slip->Params = UCataclysmSkillShapes::ParseParams(
				TEXT("Mode=Blink; Range=8; Radius=3.5; GroundRadius=3.5; GroundDuration=6; GroundPercent=16.7"));
			Slip->SkillTags = UCataclysmSkillShapes::TagsFromCell(
				*FString::Printf(TEXT("Item.Weapon.Wand, %s, Type.AOE.Persistent"), Element));
			return Caster.AbilitySystem->TryActivateAbility(Handle);
		};
		const auto LiveZones = [World, &Caster](ACataclysmGroundZone** OutAtTheOrigin = nullptr) -> int32
		{
			int32 Count = 0;
			for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
			{
				if (IsValid(*It) && It->GetOwner() == Caster.Actor && It->DamagePerTick > 0.0f)
				{
					++Count;
					if (OutAtTheOrigin && It->GetActorLocation().Size2D() < 100.0f)
					{
						*OutAtTheOrigin = *It;
					}
				}
			}
			return Count;
		};

		if (!Blink(ECataclysmAbilitySlot::Movement))
		{
			return Read;
		}
		Read.bMade = true;
		ACataclysmGroundZone* AtTheOrigin = nullptr;
		Read.LiveZones = LiveZones(&AtTheOrigin);
		if (AtTheOrigin)
		{
			Read.LastsSeconds = AtTheOrigin->GetLifeSpan();
			const UAbilitySystemComponent* LeftSystem = UCataclysmTargeting::AbilitySystemOf(Left.Actor);
			const float Before = LeftSystem->GetNumericAttribute(Vital::GetHealthAttribute());
			const UAbilitySystemComponent* CreatureSystem =
				Creature ? UCataclysmTargeting::AbilitySystemOf(Creature) : nullptr;
			const float CreatureHealthBefore =
				CreatureSystem ? CreatureSystem->GetNumericAttribute(Vital::GetHealthAttribute()) : 0.0f;
			if (Creature)
			{
				Read.CreatureSpeedBefore = Creature->CrippleMultiplier();
			}
			AtTheOrigin->Sweep();
			Read.FoundByTheSweep = AtTheOrigin->LastSweepCount;
			if (Creature)
			{
				Read.CreatureSpeedAfter = Creature->CrippleMultiplier();
			}
			if (CreatureSystem)
			{
				// WHETHER THE SWEEP REACHED THE CREATURE AT ALL, so a speed that did not change names its cause.
				Read.TakenByTheCreature =
					CreatureHealthBefore - CreatureSystem->GetNumericAttribute(Vital::GetHealthAttribute());
				Read.bCreatureCarriesTheSlow = CreatureSystem->HasMatchingGameplayTag(UCataclysmDebuffs::CrippleTag());
			}
			Read.TakenByOneEnemy = Before - LeftSystem->GetNumericAttribute(Vital::GetHealthAttribute());
			Read.bEnemyIsSlowed = LeftSystem->HasMatchingGameplayTag(UCataclysmDebuffs::CrippleTag());
			Read.SlowStatedOnTheEnemy =
				UCataclysmSkillEffects::StatedStrengthOn(Left.Actor, UCataclysmDebuffs::CrippleTag());

			// THE ZONE'S OWN AILMENT, AND THE STAGGER ON ENTRY. Ruled 2026-10-06. The stagger is taken off by hand
			// between sweeps, since nothing here moves time: an enemy that stays is not staggered again, and one that
			// leaves for a sweep and comes back is.
			Read.ZonesOwnAilment = AtTheOrigin->OwnAilment;
			Read.bBurningAfterTheSweep = UCataclysmSkillEffects::HasTag(Left.Actor, UCataclysmSkillEffects::BurnTag());
			const FGameplayTag Staggered = UCataclysmSkillEffects::StaggeredTag();
			UAbilitySystemComponent* LeftMutable = UCataclysmTargeting::AbilitySystemOf(Left.Actor);
			const auto ClearTheStagger = [LeftMutable, &Staggered]()
			{
				LeftMutable->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(Staggered));
			};
			Read.bStaggeredByTheFirstSweep = UCataclysmSkillEffects::IsStaggered(Left.Actor);
			ClearTheStagger();
			AtTheOrigin->Sweep();
			Read.bStaggeredAgainWhileStaying = UCataclysmSkillEffects::IsStaggered(Left.Actor);
			// AND HOW MANY BURNS THE ENEMY CARRIES AFTER TWO SWEEPS: the tag is held once for each running burn.
			Read.BurnsOnTheEnemyAfterTwoSweeps = LeftMutable->GetTagCount(UCataclysmSkillEffects::BurnTag());
			ClearTheStagger();
			const FVector Stood = Left.Actor->GetActorLocation();
			Left.Actor->SetActorLocation(Stood + FVector(0.0f, 5000.0f, 0.0f));
			AtTheOrigin->Sweep();
			Left.Actor->SetActorLocation(Stood);
			AtTheOrigin->Sweep();
			Read.bStaggeredOnComingBack = UCataclysmSkillEffects::IsStaggered(Left.Actor);
		}
		Read.LiveZonesAfterASecondBlink = Blink(ECataclysmAbilitySlot::Special) ? LiveZones() : -1;
		return Read;
	}

	/** One flat line of one of the zone stats, on a base of nothing. */
	void CarryFlat(TMap<FName, FCataclysmStatInputs>& Inputs, const TCHAR* Stat, float Value)
	{
		Inputs.FindOrAdd(FName(Stat)).Base = Value;
	}

	/**
	 * `persistent_area_duration` is read by `UCataclysmSkillTemplate::LeaveGroundAlong` (and `LeaveTerrainAlong`)
	 * where the area is left. A caster carrying it at its base of 100 with 50% less leaves a zone that lasts half
	 * as long as a plain caster's.
	 */
	void ProbePersistentAreaDuration(FAutomationTestBase& Test)
	{
		const FZoneReading Plain = ReadABlinksZones([](TMap<FName, FCataclysmStatInputs>&) {});
		const FZoneReading Cut = ReadABlinksZones([](TMap<FName, FCataclysmStatInputs>& Inputs)
		{
			FCataclysmStatModifier Half;
			Half.Bucket = ECataclysmStatBucket::More;
			Half.Source = ECataclysmModifierSource::Enchantment;
			Half.Value = -50.0f;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmDamageCalculation::PersistentAreaDurationStat));
			Line.Base = UCataclysmDamageCalculation::NormalPersistentAreaDuration;
			Line.Modifiers = {Half};
		});
		if (!Test.TestTrue(TEXT("both casters left a zone that lasts"), Plain.LastsSeconds > 0.0f && Cut.LastsSeconds > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("the plain caster's zone lasts its stated 6 seconds"), Plain.LastsSeconds, 6.0f, 0.01f);
		Test.TestEqual(TEXT("and the carrying caster's lasts half of that"), Cut.LastsSeconds, 3.0f, 0.01f);
	}

	/**
	 * `zone_damage_per_enemy_inside` is read where the zone is priced and applied by `ACataclysmGroundZone::Sweep`.
	 * With two enemies inside, a zone whose owner carries 20 of it deals each of them 1.4 times a plain zone's sweep.
	 */
	void ProbeZoneDamagePerEnemyInside(FAutomationTestBase& Test)
	{
		const FZoneReading Plain = ReadABlinksZones([](TMap<FName, FCataclysmStatInputs>&) {});
		const FZoneReading More = ReadABlinksZones([](TMap<FName, FCataclysmStatInputs>& Inputs)
		{
			CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneDamagePerEnemyInsideStat, 20.0f);
		});
		if (!Test.TestTrue(TEXT("both zones' sweeps hurt the enemy"), Plain.TakenByOneEnemy > 0.0f && More.TakenByOneEnemy > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("with two enemies inside, 20 per enemy makes a sweep 1.4 times a plain one"),
			More.TakenByOneEnemy / Plain.TakenByOneEnemy, 1.4f, 0.01f);
	}

	/**
	 * `zone_slow_percent` is read where the zone is left and laid by `ACataclysmGroundZone::Sweep` as the Cripple
	 * debuff. An enemy swept by a carrying caster's zone is slowed; one swept by a plain caster's is not.
	 *
	 * AT THE SIZE THE STAT STATES, AND 20 IS USED BECAUSE THE CRIPPLE ROW'S OWN FIGURE IS 30. The first version of
	 * this probe gave the stat 30 and asked only for the tag, and so passed against a slow that dropped its size.
	 * A cripple that states nothing reads -1 and slows by the row's 30; one stating 20 slows by 20, which is a
	 * speed of 0.8.
	 */
	void ProbeZoneSlowPercent(FAutomationTestBase& Test)
	{
		const FZoneReading Plain = ReadABlinksZones([](TMap<FName, FCataclysmStatInputs>&) {}, /*bWithACreature=*/true);
		const FZoneReading Slowing = ReadABlinksZones([](TMap<FName, FCataclysmStatInputs>& Inputs)
		{
			CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneSlowPercentStat, 20.0f);
		}, /*bWithACreature=*/true);
		if (!Test.TestTrue(TEXT("both zones' sweeps reached the enemy"),
						   Plain.TakenByOneEnemy > 0.0f && Slowing.TakenByOneEnemy > 0.0f))
		{
			return;
		}
		Test.TestFalse(TEXT("a plain zone slows nobody"), Plain.bEnemyIsSlowed);
		Test.TestTrue(TEXT("and a carrying caster's zone slows the enemy inside"), Slowing.bEnemyIsSlowed);
		Test.TestEqual(TEXT("by the 20 per cent the stat states, and not the Cripple row's 30"),
			Slowing.SlowStatedOnTheEnemy, 20.0f, 0.01f);

		// AND THE RESULT, NOT ONLY THE STATEMENT: a real creature's own speed multiplier, which is what its walk and
		// its attacks are multiplied by. A stated strength nothing read would pass the line above.
		if (!Test.TestEqual(TEXT("a creature in either zone is at its whole speed before the sweep"),
							Plain.CreatureSpeedBefore + Slowing.CreatureSpeedBefore, 2.0f, 0.001f))
		{
			return;
		}
		// THE SWEEP HAS TO HAVE REACHED THE CREATURE, or the speeds below say nothing about a slow.
		if (!Test.TestEqual(TEXT("set-up: each sweep found three bodies, the two plain ones and the creature"),
							Plain.FoundByTheSweep + Slowing.FoundByTheSweep, 6)
			|| !Test.TestTrue(TEXT("set-up: each sweep hurt the creature"),
							  Plain.TakenByTheCreature > 0.0f && Slowing.TakenByTheCreature > 0.0f))
		{
			return;
		}
		Test.TestTrue(TEXT("the creature swept by the carrying caster's zone carries the Cripple tag"),
			Slowing.bCreatureCarriesTheSlow);
		Test.TestEqual(TEXT("a plain zone's sweep leaves the creature at its whole speed"),
			Plain.CreatureSpeedAfter, 1.0f, 0.001f);
		Test.TestEqual(TEXT("and a carrying caster's zone leaves it at 0.8 of its speed"),
			Slowing.CreatureSpeedAfter, 0.8f, 0.001f);
	}

	/**
	 * `zone_staggers_on_entry` is read where the zone is left and acted on by `ACataclysmGroundZone::Sweep`. An enemy
	 * standing in a carrying caster's zone is staggered by the first sweep, not again while it stays, and again when
	 * it has left for a sweep and come back. A plain zone staggers nobody.
	 */
	void ProbeZoneStaggersOnEntry(FAutomationTestBase& Test)
	{
		const FZoneReading Plain = ReadABlinksZones([](TMap<FName, FCataclysmStatInputs>&) {});
		const FZoneReading Staggering = ReadABlinksZones([](TMap<FName, FCataclysmStatInputs>& Inputs)
		{
			CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneStaggersOnEntryStat, 1.0f);
		});
		if (!Test.TestTrue(TEXT("both zones' sweeps reached the enemy"),
						   Plain.TakenByOneEnemy > 0.0f && Staggering.TakenByOneEnemy > 0.0f))
		{
			return;
		}
		Test.TestFalse(TEXT("a plain zone staggers nobody"),
			Plain.bStaggeredByTheFirstSweep || Plain.bStaggeredOnComingBack);
		if (!Test.TestTrue(TEXT("a carrying caster's zone staggers the enemy its first sweep finds"),
						   Staggering.bStaggeredByTheFirstSweep))
		{
			return;
		}
		Test.TestFalse(TEXT("and not again while it stays inside"), Staggering.bStaggeredAgainWhileStaying);
		Test.TestTrue(TEXT("and again when it has left for a sweep and come back"), Staggering.bStaggeredOnComingBack);
	}

	/**
	 * `zone_applies_own_ailment` is read where the zone is left, and the zone then lays the ailment of its skill's
	 * damage type each sweep. A Demonic skill's zone burns. A zone of a type with no ailment of its own lays none.
	 */
	void ProbeZoneAppliesOwnAilment(FAutomationTestBase& Test)
	{
		// THE ONE PLACE THE MAPPING IS STATED.
		Test.TestEqual(TEXT("Demonic's ailment is Burn"), UCataclysmAilments::AilmentOfDamageType(FName(TEXT("Demonic"))),
			FName(TEXT("Burn")));
		Test.TestEqual(TEXT("War's ailment is Bleed"), UCataclysmAilments::AilmentOfDamageType(FName(TEXT("War"))),
			FName(TEXT("Bleed")));
		Test.TestTrue(TEXT("no other type has one"),
			UCataclysmAilments::AilmentOfDamageType(FName(TEXT("Chaos"))).IsNone()
				&& UCataclysmAilments::AilmentOfDamageType(NAME_None).IsNone());

		const auto Carrying = [](TMap<FName, FCataclysmStatInputs>& Inputs)
		{
			CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneAppliesOwnAilmentStat, 1.0f);
		};
		const FZoneReading Plain = ReadABlinksZones([](TMap<FName, FCataclysmStatInputs>&) {});
		const FZoneReading Demonic = ReadABlinksZones(Carrying);
		const FZoneReading Chaos = ReadABlinksZones(Carrying, /*bWithACreature=*/false, TEXT("Element.Chaos"));
		if (!Test.TestTrue(TEXT("all three zones' sweeps reached the enemy"),
						   Plain.TakenByOneEnemy > 0.0f && Demonic.TakenByOneEnemy > 0.0f && Chaos.TakenByOneEnemy > 0.0f))
		{
			return;
		}
		Test.TestFalse(TEXT("a plain Demonic zone's sweep sets nobody alight"), Plain.bBurningAfterTheSweep);
		Test.TestEqual(TEXT("a carrying caster's Demonic zone holds Burn"), Demonic.ZonesOwnAilment, FName(TEXT("Burn")));
		Test.TestTrue(TEXT("and its sweep sets the enemy alight"), Demonic.bBurningAfterTheSweep);
		Test.TestEqual(TEXT("and a second sweep leaves it carrying one burn, not two"),
			Demonic.BurnsOnTheEnemyAfterTwoSweeps, 1);
		Test.TestTrue(TEXT("a carrying caster's Chaos zone holds no ailment"), Chaos.ZonesOwnAilment.IsNone());
		Test.TestFalse(TEXT("and its sweep sets nobody alight"), Chaos.bBurningAfterTheSweep);
	}

	/**
	 * `only_one_persistent_area` is read where an area is left. A blink leaves two zones; a caster carrying the
	 * flag is left with one after it, and with one after a second blink.
	 */
	void ProbeOnlyOnePersistentArea(FAutomationTestBase& Test)
	{
		const FZoneReading Plain = ReadABlinksZones([](TMap<FName, FCataclysmStatInputs>&) {});
		const FZoneReading OnlyOne = ReadABlinksZones([](TMap<FName, FCataclysmStatInputs>& Inputs)
		{
			CarryFlat(Inputs, UCataclysmDamageCalculation::OnlyOnePersistentAreaStat, 1.0f);
		});
		if (!Test.TestTrue(TEXT("both casters blinked"), Plain.bMade && OnlyOne.bMade))
		{
			return;
		}
		Test.TestEqual(TEXT("a plain caster's blink leaves two zones"), Plain.LiveZones, 2);
		// THREE, NOT FOUR, SINCE GROUND OF ONE SKILL MERGES (ruled 2026-12-06): the second blink begins where the first
		// arrived, so its start patch merges into the first blink's arrival patch and grows it.
		Test.TestEqual(TEXT("and three after a second blink, which merges a patch into the first's"),
			Plain.LiveZonesAfterASecondBlink, 3);
		Test.TestEqual(TEXT("a carrying caster is left with one"), OnlyOne.LiveZones, 1);
		Test.TestEqual(TEXT("and with one after a second blink"), OnlyOne.LiveZonesAfterASecondBlink, 1);
	}

	/** One zone a use of a skill left its user: where, how wide, for how long, what a sweep deals and as what type. */
	struct FLeftZone
	{
		FVector At = FVector::ZeroVector;
		float RadiusCm = 0.0f;
		float LastsSeconds = 0.0f;
		float PerSweep = 0.0f;
		FName DamageType;
		float FollowsAtPercent = 0.0f;
	};

	/**
	 * The zones one use of one skill left its user, nearest the origin first. For the two stats by which a row
	 * gives a zone to a skill that states no ground. Ruled 2026-10-06.
	 *
	 * A USER AT THE ORIGIN AND ONE ENEMY 6 M TO ITS SIDE. The enemy is what a curse is laid on. It is outside
	 * every radius the callers state, so nothing else here strikes it.
	 *
	 * `bOutUsed` SAYS THE SKILL RAN, because an empty answer is also what a skill that left nothing gives.
	 */
	TArray<FLeftZone> ZonesLeftByOneUse(TSubclassOf<UCataclysmSkillTemplate> Class, const TCHAR* ParamsCell,
										const TCHAR* TagsCell,
										TFunctionRef<void(TMap<FName, FCataclysmStatInputs>&)> Carry, bool& bOutUsed)
	{
		TArray<FLeftZone> Left;
		bOutUsed = false;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Left;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger User(World, FVector::ZeroVector);
		FScopedSwinger Enemy(World, FVector(0.0f, 600.0f, 0.0f));
		TMap<FName, FCataclysmStatInputs> Inputs;
		Carry(Inputs);
		if (Inputs.Num() > 0)
		{
			User.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		const FGameplayAbilitySpecHandle Handle = User.AbilitySystem->GiveAbilityInSlot(
			Class, ECataclysmAbilitySlot::Movement, /*Level=*/100, User.Actor);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? User.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSkillTemplate* Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Skill)
		{
			return Left;
		}
		Skill->SkillName = TEXT("A skill a row may give a zone");
		Skill->Params = UCataclysmSkillShapes::ParseParams(ParamsCell);
		Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TagsCell);
		bOutUsed = User.AbilitySystem->TryActivateAbility(Handle);

		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == User.Actor)
			{
				FLeftZone One;
				One.At = It->GetActorLocation();
				One.RadiusCm = It->RadiusCm;
				One.LastsSeconds = It->GetLifeSpan();
				One.PerSweep = It->DamagePerTick;
				One.DamageType = It->DamageType;
				One.FollowsAtPercent = It->FollowsItsOwnerAtPercent;
				Left.Add(One);
			}
		}
		Left.Sort([](const FLeftZone& A, const FLeftZone& B) { return A.At.SizeSquared2D() < B.At.SizeSquared2D(); });
		return Left;
	}

	/**
	 * `zone_at_start_and_end_seconds` is read by a Movement skill, where it began and where it arrived. A blink
	 * that states no ground leaves none; the same blink by a caster carrying 4 leaves two zones lasting 4 seconds.
	 */
	void ProbeZoneAtStartAndEndSeconds(FAutomationTestBase& Test)
	{
		const TCHAR* Blink = TEXT("Mode=Blink; Range=8; Radius=3.5");
		const TCHAR* Tags = TEXT("Item.Weapon.Wand, Element.Demonic, Slot.Movement");
		bool bPlainUsed = false;
		bool bCarryingUsed = false;
		const TArray<FLeftZone> Plain = ZonesLeftByOneUse(UCataclysmMovementSkill::StaticClass(), Blink, Tags,
			[](TMap<FName, FCataclysmStatInputs>&) {}, bPlainUsed);
		const TArray<FLeftZone> Carrying = ZonesLeftByOneUse(UCataclysmMovementSkill::StaticClass(), Blink, Tags,
			[](TMap<FName, FCataclysmStatInputs>& Inputs)
			{
				CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneAtStartAndEndSecondsStat, 4.0f);
			}, bCarryingUsed);
		if (!Test.TestTrue(TEXT("both casters blinked"), bPlainUsed && bCarryingUsed))
		{
			return;
		}
		Test.TestEqual(TEXT("a blink that states no ground leaves no zone"), Plain.Num(), 0);
		if (!Test.TestEqual(TEXT("a carrying caster's blink leaves two"), Carrying.Num(), 2))
		{
			return;
		}
		Test.TestTrue(TEXT("one where it began"), Carrying[0].At.Size2D() < 100.0f);
		Test.TestTrue(TEXT("and one where it arrived"), Carrying[1].At.Size2D() > 400.0f);
		Test.TestEqual(TEXT("the first lasting the 4 seconds carried"), Carrying[0].LastsSeconds, 4.0f, 0.01f);
		Test.TestEqual(TEXT("and the second too"), Carrying[1].LastsSeconds, 4.0f, 0.01f);
	}

	/**
	 * Earthquake's star (WAR-HAM-H-1, 2026-12-10): `ground_star_fissures` and `ground_star_length_metres`, read by
	 * `UCataclysmSkillTemplate::LeaveGroundStarAt` where a Strike leaves its own ground. A Strike all round that leaves
	 * ground is used three times: carrying the other stat alone, the control, it leaves only its centre circle; carrying
	 * both, 3 and 8, it leaves the circle and three fissures. `Cataclysm.GroundStar.` holds what the fissures then do.
	 */
	void ProbeGroundStarFigures(FAutomationTestBase& Test, bool bCount)
	{
		const TCHAR* Quake = TEXT("Radius=3; Angle=360; GroundRadius=1; GroundDuration=5; GroundPercent=20");
		const TCHAR* Tags = TEXT("Item.Weapon.Warhammer, Element.War, Type.AOE.PointBlank, Type.Melee, Slot.Heavy");
		const TCHAR* Other = bCount ? UCataclysmDamageCalculation::GroundStarLengthMetresStat
									: UCataclysmDamageCalculation::GroundStarFissuresStat;
		const float OtherValue = bCount ? 8.0f : 3.0f;
		bool bControlUsed = false;
		bool bCarryingUsed = false;
		const TArray<FLeftZone> Control = ZonesLeftByOneUse(UCataclysmStrikeSkill::StaticClass(), Quake, Tags,
			[Other, OtherValue](TMap<FName, FCataclysmStatInputs>& Inputs)
			{
				CarryFlat(Inputs, Other, OtherValue);
			}, bControlUsed);
		const TArray<FLeftZone> Carrying = ZonesLeftByOneUse(UCataclysmStrikeSkill::StaticClass(), Quake, Tags,
			[](TMap<FName, FCataclysmStatInputs>& Inputs)
			{
				CarryFlat(Inputs, UCataclysmDamageCalculation::GroundStarFissuresStat, 3.0f);
				CarryFlat(Inputs, UCataclysmDamageCalculation::GroundStarLengthMetresStat, 8.0f);
			}, bCarryingUsed);
		if (!Test.TestTrue(TEXT("both strikes ran"), bControlUsed && bCarryingUsed))
		{
			return;
		}
		Test.TestEqual(*FString::Printf(TEXT("control: a strike carrying only %s leaves its centre circle alone"), Other),
					   Control.Num(), 1);
		Test.TestEqual(*FString::Printf(TEXT("one carrying %s as well leaves the circle and three fissures, so "
											 "LeaveGroundStarAt really reads it"),
										bCount ? UCataclysmDamageCalculation::GroundStarFissuresStat
											   : UCataclysmDamageCalculation::GroundStarLengthMetresStat),
					   Carrying.Num(), 4);
	}

	void ProbeGroundStarFissures(FAutomationTestBase& Test) { ProbeGroundStarFigures(Test, /*bCount=*/true); }
	void ProbeGroundStarLength(FAutomationTestBase& Test) { ProbeGroundStarFigures(Test, /*bCount=*/false); }

	/**
	 * `zone_at_impact_seconds` is read where a skill's blow lands. A charge that states no ground leaves none; the
	 * same charge by a user carrying 3 leaves one zone, where it arrived, lasting 3 seconds.
	 */
	void ProbeZoneAtImpactSeconds(FAutomationTestBase& Test)
	{
		const TCHAR* Charge = TEXT("Mode=Charge; Range=8; Radius=1.5");
		const TCHAR* Tags = TEXT("Item.Weapon.Sword, Element.Demonic, Keyword.Charge, Slot.Movement");
		bool bPlainUsed = false;
		bool bCarryingUsed = false;
		const TArray<FLeftZone> Plain = ZonesLeftByOneUse(UCataclysmMovementSkill::StaticClass(), Charge, Tags,
			[](TMap<FName, FCataclysmStatInputs>&) {}, bPlainUsed);
		const TArray<FLeftZone> Carrying = ZonesLeftByOneUse(UCataclysmMovementSkill::StaticClass(), Charge, Tags,
			[](TMap<FName, FCataclysmStatInputs>& Inputs)
			{
				CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, 3.0f);
			}, bCarryingUsed);
		if (!Test.TestTrue(TEXT("both users charged"), bPlainUsed && bCarryingUsed))
		{
			return;
		}
		Test.TestEqual(TEXT("a charge that states no ground leaves no zone"), Plain.Num(), 0);
		if (!Test.TestEqual(TEXT("a carrying user's charge leaves one"), Carrying.Num(), 1))
		{
			return;
		}
		Test.TestTrue(TEXT("where it arrived"), Carrying[0].At.Size2D() > 400.0f);
		Test.TestEqual(TEXT("lasting the 3 seconds carried"), Carrying[0].LastsSeconds, 3.0f, 0.01f);
	}

	/**
	 * What one sweep of a zone did to the character who left it and stands in it, for the two flags by which a zone
	 * reaches its owner. The owner's decision of 2026-10-06.
	 *
	 * A STRIKE THAT LEAVES GROUND UNDER ITS USER, 4 m in radius, carrying the skill's curse. The user wears the three
	 * zone rows as well -- a slow of 20, the stagger on entry and the zone's own ailment -- so the zone has every
	 * effect a zone can have. One enemy stands 2 m away, inside it, as the control: it is reached whatever is worn.
	 */
	struct FOwnerReading
	{
		bool bMade = false;
		bool bTheZoneCarriesACurse = false;
		float PerSweep = -1.0f;
		float TakenByTheOwner = -1.0f;
		float TakenByTheEnemy = -1.0f;
		int32 EnemiesFoundByTheSweep = -1;
		bool bOwnerIsSlowed = false;
		bool bOwnerIsStaggered = false;
		bool bOwnerIsBurning = false;
		bool bOwnerIsCursed = false;
		bool bOwnerStaggeredAgainWhileStaying = false;
	};

	FOwnerReading ReadAZoneUnderItsOwner(TFunctionRef<void(TMap<FName, FCataclysmStatInputs>&)> Carry)
	{
		FOwnerReading Read;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Read;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		// NO CRITICAL STRIKES, so a sweep deals its stated figure. Pinned by hand: `FPinnedRoll` is declared further down.
		IConsoleVariable* CritRoll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.CritRoll"));
		const float CritRollWas = CritRoll ? CritRoll->GetFloat() : -1.0f;
		if (CritRoll)
		{
			CritRoll->Set(100.0f, ECVF_SetByConsole);
		}
		ON_SCOPE_EXIT
		{
			if (CritRoll)
			{
				CritRoll->Set(CritRollWas, ECVF_SetByConsole);
			}
		};

		FScopedSwinger User(World, FVector::ZeroVector);
		FScopedSwinger Enemy(World, FVector(200.0f, 0.0f, 0.0f));
		TMap<FName, FCataclysmStatInputs> Inputs;
		CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneSlowPercentStat, 20.0f);
		CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneStaggersOnEntryStat, 1.0f);
		CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneAppliesOwnAilmentStat, 1.0f);
		Carry(Inputs);
		User.AbilitySystem->SetStatInputs(MoveTemp(Inputs));

		const FGameplayAbilitySpecHandle Handle = User.AbilitySystem->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Movement, /*Level=*/100, User.Actor);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? User.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSkillTemplate* Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Skill)
		{
			return Read;
		}
		Skill->SkillName = TEXT("A strike leaving ground under its user");
		Skill->Params = UCataclysmSkillShapes::ParseParams(
			TEXT("Radius=1; Angle=360; GroundRadius=4; GroundDuration=6; GroundPercent=16.7; EffectDuration=6; Effect=Shred"));
		Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Item.Weapon.Wand, Element.Demonic, Type.AOE.Persistent"));
		if (!User.AbilitySystem->TryActivateAbility(Handle))
		{
			return Read;
		}

		ACataclysmGroundZone* Zone = nullptr;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == User.Actor)
			{
				Zone = *It;
			}
		}
		if (!Zone)
		{
			return Read;
		}
		Read.bMade = true;
		Read.bTheZoneCarriesACurse = Zone->AppliedEffect.IsValid();
		Read.PerSweep = Zone->DamagePerTick;

		UAbilitySystemComponent* Owner = UCataclysmTargeting::AbilitySystemOf(User.Actor);
		const UAbilitySystemComponent* EnemySystem = UCataclysmTargeting::AbilitySystemOf(Enemy.Actor);
		const float OwnerBefore = Owner->GetNumericAttribute(Vital::GetHealthAttribute());
		const float EnemyBefore = EnemySystem->GetNumericAttribute(Vital::GetHealthAttribute());
		Zone->Sweep();
		Read.EnemiesFoundByTheSweep = Zone->LastSweepCount;
		Read.TakenByTheOwner = OwnerBefore - Owner->GetNumericAttribute(Vital::GetHealthAttribute());
		Read.TakenByTheEnemy = EnemyBefore - EnemySystem->GetNumericAttribute(Vital::GetHealthAttribute());
		Read.bOwnerIsSlowed = Owner->HasMatchingGameplayTag(UCataclysmDebuffs::CrippleTag());
		Read.bOwnerIsStaggered = UCataclysmSkillEffects::IsStaggered(User.Actor);
		Read.bOwnerIsBurning = UCataclysmSkillEffects::HasTag(User.Actor, UCataclysmSkillEffects::BurnTag());
		Read.bOwnerIsCursed = Zone->AppliedEffect.IsValid() && Owner->HasMatchingGameplayTag(Zone->AppliedEffect);

		// AND A SECOND SWEEP WHILE THE OWNER STAYS, with the stagger taken off by hand since nothing here moves time.
		Owner->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(UCataclysmSkillEffects::StaggeredTag()));
		Zone->Sweep();
		Read.bOwnerStaggeredAgainWhileStaying = UCataclysmSkillEffects::IsStaggered(User.Actor);
		return Read;
	}

	/**
	 * `zone_damages_its_owner` is read where the zone is left. A plain owner standing in their own zone takes
	 * nothing from a sweep; a carrying one takes the zone's sweep figure, and none of its effects.
	 */
	void ProbeZoneDamagesItsOwner(FAutomationTestBase& Test)
	{
		const FOwnerReading Plain = ReadAZoneUnderItsOwner([](TMap<FName, FCataclysmStatInputs>&) {});
		const FOwnerReading Hurt = ReadAZoneUnderItsOwner([](TMap<FName, FCataclysmStatInputs>& Inputs)
		{
			CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneDamagesItsOwnerStat, 1.0f);
		});
		if (!Test.TestTrue(TEXT("both strikes left a zone that deals something"),
						   Plain.bMade && Hurt.bMade && Plain.PerSweep > 0.0f && Hurt.PerSweep > 0.0f))
		{
			return;
		}
		Test.TestTrue(TEXT("control: a plain owner's zone damages the enemy standing in it"), Plain.TakenByTheEnemy > 0.0f);
		Test.TestEqual(TEXT("and deals its owner nothing"), Plain.TakenByTheOwner, 0.0f, 0.001f);
		Test.TestEqual(TEXT("a carrying owner takes the zone's sweep figure"), Hurt.TakenByTheOwner, Hurt.PerSweep, 0.01f);
		Test.TestEqual(TEXT("and the sweep still counts one enemy, not two"), Hurt.EnemiesFoundByTheSweep, 1);
		Test.TestFalse(TEXT("and the owner carries none of the zone's effects: not the slow"), Hurt.bOwnerIsSlowed);
		Test.TestFalse(TEXT("nor the stagger"), Hurt.bOwnerIsStaggered);
		Test.TestFalse(TEXT("nor the ailment"), Hurt.bOwnerIsBurning);
		Test.TestFalse(TEXT("nor the curse"), Hurt.bOwnerIsCursed);
	}

	/**
	 * `zone_applies_effects_to_owner` is read where the zone is left. A carrying owner standing in their own zone
	 * is slowed, staggered on entering, set alight and cursed by a sweep, and takes no damage from it.
	 */
	void ProbeZoneAppliesEffectsToOwner(FAutomationTestBase& Test)
	{
		const FOwnerReading Plain = ReadAZoneUnderItsOwner([](TMap<FName, FCataclysmStatInputs>&) {});
		const FOwnerReading Affected = ReadAZoneUnderItsOwner([](TMap<FName, FCataclysmStatInputs>& Inputs)
		{
			CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneAppliesEffectsToOwnerStat, 1.0f);
		});
		if (!Test.TestTrue(TEXT("both strikes left a zone that carries a curse"),
						   Plain.bMade && Affected.bMade && Plain.bTheZoneCarriesACurse && Affected.bTheZoneCarriesACurse))
		{
			return;
		}
		Test.TestFalse(TEXT("control: a plain owner is not slowed by their own zone"), Plain.bOwnerIsSlowed);
		Test.TestFalse(TEXT("control: nor staggered"), Plain.bOwnerIsStaggered);
		Test.TestFalse(TEXT("control: nor set alight"), Plain.bOwnerIsBurning);
		Test.TestFalse(TEXT("control: nor cursed"), Plain.bOwnerIsCursed);
		Test.TestTrue(TEXT("a carrying owner is slowed by their own zone"), Affected.bOwnerIsSlowed);
		Test.TestTrue(TEXT("and staggered on entering it"), Affected.bOwnerIsStaggered);
		Test.TestFalse(TEXT("and not again while staying"), Affected.bOwnerStaggeredAgainWhileStaying);
		Test.TestTrue(TEXT("and set alight"), Affected.bOwnerIsBurning);
		Test.TestTrue(TEXT("and cursed"), Affected.bOwnerIsCursed);
		Test.TestEqual(TEXT("and the sweep deals them no damage"), Affected.TakenByTheOwner, 0.0f, 0.001f);
	}

	/**
	 * `zone_follows_owner_percent` is read where the zone is left. A blink that leaves ground leaves two zones that
	 * stay; the same blink by a caster carrying 50 leaves two that follow at 50.
	 */
	void ProbeZoneFollowsOwnerPercent(FAutomationTestBase& Test)
	{
		const TCHAR* Blink = TEXT("Mode=Blink; Range=8; Radius=3.5; GroundRadius=3.5; GroundDuration=6; GroundPercent=16.7");
		const TCHAR* Tags = TEXT("Item.Weapon.Wand, Element.Demonic, Type.AOE.Persistent");
		bool bPlainUsed = false;
		bool bCarryingUsed = false;
		const TArray<FLeftZone> Plain = ZonesLeftByOneUse(UCataclysmMovementSkill::StaticClass(), Blink, Tags,
			[](TMap<FName, FCataclysmStatInputs>&) {}, bPlainUsed);
		const TArray<FLeftZone> Carrying = ZonesLeftByOneUse(UCataclysmMovementSkill::StaticClass(), Blink, Tags,
			[](TMap<FName, FCataclysmStatInputs>& Inputs)
			{
				CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneFollowsOwnerPercentStat, 50.0f);
			}, bCarryingUsed);
		if (!Test.TestTrue(TEXT("both casters blinked and left two zones"),
						   bPlainUsed && bCarryingUsed && Plain.Num() == 2 && Carrying.Num() == 2))
		{
			return;
		}
		Test.TestEqual(TEXT("a plain caster's zone does not follow"), Plain[0].FollowsAtPercent, 0.0f, 0.001f);
		Test.TestEqual(TEXT("a carrying caster's first zone follows at the 50 carried"), Carrying[0].FollowsAtPercent, 50.0f, 0.001f);
		Test.TestEqual(TEXT("and the second too"), Carrying[1].FollowsAtPercent, 50.0f, 0.001f);
	}

	/**
	 * `minions_leave_chaos_pools` is a flag on a commander, read when a minion of theirs is killed. Ruled 2026-10-06.
	 *
	 * TWO COMMANDERS A HUNDRED METRES APART, as `ProbeExplodesOnDeath` has. The plain one loses an imp and is left
	 * no zone. The flagged one loses an imp and a ballista, each of which leaves a pool, and has a third imp
	 * destroyed without being killed -- which is how one whose time ran out goes -- and that one leaves none.
	 */
	void ProbeMinionsLeaveChaosPools(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Flagged(World, FVector(0, 100 * M, 0));
		GrantFlat(Flagged.Actor, UCataclysmDamageCalculation::MinionsLeaveChaosPoolsStat, 1.0f);

		const FVector KilledAt(1 * M, 100 * M, 0);
		const FVector MachineAt(30 * M, 100 * M, 0);
		const FVector RemovedAt(60 * M, 100 * M, 0);
		ACataclysmMinion* PlainImp = ACataclysmMinion::Spawn(
			Plain.Actor, FVector(1 * M, 0, 0), /*Lifetime=*/20.0f, /*bBurns=*/false, TEXT("Imp"));
		ACataclysmMinion* Killed = ACataclysmMinion::Spawn(
			Flagged.Actor, KilledAt, /*Lifetime=*/20.0f, /*bBurns=*/false, TEXT("Imp"));
		ACataclysmMinion* Machine = ACataclysmMinion::Spawn(
			Flagged.Actor, MachineAt, /*Lifetime=*/20.0f, /*bBurns=*/false, TEXT("Ballista"));
		ACataclysmMinion* Removed = ACataclysmMinion::Spawn(
			Flagged.Actor, RemovedAt, /*Lifetime=*/20.0f, /*bBurns=*/false, TEXT("Imp"));
		if (!Test.TestTrue(TEXT("set-up: four minions"), PlainImp && Killed && Machine && Removed))
		{
			return;
		}
		ON_SCOPE_EXIT
		{
			for (ACataclysmMinion* One : {PlainImp, Killed, Machine})
			{
				if (IsValid(One))
				{
					One->Destroy();
				}
			}
		};
		const float ImpsOwnBlow = Killed->OwnDamagePerHit;
		const FVector KilledStood = Killed->GetActorLocation();
		const FVector MachineStood = Machine->GetActorLocation();
		const FVector RemovedStood = Removed->GetActorLocation();
		if (!Test.TestTrue(TEXT("set-up: the imp has a blow of its own to take a share of"), ImpsOwnBlow > 0.0f))
		{
			return;
		}

		KillMinion(PlainImp);
		KillMinion(Killed);
		KillMinion(Machine);
		Removed->Destroy();

		const auto PoolsOf = [World](const AActor* Commander)
		{
			TArray<ACataclysmGroundZone*> Found;
			for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
			{
				if (IsValid(*It) && It->GetOwner() == Commander)
				{
					Found.Add(*It);
				}
			}
			return Found;
		};
		const auto PoolAt = [](const TArray<ACataclysmGroundZone*>& Pools, const FVector& Where) -> ACataclysmGroundZone*
		{
			for (ACataclysmGroundZone* Pool : Pools)
			{
				if (FVector::Dist2D(Pool->GetActorLocation(), Where) < 100.0f)
				{
					return Pool;
				}
			}
			return nullptr;
		};

		Test.TestEqual(TEXT("a commander without the flag is left no pool by a killed imp"), PoolsOf(Plain.Actor).Num(), 0);
		const TArray<ACataclysmGroundZone*> Pools = PoolsOf(Flagged.Actor);
		Test.TestEqual(TEXT("a flagged commander is left two pools: the killed imp's and the killed ballista's"), Pools.Num(), 2);
		Test.TestNotNull(TEXT("a killed machine that carries the minion tag leaves one where it stood"), PoolAt(Pools, MachineStood));
		Test.TestNull(TEXT("an imp destroyed without being killed leaves none"), PoolAt(Pools, RemovedStood));
		const ACataclysmGroundZone* Pool = PoolAt(Pools, KilledStood);
		if (!Test.TestNotNull(TEXT("the killed imp leaves one where it stood"), Pool))
		{
			return;
		}
		Test.TestEqual(TEXT("the pool is 3 metres in radius"), Pool->RadiusCm, 300.0f, 0.01f);
		Test.TestEqual(TEXT("and lasts 4 seconds"), Pool->GetLifeSpan(), 4.0f, 0.01f);
		Test.TestEqual(TEXT("and a sweep deals 10 of the imp's own blow"), Pool->DamagePerTick, ImpsOwnBlow * 0.1f, 0.001f);
		Test.TestTrue(TEXT("as Chaos damage"), Pool->DamageType == FName(TEXT("Chaos")));
	}

	/** A damage over time tick of this size, of the ailment whose tag this is, or of none for an invalid tag. */
	FCataclysmIncomingHit TickOf(float Damage, const FGameplayTag& Ailment)
	{
		FCataclysmIncomingHit Tick;
		Tick.Damage = Damage;
		Tick.bIsDamageOverTime = true;
		if (Ailment.IsValid())
		{
			Tick.DamageOverTimeTags.AddTag(Ailment);
			Tick.bIsBleed = Ailment == UCataclysmDebuffs::BleedTag();
		}
		return Tick;
	}

	/** What a tick comes to on this character, with the evasion and block rolls pinned to miss. */
	FCataclysmDamageResult ResolveATick(const FCataclysmIncomingHit& Tick, const UAbilitySystemComponent* Defender)
	{
		return UCataclysmDamageCalculation::Resolve(Tick, Defender, /*Tier=*/1, /*EvasionRoll=*/100.0f, /*BlockRoll=*/100.0f);
	}

	/**
	 * One modifier on a stat held at its base of 100, requiring a tag where one is given. For the two stats a
	 * defender is asked about what arrives, `damage_over_time_taken` and `debuff_duration_taken`.
	 */
	void CarryOnAHundred(TMap<FName, FCataclysmStatInputs>& Inputs, const TCHAR* Stat, ECataclysmStatBucket Bucket,
						 float Value, const FGameplayTag& Required = FGameplayTag())
	{
		FCataclysmStatModifier Modifier;
		Modifier.Bucket = Bucket;
		Modifier.Source = ECataclysmModifierSource::Enchantment;
		Modifier.Value = Value;
		if (Required.IsValid())
		{
			Modifier.RequiredTags.AddTag(Required);
		}
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
		Line.Base = 100.0f;
		Line.Modifiers.Add(Modifier);
	}

	/** The longest time left on any effect this character carries that grants the tag, or nought. */
	float SecondsLeftOfTag(const UAbilitySystemComponent* System, const FGameplayTag& Tag)
	{
		float Longest = 0.0f;
		for (const float Seconds : System->GetActiveEffectsTimeRemaining(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag))))
		{
			Longest = FMath::Max(Longest, Seconds);
		}
		return Longest;
	}

	/**
	 * `ailment_immunity` is a flag asked with the tags of the ailment being applied, read by
	 * `UCataclysmSkillEffects::ApplyDamageOverTime`. Ruled 2026-10-06: "Unaffected by bleeding".
	 *
	 * ONE ATTACKER AND TWO TARGETS, the second carrying the flag. The same bleed is applied to each: the plain one
	 * bleeds and the flagged one does not, and the application to the flagged one answers false.
	 */
	void ProbeAilmentImmunity(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
		if (!Test.TestTrue(TEXT("set-up: the bleed tag"), Bleed.IsValid()))
		{
			return;
		}
		FScopedSwinger Attacker(World, FVector::ZeroVector);
		FScopedSwinger Plain(World, FVector(2 * M, 0, 0));
		FScopedSwinger Immune(World, FVector(2 * M, 100 * M, 0));
		GrantFlat(Immune.Actor, UCataclysmDamageCalculation::AilmentImmunityStat, 1.0f);

		const bool bPlainApplied = UCataclysmSkillEffects::ApplyDamageOverTime(
			Attacker.Actor, Plain.Actor, /*DamagePerTick=*/10.0f, /*DurationSeconds=*/5.0f, Bleed);
		const bool bImmuneApplied = UCataclysmSkillEffects::ApplyDamageOverTime(
			Attacker.Actor, Immune.Actor, /*DamagePerTick=*/10.0f, /*DurationSeconds=*/5.0f, Bleed);
		Test.TestTrue(TEXT("control: a bleed applied to a plain character leaves them bleeding"),
					  bPlainApplied && UCataclysmDebuffs::IsBleeding(Plain.AbilitySystem));
		Test.TestFalse(TEXT("and one carrying ailment_immunity is not bleeding, so ApplyDamageOverTime really reads it"),
					   UCataclysmDebuffs::IsBleeding(Immune.AbilitySystem));
		Test.TestFalse(TEXT("and the application to them answers that nothing was applied"), bImmuneApplied);
	}

	/**
	 * `damage_over_time_taken_from_mana_first` is a flag read by `UCataclysmDamageCalculation::Resolve`, and
	 * `UCataclysmVitalAttributeSet` takes the figure from the mana. Ruled 2026-10-06.
	 *
	 * A TICK DELIVERED AS DAMAGE, to a plain character and to one carrying the flag. The plain one loses health and
	 * no mana. The flagged one loses the same amount of mana and no health.
	 */
	void ProbeDamageOverTimeTakenFromManaFirst(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Attacker(World, FVector::ZeroVector);
		FScopedSwinger Plain(World, FVector(2 * M, 0, 0));
		FScopedSwinger Held(World, FVector(2 * M, 100 * M, 0));
		GrantFlat(Held.Actor, UCataclysmDamageCalculation::DamageOverTimeTakenFromManaFirstStat, 1.0f);

		FCataclysmHitDelivery AsATick;
		AsATick.bIsDamageOverTime = true;
		const float HealthBefore = Plain.Get(Vital::GetHealthAttribute());
		const float ManaBefore = Plain.Get(Vital::GetManaAttribute());
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Plain.Actor, 300.0f, AsATick);
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Held.Actor, 300.0f, AsATick);
		const float PlainLost = HealthBefore - Plain.Get(Vital::GetHealthAttribute());
		if (!Test.TestTrue(TEXT("set-up: the tick takes health from a plain character, and less than the mana held"),
						   PlainLost > 0.0f && PlainLost < ManaBefore))
		{
			return;
		}
		Test.TestEqual(TEXT("control: and none of a plain character's mana"), Plain.Get(Vital::GetManaAttribute()), ManaBefore, 0.001f);
		Test.TestEqual(TEXT("one carrying damage_over_time_taken_from_mana_first loses that much mana instead, so Resolve really reads it"),
					   Held.Get(Vital::GetManaAttribute()), ManaBefore - PlainLost, 0.01f);
		Test.TestEqual(TEXT("and no health"), Held.Get(Vital::GetHealthAttribute()), HealthBefore, 0.001f);
	}

	/**
	 * A player character on its player state, for the potion probes below: only a
	 * player character holds potions. Issue #806.
	 */
	ACataclysmPlayerCharacter* SpawnPotionHolder(UWorld* World)
	{
		ACataclysmPlayerState* PlayerState = World->SpawnActor<ACataclysmPlayerState>();
		ACataclysmPlayerCharacter* Character = World->SpawnActor<ACataclysmPlayerCharacter>(
			FVector::ZeroVector, FRotator::ZeroRotator);
		if (!PlayerState || !Character)
		{
			return nullptr;
		}
		Character->SetPlayerState(PlayerState);
		Character->OnRep_PlayerState();
		if (UCataclysmAbilitySystemComponent* System =
				PlayerState->GetCataclysmAbilitySystemComponent())
		{
			System->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1'000.0f);
			System->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetHealthAttribute(), 1'000.0f);
		}
		return Character;
	}

	/**
	 * `curse_death_raises_imp`, asked by `UCataclysmRisenImps::CurserOf`. The
	 * Ritualist's starting node, issue #1479. Two cursers, one holding the flag,
	 * each laying Shred on its own victim, so neither answer can be the other's.
	 */
	void ProbeCurseDeathRaisesImp(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter PlainVictim(World, /*AttackDamage=*/0.0f);
		FScopedFighter Flagged(World, /*AttackDamage=*/0.0f);
		FScopedFighter FlaggedVictim(World, /*AttackDamage=*/0.0f);
		GrantFlat(Flagged.Actor, UCataclysmRisenImps::RisesStat, 1.0f);

		const FGameplayTag Shred = FGameplayTag::RequestGameplayTag(
			FName(TEXT("Status.Debuff.Shred")), /*ErrorIfNotFound=*/false);
		if (!Test.TestTrue(TEXT("set-up: the plain curser lays Shred"),
				UCataclysmSkillEffects::ApplyTagForDuration(
					Plain.Actor, PlainVictim.Actor, Shred, 10.0f))
			|| !Test.TestTrue(TEXT("set-up: and so does the other"),
				UCataclysmSkillEffects::ApplyTagForDuration(
					Flagged.Actor, FlaggedVictim.Actor, Shred, 10.0f)))
		{
			return;
		}

		Test.TestNull(TEXT("a curse laid without curse_death_raises_imp raises nothing"),
					  UCataclysmRisenImps::CurserOf(PlainVictim.Actor));
		Test.TestTrue(TEXT("and one laid holding it names its curser, so CurserOf "
						   "really reads curse_death_raises_imp"),
					  UCataclysmRisenImps::CurserOf(FlaggedVictim.Actor) == Flagged.Actor);
	}

	/**
	 * `melee_arc_full_circle`, asked by `UCataclysmStrikeSkill::ArcDegrees`. Every
	 * Swing Lands, issue #1515. Two fighters, one holding the flag, each with the
	 * same 60-degree melee swing, so neither answer can be the other's.
	 */
	void ProbeMeleeArcFullCircle(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Flagged(World, /*AttackDamage=*/0.0f);
		GrantFlat(Flagged.Actor, UCataclysmStrikeSkill::MeleeArcFullCircleStat, 1.0f);

		const auto MeleeSwing = [&Test](FScopedFighter& Who) -> UCataclysmStrikeSkill*
		{
			const FGameplayAbilitySpecHandle Handle = Who.AbilitySystem->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy,
				/*Level=*/1, Who.Actor);
			FGameplayAbilitySpec* Spec = Who.AbilitySystem->FindAbilitySpecFromHandle(Handle);
			UCataclysmStrikeSkill* Skill =
				Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=60"));
				Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee"));
			}
			Test.TestNotNull(TEXT("set-up: a melee swing is granted"), Skill);
			return Skill;
		};
		const UCataclysmStrikeSkill* PlainSwing = MeleeSwing(Plain);
		const UCataclysmStrikeSkill* FlaggedSwing = MeleeSwing(Flagged);
		if (!PlainSwing || !FlaggedSwing)
		{
			return;
		}

		Test.TestEqual(TEXT("a swing without melee_arc_full_circle keeps its 60 degrees"),
					   PlainSwing->ArcDegrees(), 60.0f, 0.001f);
		Test.TestEqual(TEXT("and one holding it is a full circle, so ArcDegrees really "
							"reads melee_arc_full_circle"),
					   FlaggedSwing->ArcDegrees(), 360.0f, 0.001f);
	}

	/** `potions_forbidden`, asked by `UCataclysmPotions::Drink`. Hard Mode. */
	void ProbePotionsForbidden(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmPlayerCharacter* Plain = SpawnPotionHolder(World);
		ACataclysmPlayerCharacter* Held = SpawnPotionHolder(World);
		if (!Test.TestNotNull(TEXT("a player character"), Plain)
			|| !Test.TestNotNull(TEXT("and another"), Held))
		{
			return;
		}
		GrantFlats(Held, {{FName(UCataclysmPotions::ForbiddenStat), 1.0f}});

		Test.TestEqual(TEXT("a player without potions_forbidden drinks"),
					   UCataclysmPotions::Drink(Plain, 0), ECataclysmPotionRefusal::None);
		Test.TestEqual(TEXT("and one holding it is refused, so Drink really reads it"),
					   UCataclysmPotions::Drink(Held, 0), ECataclysmPotionRefusal::Forbidden);
	}

	/** `potion_kill_charges_less_percent`, asked by `NoteEnemyKilled`. Recession. */
	void ProbePotionKillChargesLess(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmPlayerCharacter* Plain = SpawnPotionHolder(World);
		ACataclysmPlayerCharacter* Held = SpawnPotionHolder(World);
		if (!Test.TestNotNull(TEXT("a player character"), Plain)
			|| !Test.TestNotNull(TEXT("and another"), Held))
		{
			return;
		}
		GrantFlats(Held, {{FName(UCataclysmPotions::KillChargesLessStat), 75.0f}});

		Test.TestEqual(TEXT("an Elite kill adds 3.5 to a player without it"),
					   UCataclysmPotions::NoteEnemyKilled(Plain, 1), 3.5f, 0.001f);
		Test.TestEqual(TEXT("and a quarter of that to one holding 75, so it is read"),
					   UCataclysmPotions::NoteEnemyKilled(Held, 1), 0.875f, 0.001f);
	}

	/** `potion_heal_less_percent_per_drink`, asked by `Drink`. Diminishing Returns. */
	void ProbePotionHealLessPerDrink(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmPlayerCharacter* Plain = SpawnPotionHolder(World);
		ACataclysmPlayerCharacter* Held = SpawnPotionHolder(World);
		UCataclysmAbilitySystemComponent* PlainSystem = Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(Plain));
		UCataclysmAbilitySystemComponent* HeldSystem = Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(Held));
		if (!Test.TestNotNull(TEXT("a player's ability system"), PlainSystem)
			|| !Test.TestNotNull(TEXT("and another's"), HeldSystem))
		{
			return;
		}
		GrantFlats(Held, {{FName(UCataclysmPotions::HealLessPerDrinkStat), 10.0f}});
		PlainSystem->SetPotionsDrunk(3);
		HeldSystem->SetPotionsDrunk(3);

		UCataclysmPotions::Drink(Plain, 0);
		UCataclysmPotions::Drink(Held, 0);
		Test.TestEqual(TEXT("a fourth drink without it heals 350 of 1000"),
					   PlainSystem->GetPotionHeal().Remaining, 350.0f, 0.01f);
		Test.TestEqual(TEXT("and with 10 a drink, 70% of that, so it is read"),
					   HeldSystem->GetPotionHeal().Remaining, 245.0f, 0.01f);
	}

	/**
	 * `movement_speed`, scaled by debuffs carried, asked by
	 * `ACataclysmPlayerCharacter::RefreshMovementSpeed`. Issue #1833, for
	 * "Each skill use increases your movement speed by 3%-5% for 2 seconds,
	 * stacking up to 5 times".
	 *
	 * A SPAWNED PLAYER CHARACTER AND ITS MOVEMENT COMPONENT, because the
	 * speed a player runs at is what the component holds, and the attribute
	 * never carries a scaled row. The line is written after
	 * `OnRep_PlayerState`, which applies the class's stat line over it.
	 */
	void ProbeScaledMovementSpeed(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmPlayerState* PlayerState = World->SpawnActor<ACataclysmPlayerState>();
		UCataclysmAbilitySystemComponent* System =
			PlayerState ? PlayerState->GetCataclysmAbilitySystemComponent() : nullptr;
		ACataclysmPlayerCharacter* Character =
			World->SpawnActor<ACataclysmPlayerCharacter>(
				FVector::ZeroVector, FRotator::ZeroRotator);
		const UCharacterMovementComponent* Movement =
			Character ? Character->GetCharacterMovement() : nullptr;
		if (!Test.TestNotNull(TEXT("an ability system"), System)
			|| !Test.TestNotNull(TEXT("a movement component"), Movement))
		{
			return;
		}
		Character->SetPlayerState(PlayerState);
		Character->OnRep_PlayerState();

		constexpr float MetresPerSecond = 5.0f;
		System->SetNumericAttributeBase(Combat::GetMovementSpeedAttribute(),
										 MetresPerSecond);
		ScaledBy(Character, TEXT("movement_speed"), 50.0f,
				 ECataclysmStatScale::PerDebuffCarried, MetresPerSecond);

		Character->RefreshMovementSpeed();
		const float Clean = Movement->MaxWalkSpeed;
		GiveTwoDebuffs(Character);
		Character->RefreshMovementSpeed();
		const float Carrying = Movement->MaxWalkSpeed;

		Test.TestTrue(
			FString::Printf(TEXT("movement_speed is asked for, so two debuffs "
								 "raise the speed run at: %.2f against %.2f"),
							Carrying, Clean),
			Clean > 0.0f && Carrying > Clean + 0.001f);
	}

	/**
	 * `resistance_cap`, scaled by the character's kills, asked by
	 * `UCataclysmDamageCalculation::ResistanceCapOf`. Issue #1833, the kill
	 * counter: the shipped row is flat -1 to -4 per 100,000 to 500,000 kills.
	 * A player's ability system, because only a player state counts kills.
	 */
	/**
	 * `skill_locked`, scaled by the row's own stacks, asked by
	 * `UCataclysmSkillTemplate::CanActivateAbility` before any skill that is not
	 * a basic attack. Issue #1833, the two skill-lock negatives: "Killing an
	 * enemy triggers a 1-2 second global cooldown on all your skills" is a flat
	 * 1 scaled by `own_stacks`, granted on a kill.
	 *
	 * TWO CASTERS CARRYING THE SAME LINE, one holding the stack and one not, for
	 * the reason the skill-lock test in CataclysmSkillTemplateTests.cpp gives:
	 * each activates once, so no cooldown can be what refuses the second. The
	 * stack is the only difference between them.
	 */
	void ProbeScaledSkillLocked(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FName Key(TEXT("Probe:skill_locked"));
		const auto Prepare = [&Key](FScopedSwinger& Caster)
		{
			FCataclysmStatModifier Lock;
			Lock.Bucket = ECataclysmStatBucket::Flat;
			Lock.Source = ECataclysmModifierSource::Enchantment;
			Lock.Value = 1.0f;
			Lock.Scale = ECataclysmStatScale::PerOwnStack;
			Lock.ScaleStep = 1.0f;
			Lock.ScaleMaxSteps = 1;
			Lock.StackKey = Key;
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmSkillSlots::LockedStat));
			Line.Base = 0.0f;
			Line.Modifiers = {Lock};
			Caster.AbilitySystem->SetStatInputs(MoveTemp(Inputs));

			const FGameplayAbilitySpecHandle Handle = Caster.AbilitySystem->GiveAbilityInSlot(
				UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support,
				/*Level=*/1, Caster.Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid()
				? Caster.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmSelfBuffSkill* Skill =
				Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				Skill->SkillName = TEXT("A probe's buff");
				Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Duration=6"));
			}
			return Skill;
		};

		FScopedSwinger Clean(World, FVector::ZeroVector);
		FScopedSwinger Stacked(World, FVector(0, 100 * M, 0));
		UCataclysmSelfBuffSkill* CleanSkill = Prepare(Clean);
		UCataclysmSelfBuffSkill* StackedSkill = Prepare(Stacked);
		if (!Test.TestNotNull(TEXT("a skill for the caster with no stack"), CleanSkill)
			|| !Test.TestNotNull(TEXT("and for the caster holding one"), StackedSkill))
		{
			return;
		}
		Stacked.AbilitySystem->GrantOwnStack(Key, /*WindowSeconds=*/5.0f, /*Cap=*/1);

		const auto Use = [](FScopedSwinger& Caster, UGameplayAbility* Ability)
		{
			return Caster.AbilitySystem->TryActivateAbility(
				Ability->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		};
		// THE CONTROL FIRST, so the refusal below is evidence of the stack
		// rather than of a skill refused for some other reason.
		Test.TestTrue(TEXT("with no stack held the skill is used"), Use(Clean, CleanSkill));
		Test.TestFalse(TEXT("skill_locked is asked for, so one stack held refuses the same skill"),
					   Use(Stacked, StackedSkill));
	}

	void ProbeScaledResistanceCap(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		UCataclysmAbilitySystemComponent* System =
			State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
		if (!Test.TestNotNull(TEXT("a player's ability system"), System))
		{
			return;
		}
		FCataclysmStatModifier Flat;
		Flat.Bucket = ECataclysmStatBucket::Flat;
		Flat.Source = ECataclysmModifierSource::Enchantment;
		Flat.Value = -4.0f;
		Flat.Scale = ECataclysmStatScale::PerKillOfTheCharacter;
		Flat.ScaleStep = 500000.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(
			FName(UCataclysmDamageCalculation::ResistanceCapStat));
		Line.Base = 0.0f;
		Line.Modifiers = {Flat};
		System->SetStatInputs(MoveTemp(Inputs));

		const float Clean = UCataclysmDamageCalculation::ResistanceCapOf(System);
		State->SetLifetimeKills(1000000);
		const float Killed = UCataclysmDamageCalculation::ResistanceCapOf(System);
		Test.TestTrue(
			FString::Printf(TEXT("resistance_cap is asked for, so a million kills "
								 "lower the cap: %.2f against %.2f"), Killed, Clean),
			Killed < Clean - 0.001f);
	}

	/**
	 * `evasion`, scaled by the deployable machines commanded, asked by
	 * `DefenderStat` in `UCataclysmDamageCalculation::Resolve`. Issue #1833,
	 * deployable Part 3. With the evasion roll pinned at 25, a defender at 20
	 * is hit; with one ballista commanded and a row of 50% increased per
	 * machine it stands at 30, and the same blow is evaded.
	 */
	void ProbeScaledEvasion(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		Defender.AbilitySystem->SetNumericAttributeBase(
			Combat::GetEvasionAttribute(), 20.0f);
		ScaledBy(Defender.Actor, TEXT("evasion"), 50.0f,
				 ECataclysmStatScale::PerDeployableActive, /*Base=*/20.0f);

		FCataclysmIncomingHit Blow;
		Blow.Damage = 100.0f;
		const auto Evaded = [&Blow, &Defender]()
		{
			return UCataclysmDamageCalculation::Resolve(
				Blow, Defender.AbilitySystem, /*Tier=*/1, /*EvasionRoll=*/25.0f,
				/*BlockRoll=*/100.0f).bEvaded;
		};
		const bool bClean = Evaded();
		ACataclysmMinion* Ballista = ACataclysmMinion::Spawn(
			Defender.Actor, FVector(300.0f, 0.0f, 0.0f), /*Lifetime=*/20.0f,
			/*bBurns=*/false, TEXT("Ballista"));
		if (!Test.TestNotNull(TEXT("a ballista commanded"), Ballista))
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(Ballista)) { Ballista->Destroy(); } };
		Test.TestTrue(
			FString::Printf(TEXT("evasion is asked for, so a machine commanded "
								 "turns a hit into an evade: %s then %s"),
							bClean ? TEXT("evaded") : TEXT("hit"),
							Evaded() ? TEXT("evaded") : TEXT("hit")),
			!bClean && Evaded());
	}

	/**
	 * `crowd_control_resistance`, asked by
	 * `UCataclysmSkillEffects::HeldSecondsAfterCrowdControlResistance` on every
	 * crowd control. Issue #1833 group D part 2: the Demon King's Regalia scales
	 * it by its own stacks. Measured with a scale the probe can move, a machine
	 * commanded, as the evasion probe does.
	 */
	void ProbeScaledCrowdControlResistance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		Defender.AbilitySystem->SetNumericAttributeBase(
			Combat::GetCrowdControlResistanceAttribute(), 40.0f);
		ScaledBy(Defender.Actor, TEXT("crowd_control_resistance"), 100.0f,
				 ECataclysmStatScale::PerDeployableActive, /*Base=*/40.0f);

		const float Clean =
			UCataclysmSkillEffects::HeldSecondsAfterCrowdControlResistance(Defender.Actor, 4.0f);
		ACataclysmMinion* Ballista = ACataclysmMinion::Spawn(
			Defender.Actor, FVector(300.0f, 0.0f, 0.0f), /*Lifetime=*/20.0f,
			/*bBurns=*/false, TEXT("Ballista"));
		if (!Test.TestNotNull(TEXT("a ballista commanded"), Ballista))
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(Ballista)) { Ballista->Destroy(); } };
		const float Commanding =
			UCataclysmSkillEffects::HeldSecondsAfterCrowdControlResistance(Defender.Actor, 4.0f);
		Test.TestTrue(
			FString::Printf(TEXT("crowd control resistance is asked for, so a machine "
								 "commanded shortens a crowd control: %.2f then %.2f"),
							Clean, Commanding),
			Commanding < Clean);
	}

	/**
	 * `block_damage_reduction`, scaled by own stacks, read by
	 * `UCataclysmDamageCalculation::BlockShareOf` at the block step. Issue #1833
	 * group E part 2, "Consecutive blocks within 3 seconds each block 5%-10% more
	 * damage". Two defenders carry the line at its base of 50 with 10 flat per own
	 * stack; one holds a stack. A blocked hit of 100 keeps 50 on the one and 40 on
	 * the other.
	 */
	// DECLARED HERE, DEFINED BELOW: the probe that follows uses the holder the Ravager rework's probes made.
	ACataclysmEnemyCharacter* RavagerReworkHolder(FAutomationTestBase& Test, UWorld* World);

	void ProbeScaledFervourPerHitDealt(FAutomationTestBase& Test)
	{
		// `fervour_per_hit_dealt`, asked by `FCataclysmWarFervour::GainByRate` through `StatForSkill`. The War trees'
		// slice E1 (2026-11-27), shipped under `own_stacks` (Sanguine). A holder at 50 of 100 carries the line at nought
		// with 3 per own stack: it gains nothing with no stack, and 3 holding one.
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		const FName Key(TEXT("Probe:fervour_per_hit_dealt"));
		FCataclysmStatModifier PerStack;
		PerStack.Bucket = ECataclysmStatBucket::Flat;
		PerStack.Source = ECataclysmModifierSource::Enchantment;
		PerStack.Value = 3.0f;
		PerStack.Scale = ECataclysmStatScale::PerOwnStack;
		PerStack.ScaleStep = 1.0f;
		PerStack.ScaleMaxSteps = 1;
		PerStack.StackKey = Key;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(FCataclysmWarFervour::PerHitDealtStat));
		Line.Base = 0.0f;
		Line.Modifiers = {PerStack};
		System->SetStatInputs(MoveTemp(Inputs));
		const float Plain = FCataclysmWarFervour::GainOnHitDealt(System, FGameplayTagContainer());
		System->GrantOwnStack(Key, /*WindowSeconds=*/3.0f, /*Cap=*/1);
		const float Stacked = FCataclysmWarFervour::GainOnHitDealt(System, FGameplayTagContainer());
		Test.TestEqual(TEXT("fervour_per_hit_dealt: control, nothing is gained with no stack"), Plain, 0.0f);
		Test.TestEqual(TEXT("and 3 holding a stack, so the scaled row is asked for"), Stacked, 3.0f, 0.001f);
	}

	void ProbeScaledBlockChance(FAutomationTestBase& Test)
	{
		// `block_chance`, asked by `UCataclysmDamageCalculation::Resolve` at the block step. The War trees' slice E1
		// (2026-11-27), shipped under `own_stacks` (Unyielding Guard), `class_resource_held` and `enemies_in_reach`.
		// Two defenders carry the line at nought with 100 per own stack; one holds a stack. A roll of 50 is blocked by
		// the one holding it and not by the other.
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FName Key(TEXT("Probe:block_chance"));
		const auto Prepare = [&Key](FScopedFighter& Defender)
		{
			FCataclysmStatModifier PerStack;
			PerStack.Bucket = ECataclysmStatBucket::Flat;
			PerStack.Source = ECataclysmModifierSource::Enchantment;
			PerStack.Value = 100.0f;
			PerStack.Scale = ECataclysmStatScale::PerOwnStack;
			PerStack.ScaleStep = 1.0f;
			PerStack.ScaleMaxSteps = 1;
			PerStack.StackKey = Key;
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(TEXT("block_chance")));
			Line.Base = 0.0f;
			Line.Modifiers = {PerStack};
			Defender.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		};
		FScopedFighter Clean(World, /*AttackDamage=*/0.0f);
		FScopedFighter Stacked(World, /*AttackDamage=*/0.0f);
		Prepare(Clean);
		Prepare(Stacked);
		Cast<UCataclysmAbilitySystemComponent>(Stacked.AbilitySystem)
			->GrantOwnStack(Key, /*WindowSeconds=*/3.0f, /*Cap=*/1);

		FCataclysmIncomingHit Blow;
		Blow.Damage = 100.0f;
		const auto Blocks = [&Blow](FScopedFighter& Defender)
		{
			return UCataclysmDamageCalculation::Resolve(
				Blow, Defender.AbilitySystem, /*Tier=*/1, /*EvasionRoll=*/100.0f, /*BlockRoll=*/50.0f).bBlocked;
		};
		Test.TestFalse(TEXT("block_chance: control, with no stack a roll of 50 is not blocked"), Blocks(Clean));
		Test.TestTrue(TEXT("and with a stack the scaled 100 is asked for, so the same roll is blocked"),
					  Blocks(Stacked));
	}

	void ProbeScaledBlockDamageReduction(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FName Key(TEXT("Probe:block_damage_reduction"));
		const auto Prepare = [&Key](FScopedFighter& Defender)
		{
			FCataclysmStatModifier PerStack;
			PerStack.Bucket = ECataclysmStatBucket::Flat;
			PerStack.Source = ECataclysmModifierSource::Enchantment;
			PerStack.Value = 10.0f;
			PerStack.Scale = ECataclysmStatScale::PerOwnStack;
			PerStack.ScaleStep = 1.0f;
			PerStack.ScaleMaxSteps = 7;
			PerStack.StackKey = Key;
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line =
				Inputs.FindOrAdd(FName(UCataclysmDamageCalculation::BlockDamageReductionStat));
			Line.Base = UCataclysmDamageCalculation::BlockDamageReduction;
			Line.Modifiers = {PerStack};
			Defender.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
			Defender.AbilitySystem->SetNumericAttributeBase(Combat::GetBlockChanceAttribute(), 100.0f);
		};
		FScopedFighter Clean(World, /*AttackDamage=*/0.0f);
		FScopedFighter Stacked(World, /*AttackDamage=*/0.0f);
		Prepare(Clean);
		Prepare(Stacked);
		Cast<UCataclysmAbilitySystemComponent>(Stacked.AbilitySystem)
			->GrantOwnStack(Key, /*WindowSeconds=*/3.0f, /*Cap=*/7);

		FCataclysmIncomingHit Blow;
		Blow.Damage = 100.0f;
		const auto Kept = [&Blow](FScopedFighter& Defender)
		{
			const FCataclysmDamageResult Result = UCataclysmDamageCalculation::Resolve(
				Blow, Defender.AbilitySystem, /*Tier=*/1, /*EvasionRoll=*/100.0f,
				/*BlockRoll=*/0.0f);
			return Result.bBlocked ? Result.DealtToHealth : -1.0f;
		};
		const float KeptClean = Kept(Clean);
		const float KeptStacked = Kept(Stacked);
		Test.TestEqual(TEXT("a block with no stack keeps half"), KeptClean, 50.0f, 0.01f);
		Test.TestEqual(TEXT("block_damage_reduction is asked for, so a block holding one "
							"stack of ten keeps forty"), KeptStacked, 40.0f, 0.01f);
	}

	/**
	 * One of the three leech stats, scaled by own stacks, read by
	 * `UCataclysmLeech::NoteHit` for every hit that took health. Issue #1833,
	 * "Starvation (10-Piece Bonus)". Two attackers carry the line at a base of
	 * 10 with 100 increased per own stack; one holds a stack. A hit of 1000
	 * queues 100 for the one and 200 for the other, in the stat's own pool.
	 */
	void ProbeScaledLeech(FAutomationTestBase& Test, const TCHAR* Stat, ECataclysmLeechPool Pool)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FName Key(*FString::Printf(TEXT("Probe:%s"), Stat));
		const auto Prepare = [&Key, Stat](FScopedFighter& Attacker)
		{
			FCataclysmStatModifier PerStack;
			PerStack.Bucket = ECataclysmStatBucket::Increased;
			PerStack.Source = ECataclysmModifierSource::Enchantment;
			PerStack.Value = 100.0f;
			PerStack.Scale = ECataclysmStatScale::PerOwnStack;
			PerStack.ScaleStep = 1.0f;
			PerStack.ScaleMaxSteps = 10;
			PerStack.StackKey = Key;
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
			Line.Base = 10.0f;
			Line.Modifiers = {PerStack};
			Attacker.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		};
		FScopedFighter Clean(World, /*AttackDamage=*/0.0f);
		FScopedFighter Stacked(World, /*AttackDamage=*/0.0f);
		Prepare(Clean);
		Prepare(Stacked);
		Stacked.AbilitySystem->GrantOwnStack(Key, /*WindowSeconds=*/4.0f, /*Cap=*/10);

		const auto Queued = [Pool](FScopedFighter& Attacker)
		{
			UCataclysmLeech::NoteHit(Attacker.AbilitySystem, 1000.0f, FGameplayTagContainer());
			float Total = 0.0f;
			for (const FCataclysmLeechPayment& Payment : Attacker.AbilitySystem->GetLeechPayments())
			{
				Total += Payment.Pool == Pool ? Payment.Remaining : 0.0f;
			}
			return Total;
		};
		const float QueuedClean = Queued(Clean);
		const float QueuedStacked = Queued(Stacked);
		Test.TestEqual(FString::Printf(TEXT("%s with no stack leeches a tenth of the hit"), Stat),
					   QueuedClean, 100.0f, 0.01f);
		Test.TestEqual(FString::Printf(TEXT("%s is asked for, so one stack of a hundred increased "
											"leeches twice that"), Stat),
					   QueuedStacked, 200.0f, 0.01f);
	}

	void ProbeScaledLifeLeech(FAutomationTestBase& Test)
	{
		ProbeScaledLeech(Test, TEXT("life_leech"), ECataclysmLeechPool::Health);
	}

	void ProbeScaledManaLeech(FAutomationTestBase& Test)
	{
		ProbeScaledLeech(Test, TEXT("mana_leech"), ECataclysmLeechPool::Mana);
	}

	void ProbeScaledEnergyShieldLeech(FAutomationTestBase& Test)
	{
		ProbeScaledLeech(Test, TEXT("energy_shield_leech"), ECataclysmLeechPool::EnergyShield);
	}

	/**
	 * `minion_damage` under a scale, read by `ACataclysmMinion::AttackTarget`
	 * through `UCataclysmCommand::SummonerMultiplierAgainst`. Issue #2284, ruled
	 * 2026-10-07.
	 *
	 * THE SCALE THE DATA PAIRS WITH IT: 30 increased for each OTHER trap the
	 * summoner commands, `traps_active` with an offset of 1, requiring
	 * `Type.Trap`. One trap strikes alone; a second trap is summoned and the
	 * first strikes again. A RATIO TO ITS OWN FIRST BLOW, never a figure: 1.3.
	 * A ballista of the same summoner is the control: its blow is the same
	 * before and after, because the row names traps.
	 *
	 * THE TRAP TAG IS PUT ON BY HAND, so this does not depend on what the
	 * minion types table gives a Spike Trap.
	 */
	void ProbeScaledMinionDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FGameplayTag TrapTag =
			FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Trap")), /*ErrorIfNotFound=*/false);
		if (!Test.TestTrue(TEXT("minion_damage: the trap tag is registered"), TrapTag.IsValid()))
		{
			return;
		}
		FScopedFighter Summoner(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Target(World, /*AttackDamage=*/0.0f);

		FCataclysmStatModifier PerOtherTrap;
		PerOtherTrap.Bucket = ECataclysmStatBucket::Increased;
		PerOtherTrap.Source = ECataclysmModifierSource::GearAffix;
		PerOtherTrap.Value = 30.0f;
		PerOtherTrap.Scale = ECataclysmStatScale::PerTrapActive;
		PerOtherTrap.ScaleStep = 1.0f;
		PerOtherTrap.ScaleOffset = 1.0f;
		PerOtherTrap.RequiredTags.AddTag(TrapTag);
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(TEXT("minion_damage")));
		Line.Base = 0.0f;
		Line.Modifiers = {PerOtherTrap};
		Summoner.AbilitySystem->SetStatInputs(MoveTemp(Inputs));

		// FOUR METRES APART, so no spawn is refused for standing in another.
		TArray<ACataclysmMinion*> Machines;
		ON_SCOPE_EXIT
		{
			for (ACataclysmMinion* Made : Machines)
			{
				if (IsValid(Made)) { Made->Destroy(); }
			}
		};
		const auto Summon = [&](const TCHAR* Type, float Metres, bool bATrap) -> ACataclysmMinion*
		{
			ACataclysmMinion* Made = ACataclysmMinion::Spawn(
				Summoner.Actor, FVector(Metres * M, 0, 0), /*Lifetime=*/20.0f, /*bBurns=*/false, Type);
			if (Made && bATrap)
			{
				Made->TypeTags.AddTag(TrapTag);
			}
			Machines.Add(Made);
			return Made;
		};
		const auto BlowFrom = [&Target](ACataclysmMinion* Machine)
		{
			const float Before = Target.Health();
			Machine->AttackTarget(Target.Actor);
			return Before - Target.Health();
		};

		ACataclysmMinion* First = Summon(TEXT("SpikeTrap"), 4.0f, /*bATrap=*/true);
		ACataclysmMinion* Ballista = Summon(TEXT("Ballista"), 8.0f, /*bATrap=*/false);
		if (!Test.TestNotNull(TEXT("minion_damage: a spike trap"), First)
			|| !Test.TestNotNull(TEXT("minion_damage: a ballista"), Ballista)
			|| !Test.TestTrue(TEXT("minion_damage: the spike trap is a trap"), First->IsTrap())
			|| !Test.TestFalse(TEXT("minion_damage: the ballista is not"), Ballista->IsTrap()))
		{
			return;
		}
		const float TrapAlone = BlowFrom(First);
		const float BallistaBefore = BlowFrom(Ballista);
		if (!Test.TestTrue(TEXT("minion_damage: one trap alone lands a blow"), TrapAlone > 0.0f)
			|| !Test.TestTrue(TEXT("minion_damage: the ballista lands a blow"), BallistaBefore > 0.0f))
		{
			return;
		}

		ACataclysmMinion* Second = Summon(TEXT("SpikeTrap"), 12.0f, /*bATrap=*/true);
		if (!Test.TestNotNull(TEXT("minion_damage: a second spike trap"), Second))
		{
			return;
		}
		Test.TestEqual(
			TEXT("minion_damage is asked for with the summoner's count of traps, so with one other trap a "
				 "trap's blow is 1.3 times its blow alone: ACataclysmMinion::AttackTarget really reads it"),
			BlowFrom(First) / TrapAlone, 1.3f, 0.001f);
		Test.TestEqual(TEXT("minion_damage: the ballista's blow is unchanged, since the row names traps"),
			BlowFrom(Ballista) / BallistaBefore, 1.0f, 0.001f);
	}

	/**
	 * `minion_health`, scaled by the minions held, asked by `ACataclysmMinion::Spawn` through
	 * `UCataclysmCommand::SummonerMultiplierFor` with the summoner's state. The demonic tree rework of 2026-11-24, for
	 * Bound Servants: "Your minions deal 5% increased damage and have 5% increased health for each minion you have".
	 *
	 * ONE SUMMONER WITH A ROW OF 50% INCREASED PER MINION HELD. The minion being made is already commanded when its
	 * health is asked (`Spawn` sets its summoner first), so the first imp is read with one minion held and the fourth
	 * with four: 1.5 and 3.0 times the Imp row's health, a ratio of 2. Read the attribute instead and the ratio is 1.
	 */
	void ProbeScaledMinionHealth(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
		FCataclysmStatModifier PerMinion;
		PerMinion.Bucket = ECataclysmStatBucket::Increased;
		PerMinion.Source = ECataclysmModifierSource::PassiveKeystone;
		PerMinion.Value = 50.0f;
		PerMinion.Scale = ECataclysmStatScale::PerMinionHeld;
		PerMinion.ScaleStep = 1.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(TEXT("minion_health")));
		Line.Base = 0.0f;
		Line.Modifiers = {PerMinion};
		Summoner.AbilitySystem->SetStatInputs(MoveTemp(Inputs));

		const auto Summon = [&](float Metres)
		{
			return ACataclysmMinion::Spawn(Summoner.Actor, FVector(Metres * M, 0, 0), /*Lifetime=*/60.0f,
										   /*bBurns=*/false, TEXT("Imp"));
		};
		ACataclysmMinion* First = Summon(4.0f);
		Summon(8.0f);
		Summon(12.0f);
		ACataclysmMinion* Fourth = Summon(16.0f);
		if (!Test.TestNotNull(TEXT("minion_health: the first imp"), First)
			|| !Test.TestNotNull(TEXT("minion_health: the fourth imp"), Fourth)
			|| !Test.TestTrue(TEXT("minion_health: the first imp has health"), MaxHealthOf(First) > 0.0f))
		{
			return;
		}
		Test.TestEqual(
			TEXT("minion_health is asked for with the summoner's count of minions, so the fourth imp, made with four "
				 "held, has twice the health of the first, made with one: ACataclysmMinion::Spawn really reads it"),
			MaxHealthOf(Fourth) / MaxHealthOf(First), 2.0f, 0.001f);
	}

	/**
	 * `mana_cost`, scaled by the row's own stacks, asked by `UCataclysmGameplayAbility::ManaCostFor` through
	 * `StatAppliedTo` with the skill's tags. Ruled 2026-10-17 (R1) for Spellslinger, Spellblade's Will's six-piece
	 * bonus: "makes your spells cost 10% less mana per stack", a `more` of -10 scoped `Type.Spell`.
	 *
	 * TWO CASTERS, ONE HOLDING A STACK AND ONE NOT, each with the same spell, so the second's cost is read against the
	 * first's. The stack is granted directly, as the skill-lock probe grants its own, because what this measures is
	 * whether the cost asks for the stat and not how a melee attack earns the stack.
	 */
	void ProbeScaledManaCost(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FName Key(TEXT("Probe:mana_cost"));
		const auto Prepare = [&Key](FScopedSwinger& Caster)
		{
			FCataclysmStatModifier Cheaper;
			Cheaper.Bucket = ECataclysmStatBucket::More;
			Cheaper.Source = ECataclysmModifierSource::Enchantment;
			Cheaper.Value = -10.0f;
			Cheaper.Scale = ECataclysmStatScale::PerOwnStack;
			Cheaper.ScaleStep = 1.0f;
			Cheaper.ScaleMaxSteps = 5;
			Cheaper.StackKey = Key;
			Cheaper.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Spell")),
																		/*ErrorIfNotFound=*/false));
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmSkillSlots::ManaCostStat));
			Line.Base = 0.0f;
			Line.Modifiers = {Cheaper};
			Caster.AbilitySystem->SetStatInputs(MoveTemp(Inputs));

			const FGameplayAbilitySpecHandle Handle = Caster.AbilitySystem->GiveAbilityInSlot(
				UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support,
				/*Level=*/1, Caster.Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid()
				? Caster.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmSelfBuffSkill* Skill =
				Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				Skill->SkillName = TEXT("A probe's spell");
				Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Duration=6"));
				Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Spell, Slot.Support"));
				Skill->ManaCostOverride = 40.0f;
			}
			return Skill;
		};

		FScopedSwinger Clean(World, FVector::ZeroVector);
		FScopedSwinger Stacked(World, FVector(0, 100 * M, 0));
		UCataclysmSelfBuffSkill* CleanSkill = Prepare(Clean);
		UCataclysmSelfBuffSkill* StackedSkill = Prepare(Stacked);
		if (!Test.TestNotNull(TEXT("mana_cost: a spell for the caster with no stack"), CleanSkill)
			|| !Test.TestNotNull(TEXT("mana_cost: and for the caster holding one"), StackedSkill))
		{
			return;
		}
		const float Plain = CleanSkill->ManaCostFor(Clean.AbilitySystem);
		// THE CONTROL FIRST, so the fall below is the stack's and not a cost that was nothing.
		if (!Test.TestTrue(TEXT("mana_cost: control, the spell costs something with no stack"), Plain > 0.0f))
		{
			return;
		}
		Stacked.AbilitySystem->GrantOwnStack(Key, /*WindowSeconds=*/5.0f, /*Cap=*/5);
		Test.TestEqual(TEXT("mana_cost is asked for, so one stack held makes the same spell cost a tenth less: "
							"UCataclysmGameplayAbility::ManaCostFor really reads it"),
			StackedSkill->ManaCostFor(Stacked.AbilitySystem) / Plain, 0.9f, 0.001f);
	}

	/**
	 * One own-stack line on `Stat`: a flat `Value` a stack over `Base`, one stack at most, keyed `Key`. The shape of
	 * the Demon King's Regalia's ten-piece rows. Replaces the whole line set, as `GrantFlats` does.
	 */
	void GiveOwnStackLine(FScopedFighter& Who, const TCHAR* Stat, float Value, FName Key, float Base)
	{
		FCataclysmStatModifier Stacked;
		Stacked.Bucket = ECataclysmStatBucket::Flat;
		Stacked.Source = ECataclysmModifierSource::Enchantment;
		Stacked.Value = Value;
		Stacked.Scale = ECataclysmStatScale::PerOwnStack;
		Stacked.ScaleStep = 1.0f;
		Stacked.ScaleMaxSteps = 1;
		Stacked.StackKey = Key;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
		Line.Base = Base;
		Line.Modifiers = {Stacked};
		Who.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
	}

	/**
	 * `lethal_hit_reprieve_every_seconds`, SCALED BY ITS OWN STACKS, as the ten-piece's row is on the Rage's event.
	 * Two fighters hold the same line, a flat 10 a stack; only the second is granted the stack. THE CONTROL IS THE
	 * FIRST: holding no stack, it holds no interval and the blow kills it.
	 */
	void ProbeScaledLethalHitReprieveEvery(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FName Key(TEXT("Probe:lethal_hit_reprieve_every_seconds"));
		FScopedFighter Attacker(World, /*AttackDamage=*/0.0f);
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Stacked(World, /*AttackDamage=*/0.0f);
		for (FScopedFighter* Each : {&Plain, &Stacked})
		{
			GiveOwnStackLine(*Each, UCataclysmAbilitySystemComponent::LethalHitReprieveEverySecondsStat, 10.0f, Key,
							 /*Base=*/0.0f);
		}
		Stacked.AbilitySystem->GrantOwnStack(Key, /*WindowSeconds=*/10.0f, /*Cap=*/1);
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Plain.Actor, TargetHealthPool * 2.0f);
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Stacked.Actor, TargetHealthPool * 2.0f);
		Test.TestEqual(TEXT("lethal_hit_reprieve_every_seconds by its own stacks: control, with no stack the blow kills"),
					   Plain.Health(), 0.0f, 0.001f);
		Test.TestEqual(TEXT("and with one stack held the blow is reprieved to one, so the reprieve asks the stat through "
							"the pipeline"),
					   Stacked.Health(), 1.0f, 0.001f);
	}

	/**
	 * `crit_multiplier`, SCALED BY ITS OWN STACKS, asked through `StatForSkill` at the critical strike site in
	 * `UCataclysmVitalAttributeSet`. Ruled 2026-10-18 for the Demon King's Regalia's ten-piece: +100 points of
	 * multiplier for 3 s from the reprieve. Two strikers at 100% chance, the roll pinned so every blow critically
	 * strikes, each holding a multiplier of 150 with a flat 100 a stack; only the second holds the stack. THE CONTROL
	 * IS THE FIRST STRIKER'S BLOW.
	 */
	void ProbeScaledCritMultiplier(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		// PINNED AFTER THE WORLD IS MADE, which sets the roll to 100 itself; at the console's own priority and put back
		// after, as `ProbeScaledCritChance` pins it. A roll of nought is below any chance above nought.
		IConsoleVariable* Roll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.CritRoll"));
		if (!Test.TestNotNull(TEXT("crit_multiplier by its own stacks: the critical strike roll can be pinned"), Roll))
		{
			return;
		}
		const float PreviousRoll = Roll->GetFloat();
		Roll->Set(0.0f, ECVF_SetByConsole);
		ON_SCOPE_EXIT { Roll->Set(PreviousRoll, ECVF_SetByConsole); };

		const FName Key(TEXT("Probe:crit_multiplier"));
		FScopedFighter Plain(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Stacked(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		for (FScopedFighter* Striker : {&Plain, &Stacked})
		{
			Striker->AbilitySystem->SetNumericAttributeBase(Combat::GetCritChanceAttribute(), 100.0f);
			Striker->AbilitySystem->SetNumericAttributeBase(Combat::GetCritMultiplierAttribute(), 150.0f);
			GiveOwnStackLine(*Striker, TEXT("crit_multiplier"), 100.0f, Key, /*Base=*/150.0f);
		}
		Stacked.AbilitySystem->GrantOwnStack(Key, /*WindowSeconds=*/3.0f, /*Cap=*/1);
		FCataclysmDamageResult Clean;
		UCataclysmSkillEffects::ApplyHit(Plain.Actor, Defender.Actor, 100.0f, FGameplayTagContainer(),
										 FCataclysmHitDelivery(), &Clean);
		FCataclysmDamageResult Raised;
		UCataclysmSkillEffects::ApplyHit(Stacked.Actor, Defender.Actor, 100.0f, FGameplayTagContainer(),
										 FCataclysmHitDelivery(), &Raised);
		if (!Test.TestTrue(TEXT("crit_multiplier by its own stacks: both blows landed and critically struck"),
						   Clean.bWasCritical && Raised.bWasCritical && Clean.DealtToHealth > 0.0f))
		{
			return;
		}
		Test.TestTrue(FString::Printf(TEXT("crit_multiplier is asked for, so the striker holding the stack critically "
										   "strikes for more: %.1f against %.1f"),
									  Raised.DealtToHealth, Clean.DealtToHealth),
					  Raised.DealtToHealth > Clean.DealtToHealth * 1.2f);
	}

	// ------------------------------------------------------------------------------------------------------------------
	// THE RAVAGER TREE REWORK OF 2026-11-24: the six stats its rows grant that code reads by name, and the three stats
	// its rows scale by the enemies within reach. Each probe grants the stat and asserts the reading code's answer
	// changes; the control is the same reading without it.
	// ------------------------------------------------------------------------------------------------------------------

	/** A flat row scaled by the enemies within `ReachMetres`, the shape Thronged and Long Hold carry. */
	FCataclysmStatModifier RavagerReworkFlatPerEnemy(float Value, float ReachMetres)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::PassiveKeystone;
		Row.Value = Value;
		Row.Scale = ECataclysmStatScale::PerEnemyInReach;
		Row.ScaleStep = 1.0f;
		Row.ReachMetres = ReachMetres;
		return Row;
	}

	/**
	 * A creature on the players' side, for a probe whose reading counts the enemies near it: the walk measures from an
	 * `ACataclysmCharacterBase` avatar and refuses a bare actor, which `ProbeScaledFervourPerEnemyInReach` says. With a
	 * Fervour pool of a hundred, half full, and ten thousand health, half of it.
	 */
	ACataclysmEnemyCharacter* RavagerReworkHolder(FAutomationTestBase& Test, UWorld* World)
	{
		ACataclysmEnemyCharacter* Holder =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("a character to hold the line"), Holder))
		{
			return nullptr;
		}
		Holder->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		Holder->SetAttackDamage(0.0f);
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent());
		if (!Test.TestNotNull(TEXT("with an ability system"), System))
		{
			return nullptr;
		}
		System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Holder));
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 50.0f);
		System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 10000.0f);
		System->SetNumericAttributeBase(Vital::GetHealthAttribute(), 5000.0f);
		return Holder;
	}

	/** A hostile creature a metre from the origin, to stand near a holder. */
	ACataclysmEnemyCharacter* RavagerReworkCreatureNear(FAutomationTestBase& Test, UWorld* World)
	{
		ACataclysmEnemyCharacter* Creature =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(1 * M, 0, 0), FRotator::ZeroRotator);
		if (Test.TestNotNull(TEXT("a hostile creature to stand near"), Creature))
		{
			Creature->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		}
		return Creature;
	}

	/** A self buff granted in the Ultimate slot, which states the slot's Fervour cost. */
	UCataclysmSelfBuffSkill* RavagerReworkUltimateOn(UCataclysmAbilitySystemComponent* System, AActor* Owner)
	{
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
			UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Ultimate, /*Level=*/100, Owner);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		return Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
	}

	/**
	 * `armor_overwhelm_halved`, read by `UCataclysmDamageCalculation::Resolve` at the armour step. Ironhide's second
	 * row. 800 armour at tier 1 removes half a 1,000 blow; 10 points of Overwhelm leave 40% (600) without the flag and
	 * 45% (550) with it.
	 */
	void ProbeArmorOverwhelmHalved(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		Defender.AbilitySystem->SetNumericAttributeBase(Combat::GetArmorAttribute(), 800.0f);
		const auto Landed = [&Defender]()
		{
			FCataclysmIncomingHit Hit;
			Hit.Damage = 1000.0f;
			Hit.DamageType = FName(TEXT("Demonic"));
			Hit.OverwhelmPoints = 10.0f;
			return UCataclysmDamageCalculation::Resolve(Hit, Defender.AbilitySystem, /*Tier=*/1, 100.0f, 100.0f)
				.DealtToHealth;
		};
		const float Plain = Landed();
		GrantFlat(Defender.Actor, UCataclysmDamageCalculation::ArmorOverwhelmHalvedStat, 1.0f);
		const float Held = Landed();
		Test.TestEqual(TEXT("armor_overwhelm_halved: control, 10 points of Overwhelm leave 600"), Plain, 600.0f, 0.01f);
		Test.TestEqual(TEXT("and with it they take half as many points, 550, so Resolve really reads it"), Held, 550.0f,
					   0.01f);
	}

	/**
	 * `ultimate_fervour_cost_reduction`, read by `UCataclysmGameplayAbility::FervourCostFor`. Thronged's row, UNSCALED
	 * here: the exemption is about the reader, and `ProbeScaledUltimateFervourCostReduction` measures the scale.
	 */
	void ProbeUltimateFervourCostReduction(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Caster(World, FVector::ZeroVector);
		Caster.Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
		UCataclysmSelfBuffSkill* Ultimate = RavagerReworkUltimateOn(Caster.AbilitySystem, Caster.Actor);
		if (!Test.TestNotNull(TEXT("ultimate_fervour_cost_reduction: an Ultimate"), Ultimate))
		{
			return;
		}
		const float Plain = Ultimate->FervourCostFor(Caster.AbilitySystem);
		GrantFlat(Caster.Actor, UCataclysmGameplayAbility::UltimateFervourCostReductionStat, 5.0f);
		const float Held = Ultimate->FervourCostFor(Caster.AbilitySystem);
		if (!Test.TestTrue(TEXT("ultimate_fervour_cost_reduction: the Ultimate costs Fervour"), Plain > 5.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("and five less with the stat, so FervourCostFor really reads it"), Held, Plain - 5.0f,
					   0.001f);
	}

	/**
	 * The same, SCALED BY THE ENEMIES WITHIN FOUR METRES, as Thronged's row is. A creature on the players' side holds
	 * the line; a hostile one a metre off takes five off the cost.
	 */
	void ProbeScaledUltimateFervourCostReduction(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		UCataclysmSelfBuffSkill* Ultimate = System ? RavagerReworkUltimateOn(System, Holder) : nullptr;
		if (!Test.TestNotNull(TEXT("ultimate_fervour_cost_reduction by the enemies near: an Ultimate"), Ultimate))
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.FindOrAdd(FName(UCataclysmGameplayAbility::UltimateFervourCostReductionStat)).Modifiers =
			{RavagerReworkFlatPerEnemy(5.0f, 4.0f)};
		System->SetStatInputs(MoveTemp(Inputs));
		const float Alone = Ultimate->FervourCostFor(System);
		if (!RavagerReworkCreatureNear(Test, World))
		{
			return;
		}
		const float Crowded = Ultimate->FervourCostFor(System);
		Test.TestEqual(FString::Printf(TEXT("ultimate_fervour_cost_reduction is asked with the enemies near, so one "
											"enemy takes five off: %.2f against %.2f"), Crowded, Alone),
					   Crowded, Alone - 5.0f, 0.001f);
	}

	/**
	 * `fervour_decay_grace_seconds`, read by `UCataclysmFervour::DecayStep`. Stoked. Four seconds after contact, past
	 * the starting node's three, the bar decays without it and holds with six seconds added.
	 */
	void ProbeFervourDecayGraceSeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		const auto AfterFourSeconds = [&](float GraceSeconds)
		{
			TMap<FName, float> Stats = {{FName(UCataclysmFervour::DecayPerSecondStat), 5.0f},
										{FName(UCataclysmFervour::DecayGraceMetresStat), 4.0f}};
			if (GraceSeconds > 0.0f)
			{
				Stats.Add(FName(UCataclysmFervour::DecayGraceSecondsStat), GraceSeconds);
			}
			GrantFlats(Holder, Stats);
			System->SetNumericAttributeBase(Pool, 50.0f);
			System->NoteEnemyInReach();
			World->TimeSeconds += 4.0f;
			UCataclysmFervour::DecayStep(Holder, 1.0f);
			return System->GetNumericAttribute(Pool);
		};
		const float Plain = AfterFourSeconds(0.0f);
		const float Held = AfterFourSeconds(6.0f);
		Test.TestEqual(TEXT("fervour_decay_grace_seconds: control, four seconds out the bar decays by five"), Plain,
					   45.0f, 0.001f);
		Test.TestEqual(TEXT("and with six seconds added it holds, so DecayStep really reads it"), Held, 50.0f, 0.001f);
	}

	/**
	 * `health_restored_on_fervour_full`, read by `UCataclysmFervour::RestoreHealthOnFervourFull`. Second Wind. A
	 * fighter at half of ten thousand is restored 1,600 by 16%, and nothing without it.
	 */
	void ProbeHealthRestoredOnFervourFull(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		Fighter.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), TargetHealthPool * 0.5f);
		const float Plain = UCataclysmFervour::RestoreHealthOnFervourFull(Fighter.AbilitySystem);
		GrantFlat(Fighter.Actor, UCataclysmFervour::HealthRestoredOnFullStat, 16.0f);
		const float Held = UCataclysmFervour::RestoreHealthOnFervourFull(Fighter.AbilitySystem);
		Test.TestEqual(TEXT("health_restored_on_fervour_full: control, nothing is restored without it"), Plain, 0.0f);
		Test.TestEqual(TEXT("and 16% of ten thousand with it, so RestoreHealthOnFervourFull really reads it"), Held,
					   1600.0f, 0.01f);
	}

	/**
	 * `attack_speed_reduction_suppressed`, read by `UCataclysmBasicAttack::AttackSpeedAfterSlows`. Relentless. A line
	 * of one a second carrying -50% swings every two seconds without it and every one with it.
	 */
	void ProbeAttackSpeedReductionSuppressed(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Swinger(World, /*AttackDamage=*/100.0f);
		Swinger.AbilitySystem->SetNumericAttributeBase(Combat::GetAttackSpeedAttribute(), 1.0f);
		const auto Gap = [&Swinger](bool bHeld)
		{
			FCataclysmStatModifier Slower;
			Slower.Bucket = ECataclysmStatBucket::Increased;
			Slower.Source = ECataclysmModifierSource::Enchantment;
			Slower.Value = -50.0f;
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Speed = Inputs.FindOrAdd(FName(TEXT("attack_speed")));
			Speed.Base = 1.0f;
			Speed.Modifiers = {Slower};
			if (bHeld)
			{
				FCataclysmStatModifier Flag;
				Flag.Bucket = ECataclysmStatBucket::Flat;
				Flag.Source = ECataclysmModifierSource::PassiveKeystone;
				Flag.Value = 1.0f;
				Inputs.FindOrAdd(FName(UCataclysmBasicAttack::AttackSpeedReductionSuppressedStat)).Modifiers = {Flag};
			}
			Swinger.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
			return UCataclysmBasicAttack::SecondsBetweenSwingsFor(Swinger.AbilitySystem);
		};
		const float Plain = Gap(false);
		const float Held = Gap(true);
		Test.TestEqual(TEXT("attack_speed_reduction_suppressed: control, -50% swings every two seconds"), Plain, 2.0f,
					   0.001f);
		Test.TestEqual(TEXT("and with it every second, so AttackSpeedAfterSlows really reads it"), Held, 1.0f, 0.001f);
	}

	/**
	 * `cripple_and_weaken_spread_on_death_metres`, read by `UCataclysmDebuffs::PassCrippleAndWeakenOnDeath`. Deeper
	 * Hurt. A Cripple the holder laid on a body passes to the creature two metres off only with the stat.
	 */
	void ProbeCrippleAndWeakenSpreadOnDeath(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector(0, 0, 40 * M));
		FScopedSwinger Dying(World, FVector::ZeroVector);
		FScopedSwinger Beside(World, FVector(2 * M, 0, 0));
		const FCataclysmAilmentKind* Cripple = UCataclysmAilments::KindNamed(TEXT("Cripple"));
		if (!Test.TestTrue(TEXT("cripple_and_weaken_spread_on_death_metres: the body carries the holder's Cripple"),
						   Cripple && UCataclysmAilments::Apply(Holder.Actor, Dying.Actor, *Cripple, 1.0f)))
		{
			return;
		}
		UCataclysmSkillEffects::MarkDead(Dying.Actor);
		const int32 Plain = UCataclysmDebuffs::PassCrippleAndWeakenOnDeath(Dying.Actor);
		GrantFlat(Holder.Actor, UCataclysmDebuffs::SpreadOnDeathMetresStat, 6.0f);
		const int32 Held = UCataclysmDebuffs::PassCrippleAndWeakenOnDeath(Dying.Actor);
		Test.TestEqual(TEXT("cripple_and_weaken_spread_on_death_metres: control, nothing passes without it"), Plain, 0);
		Test.TestEqual(TEXT("and the Cripple passes with it, so PassCrippleAndWeakenOnDeath really reads it"), Held, 1);
	}

	/**
	 * `area_of_effect`, SCALED BY THE ENEMIES WITHIN FOUR METRES, asked by
	 * `UCataclysmSkillEffects::AsMultiplierForSkill` through `StatForSkill`. Reach: "+1% increased Area of Effect per
	 * point for each enemy within 4 metres". A self buff on a creature of the players' side reads 1 alone and 1.5 with
	 * one hostile creature a metre off, at 50% increased an enemy.
	 */
	void ProbeScaledAreaOfEffect(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
			UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support, /*Level=*/1, Holder);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSelfBuffSkill* Skill = Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Test.TestNotNull(TEXT("area_of_effect by the enemies near: a skill"), Skill))
		{
			return;
		}
		ScaledBy(Holder, TEXT("area_of_effect"), 50.0f, ECataclysmStatScale::PerEnemyInReach, /*Base=*/100.0f,
				 /*ReachMetres=*/4.0f);
		const float Alone = Skill->AreaOfEffectMultiplier();
		if (!RavagerReworkCreatureNear(Test, World))
		{
			return;
		}
		const float Crowded = Skill->AreaOfEffectMultiplier();
		Test.TestEqual(TEXT("area_of_effect by the enemies near: control, alone the skill's area is unchanged"), Alone,
					   1.0f, 0.001f);
		Test.TestEqual(TEXT("and one enemy within four metres widens it by half, so it is asked with the count"),
					   Crowded, 1.5f, 0.001f);
	}

	/**
	 * `health_restored_on_kill_at_no_cost`, SCALED BY THE ENEMIES WITHIN FOUR METRES, asked by
	 * `UCataclysmFervour::RestoreHealthOnKillAtNoCost` through `StatForSkill`. Long Hold: "Killing an enemy restores 1%
	 * of your maximum health for each enemy within 4 metres of you." Alone a kill restores nothing; with one enemy near,
	 * 1% of ten thousand.
	 */
	void ProbeScaledHealthRestoredOnKill(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.FindOrAdd(FName(UCataclysmFervour::HealthRestoredOnKillAtNoCostStat)).Modifiers =
			{RavagerReworkFlatPerEnemy(1.0f, 4.0f)};
		System->SetStatInputs(MoveTemp(Inputs));
		const float Alone = UCataclysmFervour::RestoreHealthOnKillAtNoCost(System);
		if (!RavagerReworkCreatureNear(Test, World))
		{
			return;
		}
		const float Crowded = UCataclysmFervour::RestoreHealthOnKillAtNoCost(System);
		Test.TestEqual(TEXT("health_restored_on_kill_at_no_cost by the enemies near: control, alone nothing"), Alone,
					   0.0f, 0.001f);
		Test.TestEqual(TEXT("and with one enemy near, 1% of ten thousand, so it is asked with the count"), Crowded,
					   100.0f, 0.01f);
	}

	/**
	 * `fervour_per_kill` scaled by the enemies within 8 metres, read by `UCataclysmFervour::GainOnOwnKill`: the Soul
	 * Collector's Thinning the Herd, the Death trees' slice C4a (2026-11-25). ONE CHARACTER, a flat row of 1 for each
	 * enemy within 8 metres. THE CONTROL IS THE SAME CHARACTER ALONE: a kill pays nothing. With one creature near, 1.
	 */
	void ProbeScaledFervourPerKill(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.FindOrAdd(FName(UCataclysmFervour::PerKillStat)).Modifiers = {RavagerReworkFlatPerEnemy(1.0f, 8.0f)};
		System->SetStatInputs(MoveTemp(Inputs));
		const float Alone = UCataclysmFervour::GainOnOwnKill(System, nullptr);
		if (!RavagerReworkCreatureNear(Test, World))
		{
			return;
		}
		const float Crowded = UCataclysmFervour::GainOnOwnKill(System, nullptr);
		Test.TestEqual(TEXT("fervour_per_kill by the enemies near: control, alone a kill pays nothing"), Alone, 0.0f,
					   0.001f);
		Test.TestEqual(TEXT("and with one enemy near it pays 1, so it is asked with the count"), Crowded, 1.0f, 0.001f);
	}

	// ------------------------------------------------------------------------
	// THE MASOCHIST TREE REWORK'S TWO SCALED VOW CLAUSES, approved by the project
	// owner on 2026-11-24. Each grants a flat row scaled by the Fervour held, the
	// shape the shipped rows carry, and moves the pool.
	// ------------------------------------------------------------------------

	/** A flat row on one stat, scaled by the Fervour held in steps of `Step`. */
	void FlatPerFervourHeld(FScopedFighter& Who, const TCHAR* Stat, float Value, float Step, float Base)
	{
		FCataclysmStatModifier PerFervour;
		PerFervour.Bucket = ECataclysmStatBucket::Flat;
		PerFervour.Source = ECataclysmModifierSource::PassiveKeystone;
		PerFervour.Value = Value;
		PerFervour.Scale = ECataclysmStatScale::PerPointOfClassResourceHeld;
		PerFervour.ScaleStep = Step;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
		Line.Base = Base;
		Line.Modifiers = {PerFervour};
		Who.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
	}

	/**
	 * `retaliation_radius_metres`, scaled by the Fervour held, asked by
	 * `UCataclysmRetaliation::RadiusMetresFor`. Reprisal Wave: "Your retaliation
	 * damage strikes every enemy within 4 metres, not only the one that hit you,
	 * and 1 metre further for every 25 Fervour you hold." The option's 4 metres
	 * as the base and a flat 1 per 25: 4 on an empty pool, 8 on a full 100.
	 */
	void ProbeScaledRetaliationRadius(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Defender);
		FlatPerFervourHeld(Defender, UCataclysmRetaliation::RadiusMetresStat, 1.0f, 25.0f, /*Base=*/4.0f);

		Test.TestEqual(TEXT("retaliation_radius_metres on an empty pool: the 4 metres alone"),
					   UCataclysmRetaliation::RadiusMetresFor(Defender.AbilitySystem), 4.0f, 0.001f);
		Defender.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
		Test.TestEqual(TEXT("retaliation_radius_metres is asked for, so 100 Fervour held adds 4 metres: 8"),
					   UCataclysmRetaliation::RadiusMetresFor(Defender.AbilitySystem), 8.0f, 0.001f);
	}

	/**
	 * `carnage_stack_seconds`, scaled by the Fervour held, asked by
	 * `UCataclysmStacks::CarnageExtraSeconds` when a Carnage stack is granted.
	 * Carnivore: "each stack lasts 1 second longer for every 10 Fervour you
	 * hold". A flat 1 per 10 on a pool holding 80: 8 seconds longer, so a kill's
	 * stack -- granted above 75 Fervour -- is still held 15.9 seconds on and gone
	 * at 16.1, where Carnage's own 8 seconds would have ended it.
	 */
	void ProbeCarnageStackSeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Killer(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Killer);
		Killer.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 80.0f);
		Test.TestEqual(TEXT("carnage_stack_seconds with nothing recorded: no extra seconds"),
					   UCataclysmStacks::CarnageExtraSeconds(Killer.AbilitySystem), 0.0f, 0.001f);

		FlatPerFervourHeld(Killer, UCataclysmStacks::CarnageStackSecondsStat, 1.0f, 10.0f, /*Base=*/0.0f);
		Test.TestEqual(TEXT("carnage_stack_seconds is asked for, so 80 Fervour held is 8 seconds more"),
					   UCataclysmStacks::CarnageExtraSeconds(Killer.AbilitySystem), 8.0f, 0.001f);

		if (!Test.TestTrue(TEXT("set-up: a kill above 75 Fervour grants a stack of Carnage"),
						   UCataclysmStacks::NoteEnemyKilled(Killer.Actor)))
		{
			return;
		}
		const float Window = UCataclysmStacks::WindowSecondsFor(ECataclysmStackKind::Carnage);
		World->TimeSeconds += Window + 7.9f;
		Test.TestEqual(TEXT("carnage_stack_seconds reaches the stack: it is held 15.9 seconds on"),
					   UCataclysmStacks::Held(Killer.AbilitySystem, ECataclysmStackKind::Carnage), 1);
		World->TimeSeconds += 0.2f;
		Test.TestEqual(TEXT("and gone at 16.1"),
					   UCataclysmStacks::Held(Killer.AbilitySystem, ECataclysmStackKind::Carnage), 0);
	}

	// ------------------------------------------------------------------------
	// THE SOUL COLLECTOR'S SIPHON, the Death trees' slice C2 (2026-11-25). Each probe gives a holder on the players'
	// team the Siphon's radius and one more of its stats, puts a hostile creature a metre away, and asks the reader
	// in `FCataclysmSiphon` with and without the stat.
	// ------------------------------------------------------------------------

	/** A flat row of `Value`, scaled by `Scale` in steps of `Step` when a scale is given. */
	FCataclysmStatModifier SiphonRow(float Value, ECataclysmStatScale Scale = ECataclysmStatScale::Fixed,
									 float Step = 0.0f, ECataclysmStatBucket Bucket = ECataclysmStatBucket::Flat)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = Bucket;
		Row.Source = ECataclysmModifierSource::PassiveKeystone;
		Row.Value = Value;
		Row.Scale = Scale;
		Row.ScaleStep = Step;
		return Row;
	}

	/** REPLACES `Holder`'s stat lines with these rows, each line on a base of nought. */
	void SiphonLines(ACataclysmEnemyCharacter* Holder, const TArray<TPair<FName, FCataclysmStatModifier>>& Rows)
	{
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<FName, FCataclysmStatModifier>& Each : Rows)
		{
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(Each.Key);
			Line.Base = 0.0f;
			Line.Modifiers.Add(Each.Value);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** The Siphon's 6 metres, the keystone's row. */
	TPair<FName, FCataclysmStatModifier> SiphonSixMetres()
	{
		return TPair<FName, FCataclysmStatModifier>(FName(FCataclysmSiphon::RadiusStat), SiphonRow(6.0f));
	}

	/** One of the Siphon's stats at `Value`. */
	TPair<FName, FCataclysmStatModifier> SiphonStat(const TCHAR* Stat, float Value)
	{
		return TPair<FName, FCataclysmStatModifier>(FName(Stat), SiphonRow(Value));
	}

	/** One regeneration step of the holder's Siphon, after a quarter of a second has passed. */
	int32 SiphonStep(UWorld* World, ACataclysmEnemyCharacter* Holder)
	{
		World->TimeSeconds += UCataclysmRegeneration::StepSeconds;
		return FCataclysmSiphon::Step(Holder, UCataclysmRegeneration::StepSeconds);
	}

	/** `siphon_radius_metres`, read by `FCataclysmSiphon::Step`: with 6 metres a creature a metre away is in it. */
	void ProbeSiphonRadius(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		if (!Holder || !RavagerReworkCreatureNear(Test, World))
		{
			return;
		}
		SiphonLines(Holder, {});
		const int32 Plain = SiphonStep(World, Holder);
		SiphonLines(Holder, {SiphonSixMetres()});
		const int32 Held = SiphonStep(World, Holder);
		Test.TestEqual(TEXT("siphon_radius_metres: control, nobody is in a Siphon of nothing"), Plain, 0);
		Test.TestEqual(TEXT("and with 6 metres the creature a metre away is in it, so Step really reads it"), Held, 1);
	}

	/** `siphon_enemies_deal_less_percent`, read by `FCataclysmSiphon::Step` and `DealLessPercentOn`. */
	void ProbeSiphonEnemiesDealLess(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		ACataclysmEnemyCharacter* Creature = Holder ? RavagerReworkCreatureNear(Test, World) : nullptr;
		if (!Creature)
		{
			return;
		}
		SiphonLines(Holder, {SiphonSixMetres()});
		SiphonStep(World, Holder);
		const float Plain = UCataclysmDebuffs::DealLessPercentOn(Creature->GetAbilitySystemComponent());
		SiphonLines(Holder, {SiphonSixMetres(), SiphonStat(FCataclysmSiphon::EnemiesDealLessStat, 10.0f)});
		SiphonStep(World, Holder);
		const float Held = UCataclysmDebuffs::DealLessPercentOn(Creature->GetAbilitySystemComponent());
		Test.TestEqual(TEXT("siphon_enemies_deal_less_percent: control, a member deals no less without it"), Plain,
					   0.0f, 0.001f);
		Test.TestEqual(TEXT("and 10% less with it, so the Siphon's step really reads it"), Held, 10.0f, 0.001f);
	}

	/** `siphon_enemy_slow_percent`, read by `FCataclysmSiphon::Step` through Ground Down's record. */
	void ProbeSiphonEnemySlow(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		ACataclysmEnemyCharacter* Creature = Holder ? RavagerReworkCreatureNear(Test, World) : nullptr;
		if (!Creature)
		{
			return;
		}
		SiphonLines(Holder, {SiphonSixMetres()});
		SiphonStep(World, Holder);
		const float Plain = Creature->GroundDownMultiplier();
		SiphonLines(Holder, {SiphonSixMetres(), SiphonStat(FCataclysmSiphon::SlowStat, 9.0f)});
		SiphonStep(World, Holder);
		const float Held = Creature->GroundDownMultiplier();
		Test.TestEqual(TEXT("siphon_enemy_slow_percent: control, a member is not slowed without it"), Plain, 1.0f,
					   0.001f);
		Test.TestEqual(TEXT("and slowed 9% with it, so the Siphon's step really reads it"), Held, 0.91f, 0.001f);
	}

	/** `siphon_linger_seconds`, read by `FCataclysmSiphon::Step`: a member that stepped out stays for the linger. */
	void ProbeSiphonLinger(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		ACataclysmEnemyCharacter* Creature = Holder ? RavagerReworkCreatureNear(Test, World) : nullptr;
		if (!Creature)
		{
			return;
		}
		const FVector Near(1 * M, 0, 0);
		const FVector Far(20 * M, 0, 0);
		SiphonLines(Holder, {SiphonSixMetres()});
		SiphonStep(World, Holder);
		Creature->SetActorLocation(Far);
		const int32 Plain = SiphonStep(World, Holder);
		Creature->SetActorLocation(Near);
		SiphonLines(Holder, {SiphonSixMetres(), SiphonStat(FCataclysmSiphon::LingerStat, 2.0f)});
		SiphonStep(World, Holder);
		Creature->SetActorLocation(Far);
		const int32 Held = SiphonStep(World, Holder);
		Test.TestEqual(TEXT("siphon_linger_seconds: control, a creature that steps out is out at once"), Plain, 0);
		Test.TestEqual(TEXT("and with 2 seconds it stays a quarter of a second later, so the step really reads it"),
					   Held, 1);
	}

	/** `siphon_drain_weapon_percent`, read by `FCataclysmSiphon::DrainOnce`. */
	void ProbeSiphonDrain(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		if (!Holder || !RavagerReworkCreatureNear(Test, World))
		{
			return;
		}
		Holder->SetAttackDamage(100.0f);
		SiphonLines(Holder, {SiphonSixMetres()});
		SiphonStep(World, Holder);
		const float Plain = FCataclysmSiphon::DrainOnce(Holder);
		SiphonLines(Holder, {SiphonSixMetres(), SiphonStat(FCataclysmSiphon::DrainStat, 10.0f)});
		const float Held = FCataclysmSiphon::DrainOnce(Holder);
		Test.TestEqual(TEXT("siphon_drain_weapon_percent: control, no damage without it"), Plain, 0.0f, 0.001f);
		Test.TestTrue(TEXT("and Death damage to the member with it, so DrainOnce really reads it"), Held > 0.0f);
	}

	/** `siphon_necrosis_chance`, read by `FCataclysmSiphon::NecrosisOnce` for a member in for 3 seconds. */
	void ProbeSiphonNecrosisChance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		if (!Holder || !RavagerReworkCreatureNear(Test, World))
		{
			return;
		}
		SiphonLines(Holder, {SiphonSixMetres()});
		SiphonStep(World, Holder);
		World->TimeSeconds += FCataclysmSiphon::NecrosisAfterSeconds + 0.5f;
		const int32 Plain = FCataclysmSiphon::NecrosisOnce(Holder);
		SiphonLines(Holder, {SiphonSixMetres(), SiphonStat(FCataclysmSiphon::NecrosisChanceStat, 100.0f)});
		const int32 Held = FCataclysmSiphon::NecrosisOnce(Holder);
		Test.TestEqual(TEXT("siphon_necrosis_chance: control, nobody is given Necrosis without it"), Plain, 0);
		Test.TestEqual(TEXT("and a member in for 3.5 seconds is, at 100, so NecrosisOnce really reads it"), Held, 1);
	}

	/** `siphon_life_percent`, read by `FCataclysmSiphon::LifeOnce`: 2% of ten thousand. */
	void ProbeSiphonLife(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UAbilitySystemComponent* System = Holder ? Holder->GetAbilitySystemComponent() : nullptr;
		if (!System)
		{
			return;
		}
		SiphonLines(Holder, {SiphonSixMetres()});
		const float Plain = FCataclysmSiphon::LifeOnce(System);
		SiphonLines(Holder, {SiphonSixMetres(), SiphonStat(FCataclysmSiphon::LifeStat, 2.0f)});
		const float Held = FCataclysmSiphon::LifeOnce(System);
		Test.TestEqual(TEXT("siphon_life_percent: control, nothing is restored without it"), Plain, 0.0f, 0.001f);
		Test.TestEqual(TEXT("and 2% of ten thousand with it, so LifeOnce really reads it"), Held, 200.0f, 0.01f);
	}

	/**
	 * `siphon_drain_weapon_percent` scaled by the Fervour held: Hungering Siphon's shape, 0.5% of weapon damage a second
	 * for every 5 Fervour (issue #2951). THE CONTROL IS THE SAME HOLDER AT NO FERVOUR, which deals nothing.
	 */
	void ProbeScaledSiphonDrain(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UAbilitySystemComponent* System = Holder ? Holder->GetAbilitySystemComponent() : nullptr;
		if (!System || !RavagerReworkCreatureNear(Test, World))
		{
			return;
		}
		Holder->SetAttackDamage(100.0f);
		SiphonLines(Holder, {SiphonSixMetres(),
							 TPair<FName, FCataclysmStatModifier>(
								 FName(FCataclysmSiphon::DrainStat),
								 SiphonRow(0.5f, ECataclysmStatScale::PerPointOfClassResourceHeld, 5.0f))});
		SiphonStep(World, Holder);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);
		const float Empty = FCataclysmSiphon::DrainOnce(Holder);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
		const float Holding = FCataclysmSiphon::DrainOnce(Holder);
		Test.TestEqual(TEXT("siphon_drain_weapon_percent by the Fervour held: control, nothing at none"), Empty, 0.0f,
					   0.001f);
		Test.TestTrue(TEXT("and damage at 100, so it is asked with the holder's state"), Holding > 0.0f);
	}

	/** `siphon_radius_metres` scaled by the Fervour held: Pall of Souls' shape, 100% more radius at 50 Fervour. */
	void ProbeScaledSiphonRadius(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UAbilitySystemComponent* System = Holder ? Holder->GetAbilitySystemComponent() : nullptr;
		if (!System)
		{
			return;
		}
		SiphonLines(Holder, {SiphonSixMetres(),
							 TPair<FName, FCataclysmStatModifier>(
								 FName(FCataclysmSiphon::RadiusStat),
								 SiphonRow(100.0f, ECataclysmStatScale::PerPointOfClassResourceHeld, 50.0f,
										   ECataclysmStatBucket::Increased))});
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);
		const float Empty = FCataclysmSiphon::RadiusMetresOf(System);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 50.0f);
		const float Holding = FCataclysmSiphon::RadiusMetresOf(System);
		Test.TestEqual(TEXT("siphon_radius_metres by the Fervour held: control, 6 metres at none"), Empty, 6.0f,
					   0.001f);
		Test.TestEqual(TEXT("and 12 at 50, so it is asked with the holder's state"), Holding, 12.0f, 0.001f);
	}

	/** `siphon_life_percent` scaled by the enemies in the Siphon: Life Siphon's shape. */
	void ProbeScaledSiphonLife(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UAbilitySystemComponent* System = Holder ? Holder->GetAbilitySystemComponent() : nullptr;
		if (!System || !RavagerReworkCreatureNear(Test, World))
		{
			return;
		}
		SiphonLines(Holder, {SiphonSixMetres(),
							 TPair<FName, FCataclysmStatModifier>(
								 FName(FCataclysmSiphon::LifeStat),
								 SiphonRow(1.0f, ECataclysmStatScale::PerEnemyInSiphon, 1.0f))});
		const float Alone = FCataclysmSiphon::LifeOnce(System);
		SiphonStep(World, Holder);
		const float WithOne = FCataclysmSiphon::LifeOnce(System);
		Test.TestEqual(TEXT("siphon_life_percent by the enemies in the Siphon: control, nothing before the step"),
					   Alone, 0.0f, 0.001f);
		Test.TestEqual(TEXT("and 1% of ten thousand with one in it, so it is asked with the count"), WithOne, 100.0f,
					   0.01f);
	}

	// DECLARED HERE, AHEAD OF THE TABLE, because they are defined further down. Found by the Death trees' slice C6b4
	// (2026-11-25): slice C6a's `ProbeScaledProjectileCount` was named in the table before its definition, which no
	// window had yet compiled.
	void ProbeScaledProjectileCount(FAutomationTestBase& Test);
	void ProbeScaledDotDamage(FAutomationTestBase& Test);
	void ProbeScaledMinionAttackSpeed(FAutomationTestBase& Test);
	// AND THE FINISHING OF THE DEATH CATACLYSM'S SLICE C (2026-11-26), defined beside the detonation probes.
	void ProbeScaledMinionDetonationDamage(FAutomationTestBase& Test);

	/**
	 * `fervour_drain_per_second`, scaled by debuffs carried, asked by `FCataclysmBerserkerStates::DrainStep`. Added
	 * 2026-11-25 for Warmonger, which scales it by enemies within 4 metres; any scale proves the ask.
	 */
	void ProbeScaledFervourDrainPerSecond(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		ScaledBy(Holder, TEXT("fervour_drain_per_second"), 1.0f, ECataclysmStatScale::PerDebuffCarried, /*Base=*/1.0f);
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();

		System->SetNumericAttributeBase(Pool, 50.0f);
		FCataclysmBerserkerStates::DrainStep(Holder, 1.0f);
		const float Clean = 50.0f - System->GetNumericAttribute(Pool);
		GiveTwoDebuffs(Holder);
		System->SetNumericAttributeBase(Pool, 50.0f);
		FCataclysmBerserkerStates::DrainStep(Holder, 1.0f);
		const float Carrying = 50.0f - System->GetNumericAttribute(Pool);

		Test.TestTrue(FString::Printf(TEXT("fervour_drain_per_second is asked for, so debuffs raise the step's drain: "
										   "%.3f against %.3f"),
									  Carrying, Clean),
					  Carrying > Clean + 0.0001f);
	}

	/**
	 * `trap_trigger_radius`, scaled by debuffs carried, asked by `ACataclysmMinion::SkillTrapTriggerRadiusCmFor`. Added
	 * 2026-11-25 for Support Network, which scales it by gadgets active from 4 points; any scale proves the ask.
	 */
	void ProbeScaledTrapTriggerRadius(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		if (!Holder)
		{
			return;
		}
		ScaledBy(Holder, ACataclysmMinion::TrapTriggerRadiusStat, 50.0f, ECataclysmStatScale::PerDebuffCarried,
				 /*Base=*/0.0f);
		FGameplayTagContainer TrapTags;
		TrapTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Type.Trap")));

		const float Clean = ACataclysmMinion::SkillTrapTriggerRadiusCmFor(Holder, TrapTags);
		GiveTwoDebuffs(Holder);
		const float Carrying = ACataclysmMinion::SkillTrapTriggerRadiusCmFor(Holder, TrapTags);

		Test.TestEqual(TEXT("trap_trigger_radius with no debuff carried: the radius as it stands"), Clean,
					   ACataclysmMinion::SkillTrapTriggerRadiusCm, 0.01f);
		Test.TestEqual(TEXT("trap_trigger_radius is asked for, so two debuffs at 50% each double the radius"), Carrying,
					   2.0f * ACataclysmMinion::SkillTrapTriggerRadiusCm, 0.01f);
	}

	// ------------------------------------------------------------------------
	// THE SHADOW'S LAST VOWS AND EVER MOVING, the Death line's finishing slice E (2026-11-26). Each probe gives a holder
	// on the players' team the row and asks the reader in `UCataclysmShadowImages` or `UCataclysmDamageCalculation`
	// with and without it. Above the three tables, which all name them.
	// ------------------------------------------------------------------------

	/** `afterimage_repeats_your_next_attack`, read by `UCataclysmShadowImages::LeaveAfterimage` (Afterimage). */
	void ProbeAfterimage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		if (!Holder)
		{
			return;
		}
		const FGameplayTagContainer MovementTags;
		SiphonLines(Holder, {});
		const bool bPlain = UCataclysmShadowImages::LeaveAfterimage(Holder, FVector::ZeroVector, MovementTags) != nullptr;
		SiphonLines(Holder, {SiphonStat(UCataclysmShadowImages::AfterimageStat, 1.0f)});
		const bool bHeld = UCataclysmShadowImages::LeaveAfterimage(Holder, FVector::ZeroVector, MovementTags) != nullptr;
		Test.TestFalse(TEXT("afterimage_repeats_your_next_attack: control, a movement skill leaves no shadow without it"),
					   bPlain);
		Test.TestTrue(TEXT("and with it one is left, so LeaveAfterimage really reads it"), bHeld);
	}

	/**
	 * `shadow_clone_every_elite_kills` (`bEvery`) or `shadow_clone_seconds`, read by
	 * `UCataclysmShadowImages::NoteKillForShadowClone` (Shadow Clone). An Elite's kill with every 1 and 5 seconds makes a
	 * clone at once; the same kill with the probed row at nought makes none.
	 */
	void ProbeShadowClone(FAutomationTestBase& Test, bool bEvery)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		ACataclysmEnemyCharacter* Elite = RavagerReworkCreatureNear(Test, World);
		if (!Holder || !Elite)
		{
			return;
		}
		Elite->RarityStep = 1;
		const auto Lines = [Holder](float Every, float Seconds)
		{
			SiphonLines(Holder, {SiphonStat(UCataclysmShadowImages::CloneEveryEliteKillsStat, Every),
								 SiphonStat(UCataclysmShadowImages::CloneSecondsStat, Seconds)});
		};
		Lines(bEvery ? 0.0f : 1.0f, bEvery ? 5.0f : 0.0f);
		const bool bPlain = UCataclysmShadowImages::NoteKillForShadowClone(Holder, Elite) != nullptr;
		Lines(1.0f, 5.0f);
		const ACataclysmShadowImage* Clone = UCataclysmShadowImages::NoteKillForShadowClone(Holder, Elite);
		const TCHAR* Stat = bEvery ? UCataclysmShadowImages::CloneEveryEliteKillsStat
								   : UCataclysmShadowImages::CloneSecondsStat;
		Test.TestFalse(*FString::Printf(TEXT("%s: control, at nought an Elite's kill leaves no clone"), Stat), bPlain);
		if (Test.TestNotNull(*FString::Printf(TEXT("%s: and with it one is left, so NoteKillForShadowClone reads it"),
											  Stat), Clone))
		{
			Test.TestEqual(TEXT("for the 5 seconds its row says"), Clone->ExpiresAtSeconds - World->GetTimeSeconds(),
						   5.0, 0.001);
		}
	}

	/** `movement_targets_an_enemy_within_metres`, read by `UCataclysmShadowImages::ShadowStepTarget` (Shadow Step). */
	void ProbeShadowStep(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		ACataclysmEnemyCharacter* Creature = RavagerReworkCreatureNear(Test, World);
		if (!Holder || !Creature)
		{
			return;
		}
		const FGameplayTagContainer MovementTags;
		SiphonLines(Holder, {});
		const AActor* Plain =
			UCataclysmShadowImages::ShadowStepTarget(Holder, Creature->GetActorLocation(), MovementTags);
		SiphonLines(Holder, {SiphonStat(UCataclysmShadowImages::ShadowStepMetresStat, 15.0f)});
		const AActor* Held =
			UCataclysmShadowImages::ShadowStepTarget(Holder, Creature->GetActorLocation(), MovementTags);
		Test.TestNull(TEXT("movement_targets_an_enemy_within_metres: control, no enemy is a target without it"), Plain);
		Test.TestTrue(TEXT("and with it the creature aimed at is, so ShadowStepTarget really reads it"), Held == Creature);
	}

	/**
	 * `hits_strike_again`, read by `UCataclysmShadowImages::StrikeAgain` (Flurry of the Dead): flat 2 (`bScaled` false)
	 * or 1 for every 10 Fervour held, the holder holding 50 (`bScaled` true), against nought.
	 */
	void ProbeHitsStrikeAgain(FAutomationTestBase& Test, bool bScaled)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		ACataclysmEnemyCharacter* Creature = RavagerReworkCreatureNear(Test, World);
		if (!Holder || !Creature)
		{
			return;
		}
		Holder->SetAttackDamage(10.0f);
		Creature->SetHealth(100'000.0f);
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotCriticallyStrike = true;
		SiphonLines(Holder, {});
		const int32 Plain = UCataclysmShadowImages::StrikeAgain(Holder, Creature, 100.0f, FGameplayTagContainer(), Delivery);
		SiphonLines(Holder, {TPair<FName, FCataclysmStatModifier>(
			FName(UCataclysmShadowImages::ExtraStrikesStat),
			bScaled ? SiphonRow(1.0f, ECataclysmStatScale::PerPointOfClassResourceHeld, 10.0f) : SiphonRow(2.0f))});
		const float Was = Creature->GetAbilitySystemComponent()->GetNumericAttribute(Vital::GetHealthAttribute());
		const int32 Held = UCataclysmShadowImages::StrikeAgain(Holder, Creature, 100.0f, FGameplayTagContainer(), Delivery);
		const float Lost = Was - Creature->GetAbilitySystemComponent()->GetNumericAttribute(Vital::GetHealthAttribute());
		Test.TestEqual(TEXT("hits_strike_again: control, a hit strikes no more without it"), Plain, 0);
		Test.TestEqual(bScaled ? TEXT("and 5 more holding 50 Fervour, so it is asked with the holder's state")
							   : TEXT("and 2 more with 2, so StrikeAgain really reads it"),
					   Held, bScaled ? 5 : 2);
		Test.TestTrue(TEXT("and the extra strikes land"), Lost > 0.0f);
	}

	/**
	 * `evasion_against_area_percent` under `while_moving`, read on the defender by `UCataclysmDamageCalculation::Resolve`
	 * (Ever Moving): a defender of 100 evasion, an area hit rolled at 10, evaded only with the row while moving.
	 */
	void ProbeEvasionAgainstArea(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 100.0f);
		FCataclysmIncomingHit Area;
		Area.Damage = 100.0f;
		Area.bIsArea = true;
		const auto Evaded = [&Area, System]()
		{
			return UCataclysmDamageCalculation::Resolve(Area, System, 1, /*EvasionRoll=*/10.0f, /*BlockRoll=*/100.0f)
				.bEvaded;
		};
		FCataclysmStatModifier Row = SiphonRow(50.0f);
		Row.Condition = ECataclysmStatCondition::WhileMoving;
		System->NoteMovedMetres(1.0f);
		SiphonLines(Holder, {});
		const bool bPlain = Evaded();
		SiphonLines(Holder, {TPair<FName, FCataclysmStatModifier>(
			FName(UCataclysmDamageCalculation::EvasionAgainstAreaPercentStat), Row)});
		const bool bMoving = Evaded();
		System->NoteDidNotMove();
		const bool bStanding = Evaded();
		Test.TestFalse(TEXT("evasion_against_area_percent: control, area damage is not evaded without it"), bPlain);
		Test.TestTrue(TEXT("and with it, moving, half of 100 evasion meets a roll of 10, so Resolve really reads it"),
					  bMoving);
		Test.TestFalse(TEXT("and standing still its while_moving refuses, so it is asked with the defender's state"),
					   bStanding);
	}

	/**
	 * `trap_arming_speed` under a scale, read by `ACataclysmMinion::SkillTrapArmingSecondsFor` through `IncreasesForStat`
	 * with the state. The War trees' window 2 (2026-11-28), Hair Wire Expertise. 100% faster for each debuff carried: two
	 * debuffs arm a trap in a third of the plain time.
	 */
	void ProbeScaledTrapArmingSpeed(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Holder(World, /*AttackDamage=*/0.0f);
		const FGameplayTagContainer TrapTags(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Trap")), /*ErrorIfNotFound=*/false));
		ScaledBy(Holder.Actor, TEXT("trap_arming_speed"), 100.0f, ECataclysmStatScale::PerDebuffCarried, /*Base=*/0.0f);
		const float Clean = ACataclysmMinion::SkillTrapArmingSecondsFor(Holder.Actor, TrapTags);
		GiveTwoDebuffs(Holder.Actor);
		const float Carrying = ACataclysmMinion::SkillTrapArmingSecondsFor(Holder.Actor, TrapTags);
		Test.TestEqual(TEXT("control: with no debuff the trap arms in the ruled time"), Clean,
					   ACataclysmMinion::SkillTrapArmSeconds, 0.0001f);
		Test.TestEqual(TEXT("trap_arming_speed is asked with its scale: two debuffs arm it three times as fast"), Carrying,
					   ACataclysmMinion::SkillTrapArmSeconds / 3.0f, 0.0001f);
	}

	/**
	 * `minion_range` under a scale, read through `UCataclysmCommand::SummonerMultiplierFor` with the summoner's state.
	 * The War trees' window 2 (2026-11-28), Combat Engineer. 50% for each debuff carried: two debuffs double the reach.
	 */
	void ProbeScaledMinionRange(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Holder(World, /*AttackDamage=*/0.0f);
		const FGameplayTagContainer GadgetTags(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Gadget")), /*ErrorIfNotFound=*/false));
		ScaledBy(Holder.Actor, TEXT("minion_range"), 50.0f, ECataclysmStatScale::PerDebuffCarried, /*Base=*/0.0f);
		const float Clean = UCataclysmCommand::SummonerMultiplierFor(Holder.Actor, TEXT("minion_range"), GadgetTags);
		GiveTwoDebuffs(Holder.Actor);
		const float Carrying = UCataclysmCommand::SummonerMultiplierFor(Holder.Actor, TEXT("minion_range"), GadgetTags);
		Test.TestEqual(TEXT("control: with no debuff the reach is unchanged"), Clean, 1.0f, 0.0001f);
		Test.TestEqual(TEXT("minion_range is asked with its scale: two debuffs double the reach"), Carrying, 2.0f, 0.0001f);
	}

	/**
	 * `minion_range` under a condition, the same ask. The War trees' window 2 (2026-11-28), shipped under
	 * `player_stationary_for_seconds` (Siege Mode, R19); a Fervour condition stands for it, on a holder at 50 of 100.
	 */
	void ProbeConditionedMinionRange(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FGameplayTagContainer GadgetTags(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Gadget")), /*ErrorIfNotFound=*/false));
		const auto Reach = [World, &GadgetTags](float AbovePercent)
		{
			FScopedFighter Holder(World, /*AttackDamage=*/0.0f);
			GiveAFervourPool(Holder);
			Holder.AbilitySystem->SetNumericAttributeBase(
				UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 50.0f);
			FCataclysmStatModifier Longer;
			Longer.Bucket = ECataclysmStatBucket::Increased;
			Longer.Source = ECataclysmModifierSource::PassiveKeystone;
			Longer.Value = 100.0f;
			Longer.Condition = ECataclysmStatCondition::ClassResourceAbovePercent;
			Longer.ConditionValue = AbovePercent;
			TMap<FName, FCataclysmStatInputs> Lines;
			Lines.FindOrAdd(FName(TEXT("minion_range"))).Modifiers.Add(Longer);
			Cast<UCataclysmAbilitySystemComponent>(Holder.AbilitySystem)->SetStatInputs(MoveTemp(Lines));
			return UCataclysmCommand::SummonerMultiplierFor(Holder.Actor, TEXT("minion_range"), GadgetTags);
		};
		Test.TestEqual(TEXT("minion_range under a refused condition: the reach is unchanged"), Reach(60.0f), 1.0f, 0.0001f);
		Test.TestEqual(TEXT("and under one that holds, doubled"), Reach(30.0f), 2.0f, 0.0001f);
	}

	/**
	 * `minion_attack_speed` under a condition, asked by `UCataclysmCommand::AttackIntervalScaleFor` with the summoner's
	 * state: Last Stand Protocol and Jury Rigged, the War trees' window 2 (2026-11-28). TWO SUMMONERS, each holding 50
	 * Fervour and +100% under "class resource above" a share: above 60% refuses and above 30% holds, so the second's
	 * interval is half the first's.
	 */
	void ProbeConditionedMinionAttackSpeed(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const auto Interval = [World](float AbovePercent)
		{
			FScopedFighter Holder(World, /*AttackDamage=*/0.0f);
			GiveAFervourPool(Holder);
			Holder.AbilitySystem->SetNumericAttributeBase(
				UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 50.0f);
			FCataclysmStatModifier Faster;
			Faster.Bucket = ECataclysmStatBucket::Increased;
			Faster.Source = ECataclysmModifierSource::PassiveKeystone;
			Faster.Value = 100.0f;
			Faster.Condition = ECataclysmStatCondition::ClassResourceAbovePercent;
			Faster.ConditionValue = AbovePercent;
			TMap<FName, FCataclysmStatInputs> Lines;
			Lines.FindOrAdd(FName(TEXT("minion_attack_speed"))).Modifiers.Add(Faster);
			Cast<UCataclysmAbilitySystemComponent>(Holder.AbilitySystem)->SetStatInputs(MoveTemp(Lines));
			ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
				Holder.Actor, FVector(3.0f * M, 0, 0), /*Lifetime=*/20.0f, /*bBurns=*/false, TEXT("Imp"));
			const float Scale = Imp ? UCataclysmCommand::AttackIntervalScaleFor(Imp, nullptr) : -1.0f;
			if (IsValid(Imp))
			{
				Imp->Destroy();
			}
			return Scale;
		};
		const float Refused = Interval(60.0f);
		const float Holds = Interval(30.0f);
		if (!Test.TestTrue(TEXT("minion_attack_speed: both intervals are positive"), Refused > 0.0f && Holds > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("minion_attack_speed under a condition that holds halves the interval of one refused"),
					   Holds / Refused, 0.5f, 0.001f);
	}

	/**
	 * `minion_reserve_percent_less` scaled, asked by `UCataclysmCommand::ReserveFor` with the state: Efficient Design's
	 * "by 1% per point" for each other active gadget, the War trees' window 2 (2026-11-28). ONE SUMMONER, 50 per own
	 * stack: an imp's 10 is reserved whole before the stack and 5 with it.
	 */
	void ProbeScaledMinionReservePercentLess(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
		const FName Key(TEXT("Probe_minion_reserve_percent_less"));
		FCataclysmStatModifier PerStack;
		PerStack.Bucket = ECataclysmStatBucket::Flat;
		PerStack.Source = ECataclysmModifierSource::PassiveKeystone;
		PerStack.Value = 50.0f;
		PerStack.Scale = ECataclysmStatScale::PerOwnStack;
		PerStack.ScaleStep = 1.0f;
		PerStack.ScaleMaxSteps = 1;
		PerStack.StackKey = Key;
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.FindOrAdd(FName(UCataclysmCommand::MinionReservePercentLessStat)).Modifiers = {PerStack};
		Summoner.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		const FGameplayTagContainer ImpTags = ACataclysmMinion::TagsOfType(TEXT("Imp"));
		Test.TestEqual(TEXT("minion_reserve_percent_less: before the stack an imp reserves its 10"),
					   UCataclysmCommand::ReserveFor(Summoner.Actor, 10.0f, ImpTags), 10.0f, 0.0001f);
		Summoner.AbilitySystem->GrantOwnStack(Key, /*WindowSeconds=*/60.0f, /*Cap=*/1);
		Test.TestEqual(TEXT("and with it 5, so ReserveFor asks it with the state"),
					   UCataclysmCommand::ReserveFor(Summoner.Actor, 10.0f, ImpTags), 5.0f, 0.0001f);
	}

	const TMap<FString, FProbe>& ScaledProbes()
	{
		static const TMap<FString, FProbe> Made = {
			// THE DEATH TREES' SLICE C6d2 (2026-11-25): Avenging Dead's minion attack speed by the summoner's own stacks.
			{TEXT("minion_attack_speed"),        &ProbeScaledMinionAttackSpeed},
			// THE FINISHING OF THE DEATH CATACLYSM, SLICE C (2026-11-26): a detonation's damage, scaled three ways.
			{TEXT("minion_detonation_damage"),   &ProbeScaledMinionDetonationDamage},
			{TEXT("crowd_control_resistance"),   &ProbeScaledCrowdControlResistance},
			// THE DEATH TREES' SLICE C6a (2026-11-25): Soul Barrage's projectiles by the Fervour held.
			{TEXT("projectile_count"),           &ProbeScaledProjectileCount},
			// AND SLICE C6b4: Festering's Poison damage by the seconds the creature has stayed poisoned.
			{TEXT("dot_damage"),                 &ProbeScaledDotDamage},
			{TEXT("skill_locked"),               &ProbeScaledSkillLocked},
			{TEXT("attack_damage"),              &ProbeScaledAttackDamage},
			{TEXT("spell_damage"),               &ProbeScaledSpellDamage},
			{TEXT("attack_speed"),               &ProbeScaledAttackSpeed},
			{TEXT("armor"),                      &ProbeScaledArmour},
			{TEXT("damage_reduction"),           &ProbeScaledDamageReduction},
			{TEXT("damage_taken"),               &ProbeScaledDamageTaken},
			{TEXT("crit_chance"),                &ProbeScaledCritChance},
			{TEXT("max_health"),                 &ProbeScaledMaximumHealth},
			{TEXT("retaliation"),                &ProbeScaledRetaliation},
			{TEXT("health_regen"),               &ProbeScaledHealthRegen},
			{TEXT("fervour_per_second"),         &ProbeScaledFervourPerSecond},
			{TEXT("trap_arming_speed"),          &ProbeScaledTrapArmingSpeed},
			{TEXT("minion_range"),               &ProbeScaledMinionRange},
			// AND EFFICIENT DESIGN'S RESERVE, window 2 (2026-11-28).
			{TEXT("minion_reserve_percent_less"), &ProbeScaledMinionReservePercentLess},
			{TEXT("fervour_from_minions"),       &ProbeScaledFervourFromMinions},
			{TEXT("fervour_per_enemy_in_reach"), &ProbeScaledFervourPerEnemyInReach},
			{TEXT("fervour_drain_per_second"),   &ProbeScaledFervourDrainPerSecond},
			{TEXT("trap_trigger_radius"),        &ProbeScaledTrapTriggerRadius},
			{TEXT("class_resource"),             &ProbeScaledMaximumClassResource},
			{TEXT("max_energy_shield"),          &ProbeScaledMaximumEnergyShield},
			{TEXT("health_reserved"),            &ProbeScaledHealthReserved},
			{TEXT("mana_regen"),                 &ProbeScaledManaRegen},
			{TEXT("movement_speed"),             &ProbeScaledMovementSpeed},
			{TEXT("evasion"),                    &ProbeScaledEvasion},
			{TEXT("block_damage_reduction"),     &ProbeScaledBlockDamageReduction},
			// THE WAR TREES' SLICE E1 (2026-11-27): Unyielding Guard, Resolve to Steel and Living Fortress.
			{TEXT("block_chance"),               &ProbeScaledBlockChance},
			{TEXT("fervour_per_hit_dealt"),      &ProbeScaledFervourPerHitDealt},
			{TEXT("resistance_cap"),             &ProbeScaledResistanceCap},
			{TEXT("life_leech"),                 &ProbeScaledLifeLeech},
			{TEXT("mana_leech"),                 &ProbeScaledManaLeech},
			{TEXT("energy_shield_leech"),        &ProbeScaledEnergyShieldLeech},
			{TEXT("minion_damage"),              &ProbeScaledMinionDamage},
			{TEXT("minion_health"),              &ProbeScaledMinionHealth},
			{TEXT("mana_cost"),                  &ProbeScaledManaCost},
			{TEXT("crit_multiplier"),            &ProbeScaledCritMultiplier},
			{TEXT("lethal_hit_reprieve_every_seconds"), &ProbeScaledLethalHitReprieveEvery},
			{TEXT("retaliation_radius_metres"),  &ProbeScaledRetaliationRadius},
			{TEXT("carnage_stack_seconds"),      &ProbeCarnageStackSeconds},
			{TEXT("area_of_effect"),             &ProbeScaledAreaOfEffect},
			{TEXT("health_restored_on_kill_at_no_cost"), &ProbeScaledHealthRestoredOnKill},
			// THE DEATH TREES' SLICE C4a (2026-11-25): Thinning the Herd.
			{TEXT("fervour_per_kill"), &ProbeScaledFervourPerKill},
			{TEXT("ultimate_fervour_cost_reduction"), &ProbeScaledUltimateFervourCostReduction},
			{TEXT("siphon_radius_metres"),       &ProbeScaledSiphonRadius},
			{TEXT("siphon_life_percent"),        &ProbeScaledSiphonLife},
			// THE SOUL COLLECTOR KEYSTONE REWORK (issue #2951, 2026-11-27): Hungering Siphon's drain by the Fervour held.
			{TEXT("siphon_drain_weapon_percent"), &ProbeScaledSiphonDrain},
			// THE DEATH LINE'S FINISHING SLICE E (2026-11-26): Flurry of the Dead's extra strikes by the Fervour held.
			{TEXT("hits_strike_again"), [](FAutomationTestBase& Test) { ProbeHitsStrikeAgain(Test, true); }},
		};
		return Made;
	}

	/**
	 * `health_reserved` and `health_reserved_percent`, read by
	 * `UCataclysmAbilitySystemComponent::HealthReserved`. Issue #1833, health
	 * reservation. Each grants its stat on a character with a maximum of 1000
	 * and asserts the unreserved maximum falls: 200 points, and a 20% share.
	 */
	float UnreservedWith(FAutomationTestBase& Test, const TCHAR* Stat, float Value)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return -1.0f;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		UCataclysmAbilitySystemComponent* System = Fighter.AbilitySystem;
		System->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000.0f);
		if (Value > 0.0f)
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::Enchantment;
			Flat.Value = Value;
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers = {Flat};
			System->SetStatInputs(MoveTemp(Inputs));
		}
		return System->UnreservedMaximumHealth();
	}

	void ProbeHealthReserved(FAutomationTestBase& Test)
	{
		const TCHAR* Stat = UCataclysmAbilitySystemComponent::HealthReservedStat;
		Test.TestEqual(TEXT("health_reserved is read: 200 points of 1000 reserved leave 800"),
					   UnreservedWith(Test, Stat, 200.0f), 800.0f, 0.01f);
		Test.TestEqual(TEXT("and nothing granted leaves 1000"),
					   UnreservedWith(Test, Stat, 0.0f), 1000.0f, 0.01f);
	}

	void ProbeHealthReservedPercent(FAutomationTestBase& Test)
	{
		const TCHAR* Stat = UCataclysmAbilitySystemComponent::HealthReservedPercentStat;
		Test.TestEqual(TEXT("health_reserved_percent is read: 20% of 1000 reserved leaves 800"),
					   UnreservedWith(Test, Stat, 20.0f), 800.0f, 0.01f);
		Test.TestEqual(TEXT("and nothing granted leaves 1000"),
					   UnreservedWith(Test, Stat, 0.0f), 1000.0f, 0.01f);
	}

	/**
	 * `skill_duration`, `buff_duration` and `debuff_duration`. Issue #1833, the
	 * durations. The first two are read by
	 * `UCataclysmSkillTemplate::OwnDurationMultiplier` on a Support self-buff
	 * skill, the third by `UCataclysmSkillEffects::DebuffDurationMultiplierOf`.
	 * Each grants 50% increased and asserts the answer is 1.5 against 1.
	 */
	UCataclysmSelfBuffSkill* SupportBuffOn(FScopedFighter& Fighter)
	{
		const FGameplayAbilitySpecHandle Handle = Fighter.AbilitySystem->GiveAbilityInSlot(
			UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support,
			/*Level=*/1, Fighter.Actor);
		FGameplayAbilitySpec* Spec = Handle.IsValid()
			? Fighter.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSelfBuffSkill* Skill =
			Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Skill)
		{
			Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Slot.Support"));
		}
		return Skill;
	}

	void GrantIncrease(FScopedFighter& Fighter, const TCHAR* Stat, float Percent)
	{
		FCataclysmStatModifier Increase;
		Increase.Bucket = ECataclysmStatBucket::Increased;
		Increase.Source = ECataclysmModifierSource::Enchantment;
		Increase.Value = Percent;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
		Line.Base = 0.0f;
		Line.Modifiers = {Increase};
		Fighter.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
	}

	void ProbeSkillDuration(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		UCataclysmSelfBuffSkill* Skill = SupportBuffOn(Fighter);
		if (!Test.TestNotNull(TEXT("a Support buff"), Skill))
		{
			return;
		}
		Test.TestEqual(TEXT("nothing granted: 1"), Skill->OwnDurationMultiplier(false), 1.0f, 0.001f);
		GrantIncrease(Fighter, UCataclysmSkillTemplate::SkillDurationStat, 50.0f);
		Test.TestEqual(TEXT("skill_duration is read: 50% increased gives 1.5"),
					   Skill->OwnDurationMultiplier(false), 1.5f, 0.001f);
	}

	void ProbeBuffDuration(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		UCataclysmSelfBuffSkill* Skill = SupportBuffOn(Fighter);
		if (!Test.TestNotNull(TEXT("a Support buff"), Skill))
		{
			return;
		}
		GrantIncrease(Fighter, UCataclysmSkillTemplate::BuffDurationStat, 50.0f);
		Test.TestEqual(TEXT("buff_duration is read for a buff: 1.5"),
					   Skill->OwnDurationMultiplier(true), 1.5f, 0.001f);
		Test.TestEqual(TEXT("and not for the skill's other durations: 1"),
					   Skill->OwnDurationMultiplier(false), 1.0f, 0.001f);
	}

	void ProbeDebuffDuration(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		Test.TestEqual(TEXT("nothing granted: 1"),
					   UCataclysmSkillEffects::DebuffDurationMultiplierOf(Fighter.AbilitySystem),
					   1.0f, 0.001f);
		GrantIncrease(Fighter, UCataclysmSkillEffects::DebuffDurationStat, 50.0f);
		Test.TestEqual(TEXT("debuff_duration is read: 50% increased gives 1.5"),
					   UCataclysmSkillEffects::DebuffDurationMultiplierOf(Fighter.AbilitySystem),
					   1.5f, 0.001f);
	}

	/**
	 * `skill_range` and `projectile_speed`. Issue #1833, projectiles and range.
	 * Read by `UCataclysmSkillTemplate::ScaledRangeCm` and
	 * `ScaledProjectileSpeed` on a skill given to the fighter, stating ten
	 * metres and twenty metres a second. Each grants 50% increased.
	 */
	void ProbeSkillRange(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		UCataclysmSelfBuffSkill* Skill = SupportBuffOn(Fighter);
		if (!Test.TestNotNull(TEXT("a skill"), Skill))
		{
			return;
		}
		Skill->Params.RangeCm = 1000.0f;
		Test.TestEqual(TEXT("nothing granted: the stated 1000"), Skill->ScaledRangeCm(), 1000.0f, 0.01f);
		GrantIncrease(Fighter, UCataclysmSkillTemplate::SkillRangeStat, 50.0f);
		Test.TestEqual(TEXT("skill_range is read: 50% increased gives 1500"),
					   Skill->ScaledRangeCm(), 1500.0f, 0.01f);
	}

	void ProbeProjectileSpeed(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		UCataclysmSelfBuffSkill* Skill = SupportBuffOn(Fighter);
		if (!Test.TestNotNull(TEXT("a skill"), Skill))
		{
			return;
		}
		Skill->Params.SpeedCmPerSecond = 2000.0f;
		Test.TestEqual(TEXT("nothing granted: the stated 2000"),
					   Skill->ScaledProjectileSpeed(), 2000.0f, 0.01f);
		GrantIncrease(Fighter, UCataclysmSkillTemplate::ProjectileSpeedStat, 50.0f);
		Test.TestEqual(TEXT("projectile_speed is read: 50% increased gives 3000"),
					   Skill->ScaledProjectileSpeed(), 3000.0f, 0.01f);
	}

	/**
	 * `projectile_bounces` and `projectile_pierce_all`, read by `UCataclysmProjectileSkill::BouncesWithRows` and
	 * `PierceWithRows` where the skill fires. Ruled 2026-10-07.
	 *
	 * ONE CHARACTER at the origin holding a projectile skill that states one bounce and no pierce. Asked with
	 * nothing granted, each answers what the skill states. Granted 2 flat, the bounces are 3; granted the flag,
	 * the pierce is the 99 that stands for all.
	 */
	UCataclysmProjectileSkill* ProjectileSkillOn(FScopedSwinger& Holder)
	{
		const FGameplayAbilitySpecHandle Handle = Holder.AbilitySystem->GiveAbilityInSlot(
			UCataclysmProjectileSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/1, Holder.Actor);
		FGameplayAbilitySpec* Spec = Handle.IsValid()
			? Holder.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmProjectileSkill* Skill =
			Spec ? Cast<UCataclysmProjectileSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Skill)
		{
			Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Range=10; Radius=1; Speed=2000; Bounces=1"));
			Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Spell, Type.Projectile"));
		}
		return Skill;
	}

	void ProbeProjectileBounces(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		const UCataclysmProjectileSkill* Skill = ProjectileSkillOn(Holder);
		if (!Test.TestNotNull(TEXT("a projectile skill"), Skill))
		{
			return;
		}
		Test.TestEqual(TEXT("nothing granted: the 1 bounce stated"), Skill->BouncesWithRows(), 1);
		GrantFlat(Holder.Actor, UCataclysmProjectileSkill::ProjectileBouncesStat, 2.0f);
		Test.TestEqual(TEXT("projectile_bounces is read: 2 granted gives 3"), Skill->BouncesWithRows(), 3);
	}

	/**
	 * `projectile_split_count`, read by `UCataclysmProjectileSkill::SplitsWithRows` where the skill fires, with the
	 * skill's tags. Skirmish's skill enchantment, WAR-SW-S-7, 2026-12-09. Asked with nothing granted it answers nought;
	 * granted 2 flat it answers 2.
	 */
	void ProbeProjectileSplitCount(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		const UCataclysmProjectileSkill* Skill = ProjectileSkillOn(Holder);
		if (!Test.TestNotNull(TEXT("a projectile skill"), Skill))
		{
			return;
		}
		Test.TestEqual(TEXT("nothing granted: it does not split"), Skill->SplitsWithRows(), 0);
		GrantFlat(Holder.Actor, UCataclysmProjectileSkill::ProjectileSplitCountStat, 2.0f);
		Test.TestEqual(TEXT("projectile_split_count is read: 2 granted gives 2"), Skill->SplitsWithRows(), 2);
	}

	/**
	 * The split of a buried weapon, read by `UCataclysmProjectileSkill::SplitHostsWithRows`, `SplitLessPercentWithRows`
	 * and `MostBuriedAtOnceWithRows` where the throw buries it, with the skill's tags. The Harrower's and Hungering Soul's
	 * skill enchantments, DEM-AXE-S-1 and DTH-WND-H-1, ruled 2026-12-10. Asked with nothing granted they answer 1 host,
	 * nought less and no limit; granted, they answer what was granted.
	 */
	void ProbeBuriedWeaponSplitHosts(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		const UCataclysmProjectileSkill* Skill = ProjectileSkillOn(Holder);
		if (!Test.TestNotNull(TEXT("a projectile skill"), Skill))
		{
			return;
		}
		Test.TestEqual(TEXT("nothing granted: one host, the leap it always made"), Skill->SplitHostsWithRows(), 1);
		GrantFlat(Holder.Actor, UCataclysmBuriedWeapon::SplitHostsStat, 2.0f);
		Test.TestEqual(TEXT("buried_weapon_split_hosts is read: 2 granted gives 2"), Skill->SplitHostsWithRows(), 2);
	}

	void ProbeBuriedWeaponSplitLessPercent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		const UCataclysmProjectileSkill* Skill = ProjectileSkillOn(Holder);
		if (!Test.TestNotNull(TEXT("a projectile skill"), Skill))
		{
			return;
		}
		Test.TestEqual(TEXT("nothing granted: no less"), Skill->SplitLessPercentWithRows(), 0.0f);
		GrantFlat(Holder.Actor, UCataclysmBuriedWeapon::SplitLessPercentStat, 40.0f);
		Test.TestEqual(TEXT("buried_weapon_split_less_percent is read: 40 granted gives 40"),
			Skill->SplitLessPercentWithRows(), 40.0f);
	}

	void ProbeBuriedWeaponMostAtOnce(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		const UCataclysmProjectileSkill* Skill = ProjectileSkillOn(Holder);
		if (!Test.TestNotNull(TEXT("a projectile skill"), Skill))
		{
			return;
		}
		Test.TestEqual(TEXT("nothing granted: no limit"), Skill->MostBuriedAtOnceWithRows(), 0);
		GrantFlat(Holder.Actor, UCataclysmBuriedWeapon::MostAtOnceStat, 4.0f);
		Test.TestEqual(TEXT("buried_weapon_most_at_once is read: 4 granted gives 4"),
			Skill->MostBuriedAtOnceWithRows(), 4);
	}

	/**
	 * `projectile_seeks_cursed_metres`, read by `UCataclysmProjectileSkill::SeeksCursedWithRowsCm` where the skill fires,
	 * with the skill's tags. Malefice's skill enchantment, DEM-WND-H-6, 2026-12-09. Asked with nothing granted it answers
	 * nought; granted 20 flat it answers 2000 centimetres.
	 */
	void ProbeProjectileSeeksCursedMetres(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		const UCataclysmProjectileSkill* Skill = ProjectileSkillOn(Holder);
		if (!Test.TestNotNull(TEXT("a projectile skill"), Skill))
		{
			return;
		}
		Test.TestEqual(TEXT("nothing granted: it does not seek"), Skill->SeeksCursedWithRowsCm(), 0.0f);
		GrantFlat(Holder.Actor, UCataclysmProjectileSkill::ProjectileSeeksCursedMetresStat, 20.0f);
		Test.TestEqual(TEXT("projectile_seeks_cursed_metres is read: 20 granted gives 2000 cm"),
			Skill->SeeksCursedWithRowsCm(), 2000.0f);
	}

	void ProbeProjectilePierceAll(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		const UCataclysmProjectileSkill* Skill = ProjectileSkillOn(Holder);
		if (!Test.TestNotNull(TEXT("a projectile skill"), Skill))
		{
			return;
		}
		Test.TestEqual(TEXT("nothing granted: the pierce of nought stated"), Skill->PierceWithRows(), 0);
		GrantFlat(Holder.Actor, UCataclysmProjectileSkill::ProjectilePierceAllStat, 1.0f);
		Test.TestEqual(TEXT("projectile_pierce_all is read: the flag gives the count that stands for all"),
					   Skill->PierceWithRows(), UCataclysmProjectileSkill::PierceAllCount);
	}

	/**
	 * `projectile_end_burst_metres` and `projectile_end_burst_damage`, asked by `ACataclysmProjectile::Fire` with the
	 * tags the shot is fired with, for a piercing shot's burst where it stops. Pool row WAR-2HXB-H-4, Siege Bolt.
	 *
	 * ONE CHARACTER at the origin fires a shot with nothing granted, then another with the stat granted, and each shot's
	 * copy is read. What the burst then does is `Cataclysm.EndBurst.`.
	 */
	float EndBurstProbeFire(AActor* Firer, bool bRadius)
	{
		ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(
			Firer, FVector::ZeroVector, FVector(1000.0f, 0.0f, 0.0f), /*InRadiusCm=*/50.0f, /*InSpeed=*/2000.0f,
			/*InPierce=*/1, /*bInReturns=*/false, /*InDamagePercent=*/100.0f, FGameplayTagContainer(),
			/*bInBurns=*/false);
		if (!Shot)
		{
			return -1.0f;
		}
		const float Read = bRadius ? Shot->EndBurstRadiusCm : Shot->EndBurstDamagePercent;
		Shot->Destroy();
		return Read;
	}

	void ProbeProjectileEndBurstMetres(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		Test.TestEqual(TEXT("nothing granted: a shot carries no end burst"),
					   EndBurstProbeFire(Holder.Actor, /*bRadius=*/true), 0.0f, 0.01f);
		GrantFlat(Holder.Actor, ACataclysmProjectile::EndBurstMetresStat, 3.0f);
		Test.TestEqual(TEXT("projectile_end_burst_metres is read: 3 metres granted gives a 300 centimetre burst"),
					   EndBurstProbeFire(Holder.Actor, /*bRadius=*/true), 300.0f, 0.01f);
	}

	void ProbeProjectileEndBurstDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		Test.TestEqual(TEXT("nothing granted: the burst strikes at 100% of the shot's damage"),
					   EndBurstProbeFire(Holder.Actor, /*bRadius=*/false), 100.0f, 0.01f);
		GrantFlat(Holder.Actor, ACataclysmProjectile::EndBurstDamageStat, 50.0f);
		Test.TestEqual(TEXT("projectile_end_burst_damage is read: 50 granted gives 50%"),
					   EndBurstProbeFire(Holder.Actor, /*bRadius=*/false), 50.0f, 0.01f);
	}

	/**
	 * `pull_toward_aim_metres`, read by `UCataclysmSkillTemplate::PullTowardAimCm` with the skill's tags, which
	 * `LayTheLandedBlowsHolds` asks on every landed blow. Death's "pull toward a point", ruled 2026-12-04. The
	 * projectile skill above: nought with nothing granted, and 2 metres granted reads as 200 centimetres. What the
	 * pull does with it is `Cataclysm.PullTowardAPoint.`.
	 */
	void ProbePullTowardAimMetres(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		const UCataclysmProjectileSkill* Skill = ProjectileSkillOn(Holder);
		if (!Test.TestNotNull(TEXT("a projectile skill"), Skill))
		{
			return;
		}
		Test.TestEqual(TEXT("nothing granted: no pull"), Skill->PullTowardAimCm(), 0.0f, 0.01f);
		GrantFlat(Holder.Actor, UCataclysmSkillTemplate::PullTowardAimMetresStat, 2.0f);
		Test.TestEqual(TEXT("pull_toward_aim_metres is read: 2 granted gives 200 cm"), Skill->PullTowardAimCm(),
					   200.0f, 0.01f);
	}

	/**
	 * `trap_thrown_metres`, read by `UCataclysmSkillTemplate::TrapThrownCm` with the skill's tags, which
	 * `PlaceItsTrapInstead` asks as a row that places a trap is used. Proximity Mine's enchantment, WAR-DAG-S-3, ruled
	 * 2026-12-09. The projectile skill above: nought with nothing granted, and 10 metres granted reads as 1000
	 * centimetres. Where the trap lands is `Cataclysm.ThrownTrap.`.
	 */
	void ProbeTrapThrownMetres(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		const UCataclysmProjectileSkill* Skill = ProjectileSkillOn(Holder);
		if (!Test.TestNotNull(TEXT("a projectile skill"), Skill))
		{
			return;
		}
		Test.TestEqual(TEXT("nothing granted: no throw"), Skill->TrapThrownCm(), 0.0f, 0.01f);
		GrantFlat(Holder.Actor, UCataclysmSkillTemplate::TrapThrownMetresStat, 10.0f);
		Test.TestEqual(TEXT("trap_thrown_metres is read: 10 granted gives 1000 cm"), Skill->TrapThrownCm(), 1000.0f,
					   0.01f);
	}

	/** `buff_ground_thrown_metres`, read by `UCataclysmSkillTemplate::BuffGroundThrownCm` (WAR-DAG-P-4): 0, then 10 m. */
	void ProbeBuffGroundThrownMetres(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		const UCataclysmProjectileSkill* Skill = ProjectileSkillOn(Holder);
		if (!Test.TestNotNull(TEXT("a projectile skill"), Skill))
		{
			return;
		}
		Test.TestEqual(TEXT("nothing granted: no throw"), Skill->BuffGroundThrownCm(), 0.0f, 0.01f);
		GrantFlat(Holder.Actor, UCataclysmSkillTemplate::BuffGroundThrownMetresStat, 10.0f);
		Test.TestEqual(TEXT("buff_ground_thrown_metres is read: 10 granted gives 1000 cm"), Skill->BuffGroundThrownCm(),
					   1000.0f, 0.01f);
	}

	/**
	 * `minion_range`, read by `ACataclysmMinion::Spawn` at the summoning on the
	 * reach and the notice radius the type row states. Issue #1833, "Gadgets
	 * have 20%-40% increased attack range". Two imps, one from a summoner
	 * granted 40% increased.
	 */
	void ProbeMinionRange(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Geared(World, /*AttackDamage=*/0.0f);
		Grant(Geared.Actor, TEXT("minion_range"), IncreasePercent);

		ACataclysmMinion* PlainImp = SummonImp(Test, World, Plain.Actor);
		ACataclysmMinion* GearedImp = SummonImp(Test, World, Geared.Actor);
		if (!PlainImp || !GearedImp)
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(PlainImp)) { PlainImp->Destroy(); } };
		ON_SCOPE_EXIT { if (IsValid(GearedImp)) { GearedImp->Destroy(); } };

		const float Multiplier = 1.0f + IncreasePercent / 100.0f;
		Test.TestEqual(TEXT("minion_range is read: the reach is 40% longer"),
					   GearedImp->ReachCm, PlainImp->ReachCm * Multiplier, 0.01f);
		Test.TestEqual(TEXT("and the notice radius with it"),
					   GearedImp->NoticeRadiusCm, PlainImp->NoticeRadiusCm * Multiplier, 0.01f);
	}

	/**
	 * `critical_armor_penetration`, asked in `UCataclysmVitalAttributeSet` where
	 * armour penetration is and added in `UCataclysmDamageCalculation::Resolve`
	 * only once the blow has critically struck. Issue #1833, "Your critical
	 * strikes ignore 20%-40% of enemy armor".
	 *
	 * TWO ATTACKERS strike an armoured defender with the roll pinned so every
	 * blow critically strikes, at a multiplier of 100 so the crit changes no
	 * damage; one carries 100 flat of the stat. Its blow loses nothing to armour.
	 */
	void ProbeCriticalArmorPenetration(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		IConsoleVariable* Roll =
			IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.CritRoll"));
		if (!Test.TestNotNull(TEXT("the critical strike roll can be pinned"), Roll))
		{
			return;
		}
		const float PreviousRoll = Roll->GetFloat();
		Roll->Set(0.0f, ECVF_SetByConsole);
		ON_SCOPE_EXIT { Roll->Set(PreviousRoll, ECVF_SetByConsole); };

		FScopedFighter Plain(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Piercing(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		for (const FScopedFighter* Striker : {&Plain, &Piercing})
		{
			Striker->AbilitySystem->SetNumericAttributeBase(Combat::GetCritChanceAttribute(), 100.0f);
			Striker->AbilitySystem->SetNumericAttributeBase(Combat::GetCritMultiplierAttribute(), 100.0f);
		}
		Defender.AbilitySystem->SetNumericAttributeBase(Combat::GetArmorAttribute(), 1000.0f);

		FCataclysmStatModifier All;
		All.Bucket = ECataclysmStatBucket::Flat;
		All.Source = ECataclysmModifierSource::Enchantment;
		All.Value = 100.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line =
			Inputs.FindOrAdd(FName(UCataclysmDamageCalculation::CriticalArmorPenetrationStat));
		Line.Base = 0.0f;
		Line.Modifiers = {All};
		Piercing.AbilitySystem->SetStatInputs(MoveTemp(Inputs));

		FCataclysmDamageResult Kept;
		UCataclysmSkillEffects::ApplyHit(Plain.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer(), FCataclysmHitDelivery(), &Kept);
		FCataclysmDamageResult Ignored;
		UCataclysmSkillEffects::ApplyHit(Piercing.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer(), FCataclysmHitDelivery(), &Ignored);

		if (!Test.TestTrue(TEXT("both blows landed and critically struck, and armour took a share of the plain one"),
				Kept.bWasCritical && Ignored.bWasCritical && Kept.RemovedByArmour > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("critical_armor_penetration is read: the carrying attacker's critical blow loses nothing to armour"),
			Ignored.RemovedByArmour, 0.0f, 0.01f);
	}

	/** Replace a character's stat lines with one modifier on one stat, base nought. */
	void GrantOne(UCataclysmAbilitySystemComponent* System, const TCHAR* Stat,
				  ECataclysmStatBucket Bucket, float Value)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = Bucket;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = Value;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
		Line.Base = 0.0f;
		Line.Modifiers = {Row};
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/**
	 * `max_crit_chance`, read over the MaxCritChance attribute where a blow
	 * takes its critical strike chance. Issue #1833, "Your critical strike
	 * chance cannot exceed 30%-50%". Two attackers at 100% chance, the roll
	 * pinned at 50; one carries flat -70, a ceiling of 30, and does not
	 * critically strike.
	 */
	void ProbeMaxCritChance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		IConsoleVariable* Roll =
			IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.CritRoll"));
		if (!Test.TestNotNull(TEXT("the critical strike roll can be pinned"), Roll))
		{
			return;
		}
		const float PreviousRoll = Roll->GetFloat();
		Roll->Set(50.0f, ECVF_SetByConsole);
		ON_SCOPE_EXIT { Roll->Set(PreviousRoll, ECVF_SetByConsole); };

		FScopedFighter Plain(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Capped(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		for (const FScopedFighter* Striker : {&Plain, &Capped})
		{
			Striker->AbilitySystem->SetNumericAttributeBase(Combat::GetCritChanceAttribute(), 100.0f);
			Striker->AbilitySystem->SetNumericAttributeBase(Combat::GetCritMultiplierAttribute(), 200.0f);
		}
		GrantOne(Capped.AbilitySystem, UCataclysmCombatAttributeSet::MaxCritChanceStat,
				 ECataclysmStatBucket::Flat, -70.0f);

		FCataclysmDamageResult Struck;
		UCataclysmSkillEffects::ApplyHit(Plain.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer(), FCataclysmHitDelivery(), &Struck);
		FCataclysmDamageResult Held;
		UCataclysmSkillEffects::ApplyHit(Capped.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer(), FCataclysmHitDelivery(), &Held);

		Test.TestTrue(TEXT("the plain attacker at 100% critically strikes on a roll of 50"),
					  Struck.bWasCritical);
		Test.TestFalse(TEXT("max_crit_chance is read: a ceiling of 30 does not critically strike on a roll of 50"),
					   Held.bWasCritical);
	}

	/**
	 * `energy_shield_recharge_ceiling_reduction`, read in `UCataclysmRegeneration::ApplyStep`.
	 * Issue #1833, "Your energy shield cannot recharge above 50% of its
	 * maximum". A shield of 400 of 1000 regenerating 1000 a second: one second
	 * fills it, and flat 50 stops it at 500.
	 */
	void ProbeEnergyShieldRechargeCeiling(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Capped(World, /*AttackDamage=*/0.0f);
		for (const FScopedFighter* Each : {&Plain, &Capped})
		{
			Each->AbilitySystem->SetNumericAttributeBase(Vital::GetMaxEnergyShieldAttribute(), 1000.0f);
			Each->AbilitySystem->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 400.0f);
			Each->AbilitySystem->SetNumericAttributeBase(Vital::GetEnergyShieldRegenAttribute(), 1000.0f);
		}
		GrantOne(Capped.AbilitySystem, UCataclysmRegeneration::EnergyShieldRechargeCeilingReductionStat,
				 ECataclysmStatBucket::Flat, 50.0f);

		UCataclysmRegeneration::ApplyStep(Plain.Actor, 1.0f, 100.0f);
		UCataclysmRegeneration::ApplyStep(Capped.Actor, 1.0f, 100.0f);

		Test.TestEqual(TEXT("with no ceiling, one second fills the shield"),
					   Plain.AbilitySystem->GetNumericAttribute(Vital::GetEnergyShieldAttribute()),
					   1000.0f, 0.01f);
		Test.TestEqual(TEXT("energy_shield_recharge_ceiling_reduction is read: it stops at half, 500"),
					   Capped.AbilitySystem->GetNumericAttribute(Vital::GetEnergyShieldAttribute()),
					   500.0f, 0.01f);
	}

	/**
	 * `experience_gain`, read by `ACataclysmPlayerState::ExperienceAfterGain`,
	 * which the kill grant calls. Issue #1833, "Kills no longer generate any
	 * experience": removed, a kill worth 100 grants nothing.
	 */
	void ProbeExperienceGain(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmPlayerState* Plain = World->SpawnActor<ACataclysmPlayerState>();
		ACataclysmPlayerState* Barred = World->SpawnActor<ACataclysmPlayerState>();
		UCataclysmAbilitySystemComponent* BarredSystem = Barred
			? Cast<UCataclysmAbilitySystemComponent>(Barred->GetAbilitySystemComponent())
			: nullptr;
		if (!Test.TestNotNull(TEXT("a player state"), Plain)
			|| !Test.TestNotNull(TEXT("a second one with an ability system"), BarredSystem))
		{
			return;
		}
		// THE ACTOR INFORMATION A LOOKUP READS, as a possessed player's has.
		BarredSystem->InitAbilityActorInfo(Barred, Barred);
		GrantOne(BarredSystem, ACataclysmPlayerState::ExperienceGainStat,
				 ECataclysmStatBucket::Removed, 1.0f);

		Test.TestEqual(TEXT("a kill worth 100 grants 100 to a character without the row"),
					   Plain->ExperienceAfterGain(100), static_cast<int64>(100));
		Test.TestEqual(TEXT("experience_gain is read: removed, it grants nothing"),
					   Barred->ExperienceAfterGain(100), static_cast<int64>(0));
	}

	/**
	 * `skill_experience_gain`, read by `ACataclysmPlayerState::SkillExperienceGainFactor`, which
	 * `GrantSkillExperience` multiplies the kill by before sharing it. Issue #2803: 50 increased raises a kill of 1000
	 * shared whole to one skill from 1000 to 1500.
	 */
	void ProbeSkillExperienceGain(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmPlayerState* Plain = World->SpawnActor<ACataclysmPlayerState>();
		ACataclysmPlayerState* Raised = World->SpawnActor<ACataclysmPlayerState>();
		UCataclysmAbilitySystemComponent* RaisedSystem = Raised
			? Cast<UCataclysmAbilitySystemComponent>(Raised->GetAbilitySystemComponent())
			: nullptr;
		if (!Test.TestNotNull(TEXT("a player state"), Plain)
			|| !Test.TestNotNull(TEXT("a second one with an ability system"), RaisedSystem))
		{
			return;
		}
		RaisedSystem->InitAbilityActorInfo(Raised, Raised);
		GrantOne(RaisedSystem, ACataclysmPlayerState::SkillExperienceGainStat, ECataclysmStatBucket::Increased, 50.0f);

		const FName Row(TEXT("Row_Probe"));
		Plain->GrantSkillExperience(1000, TMap<FName, float>{{Row, 100.0f}}, 100.0f);
		Raised->GrantSkillExperience(1000, TMap<FName, float>{{Row, 100.0f}}, 100.0f);
		Test.TestEqual(TEXT("a kill of 1000 shared whole gives 1000 to a character without the row"),
					   Plain->GetSkillExperience(Row), 1000.0, 1.0e-9);
		Test.TestEqual(TEXT("skill_experience_gain is read: 50 increased gives 1500"),
					   Raised->GetSkillExperience(Row), 1500.0, 1.0e-6);
	}

	/**
	 * `mana_cost_as_maximum_mana_percent`, read in
	 * `UCataclysmGameplayAbility::ManaCostFor` with the skill's tags. Issue #1833,
	 * "Movement abilities cost 20%-50% of your maximum mana". 20 flat on a
	 * maximum of 1000 adds 200 to the skill's cost.
	 */
	void ProbeManaCostAsMaximumManaPercent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		Fighter.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxManaAttribute(), 1000.0f);
		UCataclysmSelfBuffSkill* Skill = SupportBuffOn(Fighter);
		if (!Test.TestNotNull(TEXT("a skill"), Skill))
		{
			return;
		}
		const float Before = Skill->ManaCostFor(Fighter.AbilitySystem);
		GrantOne(Fighter.AbilitySystem, UCataclysmGameplayAbility::ManaCostAsMaximumManaPercentStat,
				 ECataclysmStatBucket::Flat, 20.0f);
		Test.TestEqual(TEXT("mana_cost_as_maximum_mana_percent is read: 20% of 1000 adds 200"),
					   Skill->ManaCostFor(Fighter.AbilitySystem), Before + 200.0f, 0.01f);
	}

	/**
	 * `class_resource_generation` is read by `UCataclysmAbilitySystemComponent::ClassResourceGainScaled` at each
	 * gain of class resource. Ruled 2026-10-07. A character granted 10 for a cast gains 10; carrying the stat at
	 * its base of 100 with 40% increased, the same cast grants 14.
	 */
	void ProbeClassResourceGeneration(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);

		// A CLASS RESOURCE SET FIRST, which the fighter does not carry, for the reason
		// `ProbeScaledMaximumClassResource` gives; and a maximum of 100 for the gain to fit under.
		Fighter.AbilitySystem->AddAttributeSetSubobject(
			NewObject<UCataclysmClassResourceAttributeSet>(Fighter.Actor));
		Fighter.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();

		// THE SAME FIGHTER READ TWICE, from an empty pool each time: without the stat, then carrying it.
		const auto GainedForACast = [&Fighter, &Pool](bool bCarrying) -> float
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			Inputs.FindOrAdd(FName(UCataclysmFervour::PerCastStat)).Base = 10.0f;
			if (bCarrying)
			{
				FCataclysmStatModifier Faster;
				Faster.Bucket = ECataclysmStatBucket::Increased;
				Faster.Source = ECataclysmModifierSource::Enchantment;
				Faster.Value = 40.0f;
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(
					FName(UCataclysmAbilitySystemComponent::ClassResourceGenerationStat));
				Line.Base = UCataclysmAbilitySystemComponent::NormalClassResourceGeneration;
				Line.Modifiers = {Faster};
			}
			Fighter.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
			Fighter.AbilitySystem->SetNumericAttributeBase(Pool, 0.0f);
			return UCataclysmFervour::GainForCast(Fighter.AbilitySystem);
		};
		const float Plain = GainedForACast(false);
		const float Carrying = GainedForACast(true);
		if (!Test.TestEqual(TEXT("set-up: without the stat a cast grants its 10"), Plain, 10.0f, 0.001f))
		{
			return;
		}
		Test.TestEqual(TEXT("class_resource_generation is read: 40% increased makes the same cast grant 14"),
					   Carrying, 14.0f, 0.001f);
	}

	/** Pins one console variable at the console's priority until it goes out of scope. */
	struct FPinnedRoll
	{
		FPinnedRoll(const TCHAR* Name, float Value)
			: Variable(IConsoleManager::Get().FindConsoleVariable(Name))
		{
			if (Variable)
			{
				Previous = Variable->GetFloat();
				Variable->Set(Value, ECVF_SetByConsole);
			}
		}
		~FPinnedRoll()
		{
			if (Variable)
			{
				Variable->Set(Previous, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
		float Previous = -1.0f;
	};

	/**
	 * What one blow from an attacker of a thousand takes from `Defender`, which
	 * blocks every blow: the block roll and the critical strike roll are pinned,
	 * and the defender's block chance is 100.
	 */
	float BlockedBlowOn(FAutomationTestBase& Test, UWorld* World, FScopedFighter& Defender,
		TMap<FName, FCataclysmStatInputs>&& DefenderLines)
	{
		FScopedFighter Attacker(World, /*AttackDamage=*/1000.0f);
		Defender.AbilitySystem->SetNumericAttributeBase(Combat::GetBlockChanceAttribute(), 100.0f);
		if (DefenderLines.Num() > 0)
		{
			Cast<UCataclysmAbilitySystemComponent>(Defender.AbilitySystem)
				->SetStatInputs(MoveTemp(DefenderLines));
		}
		FCataclysmDamageResult Result;
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer(), FCataclysmHitDelivery(), &Result);
		Test.TestTrue(TEXT("the blow was blocked and did not critically strike"),
			Result.bBlocked && !Result.bWasCritical);
		return Result.DealtToHealth;
	}

	/**
	 * `block_damage_reduction` is read by `UCataclysmDamageCalculation::Resolve`
	 * at the block step, through `BlockShareOf`. Issue #1833 group E part 2. A
	 * defender carrying it at its base of 50 plus 25 keeps a quarter of a blocked
	 * blow, half what a plain defender keeps.
	 */
	void ProbeBlockDamageReduction(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedRoll Critical(TEXT("Cataclysm.CritRoll"), 100.0f);
		const FPinnedRoll Block(TEXT("Cataclysm.BlockRoll"), 0.0f);

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Carrying(World, /*AttackDamage=*/0.0f);
		FCataclysmStatModifier More;
		More.Bucket = ECataclysmStatBucket::Flat;
		More.Source = ECataclysmModifierSource::Enchantment;
		More.Value = 25.0f;
		TMap<FName, FCataclysmStatInputs> Lines;
		FCataclysmStatInputs& Line =
			Lines.FindOrAdd(FName(UCataclysmDamageCalculation::BlockDamageReductionStat));
		Line.Base = UCataclysmDamageCalculation::BlockDamageReduction;
		Line.Modifiers = {More};

		const float Kept = BlockedBlowOn(Test, World, Plain, {});
		const float KeptCarrying = BlockedBlowOn(Test, World, Carrying, MoveTemp(Lines));
		if (!Test.TestTrue(TEXT("the plain blocked blow landed"), Kept > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("a block removing 75 keeps half what a block removing 50 keeps"),
			KeptCarrying, Kept * 0.5f, 0.01f);
	}

	/**
	 * What one blow carrying these tags, from `Attacker`, takes from `Defender`'s health. The critical strike roll is
	 * pinned by the caller. Ruled 2026-10-06, for the two chances a defender rolls against an incoming blow.
	 */
	float TaggedBlowOn(FScopedFighter& Attacker, FScopedFighter& Defender, const TCHAR* TagCell)
	{
		const float Before = Defender.Health();
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Defender.Actor, 100.0f,
										 UCataclysmSkillShapes::TagsFromCell(TagCell), FCataclysmHitDelivery());
		return Before - Defender.Health();
	}

	/** Gives a defender this much of one of the two chances, on a base of nothing. */
	void CarryAChance(FScopedFighter& Defender, const TCHAR* Stat, float Chance)
	{
		TMap<FName, FCataclysmStatInputs> Lines;
		Lines.FindOrAdd(FName(Stat)).Base = Chance;
		Defender.AbilitySystem->SetStatInputs(MoveTemp(Lines));
	}

	/**
	 * `shield_absorbed_damage_added_to_next_attack_cap_percent`, read by
	 * `UCataclysmAbilitySystemComponent::NoteShieldAbsorbedDamage`. Ruled 2026-10-07. Two defenders with a shield of
	 * 40 take the same blow of 100; only the one carrying the stat stores what its shield absorbed.
	 */
	void ProbeShieldAbsorbedAdded(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedRoll Critical(TEXT("Cataclysm.CritRoll"), 100.0f);

		FScopedSwinger Attacker(World, FVector::ZeroVector);
		FScopedSwinger Plain(World, FVector(3 * M, 0, 0));
		FScopedSwinger Held(World, FVector(3 * M, 100 * M, 0));
		GrantFlats(Held.Actor,
			{{FName(UCataclysmAbilitySystemComponent::ShieldAbsorbedAddedCapStat), 100.0f}});
		for (FScopedSwinger* Defender : {&Plain, &Held})
		{
			Defender->Set(Vital::GetMaxEnergyShieldAttribute(), 1000.0f);
			Defender->Set(Vital::GetEnergyShieldAttribute(), 40.0f);
		}

		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Plain.Actor, 100.0f, FGameplayTagContainer());
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Held.Actor, 100.0f, FGameplayTagContainer());

		const float Absorbed = 40.0f - Held.Get(Vital::GetEnergyShieldAttribute());
		if (!Test.TestTrue(TEXT("set-up: the carrying defender's shield absorbed something of the blow"), Absorbed > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("a defender without shield_absorbed_damage_added_to_next_attack_cap_percent stores nothing"),
					   Plain.AbilitySystem->StoredShieldAbsorbedDamageNow(), 0.0f);
		Test.TestEqual(TEXT("and one carrying it stores what its shield absorbed, so NoteShieldAbsorbedDamage really reads it"),
					   Held.AbilitySystem->StoredShieldAbsorbedDamageNow(), Absorbed, 0.01f);
	}

	/**
	 * `spell_absorbed_damage_added_to_next_attack_cap_percent`, read by
	 * `UCataclysmAbilitySystemComponent::NoteSpellAbsorbedDamage`. Ruled 2026-10-07. Two defenders absorb the same
	 * spell, each on a chance of 100; only the one carrying the stat stores what the spell would have dealt.
	 */
	void ProbeSpellAbsorbedAdded(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedRoll Critical(TEXT("Cataclysm.CritRoll"), 100.0f);

		FScopedSwinger Attacker(World, FVector::ZeroVector);
		FScopedSwinger Plain(World, FVector(3 * M, 0, 0));
		FScopedSwinger Held(World, FVector(3 * M, 100 * M, 0));
		GrantFlats(Plain.Actor, {{FName(UCataclysmDamageCalculation::SpellAbsorbChanceStat), 100.0f}});
		GrantFlats(Held.Actor,
			{{FName(UCataclysmDamageCalculation::SpellAbsorbChanceStat), 100.0f},
			 {FName(UCataclysmAbilitySystemComponent::SpellAbsorbedAddedCapStat), 100.0f}});

		const FGameplayTagContainer Spell = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Spell"));
		const float HealthBefore = Held.Get(Vital::GetHealthAttribute());
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Plain.Actor, 100.0f, Spell);
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Held.Actor, 100.0f, Spell);

		if (!Test.TestEqual(TEXT("set-up: the carrying defender absorbed the spell and took nothing"),
							Held.Get(Vital::GetHealthAttribute()), HealthBefore, 0.001f))
		{
			return;
		}
		Test.TestEqual(TEXT("a defender without spell_absorbed_damage_added_to_next_attack_cap_percent stores nothing of a spell it absorbs"),
					   Plain.AbilitySystem->StoredSpellAbsorbedDamageNow(), 0.0f);
		Test.TestTrue(TEXT("and one carrying it stores what the spell would have dealt, so NoteSpellAbsorbedDamage really reads it"),
					  Held.AbilitySystem->StoredSpellAbsorbedDamageNow() > 0.0f);
	}

	/**
	 * `spell_absorb_chance` is read by `UCataclysmDamageCalculation::SpellIsAbsorbed`, asked in the vital set beside
	 * the no-damage window. A defender carrying 100 of it takes nothing from a spell a plain defender is hurt by.
	 */
	void ProbeSpellAbsorbChance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedRoll Critical(TEXT("Cataclysm.CritRoll"), 100.0f);
		FScopedFighter Attacker(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Carrying(World, /*AttackDamage=*/0.0f);
		CarryAChance(Carrying, UCataclysmDamageCalculation::SpellAbsorbChanceStat, 100.0f);
		Test.TestTrue(TEXT("a spell hurts the plain defender"), TaggedBlowOn(Attacker, Plain, TEXT("Type.Spell")) > 0.0f);
		Test.TestEqual(TEXT("and takes nothing from the carrying one"),
			TaggedBlowOn(Attacker, Carrying, TEXT("Type.Spell")), 0.0f, 0.001f);
	}

	/**
	 * `melee_reflect_chance` is read by `UCataclysmDamageCalculation::MeleeIsReflected`, asked in the same place. A
	 * defender carrying 100 of it takes nothing from a melee blow, and the attacker is hurt.
	 */
	void ProbeMeleeReflectChance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedRoll Critical(TEXT("Cataclysm.CritRoll"), 100.0f);
		FScopedFighter Attacker(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Carrying(World, /*AttackDamage=*/0.0f);
		CarryAChance(Carrying, UCataclysmDamageCalculation::MeleeReflectChanceStat, 100.0f);
		Test.TestTrue(TEXT("a melee blow hurts the plain defender"),
			TaggedBlowOn(Attacker, Plain, TEXT("Type.Melee")) > 0.0f);
		const float AttackerBefore = Attacker.Health();
		Test.TestEqual(TEXT("and takes nothing from the carrying one"),
			TaggedBlowOn(Attacker, Carrying, TEXT("Type.Melee")), 0.0f, 0.001f);
		Test.TestTrue(TEXT("and the attacker is hurt by what came back"), AttackerBefore - Attacker.Health() > 0.0f);
	}

	/**
	 * `block_negation_chance` is read by `UCataclysmDamageCalculation::Resolve`
	 * inside the block step. Issue #1833 group E part 2. A defender carrying 100
	 * of it keeps nothing of a blocked blow, with the negation roll pinned at 0.
	 */
	void ProbeBlockNegationChance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedRoll Critical(TEXT("Cataclysm.CritRoll"), 100.0f);
		const FPinnedRoll Block(TEXT("Cataclysm.BlockRoll"), 0.0f);
		const FPinnedRoll Negation(TEXT("Cataclysm.BlockNegationRoll"), 0.0f);

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Carrying(World, /*AttackDamage=*/0.0f);
		TMap<FName, FCataclysmStatInputs> Lines;
		Lines.FindOrAdd(FName(UCataclysmDamageCalculation::BlockNegationChanceStat)).Base = 100.0f;

		const float Kept = BlockedBlowOn(Test, World, Plain, {});
		const float KeptCarrying = BlockedBlowOn(Test, World, Carrying, MoveTemp(Lines));
		Test.TestTrue(*FString::Printf(TEXT("the plain blocked blow kept something: %.1f"), Kept),
			Kept > 0.0f);
		Test.TestEqual(TEXT("the carrying defender kept nothing"), KeptCarrying, 0.0f, 0.001f);
	}

	/**
	 * `every_block_negates`, read by `UCataclysmDamageCalculation::Resolve` inside the block step. The owner's ruling of
	 * 2026-11-25: The Unbreakable Wall, "Every block negates the whole hit." The negation roll is pinned at 99 and no
	 * negation chance is held, so only the flag can negate: a defender holding it keeps nothing of a blocked blow, and
	 * the plain one keeps its share.
	 */
	void ProbeEveryBlockNegates(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedRoll Critical(TEXT("Cataclysm.CritRoll"), 100.0f);
		const FPinnedRoll Block(TEXT("Cataclysm.BlockRoll"), 0.0f);
		const FPinnedRoll Negation(TEXT("Cataclysm.BlockNegationRoll"), 99.0f);

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Carrying(World, /*AttackDamage=*/0.0f);
		TMap<FName, FCataclysmStatInputs> Lines;
		FCataclysmStatModifier Flag;
		Flag.Value = 1.0f;
		Lines.FindOrAdd(FName(UCataclysmDamageCalculation::EveryBlockNegatesStat)).Modifiers.Add(Flag);

		const float Kept = BlockedBlowOn(Test, World, Plain, {});
		const float KeptCarrying = BlockedBlowOn(Test, World, Carrying, MoveTemp(Lines));
		Test.TestTrue(*FString::Printf(TEXT("control: the plain blocked blow kept something: %.1f"), Kept), Kept > 0.0f);
		Test.TestEqual(TEXT("and with every_block_negates the defender kept nothing, so the block step really reads it"),
					   KeptCarrying, 0.0f, 0.001f);
	}

	/**
	 * The More damage an ally `AllyMetres` along X from a player carrying
	 * `Value` of `Stat` holds after one shared-buff step. With `bWithBuff`, the
	 * player first casts an unscoped 4% More buff in the Support slot, with one
	 * enemy burning 3 m away so it grants that 4%. Issue #1833 group E part 4a.
	 */
	float SharedMoreCarried(FAutomationTestBase& Test, const TCHAR* Stat, float Value,
							float AllyMetres, bool bWithBuff)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return -1.0f;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmPlayerCharacter* Wearer = SpawnPotionHolder(World);
		ACataclysmEnemyCharacter* Ally = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(AllyMetres * 100.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
		UCataclysmAbilitySystemComponent* Mine = Wearer
			? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Wearer)) : nullptr;
		if (!Test.TestNotNull(TEXT("a wearer"), Mine) || !Test.TestNotNull(TEXT("an ally"), Ally))
		{
			return -1.0f;
		}
		Ally->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));

		if (bWithBuff)
		{
			ACataclysmEnemyCharacter* Alight = World->SpawnActor<ACataclysmEnemyCharacter>(
				FVector(-300.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
			if (!Test.TestNotNull(TEXT("something to set alight"), Alight))
			{
				return -1.0f;
			}
			Alight->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Alight->SetHealth(100000.0f);
			UCataclysmSkillEffects::ApplyBurn(Wearer, Alight, 100.0f,
				/*bScalesWithInstigator=*/true, /*bBurnIsDesigned=*/true);
			const FGameplayAbilitySpecHandle Handle = Mine->GiveAbilityInSlot(
				UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support, /*Level=*/100, Wearer);
			FGameplayAbilitySpec* Spec = Mine->FindAbilitySpecFromHandle(Handle);
			UCataclysmSelfBuffSkill* Buff = Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (!Test.TestNotNull(TEXT("a Support buff"), Buff))
			{
				return -1.0f;
			}
			Buff->SkillName = TEXT("Burning Wrath");
			Buff->Params = UCataclysmSkillShapes::ParseParams(
				TEXT("Duration=10; Radius=15; MoreDamagePer=4; ScalingSource=Burning"));
			Mine->TryActivateAbility(Buff->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
			if (!Test.TestEqual(TEXT("set-up: the buff grants its caster 4% More"), Buff->GrantedIncrease, 4.0f))
			{
				return -1.0f;
			}
		}

		if (Value != 0.0f)
		{
			TMap<FName, FCataclysmStatInputs> Lines;
			Lines.FindOrAdd(FName(Stat)).Base = Value;
			Mine->SetStatInputs(MoveTemp(Lines));
		}
		UCataclysmSharedBuffs::Step(Wearer);

		float More = 0.0f;
		if (const UCataclysmAbilitySystemComponent* Its =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Ally)))
		{
			for (const FCataclysmStatModifier& Modifier : Its->GetStatModifiers())
			{
				More += Modifier.Bucket == ECataclysmStatBucket::More ? Modifier.Value : 0.0f;
			}
		}
		return More;
	}

	/**
	 * `self_buff_shared_within_metres` is read by `UCataclysmSharedBuffs::Step`.
	 * Issue #1833 group E part 4a. With 8 of it, an ally 6 m from a player whose
	 * buff grants 4% More carries that 4%; without it, nothing.
	 */
	void ProbeSelfBuffShared(FAutomationTestBase& Test)
	{
		const TCHAR* Stat = UCataclysmAbilitySystemComponent::SelfBuffSharedWithinMetresStat;
		Test.TestEqual(TEXT("without the reach, the ally carries nothing"),
			SharedMoreCarried(Test, Stat, 0.0f, 6.0f, true), 0.0f, 0.001f);
		Test.TestEqual(TEXT("with 8 m of it, the ally at 6 m carries the buff's 4%"),
			SharedMoreCarried(Test, Stat, 8.0f, 6.0f, true), 4.0f, 0.001f);
	}

	/** The same for `support_buff_shared_within_metres`, at 15 m and an ally at 12 m. */
	void ProbeSupportBuffShared(FAutomationTestBase& Test)
	{
		const TCHAR* Stat = UCataclysmAbilitySystemComponent::SupportBuffSharedWithinMetresStat;
		Test.TestEqual(TEXT("without the reach, the ally carries nothing"),
			SharedMoreCarried(Test, Stat, 0.0f, 12.0f, true), 0.0f, 0.001f);
		Test.TestEqual(TEXT("with 15 m of it, the ally at 12 m carries the Support buff's 4%"),
			SharedMoreCarried(Test, Stat, 15.0f, 12.0f, true), 4.0f, 0.001f);
	}

	/** `nearby_allies_more_damage`: with 15 of it, an ally 3 m away carries 15% More. */
	void ProbeNearbyAlliesMoreDamage(FAutomationTestBase& Test)
	{
		const TCHAR* Stat = UCataclysmAbilitySystemComponent::NearbyAlliesMoreDamageStat;
		Test.TestEqual(TEXT("without it, the ally carries nothing"),
			SharedMoreCarried(Test, Stat, 0.0f, 3.0f, false), 0.0f, 0.001f);
		Test.TestEqual(TEXT("with 15 of it, the ally at 3 m carries 15"),
			SharedMoreCarried(Test, Stat, 15.0f, 3.0f, false), 15.0f, 0.001f);
	}

	/**
	 * `necrosis_kill_raises_imp_seconds` is read by
	 * `UCataclysmRisenImps::RiseOnNecrosisKill`. Issue #1833 group E part 4b.
	 * Asked with necrosis as what killed an enemy: nothing rises for a killer
	 * without it, and an imp lasting 7 seconds for one carrying 7.
	 */
	void ProbeNecrosisRiseSeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Killer(World, /*AttackDamage=*/0.0f);
		FScopedFighter Victim(World, /*AttackDamage=*/0.0f);
		FGameplayTagContainer Killing;
		Killing.AddTag(UGameplayTagsManager::Get().RequestGameplayTag(
			FName(TEXT("Keyword.DoT.Necrosis")), /*ErrorIfNotFound=*/false));

		// A CLASS RESOURCE POOL OF 100 FOR THE KILLER, because the imp a necrosis kill raises holds 5 of it back since
		// issue #2787 (branch A), and this fighter carries no pool: without one the imp was refused for room, not for
		// the stat, in window reserves-a-w1. The control below still raises nothing, for want of the stat.
		Killer.AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Killer.Actor));
		Killer.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);

		Test.TestNull(TEXT("without the stat nothing rises"),
			UCataclysmRisenImps::RiseOnNecrosisKill(
				Killer.Actor, Victim.Actor, FVector(300.0f, 0.0f, 0.0f), &Killing));

		TMap<FName, FCataclysmStatInputs> Lines;
		Lines.FindOrAdd(FName(UCataclysmRisenImps::NecrosisRiseSecondsStat)).Base = 7.0f;
		Killer.AbilitySystem->SetStatInputs(MoveTemp(Lines));
		ACataclysmMinion* Risen = UCataclysmRisenImps::RiseOnNecrosisKill(
			Killer.Actor, Victim.Actor, FVector(300.0f, 0.0f, 0.0f), &Killing);
		if (!Test.TestNotNull(TEXT("with 7 of it an imp rises"), Risen))
		{
			return;
		}
		Test.TestEqual(TEXT("and lasts the 7 seconds"), Risen->GetLifeSpan(), 7.0f, 0.01f);
	}

	/**
	 * `minion_resummoned_after_seconds` is read by
	 * `UCataclysmSummonSkill::ScheduleResummon`. Issue #1833 group E part 4b. A
	 * summoner without it starts no wait for a lost minion; one carrying 4 does.
	 */
	void ProbeResummonedAfterSeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
		const FGameplayAbilitySpecHandle Handle = Summoner.AbilitySystem->GiveAbilityInSlot(
			UCataclysmSummonSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/1,
			Summoner.Actor);
		FGameplayAbilitySpec* Spec = Summoner.AbilitySystem->FindAbilitySpecFromHandle(Handle);
		UCataclysmSummonSkill* Skill =
			Spec ? Cast<UCataclysmSummonSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Test.TestNotNull(TEXT("a summon skill"), Skill))
		{
			return;
		}

		Test.TestFalse(TEXT("without the stat no wait is started"),
			UCataclysmSummonSkill::ScheduleResummon(Summoner.Actor, Skill));
		Test.TestEqual(TEXT("and none is held"), Summoner.AbilitySystem->PendingResummons.Num(), 0);

		TMap<FName, FCataclysmStatInputs> Lines;
		Lines.FindOrAdd(FName(UCataclysmSummonSkill::ResummonedAfterSecondsStat)).Base = 4.0f;
		Summoner.AbilitySystem->SetStatInputs(MoveTemp(Lines));
		Test.TestTrue(TEXT("with 4 of it a wait is started"),
			UCataclysmSummonSkill::ScheduleResummon(Summoner.Actor, Skill));
		Test.TestEqual(TEXT("and one is held"), Summoner.AbilitySystem->PendingResummons.Num(), 1);
		Summoner.AbilitySystem->ClearPendingResummons();
	}

	/**
	 * `aura_shares_immunities_with_allies` is read by
	 * `UCataclysmAuraSkill::ShareImmunitiesWithAlliesInside`. Issue #1833 group E
	 * part 4c. An ally 2 m from the caster of an aura naming `Immune=Stun` is
	 * immune to a stun after a pulse when the caster carries the flag, and is
	 * not when it does not.
	 */
	bool AllyIsImmuneAfterAPulse(FAutomationTestBase& Test, bool bWithTheFlag)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Caster(World, /*AttackDamage=*/0.0f);
		Caster.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxManaAttribute(), 10000.0f);
		Caster.AbilitySystem->SetNumericAttributeBase(Vital::GetManaAttribute(), 10000.0f);
		ACataclysmEnemyCharacter* Ally = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(200.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("an ally"), Ally))
		{
			return false;
		}
		Ally->SetOwner(Caster.Actor);
		if (bWithTheFlag)
		{
			TMap<FName, FCataclysmStatInputs> Lines;
			Lines.FindOrAdd(FName(UCataclysmAbilitySystemComponent::AuraSharesImmunitiesStat)).Base = 1.0f;
			Caster.AbilitySystem->SetStatInputs(MoveTemp(Lines));
		}

		const FGameplayAbilitySpecHandle Handle = Caster.AbilitySystem->GiveAbilityInSlot(
			UCataclysmAuraSkill::StaticClass(), ECataclysmAbilitySlot::Aura, /*Level=*/1, Caster.Actor);
		FGameplayAbilitySpec* Spec = Caster.AbilitySystem->FindAbilitySpecFromHandle(Handle);
		UCataclysmAuraSkill* Aura = Spec ? Cast<UCataclysmAuraSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Test.TestNotNull(TEXT("an aura"), Aura))
		{
			return false;
		}
		Aura->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=4; Interval=1; Immune=Stun"));
		if (!Test.TestTrue(TEXT("set-up: the aura activates"),
				Caster.AbilitySystem->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false)))
		{
			return false;
		}
		Aura->Pulse();
		if (!Test.TestTrue(TEXT("set-up: the aura is still running after its pulse"), Aura->IsActive()))
		{
			return false;
		}
		return UCataclysmSkillTemplate::IsImmuneTo(Ally, TEXT("Stun"));
	}

	void ProbeAuraSharesImmunities(FAutomationTestBase& Test)
	{
		Test.TestFalse(TEXT("without the flag the ally inside is not immune"),
			AllyIsImmuneAfterAPulse(Test, /*bWithTheFlag=*/false));
		Test.TestTrue(TEXT("with it the ally inside is immune to what the aura names"),
			AllyIsImmuneAfterAPulse(Test, /*bWithTheFlag=*/true));
	}

	// ------------------------------------------------------------------------
	// A CONDITIONED ROW IS JUDGED WHERE THE STAT IS USED. Issue #1833, 2026-10-06.
	//
	// A gameplay attribute is worked out with every condition refused, so a row
	// under a condition reaches play only where the consuming code asks the stat
	// pipeline. Each probe below gives one fighter one modifier that holds below
	// half health, reads the engine's own answer at full health and at two
	// fifths, and asserts the two differ. The scaled probes above measure the same
	// ask for the stats they cover; these are the stats the shipped data
	// conditions that had no probe.
	// ------------------------------------------------------------------------

	/** One modifier on one stat that holds only while its fighter is below half health. */
	void ConditionedBelowHalf(FScopedFighter& Fighter, const TCHAR* Stat,
							  ECataclysmStatBucket Bucket, float Value, float Base)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = Bucket;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = Value;
		Row.Condition = ECataclysmStatCondition::HealthBelowPercent;
		Row.ConditionValue = 50.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
		Line.Base = Base;
		Line.Modifiers = {Row};
		Fighter.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
	}

	/** Put a fighter at this share of its health. */
	void AtHealthShare(FScopedFighter& Fighter, float Share)
	{
		Fighter.AbilitySystem->SetNumericAttributeBase(
			Vital::GetHealthAttribute(), TargetHealthPool * Share);
	}

	/** `area_of_effect`, read by `UCataclysmSkillTemplate::AreaOfEffectMultiplier`. */
	void ProbeConditionedAreaOfEffect(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		UCataclysmSelfBuffSkill* Skill = SupportBuffOn(Fighter);
		if (!Test.TestNotNull(TEXT("a skill"), Skill))
		{
			return;
		}
		ConditionedBelowHalf(Fighter, TEXT("area_of_effect"), ECataclysmStatBucket::Increased, 50.0f, 100.0f);
		Test.TestEqual(TEXT("area_of_effect at full health: 1"), Skill->AreaOfEffectMultiplier(), 1.0f, 0.001f);
		AtHealthShare(Fighter, 0.4f);
		Test.TestEqual(TEXT("area_of_effect is asked for, so below half health 50% increased gives 1.5"),
					   Skill->AreaOfEffectMultiplier(), 1.5f, 0.001f);
	}

	/**
	 * `projectile_count`, read by `UCataclysmProjectileSkill::ExtraProjectilesWithRows` with the skill's tags: the second
	 * Soul Collector vow's extra projectile, under a Fervour threshold (the Death trees' slice C3d). Conditioned here below
	 * half health, which any asker with the wearer's state judges.
	 */
	void ProbeConditionedProjectileCount(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		const UCataclysmProjectileSkill* Skill = ProjectileSkillOn(Holder);
		if (!Test.TestNotNull(TEXT("a projectile skill"), Skill))
		{
			return;
		}
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = 1.0f;
		Row.Condition = ECataclysmStatCondition::HealthBelowPercent;
		Row.ConditionValue = 50.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmProjectileSkill::ProjectileCountStat));
		Line.Base = 0.0f;
		Line.Modifiers = {Row};
		Holder.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		Holder.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 1000.0f);
		Holder.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 1000.0f);
		Test.TestEqual(TEXT("projectile_count at full health: none added"), Skill->ExtraProjectilesWithRows(), 0);
		Holder.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 400.0f);
		Test.TestEqual(TEXT("projectile_count is asked for, so below half health one is added"),
					   Skill->ExtraProjectilesWithRows(), 1);
	}

	/**
	 * `dot_damage`, scaled by the seconds the creature struck has stayed poisoned by the asker: the Shadow's Festering.
	 * The Death trees' slice C6b4 (2026-11-25). Asked as a tick asks it in
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`: once with the creature it lands on and once with no
	 * target, the tick's figure taking the ratio. A real Poison of the holder's is laid on a real creature. At once the
	 * ratio is 1 (no whole second yet); 3 seconds later, 1.03.
	 */
	/**
	 * `minion_attack_speed`, read by `UCataclysmCommand::AttackIntervalScaleFor` through the summoner's
	 * `IncreasesForStat`, with the summoner's state. The Death trees' slice C6d2 (2026-11-25), shipped scaled by the
	 * summoner's own stacks (Avenging Dead). 50% increased for one stack: a follower's attack interval is 1 / 1.5 of
	 * what it was once the stack is granted. A RATIO TO ITS OWN FIRST READING, so it does not depend on the interval.
	 */
	void ProbeScaledMinionAttackSpeed(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
		const FName Key(TEXT("Probe_minion_attack_speed"));
		FCataclysmStatModifier PerStack;
		PerStack.Bucket = ECataclysmStatBucket::Increased;
		PerStack.Source = ECataclysmModifierSource::PassiveKeystone;
		PerStack.Value = 50.0f;
		PerStack.Scale = ECataclysmStatScale::PerOwnStack;
		PerStack.ScaleStep = 1.0f;
		PerStack.ScaleMaxSteps = 1;
		PerStack.StackKey = Key;
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.FindOrAdd(FName(TEXT("minion_attack_speed"))).Modifiers = {PerStack};
		Summoner.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
			Summoner.Actor, FVector(3.0f * M, 0, 0), /*Lifetime=*/20.0f, /*bBurns=*/false, TEXT("Imp"));
		if (!Test.TestNotNull(TEXT("minion_attack_speed: an Imp"), Imp))
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
		const float Before = UCataclysmCommand::AttackIntervalScaleFor(Imp, nullptr);
		Summoner.AbilitySystem->GrantOwnStack(Key, /*WindowSeconds=*/60.0f, /*Cap=*/1);
		const float After = UCataclysmCommand::AttackIntervalScaleFor(Imp, nullptr);
		if (!Test.TestTrue(TEXT("minion_attack_speed: the interval is positive"), Before > 0.0f && After > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("minion_attack_speed is asked with the summoner's state, so one stack makes the interval 1/1.5"),
					   After / Before, 1.0f / 1.5f, 0.001f);
	}

	void ProbeScaledDotDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		ACataclysmEnemyCharacter* Creature =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(300.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
		const FGameplayTag Poison = FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Poison")), false);
		if (!Test.TestNotNull(TEXT("a creature"), Creature) || !Test.TestTrue(TEXT("the Poison tag"), Poison.IsValid()))
		{
			return;
		}
		Creature->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Creature->SetHealth(1'000'000.0f);
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Increased;
		Row.Source = ECataclysmModifierSource::PassiveKeystone;
		Row.Value = 1.0f;
		Row.Scale = ECataclysmStatScale::PerSecondPoisonedByYou;
		Row.ScaleStep = 1.0f;
		Row.ScaleMaxSteps = 10;
		Row.RequiredTags.AddTag(Poison);
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(TEXT("dot_damage")));
		Line.Base = 100.0f;
		Line.Modifiers = {Row};
		Fighter.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		if (!Test.TestTrue(TEXT("the holder's Poison is laid"),
						   UCataclysmSkillEffects::ApplyDamageOverTime(Fighter.Actor, Creature, 1.0f, 30.0f, Poison,
																	   /*bScalesWithInstigator=*/false)))
		{
			return;
		}
		const FGameplayTagContainer Tags(Poison);
		const auto Ratio = [&Fighter, Creature, &Tags]()
		{
			const float OnThisTarget = Fighter.AbilitySystem->StatForSkill(
				FName(TEXT("dot_damage")), Tags, 100.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Creature);
			const float OnNoTarget = Fighter.AbilitySystem->StatForSkill(FName(TEXT("dot_damage")), Tags, 100.0f);
			return OnNoTarget > 0.0f ? OnThisTarget / OnNoTarget : 0.0f;
		};
		Test.TestEqual(TEXT("dot_damage by the seconds poisoned: control, 1 at once"), Ratio(), 1.0f, 0.001f);
		CataclysmTestWorld::RunClock(World, 3.05f);
		Test.TestEqual(TEXT("and 1.03 after 3 seconds, so it is asked with the creature"), Ratio(), 1.03f, 0.001f);
	}

	/**
	 * `projectile_count`, read by `UCataclysmProjectileSkill::ExtraProjectilesWithRows` through the pipeline, scaled by
	 * the class resource held: the Soul Collector's Soul Barrage, "+1 projectile for every 10 Fervour held". The Death
	 * trees' slice C6a (2026-11-25). The holder is given a Fervour pool: at 0 held no projectile is added, at 20 two.
	 */
	void ProbeScaledProjectileCount(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		const UCataclysmProjectileSkill* Skill = ProjectileSkillOn(Holder);
		if (!Test.TestNotNull(TEXT("a projectile skill"), Skill))
		{
			return;
		}
		Holder.AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Holder.Actor));
		Holder.AbilitySystem->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
													  100.0f);
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = 1.0f;
		Row.Scale = ECataclysmStatScale::PerPointOfClassResourceHeld;
		Row.ScaleStep = 10.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmProjectileSkill::ProjectileCountStat));
		Line.Base = 0.0f;
		Line.Modifiers = {Row};
		Holder.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		Holder.AbilitySystem->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
													  0.0f);
		Test.TestEqual(TEXT("projectile_count at 0 Fervour held: none added"), Skill->ExtraProjectilesWithRows(), 0);
		Holder.AbilitySystem->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
													  20.0f);
		Test.TestEqual(TEXT("projectile_count is asked for with its scale, so at 20 held two are added"),
					   Skill->ExtraProjectilesWithRows(), 2);
	}

	/**
	 * `cooldowns_recover_faster_percent`, read by `UCataclysmAbilitySystemComponent::FervourThresholdStep`: the fourth
	 * Soul Collector vow's clause, under a Fervour threshold (the Death trees' slice C3d). Conditioned here below half
	 * health.
	 */
	void ProbeConditionedCooldownsRecoverFaster(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		UCataclysmGameplayAbility::ApplyCooldownEffect(
			Fighter.AbilitySystem, UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Heavy), 10.0f);
		ConditionedBelowHalf(Fighter, UCataclysmAbilitySystemComponent::CooldownsRecoverFasterPercentStat,
							 ECataclysmStatBucket::Flat, 100.0f, 0.0f);
		Test.TestEqual(TEXT("cooldowns_recover_faster_percent at full health: a step takes nothing off"),
					   Fighter.AbilitySystem->FervourThresholdStep(1.0f), 0.0f);
		AtHealthShare(Fighter, 0.4f);
		Test.TestEqual(TEXT("cooldowns_recover_faster_percent is asked for, so below half health a step takes a second"),
					   Fighter.AbilitySystem->FervourThresholdStep(1.0f), 1.0f, 0.001f);
	}

	/**
	 * `skill_range`, read as increases by `UCataclysmAbilitySystemComponent::IncreasesForStat` with the character's
	 * state: the Shadow's Hunting Leap under `seconds_after_kill` (the Death trees' slice C4a, 2026-11-25). Conditioned
	 * here below half health.
	 */
	void ProbeConditionedSkillRange(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		ConditionedBelowHalf(Fighter, TEXT("skill_range"), ECataclysmStatBucket::Increased, 50.0f, 0.0f);
		const FName Range(TEXT("skill_range"));
		Test.TestEqual(TEXT("skill_range at full health: nothing increased"),
					   Fighter.AbilitySystem->IncreasesForStat(Range, FGameplayTagContainer()), 0.0f, 0.001f);
		AtHealthShare(Fighter, 0.4f);
		Test.TestEqual(TEXT("skill_range is asked for, so below half health 50% increased"),
					   Fighter.AbilitySystem->IncreasesForStat(Range, FGameplayTagContainer()), 0.5f, 0.001f);
	}

	/**
	 * `class_resource_generation`, read by `UCataclysmAbilitySystemComponent::ClassResourceGainScaled` with the
	 * character's state, so a conditioned row on it holds (the Death trees' slice C4b1, 2026-11-25, for Any Fuel, which
	 * the keystone rework retired, issue #2951). Conditioned here below half health, on the rate's base of 100: a gain of 10 is 10 at full health
	 * and 15 below half.
	 */
	void ProbeConditionedClassResourceGeneration(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		ConditionedBelowHalf(Fighter, TEXT("class_resource_generation"), ECataclysmStatBucket::Increased, 50.0f,
							 UCataclysmAbilitySystemComponent::NormalClassResourceGeneration);
		Test.TestEqual(TEXT("class_resource_generation at full health: a gain of 10 stays 10"),
					   UCataclysmAbilitySystemComponent::ClassResourceGainScaled(Fighter.AbilitySystem, 10.0f), 10.0f,
					   0.001f);
		AtHealthShare(Fighter, 0.4f);
		Test.TestEqual(TEXT("class_resource_generation is asked with the state, so below half health 15"),
					   UCataclysmAbilitySystemComponent::ClassResourceGainScaled(Fighter.AbilitySystem, 10.0f), 15.0f,
					   0.001f);
	}

	/** `cooldown_reduction`, read by `UCataclysmGameplayAbility::CooldownAfterReduction`. */
	void ProbeConditionedCooldownReduction(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		ConditionedBelowHalf(Fighter, TEXT("cooldown_reduction"), ECataclysmStatBucket::Flat, 50.0f, 0.0f);
		const float Full = UCataclysmGameplayAbility::CooldownAfterReduction(Fighter.AbilitySystem, 4.0f);
		AtHealthShare(Fighter, 0.4f);
		const float Hurt = UCataclysmGameplayAbility::CooldownAfterReduction(Fighter.AbilitySystem, 4.0f);
		Test.TestEqual(TEXT("cooldown_reduction at full health: the stated four seconds"), Full, 4.0f, 0.001f);
		Test.TestTrue(FString::Printf(TEXT("cooldown_reduction is asked for, so below half health the cooldown is "
										   "shorter: %.3f against %.3f"), Hurt, Full),
					  Hurt < Full - 0.1f);
	}

	/** `dot_damage`, read by `UCataclysmSkillEffects::DamageOverTimeNumbers` when an effect is applied. */
	void ProbeConditionedDotDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		ConditionedBelowHalf(Fighter, TEXT("dot_damage"), ECataclysmStatBucket::Increased, 50.0f, 100.0f);
		const FGameplayTagContainer Burn(UCataclysmSkillEffects::BurnTag());
		const float Full = UCataclysmSkillEffects::DamageOverTimeNumbers(
			Fighter.AbilitySystem, 100.0f, 5.0f, Burn).DamagePerTick;
		AtHealthShare(Fighter, 0.4f);
		const float Hurt = UCataclysmSkillEffects::DamageOverTimeNumbers(
			Fighter.AbilitySystem, 100.0f, 5.0f, Burn).DamagePerTick;
		if (!Test.TestTrue(TEXT("a tick is priced at something at full health"), Full > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("dot_damage is asked for, so a tick priced below half health is half again"),
					   Hurt / Full, 1.5f, 0.001f);
	}

	/**
	 * `damage_over_time_taken`, read by `UCataclysmDamageCalculation::Resolve` when a tick arrives.
	 *
	 * UNDER `while_moving` AND NOT BELOW HALF HEALTH, because the row this stands for is "you take more damage
	 * over time while moving". The same wearer is asked standing, moving and standing again, so the standing
	 * figure is the control on both sides.
	 */
	void ProbeConditionedDamageOverTimeTaken(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Wearer(World, /*AttackDamage=*/0.0f);
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::More;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = 100.0f;
		Row.Condition = ECataclysmStatCondition::WhileMoving;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmDamageCalculation::DamageOverTimeTakenStat));
		Line.Base = 100.0f;
		Line.Modifiers = {Row};
		Wearer.AbilitySystem->SetStatInputs(MoveTemp(Inputs));

		const FCataclysmIncomingHit Tick = TickOf(100.0f, UCataclysmSkillEffects::BurnTag());
		const auto Taken = [&Tick, &Wearer]()
		{
			return ResolveATick(Tick, Wearer.AbilitySystem).DealtToHealth;
		};
		Wearer.AbilitySystem->NoteDidNotMove();
		const float Standing = Taken();
		if (!Test.TestTrue(TEXT("damage_over_time_taken: a standing wearer takes something from a tick"),
						   Standing > 0.0f))
		{
			return;
		}
		Wearer.AbilitySystem->NoteMovedMetres(1.0f);
		Test.TestEqual(TEXT("damage_over_time_taken is asked for, so the same tick on the wearer moving is doubled"),
					   Taken(), Standing * 2.0f, 0.01f);
		Wearer.AbilitySystem->NoteDidNotMove();
		Test.TestEqual(TEXT("damage_over_time_taken: and standing again the tick is what it was"),
					   Taken(), Standing, 0.01f);
	}

	/** `mana_pool_becomes_health`, read by `UCataclysmSkillTemplate::ManaPoolBecomesHealth`. */
	void ProbeConditionedManaPoolBecomesHealth(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		ConditionedBelowHalf(Fighter, UCataclysmSkillTemplate::ManaPoolBecomesHealthStat,
							 ECataclysmStatBucket::Flat, 1.0f, 0.0f);
		Test.TestFalse(TEXT("mana_pool_becomes_health at full health: no"),
					   UCataclysmSkillTemplate::ManaPoolBecomesHealth(Fighter.AbilitySystem));
		AtHealthShare(Fighter, 0.4f);
		Test.TestTrue(TEXT("mana_pool_becomes_health is asked for, so below half health: yes"),
					  UCataclysmSkillTemplate::ManaPoolBecomesHealth(Fighter.AbilitySystem));
	}

	/** `block_chance`, read by `UCataclysmDamageCalculation::Resolve` at the block step. */
	void ProbeConditionedBlockChance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		ConditionedBelowHalf(Defender, TEXT("block_chance"), ECataclysmStatBucket::Flat, 100.0f, 0.0f);
		FCataclysmIncomingHit Blow;
		Blow.Damage = 100.0f;
		const auto Blocks = [&Blow, &Defender]()
		{
			return UCataclysmDamageCalculation::Resolve(
				Blow, Defender.AbilitySystem, /*Tier=*/1, /*EvasionRoll=*/100.0f,
				/*BlockRoll=*/50.0f).bBlocked;
		};
		Test.TestFalse(TEXT("block_chance at full health: a roll of 50 is not blocked"), Blocks());
		AtHealthShare(Defender, 0.4f);
		Test.TestTrue(TEXT("block_chance is asked for, so below half health the same roll is blocked"), Blocks());
	}

	/**
	 * What one blow of 100% does to a defender, from a striker that never
	 * critically strikes unless `CritRoll` says so. The three probes below price a
	 * real hit, because that is where these three stats are asked for.
	 */
	FCataclysmDamageResult OneBlow(FScopedFighter& Striker, FScopedFighter& Defender)
	{
		FCataclysmDamageResult Result;
		UCataclysmSkillEffects::ApplyHit(Striker.Actor, Defender.Actor, 100.0f,
										 FGameplayTagContainer(), FCataclysmHitDelivery(), &Result);
		return Result;
	}

	/** Pin the critical strike roll for a probe's length. A roll of 100 never critically strikes. */
	struct FPinnedCritRoll
	{
		explicit FPinnedCritRoll(float Value)
			: Roll(IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.CritRoll")))
		{
			if (Roll)
			{
				Previous = Roll->GetFloat();
				Roll->Set(Value, ECVF_SetByConsole);
			}
		}
		~FPinnedCritRoll()
		{
			if (Roll)
			{
				Roll->Set(Previous, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Roll = nullptr;
		float Previous = 0.0f;
	};

	/** `armor_penetration`, read where a hit is priced, with the striker's state. */
	void ProbeConditionedArmorPenetration(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedCritRoll NeverCritical(100.0f);
		FScopedFighter Full(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Hurt(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		Defender.AbilitySystem->SetNumericAttributeBase(Combat::GetArmorAttribute(), 1000.0f);
		for (FScopedFighter* Striker : {&Full, &Hurt})
		{
			ConditionedBelowHalf(*Striker, TEXT("armor_penetration"), ECataclysmStatBucket::Flat, 100.0f, 0.0f);
		}
		AtHealthShare(Hurt, 0.4f);
		const FCataclysmDamageResult AtFull = OneBlow(Full, Defender);
		const FCataclysmDamageResult WhenHurt = OneBlow(Hurt, Defender);
		if (!Test.TestTrue(TEXT("armour takes a share of the blow from the striker at full health"),
				AtFull.RemovedByArmour > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("armor_penetration is asked for, so the striker below half health loses nothing to armour"),
					   WhenHurt.RemovedByArmour, 0.0f, 0.01f);
	}

	/** `penetration`, read where a hit is priced, with the striker's state. */
	void ProbeConditionedPenetration(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedCritRoll NeverCritical(100.0f);
		FScopedFighter Full(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Hurt(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		Defender.AbilitySystem->SetNumericAttributeBase(
			UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 50.0f);
		for (FScopedFighter* Striker : {&Full, &Hurt})
		{
			ConditionedBelowHalf(*Striker, TEXT("penetration"), ECataclysmStatBucket::Flat, 100.0f, 0.0f);
		}
		AtHealthShare(Hurt, 0.4f);
		const float AtFull = OneBlow(Full, Defender).DealtToHealth;
		const float WhenHurt = OneBlow(Hurt, Defender).DealtToHealth;
		if (!Test.TestTrue(TEXT("the blow from the striker at full health lands for something"), AtFull > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("penetration is asked for, so the striker below half health meets no resistance "
							"and deals twice what fifty resistance let through"),
					   WhenHurt / AtFull, 2.0f, 0.01f);
	}

	/** `crit_multiplier`, read where a hit is priced, with the striker's state. */
	void ProbeConditionedCritMultiplier(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedCritRoll AlwaysCritical(0.0f);
		FScopedFighter Full(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Hurt(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		for (FScopedFighter* Striker : {&Full, &Hurt})
		{
			Striker->AbilitySystem->SetNumericAttributeBase(Combat::GetCritChanceAttribute(), 100.0f);
			ConditionedBelowHalf(*Striker, TEXT("crit_multiplier"), ECataclysmStatBucket::Flat, 100.0f, 150.0f);
		}
		AtHealthShare(Hurt, 0.4f);
		const FCataclysmDamageResult AtFull = OneBlow(Full, Defender);
		const FCataclysmDamageResult WhenHurt = OneBlow(Hurt, Defender);
		if (!Test.TestTrue(TEXT("both blows landed and critically struck"),
				AtFull.bWasCritical && WhenHurt.bWasCritical && AtFull.DealtToHealth > 0.0f))
		{
			return;
		}
		Test.TestTrue(FString::Printf(TEXT("crit_multiplier is asked for, so the striker below half health's "
										   "critical strike deals more: %.1f against %.1f"),
						  WhenHurt.DealtToHealth, AtFull.DealtToHealth),
					  WhenHurt.DealtToHealth > AtFull.DealtToHealth * 1.2f);
	}

	/**
	 * `crit_chance_past_cap_to_multiplier`, read where a hit is priced. The War trees' engine slice E3 (2026-11-27), Hair
	 * Trigger. Two strikers with 200% critical strike chance and a multiplier of 150; the one holding it adds 50, so its
	 * certain critical strike deals more. The 200 come through the pipeline (`crit_chance` flat 200 on a line of base
	 * nought), because the attribute itself is clamped to its ceiling when it is written.
	 */
	void ProbeCritChancePastCapToMultiplier(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedCritRoll AlwaysCritical(0.0f);
		FScopedFighter Plain(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		for (FScopedFighter* Striker : {&Plain, &Holding})
		{
			Striker->AbilitySystem->SetNumericAttributeBase(Combat::GetCritChanceAttribute(), 100.0f);
			Striker->AbilitySystem->SetNumericAttributeBase(Combat::GetCritMultiplierAttribute(), 150.0f);
		}
		// 200 ON A LINE WHOSE BASE IS NOUGHT: `GrantFlats` writes the line from nothing, so the attribute's 100 is not
		// under it (war-w1's first run: with 100 here both blows dealt 1500).
		GrantFlats(Plain.Actor, {{FName(TEXT("crit_chance")), 200.0f}});
		GrantFlats(Holding.Actor,
				   {{FName(TEXT("crit_chance")), 200.0f}, {FName(TEXT("crit_chance_past_cap_to_multiplier")), 1.0f}});
		const FCataclysmDamageResult Without = OneBlow(Plain, Defender);
		const FCataclysmDamageResult With = OneBlow(Holding, Defender);
		if (!Test.TestTrue(TEXT("both blows landed and critically struck"),
				Without.bWasCritical && With.bWasCritical && Without.DealtToHealth > 0.0f))
		{
			return;
		}
		Test.TestTrue(FString::Printf(TEXT("crit_chance_past_cap_to_multiplier is read: the 100 past the cap add 50 to the "
										   "multiplier, so the critical strike deals more: %.1f against %.1f"),
						  With.DealtToHealth, Without.DealtToHealth),
					  With.DealtToHealth > Without.DealtToHealth * 1.1f);
	}

	/**
	 * One blow of 1000 at a defender whose block chance attribute is 50 and whose `block_chance` line is 50 less 80%,
	 * so 10, with the block roll pinned at 20 by the caller. Returns whether it was blocked. War trees E3.
	 */
	bool BlockedUnderAFloor(UWorld* World, FScopedFighter& Defender, TMap<FName, FCataclysmStatInputs>&& Extra)
	{
		FScopedFighter Attacker(World, /*AttackDamage=*/1000.0f);
		Defender.AbilitySystem->SetNumericAttributeBase(Combat::GetBlockChanceAttribute(), 50.0f);
		FCataclysmStatModifier Less;
		Less.Bucket = ECataclysmStatBucket::More;
		Less.Source = ECataclysmModifierSource::Enchantment;
		Less.Value = -80.0f;
		FCataclysmStatInputs& Chance = Extra.FindOrAdd(FName(TEXT("block_chance")));
		Chance.Base = 50.0f;
		Chance.Modifiers.Add(Less);
		Cast<UCataclysmAbilitySystemComponent>(Defender.AbilitySystem)->SetStatInputs(MoveTemp(Extra));
		FCataclysmDamageResult Result;
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Defender.Actor, 100.0f, FGameplayTagContainer(),
										 FCataclysmHitDelivery(), &Result);
		return Result.bBlocked;
	}

	/**
	 * `block_chance_floor`, read by `UCataclysmDamageCalculation::Resolve` at the block step. The War trees' engine slice
	 * E3 (2026-11-27), Eye of the Storm. A chance reduced from 50 to 10 misses a roll of 20; with a floor of 30 it is
	 * held at 30 and blocks.
	 */
	void ProbeBlockChanceFloor(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedRoll Critical(TEXT("Cataclysm.CritRoll"), 100.0f);
		const FPinnedRoll Block(TEXT("Cataclysm.BlockRoll"), 20.0f);
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Floored(World, /*AttackDamage=*/0.0f);
		TMap<FName, FCataclysmStatInputs> Floor;
		FCataclysmStatModifier Thirty;
		Thirty.Value = 30.0f;
		Floor.FindOrAdd(FName(UCataclysmDamageCalculation::BlockChanceFloorStat)).Modifiers.Add(Thirty);
		Test.TestFalse(TEXT("control: a chance reduced to 10 does not block a roll of 20"),
					   BlockedUnderAFloor(World, Plain, {}));
		Test.TestTrue(TEXT("block_chance_floor is read: held at 30, it blocks the roll of 20"),
					  BlockedUnderAFloor(World, Floored, MoveTemp(Floor)));
	}

	/**
	 * `block_chance_floor` under a condition. The War trees' engine slice E3, shipped under `enemies_in_reach_at_least`
	 * (Eye of the Storm); a Fervour condition stands for it, on a defender holding 50 of 100.
	 */
	void ProbeConditionedBlockChanceFloor(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedRoll Critical(TEXT("Cataclysm.CritRoll"), 100.0f);
		const FPinnedRoll Block(TEXT("Cataclysm.BlockRoll"), 20.0f);
		const auto Floored = [World](float AbovePercent)
		{
			FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
			GiveAFervourPool(Defender);
			Defender.AbilitySystem->SetNumericAttributeBase(
				UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 50.0f);
			TMap<FName, FCataclysmStatInputs> Floor;
			FCataclysmStatModifier Thirty;
			Thirty.Value = 30.0f;
			Thirty.Condition = ECataclysmStatCondition::ClassResourceAbovePercent;
			Thirty.ConditionValue = AbovePercent;
			Floor.FindOrAdd(FName(UCataclysmDamageCalculation::BlockChanceFloorStat)).Modifiers.Add(Thirty);
			return BlockedUnderAFloor(World, Defender, MoveTemp(Floor));
		};
		Test.TestFalse(TEXT("block_chance_floor under a refused condition: the reduced chance misses"), Floored(60.0f));
		Test.TestTrue(TEXT("and under one that holds, the floor blocks"), Floored(30.0f));
	}

	/**
	 * The Last Bastion's three figures, read where a lethal blow is saved (`UCataclysmVitalAttributeSet`). The War trees'
	 * engine slice E3 (2026-11-27). A blow of 100,000 that is blocked would still kill a defender of 10,000 health; one
	 * holding the save is left at 1 health, gains 100 Fervour and is immune to damage. A second blocked lethal blow at
	 * once is not saved: the clock is 120 seconds. The plain defender dies.
	 */
	void ProbeBlockedLethalHitSurvived(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedRoll Critical(TEXT("Cataclysm.CritRoll"), 100.0f);
		const FPinnedRoll Block(TEXT("Cataclysm.BlockRoll"), 0.0f);
		FScopedFighter Attacker(World, /*AttackDamage=*/100000.0f);
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Holding);
		for (FScopedFighter* Defender : {&Plain, &Holding})
		{
			Defender->AbilitySystem->SetNumericAttributeBase(Combat::GetBlockChanceAttribute(), 100.0f);
		}
		GrantFlats(Holding.Actor, {{FName(UCataclysmAbilitySystemComponent::BlockedLethalHitSurvivedEverySecondsStat), 120.0f},
								   {FName(UCataclysmAbilitySystemComponent::ImmuneAfterBlockedLethalHitSecondsStat), 2.0f},
								   {FName(UCataclysmAbilitySystemComponent::FervourOnBlockedLethalHitSurvivedStat), 100.0f}});
		const auto Strike = [&Attacker](FScopedFighter& Defender)
		{
			FCataclysmDamageResult Result;
			UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Defender.Actor, 100.0f, FGameplayTagContainer(),
											 FCataclysmHitDelivery(), &Result);
			return Result;
		};
		const FCataclysmDamageResult OnPlain = Strike(Plain);
		const FCataclysmDamageResult OnHolding = Strike(Holding);
		UCataclysmAbilitySystemComponent* Saved = Cast<UCataclysmAbilitySystemComponent>(Holding.AbilitySystem);
		if (!Test.TestTrue(TEXT("both blows were blocked"), OnPlain.bBlocked && OnHolding.bBlocked) || !Saved)
		{
			return;
		}
		Test.TestEqual(TEXT("control: the plain defender is killed"),
					   Plain.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute()), 0.0f, 0.001f);
		Test.TestEqual(TEXT("blocked_lethal_hit_survived_every_seconds is read: the holder is left at 1 health"),
					   Holding.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute()), 1.0f, 0.001f);
		Test.TestEqual(TEXT("fervour_on_blocked_lethal_hit_survived is read: 100 Fervour gained"),
					   Holding.AbilitySystem->GetNumericAttribute(
						   UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()),
					   100.0f, 0.001f);
		Test.TestTrue(TEXT("damage_immunity_after_blocked_lethal_hit_seconds is read: the holder is immune to damage"),
					  Saved->IsDamageImmune());
		Test.TestFalse(TEXT("and the save waits its 120 seconds"), Saved->MaySurviveBlockedLethalHit());
	}

	/**
	 * `combat_seconds_fall_slower`, read by `UCataclysmAbilitySystemComponent::CombatSecondsHeld`. The War trees' engine
	 * slice E3 (2026-11-27), Grinding Advance. Two characters each take one combat event and the world runs on past the
	 * lapse; the seconds held fall half as fast for the one holding the flag, so it holds more.
	 */
	void ProbeCombatSecondsFallSlower(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlat(Holding.Actor, TEXT("combat_seconds_fall_slower"), 1.0f);
		UCataclysmAbilitySystemComponent* PlainSystem = Cast<UCataclysmAbilitySystemComponent>(Plain.AbilitySystem);
		UCataclysmAbilitySystemComponent* HoldingSystem = Cast<UCataclysmAbilitySystemComponent>(Holding.AbilitySystem);
		if (!PlainSystem || !HoldingSystem)
		{
			return;
		}
		PlainSystem->NoteHitDealt();
		HoldingSystem->NoteHitDealt();
		// TEN SECONDS IN COMBAT: an event each second keeps the combat going.
		for (int32 Second = 0; Second < 10; ++Second)
		{
			World->TimeSeconds += 1.0f;
			PlainSystem->NoteHitDealt();
			HoldingSystem->NoteHitDealt();
		}
		// THEN OUT OF COMBAT: the 3 second lapse and 4 more.
		for (int32 Second = 0; Second < 7; ++Second)
		{
			World->TimeSeconds += 1.0f;
		}
		const float PlainHeld = PlainSystem->CombatSecondsHeld();
		const float HoldingHeld = HoldingSystem->CombatSecondsHeld();
		Test.TestTrue(*FString::Printf(TEXT("control: out of combat, the plain character's seconds held fell: %.2f"),
					  PlainHeld), PlainHeld >= 0.0f && PlainHeld < 12.0f);
		Test.TestTrue(*FString::Printf(TEXT("combat_seconds_fall_slower is read: the holder keeps more, %.2f against %.2f"),
									   HoldingHeld, PlainHeld),
					  HoldingHeld > PlainHeld + 1.0f);
	}

	/**
	 * `critical_penetration`, asked in `UCataclysmVitalAttributeSet` where resistance penetration is and added in
	 * `UCataclysmDamageCalculation::Resolve` only once the blow has critically struck. The War trees' engine slice E2
	 * (2026-11-27), Glass Cannon. Two attackers critically strike, at a multiplier of 100 so the crit changes nothing, a
	 * defender with 50 of every resistance; the one carrying 50 meets none and deals twice as much.
	 */
	void ProbeCriticalPenetration(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedCritRoll AlwaysCritical(0.0f);
		FScopedFighter Plain(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Piercing(World, /*AttackDamage=*/1000.0f);
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		Defender.AbilitySystem->SetNumericAttributeBase(
			UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 50.0f);
		for (FScopedFighter* Striker : {&Plain, &Piercing})
		{
			Striker->AbilitySystem->SetNumericAttributeBase(Combat::GetCritChanceAttribute(), 100.0f);
			Striker->AbilitySystem->SetNumericAttributeBase(Combat::GetCritMultiplierAttribute(), 100.0f);
		}
		GrantFlat(Piercing.Actor, UCataclysmDamageCalculation::CriticalPenetrationStat, 50.0f);
		const FCataclysmDamageResult Kept = OneBlow(Plain, Defender);
		const FCataclysmDamageResult Pierced = OneBlow(Piercing, Defender);
		if (!Test.TestTrue(TEXT("both blows critically struck and dealt something"),
				Kept.bWasCritical && Pierced.bWasCritical && Kept.DealtToHealth > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("critical_penetration is read: the critical blow meets no resistance and deals twice as much"),
					   Pierced.DealtToHealth / Kept.DealtToHealth, 2.0f, 0.01f);
	}

	/**
	 * `blood_for_blood_reflect_percent`, read by `UCataclysmAbilitySystemComponent::ReflectBloodForBlood` for a blow
	 * taken. Blood for Blood, ruled 2026-11-27. A defender holding 50 with an empty Fervour pool sends half of what got
	 * through back to its attacker; with a full pool, all of it; a plain defender sends nothing.
	 */
	void ProbeBloodForBloodReflectPercent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedCritRoll NeverCritical(100.0f);
		const auto Reflected = [World](bool bHolds, float FervourHeld, float& OutDealt)
		{
			FScopedFighter Attacker(World, /*AttackDamage=*/1000.0f);
			FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
			GiveAFervourPool(Defender);
			Defender.AbilitySystem->SetNumericAttributeBase(
				UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), FervourHeld);
			if (bHolds)
			{
				GrantFlat(Defender.Actor, UCataclysmAbilitySystemComponent::BloodForBloodReflectPercentStat, 50.0f);
			}
			const float Before = Attacker.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
			OutDealt = OneBlow(Attacker, Defender).DealtToHealth;
			return Before - Attacker.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
		};
		float Dealt = 0.0f;
		const float Plain = Reflected(false, 0.0f, Dealt);
		Test.TestEqual(TEXT("control: a plain defender sends nothing back"), Plain, 0.0f, 0.01f);
		const float Half = Reflected(true, 0.0f, Dealt);
		if (!Test.TestTrue(TEXT("the blow got through"), Dealt > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("blood_for_blood_reflect_percent is read: an empty pool sends back half"), Half / Dealt, 0.5f,
					   0.01f);
		const float Whole = Reflected(true, 100.0f, Dealt);
		Test.TestEqual(TEXT("and a full pool all of it"), Whole / Dealt, 1.0f, 0.01f);
	}

	// ------------------------------------------------------------------------
	// THE SEVEN THE SHIPPED PASSIVES CONDITION THAT WERE READ AND NOT RUN.
	// Issue #2236. Each was listed in `READ_FROM_THE_CODE_AND_NOT_PROBED` in
	// `tools/tests/test_every_conditioned_stat_has_an_asker.py`, on the strength
	// of reading its consumer on 2026-10-06. Each probe below is the shape of the
	// ones above, read through the function the game calls.
	// ------------------------------------------------------------------------

	/**
	 * `cooldown_skip_chance`, read by `UCataclysmGameplayAbility::CooldownIsSkipped`.
	 * Shipped under `health_at_or_below` 35 (`Masochist_basic_ll_a2`; 5 until the tree
	 * rework of 2026-11-24). The roll is
	 * pinned at 50, so a chance of 100 skips and a chance of nothing does not.
	 */
	void ProbeConditionedCooldownSkipChance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		const UCataclysmSelfBuffSkill* Skill = SupportBuffOn(Fighter);
		if (!Test.TestNotNull(TEXT("a skill"), Skill))
		{
			return;
		}
		const FPinnedRoll Roll(TEXT("Cataclysm.CooldownSkipRoll"), 50.0f);
		ConditionedBelowHalf(Fighter, TEXT("cooldown_skip_chance"), ECataclysmStatBucket::Flat, 100.0f, 0.0f);
		Test.TestFalse(TEXT("cooldown_skip_chance at full health: a roll of 50 skips nothing"),
					   Skill->CooldownIsSkipped(Fighter.AbilitySystem));
		AtHealthShare(Fighter, 0.4f);
		Test.TestTrue(TEXT("cooldown_skip_chance is asked for, so below half health the same roll skips the cooldown"),
					  Skill->CooldownIsSkipped(Fighter.AbilitySystem));
	}

	/**
	 * `debuffs_do_not_expire`, read by `UCataclysmDebuffs::DoNotExpireOn`.
	 * Shipped under `health_above` 50 (`Masochist_capstone_50`).
	 */
	void ProbeConditionedDebuffsDoNotExpire(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		ConditionedBelowHalf(Fighter, UCataclysmDebuffs::DoNotExpireStat, ECataclysmStatBucket::Flat, 1.0f, 0.0f);
		Test.TestFalse(TEXT("debuffs_do_not_expire at full health: no"),
					   UCataclysmDebuffs::DoNotExpireOn(Fighter.AbilitySystem));
		AtHealthShare(Fighter, 0.4f);
		Test.TestTrue(TEXT("debuffs_do_not_expire is asked for, so below half health: yes"),
					  UCataclysmDebuffs::DoNotExpireOn(Fighter.AbilitySystem));
	}

	/**
	 * `fervour_loss_suppressed`, read by `UCataclysmFervour::LossIsSuppressed`.
	 * Shipped under `health_at_or_below` 20 (`Masochist_keystone_ll_kA`). A
	 * Fervour pool first, without which the answer is no for everybody. The
	 * probe's row requires no tag, so healing with no tags is enough to ask.
	 */
	void ProbeConditionedFervourLossSuppressed(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Fighter);
		ConditionedBelowHalf(Fighter, UCataclysmFervour::LossSuppressedStat, ECataclysmStatBucket::Flat, 1.0f, 0.0f);
		Test.TestFalse(TEXT("fervour_loss_suppressed at full health: no"),
					   UCataclysmFervour::LossIsSuppressed(Fighter.AbilitySystem, FGameplayTagContainer()));
		AtHealthShare(Fighter, 0.4f);
		Test.TestTrue(TEXT("fervour_loss_suppressed is asked for, so below half health: yes"),
					  UCataclysmFervour::LossIsSuppressed(Fighter.AbilitySystem, FGameplayTagContainer()));
	}

	/**
	 * `fervour_per_cast`, read by `UCataclysmFervour::GainForCast`. Shipped under
	 * `health_below` 20 (`Masochist_capstone_200`). A Fervour pool of 100 from
	 * empty, so a cast's 10 fits under it.
	 */
	void ProbeConditionedFervourPerCast(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Fighter);
		ConditionedBelowHalf(Fighter, UCataclysmFervour::PerCastStat, ECataclysmStatBucket::Flat, 10.0f, 0.0f);
		Test.TestEqual(TEXT("fervour_per_cast at full health: a cast grants nothing"),
					   UCataclysmFervour::GainForCast(Fighter.AbilitySystem), 0.0f, 0.001f);
		AtHealthShare(Fighter, 0.4f);
		Test.TestEqual(TEXT("fervour_per_cast is asked for, so below half health a cast grants its 10"),
					   UCataclysmFervour::GainForCast(Fighter.AbilitySystem), 10.0f, 0.001f);
	}

	/**
	 * `fervour_per_kill`, read by `UCataclysmFervour::GainOnOwnKill`. The Death trees of 2026-11-24, shipped under
	 * `target_rarity_is` and `target_rarity_at_least`. A health condition stands for them here, as it does for every
	 * conditioned probe: each is judged against the state the asker hands over, so this measures the ask. With no
	 * slain creature in hand, which the health condition does not need.
	 */
	void ProbeConditionedFervourPerKill(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Fighter);
		ConditionedBelowHalf(Fighter, UCataclysmFervour::PerKillStat, ECataclysmStatBucket::Flat, 10.0f, 0.0f);
		Test.TestEqual(TEXT("fervour_per_kill at full health: a kill pays nothing"),
					   UCataclysmFervour::GainOnOwnKill(Fighter.AbilitySystem, nullptr), 0.0f, 0.001f);
		AtHealthShare(Fighter, 0.4f);
		Test.TestEqual(TEXT("fervour_per_kill is asked for, so below half health a kill pays its 10"),
					   UCataclysmFervour::GainOnOwnKill(Fighter.AbilitySystem, nullptr), 10.0f, 0.001f);
	}

	/**
	 * `max_health`, read by `UCataclysmAbilitySystemComponent::RefreshLiveMaximumHealth`, which writes the attribute. The
	 * Death trees' slice C4d3 (2026-11-25), shipped under `wearing_enemy_modifier` (Wearer of the Dead's Titanic
	 * Resolve); a health condition stands for it, as for every conditioned probe. 50% increased below half health: the
	 * maximum is the 10,000 pool at full health and 15,000 once below half and refreshed.
	 */
	void ProbeConditionedMaxHealth(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		Fighter.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), TargetHealthPool);
		AtHealthShare(Fighter, 1.0f);
		ConditionedBelowHalf(Fighter, TEXT("max_health"), ECataclysmStatBucket::Increased, 50.0f, TargetHealthPool);
		Fighter.AbilitySystem->RefreshLiveMaximumHealth();
		Test.TestEqual(TEXT("max_health at full health: the 10,000 pool"),
					   Fighter.AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute()), TargetHealthPool, 0.01f);
		AtHealthShare(Fighter, 0.4f);
		Fighter.AbilitySystem->RefreshLiveMaximumHealth();
		Test.TestEqual(TEXT("max_health is asked for, so below half health the refresh writes 15,000"),
					   Fighter.AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute()),
					   TargetHealthPool * 1.5f, 0.01f);
	}

	/**
	 * `immune_to_slow`, read by `UCataclysmSkillTemplate::IsImmuneTo` for "Slow", the one function every slow check goes
	 * through. The Death trees' slice C6d1 (2026-11-25), shipped under `minions_in_reach_at_least` (Ringed in Bone); a
	 * health condition stands for it here, as for every conditioned probe: this measures the ask. A flag: any value
	 * above 0 makes the character immune.
	 */
	/**
	 * `immune_to_crowd_control`, read by `UCataclysmSkillTemplate::IsImmuneTo`. The War trees' slice E1 (2026-11-27); a health
	 * condition stands for the shipped one, as for every conditioned probe: this measures the ask.
	 */
	void ProbeConditionedImmuneToCrowdControl(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		AtHealthShare(Fighter, 1.0f);
		ConditionedBelowHalf(Fighter, TEXT("immune_to_crowd_control"), ECataclysmStatBucket::Flat, 1.0f, 0.0f);
		Test.TestFalse(TEXT("immune_to_crowd_control at full health: a knockdown takes hold"),
					   UCataclysmSkillTemplate::IsImmuneTo(Fighter.Actor, TEXT("Knockdown")));
		AtHealthShare(Fighter, 0.4f);
		Test.TestTrue(TEXT("immune_to_crowd_control is asked for, so below half health a knockdown does not"),
					  UCataclysmSkillTemplate::IsImmuneTo(Fighter.Actor, TEXT("Knockdown")));
		Test.TestTrue(TEXT("and it is every crowd control: a stun is refused too"),
					  UCataclysmSkillTemplate::IsImmuneTo(Fighter.Actor, TEXT("Stun")));
	}

	/**
	 * `immune_to_stun`, read by `UCataclysmSkillTemplate::IsImmuneTo`. The War trees' slice E1 (2026-11-27); a health
	 * condition stands for the shipped one, as for every conditioned probe: this measures the ask.
	 */
	void ProbeConditionedImmuneToStun(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		AtHealthShare(Fighter, 1.0f);
		ConditionedBelowHalf(Fighter, TEXT("immune_to_stun"), ECataclysmStatBucket::Flat, 1.0f, 0.0f);
		Test.TestFalse(TEXT("immune_to_stun at full health: a stun takes hold"),
					   UCataclysmSkillTemplate::IsImmuneTo(Fighter.Actor, TEXT("Stun")));
		AtHealthShare(Fighter, 0.4f);
		Test.TestTrue(TEXT("immune_to_stun is asked for, so below half health a stun does not"),
					  UCataclysmSkillTemplate::IsImmuneTo(Fighter.Actor, TEXT("Stun")));
		Test.TestFalse(TEXT("and it is immunity to stun only: a knockdown still takes hold"),
					   UCataclysmSkillTemplate::IsImmuneTo(Fighter.Actor, TEXT("Knockdown")));
	}

	/**
	 * `immune_to_stagger`, read by `UCataclysmSkillTemplate::IsImmuneTo`. The War trees' slice E1 (2026-11-27); a health
	 * condition stands for the shipped one, as for every conditioned probe: this measures the ask.
	 */
	void ProbeConditionedImmuneToStagger(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		AtHealthShare(Fighter, 1.0f);
		ConditionedBelowHalf(Fighter, TEXT("immune_to_stagger"), ECataclysmStatBucket::Flat, 1.0f, 0.0f);
		Test.TestFalse(TEXT("immune_to_stagger at full health: a stagger takes hold"),
					   UCataclysmSkillTemplate::IsImmuneTo(Fighter.Actor, TEXT("Stagger")));
		AtHealthShare(Fighter, 0.4f);
		Test.TestTrue(TEXT("immune_to_stagger is asked for, so below half health a stagger does not"),
					  UCataclysmSkillTemplate::IsImmuneTo(Fighter.Actor, TEXT("Stagger")));
		Test.TestFalse(TEXT("and it is immunity to stagger only: a stun still takes hold"),
					   UCataclysmSkillTemplate::IsImmuneTo(Fighter.Actor, TEXT("Stun")));
	}

	/**
	 * `retaliation_cannot_be_mitigated`, read by `UCataclysmRetaliation` through `StatForSkill`. The War trees' slice E1
	 * (2026-11-27), shipped under `health_below` (Undying Rage). Below half health the whole retaliation reaches the
	 * attacker's health through its armour; at full health the armour takes a share.
	 */
	/**
	 * `retaliation_radius_metres`, read by `UCataclysmRetaliation::RadiusMetresFor` through `StatForSkill`. The War trees'
	 * slice E1 (2026-11-27), shipped under `class_resource_at_maximum` (Outnumbered); a health condition stands for it.
	 */
	void ProbeConditionedRetaliationRadius(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		AtHealthShare(Fighter, 1.0f);
		ConditionedBelowHalf(Fighter, TEXT("retaliation_radius_metres"), ECataclysmStatBucket::Flat, 4.0f, 0.0f);
		const float AtFull = UCataclysmRetaliation::RadiusMetresFor(Fighter.AbilitySystem);
		AtHealthShare(Fighter, 0.4f);
		const float BelowHalf = UCataclysmRetaliation::RadiusMetresFor(Fighter.AbilitySystem);
		Test.TestEqual(TEXT("retaliation_radius_metres at full health: no radius"), AtFull, 0.0f, 0.001f);
		Test.TestEqual(TEXT("and it is asked for, so below half health the radius is 4 metres"), BelowHalf, 4.0f, 0.001f);
	}

	/**
	 * `melee_arc_full_circle`, asked by `UCataclysmStrikeSkill::ArcDegrees` through `StatForSkill`. The War trees' engine
	 * slice E2 (2026-11-27), shipped under `class_resource_at_maximum` (Whirlwind); a health condition stands for it.
	 */
	void ProbeConditionedMeleeArcFullCircle(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		AtHealthShare(Fighter, 1.0f);
		ConditionedBelowHalf(Fighter, UCataclysmStrikeSkill::MeleeArcFullCircleStat, ECataclysmStatBucket::Flat, 1.0f,
							 0.0f);
		const FGameplayAbilitySpecHandle Handle = Fighter.AbilitySystem->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/1, Fighter.Actor);
		FGameplayAbilitySpec* Spec = Fighter.AbilitySystem->FindAbilitySpecFromHandle(Handle);
		UCataclysmStrikeSkill* Swing = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Test.TestNotNull(TEXT("set-up: a melee swing is granted"), Swing))
		{
			return;
		}
		Swing->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=60"));
		Swing->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee"));
		Test.TestEqual(TEXT("melee_arc_full_circle at full health: the swing keeps its 60 degrees"),
					   Swing->ArcDegrees(), 60.0f, 0.001f);
		AtHealthShare(Fighter, 0.4f);
		Test.TestEqual(TEXT("and it is asked for, so below half health the swing is a full circle"),
					   Swing->ArcDegrees(), 360.0f, 0.001f);
	}

	/**
	 * `fervour_per_enemy_hit`, asked by `UCataclysmFervour::GainForEnemiesHit` through `StatForSkill`. The War trees'
	 * engine slice E2 (2026-11-27), shipped under `attack_at_full_fervour` (Whirlwind). A holder at 50 of 100 carries 3
	 * per enemy under "Fervour above 40%", which holds, and then under "above 60%", which does not.
	 */
	void ProbeConditionedFervourPerEnemyHit(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		const auto Hold = [System](float AbovePercent)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::PassiveKeystone;
			Row.Value = 3.0f;
			Row.Condition = ECataclysmStatCondition::ClassResourceAbovePercent;
			Row.ConditionValue = AbovePercent;
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmFervour::PerEnemyHitStat));
			Line.Base = 0.0f;
			Line.Modifiers = {Row};
			System->SetStatInputs(MoveTemp(Inputs));
		};
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		Hold(60.0f);
		System->SetNumericAttributeBase(Pool, 50.0f);
		const float Refused = UCataclysmFervour::GainForEnemiesHit(System, FGameplayTagContainer(), /*EnemiesHit=*/1);
		Hold(40.0f);
		System->SetNumericAttributeBase(Pool, 50.0f);
		const float Held = UCataclysmFervour::GainForEnemiesHit(System, FGameplayTagContainer(), /*EnemiesHit=*/1);
		Test.TestEqual(TEXT("fervour_per_enemy_hit under a condition that refuses: nothing is gained"), Refused, 0.0f);
		Test.TestEqual(TEXT("and under one that holds, 3: so it is asked for with its condition"), Held, 3.0f, 0.001f);
	}

	void ProbeConditionedRetaliationCannotBeMitigated(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Attacker(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		Attacker.AbilitySystem->SetNumericAttributeBase(Combat::GetArmorAttribute(), 5000.0f);
		Holding.AbilitySystem->SetNumericAttributeBase(Combat::GetRetaliationAttribute(), 20.0f);
		AtHealthShare(Holding, 1.0f);
		ConditionedBelowHalf(Holding, TEXT("retaliation_cannot_be_mitigated"), ECataclysmStatBucket::Flat, 1.0f, 0.0f);
		const float AtFull =
			UCataclysmRetaliation::Pay(Holding.AbilitySystem, Holding.Actor, Attacker.Actor, /*DamageTaken=*/500.0f);
		AtHealthShare(Holding, 0.4f);
		const float BelowHalf =
			UCataclysmRetaliation::Pay(Holding.AbilitySystem, Holding.Actor, Attacker.Actor, /*DamageTaken=*/500.0f);
		Test.TestTrue(*FString::Printf(TEXT("retaliation_cannot_be_mitigated at full health: the attacker's armour "
											"takes a share, %.2f reached health"), AtFull),
					  AtFull > 0.0f && AtFull < 99.0f);
		Test.TestTrue(*FString::Printf(TEXT("and it is asked for, so below half health more reaches it: %.2f"),
									   BelowHalf),
					  BelowHalf > AtFull + 1.0f);
	}

	void ProbeConditionedImmuneToSlow(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		AtHealthShare(Fighter, 1.0f);
		ConditionedBelowHalf(Fighter, TEXT("immune_to_slow"), ECataclysmStatBucket::Flat, 1.0f, 0.0f);
		Test.TestFalse(TEXT("immune_to_slow at full health: a slow takes hold"),
					   UCataclysmSkillTemplate::IsImmuneTo(Fighter.Actor, TEXT("Slow")));
		AtHealthShare(Fighter, 0.4f);
		Test.TestTrue(TEXT("immune_to_slow is asked for, so below half health a slow does not"),
					  UCataclysmSkillTemplate::IsImmuneTo(Fighter.Actor, TEXT("Slow")));
		Test.TestFalse(TEXT("and it is immunity to slows only: a stun still takes hold"),
					   UCataclysmSkillTemplate::IsImmuneTo(Fighter.Actor, TEXT("Stun")));
	}

	/**
	 * `fervour_per_critical_strike`, read by `UCataclysmFervour::GainOnCriticalStrike`. The Death trees' slice C4d1
	 * (2026-11-25), shipped under `target_rarity_at_least` (Telling Blows). A health condition stands for it here, as
	 * for `fervour_per_kill` above: this measures the ask. With no character struck in hand.
	 */
	void ProbeConditionedFervourPerCriticalStrike(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Fighter);
		ConditionedBelowHalf(Fighter, UCataclysmFervour::PerCriticalStrikeStat, ECataclysmStatBucket::Flat, 10.0f,
							 0.0f);
		Test.TestEqual(TEXT("fervour_per_critical_strike at full health: a critical strike pays nothing"),
					   UCataclysmFervour::GainOnCriticalStrike(Fighter.AbilitySystem, nullptr), 0.0f, 0.001f);
		AtHealthShare(Fighter, 0.4f);
		Test.TestEqual(TEXT("fervour_per_critical_strike is asked for, so below half health one pays its 10"),
					   UCataclysmFervour::GainOnCriticalStrike(Fighter.AbilitySystem, nullptr), 10.0f, 0.001f);
	}

	/**
	 * The lines the two Boss probes below give: `Stat` at `Value` under the health condition every conditioned probe
	 * stands on, and 10 Fervour a kill unconditioned, so a credited kill shows as a payment.
	 */
	void BossProbeLines(FScopedFighter& Fighter, const TCHAR* Stat, float Value)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = Value;
		Row.Condition = ECataclysmStatCondition::HealthBelowPercent;
		Row.ConditionValue = 50.0f;
		FCataclysmStatModifier Pay;
		Pay.Bucket = ECataclysmStatBucket::Flat;
		Pay.Source = ECataclysmModifierSource::Enchantment;
		Pay.Value = 10.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.FindOrAdd(FName(Stat)).Modifiers = {Row};
		Inputs.FindOrAdd(FName(UCataclysmFervour::PerKillStat)).Modifiers = {Pay};
		Fighter.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
	}

	/**
	 * `boss_ticks_pay_a_kill_every_seconds`, read by `UCataclysmFervour::PayForABossTick`. The Death trees' slice C4d2
	 * (2026-11-25), shipped under `target_is_boss` (Patient Blade); a health condition stands for it, as for every
	 * conditioned probe. Against a plain actor, which the health condition does not look at.
	 */
	void ProbeConditionedBossTicksPayAKill(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Fighter);
		const AActor* Ticked = World->SpawnActor<AActor>();
		BossProbeLines(Fighter, UCataclysmFervour::BossTicksPayAKillEverySecondsStat, 2.0f);
		Test.TestEqual(TEXT("boss_ticks_pay_a_kill_every_seconds at full health: a tick pays nothing"),
					   UCataclysmFervour::PayForABossTick(Fighter.AbilitySystem, Ticked), 0.0f, 0.001f);
		AtHealthShare(Fighter, 0.4f);
		Test.TestEqual(TEXT("boss_ticks_pay_a_kill_every_seconds is asked for, so below half health a tick pays a kill"),
					   UCataclysmFervour::PayForABossTick(Fighter.AbilitySystem, Ticked), 10.0f, 0.001f);
	}

	/**
	 * `boss_hits_counted_as_a_kill_every`, read by `UCataclysmFervour::CountAHitOnABoss`. The Death trees' slice C4d2
	 * (2026-11-25), shipped under `target_is_boss` (Death by Inches); a health condition stands for it. At 1, every hit
	 * counted is a kill.
	 */
	void ProbeConditionedBossHitsCountedAsAKill(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Fighter);
		AActor* Struck = World->SpawnActor<AActor>();
		BossProbeLines(Fighter, UCataclysmFervour::BossHitsCountedAsAKillEveryStat, 1.0f);
		Test.TestFalse(TEXT("boss_hits_counted_as_a_kill_every at full health: a hit counts as no kill"),
					   UCataclysmFervour::CountAHitOnABoss(Fighter.AbilitySystem, Struck));
		AtHealthShare(Fighter, 0.4f);
		Test.TestTrue(TEXT("boss_hits_counted_as_a_kill_every is asked for, so below half health a hit is a kill"),
					  UCataclysmFervour::CountAHitOnABoss(Fighter.AbilitySystem, Struck));
	}

	/**
	 * `fervour_kill_decay_per_second`, read by `UCataclysmFervour::KillDecayStep`. The Death trees of 2026-11-24,
	 * shipped under `seconds_after_striking_a_boss` (Siege of One). A character that has never killed is not held, so
	 * the decay runs at once.
	 */
	void ProbeConditionedFervourKillDecayPerSecond(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Fighter);
		Fighter.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 50.0f);
		ConditionedBelowHalf(Fighter, UCataclysmFervour::KillDecayPerSecondStat, ECataclysmStatBucket::Flat, 10.0f,
							 0.0f);
		Test.TestEqual(TEXT("fervour_kill_decay_per_second at full health: a second of the decay takes nothing"),
					   UCataclysmFervour::KillDecayStep(Fighter.AbilitySystem, 1.0f), 0.0f, 0.001f);
		AtHealthShare(Fighter, 0.4f);
		Test.TestEqual(TEXT("fervour_kill_decay_per_second is asked for, so below half health a second takes 10"),
					   UCataclysmFervour::KillDecayStep(Fighter.AbilitySystem, 1.0f), -10.0f, 0.001f);
	}

	/**
	 * `fervour_kill_decay_grace_seconds`, read by `UCataclysmFervour::NoteOwnKill` at the kill. The Death trees of
	 * 2026-11-24, shipped under `target_rarity_is` and `target_rarity_at_least`. The decay is given a plain rate of 10
	 * and the grace the condition; the decay after the kill shows whether the grace was asked for.
	 */
	void ProbeConditionedFervourKillDecayGraceSeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Fighter);
		Fighter.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 50.0f);

		FCataclysmStatModifier Rate;
		Rate.Bucket = ECataclysmStatBucket::Flat;
		Rate.Source = ECataclysmModifierSource::Enchantment;
		Rate.Value = 10.0f;
		FCataclysmStatModifier Grace = Rate;
		Grace.Value = 5.0f;
		Grace.Condition = ECataclysmStatCondition::HealthBelowPercent;
		Grace.ConditionValue = 50.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.FindOrAdd(FName(UCataclysmFervour::KillDecayPerSecondStat)).Modifiers = {Rate};
		Inputs.FindOrAdd(FName(UCataclysmFervour::KillDecayGraceSecondsStat)).Modifiers = {Grace};
		Fighter.AbilitySystem->SetStatInputs(MoveTemp(Inputs));

		UCataclysmFervour::NoteOwnKill(Fighter.AbilitySystem, nullptr);
		Test.TestEqual(TEXT("fervour_kill_decay_grace_seconds at full health: the kill holds nothing, so a second of "
							"the decay takes 10"),
					   UCataclysmFervour::KillDecayStep(Fighter.AbilitySystem, 1.0f), -10.0f, 0.001f);
		AtHealthShare(Fighter, 0.4f);
		UCataclysmFervour::NoteOwnKill(Fighter.AbilitySystem, nullptr);
		Test.TestEqual(TEXT("fervour_kill_decay_grace_seconds is asked for, so below half health the kill holds the "
							"decay for 5 seconds and a second takes nothing"),
					   UCataclysmFervour::KillDecayStep(Fighter.AbilitySystem, 1.0f), 0.0f, 0.001f);
	}

	/**
	 * `health_cost_suppressed`, read by `UCataclysmSkillTemplate::HealthCostIsSuppressed`.
	 * Shipped under `health_below` 20 (`Masochist_capstone_200`). A class
	 * resource set first, which holds the flag's attribute; without it the
	 * answer is no for everybody.
	 */
	void ProbeConditionedHealthCostSuppressed(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Fighter);
		ConditionedBelowHalf(Fighter, UCataclysmSkillTemplate::HealthCostSuppressedStat, ECataclysmStatBucket::Flat,
							 1.0f, 0.0f);
		Test.TestFalse(TEXT("health_cost_suppressed at full health: no"),
					   UCataclysmSkillTemplate::HealthCostIsSuppressed(Fighter.AbilitySystem));
		AtHealthShare(Fighter, 0.4f);
		Test.TestTrue(TEXT("health_cost_suppressed is asked for, so below half health: yes"),
					  UCataclysmSkillTemplate::HealthCostIsSuppressed(Fighter.AbilitySystem));
	}

	/**
	 * `movement_speed_reduction_suppressed`, read by
	 * `ACataclysmPlayerCharacter::RefreshMovementSpeed`. Shipped under
	 * `enemies_in_reach_at_least` 1 (`Ravager_keystone_spine_003`).
	 *
	 * A SPAWNED PLAYER CHARACTER, for the reason `ProbeScaledMovementSpeed`
	 * gives: the speed a player runs at is what its movement component holds.
	 * Its movement speed carries 50% less with no condition; the suppression
	 * holds below half health and drops that reduction.
	 */
	void ProbeConditionedMovementSpeedReductionSuppressed(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmPlayerCharacter* Character = SpawnPotionHolder(World);
		const ACataclysmPlayerState* PlayerState =
			Character ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
		UCataclysmAbilitySystemComponent* System =
			PlayerState ? PlayerState->GetCataclysmAbilitySystemComponent() : nullptr;
		const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
		if (!Test.TestNotNull(TEXT("an ability system"), System)
			|| !Test.TestNotNull(TEXT("a movement component"), Movement))
		{
			return;
		}

		FCataclysmStatModifier Slower;
		Slower.Bucket = ECataclysmStatBucket::More;
		Slower.Source = ECataclysmModifierSource::Enchantment;
		Slower.Value = -50.0f;
		FCataclysmStatModifier Refused;
		Refused.Bucket = ECataclysmStatBucket::Flat;
		Refused.Source = ECataclysmModifierSource::PassiveKeystone;
		Refused.Value = 1.0f;
		Refused.Condition = ECataclysmStatCondition::HealthBelowPercent;
		Refused.ConditionValue = 50.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Speed = Inputs.FindOrAdd(FName(TEXT("movement_speed")));
		Speed.Base = 5.0f;
		Speed.Modifiers = {Slower};
		FCataclysmStatInputs& Flag =
			Inputs.FindOrAdd(FName(ACataclysmPlayerCharacter::MovementSpeedReductionSuppressedStat));
		Flag.Base = 0.0f;
		Flag.Modifiers = {Refused};
		System->SetStatInputs(MoveTemp(Inputs));

		Character->RefreshMovementSpeed();
		const float Full = Movement->MaxWalkSpeed;
		System->SetNumericAttributeBase(Vital::GetHealthAttribute(), 400.0f);
		Character->RefreshMovementSpeed();
		const float Hurt = Movement->MaxWalkSpeed;
		if (!Test.TestTrue(TEXT("movement_speed_reduction_suppressed: at full health the character runs at something"),
						   Full > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("movement_speed_reduction_suppressed is asked for, so below half health the 50% less is "
							"dropped and the speed is doubled"),
					   Hurt, Full * 2.0f, 0.01f);
	}

	/**
	 * `nova_damage_of_missing_health`, read by `UCataclysmNova::Step`. Shipped
	 * under `health_at_or_below` 10 (`Masochist_basic_ll_b2`) until the tree rework of
	 * 2026-11-24 moved Unstable Aura to `nova_damage_of_weapon_damage`; no shipped row
	 * states it now, and the nova still reads it.
	 *
	 * READ AT THREE FIFTHS AND NOT AT FULL HEALTH, because at full health
	 * nothing is missing and the nova is worth nothing whatever the stat says.
	 * At three fifths 4,000 is missing and the row does not hold, so a row whose
	 * condition was ignored would give 800 there and the 0 is the condition's
	 * doing; at two fifths
	 * 6,000 is missing and 20% of it is 1,200. Nothing else stands in the world,
	 * so the nova strikes nobody and `Step` returns what it was worth.
	 */
	void ProbeConditionedNovaDamageOfMissingHealth(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		ConditionedBelowHalf(Fighter, UCataclysmNova::DamageStat, ECataclysmStatBucket::Flat, 20.0f, 0.0f);
		AtHealthShare(Fighter, 0.6f);
		Test.TestEqual(TEXT("nova_damage_of_missing_health above half health: no nova"),
					   UCataclysmNova::Step(Fighter.Actor), 0.0f, 0.001f);
		AtHealthShare(Fighter, 0.4f);
		Test.TestEqual(TEXT("nova_damage_of_missing_health is asked for, so below half health a nova of 20% of the "
							"6,000 missing"),
					   UCataclysmNova::Step(Fighter.Actor), 1200.0f, 0.01f);
	}

	// ------------------------------------------------------------------------
	// THE MASOCHIST TREE REWORK'S STATS, approved by the project owner on
	// 2026-11-24. Five with no gameplay attribute, each granted and observed
	// where the game reads it, and one attribute stat newly stated under a
	// condition.
	// ------------------------------------------------------------------------

	/**
	 * `nova_damage_of_weapon_damage`, read by `UCataclysmNova::Step`. Shipped
	 * under `health_at_or_below` 50 (`Masochist_basic_ll_b2` Unstable Aura, "10%
	 * of your weapon damage per point"). A fighter whose weapon damage is 1,000
	 * and a row of 80 below half health: no nova at three fifths, 800 at two
	 * fifths. Nothing stands in the world, so `Step` returns what it was worth.
	 */
	void ProbeNovaDamageOfWeaponDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/1000.0f);
		ConditionedBelowHalf(Fighter, UCataclysmNova::WeaponDamageStat, ECataclysmStatBucket::Flat, 80.0f, 0.0f);
		AtHealthShare(Fighter, 0.6f);
		Test.TestEqual(TEXT("nova_damage_of_weapon_damage above half health: no nova"),
					   UCataclysmNova::Step(Fighter.Actor), 0.0f, 0.001f);
		AtHealthShare(Fighter, 0.4f);
		Test.TestEqual(TEXT("nova_damage_of_weapon_damage is asked for, so below half health a nova of 80% of the "
							"1,000 weapon damage"),
					   UCataclysmNova::Step(Fighter.Actor), 800.0f, 0.01f);
	}

	/**
	 * `fervour_floor_against_healing`, read by `UCataclysmFervour::FloorAgainstHealing`
	 * when healing removes Fervour. Sanguine Ledger: "Healing never takes your
	 * Fervour below 50." A pool holding 80, a removal rate of 1 per 1% healed,
	 * and a heal of 40% of the fighter's 10,000: 40 removed with no floor, 30
	 * with one, which stops the pool at 50.
	 */
	void ProbeFervourFloorAgainstHealing(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Healed(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Healed);
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		Healed.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetFervourLostToHealingAttribute(), 1.0f);
		Healed.AbilitySystem->SetNumericAttributeBase(Pool, 80.0f);

		Test.TestEqual(TEXT("fervour_floor_against_healing with nothing recorded: healing 40% removes 40 of 80"),
					   UCataclysmFervour::RemoveForHealing(Healed.AbilitySystem, 4000.0f, FGameplayTagContainer()),
					   -40.0f, 0.01f);

		Healed.AbilitySystem->SetNumericAttributeBase(Pool, 80.0f);
		FCataclysmStatModifier Floor;
		Floor.Bucket = ECataclysmStatBucket::Flat;
		Floor.Source = ECataclysmModifierSource::PassiveKeystone;
		Floor.Value = 50.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.FindOrAdd(FName(UCataclysmFervour::FloorAgainstHealingStat)).Modifiers = {Floor};
		Healed.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		Test.TestEqual(TEXT("fervour_floor_against_healing is read, so the same heal stops the pool at 50: 30 removed"),
					   UCataclysmFervour::RemoveForHealing(Healed.AbilitySystem, 4000.0f, FGameplayTagContainer()),
					   -30.0f, 0.01f);
		Test.TestEqual(TEXT("and a second heal, at the floor, removes nothing"),
					   UCataclysmFervour::RemoveForHealing(Healed.AbilitySystem, 4000.0f, FGameplayTagContainer()),
					   0.0f, 0.01f);
	}

	/**
	 * `debuffs_carried_count_twice`, read by `UCataclysmDebuffs::CountsTwiceOn`
	 * for the pipeline's count of debuffs carried. Vessel of Plagues: "each
	 * debuff on you counts twice for everything that counts the debuffs on
	 * you." A fighter carrying one bleed and an attack damage line of 100 with
	 * 10% increased per debuff carried: 110 without the switch, 120 with it.
	 */
	void ProbeDebuffsCountTwice(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Carrier(World, /*AttackDamage=*/0.0f);
		UCataclysmSkillEffects::ApplyTagForDuration(Carrier.Actor, Carrier.Actor, UCataclysmDebuffs::BleedTag(),
													30.0f);
		if (!Test.TestEqual(TEXT("set-up: the fighter carries one distinct debuff"),
							UCataclysmDebuffs::CountOn(Carrier.AbilitySystem), 1))
		{
			return;
		}

		FCataclysmStatModifier PerDebuff;
		PerDebuff.Bucket = ECataclysmStatBucket::Increased;
		PerDebuff.Source = ECataclysmModifierSource::PassiveKeystone;
		PerDebuff.Value = 10.0f;
		PerDebuff.Scale = ECataclysmStatScale::PerDebuffCarried;
		PerDebuff.ScaleStep = 1.0f;
		const FName Damage(TEXT("attack_damage"));
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(Damage);
			Line.Base = 100.0f;
			Line.Modifiers = {PerDebuff};
			Carrier.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}
		Test.TestEqual(TEXT("debuffs_carried_count_twice with nothing recorded: one debuff is counted once"),
					   Carrier.AbilitySystem->StatForSkill(Damage, FGameplayTagContainer(), 0.0f), 110.0f, 0.01f);

		FCataclysmStatModifier Twice;
		Twice.Bucket = ECataclysmStatBucket::Flat;
		Twice.Source = ECataclysmModifierSource::PassiveKeystone;
		Twice.Value = 1.0f;
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(Damage);
			Line.Base = 100.0f;
			Line.Modifiers = {PerDebuff};
			Inputs.FindOrAdd(FName(UCataclysmDebuffs::CountTwiceStat)).Modifiers = {Twice};
			Carrier.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}
		Test.TestEqual(TEXT("debuffs_carried_count_twice is read, so the one debuff is counted twice"),
					   Carrier.AbilitySystem->StatForSkill(Damage, FGameplayTagContainer(), 0.0f), 120.0f, 0.01f);
		Test.TestEqual(TEXT("and the plain count of distinct debuffs is still one"),
					   UCataclysmDebuffs::CountOn(Carrier.AbilitySystem), 1);
	}

	/**
	 * `burn_self_on_burning_an_enemy`, read by `UCataclysmStigmata::AfterSettingAlight`.
	 * Stigmata: "When you set an enemy alight, you are set alight as well for 4
	 * seconds, taking 1% of your maximum health per second." Asked directly, with
	 * a burn on another fighter: no burn on the holder without the switch, a
	 * burn with it.
	 */
	void ProbeBurnSelfOnBurningAnEnemy(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Holder(World, /*AttackDamage=*/0.0f);
		FScopedFighter Victim(World, /*AttackDamage=*/0.0f);
		const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
		if (!Test.TestTrue(TEXT("set-up: the burn tag exists"), Burn.IsValid()))
		{
			return;
		}

		Test.TestFalse(TEXT("burn_self_on_burning_an_enemy with nothing recorded: no burn on the holder"),
					   UCataclysmStigmata::AfterSettingAlight(Holder.Actor, Victim.Actor, Burn));
		Test.TestFalse(TEXT("and the holder carries none"), Holder.AbilitySystem->HasMatchingGameplayTag(Burn));

		FCataclysmStatModifier Switch;
		Switch.Bucket = ECataclysmStatBucket::Flat;
		Switch.Source = ECataclysmModifierSource::PassiveKeystone;
		Switch.Value = 1.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.FindOrAdd(FName(UCataclysmStigmata::SelfBurnStat)).Modifiers = {Switch};
		Holder.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		Test.TestTrue(TEXT("burn_self_on_burning_an_enemy is read, so setting the other alight sets the holder alight"),
					  UCataclysmStigmata::AfterSettingAlight(Holder.Actor, Victim.Actor, Burn));
		Test.TestTrue(TEXT("and the holder carries a burn"), Holder.AbilitySystem->HasMatchingGameplayTag(Burn));
	}

	/**
	 * `fervour_lost_to_healing` under a condition, read by `UCataclysmFervour::RateFor`
	 * on every heal. Shipped under `health_at_or_below` 50
	 * (`Masochist_basic_ll_c1` Threadbare). A removal rate of 1 per 1% healed,
	 * stated only below half health: a heal of 10% removes nothing at full
	 * health and 10 at two fifths.
	 */
	void ProbeConditionedFervourLostToHealing(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		GiveAFervourPool(Fighter);
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		ConditionedBelowHalf(Fighter, UCataclysmFervour::LostToHealingStat, ECataclysmStatBucket::Flat, 1.0f, 0.0f);
		Fighter.AbilitySystem->SetNumericAttributeBase(Pool, 50.0f);
		Test.TestEqual(TEXT("fervour_lost_to_healing at full health: a heal of 10% removes nothing"),
					   UCataclysmFervour::RemoveForHealing(Fighter.AbilitySystem, 1000.0f, FGameplayTagContainer()),
					   0.0f, 0.01f);
		AtHealthShare(Fighter, 0.4f);
		Test.TestEqual(TEXT("fervour_lost_to_healing is asked for, so below half health the same heal removes 10"),
					   UCataclysmFervour::RemoveForHealing(Fighter.AbilitySystem, 1000.0f, FGameplayTagContainer()),
					   -10.0f, 0.01f);
	}

	/**
	 * `skill_cost_paid_from_health`, read by `UCataclysmGameplayAbility::CostPool`.
	 * Issue #2228. Granted under `health_below` 50, as the one row that states it
	 * is: a cost comes out of mana at full health and out of health below half,
	 * and the mana pool's maximum is what it was either way.
	 */
	void ProbeCostPaidFromHealth(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		ConditionedBelowHalf(Fighter, UCataclysmGameplayAbility::CostPaidFromHealthStat,
							 ECataclysmStatBucket::Flat, 1.0f, 0.0f);
		Test.TestTrue(TEXT("skill_cost_paid_from_health at full health: a cost comes out of mana"),
					  UCataclysmGameplayAbility::CostPool(Fighter.AbilitySystem) == Vital::GetManaAttribute());
		AtHealthShare(Fighter, 0.4f);
		Test.TestTrue(TEXT("skill_cost_paid_from_health is asked for, so below half health a cost comes out of "
						   "health"),
					  UCataclysmGameplayAbility::CostPool(Fighter.AbilitySystem) == Vital::GetHealthAttribute());
		Test.TestFalse(TEXT("and it is not the stat that converts the mana pool"),
					   UCataclysmSkillTemplate::ManaPoolBecomesHealth(Fighter.AbilitySystem));
	}

	/**
	 * `skill_cost_paid_from_health_when_short`, read by
	 * `UCataclysmGameplayAbility::PoolPaying`. A character with no mana and 1,000
	 * health: a cost of 20 finds no pool to pay it, and holding the stat at 3
	 * health pays, and what is to be charged is 60.
	 */
	void ProbeCostPaidFromHealthWhenShort(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		float Charged = -1.0f;
		const auto Paying = [World, &Charged](bool bHeld)
		{
			FScopedFighter Caster(World, /*AttackDamage=*/0.0f);
			Caster.AbilitySystem->SetNumericAttributeBase(Vital::GetManaAttribute(), 0.0f);
			Caster.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 1000.0f);
			Caster.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 1000.0f);
			if (bHeld)
			{
				GrantFlats(Caster.Actor,
					{{FName(UCataclysmGameplayAbility::CostPaidFromHealthWhenShortStat), 3.0f}});
			}
			return UCataclysmGameplayAbility::PoolPaying(Caster.AbilitySystem, 20.0f, &Charged);
		};

		Test.TestFalse(TEXT("with no mana, a plain caster finds nothing to pay 20 from"),
					   Paying(false).IsValid());
		Test.TestTrue(
			TEXT("and one holding skill_cost_paid_from_health_when_short pays it from health, "
				 "so UCataclysmGameplayAbility::PoolPaying really reads it"),
			Paying(true) == Vital::GetHealthAttribute());
		Test.TestEqual(TEXT("at three health for each point of mana: 60 for a cost of 20"),
					   Charged, 60.0f, 0.001f);
	}

	/**
	 * `healing_received`, read by `UCataclysmRegeneration::TopUp`. A character at
	 * 100 of 1,000 health offered a heal of 100 gains 100; one holding the stat
	 * at a flat 50 is offered 150 and gains that.
	 */
	void ProbeHealingReceived(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const auto Gained = [World](bool bHeld)
		{
			FScopedFighter Healed(World, /*AttackDamage=*/0.0f);
			Healed.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 1000.0f);
			Healed.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 100.0f);
			if (bHeld)
			{
				GrantFlats(Healed.Actor, {{FName(UCataclysmRegeneration::HealingReceivedStat), 50.0f}});
			}
			UCataclysmRegeneration::TopUp(*Healed.AbilitySystem, Vital::GetHealthAttribute(),
										  Vital::GetMaxHealthAttribute(), 100.0f);
			return Healed.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute()) - 100.0f;
		};

		Test.TestEqual(TEXT("a plain character offered a heal of 100 gains 100"), Gained(false), 100.0f, 0.01f);
		Test.TestEqual(TEXT("and one holding healing_received at a flat 50 gains 150, so "
							"UCataclysmRegeneration::TopUp really reads it"),
					   Gained(true), 150.0f, 0.01f);
	}

	/**
	 * `healing_skill_health_restored`, read by `UCataclysmRegeneration::HealingSkillAmount`. Ruled 2026-10-09:
	 * "Healing skills restore 30%-60% more HP". An amount of 100 handed to that function for a plain character
	 * comes back 100; for one holding the stat at a flat 50 it comes back 150.
	 *
	 * THE FUNCTION IS OBSERVED AND NOT A SKILL. `Cataclysm.HealingSkills.` is where Living Pyre and Blood
	 * Pyre pay the result.
	 */
	void ProbeHealingSkillHealthRestored(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const auto Answered = [World](bool bHeld)
		{
			FScopedFighter Healed(World, /*AttackDamage=*/0.0f);
			if (bHeld)
			{
				GrantFlats(Healed.Actor,
						   {{FName(UCataclysmRegeneration::HealingSkillHealthRestoredStat), 50.0f}});
			}
			return UCataclysmRegeneration::HealingSkillAmount(*Healed.AbilitySystem, 100.0f);
		};

		Test.TestEqual(TEXT("control: for a plain character an amount of 100 comes back 100"), Answered(false),
					   100.0f, 0.01f);
		Test.TestEqual(TEXT("and for one holding healing_skill_health_restored at a flat 50 it comes back 150, so "
							"HealingSkillAmount really reads it"),
					   Answered(true), 150.0f, 0.01f);
	}

	/**
	 * `healing_skill_health_as_energy_shield`, read by `UCataclysmRegeneration::GiveHealingSkillShield`. Ruled
	 * 2026-10-09: "Healing skills also restore 10%-20% of the healed amount as energy shield". A character with
	 * an empty energy shield of 1,000 told that 200 health arrived gains no shield; one holding the stat at a
	 * flat 20 gains 40.
	 */
	void ProbeHealingSkillHealthAsEnergyShield(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const auto ShieldAfter = [World](bool bHeld)
		{
			FScopedFighter Healed(World, /*AttackDamage=*/0.0f);
			Healed.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxEnergyShieldAttribute(), 1000.0f);
			Healed.AbilitySystem->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
			if (bHeld)
			{
				GrantFlats(Healed.Actor,
						   {{FName(UCataclysmRegeneration::HealingSkillHealthAsEnergyShieldStat), 20.0f}});
			}
			UCataclysmRegeneration::GiveHealingSkillShield(*Healed.AbilitySystem, 200.0f);
			return Healed.AbilitySystem->GetNumericAttribute(Vital::GetEnergyShieldAttribute());
		};

		Test.TestEqual(TEXT("control: a plain character told that 200 health arrived gains no energy shield"),
					   ShieldAfter(false), 0.0f, 0.01f);
		Test.TestEqual(TEXT("and one holding healing_skill_health_as_energy_shield at a flat 20 gains 40, so "
							"GiveHealingSkillShield really reads it"),
					   ShieldAfter(true), 40.0f, 0.01f);
	}

	/**
	 * `dot_application_refreshes_others`, read by `UCataclysmSkillEffects` where
	 * a damage over time effect is applied. A poison of ten seconds, four seconds
	 * in, has six left; when its applier then applies a bleed, it still has six,
	 * and ten when the applier holds the stat.
	 */
	void ProbeDotApplicationRefreshesOthers(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FGameplayTag Poison =
			FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Poison")), /*ErrorIfNotFound=*/false);
		const FGameplayTag Bleed =
			FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Bleed")), /*ErrorIfNotFound=*/false);
		if (!Test.TestTrue(TEXT("set-up: the two ailment tags"), Poison.IsValid() && Bleed.IsValid()))
		{
			return;
		}

		const auto PoisonLeft = [World, &Poison, &Bleed](bool bHeld)
		{
			FScopedFighter Applier(World, /*AttackDamage=*/0.0f);
			FScopedFighter Struck(World, /*AttackDamage=*/0.0f);
			UCataclysmSkillEffects::ApplyDamageOverTime(Applier.Actor, Struck.Actor, 1.0f, 10.0f, Poison,
														/*bScalesWithInstigator=*/false);
			CataclysmTestWorld::RunClock(World, 4.0f);
			if (bHeld)
			{
				GrantFlats(Applier.Actor,
						   {{FName(UCataclysmSkillEffects::DotApplicationRefreshesOthersStat), 1.0f}});
			}
			UCataclysmSkillEffects::ApplyDamageOverTime(Applier.Actor, Struck.Actor, 1.0f, 10.0f, Bleed,
														/*bScalesWithInstigator=*/false);
			UCataclysmSkillEffects::FRunningAilment Running;
			return UCataclysmSkillEffects::RunningAilmentOn(Struck.Actor, Poison, Running) ? Running.SecondsLeft
																						   : -1.0f;
		};

		Test.TestEqual(TEXT("a plain applier's poison has six seconds left after it applies a bleed"),
					   PoisonLeft(false), 6.0f, 0.1f);
		Test.TestEqual(TEXT("and ten when the applier holds dot_application_refreshes_others, so "
							"UCataclysmSkillEffects really reads it"),
					   PoisonLeft(true), 10.0f, 0.1f);
	}

	/**
	 * `overheal_absorb_percent_of_maximum_health`, read by `UCataclysmAbilitySystemComponent::NoteOverheal` where
	 * `UCataclysmRegeneration::TopUp` finds a heal of health did not all fit. Ruled 2026-10-07. Two characters at
	 * full health of 1,000 are each offered a heal of 100; only the one carrying the stat, at a flat 20, holds a
	 * temporary absorb afterwards, and it holds the 100 that did not fit.
	 *
	 * STANDING: the plain character at the origin, the carrying one 100 m along Y.
	 */
	void ProbeOverhealAbsorb(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Held(World, FVector(0, 100 * M, 0));
		GrantFlats(Held.Actor,
			{{FName(UCataclysmAbilitySystemComponent::OverhealAbsorbCapStat), 20.0f}});
		for (FScopedSwinger* Healed : {&Plain, &Held})
		{
			Healed->Set(Vital::GetMaxHealthAttribute(), 1000.0f);
			Healed->Set(Vital::GetHealthAttribute(), 1000.0f);
			UCataclysmRegeneration::TopUp(*Healed->AbilitySystem, Vital::GetHealthAttribute(),
										  Vital::GetMaxHealthAttribute(), 100.0f);
		}

		Test.TestEqual(TEXT("a character without overheal_absorb_percent_of_maximum_health holds no temporary "
							"absorb after a heal at full health"),
					   Plain.AbilitySystem->TemporaryAbsorbHeld(), 0.0f);
		Test.TestEqual(TEXT("and one carrying it holds the 100 that did not fit, so NoteOverheal really reads it"),
					   Held.AbilitySystem->TemporaryAbsorbHeld(), 100.0f, 0.01f);
	}

	/**
	 * Grant a flat figure that reaches only a skill carrying the tags of this cell. For a stat asked with a skill's
	 * own tags, where `GrantFlat` above would reach every skill.
	 */
	void GrantFlatRequiring(AActor* Who, const TCHAR* Stat, float Value, const TCHAR* TagCell)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Who));
		if (!System)
		{
			return;
		}

		FCataclysmStatModifier Scoped;
		Scoped.Bucket = ECataclysmStatBucket::Flat;
		Scoped.Source = ECataclysmModifierSource::Enchantment;
		Scoped.Value = Value;
		Scoped.RequiredTags = UCataclysmSkillShapes::TagsFromCell(TagCell);

		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
		Line.Base = 0.0f;
		Line.Modifiers = {Scoped};
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/**
	 * `can_shotgun`, asked by `UCataclysmSkillTemplate::CanShotgun` with the skill's own tags, wherever a group's record
	 * is made (`NewGroupRecord`). The shotgun stat, ruled 2026-12-05. Two fighters, each with the same swing; one holds
	 * the flag scoped to `Type.Trap`, as the trap row grants it. Its swing tagged `Type.Trap` can shotgun and makes no
	 * record; the same swing re-tagged `Type.Melee` cannot, so the answer really follows the skill's tags.
	 */
	void ProbeCanShotgun(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Flagged(World, /*AttackDamage=*/0.0f);
		GrantFlatRequiring(Flagged.Actor, UCataclysmSkillTemplate::CanShotgunStat, 1.0f, TEXT("Type.Trap"));

		const auto TrapSwing = [&Test](FScopedFighter& Who) -> UCataclysmStrikeSkill*
		{
			const FGameplayAbilitySpecHandle Handle = Who.AbilitySystem->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy,
				/*Level=*/1, Who.Actor);
			FGameplayAbilitySpec* Spec = Who.AbilitySystem->FindAbilitySpecFromHandle(Handle);
			UCataclysmStrikeSkill* Skill =
				Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=360"));
				Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Trap"));
			}
			Test.TestNotNull(TEXT("set-up: a swing is granted"), Skill);
			return Skill;
		};
		const UCataclysmStrikeSkill* PlainSwing = TrapSwing(Plain);
		UCataclysmStrikeSkill* FlaggedSwing = TrapSwing(Flagged);
		if (!PlainSwing || !FlaggedSwing)
		{
			return;
		}

		Test.TestFalse(TEXT("a trap skill without can_shotgun cannot shotgun"), PlainSwing->CanShotgun());
		Test.TestTrue(TEXT("and its groups are limited: it makes a record"), PlainSwing->NewGroupRecord().IsValid());
		Test.TestTrue(TEXT("a trap skill holding can_shotgun for Type.Trap can shotgun, so CanShotgun really reads "
						   "can_shotgun"),
					  FlaggedSwing->CanShotgun());
		Test.TestFalse(TEXT("and it makes no record, so nothing limits its groups"),
					   FlaggedSwing->NewGroupRecord().IsValid());

		FlaggedSwing->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee"));
		Test.TestFalse(TEXT("the same skill tagged Type.Melee cannot, so the flag is asked with the skill's own tags"),
					   FlaggedSwing->CanShotgun());
	}

	/**
	 * One of a minion's own ailment stats (`minion_<ailment>_chance`, `minion_cripple_magnitude`,
	 * `minion_weaken_magnitude`), read by `UCataclysmAilments::MinionChancesFor` with a minion's tags. Issue #3098, Part
	 * 6, ruled 2026-12-06. A chance stat: the summoner holding 40 of it is answered 40 under its kind's name, and one
	 * holding none is answered nothing. A magnitude stat: held beside its kind's chance, it is answered as the magnitude,
	 * where the chance alone answers `NormalMagnitude`. `Cataclysm.MinionAilments.` shows the roll the answer feeds.
	 */
	void ProbeMinionAilmentStat(FAutomationTestBase& Test, const FString& Stat)
	{
		const FCataclysmAilmentKind* Probed = nullptr;
		bool bIsMagnitude = false;
		for (const FCataclysmAilmentKind& Kind : UCataclysmAilments::Kinds())
		{
			if (UCataclysmAilments::MinionStatFor(Kind.Stat) == Stat)
			{
				Probed = &Kind;
			}
			else if (Kind.MagnitudeStat && UCataclysmAilments::MinionStatFor(Kind.MagnitudeStat) == Stat)
			{
				Probed = &Kind;
				bIsMagnitude = true;
			}
		}
		if (!Test.TestNotNull(*FString::Printf(TEXT("set-up: %s is a minion's stat beside one ailment's"), *Stat),
							  Probed))
		{
			return;
		}

		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		const FString ChanceStat = UCataclysmAilments::MinionStatFor(Probed->Stat);
		const auto Hold = [](FScopedFighter& Who, const TMap<FString, float>& Flats)
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const TPair<FString, float>& Each : Flats)
			{
				FCataclysmStatModifier Flat;
				Flat.Bucket = ECataclysmStatBucket::Flat;
				Flat.Source = ECataclysmModifierSource::PassiveKeystone;
				Flat.Value = Each.Value;
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(*Each.Key));
				Line.Base = 0.0f;
				Line.Modifiers = {Flat};
			}
			Who.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		};
		FGameplayTagContainer MinionTags;
		MinionTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Minion"))));
		const FName ChanceKey(Probed->DataName);
		const FName MagnitudeKey(FString(Probed->DataName) + TEXT(".Magnitude"));

		if (!bIsMagnitude)
		{
			Hold(Holding, {{ChanceStat, 40.0f}});
			Test.TestFalse(*FString::Printf(TEXT("%s: control, a summoner with none gives its minion no chance"), *Stat),
						   UCataclysmAilments::MinionChancesFor(Plain.Actor, MinionTags).Contains(ChanceKey));
			Test.TestEqual(*FString::Printf(TEXT("%s: a summoner holding 40 gives its minion 40, so MinionChancesFor "
												 "really reads it"), *Stat),
						   UCataclysmAilments::MinionChancesFor(Holding.Actor, MinionTags).FindRef(ChanceKey), 40.0f);
			return;
		}

		Hold(Plain, {{ChanceStat, 40.0f}});
		Hold(Holding, {{ChanceStat, 40.0f}, {Stat, 150.0f}});
		Test.TestEqual(*FString::Printf(TEXT("%s: control, the chance alone carries the normal magnitude"), *Stat),
					   UCataclysmAilments::MinionChancesFor(Plain.Actor, MinionTags).FindRef(MagnitudeKey),
					   UCataclysmAilments::NormalMagnitude);
		Test.TestEqual(*FString::Printf(TEXT("%s: held at 150 beside the chance, the magnitude is 150, so "
											 "MinionChancesFor really reads it"), *Stat),
					   UCataclysmAilments::MinionChancesFor(Holding.Actor, MinionTags).FindRef(MagnitudeKey), 150.0f);
	}

	/** What one blow took from a defender's energy shield and from its health. */
	struct FShieldAndHealthLost
	{
		float Shield = 0.0f;
		float Health = 0.0f;
	};

	/** One blow of 100% on a defender holding this much energy shield, read off the two attributes. */
	FShieldAndHealthLost BlowOnAShield(FScopedSwinger& Attacker, FScopedSwinger& Defender, float ShieldHeld)
	{
		if (ShieldHeld > 0.0f)
		{
			Defender.Set(Vital::GetMaxEnergyShieldAttribute(), ShieldHeld);
			Defender.Set(Vital::GetEnergyShieldAttribute(), ShieldHeld);
		}
		const float ShieldBefore = Defender.Get(Vital::GetEnergyShieldAttribute());
		const float HealthBefore = Defender.Get(Vital::GetHealthAttribute());
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Defender.Actor, 100.0f);

		FShieldAndHealthLost Lost;
		Lost.Shield = ShieldBefore - Defender.Get(Vital::GetEnergyShieldAttribute());
		Lost.Health = HealthBefore - Defender.Get(Vital::GetHealthAttribute());
		return Lost;
	}

	/**
	 * `energy_shield_damage_taken` is the percent more a character's energy shield loses for each point of a blow
	 * it stops, read by `UCataclysmDamageCalculation::Resolve` at the energy shield step. Ruled 2026-10-07: "Your
	 * energy shield takes 30%-50% increased damage".
	 *
	 * ONE ATTACKER AT THE ORIGIN AND SIX DEFENDERS, three metres apart along X from three metres out. They are three
	 * pairs, a control and a wearer carrying the stat at 40: a pair holding a shield far larger than the blow, a pair
	 * holding seven tenths of the blow, and a pair holding none. Every figure is read against the control's.
	 */
	void ProbeEnergyShieldDamageTaken(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedCritRoll NeverCritical(100.0f);

		FScopedSwinger Attacker(World, FVector::ZeroVector);
		FScopedSwinger ControlWhole(World, FVector(3 * M, 0, 0));
		FScopedSwinger WearerWhole(World, FVector(6 * M, 0, 0));
		FScopedSwinger ControlShort(World, FVector(9 * M, 0, 0));
		FScopedSwinger WearerShort(World, FVector(12 * M, 0, 0));
		FScopedSwinger ControlBare(World, FVector(15 * M, 0, 0));
		FScopedSwinger WearerBare(World, FVector(18 * M, 0, 0));
		for (FScopedSwinger* Wearer : {&WearerWhole, &WearerShort, &WearerBare})
		{
			GrantFlat(Wearer->Actor, UCataclysmDamageCalculation::EnergyShieldDamageTakenStat, 40.0f);
		}

		// A SHIELD THE BLOW CANNOT EMPTY. The control's shield loses the whole blow and its health nothing.
		const FShieldAndHealthLost OnControlWhole = BlowOnAShield(Attacker, ControlWhole, 1000.0f);
		const FShieldAndHealthLost OnWearerWhole = BlowOnAShield(Attacker, WearerWhole, 1000.0f);
		const float Blow = OnControlWhole.Shield;
		if (!Test.TestTrue(TEXT("set-up: the control's shield absorbs the whole of a blow smaller than 700"),
						   Blow > 0.0f && Blow < 700.0f && FMath::IsNearlyZero(OnControlWhole.Health, 0.001f)))
		{
			return;
		}
		Test.TestEqual(TEXT("a wearer's shield loses 40% more than the control's for the same blow, so Resolve "
							"really reads energy_shield_damage_taken"),
					   OnWearerWhole.Shield, Blow * 1.4f, 0.01f);
		Test.TestEqual(TEXT("and the wearer's health takes what the control's took, which is nothing"),
					   OnWearerWhole.Health, OnControlWhole.Health, 0.001f);

		// A SHIELD OF SEVEN TENTHS OF THE BLOW. The control's stops seven tenths. The wearer's is emptied having
		// stopped 0.7 / 1.4, which is half, so half reaches health and never more than the blow held.
		const FShieldAndHealthLost OnControlShort = BlowOnAShield(Attacker, ControlShort, Blow * 0.7f);
		const FShieldAndHealthLost OnWearerShort = BlowOnAShield(Attacker, WearerShort, Blow * 0.7f);
		Test.TestEqual(TEXT("control: a shield of seven tenths of the blow is emptied"),
					   OnControlShort.Shield, Blow * 0.7f, 0.01f);
		Test.TestEqual(TEXT("control: and three tenths of the blow reach health"),
					   OnControlShort.Health, Blow * 0.3f, 0.01f);
		Test.TestEqual(TEXT("the wearer's shield of the same size is emptied too, losing no more than it held"),
					   OnWearerShort.Shield, OnControlShort.Shield, 0.01f);
		Test.TestEqual(TEXT("and it stopped only half the blow, so the other half reaches the wearer's health"),
					   OnWearerShort.Health, Blow * 0.5f, 0.01f);

		// NO SHIELD AT ALL. The stat is about the shield, so a wearer without one is unchanged.
		const FShieldAndHealthLost OnControlBare = BlowOnAShield(Attacker, ControlBare, 0.0f);
		const FShieldAndHealthLost OnWearerBare = BlowOnAShield(Attacker, WearerBare, 0.0f);
		if (Test.TestTrue(TEXT("set-up: with no shield the control's health takes the blow"),
						  OnControlBare.Health > 0.0f))
		{
			Test.TestEqual(TEXT("a wearer with no shield takes what the control takes"),
						   OnWearerBare.Health, OnControlBare.Health, 0.001f);
			Test.TestEqual(TEXT("and loses no shield, having none"), OnWearerBare.Shield, 0.0f, 0.001f);
		}
	}

	/** Health gained over this many quarter-second steps of the leech pay-out. */
	float LeechPaidOverSteps(FScopedSwinger& Who, int32 Steps)
	{
		const float Before = Who.Get(Vital::GetHealthAttribute());
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			UCataclysmLeech::PayOutStep(Who.Actor, 0.25f);
		}
		return Who.Get(Vital::GetHealthAttribute()) - Before;
	}

	/**
	 * `leech_payout_rate` is how fast a payment of leech arrives, read by `UCataclysmLeech::PayoutSecondsFor` where
	 * a payment is made. Ruled 2026-10-07 for the row then worded "50% less tick rate for your leech effects", read as
	 * the pay-out taking twice as long. Worded "Your leech pays out 50% more slowly" since #1618, the owner's wording.
	 *
	 * TWO CHARACTERS A HUNDRED METRES APART, each at half health with 10% life leech, each told of one hit that
	 * took 1200. The second carries the stat at its base of 100 with a `more` of -50. Each is paid a quarter second
	 * at a time by calling the pay-out step, which is what the regeneration timer calls.
	 */
	void ProbeLeechPayoutRate(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Slow(World, FVector(0, 100 * M, 0));
		for (FScopedSwinger* One : {&Plain, &Slow})
		{
			One->Set(Vital::GetLifeLeechAttribute(), 10.0f);
			One->Set(Vital::GetHealthAttribute(), TargetHealthPool * 0.5f);
		}
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			CarryOnAHundred(Inputs, UCataclysmLeech::PayoutRateStat, ECataclysmStatBucket::More, -50.0f);
			Slow.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		UCataclysmLeech::NoteHit(Plain.AbilitySystem, 1200.0f, FGameplayTagContainer());
		UCataclysmLeech::NoteHit(Slow.AbilitySystem, 1200.0f, FGameplayTagContainer());
		if (!Test.TestTrue(TEXT("set-up: each character is owed one payment of leech"),
						   Plain.AbilitySystem->GetLeechPayments().Num() == 1
							   && Slow.AbilitySystem->GetLeechPayments().Num() == 1))
		{
			return;
		}
		Test.TestEqual(TEXT("the payment made under the stat is the same size as the control's"),
					   Slow.AbilitySystem->GetLeechPayments()[0].Remaining,
					   Plain.AbilitySystem->GetLeechPayments()[0].Remaining, 0.001f);

		// THE FIRST QUARTER SECOND.
		const float PlainFirst = LeechPaidOverSteps(Plain, 1);
		const float SlowFirst = LeechPaidOverSteps(Slow, 1);
		if (!Test.TestTrue(TEXT("set-up: the control is paid something in the first step"), PlainFirst > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("a payment made under a more of -50 pays half as much in the first step, so "
							"PayoutSecondsFor really reads leech_payout_rate"),
					   SlowFirst, PlainFirst * 0.5f, 0.01f);

		// BY THREE SECONDS, eleven more steps: the control has been paid in full and owes nothing.
		const float PlainByThree = PlainFirst + LeechPaidOverSteps(Plain, 11);
		const float SlowByThree = SlowFirst + LeechPaidOverSteps(Slow, 11);
		Test.TestEqual(TEXT("control: after 3 seconds nothing is owed"),
					   Plain.AbilitySystem->GetLeechPayments().Num(), 0);
		Test.TestEqual(TEXT("under the stat half the control's total has arrived by 3 seconds"),
					   SlowByThree, PlainByThree * 0.5f, 0.01f);
		Test.TestEqual(TEXT("and the payment is still running"), Slow.AbilitySystem->GetLeechPayments().Num(), 1);

		// BY SIX SECONDS, twelve more: the same total, in twice the time.
		const float SlowBySix = SlowByThree + LeechPaidOverSteps(Slow, 12);
		Test.TestEqual(TEXT("and by 6 seconds the same total as the control was paid in 3"),
					   SlowBySix, PlainByThree, 0.01f);
		Test.TestEqual(TEXT("with nothing owed after it"), Slow.AbilitySystem->GetLeechPayments().Num(), 0);
		Test.TestEqual(TEXT("control: three more seconds pay the control nothing further"),
					   LeechPaidOverSteps(Plain, 12), 0.0f, 0.001f);
	}

	/**
	 * `strike_arc_at_least_degrees`, asked by `UCataclysmStrikeSkill::ArcAtLeastDegrees` with the skill's tags.
	 * Ruled 2026-10-07: "Your heavy attack hits all enemies in a 180 degree arc in front of you".
	 *
	 * TWO CHARACTERS A HUNDRED METRES APART, each with the same 60-degree melee strike tagged as the heavy attack.
	 * The second carries the stat at 180 on a line requiring `Slot.Heavy`. Then the second's strike is retagged as
	 * a strike that is not the heavy attack.
	 */
	void ProbeStrikeArcAtLeastDegrees(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Carrying(World, FVector(0, 100 * M, 0));
		GrantFlatRequiring(Carrying.Actor, UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat, 180.0f,
						   TEXT("Slot.Heavy"));

		const auto HeavyStrike = [&Test](FScopedSwinger& Who) -> UCataclysmStrikeSkill*
		{
			const FGameplayAbilitySpecHandle Handle = Who.AbilitySystem->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy,
				/*Level=*/1, Who.Actor);
			FGameplayAbilitySpec* Spec = Who.AbilitySystem->FindAbilitySpecFromHandle(Handle);
			UCataclysmStrikeSkill* Skill =
				Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=60"));
				Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee, Slot.Heavy"));
			}
			Test.TestTrue(TEXT("set-up: a melee strike tagged as the heavy attack is granted"),
						  Skill && Skill->SkillTags.Num() == 2);
			return Skill;
		};
		UCataclysmStrikeSkill* PlainStrike = HeavyStrike(Plain);
		UCataclysmStrikeSkill* CarryingStrike = HeavyStrike(Carrying);
		if (!PlainStrike || !CarryingStrike)
		{
			return;
		}

		Test.TestEqual(TEXT("control: a heavy strike without strike_arc_at_least_degrees keeps its 60 degrees"),
					   PlainStrike->ArcDegrees(), 60.0f, 0.001f);
		Test.TestEqual(TEXT("and one carrying it at 180 is 180 degrees wide, so ArcAtLeastDegrees really reads it"),
					   CarryingStrike->ArcDegrees(), 180.0f, 0.001f);

		CarryingStrike->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee"));
		Test.TestEqual(TEXT("and the same character's strike that is not the heavy attack keeps its 60"),
					   CarryingStrike->ArcDegrees(), 60.0f, 0.001f);
	}

	/**
	 * `strike_thrown_metres`, asked by `UCataclysmStrikeSkill::ThrownReachCm` with the skill's tags. Ruled 2026-12-09:
	 * "Your Shield Bash throws your shield up to 8 meters" (WAR-SHD-H-1).
	 *
	 * TWO CHARACTERS A HUNDRED METRES APART, each with the same melee strike tagged as the heavy attack. The second
	 * carries the stat at 8 on a line requiring `Slot.Heavy`. Then the second's strike is retagged as a strike that is
	 * not the heavy attack. What a throw then does is `Cataclysm.ShieldThrow.`'s.
	 */
	void ProbeStrikeThrownMetres(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Carrying(World, FVector(0, 100 * M, 0));
		GrantFlatRequiring(Carrying.Actor, UCataclysmStrikeSkill::StrikeThrownMetresStat, 8.0f, TEXT("Slot.Heavy"));

		const auto HeavyStrike = [&Test](FScopedSwinger& Who) -> UCataclysmStrikeSkill*
		{
			const FGameplayAbilitySpecHandle Handle = Who.AbilitySystem->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy,
				/*Level=*/1, Who.Actor);
			FGameplayAbilitySpec* Spec = Who.AbilitySystem->FindAbilitySpecFromHandle(Handle);
			UCataclysmStrikeSkill* Skill =
				Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=2.5; Angle=60; MaxTargets=1"));
				Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee, Slot.Heavy"));
			}
			Test.TestTrue(TEXT("set-up: a melee strike tagged as the heavy attack is granted"),
						  Skill && Skill->SkillTags.Num() == 2);
			return Skill;
		};
		UCataclysmStrikeSkill* PlainStrike = HeavyStrike(Plain);
		UCataclysmStrikeSkill* CarryingStrike = HeavyStrike(Carrying);
		if (!PlainStrike || !CarryingStrike)
		{
			return;
		}

		Test.TestEqual(TEXT("control: a heavy strike without strike_thrown_metres is not thrown"),
					   PlainStrike->ThrownReachCm(), 0.0f, 0.001f);
		Test.TestEqual(TEXT("and one carrying it at 8 is thrown 800 cm, so ThrownReachCm really reads it"),
					   CarryingStrike->ThrownReachCm(), 800.0f, 0.001f);

		CarryingStrike->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee"));
		Test.TestEqual(TEXT("and the same character's strike that is not the heavy attack is not thrown"),
					   CarryingStrike->ThrownReachCm(), 0.0f, 0.001f);
	}

	/**
	 * `strike_line_metres`, asked by `UCataclysmStrikeSkill::LineReachCm` with the skill's tags. Accepted 2026-12-11:
	 * "Your Rending Strike is a 6 meter thrust through every enemy in its line" (WAR-SW-H-1).
	 *
	 * TWO CHARACTERS A HUNDRED METRES APART, each with the same melee strike tagged as the heavy attack. The second
	 * carries the stat at 6 on a line requiring `Slot.Heavy`. Then the second's strike is retagged as a strike that is
	 * not the heavy attack. What a line then strikes is `Cataclysm.StrikeLine.`'s.
	 */
	void ProbeStrikeLineMetres(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Carrying(World, FVector(0, 100 * M, 0));
		GrantFlatRequiring(Carrying.Actor, UCataclysmStrikeSkill::StrikeLineMetresStat, 6.0f, TEXT("Slot.Heavy"));

		const auto HeavyStrike = [&Test](FScopedSwinger& Who) -> UCataclysmStrikeSkill*
		{
			const FGameplayAbilitySpecHandle Handle = Who.AbilitySystem->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy,
				/*Level=*/1, Who.Actor);
			FGameplayAbilitySpec* Spec = Who.AbilitySystem->FindAbilitySpecFromHandle(Handle);
			UCataclysmStrikeSkill* Skill =
				Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=30"));
				Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee, Slot.Heavy"));
			}
			Test.TestTrue(TEXT("set-up: a melee strike tagged as the heavy attack is granted"),
						  Skill && Skill->SkillTags.Num() == 2);
			return Skill;
		};
		UCataclysmStrikeSkill* PlainStrike = HeavyStrike(Plain);
		UCataclysmStrikeSkill* CarryingStrike = HeavyStrike(Carrying);
		if (!PlainStrike || !CarryingStrike)
		{
			return;
		}

		Test.TestEqual(TEXT("control: a heavy strike without strike_line_metres has no line"),
					   PlainStrike->LineReachCm(), 0.0f, 0.001f);
		Test.TestEqual(TEXT("and one carrying it at 6 has a line of 600 cm, so LineReachCm really reads it"),
					   CarryingStrike->LineReachCm(), 600.0f, 0.001f);

		CarryingStrike->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee"));
		Test.TestEqual(TEXT("and the same character's strike that is not the heavy attack has no line"),
					   CarryingStrike->LineReachCm(), 0.0f, 0.001f);
	}

	/**
	 * `stagger_root_seconds`, read by `UCataclysmSkillEffects::ApplyStagger` from the staggering character once
	 * the stagger has landed. Ruled 2026-10-07: "Enemies you stagger are also briefly rooted for 0.5-1.5 seconds".
	 *
	 * TWO PAIRS A HUNDRED METRES APART, a staggerer at X = 0 and its target two metres along X. The second staggerer
	 * carries the stat at half a second. The root is read as the seconds left on the pin its target carries,
	 * against the seconds left on the stagger the same call laid, which runs for one second.
	 */
	void ProbeStaggerRootSeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger PlainTarget(World, FVector(2 * M, 0, 0));
		FScopedSwinger Carrying(World, FVector(0, 100 * M, 0));
		FScopedSwinger CarryingTarget(World, FVector(2 * M, 100 * M, 0));
		GrantFlat(Carrying.Actor, UCataclysmSkillEffects::StaggerRootSecondsStat, 0.5f);

		const bool bPlainStaggered = UCataclysmSkillEffects::ApplyStagger(Plain.Actor, PlainTarget.Actor);
		const bool bCarryingStaggered = UCataclysmSkillEffects::ApplyStagger(Carrying.Actor, CarryingTarget.Actor);
		const float StaggerLeft =
			SecondsLeftOfTag(CarryingTarget.AbilitySystem, UCataclysmSkillEffects::StaggeredTag());
		if (!Test.TestTrue(TEXT("set-up: both staggers land, and the stagger has seconds to run"),
						   bPlainStaggered && bCarryingStaggered && StaggerLeft > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("control: a target staggered by a character without stagger_root_seconds is not pinned"),
					   SecondsLeftOfTag(PlainTarget.AbilitySystem, UCataclysmSkillEffects::PinnedTag()), 0.0f, 0.001f);
		Test.TestEqual(TEXT("and one staggered by a character carrying it at 0.5 is pinned for half as long as "
							"its one-second stagger, so ApplyStagger really reads it"),
					   SecondsLeftOfTag(CarryingTarget.AbilitySystem, UCataclysmSkillEffects::PinnedTag()),
					   StaggerLeft * 0.5f / UCataclysmSkillEffects::StaggerSeconds, 0.01f);
	}

	/**
	 * What one use of a Movement skill did, for the four stats a worn row states that only that skill reads.
	 * Ruled 2026-10-07.
	 */
	struct FMovementRiderRun
	{
		/** Whether the skill ran. An empty answer is also what a skill that did nothing gives. */
		bool bUsed = false;
		/** Where the user stood afterwards. */
		FVector ArrivedAt = FVector::ZeroVector;
		/** For a walked charge: the way it was walking, read before its first step. */
		FVector WalkingToward = FVector::ZeroVector;
		/** The health each enemy lost, in the order the enemies were given. */
		TArray<float> Lost;
		/** Where each enemy stood afterwards, in the same order. */
		TArray<FVector> EndedAt;
		/** What one plain hit of the asked per cent, with the skill's tags, took from the control enemy. */
		float PlainHitLost = 0.0f;
		/** Set-up: whether the enemy made immune to displacement answered that it was. */
		bool bTheImmuneOneWasImmune = false;
	};

	/**
	 * One use of one Movement skill by a user at the origin facing +X, among enemies at the places given.
	 *
	 * NO ACTOR IS SPAWNED WITHIN 2 M OF ANOTHER BY ANY CALLER. A control enemy stands 30 m to the side at
	 * (0, -30 m), outside everything, and takes one plain hit after the use when `PlainHitPercent` is above nought.
	 * The skill states its own hit as 100 per cent of weapon damage, so nothing here reads the slot table. The
	 * critical strike roll is pinned at 100, which never critically strikes. With no player controller the aimed
	 * point is the user's own facing at the skill's full range.
	 *
	 * `WalkTo` drives a walked charge by hand: the user is put at each point in turn and one step is taken there,
	 * because no timer fires in this world.
	 */
	FMovementRiderRun UseAMovementSkillAmong(const TCHAR* ParamsCell, const TCHAR* TagsCell,
		TFunctionRef<void(TMap<FName, FCataclysmStatInputs>&)> Carry, const TArray<FVector>& EnemiesAt,
		int32 ImmuneToDisplacement = INDEX_NONE, float PlainHitPercent = 0.0f,
		const TArray<FVector>& WalkTo = TArray<FVector>())
	{
		FMovementRiderRun Run;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Run;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FPinnedRoll NeverCritical(TEXT("Cataclysm.CritRoll"), 100.0f);

		FScopedSwinger User(World, FVector::ZeroVector);
		FScopedSwinger ControlEnemy(World, FVector(0.0f, -3000.0f, 0.0f));
		TArray<TUniquePtr<FScopedSwinger>> Enemies;
		for (const FVector& EnemyAt : EnemiesAt)
		{
			Enemies.Add(MakeUnique<FScopedSwinger>(World, EnemyAt));
		}
		if (Enemies.IsValidIndex(ImmuneToDisplacement))
		{
			Enemies[ImmuneToDisplacement]->AbilitySystem->GrantImmunity(FName(TEXT("Displacement")), User.Actor, 60.0f);
			Run.bTheImmuneOneWasImmune =
				UCataclysmSkillTemplate::IsImmuneTo(Enemies[ImmuneToDisplacement]->Actor, TEXT("Displacement"));
		}

		TMap<FName, FCataclysmStatInputs> Inputs;
		Carry(Inputs);
		if (Inputs.Num() > 0)
		{
			User.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		const FGameplayAbilitySpecHandle Handle = User.AbilitySystem->GiveAbilityInSlot(
			UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Movement, /*Level=*/100, User.Actor);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? User.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmMovementSkill* Skill = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Skill)
		{
			return Run;
		}
		Skill->SkillName = TEXT("A movement skill a row may add to");
		Skill->Params = UCataclysmSkillShapes::ParseParams(ParamsCell);
		Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TagsCell);
		Skill->DamagePercentOverride = 100.0f;

		TArray<float> HealthBefore;
		for (const TUniquePtr<FScopedSwinger>& Enemy : Enemies)
		{
			HealthBefore.Add(Enemy->Get(Vital::GetHealthAttribute()));
		}

		Run.bUsed = User.AbilitySystem->TryActivateAbility(Handle);
		Run.WalkingToward = UCataclysmMovementSkill::AdvanceDirectionFor(User.Actor);
		for (const FVector& Step : WalkTo)
		{
			User.Actor->SetActorLocation(Step);
			Skill->AdvanceOneStep();
		}
		Run.ArrivedAt = User.Actor->GetActorLocation();

		for (int32 Index = 0; Index < Enemies.Num(); ++Index)
		{
			Run.Lost.Add(HealthBefore[Index] - Enemies[Index]->Get(Vital::GetHealthAttribute()));
			Run.EndedAt.Add(Enemies[Index]->Actor->GetActorLocation());
		}
		if (PlainHitPercent > 0.0f)
		{
			const float ControlBefore = ControlEnemy.Get(Vital::GetHealthAttribute());
			UCataclysmSkillEffects::ApplyHit(User.Actor, ControlEnemy.Actor, PlainHitPercent, Skill->SkillTags);
			Run.PlainHitLost = ControlBefore - ControlEnemy.Get(Vital::GetHealthAttribute());
		}
		return Run;
	}

	/** The tags of a movement skill in the Movement slot, which is what each of the four rows is restricted to. */
	const TCHAR* const MovementRiderTags = TEXT("Item.Weapon.Wand, Element.Demonic, Slot.Movement");

	/**
	 * `movement_pulls_nearby_on_arrival` is read by a Movement skill where it arrived. A blink of 8 m with one enemy
	 * 3 m beyond where it lands: with no row the enemy stays; with the flag it ends 1.5 m from the user.
	 */
	void ProbeMovementPullsNearby(FAutomationTestBase& Test)
	{
		const TArray<FVector> OneEnemy = {FVector(1100.0f, 0.0f, 0.0f)};
		const FMovementRiderRun Plain = UseAMovementSkillAmong(TEXT("Mode=Blink; Range=8"), MovementRiderTags,
			[](TMap<FName, FCataclysmStatInputs>&) {}, OneEnemy);
		const FMovementRiderRun Carrying = UseAMovementSkillAmong(TEXT("Mode=Blink; Range=8"), MovementRiderTags,
			[](TMap<FName, FCataclysmStatInputs>& Inputs)
			{
				CarryFlat(Inputs, UCataclysmMovementSkill::PullsNearbyOnArrivalStat, 1.0f);
			}, OneEnemy);
		if (!Test.TestTrue(TEXT("both users blinked"), Plain.bUsed && Carrying.bUsed))
		{
			return;
		}
		Test.TestEqual(TEXT("with no row the enemy stays 3 m from where the blink arrived"),
					   static_cast<float>(FVector::Dist2D(Plain.EndedAt[0], Plain.ArrivedAt)), 300.0f, 1.0f);
		Test.TestEqual(TEXT("movement_pulls_nearby_on_arrival is read: the enemy ends 1.5 m from the user"),
					   static_cast<float>(FVector::Dist2D(Carrying.EndedAt[0], Carrying.ArrivedAt)), 150.0f, 1.0f);
	}

	/**
	 * `movement_path_damage_percent` is read by a charge for what its path crossed. One enemy stands on the line of
	 * an 8 m charge: a user carrying 75 takes more from it than a plain user's charge does.
	 */
	void ProbeMovementPathDamage(FAutomationTestBase& Test)
	{
		const TArray<FVector> OneEnemy = {FVector(300.0f, 0.0f, 0.0f)};
		const TCHAR* Charge = TEXT("Mode=Charge; Range=8; Radius=1.5");
		const FMovementRiderRun Plain = UseAMovementSkillAmong(Charge, MovementRiderTags,
			[](TMap<FName, FCataclysmStatInputs>&) {}, OneEnemy);
		const FMovementRiderRun Carrying = UseAMovementSkillAmong(Charge, MovementRiderTags,
			[](TMap<FName, FCataclysmStatInputs>& Inputs)
			{
				CarryFlat(Inputs, UCataclysmMovementSkill::PathDamagePercentStat, 75.0f);
			}, OneEnemy);
		if (!Test.TestTrue(TEXT("both users charged"), Plain.bUsed && Carrying.bUsed)
			|| !Test.TestTrue(TEXT("set-up: the plain charge's own blow hurt the enemy on its line"), Plain.Lost[0] > 0.0f))
		{
			return;
		}
		Test.TestTrue(TEXT("movement_path_damage_percent is read: the carrying user's charge takes more"),
					  Carrying.Lost[0] > Plain.Lost[0] + 1.0f);
	}

	/**
	 * `movement_random_direction` is read by a Movement skill that goes where the player pointed. With the roll
	 * pinned at 90 degrees a plain user's blink still goes 8 m along +X and a carrying user's goes 8 m along +Y.
	 */
	void ProbeMovementRandomDirection(FAutomationTestBase& Test)
	{
		const FPinnedRoll TowardY(TEXT("Cataclysm.MovementDirectionRoll"), 90.0f);
		const FMovementRiderRun Plain = UseAMovementSkillAmong(TEXT("Mode=Blink; Range=8"), MovementRiderTags,
			[](TMap<FName, FCataclysmStatInputs>&) {}, TArray<FVector>());
		const FMovementRiderRun Carrying = UseAMovementSkillAmong(TEXT("Mode=Blink; Range=8"), MovementRiderTags,
			[](TMap<FName, FCataclysmStatInputs>& Inputs)
			{
				CarryFlat(Inputs, UCataclysmMovementSkill::RandomDirectionStat, 1.0f);
			}, TArray<FVector>());
		if (!Test.TestTrue(TEXT("both users blinked"), Plain.bUsed && Carrying.bUsed))
		{
			return;
		}
		Test.TestTrue(TEXT("with no row the blink goes where it was aimed"),
					  Plain.ArrivedAt.Equals(FVector(800.0f, 0.0f, 0.0f), 1.0));
		Test.TestTrue(TEXT("movement_random_direction is read: the blink goes the rolled way instead"),
					  Carrying.ArrivedAt.Equals(FVector(0.0f, 800.0f, 0.0f), 1.0));
	}

	/**
	 * `movement_explodes_at_both_ends` is read by a Movement skill where it began and where it arrived. A blink
	 * that strikes nobody, with one enemy 2.8 m from where it began: untouched with no row, hurt with the flag.
	 */
	void ProbeMovementExplodesAtBothEnds(FAutomationTestBase& Test)
	{
		const TArray<FVector> OneEnemy = {FVector(0.0f, 280.0f, 0.0f)};
		const FMovementRiderRun Plain = UseAMovementSkillAmong(TEXT("Mode=Blink; Range=8"), MovementRiderTags,
			[](TMap<FName, FCataclysmStatInputs>&) {}, OneEnemy);
		const FMovementRiderRun Carrying = UseAMovementSkillAmong(TEXT("Mode=Blink; Range=8"), MovementRiderTags,
			[](TMap<FName, FCataclysmStatInputs>& Inputs)
			{
				CarryFlat(Inputs, UCataclysmMovementSkill::ExplodesAtBothEndsStat, 1.0f);
			}, OneEnemy);
		if (!Test.TestTrue(TEXT("both users blinked"), Plain.bUsed && Carrying.bUsed))
		{
			return;
		}
		Test.TestEqual(TEXT("with no row the enemy near where the blink began loses nothing"), Plain.Lost[0], 0.0f, 0.001f);
		Test.TestTrue(TEXT("movement_explodes_at_both_ends is read: under the flag it is hurt"), Carrying.Lost[0] > 1.0f);
	}

	/**
	 * `crowd_control_health_ceiling_reduction`, read by
	 * `UCataclysmSkillEffects::CrowdControlRefusedByHealthCeiling` where a stun, a knockdown, a fear or a
	 * displacement is applied. Ruled 2026-10-07: "You cannot apply CC effects to enemies above 50% HP". Two
	 * appliers, the second carrying the stat at a flat 50, each apply a designed stun to a target of their own
	 * at full health. The plain applier's target is stunned; the other's is not, and that application answers
	 * false. The carrying applier then stuns a third target at 40% health, so it is not refusing everything.
	 *
	 * STANDING: the plain applier at the origin and its target 2 m along X. The carrying applier 100 m along Y,
	 * its healthy target 2 m along X from it and its hurt target 2 m the other way.
	 */
	void ProbeCrowdControlHealthCeiling(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger PlainApplier(World, FVector::ZeroVector);
		FScopedSwinger PlainsTarget(World, FVector(2 * M, 0, 0));
		FScopedSwinger Carrier(World, FVector(0, 100 * M, 0));
		FScopedSwinger CarriersHealthy(World, FVector(2 * M, 100 * M, 0));
		FScopedSwinger CarriersHurt(World, FVector(-2 * M, 100 * M, 0));
		GrantFlat(Carrier.Actor, UCataclysmSkillEffects::CrowdControlHealthCeilingStat, 50.0f);
		CarriersHurt.Set(Vital::GetHealthAttribute(), TargetHealthPool * 0.4f);

		const bool bPlainApplied = UCataclysmSkillEffects::ApplyStun(
			PlainApplier.Actor, PlainsTarget.Actor, /*DurationSeconds=*/1.5f, /*DamageDealt=*/0.0f,
			/*bStunIsDesigned=*/true);
		const bool bCarrierApplied = UCataclysmSkillEffects::ApplyStun(
			Carrier.Actor, CarriersHealthy.Actor, /*DurationSeconds=*/1.5f, /*DamageDealt=*/0.0f,
			/*bStunIsDesigned=*/true);
		const bool bCarrierAppliedToHurt = UCataclysmSkillEffects::ApplyStun(
			Carrier.Actor, CarriersHurt.Actor, /*DurationSeconds=*/1.5f, /*DamageDealt=*/0.0f,
			/*bStunIsDesigned=*/true);
		Test.TestTrue(TEXT("control: a plain applier stuns a target at full health"),
					  bPlainApplied && UCataclysmSkillEffects::IsStunned(PlainsTarget.Actor));
		Test.TestFalse(TEXT("and one carrying crowd_control_health_ceiling_reduction at 50 does not, so "
							"CrowdControlRefusedByHealthCeiling really reads it"),
					   bCarrierApplied || UCataclysmSkillEffects::IsStunned(CarriersHealthy.Actor));
		Test.TestTrue(TEXT("and the same applier stuns a target at 40% health"),
					  bCarrierAppliedToHurt && UCataclysmSkillEffects::IsStunned(CarriersHurt.Actor));
	}

	/**
	 * `cannot_walk`, read by `UCataclysmSkillEffects::CannotWalkByARow`, which is what
	 * `ACataclysmPlayerController::PawnCannotWalk` asks for its fifth reason. Ruled 2026-10-08: "You cannot move
	 * while channeling any skill". Two characters, the second carrying the stat at a flat 1: the plain one is not
	 * forbidden to walk and the carrying one is.
	 *
	 * WHAT THIS DOES NOT REACH. That a player's step is then refused: `PawnCannotWalk` runs on a player controller
	 * and no automation test has one. This observes the function that controller calls, and no further.
	 *
	 * STANDING: the plain character at the origin, the carrying one 100 m along Y.
	 */
	void ProbeCannotWalk(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Carrier(World, FVector(0, 100 * M, 0));
		GrantFlat(Carrier.Actor, UCataclysmSkillEffects::CannotWalkStat, 1.0f);

		Test.TestFalse(TEXT("control: a character with no row is not forbidden to walk"),
					   UCataclysmSkillEffects::CannotWalkByARow(Plain.Actor));
		Test.TestTrue(TEXT("and one carrying cannot_walk at 1 is, so CannotWalkByARow really reads it"),
					  UCataclysmSkillEffects::CannotWalkByARow(Carrier.Actor));
	}

	/**
	 * `hit_taken_cancels_skills`, asked by `UCataclysmAbilitySystemComponent::NoteHitTaken` once for each running
	 * skill with that skill's tags. Ruled 2026-10-08: "Taking a hit interrupts any skill currently being used".
	 *
	 * TWO CHARACTERS A HUNDRED METRES APART, each spinning the same strike for three seconds, so that each has a
	 * skill running. The second carries the stat at a flat 1. Each is then told of one landed hit, by the form of
	 * `NoteHitTaken` a resolved blow calls, with nobody named as the attacker. The plain one goes on spinning and
	 * the carrying one does not.
	 *
	 * WHAT THIS DOES NOT REACH. Which hits count and which skills are left alone: `Cataclysm.HitCancels.*` in
	 * `CataclysmSkillTemplateTests.cpp` holds those, through real blows.
	 */
	void ProbeHitTakenCancelsSkills(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Carrier(World, FVector(0, 100 * M, 0));
		GrantFlat(Carrier.Actor, UCataclysmAbilitySystemComponent::HitTakenCancelsSkillsStat, 1.0f);

		const auto SpinningStrike = [&Test](FScopedSwinger& Who) -> UCataclysmStrikeSkill*
		{
			const FGameplayAbilitySpecHandle Handle = Who.AbilitySystem->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy,
				/*Level=*/1, Who.Actor);
			FGameplayAbilitySpec* Spec = Who.AbilitySystem->FindAbilitySpecFromHandle(Handle);
			UCataclysmStrikeSkill* Skill =
				Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				Skill->Params = UCataclysmSkillShapes::ParseParams(
					TEXT("Radius=3; Angle=360; Duration=3; Interval=0.5"));
				Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee"));
			}
			const bool bSpinning = Skill
				&& Who.AbilitySystem->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false)
				&& Skill->IsActive();
			Test.TestTrue(TEXT("set-up: a strike that spins for three seconds is used and is still running"),
						  bSpinning);
			return bSpinning ? Skill : nullptr;
		};
		UCataclysmStrikeSkill* PlainSpin = SpinningStrike(Plain);
		UCataclysmStrikeSkill* CarrierSpin = SpinningStrike(Carrier);
		if (!PlainSpin || !CarrierSpin)
		{
			return;
		}

		Plain.AbilitySystem->NoteHitTaken(/*bLanded=*/true, /*Attacker=*/nullptr, /*bDamageOverTime=*/false);
		Carrier.AbilitySystem->NoteHitTaken(/*bLanded=*/true, /*Attacker=*/nullptr, /*bDamageOverTime=*/false);

		Test.TestTrue(TEXT("control: a character with no row goes on spinning after a landed hit"),
					  PlainSpin->IsActive());
		Test.TestFalse(TEXT("and one carrying hit_taken_cancels_skills at 1 does not, so NoteHitTaken really reads it"),
					   CarrierSpin->IsActive());
	}

	/**
	 * `suffering_aura_mana_drain_immunity`, read by `UCataclysmSkillEffects::ImmuneToSufferingAuraManaDrainByARow`,
	 * which is what `ACataclysmDungeonGameMode::StepSufferingAura` asks in the condition on its mana loss. Ruled
	 * 2026-10-09, for the first half of Mana Weaver's six-piece bonus. Two characters, the second carrying the
	 * stat at a flat 1: the plain one is not immune and the carrying one is.
	 *
	 * WHAT THIS DOES NOT REACH. That the rule then leaves the mana alone: that needs a dungeon game mode, a floor
	 * carrying the rule and a possessed player, and `Cataclysm.SufferingAuraImmunity.*` in
	 * `CataclysmSufferingAuraImmunityTests.cpp` holds it. This observes the function that rule calls, and no
	 * further.
	 *
	 * STANDING: the plain character at the origin, the carrying one 100 m along Y.
	 */
	void ProbeSufferingAuraManaDrainImmunity(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Carrier(World, FVector(0, 100 * M, 0));
		GrantFlat(Carrier.Actor, UCataclysmSkillEffects::SufferingAuraManaDrainImmunityStat, 1.0f);

		Test.TestFalse(TEXT("control: a character with no row is not immune to the Suffering Aura's mana drain"),
					   UCataclysmSkillEffects::ImmuneToSufferingAuraManaDrainByARow(Plain.Actor));
		Test.TestTrue(TEXT("and one carrying suffering_aura_mana_drain_immunity at 1 is, so "
						   "ImmuneToSufferingAuraManaDrainByARow really reads it"),
					  UCataclysmSkillEffects::ImmuneToSufferingAuraManaDrainByARow(Carrier.Actor));
	}

	/**
	 * `blow_delay_seconds`, asked by `UCataclysmSkillTemplate::SecondsUntilTheSwingConnects` with the skill's tags.
	 * Ruled 2026-10-08: "Point blank AOE skills have a 0.75-1.5 second cast delay before firing".
	 *
	 * TWO CHARACTERS A HUNDRED METRES APART, each using the same strike tagged `Type.AOE.PointBlank`. The second
	 * carries the stat at 1 second on a line requiring that tag. Neither has a wind-up of its own, so the plain
	 * one's blow lands as it is used and its strike is over, and the carrying one's is still waiting to land.
	 * Then the carrying one uses a strike WITHOUT the tag, which does not wait.
	 *
	 * WHAT THIS DOES NOT REACH. How long the wait is and that the blow then lands: `Cataclysm.SkillStats.*` in
	 * `CataclysmSkillTemplateTests.cpp` holds those, on a clock.
	 *
	 * STANDING: the plain character at the origin, the carrying one 100 m along Y. Nobody is struck.
	 */
	void ProbeBlowDelaySeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Carrier(World, FVector(0, 100 * M, 0));
		GrantFlatRequiring(Carrier.Actor, UCataclysmSkillTemplate::BlowDelaySecondsStat, 1.0f,
						   TEXT("Type.AOE.PointBlank"));

		const auto StrikeIn = [&Test](FScopedSwinger& Who, ECataclysmAbilitySlot Slot, const TCHAR* TagCell,
									  int32 TagsWanted) -> UCataclysmStrikeSkill*
		{
			const FGameplayAbilitySpecHandle Handle = Who.AbilitySystem->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), Slot, /*Level=*/1, Who.Actor);
			FGameplayAbilitySpec* Spec = Who.AbilitySystem->FindAbilitySpecFromHandle(Handle);
			UCataclysmStrikeSkill* Skill =
				Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=360"));
				Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TagCell);
			}
			const bool bUsed = Skill && Skill->SkillTags.Num() == TagsWanted
				&& Who.AbilitySystem->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false);
			Test.TestTrue(TEXT("set-up: a strike with the tags asked for is granted and used"), bUsed);
			return bUsed ? Skill : nullptr;
		};
		const TCHAR* const PointBlank = TEXT("Type.Melee, Type.AOE.PointBlank");
		UCataclysmStrikeSkill* PlainStrike = StrikeIn(Plain, ECataclysmAbilitySlot::Heavy, PointBlank, 2);
		UCataclysmStrikeSkill* CarrierStrike = StrikeIn(Carrier, ECataclysmAbilitySlot::Heavy, PointBlank, 2);
		UCataclysmStrikeSkill* CarrierOther =
			StrikeIn(Carrier, ECataclysmAbilitySlot::Special, TEXT("Type.Melee"), 1);
		if (!PlainStrike || !CarrierStrike || !CarrierOther)
		{
			return;
		}

		Test.TestFalse(TEXT("control: a point-blank strike of a character with no row is not waiting to land"),
					   PlainStrike->IsWaitingForTheSwingToConnect());
		Test.TestTrue(TEXT("and one carrying blow_delay_seconds at 1 is, so SecondsUntilTheSwingConnects really "
						   "reads it"),
					  CarrierStrike->IsWaitingForTheSwingToConnect());
		Test.TestFalse(TEXT("and the same character's strike without the tag is not"),
					   CarrierOther->IsWaitingForTheSwingToConnect());
	}

	/**
	 * `minion_defences_percent_of_yours`, asked of the SUMMONER by `UCataclysmDamageCalculation::Resolve` with the
	 * minion's own type tags, at the two places it takes a defender's armour and its resistance. Ruled 2026-10-08:
	 * "Summoned minions inherit 10%-25% of your armor and resistances".
	 *
	 * TWO SUMMONERS, each holding 1,600 armour and 60 Demonic resistance, and the second granted the stat at a flat
	 * 25. Each has one imp, with health enough that a blow of 100 is not cut short by what the imp has left. The same
	 * blow is resolved against each imp at the first difficulty tier with every roll pinned: untyped, which meets
	 * armour, and then Demonic, which meets armour and that resistance. The granted summoner's imp takes less of
	 * each, and less of the Demonic one than of the untyped one, so both reads are shown.
	 *
	 * WHAT THIS DOES NOT REACH. How large the share is, the summoner's cap, penetration, a machine and a summoner
	 * that is gone: `Cataclysm.DefenderStats.*` in `CataclysmSkillTemplateTests.cpp` holds those, through real blows.
	 *
	 * STANDING: the plain summoner at the origin with its imp 2 m along X, the granted one's imp 2 m along X and
	 * 4 m along Y. This file's `FScopedFighter` spawns at the origin; nobody is struck by a skill.
	 */
	void ProbeMinionDefencesPercentOfYours(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Geared(World, /*AttackDamage=*/0.0f);
		for (FScopedFighter* Each : {&Plain, &Geared})
		{
			Each->AbilitySystem->SetNumericAttributeBase(Combat::GetArmorAttribute(), 1600.0f);
			Each->AbilitySystem->SetNumericAttributeBase(
				UCataclysmResistanceAttributeSet::GetDemonicResistanceAttribute(), 60.0f);
		}
		GrantFlat(Geared.Actor, UCataclysmDamageCalculation::MinionDefencesPercentOfYoursStat, 25.0f);

		const auto ImpAt = [&Test](FScopedFighter& Summoner, const FVector& Where) -> UAbilitySystemComponent*
		{
			ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
				Summoner.Actor, Where, /*Lifetime=*/20.0f, /*bBurns=*/false, TEXT("Imp"));
			UAbilitySystemComponent* System = Imp ? UCataclysmTargeting::AbilitySystemOf(Imp) : nullptr;
			if (!System || Imp->TypeName != FString(TEXT("Imp")))
			{
				Test.AddError(TEXT("set-up: DT_MinionTypes could not supply the Imp row. Run "
								   "tools/generate_datatable_assets.py"));
				return nullptr;
			}
			System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), TargetHealthPool);
			System->SetNumericAttributeBase(Vital::GetHealthAttribute(), TargetHealthPool);
			return System;
		};
		UAbilitySystemComponent* PlainImp = ImpAt(Plain, FVector(2 * M, 0, 0));
		UAbilitySystemComponent* GearedImp = ImpAt(Geared, FVector(2 * M, 4 * M, 0));
		if (!PlainImp || !GearedImp)
		{
			return;
		}

		const auto Taken = [](const UAbilitySystemComponent* Defender, FName DamageType)
		{
			FCataclysmIncomingHit Blow;
			Blow.Damage = 100.0f;
			Blow.DamageType = DamageType;
			return UCataclysmDamageCalculation::Resolve(Blow, Defender, /*Tier=*/1,
				/*EvasionRoll=*/100.0f, /*BlockRoll=*/100.0f, /*CritRoll=*/100.0f).DealtToHealth;
		};
		const float PlainUntyped = Taken(PlainImp, NAME_None);
		const float GearedUntyped = Taken(GearedImp, NAME_None);
		const float PlainDemonic = Taken(PlainImp, FName(TEXT("Demonic")));
		const float GearedDemonic = Taken(GearedImp, FName(TEXT("Demonic")));
		if (!Test.TestTrue(TEXT("control: the imp of a summoner with no row takes the whole of both blows"),
						   PlainUntyped > 99.0f && PlainDemonic > 99.0f))
		{
			return;
		}
		Test.TestTrue(TEXT("minion_defences_percent_of_yours is read for armour: the granted summoner's imp takes "
						   "less of an untyped blow"),
					  GearedUntyped < PlainUntyped * 0.99f);
		Test.TestTrue(TEXT("and for resistance: it takes less again of a blow of a type its summoner resists"),
					  GearedDemonic < GearedUntyped * 0.99f);
	}

	/**
	 * `class_points_granted`, read by `UCataclysmPassivePoints::GrantedByWornRows` off the modifiers the worn rows
	 * made, in `UCataclysmEquipmentComponent::RefreshAttributes`. Ruled 2026-10-09: "Gain 5-10 class points". Two
	 * sets of worn modifiers, the second holding the stat at a flat 7: the plain one grants no point and the
	 * carrying one grants 7.
	 *
	 * NO CHARACTER IS MADE, and that is the reader's own shape: it is handed the worn modifiers and asks no ability
	 * system for anything. `Cataclysm.Passives.ClassPointsFromGear.` is where a real character wears the row.
	 */
	void ProbeClassPointsGranted(FAutomationTestBase& Test)
	{
		const TMap<FName, TArray<FCataclysmStatModifier>> Plain;

		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = 7.0f;
		TMap<FName, TArray<FCataclysmStatModifier>> Carrier;
		Carrier.FindOrAdd(FName(UCataclysmPassivePoints::GrantedByGearStat)).Add(Row);

		Test.TestEqual(TEXT("control: worn modifiers with no such row grant no class point"),
					   UCataclysmPassivePoints::GrantedByWornRows(Plain), 0);
		Test.TestEqual(TEXT("and ones carrying class_points_granted at 7 grant 7, so GrantedByWornRows really "
							"reads it"),
					   UCataclysmPassivePoints::GrantedByWornRows(Carrier), 7);
	}

	/**
	 * Whether a War hit of one point on a fighter holding `Stats` leaves it immune to War damage. For the two
	 * probes below. The blow is a direct one of the type, as a dungeon floor rule sends one, so nothing of the
	 * attacker's is read. A chance of 100 is not rolled, so no roll is pinned.
	 *
	 * STANDING: nowhere. Both are bare actors with no root component, as `HealthAfterBlows` above makes them, so
	 * neither has a body to overlap the other, and a direct blow reads no distance.
	 */
	bool AWarHitLeavesItsTakerImmuneToWar(FAutomationTestBase& Test, UWorld* World, const TMap<FName, float>& Stats)
	{
		FScopedFighter Attacker(World, /*AttackDamage=*/0.0f);
		FScopedFighter Taker(World, /*AttackDamage=*/0.0f);
		GrantFlats(Taker.Actor, Stats);

		const FName War(TEXT("War"));
		FCataclysmHitDelivery OfWar;
		OfWar.DamageType = War;
		const float Before = Taker.Health();
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Taker.Actor, 1.0f, OfWar);
		Test.TestTrue(TEXT("set-up: the War hit took health from its taker"), Taker.Health() < Before);

		const UCataclysmAbilitySystemComponent* Its =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Taker.Actor));
		return Its && Its->IsImmuneToDamageType(War);
	}

	/**
	 * `damage_type_immunity_on_hit_chance`, read by `UCataclysmAbilitySystemComponent::RollDamageTypeImmunityOnHit`,
	 * which `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` calls once a typed hit's health is written.
	 * Ruled 2026-10-12, for Shard of Anarchy's six-piece bonus. Two fighters, both holding the seconds at 5; only
	 * the second holds the chance, at 100. A War hit leaves the first open to War damage and the second immune.
	 *
	 * WHAT THIS DOES NOT REACH. A chance under 100, the roll, the length of the window and what the window
	 * refuses: `Cataclysm.BlockShare.` in `CataclysmBlockShareTests.cpp` holds those.
	 */
	void ProbeDamageTypeImmunityOnHitChance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FName Chance(UCataclysmAbilitySystemComponent::DamageTypeImmunityOnHitChanceStat);
		const FName Seconds(UCataclysmAbilitySystemComponent::DamageTypeImmunityOnHitSecondsStat);
		Test.TestFalse(TEXT("control: a fighter holding the seconds and no chance is not immune after a War hit"),
					   AWarHitLeavesItsTakerImmuneToWar(Test, World, {{Seconds, 5.0f}}));
		Test.TestTrue(TEXT("and one also holding damage_type_immunity_on_hit_chance at 100 is, so "
						   "RollDamageTypeImmunityOnHit really reads it"),
					  AWarHitLeavesItsTakerImmuneToWar(Test, World, {{Seconds, 5.0f}, {Chance, 100.0f}}));
	}

	/**
	 * `damage_type_immunity_on_hit_seconds`, read in the same function. The mirror of the probe above: both
	 * fighters hold the chance at 100 and only the second holds the seconds, at 5.
	 */
	void ProbeDamageTypeImmunityOnHitSeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FName Chance(UCataclysmAbilitySystemComponent::DamageTypeImmunityOnHitChanceStat);
		const FName Seconds(UCataclysmAbilitySystemComponent::DamageTypeImmunityOnHitSecondsStat);
		Test.TestFalse(TEXT("control: a fighter holding the chance and no seconds is not immune after a War hit"),
					   AWarHitLeavesItsTakerImmuneToWar(Test, World, {{Chance, 100.0f}}));
		Test.TestTrue(TEXT("and one also holding damage_type_immunity_on_hit_seconds at 5 is, so "
						   "RollDamageTypeImmunityOnHit really reads it"),
					  AWarHitLeavesItsTakerImmuneToWar(Test, World, {{Chance, 100.0f}, {Seconds, 5.0f}}));
	}

	/**
	 * `retaliation_cannot_be_mitigated`, read by `UCataclysmRetaliation::CannotBeMitigatedFor` where
	 * `UCataclysmRetaliation::Pay` builds the blow it sends. Ruled 2026-10-12, for "Retaliation damage cannot be
	 * reduced or mitigated by the attacker". Two retaliators, each with retaliation at 20, each pay once for a blow
	 * of 500 struck by the same attacker, which holds 5,000 armour. Only the second holds the flag, at a flat 1.
	 * The first payment is reduced by the armour; the second takes the whole 100.
	 *
	 * NO ROLL IS MADE: the attacker has no evasion and no block chance, and retaliation cannot critically strike.
	 *
	 * STANDING: nowhere. All three are bare actors with no root component, as `HealthAfterBlows` above makes them,
	 * so none has a body to overlap another, and retaliation with no radius searches no area.
	 *
	 * WHAT THIS DOES NOT REACH. Each of the six steps on its own, the pools, the immunities and a reflected hit:
	 * `Cataclysm.RetaliationUnmitigated.` in `CataclysmRetaliationTests.cpp` holds those.
	 */
	void ProbeRetaliationCannotBeMitigated(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Attacker(World, /*AttackDamage=*/0.0f);
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		Attacker.AbilitySystem->SetNumericAttributeBase(Combat::GetArmorAttribute(), 5000.0f);
		Plain.AbilitySystem->SetNumericAttributeBase(Combat::GetRetaliationAttribute(), 20.0f);
		Holding.AbilitySystem->SetNumericAttributeBase(Combat::GetRetaliationAttribute(), 20.0f);
		GrantFlats(Holding.Actor, {{FName(UCataclysmRetaliation::CannotBeMitigatedStat), 1.0f}});

		const float ThroughArmour =
			UCataclysmRetaliation::Pay(Plain.AbilitySystem, Plain.Actor, Attacker.Actor, /*DamageTaken=*/500.0f);
		Test.TestTrue(*FString::Printf(TEXT("control: with no flag the attacker's armour takes a share of the 100 "
											"sent, and not all of it: %.2f reached health"), ThroughArmour),
					  ThroughArmour > 0.0f && ThroughArmour < 99.0f);

		const float Whole =
			UCataclysmRetaliation::Pay(Holding.AbilitySystem, Holding.Actor, Attacker.Actor, /*DamageTaken=*/500.0f);
		Test.TestEqual(TEXT("and with retaliation_cannot_be_mitigated at 1 the whole 100 reaches health, so "
							"CannotBeMitigatedFor really reads it"),
					   Whole, 100.0f, 0.01f);
	}

	/**
	 * `retaliation_penetration`, read with the attacker's penetration by `UCataclysmVitalAttributeSet` for a blow
	 * stamped as retaliation. The War vow options' second slice, V2b, 2026-11-25: Blood Oath. Two retaliators, each
	 * with retaliation at 20, each pay once for a blow of 500 struck by an attacker holding 50 resistance to all
	 * damage. Only the second holds 25 of the stat. Its payment loses less to the resistance.
	 *
	 * A RELATIVE CHECK, NOT A FIGURE: the payment carries no damage type, so it meets the resistance to all damage, and
	 * the figure it lands at is that step's arithmetic, which its own tests hold. What this holds is that the stat is
	 * read.
	 */
	void ProbeRetaliationPenetration(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Attacker(World, /*AttackDamage=*/0.0f);
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		Attacker.AbilitySystem->SetNumericAttributeBase(
			UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 50.0f);
		Plain.AbilitySystem->SetNumericAttributeBase(Combat::GetRetaliationAttribute(), 20.0f);
		Holding.AbilitySystem->SetNumericAttributeBase(Combat::GetRetaliationAttribute(), 20.0f);
		GrantFlats(Holding.Actor, {{FName(UCataclysmRetaliation::PenetrationStat), 25.0f}});

		const float Resisted =
			UCataclysmRetaliation::Pay(Plain.AbilitySystem, Plain.Actor, Attacker.Actor, /*DamageTaken=*/500.0f);
		const float Penetrating =
			UCataclysmRetaliation::Pay(Holding.AbilitySystem, Holding.Actor, Attacker.Actor, /*DamageTaken=*/500.0f);
		Test.TestTrue(*FString::Printf(TEXT("control: with none of the stat the resistance takes a share of the 100 "
											"sent: %.2f reached health"), Resisted),
					  Resisted > 0.0f && Resisted < 99.0f);
		Test.TestTrue(*FString::Printf(TEXT("and with retaliation_penetration at 25 more reaches health, %.2f against "
											"%.2f, so the resistance step really reads it"), Penetrating, Resisted),
					  Penetrating > Resisted + 1.0f);
	}

	/**
	 * `blocked_damage_added_to_next_retaliation`, read by `UCataclysmAbilitySystemComponent::
	 * NoteBlockedDamageForRetaliation` when a block is noted, and spent by `UCataclysmRetaliation::Pay`. The War vow
	 * options' second slice, V2b, 2026-11-25: Spiteful Guard. Two retaliators, each with retaliation at 20, each block
	 * 80 of a blow and then pay once for a blow of 500 struck by an attacker with no defences. Only the second holds
	 * the flag: its payment is 180 and its next 100, and the first's is 100.
	 */
	void ProbeBlockedDamageAddedToNextRetaliation(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Attacker(World, /*AttackDamage=*/0.0f);
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		Plain.AbilitySystem->SetNumericAttributeBase(Combat::GetRetaliationAttribute(), 20.0f);
		Holding.AbilitySystem->SetNumericAttributeBase(Combat::GetRetaliationAttribute(), 20.0f);
		GrantFlats(Holding.Actor, {{FName(UCataclysmRetaliation::BlockedDamageAddedStat), 1.0f}});
		Plain.AbilitySystem->NoteBlocked(Attacker.Actor, /*DamageBlocked=*/80.0f);
		Holding.AbilitySystem->NoteBlocked(Attacker.Actor, /*DamageBlocked=*/80.0f);

		Test.TestEqual(TEXT("control: with no flag the payment is the 100 the stat sends"),
					   UCataclysmRetaliation::Pay(Plain.AbilitySystem, Plain.Actor, Attacker.Actor, 500.0f),
					   100.0f, 0.01f);
		Test.TestEqual(TEXT("and with blocked_damage_added_to_next_retaliation at 1 the 80 blocked is added, so "
							"NoteBlockedDamageForRetaliation really reads it"),
					   UCataclysmRetaliation::Pay(Holding.AbilitySystem, Holding.Actor, Attacker.Actor, 500.0f),
					   180.0f, 0.01f);
		Test.TestEqual(TEXT("and the store is spent: the next payment is 100"),
					   UCataclysmRetaliation::Pay(Holding.AbilitySystem, Holding.Actor, Attacker.Actor, 500.0f),
					   100.0f, 0.01f);
	}

	/**
	 * `retaliation_for_big_hits`, read by `UCataclysmRetaliation::AmountFor` while the defender pays for a big hit. The
	 * War vow options' third slice, V3a, 2026-11-25: Absorb and Return, "added to the share". Two retaliators, each
	 * with retaliation at 20, each pay for a blow of 500 struck by an attacker with no defences, said to be a big hit.
	 * Only the second holds 3 of the stat: its payment is 115 and the first's 100. THE CONTROL: the second's payment
	 * for a blow that is not big is 100.
	 */
	void ProbeRetaliationForBigHits(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Attacker(World, /*AttackDamage=*/0.0f);
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		Plain.AbilitySystem->SetNumericAttributeBase(Combat::GetRetaliationAttribute(), 20.0f);
		Holding.AbilitySystem->SetNumericAttributeBase(Combat::GetRetaliationAttribute(), 20.0f);
		GrantFlats(Holding.Actor, {{FName(UCataclysmRetaliation::BigHitShareStat), 3.0f}});

		Test.TestEqual(TEXT("control: a payment for a blow that is not big is the 100 the stat sends"),
					   UCataclysmRetaliation::Pay(Holding.AbilitySystem, Holding.Actor, Attacker.Actor, 500.0f),
					   100.0f, 0.01f);
		Plain.AbilitySystem->SetPayingForABigHit(true);
		Holding.AbilitySystem->SetPayingForABigHit(true);
		Test.TestEqual(TEXT("control: with none of the stat a big hit's payment is 100"),
					   UCataclysmRetaliation::Pay(Plain.AbilitySystem, Plain.Actor, Attacker.Actor, 500.0f),
					   100.0f, 0.01f);
		Test.TestEqual(TEXT("and with retaliation_for_big_hits at 3 it is 115, so AmountFor really reads it"),
					   UCataclysmRetaliation::Pay(Holding.AbilitySystem, Holding.Actor, Attacker.Actor, 500.0f),
					   115.0f, 0.01f);
	}

	/**
	 * `leech_overheal_absorb_percent_of_maximum_health`, read by `UCataclysmAbilitySystemComponent::NoteLeechHealed`
	 * at each leech payment of health. The War vow options' third slice, V3a, 2026-11-25: Eternal Hunger. Two
	 * characters at full health, 1,000, each take a leech payment of 300 through the top-up. Only the second holds a
	 * cap of 100: its absorb holds the 300, and the first's nothing. A further payment of 900 fills it to its cap of
	 * 1,000 and no more.
	 */
	void ProbeLeechOverhealAbsorbCap(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Held(World, FVector(0, 100 * M, 0));
		GrantFlats(Held.Actor, {{FName(UCataclysmAbilitySystemComponent::LeechOverhealAbsorbCapStat), 100.0f}});
		FGameplayTagContainer Leeching;
		Leeching.AddTag(UCataclysmFervour::LeechTag());
		for (FScopedSwinger* Healed : {&Plain, &Held})
		{
			Healed->Set(Vital::GetMaxHealthAttribute(), 1000.0f);
			Healed->Set(Vital::GetHealthAttribute(), 1000.0f);
			UCataclysmRegeneration::TopUp(*Healed->AbilitySystem, Vital::GetHealthAttribute(),
										  Vital::GetMaxHealthAttribute(), 300.0f, Leeching);
		}

		Test.TestEqual(TEXT("a character without leech_overheal_absorb_percent_of_maximum_health holds no absorb after "
							"a leech payment at full health"),
					   Plain.AbilitySystem->TemporaryAbsorbHeld(), 0.0f);
		Test.TestEqual(TEXT("and one carrying it holds the 300, so NoteLeechHealed really reads it"),
					   Held.AbilitySystem->LeechAbsorbHeld(), 300.0f, 0.01f);
		UCataclysmRegeneration::TopUp(*Held.AbilitySystem, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
									  900.0f, Leeching);
		Test.TestEqual(TEXT("and a further 900 fills it to the cap of 1,000 and no more"),
					   Held.AbilitySystem->LeechAbsorbHeld(), 1000.0f, 0.01f);
	}

	/**
	 * `leech_overheal_absorb_decay_percent_per_second`, read by `UCataclysmAbilitySystemComponent::DecayLeechAbsorb`.
	 * The War vow options' third slice, V3a, 2026-11-25: Eternal Hunger. Two characters at full health, 1,000, each
	 * holding a cap of 100, each take a leech payment of 500 and then decay for 1 second two seconds later. Only the
	 * second holds the decay at 1: it loses 10, and the first nothing.
	 */
	void ProbeLeechOverhealAbsorbDecay(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Held(World, FVector(0, 100 * M, 0));
		GrantFlats(Plain.Actor, {{FName(UCataclysmAbilitySystemComponent::LeechOverhealAbsorbCapStat), 100.0f}});
		GrantFlats(Held.Actor, {{FName(UCataclysmAbilitySystemComponent::LeechOverhealAbsorbCapStat), 100.0f},
								{FName(UCataclysmAbilitySystemComponent::LeechOverhealAbsorbDecayStat), 1.0f}});
		FGameplayTagContainer Leeching;
		Leeching.AddTag(UCataclysmFervour::LeechTag());
		for (FScopedSwinger* Healed : {&Plain, &Held})
		{
			Healed->Set(Vital::GetMaxHealthAttribute(), 1000.0f);
			Healed->Set(Vital::GetHealthAttribute(), 1000.0f);
			UCataclysmRegeneration::TopUp(*Healed->AbilitySystem, Vital::GetHealthAttribute(),
										  Vital::GetMaxHealthAttribute(), 500.0f, Leeching);
		}
		World->TimeSeconds += 2.0f;
		Plain.AbilitySystem->DecayLeechAbsorb(1.0f);
		Held.AbilitySystem->DecayLeechAbsorb(1.0f);

		Test.TestEqual(TEXT("a character without leech_overheal_absorb_decay_percent_per_second keeps its 500"),
					   Plain.AbilitySystem->LeechAbsorbHeld(), 500.0f, 0.01f);
		Test.TestEqual(TEXT("and one carrying it at 1 loses 10 in a second, so DecayLeechAbsorb really reads it"),
					   Held.AbilitySystem->LeechAbsorbHeld(), 490.0f, 0.01f);
	}

	/**
	 * `lethal_hit_survived_above_health`, read by `UCataclysmVitalAttributeSet` at a lethal blow that is not a tick. The
	 * War vow options' third slice, second half, V3b, 2026-11-25: Colossus Eternal's save. Two defenders at 600 of 1,000
	 * health each take a blow of 5,000. Only the second holds the stat at 50: it is left at 1, and the first at nothing.
	 */
	void ProbeLethalHitSurvivedAboveHealth(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Attacker(World, /*AttackDamage=*/0.0f);
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlats(Holding.Actor,
				   {{FName(UCataclysmAbilitySystemComponent::LethalHitSurvivedAboveHealthStat), 50.0f}});
		for (FScopedFighter* Defender : {&Plain, &Holding})
		{
			Defender->AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 1000.0f);
			Defender->AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 600.0f);
			UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Defender->Actor, 5000.0f);
		}

		Test.TestEqual(TEXT("a defender without lethal_hit_survived_above_health is left at nothing"), Plain.Health(),
					   0.0f, 0.01f);
		Test.TestEqual(TEXT("and one holding it at 50, above half health, is left at 1, so the save really reads it"),
					   Holding.Health(), 1.0f, 0.01f);
	}

	/**
	 * `max_health_increases_count_twice`, read by `UCataclysmPlayerClassStats::ApplyTo` while it works out
	 * `max_health`. The War vow options' third slice, second half, V3b, 2026-11-25: Colossus Eternal. Two characters on
	 * the shared Default line at level 1, each with one 50% increase to maximum health. Only the second holds the flag:
	 * the list its maximum is worked out from carries one more increase for every increase the first's carries, and its
	 * maximum is higher.
	 */
	void ProbeMaxHealthIncreasesCountTwice(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		FCataclysmStatModifier Increase;
		Increase.Bucket = ECataclysmStatBucket::Increased;
		Increase.Source = ECataclysmModifierSource::PassiveKeystone;
		Increase.Value = 50.0f;
		FCataclysmStatModifier Flag;
		Flag.Bucket = ECataclysmStatBucket::Flat;
		Flag.Source = ECataclysmModifierSource::PassiveKeystone;
		Flag.Value = 1.0f;
		TMap<FName, TArray<FCataclysmStatModifier>> Once;
		Once.Add(FName(TEXT("max_health")), {Increase});
		TMap<FName, TArray<FCataclysmStatModifier>> Twice = Once;
		Twice.Add(FName(UCataclysmAbilitySystemComponent::MaxHealthIncreasesCountTwiceStat), {Flag});
		UCataclysmPlayerClassStats::ApplyTo(Plain.AbilitySystem, UCataclysmPlayerClassStats::LoadTable(),
											TEXT("Default"), /*Level=*/1, &Once);
		UCataclysmPlayerClassStats::ApplyTo(Holding.AbilitySystem, UCataclysmPlayerClassStats::LoadTable(),
											TEXT("Default"), /*Level=*/1, &Twice);

		const auto Increases = [](const UCataclysmAbilitySystemComponent* System)
		{
			int32 Count = 0;
			if (const FCataclysmStatInputs* Inputs = System->GetStatInputs(FName(TEXT("max_health"))))
			{
				for (const FCataclysmStatModifier& Each : Inputs->Modifiers)
				{
					Count += Each.Bucket == ECataclysmStatBucket::Increased ? 1 : 0;
				}
			}
			return Count;
		};
		const int32 PlainIncreases = Increases(Plain.AbilitySystem);
		Test.TestTrue(*FString::Printf(TEXT("set-up: the first character's maximum health carries %d increase(s), at "
											"least the one handed over"), PlainIncreases),
					  PlainIncreases >= 1);
		Test.TestEqual(TEXT("and one holding max_health_increases_count_twice carries twice as many, so ApplyTo really "
							"reads it"),
					   Increases(Holding.AbilitySystem), 2 * PlainIncreases);
		Test.TestTrue(*FString::Printf(TEXT("and its maximum is higher: %.1f against %.1f"),
									   Holding.AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute()),
									   Plain.AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute())),
					  Holding.AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute())
						  > Plain.AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute()) + 1.0f);
	}

	/**
	 * `eldest_gadget_casts_every_skill`, read by `ACataclysmMinion::EldestGadgetCastsEverySkillFor`, which the player
	 * character asks at each skill use. The War vow options' fourth slice, second half, V4b, 2026-11-25: Magnum Opus. Two
	 * characters; only the second holds the flag, and only it is answered yes.
	 */
	void ProbeEldestGadgetCastsEverySkill(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlats(Holding.Actor, {{FName(ACataclysmMinion::EldestGadgetCastsEverySkillStat), 1.0f}});
		Test.TestFalse(TEXT("a character without eldest_gadget_casts_every_skill is answered no"),
					   ACataclysmMinion::EldestGadgetCastsEverySkillFor(Plain.Actor));
		Test.TestTrue(TEXT("and one holding it yes, so EldestGadgetCastsEverySkillFor really reads it"),
					  ACataclysmMinion::EldestGadgetCastsEverySkillFor(Holding.Actor));
	}

	/**
	 * Creeping Mines's `trap_creep_metres_per_second` and `trap_creep_reach_metres`, read by
	 * `ACataclysmMinion::TrapCreepCmPerSecondFor` and `TrapCreepReachCmFor`, which a trap's step asks. The War vow
	 * options' fifth slice, first half, V5a, 2026-11-25. Two characters; only the second holds 3 and 10, and only it is
	 * answered 300 and 1,000 centimetres.
	 */
	void ProbeTrapCreepFigures(FAutomationTestBase& Test, bool bSpeed)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlats(Holding.Actor, {{FName(ACataclysmMinion::TrapCreepMetresPerSecondStat), 3.0f},
								   {FName(ACataclysmMinion::TrapCreepReachMetresStat), 10.0f}});
		const auto Read = [bSpeed](const AActor* Who)
		{
			return bSpeed ? ACataclysmMinion::TrapCreepCmPerSecondFor(Who) : ACataclysmMinion::TrapCreepReachCmFor(Who);
		};
		Test.TestEqual(TEXT("a character without the stat is answered nought"), Read(Plain.Actor), 0.0f);
		Test.TestEqual(TEXT("and one holding it its figure in centimetres, so the trap's step really reads it"),
					   Read(Holding.Actor), bSpeed ? 300.0f : 1000.0f, 0.01f);
	}

	void ProbeTrapCreepSpeed(FAutomationTestBase& Test) { ProbeTrapCreepFigures(Test, /*bSpeed=*/true); }
	void ProbeTrapCreepReach(FAutomationTestBase& Test) { ProbeTrapCreepFigures(Test, /*bSpeed=*/false); }

	/**
	 * Cat's Cradle's `device_wire_reach_metres`, `device_wire_pin_seconds` and `device_wire_repin_seconds`, read by
	 * `ACataclysmMinion::DeviceWireReachCmFor`, `DeviceWirePinSecondsFor` and `DeviceWireRepinSecondsFor`, which the
	 * player's step asks. The War vow options' fifth slice, second half, second part, V5b2, 2026-11-25. Two characters;
	 * only the second holds 10, 1 and 4, and only it is answered 1,000 centimetres, 1 second and 4 seconds.
	 */
	void ProbeDeviceWireFigures(FAutomationTestBase& Test, int32 Which)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlats(Holding.Actor, {{FName(ACataclysmMinion::DeviceWireReachMetresStat), 10.0f},
								   {FName(ACataclysmMinion::DeviceWirePinSecondsStat), 1.0f},
								   {FName(ACataclysmMinion::DeviceWireRepinSecondsStat), 4.0f}});
		const auto Read = [Which](const AActor* Who)
		{
			return Which == 0 ? ACataclysmMinion::DeviceWireReachCmFor(Who)
				 : Which == 1 ? ACataclysmMinion::DeviceWirePinSecondsFor(Who)
							  : ACataclysmMinion::DeviceWireRepinSecondsFor(Who);
		};
		Test.TestEqual(TEXT("a character without the stat is answered nought"), Read(Plain.Actor), 0.0f);
		Test.TestEqual(TEXT("and one holding it its figure, so the player's step really reads it"), Read(Holding.Actor),
					   Which == 0 ? 1000.0f : Which == 1 ? 1.0f : 4.0f, 0.01f);
	}

	void ProbeDeviceWireReach(FAutomationTestBase& Test) { ProbeDeviceWireFigures(Test, 0); }
	void ProbeDeviceWirePin(FAutomationTestBase& Test) { ProbeDeviceWireFigures(Test, 1); }
	void ProbeDeviceWireRepin(FAutomationTestBase& Test) { ProbeDeviceWireFigures(Test, 2); }

	/**
	 * Walking Arsenal's `gadget_follow_within_metres`, read by `ACataclysmMinion::GadgetFollowWithinCmFor`, which a
	 * gadget's step asks. The War vow options' fifth slice, second half, third part, V5b3, 2026-11-25. Two characters;
	 * only the second holds 8, and only it is answered 800 centimetres.
	 */
	/**
	 * Bolted Together's `gadget_bolt_reach_metres` and `bolted_more_percent_per_gadget`, read by
	 * `ACataclysmMinion::GadgetBoltReachCmFor` and `BoltedMorePercentPerGadgetFor`. The War vow options' last slice, V5c,
	 * 2026-11-25. Two characters; only the second holds 4 and 10, and only it is answered 400 centimetres and 10.
	 */
	void ProbeBoltedFigures(FAutomationTestBase& Test, bool bReach)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlats(Holding.Actor, {{FName(ACataclysmMinion::GadgetBoltReachMetresStat), 4.0f},
								   {FName(ACataclysmMinion::BoltedMorePercentPerGadgetStat), 10.0f}});
		const auto Read = [bReach](const AActor* Who)
		{
			return bReach ? ACataclysmMinion::GadgetBoltReachCmFor(Who)
						  : ACataclysmMinion::BoltedMorePercentPerGadgetFor(Who);
		};
		Test.TestEqual(TEXT("a character without the stat is answered nought"), Read(Plain.Actor), 0.0f);
		Test.TestEqual(TEXT("and one holding it its figure, so a gadget really reads it"), Read(Holding.Actor),
					   bReach ? 400.0f : 10.0f, 0.01f);
	}

	void ProbeBoltReach(FAutomationTestBase& Test) { ProbeBoltedFigures(Test, /*bReach=*/true); }
	void ProbeBoltedMore(FAutomationTestBase& Test) { ProbeBoltedFigures(Test, /*bReach=*/false); }

	void ProbeGadgetFollowWithin(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlats(Holding.Actor, {{FName(ACataclysmMinion::GadgetFollowWithinMetresStat), 8.0f}});
		Test.TestEqual(TEXT("a character without the stat is answered nought"),
					   ACataclysmMinion::GadgetFollowWithinCmFor(Plain.Actor), 0.0f);
		Test.TestEqual(TEXT("and one holding it 800 centimetres, so a gadget's step really reads it"),
					   ACataclysmMinion::GadgetFollowWithinCmFor(Holding.Actor), 800.0f, 0.01f);
	}

	/**
	 * Lightning Rod's `blow_to_device_chance_per_device`, read by `UCataclysmAbilitySystemComponent::
	 * BlowToDeviceChanceFor`. V5a, 2026-11-25. A character holding 3 is answered 12 with four devices and the cap of 30
	 * with twenty; one without it is answered nought.
	 */
	void ProbeBlowToDeviceChance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlats(Holding.Actor,
				   {{FName(UCataclysmAbilitySystemComponent::BlowToDeviceChancePerDeviceStat), 3.0f}});
		Test.TestEqual(TEXT("a character without the stat has no chance with four devices"),
					   UCataclysmAbilitySystemComponent::BlowToDeviceChanceFor(Plain.Actor, 4), 0.0f);
		Test.TestEqual(TEXT("and one holding 3 has 12 with four, so BlowToDeviceChanceFor really reads it"),
					   UCataclysmAbilitySystemComponent::BlowToDeviceChanceFor(Holding.Actor, 4), 12.0f, 0.01f);
		Test.TestEqual(TEXT("and 30 with twenty, the cap"),
					   UCataclysmAbilitySystemComponent::BlowToDeviceChanceFor(Holding.Actor, 20), 30.0f, 0.01f);
	}

	/**
	 * `enemies_immune_to_you_after_seconds`, read by `UCataclysmAbilitySystemComponent::IsImmuneToDamageOf` where a
	 * blow is resolved. Ruled 2026-10-12, for "Enemies that have been alive for more than 15 seconds become immune
	 * to your damage until you disengage for 3 seconds". Two attackers each strike the same enemy once and then stay
	 * in combat for 16 seconds, a second at a time. Only the second holds the stat, at a flat 15. The first
	 * attacker's next blow reaches health; the second's deals nothing.
	 *
	 * NO ROLL IS MADE: the enemy has no evasion and no block chance, and the blows are sent as direct damage.
	 *
	 * STANDING: nowhere. All three are bare actors with no root component, as `HealthAfterBlows` above makes them,
	 * so none has a body to overlap another.
	 *
	 * WHAT THIS DOES NOT REACH. The kinds of damage, a boss, a minion, the lapse of combat and the text on screen:
	 * `Cataclysm.ImmuneAfterFifteenSeconds.` in `CataclysmSkillTemplateTests.cpp` holds those.
	 */
	void ProbeEnemiesImmuneAfterSeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Enemy(World, /*AttackDamage=*/0.0f);
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlats(Holding.Actor,
				   {{FName(UCataclysmAbilitySystemComponent::EnemiesImmuneAfterSecondsStat), 15.0f}});

		UCataclysmSkillEffects::ApplyDirectDamage(Plain.Actor, Enemy.Actor, 1.0f);
		UCataclysmSkillEffects::ApplyDirectDamage(Holding.Actor, Enemy.Actor, 1.0f);

		// BOTH STAY IN COMBAT FOR 16 SECONDS, a second at a time, one second past the stat's 15, because a combat lapses 3 seconds after its
		// last event and a lapsed combat makes nothing immune.
		for (int32 Second = 0; Second < 16; ++Second)
		{
			World->TimeSeconds += 1.0f;
			Plain.AbilitySystem->NoteHitDealt();
			Holding.AbilitySystem->NoteHitDealt();
		}

		FCataclysmDamageResult FromPlain;
		UCataclysmSkillEffects::ApplyDirectDamage(Plain.Actor, Enemy.Actor, 100.0f, FCataclysmHitDelivery(),
												  &FromPlain);
		Test.TestTrue(*FString::Printf(TEXT("control: 16 seconds after its first hit, a blow from the attacker with "
											"no such stat reaches health: %.2f did"), FromPlain.DealtToHealth),
					  FromPlain.DealtToHealth > 0.0f);

		FCataclysmDamageResult FromHolding;
		UCataclysmSkillEffects::ApplyDirectDamage(Holding.Actor, Enemy.Actor, 100.0f, FCataclysmHitDelivery(),
												  &FromHolding);
		Test.TestEqual(TEXT("and with enemies_immune_to_you_after_seconds at 15 the same blow deals nothing, so "
							"IsImmuneToDamageOf really reads it"),
					   FromHolding.DealtToHealth, 0.0f, 0.001f);
	}

	/**
	 * `projectile_count`, read by `UCataclysmProjectileSkill::ExtraProjectilesWithRows` where the skill fires. Ruled
	 * 2026-10-12, for "Skills get +1-4 to projectile count".
	 *
	 * ONE CHARACTER at the origin holding the projectile skill `ProjectileSkillOn` gives, which states a speed and
	 * throws once. Asked with nothing granted, nothing is added and one use is one projectile. Granted 2 flat, 2 are
	 * added and one use is three. Nothing is fired: `Cataclysm.ProjectileCount.` in
	 * `CataclysmProjectileRangeTests.cpp` fires them.
	 */
	void ProbeProjectileCount(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Holder(World, FVector::ZeroVector);
		const UCataclysmProjectileSkill* Skill = ProjectileSkillOn(Holder);
		if (!Test.TestNotNull(TEXT("a projectile skill"), Skill))
		{
			return;
		}
		Test.TestEqual(TEXT("nothing granted: no projectile is added"), Skill->ExtraProjectilesWithRows(), 0);
		Test.TestEqual(TEXT("nothing granted: one use is one projectile"), Skill->ProjectilesOfOneUse(), 1);
		GrantFlat(Holder.Actor, UCataclysmProjectileSkill::ProjectileCountStat, 2.0f);
		Test.TestEqual(TEXT("projectile_count is read: 2 granted adds 2"), Skill->ExtraProjectilesWithRows(), 2);
		Test.TestEqual(TEXT("and one use is three projectiles"), Skill->ProjectilesOfOneUse(), 3);
	}

	/**
	 * The health one blow of 100 takes at once from a fighter holding these flat stats. A helper of the two probes
	 * below. NO ROLL IS MADE: the fighter has no evasion and no block chance, and the blow is sent as direct damage
	 * that cannot critically strike.
	 *
	 * STANDING: nowhere. Both are bare actors with no root component, as `HealthAfterBlows` above makes them.
	 */
	float HealthABlowTakesAtOnceFrom(UWorld* World, const TMap<FName, float>& Stats)
	{
		FScopedFighter Attacker(World, /*AttackDamage=*/0.0f);
		FScopedFighter Taker(World, /*AttackDamage=*/0.0f);
		GrantFlats(Taker.Actor, Stats);

		FCataclysmHitDelivery NoCrit;
		NoCrit.bCannotCriticallyStrike = true;
		const float Before = Taker.Health();
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Taker.Actor, 100.0f, NoCrit);
		return Before - Taker.Health();
	}

	/**
	 * `damage_taken_delayed_percent`, read by `UCataclysmDelayedDamage::DelayShare`, which
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` calls where a blow's damage reaches health. Ruled
	 * 2026-10-12, for "25%-50% of damage taken is dealt over 4-8 seconds". Two fighters, both holding the seconds at
	 * 8; only the second holds the share, at 50. The same blow takes health from the first and less from the second.
	 *
	 * WHAT THIS DOES NOT REACH. How much is held, the drain, what clears it and the text:
	 * `Cataclysm.DelayedDamage.` in `CataclysmDelayedDamageTests.cpp` holds those.
	 */
	void ProbeDamageTakenDelayedPercent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FName Share(UCataclysmDelayedDamage::SharePercentStat);
		const FName Seconds(UCataclysmDelayedDamage::SecondsStat);
		const float Without = HealthABlowTakesAtOnceFrom(World, {{Seconds, 8.0f}});
		Test.TestTrue(*FString::Printf(TEXT("control: a blow takes health at once from a fighter holding the seconds "
											"and no share: %.2f"), Without), Without > 0.0f);
		const float With = HealthABlowTakesAtOnceFrom(World, {{Seconds, 8.0f}, {Share, 50.0f}});
		Test.TestEqual(TEXT("and half as much from one also holding damage_taken_delayed_percent at 50, so DelayShare "
							"really reads it"), With, Without * 0.5f, 0.01f);
	}

	/**
	 * `damage_taken_delayed_seconds`, read in the same function. The mirror of the probe above: both fighters hold
	 * the share at 50 and only the second holds the seconds, at 8.
	 */
	void ProbeDamageTakenDelayedSeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FName Share(UCataclysmDelayedDamage::SharePercentStat);
		const FName Seconds(UCataclysmDelayedDamage::SecondsStat);
		const float Without = HealthABlowTakesAtOnceFrom(World, {{Share, 50.0f}});
		Test.TestTrue(*FString::Printf(TEXT("control: a blow takes health at once from a fighter holding the share and "
											"no seconds: %.2f"), Without), Without > 0.0f);
		const float With = HealthABlowTakesAtOnceFrom(World, {{Share, 50.0f}, {Seconds, 8.0f}});
		Test.TestEqual(TEXT("and half as much from one also holding damage_taken_delayed_seconds at 8, so DelayShare "
							"really reads it"), With, Without * 0.5f, 0.01f);
	}

	/**
	 * `aura_effect`, read by `UCataclysmAuraSkill::MoreEffective`. Ruled 2026-10-13, for "Your auras are 20%-50%
	 * more effective". A figure of 100 handed to that function on an aura a plain character holds comes back 100;
	 * with the holder granted 50% on the stat it comes back 150.
	 *
	 * THE FUNCTION IS OBSERVED AND NOT A PULSE. The aura is granted and never switched on.
	 * `Cataclysm.AuraEffect.` in `CataclysmSkillTemplateTests.cpp` reads the five figures the function multiplies.
	 */
	void ProbeAuraEffect(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Holder(World, /*AttackDamage=*/0.0f);
		const FGameplayAbilitySpecHandle Handle = Holder.AbilitySystem->GiveAbilityInSlot(
			UCataclysmAuraSkill::StaticClass(), ECataclysmAbilitySlot::Aura, /*Level=*/1, Holder.Actor);
		FGameplayAbilitySpec* Spec = Holder.AbilitySystem->FindAbilitySpecFromHandle(Handle);
		const UCataclysmAuraSkill* Aura = Spec ? Cast<UCataclysmAuraSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Test.TestNotNull(TEXT("an aura"), Aura))
		{
			return;
		}

		Test.TestEqual(TEXT("control: nothing granted, a figure of 100 comes back 100"),
					   Aura->MoreEffective(100.0f), 100.0f, 0.01f);
		GrantIncrease(Holder, UCataclysmAuraSkill::AuraEffectStat, 50.0f);
		Test.TestEqual(TEXT("and with aura_effect granted at 50 it comes back 150, so MoreEffective really reads it"),
					   Aura->MoreEffective(100.0f), 150.0f, 0.01f);
	}

	/**
	 * `burn_passes_on_death_count`, read by `UCataclysmAuraSkill::BurnPassesOnDeathCount` with the aura's tags, which
	 * `OnSomeoneDied` asks when a burning enemy dies inside the aura. Conflagration's row, DEM-ALL-A-1. With nothing
	 * granted the count is 1, the hold at 1 on a stat that reads nought; granted 3 it is 3.
	 *
	 * THE FUNCTION IS OBSERVED AND NOT A DEATH. The aura is granted and never switched on. What the count does to a
	 * death is `Cataclysm.AuraBurnPass.` in `CataclysmSkillTemplateTests.cpp`.
	 */
	void ProbeBurnPassesOnDeathCount(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Holder(World, /*AttackDamage=*/0.0f);
		const FGameplayAbilitySpecHandle Handle = Holder.AbilitySystem->GiveAbilityInSlot(
			UCataclysmAuraSkill::StaticClass(), ECataclysmAbilitySlot::Aura, /*Level=*/1, Holder.Actor);
		FGameplayAbilitySpec* Spec = Holder.AbilitySystem->FindAbilitySpecFromHandle(Handle);
		const UCataclysmAuraSkill* Aura = Spec ? Cast<UCataclysmAuraSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Test.TestNotNull(TEXT("an aura"), Aura))
		{
			return;
		}

		Test.TestEqual(TEXT("control: nothing granted, the burn passes to 1 enemy"), Aura->BurnPassesOnDeathCount(), 1);
		GrantFlat(Holder.Actor, UCataclysmAuraSkill::BurnPassesOnDeathCountStat, 3.0f);
		Test.TestEqual(TEXT("burn_passes_on_death_count is read: 3 granted gives 3, the total"),
					   Aura->BurnPassesOnDeathCount(), 3);
	}

	/**
	 * `rack_throws_added_by_kills`, read by `UCataclysmProjectileSkill::RackThrowsAddedByKillsCap` with the skill's tags,
	 * which `BeginEmptyingTheRack` asks as a rack starts. None Spared's row, DTH-XB-U-1. With nothing granted the cap is
	 * 0; granted 6.5 it is 6, floored.
	 *
	 * THE FUNCTION IS OBSERVED AND NOT A RACK. The skill is granted and never used. What the cap does to a rack is
	 * `Cataclysm.RackKillThrows.` in `CataclysmSkillTemplateTests.cpp`.
	 */
	void ProbeRackThrowsAddedByKills(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Holder(World, /*AttackDamage=*/0.0f);
		const FGameplayAbilitySpecHandle Handle = Holder.AbilitySystem->GiveAbilityInSlot(
			UCataclysmProjectileSkill::StaticClass(), ECataclysmAbilitySlot::Ultimate, /*Level=*/1, Holder.Actor);
		FGameplayAbilitySpec* Spec = Holder.AbilitySystem->FindAbilitySpecFromHandle(Handle);
		const UCataclysmProjectileSkill* Rack = Spec ? Cast<UCataclysmProjectileSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Test.TestNotNull(TEXT("a projectile skill"), Rack))
		{
			return;
		}

		Test.TestEqual(TEXT("control: nothing granted, kills add no throws"), Rack->RackThrowsAddedByKillsCap(), 0);
		GrantFlat(Holder.Actor, UCataclysmProjectileSkill::RackThrowsAddedByKillsStat, 6.5f);
		Test.TestEqual(TEXT("rack_throws_added_by_kills is read: 6.5 granted gives a cap of 6, floored"),
					   Rack->RackThrowsAddedByKillsCap(), 6);
	}

	/**
	 * `buff_potency`, read by `UCataclysmSelfBuffSkill::MorePotent`. Ruled 2026-10-13, for "Buff effects you apply
	 * are 20%-40% more potent". A figure of 100 handed to that function for a plain character comes back 100; with
	 * the character granted 50% on the stat it comes back 150.
	 *
	 * THE FUNCTION IS OBSERVED AND NOT A SKILL. `Cataclysm.BuffPotency.` is where a self buff and an aura hand it
	 * their figures.
	 */
	void ProbeBuffPotency(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Caster(World, /*AttackDamage=*/0.0f);
		Test.TestEqual(TEXT("control: nothing granted, a figure of 100 comes back 100"),
					   UCataclysmSelfBuffSkill::MorePotent(Caster.Actor, FGameplayTagContainer(), 100.0f), 100.0f,
					   0.01f);
		GrantIncrease(Caster, UCataclysmSelfBuffSkill::BuffPotencyStat, 50.0f);
		Test.TestEqual(TEXT("and with buff_potency granted at 50 it comes back 150, so MorePotent really reads it"),
					   UCataclysmSelfBuffSkill::MorePotent(Caster.Actor, FGameplayTagContainer(), 100.0f), 150.0f,
					   0.01f);
	}

	/**
	 * `debuffed_enemies_deal_less_percent`, read by `UCataclysmDebuffs::NoteLaid` where a debuff is put on another
	 * character. Ruled 2026-10-13: "Applying a debuff to an enemy reduces their damage output by 10%-20%". Two
	 * appliers, the second holding the stat at a flat 20, each lay Cripple on a carrier of its own for 5 seconds
	 * through `ApplyTagForDuration`. Read as what each carrier's attacks are worth, `WeaponDamageOf`, as a share
	 * of what they were worth before: the whole for the plain applier's carrier and four fifths for the other's.
	 *
	 * STANDING: the plain applier at the origin and its carrier 3 m along X; the holder 100 m along Y and its
	 * carrier 3 m along X from it.
	 */
	void ProbeDebuffedEnemiesDealLessPercent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger PlainsCarrier(World, FVector(3 * M, 0, 0));
		FScopedSwinger Holder(World, FVector(0, 100 * M, 0));
		FScopedSwinger HoldersCarrier(World, FVector(3 * M, 100 * M, 0));
		GrantFlat(Holder.Actor, UCataclysmDebuffs::DebuffedEnemiesDealLessPercentStat, 20.0f);

		const float PlainBefore = UCataclysmSkillEffects::WeaponDamageOf(PlainsCarrier.AbilitySystem);
		const float HeldBefore = UCataclysmSkillEffects::WeaponDamageOf(HoldersCarrier.AbilitySystem);
		const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
		if (!Test.TestTrue(TEXT("set-up: both carriers' attacks are worth something, and the vocabulary has Cripple"),
						   PlainBefore > 0.0f && HeldBefore > 0.0f && Cripple.IsValid())
			|| !Test.TestTrue(TEXT("set-up: the plain applier's Cripple lands"),
							  UCataclysmSkillEffects::ApplyTagForDuration(Plain.Actor, PlainsCarrier.Actor, Cripple,
																		  5.0f))
			|| !Test.TestTrue(TEXT("set-up: the holder's Cripple lands"),
							  UCataclysmSkillEffects::ApplyTagForDuration(Holder.Actor, HoldersCarrier.Actor, Cripple,
																		  5.0f)))
		{
			return;
		}

		Test.TestEqual(TEXT("control: crippled by a character with no row, its attacks are worth what they were"),
					   UCataclysmSkillEffects::WeaponDamageOf(PlainsCarrier.AbilitySystem) / PlainBefore, 1.0f,
					   0.0005f);
		Test.TestEqual(TEXT("and crippled by one carrying debuffed_enemies_deal_less_percent at 20 they are worth "
							"four fifths, so NoteLaid really reads it"),
					   UCataclysmSkillEffects::WeaponDamageOf(HoldersCarrier.AbilitySystem) / HeldBefore, 0.8f,
					   0.0005f);
	}

	/**
	 * `immune_to_debuffs_and_applies_none`, read by `UCataclysmDebuffs::HoldsImmuneAndAppliesNone`, which is what
	 * `UCataclysmDebuffs::RefusedByARow` asks where a debuff is put on a character. Ruled 2026-10-13: "You are
	 * immune to debuffs but also cannot apply them". One applier lays Cripple for 5 seconds, through
	 * `ApplyTagForDuration`, on two characters, the second holding the flag at a flat 1: it lands on the plain
	 * one and is refused on the holder.
	 *
	 * STANDING: the applier at the origin, the plain character 3 m along X, and the holder 100 m along Y.
	 */
	void ProbeImmuneToDebuffsAndAppliesNone(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Applier(World, FVector::ZeroVector);
		FScopedSwinger Plain(World, FVector(3 * M, 0, 0));
		FScopedSwinger Holder(World, FVector(0, 100 * M, 0));
		GrantFlat(Holder.Actor, UCataclysmDebuffs::ImmuneAndAppliesNoneStat, 1.0f);

		const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
		if (!Test.TestTrue(TEXT("set-up: the vocabulary has Cripple"), Cripple.IsValid()))
		{
			return;
		}

		Test.TestTrue(TEXT("control: a Cripple lands on a character with no row"),
					  UCataclysmSkillEffects::ApplyTagForDuration(Applier.Actor, Plain.Actor, Cripple, 5.0f)
						  && Plain.AbilitySystem->HasMatchingGameplayTag(Cripple));
		Test.TestFalse(TEXT("and is refused on one carrying immune_to_debuffs_and_applies_none at 1"),
					   UCataclysmSkillEffects::ApplyTagForDuration(Applier.Actor, Holder.Actor, Cripple, 5.0f));
		Test.TestFalse(TEXT("which does not carry it, so HoldsImmuneAndAppliesNone really reads the flag"),
					   Holder.AbilitySystem->HasMatchingGameplayTag(Cripple));
	}

	/**
	 * `dot_explodes_at_expiry_chance`, read in `CataclysmSkillEffects.cpp` where a damage over time effect laid by
	 * `UCataclysmSkillEffects::ApplyDamageOverTime` is removed. Ruled 2026-10-13, for "Your burn effects have a
	 * 20%-40% chance to explode for double their remaining damage when they expire". A Burn of one a tick for four
	 * seconds is run to its end on a fighter. From a plain applier it takes its four ticks. From an applier holding
	 * the stat at 100 it takes those and twice their sum again, at once, when it ends.
	 *
	 * AT 100, SO NO ROLL IS MADE: a chance of 100 is compared and not rolled.
	 *
	 * WHAT THIS DOES NOT REACH. The roll, who else is struck, what ends a Burn without an explosion and what the
	 * explosion's blow is: `Cataclysm.BurnExplodes.` in `CataclysmBurnExplodesTests.cpp` holds those.
	 *
	 * STANDING: nowhere. Both are bare actors with no root component, so the search around the carrier finds
	 * nobody; the carrier is struck by name.
	 */
	void ProbeDotExplodesAtExpiryChance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
		if (!Test.TestTrue(TEXT("set-up: the Burn tag"), Burn.IsValid()))
		{
			return;
		}

		const auto TakenByTheEnd = [World, &Burn](bool bHeld)
		{
			FScopedFighter Applier(World, /*AttackDamage=*/0.0f);
			FScopedFighter Struck(World, /*AttackDamage=*/0.0f);
			if (bHeld)
			{
				GrantFlats(Applier.Actor,
						   {{FName(UCataclysmSkillEffects::DotExplodesAtExpiryChanceStat), 100.0f}});
			}
			const float Before = Struck.Health();
			UCataclysmSkillEffects::ApplyDamageOverTime(Applier.Actor, Struck.Actor, 1.0f, 4.0f, Burn,
														/*bScalesWithInstigator=*/false);
			CataclysmTestWorld::RunClock(World, 5.0f);
			return Before - Struck.Health();
		};

		const float Without = TakenByTheEnd(false);
		Test.TestEqual(TEXT("control: a plain applier's Burn of one a tick for four seconds takes four"), Without,
					   4.0f, 0.01f);
		Test.TestEqual(TEXT("and eight more when the applier holds dot_explodes_at_expiry_chance at 100, so the end "
							"of the effect really reads it"),
					   TakenByTheEnd(true) - Without, 8.0f, 0.01f);
	}

	/**
	 * What the probes of a summoner's gadget stats share. Ruled 2026-10-13. Two summoners, each a real creature on
	 * the players' side, because a gadget takes its summoner's side and a bare actor has none: with no side a
	 * gadget would find its own summoner when it searches for enemies. Each has one Bolt Turret, which reaches
	 * 10 m, and two enemies with no defence that leaves a blow to chance: one 3 m from the turret holding
	 * `NearHealth` and one 6 m from it holding `FarHealth`.
	 *
	 * STANDING: the plain summoner's turret at the origin and the granted one's 100 m along Y; each summoner 50 m
	 * behind its turret along X. Nobody stands nearer than 3 m to anybody.
	 */
	struct FGadgetProbe
	{
		FGadgetProbe(UWorld* World, float NearHealth, float FarHealth)
		{
			const auto Stand = [World](const FVector& Where, ECataclysmTeam Team, float Health)
			{
				ACataclysmEnemyCharacter* Made =
					World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
				UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
				if (Its)
				{
					Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
					Made->SetHealth(TargetHealthPool);
					Made->SetArmour(0.0f);
					Made->SetAttackDamage(0.0f);
					Its->SetNumericAttributeBase(Combat::GetArmorAttribute(), 0.0f);
					Its->SetNumericAttributeBase(Combat::GetEvasionAttribute(), 0.0f);
					Its->SetNumericAttributeBase(Combat::GetBlockChanceAttribute(), 0.0f);
					Its->SetNumericAttributeBase(
						UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
					Its->SetNumericAttributeBase(Vital::GetHealthAttribute(), Health);
				}
				return Made;
			};
			for (int32 Index = 0; Index < 2; ++Index)
			{
				const FVector At(0.0f, Index * 100.0f * M, 0.0f);
				Summoners[Index] = Stand(At + FVector(-50.0f * M, 0.0f, 0.0f), ECataclysmTeam::Players,
										 TargetHealthPool);
				Turrets[Index] = Summoners[Index]
					? ACataclysmMinion::Spawn(Summoners[Index], At, /*Lifetime=*/600.0f, /*bBurns=*/false,
											  TEXT("BoltTurret"))
					: nullptr;
				Near[Index] = Stand(At + FVector(3.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters, NearHealth);
				Far[Index] = Stand(At + FVector(6.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters, FarHealth);
			}
		}

		/** Whether everything was made, and both turrets came from the Bolt Turret row. Reports why not. */
		bool IsWhole(FAutomationTestBase& Test) const
		{
			for (int32 Index = 0; Index < 2; ++Index)
			{
				if (!Summoners[Index] || !Turrets[Index] || !Near[Index] || !Far[Index]
					|| Turrets[Index]->TypeName != FString(TEXT("BoltTurret")) || !Turrets[Index]->IsGadget())
				{
					Test.AddError(TEXT("set-up: two summoners, each with a Bolt Turret and two enemies. If a turret "
									   "is missing, DT_MinionTypes could not supply the BoltTurret row: run "
									   "tools/generate_datatable_assets.py"));
					return false;
				}
			}
			return true;
		}

		static float HealthOf(const AActor* Who)
		{
			const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Who);
			return Its ? Its->GetNumericAttribute(Vital::GetHealthAttribute()) : -1.0f;
		}

		/** Index 0 holds nothing; a probe grants index 1 its stat. */
		static constexpr int32 Plain = 0;
		static constexpr int32 Granted = 1;
		ACataclysmEnemyCharacter* Summoners[2] = {nullptr, nullptr};
		ACataclysmMinion* Turrets[2] = {nullptr, nullptr};
		ACataclysmEnemyCharacter* Near[2] = {nullptr, nullptr};
		ACataclysmEnemyCharacter* Far[2] = {nullptr, nullptr};
	};

	/**
	 * `gadgets_target_most_health`, a flag on a summoner, read by `ACataclysmMinion::MostHealthWithinReach` each
	 * time the shared brain chooses a gadget's target. Ruled 2026-10-13: "Your gadgets prioritize the highest HP
	 * enemy within their range instead of the nearest". The nearer enemy holds 300 and the further 900. The plain
	 * summoner's turret is offered no target by health; the granted one's is offered the further enemy.
	 *
	 * WHAT THIS DOES NOT REACH. The brain's use of the answer, a tie, the Quarry mark, and a trap, an imp and a
	 * monster choosing as before: `Cataclysm.GadgetTargets.` in `CataclysmGadgetBehaviourTests.cpp` holds those.
	 */
	void ProbeGadgetsTargetMostHealth(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FGadgetProbe Probe(World, /*NearHealth=*/300.0f, /*FarHealth=*/900.0f);
		if (!Probe.IsWhole(Test))
		{
			return;
		}
		GrantFlat(Probe.Summoners[FGadgetProbe::Granted], ACataclysmMinion::GadgetsTargetMostHealthStat, 1.0f);

		Test.TestNull(TEXT("control: the turret of a summoner holding no flag is offered no target by health"),
					  Probe.Turrets[FGadgetProbe::Plain]->MostHealthWithinReach());
		Test.TestTrue(TEXT("and the turret of one holding gadgets_target_most_health at 1 is offered the further "
						   "enemy, which holds the most, so MostHealthWithinReach really reads it"),
					  Probe.Turrets[FGadgetProbe::Granted]->MostHealthWithinReach()
						  == Probe.Far[FGadgetProbe::Granted]);
	}

	/**
	 * `gadget_volley_every_seconds`, the seconds between a gadget's volleys, read by
	 * `ACataclysmMinion::VolleyEverySeconds` on the gadget's step, `ACataclysmMinion::GadgetStep`. Ruled
	 * 2026-10-13: "Gadgets fire at all enemies within range simultaneously once every 5-8 seconds". Each turret's
	 * two enemies hold 9,000. The world's clock is moved 5.1 seconds by hand and each turret's step is called
	 * once. The plain summoner's turret fires no volley and its enemies lose nothing; the turret of the one
	 * holding the stat at a flat 5 fires one, and both its enemies lose health.
	 *
	 * WHAT THIS DOES NOT REACH. That every blow is the ordinary one, the enemy beyond reach, the beat of the
	 * clock, two rows, and a trap and an imp firing none: `Cataclysm.GadgetVolley.` in
	 * `CataclysmGadgetBehaviourTests.cpp` holds those.
	 */
	void ProbeGadgetVolleyEverySeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FGadgetProbe Probe(World, /*NearHealth=*/9000.0f, /*FarHealth=*/9000.0f);
		if (!Probe.IsWhole(Test))
		{
			return;
		}
		GrantFlat(Probe.Summoners[FGadgetProbe::Granted], ACataclysmMinion::GadgetVolleyEverySecondsStat, 5.0f);

		World->TimeSeconds += 5.1f;
		ACataclysmMinion::GadgetStep(Probe.Turrets[FGadgetProbe::Plain]);
		ACataclysmMinion::GadgetStep(Probe.Turrets[FGadgetProbe::Granted]);

		Test.TestEqual(TEXT("control: the turret of a summoner holding no row fires no volley in 5.1 seconds"),
					   Probe.Turrets[FGadgetProbe::Plain]->VolleysFired, 0);
		Test.TestEqual(TEXT("control: and its nearer enemy has lost nothing"),
					   FGadgetProbe::HealthOf(Probe.Near[FGadgetProbe::Plain]), 9000.0f, 0.001f);
		Test.TestEqual(TEXT("the turret of one holding gadget_volley_every_seconds at 5 fires one, so "
							"VolleyEverySeconds really reads it"),
					   Probe.Turrets[FGadgetProbe::Granted]->VolleysFired, 1);
		Test.TestTrue(TEXT("and both its enemies lost health to it"),
					  FGadgetProbe::HealthOf(Probe.Near[FGadgetProbe::Granted]) < 8999.0f
						  && FGadgetProbe::HealthOf(Probe.Far[FGadgetProbe::Granted]) < 8999.0f);
	}

	/**
	 * `gadgets_burst_on_kill`, a flag on a summoner, read at the end of `ACataclysmMinion::AttackTarget` when a
	 * blow of the gadget's own has killed. Ruled 2026-10-13: "When a gadget kills an enemy, it fires an additional
	 * burst at the nearest enemy within its range". Each turret's nearer enemy holds 9,000 and its further one 1.
	 * Each turret strikes its further enemy, which dies. The plain summoner's turret fires no burst and its nearer
	 * enemy keeps its health; the turret of the one holding the flag at a flat 1 fires one, and its nearer enemy
	 * loses health.
	 *
	 * WHAT THIS DOES NOT REACH. A chain of kills, a kill by a volley, Conduit, a kill the gadget's hit set off,
	 * and a trap and an imp firing none: `Cataclysm.GadgetBurst.` in `CataclysmGadgetBehaviourTests.cpp` holds
	 * those.
	 */
	void ProbeGadgetsBurstOnKill(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FGadgetProbe Probe(World, /*NearHealth=*/9000.0f, /*FarHealth=*/1.0f);
		if (!Probe.IsWhole(Test))
		{
			return;
		}
		GrantFlat(Probe.Summoners[FGadgetProbe::Granted], ACataclysmMinion::GadgetsBurstOnKillStat, 1.0f);

		Probe.Turrets[FGadgetProbe::Plain]->AttackTarget(Probe.Far[FGadgetProbe::Plain]);
		Probe.Turrets[FGadgetProbe::Granted]->AttackTarget(Probe.Far[FGadgetProbe::Granted]);
		if (!Test.TestTrue(TEXT("set-up: each turret's blow killed its further enemy"),
						   UCataclysmSkillEffects::IsDead(Probe.Far[FGadgetProbe::Plain])
							   && UCataclysmSkillEffects::IsDead(Probe.Far[FGadgetProbe::Granted])))
		{
			return;
		}

		Test.TestEqual(TEXT("control: the turret of a summoner holding no flag fires no burst for its kill"),
					   Probe.Turrets[FGadgetProbe::Plain]->BurstsFired, 0);
		Test.TestEqual(TEXT("control: and its nearer enemy keeps its health"),
					   FGadgetProbe::HealthOf(Probe.Near[FGadgetProbe::Plain]), 9000.0f, 0.001f);
		Test.TestEqual(TEXT("the turret of one holding gadgets_burst_on_kill at 1 fires one, so AttackTarget "
							"really reads it"),
					   Probe.Turrets[FGadgetProbe::Granted]->BurstsFired, 1);
		Test.TestTrue(TEXT("and its nearer enemy lost health to the burst"),
					  FGadgetProbe::HealthOf(Probe.Near[FGadgetProbe::Granted]) < 8999.0f);
	}

	/**
	 * Ballista's fan (WAR-SPR-S-1, 2026-12-10): `machine_extra_bolts` and `machine_extra_bolt_less_percent`, read by
	 * `ACataclysmMinion::ExtraBoltsOfAShot` each time a machine with a bolt speed fires its shot. Both turrets are given
	 * a bolt speed by hand, because this asks whether the stats are read and not what the Minion Types row holds. The
	 * plain summoner's turret is answered no extra bolt; the turret of the one holding 2 and 40 is answered two, each at
	 * 0.6 of the main bolt's blow. `Cataclysm.BallistaFan.` holds what the bolts then do.
	 */
	void ProbeMachineExtraBoltFigures(FAutomationTestBase& Test, bool bCount)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FGadgetProbe Probe(World, /*NearHealth=*/9000.0f, /*FarHealth=*/9000.0f);
		if (!Probe.IsWhole(Test))
		{
			return;
		}
		Probe.Turrets[FGadgetProbe::Plain]->BoltSpeedCmPerSecond = 4000.0f;
		Probe.Turrets[FGadgetProbe::Granted]->BoltSpeedCmPerSecond = 4000.0f;
		// BOTH STATS IN ONE CALL: `GrantFlat` replaces the summoner's whole set of stat lines, so a second call would
		// erase the first.
		UCataclysmAbilitySystemComponent* GrantedSystem = Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(Probe.Summoners[FGadgetProbe::Granted]));
		if (!Test.TestNotNull(TEXT("set-up: the granted summoner's ability system"), GrantedSystem))
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Lines;
		for (const TPair<const TCHAR*, float>& Each : TArray<TPair<const TCHAR*, float>>{
				 {ACataclysmMinion::MachineExtraBoltsStat, 2.0f}, {ACataclysmMinion::MachineExtraBoltLessPercentStat, 40.0f}})
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::PassiveKeystone;
			Flat.Value = Each.Value;
			FCataclysmStatInputs& Line = Lines.FindOrAdd(FName(Each.Key));
			Line.Base = 0.0f;
			Line.Modifiers = {Flat};
		}
		GrantedSystem->SetStatInputs(MoveTemp(Lines));

		const TArray<FCataclysmMachineExtraBolt> Plain = Probe.Turrets[FGadgetProbe::Plain]->ExtraBoltsOfAShot();
		const TArray<FCataclysmMachineExtraBolt> Granted = Probe.Turrets[FGadgetProbe::Granted]->ExtraBoltsOfAShot();
		if (bCount)
		{
			Test.TestEqual(TEXT("control: the turret of a summoner holding no machine_extra_bolts fires no extra bolt"),
						   Plain.Num(), 0);
			Test.TestEqual(TEXT("the turret of one holding machine_extra_bolts at 2 fires two, so ExtraBoltsOfAShot "
								"really reads it"),
						   Granted.Num(), 2);
			return;
		}
		if (!Test.TestEqual(TEXT("set-up: the granted turret fires two extra bolts"), Granted.Num(), 2))
		{
			return;
		}
		Test.TestEqual(TEXT("each extra bolt of one holding machine_extra_bolt_less_percent at 40 deals 0.6 of the main "
							"bolt's blow, so ExtraBoltsOfAShot really reads it"),
					   Granted[0].DamageFactor, 0.6f, 0.0001f);
		Test.TestEqual(TEXT("and the second the same"), Granted[1].DamageFactor, 0.6f, 0.0001f);
	}

	void ProbeMachineExtraBolts(FAutomationTestBase& Test) { ProbeMachineExtraBoltFigures(Test, /*bCount=*/true); }
	void ProbeMachineExtraBoltLess(FAutomationTestBase& Test) { ProbeMachineExtraBoltFigures(Test, /*bCount=*/false); }

	/**
	 * `gadgets_take_no_damage`, a flag on a summoner, read by `ACataclysmMinion::StepNoDamageAndDrain` on the
	 * gadget's step. Ruled 2026-10-13: "Your gadgets are invincible but lose 5% of their maximum HP per second
	 * passively". The flag is granted after the turrets are placed, so each turret's step is called once by hand,
	 * as the quarter-second step would call it. Then each turret's nearer enemy strikes it with a direct blow of
	 * 10. The plain summoner's turret loses health; the turret of the one holding the flag at a flat 1 loses none.
	 *
	 * WHAT THIS DOES NOT REACH. The window from the moment of placing, its renewal, its lapse when the row goes,
	 * and a trap and an imp still being hurt: `Cataclysm.GadgetDrain.` in `CataclysmGadgetBehaviourTests.cpp`
	 * holds those.
	 */
	void ProbeGadgetsTakeNoDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FGadgetProbe Probe(World, /*NearHealth=*/9000.0f, /*FarHealth=*/9000.0f);
		if (!Probe.IsWhole(Test))
		{
			return;
		}
		GrantFlat(Probe.Summoners[FGadgetProbe::Granted], ACataclysmMinion::GadgetsTakeNoDamageStat, 1.0f);
		ACataclysmMinion::GadgetStep(Probe.Turrets[FGadgetProbe::Plain]);
		ACataclysmMinion::GadgetStep(Probe.Turrets[FGadgetProbe::Granted]);

		const auto Taken = [&Probe](int32 Index)
		{
			const float Held = FGadgetProbe::HealthOf(Probe.Turrets[Index]);
			UCataclysmSkillEffects::ApplyDirectDamage(Probe.Near[Index], Probe.Turrets[Index], 10.0f);
			return Held - FGadgetProbe::HealthOf(Probe.Turrets[Index]);
		};
		const float PlainTook = Taken(FGadgetProbe::Plain);
		if (!Test.TestTrue(*FString::Printf(TEXT("control: a blow of 10 takes health from the turret of a summoner "
												 "holding no flag: %.2f"), PlainTook), PlainTook > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("and none from the turret of one holding gadgets_take_no_damage at 1, so "
							"StepNoDamageAndDrain really reads it"),
					   Taken(FGadgetProbe::Granted), 0.0f, 0.001f);
	}

	/**
	 * `gadget_health_lost_percent_per_second`, read in the same function. Ruled the same day, for the same
	 * sentence. Each turret's step is called once at its placing's moment, the world's clock is moved 2 seconds by
	 * hand, and each step is called again. The plain summoner's turret holds all its health; the turret of the
	 * one holding the stat at a flat 5 has lost a tenth of the maximum it was placed with.
	 *
	 * WHAT THIS DOES NOT REACH. The maximum as placed against a later one, the death at the end and what it
	 * announces: `Cataclysm.GadgetDrain.` holds those.
	 */
	void ProbeGadgetHealthLostPercentPerSecond(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FGadgetProbe Probe(World, /*NearHealth=*/9000.0f, /*FarHealth=*/9000.0f);
		if (!Probe.IsWhole(Test))
		{
			return;
		}
		GrantFlat(Probe.Summoners[FGadgetProbe::Granted],
				  ACataclysmMinion::GadgetHealthLostPercentPerSecondStat, 5.0f);
		const float PlainPlaced = FGadgetProbe::HealthOf(Probe.Turrets[FGadgetProbe::Plain]);
		const float GrantedPlaced = FGadgetProbe::HealthOf(Probe.Turrets[FGadgetProbe::Granted]);
		if (!Test.TestTrue(TEXT("set-up: both turrets were placed with health"),
						   PlainPlaced > 0.0f && GrantedPlaced > 0.0f))
		{
			return;
		}

		ACataclysmMinion::GadgetStep(Probe.Turrets[FGadgetProbe::Plain]);
		ACataclysmMinion::GadgetStep(Probe.Turrets[FGadgetProbe::Granted]);
		World->TimeSeconds += 2.0f;
		ACataclysmMinion::GadgetStep(Probe.Turrets[FGadgetProbe::Plain]);
		ACataclysmMinion::GadgetStep(Probe.Turrets[FGadgetProbe::Granted]);

		Test.TestEqual(TEXT("control: after 2 seconds the turret of a summoner holding no row has all its health"),
					   FGadgetProbe::HealthOf(Probe.Turrets[FGadgetProbe::Plain]), PlainPlaced, 0.001f);
		Test.TestEqual(TEXT("and the turret of one holding gadget_health_lost_percent_per_second at 5 has lost a "
							"tenth of the maximum it was placed with, so StepNoDamageAndDrain really reads it"),
					   GrantedPlaced - FGadgetProbe::HealthOf(Probe.Turrets[FGadgetProbe::Granted]),
					   GrantedPlaced * 0.10f, GrantedPlaced * 0.001f);
	}

	/**
	 * `gadgets_copy_your_last_skill`, a flag on a summoner, read by `ACataclysmMinion::StepSkillCopy` on the
	 * gadget's step. Ruled 2026-10-14: "Gadgets copy the last skill you used and fire it at their target once every
	 * 2 seconds". ONE SUMMONER, A PLAYER CHARACTER, because only a player holds a skill to copy: it holds a Demonic
	 * Whip, a weapon damage of 100 and Searing Lash on record, and its Bolt Turret stands 20 m from it with one enemy
	 * 3 m beyond the turret, out of the whip's 5 m from the player. THE CONTROL IS THE SAME TURRET'S STEP BEFORE
	 * THE FLAG IS GRANTED: no copy and the enemy keeps its health. Granted at a flat 1, the next step casts one
	 * copy and the enemy loses health.
	 *
	 * WHAT THIS DOES NOT REACH. The record, the clock, what a copy costs and raises, whose hits they are, and a
	 * trap and an imp casting none: `Cataclysm.GadgetCopiesSkill.` in `CataclysmGadgetCopiesSkillTests.cpp`.
	 */
	void ProbeGadgetsCopyYourLastSkill(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmPlayerCharacter* Player = SpawnPotionHolder(World);
		UCataclysmAbilitySystemComponent* System = Player
			? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player))
			: nullptr;
		UCataclysmWeaponSlotsComponent* Slots =
			Player ? Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
		if (!Test.TestNotNull(TEXT("set-up: a player character with an ability system"), System)
			|| !Test.TestNotNull(TEXT("set-up: and weapon slots"), Slots))
		{
			return;
		}
		Slots->SetDamageType(TEXT("Demonic"));
		Slots->EquipWeaponType(TEXT("Whip"));
		System->SetNumericAttributeBase(Combat::GetAttackDamageAttribute(), 100.0f);
		FCataclysmWeaponSkill Lash;
		if (!Test.TestTrue(TEXT("set-up: the whip's Searing Lash is held. If not, DT_WeaponSkills may be older than "
								 "game/Data/WeaponSkills.csv: run tools/generate_datatable_assets.py"),
						   UCataclysmTriggeredSkill::HeldSkillNamed(Player, FName(TEXT("Searing Lash")), Lash)))
		{
			return;
		}
		System->NoteSkillGadgetsCopy(Lash);

		ACataclysmMinion* Turret = ACataclysmMinion::Spawn(
			Player, FVector(20.0f * M, 0.0f, 0.0f), /*Lifetime=*/600.0f, /*bBurns=*/false, TEXT("BoltTurret"));
		ACataclysmEnemyCharacter* Enemy =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(23.0f * M, 0.0f, 0.0f), FRotator::ZeroRotator);
		UAbilitySystemComponent* Its = Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
		if (!Turret || !Turret->IsGadget() || !Its)
		{
			Test.AddError(TEXT("set-up: a Bolt Turret and an enemy. If the turret is missing, DT_MinionTypes could not "
							   "supply the BoltTurret row: run tools/generate_datatable_assets.py"));
			return;
		}
		Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Enemy->SetHealth(TargetHealthPool);
		Enemy->SetArmour(0.0f);
		Enemy->SetAttackDamage(0.0f);
		Its->SetNumericAttributeBase(Combat::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(Combat::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(Combat::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(Vital::GetHealthAttribute(), 9000.0f);

		ACataclysmMinion::GadgetStep(Turret);
		Test.TestEqual(TEXT("control: the turret of a summoner holding no flag casts no copy"), Turret->SkillCopiesMade, 0);
		Test.TestEqual(TEXT("control: and its enemy keeps its health"),
					   Its->GetNumericAttribute(Vital::GetHealthAttribute()), 9000.0f, 0.001f);

		GrantFlat(Player, ACataclysmMinion::GadgetsCopyYourLastSkillStat, 1.0f);
		ACataclysmMinion::GadgetStep(Turret);
		Test.TestEqual(TEXT("with gadgets_copy_your_last_skill at 1 the next step casts one copy, so StepSkillCopy "
							"really reads it"),
					   Turret->SkillCopiesMade, 1);
		Test.TestTrue(TEXT("and its enemy lost health to the copy"),
					  Its->GetNumericAttribute(Vital::GetHealthAttribute()) < 8999.0f);
	}

	/**
	 * `ultimate_cost_doubles_instead_of_cooldown`, read by `UCataclysmGameplayAbility::UltimateCostDoublesByARow`,
	 * which `GetBaseCooldown`, `ManaCostFor` and `UCataclysmSkillTemplate::CommitAndBegin` ask. Ruled 2026-10-14, for
	 * Mana Weaver's ten-piece bonus. Two characters, the second carrying the stat at a flat 1, each granted the same
	 * self buff in the Ultimate slot at level 100: the plain one's Ultimate waits its slot's cooldown and the
	 * carrying one's waits nothing.
	 *
	 * WHAT THIS DOES NOT REACH. The doubling, the count and its clearing: `Cataclysm.ManaWeaverTenPiece.` in
	 * `CataclysmManaWeaverTenPieceTests.cpp`. This observes the base cooldown the reader decides, and no further.
	 *
	 * STANDING: the plain character at the origin, the carrying one 100 m along Y.
	 */
	void ProbeUltimateCostDoublesInsteadOfCooldown(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Plain(World, FVector::ZeroVector);
		FScopedSwinger Carrier(World, FVector(0, 100 * M, 0));
		GrantFlat(Carrier.Actor, UCataclysmGameplayAbility::UltimateCostDoublesInsteadOfCooldownStat, 1.0f);

		const auto UltimateOf = [](FScopedSwinger& Who) -> UCataclysmGameplayAbility*
		{
			const FGameplayAbilitySpecHandle Handle = Who.AbilitySystem->GiveAbilityInSlot(
				UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Ultimate, /*Level=*/100, Who.Actor);
			FGameplayAbilitySpec* Spec = Who.AbilitySystem->FindAbilitySpecFromHandle(Handle);
			return Spec ? Cast<UCataclysmGameplayAbility>(Spec->GetPrimaryInstance()) : nullptr;
		};
		UCataclysmGameplayAbility* PlainUltimate = UltimateOf(Plain);
		UCataclysmGameplayAbility* CarrierUltimate = UltimateOf(Carrier);
		if (!Test.TestNotNull(TEXT("set-up: an Ultimate for the plain character"), PlainUltimate)
			|| !Test.TestNotNull(TEXT("set-up: and one for the carrying character"), CarrierUltimate))
		{
			return;
		}

		Test.TestTrue(TEXT("control: a character with no row has an Ultimate that waits its slot's cooldown"),
					  PlainUltimate->GetBaseCooldown() > 0.0f);
		Test.TestEqual(TEXT("and one carrying ultimate_cost_doubles_instead_of_cooldown at 1 has one that waits "
							"nothing, so UltimateCostDoublesByARow really reads it"),
					   CarrierUltimate->GetBaseCooldown(), 0.0f, 0.0001f);
	}

	/**
	 * `damage_done_to_nearby_allies_taken_percent`, read by `UCataclysmAllyDamageShare::PercentHeldBy`, which the
	 * damage branch of `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` asks of the struck character and of
	 * every character beside it. Ruled 2026-10-15, for "You take 5%-15% damage done to nearby allies". Two players
	 * 100 m apart, each with an imp of its own 2 m away; only the second holds the stat, at a flat 10. A creature
	 * strikes each imp for 100: the first player loses nothing, and the second a tenth of what its imp lost.
	 *
	 * WHAT THIS DOES NOT REACH. The reach, the delivery and what the share raises: `Cataclysm.DamageDoneToAllies.` in
	 * `CataclysmDamageDoneToAlliesTests.cpp`.
	 *
	 * STANDING: the plain player at the origin and its imp 2 m along X; the carrying player 100 m along Y and its imp
	 * 2 m along X from it; the creature 50 m along -Y, which strikes by `ApplyDirectDamage` and needs no reach.
	 */
	void ProbeDamageDoneToNearbyAlliesTakenPercent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const auto PlayerAt = [World](const FVector& Where) -> ACataclysmPlayerCharacter*
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			ACataclysmPlayerCharacter* Character =
				World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
			if (!State || !Character)
			{
				return nullptr;
			}
			Character->SetPlayerState(State);
			Character->OnRep_PlayerState();
			if (UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Character))
			{
				System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 1000.0f);
				System->SetNumericAttributeBase(Vital::GetHealthAttribute(), 1000.0f);
			}
			return Character;
		};
		const auto ImpOf = [World](AActor* Summoner) -> ACataclysmMinion*
		{
			ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
				Summoner, Summoner->GetActorLocation() + FVector(2 * M, 0, 0), /*Lifetime=*/60.0f, /*bBurns=*/false);
			if (UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Imp))
			{
				System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 1000.0f);
				System->SetNumericAttributeBase(Vital::GetHealthAttribute(), 1000.0f);
			}
			return Imp;
		};
		const auto HealthOf = [](const AActor* Who) -> float
		{
			const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who);
			return System ? System->GetNumericAttribute(Vital::GetHealthAttribute()) : -1.0f;
		};

		ACataclysmPlayerCharacter* Plain = PlayerAt(FVector::ZeroVector);
		ACataclysmPlayerCharacter* Carrier = PlayerAt(FVector(0, 100 * M, 0));
		ACataclysmEnemyCharacter* Creature =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(0, -50 * M, 0), FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("set-up: a plain player"), Plain)
			|| !Test.TestNotNull(TEXT("set-up: a carrying player"), Carrier)
			|| !Test.TestNotNull(TEXT("set-up: a creature"), Creature))
		{
			return;
		}
		Creature->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		ACataclysmMinion* PlainImp = ImpOf(Plain);
		ACataclysmMinion* CarrierImp = ImpOf(Carrier);
		if (!Test.TestNotNull(TEXT("set-up: an imp of the plain player's"), PlainImp)
			|| !Test.TestNotNull(TEXT("set-up: and one of the carrying player's"), CarrierImp))
		{
			return;
		}
		GrantFlat(Carrier, UCataclysmAllyDamageShare::PercentStat, 10.0f);

		UCataclysmSkillEffects::ApplyDirectDamage(Creature, PlainImp, 100.0f);
		UCataclysmSkillEffects::ApplyDirectDamage(Creature, CarrierImp, 100.0f);
		const float PlainImpLost = 1000.0f - HealthOf(PlainImp);
		const float CarrierImpLost = 1000.0f - HealthOf(CarrierImp);
		if (!Test.TestTrue(*FString::Printf(TEXT("set-up: both imps lost health: %.2f and %.2f"), PlainImpLost,
				CarrierImpLost), PlainImpLost > 0.0f && CarrierImpLost > 0.0f))
		{
			return;
		}
		Test.TestEqual(TEXT("control: the player without the stat loses nothing to its imp's blow"),
					   HealthOf(Plain), 1000.0f, 0.01f);
		Test.TestEqual(TEXT("and the one holding damage_done_to_nearby_allies_taken_percent at 10 loses a tenth of what "
							"its imp lost, so PercentHeldBy really reads it"),
					   1000.0f - HealthOf(Carrier), CarrierImpLost * 0.1f, 0.01f);
	}

	/**
	 * `aoe_skill_damage_to_nearby_allies_percent`, read by `UCataclysmAreaShareOnAllies::PercentHeldFor` through
	 * `UCataclysmSkillTemplate::AreaShareOnAlliesPercent`, which `UCataclysmStrikeSkill::SwingOnce` asks before it
	 * searches for allies. Ruled 2026-10-15, for "Your AOE skills deal 50%-75% of their damage to nearby allies as well
	 * as enemies". Two players 100 m apart, each with an imp of its own 2 m away and a swing all round of 6 m; only the
	 * second holds the stat, at a flat 50, with no tags. Each swings once: the first player's imp loses nothing, and
	 * the second's loses something.
	 *
	 * WHAT THIS DOES NOT REACH. The scope by tag, the figure, the other sites and what the share raises:
	 * `Cataclysm.AoeStrikesAllies.` in `CataclysmAoeStrikesAlliesTests.cpp`.
	 *
	 * STANDING: the plain player at the origin and its imp 2 m along X; the carrying player 100 m along Y and its imp
	 * 2 m along X from it. Players, because an imp takes its summoner's team and a character with no team is hostile
	 * to its own imp.
	 */
	void ProbeAoeSkillDamageToNearbyAlliesPercent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const auto PlayerAt = [World](const FVector& Where) -> ACataclysmPlayerCharacter*
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			ACataclysmPlayerCharacter* Character =
				World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
			if (!State || !Character)
			{
				return nullptr;
			}
			Character->SetPlayerState(State);
			Character->OnRep_PlayerState();
			if (UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Character))
			{
				System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 1000.0f);
				System->SetNumericAttributeBase(Vital::GetHealthAttribute(), 1000.0f);
				System->SetNumericAttributeBase(Combat::GetAttackDamageAttribute(), 100.0f);
			}
			return Character;
		};
		const auto ImpOf = [World](AActor* Summoner) -> ACataclysmMinion*
		{
			ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
				Summoner, Summoner->GetActorLocation() + FVector(2 * M, 0, 0), /*Lifetime=*/60.0f, /*bBurns=*/false);
			if (UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Imp))
			{
				System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 1000.0f);
				System->SetNumericAttributeBase(Vital::GetHealthAttribute(), 1000.0f);
			}
			return Imp;
		};
		const auto SwingOf = [](ACataclysmPlayerCharacter* Character) -> UCataclysmStrikeSkill*
		{
			UCataclysmAbilitySystemComponent* System =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Character));
			if (!System)
			{
				return nullptr;
			}
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmStrikeSkill* Swing = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Swing)
			{
				Swing->SkillName = TEXT("A swing all round");
				Swing->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=6; Angle=360"));
			}
			return Swing;
		};
		const auto HealthOf = [](const AActor* Who) -> float
		{
			const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who);
			return System ? System->GetNumericAttribute(Vital::GetHealthAttribute()) : -1.0f;
		};

		ACataclysmPlayerCharacter* Plain = PlayerAt(FVector::ZeroVector);
		ACataclysmPlayerCharacter* Carrier = PlayerAt(FVector(0, 100 * M, 0));
		if (!Test.TestNotNull(TEXT("set-up: a plain player"), Plain)
			|| !Test.TestNotNull(TEXT("set-up: a carrying player"), Carrier))
		{
			return;
		}
		ACataclysmMinion* PlainImp = ImpOf(Plain);
		ACataclysmMinion* CarrierImp = ImpOf(Carrier);
		UCataclysmStrikeSkill* PlainSwing = SwingOf(Plain);
		UCataclysmStrikeSkill* CarrierSwing = SwingOf(Carrier);
		if (!Test.TestNotNull(TEXT("set-up: an imp of the plain player's"), PlainImp)
			|| !Test.TestNotNull(TEXT("set-up: and one of the carrying player's"), CarrierImp)
			|| !Test.TestNotNull(TEXT("set-up: a plain swing"), PlainSwing)
			|| !Test.TestNotNull(TEXT("set-up: and a carrying one"), CarrierSwing))
		{
			return;
		}
		GrantFlat(Carrier, UCataclysmAreaShareOnAllies::PercentStat, 50.0f);

		PlainSwing->SwingOnce();
		CarrierSwing->SwingOnce();
		Test.TestEqual(TEXT("control: the imp of the player without the stat loses nothing to its swing"),
					   HealthOf(PlainImp), 1000.0f, 0.01f);
		Test.TestTrue(*FString::Printf(TEXT("and the imp of the one holding aoe_skill_damage_to_nearby_allies_percent at "
											"50 loses something, so PercentHeldFor really reads it: %.2f"),
									   1000.0f - HealthOf(CarrierImp)),
					  HealthOf(CarrierImp) < 1000.0f);
	}

	/**
	 * `skill_slot_is_a_gadget`, read by `UCataclysmAbilitySystemComponent::SlotIsASkillGadget` with the slot's skill
	 * tags, which a slot's press and the skill bar ask. Ruled 2026-10-16, for the four rows "Your heavy attack ...
	 * special ability ... support ability ... ultimate ability is converted into a deployable gadget". ONE PLAYER
	 * CHARACTER. THE CONTROL IS THE SAME CHARACTER BEFORE THE STAT IS GRANTED: its Heavy slot is not converted and a
	 * press of the Heavy key is left to the skill, which is the press answering false. Granted at a flat 1, the slot
	 * is converted and the press is the gadget's.
	 *
	 * WHAT THIS DOES NOT REACH. The gadget, its place, its clock and its cast: `Cataclysm.SkillGadgets.` in
	 * `CataclysmSkillGadgetTests.cpp`. The press answers true here whether or not `DT_MinionTypes` holds the
	 * `SkillGadget` row, so this probe needs no row of the enchantment session's.
	 */
	void ProbeSkillSlotIsAGadget(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmPlayerCharacter* Player = SpawnPotionHolder(World);
		UCataclysmAbilitySystemComponent* System = Player
			? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player))
			: nullptr;
		if (!Test.TestNotNull(TEXT("set-up: a player character with an ability system"), System))
		{
			return;
		}
		const FGameplayTag HeavyKey = CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Heavy);
		Test.TestFalse(TEXT("control: a character holding no such row has its Heavy slot unconverted"),
					   System->SlotIsASkillGadget(ECataclysmAbilitySlot::Heavy));
		Test.TestFalse(TEXT("control: and a press of the Heavy key is left to the skill"),
					   System->PressOfASkillGadgetSlot(HeavyKey));
		System->ReleaseOfASkillGadgetSlot(HeavyKey);

		GrantFlat(Player, UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat, 1.0f);
		Test.TestTrue(TEXT("with skill_slot_is_a_gadget at 1 the Heavy slot is converted, so SlotIsASkillGadget "
						   "really reads it"),
					  System->SlotIsASkillGadget(ECataclysmAbilitySlot::Heavy));
		Test.TestTrue(TEXT("and a press of the Heavy key is taken by the gadget"),
					  System->PressOfASkillGadgetSlot(HeavyKey));
		System->ReleaseOfASkillGadgetSlot(HeavyKey);
	}

	/**
	 * `void_aura_projectile_consume_chance`, read by `UCataclysmVoidAura::ConsumeChanceOf` with no tags while its
	 * wearer holds ten Void, which `ACataclysmProjectile::Step` asks for each shot in flight. Ruled 2026-10-17 (O9),
	 * for the Null Emperor ten-piece. ONE PLAYER CHARACTER HOLDING TEN VOID, from a six-piece row made by hand. THE
	 * CONTROL IS THE SAME CHARACTER BEFORE THE STAT IS GRANTED: its chance is nought. Granted at a flat 50, it is 50.
	 *
	 * WHAT THIS DOES NOT REACH. A shot consumed, the 3 m and the once-only roll: `Cataclysm.Silence.Aura.` in
	 * `CataclysmVoidAuraTests.cpp`.
	 */
	void ProbeVoidAuraProjectileConsumeChance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmPlayerCharacter* Player = SpawnPotionHolder(World);
		UCataclysmAbilitySystemComponent* System = Player
			? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player))
			: nullptr;
		if (!Test.TestNotNull(TEXT("set-up: a player character with an ability system"), System))
		{
			return;
		}
		FCataclysmPoolAction SixPiece;
		SixPiece.Event = FName(TEXT("hit_dealt"));
		SixPiece.Pool = FName(UCataclysmAbilitySystemComponent::KeptStacksFreeNextAbilityAction);
		SixPiece.Percent = 100.0f;
		SixPiece.bKeptStacksFreeNextAbility = true;
		SixPiece.KeptStackKey = FName(TEXT("Probe:void"));
		SixPiece.KeptStackCap = UCataclysmVoidAura::StacksNeeded;
		SixPiece.StatusName = UCataclysmVoidAura::StacksName;
		SixPiece.TriggerKey = SixPiece.KeptStackKey;
		System->SetPoolActions({SixPiece});
		for (int32 Each = 0; Each < UCataclysmVoidAura::StacksNeeded; ++Each)
		{
			System->GainKeptStack(SixPiece.KeptStackKey, SixPiece.KeptStackCap);
		}
		if (!Test.TestEqual(TEXT("set-up: it holds ten Void"),
							System->KeptStacksHeldNamed(UCataclysmVoidAura::StacksName), 10))
		{
			return;
		}
		Test.TestEqual(TEXT("control: holding ten Void and no such row, its chance to consume a shot is nought"),
					   UCataclysmVoidAura::ConsumeChanceOf(System), 0.0f, 0.0001f);

		GrantFlat(Player, UCataclysmVoidAura::ConsumeChanceStat, 50.0f);
		Test.TestEqual(TEXT("with void_aura_projectile_consume_chance at 50 its chance is 50, so ConsumeChanceOf "
							"really reads it"),
					   UCataclysmVoidAura::ConsumeChanceOf(System), 50.0f, 0.0001f);
	}

	/**
	 * `minion_death_blast_deals_death`, read by `ACataclysmMinion::DeathBlast` off the commander. Ruled 2026-10-18,
	 * for Tyrant's Chains' six-piece. Two summoners a hundred metres apart, each holding Shared Ruin's two figures,
	 * each lose an imp; a target two metres from each imp holds 50 Death resistance. THE CONTROL IS THE FIRST
	 * TARGET, whose summoner holds no flag: the blast is untyped, meets no Death resistance, and lands whole. The
	 * second summoner holds the flag at 1, so its blast is Death and its target takes half.
	 *
	 * WHAT THIS DOES NOT REACH. The 5 m edge and the summon: `Cataclysm.SetBonus.Tyrant6.`.
	 */
	void ProbeDeathBlastDealsDeath(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Without(World, FVector::ZeroVector);
		FScopedSwinger WithoutTarget(World, FVector(3 * M, 0, 0));
		FScopedSwinger With(World, FVector(0, 100 * M, 0));
		FScopedSwinger WithTarget(World, FVector(3 * M, 100 * M, 0));
		const FGameplayAttribute DeathResistance = UCataclysmResistanceAttributeSet::GetDeathResistanceAttribute();
		WithoutTarget.Set(DeathResistance, 50.0f);
		WithTarget.Set(DeathResistance, 50.0f);
		const TMap<FName, float> Ruin = {
			{FName(ACataclysmMinion::DeathBlastPercentOfMaximumHealthStat), 20.0f},
			{FName(ACataclysmMinion::DeathBlastRadiusMetresStat), 4.0f}};
		GrantFlats(Without.Actor, Ruin);
		TMap<FName, float> RuinAsDeath = Ruin;
		RuinAsDeath.Add(FName(ACataclysmMinion::DeathBlastDealsDeathStat), 1.0f);
		GrantFlats(With.Actor, RuinAsDeath);

		ACataclysmMinion* WithoutImp = ImpToldItsExplosion(Test, Without.Actor, FVector(1 * M, 0, 0));
		ACataclysmMinion* WithImp = ImpToldItsExplosion(Test, With.Actor, FVector(1 * M, 100 * M, 0));
		if (!WithoutImp || !WithImp)
		{
			return;
		}
		ON_SCOPE_EXIT
		{
			for (ACataclysmMinion* Imp : {WithoutImp, WithImp})
			{
				if (IsValid(Imp))
				{
					Imp->Destroy();
				}
			}
		};

		KillMinion(WithoutImp);
		KillMinion(WithImp);

		const FGameplayAttribute Health = Vital::GetHealthAttribute();
		const float Whole = TargetHealthPool - WithoutTarget.Get(Health);
		if (!Test.TestTrue(FString::Printf(TEXT("control: with no flag the blast lands whole on a target holding "
												"Death resistance: %.2f"), Whole),
						   Whole > 0.001f))
		{
			return;
		}
		Test.TestEqual(TEXT("with minion_death_blast_deals_death at 1 the blast is Death and meets that resistance, "
							"so ACataclysmMinion::DeathBlast really reads it"),
					   TargetHealthPool - WithTarget.Get(Health), Whole * 0.5f, 0.01f);
	}

	/**
	 * `minion_death_summons_tyrants_minion_seconds`, read by `ACataclysmMinion::SummonTyrantsMinion` off the
	 * commander from the death hook. Ruled 2026-10-18, for Tyrant's Chains' six-piece. ONE SUMMONER. THE CONTROL IS
	 * AN IMP OF ITS DYING BEFORE THE STAT IS GRANTED: no Tyrant's Minion stands. Granted at a flat 10, a second imp's
	 * death leaves one standing.
	 *
	 * WHAT THIS DOES NOT REACH. Its length, its refresh and its own death: `Cataclysm.SetBonus.Tyrant6.`.
	 */
	void ProbeTyrantsMinionSeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Summoner(World, FVector::ZeroVector);
		ACataclysmMinion* First = ImpToldItsExplosion(Test, Summoner.Actor, FVector(2 * M, 0, 0));
		ACataclysmMinion* Second = ImpToldItsExplosion(Test, Summoner.Actor, FVector(0, 2 * M, 0));
		if (!First || !Second)
		{
			return;
		}
		ON_SCOPE_EXIT
		{
			for (ACataclysmMinion* Imp : {First, Second, ACataclysmMinion::TyrantsMinionOf(Summoner.Actor)})
			{
				if (IsValid(Imp))
				{
					Imp->Destroy();
				}
			}
		};

		KillMinion(First);
		Test.TestNull(TEXT("control: with no such stat an imp's death summons no Tyrant's Minion"),
					  ACataclysmMinion::TyrantsMinionOf(Summoner.Actor));

		GrantFlat(Summoner.Actor, ACataclysmMinion::TyrantsMinionSecondsStat, 10.0f);
		KillMinion(Second);
		Test.TestNotNull(TEXT("with minion_death_summons_tyrants_minion_seconds at 10 an imp's death summons one, so "
							  "ACataclysmMinion::SummonTyrantsMinion really reads it"),
						 ACataclysmMinion::TyrantsMinionOf(Summoner.Actor));
	}

	/**
	 * `lethal_hit_reprieve_every_seconds`, read by `UCataclysmAbilitySystemComponent::LethalHitReprieveFigure` from
	 * `PostGameplayEffectExecute` when a blow would kill. Ruled 2026-10-18, for the Demon King's Regalia's ten-piece.
	 * THE CONTROL IS A PLAIN FIGHTER, killed by a blow worth twice its pool; one holding the interval at a flat 10 is
	 * left at one.
	 *
	 * WHAT THIS DOES NOT REACH. The Rage's stack, the sentence and the critical strike: `Cataclysm.SetBonus.DemonKing10.`.
	 */
	void ProbeLethalHitReprieveEvery(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const float Lethal = TargetHealthPool * 2.0f;
		const TArray<float> Plain = HealthAfterBlows(World, {}, {Lethal});
		const TArray<float> Held = HealthAfterBlows(World,
			{{FName(UCataclysmAbilitySystemComponent::LethalHitReprieveEverySecondsStat), 10.0f}}, {Lethal});
		Test.TestEqual(TEXT("lethal_hit_reprieve_every_seconds: control, a plain fighter is killed by the blow"),
					   Plain[0], 0.0f, 0.001f);
		Test.TestEqual(TEXT("and one holding lethal_hit_reprieve_every_seconds at 10 is left at one, so "
							"LethalHitReprieveFigure really reads it"),
					   Held[0], 1.0f, 0.001f);
	}

	/**
	 * `lethal_hit_reprieve_seconds`, the reprieve's no-damage window. Both fighters hold the interval at 10, so both
	 * are reprieved; THE CONTROL IS THE ONE WITHOUT THE SECONDS, whom the blow after it hurts. With them at 3 it does
	 * not.
	 */
	void ProbeLethalHitReprieveSeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FName Every(UCataclysmAbilitySystemComponent::LethalHitReprieveEverySecondsStat);
		const FName Seconds(UCataclysmAbilitySystemComponent::LethalHitReprieveSecondsStat);
		const TArray<float> Blows = {TargetHealthPool * 2.0f, 0.5f};
		const TArray<float> Plain = HealthAfterBlows(World, {{Every, 10.0f}}, Blows);
		const TArray<float> Held = HealthAfterBlows(World, {{Every, 10.0f}, {Seconds, 3.0f}}, Blows);
		Test.TestEqual(TEXT("lethal_hit_reprieve_seconds: control, without the seconds the blow after the reprieve "
							"hurts"),
					   Plain[1], 0.5f, 0.001f);
		Test.TestEqual(TEXT("and with lethal_hit_reprieve_seconds at 3 it does not, so LethalHitReprieveFigure really "
							"reads it"),
					   Held[1], 1.0f, 0.001f);
	}

	/**
	 * `lethal_hit_reprieve_kill_rarity_at_least`, which turns the death sentence on. Two fighters each hold the
	 * interval at 10 and the seconds at 3 and are reprieved by a blow worth twice the pool. THE CONTROL IS THE ONE
	 * WITHOUT THE RUNG: no sentence runs. The one holding it at 1 is sentenced, to be lifted by an Elite or above.
	 */
	void ProbeLethalHitReprieveKillRarity(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FName Every(UCataclysmAbilitySystemComponent::LethalHitReprieveEverySecondsStat);
		const FName Seconds(UCataclysmAbilitySystemComponent::LethalHitReprieveSecondsStat);
		const FName Rarity(UCataclysmAbilitySystemComponent::LethalHitReprieveKillRarityStat);
		FScopedFighter Attacker(World, /*AttackDamage=*/0.0f);
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Held(World, /*AttackDamage=*/0.0f);
		GrantFlats(Plain.Actor, {{Every, 10.0f}, {Seconds, 3.0f}});
		GrantFlats(Held.Actor, {{Every, 10.0f}, {Seconds, 3.0f}, {Rarity, 1.0f}});
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Plain.Actor, TargetHealthPool * 2.0f);
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Held.Actor, TargetHealthPool * 2.0f);
		if (!Test.TestTrue(TEXT("lethal_hit_reprieve_kill_rarity_at_least: set-up, both fighters were reprieved"),
						   FMath::IsNearlyEqual(Plain.Health(), 1.0f, 0.001f)
							   && FMath::IsNearlyEqual(Held.Health(), 1.0f, 0.001f)))
		{
			return;
		}
		Test.TestFalse(TEXT("lethal_hit_reprieve_kill_rarity_at_least: control, without the rung no death sentence runs"),
					   Plain.AbilitySystem->IsUnderDeathSentence());
		Test.TestEqual(TEXT("and with lethal_hit_reprieve_kill_rarity_at_least at 1 one runs, lifted by rung 1, so "
							"LethalHitReprieveFigure really reads it"),
					   Held.AbilitySystem->DeathSentenceLiftedByRarity(), 1);
	}


	/** What one Ground Pound did, for the five probes below. */
	struct FGroundPoundProbeOutcome
	{
		/** `SecondsUntilReady` after the first step: -1 when no clock was started. */
		float SecondsWhenArmed = -1.0f;
		/** And after one kill raised on the wearer. */
		float SecondsAfterAKill = -1.0f;
		/** What the enemy 3 m off lost to the step 30 s on. */
		float Dealt = 0.0f;
		/** Whether that step stunned it. */
		bool bStunned = false;
	};

	/**
	 * One wearer holding 1000 armour and `Stats`, an enemy 3 m off with no armour, evasion, block or resistance: one
	 * step, one kill raised on the wearer, 30 s, one step. The probes below compare all five Ground Pound stats with
	 * the same four less the one probed.
	 */
	FGroundPoundProbeOutcome GroundPoundWith(FAutomationTestBase& Test, const TMap<FName, float>& Stats)
	{
		FGroundPoundProbeOutcome Outcome;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return Outcome;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Wearer(World, /*AttackDamage=*/0.0f);
		Wearer.AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 1000.0f);
		ACataclysmEnemyCharacter* Enemy =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(3 * M, 0, 0), FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("set-up: an enemy 3 m off"), Enemy))
		{
			return Outcome;
		}
		Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Enemy->SetHealth(100000.0f);
		Enemy->SetArmour(0.0f);
		UAbilitySystemComponent* Its = Enemy->GetAbilitySystemComponent();
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);

		GrantFlats(Wearer.Actor, Stats);
		UCataclysmGroundPound::Step(Wearer.Actor);
		Outcome.SecondsWhenArmed = UCataclysmGroundPound::SecondsUntilReady(Wearer.AbilitySystem);
		Wearer.AbilitySystem->ActOnEvent(FName(TEXT("kill")));
		Outcome.SecondsAfterAKill = UCataclysmGroundPound::SecondsUntilReady(Wearer.AbilitySystem);

		World->TimeSeconds += 30.0f;
		const float Before = Its->GetNumericAttribute(Vital::GetHealthAttribute());
		UCataclysmGroundPound::Step(Wearer.Actor);
		Outcome.Dealt = Before - Its->GetNumericAttribute(Vital::GetHealthAttribute());
		Outcome.bStunned = UCataclysmSkillEffects::HasTag(Enemy, UCataclysmSkillEffects::StunnedTag());
		return Outcome;
	}

	/**
	 * The five Ground Pound stats, each read by `UCataclysmGroundPound::StatOf` from `Step` or `NoteKill`. Ruled
	 * 2026-10-17 (#5) and 2026-10-18, for Brute's Heart's ten-piece. THE CONTROL IS THE SAME SCENE WITH THE FOUR OTHER
	 * STATS AND NOT THE ONE PROBED; with all five, the reading named moves.
	 *
	 * WHAT THIS DOES NOT REACH. Holding fire with no enemy near, the 8 m edge, a boss, a kill while ready:
	 * `Cataclysm.SetBonus.Brute10.`.
	 */
	void ProbeGroundPound(FAutomationTestBase& Test, const TCHAR* Probed)
	{
		TMap<FName, float> All;
		All.Add(FName(UCataclysmGroundPound::EverySecondsStat), 30.0f);
		All.Add(FName(UCataclysmGroundPound::ArmourPercentStat), 500.0f);
		All.Add(FName(UCataclysmGroundPound::RadiusMetresStat), 8.0f);
		All.Add(FName(UCataclysmGroundPound::StunSecondsStat), 3.0f);
		All.Add(FName(UCataclysmGroundPound::SecondsOffPerKillStat), 0.5f);
		TMap<FName, float> Less = All;
		Less.Remove(FName(Probed));

		const FGroundPoundProbeOutcome Without = GroundPoundWith(Test, Less);
		const FGroundPoundProbeOutcome With = GroundPoundWith(Test, All);
		const FString Name(Probed);
		if (Name == UCataclysmGroundPound::EverySecondsStat)
		{
			Test.TestEqual(TEXT("control: with no ground_pound_every_seconds no clock is started"),
						   Without.SecondsWhenArmed, -1.0f, 0.0001f);
			Test.TestEqual(TEXT("with ground_pound_every_seconds at 30 the pound is ready in 30 s, so "
								"UCataclysmGroundPound::Step really reads it"),
						   With.SecondsWhenArmed, 30.0f, 0.001f);
		}
		else if (Name == UCataclysmGroundPound::ArmourPercentStat || Name == UCataclysmGroundPound::RadiusMetresStat)
		{
			Test.TestEqual(*FString::Printf(TEXT("control: with no %s the enemy loses nothing"), *Name),
						   Without.Dealt, 0.0f, 0.01f);
			Test.TestEqual(*FString::Printf(TEXT("with %s the enemy loses 500%% of the wearer's 1000 armour, so "
												 "UCataclysmGroundPound::Step really reads it"), *Name),
						   With.Dealt, 5000.0f, 0.5f);
		}
		else if (Name == UCataclysmGroundPound::StunSecondsStat)
		{
			Test.TestFalse(TEXT("control: with no ground_pound_stun_seconds the enemy is not stunned"),
						   Without.bStunned);
			Test.TestTrue(TEXT("with ground_pound_stun_seconds at 3 it is, so UCataclysmGroundPound::Step really "
							   "reads it"),
						  With.bStunned);
		}
		else
		{
			Test.TestEqual(TEXT("control: with no ground_pound_seconds_off_per_kill a kill leaves 30 s"),
						   Without.SecondsAfterAKill, 30.0f, 0.001f);
			Test.TestEqual(TEXT("with ground_pound_seconds_off_per_kill at 0.5 a kill leaves 29.5 s, so "
								"UCataclysmGroundPound::NoteKill really reads it"),
						   With.SecondsAfterAKill, 29.5f, 0.001f);
		}
	}

	/** What one blow on a Warlord's Will wearer led to, for the four probes below. */
	struct FWarhoundProbeOutcome
	{
		/** Whether the blow left the wearer a Warhound. */
		bool bSummoned = false;
		/** What the enemy 5 m off lost to one swing of that Warhound. */
		float Dealt = 0.0f;
		/** Whether that swing left the enemy taunted by the Warhound. */
		bool bTaunted = false;
	};

	/**
	 * One wearer holding 1000 armour and `Stats` takes one landed blow of 1 from a bare attacker; its Warhound, if one
	 * came, swings once at an enemy 5 m off with no armour, evasion, block or resistance. The probes below compare all
	 * four Warhound stats with the same three less the one probed. THE CHANCE IS 100, which is not rolled, so no roll
	 * is pinned.
	 */
	FWarhoundProbeOutcome WarhoundWith(FAutomationTestBase& Test, const TMap<FName, float>& Stats)
	{
		FWarhoundProbeOutcome Outcome;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return Outcome;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Wearer(World, FVector::ZeroVector);
		Wearer.Set(UCataclysmCombatAttributeSet::GetArmorAttribute(), 1000.0f);
		FScopedFighter Attacker(World, /*AttackDamage=*/0.0f);
		GrantFlats(Wearer.Actor, Stats);
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Wearer.Actor, 1.0f);

		ACataclysmMinion* Warhound = ACataclysmMinion::WarhoundOf(Wearer.Actor);
		ON_SCOPE_EXIT { if (IsValid(Warhound)) { Warhound->Destroy(); } };
		Outcome.bSummoned = Warhound != nullptr;
		if (!Warhound)
		{
			return Outcome;
		}

		ACataclysmEnemyCharacter* Enemy =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(5 * M, 0, 0), FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("set-up: an enemy 5 m off"), Enemy))
		{
			return Outcome;
		}
		Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Enemy->SetHealth(100000.0f);
		Enemy->SetArmour(0.0f);
		UAbilitySystemComponent* Its = Enemy->GetAbilitySystemComponent();
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);

		const float Before = Its->GetNumericAttribute(Vital::GetHealthAttribute());
		Warhound->AttackTarget(Enemy);
		Outcome.Dealt = Before - Its->GetNumericAttribute(Vital::GetHealthAttribute());
		Outcome.bTaunted = UCataclysmTaunt::TaunterOf(Enemy) == Warhound;
		return Outcome;
	}

	/**
	 * The four Warhound stats: the chance read by `ACataclysmMinion::RollForWarhoundOnHitTaken` from `NoteHitTaken`,
	 * the seconds by `SummonWarhound`, the armour share by `WarhoundBlow` and the taunt's seconds by `AttackTarget`.
	 * Ruled 2026-10-17 (#6) and 2026-10-18, for Warlord's Will's six-piece. THE CONTROL IS THE SAME SCENE WITH THE THREE
	 * OTHER STATS AND NOT THE ONE PROBED; with all four, the reading named moves.
	 *
	 * WHAT THIS DOES NOT REACH. The roll below 100, the quarter second, the refresh, the length and the taunt's rules:
	 * `Cataclysm.SetBonus.Warlord6.`.
	 */
	void ProbeWarhound(FAutomationTestBase& Test, const TCHAR* Probed)
	{
		TMap<FName, float> All;
		All.Add(FName(ACataclysmMinion::WarhoundChanceStat), 100.0f);
		All.Add(FName(ACataclysmMinion::WarhoundSecondsStat), 10.0f);
		All.Add(FName(ACataclysmMinion::WarhoundArmourPercentStat), 20.0f);
		All.Add(FName(ACataclysmMinion::WarhoundTauntSecondsStat), 3.0f);
		TMap<FName, float> Less = All;
		Less.Remove(FName(Probed));

		const FWarhoundProbeOutcome Without = WarhoundWith(Test, Less);
		const FWarhoundProbeOutcome With = WarhoundWith(Test, All);
		const FString Name(Probed);
		if (Name == ACataclysmMinion::WarhoundChanceStat || Name == ACataclysmMinion::WarhoundSecondsStat)
		{
			Test.TestFalse(*FString::Printf(TEXT("control: with no %s a blow taken summons no Warhound"), *Name),
						   Without.bSummoned);
			Test.TestTrue(*FString::Printf(TEXT("with %s a blow taken summons one, so ACataclysmMinion really reads "
												"it"), *Name),
						  With.bSummoned);
		}
		else if (Name == ACataclysmMinion::WarhoundArmourPercentStat)
		{
			Test.TestEqual(TEXT("control: with no warhound_percent_of_armor the Warhound's swing deals nothing"),
						   Without.Dealt, 0.0f, 0.01f);
			Test.TestEqual(TEXT("with warhound_percent_of_armor at 20 it deals a fifth of the wearer's 1000 armour, so "
								"ACataclysmMinion::WarhoundBlow really reads it"),
						   With.Dealt, 200.0f, 0.5f);
		}
		else
		{
			Test.TestFalse(TEXT("control: with no warhound_taunt_seconds the Warhound's hit taunts nobody"),
						   Without.bTaunted);
			Test.TestTrue(TEXT("with warhound_taunt_seconds at 3 the enemy struck is taunted by it, so "
							   "ACataclysmMinion::AttackTarget really reads it"),
						  With.bTaunted);
		}
	}

	/**
	 * One beat of Brute's Heart's taunt aura, for the four probes below: a wearer holding `Stats`, a real creature of
	 * the players' side at 40% of its health, and an enemy of the monsters' side 3 m off. Whether that one step leaves
	 * the enemy taunted by the wearer. The probes compare all four aura stats with the same three less the one probed.
	 */
	bool TauntAuraTauntsWith(FAutomationTestBase& Test, const TMap<FName, float>& Stats)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmEnemyCharacter* Wearer =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		ACataclysmEnemyCharacter* Enemy =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(3 * M, 0, 0), FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("set-up: a wearer"), Wearer)
			|| !Test.TestNotNull(TEXT("set-up: an enemy 3 m off"), Enemy))
		{
			return false;
		}
		Wearer->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		Wearer->SetHealth(100000.0f);
		Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Enemy->SetHealth(100000.0f);
		Enemy->GetAbilitySystemComponent()->SetNumericAttributeBase(
			UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(), 0.0f);

		UAbilitySystemComponent* Its = Wearer->GetAbilitySystemComponent();
		Its->SetNumericAttributeBase(Vital::GetHealthAttribute(), 40000.0f);
		GrantFlats(Wearer, Stats);
		UCataclysmTauntAura::Step(Wearer);
		return UCataclysmTaunt::TaunterOf(Enemy) == Wearer;
	}

	/**
	 * The four taunt aura stats, each read by `UCataclysmTauntAura::StatOf` from `Step`. Ruled 2026-10-17 (#6) and
	 * 2026-10-18, for Brute's Heart's six-piece. THE CONTROL IS THE SAME SCENE WITH THE THREE OTHER STATS AND NOT THE
	 * ONE PROBED; with all four, the enemy is taunted.
	 *
	 * WHAT THIS DOES NOT REACH. The share's edge, the interval, the radius's edge, the taunt's seconds, a boss and
	 * another taunter: `Cataclysm.SetBonus.Brute6.`.
	 */
	void ProbeTauntAura(FAutomationTestBase& Test, const TCHAR* Probed)
	{
		TMap<FName, float> All;
		All.Add(FName(UCataclysmTauntAura::BelowHealthPercentStat), 50.0f);
		All.Add(FName(UCataclysmTauntAura::EverySecondsStat), 1.0f);
		All.Add(FName(UCataclysmTauntAura::RadiusMetresStat), 5.0f);
		All.Add(FName(UCataclysmTauntAura::TauntSecondsStat), 3.0f);
		TMap<FName, float> Less = All;
		Less.Remove(FName(Probed));

		const bool bWithout = TauntAuraTauntsWith(Test, Less);
		const bool bWith = TauntAuraTauntsWith(Test, All);
		const FString Name(Probed);
		Test.TestFalse(*FString::Printf(TEXT("control: with no %s the wearer below half health taunts nobody"), *Name),
					   bWithout);
		Test.TestTrue(*FString::Printf(TEXT("with %s the enemy 3 m off is taunted by the wearer, so "
											"UCataclysmTauntAura::Step really reads it"), *Name),
					  bWith);
	}

	/**
	 * `tyrants_minion_casts_ultimate_every_seconds`, read off the commander with no tags by
	 * `ACataclysmMinion::TyrantsUltimateSecondsBetweenCasts`, which `TyrantsMinionStep` and
	 * `CastPlayersUltimateFromHere` ask. Ruled 2026-10-17 (#7) and 2026-10-18 (T1-T7), for Tyrant's Chains' ten-piece.
	 * ONE SUMMONER, whose Tyrant's Minion is summoned by the six-piece's own call. THE CONTROL IS THE SAME MINION
	 * BEFORE THE STAT IS GRANTED: its seconds are nought. Granted at a flat 3, they are 3.
	 *
	 * WHAT THIS DOES NOT REACH. The cast, its clock, its aim and its pricing: `Cataclysm.SetBonus.Tyrant10.`.
	 */
	void ProbeTyrantsMinionCastsUltimateEverySeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Summoner(World, FVector::ZeroVector);
		GrantFlat(Summoner.Actor, ACataclysmMinion::TyrantsMinionSecondsStat, 10.0f);
		ACataclysmMinion* Tyrants =
			ACataclysmMinion::SummonTyrantsMinion(Summoner.Actor, /*bLostWasTyrantsMinion=*/false, FVector(2 * M, 0, 0));
		if (!Test.TestNotNull(TEXT("set-up: a Tyrant's Minion"), Tyrants))
		{
			return;
		}
		ON_SCOPE_EXIT
		{
			if (IsValid(Tyrants))
			{
				Tyrants->Destroy();
			}
		};

		Test.TestEqual(TEXT("control: with no such stat a Tyrant's Minion's seconds between casts are nought"),
					   Tyrants->TyrantsUltimateSecondsBetweenCasts(), 0.0f, 0.0001f);
		GrantFlats(Summoner.Actor, {{FName(ACataclysmMinion::TyrantsMinionSecondsStat), 10.0f},
									{FName(ACataclysmMinion::TyrantsMinionCastsUltimateEverySecondsStat), 3.0f}});
		Test.TestEqual(TEXT("with tyrants_minion_casts_ultimate_every_seconds at 3 they are 3, so "
							"ACataclysmMinion::TyrantsUltimateSecondsBetweenCasts really reads it"),
					   Tyrants->TyrantsUltimateSecondsBetweenCasts(), 3.0f, 0.0001f);
	}

	/** How many Souls lie in `World`, counted by class. */
	int32 ProbeReaperSoulsIn(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmReaperSoul> It(World); It; ++It)
		{
			Count += IsValid(*It) ? 1 : 0;
		}
		return Count;
	}

	/**
	 * `minion_death_leaves_soul`, read by `ACataclysmReaperSoul::LeaveFor` off the commander from the death hook. Ruled
	 * 2026-10-18, for Reaper's Embrace's six-piece. ONE SUMMONER. THE CONTROL IS AN IMP OF ITS DYING BEFORE THE STAT IS
	 * GRANTED: no Soul lies anywhere. Granted at a flat 1, a second imp's death leaves one.
	 *
	 * WHAT THIS DOES NOT REACH. Which deaths, the reach, the taker, the event and the floor: `Cataclysm.SetBonus.Reaper6.`.
	 */
	void ProbeMinionDeathLeavesSoul(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Summoner(World, FVector::ZeroVector);
		ACataclysmMinion* First = ImpToldItsExplosion(Test, Summoner.Actor, FVector(2 * M, 0, 0));
		ACataclysmMinion* Second = ImpToldItsExplosion(Test, Summoner.Actor, FVector(0, 2 * M, 0));
		if (!First || !Second)
		{
			return;
		}

		KillMinion(First);
		Test.TestEqual(TEXT("control: with no such stat an imp's death leaves no Soul"), ProbeReaperSoulsIn(World), 0);

		GrantFlat(Summoner.Actor, ACataclysmReaperSoul::MinionDeathLeavesSoulStat, 1.0f);
		KillMinion(Second);
		Test.TestEqual(TEXT("with minion_death_leaves_soul at 1 an imp's death leaves one, so "
							"ACataclysmReaperSoul::LeaveFor really reads it"),
					   ProbeReaperSoulsIn(World), 1);
	}

	/**
	 * `cull_percent_per_soul_strike_stack`, read off the wearer with no tags by
	 * `UCataclysmAbilitySystemComponent::CullSharePercentAgainst`. Ruled 2026-10-19, for Reaper's Embrace's ten-piece.
	 * ONE WEARER holding two stacks of an own-stack grant on `soul_picked_up`, and a Common creature of the monsters'
	 * side 2 m off. THE CONTROL IS THE SAME STACKS BEFORE THE STAT IS GRANTED: the share against the creature is
	 * nought. Granted at a flat 5, it is 10.
	 *
	 * WHAT THIS DOES NOT REACH. A hit, the rarity caps, the kill and the spawn: `Cataclysm.SetBonus.Reaper10.`.
	 */
	void ProbeCullPercentPerSoulStrikeStack(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Wearer(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Creature = World->SpawnActor<ACataclysmEnemyCharacter>(FVector(2 * M, 0, 0),
																						  FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("set-up: a creature"), Creature))
		{
			return;
		}
		Creature->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));

		FCataclysmPoolAction SoulStrike;
		SoulStrike.Event = FName(UCataclysmAbilitySystemComponent::SoulPickedUpEvent);
		SoulStrike.StackKey = FName(TEXT("Probe:soul_strike"));
		SoulStrike.TriggerKey = SoulStrike.StackKey;
		SoulStrike.StackSeconds = 60.0f;
		SoulStrike.StackCap = 10;
		Wearer.AbilitySystem->SetPoolActions({SoulStrike});
		Wearer.AbilitySystem->ActOnEvent(FName(UCataclysmAbilitySystemComponent::SoulPickedUpEvent));
		Wearer.AbilitySystem->ActOnEvent(FName(UCataclysmAbilitySystemComponent::SoulPickedUpEvent));
		if (!Test.TestEqual(TEXT("set-up: two stacks of Soul Strike"), Wearer.AbilitySystem->SoulStrikeStacksHeld(), 2))
		{
			return;
		}

		Test.TestEqual(TEXT("control: with no such stat two stacks cull nothing"),
					   Wearer.AbilitySystem->CullSharePercentAgainst(Creature), 0.0f, 0.0001f);
		GrantFlat(Wearer.Actor, UCataclysmAbilitySystemComponent::CullPercentPerSoulStrikeStackStat, 5.0f);
		Test.TestEqual(TEXT("with cull_percent_per_soul_strike_stack at 5 two stacks cull below 10%, so "
							"UCataclysmAbilitySystemComponent::CullSharePercentAgainst really reads it"),
					   Wearer.AbilitySystem->CullSharePercentAgainst(Creature), 10.0f, 0.0001f);
	}

	/**
	 * `minion_kill_spawns_minion`, read off the killer with no tags by `UCataclysmSummonSkill::SpawnOneAtAKill`. Ruled
	 * 2026-10-19, for Reaper's Embrace's ten-piece. ONE SUMMONER holding Summon Imp. THE CONTROL IS A KILL'S CALL BEFORE
	 * THE STAT IS GRANTED: nothing is spawned. Granted at a flat 1, the same call spawns one of the skill's imps.
	 *
	 * WHAT THIS DOES NOT REACH. Which kills, the cap and the place: `Cataclysm.SetBonus.Reaper10.`.
	 */
	void ProbeMinionKillSpawnsMinion(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Summoner(World, FVector::ZeroVector);
		const FGameplayAbilitySpecHandle Handle = Summoner.AbilitySystem->GiveAbilityInSlot(
			UCataclysmSummonSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/100, Summoner.Actor);
		FGameplayAbilitySpec* Spec = Summoner.AbilitySystem->FindAbilitySpecFromHandle(Handle);
		UCataclysmSummonSkill* Skill = Spec ? Cast<UCataclysmSummonSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Test.TestNotNull(TEXT("set-up: a summon skill"), Skill))
		{
			return;
		}
		Skill->SkillName = TEXT("Summon Imp");
		Skill->Params = UCataclysmSkillShapes::ParseParams(
			TEXT("Count=1; Duration=20; Radius=3; Minions=Imp:1"));

		ACataclysmMinion* Unflagged = UCataclysmSummonSkill::SpawnOneAtAKill(Summoner.Actor, FVector(2 * M, 0, 0));
		Test.TestNull(TEXT("control: with no such stat a kill spawns nothing"), Unflagged);
		GrantFlat(Summoner.Actor, UCataclysmSummonSkill::KillSpawnsMinionStat, 1.0f);
		ACataclysmMinion* Spawned = UCataclysmSummonSkill::SpawnOneAtAKill(Summoner.Actor, FVector(0, 2 * M, 0));
		ON_SCOPE_EXIT
		{
			for (ACataclysmMinion* Each : {Unflagged, Spawned})
			{
				if (IsValid(Each))
				{
					Each->Destroy();
				}
			}
		};
		Test.TestTrue(TEXT("with minion_kill_spawns_minion at 1 a kill spawns one of the skill's imps, so "
						   "UCataclysmSummonSkill::SpawnOneAtAKill really reads it"),
					  IsValid(Spawned) && Skill->LivingMinionCount() == 1);
	}

	/** A curser with room in its pool for many imps, for the two Ritualist probes below. */
	void GiveRoomForImps(FScopedSwinger& Who)
	{
		Who.Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
		Who.Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
	}

	/**
	 * `curse_death_extra_imps`, read off the curser with no tags by `UCataclysmRisenImps::RiseOnDeath`. Open Channel,
	 * the demonic tree rework of 2026-11-24. ONE CURSER HOLDING THE RISEN-IMP RULE, laying Shred on two victims. THE
	 * CONTROL IS THE FIRST DEATH, BEFORE THE STAT IS GRANTED: one imp rises. Granted at a flat 1, the second death raises
	 * two.
	 *
	 * WHAT THIS DOES NOT REACH. Where they stand and the pool refusing the second: `Cataclysm.OpenChannel.`.
	 */
	void ProbeCurseDeathExtraImps(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Curser(World, FVector::ZeroVector);
		GiveRoomForImps(Curser);
		FScopedFighter First(World, /*AttackDamage=*/0.0f);
		FScopedFighter Second(World, /*AttackDamage=*/0.0f);
		GrantFlats(Curser.Actor, {{FName(UCataclysmRisenImps::RisesStat), 1.0f}});

		const FGameplayTag Shred = FGameplayTag::RequestGameplayTag(
			FName(TEXT("Status.Debuff.Shred")), /*ErrorIfNotFound=*/false);
		if (!Test.TestTrue(TEXT("curse_death_extra_imps: set-up, Shred on the first"),
				UCataclysmSkillEffects::ApplyTagForDuration(Curser.Actor, First.Actor, Shred, 10.0f))
			|| !Test.TestTrue(TEXT("curse_death_extra_imps: set-up, and on the second"),
				UCataclysmSkillEffects::ApplyTagForDuration(Curser.Actor, Second.Actor, Shred, 10.0f)))
		{
			return;
		}

		UCataclysmRisenImps::RiseOnDeath(First.Actor);
		const int32 AfterOne = UCataclysmCommand::MinionsOfTypeCommandedBy(Curser.Actor, TEXT("Imp")).Num();
		Test.TestEqual(TEXT("control: with no curse_death_extra_imps a cursed death raises one imp"), AfterOne, 1);

		GrantFlats(Curser.Actor, {{FName(UCataclysmRisenImps::RisesStat), 1.0f},
								  {FName(UCataclysmRisenImps::ExtraImpsStat), 1.0f}});
		UCataclysmRisenImps::RiseOnDeath(Second.Actor);
		Test.TestEqual(TEXT("with curse_death_extra_imps at 1 the next cursed death raises two, so "
							"UCataclysmRisenImps::RiseOnDeath really reads it"),
					   UCataclysmCommand::MinionsOfTypeCommandedBy(Curser.Actor, TEXT("Imp")).Num() - AfterOne, 2);
	}

	/**
	 * `energy_shield_on_minion_death_percent`, read off the commander with no tags by
	 * `UCataclysmRegeneration::GiveShieldOnMinionDeath`. Warded Flesh, the demonic tree rework of 2026-11-24. ONE
	 * COMMANDER WITH 1000 MAXIMUM ENERGY SHIELD AND NONE HELD. THE CONTROL IS THE CALL BEFORE THE STAT IS GRANTED: no
	 * shield. Granted at a flat 10, the same call gives 100.
	 *
	 * WHAT THIS DOES NOT REACH. That a real death of a real minion calls it: `Cataclysm.WardedFlesh.`.
	 */
	void ProbeShieldOnMinionDeath(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Commander(World, FVector::ZeroVector);
		Commander.Set(Vital::GetMaxEnergyShieldAttribute(), 1000.0f);
		Commander.Set(Vital::GetEnergyShieldAttribute(), 0.0f);

		Test.TestEqual(TEXT("control: with no energy_shield_on_minion_death_percent a minion's death gives no shield"),
					   UCataclysmRegeneration::GiveShieldOnMinionDeath(Commander.Actor), 0.0f, 0.001f);
		GrantFlat(Commander.Actor, UCataclysmRegeneration::ShieldOnMinionDeathStat, 10.0f);
		Test.TestEqual(TEXT("with energy_shield_on_minion_death_percent at 10 a minion's death gives a tenth of 1000, "
							"so UCataclysmRegeneration::GiveShieldOnMinionDeath really reads it"),
					   UCataclysmRegeneration::GiveShieldOnMinionDeath(Commander.Actor), 100.0f, 0.01f);
	}

	/**
	 * `minion_lifetime_renewed_every_seconds`, read off the summoner with no tags by
	 * `ACataclysmMinion::RenewLifetimeIfRekindled`. Rekindled, the demonic tree rework of 2026-11-24. ONE SUMMONER AND
	 * ONE IMP OF A 20 SECOND LIFETIME. THE CONTROL IS THE ASK BEFORE THE STAT IS GRANTED: the imp is not kept. Granted at
	 * a flat 5, the same ask keeps it for its 20 seconds again.
	 *
	 * WHAT THIS DOES NOT REACH. The timer's own expiry, the five-second clock and the risen imp: `Cataclysm.Rekindled.`.
	 */
	void ProbeLifetimeRenewed(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Summoner(World, FVector::ZeroVector);
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Summoner.Actor, FVector(3 * M, 0, 0), /*Lifetime=*/20.0f,
														/*bBurns=*/false, TEXT("Imp"));
		if (!Test.TestNotNull(TEXT("minion_lifetime_renewed_every_seconds: an imp"), Imp))
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };

		Test.TestFalse(TEXT("control: with no minion_lifetime_renewed_every_seconds a minion whose time ran out is "
							"not kept"),
					   Imp->RenewLifetimeIfRekindled());
		GrantFlat(Summoner.Actor, ACataclysmMinion::LifetimeRenewedEverySecondsStat, 5.0f);
		Test.TestTrue(TEXT("with minion_lifetime_renewed_every_seconds at 5 it is kept, so "
						   "ACataclysmMinion::RenewLifetimeIfRekindled really reads it"),
					  Imp->RenewLifetimeIfRekindled());
		Test.TestEqual(TEXT("minion_lifetime_renewed_every_seconds: for its whole 20 seconds again"),
					   Imp->GetLifeSpan(), 20.0f, 0.01f);
	}

	/**
	 * `kill_summons_minion_where_it_fell`, read off the commander with no tags by
	 * `UCataclysmSummonSkill::SummonAtAKillFor`. The Swarm, the demonic tree rework of 2026-11-24. ONE COMMANDER HOLDING
	 * NO SUMMON SKILL, AND A DEAD ENEMY. THE CONTROL IS THE CALL BEFORE THE STAT IS GRANTED: nothing is summoned.
	 * Granted at a flat 1, the same call summons Summon Imp's kind where the enemy fell.
	 *
	 * WHAT THIS DOES NOT REACH. A minion's kill and a summon skill's kind: `Cataclysm.Swarm.`.
	 */
	void ProbeKillSummonsMinion(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedSwinger Commander(World, FVector::ZeroVector);
		GiveRoomForImps(Commander);
		ACataclysmEnemyCharacter* Enemy =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(5 * M, 0, 0), FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("kill_summons_minion_where_it_fell: an enemy"), Enemy))
		{
			return;
		}
		Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		ON_SCOPE_EXIT { if (IsValid(Enemy)) { Enemy->Destroy(); } };

		Test.TestNull(TEXT("control: with no kill_summons_minion_where_it_fell a kill summons nothing"),
					  UCataclysmSummonSkill::SummonAtAKillFor(Commander.Actor, Enemy, FVector(5 * M, 0, 0)));
		GrantFlat(Commander.Actor, UCataclysmSummonSkill::KillSummonsMinionStat, 1.0f);
		ACataclysmMinion* Summoned =
			UCataclysmSummonSkill::SummonAtAKillFor(Commander.Actor, Enemy, FVector(5 * M, 0, 0));
		Test.TestTrue(TEXT("with kill_summons_minion_where_it_fell at 1 the same kill summons an imp, so "
						   "UCataclysmSummonSkill::SummonAtAKillFor really reads it"),
					  IsValid(Summoned) && Summoned->TypeName == TEXT("Imp"));
	}

	/** What one temporal rift did, for the seven probes below. */
	struct FTimeLockRiftProbeOutcome
	{
		/** `SecondsUntilReady` after the first step: -1 when no clock was started. */
		float SecondsWhenArmed = -1.0f;
		/** Whether the step 30 s on placed a rift. */
		bool bPlaced = false;
		/** That rift's radius, in centimetres, and its whole length with the one enemy caught. */
		float RadiusCm = 0.0f;
		float LengthSeconds = 0.0f;
		/** Whether the enemy was stunned, and what its blows are multiplied by. */
		bool bStunned = false;
		float Multiplier = 1.0f;
	};

	/**
	 * One wearer holding `Stats`, an enemy 3 m off: one step, 30 s, one step. The probes below compare all seven rift
	 * stats with the same six less the one probed. THE SECONDS PER ENEMY ARE 8 HERE AND NOT THE RULED 1, so that one
	 * enemy caught takes the length past the most of 10: the base of 5 and 8 make 13.
	 */
	FTimeLockRiftProbeOutcome TimeLockRiftWith(FAutomationTestBase& Test, const TMap<FName, float>& Stats)
	{
		FTimeLockRiftProbeOutcome Outcome;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return Outcome;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Wearer(World, /*AttackDamage=*/0.0f);
		ACataclysmEnemyCharacter* Enemy =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(3 * M, 0, 0), FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("set-up: an enemy 3 m off"), Enemy))
		{
			return Outcome;
		}
		Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));

		GrantFlats(Wearer.Actor, Stats);
		UCataclysmTimeLockRift::Step(Wearer.Actor);
		Outcome.SecondsWhenArmed = UCataclysmTimeLockRift::SecondsUntilReady(Wearer.AbilitySystem);

		World->TimeSeconds += 30.0f;
		UCataclysmTimeLockRift::Step(Wearer.Actor);
		const ACataclysmGroundZone* Rift = UCataclysmTimeLockRift::RiftOf(Wearer.AbilitySystem);
		Outcome.bPlaced = Rift != nullptr;
		Outcome.RadiusCm = Rift ? Rift->RadiusCm : 0.0f;
		Outcome.LengthSeconds = UCataclysmTimeLockRift::RiftLengthSeconds(Wearer.AbilitySystem);
		Outcome.bStunned = UCataclysmSkillEffects::HasTag(Enemy, UCataclysmSkillEffects::StunnedTag());
		Outcome.Multiplier = UCataclysmDamageTakenMultiplier::On(Enemy->GetAbilitySystemComponent());
		return Outcome;
	}

	/**
	 * The seven temporal rift stats, each read by `UCataclysmTimeLockRift::StatOf` from `Step`. Ruled 2026-10-08,
	 * 2026-10-17 (#10) and 2026-10-19 (K1-K9), for Chronomancer's Time-Lock's ten-piece. THE CONTROL IS THE SAME SCENE
	 * WITH THE SIX OTHER STATS AND NOT THE ONE PROBED; with all seven, the reading named moves.
	 *
	 * WHAT THIS DOES NOT REACH. Waiting with no enemy near, an enemy walking in, once per rift, a boss, the blows the
	 * multiplier reaches, the drawing: `Cataclysm.SetBonus.Chrono10.`.
	 */
	void ProbeTimeLockRift(FAutomationTestBase& Test, const TCHAR* Probed)
	{
		TMap<FName, float> All;
		All.Add(FName(UCataclysmTimeLockRift::EverySecondsStat), 30.0f);
		All.Add(FName(UCataclysmTimeLockRift::RadiusMetresStat), 5.0f);
		All.Add(FName(UCataclysmTimeLockRift::BaseSecondsStat), 5.0f);
		All.Add(FName(UCataclysmTimeLockRift::SecondsPerEnemyStat), 8.0f);
		All.Add(FName(UCataclysmTimeLockRift::MostSecondsStat), 10.0f);
		All.Add(FName(UCataclysmTimeLockRift::StunSecondsStat), 5.0f);
		All.Add(FName(UCataclysmTimeLockRift::DamageTakenMorePercentStat), 500.0f);
		TMap<FName, float> Less = All;
		Less.Remove(FName(Probed));

		const FTimeLockRiftProbeOutcome Without = TimeLockRiftWith(Test, Less);
		const FTimeLockRiftProbeOutcome With = TimeLockRiftWith(Test, All);
		const FString Name(Probed);
		if (Name == UCataclysmTimeLockRift::EverySecondsStat)
		{
			Test.TestEqual(TEXT("control: with no time_lock_rift_every_seconds no clock is started"),
						   Without.SecondsWhenArmed, -1.0f, 0.0001f);
			Test.TestEqual(TEXT("with time_lock_rift_every_seconds at 30 the rift is ready in 30 s, so "
								"UCataclysmTimeLockRift::Step really reads it"),
						   With.SecondsWhenArmed, 30.0f, 0.001f);
		}
		else if (Name == UCataclysmTimeLockRift::RadiusMetresStat)
		{
			Test.TestFalse(TEXT("control: with no time_lock_rift_radius_metres no rift is placed"), Without.bPlaced);
			Test.TestEqual(TEXT("with time_lock_rift_radius_metres at 5 a rift of 5 m is placed, so "
								"UCataclysmTimeLockRift::Step really reads it"),
						   With.RadiusCm, 500.0f, 0.01f);
		}
		else if (Name == UCataclysmTimeLockRift::BaseSecondsStat)
		{
			Test.TestFalse(TEXT("control: with no time_lock_rift_seconds no rift is placed"), Without.bPlaced);
			Test.TestTrue(TEXT("with time_lock_rift_seconds at 5 a rift is placed, so UCataclysmTimeLockRift::Step "
							   "really reads it"),
						  With.bPlaced);
		}
		else if (Name == UCataclysmTimeLockRift::SecondsPerEnemyStat)
		{
			Test.TestEqual(TEXT("control: with no time_lock_rift_seconds_per_enemy the rift lasts its base 5 s"),
						   Without.LengthSeconds, 5.0f, 0.001f);
			Test.TestEqual(TEXT("with time_lock_rift_seconds_per_enemy at 8 one enemy caught takes it to the most of "
								"10 s, so UCataclysmTimeLockRift::Step really reads it"),
						   With.LengthSeconds, 10.0f, 0.001f);
		}
		else if (Name == UCataclysmTimeLockRift::MostSecondsStat)
		{
			Test.TestEqual(TEXT("control: with no time_lock_rift_most_seconds one enemy caught makes it 13 s"),
						   Without.LengthSeconds, 13.0f, 0.001f);
			Test.TestEqual(TEXT("with time_lock_rift_most_seconds at 10 it is held to 10 s, so "
								"UCataclysmTimeLockRift::Step really reads it"),
						   With.LengthSeconds, 10.0f, 0.001f);
		}
		else if (Name == UCataclysmTimeLockRift::StunSecondsStat)
		{
			Test.TestFalse(TEXT("control: with no time_lock_rift_stun_seconds the enemy caught is not stunned"),
						   Without.bStunned);
			Test.TestTrue(TEXT("with time_lock_rift_stun_seconds at 5 it is, so UCataclysmTimeLockRift::Step really "
							   "reads it"),
						  With.bStunned);
		}
		else
		{
			Test.TestEqual(TEXT("control: with no time_lock_rift_damage_taken_more_percent the frozen enemy takes "
								"its blows once over"),
						   Without.Multiplier, 1.0f, 0.0001f);
			Test.TestEqual(TEXT("with time_lock_rift_damage_taken_more_percent at 500 it takes them six times over, "
								"so UCataclysmTimeLockRift::Step really reads it"),
						   With.Multiplier, 6.0f, 0.0001f);
		}
	}

	/**
	 * `ally_buffs_refused`, read off the RECEIVER by `UCataclysmAbilitySystemComponent::RefusesBuffsFromAllies`, which
	 * `UCataclysmSharedBuffs::Step` asks of each ally before it gives a copy. Ruled 2026-10-19, for "You cannot benefit
	 * from buffs applied by allies". A player wearing `nearby_allies_more_damage` at 10 steps once with two allies of
	 * the players' side within 5 m: the plain one is given 10 More (the control) and the one holding the flag at a
	 * flat 1 is given nothing.
	 *
	 * STANDING: the wearer at the origin, the plain ally 2 m along X and the holder 3 m along Y, 3.6 m apart.
	 *
	 * WHAT THIS DOES NOT REACH. The aura's two passes, the take-backs and a refusing giver: `Cataclysm.AllyBuffsRefused.`.
	 */
	void ProbeAllyBuffsRefused(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmPlayerCharacter* Wearer = SpawnPotionHolder(World);
		ACataclysmEnemyCharacter* Plain = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(2 * M, 0.0f, 0.0f), FRotator::ZeroRotator);
		ACataclysmEnemyCharacter* Holder = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(0.0f, 3 * M, 0.0f), FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("set-up: a wearer"), Wearer) || !Test.TestNotNull(TEXT("set-up: a plain ally"), Plain)
			|| !Test.TestNotNull(TEXT("set-up: an ally holding the flag"), Holder))
		{
			return;
		}
		Plain->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		Holder->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		GrantFlat(Wearer, UCataclysmAbilitySystemComponent::NearbyAlliesMoreDamageStat, 10.0f);
		GrantFlat(Holder, UCataclysmAbilitySystemComponent::AllyBuffsRefusedStat, 1.0f);

		UCataclysmSharedBuffs::Step(Wearer);
		const UCataclysmAbilitySystemComponent* PlainSystem =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Plain));
		const UCataclysmAbilitySystemComponent* HolderSystem =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Holder));
		if (!Test.TestNotNull(TEXT("set-up: the plain ally's ability system"), PlainSystem)
			|| !Test.TestNotNull(TEXT("set-up: the holder's ability system"), HolderSystem))
		{
			return;
		}
		Test.TestEqual(TEXT("control: the plain ally within 5 m is given the wearer's copy"),
					   PlainSystem->GetStatModifiers().Num(), 1);
		Test.TestEqual(TEXT("the ally holding ally_buffs_refused at 1 is given none, so RefusesBuffsFromAllies really "
							"reads it"),
					   HolderSystem->GetStatModifiers().Num(), 0);
	}

	/**
	 * `deployable_blasts_strike_self`, read off the wearer with no tags by `UCataclysmDeployableSelfBlast::HeldBy`,
	 * which every one of the five places a deployable's blast is struck asks before it looks for the wearer. Ruled
	 * 2026-10-19 (B1-B6), for "Your deployables and traps deal full damage to you if you are within their blast radius".
	 * THE CONTROL IS THE SAME FIGHTER BEFORE THE STAT IS GRANTED: it does not hold the flag. Granted at a flat 1, it does.
	 *
	 * WHAT THIS DOES NOT REACH. A deployable, a blast, who is inside it and what the blow raises:
	 * `Cataclysm.DeployableSelfBlast.` in `CataclysmDeployableSelfBlastTests.cpp`.
	 */
	void ProbeDeployableBlastsStrikeSelf(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		Test.TestFalse(TEXT("control: with no deployable_blasts_strike_self the fighter does not hold the flag"),
					   UCataclysmDeployableSelfBlast::HeldBy(Fighter.Actor));
		GrantFlat(Fighter.Actor, UCataclysmDeployableSelfBlast::FlagStat, 1.0f);
		Test.TestTrue(TEXT("with deployable_blasts_strike_self at 1 it does, so UCataclysmDeployableSelfBlast::HeldBy "
						   "really reads it"),
					  UCataclysmDeployableSelfBlast::HeldBy(Fighter.Actor));
	}

	/**
	 * `skill_slot_is_a_trap`, read by `UCataclysmAbilitySystemComponent::SlotIsASkillTrap` with the slot's skill tags,
	 * which a slot's press, a trap's step and the skill bar ask. Ruled 2026-10-19, for "Your heavy attack ... special
	 * ability ... ultimate ability is converted into a placeable trap". ONE PLAYER CHARACTER. THE CONTROL IS THE SAME
	 * CHARACTER BEFORE THE STAT IS GRANTED: its Heavy slot is not converted and a press of the Heavy key is left to the
	 * skill. Granted at a flat 1, the slot is converted and the press is the trap's.
	 *
	 * WHAT THIS DOES NOT REACH. The trap, its arming, its trigger, its cast and what the press pays: `Cataclysm.Traps.`
	 * in `CataclysmSkillTrapTests.cpp`. The press answers true here whether or not `DT_MinionTypes` holds the `SkillTrap`
	 * row.
	 */
	void ProbeSkillSlotIsATrap(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		ACataclysmPlayerCharacter* Player = SpawnPotionHolder(World);
		UCataclysmAbilitySystemComponent* System = Player
			? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player))
			: nullptr;
		if (!Test.TestNotNull(TEXT("set-up: a player character with an ability system"), System))
		{
			return;
		}
		const FGameplayTag HeavyKey = CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Heavy);
		Test.TestFalse(TEXT("control: a character holding no such row has its Heavy slot unconverted to a trap"),
					   System->SlotIsASkillTrap(ECataclysmAbilitySlot::Heavy));
		Test.TestFalse(TEXT("control: and a press of the Heavy key is left to the skill"),
					   System->PressOfASkillTrapSlot(HeavyKey));
		System->ReleaseOfASkillTrapSlot(HeavyKey);

		GrantFlat(Player, UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat, 1.0f);
		Test.TestTrue(TEXT("with skill_slot_is_a_trap at 1 the Heavy slot is converted, so SlotIsASkillTrap really "
						   "reads it"),
					  System->SlotIsASkillTrap(ECataclysmAbilitySlot::Heavy));
		Test.TestTrue(TEXT("and a press of the Heavy key is taken by the trap"), System->PressOfASkillTrapSlot(HeavyKey));
		System->ReleaseOfASkillTrapSlot(HeavyKey);
	}

	/**
	 * `trap_arming_speed` and `trap_trigger_radius`, increases read off the player with a trap's type tags by
	 * `ACataclysmMinion::SkillTrapArmingSecondsFor` and `SkillTrapTriggerRadiusCmFor`, which a placing and a trap's step
	 * ask. Ruled 2026-10-19 (M3, M4). ONE FIGHTER, asked with `Type.Trap`. THE CONTROL IS THE SAME FIGHTER BEFORE THE
	 * STAT IS GRANTED: one second, or three metres. Granted at 100 increased, half the seconds, or twice the metres.
	 *
	 * WHAT THIS DOES NOT REACH. A trap arming or triggering by them: `Cataclysm.Traps.`.
	 */
	void ProbeTrapIncrease(FAutomationTestBase& Test, bool bArming)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		const FGameplayTagContainer TrapTags(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Trap")), /*ErrorIfNotFound=*/false));
		const auto Read = [&Fighter, &TrapTags, bArming]()
		{
			return bArming ? ACataclysmMinion::SkillTrapArmingSecondsFor(Fighter.Actor, TrapTags)
						   : ACataclysmMinion::SkillTrapTriggerRadiusCmFor(Fighter.Actor, TrapTags);
		};
		const float Plain = bArming ? ACataclysmMinion::SkillTrapArmSeconds : ACataclysmMinion::SkillTrapTriggerRadiusCm;
		Test.TestEqual(TEXT("control: with no row the trap's figure is the ruled one"), Read(), Plain, 0.0001f);
		Grant(Fighter.Actor, bArming ? ACataclysmMinion::TrapArmingSpeedStat : ACataclysmMinion::TrapTriggerRadiusStat,
			  100.0f);
		Test.TestEqual(*FString::Printf(TEXT("with %s at 100 increased it is %s, so the reader really reads it"),
										bArming ? TEXT("trap_arming_speed") : TEXT("trap_trigger_radius"),
										bArming ? TEXT("halved") : TEXT("doubled")),
					   Read(), bArming ? Plain * 0.5f : Plain * 2.0f, 0.0001f);
	}

	/**
	 * `traps_do_not_expire`, read off the player with `Type.Trap` by `ACataclysmMinion::SkillTrapsDoNotExpireFor`, which
	 * a placing asks. Ruled 2026-10-21 (traps layer 3, M2). ONE FIGHTER. THE CONTROL IS THE SAME FIGHTER BEFORE THE STAT
	 * IS GRANTED: a trap that expires. Granted at a flat 1, no expiry. Its sibling `trap_cap_bonus` (M1) went with the
	 * trap cap in branch B of issue #2787; `minion_reserve_percent_less` took its row and has its own probe.
	 *
	 * WHAT THIS DOES NOT REACH. A trap placed under it: `Cataclysm.Traps.`.
	 */
	void ProbeTrapExpiry(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		Test.TestFalse(TEXT("control: with no traps_do_not_expire a trap placed now expires"),
					   ACataclysmMinion::SkillTrapsDoNotExpireFor(Fighter.Actor));
		GrantFlat(Fighter.Actor, ACataclysmMinion::TrapsDoNotExpireStat, 1.0f);
		Test.TestTrue(TEXT("with traps_do_not_expire at 1 it does not, so SkillTrapsDoNotExpireFor really reads it"),
					  ACataclysmMinion::SkillTrapsDoNotExpireFor(Fighter.Actor));
	}

	/**
	 * `minion_reserve_percent_less`, read by `UCataclysmCommand::ReserveFor` with the kind's tags, which every minion,
	 * gadget and trap the player makes asks for its reserve. Issue #2787, branch B: it replaced `minion_cap_bonus` and
	 * `trap_cap_bonus` when the owner's ruling of 2026-11-20 removed the count caps. ONE FIGHTER. THE CONTROL IS THE SAME
	 * FIGHTER BEFORE THE STAT IS GRANTED: an imp's stated 10 is reserved whole. Granted at a flat 50, it is 5.
	 *
	 * WHAT THIS DOES NOT REACH. A minion made under it, the tags a row requires and the floor: `Cataclysm.NoCaps.`.
	 */
	void ProbeReservePercentLess(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		const FGameplayTagContainer ImpTags = ACataclysmMinion::TagsOfType(TEXT("Imp"));
		Test.TestEqual(TEXT("control: with no minion_reserve_percent_less an imp reserves its 10"),
					   UCataclysmCommand::ReserveFor(Fighter.Actor, 10.0f, ImpTags), 10.0f, 0.0001f);
		GrantFlat(Fighter.Actor, UCataclysmCommand::MinionReservePercentLessStat, 50.0f);
		Test.TestEqual(TEXT("with minion_reserve_percent_less at 50 it is 5, so ReserveFor really reads it"),
					   UCataclysmCommand::ReserveFor(Fighter.Actor, 10.0f, ImpTags), 5.0f, 0.0001f);
	}

	/**
	 * The three stats an aura's mana reserve is lowered by, each read by `UCataclysmCommand::ManaReserveFor`: ruled
	 * 2026-11-27 under the owner's choice "Reserve, don't drain". ONE FIGHTER. THE CONTROL IS THE SAME FIGHTER BEFORE
	 * THE STAT IS GRANTED: a stated 50 is reserved whole. Granted, `mana_reserve_reduction` flat 10 makes it 40,
	 * `mana_reserve_percent_less` flat 50 makes it 25, and `mana_reserve` More -50 makes it 25.
	 *
	 * WHAT THIS DOES NOT REACH. An aura switched on under them, the 75% cap and the floor: `Cataclysm.AuraReservation.`.
	 */
	void ProbeManaReserve(FAutomationTestBase& Test, const TCHAR* Stat, ECataclysmStatBucket Bucket, float Value,
						  float Expected)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Fighter.Actor));
		if (!Test.TestNotNull(TEXT("set-up: the fighter's ability system"), System))
		{
			return;
		}
		Test.TestEqual(*FString::Printf(TEXT("control: with no %s a stated 50 is reserved whole"), Stat),
					   UCataclysmCommand::ManaReserveFor(System, 50.0f, FGameplayTagContainer()), 50.0f, 0.0001f);
		GrantOne(System, Stat, Bucket, Value);
		Test.TestEqual(*FString::Printf(TEXT("with %s at %.0f it is %.0f, so ManaReserveFor really reads it"), Stat,
										Value, Expected),
					   UCataclysmCommand::ManaReserveFor(System, 50.0f, FGameplayTagContainer()), Expected, 0.0001f);
	}

	/**
	 * `reserved_fervour_spent_percent`, read by `UCataclysmCommand::HoldReserve`, which every minion, thrall, gadget and
	 * trap holds its reserve through: Bound Offering, the Death trees' slice C3b (2026-11-25). ONE FIGHTER. THE CONTROL IS
	 * THE SAME FIGHTER BEFORE THE STAT IS GRANTED: holding back 20 raises no spend. Granted at a flat 90, the same hold
	 * raises one, and the spend clock reads nought.
	 *
	 * WHAT THIS DOES NOT REACH. The amount of the spend and what reads it: `Cataclysm.SpendSized.`.
	 */
	void ProbeReservedFervourSpent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		ACataclysmEnemyCharacter* Follower =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(300.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("a follower"), Follower))
		{
			return;
		}
		UCataclysmCommand::HoldReserve(Fighter.Actor, Follower, 20.0f);
		Test.TestEqual(TEXT("control: with no reserved_fervour_spent_percent a hold raises no spend"),
					   Fighter.AbilitySystem->SecondsSinceFervourSpent(), -1.0f);
		GrantFlat(Fighter.Actor, UCataclysmCommand::ReservedFervourSpentPercentStat, 90.0f);
		UCataclysmCommand::HoldReserve(Fighter.Actor, Follower, 20.0f);
		Test.TestEqual(TEXT("with it at 90 the same hold is a spend, so HoldReserve really reads it"),
					   Fighter.AbilitySystem->SecondsSinceFervourSpent(), 0.0f, 0.001f);
	}

	/**
	 * `fervour_spent_returned_percent`, read by `UCataclysmAbilitySystemComponent::NoteFervourSpent`: Cinders Kept, the
	 * Death trees' slice C3c (2026-11-25). ONE FIGHTER. THE CONTROL IS THE SAME FIGHTER BEFORE THE STAT IS GRANTED: a
	 * spend of 50 leaves nothing to return. Granted at a flat 18, the same spend leaves 9.
	 *
	 * WHAT THIS DOES NOT REACH. The return arriving and its clamp: `Cataclysm.FervourPaid.`.
	 */
	void ProbeFervourSpentReturned(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		Fighter.AbilitySystem->NoteFervourSpent(50.0f);
		Test.TestEqual(TEXT("control: with no fervour_spent_returned_percent nothing waits to return"),
					   Fighter.AbilitySystem->FervourWaitingToReturn(), 0.0f);
		GrantFlat(Fighter.Actor, UCataclysmAbilitySystemComponent::FervourSpentReturnedPercentStat, 18.0f);
		Fighter.AbilitySystem->NoteFervourSpent(50.0f);
		Test.TestEqual(TEXT("with it at 18 a spend of 50 leaves 9, so NoteFervourSpent really reads it"),
					   Fighter.AbilitySystem->FervourWaitingToReturn(), 9.0f, 0.001f);
	}

	/**
	 * `fervour_lethal_save_every_seconds`, read by `UCataclysmAbilitySystemComponent::MaySaveLethalBlowWithFervour`, which
	 * the vital attribute set asks of a blow that would empty health: Phylactery, the Death trees' slice C3c. ONE FIGHTER,
	 * given a Fervour pool holding 60. THE CONTROL IS THE SAME FIGHTER BEFORE THE STAT IS GRANTED: no save is ready.
	 * Granted at a flat 60, one is.
	 *
	 * WHAT THIS DOES NOT REACH. The blow saved, the health left and the wait: `Cataclysm.FervourPaid.`.
	 */
	void ProbeFervourLethalSave(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		Fighter.AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Fighter.Actor));
		Fighter.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
		Fighter.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 60.0f);
		Test.TestFalse(TEXT("control: with no fervour_lethal_save_every_seconds no save is ready"),
					   Fighter.AbilitySystem->MaySaveLethalBlowWithFervour());
		GrantFlat(Fighter.Actor, UCataclysmAbilitySystemComponent::FervourLethalSaveEverySecondsStat, 60.0f);
		Test.TestTrue(TEXT("with it at 60 one is, so MaySaveLethalBlowWithFervour really reads it"),
					  Fighter.AbilitySystem->MaySaveLethalBlowWithFervour());
	}

	/**
	 * `movement_on_cooldown_fervour_cost`, read by `UCataclysmGameplayAbility::FervourToUseOnCooldown`, which a skill's
	 * cooldown check and its cooldown ask: Borrowed Step, the Death trees' slice C3c. ONE FIGHTER, with a strike on the
	 * movement key. THE CONTROL IS THE SAME FIGHTER BEFORE THE STAT IS GRANTED: nought. Granted at a flat 24, the skill
	 * answers 24.
	 *
	 * WHAT THIS DOES NOT REACH. A use made on cooldown and what it takes: `Cataclysm.FervourPaid.`.
	 */
	void ProbeMovementOnCooldownFervourCost(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		UCataclysmAbilitySystemComponent* System = Fighter.AbilitySystem;
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Movement, /*Level=*/100, Fighter.Actor);
		const FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Handle);
		const UCataclysmGameplayAbility* Step =
			Spec ? Cast<UCataclysmGameplayAbility>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Test.TestNotNull(TEXT("a skill on the movement key"), Step))
		{
			return;
		}
		Test.TestEqual(TEXT("control: with no movement_on_cooldown_fervour_cost it costs nothing on cooldown"),
					   Step->FervourToUseOnCooldown(System), 0.0f);
		GrantFlat(Fighter.Actor, UCataclysmGameplayAbility::MovementOnCooldownFervourCostStat, 24.0f);
		Test.TestEqual(TEXT("with it at 24 it costs 24, so FervourToUseOnCooldown really reads it"),
					   Step->FervourToUseOnCooldown(System), 24.0f, 0.001f);
	}

	/**
	 * `fervour_threshold_reduction`, read with no reading by `UCataclysmAbilitySystemComponent::FervourThresholdsReachedFor`
	 * while the conditions are filled: Generous Count, the Death trees' slice C3d (2026-11-25). ONE FIGHTER. THE CONTROL
	 * IS THE SAME FIGHTER BEFORE THE STAT IS GRANTED: 34 held reaches only the first threshold. Granted at a flat 6, the
	 * second too.
	 *
	 * WHAT THIS DOES NOT REACH. A row under a threshold being judged: `Cataclysm.FervourThreshold.`.
	 */
	void ProbeFervourThresholdReduction(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		Test.TestEqual(TEXT("control: with no fervour_threshold_reduction 34 reaches only the first"),
					   Fighter.AbilitySystem->FervourThresholdsReachedFor(34.0f, 200), 1);
		GrantFlat(Fighter.Actor, UCataclysmAbilitySystemComponent::FervourThresholdReductionStat, 6.0f);
		Test.TestEqual(TEXT("with it at 6 the second too, so FervourThresholdsReachedFor really reads it"),
					   Fighter.AbilitySystem->FervourThresholdsReachedFor(34.0f, 200), 3);
	}

	/**
	 * `cooldowns_recover_faster_percent`, read by `UCataclysmAbilitySystemComponent::FervourThresholdStep` on the
	 * regeneration step: the fourth Soul Collector vow's clause, the Death trees' slice C3d. ONE FIGHTER with a cooldown
	 * running. THE CONTROL IS THE SAME FIGHTER BEFORE THE STAT IS GRANTED: a step of a second takes nothing off. Granted at
	 * a flat 100, it takes a second off.
	 *
	 * WHAT THIS DOES NOT REACH. The clause's condition and a cooldown ending early: `Cataclysm.FervourThreshold.`.
	 */
	void ProbeCooldownsRecoverFaster(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		UCataclysmGameplayAbility::ApplyCooldownEffect(
			Fighter.AbilitySystem, UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Heavy), 10.0f);
		Test.TestEqual(TEXT("control: with no cooldowns_recover_faster_percent a step takes nothing off"),
					   Fighter.AbilitySystem->FervourThresholdStep(1.0f), 0.0f);
		GrantFlat(Fighter.Actor, UCataclysmAbilitySystemComponent::CooldownsRecoverFasterPercentStat, 100.0f);
		Test.TestEqual(TEXT("with it at 100 a step of a second takes a second off, so FervourThresholdStep reads it"),
					   Fighter.AbilitySystem->FervourThresholdStep(1.0f), 1.0f, 0.001f);
	}

	/**
	 * `reserved_fervour_counts_as_held_percent`, read with no reading by
	 * `UCataclysmAbilitySystemComponent::ReservedFervourCountedAsHeld`, which the conditions fill and Long Shadow's record
	 * ask: Chained Souls, the Death trees' slice C3e (2026-11-25). ONE FIGHTER. THE CONTROL IS THE SAME FIGHTER BEFORE THE
	 * STAT IS GRANTED: 20 held back counts as nothing held. Granted at a flat 48, as 9.6.
	 *
	 * WHAT THIS DOES NOT REACH. The readings that add the share: `Cataclysm.FervourCounted.`.
	 */
	void ProbeReservedFervourCountsAsHeld(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		Test.TestEqual(TEXT("control: with no reserved_fervour_counts_as_held_percent 20 held back counts as nothing"),
					   Fighter.AbilitySystem->ReservedFervourCountedAsHeld(20.0f), 0.0f);
		GrantFlat(Fighter.Actor, UCataclysmAbilitySystemComponent::ReservedFervourCountsAsHeldPercentStat, 48.0f);
		Test.TestEqual(TEXT("with it at 48, as 9.6, so ReservedFervourCountedAsHeld really reads it"),
					   Fighter.AbilitySystem->ReservedFervourCountedAsHeld(20.0f), 9.6f, 0.001f);
	}

	/**
	 * A fighter with a Fervour pool of 100 holding `Held`, and a strike on the Support key (whose slot has a cooldown
	 * of 4), for the Death finish slice A's four probes below. Null when the skill could not be given.
	 */
	UCataclysmStrikeSkill* FervourSpenderOn(FScopedFighter& Fighter, float Held)
	{
		Fighter.AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Fighter.Actor));
		Fighter.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
		Fighter.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Held);
		const FGameplayAbilitySpecHandle Handle = Fighter.AbilitySystem->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Support, /*Level=*/100, Fighter.Actor);
		const FGameplayAbilitySpec* Spec = Fighter.AbilitySystem->FindAbilitySpecFromHandle(Handle);
		return Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
	}

	/**
	 * `skill_fervour_spend`, read by `UCataclysmSkillTemplate::SpendSoulFuel`: Soul Fuel's 10 and Deeper Draw's 1 a
	 * point, the Death finish slice A (2026-11-26). ONE FIGHTER holding 30, with a strike on the Support key. THE CONTROL
	 * IS THE SAME FIGHTER BEFORE THE STAT IS GRANTED: nothing is spent. Granted at a flat 12, 12 is.
	 *
	 * WHAT THIS DOES NOT REACH. A use and what it buys: `Cataclysm.DeathFinishSoulCollector.`.
	 */
	void ProbeSkillFervourSpend(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		UCataclysmStrikeSkill* Skill = FervourSpenderOn(Fighter, /*Held=*/30.0f);
		if (!Test.TestNotNull(TEXT("a skill on the support key"), Skill))
		{
			return;
		}
		Test.TestEqual(TEXT("control: with no skill_fervour_spend a use spends nothing"),
					   Skill->SpendSoulFuel(Fighter.AbilitySystem), 0.0f);
		GrantFlat(Fighter.Actor, UCataclysmSkillTemplate::SkillFervourSpendStat, 12.0f);
		Test.TestEqual(TEXT("with it at 12 a use spends 12, so SpendSoulFuel really reads it"),
					   Skill->SpendSoulFuel(Fighter.AbilitySystem), 12.0f, 0.001f);
	}

	/**
	 * `damage_per_skill_fervour_spent`, read by `UCataclysmSkillTemplate::SoulFuelIncreasePercent`, which
	 * `CommitAndBegin` adds to a use's increases: Soul Fuel's damage, the Death finish slice A. ONE FIGHTER. THE CONTROL
	 * IS THE SAME FIGHTER BEFORE THE STAT IS GRANTED: 10 Fervour spent buy nothing. Granted at a flat 3, they buy 30%.
	 */
	void ProbeDamagePerSkillFervourSpent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		UCataclysmStrikeSkill* Skill = FervourSpenderOn(Fighter, /*Held=*/30.0f);
		if (!Test.TestNotNull(TEXT("a skill on the support key"), Skill))
		{
			return;
		}
		Test.TestEqual(TEXT("control: with no damage_per_skill_fervour_spent 10 spent buy nothing"),
					   Skill->SoulFuelIncreasePercent(Fighter.AbilitySystem, 10.0f), 0.0f);
		GrantFlat(Fighter.Actor, UCataclysmSkillTemplate::DamagePerSoulFuelFervourStat, 3.0f);
		Test.TestEqual(TEXT("with it at 3 they buy 30%, so SoulFuelIncreasePercent really reads it"),
					   Skill->SoulFuelIncreasePercent(Fighter.AbilitySystem, 10.0f), 30.0f, 0.001f);
	}

	/**
	 * `area_of_effect_per_five_fervour_spent`, read by `UCataclysmSkillTemplate::AreaOfEffectMultiplier`: Pyre, the
	 * Death finish slice A. ONE FIGHTER whose skill's last use spent 10 Fervour. THE CONTROL IS THE SAME FIGHTER BEFORE THE
	 * STAT IS GRANTED: its area is unchanged. Granted at a flat 25, two fives make it 1.5 times.
	 */
	void ProbeAreaPerFiveFervourSpent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		UCataclysmStrikeSkill* Skill = FervourSpenderOn(Fighter, /*Held=*/30.0f);
		if (!Test.TestNotNull(TEXT("a skill on the support key"), Skill))
		{
			return;
		}
		Skill->FervourSpentByThisUse = 10.0f;
		Test.TestEqual(TEXT("control: with no area_of_effect_per_five_fervour_spent the area is unchanged"),
					   Skill->AreaOfEffectMultiplier(), 1.0f, 0.001f);
		GrantFlat(Fighter.Actor, UCataclysmSkillTemplate::AreaPerFiveFervourSpentStat, 25.0f);
		Test.TestEqual(TEXT("with it at 25 and 10 spent, 1.5, so AreaOfEffectMultiplier really reads it"),
					   Skill->AreaOfEffectMultiplier(), 1.5f, 0.001f);
	}

	/**
	 * `spirit_volley_weapon_percent`, read by `UCataclysmFervour::LooseSpiritVolley` at a kill: Spirit Volley, the Death
	 * finish slice A. ONE FIGHTER and a body. THE CONTROL IS THE SAME FIGHTER BEFORE THE STAT IS GRANTED: a kill paying 3
	 * looses no spirit. Granted at a flat 30, it looses 3.
	 */
	void ProbeSpiritVolleyWeaponPercent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		const AActor* Body = World->SpawnActor<AActor>();
		if (!Test.TestNotNull(TEXT("a body"), Body))
		{
			return;
		}
		Test.TestEqual(TEXT("control: with no spirit_volley_weapon_percent a kill paying 3 looses none"),
					   UCataclysmFervour::LooseSpiritVolley(Fighter.AbilitySystem, Body, 3.0f), 0);
		GrantFlat(Fighter.Actor, UCataclysmFervour::SpiritVolleyWeaponPercentStat, 30.0f);
		Test.TestEqual(TEXT("with it at 30 the kill looses 3, so LooseSpiritVolley really reads it"),
					   UCataclysmFervour::LooseSpiritVolley(Fighter.AbilitySystem, Body, 3.0f), 3);
	}

	/**
	 * `health_restored_on_critical_kill`, read by `UCataclysmFervour::RestoreHealthOnCriticalKill`: the Shadow's Clean
	 * Kill, the Death trees' slice C4a (2026-11-25). ONE FIGHTER at half health. THE CONTROL IS THE SAME FIGHTER BEFORE
	 * THE STAT IS GRANTED: nothing is restored. Granted at a flat 4, 4% of its maximum.
	 */
	void ProbeHealthRestoredOnCriticalKill(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		const float Maximum = Fighter.AbilitySystem->GetNumericAttribute(Vital::GetMaxHealthAttribute());
		AtHealthShare(Fighter, 0.5f);
		Test.TestEqual(TEXT("control: with no health_restored_on_critical_kill nothing is restored"),
					   UCataclysmFervour::RestoreHealthOnCriticalKill(Fighter.AbilitySystem), 0.0f, 0.001f);
		GrantFlat(Fighter.Actor, UCataclysmFervour::HealthRestoredOnCriticalKillStat, 4.0f);
		Test.TestEqual(TEXT("with it at 4, 4% of the maximum, so RestoreHealthOnCriticalKill really reads it"),
					   UCataclysmFervour::RestoreHealthOnCriticalKill(Fighter.AbilitySystem), Maximum * 0.04f, 0.01f);
	}

	/** A fighter with an empty Fervour pool of 100, for the two probes on the hold before decay below. */
	void GiveFervourPool(FScopedFighter& Fighter)
	{
		Fighter.AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Fighter.Actor));
		Fighter.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
		Fighter.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);
	}

	/** One flat row on each named stat, and nothing else: for a probe needing two stats at once. */
	void GrantFlatLines(FScopedFighter& Fighter, const TArray<TPair<const TCHAR*, float>>& Flats)
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<const TCHAR*, float>& Flat : Flats)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::PassiveKeystone;
			Row.Value = Flat.Value;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Flat.Key));
			Line.Base = 0.0f;
			Line.Modifiers = {Row};
		}
		Fighter.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
	}

	/**
	 * `fervour_decay_floor_percent`, read by `UCataclysmFervour::KillDecayStep`: the Soul Collector's Miser's Grip, the
	 * Death trees' slice C6c (2026-11-25). A fighter that has never killed, holding 50 of 100, decaying 10 a second, given
	 * a 10 second step. THE CONTROL: with no floor it decays to 0. With a floor of 20, to 20.
	 */
	void ProbeMinionDamageLeechedToYou(FAutomationTestBase& Test)
	{
		// `minion_damage_leeched_to_you_percent`, read by `UCataclysmLeech::NoteMinionHit`: the Necromancer's Shared
		// Leech, the Death trees' slice C6d2 (2026-11-25). An Imp's blow takes 200. THE CONTROL: with no row its
		// summoner is paid nothing. With 5, one health payment of 10.
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
			Summoner.Actor, FVector(3.0f * M, 0, 0), /*Lifetime=*/20.0f, /*bBurns=*/false, TEXT("Imp"));
		UAbilitySystemComponent* ImpSystem = UCataclysmTargeting::AbilitySystemOf(Imp);
		if (!Test.TestNotNull(TEXT("minion_damage_leeched_to_you_percent: an Imp"), ImpSystem))
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
		UCataclysmLeech::NoteMinionHit(ImpSystem, 200.0f);
		const int32 WithNoRow = Summoner.AbilitySystem->GetLeechPayments().Num();
		GrantFlatLines(Summoner, {{UCataclysmLeech::MinionDamageLeechedStat, 5.0f}});
		UCataclysmLeech::NoteMinionHit(ImpSystem, 200.0f);
		const TArray<FCataclysmLeechPayment>& Paid = Summoner.AbilitySystem->GetLeechPayments();
		Test.TestEqual(TEXT("control: with no row the summoner is paid nothing"), WithNoRow, 0);
		if (Test.TestEqual(TEXT("with 5, one payment, so NoteMinionHit really reads it"), Paid.Num(), 1))
		{
			Test.TestTrue(TEXT("a health payment"), Paid[0].Pool == ECataclysmLeechPool::Health);
			Test.TestEqual(TEXT("of 5% of 200"), Paid[0].Remaining, 10.0f, 0.001f);
		}
	}

	void ProbeMinionCannotDieAboveHealthPercent(FAutomationTestBase& Test)
	{
		// `minion_cannot_die_above_health_percent`, read by `UCataclysmVitalAttributeSet::NotifyIfHealthReachedZero`:
		// the Necromancer's Eternal Army, the Death trees' slice C6d2 (2026-11-25). An Imp's health is written at
		// nought. THE CONTROL: with no row it dies. With 50 and its summoner at full health, it is left at 1.
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
		Summoner.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), TargetHealthPool);
		AtHealthShare(Summoner, 1.0f);
		const auto WrittenAtNought = [&Summoner, &Test](bool bWithTheRow, bool& bOutDead) -> float
		{
			if (bWithTheRow)
			{
				GrantFlatLines(Summoner, {{UCataclysmVitalAttributeSet::MinionCannotDieAboveHealthPercentStat, 50.0f}});
			}
			ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
				Summoner.Actor, FVector(3.0f * M, bWithTheRow ? 3.0f * M : 0.0f, 0), /*Lifetime=*/20.0f,
				/*bBurns=*/false, TEXT("Imp"));
			UAbilitySystemComponent* ImpSystem = UCataclysmTargeting::AbilitySystemOf(Imp);
			if (!Test.TestNotNull(TEXT("minion_cannot_die_above_health_percent: an Imp"), ImpSystem))
			{
				bOutDead = false;
				return -1.0f;
			}
			ImpSystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 0.0f);
			bOutDead = UCataclysmSkillEffects::IsDead(Imp);
			return ImpSystem->GetNumericAttribute(Vital::GetHealthAttribute());
		};
		bool bDeadWithNoRow = false;
		WrittenAtNought(false, bDeadWithNoRow);
		bool bDeadWithTheRow = true;
		const float LeftWithTheRow = WrittenAtNought(true, bDeadWithTheRow);
		Test.TestTrue(TEXT("control: with no row the Imp dies"), bDeadWithNoRow);
		Test.TestFalse(TEXT("with 50 and its summoner at full health it does not, so the notice really reads it"),
					   bDeadWithTheRow);
		Test.TestEqual(TEXT("and is left at 1 health"), LeftWithTheRow, 1.0f, 0.001f);
	}

	void ProbeMinionHealthPercentOfYoursPerOtherMinion(FAutomationTestBase& Test)
	{
		// `minion_health_percent_of_yours_per_other_minion`, read by `UCataclysmRegeneration::BoundBonesStep`: the
		// Necromancer's Bound Bones, the Death trees' slice C6d2 (2026-11-25). A summoner of 10,000 maximum health with
		// three Imps. THE CONTROL: with no row a step adds nothing. With 5, the first Imp gains 5% of 10,000 for each of
		// the other two, 1,000, to its maximum and to its health.
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
		Summoner.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), TargetHealthPool);
		AtHealthShare(Summoner, 1.0f);
		TArray<ACataclysmMinion*> Imps;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Imps.Add(ACataclysmMinion::Spawn(Summoner.Actor, FVector(3.0f * M, (Index - 1) * 3.0f * M, 0),
											 /*Lifetime=*/20.0f, /*bBurns=*/false, TEXT("Imp")));
		}
		UAbilitySystemComponent* First = UCataclysmTargeting::AbilitySystemOf(Imps[0]);
		if (!Test.TestNotNull(TEXT("minion_health_percent_of_yours_per_other_minion: three Imps"),
							  Imps[1] && Imps[2] ? First : nullptr))
		{
			return;
		}
		const float MaximumBefore = First->GetNumericAttribute(Vital::GetMaxHealthAttribute());
		const float HealthBefore = First->GetNumericAttribute(Vital::GetHealthAttribute());
		UCataclysmRegeneration::BoundBonesStep(Imps[0]);
		const float MaximumWithNoRow = First->GetNumericAttribute(Vital::GetMaxHealthAttribute());
		GrantFlatLines(Summoner, {{UCataclysmRegeneration::BoundBonesStat, 5.0f}});
		UCataclysmRegeneration::BoundBonesStep(Imps[0]);
		Test.TestEqual(TEXT("control: with no row a step adds nothing"), MaximumWithNoRow, MaximumBefore, 0.01f);
		Test.TestEqual(TEXT("with 5, 1,000 for the two others, so BoundBonesStep really reads it"),
					   First->GetNumericAttribute(Vital::GetMaxHealthAttribute()), MaximumBefore + 1000.0f, 0.01f);
		Test.TestEqual(TEXT("and gained as health"), First->GetNumericAttribute(Vital::GetHealthAttribute()),
					   HealthBefore + 1000.0f, 0.01f);
	}

	void ProbeDeathMarksHeld(FAutomationTestBase& Test)
	{
		// `death_marks_held`, read by `UCataclysmAbilitySystemComponent::MaintainShadowMarks`: the Shadow's Deathmark,
		// the Death trees' slice C6e (2026-11-25). A monster 5 metres from the fighter. THE CONTROL: with no row a step
		// marks nothing. With 1, the monster is marked.
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Marker(World, /*AttackDamage=*/0.0f);
		ACataclysmEnemyCharacter* Monster =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(5.0f * M, 0, 0), FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("death_marks_held: a monster"), Monster))
		{
			return;
		}
		Monster->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Marker.AbilitySystem->MaintainShadowMarks();
		const bool bWithNoRow = Marker.AbilitySystem->HoldsShadowMarkOn(Monster);
		GrantFlatLines(Marker, {{UCataclysmAbilitySystemComponent::ShadowMarksStat, 1.0f}});
		Marker.AbilitySystem->MaintainShadowMarks();
		Test.TestFalse(TEXT("control: with no row nothing is marked"), bWithNoRow);
		Test.TestTrue(TEXT("with 1, the monster is marked, so MaintainShadowMarks really reads it"),
					  Marker.AbilitySystem->HoldsShadowMarkOn(Monster));
	}

	void ProbeDecayFloorPercent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		GiveFervourPool(Fighter);
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		const auto AfterTenSeconds = [&Fighter, &Pool](float FloorPercent)
		{
			GrantFlatLines(Fighter, {{UCataclysmFervour::KillDecayPerSecondStat, 10.0f},
									 {UCataclysmFervour::DecayFloorPercentStat, FloorPercent}});
			Fighter.AbilitySystem->SetNumericAttributeBase(Pool, 50.0f);
			UCataclysmFervour::KillDecayStep(Fighter.AbilitySystem, 10.0f);
			return Fighter.AbilitySystem->GetNumericAttribute(Pool);
		};
		Test.TestEqual(TEXT("control: with no floor the decay takes it to 0"), AfterTenSeconds(0.0f), 0.0f, 0.001f);
		Test.TestEqual(TEXT("with a floor of 20%, it stops at 20, so KillDecayStep really reads it"),
					   AfterTenSeconds(20.0f), 20.0f, 0.001f);
	}

	/**
	 * `fervour_overflow_attack_speed_seconds`, read by `UCataclysmFervour::RaisePool` when a gain does not fit: the Soul
	 * Collector's Overflow, the Death trees' slice C6c (2026-11-25). A fighter at a full bar of 100 gains 3. THE CONTROL:
	 * with no stat no overflow stack is held. At 5, three are.
	 */
	void ProbeOverflowAttackSpeedSeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		GiveFervourPool(Fighter);
		Fighter.AbilitySystem->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
													   100.0f);
		UCataclysmFervour::RaisePool(Fighter.AbilitySystem, 3.0f);
		Test.TestEqual(TEXT("control: with no stat, no overflow stack"),
					   Fighter.AbilitySystem->FervourOverflowStacksHeld(), 0);
		GrantFlat(Fighter.Actor, UCataclysmFervour::OverflowAttackSpeedSecondsStat, 5.0f);
		UCataclysmFervour::RaisePool(Fighter.AbilitySystem, 3.0f);
		Test.TestEqual(TEXT("at 5, three stacks, so RaisePool really reads it"),
					   Fighter.AbilitySystem->FervourOverflowStacksHeld(), 3);
	}

	/**
	 * `kill_chain_seconds`, read by `UCataclysmAbilitySystemComponent::KillChainSecondsHeld` into the conditions: the
	 * Soul Collector's Unbroken Chain, the Death trees' slice C6c (2026-11-25). A fighter that killed 2.5 seconds ago,
	 * with an attack damage line of 100 and a row of 10 increased under `kill_chain_within_seconds` 2. THE CONTROL: with
	 * no chain the window has passed, 100. With 1 second more, 110.
	 */
	void ProbeKillChainSeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		Fighter.AbilitySystem->NoteOwnKill(/*GraceSeconds=*/0.0f);
		CataclysmTestWorld::RunClock(World, 2.5f);
		const auto DamageWithChain = [&Fighter](float ChainSeconds)
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Increased;
			Row.Source = ECataclysmModifierSource::PassiveKeystone;
			Row.Value = 10.0f;
			Row.Condition = ECataclysmStatCondition::KillChainWithinSeconds;
			Row.ConditionValue = 2.0f;
			FCataclysmStatInputs& Damage = Inputs.FindOrAdd(FName(TEXT("attack_damage")));
			Damage.Base = 100.0f;
			Damage.Modifiers = {Row};
			FCataclysmStatModifier Chain;
			Chain.Bucket = ECataclysmStatBucket::Flat;
			Chain.Source = ECataclysmModifierSource::PassiveKeystone;
			Chain.Value = ChainSeconds;
			FCataclysmStatInputs& Seconds = Inputs.FindOrAdd(FName(UCataclysmFervour::KillChainSecondsStat));
			Seconds.Base = 0.0f;
			Seconds.Modifiers = {Chain};
			Fighter.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
			return Fighter.AbilitySystem->StatForSkill(FName(TEXT("attack_damage")), FGameplayTagContainer(), 0.0f);
		};
		Test.TestEqual(TEXT("control: with no chain, 2.5 seconds after a kill is outside 2"), DamageWithChain(0.0f),
					   100.0f, 0.001f);
		Test.TestEqual(TEXT("with 1 second more, it is inside 3, so the chain is really read"), DamageWithChain(1.0f),
					   110.0f, 0.001f);
	}

	/**
	 * `fervour_held_adds_no_damage`, read by `UCataclysmAbilitySystemComponent::CurrentConditions` into the condition
	 * `fervour_held_adds_damage`: the Soul Collector's Death Made Flesh, issue #2951. ONE FIGHTER; THE CONTROL IS THE SAME
	 * FIGHTER BEFORE THE STAT IS GRANTED, whose conditions say the Fervour held adds damage. Granted, they say it does not.
	 */
	void ProbeFervourHeldAddsNoDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		Test.TestTrue(TEXT("control: with no fervour_held_adds_no_damage the Fervour held adds damage"),
					  Fighter.AbilitySystem->CurrentConditions().bFervourHeldAddsDamage);
		GrantFlats(Fighter.Actor, {{FName(UCataclysmFervour::FervourHeldAddsNoDamageStat), 1.0f}});
		Test.TestFalse(TEXT("with it, it does not, so CurrentConditions really reads it"),
					   Fighter.AbilitySystem->CurrentConditions().bFervourHeldAddsDamage);
	}

	/**
	 * `follower_kills_count_as_yours`, read by `UCataclysmFervour::CreditAFollowersKill`: the Soul Collector's Death's
	 * Toll, the Death trees' slice C4b2 (2026-11-25). ONE FIGHTER paying 1 Fervour a kill, and an actor it owns, which
	 * `UCataclysmCommand::CommanderOf` reads as its follower, killing a third. THE CONTROL IS THE SAME FIGHTER BEFORE THE
	 * STAT IS GRANTED: the kill is not its own. Granted, it is, and pays 1.
	 */
	void ProbeFollowerKillsCountAsYours(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Commander(World, /*AttackDamage=*/0.0f);
		GiveFervourPool(Commander);
		AActor* Follower = World->SpawnActor<AActor>();
		AActor* Slain = World->SpawnActor<AActor>();
		if (!Test.TestNotNull(TEXT("a follower"), Follower) || !Test.TestNotNull(TEXT("a slain creature"), Slain))
		{
			return;
		}
		Follower->SetOwner(Commander.Actor);
		FCataclysmDeathNotice Notice;
		Notice.Killer = Follower;
		Notice.Victim = Slain;
		GrantFlats(Commander.Actor, {{FName(UCataclysmFervour::PerKillStat), 1.0f}});
		Test.TestFalse(TEXT("control: with no follower_kills_count_as_yours a follower's kill is not its commander's"),
					   UCataclysmFervour::CreditAFollowersKill(Commander.AbilitySystem, Commander.Actor, Notice));
		GrantFlats(Commander.Actor, {{FName(UCataclysmFervour::PerKillStat), 1.0f},
									 {FName(UCataclysmFervour::FollowerKillsCountAsYoursStat), 1.0f}});
		Test.TestTrue(TEXT("with it, the follower's kill is its commander's, so CreditAFollowersKill really reads it"),
					  UCataclysmFervour::CreditAFollowersKill(Commander.AbilitySystem, Commander.Actor, Notice));
		Test.TestEqual(TEXT("and it paid 1"),
					   Commander.AbilitySystem->GetNumericAttribute(
						   UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()),
					   1.0f, 0.001f);
	}

	/**
	 * `overkill_explosion_radius_metres`, read by `UCataclysmAbilitySystemComponent::ActOnEvent` for a passive node's
	 * overkill explosion row: the Soul Collector's Passed On, the Death trees' slice C4c1 (2026-11-25). ONE FIGHTER
	 * holding a passive row that explodes a killed enemy for its overkill, raising `kill`. THE CONTROL IS THE SAME
	 * FIGHTER BEFORE THE STAT IS GRANTED: the explosion reaches the old 5 metres. Granted at 3, it reaches 3.
	 */
	void ProbeOverkillExplosionRadiusMetres(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		FCataclysmPoolAction Explode;
		Explode.Event = FName(TEXT("kill"));
		Explode.Percent = 50.0f;
		Explode.bExplodeVictimForOverkill = true;
		Explode.TriggerKey = FName(TEXT("Passive_SoulCollector_keystone_b_kA:explode_victim_for_overkill:kill"));
		Fighter.AbilitySystem->SetPoolActions({Explode});
		const auto RadiusAfterAKill = [&Fighter]()
		{
			Fighter.AbilitySystem->ActOnEvent(FName(TEXT("kill")), nullptr, 0.0f, /*bLanded=*/true, nullptr);
			Fighter.AbilitySystem->TakePendingOverkillExplosionSharePercent();
			return Fighter.AbilitySystem->TakePendingOverkillExplosionRadiusCm();
		};
		Test.TestEqual(TEXT("control: with no overkill_explosion_radius_metres the explosion reaches 500 cm"),
					   RadiusAfterAKill(), 500.0f, 0.001f);
		GrantFlat(Fighter.Actor, UCataclysmAbilitySystemComponent::OverkillExplosionRadiusMetresStat, 3.0f);
		Test.TestEqual(TEXT("with it at 3, 300 cm, so ActOnEvent really reads it"), RadiusAfterAKill(), 300.0f,
					   0.001f);
	}

	/**
	 * The four stats of traps layer 4, read off the player with `Type.Trap` by `ACataclysmMinion::SkillTrapRearmChanceFor`,
	 * `SkillTrapIncreaseOnItsEnemyFor`, `SkillTrapShareOfItsEnemysHealthFor` and `SkillTrapShareAsDamageOverTimeFor`,
	 * which a trap's trigger and `UCataclysmSkillEffects::ApplyHit` ask. Ruled 2026-10-21 (F1 to F9). ONE FIGHTER. THE
	 * CONTROL IS THE SAME FIGHTER BEFORE THE STAT IS GRANTED: nought. Granted at 40, increased for the one increase and
	 * flat for the other three, the reader answers 0.4 or 40.
	 *
	 * WHAT THIS DOES NOT REACH. A trap rearming, a blow priced by them, a damage over time laid: `Cataclysm.Traps.`.
	 */
	void ProbeTrapBlowHook(FAutomationTestBase& Test, const TCHAR* Stat)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		const FString Named(Stat);
		const bool bIncrease = Named == ACataclysmMinion::TrapDamageToTriggeringEnemyStat;
		const auto Read = [&Fighter, &Named]()
		{
			if (Named == ACataclysmMinion::TrapRearmChanceStat)
			{
				return ACataclysmMinion::SkillTrapRearmChanceFor(Fighter.Actor);
			}
			if (Named == ACataclysmMinion::TrapDamageToTriggeringEnemyStat)
			{
				return ACataclysmMinion::SkillTrapIncreaseOnItsEnemyFor(Fighter.Actor);
			}
			if (Named == ACataclysmMinion::TrapTriggeringEnemyMaxHealthDamageStat)
			{
				return ACataclysmMinion::SkillTrapShareOfItsEnemysHealthFor(Fighter.Actor);
			}
			return ACataclysmMinion::SkillTrapShareAsDamageOverTimeFor(Fighter.Actor);
		};
		Test.TestEqual(*FString::Printf(TEXT("control: with no %s its reader answers nought"), Stat), Read(), 0.0f,
					   0.0001f);
		if (bIncrease)
		{
			Grant(Fighter.Actor, Named, 40.0f);
		}
		else
		{
			GrantFlat(Fighter.Actor, Named, 40.0f);
		}
		Test.TestEqual(*FString::Printf(TEXT("with %s at 40 its reader answers %s, so it really reads it"), Stat,
										bIncrease ? TEXT("0.4") : TEXT("40")),
					   Read(), bIncrease ? 0.4f : 40.0f, 0.0001f);
	}

	/**
	 * `trap_pull_radius`, read off the player with `Type.Trap` by `ACataclysmMinion::SkillTrapPullRadiusCmFor`, which a
	 * trap's trigger asks before its cast. Ruled 2026-10-22 (traps layer 6, J7, J8). ONE FIGHTER. THE CONTROL IS THE SAME
	 * FIGHTER BEFORE THE STAT IS GRANTED: nought. Granted at a flat 5, the reader answers 500 centimetres.
	 *
	 * WHAT THIS DOES NOT REACH. An enemy pulled, the cast striking it, a boss: `Cataclysm.Traps.`.
	 */
	void ProbeTrapPullRadius(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		Test.TestEqual(TEXT("control: with no trap_pull_radius a trap pulls from nought centimetres"),
					   ACataclysmMinion::SkillTrapPullRadiusCmFor(Fighter.Actor), 0.0f, 0.0001f);
		GrantFlat(Fighter.Actor, ACataclysmMinion::TrapPullRadiusStat, 5.0f);
		Test.TestEqual(TEXT("with trap_pull_radius at 5 it pulls from 500 cm, so SkillTrapPullRadiusCmFor really reads it"),
					   ACataclysmMinion::SkillTrapPullRadiusCmFor(Fighter.Actor), 500.0f, 0.0001f);
	}

	/**
	 * `resistance_<type>`, for one of the eight damage types by its place in `UCataclysmItemModifiers::DamageTypeNames`,
	 * read by `UCataclysmDamageCalculation::TypedResistanceOf` through
	 * `UCataclysmAbilitySystemComponent::AttributeWithWhatWasNotFolded`. Ruled 2026-10-18, for Brute's Heart's
	 * six-piece. The fighter's attribute is 40, as the refresh would write it from the line's base of 40 with the
	 * conditioned row refused; the row is 50 increased below half health, Brute's Heart's own shape.
	 *
	 * BY PLACE AND NOT BY NAME, so the table below names each stat once and the parse of that table reads no damage
	 * type name as a stat.
	 *
	 * WHAT THIS DOES NOT REACH. A blow, a minion's share, the sheet, the console command, a Shred and the hold at
	 * nought: `Cataclysm.ConditionedResistance.`.
	 */
	void ProbeConditionedResistance(FAutomationTestBase& Test, int32 Place)
	{
		const TArray<FName>& Types = UCataclysmItemModifiers::DamageTypeNames();
		if (!Test.TestTrue(TEXT("set-up: the place is one of the damage types"), Types.IsValidIndex(Place)))
		{
			return;
		}
		const FName Type = Types[Place];
		const FString Stat = UCataclysmItemModifiers::ResistanceStatFor(Type).ToString();
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		Fighter.AbilitySystem->SetNumericAttributeBase(UCataclysmDamageCalculation::ResistanceAttributeFor(Type), 40.0f);
		ConditionedBelowHalf(Fighter, *Stat, ECataclysmStatBucket::Increased, 50.0f, 40.0f);
		Test.TestEqual(*FString::Printf(TEXT("%s at full health: the attribute's 40"), *Stat),
					   UCataclysmDamageCalculation::TypedResistanceOf(Fighter.AbilitySystem, Type), 40.0f, 0.001f);
		AtHealthShare(Fighter, 0.4f);
		Test.TestEqual(*FString::Printf(TEXT("%s is asked for, so below half health 50%% increased gives 60"), *Stat),
					   UCataclysmDamageCalculation::TypedResistanceOf(Fighter.AbilitySystem, Type), 60.0f, 0.001f);
	}

	/**
	 * `damage_types_carried`, read off an ITEM's drawn enchantments by `UCataclysmDropRoll::DamageTypesCarriedBy` when it
	 * drops, and off no character. Ruled 2026-10-25 (Q-D5). ONE ITEM'S ENCHANTMENT. THE CONTROL IS THE SAME ENCHANTMENT WITH
	 * NO ROW STATING THE STAT: nought. With a flat 3, three.
	 *
	 * WHAT THIS DOES NOT REACH. The damage types a drop then adds: `Cataclysm.ExtraDamageTypes.`.
	 */
	void ProbeDamageTypesCarried(FAutomationTestBase& Test)
	{
		FCataclysmRolledEnchantment Rolled;
		Rolled.Positive = FName(TEXT("Probe_damage_types_carried"));
		Rolled.PositiveRoll = 1.0f;
		UDataTable* Effects = NewObject<UDataTable>();
		Effects->RowStruct = FCataclysmEnchantmentEffectRow::StaticStruct();
		Test.TestEqual(TEXT("control: with no row stating damage_types_carried the item asks for none"),
					   UCataclysmDropRoll::DamageTypesCarriedBy({Rolled}, Effects), 0);
		FCataclysmEnchantmentEffectRow Row;
		Row.Enchantment = Rolled.Positive.ToString();
		Row.Stat = UCataclysmDropRoll::DamageTypesCarriedStat;
		Row.ValueKind = TEXT("flat");
		Row.ValueLow = 3.0f;
		Row.ValueHigh = 3.0f;
		Effects->AddRow(FName(TEXT("Probe_damage_types_carried#1")), Row);
		Test.TestEqual(TEXT("with a flat 3 it asks for three, so DamageTypesCarriedBy really reads it"),
					   UCataclysmDropRoll::DamageTypesCarriedBy({Rolled}, Effects), 3);
	}

	/** A piece drawn with one probe enchantment as its `Half`, and an effect table with no rows yet. */
	UDataTable* GemProbeTable(FCataclysmItem& OutItem, const TCHAR* Probe, bool bNegative)
	{
		FCataclysmRolledEnchantment Rolled;
		(bNegative ? Rolled.Negative : Rolled.Positive) = FName(Probe);
		OutItem.Enchantments = {Rolled};
		UDataTable* Effects = NewObject<UDataTable>();
		Effects->RowStruct = FCataclysmEnchantmentEffectRow::StaticStruct();
		return Effects;
	}

	/**
	 * `socket_fits_any_gem`, read off a PIECE's drawn enchantments by `UCataclysmGems::FitsAnyGem`, and off no character.
	 * Issue #46 slice G10, ruled 2026-11-22. THE CONTROL IS THE SAME ENCHANTMENT WITH NO ROW STATING THE STAT: the piece's
	 * Attack socket refuses a Defense gem. With a flat 1, it takes it.
	 *
	 * WHAT THIS DOES NOT REACH. The Forge and the gems' modifiers: `Cataclysm.GemEnchantments.`.
	 */
	void ProbeSocketFitsAnyGem(FAutomationTestBase& Test)
	{
		FCataclysmItem Piece;
		FCataclysmSocket Attack;
		Attack.Type = ECataclysmSocketType::Attack;
		Piece.Sockets = {Attack};
		UDataTable* Effects = GemProbeTable(Piece, TEXT("Probe_socket_fits_any_gem"), /*bNegative=*/false);
		Test.TestFalse(TEXT("control: with no row stating socket_fits_any_gem the Attack socket refuses a Defense gem"),
					   UCataclysmGems::GemFitsIn(Piece, 0, TEXT("Defense"), Effects));
		FCataclysmEnchantmentEffectRow Row;
		Row.Enchantment = TEXT("Probe_socket_fits_any_gem");
		Row.Stat = UCataclysmGems::SocketFitsAnyGemStat;
		Row.ValueKind = TEXT("flat");
		Row.ValueLow = 1.0f;
		Row.ValueHigh = 1.0f;
		Effects->AddRow(FName(TEXT("Probe_socket_fits_any_gem#1")), Row);
		Test.TestTrue(TEXT("with a flat 1 it takes one, so GemFitsIn really reads it"),
					  UCataclysmGems::GemFitsIn(Piece, 0, TEXT("Defense"), Effects));
	}

	/**
	 * `socketed_gem_effect`, read off a PIECE's drawn enchantments by `UCataclysmGems::SocketedGemEffectOf`, and off no
	 * character. Issue #46 slice G10, ruled 2026-11-22. THE CONTROL IS THE SAME ENCHANTMENT WITH NO ROW STATING THE STAT: 1.
	 * With `more` -50 on a negative half, 0.5.
	 *
	 * WHAT THIS DOES NOT REACH. The gems' modifiers it scales: `Cataclysm.GemEnchantments.`.
	 */
	void ProbeSocketedGemEffect(FAutomationTestBase& Test)
	{
		FCataclysmItem Piece;
		UDataTable* Effects = GemProbeTable(Piece, TEXT("Probe_socketed_gem_effect"), /*bNegative=*/true);
		Test.TestEqual(TEXT("control: with no row stating socketed_gem_effect the piece's gems are worth 1"),
					   UCataclysmGems::SocketedGemEffectOf(Piece, Effects), 1.0f, 0.0001f);
		FCataclysmEnchantmentEffectRow Row;
		Row.Enchantment = TEXT("Probe_socketed_gem_effect");
		Row.Stat = UCataclysmGems::SocketedGemEffectStat;
		Row.ValueKind = TEXT("more");
		Row.ValueLow = -50.0f;
		Row.ValueHigh = -50.0f;
		Effects->AddRow(FName(TEXT("Probe_socketed_gem_effect#1")), Row);
		Test.TestEqual(TEXT("with more -50 they are worth 0.5, so SocketedGemEffectOf really reads it"),
					   UCataclysmGems::SocketedGemEffectOf(Piece, Effects), 0.5f, 0.0001f);
	}

	// THE TWO BERSERKING PROBES ARE DEFINED BELOW THIS TABLE, beside the Ravager rework holder's other users, so they are
	// declared here (the War trees' engine slice E3, 2026-11-27; the compile of 26d02a690 refused them undeclared).
	void ProbeConditionedBerserkingOnEveryMeleeHit(FAutomationTestBase& Test);
	void ProbeConditionedBerserkingSpendsHalf(FAutomationTestBase& Test);

	const TMap<FString, FProbe>& ConditionedProbes()
	{
		static const TMap<FString, FProbe> Made = {
			{TEXT("area_of_effect"),           &ProbeConditionedAreaOfEffect},
			// THE DEATH TREES' SLICE C3d (2026-11-25): two Soul Collector vows' clauses.
			{TEXT("projectile_count"),         &ProbeConditionedProjectileCount},
			// AND THE SLICE C4a's HUNTING LEAP (2026-11-25).
			{TEXT("skill_range"),              &ProbeConditionedSkillRange},
			// AND THE SLICE C4b1's ANY FUEL (2026-11-25).
			{TEXT("class_resource_generation"), &ProbeConditionedClassResourceGeneration},
			{TEXT("cooldowns_recover_faster_percent"), &ProbeConditionedCooldownsRecoverFaster},
			{TEXT("cooldown_skip_chance"),     &ProbeConditionedCooldownSkipChance},
			{TEXT("debuffs_do_not_expire"),    &ProbeConditionedDebuffsDoNotExpire},
			{TEXT("fervour_loss_suppressed"),  &ProbeConditionedFervourLossSuppressed},
			{TEXT("fervour_per_cast"),         &ProbeConditionedFervourPerCast},
			// THE DEATH CLASSES' KILL GENERATOR, 2026-11-24.
			{TEXT("fervour_per_kill"),         &ProbeConditionedFervourPerKill},
			// AND THE SLICE C4d1's TELLING BLOWS (2026-11-25).
			{TEXT("fervour_per_critical_strike"), &ProbeConditionedFervourPerCriticalStrike},
			// AND THE SLICE C4d3's WEARER OF THE DEAD (2026-11-25): Titanic Resolve's maximum health.
			{TEXT("max_health"), &ProbeConditionedMaxHealth},
			// AND THE SLICE C6d1's RINGED IN BONE (2026-11-25).
			{TEXT("immune_to_slow"), &ProbeConditionedImmuneToSlow},
			// AND THE WAR TREES' THREE IMMUNITIES, slice E1 (2026-11-27).
			{TEXT("immune_to_crowd_control"), &ProbeConditionedImmuneToCrowdControl},
			{TEXT("immune_to_stun"), &ProbeConditionedImmuneToStun},
			{TEXT("immune_to_stagger"), &ProbeConditionedImmuneToStagger},
			{TEXT("retaliation_cannot_be_mitigated"), &ProbeConditionedRetaliationCannotBeMitigated},
			{TEXT("retaliation_radius_metres"), &ProbeConditionedRetaliationRadius},
			{TEXT("melee_arc_full_circle"), &ProbeConditionedMeleeArcFullCircle},
			{TEXT("fervour_per_enemy_hit"), &ProbeConditionedFervourPerEnemyHit},
			{TEXT("berserking_on_every_melee_hit"), &ProbeConditionedBerserkingOnEveryMeleeHit},
			{TEXT("berserking_spends_half"), &ProbeConditionedBerserkingSpendsHalf},
			{TEXT("block_chance_floor"), &ProbeConditionedBlockChanceFloor},
			{TEXT("minion_range"), &ProbeConditionedMinionRange},
			// AND LAST STAND PROTOCOL'S AND JURY RIGGED'S GADGET ATTACK SPEED, window 2 (2026-11-28).
			{TEXT("minion_attack_speed"), &ProbeConditionedMinionAttackSpeed},
			// AND THE SLICE C4d2's PATIENT BLADE AND DEATH BY INCHES (2026-11-25).
			{TEXT("boss_ticks_pay_a_kill_every_seconds"), &ProbeConditionedBossTicksPayAKill},
			{TEXT("boss_hits_counted_as_a_kill_every"), &ProbeConditionedBossHitsCountedAsAKill},
			{TEXT("fervour_kill_decay_per_second"), &ProbeConditionedFervourKillDecayPerSecond},
			{TEXT("fervour_kill_decay_grace_seconds"), &ProbeConditionedFervourKillDecayGraceSeconds},
			{TEXT("health_cost_suppressed"),   &ProbeConditionedHealthCostSuppressed},
			{TEXT("movement_speed_reduction_suppressed"), &ProbeConditionedMovementSpeedReductionSuppressed},
			{TEXT("nova_damage_of_missing_health"), &ProbeConditionedNovaDamageOfMissingHealth},
			{TEXT("fervour_lost_to_healing"),  &ProbeConditionedFervourLostToHealing},
			{TEXT("armor_penetration"),        &ProbeConditionedArmorPenetration},
			{TEXT("block_chance"),             &ProbeConditionedBlockChance},
			{TEXT("cooldown_reduction"),       &ProbeConditionedCooldownReduction},
			{TEXT("crit_multiplier"),          &ProbeConditionedCritMultiplier},
			{TEXT("damage_over_time_taken"),   &ProbeConditionedDamageOverTimeTaken},
			{TEXT("dot_damage"),               &ProbeConditionedDotDamage},
			{TEXT("mana_pool_becomes_health"), &ProbeConditionedManaPoolBecomesHealth},
			{TEXT("penetration"),              &ProbeConditionedPenetration},
			{TEXT("resistance_war"),        [](FAutomationTestBase& Test) { ProbeConditionedResistance(Test, 0); }},
			{TEXT("resistance_demonic"),    [](FAutomationTestBase& Test) { ProbeConditionedResistance(Test, 1); }},
			{TEXT("resistance_death"),      [](FAutomationTestBase& Test) { ProbeConditionedResistance(Test, 2); }},
			{TEXT("resistance_pestilence"), [](FAutomationTestBase& Test) { ProbeConditionedResistance(Test, 3); }},
			{TEXT("resistance_famine"),     [](FAutomationTestBase& Test) { ProbeConditionedResistance(Test, 4); }},
			{TEXT("resistance_celestial"),  [](FAutomationTestBase& Test) { ProbeConditionedResistance(Test, 5); }},
			{TEXT("resistance_chaos"),      [](FAutomationTestBase& Test) { ProbeConditionedResistance(Test, 6); }},
			{TEXT("resistance_void"),       [](FAutomationTestBase& Test) { ProbeConditionedResistance(Test, 7); }},
			// THE DEATH LINE'S FINISHING SLICE E (2026-11-26): Ever Moving's share of evasion, under `while_moving`.
			{TEXT("evasion_against_area_percent"), &ProbeEvasionAgainstArea},
		};
		return Made;
	}

	/**
	 * A War Fervour rate, read by its own function in `FCataclysmWarFervour`. Slice C of plan_death_and_war.md,
	 * 2026-11-24. A holder at 50 of 100 gains nothing without the rate and 3 with a rate of 3, so the function really
	 * reads it.
	 */
	void ProbeWarFervourGain(FAutomationTestBase& Test, const TCHAR* Stat,
							 const TFunctionRef<float(UAbilitySystemComponent*)>& Gain)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		const float Plain = Gain(System);
		GrantFlat(Holder, Stat, 3.0f);
		const float Held = Gain(System);
		Test.TestEqual(*FString::Printf(TEXT("%s: control, nothing is gained without it"), Stat), Plain, 0.0f);
		Test.TestEqual(*FString::Printf(TEXT("%s: 3 is gained with 3 of it, so its reader really reads it"), Stat), Held,
					   3.0f, 0.001f);
	}

	/**
	 * `fervour_decay_out_of_combat_per_second`, read by `FCataclysmWarFervour::OutOfCombatDecayStep`. A holder out of
	 * combat since it was made keeps 50 without it and loses 5 in a second with 5 of it.
	 */
	void ProbeWarFervourDecay(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		World->TimeSeconds += 4.0f;
		System->SetNumericAttributeBase(Pool, 50.0f);
		FCataclysmWarFervour::OutOfCombatDecayStep(Holder, 1.0f);
		const float Plain = System->GetNumericAttribute(Pool);
		GrantFlat(Holder, FCataclysmWarFervour::OutOfCombatDecayPerSecondStat, 5.0f);
		System->SetNumericAttributeBase(Pool, 50.0f);
		FCataclysmWarFervour::OutOfCombatDecayStep(Holder, 1.0f);
		const float Held = System->GetNumericAttribute(Pool);
		Test.TestEqual(TEXT("fervour_decay_out_of_combat_per_second: control, the bar keeps 50 without it"), Plain,
					   50.0f, 0.001f);
		Test.TestEqual(TEXT("and loses 5 in a second with 5 of it, so OutOfCombatDecayStep really reads it"), Held,
					   45.0f, 0.001f);
	}

	/**
	 * `wrath_on_full_fervour` and `frenzy_on_full_fervour`, read by `FCataclysmBerserkerStates::Judge`. The Berserker's
	 * states, 2026-11-25. A holder at a full pool enters no state without the flag and the flag's own state with it.
	 */
	void ProbeBerserkerStateFlag(FAutomationTestBase& Test, const TCHAR* Stat, ECataclysmBerserkerState Expected)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		const UCataclysmClassResourceAttributeSet* Resource =
			System ? System->GetSet<UCataclysmClassResourceAttributeSet>() : nullptr;
		if (!System || !Test.TestNotNull(TEXT("set-up: the holder has a class resource"), Resource))
		{
			return;
		}
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		System->SetNumericAttributeBase(Pool, Resource->MaximumClassResourceAsked());
		FCataclysmBerserkerStates::Judge(System);
		const ECataclysmBerserkerState Plain = System->BerserkerState();
		GrantFlat(Holder, Stat, 1.0f);
		System->SetNumericAttributeBase(Pool, Resource->MaximumClassResourceAsked());
		FCataclysmBerserkerStates::Judge(System);
		Test.TestTrue(*FString::Printf(TEXT("%s: control, a full pool begins no state without it"), Stat),
					  Plain == ECataclysmBerserkerState::None);
		Test.TestTrue(*FString::Printf(TEXT("%s: with it a full pool begins its state, so Judge really reads it"), Stat),
					  System->BerserkerState() == Expected);
	}

	/**
	 * `fervour_drain_per_second`, read by `FCataclysmBerserkerStates::DrainStep`. A holder keeps 50 without it and loses 5
	 * in a second with 5 of it, in combat or out: a drain waits for nothing.
	 */
	void ProbeBerserkerDrain(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		System->SetNumericAttributeBase(Pool, 50.0f);
		FCataclysmBerserkerStates::DrainStep(Holder, 1.0f);
		const float Plain = System->GetNumericAttribute(Pool);
		GrantFlat(Holder, FCataclysmBerserkerStates::DrainPerSecondStat, 5.0f);
		System->SetNumericAttributeBase(Pool, 50.0f);
		FCataclysmBerserkerStates::DrainStep(Holder, 1.0f);
		const float Held = System->GetNumericAttribute(Pool);
		Test.TestEqual(TEXT("fervour_drain_per_second: control, the bar keeps 50 without it"), Plain, 50.0f, 0.001f);
		Test.TestEqual(TEXT("and loses 5 in a second with 5 of it, so DrainStep really reads it"), Held, 45.0f, 0.001f);
	}

	/**
	 * `berserking_damage_per_fervour`, read by `FCataclysmBerserkerStates::SpendBerserking`. An armed holder with 40
	 * Fervour spends nothing without it, and with 10 of it spends all 40 for 400% increased damage.
	 */
	void ProbeBerserkingSpend(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		System->SetNumericAttributeBase(Pool, 40.0f);
		System->SetBerserkingArmed(true);
		const float Plain = FCataclysmBerserkerStates::SpendBerserking(System, FGameplayTagContainer(), 1);
		const float KeptWithout = System->GetNumericAttribute(Pool);
		GrantFlat(Holder, FCataclysmBerserkerStates::BerserkingDamagePerFervourStat, 10.0f);
		System->SetNumericAttributeBase(Pool, 40.0f);
		System->SetBerserkingArmed(true);
		const float Held = FCataclysmBerserkerStates::SpendBerserking(System, FGameplayTagContainer(), 1);
		Test.TestEqual(TEXT("berserking_damage_per_fervour: control, nothing is bought without it"), Plain, 0.0f);
		Test.TestEqual(TEXT("and nothing is spent"), KeptWithout, 40.0f, 0.001f);
		Test.TestEqual(TEXT("with 10 of it the 40 held buy 400%, so SpendBerserking really reads it"), Held, 400.0f,
					   0.001f);
		Test.TestEqual(TEXT("and the whole pool is consumed"), System->GetNumericAttribute(Pool), 0.0f, 0.001f);
	}

	/**
	 * `berserking_spends_half`, read by `FCataclysmBerserkerStates::SpendBerserking`. The War trees' engine slice E3
	 * (2026-11-27), Berserker's Rage. An armed holder with 40 Fervour and 10 a point spends all 40 without it, and 20 with it.
	 */
	void ProbeBerserkingSpendsHalf(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		GrantFlat(Holder, FCataclysmBerserkerStates::BerserkingDamagePerFervourStat, 10.0f);
		System->SetNumericAttributeBase(Pool, 40.0f);
		System->SetBerserkingArmed(true);
		const float Whole = FCataclysmBerserkerStates::SpendBerserking(System, FGameplayTagContainer(), 1);
		GrantFlats(Holder, {{FName(FCataclysmBerserkerStates::BerserkingDamagePerFervourStat), 10.0f},
							{FName(FCataclysmBerserkerStates::BerserkingSpendsHalfStat), 1.0f}});
		System->SetNumericAttributeBase(Pool, 40.0f);
		System->SetBerserkingArmed(true);
		const float Half = FCataclysmBerserkerStates::SpendBerserking(System, FGameplayTagContainer(), 1);
		Test.TestEqual(TEXT("berserking_spends_half: control, without it the 40 held buy 400%"), Whole, 400.0f, 0.001f);
		Test.TestEqual(TEXT("and with it 20 are spent for 200%, so SpendBerserking reads it"), Half, 200.0f, 0.001f);
		Test.TestEqual(TEXT("and 20 are left"), System->GetNumericAttribute(Pool), 20.0f, 0.001f);
	}

	/**
	 * `berserking_on_every_melee_hit`, read by `FCataclysmBerserkerStates::SpendBerserking`. The War trees' engine slice E3
	 * (2026-11-27), Bloodied, shipped under `health_below`; a Fervour condition stands for it. A holder NOT armed, with 40
	 * Fervour and 10 a point, spends nothing under a condition that refuses and all 40 under one that holds.
	 */
	void ProbeConditionedBerserkingOnEveryMeleeHit(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		const auto Hold = [System](float AbovePercent)
		{
			FCataclysmStatModifier PerFervour;
			PerFervour.Bucket = ECataclysmStatBucket::Flat;
			PerFervour.Source = ECataclysmModifierSource::PassiveKeystone;
			PerFervour.Value = 10.0f;
			FCataclysmStatModifier EveryHit = PerFervour;
			EveryHit.Value = 1.0f;
			EveryHit.Condition = ECataclysmStatCondition::ClassResourceAbovePercent;
			EveryHit.ConditionValue = AbovePercent;
			TMap<FName, FCataclysmStatInputs> Inputs;
			Inputs.FindOrAdd(FName(FCataclysmBerserkerStates::BerserkingDamagePerFervourStat)).Modifiers = {PerFervour};
			Inputs.FindOrAdd(FName(FCataclysmBerserkerStates::BerserkingOnEveryMeleeHitStat)).Modifiers = {EveryHit};
			System->SetStatInputs(MoveTemp(Inputs));
		};
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		Hold(60.0f);
		System->SetNumericAttributeBase(Pool, 40.0f);
		System->SetBerserkingArmed(false);
		const float Refused = FCataclysmBerserkerStates::SpendBerserking(System, FGameplayTagContainer(), 1);
		Hold(30.0f);
		System->SetNumericAttributeBase(Pool, 40.0f);
		System->SetBerserkingArmed(false);
		const float Held = FCataclysmBerserkerStates::SpendBerserking(System, FGameplayTagContainer(), 1);
		Test.TestEqual(TEXT("berserking_on_every_melee_hit under a refused condition: an unarmed holder buys nothing"),
					   Refused, 0.0f);
		Test.TestEqual(TEXT("and under one that holds it spends its 40 for 400%, so it is asked with its condition"), Held,
					   400.0f, 0.001f);
	}

	/**
	 * `berserking_spends_half` under a condition, read by `FCataclysmBerserkerStates::SpendBerserking`. The War trees'
	 * engine slice E3 (2026-11-27), shipped under `wielding_two_handed_weapon` (Berserker's Rage); a Fervour condition
	 * stands for it. An armed holder with 40 Fervour and 10 a point spends all 40 under a condition that refuses, and 20
	 * under one that holds.
	 */
	void ProbeConditionedBerserkingSpendsHalf(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		const auto Hold = [System](float AbovePercent)
		{
			FCataclysmStatModifier PerFervour;
			PerFervour.Bucket = ECataclysmStatBucket::Flat;
			PerFervour.Source = ECataclysmModifierSource::PassiveKeystone;
			PerFervour.Value = 10.0f;
			FCataclysmStatModifier Half = PerFervour;
			Half.Value = 1.0f;
			Half.Condition = ECataclysmStatCondition::ClassResourceAbovePercent;
			Half.ConditionValue = AbovePercent;
			TMap<FName, FCataclysmStatInputs> Inputs;
			Inputs.FindOrAdd(FName(FCataclysmBerserkerStates::BerserkingDamagePerFervourStat)).Modifiers = {PerFervour};
			Inputs.FindOrAdd(FName(FCataclysmBerserkerStates::BerserkingSpendsHalfStat)).Modifiers = {Half};
			System->SetStatInputs(MoveTemp(Inputs));
		};
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		Hold(60.0f);
		System->SetNumericAttributeBase(Pool, 40.0f);
		System->SetBerserkingArmed(true);
		const float Refused = FCataclysmBerserkerStates::SpendBerserking(System, FGameplayTagContainer(), 1);
		Hold(30.0f);
		System->SetNumericAttributeBase(Pool, 40.0f);
		System->SetBerserkingArmed(true);
		const float Held = FCataclysmBerserkerStates::SpendBerserking(System, FGameplayTagContainer(), 1);
		Test.TestEqual(TEXT("berserking_spends_half under a refused condition: the whole 40 buy 400%"), Refused, 400.0f,
					   0.001f);
		Test.TestEqual(TEXT("and under one that holds, half of it: 200%"), Held, 200.0f, 0.001f);
	}

	/** A holder for the Fervour spends' probes, with 50 of 100 Fervour and 10,000 maximum health. 2026-11-25. */
	UCataclysmAbilitySystemComponent* SpendsHolder(FAutomationTestBase& Test, UWorld* World, ACataclysmEnemyCharacter*& Out)
	{
		Out = RavagerReworkHolder(Test, World);
		return Out ? Cast<UCataclysmAbilitySystemComponent>(Out->GetAbilitySystemComponent()) : nullptr;
	}

	/** `fervour_cost_per_negated_block`, read by `FCataclysmWarFervour::SpendOnNegatedBlock`: nothing without it, 20 with
	 *  20 of it. */
	void ProbeCostPerNegatedBlock(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = nullptr;
		UCataclysmAbilitySystemComponent* System = SpendsHolder(Test, World, Holder);
		if (!System)
		{
			return;
		}
		const float Plain = FCataclysmWarFervour::SpendOnNegatedBlock(System);
		GrantFlat(Holder, FCataclysmWarFervour::CostPerNegatedBlockStat, 20.0f);
		const float Held = FCataclysmWarFervour::SpendOnNegatedBlock(System);
		Test.TestEqual(TEXT("fervour_cost_per_negated_block: control, nothing is taken without it"), Plain, 0.0f);
		Test.TestEqual(TEXT("and 20 with 20 of it, so SpendOnNegatedBlock really reads it"), Held, 20.0f, 0.001f);
	}

	/** `health_percent_per_ten_fervour_on_lethal_blow`, read by `FCataclysmWarFervour::SpendAllOnLethalBlow`: no save
	 *  without it; with 5 of it the 50 held are spent for five steps of 5% of 10,000. */
	void ProbeLethalBlowHealthPerTenFervour(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = nullptr;
		UCataclysmAbilitySystemComponent* System = SpendsHolder(Test, World, Holder);
		if (!System)
		{
			return;
		}
		const float Plain = FCataclysmWarFervour::SpendAllOnLethalBlow(System);
		GrantFlat(Holder, FCataclysmWarFervour::LethalBlowHealthPerTenFervourStat, 5.0f);
		const float Held = FCataclysmWarFervour::SpendAllOnLethalBlow(System);
		Test.TestTrue(TEXT("health_percent_per_ten_fervour_on_lethal_blow: control, no save without it"), Plain < 0.0f);
		Test.TestEqual(TEXT("with 5 of it, 50 Fervour restore 2,500 of 10,000, so SpendAllOnLethalBlow really reads it"),
					   Held, 2500.0f, 0.001f);
	}

	/** `fervour_cost_per_extra_enemy_hit` and `fervour_per_extra_enemy_hit_paid`, read by
	 *  `FCataclysmWarFervour::TradeForEnemiesStruckTogether` for three enemies struck: nothing without the cost; 10 paid
	 *  with a cost of 5; 4 net with a gain of 3 beside it. */
	void ProbeExtraEnemyTrade(FAutomationTestBase& Test, bool bAskTheGain)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = nullptr;
		UCataclysmAbilitySystemComponent* System = SpendsHolder(Test, World, Holder);
		if (!System)
		{
			return;
		}
		const FGameplayTagContainer NoTags;
		if (!bAskTheGain)
		{
			const float Plain = FCataclysmWarFervour::TradeForEnemiesStruckTogether(System, NoTags, 3);
			GrantFlat(Holder, FCataclysmWarFervour::CostPerExtraEnemyHitStat, 5.0f);
			const float Held = FCataclysmWarFervour::TradeForEnemiesStruckTogether(System, NoTags, 3);
			Test.TestEqual(TEXT("fervour_cost_per_extra_enemy_hit: control, nothing is paid without it"), Plain, 0.0f);
			Test.TestEqual(TEXT("and 10 for two extra enemies at 5 each, so the trade really reads it"), Held, -10.0f,
						   0.001f);
			return;
		}
		GrantFlat(Holder, FCataclysmWarFervour::CostPerExtraEnemyHitStat, 5.0f);
		const float Plain = FCataclysmWarFervour::TradeForEnemiesStruckTogether(System, NoTags, 3);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 50.0f);
		GrantFlats(Holder, {{FName(FCataclysmWarFervour::CostPerExtraEnemyHitStat), 5.0f},
							{FName(FCataclysmWarFervour::GainPerExtraEnemyHitPaidStat), 3.0f}});
		const float Held = FCataclysmWarFervour::TradeForEnemiesStruckTogether(System, NoTags, 3);
		Test.TestEqual(TEXT("fervour_per_extra_enemy_hit_paid: control, the cost alone is -10"), Plain, -10.0f, 0.001f);
		Test.TestEqual(TEXT("and with 3 of it each paid enemy gains 3 back, -4, so the trade really reads it"), Held, -4.0f,
					   0.001f);
	}

	/** `fervour_lost_to_regeneration` and `regeneration_per_fervour_loss`, read by
	 *  `FCataclysmWarFervour::LoseForRegeneration` for 250 health regenerated: nothing with one of the pair alone; 10
	 *  with 5 for each 100. */
	void ProbeRegenerationLoss(FAutomationTestBase& Test, bool bAskTheStep)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = nullptr;
		UCataclysmAbilitySystemComponent* System = SpendsHolder(Test, World, Holder);
		if (!System)
		{
			return;
		}
		FGameplayTagContainer Regenerating;
		Regenerating.AddTag(UCataclysmFervour::RegenerationTag());
		const FName Loss(FCataclysmWarFervour::LostToRegenerationStat);
		const FName Step(FCataclysmWarFervour::RegenerationPerLossStat);
		GrantFlats(Holder, {{bAskTheStep ? Loss : Step, bAskTheStep ? 5.0f : 100.0f}});
		const float Plain = FCataclysmWarFervour::LoseForRegeneration(System, 250.0f, Regenerating);
		GrantFlats(Holder, {{Loss, 5.0f}, {Step, 100.0f}});
		const float Held = FCataclysmWarFervour::LoseForRegeneration(System, 250.0f, Regenerating);
		Test.TestEqual(*FString::Printf(TEXT("%s: control, nothing is lost without it"),
										*(bAskTheStep ? Step : Loss).ToString()),
					   Plain, 0.0f);
		Test.TestEqual(TEXT("and 10 for 250 regenerated at 5 for each 100, so LoseForRegeneration really reads it"), Held,
					   10.0f, 0.001f);
	}

	/** The holder and a hostile creature a metre away with 1,000 health, for Riposte's and the pulse's probes. */
	ACataclysmEnemyCharacter* RiposteCreature(FAutomationTestBase& Test, UWorld* World)
	{
		ACataclysmEnemyCharacter* Creature = RavagerReworkCreatureNear(Test, World);
		if (UAbilitySystemComponent* Its = Creature ? Creature->GetAbilitySystemComponent() : nullptr)
		{
			Its->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 1000.0f);
			Its->SetNumericAttributeBase(Vital::GetHealthAttribute(), 1000.0f);
		}
		return Creature;
	}

	/** Riposte's three stats, read by `FCataclysmWarFervour::RiposteOnBlock` for 100 blocked: the share (nothing without
	 *  it, 75 with 75), the cost beside the share (50 kept without it, 25 with 25), and the stun beside the share. */
	void ProbeRiposte(FAutomationTestBase& Test, int32 Which)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = nullptr;
		UCataclysmAbilitySystemComponent* System = SpendsHolder(Test, World, Holder);
		ACataclysmEnemyCharacter* Creature = RiposteCreature(Test, World);
		if (!System || !Creature)
		{
			return;
		}
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		const FName Share(FCataclysmWarFervour::RiposteShareOfBlockedStat);
		if (Which == 0)
		{
			const float Plain = FCataclysmWarFervour::RiposteOnBlock(System, Creature, 100.0f);
			GrantFlat(Holder, FCataclysmWarFervour::RiposteShareOfBlockedStat, 75.0f);
			const float Held = FCataclysmWarFervour::RiposteOnBlock(System, Creature, 100.0f);
			Test.TestEqual(TEXT("riposte_share_of_blocked: control, nothing without it"), Plain, 0.0f);
			Test.TestEqual(TEXT("and 75 of 100 with 75 of it, so RiposteOnBlock really reads it"), Held, 75.0f, 0.001f);
			return;
		}
		if (Which == 1)
		{
			GrantFlat(Holder, FCataclysmWarFervour::RiposteShareOfBlockedStat, 75.0f);
			FCataclysmWarFervour::RiposteOnBlock(System, Creature, 100.0f);
			const float Kept = System->GetNumericAttribute(Pool);
			System->SetNumericAttributeBase(Pool, 50.0f);
			GrantFlats(Holder, {{Share, 75.0f}, {FName(FCataclysmWarFervour::RiposteFervourCostStat), 25.0f}});
			FCataclysmWarFervour::RiposteOnBlock(System, Creature, 100.0f);
			Test.TestEqual(TEXT("riposte_fervour_cost: control, the 50 held are kept without it"), Kept, 50.0f, 0.001f);
			Test.TestEqual(TEXT("and 25 are taken with 25 of it, so RiposteOnBlock really reads it"),
						   System->GetNumericAttribute(Pool), 25.0f, 0.001f);
			return;
		}
		GrantFlat(Holder, FCataclysmWarFervour::RiposteShareOfBlockedStat, 75.0f);
		FCataclysmWarFervour::RiposteOnBlock(System, Creature, 100.0f);
		const bool bStunnedWithout = UCataclysmSkillEffects::IsStunned(Creature);
		GrantFlats(Holder, {{Share, 75.0f}, {FName(FCataclysmWarFervour::RiposteStunSecondsAtMaximumStat), 1.0f}});
		FCataclysmWarFervour::RiposteOnBlock(System, Creature, 100.0f);
		Test.TestFalse(TEXT("riposte_stun_seconds_at_maximum: control, no stun without it"), bStunnedWithout);
		Test.TestTrue(TEXT("and a stun with 1 of it, so RiposteOnBlock really reads it"),
					  UCataclysmSkillEffects::IsStunned(Creature));
	}

	/** Vengeful Discharge's three stats, read by `FCataclysmWarFervour::RetaliationPulseDrainStep`: the drain (50 kept
	 *  without it, 45 after a second of 5), and with a drain that empties the pool, a last blow of 100 and 50% retaliation,
	 *  the radius (a creature a metre away untouched with none, struck with 4) and the bleed flag beside the radius. */
	void ProbePulse(FAutomationTestBase& Test, int32 Which)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = nullptr;
		UCataclysmAbilitySystemComponent* System = SpendsHolder(Test, World, Holder);
		ACataclysmEnemyCharacter* Creature = RiposteCreature(Test, World);
		if (!System || !Creature)
		{
			return;
		}
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		if (Which == 0)
		{
			FCataclysmWarFervour::RetaliationPulseDrainStep(Holder, 1.0f);
			const float Plain = System->GetNumericAttribute(Pool);
			GrantFlat(Holder, FCataclysmWarFervour::PulseDrainPerSecondStat, 5.0f);
			System->SetNumericAttributeBase(Pool, 50.0f);
			FCataclysmWarFervour::RetaliationPulseDrainStep(Holder, 1.0f);
			Test.TestEqual(TEXT("retaliation_pulse_drain_per_second: control, 50 kept without it"), Plain, 50.0f, 0.001f);
			Test.TestEqual(TEXT("and 45 after a second of 5, so the pulse drain really reads it"),
						   System->GetNumericAttribute(Pool), 45.0f, 0.001f);
			return;
		}
		System->NoteBlowTakenForRetaliation(100.0f);
		const FName Drain(FCataclysmWarFervour::PulseDrainPerSecondStat);
		const FName Radius(FCataclysmWarFervour::PulseRadiusMetresStat);
		UAbilitySystemComponent* Its = Creature->GetAbilitySystemComponent();
		if (Which == 1)
		{
			GrantFlats(Holder, {{Drain, 100.0f}, {FName(TEXT("retaliation")), 50.0f}});
			FCataclysmWarFervour::RetaliationPulseDrainStep(Holder, 1.0f);
			const float Untouched = Its->GetNumericAttribute(Vital::GetHealthAttribute());
			System->SetNumericAttributeBase(Pool, 50.0f);
			GrantFlats(Holder, {{Drain, 100.0f}, {FName(TEXT("retaliation")), 50.0f}, {Radius, 4.0f}});
			FCataclysmWarFervour::RetaliationPulseDrainStep(Holder, 1.0f);
			Test.TestEqual(TEXT("retaliation_pulse_radius_metres: control, no radius strikes nobody"), Untouched, 1000.0f,
						   0.001f);
			Test.TestTrue(TEXT("and a radius of 4 strikes the creature a metre away, so the pulse really reads it"),
						  Its->GetNumericAttribute(Vital::GetHealthAttribute()) < 1000.0f);
			return;
		}
		GrantFlats(Holder, {{Drain, 100.0f}, {FName(TEXT("retaliation")), 50.0f}, {Radius, 4.0f}});
		FCataclysmWarFervour::RetaliationPulseDrainStep(Holder, 1.0f);
		const bool bBleedingWithout = Its->HasMatchingGameplayTag(UCataclysmDebuffs::BleedTag());
		System->SetNumericAttributeBase(Pool, 50.0f);
		GrantFlats(Holder, {{Drain, 100.0f}, {FName(TEXT("retaliation")), 50.0f}, {Radius, 4.0f},
							{FName(FCataclysmWarFervour::PulseAppliesBleedStat), 1.0f}});
		FCataclysmWarFervour::RetaliationPulseDrainStep(Holder, 1.0f);
		Test.TestFalse(TEXT("retaliation_pulse_applies_bleed: control, no bleed without it"), bBleedingWithout);
		Test.TestTrue(TEXT("and a bleed with it, so the pulse really reads it"),
					  Its->HasMatchingGameplayTag(UCataclysmDebuffs::BleedTag()));
	}

	/** Skull Splitter's, Deathmark's and Blood Price's nine stats, each read by the function that applies it
	 *  (`FCataclysmWarFervour::SkullSplitterOnCriticalStrike`, `DeathmarkOnCriticalStrike` and `ArmBloodPrice`) and held
	 *  beside the others that reading needs: nothing without it (the control), the figure with it. 2026-11-25. */
	void ProbeSkullDeathmarkBlood(FAutomationTestBase& Test, int32 Which)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = nullptr;
		UCataclysmAbilitySystemComponent* System = SpendsHolder(Test, World, Holder);
		ACataclysmEnemyCharacter* Creature = RiposteCreature(Test, World);
		UCataclysmAbilitySystemComponent* Its =
			Creature ? Cast<UCataclysmAbilitySystemComponent>(Creature->GetAbilitySystemComponent()) : nullptr;
		if (!System || !Test.TestNotNull(TEXT("a creature with an ability system"), Its))
		{
			return;
		}
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		const FGameplayTagContainer NoTags;
		const FName Armour(FCataclysmWarFervour::CritArmorRemovedInWrathStat);
		const FName ArmourSeconds(FCataclysmWarFervour::CritArmorSecondsStat);
		const FName Mark(FCataclysmWarFervour::DeathmarkPercentStat);
		const FName MarkSeconds(FCataclysmWarFervour::DeathmarkSecondsStat);
		const FName Blood(FCataclysmWarFervour::BloodPricePercentStat);
		const FName BloodSeconds(FCataclysmWarFervour::BloodPriceSecondsStat);
		auto Split = [&]() { FCataclysmWarFervour::SkullSplitterOnCriticalStrike(System, Creature, NoTags); };
		auto Deathmark = [&]() { FCataclysmWarFervour::DeathmarkOnCriticalStrike(System, Creature, NoTags); };
		switch (Which)
		{
		case 0:
		{
			GrantFlats(Holder, {{ArmourSeconds, 2.0f}});
			Split();
			const float Plain = Its->ArmourRemovedPercentNow();
			GrantFlats(Holder, {{Armour, 10.0f}, {ArmourSeconds, 2.0f}});
			Split();
			Test.TestEqual(TEXT("crit_armor_removed_in_wrath: control, no armour removed without it"), Plain, 0.0f);
			Test.TestEqual(TEXT("and 10% with 10 of it, so SkullSplitterOnCriticalStrike really reads it"),
						   Its->ArmourRemovedPercentNow(), 10.0f, 0.001f);
			return;
		}
		case 1:
		{
			GrantFlats(Holder, {{Armour, 10.0f}});
			Split();
			const float Plain = Its->ArmourRemovedPercentNow();
			GrantFlats(Holder, {{Armour, 10.0f}, {ArmourSeconds, 2.0f}});
			Split();
			Test.TestEqual(TEXT("crit_armor_seconds: control, no armour removed without it"), Plain, 0.0f);
			Test.TestEqual(TEXT("and 10% with 2 of it, so SkullSplitterOnCriticalStrike really reads it"),
						   Its->ArmourRemovedPercentNow(), 10.0f, 0.001f);
			return;
		}
		case 2:
		{
			GrantFlats(Holder, {{Armour, 10.0f}, {ArmourSeconds, 2.0f}});
			Split();
			const float Kept = System->GetNumericAttribute(Pool);
			System->SetNumericAttributeBase(Pool, 50.0f);
			GrantFlats(Holder, {{Armour, 10.0f}, {ArmourSeconds, 2.0f},
								{FName(FCataclysmWarFervour::CritArmorFervourCostStat), 3.0f}});
			Split();
			Test.TestEqual(TEXT("crit_armor_fervour_cost: control, the 50 held are kept without it"), Kept, 50.0f, 0.001f);
			Test.TestEqual(TEXT("and 3 are taken with 3 of it, so SkullSplitterOnCriticalStrike really reads it"),
						   System->GetNumericAttribute(Pool), 47.0f, 0.001f);
			return;
		}
		case 3:
		{
			// A CAP OF NOUGHT IS NONE: three stacks of 10 without it; with 2 of it, three more leave two.
			GrantFlats(Holder, {{Armour, 10.0f}, {ArmourSeconds, 2.0f}});
			Split();
			Split();
			Split();
			const float Uncapped = Its->ArmourRemovedPercentNow();
			GrantFlats(Holder, {{Armour, 10.0f}, {ArmourSeconds, 2.0f},
								{FName(FCataclysmWarFervour::CritArmorStackCapStat), 2.0f}});
			Split();
			Split();
			Split();
			Test.TestEqual(TEXT("crit_armor_stack_cap: control, three stacks (30%) without it"), Uncapped, 30.0f, 0.001f);
			Test.TestEqual(TEXT("and two (20%) with 2 of it, so SkullSplitterOnCriticalStrike really reads it"),
						   Its->ArmourRemovedPercentNow(), 20.0f, 0.001f);
			return;
		}
		case 4:
		{
			GrantFlats(Holder, {{MarkSeconds, 5.0f}});
			Deathmark();
			const bool bMarkedWithout = Its->IsDeathmarked();
			GrantFlats(Holder, {{Mark, 3.0f}, {MarkSeconds, 5.0f}});
			Deathmark();
			Test.TestFalse(TEXT("deathmark_damage_taken_percent: control, no mark without it"), bMarkedWithout);
			Test.TestEqual(TEXT("and a mark adding 3% with 3 of it, so DeathmarkOnCriticalStrike really reads it"),
						   Its->DeathmarkPercentNow(), 3.0f, 0.001f);
			return;
		}
		case 5:
		{
			GrantFlats(Holder, {{Mark, 3.0f}});
			Deathmark();
			const bool bMarkedWithout = Its->IsDeathmarked();
			GrantFlats(Holder, {{Mark, 3.0f}, {MarkSeconds, 5.0f}});
			Deathmark();
			Test.TestFalse(TEXT("deathmark_seconds: control, no mark without it"), bMarkedWithout);
			Test.TestTrue(TEXT("and a mark with 5 of it, so DeathmarkOnCriticalStrike really reads it"),
						  Its->IsDeathmarked());
			return;
		}
		case 6:
		{
			GrantFlats(Holder, {{Mark, 3.0f}, {MarkSeconds, 5.0f}});
			Deathmark();
			const float Kept = System->GetNumericAttribute(Pool);
			System->SetNumericAttributeBase(Pool, 50.0f);
			GrantFlats(Holder, {{Mark, 3.0f}, {MarkSeconds, 5.0f},
								{FName(FCataclysmWarFervour::DeathmarkFervourCostStat), 10.0f}});
			Deathmark();
			Test.TestEqual(TEXT("deathmark_fervour_cost: control, the 50 held are kept without it"), Kept, 50.0f, 0.001f);
			Test.TestEqual(TEXT("and 10 are taken with 10 of it, so DeathmarkOnCriticalStrike really reads it"),
						   System->GetNumericAttribute(Pool), 40.0f, 0.001f);
			return;
		}
		case 7:
		{
			GrantFlats(Holder, {{BloodSeconds, 3.0f}});
			FCataclysmWarFervour::ArmBloodPrice(System);
			const float Plain = System->BloodPriceHeldNow();
			GrantFlats(Holder, {{Blood, 5.0f}, {BloodSeconds, 3.0f}});
			FCataclysmWarFervour::ArmBloodPrice(System);
			Test.TestEqual(TEXT("blood_price_percent_of_maximum_fervour: control, nothing held without it"), Plain, 0.0f);
			Test.TestEqual(TEXT("and 5 (5% of 100) with 5 of it, so ArmBloodPrice really reads it"),
						   System->BloodPriceHeldNow(), 5.0f, 0.001f);
			return;
		}
		default:
		{
			GrantFlats(Holder, {{Blood, 5.0f}});
			FCataclysmWarFervour::ArmBloodPrice(System);
			const float Plain = System->BloodPriceHeldNow();
			GrantFlats(Holder, {{Blood, 5.0f}, {BloodSeconds, 3.0f}});
			FCataclysmWarFervour::ArmBloodPrice(System);
			Test.TestEqual(TEXT("blood_price_seconds: control, nothing held without it"), Plain, 0.0f);
			Test.TestEqual(TEXT("and 5 with 3 of it, so ArmBloodPrice really reads it"),
						   System->BloodPriceHeldNow(), 5.0f, 0.001f);
			return;
		}
		}
	}

	/**
	 * THE SABOTEUR'S TRAP TIMING, ruled 2026-11-25 (the C1 plan): four figures of the player's, each against a control
	 * without it.
	 * - `traps_arm_instantly` (`ACataclysmMinion::SkillTrapArmingSecondsFor`): one second without it, none with it.
	 * - `trap_arming_seconds_added` (the same reader): one second without it, two with 1 of it.
	 * - `trap_arming_seconds_less_per_other_trap` (the same reader): with a second trap of the player's standing, one
	 *   second without it, three quarters with 0.25 of it.
	 * - `traps_not_set_off_while_arming` (`ACataclysmMinion::SetOffSkillTrapsNear`): an unarmed trap is passed over with
	 *   it, and recorded without it. The flagged call comes first, since a recorded trap joins the chain and is never
	 *   chosen again in it.
	 *
	 * WHAT THIS DOES NOT REACH. A trap arming or set off by them: `Cataclysm.SaboteurTrapTiming.`.
	 */
	void ProbeTrapTiming(FAutomationTestBase& Test, int32 Which)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FGameplayTagContainer TrapTags(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Trap")), /*ErrorIfNotFound=*/false));
		const float Plain = ACataclysmMinion::SkillTrapArmSeconds;

		if (Which <= 1)
		{
			FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
			Test.TestEqual(TEXT("control: with no row a trap arms in its ruled second"),
						   ACataclysmMinion::SkillTrapArmingSecondsFor(Fighter.Actor, TrapTags), Plain, 0.0001f);
			if (Which == 0)
			{
				GrantFlat(Fighter.Actor, ACataclysmMinion::TrapsArmInstantlyStat, 1.0f);
				Test.TestEqual(TEXT("with traps_arm_instantly it arms at once, so SkillTrapArmingSecondsFor reads it"),
							   ACataclysmMinion::SkillTrapArmingSecondsFor(Fighter.Actor, TrapTags), 0.0f, 0.0001f);
				return;
			}
			GrantFlat(Fighter.Actor, ACataclysmMinion::TrapArmingSecondsAddedStat, 1.0f);
			Test.TestEqual(TEXT("with 1 of trap_arming_seconds_added it arms in two, so SkillTrapArmingSecondsFor reads it"),
						   ACataclysmMinion::SkillTrapArmingSecondsFor(Fighter.Actor, TrapTags), Plain + 1.0f, 0.0001f);
			return;
		}

		// A PLAYER WHO CAN PLACE TRAPS: a pool to hold their reserves, and its Heavy slot a trap's.
		ACataclysmPlayerState* PlayerState = World->SpawnActor<ACataclysmPlayerState>();
		ACataclysmPlayerCharacter* Player =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		UCataclysmAbilitySystemComponent* System =
			PlayerState ? PlayerState->GetCataclysmAbilitySystemComponent() : nullptr;
		if (!Player || !Test.TestNotNull(TEXT("a player with an ability system"), System))
		{
			return;
		}
		Player->SetPlayerState(PlayerState);
		Player->OnRep_PlayerState();
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
		const FName Converted(TEXT("skill_slot_is_a_trap"));
		GrantFlats(Player, {{Converted, 1.0f}});
		ACataclysmMinion* First =
			ACataclysmMinion::PlaceSkillTrap(Player, ECataclysmAbilitySlot::Heavy, FVector(300.0f, 0.0f, 0.0f));
		if (!Test.TestNotNull(TEXT("a trap is placed"), First))
		{
			return;
		}

		if (Which == 2)
		{
			ACataclysmMinion* Second =
				ACataclysmMinion::PlaceSkillTrap(Player, ECataclysmAbilitySlot::Heavy, FVector(600.0f, 0.0f, 0.0f));
			if (!Test.TestNotNull(TEXT("a second trap is placed"), Second))
			{
				return;
			}
			Test.TestEqual(TEXT("control: with a second trap standing and no row, the first arms in its second"),
						   ACataclysmMinion::SkillTrapArmingSecondsFor(Player, TrapTags, First), Plain, 0.0001f);
			GrantFlats(Player, {{Converted, 1.0f},
								{FName(ACataclysmMinion::TrapArmingSecondsLessPerOtherTrapStat), 0.25f}});
			Test.TestEqual(TEXT("with 0.25 of trap_arming_seconds_less_per_other_trap it arms in three quarters, so "
								"SkillTrapArmingSecondsFor reads it"),
						   ACataclysmMinion::SkillTrapArmingSecondsFor(Player, TrapTags, First), Plain - 0.25f, 0.0001f);
			return;
		}

		if (!Test.TestFalse(TEXT("set-up: the trap is still arming"), First->bSkillTrapArmed))
		{
			return;
		}
		const FVector Place = First->GetActorLocation();
		GrantFlats(Player, {{Converted, 1.0f}, {FName(ACataclysmMinion::TrapsNotSetOffWhileArmingStat), 1.0f}});
		const int32 Spared = ACataclysmMinion::SetOffSkillTrapsNear(Player, &Place, 100.0f, /*bNearestOnly=*/false,
																   /*Except=*/nullptr, /*bEvenForADeadPlayer=*/false);
		GrantFlats(Player, {{Converted, 1.0f}});
		const int32 Recorded = ACataclysmMinion::SetOffSkillTrapsNear(Player, &Place, 100.0f, /*bNearestOnly=*/false,
																	 /*Except=*/nullptr, /*bEvenForADeadPlayer=*/false);
		Test.TestEqual(TEXT("control: without traps_not_set_off_while_arming the arming trap is recorded"), Recorded, 1);
		Test.TestEqual(TEXT("and with it the arming trap is passed over, so SetOffSkillTrapsNear reads it"), Spared, 0);
	}

	/**
	 * THIN AIR, as the Saboteur rework of 2026-12-02 rewrote it: `cannot_be_targeted_beyond_metres_while_moving`, read by
	 * `UCataclysmAbilitySystemComponent::ThinAirHidesBeyondMetres`, on one moving fighter: nothing hidden at 11 m without
	 * it (the control), and hidden at 11 m with 10 held, so `IsHiddenByThinAirFrom` really reads it. Its evasion is an
	 * ordinary `evasion` row.
	 *
	 * WHAT THIS DOES NOT REACH. A creature's search passing the player over: `Cataclysm.ThinAir.`.
	 */
	void ProbeThinAir(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);
		UCataclysmAbilitySystemComponent* System = Fighter.AbilitySystem;
		const double ElevenMetresSquared = 1100.0 * 1100.0;
		System->NoteMovedMetres(1.0f);
		const bool bPlain = System->IsHiddenByThinAirFrom(ElevenMetresSquared);
		GrantFlats(Fighter.Actor, {{FName(UCataclysmAbilitySystemComponent::CannotBeTargetedBeyondMetresWhileMovingStat),
									10.0f}});
		Test.TestFalse(TEXT("cannot_be_targeted_beyond_metres_while_moving: control, a moving fighter is not hidden at 11 m "
							"without it"), bPlain);
		Test.TestTrue(TEXT("and is hidden at 11 m with 10 held, so IsHiddenByThinAirFrom really reads it"),
					  System->IsHiddenByThinAirFrom(ElevenMetresSquared));
	}

	/** `health_percent_per_ten_fervour_spent`, read by `FCataclysmWarFervour::NoteFervourSpentOrDrained`: nothing for 20 spent
	 *  without it; with 5 of it, two steps of 5% of 10,000. */
	void ProbeHealthPerTenFervourSpent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = nullptr;
		UCataclysmAbilitySystemComponent* System = SpendsHolder(Test, World, Holder);
		if (!System)
		{
			return;
		}
		const float Plain = FCataclysmWarFervour::NoteFervourSpentOrDrained(System, 20.0f);
		GrantFlat(Holder, FCataclysmWarFervour::HealthPerTenFervourSpentStat, 5.0f);
		const float Held = FCataclysmWarFervour::NoteFervourSpentOrDrained(System, 20.0f);
		Test.TestEqual(TEXT("health_percent_per_ten_fervour_spent: control, nothing without it"), Plain, 0.0f);
		Test.TestEqual(TEXT("and 1,000 for 20 spent with 5 of it, so NoteFervourSpentOrDrained really reads it"), Held, 1000.0f,
					   0.001f);
	}

	// ------------------------------------------------------------------------
	// THE DEATH TREES' SEVEN STATS WITH NO ATTRIBUTE AND, UNTIL WINDOW death3-w3, NO PROBE (slices C6d1, C6d2 and C6e).
	// Each grants the stat to a holder on the players' team and asks the code that reads it, with and without.
	// ------------------------------------------------------------------------

	/** One Imp of `Holder`'s, a metre to its side, with a deep pool of health. */
	ACataclysmMinion* DeathProbeImp(ACataclysmEnemyCharacter* Holder)
	{
		ACataclysmMinion* Imp = Holder ? ACataclysmMinion::Spawn(Holder, FVector(0, 1 * M, 0), /*Lifetime=*/60.0f,
																 /*bBurns=*/false, TEXT("Imp")) : nullptr;
		if (UAbilitySystemComponent* ImpSystem = UCataclysmTargeting::AbilitySystemOf(Imp))
		{
			ImpSystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100'000.0f);
			ImpSystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100'000.0f);
		}
		return Imp;
	}

	float DeathProbeHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** One blow of `Creature`'s on `Target` that can be neither evaded nor critical, and what it took from health. */
	float DeathProbeBlowLoss(ACataclysmEnemyCharacter* Creature, AActor* Target)
	{
		const float Was = DeathProbeHealthOf(Target);
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotCriticallyStrike = true;
		UCataclysmSkillEffects::ApplyHit(Creature, Target, 100.0f, FGameplayTagContainer(), Delivery);
		return Was - DeathProbeHealthOf(Target);
	}

	/** `immune_to_slow`, read by `UCataclysmSkillTemplate::IsImmuneTo` for "Slow" (Ringed in Bone). */
	/** `immune_to_crowd_control`, read by `UCataclysmSkillTemplate::IsImmuneTo`. The War trees' slice E1 (2026-11-27). */
	void ProbeImmuneToCrowdControl(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		if (!Holder)
		{
			return;
		}
		SiphonLines(Holder, {});
		const bool bPlain = UCataclysmSkillTemplate::IsImmuneTo(Holder, TEXT("Knockdown"));
		SiphonLines(Holder, {SiphonStat(TEXT("immune_to_crowd_control"), 1.0f)});
		const bool bHeld = UCataclysmSkillTemplate::IsImmuneTo(Holder, TEXT("Knockdown"));
		Test.TestFalse(TEXT("immune_to_crowd_control: control, a character without it is not immune"), bPlain);
		Test.TestTrue(TEXT("and with it IsImmuneTo answers Knockdown, so it really reads it"), bHeld);
	}

	/** `immune_to_stun`, read by `UCataclysmSkillTemplate::IsImmuneTo`. The War trees' slice E1 (2026-11-27). */
	void ProbeImmuneToStun(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		if (!Holder)
		{
			return;
		}
		SiphonLines(Holder, {});
		const bool bPlain = UCataclysmSkillTemplate::IsImmuneTo(Holder, TEXT("Stun"));
		SiphonLines(Holder, {SiphonStat(TEXT("immune_to_stun"), 1.0f)});
		const bool bHeld = UCataclysmSkillTemplate::IsImmuneTo(Holder, TEXT("Stun"));
		Test.TestFalse(TEXT("immune_to_stun: control, a character without it is not immune"), bPlain);
		Test.TestTrue(TEXT("and with it IsImmuneTo answers Stun, so it really reads it"), bHeld);
	}

	/** `immune_to_stagger`, read by `UCataclysmSkillTemplate::IsImmuneTo`. The War trees' slice E1 (2026-11-27). */
	void ProbeImmuneToStagger(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		if (!Holder)
		{
			return;
		}
		SiphonLines(Holder, {});
		const bool bPlain = UCataclysmSkillTemplate::IsImmuneTo(Holder, TEXT("Stagger"));
		SiphonLines(Holder, {SiphonStat(TEXT("immune_to_stagger"), 1.0f)});
		const bool bHeld = UCataclysmSkillTemplate::IsImmuneTo(Holder, TEXT("Stagger"));
		Test.TestFalse(TEXT("immune_to_stagger: control, a character without it is not immune"), bPlain);
		Test.TestTrue(TEXT("and with it IsImmuneTo answers Stagger, so it really reads it"), bHeld);
	}

	void ProbeImmuneToSlow(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		if (!Holder)
		{
			return;
		}
		SiphonLines(Holder, {});
		const bool bPlain = UCataclysmSkillTemplate::IsImmuneTo(Holder, TEXT("Slow"));
		SiphonLines(Holder, {SiphonStat(TEXT("immune_to_slow"), 1.0f)});
		const bool bHeld = UCataclysmSkillTemplate::IsImmuneTo(Holder, TEXT("Slow"));
		Test.TestFalse(TEXT("immune_to_slow: control, a character without it is slowed"), bPlain);
		Test.TestTrue(TEXT("and with it IsImmuneTo answers Slow, so it really reads it"), bHeld);
	}

	/** `minion_movement_speed`, read by `UCataclysmCommand::CommandedWalkSpeedCmPerSecond` (Hasty Dead). */
	void ProbeMinionMovementSpeed(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		ACataclysmMinion* Imp = DeathProbeImp(Holder);
		if (!Holder || !Test.TestNotNull(TEXT("an Imp of the holder's"), Imp))
		{
			return;
		}
		SiphonLines(Holder, {});
		const float Plain = UCataclysmCommand::CommandedWalkSpeedCmPerSecond(Imp);
		SiphonLines(Holder, {TPair<FName, FCataclysmStatModifier>(
								FName(TEXT("minion_movement_speed")),
								SiphonRow(50.0f, ECataclysmStatScale::Fixed, 0.0f, ECataclysmStatBucket::Increased))});
		const float Held = UCataclysmCommand::CommandedWalkSpeedCmPerSecond(Imp);
		Test.TestTrue(TEXT("minion_movement_speed: set-up, the Imp has a walk"), Plain > 0.0f);
		Test.TestEqual(TEXT("and 50% increased makes it 1.5 times, so CommandedWalkSpeedCmPerSecond really reads it"),
					   Plain > 0.0f ? Held / Plain : 0.0f, 1.5f, 0.001f);
	}

	/**
	 * `blows_on_you_build_double_minion_threat`, read by `UCataclysmMinionThreat::NoteBlow` (Guard the Master, slice M3 of
	 * the minion threat build). A creature's blow on a player without it builds 10 against the player; another's, with
	 * it, builds 20.
	 */
	void ProbeBlowsOnYouBuildDoubleMinionThreat(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmPlayerState* PlayerState = World->SpawnActor<ACataclysmPlayerState>();
		ACataclysmPlayerCharacter* Player =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		ACataclysmEnemyCharacter* Plain = RavagerReworkCreatureNear(Test, World);
		ACataclysmEnemyCharacter* Held = RavagerReworkCreatureNear(Test, World);
		UCataclysmMinionThreat* Threat = UCataclysmMinionThreat::In(World);
		if (!PlayerState || !Player || !Plain || !Held || !Test.TestNotNull(TEXT("the threat subsystem"), Threat))
		{
			return;
		}
		Player->SetPlayerState(PlayerState);
		Player->OnRep_PlayerState();
		UCataclysmAbilitySystemComponent* System = PlayerState->GetCataclysmAbilitySystemComponent();
		if (!Test.TestNotNull(TEXT("a player with an ability system"), System))
		{
			return;
		}
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000.0f);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000.0f);
		Threat->ForgetAllForTest();
		GrantFlats(Player, {});
		UCataclysmMinionThreat::NoteBlow(Plain, Player);
		GrantFlats(Player, {{FName(UCataclysmMinionThreat::DoubleThreatStat), 1.0f}});
		UCataclysmMinionThreat::NoteBlow(Held, Player);
		Test.TestEqual(TEXT("blows_on_you_build_double_minion_threat: control, without it a blow on the player builds 10"),
					   Threat->ThreatOf(Player, Plain).AgainstPlayer, 10.0f, 0.001f);
		Test.TestEqual(TEXT("and with it a blow builds 20, so NoteBlow really reads it"),
					   Threat->ThreatOf(Player, Held).AgainstPlayer, 20.0f, 0.001f);
	}

	/** `minion_damage_taken`, read by `UCataclysmDamageCalculation`'s step 6a (Grave Pact). */
	void ProbeMinionDamageTaken(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		ACataclysmEnemyCharacter* Creature = RavagerReworkCreatureNear(Test, World);
		ACataclysmMinion* Imp = DeathProbeImp(Holder);
		if (!Holder || !Creature || !Test.TestNotNull(TEXT("an Imp of the holder's"), Imp))
		{
			return;
		}
		Creature->SetAttackDamage(100.0f);
		SiphonLines(Holder, {});
		const float Plain = DeathProbeBlowLoss(Creature, Imp);
		SiphonLines(Holder, {TPair<FName, FCataclysmStatModifier>(
								FName(TEXT("minion_damage_taken")),
								SiphonRow(-30.0f, ECataclysmStatScale::Fixed, 0.0f, ECataclysmStatBucket::More))});
		const float Held = DeathProbeBlowLoss(Creature, Imp);
		Test.TestTrue(TEXT("minion_damage_taken: set-up, the blow hurt the Imp"), Plain > 0.0f);
		Test.TestEqual(TEXT("and 30% less makes it 0.7 of that, so the damage calculation really reads it"),
					   Plain > 0.0f ? Held / Plain : 0.0f, 0.7f, 0.001f);
	}

	/** `interpose_chance`, read by `UCataclysmVitalAttributeSet` as a blow lands (Interpose), its roll pinned. */
	void ProbeInterposeChance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		IConsoleVariable* Roll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.InterposeRoll"));
		if (!Test.TestNotNull(TEXT("the Interpose roll can be pinned"), Roll))
		{
			return;
		}
		const float WasPinned = Roll->GetFloat();
		Roll->Set(0.0f, ECVF_SetByConsole);
		ON_SCOPE_EXIT { Roll->Set(WasPinned, ECVF_SetByConsole); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		ACataclysmEnemyCharacter* Creature = RavagerReworkCreatureNear(Test, World);
		ACataclysmMinion* Imp = DeathProbeImp(Holder);
		if (!Holder || !Creature || !Test.TestNotNull(TEXT("an Imp of the holder's"), Imp))
		{
			return;
		}
		Holder->SetHealth(100'000.0f);
		Creature->SetAttackDamage(100.0f);
		SiphonLines(Holder, {});
		const float Plain = DeathProbeBlowLoss(Creature, Holder);
		SiphonLines(Holder, {SiphonStat(UCataclysmAbilitySystemComponent::InterposeChanceStat, 100.0f)});
		const float Held = DeathProbeBlowLoss(Creature, Holder);
		Test.TestTrue(TEXT("interpose_chance: control, without it the holder takes the blow"), Plain > 0.0f);
		Test.TestEqual(TEXT("and with it the Imp takes it instead, so the landing blow really reads it"), Held, 0.0f,
					   0.001f);
	}

	/** `crit_multiplier_increases_to_poison_and_bleed_percent`, read by
	 *  `UCataclysmAbilitySystemComponent::LethalDoseLentBy` for `UCataclysmAilments::RollOnLandedBlow` (Lethal Dose). */
	void ProbeLethalDose(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		UCataclysmAbilitySystemComponent* System =
			Holder ? Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
		if (!System)
		{
			return;
		}
		const TPair<FName, FCataclysmStatModifier> CritIncreases(
			FName(TEXT("crit_multiplier")),
			SiphonRow(100.0f, ECataclysmStatScale::Fixed, 0.0f, ECataclysmStatBucket::Increased));
		SiphonLines(Holder, {CritIncreases});
		const float Plain = UCataclysmAbilitySystemComponent::LethalDoseLentBy(System);
		SiphonLines(Holder, {CritIncreases,
							 SiphonStat(UCataclysmAbilitySystemComponent::CritIncreasesToAilmentsStat, 50.0f)});
		const float Held = UCataclysmAbilitySystemComponent::LethalDoseLentBy(System);
		Test.TestEqual(TEXT("crit_multiplier_increases_to_poison_and_bleed_percent: control, nothing lent without it"),
					   Plain, 0.0f, 0.001f);
		Test.TestEqual(TEXT("and with 50 half of the 100 increased is lent, so LethalDoseLentBy really reads it"), Held,
					   50.0f, 0.001f);
	}

	/** `movement_passes_through_enemies`, read by `UCataclysmMovementSkill::PassesThroughEnemiesFor` (Hollow Step). */
	void ProbeMovementPassesThroughEnemies(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Holder = RavagerReworkHolder(Test, World);
		if (!Holder)
		{
			return;
		}
		const FGameplayTagContainer MovementTags;
		SiphonLines(Holder, {});
		const bool bPlain = UCataclysmMovementSkill::PassesThroughEnemiesFor(Holder, MovementTags);
		SiphonLines(Holder, {SiphonStat(UCataclysmMovementSkill::PassesThroughEnemiesStat, 1.0f)});
		const bool bHeld = UCataclysmMovementSkill::PassesThroughEnemiesFor(Holder, MovementTags);
		Test.TestFalse(TEXT("movement_passes_through_enemies: control, a skill without it is stopped by enemies"), bPlain);
		Test.TestTrue(TEXT("and with it the movement skill passes through, so PassesThroughEnemiesFor really reads it"),
					  bHeld);
	}

	/**
	 * `charge_turn_degrees`, read by `UCataclysmMovementSkill::BeginAdvance` as a walked charge sets out (WAR-SHD-M-6,
	 * issue #3119). Two users each start a walked charge aimed along +X: the plain one has nothing to turn, and the one
	 * carrying 90 has 90.
	 */
	void ProbeChargeTurnDegrees(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const auto TurnLeftAfterSettingOut = [World](const FVector& Home, float Degrees) -> float
		{
			FScopedSwinger User(World, Home);
			if (Degrees > 0.0f)
			{
				TMap<FName, FCataclysmStatInputs> Inputs;
				CarryFlat(Inputs, UCataclysmMovementSkill::ChargeTurnDegreesStat, Degrees);
				User.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
			}
			const FGameplayAbilitySpecHandle Handle = User.AbilitySystem->GiveAbilityInSlot(
				UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Movement, /*Level=*/100, User.Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? User.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmMovementSkill* Charge = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (!Charge)
			{
				return -1.0f;
			}
			Charge->SkillName = TEXT("A walked charge");
			Charge->Params = UCataclysmSkillShapes::ParseParams(TEXT("Mode=Charge; Range=10; Radius=2; Duration=1"));
			Charge->SkillTags = UCataclysmSkillShapes::TagsFromCell(MovementRiderTags);
			return User.AbilitySystem->TryActivateAbility(Handle) ? Charge->TurnDegreesLeft : -1.0f;
		};
		const float Plain = TurnLeftAfterSettingOut(FVector::ZeroVector, 0.0f);
		const float Carrying = TurnLeftAfterSettingOut(FVector(0.0f, 3000.0f, 0.0f), 90.0f);
		Test.TestEqual(TEXT("charge_turn_degrees: control, a walked charge with no row has nothing to turn"), Plain, 0.0f,
					   0.01f);
		Test.TestEqual(TEXT("and with 90 it has 90, so BeginAdvance really reads it"), Carrying, 90.0f, 0.01f);
	}

	// ======================================================================
	// THE NECROMANCER'S DETONATIONS, the finishing of the Death Cataclysm, slice C (2026-11-26): every stat with no
	// attribute `UCataclysmDetonation` and `UCataclysmHordeAscendant` read, each probed against the reader, with a control.
	// ======================================================================

	/** An Imp of `Summoner`'s `AlongX` along +X, told Summon Imp's 3 m explosion radius. */
	ACataclysmMinion* DetonationProbeImp(AActor* Summoner, float AlongX)
	{
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Summoner, FVector(AlongX, 0.0f, 0.0f), /*Lifetime=*/20.0f,
														/*bBurns=*/false, TEXT("Imp"));
		if (Imp)
		{
			Imp->RecordExplosionRadius(3.0f * M);
		}
		return Imp;
	}

	/** A 4 m swing granted to `Fighter`, for a detonation to be the hit of. */
	UCataclysmStrikeSkill* DetonationProbeSkill(FScopedFighter& Fighter)
	{
		const FGameplayAbilitySpecHandle Handle = Fighter.AbilitySystem->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/1, Fighter.Actor);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Fighter.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmStrikeSkill* Strike = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Strike)
		{
			Strike->SkillName = TEXT("A probing swing");
			Strike->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=4; Angle=90"));
		}
		return Strike;
	}

	/** A class resource pool of 150 for `Fighter`, holding `Held`. */
	void DetonationProbePool(FScopedFighter& Fighter, float Held)
	{
		if (!Fighter.AbilitySystem->GetSet<UCataclysmClassResourceAttributeSet>())
		{
			Fighter.AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Fighter.Actor));
		}
		Fighter.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
		Fighter.AbilitySystem->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
													   Held);
	}

	/** How many ground zones `Owner` has left. */
	int32 DetonationProbeZonesOf(UWorld* World, const AActor* Owner)
	{
		int32 Found = 0;
		for (TActorIterator<ACataclysmGroundZone> Zone(World); Zone; ++Zone)
		{
			Found += IsValid(*Zone) && Zone->GetOwner() == Owner ? 1 : 0;
		}
		return Found;
	}

	/** One increased row on `Stat`, and nothing else. */
	void GrantIncreasedLine(FScopedFighter& Fighter, const TCHAR* Stat, float Value)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Increased;
		Row.Source = ECataclysmModifierSource::PassiveKeystone;
		Row.Value = Value;
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.FindOrAdd(FName(Stat)).Modifiers = {Row};
		Fighter.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
	}

	/**
	 * A probe of a flag `Read` answers: false with no row (THE CONTROL), true with the row at `Value`. `Read` is handed the
	 * fighter and a fresh Imp of its, 3 m along +X.
	 */
	void ProbeDetonationFlag(FAutomationTestBase& Test, const TCHAR* Stat, float Value,
							 TFunction<bool(FScopedFighter&, ACataclysmMinion*)> Read)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/100.0f);
		DetonationProbePool(Fighter, 150.0f);
		GrantFlatLines(Fighter, {});
		ACataclysmMinion* First = DetonationProbeImp(Fighter.Actor, 3.0f * M);
		const bool bPlain = First && Read(Fighter, First);
		GrantFlatLines(Fighter, {{Stat, Value}});
		ACataclysmMinion* Second = DetonationProbeImp(Fighter.Actor, 6.0f * M);
		const bool bHeld = Second && Read(Fighter, Second);
		for (ACataclysmMinion* Each : {First, Second})
		{
			if (IsValid(Each))
			{
				Each->Destroy();
			}
		}
		Test.TestFalse(*FString::Printf(TEXT("%s: control, with no row the reader answers no"), Stat), bPlain);
		Test.TestTrue(*FString::Printf(TEXT("%s: and with %.0f it answers yes, so it is really read"), Stat, Value), bHeld);
	}

	/**
	 * A probe of a stat that acts only beside `Partner`, held at `PartnerValue` in both halves: a detonation of an Imp as
	 * a swing's hit, and `Count` what came of it. THE CONTROL is the partner alone.
	 */
	void ProbeDetonationPair(FAutomationTestBase& Test, const TCHAR* Stat, float Value, const TCHAR* Partner,
							 float PartnerValue, TFunction<int32(UWorld*, FScopedFighter&)> Count)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const auto Once = [&](bool bWithTheStat, float AlongY) -> int32
		{
			FScopedFighter Fighter(World, /*AttackDamage=*/100.0f);
			DetonationProbePool(Fighter, 150.0f);
			if (bWithTheStat)
			{
				GrantFlatLines(Fighter, {{Partner, PartnerValue}, {Stat, Value}});
			}
			else
			{
				GrantFlatLines(Fighter, {{Partner, PartnerValue}});
			}
			UCataclysmStrikeSkill* Strike = DetonationProbeSkill(Fighter);
			ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Fighter.Actor, FVector(3.0f * M, AlongY, 0.0f), 20.0f, false,
															TEXT("Imp"));
			if (!Strike || !Imp)
			{
				return -1;
			}
			Imp->RecordExplosionRadius(3.0f * M);
			UCataclysmDetonation::Detonate(Imp, Strike);
			return Count(World, Fighter);
		};
		const int32 Plain = Once(false, 0.0f);
		const int32 Held = Once(true, 200.0f * M);
		Test.TestEqual(*FString::Printf(TEXT("%s: control, %s alone makes nothing"), Stat, Partner), Plain, 0);
		Test.TestEqual(*FString::Printf(TEXT("%s: and with it, one, so the detonation really reads it"), Stat), Held, 1);
	}

	void ProbeWeaponSkillsDetonateOwnMinions(FAutomationTestBase& Test)
	{
		ProbeDetonationFlag(Test, UCataclysmDetonation::WeaponSkillsDetonateOwnMinionsStat, 1.0f,
			[](FScopedFighter& Fighter, ACataclysmMinion*) {
				return UCataclysmDetonation::WeaponSkillsDetonateOwnMinions(Fighter.Actor); });
	}

	void ProbeDetonatesWhenReleased(FAutomationTestBase& Test)
	{
		ProbeDetonationFlag(Test, UCataclysmDetonation::DetonatesWhenReleasedStat, 1.0f,
			[](FScopedFighter&, ACataclysmMinion* Imp) { return UCataclysmDetonation::DetonateOnRelease(Imp); });
	}

	void ProbeExplodesAtLifespanEndChance(FAutomationTestBase& Test)
	{
		ProbeDetonationFlag(Test, UCataclysmDetonation::ExplodesAtLifespanEndChanceStat, 100.0f,
			[](FScopedFighter&, ACataclysmMinion* Imp) { return UCataclysmDetonation::RipenAtLifespanEnd(Imp); });
	}

	void ProbeDetonateOnContact(FAutomationTestBase& Test)
	{
		ProbeDetonationFlag(Test, UCataclysmDetonation::DetonateOnContactStat, 1.0f,
			[](FScopedFighter&, ACataclysmMinion* Imp) { return UCataclysmDetonation::IsALivingBomb(Imp); });
	}

	void ProbeMinionsCastYourSkillsWithinMetres(FAutomationTestBase& Test)
	{
		ProbeDetonationFlag(Test, UCataclysmHordeAscendant::ReachMetresStat, 10.0f,
			[](FScopedFighter& Fighter, ACataclysmMinion*) { return UCataclysmHordeAscendant::Holds(Fighter.Actor); });
	}

	void ProbeDetonationArea(FAutomationTestBase& Test)
	{
		// `minion_detonation_area`, read by `UCataclysmDetonation::AreaMultiplierFor` (Made Room). 1 with no row, 1.5
		// with 50% increased.
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/100.0f);
		ACataclysmMinion* Imp = DetonationProbeImp(Fighter.Actor, 3.0f * M);
		if (!Test.TestNotNull(TEXT("minion_detonation_area: an Imp"), Imp))
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
		const float Plain = UCataclysmDetonation::AreaMultiplierFor(Imp);
		GrantIncreasedLine(Fighter, UCataclysmDetonation::DetonationAreaStat, 50.0f);
		const float Held = UCataclysmDetonation::AreaMultiplierFor(Imp);
		Test.TestEqual(TEXT("minion_detonation_area: control, 1 with no row"), Plain, 1.0f, 0.0001f);
		Test.TestEqual(TEXT("and 1.5 with 50% increased, so it is really read"), Held, 1.5f, 0.0001f);
	}

	void ProbeDetonationRotSeconds(FAutomationTestBase& Test)
	{
		ProbeDetonationPair(Test, UCataclysmDetonation::RotSecondsStat, 4.0f, UCataclysmDetonation::RotPercentStat, 10.0f,
			[](UWorld* World, FScopedFighter& Fighter) { return DetonationProbeZonesOf(World, Fighter.Actor); });
	}

	void ProbeDetonationRotPercent(FAutomationTestBase& Test)
	{
		ProbeDetonationPair(Test, UCataclysmDetonation::RotPercentStat, 10.0f, UCataclysmDetonation::RotSecondsStat, 4.0f,
			[](UWorld* World, FScopedFighter& Fighter) { return DetonationProbeZonesOf(World, Fighter.Actor); });
	}

	void ProbeDetonationRaisesHuskChance(FAutomationTestBase& Test)
	{
		ProbeDetonationPair(Test, UCataclysmDetonation::RaisesHuskChanceStat, 100.0f, UCataclysmDetonation::HuskSecondsStat,
			8.0f, [](UWorld*, FScopedFighter& Fighter)
			{ return UCataclysmCommand::MinionsOfTypeCommandedBy(Fighter.Actor, TEXT("Husk")).Num(); });
	}

	void ProbeDetonationHuskSeconds(FAutomationTestBase& Test)
	{
		ProbeDetonationPair(Test, UCataclysmDetonation::HuskSecondsStat, 8.0f, UCataclysmDetonation::RaisesHuskChanceStat,
			100.0f, [](UWorld*, FScopedFighter& Fighter)
			{ return UCataclysmCommand::MinionsOfTypeCommandedBy(Fighter.Actor, TEXT("Husk")).Num(); });
	}

	void ProbeDetonationSpread(FAutomationTestBase& Test, const TCHAR* Stat, float Value, const TCHAR* Partner,
							   float PartnerValue)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const auto Once = [&](bool bWithTheStat, float AlongY) -> bool
		{
			FScopedFighter Fighter(World, /*AttackDamage=*/100.0f);
			if (bWithTheStat)
			{
				GrantFlatLines(Fighter, {{Partner, PartnerValue}, {Stat, Value}});
			}
			else
			{
				GrantFlatLines(Fighter, {{Partner, PartnerValue}});
			}
			UCataclysmStrikeSkill* Strike = DetonationProbeSkill(Fighter);
			ACataclysmMinion* First =
				ACataclysmMinion::Spawn(Fighter.Actor, FVector(3.0f * M, AlongY, 0.0f), 20.0f, false, TEXT("Imp"));
			ACataclysmMinion* Beyond =
				ACataclysmMinion::Spawn(Fighter.Actor, FVector(4.0f * M, AlongY, 0.0f), 20.0f, false, TEXT("Imp"));
			if (!Strike || !First || !Beyond)
			{
				return false;
			}
			First->RecordExplosionRadius(3.0f * M);
			Beyond->RecordExplosionRadius(3.0f * M);
			UCataclysmDetonation::Detonate(First, Strike);
			const bool bTaken = !IsValid(Beyond) || Beyond->IsActorBeingDestroyed();
			if (IsValid(Beyond))
			{
				Beyond->Destroy();
			}
			return bTaken;
		};
		const bool bPlain = Once(false, 0.0f);
		const bool bHeld = Once(true, 200.0f * M);
		Test.TestFalse(*FString::Printf(TEXT("%s: control, %s alone takes no Imp beside the one detonated"), Stat, Partner),
					   bPlain);
		Test.TestTrue(*FString::Printf(TEXT("%s: and with it the chain takes it, so it is really read"), Stat), bHeld);
	}

	void ProbeDetonationSpreadsPercent(FAutomationTestBase& Test)
	{
		ProbeDetonationSpread(Test, UCataclysmDetonation::SpreadPercentStat, 40.0f,
							  UCataclysmDetonation::SpreadRadiusMetresStat, 3.0f);
	}

	void ProbeDetonationSpreadRadiusMetres(FAutomationTestBase& Test)
	{
		ProbeDetonationSpread(Test, UCataclysmDetonation::SpreadRadiusMetresStat, 3.0f,
							  UCataclysmDetonation::SpreadPercentStat, 40.0f);
	}

	void ProbeFervourOnMinionDetonatedReserveMultiple(FAutomationTestBase& Test)
	{
		// `fervour_on_minion_detonated_reserve_multiple`, read by `UCataclysmDetonation::Detonate` (Last Breath). An Imp
		// holding 20 back is detonated with the pool emptied first. THE CONTROL: with no row the pool stays at nought.
		// With 2, it holds 40.
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const auto Once = [&](bool bWithTheRow, float AlongY) -> float
		{
			FScopedFighter Fighter(World, /*AttackDamage=*/100.0f);
			DetonationProbePool(Fighter, 150.0f);
			if (bWithTheRow)
			{
				GrantFlatLines(Fighter, {{UCataclysmDetonation::FervourPerReserveMultipleStat, 2.0f}});
			}
			else
			{
				GrantFlatLines(Fighter, {});
			}
			UCataclysmStrikeSkill* Strike = DetonationProbeSkill(Fighter);
			ACataclysmMinion* Imp =
				ACataclysmMinion::Spawn(Fighter.Actor, FVector(3.0f * M, AlongY, 0.0f), 20.0f, false, TEXT("Imp"));
			if (!Strike || !Imp)
			{
				return -1.0f;
			}
			Imp->RecordExplosionRadius(3.0f * M);
			UCataclysmCommand::HoldReserve(Fighter.Actor, Imp, 20.0f);
			Fighter.AbilitySystem->SetNumericAttributeBase(
				UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);
			UCataclysmDetonation::Detonate(Imp, Strike);
			return Fighter.AbilitySystem->GetNumericAttribute(
				UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
		};
		const float Plain = Once(false, 0.0f);
		const float Held = Once(true, 200.0f * M);
		Test.TestEqual(TEXT("fervour_on_minion_detonated_reserve_multiple: control, nothing with no row"), Plain, 0.0f,
					   0.01f);
		Test.TestEqual(TEXT("and twice the 20 held back with 2, so the detonation really reads it"), Held, 40.0f, 0.01f);
	}

	void ProbeMinionExtraRaiseChance(FAutomationTestBase& Test)
	{
		// `minion_extra_raise_chance`, read by `UCataclysmSummonSkill::RaiseOneMoreIfRolled` (Teeming Grave, and Rise
		// Together). One summon of an Imp: one Imp with no row (THE CONTROL), two at 100.
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const auto Once = [&](bool bWithTheRow) -> int32
		{
			FScopedFighter Fighter(World, /*AttackDamage=*/100.0f);
			DetonationProbePool(Fighter, 150.0f);
			if (bWithTheRow)
			{
				GrantFlatLines(Fighter, {{UCataclysmDetonation::ExtraRaiseChanceStat, 100.0f}});
			}
			else
			{
				GrantFlatLines(Fighter, {});
			}
			const FGameplayAbilitySpecHandle Handle = Fighter.AbilitySystem->GiveAbilityInSlot(
				UCataclysmSummonSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/1, Fighter.Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? Fighter.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmSummonSkill* Summon = Spec ? Cast<UCataclysmSummonSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (!Summon)
			{
				return -1;
			}
			Summon->SkillName = TEXT("A probing summon");
			Summon->Params = UCataclysmSkillShapes::ParseParams(TEXT("Minions=Imp:1; Duration=20"));
			Summon->SummonOne();
			const TArray<ACataclysmMinion*> Imps = UCataclysmCommand::MinionsOfTypeCommandedBy(Fighter.Actor, TEXT("Imp"));
			for (ACataclysmMinion* Each : Imps)
			{
				Each->Destroy();
			}
			return Imps.Num();
		};
		const int32 Plain = Once(false);
		const int32 Held = Once(true);
		Test.TestEqual(TEXT("minion_extra_raise_chance: control, one Imp with no row"), Plain, 1);
		Test.TestEqual(TEXT("and two at 100, so the summon really reads it"), Held, 2);
	}

	void ProbeMinionSkillCopyDamagePercent(FAutomationTestBase& Test)
	{
		// `minion_skill_copy_damage_percent`, read by `UCataclysmHordeAscendant::EveryFollowerNearCasts`. The reach held at
		// 10 m, an Imp 5 m away, an all-round strike: no cast with no share (THE CONTROL), one at 10.
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FCataclysmWeaponSkill Skill;
		Skill.Name = TEXT("A probing strike");
		Skill.Slot = ECataclysmAbilitySlot::Heavy;
		Skill.Shape = ECataclysmSkillShape::Strike;
		Skill.Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=360"));
		Skill.DamagePercent = 100.0f;
		const auto Once = [&](bool bWithTheRow, float /*AlongY*/) -> int32
		{
			FScopedFighter Fighter(World, /*AttackDamage=*/100.0f);
			if (bWithTheRow)
			{
				GrantFlatLines(Fighter, {{UCataclysmHordeAscendant::ReachMetresStat, 10.0f},
										 {UCataclysmHordeAscendant::DamagePercentStat, 10.0f}});
			}
			else
			{
				GrantFlatLines(Fighter, {{UCataclysmHordeAscendant::ReachMetresStat, 10.0f}});
			}
			// THE FIGHTER STANDS AT THE ORIGIN, having no body to move: the Imp 5 m from it in both halves.
			ACataclysmMinion* Imp =
				ACataclysmMinion::Spawn(Fighter.Actor, FVector(5.0f * M, 0.0f, 0.0f), 20.0f, false, TEXT("Imp"));
			if (!Imp)
			{
				return -1;
			}
			ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
			return UCataclysmHordeAscendant::EveryFollowerNearCasts(Fighter.Actor, Skill, FVector(6.0f * M, 0.0f, 0.0f));
		};
		const int32 Plain = Once(false, 0.0f);
		const int32 Held = Once(true, 200.0f * M);
		Test.TestEqual(TEXT("minion_skill_copy_damage_percent: control, no cast with no share"), Plain, 0);
		Test.TestEqual(TEXT("and one at 10, so the vow really reads it"), Held, 1);
	}

	/**
	 * `minion_detonation_damage`, read by `UCataclysmDetonation::DamageMultiplierFor` through the summoner's
	 * `MultiplierForStatAgainst` with the minion named. Shipped scaled by the minion's fellows (Close Packed), the
	 * summoner's own stacks (Bursting Ranks) and the minion's age (Swollen); own stacks prove the ask. 50% increased for
	 * one stack: 1 before it is granted (THE CONTROL), 1.5 after.
	 */
	void ProbeScaledMinionDetonationDamage(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
		const FName Key(TEXT("Probe_minion_detonation_damage"));
		FCataclysmStatModifier PerStack;
		PerStack.Bucket = ECataclysmStatBucket::Increased;
		PerStack.Source = ECataclysmModifierSource::PassiveKeystone;
		PerStack.Value = 50.0f;
		PerStack.Scale = ECataclysmStatScale::PerOwnStack;
		PerStack.ScaleStep = 1.0f;
		PerStack.ScaleMaxSteps = 1;
		PerStack.StackKey = Key;
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.FindOrAdd(FName(UCataclysmDetonation::DetonationDamageStat)).Modifiers = {PerStack};
		Summoner.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		ACataclysmMinion* Imp = DetonationProbeImp(Summoner.Actor, 3.0f * M);
		if (!Test.TestNotNull(TEXT("minion_detonation_damage: an Imp"), Imp))
		{
			return;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
		const float Before = UCataclysmDetonation::DamageMultiplierFor(Imp);
		Summoner.AbilitySystem->GrantOwnStack(Key, /*WindowSeconds=*/60.0f, /*Cap=*/1);
		const float After = UCataclysmDetonation::DamageMultiplierFor(Imp);
		Test.TestEqual(TEXT("minion_detonation_damage: control, 1 before the stack"), Before, 1.0f, 0.0001f);
		Test.TestEqual(TEXT("and 1.5 with one stack, so it is asked with the summoner's state"), After, 1.5f, 0.0001f);
	}

	/**
	 * THE NECROMANCER'S REMAINS, the Death finish's slice D (2026-11-26): each of its thirteen stats, read by
	 * `UCataclysmRemains` or `UCataclysmBoneGiants` off a swinger with no tags. EACH CONTROL IS THE SAME CALL BEFORE THE
	 * STAT IS GRANTED. A dead Imp of the swinger's stands in for a dead creature where only its figures are read; the
	 * Abomination's two and Plague Pit's need a Common creature of the monsters' side. Rolls are pinned at nought, so a
	 * chance above nought succeeds. What each does in play is `Cataclysm.Remains.`'s.
	 */
	void ProbeRemains(FAutomationTestBase& Test, int32 Which)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT
		{
			UCataclysmRemains::PinnedRollForTests = -1.0f;
			World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		};
		UCataclysmRemains::PinnedRollForTests = 0.0f;

		FScopedSwinger Holder(World, FVector::ZeroVector);
		Holder.Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 200.0f);
		ACataclysmMinion* Dead = ImpToldItsExplosion(Test, Holder.Actor, FVector(0.5f * M, 0, 0));
		if (!Dead)
		{
			return;
		}
		const FVector Near(0.5f * M, 0, 0);
		const auto Remains = [&Holder, Dead, &Near]()
		{
			return UCataclysmRemains::LeaveFor(Holder.Actor, Dead, Near, /*bEvenWithoutTheFlag=*/true);
		};
		const auto RemainsIn = [World]()
		{
			int32 Count = 0;
			for (TActorIterator<ACataclysmRemainsMarker> It(World); It; ++It)
			{
				Count += IsValid(*It) ? 1 : 0;
			}
			return Count;
		};

		switch (Which)
		{
		case 0:
		{
			const bool bPlain = UCataclysmRemains::LeaveFor(Holder.Actor, Dead, Near) != nullptr;
			GrantFlat(Holder.Actor, UCataclysmRemains::RemainsLeftStat, 1.0f);
			const bool bWith = UCataclysmRemains::LeaveFor(Holder.Actor, Dead, Near) != nullptr;
			Test.TestFalse(TEXT("remains_left: control, without it no remains are left"), bPlain);
			Test.TestTrue(TEXT("and with it remains are left, so UCataclysmRemains::LeaveFor really reads it"), bWith);
			return;
		}
		case 1:
		{
			Remains();
			const bool bPlain = UCataclysmRemains::ChooseToRaiseOn(Holder.Actor, FVector::ZeroVector) != nullptr;
			GrantFlat(Holder.Actor, UCataclysmRemains::RaiseReachMetresStat, 1.0f);
			const bool bWith = UCataclysmRemains::ChooseToRaiseOn(Holder.Actor, FVector::ZeroVector) != nullptr;
			Test.TestFalse(TEXT("remains_raise_reach_metres: control, without it nothing is raised on remains"), bPlain);
			Test.TestTrue(TEXT("and with 1 metre the remains half a metre off are chosen, so ChooseToRaiseOn reads it"),
						  bWith);
			return;
		}
		case 2:
		{
			const float Plain = UCataclysmRemains::ReserveOnRemains(Holder.Actor, 10.0f);
			GrantFlat(Holder.Actor, UCataclysmRemains::ReservePercentLessStat, 40.0f);
			const float With = UCataclysmRemains::ReserveOnRemains(Holder.Actor, 10.0f);
			Test.TestEqual(TEXT("minion_on_remains_reserve_percent_less: control, 10 stays 10"), Plain, 10.0f, 0.001f);
			Test.TestEqual(TEXT("and 40 less makes it 6, so ReserveOnRemains really reads it"), With, 6.0f, 0.001f);
			return;
		}
		case 3:
		{
			ACataclysmMinion* Raised = ImpToldItsExplosion(Test, Holder.Actor, FVector(0, 2 * M, 0));
			ACataclysmMinion* Again = ImpToldItsExplosion(Test, Holder.Actor, FVector(0, -2 * M, 0));
			ACataclysmRemainsMarker* First = Remains();
			if (!Raised || !Again || !Test.TestNotNull(TEXT("set-up: remains"), First))
			{
				return;
			}
			const bool bPlainConsumed = UCataclysmRemains::RaiseOn(Holder.Actor, Raised, First);
			ACataclysmRemainsMarker* Second = Remains();
			GrantFlat(Holder.Actor, UCataclysmRemains::KeptOnRaiseChanceStat, 50.0f);
			const bool bWithConsumed = UCataclysmRemains::RaiseOn(Holder.Actor, Again, Second);
			Test.TestTrue(TEXT("remains_kept_on_raise_chance: control, without it a raise consumes the remains"),
						  bPlainConsumed);
			Test.TestFalse(TEXT("and with it (roll pinned at nought) they are kept, so RaiseOn really reads it"),
						   bWithConsumed);
			return;
		}
		case 4:
		{
			Remains();
			const int32 Plain = UCataclysmRemains::DetonateWhere(Holder.Actor, [](const AActor&) { return true; });
			GrantFlat(Holder.Actor, UCataclysmRemains::DetonateStat, 1.0f);
			const int32 With = UCataclysmRemains::DetonateWhere(Holder.Actor, [](const AActor&) { return true; });
			Test.TestEqual(TEXT("weapon_skills_detonate_remains: control, without it nothing is detonated"), Plain, 0);
			Test.TestEqual(TEXT("and with it the remains are, so DetonateWhere really reads it"), With, 1);
			return;
		}
		case 5:
		case 6:
		{
			ACataclysmRemainsMarker* Left = Remains();
			if (!Test.TestNotNull(TEXT("set-up: remains"), Left))
			{
				return;
			}
			Left->MaximumHealth = 1000.0f;
			Left->Ailments.AddDefaulted(2);
			if (Which == 5)
			{
				const float Plain = UCataclysmRemains::DetonationDamage(Holder.Actor, Left);
				GrantFlat(Holder.Actor, UCataclysmRemains::DetonationPercentStat, 3.0f);
				const float With = UCataclysmRemains::DetonationDamage(Holder.Actor, Left);
				Test.TestEqual(TEXT("remains_detonation_percent_of_maximum_health: control, nought"), Plain, 0.0f, 0.001f);
				Test.TestEqual(TEXT("and 3% of 1,000 with it, so DetonationDamage really reads it"), With, 30.0f, 0.001f);
				return;
			}
			GrantFlat(Holder.Actor, UCataclysmRemains::DetonationPercentStat, 3.0f);
			const float Plain = UCataclysmRemains::DetonationDamage(Holder.Actor, Left);
			GrantFlats(Holder.Actor, {{FName(UCataclysmRemains::DetonationPercentStat), 3.0f},
									  {FName(UCataclysmRemains::IncreasedPerAilmentStat), 10.0f}});
			const float With = UCataclysmRemains::DetonationDamage(Holder.Actor, Left);
			Test.TestEqual(TEXT("remains_detonation_increased_per_ailment: control, 30"), Plain, 30.0f, 0.001f);
			Test.TestEqual(TEXT("and 20% more for two ailments at 10 each, 36, so DetonationDamage really reads it"),
						   With, 36.0f, 0.001f);
			return;
		}
		case 7:
		{
			ACataclysmEnemyCharacter* Enemy =
				World->SpawnActor<ACataclysmEnemyCharacter>(FVector(1.5f * M, 0, 0), FRotator::ZeroRotator);
			const FGameplayTag Necrosis =
				FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Necrosis")), /*ErrorIfNotFound=*/false);
			if (!Test.TestNotNull(TEXT("set-up: a creature"), Enemy) || !Test.TestTrue(TEXT("set-up: the tag"),
																					  Necrosis.IsValid()))
			{
				return;
			}
			const auto Carries = [Enemy, &Necrosis]()
			{
				const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Enemy);
				return Its && Its->HasMatchingGameplayTag(Necrosis);
			};
			const auto WithNecrosis = [&Remains, &Necrosis]()
			{
				ACataclysmRemainsMarker* Left = Remains();
				if (Left)
				{
					Left->MaximumHealth = 100.0f;
					FCataclysmRemainsAilment& Held = Left->Ailments.AddDefaulted_GetRef();
					Held.Ailment = TEXT("Necrosis");
					Held.Tag = Necrosis;
					Held.DamagePerSecond = 1.0f;
					Held.SecondsLeft = 5.0f;
				}
				return Left;
			};
			GrantFlat(Holder.Actor, UCataclysmRemains::DetonationPercentStat, 1.0f);
			UCataclysmRemains::Detonate(Holder.Actor, WithNecrosis());
			const bool bPlain = Carries();
			GrantFlats(Holder.Actor, {{FName(UCataclysmRemains::DetonationPercentStat), 1.0f},
									  {FName(UCataclysmRemains::PassAilmentsStat), 1.0f}});
			UCataclysmRemains::Detonate(Holder.Actor, WithNecrosis());
			Test.TestFalse(TEXT("detonated_remains_pass_ailments: control, without it the creature takes no Necrosis"),
						   bPlain);
			Test.TestTrue(TEXT("and with it the Necrosis the remains held is passed on, so Detonate really reads it"),
						  Carries());
			return;
		}
		case 8:
		{
			ACataclysmRemainsMarker* Plain = Remains();
			UCataclysmAbilitySystemComponent* System = Holder.AbilitySystem;
			FCataclysmStatModifier Longer;
			Longer.Bucket = ECataclysmStatBucket::Increased;
			Longer.Source = ECataclysmModifierSource::PassiveKeystone;
			Longer.Value = 100.0f;
			TMap<FName, FCataclysmStatInputs> Inputs;
			Inputs.FindOrAdd(FName(UCataclysmRemains::RemainsDurationStat)).Modifiers = {Longer};
			System->SetStatInputs(MoveTemp(Inputs));
			ACataclysmRemainsMarker* With = Remains();
			if (!Test.TestNotNull(TEXT("set-up: remains"), Plain) || !Test.TestNotNull(TEXT("set-up: remains"), With))
			{
				return;
			}
			Test.TestEqual(TEXT("remains_duration: control, 10 seconds"), Plain->GetLifeSpan(), 10.0f, 0.01f);
			Test.TestEqual(TEXT("and 100% increased makes 20, so LeaveFor really reads it"), With->GetLifeSpan(), 20.0f,
						   0.01f);
			return;
		}
		case 9:
		{
			const bool bPlain = UCataclysmRemains::LeaveForAFollower(Holder.Actor, Dead, Near) != nullptr;
			GrantFlat(Holder.Actor, UCataclysmRemains::FollowerLeavesChanceStat, 6.0f);
			const bool bWith = UCataclysmRemains::LeaveForAFollower(Holder.Actor, Dead, Near) != nullptr;
			Test.TestFalse(TEXT("minion_leaves_remains_chance: control, without it a follower leaves none"), bPlain);
			Test.TestTrue(TEXT("and with it (roll pinned at nought) one is left, so LeaveForAFollower reads it"), bWith);
			return;
		}
		case 10:
		case 11:
		{
			TArray<ACataclysmEnemyCharacter*> Started;
			for (int32 Index = 0; Index < 4; ++Index)
			{
				ACataclysmEnemyCharacter* Creature = World->SpawnActor<ACataclysmEnemyCharacter>(
					FVector(3 * M, (Index - 2) * 2 * M, 0), FRotator::ZeroRotator);
				if (!Test.TestNotNull(TEXT("set-up: a creature"), Creature))
				{
					return;
				}
				UCataclysmBoneGiants::NoteStartedWith(Creature);
				Started.Add(Creature);
			}
			if (Which == 11)
			{
				const int32 Plain = UCataclysmBoneGiants::KillsNeededFor(Holder.Actor);
				GrantFlat(Holder.Actor, UCataclysmBoneGiants::AbominationKillPercentLessStat, 25.0f);
				const int32 With = UCataclysmBoneGiants::KillsNeededFor(Holder.Actor);
				Test.TestEqual(TEXT("abomination_kill_percent_less: control, half of 4 is 2"), Plain, 2);
				Test.TestEqual(TEXT("and 25% of 4 is 1 with 25 less, so KillsNeededFor really reads it"), With, 1);
				return;
			}
			const auto Kill = [&Holder](AActor* Victim)
			{
				FCataclysmDeathNotice Notice;
				Notice.Victim = Victim;
				Notice.Killer = Holder.Actor;
				Notice.Location = Victim->GetActorLocation();
				UCataclysmBoneGiants::NoteDeath(Holder.Actor, Notice);
			};
			Kill(Started[0]);
			Kill(Started[1]);
			const bool bPlain = UCataclysmBoneGiants::AbominationOf(Holder.Actor) != nullptr;
			GrantFlat(Holder.Actor, UCataclysmBoneGiants::AbominationRisesStat, 1.0f);
			Kill(Started[2]);
			Test.TestFalse(TEXT("abomination_rises: control, without it half the floor killed raises nothing"), bPlain);
			Test.TestNotNull(TEXT("and with it the next kill raises the Abomination, so NoteDeath really reads it"),
							 UCataclysmBoneGiants::AbominationOf(Holder.Actor));
			return;
		}
		default:
		{
			UCataclysmBoneGiants::RemainsLanded(Holder.Actor, Remains());
			const bool bPlain = UCataclysmBoneGiants::ColossusOf(Holder.Actor) != nullptr;
			const int32 LeftPlain = RemainsIn();
			GrantFlat(Holder.Actor, UCataclysmBoneGiants::BoneColossusStat, 1.0f);
			UCataclysmBoneGiants::RemainsLanded(Holder.Actor, Remains());
			Test.TestFalse(TEXT("bone_colossus: control, without it remains raise no Colossus"), bPlain);
			Test.TestEqual(TEXT("control: and the remains stay"), LeftPlain, 1);
			Test.TestNotNull(TEXT("and with it the remains raise one, so RemainsLanded really reads it"),
							 UCataclysmBoneGiants::ColossusOf(Holder.Actor));
			return;
		}
		}
	}

	/**
	 * The Necromancer's army's fourteen stats with no attribute, the Death line's finishing slice B (2026-11-26), each
	 * read by `UCataclysmNecromancerArmy`: `Which` picks one. A commander with a pool of 150 and an Imp of its own, the
	 * army's rolls pinned at 0. THE CONTROL in each: the same reading with no row answers otherwise. What each does in
	 * play is `CataclysmNecromancerArmyTests.cpp`'s.
	 */
	void ProbeNecromancerArmy(FAutomationTestBase& Test, int32 Which)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		IConsoleVariable* Roll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.NecromancerArmyRoll"));
		if (Roll)
		{
			Roll->Set(0.0f, ECVF_SetByConsole);
		}
		ON_SCOPE_EXIT
		{
			if (Roll)
			{
				Roll->Set(-1.0f, ECVF_SetByConsole);
			}
		};

		FScopedFighter Commander(World, /*AttackDamage=*/0.0f);
		USphereComponent* Body = NewObject<USphereComponent>(Commander.Actor);
		Body->InitSphereRadius(34.0f);
		Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Body->SetCollisionObjectType(ECC_Pawn);
		Body->SetCollisionResponseToAllChannels(ECR_Overlap);
		Commander.Actor->SetRootComponent(Body);
		Body->RegisterComponent();
		Commander.AbilitySystem->AddAttributeSetSubobject(
			NewObject<UCataclysmClassResourceAttributeSet>(Commander.Actor));
		Commander.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
		FScopedFighter Other(World, /*AttackDamage=*/0.0f);
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Commander.Actor, FVector(3.0f * M, 0, 0), 60.0f, false,
														TEXT("Imp"));
		UCataclysmSummonSkill* Skill = NewObject<UCataclysmSummonSkill>(GetTransientPackage());
		if (!Test.TestNotNull(TEXT("an Imp of the commander's"), Imp) || !Skill)
		{
			return;
		}
		Skill->Params.bPermanent = true;
		Imp->SummonedBy = Skill;
		using Army = UCataclysmNecromancerArmy;

		auto HalfThen = [Imp](const TFunction<void()>& Act)
		{
			UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Imp);
			const float Maximum = System->GetNumericAttribute(Vital::GetMaxHealthAttribute());
			System->SetNumericAttributeBase(Vital::GetHealthAttribute(), Maximum * 0.5f);
			Act();
			return System->GetNumericAttribute(Vital::GetHealthAttribute());
		};
		auto KilledBy = [World, &Other](AActor* Killer)
		{
			FCataclysmLastBlow Blow;
			Blow.Attacker = Killer;
			Blow.DealtBy = Killer;
			Blow.WorldSeconds = World->GetTimeSeconds();
			Other.AbilitySystem->RecordLastBlow(MoveTemp(Blow));
			return Army::EnemyDied(Other.Actor) ? 1.0f : 0.0f;
		};
		auto Swaps = [&Commander, Imp]()
		{
			AActor* Partner = nullptr;
			FVector SelfTo;
			FVector PartnerTo;
			return Army::ChooseGraveSwapPartner(Commander.Actor, Imp->GetActorLocation(), 10.0f * M, Partner, SelfTo,
												PartnerTo) ? 1.0f : 0.0f;
		};

		const TCHAR* Stat = nullptr;
		float Value = 0.0f;
		TFunction<float()> Read;
		switch (Which)
		{
		case 0:
			Stat = Army::ReforgedHealPercentStat;
			Value = 10.0f;
			Army::MakePermanent(Imp);
			Read = [&]() { return HalfThen([&]() { Army::AfterASummon(Commander.Actor, Skill, 0, true); }); };
			break;
		case 1:
			Stat = Army::CritShareOfYoursPercentStat;
			Value = 4.0f;
			Read = [&]() { float Chance = 0.0f; float Multiplier = 0.0f;
						   Army::CriticalFiguresFor(Imp, Chance, Multiplier); return Multiplier; };
			break;
		case 2:
			Stat = Army::RisesAgainChanceStat;
			Value = 4.0f;
			Army::MakePermanent(Imp);
			Read = [&]() { return static_cast<float>(Army::FollowerDied(Imp, Commander.Actor)); };
			break;
		case 3:
			Stat = Army::RegenPercentPerSecondStat;
			Value = 1.0f;
			Read = [&]() { return HalfThen([&]() { Army::Step(Imp, 1.0f); }); };
			break;
		case 4:
			Stat = Army::MorePermanentRaisedStat;
			Value = 2.0f;
			Read = [&]() { return static_cast<float>(Army::MorePermanentToRaise(Commander.Actor, Skill)); };
			break;
		case 5:
			Stat = Army::PermanentKillRisesAsHuskChanceStat;
			Value = 100.0f;
			Army::MakePermanent(Imp);
			Read = [&]() { return KilledBy(Imp); };
			break;
		case 6:
			Stat = Army::DeathRisesAsHuskStat;
			Value = 1.0f;
			Read = [&]() { return static_cast<float>(Army::FollowerDied(Imp, Commander.Actor)); };
			break;
		case 7:
			Stat = Army::KillRisesAsSkeletonChanceStat;
			Value = 20.0f;
			Read = [&]() { return KilledBy(Commander.Actor); };
			break;
		case 8:
			Stat = Army::MovementSwapsWithMinionStat;
			Value = 1.0f;
			Read = Swaps;
			break;
		case 9:
			Stat = Army::SkillsRaiseHusksSecondsStat;
			Value = 10.0f;
			Commander.AbilitySystem->NoteClassResourceFull();
			Read = [&]() { return Army::RaiseLichHusk(Commander.Actor, FVector(5.0f * M, 0, 0), false) ? 1.0f : 0.0f; };
			break;
		case 10:
			Stat = Army::DamageSplitWithMinionsStat;
			Value = 1.0f;
			Read = [&]() { return Army::SplitWithMinions(Commander.AbilitySystem, Other.Actor, 300.0f, false); };
			break;
		case 13:
			Stat = Army::RaisesASecondChanceStat;
			Value = 4.0f;
			Read = [&]() { return Army::ChanceToRaiseASecond(Commander.Actor, Skill); };
			break;
		case 11:
			Stat = Army::LoneRevenantHeldStat;
			Value = 1.0f;
			Read = [&]() { return Army::LoneRevenantHeld(Commander.Actor) ? 1.0f : 0.0f; };
			break;
		default:
			Stat = Army::ReserveStat;
			Value = 300.0f;
			Read = [&]() { return UCataclysmCommand::ReserveFor(Commander.Actor, 10.0f, FGameplayTagContainer()); };
			break;
		}

		const float Without = Read();
		if (Which == 12)
		{
			// THE RESERVE'S "MORE" BUCKET, which a flat row does not fill.
			FCataclysmStatModifier More;
			More.Bucket = ECataclysmStatBucket::More;
			More.Source = ECataclysmModifierSource::PassiveKeystone;
			More.Value = Value;
			TMap<FName, FCataclysmStatInputs> Inputs;
			Inputs.FindOrAdd(FName(Stat)).Modifiers = {More};
			Commander.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}
		else
		{
			GrantFlatLines(Commander, {{Stat, Value}});
		}
		const float With = Read();
		Test.TestNotEqual(*FString::Printf(TEXT("%s: %.2f with no row and %.2f with %.0f, so UCataclysmNecromancerArmy "
												"really reads it"), Stat, Without, With, Value),
						  With, Without);
	}

	// ======================================================================
	// THE WAR TREES' WINDOW 2 (2026-11-28): the fifteen Saboteur stats with no attribute. Two characters in each, the
	// first without the stat as the control.
	// ======================================================================

	/** A skill gadget of `Summoner`'s, spawned 3 m away, or null. */
	ACataclysmMinion* SpawnWindowTwoGadget(AActor* Summoner)
	{
		return ACataclysmMinion::Spawn(Summoner, FVector(300.0f, 0.0f, 0.0f), /*Lifetime=*/20.0f, /*bBurns=*/false,
									   FString(ACataclysmMinion::SkillGadgetTypeName));
	}

	/** Rapid Deployment's `gadget_empower_cost_less`, read by `ACataclysmMinion::Empower`: a 4 Fervour empowerment
	 * reserves 4, and with 3 less reserves 1 while counting the whole 4. RESERVED, NOT PAID, since the Saboteur rework's
	 * slice (b), 2026-12-03: the pool is not touched. */
	void ProbeGadgetEmpowerCostLess(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const auto Paid = [World, &Test](float Less, float& OutCounted)
		{
			FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
			GiveAFervourPool(Summoner);
			Summoner.AbilitySystem->SetNumericAttributeBase(
				UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 50.0f);
			if (Less > 0.0f)
			{
				GrantFlats(Summoner.Actor, {{FName(ACataclysmMinion::GadgetEmpowerCostLessStat), Less}});
			}
			ACataclysmMinion* Gadget = SpawnWindowTwoGadget(Summoner.Actor);
			if (!Test.TestNotNull(TEXT("gadget_empower_cost_less: a gadget"), Gadget))
			{
				return -1.0f;
			}
			const float Result = Gadget->Empower(4.0f, /*HealthPercentPerFervour=*/0.0f, /*bFree=*/false);
			OutCounted = Gadget->EmpoweredFervour;
			Test.TestEqual(TEXT("gadget_empower_cost_less: and the pool is left at its 50"),
						   Summoner.AbilitySystem->GetNumericAttribute(
							   UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()), 50.0f, 0.001f);
			Gadget->Destroy();
			return Result;
		};
		float Counted = 0.0f;
		Test.TestEqual(TEXT("without gadget_empower_cost_less a 4 Fervour empowerment reserves 4"), Paid(0.0f, Counted),
					   4.0f, 0.001f);
		Test.TestEqual(TEXT("with 3 less it reserves 1, so Empower really reads it"), Paid(3.0f, Counted), 1.0f, 0.001f);
		Test.TestEqual(TEXT("and still counts the whole 4 (the accepted judgement)"), Counted, 4.0f, 0.001f);
	}

	/** Steady Power's `gadget_extra_reserve`, read by `ACataclysmMinion::HoldGadgetExtraReserve`: a gadget holds nothing
	 * more without it, and 2 more with 2. The Saboteur rework's slice (b), 2026-12-03. */
	void ProbeGadgetExtraReserve(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const auto Held = [World, &Test](float Extra)
		{
			FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
			GiveAFervourPool(Summoner);
			if (Extra > 0.0f)
			{
				GrantFlats(Summoner.Actor, {{FName(ACataclysmMinion::GadgetExtraReserveStat), Extra}});
			}
			ACataclysmMinion* Gadget = SpawnWindowTwoGadget(Summoner.Actor);
			if (!Test.TestNotNull(TEXT("gadget_extra_reserve: a gadget"), Gadget))
			{
				return -1.0f;
			}
			Gadget->HoldGadgetExtraReserve();
			const float Result = Gadget->ExtraReservedFervour;
			Gadget->Destroy();
			return Result;
		};
		Test.TestEqual(TEXT("without gadget_extra_reserve a gadget holds nothing more"), Held(0.0f), 0.0f, 0.001f);
		Test.TestEqual(TEXT("and with 2 it holds 2 more, so HoldGadgetExtraReserve really reads it"), Held(2.0f), 2.0f,
					   0.001f);
	}

	/** Rapid Deployment's `gadget_empower_free_every_seconds`, read by `IsEmpowermentFree`: never free without it; with
	 * 15, the first gadget is free and a second one at once is not. */
	void ProbeGadgetEmpowerFreeEverySeconds(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlats(Holding.Actor, {{FName(ACataclysmMinion::GadgetEmpowerFreeEverySecondsStat), 15.0f}});
		Test.TestFalse(TEXT("without gadget_empower_free_every_seconds no empowerment is free"),
					   Plain.AbilitySystem->IsEmpowermentFree(Plain.Actor));
		Test.TestTrue(TEXT("with it the first is free, so IsEmpowermentFree really reads it"),
					  Holding.AbilitySystem->IsEmpowermentFree(Holding.Actor));
		Test.TestFalse(TEXT("and another gadget at once is not"), Holding.AbilitySystem->IsEmpowermentFree(Plain.Actor));
	}

	/** Jury Rigged's `gadget_survives_lethal_once`, read by `ACataclysmMinion::TryJuryRig`: no save without it; with it
	 * one save, then none. */
	void ProbeGadgetSurvivesLethalOnce(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlats(Holding.Actor, {{FName(ACataclysmMinion::GadgetSurvivesLethalOnceStat), 1.0f}});
		ACataclysmMinion* Unheld = SpawnWindowTwoGadget(Plain.Actor);
		ACataclysmMinion* Held = SpawnWindowTwoGadget(Holding.Actor);
		if (!Test.TestTrue(TEXT("gadget_survives_lethal_once: two gadgets"), Unheld && Held))
		{
			return;
		}
		Test.TestFalse(TEXT("a gadget of a summoner without gadget_survives_lethal_once is not saved"), Unheld->TryJuryRig());
		Test.TestTrue(TEXT("one of a summoner holding it is, so TryJuryRig really reads it"), Held->TryJuryRig());
		Test.TestFalse(TEXT("and only once a placing"), Held->TryJuryRig());
	}

	/** Persistent Systems' `gadget_regen_percent_above_half`, read by `StepGadgetReadings`: a gadget at 60% stays there
	 * for a second without it, and with 10 reaches 70%. */
	void ProbeGadgetRegenPercentAboveHalf(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const auto ShareAfterASecond = [World, &Test](float Regen)
		{
			FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
			if (Regen > 0.0f)
			{
				GrantFlats(Summoner.Actor, {{FName(ACataclysmMinion::GadgetRegenPercentAboveHalfStat), Regen}});
			}
			ACataclysmMinion* Gadget = SpawnWindowTwoGadget(Summoner.Actor);
			UAbilitySystemComponent* Its = Gadget ? UCataclysmTargeting::AbilitySystemOf(Gadget) : nullptr;
			if (!Test.TestNotNull(TEXT("gadget_regen_percent_above_half: a gadget"), Its))
			{
				return -1.0f;
			}
			const float Maximum = Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Maximum * 0.6f);
			Gadget->StepGadgetReadings(1.0f);
			const float Share = Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) / Maximum;
			Gadget->Destroy();
			return Share;
		};
		Test.TestEqual(TEXT("without gadget_regen_percent_above_half a gadget at 60% stays at 60%"),
					   ShareAfterASecond(0.0f), 0.6f, 0.001f);
		Test.TestEqual(TEXT("with 10 it reaches 70% in a second, so StepGadgetReadings really reads it"),
					   ShareAfterASecond(10.0f), 0.7f, 0.001f);
	}

	/** Redundant Systems' `gadget_ignore_hit_chance`, read by `ACataclysmMinion::RollToIgnoreAHit`, the roll pinned at 0:
	 * no hit ignored without it, and with 50 the hit is ignored. */
	void ProbeGadgetIgnoreHitChance(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		IConsoleVariable* Roll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.GadgetIgnoreRoll"));
		if (!Test.TestNotNull(TEXT("gadget_ignore_hit_chance: the roll's console variable"), Roll))
		{
			return;
		}
		Roll->Set(0.0f, ECVF_SetByConsole);
		ON_SCOPE_EXIT { Roll->Set(-1.0f, ECVF_SetByConsole); };
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlats(Holding.Actor, {{FName(ACataclysmMinion::GadgetIgnoreHitChanceStat), 50.0f}});
		ACataclysmMinion* Unheld = SpawnWindowTwoGadget(Plain.Actor);
		ACataclysmMinion* Held = SpawnWindowTwoGadget(Holding.Actor);
		if (!Test.TestTrue(TEXT("gadget_ignore_hit_chance: two gadgets"), Unheld && Held))
		{
			return;
		}
		Test.TestFalse(TEXT("without gadget_ignore_hit_chance no hit is ignored"), Unheld->RollToIgnoreAHit());
		Test.TestTrue(TEXT("with 50 and the roll pinned at 0 it is, so RollToIgnoreAHit really reads it"),
					  Held->RollToIgnoreAHit());
	}

	/** Reinforced Housing's `trap_reuse_more_percent`, read by `TrapDamageNamingTrap`: a trap's second triggering is
	 * unchanged without it, and 1.2 times with 20. */
	void ProbeTrapReuseMorePercent(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlats(Holding.Actor, {{FName(ACataclysmMinion::TrapReuseMorePercentStat), 20.0f}});
		float Increases = 0.0f;
		float More = 0.0f;
		Plain.AbilitySystem->TrapDamageNamingTrap(FGameplayTagContainer(), nullptr, Increases, More, nullptr, 2);
		Test.TestEqual(TEXT("without trap_reuse_more_percent a second triggering is unchanged"), More, 1.0f, 0.0001f);
		Holding.AbilitySystem->TrapDamageNamingTrap(FGameplayTagContainer(), nullptr, Increases, More, nullptr, 2);
		Test.TestEqual(TEXT("with 20 it is 1.2 times, so TrapDamageNamingTrap really reads it"), More, 1.2f, 0.0001f);
	}

	/** The Last Surprise's `trap_last_surprise`, read by `ArmLastSurprise`: with trap damage noted, nothing arms without
	 * it, and the surprise arms with it. */
	void ProbeTrapLastSurprise(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlats(Holding.Actor, {{FName(UCataclysmAbilitySystemComponent::TrapLastSurpriseStat), 1.0f}});
		Plain.AbilitySystem->NoteTrapDamageDealt(30.0f);
		Holding.AbilitySystem->NoteTrapDamageDealt(30.0f);
		Test.TestFalse(TEXT("without trap_last_surprise nothing arms"), Plain.AbilitySystem->ArmLastSurprise(Plain.Actor));
		Test.TestTrue(TEXT("with it the surprise arms, so ArmLastSurprise really reads it"),
					  Holding.AbilitySystem->ArmLastSurprise(Holding.Actor));
	}

	/** A window 2 player figure read by its named reader: nought without the stat, `Expected` with `Value`. */
	void ProbeWindowTwoReader(FAutomationTestBase& Test, const TCHAR* Stat, float Value, float Expected,
							  TFunctionRef<float(const AActor*)> Read, const TCHAR* Reader)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Holding(World, /*AttackDamage=*/0.0f);
		GrantFlats(Holding.Actor, {{FName(Stat), Value}});
		Test.TestEqual(*FString::Printf(TEXT("a character without %s is answered nought"), Stat), Read(Plain.Actor), 0.0f);
		Test.TestEqual(*FString::Printf(TEXT("and one holding it %g, so %s really reads it"), Expected, Reader),
					   Read(Holding.Actor), Expected, 0.001f);
	}

	void ProbeTrapMostActive(FAutomationTestBase& Test)
	{
		ProbeWindowTwoReader(Test, ACataclysmMinion::TrapMostActiveStat, 1.0f, 1.0f,
			[](const AActor* Who) { return ACataclysmMinion::TrapsMostActiveFor(Who); }, TEXT("TrapsMostActiveFor"));
	}

	void ProbeTrapCopyOnPlaceChance(FAutomationTestBase& Test)
	{
		ProbeWindowTwoReader(Test, ACataclysmMinion::TrapCopyOnPlaceChanceStat, 10.0f, 10.0f,
			[](const AActor* Who) { return ACataclysmMinion::ScattershotChanceFor(Who); }, TEXT("ScattershotChanceFor"));
	}

	void ProbeTrapFirstTriggerStunSeconds(FAutomationTestBase& Test)
	{
		ProbeWindowTwoReader(Test, ACataclysmMinion::TrapFirstTriggerStunSecondsStat, 1.0f, 1.0f,
			[](const AActor* Who) { return ACataclysmMinion::ConcealedStunSecondsFor(Who); },
			TEXT("ConcealedStunSecondsFor"));
	}

	void ProbeTrapUnreservedDrainPerSecond(FAutomationTestBase& Test)
	{
		ProbeWindowTwoReader(Test, ACataclysmMinion::TrapUnreservedDrainPerSecondStat, 5.0f, 5.0f,
			[](const AActor* Who) { return ACataclysmMinion::UnreservedTrapDrainPerSecondFor(Who); },
			TEXT("UnreservedTrapDrainPerSecondFor"));
	}

	void ProbeCoordinatedStrikeAllGadgets(FAutomationTestBase& Test)
	{
		ProbeWindowTwoReader(Test, ACataclysmMinion::CoordinatedStrikeAllGadgetsStat, 1.0f, 1.0f,
			[](const AActor* Who) { return ACataclysmMinion::CoordinatedStrikeReachesEveryGadgetFor(Who) ? 1.0f : 0.0f; },
			TEXT("CoordinatedStrikeReachesEveryGadgetFor"));
	}

	void ProbeGadgetPowerSurge(FAutomationTestBase& Test)
	{
		ProbeWindowTwoReader(Test, ACataclysmMinion::GadgetPowerSurgeStat, 1.0f, 1.0f,
			[](const AActor* Who) { return ACataclysmMinion::PowerSurgeFor(Who) ? 1.0f : 0.0f; }, TEXT("PowerSurgeFor"));
	}

	/** Reinforced Housing's cost and its cut, read by `ReinforcedHousingCostFor`: -1 (not held) without the cost, 15 with
	 * it, and 12 with a cut of 3 beside it. */
	void ProbeReinforcedHousingCost(FAutomationTestBase& Test, bool bTheCut)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
		FScopedFighter Costed(World, /*AttackDamage=*/0.0f);
		FScopedFighter Cut(World, /*AttackDamage=*/0.0f);
		GrantFlats(Costed.Actor, {{FName(ACataclysmMinion::TrapReuseFervourCostStat), 15.0f}});
		GrantFlats(Cut.Actor, {{FName(ACataclysmMinion::TrapReuseFervourCostStat), 15.0f},
							   {FName(ACataclysmMinion::TrapReuseFervourCostLessStat), 3.0f}});
		if (bTheCut)
		{
			Test.TestEqual(TEXT("trap_reuse_fervour_cost_less: control, the cost alone is 15"),
						   ACataclysmMinion::ReinforcedHousingCostFor(Costed.Actor), 15.0f, 0.001f);
			Test.TestEqual(TEXT("and with a cut of 3 it is 12, so ReinforcedHousingCostFor really reads it"),
						   ACataclysmMinion::ReinforcedHousingCostFor(Cut.Actor), 12.0f, 0.001f);
			return;
		}
		Test.TestEqual(TEXT("without trap_reuse_fervour_cost Reinforced Housing is not held, -1"),
					   ACataclysmMinion::ReinforcedHousingCostFor(Plain.Actor), -1.0f, 0.001f);
		Test.TestEqual(TEXT("and with 15 it reserves 15, so ReinforcedHousingCostFor really reads it"),
					   ACataclysmMinion::ReinforcedHousingCostFor(Costed.Actor), 15.0f, 0.001f);
	}

	void ProbeTrapReuseFervourCost(FAutomationTestBase& Test) { ProbeReinforcedHousingCost(Test, /*bTheCut=*/false); }
	void ProbeTrapReuseFervourCostLess(FAutomationTestBase& Test) { ProbeReinforcedHousingCost(Test, /*bTheCut=*/true); }

	/**
	 * A shape-parameter stat, issue #3098: with it granted, `UCataclysmShapeParamRows::ParamsFor` changes the parameters
	 * of a skill whose shape acts on its key and that states what the word needs, and without it leaves them as stamped.
	 * The first shape in the enum's order that acts on the key is the one asked, so each stat is probed on a skill that
	 * reads it. The skill states the key's figure at 5 (a number changes only a figure above nought) and the stat is a
	 * flat 3, so a number reads 8 and a word is added or set.
	 */
	void ProbeShapeParamStat(FAutomationTestBase& Test, const FString& Stat, const FString& Key, const FString& Word)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedFighter Fighter(World, /*AttackDamage=*/0.0f);

		const ECataclysmSkillShape Shapes[] = {
			ECataclysmSkillShape::Strike, ECataclysmSkillShape::Projectile, ECataclysmSkillShape::SelfBuff,
			ECataclysmSkillShape::Movement, ECataclysmSkillShape::Summon, ECataclysmSkillShape::Deployable,
			ECataclysmSkillShape::Aura, ECataclysmSkillShape::Debuff};
		ECataclysmSkillShape Shape = ECataclysmSkillShape::None;
		for (const ECataclysmSkillShape Each : Shapes)
		{
			if (UCataclysmShapeParamRows::ShapeActsOn(Each, Key, Word))
			{
				Shape = Each;
				break;
			}
		}
		if (!Test.TestTrue(FString::Printf(TEXT("%s: some shape acts on %s %s"), *Stat, *Key, *Word),
						   Shape != ECataclysmSkillShape::None))
		{
			return;
		}

		// THE SKILL STATES THE KEY'S FIGURE, AND WHAT ITS WORD NEEDS.
		FString Cell = TEXT("Radius=2");
		if (Word.IsEmpty() && Key != TEXT("Returns"))
		{
			Cell += FString::Printf(TEXT("; %s=5"), *Key);
		}
		if (Key == TEXT("Count"))
		{
			Cell += TEXT("; Interval=1");
		}
		if (Key == TEXT("Mode"))
		{
			Cell += Word == TEXT("Leap") ? TEXT("; Mode=Charge") : TEXT("; Mode=Leap");
		}
		if (Word == TEXT("Rise"))
		{
			Cell += TEXT("; RisesAs=Husk");
		}
		if (Word == TEXT("Burst"))
		{
			Cell += TEXT("; BurstPercentOfMaximumHealth=10; OnDeathRange=3");
		}
		if (Word == TEXT("FervourSpent"))
		{
			Cell += TEXT("; SpendsAllFervour=1");
		}
		FString Error;
		const FCataclysmSkillShapeParams Stamped = UCataclysmSkillShapes::ParseParams(Cell, &Error);
		Test.TestTrue(FString::Printf(TEXT("%s: the stamped row '%s' parses (%s)"), *Stat, *Cell, *Error),
					  Error.IsEmpty());
		const FGameplayTagContainer Tags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee"));

		const auto Changed = [&]()
		{
			const FCataclysmSkillShapeParams Now =
				UCataclysmShapeParamRows::ParamsFor(Stamped, Shape, Tags, Fighter.AbilitySystem);
			return !FCataclysmSkillShapeParams::StaticStruct()->CompareScriptStruct(&Now, &Stamped, PPF_None);
		};
		Test.TestFalse(FString::Printf(TEXT("%s: without the stat the parameters are as stamped"), *Stat), Changed());

		FCataclysmStatModifier Flat;
		Flat.Bucket = ECataclysmStatBucket::Flat;
		Flat.Source = ECataclysmModifierSource::PassiveKeystone;
		Flat.Value = 3.0f;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(*Stat));
		Line.Base = 0.0f;
		Line.Modifiers = {Flat};
		Fighter.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		Test.TestTrue(FString::Printf(TEXT("%s changes a skill's %s, so UCataclysmShapeParamRows::ParamsFor really "
										   "reads it"), *Stat, *Key),
					  Changed());
	}

	const TMap<FString, FProbe>& Probes()
	{
		static const TMap<FString, FProbe> Made = []
		{
			TMap<FString, FProbe> Listed = {
			{TEXT("minion_attack_speed"), &ProbeAttackSpeed},
			{TEXT("minion_damage"),       &ProbeDamage},
			{TEXT("minion_health"),       &ProbeHealth},
			{TEXT("minion_duration"),     &ProbeDuration},
			{TEXT("cripple_and_weaken_duration"), &ProbeCrippleAndWeakenDuration},
			{TEXT("melee_reach_metres"),  &ProbeMeleeReach},
			{TEXT("melee_reach_centimetres"), &ProbeMeleeReachCentimetres},
			{TEXT("minion_death_replaced_every_seconds"), &ProbeReplacedOnDeath},
			{TEXT("minion_explosion_replaced_every_seconds"), &ProbeReplacedOnExplosion},
			{TEXT("minion_death_blast_percent_of_maximum_health"), &ProbeDeathBlastPercent},
			{TEXT("minion_death_blast_radius_metres"), &ProbeDeathBlastRadius},
			{TEXT("lethal_hit_survived_every_seconds"), &ProbeLethalHitSurvived},
			{TEXT("damage_immunity_after_lethal_hit_seconds"), &ProbeImmuneAfterLethalHit},
			{TEXT("shield_break_destroys_minion_every_seconds"), &ProbeShieldWard},
			{TEXT("skill_cost_paid_from_energy_shield"), &ProbeCostPaidFromShield},
			{TEXT("skill_cost_paid_from_health"), &ProbeCostPaidFromHealth},
			{TEXT("skill_cost_paid_from_health_when_short"), &ProbeCostPaidFromHealthWhenShort},
			{TEXT("healing_received"), &ProbeHealingReceived},
			{TEXT("healing_skill_health_restored"), &ProbeHealingSkillHealthRestored},
			{TEXT("healing_skill_health_as_energy_shield"), &ProbeHealingSkillHealthAsEnergyShield},
			{TEXT("dot_application_refreshes_others"), &ProbeDotApplicationRefreshesOthers},
			{TEXT("applied_cripple_and_weaken_held_within_metres"), &ProbeAppliedHeldNearby},
			{TEXT("mitigated_damage_added_to_next_melee_cap_percent"), &ProbeMitigatedAdded},
			{TEXT("shield_absorbed_damage_added_to_next_attack_cap_percent"), &ProbeShieldAbsorbedAdded},
			{TEXT("spell_absorbed_damage_added_to_next_attack_cap_percent"), &ProbeSpellAbsorbedAdded},
			{TEXT("minion_energy_shield_percent_of_yours"), &ProbeSharedBlood},
			{TEXT("minions_repeat_your_skills"), &ProbeChorus},
			{TEXT("two_handed_weapon_in_each_hand"), &ProbeBothHandsFull},
			{TEXT("melee_kill_repeats_attack_every_seconds"), &ProbeFollowThrough},
			{TEXT("enemies_cannot_move_away_within_metres"), &ProbeNowhereToRun},
			{TEXT("moving_into_enemy_pushes_aside"), &ProbeShoulderThrough},
			{TEXT("knockback_suppressed"), &ProbeSetStance},
			{TEXT("pin_suppressed"), &ProbePinSuppressed},
			{TEXT("block_damage_reduction"), &ProbeBlockDamageReduction},
			{TEXT("block_negation_chance"), &ProbeBlockNegationChance},
			{TEXT("every_block_negates"), &ProbeEveryBlockNegates},
			{TEXT("spell_absorb_chance"), &ProbeSpellAbsorbChance},
			{TEXT("melee_reflect_chance"), &ProbeMeleeReflectChance},
			{TEXT("self_buff_shared_within_metres"), &ProbeSelfBuffShared},
			{TEXT("support_buff_shared_within_metres"), &ProbeSupportBuffShared},
			{TEXT("nearby_allies_more_damage"), &ProbeNearbyAlliesMoreDamage},
			{TEXT("necrosis_kill_raises_imp_seconds"), &ProbeNecrosisRiseSeconds},
			{TEXT("minion_resummoned_after_seconds"), &ProbeResummonedAfterSeconds},
			{TEXT("aura_shares_immunities_with_allies"), &ProbeAuraSharesImmunities},
			{TEXT("potions_forbidden"), &ProbePotionsForbidden},
			// THE MASOCHIST TREE REWORK OF 2026-11-24.
			{TEXT("fervour_floor_against_healing"), &ProbeFervourFloorAgainstHealing},
			{TEXT("debuffs_carried_count_twice"), &ProbeDebuffsCountTwice},
			{TEXT("burn_self_on_burning_an_enemy"), &ProbeBurnSelfOnBurningAnEnemy},
			{TEXT("nova_damage_of_weapon_damage"), &ProbeNovaDamageOfWeaponDamage},
			{TEXT("carnage_stack_seconds"), &ProbeCarnageStackSeconds},
			{TEXT("curse_death_raises_imp"), &ProbeCurseDeathRaisesImp},
			// THE DEATH CLASSES' KILL GENERATOR, 2026-11-24: each read only through the pipeline, so its conditioned
			// probe is also the observation that its reader reads it.
			{TEXT("fervour_per_kill"), &ProbeConditionedFervourPerKill},
			// AND THE DEATH TREES' SLICE C4d1 (2026-11-25): the Fervour a critical strike pays, the same way.
			{TEXT("fervour_per_critical_strike"), &ProbeConditionedFervourPerCriticalStrike},
			// AND THE DEATH TREES' SLICE C4d2 (2026-11-25): Patient Blade's and Death by Inches', the same way.
			{TEXT("boss_ticks_pay_a_kill_every_seconds"), &ProbeConditionedBossTicksPayAKill},
			{TEXT("boss_hits_counted_as_a_kill_every"), &ProbeConditionedBossHitsCountedAsAKill},
			{TEXT("fervour_kill_decay_per_second"), &ProbeConditionedFervourKillDecayPerSecond},
			{TEXT("fervour_kill_decay_grace_seconds"), &ProbeConditionedFervourKillDecayGraceSeconds},
			{TEXT("melee_arc_full_circle"), &ProbeMeleeArcFullCircle},
			// THE SHOTGUN STAT (ruled 2026-12-05): a flag asked with the skill's tags where a group's record is made.
			{TEXT("can_shotgun"), &ProbeCanShotgun},
			// A MINION'S OWN AILMENT STATS (issue #3098, Part 6, ruled 2026-12-06): one probe, told which stat.
			{TEXT("minion_bleed_chance"), [](FAutomationTestBase& Test)
				{ ProbeMinionAilmentStat(Test, TEXT("minion_bleed_chance")); }},
			{TEXT("minion_poison_chance"), [](FAutomationTestBase& Test)
				{ ProbeMinionAilmentStat(Test, TEXT("minion_poison_chance")); }},
			{TEXT("minion_disease_chance"), [](FAutomationTestBase& Test)
				{ ProbeMinionAilmentStat(Test, TEXT("minion_disease_chance")); }},
			{TEXT("minion_void_splinter_chance"), [](FAutomationTestBase& Test)
				{ ProbeMinionAilmentStat(Test, TEXT("minion_void_splinter_chance")); }},
			{TEXT("minion_necrosis_chance"), [](FAutomationTestBase& Test)
				{ ProbeMinionAilmentStat(Test, TEXT("minion_necrosis_chance")); }},
			{TEXT("minion_burn_chance"), [](FAutomationTestBase& Test)
				{ ProbeMinionAilmentStat(Test, TEXT("minion_burn_chance")); }},
			{TEXT("minion_madness_chance"), [](FAutomationTestBase& Test)
				{ ProbeMinionAilmentStat(Test, TEXT("minion_madness_chance")); }},
			{TEXT("minion_cripple_chance"), [](FAutomationTestBase& Test)
				{ ProbeMinionAilmentStat(Test, TEXT("minion_cripple_chance")); }},
			{TEXT("minion_cripple_magnitude"), [](FAutomationTestBase& Test)
				{ ProbeMinionAilmentStat(Test, TEXT("minion_cripple_magnitude")); }},
			{TEXT("minion_weaken_chance"), [](FAutomationTestBase& Test)
				{ ProbeMinionAilmentStat(Test, TEXT("minion_weaken_chance")); }},
			{TEXT("minion_weaken_magnitude"), [](FAutomationTestBase& Test)
				{ ProbeMinionAilmentStat(Test, TEXT("minion_weaken_magnitude")); }},
			{TEXT("minion_shred_chance"), [](FAutomationTestBase& Test)
				{ ProbeMinionAilmentStat(Test, TEXT("minion_shred_chance")); }},
			{TEXT("minion_stun_chance"), [](FAutomationTestBase& Test)
				{ ProbeMinionAilmentStat(Test, TEXT("minion_stun_chance")); }},
			{TEXT("potion_kill_charges_less_percent"), &ProbePotionKillChargesLess},
			{TEXT("potion_heal_less_percent_per_drink"), &ProbePotionHealLessPerDrink},
			{TEXT("minion_held_longest_becomes_your_equal"), &ProbeSecondSelf},
			{TEXT("enemies_near_slowed_within_metres"), &ProbeGroundDownMetres},
			{TEXT("enemies_near_slowed_percent"), &ProbeGroundDownPercent},
			{TEXT("third_melee_hit_armour_removed_percent"), &ProbeRendPercent},
			{TEXT("third_melee_hit_armour_removed_seconds"), &ProbeRendSeconds},
			{TEXT("mana_on_hit"),         &ProbeManaOnHit},
			{TEXT("mana_cost"),           &ProbeManaCost},
			{TEXT("cooldown_lengthening"), &ProbeCooldownLengthening},
			{TEXT("cooldown_recovery"), &ProbeCooldownRecovery},
			{TEXT("resistance_cap"), &ProbeResistanceCap},
			{TEXT("skill_charges_bonus"), &ProbeSkillCharges},
			{TEXT("mana_cost_as_current_health_percent"),
									&ProbeManaCostAsCurrentHealthPercent},
			{TEXT("mana_cost_also_taken_from_health_percent"),
									&ProbeManaCostAlsoTakenFromHealthPercent},
			{TEXT("critical_strikes_deal_no_extra_damage"),
									&ProbeCriticalStrikesDealNoExtraDamage},
			{TEXT("minion_explodes_on_death"), &ProbeExplodesOnDeath},
			{TEXT("minion_explosion_damage"),  &ProbeExplosionDamage},
			{TEXT("minion_hits_count_as_yours"), &ProbeHitsCountAsYours},
			{TEXT("minions_draw_nearby_enemies_metres"),
									&ProbeMinionsDrawNearbyEnemiesMetres},
			{TEXT("minions_draw_nearby_enemies_minimum"),
									&ProbeMinionsDrawNearbyEnemiesMinimum},
			{TEXT("non_critical_damage"), &ProbeNonCriticalDamage},
			{TEXT("projectile_later_hit_damage"), &ProbeProjectileLaterHitDamage},
			{TEXT("zone_first_sweep_damage"), &ProbeZoneFirstSweepDamage},
			{TEXT("persistent_area_duration"), &ProbePersistentAreaDuration},
			{TEXT("zone_damage_per_enemy_inside"), &ProbeZoneDamagePerEnemyInside},
			{TEXT("zone_slow_percent"), &ProbeZoneSlowPercent},
			{TEXT("only_one_persistent_area"), &ProbeOnlyOnePersistentArea},
			{TEXT("zone_staggers_on_entry"), &ProbeZoneStaggersOnEntry},
			{TEXT("zone_applies_own_ailment"), &ProbeZoneAppliesOwnAilment},
			{TEXT("zone_at_start_and_end_seconds"), &ProbeZoneAtStartAndEndSeconds},
			{TEXT("zone_at_impact_seconds"), &ProbeZoneAtImpactSeconds},
			// EARTHQUAKE'S STAR, WAR-HAM-H-1 (2026-12-10).
			{TEXT("ground_star_fissures"), &ProbeGroundStarFissures},
			{TEXT("ground_star_length_metres"), &ProbeGroundStarLength},
			{TEXT("movement_pulls_nearby_on_arrival"), &ProbeMovementPullsNearby},
			{TEXT("movement_path_damage_percent"), &ProbeMovementPathDamage},
			{TEXT("movement_random_direction"), &ProbeMovementRandomDirection},
			{TEXT("movement_explodes_at_both_ends"), &ProbeMovementExplodesAtBothEnds},
			{TEXT("zone_damages_its_owner"), &ProbeZoneDamagesItsOwner},
			{TEXT("zone_applies_effects_to_owner"), &ProbeZoneAppliesEffectsToOwner},
			{TEXT("zone_follows_owner_percent"), &ProbeZoneFollowsOwnerPercent},
			{TEXT("minions_leave_chaos_pools"), &ProbeMinionsLeaveChaosPools},
			{TEXT("ailment_immunity"), &ProbeAilmentImmunity},
			{TEXT("damage_over_time_taken_from_mana_first"), &ProbeDamageOverTimeTakenFromManaFirst},
			{TEXT("health_reserved"), &ProbeHealthReserved},
			{TEXT("health_reserved_percent"), &ProbeHealthReservedPercent},
			{TEXT("skill_duration"), &ProbeSkillDuration},
			{TEXT("buff_duration"), &ProbeBuffDuration},
			{TEXT("debuff_duration"), &ProbeDebuffDuration},
			{TEXT("skill_range"), &ProbeSkillRange},
			{TEXT("projectile_speed"), &ProbeProjectileSpeed},
			{TEXT("projectile_bounces"), &ProbeProjectileBounces},
			{TEXT("projectile_split_count"), &ProbeProjectileSplitCount},
			{TEXT("buried_weapon_split_hosts"), &ProbeBuriedWeaponSplitHosts},
			{TEXT("buried_weapon_split_less_percent"), &ProbeBuriedWeaponSplitLessPercent},
			{TEXT("buried_weapon_most_at_once"), &ProbeBuriedWeaponMostAtOnce},
			{TEXT("projectile_seeks_cursed_metres"), &ProbeProjectileSeeksCursedMetres},
			{TEXT("projectile_pierce_all"), &ProbeProjectilePierceAll},
			{TEXT("projectile_end_burst_metres"), &ProbeProjectileEndBurstMetres},
			{TEXT("projectile_end_burst_damage"), &ProbeProjectileEndBurstDamage},
			{TEXT("pull_toward_aim_metres"), &ProbePullTowardAimMetres},
			{TEXT("minion_range"), &ProbeMinionRange},
			{TEXT("critical_armor_penetration"), &ProbeCriticalArmorPenetration},
			{TEXT("max_crit_chance"), &ProbeMaxCritChance},
			{TEXT("energy_shield_recharge_ceiling_reduction"), &ProbeEnergyShieldRechargeCeiling},
			{TEXT("experience_gain"), &ProbeExperienceGain},
			{TEXT("skill_experience_gain"), &ProbeSkillExperienceGain},
			{TEXT("mana_cost_as_maximum_mana_percent"), &ProbeManaCostAsMaximumManaPercent},
			{TEXT("class_resource_generation"), &ProbeClassResourceGeneration},
			{TEXT("overheal_absorb_percent_of_maximum_health"), &ProbeOverhealAbsorb},
			{TEXT("energy_shield_damage_taken"), &ProbeEnergyShieldDamageTaken},
			{TEXT("leech_payout_rate"), &ProbeLeechPayoutRate},
			{TEXT("strike_arc_at_least_degrees"), &ProbeStrikeArcAtLeastDegrees},
			{TEXT("strike_thrown_metres"), &ProbeStrikeThrownMetres},
			{TEXT("strike_line_metres"), &ProbeStrikeLineMetres},
			{TEXT("stagger_root_seconds"), &ProbeStaggerRootSeconds},
			{TEXT("crowd_control_health_ceiling_reduction"), &ProbeCrowdControlHealthCeiling},
			{TEXT("cannot_walk"), &ProbeCannotWalk},
			{TEXT("hit_taken_cancels_skills"), &ProbeHitTakenCancelsSkills},
			{TEXT("suffering_aura_mana_drain_immunity"), &ProbeSufferingAuraManaDrainImmunity},
			{TEXT("blow_delay_seconds"), &ProbeBlowDelaySeconds},
			{TEXT("minion_defences_percent_of_yours"), &ProbeMinionDefencesPercentOfYours},
			{TEXT("class_points_granted"), &ProbeClassPointsGranted},
			{TEXT("damage_type_immunity_on_hit_chance"), &ProbeDamageTypeImmunityOnHitChance},
			{TEXT("damage_type_immunity_on_hit_seconds"), &ProbeDamageTypeImmunityOnHitSeconds},
			{TEXT("retaliation_cannot_be_mitigated"), &ProbeRetaliationCannotBeMitigated},
			{TEXT("retaliation_penetration"), &ProbeRetaliationPenetration},
			{TEXT("blocked_damage_added_to_next_retaliation"), &ProbeBlockedDamageAddedToNextRetaliation},
			{TEXT("retaliation_for_big_hits"), &ProbeRetaliationForBigHits},
			{TEXT("leech_overheal_absorb_percent_of_maximum_health"), &ProbeLeechOverhealAbsorbCap},
			{TEXT("leech_overheal_absorb_decay_percent_per_second"), &ProbeLeechOverhealAbsorbDecay},
			{TEXT("lethal_hit_survived_above_health"), &ProbeLethalHitSurvivedAboveHealth},
			{TEXT("max_health_increases_count_twice"), &ProbeMaxHealthIncreasesCountTwice},
			{TEXT("eldest_gadget_casts_every_skill"), &ProbeEldestGadgetCastsEverySkill},
			{TEXT("trap_creep_metres_per_second"), &ProbeTrapCreepSpeed},
			{TEXT("trap_creep_reach_metres"), &ProbeTrapCreepReach},
			{TEXT("blow_to_device_chance_per_device"), &ProbeBlowToDeviceChance},
			{TEXT("device_wire_reach_metres"), &ProbeDeviceWireReach},
			{TEXT("device_wire_pin_seconds"), &ProbeDeviceWirePin},
			{TEXT("device_wire_repin_seconds"), &ProbeDeviceWireRepin},
			{TEXT("gadget_follow_within_metres"), &ProbeGadgetFollowWithin},
			{TEXT("gadget_bolt_reach_metres"), &ProbeBoltReach},
			{TEXT("bolted_more_percent_per_gadget"), &ProbeBoltedMore},
			// BALLISTA'S FAN, WAR-SPR-S-1 (2026-12-10).
			{TEXT("machine_extra_bolts"), &ProbeMachineExtraBolts},
			{TEXT("machine_extra_bolt_less_percent"), &ProbeMachineExtraBoltLess},
			// THE WAR TREES' WINDOW 2 (2026-11-28): the fifteen Saboteur stats.
			{TEXT("gadget_empower_cost_less"), &ProbeGadgetEmpowerCostLess},
			// AND THE SABOTEUR REWORK'S SLICE (B), 2026-12-03: Steady Power.
			{TEXT("gadget_extra_reserve"), &ProbeGadgetExtraReserve},
			{TEXT("gadget_empower_free_every_seconds"), &ProbeGadgetEmpowerFreeEverySeconds},
			{TEXT("gadget_survives_lethal_once"), &ProbeGadgetSurvivesLethalOnce},
			{TEXT("gadget_regen_percent_above_half"), &ProbeGadgetRegenPercentAboveHalf},
			{TEXT("gadget_ignore_hit_chance"), &ProbeGadgetIgnoreHitChance},
			{TEXT("coordinated_strike_all_gadgets"), &ProbeCoordinatedStrikeAllGadgets},
			{TEXT("gadget_power_surge"), &ProbeGadgetPowerSurge},
			{TEXT("trap_copy_on_place_chance"), &ProbeTrapCopyOnPlaceChance},
			{TEXT("trap_reuse_fervour_cost"), &ProbeTrapReuseFervourCost},
			{TEXT("trap_reuse_fervour_cost_less"), &ProbeTrapReuseFervourCostLess},
			{TEXT("trap_reuse_more_percent"), &ProbeTrapReuseMorePercent},
			{TEXT("trap_most_active"), &ProbeTrapMostActive},
			{TEXT("trap_first_trigger_stun_seconds"), &ProbeTrapFirstTriggerStunSeconds},
			{TEXT("trap_last_surprise"), &ProbeTrapLastSurprise},
			{TEXT("trap_unreserved_drain_per_second"), &ProbeTrapUnreservedDrainPerSecond},
			{TEXT("enemies_immune_to_you_after_seconds"), &ProbeEnemiesImmuneAfterSeconds},
			{TEXT("projectile_count"), &ProbeProjectileCount},
			{TEXT("damage_taken_delayed_percent"), &ProbeDamageTakenDelayedPercent},
			{TEXT("damage_taken_delayed_seconds"), &ProbeDamageTakenDelayedSeconds},
			{TEXT("aura_effect"), &ProbeAuraEffect},
			{TEXT("burn_passes_on_death_count"), &ProbeBurnPassesOnDeathCount},
			{TEXT("rack_throws_added_by_kills"), &ProbeRackThrowsAddedByKills},
			{TEXT("buff_potency"), &ProbeBuffPotency},
			{TEXT("debuffed_enemies_deal_less_percent"), &ProbeDebuffedEnemiesDealLessPercent},
			{TEXT("immune_to_debuffs_and_applies_none"), &ProbeImmuneToDebuffsAndAppliesNone},
			{TEXT("dot_explodes_at_expiry_chance"), &ProbeDotExplodesAtExpiryChance},
			{TEXT("gadgets_target_most_health"), &ProbeGadgetsTargetMostHealth},
			{TEXT("gadget_volley_every_seconds"), &ProbeGadgetVolleyEverySeconds},
			{TEXT("gadgets_burst_on_kill"), &ProbeGadgetsBurstOnKill},
			{TEXT("gadgets_take_no_damage"), &ProbeGadgetsTakeNoDamage},
			{TEXT("gadget_health_lost_percent_per_second"), &ProbeGadgetHealthLostPercentPerSecond},
			{TEXT("gadgets_copy_your_last_skill"), &ProbeGadgetsCopyYourLastSkill},
			{TEXT("ultimate_cost_doubles_instead_of_cooldown"), &ProbeUltimateCostDoublesInsteadOfCooldown},
			{TEXT("damage_done_to_nearby_allies_taken_percent"), &ProbeDamageDoneToNearbyAlliesTakenPercent},
			{TEXT("aoe_skill_damage_to_nearby_allies_percent"), &ProbeAoeSkillDamageToNearbyAlliesPercent},
			{TEXT("skill_slot_is_a_gadget"), &ProbeSkillSlotIsAGadget},
			{TEXT("void_aura_projectile_consume_chance"), &ProbeVoidAuraProjectileConsumeChance},
			{TEXT("minion_death_blast_deals_death"), &ProbeDeathBlastDealsDeath},
			{TEXT("minion_death_summons_tyrants_minion_seconds"), &ProbeTyrantsMinionSeconds},
			{TEXT("lethal_hit_reprieve_every_seconds"), &ProbeLethalHitReprieveEvery},
			{TEXT("lethal_hit_reprieve_seconds"), &ProbeLethalHitReprieveSeconds},
			{TEXT("lethal_hit_reprieve_kill_rarity_at_least"), &ProbeLethalHitReprieveKillRarity},
			{TEXT("ground_pound_every_seconds"),
			 [](FAutomationTestBase& Test) { ProbeGroundPound(Test, UCataclysmGroundPound::EverySecondsStat); }},
			{TEXT("ground_pound_percent_of_armor"),
			 [](FAutomationTestBase& Test) { ProbeGroundPound(Test, UCataclysmGroundPound::ArmourPercentStat); }},
			{TEXT("ground_pound_radius_metres"),
			 [](FAutomationTestBase& Test) { ProbeGroundPound(Test, UCataclysmGroundPound::RadiusMetresStat); }},
			{TEXT("ground_pound_stun_seconds"),
			 [](FAutomationTestBase& Test) { ProbeGroundPound(Test, UCataclysmGroundPound::StunSecondsStat); }},
			{TEXT("ground_pound_seconds_off_per_kill"),
			 [](FAutomationTestBase& Test) { ProbeGroundPound(Test, UCataclysmGroundPound::SecondsOffPerKillStat); }},
			{TEXT("warhound_summon_chance"),
			 [](FAutomationTestBase& Test) { ProbeWarhound(Test, ACataclysmMinion::WarhoundChanceStat); }},
			{TEXT("warhound_seconds"),
			 [](FAutomationTestBase& Test) { ProbeWarhound(Test, ACataclysmMinion::WarhoundSecondsStat); }},
			{TEXT("warhound_percent_of_armor"),
			 [](FAutomationTestBase& Test) { ProbeWarhound(Test, ACataclysmMinion::WarhoundArmourPercentStat); }},
			{TEXT("warhound_taunt_seconds"),
			 [](FAutomationTestBase& Test) { ProbeWarhound(Test, ACataclysmMinion::WarhoundTauntSecondsStat); }},
			{TEXT("taunt_aura_below_health_percent"),
			 [](FAutomationTestBase& Test) { ProbeTauntAura(Test, UCataclysmTauntAura::BelowHealthPercentStat); }},
			{TEXT("taunt_aura_every_seconds"),
			 [](FAutomationTestBase& Test) { ProbeTauntAura(Test, UCataclysmTauntAura::EverySecondsStat); }},
			{TEXT("taunt_aura_radius_metres"),
			 [](FAutomationTestBase& Test) { ProbeTauntAura(Test, UCataclysmTauntAura::RadiusMetresStat); }},
			{TEXT("taunt_aura_taunt_seconds"),
			 [](FAutomationTestBase& Test) { ProbeTauntAura(Test, UCataclysmTauntAura::TauntSecondsStat); }},
			{TEXT("tyrants_minion_casts_ultimate_every_seconds"), &ProbeTyrantsMinionCastsUltimateEverySeconds},
			{TEXT("minion_death_leaves_soul"), &ProbeMinionDeathLeavesSoul},
			{TEXT("cull_percent_per_soul_strike_stack"), &ProbeCullPercentPerSoulStrikeStack},
			{TEXT("minion_kill_spawns_minion"), &ProbeMinionKillSpawnsMinion},
			{TEXT("time_lock_rift_every_seconds"),
			 [](FAutomationTestBase& Test) { ProbeTimeLockRift(Test, UCataclysmTimeLockRift::EverySecondsStat); }},
			{TEXT("time_lock_rift_radius_metres"),
			 [](FAutomationTestBase& Test) { ProbeTimeLockRift(Test, UCataclysmTimeLockRift::RadiusMetresStat); }},
			{TEXT("time_lock_rift_seconds"),
			 [](FAutomationTestBase& Test) { ProbeTimeLockRift(Test, UCataclysmTimeLockRift::BaseSecondsStat); }},
			{TEXT("time_lock_rift_seconds_per_enemy"),
			 [](FAutomationTestBase& Test) { ProbeTimeLockRift(Test, UCataclysmTimeLockRift::SecondsPerEnemyStat); }},
			{TEXT("time_lock_rift_most_seconds"),
			 [](FAutomationTestBase& Test) { ProbeTimeLockRift(Test, UCataclysmTimeLockRift::MostSecondsStat); }},
			{TEXT("time_lock_rift_stun_seconds"),
			 [](FAutomationTestBase& Test) { ProbeTimeLockRift(Test, UCataclysmTimeLockRift::StunSecondsStat); }},
			{TEXT("time_lock_rift_damage_taken_more_percent"),
			 [](FAutomationTestBase& Test) { ProbeTimeLockRift(Test, UCataclysmTimeLockRift::DamageTakenMorePercentStat); }},
			{TEXT("ally_buffs_refused"), &ProbeAllyBuffsRefused},
			{TEXT("deployable_blasts_strike_self"), &ProbeDeployableBlastsStrikeSelf},
			{TEXT("skill_slot_is_a_trap"), &ProbeSkillSlotIsATrap},
			{TEXT("trap_arming_speed"), [](FAutomationTestBase& Test) { ProbeTrapIncrease(Test, /*bArming=*/true); }},
			{TEXT("trap_trigger_radius"), [](FAutomationTestBase& Test) { ProbeTrapIncrease(Test, /*bArming=*/false); }},
			{TEXT("minion_reserve_percent_less"), &ProbeReservePercentLess},
			{TEXT("mana_reserve_reduction"), [](FAutomationTestBase& Test)
			 { ProbeManaReserve(Test, UCataclysmCommand::ManaReserveReductionStat, ECataclysmStatBucket::Flat, 10.0f, 40.0f); }},
			{TEXT("mana_reserve_percent_less"), [](FAutomationTestBase& Test)
			 { ProbeManaReserve(Test, UCataclysmCommand::ManaReservePercentLessStat, ECataclysmStatBucket::Flat, 50.0f, 25.0f); }},
			{TEXT("mana_reserve"), [](FAutomationTestBase& Test)
			 { ProbeManaReserve(Test, UCataclysmCommand::ManaReserveStat, ECataclysmStatBucket::More, -50.0f, 25.0f); }},
			{TEXT("traps_do_not_expire"), &ProbeTrapExpiry},
			{TEXT("trap_rearm_chance"),
			 [](FAutomationTestBase& Test) { ProbeTrapBlowHook(Test, ACataclysmMinion::TrapRearmChanceStat); }},
			{TEXT("trap_damage_to_triggering_enemy"),
			 [](FAutomationTestBase& Test) { ProbeTrapBlowHook(Test, ACataclysmMinion::TrapDamageToTriggeringEnemyStat); }},
			{TEXT("trap_triggering_enemy_max_health_damage"),
			 [](FAutomationTestBase& Test)
			 { ProbeTrapBlowHook(Test, ACataclysmMinion::TrapTriggeringEnemyMaxHealthDamageStat); }},
			{TEXT("trap_damage_over_time_share"),
			 [](FAutomationTestBase& Test) { ProbeTrapBlowHook(Test, ACataclysmMinion::TrapDamageOverTimeShareStat); }},
			{TEXT("trap_pull_radius"), &ProbeTrapPullRadius},
			{TEXT("damage_types_carried"), &ProbeDamageTypesCarried},
			{TEXT("socket_fits_any_gem"), &ProbeSocketFitsAnyGem},
			{TEXT("socketed_gem_effect"), &ProbeSocketedGemEffect},
			{TEXT("curse_death_extra_imps"), &ProbeCurseDeathExtraImps},
			{TEXT("energy_shield_on_minion_death_percent"), &ProbeShieldOnMinionDeath},
			{TEXT("minion_lifetime_renewed_every_seconds"), &ProbeLifetimeRenewed},
			{TEXT("kill_summons_minion_where_it_fell"), &ProbeKillSummonsMinion},
			{TEXT("armor_overwhelm_halved"), &ProbeArmorOverwhelmHalved},
			{TEXT("ultimate_fervour_cost_reduction"), &ProbeUltimateFervourCostReduction},
			{TEXT("fervour_decay_grace_seconds"), &ProbeFervourDecayGraceSeconds},
			{TEXT("health_restored_on_fervour_full"), &ProbeHealthRestoredOnFervourFull},
			{TEXT("attack_speed_reduction_suppressed"), &ProbeAttackSpeedReductionSuppressed},
			{TEXT("cripple_and_weaken_spread_on_death_metres"), &ProbeCrippleAndWeakenSpreadOnDeath},
			{TEXT("siphon_radius_metres"), &ProbeSiphonRadius},
			{TEXT("siphon_enemies_deal_less_percent"), &ProbeSiphonEnemiesDealLess},
			{TEXT("siphon_enemy_slow_percent"), &ProbeSiphonEnemySlow},
			{TEXT("siphon_linger_seconds"), &ProbeSiphonLinger},
			{TEXT("siphon_drain_weapon_percent"), &ProbeSiphonDrain},
			{TEXT("siphon_necrosis_chance"), &ProbeSiphonNecrosisChance},
			{TEXT("siphon_life_percent"), &ProbeSiphonLife},
			{TEXT("reserved_fervour_spent_percent"), &ProbeReservedFervourSpent},
			{TEXT("fervour_spent_returned_percent"), &ProbeFervourSpentReturned},
			{TEXT("fervour_lethal_save_every_seconds"), &ProbeFervourLethalSave},
			{TEXT("movement_on_cooldown_fervour_cost"), &ProbeMovementOnCooldownFervourCost},
			{TEXT("fervour_threshold_reduction"), &ProbeFervourThresholdReduction},
			{TEXT("cooldowns_recover_faster_percent"), &ProbeCooldownsRecoverFaster},
			{TEXT("reserved_fervour_counts_as_held_percent"), &ProbeReservedFervourCountsAsHeld},
			{TEXT("health_restored_on_critical_kill"), &ProbeHealthRestoredOnCriticalKill},
			// THE DEATH FINISH SLICE A (2026-11-26): Soul Fuel, Deeper Draw, Pyre and Spirit Volley.
			{TEXT("skill_fervour_spend"), &ProbeSkillFervourSpend},
			{TEXT("damage_per_skill_fervour_spent"), &ProbeDamagePerSkillFervourSpent},
			{TEXT("area_of_effect_per_five_fervour_spent"), &ProbeAreaPerFiveFervourSpent},
			{TEXT("spirit_volley_weapon_percent"), &ProbeSpiritVolleyWeaponPercent},
			// THE DEATH TREES' SLICE C6c (2026-11-25): the decay floor, Overflow and Unbroken Chain.
			{TEXT("fervour_decay_floor_percent"), &ProbeDecayFloorPercent},
			// AND THE DEATH TREES' SLICE C6d2's SHARED LEECH (2026-11-25).
			{TEXT("minion_damage_leeched_to_you_percent"), &ProbeMinionDamageLeechedToYou},
			{TEXT("minion_cannot_die_above_health_percent"), &ProbeMinionCannotDieAboveHealthPercent},
			{TEXT("minion_health_percent_of_yours_per_other_minion"), &ProbeMinionHealthPercentOfYoursPerOtherMinion},
			// AND THE DEATH TREES' SLICE C6e's DEATHMARK (2026-11-25).
			{TEXT("death_marks_held"), &ProbeDeathMarksHeld},
			{TEXT("fervour_overflow_attack_speed_seconds"), &ProbeOverflowAttackSpeedSeconds},
			{TEXT("kill_chain_seconds"), &ProbeKillChainSeconds},
			// THE DEATH TREES' SLICE C4b2 (2026-11-25): Death's Toll, the starting node's since issue #2951.
			{TEXT("follower_kills_count_as_yours"), &ProbeFollowerKillsCountAsYours},
			{TEXT("fervour_held_adds_no_damage"), &ProbeFervourHeldAddsNoDamage},
			// THE DEATH TREES' SLICE C4c1 (2026-11-25): Passed On's radius.
			{TEXT("overkill_explosion_radius_metres"), &ProbeOverkillExplosionRadiusMetres},
			// THE DEATH TREES' SEVEN STATS WITH NO ATTRIBUTE, probed since window death3-w3 found them unprobed.
			{TEXT("immune_to_slow"), &ProbeImmuneToSlow},
			{TEXT("immune_to_crowd_control"), &ProbeImmuneToCrowdControl},
			{TEXT("immune_to_stun"), &ProbeImmuneToStun},
			{TEXT("immune_to_stagger"), &ProbeImmuneToStagger},
			{TEXT("minion_movement_speed"), &ProbeMinionMovementSpeed},
			{TEXT("blows_on_you_build_double_minion_threat"), &ProbeBlowsOnYouBuildDoubleMinionThreat},
			{TEXT("minion_damage_taken"), &ProbeMinionDamageTaken},
			{TEXT("interpose_chance"), &ProbeInterposeChance},
			{TEXT("crit_multiplier_increases_to_poison_and_bleed_percent"), &ProbeLethalDose},
			{TEXT("movement_passes_through_enemies"), &ProbeMovementPassesThroughEnemies},
			{TEXT("charge_turn_degrees"), &ProbeChargeTurnDegrees},
			// THE NECROMANCER'S DETONATIONS, the finishing of the Death Cataclysm, slice C (2026-11-26).
			{TEXT("weapon_skills_detonate_own_minions"), &ProbeWeaponSkillsDetonateOwnMinions},
			{TEXT("minion_detonates_when_released"), &ProbeDetonatesWhenReleased},
			// AND THE DETONATION'S DAMAGE, which slice C put on the list of stats with no attribute and probed only among
			// the scaled stats; window dfb-w1 found it unprobed here. The scaled probe grants the stat on a stack and
			// asserts `UCataclysmDetonation::DamageMultiplierFor` reads it, which is what this table asks.
			{TEXT("minion_detonation_damage"), &ProbeScaledMinionDetonationDamage},
			{TEXT("minion_detonation_area"), &ProbeDetonationArea},
			{TEXT("minion_detonation_rot_seconds"), &ProbeDetonationRotSeconds},
			{TEXT("minion_detonation_rot_percent"), &ProbeDetonationRotPercent},
			{TEXT("minion_explodes_at_lifespan_end_chance"), &ProbeExplodesAtLifespanEndChance},
			{TEXT("minion_detonation_spreads_percent"), &ProbeDetonationSpreadsPercent},
			{TEXT("minion_detonation_spread_radius_metres"), &ProbeDetonationSpreadRadiusMetres},
			{TEXT("fervour_on_minion_detonated_reserve_multiple"), &ProbeFervourOnMinionDetonatedReserveMultiple},
			{TEXT("minions_detonate_on_contact"), &ProbeDetonateOnContact},
			{TEXT("minion_detonation_raises_husk_chance"), &ProbeDetonationRaisesHuskChance},
			{TEXT("minion_detonation_husk_seconds"), &ProbeDetonationHuskSeconds},
			{TEXT("minion_extra_raise_chance"), &ProbeMinionExtraRaiseChance},
			{TEXT("minions_cast_your_skills_within_metres"), &ProbeMinionsCastYourSkillsWithinMetres},
			{TEXT("minion_skill_copy_damage_percent"), &ProbeMinionSkillCopyDamagePercent},
			// THE WAR CLASSES' FERVOUR, slice C, 2026-11-24.
			{TEXT("fervour_per_hit_taken"), [](FAutomationTestBase& Test)
				{ ProbeWarFervourGain(Test, FCataclysmWarFervour::PerHitTakenStat,
					[](UAbilitySystemComponent* System) { return FCataclysmWarFervour::GainOnHitTaken(System); }); }},
			{TEXT("fervour_per_block"), [](FAutomationTestBase& Test)
				{ ProbeWarFervourGain(Test, FCataclysmWarFervour::PerBlockStat,
					[](UAbilitySystemComponent* System) { return FCataclysmWarFervour::GainOnBlock(System); }); }},
			// (`fervour_per_critical_strike` is probed above, with the Death line's reader: one stat, one probe, since
			// the bundle 3 merge.)
			{TEXT("fervour_per_trap_placed"), [](FAutomationTestBase& Test)
				{ ProbeWarFervourGain(Test, FCataclysmWarFervour::PerTrapPlacedStat,
					[](UAbilitySystemComponent* System)
					{ return FCataclysmWarFervour::GainOnTrapPlaced(System, FGameplayTagContainer()); }); }},
			{TEXT("fervour_per_gadget_placed"), [](FAutomationTestBase& Test)
				{ ProbeWarFervourGain(Test, FCataclysmWarFervour::PerGadgetPlacedStat,
					[](UAbilitySystemComponent* System)
					{ return FCataclysmWarFervour::GainOnGadgetPlaced(System, FGameplayTagContainer()); }); }},
			{TEXT("fervour_per_trap_triggered"), [](FAutomationTestBase& Test)
				{ ProbeWarFervourGain(Test, FCataclysmWarFervour::PerTrapTriggeredStat,
					[](UAbilitySystemComponent* System)
					{ return FCataclysmWarFervour::GainOnTrapTriggered(System, FGameplayTagContainer()); }); }},
			{TEXT("fervour_per_device_hit"), [](FAutomationTestBase& Test)
				{ ProbeWarFervourGain(Test, FCataclysmWarFervour::PerDeviceHitStat,
					[](UAbilitySystemComponent* System)
					{ return FCataclysmWarFervour::GainOnDeviceHit(System, FGameplayTagContainer()); }); }},
			{TEXT("fervour_decay_out_of_combat_per_second"), &ProbeWarFervourDecay},
			// THE BERSERKER'S STATES, 2026-11-25.
			{TEXT("fervour_per_hit_dealt"), [](FAutomationTestBase& Test)
				{ ProbeWarFervourGain(Test, FCataclysmWarFervour::PerHitDealtStat,
					[](UAbilitySystemComponent* System)
					{ return FCataclysmWarFervour::GainOnHitDealt(System, FGameplayTagContainer()); }); }},
			{TEXT("wrath_on_full_fervour"), [](FAutomationTestBase& Test)
				{ ProbeBerserkerStateFlag(Test, FCataclysmBerserkerStates::WrathOnFullFervourStat,
										  ECataclysmBerserkerState::Wrath); }},
			{TEXT("frenzy_on_full_fervour"), [](FAutomationTestBase& Test)
				{ ProbeBerserkerStateFlag(Test, FCataclysmBerserkerStates::FrenzyOnFullFervourStat,
										  ECataclysmBerserkerState::Frenzy); }},
			{TEXT("fervour_drain_per_second"), &ProbeBerserkerDrain},
			{TEXT("berserking_damage_per_fervour"), &ProbeBerserkingSpend},
			// THE WAR TREES' ENGINE SLICE E3 (2026-11-27).
			{TEXT("berserking_spends_half"), &ProbeBerserkingSpendsHalf},
			{TEXT("crit_chance_past_cap_to_multiplier"), &ProbeCritChancePastCapToMultiplier},
			{TEXT("block_chance_floor"), &ProbeBlockChanceFloor},
			{TEXT("blocked_lethal_hit_survived_every_seconds"), &ProbeBlockedLethalHitSurvived},
			{TEXT("damage_immunity_after_blocked_lethal_hit_seconds"), &ProbeBlockedLethalHitSurvived},
			{TEXT("fervour_on_blocked_lethal_hit_survived"), &ProbeBlockedLethalHitSurvived},
			{TEXT("combat_seconds_fall_slower"), &ProbeCombatSecondsFallSlower},
			{TEXT("critical_penetration"), &ProbeCriticalPenetration},
			{TEXT("blood_for_blood_reflect_percent"), &ProbeBloodForBloodReflectPercent},
			{TEXT("berserking_on_every_melee_hit"), &ProbeConditionedBerserkingOnEveryMeleeHit},
			// THE FERVOUR SPENDS, 2026-11-25.
			{TEXT("fervour_cost_per_negated_block"), &ProbeCostPerNegatedBlock},
			{TEXT("health_percent_per_ten_fervour_on_lethal_blow"), &ProbeLethalBlowHealthPerTenFervour},
			{TEXT("fervour_cost_per_extra_enemy_hit"), [](FAutomationTestBase& Test) { ProbeExtraEnemyTrade(Test, false); }},
			{TEXT("fervour_per_extra_enemy_hit_paid"), [](FAutomationTestBase& Test) { ProbeExtraEnemyTrade(Test, true); }},
			{TEXT("fervour_lost_to_regeneration"), [](FAutomationTestBase& Test) { ProbeRegenerationLoss(Test, false); }},
			{TEXT("regeneration_per_fervour_loss"), [](FAutomationTestBase& Test) { ProbeRegenerationLoss(Test, true); }},
			// RIPOSTE, VENGEFUL DISCHARGE AND CRIMSON TIDE, 2026-11-25.
			{TEXT("riposte_share_of_blocked"), [](FAutomationTestBase& Test) { ProbeRiposte(Test, 0); }},
			{TEXT("riposte_fervour_cost"), [](FAutomationTestBase& Test) { ProbeRiposte(Test, 1); }},
			{TEXT("riposte_stun_seconds_at_maximum"), [](FAutomationTestBase& Test) { ProbeRiposte(Test, 2); }},
			{TEXT("retaliation_pulse_drain_per_second"), [](FAutomationTestBase& Test) { ProbePulse(Test, 0); }},
			{TEXT("retaliation_pulse_radius_metres"), [](FAutomationTestBase& Test) { ProbePulse(Test, 1); }},
			{TEXT("retaliation_pulse_applies_bleed"), [](FAutomationTestBase& Test) { ProbePulse(Test, 2); }},
			{TEXT("health_percent_per_ten_fervour_spent"), &ProbeHealthPerTenFervourSpent},
			// SKULL SPLITTER, DEATHMARK AND BLOOD PRICE, 2026-11-25.
			{TEXT("crit_armor_removed_in_wrath"), [](FAutomationTestBase& Test) { ProbeSkullDeathmarkBlood(Test, 0); }},
			{TEXT("crit_armor_seconds"), [](FAutomationTestBase& Test) { ProbeSkullDeathmarkBlood(Test, 1); }},
			{TEXT("crit_armor_fervour_cost"), [](FAutomationTestBase& Test) { ProbeSkullDeathmarkBlood(Test, 2); }},
			{TEXT("crit_armor_stack_cap"), [](FAutomationTestBase& Test) { ProbeSkullDeathmarkBlood(Test, 3); }},
			{TEXT("deathmark_damage_taken_percent"), [](FAutomationTestBase& Test) { ProbeSkullDeathmarkBlood(Test, 4); }},
			{TEXT("deathmark_seconds"), [](FAutomationTestBase& Test) { ProbeSkullDeathmarkBlood(Test, 5); }},
			{TEXT("deathmark_fervour_cost"), [](FAutomationTestBase& Test) { ProbeSkullDeathmarkBlood(Test, 6); }},
			{TEXT("blood_price_percent_of_maximum_fervour"),
			 [](FAutomationTestBase& Test) { ProbeSkullDeathmarkBlood(Test, 7); }},
			{TEXT("blood_price_seconds"), [](FAutomationTestBase& Test) { ProbeSkullDeathmarkBlood(Test, 8); }},
			// THE SABOTEUR'S TRAP TIMING, 2026-11-25 (the C1 plan).
			{TEXT("traps_arm_instantly"), [](FAutomationTestBase& Test) { ProbeTrapTiming(Test, 0); }},
			{TEXT("trap_arming_seconds_added"), [](FAutomationTestBase& Test) { ProbeTrapTiming(Test, 1); }},
			{TEXT("trap_arming_seconds_less_per_other_trap"), [](FAutomationTestBase& Test) { ProbeTrapTiming(Test, 2); }},
			{TEXT("traps_not_set_off_while_arming"), [](FAutomationTestBase& Test) { ProbeTrapTiming(Test, 3); }},
			// PROXIMITY MINE THROWN, WAR-DAG-S-3, 2026-12-09.
			{TEXT("trap_thrown_metres"), &ProbeTrapThrownMetres},
			{TEXT("buff_ground_thrown_metres"), &ProbeBuffGroundThrownMetres},
			// THIN AIR, 2026-11-25 (the C5 plan), as the Saboteur rework of 2026-12-02 rewrote it.
			{TEXT("cannot_be_targeted_beyond_metres_while_moving"), &ProbeThinAir},
			// THE SHADOW'S LAST VOWS AND EVER MOVING, the Death line's finishing slice E (2026-11-26).
			{TEXT("afterimage_repeats_your_next_attack"), &ProbeAfterimage},
			{TEXT("shadow_clone_every_elite_kills"), [](FAutomationTestBase& Test) { ProbeShadowClone(Test, true); }},
			{TEXT("shadow_clone_seconds"), [](FAutomationTestBase& Test) { ProbeShadowClone(Test, false); }},
			{TEXT("movement_targets_an_enemy_within_metres"), &ProbeShadowStep},
			{TEXT("hits_strike_again"), [](FAutomationTestBase& Test) { ProbeHitsStrikeAgain(Test, false); }},
			{TEXT("evasion_against_area_percent"), &ProbeEvasionAgainstArea},
			// THE NECROMANCER'S REMAINS, the Death finish's slice D (2026-11-26).
			{TEXT("remains_left"), [](FAutomationTestBase& Test) { ProbeRemains(Test, 0); }},
			{TEXT("remains_raise_reach_metres"), [](FAutomationTestBase& Test) { ProbeRemains(Test, 1); }},
			{TEXT("minion_on_remains_reserve_percent_less"), [](FAutomationTestBase& Test) { ProbeRemains(Test, 2); }},
			{TEXT("remains_kept_on_raise_chance"), [](FAutomationTestBase& Test) { ProbeRemains(Test, 3); }},
			{TEXT("weapon_skills_detonate_remains"), [](FAutomationTestBase& Test) { ProbeRemains(Test, 4); }},
			{TEXT("remains_detonation_percent_of_maximum_health"),
			 [](FAutomationTestBase& Test) { ProbeRemains(Test, 5); }},
			{TEXT("remains_detonation_increased_per_ailment"), [](FAutomationTestBase& Test) { ProbeRemains(Test, 6); }},
			{TEXT("detonated_remains_pass_ailments"), [](FAutomationTestBase& Test) { ProbeRemains(Test, 7); }},
			{TEXT("remains_duration"), [](FAutomationTestBase& Test) { ProbeRemains(Test, 8); }},
			{TEXT("minion_leaves_remains_chance"), [](FAutomationTestBase& Test) { ProbeRemains(Test, 9); }},
			{TEXT("abomination_rises"), [](FAutomationTestBase& Test) { ProbeRemains(Test, 10); }},
			{TEXT("abomination_kill_percent_less"), [](FAutomationTestBase& Test) { ProbeRemains(Test, 11); }},
			{TEXT("bone_colossus"), [](FAutomationTestBase& Test) { ProbeRemains(Test, 12); }},
			// THE NECROMANCER'S ARMY, the Death line's finishing slice B (2026-11-26).
			{TEXT("summon_without_room_heals_permanent_percent"), [](FAutomationTestBase& Test) { ProbeNecromancerArmy(Test, 0); }},
			{TEXT("minion_crit_share_of_yours_percent"), [](FAutomationTestBase& Test) { ProbeNecromancerArmy(Test, 1); }},
			{TEXT("minion_rises_again_chance"), [](FAutomationTestBase& Test) { ProbeNecromancerArmy(Test, 2); }},
			{TEXT("minion_health_regen_percent_per_second"), [](FAutomationTestBase& Test) { ProbeNecromancerArmy(Test, 3); }},
			{TEXT("summon_raises_more_permanent_minions"), [](FAutomationTestBase& Test) { ProbeNecromancerArmy(Test, 4); }},
			{TEXT("permanent_minion_kill_rises_as_husk_chance"), [](FAutomationTestBase& Test) { ProbeNecromancerArmy(Test, 5); }},
			{TEXT("minion_death_rises_as_husk"), [](FAutomationTestBase& Test) { ProbeNecromancerArmy(Test, 6); }},
			{TEXT("kill_rises_as_skeleton_chance"), [](FAutomationTestBase& Test) { ProbeNecromancerArmy(Test, 7); }},
			{TEXT("movement_swaps_with_minion"), [](FAutomationTestBase& Test) { ProbeNecromancerArmy(Test, 8); }},
			{TEXT("skills_raise_husks_seconds_after_resource_full"), [](FAutomationTestBase& Test) { ProbeNecromancerArmy(Test, 9); }},
			{TEXT("damage_taken_split_with_minions"), [](FAutomationTestBase& Test) { ProbeNecromancerArmy(Test, 10); }},
			{TEXT("lone_revenant_held"), [](FAutomationTestBase& Test) { ProbeNecromancerArmy(Test, 11); }},
			{TEXT("minion_reserve"), [](FAutomationTestBase& Test) { ProbeNecromancerArmy(Test, 12); }},
			{TEXT("permanent_minion_raises_a_second_chance"), [](FAutomationTestBase& Test) { ProbeNecromancerArmy(Test, 13); }},
			};
			// THE SHAPE-PARAMETER STATS, issue #3098: one probe each, built from the list `ParamsFor` reads.
			for (const FCataclysmShapeParamStat& Entry : UCataclysmShapeParamRows::Stats())
			{
				const FString Stat = Entry.Stat;
				const FString Key = Entry.Key;
				const FString Word = Entry.Word ? Entry.Word : TEXT("");
				Listed.Add(Stat, [Stat, Key, Word](FAutomationTestBase& Test) { ProbeShapeParamStat(Test, Stat, Key, Word); });
			}
			return Listed;
		}();
		return Made;
	}
}

// EVERY TEST OPENS THE NAMESPACE INSIDE ITS OWN BODY, because this module is
// built as a unity blob and a `using namespace` at file scope reaches the other
// files concatenated with this one.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStatExemptionIsKeptTest,
	"Cataclysm.StatExemption.EveryStatWithNoAttributeIsActuallyRead",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Every name on the shared exemption list is read by code that changes its
 * answer, and a name with no probe fails by name.
 *
 * THIS IS THE HALF ISSUE #1025 WAS MISSING. The other checks stop refusing these
 * stats; none of them asks whether the claim behind the exemption is true.
 *
 * HOW TO PROVE IT WORKS: add a name to
 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()` that nothing reads, run
 * this group, and watch it name that stat and fail. Then take it out.
 */
bool FCataclysmStatExemptionIsKeptTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	const TArray<FString>& Exempt =
		UCataclysmPlayerClassStats::StatsWithNoAttribute();

	// A LIST THAT EMPTIED ITSELF WOULD PASS EVERY LOOP BELOW, which is what a
	// refactor that lost the contents looks like. The checks that read it would
	// go back to refusing the rows, so this would be reported somewhere --
	// but reported here first, and by name.
	if (!TestTrue(TEXT("the exemption list has names in it"), Exempt.Num() > 0))
	{
		return false;
	}

	for (const FString& Stat : Exempt)
	{
		const FProbe* Probe = Probes().Find(Stat);
		if (!Probe)
		{
			AddError(FString::Printf(
				TEXT("'%s' is exempt from needing a gameplay attribute and no "
					 "probe here reads it. An exemption is a promise that "
					 "bespoke code reads the stat; nothing checks that promise "
					 "but this. Add a probe that grants the stat and asserts "
					 "the reading code's answer changes, or take "
					 "the stat off "
					 "UCataclysmPlayerClassStats::StatsWithNoAttribute(). "
					 "Issue #1025 is what an unkept one costs."),
				*Stat));
			continue;
		}

		(*Probe)(*this);
	}

	AddInfo(FString::Printf(
		TEXT("%d exempt stats, each with a probe that observes its reader"),
		Exempt.Num()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEveryScaledStatIsAskedForTest,
	"Cataclysm.StatExemption.EveryStatTheDataScalesIsAskedForThroughThePipeline",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Every stat the shipped data SCALES is asked for through the pipeline, and a
 * scaled stat with no probe fails by name. Issue #1973.
 *
 * WHAT A SCALED ROW NEEDS THAT AN ORDINARY ONE DOES NOT. A scaled bonus is
 * never folded into its gameplay attribute -- it would be stale the moment the
 * reading moved -- so it reaches play ONLY where the consuming code asks for the
 * stat through the pipeline. Where the code reads the attribute instead, the row
 * is discarded in silence: nothing errors, nothing warns, and the node grants
 * nothing. `Ritualist_capstone_200#3` did exactly that from the day it was
 * written until the day this test's issue was filed.
 *
 * THE STAT SET COMES FROM THE DATA THE GAME LOADS, not from a list here. Every
 * row of the passive effect table and the enchantment effect table carrying a
 * scale contributes its stat, so a NEW scaled row on a stat nothing asks for
 * fails this test by name on the next run, which is the whole point.
 *
 * WHY THE PROBES MEASURE BEHAVIOUR. A source search cannot answer "does anything
 * ask for this stat": measured on 2026-09-17, deriving the answer from the
 * engine's call sites got three of eleven wrong, and two of the three are
 * unfollowable in principle -- one stat has no lookup call at all because its
 * asker finds the stat line and runs the pipeline inline, and another is asked
 * through a lambda that takes the stat as a parameter. So each probe grants a
 * scaled row, moves the reading, and asserts the engine's own answer moves.
 *
 * EACH PROBE USES A SCALE THE SHIPPED DATA REALLY PAIRS WITH ITS STAT. A probe
 * on a convenient reading no row uses could pass while every real row on that
 * stat was dead.
 *
 * WHAT THIS DOES NOT MEASURE, SAID PLAINLY. The eleven stats are paired with
 * fourteen scales in 31 combinations; this proves the STAT is asked, once per
 * stat. A scale's reading also has to be one the asker's own conditions carry,
 * and some readings are filled by a wrapper at particular call sites, so a
 * pairing can be dead while its stat is asked. Surveying all 31 is its own work.
 */
bool FCataclysmEveryScaledStatIsAskedForTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	const UDataTable* Passives = UCataclysmPassiveTree::LoadEffectTable();
	const UDataTable* Enchantments =
		UCataclysmItemModifiers::LoadEnchantmentEffectTable();
	if (!TestNotNull(TEXT("the passive effect table loads"),
					 const_cast<UDataTable*>(Passives))
		|| !TestNotNull(TEXT("the enchantment effect table loads"),
						const_cast<UDataTable*>(Enchantments)))
	{
		AddError(TEXT("Run  python tools/run_editor_python.py "
					  "tools/generate_datatable_assets.py"));
		return false;
	}

	TSet<FString> Scaled;
	Passives->ForeachRow<FCataclysmPassiveEffectRow>(
		TEXT("EveryStatTheDataScales"),
		[&Scaled](const FName&, const FCataclysmPassiveEffectRow& Row)
		{
			if (!Row.Scale.IsEmpty())
			{
				Scaled.Add(Row.Stat);
			}
		});
	Enchantments->ForeachRow<FCataclysmEnchantmentEffectRow>(
		TEXT("EveryStatTheDataScales"),
		[&Scaled](const FName&, const FCataclysmEnchantmentEffectRow& Row)
		{
			if (!Row.Scale.IsEmpty())
			{
				Scaled.Add(Row.Stat);
			}
		});

	// A TABLE THAT LOADED EMPTY WOULD PASS EVERY LOOP BELOW, which is what a
	// stale or half-built asset looks like. Refused here rather than reported as
	// a clean run over nothing.
	if (!TestTrue(TEXT("the shipped data scales some stats"), Scaled.Num() > 0))
	{
		return false;
	}

	for (const FString& Stat : Scaled)
	{
		const FProbe* Probe = ScaledProbes().Find(Stat);
		if (!Probe)
		{
			AddError(FString::Printf(
				TEXT("a shipped row scales '%s' and no probe here proves the "
					 "engine asks for it. A scaled row is never folded into a "
					 "gameplay attribute, so a stat nothing asks for grants "
					 "NOTHING and says nothing. Add a probe that grants the "
					 "stat with a scale the data really pairs with it, moves "
					 "the reading, and asserts the engine's answer changes -- "
					 "or give the stat an asker. Issue #1973 is what one dead "
					 "row cost."),
				*Stat));
			continue;
		}
		(*Probe)(*this);
	}

	// AND THE LIST THE GENERATOR REFUSES BY IS THE SAME SET, which one Python
	// check holds: `tools/tests/` reads the probe table above and requires it to
	// equal `STATS_WITH_AN_ASKER` in `tools/generate_datatables.py`. Stated here
	// so a reader of this test knows where the refusal lives.
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEveryConditionedProbeTest,
	"Cataclysm.StatExemption.AConditionedRowIsJudgedWhereEachOfTheseStatsIsUsed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A row under a condition reaches play only where the code that uses its stat
 * asks the stat pipeline. Issue #1833, 2026-10-06.
 *
 * WHY THIS EXISTS. A gameplay attribute is worked out with every condition
 * refused, so a conditioned row on a stat whose consumer reads the attribute is
 * accepted, built, imported and dead. A resistance row under `health_below`
 * would have been one on 2026-10-05. `tools/generate_datatables.py` now refuses
 * a conditioned row on a stat outside `CONDITIONED_STATS_WITH_AN_ASKER`, and
 * the promise behind each name on that list can only be measured here.
 *
 * THESE ARE THE STATS THE SHIPPED DATA CONDITIONS THAT NO OTHER PROBE
 * COVERED. The scaled probes above measure the same ask for the others: a scale
 * and a condition are both judged against the state handed over when the stat
 * is asked for. `tools/tests/test_every_conditioned_stat_has_an_asker.py` holds
 * the generator's list to the three probe tables in this file.
 *
 * EVERY PROBE RUNS, WHATEVER THE DATA HOLDS, so a consumer changed to read its
 * attribute fails here by name.
 */
bool FCataclysmEveryConditionedProbeTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	// TWENTY-FIVE SINCE 2026-11-24, when the Masochist tree rework stated
	// `fervour_lost_to_healing` under a condition (Threadbare). TWENTY-EIGHT THE
	// SAME DAY, for the Death classes' kill generator's three stats. THIRTY-SEVEN ON 2026-11-25: the Death trees' slices
	// C3d to C4d3 added eight probes and moved only the Python pin, so this one stood at 28 under a table of 36 until
	// slice C6d1 added `immune_to_slow`. `test_every_conditioned_stat_has_an_asker.py` holds the two pins equal now.
	// THIRTY-EIGHT ON 2026-11-26, for Ever Moving's `evasion_against_area_percent` (the Death line's finishing slice E).
	// FORTY-EIGHT SINCE THE WAR TREES' ENGINE SLICES E1 TO E3 (2026-11-27): E1's three immunities, unmitigated
	// retaliation and the retaliation radius, E2's full-circle swing and Fervour per enemy hit, and E3's Bloodied,
	// Berserker's Rage and Eye of the Storm. FORTY-NINE SINCE WINDOW 2 (2026-11-28): Siege Mode's gadget range. FIFTY THE SAME DAY: Last Stand
	// Protocol's and Jury Rigged's gadget attack speed.
	if (!TestEqual(TEXT("the fifty probes are all here"), ConditionedProbes().Num(), 50))
	{
		return false;
	}
	for (const TPair<FString, FProbe>& Probe : ConditionedProbes())
	{
		Probe.Value(*this);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionDurationFloorTest,
	"Cataclysm.StatExemption.AMinionDurationCutByAHundredPerCentKeepsTheStatedLifetime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A summoner whose `minion_duration` stands at -100% summons a minion that
 * still expires. Issue #1515.
 *
 * WHY THIS GUARD HAS ITS OWN TEST. `ACataclysmMinion::Spawn` multiplies the
 * stated lifetime by one plus the summoner's increases, and at -100% that is
 * nothing. `SetLifeSpan(0)` means "never expires", so without the guard a
 * minion would stay for ever. The guard keeps the stated lifetime instead. No
 * shipped row reduces the duration, which is exactly why nothing else would
 * notice the guard going missing.
 *
 * AND -150% TOO, because the multiplier is floored at zero before it is used:
 * a larger cut must land on the same guard rather than on a negative lifespan.
 */
bool FCataclysmMinionDurationFloorTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	for (const float Cut : {-100.0f, -150.0f})
	{
		FScopedFighter Summoner(World, /*AttackDamage=*/0.0f);
		Grant(Summoner.Actor, TEXT("minion_duration"), Cut);

		ACataclysmMinion* Imp = SummonImp(*this, World, Summoner.Actor);
		if (!Imp)
		{
			return false;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };

		// THE SAME TWENTY `SummonImp` STATES, and not zero, which would be a
		// minion that never leaves.
		TestEqual(*FString::Printf(
					  TEXT("at %.0f%% duration the imp keeps the stated lifetime"),
					  Cut),
				  Imp->GetLifeSpan(), 20.0f, 0.01f);
	}
	return true;
}

// THE TWO CHANCES A DEFENDER ROLLS AGAINST AN INCOMING BLOW. Ruled 2026-10-06: "Spells that hit you have a 15%-30%
// chance to be absorbed dealing no damage" and "Melee attacks that hit you have a 10%-20% chance to be reflected back as
// retaliation damage". Issue #1833.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSpellAbsorbChanceTest,
	"Cataclysm.StatExemption.ASpellIsAbsorbedOnItsRollAndABlowThatIsNotASpellNever",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSpellAbsorbChanceTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinnedRoll Critical(TEXT("Cataclysm.CritRoll"), 100.0f);
	FPinnedRoll Absorb(TEXT("Cataclysm.SpellAbsorbRoll"), 29.0f);
	if (!TestNotNull(TEXT("set-up: the absorb roll can be pinned"), Absorb.Variable))
	{
		return false;
	}
	FScopedFighter Attacker(World, /*AttackDamage=*/1000.0f);
	FScopedFighter Plain(World, /*AttackDamage=*/0.0f);
	FScopedFighter Carrying(World, /*AttackDamage=*/0.0f);
	CarryAChance(Carrying, UCataclysmDamageCalculation::SpellAbsorbChanceStat, 30.0f);

	const float Whole = TaggedBlowOn(Attacker, Plain, TEXT("Type.Spell"));
	if (!TestTrue(TEXT("control: a spell hurts a defender carrying none of the chance"), Whole > 0.0f))
	{
		return false;
	}

	// A ROLL BELOW THE CHANCE ABSORBS THE SPELL.
	if (!TestEqual(TEXT("a roll of 29 against a chance of 30: the spell deals nothing"),
				   TaggedBlowOn(Attacker, Carrying, TEXT("Type.Spell")), 0.0f, 0.001f))
	{
		return false;
	}
	// A ROLL AT THE CHANCE DOES NOT.
	Absorb.Variable->Set(30.0f, ECVF_SetByConsole);
	TestEqual(TEXT("a roll of 30 against a chance of 30: the spell deals the whole"),
			  TaggedBlowOn(Attacker, Carrying, TEXT("Type.Spell")), Whole, 0.01f);
	// A BLOW THAT IS NOT A SPELL IS NEVER ABSORBED, whatever the roll.
	Absorb.Variable->Set(0.0f, ECVF_SetByConsole);
	TestTrue(TEXT("a melee blow is not absorbed"), TaggedBlowOn(Attacker, Carrying, TEXT("Type.Melee")) > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMeleeReflectChanceTest,
	"Cataclysm.StatExemption.AReflectedMeleeHitIsNotTakenAndIsPaidBackWholeAsRetaliationIsPriced",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMeleeReflectChanceTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinnedRoll Critical(TEXT("Cataclysm.CritRoll"), 100.0f);
	FPinnedRoll Reflect(TEXT("Cataclysm.MeleeReflectRoll"), 0.0f);
	if (!TestNotNull(TEXT("set-up: the reflect roll can be pinned"), Reflect.Variable))
	{
		return false;
	}
	FScopedFighter Attacker(World, /*AttackDamage=*/1000.0f);

	// WHAT RETALIATION AT 100 PER CENT SENDS BACK, which is the price a reflected hit is paid at.
	FScopedFighter Retaliating(World, /*AttackDamage=*/0.0f);
	Retaliating.AbilitySystem->SetNumericAttributeBase(Combat::GetRetaliationAttribute(), 100.0f);
	float AttackerBefore = Attacker.Health();
	const float TakenByTheRetaliator = TaggedBlowOn(Attacker, Retaliating, TEXT("Type.Melee"));
	const float SentBackByRetaliation = AttackerBefore - Attacker.Health();
	if (!TestTrue(TEXT("control: a retaliating defender is hurt and sends something back"),
				  TakenByTheRetaliator > 0.0f && SentBackByRetaliation > 0.0f))
	{
		return false;
	}

	// A REFLECTED HIT: THE DEFENDER TAKES NONE OF IT, AND THE WHOLE OF IT GOES BACK AT THAT PRICE.
	FScopedFighter Reflecting(World, /*AttackDamage=*/0.0f);
	CarryAChance(Reflecting, UCataclysmDamageCalculation::MeleeReflectChanceStat, 20.0f);
	AttackerBefore = Attacker.Health();
	if (!TestEqual(TEXT("the reflecting defender takes none of the melee hit"),
				   TaggedBlowOn(Attacker, Reflecting, TEXT("Type.Melee")), 0.0f, 0.001f))
	{
		return false;
	}
	const float SentBackByTheReflection = AttackerBefore - Attacker.Health();
	TestEqual(TEXT("and sends back what retaliation at 100 per cent sends"), SentBackByTheReflection,
			  SentBackByRetaliation, 0.01f);

	// A ROLL AT THE CHANCE DOES NOT REFLECT, and a spell is never reflected.
	Reflect.Variable->Set(20.0f, ECVF_SetByConsole);
	AttackerBefore = Attacker.Health();
	TestTrue(TEXT("a roll of 20 against a chance of 20: the hit is taken"),
			 TaggedBlowOn(Attacker, Reflecting, TEXT("Type.Melee")) > 0.0f);
	TestEqual(TEXT("and nothing goes back"), AttackerBefore - Attacker.Health(), 0.0f, 0.001f);
	Reflect.Variable->Set(0.0f, ECVF_SetByConsole);
	AttackerBefore = Attacker.Health();
	TestTrue(TEXT("a spell is not reflected"), TaggedBlowOn(Attacker, Reflecting, TEXT("Type.Spell")) > 0.0f);
	TestEqual(TEXT("and nothing goes back for it"), AttackerBefore - Attacker.Health(), 0.0f, 0.001f);

	// A DEFENDER THAT ALSO RETALIATES PAYS ONCE FOR A REFLECTED HIT, not once for each.
	FScopedFighter Both(World, /*AttackDamage=*/0.0f);
	Both.AbilitySystem->SetNumericAttributeBase(Combat::GetRetaliationAttribute(), 100.0f);
	CarryAChance(Both, UCataclysmDamageCalculation::MeleeReflectChanceStat, 20.0f);
	AttackerBefore = Attacker.Health();
	TaggedBlowOn(Attacker, Both, TEXT("Type.Melee"));
	TestEqual(TEXT("a defender that reflects and retaliates sends back the reflection alone"),
			  AttackerBefore - Attacker.Health(), SentBackByTheReflection, 0.01f);
	return true;
}

// TERRAIN'S HALF OF TWO OF THE ZONE STATS. Ruled 2026-10-06: "persistent AOE effects" are ground zones and terrain, so
// `persistent_area_duration` and `only_one_persistent_area` reach a terrain piece too, and the change that added them
// tested only the ground zone's half. Issue #1833.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTerrainReadsTheZoneStatsTest,
	"Cataclysm.StatExemption.ATerrainPieceLastsLessWithTheDurationStatAndANewOneEndsAnEarlierOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTerrainReadsTheZoneStatsTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	/** What two strikes that each raise a wall leave: how long the first lasts, and how many stand after each. */
	struct FRead
	{
		bool bMade = false;
		float FirstLastsSeconds = -1.0f;
		int32 AfterOne = -1;
		int32 AfterTwo = -1;
	};
	const auto TwoWalls = [](TFunctionRef<void(TMap<FName, FCataclysmStatInputs>&)> Carry) -> FRead
	{
		FRead Read;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Read;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FScopedSwinger Caster(World, FVector::ZeroVector);
		TMap<FName, FCataclysmStatInputs> Inputs;
		Carry(Inputs);
		if (Inputs.Num() > 0)
		{
			Caster.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}
		// UPTHRUST'S OWN SHAPE, without its burn and its launch: a strike that raises a wall for 8 seconds.
		const auto RaiseAWall = [&Caster](ECataclysmAbilitySlot Slot) -> bool
		{
			const FGameplayAbilitySpecHandle Handle = Caster.AbilitySystem->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), Slot, /*Level=*/100, Caster.Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid()
				? Caster.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmStrikeSkill* Strike = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (!Strike)
			{
				return false;
			}
			Strike->SkillName = TEXT("A strike raising a wall");
			Strike->Params = UCataclysmSkillShapes::ParseParams(
				TEXT("Radius=10; Angle=15; Terrain=Wall; TerrainSize=10; TerrainDuration=8"));
			Strike->SkillTags = UCataclysmSkillShapes::TagsFromCell(
				TEXT("Item.Weapon.Warhammer, Element.Demonic, Type.AOE.Persistent, Type.Melee"));
			return Caster.AbilitySystem->TryActivateAbility(Handle);
		};
		const auto Standing = [World, &Caster](ACataclysmTerrain** OutOne = nullptr) -> int32
		{
			int32 Count = 0;
			for (TActorIterator<ACataclysmTerrain> It(World); It; ++It)
			{
				if (IsValid(*It) && It->GetOwner() == Caster.Actor)
				{
					++Count;
					if (OutOne)
					{
						*OutOne = *It;
					}
				}
			}
			return Count;
		};

		if (!RaiseAWall(ECataclysmAbilitySlot::Heavy))
		{
			return Read;
		}
		Read.bMade = true;
		ACataclysmTerrain* First = nullptr;
		Read.AfterOne = Standing(&First);
		Read.FirstLastsSeconds = First ? First->GetLifeSpan() : -1.0f;
		Read.AfterTwo = RaiseAWall(ECataclysmAbilitySlot::Special) ? Standing() : -1;
		return Read;
	};

	const FRead Plain = TwoWalls([](TMap<FName, FCataclysmStatInputs>&) {});
	const FRead Cut = TwoWalls([](TMap<FName, FCataclysmStatInputs>& Inputs)
	{
		FCataclysmStatModifier Half;
		Half.Bucket = ECataclysmStatBucket::More;
		Half.Source = ECataclysmModifierSource::Enchantment;
		Half.Value = -50.0f;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmDamageCalculation::PersistentAreaDurationStat));
		Line.Base = UCataclysmDamageCalculation::NormalPersistentAreaDuration;
		Line.Modifiers = {Half};
	});
	const FRead OnlyOne = TwoWalls([](TMap<FName, FCataclysmStatInputs>& Inputs)
	{
		CarryFlat(Inputs, UCataclysmDamageCalculation::OnlyOnePersistentAreaStat, 1.0f);
	});
	if (!TestTrue(TEXT("set-up: each caster raised a wall"), Plain.bMade && Cut.bMade && OnlyOne.bMade)
		|| !TestEqual(TEXT("set-up: a plain caster's two strikes leave one wall, then two"),
					  Plain.AfterOne * 10 + Plain.AfterTwo, 12))
	{
		return false;
	}

	// THE DURATION STAT REACHES TERRAIN.
	TestEqual(TEXT("a plain caster's wall lasts its stated 8 seconds"), Plain.FirstLastsSeconds, 8.0f, 0.01f);
	TestEqual(TEXT("and with 50% less of the duration stat it lasts 4"), Cut.FirstLastsSeconds, 4.0f, 0.01f);

	// AND SO DOES THE ONLY-ONE RULE: a new terrain piece ends the earlier one.
	TestEqual(TEXT("a caster that may hold only one has one wall after the first strike"), OnlyOne.AfterOne, 1);
	TestEqual(TEXT("and still one after the second"), OnlyOne.AfterTwo, 1);
	return true;
}

// THE TARGET STANDS IN ONE OF THE ASKER'S ZONES. Ruled 2026-10-06: "You deal 15%-30% increased damage to enemies
// standing in your persistent AOE zones" is a row carrying the condition `target_in_your_zone`. Issue #1833.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTargetInYourZoneTest,
	"Cataclysm.StatExemption.ABonusForEnemiesStandingInYourZonesReachesOnlyThoseInAZoneYouOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTargetInYourZoneTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	// EVERY BLOW'S CRITICAL STRIKE ROLL IS NOUGHT, so a blow critically strikes exactly when its chance is above
	// nought. The chance is nought on its base and a hundred only while the condition holds, which makes "did it
	// critically strike" the reading of the condition, as the boss test in CataclysmCriticalStrikeTests.cpp does.
	const FPinnedRoll Critical(TEXT("Cataclysm.CritRoll"), 0.0f);

	FScopedSwinger Attacker(World, FVector::ZeroVector);
	FScopedSwinger Stranger(World, FVector(-2000.0f, 0.0f, 0.0f));
	FScopedSwinger InMine(World, FVector(100.0f, 0.0f, 0.0f));
	FScopedSwinger InAStrangers(World, FVector(1000.0f, 0.0f, 0.0f));
	ACataclysmGroundZone* Mine = ACataclysmGroundZone::Spawn(Attacker.Actor, FVector::ZeroVector, 300.0f, 10.0f, 1.0f);
	ACataclysmGroundZone* Theirs =
		ACataclysmGroundZone::Spawn(Stranger.Actor, FVector(1000.0f, 0.0f, 0.0f), 300.0f, 10.0f, 1.0f);
	if (!TestNotNull(TEXT("set-up: the attacker's zone"), Mine) || !TestNotNull(TEXT("set-up: a stranger's zone"), Theirs)
		|| !TestTrue(TEXT("set-up: each enemy stands in the zone meant for it"),
					 Mine->Covers(InMine.Actor->GetActorLocation()) && !Mine->Covers(InAStrangers.Actor->GetActorLocation())
						 && Theirs->Covers(InAStrangers.Actor->GetActorLocation())))
	{
		return false;
	}

	const auto Carry = [&Attacker](ECataclysmStatCondition Condition)
	{
		FCataclysmStatModifier Conditional;
		Conditional.Bucket = ECataclysmStatBucket::Flat;
		Conditional.Source = ECataclysmModifierSource::Enchantment;
		Conditional.Value = 100.0f;
		Conditional.Condition = Condition;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(TEXT("crit_chance")));
		Line.Base = 0.0f;
		Line.Modifiers = {Conditional};
		Attacker.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
	};
	const auto Strike = [&Attacker](FScopedSwinger& Target)
	{
		FCataclysmDamageResult Result;
		UCataclysmSkillEffects::ApplyHit(Attacker.Actor, Target.Actor, 100.0f, FGameplayTagContainer(),
										 FCataclysmHitDelivery(), &Result);
		return Result;
	};

	// CONTROL: WITH NO ROW, NOTHING CRITICALLY STRIKES, so the readings below are the row's.
	Carry(ECataclysmStatCondition::TargetIsBoss);
	if (!TestFalse(TEXT("control: with a row that asks something else, a blow on the enemy in the zone does not critically strike"),
				   Strike(InMine).bWasCritical))
	{
		return false;
	}

	Carry(ECataclysmStatCondition::TargetStandsInYourZone);
	if (!TestTrue(TEXT("a blow on the enemy standing in the attacker's zone carries the bonus"), Strike(InMine).bWasCritical))
	{
		return false;
	}
	TestFalse(TEXT("a blow on the enemy standing in a stranger's zone does not"), Strike(InAStrangers).bWasCritical);

	// AND IT IS WHERE THE ENEMY STANDS NOW: once it has left the zone, the bonus is gone.
	InMine.Actor->SetActorLocation(FVector(100.0f, 3000.0f, 0.0f));
	TestFalse(TEXT("once the enemy has left the zone, a blow on it does not"), Strike(InMine).bWasCritical);

	// AND A ZONE THAT IS GONE COUNTS FOR NOTHING.
	InMine.Actor->SetActorLocation(FVector(100.0f, 0.0f, 0.0f));
	Mine->Destroy();
	TestFalse(TEXT("once the zone is gone, a blow on the enemy where it stood does not"), Strike(InMine).bWasCritical);
	return true;
}

// A ROW GIVES A ZONE TO A SKILL THAT STATES NO GROUND. Ruled 2026-10-06: "Your movement ability leaves a persistent
// AOE zone at both start and end locations", "Charge skills leave a persistent AOE zone at the impact point" and
// "Your spells leave a persistent AOE zone at the impact point". Issue #1833.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmARowGivesAZoneTest,
	"Cataclysm.StatExemption.ARowGivesAZoneOnlyToASkillThatStatesNoGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmARowGivesAZoneTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	const auto Nothing = [](TMap<FName, FCataclysmStatInputs>&) {};
	const auto BothEnds4 = [](TMap<FName, FCataclysmStatInputs>& Inputs)
	{
		CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneAtStartAndEndSecondsStat, 4.0f);
	};
	const auto Impact3 = [](TMap<FName, FCataclysmStatInputs>& Inputs)
	{
		CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, 3.0f);
	};
	const auto BothRows = [](TMap<FName, FCataclysmStatInputs>& Inputs)
	{
		CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneAtStartAndEndSecondsStat, 4.0f);
		CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, 3.0f);
	};
	const auto BothRowsAndOnlyOne = [](TMap<FName, FCataclysmStatInputs>& Inputs)
	{
		CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneAtStartAndEndSecondsStat, 4.0f);
		CarryFlat(Inputs, UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, 3.0f);
		CarryFlat(Inputs, UCataclysmDamageCalculation::OnlyOnePersistentAreaStat, 1.0f);
	};
	UClass* Movement = UCataclysmMovementSkill::StaticClass();
	const TCHAR* MoveTags = TEXT("Item.Weapon.Wand, Element.Demonic, Slot.Movement");
	const TCHAR* ChargeTags = TEXT("Item.Weapon.Sword, Element.Demonic, Keyword.Charge, Slot.Movement");
	const TCHAR* SpellTags = TEXT("Item.Weapon.Wand, Element.Demonic, Type.Spell");
	bool bUsed = false;

	// THE ROW'S ZONE IS THE ZONE A SKILL STATING "1.5 M, 4 SECONDS, 10 OF A HIT" LEAVES. One blink states that
	// ground and wears no row; the other states none and wears the row at 4 seconds.
	const TArray<FLeftZone> Stated = ZonesLeftByOneUse(Movement,
		TEXT("Mode=Blink; Range=8; Radius=3.5; GroundRadius=1.5; GroundDuration=4; GroundPercent=10"), MoveTags, Nothing, bUsed);
	if (!TestTrue(TEXT("set-up: the blink that states ground ran and left two zones"), bUsed && Stated.Num() == 2))
	{
		return false;
	}
	const TArray<FLeftZone> Given = ZonesLeftByOneUse(Movement, TEXT("Mode=Blink; Range=8; Radius=3.5"), MoveTags, BothEnds4, bUsed);
	if (!TestTrue(TEXT("the blink that states none ran"), bUsed)
		|| !TestEqual(TEXT("and under the row it leaves two zones"), Given.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the stated ground deals something a sweep"), Stated[0].PerSweep > 0.0f);
	TestEqual(TEXT("the row's zone is 1.5 metres in radius"), Given[0].RadiusCm, 150.0f, 0.01f);
	TestEqual(TEXT("which is the radius the stated ground has"), Given[0].RadiusCm, Stated[0].RadiusCm, 0.01f);
	TestEqual(TEXT("and a sweep of it deals what a sweep of ground stating 10 deals"), Given[0].PerSweep, Stated[0].PerSweep, 0.001f);
	TestEqual(TEXT("and it lasts as long"), Given[0].LastsSeconds, Stated[0].LastsSeconds, 0.01f);
	TestTrue(TEXT("the row's zone carries the skill's own damage type"),
			 Given[0].DamageType == UCataclysmDamageCalculation::DamageTypeFromTags(UCataclysmSkillShapes::TagsFromCell(MoveTags)));
	TestFalse(TEXT("which is a type and not none"), Given[0].DamageType.IsNone());
	TestTrue(TEXT("control: a skill's own ground is handed none, as before"), Stated[0].DamageType.IsNone());

	// A SKILL THAT STATES GROUND KEEPS ITS OWN AND GETS NONE FROM EITHER ROW.
	const TArray<FLeftZone> Kept = ZonesLeftByOneUse(Movement,
		TEXT("Mode=Blink; Range=8; Radius=3.5; GroundRadius=1.5; GroundDuration=6; GroundPercent=10"), MoveTags, BothRows, bUsed);
	if (TestTrue(TEXT("the blink that states ground ran under both rows"), bUsed)
		&& TestEqual(TEXT("and still leaves its own two zones and no more"), Kept.Num(), 2))
	{
		TestEqual(TEXT("each lasting its own stated 6 seconds"), Kept[0].LastsSeconds, 6.0f, 0.01f);
	}

	// A CHARGE SKILL UNDER BOTH ROWS: one zone where it began, and two where it arrived, one from each row.
	const TArray<FLeftZone> Charged = ZonesLeftByOneUse(Movement, TEXT("Mode=Charge; Range=8; Radius=1.5"), ChargeTags, BothRows, bUsed);
	if (TestTrue(TEXT("the charge ran under both rows"), bUsed)
		&& TestEqual(TEXT("and leaves three zones"), Charged.Num(), 3))
	{
		TestTrue(TEXT("one where it began"), Charged[0].At.Size2D() < 100.0f);
		TestEqual(TEXT("lasting the 4 seconds of the start-and-end row"), Charged[0].LastsSeconds, 4.0f, 0.01f);
		TestTrue(TEXT("and two where it arrived"), Charged[1].At.Size2D() > 400.0f && Charged[2].At.Size2D() > 400.0f);
		TestEqual(TEXT("one of those lasting the 3 seconds of the impact row"),
				  FMath::Min(Charged[1].LastsSeconds, Charged[2].LastsSeconds), 3.0f, 0.01f);
		TestEqual(TEXT("and the other the 4 of the start-and-end row"),
				  FMath::Max(Charged[1].LastsSeconds, Charged[2].LastsSeconds), 4.0f, 0.01f);
	}

	// AND WITH "ONLY ONE PERSISTENT AREA" WORN TOO, the ordinary rule ends each earlier one, and one is left.
	const TArray<FLeftZone> OnlyOne = ZonesLeftByOneUse(Movement, TEXT("Mode=Charge; Range=8; Radius=1.5"), ChargeTags, BothRowsAndOnlyOne, bUsed);
	TestTrue(TEXT("the charge ran under both rows and the only-one row"), bUsed);
	TestEqual(TEXT("and is left with one zone"), OnlyOne.Num(), 1);

	// THE IMPACT ROW ON THE OTHER KINDS OF SKILL. A projectile: where its flight ended.
	const TArray<FLeftZone> Shot = ZonesLeftByOneUse(UCataclysmProjectileSkill::StaticClass(),
		TEXT("Range=14; Radius=1.5; Pierce=0; Speed=0"), SpellTags, Impact3, bUsed);
	if (TestTrue(TEXT("the projectile ran"), bUsed) && TestEqual(TEXT("and leaves one zone"), Shot.Num(), 1))
	{
		TestTrue(TEXT("away from its user"), Shot[0].At.Size2D() > 400.0f);
	}
	const TArray<FLeftZone> ShotPlain = ZonesLeftByOneUse(UCataclysmProjectileSkill::StaticClass(),
		TEXT("Range=14; Radius=1.5; Pierce=0; Speed=0"), SpellTags, Nothing, bUsed);
	TestTrue(TEXT("control: the projectile ran with no row"), bUsed);
	TestEqual(TEXT("control: and leaves no zone"), ShotPlain.Num(), 0);

	// A strike: under its user.
	const TArray<FLeftZone> Struck = ZonesLeftByOneUse(UCataclysmStrikeSkill::StaticClass(),
		TEXT("Radius=3; Angle=360"), SpellTags, Impact3, bUsed);
	if (TestTrue(TEXT("the strike ran"), bUsed) && TestEqual(TEXT("and leaves one zone"), Struck.Num(), 1))
	{
		TestTrue(TEXT("under its user"), Struck[0].At.Size2D() < 100.0f);
	}

	// A curse: under the enemy it was laid on, which stands 6 metres to the side.
	const TArray<FLeftZone> Cursed = ZonesLeftByOneUse(UCataclysmDebuffSkill::StaticClass(),
		TEXT("Range=12; MaxTargets=1; EffectDuration=6; Effect=Shred"), SpellTags, Impact3, bUsed);
	if (TestTrue(TEXT("the curse ran"), bUsed) && TestEqual(TEXT("and leaves one zone"), Cursed.Num(), 1))
	{
		TestTrue(TEXT("under the enemy it was laid on"), FVector::Dist2D(Cursed[0].At, FVector(0.0f, 600.0f, 0.0f)) < 100.0f);
	}

	// AND THE START-AND-END ROW IS READ BY A MOVEMENT SKILL ONLY: a strike under it leaves nothing.
	const TArray<FLeftZone> StruckUnderTheOther = ZonesLeftByOneUse(UCataclysmStrikeSkill::StaticClass(),
		TEXT("Radius=3; Angle=360"), SpellTags, BothEnds4, bUsed);
	TestTrue(TEXT("the strike ran under the start-and-end row"), bUsed);
	TestEqual(TEXT("and leaves no zone"), StruckUnderTheOther.Num(), 0);
	return true;
}

// A ZONE FOLLOWS THE CHARACTER WHO LEFT IT. Ruled 2026-10-06: "Your persistent AOE zones follow you as you move at
// 50% of your movement speed". Issue #1833.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAFollowingZoneTest,
	"Cataclysm.StatExemption.AFollowingZoneWalksToItsOwnerAtAShareOfTheirSpeedAndStopsThere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAFollowingZoneTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// THE OWNER IS A CREATURE, because only a character has a walking speed to read. It walks 400 cm a second.
	ACataclysmEnemyCharacter* Owner =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a creature to own the zones"), Owner)
		|| !TestNotNull(TEXT("set-up: it has a movement component"), Owner->GetCharacterMovement()))
	{
		return false;
	}
	Owner->GetCharacterMovement()->MaxWalkSpeed = 400.0f;
	TestEqual(TEXT("set-up: the speed a zone reads for it is that figure"), ACataclysmGroundZone::WalkSpeedOf(Owner), 400.0f, 0.001f);

	ACataclysmGroundZone* Zone = ACataclysmGroundZone::Spawn(Owner, FVector::ZeroVector, 200.0f, 10.0f, 1.0f);
	ACataclysmGroundZone* Staying = ACataclysmGroundZone::Spawn(Owner, FVector::ZeroVector, 200.0f, 10.0f, 1.0f);
	ACataclysmGroundZone* Lane = ACataclysmGroundZone::SpawnAlong(
		Owner, FVector::ZeroVector, FVector(0.0f, 500.0f, 0.0f), 100.0f, 10.0f, 1.0f);
	if (!TestNotNull(TEXT("set-up: a zone"), Zone) || !TestNotNull(TEXT("set-up: a second zone"), Staying)
		|| !TestNotNull(TEXT("set-up: a lane"), Lane))
	{
		return false;
	}
	Zone->FollowItsOwnerAt(50.0f);
	Lane->FollowItsOwnerAt(50.0f);
	const FVector LaneShape = Lane->FarEnd - Lane->GetActorLocation();
	const FVector ZoneBegan = Zone->GetActorLocation();

	// WITH ITS OWNER STANDING ON IT, IT HAS NOWHERE TO GO.
	Zone->FollowStep(1.0f);
	TestEqual(TEXT("a following zone under its owner does not move"), Zone->TravelledCm, 0.0f, 0.01f);

	// THE OWNER GOES 10 METRES AWAY. One second at half of 400 is 2 metres toward them.
	Owner->SetActorLocation(FVector(1000.0f, 0.0f, Owner->GetActorLocation().Z));
	Zone->FollowStep(1.0f);
	Staying->FollowStep(1.0f);
	Lane->FollowStep(1.0f);
	TestEqual(TEXT("after one second the zone has moved 2 metres"), Zone->TravelledCm, 200.0f, 0.5f);
	TestEqual(TEXT("toward its owner"), static_cast<float>(Zone->GetActorLocation().X - ZoneBegan.X), 200.0f, 0.5f);
	TestEqual(TEXT("control: a zone that was not told to follow has not moved"), Staying->TravelledCm, 0.0f, 0.01f);
	TestEqual(TEXT("the lane's near end has moved 2 metres too"), Lane->TravelledCm, 200.0f, 0.5f);
	TestTrue(TEXT("and the lane has kept its shape"), (Lane->FarEnd - Lane->GetActorLocation()).Equals(LaneShape, 0.5));

	// AND IT STOPS ON REACHING THEM: ten more seconds would carry it 20 metres, and it has 8 to go.
	Zone->FollowStep(10.0f);
	TestEqual(TEXT("it stops where its owner stands"), static_cast<float>(Zone->GetActorLocation().X), 1000.0f, 0.5f);
	TestEqual(TEXT("having moved 10 metres in all and no further"), Zone->TravelledCm, 1000.0f, 0.5f);

	// AN OWNER THAT IS NOT A CHARACTER HAS NO SPEED, so its zone stays.
	FScopedSwinger Plain(World, FVector(0.0f, -3000.0f, 0.0f));
	ACataclysmGroundZone* OfAPlainActor =
		ACataclysmGroundZone::Spawn(Plain.Actor, FVector(500.0f, -3000.0f, 0.0f), 200.0f, 10.0f, 1.0f);
	if (TestNotNull(TEXT("set-up: a zone owned by an actor that is no character"), OfAPlainActor))
	{
		OfAPlainActor->FollowItsOwnerAt(50.0f);
		OfAPlainActor->FollowStep(1.0f);
		TestEqual(TEXT("the speed read for an owner that is no character is nought"),
				  ACataclysmGroundZone::WalkSpeedOf(Plain.Actor), 0.0f, 0.001f);
		TestEqual(TEXT("so its zone has not moved"), OfAPlainActor->TravelledCm, 0.0f, 0.01f);
	}
	return true;
}

// A PLAYER READS CRIPPLE AS A CREATURE DOES. Issue #2273. Until that issue only `ACataclysmEnemyCharacter` read it: a
// player who carried Cripple walked at full speed and swung at full rate. THIS IS THE REPRODUCTION, and it fails on
// the code before the fix at "walks at four fifths".

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAPlayerReadsCrippleTest,
	"Cataclysm.StatExemption.APlayerWhoCarriesCrippleWalksSwingsAndThrowsSlowerAsACreatureDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAPlayerReadsCrippleTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
	const FCataclysmAilmentKind* CrippleKind = UCataclysmAilments::KindNamed(TEXT("Cripple"));
	FScopedSwinger Source(World, FVector(0.0f, 9000.0f, 0.0f));
	ACataclysmPlayerCharacter* Player = SpawnPotionHolder(World);
	UCataclysmAbilitySystemComponent* System =
		Player ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player)) : nullptr;
	if (!TestTrue(TEXT("set-up: the tag, the ailment, a player and its ability system"),
				  Cripple.IsValid() && CrippleKind && Player && System && Player->GetCharacterMovement()))
	{
		return false;
	}
	const auto Walk = [Player]() { return Player->GetCharacterMovement()->MaxWalkSpeed; };
	const auto TakeCrippleOff = [System, &Cripple]()
	{
		System->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(Cripple));
	};

	// A THROWN SKILL WHOSE INTERVAL FOLLOWS ATTACK SPEED, to read the seconds between its throws.
	const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
		UCataclysmProjectileSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/1, Player);
	FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
	UCataclysmProjectileSkill* Thrown = Spec ? Cast<UCataclysmProjectileSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a thrown skill on the player"), Thrown))
	{
		return false;
	}
	Thrown->Params = UCataclysmSkillShapes::ParseParams(
		TEXT("Range=10; Radius=1; Speed=0; Interval=0.5; ScalesWithAttackSpeed=1"));

	// AN ATTACK SPEED OF 1 A SECOND, WHICH A WORN WEAPON WOULD SUPPLY. The attribute starts at nought and this player
	// wears none, so without this its seconds between swings is nought and nothing below can be read. The first run
	// of this test, on 2026-10-07, stopped here for that reason.
	System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 1.0f);

	const float WalkBefore = Walk();
	const float SwingBefore = UCataclysmBasicAttack::SecondsBetweenSwingsFor(System);
	const float ThrowBefore = Thrown->SecondsBetweenThrows();
	const bool bWalks = TestTrue(TEXT("set-up: the player walks at some speed"), WalkBefore > 0.0f);
	const bool bSwings = TestTrue(TEXT("set-up: the player swings at some rate"), SwingBefore > 0.0f);
	const bool bThrows = TestTrue(TEXT("set-up: the player throws at some rate"), ThrowBefore > 0.0f);
	if (!bWalks || !bSwings || !bThrows)
	{
		return false;
	}
	TestEqual(TEXT("control: with no Cripple the share kept is the whole"),
			  UCataclysmSkillEffects::CrippleMultiplierOn(Player), 1.0f, 0.0001f);

	// CRIPPLE STATING 20. Gaining the tag is heard, and the walking speed is four fifths at once.
	UCataclysmSkillEffects::ApplyTagForDuration(Source.Actor, Player, Cripple, 4.0f, 20.0f);
	if (!TestTrue(TEXT("set-up: the player carries Cripple"), System->HasMatchingGameplayTag(Cripple)))
	{
		return false;
	}
	TestEqual(TEXT("a player carrying a Cripple of 20 walks at four fifths of their speed"), Walk(), WalkBefore * 0.8f, 0.5f);
	TestEqual(TEXT("and waits a quarter longer between swings"),
			  UCataclysmBasicAttack::SecondsBetweenSwingsFor(System), SwingBefore / 0.8f, 0.001f);
	TestEqual(TEXT("and a quarter longer between throws"), Thrown->SecondsBetweenThrows(), ThrowBefore / 0.8f, 0.001f);

	// LOSING THE TAG IS HEARD TOO.
	TakeCrippleOff();
	TestEqual(TEXT("with the Cripple gone the player walks at their full speed again"), Walk(), WalkBefore, 0.5f);
	TestEqual(TEXT("and swings at their full rate"), UCataclysmBasicAttack::SecondsBetweenSwingsFor(System), SwingBefore, 0.001f);

	// AT THE ROW'S OWN FIGURE, 30, which is what the ailment lays at its ordinary size.
	UCataclysmAilments::Apply(Source.Actor, Player, *CrippleKind, /*Magnitude=*/1.0f);
	if (TestTrue(TEXT("set-up: the player carries the ailment's Cripple"), System->HasMatchingGameplayTag(Cripple)))
	{
		TestEqual(TEXT("a player carrying the row's Cripple walks at seven tenths"), Walk(), WalkBefore * 0.7f, 0.5f);
		TestEqual(TEXT("and swings at seven tenths of the rate"),
				  UCataclysmBasicAttack::SecondsBetweenSwingsFor(System), SwingBefore / 0.7f, 0.001f);
		TestEqual(TEXT("and throws at seven tenths of the rate"), Thrown->SecondsBetweenThrows(), ThrowBefore / 0.7f, 0.001f);
	}
	TakeCrippleOff();

	// A CREATURE'S FIGURE IS WHAT IT WAS: four fifths under a Cripple of 20, read through the same function.
	ACataclysmEnemyCharacter* Creature =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector(3000.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("set-up: a creature"), Creature))
	{
		Creature->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Creature->SetHealth(1000.0f);
		TestEqual(TEXT("control: a creature with no Cripple keeps the whole"), Creature->CrippleMultiplier(), 1.0f, 0.0001f);
		UCataclysmSkillEffects::ApplyTagForDuration(Source.Actor, Creature, Cripple, 4.0f, 20.0f);
		TestEqual(TEXT("a creature carrying a Cripple of 20 keeps four fifths, as before"), Creature->CrippleMultiplier(), 0.8f, 0.0001f);
		TestEqual(TEXT("and the shared function answers the same for it"),
				  UCataclysmSkillEffects::CrippleMultiplierOn(Creature), Creature->CrippleMultiplier(), 0.0001f);
	}

	// A PLAYER WHOSE MOVEMENT SPEED NOTHING MAY LOWER IS NOT SLOWED ON FOOT BY CRIPPLE, AND STILL SWINGS SLOWER. The
	// flag is the Ravager's (`movement_speed_reduction_suppressed`). Ruled 2026-10-06.
	// THE FIRST PLAYER IS MOVED AWAY FIRST: the helper spawns every player at the origin, and two characters are not
	// spawned on one spot.
	Player->SetActorLocation(FVector(-6000.0f, 0.0f, Player->GetActorLocation().Z));
	ACataclysmPlayerCharacter* Unslowed = SpawnPotionHolder(World);
	UCataclysmAbilitySystemComponent* UnslowedSystem =
		Unslowed ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Unslowed)) : nullptr;
	if (TestTrue(TEXT("set-up: a second player"), Unslowed && UnslowedSystem && Unslowed->GetCharacterMovement()))
	{
		GrantFlat(Unslowed, ACataclysmPlayerCharacter::MovementSpeedReductionSuppressedStat, 1.0f);
		UnslowedSystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 1.0f);
		const float FullWalk = Unslowed->GetCharacterMovement()->MaxWalkSpeed;
		const float FullSwing = UCataclysmBasicAttack::SecondsBetweenSwingsFor(UnslowedSystem);
		UCataclysmSkillEffects::ApplyTagForDuration(Source.Actor, Unslowed, Cripple, 4.0f, 20.0f);
		TestTrue(TEXT("set-up: the second player carries Cripple"), UnslowedSystem->HasMatchingGameplayTag(Cripple));
		TestEqual(TEXT("a player whose movement speed nothing may lower walks at full speed under Cripple"),
				  Unslowed->GetCharacterMovement()->MaxWalkSpeed, FullWalk, 0.5f);
		TestEqual(TEXT("and still waits a quarter longer between swings"),
				  UCataclysmBasicAttack::SecondsBetweenSwingsFor(UnslowedSystem), FullSwing / 0.8f, 0.001f);
	}
	return true;
}

// A ROW LAYS A STATUS ON ITS OWN WEARER. Ruled 2026-10-06, for five drawbacks: "Taking a hit has a 15%-25% chance to
// trigger a random negative status effect on you", "Critical strikes have a 20%-35% chance to trigger a random debuff
// on you", "Every 15 seconds a random debuff is applied to you", "After using a charge skill you are briefly stunned
// for 0.5-1 second" and "When you apply a DOT, 1-4 stacks are applied to you". Issue #1833.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStatusOnTheWearerTest,
	"Cataclysm.StatExemption.ARowLaysAStatusOnItsOwnWearer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStatusOnTheWearerTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// WHICH DEBUFF THE RANDOM PICK GIVES IS PINNED BY ITS PLACE IN THE POOL: Madness, Cripple, Weaken, Shred, Stun.
	IConsoleVariable* Pick = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.RandomDebuffPick"));
	if (!TestNotNull(TEXT("set-up: the pin for the random pick"), Pick))
	{
		return false;
	}
	const int32 PickWas = Pick->GetInt();
	ON_SCOPE_EXIT { Pick->Set(PickWas, ECVF_SetByConsole); };

	const auto Row = [](const TCHAR* Event, ECataclysmApplyStatus Kind, const TCHAR* Status, float Value)
	{
		FCataclysmPoolAction Action;
		Action.Event = FName(Event);
		Action.ApplyStatus = Kind;
		Action.bStatusOnTheWearer = true;
		Action.StatusName = Status;
		Action.Percent = Value;
		Action.TriggerKey = FName(TEXT("a status on the wearer"));
		return Action;
	};
	const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();

	// A HIT TAKEN, A CHANCE OF 20. With the roll pinned under it the wearer carries the debuff picked; with the
	// roll pinned over it, nothing. No other character is named by the event, and none is needed.
	{
		FScopedSwinger Wearer(World, FVector::ZeroVector);
		Wearer.AbilitySystem->SetPoolActions({Row(TEXT("hit_taken"), ECataclysmApplyStatus::Chance, TEXT("Random Debuff"), 20.0f)});
		Pick->Set(1, ECVF_SetByConsole);
		{
			const FPinnedRoll Misses(TEXT("Cataclysm.StatusRoll"), 99.0f);
			Wearer.AbilitySystem->ActOnEvent(FName(TEXT("hit_taken")), nullptr, 0.0f, /*bLanded=*/true);
			TestFalse(TEXT("control: with the roll over the chance, a hit taken lays nothing on the wearer"),
					  Wearer.AbilitySystem->HasMatchingGameplayTag(Cripple));
		}
		{
			const FPinnedRoll Comes(TEXT("Cataclysm.StatusRoll"), 0.0f);
			Wearer.AbilitySystem->ActOnEvent(FName(TEXT("hit_taken")), nullptr, 0.0f, /*bLanded=*/true);
			TestTrue(TEXT("with the roll under the chance, a hit taken lays the debuff picked on the wearer"),
					 Wearer.AbilitySystem->HasMatchingGameplayTag(Cripple));
		}
	}

	// THE PICK THAT IS A STUN LANDS WITH NO BLOW AT ALL, which is the rule of a tenth not being asked: the event
	// carries no damage, and a stun from a blow that dealt none is refused.
	{
		FScopedSwinger Wearer(World, FVector(0.0f, 3000.0f, 0.0f));
		Wearer.AbilitySystem->SetPoolActions({Row(TEXT("hit_taken"), ECataclysmApplyStatus::Chance, TEXT("Random Debuff"), 100.0f)});
		Pick->Set(4, ECVF_SetByConsole);
		Wearer.AbilitySystem->ActOnEvent(FName(TEXT("hit_taken")), nullptr, 0.0f, /*bLanded=*/true);
		TestTrue(TEXT("a random debuff that is a stun stuns the wearer though no blow dealt anything"),
				 UCataclysmSkillEffects::IsStunned(Wearer.Actor));
	}

	// AFTER A CHARGE SKILL, A STUN FOR THE ROW'S SECONDS. The row waits on the skill ending and asks for the charge
	// keyword. A charge stuns its user once it has ended; a blink, which does not carry the keyword, does not.
	const auto UseAMove = [World, &Row](const FVector& At, const TCHAR* ParamsCell, const TCHAR* TagsCell, bool& bOutUsed) -> bool
	{
		FScopedSwinger Wearer(World, At);
		FCataclysmPoolAction Stun = Row(TEXT("skill_end"), ECataclysmApplyStatus::Seconds, TEXT("Stun"), 0.75f);
		Stun.RequiredTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Keyword.Charge"));
		Wearer.AbilitySystem->SetPoolActions({Stun});
		const FGameplayAbilitySpecHandle Handle = Wearer.AbilitySystem->GiveAbilityInSlot(
			UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Movement, /*Level=*/100, Wearer.Actor);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Wearer.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSkillTemplate* Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Skill)
		{
			bOutUsed = false;
			return false;
		}
		Skill->SkillName = TEXT("A move that may stun its user");
		Skill->Params = UCataclysmSkillShapes::ParseParams(ParamsCell);
		Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TagsCell);
		bOutUsed = Wearer.AbilitySystem->TryActivateAbility(Handle);
		return UCataclysmSkillEffects::IsStunned(Wearer.Actor);
	};
	bool bCharged = false;
	bool bBlinked = false;
	const bool bStunnedAfterACharge = UseAMove(FVector(0.0f, 6000.0f, 0.0f), TEXT("Mode=Charge; Range=8; Radius=1.5"),
		TEXT("Item.Weapon.Sword, Element.Demonic, Keyword.Charge, Slot.Movement"), bCharged);
	const bool bStunnedAfterABlink = UseAMove(FVector(0.0f, 9000.0f, 0.0f), TEXT("Mode=Blink; Range=8; Radius=3.5"),
		TEXT("Item.Weapon.Wand, Element.Demonic, Slot.Movement"), bBlinked);
	if (TestTrue(TEXT("set-up: the charge and the blink both ran"), bCharged && bBlinked))
	{
		TestTrue(TEXT("a wearer is stunned once their charge skill has ended"), bStunnedAfterACharge);
		TestFalse(TEXT("control: and not after a skill that does not carry the charge keyword"), bStunnedAfterABlink);
	}

	// WHEN THE WEARER APPLIES A DAMAGE OVER TIME TO ANOTHER, THE SAME IS LAID ON THE WEARER ONCE, AT THE ROW'S MULTIPLE
	// OF ITS ORDINARY SIZE. No ailment stacks, so the row's "1-4 stacks" is a size. A wearer whose row rolled 4 takes
	// four times the damage a second from the bleed laid on them that a wearer whose row rolled 1 takes: the two
	// are compared, so a size that is ignored fails here.
	{
		const FCataclysmAilmentKind* Bleed = UCataclysmAilments::KindNamed(TEXT("Bleed"));
		const FGameplayTag BleedTag = UCataclysmDebuffs::BleedTag();
		const auto BleedLaidOnAWearerWhoseRowRolled = [&](float Rolled, const FVector& At, bool& bOutEnemyBleeds) -> float
		{
			FScopedSwinger Wearer(World, At);
			FScopedSwinger Enemy(World, At + FVector(200.0f, 0.0f, 0.0f));
			Wearer.AbilitySystem->SetPoolActions({Row(TEXT("dot_applied"), ECataclysmApplyStatus::Sized, TEXT("Applied DoT"), Rolled)});
			UCataclysmAilments::Apply(Wearer.Actor, Enemy.Actor, *Bleed, /*Magnitude=*/1.0f);
			bOutEnemyBleeds = Enemy.AbilitySystem->HasMatchingGameplayTag(BleedTag);
			return UCataclysmSkillEffects::StatedStrengthOn(Wearer.Actor, BleedTag);
		};
		if (TestNotNull(TEXT("set-up: the bleed"), Bleed))
		{
			FScopedSwinger Plain(World, FVector(0.0f, 21000.0f, 0.0f));
			TestTrue(TEXT("control: a character nothing was laid on states no bleed"),
					 UCataclysmSkillEffects::StatedStrengthOn(Plain.Actor, BleedTag) < 0.0f);
			bool bOneBled = false;
			bool bFourBled = false;
			const float AtOne = BleedLaidOnAWearerWhoseRowRolled(1.0f, FVector(0.0f, 12000.0f, 0.0f), bOneBled);
			const float AtFour = BleedLaidOnAWearerWhoseRowRolled(4.0f, FVector(0.0f, 15000.0f, 0.0f), bFourBled);
			TestTrue(TEXT("set-up: each wearer's enemy bleeds"), bOneBled && bFourBled);
			if (TestTrue(TEXT("a wearer whose row rolled 1 carries a bleed of their own, having applied one to another"), AtOne > 0.0f))
			{
				TestEqual(TEXT("and a wearer whose row rolled 4 carries one four times as large"), AtFour, AtOne * 4.0f, AtOne * 0.001f);
			}
		}
	}

	// AND A CLEANSE REMOVES WHAT THE ROW LAID, since the cleanse keeps only converted damage. Ruled 2026-10-06.
	{
		FScopedSwinger Wearer(World, FVector(0.0f, 18000.0f, 0.0f));
		Wearer.AbilitySystem->SetPoolActions({Row(TEXT("hit_taken"), ECataclysmApplyStatus::Chance, TEXT("Random Debuff"), 100.0f)});
		Pick->Set(1, ECVF_SetByConsole);
		Wearer.AbilitySystem->ActOnEvent(FName(TEXT("hit_taken")), nullptr, 0.0f, /*bLanded=*/true);
		if (TestTrue(TEXT("set-up: the wearer carries the debuff their own row laid"), Wearer.AbilitySystem->HasMatchingGameplayTag(Cripple)))
		{
			UCataclysmDebuffs::Cleanse(Wearer.Actor);
			TestFalse(TEXT("a cleanse takes a debuff the wearer's own row laid off the wearer"),
					  Wearer.AbilitySystem->HasMatchingGameplayTag(Cripple));
		}
	}
	return true;
}

// A ROW DRAWS ONE OF ITS WEARER'S RESISTANCES AND HOLDS IT AT NOUGHT UNTIL IT FIRES AGAIN. Ruled 2026-10-12 under the
// owner's delegation, for the drawback of the set Shard of Anarchy: "Every 5 seconds, one of your resistances is
// reduced to 0 until this triggers again". The row is `apply_status_to_self` on the timed event with the status
// `UCataclysmAbilitySystemComponent::RandomResistanceAtNoughtStatus`; it is built by hand here, as the item would
// build it, because no such row is authored yet.

namespace CataclysmStatExemptionTest
{
	/**
	 * A timed row that lays this status on its wearer at a chance of 100, as the item would build it from a row of
	 * `apply_status_to_self` on `every_seconds`, at this period.
	 */
	FCataclysmPoolAction TimedStatusOnTheWearerRow(const TCHAR* Status, float EverySeconds)
	{
		FCataclysmPoolAction Action;
		Action.Event = FName(UCataclysmAbilitySystemComponent::TimedEvent);
		Action.EverySeconds = EverySeconds;
		Action.ApplyStatus = ECataclysmApplyStatus::Chance;
		Action.bStatusOnTheWearer = true;
		Action.StatusName = Status;
		Action.Percent = 100.0f;
		Action.TriggerKey = FName(*FString::Printf(TEXT("a timed status on the wearer:%s"), Status));
		return Action;
	}

	/** The timed row that holds a resistance at nought, at this period. */
	FCataclysmPoolAction ResistanceAtNoughtRow(float EverySeconds)
	{
		return TimedStatusOnTheWearerRow(UCataclysmAbilitySystemComponent::RandomResistanceAtNoughtStatus, EverySeconds);
	}

	/** What a blow of 100 of this damage type takes from this character's health, with every roll pinned to miss. */
	float TypedBlowOn(const UAbilitySystemComponent* Defender, FName DamageType)
	{
		FCataclysmIncomingHit Blow;
		Blow.Damage = 100.0f;
		Blow.DamageType = DamageType;
		return UCataclysmDamageCalculation::Resolve(Blow, Defender, /*Tier=*/1,
			/*EvasionRoll=*/100.0f, /*BlockRoll=*/100.0f, /*CritRoll=*/100.0f).DealtToHealth;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmResistanceHeldAtNoughtTest,
	"Cataclysm.StatExemption.ARowDrawsOneOfItsWearersResistancesAndHoldsItAtNoughtUntilItFiresAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmResistanceHeldAtNoughtTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	IConsoleVariable* Pick = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.RandomResistancePick"));
	if (!TestNotNull(TEXT("set-up: the pin for the draw"), Pick))
	{
		return false;
	}
	const int32 PickWas = Pick->GetInt();
	ON_SCOPE_EXIT { Pick->Set(PickWas, ECVF_SetByConsole); };

	// THE EIGHT, COUNTED IN THE CODE AND NOT ASSUMED: the draw is over the damage type names, and each must have a
	// per-type resistance attribute of its own.
	const TArray<FName>& Types = UCataclysmItemModifiers::DamageTypeNames();
	if (!TestEqual(TEXT("set-up: a player has eight per-type resistances"), Types.Num(), 8))
	{
		return false;
	}
	const TCHAR* const ExpectedOrder[] = {TEXT("War"), TEXT("Demonic"), TEXT("Death"), TEXT("Pestilence"),
										  TEXT("Famine"), TEXT("Celestial"), TEXT("Chaos"), TEXT("Void")};
	for (int32 Index = 0; Index < 8; ++Index)
	{
		TestEqual(*FString::Printf(TEXT("set-up: place %d of the draw"), Index), Types[Index].ToString(),
				  FString(ExpectedOrder[Index]));
	}

	// EACH RESISTANCE IS GIVEN A FIGURE OF ITS OWN, SO NO READING CAN BE ANOTHER'S: 10, 20, 30, 40, then FAMINE AT -15,
	// then 60, 70, 80. The twin beside it holds the same eight and wears no row; it is the control for every blow.
	const int32 NegativePlace = 4;
	const auto FigureAt = [NegativePlace](int32 Index) { return Index == NegativePlace ? -15.0f : 10.0f * (Index + 1); };
	FScopedSwinger Wearer(World, FVector::ZeroVector);
	FScopedSwinger Twin(World, FVector(3 * M, 0.0f, 0.0f));
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const FGameplayAttribute Slot = UCataclysmDamageCalculation::ResistanceAttributeFor(Types[Index]);
		if (!TestTrue(*FString::Printf(TEXT("set-up: %s has a resistance attribute the wearer holds"), *Types[Index].ToString()),
					  Slot.IsValid() && Wearer.AbilitySystem->HasAttributeSetForAttribute(Slot)))
		{
			return false;
		}
		Wearer.Set(Slot, FigureAt(Index));
		Twin.Set(Slot, FigureAt(Index));
	}
	UCataclysmAbilitySystemComponent* ASC = Wearer.AbilitySystem;
	const auto Reads = [ASC](FName Type) { return UCataclysmDamageCalculation::TypedResistanceOf(ASC, Type); };

	// THE CONTROL, READ FIRST: wearing the row and before it has fired, nothing is held, every resistance reads its own
	// figure, and a blow of each type takes from the wearer exactly what it takes from the twin.
	ASC->SetPoolActions({ResistanceAtNoughtRow(5.0f)});
	TestTrue(TEXT("control: before the row has fired nothing is held"), ASC->ResistanceHeldAtNought().IsNone());
	TArray<float> BlowBefore;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		TestEqual(*FString::Printf(TEXT("control: %s reads its own figure"), *Types[Index].ToString()),
				  Reads(Types[Index]), FigureAt(Index), 0.001f);
		BlowBefore.Add(TypedBlowOn(ASC, Types[Index]));
		TestEqual(*FString::Printf(TEXT("control: a %s blow takes the same from the wearer and the twin"), *Types[Index].ToString()),
				  BlowBefore[Index], TypedBlowOn(Twin.AbilitySystem, Types[Index]), 0.001f);
	}
	if (!TestTrue(*FString::Printf(TEXT("control: a War blow against 10 takes less than a Famine blow against -15: %.2f and %.2f"),
								   BlowBefore[0], BlowBefore[NegativePlace]),
				  BlowBefore[0] > 0.0f && BlowBefore[0] < BlowBefore[NegativePlace]))
	{
		return false;
	}

	// THE CLOCK IS THE WORLD'S, MOVED A SECOND AT A TIME WITH A BLOW DEALT EACH SECOND TO STAY IN COMBAT, as the timed
	// cleanse's test moves it (`Cataclysm.Cleanse.ATimedCleanseActionFiresEveryFiveSecondsOfAFight`). The step is
	// called by hand because a bare actor has no regeneration step to call it.
	//
	// EVERY STEP IS HALF A SECOND PAST A WHOLE SECOND OF THE COMBAT, so no step sits on the edge of a period: the
	// combat begins, the clock moves half a second, and the whole seconds are counted from there. "Until 5" is then
	// five and a half seconds into the combat, which is the first step at or past the row's fifth second.
	float Began = 0.0f;
	const auto BeginAFight = [&]()
	{
		ASC->NoteHitDealt();
		World->TimeSeconds += 0.5f;
		Began = World->TimeSeconds;
	};
	const auto FightUntil = [&](float Seconds)
	{
		while (World->TimeSeconds < Began + Seconds - 0.001f)
		{
			World->TimeSeconds += 1.0f;
			ASC->NoteHitDealt();
			ASC->StepTimedGrants();
		}
	};
	BeginAFight();

	// OUT OF A PERIOD, NOTHING: four seconds into the fight the row has not fired.
	Pick->Set(0, ECVF_SetByConsole);
	FightUntil(4.0f);
	TestTrue(TEXT("four seconds into a fight nothing is held"), ASC->ResistanceHeldAtNought().IsNone());

	// EACH OF THE EIGHT CAN BE DRAWN. One firing for each, five seconds apart, the draw pinned to each place in turn.
	// The one drawn reads nought, or its own figure when that is under nought; the other seven read their own
	// figures, the one drawn at the firing before among them, which is the release.
	for (int32 Drawn = 0; Drawn < 8; ++Drawn)
	{
		Pick->Set(Drawn, ECVF_SetByConsole);
		FightUntil(5.0f * (Drawn + 1));
		TestTrue(*FString::Printf(TEXT("firing %d, pinned to %s: that resistance is the one held"), Drawn + 1, *Types[Drawn].ToString()),
				 ASC->ResistanceHeldAtNought() == Types[Drawn]);
		for (int32 Index = 0; Index < 8; ++Index)
		{
			const float Expected = Index == Drawn ? FMath::Min(FigureAt(Index), 0.0f) : FigureAt(Index);
			TestEqual(*FString::Printf(TEXT("with %s held, %s reads %.0f"), *Types[Drawn].ToString(), *Types[Index].ToString(), Expected),
					  Reads(Types[Index]), Expected, 0.001f);
		}
		// THE ATTRIBUTE IS NOT WRITTEN: the figure the gear gave is still there for when the hold moves on.
		TestEqual(*FString::Printf(TEXT("with %s held, its attribute still holds its own figure"), *Types[Drawn].ToString()),
				  Wearer.Get(UCataclysmDamageCalculation::ResistanceAttributeFor(Types[Drawn])), FigureAt(Drawn), 0.001f);
	}

	// A PLAIN DRAW: the same resistance drawn at two firings running is held through both.
	Pick->Set(7, ECVF_SetByConsole);
	FightUntil(45.0f);
	TestTrue(TEXT("the resistance drawn twice running is still the one held"), ASC->ResistanceHeldAtNought() == Types[7]);
	TestEqual(TEXT("and still reads nought"), Reads(Types[7]), 0.0f, 0.001f);

	// A BLOW OF THE TYPE DRAWN IS RESISTED AS AT NOUGHT. War is drawn; the twin's War resistance is written to nought
	// on its attribute, and a War blow then takes the same from both. It takes more from the wearer than it did
	// before the row fired, and a blow of another type takes what it took before.
	Pick->Set(0, ECVF_SetByConsole);
	FightUntil(50.0f);
	if (TestTrue(TEXT("set-up: War is the one held"), ASC->ResistanceHeldAtNought() == Types[0]))
	{
		Twin.Set(UCataclysmDamageCalculation::ResistanceAttributeFor(Types[0]), 0.0f);
		const float WarOnWearer = TypedBlowOn(ASC, Types[0]);
		TestEqual(TEXT("a War blow takes from the wearer what it takes from a character whose War resistance is nought"),
				  WarOnWearer, TypedBlowOn(Twin.AbilitySystem, Types[0]), 0.001f);
		TestTrue(*FString::Printf(TEXT("and more than before the row fired: %.2f against %.2f"), WarOnWearer, BlowBefore[0]),
				 WarOnWearer > BlowBefore[0] + 0.5f);
		TestEqual(TEXT("and a Demonic blow takes what it took before"), TypedBlowOn(ASC, Types[1]), BlowBefore[1], 0.001f);
	}

	// A NEGATIVE ONE DRAWN STAYS NEGATIVE: a Famine blow takes what it took before the row fired, and not less.
	Pick->Set(NegativePlace, ECVF_SetByConsole);
	FightUntil(55.0f);
	if (TestTrue(TEXT("set-up: Famine is the one held"), ASC->ResistanceHeldAtNought() == Types[NegativePlace]))
	{
		TestEqual(TEXT("a negative resistance that is drawn still reads -15"), Reads(Types[NegativePlace]), -15.0f, 0.001f);
		TestEqual(TEXT("and a Famine blow takes what it took before the row fired"),
				  TypedBlowOn(ASC, Types[NegativePlace]), BlowBefore[NegativePlace], 0.001f);
	}

	// LEAVING COMBAT RELEASES NOTHING, AND ANOTHER PERIOD WORKS. Death is drawn; then ten seconds pass with no blow,
	// which ends the combat and starts every timed count again. The resistance is still held: it is held "until
	// this triggers again", and out of combat the row does not fire. Then the same row at 12 seconds, in a new
	// combat: nothing new 11 seconds in, the pinned draw at 12, and the old one let go.
	Pick->Set(2, ECVF_SetByConsole);
	FightUntil(60.0f);
	if (TestTrue(TEXT("set-up: Death is the one held"), ASC->ResistanceHeldAtNought() == Types[2]))
	{
		World->TimeSeconds += 10.0f;
		ASC->StepTimedGrants();
		if (TestTrue(TEXT("set-up: ten seconds with no blow end the combat"), ASC->SecondsInCombat() < 0.0f))
		{
			TestTrue(TEXT("out of combat the resistance is still held"), ASC->ResistanceHeldAtNought() == Types[2]);
			TestEqual(TEXT("and still reads nought"), Reads(Types[2]), 0.0f, 0.001f);
		}

		ASC->SetPoolActions({ResistanceAtNoughtRow(12.0f)});
		TestTrue(TEXT("a row of the same status put on in its place keeps what was held"), ASC->ResistanceHeldAtNought() == Types[2]);
		Pick->Set(5, ECVF_SetByConsole);
		BeginAFight();
		FightUntil(11.0f);
		TestTrue(TEXT("eleven seconds into the new fight the row of twelve has not fired"), ASC->ResistanceHeldAtNought() == Types[2]);
		FightUntil(12.0f);
		TestTrue(TEXT("twelve seconds in it has, and holds the new draw"), ASC->ResistanceHeldAtNought() == Types[5]);
		TestEqual(TEXT("and lets the old one go"), Reads(Types[2]), FigureAt(2), 0.001f);
	}

	// THE GEAR COMING OFF RELEASES IT: with no action of that status among the wearer's actions nothing is held.
	ASC->SetPoolActions(TArray<FCataclysmPoolAction>());
	TestTrue(TEXT("with the row gone nothing is held"), ASC->ResistanceHeldAtNought().IsNone());
	TestEqual(TEXT("and the resistance reads its own figure again"), Reads(Types[5]), FigureAt(5), 0.001f);

	// A DEATH RELEASES IT. Drawn by hand, which is what a firing does.
	ASC->SetPoolActions({ResistanceAtNoughtRow(5.0f)});
	Pick->Set(6, ECVF_SetByConsole);
	if (TestTrue(TEXT("set-up: a draw holds one"), ASC->HoldARandomResistanceAtNought())
		&& TestTrue(TEXT("set-up: Chaos is the one held"), ASC->ResistanceHeldAtNought() == Types[6]))
	{
		ASC->ClearWhatDeathEnds();
		TestTrue(TEXT("a character that stands back up holds none"), ASC->ResistanceHeldAtNought().IsNone());
	}

	// AN ENEMY HAS ONE ALL-RESISTANCE FIGURE AND NONE OF THE EIGHT, so the draw finds nothing and holds nothing, and
	// a typed blow takes from it what it took before.
	ACataclysmEnemyCharacter* Creature =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector(0.0f, 30 * M, 0.0f), FRotator::ZeroRotator);
	UCataclysmAbilitySystemComponent* CreatureSystem =
		Creature ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Creature)) : nullptr;
	if (TestNotNull(TEXT("set-up: a creature with an ability system"), CreatureSystem))
	{
		Creature->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Creature->SetHealth(1000.0f);
		const float CreatureBefore = TypedBlowOn(CreatureSystem, Types[0]);
		CreatureSystem->SetPoolActions({ResistanceAtNoughtRow(5.0f)});
		Pick->Set(0, ECVF_SetByConsole);
		TestFalse(TEXT("a creature has none of the eight to draw, so the draw holds nothing"),
				  CreatureSystem->HoldARandomResistanceAtNought());
		TestTrue(TEXT("and nothing is held on it"), CreatureSystem->ResistanceHeldAtNought().IsNone());
		TestEqual(TEXT("and a War blow takes from it what it took before"), TypedBlowOn(CreatureSystem, Types[0]), CreatureBefore, 0.001f);
	}
	return true;
}

// A ROW LAYS A RANDOM BUFF OR DEBUFF ON ITS WEARER. Ruled 2026-10-12 under the owner's delegation, for the two-piece
// bonus of the set Shard of Anarchy: "Shard of Anarchy (2-Piece Bonus): Every 30 seconds, a random buff or debuff is
// applied to you". The row is `apply_status_to_self` on the timed event with the status
// `UCataclysmAbilitySystemComponent::RandomBuffOrDebuffStatus`; it is built by hand here, because no such row is
// authored yet. A drawn debuff is the merged row's draw. A drawn buff is one entry of
// `UCataclysmAbilitySystemComponent::RandomBuffTable`, held for 30 seconds and read by the gear refresh.
//
// EVERY FIGURE ON THE WEARER IS A DIFFERENCE OF TWO READINGS, because a wearer the gear refresh has written holds
// the lines of a class of its own.

namespace CataclysmStatExemptionTest
{
	/**
	 * A swinger that wears equipment, so a gear refresh can be run on it and the ability system can find the
	 * component to run one. Refreshed once as it is made, so the control readings are a refreshed wearer's.
	 *
	 * NO GEAR IS PUT ON IT. A gear refresh therefore writes it no actions, and a row built by hand is written over
	 * by every refresh; the tests below put the row back before each step of the clock for that reason.
	 */
	struct FScopedGearWearer : FScopedSwinger
	{
		FScopedGearWearer(UWorld* World, const FVector& Where)
			: FScopedSwinger(World, Where)
		{
			Equipment = NewObject<UCataclysmEquipmentComponent>(Actor);
			Equipment->RegisterComponent();
			Equipment->RefreshAttributes(AbilitySystem);
		}

		/** The increases the wearer carries on a stat now, as a fraction, with no skill in hand. */
		float Increases(const TCHAR* Stat) const
		{
			return AbilitySystem->IncreasesForStat(FName(Stat), FGameplayTagContainer());
		}

		UCataclysmEquipmentComponent* Equipment = nullptr;
	};

	/** Pins one whole-number console variable at the console's priority until it goes out of scope. */
	struct FPinnedPick
	{
		FPinnedPick(const TCHAR* Name, int32 Value)
			: Variable(IConsoleManager::Get().FindConsoleVariable(Name))
		{
			if (Variable)
			{
				Previous = Variable->GetInt();
				Variable->Set(Value, ECVF_SetByConsole);
			}
		}
		~FPinnedPick()
		{
			if (Variable)
			{
				Variable->Set(Previous, ECVF_SetByConsole);
			}
		}
		void Set(int32 Value)
		{
			if (Variable)
			{
				Variable->Set(Value, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
		int32 Previous = -1;
	};

	/** The place a buff has in the table of buffs a row may draw, by its name, or -1 when it is not in the table. */
	int32 PlaceOfRandomBuff(const TCHAR* Name)
	{
		const TArray<UCataclysmAbilitySystemComponent::FRandomBuff>& Table =
			UCataclysmAbilitySystemComponent::RandomBuffTable();
		for (int32 Index = 0; Index < Table.Num(); ++Index)
		{
			if (FString(Table[Index].Name) == Name)
			{
				return Index;
			}
		}
		return -1;
	}

	/** How many lines the buff of this name lays, or -1 when it is not in the table. */
	int32 LinesOfRandomBuff(const TCHAR* Name)
	{
		const int32 Place = PlaceOfRandomBuff(Name);
		return Place < 0 ? -1 : UCataclysmAbilitySystemComponent::RandomBuffTable()[Place].Lines.Num();
	}

	/** The timed row that lays a random buff or debuff, at this period. */
	FCataclysmPoolAction RandomBuffOrDebuffRow(float EverySeconds)
	{
		return TimedStatusOnTheWearerRow(UCataclysmAbilitySystemComponent::RandomBuffOrDebuffStatus, EverySeconds);
	}

	/**
	 * Draws a buff for the wearer with the draw pinned to the buff of this name, and says whether the wearer then
	 * holds it. The pin lasts for the call.
	 */
	bool DrawsTheBuff(FAutomationTestBase& Test, FScopedGearWearer& Wearer, const TCHAR* Name)
	{
		const int32 Place = PlaceOfRandomBuff(Name);
		if (!Test.TestTrue(*FString::Printf(TEXT("set-up: %s is in the table of buffs"), Name), Place >= 0))
		{
			return false;
		}
		const FPinnedPick Pinned(TEXT("Cataclysm.RandomBuffPick"), Place);
		return Test.TestNotNull(TEXT("set-up: the pin for which buff"), Pinned.Variable)
			&& Test.TestTrue(TEXT("set-up: the draw lays a buff"), Wearer.AbilitySystem->HoldARandomBuff())
			&& Test.TestTrue(*FString::Printf(TEXT("set-up: the buff held is %s"), Name),
							 Wearer.AbilitySystem->HeldRandomBuff() == FName(Name));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRandomBuffHeldTest,
	"Cataclysm.StatExemption.ARandomBuffOrDebuffPinnedToABuffLaysItForThirtySecondsAndTheNextBuffReplacesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRandomBuffHeldTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 Commander = PlaceOfRandomBuff(TEXT("Commander"));
	const int32 Famished = PlaceOfRandomBuff(TEXT("Famished"));
	FPinnedPick BuffOrDebuff(TEXT("Cataclysm.RandomBuffOrDebuffPick"), 0);
	FPinnedPick WhichBuff(TEXT("Cataclysm.RandomBuffPick"), Commander);
	if (!TestTrue(TEXT("set-up: both pins, and both buffs in the table"),
				  BuffOrDebuff.Variable && WhichBuff.Variable && Commander >= 0 && Famished >= 0))
	{
		return false;
	}
	TestEqual(TEXT("a buff is laid for 30 seconds"), UCataclysmAbilitySystemComponent::RandomBuffSeconds, 30.0f, 0.001f);

	FScopedGearWearer Wearer(World, FVector::ZeroVector);
	UCataclysmAbilitySystemComponent* ASC = Wearer.AbilitySystem;
	const FCataclysmPoolAction Row = RandomBuffOrDebuffRow(30.0f);

	// THE CONTROL, READ FIRST: a refreshed wearer with no buff.
	const float MoveBefore = Wearer.Increases(TEXT("movement_speed"));
	const float AttackBefore = Wearer.Increases(TEXT("attack_speed"));
	const float LeechBefore = Wearer.Increases(TEXT("life_leech"));
	TestTrue(TEXT("control: a wearer no row has fired for holds no buff"), ASC->HeldRandomBuff().IsNone());
	TestEqual(TEXT("control: and no lines for the gear refresh to read"), ASC->HeldRandomBuffStatModifiers().Num(), 0);

	// THE CLOCK, AS THE TEST OF THE RESISTANCE HELD AT NOUGHT MOVES IT: a second at a time with a blow dealt each
	// second, every step half a second past a whole second of the fight, and the step called by hand.
	//
	// THE ROW IS PUT BACK BEFORE EVERY STEP WHILE IT IS WORN. Laying a buff runs a gear refresh, a gear refresh
	// writes the wearer's actions from its gear, and this wearer's gear carries no row.
	float Began = 0.0f;
	const auto BeginAFight = [&]()
	{
		ASC->NoteHitDealt();
		World->TimeSeconds += 0.5f;
		Began = World->TimeSeconds;
	};
	const auto FightUntil = [&](float Seconds, bool bWearingTheRow)
	{
		while (World->TimeSeconds < Began + Seconds - 0.001f)
		{
			World->TimeSeconds += 1.0f;
			ASC->NoteHitDealt();
			if (bWearingTheRow)
			{
				ASC->SetPoolActions({Row});
			}
			ASC->StepTimedGrants();
		}
	};
	BeginAFight();

	// THE FIRST 30 SECONDS OF A FIGHT: NOTHING.
	FightUntil(29.0f, /*bWearingTheRow=*/true);
	TestTrue(TEXT("29 seconds into a fight the wearer holds no buff"), ASC->HeldRandomBuff().IsNone());
	TestEqual(TEXT("and its movement speed increases are what they were"), Wearer.Increases(TEXT("movement_speed")), MoveBefore, 0.0001f);

	// AT 30 SECONDS, PINNED TO A BUFF AND TO COMMANDER: its two lines, for 30 seconds.
	FightUntil(30.0f, /*bWearingTheRow=*/true);
	if (!TestTrue(TEXT("30 seconds in, the wearer holds Commander"), ASC->HeldRandomBuff() == FName(TEXT("Commander"))))
	{
		return false;
	}
	TestEqual(TEXT("with 30 seconds left"), ASC->HeldRandomBuffSecondsLeft(), 30.0f, 0.01f);
	TestEqual(TEXT("Commander adds 20 to the wearer's movement speed increases"),
			  Wearer.Increases(TEXT("movement_speed")) - MoveBefore, 0.20f, 0.0001f);
	TestEqual(TEXT("and 20 to its attack speed increases"), Wearer.Increases(TEXT("attack_speed")) - AttackBefore, 0.20f, 0.0001f);
	TestEqual(TEXT("and nothing to its life leech increases"), Wearer.Increases(TEXT("life_leech")), LeechBefore, 0.0001f);

	// FIFTEEN SECONDS LATER IT IS STILL HELD, with fifteen left.
	FightUntil(45.0f, /*bWearingTheRow=*/true);
	TestTrue(TEXT("15 seconds later the wearer still holds Commander"), ASC->HeldRandomBuff() == FName(TEXT("Commander")));
	TestEqual(TEXT("with 15 seconds left"), ASC->HeldRandomBuffSecondsLeft(), 15.0f, 0.01f);

	// THE NEXT FIRING, PINNED TO FAMISHED: the new buff takes the place of the old one.
	WhichBuff.Set(Famished);
	FightUntil(60.0f, /*bWearingTheRow=*/true);
	if (!TestTrue(TEXT("at the next firing the wearer holds Famished"), ASC->HeldRandomBuff() == FName(TEXT("Famished"))))
	{
		return false;
	}
	TestEqual(TEXT("with 30 seconds left"), ASC->HeldRandomBuffSecondsLeft(), 30.0f, 0.01f);
	TestEqual(TEXT("Commander's movement speed line is gone"), Wearer.Increases(TEXT("movement_speed")), MoveBefore, 0.0001f);
	TestEqual(TEXT("and its attack speed line"), Wearer.Increases(TEXT("attack_speed")), AttackBefore, 0.0001f);
	TestEqual(TEXT("Famished adds 5 to the wearer's life leech increases"),
			  Wearer.Increases(TEXT("life_leech")) - LeechBefore, 0.05f, 0.0001f);

	// THE GEAR COMES OFF: the buff already laid stays for the rest of its 30 seconds, and then the step ends it.
	ASC->SetPoolActions(TArray<FCataclysmPoolAction>());
	TestTrue(TEXT("with the row taken off the wearer still holds Famished"), ASC->HeldRandomBuff() == FName(TEXT("Famished")));
	FightUntil(89.0f, /*bWearingTheRow=*/false);
	TestTrue(TEXT("29 seconds after it was laid the wearer still holds Famished"), ASC->HeldRandomBuff() == FName(TEXT("Famished")));
	TestEqual(TEXT("and its line"), Wearer.Increases(TEXT("life_leech")) - LeechBefore, 0.05f, 0.0001f);
	FightUntil(90.0f, /*bWearingTheRow=*/false);
	TestTrue(TEXT("30 seconds after it was laid the wearer holds no buff"), ASC->HeldRandomBuff().IsNone());
	TestEqual(TEXT("and its line is gone from the stat line"), Wearer.Increases(TEXT("life_leech")), LeechBefore, 0.0001f);

	// A DEATH ENDS A HELD BUFF AND WRITES THE STAT LINE WITHOUT IT.
	if (TestTrue(TEXT("set-up: a draw by hand lays a buff"), ASC->HoldARandomBuff())
		&& TestTrue(TEXT("set-up: it is Famished"), ASC->HeldRandomBuff() == FName(TEXT("Famished")))
		&& TestEqual(TEXT("set-up: and its line is on the stat line"), Wearer.Increases(TEXT("life_leech")) - LeechBefore, 0.05f, 0.0001f))
	{
		ASC->ClearWhatDeathEnds();
		TestTrue(TEXT("a character that stands back up holds no buff"), ASC->HeldRandomBuff().IsNone());
		TestEqual(TEXT("and the line is gone from its stat line"), Wearer.Increases(TEXT("life_leech")), LeechBefore, 0.0001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRandomBuffOrDebuffAsDebuffTest,
	"Cataclysm.StatExemption.ARandomBuffOrDebuffPinnedToADebuffLaysWhatTheRandomDebuffRowLaysAndLeavesAHeldBuff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRandomBuffOrDebuffAsDebuffTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// PINNED TO A DEBUFF, AND THE DEBUFF PINNED TO CRIPPLE, the second of the merged pool: Madness, Cripple, Weaken,
	// Shred, Stun.
	const int32 Commander = PlaceOfRandomBuff(TEXT("Commander"));
	FPinnedPick BuffOrDebuff(TEXT("Cataclysm.RandomBuffOrDebuffPick"), 1);
	FPinnedPick WhichBuff(TEXT("Cataclysm.RandomBuffPick"), Commander);
	const FPinnedPick WhichDebuff(TEXT("Cataclysm.RandomDebuffPick"), 1);
	const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
	if (!TestTrue(TEXT("set-up: the three pins, the buff in the table and the Cripple tag"),
				  BuffOrDebuff.Variable && WhichBuff.Variable && WhichDebuff.Variable && Commander >= 0 && Cripple.IsValid()))
	{
		return false;
	}

	// TWO WEARERS, 3 METRES APART: one fires the new status, the other the merged row's "Random Debuff".
	FScopedGearWearer Wearer(World, FVector::ZeroVector);
	FScopedGearWearer Merged(World, FVector(3 * M, 0.0f, 0.0f));
	UCataclysmAbilitySystemComponent* ASC = Wearer.AbilitySystem;
	const FCataclysmPoolAction Row = RandomBuffOrDebuffRow(10.0f);
	const FCataclysmPoolAction MergedRow =
		TimedStatusOnTheWearerRow(UCataclysmAbilitySystemComponent::RandomDebuffStatus, 10.0f);

	// THE CONTROL: neither carries Cripple and neither holds a buff.
	TestFalse(TEXT("control: the wearer carries no Cripple"), ASC->HasMatchingGameplayTag(Cripple));
	TestFalse(TEXT("control: nor does the wearer of the merged row"), Merged.AbilitySystem->HasMatchingGameplayTag(Cripple));
	TestTrue(TEXT("control: and the wearer holds no buff"), ASC->HeldRandomBuff().IsNone());

	// EACH ROW FIRED ONCE, BY THE FUNCTION THE TIMED STEP CALLS FOR IT.
	TestTrue(TEXT("the new status, pinned to a debuff, lays something"), ASC->ApplyStatusToTheWearer(Row));
	TestTrue(TEXT("set-up: the merged row lays something"), Merged.AbilitySystem->ApplyStatusToTheWearer(MergedRow));
	if (TestTrue(TEXT("set-up: the wearer of the merged row carries Cripple"), Merged.AbilitySystem->HasMatchingGameplayTag(Cripple)))
	{
		TestTrue(TEXT("pinned to a debuff, the wearer carries the debuff the merged draw gives"), ASC->HasMatchingGameplayTag(Cripple));
		TestEqual(TEXT("at the strength the merged row lays it"),
				  UCataclysmSkillEffects::StatedStrengthOn(Wearer.Actor, Cripple),
				  UCataclysmSkillEffects::StatedStrengthOn(Merged.Actor, Cripple), 0.001f);
	}
	TestTrue(TEXT("and a drawn debuff lays no buff"), ASC->HeldRandomBuff().IsNone());

	// A DRAWN DEBUFF LEAVES A HELD BUFF WHERE IT IS. A row of 10 seconds: a buff at 10, a debuff at 20, and the buff
	// laid at 10 is still held at 20 with 20 of its 30 seconds left.
	UCataclysmDebuffs::Cleanse(Wearer.Actor);
	if (!TestFalse(TEXT("set-up: a cleanse takes the Cripple off"), ASC->HasMatchingGameplayTag(Cripple)))
	{
		return false;
	}
	const float MoveBefore = Wearer.Increases(TEXT("movement_speed"));
	float Began = 0.0f;
	const auto BeginAFight = [&]()
	{
		ASC->NoteHitDealt();
		World->TimeSeconds += 0.5f;
		Began = World->TimeSeconds;
	};
	const auto FightUntil = [&](float Seconds)
	{
		while (World->TimeSeconds < Began + Seconds - 0.001f)
		{
			World->TimeSeconds += 1.0f;
			ASC->NoteHitDealt();
			// PUT BACK BEFORE EVERY STEP, because laying a buff runs a gear refresh and this wearer's gear carries no row.
			ASC->SetPoolActions({Row});
			ASC->StepTimedGrants();
		}
	};
	BuffOrDebuff.Set(0);
	BeginAFight();
	FightUntil(10.0f);
	if (!TestTrue(TEXT("set-up: at 10 seconds, pinned to a buff, the wearer holds Commander"), ASC->HeldRandomBuff() == FName(TEXT("Commander")))
		|| !TestFalse(TEXT("set-up: and carries no Cripple"), ASC->HasMatchingGameplayTag(Cripple)))
	{
		return false;
	}
	BuffOrDebuff.Set(1);
	FightUntil(20.0f);
	TestTrue(TEXT("at 20 seconds, pinned to a debuff, the wearer carries Cripple"), ASC->HasMatchingGameplayTag(Cripple));
	TestTrue(TEXT("and still holds the buff laid at 10"), ASC->HeldRandomBuff() == FName(TEXT("Commander")));
	TestEqual(TEXT("with 20 of its 30 seconds left"), ASC->HeldRandomBuffSecondsLeft(), 20.0f, 0.01f);
	TestEqual(TEXT("and its movement speed line still on the stat line"), Wearer.Increases(TEXT("movement_speed")) - MoveBefore, 0.20f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRandomBuffManaSurgeTest,
	"Cataclysm.StatExemption.TheRandomBuffManaSurgeIsOneIncreasedSpellDamageForEveryFullHundredMaximumMana",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// "Increases spell damage by 1% for 5 seconds for every 100 maximum mana." The buff is laid for 30 seconds, as every
// buff of the table is; its own 5 seconds are not kept.
bool FCataclysmRandomBuffManaSurgeTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FScopedGearWearer Wearer(World, FVector::ZeroVector);
	const auto SpellIncreasesAt = [&Wearer](float MaximumMana)
	{
		Wearer.Set(Vital::GetMaxManaAttribute(), MaximumMana);
		return Wearer.Increases(TEXT("spell_damage"));
	};

	// THE CONTROL: with no buff, the wearer's spell damage increases do not move with its maximum mana.
	const float Before = SpellIncreasesAt(350.0f);
	TestEqual(TEXT("control: with no buff, 1,000 maximum mana reads what 350 reads"), SpellIncreasesAt(1000.0f), Before, 0.0001f);
	TestEqual(TEXT("the buff lays one line"), LinesOfRandomBuff(TEXT("Mana Surge")), 1);

	if (!DrawsTheBuff(*this, Wearer, TEXT("Mana Surge")))
	{
		return false;
	}
	// THE MAXIMUM IS WRITTEN AFTER THE DRAW, because the draw runs a gear refresh and a refresh writes the maximum.
	TestEqual(TEXT("at 99 maximum mana the buff adds nothing"), SpellIncreasesAt(99.0f) - Before, 0.0f, 0.0001f);
	TestEqual(TEXT("at 100 it adds 1"), SpellIncreasesAt(100.0f) - Before, 0.01f, 0.0001f);
	TestEqual(TEXT("at 350 it adds 3, for three full hundreds"), SpellIncreasesAt(350.0f) - Before, 0.03f, 0.0001f);
	TestEqual(TEXT("at 1,000 it adds 10"), SpellIncreasesAt(1000.0f) - Before, 0.10f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRandomBuffTacticalAdvantageTest,
	"Cataclysm.StatExemption.TheRandomBuffTacticalAdvantageIsThirtyFiveIncreasedSpeedAndDamageForFiveSecondsAfterAMovementSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// "Increases movement speed and damage by 35% after using a movement ability." Damage is attack damage and spell
// damage. The description states no length for "after"; 5 seconds is a judgement, recorded with the entry.
bool FCataclysmRandomBuffTacticalAdvantageTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FScopedGearWearer Wearer(World, FVector::ZeroVector);
	const TCHAR* const Stats[] = {TEXT("movement_speed"), TEXT("attack_damage"), TEXT("spell_damage")};
	float Before[3] = {0.0f, 0.0f, 0.0f};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Before[Index] = Wearer.Increases(Stats[Index]);
	}
	TestEqual(TEXT("the buff lays three lines"), LinesOfRandomBuff(TEXT("Tactical Advantage")), 3);

	if (!DrawsTheBuff(*this, Wearer, TEXT("Tactical Advantage")))
	{
		return false;
	}
	const auto Adds = [&](const TCHAR* When, float Expected)
	{
		for (int32 Index = 0; Index < 3; ++Index)
		{
			TestEqual(*FString::Printf(TEXT("%s, the buff adds %.0f to %s increases"), When, Expected * 100.0f, Stats[Index]),
					  Wearer.Increases(Stats[Index]) - Before[Index], Expected, 0.0001f);
		}
	};

	// THE CONDITION IS KEPT: held, and no movement skill used, the buff adds nothing.
	Adds(TEXT("control: with no movement skill used"), 0.0f);

	Wearer.AbilitySystem->NoteMovementSkillUsed();
	Adds(TEXT("as a movement skill is used"), 0.35f);
	World->TimeSeconds += 4.0f;
	Adds(TEXT("4 seconds after it"), 0.35f);
	World->TimeSeconds += 2.0f;
	Adds(TEXT("6 seconds after it"), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRandomBuffFamishedTest,
	"Cataclysm.StatExemption.TheRandomBuffFamishedIsFiveIncreasedLifeManaAndEnergyShieldLeech",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// "Increases all of your leech by 5%."
bool FCataclysmRandomBuffFamishedTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FScopedGearWearer Wearer(World, FVector::ZeroVector);
	const TCHAR* const Stats[] = {TEXT("life_leech"), TEXT("mana_leech"), TEXT("energy_shield_leech")};
	float Before[3] = {0.0f, 0.0f, 0.0f};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Before[Index] = Wearer.Increases(Stats[Index]);
	}
	const float MoveBefore = Wearer.Increases(TEXT("movement_speed"));
	TestEqual(TEXT("the buff lays three lines"), LinesOfRandomBuff(TEXT("Famished")), 3);

	if (!DrawsTheBuff(*this, Wearer, TEXT("Famished")))
	{
		return false;
	}
	for (int32 Index = 0; Index < 3; ++Index)
	{
		TestEqual(*FString::Printf(TEXT("the buff adds 5 to %s increases"), Stats[Index]),
				  Wearer.Increases(Stats[Index]) - Before[Index], 0.05f, 0.0001f);
	}
	TestEqual(TEXT("control: and nothing to movement speed increases"), Wearer.Increases(TEXT("movement_speed")), MoveBefore, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRandomBuffCommanderTest,
	"Cataclysm.StatExemption.TheRandomBuffCommanderIsTwentyIncreasedMovementSpeedAndAttackSpeed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// "All nearby allies gain 20% increased movement speed and attack speed." Laid on the holder; no ally is read.
bool FCataclysmRandomBuffCommanderTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FScopedGearWearer Wearer(World, FVector::ZeroVector);
	const float MoveBefore = Wearer.Increases(TEXT("movement_speed"));
	const float AttackBefore = Wearer.Increases(TEXT("attack_speed"));
	const float SpellBefore = Wearer.Increases(TEXT("spell_damage"));
	TestEqual(TEXT("the buff lays two lines"), LinesOfRandomBuff(TEXT("Commander")), 2);

	if (!DrawsTheBuff(*this, Wearer, TEXT("Commander")))
	{
		return false;
	}
	TestEqual(TEXT("the buff adds 20 to movement speed increases"), Wearer.Increases(TEXT("movement_speed")) - MoveBefore, 0.20f, 0.0001f);
	TestEqual(TEXT("and 20 to attack speed increases"), Wearer.Increases(TEXT("attack_speed")) - AttackBefore, 0.20f, 0.0001f);
	TestEqual(TEXT("control: and nothing to spell damage increases"), Wearer.Increases(TEXT("spell_damage")), SpellBefore, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRandomBuffDivineAegisTest,
	"Cataclysm.StatExemption.TheRandomBuffDivineAegisIsSeventyFiveLessDamageTakenWhileBelowHalfHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// "Gain a divine shield when below 50% HP, reducing all damage taken by 75%."
bool FCataclysmRandomBuffDivineAegisTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FScopedGearWearer Wearer(World, FVector::ZeroVector);
	const float MaximumHealth = Wearer.Get(Vital::GetMaxHealthAttribute());
	if (!TestTrue(*FString::Printf(TEXT("set-up: the refreshed wearer has a maximum health: %.1f"), MaximumHealth), MaximumHealth > 0.0f))
	{
		return false;
	}

	// WHAT AN UNTYPED BLOW OF 100 TAKES FROM THE WEARER'S HEALTH WITH ITS HEALTH AT THIS SHARE OF ITS MAXIMUM. The
	// energy shield is emptied first, so nothing but health takes the blow and the two readings can be compared.
	const auto BlowAt = [&](float ShareOfMaximum)
	{
		Wearer.Set(Vital::GetEnergyShieldAttribute(), 0.0f);
		Wearer.Set(Vital::GetHealthAttribute(), MaximumHealth * ShareOfMaximum);
		return TypedBlowOn(Wearer.AbilitySystem, NAME_None);
	};

	// THE CONTROL: with no buff a blow takes the same at full health and at two fifths.
	const float FullBefore = BlowAt(1.0f);
	if (!TestTrue(*FString::Printf(TEXT("control: with no buff a blow takes something at full health: %.2f"), FullBefore), FullBefore > 0.0f)
		|| !TestEqual(TEXT("control: and the same at two fifths of it"), BlowAt(0.4f), FullBefore, 0.001f))
	{
		return false;
	}
	TestEqual(TEXT("the buff lays one line"), LinesOfRandomBuff(TEXT("Divine Aegis")), 1);

	if (!DrawsTheBuff(*this, Wearer, TEXT("Divine Aegis")))
	{
		return false;
	}
	TestEqual(TEXT("above half health the buff changes nothing"), BlowAt(1.0f), FullBefore, 0.001f);
	TestEqual(TEXT("at exactly half health it changes nothing: half is not below half"), BlowAt(0.5f), FullBefore, 0.001f);
	TestEqual(TEXT("below half health a blow takes a quarter of what it took"), BlowAt(0.4f), FullBefore * 0.25f, FullBefore * 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRandomBuffSpellslingerTest,
	"Cataclysm.StatExemption.TheRandomBuffSpellslingerIsTenLessManaCostAtOneStack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// "Each stack reduces the mana cost of your abilities by 10%." One stack.
bool FCataclysmRandomBuffSpellslingerTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FScopedGearWearer Wearer(World, FVector::ZeroVector);
	const FGameplayTagContainer ASpell = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Spell"));
	const auto CostOfAHundred = [&Wearer](const FGameplayTagContainer& SkillTags)
	{
		return Wearer.AbilitySystem->StatAppliedTo(FName(UCataclysmSkillSlots::ManaCostStat), SkillTags, 100.0f);
	};

	// THE CONTROL: what a cost of 100 comes to for the refreshed wearer with no buff.
	const float Before = CostOfAHundred(FGameplayTagContainer());
	const float SpellBefore = CostOfAHundred(ASpell);
	if (!TestTrue(*FString::Printf(TEXT("control: with no buff a cost of 100 comes to something: %.2f"), Before), Before > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the buff lays one line"), LinesOfRandomBuff(TEXT("Spellslinger")), 1);

	if (!DrawsTheBuff(*this, Wearer, TEXT("Spellslinger")))
	{
		return false;
	}
	TestEqual(TEXT("the buff takes a tenth off a skill's mana cost"), CostOfAHundred(FGameplayTagContainer()), Before * 0.9f, Before * 0.001f);
	TestEqual(TEXT("and a tenth off a spell's: the description says abilities"), CostOfAHundred(ASpell), SpellBefore * 0.9f, SpellBefore * 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRandomBuffDervishTest,
	"Cataclysm.StatExemption.TheRandomBuffDervishIsTenIncreasedAttackSpeedAtOneStack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// "Increases your attack speed by 10% per stack." One stack and unscoped: the figure of Spellblade's Will's six-piece
// row. Joined 2026-10-26 (issue #2538, batch 1).
bool FCataclysmRandomBuffDervishTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// THE CONTROL, READ FIRST: the refreshed wearer with no buff.
	FScopedGearWearer Wearer(World, FVector::ZeroVector);
	const float AttackBefore = Wearer.Increases(TEXT("attack_speed"));
	const float LeechBefore = Wearer.Increases(TEXT("life_leech"));
	TestEqual(TEXT("the buff lays one line"), LinesOfRandomBuff(TEXT("Dervish")), 1);

	if (!DrawsTheBuff(*this, Wearer, TEXT("Dervish")))
	{
		return false;
	}
	TestEqual(TEXT("the buff adds 10 to attack speed increases"), Wearer.Increases(TEXT("attack_speed")) - AttackBefore, 0.10f, 0.0001f);
	TestEqual(TEXT("control: and nothing to life leech increases"), Wearer.Increases(TEXT("life_leech")), LeechBefore, 0.0001f);

	// ITS 30 SECONDS PASS, moved by hand, and the step ends it and writes the stat line without it.
	World->TimeSeconds += UCataclysmAbilitySystemComponent::RandomBuffSeconds + 0.5f;
	Wearer.AbilitySystem->StepTimedGrants();
	TestTrue(TEXT("once its 30 seconds have passed the wearer holds no buff"), Wearer.AbilitySystem->HeldRandomBuff().IsNone());
	TestEqual(TEXT("and its attack speed line is gone"), Wearer.Increases(TEXT("attack_speed")), AttackBefore, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRandomBuffWarhoundTest,
	"Cataclysm.StatExemption.TheRandomBuffWarhoundLaysTheWarlordsWillSixPieceFiguresAndABlowTakenSummonsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// "A temporary minion that taunts enemies and deals damage." The four flat lines of Warlord's Will's six-piece rows: a
// 10% chance a landed blow taken summons a Warhound, for 10 seconds, hitting for 20% of the holder's armour and
// taunting for 3. Joined 2026-10-26 (issue #2538, batch 1).
//
// THE ROLL IS PINNED AT 0, under any chance above nought, so a blow summons exactly when the wearer holds a chance. The
// blow cannot be mitigated, as the worn Warlord's Will row test's is, so no evasion or block refuses it. What the
// Warhound then does, the roll itself and the quarter second are `Cataclysm.SetBonus.Warlord6.`'s.
bool FCataclysmRandomBuffWarhoundTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	IConsoleVariable* Roll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.WarhoundRoll"));
	if (!TestNotNull(TEXT("set-up: the Warhound's roll can be pinned"), Roll))
	{
		return false;
	}
	const float RollWas = Roll->GetFloat();
	Roll->Set(0.0f, ECVF_SetByConsole);
	ON_SCOPE_EXIT { Roll->Set(RollWas, ECVF_SetByConsole); };

	FScopedGearWearer Wearer(World, FVector::ZeroVector);
	FScopedFighter Attacker(World, /*AttackDamage=*/0.0f);
	UCataclysmAbilitySystemComponent* ASC = Wearer.AbilitySystem;
	const TCHAR* const Stats[] = {ACataclysmMinion::WarhoundChanceStat, ACataclysmMinion::WarhoundSecondsStat,
		ACataclysmMinion::WarhoundArmourPercentStat, ACataclysmMinion::WarhoundTauntSecondsStat};
	const float Figures[] = {10.0f, 10.0f, 20.0f, 3.0f};
	const auto Read = [ASC](const TCHAR* Stat)
	{
		return ASC->StatForSkill(FName(Stat), FGameplayTagContainer(), /*Fallback=*/0.0f);
	};
	FCataclysmHitDelivery Unmitigated;
	Unmitigated.bCannotBeMitigated = true;
	const auto TakeABlow = [&]()
	{
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Wearer.Actor, /*Damage=*/1.0f, Unmitigated);
	};

	// THE CONTROL, READ FIRST: the four stats as the refreshed wearer holds them with no buff, and a blow taken then
	// summons nothing.
	float Before[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Before[Index] = Read(Stats[Index]);
	}
	TakeABlow();
	if (!TestNull(TEXT("control: with no buff, a blow taken summons no Warhound"), ACataclysmMinion::WarhoundOf(Wearer.Actor)))
	{
		return false;
	}
	TestEqual(TEXT("the buff lays four lines"), LinesOfRandomBuff(TEXT("Warhound")), 4);

	if (!DrawsTheBuff(*this, Wearer, TEXT("Warhound")))
	{
		return false;
	}
	for (int32 Index = 0; Index < 4; ++Index)
	{
		TestEqual(*FString::Printf(TEXT("the buff adds %.0f to %s"), Figures[Index], Stats[Index]),
				  Read(Stats[Index]) - Before[Index], Figures[Index], 0.0001f);
	}

	// WHILE IT IS HELD, THE SAME BLOW SUMMONS ONE.
	TakeABlow();
	ACataclysmMinion* Warhound = ACataclysmMinion::WarhoundOf(Wearer.Actor);
	ON_SCOPE_EXIT { if (IsValid(Warhound)) { Warhound->Destroy(); } };
	if (!TestNotNull(TEXT("while the buff is held, a blow taken summons a Warhound"), Warhound))
	{
		return false;
	}
	TestEqual(TEXT("and it lasts 10 s"), Warhound->GetLifeSpan(), 10.0f, 0.06f);
	const float Armour = ASC->StatForSkill(FName(TEXT("armor")), FGameplayTagContainer(), Wearer.Get(Combat::GetArmorAttribute()));
	if (TestTrue(*FString::Printf(TEXT("set-up: the refreshed wearer has armour: %.1f"), Armour), Armour > 0.0f))
	{
		TestEqual(TEXT("and each of its hits is a fifth of the wearer's armour"), Warhound->WarhoundBlow(), Armour * 0.20f, Armour * 0.001f);
	}

	// ITS 30 SECONDS PASS, moved by hand: the lines are gone, and a blow taken rolls no chance.
	World->TimeSeconds += UCataclysmAbilitySystemComponent::RandomBuffSeconds + 0.5f;
	ASC->StepTimedGrants();
	TestTrue(TEXT("once its 30 seconds have passed the wearer holds no buff"), ASC->HeldRandomBuff().IsNone());
	TestEqual(TEXT("and its chance is gone from the stat line"), Read(Stats[0]), Before[0], 0.0001f);
	TestNull(TEXT("control: so a blow taken after it summons and refreshes nothing"),
			 ACataclysmMinion::RollForWarhoundOnHitTaken(Wearer.Actor));
	return true;
}

// DAMAGE OVER TIME ON THE WEARER, SCOPED BY AILMENT. Ruled 2026-10-06, for seven rows: "Bleed effects applied to
// you deal 30%-50% increased damage", "Bleeding on you lasts 50%-100% longer", "DoTs on you have 100%-300% more duration", "DoTs
// on you tick twice as fast while moving", "Unaffected by bleeding", "You take 10%-20% less damage from bleeding" (the
// owner's choice of 2026-11-26, replacing "10%-20% of bleed damage you take is taken from your energy shield instead of
// your health") and "DoTs deal damage to your mana pool first". Issue #1833.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDamageOverTimeOnTheWearerByAilmentTest,
	"Cataclysm.StatExemption.DamageOverTimeOnTheWearerIsScopedByAilment",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDamageOverTimeOnTheWearerByAilmentTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
	const FGameplayTag AnyDamageOverTime = UCataclysmDamageCalculation::DamageOverTimeTag();
	if (!TestTrue(TEXT("set-up: the bleed, burn, Cripple and damage over time tags"),
				  Bleed.IsValid() && Burn.IsValid() && Cripple.IsValid() && AnyDamageOverTime.IsValid()))
	{
		return false;
	}
	const TCHAR* TakenStat = UCataclysmDamageCalculation::DamageOverTimeTakenStat;
	const TCHAR* DurationStat = TEXT("debuff_duration_taken");

	const FCataclysmIncomingHit BleedTick = TickOf(100.0f, Bleed);
	const FCataclysmIncomingHit BurnTick = TickOf(100.0f, Burn);
	const FCataclysmIncomingHit BareTick = TickOf(100.0f, FGameplayTag());
	const auto Taken = [](const FCataclysmIncomingHit& Tick, const FScopedSwinger& Who)
	{
		return ResolveATick(Tick, Who.AbilitySystem).DealtToHealth;
	};

	// THE CONTROL: a character carrying no row. Every figure below is compared with what this one takes.
	FScopedSwinger Plain(World, FVector::ZeroVector);
	const float PlainBleed = Taken(BleedTick, Plain);
	const float PlainBurn = Taken(BurnTick, Plain);
	const float PlainBare = Taken(BareTick, Plain);
	if (!TestTrue(TEXT("set-up: a plain character takes each of the three ticks"),
				  PlainBleed > 0.0f && PlainBurn > 0.0f && PlainBare > 0.0f))
	{
		return false;
	}

	// AN EXISTING ROW WITH NO REQUIRED TAGS READS AS IT DID. "DoTs deal double damage to you" is
	// `damage_over_time_taken` more 100 with none: it doubles a bleed tick, a burn tick and a tick with no ailment.
	{
		FScopedSwinger Wearer(World, FVector(0.0f, 3000.0f, 0.0f));
		TMap<FName, FCataclysmStatInputs> Inputs;
		CarryOnAHundred(Inputs, TakenStat, ECataclysmStatBucket::More, 100.0f);
		Wearer.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		TestEqual(TEXT("a row with no required tags doubles a bleed tick"), Taken(BleedTick, Wearer), PlainBleed * 2.0f, 0.01f);
		TestEqual(TEXT("and a burn tick alike"), Taken(BurnTick, Wearer), PlainBurn * 2.0f, 0.01f);
		TestEqual(TEXT("and a tick with no ailment alike"), Taken(BareTick, Wearer), PlainBare * 2.0f, 0.01f);
	}

	// A ROW REQUIRING THE BLEED TAG CHANGES A BLEED AND NOTHING ELSE. "Bleed effects applied to you deal 30%-50%
	// increased damage", at 50.
	{
		FScopedSwinger Wearer(World, FVector(0.0f, 6000.0f, 0.0f));
		TMap<FName, FCataclysmStatInputs> Inputs;
		CarryOnAHundred(Inputs, TakenStat, ECataclysmStatBucket::Increased, 50.0f, Bleed);
		Wearer.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		TestEqual(TEXT("a row requiring the bleed tag raises a bleed tick by half"), Taken(BleedTick, Wearer), PlainBleed * 1.5f, 0.01f);
		TestEqual(TEXT("control: and leaves a burn tick as it was"), Taken(BurnTick, Wearer), PlainBurn, 0.01f);
		TestEqual(TEXT("control: and a tick with no ailment as it was"), Taken(BareTick, Wearer), PlainBare, 0.01f);

		// A HIT BUILT WITH THE BOOLEAN ALONE IS STILL ASKED AS A BLEED.
		FCataclysmIncomingHit MarkedOnly;
		MarkedOnly.Damage = 100.0f;
		MarkedOnly.bIsDamageOverTime = true;
		MarkedOnly.bIsBleed = true;
		TestEqual(TEXT("a tick marked a bleed and carrying no tags meets the bleed row too"), Taken(MarkedOnly, Wearer), PlainBleed * 1.5f, 0.01f);
	}

	// A ROW REQUIRING THE PARENT REACHES EVERY DAMAGE OVER TIME, one with no ailment included.
	{
		FScopedSwinger Wearer(World, FVector(0.0f, 9000.0f, 0.0f));
		TMap<FName, FCataclysmStatInputs> Inputs;
		CarryOnAHundred(Inputs, TakenStat, ECataclysmStatBucket::More, 100.0f, AnyDamageOverTime);
		Wearer.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		TestEqual(TEXT("a row requiring the damage over time parent doubles a bleed tick"), Taken(BleedTick, Wearer), PlainBleed * 2.0f, 0.01f);
		TestEqual(TEXT("and a burn tick"), Taken(BurnTick, Wearer), PlainBurn * 2.0f, 0.01f);
		TestEqual(TEXT("and a tick with no ailment"), Taken(BareTick, Wearer), PlainBare * 2.0f, 0.01f);
	}

	// HOW LONG AN EFFECT LASTS ON THE CHARACTER, asked with the tags of what is applied. A damage over time passes
	// its own tag and the parent; Cripple passes its own.
	FGameplayTagContainer AsABleed(Bleed);
	AsABleed.AddTag(AnyDamageOverTime);
	FGameplayTagContainer AsABurn(Burn);
	AsABurn.AddTag(AnyDamageOverTime);
	const FGameplayTagContainer AsCripple(Cripple);
	TestEqual(TEXT("control: ten seconds last ten on a plain character"),
			  UCataclysmDebuffs::DurationOn(Plain.AbilitySystem, 10.0f, AsABleed), 10.0f, 0.001f);

	// AN EXISTING ROW WITH NO REQUIRED TAGS READS AS IT DID: "Debuffs applied to you last 30%-50% longer", at 50,
	// lengthens a bleed and a Cripple alike, and a caller that passes no tags.
	{
		FScopedSwinger Wearer(World, FVector(0.0f, 12000.0f, 0.0f));
		TMap<FName, FCataclysmStatInputs> Inputs;
		CarryOnAHundred(Inputs, DurationStat, ECataclysmStatBucket::Increased, 50.0f);
		Wearer.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		TestEqual(TEXT("a duration row with no required tags lengthens a bleed by half"),
				  UCataclysmDebuffs::DurationOn(Wearer.AbilitySystem, 10.0f, AsABleed), 15.0f, 0.001f);
		TestEqual(TEXT("and a Cripple alike"), UCataclysmDebuffs::DurationOn(Wearer.AbilitySystem, 10.0f, AsCripple), 15.0f, 0.001f);
		TestEqual(TEXT("and an effect asked about with no tags alike"), UCataclysmDebuffs::DurationOn(Wearer.AbilitySystem, 10.0f), 15.0f, 0.001f);
	}

	// "BLEEDING ON YOU LASTS 50%-100% LONGER" AND "DoTs ON YOU HAVE 100%-300% MORE DURATION", each at its most: an increase of
	// 100 requiring the bleed tag and 300 more requiring the parent. A bleed lasts 8 times as long, a burn 4 times,
	// and a Cripple as long as it did.
	{
		FScopedSwinger Wearer(World, FVector(0.0f, 15000.0f, 0.0f));
		TMap<FName, FCataclysmStatInputs> Inputs;
		CarryOnAHundred(Inputs, DurationStat, ECataclysmStatBucket::Increased, 100.0f, Bleed);
		CarryOnAHundred(Inputs, DurationStat, ECataclysmStatBucket::More, 300.0f, AnyDamageOverTime);
		Wearer.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		TestEqual(TEXT("with both rows a bleed lasts 8 times as long"),
				  UCataclysmDebuffs::DurationOn(Wearer.AbilitySystem, 10.0f, AsABleed), 80.0f, 0.01f);
		TestEqual(TEXT("a burn 4 times as long, meeting only the row for every damage over time"),
				  UCataclysmDebuffs::DurationOn(Wearer.AbilitySystem, 10.0f, AsABurn), 40.0f, 0.01f);
		TestEqual(TEXT("control: and a Cripple as long as it did"),
				  UCataclysmDebuffs::DurationOn(Wearer.AbilitySystem, 10.0f, AsCripple), 10.0f, 0.001f);
	}

	// AND THE PLACES THAT APPLY AN EFFECT PASS ITS TAGS. A bleed, a burn and a Cripple are laid on a plain target and
	// on one carrying an increase of 100 that requires the bleed tag. Time does not pass in this world, so the time
	// left on each is how long it was applied for.
	{
		FScopedSwinger Attacker(World, FVector(0.0f, 18000.0f, 0.0f));
		FScopedSwinger Unchanged(World, FVector(200.0f, 18000.0f, 0.0f));
		FScopedSwinger Wearer(World, FVector(400.0f, 18000.0f, 0.0f));
		TMap<FName, FCataclysmStatInputs> Inputs;
		CarryOnAHundred(Inputs, DurationStat, ECataclysmStatBucket::Increased, 100.0f, Bleed);
		Wearer.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		for (FScopedSwinger* Target : {&Unchanged, &Wearer})
		{
			UCataclysmSkillEffects::ApplyDamageOverTime(Attacker.Actor, Target->Actor, /*DamagePerTick=*/10.0f, /*DurationSeconds=*/5.0f, Bleed);
			UCataclysmSkillEffects::ApplyDamageOverTime(Attacker.Actor, Target->Actor, /*DamagePerTick=*/10.0f, /*DurationSeconds=*/5.0f, Burn);
			UCataclysmSkillEffects::ApplyTagForDuration(Attacker.Actor, Target->Actor, Cripple, /*DurationSeconds=*/5.0f);
		}
		const float BleedLasts = SecondsLeftOfTag(Unchanged.AbilitySystem, Bleed);
		const float BurnLasts = SecondsLeftOfTag(Unchanged.AbilitySystem, Burn);
		const float CrippleLasts = SecondsLeftOfTag(Unchanged.AbilitySystem, Cripple);
		if (TestTrue(TEXT("set-up: the plain target carries all three for some time"),
					 BleedLasts > 0.0f && BurnLasts > 0.0f && CrippleLasts > 0.0f))
		{
			TestEqual(TEXT("a bleed applied to the wearer lasts twice as long as on the plain target"),
					  SecondsLeftOfTag(Wearer.AbilitySystem, Bleed), BleedLasts * 2.0f, 0.05f);
			TestEqual(TEXT("control: a burn applied to the wearer lasts as long as on the plain target"),
					  SecondsLeftOfTag(Wearer.AbilitySystem, Burn), BurnLasts, 0.05f);
			TestEqual(TEXT("control: and a Cripple too"), SecondsLeftOfTag(Wearer.AbilitySystem, Cripple), CrippleLasts, 0.05f);
		}
	}

	// "UNAFFECTED BY BLEEDING": a flag requiring the bleed tag. A bleed is refused and its applier's `dot_applied`
	// event is not raised; a burn is applied and raises it; and converted damage, which arrives as a bleed the
	// character lays on themselves, is not refused.
	{
		FScopedSwinger Attacker(World, FVector(0.0f, 21000.0f, 0.0f));
		FScopedSwinger Wearer(World, FVector(200.0f, 21000.0f, 0.0f));
		FCataclysmStatModifier Immune;
		Immune.Bucket = ECataclysmStatBucket::Flat;
		Immune.Source = ECataclysmModifierSource::Enchantment;
		Immune.Value = 1.0f;
		Immune.RequiredTags.AddTag(Bleed);
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.FindOrAdd(FName(UCataclysmDamageCalculation::AilmentImmunityStat)).Modifiers.Add(Immune);
		Wearer.AbilitySystem->SetStatInputs(MoveTemp(Inputs));

		// THE APPLIER CARRIES A ROW THAT LAYS CRIPPLE ON THEM EACH TIME THEY APPLY A DAMAGE OVER TIME, which is how
		// the event being raised is observed.
		FCataclysmPoolAction OnApplying;
		OnApplying.Event = FName(TEXT("dot_applied"));
		OnApplying.ApplyStatus = ECataclysmApplyStatus::Chance;
		OnApplying.bStatusOnTheWearer = true;
		OnApplying.StatusName = TEXT("Cripple");
		OnApplying.Percent = 100.0f;
		OnApplying.TriggerKey = FName(TEXT("observes dot_applied"));
		Attacker.AbilitySystem->SetPoolActions({OnApplying});

		const bool bBleedApplied = UCataclysmSkillEffects::ApplyDamageOverTime(
			Attacker.Actor, Wearer.Actor, /*DamagePerTick=*/10.0f, /*DurationSeconds=*/5.0f, Bleed);
		TestFalse(TEXT("a bleed applied to a character unaffected by bleeding is not applied"),
				  bBleedApplied || UCataclysmDebuffs::IsBleeding(Wearer.AbilitySystem));
		TestFalse(TEXT("and its applier's dot_applied event is not raised"), Attacker.AbilitySystem->HasMatchingGameplayTag(Cripple));

		const bool bBurnApplied = UCataclysmSkillEffects::ApplyDamageOverTime(
			Attacker.Actor, Wearer.Actor, /*DamagePerTick=*/10.0f, /*DurationSeconds=*/5.0f, Burn);
		TestTrue(TEXT("control: a burn is applied to the same character"),
				 bBurnApplied && Wearer.AbilitySystem->HasMatchingGameplayTag(Burn));
		TestTrue(TEXT("control: and that application raises the applier's dot_applied event"),
				 Attacker.AbilitySystem->HasMatchingGameplayTag(Cripple));

		const bool bConvertedApplied = UCataclysmSkillEffects::ApplyDamageOverTime(
			Wearer.Actor, Wearer.Actor, /*DamagePerTick=*/10.0f, /*DurationSeconds=*/5.0f, Bleed,
			/*bScalesWithInstigator=*/false, /*DealtBy=*/nullptr, /*Skill=*/nullptr, NAME_None, /*bIsConvertedDamage=*/true);
		TestTrue(TEXT("converted damage arriving as a bleed is not refused"),
				 bConvertedApplied && UCataclysmDebuffs::IsBleeding(Wearer.AbilitySystem));
	}

	// "YOU TAKE 10%-20% LESS DAMAGE FROM BLEEDING", the owner's choice of 2026-11-26: `damage_over_time_taken` more
	// -20 requiring the bleed tag, at its best roll. A bleed tick is a fifth smaller; THE CONTROLS: a burn tick and a
	// tick with no ailment are as they were.
	{
		FScopedSwinger Wearer(World, FVector(0.0f, 24000.0f, 0.0f));
		TMap<FName, FCataclysmStatInputs> Inputs;
		CarryOnAHundred(Inputs, TakenStat, ECataclysmStatBucket::More, -20.0f, Bleed);
		Wearer.AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		TestEqual(TEXT("a holder of \"You take 10%-20% less damage from bleeding\" at 20 takes a fifth less of a bleed tick"),
				  Taken(BleedTick, Wearer), PlainBleed * 0.8f, 0.01f);
		TestEqual(TEXT("control: and a burn tick in full"), Taken(BurnTick, Wearer), PlainBurn, 0.01f);
		TestEqual(TEXT("control: and a tick with no ailment in full"), Taken(BareTick, Wearer), PlainBare, 0.01f);
	}

	// "DoTs DEAL DAMAGE TO YOUR MANA POOL FIRST": a tick larger than the mana held empties it and the rest reaches
	// health; a hit takes no mana; and a skill cost the mana left cannot pay finds no pool to pay it.
	{
		FScopedSwinger Attacker(World, FVector(0.0f, 27000.0f, 0.0f));
		FScopedSwinger Unchanged(World, FVector(200.0f, 27000.0f, 0.0f));
		FScopedSwinger Wearer(World, FVector(400.0f, 27000.0f, 0.0f));
		GrantFlat(Wearer.Actor, UCataclysmDamageCalculation::DamageOverTimeTakenFromManaFirstStat, 1.0f);
		const float HealthBefore = Wearer.Get(Vital::GetHealthAttribute());
		const float ManaBefore = Wearer.Get(Vital::GetManaAttribute());

		UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Wearer.Actor, 300.0f);
		TestEqual(TEXT("control: a hit takes none of the wearer's mana"), Wearer.Get(Vital::GetManaAttribute()), ManaBefore, 0.001f);
		const float HealthAfterTheHit = Wearer.Get(Vital::GetHealthAttribute());
		TestTrue(TEXT("control: and the wearer can pay a cost of 40 while they hold their mana"),
				 UCataclysmGameplayAbility::PoolPaying(Wearer.AbilitySystem, 40.0f).IsValid());

		FCataclysmHitDelivery AsATick;
		AsATick.bIsDamageOverTime = true;
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Unchanged.Actor, 1500.0f, AsATick);
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker.Actor, Wearer.Actor, 1500.0f, AsATick);
		const float UnchangedLost = HealthBefore - Unchanged.Get(Vital::GetHealthAttribute());
		if (TestTrue(TEXT("set-up: the tick takes more from a plain character's health than the mana the wearer holds"),
					 UnchangedLost > ManaBefore))
		{
			TestEqual(TEXT("a tick larger than the mana held leaves the wearer no mana"), Wearer.Get(Vital::GetManaAttribute()), 0.0f, 0.001f);
			TestEqual(TEXT("and the rest of it is taken from health"),
					  HealthAfterTheHit - Wearer.Get(Vital::GetHealthAttribute()), UnchangedLost - ManaBefore, 0.01f);
			TestFalse(TEXT("and a cost of 40 then finds no pool to pay it, as for any character short of mana"),
					  UCataclysmGameplayAbility::PoolPaying(Wearer.AbilitySystem, 40.0f).IsValid());
		}
	}
	return true;
}

// --------------------------------------------------------------------------
// Two of the four one-site stats of 2026-10-07, each as a test of its own
// --------------------------------------------------------------------------
//
// EACH RUNS THE PROBE OF ITS STAT AND NOTHING ELSE. The probe is also run by
// `EveryStatWithNoAttributeIsActuallyRead` above; it is given a test of its own
// so that a break of its one site fails a test that names the sentence. The
// other two stats have theirs in `CataclysmPassiveTreeTests.cpp` (the arc) and
// `CataclysmEnemyBehaviourTests.cpp` (the root).

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnergyShieldDamageTakenTest,
	"Cataclysm.OneSiteStats.AWearersEnergyShieldLosesMoreForTheSameBlowAndItsHealthTakesNoMoreThanTheBlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** "Your energy shield takes 30%-50% increased damage". See `ProbeEnergyShieldDamageTaken` for where each stands. */
bool FCataclysmEnergyShieldDamageTakenTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;
	ProbeEnergyShieldDamageTaken(*this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLeechPayoutRateTest,
	"Cataclysm.OneSiteStats.ALeechPaymentMadeUnderTheRowPaysHalfAsFastAndTheSameTotalInTwiceTheTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** "Your leech pays out 50% more slowly", which was worded "50% less tick rate for your leech effects" until #1618.
 * See `ProbeLeechPayoutRate` for where each stands. */
bool FCataclysmLeechPayoutRateTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;
	ProbeLeechPayoutRate(*this);
	return true;
}

// FOUR THINGS A WORN ROW MAKES A MOVEMENT SKILL DO. Ruled 2026-10-07: "Your movement abilities pull all nearby
// enemies to you on arrival", "Your movement ability deals 50%-100% of your weapon damage to all enemies along its
// path", "Your movement abilities now move you in a random direction" and "Your movement abilities cause an explosion
// at the starting and end locations". Each through a real Movement skill, against a user without the stat. In every
// case the user begins at the origin facing +X and, with no cursor, the skill is aimed 8 m along +X.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMovementPullRowTest,
	"Cataclysm.StatExemption.AMovementSkillPullsNearbyEnemiesToStandOneAndAHalfMetresFromItsUser",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMovementPullRowTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	// A BLINK OF 8 M THAT STRIKES NOBODY, so it arrives at (8 m, 0). Five enemies, placed from where it arrives:
	//   0  3 m beyond it, at (11 m, 0)          pulled
	//   1  4.5 m to its side, at (8 m, 4.5 m)   pulled
	//   2  8 m to its other side, at (8 m, -8 m)  out of reach
	//   3  3 m to that side, at (8 m, -3 m)     in reach and immune to displacement
	//   4  1 m short of it, at (7 m, 0)         already nearer than 1.5 m
	const TArray<FVector> Five = {FVector(1100.0f, 0.0f, 0.0f), FVector(800.0f, 450.0f, 0.0f),
		FVector(800.0f, -800.0f, 0.0f), FVector(800.0f, -300.0f, 0.0f), FVector(700.0f, 0.0f, 0.0f)};
	const TCHAR* Blink = TEXT("Mode=Blink; Range=8");
	const FMovementRiderRun Plain = UseAMovementSkillAmong(Blink, MovementRiderTags,
		[](TMap<FName, FCataclysmStatInputs>&) {}, Five, /*ImmuneToDisplacement=*/3);
	const FMovementRiderRun Pulling = UseAMovementSkillAmong(Blink, MovementRiderTags,
		[](TMap<FName, FCataclysmStatInputs>& Inputs)
		{
			CarryFlat(Inputs, UCataclysmMovementSkill::PullsNearbyOnArrivalStat, 1.0f);
		}, Five, /*ImmuneToDisplacement=*/3);
	if (!TestTrue(TEXT("set-up: both users blinked"), Plain.bUsed && Pulling.bUsed)
		|| !TestTrue(TEXT("set-up: both arrived 8 m along +X"),
					 Plain.ArrivedAt.Equals(FVector(800.0f, 0.0f, 0.0f), 1.0) && Pulling.ArrivedAt.Equals(Plain.ArrivedAt, 1.0))
		|| !TestTrue(TEXT("set-up: the fourth enemy is immune to displacement in both"),
					 Plain.bTheImmuneOneWasImmune && Pulling.bTheImmuneOneWasImmune))
	{
		return false;
	}

	// CONTROL: WITH NO ROW NOBODY MOVES, so every move below is the row's.
	for (int32 Index = 0; Index < Five.Num(); ++Index)
	{
		TestTrue(FString::Printf(TEXT("control: with no row enemy %d stays where it stood"), Index),
				 Plain.EndedAt[Index].Equals(Five[Index], 0.5));
	}

	TestEqual(TEXT("the enemy 3 m away ends 1.5 m from the user"),
			  static_cast<float>(FVector::Dist2D(Pulling.EndedAt[0], Pulling.ArrivedAt)), 150.0f, 1.0f);
	TestTrue(TEXT("on the line it was hauled along"), Pulling.EndedAt[0].Equals(FVector(950.0f, 0.0f, 0.0f), 1.0));
	TestEqual(TEXT("the enemy 4.5 m away ends 1.5 m from the user"),
			  static_cast<float>(FVector::Dist2D(Pulling.EndedAt[1], Pulling.ArrivedAt)), 150.0f, 1.0f);
	TestTrue(TEXT("the enemy 8 m away does not move"), Pulling.EndedAt[2].Equals(Five[2], 0.5));
	TestTrue(TEXT("the enemy immune to displacement does not move"), Pulling.EndedAt[3].Equals(Five[3], 0.5));
	TestTrue(TEXT("the enemy already nearer than 1.5 m does not move"), Pulling.EndedAt[4].Equals(Five[4], 0.5));
	for (int32 Index = 0; Index < Five.Num(); ++Index)
	{
		TestEqual(FString::Printf(TEXT("the pull takes no health from enemy %d"), Index), Pulling.Lost[Index], 0.0f, 0.001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChargePathRowTest,
	"Cataclysm.StatExemption.AChargeDealsTheRowsHitOnceToEachEnemyItsPathCrossed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmChargePathRowTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	const auto Nothing = [](TMap<FName, FCataclysmStatInputs>&) {};
	const auto Path75 = [](TMap<FName, FCataclysmStatInputs>& Inputs)
	{
		CarryFlat(Inputs, UCataclysmMovementSkill::PathDamagePercentStat, 75.0f);
	};

	// A CHARGE OF 8 M ALONG +X, 1.5 M TO EACH SIDE. Enemy 0 stands on the line at (3 m, 0); enemy 1 stands 1 m off
	// it at (6 m, 1 m), inside the half-width; enemy 2 stands 4 m off it at (4 m, 4 m), beside the path.
	const TArray<FVector> Three = {FVector(300.0f, 0.0f, 0.0f), FVector(600.0f, 100.0f, 0.0f), FVector(400.0f, 400.0f, 0.0f)};
	const TCHAR* Charge = TEXT("Mode=Charge; Range=8; Radius=1.5");
	const FMovementRiderRun Plain = UseAMovementSkillAmong(Charge, MovementRiderTags, Nothing, Three, INDEX_NONE, 75.0f);
	const FMovementRiderRun Carrying = UseAMovementSkillAmong(Charge, MovementRiderTags, Path75, Three, INDEX_NONE, 75.0f);
	if (!TestTrue(TEXT("set-up: both users charged"), Plain.bUsed && Carrying.bUsed)
		|| !TestTrue(TEXT("set-up: a plain hit of 75 per cent takes something from the control enemy"), Carrying.PlainHitLost > 1.0f)
		|| !TestTrue(TEXT("set-up: the plain charge's own blow hurt both enemies on its path"),
					 Plain.Lost[0] > 1.0f && Plain.Lost[1] > 1.0f))
	{
		return false;
	}
	TestEqual(TEXT("control: the two users' plain hits are the same"), Plain.PlainHitLost, Carrying.PlainHitLost, 0.01f);
	TestEqual(TEXT("control: with no row the enemy beside the path loses nothing"), Plain.Lost[2], 0.0f, 0.001f);

	// WHAT THE ROW ADDS IS ONE PLAIN HIT OF 75 PER CENT, to each. Twice would be double this figure.
	TestEqual(TEXT("the enemy on the line loses one plain hit of 75 per cent more than under a plain charge"),
			  Carrying.Lost[0] - Plain.Lost[0], Carrying.PlainHitLost, 0.01f);
	TestEqual(TEXT("and so does the enemy inside the half-width"),
			  Carrying.Lost[1] - Plain.Lost[1], Carrying.PlainHitLost, 0.01f);
	TestEqual(TEXT("the enemy beside the path loses nothing"), Carrying.Lost[2], 0.0f, 0.001f);

	// A LEAP HAS NO PATH. The same enemies under a leap of 8 m that strikes nobody: the row adds nothing.
	const FMovementRiderRun Leaping = UseAMovementSkillAmong(TEXT("Mode=Leap; Range=8"), MovementRiderTags, Path75, Three);
	if (TestTrue(TEXT("the carrying user leapt"), Leaping.bUsed))
	{
		TestEqual(TEXT("an enemy under a leap's arc loses nothing to the row"), Leaping.Lost[0], 0.0f, 0.001f);
	}

	// A WALKED CHARGE, DRIVEN BY HAND IN TWO STEPS OF 4 M. One enemy at (4 m, 1 m) lies on the line of both steps.
	// It is struck by the first and remembered, so the row's hit reaches it once.
	const TArray<FVector> OneOnBothSteps = {FVector(400.0f, 100.0f, 0.0f)};
	const TArray<FVector> TwoSteps = {FVector(400.0f, 0.0f, 0.0f), FVector(800.0f, 0.0f, 0.0f)};
	const TCHAR* Walked = TEXT("Mode=Charge; Range=8; Radius=1.5; Duration=1");
	const FMovementRiderRun PlainWalk = UseAMovementSkillAmong(Walked, MovementRiderTags, Nothing, OneOnBothSteps, INDEX_NONE, 75.0f, TwoSteps);
	const FMovementRiderRun CarryingWalk = UseAMovementSkillAmong(Walked, MovementRiderTags, Path75, OneOnBothSteps, INDEX_NONE, 75.0f, TwoSteps);
	if (TestTrue(TEXT("both users began the walked charge"), PlainWalk.bUsed && CarryingWalk.bUsed)
		&& TestTrue(TEXT("set-up: the plain walk's own blow hurt the enemy"), PlainWalk.Lost[0] > 1.0f))
	{
		TestEqual(TEXT("over two steps the row adds one plain hit of 75 per cent, not two"),
				  CarryingWalk.Lost[0] - PlainWalk.Lost[0], CarryingWalk.PlainHitLost, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRandomDirectionRowTest,
	"Cataclysm.StatExemption.ARowSendsAnAimedMovementSkillInARolledDirectionAndLeavesATargetedOneAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRandomDirectionRowTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	const auto Nothing = [](TMap<FName, FCataclysmStatInputs>&) {};
	const auto Random = [](TMap<FName, FCataclysmStatInputs>& Inputs)
	{
		CarryFlat(Inputs, UCataclysmMovementSkill::RandomDirectionStat, 1.0f);
	};
	const TArray<FVector> Nobody;
	const TCHAR* Blink = TEXT("Mode=Blink; Range=8");
	// For the targeted skill: one enemy 5 m away behind the user, at (-3 m, -4 m).
	const TArray<FVector> OneBehind = {FVector(-300.0f, -400.0f, 0.0f)};
	const TCHAR* Hauled = TEXT("Mode=Charge; Range=12; Radius=1.5; Requires=Target");
	const TCHAR* Walked = TEXT("Mode=Charge; Range=8; Radius=1.5; Duration=1");

	FMovementRiderRun Aimed;
	FMovementRiderRun TowardY;
	FMovementRiderRun TargetedPlain;
	FMovementRiderRun TargetedCarrying;
	FMovementRiderRun WalkPlain;
	FMovementRiderRun WalkCarrying;
	{
		// THE ROLL IS PINNED AT 90 DEGREES, which is +Y. The control wears no row under the same pin.
		const FPinnedRoll Ninety(TEXT("Cataclysm.MovementDirectionRoll"), 90.0f);
		Aimed = UseAMovementSkillAmong(Blink, MovementRiderTags, Nothing, Nobody);
		TowardY = UseAMovementSkillAmong(Blink, MovementRiderTags, Random, Nobody);
		TargetedPlain = UseAMovementSkillAmong(Hauled, MovementRiderTags, Nothing, OneBehind);
		TargetedCarrying = UseAMovementSkillAmong(Hauled, MovementRiderTags, Random, OneBehind);
		WalkPlain = UseAMovementSkillAmong(Walked, MovementRiderTags, Nothing, Nobody);
		WalkCarrying = UseAMovementSkillAmong(Walked, MovementRiderTags, Random, Nobody);
	}
	FMovementRiderRun TowardMinusX;
	{
		// AND AT 180 DEGREES, which is -X.
		const FPinnedRoll OneEighty(TEXT("Cataclysm.MovementDirectionRoll"), 180.0f);
		TowardMinusX = UseAMovementSkillAmong(Blink, MovementRiderTags, Random, Nobody);
	}
	if (!TestTrue(TEXT("set-up: every user's skill ran"),
				  Aimed.bUsed && TowardY.bUsed && TowardMinusX.bUsed && TargetedPlain.bUsed && TargetedCarrying.bUsed
					  && WalkPlain.bUsed && WalkCarrying.bUsed))
	{
		return false;
	}

	TestTrue(TEXT("control: with no row the blink ends where it was aimed, 8 m along +X"),
			 Aimed.ArrivedAt.Equals(FVector(800.0f, 0.0f, 0.0f), 1.0));
	TestTrue(TEXT("with the roll at 90 the carrying user ends 8 m along +Y"),
			 TowardY.ArrivedAt.Equals(FVector(0.0f, 800.0f, 0.0f), 1.0));
	TestTrue(TEXT("with the roll at 180 the carrying user ends 8 m along -X"),
			 TowardMinusX.ArrivedAt.Equals(FVector(-800.0f, 0.0f, 0.0f), 1.0));
	TestTrue(TEXT("the two rolls end in two different places"), FVector::Dist2D(TowardY.ArrivedAt, TowardMinusX.ArrivedAt) > 400.0);
	TestEqual(TEXT("the first is as far from the start as the aimed blink"),
			  static_cast<float>(TowardY.ArrivedAt.Size2D()), static_cast<float>(Aimed.ArrivedAt.Size2D()), 1.0f);
	TestEqual(TEXT("and so is the second"),
			  static_cast<float>(TowardMinusX.ArrivedAt.Size2D()), static_cast<float>(Aimed.ArrivedAt.Size2D()), 1.0f);

	// A SKILL THAT TRAVELS TO A CREATURE IS UNCHANGED: it arrives at the enemy with the row as without.
	TestTrue(TEXT("control: with no row the targeted skill arrives at its enemy"),
			 FVector::Dist2D(TargetedPlain.ArrivedAt, OneBehind[0]) < 1.0);
	TestTrue(TEXT("and with the row and the roll at 90 it arrives at the same enemy"),
			 FVector::Dist2D(TargetedCarrying.ArrivedAt, OneBehind[0]) < 1.0);

	// AND A WALKED CHARGE TAKES THE ROLLED DIRECTION WHEN IT BEGINS.
	TestTrue(TEXT("control: with no row a walked charge walks the way it was aimed, +X"),
			 WalkPlain.WalkingToward.Equals(FVector(1.0f, 0.0f, 0.0f), 0.001));
	TestTrue(TEXT("with the row and the roll at 90 it walks toward +Y"),
			 WalkCarrying.WalkingToward.Equals(FVector(0.0f, 1.0f, 0.0f), 0.001));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWallSparesIronWillsFervourTest,
	"Cataclysm.WarOwnerRulings.IronWillChargesNothingForABlockTheUnbreakableWallNegated",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's ruling of 2026-11-25: a player holding both The Unbreakable Wall and Iron Will does not pay
 * Iron Will's Fervour for a block the Wall already negates whole; Iron Will charges only when its negation changes what
 * lands. Two defenders with 100 of 100 Fervour block a real blow, the negation roll pinned at 0. Both hold Iron Will's
 * shape: 100 negation chance and a cost of 20 a negated block. THE CONTROL, Iron Will alone: the block is negated and
 * costs 20. With the Wall's `every_block_negates` as well, the block is negated and costs nothing.
 */
bool FCataclysmWallSparesIronWillsFervourTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinnedRoll Critical(TEXT("Cataclysm.CritRoll"), 100.0f);
	const FPinnedRoll Block(TEXT("Cataclysm.BlockRoll"), 0.0f);
	const FPinnedRoll Negation(TEXT("Cataclysm.BlockNegationRoll"), 0.0f);

	const auto FervourAfterABlock = [&](bool bWall)
	{
		FScopedFighter Defender(World, /*AttackDamage=*/0.0f);
		Defender.AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Defender.Actor));
		Defender.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
		Defender.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
		TMap<FName, FCataclysmStatInputs> Lines;
		Lines.FindOrAdd(FName(UCataclysmDamageCalculation::BlockNegationChanceStat)).Base = 100.0f;
		Lines.FindOrAdd(FName(FCataclysmWarFervour::CostPerNegatedBlockStat)).Base = 20.0f;
		if (bWall)
		{
			Lines.FindOrAdd(FName(UCataclysmDamageCalculation::EveryBlockNegatesStat)).Base = 1.0f;
		}
		const float Kept = BlockedBlowOn(*this, World, Defender, MoveTemp(Lines));
		TestEqual(*FString::Printf(TEXT("set-up: the block was negated (%s)"), bWall ? TEXT("with the Wall") : TEXT("alone")),
				  Kept, 0.0f, 0.001f);
		return Defender.AbilitySystem->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
	};
	TestEqual(TEXT("control: Iron Will alone charges 20 for the negated block"), FervourAfterABlock(false), 80.0f, 0.001f);
	TestEqual(TEXT("with The Unbreakable Wall as well it charges nothing"), FervourAfterABlock(true), 100.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEndExplosionsRowTest,
	"Cataclysm.StatExemption.AMovementSkillExplodesWhereItBeganAndWhereItArrivedForATenthOfItsHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEndExplosionsRowTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;

	// A LEAP OF 8 M WHOSE OWN BLOW REACHES 2 M AROUND WHERE IT LANDS, at (8 m, 0). Four enemies:
	//   0  2.8 m from where it began, at (0, 2.8 m)        outside the leap's own blow, inside the first explosion
	//   1  2.8 m from where it lands, at (8 m, 2.8 m)      outside the leap's own blow, inside the second explosion
	//   2  5 m from both, at (4 m, 3 m)                    outside everything
	//   3  2 m from where it lands, at (8 m, -2 m)         THE CONTROL ENEMY: it takes the leap's own blow
	const TArray<FVector> Four = {FVector(0.0f, 280.0f, 0.0f), FVector(800.0f, 280.0f, 0.0f),
		FVector(400.0f, 300.0f, 0.0f), FVector(800.0f, -200.0f, 0.0f)};
	const TCHAR* Leap = TEXT("Mode=Leap; Range=8; Radius=2");
	const FMovementRiderRun Plain = UseAMovementSkillAmong(Leap, MovementRiderTags,
		[](TMap<FName, FCataclysmStatInputs>&) {}, Four);
	const FMovementRiderRun Exploding = UseAMovementSkillAmong(Leap, MovementRiderTags,
		[](TMap<FName, FCataclysmStatInputs>& Inputs)
		{
			CarryFlat(Inputs, UCataclysmMovementSkill::ExplodesAtBothEndsStat, 1.0f);
		}, Four);
	if (!TestTrue(TEXT("set-up: both users leapt"), Plain.bUsed && Exploding.bUsed)
		|| !TestTrue(TEXT("set-up: the plain leap's own blow hurt the control enemy"), Plain.Lost[3] > 10.0f))
	{
		return false;
	}
	const float TheSkillsHit = Plain.Lost[3];

	// CONTROL: WITH NO ROW THE OTHER THREE LOSE NOTHING, so every loss below is the row's.
	TestEqual(TEXT("control: with no row the enemy near the start loses nothing"), Plain.Lost[0], 0.0f, 0.001f);
	TestEqual(TEXT("control: nor the enemy near the end"), Plain.Lost[1], 0.0f, 0.001f);
	TestEqual(TEXT("control: nor the enemy 5 m from both"), Plain.Lost[2], 0.0f, 0.001f);

	TestEqual(TEXT("the enemy within 3 m of the start loses a tenth of the skill's hit"),
			  Exploding.Lost[0], TheSkillsHit / 10.0f, 0.01f);
	TestEqual(TEXT("the enemy within 3 m of the end loses a tenth of the skill's hit"),
			  Exploding.Lost[1], TheSkillsHit / 10.0f, 0.01f);
	TestEqual(TEXT("the enemy 5 m from both loses nothing"), Exploding.Lost[2], 0.0f, 0.001f);
	TestEqual(TEXT("the enemy the leap struck loses that hit and a tenth of it"),
			  Exploding.Lost[3], TheSkillsHit * 1.1f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShotgunBothEndsTest,
	"Cataclysm.Shotgun.AnEnemyWithinReachOfBothEndsIsStruckByOneExplosionUnlessTheSkillCanShotgun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE SHOTGUN STAT, ruled 2026-12-05: a movement skill's two end explosions go off at the same moment, once it has
 * arrived, so they are one group and strike an enemy within reach of both once. Until that ruling such an enemy was
 * struck by each, deliberately. A skill holding `can_shotgun` strikes it with both.
 *
 * A LEAP OF 4 M WHOSE OWN BLOW REACHES 2 M AROUND WHERE IT LANDS, at (4 m, 0). Two enemies (a swinger's body is 34 cm,
 * so an explosion of 3 m reaches a centre within 3.34 m):
 *   0  at (2 m, 2.2 m): 2.97 m from each end, inside both explosions; 2.97 m from where it lands, outside its own blow
 *   1  at (4 m, -2 m):  THE CONTROL ENEMY, 2 m from where it lands and 4.47 m from where it began: the leap's own blow
 *                       and the end explosion, the same in every run
 * Four runs: no row; the explosions' row alone; that and a `can_shotgun` worn on every skill; that and one requiring
 * `Type.Projectile`, which a movement skill does not carry.
 */
bool FCataclysmShotgunBothEndsTest::RunTest(const FString&)
{
	using namespace CataclysmStatExemptionTest;
	const TArray<FVector> Two = {FVector(200.0f, 220.0f, 0.0f), FVector(400.0f, -200.0f, 0.0f)};
	const TCHAR* Leap = TEXT("Mode=Leap; Range=4; Radius=2");
	const FMovementRiderRun Plain = UseAMovementSkillAmong(Leap, MovementRiderTags,
		[](TMap<FName, FCataclysmStatInputs>&) {}, Two);
	const FMovementRiderRun Once = UseAMovementSkillAmong(Leap, MovementRiderTags,
		[](TMap<FName, FCataclysmStatInputs>& Inputs)
		{
			CarryFlat(Inputs, UCataclysmMovementSkill::ExplodesAtBothEndsStat, 1.0f);
		}, Two);
	const FMovementRiderRun Shotgun = UseAMovementSkillAmong(Leap, MovementRiderTags,
		[](TMap<FName, FCataclysmStatInputs>& Inputs)
		{
			CarryFlat(Inputs, UCataclysmMovementSkill::ExplodesAtBothEndsStat, 1.0f);
			CarryFlat(Inputs, UCataclysmSkillTemplate::CanShotgunStat, 1.0f);
		}, Two);
	const FMovementRiderRun ProjectilesOnly = UseAMovementSkillAmong(Leap, MovementRiderTags,
		[](TMap<FName, FCataclysmStatInputs>& Inputs)
		{
			CarryFlat(Inputs, UCataclysmMovementSkill::ExplodesAtBothEndsStat, 1.0f);
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = 1.0f;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Projectile"));
			Inputs.FindOrAdd(FName(UCataclysmSkillTemplate::CanShotgunStat)).Modifiers.Add(Row);
		}, Two);
	if (!TestTrue(TEXT("set-up: every user leapt"), Plain.bUsed && Once.bUsed && Shotgun.bUsed && ProjectilesOnly.bUsed)
		|| !TestTrue(TEXT("set-up: the plain leap's own blow hurt the control enemy"), Plain.Lost[1] > 10.0f))
	{
		return false;
	}
	const float TheSkillsHit = Plain.Lost[1];
	const float OneExplosion = TheSkillsHit / 10.0f;
	AddInfo(FString::Printf(TEXT("the skill's hit %.2f; the enemy in reach of both ends lost %.2f, %.2f and %.2f"),
							TheSkillsHit, Once.Lost[0], Shotgun.Lost[0], ProjectilesOnly.Lost[0]));

	TestEqual(TEXT("control: with no row the enemy between the ends loses nothing"), Plain.Lost[0], 0.0f, 0.001f);
	TestEqual(TEXT("control: the control enemy takes the hit and one explosion, with the row"), Once.Lost[1],
			  TheSkillsHit + OneExplosion, 0.01f);
	TestEqual(TEXT("control: and the same with the shotgun row"), Shotgun.Lost[1], TheSkillsHit + OneExplosion, 0.01f);
	TestEqual(TEXT("the enemy within reach of both ends is struck by one explosion"), Once.Lost[0], OneExplosion, 0.01f);
	TestEqual(TEXT("a skill that can shotgun strikes it with both"), Shotgun.Lost[0], OneExplosion * 2.0f, 0.01f);
	TestEqual(TEXT("a shotgun row requiring Type.Projectile does not reach a movement skill: struck by one"),
			  ProjectilesOnly.Lost[0], OneExplosion, 0.01f);
	return true;
}

// A RACK'S SECONDS BETWEEN THROWS ASK THE STAT LINE. Issue #2233, ruled 2026-10-23: "StatForSkill with SkillTags,
// falling back to the attribute, read once per rack." Until then `UCataclysmProjectileSkill::SecondsBetweenThrows`
// read the attack speed attribute, which is worked out with no state, so a row raising attack speed under a condition
// or by a scale never reached Butcher's Bill. THESE ARE THE REPRODUCTION: the first fails on the code before the fix at
// "below 30% health it throws at the raised rate".
//
// A REAL PLAYER CHARACTER, on the players' team, at the origin, and in the second test a creature of the monsters'
// team 3 m along +X for the rack to throw at. The player wears no gear: its attack speed attribute is set to 1 a
// second by hand, as the Cripple test above sets it, and its stat line is written whole with `SetStatInputs`, as
// `Cataclysm.BasicAttack.TheSwingRateIsAskedForRatherThanReadOffTheAttribute` writes its own.

namespace CataclysmRackStatLineTest
{
	/** Butcher's Bill's own shape with a half-second interval, so the figures below are round. */
	const TCHAR* const RackParams = TEXT("Range=10; Radius=1; Speed=2000; Count=30; Duration=10; Interval=0.5; "
										 "TargetMode=All; ScalesWithAttackSpeed=1");

	/** "While below 30% HP your attack speed is increased", at 100: one attack a second becomes two. */
	void WearTheLowLifeHaste(UCataclysmAbilitySystemComponent* System)
	{
		FCataclysmStatModifier Haste;
		Haste.Bucket = ECataclysmStatBucket::Increased;
		Haste.Source = ECataclysmModifierSource::Enchantment;
		Haste.Value = 100.0f;
		Haste.Condition = ECataclysmStatCondition::HealthBelowPercent;
		Haste.ConditionValue = 30.0f;

		TMap<FName, FCataclysmStatInputs> Lines;
		FCataclysmStatInputs& Line = Lines.FindOrAdd(FName(TEXT("attack_speed")));
		Line.Base = 1.0f;
		Line.Modifiers.Add(Haste);
		System->SetStatInputs(MoveTemp(Lines));
	}

	/** A player on its player state with a rack in its Heavy slot, attack speed 1 and pools to spare. */
	struct FRackHolder
	{
		explicit FRackHolder(UWorld* World)
		{
			Player = CataclysmStatExemptionTest::SpawnPotionHolder(World);
			System = Player
				? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player)) : nullptr;
			if (!System)
			{
				return;
			}
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 1.0f);

			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmProjectileSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/1, Player);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			Rack = Spec ? Cast<UCataclysmProjectileSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Rack)
			{
				Rack->SkillName = TEXT("Butcher's Bill");
				Rack->Params = UCataclysmSkillShapes::ParseParams(RackParams);
				Rack->SkillTags = UCataclysmSkillShapes::TagsFromCell(
					TEXT("Item.Weapon.Axe, Element.Demonic, Type.Projectile"));
			}
		}

		bool IsComplete() const { return Player && System && Rack; }

		void SetHealth(float Health) const
		{
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
		}

		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmProjectileSkill* Rack = nullptr;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRackRowRaisesTheRateTest,
	"Cataclysm.RackStatLine.AConditionedAttackSpeedRowThatHoldsShortensTheSecondsBetweenThrows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRackRowRaisesTheRateTest::RunTest(const FString&)
{
	using namespace CataclysmRackStatLineTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FRackHolder Holder(World);
	if (!TestTrue(TEXT("set-up: a player, its ability system and a rack in its Heavy slot"), Holder.IsComplete()))
	{
		return false;
	}

	// THE CONTROL, READ FIRST: with nothing recorded for the stat the attribute is the answer, at its own figure.
	const float Plain = Holder.Rack->SecondsBetweenThrows();
	if (!TestEqual(TEXT("control: with no stat line the rack keeps its stated half second at one attack a second"),
				   Plain, 0.5f, 0.001f))
	{
		return false;
	}

	WearTheLowLifeHaste(Holder.System);

	// THE CONDITION NOT HOLDING: at full health the row grants nothing and the interval is the plain one.
	TestEqual(TEXT("control: wearing the row at full health it throws at the unraised rate"),
			  Holder.Rack->SecondsBetweenThrows(), Plain, 0.001f);

	// THE CONDITION HOLDING: at a fifth of its health, one attack a second increased by 100 is two.
	Holder.SetHealth(200.0f);
	TestEqual(TEXT("below 30% health it throws at the raised rate, half the plain interval"),
			  Holder.Rack->SecondsBetweenThrows(), Plain / 2.0f, 0.001f);

	// AND THE ATTRIBUTE NEVER MOVED, so the raise came from the stat line and from nowhere else.
	TestEqual(TEXT("and the attack speed attribute is still one a second"),
			  Holder.System->GetNumericAttribute(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute()), 1.0f, 0.0001f);

	// AND BACK ABOVE IT, THE UNRAISED RATE AGAIN: the row is judged when asked, not once and kept.
	Holder.SetHealth(1000.0f);
	TestEqual(TEXT("back at full health it is asked for afresh and answers the unraised rate"),
			  Holder.Rack->SecondsBetweenThrows(), Plain, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRackKeepsItsStartingPaceTest,
	"Cataclysm.RackStatLine.ARackStartedWhileTheRowHoldsKeepsItsPaceWhenTheConditionStops",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Once per rack, as ruled. Two players, each in a world of its own, each wearing the low-life haste and each using
 * the rack with a creature 3 m away to throw at. THE CONTROL starts its rack at full health: one throw at once and
 * then one every half second. THE OTHER starts below 30% health, so every quarter second, and is put back to full
 * health 1.15 s in; its rack goes on throwing every quarter second until the reading.
 *
 * THE CLOCK IS RUN BY HAND and stopped between throws. The first throw goes as the rack starts, or when the swing
 * connects if an animation gives the throw a wind-up, so the clock is first run until it has gone. After it: 1.15 s
 * (a step of 0.05 s past 1.125), which is four quarter-second throws and two half-second ones; then 0.95 s more, to
 * 2.1 s, which is four and two more. A throw due at 2.25 s or 2.5 s is not yet thrown either way.
 */
bool FCataclysmRackKeepsItsStartingPaceTest::RunTest(const FString&)
{
	using namespace CataclysmRackStatLineTest;

	struct FRun
	{
		bool bComplete = false;
		float IntervalAtTheStart = 0.0f;
		float IntervalAskedAfterTheChange = 0.0f;
		int32 ThrowsAtTheChange = 0;
		int32 ThrowsAtTheEnd = 0;
	};

	const auto Run = [this](const TCHAR* Who, bool bStartBelow) -> FRun
	{
		FRun Read;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(*FString::Printf(TEXT("%s: set-up: a world"), Who), World))
		{
			return Read;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		FRackHolder Holder(World);
		ACataclysmEnemyCharacter* Target =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(300.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
		if (!TestTrue(*FString::Printf(TEXT("%s: set-up: a player with a rack"), Who), Holder.IsComplete())
			|| !TestNotNull(*FString::Printf(TEXT("%s: set-up: a creature to throw at"), Who), Target))
		{
			return Read;
		}
		Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Target->SetHealth(100000.0f);

		WearTheLowLifeHaste(Holder.System);
		Holder.SetHealth(bStartBelow ? 200.0f : 1000.0f);
		Read.IntervalAtTheStart = Holder.Rack->SecondsBetweenThrows();

		if (!TestTrue(*FString::Printf(TEXT("%s: set-up: the rack is used"), Who),
					  Holder.System->TryActivateAbility(Holder.Rack->GetCurrentAbilitySpecHandle(),
														/*bAllowRemoteActivation=*/false)))
		{
			return Read;
		}
		for (int32 Step = 0; Step < 60 && Holder.Rack->ThrowsMade < 1; ++Step)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		if (!TestEqual(*FString::Printf(TEXT("%s: set-up: the rack made its first throw"), Who),
					   Holder.Rack->ThrowsMade, 1)
			|| !TestTrue(*FString::Printf(TEXT("%s: set-up: and is still emptying"), Who), Holder.Rack->IsActive()))
		{
			return Read;
		}

		CataclysmTestWorld::RunClock(World, 1.125f);
		Read.ThrowsAtTheChange = Holder.Rack->ThrowsMade;

		// THE CONDITION STOPS: back to full health, partway through the rack.
		Holder.SetHealth(1000.0f);
		Read.IntervalAskedAfterTheChange = Holder.Rack->SecondsBetweenThrows();

		CataclysmTestWorld::RunClock(World, 0.95f);
		Read.ThrowsAtTheEnd = Holder.Rack->ThrowsMade;
		Read.bComplete = true;
		return Read;
	};

	const FRun Plain = Run(TEXT("control"), /*bStartBelow=*/false);
	const FRun Hasted = Run(TEXT("started below 30%"), /*bStartBelow=*/true);
	if (!Plain.bComplete || !Hasted.bComplete)
	{
		return false;
	}

	// THE CONTROL: started at full health, one every half second from the first.
	TestEqual(TEXT("control: a rack started at full health throws every half second"),
			  Plain.IntervalAtTheStart, 0.5f, 0.001f);
	TestEqual(TEXT("control: so 1.15 s after its first throw it has made three"), Plain.ThrowsAtTheChange, 3);
	TestEqual(TEXT("control: and 2.1 s after it, five"), Plain.ThrowsAtTheEnd, 5);

	// STARTED WHILE THE ROW HOLDS: every quarter second, and still every quarter second after the condition stopped.
	TestEqual(TEXT("a rack started below 30% health throws every quarter second"),
			  Hasted.IntervalAtTheStart, 0.25f, 0.001f);
	TestEqual(TEXT("so 1.15 s after its first throw it has made five"), Hasted.ThrowsAtTheChange, 5);
	TestEqual(TEXT("set-up: back at full health the stat line now answers the unraised half second"),
			  Hasted.IntervalAskedAfterTheChange, 0.5f, 0.001f);
	TestEqual(TEXT("and the rack keeps the pace it started at: nine throws 2.1 s after its first"),
			  Hasted.ThrowsAtTheEnd, 9);
	return true;
}

#endif  // WITH_AUTOMATION_TESTS
