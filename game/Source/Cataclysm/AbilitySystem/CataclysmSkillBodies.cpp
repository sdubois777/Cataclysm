// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillBodies.h"

#include "AbilitySystem/CataclysmElementVisuals.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/StrongObjectPtr.h"

namespace CataclysmSkillBodiesFile
{
	constexpr const TCHAR* EmbersPath = TEXT("/Game/Effects/Materials/M_FX_BodyEmbers.M_FX_BodyEmbers");
	constexpr const TCHAR* HeatPath = TEXT("/Game/Effects/Materials/M_FX_BodyHeat.M_FX_BodyHeat");

	/** Asked of the disk once and kept. */
	UMaterialInterface* Embers()
	{
		static const TStrongObjectPtr<UMaterialInterface> Kept(LoadObject<UMaterialInterface>(nullptr, EmbersPath));
		return Kept.Get();
	}
	UMaterialInterface* HeatMaterial()
	{
		static const TStrongObjectPtr<UMaterialInterface> Kept(LoadObject<UMaterialInterface>(nullptr, HeatPath));
		return Kept.Get();
	}

	void Colour(UMaterialInstanceDynamic& Paint, FName DamageType)
	{
		FLinearColor Primary;
		FLinearColor Secondary;
		if (UCataclysmElementVisuals::ColoursFor(DamageType, Primary, Secondary))
		{
			Paint.SetVectorParameterValue(TEXT("ElementColour"), Primary);
			Paint.SetVectorParameterValue(TEXT("ElementColourDark"), Secondary);
		}
	}

	/** The copy, on `On`, placed as if the character stood with its middle at `On`'s location. */
	UPoseableMeshComponent* Copy(AActor& On, const ACharacter& Of, FName DamageType, float FallsIn)
	{
		USkeletalMeshComponent* Theirs = Of.GetMesh();
		UMaterialInterface* Material = Embers();
		if (!Theirs || !Theirs->GetSkeletalMeshAsset() || !Material || !On.GetRootComponent())
		{
			return nullptr;
		}
		UPoseableMeshComponent* Look = NewObject<UPoseableMeshComponent>(&On);
		Look->SetupAttachment(On.GetRootComponent());
		Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Look->SetCanEverAffectNavigation(false);
		Look->SetCastShadow(false);
		Look->SetSkinnedAssetAndUpdate(Theirs->GetSkeletalMeshAsset());
		Look->RegisterComponent();
		// WHERE THE MESH SITS ON ITS CAPSULE, and turned as the character is.
		Look->SetWorldTransform(Theirs->GetRelativeTransform() * FTransform(Of.GetActorQuat(), On.GetActorLocation()));
		Look->CopyPoseFromSkeletalComponent(Theirs);

		UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Material, Look);
		Colour(*Paint, DamageType);
		const float Half = Of.GetCapsuleComponent() ? Of.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
		Paint->SetScalarParameterValue(TEXT("FloorZ"), static_cast<float>(On.GetActorLocation().Z) - Half);
		if (FallsIn > 0.0f)
		{
			Paint->SetScalarParameterValue(TEXT("FallsAt"), On.GetWorld()->GetTimeSeconds());
			Paint->SetScalarParameterValue(TEXT("FallsIn"), FallsIn);
		}
		for (int32 Slot = 0; Slot < Look->GetNumMaterials(); ++Slot)
		{
			Look->SetMaterial(Slot, Paint);
		}
		return Look;
	}
}

UPoseableMeshComponent* FCataclysmSkillBodies::StandIn(AActor& On, const ACharacter& Of, FName DamageType)
{
	return CataclysmSkillBodiesFile::Copy(On, Of, DamageType, /*FallsIn=*/0.0f);
}

bool FCataclysmSkillBodies::FallsToAsh(FName SkillRow)
{
	return SkillRow == TEXT("Demonic_Dagger_Movement") || SkillRow == TEXT("Demonic_Dagger_Ultimate");
}

AActor* FCataclysmSkillBodies::FallToAsh(const ACharacter& Of, const FVector& At, FName DamageType)
{
	UWorld* World = Of.GetWorld();
	AActor* Ash = World && Of.GetMesh() && Of.GetMesh()->GetSkeletalMeshAsset() ? World->SpawnActor<AActor>() : nullptr;
	if (!Ash)
	{
		return nullptr;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Ash);
	Ash->SetRootComponent(Root);
	Root->RegisterComponent();
	Ash->SetActorLocation(At);
	Ash->SetLifeSpan(AshSeconds + 0.1f);
	if (!CataclysmSkillBodiesFile::Copy(*Ash, Of, DamageType, AshSeconds))
	{
		Ash->Destroy();
		return nullptr;
	}
	return Ash;
}

bool FCataclysmSkillBodies::Heats(FName SkillRow)
{
	return SkillRow == TEXT("Demonic_Dagger_Support");
}

void FCataclysmSkillBodies::Heat(const ACharacter& Body, FName DamageType)
{
	UMaterialInterface* Material = CataclysmSkillBodiesFile::HeatMaterial();
	if (!Body.GetMesh() || !Body.GetWorld() || !Material)
	{
		return;
	}
	UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Body.GetMesh()->GetOverlayMaterial());
	if (!Paint || Paint->Parent != Material)
	{
		Paint = UMaterialInstanceDynamic::Create(Material, Body.GetMesh());
		Body.GetMesh()->SetOverlayMaterial(Paint);
	}
	CataclysmSkillBodiesFile::Colour(*Paint, DamageType);
	Paint->SetScalarParameterValue(TEXT("StartedAt"), Body.GetWorld()->GetTimeSeconds());
}

void FCataclysmSkillBodies::EndHeat(const ACharacter& Body)
{
	const UMaterialInstanceDynamic* Paint =
		Body.GetMesh() ? Cast<UMaterialInstanceDynamic>(Body.GetMesh()->GetOverlayMaterial()) : nullptr;
	if (Paint && Paint->Parent == CataclysmSkillBodiesFile::HeatMaterial())
	{
		Body.GetMesh()->SetOverlayMaterial(nullptr);
	}
}
