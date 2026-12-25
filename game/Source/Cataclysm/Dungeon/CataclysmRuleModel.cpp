// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmRuleModel.h"

#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AnimationRuntime.h"
#include "Cataclysm.h"
#include "Character/CataclysmBodyBones.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmPlacedThingLook.h"
#include "Dungeon/CataclysmPlacedThingRoom.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

namespace CataclysmRuleModelFile
{
	const FName CarriedTag(TEXT("CataclysmCarriedPart"));

	/** How far its upper edge leans out from the body, so that the camera above sees its face, and how far up it sits. */
	constexpr double LeansUp = 0.55;
	constexpr double UpTheBack = 0.06;
	/** How far behind the chest bone a back is, in the body's radius. */
	constexpr double BehindTheChest = 0.5;

	/** The Sentinel's gun, along from its bone to its mouth, and out from its middle. */
	const FName GunBone(TEXT("gun"));
	const FName GunsMouth(TEXT("Muzzle"));
	constexpr double AlongTheGunCm = 30.0;
	constexpr double OverTheGunCm = 32.0;

	/** Its broad edge toward `Broad` and its top toward `Face`: from the file's zero to its middle becomes `Broad`. */
	FQuat TurnedTo(const FVector& Broad, const FVector& Face, const FVector& Middle)
	{
		return FRotationMatrix::MakeFromXZ(Broad, Face).ToQuat() * FQuat(FVector::UpVector, -FMath::Atan2(Middle.Y, Middle.X));
	}

	/**
	 * Where it lies on the gun, from the gun's bone; nothing on a body without one. FROM THE BODY'S FILE and not from how it
	 * stands now, so that it is the same whatever the tail does. In the file the tail lies straight behind it: arched over the
	 * back, as in all it does standing, the gun's lower side is on top.
	 */
	TOptional<FTransform> OnTheGun(const USkeletalMeshComponent* Skin, const FVector& Middle, double Size)
	{
		const USkeletalMesh* Body = Skin ? Skin->GetSkeletalMeshAsset() : nullptr;
		if (!Body)
		{
			return {};
		}
		const FReferenceSkeleton& Bones = Body->GetRefSkeleton();
		const int32 Gun = Bones.FindBoneIndex(GunBone);
		const int32 Mouth = Bones.FindBoneIndex(GunsMouth);
		if (Gun == INDEX_NONE || Mouth == INDEX_NONE)
		{
			return {};
		}
		const FTransform At = FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Gun);
		const FVector Along = (FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Mouth).GetLocation() - At.GetLocation())
								  .GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		const FVector Out = -(FVector::UpVector - Along * Along.Z).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
		const FQuat Turned = TurnedTo(Along, Out, Middle);
		const FVector Where = At.GetLocation() + Along * AlongTheGunCm + Out * OverTheGunCm - Turned.RotateVector(Middle * Size);
		return FTransform(Turned, Where, FVector(Size)).GetRelativeTransform(At);
	}
}

ACataclysmRuleModel::ACataclysmRuleModel()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ACataclysmRuleModel* ACataclysmRuleModel::Place(UWorld& World, FName Rule, const FVector& Where, bool bSolid,
												TOptional<float> YawDegrees)
{
	const FCataclysmPlacedRow Row = FCataclysmPlacedThings::OfRule(Rule);
	if (!Row.IsValid() || !Row->HasItsModels())
	{
		return nullptr;
	}
	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmRuleModel* Model = World.SpawnActor<ACataclysmRuleModel>(Where, FRotator::ZeroRotator, Always);
	if (!Model)
	{
		return nullptr;
	}
	Model->RuleKey = Rule;
	Model->Look = UCataclysmPlacedThingLook::PutOn(*Model, Row, /*FloorBelowCm=*/0.0f);
	if (!Model->Look)
	{
		Model->Destroy();
		return nullptr;
	}
	if (YawDegrees.IsSet())
	{
		Model->Look->SetRelativeRotation(FRotator(0.0f, YawDegrees.GetValue(), 0.0f));
	}
	if (bSolid && FCataclysmPlacedThingRoom::TakeRoom(*Model, *Model->Look))
	{
		Model->Body = FCataclysmPlacedThingRoom::GiveBody(*Model, *Row);
	}
	return Model;
}

