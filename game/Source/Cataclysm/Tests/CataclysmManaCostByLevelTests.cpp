// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSkillLevels.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmSkillAssignmentWidget.h"
#include "Interface/CataclysmSkillBar.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A SKILL'S MANA COST RISES SLOWLY WITH ITS LEVEL, TO ABOUT 1.5 TIMES AT LEVEL 20. Issue #3021.
 *
 * The owner, 2026-12-02: "as skills level their man costs should go up probably, but not in a flat manner because we
 * still want them to be playable for players as they're leveling"; and on 2026-12-21 the owner took the coordinating
 * session's pick of about 1.5 times at level 20. Its Fervour cost and what it reserves keep falling
 * (`Cataclysm.LevelCosts.`). Until 2026-12-21 the mana cost fell with them.
 *
 * THE PLAYER IS THE ONE `Cataclysm.LevelCosts.` MAKES, possessed and holding a Demonic Staff and its skills. Copied into
 * this file's own namespace, because the module is built as a unity blob. Its character is at level 70, which is what a
 * skill level of 20 is paired with, so a skill can reach 20.
 */
namespace CataclysmManaCostByLevelTest
{
	using Levels = UCataclysmSkillLevels;
	const FName Subjugate(TEXT("Demonic_Staff_Ultimate"));
	const FName Compel(TEXT("Demonic_Staff_Heavy"));

	/** 1.0216 to the ninth and to the nineteenth, written out rather than read back from the code under test. */
	constexpr float ManaAtTen = 1.21207f;
	constexpr float ManaAtTwenty = 1.50085f;

	struct FManaPlayer
	{
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;
		UCataclysmAbilitySystemComponent* Abilities = nullptr;
		bool IsUsable() const { return State && Character && Slots && Abilities; }
	};

	FManaPlayer StaffPlayerIn(UWorld* World)
	{
		FManaPlayer Out;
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
		Slots->SetDamageType(TEXT("Demonic"));
		Slots->EquipWeaponType(TEXT("Staff"));
		Out.State->SetLevelAndExperience(70, 0);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
		Out.Character = Character;
		Out.Slots = Slots;
		Out.Abilities = System;
		return Out;
	}

	const UCataclysmSkillTemplate* SkillOfRow(const UCataclysmAbilitySystemComponent* Abilities, FName Row)
	{
		for (const FGameplayAbilitySpec& Spec : Abilities->GetActivatableAbilities())
		{
			const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			if (Skill && Skill->SkillRow == Row)
			{
				return Skill;
			}
		}
		return nullptr;
	}

	/** Puts the skill at `Level` and says whether it stands there. */
	bool PutAtLevel(FAutomationTestBase& Test, const FManaPlayer& Player, FName Row, int32 Level)
	{
		Player.State->SetSkillExperience(Row, Levels::ExperienceToReach(Level));
		return Test.TestEqual(FString::Printf(TEXT("set-up: %s is at level %d"), *Row.ToString(), Level),
							  Player.State->SkillLevelOf(Row), Level);
	}
}

