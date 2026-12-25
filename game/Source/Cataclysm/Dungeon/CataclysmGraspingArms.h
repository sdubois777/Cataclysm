// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "CataclysmGraspingArms.generated.h"

class UStaticMeshComponent;

/** What the four arms of one crack do, by their rule's own clock. */
enum class ECataclysmGraspingArmsDo : uint8
{
	/** The crack bursts and they push out. They hold nobody yet. */
	ComeOut,
	/** They lie on the floor and feel about, quicker and toward the player while they could take hold of them. */
	Wait,
	/** The nearest wind round the player's legs. */
	Hold,
	/** They have slipped off and lie still until they can take hold again. */
	LieLimp,
};

/** One arm: how it differs from the others, and the line it lies along now. */
struct FCataclysmGraspingArm
{
	/** The line is a smooth one through these, from its root to its tip, seen from the crack's middle on the floor. */
	static constexpr int32 Points = 10;

	/** Where it lies when it wants nothing, as degrees about the crack. */
	float LiesAtDegrees = 0.0f;
	float LongCm = 250.0f;
	/** At its root. */
	float ThickCm = 20.0f;
	/** From 0 to 1, by which it moves unlike the others. */
	float Own = 0.0f;

	/** Its place among those that hold, from 0, or `INDEX_NONE` for one that does not. */
	int32 Grips = INDEX_NONE;

	FVector At[Points] = {};
	/** How it lay in the picture before this one: the material needs it, or the engine's smoothing over several pictures tears it into dots. */
	FVector Shown[Points] = {};
	/** How it lay when it began to do something else. */
	FVector Was[Points] = {};
	/** How much it winds round legs instead of lying on the floor, 0 to 1. */
	float Winds = 0.0f;

	/** Half its thickness at this share of its length. `FAT` in `tools/generate_grasping_arms.py` is the same. */
	float HalfThickAt(float Share) const;
};

/**
 * THE FOUR ARMS OF GRASPING TENTACLES, and the crack they come out of. `docs/Enemy_Looks.md`: "Waiting: a crack with four arms, tips
 * feeling over the floor. Grabbing: they shoot up around your legs, to the hip. After 1.5 seconds they slip off and lie limp until
 * they can grab again."
 *
 * THE MODEL IS THE VOID'S ARM (`ECataclysmVoidForm::Arm`) and so is its skin; its material is another. That form stands up, bends over
 * or winds, each in a way its material works out from the time. These lie on the floor and pass from one of the things they do to the
 * next, so where each lies is worked out here and handed to the material as ten points (`tools/generate_grasping_arms.py`).
 *
 * ONLY A LOOK: who is held, how long and when again is `ACataclysmDungeonGameMode::StepGraspingTentacles`. It hangs on that rule's
 * ground and goes with it.
 */
UCLASS()
class CATACLYSM_API UCataclysmGraspingArms : public USceneComponent
{
	GENERATED_BODY()

public:
	UCataclysmGraspingArms();

	static constexpr int32 HowMany = 4;
	/** Farther than this from the player nothing of it is worked out. */
	static constexpr float WorksWithinCm = 2500.0f;
	static constexpr float ShootsInSeconds = 0.15f;
	static constexpr float SlipsOffInSeconds = 0.5f;
	/** So long before they can take hold again they stir, so that they are never dangerous while they still lie limp. */
	static constexpr float StirsBeforeSeconds = 0.4f;
	/** They wind up to here, about a player's hip. */
	static constexpr float WindsToCm = 90.0f;
	/** An arm reaches no farther than this. One who gets away farther than that is let go of, for the eye. */
	static constexpr float StretchesToCm = 480.0f;

	static const TCHAR* const ModelPath;
	static const TCHAR* const MaterialPath;
	/** Whether both of these files are in this game. Without them the arms are never seen, and what laid them has to show itself otherwise. */
	static bool CanBeShown(const FString& Model = ModelPath, const FString& Material = MaterialPath);
	/** What it is drawn with, for `FCataclysmReadyAssets`. */
	static TArray<FString> Files();

	/**
	 * Puts the crack and its arms on `Ground`, on the floor under it. They begin to come out now.
	 *
	 * @param Watched  whom they feel for
	 * @param ReachCm  how near one has to be to be taken hold of: the rule's own number
	 */
	static UCataclysmGraspingArms* PutOn(AActor& Ground, const AActor& Watched, float ReachCm);

	/** They take hold of `Who` now, until one time of the world, and lie limp until another. */
	void Hold(const AActor& Who, float UntilSeconds, float AgainAtSeconds);

	ECataclysmGraspingArmsDo Does() const;
	const FCataclysmGraspingArm& Arm(int32 Index) const { return Arms[Index]; }

	/** Whether the player is near enough for them to turn to. */
	bool Feels() const;

	/** One step of their movement; the tick's. */
	void Advance(float Seconds);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void ShortenBeforeWalls();
	void Begin(ECataclysmGraspingArmsDo What);
	/** Where an arm would lie now if it had already done what it is about to do. */
	void LieOnTheFloor(const FCataclysmGraspingArm& One, bool bLimp, FVector (&Out)[FCataclysmGraspingArm::Points]) const;
	void WindRound(const FCataclysmGraspingArm& One, const FVector& Feet, FVector (&Out)[FCataclysmGraspingArm::Points]) const;
	bool FeetOfTheHeld(FVector& Out) const;
	bool TryToShow();
	/** Draws them as they lie now. Once a picture and not oftener: how far they went since the last time is told as well. */
	void Show();
	bool IsUnderAWarning() const;

	FCataclysmGraspingArm Arms[HowMany];
	TWeakObjectPtr<const AActor> Watches;
	TWeakObjectPtr<const AActor> Holds;
	float ReachCm = 0.0f;
	float CameAtSeconds = 0.0f;
	float HoldsUntilSeconds = -1.0f;
	float AgainAtSeconds = -1.0f;

	ECataclysmGraspingArmsDo Now = ECataclysmGraspingArmsDo::ComeOut;
	float SinceSeconds = 0.0f;
	/** Runs quicker when they are eager. */
	float Phase = 0.0f;
	/** How far they turn to the player, 0 to 1. */
	float Eager = 0.0f;
	/** 1 is wet and alive, 0 dull and slack. */
	float Alive = 1.0f;
	float SeeThrough = 0.0f;
	float AskedForWarnings = 0.0f;
	bool bShown = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Meshes;
};
