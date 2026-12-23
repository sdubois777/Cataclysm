// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathSign.h"

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

const FName FCataclysmDeathSigns::OnTheBody(TEXT("DeathOnTheBody"));
const TCHAR* const FCataclysmDeathSigns::BodyMaterial = TEXT("/Game/Effects/Materials/M_Death_Body.M_Death_Body");

namespace CataclysmDeathSignFile
{
	struct FFiles
	{
		const TCHAR* Model;
		const TCHAR* Material;
	};

	/** In the order of `ECataclysmDeathSign`. */
	constexpr FFiles Files[] = {
		{TEXT("/Game/Effects/Meshes/SM_Death_Bones.SM_Death_Bones"), TEXT("/Game/Effects/Materials/M_Death_Bones.M_Death_Bones")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Linen.SM_Death_Linen"), TEXT("/Game/Effects/Materials/M_Death_Linen.M_Death_Linen")},
	};
	static_assert(UE_ARRAY_COUNT(Files) == static_cast<int32>(ECataclysmDeathSign::Count));

	/** A time that never comes. */
	constexpr float Never = 1.0e9f;

	/** The body's numbers, by the names the material gives them. */
	const FName Bottom(TEXT("Bottom"));
	const FName Tall(TEXT("Tall"));
	const FName RimeWas(TEXT("RimeWas"));
	const FName RimeTo(TEXT("RimeTo"));
	const FName RimeFrom(TEXT("RimeFrom"));
	const FName RimeEnds(TEXT("RimeEnds"));
	const FName RotCm(TEXT("RotCm"));
	const FName RotFrom(TEXT("RotFrom"));
	const FName RotEnds(TEXT("RotEnds"));
	const FName Wound(TEXT("Wound"));

	float NowIn(const USkeletalMeshComponent& Body)
	{
		return Body.GetWorld() ? static_cast<float>(Body.GetWorld()->GetTimeSeconds()) : 0.0f;
	}

	/** The layer with both on this body, told how tall the body is when it is new. Null when the material is not here yet. */
	UMaterialInstanceDynamic* LayerOn(USkeletalMeshComponent& Body)
	{
		UMaterialInterface* Material = FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmDeathSigns::BodyMaterial);
		const USkeletalMesh* Model = Body.GetSkeletalMeshAsset();
		if (!Material || !Model)
		{
			return nullptr;
		}
		const bool bNew = !UCataclysmBodyLayers::Has(Body, FCataclysmDeathSigns::OnTheBody);
		UMaterialInstanceDynamic* Layer = UCataclysmBodyLayers::PutOn(Body, *Material, FCataclysmDeathSigns::OnTheBody);
		if (Layer && bNew)
		{
			// AS THE MODEL WAS MADE, before its bones move it: that is what the material measures on.
			const FBox Made = Model->GetImportedBounds().GetBox();
			Layer->SetScalarParameterValue(Bottom, static_cast<float>(Made.Min.Z));
			Layer->SetScalarParameterValue(Tall, static_cast<float>(Made.GetSize().Z));
		}
		return Layer;
	}

	/** Takes the layer off once neither is seen any more, and asks again then when one still is. READ FROM THE LAYER THAT LIES THERE NOW, because
	 *  the one an earlier question was about may be gone and another there; reading it also makes it count as put on last. */
	void TakeOffWhenBothAreGone(USkeletalMeshComponent& Body)
	{
		UWorld* World = Body.GetWorld();
		if (!World || !UCataclysmBodyLayers::Has(Body, FCataclysmDeathSigns::OnTheBody))
		{
			return;
		}
		UMaterialInstanceDynamic* Layer = LayerOn(Body);
		if (!Layer)
		{
			return;
		}
		const float RimeGone = Layer->K2_GetScalarParameterValue(RimeTo) > 0.0f
			? Layer->K2_GetScalarParameterValue(RimeEnds) + FCataclysmDeathSigns::RimeGoesSeconds
			: 0.0f;
		const float RotGone = Layer->K2_GetScalarParameterValue(RotCm) > 0.0f
			? Layer->K2_GetScalarParameterValue(RotEnds) + FCataclysmDeathSigns::RotGoesSeconds
			: 0.0f;
		const float Gone = FMath::Max(RimeGone, RotGone);
		const float Left = Gone - NowIn(Body);
		if (Left <= 0.0f)
		{
			UCataclysmBodyLayers::TakeOff(Body, FCataclysmDeathSigns::OnTheBody);
			return;
		}
		// ONE THAT STAYS UNTIL IT IS ENDED is asked about again when it is.
		if (Gone < Never)
		{
			FTimerHandle Then;
			World->GetTimerManager().SetTimer(Then, FTimerDelegate::CreateWeakLambda(&Body, [&Body] { TakeOffWhenBothAreGone(Body); }),
											  Left + 0.01f, /*bLoop=*/false);
		}
	}

