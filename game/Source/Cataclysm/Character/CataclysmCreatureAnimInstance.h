// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"

#include "CataclysmCreatureAnimInstance.generated.h"

class UAnimSequence;
class UAnimSequenceBase;
class USkeletalMeshComponent;

/**
 * A creature's animation with no animation Blueprint: one clip looping (or played once and held) under a slot, and
 * one-shot clips played into that slot on top of it. Issue #2976.
 *
 * WHY. Creatures with no animation Blueprint played every clip with `USkeletalMeshComponent::PlayAnimation`, which
 * puts the mesh in single-node mode. The hit reactions of every Paragon pack, the Corrupted Sentinel's planted shots
 * and the Hellhound's idle are ADDITIVE clips: each stores a difference from a base pose. Single-node play of an
 * additive clip resets the mesh to its REFERENCE POSE and adds the clip to that (UE 5.8 AnimSingleNodeInstanceProxy.cpp
 * lines 331-350); the branch that would use a base pose exists only in an editor preview
 * (`bCanProcessAdditiveAnimations`, compiled out of non-editor builds). The engine warns on every such call that it
 * "will not function correctly in cooked builds".
 *
 * HOW THE PACKS INTEND THEM. Their own animation Blueprints are state machines of sequence players with Slot and
 * ApplyAdditive nodes, and name no hit reaction: gameplay plays the hit reaction into a slot over the locomotion pose.
 * The Brute does exactly that through ABP_Brute's DefaultSlot. This class does the same with no Blueprint asset: its
 * proxy evaluates the looping clip as the slot's source pose and hands it to the engine's own `SlotEvaluatePose`, which
 * adds an additive montage on top of the source and blends a full-pose one over it (AnimInstanceProxy.cpp about line
 * 1951). The slot is registered and its weight kept as `FAnimNode_Slot` does (AnimNode_Slot.cpp).
 *
 * USE THE STATIC FUNCTIONS, which every clip a creature plays goes through. They play on this instance when the mesh has
 * one, and otherwise in single-node mode, where an additive clip is REFUSED and logged rather than shown on the
 * reference pose. `tools/tests/test_creature_clips_go_through_one_helper.py` fails on a `->PlayAnimation(` anywhere else.
 */
