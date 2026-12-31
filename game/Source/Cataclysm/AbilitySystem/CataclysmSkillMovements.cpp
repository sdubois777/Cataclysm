// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillMovementRows.h"

#include "Animation/AnimSequence.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"

namespace CataclysmSkillMovementsFile
{
	TAutoConsoleVariable<int32> CVarSkillMovements(
		TEXT("Cataclysm.SkillMovements"), 1,
		TEXT("1: a skill with movements of its own makes them. 0: it moves as every skill moved before, to compare the two."));

	FCataclysmSkillMovements::FScopedTestRows* TestRows = nullptr;
}

FCataclysmSkillMovements::FScopedTestRows::FScopedTestRows(TArray<FCataclysmSkillMovement>&& InRows) : Rows(MoveTemp(InRows))
{
	CataclysmSkillMovementsFile::TestRows = this;
}

FCataclysmSkillMovements::FScopedTestRows::~FScopedTestRows()
{
	CataclysmSkillMovementsFile::TestRows = nullptr;
}

TConstArrayView<FCataclysmSkillMovement> FCataclysmSkillMovements::Table()
{
	if (CataclysmSkillMovementsFile::TestRows)
	{
		return CataclysmSkillMovementsFile::TestRows->Rows;
	}
	// ONE ARRAY FOR EACH DAMAGE TYPE, joined once. A type's file is named in `CataclysmSkillMovementRows.h`.
	static const TArray<FCataclysmSkillMovement> All = []
	{
		TArray<FCataclysmSkillMovement> Joined;
		for (const TConstArrayView<FCataclysmSkillMovement>& Type : {CataclysmSkillMovementRows::Demonic(), CataclysmSkillMovementRows::Death(), CataclysmSkillMovementRows::Void(),
																	 CataclysmSkillMovementRows::War(), CataclysmSkillMovementRows::WarHeavy(),
																	 CataclysmSkillMovementRows::WarClose(), CataclysmSkillMovementRows::WarCunning(),
																	 CataclysmSkillMovementRows::WarGreatsword(), CataclysmSkillMovementRows::WarSpear()})
		{
			Joined.Append(Type.GetData(), Type.Num());
		}
		return Joined;
	}();
	return All;
}

bool FCataclysmSkillMovements::HasOwn(FName SkillRow)
{
	if (CataclysmSkillMovementsFile::CVarSkillMovements.GetValueOnGameThread() == 0)
	{
		return false;
	}
	bool bAny = false;
	bool bAll = true;
	for (const FCataclysmSkillMovement& Row : Table())
	{
		if (SkillRow == Row.SkillRow)
		{
			// EACH IS ASKED FOR, so that what is not here yet comes for the next use.
			bAny = true;
			bAll &= ClipAt(Row.Path) != nullptr;
		}
	}
	return bAny && bAll;
}

const FCataclysmSkillMovement* FCataclysmSkillMovements::Find(FName SkillRow, ECataclysmMovementPart Part, int32 Turn)
{
	TArray<const FCataclysmSkillMovement*, TInlineAllocator<8>> Found;
	for (const FCataclysmSkillMovement& Row : Table())
	{
		if (Row.Part == Part && SkillRow == Row.SkillRow)
		{
			Found.Add(&Row);
		}
	}
	return Found.IsEmpty() ? nullptr : Found[Turn % Found.Num()];
}

bool FCataclysmSkillMovements::BelongsTo(FName SkillRow, const FString& WeaponType)
{
	// THE DAMAGE TYPE, THE WEAPON TYPE, THE SLOT. What follows the first `_` begins with the weapon, so that a `Crossbow` is not
	// taken for a `2H Crossbow`.
	FString DamageType;
	FString Rest;
	return !WeaponType.IsEmpty() && SkillRow.ToString().Split(TEXT("_"), &DamageType, &Rest)
		&& Rest.StartsWith(WeaponType.Replace(TEXT(" "), TEXT("_")) + TEXT("_"));
}

UAnimSequence* FCataclysmSkillMovements::ClipAt(const TCHAR* Path)
{
	return FCataclysmReadyAssets::Get<UAnimSequence>(Path);
}
