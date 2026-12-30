// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "CataclysmSplintererCharacter.generated.h"

class ACataclysmProjectile;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/**
 * The Splinterer's second tear: 3 metres from its target while it warns of a shard, and where it will come out while it is
 * gone. Drawing only. ITS SIZE IS KEPT HERE BY TIME, because the movements of its own model hold none (`splinterer_handover.md`):
 * from nothing in its first 0.15 seconds, and to nothing in the last 0.15 of the 0.35 in which it shuts. A flat ball stands
 * in for the model where its files are not there.
 */
UCLASS(NotPlaceable, Transient)
class CATACLYSM_API ACataclysmSplintererTear : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmSplintererTear();
	virtual void Tick(float DeltaSeconds) override;

	/** Opens one on the floor at `Feet`, its front towards `Toward`. */
	static ACataclysmSplintererTear* Open(UWorld* World, const FVector& Feet, const FVector& Toward);

	/** It shuts, and is gone when it has. */
	void Shut();
	bool IsShutting() const { return ShutForSeconds >= 0.0f; }

	/** How large it is, 0 to 1. */
	float SizeNow() const;

	static constexpr float GrowsSeconds = 0.15f;
	static constexpr float ShutSeconds = 0.35f;
	/** Its middle above the floor, and how wide and high it is. */
	static constexpr float MiddleHighCm = 158.0f;
	static constexpr float WideCm = 68.0f;
	static constexpr float HighCm = 120.0f;

	static const TCHAR* const ModelPath;
	static const TCHAR* const OpensPath;
	static const TCHAR* const ShutsPath;

	/** Whether it wears its model and not the ball. */
	bool WearsItsModel() const;

protected:
	virtual void BeginPlay() override;

private:
	void ShowItsSize();

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Model;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ball;

	float OpenForSeconds = 0.0f;
	float ShutForSeconds = -1.0f;
};

/**
 * The Splinterer, the Void's far shooter, one alone. The owner agreed to it on 2026-12-24. IT IS THE ONE SHOOTER WHOSE SHOT
 * DOES NOT COME FROM IT: a tear opens 3 metres from its target, on a side or behind them where the floor is free, and a
 * shard flies out of it down a marked lane through the place where they stood.
 *
 * WHEN SOMEBODY IS WITHIN 4 METRES it folds into its tear in half a second, is nowhere for another half, in which nothing
 * strikes it and a second tear stands open 8 metres away, and unfolds out of that one in half a second more. While it folds and
 * unfolds it stands still and can be struck. ITS SIZE IS KEPT HERE BY TIME, because its movements hold none.
 *
 * ITS BODY stands in `FCataclysmVoidBodies::Splinterer`; whether floors hold it in
 * `FCataclysmFloorPopulator::bTheSplintererIsPlaced`. The figures are the simulation's
 * (`tools/tests/test_the_six_new_creatures_match_the_model.py`).
 */
