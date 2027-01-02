// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmModelLook.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmModelLookStore.h"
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
#include "UObject/UObjectArray.h"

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
	// NOR IN A WORLD THAT IS BEING TAKEN DOWN: what ends with its owner ends then too, and nothing can be put into such a world.
	if (!World || World->IsCleanedUp() || !First)
	{
		return nullptr;
	}
	const auto Place = [World](const FCataclysmModelPiece& Piece)
	{
		FTransform Stands = Piece.Stands;
		Stands.SetLocation(Over(World, Stands.GetLocation(), Piece.OverTheFloorCm, Stands.GetLocation().Z));
		return Stands;
	};
	TArray<FCataclysmModelKind> Kinds;
	TArray<FToDraw> ToDraw;
	float LongestSeconds = 0.0f;
	bool bOneStays = false;
	for (const FCataclysmModelPiece& Piece : Pieces)
	{
		if (!IsReady(Piece))
		{
			continue;
		}
		const int32 Kind = Kinds.AddUnique({FCataclysmReadyAssets::Get<UStaticMesh>(Piece.Model), FCataclysmReadyAssets::Get<UMaterialInterface>(Piece.Material),
											Piece.bCastsShadow});
		ToDraw.Add({Kind, Place(Piece), {Piece.LateSeconds, Piece.Seconds, Piece.Own.IsSet() ? *Piece.Own : FMath::FRand(), Piece.LengthCm, Piece.SizeCm,
										 Piece.Bend, Piece.SeeThrough}});
		bOneStays |= Piece.Seconds <= 0.0f;
		LongestSeconds = FMath::Max(LongestSeconds, Piece.LateSeconds + Piece.Seconds);
	}
#if !UE_BUILD_SHIPPING
	FWatch Watch;
#endif
	// ONE THAT DOES NOT TURN HAS ITS OWN MIDDLE IN THE BODY'S, or its middle would run round that.
	const FTransform At(Holds.On && Holds.bKeepsItsDirection ? Holds.On->GetSocketLocation(Holds.Bone) : ToDraw[0].Stands.GetLocation());
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// NOT OWNED BY THE USER: a trap that is used up as it casts must not take it along.
	ACataclysmModelLook* Made = World->SpawnActor<ACataclysmModelLook>(StaticClass(), At, Parameters);
	if (!Made)
	{
		return nullptr;
	}
	SPENT_ON(Actor);
	for (FToDraw& One : ToDraw)
	{
		// FROM THE FIRST, because it may walk on with a body before it is drawn.
		One.Stands = One.Stands.GetRelativeTransform(At);
	}
	Made->Kinds = MoveTemp(Kinds);
	Made->ToDraw = MoveTemp(ToDraw);
	Made->Born = static_cast<float>(World->GetTimeSeconds());
	Made->OverTheFloorCm = First->OverTheFloorCm;
	Made->ClosingSeconds = Holds.ClosingSeconds;
	Made->bStaysWhereItEnds = Holds.bStaysWhereItEnds;
	Made->SetActorHiddenInGame(Holds.On && Holds.On->GetOwner() && Holds.On->GetOwner()->IsHidden());
	if (!bOneStays)
	{
		Made->SetLifeSpan(LongestSeconds + 0.1f);
	}
	Made->GetRootComponent()->SetUsingAbsoluteRotation(Holds.bKeepsItsDirection);
	if (Holds.On)
	{
		Made->AttachToComponent(Holds.On, FAttachmentTransformRules::KeepWorldTransform, Holds.Bone);
		Made->HangsOn = Holds.On;
		Made->bHungOnTheDead = UCataclysmSkillEffects::IsDead(Holds.On->GetOwner());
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
	UCataclysmModelLookStore* Store = World->GetSubsystem<UCataclysmModelLookStore>();
	if (!Store || Store->HasAll(Made->Kinds) || Store->MayMakeNow())
	{
		Made->Draw();
	}
	else
	{
		Store->MakeLater(*Made);
	}
	return Made;
}

