// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmParticleEffect.h"

#include "CascadeFunctionLibrary.h"
#include "Cataclysm.h"
#include "Components/SceneComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "UObject/SoftObjectPath.h"

namespace
{
	/** The paths already reported as not loading, so each is logged once. NAMED FOR THIS FILE: a unity build. */
	TSet<FString> CataclysmParticleEffectPathsNotLoaded;
}

UFXSystemAsset* FCataclysmParticleEffect::Load(const TCHAR* Path)
{
	if (!Path || !*Path)
	{
		return nullptr;
	}
	UFXSystemAsset* Asset = Cast<UFXSystemAsset>(FSoftObjectPath(Path).TryLoad());
	if (!Asset && !CataclysmParticleEffectPathsNotLoaded.Contains(Path))
	{
		CataclysmParticleEffectPathsNotLoaded.Add(Path);
		UE_LOG(LogCataclysm, Log, TEXT("The effect %s did not load; its plain shape is drawn instead"), Path);
	}
	return Asset;
}

UFXSystemComponent* FCataclysmParticleEffect::Attach(USceneComponent* To, const TCHAR* Path, const FVector& Offset,
													 float Scale, bool bActivate)
{
	if (!To || !To->GetWorld())
	{
		return nullptr;
	}
	UFXSystemAsset* Asset = Load(Path);
	const FVector Size(Scale);
	// KEPT, NOT DESTROYED WHEN IT ENDS, so a headstone's flame can be stopped and started with the headstone. And no cull
	// check before it is made: a test world has no view to cull against.
	if (UParticleSystem* Cascade = Cast<UParticleSystem>(Asset))
	{
		return UCascadeFunctionLibrary::SpawnEmitterAttached(Cascade, To, NAME_None, Offset, FRotator::ZeroRotator, Size,
														 EAttachLocation::KeepRelativeOffset, /*bAutoDestroy=*/false,
														 EPSCPoolMethod::None, bActivate);
	}
	if (UNiagaraSystem* Niagara = Cast<UNiagaraSystem>(Asset))
	{
		return UNiagaraFunctionLibrary::SpawnSystemAttached(Niagara, To, NAME_None, Offset, FRotator::ZeroRotator, Size,
															EAttachLocation::KeepRelativeOffset, /*bAutoDestroy=*/false,
															ENCPoolMethod::None, bActivate, /*bPreCullCheck=*/false);
	}
	return nullptr;
}

FString FCataclysmParticleEffect::AssetOf(const UFXSystemComponent* Component)
{
	const UFXSystemAsset* Asset = Component ? Component->GetFXSystemAsset() : nullptr;
	return Asset ? Asset->GetPathName() : FString();
}
