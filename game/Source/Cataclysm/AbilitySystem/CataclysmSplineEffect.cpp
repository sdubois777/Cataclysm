// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSplineEffect.h"

#include "AbilitySystem/CataclysmElementVisuals.h"
#include "Components/SplineComponent.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

const TCHAR* const ACataclysmSplineEffect::SiphonSystemPath =
	TEXT("/Game/_SplineVFX/NS/NS_Spline_MiasmaBoil.NS_Spline_MiasmaBoil");
const FName ACataclysmSplineEffect::ProgressParameter(TEXT("Progress"));
const FName ACataclysmSplineEffect::TintParameter(TEXT("Tint"));
int32 ACataclysmSplineEffect::TimesDrawn = 0;

ACataclysmSplineEffect::ACataclysmSplineEffect()
{
	// NOTHING PER FRAME OF ITS OWN: its owner moves and turns it.
	PrimaryActorTick.bCanEverTick = false;

	Line = CreateDefaultSubobject<USplineComponent>(TEXT("Line"));
	SetRootComponent(Line);

	// ATTACHED TO THE SPLINE, which is where the pack's spline reader looks in its default source mode. Not activated
	// until its parameters are set, so its first particles take them (`UCataclysmGroundEffect::PlayFor`'s order).
	Effect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Effect"));
	Effect->SetupAttachment(Line);
	Effect->bAutoActivate = false;
	Effect->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

ACataclysmSplineEffect* ACataclysmSplineEffect::Draw(AActor* Owner, const TCHAR* SystemPath, const FVector& From,
													 const FVector& Facing, float LengthCm, FName DamageType)
{
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	FVector Flat = Facing;
	Flat.Z = 0.0f;
	if (!World || LengthCm <= 0.0f || Flat.IsNearlyZero())
	{
		return nullptr;
	}

	FActorSpawnParameters Parameters;
	Parameters.Owner = Owner;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmSplineEffect* Drawn =
		World->SpawnActor<ACataclysmSplineEffect>(From, Flat.GetSafeNormal().Rotation(), Parameters);
	if (!Drawn)
	{
		return nullptr;
	}
	++TimesDrawn;
	Drawn->AskedDamageType = DamageType;

	// TWO POINTS ALONG ITS OWN FORWARD AXIS, so the line follows the actor's turn.
	Drawn->Line->ClearSplinePoints(/*bUpdateSpline=*/false);
	Drawn->Line->AddSplinePoint(FVector::ZeroVector, ESplineCoordinateSpace::Local, /*bUpdateSpline=*/false);
	Drawn->Line->AddSplinePoint(FVector(LengthCm, 0.0f, 0.0f), ESplineCoordinateSpace::Local, /*bUpdateSpline=*/false);
	Drawn->Line->SetSplinePointType(0, ESplinePointType::Linear, /*bUpdateSpline=*/false);
	Drawn->Line->SetSplinePointType(1, ESplinePointType::Linear, /*bUpdateSpline=*/false);
	Drawn->Line->UpdateSpline();

	// THE COLOUR IS LOOKED UP WHETHER OR NOT THE SYSTEM LOADS, so a test in a worktree without the pack still reads it.
	FLinearColor Primary;
	FLinearColor Secondary;
	Drawn->bTinted = UCataclysmElementVisuals::ColoursFor(DamageType, Primary, Secondary);
	Drawn->Tint = Primary;

	UNiagaraSystem* System = SystemPath ? LoadObject<UNiagaraSystem>(nullptr, SystemPath, nullptr, LOAD_NoWarn) : nullptr;
	if (System && Drawn->Effect)
	{
		Drawn->Effect->SetAsset(System);
		Drawn->Effect->SetVariableFloat(ProgressParameter, 1.0f);
		if (Drawn->bTinted)
		{
			Drawn->Effect->SetVariableLinearColor(TintParameter, Primary);
		}
		Drawn->Effect->Activate(/*bReset=*/true);
		Drawn->bAskedForTheSystem = true;
	}
	return Drawn;
}

void ACataclysmSplineEffect::Follow(const FVector& From, const FVector& Facing)
{
	FVector Flat = Facing;
	Flat.Z = 0.0f;
	if (Flat.IsNearlyZero())
	{
		Flat = Pointing(); // NO DIRECTION GIVEN: it keeps the one it has, and only its start moves.
	}
	// THE POINTS, NOT THE ACTOR: see the class comment. The actor stays where and as it was drawn.
	const float Length = LengthCm();
	if (!Line || Length <= 0.0f || Flat.IsNearlyZero())
	{
		return;
	}
	Line->SetLocationAtSplinePoint(0, From, ESplineCoordinateSpace::World, /*bUpdateSpline=*/false);
	Line->SetLocationAtSplinePoint(1, From + Flat.GetSafeNormal() * Length, ESplineCoordinateSpace::World,
								   /*bUpdateSpline=*/false);
	Line->UpdateSpline();
}

FVector ACataclysmSplineEffect::Pointing() const
{
	if (!Line || Line->GetNumberOfSplinePoints() < 2)
	{
		return FVector::ZeroVector;
	}
	FVector Along = Line->GetLocationAtSplinePoint(1, ESplineCoordinateSpace::World)
		- Line->GetLocationAtSplinePoint(0, ESplineCoordinateSpace::World);
	Along.Z = 0.0f;
	return Along.GetSafeNormal();
}

FVector ACataclysmSplineEffect::Start() const
{
	return Line && Line->GetNumberOfSplinePoints() > 0 ? Line->GetLocationAtSplinePoint(0, ESplineCoordinateSpace::World)
													   : FVector::ZeroVector;
}

float ACataclysmSplineEffect::LengthCm() const
{
	return Line ? Line->GetSplineLength() : 0.0f;
}
