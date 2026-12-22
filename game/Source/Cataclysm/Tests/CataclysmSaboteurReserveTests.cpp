// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSkillLevels.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/OutputDevice.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE SABOTEUR REWORK'S SLICE (B), 2026-12-03: the owner's ruling that the Saboteur's nodes which drained or spent
 * Fervour reserve it instead, Calculated Chaos the one named exception. Every figure below is the coordinating session's
 * judgement under the owner's delegation of numbers; `docs/DECISIONS.md` has them.
 *
 * EVERY NODE IS READ THROUGH THE GENERATED TABLE, as the game loads it: a level 10 War player allocated the nodes and
 * refreshed, then handed a Demonic whip, so a trap it places has a skill to cast. A skill gadget reserves 15 and a skill
 * trap 5 at the slot skill's level 1. THE CONTROLS are a second player in the same world allocated nothing, placing the
 * same things, unless a test says otherwise. NOTHING WAITS ON A TICK: the world's clock is moved by hand. Helper types
 * and functions are named after the subject, so no unity build meets two of one name.
 *
 * NOT COVERED HERE: a gadget deployed through a skill template (`DeployOne` in CataclysmSkillTemplates.cpp), which calls
 * the same `HoldGadgetExtraReserve` as a placed skill gadget does.
 */
namespace CataclysmSaboteurReserveTest
{
	/** Centimetres in a metre. */
	constexpr float SaboteurReserveMetre = 100.0f;

	/** The reserve a level 10 skill prices, against level 1's: `Cataclysm.LevelCosts.`'s figure. */
	constexpr float SaboteurReserveAtTen = 0.72028f;

	/** The node names, each a Saboteur node of the generated table. */
	const TCHAR* const ReserveNodeSteadyPower = TEXT("Saboteur_basic_gadget_sus_001");
	const TCHAR* const ReserveNodeOvercharge = TEXT("Saboteur_basic_gadget_stem_004");
	const TCHAR* const ReserveNodeOverclock = TEXT("Saboteur_basic_gadget_dep_002");
	const TCHAR* const ReserveNodeRapidDeployment = TEXT("Saboteur_basic_gadget_dep_005");
	const TCHAR* const ReserveNodeHotDeploy = TEXT("Saboteur_basic_gadget_dep_001");
	const TCHAR* const ReserveNodeReinforcedHousing = TEXT("Saboteur_basic_trap_ql_002");
	const TCHAR* const ReserveNodeCalculatedChaos = TEXT("Saboteur_keystone_trap_deep_002");

