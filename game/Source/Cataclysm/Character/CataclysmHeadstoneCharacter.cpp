// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmHeadstoneCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "NavAreas/NavArea_Null.h"
#include "NavModifierComponent.h"
#include "UObject/ConstructorHelpers.h"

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
}

void ACataclysmHeadstoneCharacter::SetActive(bool bNowActive)
{
	bActive = bNowActive;
	bCannotBeHurt = !bNowActive;
}
