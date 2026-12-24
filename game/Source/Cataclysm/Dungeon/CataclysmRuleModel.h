// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmRuleModel.generated.h"

class UCapsuleComponent;
class UCataclysmPlacedThingLook;
class UStaticMeshComponent;

/**
 * WHAT IS SEEN OF A RULE THAT COUNTS AND OFFERS NOTHING: the Blood Altar beside the stairs, and the wings of the Blood Gates
 * and the Infernal Seal that lie on them. It has no name, no choice and no health, and it knows nothing of its rule:
 * `ACataclysmDungeonGameMode::ShowWhatTheRulesCount` tells it what the rule has counted.
 *
 * NOT SAVED: the rebuilt floor's rules place it again, and it shows the count the save holds. ONLY WHERE ITS MODEL IS IN THE
 * GAME; without it the rule looks as it did.
 */
UCLASS(NotPlaceable)
class CATACLYSM_API ACataclysmRuleModel : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmRuleModel();

	/**
	 * Places the model of `Rule` here, or null without one.
	 *
	 * @param bSolid     as wide as it looks, where that closes no way (`FCataclysmPlacedThingRoom::TakeRoom`)
	 * @param YawDegrees for what has to lie as the stairs do; unset, its front is turned to the camera as every placed thing's
	 */
	static ACataclysmRuleModel* Place(UWorld& World, FName Rule, const FVector& Where, bool bSolid,
									  TOptional<float> YawDegrees = {});

	/**
	 * A PART OF A RULE'S MODEL ON A CREATURE'S BACK, upright on one that walks upright and flat on one that goes on four legs.
	 * It moves with the chest. ON THE CORRUPTED SENTINEL IT LIES ON HIS GUN, which his tail holds over his back: under it nobody
	 * would see it. Asked again it changes nothing. `Middle` is the part's own middle in its file, its top is +Z,
	 * and it is broadest away from the file's zero.
	 */
	static void PutOnTheBack(AActor& Who, const FString& Model, const FVector& Middle);
	static void TakeOffTheBack(AActor& Who);
	static UStaticMeshComponent* OnTheBackOf(const AActor& Who);

	/** The middle of a quarter of the Infernal Seal, 80 cm from the seal's: `QUARTER` in `tools/models/gate_shapes.py`. */
	inline static const FVector SealQuartersMiddle = FVector(56.6, -56.6, 17.0);

	/** A part on a back is half as large as in its place, on a body of this height; on another it grows and shrinks with it. */
	static constexpr float OnABackShare = 0.5f;
	static constexpr float OnABackForHeightCm = 190.0f;

	FName RuleKey;

	UPROPERTY(Transient)
	TObjectPtr<UCataclysmPlacedThingLook> Look;

	/** What stops whoever walks into it, or null. */
	UPROPERTY(Transient)
	TObjectPtr<UCapsuleComponent> Body;
};
