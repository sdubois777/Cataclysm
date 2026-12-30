// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "GameFramework/Actor.h"

#include "CataclysmBodyRemains.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;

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
	/** LONG ENOUGH FOR A HEAP OF BONES to lie for a second and sink: the longest is the Bone Reaper's, 2.3 seconds. */
	static constexpr float MostSeconds = 2.5f;

	/** How long a body that explodes is drawn together before it is gone. */
	static constexpr float DrawnTogetherSeconds = 0.12f;

	ACataclysmBodyRemains();

	/** Takes over what `Shown` shows. The caller hides its own. Null when it shows nothing. */
	static ACataclysmBodyRemains* TakeOver(const UCataclysmMinionBodyComponent& Shown, ECataclysmBodyEnd How);

	/** How long an end is seen. */
	static float SecondsOf(const FCataclysmMinionBody& Body, ECataclysmBodyEnd How);

	/**
	 * Where a part that would be at `From` is, `Share` of the way through its end: 0 as it begins, 1 as it is over. `Middle`
	 * is the body's foot. A killed body's part falls away from it, and no lower than it until it sinks; any other sinks.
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

	/**
	 * What it goes on doing: a trap goes off, one whose time has run out folds up, and any other stays as it was. `PoseBegan`
	 * is the moment of its clock at which the end begins, and `PoseRuns` how fast that clock runs.
	 */
	FCataclysmMinionBody Body;
	FCataclysmBodyPose Pose;
	double PoseBegan = 0.0;
	double PoseRuns = 0.0;
	/** Which part of the body each of `Parts` is, and where the body stood. */
	TArray<int32> Which;
	FTransform StoodAt;
	FTransform SkeletalBegan;

	ECataclysmBodyEnd How = ECataclysmBodyEnd::Killed;
	float Lasts = MostSeconds;
};