UCLASS(Transient, NotBlueprintable)
class CATACLYSM_API UCataclysmCreatureAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** The slot one-shots play into: the engine's default, the name ABP_Brute's slot has too. */
	static const FName SlotName;

	/**
	 * Puts this instance on `Mesh`, replacing single-node mode. Nothing without a skeletal mesh asset, which is a
	 * creature without its art: the engine makes no anim instance for a mesh with no skeleton. Returns the instance,
	 * or null.
	 */
	static UCataclysmCreatureAnimInstance* UseOn(USkeletalMeshComponent* Mesh);

	/** This instance on `Mesh`, or null when the mesh plays in single-node mode or has no instance. */
	static UCataclysmCreatureAnimInstance* On(const USkeletalMeshComponent* Mesh);

	/**
	 * Plays `Clip` as the pose under the slot, from its start: looping, or once and then holding its last frame (a death
	 * clip). On a mesh without this instance, single-node `PlayAnimation`. FALSE, AND NOTHING PLAYED, for a null clip,
	 * a null mesh, and an ADDITIVE clip on either path: an additive clip has no pose of its own to stand on.
	 *
	 * `StartSeconds` INTO THE CLIP it begins, so that two bodies beside each other do not move together.
	 */
	static bool PlayLoop(USkeletalMeshComponent* Mesh, UAnimSequence* Clip, bool bLooping, float PlayRate = 1.0f, float StartSeconds = 0.0f);

	/**
	 * Plays `Clip` once into the slot, over the loop: an additive clip is added to it, a full-pose clip blended over
	 * it. On a mesh without this instance, single-node `PlayAnimation` (full-pose clips only; an additive one is
	 * refused). Returns how long it plays at `PlayRate`, or 0 when nothing was played.
	 *
	 * BEGUN `StartSeconds` INTO THE CLIP it still plays the whole of it: to its end, and then on from its beginning to where it
	 * was begun. For a clip whose end leads into its own beginning, as the Archer's shot does. In single-node mode it stops
	 * at the clip's end, and so it does without `bThenItsBeginning`.
	 */
	static float PlayOneShot(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Clip, float PlayRate = 1.0f,
							 float BlendInSeconds = DefaultBlendSeconds, float BlendOutSeconds = DefaultBlendSeconds,
							 float StartSeconds = 0.0f, bool bThenItsBeginning = true);

	/**
	 * From now on a weapon that hangs on `WeaponBone` stays in the hand, whatever plays. That bone hangs from the root and not from the
	 * hand: between two clips the hand goes round in an arc and the bone straight, and the palm left a scythe's shaft by up to 32 cm
	 * (worked out 2026-12-23; 1.1 cm this way). So a clip keeps there not where the weapon IS but HOW IT LIES IN THE HAND, as a movement
	 * away from the bone's place at rest, and it is put into the hand after all blending. IN A CLIP THAT DOES NOT MOVE THE BONE the
	 * weapon lies in the hand as at rest. THE SKELETON HAS TO TAKE THE PLACES of that bone and of those it hangs from out of a clip
	 * (`EBoneTranslationRetargetingMode::Animation`); the player's does. NOT FOR A CLIP OF THE PLAYER'S (`PM_Own_*`), which holds the place itself. Nothing on a mesh
	 * without this instance or without that bone.
	 */
	static void LetTheHandKeepItsWeapon(USkeletalMeshComponent* Mesh);

	/** The hand, and the bone a weapon hangs on. In the player's skeleton both have one place at rest. */
	static const FName HandBone;
	static const FName WeaponBone;

	/**
	 * Puts `Mesh` into the first moment of what it was just told to play. THE ENGINE WORKS A POSE OUT ONLY AT THE NEXT UPDATE, so a
	 * body made in this moment would be drawn once in the pose it was built in, arms spread, before its clip is seen.
	 */
	static void ShowTheFirstMoment(USkeletalMeshComponent* Mesh);

	/**
	 * Holds the one-shot in the slot `AtSeconds` into its clip, until another is played or `StopOneShots`: its pose stays
	 * and its time stands. Below nought, at the moment it has reached. For the Warlord's stone, which holds one pose of
	 * its clip and must never show what follows it, however long a frame took. On a mesh without this instance the
	 * single-node clip is stopped there. False when nothing plays.
	 */
	static bool HoldOneShots(USkeletalMeshComponent* Mesh, float AtSeconds = -1.0f);

	/** How far into its clip the newest one-shot in the slot is, in seconds; below nought when none plays. Read by tests. */
	static float OneShotPosition(const USkeletalMeshComponent* Mesh);

	/** Stops every one-shot in the slot, blending out over `BlendOutSeconds`; nothing on a mesh without this instance. */
	static void StopOneShots(USkeletalMeshComponent* Mesh, float BlendOutSeconds = DefaultBlendSeconds);

	/** Changes the loop's rate without restarting it; on a mesh without this instance, `SetPlayRate`. */
	static void SetLoopPlayRate(USkeletalMeshComponent* Mesh, float PlayRate);

	/** The loop's rate, or on a mesh without this instance the single-node rate; 0 with neither. */
	static float LoopPlayRate(const USkeletalMeshComponent* Mesh);

	/**
	 * The loop's time in seconds as of the last animation update, or on a mesh without this instance the single-node
	 * position; 0 with neither. Issue #2976 slice 2: tests that read `GetPosition` read this, which answers on both.
	 */
	static float LoopPosition(const USkeletalMeshComponent* Mesh);

	/**
	 * The rate of the one-shot playing in the slot, or 0 with none; on a mesh without this instance the single-node
	 * rate, which is the one-shot's while one plays. Issue #2976 slice 2.
	 */
	static float OneShotPlayRate(const USkeletalMeshComponent* Mesh);

	/**
	 * Lays `Clip` over everything the creature plays, looping, and brings it up within `BlendSeconds`: the loop and the
	 * one-shots run on under it. For the knee of a stunned enemy (`FCataclysmKneel`). False on a mesh without this instance.
	 */
	static bool HoldOver(USkeletalMeshComponent* Mesh, UAnimSequence* Clip, float BlendSeconds);

	/** Takes what `HoldOver` laid over it off again, within `BlendSeconds`. */
	static void LetGo(USkeletalMeshComponent* Mesh, float BlendSeconds);

	/**
	 * Lays over what plays, once, how `Clip` moves away from its own first moment: only on `FromBone` and what hangs from it, and
	 * only the turning of the bones. The loop runs on under it, so one that walks walks on. For a flinch. How long it lasts, or 0
	 * on a mesh without this instance.
	 *
	 * `FromItsFirstMoment`: how it moves away from the first moment of that clip instead, for a movement in parts -- it opens,
	 * is held open (`bLoops`, until it is told otherwise) and closes. For the Cursed Abomination's chest.
	 */
	static float JoltOver(USkeletalMeshComponent* Mesh, UAnimSequence* Clip, FName FromBone,
						  UAnimSequence* FromItsFirstMoment = nullptr, bool bLoops = false);

	/** Lets what `JoltOver` laid over it go, within `JoltStopsInSeconds`. */
	static void StopJolt(USkeletalMeshComponent* Mesh);
	static constexpr float JoltStopsInSeconds = 0.05f;

	/** Whether a one-shot plays, its blending out included. */
	static bool PlaysAOneShot(const USkeletalMeshComponent* Mesh);

	/** The clip laid over everything, or null when none is held; one that is only fading out is not held. */
	UAnimSequence* GetHeldClip() const { return bHeld ? HeldClip : nullptr; }

	/** How much of it is seen, from 0 to 1, as of the last animation update. */
	float GetHeldShare() const { return HeldShareNow; }

	/**
	 * How long a one-shot blends in and out over the loop. The Brute's figure (`AttackBlendInSeconds`), a judgement of
	 * the session that built it; single-node play had none and cut between clips.
	 */
	static constexpr float DefaultBlendSeconds = 0.15f;

	/**
	 * How long a new loop takes to come up out of the pose before it. Nought, a cut, for every creature but the Voidling in
	 * its own body, whose loops were made to be blended.
	 */
	float LoopBlendSeconds = 0.0f;

	/**
	 * Lets the rows of tentacle bones on its back stay behind when the creature turns, starts
	 * and stops, and swing past when it does no longer. Drawing only. See `FCataclysmTrailingBones`.
	 */
	bool bTentaclesTrail = false;

	/** Whether what it plays now is a gait in which it bends and leans into the curves it runs. Drawing only. See `FCataclysmCurveBend`. */
	bool bBendsIntoCurves = false;

	/** The clip under the slot, its rate, whether it loops, and its time as of the last animation update. */
	UAnimSequence* GetLoopClip() const { return LoopClip; }
	float GetLoopRate() const { return LoopRate; }
	bool IsLoopLooping() const { return bLoopLooping; }
	float GetLoopStartSeconds() const { return LoopStartSeconds; }
	float GetLoopTimeSeconds() const { return LoopTimeSeconds; }

	/** Counted for tests: additive clips refused by the single-node path since the process began. */
	static int32 AdditiveClipsRefused;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	friend struct FCataclysmCreatureAnimInstanceProxy;

	/** The clip under the slot. A property, so the clip is held while it plays. */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> LoopClip;

	float LoopRate = 1.0f;
	bool bLoopLooping = true;
	float LoopStartSeconds = 0.0f;
	bool bHandKeepsItsWeapon = false;

	/** Counts `PlayLoop` calls, so the proxy restarts the loop's time on each, the same clip included. */
	int32 LoopRequests = 0;

	/** The clip laid over everything. Kept after it is let go, because it still fades out. */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> HeldClip;

	bool bHeld = false;
	float HeldBlendSeconds = DefaultBlendSeconds;

	/** See `JoltOver`. The requests are counted as those of the loop are. */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> JoltClip;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> JoltFirstClip;
	bool bJoltLoops = false;

	FName JoltFromBone;
	int32 JoltRequests = 0;
	bool bJoltStops = false;

	/** Copied back from the proxy after each update, for tests and the log. */
	float HeldShareNow = 0.0f;
	float LoopTimeSeconds = 0.0f;

	/** The single-node path's refusal, in one place: logs once per clip name. */
	static bool RefuseAdditiveOnSingleNode(const USkeletalMeshComponent* Mesh, const UAnimSequenceBase* Clip);
};
