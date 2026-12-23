// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmModelLook.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmModelRing.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

const FName ACataclysmModelLook::BornAt(TEXT("BornAt"));
const FName ACataclysmModelLook::ClosesAt(TEXT("ClosesAt"));

#if !UE_BUILD_SHIPPING
FCataclysmModelLookSpent FCataclysmModelLookSpent::Now;
#define SPENT_ON(Part) FCataclysmModelLookSpent::Now.Part += Watch.Lap()
#else
#define SPENT_ON(Part)
#endif

namespace CataclysmModelLookFile
{
#if !UE_BUILD_SHIPPING
	/** The milliseconds since it was last asked. */
	struct FWatch
	{
		uint64 Since = FPlatformTime::Cycles64();
		double Lap()
		{
			const uint64 Was = Since;
			Since = FPlatformTime::Cycles64();
			return FPlatformTime::ToMilliseconds64(Since - Was);
		}
	};
#endif

	/** Where among its numbers a piece's length, size and see-through stand. */
	constexpr int32 LengthAt = 3;
	constexpr int32 SizeAt = 4;
	constexpr int32 SeeThroughAt = 6;

	/** How often what it hangs on is asked whether it still lives. */
	constexpr float AskEverySeconds = 0.1f;

	bool IsReady(const FCataclysmModelPiece& Piece)
	{
		return Piece.Model && Piece.Material && FCataclysmReadyAssets::Get<UStaticMesh>(Piece.Model)
			&& FCataclysmReadyAssets::Get<UMaterialInterface>(Piece.Material);
	}

	/** This place, so far over the floor under it; as it was where there is none. */
	FVector Over(const UWorld* World, const FVector& At, const TOptional<float>& OverTheFloorCm, double Else)
	{
		float FloorZ = 0.0f;
		return OverTheFloorCm && CataclysmEffectPlacement::FloorSurfaceUnder(World, At, FloorZ) ? FVector(At.X, At.Y, FloorZ + *OverTheFloorCm)
																							  : FVector(At.X, At.Y, Else);
	}
}

ACataclysmModelLook::ACataclysmModelLook()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
}

ACataclysmModelLook* ACataclysmModelLook::Show(const AActor& User, TConstArrayView<FCataclysmModelPiece> Pieces, const FCataclysmModelHold& Holds)
{
	using namespace CataclysmModelLookFile;
	UWorld* World = User.GetWorld();
	const FCataclysmModelPiece* First = Pieces.FindByPredicate(&IsReady);
	if (!World || !First)
	{
		return nullptr;
	}
	const auto Place = [World](const FCataclysmModelPiece& Piece)
	{
		FTransform Stands = Piece.Stands;
		Stands.SetLocation(Over(World, Stands.GetLocation(), Piece.OverTheFloorCm, Stands.GetLocation().Z));
		return Stands;
	};
#if !UE_BUILD_SHIPPING
	FWatch Watch;
#endif
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// NOT OWNED BY THE USER: a trap that is used up as it casts must not take it along.
	ACataclysmModelLook* Made =
		World->SpawnActor<ACataclysmModelLook>(StaticClass(), FTransform(Place(*First).GetLocation()), Parameters);
	if (!Made)
	{
		return nullptr;
	}
	SPENT_ON(Actor);
	Made->OverTheFloorCm = First->OverTheFloorCm;
	Made->ClosingSeconds = Holds.ClosingSeconds;
	Made->bStaysWhereItEnds = Holds.bStaysWhereItEnds;
	float LongestSeconds = 0.0f;
	bool bOneStays = false;
	for (const FCataclysmModelPiece& Piece : Pieces)
	{
		if (!IsReady(Piece))
		{
			continue;
		}
		UInstancedStaticMeshComponent* Part = Made->PartFor(*FCataclysmReadyAssets::Get<UStaticMesh>(Piece.Model),
															*FCataclysmReadyAssets::Get<UMaterialInterface>(Piece.Material), Piece.bCastsShadow);
		// FROM THIS ACTOR: the component is not in the world yet and does not know where it stands.
		const int32 Added = Part->AddInstance(Place(Piece).GetRelativeTransform(Made->GetActorTransform()), /*bWorldSpace=*/false);
		const float Told[] = {Piece.LateSeconds, Piece.Seconds, Piece.Own.IsSet() ? *Piece.Own : FMath::FRand(), Piece.LengthCm,
							  Piece.SizeCm, Piece.Bend, Piece.SeeThrough};
		static_assert(UE_ARRAY_COUNT(Told) == NumbersEach);
		Part->SetCustomData(Added, MakeArrayView(Told), /*bMarkRenderStateDirty=*/false);
		bOneStays |= Piece.Seconds <= 0.0f;
		LongestSeconds = FMath::Max(LongestSeconds, Piece.LateSeconds + Piece.Seconds);
	}
	SPENT_ON(PartsAndPaints);
	for (UInstancedStaticMeshComponent* Part : Made->Parts)
	{
		// THE INSTANCES FIRST AND THE COMPONENT INTO THE WORLD AFTER, so that it is built once.
		Part->RegisterComponent();
	}
	SPENT_ON(IntoTheWorld);
	if (!bOneStays)
	{
		Made->SetLifeSpan(LongestSeconds + 0.1f);
	}
	if (Holds.On)
	{
		Made->AttachToComponent(Holds.On, FAttachmentTransformRules::KeepWorldTransform, Holds.Bone);
		Made->HangsOn = Holds.On;
		Made->bHungOnTheDead = UCataclysmSkillEffects::IsDead(Holds.On->GetOwner());
		Made->SetActorHiddenInGame(Holds.On->GetOwner() && Holds.On->GetOwner()->IsHidden());
		// ASKED, BECAUSE NOTHING TELLS IT: a body may die, be destroyed, be hidden, or lose the one component.
		Made->GetWorldTimerManager().SetTimer(Made->Asking, Made, &ACataclysmModelLook::AskWhatItHangsOn, AskEverySeconds, /*bLoop=*/true);
		if (Holds.bStaysWhereItEnds && !bOneStays)
		{
			// NOBODY CLOSES ONE WHOSE TIME RUNS OUT: its material ends it, so it lets go as that begins.
			const float After = LongestSeconds - Holds.ClosingSeconds;
			Made->GetWorldTimerManager().SetTimer(Made->LettingGo, Made, &ACataclysmModelLook::LetGo, FMath::Max(After, 0.001f), /*bLoop=*/false);
		}
	}
	SPENT_ON(OntoTheBody);
	return Made;
}
#undef SPENT_ON