void ACataclysmModelLook::Draw()
{
	if (!IsWaiting())
	{
		return;
	}
#if !UE_BUILD_SHIPPING
	CataclysmModelLookFile::FWatch Watch;
#endif
	if (GetWorld()->IsCleanedUp() || !TakeParts())
	{
		// ITS FILES, OR ITS WORLD, WENT WHILE IT WAITED: then none of it is drawn.
		ToDraw.Reset();
		return;
	}
	for (UMaterialInstanceDynamic* Its : Paints)
	{
		// WHEN IT WAS SHOWN, not when its turn came, so that it ends with the others of its strike.
		Its->SetScalarParameterValue(BornAt, Born);
		for (const TPair<FName, FLinearColor>& Colour : Colours)
		{
			Its->SetVectorParameterValue(Colour.Key, Colour.Value);
		}
		for (const TPair<FName, float>& Number : Numbers)
		{
			Its->SetScalarParameterValue(Number.Key, Number.Value);
		}
	}
	for (const FToDraw& One : ToDraw)
	{
		if (Parts.IsValidIndex(One.Kind))
		{
			UInstancedStaticMeshComponent* Part = Parts[One.Kind];
			// FROM THIS ACTOR: a new component is not in the world yet and does not know where it stands.
			const int32 Added = Part->AddInstance(One.Stands, /*bWorldSpace=*/false);
			Part->SetCustomData(Added, MakeArrayView(One.Told), /*bMarkRenderStateDirty=*/false);
		}
	}
	ToDraw.Reset();
	SPENT_ON(PartsAndPaints);
	for (UInstancedStaticMeshComponent* Part : Parts)
	{
		if (Part->IsRegistered())
		{
			Part->UpdateBounds();
			Part->MarkRenderStateDirty();
		}
		else
		{
			// THE INSTANCES FIRST AND THE COMPONENT INTO THE WORLD AFTER, so that it is built once.
			Part->RegisterComponent();
		}
	}
	SPENT_ON(IntoTheWorld);
}
#undef SPENT_ON

void ACataclysmModelLook::BeginToEnd()
{
	bEnding = true;
	if (AlsoEnds)
	{
		// TAKEN AWAY FIRST, so that it is said once whatever it does.
		const TFunction<void()> Also = MoveTemp(AlsoEnds);
		AlsoEnds = nullptr;
		Also();
	}
}

void ACataclysmModelLook::EndPlay(const EEndPlayReason::Type Reason)
{
	BeginToEnd();
	if (Reason == EEndPlayReason::Destroyed)
	{
		GiveBackParts();
	}
	Super::EndPlay(Reason);
}

void ACataclysmModelLook::SetActorHiddenInGame(bool bNewHidden)
{
	Super::SetActorHiddenInGame(bNewHidden);
	for (UInstancedStaticMeshComponent* Part : Parts)
	{
		if (Part)
		{
			Part->SetHiddenInGame(bNewHidden);
		}
	}
}

bool ACataclysmModelLook::TakeParts()
{
	if (Kinds.ContainsByPredicate([](const FCataclysmModelKind& Kind) { return !Kind.Model.IsValid() || !Kind.Material.IsValid(); }))
	{
		return false;
	}
	UCataclysmModelLookStore* Store = GetWorld()->GetSubsystem<UCataclysmModelLookStore>();
	for (const FCataclysmModelKind& Kind : Kinds)
	{
		UInstancedStaticMeshComponent* Part = Store ? Store->Take(Kind) : UCataclysmModelLookStore::Make(*this, Kind);
		Part->SetHiddenInGame(IsHidden());
		// SAID EACH TIME, because the last look that was drawn with it may have said another.
		Part->SetTranslucentSortPriority(SortsAt);
		if (Part->IsRegistered())
		{
			Part->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::SnapToTargetIncludingScale);
		}
		else
		{
			Part->SetupAttachment(GetRootComponent());
		}
		Parts.Add(Part);
		Paints.Add(CastChecked<UMaterialInstanceDynamic>(Part->GetMaterial(0)));
	}
	return true;
}

