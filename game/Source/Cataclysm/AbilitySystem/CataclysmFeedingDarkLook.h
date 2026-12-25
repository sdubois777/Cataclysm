// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmSwimmersWay.h"
#include "GameFramework/Actor.h"
#include "CataclysmFeedingDarkLook.generated.h"

class ACharacter;
class UDecalComponent;
class UMaterialInstanceDynamic;

/** Which of the dead one pair of jaws takes, and round where. */
struct FCataclysmDarkBite
{
	FVector Middle = FVector::ZeroVector;
	/** Places in the list that was shared out. */
	TArray<int32> Takes;
};

/**
 * FEEDING DARK: SOMETHING HUGE SWIMS UNDER THE FLOOR AND FOLLOWS WHOEVER CARRIES THE AURA (the owner, 2026-12-24, on the ring of mouths before it: "this
 * weird ring of mouths in a circle around you? Can probably come up with a better visual for that"). Only what is seen; the aura's rules know nothing of it.
 *
 * Quiet, one long dark body goes round under the stone (`ACataclysmDarkSwimmer`). Where an enemy dies two jaws come up, shut over it and take it down, and
 * what they swallowed runs under the floor to the user (`ACataclysmDarkFeast`). A living Boss is only snapped at, beside its foot.
 *
 * The models and materials are made by `tools/generate_feeding_dark.py`.
 */
struct CATACLYSM_API FCataclysmFeedingDarkLook
{
	static const TCHAR* const SkillRow;
	static const TCHAR* const JawsModel;
	static const TCHAR* const JawsMaterial;
	static const TCHAR* const BreakModel;
	static const TCHAR* const BreakMaterial;
	/** The body under the stone, and what runs or opens there for a moment: decals. */
	static const TCHAR* const BodyMaterial;
	static const TCHAR* const RunsMaterial;

	/** What `FCataclysmOtherLook::All` lists. */
	static const FCataclysmOtherLook Look;

	/** AT MOST SO MANY PAIRS OF JAWS AT ONCE for one user, who kills about sixty a minute and often five with one blow. */
	static constexpr int32 MostBites = 3;
	/** One pair takes every body so near its middle. */
	static constexpr float TakesWithinCm = 200.0f;

	/** Those who died together, shared out: as many as possible to each of the `Free` pairs, and the places of those that are left. */
	static TArray<int32> ShareOut(TConstArrayView<FVector> Dead, int32 Free, TArray<FCataclysmDarkBite>& OutBites);

	/** THE JAWS NEVER RISE ROUND THE USER, to whose feet some skills drag the dead: made smaller, and then moved off along the line from the user. How large they are now. */
	static float KeepOffTheUser(FVector& Middle, float RoundCm, const FVector& User);
	static constexpr float SmallestRoundCm = 100.0f;
	/** From the user's middle to the edge of the jaws. */
	static constexpr float OffTheUserCm = 45.0f;
};

/** THE LONG DARK BODY UNDER THE STONE: one decal, so the stone stays to be seen and every warning lies above it. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmDarkSwimmer : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmDarkSwimmer();

	/** Round `On` as it goes, or round the place it is put at when that is null. Null when its material is not here. */
	static ACataclysmDarkSwimmer* Begin(UWorld& World, USceneComponent* On, const FVector& At, float BodyLongCm);

	/** It dives and is gone. May be asked twice. */
	void Dive();
	bool IsDiving() const { return bDiving; }

	/** With the user, and with a minion or a gadget that carries the aura. */
	static constexpr float LongCm = 550.0f;
	static constexpr float SmallLongCm = 300.0f;
	static constexpr float DivesSeconds = 0.6f;
	static constexpr float ComesUpSeconds = 0.5f;
	static constexpr float SagsSeconds = 0.4f;
	/** Whoever is so much farther away within one frame was put there: it dives and comes up beside that place, and does not shoot across the floor. */
	static constexpr float PutElsewhereCm = 250.0f;

	/** Read by tests. */
	const FCataclysmSwimmersWay* Way() const { return Its.GetPtrOrNull(); }
	float Shown() const { return ShownShare; }

	virtual void Tick(float DeltaSeconds) override;

