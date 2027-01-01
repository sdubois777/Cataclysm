// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmModelLook.h"

class ACharacter;
class UMaterialInstanceDynamic;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/** THOSE OF DEATH'S TWELVE SIGNS THAT ARE MODELS, each with one meaning (`docs/Skill_Looks.md`, "Twelve signs"; approved by the owner on
 *  2026-12-23). */
enum class ECataclysmDeathSign : uint8
{
	/** Cracked old bones out of the floor, joint after joint: it pierces along the ground. */
	Bones,
	/** Black burial cloth that drops empty, or rises over a body and is thrown off: Death takes you elsewhere. */
	Cloth,
	/** The pale knife, long as an arm. */
	Knife,
	/** An enemy's shadow that turns on the floor like the hand of a clock, stops and cuts. */
	Hour,
	/** A bony arm that breaks out of a trap or a gadget, strikes once and falls apart. `FCataclysmDeathSigns::ArmOutOf` puts the weapon in its fist. */
	Arm,
	// THE REST ARE PLACED BY `FCataclysmDeathGraves`, because each is many pieces or hangs on a body.
	/** Large old bones on a string round an enemy's neck. */
	String,
	/** Dead grass that the axe mows. Three tufts. */
	Grass,
	/** A rusted chain out of a grave; and a grey rope and a bone hook, which move as it does. */
	Chain,
	/** What sticks out of a grave's walls: three coffins and two lids. */
	Coffin,
	/** The rusted bell round a husk's neck. */
	Bell,
	/** Torn black earth on the floor, or earth frozen black. */
	Earth,
	/** A torn grey banner. */
	Banner,
	/** A starved pale face with torn linen behind it: it flies by itself and seeks an enemy. Long as it is asked for, linen and all. */
	Soul,
	// THE GREATSWORD'S AND THE WAND'S, placed by `FCataclysmDeathStones`.
	/** A cracked iron bell, tall as a man, that swings through a blow behind the blade. */
	Toll,
	/** Leaning gravestones, three kinds. */
	Stone,
	/** A grave slab that closes over its user. */
	Slab,
	/** The same slab in ten pieces: it cracks under a weight, or bursts open from below. */
	SlabBroken,
	/** One ridge of black earth full of old bones that rolls outward on every side. */
	Ridge,
	/** The starved face with its jaw hanging open: two black holes and a mouth. It screams, or it bites. */
	Shade,
	// THE STAFF'S AND THE SWORD'S, placed by `FCataclysmDeathBelow`.
	/** A dry grey arm of the dead that shoots up out of the floor and gropes. */
	DeadArm,
	/** The same arm with its hand closed round a leg. */
	DeadHand,
	/** Torn black burial cloth in the shape of a wearer, and nobody in it. */
	Wraith,
	/** A row of black icicles, frozen blood, along a blade. */
	Icicles,
	/** Half a skull that comes up out of a device as a gravestone does. */
	Skull,
	// THE FIST'S AND THE WHIP'S, placed by `FCataclysmDeathGrips`.
	/** Dead stalks of hemlock round a fist; and the same as they break out of a body. */
	Stalks,
	/** The print of an open hand sunk into a chest. */
	Print,
	/** A small vial; and its broken neck. */
	Vial,
	/** A dry spine that is a whip's lash; and the same with its ribs open as hooks. */
	Lash,
	/** A large bone hand that shuts round a body, a rope behind it. */
	Grasp,
	/** A rusted iron collar in two halves. */
	Collar,
	/** A chain, or a rope, as long as the game says while it is seen. */
	Tow,
	/** A noose that lies on the floor and draws shut. */
	Noose,
	/** A bone hook as tall as a man. */
	GreatHook,
	/** Solid bone splinters that fly out of a burst and lie there. Four kinds. */
	Splinter,
	/** A curved blade of grey dust off a runner's hip, swept back like a wing. */
	Wing,
	/** Grey rot that is torn off one body and slaps onto another. */
	Rag,
	/** Juice of nightshade in ragged tongues on the floor. It dries black. */
	Spill,
	// THE SPEAR'S AND THE CROSSBOW'S, placed by `FCataclysmDeathFar`.
	/** A spearhead on old vertebrae, which push it forward one after another. */
	Reach,
	/** A curved blade of old bone, longer than a man. */
	Reaper,
	/** A long iron nail that stays in a body; two broken coffin boards it pins; and the black iron bolt of the crossbow. */
	Nail,
	/** A burnt down pale grave candle. Three, of different heights. */
	Candle,
	/** Dirty frost on the floor in crooked streaks: from a point outward, or one jagged seam. */
	Frost,
	/** A horse of old bones that gallops. */
	Steed,
	/** A black, ragged carrion crow. NOT SHOWN BY `Show`: it flies, and `FCataclysmDeathFlock` carries it. */
	Crow,
	/** Bone that snaps up out of the floor and stands: three splinters and a rib. */
	Shard,
	Count
};

