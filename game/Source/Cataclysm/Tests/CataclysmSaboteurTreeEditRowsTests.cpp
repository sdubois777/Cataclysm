// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "TimerManager.h"

/**
 * THE SABOTEUR'S PASSIVE TREE AS THE OWNER APPROVED IT ON 2026-12-21, READ FROM THE GENERATED TABLE. The rules these rows
 * use have tests of their own, with rows written by hand (`Cataclysm.SaboteurTreeEdit.`), and the arming nodes are read in
 * `Cataclysm.SaboteurTrapTiming.`. Here each node whose rows changed is given points, as the tree gives them.
 *
 * THE FIRST TWO TESTS READ FIGURES: a stat row judged at a moment written here, and a row action as a level 100 War player
 * is handed it. THE LAST TWO PLAY: that player takes the nodes, and their traps and gadgets are measured. NOTHING WAITS ON
 * A TICK: the world's clock is moved by hand. Helper types and functions are named after the subject, so no unity build
 * meets two of one name.
 */
namespace CataclysmSaboteurTreeEditRowsTest
{
	/** Centimetres in a metre. */
	constexpr float TreeEditRowsMetre = 100.0f;

	/** The health every creature here starts with: far more than any test takes from it. */
	constexpr float TreeEditRowsCreatureHealth = 1000000.0f;

	/** The nodes, each of the generated table. */
	const TCHAR* const RowsNodeSaturation = TEXT("Saboteur_basic_trap_qty_003");
	const TCHAR* const RowsNodeOverwhelmingPresence = TEXT("Saboteur_keystone_trap_qty");
	const TCHAR* const RowsNodeMechanicalFamiliar = TEXT("Saboteur_keystone_gadget_deep_001");
	const TCHAR* const RowsNodeArmyOfOne = TEXT("Saboteur_keystone_gadget_deep_002");
	const TCHAR* const RowsNodeSymbiosis = TEXT("Saboteur_basic_gadget_sus_004");
	const TCHAR* const RowsNodePersistentSystems = TEXT("Saboteur_basic_gadget_sus_002");
	const TCHAR* const RowsNodeCoordinatedStrike = TEXT("Saboteur_basic_gadget_deep_002");
	const TCHAR* const RowsNodeSynchronized = TEXT("Saboteur_basic_gadget_mid_003");
	const TCHAR* const RowsNodeEfficientDesign = TEXT("Saboteur_basic_gadget_stem_003");
	const TCHAR* const RowsNodeVolatileCasing = TEXT("Saboteur_basic_trap_stem_003");
	const TCHAR* const RowsNodePressureSensitive = TEXT("Saboteur_basic_trap_mid_001");
	const TCHAR* const RowsNodeSteadyPower = TEXT("Saboteur_basic_gadget_sus_001");
	const TCHAR* const RowsNodeVolatileMixture = TEXT("Saboteur_basic_trunk_007");
	const TCHAR* const RowsNodeDeathGround = TEXT("Saboteur_basic_trap_deep_002");
	const TCHAR* const RowsNodeReinforcedFrame = TEXT("Saboteur_basic_gadget_stem_002");
	const TCHAR* const RowsNodeTinkerer = TEXT("Saboteur_basic_trunk_008");
	const TCHAR* const RowsNodeFieldEngineer = TEXT("Saboteur_basic_gadget_stem_001");
	const TCHAR* const RowsNodeCombatEngineer = TEXT("Saboteur_basic_gadget_deep_001");
	const TCHAR* const RowsNodeTrapsmith = TEXT("Saboteur_basic_trap_stem_001");
	const TCHAR* const RowsNodeSecondOath = TEXT("Saboteur_capstone_50");
	const TCHAR* const RowsNodeFinalOath = TEXT("Saboteur_capstone_200");

