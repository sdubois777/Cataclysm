// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmIslandGround.h"

#include "Cataclysm.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmIslandShore.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace CataclysmIslandGround
{
	/** How thick the ground is drawn. */
	constexpr float SlabCm = 40.0f;

	/** Kept free round a thing inside its cells. */
	constexpr float InsetCm = 25.0f;

	/** How far past the grid the lava is drawn: as far as the aiming surface reaches. */
	constexpr float LavaMarginCm = ACataclysmOpenGround::AimSurfaceMarginCm;

	const FIntPoint Steps[4] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};

	/** How high a thing is. WHAT IS HIGH STANDS ONLY WHERE NO WALKED GROUND LIES STRAIGHT BEHIND IT: the plan sees to that. */
	float HighOf(ECataclysmIslandCell Kind)
	{
		switch (Kind)
		{
		case ECataclysmIslandCell::Furnace: return 480.0f;
		case ECataclysmIslandCell::Cage: return 270.0f;
		case ECataclysmIslandCell::House: return 300.0f;
		case ECataclysmIslandCell::Crag: return 420.0f;
		case ECataclysmIslandCell::Anvil: return 80.0f;
		case ECataclysmIslandCell::Rubble: return 65.0f;
		default: return ACataclysmOpenGround::LowCm;
		}
	}
}

TConstArrayView<FCataclysmGroundPieceKind> ACataclysmIslandGround::Kinds() const
{
	// WHAT HAS NO MODEL OF ITS OWN is a box with this many squares, and grey where it has no material of its own either.
	static const FCataclysmGroundPieceKind Pieces[] = {
		{1, 1, false, 0.20f},	 // Ground: 12 triangles
		{WholeCobbles + SideCobbles + EndCobbles + StrayCobbles, 1, false, 0.30f},	 // Cobble
		{3, 9, false, 0.26f},	 // RoadStone
		{WideShards + NarrowShards, 1, false, 0.26f},	 // RoadShard
		{4, 3, false, 0.42f},	 // Plate
		{4, 3, true, 0.42f},	 // Rail
		{1, 2, false, 0.10f},	 // Pile: 48
		{1, 1, false, 0.03f},	 // Lava: 12
		{6, 3, false, 0.06f},	 // Block
		{1, 30, true, 0.13f},	 // Furnace: 10,800, in three parts
		{2, 4, true, 0.10f},	 // CageBar: 192
		{1, 5, true, 0.12f},	 // CagePlate: 300
		{1, 12, true, 0.08f},	 // Anvil: 1,728
		{3, 5, true, 0.16f},	 // Spike: 300
		{4, 10, true, 0.34f},	 // Wall: 1,200
		{1, 14, true, 0.38f},	 // Well: 2,352
		{1, 12, true, 0.30f},	 // Cart: 1,728
		{4, 14, true, 0.12f},	 // Crag: 2,352, of broken rock
		{4, 8, true, 0.15f},	 // Rubble: 768
		{3, 4, false, 0.15f},	 // Clod: a block, small and on the ground
	};
	static_assert(UE_ARRAY_COUNT(Pieces) == static_cast<int32>(ECataclysmIslandPiece::Count),
				  "every kind of piece needs its models");
	return Pieces;
}

