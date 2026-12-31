// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmVillageFile.h"

#include "HAL/FileManager.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace CataclysmVillageFile
{
	/** No floor unpacks to more than this: a file that says otherwise is not read. A floor is 4.5 MB. */
	constexpr int64 MostUnpackedBytes = 64 * 1024 * 1024;
	constexpr int32 MostASide = 4096;

	/** Reads numbers out of bytes, little end first, and remembers when it ran past the end. */
	struct FBytes
	{
		explicit FBytes(TConstArrayView<uint8> InFrom) : From(InFrom) {}

		bool Has(int64 Many) const { return !bShort && Many >= 0 && At + Many <= From.Num(); }

		template <typename T>
		T Take()
		{
			T Value{};
			if (!Has(sizeof(T)))
			{
				bShort = true;
				return Value;
			}
			FMemory::Memcpy(&Value, From.GetData() + At, sizeof(T));
			At += sizeof(T);
			return Value;
		}

		/** A name: one byte of length, then letters. */
		FString TakeName()
		{
			const int32 Long = Take<uint8>();
			if (!Has(Long))
			{
				bShort = true;
				return FString();
			}
			const FString Name = FString::ConstructFromPtrSize(reinterpret_cast<const ANSICHAR*>(From.GetData() + At), Long);
			At += Long;
			return Name;
		}

		template <typename T>
		bool TakeMany(TArray<T>& Into, int64 Many)
		{
			if (Many < 0 || !Has(Many * static_cast<int64>(sizeof(T))))
			{
				bShort = true;
				return false;
			}
			Into.SetNumUninitialized(static_cast<int32>(Many));
			FMemory::Memcpy(Into.GetData(), From.GetData() + At, Many * sizeof(T));
			At += Many * sizeof(T);
			return true;
		}

		TConstArrayView<uint8> From;
		int64 At = 0;
		bool bShort = false;
	};

	FVector TakePlace(FBytes& Bytes)
	{
		const float X = Bytes.Take<float>();
		const float Y = Bytes.Take<float>();
		const float Z = Bytes.Take<float>();
		return FVector(X, Y, Z);
	}
}

FString FCataclysmVillageFile::Folder()
{
	return FPaths::ProjectContentDir() / TEXT("Dungeons/Village");
}

FString FCataclysmVillageFile::PathOf(const FString& InOutline, int32 InSeed, int32 InFloor)
{
	return Folder() / FString::Printf(TEXT("%s_%d_%d.cvf"), *InOutline, InSeed, InFloor);
}

FString FCataclysmVillageFile::FindForSeed(int32 InSeed)
{
	TArray<FString> Found;
	IFileManager::Get().FindFiles(Found, *(Folder() / FString::Printf(TEXT("*_%d_1.cvf"), InSeed)), /*Files=*/true, /*Directories=*/false);
	Found.Sort();
	return Found.IsEmpty() ? FString() : Folder() / Found[0];
}

bool FCataclysmVillageFile::Load(const FString& Path, FCataclysmVillageFile& Out, FString& Why)
{
	TArray<uint8> Bytes;
	if (Path.IsEmpty() || !FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent))
	{
		Why = FString::Printf(TEXT("there is no file %s"), Path.IsEmpty() ? TEXT("for that seed") : *Path);
		return false;
	}
	if (!Read(Bytes, Out, Why))
	{
		Why = FString::Printf(TEXT("%s: %s"), *Path, *Why);
		return false;
	}
	return true;
}

uint32 FCataclysmVillageFile::SumOf(TConstArrayView<uint8> Bytes)
{
	uint32 Sum = 2166136261u;
	for (int32 Index = 4; Index < Bytes.Num(); ++Index)
	{
		// Not the sum's own four bytes.
		if (Index < 8 || Index >= 12)
		{
			Sum = (Sum ^ Bytes[Index]) * 16777619u;
		}
	}
	return Sum;
}

