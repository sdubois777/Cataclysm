// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "GameFramework/Actor.h"
#include "CataclysmNailerCharacter.generated.h"

class UStaticMeshComponent;

/**
 * One of the Nailer's nails: it flies from his hand to its place on the floor and stands there, and a chain can be drawn from it
 * to another. DRAWING ONLY: `ACataclysmNailerCharacter` strikes. Two plain grey shapes until its own model is made.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmNailersNail : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmNailersNail();
	virtual void Tick(float DeltaSeconds) override;

	/** Throws one from `Hand`, to stand at `Feet` `FliesSeconds` later. */
	static ACataclysmNailersNail* Throw(UWorld* World, const FVector& Hand, const FVector& Feet);

	/** A chain from its head to that of a nail that stands at `OtherFeet`. */
	void ChainTo(const FVector& OtherFeet);
	bool IsChained() const;

	/** Whether it has arrived. */
	bool Stands() const { return FlownForSeconds >= FliesSeconds; }

	static constexpr float FliesSeconds = 0.3f;
	/** How much of it stands above the floor. */
	static constexpr float HighCm = 45.0f;
	static constexpr float ThickCm = 4.0f;
	static constexpr float ChainThickCm = 5.0f;

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Shaft;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Chain;

	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	float FlownForSeconds = 0.0f;
};

/**
 * The Nailer, Death's far shooter, one alone. The owner agreed to him on 2026-12-24. IN ONE MOVEMENT HE THROWS THREE COFFIN NAILS:
 * the first at the place where his target stands, the other two 3.5 metres from it and from each other, on the side they walk
 * to. Then chains jump from nail to nail: whoever is still inside the triangle is struck and dragged to its middle, and the
 * nails are gone. He throws none for 4 seconds after that.
 *
 * ONE TRIANGLE AT A TIME ON A FLOOR, by the rule that holds the Angler's pulls (`ACataclysmDungeonGameMode::APullMayBegin`):
 * another Nailer waits with his nails. WHERE NO TRIANGLE FINDS ROOM he throws his three nails and there are no chains.
 *
 * HIS BODY stands in `FCataclysmVoidBodies::Nailer`; no floor holds him before his own is there
 * (`FCataclysmFloorPopulator::bTheNailerIsPlaced`). The figures are the simulation's
 * (`tools/tests/test_the_six_new_creatures_match_the_model.py`).
 */
UCLASS()
class CATACLYSM_API ACataclysmNailerCharacter : public ACataclysmDressedCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmNailerCharacter();

	/** HE HAS THE NAILS AND NOTHING ELSE, so while another's triangle holds them back no time of his own runs. */
	virtual void AttackTarget(AActor* Target) override {}
	virtual bool HasAnOrdinaryAttack() const override { return false; }
	virtual float DesignedSecondsBetweenAttacks() const override { return DesignedAttackIntervalSeconds; }
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual bool IsChannellingItsOwnAttack() const override { return NailsStanding > 0; }
	virtual void HandleDeath() override;

	/** HE MUST SEE WHOM HE THROWS AT. */
	virtual bool HasAClearShotAt(const AActor* Target) const override;

	/** A throw's range: a wider body at a higher rung throws no farther. */
	virtual bool AttackReachIsAContactReach() const override { return false; }

	enum : int32 { NailsAbility = 0 };
	static constexpr int32 PhaseNeverReached = 1000;
	static constexpr int32 Nails = 3;

	/** FROM HIS FIRST NAIL, as every creature's is counted from its blow: 4 seconds after the chains he begins again. */
	static constexpr float DesignedAttackIntervalSeconds = 6.5f;
	static constexpr float DesignedResistancePercent = 20.0f;
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;
	static constexpr float DesignedEvasionPercent = 0.0f;
	static constexpr float DesignedWalkSpeedCmPerSecond = 300.0f;
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;

	/** He sees as far as he throws. */
	static constexpr float NailReachCm = 1400.0f;
	static constexpr float NailRadiusCm = 100.0f;
	static constexpr float NailWarnsSeconds = 0.8f;
	static constexpr float NailDamagePercent = 150.0f;
	/** From one nail's landing to the next one's. */
	static constexpr float NailsApartSeconds = 0.6f;
	/** From any of the three to any other. */
	static constexpr float NailsApartCm = 350.0f;
	/** How long nails without chains stay in the floor. */
	static constexpr float NailsStaySeconds = 8.0f;
	static const TCHAR* NailTags;

	static constexpr float ChainsWarnSeconds = 1.3f;
	static constexpr float ChainsDamagePercent = 300.0f;
	static constexpr float DragSeconds = 0.4f;
	static const TCHAR* ChainsTags;

	/** When nail `Which` lands, and when the chains strike, from the beginning of the movement. */
	static constexpr float NailLandsAtSeconds(int32 Which) { return NailWarnsSeconds + Which * NailsApartSeconds; }
	static constexpr float ChainsStrikeAtSeconds = NailWarnsSeconds + (Nails - 1) * NailsApartSeconds + ChainsWarnSeconds;

	/**
	 * Where the second and the third nail stand for a first one at `First`, towards `Way` where the floor allows; false when no
	 * side has room for a triangle, and then they stand as far that way as the floor goes.
	 */
	bool FindsRoomFor(const FVector& First, const FVector& Way, FVector& OutSecond, FVector& OutThird) const;

	/** Whether a body of `BodyRadiusCm` whose middle is at `Where` touches the triangle of his nails. */
	bool IsInTheTriangle(const FVector& Where, float BodyRadiusCm) const;
	FVector MiddleOfTheTriangle() const { return (NailAt[0] + NailAt[1] + NailAt[2]) / 3.0; }

	/** Where the nails stand, on the floor. */
	FVector NailAt[Nails] = {FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector};
	/** Whether they stand in a triangle, so that chains come. */
	bool bIsATriangle = false;
	/** How many of this movement stand in the floor. */
	int32 NailsStanding = 0;
	/** How many his last chains struck; -1 before the first. */
	int32 LastChainsCaught = -1;

	/** Those he is dragging now. For the tests. */
	const TArray<TWeakObjectPtr<AActor>>& Dragged() const { return BeingDragged; }

	/** The nails of this movement that are drawn. */
	TArray<TWeakObjectPtr<ACataclysmNailersNail>> DrawnNails;

protected:
	virtual void StepItsOwnRules() override;
	virtual bool StillStrikesInItsOwnMarkers() const override { return NailsStanding > 0; }
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	bool IsThrowing() const { return BeganAtSeconds >= 0.0; }
	void Aim(AActor* Target);
	void Warn(int32 Which);
	void Land(int32 Which);
	void WarnOfTheChains();
	void ChainsStrike();
	void Drag();
	/** The movement is over; with `bNailsGo` its nails go too. */
	void End(bool bNailsGo);

	double BeganAtSeconds = -1.0;
	TWeakObjectPtr<AActor> ThrownAt;
	int32 NailsWarned = 0;
	int32 NailsThrown = 0;
	bool bChainsWarned = false;
	TWeakObjectPtr<ACataclysmTelegraphMarker> Circles[Nails];

	TArray<TWeakObjectPtr<AActor>> BeingDragged;
	FVector DragsTo = FVector::ZeroVector;
	double DragBeganAtSeconds = 0.0;
	double DraggedLastAtSeconds = 0.0;
};
