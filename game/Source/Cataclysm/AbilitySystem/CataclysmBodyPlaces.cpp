// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmBodyPlaces.h"
#include "Character/CataclysmEnemyCharacter.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"

namespace CataclysmBodyPlacesFile
{
	using EPlace = ECataclysmBodyPlace;

	const TCHAR* const Succubus = TEXT("/Game/ParagonCountess/Characters/Heroes/Countess/Meshes/SM_Countess");
	const TCHAR* const Sentinel = TEXT("/Game/ParagonMinions/Characters/Minions/Down_Minions/Meshes/Minion_Lane_Siege_Dawn");
}

const FName FCataclysmBodyPlaces::MuzzleSocket(TEXT("Muzzle"));

FVector FCataclysmBodyPoint::Location() const
{
	return On ? On->GetSocketTransform(Bone).TransformPosition(Offset) : FVector::ZeroVector;
}

TConstArrayView<FCataclysmBodyPlace> FCataclysmBodyPlaces::Table()
{
	using namespace CataclysmBodyPlacesFile;
	static const FCataclysmBodyPlace Rows[] = {
		{Succubus, EPlace::LeftPalm, TEXT("hand_l"), FVector(7.0, -2.0, 0.0)},
		{Succubus, EPlace::RightPalm, TEXT("hand_r"), FVector(-7.0, 2.0, 0.0)},
		{Sentinel, EPlace::Muzzle, TEXT("weapon_r"), FVector(-0.4, -160.0, 3.0)},
	};
	return Rows;
}

FVector FCataclysmBodyPlaces::ShareOfTheBody(ECataclysmBodyPlace Place)
{
	switch (Place)
	{
	case ECataclysmBodyPlace::LeftPalm:
		return FVector(1.2, -0.7, 0.3);
	case ECataclysmBodyPlace::RightPalm:
		return FVector(1.2, 0.7, 0.3);
	case ECataclysmBodyPlace::Mouth:
		return FVector(0.8, 0.0, 0.75);
	case ECataclysmBodyPlace::Muzzle:
		return FVector(1.5, 0.3, 0.2);
	case ECataclysmBodyPlace::Back:
		return FVector(-0.8, 0.0, 0.4);
	case ECataclysmBodyPlace::Feet:
		return FVector(0.0, 0.0, -1.0);
	case ECataclysmBodyPlace::Middle:
		break;
	}
	return FVector::ZeroVector;
}

FCataclysmBodyPoint FCataclysmBodyPlaces::On(const ACharacter& Creature, ECataclysmBodyPlace Place)
{
	if (Place == ECataclysmBodyPlace::Muzzle)
	{
		// A WEAPON PUT INTO THE HAND BY THE GAME carries its own muzzle.
		if (USceneComponent* const Mouth = Creature.FindComponentByTag<USceneComponent>(MuzzleSocket))
		{
			return {Mouth, NAME_None, FVector::ZeroVector};
		}
	}
	USkeletalMeshComponent* const Body = Creature.GetMesh();
	if (const USkeletalMesh* const Model = Body ? Body->GetSkeletalMeshAsset() : nullptr)
	{
		const FName Path = Model->GetPackage()->GetFName();
		for (const FCataclysmBodyPlace& Row : Table())
		{
			if (Row.Place == Place && Path == FName(Row.Model) && Body->DoesSocketExist(FName(Row.Bone)))
			{
				return {Body, FName(Row.Bone), Row.FromBoneCm};
			}
		}
		if (Place == ECataclysmBodyPlace::Muzzle && Body->DoesSocketExist(MuzzleSocket))
		{
			return {Body, MuzzleSocket, FVector::ZeroVector};
		}
	}
	const UCapsuleComponent* const Capsule = Creature.GetCapsuleComponent();
	const FVector Share = ShareOfTheBody(Place);
	// THE RADIUS AS DESIGNED: the root's own scale is applied to the place again. Growth has one definition, so it is asked for here.
	const double Wide = Capsule->GetScaledCapsuleRadius() - ACataclysmEnemyCharacter::CapsuleGrowthCm(Capsule);
	return {Creature.GetRootComponent(), NAME_None,
			FVector(Share.X * Wide, Share.Y * Wide, Share.Z * Capsule->GetUnscaledCapsuleHalfHeight())};
}
