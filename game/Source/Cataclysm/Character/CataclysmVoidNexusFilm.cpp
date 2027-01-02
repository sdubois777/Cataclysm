// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Character/CataclysmVoidNexusFight.h"
#include "Character/CataclysmVoidNexusMoves.h"
#include "Components/SkeletalMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmNexusSeal.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "Player/CataclysmGameInstance.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `-CataclysmVoidNexusFilm=<folder> -CataclysmVoidNexusFilmOf=<which>`: DEVELOPMENT ONLY. Shows the Void Nexus in its own room from the
 * game's own camera, 12 m from the player. `tools/void_nexus_film.py` starts it and joins the pictures.
 *
 *   fight    the whole fight by its own brain, 90 seconds: a player who stands near and far by turns, walks round it so that it turns,
 *            and goes onto a lit seal when Devour is warned. Its health falls by the clock: under 60% after the first Devour, under 25%
 *            after the second, and it dies at 82 seconds, before a third.
 *   moves    every movement of `FCataclysmVoidNexusMoves` once by its name, or with `-CataclysmVoidNexusFilmOnly=<name>` that one alone: it
 *            stands in the middle of its room's open floor, its brain stopped, no fight running and nothing else alive. A turning
 *            movement turns the body as far as one round of it is made for, so a hand that slides on the floor is seen.
 *   stills   as it stands: from the game's camera, and from the eight places the approved model was drawn from in Blender
 *            (`tools/models/void_nexus/nexus_beside.py`), three of them behind it and three 6 m away: its teeth, its great eye and the
 *            face in its arm.
 *   camera   the same fourteen seconds twice, first with the camera on the player and then looking toward the boss: ten of walking, then
 *            a leap from 9 m to 3 m in front of it and a leap across it
 *            (`ACataclysmPlayerCharacter::BeginLookingToward`), to be laid side by side: it stands in the middle of its room with no
 *            fight running, smashes after one second and shoots after six and a half; the player stands 11 m in front of it, walks up
 *            to 4.5 m after three seconds and goes round it from the sixth.
 *   cost     no picture: what a frame costs while it fights, drawn and moving, and hidden and still.
 *
 * IT WAITS FOR THE PLAYER'S FIRST ACTION like every boss of a Cataclysm, so its fight's clock begins with the film and not while its
 * shaders are made. It has no automated test: it is a camera, and its films are its check.
 */
namespace CataclysmVoidNexusFilm
{
	using FBoss = ACataclysmVoidNexusCharacter;
	using FMoves = FCataclysmVoidNexusMoves;
	using FFight = FCataclysmVoidNexusFight;
	using Vital = UCataclysmVitalAttributeSet;

	constexpr int32 FramesPerSecond = 60;
	constexpr int32 FramesAPicture = 2;
	constexpr int32 SettleFrames = 180;
	constexpr int32 QuietFrames = 30;
	constexpr double MostSecondsForShaders = 600.0;
	constexpr double MostSecondsToAFloor = 900.0;
	constexpr int32 Seed = 547;
	constexpr float Health = 1000000.0f;
	constexpr float AfterSeconds = 0.5f;
	constexpr int32 StillFrames = 90;
	constexpr int32 CostTurns = 8;
	constexpr int32 CostFrames = 300;
	constexpr int32 CostFramesLeftOut = 120;
	/** The fight's film: when it dies, and how long the film is. Its death takes four seconds, and the tear it leaves is seen after it. */
	constexpr float DiesAtSeconds = 82.0f;
	constexpr float FightSeconds = 90.0f;
	/** The camera's film: how long each of its two halves is, and from when the player leaps in it. */
	constexpr float CameraSeconds = 14.0f;
	constexpr float CameraLeapsFromSeconds = 10.0f;

	struct FStill
	{
		const TCHAR* Name;
		/** From where and at what, in the body's own centimetres as Blender has them (its front is minus Y), and how wide in degrees; the game's camera when that is nought. */
		FVector From;
		FVector At;
		float Degrees;
	};

