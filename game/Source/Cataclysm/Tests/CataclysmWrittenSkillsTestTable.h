// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#if WITH_AUTOMATION_TESTS

#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "UObject/Package.h"

/** A weapon skill table made for a test of which damage types a weapon can carry. */
namespace CataclysmWrittenSkillsTestTable
{
	/**
	 * A copy of `Skills` with a name written in every row that has none, so a weapon can carry every damage type the
	 * design allows it.
	 *
	 * WHY: SINCE 2026-12-21 A WEAPON IS GIVEN ONLY A TYPE WITH A SKILL FOR IT (`UCataclysmDropRoll::
	 * DamageTypesAvailableTo`), and which pairs have one changes whenever skills are written. A test that needs a Shield
	 * with three types, or a draw among a fixed five, would change with it; on this copy it does not.
	 */
	inline UDataTable* EveryPairWritten(const UDataTable* Skills)
	{
		UDataTable* Copy = NewObject<UDataTable>(GetTransientPackage());
		Copy->RowStruct = FCataclysmWeaponSkillRow::StaticStruct();
		for (const TPair<FName, uint8*>& Pair : Skills->GetRowMap())
		{
			FCataclysmWeaponSkillRow Row = *reinterpret_cast<const FCataclysmWeaponSkillRow*>(Pair.Value);
			if (Row.SkillName.IsEmpty())
			{
				Row.SkillName = TEXT("Written for a test");
			}
			Copy->AddRow(Pair.Key, Row);
		}
		return Copy;
	}
}

#endif // WITH_AUTOMATION_TESTS
