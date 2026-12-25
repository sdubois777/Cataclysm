// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmSkillPictures.h"

#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"

namespace CataclysmSkillPicturesFile
{
	/** To price the pictures by turning them off (`tools/frame_benchmark.py run --set`). */
	static TAutoConsoleVariable<int32> CVarCataclysmShowSkillPictures(
		TEXT("Cataclysm.ShowSkillPictures"),
		1,
		TEXT("Show the skills' pictures on the skill bar and the skills page. 0 shows the names alone."),
		ECVF_Default);

	bool AreShown()
	{
		return CVarCataclysmShowSkillPictures.GetValueOnGameThread() != 0;
	}

	const TCHAR* const Folder = TEXT("/Game/Interface/SkillPictures/");

	FString Plain(const FString& Words)
	{
		FString Out;
		for (const TCHAR Letter : Words)
		{
			if (Letter < 128 && FChar::IsAlnum(Letter))
			{
				Out.AppendChar(Letter);
			}
		}
		return Out;
	}

	/** The object's path, or nothing when the game has no such picture. */
	FString PathOf(const FString& Name)
	{
		// ASKED OF THE DISK ONCE FOR EACH NAME: the skill bar asks in every frame.
		static TMap<FString, FString> Known;
		if (const FString* Before = Known.Find(Name))
		{
			return *Before;
		}
		const FString Package = Folder + Name;
		return Known.Add(Name, FPackageName::DoesPackageExist(Package) ? Package + TEXT(".") + Name : FString());
	}
}

FString FCataclysmSkillPictures::NameFor(const FString& DamageType, const FString& WeaponType, const FString& Skill)
{
	using namespace CataclysmSkillPicturesFile;
	return FString::Printf(TEXT("T_Skill_%s_%s_%s"), *Plain(DamageType), *Plain(WeaponType), *Plain(Skill));
}

FString FCataclysmSkillPictures::NameForBasicAttack(const FString& WeaponType)
{
	return FString::Printf(TEXT("T_Basic_%s"), *CataclysmSkillPicturesFile::Plain(WeaponType));
}

FString FCataclysmSkillPictures::PathFor(const FCataclysmWeaponSkill& Skill)
{
	if (!CataclysmSkillPicturesFile::AreShown())
	{
		return FString();
	}
	return CataclysmSkillPicturesFile::PathOf(
		UCataclysmWeaponSkills::DesignedSlotOf(Skill) == ECataclysmAbilitySlot::BasicAttack
			? NameForBasicAttack(Skill.WeaponType)
			: NameFor(Skill.DamageType, Skill.WeaponType, Skill.Name));
}

FString FCataclysmSkillPictures::PathForRow(FName Row)
{
	if (Row.IsNone() || !CataclysmSkillPicturesFile::AreShown())
	{
		return FString();
	}
	static TMap<FName, FString> Known;
	if (const FString* Before = Known.Find(Row))
	{
		return *Before;
	}
	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	const FCataclysmWeaponSkillRow* Found =
		Table ? Table->FindRow<FCataclysmWeaponSkillRow>(Row, TEXT("SkillPictures"), /*bWarnIfRowMissing=*/false) : nullptr;
	return Known.Add(Row, Found && !Found->SkillName.IsEmpty()
		? CataclysmSkillPicturesFile::PathOf(NameFor(Found->DamageType, Found->WeaponType, Found->SkillName))
		: FString());
}
