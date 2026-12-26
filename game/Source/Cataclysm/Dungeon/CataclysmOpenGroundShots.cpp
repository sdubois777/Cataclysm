// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Algo/AllOf.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFieldPlan.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmIslandGround.h"
#include "Dungeon/CataclysmIslandPlan.h"
#include "Dungeon/CataclysmIslandTerrain.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Dungeon/CataclysmTownPlan.h"
#include "Empire/CataclysmDungeonKind.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `Cataclysm.TownShots <folder> <seed>`, `Cataclysm.FieldShots <folder> <seed>` and `Cataclysm.IslandShots <folder> <seed>`:
 * DEVELOPMENT ONLY. Opens the Void's town, War's field or Demonic's islands of that seed as `Cataclysm.VoidTown`,
 * `Cataclysm.WarField` and `Cataclysm.LavaIslands` do, saves pictures of its first floor and quits the game. All but the last
 * are from the game's own camera with the player standing there: `square`, `street` and `edge` of a town, `trench`,
 * `passage`, `pit` and `end` of a field, `road`, `gap` and `yard` of the islands. `above` has the whole floor in view. No
 * interface is in them. `statue` is taken on the last floor of the islands, at the shore where the fallen statue lies. A town is empty; a field and the islands keep their creatures where the game placed them, without a brain, so they stand still.
 * IT THROWS AWAY THE RUN IN PROGRESS, so start the game with a `-UserDir` of its own.
 *
 * It has no automated test: it is a camera, and its pictures are its check.
 */
namespace CataclysmOpenGroundShots
{
	constexpr float MostSecondsToAFloor = 120.0f;
	/** Frames a view stands before its picture, and after it: the picture is taken at the end of a frame. */
	constexpr int32 FramesBefore = 90;
	constexpr int32 FramesAfter = 5;
	/** `statue` goes to the last floor of the dungeon, so it comes after every view of the first. */
	const TCHAR* const TownViews[] = {TEXT("square"), TEXT("street"), TEXT("edge"), TEXT("above")};
	const TCHAR* const FieldViews[] = {TEXT("trench"), TEXT("passage"), TEXT("pit"), TEXT("end"), TEXT("above")};
	const TCHAR* const IslandViews[] = {TEXT("road"), TEXT("gap"), TEXT("yard"), TEXT("shore"), TEXT("middle"), TEXT("above"), TEXT("high"), TEXT("river"), TEXT("statue"), TEXT("lake"), TEXT("mouth"), TEXT("start")};
	/** `river` and `lake` are six seconds of the game too, a picture for every second frame, the camera still; not with
	 *  -StillsOnly on the command line. `start` is where the player comes in. `high` is `middle` seen from 12 m. */
	constexpr int32 GameFramesASecond = 60;
	constexpr int32 RiverFrames = 6 * GameFramesASecond;
	constexpr double HighCm = 1200.0;

	bool IsFilmed(bool bIslands, const FString& View)
	{
		return bIslands && (View == TEXT("river") || View == TEXT("lake"));
	}

	/** A creature this near a gun pit's middle is in the picture of the pit. */
	constexpr double NearAPitCm = 1200.0;
	/** A creature this near the player would stand in or over them. */
	constexpr double OnThePlayerCm = 250.0;

	struct FRun
	{
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		FString Seed;
		ECataclysmDungeonPlace Place = ECataclysmDungeonPlace::VoidTown;
		double Began = 0.0;
		bool bAsked = false;
		int32 View = 0;
		int32 Frame = 0;

		const TCHAR* ViewName() const
		{
			return Views()[View];
		}

		int32 ViewCount() const
		{
			return Views().Num();
		}

		TConstArrayView<const TCHAR*> Views() const
		{
			return IsAField() ? MakeArrayView(FieldViews) : HasIslands() ? MakeArrayView(IslandViews) : MakeArrayView(TownViews);
		}

		bool HasIslands() const
		{
			return Place == ECataclysmDungeonPlace::LavaIslands;
		}

