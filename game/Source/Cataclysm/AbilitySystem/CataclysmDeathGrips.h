// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmDeathSign.h"

class ACharacter;

/** What holds an enemy, and the rope or chain it is hauled in by. Both empty while their files are not here yet. */
struct FCataclysmDeathHold
{
	TWeakObjectPtr<ACataclysmModelLook> Holds;
	TWeakObjectPtr<ACataclysmModelLook> Tow;
	/** Where on `Holds` the rope is tied, from its middle. It does not turn. */
	FVector EndsOffIt = FVector::ZeroVector;
	/** The way the rope went when it was made. */
	FQuat Began = FQuat::Identity;
};

/**
 * WHAT DEATH'S FIST AND WHIP LAY ON A BODY AND PULL IT WITH: stalks, a hand's print, a lash of vertebrae, a bone hand, a collar, a noose and a hook
 * (`docs/Skill_Looks.md`, "Death"; approved by the owner on 2026-12-23). As `FCataclysmDeathBelow`: each function shows one, answers null while its files are not
 * here yet, and NOUGHT SECONDS STAYS until it is closed. WHAT IS ON AN ENEMY GOES WITH THE BODY AS IT IS SEEN (`FCataclysmBodySlide`), which arrives after the rules
 * have moved it.
 */
struct CATACLYSM_API FCataclysmDeathGrips
{
	/** Dead stalks round one of the user's fists. They turn with the hand. Null for a body without that hand. */
	static ACataclysmModelLook* StalksRoundTheFist(const AActor& User, const ACharacter& Body, bool bLeft);

	/** Stalks break out of an enemy's chest toward `From`. */
	static ACataclysmModelLook* StalksOutOf(const AActor& User, const AActor& Enemy, const FVector& From);

	/** The hemlock that was round the fists stands all round one enemy. */
	static ACataclysmModelLook* StalksRound(const AActor& User, const AActor& Enemy);
	static constexpr int32 StalksRoundIt = 5;

	/** The print of an open hand in an enemy's chest, on the side of `From`. NOT WIDER THAN THE CHEST. */
	static ACataclysmModelLook* PrintOn(const AActor& User, const AActor& Enemy, const FVector& From);

	/** A vial that turns over and over on what flies; or its broken neck. */
	static ACataclysmModelLook* VialOn(const AActor& User, USceneComponent& Flies, bool bBroken);

	/**
	 * A lash of vertebrae from `From` as far as `LongCm`, out already and then hauled back. It goes along with the hand when `Holds` says so.
	 *
	 * @param HalfDegrees  half the angle it sweeps, from the right to the left; below nought from the left; nought is a blow straight down
	 * @param bHooks       its ribs stand open as hooks
	 */
	static ACataclysmModelLook* Lash(const AActor& User, const FVector& From, const FVector& Toward, float LongCm, float HalfDegrees, bool bHooks, const FCataclysmModelHold& Holds = {});
	static constexpr float LashSeconds = 0.62f;

	/** A large bone hand shuts round an enemy from the side of `From`, a rope from its wrist to there. */
	static FCataclysmDeathHold HandGrips(const AActor& User, const AActor& Enemy, const FVector& From, float Seconds);

	/** The same hand, small and open, hangs from the user's own on a short rope. It swings with that. Null for a body without it. */
	static ACataclysmModelLook* HandHangsFrom(const AActor& User, const ACharacter& Body, bool bLeft);

	/** An iron collar shuts on an enemy's neck, its hinge toward `From` and a chain from there. */
	static FCataclysmDeathHold CollarOn(const AActor& User, const AActor& Enemy, const FVector& From, float Seconds);

	/** An open collar at the end of a chain which is as long as `TowIs` says. The collar stands at the look's own place, the chain runs back from it. */
	static ACataclysmModelLook* CollarFlies(const AActor& User, const FVector& At, const FVector& Goes, float LongestCm);

	/** So many open collars on chains, all round one place. They are told with `TowIs` how far out they are. */
	static ACataclysmModelLook* CollarsAllRound(const AActor& User, const FVector& Middle, int32 HowMany, float LongestCm);

	/** A chain between two places, or a rope. */
	static ACataclysmModelLook* TowBetween(const AActor& User, const FVector& From, const FVector& To, float Seconds, bool bRope);
	/** THE ROPE GOES FROM `From` TO WHAT HOLDS THE BODY, wherever both are seen now. Asked in every frame. */
	static void TowKeepsUp(const FCataclysmDeathHold& Hold, const FVector& From);
	static void TowIs(ACataclysmModelLook& Look, float LongCm, float ArchCm, float TremblesCm);

	/** A noose on the floor round a place draws shut from one width to another. */
	static ACataclysmModelLook* NooseShuts(const AActor& User, const FVector& Middle, float FromCm, float ToCm, float ShutsSeconds, float Seconds, float LateSeconds = 0.0f);
	/** Pieces of rope in one ring: `NOOSE_PIECES` in `tools/generate_death_signs.py`. */
	static constexpr int32 NoosePieces = 24;

	/** A bone hook as tall as the enemy falls over its far side and bites, its ring toward `From` and a rope from there. */
	static FCataclysmDeathHold GreatHookIn(const AActor& User, const AActor& Enemy, const FVector& From, float Seconds);

	/** The parameter that `TowIs` sets. */
	static const FName Tow;
};