bool FCataclysmVillageFile::Read(TConstArrayView<uint8> Bytes, FCataclysmVillageFile& Out, FString& Why)
{
	using namespace CataclysmVillageFile;
	Out = FCataclysmVillageFile();
	if (Bytes.Num() < 12 || FMemory::Memcmp(Bytes.GetData(), "CVF1", 4) != 0)
	{
		Why = TEXT("it does not begin with CVF1, so it is no village floor");
		return false;
	}
	uint32 Sum = 0;
	FMemory::Memcpy(&Sum, Bytes.GetData() + 8, 4);
	if (Sum != SumOf(Bytes))
	{
		Why = TEXT("it is cut off or damaged: the sum in its head is not the sum of its bytes");
		return false;
	}
	uint32 Unpacked = 0;
	FMemory::Memcpy(&Unpacked, Bytes.GetData() + 4, 4);
	if (Unpacked == 0 || Unpacked > MostUnpackedBytes)
	{
		Why = FString::Printf(TEXT("it says it unpacks to %u bytes, which no floor does"), Unpacked);
		return false;
	}
	TArray<uint8> Whole;
	Whole.SetNumUninitialized(static_cast<int32>(Unpacked));
	if (!FCompression::UncompressMemory(NAME_Zlib, Whole.GetData(), Whole.Num(), Bytes.GetData() + 12, Bytes.Num() - 12))
	{
		Why = TEXT("it cannot be unpacked: it is cut off or damaged");
		return false;
	}

	FBytes All(Whole);
	TSet<FString> Seen;
	TArray<int16> Differences;
	while (All.At < Whole.Num())
	{
		if (!All.Has(8))
		{
			Why = TEXT("its last part is cut off");
			return false;
		}
		const FString Part = FString::ConstructFromPtrSize(reinterpret_cast<const ANSICHAR*>(Whole.GetData() + All.At), 4);
		All.At += 4;
		const uint32 Long = All.Take<uint32>();
		if (!All.Has(Long))
		{
			Why = FString::Printf(TEXT("its part %s says it is %u bytes long, which is past the file's end"), *Part, Long);
			return false;
		}
		FBytes In(MakeArrayView(Whole.GetData() + All.At, static_cast<int32>(Long)));
		All.At += Long;
		Seen.Add(Part);
		// THE HEAD COMES FIRST in every file, and the grids are sized by it.
		const int64 Grid = static_cast<int64>(Out.Points) * Out.Points;
		if (Part == TEXT("HEAD"))
		{
			Out.Seed = In.Take<int32>();
			Out.Floor = In.Take<int32>();
			Out.Cells = In.Take<int32>();
			Out.Points = In.Take<int32>();
			Out.CellM = In.Take<float>();
			Out.StepM = In.Take<float>();
			Out.MoundM = In.Take<float>();
			Out.Outline = In.TakeName();
			if (In.bShort || Out.Cells < 1 || Out.Cells > MostASide || Out.Points < 2 || Out.Points > MostASide || Out.CellM <= 0.0f || Out.StepM <= 0.0f
				|| FMath::Abs((Out.Points - 1) * Out.StepM - Out.Cells * Out.CellM) > 0.01f)
			{
				Why = TEXT("its head gives no floor: its cells and its points do not cover the same ground");
				return false;
			}
		}
		else if (!Seen.Contains(TEXT("HEAD")))
		{
			Why = FString::Printf(TEXT("its part %s comes before its head"), *Part);
			return false;
		}
		else if (Part == TEXT("WALK"))
		{
			In.TakeMany(Out.Walked, static_cast<int64>(Out.Cells) * Out.Cells);
		}
		else if (Part == TEXT("BILT"))
		{
			In.TakeMany(Out.Built, static_cast<int64>(Out.MetresASide()) * Out.MetresASide());
		}
		else if (Part == TEXT("HIGH"))
		{
			In.TakeMany(Differences, Grid);
		}
		else if (Part == TEXT("HOLE"))
		{
			In.TakeMany(Out.Holes, static_cast<int64>(Out.Points - 1) * (Out.Points - 1));
		}
		else if (Part == TEXT("LAYR"))
		{
			const int32 Many = In.Take<uint8>();
			for (int32 Each = 0; Each < Many && !In.bShort; ++Each)
			{
				const FName Name(*In.TakeName());
				FCataclysmVillageLayer& Layer = Out.Layers.Add(Name);
				Layer.Side = In.Take<uint16>();
				if (Layer.Side < 2)
				{
					In.bShort = true;
					break;
				}
				In.TakeMany(Layer.Values, static_cast<int64>(Layer.Side) * Layer.Side);
			}
		}
		else if (Part == TEXT("LANE"))
		{
			// Pairs: centimetres along the road, then half centimetres to its side.
			TArray<uint16> Pairs;
			if (In.TakeMany(Pairs, Grid * 2))
			{
				Out.LaneAlongCm.SetNumUninitialized(static_cast<int32>(Grid));
				Out.LaneAsideHalfCm.SetNumUninitialized(static_cast<int32>(Grid));
				for (int32 Index = 0; Index < Grid; ++Index)
				{
					Out.LaneAlongCm[Index] = Pairs[2 * Index];
					Out.LaneAsideHalfCm[Index] = static_cast<int16>(Pairs[2 * Index + 1]);
				}
			}
		}
		else if (Part == TEXT("NAME"))
		{
			const int32 Many = In.Take<uint16>();
			for (int32 Each = 0; Each < Many && !In.bShort; ++Each)
			{
				Out.Names.Add(In.TakeName());
			}
		}
		else if (Part == TEXT("PIEC"))
		{
			const uint32 Many = In.Take<uint32>();
			// Two bytes and six numbers of four each.
			if (!In.Has(static_cast<int64>(Many) * 26))
			{
				In.bShort = true;
			}
			for (uint32 Each = 0; Each < Many && !In.bShort; ++Each)
			{
				FCataclysmVillagePiece& Piece = Out.Pieces.AddDefaulted_GetRef();
				Piece.Name = In.Take<uint16>();
				Piece.PlaceM = TakePlace(In);
				Piece.TurnDegrees = In.Take<float>();
				Piece.Size = In.Take<float>();
				Piece.Light = In.Take<float>();
			}
		}
		else if (Part == TEXT("LAMP"))
		{
			const int32 Many = In.Take<uint16>();
			for (int32 Each = 0; Each < Many && !In.bShort; ++Each)
			{
				FCataclysmVillageLamp& Lamp = Out.Lamps.AddDefaulted_GetRef();
				Lamp.What = In.Take<uint8>();
				Lamp.FromM = TakePlace(In);
				Lamp.ToM = TakePlace(In);
			}
		}
		else if (Part == TEXT("STOP"))
		{
			const uint32 Many = In.Take<uint32>();
			if (!In.Has(static_cast<int64>(Many) * 28))
			{
				In.bShort = true;
			}
			for (uint32 Each = 0; Each < Many && !In.bShort; ++Each)
			{
				FCataclysmVillageStop& Stop = Out.Stops.AddDefaulted_GetRef();
				Stop.AtM.X = In.Take<float>();
				Stop.AtM.Y = In.Take<float>();
				Stop.TurnDegrees = In.Take<float>();
				Stop.FromM = In.Take<float>();
				Stop.ToM = In.Take<float>();
				Stop.HalfM = In.Take<float>();
				Stop.HighM = In.Take<float>();
			}
		}
		else if (Part == TEXT("ROAD"))
		{
			const uint32 Many = In.Take<uint32>();
			if (!In.Has(static_cast<int64>(Many) * 8))
			{
				In.bShort = true;
			}
			for (uint32 Each = 0; Each < Many && !In.bShort; ++Each)
			{
				const float X = In.Take<float>();
				const float Y = In.Take<float>();
				Out.RoadM.Add(FVector2D(X, Y));
			}
		}
		else if (Part == TEXT("VIEW"))
		{
			const int32 Many = In.Take<uint16>();
			for (int32 Each = 0; Each < Many && !In.bShort; ++Each)
			{
				const FString Name = In.TakeName();
				const float X = In.Take<float>();
				const float Y = In.Take<float>();
				Out.Views.Add(Name, FVector2D(X, Y));
			}
		}
		else if (Part == TEXT("CELL"))
		{
			In.TakeMany(Out.Kinds, static_cast<int64>(Out.Cells) * Out.Cells);
		}
		else if (Part == TEXT("SPOT"))
		{
			int16 Numbers[10] = {};
			for (int16& Number : Numbers)
			{
				Number = In.Take<int16>();
			}
			Out.Start = FIntPoint(Numbers[0], Numbers[1]);
			Out.Stairs = FIntPoint(Numbers[2], Numbers[3]);
			Out.BossPlace = FIntRect(Numbers[4], Numbers[5], Numbers[6], Numbers[7]);
			Out.Boss = FIntPoint(Numbers[8], Numbers[9]);
		}
		if (In.bShort)
		{
			Why = FString::Printf(TEXT("its part %s is shorter than what it holds"), *Part);
			return false;
		}
	}

	for (const TCHAR* Needed : {TEXT("HEAD"), TEXT("WALK"), TEXT("BILT"), TEXT("HIGH"), TEXT("HOLE"), TEXT("LAYR"), TEXT("LANE"), TEXT("NAME"), TEXT("PIEC")})
	{
		if (!Seen.Contains(Needed))
		{
			Why = FString::Printf(TEXT("it has no part %s"), Needed);
			return false;
		}
	}
	for (const FCataclysmVillagePiece& Piece : Out.Pieces)
	{
		if (!Out.Names.IsValidIndex(Piece.Name))
		{
			Why = FString::Printf(TEXT("a piece names the model %d, and the file has %d names"), Piece.Name, Out.Names.Num());
			return false;
		}
	}
	// THE HEIGHTS ARE DIFFERENCES along a row and from the row before: summed across, then down.
	Out.HighHalfCm.SetNumUninitialized(Differences.Num());
	TArray<int32> Above;
	Above.SetNumZeroed(Out.Points);
	for (int32 X = 0; X < Out.Points; ++X)
	{
		int32 Along = 0;
		for (int32 Y = 0; Y < Out.Points; ++Y)
		{
			Along += Differences[X * Out.Points + Y];
			Above[Y] += Along;
			Out.HighHalfCm[X * Out.Points + Y] = static_cast<int16>(FMath::Clamp(Above[Y], -32768, 32767));
		}
	}
	return true;
}

