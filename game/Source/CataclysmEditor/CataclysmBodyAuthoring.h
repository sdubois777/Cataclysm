// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "CataclysmBodyAuthoring.generated.h"

class UAnimSequence;
class USkeletalMesh;

/**
 * What `tools/generate_player_bodies.py` and `tools/generate_slider_bodies.py` cannot do from the editor's Python: since Unreal 5.7 a skeletal mesh's levels keep their
 * settings where no property of the mesh reaches them, a mesh's own rest pose is not offered to Python at all, and the engine's copy of
 * packages to named places is offered to C++ only.
 */
UCLASS()
class UCataclysmBodyAuthoring : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Sets from which share of the screen's width on each level of `Mesh` is drawn, the nearest first.
	 *
	 * @return false, and nothing changed, when the mesh is null or has another number of levels than `Sizes` has
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Authoring")
	static bool SetScreenSizes(USkeletalMesh* Mesh, const TArray<float>& Sizes);

	/**
	 * `Mesh`'s own rest pose against `Like`'s, bone by bone (`CataclysmPlayerBodies::RestPoseAgainst`).
	 *
	 * @param OutFarthestCm  the joint that lies farthest from the other's, fingers left out
	 * @param OutFingersCm   the finger joint that does
	 * @param OutMissing     bones of `Mesh` that `Like` does not have
	 * @return what was found, as a sentence that names the bones; empty when one of the two is null
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Authoring")
	static FString RestPoseAgainst(const USkeletalMesh* Mesh, const USkeletalMesh* Like, float& OutFarthestCm, float& OutFingersCm, int32& OutMissing);

	/**
	 * How many points of each level of `Mesh` its morph target `MorphTarget` moves, the nearest level first: a level that answers 0
	 * is drawn without it, and the body jumps to its middle where the game changes to that level. Empty when the mesh is null or has
	 * no morph target of that name.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Authoring")
	static TArray<int32> MorphTargetPoints(const USkeletalMesh* Mesh, FName MorphTarget);

	/**
	 * A CLIP OF ONE PICTURE IN WHICH BOTH HANDS OF `Mesh` ARE CLOSED ROUND A SHAFT of `ShaftRadiusCm`, made at `PackagePath`. The shaft
	 * lies where a weapon's does: through the hand's grip socket, along the socket's Z (`UCataclysmWeaponMeshes::GripFor` lays a
	 * weapon's long side there for 55 of the 70 rows).
	 *
	 * WORKED OUT ON THE MESH'S OWN SKIN, and no rotation is written by hand: no clip of the project and nothing of the MetaHuman
	 * plug-in holds a closed hand on these finger bones (looked for 2026-12-31). Each finger closes joint by joint, from its root
	 * outwards, a degree at a time, and a joint stops where the skin it moves touches the shaft; which way a joint closes is the
	 * turn that brings the fingertip nearest the shaft, so that nothing depends on how a bone's axes lie. The thumb comes last and
	 * stops at the shaft or at a finger. Only the fingers' bones have tracks: the wrist stays as a movement has it.
	 *
	 * @param OutSaid  what each finger did (its three angles and how far its pad lies from the shaft), or why nothing was made
	 * @return the clip, which the caller saves; null when the mesh lacks a socket, a finger or its skin
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Authoring")
	static UAnimSequence* MakeTheGrip(USkeletalMesh* Mesh, const FString& PackagePath, float ShaftRadiusCm, FString& OutSaid);

	/**
	 * Copies packages to the places named, the engine's own way (`IAssetTools::AdvancedCopyPackages`, what "Advanced Copy" in the
	 * content browser ends in): each copy refers to the other copies where its source referred to their sources, and every copy is
	 * saved. What a source refers to outside the map, its copy still refers to.
	 *
	 * @param FromTo  a source package -> its copy, e.g. "/MetaHumanCharacter/Materials/M" -> "/Game/PlayerBodies/Epic/MetaHumanCharacter/Materials/M"
	 * @return false when the map is empty or the engine refused it
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Authoring")
	static bool CopyPackages(const TMap<FString, FString>& FromTo);
};
