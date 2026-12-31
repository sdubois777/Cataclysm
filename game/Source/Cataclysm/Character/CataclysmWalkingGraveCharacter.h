// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "GameFramework/Actor.h"
#include "CataclysmWalkingGraveCharacter.generated.h"

class ACataclysmUnburiedCharacter;
class UStaticMeshComponent;

/**
 * A coffin that has fallen off a Walking Grave: it falls for 0.8 seconds, then two Unburied climb out of the ground beside it. IT
 * OPENS WHATEVER BECOMES OF WHAT CARRIED IT. A plain grey box until its own model is made.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmGravesCoffin : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmGravesCoffin();
	virtual void Tick(float DeltaSeconds) override;

	/** One that falls to `Feet`, on the floor, lying across `Way`. */
	static ACataclysmGravesCoffin* Fall(UWorld* World, const FVector& Feet, const FVector& Way);

	static constexpr float FallsSeconds = 0.8f;
	static constexpr float FallsFromCm = 220.0f;
	/** Empty, before it is gone. */
	static constexpr float LiesSeconds = 6.0f;
	static constexpr int32 Holds = 2;
	/** From its middle to where each climbs out. */
	static constexpr float ApartCm = 55.0f;
	static constexpr float ClimbSeconds = 1.0f;

	bool IsOpen() const { return bOpen; }

	/** Who climbed out of it. */
	TArray<TWeakObjectPtr<ACataclysmUnburiedCharacter>> Released;

private:
	void Open();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Box;

	float FellForSeconds = 0.0f;
	bool bOpen = false;
};

/**
 * The Walking Grave, Death's large one, one alone. The owner agreed to it on 2026-12-24: a hill of black earth twice as tall as
 * the player, carried by dead arms. It throws its whole weight on the ground before it, and it opens the earth in a lane towards
 * the player. AT THREE QUARTERS, HALF AND ONE QUARTER OF ITS HEALTH A COFFIN FALLS OFF, and two Unburied climb out who are worth
 * nothing. Who kills it quickly fights less of what it carries.
 *
 * ITS BODY stands in `FCataclysmVoidBodies::WalkingGrave`; no floor holds it before its own is there
 * (`FCataclysmFloorPopulator::bTheWalkingGraveIsPlaced`), and none above the second. The figures are the simulation's
 * (`tools/tests/test_the_six_new_creatures_match_the_model.py`).
 */
UCLASS()
class CATACLYSM_API ACataclysmWalkingGraveCharacter : public ACataclysmDressedCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmWalkingGraveCharacter();

	/** IT HAS ITS TWO ATTACKS AND NOTHING ELSE; only an echo of the past is ordered this one, and falls. */
	virtual void AttackTarget(AActor* Target) override;
	virtual bool HasAnOrdinaryAttack() const override { return false; }
	virtual float DesignedSecondsBetweenAttacks() const override { return DesignedAttackIntervalSeconds; }
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual bool IsChannellingItsOwnAttack() const override;

	enum : int32 { FallAbility = 0, GraveAbility = 1 };

	/** Between one of its attacks and the other: the Abyssal Warden's, whose place it takes. */
	static constexpr float DesignedAttackIntervalSeconds = 2.4f;
	/** HOW NEAR IT WALKS. It begins its attacks from farther. */
	static constexpr float DesignedMeleeReachCm = 200.0f;
	static constexpr float DesignedResistancePercent = 35.0f;
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;
	static constexpr float DesignedEvasionPercent = 0.0f;
	static constexpr float DesignedWalkSpeedCmPerSecond = 200.0f;
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;
	static constexpr float WalkingGraveNoticeRadiusCm = 1200.0f;
	static constexpr float BodyRadiusCm = 100.0f;

	/** Falls forward: a circle whose middle lies this far ahead of its own, so it reaches 5 metres before it. */
	static constexpr float FallAheadCm = 100.0f;
	static constexpr float FallRadiusCm = 400.0f;
	static constexpr float FallsWithinCm = 500.0f;
	static constexpr float FallWindUpSeconds = 1.6f;
	static constexpr float FallCooldownSeconds = 7.0f;
	static constexpr float FallDamagePercent = 300.0f;
	/** Until it is up again. */
	static constexpr float GetsUpSeconds = 1.2f;
	static const TCHAR* FallTags;

	static constexpr float GraveLaneCm = 800.0f;
	static constexpr float GraveHalfWidthCm = 70.0f;
	static constexpr float GraveWindUpSeconds = 1.3f;
	static constexpr float GraveCooldownSeconds = 10.0f;
	static constexpr float GraveDamagePercent = 200.0f;
	static constexpr float GraveClosesSeconds = 0.5f;
	static const TCHAR* GraveTags;

	/** The shares of its health at which a coffin falls off. */
	static constexpr int32 Coffins = 3;
	static constexpr float CoffinFallsAtShare[Coffins] = {0.75f, 0.50f, 0.25f};
	/** Beside its body, from its middle. */
	static constexpr float CoffinBesideCm = 190.0f;

	/** What it struck or marks now, on the floor. */
	FVector FallAt = FVector::ZeroVector;
	FVector LaneFrom = FVector::ZeroVector;
	FVector LaneTo = FVector::ZeroVector;

	/** How many its last blow struck; -1 before the first. */
	int32 LastBlowCaught = -1;

	/** Every coffin it has lost. */
	TArray<TWeakObjectPtr<ACataclysmGravesCoffin>> FallenCoffins;

protected:
	virtual void StepItsOwnRules() override;

private:
	void FindTheCircle();
	void DropACoffin();

	double BusyUntilSeconds = -1.0;
	/** How many of the marks its health has passed; none asked yet at first. */
	int32 MarksPassed = INDEX_NONE;
};
