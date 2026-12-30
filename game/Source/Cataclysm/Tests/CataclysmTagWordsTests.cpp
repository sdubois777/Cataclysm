// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Interface/CataclysmTagWords.h"

/**
 * A skill's tags in words, the last line of its tooltip. The owner, 2026-12-27: "We need to add the tags to the bottom of
 * skill tooltips".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTagWordsOrderTest,
	"Cataclysm.TagWords.ASkillsTagsAreWordsInOneOrderEachOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTagWordsOrderTest::RunTest(const FString&)
{
	const auto Words = [](const TCHAR* Tags) { return FString::Join(FCataclysmTagWords::WordsFor(FString(Tags)), TEXT(", ")); };
	TestEqual(TEXT("the damage type, the slot, the type, then the keywords, whatever order the row writes"),
			  Words(TEXT("Keyword.DoT.Burn, Type.AOE.PointBlank, Type.Melee, Item.Weapon.Greataxe, Slot.Heavy, Element.Demonic")),
			  FString(TEXT("Demonic, Heavy, Melee, Area, Damage over time, Burn")));
	TestEqual(TEXT("damage over time is said once for two of its kinds"),
			  Words(TEXT("Keyword.DoT.Bleed, Keyword.DoT.Burn")), FString(TEXT("Damage over time, Burn, Bleed")));
	TestEqual(TEXT("two tags with one word say it once"), Words(TEXT("Slot.Aura, Type.AOE.Aura")), FString(TEXT("Aura")));
	TestEqual(TEXT("a tag the code alone reads has no word"),
			  Words(TEXT("Stat.Offense.Global, Trigger.OnHit, Cooldown.Movement, Keyword.NoCrit, Item.Weapon.Sword")), FString());

	FGameplayTagContainer Tags;
	Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Slot.Movement"))));
	Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Element.Void"))));
	TestEqual(TEXT("the tooltip's line, from a skill's own tags"), FCataclysmTagWords::LineFor(Tags),
			  FString(TEXT("Tags: Void, Movement")));
	TestEqual(TEXT("and no line for a skill with none"), FCataclysmTagWords::LineFor(FGameplayTagContainer()), FString());
	return true;
}

/** Every skill of the table that is built says its damage type and at least one word more. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTagWordsEverySkillTest,
	"Cataclysm.TagWords.EveryBuiltSkillEndsWithItsTags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTagWordsEverySkillTest::RunTest(const FString&)
{
	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("the skill table"), Table))
	{
		return false;
	}
	int32 Built = 0;
	Table->ForeachRow<FCataclysmWeaponSkillRow>(TEXT("TagWords"), [&](const FName& Key, const FCataclysmWeaponSkillRow& Row)
	{
		if (Row.Shape.IsEmpty())
		{
			return;
		}
		++Built;
		const TArray<FString> Words = FCataclysmTagWords::WordsFor(Row.Tags);
		if (Words.Num() < 2 || Words[0] != Row.DamageType)
		{
			AddError(FString::Printf(TEXT("%s says only \"%s\""), *Key.ToString(), *FString::Join(Words, TEXT(", "))));
		}
	});
	TestTrue(*FString::Printf(TEXT("control: more than a hundred built skills were read: %d"), Built), Built > 100);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