	/** A world for one test, destroyed when the test ends. */
	struct FTreeEditRowsWorld
	{
		FTreeEditRowsWorld() : World(CataclysmTestWorld::MakeWorldThatHasBegunPlay()) {}
		~FTreeEditRowsWorld()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}
		UWorld* World = nullptr;
	};

	/**
	 * The generated node and effect tables. False, with the command that makes them, when one is missing or the effect table
	 * is older than the CSV: Saturation's action is one no earlier table held.
	 */
	bool TreeEditRowsTables(FAutomationTestBase& Test, const UDataTable*& Nodes, const UDataTable*& Effects)
	{
		Nodes = UCataclysmPassiveTree::LoadNodeTable();
		Effects = UCataclysmPassiveTree::LoadEffectTable();
		if (!Test.TestNotNull(TEXT("set-up: the node table loads"), Nodes)
			|| !Test.TestNotNull(TEXT("set-up: the effect table loads"), Effects))
		{
			return false;
		}
		for (const FCataclysmPassiveEffectRow* Row : UCataclysmPassiveTree::EffectsFor(Effects, FName(RowsNodeSaturation)))
		{
			if (Row && Row->Action == TEXT("copy_last_trap"))
			{
				return true;
			}
		}
		Test.AddError(TEXT("DT_PassiveEffects holds no copy_last_trap for Saturation. If game/Data/PassiveEffects.csv has it, "
						   "the asset is older than the CSV: run  python tools/run_editor_python.py "
						   "tools/generate_datatable_assets.py"));
		return false;
	}

	/** One node taken: its points and, for an oath, the option chosen. */
	struct FTreeEditRowsPick
	{
		const TCHAR* Node = nullptr;
		int32 Points = 0;
		int32 Option = 0;
	};

	/** A possessed level 100 War player. */
	struct FTreeEditRowsPlayer
	{
		FTreeEditRowsPlayer(UWorld* World, const FVector& Where)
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
			Equipment = Character->GetEquipment();
			Slots = Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			System = State->GetCataclysmAbilitySystemComponent();
			State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("War")));
			State->SetLevelAndExperience(100, 0);
		}

		bool IsUsable() const { return State && Character && Equipment && Slots && System; }

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		/**
		 * THE WHOLE TREE IS THESE PICKS, refreshed as the game refreshes it, and then 100 attack damage, 10,000 health and an
		 * empty pool whose maximum with every row counted is `Maximum`. False when it is not.
		 */
		bool Takes(FAutomationTestBase& Test, const TArray<FTreeEditRowsPick>& Picks, float Maximum = 200.0f) const
		{
			FCataclysmPassiveAllocation Allocation;
			for (const FTreeEditRowsPick& Each : Picks)
			{
				Allocation.Add(FName(Each.Node), Each.Points);
				if (Each.Option > 0)
				{
					Allocation.SetChosenOption(FName(Each.Node), Each.Option);
				}
			}
			State->SetPassiveAllocation(Allocation, TArray<FName>());
			Equipment->RefreshAttributes(System);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), Maximum);
			Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);
			return Test.TestEqual(TEXT("set-up: the pool's maximum with its rows is the one set"),
								  System->MaximumClassResource(), Maximum, 0.001f);
		}

		/** What every trap and gadget of this player reserves now. */
		float Reserved() const { return UCataclysmCommand::ReservedFervourOf(Character); }

		/** The increases on this player's movement speed now, in percent. */
		float MovementSpeedIncreases() const
		{
			return 100.0f * System->IncreasesForStat(FName(TEXT("movement_speed")), FGameplayTagContainer());
		}

		/**
		 * ONLY THESE LINES OF THE TREE'S, and beside them the row that makes the Heavy slot's skill a gadget's. An enchantment
		 * gives that row and no node does, and a gadget casts the skill only while it is held.
		 */
		void KeepsOnlyWithAGadgetsHeavySkill(const TArray<const TCHAR*>& Kept) const
		{
			TMap<FName, FCataclysmStatInputs> Lines;
			for (const TCHAR* Stat : Kept)
			{
				if (const FCataclysmStatInputs* Line = System->GetStatInputs(FName(Stat)))
				{
					Lines.Add(FName(Stat), *Line);
				}
			}
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::PassiveKeystone;
			Row.Value = 1.0f;
			Row.RequiredTags.AddTag(
				FGameplayTag::RequestGameplayTag(FName(TEXT("Slot.Heavy")), /*ErrorIfNotFound=*/false));
			FCataclysmStatInputs& Flag = Lines.Add(FName(UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat));
			Flag.Base = 0.0f;
			Flag.Modifiers.Add(Row);
			System->SetStatInputs(MoveTemp(Lines));
		}

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** A creature of the monsters' side with no armour, evasion or block and an attack that deals nothing, or null. */
	ACataclysmEnemyCharacter* TreeEditRowsCreature(UWorld* World, const FVector& Where)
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
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), TreeEditRowsCreatureHealth);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), TreeEditRowsCreatureHealth);
		return Made;
	}

	/** What `Act` takes from `Measure`. */
	float TreeEditRowsTakenBy(const ACataclysmEnemyCharacter* Measure, TFunctionRef<void()> Act)
	{
		const UAbilitySystemComponent* Its = Measure->GetAbilitySystemComponent();
		const float Before = Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		Act();
		return Before - Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	}

	/** Move the world's clock forward by hand. No timer fires and nobody thinks. */
	void TreeEditRowsPass(UWorld* World, float Seconds) { World->TimeSeconds += Seconds; }

	/** A Gut Wire of `Player`'s at `Where`, the War dagger's trap, or null when it was not placed. */
	ACataclysmMinion* TreeEditRowsWire(FAutomationTestBase& Test, const FTreeEditRowsPlayer& Player, const FVector& Where)
	{
		FCataclysmWeaponSkill Row;
		if (!UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(TEXT("War_Dagger_Heavy")),
												Row)
			|| !Row.Params.bPlacesTrap)
		{
			Test.AddError(TEXT("set-up: War_Dagger_Heavy is no trap skill of DT_WeaponSkills. It may be older than "
							   "game/Data/WeaponSkills.csv: run tools/generate_datatable_assets.py"));
			return nullptr;
		}
		return ACataclysmMinion::PlaceRowTrap(Player.Character, Row, Where);
	}

	/** Every trap of `Player`'s goes, without going off. */
	void TreeEditRowsClearTraps(const FTreeEditRowsPlayer& Player)
	{
		for (ACataclysmMinion* Each : ACataclysmMinion::TrapsStandingOf(Player.Character))
		{
			Each->Destroy();
		}
	}

	/** The moment a stat row is judged at. */
	struct FTreeEditRowsMoment
	{
		/** The seconds the gadget asking has stood, or -1 with none asking. */
		float GadgetsAge = -1.0f;
		int32 Traps = 0;
		int32 Gadgets = 0;
		/** The Fervour held of a maximum of 100. */
		float Fervour = 0.0f;
		bool bEnemyIsSlowed = false;
	};

	/** One figure a node gives at some points and one moment. */
	struct FTreeEditRowsFigure
	{
		const TCHAR* Node = nullptr;
		int32 Points = 0;
		const TCHAR* Stat = nullptr;
		/** The one tag the stat is asked with, or an empty string for none. */
		const TCHAR* Tag = TEXT("");
		float Expected = 0.0f;
		FTreeEditRowsMoment At;
	};

	/** What the generated rows of one node come to for that figure: its flat sum or its increases, never both here. */
	float TreeEditRowsGiven(const UDataTable* Nodes, const UDataTable* Effects, const FTreeEditRowsFigure& Asked)
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(Asked.Node), Asked.Points);
		const TMap<FName, TArray<FCataclysmStatModifier>> Granted =
			UCataclysmPassiveTree::ModifiersFor(Allocation, Nodes, Effects, {FName(TEXT("War"))});
		const TArray<FCataclysmStatModifier>* Rows = Granted.Find(FName(Asked.Stat));
		if (!Rows)
		{
			return 0.0f;
		}
		FGameplayTagContainer Tags;
		if (*Asked.Tag)
		{
			Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(Asked.Tag), /*ErrorIfNotFound=*/false));
		}
		FCataclysmStatConditions State;
		State.MinionSecondsActive = Asked.At.GadgetsAge;
		State.TrapsActive = Asked.At.Traps;
		State.GadgetsActive = Asked.At.Gadgets;
		State.ClassResourceHeld = Asked.At.Fervour;
		State.ClassResourceMaximum = 100.0f;
		if (Asked.At.bEnemyIsSlowed)
		{
			State.TargetDebuffs.AddTag(UCataclysmDebuffs::CrippleTag());
		}
		const FCataclysmStatBreakdown Made = UCataclysmStatPipeline::Evaluate(0.0f, *Rows, Tags, State);
		return Made.Flat + Made.SumOfIncreases;
	}

	/** One row action a node hands over. */
	struct FTreeEditRowsAction
	{
		FTreeEditRowsPick Pick;
		const TCHAR* Event = nullptr;
		bool FCataclysmPoolAction::* Does = nullptr;
		float Percent = 0.0f;
		float WaitSeconds = 0.0f;
		float Metres = 0.0f;
	};
}

