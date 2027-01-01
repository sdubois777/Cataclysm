// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Cataclysm.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmTownGround.h"
#include "Dungeon/CataclysmTownPieces.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * WHOLE FLOORS OF THE VOID'S TOWN IN THE GAME: `Cataclysm.TownFloor <folder> pictures` and `Cataclysm.TownFloor <folder> cost` in the sandbox, for a
 * machine turn (`tools/void_town_floor.py` starts both). The floor is the game's own, `ACataclysmDungeonFloor` with a town's plan, far from everything in
 * the sandbox; the player's own camera looks at it.
 *
 * `pictures`: the light first. A place is chosen from which ground in the sun and ground in the shade of a house are seen, and the sun's and the sky's
 * strength and colour are moved until both are as light and as grey as on the approved pictures. In that light the places of two floors, each floor from
 * high above, one place with a weaker and a stronger sky, a walk of thirty seconds and one of fourteen along an edge.
 * `cost`: one place among twelve creatures, with parts of the floor taken away in turn, three rounds.
 * It ends the game. Not in a shipped game.
 */
namespace CataclysmTownFloor
{
	constexpr int32 FramesBefore = 240;
	constexpr int32 FramesAfterTheLight = 90;
	constexpr int32 FramesAFileRests = 12;
	constexpr int32 MostFramesForAFile = 1800;
	constexpr int32 GameFramesASecond = 60;
	constexpr int32 WalkSeconds = 30;
	constexpr int32 EdgeWalkSeconds = 14;
	constexpr int32 CostFrames = 330;
	constexpr int32 CostFramesNotCounted = 130;
	constexpr int32 CostRounds = 3;
	constexpr int32 Creatures = 12;

	/** Where the light goes, as `ACataclysmTownGround` has it. */
	const FVector SunGoes = FVector(0.24, 0.62, -0.75).GetSafeNormal();

	/** Where the floor's middle stands in the sandbox. */
	const FVector Stands(60000.0, 60000.0, 2500.0);

	struct FShot
	{
		FString Name;
		int32 Seed = 1;
		FIntPoint Cell = FIntPoint(0, 0);
		/** From high above, over the floor's middle. */
		bool bHigh = false;
		/** The ground is measured in the sun and in a house's shade, without creatures. */
		bool bTells = false;
	};

	enum class EPhase : uint8
	{
		Stand,
		Stills,
		Walk,
		Cost,
	};

	struct FFilm
	{
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		bool bCost = false;

		/** Only the views of `InShort`, one walk and the whole floor's cost. */
		bool bShort = false;
		EPhase Phase = EPhase::Stand;
		double Began = 0.0;
		int32 Frame = 0;
		int32 Shot = 0;
		TArray<FShot> Shots;
		int32 Pictures = 0;
		FString Asked;
		int32 AskedFor = 0;
		int64 AskedSize = -1;
		int32 AskedRests = 0;

		TWeakObjectPtr<ACataclysmDungeonFloor> Floor;
		int32 Seed = 0;
		TWeakObjectPtr<ACameraActor> Camera;
		TArray<TWeakObjectPtr<ACataclysmVoidlingCharacter>> Crowd;
		FCataclysmTownLight Light;
		TArray<FVector> Sunny;
		TArray<FVector> Shady;

		/** The second walk, along an edge. */
		bool bAlongAnEdge = false;
		TArray<FVector> Way;
		int32 Next = 0;
		int32 Stuck = 0;
		FVector Last = FVector::ZeroVector;

		TArray<float> CardMs;
		TArray<float> GameMs;
		TArray<TArray<float>> CardOf;
		TArray<TArray<float>> GameOf;
	};

	const TCHAR* const States[] = {TEXT("the whole floor"), TEXT("without the small shadows"), TEXT("the ground in plain grey"), TEXT("without the depth"), TEXT("without the houses"), TEXT("without ground, side and depth"),
								   TEXT("without grass, stones and slates"), TEXT("without what hangs and the dust"), TEXT("without the clods"), TEXT("without the chapel's stone"), TEXT("without the arms and what grows"), TEXT("without the arms' shadow")};

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	float MiddleOf(TArray<float> Values)
	{
		Values.Sort();
		return Values.IsEmpty() ? 0.0f : Values[Values.Num() / 2];
	}

	ACataclysmTownGround* TownOf(const FFilm& Film)
	{
		return Film.Floor.IsValid() ? Cast<ACataclysmTownGround>(Film.Floor->OpenGround()) : nullptr;
	}

	/** The town that is the last floor of its dungeon, with its chapel kept for the boss and the burning city under it. */
	constexpr int32 LastFloorsSeed = 30;

	/** What a short film takes. */
	const TCHAR* const InShort[] = {TEXT("light"), TEXT("seed1_start"), TEXT("seed1_street"), TEXT("seed1_square"), TEXT("seed1_chapel_inside"), TEXT("seed1_chapel_outside"), TEXT("seed1_arm_house"), TEXT("seed1_things"),
									TEXT("seed2_street"), TEXT("seed2_arm_house"), TEXT("seed2_things"), TEXT("last_rim"), TEXT("last_city")};