	/** Lets one of the two end now, unless it is ending or was never there. */
	void EndNow(USkeletalMeshComponent& Body, FName Shown, FName Ends)
	{
		if (!UCataclysmBodyLayers::Has(Body, FCataclysmDeathSigns::OnTheBody))
		{
			return;
		}
		UMaterialInstanceDynamic* Layer = LayerOn(Body);
		const float Now = NowIn(Body);
		if (Layer && Layer->K2_GetScalarParameterValue(Shown) > 0.0f && Layer->K2_GetScalarParameterValue(Ends) > Now)
		{
			Layer->SetScalarParameterValue(Ends, Now);
			TakeOffWhenBothAreGone(Body);
		}
	}

	/** A place in the world on the model as it was made: with the nearest bone, wherever that is now. */
	FVector OnTheModel(const USkeletalMeshComponent& Body, const FVector& At)
	{
		const FName Bone = Body.FindClosestBone(At);
		const int32 Index = Body.GetBoneIndex(Bone);
		if (Index == INDEX_NONE)
		{
			return Body.GetComponentTransform().InverseTransformPosition(At);
		}
		const FVector FromTheBone = Body.GetBoneTransform(Bone).InverseTransformPosition(At);
		return FAnimationRuntime::GetComponentSpaceTransformRefPose(Body.GetSkeletalMeshAsset()->GetRefSkeleton(), Index)
			.TransformPosition(FromTheBone);
	}
}

const TCHAR* FCataclysmDeathSigns::ModelOf(ECataclysmDeathSign Sign)
{
	return Sign < ECataclysmDeathSign::Count ? CataclysmDeathSignFile::Files[static_cast<int32>(Sign)].Model : nullptr;
}

TArray<FString> FCataclysmDeathSigns::FilesOf(TConstArrayView<ECataclysmDeathSign> Signs)
{
	TArray<FString> Files;
	for (const ECataclysmDeathSign Sign : Signs)
	{
		if (const TCHAR* Model = ModelOf(Sign))
		{
			Files.AddUnique(Model);
			Files.AddUnique(CataclysmDeathSignFile::Files[static_cast<int32>(Sign)].Material);
		}
	}
	return Files;
}

ACataclysmModelLook* FCataclysmDeathSigns::Show(const AActor& User, TConstArrayView<FCataclysmDeathSignAsk> Asks,
												const FCataclysmModelHold& Holds)
{
	using namespace CataclysmDeathSignFile;
	TArray<FCataclysmModelPiece> Pieces;
	for (const FCataclysmDeathSignAsk& Ask : Asks)
	{
		if (!ModelOf(Ask.Sign))
		{
			continue;
		}
		FCataclysmModelPiece& Piece = Pieces.AddDefaulted_GetRef();
		Piece.Model = Files[static_cast<int32>(Ask.Sign)].Model;
		Piece.Material = Files[static_cast<int32>(Ask.Sign)].Material;
		Piece.LateSeconds = Ask.LateSeconds;
		Piece.Seconds = Ask.Seconds;
		Piece.SizeCm = Ask.SizeCm;
		Piece.SeeThrough = Ask.SeeThrough;
		const FVector Way = Ask.Toward - Ask.At;
		if (Ask.Sign == ECataclysmDeathSign::Bones)
		{
			// LEVEL ALONG THE FLOOR, wherever the two places stand over it.
			Piece.Stands = FTransform(Way.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), Ask.At);
			Piece.OverTheFloorCm = 0.0f;
			Piece.LengthCm = static_cast<float>(Way.Size2D());
			Piece.Bend = Ask.HighCm;
			// AS HIGH AS A BODY'S KNEE OR HIGHER they stand there as a body does.
			Piece.bCastsShadow = Ask.HighCm >= 50.0f;
		}
		else
		{
			// ALONG THE ARM. The strips hang to the world's floor by themselves.
			Piece.Stands = FTransform(Way.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), Ask.At);
			Piece.LengthCm = Ask.LengthCm;
		}
	}
	return ACataclysmModelLook::Show(User, Pieces, Holds);
}