// --------------------------------------------------------------------------------------------------------------------
// MC1. The factor: 1 at level 1, 1.0216 a level, about 1.5 at level 20, dearer at every level, clamped at both ends.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmManaCostByLevelFactorTest,
	"Cataclysm.ManaCostByLevel.EachLevelRaisesAManaCostAndLevelTwentyCostsOneAndAHalfTimes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmManaCostByLevelFactorTest::RunTest(const FString&)
{
	using namespace CataclysmManaCostByLevelTest;
	TestEqual(TEXT("level 1 costs what the skill states"), Levels::ManaCostFactor(1), 1.0);
	TestEqual(TEXT("level 10 costs 1.0216 to the ninth of it"), static_cast<float>(Levels::ManaCostFactor(10)), ManaAtTen,
			  1.0e-3f);
	TestEqual(TEXT("level 20 costs about 1.5 times it"), static_cast<float>(Levels::ManaCostFactor(20)), 1.5f, 2.0e-3f);
	for (int32 Level = Levels::FirstLevel; Level < Levels::MaxLevel; ++Level)
	{
		TestTrue(FString::Printf(TEXT("level %d costs more than level %d"), Level + 1, Level),
				 Levels::ManaCostFactor(Level + 1) > Levels::ManaCostFactor(Level));
	}
	TestEqual(TEXT("clamped above 20"), Levels::ManaCostFactor(25), Levels::ManaCostFactor(20));
	TestEqual(TEXT("and below 1"), Levels::ManaCostFactor(0), 1.0);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// MC2. A held skill's mana cost rises with its own level, and a use takes the risen cost from the pool. Its Fervour cost
// falls. CONTROL: another skill, not levelled, costs what it did.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmManaCostByLevelPaidTest,
	"Cataclysm.ManaCostByLevel.ALevelledSkillTakesMoreManaAndLessFervour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmManaCostByLevelPaidTest::RunTest(const FString&)
{
	using namespace CataclysmManaCostByLevelTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FManaPlayer Player = StaffPlayerIn(World);
	const UCataclysmSkillTemplate* Take = Player.IsUsable() ? SkillOfRow(Player.Abilities, Subjugate) : nullptr;
	const UCataclysmSkillTemplate* Lance = Player.IsUsable() ? SkillOfRow(Player.Abilities, Compel) : nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player holding the Staff's Subjugate and Compel"), Take && Lance))
	{
		return false;
	}
	const float ManaAtOne = Take->ManaCostFor(Player.Abilities);
	const float FervourAtOne = Take->FervourCostFor(Player.Abilities);
	const float CompelBefore = Lance->ManaCostFor(Player.Abilities);
	if (!TestTrue(TEXT("set-up: Subjugate costs mana and Fervour at level 1, and Compel mana"),
				  ManaAtOne > 0.0f && FervourAtOne > 0.0f && CompelBefore > 0.0f))
	{
		return false;
	}

	if (!PutAtLevel(*this, Player, Subjugate, 10))
	{
		return false;
	}
	TestEqual(TEXT("at level 10 its mana cost is 1.0216 to the ninth of level 1's"), Take->ManaCostFor(Player.Abilities),
			  ManaAtOne * ManaAtTen, 0.05f);

	if (!PutAtLevel(*this, Player, Subjugate, 20))
	{
		return false;
	}
	const float ManaNow = Take->ManaCostFor(Player.Abilities);
	TestEqual(TEXT("at level 20 about 1.5 times it"), ManaNow, ManaAtOne * ManaAtTwenty, 0.05f);
	TestEqual(TEXT("and the skill's own figure says the same"), Take->GetManaCost(), ManaNow, 0.001f);
	TestTrue(TEXT("while its Fervour cost is lower than at level 1"), Take->FervourCostFor(Player.Abilities) < FervourAtOne);
	TestEqual(TEXT("CONTROL: Compel, not levelled, costs what it did"), Lance->ManaCostFor(Player.Abilities), CompelBefore,
			  0.001f);

	// AND A USE TAKES IT.
	const FGameplayAttribute Mana = UCataclysmVitalAttributeSet::GetManaAttribute();
	const float Before = Player.Abilities->GetNumericAttribute(Mana);
	if (!TestTrue(TEXT("set-up: there is mana for it"), Before > ManaNow))
	{
		return false;
	}
	Take->ApplyCost(Take->GetCurrentAbilitySpecHandle(), Take->GetCurrentActorInfo(), Take->GetCurrentActivationInfo());
	TestEqual(TEXT("a use at level 20 takes the level 20 cost"), Before - Player.Abilities->GetNumericAttribute(Mana),
			  ManaNow, 0.01f);
	AddInfo(FString::Printf(TEXT("MANA BY LEVEL: Subjugate %.2f mana at level 1 and %.2f at 20; Fervour %.2f and %.2f"),
							ManaAtOne, ManaNow, FervourAtOne, Take->FervourCostFor(Player.Abilities)));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// MC3. The skill bar and the skill page's tooltip state the risen cost.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmManaCostByLevelShownTest,
	"Cataclysm.ManaCostByLevel.TheSkillBarAndTheSkillPageStateTheRaisedCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmManaCostByLevelShownTest::RunTest(const FString&)
{
	using namespace CataclysmManaCostByLevelTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FManaPlayer Player = StaffPlayerIn(World);
	const FCataclysmWeaponSkill* Lance = Player.IsUsable()
		? Player.Slots->GetSkillPool().FindByPredicate(
			  [](const FCataclysmWeaponSkill& Skill) { return Skill.RowName == Compel; })
		: nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player whose Staff's pool holds Compel"), Lance != nullptr))
	{
		return false;
	}
	const auto BoxNow = [&Player]()
	{
		const TArray<FCataclysmSkillBarSlot> Bar = UCataclysmSkillBar::Read(Player.Character);
		const FCataclysmSkillBarSlot* Box = Bar.FindByPredicate(
			[](const FCataclysmSkillBarSlot& One) { return One.Slot == ECataclysmAbilitySlot::Heavy; });
		return Box ? *Box : FCataclysmSkillBarSlot();
	};
	const float ShownAtOne = BoxNow().ManaCost;
	if (!TestTrue(TEXT("set-up: the bar shows a mana cost for Compel"), ShownAtOne > 0.0f)
		|| !PutAtLevel(*this, Player, Compel, 20))
	{
		return false;
	}
	const FCataclysmSkillBarSlot Box = BoxNow();
	const FString BarLine = UCataclysmSkillBar::CostLineFor(Box);
	const FString Tip = UCataclysmSkillAssignmentWidget::ToolTipFor(*Lance, ECataclysmAbilitySlot::Heavy, Player.State);
	TestEqual(TEXT("the bar's figure at level 20 is about 1.5 times level 1's"), Box.ManaCost, ShownAtOne * ManaAtTwenty,
			  0.05f);
	TestTrue(FString::Printf(TEXT("the skill page states the bar's line, \"%s\", in \"%s\""), *BarLine, *Tip),
			 BarLine.StartsWith(TEXT("Costs ")) && Tip.Contains(BarLine));
	AddInfo(FString::Printf(TEXT("SHOWN: %.2f mana at level 1; at level 20 \"%s\""), ShownAtOne, *BarLine));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// The bar read without what only its pop-up says, as the display reads it in a frame without one (issue #3032), draws the
// same bar. It is here for this file's player, whose Staff grants skills with a cost and a level.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmManaCostByLevelBarAloneTest,
	"Cataclysm.ManaCostByLevel.TheBarReadWithoutThePopUpsFactsIsTheSameBar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmManaCostByLevelBarAloneTest::RunTest(const FString&)
{
	using namespace CataclysmManaCostByLevelTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FManaPlayer Player = StaffPlayerIn(World);
	if (!TestTrue(TEXT("set-up: a possessed player with a Staff's skills"), Player.IsUsable())
		|| !PutAtLevel(*this, Player, Compel, 20))
	{
		return false;
	}

	const TArray<FCataclysmSkillBarSlot> Whole = UCataclysmSkillBar::Read(Player.Character);
	const TArray<FCataclysmSkillBarSlot> Bar = UCataclysmSkillBar::Read(Player.Character, /*bWithThePopupsFacts=*/false);
	TestEqual(TEXT("a box for every slot shown"), Whole.Num(), UCataclysmSkillBar::SlotsShown().Num());
	if (!TestEqual(TEXT("and as many without the pop-up's facts"), Bar.Num(), Whole.Num()))
	{
		return false;
	}
	int32 Described = 0;
	for (int32 Index = 0; Index < Whole.Num(); ++Index)
	{
		const FCataclysmSkillBarSlot& One = Bar[Index];
		const FCataclysmSkillBarSlot& Other = Whole[Index];
		const FString Which = FString::Printf(TEXT("box %d, \"%s\": "), Index, *Other.Name);
		TestEqual(Which + TEXT("the key"), One.Key, Other.Key);
		TestEqual(Which + TEXT("the name"), One.Name, Other.Name);
		TestEqual(Which + TEXT("the level"), One.SkillLevel, Other.SkillLevel);
		TestEqual(Which + TEXT("the level bar"), One.SkillLevelFraction, Other.SkillLevelFraction);
		TestEqual(Which + TEXT("the mana cost"), One.ManaCost, Other.ManaCost);
		TestEqual(Which + TEXT("the wait"), One.CooldownRemaining, Other.CooldownRemaining);
		TestEqual(Which + TEXT("the uses held"), One.Charges, Other.Charges);
		TestEqual(Which + TEXT("the most uses"), One.MaxCharges, Other.MaxCharges);
		TestTrue(Which + TEXT("the colour, which says whether it can be used"),
				 UCataclysmSkillBar::TintFor(One) == UCataclysmSkillBar::TintFor(Other));
		TestTrue(Which + TEXT("no description is read"), One.Description.IsEmpty());
		Described += Other.Description.IsEmpty() ? 0 : 1;
	}
	TestTrue(TEXT("control: read whole, at least one box has a description"), Described > 0);
	TestEqual(TEXT("the lines the boxes ask for above the bar"), UCataclysmSkillBar::BoxNoticesLine(Bar),
			  UCataclysmSkillBar::BoxNoticesLine(Whole));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// MC4. A row that halves mana costs halves the risen cost, and a skill nobody levels, the basic attack, stays free.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmManaCostByLevelReducedTest,
	"Cataclysm.ManaCostByLevel.ARowHalvingManaCostsHalvesTheRaisedCostAndTheBasicAttackStaysFree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmManaCostByLevelReducedTest::RunTest(const FString&)
{
	using namespace CataclysmManaCostByLevelTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FManaPlayer Player = StaffPlayerIn(World);
	const UCataclysmSkillTemplate* Lance = Player.IsUsable() ? SkillOfRow(Player.Abilities, Compel) : nullptr;
	const FGameplayTag BasicTag = CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::BasicAttack);
	const UCataclysmGameplayAbility* Swing = nullptr;
	if (Player.IsUsable())
	{
		for (const FGameplayAbilitySpec& Spec : Player.Abilities->GetActivatableAbilities())
		{
			if (Spec.GetDynamicSpecSourceTags().HasTagExact(BasicTag))
			{
				Swing = Cast<UCataclysmGameplayAbility>(Spec.GetPrimaryInstance());
			}
		}
	}
	if (!TestTrue(TEXT("set-up: a possessed player holding Compel and a basic attack"), Lance && Swing)
		|| !PutAtLevel(*this, Player, Compel, 20))
	{
		return false;
	}
	const float Whole = Lance->ManaCostFor(Player.Abilities);

	FCataclysmStatModifier Halving;
	Halving.Bucket = ECataclysmStatBucket::More;
	Halving.Source = ECataclysmModifierSource::Enchantment;
	Halving.Value = -50.0f;
	FCataclysmStatInputs Inputs;
	Inputs.Modifiers = {Halving};
	TMap<FName, FCataclysmStatInputs> Stats;
	Stats.Add(FName(UCataclysmSkillSlots::ManaCostStat), MoveTemp(Inputs));
	Player.Abilities->SetStatInputs(MoveTemp(Stats));

	TestTrue(TEXT("set-up: Compel costs mana at level 20"), Whole > 0.0f);
	TestEqual(TEXT("a row halving mana costs halves the level 20 cost"), Lance->ManaCostFor(Player.Abilities), Whole * 0.5f,
			  0.01f);
	TestEqual(TEXT("the basic attack has no level and costs nothing"), Swing->ManaCostFor(Player.Abilities), 0.0f, 0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
