// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmAnimationAuthoring.generated.h"

class UAnimBlueprint;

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
	 * @return empty when it is done and the Blueprint compiled; otherwise what was missing, with nothing saved
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Authoring")
	static FString LetTheLegsWalkUnderTheSlot(UAnimBlueprint* Blueprint);

	/** The first bone a clip keeps moving while the body walks. */
	static const FName UpperBodyBone;

	/** Seconds between the two ways, when the player starts or stops walking during a clip. */
	static constexpr float BlendSeconds = 0.15f;
};