namespace CataclysmVillageFile
{
	/** Keeps the file's choice and its turn apart from everything else that is drawn from a dungeon's seed. */
	constexpr int32 FloorSalt = 0x56696C6C;
	constexpr int32 TurnSalt = 0x5475726E;

	/** A square grid, X first, turned by a quarter: what stood at (x, y) stands at (Side - 1 - y, x). */
	template <typename T>
	void TurnGrid(TArray<T>& Grid, int32 Side)
	{
		if (Side < 1 || Grid.Num() != Side * Side)
		{
			return;
		}
		TArray<T> Old = MoveTemp(Grid);
		Grid.SetNumUninitialized(Old.Num());
		for (int32 X = 0; X < Side; ++X)
		{
			for (int32 Y = 0; Y < Side; ++Y)
			{
				Grid[(Side - 1 - Y) * Side + X] = Old[X * Side + Y];
			}
		}
	}

	/** The one floor kept: its name, its turn and what was read. */
	struct FKept
	{
		FString Name;
		int32 Quarters = INDEX_NONE;
		TSharedPtr<const FCataclysmVillageFile> Floor;
	};
	FKept GKept;
}

void FCataclysmVillageFile::Turn(int32 InQuarters)
{
	using namespace CataclysmVillageFile;
	const int32 Times = ((InQuarters % 4) + 4) % 4;
	for (int32 Time = 0; Time < Times; ++Time)
	{
		const double Side = SideM();
		const auto Place = [Side](const FVector2D& At) { return FVector2D(Side - At.Y, At.X); };
		const auto Place3 = [Side](const FVector& At) { return FVector(Side - At.Y, At.X, At.Z); };
		const auto Cell = [this](const FIntPoint& At) { return At.X < 0 ? At : FIntPoint(Cells - 1 - At.Y, At.X); };
		TurnGrid(Walked, Cells);
		TurnGrid(Kinds, Cells);
		TurnGrid(Built, MetresASide());
		TurnGrid(HighHalfCm, Points);
		TurnGrid(Holes, Points - 1);
		TurnGrid(LaneAlongCm, Points);
		TurnGrid(LaneAsideHalfCm, Points);
		for (TPair<FName, FCataclysmVillageLayer>& Layer : Layers)
		{
			TurnGrid(Layer.Value.Values, Layer.Value.Side);
		}
		// A TURN ON THE SCREEN IS A YAW THE OTHER WAY, so a quarter of yaw is a quarter less of it.
		for (FCataclysmVillagePiece& Piece : Pieces)
		{
			Piece.PlaceM = Place3(Piece.PlaceM);
			Piece.TurnDegrees -= 90.0f;
		}
		for (FCataclysmVillageStop& Stop : Stops)
		{
			Stop.AtM = Place(Stop.AtM);
			Stop.TurnDegrees -= 90.0f;
		}
		for (FCataclysmVillageLamp& Lamp : Lamps)
		{
			Lamp.FromM = Place3(Lamp.FromM);
			Lamp.ToM = Place3(Lamp.ToM);
		}
		for (FVector2D& At : RoadM)
		{
			At = Place(At);
		}
		for (TPair<FString, FVector2D>& View : Views)
		{
			View.Value = Place(View.Value);
		}
		Start = Cell(Start);
		Stairs = Cell(Stairs);
		Boss = Cell(Boss);
		// THE CELLS FROM x0 TO x1 lie across after the turn, and those from y0 to y1 lie from Cells - y1 to Cells - y0.
		BossPlace = FIntRect(Cells - BossPlace.Max.Y, BossPlace.Min.X, Cells - BossPlace.Min.Y, BossPlace.Max.X);
		Quarters = (Quarters + 1) % 4;
	}
}

