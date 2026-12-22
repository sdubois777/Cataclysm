// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE CHANGES TO THE SABOTEUR'S PASSIVE TREE THE OWNER APPROVED ON 2026-12-21 ("saboteur changes look good to me."),
 * numbered as the page they approved numbers them. `docs/DECISIONS.md` holds the page's sentences, the owner's answers and
 * every figure chosen here as a judgement.
 *
 * EVERY ROW IS WRITTEN BY HAND, as the tree or the item would hand it over, so a test reads the rule and not the table;
 * what the generated table hands over has its own tests. THE TRAPS ARE THE WAR WEAPONS' OWN, read from the generated
 * weapon-skills table (Gut Wire, Proximity Mine), and placed directly. NOTHING WAITS ON A TICK: the world's clock is moved
 * by hand, and a trap's quarter-second step is called as the regeneration timer calls it. Helper types and functions are
 * named after the subject, so no unity build meets two of one name.
 */
namespace CataclysmSaboteurTreeEditTest
{
	/** Centimetres in a metre. */
	constexpr float TreeEditMetre = 100.0f;

	/** The seconds between two steps of a trap or a gadget, as `ACataclysmMinion::GadgetStep` is called in play. */
	constexpr float TreeEditStepSeconds = 0.25f;

	/** The health every creature here starts with: far more than any test takes from it. */
	constexpr float TreeEditCreatureHealth = 1000000.0f;

	/** The rows of the War dagger's two trap skills in the generated weapon-skills table. */
	const TCHAR* const TreeEditGutWire = TEXT("War_Dagger_Heavy");
	const TCHAR* const TreeEditProximityMine = TEXT("War_Dagger_Special");

	/** A world for one test, destroyed when the test ends. */
	struct FTreeEditWorld
	{
		FTreeEditWorld() : World(CataclysmTestWorld::MakeWorldThatHasBegunPlay()) {}
		~FTreeEditWorld()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}
		UWorld* World = nullptr;
	};

	/** One row of the player's, as `UCataclysmEquipmentComponent` would build it from the data. */
	struct FTreeEditRow
	{
		const TCHAR* Stat = nullptr;
		float Value = 0.0f;
		ECataclysmStatBucket Bucket = ECataclysmStatBucket::Flat;
		/** The row's one required tag, or null for none. */
		const TCHAR* RequiredTag = nullptr;
		ECataclysmStatCondition Condition = ECataclysmStatCondition::Always;
		float ConditionValue = 0.0f;
		/** What the value is paid for each of, `ScaleStep` of them at a time, or `Fixed` for once. */
		ECataclysmStatScale Scale = ECataclysmStatScale::Fixed;
		float ScaleStep = 0.0f;
	};

	/** A possessed player character with 100 attack damage, 10,000 health and a pool of 200 Fervour, holding no rows. */
	struct FTreeEditPlayer
	{
		FTreeEditPlayer(UWorld* World, const FVector& Where)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			System = State->GetCataclysmAbilitySystemComponent();
			Slots = Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			if (!System)
			{
				return;
			}
			Holds({});
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			Pool(200.0f, 0.0f);
		}

		bool IsUsable() const { return State && Character && System && Slots; }

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		/** A pool of `Maximum` Fervour, holding `Current`. */
		void Pool(float Maximum, float Current) const
		{
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), Maximum);
			Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Current);
		}

		/** What every trap and gadget of this player reserves now, extra reserves counted. */
		float Reserved() const { return UCataclysmCommand::ReservedFervourOf(Character); }

		/** REPLACES THE WHOLE STAT LINE with these rows. */
		void Holds(const TArray<FTreeEditRow>& Rows) const
		{
			TMap<FName, FCataclysmStatInputs> Stats;
			for (const FTreeEditRow& Each : Rows)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = Each.Bucket;
				Row.Source = ECataclysmModifierSource::PassiveKeystone;
				Row.Value = Each.Value;
				Row.Condition = Each.Condition;
				Row.ConditionValue = Each.ConditionValue;
				Row.Scale = Each.Scale;
				Row.ScaleStep = Each.ScaleStep;
				if (Each.RequiredTag)
				{
					Row.RequiredTags.AddTag(
						FGameplayTag::RequestGameplayTag(FName(Each.RequiredTag), /*ErrorIfNotFound=*/false));
				}
				FCataclysmStatInputs& Line = Stats.FindOrAdd(FName(Each.Stat));
				Line.Base = 0.0f;
				Line.Modifiers.Add(Row);
			}
			System->SetStatInputs(MoveTemp(Stats));
		}

		/** REPLACES THE WHOLE LIST OF ROW ACTIONS with these. */
		void Acts(TArray<FCataclysmPoolAction> Actions) const { System->SetPoolActions(MoveTemp(Actions)); }

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;
	};

	/** Reinforced Housing's first row, the reserve of a trap it keeps, with a point's worth taken off by `Less`. */
	TArray<FTreeEditRow> TreeEditReinforcedHousing(float Less = 0.0f)
	{
		TArray<FTreeEditRow> Rows;
		Rows.Add({ACataclysmMinion::TrapReuseFervourCostStat, 15.0f});
		if (Less > 0.0f)
		{
			Rows.Add({ACataclysmMinion::TrapReuseFervourCostLessStat, Less});
		}
		return Rows;
	}

	/**
	 * A row that arms (`bArms`) or sets off the player's other traps within `Metres` when one of them goes off, every one or
	 * the nearest alone: the shockwave enchantment's and Chain Reaction's.
	 */
	FCataclysmPoolAction TreeEditTrapsNearby(bool bArms, float Metres, bool bNearestOnly)
	{
		FCataclysmPoolAction Row;
		Row.Event = FName(TEXT("trap_triggered"));
		Row.Pool = FName(bArms ? UCataclysmAbilitySystemComponent::ArmTrapsNearbyAction
							   : UCataclysmAbilitySystemComponent::TriggerTrapsNearbyAction);
		Row.TriggerKey = FName(*FString::Printf(TEXT("SaboteurTreeEditTest:%s"), *Row.Pool.ToString()));
		Row.Percent = Metres;
		Row.bArmTrapsNearby = bArms;
		Row.bSetOffTrapsNearby = !bArms;
		Row.bNearestTrapOnly = bNearestOnly;
		return Row;
	}

	/** The trap of the trap skill `RowName` of the generated table, placed at `Where`, or null with the reason reported. */
	ACataclysmMinion* TreeEditTrap(FAutomationTestBase& Test, const FTreeEditPlayer& Player, const TCHAR* RowName,
								   const FVector& Where)
	{
		FCataclysmWeaponSkill Row;
		if (!UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(RowName), Row)
			|| !Row.Params.bPlacesTrap)
		{
			Test.AddError(FString::Printf(TEXT("set-up: %s is no trap skill of DT_WeaponSkills. It may be older than "
											   "game/Data/WeaponSkills.csv: run tools/generate_datatable_assets.py"),
										  RowName));
			return nullptr;
		}
		ACataclysmMinion* Made = ACataclysmMinion::PlaceRowTrap(Player.Character, Row, Where);
		if (!Made)
		{
			Test.AddError(FString::Printf(TEXT("set-up: no trap of %s was placed"), RowName));
		}
		return Made;
	}

	/** A creature of the monsters' side with no armour, evasion or block and an attack that deals nothing. */
	ACataclysmEnemyCharacter* TreeEditCreature(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetAttackDamage(0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), TreeEditCreatureHealth);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), TreeEditCreatureHealth);
		return Made;
	}

	/** Health `Creature` has lost since it was made. */
	float TreeEditTakenFrom(const ACataclysmEnemyCharacter* Creature)
	{
		const UAbilitySystemComponent* Its = Creature ? Creature->GetAbilitySystemComponent() : nullptr;
		return Its ? TreeEditCreatureHealth - Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
				   : -1.0f;
	}

	/** Move the world's clock forward by hand. No timer fires and nobody thinks. */
	void TreeEditPass(UWorld* World, float Seconds) { World->TimeSeconds += Seconds; }

	/** Run a trap's or a gadget's quarter-second step, as the regeneration timer calls it. */
	void TreeEditStep(ACataclysmMinion* Device)
	{
		if (IsValid(Device))
		{
			ACataclysmMinion::GadgetStep(Device);
		}
	}

	/** A Bolt Turret of `Player`'s at `Where`, standing until something destroys it, or null. */
	ACataclysmMinion* TreeEditTurret(const FTreeEditPlayer& Player, const FVector& Where)
	{
		return ACataclysmMinion::Spawn(Player.Character, Where, /*Lifetime=*/600.0f, /*bBurns=*/false, TEXT("BoltTurret"));
	}

	/** What `Turret`'s own blow takes from `Measure` now. */
	float TreeEditBlowOf(ACataclysmMinion* Turret, ACataclysmEnemyCharacter* Measure)
	{
		const float Before = TreeEditTakenFrom(Measure);
		Turret->AttackTarget(Measure);
		return TreeEditTakenFrom(Measure) - Before;
	}

	/** A skill placing machines, of these shape parameters, in the Special slot and free of its cooldown, or null. */
	UCataclysmDeployableSkill* TreeEditDeployable(const FTreeEditPlayer& Player, const TCHAR* ShapeParams)
	{
		const FGameplayTag Key = CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Special);
		TArray<FGameplayAbilitySpecHandle> Held;
		for (const FGameplayAbilitySpec& Each : Player.System->GetActivatableAbilities())
		{
			if (Each.GetDynamicSpecSourceTags().HasTagExact(Key))
			{
				Held.Add(Each.Handle);
			}
		}
		for (const FGameplayAbilitySpecHandle& Each : Held)
		{
			Player.System->ClearAbility(Each);
		}
		const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
			UCataclysmDeployableSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/1, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmDeployableSkill* Skill = Spec ? Cast<UCataclysmDeployableSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Skill)
		{
			Skill->SkillName = TEXT("Bolt Turret");
			Skill->Params = UCataclysmSkillShapes::ParseParams(ShapeParams);
			Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Deployable, Type.Minion"));
			Skill->CooldownOverride = 0.0f;
		}
		return Skill;
	}

	/** Seconds left of the Special slot's running cooldown, or nought with none running. */
	float TreeEditSpecialCooldownLeft(const FTreeEditPlayer& Player)
	{
		const FGameplayTagContainer Key(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Special));
		float Longest = 0.0f;
		for (const float Left : Player.System->GetActiveEffectsTimeRemaining(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(Key)))
		{
			Longest = FMath::Max(Longest, Left);
		}
		return Longest;
	}

	/** Whether a trap or a gadget is gone: destroyed, or on its way out. */
	bool TreeEditGone(const TWeakObjectPtr<ACataclysmMinion>& Device)
	{
		return !Device.IsValid() || Device->IsActorBeingDestroyed();
	}
}

