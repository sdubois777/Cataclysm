// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSkillLevels.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmSkillAssignmentWidget.h"
#include "Interface/CataclysmSkillBar.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/AssertionMacros.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE SKILL-ASSIGNMENT TOOLTIP STATES WHAT A PRESS COSTS, IN THE SKILL BAR'S WORDS. Issue #2804, ruled by the
 * coordinating session on 2026-11-21, replacing Q7's "no numbers": the owner had said of Subjugate's cost "that's all
 * the description tells you". The tooltip prices a skill through a transient template stamped from its row, so the
 * figures are read where the press reads them and the slot's fallback is not written a second time.
 *
 * THE CHECK IS THAT THE TWO SCREENS AGREE: for a skill the Staff player holds, the tooltip's cost line is the skill bar's
 * cost line for the same skill, at level 1 and again after the skill reaches level 10. The player is the possessed Staff
 * player `Cataclysm.LevelCosts.` makes, at character level 32.
 */
namespace CataclysmTooltipCostTest
{
	const FName Subjugate(TEXT("Demonic_Staff_Ultimate"));
	const FName Compel(TEXT("Demonic_Staff_Heavy"));

	struct FTooltipPlayer
	{
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;
		bool IsUsable() const { return State && Character && Slots; }
	};

	/** A possessed player of character level 32 with 1,000 mana and 150 Fervour, holding `Weapon` of `DamageType`. */
	FTooltipPlayer PlayerHolding(UWorld* World, const TCHAR* DamageType, const TCHAR* Weapon)
	{
		FTooltipPlayer Out;
		Out.State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!Out.State || !Controller || !Character)
		{
			return Out;
		}
		Controller->SetPlayerState(Out.State);
		Controller->Possess(Character);
		UCataclysmAbilitySystemComponent* System = Out.State->GetCataclysmAbilitySystemComponent();
		UCataclysmWeaponSlotsComponent* Slots = Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
		if (!System || !Slots)
		{
			return Out;
		}
		Slots->SetDamageType(DamageType);
		Slots->EquipWeaponType(Weapon);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
		Out.State->SetLevelAndExperience(32, 0);
		Out.Character = Character;
		Out.Slots = Slots;
		return Out;
	}

	FTooltipPlayer StaffPlayerIn(UWorld* World) { return PlayerHolding(World, TEXT("Demonic"), TEXT("Staff")); }

	/** The player wears one row: `Value` of `Stat`, for the skills with every tag of `Required`. */
	void Wear(const FTooltipPlayer& Player, const TCHAR* Stat, float Value, const TCHAR* Required)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = Value;
		Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Required);
		TMap<FName, FCataclysmStatInputs> Stats;
		Stats.FindOrAdd(FName(Stat)).Modifiers.Add(Row);
		Player.State->GetCataclysmAbilitySystemComponent()->SetStatInputs(MoveTemp(Stats));
	}

	const FCataclysmWeaponSkill* PoolSkill(const UCataclysmWeaponSlotsComponent* Slots, FName Row)
	{
		return Slots->GetSkillPool().FindByPredicate([Row](const FCataclysmWeaponSkill& Skill) { return Skill.RowName == Row; });
	}

	/** The skill bar's cost line for the box in `Slot`, or "(no box)". */
	FString BarLine(ACataclysmPlayerCharacter* Character, ECataclysmAbilitySlot Slot)
	{
		const TArray<FCataclysmSkillBarSlot> Bar = UCataclysmSkillBar::Read(Character);
		const FCataclysmSkillBarSlot* Box =
			Bar.FindByPredicate([Slot](const FCataclysmSkillBarSlot& One) { return One.Slot == Slot; });
		return Box ? UCataclysmSkillBar::CostLineFor(*Box) : FString(TEXT("(no box)"));
	}

	TArray<FString> LinesOf(const FString& Tip)
	{
		TArray<FString> Lines;
		Tip.ParseIntoArray(Lines, TEXT("\n"), /*InCullEmpty=*/false);
		return Lines;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTooltipCostAgreesWithTheBarTest,
	"Cataclysm.TooltipCost.TheAssignmentTooltipStatesTheCostTheSkillBarStates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTooltipCostAgreesWithTheBarTest::RunTest(const FString&)
{
	using namespace CataclysmTooltipCostTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FTooltipPlayer Player = StaffPlayerIn(World);
	const FCataclysmWeaponSkill* Take = Player.IsUsable() ? PoolSkill(Player.Slots, Subjugate) : nullptr;
	const FCataclysmWeaponSkill* Lance = Player.IsUsable() ? PoolSkill(Player.Slots, Compel) : nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player whose Staff's pool holds Subjugate and Compel"), Take && Lance))
	{
		return false;
	}

	// AT LEVEL 1: seven lines, the cost fourth in the bar's own words, the burn it lays under it (the owner, 2026-12-28),
	// and the tags last (the owner, 2026-12-27).
	const TArray<FString> AtOne =
		LinesOf(UCataclysmSkillAssignmentWidget::ToolTipFor(*Take, ECataclysmAbilitySlot::Ultimate, Player.State));
	const FString BarAtOne = BarLine(Player.Character, ECataclysmAbilitySlot::Ultimate);
	if (!TestEqual(TEXT("the tooltip has seven lines: name, slot, weapon, cost, ailment, description, tags"), AtOne.Num(), 7))
	{
		return false;
	}
	TestTrue(TEXT("its fourth line is a cost"), AtOne[3].StartsWith(TEXT("Costs ")));
	TestEqual(TEXT("in the skill bar's words for the same skill"), AtOne[3], BarAtOne);
	TestTrue(*FString::Printf(TEXT("the ailment it lays under the cost: %s"), *AtOne[4]), AtOne[4].StartsWith(TEXT("Burn: ")));
	TestEqual(TEXT("and the description after it"), AtOne[5], Take->Description);
	TestTrue(*FString::Printf(TEXT("and its tags last: %s"), *AtOne[6]), AtOne[6].StartsWith(TEXT("Tags: Demonic, Ultimate")));
	TestEqual(TEXT("a skill never used is priced at level 1, as the bar prices it"),
			  LinesOf(UCataclysmSkillAssignmentWidget::ToolTipFor(*Lance, ECataclysmAbilitySlot::Heavy, Player.State))[3],
			  BarLine(Player.Character, ECataclysmAbilitySlot::Heavy));
	// AND BOTH STATE COMPEL'S USE TIME, a Heavy with no cooldown since 2026-12-16. The equality above would hold if
	// neither did: until the whole run of 2026-12-16 the bar's line ended "No cooldown." while the tooltip's stated it.
	TestTrue(*FString::Printf(TEXT("the bar's line for the Heavy states its use time: %s"),
							  *BarLine(Player.Character, ECataclysmAbilitySlot::Heavy)),
			 BarLine(Player.Character, ECataclysmAbilitySlot::Heavy).Contains(TEXT("No cooldown; each use takes ")));

	// AT LEVEL 10: both move, together.
	Player.State->SetSkillExperience(Subjugate, UCataclysmSkillLevels::ExperienceToReach(10));
	TestEqual(TEXT("set-up: Subjugate is at level 10"), Player.State->SkillLevelOf(Subjugate), 10);
	const TArray<FString> AtTen =
		LinesOf(UCataclysmSkillAssignmentWidget::ToolTipFor(*Take, ECataclysmAbilitySlot::Ultimate, Player.State));
	const FString BarAtTen = BarLine(Player.Character, ECataclysmAbilitySlot::Ultimate);
	if (TestEqual(TEXT("still seven lines"), AtTen.Num(), 7))
	{
		TestEqual(TEXT("at level 10 the tooltip states the bar's level 10 cost"), AtTen[3], BarAtTen);
		TestFalse(TEXT("which is not level 1's"), AtTen[3] == AtOne[3]);
	}

	// CONTROL: WITH NO HOLDER, THE OTHER FIVE LINES, NO COST AND NO CHANCE.
	const FString Bare = UCataclysmSkillAssignmentWidget::ToolTipFor(*Take, ECataclysmAbilitySlot::Ultimate);
	TestEqual(TEXT("CONTROL: with no holder the tooltip is its other five lines"), LinesOf(Bare).Num(), 5);
	TestFalse(TEXT("CONTROL: and names no cost"), Bare.Contains(TEXT("Costs ")));
	AddInfo(FString::Printf(TEXT("TOOLTIP COST: level 1 \"%s\"; level 10 \"%s\""), *AtOne[3], *AtTen[3]));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTooltipCostMachinesTest,
	"Cataclysm.TooltipCost.TheScreenNamesWhatEachMachineReservesAsTheBarDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The War Spear's Ballista (one gadget) and Iron Fortress (two ballistas and three traps), 2026-12-23. */
bool FCataclysmTooltipCostMachinesTest::RunTest(const FString&)
{
	using namespace CataclysmTooltipCostTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FTooltipPlayer Player = PlayerHolding(World, TEXT("War"), TEXT("Spear"));
	struct FCase { const TCHAR* Row; ECataclysmAbilitySlot Slot; const TCHAR* Says; };
	for (const FCase& Case : {
			FCase{TEXT("War_Spear_Special"), ECataclysmAbilitySlot::Special, TEXT("Each gadget reserves ")},
			FCase{TEXT("War_Spear_Ultimate"), ECataclysmAbilitySlot::Ultimate, TEXT("Each machine reserves ")}})
	{
		const FCataclysmWeaponSkill* Skill = Player.IsUsable() ? PoolSkill(Player.Slots, FName(Case.Row)) : nullptr;
		if (!TestNotNull(*FString::Printf(TEXT("set-up: the Spear's pool holds %s"), Case.Row), Skill))
		{
			return false;
		}
		const FString Screen = UCataclysmSkillAssignmentWidget::CostLineFor(*Skill, Player.State);
		TestTrue(*FString::Printf(TEXT("**%s: the screen says it** (%s)"), Case.Row, *Screen), Screen.Contains(Case.Says));
		TestEqual(*FString::Printf(TEXT("%s: in the skill bar's words"), Case.Row), Screen, BarLine(Player.Character, Case.Slot));
	}
	return true;
}

// ---------------------------------------------------------------------------
// Every built skill is priced on an object nobody holds, 2026-12-23
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTooltipCostNoEngineErrorTest,
	"Cataclysm.TooltipCost.EveryBuiltSkillIsPricedWithoutOneEngineError",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's log of 2026-12-23 holds one stop of 0.65 seconds as the skill screen opened: a buff skill the screen had
 * made to price it asked the engine who held it, and the engine wrote a whole call stack. THE COUNT OF THE ENGINE'S FAILED
 * CHECKS DOES NOT MOVE over the tooltip of every built skill of the table. A check that failed once is silent for the rest
 * of the program, so `core.EnsureState` is moved for the length of the test, which makes each speak again, and put back.
 */
bool FCataclysmTooltipCostNoEngineErrorTest::RunTest(const FString&)
{
	using namespace CataclysmTooltipCostTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FTooltipPlayer Player = StaffPlayerIn(World);
	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	IConsoleVariable* EnsureState = IConsoleManager::Get().FindConsoleVariable(TEXT("core.EnsureState"));
	if (!TestTrue(TEXT("set-up: a possessed player, the skill table and the engine's setting"),
				  Player.IsUsable() && Table && EnsureState))
	{
		return false;
	}
	TArray<FString> Weapons;
	TArray<FString> DamageTypes;
	int32 BuiltRows = 0;
	Table->ForeachRow<FCataclysmWeaponSkillRow>(TEXT("TooltipCost"),
		[&](const FName&, const FCataclysmWeaponSkillRow& Row)
		{
			Weapons.AddUnique(Row.WeaponType);
			DamageTypes.AddUnique(Row.DamageType);
			BuiltRows += Row.Shape.IsEmpty() ? 0 : 1;
		});

	const int32 StateBefore = EnsureState->GetInt();
	EnsureState->Set(StateBefore % 255 + 1, ECVF_SetByConsole);
	ON_SCOPE_EXIT { EnsureState->Set(StateBefore, ECVF_SetByConsole); };
	const SIZE_T FailedBefore = FDebug::GetNumEnsureFailures();
	TSet<FName> Priced;
	// ONE WEAPON AND ONE DAMAGE TYPE AT A TIME: together, a weapon's own aura keeps its damage type's aura out of the pool.
	TArray<FCataclysmWeaponSkill> Every;
	for (const FString& Weapon : Weapons)
	{
		for (const FString& DamageType : DamageTypes)
		{
			Every.Append(UCataclysmWeaponSkills::PoolForEveryWeaponCarryingEveryType(Table, {Weapon}, {DamageType}));
		}
	}
	for (const FCataclysmWeaponSkill& Skill : Every)
	{
		if (!UCataclysmWeaponSkills::IsBuilt(Skill) || Priced.Contains(Skill.RowName))
		{
			continue;
		}
		const SIZE_T FailedYet = FDebug::GetNumEnsureFailures();
		const FString Tip = UCataclysmSkillAssignmentWidget::ToolTipFor(Skill, ECataclysmAbilitySlot::None, Player.State);
		if (FDebug::GetNumEnsureFailures() != FailedYet || !Tip.Contains(TEXT("\nCosts ")))
		{
			AddError(FString::Printf(TEXT("%s: an engine check failed, or no cost is stated: %s"),
									 *Skill.RowName.ToString(), *Tip));
		}
		Priced.Add(Skill.RowName);
	}
	TestEqual(TEXT("NO CHECK OF THE ENGINE FAILED"), static_cast<int64>(FDebug::GetNumEnsureFailures() - FailedBefore),
			  static_cast<int64>(0));
	TestEqual(TEXT("and every row of the table that names a shape was priced"), Priced.Num(), BuiltRows);
	TestTrue(*FString::Printf(TEXT("control: that is more than a hundred skills: %d"), Priced.Num()), Priced.Num() > 100);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTooltipCostHeldAuraTest,
	"Cataclysm.TooltipCost.ABuffHeldAsAnAuraStatesItsReservationAndNoCooldown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Burning Wrath becomes an aura you hold: no duration and no cooldown, reserving mana while it is on" (DEM-GAX-P-5). With
 * the row worn the screen and the skill bar both state it free, with no cooldown, and 250 of 1,000 mana held; the box is
 * unaffordable when 900 are held already. THE CONTROL is the same skill without the row: mana and its cooldown.
 */
bool FCataclysmTooltipCostHeldAuraTest::RunTest(const FString&)
{
	using namespace CataclysmTooltipCostTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FTooltipPlayer Player = PlayerHolding(World, TEXT("Demonic"), TEXT("Greataxe"));
	const FCataclysmWeaponSkill* Wrath =
		Player.IsUsable() ? PoolSkill(Player.Slots, FName(TEXT("Demonic_Greataxe_Support"))) : nullptr;
	if (!TestNotNull(TEXT("set-up: a Greataxe player whose pool holds Burning Wrath"), Wrath))
	{
		return false;
	}
	const FString Timed = UCataclysmSkillAssignmentWidget::CostLineFor(*Wrath, Player.State);
	TestTrue(*FString::Printf(TEXT("control: without the row it costs mana and waits a cooldown: %s"), *Timed),
			 Timed.Contains(TEXT(" mana. ")) && Timed.Contains(TEXT(" s cooldown.")) && !Timed.Contains(TEXT("Reserves")));
	TestEqual(TEXT("control: and the skill bar says the same"), BarLine(Player.Character, ECataclysmAbilitySlot::Support),
			  Timed);

	Wear(Player, UCataclysmSelfBuffSkill::BuffHeldAsAuraStat, 1.0f,
		 TEXT("Item.Weapon.Greataxe, Element.Demonic, Slot.Support"));
	const FString Expected = TEXT("Costs nothing. No cooldown. Reserves 250 mana while on.");
	TestEqual(TEXT("WITH THE ROW THE SCREEN STATES THE RESERVATION"),
			  UCataclysmSkillAssignmentWidget::CostLineFor(*Wrath, Player.State), Expected);
	TestEqual(TEXT("AND SO DOES THE SKILL BAR"), BarLine(Player.Character, ECataclysmAbilitySlot::Support), Expected);

	const auto Affordable = [&Player]
	{
		const TArray<FCataclysmSkillBarSlot> Bar = UCataclysmSkillBar::Read(Player.Character);
		const FCataclysmSkillBarSlot* Box = Bar.FindByPredicate(
			[](const FCataclysmSkillBarSlot& One) { return One.Slot == ECataclysmAbilitySlot::Support; });
		return Box && Box->bAffordable;
	};
	TestTrue(TEXT("control: with all of the mana free the box shows it as ready"), Affordable());
	UCataclysmAbilitySystemComponent* System = Player.State->GetCataclysmAbilitySystemComponent();
	System->HoldAuraReservation(Player.State, FGameplayAbilitySpecHandle(), 900.0f, /*bFromHealth=*/false);
	TestEqual(TEXT("set-up: 900 of the mana is held already"), System->AuraReservationOf(Player.State), 900.0f, 0.01f);
	TestFalse(TEXT("WITH NO ROOM FOR THE RESERVATION THE BOX SHOWS IT AS UNAFFORDABLE"), Affordable());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTooltipCostRowCooldownTest,
	"Cataclysm.TooltipCost.TheScreenStatesTheCooldownAWornRowSets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A worn row that sets a skill's cooldown (Gallows Chain's "but its cooldown is 4 seconds") is stated on the screen, which
 * prices an object nobody holds, as it is on the skill bar. Here 4 seconds on the Staff's Support skill, whose own is 12.
 */
bool FCataclysmTooltipCostRowCooldownTest::RunTest(const FString&)
{
	using namespace CataclysmTooltipCostTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FTooltipPlayer Player = StaffPlayerIn(World);
	const FCataclysmWeaponSkill* Quarry =
		Player.IsUsable() ? PoolSkill(Player.Slots, FName(TEXT("Demonic_Staff_Support"))) : nullptr;
	if (!TestNotNull(TEXT("set-up: a Staff player whose pool holds Quarry"), Quarry))
	{
		return false;
	}
	TestTrue(TEXT("control: without the row, its own 12 s"),
			 UCataclysmSkillAssignmentWidget::CostLineFor(*Quarry, Player.State).Contains(TEXT(" 12 s cooldown")));
	Wear(Player, UCataclysmGameplayAbility::SkillCooldownSecondsStat, 4.0f, TEXT("Item.Weapon.Staff, Slot.Support"));
	const FString Screen = UCataclysmSkillAssignmentWidget::CostLineFor(*Quarry, Player.State);
	TestTrue(*FString::Printf(TEXT("WITH THE ROW, 4 S: %s"), *Screen), Screen.Contains(TEXT(" 4 s cooldown")));
	TestEqual(TEXT("as the skill bar states"), BarLine(Player.Character, ECataclysmAbilitySlot::Support), Screen);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
