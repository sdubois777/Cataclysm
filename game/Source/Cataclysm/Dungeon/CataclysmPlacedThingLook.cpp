// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmPlacedThingLook.h"

#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Cataclysm.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmFloorObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/PackageName.h"

namespace CataclysmPlacedThingLookFile
{
	/** The camera looks along +X, so a front along -X looks to it. */
	constexpr float ToTheCameraDegrees = 180.0f;

	TArray<FCataclysmPlacedRow>& TestRows()
	{
		static TArray<FCataclysmPlacedRow> Rows;
		return Rows;
	}
	bool bTestRows = false;

	/** A step of `Seconds` from `Now` to `To`, at a speed that goes from 0 to 1 in `Whole`. It arrives exactly. */
	float Toward(float Now, float To, float Seconds, float Whole)
	{
		const float Step = Seconds / FMath::Max(0.01f, Whole);
		return FMath::Abs(To - Now) <= Step ? To : Now + FMath::Sign(To - Now) * Step;
	}
}

// The rows, in CataclysmPlacedThingRows.cpp.
const TArray<FCataclysmPlacedRow>& CataclysmPlacedThingRows();

bool FCataclysmPlacedThing::HasItsModels() const
{
	for (const FCataclysmPlacedPart& Part : Parts)
	{
		if (!FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Part.Path)))
		{
			return false;
		}
	}
	return Parts.Num() > 0;
}

const TArray<FCataclysmPlacedRow>& FCataclysmPlacedThings::All()
{
	using namespace CataclysmPlacedThingLookFile;
	return bTestRows ? TestRows() : CataclysmPlacedThingRows();
}

FCataclysmPlacedRow FCataclysmPlacedThings::OfRule(FName Rule, FName Kind)
{
	const FCataclysmPlacedRow* Row = Rule.IsNone() ? nullptr : All().FindByPredicate(
		[Rule, Kind](const FCataclysmPlacedRow& One) { return One->Rule == Rule && One->Kind == Kind; });
	return Row ? *Row : nullptr;
}

FCataclysmPlacedRow FCataclysmPlacedThings::WidestOfRule(FName Rule)
{
	FCataclysmPlacedRow Widest;
	for (const FCataclysmPlacedRow& One : All())
	{
		if (!Rule.IsNone() && One->Rule == Rule && (!Widest || One->WidthCm > Widest->WidthCm) && One->HasItsModels())
		{
			Widest = One;
		}
	}
	return Widest;
}

FCataclysmPlacedRow FCataclysmPlacedThings::OfCreature(const UClass* Creature)
{
	const FName Name = Creature ? Creature->GetFName() : NAME_None;
	const FCataclysmPlacedRow* Row = Name.IsNone() ? nullptr : All().FindByPredicate(
		[Name](const FCataclysmPlacedRow& One) { return One->Creature == Name; });
	return Row ? *Row : nullptr;
}

FCataclysmPlacedThings::FScopedRows::FScopedRows(TArray<FCataclysmPlacedThing> Rows)
{
	using namespace CataclysmPlacedThingLookFile;
	check(!bTestRows);
	for (FCataclysmPlacedThing& Row : Rows)
	{
		TestRows().Add(MakeShared<const FCataclysmPlacedThing>(MoveTemp(Row)));
	}
	bTestRows = true;
}

FCataclysmPlacedThings::FScopedRows::~FScopedRows()
{
	CataclysmPlacedThingLookFile::TestRows().Reset();
	CataclysmPlacedThingLookFile::bTestRows = false;
}

UCataclysmPlacedThingLook::UCataclysmPlacedThingLook()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetCanEverAffectNavigation(false);
	// ITS FILES' OWN SIZE, whatever the size of the creature it stands on.
	SetUsingAbsoluteScale(true);
	SetUsingAbsoluteRotation(true);
}

float UCataclysmPlacedThingLook::YawAt(const FVector& Where)
{
	const uint32 Mixed = HashCombine(GetTypeHash(FMath::RoundToInt32(Where.X / 10.0)),
									 GetTypeHash(FMath::RoundToInt32(Where.Y / 10.0)));
	const float Share = static_cast<float>(Mixed % 1001u) / 500.0f - 1.0f;
	return CataclysmPlacedThingLookFile::ToTheCameraDegrees + Share * TurnedAtMostDegrees;
}

UCataclysmPlacedThingLook* UCataclysmPlacedThingLook::Of(const AActor* Thing)
{
	return Thing ? Thing->FindComponentByClass<UCataclysmPlacedThingLook>() : nullptr;
}

