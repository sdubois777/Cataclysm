// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmBodyLayers.h"

#include "Character/CataclysmPlayerFigure.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

const FName UCataclysmBodyLayers::OfTheSameBody(TEXT("OfTheSameBody"));

namespace CataclysmBodyLayersFile
{
	/** The other meshes of the figure that `Over` is the body of: its head, hair, beard, brows and what it wears; and of a creature those that are its body
	 *  as well. None for any other mesh. */
	TArray<UMeshComponent*> PartsOf(UMeshComponent& Over)
	{
		TArray<UMeshComponent*> Parts;
		USkeletalMeshComponent* const Body = Cast<USkeletalMeshComponent>(&Over);
		if (const AActor* const Owner = Body ? Body->GetOwner() : nullptr)
		{
			for (USkeletalMeshComponent* const Mesh : CataclysmPlayerFigure::MeshesAlsoHidden(*Owner, *Body))
			{
				if (Mesh != Body)
				{
					Parts.Add(Mesh);
				}
			}
			if (const ACharacter* const Creature = Cast<ACharacter>(Owner); Creature && Creature->GetMesh() == Body)
			{
				TInlineComponentArray<USkeletalMeshComponent*> All(Creature);
				for (USkeletalMeshComponent* const Mesh : All)
				{
					if (Mesh != Body && Mesh->ComponentHasTag(UCataclysmBodyLayers::OfTheSameBody))
					{
						Parts.AddUnique(Mesh);
					}
				}
			}
		}
		return Parts;
	}
}

FCataclysmLayerPaint::operator bool() const
{
	UCataclysmBodyLayers* const Its = On.Get();
	const FCataclysmBodyLayer* const Layer = Its ? Its->LayerFor(Why) : nullptr;
	return Layer && Layer->Paint;
}

TArray<UMaterialInstanceDynamic*> FCataclysmLayerPaint::Instances() const
{
	TArray<UMaterialInstanceDynamic*> All;
	UCataclysmBodyLayers* const Its = On.Get();
	if (const FCataclysmBodyLayer* const Layer = Its ? Its->LayerFor(Why) : nullptr; Layer && Layer->Paint)
	{
		All.Add(Layer->Paint);
		for (const FCataclysmCardPaint& Cards : Layer->OnCards)
		{
			if (Cards.Paint)
			{
				All.Add(Cards.Paint);
			}
		}
	}
	return All;
}

void FCataclysmLayerPaint::SetScalarParameterValue(const FName Name, const float Value) const
{
	for (UMaterialInstanceDynamic* const One : Instances())
	{
		One->SetScalarParameterValue(Name, Value);
	}
}

void FCataclysmLayerPaint::SetVectorParameterValue(const FName Name, const FLinearColor& Value) const
{
	for (UMaterialInstanceDynamic* const One : Instances())
	{
		One->SetVectorParameterValue(Name, Value);
	}
}

float FCataclysmLayerPaint::K2_GetScalarParameterValue(const FName Name) const
{
	UCataclysmBodyLayers* const Its = On.Get();
	const FCataclysmBodyLayer* const Layer = Its ? Its->LayerFor(Why) : nullptr;
	return Layer && Layer->Paint ? Layer->Paint->K2_GetScalarParameterValue(Name) : 0.0f;
}

UCataclysmBodyLayers* UCataclysmBodyLayers::Of(const UMeshComponent& Mesh)
{
	TInlineComponentArray<UCataclysmBodyLayers*> All(Mesh.GetOwner());
	UCataclysmBodyLayers** Found = All.FindByPredicate([&Mesh](const UCataclysmBodyLayers* One) { return One->Over == &Mesh; });
	return Found ? *Found : nullptr;
}

FCataclysmBodyLayer* UCataclysmBodyLayers::LayerFor(const FName Why)
{
	return Layers.FindByPredicate([Why](const FCataclysmBodyLayer& One) { return One.Why == Why; });
}