UStaticMeshComponent* ACataclysmRuleModel::OnTheBackOf(const AActor& Who)
{
	return Who.FindComponentByTag<UStaticMeshComponent>(CataclysmRuleModelFile::CarriedTag);
}

void ACataclysmRuleModel::TakeOffTheBack(AActor& Who)
{
	if (UStaticMeshComponent* Carried = OnTheBackOf(Who))
	{
		Carried->DestroyComponent();
	}
}

void ACataclysmRuleModel::PutOnTheBack(AActor& Who, const FString& Model, const FVector& Middle)
{
	using namespace CataclysmRuleModelFile;

	if (OnTheBackOf(Who))
	{
		return;
	}
	UStaticMesh* Mesh = FCataclysmReadyAssets::Get<UStaticMesh>(*Model);
	if (!Mesh)
	{
		// ASKED FOR AGAIN ON THE NEXT BEAT.
		FCataclysmReadyAssets::LoadAhead({Model}, /*bWait=*/false);
		return;
	}

	float RadiusCm = 0.0f;
	float HalfCm = 0.0f;
	Who.GetSimpleCollisionCylinder(RadiusCm, HalfCm);
	const double High = FMath::Max(2.0 * HalfCm, 60.0);
	const FVector Ahead = Who.GetActorForwardVector().GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);

	const ACharacter* Character = Cast<ACharacter>(&Who);
	USkeletalMeshComponent* Skin = Character ? Character->GetMesh() : nullptr;
	const FName Chest = FCataclysmBodyBones::Find(Skin, ECataclysmBodyPart::Chest);
	const FName Hips = FCataclysmBodyBones::Find(Skin, ECataclysmBodyPart::Hips);
	const bool bBones = !Chest.IsNone() && !Hips.IsNone();
	if (!bBones)
	{
		UE_LOG(LogCataclysm, Warning, TEXT("%s has no chest or no hips that FCataclysmBodyBones knows; what it bears does not move with its back."),
			   *Who.GetClass()->GetName());
	}
	const FVector ChestAt = bBones ? Skin->GetSocketLocation(Chest)
								   : Who.GetActorLocation() + FVector(0.0, 0.0, 0.45 * HalfCm);
	// UPRIGHT IT IS ON THE BACK, on four legs it is on top: whatever of "behind and above" is not along the spine.
	const FVector Spine = bBones ? (ChestAt - Skin->GetSocketLocation(Hips)).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector)
								 : FVector::UpVector;
	const FVector Wanted = FVector::UpVector * 0.6 - Ahead;
	const FVector Back = (Wanted - Spine * (Wanted | Spine)).GetSafeNormal(UE_SMALL_NUMBER, -Ahead);
	const FVector Face = (Back + FVector::UpVector * LeansUp).GetSafeNormal();
	const FVector Broad = (Spine - Face * (Spine | Face)).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);

	const double Size = OnABackShare * FMath::Clamp(High / OnABackForHeightCm, 0.6, 1.6);
	// ITS BROAD EDGE UP THE BACK, and its top the side one sees.
	const FQuat Turned = TurnedTo(Broad, Face, Middle);
	const FVector At = ChestAt + Back * (BehindTheChest * RadiusCm) + Spine * (UpTheBack * High)
		- Turned.RotateVector(Middle * Size);

	UStaticMeshComponent* Carried = NewObject<UStaticMeshComponent>(&Who);
	Carried->ComponentTags.Add(CarriedTag);
	Carried->SetStaticMesh(Mesh);
	Carried->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Carried->SetGenerateOverlapEvents(false);
	Carried->SetCanEverAffectNavigation(false);
	Carried->SetReceivesDecals(false);
	Carried->SetCustomPrimitiveDataFloat(UCataclysmPlacedThingLook::LifeDataIndex, 1.0f);
	if (const TOptional<FTransform> OnGun = OnTheGun(Skin, Middle, OnABackShare); OnGun.IsSet())
	{
		Carried->SetupAttachment(Skin, GunBone);
		Carried->SetRelativeTransform(OnGun.GetValue());
	}
	else
	{
		Carried->SetWorldTransform(FTransform(Turned, At, FVector(Size)));
		Carried->AttachToComponent(bBones ? static_cast<USceneComponent*>(Skin) : Who.GetRootComponent(),
								   FAttachmentTransformRules::KeepWorldTransform, bBones ? Chest : NAME_None);
	}
	Carried->RegisterComponent();
}