void ACataclysmModelLook::GiveBackParts()
{
	UCataclysmModelLookStore* Store = GetWorld() ? GetWorld()->GetSubsystem<UCataclysmModelLookStore>() : nullptr;
	for (int32 Index = 0; Store && Index < Parts.Num(); ++Index)
	{
		if (IsValid(Parts[Index]))
		{
			Store->Keep(*Parts[Index], Kinds[Index]);
		}
	}
	Parts.Reset();
	Paints.Reset();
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

void ACataclysmModelLook::DrawInTo(const FVector& There, float AfterSeconds, float WithinSeconds)
{
	if (GetRootComponent()->GetAttachParent())
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
	InFrom = GetActorLocation();
	InTo = There;
	InSince = GetWorld()->GetTimeSeconds() + AfterSeconds;
	InWithin = FMath::Max(WithinSeconds, 0.001f);
	FTimerManagerTimerParameters EachFrame;
	EachFrame.bLoop = true;
	EachFrame.bMaxOncePerFrame = true;
	GetWorldTimerManager().SetTimer(GoingIn, this, &ACataclysmModelLook::GoOnIn, 0.001f, EachFrame);
}

void ACataclysmModelLook::GoOnIn()
{
	const double Share = FMath::Clamp((GetWorld()->GetTimeSeconds() - InSince) / InWithin, 0.0, 1.0);
	SetActorLocation(FMath::Lerp(InFrom, InTo, Share * Share));
	if (Share >= 1.0)
	{
		GetWorldTimerManager().ClearTimer(GoingIn);
	}
}

void ACataclysmModelLook::SetLength(float Cm)
{
	using namespace CataclysmModelLookFile;
	for (FToDraw& One : ToDraw)
	{
		One.Told[LengthAt] = Cm;
	}
	for (UInstancedStaticMeshComponent* Part : Parts)
	{
		for (int32 Index = 0; Index < Part->GetInstanceCount(); ++Index)
		{
			Part->SetCustomDataValue(Index, LengthAt, Cm, /*bMarkRenderStateDirty=*/false);
		}
	}
}

void ACataclysmModelLook::SeeThrough(float Share)
{
	using namespace CataclysmModelLookFile;
	// WHAT BREAKS INTO DOTS counts them itself.
	if (bEnding)
	{
		return;
	}
	for (FToDraw& One : ToDraw)
	{
		One.Told[SeeThroughAt] = Share;
	}
	for (UInstancedStaticMeshComponent* Part : Parts)
	{
		for (int32 Index = 0; Index < Part->GetInstanceCount(); ++Index)
		{
			Part->SetCustomDataValue(Index, SeeThroughAt, Share, /*bMarkRenderStateDirty=*/false);
		}
	}
}

void ACataclysmModelLook::GrowTo(float TimesAsLarge, float OverSeconds)
{
	// WHAT IS GOING goes as large as it is.
	if (bEnding || TimesAsLarge <= 0.0f || FMath::IsNearlyEqual(TimesAsLarge, Times.To))
	{
		return;
	}
	Draw();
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
	Draw();
	BeginToEnd();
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
	Draw();
	BeginToEnd();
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
	if (IsWaiting())
	{
		Colours.Emplace(Parameter, Colour);
		return;
	}
	for (UMaterialInstanceDynamic* Its : Paints)
	{
		Its->SetVectorParameterValue(Parameter, Colour);
	}
}

void ACataclysmModelLook::Paint(FName Parameter, float Number)
{
	if (IsWaiting())
	{
		Numbers.Emplace(Parameter, Number);
		return;
	}
	for (UMaterialInstanceDynamic* Its : Paints)
	{
		Its->SetScalarParameterValue(Parameter, Number);
	}
}

void ACataclysmModelLook::SortAt(int32 Priority)
{
	SortsAt = Priority;
	for (UInstancedStaticMeshComponent* Part : Parts)
	{
		Part->SetTranslucentSortPriority(Priority);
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
	// AND THE STORE AFTER THEM, because each gives back what it was drawn with.
	if (UCataclysmModelLookStore* Store = World.GetSubsystem<UCataclysmModelLookStore>())
	{
		Store->Empty();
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
	// DRAWN SOONER THAN ITS TURN, which changes nothing of what it is: whoever asks what it is drawn with is told.
	const_cast<ACataclysmModelLook*>(this)->Draw();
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
