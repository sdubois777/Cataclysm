// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Cataclysm.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFieldGround.h"
#include "Dungeon/CataclysmFieldPlan.h"
#include "Dungeon/CataclysmFloorGenerator.h"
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
#include "Player/CataclysmPlayerController.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * WHOLE FLOORS OF WAR'S BATTLEFIELD IN THE GAME: `Cataclysm.FieldFloor <folder> pictures` and `Cataclysm.FieldFloor <folder> cost` in the sandbox, for a
 * machine turn (`tools/war_field_floor.py` starts both). The floor is the game's own, `ACataclysmDungeonFloor` with a field's plan, far from everything in
 * the sandbox; the player's own camera looks at it. Made as `CataclysmTownFloorFilm.cpp`.
 *
 * `pictures`: the light first: open mud in the sun is to be as light as on the approved picture, and the sun's strength alone is moved until it is, four times at
 * most. In that light five places of two floors, and each floor from high above; then a walk of half a minute along the
 * shortest way to the stairs, which stops twice and fights six creatures. STAGED: they only stand there, and each dies of the blow that is struck at it.
 * `cost`: one place among twelve creatures, with parts of the floor taken away in turn, three rounds.
 * It ends the game. Not in a shipped game.
 */
namespace CataclysmFieldFloor
{
	constexpr int32 FramesBefore = 240;
	constexpr int32 FramesAfterTheLight = 90;
	constexpr int32 FramesAFileRests = 12;
	constexpr int32 MostFramesForAFile = 1800;
	constexpr int32 CostFrames = 330;
	constexpr int32 CostFramesNotCounted = 130;
	constexpr int32 CostRounds = 3;
	constexpr int32 Creatures = 12;
	constexpr int32 GameFramesASecond = 60;
	constexpr double SlowestRunCm = 400.0, SpareSeconds = 5.0;

	/** The two fights: after how many cells of the way, how many creatures, how long at most, and how blows follow one another. */
	constexpr int32 Fights = 2;
	constexpr int32 FightAt[Fights] = {10, 26};
	constexpr int32 InAFight = 6;
	constexpr int32 MostFightFrames = 7 * GameFramesASecond;
	constexpr int32 FramesASwing = 45;
	constexpr int32 FramesUntilItLands = 16;
	constexpr double ReachCm = 210.0;

	/** What open mud in the sun is to be, of 255, how near is near enough, and how often the sun is moved. */
	constexpr float InTheSun = 84.0f;
	constexpr float NearEnough = 2.0f;
	constexpr int32 MostTries = 4;

	/** Where the floor's middle stands in the sandbox. */
	const FVector Stands(60000.0, 60000.0, 2500.0);

	struct FShot
	{
		FString Name;
		int32 Seed = 1;
		FIntPoint Cell = FIntPoint(0, 0);
		/** From high above, over the floor's middle. */
		bool bHigh = false;
		/** The ground is measured in the sun and in a shadow, without creatures. */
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
		EPhase Phase = EPhase::Stand;
		double Began = 0.0;
		int32 Frame = 0;
		int32 Shot = 0;
		int32 Tries = 0;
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
		FCataclysmFieldLight Light;
		TArray<FVector> Sunny;
		TArray<FVector> Shady;

		TArray<FVector> Way;
		int32 Next = 0;
		int32 Stuck = 0;
		FVector Last = FVector::ZeroVector;
		int32 Fight = 0;
		int32 FightBegan = INDEX_NONE;
		int32 Killed = 0;

		/** Frames of the walk itself, without the fights'. */
		int32 Walked = 0;
		TWeakObjectPtr<ACataclysmVoidlingCharacter> Struck;

		TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Pieces;
		TArray<float> CardMs;
		TArray<float> GameMs;
		TArray<TArray<float>> CardOf;
		TArray<TArray<float>> GameOf;
	};

	const TCHAR* const States[] = {TEXT("the whole floor"), TEXT("without what stands and lies on it"), TEXT("without the clods' shadows"), TEXT("without the clods"), TEXT("without stones, grass, straw, splinters and arrows"),
								   TEXT("the ground in plain grey"), TEXT("without the ground and what is sown")};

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

