// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmNeighbours.generated.h"

class UAbilitySystemComponent;

/**
 * How many other enemies stand near an enemy: the Singularity's tree, stage 2 (the tree the owner approved on 2026-12-21).
 * "Each other enemy within 2 metres of the enemy you hit", "an enemy that has two or more other enemies within 2 metres of
 * it", "an enemy with no other enemy within 4 metres of it".
 *
 * ONE PLACE COUNTS, so that every sentence means the same thing by it: other enemies OF THE CHARACTER ASKING, alive,
 * measured from the middle of one to the middle of the other along the floor. The height is left out because two
 * creatures of different size standing side by side have their middles at different heights.
 */
UCLASS()
class CATACLYSM_API UCataclysmNeighbours : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The distance of every sentence that counts neighbours. */
	static constexpr float NeighbourMetres = 2.0f;

	/** The distance of every sentence about an enemy that stands alone. */
	static constexpr float AloneMetres = 4.0f;

	/** What an enemy counts as having at least, for a holder of A Crowd of One. */
	static constexpr int32 CrowdOfOneNeighbours = 4;

	/**
	 * A Crowd of One (`Singularity_keystone_c_kB`): "A Boss, and any enemy with no other enemy within 4 metres of it,
	 * counts as having at least 4 other enemies within 2 metres of it." Above nought while it is held.
	 */
	static const TCHAR* CrowdOfOneStat;

	/**
	 * The living enemies of `Asker` other than `Enemy` within so many metres of it, the nearest first.
	 *
	 * @param OutMetres  if given, how far each stands, in the same order
	 */
	static TArray<AActor*> Around(const AActor* Asker, const AActor* Enemy, float Metres,
								  TArray<float>* OutMetres = nullptr);

	/** How many of them there really are. What "count real enemies only" reads. */
	static int32 RealCount(const AActor* Asker, const AActor* Enemy, float Metres = NeighbourMetres);

	/** Whether A Crowd of One raises this enemy's count: a Boss, or one with nobody within 4 metres, and the node held. */
	static bool CountsAsACrowd(const UAbilitySystemComponent* AskerSystem, const AActor* Enemy);

	/** How many count for the asker: the real ones within 2 metres, and at least 4 where A Crowd of One says so. */
	static int32 Count(const UAbilitySystemComponent* AskerSystem, const AActor* Enemy);
};