/** One line that Grave Shroud's linen is wound round: what the material calls its two ends, and where they lie on the model as it was made. */
struct FCataclysmShroudLine
{
	const TCHAR* From = TEXT("");
	const TCHAR* To = TEXT("");
	FVector Begins = FVector::ZeroVector;
	FVector Ends = FVector::ZeroVector;
};

/** One sign at one place. Everything it can be told, so that a skill, an enchantment, a trap and a gadget all ask in the same way. */
struct FCataclysmDeathSignAsk
{
	ECataclysmDeathSign Sign = ECataclysmDeathSign::Bones;

	/** Where bones leave the floor; the middle of a cloth, a knife or the enemy a shadow turns under. */
	FVector At = FVector::ZeroVector;

	/** A PLACE and not a direction: where bones run to, what a cloth's wearer faces, a knife's point, what a shadow stops toward. */
	FVector Toward = FVector::ZeroVector;

	/** How long a knife or a shadow is, and HOW FAR A CLOTH'S HEM REACHES from its middle. Bones take the way between their two places. */
	float LengthCm = 60.0f;

	/** How thick a bone is at its joints, how wide a shadow is, and how tall the body is that a cloth lies on. */
	float SizeCm = 13.0f;

	/** How high the point of the last bone stands over the floor. */
	float HighCm = 90.0f;

	/** For a cloth: it rises over a body and is thrown off to that one's left. Else it drops empty. */
	bool bRises = false;

	/** For a shadow: how long it turns before it cuts. Nought cuts at once. */
	float TurnsSeconds = 0.0f;

	/** From its first moment to its last. NOUGHT STAYS UNTIL `Close`. */
	float Seconds = 0.0f;

	/** How much later it comes, so that many do not come at once. */
	float LateSeconds = 0.0f;

	/** From 0 to 1: how much of it is dissolved in fine dots, where it stands before a warning or an enemy. */
	float SeeThrough = 0.0f;
};

/**
 * DEATH'S SIGNS: which files each has, and where and which way round it stands. What a sign of models can do while it lives, and when it
 * ends, is `ACataclysmModelLook`'s. RIME, GREY ROT AND DRY ASH are no models but a second material on the enemy's own body, put on
 * through `UCataclysmBodyLayers`; one material holds all three, because a body shows only one. Made by `tools/generate_death_signs.py`.
 */
struct CATACLYSM_API FCataclysmDeathSigns
{
	/**
	 * THE ONE FUNCTION THAT SHOWS THE MODELS. Null, and nothing drawn, when none of their files is here yet; a sign that is not there is left
	 * out and the others are drawn.
	 *
	 * @param User   whose skill it is, or the trap or gadget that casts it
	 * @param Holds  what they move with; without it they stay where they are
	 */
	static ACataclysmModelLook* Show(const AActor& User, TConstArrayView<FCataclysmDeathSignAsk> Asks, const FCataclysmModelHold& Holds = {});

	/**
	 * The arm out of a trap or a gadget, whose blow has landed: it is out already. With a rusted copy of `Weapon` in its fist when that is given,
	 * as large as the user holds it.
	 */
	static ACataclysmModelLook* ArmOutOf(const AActor& User, const FVector& At, const FVector& Toward, const UStaticMeshComponent* Weapon);

	/**
	 * A pale hand beside the user's, seen from `From`, which stabs the enemy once with a pale copy of `Weapon`, up under the ribs, and is gone. ASKED
	 * FOR AS THE BLOW LANDS, so its blade arrives 0.1 seconds after it.
	 */
	static ACataclysmModelLook* PaleHandAt(const AActor& User, const ACharacter& Enemy, const FVector& From, const UStaticMeshComponent* Weapon);

	/** Two bony hands out of the floor, one at each ankle, the arms along `Lies`. They hold until they are closed, and go with the enemy. */
	static ACataclysmModelLook* HandsAtTheAnkles(const AActor& User, const ACharacter& Enemy, const FVector& Lies);

	/**
	 * The enemy's soul hangs half out of its body, drawn away along `Away`: its own model once more, pale, moving with it. Null for a body without
	 * a model, or while the material is not here yet. `PutTheSoulBack` lets it snap back in and removes it.
	 */
	static USkeletalMeshComponent* SoulOutOf(ACharacter& Enemy, const FVector& Away);
	static void PutTheSoulBack(USkeletalMeshComponent& Soul);

	/** The edge of what the body holds is pale for so many seconds, in both hands. */
	static void PaleEdge(const ACharacter& Body, float Seconds);
	static void EndPaleEdge(const ACharacter& Body);

	/** What this body holds is dull black until `EndDull`. False when it holds nothing, or is dull already. ONE THAT IS JUST LOSING IT keeps it. */
	static bool Dull(const ACharacter& Body);
	static void EndDull(const ACharacter& Body);