FVector ACataclysmIslandGround::Shaped(int32 Kind, int32 Form, const FVector& At) const
{
	const FVector Asked = At * 4.0 + FVector(Form * 17.3 + 0.5, Kind * 9.1 + 0.5, 0.5);
	const double Rough = FMath::PerlinNoise3D(Asked);
	const double Fine = FMath::PerlinNoise3D(Asked * 3.0);
	const double Up = At.Z + 0.5;
	switch (static_cast<ECataclysmIslandPiece>(Kind))
	{
	case ECataclysmIslandPiece::Crag:
		return FVector(At.X * (1.0 - 0.75 * Up) + 0.12 * Up * Rough, At.Y * (1.0 - 0.75 * Up) + 0.1 * Fine,
					   At.Z * (1.0 + 0.1 * Rough));
	case ECataclysmIslandPiece::Spike:
		return FVector(At.X * (1.0 - 0.9 * Up), At.Y * (1.0 - 0.9 * Up), At.Z);
	case ECataclysmIslandPiece::Well:
	{
		// THE SQUARE DRAWN IN TO A CIRCLE.
		const double Square = FMath::Max(FMath::Abs(At.X), FMath::Abs(At.Y));
		const double Round = FMath::Max(FMath::Sqrt(At.X * At.X + At.Y * At.Y), UE_DOUBLE_SMALL_NUMBER);
		return FVector(At.X * Square / Round, At.Y * Square / Round, At.Z);
	}
	case ECataclysmIslandPiece::Furnace:
		return FVector(At.X * (1.0 - 0.25 * Up), At.Y * (1.0 - 0.25 * Up), At.Z) * (1.0 + 0.05 * Fine);
	case ECataclysmIslandPiece::Anvil:
		// NARROW IN THE MIDDLE.
		return FVector(At.X, At.Y * (At.Z < 0.1 && At.Z > -0.4 ? 0.5 : 1.0), At.Z);
	case ECataclysmIslandPiece::Wall:
		// ITS TOP IS BROKEN OFF.
		return FVector(At.X, At.Y, At.Z - Up * 0.55 * FMath::Clamp(0.5 + 1.4 * Rough, 0.0, 1.0));
	case ECataclysmIslandPiece::Rubble:
	case ECataclysmIslandPiece::Clod:
		return At * (0.85 + 0.45 * Rough + 0.15 * Fine) * FVector(1.0, 1.0, 1.0 - 0.1 * Up);
	default:
		return At;
	}
}

FString ACataclysmIslandGround::AssetPath(const FString& Name)
{
	return FString::Printf(TEXT("/Game/Models/LavaIslands/%s.%s"), *Name, *Name);
}

UStaticMesh* ACataclysmIslandGround::OwnModel(int32 Kind, int32 Form)
{
	FString Name;
	switch (static_cast<ECataclysmIslandPiece>(Kind))
	{
	case ECataclysmIslandPiece::Cobble:
	{
		const TCHAR* const Names[] = {TEXT("SM_Lava_cobble_%d"), TEXT("SM_Lava_cobble_side_%d"), TEXT("SM_Lava_cobble_end_%d"), TEXT("SM_Lava_cobble_stray_%d")};
		int32 Which = Form;
		int32 Group = 0;
		for (const int32 Many : {WholeCobbles, SideCobbles, EndCobbles})
		{
			if (Which < Many)
			{
				break;
			}
			Which -= Many;
			++Group;
		}
		Name = FString(Names[Group]).Replace(TEXT("%d"), *FString::FromInt(Which + 1));
		break;
	}
	case ECataclysmIslandPiece::RoadShard:
		Name = Form < WideShards ? FString::Printf(TEXT("SM_Lava_slabs_end_%d"), Form + 1) : FString::Printf(TEXT("SM_Lava_slabs_edge_%d"), Form - WideShards + 1);
		break;
	case ECataclysmIslandPiece::RoadStone: Name = FString::Printf(TEXT("SM_Lava_slabs_%d"), Form + 1); break;
	case ECataclysmIslandPiece::Plate: Name = FString::Printf(TEXT("SM_Lava_plates_%d"), Form + 1); break;
	case ECataclysmIslandPiece::Rail:
		Name = Form == LastRail ? TEXT("SM_Lava_rail_end")
			: Form == TornRail	? TEXT("SM_Lava_rail_torn")
								: FString::Printf(TEXT("SM_Lava_rail_%d"), Form + 1);
		break;
	case ECataclysmIslandPiece::Block:
	case ECataclysmIslandPiece::Clod: Name = FString::Printf(TEXT("SM_Lava_block_%d"), Form + 1); break;
	default: return nullptr;
	}
	return LoadObject<UStaticMesh>(nullptr, *AssetPath(Name));
}