UInstancedStaticMeshComponent* ACataclysmModelLook::PartFor(UStaticMesh& Model, UMaterialInterface& Material, bool bCastsShadow)
{
	for (UInstancedStaticMeshComponent* Part : Parts)
	{
		const UMaterialInstanceDynamic* Its = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
		if (Part->GetStaticMesh() == &Model && Its && Its->Parent == &Material && Part->CastShadow == bCastsShadow)
		{
			return Part;
		}
	}
	UInstancedStaticMeshComponent* Part = NewObject<UInstancedStaticMeshComponent>(this);
	Part->SetupAttachment(GetRootComponent());
	Part->SetStaticMesh(&Model);
	// ONLY A LOOK: it stops nobody and nothing stands on it.
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	Part->SetCastShadow(bCastsShadow);
	// NOT IN THE LIGHTING OF THE ROOM, which knows a model only as it was made: an arm would stand there three metres upright before it has
	// come out of the floor.
	Part->SetAffectDistanceFieldLighting(false);
	Part->SetAffectDynamicIndirectLighting(false);
	Part->SetNumCustomDataFloats(NumbersEach);
	UMaterialInstanceDynamic* Its = UMaterialInstanceDynamic::Create(&Material, this);
	Its->SetScalarParameterValue(BornAt, static_cast<float>(GetWorld()->GetTimeSeconds()));
	for (int32 Slot = 0; Slot < FMath::Max(1, Part->GetNumMaterials()); ++Slot)
	{
		Part->SetMaterial(Slot, Its);
	}
	Paints.Add(Its);
	Parts.Add(Part);
	return Part;
}

TArray<AActor*> ACataclysmModelLook::NearestOf(TConstArrayView<AActor*> Struck, const FVector& StrikesAt)
{
	TArray<AActor*> Nearest;
	for (AActor* One : Struck)
	{
		if (IsValid(One))
		{
			Nearest.AddUnique(One);
		}
	}
	Nearest.StableSort([&StrikesAt](const AActor& One, const AActor& Other)
	{
		return FVector::DistSquared2D(One.GetActorLocation(), StrikesAt) < FVector::DistSquared2D(Other.GetActorLocation(), StrikesAt);
	});
	if (Nearest.Num() > MostEnemies)
	{
		Nearest.SetNum(MostEnemies);
	}
	return Nearest;
}

void ACataclysmModelLook::MoveTo(const FVector& At)
{
	// OVER A PLACE WITHOUT FLOOR one that stands on the floor keeps the height it had.
	SetActorLocation(CataclysmModelLookFile::Over(GetWorld(), At, OverTheFloorCm, OverTheFloorCm ? GetActorLocation().Z : At.Z));
}

void ACataclysmModelLook::GrowTo(float TimesAsLarge, float OverSeconds)
{
	// WHAT IS GOING goes as large as it is.
	if (bEnding || TimesAsLarge <= 0.0f || FMath::IsNearlyEqual(TimesAsLarge, Times.To))
	{
		return;
	}
	Times = {Times.Now, TimesAsLarge, Times.Now, GetWorld()->GetTimeSeconds(), OverSeconds};
	BeginToStep();
}

void ACataclysmModelLook::LetGo()
{
	if (bStaysWhereItEnds && GetRootComponent()->GetAttachParent())
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
	if (bStaysWhereItEnds)
	{
		// NOTHING THE BODY DOES REACHES IT NOW, and it goes with the floor it lies on.
		HangsOn.Reset();
		GetWorldTimerManager().ClearTimer(Asking);
	}
}

