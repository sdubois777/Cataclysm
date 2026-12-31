// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Animation/AnimInstance.h"
#include "CoreMinimal.h"

#include "CataclysmPlayerHandsAnimInstance.generated.h"

/**
 * WHAT A BODY OF THE PLAYER'S OWN DOES WITH ITS HANDS AFTER ITS MOVEMENT IS MADE: the parent of the post-process animation blueprints
 * of the two bodies (`/Game/PlayerBodies/Hands/ABP_PlayerHands_<Sex>`, made by `tools/generate_slider_bodies.py`, never in git). The
 * grey figure has none, and moves as it always did.
 *
 * THE HANDS CLOSE ROUND WHAT THEY HOLD. No clip of ours moves a finger: on the grey figure's black gloves nobody saw the open hands,
 * on a person it is the first thing one sees (the coordinator, 2026-12-31). The blueprint lays a grip's fingers over the clip's
 * (`UCataclysmBodyAuthoring::MakeTheGrip` works them out for each body); the wrist stays as the clip has it.
 *
 * THE LEFT HAND IS BROUGHT TO THE WEAPON. A body of our own has its own shoulders (a woman's shoulder joints lie 4.4 cm nearer each
 * other than the mannequin's), and every clip was made on the mannequin: the right hand holds the weapon by its socket as it always
 * did, and the left would close in the air beside the shaft, 4.3 to 4.6 cm off on a woman in every two-handed attack (measured
 * 2026-12-31). Ruled 2026-12-30: her shoulder width stays, and the hand is brought to the place on the shaft where the mannequin's
 * left hand would be (`UCataclysmAnimationAuthoring::MakeTheHandsGraph`).
 *
 * THIS CLASS SAYS WHEN, as the three numbers the blueprint's nodes read.
 *
 * AND HOW THE BODY STANDS. Every clip was made on the mannequin, which stands as a man: feet wide, arms away, shoulders up. A woman
 * stands with her shoulders lower and a little back, her upper arms nearer and, while she stands, her feet nearer each other
 * (ordered 2026-12-30, STAGE 3). That is laid over the clip as eight small turns, each about the bone's own joint and counted in the
 * body's own directions, and faded out while a blow plays. A DEAD BODY HAS NONE OF IT, and its left hand is brought nowhere.
 *
 * AND A BODY WITH MORE ON IT THAN THE MANNEQUIN KEEPS ITS ARMS OUT OF ITSELF: its upper arms are turned away from it by its weight
 * and muscle while it stands and goes, and forward while a blow plays, where the forearms cross the belly in front (the coordinator,
 * 2026-12-31: her stance fades out in a blow, the turn that keeps the arms out of the trunk stays and is there a forward turn).
 * How far is read off a table measured on film, 2026-12-31: for each sex at the ends of both sliders, each turn tried and how deep
 * the arms then still lay in the trunk.
 */
