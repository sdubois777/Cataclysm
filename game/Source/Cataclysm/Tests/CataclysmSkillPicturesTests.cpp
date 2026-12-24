// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Interface/CataclysmSkillPictures.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillPicturesNameTest,
	"Cataclysm.SkillPictures.APicturesNameIsMadeOfTheSkillsOwnNames",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSkillPicturesNameTest::RunTest(const FString& Parameters)
{
	// THE SAME THREE AS IN tools/tests/test_skill_pictures.py, so the two rules cannot part.
	TestEqual(TEXT("an apostrophe and a blank are left out"),
			  FCataclysmSkillPictures::NameFor(TEXT("Demonic"), TEXT("Axe"), TEXT("Butcher's Heat")),
			  FString(TEXT("T_Skill_Demonic_Axe_ButchersHeat")));
	TestEqual(TEXT("a weapon type with a blank"),
			  FCataclysmSkillPictures::NameFor(TEXT("War"), TEXT("2H Crossbow"), TEXT("Siege Bolt")),
			  FString(TEXT("T_Skill_War_2HCrossbow_SiegeBolt")));
	TestEqual(TEXT("a basic attack is its weapon's"), FCataclysmSkillPictures::NameForBasicAttack(TEXT("2H Crossbow")),
			  FString(TEXT("T_Basic_2HCrossbow")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillPicturesFoundTest,
	"Cataclysm.SkillPictures.EverySkillOfTheFourFinishedCataclysmsHasAPictureInTheGame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSkillPicturesFoundTest::RunTest(const FString& Parameters)
{
	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("set-up: the table of skills"), Table))
	{
		return false;
	}
	const TArray<FString> Finished = {TEXT("Demonic"), TEXT("Death"), TEXT("War"), TEXT("Void")};
	int32 Asked = 0;
	int32 OfTheOthers = 0;
	for (const FName& Name : Table->GetRowNames())
	{
		const FCataclysmWeaponSkillRow* Row = Table->FindRow<FCataclysmWeaponSkillRow>(Name, TEXT("test"));
		// A CORRUPTED STALKER'S OWN SKILL is on no player's bar.
		if (!Row || Row->SkillName.IsEmpty() || Row->WeaponType == TEXT("Stalker"))
		{
			continue;
		}
		const FString Path = FCataclysmSkillPictures::PathForRow(Name);
		if (!Finished.Contains(Row->DamageType))
		{
			OfTheOthers += Path.IsEmpty() ? 0 : 1;
			continue;
		}
		++Asked;
		if (TestFalse(FString::Printf(TEXT("%s, %s, has a picture"), *Name.ToString(), *Row->SkillName), Path.IsEmpty()))
		{
			UTexture2D* const Picture = LoadObject<UTexture2D>(nullptr, *Path);
#if WITH_EDITOR
			// THE EDITOR BUILDS A LOADED PICTURE BESIDE THE GAME, and until it has, its size is that of the engine's stand-in.
			if (Picture)
			{
				Picture->BlockOnAnyAsyncBuild();
			}
#endif
			TestTrue(FString::Printf(TEXT("%s is a picture of 256 by 256 dots"), *Path),
					 Picture && Picture->GetSizeX() == 256 && Picture->GetSizeY() == 256);
		}
	}
	AddInfo(FString::Printf(TEXT("SKILL PICTURES: %d skills of the four asked, %d pictures of the others' skills"), Asked,
							OfTheOthers));
	TestTrue(TEXT("the four have two hundred skills and more"), Asked > 200);

	// AND NONE FOR WHAT IS NO SKILL.
	TestTrue(TEXT("no row has no picture"), FCataclysmSkillPictures::PathForRow(NAME_None).IsEmpty());
	TestTrue(TEXT("nor has a row that is not there"), FCataclysmSkillPictures::PathForRow(TEXT("NoSuchRow")).IsEmpty());

	// AND A BASIC ATTACK BY ITS WEAPON, whatever its damage type.
	FCataclysmWeaponSkill Basic;
	Basic.Slot = ECataclysmAbilitySlot::BasicAttack;
	Basic.WeaponType = TEXT("Axe");
	TestTrue(TEXT("the axe's basic attack has its picture"),
			 FCataclysmSkillPictures::PathFor(Basic).EndsWith(TEXT("T_Basic_Axe")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
