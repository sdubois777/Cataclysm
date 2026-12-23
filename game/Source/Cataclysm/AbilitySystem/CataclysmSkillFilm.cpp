// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemGlobals.h"
#include "Blueprint/UserWidget.h"
#include "Cataclysm.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Components/DecalComponent.h"
#include "UnrealClient.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#include <initializer_list>

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `-CataclysmSkillFilm=<folder>`: DEVELOPMENT ONLY. Plays the Demonic Dagger's five skills on a dungeon floor by pressing their
 * keys, saves a picture of every second frame, and quits. `tools/skill_film.py` starts it and joins the pictures into films.
 * Written 2026-12-22, because the owner judges these effects in movement.
 *
 * EACH SKILL FOUR TIMES: `before`, drawn and moved as every skill is; `after`, with its own effects and movements; `warned`, with
 * those over an enemy's warning on the ground; and `close`, as `after` with the camera as near as the wheel brings it.
 * `-CataclysmSkillFilmModes=after,close` films only those, and `-CataclysmSkillFilmTakes=walking` only that take. Everything is played once unseen first, so that its shaders are
 * compiled. The last take is no skill: the player strikes while walking sideways and backward.
 *
 * THE CLOCK GOES A SIXTIETH OF A SECOND A FRAME, however long a picture takes to save, so the films run at the game's speed.
 * `close` GOES A NINETIETH and saves every frame, so that its film runs at a third of it.
 *
 * THE GAME'S FLOOR IS STILL BLOCKS WITHOUT A LOOK, bright grey, 2026-12-22. `-CataclysmSkillFilmFloor=` and
 * `-CataclysmSkillFilmWalls=` name materials laid on it for the film alone.
 * The enemies stand still and do not die, and the interface is taken away. The rest is the game: its floor, its light, its
 * camera and its own use of each skill. It has no automated test: it is a camera, and its films are its check.
 */
namespace CataclysmSkillFilm
{
	constexpr int32 FramesPerSecond = 60;
	/** Two frames of the game for one of the film: 30 a second. */
	constexpr int32 FramesPerPicture = 2;
	/** Near: three times as many pictures of a second as the film shows in one. */
	constexpr int32 NearFramesPerSecond = 90;
	/** Between two takes, so that the last one's burning ground has gone and its skill is ready again. */
	constexpr float RestSeconds = 13.0f;
	constexpr float PressSeconds = 0.3f;
	constexpr float HeldSeconds = 0.1f;
	constexpr double MostSecondsToAFloor = 900.0;

	enum class EMode : uint8
	{
		Before,
		After,
		Warned,
		Close,
		Count
	};
	const TCHAR* const ModeNames[] = {TEXT("before"), TEXT("after"), TEXT("warned"), TEXT("close")};

	/** One thing the player does in a take. */
	struct FAct
	{
		float At = 0.0f;
		/** The key pressed, or `BasicAttack` for a swing at the nearest enemy, or `None` to walk to `Where`. */
		ECataclysmAbilitySlot Slot = ECataclysmAbilitySlot::None;
		/** Where the cursor points, or where the walk goes, in cm from the middle of the scene. */
		FVector2D Where = FVector2D::ZeroVector;
		/** How long a walk lasts. */
		float WalkSeconds = 0.0f;
	};

	/** Where an enemy stands, and which way it looks. */
	struct FStand
	{
		FVector2D At = FVector2D::ZeroVector;
		float Yaw = 0.0f;
	};

	struct FTake
	{
		const TCHAR* Name = nullptr;
		float Seconds = 0.0f;
		FVector2D PlayerAt = FVector2D::ZeroVector;
		/** The middle of the warning drawn in the third mode. */
		FVector2D WarningAt = FVector2D::ZeroVector;
		TArray<FStand> Enemies;
		TArray<FAct> Acts;
		/** EXPERIMENT, 2026-12-23: a painted pit this deep and this wide round the middle. 0 for none. */
		float PitDepthCm = 0.0f;
		float PitRadiusCm = 500.0f;
		/** When it begins to close. */
		float PitClosesAt = 1000.0f;
	};

