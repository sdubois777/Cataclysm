// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmBodyLayers.h"

#include "Components/MeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

UCataclysmBodyLayers* UCataclysmBodyLayers::Of(const UMeshComponent& Mesh)
{
	TInlineComponentArray<UCataclysmBodyLayers*> All(Mesh.GetOwner());
	UCataclysmBodyLayers** Found = All.FindByPredicate([&Mesh](const UCataclysmBodyLayers* One) { return One->Over == &Mesh; });
	return Found ? *Found : nullptr;
}

UMaterialInstanceDynamic* UCataclysmBodyLayers::PutOn(UMeshComponent& Mesh, UMaterialInterface& Material, FName Why, float FlashSeconds)
{
	AActor* const Owner = Mesh.GetOwner();
	if (!Owner)
	{
		return nullptr;
	}
	UCataclysmBodyLayers* Mine = Of(Mesh);
	if (!Mine)
	{
		Mine = NewObject<UCataclysmBodyLayers>(Owner);
		Mine->Over = &Mesh;
		Mine->RegisterComponent();
	}
	if (Mine->Layers.IsEmpty())
	{
		Mine->Own = Mesh.GetOverlayMaterial();
		Mine->OwnOfTheParts = Mesh.MaterialSlotsOverlayMaterial;
	}

	FCataclysmBodyLayer Layer;
	if (const int32 There = Mine->Layers.IndexOfByPredicate([Why](const FCataclysmBodyLayer& One) { return One.Why == Why; });
		There != INDEX_NONE)
	{
		Layer = Mine->Layers[There];
		Mine->Layers.RemoveAt(There);
	}
	Layer.Why = Why;
	Layer.bFlash = FlashSeconds > 0.0f;
	if (!Layer.Paint || Layer.Paint->Parent != &Material)
	{
		Layer.Paint = UMaterialInstanceDynamic::Create(&Material, Mine);
	}
	UWorld* const World = Mesh.GetWorld();
	const double Ends = (World ? World->GetTimeSeconds() : 0.0) + FlashSeconds;
	Layer.FlashEndsAt = Ends;
	Mine->Layers.Add(Layer);
	Mine->Show();

	if (World && Layer.bFlash)
	{
		// THE FLASH OF A SECOND HIT LASTS ITS OWN TIME: the first one's end finds a later end written down.
		FTimerHandle AtItsEnd;
		World->GetTimerManager().SetTimer(AtItsEnd, FTimerDelegate::CreateWeakLambda(Mine, [Mine, Why, Ends]()
		{
			const FCataclysmBodyLayer* const One =
				Mine->Layers.FindByPredicate([Why](const FCataclysmBodyLayer& Each) { return Each.Why == Why; });
			if (One && One->bFlash && Mine->Over && One->FlashEndsAt <= Ends)
			{
				TakeOff(*Mine->Over, Why);
			}
		}), FlashSeconds, /*bLoop=*/false);
	}
	return Layer.Paint;
}

void UCataclysmBodyLayers::TakeOff(UMeshComponent& Mesh, FName Why)
{
	UCataclysmBodyLayers* const Mine = Of(Mesh);
	if (Mine && Mine->Layers.RemoveAll([Why](const FCataclysmBodyLayer& One) { return One.Why == Why; }) > 0)
	{
		Mine->Show();
	}
}

bool UCataclysmBodyLayers::Has(const UMeshComponent& Mesh, FName Why)
{
	const UCataclysmBodyLayers* const Mine = Of(Mesh);
	return Mine && Mine->Layers.ContainsByPredicate([Why](const FCataclysmBodyLayer& One) { return One.Why == Why; });
}

void UCataclysmBodyLayers::Show()
{
	if (!Over)
	{
		return;
	}
	if (Layers.IsEmpty())
	{
		Over->SetOverlayMaterial(Own);
		if (!OwnOfTheParts.IsEmpty())
		{
			Over->ApplyMaterialSlotsOverlayMaterial(OwnOfTheParts);
		}
		return;
	}
	const int32 Flash = Layers.FindLastByPredicate([](const FCataclysmBodyLayer& One) { return One.bFlash; });
	Over->EmptyMaterialSlotsOverlayMaterial();
	Over->SetOverlayMaterial((Flash != INDEX_NONE ? Layers[Flash] : Layers.Last()).Paint);
}
