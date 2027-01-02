// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class ACharacter;
class USceneComponent;

/** A place on a creature's body that an attack begins at. NAMED FOR WHAT IT IS, never for a bone: a body is replaced, its attacks stay. */
enum class ECataclysmBodyPlace : uint8
{
	Middle,
	LeftPalm,
	RightPalm,
	Mouth,
	Muzzle,
	Back,
	Feet,
};

/** Where one body has one place. A new body needs its own rows in `CataclysmBodyPlaces.cpp` and nothing else. */
struct FCataclysmBodyPlace
{
	/** The model's asset path without the part after the dot. */
	const TCHAR* Model;
	ECataclysmBodyPlace Place;
	const TCHAR* Bone;
	/** From that bone, in the bone's own space, in centimetres. */
	FVector FromBoneCm;
};

/** Where to hang something on a creature. */
struct FCataclysmBodyPoint
{
	USceneComponent* On = nullptr;
	/** None when it hangs on no bone. */
	FName Bone;
	/** In the space of that bone, or of `On` without one. */
	FVector Offset = FVector::ZeroVector;

	FVector Location() const;
};

struct CATACLYSM_API FCataclysmBodyPlaces
{
	/** A body of our own names its muzzle itself, with a socket of this name, and needs no row for it. So does a weapon the game puts into a hand: a component with this tag. */
	static const FName MuzzleSocket;

	static TConstArrayView<FCataclysmBodyPlace> Table();

	/**
	 * A place on this creature as it stands now.
	 *
	 * A BODY WITH NEITHER A ROW NOR A SOCKET FOR IT, with a model that lacks the bone, or with no model at all, which is every checkout without the bought
	 * models, has it at a share of its own width and height (`ShareOfTheBody`), so an attack of a new body is seen at once and in about the
	 * right place.
	 */
	static FCataclysmBodyPoint On(const ACharacter& Creature, ECataclysmBodyPlace Place);

	/** Ahead and to the right in the body's radii, and up from its middle in half heights. */
	static FVector ShareOfTheBody(ECataclysmBodyPlace Place);
};
