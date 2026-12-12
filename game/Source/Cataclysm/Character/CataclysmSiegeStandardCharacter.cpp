// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmSiegeStandardCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/SoftObjectPath.h"

const TCHAR* const ACataclysmSiegeStandardCharacter::BannerMeshPath =
	TEXT("/Game/CastleTown/Static_Mesh/Flags/SM_BannerPole_01.SM_BannerPole_01");

ACataclysmSiegeStandardCharacter::ACataclysmSiegeStandardCharacter()
{
	// 4 m TALL TO BE STRUCK, and the cylinder the same, until the banner replaces it.
	GetCapsuleComponent()->InitCapsuleSize(WidthCm * 0.5f, HeightCm * 0.5f);
	if (PlaceholderBody)
	{
		PlaceholderBody->SetRelativeScale3D(FVector(WidthCm / ACataclysmCharacterBase::BasicShapeSize,
			WidthCm / ACataclysmCharacterBase::BasicShapeSize, HeightCm / ACataclysmCharacterBase::BasicShapeSize));
	}
}

void ACataclysmSiegeStandardCharacter::BeginPlay()
{
	Super::BeginPlay();
	Dress();
}

void ACataclysmSiegeStandardCharacter::Dress()
{
	UStaticMesh* Banner = Cast<UStaticMesh>(FSoftObjectPath(BannerMeshPath).TryLoad());
	if (!Banner || !PlaceholderBody)
	{
		return;
	}
	// AT 4 m, ITS FOOT ON THE SAND and centred on the capsule, whatever size it was made.
	const FBox Bounds = Banner->GetBoundingBox();
	const double MadeHeight = Bounds.Max.Z - Bounds.Min.Z;
	if (MadeHeight <= UE_KINDA_SMALL_NUMBER)
	{
		return;
	}
	const float Scale = static_cast<float>(HeightCm / MadeHeight);
	PlaceholderBody->SetStaticMesh(Banner);
	PlaceholderBody->SetRelativeScale3D(FVector(Scale));
	PlaceholderBody->SetRelativeRotation(FRotator::ZeroRotator);
	PlaceholderBody->SetRelativeLocation(FVector(-Bounds.GetCenter().X * Scale, -Bounds.GetCenter().Y * Scale,
												 -HeightCm * 0.5f - Bounds.Min.Z * Scale));
	bWearsTheBanner = true;
}