private:
	FVector Middle() const;

	UPROPERTY()
	TObjectPtr<UDecalComponent> Dark;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Paint;

	TWeakObjectPtr<USceneComponent> GoesWith;
	bool bGoesWithABody = false;
	TOptional<FCataclysmSwimmersWay> Its;
	FVector Was = FVector::ZeroVector;
	float Own = 0.0f;
	float ShownShare = 0.0f;
	/** The carrier was put elsewhere: it dives first. */
	bool bGoesThere = false;
	bool bDiving = false;
	double FloorAskedAt = -1.0;
	double FloorZ = 0.0;
};

/** WHAT THE THING UNDER THE FLOOR EATS FOR ONE USER: the jaws, the bodies they take down and the lumps that run to the user. Gone when nothing is left to do. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmDarkFeast : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmDarkFeast();

	/** The user's one, made if there is none. */
	static ACataclysmDarkFeast* Of(const AActor& User);

	/** One died at this place. SHARED OUT IN THE NEXT FRAME, with everybody else who died of the same blow. `Body` may be gone. */
	void Eats(const FVector& At, AActor* Body);
	/** The jaws snap once beside the foot of one that lives, on the user's side. */
	void SnapsAt(const AActor& Body, const FVector& TowardTheUser);

	/** So long after they broke through the jaws meet, what they took is gone, and the lump sets off. `SHUTS_AT + SHUT_FOR` in the material's text. */
	static constexpr float ShutsAfterSeconds = 0.35f;
	static constexpr float TakesFromSeconds = 0.12f;
	static constexpr float BiteSeconds = 0.6f;
	static constexpr float BreakSeconds = 0.95f;
	static constexpr float LumpSeconds = 0.3f;
	static constexpr float SinksSeconds = 0.35f;
	static constexpr float SnapWideCm = 80.0f;
	/** One that is dragged on without an end is eaten all the same after so long. */
	static constexpr float WaitsAtMostSeconds = 0.4f;

	/** Pairs of jaws that are up now. Read by tests, as the next. */
	int32 BitesNow() const;
	int32 BodiesGoingDown() const { return Bodies.Num(); }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	struct FDead
	{
		FVector At;
		TWeakObjectPtr<AActor> Body;
		float RoundCm = 45.0f;
		/** Seconds since it died, and since it last moved. */
		float Since = 0.0f;
		float Rests = 0.0f;
	};
	struct FBite
	{
		FVector Middle;
		double BeganAt = 0.0;
		float LumpWideCm = 0.0f;
		bool bLumpWent = false;
	};
	struct FGoesDown
	{
		TWeakObjectPtr<AActor> Body;
		/** How far in all, and how far its drawn body has been moved, in the world and in the space of its actor. */
		FVector By;
		FVector Moved = FVector::ZeroVector;
		double From = 0.0;
		double Until = 0.0;
	};
	struct FLump
	{
		TWeakObjectPtr<UDecalComponent> Dark;
		FVector From;
		double BeganAt = 0.0;
		float WideCm = 0.0f;
	};

	void ShareOutTheDead(TArray<FDead> Dead);
	void Bite(const FVector& Middle, float RoundCm, float LumpWideCm);
	void TakeDown(const FDead& One, const FVector& Toward, float After, float Within);
	void Lay(FLump& Lump, const FVector& To);
	/** Its drawn body goes down with this share of the way. */
	static void MoveTheBody(FGoesDown& One, float Share);

	TWeakObjectPtr<const AActor> User;
	TArray<FDead> JustDied;
	/** Whether one that just died lies still, or has been waited for long enough: what a skill drags off is eaten where it comes to lie. */
	static bool LiesStill(FDead& One, float DeltaSeconds);
	TArray<FBite> Bites;
	TArray<FGoesDown> Bodies;
	TArray<FLump> Lumps;
};
