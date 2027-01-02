// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmAbominationLight.h"

#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

namespace CataclysmAbominationLight
{
	const FName ChestName(TEXT("AbominationChestLight"));
	const FName EyesName(TEXT("AbominationEyesLight"));
	/** The pale green of its eyes (`tools/models/abomination_import.py`, PALE). */
	const FLinearColor Pale(0.55f, 1.0f, 0.66f);

	UPointLightComponent* Find(const USkeletalMeshComponent& Body, const FName& Name)
	{
		for (USceneComponent* const Child : Body.GetAttachChildren())
		{
			if (UPointLightComponent* const Light = Cast<UPointLightComponent>(Child); Light && Light->GetFName() == Name)
			{
				return Light;
			}
		}
		return nullptr;
	}

	bool Hang(USkeletalMeshComponent& Body, const FName& Name, const TCHAR* Socket, const FVector& From, float Candelas, float ReachCm)
	{
		if (Find(Body, Name))
		{
			return true;
		}
		AActor* const Owner = Body.GetOwner();
		if (!Owner || !Body.DoesSocketExist(FName(Socket)))
		{
			return false;
		}
		UPointLightComponent* const Light = NewObject<UPointLightComponent>(Owner, Name);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetupAttachment(&Body, FName(Socket));
		Light->SetRelativeLocation(From);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(Candelas);
		Light->SetLightColor(Pale);
		Light->SetAttenuationRadius(ReachCm);
		Light->SetCastShadows(false);
		Light->RegisterComponent();
		return true;
	}
}

int32 FCataclysmAbominationLight::Put(USkeletalMeshComponent& Body)
{
	using namespace CataclysmAbominationLight;
	// THE EYES' LIGHT hangs on the left eye and stands half way to the right one, which is as far again on the other side of the head's middle.
	const FVector Between = Body.DoesSocketExist(TEXT("eye_r"))
		? Body.GetSocketTransform(TEXT("eye_l")).InverseTransformPosition(Body.GetSocketLocation(TEXT("eye_r"))) / 2.0
		: FVector::ZeroVector;
	return (Hang(Body, ChestName, TEXT("chest_light"), FVector::ZeroVector, ChestCandelas, ChestReachCm) ? 1 : 0)
		+ (Hang(Body, EyesName, TEXT("eye_l"), Between, EyesCandelas, EyesReachCm) ? 1 : 0);
}

void FCataclysmAbominationLight::Set(USkeletalMeshComponent& Body, float Glow)
{
	using namespace CataclysmAbominationLight;
	if (UPointLightComponent* const Chest = Find(Body, ChestName))
	{
		Chest->SetIntensity(ChestCandelas * FMath::Max(Glow, 0.0f));
	}
	if (UPointLightComponent* const Eyes = Find(Body, EyesName))
	{
		Eyes->SetIntensity(EyesCandelas * FMath::Max(Glow, 0.0f));
	}
}
