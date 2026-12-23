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
	const FTransform At(Holds.On && Holds.bKeepsItsDirection ? Holds.On->GetComponentLocation() : ToDraw[0].Stands.GetLocation());
	UCataclysmModelLookStore* Store = World->GetSubsystem<UCataclysmModelLookStore>();
	ACataclysmModelLook* Made = Store ? Store->Take(Kinds) : nullptr;
	const bool bUsedAgain = Made != nullptr;
	if (bUsedAgain)
	{
		Made->SetActorTransform(At, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	}
	else
	{
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		// NOT OWNED BY THE USER: a trap that is used up as it casts must not take it along.
		Made = World->SpawnActor<ACataclysmModelLook>(StaticClass(), At, Parameters);
	}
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
	Made->bEnding = false;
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
	if (bUsedAgain || !Store || Store->MayMakeNow())
	{
		Made->Draw();
	}
	else
	{
		Store->MakeLater(*Made);
	}
	return Made;
}

bool ACataclysmModelLook::IsMadeOf(TConstArrayView<FCataclysmModelKind> Others) const
{
	if (Parts.Num() != Others.Num() || Kinds.Num() != Others.Num())
	{
		return false;
	}
	for (int32 Index = 0; Index < Others.Num(); ++Index)
	{
		if (!(Kinds[Index] == Others[Index]))
		{
			return false;
		}
	}
	return true;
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
	const bool bNew = Parts.IsEmpty();
	if (bNew)
	{
		MakeParts();
	}
	for (UMaterialInstanceDynamic* Its : Paints)
	{
		if (!bNew)
		{
			Its->ClearParameterValues();
		}
		// WHEN IT WAS SHOWN, not when its turn came, so that it ends with the others of its strike.
		Its->SetScalarParameterValue(BornAt, Born);
		for (const TPair<FName, FLinearColor>& Colour : Colours)
		{
			Its->SetVectorParameterValue(Colour.Key, Colour.Value);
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
	Super::EndPlay(Reason);
}

void ACataclysmModelLook::LifeSpanExpired()
{
	BeginToEnd();
	UCataclysmModelLookStore* Store = GetWorld()->GetSubsystem<UCataclysmModelLookStore>();
	// ONE THAT WAS NEVER DRAWN has nothing worth keeping.
	if (Store && !IsWaiting() && !Parts.IsEmpty())
	{
		Store->Keep(*this);
		return;
	}
	Super::LifeSpanExpired();
}

void ACataclysmModelLook::PutAway()
{
	GetWorldTimerManager().ClearAllTimersForObject(this);
	if (GetRootComponent()->GetAttachParent())
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
	HangsOn.Reset();
	bHungOnTheDead = false;
	Times = {1.0f, 1.0f, 1.0f};
	Dots = {};
	Colours.Reset();
	for (UInstancedStaticMeshComponent* Part : Parts)
	{
		Part->ClearInstances();
		Part->MarkRenderStateDirty();
	}
	// WHAT OTHERS WROTE ON IT: whose it is, and which others are to end with it.
	Tags.Reset();
	SetOwner(nullptr);
	for (AActor* Other : TArray<AActor*>(ObjectPtrDecay(Children)))
	{
		if (Other)
		{
			Other->SetOwner(nullptr);
		}
	}
	GUObjectArray.ResetSerialNumber(this);
}

void ACataclysmModelLook::MakeParts()
{
	for (const FCataclysmModelKind& Kind : Kinds)
	{
		UStaticMesh* Model = Kind.Model.Get();
		UMaterialInterface* Material = Kind.Material.Get();
		if (!Model || !Material)
		{
			// GONE WHILE IT WAITED: then none of it is drawn, because the pieces find their parts by number.
			Parts.Reset();
			Paints.Reset();
			return;
		}
		UInstancedStaticMeshComponent* Part = NewObject<UInstancedStaticMeshComponent>(this);
		Part->SetupAttachment(GetRootComponent());
		Part->SetStaticMesh(Model);
		// ONLY A LOOK: it stops nobody and nothing stands on it.
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(Kind.bCastsShadow);
		// NOT IN THE LIGHTING OF THE ROOM, which knows a model only as it was made: an arm would stand there three metres upright before it has
		// come out of the floor.
		Part->SetAffectDistanceFieldLighting(false);
		Part->SetAffectDynamicIndirectLighting(false);
		Part->SetNumCustomDataFloats(NumbersEach);
		UMaterialInstanceDynamic* Its = UMaterialInstanceDynamic::Create(Material, this);
		for (int32 Slot = 0; Slot < FMath::Max(1, Part->GetNumMaterials()); ++Slot)
		{
			Part->SetMaterial(Slot, Its);
		}
		Paints.Add(Its);
		Parts.Add(Part);
	}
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

int32 ACataclysmModelLook::EndWithTheFloor(UWorld& World)
{
	if (UCataclysmModelLookStore* Store = World.GetSubsystem<UCataclysmModelLookStore>())
	{
		Store->Empty();
	}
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
