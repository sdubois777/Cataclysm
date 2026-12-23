// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmPrimaryAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Character/CataclysmPassiveTree.h"
#include "Components/TextBlock.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Interface/CataclysmCharacterSheetLayout.h"
#include "Interface/CataclysmCharacterSheetWidget.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmEmpireTree.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHAT HOVERING A STAT OF THE CHARACTER SHEET SAYS: its base, every modifier with what gives it, and the sum. 2026-12-21,
 * for the owner's "verify my empire passive tree is actually applying" (2026-12-03) and "Verify for me that the +
 * upgrades I did to my equipment actually increased the stats" (2026-11-19).
 *
 * THE CHARACTERS GET THEIR STATS FROM THE GAME'S OWN GATHERER, `UCataclysmEquipmentComponent::RefreshAttributesAs`, on a
 * bare actor with the five attribute sets, so each line is read from a modifier the item, gem, enchantment, passive or
 * attribute code really made.
 *
 * WHAT NO TEST HERE CAN SEE: how the text looks on a screen, and the mouse that shows it.
 */
namespace CataclysmStatSourcesTest
{
	const FName Helm(TEXT("Head_Helm"));
	const FName FlatArmour(TEXT("Stat_Flat_armor"));
	const FName MoreArmour(TEXT("Positive_Gain_30_50_more_armor"));
	const FName Titan(TEXT("Gem_Of_The_Titan"));
	const FName ThickHide(TEXT("Ravager_basic_spine_001"));
	const TCHAR* const Armour = TEXT("armor");
	const TCHAR* const MaximumHealth = TEXT("max_health");
	const TCHAR* const ActsAfterTheSum = TEXT("a limit or an effect on you acts after this");
	const TCHAR* const OnlyInsideADungeon = TEXT("only while you are inside a dungeon");

	/** A weapon of that base at `GearLevel`, carrying Demonic. */
	FCataclysmItem WeaponAt(const TCHAR* Base, int32 GearLevel)
	{
		FCataclysmItem Out;
		Out.Base = FName(Base);
		Out.GearLevel = GearLevel;
		Out.DamageTypes = {FName(TEXT("Demonic"))};
		return Out;
	}

	struct FSheetCharacter
	{
		explicit FSheetCharacter(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmPrimaryAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
		}

		~FSheetCharacter()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		/** The stats of a level 10 Ravager with 8 Constitution, 3 points in Thick Hide, a Greataxe and `Head`. */
		void Wear(const FCataclysmItem& Head) const
		{
			WearAll({TPair<ECataclysmGearSlot, FCataclysmItem>(ECataclysmGearSlot::Head, Head),
					 TPair<ECataclysmGearSlot, FCataclysmItem>(ECataclysmGearSlot::Weapon1,
															   WeaponAt(TEXT("Weapon_Greataxe"), 0))});
		}

		/** The same character wearing `Worn` and nothing else. */
		void WearAll(const TArray<TPair<ECataclysmGearSlot, FCataclysmItem>>& Worn) const
		{
			UCataclysmEquipmentComponent* Wardrobe = NewObject<UCataclysmEquipmentComponent>(GetTransientPackage());
			Wardrobe->RestoreWornGear(Worn);

			FCataclysmPlayerBuild Build;
			Build.Level = 10;
			Build.ClassName = TEXT("Ravager");
			Build.SpentAttributePoints.Constitution = 8;
			Build.CreationDamageType = FName(TEXT("Demonic"));
			Build.PassiveAllocation.Add(FName(TEXT("Ravager_basic_spine_000")), 1);
			Build.PassiveAllocation.Add(ThickHide, 3);
			Build.PassivePointsBesidesGear = 10;
			Wardrobe->RefreshAttributesAs(AbilitySystem, &Build, ECataclysmPoolFill::FillToMaximum);
		}

		TArray<FString> Hover(const FString& Stat) const
		{
			TArray<FString> Lines;
			UCataclysmCharacterSheetLayout::SourcesTooltipFor(Stat, AbilitySystem)
				.ParseIntoArray(Lines, TEXT("\n"), /*InCullEmpty=*/false);
			return Lines;
		}