	struct FFilm
	{
		FString Folder;
		FString Of;
		/** The one movement `moves` films, or empty for all of them. */
		FString Only;
		double StartedAt = 0.0;
		int32 Scene = -1;
		int32 Frame = 0;
		int32 Quiet = 0;
		int32 Waited = 0;
		int32 Pictures = 0;
		bool bEntered = false;
		bool bDead = false;
		bool bWindsUp = false;
		int32 Devour = 0;
		int32 Phase = 1;
		TWeakObjectPtr<FBoss> Boss;
		TWeakObjectPtr<ACameraActor> Eye;
		FVector Home = FVector::ZeroVector;
		FVector Front = FVector::ForwardVector;
		double Ms[2][2] = {{0.0, 0.0}, {0.0, 0.0}};
		int32 Counted[2] = {0, 0};
	};
	FFilm Film;

	const TArray<FStill>& Stills()
	{
		static const TArray<FStill> All = {
			{TEXT("12m"), FVector::ZeroVector, FVector::ZeroVector, 0.0f},
			{TEXT("near"), {-420.0, -1180.0, 620.0}, {0.0, -60.0, 290.0}, 56.0f},
			{TEXT("back"), {620.0, 1000.0, 700.0}, {0.0, 0.0, 270.0}, 52.0f},
			{TEXT("back_left"), {-620.0, 1000.0, 700.0}, {0.0, 0.0, 270.0}, 52.0f},
			{TEXT("behind"), {0.0, 1250.0, 520.0}, {0.0, 0.0, 300.0}, 52.0f},
			{TEXT("mouth"), {0.0, -760.0, 470.0}, {0.0, -140.0, 250.0}, 62.0f},
			{TEXT("teeth6"), {150.0, -660.0, 520.0}, {0.0, -150.0, 250.0}, 34.0f},
			{TEXT("eye6"), {30.0, -560.0, 720.0}, {95.0, -40.0, 440.0}, 22.0f},
			{TEXT("face6"), {-210.0, -555.0, 655.0}, {-304.0, -44.0, 369.0}, 18.0f},
		};
		return All;
	}

	void Say(const FString& What)
	{
		UE_LOG(LogCataclysm, Display, TEXT("VOID NEXUS FILM: %s"), *What);
	}

