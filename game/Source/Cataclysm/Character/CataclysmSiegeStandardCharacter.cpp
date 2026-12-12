// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmSiegeStandardCharacter.h"
#include "Cataclysm.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/SoftObjectPath.h"

const TCHAR* const ACataclysmSiegeStandardCharacter::BannerMeshPath =
	TEXT("/Game/CastleTown/Static_Mesh/Flags/SM_FlagPole.SM_FlagPole");

bool ACataclysmSiegeStandardCharacter::IsUpright(const FBox& MadeBounds)
{
	const FVector Size = MadeBounds.GetSize();
	return Size.Z > UE_KINDA_SMALL_NUMBER && Size.Z >= Size.X && Size.Z >= Size.Y;
}

float ACataclysmSiegeStandardCharacter::DrawnWidthCm(const FBox& MadeBounds)
{
	const FVector Size = MadeBounds.GetSize();
	if (Size.Z <= UE_KINDA_SMALL_NUMBER)
	{
		return 0.0f;
	}
	return static_cast<float>(FMath::Max(Size.X, Size.Y) * HeightCm / Size.Z);
}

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
	// ONE LYING ON ITS SIDE IS REFUSED: scaled to 4 m tall it would be drawn far wider than the 80 cm it is struck at.
	if (!IsUpright(Bounds))
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("Siege Standard: %s is %.0f x %.0f x %.0f cm and does not stand, so the standard keeps its cylinder."),
			   BannerMeshPath, Bounds.GetSize().X, Bounds.GetSize().Y, Bounds.GetSize().Z);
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