#define CATACLYSM_SABOTEUR_TREE_EDIT_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// Line 13. Reinforced Housing: "It can trigger again only after 3 seconds"
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditKeptTrapWaitsTest,
	"Cataclysm.SaboteurTreeEdit.AKeptTrapWaitsThreeSecondsWhateverArmsItOrSetsItOff")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// TWO PLAYERS 200 M APART: the first keeps its traps by Reinforced Housing, the second by the enchantment "Triggered
	// traps have a chance to reset and rearm instead of being consumed" at 100. BOTH hold everything that used to bring a
	// kept trap back at once: ten times the arming speed, Chain Reaction (the nearest trap within 8 m goes off too) and the
	// shockwave enchantment (a trap going off arms every trap within 15 m). Each has two Gut Wires 6 m apart, an enemy a
	// metre from each, and a Proximity Mine 12 m south of the first wire, out of the chain's reach, with no enemy near.
	// ONLY THE FIRST WIRE IS STEPPED AT THE START: the chain sets off the second and the shockwave arms the mine, which are
	// the CONTROLS that both rows work here on a trap that is not waiting. THEN every quarter second for 2.75 seconds both
	// wires are stepped with their enemies beside them, and at one second everything that arms a trap or sets one off is
	// asked directly. At 3 seconds they go off again, the second by the chain once more.
	FTreeEditWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	const FTreeEditRow FastArming{ACataclysmMinion::TrapArmingSpeedStat, 900.0f, ECataclysmStatBucket::Increased,
								  TEXT("Type.Trap")};
	for (const bool bByTheTree : {true, false})
	{
		const TCHAR* const KeptBy = bByTheTree ? TEXT("Reinforced Housing") : TEXT("the rearm enchantment");
		const FVector Home(bByTheTree ? 0.0f : 200.0f * TreeEditMetre, 0.0f, 0.0f);
		const FTreeEditPlayer Player(World, Home);
		if (!TestTrue(TEXT("set-up: a possessed player with its parts"), Player.IsUsable()))
		{
			return false;
		}
		TArray<FTreeEditRow> Rows;
		if (bByTheTree)
		{
			Rows = TreeEditReinforcedHousing();
		}
		else
		{
			Rows.Add({ACataclysmMinion::TrapRearmChanceStat, 100.0f, ECataclysmStatBucket::Flat, TEXT("Type.Trap")});
		}
		Rows.Add(FastArming);
		Player.Holds(Rows);
		Player.Acts({TreeEditTrapsNearby(/*bArms=*/false, 8.0f, /*bNearestOnly=*/true),
					 TreeEditTrapsNearby(/*bArms=*/true, 15.0f, /*bNearestOnly=*/false)});

		const FVector FirstAt = Home + FVector(0.0f, 30.0f * TreeEditMetre, 0.0f);
		const FVector SecondAt = FirstAt + FVector(0.0f, 6.0f * TreeEditMetre, 0.0f);
		const FVector Beside(TreeEditMetre, 0.0f, 0.0f);
		ACataclysmMinion* First = TreeEditTrap(*this, Player, TreeEditGutWire, FirstAt);
		ACataclysmMinion* Second = TreeEditTrap(*this, Player, TreeEditGutWire, SecondAt);
		ACataclysmMinion* Mine = TreeEditTrap(*this, Player, TreeEditProximityMine,
											  FirstAt - FVector(0.0f, 12.0f * TreeEditMetre, 0.0f));
		ACataclysmEnemyCharacter* AtTheFirst = TreeEditCreature(World, FirstAt + Beside);
		if (!First || !Second || !Mine || !TestNotNull(TEXT("set-up: an enemy at the first wire"), AtTheFirst)
			|| !TestNotNull(TEXT("set-up: and one at the second"), TreeEditCreature(World, SecondAt + Beside))
			|| !TestTrue(TEXT("set-up: both wires are armed as they are placed"),
						 First->bSkillTrapArmed && Second->bSkillTrapArmed)
			|| !TestFalse(TEXT("set-up: and the mine is not"), Mine->bSkillTrapArmed))
		{
			return false;
		}
		const TWeakObjectPtr<ACataclysmMinion> FirstWatched(First);
		const TWeakObjectPtr<ACataclysmMinion> SecondWatched(Second);

		TreeEditStep(First);
		if (!TestFalse(*FString::Printf(TEXT("%s: the first wire stays after its trigger"), KeptBy),
					   TreeEditGone(FirstWatched))
			|| !TestFalse(*FString::Printf(TEXT("%s: and so does the second"), KeptBy), TreeEditGone(SecondWatched)))
		{
			return false;
		}
		TestEqual(*FString::Printf(TEXT("%s: the first wire went off"), KeptBy), First->SkillTrapTriggersMade, 1);
		TestEqual(*FString::Printf(TEXT("%s: control: Chain Reaction set off the second"), KeptBy),
				  Second->SkillTrapTriggersMade, 1);
		TestTrue(*FString::Printf(TEXT("%s: control: and the shockwave armed the mine"), KeptBy), Mine->bSkillTrapArmed);
		TestTrue(*FString::Printf(TEXT("%s: both wires wait"), KeptBy),
				 First->WaitsAfterATrigger() && Second->WaitsAfterATrigger());

		// 2.75 SECONDS OF STEPS, EACH WIRE WITH ITS ENEMY BESIDE IT.
		for (int32 Quarter = 1; Quarter <= 11; ++Quarter)
		{
			TreeEditPass(World, TreeEditStepSeconds);
			TreeEditStep(First);
			TreeEditStep(Second);
			if (Quarter != 4)
			{
				continue;
			}
			// AT ONE SECOND, WHAT ARMS A TRAP OR SETS ONE OFF, ASKED DIRECTLY.
			TestEqual(*FString::Printf(TEXT("%s: nothing that arms traps arms a waiting one"), KeptBy),
					  ACataclysmMinion::ArmSkillTrapsNear(Player.Character, FirstAt, 15.0f * TreeEditMetre,
														  /*bNearestOnly=*/false, /*Except=*/nullptr), 0);
			TestEqual(*FString::Printf(TEXT("%s: nothing that sets traps off, Cavalry Charge included, finds one"), KeptBy),
					  ACataclysmMinion::SetOffSkillTrapsNear(Player.Character, &FirstAt, 7.0f * TreeEditMetre,
															 /*bNearestOnly=*/false, /*Except=*/nullptr,
															 /*bEvenForADeadPlayer=*/false), 0);
			Player.System->QueueSkillTrapSetOff(First, /*bEvenForADeadPlayer=*/false);
			Player.System->DrainQueuedSkillTrapSetOffs();
			TestFalse(*FString::Printf(TEXT("%s: and a trigger asked of the wire itself is refused"), KeptBy),
					  First->TriggerSkillTrap(AtTheFirst));
		}
		TestEqual(*FString::Printf(TEXT("%s: 2.75 seconds after its trigger the first wire has gone off once"), KeptBy),
				  First->SkillTrapTriggersMade, 1);
		TestEqual(*FString::Printf(TEXT("%s: and the second once"), KeptBy), Second->SkillTrapTriggersMade, 1);

		// AND AT 3 SECONDS, THE FIRST BY ITS OWN STEP AND THE SECOND BY THE CHAIN.
		TreeEditPass(World, TreeEditStepSeconds);
		TreeEditStep(First);
		TestEqual(*FString::Printf(TEXT("%s: 3 seconds after its trigger the first wire goes off again"), KeptBy),
				  First->SkillTrapTriggersMade, 2);
		TestEqual(*FString::Printf(TEXT("%s: and sets off the second, whose wait is over too"), KeptBy),
				  Second->SkillTrapTriggersMade, 2);
	}
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditKeptTrapDamageTest,
	"Cataclysm.SaboteurTreeEdit.AKeptTrapGoesOffSevenTimesInTwentySecondsAndEachEarlierTriggerAddsAFifthUpToTwice")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// "Each earlier trigger gives it 20% more damage, up to 100% more": one Gut Wire kept by Reinforced Housing at 8 points
	// (15 less 8, and the 20% row), an enemy standing in it, and its 20 seconds walked in quarter seconds. It goes off at 0,
	// 3, 6, 9, 12, 15 and 18 seconds. READ FROM THE BLOWS THEMSELVES, what each trigger took against what the first took:
	// 1, 1.2, 1.4, 1.6, 1.8, 2 and 2. A Strike's blow lands as its cast starts, so this also reads that a blow is priced as
	// the trigger that struck it and not as the one before. THE CONTROL: the same wire of a player without the 20% row, whose
	// second trigger takes what its first took.
	FTreeEditWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	if (!TestNotNull(TEXT("set-up: the critical strike roll is pinned at 100"), NeverCritical.Variable))
	{
		return false;
	}
	const FVector PlainHome(200.0f * TreeEditMetre, 0.0f, 0.0f);
	const FTreeEditPlayer Player(World, FVector::ZeroVector);
	const FTreeEditPlayer Plain(World, PlainHome);
	if (!TestTrue(TEXT("set-up: two possessed players"), Player.IsUsable() && Plain.IsUsable()))
	{
		return false;
	}
	TArray<FTreeEditRow> Rows = TreeEditReinforcedHousing(/*Less=*/8.0f);
	Plain.Holds(Rows);
	Rows.Add({ACataclysmMinion::TrapReuseMorePercentStat, 20.0f});
	Player.Holds(Rows);

	const FVector North(0.0f, 30.0f * TreeEditMetre, 0.0f);
	const FVector Beside(TreeEditMetre, 0.0f, 0.0f);
	ACataclysmMinion* Wire = TreeEditTrap(*this, Player, TreeEditGutWire, North);
	ACataclysmMinion* PlainWire = TreeEditTrap(*this, Plain, TreeEditGutWire, PlainHome + North);
	const ACataclysmEnemyCharacter* Struck = TreeEditCreature(World, North + Beside);
	const ACataclysmEnemyCharacter* PlainStruck = TreeEditCreature(World, PlainHome + North + Beside);
	if (!Wire || !PlainWire || !TestTrue(TEXT("set-up: an enemy in each wire"), Struck && PlainStruck))
	{
		return false;
	}

	// WHAT EACH TRIGGER TOOK, from the health lost at each step.
	TArray<float> Took;
	TArray<float> PlainTook;
	float Before = 0.0f;
	float PlainBefore = 0.0f;
	for (int32 Quarter = 0; Quarter < 80; ++Quarter)
	{
		TreeEditStep(Wire);
		TreeEditStep(PlainWire);
		const float Now = TreeEditTakenFrom(Struck);
		if (Now > Before)
		{
			Took.Add(Now - Before);
			Before = Now;
		}
		const float PlainNow = TreeEditTakenFrom(PlainStruck);
		if (PlainNow > PlainBefore)
		{
			PlainTook.Add(PlainNow - PlainBefore);
			PlainBefore = PlainNow;
		}
		TreeEditPass(World, TreeEditStepSeconds);
	}
	TestEqual(TEXT("in its 20 seconds the wire goes off 7 times"), Wire->SkillTrapTriggersMade, 7);
	if (!TestEqual(TEXT("and strikes its enemy 7 times"), Took.Num(), 7)
		|| !TestEqual(TEXT("control: the plain wire strikes its own as often"), PlainTook.Num(), 7))
	{
		return false;
	}
	TestTrue(*FString::Printf(TEXT("set-up: the first trigger took something: %.2f"), Took[0]), Took[0] > 1.0f);
	TestEqual(TEXT("control: without the 20% row a second trigger takes what the first did"), PlainTook[1], PlainTook[0],
			  0.5f);
	TestEqual(TEXT("control: and both players' first triggers take the same"), Took[0], PlainTook[0], 0.5f);
	const float Expected[] = {1.0f, 1.2f, 1.4f, 1.6f, 1.8f, 2.0f, 2.0f};
	for (int32 Index = 0; Index < Took.Num(); ++Index)
	{
		TestEqual(*FString::Printf(TEXT("trigger %d takes %.1f times the first"), Index + 1, Expected[Index]),
				  Took[Index] / Took[0], Expected[Index], 0.005f);
	}
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditKeptTrapAmbushTest,
	"Cataclysm.SaboteurTreeEdit.TheSameEnemysSecondTriggerOfAKeptTrapIsNoLongerItsFirst")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// AMBUSH, "against enemies that have not yet triggered one of your traps", here 50% increased so it is plain, on a Gut
	// Wire that stays: its first trigger's blow on the enemy that set it off takes the 50%, and its second trigger's, 3
	// seconds later, does not, because by then that enemy has triggered one of the player's traps (the ruling of
	// 2026-11-25). READ FROM THE BLOWS: the first took half as much again as the second. Until 2026-12-21 the second blow,
	// struck before its trigger was counted, was read as the first trigger's and took the 50% too.
	FTreeEditWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	if (!TestNotNull(TEXT("set-up: the critical strike roll is pinned at 100"), NeverCritical.Variable))
	{
		return false;
	}
	const FTreeEditPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	TArray<FTreeEditRow> Rows = TreeEditReinforcedHousing();
	Rows.Add({TEXT("minion_damage"), 50.0f, ECataclysmStatBucket::Increased, TEXT("Type.Trap"),
			  ECataclysmStatCondition::TargetNotYetTriggeredYourTrap});
	Player.Holds(Rows);
	const FVector North(0.0f, 30.0f * TreeEditMetre, 0.0f);
	ACataclysmMinion* Wire = TreeEditTrap(*this, Player, TreeEditGutWire, North);
	const ACataclysmEnemyCharacter* Struck = TreeEditCreature(World, North + FVector(TreeEditMetre, 0.0f, 0.0f));
	if (!Wire || !TestNotNull(TEXT("set-up: an enemy in the wire"), Struck))
	{
		return false;
	}
	TreeEditStep(Wire);
	const float First = TreeEditTakenFrom(Struck);
	TreeEditPass(World, ACataclysmMinion::SkillTrapKeptSeconds);
	TreeEditStep(Wire);
	const float Second = TreeEditTakenFrom(Struck) - First;
	TestEqual(TEXT("set-up: the wire went off twice"), Wire->SkillTrapTriggersMade, 2);
	if (!TestTrue(*FString::Printf(TEXT("set-up: both blows took something: %.2f and %.2f"), First, Second),
				  First > 1.0f && Second > 1.0f))
	{
		return false;
	}
	TestEqual(TEXT("the first took the 50% and the second did not"), First / Second, 1.5f, 0.005f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditRingEndTest,
	"Cataclysm.SaboteurTreeEdit.TheEndOfDeathByAThousandCutsSpendsAMineStillWaiting")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// THE ONE EXCEPTION, "When the frenzy ends, any remaining mines detonate": a Proximity Mine kept by Reinforced Housing,
	// half a second into its 3 seconds. THE CONTROL: at that moment a trigger is refused. Then the ring's own call
	// (`GoOffWhereItStands`, which `UCataclysmSelfBuffSkill` makes for each mine left) sets it off and spends it.
	FTreeEditWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(Scope.World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Holds(TreeEditReinforcedHousing());
	ACataclysmMinion* Mine =
		TreeEditTrap(*this, Player, TreeEditProximityMine, FVector(0.0f, 30.0f * TreeEditMetre, 0.0f));
	if (!Mine || !TestTrue(TEXT("set-up: the mine goes off a first time"), Mine->TriggerSkillTrap(nullptr)))
	{
		return false;
	}
	const TWeakObjectPtr<ACataclysmMinion> Watched(Mine);
	if (!TestFalse(TEXT("set-up: and stays"), TreeEditGone(Watched)))
	{
		return false;
	}
	TestEqual(TEXT("set-up: reserving its 5 and 15 more"), Player.Reserved(), 20.0f, 0.001f);
	TreeEditPass(Scope.World, 0.5f);
	TestFalse(TEXT("control: half a second later a trigger is refused"), Mine->TriggerSkillTrap(nullptr));
	TestEqual(TEXT("control: it has gone off once"), Mine->SkillTrapTriggersMade, 1);
	TestTrue(TEXT("the ring's end sets it off all the same"), Mine->GoOffWhereItStands());
	TestTrue(TEXT("and spends it"), TreeEditGone(Watched));
	TestEqual(TEXT("so its player reserves nothing"), Player.Reserved(), 0.0f, 0.001f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditCounterfireTest,
	"Cataclysm.SaboteurTreeEdit.CounterfireIsAnsweredByTheNextNearestWhileTheNearestTrapWaits")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// COUNTERFIRE, one answer for every 2 devices, the nearest the attacker first, no more than once a second: four Gut Wires
	// 5, 10, 15 and 20 metres north of an attacker, kept by Reinforced Housing, with nobody in them. THE NEAREST HAS JUST
	// GONE OFF: an evaded blow is answered by the two after it, and the four are still counted as four. THE CONTROL: 3.25
	// seconds later all have stood out their wait, and the nearest two answer.
	FTreeEditWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	const FTreeEditPlayer Player(World, FVector(50.0f * TreeEditMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Attacker = TreeEditCreature(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player and an attacker"), Player.IsUsable() && Attacker))
	{
		return false;
	}
	Player.Holds(TreeEditReinforcedHousing());
	FCataclysmPoolAction Counterfire;
	Counterfire.Event = FName(TEXT("dodge"));
	Counterfire.Percent = 100.0f;
	Counterfire.EventValue = 2.0f;
	Counterfire.TriggerCooldownSeconds = 1.0f;
	Counterfire.bCounterfire = true;
	Counterfire.TriggerKey = FName(TEXT("SaboteurTreeEditTest:counterfire"));
	Player.Acts({Counterfire});

	ACataclysmMinion* Wires[4] = {};
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Wires[Index] = TreeEditTrap(*this, Player, TreeEditGutWire,
									FVector(0.0f, 5.0f * (Index + 1) * TreeEditMetre, 0.0f));
		if (!Wires[Index])
		{
			return false;
		}
	}
	if (!TestTrue(TEXT("set-up: the nearest wire goes off, and stays"),
				  Wires[0]->TriggerSkillTrap(nullptr) && !Wires[0]->IsActorBeingDestroyed()))
	{
		return false;
	}
	const auto Triggers = [&Wires]()
	{
		return FString::Printf(TEXT("%d %d %d %d"), Wires[0]->SkillTrapTriggersMade, Wires[1]->SkillTrapTriggersMade,
							   Wires[2]->SkillTrapTriggersMade, Wires[3]->SkillTrapTriggersMade);
	};
	Player.System->NoteEvaded(Attacker, /*bMelee=*/true);
	TestEqual(TEXT("the second and the third answer in place of the nearest, which waits"), Triggers(),
			  FString(TEXT("1 1 1 0")));
	TreeEditPass(World, ACataclysmMinion::SkillTrapKeptSeconds + 0.25f);
	Player.System->NoteEvaded(Attacker, /*bMelee=*/true);
	TestEqual(TEXT("control: with every wait over, the nearest two answer"), Triggers(), FString(TEXT("2 2 1 0")));
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditKeptTrapSaveTest,
	"Cataclysm.SaboteurTreeEdit.AKeptTrapComesBackFromASaveWithItsWaitItsTriggersAndItsOneReserve")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// A GUT WIRE KEPT BY REINFORCED HOUSING, gone off once a second ago, saved and put back. It comes back waiting the 2
	// seconds it had left, so nothing arms it; it knows it has gone off once; and when it goes off again it reserves nothing
	// more, because its one reserve came back with it. THE CONTROL: a wire that has not gone off comes back armed, ready,
	// reserving its 5 alone.
	FTreeEditWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	const FTreeEditPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Holds(TreeEditReinforcedHousing());
	const FVector At(0.0f, 30.0f * TreeEditMetre, 0.0f);
	ACataclysmMinion* Wire = TreeEditTrap(*this, Player, TreeEditGutWire, At);
	ACataclysmMinion* Fresh = TreeEditTrap(*this, Player, TreeEditGutWire, -At);
	if (!Wire || !Fresh || !TestTrue(TEXT("set-up: the wire goes off"), Wire->TriggerSkillTrap(nullptr)))
	{
		return false;
	}
	TreeEditPass(World, 1.0f);
	const FCataclysmSavedMinion Saved = FCataclysmSaveGather::MinionFrom(*Wire);
	const FCataclysmSavedMinion FreshSaved = FCataclysmSaveGather::MinionFrom(*Fresh);
	Wire->Destroy();
	Fresh->Destroy();
	TestEqual(TEXT("set-up: with both gone nothing is reserved"), Player.Reserved(), 0.0f, 0.001f);

	ACataclysmMinion* Back = FCataclysmSaveApply::MinionInto(*World, Saved, *Player.Character);
	ACataclysmMinion* FreshBack = FCataclysmSaveApply::MinionInto(*World, FreshSaved, *Player.Character);
	if (!TestNotNull(TEXT("the wire comes back"), Back) || !TestNotNull(TEXT("control: and the fresh one"), FreshBack))
	{
		return false;
	}
	TestTrue(TEXT("control: the wire that had not gone off is armed"), FreshBack->bSkillTrapArmed);
	TestEqual(TEXT("control: and has gone off no times"), FreshBack->SkillTrapTriggersMade, 0);
	TestEqual(TEXT("the other knows it has gone off once"), Back->SkillTrapTriggersMade, 1);
	TestTrue(TEXT("and still waits"), Back->WaitsAfterATrigger());
	TestEqual(TEXT("for the 2 seconds it had left"),
			  Back->SkillTrapArmsAtAgeSeconds - Back->GetGameTimeSinceCreation(), 2.0f, 0.01f);
	TestEqual(TEXT("so nothing arms it"),
			  ACataclysmMinion::ArmSkillTrapsNear(Player.Character, At, 5.0f * TreeEditMetre, /*bNearestOnly=*/false,
												  /*Except=*/nullptr), 0);
	TestEqual(TEXT("the two reserve 5 each and the kept one 15 more"), Player.Reserved(), 25.0f, 0.001f);
	TreeEditPass(World, 2.0f);
	TestTrue(TEXT("its wait over, it goes off again"), Back->TriggerSkillTrap(nullptr));
	TestEqual(TEXT("a second time"), Back->SkillTrapTriggersMade, 2);
	TestEqual(TEXT("and reserves nothing more"), Player.Reserved(), 25.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// Line 5: sixteen nodes that reached only one sort of trap or gadget. The gadget half: a Bolt Turret.
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditTurretsReadingsTest,
	"Cataclysm.SaboteurTreeEdit.OverchargeOverclockLastStandAndJuryRiggedReachABoltTurretsBlowAndItsFiringTime")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// FOUR ROWS, ONE AT A TIME, each asking what is held on the gadget itself: 10% damage for each Fervour of Overcharge,
	// 10% attack speed for each Fervour of Overclock, and 100% of both for Last Stand Protocol's five seconds and for a Jury
	// Rigged gadget below full health. THE MEASURE is the turret's blow and its firing time with no row held. THE CONTROL
	// for each: the same row on a second turret that holds nothing.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const FVector East(TreeEditMetre, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Measure = TreeEditCreature(In.World, East * 40.0f);
	ACataclysmMinion* Turret = Player.IsUsable() ? TreeEditTurret(Player, East * 5.0f) : nullptr;
	ACataclysmMinion* Plain = Player.IsUsable() ? TreeEditTurret(Player, East * 10.0f) : nullptr;
	if (!TestTrue(TEXT("set-up: a player, two Bolt Turrets and a creature"), Measure && Turret && Plain))
	{
		return false;
	}
	const float OneBlow = TreeEditBlowOf(Turret, Measure);
	const float OneInterval = UCataclysmCommand::AttackIntervalScaleFor(Turret, Measure);
	if (!TestTrue(*FString::Printf(TEXT("set-up: a blow of %.2f at %.2f of its interval"), OneBlow, OneInterval),
				  OneBlow > 0.0f && OneInterval > 0.0f))
	{
		return false;
	}
	const auto Damage = [](float Value, ECataclysmStatCondition Condition, float ConditionValue, ECataclysmStatScale Scale)
	{
		FTreeEditRow Row{TEXT("attack_damage"), Value, ECataclysmStatBucket::Increased, TEXT("Type.Gadget"), Condition,
						 ConditionValue};
		Row.Scale = Scale;
		Row.ScaleStep = Scale == ECataclysmStatScale::Fixed ? 0.0f : 1.0f;
		return Row;
	};
	const auto Speed = [&Damage](float Value, ECataclysmStatCondition Condition, float ConditionValue,
								 ECataclysmStatScale Scale)
	{
		FTreeEditRow Row = Damage(Value, Condition, ConditionValue, Scale);
		Row.Stat = TEXT("minion_attack_speed");
		return Row;
	};

	// OVERCHARGE: 4 Fervour on the turret, 40% more damage.
	Turret->EmpoweredFervour = 4.0f;
	Player.Holds({Damage(10.0f, ECataclysmStatCondition::Always, 0.0f, ECataclysmStatScale::PerFervourGadgetEmpowered)});
	TestEqual(TEXT("Overcharge: 4 Fervour at 10% each is 1.4 blows"), TreeEditBlowOf(Turret, Measure), 1.4f * OneBlow, 0.1f);
	TestEqual(TEXT("control: a turret holding none, one blow"), TreeEditBlowOf(Plain, Measure), OneBlow, 0.1f);

	// OVERCLOCK: 5 Fervour on the turret, 50% attack speed, so two thirds of the interval.
	Turret->OverclockFervourDrained = 5.0f;
	Player.Holds({Speed(10.0f, ECataclysmStatCondition::Always, 0.0f, ECataclysmStatScale::PerFervourGadgetOverclocked)});
	TestEqual(TEXT("Overclock: 5 Fervour at 10% each fires in two thirds of the time"),
			  UCataclysmCommand::AttackIntervalScaleFor(Turret, Measure), OneInterval / 1.5f, 0.001f);
	TestEqual(TEXT("control: a turret holding none, its own time"), UCataclysmCommand::AttackIntervalScaleFor(Plain, Measure),
			  OneInterval, 0.001f);

	// LAST STAND PROTOCOL: a turret fallen below a quarter a second ago, for five seconds.
	const ECataclysmStatCondition Fell = ECataclysmStatCondition::GadgetFellBelowQuarterWithinSeconds;
	Player.Holds({Damage(100.0f, Fell, 5.0f, ECataclysmStatScale::Fixed), Speed(100.0f, Fell, 5.0f, ECataclysmStatScale::Fixed)});
	Turret->FellBelowQuarterAtSeconds = In.World->GetTimeSeconds();
	TreeEditPass(In.World, 1.0f);
	TestEqual(TEXT("Last Stand Protocol: a second after the fall, two blows"), TreeEditBlowOf(Turret, Measure),
			  2.0f * OneBlow, 0.1f);
	TestEqual(TEXT("and half the time"), UCataclysmCommand::AttackIntervalScaleFor(Turret, Measure), OneInterval / 2.0f, 0.001f);
	TestEqual(TEXT("control: a turret that never fell, one blow"), TreeEditBlowOf(Plain, Measure), OneBlow, 0.1f);
	TreeEditPass(In.World, 5.0f);
	TestEqual(TEXT("control: six seconds after the fall, one blow"), TreeEditBlowOf(Turret, Measure), OneBlow, 0.1f);

	// JURY RIGGED: a turret kept from its destruction, while it is below full health.
	const ECataclysmStatCondition Kept = ECataclysmStatCondition::GadgetReprievedBelowFullHealth;
	Player.Holds({Damage(100.0f, Kept, 0.0f, ECataclysmStatScale::Fixed), Speed(100.0f, Kept, 0.0f, ECataclysmStatScale::Fixed)});
	Turret->bJuryRigged = true;
	UAbilitySystemComponent* Its = Turret->GetAbilitySystemComponent();
	const float Full = Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
	TestEqual(TEXT("Jury Rigged: at 1 health, two blows"), TreeEditBlowOf(Turret, Measure), 2.0f * OneBlow, 0.1f);
	TestEqual(TEXT("and half the time"), UCataclysmCommand::AttackIntervalScaleFor(Turret, Measure), OneInterval / 2.0f, 0.001f);
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Full);
	TestEqual(TEXT("control: at full health, one blow"), TreeEditBlowOf(Turret, Measure), OneBlow, 0.1f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditTurretsReserveTest,
	"Cataclysm.SaboteurTreeEdit.WhatLowersAGadgetsReserveLowersABoltTurretsAndLeavesASpikeTrapsAlone")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// BAG OF TRICKS' TWO ROWS AND EFFICIENT DESIGN'S, on a skill placing two Ballistas that reserve 20 each and three spike
	// traps that reserve 5 each, Iron Fortress's set. Half off what a gadget reserves takes 10 off each Ballista; half off
	// what a trap reserves takes 2.5 off each spike trap; each leaves the other kind alone. And 10% for each other gadget
	// standing, with two of them, takes 4 off each Ballista.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const UCataclysmDeployableSkill* Fortress = Player.IsUsable()
		? TreeEditDeployable(Player, TEXT("Duration=600; Minions=Ballista:2, SpikeTrap:3; FervourReserve=20; TrapFervourReserve=5"))
		: nullptr;
	if (!TestNotNull(TEXT("set-up: a skill placing Ballistas and spike traps"), Fortress))
	{
		return false;
	}
	const auto Both = [&](const TCHAR* When, float Ballista, float Spike)
	{
		TestEqual(*FString::Printf(TEXT("%s: a Ballista reserves %.1f"), When, Ballista),
				  Fortress->FervourReserveOfKind(Player.Character, TEXT("Ballista")), Ballista, 0.01f);
		TestEqual(*FString::Printf(TEXT("%s: a spike trap reserves %.1f"), When, Spike),
				  Fortress->FervourReserveOfKind(Player.Character, TEXT("SpikeTrap")), Spike, 0.01f);
		TestEqual(*FString::Printf(TEXT("%s: the set of five reserves %.1f"), When, 2.0f * Ballista + 3.0f * Spike),
				  Fortress->FervourReserveOfSet(Player.Character), 2.0f * Ballista + 3.0f * Spike, 0.01f);
	};
	Both(TEXT("control: with no row held"), 20.0f, 5.0f);
	const TCHAR* const Less = UCataclysmCommand::MinionReservePercentLessStat;
	Player.Holds({{Less, 50.0f, ECataclysmStatBucket::Flat, TEXT("Type.Gadget")}});
	Both(TEXT("half off a gadget's"), 10.0f, 5.0f);
	Player.Holds({{Less, 50.0f, ECataclysmStatBucket::Flat, TEXT("Type.Trap")}});
	Both(TEXT("half off a trap's"), 20.0f, 2.5f);

	const FVector East(TreeEditMetre, 0.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: two turrets standing"), TreeEditTurret(Player, East * 5.0f) && TreeEditTurret(Player, East * 10.0f)))
	{
		return false;
	}
	FTreeEditRow PerOther{Less, 10.0f, ECataclysmStatBucket::Flat, TEXT("Type.Gadget")};
	PerOther.Scale = ECataclysmStatScale::PerGadgetActive;
	PerOther.ScaleStep = 1.0f;
	Player.Holds({PerOther});
	Both(TEXT("10% for each of two gadgets standing"), 16.0f, 5.0f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditTurretsShotsTest,
	"Cataclysm.SaboteurTreeEdit.ABoltTurretFiresForSynchronizedAndCoordinatedStrikeAndAnEffigyIsPassedOver")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// TWO BOLT TURRETS, 5 and 10 metres from the player, and an Effigy 1 metre away, which attacks nothing. SYNCHRONIZED'S
	// ROW, no more than once a second: a Proximity Mine set off by hand is answered by the nearest turret to the mine with
	// one blow at the creature that set it off; a second mine at once by none; one a second later by one again. THE CONTROL
	// is the mine's own blow, measured with no row held. COORDINATED STRIKE'S ROW at 24%, once every 3 seconds: a hit on a
	// creature is answered by the nearest turret with 1.24 blows, and with the row for every gadget by both.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const FVector East(TreeEditMetre, 0.0f, 0.0f);
	const FVector North(0.0f, TreeEditMetre, 0.0f);
	ACataclysmEnemyCharacter* Creature = TreeEditCreature(In.World, North * 20.0f);
	ACataclysmMinion* Near = Player.IsUsable() ? TreeEditTurret(Player, East * 5.0f) : nullptr;
	ACataclysmMinion* Far = Player.IsUsable() ? TreeEditTurret(Player, East * 10.0f) : nullptr;
	ACataclysmMinion* Effigy = Player.IsUsable()
		? ACataclysmMinion::Spawn(Player.Character, East * -1.0f, /*Lifetime=*/600.0f, /*bBurns=*/false, TEXT("Effigy"))
		: nullptr;
	if (!TestTrue(TEXT("set-up: a player, a creature, two turrets and an Effigy"), Creature && Near && Far && Effigy))
	{
		return false;
	}
	TestTrue(TEXT("a Bolt Turret can fire a shot"), Near->CanFireAShot());
	TestFalse(TEXT("an Effigy, which has no blow, cannot"), Effigy->CanFireAShot());
	TestEqual(TEXT("so the nearest that can is the nearer turret"),
			  ACataclysmMinion::GadgetThatCanFireNearestTo(Player.Character, FVector::ZeroVector, 0.0f), Near);
	const float OneBlow = TreeEditBlowOf(Near, Creature);

	const auto MineSetOff = [&]()
	{
		ACataclysmMinion* Mine = TreeEditTrap(*this, Player, TreeEditProximityMine, North * 18.5f);
		const float Before = TreeEditTakenFrom(Creature);
		if (Mine)
		{
			Mine->TriggerSkillTrap(Creature);
		}
		return TreeEditTakenFrom(Creature) - Before;
	};
	const float MineAlone = MineSetOff();
	if (!TestTrue(*FString::Printf(TEXT("set-up: a turret's blow of %.2f and a mine's of %.2f"), OneBlow, MineAlone),
				  OneBlow > 0.0f && MineAlone > 0.0f))
	{
		return false;
	}

	FCataclysmPoolAction Synchronized;
	Synchronized.Event = FName(TEXT("trap_triggered"));
	Synchronized.TriggerKey = FName(TEXT("SaboteurTreeEditTest:synchronized"));
	Synchronized.Percent = 100.0f;
	Synchronized.TriggerCooldownSeconds = 1.0f;
	Synchronized.bGadgetFiresAtTrapEnemy = true;
	Player.Acts({Synchronized});
	TestEqual(TEXT("Synchronized: the mine and one turret's blow"), MineSetOff(), MineAlone + OneBlow, 0.1f);
	TestEqual(TEXT("a second mine at once: the mine alone"), MineSetOff(), MineAlone, 0.1f);
	TreeEditPass(In.World, 1.1f);
	TestEqual(TEXT("one a second later: one blow again"), MineSetOff(), MineAlone + OneBlow, 0.1f);

	FCataclysmPoolAction Coordinated;
	Coordinated.Event = FName(TEXT("hit_dealt"));
	Coordinated.TriggerKey = FName(TEXT("SaboteurTreeEditTest:coordinated"));
	Coordinated.Percent = 24.0f;
	Coordinated.TriggerCooldownSeconds = 3.0f;
	Coordinated.bGadgetsAttackHitEnemy = true;
	Player.Acts({Coordinated});
	const auto PlayerHits = [&]()
	{
		const float Before = TreeEditTakenFrom(Creature);
		const FGameplayTagContainer OwnBlow;
		Player.System->ActOnEvent(FName(TEXT("hit_dealt")), &OwnBlow, /*EventAmount=*/1.0f, /*bLanded=*/true, Creature);
		return TreeEditTakenFrom(Creature) - Before;
	};
	TestEqual(TEXT("Coordinated Strike: 1.24 blows of the nearest turret"), PlayerHits(), 1.24f * OneBlow, 0.1f);
	TreeEditPass(In.World, 2.0f);
	TestEqual(TEXT("a hit two seconds later: none"), PlayerHits(), 0.0f, 0.01f);
	TreeEditPass(In.World, 1.1f);
	Player.Holds({{ACataclysmMinion::CoordinatedStrikeAllGadgetsStat, 1.0f}});
	TestEqual(TEXT("three seconds after the first, for every gadget: 1.24 blows of each turret"), PlayerHits(),
			  2.0f * 1.24f * OneBlow, 0.2f);
	TestEqual(TEXT("control: a turret's own blow is what it was"), TreeEditBlowOf(Near, Creature), OneBlow, 0.1f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditTurretsPowerSurgeTest,
	"Cataclysm.SaboteurTreeEdit.PowerSurgeDischargesABoltTurretAtEveryEnemyInItsReachForTwoFifthsOfItsBlow")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// A CHARGE EVERY 5 SECONDS AND A DISCHARGE AT THE FIFTH: a turret with two creatures within its 10 metres and one 30
	// metres away. After 24.75 seconds of steps nothing is discharged; at 25 each of the two loses two fifths of a blow and
	// the third nothing. THE CONTROL: the same steps with Power Surge not held.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const FVector East(TreeEditMetre, 0.0f, 0.0f);
	const FVector North(0.0f, TreeEditMetre, 0.0f);
	ACataclysmMinion* Turret = Player.IsUsable() ? TreeEditTurret(Player, North * 20.0f) : nullptr;
	ACataclysmEnemyCharacter* First = TreeEditCreature(In.World, North * 20.0f + East * 4.0f);
	ACataclysmEnemyCharacter* Second = TreeEditCreature(In.World, North * 20.0f - East * 6.0f);
	ACataclysmEnemyCharacter* Outside = TreeEditCreature(In.World, North * 50.0f);
	if (!TestTrue(TEXT("set-up: a turret and three creatures"), Turret && First && Second && Outside))
	{
		return false;
	}
	const float OneBlow = TreeEditBlowOf(Turret, First);
	const auto Steps = [&](int32 Count)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			TreeEditPass(In.World, TreeEditStepSeconds);
			Turret->StepGadgetReadings(TreeEditStepSeconds);
		}
	};
	const float FirstBefore = TreeEditTakenFrom(First);
	Steps(100);
	TestEqual(TEXT("control: without Power Surge 25 seconds discharge nothing"), TreeEditTakenFrom(First), FirstBefore, 0.01f);

	Player.Holds({{ACataclysmMinion::GadgetPowerSurgeStat, 1.0f}});
	Steps(99);
	TestEqual(TEXT("24.75 seconds with it: nothing yet"), TreeEditTakenFrom(First), FirstBefore, 0.01f);
	Steps(1);
	TestEqual(TEXT("at 25 the first creature loses two fifths of a blow"), TreeEditTakenFrom(First) - FirstBefore,
			  0.4f * OneBlow, 0.1f);
	TestEqual(TEXT("and the second as much"), TreeEditTakenFrom(Second), 0.4f * OneBlow, 0.1f);
	TestEqual(TEXT("and one out of its reach nothing"), TreeEditTakenFrom(Outside), 0.0f, 0.01f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditTurretsMoveTest,
	"Cataclysm.SaboteurTreeEdit.ScrapAndRebuildBringsABoltTurretsMoveSoonerAndNotTheCooldownItsPlacingBegan")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// A POOL OF 5 AND A TURRET RESERVING 5, with a 10-second cooldown. Placing it begins the cooldown, and 4 seconds of
	// Scrap and Rebuild are then held for the next move and take nothing off it (THE CONTROL). With that cooldown over, a
	// second use has no room and moves the turret: its cooldown is 6 seconds, the held 4 taken off, and nothing is held any
	// more. A gadget destroyed while it runs takes 4 more off it at once; a third time ends it.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	UCataclysmDeployableSkill* Skill = Player.IsUsable()
		? TreeEditDeployable(Player, TEXT("Duration=600; Minions=BoltTurret:1; FervourReserve=5"))
		: nullptr;
	if (!TestNotNull(TEXT("set-up: a Bolt Turret's skill"), Skill))
	{
		return false;
	}
	Player.Pool(5.0f, 5.0f);
	Skill->CooldownOverride = 10.0f;
	const auto Uses = [&]() { return Player.System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), false); };
	Uses();
	const float Placing = TreeEditSpecialCooldownLeft(Player);
	if (!TestTrue(*FString::Printf(TEXT("set-up: placing it begins its cooldown: %.2f s"), Placing), Placing > 5.0f)
		|| !TestEqual(TEXT("set-up: by a placing and no move"), Skill->GadgetsMovedForWantOfRoom, 0))
	{
		return false;
	}
	Player.System->CutNextGadgetMoveCooldown(4.0f);
	TestEqual(TEXT("control: the cooldown its placing began is as it was"), TreeEditSpecialCooldownLeft(Player), Placing, 0.05f);
	TestEqual(TEXT("and the 4 seconds are held"), Player.System->PendingGadgetMoveCooldownCut, 4.0f, 0.001f);

	Player.System->RemoveActiveEffectsWithGrantedTags(
		FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Special)));
	Player.Character->SetActorLocation(FVector(30.0f * TreeEditMetre, 0.0f, 0.0f), /*bSweep=*/false, nullptr,
									   ETeleportType::TeleportPhysics);
	Uses();
	TestEqual(TEXT("with no room the next use moves the turret"), Skill->GadgetsMovedForWantOfRoom, 1);
	TestEqual(TEXT("and its cooldown is the held 4 seconds shorter"), TreeEditSpecialCooldownLeft(Player), Placing - 4.0f, 0.05f);
	TestEqual(TEXT("with nothing held any more"), Player.System->PendingGadgetMoveCooldownCut, 0.0f, 0.001f);

	Player.System->CutNextGadgetMoveCooldown(4.0f);
	TestEqual(TEXT("a gadget destroyed while it runs takes 4 more off it"), TreeEditSpecialCooldownLeft(Player),
			  Placing - 8.0f, 0.05f);
	Player.System->CutNextGadgetMoveCooldown(4.0f);
	TestEqual(TEXT("and one more ends it"), TreeEditSpecialCooldownLeft(Player), 0.0f, 0.001f);
	TestEqual(TEXT("with nothing held for the next"), Player.System->PendingGadgetMoveCooldownCut, 0.0f, 0.001f);
	return true;
}

#undef CATACLYSM_SABOTEUR_TREE_EDIT_TEST

#endif // WITH_DEV_AUTOMATION_TESTS
