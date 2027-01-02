// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSiegeMotion.h"
#include "Character/CataclysmSiegeWeaponCharacter.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Dungeon/CataclysmSiegeShot.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Player/CataclysmPlayerController.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/** In `CataclysmVillageDungeonFilm.cpp`: the walk from one cell to another, and a weapon in the player's hand. */
namespace CataclysmVillageDungeonFilm
{
	TArray<FIntPoint> WalkBetween(const FCataclysmFloorPlan& Plan, FIntPoint From, FIntPoint To);
	bool ArmThePlayer(ACataclysmPlayerCharacter& Player);
}

/**
 * `Cataclysm.SiegeFilm <folder> <seed>`: DEVELOPMENT ONLY. War's siege, floors 1 and 4, and quits the game when it is done. Written
 * after `CataclysmVillageDungeonFilm.cpp`; `tools/siege_film.py` starts it and puts its pictures together.
 *
 * 1. `army_above.png`, and the film `army`: the player runs toward the stairs, and whoever of the army comes near him dies, until the
 *    stairs open. STAGED: nobody is fought, the dead are dead at a frame's word. What is shown is the goal line, the bar and the opening.
 * 2. `weapons_above.png` and `weapons_map.png`, the map the player can open.
 * 3. Each weapon's shot, single pictures: `<kind>_fires_<number>_<ms>ms.png` from beside the weapon, counted from the moment the shot leaves it,
 *    and `<kind>_strikes_...` from the game's own camera where the player stands, counted from the first landing. Only the one shot is in the air.
 * 4. Each weapon bursting, `<kind>_bursts_...` from the game's camera and `<kind>_burst_near_...` from beside it.
 * 5. The film `weapons`: a fresh floor 4 whose weapons fire as they do in play; the player runs to two of them and strikes each for 3.5 seconds,
 *    and it then bursts. STAGED: it does not burst of the blows.
 * 6. WHAT A FRAME COSTS with four weapons and twelve creatures round the player and a shot every second and a half.
 *
 * IT THROWS AWAY THE RUN IN PROGRESS, so start the game with a `-UserDir` of its own. No automated test: it is a camera.
 */
namespace CataclysmSiegeFilm
{
	constexpr int32 FramesASecond = 60;
	constexpr int32 FramesAPicture = 2;
	constexpr int32 SettlesFrames = 150;
	constexpr float MostSecondsToOpen = 240.0f;
	constexpr int32 CostFrames = 540;
	constexpr int32 CostFramesNotCounted = 120;

	struct FFilm;
	/** One part of the film. Called once a frame with `Film.Frame` from 0; answers whether it is over. */
	using FStep = TFunction<bool(FFilm&)>;

	struct FFilm
	{
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		FString Seed;
		double Began = 0.0;
		bool bOpened = false;
		bool bFailed = false;
		TArray<FStep> Steps;
		int32 Step = 0;
		int32 Frame = 0;
		int32 Pictures = 0;
		ACataclysmPlayerCharacter* Player = nullptr;
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;
		const ACataclysmDungeonFloor* Floor = nullptr;
		TWeakObjectPtr<ACameraActor> Camera;
		/** What a part keeps from one frame to the next. */
		TWeakObjectPtr<ACataclysmSiegeWeaponCharacter> Weapon;
		TArray<FVector> Way;
		int32 Next = 0;
		int32 Since = INDEX_NONE;
		int32 Shots = 0;
		double Milliseconds = 0.0;
		double GameThread = 0.0;
		int32 Counted = 0;
	};

	const TCHAR* const Names[] = {TEXT("bombard"), TEXT("catapult"), TEXT("trebuchet")};

	void Set(const TCHAR* Name, const TCHAR* Value)
	{
		if (IConsoleVariable* const Control = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Control->Set(Value, ECVF_SetByConsole);
			return;
		}
		UE_LOG(LogCataclysm, Error, TEXT("SIEGE FILM: there is no console variable %s"), Name);
	}