UCLASS()
class CATACLYSM_API ACataclysmSplintererCharacter : public ACataclysmDressedCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmSplintererCharacter();

	/** Its ordinary attack is the shard, an ability. */
	virtual void AttackTarget(AActor* Target) override {}
	virtual float DesignedSecondsBetweenAttacks() const override { return DesignedAttackIntervalSeconds; }
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual bool IsChannellingItsOwnAttack() const override { return Steps != ESteps::Not; }
	virtual void HandleDeath() override;
	virtual float RoamRadiusCm() const override { return SplintererRoamRadiusCm; }

	/** IT MUST SEE WHOM IT SHOOTS AT, though its shard comes from elsewhere: a player behind a wall would not know why. */
	virtual bool HasAClearShotAt(const AActor* Target) const override;

	/** A shot's range: a wider body at a higher rung throws no farther. */
	virtual bool AttackReachIsAContactReach() const override { return false; }

	enum : int32 { StepAbility = 0, ShardAbility = 1 };
	static constexpr int32 PhaseNeverReached = 1000;

	static constexpr float DesignedAttackIntervalSeconds = 2.5f;
	static constexpr float DesignedResistancePercent = 20.0f;
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;
	static constexpr float DesignedEvasionPercent = 0.0f;
	static constexpr float DesignedEnergyShieldFraction = 0.35f;
	static constexpr float DesignedWalkSpeedCmPerSecond = 350.0f;
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;
	static constexpr float SplintererRoamRadiusCm = 600.0f;

	/** It sees as far as it shoots. */
	static constexpr float ShardReachCm = 1400.0f;
	static constexpr float TearFromTheTargetCm = 300.0f;
	/** THE NEAREST A TEAR OPENS where no side has 3 metres of floor. */
	static constexpr float TearAtLeastCm = 150.0f;
	/** From the way to the Splinterer: nearer to it than this no tear opens, so the shard comes from the side or from behind. */
	static constexpr float TearOffTheWayToItDegrees = 60.0f;
	static constexpr float ShardLaneCm = 800.0f;
	static constexpr float ShardRadiusCm = 40.0f;
	static constexpr float ShardSpeedCmPerSecond = 2400.0f;
	static constexpr float ShardWindUpSeconds = 1.0f;
	static constexpr float ShardDamagePercent = 200.0f;
	/** Above the floor: the middle of a body. */
	static constexpr float ShardHighCm = 90.0f;
	/** IT IS SEEN TO LEAVE THE TEAR'S MIDDLE, higher than it strikes, and comes down to its line over so far. */
	static constexpr float ShardComesDownWithinCm = 200.0f;
	static const TCHAR* ShardTags;
	/** A TEAR SPITS BLACK DROPS as it opens beside somebody, the way it looks. As large as the tear is wide: a judgement. */
	static const TCHAR* DropsPath;
	static constexpr float DropsScale = 0.7f;

	static constexpr float StepsWithinCm = 400.0f;
	static constexpr float StepsAwayCm = 800.0f;
	/** THE LEAST IT GOES where a wall is near; with no floor so far it stays and shoots. */
	static constexpr float StepsAtLeastCm = 500.0f;
	static constexpr float StepCooldownSeconds = 10.0f;
	/** Going in, nowhere, coming out: the lengths of `Step_Through` and `Arrive`, and the pause between. */
	static constexpr float FoldsSeconds = 0.5f;
	static constexpr float GoneSeconds = 0.5f;
	static constexpr float UnfoldsSeconds = 0.5f;
	/** The last of the first and the first of the last, in which its size goes to nothing and comes back. */
	static constexpr float ShrinksSeconds = 0.12f;
	/** Its own tear's middle as it stands, for a body without the bone `tear`. */
	static constexpr float OwnTearAheadCm = 52.0f;
	static constexpr float OwnTearHighCm = 160.0f;

	/** Where a tear opens beside one who stands at `Feet`, and where the lane out of it ends; false with no floor round them. */
	bool FindsATear(const FVector& Feet, FVector& OutTear, FVector& OutEnd) const;

	/** Where it would come out, away from `Near`; false when there is nowhere. */
	bool FindsAWayOut(const FVector& Near, FVector& OutPlace) const;

	/** Whether it is between its two tears now. */
	bool IsGone() const { return Steps == ESteps::Gone; }

	/** Where it is in its step through the tears. */
	enum class ESteps : uint8 { Not, GoesIn, Gone, ComesOut };
	ESteps Steps = ESteps::Not;

	/** How large its body is now, 0 to 1 of what it is worn at. */
	float SizeNow() const;

	/** The second tear, if one stands: beside its target or where it comes out. */
	TWeakObjectPtr<ACataclysmSplintererTear> Tear;

	/** The tear its shard comes out of, and the lane's end. */
	FVector TearAt = FVector::ZeroVector;
	FVector LaneTo = FVector::ZeroVector;

	/** Where it comes out, on the floor. */
	FVector ComesOutAt = FVector::ZeroVector;

	UPROPERTY()
	TObjectPtr<ACataclysmProjectile> LastShotFired;

	/** How it comes out of the second tear. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> ArriveAnimation;

	/** How bright its eye and its tear are, brighter while it warns of a shard. */
	const FCataclysmVoidLight& GetLight() const { return Light; }

protected:
	virtual void LoadItsOtherClips() override;
	virtual void StepItsOwnRules() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Begin(ESteps What);
	void BeGone();
	void ComeOut();
	bool IsStoppedByAnother() const;
	void WearItsSize();
	void OpenATear(const FVector& Feet, const FVector& Toward);
	void ShutTheTear();

	FCataclysmVoidLight Light;
	double LightSteppedAtSeconds = 0.0;

	double StepSinceSeconds = 0.0;
	float WornAt = 1.0f;
	TWeakObjectPtr<AActor> LeavesBecauseOf;
};
