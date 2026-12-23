// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "Subsystems/WorldSubsystem.h"
#include "CataclysmModelLookStore.generated.h"

class UInstancedStaticMeshComponent;

/** What one drawn thing of an ended look is, and what it is made of. */
USTRUCT()
struct FCataclysmStoredPart
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Part;

	FCataclysmModelKind Kind;
};

/**
 * WHAT ENDED LOOKS WERE DRAWN WITH, so that the next one with the same models need not make it. 2026-12-23: one strike on twelve enemies cost 1.2 to
 * 1.8 ms of the game thread when everything was made new, two thirds of it for the components with their materials.
 *
 * THE LOOK ITSELF IS NOT KEPT but destroyed as before, so that whoever still holds an ended one holds nothing. The components belong to one actor of
 * this store and only hang on the looks.
 *
 * AND WHEN THERE IS NONE, at most `MostNewAtOnce` looks are drawn in the frame in which they are shown and the others in the frames after it, in the
 * order in which they were shown: the nearest enemy first.
 */
UCLASS()
class CATACLYSM_API UCataclysmModelLookStore : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 Most = 64;
	static constexpr int32 MostNewAtOnce = 4;

	/** A component for this model and material without any instance: one of an ended look, or else a new one, which is not registered yet. */
	UInstancedStaticMeshComponent* Take(const FCataclysmModelKind& Kind);
	/** Whether nothing has to be made for a look of these. */
	bool HasAll(TConstArrayView<FCataclysmModelKind> Kinds) const;
	/** Its look is over. With `Most` in here already the oldest goes for good. */
	void Keep(UInstancedStaticMeshComponent& Part, const FCataclysmModelKind& Kind);
	/** A new one that belongs to this actor. */
	static UInstancedStaticMeshComponent* Make(AActor& Owner, const FCataclysmModelKind& Kind);

	/** Whether one more may be made in this moment. Asking counts as making it. */
	bool MayMakeNow();
	/** It is drawn as soon as its turn comes. */
	void MakeLater(ACataclysmModelLook& Look);

	/** The floor is left: all of them go for good. */
	void Empty();
	int32 Num() const { return Stored.Num(); }

private:
	void MakeWhatWaits();

	UPROPERTY()
	TArray<FCataclysmStoredPart> Stored;

	/** Whom every one of them belongs to. */
	UPROPERTY()
	TObjectPtr<AActor> Holder;

	TArray<TWeakObjectPtr<ACataclysmModelLook>> Waiting;
	FTimerHandle NextFrame;
	double CountedAt = -1.0;
	int32 Counted = 0;
};
