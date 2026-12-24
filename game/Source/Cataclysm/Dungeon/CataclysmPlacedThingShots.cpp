// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmPlacedThingLook.h"
#include "Dungeon/CataclysmSupplyWagonLook.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * DEVELOPMENT ONLY. Shows every thing a rule places that has its models, in every state it has, in a dungeon room, and quits:
 * once in the sun and once in a wall's shade, from the game's own camera with the player beside it, and from three metres.
 * `tools/placed_thing_shots.py` starts it. With `-CataclysmPlacedCost` it measures instead what thirty of them cost.
 *
 * A THING THAT HAS A ROW IS SHOWN AS THE GAME SHOWS IT, by `UCataclysmPlacedThingLook`. One whose rule does not show its
 * model yet is put together from `tools/models/object_places.json`, and the log says so.
 *
 * It has no automated test: it is a camera, and its pictures are its check.
 */
namespace CataclysmPlacedThingShots
{
	constexpr int32 FramesPerSecond = 60;
	constexpr double MostSecondsToAFloor = 900.0;
	constexpr double MostSecondsToAThing = 180.0;
	/** Frames a camera stands before its picture, so that light, shadows and edges have settled, and after it. */
	constexpr int32 FramesBefore = 75;
	constexpr int32 FramesAfter = 4;
	/** From a thing's edge, and how far that camera looks down. */
	constexpr double NearCm = 300.0;
	constexpr float NearLooksDown = -32.0f;
	/** The wagon's speed and its six pictures. */
	constexpr float WagonCmPerSecond = 250.0f;
	constexpr int32 WagonPictures = 6;
	constexpr int32 FramesPerWagonPicture = 12;
	/** Mostly across the picture, a little toward the camera. */
	constexpr float WagonYaw = 112.0f;
	constexpr int32 CostThings = 30;
	/** With and without by turns, so that what else the machine does falls on both. */
	constexpr int32 CostTurns = 12;
	constexpr double CostTurnSeconds = 4.0;
	constexpr double CostSettleSeconds = 1.0;

	struct FPiece
	{
		FString Path;
		FTransform Place;
	};

	/** One thing in one state. */
	struct FShow
	{
		FString Name;
		/** By the game's own table. */
		FCataclysmPlacedRow Row;
		ECataclysmPlacedState State = ECataclysmPlacedState::Unused;
		float Progress = 0.0f;
		uint32 Signs = 0;
		/** Or put together from the places file. */
		TArray<FPiece> Pieces;
		float Life = 1.0f;
		/** Or the wagon. */
		bool bWagon = false;
		bool bDrives = false;
		ECataclysmWagonCondition Condition = ECataclysmWagonCondition::Whole;
	};

	enum class EStep : uint8
	{
		Loading,
		Far,
		Near,
	};

	struct FRun
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACataclysmPlayerCharacter> Player;
		TWeakObjectPtr<ACataclysmDungeonFloor> Room;
		TWeakObjectPtr<ACameraActor> Camera;
		TWeakObjectPtr<AActor> Shown;
		FString Folder;
		TArray<FShow> Shows;
		/** The sun first, then the shade. */
		FVector Spots[2] = {FVector::ZeroVector, FVector::ZeroVector};
		double StartedAt = 0.0;
		double ThingSince = 0.0;
		bool bReady = false;
		int32 Which = 0;
		int32 Spot = 0;
		EStep Step = EStep::Loading;
		int32 Frame = 0;
		int32 Missing = 0;

