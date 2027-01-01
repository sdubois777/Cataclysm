// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFieldPieces.h"

#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"

FTransform FCataclysmFieldPieceFire::Standing(const FTransform& Piece) const
{
	return FTransform(FQuat::Identity, Piece.TransformPosition(At), FVector(Wide, Wide, High));
}

TConstArrayView<FCataclysmFieldPieceRow> CataclysmFieldPieces::All()
{
	static const FCataclysmFieldPieceRow Rows[] = {
#include "Dungeon/CataclysmFieldPieceRows.inl"
	};
	return Rows;
}

const FCataclysmFieldPieceRow* CataclysmFieldPieces::Find(const TCHAR* Name)
{
	return All().FindByPredicate([Name](const FCataclysmFieldPieceRow& Row) { return FCString::Stricmp(Row.Name, Name) == 0; });
}

TArray<const FCataclysmFieldPieceRow*> CataclysmFieldPieces::Fitting(ECataclysmFieldPieceKind Kind, const FIntPoint& Cells)
{
	TArray<const FCataclysmFieldPieceRow*> Found;
	for (const FCataclysmFieldPieceRow& Row : All())
	{
		if (Row.Kind == Kind && Row.Cells == Cells)
		{
			Found.Add(&Row);
		}
	}
	return Found;
}

UStaticMesh* CataclysmFieldPieces::ModelOf(const FCataclysmFieldPieceRow& Row)
{
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/WarField/Pieces/SM_War_%s.SM_War_%s"), Row.Name, Row.Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

TArray<FCataclysmFieldFires::FLit, TInlineAllocator<FCataclysmFieldFires::LampCount>> FCataclysmFieldFires::Lit(TConstArrayView<FVector> Places, const FVector& Player)
{
	// THE NEAREST FOUR AND THE FIFTH, in order.
	TArray<TPair<double, int32>, TInlineAllocator<LampCount + 2>> Near;
	for (int32 Fire = 0; Fire < Places.Num(); ++Fire)
	{
		const double Far = FVector::Dist2D(Places[Fire], Player);
		if (Far >= DarkFromCm)
		{
			continue;
		}
		int32 At = Near.Num();
		while (At > 0 && Near[At - 1].Key > Far)
		{
			--At;
		}
		if (At <= LampCount)
		{
			Near.Insert({Far, Fire}, At);
			if (Near.Num() > LampCount + 1)
			{
				Near.Pop(EAllowShrinking::No);
			}
		}
	}
	const double Next = Near.Num() > LampCount ? Near[LampCount].Key : TNumericLimits<double>::Max();
	TArray<FLit, TInlineAllocator<LampCount>> Chosen;
	for (int32 At = 0; At < FMath::Min(Near.Num(), LampCount); ++At)
	{
		const double Far = Near[At].Key;
		const double GoesOut = FMath::Clamp((DarkFromCm - Far) / (DarkFromCm - WeakerFromCm), 0.0, 1.0);
		const double GivesWay = FMath::Clamp((Next - Far) / GivesWayCm, 0.0, 1.0);
		Chosen.Add({Near[At].Value, static_cast<float>(GoesOut * GivesWay)});
	}
	return Chosen;
}

void FCataclysmFieldFires::Begin(AActor& Owner, TArray<FVector> InPlaces)
{
	Places = MoveTemp(InPlaces);
	Lamps.RemoveAll([](const TWeakObjectPtr<UPointLightComponent>& Lamp) { return !Lamp.IsValid(); });
	while (Lamps.Num() < FMath::Min(Places.Num(), LampCount))
	{
		UPointLightComponent* const Lamp = NewObject<UPointLightComponent>(&Owner);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetupAttachment(Owner.GetRootComponent());
		Lamp->SetUsingAbsoluteLocation(true);
		// BY ITS OWN CURVE and not as a bare flame's light falls off, so that it ends at its reach.
		Lamp->bUseInverseSquaredFalloff = false;
		Lamp->SetLightFalloffExponent(Exponent);
		Lamp->SetAttenuationRadius(ReachCm);
		Lamp->SetIntensity(0.0f);
		Lamp->SetLightColor(FLinearColor(1.0f, 0.36f, 0.09f));
		Lamp->SetSourceRadius(8.0f);
		Lamp->SetCastShadows(false);
		Lamp->SetVisibility(false);
		Owner.AddInstanceComponent(Lamp);
		if (Owner.GetWorld())
		{
			Lamp->RegisterComponent();
		}
		Lamps.Add(Lamp);
	}
}

void FCataclysmFieldFires::Follow(const FVector& Player, double Seconds)
{
	const TArray<FLit, TInlineAllocator<LampCount>> Chosen = Lit(Places, Player);
	for (int32 At = 0; At < Lamps.Num(); ++At)
	{
		UPointLightComponent* const Lamp = Lamps[At].Get();
		if (!Lamp)
		{
			continue;
		}
		const bool bLit = Chosen.IsValidIndex(At) && Chosen[At].Share > 0.0f;
		Lamp->SetVisibility(bLit);
		if (bLit)
		{
			// EACH FIRE FLICKERS BY ITSELF: by its own number, so a lamp that changes its place in the order goes on as it was.
			const float Now = 1.0f + Flicker * FMath::PerlinNoise1D(static_cast<float>(FMath::Fmod(Seconds, 3600.0) * 2.5) + 17.3f * Chosen[At].Fire);
			Lamp->SetWorldLocation(Places[Chosen[At].Fire] + FVector(0.0, 0.0, HangsCm));
			Lamp->SetIntensity(Strength * Chosen[At].Share * Now);
		}
	}
}
