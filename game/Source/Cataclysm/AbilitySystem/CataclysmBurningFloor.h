// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmBurningFloor.generated.h"

class UDecalComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/** A piece of floor as `ACataclysmGroundZone` measures it: a circle, a line with a width, or a wedge. */
struct FCataclysmBurningShape
{
	FVector Near = FVector::ZeroVector;
	FVector Far = FVector::ZeroVector;
	float RadiusCm = 0.0f;
	/** Nought for all but a wedge, whose point is `Near`. */
	float WedgeDegrees = 0.0f;
	FVector Facing = FVector::ForwardVector;

	/** How far inside the edge this point is, seen from above; below nought it is outside. */
	CATACLYSM_API float InsideCm(const FVector& Point) const;
};

/**
 * THE FLOOR THAT IS THERE, ON FIRE. The owner on what burning ground was before, 2026-12-25: "It doesn't need to be its own floor, it should just be you
 * know... burning ground". Soot on the floor's own stones, as a decal, and low flames all over it: one model in many places, whose material makes each flame
 * rise, tear and go by itself. NOTHING HERE TICKS.
 *
 * IT IS UNDER EVERYTHING THAT A SKILL DRAWS: the soot below what is opened or burnt into the floor, the flames below every effect.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmBurningFloor : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmBurningFloor();

	/** Made by `tools/generate_burning_floor.py`. */
	static const TCHAR* const Model;
	static const TCHAR* const FlameMaterial;
	static const TCHAR* const SootMaterial;

	/** Flames are never more than this, however large the ground: they stand further apart then. */
	static constexpr int32 MostFlames = 1400;
	/** From being told to go out to the last of the soot. ITS MATERIALS HOLD THE SAME NUMBER. */
	static constexpr float GoesOutSeconds = 1.0f;

	/**
	 * @param bHostile        an enemy's fire is darker and redder than the player's own
	 * @param bWithSoot       not where a skill has burnt the floor in a way of its own
	 * @param SpreadSeconds   how long the fire takes from the near end to the far one
	 * @param bAlreadyBurns   it takes the place of one that burnt here, and nothing rises anew
	 * @return null when its files are not here
	 */
	static ACataclysmBurningFloor* Light(AActor& Whose, const FCataclysmBurningShape& Shape, const FLinearColor& Fire, bool bHostile, bool bWithSoot,
										 float SpreadSeconds, bool bAlreadyBurns);

	/** Its flames sink and its soot fades, and then it is gone. */
	void GoOut();

	/** Where its flames stand. Read by tests. */
	const UInstancedStaticMeshComponent* GetFlames() const { return Flames; }
	const UDecalComponent* GetSoot() const { return Soot; }

private:
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Flames;
	UPROPERTY()
	TObjectPtr<UDecalComponent> Soot;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;
	bool bGoesOut = false;

	void TellAll(FName Name, float Value);
};
