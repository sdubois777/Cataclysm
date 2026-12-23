// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CataclysmBodyParts.generated.h"

class ACataclysmCharacterBase;
class USkeletalMeshComponent;

/**
 * The body parts of one character: the arms, legs and tail that its model's physics asset describes as simple shapes.
 * Issue #3032.
 *
 * THE SHAPES ARE THE ENGINE'S. Each is made by the function the engine makes a physics body's shapes with
 * (`ChaosInterface::CreateGeometry`), and asked with the two tests its own searches of the physics scene use
 * (`Chaos::OverlapQuery` for a sphere, `Raycast` for a ray). So nothing here has a formula of its own to be wrong.
 *
 * WHERE A PART IS is worked out when somebody asks: the bone's place in the pose the body has now, times the place the body
 * has now. A creature that was pulled, teleported or grown earlier in the same frame is found where it is.
 */
class CATACLYSM_API FCataclysmBodyShapes
{
public:
	FCataclysmBodyShapes();
	~FCataclysmBodyShapes();
	UE_NONCOPYABLE(FCataclysmBodyShapes);

	/** The next question works out again how far the parts reach. Called when the body has a new pose. */
	void ForgetTheReach() { bReachKnown = false; }

	/** Whether any part could lie within `RadiusCm` of `Centre`. One distance; never no when a part does. */
	bool MayReach(const USkeletalMeshComponent& Body, const FVector& Centre, float RadiusCm);

	/**
	 * Whether a sphere touches any part.
	 *
	 * @param OutParts  when given, every part it touches, as its place in the physics asset's list; the search then does
	 *                  not stop at the first
	 */
	bool TouchedBySphere(const USkeletalMeshComponent& Body, const FVector& Centre, float RadiusCm,
						 TArray<int32>* OutParts = nullptr);

	/** Whether a ray meets any part, and if so where it first does. `OutPart` is its place in the physics asset's list. */
	bool MetByRay(const USkeletalMeshComponent& Body, const FVector& From, const FVector& To, float& OutDistanceCm,
				  FVector& OutPoint, int32& OutPart);

private:
	struct FPart;

	/** Makes the shapes when the model or a bone's size has changed, and works out how far they reach. */
	void BringUpToDate(const USkeletalMeshComponent& Body);

	TArray<FPart> Parts;

	/** The physics asset and the model the parts were made from. */
	FObjectKey MadeFrom;
	FObjectKey MadeForModel;

	/** The farthest any part is from the body's own origin, in cm, and what it was worked out for. */
	double ReachCm = 0.0;
	bool bReachKnown = false;
	uint64 KnownOnFrame = 0;
	uint32 KnownForPose = 0;
	const FTransform* KnownForBones = nullptr;
	FVector KnownForScale = FVector::OneVector;
};

/**
 * Every character of a world whose body parts can be struck, and the questions a search asks about them. Issue #3032.
 *
 * WHAT IT REPLACES. The parts used to be bodies in the physics scene, about 15 for each creature, moved there in every
 * frame for every creature. Only a round area and the description under the mouse ever asked for them. Now they are in no
 * scene, and a search asks the shapes of the creatures near it.
 *
 * CAPSULES ARE NOT PART OF THIS. They stay in the physics scene, and a search still finds them there.
 *
 * CHARACTERS SIGN IN AND OUT THEMSELVES, when their components are registered and unregistered, which is when their parts
 * entered and left the physics scene. So one that was put down a moment ago in the same frame is found, and a destroyed
 * one is off the list before `Destroy` returns.
 */
UCLASS()
class CATACLYSM_API UCataclysmBodyParts : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** This world's list, or null in a world that has no subsystems. */
	static UCataclysmBodyParts* In(const UWorld* World);

	/**
	 * Whether the parts are in the physics scene instead, as they were before. FOR THE MEASURING RUN ONLY: it is the
	 * console variable `Cataclysm.BodyPartsInTheScene`, and it goes out of the code with that run.
	 */
	static bool AreInTheScene();

	void SignIn(ACataclysmCharacterBase* Character);
	void SignOut(const ACataclysmCharacterBase* Character);

	/** The characters whose parts may reach into a sphere: a quick answer that leaves none out. `Touches` decides. */
	TArray<ACataclysmCharacterBase*> MayReachInto(const FVector& Centre, float RadiusCm);

	/** Whether a sphere touches a body part of this character. No for one whose collision is off, as a dead one's is. */
	bool Touches(const ACataclysmCharacterBase* Character, const FVector& Centre, float RadiusCm);

	/** The character whose body part a ray meets first, or null. */
	ACataclysmCharacterBase* FirstMetByRay(const FVector& From, const FVector& To);

	/** One character's shapes, or null when it is not signed in. Read by tests. */
	FCataclysmBodyShapes* ShapesOf(const ACataclysmCharacterBase* Character);

	//~ UWorldSubsystem
	virtual void Deinitialize() override;
	//~ End

private:
	struct FSignedIn
	{
		TWeakObjectPtr<ACataclysmCharacterBase> Character;
		/** Shared with the call the body makes when it has a new pose, which can outlive this entry. */
		TSharedPtr<FCataclysmBodyShapes> Shapes;
	};

	TArray<FSignedIn> SignedIn;
};
