// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmFloorSourceCharacter.h"
#include "CataclysmDroppedEyeCharacter.generated.h"

/**
 * An eye the Watcher has dropped (`ACataclysmWatcherCharacter::DropAnEye`). It lies where it fell for 15 seconds and burns a
 * narrow lane towards the player every 4. It can be killed, pays nothing, and goes with the Watcher.
 *
 * A THING AND NOT A CREATURE: a floor source, so every rule that leaves those out leaves it out. It is the one of them with a
 * brain, which its constructor gives back.
 *
 * NO ROW: its health is a share of the Watcher's and its hit is the Watcher's, both before what the floor's rules do to the
 * Watcher (`DropAnEye`). It stands in no list of the floor's and in no save.
 */
UCLASS()
class CATACLYSM_API ACataclysmDroppedEyeCharacter : public ACataclysmFloorSourceCharacter
{
	GENERATED_BODY()

public:
	ACataclysmDroppedEyeCharacter();

	virtual void BeginPlay() override;
	virtual void HandleDeath() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void AttackTarget(AActor* Target) override {}
	virtual float DesignedSecondsBetweenAttacks() const override { return RestsBetweenLanesSeconds; }
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual FString NameInsteadOfItsRow() const override { return EyeName; }

	/** It lies where it fell: nothing moves a floor source, and its brain, which sees that far, orders no walk. */
	virtual float AttackReachCm() const override { return 10000.0f; }
	virtual float SightRadiusCm() const override { return 2000.0f; }
	/** To every side, as the Watcher that dropped it: it lies there and turns only to burn. */
	virtual bool NoticesAllRound() const override { return true; }
	virtual float RoamRadiusCm() const override { return 0.0f; }

	static const TCHAR* EyeName;

	/** Shows it fly from `From` to where it lies. Drawing only: it lies there from the first moment. */
	void ShowItFlyFrom(const FVector& From);

	/** The Void's eye it is drawn as, or null while its files are not here: then it wears its stand-in body. Read by tests. */
	const class ACataclysmModelLook* GetLook() const { return Look.Get(); }

	/** The files it is drawn with, asked for early by the Watcher. */
	static TArray<FString> Files();

	/** How wide the eye is, as ordered on 2026-12-24. */
	static constexpr float EyeWidthCm = 70.0f;

	/** Which bone of the Watcher's mouth it left, for as long as it lives. */
	FName FromBone;
	enum : int32 { LaneAbility = 0 };

	static constexpr float LiesSeconds = 15.0f;
	static constexpr float SecondsBetweenLanes = 4.0f;
	static constexpr float LaneLengthCm = 1200.0f;
	static constexpr float LaneHalfWidthCm = 60.0f;
	/** 0.4 s and half the lane at 3.5 m/s are 0.57 s. */
	static constexpr float LaneWarningSeconds = 1.2f;
	static constexpr float RestsBetweenLanesSeconds = SecondsBetweenLanes - LaneWarningSeconds;
	static constexpr float LaneDamagePercent = 50.0f;
	static const TCHAR* LaneTags;

	/** JUDGEMENT: how long its flight is seen, and how high it rises over the straight way. */
	static constexpr float FliesSeconds = 0.45f;
	static constexpr float FliesHighCm = 60.0f;

protected:
	virtual void StepItsOwnRules() override;

private:
	/** The lane that is marked, which is the one that burns. */
	void FindTheLane(const FVector& AimedAt);
	/** Shows the eye where it is by now, turned to the player, or to the end of its lane while one is marked. */
	void ShowTheEye(const FVector& Middle);
	void CloseTheEye();
	/** What it is drawn with. ITS BODY IS NOT DRAWN while this is; what strikes it, its health bar and its lane are the body's as before. */
	TWeakObjectPtr<class ACataclysmModelLook> Look;
	/** Which way round it was shown first. The look's own turn is counted from there. */
	FQuat ShownAs = FQuat::Identity;

	FVector LaneFrom = FVector::ZeroVector;
	FVector LaneTo = FVector::ZeroVector;
	FVector FlewFrom = FVector::ZeroVector;
	double FlewAtSeconds = -1.0;
};
