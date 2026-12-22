// Copyright Stephen Dubois. All Rights Reserved.

// DEVELOPMENT ONLY: two console commands that show the eight dungeon looks. They have no automated test: what they put on
// the screen is their check.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonLook.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace CataclysmDungeonLookShots
{
	/** One picture: its file's name, whose look, and whether the look's movement is stopped for it. */
	struct FShot
	{
		const TCHAR* Name;
		ECataclysmType Sender;
		bool bStandingStill;
	};

	/** CHAOS THREE TIMES: moving, moving a few seconds later, and standing still, so its movement can be judged. */
	const FShot Shots[] = {
		{TEXT("Demonic"), ECataclysmType::Demonic, false},
		{TEXT("Death"), ECataclysmType::Death, false},
		{TEXT("War"), ECataclysmType::War, false},
		{TEXT("Pestilence"), ECataclysmType::Pestilence, false},
		{TEXT("Famine"), ECataclysmType::Famine, false},
		{TEXT("Celestial"), ECataclysmType::Celestial, false},
		{TEXT("Chaos"), ECataclysmType::Chaos, false},
		{TEXT("Chaos_later"), ECataclysmType::Chaos, false},
		{TEXT("Chaos_still"), ECataclysmType::Chaos, true},
		{TEXT("Void"), ECataclysmType::Void, false},
	};

	/** How long each look is worn, and how far into that it is photographed: the textures are loaded by then and the
	 *  marker is three quarters filled. */
	constexpr float SecondsEach = 4.0f;
	constexpr float PhotographedAfter = 3.0f;

	/** The marker's and the hazard's radius, and how far each stands from the player. */
	constexpr float RadiusCm = 200.0f;
	constexpr float AsideCm = 330.0f;

	ACataclysmDungeonFloor* FloorIn(const UWorld* World)
	{
		const ACataclysmDungeonGameMode* Mode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
		return Mode && Mode->CurrentFloor && Mode->CurrentFloor->IsBuilt() ? Mode->CurrentFloor.Get() : nullptr;
	}

	/** The cell nearest the entrance with ground on all eight sides of it, or the entrance. */
	FIntPoint OpenCell(const ACataclysmDungeonFloor& Floor)
	{
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		FIntPoint Best = Plan.Entrance;
		int32 Nearest = MAX_int32;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			const int32 Away = (Cell - Plan.Entrance).SizeSquared();
			bool bOpen = Away > 0 && Away < Nearest;
			for (int32 Y = -1; bOpen && Y <= 1; ++Y)
			{
				for (int32 X = -1; bOpen && X <= 1; ++X)
				{
					bOpen = Plan.IsFloor(Cell + FIntPoint(X, Y));
				}
			}
			if (bOpen)
			{
				Best = Cell;
				Nearest = Away;
			}
		}
		return Best;
	}

	/** Puts the player on open ground and the nearest creature beside them. Nothing drives any creature of the floor from
	 *  here on, so that it stands and none kills the player before the last picture. */
	void Place(UWorld& World, const ACataclysmDungeonFloor& Floor, APawn& Player)
	{
		FVector Where = Floor.WorldOfCell(OpenCell(Floor));
		Where.Z = Player.GetActorLocation().Z;
		Player.TeleportTo(Where, Player.GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true);

		ACataclysmEnemyCharacter* Creature = nullptr;
		double Nearest = TNumericLimits<double>::Max();
		for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
		{
			It->DetachFromControllerPendingDestroy();
			const double Away = FVector::DistSquared(It->GetActorLocation(), Where);
			if (Away < Nearest)
			{
				Nearest = Away;
				Creature = *It;
			}
		}
		if (Creature)
		{
			Creature->TeleportTo(FVector(Where.X, Where.Y, Creature->GetActorLocation().Z)
									 + FVector(AsideCm, 0.0, 0.0),
								 FRotator(0.0, 180.0, 0.0), /*bIsATest=*/false, /*bNoCheck=*/true);
		}
	}

	void Photograph(TWeakObjectPtr<UWorld> WeakWorld, int32 Index)
	{
		if (!WeakWorld.IsValid())
		{
			return;
		}
		const FString File = FPaths::Combine(FPaths::ScreenShotDir(), FString::Printf(TEXT("DungeonLook_%s.png"), Shots[Index].Name));
		FScreenshotRequest::RequestScreenshot(File, /*bInShowUI=*/true, /*bAddFilenameSuffix=*/false);
		UE_LOG(LogCataclysm, Log, TEXT("DUNGEON LOOK SHOT %d of %d: %s"), Index + 1, static_cast<int32>(UE_ARRAY_COUNT(Shots)),
			   Shots[Index].Name);
	}

	/** Wears one look, with an enemy's marker on one side of the player and that Cataclysm's own ground hazard on the
	 *  other, drawn as `ACataclysmGroundZone` draws one, and sets the picture and the look after it. */
	void Show(TWeakObjectPtr<UWorld> WeakWorld, int32 Index, TWeakObjectPtr<ACataclysmTelegraphMarker> Earlier)
	{
		if (ACataclysmTelegraphMarker* Before = Earlier.Get())
		{
			Before->Dismiss();
		}
		UWorld* World = WeakWorld.Get();
		ACataclysmDungeonFloor* Floor = FloorIn(World);
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		APawn* Player = Controller ? Controller->GetPawn() : nullptr;
		if (Index >= static_cast<int32>(UE_ARRAY_COUNT(Shots)))
		{
			return;
		}
		const FShot& Shot = Shots[Index];
		if (!Floor || !Player || !FCataclysmDungeonLooks::Wear(*Floor, Shot.Sender))
		{
			UE_LOG(LogCataclysm, Log, TEXT("DUNGEON LOOK SHOTS: stopped at %s; no floor, no player or no look"), Shot.Name);
			return;
		}
		if (Index == 0)
		{
			Place(*World, *Floor, *Player);
		}
		if (Shot.bStandingStill)
		{
			for (const UInstancedStaticMeshComponent* Blocks : {Floor->Ground.Get(), Floor->Walls.Get()})
			{
				if (UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Blocks->GetMaterial(0)))
				{
					Paint->SetScalarParameterValue(FCataclysmDungeonLooks::DriftParameter, 0.0f);
				}
			}
		}

		FVector Feet = Player->GetActorLocation();
		Feet.Z = Floor->GetActorLocation().Z;
		ACataclysmTelegraphMarker::ShowCircle(Floor, Feet - FVector(0.0, AsideCm, 0.0), RadiusCm, SecondsEach);
		FLinearColor Primary = FLinearColor::White;
		FLinearColor Secondary;
		UCataclysmElementVisuals::ColoursFor(FCataclysmDungeonFloorRules::CreatureDamageTypeFor(Shot.Sender), Primary,
											 Secondary);
		const FVector Beside = Feet + FVector(0.0, AsideCm, 0.0);
		const TWeakObjectPtr<ACataclysmTelegraphMarker> Hazard =
			ACataclysmTelegraphMarker::ShowGroundHazard(Floor, Beside, Beside, RadiusCm, Primary);

		FTimerHandle Picture;
		World->GetTimerManager().SetTimer(
			Picture, FTimerDelegate::CreateStatic(&Photograph, WeakWorld, Index), PhotographedAfter, /*bLoop=*/false);
		FTimerHandle Next;
		World->GetTimerManager().SetTimer(
			Next, FTimerDelegate::CreateStatic(&Show, WeakWorld, Index + 1, Hazard), SecondsEach, /*bLoop=*/false);
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmDungeonLookShotsCommand(
	TEXT("Cataclysm.DungeonLookShots"),
	TEXT("DEVELOPMENT ONLY. That many seconds later, put the player on open ground in a dungeon and photograph all eight "
		 "looks beside an enemy's marker and that Cataclysm's ground hazard: Cataclysm.DungeonLookShots 5. Writes "
		 "DungeonLook_<name>.png into the screenshots folder. The floor keeps the last look."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			const float Start = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.0f;
			if (!World || Start <= 0.0f)
			{
				Ar.Log(TEXT("Cataclysm.DungeonLookShots takes seconds above nought. Nothing was set."));
				return;
			}
			FTimerHandle First;
			World->GetTimerManager().SetTimer(
				First,
				FTimerDelegate::CreateStatic(&CataclysmDungeonLookShots::Show, TWeakObjectPtr<UWorld>(World), 0,
											 TWeakObjectPtr<ACataclysmTelegraphMarker>()),
				Start, /*bLoop=*/false);
			Ar.Logf(TEXT("Dungeon look shots: %d pictures, the first look in %.1f s."),
					static_cast<int32>(UE_ARRAY_COUNT(CataclysmDungeonLookShots::Shots)), Start);
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmDungeonLookCommand(
	TEXT("Cataclysm.DungeonLook"),
	TEXT("DEVELOPMENT ONLY. Dress the dungeon floor you stand on in one Cataclysm's look: Cataclysm.DungeonLook Famine. "
		 "The next floor wears its own again."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			const int64 Value = Args.Num() == 1 ? StaticEnum<ECataclysmType>()->GetValueByNameString(Args[0]) : INDEX_NONE;
			ACataclysmDungeonFloor* Floor = CataclysmDungeonLookShots::FloorIn(World);
			if (Value <= 0 || !Floor)
			{
				Ar.Log(TEXT("Cataclysm.DungeonLook takes one of Demonic, Death, War, Pestilence, Famine, Celestial, Chaos and "
							"Void, on a dungeon floor. Nothing was changed."));
				return;
			}
			Ar.Log(FCataclysmDungeonLooks::Wear(*Floor, static_cast<ECataclysmType>(Value))
					   ? *FString::Printf(TEXT("The floor wears %s's look."), *Args[0])
					   : TEXT("The look's materials are not in this checkout. Nothing was changed."));
		}));

#endif // !UE_BUILD_SHIPPING