		/** What the last refresh recorded for `Stat` from `Source`, the first one, or null. */
		const FCataclysmStatModifier* Recorded(const TCHAR* Stat, ECataclysmModifierSource Source) const
		{
			const FCataclysmStatInputs* Inputs = AbilitySystem->GetStatInputs(FName(Stat));
			return Inputs ? Inputs->Modifiers.FindByPredicate(
								[Source](const FCataclysmStatModifier& Each) { return Each.Source == Source; })
						  : nullptr;
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** A Helm at `GearLevel` holding a flat armour affix, a Titan gem and an enchantment of more armour. */
	FCataclysmItem HelmAt(int32 GearLevel)
	{
		FCataclysmItem Out;
		Out.Base = Helm;
		Out.GearLevel = GearLevel;
		FCataclysmRolledAffix& Affix = Out.Affixes.AddDefaulted_GetRef();
		Affix.Affix = FlatArmour;
		Affix.Tier = 3;
		FCataclysmSocket& Socket = Out.Sockets.AddDefaulted_GetRef();
		Socket.Type = ECataclysmSocketType::Defense;
		Socket.Gem = Titan;
		Socket.GemRarity = ECataclysmRarity::Superb;
		FCataclysmRolledEnchantment& Enchantment = Out.Enchantments.AddDefaulted_GetRef();
		Enchantment.Positive = MoreArmour;
		return Out;
	}

	/** The line holding `Words`, without the spaces it opens with, or empty. */
	FString LineWith(const TArray<FString>& Lines, const FString& Words)
	{
		const FString* Found = Lines.FindByPredicate([&Words](const FString& Line) { return Line.Contains(Words); });
		return Found ? Found->TrimStart() : FString();
	}

	/** "2", "0.5", "0.01": a number as the hover text writes it. */
	FString Plain(float Value)
	{
		FString Text = FString::Printf(TEXT("%.2f"), Value);
		while (Text.Contains(TEXT(".")) && (Text.EndsWith(TEXT("0")) || Text.EndsWith(TEXT("."))))
		{
			Text.LeftChopInline(1);
		}
		return Text;
	}
}

#define CATACLYSM_STAT_SOURCES_TEST(ClassName, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(ClassName, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool ClassName::RunTest(const FString&)

/** Six things raise this character's armour, and the hover text names each one with the amount the game took from it. */
CATACLYSM_STAT_SOURCES_TEST(FCataclysmStatSourcesNamedTest,
	"Cataclysm.StatSources.EverySourceOfAStatIsNamedWithItsAmount")
{
	using namespace CataclysmStatSourcesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSheetCharacter Character(World);
	Character.Wear(HelmAt(5));
	const TArray<FString> Lines = Character.Hover(Armour);
	AddInfo(FString::Join(Lines, TEXT(" | ")));

	const UDataTable* Enchantments = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	const FCataclysmEnchantmentRow* Sentence = Enchantments
		? Enchantments->FindRow<FCataclysmEnchantmentRow>(MoreArmour, TEXT("StatSources"), /*bWarnIfMissing=*/false)
		: nullptr;
	const FCataclysmStatInputs* Inputs = Character.AbilitySystem->GetStatInputs(FName(Armour));
	if (!TestNotNull(TEXT("set-up: the enchantment's row"), Sentence)
		|| !TestTrue(TEXT("set-up: six modifiers reach the armour"), Inputs && Inputs->Modifiers.Num() == 6))
	{
		return false;
	}

	struct FWanted
	{
		ECataclysmModifierSource Source;
		FString Before;
		FString After;
	};
	const FWanted Wanted[] = {
		{ECataclysmModifierSource::GearImplicit, TEXT("+"), TEXT(" from your Helm +5 (")},
		{ECataclysmModifierSource::GearAffix, TEXT("+"), TEXT(" from the affix \"Flat armor\" on your Helm +5 (")},
		{ECataclysmModifierSource::Gem, TEXT(""), TEXT("% increased from the gem Of The Titan in your Helm +5")},
		{ECataclysmModifierSource::Attribute, TEXT(""), TEXT("% increased from your Constitution")},
		{ECataclysmModifierSource::PassiveKeystone, TEXT(""), TEXT("% increased from the passive Thick Hide")},
	};
	for (const FWanted& Each : Wanted)
	{
		const FCataclysmStatModifier* Modifier = Character.Recorded(Armour, Each.Source);
		if (TestNotNull(*FString::Printf(TEXT("set-up: a modifier for \"%s\""), *Each.After), Modifier))
		{
			const FString Line = LineWith(Lines, Each.After);
			TestTrue(FString::Printf(TEXT("\"%s\" opens with the amount it gives, %s"), *Line, *Plain(Modifier->Value)),
					 Line.StartsWith(Each.Before + Plain(Modifier->Value) + Each.After));
		}
	}
	const FCataclysmStatModifier* More = Character.Recorded(Armour, ECataclysmModifierSource::Enchantment);
	if (TestNotNull(TEXT("set-up: the enchantment's modifier"), More))
	{
		TestEqual(TEXT("the enchantment, as a multiplier and by its own sentence"),
				  LineWith(Lines, TEXT("the enchantment")),
				  FString::Printf(TEXT("x%s from the enchantment \"%s\""), *Plain(1.0f + More->Value / 100.0f),
								  *Sentence->Effect));
	}

	TestEqual(TEXT("the class's own armour is the base"), LineWith(Lines, TEXT("Base:")),
			  FString::Printf(TEXT("Base: %s from your class and level"), *Plain(Inputs->Base)));
	TestTrue(TEXT("CONTROL: and there is one"), Inputs->Base > 0.0f);
	return true;
}

/** The owner's question of 2026-11-19: an item's line says what its upgrades added, and an item at +0 says nothing of it. */
CATACLYSM_STAT_SOURCES_TEST(FCataclysmStatSourcesUpgradeTest,
	"Cataclysm.StatSources.AnItemsLineSaysWhatItGaveBeforeItsUpgrades")
{
	using namespace CataclysmStatSourcesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSheetCharacter Upgraded(World);
	const FSheetCharacter AsFound(World);
	Upgraded.Wear(HelmAt(5));
	AsFound.Wear(HelmAt(0));
	const TArray<FString> After = Upgraded.Hover(Armour);
	const TArray<FString> Before = AsFound.Hover(Armour);

	for (const ECataclysmModifierSource Source :
		 {ECataclysmModifierSource::GearImplicit, ECataclysmModifierSource::GearAffix})
	{
		const FCataclysmStatModifier* AtFive = Upgraded.Recorded(Armour, Source);
		const FCataclysmStatModifier* AtNought = AsFound.Recorded(Armour, Source);
		if (!TestTrue(TEXT("set-up: both Helms give it"), AtFive && AtNought))
		{
			continue;
		}
		const FString From = Source == ECataclysmModifierSource::GearAffix ? TEXT(" from the affix \"Flat armor\" on your Helm")
																		   : TEXT(" from your Helm");
		TestTrue(TEXT("set-up: the upgrades raise it"), AtFive->Value > AtNought->Value);
		TestEqual(TEXT("AT +5 THE LINE SAYS WHAT THE SAME HELM GIVES AT +0"), LineWith(After, From + TEXT(" +5")),
				  FString::Printf(TEXT("+%s%s +5 (+%s before its upgrades)"), *Plain(AtFive->Value), *From,
								  *Plain(AtNought->Value)));
		TestEqual(TEXT("at +0 it says neither"), LineWith(Before, From),
				  FString::Printf(TEXT("+%s%s"), *Plain(AtNought->Value), *From));
	}
	return true;
}

/** Attack damage is the last row of the Offence group: both weapons together, and what each one's upgrades added. */
CATACLYSM_STAT_SOURCES_TEST(FCataclysmStatSourcesWeaponsTest,
	"Cataclysm.StatSources.AttackDamageIsARowThatAddsBothWeapons")
{
	using namespace CataclysmStatSourcesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FString Damage = UCataclysmItemModifiers::AttackDamageStat;
	for (const ECataclysmSheetGroup Group : UCataclysmCharacterSheetLayout::Groups())
	{
		TArray<FString> Expected = UCataclysmCharacterSheetLayout::StatsIn(Group);
		if (Group == ECataclysmSheetGroup::Offence)
		{
			Expected.Add(Damage);
		}
		TestTrue(*FString::Printf(TEXT("the rows of %s are its stats, and attack damage last in Offence alone"),
								  *UCataclysmCharacterSheetLayout::HeadingFor(Group)),
				 UCataclysmCharacterSheetLayout::RowsIn(Group) == Expected);
	}

	using FWorn = TPair<ECataclysmGearSlot, FCataclysmItem>;
	const FCataclysmItem AxeAtFour = WeaponAt(TEXT("Weapon_Axe"), 4);
	const FCataclysmItem Sword = WeaponAt(TEXT("Weapon_Sword"), 0);
	const FSheetCharacter Both(World);
	const FSheetCharacter AxeAlone(World);
	const FSheetCharacter AxeAsFound(World);
	const FSheetCharacter SwordAlone(World);
	Both.WearAll({FWorn(ECataclysmGearSlot::Weapon1, AxeAtFour), FWorn(ECataclysmGearSlot::Weapon2, Sword)});
	AxeAlone.WearAll({FWorn(ECataclysmGearSlot::Weapon1, AxeAtFour)});
	AxeAsFound.WearAll({FWorn(ECataclysmGearSlot::Weapon1, WeaponAt(TEXT("Weapon_Axe"), 0))});
	SwordAlone.WearAll({FWorn(ECataclysmGearSlot::Weapon1, Sword)});

	auto Figure = [&Damage](const FSheetCharacter& Who)
	{
		return UCataclysmCharacterSheetLayout::FigureFor(Damage, Who.AbilitySystem);
	};
	const FCataclysmStatModifier* FromAxe = AxeAlone.Recorded(*Damage, ECataclysmModifierSource::GearImplicit);
	const FCataclysmStatModifier* FromAxeAsFound =
		AxeAsFound.Recorded(*Damage, ECataclysmModifierSource::GearImplicit);
	const FCataclysmStatModifier* FromSword = SwordAlone.Recorded(*Damage, ECataclysmModifierSource::GearImplicit);
	if (!TestTrue(TEXT("set-up: each weapon gives attack damage"), FromAxe && FromAxeAsFound && FromSword))
	{
		return false;
	}
	TestTrue(TEXT("THE UPGRADES RAISE THE ROW'S FIGURE"), Figure(AxeAlone) > Figure(AxeAsFound));
	TestEqual(TEXT("TWO WEAPONS COUNT TOGETHER"), Figure(Both), Figure(AxeAlone) + Figure(SwordAlone), 0.05f);

	const TArray<FString> Lines = Both.Hover(Damage);
	AddInfo(FString::Join(Lines, TEXT(" | ")));
	TestEqual(TEXT("one line for the Axe, with what its upgrades added"), LineWith(Lines, TEXT(" from your Axe")),
			  FString::Printf(TEXT("+%s from your Axe +4 (+%s before its upgrades)"), *Plain(FromAxe->Value),
							  *Plain(FromAxeAsFound->Value)));
	TestEqual(TEXT("and one for the Sword"), LineWith(Lines, TEXT(" from your Sword")),
			  FString::Printf(TEXT("+%s from your Sword"), *Plain(FromSword->Value)));
	TestTrue(TEXT("the row itself says that two weapons count together"),
			 UCataclysmCharacterSheetLayout::LineFor(Damage, Both.AbilitySystem, 1)
				 .Note.Contains(TEXT("Two weapons count together")));
	return true;
}

/**
 * A modifier for certain skills or for a certain moment is not in the figure, and the text lists it apart. When its moment
 * has come the text counts it, for maximum health too, which the game writes again as the character's state changes.
 */
CATACLYSM_STAT_SOURCES_TEST(FCataclysmStatSourcesLeftOutTest,
	"Cataclysm.StatSources.WhatTheFigureLeavesOutIsListedApart")
{
	using namespace CataclysmStatSourcesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// THREE LINES OF A RUNNING SKILL, laid as a skill lays them: 10 for any reason, 20 for War skills, 30 at half health.
	const FSheetCharacter Character(World);
	auto Lay = [&Character](float Value, const TCHAR* Tag, ECataclysmStatCondition Condition)
	{
		FCataclysmStatModifier Modifier;
		Modifier.Bucket = ECataclysmStatBucket::Increased;
		Modifier.Source = ECataclysmModifierSource::SkillBuff;
		Modifier.Value = Value;
		if (Tag)
		{
			Modifier.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(FName(Tag), /*ErrorIfNotFound=*/false));
		}
		Modifier.Condition = Condition;
		Modifier.ConditionValue = 50.0f;
		return Character.AbilitySystem->AddSkillBuffStatLine(FName(Armour), Modifier) != 0;
	};
	const bool bLaid = Lay(10.0f, nullptr, ECataclysmStatCondition::Always)
		&& Lay(20.0f, TEXT("Element.War"), ECataclysmStatCondition::Always)
		&& Lay(30.0f, nullptr, ECataclysmStatCondition::HealthAtOrBelowPercent);
	Character.Wear(HelmAt(0));
	if (!TestTrue(TEXT("set-up: the three lines are laid"), bLaid))
	{
		return false;
	}

