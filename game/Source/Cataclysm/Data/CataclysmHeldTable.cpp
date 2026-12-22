// Copyright Stephen Dubois. All Rights Reserved.

#include "Data/CataclysmHeldTable.h"
#include "Engine/DataTable.h"

const UDataTable* CataclysmHeldTable::Load(const TCHAR* Path)
{
	UDataTable* Table = LoadObject<UDataTable>(nullptr, Path);
	if (Table && !Table->IsRooted())
	{
		Table->AddToRoot();
	}
	return Table;
}