		bool IsAField() const
		{
			return Place == ECataclysmDungeonPlace::WarField;
		}
	};

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	/** How many cells within `Reach` of `Cell` are `Kind`; a cell outside the plan is over the depth. */
	int32 Near(const FCataclysmFloorPlan& Plan, FIntPoint Cell, int32 Reach, ECataclysmTownCell Kind)
	{
		int32 Found = 0;
		for (int32 Y = -Reach; Y <= Reach; ++Y)
		{
			for (int32 X = -Reach; X <= Reach; ++X)
			{
				const FIntPoint At = Cell + FIntPoint(X, Y);
				const bool bInside = At.X >= 0 && At.Y >= 0 && At.X < Plan.Width && At.Y < Plan.Height;
				Found += (bInside ? Plan.Town.Cells[At.Y * Plan.Width + At.X] : ECataclysmTownCell::Depth) == Kind ? 1 : 0;
			}
		}
		return Found;
	}

	/** The walkable cell that shows the view best: beside the fountain, between houses, or where the ground is most torn. */
	FIntPoint TownCellFor(const FCataclysmFloorPlan& Plan, int32 View)
	{
		FIntPoint Best = Plan.Entrance;
		int32 Most = TNumericLimits<int32>::Lowest();
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell))
			{
				continue;
			}
			const int32 Depth = Near(Plan, Cell, 2, ECataclysmTownCell::Depth);
			int32 Worth = 0;
			if (View == 0)
			{
				Worth = -(Cell - Plan.Town.Fountain).SizeSquared();
			}
			else if (View == 1)
			{
				Worth = Plan.Town.Cells[Index] == ECataclysmTownCell::Street
					? Near(Plan, Cell, 2, ECataclysmTownCell::House) - 4 * Depth
					: -1000;
			}
			else
			{
				// HALF OF WHAT IS SEEN, so that ground is in the picture on both sides of the depth.
				Worth = -FMath::Abs(Depth - 12) * 4 + Near(Plan, Cell, 3, ECataclysmTownCell::House);
			}
			if (Worth > Most)
			{
				Most = Worth;
				Best = Cell;
			}
		}
		return Best;
	}

	/** The walkable cell nearest to one that may not be. */
	FIntPoint NearestGroundTo(const FCataclysmFloorPlan& Plan, FIntPoint Wanted)
	{
		FIntPoint Best = Plan.Entrance;
		int32 Nearest = TNumericLimits<int32>::Max();
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			const int32 Off = (Cell - Wanted).SizeSquared();
			if (Plan.IsFloor(Cell) && Off < Nearest)
			{
				Nearest = Off;
				Best = Cell;
			}
		}
		return Best;
	}

	/**
	 * The walkable cell of a field that shows the view best. THE CAMERA LOOKS ALONG +X, so what is to be seen lies ahead of
	 * the player: two cells before a trench with a way over it at each side, on a way, behind the gun pit with the most
	 * creatures at it, or at the far end above the city.
	 */
	FIntPoint FieldCellFor(const ACataclysmDungeonFloor& Floor, int32 View)
	{
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		const FCataclysmFieldPlan& Field = Plan.Field;
		FIntPoint Wanted = Plan.Entrance;
		if (View == 0 && Field.Trenches.Num() > 1)
		{
			const FCataclysmFieldTrench& Trench = Field.Trenches[1];
			Wanted = FIntPoint(Trench.X - 2, (Trench.Ways[0] + Trench.Ways[1] + FCataclysmFieldMaker::WayWide) / 2);
		}
		else if (View == 1 && !Field.Trenches.IsEmpty())
		{
			// THE SWORD'S WAY where there is one: the pictures of a seed with a sword and of one without show both kinds.
			Wanted = Field.HasSword() ? FIntPoint(Field.Sword.Min.X - 1, Field.Sword.Min.Y)
									  : FIntPoint(Field.Trenches.Last().X, Field.Trenches.Last().Ways[1]);
		}
		else if (View == 2 && !Field.Pits.IsEmpty())
		{
			int32 Most = -1;
			for (const FIntRect& Pit : Field.Pits)
			{
				const FVector Middle = (Floor.WorldOfCell(Pit.Min) + Floor.WorldOfCell(Pit.Max - FIntPoint(1, 1))) * 0.5;
				int32 There = 0;
				for (TActorIterator<ACataclysmEnemyCharacter> Enemy(Floor.GetWorld()); Enemy; ++Enemy)
				{
					There += FVector::Dist2D(Enemy->GetActorLocation(), Middle) < NearAPitCm ? 1 : 0;
				}
				if (There > Most)
				{
					Most = There;
					Wanted = FIntPoint(Pit.Min.X - 1, Pit.Min.Y + 1);
				}
			}
			UE_LOG(LogCataclysm, Display, TEXT("OPEN GROUND SHOTS: %d creatures at the pit"), Most);
		}
		else if (View == 3 && !Field.Strips.IsEmpty())
		{
			Wanted = FIntPoint(Field.Strips.Last().Max.X - 1, Plan.Height / 2);
		}
		return NearestGroundTo(Plan, Wanted);
	}

	enum class ELava : uint8
	{
		River,
		Lake,
		Mouth
	};

	/** The walkable cell that has the most of an open river before the camera, or of a lake's crust, or of both. */
	FIntPoint AtTheLava(const FCataclysmFloorPlan& Plan, ELava Kind)
	{
		const FCataclysmIslandTerrain Land = FCataclysmIslandTerrain::Of(Plan, ACataclysmIslandGround::LavaBelowCm);
		FIntPoint Best = Plan.Entrance;
		float Most = 0.0f;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell) || Plan.Islands.Cells[Index] == ECataclysmIslandCell::Road)
			{
				continue;
			}
			const FVector Middle = ACataclysmOpenGround::FromTheMiddle(Plan, Cell.X + 0.5, Cell.Y + 0.5);
			float Open = 0.0f;
			float Closed = 0.0f;
			for (int32 Y = -12; Y <= 12; ++Y)
			{
				for (int32 X = -4; X <= 10; ++X)
				{
					const FIntPoint At = Land.NearestTo(FVector2D(Middle) + FVector2D(X, Y) * FCataclysmIslandTerrain::StepCm);
					const int32 There = Land.IndexOf(At.X, At.Y);
					// NOT THE BANKS of a river, which are closed too: a lake is what lies far from every bank.
					const bool bFarFromBanks = Land.Height[There] < -Land.BelowCm - 70.0f;
					Open += Land.Stream[There] > 0.5f ? 1.0f : 0.0f;
					Closed += bFarFromBanks && Land.Stream[There] < 0.1f ? 1.0f : 0.0f;
				}
			}
			const float Shows = Kind == ELava::River ? Open - Closed : Kind == ELava::Lake ? Closed - Open : FMath::Min(Open, Closed);
			if (Shows > Most)
			{
				Most = Shows;
				Best = Cell;
			}
		}
		return Best;
	}

	/** The walkable cell of the islands that shows the view best: on a road, at a short cut's shore, before the furnace,
	 *  where the player's own road ends, or in the middle of the largest island. */
	FIntPoint IslandCellFor(const FCataclysmFloorPlan& Plan, int32 View)
	{
		const FCataclysmIslandPlan& Islands = Plan.Islands;
		FIntPoint Wanted = Plan.Entrance;
		if (View == 0 && !Islands.Roads.IsEmpty())
		{
			const FIntRect& Road = Islands.Roads[0].Cells;
			Wanted = FIntPoint((Road.Min.X + Road.Max.X) / 2, (Road.Min.Y + Road.Max.Y) / 2);
		}
		else if (View == 1 && !Islands.ShortCuts.IsEmpty())
		{
			// THE LOWER SHORE, so the other is ahead.
			const FCataclysmIslandShortCut& Cut = Islands.ShortCuts[0];
			Wanted = Cut.Here.X <= Cut.There.X ? Cut.Here : Cut.There;
		}
		else if (View == 2)
		{
			for (const FCataclysmIslandThing& Thing : Islands.Things)
			{
				if (Thing.Kind == ECataclysmIslandCell::Furnace)
				{
					Wanted = FIntPoint(Thing.Cells.Min.X - 2, Thing.Cells.Min.Y + 1);
				}
			}
		}
		else if (View == 3)
		{
			for (int32 Index = 0; Index < Islands.Cells.Num(); ++Index)
			{
				const FIntPoint At = Plan.CellAt(Index);
				if (Islands.Cells[Index] == ECataclysmIslandCell::Cobble && At.X >= Wanted.X)
				{
					Wanted = At;
				}
			}
		}
		else if (View == 7)
		{
			Wanted = AtTheLava(Plan, ELava::River);
		}
		else if (View == 9 || View == 10)
		{
			Wanted = AtTheLava(Plan, View == 9 ? ELava::Lake : ELava::Mouth);
		}
		else if (View == 4 || View == 6)
		{
			TArray<FIntVector> Of;
			Of.Init(FIntVector::ZeroValue, Islands.Islands.Num());
			for (int32 Index = 0; Index < Islands.Cells.Num(); ++Index)
			{
				if (Of.IsValidIndex(Islands.IslandOf[Index]))
				{
					const FIntPoint At = Plan.CellAt(Index);
					Of[Islands.IslandOf[Index]] += FIntVector(At.X, At.Y, 1);
				}
			}
			FIntVector Largest(Wanted.X, Wanted.Y, 1);
			for (const FIntVector& Each : Of)
			{
				Largest = Each.Z > Largest.Z ? Each : Largest;
			}
			Wanted = FIntPoint(Largest.X / Largest.Z, Largest.Y / Largest.Z);
		}
		else if (View == 8)
		{
			const FIntPoint Shore = FCataclysmIslandMaker::StatueShoreOf(Plan);
			UE_CLOG(Shore.X < 0, LogCataclysm, Warning, TEXT("OPEN GROUND SHOTS: this floor has no room for the statue"));
			Wanted = Shore.X < 0 ? Plan.Exit : Shore;
		}
		else if (View == 11)
		{
			Wanted = Plan.Entrance;
		}
		return NearestGroundTo(Plan, Wanted);
	}

	/**
	 * Stands the nearest creature of each of two kinds in the furnace's shadow, so that a picture shows whether they are seen
	 * there. THE SUN THROWS SHADOWS toward the camera and to the right, which is -X and +Y.
	 */
	void StandTwoInTheShade(UWorld* World, const ACataclysmDungeonFloor& Floor)
	{
		constexpr double BeforeItCm = 130.0;
		constexpr double ApartCm = 330.0;
		for (const FCataclysmIslandThing& Thing : Floor.GetPlan().Islands.Things)
		{
			if (Thing.Kind != ECataclysmIslandCell::Furnace)
			{
				continue;
			}
			const FVector Front = Floor.WorldOfCell(FIntPoint(Thing.Cells.Min.X - 1, Thing.Cells.Max.Y - 1));
			TArray<ACataclysmEnemyCharacter*> Near;
			for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
			{
				Near.Add(*Enemy);
			}
			Near.Sort([&Front](const ACataclysmEnemyCharacter& A, const ACataclysmEnemyCharacter& B)
			{
				return FVector::DistSquared2D(A.GetActorLocation(), Front) < FVector::DistSquared2D(B.GetActorLocation(), Front);
			});
			const UClass* First = nullptr;
			for (ACataclysmEnemyCharacter* Enemy : Near)
			{
				if (Enemy->GetClass() == First)
				{
					continue;
				}
				const FVector At(Front.X + FCataclysmFloorGenerator::CellSizeCm * 0.5 - BeforeItCm, Front.Y - (First ? ApartCm : 0.0), Enemy->GetActorLocation().Z);
				Enemy->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
				UE_LOG(LogCataclysm, Display, TEXT("OPEN GROUND SHOTS: %s stands in the furnace's shade"), *Enemy->GetClass()->GetName());
				if (First)
				{
					break;
				}
				First = Enemy->GetClass();
			}
			return;
		}
	}

	/**
	 * Looks at the furnace and the player before it with a camera of its own, for the game's own camera cuts the furnace off at the picture's upper
	 * edge. THE SAME ANGLE AS THE GAME'S, farther away: as far as both need to be in the picture whole.
	 */
	void LookAtTheFurnace(UWorld* World, const ACataclysmDungeonFloor& Floor, APlayerController& Controller)
	{
		constexpr double FurnaceHighCm = 480.0;
		constexpr double DownDegrees = 60.0;
		// OF THE PICTURE'S HALF WIDTH AND HALF HEIGHT, so that a margin is left. The height is that of a picture 2560 by 1080 at 90 degrees.
		constexpr double Share = 0.88;
		constexpr double TallAsWide = 1080.0 / 2560.0;
		const APawn* const Pawn = Controller.GetPawn();
		const FCataclysmIslandThing* const Furnace = Floor.GetPlan().Islands.Things.FindByPredicate(
			[](const FCataclysmIslandThing& Thing) { return Thing.Kind == ECataclysmIslandCell::Furnace; });
		if (!Pawn || !Furnace)
		{
			return;
		}
		const double Half = FCataclysmFloorGenerator::CellSizeCm * 0.5;
		const FVector Low = Floor.WorldOfCell(Furnace->Cells.Min) - FVector(Half, Half, 0.0);
		const FVector High = Floor.WorldOfCell(Furnace->Cells.Max - FIntPoint(1, 1)) + FVector(Half, Half, 0.0);
		TArray<FVector> Seen = {Pawn->GetActorLocation() - FVector(150.0, 0.0, 90.0)};
		for (int32 Each = 0; Each < 8; ++Each)
		{
			Seen.Add(FVector(Each & 1 ? High.X : Low.X, Each & 2 ? High.Y : Low.Y, Low.Z + (Each & 4 ? FurnaceHighCm : 0.0)));
		}
		const FBox Whole(Seen);
		const FRotator Turned(-DownDegrees, 0.0, 0.0);
		const FVector Ahead = Turned.Vector();
		const FVector Up = FRotationMatrix(Turned).GetUnitAxis(EAxis::Z);
		const FVector Middle(Whole.GetCenter().X, Whole.GetCenter().Y, Low.Z);
		double Far = 800.0;
		const auto SeesAll = [&]()
		{
			return Algo::AllOf(Seen, [&](const FVector& Point)
			{
				const FVector Off = Point - (Middle - Ahead * Far);
				const double Deep = Off | Ahead;
				return Deep > 0.0 && FMath::Abs(Off.Y) < Share * Deep && FMath::Abs(Off | Up) < Share * TallAsWide * Deep;
			});
		};
		while (Far < 4000.0 && !SeesAll())
		{
			Far += 50.0;
		}
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ACameraActor* const Camera = World->SpawnActor<ACameraActor>(Middle - Ahead * Far, Turned, Always))
		{
			Camera->GetCameraComponent()->SetFieldOfView(90.0f);
			Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
			Controller.SetViewTarget(Camera);
			UE_LOG(LogCataclysm, Display, TEXT("OPEN GROUND SHOTS: the furnace is seen from %.0f cm"), Far);
		}
	}

	/** Puts the player, or a camera of its own, where the view is. */
	void Stage(const FRun& Run, UWorld* World, const ACataclysmDungeonFloor& Floor, APlayerController& Controller)
	{
		APawn* Pawn = Controller.GetPawn();
		const FString View = Run.ViewName();
		const bool bStatue = View == TEXT("statue");
		if (bStatue)
		{
			// THE SAME ACTOR IS THE LAST FLOOR, once the game mode has gone there.
			Controller.SetViewTarget(Pawn);
			ACataclysmDungeonGameMode* Mode = ACataclysmDungeonGameMode::InWorld(World);
			if (!Mode || !Mode->GoToFloor(Mode->EmpireDungeonFloors(), Pawn))
			{
				UE_LOG(LogCataclysm, Error, TEXT("OPEN GROUND SHOTS: no last floor was built"));
			}
		}
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		if (Run.HasIslands())
		{
			Controller.SetViewTarget(Pawn);
		}
		if (View != TEXT("above"))
		{
			const FIntPoint Cell = Run.IsAField() ? FieldCellFor(Floor, Run.View)
				: Run.HasIslands()						 ? IslandCellFor(Plan, Run.View)
														 : TownCellFor(Plan, Run.View);
			// BEFORE THE STATUE they stand near the edge, where one walks up to look at it.
			constexpr double TowardTheEdgeCm = 110.0;
			const FVector Ground = Floor.WorldOfCell(Cell) + FVector(bStatue ? TowardTheEdgeCm : 0.0, 0.0, 0.0);
			// AT THE HEIGHT IT STANDS AT, which is the same everywhere on such a floor.
			for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
			{
				// NOBODY WHERE THE RIVER IS FILMED: a blow begun before its brain was taken away would still fall there.
				constexpr double AtTheRiverCm = 4000.0;
				if (FVector::Dist2D(Enemy->GetActorLocation(), Ground) < (IsFilmed(Run.HasIslands(), View) ? AtTheRiverCm : OnThePlayerCm))
				{
					Enemy->Destroy();
				}
			}
			Pawn->TeleportTo(FVector(Ground.X, Ground.Y, Pawn->GetActorLocation().Z), FRotator::ZeroRotator);
			if (Run.HasIslands() && Run.View == 2)
			{
				StandTwoInTheShade(World, Floor);
				LookAtTheFurnace(World, Floor, Controller);
			}
			if (View == TEXT("high") && Controller.PlayerCameraManager)
			{
				// THE GAME'S OWN ANGLE from farther back.
				const FRotator Down = Controller.PlayerCameraManager->GetCameraRotation();
				if (ACameraActor* const Camera = World->SpawnActor<ACameraActor>(Pawn->GetActorLocation() - Down.Vector() * HighCm, Down))
				{
					Camera->GetCameraComponent()->SetFieldOfView(Controller.PlayerCameraManager->GetFOVAngle());
					Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
					Controller.SetViewTarget(Camera);
				}
			}
			// `-StopLine` DRAWS WHERE BODIES ARE STOPPED, from what stops them and not from the plan.
			if (Floor.OpenGround() && FParse::Param(FCommandLine::Get(), TEXT("StopLine")))
			{
				const UInstancedStaticMeshComponent* const Edge = Floor.OpenGround()->Edge;
				for (int32 Each = 0; Each < Edge->GetInstanceCount(); ++Each)
				{
					FTransform At;
					Edge->GetInstanceTransform(Each, At, /*bWorldSpace=*/true);
					const FBox Box = Edge->GetStaticMesh()->GetBoundingBox().TransformBy(At);
					const double Z = Floor.WorldOfCell(Cell).Z + 3.0;
					const FVector Corners[] = {FVector(Box.Min.X, Box.Min.Y, Z), FVector(Box.Max.X, Box.Min.Y, Z), FVector(Box.Max.X, Box.Max.Y, Z), FVector(Box.Min.X, Box.Max.Y, Z)};
					for (int32 Side = 0; Side < 4; ++Side)
					{
						DrawDebugLine(World, Corners[Side], Corners[(Side + 1) % 4], FColor::Green, /*bPersistentLines=*/true, -1.0f, SDPG_Foreground, 1.5f);
					}
				}
			}
			UE_LOG(LogCataclysm, Display, TEXT("OPEN GROUND SHOTS: %s, seed %s, cell %d %d"), Run.ViewName(), *Run.Seed, Cell.X, Cell.Y);
			return;
		}
		// HIGH ENOUGH FOR THE WHOLE GRID at the camera's 90 degrees, whose height is nine sixteenths of its width.
		const FVector First = Floor.WorldOfCell(FIntPoint(0, 0));
		const FVector Last = Floor.WorldOfCell(FIntPoint(Plan.Width - 1, Plan.Height - 1));
		const FVector Size = (Last - First).GetAbs() + FVector(2000.0);
		const double Up = FMath::Max(Size.X * 0.5 * 16.0 / 9.0, Size.Y * 0.5);
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACameraActor* Camera = World->SpawnActor<ACameraActor>((First + Last) * 0.5 + FVector(0.0, 0.0, Up),
															  FRotator(-90.0f, 0.0f, 0.0f), Always);
		if (Camera)
		{
			Camera->GetCameraComponent()->SetFieldOfView(90.0f);
			Controller.SetViewTarget(Camera);
		}
		UE_LOG(LogCataclysm, Display, TEXT("OPEN GROUND SHOTS: above, seed %s, %d by %d cells from %.0f m%s"), *Run.Seed, Plan.Width,
			   Plan.Height, Up / 100.0,
			   *(Run.HasIslands() ? FString(TEXT(", ")) + CataclysmIslandOutlineName(Plan.Islands.Outline) : FString()));
	}

	/** Kinds that wear a bought body, which this checkout does not have: they would stand in the picture as plain blocks. */
	bool HasNoBodyOfItsOwn(const ACataclysmEnemyCharacter& Enemy)
	{
		const FString Named = Enemy.GetClass()->GetName();
		return Named.Contains(TEXT("Brute")) || Named.Contains(TEXT("Succubus")) || Named.Contains(TEXT("AbyssalWarden"));
	}

	/** No interface, and no creature that comes at the player: a town's are taken away, the others lose their brain. */
	void ClearTheScene(const FRun& Run, UWorld* World)
	{
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
		{
			if (!Run.IsAField() && !Run.HasIslands())
			{
				Enemy->Destroy();
			}
			else if (Run.HasIslands() && HasNoBodyOfItsOwn(**Enemy))
			{
				Enemy->Destroy();
			}
			else if (Enemy->GetController())
			{
				Enemy->DetachFromControllerPendingDestroy();
			}
		}
		for (TObjectIterator<UUserWidget> Widget; Widget; ++Widget)
		{
			if (Widget->GetWorld() == World && Widget->IsInViewport())
			{
				Widget->RemoveFromParent();
			}
		}
		const APlayerController* Controller = World->GetFirstPlayerController();
		if (AHUD* Painted = Controller ? Controller->GetHUD() : nullptr)
		{
			Painted->bShowHUD = false;
		}
	}

	/** One frame. Answers whether there is another. */
	bool Step(FRun& Run)
	{
		UWorld* World = Run.World.Get();
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		const ACataclysmDungeonFloor* Floor = World ? ACataclysmDungeonFloor::FindWithAnOpenEdge(World) : nullptr;
		if (!World || !Controller || !Controller->GetPawn() || !Run.bAsked || !Floor)
		{
			if (!World || FPlatformTime::Seconds() - Run.Began > MostSecondsToAFloor)
			{
				UE_LOG(LogCataclysm, Error, TEXT("OPEN GROUND SHOTS: no such floor with a player on it; start it on /Game/Maps/L_Dungeon"));
				return false;
			}
			if (Controller && Controller->GetPawn() && !Run.bAsked)
			{
				Run.bAsked = true;
				UE_LOG(LogCataclysm, Display, TEXT("OPEN GROUND SHOTS: %s"),
					   *FCataclysmOpenDungeon::OpenAPlace(World, Run.Place, {TEXT("1"), Run.Seed, TEXT("yes")}));
			}
			return true;
		}
		ClearTheScene(Run, World);
		if (Run.Frame == 0)
		{
			Stage(Run, World, *Floor, *Controller);
		}
		if (Run.Frame == FramesBefore)
		{
			if (ShadersLeft())
			{
				return true;
			}
			FScreenshotRequest::RequestScreenshot(Run.Folder / Run.ViewName() + TEXT(".png"), /*bInShowUI=*/false,
												  /*bAddFilenameSuffix=*/false);
		}
		static const bool bStillsOnly = FParse::Param(FCommandLine::Get(), TEXT("StillsOnly"));
		const bool bFilmed = !bStillsOnly && IsFilmed(Run.HasIslands(), Run.ViewName());
		if (bFilmed)
		{
			// THE GAME'S TIME and not the machine's, however long a picture takes to write.
			FApp::SetFixedDeltaTime(1.0 / GameFramesASecond);
			FApp::SetUseFixedTimeStep(true);
			const int32 Since = Run.Frame - FramesBefore - FramesAfter;
			if (Since >= 0 && Since % 2 == 0)
			{
				FScreenshotRequest::RequestScreenshot(Run.Folder / Run.ViewName() / FString::Printf(TEXT("%05d.png"), Since / 2), /*bInShowUI=*/false,
													  /*bAddFilenameSuffix=*/false);
			}
		}
		else
		{
			FApp::SetUseFixedTimeStep(false);
		}
		if (++Run.Frame > FramesBefore + FramesAfter + (bFilmed ? RiverFrames : 0))
		{
			Run.Frame = 0;
			++Run.View;
		}
		return Run.View < Run.ViewCount();
	}

	void Start(ECataclysmDungeonPlace Place, const TCHAR* Command, const TArray<FString>& Args, UWorld* World,
			   FOutputDevice& Ar)
	{
		if (!World || Args.Num() != 2 || !Args[1].IsNumeric())
		{
			Ar.Logf(TEXT("%s <folder> <seed>. Nothing was started."), Command);
			return;
		}
		const TSharedRef<FRun> Run = MakeShared<FRun>();
		Run->World = World;
		Run->Folder = Args[0];
		Run->Seed = Args[1];
		Run->Place = Place;
		Run->Began = FPlatformTime::Seconds();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Run](float)
		{
			if (Step(*Run))
			{
				return true;
			}
			UE_LOG(LogCataclysm, Display, TEXT("OPEN GROUND SHOTS: ended after %d of %d views"), Run->View, Run->ViewCount());
			FPlatformMisc::RequestExit(/*Force=*/false);
			return false;
		}));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmTownShotsCommand(
	TEXT("Cataclysm.TownShots"),
	TEXT("DEVELOPMENT ONLY. Open the Void's town of a seed, save four pictures of it into a folder and quit the game: "
		 "Cataclysm.TownShots <folder> <seed>. IT THROWS AWAY THE RUN IN PROGRESS."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			CataclysmOpenGroundShots::Start(ECataclysmDungeonPlace::VoidTown, TEXT("Cataclysm.TownShots"), Args, World, Ar);
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmFieldShotsCommand(
	TEXT("Cataclysm.FieldShots"),
	TEXT("DEVELOPMENT ONLY. Open War's field of a seed, save five pictures of it into a folder and quit the game: "
		 "Cataclysm.FieldShots <folder> <seed>. IT THROWS AWAY THE RUN IN PROGRESS."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			CataclysmOpenGroundShots::Start(ECataclysmDungeonPlace::WarField, TEXT("Cataclysm.FieldShots"), Args, World, Ar);
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmIslandShotsCommand(
	TEXT("Cataclysm.IslandShots"),
	TEXT("DEVELOPMENT ONLY. Open Demonic's lava islands of a seed, save four pictures of it into a folder and quit the game: "
		 "Cataclysm.IslandShots <folder> <seed>. IT THROWS AWAY THE RUN IN PROGRESS."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			CataclysmOpenGroundShots::Start(ECataclysmDungeonPlace::LavaIslands, TEXT("Cataclysm.IslandShots"), Args, World, Ar);
		}));

#endif // !UE_BUILD_SHIPPING