	const TArray<FString> Lines = Character.Hover(Armour);
	AddInfo(FString::Join(Lines, TEXT(" | ")));
	const int32 Apart = Lines.IndexOfByKey(FString(TEXT("Not counted in this figure:")));
	const int32 Sum = Lines.IndexOfByPredicate([](const FString& Line) { return Line.StartsWith(TEXT("Sum: ")); });
	const int32 Counted = Lines.IndexOfByKey(FString(TEXT("  10% increased from a skill running on you")));
	const int32 ForSkills =
		Lines.IndexOfByKey(FString(TEXT("  20% increased from a skill running on you, for certain skills only")));
	const int32 AtMoments =
		Lines.IndexOfByKey(FString(TEXT("  30% increased from a skill running on you, at certain moments only")));
	TestTrue(TEXT("the one that applies is above the sum"), Counted != INDEX_NONE && Counted < Sum);
	TestTrue(TEXT("there is a list of what is left out, below the sum"), Sum != INDEX_NONE && Apart > Sum);
	TestTrue(TEXT("the one for War skills is in it"), ForSkills > Apart);
	TestTrue(TEXT("the one for half health is in it"), AtMoments > Apart);

	// CONTROL: AT HALF HEALTH OR LESS THE THIRD IS COUNTED, and in the figure the row shows.
	const float Full = UCataclysmCharacterSheetLayout::FigureFor(Armour, Character.AbilitySystem);
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	Character.AbilitySystem->SetNumericAttributeBase(
		Health, 0.25f * Character.AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
	const TArray<FString> Hurt = Character.Hover(Armour);
	const int32 HurtSum = Hurt.IndexOfByPredicate([](const FString& Line) { return Line.StartsWith(TEXT("Sum: ")); });
	const int32 HurtCounted = Hurt.IndexOfByKey(FString(TEXT("  30% increased from a skill running on you")));
	TestTrue(TEXT("hurt, it is counted"), HurtCounted != INDEX_NONE && HurtCounted < HurtSum);
	TestTrue(TEXT("and the figure is higher"),
			 UCataclysmCharacterSheetLayout::FigureFor(Armour, Character.AbilitySystem) > Full);

	// MAXIMUM HEALTH, on a second character: the same 30 at half health, at full health and at a quarter of it, each time
	// after what a step of play calls to write the maximum again.
	const FSheetCharacter Frail(World);
	FCataclysmStatModifier AtHalfHealth;
	AtHalfHealth.Bucket = ECataclysmStatBucket::Increased;
	AtHalfHealth.Source = ECataclysmModifierSource::SkillBuff;
	AtHalfHealth.Value = 30.0f;
	AtHalfHealth.Condition = ECataclysmStatCondition::HealthAtOrBelowPercent;
	AtHalfHealth.ConditionValue = 50.0f;
	if (!TestTrue(TEXT("set-up: the line on maximum health is laid"),
				  Frail.AbilitySystem->AddSkillBuffStatLine(FName(MaximumHealth), AtHalfHealth) != 0))
	{
		return false;
	}
	Frail.Wear(HelmAt(0));
	const auto LeaveHealthAt = [&Frail, &Health](float Share)
	{
		Frail.AbilitySystem->SetNumericAttributeBase(
			Health, Share * Frail.AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
		Frail.AbilitySystem->RefreshLiveMaximumHealth();
	};
	LeaveHealthAt(1.0f);
	const float WholeFigure = UCataclysmCharacterSheetLayout::FigureFor(MaximumHealth, Frail.AbilitySystem);
	const TArray<FString> Whole = Frail.Hover(MaximumHealth);
	LeaveHealthAt(0.25f);
	const float QuarterFigure = UCataclysmCharacterSheetLayout::FigureFor(MaximumHealth, Frail.AbilitySystem);
	const TArray<FString> Quarter = Frail.Hover(MaximumHealth);
	AddInfo(FString::Join(Quarter, TEXT(" | ")));
	const int32 QuarterSum = Quarter.IndexOfByPredicate([](const FString& Line) { return Line.StartsWith(TEXT("Sum: ")); });
	const int32 QuarterCounted = Quarter.IndexOfByKey(FString(TEXT("  30% increased from a skill running on you")));
	TestTrue(TEXT("CONTROL: at full health the line on maximum health is listed apart"),
			 Whole.Contains(FString(TEXT("  30% increased from a skill running on you, at certain moments only"))));
	TestTrue(TEXT("CONTROL: at a quarter of it maximum health is higher"), QuarterFigure > WholeFigure);
	TestTrue(TEXT("AND THERE THE TEXT COUNTS THE LINE"), QuarterCounted != INDEX_NONE && QuarterCounted < QuarterSum);
	TestEqual(TEXT("and says of nothing that it acts after the sum"), LineWith(Quarter, ActsAfterTheSum), FString());
	return true;
}

/** For every stat of the sheet the text opens with the row's own figure and its sum comes to that figure. */
CATACLYSM_STAT_SOURCES_TEST(FCataclysmStatSourcesSumTest,
	"Cataclysm.StatSources.TheSumIsTheRowsFigureForEveryStat")
{
	using namespace CataclysmStatSourcesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSheetCharacter Character(World);
	Character.Wear(HelmAt(5));
	int32 Summed = 0;
	TArray<FString> Rows;
	for (const ECataclysmSheetGroup Group : UCataclysmCharacterSheetLayout::Groups())
	{
		Rows.Append(UCataclysmCharacterSheetLayout::RowsIn(Group));
	}
	for (const FString& Stat : Rows)
	{
		const TArray<FString> Lines = Character.Hover(Stat);
		TestEqual(*FString::Printf(TEXT("%s opens with the row's name and figure"), *Stat), Lines[0],
				  FString::Printf(TEXT("%s: %s"), *UCataclysmCharacterSheetLayout::NameFor(Stat),
								  *UCataclysmCharacterSheetLayout::FigureText(
									  Stat, UCataclysmCharacterSheetLayout::FigureFor(Stat, Character.AbilitySystem))));
		TestEqual(*FString::Printf(TEXT("%s: nothing acts after the sum, so the sum is the figure"), *Stat),
				  LineWith(Lines, ActsAfterTheSum), FString());
		Summed += LineWith(Lines, TEXT("Sum: ")).IsEmpty() ? 0 : 1;
	}
	TestTrue(TEXT("CONTROL: several stats have a sum"), Summed >= 3);

	// CONTROL: A STAT CHANGED PAST WHAT THE REFRESH MADE, as a debuff changes it, says so.
	const FGameplayAttribute Held = UCataclysmCombatAttributeSet::GetArmorAttribute();
	Character.AbilitySystem->SetNumericAttributeBase(Held, 0.5f * Character.AbilitySystem->GetNumericAttribute(Held));
	TestFalse(TEXT("CONTROL: armour halved after the refresh is said to be"),
			  LineWith(Character.Hover(Armour), ActsAfterTheSum).IsEmpty());
	return true;
}

/** The owner's question of 2026-12-03: the empire tree's line is named, and outside a dungeon the text says why none is. */
CATACLYSM_STAT_SOURCES_TEST(FCataclysmStatSourcesEmpireTreeTest,
	"Cataclysm.StatSources.TheEmpireTreesLineIsNamedAndItsAbsenceExplained")
{
	using namespace CataclysmStatSourcesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// EVERY PLAYER BONUS THE TREE HAS A LINE FOR, on a walk of 20 days with 2 kinds defeated and 1 Cataclysm active.
	FCataclysmEmpireTreePlayerBonuses Bonuses;
	Bonuses.ExplorerMagicFind = 0.50f;
	Bonuses.ExplorerLootQuantity = 0.75f;
	Bonuses.MovementSpeed = 0.20f;
	Bonuses.DamagePerKindDefeated = 0.30f;
	Bonuses.ExperiencePerActiveType = 0.10f;
	FCataclysmEmpireTreeDungeonState State;
	State.DefaultWalkDays = 20.0f;
	State.WalkDays = 20.0f;
	State.KindsDefeated = 2;
	State.ActiveTypes = 1;
	TMap<FName, TArray<FCataclysmStatModifier>> FromTheTree = UCataclysmEmpireTree::PlayerStatModifiersFor(Bonuses, State);
	TArray<FName> Raised;
	FromTheTree.GetKeys(Raised);
	Raised.Sort(FNameLexicalLess());
	TArray<FName> Listed = UCataclysmEmpireTree::PlayerStats();
	Listed.Sort(FNameLexicalLess());
	TestTrue(TEXT("`PlayerStats` lists the stats the tree puts a line on, and no other"), Raised == Listed);

	const FSheetCharacter Character(World);
	Character.Wear(HelmAt(0));
	const TArray<FString> Outside = Character.Hover(TEXT("movement_speed"));
	TestFalse(TEXT("outside a dungeon the text says when the tree counts"),
			  LineWith(Outside, OnlyInsideADungeon).IsEmpty());
	TestEqual(TEXT("CONTROL: armour, which the tree cannot raise, says nothing of it"),
			  LineWith(Character.Hover(Armour), OnlyInsideADungeon), FString());

	const float Before = UCataclysmCharacterSheetLayout::FigureFor(TEXT("movement_speed"), Character.AbilitySystem);
	Character.AbilitySystem->SetEmpireTreeStatModifiers(MoveTemp(FromTheTree));
	Character.Wear(HelmAt(0));
	const TArray<FString> Inside = Character.Hover(TEXT("movement_speed"));
	TestEqual(TEXT("INSIDE ONE ITS LINE IS NAMED"), LineWith(Inside, TEXT("empire upgrade tree")),
			  FString(TEXT("20% increased from your empire upgrade tree")));
	TestTrue(TEXT("and the figure is higher"),
			 UCataclysmCharacterSheetLayout::FigureFor(TEXT("movement_speed"), Character.AbilitySystem) > Before);
	return true;
}

/** The sheet's own asset: every stat row can be hovered and says where its stat comes from, and no heading does. */
CATACLYSM_STAT_SOURCES_TEST(FCataclysmStatSourcesSheetTest,
	"Cataclysm.StatSources.EveryStatRowOfTheSheetSaysItOnHover")
{
	using namespace CataclysmStatSourcesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSheetCharacter Character(World);
	Character.Wear(HelmAt(5));
	UClass* SheetClass = LoadClass<UCataclysmCharacterSheetWidget>(
		nullptr, TEXT("/Game/Interface/WBP_CharacterSheet.WBP_CharacterSheet_C"));
	UCataclysmCharacterSheetWidget* Sheet =
		SheetClass ? CreateWidget<UCataclysmCharacterSheetWidget>(World, SheetClass) : nullptr;
	if (!TestNotNull(TEXT("set-up: the sheet's asset makes a sheet"), Sheet))
	{
		return false;
	}
	Sheet->SetAbilitySystemForTests(Character.AbilitySystem);
	Sheet->SetDifficultyTierForTests(1);
	Sheet->Refresh();

	int32 Index = 0;
	for (const ECataclysmSheetGroup Group : UCataclysmCharacterSheetLayout::Groups())
	{
		TestEqual(*FString::Printf(TEXT("row %d is a heading"), Index), Sheet->RowText(Index),
				  UCataclysmCharacterSheetLayout::HeadingFor(Group));
		TestEqual(*FString::Printf(TEXT("and hovering it says nothing (%d)"), Index), Sheet->RowToolTip(Index), FString());
		++Index;
		for (const FString& Stat : UCataclysmCharacterSheetLayout::RowsIn(Group))
		{
			TestEqual(*FString::Printf(TEXT("hovering %s says where it comes from"), *Stat), Sheet->RowToolTip(Index),
					  UCataclysmCharacterSheetLayout::SourcesTooltipFor(Stat, Character.AbilitySystem));
			++Index;
		}
	}
	TestEqual(TEXT("CONTROL: that was every row"), Index, Sheet->RowCount());

	// AND THE STATUS LINE, whose hover text is the power score's four terms: until 2026-12-23 the mouse passed through it.
	const UTextBlock* const Status = Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("StatusLabel")));
	if (TestNotNull(TEXT("set-up: the sheet has its status line"), Status))
	{
		TestFalse(TEXT("set-up: which has a hover text"), Status->GetToolTipText().IsEmpty());
		TestTrue(TEXT("THE MOUSE CAN REST ON THE STATUS LINE, so its hover text shows"),
				 Status->GetVisibility() == ESlateVisibility::Visible);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
