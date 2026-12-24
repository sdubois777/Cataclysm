// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "CataclysmAnglerCharacter.generated.h"

class ACataclysmProjectile;

/**
 * The Angler, the Void's escort in place of the Succubus: it shoots, and it pulls the player into company. The owner agreed
 * to it on 2026-12-23. It marks a circle that lies between the player and the nearest group; whoever still stands in it when
 * the warning ends is struck and dragged to its middle.
 *
 * ONE PULL AT A TIME ON A FLOOR (`ACataclysmDungeonGameMode::APullMayBegin`): an Angler that finds it taken shoots on. And
 * none whose drag a wall would stop.
 *
 * ITS EYE TELLS THE PULL: its light grows over the warning, stays for the drag and falls back.
 *
 * ITS BODY stands in `FCataclysmVoidBodies::Angler`. The figures are the simulation's
 * (`tools/tests/test_the_angler_matches_the_model.py`).
 */
UCLASS()
class CATACLYSM_API ACataclysmAnglerCharacter : public ACataclysmDressedCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmAnglerCharacter();

	/** Its ordinary attack is the bolt, an ability. */
	virtual void AttackTarget(AActor* Target) override {}
	virtual float DesignedSecondsBetweenAttacks() const override { return DesignedAttackIntervalSeconds; }
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual void HandleDeath() override;
	virtual float RoamRadiusCm() const override { return AnglerRoamRadiusCm; }

	/** A shot's range, as the Lich's: a wider body at a higher rung throws no farther. */
	virtual bool AttackReachIsAContactReach() const override { return false; }

	enum : int32 { PullAbility = 0, BoltAbility = 1 };
	static constexpr int32 PhaseNeverReached = 1000;

	static constexpr float DesignedAttackIntervalSeconds = 1.5f;
	static constexpr float DesignedResistancePercent = 15.0f;
	static constexpr float DesignedCritChancePercent = 10.0f;
	static constexpr float DesignedCritMultiplierPercent = 200.0f;
	static constexpr float DesignedEvasionPercent = 0.0f;
	static constexpr float DesignedEnergyShieldFraction = 0.30f;
	static constexpr float DesignedWalkSpeedCmPerSecond = 300.0f;
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;
	static constexpr float AnglerNoticeRadiusCm = 1000.0f;
	static constexpr float AnglerRoamRadiusCm = 600.0f;

	static constexpr float BoltRangeCm = 800.0f;
	static constexpr float BoltRadiusCm = 50.0f;
	static constexpr float BoltSpeedCmPerSecond = 1200.0f;
	static constexpr float BoltWindUpSeconds = 0.5f;
	static constexpr float BoltDamagePercent = 100.0f;
	static const TCHAR* BoltTags;

	static constexpr float PullRangeCm = 1000.0f;
	static constexpr float PullRadiusCm = 500.0f;
	/** From the player to the circle's middle, so that they stand 1 m inside its edge. */
	static constexpr float PullMiddleFromThePlayerCm = 400.0f;
	/** NEARER THAN THIS THERE IS NO PULL: 5 m and the player's 42 cm, less what they walk in 0.9 s, are 227 cm. */
	static constexpr float PullMiddleAtLeastCm = 230.0f;
	static constexpr float PullWindUpSeconds = 1.3f;
	static constexpr float PullCooldownSeconds = 10.0f;
	static constexpr float PullDamagePercent = 100.0f;
	static constexpr float DragSeconds = 0.4f;
	/** JUDGEMENT: no other pull on the floor for this long after one has ended. */
	static constexpr float RestAfterAPullSeconds = 4.0f;
	static const TCHAR* PullTags;

	/**
	 * Where the circle for this target would lie, on the floor; false when a wall stands before its middle, and when the group
	 * is so near that nobody could walk out of the circle in time.
	 */
	bool FindsAPlaceFor(const AActor& Target, FVector& OutPlace) const;

	/** Those it is dragging now. For the tests. */
	const TArray<TWeakObjectPtr<AActor>>& Dragged() const { return BeingDragged; }

	FVector PullPlace = FVector::ZeroVector;

	/** The light of its eye. For the tests. */
	const FCataclysmVoidLight& GetLight() const { return Light; }

	UPROPERTY()
	TObjectPtr<ACataclysmProjectile> LastShotFired;

protected:
	virtual void StepItsOwnRules() override;

private:
	TArray<TWeakObjectPtr<AActor>> BeingDragged;
	double DragBeganAtSeconds = 0.0;
	double DraggedLastAtSeconds = 0.0;
	FCataclysmVoidLight Light;
	double LightSteppedAtSeconds = 0.0;
};
