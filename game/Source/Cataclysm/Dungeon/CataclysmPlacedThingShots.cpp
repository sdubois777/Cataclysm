// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Cataclysm.h"
#include "Algo/IndexOf.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmCorruptedSentinelCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmGraspingArms.h"
#include "Dungeon/CataclysmPlacedThingLook.h"
#include "Dungeon/CataclysmRuleModel.h"
#include "Dungeon/CataclysmSupplyWagonLook.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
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
#include "Rendering/SkeletalMeshRenderData.h"
#include "Serialization/JsonSerializer.h"
#include "StaticMeshResources.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * DEVELOPMENT ONLY. Shows every thing a rule places that has its models, in every state it has, in a dungeon room, and quits:
 * once in the sun and once in a wall's shade, from the game's own camera with the player beside it, and from three metres.
 * `tools/placed_thing_shots.py` starts it. With `-CataclysmPlacedCost` it measures instead what thirty of them cost. With
 * `-CataclysmPlacedRules` it shows the three rules that count at the stairs of real floors, as the game mode shows them, and
 * two creatures that run with a quarter of the seal on their backs, and logs how the iron fits each of them; with
 * `-CataclysmPlacedBlood` beside it only the blood from four sides and one such creature; with `-CataclysmPlacedStairs` beside it
 * the stairs themselves, open, shut under their grate, as it falls, and under the open gates and the split seal. with `-CataclysmPlacedTentacles` the arms of
 * Grasping Tentacles in all they do. `-CataclysmPlacedOnly=<name>` shows
 * only the things whose name begins so; several names have a + between them.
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
		/** The pictures are of what it set round itself, not of the thing: a planted banner's flags stand 12 m away. */
		bool bAtItsEdge = false;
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

	struct FRun;
	/** Something the pictures of the rules do, asked once a frame with the number of that frame, until it says it is done. */
	using FStage = TFunction<bool(FRun&, int32)>;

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

		bool bRules = false;
		TArray<FStage> Stages;
		int32 Stage = 0;
		int32 StageFrame = 0;
		int32 FloorOfTheRules = 1;
		int32 SeedOfTheRules = 547;
		int32 FloorsTried = 0;
		/** The creatures of the rules' floors, in the order they were made, which is the seal's order. */
		TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Slayable;
		int32 PicturesOfARun = 0;
		FVector Runway = FVector::ZeroVector;
		int32 RunwayOfSeed = 0;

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
		const auto HasSignsIn = [&Row](uint8 States)
		{
			return Row->Parts.ContainsByPredicate([States](const FCataclysmPlacedPart& Part)
			{
				return Part.Sign != INDEX_NONE && (Part.SeenIn & States) != 0;
			});
		};
		const bool bHasSigns = HasSignsIn(CataclysmSeenIn(EState::Awake));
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
							|| (Move.By == EBy::Other && State == EState::Other) || (Move.By == EBy::Broken && State >= EState::Damaged)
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
				One.Signs = State >= EState::Gone ? ~0u : 0u;
			}
		}
		if (HasSignsIn(CataclysmSeenIn(EState::Gone)))
		{
			FShow& One = Out.AddDefaulted_GetRef();
			One.Row = Row;
			One.State = EState::Gone;
			One.Signs = ~0u;
			One.bAtItsEdge = true;
			One.Name = FString::Printf(TEXT("%s_7_edge"), *Row->Name.ToString());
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
		// THE RULES' OWN PICTURES need creatures to slay.
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy && !Run.bRules; ++Enemy)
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

	/** The box of what this picture is of. What a thing set far round itself has its own, one of those that stand on floor. */
	FBox BoxShown(const FRun& Run)
	{
		constexpr double FarCm = 600.0;
		const bool bAtItsEdge = Run.Shows.IsValidIndex(Run.Which) && Run.Shows[Run.Which].bAtItsEdge;
		const FVector Middle = Run.Shown->GetActorLocation();
		FBox Box(ForceInit);
		for (const UActorComponent* One : Run.Shown->GetComponents())
		{
			const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(One);
			if (!Mesh || !Mesh->IsVisible() || !Mesh->GetStaticMesh())
			{
				continue;
			}
			const FBox Its = Mesh->Bounds.GetBox();
			const bool bFar = FVector::Dist2D(Its.GetCenter(), Middle) > FarCm;
			if (bAtItsEdge ? bFar && !Box.IsValid && Run.Room->GetPlan().IsFloor(Run.Room->CellOfWorld(Its.GetCenter())) : !bFar)
			{
				Box += Its;
			}
		}
		return Box.IsValid ? Box : BoxOf(*Run.Shown);
	}

	void AimTheNearCamera(const FRun& Run)
	{
		const FBox Box = BoxShown(Run);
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
			const FBox Box = BoxShown(Run);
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

	// ---- The three rules that count, on floors of their own.

	/** The most floors tried for stairs that the game's camera sees past the walls. */
	constexpr int32 MostFloorsTried = 24;
	/** Long enough for a groove to fill, a seal to break, two wings to open and the stairs to rise, one after the other. */
	constexpr int32 FramesForARule = 8 * FramesPerSecond;
	/** Four moments of a run, and where along its way it is when the first is taken: before the player, who stands beside it. */
	constexpr int32 RunPictures = 4;
	constexpr int32 FramesPerRunPicture = 8;
	constexpr double RunsFromCm = -560.0;
	constexpr double FirstPictureAtCm = -130.0;
	constexpr int32 MostFramesOfARun = 6 * FramesPerSecond;

	ACataclysmDungeonGameMode* ModeOf(const FRun& Run) { return Run.World->GetAuthGameMode<ACataclysmDungeonGameMode>(); }

	void Save(const FRun& Run, const FString& Name)
	{
		FScreenshotRequest::RequestScreenshot(Run.Folder / Name + TEXT(".png"), /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
	}

	/**
	 * The next floor with these rules and no creature of its own, whose stairs the game's camera sees. `bAWingAtAWall`: and where
	 * one of the two wings of the Blood Gates has no ground to fall open on.
	 */
	FStage EnterAFloorOf(const FString& Rules, bool bAWingAtAWall = false)
	{
		return [Rules, bAWingAtAWall](FRun& Run, int32 Frame)
		{
			ACataclysmDungeonGameMode* Mode = ModeOf(Run);
			if (Frame == 0)
			{
				Run.FloorsTried = 0;
			}
			else if (Frame < 5)
			{
				return false;
			}
			else if (Mode && IsValid(Mode->Stairs) && Mode->CurrentFloor)
			{
				const FVector Stairs = Mode->Stairs->GetActorLocation();
				const FVector Aim = Stairs + FVector(0.0, 0.0, 130.0);
				const FCataclysmFloorPlan& Plan = Mode->CurrentFloor->GetPlan();
				int32 Ground = 0;
				for (const FVector& Way : {FVector(300.0, 0.0, 0.0), FVector(-300.0, 0.0, 0.0), FVector(0.0, 300.0, 0.0), FVector(0.0, -300.0, 0.0)})
				{
					Ground += Plan.IsFloor(Mode->CurrentFloor->CellOfWorld(Stairs + Way)) ? 1 : 0;
				}
				const ACataclysmRuleModel* Gates = Mode->RuleModelNow(FName(UCataclysmDungeonModifierEffects::BloodGatesKey));
				const bool bRight = !bAWingAtAWall ? Ground >= 3 : Gates && Mode->WingsWithGround(*Gates) != 3;
				const bool bSeen = bRight && !IsBarred(Run, Aim, NearCameraAt(Aim, 230.0))
					&& !IsBarred(Run, Aim, Stairs - FRotator(-60.0f, 0.0f, 0.0f).Vector() * 800.0);
				if (bSeen || Run.FloorsTried >= MostFloorsTried)
				{
					UE_LOG(LogCataclysm, Display, TEXT("PLACED THING SHOTS: %s on floor %d of seed %d, the %d. tried%s"), *Rules,
						   Run.FloorOfTheRules, Run.SeedOfTheRules, Run.FloorsTried, bSeen ? TEXT("") : TEXT("; A WALL IS BEFORE A CAMERA, OR THE GROUND IS NOT AS ASKED"));
					Run.Room = Mode->CurrentFloor;
					return true;
				}
			}
			if (Frame % 5 != 0 || !Mode)
			{
				return false;
			}
			++Run.FloorsTried;
			// TWO FLOORS BY TURNS, so that none is the last one: the seed is what differs.
			Run.FloorOfTheRules = Run.FloorOfTheRules == 2 ? 3 : 2;
			++Run.SeedOfTheRules;
			Set(TEXT("Cataclysm.DungeonModifiers"), *Rules);
			Set(TEXT("Cataclysm.DungeonSeed"), *FString::FromInt(Run.SeedOfTheRules));
			Run.Slayable.Reset();
			if (!Mode->GoToFloor(Run.FloorOfTheRules, Run.Player.Get()))
			{
				UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: no floor of seed %d could be built"), Run.SeedOfTheRules);
			}
			return false;
		};
	}

	FStage Wait(int32 Frames)
	{
		return [Frames](FRun&, int32 Frame) { return Frame >= Frames && !ShadersLeft(); };
	}

	FStage Do(TFunction<void(FRun&)> What)
	{
		return [What](FRun& Run, int32)
		{
			What(Run);
			return true;
		};
	}

	/** Creatures of the floor's own with no will, at the entrance, far from the stairs: what they drop lies there too. */
	void PutCreatures(FRun& Run, const TArray<UClass*>& Kinds)
	{
		ACataclysmDungeonGameMode* Mode = ModeOf(Run);
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		for (int32 Index = 0; Index < Kinds.Num(); ++Index)
		{
			const ACharacter* Its = GetDefault<ACharacter>(Kinds[Index]);
			const FVector Where = Run.Room->EntranceWorld()
				+ FVector(60.0 * (Index % 4) - 90.0, 60.0 * (Index / 4) - 30.0, Its->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0);
			ACataclysmEnemyCharacter* One = Run.World->SpawnActor<ACataclysmEnemyCharacter>(Kinds[Index], Where, FRotator::ZeroRotator, Always);
			if (!One)
			{
				UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: no %s could be made"), *Kinds[Index]->GetName());
				++Run.Missing;
				continue;
			}
			One->DetachFromControllerPendingDestroy();
			One->GetCharacterMovement()->bRunPhysicsWithNoController = true;
			Mode->FloorEnemies.Add(One);
			Run.Slayable.Add(One);
		}
	}

	void PutACreature(ACataclysmEnemyCharacter& Who, const FVector& OnTheGround)
	{
		Who.TeleportTo(OnTheGround + FVector(0.0, 0.0, Who.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0), FRotator::ZeroRotator,
					   /*bIsATest=*/false, /*bNoCheck=*/true);
	}

	/** The bearers of the seal among the creatures that were put there. THEIR RUNG DRAWS EACH A MODIFIER, and one of them, the
	 * Infernal Sacrifice, kills the other bearers before they are photographed: so none keeps its own. */
	void ChooseTheBearers(FRun& Run)
	{
		ModeOf(Run)->ChooseTheSealBearers();
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& One : Run.Slayable)
		{
			if (One.IsValid())
			{
				One->ModifierRows.Reset();
			}
		}
	}

	void Slay(FRun& Run, const TArray<int32>& Which)
	{
		for (const int32 Index : Which)
		{
			ACataclysmEnemyCharacter* Victim = Run.Slayable.IsValidIndex(Index) ? Run.Slayable[Index].Get() : nullptr;
			UAbilitySystemComponent* Its = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Victim);
			if (!Its)
			{
				continue;
			}
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			FCataclysmHitDelivery NoRetaliation;
			NoRetaliation.bCannotBeRetaliatedAgainst = true;
			UCataclysmSkillEffects::ApplyHit(Run.Player.Get(), Victim, 1000000.0f, FGameplayTagContainer(), NoRetaliation);
			if (!UCataclysmSkillEffects::IsDead(Victim))
			{
				UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: creature %d did not die"), Index);
				++Run.Missing;
			}
		}
	}

	/** The altar counts deaths and not whose: the same creature's death is told again until it has so many. */
	void FeedTheAltarTo(FRun& Run, int32 Deaths)
	{
		const ACataclysmDungeonGameMode* Mode = ModeOf(Run);
		FCataclysmDeathNotice Notice;
		Notice.Victim = Run.Slayable.IsEmpty() ? nullptr : Run.Slayable.Last().Get();
		for (int32 Told = 0; Told < 200 && Mode->BloodAltarDeathsNow() < Deaths; ++Told)
		{
			UCataclysmCombatEvents::In(Run.World.Get())->OnDeath.Broadcast(Notice);
		}
	}

	/** The model of a rule, once from the game's camera with the player beside it and once from near. */
	FStage ShowARule(const FString& Name, FName Rule)
	{
		return [Name, Rule](FRun& Run, int32 Frame)
		{
			const ACataclysmDungeonGameMode* Mode = ModeOf(Run);
			ACataclysmRuleModel* Model = Mode ? Mode->RuleModelNow(Rule) : nullptr;
			if (!Model)
			{
				UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: %s: the floor has no model of the rule"), *Name);
				++Run.Missing;
				return true;
			}
			constexpr int32 Each = FramesBefore + FramesAfter;
			if (Frame == 0)
			{
				// BESIDE IT, on ground, and not on the altar's cell or the stairs'.
				const FBox Box = BoxOf(*Model);
				const FVector Middle(Box.GetCenter().X, Box.GetCenter().Y, Model->GetActorLocation().Z);
				const FVector Altar = Mode->ExitAltarWorld(FName(UCataclysmDungeonModifierEffects::BloodAltarKey));
				FVector Best = Middle;
				double Most = -UE_BIG_NUMBER;
				for (int32 Turn = 0; Turn < 16; ++Turn)
				{
					const FVector Out = FRotator(0.0f, 22.5f * Turn, 0.0f).Vector();
					const double Far = 95.0 + 0.5 * FMath::Max(Box.GetSize().X, Box.GetSize().Y);
					const FVector Here = Middle + Out * Far;
					const double Free = FMath::Min(FVector::Dist2D(Here, Altar), FVector::Dist2D(Here, Mode->Stairs->GetActorLocation()));
					// SIDEWAYS RATHER THAN BEFORE OR BEHIND, so that neither hides the other from the camera.
					const double Worth = (Run.Room->GetPlan().IsFloor(Run.Room->CellOfWorld(Here)) ? 1000.0 : 0.0) + FMath::Min(Free, 200.0)
						+ 80.0 * FMath::Abs(Out.Y);
					if (Worth > Most)
					{
						Most = Worth;
						Best = Here;
					}
				}
				Run.Shown = Model;
				PutThePlayer(Run, Best);
				LookFrom(Run, Run.Player.Get());
			}
			if (Frame == Each)
			{
				AimTheNearCamera(Run);
				LookFrom(Run, Run.Camera.Get());
			}
			if (Frame == FramesBefore || Frame == Each + FramesBefore)
			{
				Save(Run, Name + (Frame < Each ? TEXT("_stairs_game") : TEXT("_stairs_near")));
			}
			if (Frame < 2 * Each)
			{
				return false;
			}
			LookFrom(Run, Run.Player.Get());
			// NOT ITS OWNER: the floor takes it away.
			Run.Shown.Reset();
			return true;
		};
	}

	/** The model of a rule from the game camera's height and distance, but from four sides: which of them mirrors the sun? */
	FStage ShowFromFourSides(const FString& Name, FName Rule, double AimUpCm)
	{
		return [Name, Rule, AimUpCm](FRun& Run, int32 Frame)
		{
			const ACataclysmDungeonGameMode* Mode = ModeOf(Run);
			const ACataclysmRuleModel* Model = Mode ? Mode->RuleModelNow(Rule) : nullptr;
			if (!Model)
			{
				UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: %s: the floor has no model of the rule"), *Name);
				++Run.Missing;
				return true;
			}
			constexpr int32 Each = FramesBefore + FramesAfter;
			const int32 Side = Frame / Each;
			if (Side >= 4)
			{
				LookFrom(Run, Run.Player.Get());
				return true;
			}
			if (Frame % Each == 0)
			{
				// THE PLAYER AWAY FROM IT, so that nobody's shadow lies on it.
				PutThePlayer(Run, Run.Room->EntranceWorld());
				const FRotator Looks(-60.0f, 90.0f * Side, 0.0f);
				Run.Camera->SetActorLocationAndRotation(
					Model->GetActorLocation() + FVector(0.0, 0.0, AimUpCm) - Looks.Vector() * 800.0, Looks);
				LookFrom(Run, Run.Camera.Get());
			}
			if (Frame % Each == FramesBefore)
			{
				Save(Run, FString::Printf(TEXT("%s_stairs_side_%d"), *Name, Side + 1));
			}
			return false;
		};
	}

	/** The player and a creature standing where a wing of the open gates lies, for it has no collision: how deep are they in it? */
	FStage ShowTheTwoOnAWing(const FString& Name, int32 Which)
	{
		return [Name, Which](FRun& Run, int32 Frame)
		{
			const ACataclysmDungeonGameMode* Mode = ModeOf(Run);
			const ACataclysmRuleModel* Gates = Mode ? Mode->RuleModelNow(FName(UCataclysmDungeonModifierEffects::BloodGatesKey)) : nullptr;
			const uint32 Lies = Gates ? Mode->WingsWithGround(*Gates) : 0;
			ACataclysmEnemyCharacter* Who = Run.Slayable.IsValidIndex(Which) ? Run.Slayable[Which].Get() : nullptr;
			if (Lies == 0 || !Who)
			{
				UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: %s: no wing lies on the floor, or there is no creature"), *Name);
				++Run.Missing;
				return true;
			}
			constexpr int32 Each = FramesBefore + FramesAfter;
			// THE LEFT WING, sign 0, is part 1; each lies from 2 m to 4 m from the stairs' middle.
			const FVector Out = Gates->Look->GetComponentTransform().TransformVectorNoScale(
				FVector(0.0, (Lies & 1u) != 0 ? -1.0 : 1.0, 0.0));
			const FVector Along(-Out.Y, Out.X, 0.0);
			const FVector Middle = Gates->GetActorLocation() + Out * 300.0;
			if (Frame == 0)
			{
				PutThePlayer(Run, Middle - Along * 60.0);
				PutACreature(*Who, Middle + Along * 60.0);
				LookFrom(Run, Run.Player.Get());
			}
			if (Frame == Each)
			{
				Run.Camera->SetActorLocationAndRotation(NearCameraAt(Middle + FVector(0.0, 0.0, 60.0), 0.0), FRotator(NearLooksDown, 0.0f, 0.0f));
				LookFrom(Run, Run.Camera.Get());
			}
			if (Frame == FramesBefore || Frame == Each + FramesBefore)
			{
				Save(Run, Name + (Frame < Each ? TEXT("_stairs_game") : TEXT("_stairs_near")));
			}
			return Frame >= 2 * Each;
		};
	}

	/** How a quarter lay on a creature over its run, in cm. */
	struct FFit
	{
		int32 Frames = 0;
		/** How far the body went past the iron's underside, and past its upper side, where one sees it. */
		double MostIn = 0.0;
		double MostThrough = 0.0;
		/** From the iron's underside to the nearest skin below it, and to the nearest below its middle. */
		double MostGap = 0.0;
		double MostGapInTheMiddle = 0.0;
		double Thick = 0.0;
	};

	/** The iron's lowest and highest place over each small square of its own plane, in its file's cm. */
	TMap<FIntPoint, FVector2D> SquaresOf(const UStaticMesh& Mesh, double Square)
	{
		TMap<FIntPoint, FVector2D> Out;
		const FStaticMeshRenderData* Render = Mesh.GetRenderData();
		if (!Render || Render->LODResources.IsEmpty())
		{
			return Out;
		}
		const FStaticMeshLODResources& First = Render->LODResources[0];
		const FPositionVertexBuffer& Corners = First.VertexBuffers.PositionVertexBuffer;
		const FIndexArrayView Index = First.IndexBuffer.GetArrayView();
		for (int32 Triangle = 0; Triangle + 2 < Index.Num(); Triangle += 3)
		{
			const FVector A(Corners.VertexPosition(Index[Triangle]));
			const FVector B(Corners.VertexPosition(Index[Triangle + 1]));
			const FVector C(Corners.VertexPosition(Index[Triangle + 2]));
			const double Longest = FMath::Max3(FVector::Dist(A, B), FVector::Dist(B, C), FVector::Dist(C, A));
			const int32 Steps = FMath::Clamp(FMath::CeilToInt32(2.0 * Longest / Square), 1, 200);
			for (int32 U = 0; U <= Steps; ++U)
			{
				for (int32 V = 0; V <= Steps - U; ++V)
				{
					const FVector Spot = A + (B - A) * (static_cast<double>(U) / Steps) + (C - A) * (static_cast<double>(V) / Steps);
					FVector2D& Both = Out.FindOrAdd(FIntPoint(FMath::FloorToInt32(Spot.X / Square), FMath::FloorToInt32(Spot.Y / Square)),
													FVector2D(UE_BIG_NUMBER, -UE_BIG_NUMBER));
					Both.X = FMath::Min(Both.X, Spot.Z);
					Both.Y = FMath::Max(Both.Y, Spot.Z);
				}
			}
		}
		return Out;
	}

	/** Every corner of the creature's skin as it is bent now, against the iron on its back. */
	void MeasureTheFit(const ACataclysmEnemyCharacter& Who, FFit& Fit)
	{
		constexpr double Square = 4.0;
		/** Skin farther above the iron than this is a head, a horn or a tail beside it and not the back under it. */
		constexpr double StillTheBackCm = 25.0;
		const UStaticMeshComponent* Iron = ACataclysmRuleModel::OnTheBackOf(Who);
		if (!Iron || !Iron->GetStaticMesh())
		{
			return;
		}
		static TMap<TWeakObjectPtr<UStaticMesh>, TMap<FIntPoint, FVector2D>> Known;
		TMap<FIntPoint, FVector2D>& Squares = Known.FindOrAdd(Iron->GetStaticMesh());
		if (Squares.IsEmpty())
		{
			Squares = SquaresOf(*Iron->GetStaticMesh(), Square);
		}
		const FTransform Place = Iron->GetComponentTransform();
		const double Size = Place.GetScale3D().X;
		const FVector Heart = Iron->GetStaticMesh()->GetBoundingBox().GetCenter();
		Fit.Thick = Iron->GetStaticMesh()->GetBoundingBox().GetSize().Z * Size;
		double In = -UE_BIG_NUMBER;
		double Through = -UE_BIG_NUMBER;
		double Middle = -UE_BIG_NUMBER;
		TInlineComponentArray<USkeletalMeshComponent*> Skins(&Who);
		for (USkeletalMeshComponent* Skin : Skins)
		{
			const FSkeletalMeshRenderData* Render = Skin->IsVisible() ? Skin->GetSkeletalMeshRenderData() : nullptr;
			const FSkinWeightVertexBuffer* Weights = Render && !Render->LODRenderData.IsEmpty() ? Skin->GetSkinWeightBuffer(0) : nullptr;
			if (!Weights)
			{
				continue;
			}
			// THE NEAREST DETAIL, whichever is drawn.
			Skin->SetForcedLOD(1);
			TArray<FMatrix44f> Bones;
			TArray<FVector3f> Bent;
			Skin->CacheRefToLocalMatrices(Bones);
			USkinnedMeshComponent::ComputeSkinnedPositions(Skin, Bent, Bones, Render->LODRenderData[0], *Weights);
			const FTransform Stands = Skin->GetComponentTransform();
			for (const FVector3f& Corner : Bent)
			{
				const FVector Spot = Place.InverseTransformPosition(Stands.TransformPosition(FVector(Corner)));
				const FVector2D* Both = Squares.Find(FIntPoint(FMath::FloorToInt32(Spot.X / Square), FMath::FloorToInt32(Spot.Y / Square)));
				if (!Both || (Spot.Z - Both->Y) * Size > StillTheBackCm)
				{
					continue;
				}
				In = FMath::Max(In, (Spot.Z - Both->X) * Size);
				Through = FMath::Max(Through, (Spot.Z - Both->Y) * Size);
				if (FVector2D(Spot - Heart).Size() * Size < 10.0)
				{
					Middle = FMath::Max(Middle, (Spot.Z - Both->X) * Size);
				}
			}
		}
		if (In > -UE_BIG_NUMBER)
		{
			++Fit.Frames;
			Fit.MostIn = FMath::Max(Fit.MostIn, In);
			Fit.MostThrough = FMath::Max(Fit.MostThrough, Through);
			Fit.MostGap = FMath::Max(Fit.MostGap, -In);
			Fit.MostGapInTheMiddle = FMath::Max(Fit.MostGapInTheMiddle, Middle > -UE_BIG_NUMBER ? -Middle : 0.0);
		}
	}

	enum class EEye : uint8
	{
		Game,
		Behind,
		Side,
	};
	const TCHAR* const EyeNames[] = {TEXT("game"), TEXT("near"), TEXT("side")};

	/** The middle of the floor's widest open ground, long along the way the game's camera looks. */
	FVector ARunway(const FRun& Run)
	{
		const FCataclysmFloorPlan& Plan = Run.Room->GetPlan();
		FVector Best = Run.Room->EntranceWorld();
		double Most = -UE_BIG_NUMBER;
		for (int32 Index = 0; Index < Plan.Width * Plan.Height; ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell))
			{
				continue;
			}
			const FVector Here = Run.Room->WorldOfCell(Cell);
			double Open = 0.0;
			for (int32 X = -650; X <= 450; X += 50)
			{
				for (int32 Y = -250; Y <= 250; Y += 50)
				{
					Open += Plan.IsFloor(Run.Room->CellOfWorld(Here + FVector(X, Y, 0.0))) ? 1.0 : FMath::Abs(Y) <= 100 ? -5.0 : 0.0;
				}
			}
			// NOT WHERE THE OTHERS STAND.
			Open -= FVector::Dist2D(Here, Run.Room->EntranceWorld()) < 700.0 ? 60.0 : 0.0;
			if (Open > Most)
			{
				Most = Open;
				Best = Here;
			}
		}
		return Best;
	}

	/** The same one as long as the floor is the same. */
	FVector ARunwayOnce(FRun& Run)
	{
		if (Run.RunwayOfSeed != Run.SeedOfTheRules)
		{
			Run.RunwayOfSeed = Run.SeedOfTheRules;
			Run.Runway = ARunway(Run);
		}
		return Run.Runway;
	}

	/** One bearer from behind with one eye: standing, or in four moments of its run, while its iron's fit is measured. */
	FStage ShowABearer(const FString& Name, int32 Which, EEye Eye, bool bRuns, TSharedRef<FFit> Fit)
	{
		return [Name, Which, Eye, bRuns, Fit](FRun& Run, int32 Frame)
		{
			ACataclysmEnemyCharacter* Who = Run.Slayable.IsValidIndex(Which) ? Run.Slayable[Which].Get() : nullptr;
			const UStaticMeshComponent* Iron = Who ? ACataclysmRuleModel::OnTheBackOf(*Who) : nullptr;
			if (!Iron)
			{
				UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: %s carries no quarter"), *Name);
				++Run.Missing;
				return true;
			}
			const FVector Middle = ARunwayOnce(Run);
			if (Frame == 0)
			{
				Run.PicturesOfARun = 0;
				PutACreature(*Who, Middle + FVector(bRuns ? RunsFromCm : 0.0, 0.0, 0.0));
				PutThePlayer(Run, Middle + FVector(-40.0, -210.0, 0.0));
				LookFrom(Run, Eye == EEye::Game ? static_cast<AActor*>(Run.Player.Get()) : Run.Camera.Get());
			}
			if (Eye != EEye::Game)
			{
				const FRotator Looks = Eye == EEye::Behind ? FRotator(-24.0f, 0.0f, 0.0f) : FRotator(-10.0f, 80.0f, 0.0f);
				const FVector Aim = Iron->Bounds.Origin;
				Run.Camera->SetActorLocationAndRotation(Aim - Looks.Vector() * 260.0, Looks);
			}
			const FString Picture = FString::Printf(TEXT("%s_%s"), *Name, EyeNames[static_cast<int32>(Eye)]);
			if (!bRuns)
			{
				if (Frame == FramesBefore)
				{
					Save(Run, Picture);
				}
				return Frame >= FramesBefore + FramesAfter;
			}
			Who->AddMovementInput(FVector::ForwardVector);
			const double Along = Who->GetActorLocation().X - Middle.X;
			if (Along >= FirstPictureAtCm - 200.0)
			{
				MeasureTheFit(*Who, *Fit);
			}
			if (Along >= FirstPictureAtCm)
			{
				if (Run.PicturesOfARun % FramesPerRunPicture == 0 && Run.PicturesOfARun / FramesPerRunPicture < RunPictures)
				{
					Save(Run, FString::Printf(TEXT("%s_%d"), *Picture, Run.PicturesOfARun / FramesPerRunPicture + 1));
				}
				++Run.PicturesOfARun;
			}
			if (Frame > MostFramesOfARun)
			{
				UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: %s did not run; it is %.0f cm along its way"), *Name, Along);
				++Run.Missing;
				return true;
			}
			return Run.PicturesOfARun > (RunPictures - 1) * FramesPerRunPicture + FramesAfter;
		};
	}

	/** The Sentinel with a quarter on its back shoots one Siege Bolt at the player: four moments of it. */
	FStage ShowAShot(const FString& Name, int32 Which, EEye Eye, TSharedRef<FFit> Fit)
	{
		return [Name, Which, Eye, Fit](FRun& Run, int32 Frame)
		{
			using FSentinel = ACataclysmCorruptedSentinelCharacter;
			FSentinel* Who = Run.Slayable.IsValidIndex(Which) ? Cast<FSentinel>(Run.Slayable[Which].Get()) : nullptr;
			const UStaticMeshComponent* Iron = Who ? ACataclysmRuleModel::OnTheBackOf(*Who) : nullptr;
			if (!Iron)
			{
				UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: %s carries no quarter"), *Name);
				++Run.Missing;
				return true;
			}
			const FVector Middle = ARunwayOnce(Run);
			if (Frame == 0)
			{
				PutACreature(*Who, Middle);
				PutThePlayer(Run, Middle + FVector(420.0, 0.0, 0.0));
				LookFrom(Run, Eye == EEye::Game ? static_cast<AActor*>(Run.Player.Get()) : Run.Camera.Get());
			}
			if (Eye != EEye::Game)
			{
				const FRotator Looks = Eye == EEye::Behind ? FRotator(-24.0f, 0.0f, 0.0f) : FRotator(-10.0f, 80.0f, 0.0f);
				Run.Camera->SetActorLocationAndRotation(Iron->Bounds.Origin - Looks.Vector() * 260.0, Looks);
			}
			const int32 Leaves = FramesBefore + FMath::RoundToInt32(FSentinel::SiegeBoltWindUpSeconds * FramesPerSecond);
			if (Frame == FramesBefore)
			{
				Who->BeginEnemyAbilityWindUp(FSentinel::SiegeBoltAbility, Run.Player.Get());
			}
			if (Frame == Leaves)
			{
				Who->UseEnemyAbility(FSentinel::SiegeBoltAbility, Run.Player.Get(), Run.Player->GetActorLocation());
			}
			if (Frame >= FramesBefore)
			{
				MeasureTheFit(*Who, *Fit);
			}
			constexpr int32 Every = 12;
			const int32 Since = Frame - FramesBefore;
			if (Since > 0 && Since % Every == 0 && Since / Every <= RunPictures)
			{
				Save(Run, FString::Printf(TEXT("%s_%s_%d"), *Name, EyeNames[static_cast<int32>(Eye)], Since / Every));
			}
			return Since > RunPictures * Every + FramesAfter;
		};
	}

	void SayTheFit(const FString& Who, const FFit& Fit)
	{
		UE_LOG(LogCataclysm, Display,
			   TEXT("PLACED THING SHOTS: the quarter on %s over %d frames, in cm: the body at most %.1f past the iron's underside and %.1f "
					"out of its face; between iron and skin at most %.1f at the nearest place and %.1f under the middle; the iron is %.1f thick"),
			   *Who, Fit.Frames, Fit.MostIn, Fit.MostThrough, Fit.MostGap, Fit.MostGapInTheMiddle, Fit.Thick);
	}

	TArray<FStage> TheRules()
	{
		using Effects = UCataclysmDungeonModifierEffects;
		const FName Altar(Effects::BloodAltarKey);
		const FName Gates(Effects::BloodGatesKey);
		const FName Seal(Effects::InfernalSealsKey);
		UClass* const Imp = ACataclysmImpCharacter::StaticClass();
		UClass* const Sentinel = ACataclysmCorruptedSentinelCharacter::StaticClass();
		TArray<FStage> Out;

		// THE ALTAR AND THE GATES ON ONE FLOOR: of eight creatures four open the gates.
		Out.Add(EnterAFloorOf(Altar.ToString() + TEXT(",") + Gates.ToString()));
		Out.Add(Do([Imp](FRun& Run) { PutCreatures(Run, {Imp, Imp, Imp, Imp, Imp, Imp, Imp, Imp}); }));
		Out.Add(Wait(FramesForARule));
		Out.Add(ShowARule(TEXT("BloodAltar_1_dry"), Altar));
		Out.Add(ShowARule(TEXT("BloodGates_1_empty"), Gates));
		Out.Add(Do([](FRun& Run) { Slay(Run, {0, 1}); FeedTheAltarTo(Run, Effects::BloodAltarDeathsToCeiling / 2); }));
		Out.Add(Wait(FramesForARule));
		Out.Add(ShowARule(TEXT("BloodAltar_2_half"), Altar));
		Out.Add(ShowARule(TEXT("BloodGates_2_half"), Gates));
		Out.Add(Do([](FRun& Run) { Slay(Run, {2, 3}); FeedTheAltarTo(Run, Effects::BloodAltarDeathsToCeiling); }));
		Out.Add(Wait(FramesForARule));
		Out.Add(ShowARule(TEXT("BloodAltar_3_full"), Altar));
		Out.Add(ShowARule(TEXT("BloodGates_3_open"), Gates));
		Out.Add(ShowTheTwoOnAWing(TEXT("BloodGates_4_two_on_a_wing"), 4));

		// AND WHERE A WALL IS IN A WING'S WAY.
		Out.Add(EnterAFloorOf(Gates.ToString(), /*bAWingAtAWall=*/true));
		Out.Add(Do([Imp](FRun& Run) { PutCreatures(Run, {Imp, Imp, Imp, Imp, Imp, Imp, Imp, Imp}); }));
		Out.Add(Wait(FramesForARule));
		Out.Add(Do([](FRun& Run) { Slay(Run, {0, 1, 2, 3}); }));
		Out.Add(Wait(FramesForARule));
		Out.Add(ShowARule(TEXT("BloodGates_5_at_a_wall"), Gates));

		// THE SEAL ALONE, and two of its bearers before they die.
		Out.Add(EnterAFloorOf(Seal.ToString()));
		Out.Add(Do([Imp, Sentinel](FRun& Run)
		{
			PutCreatures(Run, {Imp, Sentinel, Imp, Imp});
			ChooseTheBearers(Run);
		}));
		Out.Add(Wait(FramesForARule));
		const TCHAR* const Bearers[] = {TEXT("BearerUpright"), TEXT("BearerSentinel")};
		for (int32 Which = 0; Which < UE_ARRAY_COUNT(Bearers); ++Which)
		{
			const FString Who = Bearers[Which];
			const TSharedRef<FFit> Fit = MakeShared<FFit>();
			for (const EEye Eye : {EEye::Game, EEye::Behind, EEye::Side})
			{
				Out.Add(ShowABearer(Who + TEXT("_1_stands_run"), Which, Eye, /*bRuns=*/false, Fit));
				Out.Add(ShowABearer(Who + TEXT("_2_runs_run"), Which, Eye, /*bRuns=*/true, Fit));
			}
			const TSharedRef<FFit> Shooting = MakeShared<FFit>();
			if (Which == 1)
			{
				for (const EEye Eye : {EEye::Game, EEye::Behind, EEye::Side})
				{
					Out.Add(ShowAShot(Who + TEXT("_3_shoots_run"), Which, Eye, Shooting));
				}
			}
			Out.Add(Do([Who, Fit, Shooting, Which](FRun& Run)
			{
				SayTheFit(Who + TEXT(" as it runs"), *Fit);
				if (Shooting->Frames > 0)
				{
					SayTheFit(Who + TEXT(" as it shoots"), *Shooting);
				}
				if (ACataclysmEnemyCharacter* Done = Run.Slayable.IsValidIndex(Which) ? Run.Slayable[Which].Get() : nullptr)
				{
					PutACreature(*Done, Run.Room->EntranceWorld());
				}
			}));
		}
		Out.Add(ShowARule(TEXT("InfernalSeal_1_empty"), Seal));
		Out.Add(Do([](FRun& Run) { Slay(Run, {0, 2}); }));
		Out.Add(Wait(FramesForARule));
		Out.Add(ShowARule(TEXT("InfernalSeal_2_two_quarters"), Seal));
		Out.Add(Do([](FRun& Run) { Slay(Run, {1, 3}); }));
		Out.Add(Wait(FramesForARule));
		Out.Add(ShowARule(TEXT("InfernalSeal_3_split"), Seal));

		// AND THE SEAL ON THE GATES.
		Out.Add(EnterAFloorOf(Gates.ToString() + TEXT(",") + Seal.ToString()));
		Out.Add(Do([Imp](FRun& Run)
		{
			PutCreatures(Run, {Imp, Imp, Imp, Imp});
			ChooseTheBearers(Run);
		}));
		Out.Add(Wait(FramesForARule));
		Out.Add(Do([](FRun& Run) { Slay(Run, {1}); }));
		Out.Add(Wait(FramesForARule));
		Out.Add(ShowARule(TEXT("SealOnGates_1_one_quarter"), Seal));
		Out.Add(Do([](FRun& Run) { Slay(Run, {0, 2, 3}); }));
		Out.Add(Wait(2 * FramesForARule));
		Out.Add(ShowARule(TEXT("SealOnGates_2_open"), Seal));
		return Out;
	}

	/** The stairs from the game's camera, from as far as it goes back, 12 m, and from 5 m, the player beside them on the left. */
	FStage ShowTheStairs(const FString& Name)
	{
		return [Name](FRun& Run, int32 Frame)
		{
			const ACataclysmDungeonGameMode* Mode = ModeOf(Run);
			if (!Mode || !IsValid(Mode->Stairs))
			{
				++Run.Missing;
				return true;
			}
			constexpr int32 Each = FramesBefore + FramesAfter;
			const TPair<const TCHAR*, double> Eyes[] = {{TEXT("game"), 800.0}, {TEXT("side"), 1200.0}, {TEXT("near"), 500.0}};
			const int32 Eye = Frame / Each;
			if (Eye >= UE_ARRAY_COUNT(Eyes))
			{
				LookFrom(Run, Run.Player.Get());
				return true;
			}
			if (Frame % Each == 0)
			{
				const FRotator Looks(-60.0f, 0.0f, 0.0f);
				const FVector Middle = Mode->Stairs->GetActorLocation();
				PutThePlayer(Run, Middle + FVector(-60.0, -270.0, 0.0));
				Run.Camera->SetActorLocationAndRotation(Middle + FVector(0.0, 0.0, 60.0) - Looks.Vector() * Eyes[Eye].Value, Looks);
				LookFrom(Run, Run.Camera.Get());
			}
			if (Frame % Each == FramesBefore)
			{
				Save(Run, FString::Printf(TEXT("%s_stairs_%s"), *Name, Eyes[Eye].Key));
			}
			return false;
		};
	}

	/** A rule holds the stairs shut that lays nothing on them, the one of the Rule of Chaos that opens them by time, or no longer. */
	FStage HoldTheStairs(bool bShut)
	{
		return Do([bShut](FRun& Run)
		{
			ACataclysmDungeonGameMode* Mode = ModeOf(Run);
			Mode->FloorBrief.RuleOfChaosChange = bShut ? FCataclysmDungeonFloorRules::RuleOfChaosStairsOpenByTime : 0;
		});
	}

	/** Six pictures of the grate: two as it falls, and of its dust 0.1, 0.3, 0.6 and 1 second after it is gone. */
	FStage ShowTheGrateFall(const TCHAR* Eye, double EyeCm)
	{
		const TSharedRef<int32> Since = MakeShared<int32>(-1);
		return [Since, Eye, EyeCm](FRun& Run, int32 Frame)
		{
			const ACataclysmDungeonStairs* Stairs = ModeOf(Run)->Stairs;
			if (Frame == 0)
			{
				const FRotator Looks(-60.0f, 0.0f, 0.0f);
				Run.Camera->SetActorLocationAndRotation(Stairs->GetActorLocation() + FVector(0.0, 0.0, 60.0) - Looks.Vector() * EyeCm, Looks);
				LookFrom(Run, Run.Camera.Get());
			}
			if (*Since < 0 && Stairs->HowFarTheGrateFell() > 0.0f)
			{
				*Since = Frame;
				UE_LOG(LogCataclysm, Display, TEXT("PLACED THING SHOTS: the grate began to fall %d frames after nothing held the stairs"), Frame);
			}
			const int32 At = *Since < 0 ? -1 : Frame - *Since;
			const int32 Pictures[] = {8, 17, 30, 42, 60, 84};
			const int32 Which = Algo::IndexOf(Pictures, At);
			if (Which != INDEX_NONE)
			{
				Save(Run, FString::Printf(TEXT("DungeonStairs_3_falls_stairs_%s_%d"), Eye, Which + 1));
			}
			if (Frame > 600 && *Since < 0)
			{
				UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: the grate did not fall"));
				++Run.Missing;
				return true;
			}
			return At > 100;
		};
	}

	/** The stairs of 2026-12-24, on a floor without a rule and under what the two rules lay on them. */
	TArray<FStage> TheStairs()
	{
		using Effects = UCataclysmDungeonModifierEffects;
		UClass* const Imp = ACataclysmImpCharacter::StaticClass();
		TArray<FStage> Out;
		Out.Add(EnterAFloorOf(FString()));
		Out.Add(Wait(FramesForARule));
		Out.Add(ShowTheStairs(TEXT("DungeonStairs_1_open")));
		Out.Add(HoldTheStairs(true));
		Out.Add(Wait(FramesForARule));
		Out.Add(ShowTheStairs(TEXT("DungeonStairs_2_shut")));
		Out.Add(HoldTheStairs(false));
		Out.Add(ShowTheGrateFall(TEXT("near"), 500.0));
		Out.Add(HoldTheStairs(true));
		Out.Add(Wait(FramesForARule));
		Out.Add(HoldTheStairs(false));
		Out.Add(ShowTheGrateFall(TEXT("game"), 800.0));

		Out.Add(EnterAFloorOf(FString(Effects::BloodGatesKey)));
		Out.Add(Do([Imp](FRun& Run) { PutCreatures(Run, {Imp, Imp, Imp, Imp}); }));
		Out.Add(Wait(FramesForARule));
		Out.Add(ShowTheStairs(TEXT("DungeonStairs_4_under_gates")));
		Out.Add(Do([](FRun& Run) { Slay(Run, {0, 1}); }));
		Out.Add(Wait(2 * FramesForARule));
		Out.Add(ShowTheStairs(TEXT("DungeonStairs_5_gates_open")));

		Out.Add(EnterAFloorOf(FString(Effects::InfernalSealsKey)));
		Out.Add(Do([Imp](FRun& Run)
		{
			PutCreatures(Run, {Imp, Imp, Imp, Imp});
			ChooseTheBearers(Run);
		}));
		Out.Add(Wait(FramesForARule));
		Out.Add(Do([](FRun& Run) { Slay(Run, {0, 1, 2, 3}); }));
		Out.Add(Wait(2 * FramesForARule));
		Out.Add(ShowTheStairs(TEXT("DungeonStairs_6_seal_split")));
		return Out;
	}

	/**
	 * THE ARMS OF GRASPING TENTACLES through one round of all they do, by the rule itself: they come out, wait, turn to a player who comes near,
	 * grab, hold and lie limp. `EyeCm` is how far off the camera stands.
	 */
	FStage ShowTheTentacles(const TCHAR* Eye, double EyeCm)
	{
		struct FSeen
		{
			TWeakObjectPtr<UCataclysmGraspingArms> Arms;
			int32 Came = -1;
			int32 Held = -1;
		};
		const TSharedRef<FSeen> Seen = MakeShared<FSeen>();
		return [Seen, Eye, EyeCm](FRun& Run, int32 Frame)
		{
			if (Frame == 0)
			{
				*Seen = FSeen();
				Set(TEXT("Cataclysm.GraspingTentaclesRoll"), TEXT("100"));
			}
			if (Seen->Came < 0)
			{
				for (TObjectIterator<UCataclysmGraspingArms> It; It && !Seen->Arms.IsValid(); ++It)
				{
					if (It->GetWorld() == Run.World.Get() && It->IsRegistered())
					{
						Seen->Arms = *It;
					}
				}
				if (!Seen->Arms.IsValid())
				{
					if (Frame <= 1200)
					{
						return false;
					}
					UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: no tentacles came"));
					++Run.Missing;
					return true;
				}
				Seen->Came = Frame;
				const FRotator Looks(-60.0f, 0.0f, 0.0f);
				const FVector Aim = Seen->Arms->GetComponentLocation() + FVector(0.0, 0.0, 30.0);
				Run.Camera->SetActorLocationAndRotation(Aim - Looks.Vector() * EyeCm, Looks);
				LookFrom(Run, Run.Camera.Get());
				if (IsBarred(Run, Aim, Aim - Looks.Vector() * EyeCm))
				{
					UE_LOG(LogCataclysm, Display, TEXT("PLACED THING SHOTS: A WALL IS BEFORE THE CAMERA of the tentacles"));
				}
			}
			const UCataclysmGraspingArms* Arms = Seen->Arms.Get();
			if (!Arms)
			{
				UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: the tentacles went before their pictures were done"));
				++Run.Missing;
				return true;
			}
			const auto Take = [&Run, Eye](const TCHAR* State, int32 Number)
			{
				Save(Run, FString::Printf(TEXT("GraspingTentacles_%s_run_%s_%d"), State, Eye, Number));
			};
			const int32 At = Frame - Seen->Came;
			const int32 OutAt = Algo::IndexOf(TArray<int32>{8, 20, 34, 48}, At);
			const int32 WaitsAt = Algo::IndexOf(TArray<int32>{120, 200}, At);
			if (OutAt != INDEX_NONE)
			{
				Take(TEXT("1_out"), OutAt + 1);
			}
			if (WaitsAt != INDEX_NONE)
			{
				Take(TEXT("2_waits"), WaitsAt + 1);
			}
			if (At == 210)
			{
				// TWO METRES OFF, on the first side that has ground.
				const ACataclysmDungeonFloor* Floor = ModeOf(Run)->CurrentFloor;
				const FVector Crack = Arms->GetComponentLocation();
				for (const float Way : {250.0f, 110.0f, 180.0f, 0.0f})
				{
					const FVector There = Crack + FRotator(0.0f, Way, 0.0f).Vector() * 200.0;
					if (Floor->GetPlan().IsFloor(Floor->CellOfWorld(There)))
					{
						Run.Player->SetActorLocation(FVector(There.X, There.Y, Run.Player->GetActorLocation().Z), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
						break;
					}
				}
			}
			if (At == 270)
			{
				Take(TEXT("3_eager"), 1);
				Set(TEXT("Cataclysm.GraspingTentaclesRoll"), TEXT("0"));
			}
			if (Seen->Held < 0 && Arms->Does() == ECataclysmGraspingArmsDo::Hold)
			{
				Seen->Held = Frame;
				Set(TEXT("Cataclysm.GraspingTentaclesRoll"), TEXT("100"));
			}
			if (Seen->Held < 0)
			{
				if (At > 600)
				{
					UE_LOG(LogCataclysm, Error, TEXT("PLACED THING SHOTS: the tentacles took hold of nobody"));
					++Run.Missing;
				}
				return At > 600;
			}
			const int32 Holds = Frame - Seen->Held;
			const int32 HoldsAt = Algo::IndexOf(TArray<int32>{3, 9, 30, 80}, Holds);
			const int32 LimpAt = Algo::IndexOf(TArray<int32>{105, 240}, Holds);
			if (HoldsAt != INDEX_NONE)
			{
				Take(TEXT("4_holds"), HoldsAt + 1);
			}
			if (LimpAt != INDEX_NONE)
			{
				Take(TEXT("5_limp"), LimpAt + 1);
			}
			return Holds > 250;
		};
	}

	TArray<FStage> TheTentacles()
	{
		TArray<FStage> Out;
		for (const TPair<const TCHAR*, double>& Eye : {TPair<const TCHAR*, double>(TEXT("game"), 800.0), TPair<const TCHAR*, double>(TEXT("near"), 450.0)})
		{
			Out.Add(EnterAFloorOf(FString(UCataclysmDungeonModifierEffects::GraspingTentaclesKey)));
			Out.Add(Wait(FramesForARule));
			Out.Add(ShowTheTentacles(Eye.Key, Eye.Value));
		}
		return Out;
	}

	/** Only what was corrected on 2026-12-24: the blood from every side, and one Sentinel with its quarter. */
	TArray<FStage> TheBlood()
	{
		using Effects = UCataclysmDungeonModifierEffects;
		const FName Altar(Effects::BloodAltarKey);
		const FName Gates(Effects::BloodGatesKey);
		UClass* const Imp = ACataclysmImpCharacter::StaticClass();
		constexpr double BasinCm = 96.0;
		TArray<FStage> Out;
		Out.Add(EnterAFloorOf(Altar.ToString() + TEXT(",") + Gates.ToString()));
		Out.Add(Do([Imp](FRun& Run) { PutCreatures(Run, {Imp, Imp, Imp, Imp, Imp, Imp, Imp, Imp}); }));
		Out.Add(Wait(FramesForARule));
		Out.Add(Do([](FRun& Run) { Slay(Run, {0, 1}); FeedTheAltarTo(Run, Effects::BloodAltarDeathsToCeiling / 2); }));
		Out.Add(Wait(FramesForARule));
		Out.Add(ShowARule(TEXT("BloodAltar_2_half"), Altar));
		Out.Add(ShowFromFourSides(TEXT("BloodAltar_2_half"), Altar, BasinCm));
		Out.Add(ShowFromFourSides(TEXT("BloodGates_2_half"), Gates, 0.0));
		Out.Add(Do([](FRun& Run) { FeedTheAltarTo(Run, Effects::BloodAltarDeathsToCeiling); }));
		Out.Add(Wait(FramesForARule));
		Out.Add(ShowARule(TEXT("BloodAltar_3_full"), Altar));
		Out.Add(ShowFromFourSides(TEXT("BloodAltar_3_full"), Altar, BasinCm));

		Out.Add(EnterAFloorOf(FString(Effects::InfernalSealsKey)));
		Out.Add(Do([Imp](FRun& Run)
		{
			PutCreatures(Run, {Imp, ACataclysmCorruptedSentinelCharacter::StaticClass(), Imp, Imp});
			ChooseTheBearers(Run);
		}));
		Out.Add(Wait(FramesForARule));
		const TSharedRef<FFit> Fit = MakeShared<FFit>();
		for (const EEye Eye : {EEye::Behind, EEye::Game})
		{
			Out.Add(ShowABearer(TEXT("BearerSentinel_1_stands_run"), 1, Eye, /*bRuns=*/false, Fit));
			Out.Add(ShowABearer(TEXT("BearerSentinel_2_runs_run"), 1, Eye, /*bRuns=*/true, Fit));
		}
		Out.Add(Do([Fit](FRun&) { SayTheFit(TEXT("BearerSentinel as it runs"), *Fit); }));
		Out.Add(ShowARule(TEXT("InfernalSeal_1_empty"), FName(Effects::InfernalSealsKey)));
		return Out;
	}

	/** One frame of the rules' pictures. Answers whether there is another. */
	bool ShowTheRules(FRun& Run)
	{
		if (!Run.Stages.IsValidIndex(Run.Stage))
		{
			Quit(Run.Missing == 0, FString::Printf(TEXT("the rules that count, at the stairs and on two bearers; %d things missing"), Run.Missing));
			return false;
		}
		// THE FULL ALTAR'S BLOWS are the rule's, and the pictures need a living player.
		if (UAbilitySystemComponent* Its = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Run.Player.Get()))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
										 Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
		}
		if (Run.Stages[Run.Stage](Run, Run.StageFrame++))
		{
			++Run.Stage;
			Run.StageFrame = 0;
		}
		return true;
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
			Run.Shows = Run.bRules ? TArray<FShow>() : EverythingToShow();
			Run.Stages = !Run.bRules ? TArray<FStage>()
				: FParse::Param(FCommandLine::Get(), TEXT("CataclysmPlacedStairs")) ? TheStairs()
				: FParse::Param(FCommandLine::Get(), TEXT("CataclysmPlacedTentacles")) ? TheTentacles()
				: FParse::Param(FCommandLine::Get(), TEXT("CataclysmPlacedBlood")) ? TheBlood() : TheRules();
			FString Only;
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmPlacedOnly="), Only) && !Only.IsEmpty())
			{
				TArray<FString> Names;
				Only.ParseIntoArray(Names, TEXT("+"));
				Run.Shows.RemoveAll([&Names](const FShow& Show)
				{
					return !Names.ContainsByPredicate([&Show](const FString& Name) { return Show.Name.StartsWith(Name); });
				});
			}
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
		return Run.bRules ? ShowTheRules(Run) : Run.bCost ? Measure(Run) : Photograph(Run);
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
		GRun->bRules = FParse::Param(FCommandLine::Get(), TEXT("CataclysmPlacedRules"));
		if (GRun->bRules)
		{
			// NO CREATURE BUT THOSE THE PICTURES PUT THERE, and enough floors that none of them is the last.
			Set(TEXT("Cataclysm.DungeonEnemyScale"), TEXT("0"));
			Set(TEXT("Cataclysm.DungeonFloorCount"), TEXT("10"));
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
