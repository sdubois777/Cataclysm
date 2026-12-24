// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CataclysmHeldMovements.generated.h"

class ACataclysmCharacterBase;
class UAnimSequence;

/**
 * What a creature shows while it is held. STUNNED: it goes down once and stays there. KNOCKED DOWN: it falls once, lies, and
 * gets up as that ends, so that it stands when the rule lets it act again; held for less time than both take, it does both
 * faster. For creatures whose movements were made with these five.
 */
USTRUCT()
struct FCataclysmHeldMovements
{
	GENERATED_BODY()

	/** Going down, once, and staying down. */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Stun;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Stunned;

	/** Falling, once; lying; getting up, once. */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Fall;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Down;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> GetUp;

	/**
	 * Plays the first once, faster when it is longer than `WithinSeconds`, which is nought for no limit, and lets the second lie
	 * ready under it as the loop, so that nothing else is seen as the first ends.
	 */
	using FBegins = TFunctionRef<void(UAnimSequence* Once, UAnimSequence* Loop, float WithinSeconds)>;

	/**
	 * Asked every frame by the creature itself. `StandsWith` is the loop it gets up into, `bOnceStillPlays` whether the last thing
	 * begun here has not ended.
	 *
	 * @return whether it is held; then nothing else says what loops
	 */
	bool Show(const ACataclysmCharacterBase& Creature, UAnimSequence* StandsWith, bool bOnceStillPlays, FBegins Begins);

	/** Whether the last call showed it held. */
	bool IsShown() const { return Now != EHeld::Not; }

private:
	enum class EHeld : uint8
	{
		Not,
		Stunned,
		Down,
		GetsUp,
	};
	EHeld Now = EHeld::Not;
	/** For how long it was still knocked down at the last call. More of it now: it was knocked down again. */
	float WasLeft = 0.0f;
};
