// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmAnimationAuthoring.generated.h"

class UAnimBlueprint;
class UAnimSequence;
class UMirrorDataTable;
class USkeleton;

/**
 * Changing the graph of an animation Blueprint, which the editor's Python layer cannot do: it can read the nodes of a graph and
 * follow their pins (`tools/read_animation_graph.py`), and it can neither add a node nor connect one.
 */
UCLASS()
class UCataclysmAnimationAuthoring : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Let the legs walk on while a clip plays in the graph's one slot: standing, the clip moves the whole body; walking, only
	 * what is above the hips. 2026-12-22, the owner's rule that no foot glides while a skill is used.
	 *
	 * WHAT IT ADDS, between the slot and what followed it. The walk is kept under a name, and so is the slot's pose. A blend of
	 * the two by `ShouldMove`, over `BlendSeconds`, makes the legs and the hips; the slot's pose from `UpperBodyBone` upward is
	 * laid over that, with its rotations in mesh space, so a strike points where the clip points and not where the hips sway.
	 * With no clip playing the slot's pose is the walk itself, and nothing changes.
	 *
	 * WITH `Mirror`, A SECOND SLOT FOR THE LEFT HAND (2026-12-23), so that a clip made for the right hand needs no copy: the
	 * first slot's pose is mirrored, goes through the slot `LeftHandSlot`, and is mirrored again. Mirrored twice, the walk and
	 * a clip in the first slot are as they were; a clip in the second is mirrored once. Nothing is switched, so one clip
	 * can blend into the other.
	 *
	 * @return empty when it is done and the Blueprint compiled; otherwise what was missing, with nothing saved
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Authoring")
	static FString LetTheLegsWalkUnderTheSlot(UAnimBlueprint* Blueprint, UMirrorDataTable* Mirror);

	/**
	 * A new table at `PackagePath` that says which bone of `Skeleton` is the other side of which, by the engine's own rules for
	 * names. The factory of the editor asks for the skeleton in a window, which a script cannot answer. The caller saves it.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Authoring")
	static UMirrorDataTable* MakeMirrorTable(USkeleton* Skeleton, const FString& PackagePath);

	/**
	 * The game is given every picture of this clip. A clip a script writes is packed at the project's 30 pictures a second whatever it was made
	 * at, and only an import tells the engine otherwise, by a call the Python layer does not have. The caller saves the clip.
	 * @return whether it is packed at the rate it was made at now
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Authoring")
	static bool PackEveryPictureOf(UAnimSequence* Clip);

	/**
	 * Packs this clip as the game gets it and WAITS until that is done. Asked for the packed clip before, the engine hands out the one that was
	 * made and says nothing, so a script that compares the two finds no difference.
	 * @return whether the packed clip is there now
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Authoring")
	static bool WaitUntilItIsPacked(UAnimSequence* Clip);

	/** The name `ACataclysmPlayerCharacter::LeftHandSlotName` plays into. A test compares the two. */
	static const FName LeftHandSlot;

	/** The first bone a clip keeps moving while the body walks. */
	static const FName UpperBodyBone;

	/** Seconds between the two ways, when the player starts or stops walking during a clip. */
	static constexpr float BlendSeconds = 0.15f;
};