UCataclysmPlacedThingLook* UCataclysmPlacedThingLook::PutOn(AActor& Thing, const FCataclysmPlacedRow& Row,
															float FloorBelowCm, USceneComponent* StandIn)
{
	if (!Row.IsValid() || !Row->HasItsModels() || !Thing.GetRootComponent() || Of(&Thing))
	{
		return nullptr;
	}

	// A HORDE ARENA KEEPS ITS WRECKS AND GETS ITS THINGS AGAIN ON THE SAME CELLS, so a new one clears its place OF ITS OWN
	// KIND. Another rule's wreck stays: a pyre raised beside a planted banner does not take the banner away.
	TArray<ACataclysmPlacedWreck*> InTheWay;
	for (TActorIterator<ACataclysmPlacedWreck> It(Thing.GetWorld()); It; ++It)
	{
		if (It->Look->Row() == Row
			&& FVector::Dist2D(It->GetActorLocation(), Thing.GetActorLocation()) <= ClearsWrecksWithinCm)
		{
			InTheWay.Add(*It);
		}
	}
	for (ACataclysmPlacedWreck* Wreck : InTheWay)
	{
		Wreck->Destroy();
	}

	UCataclysmPlacedThingLook* Look = NewObject<UCataclysmPlacedThingLook>(&Thing);
	Look->SetupAttachment(Thing.GetRootComponent());
	Look->SetRelativeLocation(FVector(0.0f, 0.0f, -FloorBelowCm));
	Look->SetRelativeRotation(FRotator(0.0f, YawAt(Thing.GetActorLocation()), 0.0f));
	Look->RegisterComponent();
	Look->StandsIn = StandIn;
	Look->Wear(Row);
	return Look;
}

void UCataclysmPlacedThingLook::Wear(const FCataclysmPlacedRow& Row)
{
	Its = Row;
	LifeNow = Its->Life[static_cast<int32>(Shows)];
	Meshes.SetNum(Its->Parts.Num());
	int32 Moves = 0;
	TArray<FString> Paths;
	for (const FCataclysmPlacedPart& Part : Its->Parts)
	{
		Moves += Part.Moves.Num();
		Paths.Add(Part.Path);
	}
	Amounts.SetNumZeroed(Moves);
	FCataclysmReadyAssets::LoadAhead(Paths, /*bWait=*/false);
	Advance(0.0f);
}

bool UCataclysmPlacedThingLook::TryToShow()
{
	if (bShown || !Its.IsValid())
	{
		return bShown;
	}
	// ALL OF IT OR NOTHING, so no half of a thing is ever seen.
	bool bAll = true;
	for (const FCataclysmPlacedPart& Part : Its->Parts)
	{
		bAll &= FCataclysmReadyAssets::Get<UStaticMesh>(*Part.Path) != nullptr;
	}
	if (!bAll)
	{
		return false;
	}
	bShown = true;
	ShowTheParts();
	if (USceneComponent* Before = StandsIn.Get())
	{
		Before->SetVisibility(false);
	}
	return true;
}

bool UCataclysmPlacedThingLook::IsSeen(const FCataclysmPlacedPart& Part) const
{
	return (Part.SeenIn & CataclysmSeenIn(Shows)) != 0 && RuleProgress >= Part.SeenFrom && RuleProgress < Part.SeenTo
		&& (Part.Sign == INDEX_NONE || (SignsThere & (1u << Part.Sign)) != 0);
}

void UCataclysmPlacedThingLook::ShowTheParts()
{
	if (!bShown)
	{
		return;
	}
	for (int32 Index = 0; Index < Its->Parts.Num(); ++Index)
	{
		const bool bSeen = IsSeen(Its->Parts[Index]);
		if (!Meshes[Index] && bSeen)
		{
			UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(GetOwner());
			Mesh->SetStaticMesh(FCataclysmReadyAssets::Get<UStaticMesh>(*Its->Parts[Index].Path));
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetGenerateOverlapEvents(false);
			Mesh->SetCanEverAffectNavigation(false);
			// WHAT IS PAINTED ON THE FLOOR STAYS ON THE FLOOR.
			Mesh->SetReceivesDecals(false);
			Mesh->SetupAttachment(this);
			Mesh->RegisterComponent();
			Meshes[Index] = Mesh;
		}
		if (Meshes[Index])
		{
			Meshes[Index]->SetVisibility(bSeen);
		}
	}
	Place();
}