TArray<FString> FCataclysmVillageFile::Floors()
{
	TArray<FString> Found;
	IFileManager::Get().FindFiles(Found, *(Folder() / TEXT("*.cvf")), /*Files=*/true, /*Directories=*/false);
	Found.Sort();
	return Found;
}

void FCataclysmVillageFile::ChoiceOf(int32 DungeonSeed, int32 FloorNumber, int32 Count, int32& OutWhich, int32& OutQuarters)
{
	using namespace CataclysmVillageFile;
	OutWhich = 0;
	OutQuarters = 0;
	if (Count < 1)
	{
		return;
	}
	// `SeedForFloor`'s mixing (`lowbias32`), which this file cannot ask without knowing the floors' generator.
	const auto Mixed = [](int32 Seed, int32 Number)
	{
		uint32 Mix = static_cast<uint32>(Seed) * 0x9E3779B1u + static_cast<uint32>(Number) * 0x85EBCA6Bu;
		Mix ^= Mix >> 16;
		Mix *= 0x7FEB352Du;
		Mix ^= Mix >> 15;
		Mix *= 0x846CA68Bu;
		Mix ^= Mix >> 16;
		return static_cast<int32>(Mix & 0x7FFFFFFFu);
	};
	const int32 Order = Mixed(DungeonSeed, FloorSalt);
	OutWhich = Order % Count;
	for (int32 Floor = 2; Floor <= FloorNumber && Count > 1; ++Floor)
	{
		OutWhich = (OutWhich + 1 + Mixed(Order, Floor) % (Count - 1)) % Count;
	}
	OutQuarters = Mixed(Mixed(DungeonSeed, TurnSalt), FloorNumber) % 4;
}