	void Shoot(const FFilm& Film, const FString& Name)
	{
		FScreenshotRequest::RequestScreenshot(Film.Folder / (Name + TEXT(".png")), /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
	}

	bool Fails(FFilm& Film, const TCHAR* Why)
	{
		UE_LOG(LogCataclysm, Error, TEXT("SIEGE FILM: %s"), Why);
		Film.bFailed = true;
		return true;
	}

	/** Whether the pictures are not ready yet: shaders still compile. The part's frames then begin again. */
	bool Waits(FFilm& Film)
	{
#if WITH_EDITOR
		if (Film.Frame < SettlesFrames && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
		{
			Film.Frame = 0;
			return true;
		}
#endif
		return Film.Frame < SettlesFrames;
	}

	void ShowInterface(const FFilm& Film, bool bShown)
	{
		if (AHUD* const Painted = Film.Controller->GetHUD())
		{
			Painted->bShowHUD = bShown;
		}
	}

	void LookFrom(FFilm& Film, const FVector& From, const FVector& To, float Wide)
	{
		if (!Film.Camera.IsValid())
		{
			Film.Camera = Film.World->SpawnActor<ACameraActor>(From, FRotator::ZeroRotator);
		}
		if (ACameraActor* const Camera = Film.Camera.Get())
		{
			Camera->SetActorLocationAndRotation(From, (To - From).Rotation());
			Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
			Camera->GetCameraComponent()->SetFieldOfView(Wide);
			Film.Controller->SetViewTarget(Camera);
		}
	}

	void LookAsThePlayer(FFilm& Film) { Film.Controller->SetViewTarget(Film.Player); }

	/** A picture of the whole floor from straight above. */
	FStep FromAbove(const TCHAR* Name)
	{
		return [Name](FFilm& Film)
		{
			if (Film.Frame == 0)
			{
				ShowInterface(Film, false);
				constexpr double High = 30000.0;
				const FVector From = Film.Floor->GetActorLocation() + FVector(0.0, 0.0, High);
				const FIntPoint Size = GEngine->GameViewport->Viewport->GetSizeXY();
				const double Shape = static_cast<double>(Size.X) / FMath::Max(Size.Y, 1);
				const double Cells = FMath::Max<double>(Film.Floor->GetPlan().Width, Film.Floor->GetPlan().Height / Shape);
				LookFrom(Film, From, From - FVector(0.0, 0.0, 1.0), static_cast<float>(2.0 * FMath::RadiansToDegrees(FMath::Atan(Cells * FCataclysmFloorGenerator::CellSizeCm * 0.55 / High * Shape))));
				Film.Camera->SetActorRotation(FRotator(-90.0, 0.0, 0.0));
			}
			if (Waits(Film))
			{
				return false;
			}
			if (Film.Frame == SettlesFrames)
			{
				Shoot(Film, Name);
			}
			if (Film.Frame < SettlesFrames + 20)
			{
				return false;
			}
			LookAsThePlayer(Film);
			return true;
		};
	}

	void WalkTo(FFilm& Film, const FIntPoint& Cell)
	{
		Film.Way.Reset();
		Film.Next = 0;
		for (const FIntPoint& One : CataclysmVillageDungeonFilm::WalkBetween(Film.Floor->GetPlan(), Film.Floor->CellOfWorld(Film.Player->GetActorLocation()), Cell))
		{
			Film.Way.Add(Film.Floor->WorldOfCell(One));
		}
	}

	/** A step along the way. Answers whether its end is reached. */
	bool Walks(FFilm& Film)
	{
		while (Film.Way.IsValidIndex(Film.Next) && FVector::Dist2D(Film.Way[Film.Next], Film.Player->GetActorLocation()) < 120.0)
		{
			++Film.Next;
		}
		if (!Film.Way.IsValidIndex(Film.Next))
		{
			return true;
		}
		Film.Player->AddMovementInput((Film.Way[Film.Next] - Film.Player->GetActorLocation()).GetSafeNormal2D());
		return false;
	}

	/** One picture in two frames into a folder that becomes a film. */
	void Films(FFilm& Film, const TCHAR* Name)
	{
		if (Film.Frame == 0)
		{
			Film.Pictures = 0;
			ShowInterface(Film, true);
		}
		if (Film.Frame % FramesAPicture == 0)
		{
			Shoot(Film, FString::Printf(TEXT("%s/%05d"), Name, Film.Pictures++));
		}
	}

	bool TheArmyFalls(FFilm& Film)
	{
		Films(Film, TEXT("army"));
		if (Film.Frame == 0)
		{
			WalkTo(Film, Film.Floor->GetPlan().Exit);
			Film.Since = INDEX_NONE;
			UE_LOG(LogCataclysm, Display, TEXT("SIEGE FILM: the army of floor 1 is %d; %d cells to the stairs"), Film.Mode->SiegeArmyStarted(), Film.Way.Num());
		}
		const bool bAtTheEnd = Walks(Film);
		if (!Film.Mode->SiegeSealsTheStairs())
		{
			if (Film.Since == INDEX_NONE)
			{
				Film.Since = Film.Frame;
				UE_LOG(LogCataclysm, Display, TEXT("SIEGE FILM: the stairs open at %.1f s with %d of %d fallen"), static_cast<float>(Film.Frame) / FramesASecond, Film.Mode->SiegeArmyFallen(),
					   Film.Mode->SiegeArmyStarted());
			}
			return Film.Frame - Film.Since > 5 * FramesASecond;
		}
		// THREE A SECOND NEAR HIM, and once he has come to the stairs or has run half a minute, everybody else quickly.
		const bool bQuickly = bAtTheEnd || Film.Frame > 30 * FramesASecond;
		if (Film.Frame > FramesASecond && Film.Frame % (bQuickly ? 2 : 20) == 0)
		{
			ACataclysmEnemyCharacter* Nearest = nullptr;
			double Least = bQuickly ? TNumericLimits<double>::Max() : FMath::Square(1100.0);
			for (TActorIterator<ACataclysmEnemyCharacter> Enemy(Film.World.Get()); Enemy; ++Enemy)
			{
				const double Far = FVector::DistSquared2D(Enemy->GetActorLocation(), Film.Player->GetActorLocation());
				if (Enemy->bOfTheSiegesArmy && !UCataclysmSkillEffects::IsDead(*Enemy) && Far < Least)
				{
					Nearest = *Enemy;
					Least = Far;
				}
			}
			if (Nearest)
			{
				Nearest->HandleDeath();
			}
		}
		return Film.Frame > 90 * FramesASecond ? Fails(Film, TEXT("the stairs did not open in a minute and a half")) : false;
	}

	FStep GoTo(int32 Floor, bool bFires)
	{
		return [Floor, bFires](FFilm& Film)
		{
			if (Film.Frame == 0)
			{
				Set(TEXT("Cataclysm.SiegeFires"), bFires ? TEXT("1") : TEXT("0"));
				if (!Film.Mode->GoToFloor(Floor, Film.Player))
				{
					return Fails(Film, TEXT("a floor was not built"));
				}
			}
			return Film.Frame > 30;
		};
	}

	bool TheMap(FFilm& Film)
	{
		if (Film.Frame == 0)
		{
			ShowInterface(Film, true);
			if (!Film.Controller->IsFloorMapShown())
			{
				Film.Controller->ToggleFloorMap();
			}
			FString Kinds;
			for (const ACataclysmDungeonGameMode::FSiegeWeaponHere& One : Film.Mode->SiegeWeaponsNow())
			{
				Kinds += FString(Names[static_cast<int32>(One.Kind)]) + TEXT(" ");
			}
			UE_LOG(LogCataclysm, Display, TEXT("SIEGE FILM: floor 4 has %s"), *Kinds);
		}
		if (Film.Frame == 40)
		{
			Shoot(Film, TEXT("weapons_map"));
		}
		if (Film.Frame == 60)
		{
			Film.Controller->ToggleFloorMap();
			ShowInterface(Film, false);
		}
		return Film.Frame > 62;
	}

	/** The player's place for a shot: free ground about so far from the weapon, toward where the trebuchet throws if there is any. */
	FVector PlaceBefore(const FFilm& Film, const FVector& Weapon, double Away)
	{
		const FCataclysmFloorPlan& Plan = Film.Floor->GetPlan();
		FVector Best = Weapon - FVector(Away, 0.0, 0.0);
		double Least = TNumericLimits<double>::Max();
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell) || Plan.TakenCells.Contains(Cell))
			{
				continue;
			}
			const FVector Here = Film.Floor->WorldOfCell(Cell);
			const double Far = FVector::Dist2D(Here, Weapon);
			const double Wrong = FMath::Abs(Far - Away) + 900.0 * (1.0 + (Here - Weapon).GetSafeNormal2D().X);
			if (Wrong < Least)
			{
				Least = Wrong;
				Best = Here;
			}
		}
		return Best;
	}

	void StandAt(const FFilm& Film, const FVector& Where, const FVector& Looks)
	{
		Film.Player->TeleportTo(FVector(Where.X, Where.Y, Film.Player->GetActorLocation().Z), (Looks - Where).GetSafeNormal2D().Rotation());
	}

	/** The floor's first weapon of a kind, or one put where the last of that kind stood. */
	ACataclysmSiegeWeaponCharacter* WeaponOf(FFilm& Film, ECataclysmSiegeWeapon Kind)
	{
		FVector Where = FVector::ZeroVector;
		for (const ACataclysmDungeonGameMode::FSiegeWeaponHere& One : Film.Mode->SiegeWeaponsNow())
		{
			if (One.Kind == Kind && ACataclysmDungeonGameMode::SiegeWeaponStands(One))
			{
				return One.Body.Get();
			}
			Where = One.Kind == Kind ? One.Where : Where;
		}
		for (TActorIterator<ACataclysmSiegeWreck> Wreck(Film.World.Get()); Wreck; ++Wreck)
		{
			if (FVector::Dist2D(Wreck->GetActorLocation(), Where) < 100.0)
			{
				Wreck->Destroy();
			}
		}
		return ACataclysmSiegeWeaponCharacter::Raise(Film.World.Get(), Kind, Where);
	}

	void LookFromBeside(FFilm& Film, const ACataclysmSiegeWeaponCharacter& Weapon)
	{
		const ECataclysmSiegeWeapon Kind = Weapon.Kind();
		const FVector From = Kind == ECataclysmSiegeWeapon::Bombard ? FVector(420.0, 620.0, 330.0) : Kind == ECataclysmSiegeWeapon::Catapult ? FVector(260.0, 760.0, 400.0) : FVector(500.0, 1700.0, 720.0);
		const FVector To = Kind == ECataclysmSiegeWeapon::Bombard ? FVector(90.0, 0.0, 90.0) : Kind == ECataclysmSiegeWeapon::Catapult ? FVector(20.0, 0.0, 190.0) : FVector(-60.0, 0.0, 760.0);
		const FVector Foot = Weapon.FootOnTheFloor();
		const FRotator Turned = Weapon.GetActorRotation();
		LookFrom(Film, Foot + Turned.RotateVector(From), Foot + Turned.RotateVector(To), 70.0f);
	}

	/** Takes the picture whose moment this frame is. `Zero` is the frame they are counted from. */
	void AtTheirMoments(const FFilm& Film, const FString& Name, TConstArrayView<double> Moments, double Zero)
	{
		for (int32 Number = 0; Number < Moments.Num(); ++Number)
		{
			if (Film.Frame == FMath::RoundToInt32(Zero + Moments[Number] * FramesASecond))
			{
				Shoot(Film, FString::Printf(TEXT("%s_%d_%dms"), *Name, Number + 1, FMath::RoundToInt32(1000.0 * Moments[Number])));
			}
		}
	}

	/** One shot of a weapon, from beside it or from where it lands. */
	FStep AShot(ECataclysmSiegeWeapon Kind, bool bNear)
	{
		return [Kind, bNear](FFilm& Film)
		{
			static const double Fires[] = {-0.45, -0.2, -0.05, 0.03, 0.08, 0.15, 0.3, 0.8, 2.5};
			static const double Strikes[] = {-0.2, -0.06, 0.05, 0.15, 0.3, 0.5, 0.8, 1.6, 2.8};
			// LONG ENOUGH TO HAVE TURNED to him.
			constexpr int32 Begins = 4 * FramesASecond;
			if (Film.Frame == 0)
			{
				Film.Weapon = WeaponOf(Film, Kind);
				if (!Film.Weapon.IsValid())
				{
					return Fails(Film, TEXT("there is no such weapon"));
				}
				const FVector Foot = Film.Weapon->FootOnTheFloor();
				StandAt(Film, PlaceBefore(Film, Foot, 1700.0), Foot);
				ShowInterface(Film, false);
			}
			ACataclysmSiegeWeaponCharacter* const Weapon = Film.Weapon.Get();
			if (!Weapon)
			{
				return Fails(Film, TEXT("the weapon is gone"));
			}
			Weapon->Follow(Film.Player);
			if (Film.Frame == Begins)
			{
				if (bNear)
				{
					LookFromBeside(Film, *Weapon);
				}
				ACataclysmSiegeShot::Begin(*Weapon, Film.Player->GetActorLocation(), 1.0f, FName(TEXT("Physical")));
				UE_CLOG(bNear, LogCataclysm, Display, TEXT("SIEGE FILM: the %s is %s, %.0f degrees off the player, %.0f cm from him"), Names[static_cast<int32>(Kind)],
						Weapon->IsOfParts() ? TEXT("made of its parts") : TEXT("ONE WHOLE MODEL: ITS PARTS ARE NOT THERE"), Weapon->StillToTurn(Film.Player->GetActorLocation()),
						FVector::Dist2D(Weapon->GetActorLocation(), Film.Player->GetActorLocation()));
			}
			const double Leaves = Begins + ACataclysmSiegeShot::LeavesAt(Kind) * FramesASecond;
			const double Lands = Begins + FCataclysmSiege::Shot(Kind).WarningSeconds * FramesASecond;
			AtTheirMoments(Film, FString(Names[static_cast<int32>(Kind)]) + (bNear ? TEXT("_fires") : TEXT("_strikes")), bNear ? MakeArrayView(Fires) : MakeArrayView(Strikes), bNear ? Leaves : Lands);
			if (Film.Frame < Begins + 6 * FramesASecond)
			{
				return false;
			}
			LookAsThePlayer(Film);
			return true;
		};
	}

	/** A weapon in its pit with the player beside it, from his own camera: before it at the gap, at its two flanks and behind it, as near as its blocks let him. */
	FStep InItsPit(ECataclysmSiegeWeapon Kind)
	{
		return [Kind](FFilm& Film)
		{
			static const FVector Sides[] = {FVector(-1.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0), FVector(0.0, -1.0, 0.0), FVector(1.0, 0.0, 0.0)};
			constexpr int32 FramesASide = 90;
			const int32 Side = Film.Frame / FramesASide;
			if (Film.Frame == 0)
			{
				Film.Weapon = WeaponOf(Film, Kind);
				ShowInterface(Film, false);
			}
			const ACataclysmSiegeWeaponCharacter* const Weapon = Film.Weapon.Get();
			if (!Weapon)
			{
				return Fails(Film, TEXT("there is no such weapon to stand beside"));
			}
			if (Side >= UE_ARRAY_COUNT(Sides))
			{
				return true;
			}
			if (Film.Frame % FramesASide == 0)
			{
				const FVector Foot = Weapon->FootOnTheFloor();
				const float High = Film.Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Wide = Film.Player->GetCapsuleComponent()->GetScaledCapsuleRadius();
				FCollisionQueryParams Query;
				Query.AddIgnoredActor(Film.Player);
				double Away = 40.0;
				while (Away < 700.0 && Film.World->OverlapBlockingTestByProfile(Foot + Sides[Side] * Away + FVector(0.0, 0.0, High + 6.0), FQuat::Identity, TEXT("Pawn"), FCollisionShape::MakeCapsule(Wide, High), Query))
				{
					Away += 2.0;
				}
				StandAt(Film, Foot + Sides[Side] * Away, Foot);
				UE_LOG(LogCataclysm, Display, TEXT("SIEGE FILM: beside the %s, side %d, he stands %.0f cm from its middle"), Names[static_cast<int32>(Kind)], Side + 1, Away);
			}
			if (Film.Frame % FramesASide == FramesASide - 20)
			{
				Shoot(Film, FString::Printf(TEXT("%s_pit_%d_0ms"), Names[static_cast<int32>(Kind)], Side + 1));
			}
			return false;
		};
	}

	FStep ABurst(ECataclysmSiegeWeapon Kind, bool bNear)
	{
		return [Kind, bNear](FFilm& Film)
		{
			static const double Moments[] = {-0.1, 0.03, 0.08, 0.15, 0.3, 0.5, 0.8, 1.5, 2.5};
			constexpr int32 Begins = 2 * FramesASecond;
			if (Film.Frame == 0)
			{
				Film.Weapon = WeaponOf(Film, Kind);
				if (!Film.Weapon.IsValid())
				{
					return Fails(Film, TEXT("there is no such weapon to burst"));
				}
				const FVector Foot = Film.Weapon->FootOnTheFloor();
				StandAt(Film, Film.Floor->NearestGroundTo(Foot - FVector(520.0, 0.0, 0.0), 60.0f), Foot);
				if (bNear)
				{
					LookFromBeside(Film, *Film.Weapon);
				}
			}
			if (Film.Frame == Begins && Film.Weapon.IsValid())
			{
				Film.Weapon->HandleDeath();
			}
			AtTheirMoments(Film, FString(Names[static_cast<int32>(Kind)]) + (bNear ? TEXT("_burst_near") : TEXT("_bursts")), Moments, Begins);
			if (Film.Frame < Begins + 3 * FramesASecond)
			{
				return false;
			}
			LookAsThePlayer(Film);
			return true;
		};
	}

	/** Runs to the nearest weapon that stands, strikes it, and it bursts; twice. */
	bool TwoWeaponsFall(FFilm& Film)
	{
		Films(Film, TEXT("weapons"));
		const int32 Destroyed = Film.Mode->SiegeWeaponsDestroyed();
		if (Film.Frame == 0)
		{
			Film.Weapon = nullptr;
			Film.Since = INDEX_NONE;
			Film.Shots = 0;
		}
		if (Destroyed >= 2)
		{
			Film.Since = Film.Since == INDEX_NONE ? Film.Frame : Film.Since;
			if (Film.Frame - Film.Since < 4 * FramesASecond)
			{
				return false;
			}
			UE_LOG(LogCataclysm, Display, TEXT("SIEGE FILM: two weapons destroyed after %.1f s; \"%s\""), static_cast<float>(Film.Since) / FramesASecond, *Film.Mode->SiegeGoalLine());
			Film.Controller->ForgetCursorForTest();
			return true;
		}
		if (Film.Weapon.IsValid() && !UCataclysmSkillEffects::IsDead(Film.Weapon.Get()))
		{
			ACataclysmSiegeWeaponCharacter* const Weapon = Film.Weapon.Get();
			const FVector Foot = Weapon->FootOnTheFloor();
			if (!Walks(Film))
			{
				return Film.Frame > 120 * FramesASecond ? Fails(Film, TEXT("the player did not come to the weapon")) : false;
			}
			// AT ITS BLOCKS.
			Film.Since = Film.Since == INDEX_NONE ? Film.Frame : Film.Since;
			const int32 Struck = Film.Frame - Film.Since;
			Film.Controller->PointCursorForTest(Weapon, Foot);
			if (Struck < 40)
			{
				Film.Player->AddMovementInput((Foot - Film.Player->GetActorLocation()).GetSafeNormal2D());
			}
			else if (Struck % 30 == 0)
			{
				Film.Controller->TrySwingAtForTest(Weapon);
			}
			if (Struck > 7 * FramesASecond / 2)
			{
				Weapon->HandleDeath();
				Film.Since = INDEX_NONE;
			}
			return false;
		}
		double Least = TNumericLimits<double>::Max();
		for (const ACataclysmDungeonGameMode::FSiegeWeaponHere& One : Film.Mode->SiegeWeaponsNow())
		{
			const double Far = FVector::DistSquared2D(One.Where, Film.Player->GetActorLocation());
			if (ACataclysmDungeonGameMode::SiegeWeaponStands(One) && Far < Least)
			{
				Least = Far;
				Film.Weapon = One.Body;
			}
		}
		if (!Film.Weapon.IsValid())
		{
			return Fails(Film, TEXT("no weapon stands"));
		}
		WalkTo(Film, Film.Floor->CellOfWorld(PlaceBefore(Film, Film.Weapon->FootOnTheFloor(), 500.0)));
		return false;
	}

	/** Four weapons and twelve creatures round the player, without a brain, and a shot every second and a half. */
	bool TheCost(FFilm& Film)
	{
		static TArray<TWeakObjectPtr<ACataclysmSiegeWeaponCharacter>> Four;
		const FVector Here = Film.Player->GetActorLocation();
		if (Film.Frame == 0)
		{
			ShowInterface(Film, false);
			Four.Reset();
			for (int32 Number = 0; Number < 4; ++Number)
			{
				const double Angle = UE_DOUBLE_HALF_PI * (Number + 0.5);
				const FVector At = Here + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * 1100.0;
				Four.Add(ACataclysmSiegeWeaponCharacter::Raise(Film.World.Get(), static_cast<ECataclysmSiegeWeapon>(Number % 3), FVector(At.X, At.Y, Film.Floor->ExitWorld().Z)));
			}
			TArray<ACataclysmEnemyCharacter*> All;
			for (TActorIterator<ACataclysmEnemyCharacter> Enemy(Film.World.Get()); Enemy; ++Enemy)
			{
				if (!Enemy->IsA<ACataclysmSiegeWeaponCharacter>())
				{
					if (Enemy->GetController())
					{
						Enemy->DetachFromControllerPendingDestroy();
					}
					All.Add(*Enemy);
				}
			}
			All.Sort([&Here](const ACataclysmEnemyCharacter& A, const ACataclysmEnemyCharacter& B)
			{
				return FVector::DistSquared2D(A.GetActorLocation(), Here) < FVector::DistSquared2D(B.GetActorLocation(), Here);
			});
			for (int32 Each = 0; Each < FMath::Min(All.Num(), 12); ++Each)
			{
				const double Angle = Each * UE_DOUBLE_TWO_PI / 12.0;
				const FVector To = Film.Floor->NearestGroundTo(Here + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * (Each % 2 ? 380.0 : 560.0), 80.0f);
				All[Each]->SetActorLocation(FVector(To.X, To.Y, All[Each]->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
			}
			UE_LOG(LogCataclysm, Display, TEXT("SIEGE FILM: the cost with %d creatures"), FMath::Min(All.Num(), 12));
			FApp::SetUseFixedTimeStep(false);
			Set(TEXT("r.VSync"), TEXT("0"));
			Set(TEXT("t.MaxFPS"), TEXT("0"));
			GEngine->Exec(Film.World.Get(), TEXT("stat unit"));
			Film.Shots = 0;
			Film.Milliseconds = Film.GameThread = 0.0;
			Film.Counted = 0;
			Film.Began = FPlatformTime::Seconds();
		}
		if (FPlatformTime::Seconds() - Film.Began > 1.5 * Film.Shots)
		{
			if (ACataclysmSiegeWeaponCharacter* const Of = Four[Film.Shots % 4].Get())
			{
				ACataclysmSiegeShot::Begin(*Of, Here, 1.0f, FName(TEXT("Physical")));
			}
			++Film.Shots;
		}
		const FStatUnitData* const Times = GEngine->GameViewport ? GEngine->GameViewport->GetStatUnitData() : nullptr;
		if (Film.Frame >= CostFramesNotCounted && Times)
		{
			Film.Milliseconds += Times->RawGPUFrameTime[0];
			Film.GameThread += Times->RawGameThreadTime;
			++Film.Counted;
		}
		// ALL THREE KINDS' SHOTS are in it: eight of them at the least.
		if (Film.Frame < CostFrames || Film.Shots < 8)
		{
			return false;
		}
		UE_LOG(LogCataclysm, Display, TEXT("SIEGE COST: beside four weapons and twelve creatures, %d shots: %.3f ms on the graphics card, %.3f ms on the game thread, %d frames"), Film.Shots,
			   Film.Milliseconds / FMath::Max(Film.Counted, 1), Film.GameThread / FMath::Max(Film.Counted, 1), Film.Counted);
		return true;
	}

	/** One frame. Answers whether there is another. */
	bool StepOn(FFilm& Film)
	{
		UWorld* const World = Film.World.Get();
		Film.Controller = World ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
		Film.Player = Film.Controller ? Cast<ACataclysmPlayerCharacter>(Film.Controller->GetPawn()) : nullptr;
		Film.Mode = World ? ACataclysmDungeonGameMode::InWorld(World) : nullptr;
		Film.Floor = Film.Mode ? Film.Mode->CurrentFloor.Get() : nullptr;
		if (!Film.Player || !Film.Floor || !Film.bOpened || Film.Mode->SiegePartHere() == ECataclysmSiegePart::None)
		{
			if (!World || FPlatformTime::Seconds() - Film.Began > MostSecondsToOpen)
			{
				UE_LOG(LogCataclysm, Error, TEXT("SIEGE FILM: no floor of the siege with a player on it; start it on /Game/Maps/L_Dungeon"));
				return false;
			}
			if (Film.Player && Film.Mode && !Film.bOpened)
			{
				Film.bOpened = true;
				UE_LOG(LogCataclysm, Display, TEXT("SIEGE FILM: %s"), *FCataclysmOpenDungeon::OpenTheSiege(World, {TEXT("1"), TEXT("1"), Film.Seed, TEXT("yes")}));
			}
			return true;
		}
		UAbilitySystemComponent* const Abilities = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Film.Player);
		if (!Abilities)
		{
			return false;
		}
		if (Film.Step == 0 && Film.Frame == 0)
		{
			CataclysmVillageDungeonFilm::ArmThePlayer(*Film.Player);
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000000.0f);
		}
		// THE PLAYER LIVES THROUGH IT.
		Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
		if (Film.Steps[Film.Step](Film))
		{
			++Film.Step;
			Film.Frame = 0;
		}
		else
		{
			++Film.Frame;
		}
		return !Film.bFailed && Film.Steps.IsValidIndex(Film.Step);
	}

	void Begin(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (!World || Args.Num() != 2 || !Args[1].IsNumeric())
		{
			Ar.Log(TEXT("Cataclysm.SiegeFilm <folder> <seed>. Nothing was started."));
			return;
		}
		const TSharedRef<FFilm> Film = MakeShared<FFilm>();
		Film->World = World;
		Film->Folder = Args[0];
		Film->Seed = Args[1];
		Film->Began = FPlatformTime::Seconds();
		Film->Steps = {FromAbove(TEXT("army_above")), TheArmyFalls, GoTo(4, /*bFires=*/false), FromAbove(TEXT("weapons_above")), TheMap};
		for (int32 Kind = 0; Kind < static_cast<int32>(ECataclysmSiegeWeapon::Count); ++Kind)
		{
			Film->Steps.Add(InItsPit(static_cast<ECataclysmSiegeWeapon>(Kind)));
		}
		for (int32 Kind = 0; Kind < static_cast<int32>(ECataclysmSiegeWeapon::Count); ++Kind)
		{
			Film->Steps.Add(AShot(static_cast<ECataclysmSiegeWeapon>(Kind), /*bNear=*/true));
			Film->Steps.Add(AShot(static_cast<ECataclysmSiegeWeapon>(Kind), /*bNear=*/false));
		}
		for (int32 Kind = 0; Kind < static_cast<int32>(ECataclysmSiegeWeapon::Count); ++Kind)
		{
			Film->Steps.Add(ABurst(static_cast<ECataclysmSiegeWeapon>(Kind), /*bNear=*/false));
			Film->Steps.Add(ABurst(static_cast<ECataclysmSiegeWeapon>(Kind), /*bNear=*/true));
		}
		Film->Steps.Append({GoTo(4, /*bFires=*/true), TwoWeaponsFall, GoTo(4, /*bFires=*/false), TheCost});
		// EVERY FRAME IS A SIXTIETH, however long its picture takes to write.
		FApp::SetFixedDeltaTime(1.0 / FramesASecond);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Film](float)
		{
			if (StepOn(*Film))
			{
				return true;
			}
			UE_LOG(LogCataclysm, Display, TEXT("SIEGE FILM: ended after %d of %d parts"), Film->Step, Film->Steps.Num());
			FPlatformMisc::RequestExit(/*Force=*/false);
			return false;
		}));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmSiegeFilmCommand(
	TEXT("Cataclysm.SiegeFilm"),
	TEXT("DEVELOPMENT ONLY. Pictures and films of War's siege: an army's floor until its stairs open, each weapon's shot and how it bursts, a floor whose weapons fire, and what a "
		 "frame costs; and quit the game: Cataclysm.SiegeFilm <folder> <seed>. IT THROWS AWAY THE RUN IN PROGRESS."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar) { CataclysmSiegeFilm::Begin(Args, World, Ar); }));

#endif // !UE_BUILD_SHIPPING