float UCataclysmPlacedThingLook::Target(const FCataclysmPlacedPart& Part, const FCataclysmPlacedMove& Move) const
{
	using EBy = FCataclysmPlacedMove::EBy;
	const bool bUp = Shows == ECataclysmPlacedState::Gone;
	if (Move.OnSign != INDEX_NONE && (SignsThere & (1u << Move.OnSign)) == 0)
	{
		return 0.0f;
	}
	switch (Move.By)
	{
	case EBy::Arriving:
		return 1.0f;
	case EBy::Awake:
		return Shows == ECataclysmPlacedState::Awake ? 1.0f : 0.0f;
	case EBy::Progress:
		return FMath::Clamp(((bUp ? Its->ProgressWhenGone : RuleProgress) - Move.Starts)
								/ FMath::Max(KINDA_SMALL_NUMBER, Move.Ends - Move.Starts), 0.0f, 1.0f);
	case EBy::Sign:
		return Part.Sign != INDEX_NONE && (SignsThere & (1u << Part.Sign)) != 0 ? 1.0f : 0.0f;
	case EBy::Broken:
		return Shows >= ECataclysmPlacedState::Damaged ? 1.0f : 0.0f;
	case EBy::Gone:
		return Shows == ECataclysmPlacedState::Gone ? 1.0f : 0.0f;
	default:
		return Shows == ECataclysmPlacedState::Other ? 1.0f : 0.0f;
	}
}

bool UCataclysmPlacedThingLook::Settle(float Seconds)
{
	bool bSettled = true;
	int32 At = 0;
	for (const FCataclysmPlacedPart& Part : Its->Parts)
	{
		for (const FCataclysmPlacedMove& Move : Part.Moves)
		{
			const float To = Target(Part, Move);
			float& Amount = Amounts[At++];
			Amount = CataclysmPlacedThingLookFile::Toward(Amount, To, Seconds, Move.Seconds);
			bSettled &= Amount == To;
		}
	}
	const float To = Its->Life[static_cast<int32>(Shows)];
	LifeNow = CataclysmPlacedThingLookFile::Toward(LifeNow, To, Seconds, LifeChangesInSeconds);
	return bSettled && LifeNow == To;
}

void UCataclysmPlacedThingLook::Place()
{
	using EBy = FCataclysmPlacedMove::EBy;
	int32 At = 0;
	for (int32 Index = 0; Index < Its->Parts.Num(); ++Index)
	{
		const FCataclysmPlacedPart& Part = Its->Parts[Index];
		FVector Where = Part.Place;
		FQuat Turn = Part.Turned;
		FVector Size = Part.Scaled;
		for (const FCataclysmPlacedMove& Move : Part.Moves)
		{
			// WHAT BREAKS FALLS, faster and faster; what opens or grows begins and ends gently.
			const float Done = Amounts[At++];
			const bool bFalls = Move.By == EBy::Broken || Move.By == EBy::Gone || Move.By == EBy::Other || Move.By == EBy::Sign;
			const float Amount = bFalls ? Done * Done
				: Move.By == EBy::Progress ? Done : FMath::SmoothStep(0.0f, 1.0f, Done);
			Where += Move.Moved * Amount;
			Turn = FQuat::Slerp(FQuat::Identity, Move.Turned, Amount) * Turn;
			Size *= FMath::Lerp(FVector::OneVector, Move.Scaled, Amount);
		}
		if (UStaticMeshComponent* Mesh = Meshes[Index])
		{
			Mesh->SetRelativeTransform(FTransform(Turn, Where, Size));
			Mesh->SetCustomPrimitiveDataFloat(LifeDataIndex, LifeNow);
		}
	}
}

void UCataclysmPlacedThingLook::Advance(float Seconds)
{
	if (!Its.IsValid())
	{
		return;
	}
	// WHAT MOVES GOES ON WHILE ITS FILES LOAD, so a load's wreck lies there as soon as it is seen.
	const bool bSettled = Settle(Seconds);
	if (!TryToShow())
	{
		Waited += FMath::Min(Seconds, 1.0f);
		const bool bWaits = Waited < WaitsForItsFilesSeconds;
		if (!bWaits)
		{
			UE_LOG(LogCataclysm, Warning, TEXT("The files of %s did not load, so it stays as it was."),
				   *Its->Name.ToString());
		}
		SetComponentTickEnabled(bWaits);
		return;
	}
	Place();
	SetComponentTickEnabled(!bSettled);
}

void UCataclysmPlacedThingLook::TickComponent(float DeltaTime, ELevelTick TickType,
											  FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Advance(DeltaTime);
}

