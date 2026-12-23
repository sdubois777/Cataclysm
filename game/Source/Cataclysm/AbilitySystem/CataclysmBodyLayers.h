// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "CataclysmBodyLayers.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMeshComponent;

/** One material laid over a body, and why. */
USTRUCT()
struct FCataclysmBodyLayer
{
	GENERATED_BODY()

	UPROPERTY()
	FName Why;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Paint;
	/** A flash: over everything else for as long as it lasts, and then taken off by itself. */
	UPROPERTY()
	bool bFlash = false;
	/** By the world's clock. */
	UPROPERTY()
	double FlashEndsAt = 0.0;
};

/**
 * WHICH SECOND MATERIAL A BODY SHOWS WHEN SEVERAL THINGS WANT ONE, 2026-12-23: a buff's glow, War's stripe, Death's rime, the flash of a hit.
 * The engine draws one over a mesh and no more. A FLASH WINS WHILE IT LASTS, THEN WHATEVER WAS PUT ON LAST, and what lies under it comes back
 * when that is taken off; last of all what the creature wears itself, as the Wraith its outline. Nobody else calls `SetOverlayMaterial` on a
 * body that skills can change.
 *
 * Made on the mesh's owner when it is first asked for, and gone with it.
 */
UCLASS()
class CATACLYSM_API UCataclysmBodyLayers : public UActorComponent
{
	GENERATED_BODY()

public:
	/**
	 * Lays `Material` over `Mesh`. For a reason that lies on it already the same layer is given back, and counts as put on last.
	 *
	 * @param FlashSeconds  above nought for a flash, which takes itself off after them
	 * @return the layer, for its colours and times; null when the mesh has no owner
	 */
	static UMaterialInstanceDynamic* PutOn(UMeshComponent& Mesh, UMaterialInterface& Material, FName Why, float FlashSeconds = 0.0f);

	/** Takes what was laid on for this reason off. Nothing when nothing was. */
	static void TakeOff(UMeshComponent& Mesh, FName Why);

	/** Whether something lies on it for this reason, seen or under another. */
	static bool Has(const UMeshComponent& Mesh, FName Why);

private:
	static UCataclysmBodyLayers* Of(const UMeshComponent& Mesh);
	void Show();

	UPROPERTY()
	TObjectPtr<UMeshComponent> Over;
	/** Put on last, last. */
	UPROPERTY()
	TArray<FCataclysmBodyLayer> Layers;
	/** What the creature wears itself: over the whole mesh, and over single parts, which would hide what is laid over the whole. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Own;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInterface>> OwnOfTheParts;
};
