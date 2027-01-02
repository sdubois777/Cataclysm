// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class ACataclysmGroundZone;
class ACataclysmModelLook;
class ACataclysmNexusSeal;
class ACataclysmProjectile;
class ACataclysmVoidNexusCharacter;
class UNiagaraComponent;

/** What the Void Nexus keeps of its looks from one frame to the next. */
struct FCataclysmVoidNexusLooksHeld
{
	/** The threads of its steady pull, from the player's feet to its mouth. */
	TWeakObjectPtr<ACataclysmModelLook> Threads;
	FQuat ThreadsShownAs = FQuat::Identity;

	/** The teeth under a wedge of floor an Erase peeled off, until that wedge ends. */
	struct FChewed
	{
		TWeakObjectPtr<ACataclysmGroundZone> Wedge;
		TWeakObjectPtr<ACataclysmModelLook> Teeth;
		TWeakObjectPtr<UNiagaraComponent> Slime;
	};
	TArray<FChewed> Chewed;

	/** What it has grown and keeps: the eyes of its first roar and the mouth across its back of its second. */
	TArray<TWeakObjectPtr<ACataclysmModelLook>> Grown;

	/** Which of its phases it has shown. It begins in the first. */
	int32 PhaseShown = 1;
};

/**
 * THE LOOKS OF THE VOID NEXUS'S FIGHT, one for each line of "The Void Nexus" in `docs/Enemy_Looks.md`.
 *
 * Each is drawn from the Void's own forms (`FCataclysmVoidForms`: threads, mouths, eyes, an arm, a tear) and from effects of its own
 * (`NS_VoidNexus_*`, made by `tools/generate_enemy_effects.py`; their rows are in `CataclysmEnemyVisualsVoid.cpp`). NONE OF THEM CHANGES A
 * RULE OR A NUMBER OF THE FIGHT, and each is drawn with the bought golem too, from the places of its capsule.
 *
 * NOTHING IT LEAVES BEHIND STANDS HIGHER THAN THE KNEE (the project owner on every enemy strike), so the lips of every mouth in the floor are
 * `LipsCm` high, and what is as tall as the player, Devour's teeth, is gone within a second.
 */
struct CATACLYSM_API FCataclysmVoidNexusLooks
{
	static constexpr const TCHAR* Owner = TEXT("Void_Nexus");

	// THE ROWS ITS EFFECTS STAND UNDER. `BlackShot` is the attack's own name, so its ball and its burst are drawn as every shot's are.
	static constexpr const TCHAR* Snap = TEXT("Snap");
	static constexpr const TCHAR* SmashWedge = TEXT("Smash_Wedge");
	static constexpr const TCHAR* SmashRound = TEXT("Smash_Round");
	static constexpr const TCHAR* BlackShot = TEXT("Black Shot");
	static constexpr const TCHAR* Peels = TEXT("Peels");
	static constexpr const TCHAR* Flows = TEXT("Flows");
	static constexpr const TCHAR* Sinks = TEXT("Sinks");
	static constexpr const TCHAR* Roars = TEXT("Roars");
	static constexpr const TCHAR* Dies = TEXT("Dies");

	/** What lies in a peeled wedge while its teeth chew; it is begun and let go by hand. */
	static const TCHAR* const Chews;

	/** Every file its looks are drawn with, for `FCataclysmReadyAssets`. */
	static TArray<FString> Files();

	using FBoss = ACataclysmVoidNexusCharacter;
	using FHeld = FCataclysmVoidNexusLooksHeld;

	/** The middle of its mouth and the top of its back, wherever a movement has them. */
	static FVector MouthAt(const FBoss& Boss);
	static FVector BackAt(const FBoss& Boss);

	/** THE STEADY PULL: thin threads from the player's feet to its mouth, which snap on a lit seal. Asked every frame. */
	static void StepThePull(FBoss& Boss, FHeld& Held, const AActor* Pulled, bool bOnALitSeal);
	static constexpr float ThreadCm = 4.0f;
	static constexpr float ThreadsSnapSeconds = 0.25f;

	/** SMASH: the floor breaks in a wedge and slime flies to the edge of the marking. Every third: a ring of small mouths bites once. */
	static void Smash(FBoss& Boss, const FVector& Middle, const FVector& Way, bool bAllRound);
	static constexpr int32 SmallMouths = 9;

	/** BLACK SHOT: the black ball has an eye in it, which looks down its lane. */
	static void HangOnTheShot(FBoss& Boss, ACataclysmProjectile& Shot, const FVector& Way);

	/** ERASE, AS IT IS MARKED: an eye on its back turns to the place. */
	static void TurnAnEye(FBoss& Boss, const FVector& To, float Seconds);

	/** ERASE, AS IT LANDS: the floor of the wedge peels off like skin, and rows of teeth chew under it until the wedge ends. */
	static void Peel(FBoss& Boss, FHeld& Held, ACataclysmGroundZone& Wedge, const FVector& Middle, const FVector& Facing, float ReachCm,
					 float AngleDegrees, float Seconds);

	/** The teeth of a wedge that has ended shut and go. Asked every frame. */
	static void StepTheChewing(FHeld& Held);

	/** DEVOUR, THE DRAG: threads take everything on the floor; dust, slime and stones flow to the middle. */
	static void Drag(FBoss& Boss, TConstArrayView<AActor*> Taken, float Seconds);

	/** DEVOUR, THE HIT: teeth as tall as the player come up through the whole floor and close, but for the lit seals; then everything sinks. */
	static void CloseTheTeeth(FBoss& Boss, const FVector& Middle, float ReachCm, TConstArrayView<ACataclysmNexusSeal*> Lit);
	static constexpr float TeethCm = 180.0f;

	/** One of the mouths that hit is drawn with: where it lies, how wide it is and how much later than the hit it comes. */
	struct FTeeth
	{
		FVector At;
		float WideCm;
		float LateSeconds;
	};

	/**
	 * Where those mouths lie: three uneven rounds from its body to the wall, none as wide as the next. ONE THAT WOULD REACH ONTO A LIT SEAL IS LEFT OUT,
	 * so a lit seal is seen to be the place that stays clear.
	 */
	static TArray<FTeeth> TeethOver(const FVector& Middle, float ReachCm, TConstArrayView<FVector> LitSeals);
	static constexpr float TeethSeconds = 0.85f;

	/** A ROAR: a dark ring of air goes out. From its second phase on it has new eyes all over it, from its third a second mouth across its back. */
	static void Roar(FBoss& Boss, FHeld& Held, int32 Phase);

	/** ITS VOIDLINGS: an arm lifts each one out of a dark seal and sets it down. */
	static void LiftAVoidling(FBoss& Boss, const FVector& OutOf, const AActor& One, float Seconds);

	/** ITS DEATH: what it had grown closes, the floor's dust is drawn into its mouth, and a tear is left where it stood. */
	static void Die(FBoss& Boss, FHeld& Held, float BodyGoneAfterSeconds);

	/** Everything it holds ends: it is gone. */
	static void EndAll(FHeld& Held);

	/** How high the lips of a mouth in the floor stand: under the knee. */
	static constexpr float LipsCm = 38.0f;
};