UMaterialInterface* ACataclysmIslandGround::BrokenRock(float Bright, float Tiles, float Glow)
{
	UMaterialInterface* Rock = LoadObject<UMaterialInterface>(nullptr, *AssetPath(TEXT("M_Lava_Broken")));
	UMaterialInstanceDynamic* Own = Rock ? UMaterialInstanceDynamic::Create(Rock, this) : nullptr;
	if (Own)
	{
		Own->SetScalarParameterValue(TEXT("Bright"), Bright);
		Own->SetScalarParameterValue(TEXT("Tiles"), Tiles);
		Own->SetScalarParameterValue(TEXT("Glow"), Glow);
		Own->SetScalarParameterValue(TEXT("LavaAt"), static_cast<float>(GetActorLocation().Z) - LavaBelowCm);
	}
	return Own;
}

UMaterialInterface* ACataclysmIslandGround::OwnLook(int32 Kind, int32 Form)
{
	const auto Look = [](const TCHAR* Name) { return LoadObject<UMaterialInterface>(nullptr, *AssetPath(Name)); };
	switch (static_cast<ECataclysmIslandPiece>(Kind))
	{
	case ECataclysmIslandPiece::Ground: return Look(TEXT("M_Lava_Ground"));
	case ECataclysmIslandPiece::Lava: return Look(TEXT("M_Lava_Lava"));
	case ECataclysmIslandPiece::Plate:
	case ECataclysmIslandPiece::Rail:
	case ECataclysmIslandPiece::Pile: return Look(TEXT("M_Lava_Iron"));
	case ECataclysmIslandPiece::Cobble: return BrokenRock(0.40f, 1.0f, 0.0f);
	case ECataclysmIslandPiece::RoadStone:
	case ECataclysmIslandPiece::RoadShard: return BrokenRock(0.24f, 1.0f, 0.0f);
	case ECataclysmIslandPiece::Clod: return BrokenRock(0.30f, 0.35f, 0.0f);
	case ECataclysmIslandPiece::Block: return BrokenRock(0.16f, 0.8f, 1.0f);
	case ECataclysmIslandPiece::Crag: return BrokenRock(0.55f, 2.0f, 1.0f);
	default: return nullptr;
	}
}

void ACataclysmIslandGround::RaiseMore(const FCataclysmFloorPlan& Plan)
{
	const double Began = FPlatformTime::Seconds();
	for (UStaticMeshComponent* Shore : Shores)
	{
		if (Shore)
		{
			Shore->DestroyComponent();
		}
	}
	Shores.Reset();
	UMaterialInterface* const Rock = BrokenRock(0.40f, 1.0f, 1.0f);
	UMaterialInterface* const Level = LoadObject<UMaterialInterface>(nullptr, *AssetPath(TEXT("M_Lava_Ground")));
	const TArray<TArray<FCataclysmShorePoint>> Lines = FCataclysmIslandShore::LinesOf(Plan);
	for (int32 Which = 0; Which < Lines.Num(); ++Which)
	{
		UStaticMesh* Model = FCataclysmIslandShore::MakeModel(this, Lines[Which], LavaBelowCm, Plan.Seed + Which, Rock, Level);
		if (!Model)
		{
			continue;
		}
		UStaticMeshComponent* Shore = NewObject<UStaticMeshComponent>(this);
		Shore->SetMobility(PiecesMobility);
		Shore->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shore->SetCanEverAffectNavigation(false);
		Shore->SetStaticMesh(Model);
		Shore->SetupAttachment(GetRootComponent());
		AddInstanceComponent(Shore);
		Shore->RegisterComponent();
		Shores.Add(Shore);
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s: %d shores of %lld triangles made in %.0f ms"), PlaceName(), Shores.Num(), MoreTriangles(),
		   (FPlatformTime::Seconds() - Began) * 1000.0);
}

int64 ACataclysmIslandGround::MoreTriangles() const
{
	int64 Triangles = 0;
	for (const UStaticMeshComponent* Shore : Shores)
	{
		Triangles += Shore && Shore->GetStaticMesh() ? Shore->GetStaticMesh()->GetNumTriangles(0) : 0;
	}
	return Triangles;
}

