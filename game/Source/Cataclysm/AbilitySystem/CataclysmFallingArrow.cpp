// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmFallingArrow.h"

#include "Engine/StaticMesh.h"
#include "UObject/SoftObjectPath.h"

const TCHAR* FCataclysmFallingArrow::MeshPath =
	TEXT("/Game/Medieval_Weapons/Meshes/VOL2/Ranged/SM_ProjectileArrowMesh.SM_ProjectileArrowMesh");

UStaticMesh* FCataclysmFallingArrow::Mesh()
{
	return Cast<UStaticMesh>(FSoftObjectPath(MeshPath).TryLoad());
}
