// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmWarPaint.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystemGlobals.h"
#include "AnimationRuntime.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ReferenceSkeleton.h"
#include "TimerManager.h"

namespace CataclysmWarPaintFile
{
	const FName StripeWhy(TEXT("War stripe"));
	const FName DentsWhy(TEXT("War dents"));
	const TCHAR* StripePath = TEXT("/Game/Effects/Materials/M_War_Stripe.M_War_Stripe");
	const TCHAR* DentsPath = TEXT("/Game/Effects/Materials/M_War_Dents.M_War_Dents");

	/** So long it takes to crumble after its end, as the material has it. */
	constexpr float CrumblesSeconds = 0.5f;

	void TakeOffWhenOver(UWorld& World, TWeakObjectPtr<UMeshComponent> Mesh, TWeakObjectPtr<UMaterialInstanceDynamic> Paint, const float Seconds)
	{
		FTimerHandle Once;
		World.GetTimerManager().SetTimer(Once, FTimerDelegate::CreateLambda([Mesh, Paint]()
		{
			// PUT ON AGAIN MEANWHILE, it ends later, and the later call has a timer of its own.
			if (Mesh.IsValid() && Paint.IsValid() && Mesh->GetWorld()
				&& Mesh->GetWorld()->GetTimeSeconds() + 0.02 >= Paint->K2_GetScalarParameterValue(TEXT("Ends")) + CrumblesSeconds)
			{
				UCataclysmBodyLayers::TakeOff(*Mesh, StripeWhy);
			}
		}), FMath::Max(Seconds, 0.01f), /*bLoop=*/false);
	}

	/** Looked at four times a second for as long as there are dents: whole again when the store is empty, or when something else is in that hand. */
	void TakeDentsOutWhenSpent(TWeakObjectPtr<const AActor> Bearer, TWeakObjectPtr<UStaticMeshComponent> Shield, TWeakObjectPtr<UStaticMesh> Model)
	{
		UWorld* World = Shield.IsValid() ? Shield->GetWorld() : nullptr;
		if (!World)
		{
			return;
		}
		FTimerHandle Once;
		World->GetTimerManager().SetTimer(Once, FTimerDelegate::CreateLambda([Bearer, Shield, Model]()
		{
			if (!Shield.IsValid())
			{
				return;
			}
			const UCataclysmAbilitySystemComponent* Its = Bearer.IsValid()
				? Cast<UCataclysmAbilitySystemComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Bearer.Get())) : nullptr;
			if (Its && Its->BlockedDamageForNextAttackStored() > 0.0f && Shield->GetStaticMesh() == Model.Get())
			{
				TakeDentsOutWhenSpent(Bearer, Shield, Model);
				return;
			}
			UCataclysmBodyLayers::TakeOff(*Shield, DentsWhy);
		}), 0.25f, /*bLoop=*/false);
	}
}

