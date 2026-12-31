// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "CataclysmGorgeCharacter.generated.h"

/**
 * The Gorge, the Void's heavy fighter, one alone. The owner agreed to it on 2026-12-24. Its skin stops most of a blow. It
 * marks a lane, throws itself down it and bites whatever stands there as it arrives; then its mouth stays open, and until it
 * is shut it stands still and takes half as much damage again, from every side alike.
 *
 * A BITE THAT IS STOPPED BITES NOBODY AND LEAVES NO OPEN MOUTH: stunned or pinned on its way it has not arrived.
 *
 * ITS BODY stands in `FCataclysmVoidBodies::Gorge`; whether floors hold it in
 * `FCataclysmFloorPopulator::bTheGorgeIsPlaced`. The figures are the simulation's
 * (`tools/tests/test_the_six_new_creatures_match_the_model.py`).
 */
UCLASS()
class CATACLYSM_API ACataclysmGorgeCharacter : public ACataclysmDressedCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmGorgeCharacter();

	/** Its ordinary attack: one arm comes down, then the other. */
	virtual void AttackTarget(AActor* Target) override { PlaySwingAt(Target); }
	virtual float DesignedSecondsBetweenAttacks() const override { return DesignedAttackIntervalSeconds; }
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual bool IsChannellingItsOwnAttack() const override { return bFlies || IsItsMouthOpen(); }
	virtual void HandleDeath() override;
	virtual float RoamRadiusCm() const override { return GorgeRoamRadiusCm; }

	enum : int32 { BiteAbility = 0 };
	static constexpr int32 PhaseNeverReached = 1000;

	static constexpr float DesignedAttackIntervalSeconds = 2.0f;
	static constexpr float DesignedResistancePercent = 35.0f;
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;
	static constexpr float DesignedEvasionPercent = 0.0f;
	static constexpr float DesignedWalkSpeedCmPerSecond = 280.0f;
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;
	/** FROM MIDDLE TO MIDDLE: an arm's 1.3 metres from the edge of its body, which is 70 cm wide to either side. */
	static constexpr float DesignedMeleeReachCm = 200.0f;
	static constexpr float GorgeNoticeRadiusCm = 1000.0f;
	static constexpr float GorgeRoamRadiusCm = 600.0f;

	static constexpr float BiteLengthCm = 500.0f;
	static constexpr float BiteHalfWidthCm = 80.0f;
	static constexpr float BiteWindUpSeconds = 1.3f;
	static constexpr float BiteFliesSeconds = 0.35f;
	/** A flight that is not over so much later, held back by somebody, has been stopped. */
	static constexpr float BiteFliesTooLongSeconds = 0.25f;
	/**
	 * So near to the lane's end, past its own radius, it has arrived: a wall it comes to at a slant stops it before the end.
	 * And so near to the body of someone in its lane it touches them.
	 */
	static constexpr float ArrivesWithinCm = 30.0f;
	static constexpr float BiteCooldownSeconds = 5.0f;
	static constexpr float BiteDamagePercent = 300.0f;
	/** It stays open for so long, and then shuts. Soft until it is shut. */
	static constexpr float MouthStaysOpenSeconds = 1.5f;
	static constexpr float MouthShutsSeconds = 0.4f;
	static constexpr float OpenMouthDamageTakenMultiplier = 1.5f;
	static const TCHAR* BiteTags;
	/** WHAT ITS BITE THROWS UP: dust from under each of its four hands, and black drops out of its mouth, along its way. Judgements. */
	static const TCHAR* DustPath;
	static const TCHAR* DropsPath;
	static constexpr float DustScale = 1.3f;
	static constexpr float MouthAheadCm = 60.0f;
	static constexpr float MouthHighCm = 90.0f;

	/** Whether it stands there with its mouth open. */
	bool IsItsMouthOpen() const;

	/** The marked lane, on the floor. */
	FVector LaneFrom = FVector::ZeroVector;
	FVector LaneTo = FVector::ZeroVector;

	/** Whom the last bite caught; -1 when it did not arrive. For the tests. */
	int32 LastBiteCaught = -1;

protected:
	virtual void StepItsOwnRules() override;
	virtual bool StillStrikesInItsOwnMarkers() const override { return bFlies; }

private:
	void BiteAsItArrives();
	/** Whether the body of someone it would bite is against its own. */
	bool IsAgainstSomeoneInItsLane() const;
	void ThrowUpWhereItLands();

	bool bFlies = false;
	double FliesSinceSeconds = -1.0;
	double MouthOpenedAtSeconds = -1.0;
};
