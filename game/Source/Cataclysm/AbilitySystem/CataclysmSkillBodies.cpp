// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmReadyAssets.h"

#include "AbilitySystem/CataclysmElementVisuals.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

namespace CataclysmSkillBodiesFile
{
	UMaterialInterface* Embers()
	{
		return FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmSkillBodies::EmbersPath);
	}
	UMaterialInterface* HeatMaterial()
	{
		return FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmSkillBodies::HeatPath);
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
	return SkillRow == TEXT("Demonic_Dagger_Support") || SkillRow == TEXT("Demonic_Greataxe_Support");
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

const FCataclysmSkillBodies::FWeaponHeat* FCataclysmSkillBodies::WeaponHeatOf(FName SkillRow)
{
	static constexpr FWeaponHeat Rows[] = {
		// MOLTEN CRUSH: "the hammer's head glows white" (the approved page).
		{TEXT("Demonic_Warhammer_Heavy"), 1.0f, 0.42f, false},
		{TEXT("Demonic_Greataxe_Heavy"), 0.35f, 0.5f, false},
		{TEXT("Demonic_Greataxe_Movement"), 0.35f, 0.5f, false},
		{TEXT("Demonic_Greataxe_Ultimate"), 0.2f, 0.6f, true},
		{TEXT("Demonic_Greataxe_Support"), 0.0f, 0.6f, true},
	};
	for (const FWeaponHeat& Row : Rows)
	{
		if (SkillRow == FName(Row.SkillRow))
		{
			return &Row;
		}
	}
	return nullptr;
}

UStaticMeshComponent* FCataclysmSkillBodies::WeaponInTheHand(const ACharacter& Body)
{
	static const FName InTheHand(TEXT("RightHandWeapon"));
	TInlineComponentArray<UStaticMeshComponent*> All(&Body);
	UStaticMeshComponent** Found =
		All.FindByPredicate([](const UStaticMeshComponent* One) { return One->GetFName() == InTheHand && One->GetStaticMesh(); });
	return Found ? *Found : nullptr;
}

float FCataclysmSkillBodies::StrikingEndCm(const UStaticMeshComponent& Weapon)
{
	const FBox Whole = Weapon.GetStaticMesh() ? Weapon.GetStaticMesh()->GetBoundingBox() : FBox(ForceInit);
	// THE HAND IS WHERE THE WEAPON HANGS, and the end farther from it is the one that strikes.
	const double Hand = Weapon.GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z;
	return static_cast<float>(Whole.Max.Z - Hand > Hand - Whole.Min.Z ? Whole.Max.Z - Hand : Whole.Min.Z - Hand);
}

void FCataclysmSkillBodies::HeatWeapon(const ACharacter& Body, FName SkillRow, FName DamageType, float BlowInSeconds)
{
	const FWeaponHeat* Row = WeaponHeatOf(SkillRow);
	UStaticMeshComponent* Weapon = Row ? WeaponInTheHand(Body) : nullptr;
	UWorld* World = Body.GetWorld();
	UMaterialInterface* Material = Weapon && World ? FCataclysmReadyAssets::Get<UMaterialInterface>(WeaponHeatPath) : nullptr;
	if (!Material)
	{
		return;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());
	const float Blow = Now + FMath::Max(BlowInSeconds, 0.08f);
	UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Material, Weapon);
	CataclysmSkillBodiesFile::Colour(*Paint, DamageType);
	const float EndCm = StrikingEndCm(*Weapon);
	const double Hand = Weapon->GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z;
	Paint->SetScalarParameterValue(TEXT("EndZ"), static_cast<float>(Hand) + EndCm);
	Paint->SetScalarParameterValue(TEXT("HotCm"), FMath::Max(FMath::Abs(EndCm) * Row->Part, 1.0f));
	Paint->SetScalarParameterValue(TEXT("White"), Row->White);
	Paint->SetScalarParameterValue(TEXT("StartedAt"), Now);
	Paint->SetScalarParameterValue(TEXT("HottestAt"), Blow);
	Weapon->SetOverlayMaterial(Paint);
	if (Row->bForAsLongAsItLasts)
	{
		return;
	}
	Paint->SetScalarParameterValue(TEXT("CoolsAt"), Blow + 0.1f);
	FTimerHandle Gone;
	World->GetTimerManager().SetTimer(Gone, FTimerDelegate::CreateWeakLambda(Weapon, [Weapon, Paint]()
	{
		// UNLESS ANOTHER USE HAS HEATED IT AGAIN.
		if (Weapon->GetOverlayMaterial() == Paint)
		{
			Weapon->SetOverlayMaterial(nullptr);
		}
	}), Blow - Now + 0.1f + CoolsInSeconds, /*bLoop=*/false);
}

void FCataclysmSkillBodies::CoolWeapon(const ACharacter& Body)
{
	UStaticMeshComponent* Weapon = WeaponInTheHand(Body);
	UMaterialInstanceDynamic* Paint = Weapon ? Cast<UMaterialInstanceDynamic>(Weapon->GetOverlayMaterial()) : nullptr;
	UWorld* World = Body.GetWorld();
	if (!Paint || !World || Paint->Parent != FCataclysmReadyAssets::Find(WeaponHeatPath))
	{
		return;
	}
	Paint->SetScalarParameterValue(TEXT("CoolsAt"), static_cast<float>(World->GetTimeSeconds()));
	FTimerHandle Gone;
	World->GetTimerManager().SetTimer(Gone, FTimerDelegate::CreateWeakLambda(Weapon, [Weapon, Paint]()
	{
		if (Weapon->GetOverlayMaterial() == Paint)
		{
			Weapon->SetOverlayMaterial(nullptr);
		}
	}), CoolsInSeconds, /*bLoop=*/false);
}
