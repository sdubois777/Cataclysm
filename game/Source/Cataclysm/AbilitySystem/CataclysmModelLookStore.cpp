// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmModelLookStore.h"

#include "Algo/AllOf.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

UInstancedStaticMeshComponent* UCataclysmModelLookStore::Make(AActor& Owner, const FCataclysmModelKind& Kind)
{
	UInstancedStaticMeshComponent* Part = NewObject<UInstancedStaticMeshComponent>(&Owner);
	Part->SetStaticMesh(Kind.Model.Get());
	// ONLY A LOOK: it stops nobody and nothing stands on it.
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	Part->SetCastShadow(Kind.bCastsShadow);
	// NOT IN THE LIGHTING OF THE ROOM, which knows a model only as it was made: an arm would stand there three metres upright before it has
	// come out of the floor.
	Part->SetAffectDistanceFieldLighting(false);
	Part->SetAffectDynamicIndirectLighting(false);
	Part->SetNumCustomDataFloats(ACataclysmModelLook::NumbersEach);
	UMaterialInstanceDynamic* Its = UMaterialInstanceDynamic::Create(Kind.Material.Get(), Part);
	for (int32 Slot = 0; Slot < FMath::Max(1, Part->GetNumMaterials()); ++Slot)
	{
		Part->SetMaterial(Slot, Its);
	}
	return Part;
}

UInstancedStaticMeshComponent* UCataclysmModelLookStore::Take(const FCataclysmModelKind& Kind)
{
	const int32 Index = Stored.FindLastByPredicate([&Kind](const FCataclysmStoredPart& One) { return One.Kind == Kind && IsValid(One.Part); });
	if (Index != INDEX_NONE)
	{
		UInstancedStaticMeshComponent* Part = Stored[Index].Part;
		Stored.RemoveAt(Index);
		// WITHOUT THE LAST ONE'S COLOURS AND TIMES.
		CastChecked<UMaterialInstanceDynamic>(Part->GetMaterial(0))->ClearParameterValues();
		return Part;
	}
	if (!IsValid(Holder))
	{
		Holder = GetWorld()->SpawnActor<AActor>();
	}
	return Make(*Holder, Kind);
}

bool UCataclysmModelLookStore::HasAll(TConstArrayView<FCataclysmModelKind> Kinds) const
{
	// NO LOOK HAS TWO PARTS OF ONE KIND, so one of each is enough.
	return Algo::AllOf(Kinds, [this](const FCataclysmModelKind& Kind)
	{ return Stored.ContainsByPredicate([&Kind](const FCataclysmStoredPart& One) { return One.Kind == Kind && IsValid(One.Part); }); });
}

void UCataclysmModelLookStore::Keep(UInstancedStaticMeshComponent& Part, const FCataclysmModelKind& Kind)
{
	if (Stored.Num() >= Most)
	{
		if (IsValid(Stored[0].Part))
		{
			Stored[0].Part->DestroyComponent();
		}
		Stored.RemoveAt(0);
	}
	Part.DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	Part.ClearInstances();
	FCataclysmStoredPart& One = Stored.AddDefaulted_GetRef();
	One.Part = &Part;
	One.Kind = Kind;
}

bool UCataclysmModelLookStore::MayMakeNow()
{
	// BY THE WORLD'S CLOCK, which stands still within a frame.
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now != CountedAt)
	{
		CountedAt = Now;
		Counted = 0;
	}
	if (Counted >= MostNewAtOnce)
	{
		return false;
	}
	++Counted;
	return true;
}

void UCataclysmModelLookStore::MakeLater(ACataclysmModelLook& Look)
{
	Waiting.Add(&Look);
	if (Waiting.Num() == 1)
	{
		NextFrame = GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UCataclysmModelLookStore::MakeWhatWaits);
	}
}

void UCataclysmModelLookStore::MakeWhatWaits()
{
	int32 Done = 0;
	for (; Done < Waiting.Num(); ++Done)
	{
		ACataclysmModelLook* One = Waiting[Done].Get();
		// ONE THAT WAS NEEDED BEFORE ITS TURN, or has ended, costs nothing now.
		if (One && One->IsWaiting())
		{
			if (!MayMakeNow())
			{
				break;
			}
			One->Draw();
		}
	}
	Waiting.RemoveAt(0, Done);
	if (!Waiting.IsEmpty())
	{
		NextFrame = GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UCataclysmModelLookStore::MakeWhatWaits);
	}
}

void UCataclysmModelLookStore::Empty()
{
	for (const FCataclysmStoredPart& One : Stored)
	{
		if (IsValid(One.Part))
		{
			One.Part->DestroyComponent();
		}
	}
	Stored.Reset();
	Waiting.Reset();
	GetWorld()->GetTimerManager().ClearTimer(NextFrame);
}
