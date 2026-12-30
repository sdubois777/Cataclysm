// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmDeathSign.h"

class ACharacter;
class ACataclysmDeathShown;

/** What a starved face does while it is seen. Its material reads the same numbers. */
enum class ECataclysmShadeDoes : uint8
{
	/** Hangs where it is, its linen down. */
	Floats = 0,
	/** Its linen behind it, its mouth open. */
	Flies = 1,
	/** Bites, over and over. */
	Bites = 2
};

/**
 * WHAT DEATH'S GREATSWORD AND WAND BRING OUT OF THE GROUND: a bell, gravestones, a grave slab, a ridge of black earth, starved faces and one open grave
 * (`docs/Skill_Looks.md`, "Death"; approved by the owner on 2026-12-23). As `FCataclysmDeathGraves`: each function shows one, answers null while its files are
 * not here yet, and NOUGHT SECONDS STAYS until it is closed.
 */
struct CATACLYSM_API FCataclysmDeathStones
{
	/**
	 * Gravebell's bell, tall as a man, whose mouth reaches as far as the blow does. It hangs at the right of whoever stands at `At` and sways back until
	 * `Toll` is called for it, and then swings through the arc before them, from the right to the left.
	 */
	static ACataclysmModelLook* BellBeside(const AActor& User, const FVector& At, const FVector& Toward, float ReachCm, float Seconds);
	/** The blow falls now. */
	static void Toll(ACataclysmModelLook& Bell);
	/** How long the bell is on its way. Its material and its rust hold the same number. */
	static constexpr float TollsInSeconds = 0.2f;

	/** One leaning gravestone that comes up out of the floor and looks toward `Middle`. `Which` from 0 to 2. IT STOPS NOBODY. */
	static ACataclysmModelLook* StoneAt(const AActor& User, const FVector& At, const FVector& Middle, float SizePercent, int32 Which, float Seconds);
	/** Half a skull that comes up out of a trap or a gadget and looks toward `Toward`. */
	static ACataclysmModelLook* SkullOn(const AActor& User, const FVector& At, const FVector& Toward, float Seconds);

	/** A grave slab as long as this closes over a place and trembles, the more the nearer it is to `BreaksAfterSeconds`. Gone at once when it is closed. */
	static ACataclysmModelLook* SlabOver(const AActor& User, const FVector& At, const FVector& Toward, float LongCm, float BreaksAfterSeconds);
	/** The same slab in ten pieces: cracked under a weight, or burst open from below. */
	static ACataclysmModelLook* SlabBreaks(const AActor& User, const FVector& At, const FVector& Toward, float LongCm, bool bFromBelow, float Seconds);

	/** One ridge of black earth full of old bones that rolls outward on every side, `ReachCm` far in `OverSeconds`, and sinks. */
	static ACataclysmModelLook* RidgeRolls(const AActor& User, const FVector& At, float ReachCm, float HighCm, float OverSeconds);
	/** Two models, drawn this many times in all: one in `RidgeSkullEach` has a skull in it, and some of each lie the other way round, so that the ring repeats nowhere. */
	static constexpr int32 RidgePieces = 24;
	static constexpr int32 RidgeSkullEach = 6;
	/** Which model of `ECataclysmDeathSign::Ridge` this piece of the ring is: 0, or 1 for the one with the skull. */
	static int32 RidgeModelOf(int32 Piece);
	static bool RidgeLiesTurned(int32 Piece);

	/** A starved face that looks toward `Toward`, this long with its linen. `HalfTorn`: 1 or 2 for the half that is missing and grows whole again, and -1 for a restless
	 *  spirit, whose linen is short and dark so that the pale face is what is seen. */
	static ACataclysmModelLook* Face(const AActor& User, const FVector& At, const FVector& Toward, float LongCm, ECataclysmShadeDoes Does, float Seconds,
									 const FCataclysmModelHold& Holds = {}, int32 HalfTorn = 0);

	/**
	 * Grave Return's grave: one body long, with depth, and the player's pale shade in it on its back, arms crossed. Both stay until `Shown` ends, which holds
	 * them; then the shade is gone at once and the grave closes.
	 */
	static void GraveOf(const AActor& Marks, const ACharacter* Whose, const FVector& At, float FacingDegrees, ACataclysmDeathShown& Shown);

	/** The user's own body, empty, on its back on the floor with its arms crossed. Its middle at `At`, its head where it looked. For as long as `Shown` lasts. */
	static void EmptyBodyOf(const ACharacter& Whose, const FVector& At, float FacingDegrees, ACataclysmDeathShown& Shown);

	/** The parameter of the bell's material that `Toll` sets. */
	static const FName Tolls;
};
