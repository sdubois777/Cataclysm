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
	/** Where something driven in from `Out` sits in an enemy's trunk, and the bone it goes along with. */
	static FCataclysmModelHold OnTheSkin(const AActor& Enemy, const FVector& Out, FVector& At);

	/** Dead stalks round one of the user's fists. They turn with the hand. Null for a body without that hand. */
	static ACataclysmModelLook* StalksRoundTheFist(const AActor& User, const ACharacter& Body, bool bLeft);

	/** Stalks break out of an enemy's chest toward `From`. */
	static ACataclysmModelLook* StalksOutOf(const AActor& User, const AActor& Enemy, const FVector& From);

	/** The hemlock that was round the fists stands all round one enemy. */
	static ACataclysmModelLook* StalksRound(const AActor& User, const AActor& Enemy);
	static constexpr int32 StalksRoundIt = 5;

	/** BONE SPLINTERS fly out of a burst at `At` as far as `RadiusCm`, the farthest of them just so far, and lie there. */
	static ACataclysmModelLook* SplintersFrom(const AActor& User, const FVector& At, float RadiusCm);
	static constexpr int32 Splinters = 16;

	/** A blade of dust to each side of one who runs along `Goes`, `ReachCm` to each. It stays with its place until it is closed: `MoveTo` takes it along. */
	static ACataclysmModelLook* WingsOf(const AActor& User, const FVector& At, const FVector& Goes, float ReachCm);

	/** A rag of rot flies from one place to another within `Seconds` and hangs there for a moment. */
	static ACataclysmModelLook* RagFlies(const AActor& User, const FVector& From, const FVector& To, float LargeCm, float Seconds);

	/** Nightshade runs out over the floor from a place, as far as `RadiusCm`. */
	static ACataclysmModelLook* Spill(const AActor& User, const FVector& At, float RadiusCm, float Seconds);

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
	static ACataclysmModelLook* Lash(const AActor& User, const FVector& From, const FVector& Toward, float LongCm, float HalfDegrees, bool bHooks, const FCataclysmModelHold& Holds = {}, float Seconds = LashSeconds);
	static constexpr float LashSeconds = 0.62f;
	/** How much of its length it still has so long after it was shown: it is hauled back from the first (`LASHES` in `tools/generate_death_signs.py`). */
	static float LashIsOut(float AfterSeconds);

	/** A large bone hand shuts round an enemy from the side of `From`, a rope from its wrist to there. */
	static FCataclysmDeathHold HandGrips(const AActor& User, const AActor& Enemy, const FVector& From, float Seconds);

	/** The same hand, small and open, hangs from the user's own on a short rope. It swings with that. Null for a body without it. */
	static ACataclysmModelLook* HandHangsFrom(const AActor& User, const ACharacter& Body, bool bLeft);

	/** An iron collar shuts on an enemy's neck, its hinge toward `From` and a chain from there. */
	static FCataclysmDeathHold CollarOn(const AActor& User, const AActor& Enemy, const FVector& From, float Seconds);
	/** The same without a chain, after so long. */
	static ACataclysmModelLook* CollarAlone(const AActor& User, const AActor& Enemy, const FVector& From, float LateSeconds, float Seconds);

	/** An open collar at the end of a chain which is as long as `TowIs` says. The collar stands at the look's own place, the chain runs back from it. */
	static ACataclysmModelLook* CollarFlies(const AActor& User, const FVector& At, const FVector& Goes, float LongestCm);

	/** So long that chain takes to go once round. Every enemy the swing landed on is seen to stand until then. */
	static constexpr float SwingsRoundSeconds = 0.30f;
	/** ONE chain from `Middle` along `Goes` with so many open collars along its length, the last at its end. It is told with `TowIs` how long it is. */
	static ACataclysmModelLook* CollarsOnOneChain(const AActor& User, const FVector& Middle, const FVector& Goes, int32 HowMany, float LongestCm);

	/** A chain between two places, or a rope. */
	static ACataclysmModelLook* TowBetween(const AActor& User, const FVector& From, const FVector& To, float Seconds, bool bRope);
	/** THE ROPE GOES FROM `From` TO WHAT HOLDS THE BODY, wherever both are seen now, and ends as soon as that is gone or ending. Asked in every frame. */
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