TSharedPtr<const FCataclysmVillageFile> FCataclysmVillageFile::Turned(const FString& Name, int32 InQuarters, FString& Why)
{
	using namespace CataclysmVillageFile;
	const int32 Wanted = ((InQuarters % 4) + 4) % 4;
	if (GKept.Floor.IsValid() && GKept.Name == Name && GKept.Quarters == Wanted)
	{
		return GKept.Floor;
	}
	const TSharedRef<FCataclysmVillageFile> Read = MakeShared<FCataclysmVillageFile>();
	if (!Load(Folder() / Name, Read.Get(), Why))
	{
		return nullptr;
	}
	Read->Turn(Wanted);
	GKept.Name = Name;
	GKept.Quarters = Wanted;
	GKept.Floor = Read;
	return GKept.Floor;
}

TSharedPtr<const FCataclysmVillageFile> FCataclysmVillageFile::FloorOf(int32 DungeonSeed, int32 FloorNumber, FString& Why)
{
	// EVERY FILE OF THE FOLDER IS COUNTED. One that cannot be played is said and gives no floor: the caller carves halls instead.
	const TArray<FString> All = Floors();
	if (All.IsEmpty())
	{
		Why = FString::Printf(TEXT("there is no baked floor in %s"), *Folder());
		return nullptr;
	}
	int32 Which = 0;
	int32 Turns = 0;
	ChoiceOf(DungeonSeed, FloorNumber, All.Num(), Which, Turns);
	const TSharedPtr<const FCataclysmVillageFile> Found = Turned(All[Which], Turns, Why);
	if (Found.IsValid() && !Found->CanBePlayed())
	{
		Why = FString::Printf(TEXT("%s was baked before a floor said where its start and its stairs lie: bake it again"), *All[Which]);
		return nullptr;
	}
	return Found;
}

