// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "GameFramework/Actor.h"
#include "CataclysmVoidDaggerLook.generated.h"

class ACataclysmModelLook;
class ACharacter;
class USceneComponent;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * THE VOID'S DAGGER: YOU ARE NOT WHERE THEY STRIKE (`docs/Skill_Looks.md`, "Void", "Dagger"). What its five skills and seven skill enchantments show that is no
 * thrown slime: the hollow blade, the wounds that close and open again, the hole through a body, the enemy that swells, the run as a smear, the two doors.
 * Its thrown slime is in the table of `CataclysmSkillVisualsVoid.cpp`, and both are made by `tools/generate_void_dagger.py`.
 *
 * ONLY WHAT IS SEEN. The rules of these skills know nothing of it.
 */
struct CATACLYSM_API FCataclysmVoidDaggerLook
{
	static const TCHAR* const SupportRow;
	static const TCHAR* const HeavyRow;
	static const TCHAR* const UltimateRow;
	static const TCHAR* const MovementRow;
	static const TCHAR* const SpecialRow;

	/** The coat of slime in which an enemy swells, and what is left of the dagger. */
	static const TCHAR* const SwellsMaterial;
	static const TCHAR* const OutlineMaterial;
	/** The user, black and wet from head to foot with all it wears, and whom its smear takes in. */
	static const TCHAR* const WetMaterial;
	static const TCHAR* const WetOnCardsMaterial;
	/** An eye that sits in a body, without the long strands of the one that hangs in the air; and the hole of a stab, with a thin dark rim. */
	static const TCHAR* const EyeInSkinMaterial;
	static const TCHAR* const HoleMaterial;

	/** What `FCataclysmOtherLook::All` lists. */
	static const FCataclysmOtherLook Look;

	/** AT MOST SO MANY OF ONE KIND on all enemies together: closed wounds, cuts in a back, small tears. The oldest goes first. */
	static constexpr int32 MostOnEnemies = 20;

	/** A wound is shut so long after the blow, and is a thin line from then on. */
	static constexpr float WoundShutsSeconds = 0.3f;
	/** A tear that leaves a dead body is at the next one so long after it set off. */
	static constexpr float DartsSeconds = 0.12f;
	static constexpr float HoleSeconds = 0.45f;
	/** From behind the hole is so many times as wide. */
	static constexpr float FromBehindTimes = 2.0f;

	/** HOW FAR A SWOLLEN BODY STANDS OUT AT MOST, as a part of its height. */
	static constexpr float SwellsShare = 0.08f;
	/** An enemy shows so many eyes as you slip in and so many after `EyesInSeconds`. */
	static constexpr int32 FewestEyes = 3;
	static constexpr int32 MostEyes = 12;
	static constexpr float EyesInSeconds = 2.0f;
	static int32 EyesAfter(float Seconds);
	/** Where each of them sits in this body's skin, before it swells. */
	static TArray<FVector> EyePlaces(const AActor& Body);
	/** How fast a steered enemy's steps play at this moment, as a part of their own speed: still, then a start, then still again. */
	static float JerkAt(double Seconds);

	/** The large eye over an enemy is at most so much of its height wide. */
	static constexpr float LargeEyeShare = 1.0f / 3.0f;

	/** Everything of these looks goes with its floor. Answers how many went. */
	static int32 EndWithTheFloor(UWorld& World);
};

/** One thing of these looks that lives for a while and has to be told when to end. */
UCLASS(Abstract, NotBlueprintable)
class CATACLYSM_API ACataclysmDaggerShown : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmDaggerShown();

	/** It closes and is gone within half a second. May be asked twice. */
	virtual void EndsSoon();
	bool IsEnding() const { return bEnding; }

	/** Takes along what hangs on it. */
	TArray<TWeakObjectPtr<ACataclysmModelLook>> Forms;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	/** Whether whoever it belongs to is there and alive. */
	bool ItsUserLives() const;

	TWeakObjectPtr<const AActor> User;
	bool bEnding = false;
	static constexpr float ClosesSeconds = 0.35f;
};

/** HOLLOW EDGE: of the dagger only its outline is left, dark inside, and slime hangs from it. It goes when another weapon is in that hand, or none. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmHollowDagger : public ACataclysmDaggerShown
{
	GENERATED_BODY()

public:
	static ACataclysmHollowDagger* Begin(const AActor& User);
	virtual void EndsSoon() override;

	/** Whether the dagger it lies on is still held. Read by tests. */
	bool IsStillHeld() const;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Ask();

	TWeakObjectPtr<UStaticMeshComponent> On;
	TWeakObjectPtr<UStaticMesh> Model;
	FTimerHandle Asking;
};