		bool bCost = false;
		TArray<TWeakObjectPtr<AActor>> Thirty;
		int32 Turn = -1;
		double TurnSince = 0.0;
		double LastTick = 0.0;
		/** Without and with: the whole frame, the game thread, the render thread and the graphics card. */
		TArray<float> Took[2][4];
	};
	TUniquePtr<FRun> GRun;

	const TCHAR* const SpotNames[] = {TEXT("sun"), TEXT("shade")};

	void Quit(bool bDone, const FString& Why)
	{
		if (bDone)
		{
			UE_LOG(LogCataclysm, Display, TEXT("PLACED THING SHOTS: done. %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS FAILED: %s"), *Why);
		}
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, bDone ? 0 : 1);
	}

	void Set(const TCHAR* Name, const TCHAR* Value)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(Value, ECVF_SetByConsole);
		}
	}

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	/** Every state of a row that looks unlike the ones before it. */
	void AddTheStatesOf(const FCataclysmPlacedRow& Row, TArray<FShow>& Out)
	{
		using EState = ECataclysmPlacedState;
		using EBy = FCataclysmPlacedMove::EBy;
		const TCHAR* const Names[] = {TEXT("1_unused"), TEXT("2_awake"), TEXT("4_damaged"), TEXT("5_gone"), TEXT("6_other")};
		TSet<FString> Seen;
		bool bMovesWithProgress = false;
		const bool bHasSigns = Row->Parts.ContainsByPredicate([](const FCataclysmPlacedPart& Part) { return Part.Sign != INDEX_NONE; });
		for (int32 Index = 0; Index < static_cast<int32>(EState::Count); ++Index)
		{
			const EState State = static_cast<EState>(Index);
			FString Looks = FString::Printf(TEXT("%.2f"), Row->Life[Index]);
			for (const FCataclysmPlacedPart& Part : Row->Parts)
			{
				Looks += (Part.SeenIn & CataclysmSeenIn(State)) != 0 ? TEXT("+") : TEXT("-");
				for (const FCataclysmPlacedMove& Move : Part.Moves)
				{
					bMovesWithProgress |= Move.By == EBy::Progress;
					Looks += (Move.By == EBy::Awake && State == EState::Awake) || (Move.By == EBy::Gone && State == EState::Gone)
							|| (Move.By == EBy::Other && State == EState::Other)
						? TEXT("m")
						: TEXT("");
				}
			}
			bool bBefore = false;
			Seen.Add(Looks, &bBefore);
			if (!bBefore)
			{
				FShow& One = Out.AddDefaulted_GetRef();
				One.Row = Row;
				One.State = State;
				One.Name = FString::Printf(TEXT("%s_%s"), *Row->Name.ToString(), Names[Index]);
			}
		}
		// WHAT COMES BACK ONE BY ONE: two of them that are not neighbours, and all; otherwise what fills: half and full.
		for (const bool bAll : {false, true})
		{
			if (bMovesWithProgress || bHasSigns)
			{
				FShow& One = Out.AddDefaulted_GetRef();
				One.Row = Row;
				One.State = EState::Awake;
				One.Progress = bHasSigns ? 0.0f : bAll ? 1.0f : 0.5f;
				One.Signs = !bHasSigns ? 0u : bAll ? ~0u : 0b0101u;
				One.Name = FString::Printf(TEXT("%s_3_%s"), *Row->Name.ToString(), bAll ? TEXT("full") : TEXT("half"));
			}
		}
	}

	FVector ThreeOf(const TSharedPtr<FJsonObject>& From, const TCHAR* Field)
	{
		const TArray<TSharedPtr<FJsonValue>>& Each = From->GetArrayField(Field);
		return Each.Num() == 3 ? FVector(Each[0]->AsNumber(), Each[1]->AsNumber(), Each[2]->AsNumber()) : FVector::ZeroVector;
	}

	/** The things of the places file that no row and no wagon shows. In that file left is +Y; degrees are about X, then Y, then Z. */
	void AddWhatHasNoRow(const FString& File, const TArray<FCataclysmPlacedRow>& Rows, TArray<FShow>& Out)
	{
		FString Text;
		TSharedPtr<FJsonObject> All;
		if (!FFileHelper::LoadFileToString(Text, *File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), All)
			|| !All.IsValid())
		{
			UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: no places could be read from %s"), *File);
			return;
		}
		for (const auto& Thing : All->Values)
		{
			const FString Key(Thing.Key);
			FString Cataclysm;
			FString Name;
			if (!Key.Split(TEXT("_"), &Cataclysm, &Name) || Name == TEXT("SupplyWagon")
				|| Rows.ContainsByPredicate([&Name](const FCataclysmPlacedRow& Row) { return Row->Name.ToString() == Name; }))
			{
				continue;
			}
			UE_LOG(LogCataclysm, Display, TEXT("PLACED THING SHOTS: %s has no row in the game; it is put together from the places file"), *Name);
			int32 Number = 0;
			for (const auto& State : Thing.Value->AsObject()->Values)
			{
				const TSharedPtr<FJsonObject> Its = State.Value->AsObject();
				FShow& One = Out.AddDefaulted_GetRef();
				One.Name = FString::Printf(TEXT("%s_%d_%s"), *Name, ++Number, *FString(State.Key));
				One.Life = static_cast<float>(Its->GetNumberField(TEXT("life")));
				for (const auto& Part : Its->GetObjectField(TEXT("parts"))->Values)
				{
					const TSharedPtr<FJsonObject> Piece = Part.Value->AsObject();
					const FVector At = ThreeOf(Piece, TEXT("at"));
					const FVector About = ThreeOf(Piece, TEXT("turned"));
					const FString Mesh = FString::Printf(TEXT("SM_%s_%s"), *Key, *FString(Part.Key));
					One.Pieces.Add({FString::Printf(TEXT("/Game/Models/%sThings/%s.%s"), *Cataclysm, *Mesh, *Mesh),
									FTransform(FRotator(-About.Y, -About.Z, About.X), FVector(At.X, -At.Y, At.Z), ThreeOf(Piece, TEXT("size")))});
				}
			}
		}
	}

	TArray<FShow> EverythingToShow()
	{
		TArray<FShow> Out;
		for (const FCataclysmPlacedRow& Row : FCataclysmPlacedThings::All())
		{
			if (Row->HasItsModels())
			{
				AddTheStatesOf(Row, Out);
			}
			else
			{
				UE_LOG(LogCataclysm, Display, TEXT("PLACED THING SHOTS: %s has no models yet"), *Row->Name.ToString());
			}
		}
		FString Places;
		if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmPlacesFile="), Places))
		{
			AddWhatHasNoRow(Places, FCataclysmPlacedThings::All(), Out);
		}
		const auto Wagon = [&Out](const TCHAR* Name, ECataclysmWagonCondition Condition, bool bDrives)
		{
			FShow& One = Out.AddDefaulted_GetRef();
			One.Name = Name;
			One.bWagon = true;
			One.bDrives = bDrives;
			One.Condition = Condition;
		};
		Wagon(TEXT("SupplyWagon_1_drives"), ECataclysmWagonCondition::Whole, true);
		Wagon(TEXT("SupplyWagon_2_damaged"), ECataclysmWagonCondition::Damaged, false);
		Wagon(TEXT("SupplyWagon_3_broken"), ECataclysmWagonCondition::Broken, false);
		return Out;
	}

	/** One thing on the floor at `Where`, or null. */
	AActor* Stand(FRun& Run, const FShow& Show, const FVector& Where)
	{
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Thing = Run.World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Always);
		if (!Thing)
		{
			return nullptr;
		}
		USceneComponent* Root = NewObject<USceneComponent>(Thing);
		Thing->SetRootComponent(Root);
		Root->RegisterComponent();
		Thing->SetActorLocation(Where);
		if (Show.bWagon)
		{
			Thing->SetActorRotation(FRotator(0.0f, WagonYaw, 0.0f));
			UCataclysmSupplyWagonLook* Look = NewObject<UCataclysmSupplyWagonLook>(Thing);
			Look->SetupAttachment(Root);
			Look->RegisterComponent();
			Look->Begin();
			Look->SetCondition(Show.Condition);
			Look->SetRolling(Show.bDrives);
			if (!Look->HasItsModel() || !Look->Soldier(0))
			{
				UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: the wagon has %s"),
					   Look->HasItsModel() ? TEXT("no soldiers: their pack is not in this folder") : TEXT("no model"));
				++Run.Missing;
			}
		}
		else if (Show.Row.IsValid())
		{
			if (UCataclysmPlacedThingLook* Look = UCataclysmPlacedThingLook::PutOn(*Thing, Show.Row, 0.0f))
			{
				Look->SetProgress(Show.Progress, /*bAtOnce=*/true);
				Look->SetSigns(Show.Signs, /*bAtOnce=*/true);
				Look->SetState(Show.State, /*bAtOnce=*/true);
			}
		}
		else
		{
			// AS THE GAME WOULD TURN IT: its front to the camera, and a little to one side.
			Thing->SetActorRotation(FRotator(0.0f, UCataclysmPlacedThingLook::YawAt(Where), 0.0f));
			for (const FPiece& Piece : Show.Pieces)
			{
				UStaticMesh* Mesh = Cast<UStaticMesh>(CataclysmArtLookup::TryLoad(*Piece.Path));
				if (!Mesh)
				{
					UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: %s is not there"), *Piece.Path);
					++Run.Missing;
					continue;
				}
				UStaticMeshComponent* Drawn = NewObject<UStaticMeshComponent>(Thing);
				Drawn->SetStaticMesh(Mesh);
				Drawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Drawn->SetReceivesDecals(false);
				Drawn->SetupAttachment(Root);
				Drawn->SetRelativeTransform(Piece.Place);
				Drawn->RegisterComponent();
				Drawn->SetCustomPrimitiveDataFloat(UCataclysmPlacedThingLook::LifeDataIndex, Show.Life);
			}
		}
		return Thing;
	}

	bool IsAllThere(const AActor* Thing)
	{
		const UCataclysmPlacedThingLook* Look = UCataclysmPlacedThingLook::Of(Thing);
		return !Look || Look->IsShown();
	}

	/** Whether something that casts a wall's shadow stands between two places. */
	bool IsBarred(const FRun& Run, const FVector& From, const FVector& To)
	{
		FCollisionQueryParams But(FName(TEXT("CataclysmPlacedThingShots")), /*bTraceComplex=*/false, Run.Player.Get());
		return Run.World->LineTraceTestByChannel(From, To, ECC_Visibility, But);
	}

	/** Where the near camera stands before something so large. */
	FVector NearCameraAt(const FVector& Aim, double RadiusCm)
	{
		return Aim - FRotator(NearLooksDown, 0.0f, 0.0f).Vector() * (NearCm + RadiusCm);
	}

	/** The place with the most of the sun, or the least, room for the widest thing and a free view from both cameras. */
	FVector FindASpot(const FRun& Run, const FVector& TowardTheSun, bool bInTheSun)
	{
		const ACataclysmDungeonFloor& Floor = *Run.Room;
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		FVector Best = Floor.EntranceWorld();
		double Most = -UE_BIG_NUMBER;
		double BestLit = 0.0;
		bool bBestSeen = false;
		for (int32 Index = 0; Index < Plan.Width * Plan.Height; ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell))
			{
				continue;
			}
			const FVector Here = Floor.WorldOfCell(Cell);
			int32 Ground = 0;
			int32 Asked = 0;
			int32 Lit = 0;
			for (int32 Turn = 0; Turn < 12; ++Turn)
			{
				const FVector Out = FRotator(0.0f, Turn * 30.0f, 0.0f).Vector();
				for (const double Far : {120.0, 230.0, 340.0})
				{
					Ground += Plan.IsFloor(Floor.CellOfWorld(Here + Out * Far)) ? 1 : 0;
					// THE FARTHEST RING IS WHERE THE PLAYER STANDS, and is asked for ground only.
					if (Far < 300.0)
					{
						const FVector From = Here + Out * Far + FVector(0.0, 0.0, 40.0);
						++Asked;
						Lit += IsBarred(Run, From, From + TowardTheSun * 8000.0) ? 0 : 1;
					}
				}
			}
			const FVector Aim = Here + FVector(0.0, 0.0, 130.0);
			const bool bSeen = !IsBarred(Run, Aim, NearCameraAt(Aim, 230.0))
				&& !IsBarred(Run, Aim, Here - FRotator(-60.0f, 0.0f, 0.0f).Vector() * 800.0);
			const double Share = static_cast<double>(Lit) / Asked;
			const double Worth = 100.0 * (bInTheSun ? Share : 1.0 - Share) + 3.0 * Ground + (bSeen ? 60.0 : 0.0);
			if (Worth > Most)
			{
				Most = Worth;
				Best = Here;
				BestLit = Share;
				bBestSeen = bSeen;
			}
		}
		UE_LOG(LogCataclysm, Display, TEXT("PLACED THING SHOTS: %s: %.0f%% of the place lies in the sun, %s"),
			   SpotNames[bInTheSun ? 0 : 1], 100.0 * BestLit, bBestSeen ? TEXT("both cameras see it") : TEXT("A WALL IS BEFORE A CAMERA"));
		return Best;
	}

	/** Nobody else, and no interface. */
	void ClearTheScene(const FRun& Run, UWorld* World)
	{
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
		{
			Enemy->Destroy();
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

	void PutThePlayer(const FRun& Run, const FVector& Where)
	{
		Run.Player->TeleportTo(Where + FVector(0.0, 0.0, Run.Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
							   FRotator(0.0f, 90.0f, 0.0f), /*bIsATest=*/false, /*bNoCheck=*/true);
	}

	void LookFrom(const FRun& Run, AActor* From)
	{
		if (APlayerController* Controller = Run.World->GetFirstPlayerController())
		{
			Controller->SetViewTarget(From);
		}
	}

	FBox BoxOf(const AActor& Thing)
	{
		FBox Box(ForceInit);
		for (const UActorComponent* One : Thing.GetComponents())
		{
			const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(One);
			if (Mesh && Mesh->IsVisible() && Mesh->GetStaticMesh())
			{
				Box += Mesh->Bounds.GetBox();
			}
		}
		return Box.IsValid ? Box : FBox(Thing.GetActorLocation(), Thing.GetActorLocation() + FVector(0.0, 0.0, 100.0));
	}

	void AimTheNearCamera(const FRun& Run)
	{
		const FBox Box = BoxOf(*Run.Shown);
		const double Radius = 0.5 * FMath::Max(Box.GetSize().X, Box.GetSize().Y);
		// A TALL THING needs as much room above it as a wide one beside it.
		const FVector Aim(Box.GetCenter().X, Box.GetCenter().Y, Box.Min.Z + 0.5 * Box.GetSize().Z);
		Run.Camera->SetActorLocationAndRotation(NearCameraAt(Aim, FMath::Max(Radius, 0.6 * Box.GetSize().Z)), FRotator(NearLooksDown, 0.0f, 0.0f));
	}

	void TakePicture(const FRun& Run, const FString& End)
	{
		FScreenshotRequest::RequestScreenshot(
			Run.Folder / FString::Printf(TEXT("%s_%s_%s.png"), *Run.Shows[Run.Which].Name, SpotNames[Run.Spot], *End), /*bInShowUI=*/false,
			/*bAddFilenameSuffix=*/false);
	}

	/** Rolls the wagon through the spot's middle: `Cm` from where its first picture is taken. */
	void Roll(const FRun& Run, float Cm)
	{
		const float Whole = WagonCmPerSecond * (WagonPictures - 1) * FramesPerWagonPicture / FramesPerSecond;
		const FVector Ahead = FRotator(0.0f, WagonYaw, 0.0f).Vector();
		// ITS MIDDLE WITH THE TWO SOLDIERS lies before the wagon's own.
		Run.Shown->SetActorLocation(Run.Spots[Run.Spot] + Ahead * (Cm - 0.5f * Whole - 60.0f));
		if (UCataclysmSupplyWagonLook* Look = Run.Shown->FindComponentByClass<UCataclysmSupplyWagonLook>())
		{
			Look->SetRolled(1000.0f + Cm);
		}
	}

	/** One frame of the pictures. Answers whether there is another. */
	bool Photograph(FRun& Run)
	{
		if (!Run.Shows.IsValidIndex(Run.Which))
		{
			Quit(Run.Missing == 0, FString::Printf(TEXT("%d things in their states, twice; %d parts missing"), Run.Shows.Num(), Run.Missing));
			return false;
		}
		const FShow& Show = Run.Shows[Run.Which];
		const FVector Spot = Run.Spots[Run.Spot];
		if (!Run.Shown.IsValid())
		{
			Run.Shown = Stand(Run, Show, Spot);
			Run.ThingSince = FPlatformTime::Seconds();
			Run.Step = EStep::Loading;
			Run.Frame = 0;
			if (!Run.Shown.IsValid())
			{
				Quit(false, TEXT("no actor could be made"));
				return false;
			}
		}
		if (Run.Step == EStep::Loading)
		{
			if (!IsAllThere(Run.Shown.Get()) || ShadersLeft())
			{
				if (FPlatformTime::Seconds() - Run.ThingSince > MostSecondsToAThing)
				{
					Quit(false, Show.Name + TEXT(" was not ready in time"));
					return false;
				}
				return true;
			}
			// THE PLAYER BESIDE IT, on the side that has ground.
			const FBox Box = BoxOf(*Run.Shown);
			const double Off = 0.5 * Box.GetSize().Y + 95.0;
			const FVector Middle(Box.GetCenter().X, Box.GetCenter().Y, Spot.Z);
			const bool bLeft = Run.Room->GetPlan().IsFloor(Run.Room->CellOfWorld(Middle - FVector(0.0, Off, 0.0)));
			PutThePlayer(Run, Middle + FVector(-40.0, bLeft ? -Off : Off, 0.0));
			LookFrom(Run, Run.Player.Get());
			UE_LOG(LogCataclysm, Display, TEXT("PLACED THING SHOTS: %s, %s, %.0f by %.0f cm, %.0f high"), *Show.Name, SpotNames[Run.Spot],
				   Box.GetSize().X, Box.GetSize().Y, Box.GetSize().Z);
			Run.Step = EStep::Far;
			Run.Frame = 0;
			return true;
		}

		const int32 Pictures = Show.bDrives ? WagonPictures : 1;
		const int32 Frame = Run.Frame++;
		if (Show.bDrives)
		{
			Roll(Run, FMath::Max(0, Frame - FramesBefore) * WagonCmPerSecond / FramesPerSecond);
		}
		if (Run.Step == EStep::Near && (Frame == 0 || Show.bDrives))
		{
			AimTheNearCamera(Run);
			LookFrom(Run, Run.Camera.Get());
		}
		const int32 Since = Frame - FramesBefore;
		if (Since >= 0 && Since % FramesPerWagonPicture == 0 && Since / FramesPerWagonPicture < Pictures)
		{
			if (Since == 0 && ShadersLeft())
			{
				Run.Frame = 0;
				return true;
			}
			const TCHAR* const Eye = Run.Step == EStep::Far ? TEXT("game") : TEXT("near");
			TakePicture(Run, Show.bDrives ? FString::Printf(TEXT("%s_%d"), Eye, Since / FramesPerWagonPicture + 1) : FString(Eye));
		}
		if (Since < (Pictures - 1) * FramesPerWagonPicture + FramesAfter)
		{
			return true;
		}
		Run.Frame = 0;
		if (Run.Step == EStep::Far)
		{
			Run.Step = EStep::Near;
			return true;
		}
		Run.Shown->Destroy();
		Run.Shown.Reset();
		// EVERY THING IN THE SUN, THEN EVERY THING IN THE SHADE.
		if (++Run.Which == Run.Shows.Num() && Run.Spot == 0)
		{
			Run.Which = 0;
			Run.Spot = 1;
		}
		return true;
	}

	float At(const TArray<float>& Sorted, double Share)
	{
		return Sorted.IsEmpty() ? 0.0f : Sorted[FMath::Clamp(FMath::FloorToInt32(Share * Sorted.Num()), 0, Sorted.Num() - 1)];
	}

	/** Thirty things that are not broken, as near to the player as they fit. */
	void StandThirty(FRun& Run)
	{
		TArray<const FShow*> Whole;
		for (const FShow& Show : Run.Shows)
		{
			const bool bFirstOfItsName = Show.Row.IsValid() ? Show.State == ECataclysmPlacedState::Unused
				: Show.bWagon ? Show.Condition == ECataclysmWagonCondition::Whole
				: Show.Life > 0.0f && Show.Name.Contains(TEXT("_3_"));
			if (bFirstOfItsName)
			{
				Whole.Add(&Show);
			}
		}
		TArray<FVector> Places;
		const FVector Middle = Run.Spots[0];
		for (double Apart = 420.0; Places.Num() < CostThings && Apart > 150.0; Apart -= 40.0)
		{
			Places.Reset();
			TArray<FVector> Free;
			for (double X = -500.0; X <= 1300.0; X += 70.0)
			{
				for (double Y = -1100.0; Y <= 1100.0; Y += 70.0)
				{
					const FVector Here = Middle + FVector(X, Y, 0.0);
					if (Run.Room->GetPlan().IsFloor(Run.Room->CellOfWorld(Here)))
					{
						Free.Add(Here);
					}
				}
			}
			Free.Sort([&Middle](const FVector& A, const FVector& B) { return FVector::DistSquared2D(A, Middle) < FVector::DistSquared2D(B, Middle); });
			for (const FVector& Here : Free)
			{
				if (Places.Num() < CostThings && FVector::Dist2D(Here, Middle) > 150.0
					&& !Places.ContainsByPredicate([&Here, Apart](const FVector& One) { return FVector::Dist2D(One, Here) < Apart; }))
				{
					Places.Add(Here);
				}
			}
		}
		for (int32 Index = 0; Index < Places.Num() && !Whole.IsEmpty(); ++Index)
		{
			Run.Thirty.Add(Stand(Run, *Whole[Index % Whole.Num()], Places[Index]));
		}
		PutThePlayer(Run, Middle);
		LookFrom(Run, Run.Player.Get());
		UE_LOG(LogCataclysm, Display, TEXT("PLACED THING SHOTS: %d things of %d kinds stand round the player"), Run.Thirty.Num(), Whole.Num());
	}

	/** One frame of the cost. Answers whether there is another. */
	bool Measure(FRun& Run)
	{
		const double Now = FPlatformTime::Seconds();
		if (Run.Turn < 0)
		{
			if (Run.Thirty.IsEmpty())
			{
				StandThirty(Run);
				Run.ThingSince = Now;
				if (!GEngine->GameViewport->IsStatEnabled(TEXT("Unit")))
				{
					GEngine->Exec(Run.World.Get(), TEXT("stat unit"));
				}
			}
			bool bAll = !ShadersLeft() && Now - Run.ThingSince > 10.0;
			for (const TWeakObjectPtr<AActor>& Thing : Run.Thirty)
			{
				bAll &= Thing.IsValid() && IsAllThere(Thing.Get());
			}
			if (!bAll)
			{
				if (Now - Run.ThingSince > MostSecondsToAThing)
				{
					Quit(false, TEXT("the thirty things were not ready in time"));
					return false;
				}
				return true;
			}
			// WITH THEM, AS A PICTURE, so that one sees what was measured.
			int32 InView = 0;
			const APlayerController* Controller = Run.World->GetFirstPlayerController();
			for (const TWeakObjectPtr<AActor>& Thing : Run.Thirty)
			{
				FVector2D On;
				int32 Wide = 0;
				int32 High = 0;
				Controller->GetViewportSize(Wide, High);
				InView += Controller->ProjectWorldLocationToScreen(Thing->GetActorLocation(), On) && On.X > 0 && On.Y > 0 && On.X < Wide && On.Y < High;
			}
			UE_LOG(LogCataclysm, Display, TEXT("PLACED THING COST: the middles of %d of %d things are in the picture"), InView, Run.Thirty.Num());
			FScreenshotRequest::RequestScreenshot(Run.Folder / TEXT("cost_with.png"), /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
			Run.Turn = 0;
			Run.TurnSince = Now;
			return true;
		}

		const int32 With = Run.Turn % 2 == 0 ? 1 : 0;
		if (Now - Run.TurnSince > CostSettleSeconds)
		{
			if (const FStatUnitData* Times = GEngine->GameViewport->GetStatUnitData())
			{
				Run.Took[With][0].Add(static_cast<float>((Now - Run.LastTick) * 1000.0));
				Run.Took[With][1].Add(Times->RawGameThreadTime);
				Run.Took[With][2].Add(Times->RawRenderThreadTime);
				Run.Took[With][3].Add(Times->RawGPUFrameTime[0]);
			}
		}
		Run.LastTick = Now;
		if (Now - Run.TurnSince < CostTurnSeconds)
		{
			return true;
		}
		Run.TurnSince = Now;
		if (++Run.Turn < CostTurns)
		{
			for (const TWeakObjectPtr<AActor>& Thing : Run.Thirty)
			{
				Thing->SetActorHiddenInGame(Run.Turn % 2 != 0);
			}
			return true;
		}
		const TCHAR* const Of[] = {TEXT("whole frame"), TEXT("game thread"), TEXT("render thread"), TEXT("graphics card")};
		for (int32 Kind = 0; Kind < UE_ARRAY_COUNT(Of); ++Kind)
		{
			Run.Took[0][Kind].Sort();
			Run.Took[1][Kind].Sort();
			UE_LOG(LogCataclysm, Display, TEXT("PLACED THING COST: %s: middle %.3f ms without, %.3f with; 99th %.3f without, %.3f with; %d and %d frames"),
				   Of[Kind], At(Run.Took[0][Kind], 0.5), At(Run.Took[1][Kind], 0.5), At(Run.Took[0][Kind], 0.99), At(Run.Took[1][Kind], 0.99),
				   Run.Took[0][Kind].Num(), Run.Took[1][Kind].Num());
		}
		Quit(Run.Missing == 0 && Run.Thirty.Num() == CostThings, FString::Printf(TEXT("the cost of %d things"), Run.Thirty.Num()));
		return false;
	}

	bool FindTheRoom(FRun& Run)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
			ACataclysmDungeonGameMode* GameMode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
			const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
			ACataclysmPlayerCharacter* Player = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
			if (!GameMode || !Player || !World->HasBegunPlay() || !GameMode->CurrentFloor || !GameMode->CurrentFloor->IsBuilt())
			{
				continue;
			}
			Run.World = World;
			Run.Player = Player;
			Run.Room = GameMode->CurrentFloor;
			FVector TowardTheSun = FVector::UpVector;
			for (TActorIterator<ADirectionalLight> Sun(World); Sun; ++Sun)
			{
				TowardTheSun = -Sun->GetActorForwardVector();
			}
			Run.Spots[0] = FindASpot(Run, TowardTheSun, true);
			Run.Spots[1] = FindASpot(Run, TowardTheSun, false);
			FActorSpawnParameters Always;
			Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Run.Camera = World->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, Always);
			const UCameraComponent* Its = Player->FindComponentByClass<UCameraComponent>();
			if (!Run.Camera.IsValid() || !Its)
			{
				Quit(false, TEXT("no camera"));
				return false;
			}
			// THE SAME EYE AS THE GAME'S, only nearer.
			UCameraComponent* Near = Run.Camera->GetCameraComponent();
			Near->SetFieldOfView(Its->FieldOfView);
			Near->SetConstraintAspectRatio(Its->bConstrainAspectRatio);
			Near->PostProcessSettings = Its->PostProcessSettings;
			Run.Shows = EverythingToShow();
			Run.bReady = true;
			return true;
		}
		if (FPlatformTime::Seconds() - Run.StartedAt > MostSecondsToAFloor)
		{
			Quit(false, TEXT("no dungeon floor with a player on it appeared; start it on /Game/Maps/L_Dungeon"));
			return false;
		}
		return true;
	}

	bool Tick(float)
	{
		FRun& Run = *GRun;
		if (!Run.bReady)
		{
			return FindTheRoom(Run);
		}
		UWorld* World = Run.World.Get();
		if (!World || !Run.Player.IsValid() || !Run.Room.IsValid() || !Run.Camera.IsValid())
		{
			Quit(false, TEXT("the player, the floor or the camera is gone"));
			return false;
		}
		ClearTheScene(Run, World);
		return Run.bCost ? Measure(Run) : Photograph(Run);
	}

	void Prepare()
	{
		GRun = MakeUnique<FRun>();
		GRun->StartedAt = FPlatformTime::Seconds();
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmPlacedThings="), GRun->Folder);
		GRun->bCost = FParse::Param(FCommandLine::Get(), TEXT("CataclysmPlacedCost"));
		// A FOLDER OF ITS OWN, because the game saves this run as play does, and those files must not join the player's.
		FString UserFolder;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			Quit(false, TEXT("it needs -UserDir= naming a folder of its own; tools/placed_thing_shots.py passes it"));
			return;
		}
		Set(TEXT("Cataclysm.DungeonSeed"), TEXT("547"));
		Set(TEXT("Cataclysm.DungeonFloor"), TEXT("1"));
		Set(TEXT("Cataclysm.DungeonLayout"), TEXT("0"));
		if (GRun->bCost)
		{
			Set(TEXT("r.VSync"), TEXT("0"));
			Set(TEXT("t.MaxFPS"), TEXT("0"));
		}
		else
		{
			FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
			FApp::SetUseFixedTimeStep(true);
		}
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmPlacedThingShots"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			FString Folder;
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmPlacedThings="), Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
