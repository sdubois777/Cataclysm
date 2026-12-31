// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "CataclysmUnburiedCharacter.generated.h"

class UAnimSequence;
class USkeletalMeshComponent;

/**
 * THE EARTH OVER ONE, WHERE IT IS NOT ITSELF: a heap that goes flat and runs to its circle as a small crack, and the floor that opens there and
 * shuts again; and the floor opening under one that is fetched up or goes down. It shows only; every rule is the Unburied's.
 */
UCLASS(NotPlaceable, Transient)
class CATACLYSM_API ACataclysmUnburiedsEarth : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmUnburiedsEarth();
	virtual void Tick(float DeltaSeconds) override;

	/** Flat where it is, and then under the floor to `Ends`, where it opens as it arrives and lies turned as `LooksDegrees` says. */
	static ACataclysmUnburiedsEarth* Travel(UWorld* World, const FVector& Begins, const FVector& Ends, double LooksDegrees, double Size);

	/** The floor opens here after so many seconds, and shuts. */
	static ACataclysmUnburiedsEarth* OpenHere(UWorld* World, const FVector& At, double LooksDegrees, double Size, float AfterSeconds);

	bool IsOpen() const { return Shows == EShows::Opens; }

	/** Its own movements' lengths; and when it has arrived, a quarter of a second before the warning ends. */
	static constexpr float DivesSeconds = 0.2f;
	static constexpr float ArrivesAtSeconds = 0.74f;
	static constexpr float OpenSeconds = 1.5f;

	static const TCHAR* const ModelPath;
	static const TCHAR* const RunPath;
	static const TCHAR* const DivePath;
	static const TCHAR* const DeepPath;
	static const TCHAR* const RisePath;
	static const TCHAR* const OpenPath;

	/** Puts the heap's model on `Mesh`, looking the way its actor looks. False while its file is on its way. */
	static bool Dress(USkeletalMeshComponent& Mesh);

private:
	enum class EShows : uint8 { Nothing, Dives, Travels, Opens };
	void Show(EShows What);

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Model;

	EShows Shows = EShows::Nothing;
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	double FacingDegrees = 0.0;
	float OpensAtSeconds = 0.0f;
	float ForSeconds = 0.0f;
};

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
 * ITS BODY stands in `FCataclysmVoidBodies::Unburied`, and the heap in `ACataclysmUnburiedsEarth`. The figures are the simulation's
 * (`tools/tests/test_the_six_new_creatures_match_the_model.py`).
 */
UCLASS()
class CATACLYSM_API ACataclysmUnburiedCharacter : public ACataclysmDressedCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmUnburiedCharacter();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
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

	/**
	 * OUT OF THE GROUND ON ITS ARMS, and never a heap: out of a Walking Grave's coffin, whose middle is `OutOf`. It does nothing until it
	 * stands. ITS BODY IS DRAWN IN THE COFFIN first and comes over its side to where it stands.
	 */
	void ClimbOut(double StandingZ, float Seconds, const FVector& OutOf);

	/** The others that are deep round `Whom` now. */
	TArray<const ACataclysmUnburiedCharacter*> OthersDeepRound(const AActor* Whom) const;

	/** Moved by somebody else: it comes up at its next step. */
	virtual void NoteDisplaced() override;

	/** Where it comes up, on the floor. */
	FVector ComesUpAt = FVector::ZeroVector;

	/** How many its last burst struck; -1 before the first. */
	int32 LastBurstCaught = -1;

	/** The heap it runs under. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<USkeletalMeshComponent> HeapMesh;

	/** The earth that shows where it is under the floor, or where it came out of it. */
	TWeakObjectPtr<ACataclysmUnburiedsEarth> Earth;

	/** How it is fetched out of the ground without a blow, and how it goes under. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> FetchedAnimation;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> GoesUnderAnimation;

protected:
	virtual void LoadItsOtherClips() override;
	virtual void StepItsOwnRules() override;

private:
	void Become(EIs What);
	void ShowWhatItIs();
	/** Up where it stands, without a blow. */
	void ComeUpHere();
	/** And looking at that place, if one is given. */
	void StandAt(const FVector& Feet, const FVector* LooksAt);
	bool IsStoppedByAnother() const;

	// ---- What is seen of it ------------------------------------------------------------------------------------------

	/** The floor opens round it, after so many seconds. */
	void OpenTheFloorHere(float AfterSeconds);
	/** Dressed, moving as fast as it runs, with crumbs of earth behind it. */
	void ShowTheHeap();
	void ShowItClimb();
	/** Earth thrown up where it breaks through; and with its blow stones and a crack that stays. */
	void BreakTheFloor(const FVector& At, bool bWithItsBlow);
	/** One of its clips, whole from this second of it to its end, on a body that was not seen until now. */
	void AppearIn(UAnimSequence* Clip, float Rate, float FromSeconds);
	/** What falls off the claw that strikes. */
	void DropEarthOffTheClaw();

	static const TCHAR* StruckGround;
	static const TCHAR* EarthPath;
	static const TCHAR* CrumbsPath;
	static constexpr float FloorStaysCrackedSeconds = 3.0f;
	/** THE BODY IS SEEN over the floor's edge from here on in its coming up; without a warning that is where it begins. */
	static constexpr float SeenFromSeconds = 0.75f;
	/** Between two handfuls of earth behind a heap that runs. */
	static constexpr float CrumbsEverySeconds = 0.5f;
	/** The floor opens under one that goes down as its head is at it. */
	static constexpr float OpensUnderItAfterSeconds = 0.12f;
	/** How high over the coffin's side it comes. */
	static constexpr double OverTheSideCm = 45.0;

	/** Until the heap's rising ends and its running begins; and when it last left crumbs. */
	double HeapRisesUntilSeconds = -1.0;
	double CrumbsAtSeconds = 0.0;
	double ClawLandsAtSeconds = -1.0;
	int32 ClawsWith = 0;
	bool bHeapDressed = false;
	bool bHeapRuns = false;
	bool bClimbShown = false;
	double ClimbBeganAtSeconds = 0.0;
	double ClimbTakesSeconds = 1.0;
	FVector ClimbsOutOf = FVector::ZeroVector;
	/** How it falls when it is knocked over as a body; as a heap it is fetched up instead (`ComeUpHere`). */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> FallsAnimation;

	EIs Is = EIs::Heap;
	TWeakObjectPtr<const AActor> DeepRound;
	double DeepSinceSeconds = -1.0;
	double SettledAtSeconds = -1.0;
	double GoesUnderSinceSeconds = -1.0;
	bool bClimbsOut = false;
	bool bMovedByAnother = false;
};