bool FCataclysmVillageFile::IsWalkedAt(const FVector2D& AtM) const
{
	return AtM.X >= 0.0 && AtM.Y >= 0.0 && IsWalkedCell(FMath::FloorToInt32(AtM.X / CellM), FMath::FloorToInt32(AtM.Y / CellM));
}

bool FCataclysmVillageFile::IsBuiltAt(const FVector2D& AtM) const
{
	const int32 Side = MetresASide();
	const int32 X = FMath::FloorToInt32(AtM.X);
	const int32 Y = FMath::FloorToInt32(AtM.Y);
	return X >= 0 && Y >= 0 && X < Side && Y < Side && Built[X * Side + Y] != 0;
}

namespace CataclysmVillageFile
{
	/** A grid's number at a place given in its own points, between the four points round it. */
	template <typename T>
	float Between(const TArray<T>& Grid, int32 Side, double X, double Y)
	{
		X = FMath::Clamp(X, 0.0, static_cast<double>(Side - 1));
		Y = FMath::Clamp(Y, 0.0, static_cast<double>(Side - 1));
		const int32 X0 = FMath::Min(FMath::FloorToInt32(X), Side - 2);
		const int32 Y0 = FMath::Min(FMath::FloorToInt32(Y), Side - 2);
		const double S = X - X0;
		const double T0 = Y - Y0;
		const double Low = FMath::Lerp(static_cast<double>(Grid[X0 * Side + Y0]), static_cast<double>(Grid[(X0 + 1) * Side + Y0]), S);
		const double High = FMath::Lerp(static_cast<double>(Grid[X0 * Side + Y0 + 1]), static_cast<double>(Grid[(X0 + 1) * Side + Y0 + 1]), S);
		return static_cast<float>(FMath::Lerp(Low, High, T0));
	}
}

float FCataclysmVillageFile::HighAt(const FVector2D& AtM) const
{
	return CataclysmVillageFile::Between(HighHalfCm, Points, AtM.X / StepM, AtM.Y / StepM) / 200.0f;
}

float FCataclysmVillageFile::LayerAt(const FName& Layer, const FVector2D& AtM) const
{
	const FCataclysmVillageLayer* Found = Layers.Find(Layer);
	if (!Found || Found->Side < 2)
	{
		return 0.0f;
	}
	const double PointsAMetre = (Found->Side - 1) / static_cast<double>(SideM());
	return CataclysmVillageFile::Between(Found->Values, Found->Side, AtM.X * PointsAMetre, AtM.Y * PointsAMetre) / 255.0f;
}

int32 FCataclysmVillageFile::SquaresDrawn() const
{
	int32 Drawn = 0;
	for (const uint8 Hole : Holes)
	{
		Drawn += Hole == 0 ? 1 : 0;
	}
	return Drawn;
}