	/** A world for one test, destroyed when the test ends. */
	struct FSaboteurReserveWorld
	{
		FSaboteurReserveWorld() : World(CataclysmTestWorld::MakeWorldThatHasBegunPlay()) {}
		~FSaboteurReserveWorld()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}
		UWorld* World = nullptr;
	};

	/** The `LogCataclysm` lines opening "FERVOUR" written while it lives. */
	struct FSaboteurReserveLog : public FOutputDevice
	{
		FSaboteurReserveLog() { if (GLog) { GLog->AddOutputDevice(this); } }
		virtual ~FSaboteurReserveLog() { if (GLog) { GLog->RemoveOutputDevice(this); } }
		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type, const FName& Category) override
		{
			if (Category == FName(TEXT("LogCataclysm")) && FString(Text).StartsWith(TEXT("FERVOUR")))
			{
				Lines.Add(FString(Text));
			}
		}
		/** How many lines hold `Needle`. */
		int32 Count(const TCHAR* Needle)
		{
			if (GLog)
			{
				GLog->Flush();
			}
			int32 Found = 0;
			for (const FString& Each : Lines)
			{
				Found += Each.Contains(Needle) ? 1 : 0;
			}
			return Found;
		}
		TArray<FString> Lines;
	};

	/** A possessed player character, its state, its equipment, its weapon slots and its ability system. */
	struct FSaboteurReservePlayer
	{
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;

		bool IsComplete() const
		{
			return Character && State && Equipment && Slots && System;
		}

		/** A pool of `Maximum` Fervour, holding `Current`. */
		void Pool(float Maximum, float Current) const
		{
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), Maximum);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Current);
		}

		/** The Fervour the pool holds now. */
		float Held() const
		{
			return System->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
		}

		/** What every follower of this player holds back, base and extra. */
		float Reserved() const
		{
			return UCataclysmCommand::ReservedFervourOf(Character);
		}

		/** A skill gadget for the Heavy slot placed `Metres` along the X axis. */
		ACataclysmMinion* Gadget(float Metres) const
		{
			return ACataclysmMinion::PlaceSkillGadget(Character, ECataclysmAbilitySlot::Heavy,
													  FVector(Metres * SaboteurReserveMetre, 0.0f, 0.0f));
		}

		/** A skill trap for the Heavy slot placed `Metres` along the Y axis. */
		ACataclysmMinion* Trap(float Metres) const
		{
			return ACataclysmMinion::PlaceSkillTrap(Character, ECataclysmAbilitySlot::Heavy,
													FVector(0.0f, Metres * SaboteurReserveMetre, 0.0f));
		}

		/**
		 * The increases on `Stat` that `Gadget`'s own blow or swing reads, with the gadget named as its pricing names it,
		 * so its own readings (Overcharge's and Overclock's Fervour) reach the rows. A fraction: 0.6 is 60%.
		 */
		float GadgetIncreases(const TCHAR* Stat, const ACataclysmMinion* Gadget) const
		{
			UCataclysmAbilitySystemComponent::FPricingASkillGadgetsBlow Naming(System, Gadget);
			const float Increases = System->IncreasesForStat(FName(Stat), Gadget->TypeTags);
			Naming.End();
			return Increases;
		}

		/** The increases on `minion_attack_speed` a gadget reads, asked with no gadget named. Hot Deploy needs none. */
		float GadgetAttackSpeedUnnamed() const
		{
			FGameplayTagContainer GadgetTags;
			GadgetTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Gadget"))));
			return System->IncreasesForStat(FName(TEXT("minion_attack_speed")), GadgetTags);
		}
	};

	/** A possessed player at `Where`, made as the Saboteur device tests make one. */
	FSaboteurReservePlayer SaboteurReserveSpawnPlayer(UWorld* World, const FVector& Where)
	{
		FSaboteurReservePlayer Made;
		ACataclysmPlayerState* PlayerState = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		Made.Character = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
		if (!PlayerState || !Controller || !Made.Character)
		{
			return Made;
		}
		Controller->SetPlayerState(PlayerState);
		Controller->Possess(Made.Character);
		Made.State = Made.Character->GetPlayerState<ACataclysmPlayerState>();
		Made.Equipment = Made.Character->GetEquipment();
		Made.Slots = Made.Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
		Made.System = Made.State ? Made.State->GetCataclysmAbilitySystemComponent() : nullptr;
		return Made;
	}

	/**
	 * A level 10 War Greataxe player allocated `Nodes` (each a node and its points; none for a control) of the generated
	 * table and refreshed, then handed a Demonic whip with 100 attack damage and 10,000 health, with a pool of `Maximum`
	 * holding `Current`. False, with the command that rebuilds the assets, when a node has no row in the loaded table, and
	 * false when the pool's maximum with its rows is not the `Maximum` set, since every room figure below counts on it.
	 */
	bool SaboteurReserveMade(FAutomationTestBase& Test, const FSaboteurReservePlayer& Player,
							 const TArray<TPair<const TCHAR*, int32>>& Nodes, float Maximum = 100.0f,
							 float Current = 50.0f)
	{
		if (!Test.TestTrue(TEXT("set-up: a possessed player with its parts"), Player.IsComplete()))
		{
			return false;
		}
		const UDataTable* Effects = UCataclysmPassiveTree::LoadEffectTable();
		if (!Test.TestNotNull(TEXT("set-up: the passive effect table loads"), Effects))
		{
			return false;
		}
		FCataclysmPassiveAllocation Allocation;
		for (const TPair<const TCHAR*, int32>& Each : Nodes)
		{
			if (UCataclysmPassiveTree::EffectsFor(Effects, FName(Each.Key)).Num() == 0)
			{
				Test.AddError(FString::Printf(TEXT("%s has no row in DT_PassiveEffects. If it has one in "
												   "game/Data/PassiveEffects.csv, the asset is older than the CSV: run  "
												   "python tools/run_editor_python.py tools/generate_datatable_assets.py"),
											  Each.Key));
				return false;
			}
			Allocation.Add(FName(Each.Key), Each.Value);
		}
		Player.State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("War")));
		Player.State->SetLevelAndExperience(10, 0);
		if (!Test.TestTrue(TEXT("set-up: a War player reaches the Saboteur tree"),
						   Player.State->ReachableTrees().Contains(TEXT("Saboteur"))))
		{
			return false;
		}
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Equipment->RefreshAttributes(Player.System);

		Player.Slots->SetDamageType(TEXT("Demonic"));
		Player.Slots->EquipWeaponType(TEXT("Whip"));
		const bool bHeavy = Player.Slots->GetAvailableSkills().FindByPredicate(
			[](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == ECataclysmAbilitySlot::Heavy; }) != nullptr;
		if (!bHeavy)
		{
			Test.AddError(TEXT("set-up: a Demonic whip with a Heavy row. If it is missing, DT_WeaponSkills may be older than "
							   "game/Data/WeaponSkills.csv: run tools/generate_datatable_assets.py"));
			return false;
		}
		Player.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		Player.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
		Player.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
		Player.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
		Player.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		Player.Pool(Maximum, Current);
		return Test.TestEqual(TEXT("set-up: the pool's maximum with its rows is the one set"),
							  Player.System->MaximumClassResource(), Maximum, 0.001f);
	}

	/** A gadget's maximum health. */
	float SaboteurReserveMaxHealth(const ACataclysmMinion* Gadget)
	{
		const UAbilitySystemComponent* Its = Gadget ? Gadget->GetAbilitySystemComponent() : nullptr;
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : -1.0f;
	}
}