/**
 * WHAT HANGS ON ENEMIES FOR LONGER THAN A MOMENT, of one user: closed wounds, cut backs, and the eye over or on an enemy. They close by themselves when that enemy dies; this
 * closes them when the user dies or puts the dagger away. One for each user, and it goes when nothing is left.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmDaggerWatch : public ACataclysmDaggerShown
{
	GENERATED_BODY()

public:
	static void Over(const AActor& User, ACataclysmModelLook* Made);

private:
	void Ask();

	/** The dagger that was held as the first of them was made. Nothing for a user who shows none, such as a copy's or a trap's. */
	TWeakObjectPtr<const UStaticMeshComponent> Dagger;
	TWeakObjectPtr<const UStaticMesh> Model;
	FTimerHandle Asking;
};

/** UNDER ITS SKIN: the enemy somebody is inside. A coat of slime swells on it, and eyes open all over that, more the longer it lasts. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmSwollenEnemy : public ACataclysmDaggerShown
{
	GENERATED_BODY()

public:
	ACataclysmSwollenEnemy();

	static ACataclysmSwollenEnemy* Begin(const AActor& User, AActor& Host, float AfterSeconds);
	/** The one `User` is inside of, or null. */
	static ACataclysmSwollenEnemy* Of(const AActor& User);

	/** Its eyes look there, and it walks in jerks: whoever is inside steers it. */
	void LooksAt(const FVector& Aim);
	virtual void EndsSoon() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Read by tests. */
	int32 EyesOpen() const { return Eyes.Num(); }
	const AActor* InsideOf() const { return Host.Get(); }

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void OpenAnEye();
	void GoInJerks();
	void GoEvenly();

	struct FEye
	{
		TWeakObjectPtr<USceneComponent> At;
		FQuat Began = FQuat::Identity;
		/** Where it looks when nobody steers. */
		FVector Away = FVector::ForwardVector;
		double LooksElsewhereAt = 0.0;
	};
	TArray<FEye> Eyes;
	TWeakObjectPtr<AActor> Host;
	TWeakObjectPtr<USkeletalMeshComponent> Skin;
	FCataclysmLayerPaint Coat;
	double BeganAt = 0.0;
	TOptional<FVector> Aim;
	double AimedAt = 0.0;
	/** What the steps' speed was before this wrote it, and what this wrote. */
	float OwnRate = 1.0f;
	float WrittenRate = -1.0f;
};

/** A COPY OF THE USER UNDER SLIME, for the moment nobody would see otherwise: how it dives into an enemy, and how it steps backward through a door. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmSlimeFigure : public ACataclysmDaggerShown
{
	GENERATED_BODY()

public:
	ACataclysmSlimeFigure();

	/** Never longer than `MostSeconds`, and never two of one user. `bShrinks` as it goes into a body. */
	static ACataclysmSlimeFigure* Begin(const ACharacter& Of, FName SkillRow, const FVector& From, const FVector& To, const FVector& Faces, float Seconds, bool bShrinks);
	static constexpr float MostSeconds = 0.3f;
	virtual void EndsSoon() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	double BeganAt = 0.0;
	float Within = 0.2f;
	bool bShrinking = false;
};

/** SLIP OUT: the user under slime for as long as the run lasts, and what its dead leave in its smear. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmSmearRun : public ACataclysmDaggerShown
{
	GENERATED_BODY()

public:
	ACataclysmSmearRun();

	static ACataclysmSmearRun* Begin(const AActor& User);
	static ACataclysmSmearRun* Of(const AActor& User);
	/** One it killed is drawn into the smear, which is longer from then on. */
	void TakesIn(AActor& Dead);
	virtual void EndsSoon() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Read by tests. */
	int32 Taken() const { return Counted; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	struct FTaken
	{
		TWeakObjectPtr<AActor> Body;
		FVector Scale = FVector::OneVector;
		FVector Moved = FVector::ZeroVector;
		double From = 0.0;
	};
	/** Its drawn body so far on its way to the smear. At nought it is where and as large as it was. */
	static void Draw(FTaken& One, const FVector& By, float Share);

	TArray<FTaken> Going;
	TArray<TWeakObjectPtr<UObject>> Longer;
	int32 Counted = 0;
	static constexpr float TakesSeconds = 0.22f;
};

/** TRADE PLACES: two tears that turn about one of their edges like doors, one behind where the user stood and one behind where it is now. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmTwoDoors : public ACataclysmDaggerShown
{
	GENERATED_BODY()

public:
	ACataclysmTwoDoors();

	static ACataclysmTwoDoors* Begin(const AActor& User, const FVector& Left, const FVector& Reached);
	virtual void Tick(float DeltaSeconds) override;

	static constexpr float TurnsSeconds = 0.35f;
	static constexpr float Seconds = 0.45f;
	/** So far behind each of the two a door stands. */
	static constexpr double BehindCm = 75.0;
	/** Read by tests. */
	FVector DoorAt(int32 Which) const { return Places[Which]; }

private:
	void Turn();

	UPROPERTY()
	TObjectPtr<USceneComponent> Hinges[2];
	FVector Places[2] = {FVector::ZeroVector, FVector::ZeroVector};
	double BeganAt = 0.0;
};
