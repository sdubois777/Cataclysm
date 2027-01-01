// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmTownPieces.h"

#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"

TConstArrayView<FCataclysmTownPieceRow> CataclysmTownPieces::All()
{
	static const FCataclysmTownPieceRow Rows[] = {
#include "Dungeon/CataclysmTownPieceRows.inl"
	};
	return Rows;
}

const FCataclysmTownPieceRow* CataclysmTownPieces::Find(const TCHAR* Name)
{
	return All().FindByPredicate([Name](const FCataclysmTownPieceRow& Row) { return FCString::Stricmp(Row.Name, Name) == 0; });
}

UStaticMesh* CataclysmTownPieces::ModelOf(const FCataclysmTownPieceRow& Row)
{
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/VoidTown/Pieces/SM_Void_%s.SM_Void_%s"), Row.Name, Row.Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

UMaterialParameterCollection* CataclysmTownPieces::PlaceCollection()
{
	return LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Models/VoidTown/Pieces/MPC_Void_Town.MPC_Void_Town"), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

bool CataclysmTownPieces::TellThePlayersPlace(UWorld* World, const TOptional<FVector>& Place)
{
	return TellThePlayersPlace(World, PlaceCollection(), Place);
}

bool CataclysmTownPieces::TellThePlayersPlace(UWorld* World, UMaterialParameterCollection* Collection, const TOptional<FVector>& Place)
{
	UMaterialParameterCollectionInstance* const Held = World && Collection ? World->GetParameterCollectionInstance(Collection) : nullptr;
	// THE FOURTH NUMBER says whether there is a player at all.
	return Held && Held->SetVectorParameterValue(TEXT("Player"), Place ? FLinearColor(FVector3f(*Place)) : FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
}
