// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "CataclysmUnburiedCharacter.generated.h"

class UStaticMeshComponent;

/**
 * The Unburied, Death's swarm, ten together. The owner agreed to it on 2026-12-24. IT COMES AT THE PLAYER UNDER THE GROUND,
 * as a low heap of black earth that can be struck. From 5 metres away the heap goes flat, a circle warns for one second
 * beside whoever it wants, and it bursts out there and strikes everybody in the circle. Then it drags itself along on its
 * arms and claws, and goes under again when they are more than 4 metres away.
 *
 * IN THE SECOND OF ITS CIRCLE IT IS DEEP: nothing new strikes it, and what is already on it goes on. AT MOST THREE are deep
 * round one body at once, each on a side of its own. A heap that is stunned, pinned, pulled or thrown comes up where it is,
 * without its blow.
 *
 * ITS BODY stands in `FCataclysmVoidBodies::Unburied`; no floor holds it before its own is there
 * (`FCataclysmFloorPopulator::bTheUnburiedIsPlaced`). The figures are the simulation's
 * (`tools/tests/test_the_six_new_creatures_match_the_model.py`).
 */
UCLASS()
class CATACLYSM_API ACataclysmUnburiedCharacter : public ACataclysmDressedCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmUnburiedCharacter();

	virtual void BeginPlay() override;
	virtual void AttackTarget(AActor* Target) override;
	virtual float DesignedSecondsBetweenAttacks() const override { return DesignedAttackIntervalSeconds; }
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual bool IsChannellingItsOwnAttack() const override;
	virtual void HandleDeath() override;
	virtual void RefreshWalkSpeed() override;
	/** A HEAP HAS NO CLAWS, so while it waits for its turn beside the player its interval is not begun anew. */
	virtual bool HasAnOrdinaryAttack() const override { return Is == EIs::Up; }
	/** ITS JOG IS THE CRAWL: as a heap its body is not seen. */
	virtual float DesignedJogSpeedCmPerSecond() const override { return CrawlSpeedCmPerSecond; }

	enum : int32 { ComesUpAbility = 0 };
	static constexpr int32 PhaseNeverReached = 1000;

	static constexpr float DesignedAttackIntervalSeconds = 1.1f;
	static constexpr float DesignedMeleeReachCm = 120.0f;
	static constexpr float DesignedResistancePercent = 0.0f;
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;
	static constexpr float DesignedEvasionPercent = 0.0f;
	/** As a heap. */
	static constexpr float DesignedWalkSpeedCmPerSecond = 500.0f;
	/** On its arms. */
	static constexpr float CrawlSpeedCmPerSecond = 150.0f;
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;
	static constexpr float UnburiedNoticeRadiusCm = 1200.0f;

	static constexpr float DivesFromCm = 500.0f;
	static constexpr float CircleRadiusCm = 150.0f;
	static constexpr float ComesUpWindUpSeconds = 1.0f;
	static constexpr float ComesUpCooldownSeconds = 2.0f;
	static constexpr float ComesUpDamagePercent = 100.0f;
	/** The last part of its warning, in which it is seen to climb out. */
	static constexpr float ClimbsOutSeconds = 0.25f;
	/** After its blow, before it does anything else. */
	static constexpr float SettlesSeconds = 0.5f;
	static constexpr int32 MostAtOnce = 3;

	/** From the middle of whom it wants: inside its circle, so that three circles of three sides can be walked out of in their second. */
	static constexpr float BesideCm = 125.0f;
	/** THE NEAREST where a wall is close; a side with less floor is no side. */
	static constexpr float BesideAtLeastCm = 60.0f;
	/** Two that come up round one body are so far apart, where there is a side left. */
	static constexpr float ApartCm = 150.0f;

	static constexpr float GoesUnderBeyondCm = 400.0f;
	static constexpr float GoesUnderSeconds = 0.5f;
	static const TCHAR* ComesUpTags;

	enum class EIs : uint8
	{
		/** Running under the ground: a heap, which can be struck. */
		Heap,
		/** In the second of its circle: nowhere. */
		Deep,
		/** On its arms. */
		Up
	};
	EIs WhatItIs() const { return Is; }

	/** Where it comes up beside `Whom`; false when no side has floor. */
	bool FindsAPlaceBeside(const AActor* Whom, FVector& OutPlace) const;

	/** OUT OF THE GROUND ON ITS ARMS, and never a heap: out of a Walking Grave's coffin. It does nothing until it stands. */
	void ClimbOut(double StandingZ, float Seconds);

	/** The others that are deep round `Whom` now. */
	TArray<const ACataclysmUnburiedCharacter*> OthersDeepRound(const AActor* Whom) const;

	/** Moved by somebody else: it comes up at its next step. */
	virtual void NoteDisplaced() override;

	/** Where it comes up, on the floor. */
	FVector ComesUpAt = FVector::ZeroVector;

	/** How many its last burst struck; -1 before the first. */
	int32 LastBurstCaught = -1;

	/** The heap. A flat ball until its own is made. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UStaticMeshComponent> HeapMesh;

protected:
	virtual void StepItsOwnRules() override;

private:
	void Become(EIs What);
	void ShowWhatItIs();
	/** Up where it stands, without a blow. */
	void ComeUpHere();
	void StandAt(const FVector& Feet);
	bool IsStoppedByAnother() const;

	EIs Is = EIs::Heap;
	TWeakObjectPtr<const AActor> DeepRound;
	double DeepSinceSeconds = -1.0;
	double SettledAtSeconds = -1.0;
	double GoesUnderSinceSeconds = -1.0;
	bool bClimbsOut = false;
	bool bMovedByAnother = false;
};
