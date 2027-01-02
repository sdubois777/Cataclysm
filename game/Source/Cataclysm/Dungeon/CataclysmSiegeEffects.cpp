// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmSiegeEffects.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Components/SceneComponent.h"
#include "Dungeon/CataclysmSiege.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include <initializer_list>

#define CATACLYSM_SIEGE_EFFECT(Name) TEXT("/Game/Effects/Systems/Enemies/" Name "." Name)

const TCHAR* FCataclysmSiegeEffects::Of(ECataclysmSiegeWeapon Weapon, ECataclysmSiegeMoment Moment)
{
	const bool bBombard = Weapon == ECataclysmSiegeWeapon::Bombard;
	const bool bCatapult = Weapon == ECataclysmSiegeWeapon::Catapult;
	switch (Moment)
	{
	case ECataclysmSiegeMoment::Fires:
		// THE TREBUCHET'S BALE BURNS already as the arm takes it up; nothing else is to be seen on that one.
		return bBombard ? CATACLYSM_SIEGE_EFFECT("NS_Bombard_Fire") : bCatapult ? CATACLYSM_SIEGE_EFFECT("NS_Catapult_Fire") : nullptr;
	case ECataclysmSiegeMoment::Flight:
		return bBombard ? CATACLYSM_SIEGE_EFFECT("NS_Bombard_Flight") : bCatapult ? CATACLYSM_SIEGE_EFFECT("NS_Catapult_Flight") : CATACLYSM_SIEGE_EFFECT("NS_Trebuchet_Flight");
	case ECataclysmSiegeMoment::Strikes:
		return bBombard ? CATACLYSM_SIEGE_EFFECT("NS_Bombard_Strike") : bCatapult ? CATACLYSM_SIEGE_EFFECT("NS_Catapult_Strike") : CATACLYSM_SIEGE_EFFECT("NS_Trebuchet_Strike");
	case ECataclysmSiegeMoment::Burns:
		return bBombard || bCatapult ? nullptr : CATACLYSM_SIEGE_EFFECT("NS_Trebuchet_Burn");
	default:
		return bBombard ? CATACLYSM_SIEGE_EFFECT("NS_Bombard_Burst") : CATACLYSM_SIEGE_EFFECT("NS_Siege_Burst");
	}
}

FString FCataclysmSiegeEffects::Model(const TCHAR* Part)
{
	return FString::Printf(TEXT("/Game/Models/WarField/Pieces/SM_War_%s.SM_War_%s"), Part, Part);
}

TArray<FString> FCataclysmSiegeEffects::FilesOf(ECataclysmSiegeWeapon Weapon)
{
	TArray<FString> Files;
	for (const ECataclysmSiegeMoment Moment : {ECataclysmSiegeMoment::Fires, ECataclysmSiegeMoment::Flight, ECataclysmSiegeMoment::Strikes, ECataclysmSiegeMoment::Burns, ECataclysmSiegeMoment::Bursts})
	{
		if (const TCHAR* const Path = Of(Weapon, Moment))
		{
			Files.Add(Path);
		}
	}
	const auto Parts = [&Files](std::initializer_list<const TCHAR*> Names)
	{
		for (const TCHAR* const Name : Names)
		{
			Files.Add(Model(Name));
		}
	};
	switch (Weapon)
	{
	case ECataclysmSiegeWeapon::Bombard:
		Parts({TEXT("bombard_gun"), TEXT("bombard_wall"), TEXT("bombard_broken"), TEXT("siege_ball"), TEXT("siege_hoop")});
		break;
	case ECataclysmSiegeWeapon::Catapult:
		Parts({TEXT("catapult_frame"), TEXT("catapult_arm"), TEXT("catapult_hook"), TEXT("catapult_broken"), TEXT("siege_stone"), TEXT("siege_wheel")});
		break;
	default:
		Parts({TEXT("trebuchet_frame"), TEXT("trebuchet_arm"), TEXT("trebuchet_weight"), TEXT("trebuchet_broken"), TEXT("siege_bale"), TEXT("siege_cord"), TEXT("siege_stone")});
		break;
	}
	Parts({TEXT("siege_beam"), TEXT("siege_spar")});
	return Files;
}

void FCataclysmSiegeEffects::LoadAhead(ECataclysmSiegeWeapon Weapon, bool bWait)
{
	FCataclysmReadyAssets::LoadAhead(FilesOf(Weapon), bWait);
}

UNiagaraComponent* FCataclysmSiegeEffects::Play(const UObject& World, ECataclysmSiegeWeapon Weapon, ECataclysmSiegeMoment Moment, const FVector& At, double Yaw, double FloorZ, double Scale, USceneComponent* On)
{
	const TCHAR* const Path = Of(Weapon, Moment);
	UNiagaraSystem* const System = Path ? FCataclysmReadyAssets::Get<UNiagaraSystem>(Path) : nullptr;
	if (!System)
	{
		return nullptr;
	}
	UNiagaraComponent* const Made = On
		? UNiagaraFunctionLibrary::SpawnSystemAttached(System, On, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, FVector(Scale), EAttachLocation::KeepRelativeOffset,
													   /*bAutoDestroy=*/true, ENCPoolMethod::None, /*bAutoActivate=*/false, /*bPreCullCheck=*/false)
		: UNiagaraFunctionLibrary::SpawnSystemAtLocation(&World, System, At, FRotator(0.0, Yaw, 0.0), FVector(Scale), /*bAutoDestroy=*/true, /*bAutoActivate=*/false, ENCPoolMethod::None,
														 /*bPreCullCheck=*/false);
	if (!Made)
	{
		return nullptr;
	}
	Made->SetAllowScalability(false);
	TellItsHeight(*Made, At.Z - FloorZ);
	Made->SetTranslucentSortPriority(Moment == ECataclysmSiegeMoment::Burns ? FCataclysmEnemyVisuals::BurningGround : FCataclysmEnemyVisuals::DrawnBeforeWarnings);
	Made->Activate(/*bReset=*/true);
	return Made;
}

void FCataclysmSiegeEffects::TellItsHeight(UNiagaraComponent& Effect, double HeightCm)
{
	Effect.SetVariableFloat(TEXT("Floor"), static_cast<float>(HeightCm));
}