void ACataclysmModelLook::Close()
{
	if (bEnding)
	{
		return;
	}
	bEnding = true;
	LetGo();
	for (UMaterialInstanceDynamic* Its : Paints)
	{
		Its->SetScalarParameterValue(ClosesAt, static_cast<float>(GetWorld()->GetTimeSeconds()));
	}
	SetLifeSpan(ClosingSeconds);
}

void ACataclysmModelLook::BreakIntoDots(float OverSeconds)
{
	if (bEnding)
	{
		return;
	}
	bEnding = true;
	LetGo();
	Dots = {0.0f, 1.0f, 0.0f, GetWorld()->GetTimeSeconds(), OverSeconds};
	BeginToStep();
	SetLifeSpan(FMath::Max(OverSeconds, 0.0f) + 0.1f);
}

void ACataclysmModelLook::BeginToStep()
{
	Step();
	if (Times.Now != Times.To || Dots.Now != Dots.To)
	{
		FTimerManagerTimerParameters EachFrame;
		EachFrame.bLoop = true;
		EachFrame.bMaxOncePerFrame = true;
		GetWorldTimerManager().SetTimer(Stepping, this, &ACataclysmModelLook::Step, 0.001f, EachFrame);
	}
}

void ACataclysmModelLook::Step()
{
	using namespace CataclysmModelLookFile;
	const double Now = GetWorld()->GetTimeSeconds();
	const auto Go = [Now](FGoes& One)
	{
		const float Share = One.Over > 0.0f ? FMath::Clamp(static_cast<float>(Now - One.Since) / One.Over, 0.0f, 1.0f) : 1.0f;
		One.Now = Share < 1.0f ? FMath::Lerp(One.From, One.To, FMath::SmoothStep(0.0f, 1.0f, Share)) : One.To;
	};
	const float Larger = Times.Now;
	const float Gone = Dots.Now;
	Go(Times);
	Go(Dots);
	const float Grown = Times.Now / Larger;
	// EACH FROM WHERE IT STOOD: one that was half dissolved already has only its other half to lose.
	const float Left = Gone < 1.0f ? (1.0f - Dots.Now) / (1.0f - Gone) : 0.0f;
	for (UInstancedStaticMeshComponent* Part : Parts)
	{
		for (int32 Index = 0; Index < Part->GetInstanceCount(); ++Index)
		{
			float Told[NumbersEach];
			FMemory::Memcpy(Told, &Part->PerInstanceSMCustomData[Index * NumbersEach], sizeof(Told));
			Told[LengthAt] *= Grown;
			Told[SizeAt] *= Grown;
			Told[SeeThroughAt] = 1.0f - (1.0f - Told[SeeThroughAt]) * Left;
			Part->SetCustomData(Index, MakeArrayView(Told), /*bMarkRenderStateDirty=*/false);
		}
	}
	if (Times.Now == Times.To && Dots.Now == Dots.To)
	{
		GetWorldTimerManager().ClearTimer(Stepping);
	}
}

void ACataclysmModelLook::AskWhatItHangsOn()
{
	const USceneComponent* On = HangsOn.Get();
	const AActor* Body = On ? On->GetOwner() : nullptr;
	if (!IsValid(Body) || (!bHungOnTheDead && UCataclysmSkillEffects::IsDead(Body)))
	{
		GetWorldTimerManager().ClearTimer(Asking);
		Close();
		return;
	}
	// A CREATURE THE PLAYER DOES NOT SEE, in the fog or under Shadow Step, must not be given away by what is on it.
	if (IsHidden() != Body->IsHidden())
	{
		SetActorHiddenInGame(Body->IsHidden());
	}
}

void ACataclysmModelLook::Paint(FName Parameter, const FLinearColor& Colour)
{
	for (UMaterialInstanceDynamic* Its : Paints)
	{
		Its->SetVectorParameterValue(Parameter, Colour);
	}
}

int32 ACataclysmModelLook::EndWithTheFloor(UWorld& World)
{
	TArray<ACataclysmModelLook*> Going;
	for (TActorIterator<ACataclysmModelLook> It(&World); It; ++It)
	{
		const USceneComponent* On = It->HangsOn.Get();
		if (!On || !IsValid(On->GetOwner()))
		{
			Going.Add(*It);
		}
	}
	for (ACataclysmModelLook* One : Going)
	{
		One->Destroy();
	}
	// AND WHAT WOULD SHOW MORE OF THEM at a place of the floor that is left.
	for (TActorIterator<ACataclysmModelRing> It(&World); It; ++It)
	{
		if (!It->GoesWithABody())
		{
			It->End();
		}
	}
	return Going.Num();
}

const UInstancedStaticMeshComponent* ACataclysmModelLook::DrawnWith(const TCHAR* Model) const
{
	for (const UInstancedStaticMeshComponent* Part : Parts)
	{
		if (Part->GetStaticMesh() && Part->GetStaticMesh()->GetPathName() == Model)
		{
			return Part;
		}
	}
	return nullptr;
}

int32 ACataclysmModelLook::CountOf(const TCHAR* Model) const
{
	const UInstancedStaticMeshComponent* Part = DrawnWith(Model);
	return Part ? Part->GetInstanceCount() : 0;
}
