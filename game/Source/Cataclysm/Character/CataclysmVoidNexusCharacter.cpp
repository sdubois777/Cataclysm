// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmVoidNexusCharacter.h"

#include "Animation/AnimSequence.h"
#include "Cataclysm.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmNexusSeal.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/SoftObjectPath.h"

const TCHAR* ACataclysmVoidNexusCharacter::NexusName = TEXT("The Void Nexus");
const TCHAR* ACataclysmVoidNexusCharacter::NexusMeshPath =
	TEXT("/Game/ParagonMinions/Characters/Minions/Prime_Helix/Meshes/Prime_Helix.Prime_Helix");
const TCHAR* ACataclysmVoidNexusCharacter::NexusAnimationFolder =
	TEXT("/Game/ParagonMinions/Characters/Minions/Prime_Helix/Animations");
const TCHAR* ACataclysmVoidNexusCharacter::VisorBrightnessParameter = TEXT("VisorIntensity");

ACataclysmVoidNexusCharacter::ACataclysmVoidNexusCharacter()
{
	// NO PHASES WHILE IT HAS NO ATTACKS TO ADD IN ONE, so its health bar draws no marks.
	PhaseHealthFractions.Reset();
	GetCapsuleComponent()->InitCapsuleSize(NexusCapsuleRadius, NexusCapsuleHalfHeight);
	SetHitReactionClipsIn(NexusAnimationFolder, TEXT("Hitreact_Fwd"), TEXT("Hitreact_Bwd"), TEXT("Hitreact_Left"),
						  TEXT("Hitreact_Right"));

	// DESIGNED NOT TO WALK. `BeginPlay` reads its designed speed from here, and a creature designed at nought stays there
	// whatever hastens it, so a floor rule that needs a creature led somewhere knows this one cannot be
	// (`ACataclysmDungeonGameMode::CreatureCannotMove`).
	GetCharacterMovement()->MaxWalkSpeed = 0.0f;
}

TArray<ACataclysmVoidNexusCharacter::FTint> ACataclysmVoidNexusCharacter::Tints()
{
	// A FIRST GUESS, NOT YET LOOKED AT: the names and the pack's own values were read from the material files. The metal is
	// 1.3 to 1.5 as shipped, which is the silver; the two glows are a quarter of what they are as shipped, because the
	// material multiplies them until they show as pink.
	const FLinearColor Black(0.10f, 0.07f, 0.16f);
	const FLinearColor Purple(FColor::FromHex(ACataclysmNexusSeal::ColourHex));
	const FLinearColor Glow = (Purple * 0.06f).CopyWithNewOpacity(1.0f);
	return {
		{TEXT("BaseMetalTint"), Black},
		{TEXT("\\"), Black}, // The pack's own name for its second metal's tint.
		{TEXT("GoldTint"), (Purple * 0.4f).CopyWithNewOpacity(1.0f)},
		{TEXT("Torso Emissive Color 1"), Glow},
		{TEXT("Torso Emissive Color 2"), Glow},
	};
}

void ACataclysmVoidNexusCharacter::WearItsColours()
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	const TArray<FTint> Colours = Tints();
	for (int32 Slot = 0; Slot < MeshComponent->GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* Instance = MeshComponent->CreateDynamicMaterialInstance(Slot))
		{
			for (const FTint& Tint : Colours)
			{
				Instance->SetVectorParameterValue(Tint.Parameter, Tint.Colour);
			}
			Instance->SetScalarParameterValue(VisorBrightnessParameter, VisorBrightness);
		}
	}
}

bool ACataclysmVoidNexusCharacter::ResolveBody(bool bIncludeAnimation)
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent)
	{
		return false;
	}
	USkeletalMesh* Body = Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(NexusMeshPath));
	if (!Body)
	{
		UE_CLOG(CataclysmArtLookup::FirstTimeMissing(NexusMeshPath), LogCataclysm, Warning,
				TEXT("Void Nexus art not found at %s, so it is keeping the placeholder cylinder. This is expected anywhere "
					 "but the main checkout, which alone has the ParagonMinions pack."),
				NexusMeshPath);
		return false;
	}
	MeshComponent->SetSkeletalMesh(Body);
	// FEET AT THE CAPSULE'S FOOT, turned to face along the capsule's forward, as every Paragon body here is.
	MeshComponent->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -NexusCapsuleHalfHeight),
												  FRotator(0.0f, -90.0f, 0.0f));
	MeshComponent->SetRelativeScale3D(FVector(NexusMeshScale));
	WearItsColours();

	if (bIncludeAnimation)
	{
		auto Load = [](const TCHAR* Name)
		{ return Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(NexusAnimationFolder, Name)).TryLoad()); };

		IdleAnimation = Load(TEXT("Idle"));
		DeathAnimations.Reset();
		DeathAnimations.Add(Load(TEXT("Death")));
		// NONE OF THE GATEKEEPER'S CLIPS: it neither walks nor attacks.
		JogAnimation = nullptr;
		CleaveAnimation = nullptr;
		SoulfallAnimation = nullptr;
		CallAnimation = nullptr;
		UltimateAnimation = nullptr;

		LoadHitReactionClips();
		UCataclysmCreatureAnimInstance::UseOn(MeshComponent);
		if (!IdleAnimation || !DeathAnimations[0])
		{
			UE_LOG(LogCataclysm, Warning, TEXT("Void Nexus animations missing: idle %s, death %s."),
				   IdleAnimation ? TEXT("found") : TEXT("MISSING"), DeathAnimations[0] ? TEXT("found") : TEXT("MISSING"));
		}
	}

	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("The Void Nexus is wearing %s."), NexusMeshPath);
	return true;
}