	bool Quit(bool bDone, const FString& Why)
	{
		if (bDone)
		{
			UE_LOG(LogCataclysm, Display, TEXT("VOID NEXUS FILM: done. %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("VOID NEXUS FILM FAILED: %s"), *Why);
		}
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, bDone ? 0 : 1);
		return false;
	}

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	/** Walks into the Void's arena: its round room with the five seals. */
	bool Enter(UWorld& World, ACataclysmDungeonGameMode& Mode)
	{
		UCataclysmGameInstance* const Instance = Cast<UCataclysmGameInstance>(World.GetGameInstance());
		UCataclysmEmpireRun* const Run = Instance ? Instance->BeginEmpireRunFacing(Seed, {ECataclysmType::Void}, /*DifficultyTier=*/1) : nullptr;
		FCataclysmDungeon* const Dungeon = Run ? Run->Dungeons.FindByPredicate([](const FCataclysmDungeon& One)
		{
			return One.SubType != ECataclysmDungeonSubType::CowLevel;
		}) : nullptr;
		if (!Dungeon)
		{
			return false;
		}
		Dungeon->Floors = 40;
		Dungeon->Type = ECataclysmDungeonType::Cataclysm;
		Dungeon->Cataclysm = ECataclysmType::Void;
		Dungeon->SubType = ECataclysmDungeonSubType::Elite;
		Dungeon->CitiesFallenBefore = 0;
		Dungeon->Arenas = {ECataclysmType::Void};
		Dungeon->Modifiers.Reset();
		Dungeon->ModifierScore = 0.0f;
		return Mode.EnterEmpireDungeon(Dungeon->DungeonId);
	}

	bool FindTheBoss(const ACataclysmDungeonGameMode& Mode)
	{
		for (const TObjectPtr<ACataclysmEnemyCharacter>& One : Mode.FloorEnemies)
		{
			if (FBoss* const Boss = Cast<FBoss>(One.Get()); Boss && !Film.Boss.IsValid())
			{
				Film.Boss = Boss;
				Film.Home = Boss->GetActorLocation();
				Film.Front = Boss->GetActorForwardVector().GetSafeNormal2D();
			}
		}
		return Film.Boss.IsValid();
	}

	void Hold(ACataclysmCharacterBase& One, float Most, float Share = 1.0f)
	{
		if (UAbilitySystemComponent* const Its = One.GetAbilitySystemComponent())
		{
			Its->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), Most);
			Its->SetNumericAttributeBase(Vital::GetHealthAttribute(), Most * Share);
		}
	}

	void Put(ACharacter& One, const FVector& Where, const FVector& Facing)
	{
		One.TeleportTo(FVector(Where.X, Where.Y, One.GetActorLocation().Z), FRotator(0.0, Facing.Rotation().Yaw, 0.0), /*bIsATest=*/false, /*bNoCheck=*/true);
		One.GetCharacterMovement()->StopMovementImmediately();
	}

	/** Its brain thinks no more and its body's own step chooses no movement: what is played on its mesh stays. */
	void StopItsBrain(UWorld& World, FBoss& Boss)
	{
		if (AController* const Brain = Boss.GetController())
		{
			World.GetTimerManager().ClearAllTimersForObject(Brain);
			Brain->StopMovement();
		}
		World.GetTimerManager().ClearAllTimersForObject(&Boss);
		Boss.SetActorTickEnabled(false);
	}

	bool GoesRound(const FMoves::FMove& Move)
	{
		return &Move == &FMoves::Idle || &Move == &FMoves::TurnLeft || &Move == &FMoves::TurnRight;
	}

	bool Play(FBoss& Boss, const FMoves::FMove& Move)
	{
		UAnimSequence* const Clip = LoadObject<UAnimSequence>(nullptr, *FMoves::ClipPath(Move));
		if (!Clip)
		{
			return false;
		}
		UCataclysmCreatureAnimInstance::StopOneShots(Boss.GetMesh(), 0.0f);
		UCataclysmCreatureAnimInstance::StopJolt(Boss.GetMesh());
		return UCataclysmCreatureAnimInstance::PlayLoop(Boss.GetMesh(), Clip, GoesRound(Move));
	}

	void Picture(const FString& Name)
	{
		FScreenshotRequest::RequestScreenshot(Film.Folder / Name, /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
		++Film.Pictures;
	}

	/** A place in the body's own centimetres as Blender has them, in the world: its front is minus Y there and its left is plus X. */
	FVector OfTheBody(const FBoss& Boss, const FVector& InBlender)
	{
		const FVector Feet = ACataclysmEnemyController::FloorUnder(&Boss, Boss.GetActorLocation());
		return Feet - Boss.GetActorForwardVector() * InBlender.Y - Boss.GetActorRightVector() * InBlender.X + FVector(0.0, 0.0, InBlender.Z);
	}

	/** How much of its health is left at a time of the fight's film: it falls between the Devours and steps under each roar's share after one. */
	float ShareAt(float Now)
	{
		static const FVector2D Keys[] = {{0.0, 1.0}, {22.0, 0.62}, {34.0, 0.62}, {34.1, 0.59}, {52.0, 0.27}, {64.0, 0.27}, {64.1, 0.24}, {80.0, 0.02}, {1000.0, 0.02}};
		for (int32 Index = 1; Index < UE_ARRAY_COUNT(Keys); ++Index)
		{
			if (Now <= Keys[Index].X)
			{
				return FMath::Lerp(Keys[Index - 1].Y, Keys[Index].Y, (Now - Keys[Index - 1].X) / (Keys[Index].X - Keys[Index - 1].X));
			}
		}
		return 0.02f;
	}

	/** One frame of the whole fight. */
	bool StepTheFight(ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, FBoss& Boss)
	{
		const float Now = static_cast<float>(Film.Frame) / FramesPerSecond;
		const int32 Picture = Film.Frame / FramesAPicture;
		if (Film.Frame == 0)
		{
			Player.BeginAFightsCamera(&Boss, Boss.FightCameraDistanceCm(), /*bAtOnce=*/true);
			Mode.WakeTheCataclysmBoss(TEXT("the Nexus's film began"));
			Say(TEXT("SCENE fight"));
		}
		if (!Film.bDead)
		{
			Hold(Boss, Health, ShareAt(Now));
			if (Now >= DiesAtSeconds)
			{
				Film.bDead = true;
				Hold(Boss, Health, 0.0f);
				Boss.HandleDeath();
				Say(FString::Printf(TEXT("MOMENT it dies %d"), Picture));
			}
		}
		if (!Film.bDead)
		{
			const FVector Away = (Player.GetActorLocation() - Boss.GetActorLocation()).GetSafeNormal2D();
			const FVector Round = FVector::CrossProduct(FVector::UpVector, Away);
			const double Apart = FVector::Dist2D(Player.GetActorLocation(), Boss.GetActorLocation());
			const FFight::EDevour Devour = Boss.DevourNow();
			if (static_cast<int32>(Devour) != Film.Devour)
			{
				Film.Devour = static_cast<int32>(Devour);
				Say(FString::Printf(TEXT("MOMENT Devour %d, %d seals lit, %d"), Film.Devour, Boss.LitSeals().Num(), Picture));
			}
			if (Boss.CurrentPhase() != Film.Phase)
			{
				Film.Phase = Boss.CurrentPhase();
				Say(FString::Printf(TEXT("MOMENT phase %d, it has grown %d things, %d"), Film.Phase, Boss.LooksHeld().Grown.Num(), Picture));
			}
			if (Devour == FFight::EDevour::Flash || Devour == FFight::EDevour::Drag)
			{
				// ONTO THE NEAREST LIT SEAL, and held there against the drag.
				if (const ACataclysmNexusSeal* const Seal = ACataclysmNexusSeal::Nearest(Boss.LitSeals(), Player.GetActorLocation()))
				{
					const FVector To = Seal->GetActorLocation() - Player.GetActorLocation();
					if (To.Size2D() > 90.0)
					{
						Player.AddMovementInput(To.GetSafeNormal2D());
					}
				}
			}
			else
			{
				// NEAR FOR SIX SECONDS OF FOURTEEN, so that it smashes, and far for the rest, so that it shoots; round it for three, so that it turns.
				const float In = FMath::Fmod(Now, 14.0f);
				const bool bNear = In < 6.0f;
				FVector Way = FVector::ZeroVector;
				if (bNear ? Apart > 480.0 : Apart < 1050.0)
				{
					Way += bNear ? -Away : Away;
				}
				if ((In > 3.0f && In < 6.0f) || Apart > 1250.0)
				{
					Way += Round;
				}
				if (!Way.IsNearlyZero())
				{
					Player.AddMovementInput(Way.GetSafeNormal2D());
				}
			}
			// WHERE A BLOW LANDED, for the sheets.
			const ACataclysmEnemyController* const Brain = Cast<ACataclysmEnemyController>(Boss.GetController());
			const bool bWindsUp = Brain && Brain->WindingUpAbility != INDEX_NONE;
			if (Film.bWindsUp && !bWindsUp)
			{
				Say(FString::Printf(TEXT("BLOW fight %d"), Picture));
			}
			Film.bWindsUp = bWindsUp;
		}
		if (Film.Frame % FramesAPicture == 0)
		{
			CataclysmVoidNexusFilm::Picture(FString::Printf(TEXT("fight/%04d.png"), Picture));
		}
		if (++Film.Frame >= FMath::RoundToInt(FightSeconds * FramesPerSecond))
		{
			return Quit(true, FString::Printf(TEXT("the fight, %d pictures; %d Devours landed, %d Smashes."), Film.Pictures, Boss.DevoursLanded, Boss.SmashesLanded));
		}
		return true;
	}

	/** One frame of the fourteen seconds that are filmed twice: scene 0 with the camera on the player, scene 1 looking toward the boss. */
	bool StepTheCamerasLook(ACataclysmPlayerCharacter& Player, FBoss& Boss)
	{
		static const TCHAR* const Names[] = {TEXT("camera_without"), TEXT("camera_with")};
		if (Film.Scene >= UE_ARRAY_COUNT(Names))
		{
			return Quit(true, FString::Printf(TEXT("the camera twice, %d pictures."), Film.Pictures));
		}
		const bool bLooksTowardIt = Film.Scene == 1;
		const float Now = static_cast<float>(Film.Frame) / FramesPerSecond;
		const int32 Picture = Film.Frame / FramesAPicture;
		Put(Boss, Film.Home, Film.Front);
		if (Film.Frame == 0)
		{
			Put(Player, Film.Home + Film.Front * 1100.0, -Film.Front);
			Player.BeginAFightsCamera(&Boss, Boss.FightCameraDistanceCm(), /*bAtOnce=*/true);
			// ITS OWN TICK STANDS STILL IN THIS FILM, so the film asks for the look as its fight does (`DrawTheCameraToIt`).
			if (bLooksTowardIt)
			{
				Player.BeginLookingToward(&Boss, FBoss::CameraLooksTowardItCm, FBoss::CameraLooksTowardItShare);
			}
			else
			{
				Player.EndLookingToward(&Boss);
			}
			Say(FString::Printf(TEXT("SCENE %s %.0f s"), Names[Film.Scene], CameraSeconds));
		}
		// WHAT IT DOES, by the clock: the same in both.
		struct FDoes
		{
			float AtSeconds;
			const FMoves::FMove* Move;
		};
		static const FDoes Does[] = {
			{0.0f, &FMoves::Idle}, {1.0f, &FMoves::Smash}, {1.0f + FMoves::Smash.Seconds, &FMoves::Idle},
			{6.5f, &FMoves::Shot}, {6.5f + FMoves::Shot.Seconds, &FMoves::Idle}};
		for (const FDoes& One : Does)
		{
			if (Film.Frame == FMath::RoundToInt(One.AtSeconds * FramesPerSecond) && !Play(Boss, *One.Move))
			{
				return Quit(false, FString::Printf(TEXT("the movement %s is not in the game's files"), One.Move->Name));
			}
		}
		// WHAT THE PLAYER DOES: stands, walks up to 4.5 m, and goes round it there.
		const FVector Away = (Player.GetActorLocation() - Boss.GetActorLocation()).GetSafeNormal2D();
		const double Apart = FVector::Dist2D(Player.GetActorLocation(), Boss.GetActorLocation());
		FVector Way = FVector::ZeroVector;
		if (Now >= 3.0f && Apart > 450.0)
		{
			Way -= Away;
		}
		if (Now >= 6.0f)
		{
			Way += FVector::CrossProduct(FVector::UpVector, Away);
		}
		if (Now < CameraLeapsFromSeconds && !Way.IsNearlyZero())
		{
			Player.AddMovementInput(Way.GetSafeNormal2D());
		}
		// AND THEN TWO LEAPS, AS A SKILL MAKES THEM (the character at the landing place at once, body and camera gliding after it): from 9 m
		// to 3 m in front of it, and from there across it to 4 m behind it. The body flies round it in a bow; the camera goes straight.
		struct FLeap
		{
			float AtSeconds;
			double ToCm;
			float Seconds;
			double BowCm;
		};
		static const FLeap Leaps[] = {{CameraLeapsFromSeconds + 0.5f, 300.0, 0.5f, 0.0}, {CameraLeapsFromSeconds + 2.0f, -400.0, 0.6f, 450.0}};
		if (Film.Frame == FMath::RoundToInt(CameraLeapsFromSeconds * FramesPerSecond))
		{
			Put(Player, Film.Home + Film.Front * 900.0, -Film.Front);
		}
		for (const FLeap& One : Leaps)
		{
			if (Film.Frame == FMath::RoundToInt(One.AtSeconds * FramesPerSecond))
			{
				const FVector From = Player.GetActorLocation();
				Put(Player, Film.Home + Film.Front * One.ToCm, One.ToCm > 0.0 ? -Film.Front : Film.Front);
				Player.FlyTheBodyHereFrom(From, One.Seconds, /*HighestCm=*/150.0f, FVector::CrossProduct(FVector::UpVector, Film.Front) * One.BowCm);
				Say(FString::Printf(TEXT("LEAP %s at %.1f s: %.0f cm in %.1f s"), Names[Film.Scene], Now,
									FVector::Dist2D(From, Player.GetActorLocation()), One.Seconds));
			}
		}
		// WHERE IT LOOKS, once a second, and ten times a second while the player is in the air. FROM WHERE THE PLAYER IS SEEN, as the rule is.
		if (Film.Frame % (Player.IsTheBodyFlying() ? FramesPerSecond / 10 : FramesPerSecond) == 0)
		{
			Say(FString::Printf(TEXT("LOOKS %s at %.1f s: %.0f cm beside the player, who is seen %.0f cm from it"), Names[Film.Scene], Now,
								Player.CameraLooksBeside().Size(), FVector::Dist2D(Player.IsSeenAt(), Boss.GetActorLocation())));
		}
		if (Film.Frame % FramesAPicture == 0)
		{
			CataclysmVoidNexusFilm::Picture(FString(Names[Film.Scene]) / FString::Printf(TEXT("%04d.png"), Picture));
		}
		if (++Film.Frame >= FMath::RoundToInt(CameraSeconds * FramesPerSecond))
		{
			Film.Frame = 0;
			++Film.Scene;
		}
		return true;
	}

	/** One frame of a movement by its name. */
	bool StepAMovement(ACataclysmPlayerCharacter& Player, FBoss& Boss)
	{
		const TArray<const FMoves::FMove*> All = FMoves::All().FilterByPredicate([](const FMoves::FMove* One)
		{
			return Film.Only.IsEmpty() || Film.Only == One->Name;
		});
		if (All.IsEmpty())
		{
			return Quit(false, FString::Printf(TEXT("-CataclysmVoidNexusFilmOnly=%s is no movement of the table"), *Film.Only));
		}
		if (Film.Scene >= All.Num())
		{
			return Quit(true, FString::Printf(TEXT("%d movements, %d pictures."), All.Num(), Film.Pictures));
		}
		const FMoves::FMove& Move = *All[Film.Scene];
		// EACH ONCE: one that goes round for one round, the others with half a second after their end.
		const bool bRound = GoesRound(Move);
		const float Seconds = bRound ? Move.Seconds : Move.Seconds + AfterSeconds;
		const float Now = static_cast<float>(Film.Frame) / FramesPerSecond;
		const int32 Picture = Film.Frame / FramesAPicture;
		// A TURNING MOVEMENT TURNS IT as far as one round of the clip is made for, to the left for the one and to the right for the other.
		const float Side = &Move == &FMoves::TurnLeft ? -1.0f : &Move == &FMoves::TurnRight ? 1.0f : 0.0f;
		const FVector Facing = Film.Front.RotateAngleAxis(Side * FMoves::TurnRoundDegrees * Now / Move.Seconds, FVector::UpVector);
		Put(Boss, Film.Home, Facing);
		if (Film.Frame == 0)
		{
			Put(Player, Film.Home + Film.Front * 520.0 + FVector::CrossProduct(FVector::UpVector, Film.Front) * 60.0, -Film.Front);
			Player.BeginAFightsCamera(&Boss, Boss.FightCameraDistanceCm(), /*bAtOnce=*/true);
			if (!Play(Boss, Move))
			{
				return Quit(false, FString::Printf(TEXT("the movement %s is not in the game's files"), Move.Name));
			}
			Say(FString::Printf(TEXT("SCENE %s %.2f s, %s"), Move.Name, Seconds, bRound ? TEXT("goes round") : TEXT("once")));
		}
		if (Move.BlowSeconds > 0.0f && Film.Frame == FMath::RoundToInt(Move.BlowSeconds * FramesPerSecond))
		{
			Say(FString::Printf(TEXT("BLOW %s %d"), Move.Name, Picture));
		}
		if (Film.Frame % FramesAPicture == 0)
		{
			CataclysmVoidNexusFilm::Picture(FString(Move.Name) / FString::Printf(TEXT("%04d.png"), Picture));
		}
		if (++Film.Frame >= FMath::RoundToInt(Seconds * FramesPerSecond))
		{
			Film.Frame = 0;
			++Film.Scene;
		}
		return true;
	}

	/** One frame of a still. */
	bool StepAStill(UWorld& World, APlayerController& Controller, ACataclysmPlayerCharacter& Player, FBoss& Boss)
	{
		if (Film.Scene >= Stills().Num())
		{
			return Quit(true, FString::Printf(TEXT("%d stills."), Film.Pictures));
		}
		const FStill& Still = Stills()[Film.Scene];
		if (Film.Frame == 0)
		{
			Put(Boss, Film.Home, Film.Front);
			// WHERE THE FIGURE STANDS IN BLENDER'S PICTURES: 5.2 m before it, a little to its left.
			Put(Player, OfTheBody(Boss, FVector(60.0, -520.0, 0.0)), -Film.Front);
			Player.BeginAFightsCamera(&Boss, Boss.FightCameraDistanceCm(), /*bAtOnce=*/true);
			if (Film.Scene == 0 && !Play(Boss, FMoves::Idle))
			{
				return Quit(false, TEXT("the movement Idle is not in the game's files"));
			}
			if (Still.Degrees > 0.0f)
			{
				if (!Film.Eye.IsValid())
				{
					Film.Eye = World.SpawnActor<ACameraActor>();
					if (!Film.Eye.IsValid())
					{
						return Quit(false, TEXT("no camera could be made"));
					}
					Film.Eye->GetCameraComponent()->SetConstraintAspectRatio(false);
				}
				const FVector From = OfTheBody(Boss, Still.From);
				Film.Eye->SetActorLocationAndRotation(From, (OfTheBody(Boss, Still.At) - From).Rotation());
				Film.Eye->GetCameraComponent()->SetFieldOfView(Still.Degrees);
				Controller.SetViewTarget(Film.Eye.Get());
			}
			else
			{
				Controller.SetViewTarget(&Player);
			}
		}
		if (++Film.Frame >= StillFrames)
		{
			Picture(FString::Printf(TEXT("stills/%s.png"), Still.Name));
			Say(FString::Printf(TEXT("STILL %s"), Still.Name));
			Film.Frame = 0;
			++Film.Scene;
		}
		return true;
	}

	/** One frame of the cost: turns of `CostFrames`, the boss drawn and moving in the even ones and neither in the odd ones. It fights throughout. */
	bool StepTheCost(UWorld& World, ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, FBoss& Boss)
	{
		const int32 Turn = Film.Frame / CostFrames;
		const int32 Without = Turn % 2;
		const auto ShowUnit = [&World](bool bShown)
		{
			if (GEngine->GameViewport && GEngine->GameViewport->IsStatEnabled(TEXT("Unit")) != bShown)
			{
				GEngine->Exec(&World, TEXT("stat unit"));
			}
		};
		if (Turn >= CostTurns)
		{
			ShowUnit(false);
			double Each[2][2];
			for (int32 On = 0; On < 2; ++On)
			{
				for (int32 What = 0; What < 2; ++What)
				{
					Each[On][What] = Film.Ms[On][What] / FMath::Max(1, Film.Counted[On]);
				}
			}
			const USkeletalMesh* const Body = Boss.GetMesh()->GetSkeletalMeshAsset();
			Say(FString::Printf(TEXT("COST in its room while it fights, at %d triangles near: with the boss graphics %.2f ms, game thread %.2f ms; without it %.2f ms, %.2f ms; "
									 "the boss costs %.2f ms of graphics and %.2f ms of the game thread, over %d and %d frames"),
								Body ? static_cast<int32>(Body->GetResourceForRendering()->LODRenderData[0].GetTotalFaces()) : 0, Each[0][0], Each[0][1], Each[1][0], Each[1][1],
								Each[0][0] - Each[1][0], Each[0][1] - Each[1][1], Film.Counted[0], Film.Counted[1]));
			return Quit(true, TEXT("the cost is measured."));
		}
		ShowUnit(true);
		Hold(Boss, Health);
		if (Film.Frame == 0)
		{
			Put(Player, Film.Home + Film.Front * 500.0, -Film.Front);
			Player.BeginAFightsCamera(&Boss, Boss.FightCameraDistanceCm(), /*bAtOnce=*/true);
			Mode.WakeTheCataclysmBoss(TEXT("the Nexus's cost is measured"));
			Say(FString::Printf(TEXT("it %s its own body."), Boss.WearsItsOwnBody() ? TEXT("wears") : TEXT("DOES NOT WEAR")));
		}
		if (Film.Frame % CostFrames == 0)
		{
			Boss.SetActorHiddenInGame(Without == 1);
			Boss.GetMesh()->SetComponentTickEnabled(Without == 0);
		}
		else if (Film.Frame % CostFrames >= CostFramesLeftOut)
		{
			// THE FIGURES OF `stat unit`, which the engine keeps only while that is shown.
			if (const FStatUnitData* const Times = GEngine->GameViewport ? GEngine->GameViewport->GetStatUnitData() : nullptr)
			{
				Film.Ms[Without][0] += Times->RawGPUFrameTime[0];
				Film.Ms[Without][1] += Times->RawGameThreadTime;
				++Film.Counted[Without];
			}
		}
		++Film.Frame;
		return true;
	}

	bool Tick(float)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* const World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
			ACataclysmDungeonGameMode* const Mode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
			APlayerController* const Controller = World ? World->GetFirstPlayerController() : nullptr;
			ACataclysmPlayerCharacter* const Player = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Player || !World->HasBegunPlay() || !Mode->CurrentFloor || !Mode->CurrentFloor->IsBuilt())
			{
				continue;
			}
			if (!Film.bEntered)
			{
				Film.bEntered = true;
				return Enter(*World, *Mode) || Quit(false, TEXT("the Void's arena could not be entered"));
			}
			if (Film.Home.IsZero() && !FindTheBoss(*Mode))
			{
				return ++Film.Waited < SettleFrames || Quit(false, TEXT("the Void Nexus did not come"));
			}
			Hold(*Player, 10.0f * Health);
			for (TObjectIterator<UUserWidget> Widget; Widget; ++Widget)
			{
				if (Widget->GetWorld() == World && Widget->IsInViewport())
				{
					Widget->RemoveFromParent();
				}
			}
			if (AHUD* const Painted = Controller->GetHUD())
			{
				Painted->bShowHUD = false;
			}
			FBoss* const Boss = Film.Boss.Get();
			if (!Boss)
			{
				// ITS BODY GOES INTO ITS OWN MOUTH at the end of the fight's film, which goes on to show the tear it leaves.
				if (Film.bDead && Film.Of == TEXT("fight"))
				{
					if (Film.Frame % FramesAPicture == 0)
					{
						Picture(FString::Printf(TEXT("fight/%04d.png"), Film.Frame / FramesAPicture));
					}
					return ++Film.Frame < FMath::RoundToInt(FightSeconds * FramesPerSecond) || Quit(true, FString::Printf(TEXT("the fight, %d pictures; its body went before the end."), Film.Pictures));
				}
				return Quit(false, TEXT("the boss is gone"));
			}
			const bool bFights = Film.Of == TEXT("fight") || Film.Of == TEXT("cost");
			if (Film.Scene < 0)
			{
				// UNTIL ITS SHADERS ARE MADE nothing is done: the player has not moved, so it waits and its fight's clock stands.
				Film.Quiet = ShadersLeft() ? 0 : Film.Quiet + 1;
				if (++Film.Frame > SettleFrames && (Film.Quiet > QuietFrames || FPlatformTime::Seconds() - Film.StartedAt > MostSecondsForShaders))
				{
					if (!Boss->WearsItsOwnBody())
					{
						return Quit(false, TEXT("it DOES NOT WEAR its own body: its files are not in the game's"));
					}
					const USkeletalMesh* const Body = Boss->GetMesh()->GetSkeletalMeshAsset();
					Say(FString::Printf(TEXT("it wears its own body, %d levels, %d triangles near; the fight's camera is %.0f cm away; %d seals are lit."), Body ? Body->GetLODNum() : 0,
										Body ? static_cast<int32>(Body->GetResourceForRendering()->LODRenderData[0].GetTotalFaces()) : 0, Boss->FightCameraDistanceCm(), Boss->LitSeals().Num()));
					if (!bFights)
					{
						StopItsBrain(*World, *Boss);
					}
					Film.Scene = 0;
					Film.Frame = 0;
				}
				return true;
			}
			if (Film.Of == TEXT("cost"))
			{
				return StepTheCost(*World, *Mode, *Player, *Boss);
			}
			if (Film.Of == TEXT("fight"))
			{
				return StepTheFight(*Mode, *Player, *Boss);
			}
			if (Film.Of == TEXT("camera"))
			{
				return StepTheCamerasLook(*Player, *Boss);
			}
			return Film.Of == TEXT("stills") ? StepAStill(*World, *Controller, *Player, *Boss) : StepAMovement(*Player, *Boss);
		}
		return FPlatformTime::Seconds() - Film.StartedAt < MostSecondsToAFloor
			|| Quit(false, TEXT("no dungeon floor with a player on it appeared; start it on /Game/Maps/L_Dungeon"));
	}

	void Prepare()
	{
		Film.StartedAt = FPlatformTime::Seconds();
		FString UserFolder;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			Quit(false, TEXT("it needs -UserDir= naming a folder of its own; tools/void_nexus_film.py passes it"));
			return;
		}
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmVoidNexusFilmOf="), Film.Of);
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmVoidNexusFilmOnly="), Film.Only);
		if (!TArray<FString>{TEXT("fight"), TEXT("moves"), TEXT("stills"), TEXT("camera"), TEXT("cost")}.Contains(Film.Of))
		{
			Quit(false, FString::Printf(TEXT("-CataclysmVoidNexusFilmOf=%s is none of fight, moves, stills, camera, cost"), *Film.Of));
			return;
		}
		// THE COST IS MEASURED BY THE REAL CLOCK; a film's clock goes a sixtieth of a second a frame however long a picture takes.
		if (Film.Of != TEXT("cost"))
		{
			FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
			FApp::SetUseFixedTimeStep(true);
		}
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmVoidNexusFilm"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmVoidNexusFilm="), Film.Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
