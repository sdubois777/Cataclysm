// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmVoidSlime.h"

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

namespace CataclysmVoidSlimeFile
{
	using EMoment = ECataclysmVisualMoment;

	/** The hand and half of the forearm, nearly the whole of it, and more than the whole body. */
	constexpr float HandCm = 26.0f;
	constexpr float ForearmCm = 36.0f;
	constexpr float WholeBodyCm = 170.0f;

	/** Long after any game: it stays until it is told otherwise. */
	constexpr float Never = 1.0e9f;

	constexpr FCataclysmVoidSlimeRow Rows[] = {
		// APPETITE: both hands are black for as long as it lasts.
		{TEXT("Void_Fist_Support"), EMoment::While, HandCm, HandCm, 0.0f},
		// BECKON: the forearm itself becomes the arm that shoots out.
		{TEXT("Void_Fist_Heavy"), EMoment::Way, ForearmCm, 0.0f, 0.8f},
		{TEXT("Void_Fist_Ultimate"), EMoment::Way, ForearmCm, HandCm, 0.8f},
		// RIP AWAY: the strip crawls up the arm and sinks in.
		{TEXT("Void_Fist_Special"), EMoment::Hit, ForearmCm, 0.0f, 0.9f},
		// POUNCE: over the whole body as it leaps, and gone as it lands.
		{TEXT("Void_Fist_Movement"), EMoment::Leave, WholeBodyCm, WholeBodyCm, 0.4f},
		// FALL INWARD: the same, for the whole of a longer way, and a little of it as the drop opens on the floor.
		{TEXT("Void_Greatsword_Movement"), EMoment::Leave, WholeBodyCm, WholeBodyCm, 0.65f},
	};

	USkeletalMeshComponent* BodyOf(const AActor& User)
	{
		const ACharacter* Character = Cast<ACharacter>(&User);
		USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
		return Mesh && Mesh->GetSkeletalMeshAsset() ? Mesh : nullptr;
	}

	/** Where this bone is in the model as it was made, or nothing when it has none. */
	TOptional<FVector> MadeAt(const USkeletalMeshComponent& Mesh, FName Bone)
	{
		const FReferenceSkeleton& Bones = Mesh.GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 Index = Bones.FindBoneIndex(Bone);
		return Index != INDEX_NONE ? TOptional<FVector>(FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Index).GetLocation()) : TOptional<FVector>();
	}

	/** It draws back at this time of the world and is then taken off, unless it was laid on again. */
	void EndAt(USkeletalMeshComponent& Mesh, const FCataclysmLayerPaint& Paint, FName Why, float At)
	{
		Paint.SetScalarParameterValue(ACataclysmModelLook::ClosesAt, At);
		UWorld* World = Mesh.GetWorld();
		const float After = At + FCataclysmVoidSlime::GoesSeconds - static_cast<float>(World->GetTimeSeconds());
		FTimerHandle Gone;
		World->GetTimerManager().SetTimer(Gone, FTimerDelegate::CreateWeakLambda(&Mesh, [Body = TWeakObjectPtr<USkeletalMeshComponent>(&Mesh), Paint, Why, At]
		{
			// THE LAYER BY ITS NAME: laid on again meanwhile, it ends later, and that call has a timer of its own.
			USkeletalMeshComponent* const Its = Body.Get();
			if (Its && Paint && Paint.K2_GetScalarParameterValue(ACataclysmModelLook::ClosesAt) <= At)
			{
				UCataclysmBodyLayers::TakeOff(*Its, Why);
			}
		}), FMath::Max(After, 0.001f), /*bLoop=*/false);
	}
}

const TCHAR* const FCataclysmVoidSlime::Material = TEXT("/Game/Effects/Materials/M_Void_Slime.M_Void_Slime");

TConstArrayView<FCataclysmVoidSlimeRow> FCataclysmVoidSlime::Rows()
{
	return CataclysmVoidSlimeFile::Rows;
}

const FCataclysmVoidSlimeRow* FCataclysmVoidSlime::RowOf(FName SkillRow, ECataclysmVisualMoment Moment)
{
	return Rows().FindByPredicate([&](const FCataclysmVoidSlimeRow& One) { return One.Moment == Moment && SkillRow == FName(One.SkillRow); });
}