	/** How far up rime climbs, as a share of the body's height: the ankles for a slow by less than 30%, the knees by less than 50%, else
	 *  the hips. Nought for none. */
	static float RimeFor(float SlowPercent);

	/**
	 * Rime climbs the legs to this share of the body's height, from where it already is, and cracks off at its end. Nought seconds stays
	 * until `EndRime`. Asked again it takes the new height and the new time.
	 */
	static void Rime(USkeletalMeshComponent& Body, float Share, float Seconds);
	static void EndRime(USkeletalMeshComponent& Body);

	/** Grey rot creeps out from a wound at this place in the world, this far, and falls to dust at its end. A newer wound takes its place. */
	static void Rot(USkeletalMeshComponent& Body, const FVector& WoundAt, float ReachesCm, float Seconds);
	static void EndRot(USkeletalMeshComponent& Body);

	/**
	 * THIS ENEMY DEALS LESS DAMAGE: dry ash climbs its body from the feet to the head and goes the same way back, the head first. Nought seconds stays
	 * until `EndAsh`. Asked again it goes on and takes the new time; while it goes it climbs again from where it stands.
	 * @return false, and nothing lies there, for what has no body with a skeleton or while the material is not here yet
	 */
	static bool Ash(USkeletalMeshComponent& Body, float Seconds);
	static void EndAsh(USkeletalMeshComponent& Body);

	/**
	 * GRAVE SHROUD: torn grey linen winds round this body from the hips to the shoulders and lies ON it, on skin and gear alike; `EndShroud` lets it fall, the
	 * shoulders first. No strip of it is a model, so nothing stands off (until 2027-01-01 it was stiff strips hung on the bones).
	 * @return false for what has no body with a skeleton, or while the material is not here yet
	 */
	static bool Shroud(USkeletalMeshComponent& Body);
	static void EndShroud(USkeletalMeshComponent& Body);

	/** The five lines the linen is wound round, on the model as it was made: the trunk, both upper arms and both thighs. One the body has not is of no length. */
	static TArray<FCataclysmShroudLine> ShroudLines(const USkeletalMesh& Model);

	/** Under which name all three lie on a body (`UCataclysmBodyLayers`). */
	static const FName OnTheBody;
	/** The material of all three. */
	static const TCHAR* const BodyMaterial;
	/** The linen of Grave Shroud, and under which name it lies there. A LAYER OF ITS OWN: of two on one body only the one put on last is seen. */
	static const TCHAR* const ShroudMaterial;
	static const FName WoundRound;
	static const TCHAR* const SoulMaterial;
	static const TCHAR* const EdgeMaterial;
	static const TCHAR* const DullMaterial;
	/** Pale bone on a spear that flies, on the weapon's own model. */
	static const TCHAR* const FlownMaterial;
	/** A banner's pole and bar, on the game's own spear. */
	static const TCHAR* const PoleMaterial;
	/** The floor without colour, a decal. */
	static const TCHAR* const PallMaterial;
	/** Of the copy of a weapon in the bony arm's fist. */
	static const TCHAR* const CopyMaterial;
	/** Under which name the pale edge lies on a weapon. */
	static const FName OnTheEdge;
	static const FName Dulled;

	/** The files these signs are drawn with, for `FCataclysmReadyAssets`. Rime, rot and ash need `BodyMaterial`. */
	static TArray<FString> FilesOf(TConstArrayView<ECataclysmDeathSign> Signs);

	/** The model of a sign, or null for none. Of one that has several, the first is nought and any other number is one of them. */
	static const TCHAR* ModelOf(ECataclysmDeathSign Sign, int32 Which = 0);
	static const TCHAR* MaterialOf(ECataclysmDeathSign Sign);

	/** How long rime and ash take to climb, and how long each of the three takes to go. The material holds the same numbers. */
	static constexpr float RimeClimbsSeconds = 0.35f;
	static constexpr float RimeGoesSeconds = 0.45f;
	static constexpr float RotGoesSeconds = 0.5f;
	static constexpr float AshClimbsSeconds = 0.4f;
	/** AN AURA WEAKENS WHOLE GROUPS, and one that stands in it without its ash would say that it is not weakened. So more at once than the twelve of other
	 *  signs (`ACataclysmModelLook::MostEnemies`). */
	static constexpr int32 MostAshen = 40;
	static constexpr float AshGoesSeconds = 0.4f;
	/** How long the linen takes to wind up, and to fall. The material holds the same numbers. */
	static constexpr float ShroudWindsSeconds = 0.5f;
	static constexpr float ShroudDropsSeconds = 0.4f;
	static constexpr float SoulGoesSeconds = 0.16f;
	static constexpr float EdgeGoesSeconds = 0.3f;
	/** When the bony arm has struck, counted from its first moment. */
	static constexpr float ArmStruckAfterSeconds = 0.21f;
};
