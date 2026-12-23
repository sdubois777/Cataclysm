// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "GameFramework/Actor.h"

#include "CataclysmBodyRemains.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;
struct FCataclysmMinionBody;

/**
 * What is seen of a minion's body after the minion is gone. A minion that explodes, expires or is a used-up trap is
 * destroyed at once, so its body needs somebody else to show its end.
 *
 * A PICTURE WITH NO RULE: nothing finds it, nothing is stopped by it, it is on nobody's side and no save holds it.
 */
UCLASS(NotBlueprintable, NotPlaceable, Transient)
class CATACLYSM_API ACataclysmBodyRemains : public AActor
{
	GENERATED_BODY()

public:
	/** The oldest goes when one more comes. */
	static constexpr int32 MostAtOnce = 12;
	static constexpr float MostSeconds = 1.0f;

	/** How long a body that explodes is drawn together before it is gone. */
	static constexpr float DrawnTogetherSeconds = 0.12f;

	ACataclysmBodyRemains();

	/** Takes over what `Shown` shows. The caller hides its own. Null when it shows nothing. */
	static ACataclysmBodyRemains* TakeOver(const UCataclysmMinionBodyComponent& Shown, ECataclysmBodyEnd How);

	/** How long an end is seen. */
	static float SecondsOf(const FCataclysmMinionBody& Body, ECataclysmBodyEnd How);

	/**
	 * Where a part that began at `From` is, `Share` of the way through its end: 0 as it begins, 1 as it is over. `Middle`
	 * is the body's foot; a part falls away from it, and no lower than it until it sinks.
	 */
	static FTransform PlaceOf(const FTransform& From, const FVector& Middle, int32 Index, ECataclysmBodyEnd How, float Share);

	virtual void Tick(float DeltaSeconds) override;

	/** Puts everything where it belongs `Seconds` after it began. */
	void ShowAfter(float Seconds);

	const TArray<TObjectPtr<UStaticMeshComponent>>& GetParts() const { return Parts; }
	USkeletalMeshComponent* GetSkeletal() const { return Skeletal; }
	ECataclysmBodyEnd GetHow() const { return How; }

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Skeletal;

	/** Where each part began, and where it goes to first: its closed place for one that shuts. */
	TArray<FTransform> Began;
	TArray<TOptional<FTransform>> ShutsAt;
	FTransform SkeletalBegan;

	ECataclysmBodyEnd How = ECataclysmBodyEnd::Killed;
	float Lasts = MostSeconds;
};