	FCataclysmFloorPlan PlanOf(int32 Seed)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.FloorNumber = 1;
		Request.Layout = ECataclysmFloorLayout::VoidTown;
		Request.bExitAlongTheWalk = true; // As in play.
		Request.bBossRoom = Seed == LastFloorsSeed;
		return FCataclysmFloorGenerator::Generate(Request);
	}

	int32 Near(const FCataclysmFloorPlan& Plan, FIntPoint Cell, int32 Reach, ECataclysmTownCell Kind)
	{
		int32 Found = 0;
		for (int32 Index = 0; Index < (2 * Reach + 1) * (2 * Reach + 1); ++Index)
		{
			const int32 Other = Plan.IndexOf(Cell + FIntPoint(Index % (2 * Reach + 1) - Reach, Index / (2 * Reach + 1) - Reach));
			Found += (Other == INDEX_NONE ? ECataclysmTownCell::Depth : Plan.Town.Cells[Other]) == Kind ? 1 : 0;
		}
		return Found;
	}

	/** The plan as one walks it: where a group stands there is no ground. */
	FCataclysmFloorPlan RoundTheGroups(const FCataclysmFloorPlan& Plan)
	{
		FCataclysmFloorPlan Out = Plan;
		for (const FIntPoint& Cell : Plan.TakenCells)
		{
			Out.Fill(Cell);
		}
		return Out;
	}

	/** The walked cell that is worth most, of those nothing stands in. */
	FIntPoint Best(const FCataclysmFloorPlan& Plan, TFunctionRef<int32(const FIntPoint&)> Worth)
	{
		FIntPoint Found = Plan.Entrance;
		int32 Most = MIN_int32;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			const int32 This = Plan.IsFloor(Cell) && !Plan.TakenCells.Contains(Cell) ? Worth(Cell) : MIN_int32;
			if (This > Most)
			{
				Most = This;
				Found = Cell;
			}
		}
		return Found;
	}

	/** The walked cell nearest to a place, `Plan`'s cells counted from its middle. `bInside`: one of the chapel's, or none of them. */
	FIntPoint Nearest(const FCataclysmFloorPlan& Plan, const FVector2D& Place, TOptional<bool> bInside = TOptional<bool>())
	{
		const float Cell = FCataclysmFloorGenerator::CellSizeCm;
		return Best(Plan, [&](const FIntPoint& At)
		{
			const FVector2D Middle((At.X + 0.5 - Plan.Width * 0.5) * Cell, (At.Y + 0.5 - Plan.Height * 0.5) * Cell);
			const int32 Wrong = bInside && *bInside != Plan.Town.ChapelRoom.Contains(At) ? 1000000 : 0;
			return -static_cast<int32>(FVector2D::Distance(Middle, Place)) - Wrong;
		});
	}

	/** Where what stands is looked at: 4 the chapel's wall where something breeds, 5 the same wall's outer side, 6 an arm at an edge, 7 a house with an arm round it, 8 an arm whose shadow falls on the way beside it, 9 a stall or a cart, 10 the burning city. */
	FIntPoint CellBefore(const FCataclysmFloorPlan& Plan, int32 Place)
	{
		const FCataclysmTownStanding Standing = FCataclysmTownStanding::Of(Plan);
		const TConstArrayView<FCataclysmTownPieceRow> Rows = CataclysmTownPieces::All();
		const auto First = [&](std::initializer_list<ECataclysmTownPieceKind> Kinds) -> TOptional<FVector2D>
		{
			for (const ECataclysmTownPieceKind Kind : Kinds)
			{
				for (const FCataclysmTownPlaced& One : Standing.Pieces)
				{
					if (Rows[One.Row].Kind == Kind)
					{
						return FVector2D(One.Place.GetLocation());
					}
				}
			}
			return TOptional<FVector2D>();
		};
		using EKind = ECataclysmTownPieceKind;
		switch (Place)
		{
		case 4:
			return Nearest(Plan, First({EKind::GrowthOnWall, EKind::Altar}).Get(FVector2D::ZeroVector), true);
		case 5:
			return Nearest(Plan, First({EKind::Buttress, EKind::Door}).Get(FVector2D::ZeroVector), false);
		case 8:
			for (const FCataclysmTownPlaced& One : Standing.Pieces)
			{
				const FVector2D Foot(One.Place.GetLocation());
				const FIntPoint Right = Nearest(Plan, Foot + FVector2D(0.0, 380.0));
				if (Rows[One.Row].Kind == EKind::ArmStanding && FVector2D::Distance(Foot + FVector2D(0.0, 380.0), FVector2D((Right.X + 0.5 - Plan.Width * 0.5) * FCataclysmFloorGenerator::CellSizeCm, (Right.Y + 0.5 - Plan.Height * 0.5) * FCataclysmFloorGenerator::CellSizeCm)) < 290.0)
				{
					return Right;
				}
			}
			return Plan.Entrance;
		case 9:
			return Nearest(Plan, First({EKind::Stall, EKind::Wagon, EKind::Well}).Get(FVector2D::ZeroVector) - FVector2D(300.0, 0.0));
		case 10:
			return Nearest(Plan, FVector2D(Standing.City.Get(FVector::ZeroVector)) - FVector2D(1000.0, 0.0));
		case 6:
			return Nearest(Plan, First({EKind::ArmOverEdge, EKind::ArmStanding}).Get(FVector2D::ZeroVector) - FVector2D(520.0, 0.0));
		case 11:
		{
			// AT THE RIM: the walked cell nearest to the pit that is not behind it, so that the city lies before the player and under him.
			const FVector2D Pit(Standing.City.Get(FVector::ZeroVector));
			return Best(Plan, [&](const FIntPoint& At)
			{
				const FVector2D Middle = FVector2D(At.X + 0.5 - Plan.Width * 0.5, At.Y + 0.5 - Plan.Height * 0.5) * FCataclysmFloorGenerator::CellSizeCm;
				return -static_cast<int32>((Middle - Pit).Size()) - (Middle.X > Pit.X - 300.0 ? 100000 : 0) - static_cast<int32>(FMath::Abs(Middle.Y - Pit.Y) * 0.5);
			});
		}
		default:
		{
			// WHERE THE ARM IS THICK and the house beside it are before the player, of all arms round a house the one he comes nearest to.
			FIntPoint Chosen = Nearest(Plan, First({EKind::House}).Get(FVector2D::ZeroVector) - FVector2D(620.0, 0.0));
			double Least = 1.0e9;
			for (const FCataclysmTownPlaced& One : Standing.Pieces)
			{
				if (Rows[One.Row].Kind != EKind::ArmRoundHouse)
				{
					continue;
				}
				double Thick = 0.0;
				FVector2D Where = FVector2D::ZeroVector;
				for (const FCataclysmTownPiecePart& Part : FCataclysmTownStanding::PartsOf(One))
				{
					if (Part.LowCm < 250.0 && Part.HighCm > 30.0 && Part.Half.Y > Thick)
					{
						Thick = Part.Half.Y;
						Where = Part.Middle;
					}
				}
				const FVector2D Before = Where * 0.6 + FVector2D(One.Place.GetLocation()) * 0.4 - FVector2D(450.0, 0.0);
				const FIntPoint At = Nearest(Plan, Before);
				const double Off = (FVector2D(At.X + 0.5 - Plan.Width * 0.5, At.Y + 0.5 - Plan.Height * 0.5) * FCataclysmFloorGenerator::CellSizeCm - Before).Size();
				if (Thick > 0.0 && Off < Least)
				{
					Least = Off;
					Chosen = At;
				}
			}
			return Chosen;
		}
		}
	}

	/** The places the turn is asked for: a street, the square, the chapel, an edge. */
	FIntPoint CellFor(const FCataclysmFloorPlan& Plan, int32 Place)
	{
		return Best(Plan, [&](const FIntPoint& Cell)
		{
			const ECataclysmTownCell Kind = Plan.Town.Cells[Plan.IndexOf(Cell)];
			const int32 Depth = Near(Plan, Cell, 2, ECataclysmTownCell::Depth);
			switch (Place)
			{
			case 0:
				return Kind == ECataclysmTownCell::Street ? 3 * Near(Plan, Cell, 2, ECataclysmTownCell::Street) + 2 * Near(Plan, Cell, 3, ECataclysmTownCell::House) - 5 * Depth : -1000;
			case 1:
				// TO THE LEFT OF AND BEFORE THE FOUNTAIN, so that it and its rings are in the picture.
				return -static_cast<int32>((Cell - Plan.Town.Fountain - FIntPoint(-1, -1)).SizeSquared());
			case 2:
				return -static_cast<int32>((Cell - (Plan.Town.ChapelRoom.Min + Plan.Town.ChapelRoom.Max) / 2).SizeSquared());
			default:
				// HALF OF WHAT IS SEEN, so that ground is in the picture on both sides of the depth.
				return -4 * FMath::Abs(Depth - 11) + Near(Plan, Cell, 2, ECataclysmTownCell::Street);
			}
		});
	}

	bool IsInTheShade(const TArray<FCataclysmTownSolid>& Solids, const FVector& Place)
	{
		for (const FCataclysmTownSolid& Solid : Solids)
		{
			if (FVector::DistSquared2D(Solid.Foot, Place) > FMath::Square(1900.0))
			{
				continue;
			}
			const FVector Turned = FRotator(0.0, -Solid.YawDegrees, 0.0).RotateVector(Place - Solid.Foot), Toward = FRotator(0.0, -Solid.YawDegrees, 0.0).RotateVector(-SunGoes);
			for (double Far = 10.0; Turned.Z + Toward.Z * Far < Solid.Size.Z; Far += 25.0)
			{
				const FVector At = Turned + Toward * Far;
				if (FMath::Abs(At.X) < Solid.Size.X * 0.5 && FMath::Abs(At.Y) < Solid.Size.Y * 0.5)
				{
					return true;
				}
			}
		}
		return false;
	}

	/** The walked cell with both sun and shade round it, and the places on the ground that are in the one and in the other. */
	FIntPoint FindTheLightsPlace(FFilm& Film, const FCataclysmFloorPlan& Plan)
	{
		const TArray<FCataclysmTownSolid> Solids = ACataclysmTownGround::SolidsOf(Plan);
		FIntPoint Chosen = Plan.Entrance;
		int32 Most = -1;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell) || Near(Plan, Cell, 2, ECataclysmTownCell::Depth) > 0)
			{
				continue;
			}
			TArray<FVector> Lit, Dark;
			const FVector Middle = Film.Floor->WorldOfCell(Cell) - Stands;
			for (int32 K = 0; K < 17 * 17; ++K)
			{
				// Six metres to both sides, three before and three behind: all of it is on the screen.
				const FVector Off((K % 17 - 8) * 37.0, (K / 17 - 8) * 75.0, 0.0), Place = Middle + Off;
				if (Off.Size2D() < 190.0 || !Plan.IsFloor(Film.Floor->CellOfWorld(Place + Stands)))
				{
					continue;
				}
				(IsInTheShade(Solids, Place) ? Dark : Lit).Add(Place + Stands);
			}
			const int32 Worth = FMath::Min(Lit.Num(), 2 * Dark.Num()) + (Plan.Town.Cells[Index] == ECataclysmTownCell::Street ? 20 : 0);
			if (Worth > Most)
			{
				Most = Worth;
				Chosen = Cell;
				Film.Sunny = MoveTemp(Lit);
				Film.Shady = MoveTemp(Dark);
			}
		}
		UE_LOG(LogCataclysm, Display, TEXT("TOWN FLOOR LIGHT: measured at cell (%d, %d): %d places in the sun, %d in the shade"), Chosen.X, Chosen.Y, Film.Sunny.Num(), Film.Shady.Num());
		return Chosen;
	}

	bool BuildFloor(FFilm& Film, UWorld& World, int32 Seed)
	{
		if (!Film.Floor.IsValid())
		{
			FActorSpawnParameters How;
			How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Film.Floor = World.SpawnActor<ACataclysmDungeonFloor>(Stands, FRotator::ZeroRotator, How);
		}
		const double Before = FPlatformTime::Seconds();
		if (!Film.Floor.IsValid() || !Film.Floor->Build(PlanOf(Seed)) || !TownOf(Film))
		{
			UE_LOG(LogCataclysm, Error, TEXT("TOWN FLOOR: the floor of seed %d could not be built"), Seed);
			return false;
		}
		Film.Seed = Seed;
		UE_LOG(LogCataclysm, Display, TEXT("TOWN FLOOR BUILT: seed %d in %.0f ms, its ground %.0f ms of it, %lld triangles"), Seed, (FPlatformTime::Seconds() - Before) * 1000.0, TownOf(Film)->RaisedInMs(),
			   TownOf(Film)->TriangleCount());
		return true;
	}

	/** Black enemies round a cell, which only stand there. */
	void Crowd(FFilm& Film, UWorld& World, const FIntPoint& Round, int32 Many)
	{
		for (const TWeakObjectPtr<ACataclysmVoidlingCharacter>& Old : Film.Crowd)
		{
			if (Old.IsValid())
			{
				Old->Destroy();
			}
		}
		Film.Crowd.Reset();
		const FVector Middle = Film.Floor->WorldOfCell(Round);
		FRandomStream Luck(7);
		for (int32 Try = 0; Try < 400 && Film.Crowd.Num() < Many; ++Try)
		{
			const FVector At = Middle + FVector(Luck.FRandRange(-350.0f, 620.0f), Luck.FRandRange(-800.0f, 800.0f), 0.0);
			if (FVector::Dist2D(At, Middle) < 240.0 || !Film.Floor->GetPlan().IsFloor(Film.Floor->CellOfWorld(At))
				|| Film.Crowd.ContainsByPredicate([&At](const TWeakObjectPtr<ACataclysmVoidlingCharacter>& Old) { return Old.IsValid() && FVector::Dist2D(Old->GetActorLocation(), At) < 190.0; }))
			{
				continue;
			}
			const FTransform Place(FRotator(0.0, Luck.FRandRange(150.0f, 240.0f), 0.0), At + FVector(0.0, 0.0, ACataclysmVoidlingCharacter::VoidlingCapsuleHalfHeight));
			if (ACataclysmVoidlingCharacter* const One = World.SpawnActorDeferred<ACataclysmVoidlingCharacter>(ACataclysmVoidlingCharacter::StaticClass(), Place, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn))
			{
				One->FinishSpawning(Place);
				One->DetachFromControllerPendingDestroy();
				One->GetCharacterMovement()->bRunPhysicsWithNoController = true;
				Film.Crowd.Add(One);
			}
		}
	}

	void Put(FFilm& Film, UWorld& World, APlayerController& Controller, APawn& Body, const FShot& Shot)
	{
		if (ACharacter* const Walker = Cast<ACharacter>(&Body))
		{
			Walker->GetCharacterMovement()->StopMovementImmediately();
		}
		Body.TeleportTo(Film.Floor->WorldOfCell(Shot.Cell) + FVector(0.0, 0.0, Body.GetSimpleCollisionHalfHeight() + 2.0), FRotator::ZeroRotator, /*bIsATest=*/false, /*bNoCheck=*/true);
		if (!Shot.bHigh)
		{
			Controller.SetViewTarget(&Body);
		}
		else
		{
			if (!Film.Camera.IsValid())
			{
				Film.Camera = World.SpawnActor<ACameraActor>(Stands, FRotator::ZeroRotator);
			}
			if (ACameraActor* const Camera = Film.Camera.Get())
			{
				const FRotator Down(-72.0, 0.0, 0.0);
				Camera->SetActorLocationAndRotation(Stands - Down.Vector() * 23000.0, Down);
				Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
				Camera->GetCameraComponent()->SetFieldOfView(75.0f);
				Controller.SetViewTarget(Camera);
			}
		}
		if (Controller.PlayerCameraManager)
		{
			Controller.PlayerCameraManager->SetGameCameraCutThisFrame();
		}
	}

	/** The mean colour of places of the world in a picture of the screen, of 255, and how many of them it shows. */
	FVector3f MeanOf(const FImage& Picture, const APlayerController& Controller, const TArray<FVector>& Places, int32& Seen)
	{
		int32 Wide = 1, High = 1;
		Controller.GetViewportSize(Wide, High);
		const TArrayView64<const FColor> Points = const_cast<FImage&>(Picture).AsBGRA8();
		FVector3f Sum = FVector3f::ZeroVector;
		Seen = 0;
		for (const FVector& Place : Places)
		{
			FVector2D On;
			if (!Controller.ProjectWorldLocationToScreen(Place, On))
			{
				continue;
			}
			const int32 X = FMath::RoundToInt32(On.X * Picture.SizeX / FMath::Max(1, Wide)), Y = FMath::RoundToInt32(On.Y * Picture.SizeY / FMath::Max(1, High));
			if (X < 8 || Y < 8 || X + 8 >= Picture.SizeX || Y + 8 >= Picture.SizeY)
			{
				continue;
			}
			// A SQUARE OF 13 POINTS, so that a place is no single stone.
			for (int32 K = 0; K < 169; ++K)
			{
				const FColor& Here = Points[static_cast<int64>(Y + K / 13 - 6) * Picture.SizeX + X + K % 13 - 6];
				Sum += FVector3f(Here.R, Here.G, Here.B) / 169.0f;
			}
			++Seen;
		}
		return Seen ? Sum / static_cast<float>(Seen) : Sum;
	}

	/** A way over the floor: from where one comes in to the square, to the chapel and to the way down, a cell beside the ground's end only where it must. */
	void FindAWay(FFilm& Film)
	{
		const FCataclysmFloorPlan Plan = RoundTheGroups(Film.Floor->GetPlan());
		Film.Way.Reset();
		FIntPoint From = Plan.Entrance;
		for (const FIntPoint& To : {CellFor(Plan, 1), CellFor(Plan, 2), Plan.Exit, CellFor(Plan, 3)})
		{
			TArray<int32> Cost, Before;
			Cost.Init(MAX_int32, Plan.Cells.Num());
			Before.Init(INDEX_NONE, Plan.Cells.Num());
			// From the end to the beginning, so that the way can be read forward. The grid is small: every cell is looked at until nothing grows cheaper.
			Cost[Plan.IndexOf(To)] = 0;
			for (bool bChanged = true; bChanged;)
			{
				bChanged = false;
				for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
				{
					const FIntPoint Cell = Plan.CellAt(Index);
					if (!Plan.IsFloor(Cell))
					{
						continue;
					}
					int32 Open = 0;
					for (int32 Side = 0; Side < 9; ++Side)
					{
						Open += Plan.IsFloor(Cell + FIntPoint(Side % 3 - 1, Side / 3 - 1)) ? 1 : 0;
					}
					for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
					{
						const int32 Other = Plan.IndexOf(Cell + Step);
						if (Other != INDEX_NONE && Cost[Other] != MAX_int32 && Cost[Other] + 1 + 9 - Open < Cost[Index])
						{
							Cost[Index] = Cost[Other] + 1 + 9 - Open;
							Before[Index] = Other;
							bChanged = true;
						}
					}
				}
			}
			for (int32 At = Plan.IndexOf(From); At != INDEX_NONE; At = Before[At])
			{
				Film.Way.Add(Film.Floor->WorldOfCell(Plan.CellAt(At)));
			}
			From = To;
		}
	}

	/** The longest way from cell to cell where each has the depth beside it, from the cell where the edge's picture is taken. */
	void FindAWayAlongAnEdge(FFilm& Film)
	{
		const FCataclysmFloorPlan Plan = RoundTheGroups(Film.Floor->GetPlan());
		const auto IsBeside = [&Plan](const FIntPoint& Cell) { return Plan.IsFloor(Cell) && Near(Plan, Cell, 1, ECataclysmTownCell::Depth) > 0; };
		const auto Spread = [&](const FIntPoint& From, TArray<int32>& Before)
		{
			Before.Init(INDEX_NONE, Plan.Cells.Num());
			TArray<FIntPoint> Round = {From};
			Before[Plan.IndexOf(From)] = Plan.IndexOf(From);
			for (int32 Next = 0; Next < Round.Num(); ++Next)
			{
				const FIntPoint Here = Round[Next];
				for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
				{
					const FIntPoint To = Here + Step;
					if (IsBeside(To) && Before[Plan.IndexOf(To)] == INDEX_NONE)
					{
						Before[Plan.IndexOf(To)] = Plan.IndexOf(Here);
						Round.Add(To);
					}
				}
			}
			return Round.Last();
		};
		TArray<int32> Before;
		const FIntPoint Seen = CellFor(Plan, 3);
		const FIntPoint Start = Best(Plan, [&](const FIntPoint& Cell) { return IsBeside(Cell) ? -static_cast<int32>((Cell - Seen).SizeSquared()) : -1000000; });
		const FIntPoint End = Spread(Start, Before), Other = Spread(End, Before);
		Film.Way.Reset();
		for (int32 At = Plan.IndexOf(Other); At != INDEX_NONE; At = Before[At] == At ? INDEX_NONE : Before[At])
		{
			Film.Way.Add(Film.Floor->WorldOfCell(Plan.CellAt(At)));
		}
		UE_LOG(LogCataclysm, Display, TEXT("TOWN FLOOR: a walk along an edge over %d cells, from (%d, %d) to (%d, %d)"), Film.Way.Num(), Other.X, Other.Y, End.X, End.Y);
	}

	void SetControl(const TCHAR* Name, const TCHAR* Value)
	{
		if (IConsoleVariable* const Found = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Found->Set(Value, ECVF_SetByConsole);
		}
	}

	bool Stand(FFilm& Film, UWorld& World)
	{
		if (!BuildFloor(Film, World, 1))
		{
			return false;
		}
		const TCHAR* const Names[] = {TEXT("street"), TEXT("square"), TEXT("chapel"), TEXT("edge"), TEXT("chapel_inside"), TEXT("chapel_outside"), TEXT("arm"), TEXT("arm_house"), TEXT("arm_beside"), TEXT("things")};
		const FCataclysmFloorPlan& First = Film.Floor->GetPlan();
		const FIntPoint ForTheLight = FindTheLightsPlace(Film, First);
		FShot& Told = Film.Shots.AddDefaulted_GetRef();
		Told.Name = TEXT("light");
		Told.Cell = ForTheLight;
		Told.bTells = true;
		for (int32 Seed = 1; Seed <= 2; ++Seed)
		{
			const FCataclysmFloorPlan Plan = PlanOf(Seed);
			const auto Add = [&](const TCHAR* Name, const FIntPoint& Cell) -> FShot&
			{
				FShot& One = Film.Shots.AddDefaulted_GetRef();
				One.Name = FString::Printf(TEXT("seed%d_%s"), Seed, Name);
				One.Seed = Seed;
				One.Cell = Cell;
				return One;
			};
			Add(TEXT("start"), Plan.Entrance);
			for (int32 Place = 0; Place < static_cast<int32>(UE_ARRAY_COUNT(Names)); ++Place)
			{
				Add(Names[Place], Place < 4 ? CellFor(Plan, Place) : CellBefore(Plan, Place));
			}
			Add(TEXT("above"), Plan.Entrance).bHigh = true;
		}
		const FCataclysmFloorPlan Last = PlanOf(LastFloorsSeed);
		const FIntPoint Places[] = {CellBefore(Last, 11), CellBefore(Last, 10), CellFor(Last, 2), Last.Entrance};
		const TCHAR* const Called[] = {TEXT("last_rim"), TEXT("last_city"), TEXT("last_chapel"), TEXT("last_above")};
		for (int32 Number = 0; Number < 4; ++Number)
		{
			FShot& One = Film.Shots.AddDefaulted_GetRef();
			One.Name = Called[Number];
			One.Seed = LastFloorsSeed;
			One.Cell = Places[Number];
			One.bHigh = Number == 3;
		}
		if (Film.bShort)
		{
			Film.Shots.RemoveAll([](const FShot& One)
			{
				for (const TCHAR* const Kept : InShort)
				{
					if (One.Name == Kept)
					{
						return false;
					}
				}
				return true;
			});
		}
		return true;
	}

	/** One frame. False when it is over, well or badly. */
	bool StepOn(FFilm& Film, bool& bFailed)
	{
		UWorld* const World = Film.World.Get();
		APlayerController* const Controller = World ? World->GetFirstPlayerController() : nullptr;
		APawn* const Body = Controller ? Controller->GetPawn() : nullptr;
		if (!World || !Body || !GEngine || !GEngine->GameViewport || !GEngine->GameViewport->Viewport)
		{
			bFailed = !World || FPlatformTime::Seconds() - Film.Began > 180.0;
			if (bFailed)
			{
				UE_LOG(LogCataclysm, Error, TEXT("TOWN FLOOR: no player came into the level; start it on the sandbox level, L_Sandbox"));
			}
			return !bFailed;
		}
		if (AHUD* const Painted = Controller->GetHUD())
		{
			Painted->bShowHUD = false;
		}
		switch (Film.Phase)
		{
		case EPhase::Stand:
		{
			if (!Stand(Film, *World))
			{
				bFailed = true;
				return false;
			}
			Film.Phase = Film.bCost ? EPhase::Cost : EPhase::Stills;
			Film.Frame = 0;
			return true;
		}
		case EPhase::Stills:
		{
			if (!Film.Shots.IsValidIndex(Film.Shot))
			{
				Film.Phase = EPhase::Walk;
				Film.Frame = 0;
				return true;
			}
			const FShot& Shot = Film.Shots[Film.Shot];
			if (Film.Frame++ == 0)
			{
				if (Shot.Seed != Film.Seed && !BuildFloor(Film, *World, Shot.Seed))
				{
					bFailed = true;
					return false;
				}
				Put(Film, *World, *Controller, *Body, Shot);
				if (!Shot.bTells)
				{
					Crowd(Film, *World, Shot.Cell, Shot.bHigh ? 0 : 2);
				}
				ACataclysmTownGround::SetTheLight(World, Film.Light);
				Film.Asked.Reset();
				return true;
			}
			if (Film.Asked.IsEmpty())
			{
				if (Film.Frame < (Film.Shot == 0 ? FramesBefore : FramesAfterTheLight) || ShadersLeft())
				{
					return true;
				}
				Film.Asked = Film.Folder / (Shot.Name + TEXT(".png"));
				Film.AskedFor = 0;
				Film.AskedSize = -1;
				Film.AskedRests = 0;
				IFileManager::Get().Delete(*Film.Asked, /*RequireExists=*/false, /*EvenReadOnly=*/true, /*Quiet=*/true);
				FScreenshotRequest::RequestScreenshot(Film.Asked, /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
				return true;
			}
			const int64 Size = IFileManager::Get().FileSize(*Film.Asked);
			Film.AskedRests = Size > 0 && Size == Film.AskedSize ? Film.AskedRests + 1 : 0;
			Film.AskedSize = Size;
			if (Film.AskedRests < FramesAFileRests)
			{
				if (++Film.AskedFor > MostFramesForAFile)
				{
					UE_LOG(LogCataclysm, Error, TEXT("TOWN FLOOR: the picture %s was never written"), *Film.Asked);
					bFailed = true;
					return false;
				}
				return true;
			}
			if (Shot.bTells)
			{
				FImage Picture;
				int32 Lit = 0, Dark = 0;
				if (FImageUtils::LoadImage(*Film.Asked, Picture) && Picture.Format == ERawImageFormat::BGRA8)
				{
					const FVector3f Sun = MeanOf(Picture, *Controller, Film.Sunny, Lit), Shade = MeanOf(Picture, *Controller, Film.Shady, Dark);
					UE_LOG(LogCataclysm, Display, TEXT("TOWN FLOOR LIGHT: %s: in the sun %.1f, %.1f, %.1f of 255 (%d places), in the shade %.1f, %.1f, %.1f (%d); the sun %.3f, the sky %.3f, into the shade %.3f"), *Shot.Name,
						   Sun.X, Sun.Y, Sun.Z, Lit, Shade.X, Shade.Y, Shade.Z, Dark, Film.Light.Sun, Film.Light.Sky, Film.Light.IntoTheShade);
				}
				if (Lit < 20 || Dark < 8)
				{
					UE_LOG(LogCataclysm, Error, TEXT("TOWN FLOOR: too little ground was seen in the sun (%d) or in the shade (%d) to measure the light"), Lit, Dark);
				}
			}
			UE_LOG(LogCataclysm, Display, TEXT("TOWN FLOOR VIEW: %s, seed %d, cell (%d, %d), the feet %.1f cm over the ground"), *Shot.Name, Shot.Seed, Shot.Cell.X, Shot.Cell.Y,
				   Body->GetActorLocation().Z - Body->GetSimpleCollisionHalfHeight() - Stands.Z);
			++Film.Pictures;
			++Film.Shot;
			Film.Frame = 0;
			return true;
		}
		case EPhase::Walk:
		{
			if (Film.Frame == 0)
			{
				Crowd(Film, *World, FIntPoint(0, 0), 0);
				ACataclysmTownGround::SetTheLight(World, Film.Light);
				FShot First;
				First.Cell = Film.Floor->GetPlan().Entrance;
				if (Film.bAlongAnEdge)
				{
					FindAWayAlongAnEdge(Film);
					First.Cell = Film.Way.IsEmpty() ? First.Cell : Film.Floor->CellOfWorld(Film.Way[0]);
				}
				else
				{
					FindAWay(Film);
				}
				Put(Film, *World, *Controller, *Body, First);
				Film.Stuck = 0;
				Film.Next = 1;
				// THE GAME'S TIME and not the machine's: every frame is a sixtieth, however long its picture takes to write.
				FApp::SetFixedDeltaTime(1.0 / GameFramesASecond);
				FApp::SetUseFixedTimeStep(true);
			}
			const int32 Since = Film.Frame++ - FramesAfterTheLight;
			if (Since < 0)
			{
				return true;
			}
			if (Since % 2 == 0)
			{
				FScreenshotRequest::RequestScreenshot(Film.Folder / (Film.bAlongAnEdge ? TEXT("walk_edge") : TEXT("walk")) / FString::Printf(TEXT("%05d.png"), Since / 2), /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
				++Film.Pictures;
			}
			const FVector At = Body->GetActorLocation();
			while (Film.Next < Film.Way.Num() && FVector::Dist2D(At, Film.Way[Film.Next]) < 220.0)
			{
				++Film.Next;
			}
			Film.Stuck = FVector::Dist2D(At, Film.Last) < 0.5 ? Film.Stuck + 1 : 0;
			Film.Last = At;
			const bool bStuck = Film.Stuck > 2 * GameFramesASecond;
			if (Film.Next >= Film.Way.Num() || bStuck || Since >= (Film.bAlongAnEdge ? EdgeWalkSeconds : WalkSeconds) * GameFramesASecond)
			{
				UE_LOG(LogCataclysm, Display, TEXT("TOWN FLOOR: the walk ended after %.1f s at place %d of %d%s"), static_cast<float>(Since) / GameFramesASecond, Film.Next, Film.Way.Num(), bStuck ? TEXT(", STUCK") : TEXT(""));
				FApp::SetUseFixedTimeStep(false);
				bFailed = bStuck;
				if (!bStuck && !Film.bAlongAnEdge && !Film.bShort)
				{
					Film.bAlongAnEdge = true;
					Film.Frame = 0;
					return true;
				}
				return false;
			}
			Body->AddMovementInput((Film.Way[Film.Next] - At).GetSafeNormal2D(), 1.0f, /*bForce=*/false);
			return true;
		}
		case EPhase::Cost:
		{
			const int32 StateCount = Film.bShort ? 1 : static_cast<int32>(UE_ARRAY_COUNT(States));
			ACataclysmTownGround* const Town = TownOf(Film);
			if (Film.Frame == 0)
			{
				if (ShadersLeft())
				{
					return true;
				}
				FShot First;
				First.Cell = CellFor(Film.Floor->GetPlan(), 3);
				Put(Film, *World, *Controller, *Body, First);
				Crowd(Film, *World, First.Cell, Creatures);
				UE_LOG(LogCataclysm, Display, TEXT("TOWN FLOOR: %d creatures stand round cell (%d, %d)"), Film.Crowd.Num(), First.Cell.X, First.Cell.Y);
				SetControl(TEXT("r.VSync"), TEXT("0"));
				SetControl(TEXT("t.MaxFPS"), TEXT("0"));
				// THE TIMES ARE FILLED ONLY WHILE THE LINE THAT SHOWS THEM IS ON.
				GEngine->Exec(World, TEXT("stat unit"));
				Film.CardOf.SetNum(StateCount);
				Film.GameOf.SetNum(StateCount);
			}
			const int32 Turn = Film.Frame / CostFrames, At = Film.Frame % CostFrames;
			if (At == 0)
			{
				if (Turn > 0)
				{
					const int32 Was = (Turn - 1) % StateCount;
					Film.CardOf[Was].Add(MiddleOf(Film.CardMs));
					Film.GameOf[Was].Add(MiddleOf(Film.GameMs));
				}
				Film.CardMs.Reset();
				Film.GameMs.Reset();
				if (Turn >= StateCount * CostRounds)
				{
					for (int32 State = 0; State < StateCount; ++State)
					{
						FString Each;
						for (const float One : Film.CardOf[State])
						{
							Each += FString::Printf(TEXT(" %.3f"), One);
						}
						UE_LOG(LogCataclysm, Display, TEXT("TOWN FLOOR COST: %s: %.3f ms on the graphics card (rounds:%s), %.3f ms on the game thread"), States[State], MiddleOf(Film.CardOf[State]), *Each,
							   MiddleOf(Film.GameOf[State]));
					}
					return false;
				}
				const int32 State = Turn % StateCount;
				if (UMaterialInstanceDynamic* const Ground = Town->LookOf(0))
				{
					Ground->SetScalarParameterValue(TEXT("Shadows"), State == 1 ? 0.0f : 3.0f);
				}
				UMaterialInterface* const Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
				for (UStaticMeshComponent* const Each : Town->GroundParts())
				{
					Each->SetMaterial(0, State == 2 ? Plain : static_cast<UMaterialInterface*>(Town->LookOf(0)));
					Each->SetVisibility(State != 5);
				}
				for (UStaticMeshComponent* const Each : Town->SideParts())
				{
					Each->SetVisibility(State != 5);
				}
				for (UStaticMeshComponent* const Each : Town->DepthParts())
				{
					Each->SetVisibility(State != 5 && State != 3);
				}
				Town->ShowThePieces(State != 4, State != 9, State != 10);
				Town->LetTheArmsCastShadows(State != 11);
				Town->ShowTheSown(State != 6, State != 5 && State != 8, State != 7);
			}
			const FStatUnitData* const Times = GEngine->GameViewport->GetStatUnitData();
			if (At >= CostFramesNotCounted && Times)
			{
				Film.CardMs.Add(Times->RawGPUFrameTime[0]);
				Film.GameMs.Add(Times->RawGameThreadTime);
			}
			++Film.Frame;
			return true;
		}
		}
		return false;
	}

	void Begin(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (!World || !World->IsGameWorld() || Args.Num() < 2 || Args.Num() > 3 || (Args[1] != TEXT("pictures") && Args[1] != TEXT("cost")) || (Args.Num() == 3 && Args[2] != TEXT("short")))
		{
			Ar.Log(TEXT("Cataclysm.TownFloor <folder> pictures, or cost, and short if little is enough, in a running game. Nothing was started."));
			return;
		}
		const TSharedRef<FFilm> Film = MakeShared<FFilm>();
		Film->World = World;
		Film->Folder = Args[0];
		Film->bCost = Args[1] == TEXT("cost");
		Film->bShort = Args.Num() == 3;
		Film->Began = FPlatformTime::Seconds();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Film](float)
		{
			bool bFailed = false;
			if (StepOn(*Film, bFailed))
			{
				return true;
			}
			UE_LOG(LogCataclysm, Display, TEXT("TOWN FLOOR: ended with %d pictures%s"), Film->Pictures, bFailed ? TEXT(", and NOT as it should") : TEXT(", as it should"));
			FPlatformMisc::RequestExit(/*Force=*/false);
			return false;
		}));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmTownFloorCommand(
	TEXT("Cataclysm.TownFloor"),
	TEXT("DEVELOPMENT ONLY. Stand whole floors of the Void's town in the sandbox, find their light, take their pictures and a walk, or measure their cost, and quit the game: "
		 "Cataclysm.TownFloor <folder> pictures, or cost, [short]. tools/void_town_floor.py starts it."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar) { CataclysmTownFloor::Begin(Args, World, Ar); }));

#endif // !UE_BUILD_SHIPPING
