// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmBurningFloor.h"
#include "GameFramework/Actor.h"
#include "CataclysmHurtingFloor.generated.h"

class ACataclysmGroundLook;
class UDecalComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/** What has happened to a floor that hurts and does not burn. `docs/Enemy_Looks.md` holds the words for each. */
enum class ECataclysmFloorKind : uint8
{
	/** Nothing of its own: what its damage type does to a floor (`ACataclysmHurtingFloor::KindFor`). */
	OfItsType,
	/** Void Rift: "A tear opens flat in the floor under you and grows teeth. It bites until it closes." */
	Rift,
	/** Corrupted: "A puddle of thick slime creeps out from its feet, with small bubbles that look like closed mouths." */
	Slime,
	/** Under a singularity well: slime that runs to the middle. */
	Well,
	/** Erase: "In the wedge the floor peels off like skin; under it, rows of teeth chew." */
	Flesh,
	/** The player's own of the Void: black slime in the joints, violet deep inside, and no teeth. */
	Threads,
	/** Death: dirty frost and black earth, light in the cracks. */
	Frost,
	/** By a headstone that is awake: "Its grave lies open and black." */
	Grave,
	/** War: iron splinters and oil, with thin smoke. */
	Iron,
	/** Gravity Well: narrow streams of wet slime that run to its hole, and the floor seen between them. */
	Streams,
};

/**
 * THE FLOOR THAT IS THERE, AND WHAT DEATH, WAR OR THE VOID HAS DONE TO IT: what `ACataclysmBurningFloor` is for Demonic's fire. The owner on ground that
 * hurts, 2026-12-25: "It doesn't need to be its own floor". A decal on the floor's own stones, and what stands in it: one model in many places. NOTHING
 * HERE TICKS.
 *
 * IT IS UNDER EVERYTHING THAT A SKILL DRAWS, as burning ground is. Only its teeth and splinters stand up, no higher than a shin.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmHurtingFloor : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmHurtingFloor();

	/** Every file one is drawn with, whatever its kind. Made by `tools/generate_hurting_floor.py`. */
	static TArray<FString> Files();

	/** What a floor of this damage type becomes where nobody has said more, or `OfItsType` for a type that has none. */
	static ECataclysmFloorKind KindFor(FName DamageType, bool bHostile);
	static const TCHAR* DecalOf(ECataclysmFloorKind Kind);

	static constexpr int32 MostTeeth = 900;
	static constexpr int32 MostSplinters = 260;
	/** As the materials hold it. */
	static constexpr float GoesOutSeconds = 1.0f;

	/**
	 * @param Light          its damage type's own colour, seen only deep in it
	 * @param bAlreadyLies   it takes the place of one that lay here, and nothing grows anew
	 * @return null when its files are not here
	 */
	static ACataclysmHurtingFloor* Lay(AActor& Whose, const FCataclysmBurningShape& Shape, ECataclysmFloorKind Kind, const FLinearColor& Light, bool bHostile,
									   bool bAlreadyLies);

	/** It closes, and then it is gone. May be asked twice. */
	void GoOut();
	/** Along with ground that moves. */
	void MoveBy(const FVector& Delta);

	ECataclysmFloorKind GetKind() const { return Kind; }
	/** Read by tests. */
	const UDecalComponent* GetDecal() const { return Decal; }
	const UInstancedStaticMeshComponent* GetTeeth() const { return Stands; }
	const ACataclysmGroundLook* GetGrave() const { return Grave.Get(); }

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY()
	TObjectPtr<UDecalComponent> Decal;
	/** Teeth, or splinters. */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Stands;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Smoke;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;
	TWeakObjectPtr<ACataclysmGroundLook> Grave;
	ECataclysmFloorKind Kind = ECataclysmFloorKind::OfItsType;
	bool bGoesOut = false;

	void TellAll(FName Name, float Value);
};