#define CATACLYSM_SABOTEUR_TREE_EDIT_ROWS_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// What the rows say
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_TREE_EDIT_ROWS_TEST(FCataclysmSaboteurTreeEditRowsFiguresTest,
	"Cataclysm.SaboteurTreeEditRows.EachChangedNodeGivesItsFigureFromItsThresholdOnAndNothingBelowIt")
{
	using namespace CataclysmSaboteurTreeEditRowsTest;
	// EACH NODE ALONE, AT THE POINTS NAMED. A figure "per point" is read at several points; one that begins "at N points" is
	// read a point below it (nought), at it, and at more points, where it is no larger. A figure paid for each gadget, trap or
	// second is read below its limit and above it. THE CONTROLS are the noughts: below a threshold, and asked with the tag of
	// the other sort of device.
	const UDataTable* Nodes = nullptr;
	const UDataTable* Effects = nullptr;
	if (!TreeEditRowsTables(*this, Nodes, Effects))
	{
		return false;
	}
	const TCHAR* const Trap = TEXT("Type.Trap");
	const TCHAR* const Gadget = TEXT("Type.Gadget");
	const TCHAR* const Attack = TEXT("attack_damage");
	const TCHAR* const Spell = TEXT("spell_damage");
	const TCHAR* const Damage = TEXT("minion_damage");
	const TCHAR* const Health = TEXT("minion_health");
	const TCHAR* const None = TEXT("");
	const auto Age = [](float Seconds) { FTreeEditRowsMoment At; At.GadgetsAge = Seconds; return At; };
	const auto Traps = [](int32 Count) { FTreeEditRowsMoment At; At.Traps = Count; return At; };
	const auto Gadgets = [](int32 Count) { FTreeEditRowsMoment At; At.Gadgets = Count; return At; };
	const auto Fervour = [](float Held) { FTreeEditRowsMoment At; At.Fervour = Held; return At; };
	FTreeEditRowsMoment Slowed;
	Slowed.bEnemyIsSlowed = true;

	const TArray<FTreeEditRowsFigure> Figures = {
		// THE KEYSTONES, at their one point.
		{RowsNodeOverwhelmingPresence, 1, ACataclysmMinion::TrapReplacesOldestMorePercentStat, None, 50.0f},
		{RowsNodeMechanicalFamiliar, 1, ACataclysmMinion::GadgetsEvadeWithYourEvasionStat, None, 1.0f},
		{RowsNodeArmyOfOne, 1, ACataclysmMinion::StrikeWithGadgetsPercentStat, None, 25.0f},
		// "+2% gadget damage per point for each second a gadget has been continuously active up to a maximum of 20 seconds."
		{RowsNodeSymbiosis, 1, Attack, Gadget, 10.0f, Age(5.0f)},
		{RowsNodeSymbiosis, 3, Attack, Gadget, 120.0f, Age(20.0f)},
		{RowsNodeSymbiosis, 3, Spell, Gadget, 120.0f, Age(60.0f)},
		{RowsNodeSymbiosis, 3, Attack, Trap, 0.0f, Age(20.0f)},
		// "At 4 points: Gadgets that survive for 20 seconds gain a permanent +10% damage stack."
		{RowsNodePersistentSystems, 3, Attack, Gadget, 0.0f, Age(20.0f)},
		{RowsNodePersistentSystems, 4, Attack, Gadget, 0.0f, Age(19.0f)},
		{RowsNodePersistentSystems, 4, Attack, Gadget, 10.0f, Age(20.0f)},
		{RowsNodePersistentSystems, 6, Spell, Gadget, 10.0f, Age(60.0f)},
		// "At 4 points: All your gadgets do."
		{RowsNodeCoordinatedStrike, 3, ACataclysmMinion::CoordinatedStrikeAllGadgetsStat, None, 0.0f},
		{RowsNodeCoordinatedStrike, 4, ACataclysmMinion::CoordinatedStrikeAllGadgetsStat, None, 1.0f},
		// "1% reduced Fervour per point for each other gadget you have active, up to 5."
		{RowsNodeEfficientDesign, 6, TEXT("minion_reserve_percent_less"), Gadget, 18.0f, Gadgets(3)},
		{RowsNodeEfficientDesign, 6, TEXT("minion_reserve_percent_less"), Gadget, 30.0f, Gadgets(9)},
		// "1% increased damage per point for each trap you have active, up to 10."
		{RowsNodeVolatileCasing, 8, Damage, Trap, 32.0f, Traps(4)},
		{RowsNodeVolatileCasing, 8, Damage, Trap, 80.0f, Traps(25)},
		{RowsNodeVolatileCasing, 8, Damage, Gadget, 0.0f, Traps(4)},
		// "At 4 points: Enemies slowed by your traps also take +15% increased damage from all trap sources."
		{RowsNodePressureSensitive, 3, Damage, Trap, 0.0f, Slowed},
		{RowsNodePressureSensitive, 4, Damage, Trap, 15.0f, Slowed},
		{RowsNodePressureSensitive, 6, Damage, Trap, 15.0f, Slowed},
		{RowsNodePressureSensitive, 6, Damage, Trap, 0.0f},
		// "+0.5% damage per point for each point of Fervour above 50% of your maximum that you currently have."
		{RowsNodeSteadyPower, 8, Attack, Gadget, 120.0f, Fervour(80.0f)},
		{RowsNodeSteadyPower, 8, Spell, Gadget, 0.0f, Fervour(50.0f)},
		// "+3% trap area of effect per point. At 5 points: ... a burning patch for 2 seconds".
		{RowsNodeVolatileMixture, 8, TEXT("area_of_effect"), Trap, 24.0f},
		{RowsNodeVolatileMixture, 4, UCataclysmSkillTemplate::TrapBurningPatchSecondsStat, None, 0.0f},
		{RowsNodeVolatileMixture, 5, UCataclysmSkillTemplate::TrapBurningPatchSecondsStat, None, 2.0f},
		{RowsNodeVolatileMixture, 8, UCataclysmSkillTemplate::TrapBurningPatchSecondsStat, None, 2.0f},
		// "+3% DoT damage per point applied by traps. At 6 points: Damage over time from your traps lasts 50% longer."
		{RowsNodeDeathGround, 8, TEXT("dot_damage"), Trap, 24.0f},
		{RowsNodeDeathGround, 5, TEXT("dot_duration"), Trap, 0.0f},
		{RowsNodeDeathGround, 6, TEXT("dot_duration"), Trap, 50.0f},
		{RowsNodeDeathGround, 8, TEXT("dot_duration"), Trap, 50.0f},
		{RowsNodeDeathGround, 8, TEXT("dot_duration"), Gadget, 0.0f},
		// "+8% gadget HP per point."
		{RowsNodeReinforcedFrame, 8, Health, Gadget, 64.0f},
		// "+3% gadget damage per point. From 6 points: ... 8% increased HP for the sixth point and each one after it."
		{RowsNodeTinkerer, 8, Attack, Gadget, 24.0f},
		{RowsNodeTinkerer, 5, Health, Gadget, 0.0f},
		{RowsNodeTinkerer, 6, Health, Gadget, 8.0f},
		{RowsNodeTinkerer, 8, Health, Gadget, 24.0f},
		// "+12% gadget attack speed per point. At 4 points: You can use a skill that places a gadget while ..."
		{RowsNodeFieldEngineer, 8, TEXT("minion_attack_speed"), Gadget, 96.0f},
		{RowsNodeFieldEngineer, 3, UCataclysmAbilitySystemComponent::GadgetSkillsNeverWaitStat, None, 0.0f},
		{RowsNodeFieldEngineer, 4, UCataclysmAbilitySystemComponent::GadgetSkillsNeverWaitStat, None, 1.0f},
		// "+8% gadget attack range per point for each gadget you have active, up to 5. At 5 points: ... pass through walls."
		{RowsNodeCombatEngineer, 2, TEXT("minion_range"), Gadget, 48.0f, Gadgets(3)},
		{RowsNodeCombatEngineer, 2, TEXT("minion_range"), Gadget, 80.0f, Gadgets(9)},
		{RowsNodeCombatEngineer, 4, ACataclysmMinion::GadgetShotsPassThroughWallsStat, None, 0.0f},
		{RowsNodeCombatEngineer, 5, ACataclysmMinion::GadgetShotsPassThroughWallsStat, None, 1.0f},
		// "+6% trap arming speed per point." Its movement speed is measured in play below.
		{RowsNodeTrapsmith, 8, ACataclysmMinion::TrapArmingSpeedStat, Trap, 48.0f},
	};
	for (const FTreeEditRowsFigure& Each : Figures)
	{
		TestEqual(*FString::Printf(TEXT("%s at %d points: %s asked with '%s' (a gadget %.0f s old, %d traps, %d gadgets, %.0f "
										"Fervour, %s)"),
								   Each.Node, Each.Points, Each.Stat, Each.Tag, Each.At.GadgetsAge, Each.At.Traps,
								   Each.At.Gadgets, Each.At.Fervour,
								   Each.At.bEnemyIsSlowed ? TEXT("a slowed enemy") : TEXT("no slowed enemy")),
				  TreeEditRowsGiven(Nodes, Effects, Each), Each.Expected, 0.001f);
	}
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_ROWS_TEST(FCataclysmSaboteurTreeEditRowsActionsTest,
	"Cataclysm.SaboteurTreeEditRows.APlayerIsHandedEachChangedActionWithItsFigureItsWaitAndItsReach")
{
	using namespace CataclysmSaboteurTreeEditRowsTest;
	// EACH NODE ALONE, taken by a level 100 War player, and the actions that player then holds. One of the sort looked for,
	// on its event, with its figure, its wait and its reach. Reinforced Frame's 10 Fervour is paid once from 5 points on and
	// not once a point. THE CONTROL: a player who has taken nothing holds none of them.
	const UDataTable* Nodes = nullptr;
	const UDataTable* Effects = nullptr;
	const FTreeEditRowsWorld In;
	if (!TestNotNull(TEXT("a world"), In.World) || !TreeEditRowsTables(*this, Nodes, Effects))
	{
		return false;
	}
	const FTreeEditRowsPlayer Player(In.World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player with its parts"), Player.IsUsable()))
	{
		return false;
	}
	const auto Held = [&Player](TFunctionRef<bool(const FCataclysmPoolAction&)> Wanted)
	{
		return Player.System->GetPoolActions().FilterByPredicate(Wanted);
	};
	const auto FervourForAGadget = [](const FCataclysmPoolAction& Action)
	{
		return Action.Pool == FName(TEXT("class_resource")) && Action.Event == FName(TEXT("gadget_destroyed"));
	};

	const TArray<FTreeEditRowsAction> Actions = {
		{{RowsNodeSaturation, 1}, TEXT("dodge"), &FCataclysmPoolAction::bCopyLastTrap, 4.0f, 1.0f, 0.0f},
		{{RowsNodeSecondOath, 1, 1}, TEXT("movement_skill"), &FCataclysmPoolAction::bCopyLastTrap, 4.0f, 0.0f, 0.0f},
		{{RowsNodeFinalOath, 1, 1}, TEXT("kill"), &FCataclysmPoolAction::bCopyLastTrap, 4.0f, 0.0f, 10.0f},
		{{RowsNodeCoordinatedStrike, 3}, TEXT("hit_dealt"), &FCataclysmPoolAction::bGadgetsAttackHitEnemy, 24.0f, 3.0f, 0.0f},
		{{RowsNodeSynchronized, 1}, TEXT("trap_triggered"), &FCataclysmPoolAction::bGadgetFiresAtTrapEnemy, 100.0f, 1.0f, 0.0f},
		{{RowsNodePressureSensitive, 2}, TEXT("trap_triggered"), &FCataclysmPoolAction::bSlowForSeconds, 24.0f, 0.0f, 0.0f},
	};
	if (!Player.Takes(*this, {}))
	{
		return false;
	}
	for (const FTreeEditRowsAction& Each : Actions)
	{
		TestEqual(*FString::Printf(TEXT("control: with nothing taken, no action of the sort %s gives"), Each.Pick.Node),
				  Held([&Each](const FCataclysmPoolAction& Action) { return Action.*Each.Does; }).Num(), 0);
	}
	TestEqual(TEXT("control: nor Fervour for a gadget destroyed"), Held(FervourForAGadget).Num(), 0);

	for (const FTreeEditRowsAction& Each : Actions)
	{
		if (!Player.Takes(*this, {Each.Pick}))
		{
			return false;
		}
		const TArray<FCataclysmPoolAction> Found =
			Held([&Each](const FCataclysmPoolAction& Action) { return Action.*Each.Does; });
		if (TestEqual(*FString::Printf(TEXT("%s hands over one such action"), Each.Pick.Node), Found.Num(), 1))
		{
			TestEqual(*FString::Printf(TEXT("%s, on its event"), Each.Pick.Node), Found[0].Event, FName(Each.Event));
			TestEqual(*FString::Printf(TEXT("%s, its figure"), Each.Pick.Node), Found[0].Percent, Each.Percent, 0.001f);
			TestEqual(*FString::Printf(TEXT("%s, its wait"), Each.Pick.Node), Found[0].TriggerCooldownSeconds,
					  Each.WaitSeconds, 0.001f);
			TestEqual(*FString::Printf(TEXT("%s, its reach"), Each.Pick.Node), Found[0].EventValue, Each.Metres, 0.001f);
		}
	}

	for (const TPair<int32, float>& Each : {TPair<int32, float>(4, 0.0f), TPair<int32, float>(5, 10.0f),
											TPair<int32, float>(8, 10.0f)})
	{
		if (!Player.Takes(*this, {{RowsNodeReinforcedFrame, Each.Key}}))
		{
			return false;
		}
		float Paid = 0.0f;
		for (const FCataclysmPoolAction& Action : Held(FervourForAGadget))
		{
			TestTrue(TEXT("Reinforced Frame pays points of Fervour, not a share of the pool"),
					 Action.Base == ECataclysmPoolActionBase::Points);
			Paid += Action.Percent;
		}
		TestEqual(*FString::Printf(TEXT("Reinforced Frame at %d points, for a gadget destroyed"), Each.Key), Paid, Each.Value,
				  0.001f);
	}
	return true;
}

// ---------------------------------------------------------------------------
// The nodes in play
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_TREE_EDIT_ROWS_TEST(FCataclysmSaboteurTreeEditRowsAgeTest,
	"Cataclysm.SaboteurTreeEditRows.ABoltTurretsBlowAndAGadgetsSkillGrowWithTheSecondsTheGadgetHasStood")
{
	using namespace CataclysmSaboteurTreeEditRowsTest;
	// SYMBIOSIS AT 2 POINTS AND PERSISTENT SYSTEMS AT 4. A Bolt Turret's blow as it is placed is the measure: 5 seconds later
	// it takes 1.2 of that, after 18 seconds 1.72, after 20 seconds 1.9 (80% and Persistent Systems' 10%), and after a minute
	// still 1.9. AN ENCHANTMENT'S GADGET casts the whip's Heavy skill, whose damage has increases of the player's own beside
	// these, so what it GAINS is compared: over 20 seconds 4.5 times what it gains over 5 (90% against 20%). THE CONTROL: with
	// neither node both take after 20 seconds what they took at first.
	const UDataTable* Nodes = nullptr;
	const UDataTable* Effects = nullptr;
	const FTreeEditRowsWorld In;
	if (!TestNotNull(TEXT("a world"), In.World) || !TreeEditRowsTables(*this, Nodes, Effects))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FTreeEditRowsPlayer Player(In.World, FVector::ZeroVector);
	const FVector North(0.0f, 40.0f * TreeEditRowsMetre, 0.0f);
	const FVector East(3.0f * TreeEditRowsMetre, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* AtTheTurret = TreeEditRowsCreature(In.World, North + East);
	ACataclysmEnemyCharacter* AtTheGadget = TreeEditRowsCreature(In.World, East - North);
	if (!TestTrue(TEXT("set-up: a possessed player and two creatures"), Player.IsUsable() && AtTheTurret && AtTheGadget))
	{
		return false;
	}
	Player.Slots->SetDamageType(TEXT("Demonic"));
	Player.Slots->EquipWeaponType(TEXT("Whip"));

	/** What a turret and a gadget placed now take at the ages asked, one figure an age. */
	const auto Ages = [&](const TArray<float>& At, TArray<float>& Turrets, TArray<float>& Casts)
	{
		ACataclysmMinion* Turret =
			ACataclysmMinion::Spawn(Player.Character, North, /*Lifetime=*/600.0f, /*bBurns=*/false, TEXT("BoltTurret"));
		ACataclysmMinion* Casting = ACataclysmMinion::PlaceSkillGadget(Player.Character, ECataclysmAbilitySlot::Heavy, -North);
		if (!TestTrue(TEXT("set-up: a Bolt Turret and a gadget casting the whip's Heavy skill"), Turret && Casting))
		{
			return false;
		}
		float Stood = 0.0f;
		for (const float Age : At)
		{
			// A HUNDREDTH OF A SECOND PAST THE AGE, so a whole second is not missed by a rounding.
			const float Until = Age > 0.0f ? Age + 0.01f : 0.0f;
			TreeEditRowsPass(In.World, Until - Stood);
			Stood = Until;
			Turrets.Add(TreeEditRowsTakenBy(AtTheTurret, [&]() { Turret->AttackTarget(AtTheTurret); }));
			Casts.Add(TreeEditRowsTakenBy(AtTheGadget, [&]() { ACataclysmMinion::GadgetStep(Casting); }));
		}
		Turret->Destroy();
		Casting->Destroy();
		return TestTrue(*FString::Printf(TEXT("set-up: a blow of %.2f and a cast of %.2f"), Turrets[0], Casts[0]),
						Turrets[0] > 0.0f && Casts[0] > 0.0f);
	};
	const TArray<const TCHAR*> DamageLines = {TEXT("attack_damage"), TEXT("spell_damage")};

	TArray<float> Turrets;
	TArray<float> Casts;
	if (!Player.Takes(*this, {}))
	{
		return false;
	}
	Player.KeepsOnlyWithAGadgetsHeavySkill(DamageLines);
	if (!Ages({0.0f, 20.0f}, Turrets, Casts))
	{
		return false;
	}
	TestEqual(TEXT("control: with neither node a turret's blow is the same after 20 seconds"), Turrets[1], Turrets[0],
			  0.001f * Turrets[0]);
	TestEqual(TEXT("control: and so is a gadget's cast"), Casts[1], Casts[0], 0.001f * Casts[0]);

	Turrets.Reset();
	Casts.Reset();
	if (!Player.Takes(*this, {{RowsNodeSymbiosis, 2}, {RowsNodePersistentSystems, 4}}))
	{
		return false;
	}
	Player.KeepsOnlyWithAGadgetsHeavySkill(DamageLines);
	if (!Ages({0.0f, 5.0f, 18.0f, 20.0f, 60.0f}, Turrets, Casts))
	{
		return false;
	}
	const float Expected[] = {1.0f, 1.2f, 1.72f, 1.9f, 1.9f};
	for (int32 Index = 1; Index < Turrets.Num(); ++Index)
	{
		TestEqual(*FString::Printf(TEXT("the turret's blow at the age numbered %d, in blows of a new one"), Index),
				  Turrets[Index] / Turrets[0], Expected[Index], 0.002f);
	}
	const float GainedByFive = Casts[1] - Casts[0];
	if (TestTrue(*FString::Printf(TEXT("the gadget's cast gains by 5 seconds: %.2f"), GainedByFive), GainedByFive > 0.0f))
	{
		TestEqual(TEXT("and by 20 seconds 4.5 times that"), (Casts[3] - Casts[0]) / GainedByFive, 4.5f, 0.02f);
		TestEqual(TEXT("and by a minute no more"), Casts[4], Casts[3], 0.001f * Casts[3]);
	}
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_ROWS_TEST(FCataclysmSaboteurTreeEditRowsTrapsTest,
	"Cataclysm.SaboteurTreeEditRows.TheTrapNodesGiveSpeedForPlacingDamageForEachTrapACopyForAnEvadeAndRoomInAFullPool")
{
	using namespace CataclysmSaboteurTreeEditRowsTest;
	// FOUR NODES, ONE AFTER THE OTHER, with Gut Wires, which reserve 5 each. TRAPSMITH AT 4 POINTS: placing one gives 10%
	// movement speed for 2 seconds, and at 3 points nothing. VOLATILE CASING AT 5 POINTS: a wire that is the player's only
	// trap gains 5% and one among five gains 25%, five times as much. SATURATION: an evaded hit leaves a copy, and a second
	// within the second does not. OVERWHELMING PRESENCE in a pool of 10 that two wires fill: a third takes the oldest's room
	// and deals 50% more. THE CONTROLS: without the node the third is not placed, and an evaded hit leaves nothing.
	const UDataTable* Nodes = nullptr;
	const UDataTable* Effects = nullptr;
	const FTreeEditRowsWorld In;
	if (!TestNotNull(TEXT("a world"), In.World) || !TreeEditRowsTables(*this, Nodes, Effects))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FTreeEditRowsPlayer Player(In.World, FVector::ZeroVector);
	const FVector North(0.0f, 30.0f * TreeEditRowsMetre, 0.0f);
	const FVector East(20.0f * TreeEditRowsMetre, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Measure = TreeEditRowsCreature(In.World, North + FVector(TreeEditRowsMetre, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player and a creature"), Player.IsUsable() && Measure))
	{
		return false;
	}

	// TRAPSMITH.
	for (const int32 Points : {3, 4})
	{
		if (!Player.Takes(*this, {{RowsNodeTrapsmith, Points}}))
		{
			return false;
		}
		const float Before = Player.MovementSpeedIncreases();
		if (!TestNotNull(TEXT("set-up: a wire is placed"), TreeEditRowsWire(*this, Player, North)))
		{
			return false;
		}
		TestEqual(*FString::Printf(TEXT("Trapsmith at %d points: movement speed gained by placing a trap"), Points),
				  Player.MovementSpeedIncreases() - Before, Points < 4 ? 0.0f : 10.0f, 0.001f);
		TreeEditRowsPass(In.World, 1.9f);
		TestEqual(TEXT("and 1.9 seconds later still"), Player.MovementSpeedIncreases() - Before, Points < 4 ? 0.0f : 10.0f,
				  0.001f);
		TreeEditRowsPass(In.World, 0.2f);
		TestEqual(TEXT("and after 2 seconds no more"), Player.MovementSpeedIncreases() - Before, 0.0f, 0.001f);
		TreeEditRowsClearTraps(Player);
	}

	// VOLATILE CASING.
	const auto BlowAmong = [&](int32 Others)
	{
		for (int32 Index = 0; Index < Others; ++Index)
		{
			TreeEditRowsWire(*this, Player, East * static_cast<float>(Index + 1));
		}
		ACataclysmMinion* Wire = TreeEditRowsWire(*this, Player, North);
		TestEqual(TEXT("set-up: the traps standing"), ACataclysmMinion::TrapsStandingOf(Player.Character).Num(), Others + 1);
		const float Taken = Wire ? TreeEditRowsTakenBy(Measure, [&]() { Wire->TriggerSkillTrap(Measure); }) : 0.0f;
		TreeEditRowsClearTraps(Player);
		return Taken;
	};
	if (!Player.Takes(*this, {}))
	{
		return false;
	}
	const float Plain = BlowAmong(0);
	TestEqual(TEXT("control: without Volatile Casing four other traps change nothing"), BlowAmong(4), Plain, 0.001f * Plain);
	if (!Player.Takes(*this, {{RowsNodeVolatileCasing, 5}}))
	{
		return false;
	}
	const float GainedAlone = BlowAmong(0) - Plain;
	if (TestTrue(*FString::Printf(TEXT("Volatile Casing: a wire alone takes %.2f more than %.2f"), GainedAlone, Plain),
				 Plain > 0.0f && GainedAlone > 0.0f))
	{
		TestEqual(TEXT("and one among five gains five times as much"), (BlowAmong(4) - Plain) / GainedAlone, 5.0f, 0.02f);
	}

	// SATURATION.
	const auto CopiesAfterAnEvade = [&]()
	{
		Player.System->NoteEvaded(Measure, /*bMelee=*/true);
		++GFrameCounter;  // a hand-made tick in a new frame, on which a copy is laid
		In.World->GetTimerManager().Tick(0.01f);
		return ACataclysmMinion::TrapsStandingOf(Player.Character)
			.FilterByPredicate([](const ACataclysmMinion* Each) { return Each->bIsATrapCopy; })
			.Num();
	};
	for (const bool bTaken : {false, true})
	{
		if (!Player.Takes(*this, bTaken ? TArray<FTreeEditRowsPick>{{RowsNodeSaturation, 1}} : TArray<FTreeEditRowsPick>())
			|| !TestNotNull(TEXT("set-up: a wire to copy"), TreeEditRowsWire(*this, Player, North)))
		{
			return false;
		}
		TestEqual(bTaken ? TEXT("Saturation: an evaded hit leaves a copy") : TEXT("control: without it none"),
				  CopiesAfterAnEvade(), bTaken ? 1 : 0);
		TestEqual(TEXT("a second hit evaded at once leaves no other"), CopiesAfterAnEvade(), bTaken ? 1 : 0);
		TreeEditRowsClearTraps(Player);
	}

	// OVERWHELMING PRESENCE.
	for (const bool bTaken : {false, true})
	{
		if (!Player.Takes(*this,
						  bTaken ? TArray<FTreeEditRowsPick>{{RowsNodeOverwhelmingPresence, 1}} : TArray<FTreeEditRowsPick>(),
						  /*Maximum=*/10.0f))
		{
			return false;
		}
		const TWeakObjectPtr<ACataclysmMinion> Oldest = TreeEditRowsWire(*this, Player, East);
		const TWeakObjectPtr<ACataclysmMinion> Younger = TreeEditRowsWire(*this, Player, -East);
		if (!TestTrue(TEXT("set-up: two wires fill the pool"),
					  Oldest.IsValid() && Younger.IsValid() && FMath::IsNearlyEqual(Player.Reserved(), 10.0f, 0.001f)))
		{
			return false;
		}
		const ACataclysmMinion* Third = TreeEditRowsWire(*this, Player, North);
		const bool bOldestStands = Oldest.IsValid() && !Oldest->IsActorBeingDestroyed();
		if (bTaken)
		{
			TestTrue(TEXT("Overwhelming Presence: the third is placed and the oldest is gone"), Third && !bOldestStands);
			TestEqual(TEXT("it deals 50% more"), Third ? Third->MadeRoomMorePercent : -1.0f, 50.0f, 0.001f);
		}
		else
		{
			TestTrue(TEXT("control: without it the third is not placed and the oldest stands"), !Third && bOldestStands);
		}
		TestTrue(TEXT("the younger stands"), Younger.IsValid() && !Younger->IsActorBeingDestroyed());
		TestEqual(TEXT("and 10 are reserved"), Player.Reserved(), 10.0f, 0.001f);
		TreeEditRowsClearTraps(Player);
	}
	return true;
}

#endif  // WITH_DEV_AUTOMATION_TESTS
