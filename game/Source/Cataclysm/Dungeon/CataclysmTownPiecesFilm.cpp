// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Cataclysm.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmTownGround.h"
#include "Dungeon/CataclysmTownPieces.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * EVERY PIECE OF THE VOID'S TOWN IN THE GAME: `Cataclysm.TownPieces <folder>` in the sandbox, for a machine turn (`tools/void_town_pieces.py` starts it).
 *
 * A town's floor is raised as `Cataclysm.TownFloor` raises it, in the town's own light; its grey stand-ins are hidden. Then each piece in turn stands on that
 * ground before the player's own camera with the player beside it: what stands on ground in the widest open place, the arms at an edge with the depth behind
 * it. Then one large eye from near: open, half shut, shut, looking left and right. Then ten seconds of two arms that sway while the player goes past them,
 * with nothing held, as in play. It ends the game. Not in a shipped game.
 */
namespace CataclysmTownPiecesFilm
{
	constexpr int32 FramesBefore = 240;
	constexpr int32 FramesAfterAChange = 60;
	constexpr int32 FramesAFileRests = 12;
	constexpr int32 MostFramesForAFile = 1800;
	constexpr int32 GameFramesASecond = 60;
	constexpr int32 FilmSeconds = 10;

	const FVector Stands(60000.0, 60000.0, 2500.0);

	/** The arm whose end eye is taken from near, where that eye is in the arm's own axes, and where it looks. */
	const TCHAR* const EyeArm = TEXT("arm_stand_2");
	const FVector EyeAt(-64.6, 23.3, 229.1);
	const FVector EyeLooks(-0.624, 0.201, 0.755);

	struct FShot
	{
		FString Name;
		const FCataclysmTownPieceRow* Row = nullptr;
		/** The eye from near: how far its lids are open, and how far to its side the player stands. */
		bool bEye = false;
		float Open = 1.0f;
		float Aside = 0.0f;
	};

