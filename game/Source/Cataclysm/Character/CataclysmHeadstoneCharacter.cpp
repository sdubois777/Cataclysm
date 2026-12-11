// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmHeadstoneCharacter.h"
#include "AbilitySystem/CataclysmParticleEffect.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Particles/ParticleSystemComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "NavAreas/NavArea_Null.h"
#include "NavModifierComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/SoftObjectPath.h"

const TCHAR* const ACataclysmHeadstoneCharacter::TombMeshPaths[TombCount] = {
	TEXT("/Game/HauntedVillage/Meshes/Props/SM_Tomb_01.SM_Tomb_01"),
	TEXT("/Game/HauntedVillage/Meshes/Props/SM_Tomb_02.SM_Tomb_02"),
	TEXT("/Game/HauntedVillage/Meshes/Props/SM_Tomb_03.SM_Tomb_03"),
	TEXT("/Game/HauntedVillage/Meshes/Props/SM_Tomb_04.SM_Tomb_04"),
	TEXT("/Game/HauntedVillage/Meshes/Props/SM_Tomb_06.SM_Tomb_06"),
	TEXT("/Game/HauntedVillage/Meshes/Props/SM_Tomb_07.SM_Tomb_07"),
};

const TCHAR* const ACataclysmHeadstoneCharacter::FlamePath =
	TEXT("/Game/ParagonSevarog/FX/Particles/Abilities/Ultimate/FX/P_Ult_GreenFlames.P_Ult_GreenFlames");

const FLinearColor ACataclysmHeadstoneCharacter::FaceLightColour(0.24f, 1.0f, 0.43f);

ACataclysmHeadstoneCharacter::ACataclysmHeadstoneCharacter()
{
	// INACTIVE UNTIL THE GAME MODE SAYS OTHERWISE: it cannot be hurt, and `IsNeverATarget` answers from `bActive`.
	bCannotBeHurt = true;

	GetCapsuleComponent()->InitCapsuleSize(WidthCm * 0.5f, HeightCm * 0.5f);

	// THE STAND-IN STONE: the engine's cube, 30 cm deep along the yard's long axis, 1 m wide across it, 1.5 m tall.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (PlaceholderBody)
	{
		if (CubeMesh.Succeeded())
		{
			PlaceholderBody->SetStaticMesh(CubeMesh.Object);
		}
		PlaceholderBody->SetRelativeScale3D(FVector(DepthCm / ACataclysmCharacterBase::BasicShapeSize,
			WidthCm / ACataclysmCharacterBase::BasicShapeSize, HeightCm / ACataclysmCharacterBase::BasicShapeSize));
	}

	// OFF THE NAVIGATION MESH, as the breakable pillar is: a box the capsule's size round the actor's location, which
	// is the capsule's centre, so the box reaches from the ground to the stone's top. No other part of it affects
	// navigation, so the modifier takes its failsafe box.
	GetMesh()->SetCanEverAffectNavigation(false);
	NavBlock = CreateDefaultSubobject<UNavModifierComponent>(TEXT("HeadstoneNavigationBlock"));
	NavBlock->FailsafeExtent = FVector(WidthCm * 0.5f, WidthCm * 0.5f, HeightCm * 0.5f);
	NavBlock->SetAreaClass(UNavArea_Null::StaticClass());

	// THE FACE LIGHT, off until it is active. An engine light, so it needs no art. No shadow: 24 small lights each
	// casting one is a cost the look does not need (a judgement).
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("HeadstoneFaceLight"));
	Light->SetupAttachment(GetCapsuleComponent());
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(FaceLightCandela);
	Light->SetAttenuationRadius(FaceLightRadiusCm);
	Light->SetLightColor(FaceLightColour);
	Light->SetCastShadows(false);
	Light->SetRelativeLocation(FVector(FaceLightOutCm, 0.0f, FaceLightUpCm - HeightCm * 0.5f));
	Light->SetVisibility(false);
}

int32 ACataclysmHeadstoneCharacter::TombFor(int32 PlaceIndex)
{
	return ((PlaceIndex % TombCount) + TombCount) % TombCount;
}

void ACataclysmHeadstoneCharacter::DressAs(int32 PlaceIndex, float FaceYawDegrees)
{
	Tomb = TombFor(PlaceIndex);
	const FRotator Facing(0.0f, FaceYawDegrees, 0.0f);
	const float Ground = -HeightCm * 0.5f;

	// THE LIGHT IN FRONT OF THE FACE, whichever body is drawn.
	if (Light)
	{
		Light->SetRelativeLocation(Facing.RotateVector(FVector(FaceLightOutCm, 0.0f, 0.0f))
								   + FVector(0.0f, 0.0f, Ground + FaceLightUpCm));
	}

	// THE TOMB, AT ITS MADE SIZE, its bounds' foot on the ground and centred on the capsule. Each tomb's front faces minus
	// Y as it was made (the choice window of 2026-12-11), and a turn of 90 degrees takes minus Y to plus X, so it is turned
	// `FaceYawDegrees` + 90 to face `Facing`. Without
	// the pack the cube stays, and its top is the flame's place.
	float Top = Ground + HeightCm;
	UStaticMesh* TombMesh = Cast<UStaticMesh>(FSoftObjectPath(TombMeshPaths[Tomb]).TryLoad());
	if (TombMesh && PlaceholderBody)
	{
		const FBox Bounds = TombMesh->GetBoundingBox();
		const FRotator Turned(0.0f, FaceYawDegrees + 90.0f, 0.0f);
		const FVector Centre = Turned.RotateVector(FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, 0.0));
		PlaceholderBody->SetStaticMesh(TombMesh);
		PlaceholderBody->SetRelativeScale3D(FVector::OneVector);
		PlaceholderBody->SetRelativeRotation(Turned);
		PlaceholderBody->SetRelativeLocation(FVector(-Centre.X, -Centre.Y, Ground - Bounds.Min.Z));
		Top = Ground + static_cast<float>(Bounds.Max.Z - Bounds.Min.Z);
	}

	// ITS FLAME ON THE TOP OF ITS OWN BOUNDS (the tombs are 110 to 162 cm tall), burning only while it is active.
	if (!FlameEffect)
	{
		FlameEffect = FCataclysmParticleEffect::Attach(GetCapsuleComponent(), FlamePath, FVector(0.0f, 0.0f, Top),
													   1.0f, bActive);
	}
	else
	{
		FlameEffect->SetRelativeLocation(FVector(0.0f, 0.0f, Top));
	}
}

void ACataclysmHeadstoneCharacter::SetActive(bool bNowActive)
{
	bActive = bNowActive;
	bCannotBeHurt = !bNowActive;

	// LIT AND BURNING ONLY WHILE ACTIVE.
	if (Light)
	{
		Light->SetVisibility(bNowActive);
	}
	if (FlameEffect)
	{
		if (bNowActive)
		{
			FlameEffect->Activate(/*bReset=*/true);
		}
		else
		{
			FlameEffect->Deactivate();
		}
	}
}