	ACataclysmFieldGround* FieldOf(const FFilm& Film)
	{
		return Film.Floor.IsValid() ? Cast<ACataclysmFieldGround>(Film.Floor->OpenGround()) : nullptr;
	}

	FCataclysmFloorPlan PlanOf(int32 Seed)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.FloorNumber = 1;
		Request.Layout = ECataclysmFloorLayout::WarField;
		Request.bExitAlongTheWalk = true; // As in play.
		return FCataclysmFloorGenerator::Generate(Request);
	}

	/** The walked cell that is worth most. */
	FIntPoint Best(const FCataclysmFloorPlan& Plan, TFunctionRef<int32(const FIntPoint&)> Worth)
	{
		FIntPoint Found = Plan.Entrance;
		int32 Most = MIN_int32;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			const int32 This = Plan.IsFloor(Cell) ? Worth(Cell) : MIN_int32;
			if (This > Most)
			{
				Most = This;
				Found = Cell;
			}
		}
		return Found;
	}

	/** The walked cell nearest to a place counted in cells. */
	FIntPoint Nearest(const FCataclysmFloorPlan& Plan, const FVector2D& To)
	{
		return Best(Plan, [&To](const FIntPoint& Cell) { return -static_cast<int32>(100.0 * (FVector2D(Cell.X + 0.5, Cell.Y + 0.5) - To).Size()); });
	}

	FVector2D MiddleOf(const FIntRect& Cells)
	{
		return FVector2D(Cells.Min.X + Cells.Max.X, Cells.Min.Y + Cells.Max.Y) * 0.5;
	}

	const TCHAR* const PlaceNames[] = {TEXT("start"), TEXT("boards"), TEXT("engine"), TEXT("crater"), TEXT("brow"), TEXT("sword"), TEXT("stakes"), TEXT("tents"), TEXT("gate")};

	/** The places the turn is asked for: the arrival, before the boards of a trench, before an engine in its ring, at a crater full of water or else at a camp, the field's end where the city is seen, before the great sword's guard, before stakes, before a tent of the plan, and at the gate. */
	FIntPoint CellFor(const FCataclysmFloorPlan& Plan, const FCataclysmFieldStanding& Standing, int32 Place)
	{
		switch (Place)
		{
		case 1:
			for (const FCataclysmFieldTrench& Trench : Plan.Field.Trenches)
			{
				for (const int32 Way : Trench.Ways)
				{
					if (Plan.Field.Cells[Plan.IndexOf(FIntPoint(Trench.X, Way))] == ECataclysmFieldCell::Boards)
					{
						return Nearest(Plan, FVector2D(Trench.X - 0.6, Way + 1.0));
					}
				}
			}
			return Plan.Entrance;
		case 2:
			return Plan.Field.Pits.IsEmpty() ? Plan.Entrance : Nearest(Plan, MiddleOf(Plan.Field.Pits[0]) - FVector2D(2.5, 0.0));
		case 3:
			for (const ECataclysmFieldGroup Kind : {ECataclysmFieldGroup::FullCrater, ECataclysmFieldGroup::Camp, ECataclysmFieldGroup::Wreck})
			{
				if (const FCataclysmFieldPlaced* const Found = Standing.Groups.FindByPredicate([Kind](const FCataclysmFieldPlaced& One) { return One.Kind == Kind; }))
				{
					return Nearest(Plan, MiddleOf(Found->Cells) - FVector2D(1.0, 1.0));
				}
			}
			return Plan.Entrance;
		case 4:
			return Nearest(Plan, FVector2D(Plan.Width, Plan.Exit.Y + 0.5));
		case 5:
			return Plan.Field.HasSword() ? Nearest(Plan, MiddleOf(Plan.Field.Sword) - FVector2D(4.0, 0.0)) : Plan.Entrance;
		case 6:
		{
			const int32 Found = Plan.Field.Cells.Find(ECataclysmFieldCell::Stakes);
			return Found == INDEX_NONE ? Plan.Entrance : Nearest(Plan, FVector2D(Plan.CellAt(Found)) + FVector2D(-0.5, 1.5));
		}
		case 7:
			return Plan.Field.Tents.IsEmpty() ? Plan.Entrance : Nearest(Plan, MiddleOf(Plan.Field.Tents[0]) - FVector2D(2.0, 0.0));
		case 8:
			return Nearest(Plan, FVector2D(2.5, Plan.Entrance.Y < Plan.Height / 2 ? 0.0 : static_cast<double>(Plan.Height)));
		default:
			return Plan.Entrance;
		}
	}

	/** What throws a shadow. Near the groups nothing is measured. */
	TArray<FCataclysmGroundSolid> StandingOn(const FCataclysmFloorPlan& Plan)
	{
		TArray<FCataclysmGroundSolid> All;
		for (const FCataclysmFieldSolid& Solid : FCataclysmFieldStanding::For(Plan)->Blocked)
		{
			All.Add(Solid);
		}
		return All;
	}

	/** `Larger`: a block is only about as large as what is drawn, so a place in the sun is asked with larger ones and a place in the shade with smaller ones. */
	bool IsInTheShade(const TArray<FCataclysmGroundSolid>& Solids, const FVector& Place, const FVector& ToTheSun, double Larger)
	{
		for (const FCataclysmGroundSolid& Solid : Solids)
		{
			if (FVector::DistSquared2D(Solid.Foot, Place) > FMath::Square(1900.0))
			{
				continue;
			}
			const FVector From = Place - Solid.Foot;
			for (double Far = 10.0; From.Z + ToTheSun.Z * Far < Solid.Size.Z + Larger; Far += 25.0)
			{
				const FVector At = FRotator(0.0, -Solid.YawDegrees, 0.0).RotateVector(From + ToTheSun * Far);
				if (FMath::Abs(At.X) < Solid.Size.X * 0.5 + Larger && FMath::Abs(At.Y) < Solid.Size.Y * 0.5 + Larger)
				{
					return true;
				}
			}
		}
		return false;
	}

	/** The walked cell with the most open mud round it that also shows a shadow, and the places on the ground that are in the one and in the other. Near groups nothing is measured. */
	FIntPoint FindTheLightsPlace(FFilm& Film, const FCataclysmFloorPlan& Plan, const FCataclysmFieldStanding& Standing)
	{
		const TArray<FCataclysmGroundSolid> Solids = StandingOn(Plan);
		const FVector ToTheSun = -Film.Light.SunGoes.GetSafeNormal();
		FIntPoint Chosen = Plan.Entrance;
		int32 Most = -1;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell))
			{
				continue;
			}
			TArray<FVector> Lit, Dark;
			const FVector Middle = Film.Floor->WorldOfCell(Cell) - Stands;
			for (int32 K = 0; K < 17 * 17; ++K)
			{
				// Six metres to both sides, three before and three behind: all of it is on the screen.
				const FVector Off((K % 17 - 8) * 37.0, (K / 17 - 8) * 75.0, 0.0), Place = Middle + Off;
				const FIntPoint At = Film.Floor->CellOfWorld(Place + Stands);
				const int32 There = Plan.IndexOf(At);
				if (Off.Size2D() < 190.0 || There == INDEX_NONE || Plan.Field.Cells[There] != ECataclysmFieldCell::Mud || Standing.IsTaken(At) || Standing.IsTaken(At - FIntPoint(0, 1)))
				{
					continue;
				}
				if (IsInTheShade(Solids, Place, ToTheSun, -25.0))
				{
					Dark.Add(Place + Stands);
				}
				else if (!IsInTheShade(Solids, Place, ToTheSun, 60.0))
				{
					Lit.Add(Place + Stands);
				}
			}
			const int32 Worth = FMath::Min(Lit.Num(), 6 * Dark.Num());
			if (Worth > Most)
			{
				Most = Worth;
				Chosen = Cell;
				Film.Sunny = MoveTemp(Lit);
				Film.Shady = MoveTemp(Dark);
			}
		}
		UE_LOG(LogCataclysm, Display, TEXT("FIELD FLOOR LIGHT: measured at cell (%d, %d): %d places in the sun, %d in the shade"), Chosen.X, Chosen.Y, Film.Sunny.Num(), Film.Shady.Num());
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
		if (!Film.Floor.IsValid() || !Film.Floor->Build(PlanOf(Seed)) || !FieldOf(Film))
		{
			UE_LOG(LogCataclysm, Error, TEXT("FIELD FLOOR: the floor of seed %d could not be built"), Seed);
			return false;
		}
		Film.Seed = Seed;
		UE_LOG(LogCataclysm, Display, TEXT("FIELD FLOOR BUILT: seed %d in %.0f ms, its ground %.0f ms of it, %lld triangles"), Seed, (FPlatformTime::Seconds() - Before) * 1000.0, FieldOf(Film)->RaisedInMs(),
			   FieldOf(Film)->TriangleCount());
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
			if (FVector::Dist2D(At, Middle) < 240.0 || !Film.Floor->GetPlan().IsFloor(Film.Floor->CellOfWorld(At)) || FieldOf(Film)->GetStanding().IsBlocked(Film.Floor->CellOfWorld(At))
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
		FShot& Told = Film.Shots.AddDefaulted_GetRef();
		Told.Name = TEXT("light");
		Told.Cell = FindTheLightsPlace(Film, Film.Floor->GetPlan(), FieldOf(Film)->GetStanding());
		Told.bTells = true;
		for (int32 Seed = 1; Seed <= 2; ++Seed)
		{
			const FCataclysmFloorPlan Plan = PlanOf(Seed);
			const FCataclysmFieldStanding& Standing = *Plan.FieldStands;
			for (int32 Place = 0; Place <= static_cast<int32>(UE_ARRAY_COUNT(PlaceNames)); ++Place)
			{
				FShot& One = Film.Shots.AddDefaulted_GetRef();
				One.bHigh = Place == static_cast<int32>(UE_ARRAY_COUNT(PlaceNames));
				One.Name = FString::Printf(TEXT("seed%d_%s"), Seed, One.bHigh ? TEXT("above") : PlaceNames[Place]);
				One.Seed = Seed;
				One.Cell = One.bHigh ? Plan.Entrance : CellFor(Plan, Standing, Place);
			}
		}
		return true;
	}

	/** What is drawn of a field beside its ground and what is sown. */
	TArray<UInstancedStaticMeshComponent*> PiecesOf(const ACataclysmFieldGround& Field)
	{
		TArray<UInstancedStaticMeshComponent*> Found;
		Field.GetComponents(Found);
		const TArray<UInstancedStaticMeshComponent*> Clods = Field.SownPartsOf(true), Rest = Field.SownPartsOf(false);
		Found.RemoveAll([&](UInstancedStaticMeshComponent* const One) { return !One->IsVisible() || Clods.Contains(One) || Rest.Contains(One); });
		return Found;
	}

	/** Measures the light on the picture that was just taken. True when the sun is to be moved and the picture taken again. */
	bool MoveTheSun(FFilm& Film, const APlayerController& Controller)
	{
		FImage Picture;
		int32 Lit = 0, Dark = 0;
		if (!FImageUtils::LoadImage(*Film.Asked, Picture) || Picture.Format != ERawImageFormat::BGRA8)
		{
			UE_LOG(LogCataclysm, Error, TEXT("FIELD FLOOR: the picture of the light could not be read"));
			return false;
		}
		const FVector3f Sun = MeanOf(Picture, Controller, Film.Sunny, Lit), Shade = MeanOf(Picture, Controller, Film.Shady, Dark);
		const auto Lightness = [](const FVector3f& Colour) { return 0.299f * Colour.X + 0.587f * Colour.Y + 0.114f * Colour.Z; };
		const float Is = Lightness(Sun);
		UE_LOG(LogCataclysm, Display, TEXT("FIELD FLOOR LIGHT: the sun %.3f, the sky %.3f: in the sun %.1f of 255 (%.0f, %.0f, %.0f; %d places), in the shade %.1f (%.0f, %.0f, %.0f; %d)"), Film.Light.Sun, Film.Light.Sky, Is,
			   Sun.X, Sun.Y, Sun.Z, Lit, Lightness(Shade), Shade.X, Shade.Y, Shade.Z, Dark);
		if (Lit < 20 || Dark < 4)
		{
			UE_LOG(LogCataclysm, Error, TEXT("FIELD FLOOR: too little ground was seen in the sun (%d) or in the shade (%d) to measure the light"), Lit, Dark);
			return false;
		}
		if (FMath::Abs(Is - InTheSun) < NearEnough || ++Film.Tries >= MostTries)
		{
			return false;
		}
		// THE SCREEN IS NO STRAIGHT MEASURE of light: about the power 2.2 of what it shows, and a little less is taken so that it does not swing. The level's sky is lit by the sun.
		Film.Light.Sun = FMath::Clamp(Film.Light.Sun * FMath::Pow(InTheSun / FMath::Max(1.0f, Is), 1.9f), 0.5f, 6.0f);
		return true;
	}

	/** One frame of a fight: to the nearest that lives, and a blow at it. False when it is over. */
	bool FightOn(FFilm& Film, APlayerController& Controller, APawn& Body)
	{
		const int32 Since = Film.Frame - Film.FightBegan;
		const FVector Here = Body.GetActorLocation();
		Film.Crowd.RemoveAll([](const TWeakObjectPtr<ACataclysmVoidlingCharacter>& Each) { return !Each.IsValid() || UCataclysmSkillEffects::IsDead(Each.Get()); });
		if (Film.Crowd.IsEmpty() || Since > MostFightFrames)
		{
			return false;
		}
		Film.Crowd.Sort([&Here](const TWeakObjectPtr<ACataclysmVoidlingCharacter>& A, const TWeakObjectPtr<ACataclysmVoidlingCharacter>& B)
		{
			return FVector::DistSquared2D(A->GetActorLocation(), Here) < FVector::DistSquared2D(B->GetActorLocation(), Here);
		});
		ACataclysmVoidlingCharacter* const Nearest = Film.Crowd[0].Get();
		ACataclysmPlayerController* const Own = Cast<ACataclysmPlayerController>(&Controller);
		if (Since % FramesASwing == FramesUntilItLands && Film.Struck.IsValid())
		{
			++Film.Killed;
			Film.Struck->HandleDeath();
			Film.Struck = nullptr;
		}
		else if (FVector::Dist2D(Nearest->GetActorLocation(), Here) > ReachCm)
		{
			Body.AddMovementInput((Nearest->GetActorLocation() - Here).GetSafeNormal2D());
		}
		else if (Since % FramesASwing == 0 && Own)
		{
			Own->PointCursorForTest(Nearest, Nearest->GetActorLocation());
			Own->TrySwingAtForTest(Nearest);
			Film.Struck = Nearest;
		}
		return true;
	}

	/** One frame of the walk. False when it is over. */
	bool WalkOn(FFilm& Film, UWorld& World, APlayerController& Controller, APawn& Body, bool& bFailed)
	{
		const auto SetOut = [&]()
		{
			// THEY STAND THREE CELLS FARTHER ON, so that they are seen before they are met.
			const int32 At = Film.Fight < Fights ? FMath::Min(FightAt[Film.Fight] + 3, Film.Way.Num() - 1) : INDEX_NONE;
			Crowd(Film, World, At == INDEX_NONE ? FIntPoint(0, 0) : Film.Floor->CellOfWorld(Film.Way[At]), At == INDEX_NONE ? 0 : InAFight);
		};
		if (Film.Frame == 0)
		{
			ACataclysmFieldGround::SetTheLight(&World, Film.Light);
			Film.Way.Reset();
			for (const FIntPoint& Cell : FieldOf(Film)->GetStanding().Way)
			{
				Film.Way.Add(Film.Floor->WorldOfCell(Cell));
			}
			FShot First;
			First.Cell = Film.Floor->GetPlan().Entrance;
			Put(Film, World, Controller, Body, First);
			Film.Next = 1;
			SetOut();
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
			FScreenshotRequest::RequestScreenshot(Film.Folder / TEXT("walk") / FString::Printf(TEXT("%05d.png"), Since / 2), /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
			++Film.Pictures;
		}
		if (Film.FightBegan != INDEX_NONE)
		{
			if (FightOn(Film, Controller, Body))
			{
				return true;
			}
			++Film.Fight;
			Film.FightBegan = INDEX_NONE;
			Film.Struck = nullptr;
			Film.Stuck = 0;
			SetOut();
		}
		const FVector At = Body.GetActorLocation();
		while (Film.Next < Film.Way.Num() && FVector::Dist2D(At, Film.Way[Film.Next]) < 220.0)
		{
			++Film.Next;
		}
		if (Film.Fight < Fights && Film.Next > FightAt[Film.Fight])
		{
			UE_LOG(LogCataclysm, Display, TEXT("FIELD FLOOR: fight %d begins at %.1f s among %d creatures"), Film.Fight + 1, static_cast<float>(Since) / GameFramesASecond, Film.Crowd.Num());
			Film.FightBegan = Film.Frame;
			return true;
		}
		Film.Stuck = FVector::Dist2D(At, Film.Last) < 0.5 ? Film.Stuck + 1 : 0;
		Film.Last = At;
		const bool bStuck = Film.Stuck > 2 * GameFramesASecond;
		// AS LONG AS THE WAY IS at a slow run, and a little more; the fights have their own time.
		const int32 Longest = FMath::CeilToInt32((Film.Way.Num() * static_cast<double>(FCataclysmFloorGenerator::CellSizeCm) / SlowestRunCm + SpareSeconds) * GameFramesASecond);
		if (Film.Next >= Film.Way.Num() || bStuck || ++Film.Walked >= Longest)
		{
			bFailed = bStuck || Film.Next < Film.Way.Num() || Film.Fight < Fights || Film.Killed == 0;
			UE_LOG(LogCataclysm, Display, TEXT("FIELD FLOOR: the walk ended after %.1f s at place %d of %d, %d fights, %d killed%s"), static_cast<float>(Since) / GameFramesASecond, Film.Next, Film.Way.Num(), Film.Fight, Film.Killed,
				   bStuck ? TEXT(", STUCK") : TEXT(""));
			FApp::SetUseFixedTimeStep(false);
			return false;
		}
		Body.AddMovementInput((Film.Way[Film.Next] - At).GetSafeNormal2D(), 1.0f, /*bForce=*/false);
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
				UE_LOG(LogCataclysm, Error, TEXT("FIELD FLOOR: no player came into the level; start it on the sandbox level, L_Sandbox"));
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
				ACataclysmFieldGround::SetTheLight(World, Film.Light);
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
					UE_LOG(LogCataclysm, Error, TEXT("FIELD FLOOR: the picture %s was never written"), *Film.Asked);
					bFailed = true;
					return false;
				}
				return true;
			}
			if (Shot.bTells && MoveTheSun(Film, *Controller))
			{
				Film.Frame = 0;
				return true;
			}
			UE_LOG(LogCataclysm, Display, TEXT("FIELD FLOOR VIEW: %s, seed %d, cell (%d, %d), the feet %.1f cm over the ground"), *Shot.Name, Shot.Seed, Shot.Cell.X, Shot.Cell.Y,
				   Body->GetActorLocation().Z - Body->GetSimpleCollisionHalfHeight() - Stands.Z);
			++Film.Pictures;
			++Film.Shot;
			Film.Frame = 0;
			return true;
		}
		case EPhase::Walk:
			return WalkOn(Film, *World, *Controller, *Body, bFailed);
		case EPhase::Cost:
		{
			const int32 StateCount = static_cast<int32>(UE_ARRAY_COUNT(States));
			ACataclysmFieldGround* const Field = FieldOf(Film);
			if (Film.Frame == 0)
			{
				if (ShadersLeft())
				{
					return true;
				}
				FShot First;
				First.Cell = CellFor(Film.Floor->GetPlan(), Field->GetStanding(), 2);
				Put(Film, *World, *Controller, *Body, First);
				Crowd(Film, *World, First.Cell, Creatures);
				UE_LOG(LogCataclysm, Display, TEXT("FIELD FLOOR: %d creatures stand round cell (%d, %d)"), Film.Crowd.Num(), First.Cell.X, First.Cell.Y);
				SetControl(TEXT("r.VSync"), TEXT("0"));
				SetControl(TEXT("t.MaxFPS"), TEXT("0"));
				// THE TIMES ARE FILLED ONLY WHILE THE LINE THAT SHOWS THEM IS ON.
				GEngine->Exec(World, TEXT("stat unit"));
				Film.Pieces.Reset();
				for (UInstancedStaticMeshComponent* const One : PiecesOf(*Field))
				{
					Film.Pieces.Add(One);
				}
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
						UE_LOG(LogCataclysm, Display, TEXT("FIELD FLOOR COST: %s: %.3f ms on the graphics card (rounds:%s), %.3f ms on the game thread"), States[State], MiddleOf(Film.CardOf[State]), *Each,
							   MiddleOf(Film.GameOf[State]));
					}
					return false;
				}
				const int32 State = Turn % StateCount;
				UMaterialInterface* const Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
				for (UStaticMeshComponent* const Each : Field->GroundParts())
				{
					Each->SetMaterial(0, State == 5 ? Plain : static_cast<UMaterialInterface*>(Field->GroundLook()));
					Each->SetVisibility(State != 6);
				}
				for (const TWeakObjectPtr<UInstancedStaticMeshComponent>& Each : Film.Pieces)
				{
					if (Each.IsValid())
					{
						Each->SetVisibility(State != 1);
					}
				}
				for (UInstancedStaticMeshComponent* const Each : Field->SownPartsOf(/*bClods=*/true))
				{
					Each->SetCastShadow(State != 2);
					Each->SetVisibility(State != 3 && State != 6);
				}
				for (UInstancedStaticMeshComponent* const Each : Field->SownPartsOf(/*bClods=*/false))
				{
					Each->SetVisibility(State != 4 && State != 6);
				}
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
		if (!World || !World->IsGameWorld() || Args.Num() < 2 || Args.Num() > 2 || (Args[1] != TEXT("pictures") && Args[1] != TEXT("cost")))
		{
			Ar.Log(TEXT("Cataclysm.FieldFloor <folder> pictures, or cost, in a running game. Nothing was started."));
			return;
		}
		const TSharedRef<FFilm> Film = MakeShared<FFilm>();
		Film->World = World;
		Film->Folder = Args[0];
		Film->bCost = Args[1] == TEXT("cost");
		Film->Began = FPlatformTime::Seconds();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Film](float)
		{
			bool bFailed = false;
			if (StepOn(*Film, bFailed))
			{
				return true;
			}
			UE_LOG(LogCataclysm, Display, TEXT("FIELD FLOOR: ended with %d pictures%s"), Film->Pictures, bFailed ? TEXT(", and NOT as it should") : TEXT(", as it should"));
			FPlatformMisc::RequestExit(/*Force=*/false);
			return false;
		}));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmFieldFloorCommand(
	TEXT("Cataclysm.FieldFloor"),
	TEXT("DEVELOPMENT ONLY. Stand whole floors of War's battlefield in the sandbox, find their light, take their pictures, or measure their cost, and quit the game: "
		 "Cataclysm.FieldFloor <folder> pictures, or cost. tools/war_field_floor.py starts it."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar) { CataclysmFieldFloor::Begin(Args, World, Ar); }));

#endif // !UE_BUILD_SHIPPING