	struct FFilm
	{
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		double Began = 0.0;
		int32 Frame = 0;
		int32 Shot = INDEX_NONE;
		TArray<FShot> Shots;
		int32 Pictures = 0;
		int32 Missing = 0;
		FString Asked;
		int32 AskedFor = 0;
		int64 AskedSize = -1;
		int32 AskedRests = 0;
		TWeakObjectPtr<ACataclysmDungeonFloor> Floor;
		TWeakObjectPtr<AActor> Standing;
		TWeakObjectPtr<ACameraActor> Camera;
		FVector Open = FVector::ZeroVector;
		/** The middle of an edge: ground on its -X side, the depth on the other. */
		FVector Edge = FVector::ZeroVector;
	};

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	/** The walked cell round which most cells of a part of the plan are as they should be. */
	FIntPoint Best(const FCataclysmFloorPlan& Plan, const FIntRect& Round, TFunctionRef<bool(const FIntPoint& Off, bool bWalked, bool bDepth)> Right)
	{
		FIntPoint Found = Plan.Entrance;
		int32 Most = -1;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell))
			{
				continue;
			}
			int32 Good = 0;
			for (int32 X = Round.Min.X; X < Round.Max.X; ++X)
			{
				for (int32 Y = Round.Min.Y; Y < Round.Max.Y; ++Y)
				{
					const FIntPoint Off(X, Y);
					const int32 Other = Plan.IndexOf(Cell + Off);
					const bool bDepth = Other == INDEX_NONE || Plan.Town.Cells[Other] == ECataclysmTownCell::Depth;
					Good += Right(Off, Plan.IsFloor(Cell + Off), bDepth) ? 1 : 0;
				}
			}
			if (Good > Most)
			{
				Most = Good;
				Found = Cell;
			}
		}
		UE_LOG(LogCataclysm, Display, TEXT("TOWN PIECES: the cell %d, %d has %d of %d cells round it as they should be"), Found.X, Found.Y, Most, Round.Area());
		return Found;
	}

	bool Raise(FFilm& Film, UWorld& World)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = 1;
		Request.FloorNumber = 1;
		Request.Layout = ECataclysmFloorLayout::VoidTown;
		Request.bExitAlongTheWalk = true;
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Film.Floor = World.SpawnActor<ACataclysmDungeonFloor>(Stands, FRotator::ZeroRotator, How);
		ACataclysmTownGround* const Town = Film.Floor.IsValid() && Film.Floor->Build(FCataclysmFloorGenerator::Generate(Request)) ? Cast<ACataclysmTownGround>(Film.Floor->OpenGround()) : nullptr;
		if (!Town)
		{
			UE_LOG(LogCataclysm, Error, TEXT("TOWN PIECES: the town's floor could not be built"));
			return false;
		}
		TInlineComponentArray<UInstancedStaticMeshComponent*> Grey(Town);
		for (UInstancedStaticMeshComponent* const Each : Grey)
		{
			if (Each != Town->Edge && Each != Town->Solids)
			{
				Each->SetVisibility(false);
			}
		}
		const FCataclysmFloorPlan& Plan = Film.Floor->GetPlan();
		Film.Open = Film.Floor->WorldOfCell(Best(Plan, FIntRect(-2, -3, 4, 4), [](const FIntPoint&, bool bWalked, bool) { return bWalked; }));
		Film.Edge = Film.Floor->WorldOfCell(Best(Plan, FIntRect(-2, -2, 4, 3), [](const FIntPoint& Off, bool bWalked, bool bDepth) { return Off.X > 0 ? bDepth : bWalked; }))
			+ FVector(0.5 * FCataclysmFloorGenerator::CellSizeCm, 0.0, 0.0);
		return true;
	}

	/** One piece with its own materials, which are held as the picture asks. */
	UStaticMeshComponent* Add(FFilm& Film, const TCHAR* Name, const FVector& At, float Open)
	{
		const FCataclysmTownPieceRow* const Row = CataclysmTownPieces::Find(Name);
		UStaticMesh* const Model = Row ? CataclysmTownPieces::ModelOf(*Row) : nullptr;
		if (!Model)
		{
			UE_LOG(LogCataclysm, Error, TEXT("TOWN PIECES: the model of %s is not there"), Name);
			++Film.Missing;
			return nullptr;
		}
		UStaticMeshComponent* const Part = NewObject<UStaticMeshComponent>(Film.Standing.Get());
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetStaticMesh(Model);
		Part->SetupAttachment(Film.Standing->GetRootComponent());
		Part->SetWorldLocation(At);
		Part->RegisterComponent();
		if (UMaterialInstanceDynamic* const Look = Part->CreateDynamicMaterialInstance(0))
		{
			Look->SetScalarParameterValue(TEXT("FloorAt"), static_cast<float>(Stands.Z));
			Look->SetScalarParameterValue(TEXT("Hold"), Open);
		}
		return Part;
	}

	void Clear(FFilm& Film, UWorld& World)
	{
		if (Film.Standing.IsValid())
		{
			Film.Standing->Destroy();
		}
		Film.Standing = World.SpawnActor<AActor>();
		USceneComponent* const Root = NewObject<USceneComponent>(Film.Standing.Get());
		Film.Standing->SetRootComponent(Root);
		Root->RegisterComponent();
	}

	void PutTheBody(APawn& Body, const FVector& Foot, float Yaw = 0.0f)
	{
		if (ACharacter* const Walker = Cast<ACharacter>(&Body))
		{
			Walker->GetCharacterMovement()->StopMovementImmediately();
		}
		Body.TeleportTo(FVector(Foot.X, Foot.Y, Stands.Z + Body.GetSimpleCollisionHalfHeight() + 2.0), FRotator(0.0, Yaw, 0.0), /*bIsATest=*/false, /*bNoCheck=*/true);
	}

	void LookFrom(FFilm& Film, UWorld& World, APlayerController& Controller, const FVector& From, const FRotator& Turn, float Wide)
	{
		if (!Film.Camera.IsValid())
		{
			Film.Camera = World.SpawnActor<ACameraActor>(From, Turn);
		}
		if (ACameraActor* const Camera = Film.Camera.Get())
		{
			Camera->SetActorLocationAndRotation(From, Turn);
			Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
			Camera->GetCameraComponent()->SetFieldOfView(Wide);
			Controller.SetViewTarget(Camera);
		}
	}

	/** Where an arm that rises from the depth has its origin: a little past the edge. */
	FVector PastTheEdge(const FFilm& Film) { return Film.Edge + FVector(70.0, 0.0, 0.0); }

	void Put(FFilm& Film, UWorld& World, APlayerController& Controller, APawn& Body, const FShot& Shot)
	{
		Clear(Film, World);
		if (Shot.bEye)
		{
			const FVector Eye = PastTheEdge(Film) + EyeAt;
			const FVector Out = EyeLooks.GetSafeNormal(), Side = FVector::CrossProduct(FVector::UpVector, Out).GetSafeNormal();
			Add(Film, EyeArm, PastTheEdge(Film), Shot.Open);
			LookFrom(Film, World, Controller, Eye + Out * 210.0 + FVector(0.0, 0.0, 50.0), (-(Out * 210.0 + FVector(0.0, 0.0, 50.0))).Rotation(), 50.0f);
			PutTheBody(Body, Film.Edge + FVector(-900.0, 0.0, 0.0));
			CataclysmTownPieces::TellThePlayersPlace(&World, Eye + Out * 260.0 + Side * Shot.Aside);
			return;
		}
		const FCataclysmTownPieceRow& Row = *Shot.Row;
		FVector At = Film.Open;
		switch (Row.Kind)
		{
		case ECataclysmTownPieceKind::ArmStanding:
			At = PastTheEdge(Film);
			break;
		case ECataclysmTownPieceKind::ArmOverEdge:
		case ECataclysmTownPieceKind::ArmToCity:
			At = Film.Edge + FVector(20.0, 0.0, 0.0);
			break;
		case ECataclysmTownPieceKind::ArmRoundHouse:
			// ITS HOUSE STANDS at the edge of the ground, and the arm comes up behind it.
			At = Film.Edge - FVector(420.0, 0.0, 0.0);
			Add(Film, TEXT("house_4"), At, 1.0f);
			break;
		case ECataclysmTownPieceKind::Buttress:
			Add(Film, TEXT("wall_whole_1"), At + FVector(37.0, 0.0, 0.0), 1.0f);
			break;
		case ECataclysmTownPieceKind::GrowthOnWall:
			Add(Film, TEXT("wall_whole_1"), At + FVector(41.5, 0.0, 0.0), 1.0f);
			break;
		case ECataclysmTownPieceKind::Rafters:
			Add(Film, TEXT("wall_whole_2"), At, 1.0f);
			break;
		case ECataclysmTownPieceKind::Fountain:
			Add(Film, TEXT("fountain_eye"), At, 1.0f);
			break;
		case ECataclysmTownPieceKind::FountainEye:
			Add(Film, TEXT("fountain"), At, 1.0f);
			break;
		case ECataclysmTownPieceKind::Plate:
			At = Film.Edge + FVector(330.0, 0.0, -150.0);
			break;
		case ECataclysmTownPieceKind::Sunken:
			At = Film.Edge + FVector(700.0, 0.0, -700.0);
			break;
		case ECataclysmTownPieceKind::City:
			At = Film.Edge + FVector(300.0, 0.0, 0.0);
			break;
		default:
			break;
		}
		UStaticMeshComponent* const Shown = Add(Film, Row.Name, At, 1.0f);
		if (Shown && Row.Kind == ECataclysmTownPieceKind::City)
		{
			// THE DEPTH'S PLANE lies 19 m down and would hide it: here it is made small enough to lie above that.
			Shown->SetWorldScale3D(FVector(0.27));
		}
		// THE PLAYER stands before the piece and left of its middle; what is small is beside it.
		const double Near = FMath::Max(Row.Low.X, -470.0), Left = FMath::Max(Row.Low.Y, -260.0);
		const bool bSmall = Row.High.X - Row.Low.X < 260.0 && Row.High.Y - Row.Low.Y < 300.0;
		const FVector Foot = At + (bSmall ? FVector(-40.0, Left - 90.0, 0.0) : FVector(Near - 90.0, Left * 0.5, 0.0));
		PutTheBody(Body, Foot);
		Controller.SetViewTarget(&Body);
		CataclysmTownPieces::TellThePlayersPlace(&World, Foot + FVector(0.0, 0.0, 120.0));
		if (Controller.PlayerCameraManager)
		{
			Controller.PlayerCameraManager->SetGameCameraCutThisFrame();
		}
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
				UE_LOG(LogCataclysm, Error, TEXT("TOWN PIECES: no player came into the level; start it on the sandbox level, L_Sandbox"));
			}
			return !bFailed;
		}
		if (AHUD* const Painted = Controller->GetHUD())
		{
			Painted->bShowHUD = false;
		}
		if (Film.Shot == INDEX_NONE)
		{
			if (!Raise(Film, *World))
			{
				bFailed = true;
				return false;
			}
			for (const FCataclysmTownPieceRow& Row : CataclysmTownPieces::All())
			{
				FShot& One = Film.Shots.AddDefaulted_GetRef();
				One.Name = Row.Name;
				One.Row = &Row;
			}
			const auto Eye = [&Film](const TCHAR* Name, float Open, float Aside)
			{
				FShot& One = Film.Shots.AddDefaulted_GetRef();
				One.Name = Name;
				One.bEye = true;
				One.Open = Open;
				One.Aside = Aside;
			};
			Eye(TEXT("eye_open"), 1.0f, 0.0f);
			Eye(TEXT("eye_half"), 0.45f, 0.0f);
			Eye(TEXT("eye_shut"), 0.0f, 0.0f);
			Eye(TEXT("eye_left"), 1.0f, -400.0f);
			Eye(TEXT("eye_right"), 1.0f, 400.0f);
			Film.Shot = 0;
			Film.Frame = 0;
			return true;
		}
		if (Film.Shots.IsValidIndex(Film.Shot))
		{
			const FShot& Shot = Film.Shots[Film.Shot];
			if (Film.Frame++ == 0)
			{
				Put(Film, *World, *Controller, *Body, Shot);
				Film.Asked.Reset();
				return true;
			}
			if (Film.Asked.IsEmpty())
			{
				if (Film.Frame < (Film.Shot == 0 ? FramesBefore : FramesAfterAChange) || ShadersLeft())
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
					UE_LOG(LogCataclysm, Error, TEXT("TOWN PIECES: the picture %s was never written"), *Film.Asked);
					bFailed = true;
					return false;
				}
				return true;
			}
			++Film.Pictures;
			++Film.Shot;
			Film.Frame = 0;
			return true;
		}

		// TEN SECONDS AS IN PLAY: two arms, their lids and eyes left to themselves, and the player going past.
		if (Film.Frame == 0)
		{
			Clear(Film, *World);
			Add(Film, EyeArm, PastTheEdge(Film) + FVector(0.0, -230.0, 0.0), -1.0f);
			Add(Film, TEXT("arm_stand_1"), PastTheEdge(Film) + FVector(0.0, 230.0, 0.0), -1.0f);
			const FRotator Down(-60.0, 0.0, 0.0);
			LookFrom(Film, *World, *Controller, Film.Edge + FVector(-60.0, 0.0, 120.0) - Down.Vector() * 800.0, Down, 90.0f);
			FApp::SetFixedDeltaTime(1.0 / GameFramesASecond);
			FApp::SetUseFixedTimeStep(true);
		}
		const int32 Since = Film.Frame++ - FramesAfterAChange;
		const double Share = FMath::Clamp(static_cast<double>(Since) / (FilmSeconds * GameFramesASecond), 0.0, 1.0);
		const FVector Foot = Film.Edge + FVector(-260.0, FMath::Lerp(-620.0, 620.0, Share), 0.0);
		PutTheBody(*Body, Foot, 90.0f);
		CataclysmTownPieces::TellThePlayersPlace(World, Foot + FVector(0.0, 0.0, 120.0));
		if (Since < 0)
		{
			return true;
		}
		if (Since >= FilmSeconds * GameFramesASecond)
		{
			FApp::SetUseFixedTimeStep(false);
			bFailed = Film.Missing > 0;
			return false;
		}
		if (Since % 2 == 0)
		{
			FScreenshotRequest::RequestScreenshot(Film.Folder / TEXT("walk") / FString::Printf(TEXT("%05d.png"), Since / 2), /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
		}
		return true;
	}

	void Begin(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (!World || !World->IsGameWorld() || Args.Num() != 1)
		{
			Ar.Log(TEXT("Cataclysm.TownPieces <folder>, in a running game. Nothing was started."));
			return;
		}
		const TSharedRef<FFilm> Film = MakeShared<FFilm>();
		Film->World = World;
		Film->Folder = Args[0];
		Film->Began = FPlatformTime::Seconds();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Film](float)
		{
			bool bFailed = false;
			if (StepOn(*Film, bFailed))
			{
				return true;
			}
			UE_LOG(LogCataclysm, Display, TEXT("TOWN PIECES: ended with %d pictures, %d models missing%s"), Film->Pictures, Film->Missing, bFailed ? TEXT(", and NOT as it should") : TEXT(", as it should"));
			FPlatformMisc::RequestExit(/*Force=*/false);
			return false;
		}));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmTownPiecesCommand(
	TEXT("Cataclysm.TownPieces"),
	TEXT("DEVELOPMENT ONLY. Stand every piece of the Void's town on the town's own ground in the sandbox, take a picture of each, of one eye in five states and a film of two arms, and quit the game: "
		 "Cataclysm.TownPieces <folder>. tools/void_town_pieces.py starts it."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar) { CataclysmTownPiecesFilm::Begin(Args, World, Ar); }));

#endif // !UE_BUILD_SHIPPING