TArray<ACataclysmModelLook*> FCataclysmDeathSigns::LinenOnTheArmsOf(const AActor& User, const ACharacter& Enemy, float Seconds)
{
	TArray<ACataclysmModelLook*> Made;
	const float High = Enemy.GetSimpleCollisionHalfHeight() * 2.0f;
	FCataclysmDeathSignAsk Ask;
	Ask.Sign = ECataclysmDeathSign::Linen;
	Ask.Seconds = Seconds;
	// FOR A BODY 180 CM HIGH strips 60 cm long and 10 wide.
	Ask.LengthCm = High / 3.0f;
	Ask.SizeCm = High / 18.0f;
	USkeletalMeshComponent* Body = Enemy.GetMesh();
	for (const bool bLeft : {true, false})
	{
		const FName Elbow(bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r"));
		const FName Hand(bLeft ? TEXT("hand_l") : TEXT("hand_r"));
		FCataclysmModelHold Holds;
		if (Body && Body->GetBoneIndex(Elbow) != INDEX_NONE && Body->GetBoneIndex(Hand) != INDEX_NONE)
		{
			Ask.Toward = Body->GetBoneLocation(Hand);
			Ask.At = (Body->GetBoneLocation(Elbow) + Ask.Toward) * 0.5;
			Holds = {Body, Elbow};
		}
		else
		{
			Ask.At = Enemy.GetActorLocation() + FVector(0.0, 0.0, High * 0.12)
				+ Enemy.GetActorRightVector() * Enemy.GetSimpleCollisionRadius() * (bLeft ? -0.9 : 0.9);
			Ask.Toward = Ask.At + Enemy.GetActorForwardVector();
			Holds = {Enemy.GetRootComponent()};
		}
		// IT LETS GO OF THE ARM as it ends, and falls where it hung.
		Holds.bStaysWhereItEnds = true;
		if (ACataclysmModelLook* One = Show(User, MakeArrayView(&Ask, 1), Holds))
		{
			Made.Add(One);
		}
	}
	return Made;
}

float FCataclysmDeathSigns::RimeFor(float SlowPercent)
{
	return SlowPercent <= 0.0f ? 0.0f : SlowPercent < 30.0f ? 0.08f : SlowPercent < 50.0f ? 0.28f : 0.52f;
}

void FCataclysmDeathSigns::Rime(USkeletalMeshComponent& Body, float Share, float Seconds)
{
	using namespace CataclysmDeathSignFile;
	UMaterialInstanceDynamic* Layer = Share > 0.0f ? LayerOn(Body) : nullptr;
	if (!Layer)
	{
		return;
	}
	const float Now = NowIn(Body);
	float Reaches = 0.0f;
	if (Layer->K2_GetScalarParameterValue(RimeTo) > 0.0f && Layer->K2_GetScalarParameterValue(RimeEnds) > Now)
	{
		// FROM WHERE IT IS NOW, also in the middle of its climb.
		const float Left = 1.0f - FMath::Clamp((Now - Layer->K2_GetScalarParameterValue(RimeFrom)) / RimeClimbsSeconds, 0.0f, 1.0f);
		Reaches = FMath::Lerp(Layer->K2_GetScalarParameterValue(RimeWas), Layer->K2_GetScalarParameterValue(RimeTo), 1.0f - Left * Left);
	}
	Layer->SetScalarParameterValue(RimeWas, Reaches);
	Layer->SetScalarParameterValue(RimeTo, Share);
	Layer->SetScalarParameterValue(RimeFrom, Now);
	Layer->SetScalarParameterValue(RimeEnds, Seconds > 0.0f ? Now + Seconds : Never);
	TakeOffWhenBothAreGone(Body);
}

void FCataclysmDeathSigns::EndRime(USkeletalMeshComponent& Body)
{
	CataclysmDeathSignFile::EndNow(Body, CataclysmDeathSignFile::RimeTo, CataclysmDeathSignFile::RimeEnds);
}

void FCataclysmDeathSigns::Rot(USkeletalMeshComponent& Body, const FVector& WoundAt, float ReachesCm, float Seconds)
{
	using namespace CataclysmDeathSignFile;
	UMaterialInstanceDynamic* Layer = ReachesCm > 0.0f ? LayerOn(Body) : nullptr;
	if (!Layer)
	{
		return;
	}
	const float Now = NowIn(Body);
	Layer->SetVectorParameterValue(Wound, FLinearColor(OnTheModel(Body, WoundAt)));
	// IN THE MODEL'S OWN CENTIMETRES, which a scaled creature draws larger or smaller.
	Layer->SetScalarParameterValue(RotCm, ReachesCm / FMath::Max(static_cast<float>(Body.GetComponentScale().Z), 0.01f));
	Layer->SetScalarParameterValue(RotFrom, Now);
	Layer->SetScalarParameterValue(RotEnds, Seconds > 0.0f ? Now + Seconds : Never);
	TakeOffWhenBothAreGone(Body);
}

void FCataclysmDeathSigns::EndRot(USkeletalMeshComponent& Body)
{
	CataclysmDeathSignFile::EndNow(Body, CataclysmDeathSignFile::RotCm, CataclysmDeathSignFile::RotEnds);
}