TOptional<FCataclysmWarPaint::FStripe> FCataclysmWarPaint::StripeFor(const FReferenceSkeleton& Bones)
{
	using EPart = ECataclysmBodyPart;
	const auto Find = [&Bones](EPart Part) { return Bones.FindBoneIndex(FCataclysmBodyBones::Find(Bones, Part)); };
	const int32 Left = Find(EPart::LeftUpperArm);
	const int32 Right = Find(EPart::RightUpperArm);
	const int32 Hips = Find(EPart::Hips);
	const int32 Chest = Find(EPart::Chest);
	if (Left == INDEX_NONE || Right == INDEX_NONE || Hips == INDEX_NONE)
	{
		return {};
	}
	TArray<FTransform> Whole;
	FAnimationRuntime::FillUpComponentSpaceTransforms(Bones, Bones.GetRefBonePose(), Whole);
	const FVector Shoulders = 0.5 * (Whole[Left].GetLocation() + Whole[Right].GetLocation());
	const double Half = 0.5 * FMath::Abs(Whole[Left].GetLocation().X - Whole[Right].GetLocation().X);
	FStripe Its;
	// THE PLAYER'S BODY: shoulders 19 cm from the middle, ONE NARROW STRIPE of 7 cm: as wide as a hand is it was a white patch on a small body.
	Its.Half = FMath::Max(Half, 6.0);
	Its.WideCm = FMath::Clamp(7.0 * Half / 19.0, 5.0, 22.0);
	Its.Middle = FMath::Lerp(Shoulders.Z, Whole[Hips].GetLocation().Z, 0.32);
	const FVector Trunk = Shoulders - Whole[Hips].GetLocation();
	if (Chest != INDEX_NONE && FMath::Abs(Trunk.Z) < 0.6 * Trunk.Size())
	{
		// ONE THAT GOES ON FOUR LEGS: along the back and down both sides of it, at the height of its backbone and over it. Its shoulders are lower, and
		// far narrower than its ribs.
		Its.Half = FMath::Max(1.3 * Half, 0.25 * Trunk.Size());
		Its.WideCm = FMath::Clamp(7.0 * Its.Half / 19.0, 7.0, 22.0);
		Its.Middle = Whole[Chest].GetLocation().Z;
	}
	return Its;
}

bool FCataclysmWarPaint::Stripe(const AActor& On, const float Seconds)
{
	using namespace CataclysmWarPaintFile;
	const ACharacter* Body = Cast<ACharacter>(&On);
	USkeletalMeshComponent* Mesh = Body ? Body->GetMesh() : nullptr;
	const USkeletalMesh* Model = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
	UWorld* World = On.GetWorld();
	if (!Model || !World || Seconds <= 0.0f)
	{
		return false;
	}
	const TOptional<FStripe> Its = StripeFor(Model->GetRefSkeleton());
	UMaterialInterface* Material = FCataclysmReadyAssets::Get<UMaterialInterface>(StripePath);
	if (!Its || !Material)
	{
		return false;
	}
	const bool bLiesThere = UCataclysmBodyLayers::Has(*Mesh, StripeWhy);
	UMaterialInstanceDynamic* Paint = UCataclysmBodyLayers::PutOn(*Mesh, *Material, StripeWhy);
	if (!Paint)
	{
		return false;
	}
	const float Now = World->GetTimeSeconds();
	const float Ends = bLiesThere ? FMath::Max(Paint->K2_GetScalarParameterValue(TEXT("Ends")), Now + Seconds) : Now + Seconds;
	if (!bLiesThere)
	{
		Paint->SetScalarParameterValue(TEXT("From"), Now);
		Paint->SetScalarParameterValue(TEXT("Middle"), Its->Middle);
		Paint->SetScalarParameterValue(TEXT("Half"), Its->Half);
		Paint->SetScalarParameterValue(TEXT("WideCm"), Its->WideCm);
	}
	Paint->SetScalarParameterValue(TEXT("Ends"), Ends);
	TakeOffWhenOver(*World, Mesh, Paint, Ends - Now + CrumblesSeconds);
	return true;
}

UStaticMeshComponent* FCataclysmWarPaint::ShieldOf(const AActor& Bearer)
{
	TInlineComponentArray<UStaticMeshComponent*> Carried(&Bearer);
	for (UStaticMeshComponent* One : Carried)
	{
		if (One->GetAttachSocketName() == UCataclysmWeaponMeshes::LeftHandSocket && One->GetStaticMesh() && One->IsVisible())
		{
			return One;
		}
	}
	return nullptr;
}