#define CATACLYSM_SABOTEUR_RESERVE_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// S1. Steady Power: 2 more reserved by each gadget, and no drain
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveSteadyPowerTest,
	"Cataclysm.SaboteurReserve.SteadyPowerReservesTwoMoreForEachGadgetAndDrainsNothing")
{
	using namespace CataclysmSaboteurReserveTest;
	// ONE POINT, its fixed 2: a gadget placed holds 15 and 2 more, 17, and the log names the 2 as Steady Power's. Its old
	// `fervour_drain_per_second` reads nothing. THE CONTROL: a player without the node holds 15 for the same gadget, and
	// no Steady Power line.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	const FSaboteurReservePlayer Plain =
		SaboteurReserveSpawnPlayer(Scope.World, FVector(0.0f, 50.0f * SaboteurReserveMetre, 0.0f));
	if (!SaboteurReserveMade(*this, Player, {{ReserveNodeSteadyPower, 1}}) || !SaboteurReserveMade(*this, Plain, {}))
	{
		return false;
	}
	FSaboteurReserveLog Log;
	const ACataclysmMinion* Control = Plain.Gadget(3.0f);
	if (!TestNotNull(TEXT("set-up: the control's gadget is placed"), Control))
	{
		return false;
	}
	TestEqual(TEXT("control: without Steady Power the gadget holds nothing more"), Control->ExtraReservedFervour, 0.0f,
			  0.001f);
	TestEqual(TEXT("control: and its player reserves 15"), Plain.Reserved(), 15.0f, 0.001f);
	TestEqual(TEXT("control: and no line names Steady Power"), Log.Count(TEXT("Steady Power")), 0);

	const ACataclysmMinion* Gadget = Player.Gadget(3.0f);
	if (!TestNotNull(TEXT("set-up: the gadget is placed"), Gadget))
	{
		return false;
	}
	TestEqual(TEXT("with Steady Power the gadget holds 2 more"), Gadget->ExtraReservedFervour, 2.0f, 0.001f);
	TestEqual(TEXT("and its base 15 as before"), Gadget->ReservedFervour, 15.0f, 0.001f);
	TestEqual(TEXT("so its player reserves 17"), Player.Reserved(), 17.0f, 0.001f);
	TestEqual(TEXT("one line: FERVOUR RESERVE SkillGadget, Steady Power +2.0: reserved 17.0 of 100.0"),
			  Log.Count(TEXT("FERVOUR RESERVE SkillGadget, Steady Power +2.0: reserved 17.0 of 100.0")), 1);
	TestEqual(TEXT("and fervour_drain_per_second reads nothing: Steady Power drains no more"),
			  Player.System->StatForSkill(FName(TEXT("fervour_drain_per_second")), FGameplayTagContainer(), 0.0f), 0.0f,
			  0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// S2. Overcharge: 1 a point reserved, 10% damage and 10% health a Fervour
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveOverchargeTest,
	"Cataclysm.SaboteurReserve.OverchargeReservesSixAtSixPointsAndSpendsNothing")
{
	using namespace CataclysmSaboteurReserveTest;
	// SIX POINTS: a gadget placed reserves 6 more and counts 6 empowered, so its health is 1.6 times the control's and its
	// damage increases 0.6 above them (10% a Fervour). THE POOL IS NOT SPENT: it holds what the control's holds after
	// the same placing. AND WITH NO ROOM for the 6 (a pool of 20, the gadget's 15 placed), the gadget is still placed,
	// and is not empowered.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	const FSaboteurReservePlayer Plain =
		SaboteurReserveSpawnPlayer(Scope.World, FVector(0.0f, 50.0f * SaboteurReserveMetre, 0.0f));
	if (!SaboteurReserveMade(*this, Player, {{ReserveNodeOvercharge, 6}}) || !SaboteurReserveMade(*this, Plain, {}))
	{
		return false;
	}
	ACataclysmMinion* Control = Plain.Gadget(3.0f);
	ACataclysmMinion* Gadget = Player.Gadget(3.0f);
	if (!TestNotNull(TEXT("set-up: the control's gadget is placed"), Control)
		|| !TestNotNull(TEXT("set-up: the gadget is placed"), Gadget))
	{
		return false;
	}
	TestEqual(TEXT("control: without Overcharge nothing is empowered"), Control->EmpoweredFervour, 0.0f, 0.001f);
	TestEqual(TEXT("with six points the gadget reserves 6 more"), Gadget->ExtraReservedFervour, 6.0f, 0.001f);
	TestEqual(TEXT("so its player reserves 21"), Player.Reserved(), 21.0f, 0.001f);
	TestEqual(TEXT("and counts 6 empowered"), Gadget->EmpoweredFervour, 6.0f, 0.001f);
	TestEqual(TEXT("its health is 1.6 times the control's: 10% a Fervour"), SaboteurReserveMaxHealth(Gadget),
			  SaboteurReserveMaxHealth(Control) * 1.6f, 0.01f);
	TestEqual(TEXT("its damage increases 0.6 above the control's: 10% a Fervour"),
			  Player.GadgetIncreases(TEXT("attack_damage"), Gadget) - Plain.GadgetIncreases(TEXT("attack_damage"), Control),
			  0.6f, 0.0001f);
	TestEqual(TEXT("and the pool is not spent: it holds what the control's holds"), Player.Held(), Plain.Held(), 0.001f);

	// NO ROOM FOR THE 6.
	Gadget->Destroy();
	Player.Pool(20.0f, 20.0f);
	ACataclysmMinion* Crowded = Player.Gadget(6.0f);
	if (!TestNotNull(TEXT("with room for the gadget's 15 and not the 6, the gadget is still placed"), Crowded))
	{
		return false;
	}
	TestEqual(TEXT("and reserves nothing more"), Crowded->ExtraReservedFervour, 0.0f, 0.001f);
	TestEqual(TEXT("and is not empowered"), Crowded->EmpoweredFervour, 0.0f, 0.001f);
	TestEqual(TEXT("so its health is the control's"), SaboteurReserveMaxHealth(Crowded), SaboteurReserveMaxHealth(Control),
			  0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// S3. Overclock: 1 a point reserved at once, 10% attack speed a Fervour
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveOverclockTest,
	"Cataclysm.SaboteurReserve.OverclockReservesSixAtOnceForSixtyPercentAttackSpeed")
{
	using namespace CataclysmSaboteurReserveTest;
	// SIX POINTS: a gadget placed reserves 6 more AT ONCE, where it drained them over 10 seconds, and its attack speed
	// increases 0.6 above the control's (10% a Fervour) from that moment. The pool holds what the control's holds.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	const FSaboteurReservePlayer Plain =
		SaboteurReserveSpawnPlayer(Scope.World, FVector(0.0f, 50.0f * SaboteurReserveMetre, 0.0f));
	if (!SaboteurReserveMade(*this, Player, {{ReserveNodeOverclock, 6}}) || !SaboteurReserveMade(*this, Plain, {}))
	{
		return false;
	}
	const ACataclysmMinion* Control = Plain.Gadget(3.0f);
	const ACataclysmMinion* Gadget = Player.Gadget(3.0f);
	if (!TestNotNull(TEXT("set-up: the control's gadget is placed"), Control)
		|| !TestNotNull(TEXT("set-up: the gadget is placed"), Gadget))
	{
		return false;
	}
	TestEqual(TEXT("with six points the gadget reserves 6 more at once"), Gadget->ExtraReservedFervour, 6.0f, 0.001f);
	TestEqual(TEXT("and counts the 6 at once"), Gadget->OverclockFervourDrained, 6.0f, 0.001f);
	TestEqual(TEXT("so its attack speed increases 0.6 above the control's at once"),
			  Player.GadgetIncreases(TEXT("minion_attack_speed"), Gadget)
				  - Plain.GadgetIncreases(TEXT("minion_attack_speed"), Control),
			  0.6f, 0.0001f);
	TestEqual(TEXT("and the pool is not spent: it holds what the control's holds"), Player.Held(), Plain.Held(), 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// S4. Rapid Deployment lowers the reserve
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveRapidDeploymentTest,
	"Cataclysm.SaboteurReserve.RapidDeploymentAtEightPointsLowersOverchargesSixToTwo")
{
	using namespace CataclysmSaboteurReserveTest;
	// RAPID DEPLOYMENT 8 (0.5 a point, 4 less) AND OVERCHARGE 6: an empowerment reserves 2 and still counts 6. At 8
	// points Rapid Deployment's free empowerment holds too, so the FIRST gadget reserves nothing (S5 measures that); the
	// second, at once, is the one that reserves 2.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	if (!SaboteurReserveMade(*this, Player, {{ReserveNodeRapidDeployment, 8}, {ReserveNodeOvercharge, 6}}))
	{
		return false;
	}
	const ACataclysmMinion* First = Player.Gadget(3.0f);
	const ACataclysmMinion* Second = Player.Gadget(6.0f);
	if (!TestNotNull(TEXT("set-up: the first gadget is placed"), First)
		|| !TestNotNull(TEXT("set-up: the second gadget is placed"), Second))
	{
		return false;
	}
	TestEqual(TEXT("set-up: the first is the free one and reserves nothing more"), First->ExtraReservedFervour, 0.0f,
			  0.001f);
	TestEqual(TEXT("the second reserves 6 less 4: 2"), Second->ExtraReservedFervour, 2.0f, 0.001f);
	TestEqual(TEXT("and still counts the whole 6"), Second->EmpoweredFervour, 6.0f, 0.001f);
	TestEqual(TEXT("so the player reserves 15 + 15 + 2"), Player.Reserved(), 32.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// S5. Rapid Deployment's free empowerment, once every 15 seconds
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveFreeEmpowermentTest,
	"Cataclysm.SaboteurReserve.RapidDeploymentAtSixPointsReservesNothingOnceEveryFifteenSeconds")
{
	using namespace CataclysmSaboteurReserveTest;
	// RAPID DEPLOYMENT 6 (3 less) AND OVERCHARGE 6: the first gadget's empowerment reserves nothing and counts 6; a second
	// at once reserves 3; a third 15.1 seconds after the first reserves nothing again.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	if (!SaboteurReserveMade(*this, Player, {{ReserveNodeRapidDeployment, 6}, {ReserveNodeOvercharge, 6}}))
	{
		return false;
	}
	const ACataclysmMinion* First = Player.Gadget(3.0f);
	const ACataclysmMinion* Second = Player.Gadget(6.0f);
	if (!TestNotNull(TEXT("set-up: the first gadget is placed"), First)
		|| !TestNotNull(TEXT("set-up: the second gadget is placed"), Second))
	{
		return false;
	}
	TestEqual(TEXT("the first gadget's empowerment reserves nothing"), First->ExtraReservedFervour, 0.0f, 0.001f);
	TestEqual(TEXT("and counts 6"), First->EmpoweredFervour, 6.0f, 0.001f);
	TestEqual(TEXT("control: a second at once reserves 6 less 3: 3"), Second->ExtraReservedFervour, 3.0f, 0.001f);
	Scope.World->TimeSeconds += 15.1f;
	const ACataclysmMinion* Third = Player.Gadget(9.0f);
	if (!TestNotNull(TEXT("set-up: the third gadget is placed"), Third))
	{
		return false;
	}
	TestEqual(TEXT("a third 15.1 seconds after the first reserves nothing again"), Third->ExtraReservedFervour, 0.0f,
			  0.001f);
	TestEqual(TEXT("and counts 6"), Third->EmpoweredFervour, 6.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// S6 and S7. Reinforced Housing: a reserve after the first trigger, or the trap used up
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveReinforcedHousingTest,
	"Cataclysm.SaboteurReserve.ReinforcedHousingAtEightPointsReservesSevenOnceAfterTheFirstTrigger")
{
	using namespace CataclysmSaboteurReserveTest;
	// EIGHT POINTS: 15 less 8, 7. A trap placed holds its 5; its first trigger keeps it standing and reserves 7 more; a
	// second trigger, its 3 seconds over, reserves nothing more and spends nothing. THE CONTROL: before any trigger the
	// trap holds nothing more.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	if (!SaboteurReserveMade(*this, Player, {{ReserveNodeReinforcedHousing, 8}}))
	{
		return false;
	}
	FSaboteurReserveLog Log;
	ACataclysmMinion* Trap = Player.Trap(3.0f);
	if (!TestNotNull(TEXT("set-up: a trap is placed"), Trap))
	{
		return false;
	}
	TestEqual(TEXT("control: before any trigger the trap holds nothing more"), Trap->ExtraReservedFervour, 0.0f, 0.001f);
	TestEqual(TEXT("control: and its player reserves its 5"), Player.Reserved(), 5.0f, 0.001f);
	if (!TestTrue(TEXT("set-up: the trap's first trigger casts"), Trap->TriggerSkillTrap(nullptr)))
	{
		return false;
	}
	if (!TestTrue(TEXT("the trap still stands after its first trigger"), IsValid(Trap) && !Trap->IsActorBeingDestroyed()))
	{
		return false;
	}
	TestEqual(TEXT("and reserves 7 more"), Trap->ExtraReservedFervour, 7.0f, 0.001f);
	TestEqual(TEXT("so its player reserves 12"), Player.Reserved(), 12.0f, 0.001f);
	TestEqual(TEXT("one line names Reinforced Housing"), Log.Count(TEXT("Reinforced Housing +7.0")), 1);
	const float HeldBefore = Player.Held();
	Scope.World->TimeSeconds += ACataclysmMinion::SkillTrapKeptSeconds + 0.25f;
	if (!TestTrue(TEXT("set-up: the trap's second trigger casts"), Trap->TriggerSkillTrap(nullptr)))
	{
		return false;
	}
	TestTrue(TEXT("the trap still stands after its second trigger"), IsValid(Trap) && !Trap->IsActorBeingDestroyed());
	TestEqual(TEXT("and reserves nothing more"), Trap->ExtraReservedFervour, 7.0f, 0.001f);
	TestEqual(TEXT("nor writes another Reinforced Housing line"), Log.Count(TEXT("Reinforced Housing")), 1);
	// NOT LOWERED, rather than unchanged: a War rate may pay Fervour for a trap triggered.
	TestTrue(TEXT("and spends nothing: the pool is not lowered"), Player.Held() >= HeldBefore - 0.001f);
	return true;
}

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveReinforcedHousingNoRoomTest,
	"Cataclysm.SaboteurReserve.ReinforcedHousingWithNoRoomForItsReserveUsesTheTrapUp")
{
	using namespace CataclysmSaboteurReserveTest;
	// EIGHT POINTS, A POOL OF 11: the trap's 5 leaves room for 6, and the 7 do not fit, so the first trigger uses the trap
	// up, as a trap without the node is, and its 5 come back.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	if (!SaboteurReserveMade(*this, Player, {{ReserveNodeReinforcedHousing, 8}}, /*Maximum=*/11.0f, /*Current=*/0.0f))
	{
		return false;
	}
	ACataclysmMinion* Trap = Player.Trap(3.0f);
	if (!TestNotNull(TEXT("set-up: a trap is placed"), Trap)
		|| !TestEqual(TEXT("set-up: it reserves its 5"), Player.Reserved(), 5.0f, 0.001f))
	{
		return false;
	}
	if (!TestTrue(TEXT("set-up: the trap's first trigger casts"), Trap->TriggerSkillTrap(nullptr)))
	{
		return false;
	}
	TestTrue(TEXT("with no room for the 7 the trap is used up"), !IsValid(Trap) || Trap->IsActorBeingDestroyed());
	TestEqual(TEXT("and its player reserves nothing"), Player.Reserved(), 0.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// S8. Hot Deploy: what the gadgets reserve, counting at most 50
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveHotDeployTest,
	"Cataclysm.SaboteurReserve.HotDeployAtEightPointsCountsWhatGadgetsReserveUpToFifty")
{
	using namespace CataclysmSaboteurReserveTest;
	// EIGHT POINTS: 16% gadget attack speed for every whole 10 the gadgets reserve, at most 5 steps. One gadget, 15: one
	// step, 0.16. Three, 45: four, 0.64. Four, 60: capped at five, 0.8, not 0.96. THE CONTROL is the reading with no
	// gadget, nothing reserved.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	if (!SaboteurReserveMade(*this, Player, {{ReserveNodeHotDeploy, 8}}))
	{
		return false;
	}
	const float Before = Player.GadgetAttackSpeedUnnamed();
	if (!TestNotNull(TEXT("set-up: the first gadget is placed"), Player.Gadget(3.0f)))
	{
		return false;
	}
	TestEqual(TEXT("one gadget reserving 15: one step, 0.16"), Player.GadgetAttackSpeedUnnamed() - Before, 0.16f, 0.0001f);
	if (!TestNotNull(TEXT("set-up: a second gadget"), Player.Gadget(6.0f))
		|| !TestNotNull(TEXT("set-up: a third gadget"), Player.Gadget(9.0f)))
	{
		return false;
	}
	TestEqual(TEXT("three reserving 45: four steps, 0.64"), Player.GadgetAttackSpeedUnnamed() - Before, 0.64f, 0.0001f);
	if (!TestNotNull(TEXT("set-up: a fourth gadget"), Player.Gadget(12.0f)))
	{
		return false;
	}
	TestEqual(TEXT("set-up: the four reserve 60"), Player.Reserved(), 60.0f, 0.001f);
	TestEqual(TEXT("four reserving 60: counted at 50, five steps, 0.8 and not 0.96"),
			  Player.GadgetAttackSpeedUnnamed() - Before, 0.8f, 0.0001f);
	return true;
}

// ---------------------------------------------------------------------------
// S9. Calculated Chaos keeps its drain
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveCalculatedChaosTest,
	"Cataclysm.SaboteurReserve.CalculatedChaosStillDrainsAndTheLogNamesTheUnreservedTrap")
{
	using namespace CataclysmSaboteurReserveTest;
	// THE ONE NAMED EXCEPTION: a pool of 4 has no room for a trap's 5, so Calculated Chaos places it unreserved, and it
	// drains 5 a second: 2.5 over half a second, 0.5 over a tenth. The log sums the two as "unreserved skill trap", once
	// the second comes more than a second after the first.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	if (!SaboteurReserveMade(*this, Player, {{ReserveNodeCalculatedChaos, 1}}, /*Maximum=*/4.0f, /*Current=*/4.0f))
	{
		return false;
	}
	FSaboteurReserveLog Log;
	ACataclysmMinion* Trap = Player.Trap(3.0f);
	if (!TestNotNull(TEXT("set-up: with no room, Calculated Chaos places the trap"), Trap))
	{
		return false;
	}
	TestTrue(TEXT("unreserved"), Trap->bSkillTrapUnreserved);
	TestEqual(TEXT("so it holds nothing back"), Trap->ReservedFervourInAll(), 0.0f, 0.001f);
	Trap->StepUnreservedSkillTrap(0.5f);
	TestEqual(TEXT("half a second drains 2.5"), Player.Held(), 1.5f, 0.001f);
	Scope.World->TimeSeconds += 1.2f;
	Trap->StepUnreservedSkillTrap(0.1f);
	TestEqual(TEXT("and a tenth 0.5 more"), Player.Held(), 1.0f, 0.001f);
	TestEqual(TEXT("one summed line names the unreserved skill trap"),
			  Log.Count(TEXT("FERVOUR unreserved skill trap over ")), 1);
	return true;
}

// ---------------------------------------------------------------------------
// S10. A gadget's death gives back the whole reserve
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveReleaseTest,
	"Cataclysm.SaboteurReserve.AGadgetsDeathGivesBackItsBaseAndItsExtra")
{
	using namespace CataclysmSaboteurReserveTest;
	// STEADY POWER 1 AND OVERCHARGE 6: a gadget holds 15, 2 and 6, 23. Destroyed, its player reserves nothing, and the
	// log's release line gives back the 23.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	if (!SaboteurReserveMade(*this, Player, {{ReserveNodeSteadyPower, 1}, {ReserveNodeOvercharge, 6}}))
	{
		return false;
	}
	FSaboteurReserveLog Log;
	ACataclysmMinion* Gadget = Player.Gadget(3.0f);
	if (!TestNotNull(TEXT("set-up: the gadget is placed"), Gadget))
	{
		return false;
	}
	TestEqual(TEXT("it holds 15, 2 and 6: 23"), Gadget->ReservedFervourInAll(), 23.0f, 0.001f);
	TestEqual(TEXT("as its player reserves"), Player.Reserved(), 23.0f, 0.001f);
	Gadget->Destroy();
	TestEqual(TEXT("destroyed, its player reserves nothing"), Player.Reserved(), 0.0f, 0.001f);
	TestEqual(TEXT("and one line gives back the 23: FERVOUR RESERVE SkillGadget -23.0: reserved 0.0 of 100.0"),
			  Log.Count(TEXT("FERVOUR RESERVE SkillGadget -23.0: reserved 0.0 of 100.0")), 1);
	return true;
}

// ---------------------------------------------------------------------------
// L1 and L2. A level change re-prices the base and keeps the extra
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveLevelChangeTest,
	"Cataclysm.SaboteurReserve.ALevelChangeRepricesTheBaseAndKeepsTheExtra")
{
	using namespace CataclysmSaboteurReserveTest;
	// STEADY POWER 1: a gadget holds 15 and 2. The Heavy slot's skill raised to level 10 re-prices the base to 15 x
	// 0.72028 and leaves the 2.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	if (!SaboteurReserveMade(*this, Player, {{ReserveNodeSteadyPower, 1}}))
	{
		return false;
	}
	const ACataclysmMinion* Gadget = Player.Gadget(3.0f);
	if (!TestNotNull(TEXT("set-up: the gadget is placed"), Gadget)
		|| !TestEqual(TEXT("set-up: it holds 15 and 2"), Gadget->ReservedFervourInAll(), 17.0f, 0.001f))
	{
		return false;
	}
	const FName Heavy = UCataclysmSkillLevels::RowInSlot(Player.Character, ECataclysmAbilitySlot::Heavy);
	// THE CHARACTER FIRST: a skill's level is capped by the character's, and the shared set-up's level 10 holds it at 4.
	Player.State->SetLevelAndExperience(UCataclysmSkillLevels::PairedCharacterLevel(10), 0);
	Player.State->SetSkillExperience(Heavy, UCataclysmSkillLevels::ExperienceToReach(10));
	if (!TestEqual(TEXT("set-up: the Heavy slot's skill is at level 10"), Player.State->SkillLevelOf(Heavy), 10))
	{
		return false;
	}
	TestEqual(TEXT("the base is re-priced to 15 x 0.72028"), Gadget->ReservedFervour, 15.0f * SaboteurReserveAtTen,
			  0.01f);
	TestEqual(TEXT("and the 2 are kept"), Gadget->ExtraReservedFervour, 2.0f, 0.001f);
	TestEqual(TEXT("so the player reserves both"), Player.Reserved(), 15.0f * SaboteurReserveAtTen + 2.0f, 0.01f);
	return true;
}

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveBoltedLevelChangeTest,
	"Cataclysm.SaboteurReserve.ABoltedGadgetsWholeReserveSurvivesALevelChange")
{
	using namespace CataclysmSaboteurReserveTest;
	// STEADY POWER 1: two gadgets of 17. The first absorbs the second (Bolted Together), so it holds its 15 and 2 + 17 =
	// 19 more, 34 in all. A level change re-prices only the first's own base: 10.8 and the 19 kept. The absorbed base is
	// held at the 15 it had when bolted, the known limit the code states.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	if (!SaboteurReserveMade(*this, Player, {{ReserveNodeSteadyPower, 1}}))
	{
		return false;
	}
	ACataclysmMinion* Into = Player.Gadget(3.0f);
	ACataclysmMinion* Absorbed = Player.Gadget(6.0f);
	if (!TestNotNull(TEXT("set-up: the first gadget"), Into) || !TestNotNull(TEXT("set-up: the second gadget"), Absorbed))
	{
		return false;
	}
	Into->AbsorbGadget(Absorbed);
	TestEqual(TEXT("bolted, the first holds its 15"), Into->ReservedFervour, 15.0f, 0.001f);
	TestEqual(TEXT("and 2 + 17 more"), Into->ExtraReservedFervour, 19.0f, 0.001f);
	TestEqual(TEXT("so the player still reserves 34"), Player.Reserved(), 34.0f, 0.001f);
	const FName Heavy = UCataclysmSkillLevels::RowInSlot(Player.Character, ECataclysmAbilitySlot::Heavy);
	// THE CHARACTER FIRST: a skill's level is capped by the character's, and the shared set-up's level 10 holds it at 4.
	Player.State->SetLevelAndExperience(UCataclysmSkillLevels::PairedCharacterLevel(10), 0);
	Player.State->SetSkillExperience(Heavy, UCataclysmSkillLevels::ExperienceToReach(10));
	TestEqual(TEXT("a level change re-prices its own base"), Into->ReservedFervour, 15.0f * SaboteurReserveAtTen, 0.01f);
	TestEqual(TEXT("and keeps the 19"), Into->ExtraReservedFervour, 19.0f, 0.001f);
	TestEqual(TEXT("so the player reserves both"), Player.Reserved(), 15.0f * SaboteurReserveAtTen + 19.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// B1. Bolting brings the reserve, and what the reserve paid for counts once
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveBoltedEmpowermentTest,
	"Cataclysm.SaboteurReserve.ABoltedGadgetBringsItsReserveWhileOverchargeAndOverclockCountOnce")
{
	using namespace CataclysmSaboteurReserveTest;
	// OVERCHARGE 6 AND OVERCLOCK 6: two gadgets each reserve 12 more and count 6 of each. The first absorbs the second and
	// still counts 6 of each: "The damage from Overcharge and the attack speed from Overclock count only once" (line 25 of
	// the Saboteur's changes, approved 2026-12-21; until then it counted 12 of each). It holds 12 + 27 more, so the player
	// still reserves 54. A third whose two figures differ shows that the larger of each stays.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	if (!SaboteurReserveMade(*this, Player, {{ReserveNodeOvercharge, 6}, {ReserveNodeOverclock, 6}}))
	{
		return false;
	}
	ACataclysmMinion* Into = Player.Gadget(3.0f);
	ACataclysmMinion* Absorbed = Player.Gadget(6.0f);
	if (!TestNotNull(TEXT("set-up: the first gadget"), Into) || !TestNotNull(TEXT("set-up: the second gadget"), Absorbed)
		|| !TestEqual(TEXT("set-up: the player reserves 27 twice"), Player.Reserved(), 54.0f, 0.001f)
		|| !TestEqual(TEXT("set-up: the second counts 6 empowered too"), Absorbed->EmpoweredFervour, 6.0f, 0.001f)
		|| !TestEqual(TEXT("set-up: and 6 for Overclock"), Absorbed->OverclockFervourDrained, 6.0f, 0.001f))
	{
		return false;
	}
	const float DamageAlone = Player.GadgetIncreases(TEXT("attack_damage"), Into);
	const float SpeedAlone = Player.GadgetIncreases(TEXT("minion_attack_speed"), Into);
	TestTrue(TEXT("control: alone, Overcharge raises its damage by at least 0.6"), DamageAlone > 0.599f);
	TestTrue(TEXT("control: and Overclock its attack speed by at least 0.6"), SpeedAlone > 0.599f);
	Into->AbsorbGadget(Absorbed);
	TestEqual(TEXT("bolted, the first still counts 6 empowered"), Into->EmpoweredFervour, 6.0f, 0.001f);
	TestEqual(TEXT("and 6 for Overclock"), Into->OverclockFervourDrained, 6.0f, 0.001f);
	TestEqual(TEXT("so its damage increases as it did alone"), Player.GadgetIncreases(TEXT("attack_damage"), Into),
			  DamageAlone, 0.0001f);
	TestEqual(TEXT("and its attack speed"), Player.GadgetIncreases(TEXT("minion_attack_speed"), Into), SpeedAlone, 0.0001f);
	TestEqual(TEXT("while it holds 12 + 27 more"), Into->ExtraReservedFervour, 39.0f, 0.001f);
	TestEqual(TEXT("so the player still reserves 54"), Player.Reserved(), 54.0f, 0.001f);

	ACataclysmMinion* Unequal = Player.Gadget(9.0f);
	if (!TestNotNull(TEXT("set-up: a third gadget"), Unequal))
	{
		return false;
	}
	Unequal->EmpoweredFervour = 8.0f;
	Unequal->OverclockFervourDrained = 2.0f;
	Into->AbsorbGadget(Unequal);
	TestEqual(TEXT("of 6 and 8 the 8 stays"), Into->EmpoweredFervour, 8.0f, 0.001f);
	TestEqual(TEXT("and of 6 and 2 the 6"), Into->OverclockFervourDrained, 6.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// BO. Bound Offering counts the extra as Fervour spent
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveBoundOfferingTest,
	"Cataclysm.SaboteurReserve.BoundOfferingCountsTheExtraReserveAsFervourSpent")
{
	using namespace CataclysmSaboteurReserveTest;
	// THE ROWS BY HAND, since Bound Offering is a Death tree node: Steady Power's `gadget_extra_reserve` 2, Bound
	// Offering's `reserved_fervour_spent_percent` at one point, 15, and a probe line reading the Fervour spent in the
	// last 5 seconds (`class_resource_spent_recently`) in steps of 0.001. Each placing is 5.1 seconds after the last, so
	// the probe reads that placing alone. THE CONTROL: without Bound Offering a gadget of 15 + 2 counts nothing. With it,
	// a gadget holding only its 15 counts 2.25, and one holding 15 + 2 counts 2.55: 15% of the base and the extra.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	if (!SaboteurReserveMade(*this, Player, {}))
	{
		return false;
	}
	const FName Probe(TEXT("saboteur_reserve_spent_probe"));
	const auto Holds = [&Player, Probe](float Extra, float OfferingPercent)
	{
		TMap<FName, FCataclysmStatInputs> Lines;
		const auto Flat = [&Lines](FName Stat, float Value)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Value;
			FCataclysmStatInputs& Line = Lines.FindOrAdd(Stat);
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
			return &Line.Modifiers.Last();
		};
		if (Extra > 0.0f)
		{
			Flat(FName(ACataclysmMinion::GadgetExtraReserveStat), Extra);
		}
		if (OfferingPercent > 0.0f)
		{
			Flat(FName(UCataclysmCommand::ReservedFervourSpentPercentStat), OfferingPercent);
		}
		FCataclysmStatModifier* Reading = Flat(Probe, 0.001f);
		Reading->Scale = ECataclysmStatScale::PerPointOfClassResourceSpentRecently;
		Reading->ScaleStep = 0.001f;
		Player.System->SetStatInputs(MoveTemp(Lines));
	};
	const auto Spent = [&Player, Probe]()
	{
		return Player.System->StatForSkill(Probe, FGameplayTagContainer(), 0.0f);
	};

	Holds(/*Extra=*/2.0f, /*OfferingPercent=*/0.0f);
	const ACataclysmMinion* Control = Player.Gadget(3.0f);
	if (!TestNotNull(TEXT("set-up: the control's gadget"), Control)
		|| !TestEqual(TEXT("set-up: it holds 2 more"), Control->ExtraReservedFervour, 2.0f, 0.001f))
	{
		return false;
	}
	TestEqual(TEXT("control: without Bound Offering, a gadget of 15 + 2 counts nothing spent"), Spent(), 0.0f, 0.005f);

	Scope.World->TimeSeconds += 5.1f;
	Holds(/*Extra=*/0.0f, /*OfferingPercent=*/15.0f);
	if (!TestNotNull(TEXT("set-up: a gadget with no extra"), Player.Gadget(6.0f)))
	{
		return false;
	}
	TestEqual(TEXT("with Bound Offering, a gadget holding its 15 counts 15% of it: 2.25"), Spent(), 2.25f, 0.005f);

	Scope.World->TimeSeconds += 5.1f;
	Holds(/*Extra=*/2.0f, /*OfferingPercent=*/15.0f);
	const ACataclysmMinion* Gadget = Player.Gadget(9.0f);
	if (!TestNotNull(TEXT("set-up: a gadget with the extra"), Gadget)
		|| !TestEqual(TEXT("set-up: it holds 2 more"), Gadget->ExtraReservedFervour, 2.0f, 0.001f))
	{
		return false;
	}
	TestEqual(TEXT("and one holding 15 + 2 counts 15% of both: 2.55"), Spent(), 2.55f, 0.005f);
	return true;
}

// ---------------------------------------------------------------------------
// W. The worked example: five gadgets at 29 out of 236
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_RESERVE_TEST(FCataclysmSaboteurReserveWorkedExampleTest,
	"Cataclysm.SaboteurReserve.FiveFullyBuiltGadgetsReserveOneHundredAndFortyFiveOfTwoHundredAndThirtySix")
{
	using namespace CataclysmSaboteurReserveTest;
	// THE OWNER'S PLAY OF 2026-12-03 HAD A POOL OF 236 AND FIVE GADGETS OUT. With Steady Power 1, Overcharge 6, Overclock
	// 6 and Hot Deploy 8, each gadget holds 15 + 2 + 6 + 6 = 29, five 145, which leaves 91 to fill: at least 50. Hot
	// Deploy counts 50 of the 145 and gives its 0.8.
	FSaboteurReserveWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FSaboteurReservePlayer Player = SaboteurReserveSpawnPlayer(Scope.World, FVector::ZeroVector);
	if (!SaboteurReserveMade(*this, Player,
							 {{ReserveNodeSteadyPower, 1}, {ReserveNodeOvercharge, 6}, {ReserveNodeOverclock, 6},
							  {ReserveNodeHotDeploy, 8}},
							 /*Maximum=*/236.0f, /*Current=*/100.0f))
	{
		return false;
	}
	const float Before = Player.GadgetAttackSpeedUnnamed();
	for (int32 Each = 0; Each < 5; ++Each)
	{
		const ACataclysmMinion* Gadget = Player.Gadget(3.0f * static_cast<float>(Each + 1));
		if (!TestNotNull(*FString::Printf(TEXT("set-up: gadget %d is placed"), Each + 1), Gadget))
		{
			return false;
		}
		TestEqual(*FString::Printf(TEXT("gadget %d holds 15 + 2 + 6 + 6 = 29"), Each + 1), Gadget->ReservedFervourInAll(),
				  29.0f, 0.001f);
	}
	TestEqual(TEXT("five hold 145"), Player.Reserved(), 145.0f, 0.001f);
	TestTrue(TEXT("which leaves at least 50 of the 236 to fill"),
			 Player.System->MaximumClassResource() - Player.Reserved() >= 50.0f);
	TestEqual(TEXT("and Hot Deploy counts 50 of them: 0.8"), Player.GadgetAttackSpeedUnnamed() - Before, 0.8f, 0.0001f);
	return true;
}

#undef CATACLYSM_SABOTEUR_RESERVE_TEST

#endif // WITH_DEV_AUTOMATION_TESTS
