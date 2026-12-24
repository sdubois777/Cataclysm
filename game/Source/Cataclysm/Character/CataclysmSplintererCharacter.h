// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "CataclysmSplintererCharacter.generated.h"

class ACataclysmProjectile;

/**
 * The Splinterer, the Void's far shooter, one alone. The owner agreed to it on 2026-12-24. IT IS THE ONE SHOOTER WHOSE SHOT
 * DOES NOT COME FROM IT: a tear opens 3 metres from its target, on a side or behind them where the floor is free, and a
 * shard flies out of it down a marked lane through the place where they stood.
 *
 * WHEN SOMEBODY IS WITHIN 4 METRES it goes into its tear and comes out of another 8 metres away, which opens as it goes, so
 * the player sees where. For the half second between it is nowhere: nothing strikes it.
 *
 * ITS BODY stands in `FCataclysmVoidBodies::Splinterer`; no floor holds it before its own is there
 * (`FCataclysmFloorPopulator::bTheSplintererIsPlaced`). The figures are the simulation's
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
	virtual bool IsChannellingItsOwnAttack() const override { return IsGone(); }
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
	static const TCHAR* ShardTags;

	static constexpr float StepsWithinCm = 400.0f;
	static constexpr float StepsAwayCm = 800.0f;
	/** THE LEAST IT GOES where a wall is near; with no floor so far it stays and shoots. */
	static constexpr float StepsAtLeastCm = 500.0f;
	static constexpr float StepCooldownSeconds = 10.0f;
	static constexpr float GoneSeconds = 0.5f;

	/** Where a tear opens beside one who stands at `Feet`, and where the lane out of it ends; false with no floor round them. */
	bool FindsATear(const FVector& Feet, FVector& OutTear, FVector& OutEnd) const;

	/** Where it would come out, away from `Near`; false when there is nowhere. */
	bool FindsAWayOut(const FVector& Near, FVector& OutPlace) const;

	/** Whether it is between its two tears now. */
	bool IsGone() const { return GoneSinceSeconds >= 0.0; }

	/** The tear its shard comes out of, and the lane's end. */
	FVector TearAt = FVector::ZeroVector;
	FVector LaneTo = FVector::ZeroVector;

	/** Where it comes out, on the floor. */
	FVector ComesOutAt = FVector::ZeroVector;

	UPROPERTY()
	TObjectPtr<ACataclysmProjectile> LastShotFired;

protected:
	virtual void StepItsOwnRules() override;

private:
	void GoIn();
	void ComeOut();
	/** Drawn, struck and walking, or none of the three. */
	void BeThere(bool bThere);

	double GoneSinceSeconds = -1.0;
};
