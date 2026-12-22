// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"

/**
 * Which player skills' first blows are area attacks, read from the shipped weapon skill table.
 *
 * THE OWNER'S RULE, 2026-12-10: "They should follow the evade rules. Of they're direct attacks them yes, if they're
 * aoes then no". `UCataclysmSkillEffects::IsAreaDamage` decides it from a skill's tags: `Type.AOE.PointBlank` or
 * `Type.AOE.Aura` make the blow area damage, which is not evaded. `Type.AOE.Persistent` alone does not, because it is
 * the tag for the ground a skill leaves.
 *
 * Fourteen skills carried only `Type.AOE.Persistent`. Asked about the five whose first blow hits every enemy in a
 * radius, the owner answered "Yes, all four" for Blood Pyre, Bile Flask, Ashwalk and Vesselstep, which now carry
 * `Type.AOE.PointBlank` as well, and that Suppressing Fire stays evadable, "as its text says". The other nine are
 * charges, throws and skills whose blow strikes one target, and keep an evadable first blow.
 *
 * THESE READ `DT_WeaponSkills`, the table the game grants skills from, and parse each row's Tags cell as the game does
 * (`UCataclysmSkillShapes::TagsFromCell`). So the window must regenerate the asset from the CSV before they run.
 */

namespace CataclysmAreaSkillRowsTest
{
	struct FRowCase
	{
		const TCHAR* Row;
		const TCHAR* Skill;
	};

	/** The four the owner ruled areas. */
	static const FRowCase RuledAreas[] = {
		{ TEXT("Demonic_Fist_Special"), TEXT("Blood Pyre") },
		{ TEXT("Pestilence_Fist_Special"), TEXT("Bile Flask") },
		{ TEXT("Demonic_Dagger_Movement"), TEXT("Ashwalk") },
		{ TEXT("Demonic_Staff_Movement"), TEXT("Vesselstep") },
	};

	/** Suppressing Fire, ruled evadable, and the nine others that carry only the ground tag. */
	static const FRowCase StillDirect[] = {
		{ TEXT("War_Crossbow_Support"), TEXT("Suppressing Fire") },
		{ TEXT("Demonic_Axe_Movement"), TEXT("Emberhaul") },
		{ TEXT("Demonic_Greataxe_Special"), TEXT("Emberhurl") },
		{ TEXT("War_Greatsword_Special"), TEXT("Sundering Throw") },
		{ TEXT("Demonic_Fist_Movement"), TEXT("Cinder Rush") },
		{ TEXT("Pestilence_Fist_Movement"), TEXT("Retch Rush") },
		{ TEXT("Demonic_Wand_Movement"), TEXT("Foul Wake") },
		{ TEXT("Demonic_Whip_Special"), TEXT("Tether") },
		{ TEXT("Demonic_Warhammer_Support"), TEXT("Groundbreaker") },
		{ TEXT("Demonic_Warhammer_Special"), TEXT("Upthrust") },
	};

	/**
	 * The row's tags as the game parses them, or false when the row is missing or is not the skill it should be. A
	 * mismatch means `DT_WeaponSkills` is older than `game/Data/WeaponSkills.csv`, or a row was renamed.
	 */
	static bool TagsOf(FAutomationTestBase& Test, const UDataTable& Table, const FRowCase& Case,
		FGameplayTagContainer& OutTags)
	{
		const FCataclysmWeaponSkillRow* Found =
			Table.FindRow<FCataclysmWeaponSkillRow>(FName(Case.Row), TEXT("area skill rows"), false);
		if (!Test.TestNotNull(FString::Printf(TEXT("set-up: the row %s exists"), Case.Row), Found)
			|| !Test.TestEqual(FString::Printf(TEXT("set-up: the row %s is %s"), Case.Row, Case.Skill),
				Found->SkillName, FString(Case.Skill)))
		{
			return false;
		}
		OutTags = UCataclysmSkillShapes::TagsFromCell(Found->Tags);
		return Test.TestTrue(FString::Printf(TEXT("set-up: %s carries the ground tag. If not, the row changed"),
								 Case.Skill),
			OutTags.HasTagExact(FGameplayTag::RequestGameplayTag(FName(TEXT("Type.AOE.Persistent")), false)));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFourRuledAreaSkillsTest,
	"Cataclysm.AreaSkillRows.TheFourRuledAreasAreAreaDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFourRuledAreaSkillsTest::RunTest(const FString&)
{
	using namespace CataclysmAreaSkillRowsTest;
	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("the weapon skill table"), Table))
	{
		return false;
	}
	for (const FRowCase& Case : RuledAreas)
	{
		FGameplayTagContainer Tags;
		if (TagsOf(*this, *Table, Case, Tags))
		{
			TestTrue(FString::Printf(TEXT("%s's first blow is area damage, so it is not evaded. If not, "
										  "DT_WeaponSkills may be older than the CSV"),
						 Case.Skill),
				UCataclysmSkillEffects::IsAreaDamage(Tags));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundOnlySkillsStayDirectTest,
	"Cataclysm.AreaSkillRows.SuppressingFireAndTheOtherNineStayEvadable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGroundOnlySkillsStayDirectTest::RunTest(const FString&)
{
	using namespace CataclysmAreaSkillRowsTest;
	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("the weapon skill table"), Table))
	{
		return false;
	}
	// THE CONTROL: the same check, on rows that carry the same ground tag and no area tag, answers false. So the test
	// above is a statement about the four rows' tags, not about every row with `Type.AOE.Persistent`.
	for (const FRowCase& Case : StillDirect)
	{
		FGameplayTagContainer Tags;
		if (TagsOf(*this, *Table, Case, Tags))
		{
			TestFalse(FString::Printf(TEXT("%s's first blow is not area damage, so it can be evaded"), Case.Skill),
				UCataclysmSkillEffects::IsAreaDamage(Tags));
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