FCataclysmLayerPaint UCataclysmBodyLayers::PutOn(UMeshComponent& Mesh, UMaterialInterface& Material, FName Why, float FlashSeconds)
{
	FCataclysmLayerPaint Given;
	AActor* const Owner = Mesh.GetOwner();
	if (!Owner)
	{
		return Given;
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
		// THE CARDS' INSTANCES WERE OF THE MATERIAL BEFORE: they are made anew when the layer is shown.
		Layer.OnCards.Reset();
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
	Given.On = Mine;
	Given.Why = Why;
	return Given;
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

void UCataclysmBodyLayers::FigureChanged(UMeshComponent& Body)
{
	// ALSO WHEN NOTHING LIES ON THE BODY NOW: a piece that was taken off the figure while a layer lay on it is left bare.
	if (UCataclysmBodyLayers* const Mine = Of(Body))
	{
		Mine->Show();
	}
}

void UCataclysmBodyLayers::Bare(UMeshComponent& Part) const
{
	Part.EmptyMaterialSlotsOverlayMaterial();
	// A PART OF A FIGURE WEARS NO SECOND MATERIAL OF ITS OWN. One that is the same body wears what that body wears.
	Part.SetOverlayMaterial(Part.ComponentHasTag(OfTheSameBody) ? Own.Get() : nullptr);
}

void UCataclysmBodyLayers::Show()
{
	using namespace CataclysmBodyLayersFile;
	if (!Over)
	{
		return;
	}
	const TArray<UMeshComponent*> Parts = PartsOf(*Over);
	// ONE THAT IS NO LONGER OF THE FIGURE (a piece that was taken off, hair that was cut) wears nothing of it any more.
	for (UMeshComponent* const Was : LaidOn)
	{
		if (IsValid(Was) && !Parts.Contains(Was))
		{
			Bare(*Was);
		}
	}
	LaidOn.Reset();
	for (FCataclysmBodyLayer& Layer : Layers)
	{
		Layer.OnCards.RemoveAll([&Parts](const FCataclysmCardPaint& One) { return !Parts.Contains(One.Mesh.Get()); });
	}
	if (Layers.IsEmpty())
	{
		Over->SetOverlayMaterial(Own);
		if (!OwnOfTheParts.IsEmpty())
		{
			Over->ApplyMaterialSlotsOverlayMaterial(OwnOfTheParts);
		}
		for (UMeshComponent* const Part : Parts)
		{
			Bare(*Part);
		}
		return;
	}
	const int32 Flash = Layers.FindLastByPredicate([](const FCataclysmBodyLayer& One) { return One.bFlash; });
	FCataclysmBodyLayer& Seen = Flash != INDEX_NONE ? Layers[Flash] : Layers.Last();
	Over->EmptyMaterialSlotsOverlayMaterial();
	Over->SetOverlayMaterial(Seen.Paint);
	for (UMeshComponent* const Part : Parts)
	{
		ShowOn(*Part, Seen);
		LaidOn.Add(Part);
	}
}

void UCataclysmBodyLayers::ShowOn(UMeshComponent& Part, FCataclysmBodyLayer& Seen)
{
	const USkeletalMeshComponent* const Skinned = Cast<USkeletalMeshComponent>(&Part);
	if (Skinned && CataclysmPlayerFigure::MadeOfCards(*Skinned))
	{
		FCataclysmCardPaint* Its = Seen.OnCards.FindByPredicate([&Part](const FCataclysmCardPaint& One) { return One.Mesh == &Part; });
		if (!Its)
		{
			UMaterialInterface* const ForCards = Seen.Paint ? CataclysmPlayerFigure::ForCards(*Seen.Paint) : nullptr;
			UTexture* const Cover = CataclysmPlayerFigure::CardCoverOf(*Skinned);
			if (ForCards && Cover)
			{
				Its = &Seen.OnCards.AddDefaulted_GetRef();
				Its->Mesh = &Part;
				Its->Paint = UMaterialInstanceDynamic::Create(ForCards, this);
				// WHAT WAS SET ON THE LAYER BEFORE THIS MESH WAS THERE: a beard chosen while the rime lies on the face has the same rime.
				Its->Paint->CopyParameterOverrides(Seen.Paint);
				Its->Paint->SetTextureParameterValue(CataclysmPlayerFigure::CardCoverParameter, Cover);
			}
		}
		// WITHOUT AN INSTANCE FOR CARDS NOTHING: laid on as it is, the material would show every strip whole.
		Part.EmptyMaterialSlotsOverlayMaterial();
		Part.SetOverlayMaterial(Its ? Its->Paint.Get() : nullptr);
		return;
	}
	const int32 Lashes = Skinned ? CataclysmPlayerFigure::LashesOf(*Skinned) : INDEX_NONE;
	if (Lashes == INDEX_NONE || Lashes >= Part.GetNumMaterials())
	{
		Part.EmptyMaterialSlotsOverlayMaterial();
		Part.SetOverlayMaterial(Seen.Paint);
		return;
	}
	// THE HEAD, PLACE BY PLACE, AND NOT ITS LASHES. A place without one of its own takes what lies over the whole mesh
	// (`FSkeletalMeshSceneProxy`: `PerSectionOverlayMaterial` or else `OverlayMaterial`), so nothing lies over the whole.
	TArray<TObjectPtr<UMaterialInterface>> Places;
	Places.Init(Seen.Paint, Part.GetNumMaterials());
	Places[Lashes] = nullptr;
	Part.SetOverlayMaterial(nullptr);
	Part.ApplyMaterialSlotsOverlayMaterial(Places);
}