void UCataclysmPlacedThingLook::SetState(ECataclysmPlacedState Now, bool bAtOnce)
{
	if (!Its.IsValid() || (Now == Shows && !bAtOnce))
	{
		return;
	}
	Shows = Now;
	ShowTheParts();
	// AT ONCE IS A STEP LONGER THAN ANY MOVEMENT.
	Advance(bAtOnce ? UE_BIG_NUMBER : 0.0f);
}

void UCataclysmPlacedThingLook::SetProgress(float Now, bool bAtOnce)
{
	const float Clamped = FMath::Clamp(Now, 0.0f, 1.0f);
	if (!Its.IsValid() || (Clamped == RuleProgress && !bAtOnce))
	{
		return;
	}
	RuleProgress = Clamped;
	ShowTheParts();
	Advance(bAtOnce ? UE_BIG_NUMBER : 0.0f);
}

void UCataclysmPlacedThingLook::SetSigns(uint32 Now, bool bAtOnce)
{
	if (!Its.IsValid() || (Now == SignsThere && !bAtOnce))
	{
		return;
	}
	SignsThere = Now;
	ShowTheParts();
	Advance(bAtOnce ? UE_BIG_NUMBER : 0.0f);
}

UStaticMeshComponent* UCataclysmPlacedThingLook::PartMesh(int32 Index) const
{
	return Meshes.IsValidIndex(Index) ? Meshes[Index].Get() : nullptr;
}

FCataclysmPlacedMemory UCataclysmPlacedThingLook::Remember() const
{
	FCataclysmPlacedMemory Was;
	Was.Row = Its;
	Was.World = GetWorld();
	Was.Floor = GetComponentLocation();
	Was.YawDegrees = GetComponentRotation().Yaw;
	Was.Progress = RuleProgress;
	Was.Life = LifeNow;
	Was.Amounts = Amounts;
	return Was;
}

void UCataclysmPlacedThingLook::BeginAs(const FCataclysmPlacedMemory& Was, ECataclysmPlacedState As, bool bAtOnce)
{
	Shows = As;
	RuleProgress = Was.Progress;
	Wear(Was.Row);
	LifeNow = Was.Life;
	Amounts = Was.Amounts;
	Advance(bAtOnce ? UE_BIG_NUMBER : 0.0f);
}

ACataclysmPlacedWreck::ACataclysmPlacedWreck()
{
	PrimaryActorTick.bCanEverTick = false;
	Look = CreateDefaultSubobject<UCataclysmPlacedThingLook>(TEXT("Look"));
	RootComponent = Look;
}

FCataclysmPlacedMemory ACataclysmPlacedWreck::Remember(const AActor* Thing)
{
	const UCataclysmPlacedThingLook* Look = UCataclysmPlacedThingLook::Of(Thing);
	if (!Look)
	{
		return {};
	}
	FCataclysmPlacedMemory Was = Look->Remember();
	if (const ACataclysmFloorObject* Object = Cast<ACataclysmFloorObject>(Thing))
	{
		Was.Rule = Object->RuleKey;
		Was.PlacementIndex = Object->PlacementIndex;
	}
	return Was;
}

ACataclysmPlacedWreck* ACataclysmPlacedWreck::Leave(const FCataclysmPlacedMemory& Was, ECataclysmPlacedState As,
													bool bAtOnce)
{
	UWorld* World = Was.World.Get();
	if (!Was.IsSet() || !World)
	{
		return nullptr;
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmPlacedWreck* Wreck = World->SpawnActor<ACataclysmPlacedWreck>(
		Was.Floor, FRotator(0.0f, Was.YawDegrees, 0.0f), Spawn);
	if (!Wreck)
	{
		return nullptr;
	}
	Wreck->RuleKey = Was.Rule;
	Wreck->PlacementIndex = Was.PlacementIndex;
	Wreck->Look->BeginAs(Was, As, bAtOnce);
	if (Was.Row->WreckSeconds > 0.0f)
	{
		Wreck->SetLifeSpan(Was.Row->WreckSeconds);
	}
	return Wreck;
}

ACataclysmPlacedWreck* ACataclysmPlacedWreck::Of(const UWorld* World, FName Rule, int32 Index)
{
	if (!World || Rule.IsNone())
	{
		return nullptr;
	}
	for (TActorIterator<ACataclysmPlacedWreck> It(World); It; ++It)
	{
		if (IsValid(*It) && It->RuleKey == Rule && It->PlacementIndex == Index)
		{
			return *It;
		}
	}
	return nullptr;
}