bool FCataclysmVoidSlime::Cover(const AActor& User, FName SkillRow, ECataclysmVisualMoment Moment, bool bLeft)
{
	using namespace CataclysmVoidSlimeFile;
	const FCataclysmVoidSlimeRow* Row = RowOf(SkillRow, Moment);
	USkeletalMeshComponent* Mesh = Row ? BodyOf(User) : nullptr;
	UMaterialInterface* Slime = Mesh && Mesh->GetWorld() ? FCataclysmReadyAssets::Get<UMaterialInterface>(Material) : nullptr;
	const TOptional<FVector> Right = Slime ? MadeAt(*Mesh, TEXT("hand_r")) : TOptional<FVector>();
	const TOptional<FVector> Left = Slime ? MadeAt(*Mesh, TEXT("hand_l")) : TOptional<FVector>();
	if (!Right || !Left)
	{
		return false;
	}
	// USED AGAIN WHILE IT IS STILL THERE it stays, and does not come out of the wrists a second time.
	const bool bThere = UCataclysmBodyLayers::Has(*Mesh, SkillRow);
	const FCataclysmLayerPaint Paint = UCataclysmBodyLayers::PutOn(*Mesh, *Slime, SkillRow);
	if (!Paint)
	{
		return false;
	}
	const float Now = static_cast<float>(Mesh->GetWorld()->GetTimeSeconds());
	if (!bThere)
	{
		Paint.SetScalarParameterValue(ACataclysmModelLook::BornAt, Now);
	}
	Paint.SetVectorParameterValue(TEXT("HandR"), FLinearColor(*Right));
	Paint.SetVectorParameterValue(TEXT("HandL"), FLinearColor(*Left));
	Paint.SetScalarParameterValue(TEXT("ReachR"), bLeft ? Row->OtherCm : Row->StrikingCm);
	Paint.SetScalarParameterValue(TEXT("ReachL"), bLeft ? Row->StrikingCm : Row->OtherCm);
	FLinearColor Primary;
	FLinearColor Secondary;
	if (UCataclysmElementVisuals::ColoursFor(FName(TEXT("Void")), Primary, Secondary))
	{
		Paint.SetVectorParameterValue(TEXT("Violet"), Primary);
	}
	if (Row->Seconds > 0.0f)
	{
		EndAt(*Mesh, Paint, SkillRow, Now + Row->Seconds);
	}
	else
	{
		Paint.SetScalarParameterValue(ACataclysmModelLook::ClosesAt, Never);
	}
	return true;
}

bool FCataclysmVoidSlime::CoverAll(USkeletalMeshComponent& Body, FName Why)
{
	using namespace CataclysmVoidSlimeFile;
	UMaterialInterface* const Slime = Body.GetWorld() && Body.GetSkeletalMeshAsset() ? FCataclysmReadyAssets::Get<UMaterialInterface>(Material) : nullptr;
	const FCataclysmLayerPaint Paint = Slime ? UCataclysmBodyLayers::PutOn(Body, *Slime, Why) : FCataclysmLayerPaint();
	if (!Paint)
	{
		return false;
	}
	// IT HAS COME OUT LONG AGO, and every place of the body is within its reach: also of one without hands, or of a giant.
	const float WholeOfItCm = FMath::Max(WholeBodyCm, 2.0f * static_cast<float>(Body.GetSkeletalMeshAsset()->GetBounds().SphereRadius));
	Paint.SetScalarParameterValue(ACataclysmModelLook::BornAt, static_cast<float>(Body.GetWorld()->GetTimeSeconds()) - 10.0f);
	Paint.SetScalarParameterValue(ACataclysmModelLook::ClosesAt, Never);
	Paint.SetVectorParameterValue(TEXT("HandR"), FLinearColor(MadeAt(Body, TEXT("hand_r")).Get(FVector::ZeroVector)));
	Paint.SetVectorParameterValue(TEXT("HandL"), FLinearColor(MadeAt(Body, TEXT("hand_l")).Get(FVector::ZeroVector)));
	Paint.SetScalarParameterValue(TEXT("ReachR"), WholeOfItCm);
	Paint.SetScalarParameterValue(TEXT("ReachL"), WholeOfItCm);
	FLinearColor Primary;
	FLinearColor Secondary;
	if (UCataclysmElementVisuals::ColoursFor(FName(TEXT("Void")), Primary, Secondary))
	{
		Paint.SetVectorParameterValue(TEXT("Violet"), Primary);
	}
	return true;
}

void FCataclysmVoidSlime::Uncover(const AActor& User, FName SkillRow)
{
	using namespace CataclysmVoidSlimeFile;
	USkeletalMeshComponent* Mesh = BodyOf(User);
	UMaterialInterface* Slime = Mesh && Mesh->GetWorld() && UCataclysmBodyLayers::Has(*Mesh, SkillRow) ? FCataclysmReadyAssets::Get<UMaterialInterface>(Material) : nullptr;
	// THE LAYER THAT IS THERE is given back.
	if (const FCataclysmLayerPaint Paint = Slime ? UCataclysmBodyLayers::PutOn(*Mesh, *Slime, SkillRow) : FCataclysmLayerPaint())
	{
		EndAt(*Mesh, Paint, SkillRow, static_cast<float>(Mesh->GetWorld()->GetTimeSeconds()));
	}
}
