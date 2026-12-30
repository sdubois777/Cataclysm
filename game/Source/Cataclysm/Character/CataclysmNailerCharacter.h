// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "GameFramework/Actor.h"
#include "CataclysmNailerCharacter.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/**
 * One of the Nailer's nails: it flies from his hand to its place on the floor and stands there, and a chain can be drawn from it
 * to another and to his fist. DRAWING ONLY: `ACataclysmNailerCharacter` strikes. Plain grey shapes where its files are not there.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmNailersNail : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmNailersNail();
	virtual void Tick(float DeltaSeconds) override;

	/** Throws one from `Hand`, where its head is then, to stand at `Feet` `FliesSeconds` later. */
	static ACataclysmNailersNail* Throw(UWorld* World, const FVector& Hand, const FVector& Feet);

	/** A chain from its head to that of a nail that stands at `OtherFeet`. */
	void ChainTo(const FVector& OtherFeet);
	bool IsChained() const;

	/** The chain from its head to his fist, now: its middle hangs `SagsCm` lower than a taut one's. Asked again as the fist moves. */
	void PullFrom(const FVector& Fist, float SagsCm);
	bool IsPulled() const;

	/** Torn out of the floor: it flies to `Where` in `TornSeconds` and is gone. */
	void TearOutTo(const FVector& Where);

	/** Whether it has arrived. */
	bool Stands() const { return FlownForSeconds >= FliesSeconds; }

	/** From where his hand opens to the floor, at any distance: his movement gives it no more. */
	static constexpr float FliesSeconds = 0.14f;
	/** How much of it stands above the floor. */
	static constexpr float HighCm = 45.0f;
	/** How long it is, its point towards plus X. */
	static constexpr float LongCm = 54.6f;
	static constexpr float ThickCm = 4.0f;
	static constexpr float ChainThickCm = 5.0f;
	/** How long one piece of chain is, from nought along plus X. */
	static constexpr float ChainPieceCm = 100.0f;
	static constexpr float TornSeconds = 0.13f;

	static const TCHAR* const ModelPath;
	static const TCHAR* const ChainPath;
	static const TCHAR* const ChainMaterialPath;

protected:
	virtual void BeginPlay() override;

private:
	/** Lays pieces of chain from one place to another. */
	void Lay(UInstancedStaticMeshComponent& Links, const FVector& Begins, const FVector& Ends, float SagsCm) const;
	void ShowTheShaft(const FVector& Head, const FVector& Points);
	FVector HeadAsItStands() const;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Shaft;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Chain;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> ToHisFist;

	bool bOwnNail = false;
	bool bOwnChain = false;
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	float FlownForSeconds = 0.0f;
	FVector TornTo = FVector::ZeroVector;
	float TornForSeconds = -1.0f;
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
 * HE PULLS THEM TIGHT WITH HIS OWN HANDS, one in his right fist and two in his left, from the moment he has laid hold of them
 * until they strike. Without those three chains nobody understood his movement.
 *
 * HIS BODY stands in `FCataclysmVoidBodies::Nailer`; whether floors hold him in
 * `FCataclysmFloorPopulator::bTheNailerIsPlaced`. The figures are the simulation's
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
	/** WHAT A NAIL THROWS UP as it enters the floor: a few chips and a little earth. The stones are the coffin's. Judgements. */
	static const TCHAR* StruckGround;
	static const TCHAR* CrumbsPath;
	static constexpr float NailStonesRadiusCm = 80.0f;
	static constexpr int32 NailStones = 5;
	static constexpr float NailStonesLieSeconds = 1.0f;

	static constexpr float ChainsWarnSeconds = 1.3f;
	static constexpr float ChainsDamagePercent = 300.0f;
	static constexpr float DragSeconds = 0.4f;
	static const TCHAR* ChainsTags;
	/** AND THE CHAINS as they tear over the floor: dust along each side of the triangle, in so many lengths, and sparks at each nail. */
	static const TCHAR* DragPath;
	static const TCHAR* SparksPath;
	static constexpr float DragMadeCm = 190.0f;
	static constexpr int32 DragsASide = 2;
	static constexpr float SparksScale = 0.6f;

	/** When nail `Which` lands, and when the chains strike, from the beginning of the movement. */
	static constexpr float NailLandsAtSeconds(int32 Which) { return NailWarnsSeconds + Which * NailsApartSeconds; }
	static constexpr float ChainsStrikeAtSeconds = NailWarnsSeconds + (Nails - 1) * NailsApartSeconds + ChainsWarnSeconds;

	/** When the three chains to his fists are seen, and from when on they are taut. */
	static constexpr float ChainsInHandAtSeconds = 2.3f;
	static constexpr float ChainsTautAtSeconds = 2.6f;
	/** How far such a chain hangs down at first, as a share of its length. */
	static constexpr float ChainsHangShare = 0.08f;

	/** Where the head of a nail is as his hand opens: to his front, to his left and over the floor. */
	static constexpr float HandAheadCm = 41.0f;
	static constexpr float HandLeftCm = 45.0f;
	static constexpr float HandHighCm = 218.0f;

	/** Where the fist is that holds nail `Which`: his right one the first, his left one the others. */
	FVector FistOf(int32 Which) const;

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
	void PullAtTheChains(double Since);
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