	/** RIGHT IN THE PICTURE IS +Y. */
	TArray<FTake> Takes()
	{
		using ESlot = ECataclysmAbilitySlot;
		using FAt = FVector2D;
		TArray<FTake> All;
		const auto Add = [&All](FTake Take, std::initializer_list<FStand> Enemies, std::initializer_list<FAct> Acts)
		{
			Take.Enemies = Enemies;
			Take.Acts = Acts;
			All.Add(MoveTemp(Take));
		};
		Add({TEXT("emberpierce"), 2.4f, FAt(0.0, -80.0), FAt(0.0, 60.0)}, {FStand{FAt(0.0, 100.0), -90.0f}},
			{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}});
		// NOT ITS WHOLE REACH, so that the place it leaves and the place it comes out are both in the near picture.
		Add({TEXT("ashwalk"), 1.9f, FAt(0.0, -190.0), FAt(0.0, 190.0)},
			{FStand{FAt(150.0, -260.0), -90.0f}, FStand{FAt(-170.0, 230.0), -90.0f}, FStand{FAt(130.0, 330.0), -90.0f}},
			{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 190.0)}});
		Add({TEXT("echo"), 3.0f, FAt(0.0, -200.0), FAt(0.0, -200.0)},
			{FStand{FAt(170.0, -260.0), 0.0f}, FStand{FAt(-150.0, -130.0), 0.0f}},
			{FAct{PressSeconds, ESlot::Special, FAt(0.0, 0.0)},
			 FAct{PressSeconds + 0.3f, ESlot::None, FAt(0.0, 500.0), 0.9f},
			 FAct{1.8f, ESlot::Special, FAt(0.0, -200.0)}});
		Add({TEXT("everywhere_at_once"), 3.2f, FAt(0.0, 0.0), FAt(250.0, -350.0)},
			{FStand{FAt(250.0, -350.0), 0.0f}, FStand{FAt(-220.0, -250.0), 0.0f}, FStand{FAt(230.0, 300.0), 180.0f},
			 FStand{FAt(-200.0, 380.0), 180.0f}},
			{FAct{PressSeconds, ESlot::Ultimate, FAt(250.0, -350.0)}});
		// THE BLINK PUTS THE USER BEHIND THE ENEMY and leaves the movement skill recovering, which is what the strike gives back.
		// EMBERPIERCE AND NOT THE BASIC ATTACK, which tells no running buff of its blows and gives nothing back.
		Add({TEXT("slipstream"), 3.4f, FAt(0.0, -300.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 150.0), -90.0f}},
			{FAct{PressSeconds, ESlot::Support, FAt(0.0, 0.0)}, FAct{1.2f, ESlot::Movement, FAt(0.0, 290.0)},
			 FAct{1.8f, ESlot::Heavy, FAt(0.0, 150.0)}, FAct{2.6f, ESlot::None, FAt(0.0, -300.0), 0.9f}});
		// SIDEWAYS ALONG A ROW OF ENEMIES, BACK THE OTHER WAY, and then away from them, striking at the nearest all the time.
		Add({TEXT("walking"), 3.8f, FAt(-200.0, -60.0), FAt(0.0, 70.0)},
			{FStand{FAt(-200.0, 70.0), -90.0f}, FStand{FAt(0.0, 70.0), -90.0f}, FStand{FAt(200.0, 70.0), -90.0f},
			 FStand{FAt(400.0, 70.0), -90.0f}},
			{FAct{0.1f, ESlot::None, FAt(4000.0, -60.0), 1.2f}, FAct{1.3f, ESlot::None, FAt(-4000.0, -60.0), 1.2f},
			 FAct{2.5f, ESlot::None, FAt(-200.0, -4000.0), 1.2f},
			 FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack}, FAct{1.6f, ESlot::BasicAttack},
			 FAct{2.3f, ESlot::BasicAttack}, FAct{3.0f, ESlot::Heavy}});
		// EXPERIMENT, 2026-12-23: THE WARHAMMER'S PIT, painted only. Enemies in its middle, on its slope, at its edge and outside.
		const auto AddPit = [&All, &Add](const TCHAR* Name, float Seconds, float Depth, float Radius, float ClosesAt)
		{
			const float R = Radius;
			// THE PLAYER IN THE MIDDLE, as after the leap; later it walks out to the right.
			Add({Name, Seconds, FAt(-0.12 * R, 0.0), FAt(0.3 * R, 0.5 * R)},
				{FStand{FAt(0.3 * R, 0.1 * R), 180.0f}, FStand{FAt(-0.3 * R, 0.42 * R), 180.0f}, FStand{FAt(0.45 * R, -0.35 * R), 180.0f},
				 FStand{FAt(-0.45 * R, -0.5 * R), 180.0f}, FStand{FAt(0.1 * R, 0.95 * R), 180.0f}, FStand{FAt(0.2 * R, 1.45 * R), 180.0f}},
				{FAct{2.5f, ESlot::None, FAt(-0.12 * R, 4000.0), Name[0] == TEXT('c') ? 0.0f : 1.3f}});
			All.Last().PitDepthCm = Depth;
			All.Last().PitRadiusCm = Radius;
			All.Last().PitClosesAt = ClosesAt;
		};
		AddPit(TEXT("pit_40"), 2.4f, 40.0f, 500.0f, 1000.0f);
		AddPit(TEXT("pit_80"), 2.4f, 80.0f, 500.0f, 1000.0f);
		AddPit(TEXT("pit_whole"), 7.0f, 80.0f, 500.0f, 5.0f);
		AddPit(TEXT("pit_small"), 2.4f, 60.0f, 250.0f, 1000.0f);
		// NOT FILMED BUT TIMED: the same place without and with it, twice.
		AddPit(TEXT("cost_a_without"), 5.0f, 0.0f, 500.0f, 1000.0f);
		AddPit(TEXT("cost_b_with"), 5.0f, 80.0f, 500.0f, 1000.0f);
		AddPit(TEXT("cost_c_without"), 5.0f, 0.0f, 500.0f, 1000.0f);
		AddPit(TEXT("cost_d_with"), 5.0f, 80.0f, 500.0f, 1000.0f);
		return All;
	}

	struct FRun
	{
		FString Folder;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACataclysmPlayerCharacter> Player;
		TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Staged;
		TArray<FTake> Takes;
		FVector Middle = FVector::ZeroVector;
		double StartedAt = 0.0;
		bool bFilming = false;
		int32 Take = 0;
		int32 Mode = 0;
		int32 Frame = 0;
		int32 QuietFrames = 0;
		int32 Uses = 0;
		bool bReady = false;
		/** Which modes are filmed. */
		bool bWanted[static_cast<int32>(EMode::Count)] = {true, true, true, true};
		float ArmCm = 0.0f;
		TWeakObjectPtr<AActor> Pit;
		TWeakObjectPtr<UMaterialInstanceDynamic> PitLook;
		TArray<float> GpuMs;
		double PitGameMs = 0.0;
	};
	TUniquePtr<FRun> GRun;

	bool IsNear(const FRun& Run)
	{
		return static_cast<EMode>(Run.Mode) == EMode::Close;
	}
	int32 FramesASecond(const FRun& Run)
	{
		return IsNear(Run) ? NearFramesPerSecond : FramesPerSecond;
	}

	/** Lays the material this option names on these parts of the floor. */
	void Dress(const TCHAR* Option, std::initializer_list<UInstancedStaticMeshComponent*> Parts)
	{
		FString Path;
		if (!FParse::Value(FCommandLine::Get(), Option, Path))
		{
			return;
		}
		UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, *Path);
		if (!Look)
		{
			UE_LOG(LogCataclysm, Error, TEXT("SKILL FILM: there is no material %s"), *Path);
			return;
		}
		for (UInstancedStaticMeshComponent* Part : Parts)
		{
			if (Part)
			{
				Part->SetMaterial(0, Look);
			}
		}
	}

	void Quit(bool bDone, const FString& Why)
	{
		if (bDone)
		{
			UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: done. %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("SKILL FILM FAILED: %s"), *Why);
		}
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, bDone ? 0 : 1);
	}

	void Set(const TCHAR* Name, const TCHAR* Value)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(Value, ECVF_SetByConsole);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("SKILL FILM: there is no console variable %s"), Name);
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

	UCataclysmAbilitySystemComponent* AbilitiesOf(ACataclysmPlayerCharacter& Player)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Player));
	}

	FVector Spot(const FRun& Run, const FVector2D& Where, float HalfHeight)
	{
		return Run.Middle + FVector(Where, HalfHeight);
	}

	/** The middle of the ground with the most open floor for the scene, or the entrance. */
	FVector OpenGround(const ACataclysmDungeonFloor& Floor)
	{
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		FVector Best = Floor.EntranceWorld();
		int32 Most = -1;
		for (int32 Index = 0; Index < Plan.Width * Plan.Height; ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell))
			{
				continue;
			}
			const FVector Here = Floor.WorldOfCell(Cell);
			int32 Open = 0;
			for (int32 X = -500; X <= 500; X += 100)
			{
				for (int32 Y = -800; Y <= 800; Y += 100)
				{
					Open += Plan.IsFloor(Floor.CellOfWorld(Here + FVector(X, Y, 0.0))) ? 1 : 0;
				}
			}
			if (Open > Most)
			{
				Most = Open;
				Best = Here;
			}
		}
		UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: %d of 187 places round the middle are open floor"), Most);
		return Best;
	}

	/** No creature but those of the take, and no interface. */
	void ClearTheScene(const FRun& Run, UWorld* World)
	{
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
		{
			if (!Run.Staged.Contains(*Enemy))
			{
				Enemy->Destroy();
			}
		}
		for (TObjectIterator<UUserWidget> Widget; Widget; ++Widget)
		{
			if (Widget->GetWorld() == World && Widget->IsInViewport())
			{
				Widget->RemoveFromParent();
			}
		}
		// AND WHAT IS PAINTED RATHER THAN BUILT OF WIDGETS: the skill bar, the pools and the damage figures.
		APlayerController* Controller = World->GetFirstPlayerController();
		if (AHUD* Painted = Controller ? Controller->GetHUD() : nullptr)
		{
			Painted->bShowHUD = false;
		}
	}

	/** EXPERIMENT, 2026-12-23: the painted pit at this second of the take. It breaks open in a tenth of a second and closes in 1.4. */
	void DrawThePit(FRun& Run, const FTake& Take, float Seconds)
	{
		const float Age = Seconds - PressSeconds;
		if (Take.PitDepthCm <= 0.0f || Age < 0.0f)
		{
			return;
		}
		if (!Run.Pit.IsValid())
		{
			UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/Materials/M_FX_Pit.M_FX_Pit"));
			AActor* Made = Run.World->SpawnActor<AActor>();
			if (!Look || !Made)
			{
				Quit(false, TEXT("the pit's material is not there"));
				return;
			}
			UDecalComponent* Drawn = NewObject<UDecalComponent>(Made);
			Made->SetRootComponent(Drawn);
			Drawn->RegisterComponent();
			// A THIN BOX, so that it lies on the floor and hardly touches the feet that stand in it.
			Drawn->DecalSize = FVector(4.0, Take.PitRadiusCm * 1.25, Take.PitRadiusCm * 1.25);
			Drawn->SetWorldLocationAndRotation(Run.Middle, FRotator(-90.0f, 0.0f, 0.0f));
			UMaterialInstanceDynamic* Its = UMaterialInstanceDynamic::Create(Look, Made);
			Drawn->SetDecalMaterial(Its);
			Its->SetScalarParameterValue(TEXT("DepthCm"), Take.PitDepthCm);
			Its->SetScalarParameterValue(TEXT("RadiusCm"), Take.PitRadiusCm);
			Run.Pit = Made;
			Run.PitLook = Its;
			UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM PIT: %s, the floor at %.1f, the box %s"), Take.Name, Run.Middle.Z,
				   *Drawn->Bounds.GetBox().ToString());
		}
		if (UMaterialInstanceDynamic* Look = Run.PitLook.Get())
		{
			const float Closing = Seconds - Take.PitClosesAt;
			const float Closed = FMath::SmoothStep(0.25f, 1.05f, Closing);
			Look->SetScalarParameterValue(TEXT("Grow"), 1.7f * FMath::Clamp(Age / 0.12f, 0.0f, 1.0f));
			Look->SetScalarParameterValue(TEXT("Open"), FMath::Max(0.02f, FMath::SmoothStep(-0.05f, 0.16f, Age) * (1.0f - Closed)));
			// WHITE HOT AS IT BREAKS, then an ember's glow; the glow goes out before the slabs rise.
			Look->SetScalarParameterValue(TEXT("Hot"), (1.0f + 3.0f * FMath::Exp(-5.0f * Age)) * (1.0f - FMath::SmoothStep(0.0f, 0.5f, Closing)));
			Look->SetScalarParameterValue(TEXT("Fade"), 1.0f - FMath::SmoothStep(0.8f, 1.4f, Closing));
		}
	}

	/** Puts everybody in their places. */
	bool Stage(FRun& Run, const FTake& Take)
	{
		ACataclysmPlayerCharacter& Player = *Run.Player;
		FApp::SetFixedDeltaTime(1.0 / FramesASecond(Run));
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Old : Run.Staged)
		{
			if (Old.IsValid())
			{
				Old->Destroy();
			}
		}
		Run.Staged.Reset();
		if (AActor* Old = Run.Pit.Get())
		{
			Old->Destroy();
		}
		Run.Pit.Reset();
		const FVector Was = Player.GetActorLocation();
		Player.TeleportTo(Spot(Run, Take.PlayerAt, Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
						  FRotator(0.0f, 90.0f, 0.0f), /*bIsATest=*/false, /*bNoCheck=*/true);
		UCataclysmMovement::NoteRelocatedInstantly(&Player, Was);
		for (const FStand& One : Take.Enemies)
		{
			FActorSpawnParameters Parameters;
			Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			const float HalfHeight =
				GetDefault<ACataclysmImpCharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			ACataclysmEnemyCharacter* Enemy = Run.World->SpawnActor<ACataclysmImpCharacter>(
				ACataclysmImpCharacter::StaticClass(), Spot(Run, One.At, HalfHeight), FRotator(0.0f, One.Yaw, 0.0f),
				Parameters);
			if (!Enemy)
			{
				Quit(false, TEXT("an enemy could not be made"));
				return false;
			}
			// IT STANDS STILL, DOES NOT DIE AND EVADES NOTHING, so both films of a skill show the same scene.
			Enemy->DetachFromControllerPendingDestroy();
			Enemy->SetHealth(100000000.0f);
			if (UAbilitySystemComponent* Its = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Enemy))
			{
				Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			}
			Run.Staged.Add(Enemy);
		}
		if (UCataclysmAbilitySystemComponent* Abilities = AbilitiesOf(Player))
		{
			Abilities->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetManaAttribute(),
				Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxManaAttribute()));
			// THE ULTIMATE NEEDS FERVOUR, and without it nothing at all is drawn.
			const FCataclysmFervourSource FervourLogSource(Abilities, TEXT("the film of the skills"));
			Abilities->SetNumericAttributeBase(
				UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
				Abilities->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute()));
		}
		const TCHAR* const Own = static_cast<EMode>(Run.Mode) == EMode::Before ? TEXT("0") : TEXT("1");
		Set(TEXT("Cataclysm.SkillEffects"), Own);
		Set(TEXT("Cataclysm.SkillMovements"), Own);
		if (USpringArmComponent* Arm = Player.FindComponentByClass<USpringArmComponent>())
		{
			// BY THE GAME'S OWN ZOOM, as the wheel does it: a length written into the boom alone is drawn back at the next tick.
			// `close` is as near as the wheel goes.
			Run.ArmCm = Run.ArmCm > 0.0f ? Run.ArmCm : Player.GetTargetCameraDistance();
			Player.AddCameraZoom(static_cast<EMode>(Run.Mode) == EMode::Close ? 100.0f : -100.0f);
			if (static_cast<EMode>(Run.Mode) != EMode::Close)
			{
				Player.AddCameraZoom((Player.GetTargetCameraDistance() - Run.ArmCm) / 100.0f);
			}
			Arm->TargetArmLength = Player.GetTargetCameraDistance();
		}
		return true;
	}

	ACataclysmEnemyCharacter* NearestStaged(const FRun& Run, const FVector& From)
	{
		ACataclysmEnemyCharacter* Nearest = nullptr;
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& One : Run.Staged)
		{
			if (One.IsValid() && (!Nearest || FVector::DistSquared2D(One->GetActorLocation(), From)
										   < FVector::DistSquared2D(Nearest->GetActorLocation(), From)))
			{
				Nearest = One.Get();
			}
		}
		return Nearest;
	}

	void Do(FRun& Run, const FTake& Take, float Seconds)
	{
		ACataclysmPlayerCharacter& Player = *Run.Player;
		ACataclysmPlayerController* Controller = Cast<ACataclysmPlayerController>(Player.GetController());
		UCataclysmAbilitySystemComponent* Abilities = AbilitiesOf(Player);
		if (!Controller || !Abilities)
		{
			return;
		}
		const auto Now = [Seconds, Half = 0.5f / FramesASecond(Run)](float At) { return FMath::Abs(Seconds - At) <= Half; };
		for (const FAct& Act : Take.Acts)
		{
			const FVector Point = Spot(Run, Act.Where, 0.0f);
			if (Act.Slot == ECataclysmAbilitySlot::None)
			{
				if (Seconds >= Act.At && Seconds < Act.At + Act.WalkSeconds)
				{
					Player.AddMovementInput((Point - Player.GetActorLocation()).GetSafeNormal2D());
				}
				continue;
			}
			if (Now(Act.At))
			{
				ACataclysmEnemyCharacter* Enemy = NearestStaged(Run, Player.GetActorLocation());
				const bool bSwings = Act.Slot == ECataclysmAbilitySlot::BasicAttack;
				Controller->PointCursorForTest(
					bSwings || Act.Slot == ECataclysmAbilitySlot::Heavy ? Enemy : nullptr, Point);
				if (bSwings)
				{
					Run.Uses += Controller->TrySwingAtForTest(Enemy) ? 1 : 0;
				}
				else
				{
					Abilities->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Act.Slot));
				}
				UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM ACT: %s, %s, slot %d at %.2f s, the player at %s"), Take.Name,
					   ModeNames[Run.Mode], static_cast<int32>(Act.Slot), Seconds,
					   *(Player.GetActorLocation() - Run.Middle).ToCompactString());
			}
			else if (Now(Act.At + HeldSeconds) && Act.Slot != ECataclysmAbilitySlot::BasicAttack)
			{
				Abilities->AbilityInputTagReleased(CataclysmAbilitySlots::Tag(Act.Slot));
			}
		}
		if (static_cast<EMode>(Run.Mode) == EMode::Warned && Now(0.1f))
		{
			ACataclysmTelegraphMarker::ShowCircle(Run.Staged[0].Get(), Spot(Run, Take.WarningAt, 0.0f), 300.0f,
												  Take.Seconds - 0.2f);
		}
	}

	int32 FirstMode(const FRun& Run)
	{
		int32 First = 0;
		while (!Run.bWanted[First])
		{
			++First;
		}
		return First;
	}

	/** Goes on to the next mode, take or round. False when there is none. */
	bool Next(FRun& Run)
	{
		Run.Frame = 0;
		while (++Run.Mode < static_cast<int32>(EMode::Count))
		{
			if (Run.bWanted[Run.Mode])
			{
				return true;
			}
		}
		Run.Mode = FirstMode(Run);
		if (++Run.Take < Run.Takes.Num())
		{
			return true;
		}
		Run.Take = 0;
		const bool bWasFilming = Run.bFilming;
		Run.bFilming = true;
		return !bWasFilming;
	}

	bool Begin(FRun& Run, UWorld& World, ACataclysmDungeonGameMode& GameMode, ACataclysmPlayerCharacter& Player)
	{
		Run.World = &World;
		Run.Player = &Player;
		ACataclysmPlayerState* State = Player.GetPlayerState<ACataclysmPlayerState>();
		FString Refused;
		if (!State
			|| !State->ChooseAtCreation(UCataclysmWeaponSkills::LoadGeneratedTable(), UCataclysmItemModifiers::LoadBaseTable(),
										TEXT("Dagger"), TEXT("Demonic"), Refused)
			|| !Player.ApplyCreationChoice())
		{
			Quit(false, FString::Printf(TEXT("the Demonic dagger was refused: %s"), *Refused));
			return false;
		}
		// A SECOND DAGGER, to see the left hand strike.
		if (FParse::Param(FCommandLine::Get(), TEXT("CataclysmSkillFilmTwoDaggers")))
		{
			FCataclysmItem Second;
			Second.Base = FName(TEXT("Weapon_Dagger"));
			Second.DamageTypes = {FName(TEXT("Demonic"))};
			FCataclysmItem Off;
			FCataclysmItem AlsoOff;
			ECataclysmGearSlot Into;
			Player.GetEquipment()->Equip(Second, Off, AlsoOff, Into);
			Player.RefreshWeaponMeshes();
		}
		const TPair<ECataclysmAbilitySlot, const TCHAR*> Keys[] = {
			{ECataclysmAbilitySlot::Heavy, TEXT("Demonic_Dagger_Heavy")},
			{ECataclysmAbilitySlot::Special, TEXT("Demonic_Dagger_Special")},
			{ECataclysmAbilitySlot::Support, TEXT("Demonic_Dagger_Support")},
			{ECataclysmAbilitySlot::Ultimate, TEXT("Demonic_Dagger_Ultimate")},
			{ECataclysmAbilitySlot::Movement, TEXT("Demonic_Dagger_Movement")},
		};
		for (const TPair<ECataclysmAbilitySlot, const TCHAR*>& Key : Keys)
		{
			if (!State->AssignSkill(Key.Key, FName(Key.Value), Refused))
			{
				Quit(false, FString::Printf(TEXT("%s was refused: %s"), Key.Value, *Refused));
				return false;
			}
		}
		Run.Middle = OpenGround(*GameMode.CurrentFloor);
		ACataclysmDungeonFloor& Floor = *GameMode.CurrentFloor;
		Dress(TEXT("-CataclysmSkillFilmFloor="), {Floor.Ground, Floor.ChamberGround});
		Dress(TEXT("-CataclysmSkillFilmWalls="), {Floor.Walls, Floor.ChamberWalls});
		Run.Takes = Takes();
		FString Wanted;
		if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilmTakes="), Wanted, /*bShouldStopOnSeparator=*/false))
		{
			TArray<FString> Names;
			Wanted.ParseIntoArray(Names, TEXT(","));
			Run.Takes.RemoveAll([&Names](const FTake& Take) { return !Names.Contains(Take.Name); });
			if (Run.Takes.IsEmpty())
			{
				Quit(false, FString::Printf(TEXT("-CataclysmSkillFilmTakes=%s names no take"), *Wanted));
				return false;
			}
		}
		Run.bReady = true;
		return true;
	}

	bool Tick(float)
	{
		FRun& Run = *GRun;
		if (!Run.bReady)
		{
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				UWorld* World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
				ACataclysmDungeonGameMode* GameMode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
				const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
				ACataclysmPlayerCharacter* Player =
					Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
				if (GameMode && Player && World->HasBegunPlay() && GameMode->CurrentFloor && GameMode->CurrentFloor->IsBuilt())
				{
					return Begin(Run, *World, *GameMode, *Player);
				}
			}
			if (FPlatformTime::Seconds() - Run.StartedAt > MostSecondsToAFloor)
			{
				Quit(false, TEXT("no dungeon floor with a player on it appeared; start it on /Game/Maps/L_Dungeon"));
				return false;
			}
			return true;
		}
		UWorld* World = Run.World.Get();
		if (!World || !Run.Player.IsValid())
		{
			Quit(false, TEXT("the player or the floor is gone"));
			return false;
		}
		ClearTheScene(Run, World);

		// NOTHING IS FILMED WHILE A SHADER COMPILES: an effect whose shader is not ready is not drawn.
		if (Run.bFilming && Run.Take == 0 && Run.Mode == FirstMode(Run) && Run.Frame == 0)
		{
			Run.QuietFrames = ShadersLeft() ? 0 : Run.QuietFrames + 1;
			if (Run.QuietFrames < FramesPerSecond)
			{
				return true;
			}
		}

		const FTake& Take = Run.Takes[Run.Take];
		if (Run.Frame == 0 && !Stage(Run, Take))
		{
			return false;
		}
		// HALF A SECOND TO STAND in, before the take's own clock starts, for the camera and the bodies to come to rest.
		const int32 ASecond = FramesASecond(Run);
		const int32 Settling = ASecond / 2;
		const int32 Frame = Run.Frame - Settling;
		const int32 Last = FMath::RoundToInt(Take.Seconds * ASecond);
		if (Frame >= 0 && Frame < Last)
		{
			Do(Run, Take, static_cast<float>(Frame) / ASecond);
			const double Before = FPlatformTime::Seconds();
			DrawThePit(Run, Take, static_cast<float>(Frame) / ASecond);
			if (FCString::Strncmp(Take.Name, TEXT("cost"), 4) == 0)
			{
				// AFTER A SECOND, when it lies there and nothing changes but the time.
				if (Frame == 1 && !GEngine->GameViewport->IsStatEnabled(TEXT("Unit")))
				{
					GEngine->Exec(World, TEXT("stat unit"));
				}
				// EVERY PASS BY NAME, once the times are taken.
				if (Frame == Last - 30)
				{
					Set(TEXT("r.ProfileGPU.ShowUI"), TEXT("0"));
					GEngine->Exec(World, TEXT("ProfileGPU"));
				}
				const FStatUnitData* Times = GEngine->GameViewport->GetStatUnitData();
				if (Times && Frame > ASecond && Frame < Last - 40)
				{
					Run.PitGameMs += (FPlatformTime::Seconds() - Before) * 1000.0;
					Run.GpuMs.Add(Times->RawGPUFrameTime[0]);
				}
				if (Frame == Last - 1 && !Run.GpuMs.IsEmpty())
				{
					Run.GpuMs.Sort();
					UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM COST: %s, %s: median %.3f ms of the graphics card, %.4f ms of the game thread, %d frames"),
						   Take.Name, Run.bFilming ? TEXT("second") : TEXT("first"), Run.GpuMs[Run.GpuMs.Num() / 2],
						   Run.PitGameMs / Run.GpuMs.Num(), Run.GpuMs.Num());
					Run.GpuMs.Reset();
					Run.PitGameMs = 0.0;
				}
				++Run.Frame;
				return true;
			}
			// WHICH WAY THE BODY FACES AND WHICH WAY IT WALKS, in degrees from the top of the picture to the right.
			if (Run.bFilming && Frame % 6 == 0)
			{
				const ACataclysmPlayerCharacter& Filmed = *Run.Player;
				UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM BODY: %s, %s, %.2f s: faces %.0f, walks %.0f at %.0f cm/s"), Take.Name,
					   ModeNames[Run.Mode], static_cast<float>(Frame) / ASecond, Filmed.GetActorRotation().Yaw,
					   Filmed.GetVelocity().Rotation().Yaw, Filmed.GetVelocity().Size2D());
			}
			const int32 APicture = IsNear(Run) ? 1 : FramesPerPicture;
			if (Run.bFilming && Frame % APicture == 0)
			{
				FScreenshotRequest::RequestScreenshot(
					Run.Folder / ModeNames[Run.Mode] / Take.Name / FString::Printf(TEXT("%04d.png"), Frame / APicture),
					/*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
			}
		}
		++Run.Frame;
		if (Frame < Last + FMath::RoundToInt((Take.PitDepthCm > 0.0f ? 0.2f : RestSeconds) * ASecond))
		{
			return true;
		}
		if (Next(Run))
		{
			return true;
		}
		Quit(true, FString::Printf(TEXT("%d basic attacks landed"), Run.Uses));
		return false;
	}

	/** After the engine is up and before the first level loads, so the floor is built from these settings. */
	void Prepare()
	{
		GRun = MakeUnique<FRun>();
		GRun->StartedAt = FPlatformTime::Seconds();
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilm="), GRun->Folder);
		FString Modes;
		if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilmModes="), Modes, /*bShouldStopOnSeparator=*/false))
		{
			TArray<FString> Asked;
			Modes.ParseIntoArray(Asked, TEXT(","));
			bool bAny = false;
			for (int32 Mode = 0; Mode < static_cast<int32>(EMode::Count); ++Mode)
			{
				GRun->bWanted[Mode] = Asked.Contains(ModeNames[Mode]);
				bAny |= GRun->bWanted[Mode];
			}
			if (!bAny)
			{
				Quit(false, FString::Printf(TEXT("-CataclysmSkillFilmModes=%s names no mode"), *Modes));
				return;
			}
			GRun->Mode = FirstMode(*GRun);
		}
		// A FOLDER OF ITS OWN, because the game saves this run as play does, and those files must not join the player's.
		FString UserFolder;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			Quit(false, TEXT("it needs -UserDir= naming a folder of its own; tools/skill_film.py passes it"));
			return;
		}
		Set(TEXT("Cataclysm.DungeonSeed"), TEXT("547"));
		Set(TEXT("Cataclysm.DungeonFloor"), TEXT("1"));
		Set(TEXT("Cataclysm.DungeonLayout"), TEXT("0"));
		Set(TEXT("Cataclysm.PlayerLevel"), TEXT("100"));
		FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmSkillFilm"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			FString Folder;
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilm="), Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