TArray<FCataclysmIslandSolid> ACataclysmIslandGround::SolidsOf(const FCataclysmFloorPlan& Plan)
{
	using namespace CataclysmIslandGround;
	TArray<FCataclysmIslandSolid> Found;
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;
	for (const FCataclysmIslandThing& Thing : Plan.Islands.Things)
	{
		FCataclysmIslandSolid Solid;
		Solid.Kind = Thing.Kind;
		Solid.bLow = FCataclysmIslandPlan::IsLow(Thing.Kind) || HidesWalkedGround(Plan, Thing.Cells);
		Solid.Foot = FromTheMiddle(Plan, (Thing.Cells.Min.X + Thing.Cells.Max.X) * 0.5,
								   (Thing.Cells.Min.Y + Thing.Cells.Max.Y) * 0.5);
		Solid.Size = FVector(Thing.Cells.Width() * Cell - 2.0f * InsetCm, Thing.Cells.Height() * Cell - 2.0f * InsetCm,
							 Solid.bLow ? FMath::Min(LowCm, HighOf(Thing.Kind)) : HighOf(Thing.Kind));
		Found.Add(Solid);
	}
	return Found;
}

void ACataclysmIslandGround::Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const
{
	using namespace CataclysmIslandGround;
	using EPiece = ECataclysmIslandPiece;
	const FCataclysmIslandPlan& Islands = Plan.Islands;
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;
	FRandomStream& Stream = Places.Stream;
	const auto Put = [&Places](EPiece Kind, const FVector& Middle, const FVector& Size, double Turned = 0.0)
	{
		Places.Put(static_cast<int32>(Kind), Middle, Size, FPlaces::Yaw(Turned));
	};
	const auto Up = [](double Cm) { return FVector(0.0, 0.0, Cm); };

	// WHICH ROAD CELLS ARE OF IRON.
	TSet<FIntPoint> Iron;
	for (const FCataclysmIslandRoad& Road : Islands.Roads)
	{
		for (int32 Y = Road.Cells.Min.Y; Road.bIron && Y < Road.Cells.Max.Y; ++Y)
		{
			for (int32 X = Road.Cells.Min.X; X < Road.Cells.Max.X; ++X)
			{
				Iron.Add(FIntPoint(X, Y));
			}
		}
	}
	const auto KindAt = [&Plan, &Islands](const FIntPoint& At)
	{
		const int32 Index = Plan.IndexOf(At);
		return Index == INDEX_NONE ? ECataclysmIslandCell::Lava : Islands.Cells[Index];
	};
	const auto IsIron = [&](const FIntPoint& At) { return KindAt(At) == ECataclysmIslandCell::Road && Iron.Contains(At); };

	// THE GROUND, THE ROADS AND THEIR EDGES.
	TArray<FIntPoint> Rock;
	for (int32 Index = 0; Index < Islands.Cells.Num(); ++Index)
	{
		const FIntPoint Here = Plan.CellAt(Index);
		const ECataclysmIslandCell Kind = Islands.Cells[Index];
		if (Kind == ECataclysmIslandCell::Lava)
		{
			continue;
		}
		const FVector Middle = FromTheMiddle(Plan, Here.X + 0.5, Here.Y + 0.5);
		const bool bIron = IsIron(Here);
		const FVector Whole(UnitCm);
		const auto IsAt = [&](const FIntPoint& At, ECataclysmIslandCell Wanted) { return KindAt(At) == Wanted; };
		// WHICH WAY A SIDE'S PIECE IS TURNED: its models have their outer side at -Y, and then run on toward `Ahead`.
		const auto TurnedOut = [](const FIntPoint& Out) { return FMath::RadiansToDegrees(FMath::Atan2(static_cast<double>(Out.X), -static_cast<double>(Out.Y))); };
		if (bIron)
		{
			Put(EPiece::Plate, Middle, Whole, 90.0 * Stream.RandRange(0, 3));
			for (const FIntPoint& Step : Steps)
			{
				if (!IsAt(Here + Step, ECataclysmIslandCell::Lava))
				{
					continue;
				}
				const FIntPoint Ahead(-Step.Y, Step.X);
				const bool bGoesOn = IsIron(Here + Ahead) && IsAt(Here + Ahead + Step, ECataclysmIslandCell::Lava);
				const int32 Form = !bGoesOn ? LastRail : Stream.FRand() < 0.12f ? TornRail : Stream.RandRange(0, WholeRails - 1);
				const FVector Side = Middle + FVector(Step.X, Step.Y, 0.0) * (Cell * 0.5);
				Places.PutForm(static_cast<int32>(EPiece::Rail), Form, Side, Whole, FPlaces::Yaw(TurnedOut(Step)));
				if ((Here.X + Here.Y) % 2 == 0)
				{
					Put(EPiece::Pile, Side - FVector(Step.X, Step.Y, 0.0) * 45.0 + Up(-LavaBelowCm * 0.5 - 20.0), FVector(46.0f, 46.0f, LavaBelowCm), 45.0);
				}
			}
			continue;
		}
		if (Kind == ECataclysmIslandCell::Road)
		{
			Put(EPiece::RoadStone, Middle, Whole, 90.0 * Stream.RandRange(0, 3));
			// NO STRAIGHT CUT ends it: along every side where the road stops lies what has broken off, far out on the ground and
			// close by where the lava is near.
			for (const FIntPoint& Step : Steps)
			{
				const ECataclysmIslandCell Next = KindAt(Here + Step);
				if (Next != ECataclysmIslandCell::Road)
				{
					const bool bGround = Next == ECataclysmIslandCell::Rock || Next == ECataclysmIslandCell::Cobble;
					const int32 Form = bGround ? Stream.RandRange(0, WideShards - 1) : WideShards + Stream.RandRange(0, NarrowShards - 1);
					Places.PutForm(static_cast<int32>(EPiece::RoadShard), Form, Middle + FVector(Step.X, Step.Y, 0.0) * (Cell * 0.5), Whole, FPlaces::Yaw(TurnedOut(Step)));
				}
			}
			continue;
		}
		Put(EPiece::Ground, Middle + Up(-SlabCm * 0.5), FVector(Cell, Cell, SlabCm));
		if (Kind == ECataclysmIslandCell::Rock)
		{
			Rock.Add(Here);
		}
		else if (Kind == ECataclysmIslandCell::Cobble)
		{
			// ITS ROWS LIE ACROSS X and fit from cell to cell as they are or turned half round. They thin out to its sides and at
			// its end, and single stones lie on the ground beyond.
			const auto IsOld = [&](int32 X, int32 Y) { return IsAt(Here + FIntPoint(X, Y), ECataclysmIslandCell::Cobble); };
			const auto Lay = [&](int32 First, int32 Many, const FVector& At, double Turned)
			{
				Places.PutForm(static_cast<int32>(EPiece::Cobble), First + Stream.RandRange(0, Many - 1), At, Whole, FPlaces::Yaw(Turned));
			};
			constexpr int32 Ends = WholeCobbles + SideCobbles;
			const bool bRight = IsOld(0, 1);
			if (!IsOld(1, 0))
			{
				Lay(Ends, EndCobbles, Middle, 0.0);
			}
			else if (bRight != IsOld(0, -1))
			{
				Lay(WholeCobbles, SideCobbles, Middle, TurnedOut(FIntPoint(0, bRight ? -1 : 1)));
			}
			else
			{
				Lay(0, WholeCobbles, Middle, Stream.FRand() < 0.5f ? 0.0 : 180.0);
			}
			for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				if (IsAt(Here + Step, ECataclysmIslandCell::Rock))
				{
					Lay(Ends + EndCobbles, StrayCobbles, Middle + FVector(Step.X, Step.Y, 0.0) * Cell, TurnedOut(Step));
				}
			}
		}
	}

	// WHAT IS SOLID: a block that stops, and what is drawn of it.
	for (const FCataclysmIslandSolid& Thing : SolidsOf(Plan))
	{
		Places.Stop(Thing);
		const FVector& Foot = Thing.Foot;
		const FVector& Size = Thing.Size;
		const FVector Middle = Foot + Up(Size.Z * 0.5);
		switch (Thing.Kind)
		{
		case ECataclysmIslandCell::Furnace:
			// ITS BODY, its chimney at the back, and the lip of its mouth toward the player, -X.
			Put(EPiece::Furnace, Foot + FVector(40.0, 0.0, Size.Z * 0.33), FVector(Size.X - 80.0, Size.Y, Size.Z * 0.66));
			Put(EPiece::Furnace, Foot + FVector(Size.X * 0.2, 0.0, Size.Z * 0.5), FVector(Size.X * 0.45, Size.Y * 0.35, Size.Z));
			Put(EPiece::Furnace, Foot + FVector(-Size.X * 0.5 + 60.0, 0.0, 45.0), FVector(120.0f, Size.Y * 0.45, 90.0f));
			break;
		case ECataclysmIslandCell::Cage:
		{
			Put(EPiece::CagePlate, Foot + Up(8.0), FVector(Size.X, Size.Y, 16.0f));
			Put(EPiece::CagePlate, Foot + Up(Size.Z - 8.0), FVector(Size.X, Size.Y, 16.0f));
			constexpr int32 AlongEach = 7;
			for (int32 Bar = 0; Bar < AlongEach * 4; ++Bar)
			{
				const double Part = (Bar % AlongEach) / static_cast<double>(AlongEach) - 0.5;
				const int32 Side = Bar / AlongEach;
				const double Sign = Side % 2 ? 1.0 : -1.0;
				const FVector Off = Side < 2 ? FVector(Sign * 0.48, -Sign * Part * 0.96, 0.0) : FVector(Sign * Part * 0.96, Sign * 0.48, 0.0);
				Put(EPiece::CageBar, Middle + FVector(Off.X * Size.X, Off.Y * Size.Y, 0.0), FVector(12.0f, 12.0f, Size.Z - 20.0f));
			}
			break;
		}
		case ECataclysmIslandCell::Anvil:
			Put(EPiece::Anvil, Middle, FVector(110.0f, 200.0f, Size.Z));
			break;
		case ECataclysmIslandCell::Spikes:
		{
			// THEY LEAN TOWARD THE LAND THE PLAYER COMES FROM.
			constexpr int32 Many = 10;
			for (int32 Spike = 0; Spike < Many; ++Spike)
			{
				const double Along = ((Spike + 0.5) / Many - 0.5) * Size.Y;
				Places.Put(static_cast<int32>(EPiece::Spike), Middle + FVector(Stream.FRandRange(-60.0f, 60.0f), Along, -6.0),
						   FVector(34.0f, 34.0f, Size.Z), FRotator(Stream.FRandRange(18.0f, 30.0f), 0.0, 0.0));
			}
			break;
		}
		case ECataclysmIslandCell::House:
		{
			// THREE WALLS: the back one, and two sides whose front ends have fallen.
			constexpr float Thick = 45.0f;
			Put(EPiece::Wall, Middle + FVector(Size.X * 0.5 - Thick * 0.5, 0.0, 0.0), FVector(Size.Y, Thick, Size.Z), 90.0);
			for (const double Side : {-1.0, 1.0})
			{
				Put(EPiece::Wall, Foot + FVector(Size.X * 0.12, Side * (Size.Y * 0.5 - Thick * 0.5), Size.Z * 0.35),
					FVector(Size.X * 0.76, Thick, Size.Z * 0.7));
			}
			Put(EPiece::Rubble, Foot + Up(20.0), FVector(Size.X * 0.6, Size.Y * 0.6, 40.0f), Stream.FRandRange(0.0f, 360.0f));
			break;
		}
		case ECataclysmIslandCell::Well:
			Put(EPiece::Well, Middle, FVector(210.0f, 210.0f, Size.Z));
			break;
		case ECataclysmIslandCell::Cart:
			Put(EPiece::Cart, Middle + Up(10.0), FVector(Size.X * 0.7, Size.Y * 0.7, Size.Z - 25.0), Stream.FRandRange(-12.0f, 12.0f));
			break;
		case ECataclysmIslandCell::Crag:
			Put(EPiece::Crag, Middle, Size, Stream.FRandRange(-8.0f, 8.0f));
			break;
		default:
			Put(EPiece::Rubble, Middle, Size);
			break;
		}
	}

	// CLODS on the ground.
	constexpr int32 Clods = 700;
	for (int32 Clod = 0; Clod < Clods && !Rock.IsEmpty(); ++Clod)
	{
		const FIntPoint At = Rock[Stream.RandRange(0, Rock.Num() - 1)];
		const float Wide = 12.0f + 55.0f * FMath::Square(Stream.FRand());
		Put(EPiece::Clod,
			FromTheMiddle(Plan, At.X + Stream.FRandRange(0.15f, 0.85f), At.Y + Stream.FRandRange(0.15f, 0.85f)),
			FVector(Wide, Wide, FMath::Min(Wide * 0.8f, MostOnWalkedGroundCm)), Stream.FRandRange(0.0f, 360.0f));
	}

	// THE LAVA, ONE PLATE UNDER EVERYTHING, and broken rock in it: thick along the shores, thin farther out.
	const FVector Whole(Plan.Width * Cell + 2.0f * LavaMarginCm, Plan.Height * Cell + 2.0f * LavaMarginCm, 10.0f);
	Put(EPiece::Lava, Up(-LavaBelowCm - 5.0), Whole);
	const auto Throw = [&](const FVector2D& At, float Wide)
	{
		Places.Put(static_cast<int32>(EPiece::Block), FVector(At, -LavaBelowCm - Wide * Stream.FRandRange(-0.05f, 0.22f)),
				   FVector(Wide, Wide, Wide * Stream.FRandRange(0.6f, 1.0f)),
				   FRotator(Stream.FRandRange(-14.0f, 14.0f), Stream.FRandRange(0.0f, 360.0f), Stream.FRandRange(-14.0f, 14.0f)));
	};
	for (const TArray<FCataclysmShorePoint>& Line : FCataclysmIslandShore::LinesOf(Plan))
	{
		// IN GROUPS: where the shore has fallen a few large rocks lie with many small ones round them; elsewhere the lava comes up to
		// it. The camera sees over an island's upper shore, so a group reaches farther out than the brink hides.
		for (int32 At = Stream.RandRange(0, 8); At < Line.Num(); At += Stream.RandRange(7, 15))
		{
			const FCataclysmShorePoint& Point = Line[At];
			const float Fallen = FMath::PerlinNoise2D(Point.Ground / 700.0) + Stream.FRandRange(-0.25f, 0.25f);
			const int32 Many = Fallen > 0.05f ? Stream.RandRange(6, 11) : Fallen > -0.2f ? Stream.RandRange(2, 4) : 0;
			const FVector2D Along(-Point.Out.Y, Point.Out.X);
			const FVector2D Heart = Point.Brink + Point.Out * Stream.FRandRange(60.0f, 210.0f);
			for (int32 Each = 0; Each < Many; ++Each)
			{
				const bool bLarge = Each < 1 + Many / 4;
				const FVector2D Off = Along * Stream.FRandRange(-190.0f, 190.0f) + Point.Out * Stream.FRandRange(bLarge ? -40.0f : -30.0f, bLarge ? 110.0f : 220.0f);
				Throw(Heart + Off, bLarge ? Stream.FRandRange(110.0f, 190.0f) : Stream.FRandRange(30.0f, 85.0f));
			}
		}
	}
	constexpr int32 FarBlocks = 260;
	for (int32 Block = 0; Block < FarBlocks; ++Block)
	{
		Throw(FVector2D(Stream.FRandRange(-0.5f, 0.5f) * Whole.X, Stream.FRandRange(-0.5f, 0.5f) * Whole.Y), Stream.FRandRange(60.0f, 210.0f));
	}
}
