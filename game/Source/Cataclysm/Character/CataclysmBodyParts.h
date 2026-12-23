// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CataclysmBodyParts.generated.h"

class ACataclysmCharacterBase;
struct FHitResult;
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

	/**
	 * Whether any part could lie within `RadiusCm` of `Centre`. A QUICK ANSWER: it may be yes where no part is, and never no
	 * where one is. Every search asks it of every character, so it compares the distance with the reach it remembers first.
	 * Only before a no does it look whether that reach is still the body's.
	 */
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

	/** Whether the reach was worked out for the pose, the model and the size that the body has now. */
	bool ReachIsOf(const USkeletalMeshComponent& Body) const;

	/** Whether the sphere comes within the remembered reach of the body's origin. */
	bool IsWithinTheReach(const USkeletalMeshComponent& Body, const FVector& Centre, float RadiusCm) const;

	/** Makes the shapes when the model or a bone's size has changed, and works out how far they reach. */
	void BringUpToDate(const USkeletalMeshComponent& Body);

	TArray<FPart> Parts;

	/** The physics asset and the model the parts were made from. */
	FObjectKey MadeFrom;
	FObjectKey MadeForModel;

	/** The farthest any part is from the body's own origin, in cm, and what it was worked out for. */
	double ReachCm = 0.0;
	bool bReachKnown = false;
	uint32 KnownForPose = 0;
	const FTransform* KnownForBones = nullptr;
	/** Compared and never read through. */
	const void* KnownForModel = nullptr;
	FVector KnownForScale = FVector::OneVector;
};

/** One character on the list of `UCataclysmBodyParts`. */
USTRUCT()
struct FCataclysmSignedInBody
{
	GENERATED_BODY()

	/** HELD, so that a search reads them without asking first whether they still exist. Signing out lets them go. */
	UPROPERTY()
	TObjectPtr<ACataclysmCharacterBase> Character;
	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Body;

	/** Shared with the call the body makes when it has a new pose: a clip's notify may sign the character out during it. */
	TSharedPtr<FCataclysmBodyShapes> Shapes;
	FDelegateHandle NewPose;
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

	/** The same for a search: null too when this world's parts are in the physics scene, where the search finds them. */
	static UCataclysmBodyParts* ToAsk(const UWorld* World);

	/**
	 * Whether this world's parts are in the physics scene instead, as they were before. FOR THE MEASURING RUN ONLY: it is
	 * the console variable `Cataclysm.BodyPartsInTheScene`, READ ONCE FOR EACH WORLD, when the world is made, so that a
	 * world has all of them there or none. It goes out of the code with that run.
	 */
	bool AreInTheScene() const { return bInTheScene; }

	void SignIn(ACataclysmCharacterBase* Character);
	void SignOut(const ACataclysmCharacterBase* Character);

	/** A character that `MayReachInto` found, with its shapes, so that `Touches` need not look for them. For one search. */
	struct FNear
	{
		ACataclysmCharacterBase* Character = nullptr;
		const USkeletalMeshComponent* Body = nullptr;
		FCataclysmBodyShapes* Shapes = nullptr;
	};
	using FNearOnes = TArray<FNear, TInlineAllocator<32>>;

	/** The characters whose parts may reach into a sphere: a quick answer that leaves none out. `Touches` decides. */
	FNearOnes MayReachInto(const FVector& Centre, float RadiusCm);

	/** Whether a sphere touches a body part of this character. No for one whose collision is off, as a dead one's is. */
	bool Touches(const FNear& Near, const FVector& Centre, float RadiusCm);
	bool Touches(const ACataclysmCharacterBase* Character, const FVector& Centre, float RadiusCm);

	/** The character whose body part a ray meets first, or null. */
	ACataclysmCharacterBase* FirstMetByRay(const FVector& From, const FVector& To);

	/**
	 * What a ray meets first: a body part, or the capsule that the physics scene met. `Capsule` is the scene's answer to the
	 * same ray, or a result without a blocking hit when it met none. `Toward` has a length of one.
	 */
	AActor* NearerOf(const FHitResult& Capsule, const FVector& From, const FVector& Toward, float LengthCm);

	/** One character's shapes, or null when it is not signed in. Read by tests. */
	FCataclysmBodyShapes* ShapesOf(const ACataclysmCharacterBase* Character);

	//~ UWorldSubsystem
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	//~ End

private:
	UPROPERTY(Transient)
	TArray<FCataclysmSignedInBody> SignedIn;

	bool bInTheScene = false;
};
