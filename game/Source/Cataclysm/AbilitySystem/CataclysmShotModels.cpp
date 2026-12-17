// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmShotModels.h"

#include "AbilitySystem/CataclysmFallingArrow.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "Engine/StaticMesh.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "UObject/SoftObjectPath.h"

const TCHAR* FCataclysmShotModels::BoulderPath = TEXT("/Game/ParagonRampage/FX/Meshes/Debris/SM_Boulders_1.SM_Boulders_1");
const TCHAR* FCataclysmShotModels::PotionBottlePath =
	TEXT("/Game/RPGEnvironmentVFX/Essentials/Mesh/Mesh/SM_DemoPotionBottle.SM_DemoPotionBottle");
// THE SWORD THE PLAYER HOLDS (DT_WeaponMeshes, `Weapon_Sword`), so its thrown turn is the one the thrown-weapon tests
// already check. SM_Sword_2, the plan's pick, has no row and so no measured turn.
const TCHAR* FCataclysmShotModels::SwordPath = TEXT("/Game/Medieval_Weapons/Meshes/VOL2/SM_Sword_1.SM_Sword_1");
const FName FCataclysmShotModels::SwordBase(TEXT("Weapon_Sword"));
const TCHAR* FCataclysmShotModels::CometPath =
	TEXT("/Game/ParagonSevarog/FX/Meshes/Shapes/SM_Sevarog_Comet_v1.SM_Sevarog_Comet_v1");

const FCataclysmShotModel* FCataclysmShotModels::ForSkillRow(FName Row)
{
	// Built on first use, not at static initialisation, so `FCataclysmFallingArrow::MeshPath` is set by then.
	static const TMap<FName, FCataclysmShotModel> Models = {
		{TEXT("War_Warhammer_Special"), {BoulderPath, LobDrawnRadiusCm, /*bPointsAlong=*/false}},
		{TEXT("War_2H_Crossbow_Ultimate"), {FCataclysmFallingArrow::MeshPath, LobDrawnRadiusCm, /*bPointsAlong=*/true}},
		{TEXT("Demonic_Fist_Special"), {PotionBottlePath, LobDrawnRadiusCm, /*bPointsAlong=*/false}},
		{TEXT("Pestilence_Fist_Special"), {PotionBottlePath, LobDrawnRadiusCm, /*bPointsAlong=*/false}},
	};
	return Models.Find(Row);
}

const FCataclysmShotModel& FCataclysmShotModels::CenturionSword()
{
	static const FCataclysmShotModel Model{
		SwordPath, CenturionSwordDrawnLengthCm * 0.5f, /*bPointsAlong=*/true, SwordBase};
	return Model;
}

const FCataclysmShotModel& FCataclysmShotModels::GatekeeperSoulfall()
{
	static const FCataclysmShotModel Model{CometPath, LobDrawnRadiusCm, /*bPointsAlong=*/false};
	return Model;
}

const FCataclysmShotModel& FCataclysmShotModels::GroundfallComet()
{
	static const FCataclysmShotModel Model{CometPath, GroundfallCometDrawnRadiusCm, /*bPointsAlong=*/false};
	return Model;
}

UStaticMesh* FCataclysmShotModels::Load(const FCataclysmShotModel& Model)
{
	// KEPT ONCE LOADED, added to the root set so garbage collection never removes it: a model loads at its first throw,
	// and not again at every throw after the last shot drawn with it is gone. A path that failed is not asked again.
	static TMap<FString, UStaticMesh*> Loaded;
	static TSet<FString> PathsWithNoMesh;
	if (!Model.Path || PathsWithNoMesh.Contains(Model.Path))
	{
		return nullptr;
	}
	if (UStaticMesh* const* Kept = Loaded.Find(Model.Path))
	{
		return *Kept;
	}
	UStaticMesh* Mesh = Cast<UStaticMesh>(FSoftObjectPath(Model.Path).TryLoad());
	if (!Mesh)
	{
		PathsWithNoMesh.Add(Model.Path);
		return nullptr;
	}
	Mesh->AddToRoot();
	Loaded.Add(Model.Path, Mesh);
	return Mesh;
}

bool FCataclysmShotModels::Draw(ACataclysmProjectile* Shot, const FCataclysmShotModel& Model)
{
	if (!Shot)
	{
		return false;
	}
	Shot->NoteModelAskedFor(Model.Path);
	const FQuat Turn = Model.TurnOfBase.IsNone()
		? FQuat::Identity
		: UCataclysmWeaponMeshes::ThrownTurnFor(UCataclysmWeaponMeshes::LoadTable(), Model.TurnOfBase);
	return Shot->DrawBodyAs(Load(Model), Model.DrawnRadiusCm, Model.bPointsAlong, Turn);
}