UCLASS()
class CATACLYSM_API UCataclysmPlayerHandsAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** How much the right hand is closed round a grip: 0 as the clip has it, 1 wholly. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Hands")
	float GripRight = 0.0f;

	/** The same of the left hand. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Hands")
	float GripLeft = 0.0f;

	/** How much the left hand is brought to the weapon the right hand holds: 0 not at all, 1 wholly. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Hands")
	float BothHands = 0.0f;

	/** The stance's turns, each added to its bone's own in the body's space: collar bones, upper arms, thighs and, turned back, feet. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Stance")
	FRotator ShoulderLeft = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Stance")
	FRotator ShoulderRight = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Stance")
	FRotator ArmLeft = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Stance")
	FRotator ArmRight = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Stance")
	FRotator LegLeft = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Stance")
	FRotator LegRight = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Stance")
	FRotator FootLeft = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Stance")
	FRotator FootRight = FRotator::ZeroRotator;

	/** The bones the stance turns and the turn of each, in the order the blueprint turns them: a bone after the one it hangs on. */
	static TArray<TPair<FName, FName>> StanceBones();

	/**
	 * A woman's shoulder joints lie this much lower and farther back than the clip has them, in cm, and her upper arms hang this many
	 * degrees nearer her body, her lowered shoulders counted in. Ordered 2026-12-30 as 1.5 to 2.5 cm and 8 to 10 degrees; filmed at
	 * 2.0 cm and 9 degrees, and corrected from those pictures (the coordinator, 2026-12-31): "the arms are pressed to the body, so the
	 * gap at the waist is gone ... and the line from neck to shoulder drops too steeply": 1.2 cm, and 5 degrees.
	 */
	static constexpr float WomansShouldersDownCm = 1.2f;
	static constexpr float WomansShouldersBackCm = 0.6f;
	static constexpr float WomansArmsNearerDegrees = 5.0f;
	/** While she stands each of her feet stands this much nearer the other, in cm: the balls of her feet then stood 5.6 cm nearer each other. */
	static constexpr float WomansFeetNearerCm = 4.0f;
	/**
	 * How far a body's upper arms are turned away from it while it stands and goes (`Out`), and forward while a blow plays
	 * (`Forward`), in degrees: with both sliders at the middle, and what the weight's heavy end and the muscle's high end each add.
	 * READ OFF THE FILM'S TABLE OF 2026-12-31 AND NOT YET FILMED THEMSELVES. Out: the least turn at which a heavy body's forearms and
	 * hands read as its middle body's do (a heavy woman's as her middle body's at her 5 degrees nearer). Forward: the least turn
	 * at which Hammer_Down, Hammer_Round and Greatsword_Rise_Planted read at most 3 cm deeper in the body than the grey figure's
	 * (the heavy woman's upper arm in her chest stays about 3.7 cm deeper in the last of them). No woman with the muscle's slider
	 * high was filmed: hers is the man's.
	 */
	static constexpr float MansArmsOut[3] = {0.0f, 3.0f, 2.0f};
	static constexpr float WomansArmsOut[3] = {0.0f, 4.0f, 2.0f};
	static constexpr float MansArmsForward[3] = {3.0f, 4.0f, 2.0f};
	static constexpr float WomansArmsForward[3] = {0.0f, 9.0f, 2.0f};
	/** Slower than this, in cm a second, a body stands. */
	static constexpr float StandsUnderCmPerSecond = 10.0f;

	/** How far a figure's upper arms are turned away from its body while it stands and goes, and forward in a blow, by its sex and its sliders (-1 to 1). */
	static float ArmsOutFor(bool bWoman, float Weight, float Muscle);
	static float ArmsForwardFor(bool bWoman, float Weight, float Muscle);

	/** Whose stance this body takes, and with how much on it. */
	void StandsAs(bool bWoman, float Weight, float Muscle);

	/**
	 * The upper arms hang this much nearer than the clip has them (below nought: away from the body) and are turned this far forward
	 * in a blow, whatever sex and sliders say: for whoever looks for the turns a body needs.
	 */
	void ArmsTurned(float NearerDegrees, float ForwardInABlowDegrees);

	/** The names of the three, for whoever builds the blueprint's graph. */
	static const FName GripRightVariable;
	static const FName GripLeftVariable;
	static const FName BothHandsVariable;

	/** Over how long a hand closes, opens, is brought to the weapon and let go again, in seconds: a movement's own blend. */
	static constexpr float EaseSeconds = 0.15f;

	/**
	 * Whether the right hand holds a weapon, and whether the left holds one of its own: for a body whose hands nothing hangs in,
	 * a film's or a test's. A BODY THAT WAS NEVER TOLD LOOKS FOR ITSELF in every update (`SeeWhatTheHandsHold`): a hand holds when a
	 * static mesh hangs on its weapon socket (`UCataclysmWeaponMeshes::RightHandSocket`, `LeftHandSocket`), has a model and is not
	 * held empty by a throw (`FCataclysmEmptyHand`). So the player and the creatures that copy it need no call when a weapon is
	 * taken up, changed, thrown or put away, and a new instance knows it at once: the engine makes one with every change of the
	 * body's animation mode, which a death and coming back both are.
	 */
	void Holds(bool bRight, bool bLeft);

	/** A movement made for both hands on one weapon plays for this long from now: the left hand closes and is brought to it. 0 lets go. */
	void HoldWithBothHandsFor(float Seconds);

	/** What one of the three numbers is after `DeltaSeconds` when it is `Now` and is wanted at 1 (`bWanted`) or at 0. */
	static float Eased(float Now, bool bWanted, float DeltaSeconds);

protected:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

private:
	/** The stance's eight turns as they are now. */
	void LayTheStance();

	/** Reads off the body what hangs in its two hands, where something does. */
	void SeeWhatTheHandsHold();
	bool bRightHolds = false;
	bool bLeftHolds = false;
	/** Whether `Holds` was called: then nothing is read off the body. */
	bool bToldWhatItHolds = false;
	float BothForSeconds = 0.0f;

	bool bHerStance = false;
	/** Degrees: nearer with her stance and away from the body, both outside a blow; forward in one. */
	float HersNearer = 0.0f;
	float ArmsOut = 0.0f;
	float ArmsForward = 0.0f;
	/** 1 while no blow plays, 0 in one; and 1 while the body stands, 0 while it goes. */
	float NoBlow = 1.0f;
	float Stands = 1.0f;
	/** 1 on a living body, 0 on a dead one, which stands in no way and reaches for no weapon. */
	float Alive = 1.0f;

	/** Read from the body at rest, in its own space: towards its left, towards its front, each collar bone from its joint to the shoulder's, a leg's length. */
	FVector ToItsLeft = FVector::ZeroVector;
	FVector ToItsFront = FVector::ZeroVector;
	FVector Collar[2] = {FVector::ZeroVector, FVector::ZeroVector};
	float LegCm = 0.0f;
};