TOptional<FCataclysmWarPaint::FHeldShield> FCataclysmWarPaint::RealShieldOf(const AActor& Bearer)
{
	UStaticMeshComponent* const Held = ShieldOf(Bearer);
	const UCataclysmEquipmentComponent* const Worn = Bearer.FindComponentByClass<UCataclysmEquipmentComponent>();
	const UDataTable* const Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!Held || !Worn || !Bases)
	{
		return {};
	}
	// WHAT THE ITEM IS, and not the shape of its model: a crossbow is as broad as a shield.
	const FCataclysmItem* InRightHand = nullptr;
	const FCataclysmItem* InLeftHand = nullptr;
	ACataclysmPlayerCharacter::WeaponsInHands(Worn, InRightHand, InLeftHand);
	const FCataclysmItemBaseRow* const Base =
		InLeftHand ? Bases->FindRow<FCataclysmItemBaseRow>(InLeftHand->Base, TEXT("RealShieldOf"), /*bWarnIfRowMissing=*/false) : nullptr;
	if (!Base || !Base->WeaponType.Equals(TEXT("Shield"), ESearchCase::IgnoreCase))
	{
		return {};
	}
	const FBoxSphereBounds Bounds = Held->GetStaticMesh()->GetBounds();
	const FVector& Size = Bounds.BoxExtent;
	const int32 Thin = Size.X <= Size.Y && Size.X <= Size.Z ? 0 : Size.Y <= Size.Z ? 1 : 2;
	const int32 Ways[] = {(Thin + 1) % 3, (Thin + 2) % 3};
	FHeldShield Its;
	Its.On = Held;
	FVector Half[2] = {FVector::ZeroVector, FVector::ZeroVector};
	Half[0][Ways[0]] = Size[Ways[0]];
	Half[1][Ways[1]] = Size[Ways[1]];
	Its.Middle = Held->GetComponentTransform().TransformPosition(Bounds.Origin);
	Its.Across = Held->GetComponentTransform().TransformVector(Half[0]);
	Its.Up = Held->GetComponentTransform().TransformVector(Half[1]);
	return Its;
}

int32 FCataclysmWarPaint::Dent(const AActor& Bearer)
{
	using namespace CataclysmWarPaintFile;
	UStaticMeshComponent* Shield = ShieldOf(Bearer);
	UMaterialInterface* Material = FCataclysmReadyAssets::Get<UMaterialInterface>(DentsPath);
	if (!Shield || !Material)
	{
		return 0;
	}
	const bool bDentedBefore = UCataclysmBodyLayers::Has(*Shield, DentsWhy);
	UMaterialInstanceDynamic* Paint = UCataclysmBodyLayers::PutOn(*Shield, *Material, DentsWhy);
	if (!Paint)
	{
		return 0;
	}
	const int32 Has = FMath::Min((bDentedBefore ? FMath::RoundToInt32(Paint->K2_GetScalarParameterValue(TEXT("Dents"))) : 0) + 1, MostDents);
	// A SHIELD IS FLAT: its thinnest side is the way it faces, whatever way its model was made.
	const FBoxSphereBounds Bounds = Shield->GetStaticMesh()->GetBounds();
	const FVector Size = Bounds.BoxExtent;
	const int32 Thin = Size.X <= Size.Y && Size.X <= Size.Z ? 0 : Size.Y <= Size.Z ? 1 : 2;
	FVector Across = FVector::ZeroVector, Up = FVector::ZeroVector;
	Across[(Thin + 1) % 3] = 1.0;
	Up[(Thin + 2) % 3] = 1.0;
	Paint->SetVectorParameterValue(TEXT("Middle"), FLinearColor(Bounds.Origin));
	Paint->SetVectorParameterValue(TEXT("Across"), FLinearColor(Across));
	Paint->SetVectorParameterValue(TEXT("Up"), FLinearColor(Up));
	Paint->SetScalarParameterValue(TEXT("Wide"), Size[(Thin + 1) % 3]);
	Paint->SetScalarParameterValue(TEXT("High"), Size[(Thin + 2) % 3]);
	Paint->SetScalarParameterValue(TEXT("Dents"), Has);
	if (!bDentedBefore)
	{
		TakeDentsOutWhenSpent(&Bearer, Shield, Shield->GetStaticMesh());
	}
	return Has;
}

FString FCataclysmWarPaint::DentsFile()
{
	return CataclysmWarPaintFile::DentsPath;
}

FString FCataclysmWarPaint::StripeFile()
{
	return CataclysmWarPaintFile::StripePath;
}
