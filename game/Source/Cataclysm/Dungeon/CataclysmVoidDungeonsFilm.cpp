// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemGlobals.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmHollowSeals.h"
#include "Dungeon/CataclysmVoidFloorLooks.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/Engine.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * PICTURES OF THE VOID'S FOUR FLOOR LOOKS out of the game itself, from its own camera: a chasm and its pull, the fog of the
 * dark floor, a seal of the Void's Quest dungeon, and a light that takes voidlings off. `tools/void_dungeons_film.py` starts
 * it. It needs `-CataclysmVoidDungeons=<folder>` and a `-UserDir=` of its own, because the game saves this run as it saves any.
 *
 * WHAT IS SEEN, in this order, a picture every `FramesAPicture` frames, each named for its scene:
 * - A CHASM: the player stands 10 metres from it, walks past it at 7 metres and at 5, and leaps out.
 * - THE DARK FLOOR, which the player falls to: standing, walking, and fighting what comes.
 * - A SEAL: untouched, held until it shuts, and shut, the player beside it each time. A shut seal is also a light.
 * - A LIGHT: two voidlings cling to the player, who walks into it.
 *
 * STAGED IN FIVE WAYS, each said in the log. The player cannot die. On the pass at 7 metres the film takes the player away
 * once the pull has drawn them to within 3 metres, or they would fall there. The leap is a movement skill given for the film,
 * since a new character has none. The creatures of a seal's waves are taken away as they come, so that the seal is seen. And
 * a seal is held for `SealSeconds` and not for 90.
 */
namespace CataclysmVoidDungeonsFilm
{
	using Effects = UCataclysmDungeonModifierEffects;

	constexpr int32 FramesPerSecond = 30;
	constexpr int32 FramesAPicture = 8;
	/** Every scene that begins where a look is first seen waits so long, and then until no shader is being made. */
	constexpr int32 SettleFrames = 30;
	constexpr int32 QuietFrames = 10;
	constexpr double MostSecondsForShaders = 40.0;
	constexpr double MostSecondsToAFloor = 900.0;
	/** The floor of the chasms: dungeon seeds from this one on are tried until one has a chasm with open ground beside it. */
	constexpr int32 FirstSeed = 547;
	constexpr int32 SeedsTried = 8;
	constexpr int32 FloorOfTheChasms = 2;

	/** From a chasm's middle. */
	constexpr double StandCm = 1000.0;
	constexpr double PastFarCm = 700.0;
	constexpr double PastNearCm = 500.0;
	/** How far before and after the chasm a pass begins and ends. */
	constexpr double HalfAPassCm = 650.0;
	/** On the far pass: nearer than this the player turns and walks straight away; nearer than `TakenOutCm` the film takes them. */
	constexpr double TurnsAwayCm = 450.0;
	constexpr double TakenOutCm = 300.0;
	/** On the near pass: nearer than this the player leaps. */
	constexpr double LeapsAtCm = 420.0;
	constexpr double IntoTheChasmCm = 150.0;

	constexpr int32 StandFrames = 45;
	constexpr int32 MostFramesAPass = 150;
	constexpr int32 AfterTheLeapFrames = 45;
	constexpr int32 DarkWalkFrames = 75;
	constexpr int32 DarkFightFrames = 90;
	constexpr int32 FramesASwing = 12;
	constexpr double ReachCm = 200.0;

	constexpr float SealSeconds = 6.0f;
	constexpr double BesideTheSealCm = 320.0;
	constexpr double OnTheSealCm = 110.0;
	constexpr double BesideTheLightCm = 600.0;
	constexpr int32 ShutFrames = 60;
	constexpr int32 InTheLightFrames = 75;

	enum class EScene : uint8
	{
		FindAChasm,
		ChasmSettles,
		ChasmStanding,
		ChasmPastAtSeven,
		ChasmPastAtFive,
		ChasmLeaptOut,
		Falls,
		DarkSettles,
		DarkStanding,
		DarkWalking,
		DarkFighting,
		OpensTheHollow,
		LightSettles,
		SealSettles,
		SealUntouched,
		SealHeld,
		SealShut,
		LightVoidlingsCling,
		LightWalkedInto,
		LightStoodIn,
	};

	const TCHAR* NameOf(EScene Scene)
	{
		switch (Scene)
		{
		case EScene::FindAChasm: return TEXT("find_a_chasm");
		case EScene::ChasmSettles: return TEXT("chasm_settles");
		case EScene::ChasmStanding: return TEXT("chasm_standing_at_10m");
		case EScene::ChasmPastAtSeven: return TEXT("chasm_past_at_7m");
		case EScene::ChasmPastAtFive: return TEXT("chasm_past_at_5m");
		case EScene::ChasmLeaptOut: return TEXT("chasm_leapt_out");
		case EScene::Falls: return TEXT("chasm_falls_in");
		case EScene::DarkSettles: return TEXT("dark_settles");
		case EScene::DarkStanding: return TEXT("dark_standing");
		case EScene::DarkWalking: return TEXT("dark_walking");
		case EScene::DarkFighting: return TEXT("dark_fighting");
		case EScene::OpensTheHollow: return TEXT("opens_the_hollow");
		case EScene::LightSettles: return TEXT("light_settles");
		case EScene::SealSettles: return TEXT("seal_settles");
		case EScene::SealUntouched: return TEXT("seal_untouched");
		case EScene::SealHeld: return TEXT("seal_held");
		case EScene::SealShut: return TEXT("seal_shut");
		case EScene::LightVoidlingsCling: return TEXT("light_voidlings_cling");
		case EScene::LightWalkedInto: return TEXT("light_walked_into");
		default: return TEXT("light_stood_in");
		}
	}

	struct FFilm
	{
		FString Folder;
		double StartedAt = 0.0;
		EScene Scene = EScene::FindAChasm;
		int32 SceneFrame = 0;
		double SceneStartedAt = 0.0;
		int32 Quiet = 0;
		int32 Pictures = 0;

		// The chasm.
		int32 SeedsUsed = 0;
		bool bOneOpenRoom = false;
		FVector Middle = FVector::ZeroVector;
		FVector Side = FVector::ZeroVector;
		FVector Along = FVector::ZeroVector;
		bool bTurned = false;
		double NearestCm = 0.0;
		FString AtSeven;
		double LeaptAtCm = 0.0;
		bool bLeapt = false;
		bool bCarried = false;
		double AfterTheLeapCm = 0.0;
		FString FellDuring;

		// The dark floor.
		float FogSightCm = 0.0f;
		int32 Swings = 0;
		int32 DarkCreatures = 0;

		// The seal and the light.
		bool bPlacesChosen = false;
		FVector Seal = FVector::ZeroVector;
		FVector SealSide = FVector::ZeroVector;
		FVector Light = FVector::ZeroVector;
		FVector LightSide = FVector::ZeroVector;
		bool bTheLightIsTheSeal = false;
		bool bHalf = false;
		float ShutAfterSeconds = 0.0f;
		int32 WaveCreaturesTaken = 0;
		int32 VoidlingsBefore = 0;
		int32 VoidlingsAfter = 0;
	};
	FFilm Film;

	void Say(const FString& What)
	{
		UE_LOG(LogCataclysm, Display, TEXT("VOID DUNGEONS FILM: %s"), *What);
	}

	void Quit(bool bDone, const FString& Why)
	{
		if (bDone)
		{
			UE_LOG(LogCataclysm, Display, TEXT("VOID DUNGEONS FILM: done. %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("VOID DUNGEONS FILM FAILED: %s"), *Why);
		}
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, bDone ? 0 : 1);
	}

	void Set(const TCHAR* Name, const FString& Value)
	{
		if (IConsoleVariable* const Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(*Value, ECVF_SetByConsole);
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

	/** The next scene, from the next frame on. */
	void Go(EScene Next)
	{
		Film.Scene = Next;
		Film.SceneFrame = -1;
		Film.SceneStartedAt = FPlatformTime::Seconds();
		Film.Quiet = 0;
		Say(FString::Printf(TEXT("%s from picture %d on."), NameOf(Next), Film.Pictures));
	}

	/**
	 * Whether the look this scene first shows has been drawn with its own shaders: the editor makes a material's shaders only
	 * when it is first seen and draws a stand-in until then. Asked every frame of such a scene.
	 */
	bool Settled()
	{
		Film.Quiet = ShadersLeft() ? 0 : Film.Quiet + 1;
		return Film.SceneFrame >= SettleFrames
			&& (Film.Quiet >= QuietFrames || FPlatformTime::Seconds() - Film.SceneStartedAt > MostSecondsForShaders);
	}

	/** A picture every `FramesAPicture` frames, the first four frames into a scene: the camera has caught up with a player put there. */
	void Picture()
	{
		if (Film.SceneFrame % FramesAPicture == FramesAPicture / 2)
		{
			FScreenshotRequest::RequestScreenshot(
				Film.Folder / FString::Printf(TEXT("void_dungeons_%04d_%s.png"), Film.Pictures++, NameOf(Film.Scene)),
				/*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
		}
	}

	/** The player at a place on the floor, at the height they stand at, looking along `Facing`, and still. */
	void Put(ACataclysmPlayerCharacter& Player, const FVector& Where, const FVector& Facing)
	{
		Player.TeleportTo(FVector(Where.X, Where.Y, Player.GetActorLocation().Z), Facing.Rotation(), /*bIsATest=*/false,
						  /*bNoCheck=*/true);
		if (UCharacterMovementComponent* const Moves = Player.GetCharacterMovement())
		{
			Moves->StopMovementImmediately();
		}
	}

	/** Whether the ground is open from a chasm four cells out to one side and two cells before and after it: 16 by 20 metres. */
	bool RoomBeside(const FCataclysmFloorPlan& Plan, FIntPoint Chasm, FIntPoint Side, FIntPoint Along)
	{
		for (int32 Out = 0; Out <= 3; ++Out)
		{
			for (int32 Past = -2; Past <= 2; ++Past)
			{
				if (!Plan.IsFloor(Chasm + Side * Out + Along * Past))
				{
					return false;
				}
			}
		}
		return true;
	}

	/** The four ways from a cell, those across the picture first: the picture is much wider than it is high. */
	const FIntPoint Ways[] = {FIntPoint(0, 1), FIntPoint(0, -1), FIntPoint(1, 0), FIntPoint(-1, 0)};

	/** A chasm of this floor with such room beside it, kept in `Film`. */
	bool FindAChasm(const ACataclysmDungeonGameMode& Mode)
	{
		const ACataclysmDungeonFloor& Floor = *Mode.CurrentFloor;
		for (const FIntPoint& Side : Ways)
		{
			const FIntPoint Along(FMath::Abs(Side.Y), FMath::Abs(Side.X));
			for (const FIntPoint& Chasm : Mode.ThoseInTheDarkChasmCellsNow())
			{
				if (RoomBeside(Floor.GetPlan(), Chasm, Side, Along))
				{
					Film.Middle = Floor.WorldOfCell(Chasm);
					Film.Side = (Floor.WorldOfCell(Chasm + Side) - Film.Middle).GetSafeNormal2D();
					Film.Along = (Floor.WorldOfCell(Chasm + Along) - Film.Middle).GetSafeNormal2D();
					return true;
				}
			}
		}
		return false;
	}

	/** The way from a cell on which the next two cells are floor, as a direction in the world; the first way when none is. */
	FVector OpenWayFrom(const ACataclysmDungeonFloor& Floor, const FVector& Where)
	{
		const FIntPoint Cell = Floor.CellOfWorld(Where);
		FIntPoint Chosen = Ways[0];
		for (int32 Cells = 2; Cells >= 1; --Cells)
		{
			for (const FIntPoint& Way : Ways)
			{
				bool bOpen = true;
				for (int32 Out = 1; Out <= Cells; ++Out)
				{
					bOpen = bOpen && Floor.GetPlan().IsFloor(Cell + Way * Out);
				}
				if (bOpen)
				{
					Chosen = Way;
					Cells = 0;
					break;
				}
			}
		}
		return (Floor.WorldOfCell(Cell + Chosen) - Floor.WorldOfCell(Cell)).GetSafeNormal2D();
	}

	/** The living creature of the floor nearest to a place, or null. */
	ACataclysmEnemyCharacter* NearestCreature(const ACataclysmDungeonGameMode& Mode, const FVector& Here, int32* OutLiving = nullptr)
	{
		ACataclysmEnemyCharacter* Nearest = nullptr;
		int32 Living = 0;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& One : Mode.FloorEnemies)
		{
			if (!IsValid(One) || UCataclysmSkillEffects::IsDead(One))
			{
				continue;
			}
			++Living;
			if (!Nearest || FVector::DistSquared2D(One->GetActorLocation(), Here) < FVector::DistSquared2D(Nearest->GetActorLocation(), Here))
			{
				Nearest = One;
			}
		}
		if (OutLiving)
		{
			*OutLiving = Living;
		}
		return Nearest;
	}

	/** The creatures of a seal's waves leave the floor unpaid, so that the seal is seen. Answers how many. */
	int32 TakeTheWavesAway(ACataclysmDungeonGameMode& Mode)
	{
		TArray<ACataclysmEnemyCharacter*> Taken;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& One : Mode.FloorEnemies)
		{
			if (IsValid(One) && One->bFromAHollowsWave)
			{
				Taken.Add(One);
			}
		}
		for (ACataclysmEnemyCharacter* const One : Taken)
		{
			Mode.FloorEnemies.Remove(One);
			One->Destroy();
		}
		return Taken.Num();
	}

	/**
	 * A LEAP OF 9 METRES TO A PLACE, GIVEN FOR THE FILM AND USED AT ONCE: a new character has no movement skill, and the
	 * rule filmed is every movement skill's (`ACataclysmDungeonGameMode::AMovementSkillCarries`).
	 */
	bool LeapTo(UWorld& World, UCataclysmAbilitySystemComponent& Abilities, ACataclysmPlayerCharacter& Player, const FVector& To)
	{
		const FGameplayAbilitySpecHandle Handle = Abilities.GiveAbilityInSlot(
			UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Movement, /*Level=*/100, &Player);
		FGameplayAbilitySpec* const Spec = Abilities.FindAbilitySpecFromHandle(Handle);
		UCataclysmMovementSkill* const Leap = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Leap)
		{
			return false;
		}
		Leap->SkillName = TEXT("Ashwalk");
		Leap->Params = UCataclysmSkillShapes::ParseParams(TEXT("Mode=Leap; Range=9; Radius=3"));
		Leap->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Slot.Movement"));
		Leap->ClickedTarget = World.SpawnActor<ATargetPoint>(To, FRotator::ZeroRotator);
		return Abilities.TryActivateAbility(Leap->GetCurrentAbilitySpecHandle());
	}

	/** The floor of the chasms again, of another dungeon seed or as one open room. Answers whether it was built. */
	bool AnotherFloor(ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player)
	{
		if (Film.SeedsUsed >= SeedsTried && !Film.bOneOpenRoom)
		{
			Film.bOneOpenRoom = true;
			Film.SeedsUsed = 0;
			Set(TEXT("Cataclysm.DungeonLayout"), TEXT("2"));
			Say(FString::Printf(TEXT("no chasm of %d floors of halls had room beside it; the floor is one open room instead."), SeedsTried));
		}
		Set(TEXT("Cataclysm.DungeonSeed"), FString::FromInt(FirstSeed + Film.SeedsUsed));
		++Film.SeedsUsed;
		return Mode.GoToFloor(FloorOfTheChasms, &Player);
	}

	/** A Quest dungeon of the Void with no modifier, entered: a run that faces only the Void, and one of its dungeons made one. */
	bool OpenAHollow(UWorld& World, ACataclysmDungeonGameMode& Mode)
	{
		Set(TEXT("Cataclysm.DungeonModifiers"), TEXT(""));
		Set(TEXT("Cataclysm.DungeonEnemyScale"), TEXT("0"));
		Set(TEXT("Cataclysm.DungeonFloorCount"), TEXT("0"));
		Set(TEXT("Cataclysm.DungeonFloor"), TEXT("0"));
		Set(TEXT("Cataclysm.DungeonSeed"), TEXT("0"));
		Set(TEXT("Cataclysm.DungeonLayout"), TEXT("-1"));
		Set(TEXT("Cataclysm.HollowSealSeconds"), FString::SanitizeFloat(SealSeconds));
		UCataclysmGameInstance* const Instance = Cast<UCataclysmGameInstance>(World.GetGameInstance());
		UCataclysmEmpireRun* const Run = Instance ? Instance->BeginEmpireRunFacing(FirstSeed, {ECataclysmType::Void}, /*DifficultyTier=*/1) : nullptr;
		FCataclysmDungeon* const Dungeon = Run ? Run->Dungeons.FindByPredicate([](const FCataclysmDungeon& One)
		{
			return One.SubType != ECataclysmDungeonSubType::CowLevel;
		}) : nullptr;
		if (!Dungeon)
		{
			return false;
		}
		Dungeon->Floors = 4;
		Dungeon->Type = ECataclysmDungeonType::Quest;
		Dungeon->Cataclysm = ECataclysmType::Void;
		Dungeon->SubType = ECataclysmDungeonSubType::Hollow;
		Dungeon->Modifiers.Reset();
		Dungeon->ModifierScore = 0.0f;
		return Mode.EnterEmpireDungeon(Dungeon->DungeonId) && Mode.IsAHollow() && !Mode.HollowSealsNow().IsEmpty();
	}

	/** Where the first seal lies and where a light stands that is not a seal, with an open way from each. */
	void ChooseTheSealAndTheLight(const ACataclysmDungeonGameMode& Mode)
	{
		const ACataclysmDungeonFloor& Floor = *Mode.CurrentFloor;
		Film.Seal = Floor.WorldOfCell(Mode.HollowSealsNow()[0].Cell);
		Film.SealSide = OpenWayFrom(Floor, Film.Seal);
		Film.Light = Film.Seal;
		Film.LightSide = Film.SealSide;
		Film.bTheLightIsTheSeal = true;
		for (const ACataclysmGroundZone* const One : Mode.VoidlingLightsNow())
		{
			const bool bASeal = !One || Mode.HollowSealsNow().ContainsByPredicate([&](const ACataclysmDungeonGameMode::FHollowSealHere& Seal)
			{
				return FVector::Dist2D(Floor.WorldOfCell(Seal.Cell), One->GetActorLocation()) < 100.0;
			});
			if (!bASeal)
			{
				Film.Light = One->GetActorLocation();
				Film.LightSide = OpenWayFrom(Floor, Film.Light);
				Film.bTheLightIsTheSeal = false;
				break;
			}
		}
		Film.bPlacesChosen = true;
	}

	/** What the film showed, in one line, and whether each of the four was there. */
	void End()
	{
		const bool bTheChasm = Film.bLeapt && Film.bCarried && Film.AfterTheLeapCm >= Effects::ThoseInTheDarkPullWithinCm && Film.FellDuring.IsEmpty();
		const bool bTheLight = Film.VoidlingsBefore > 0 && Film.VoidlingsAfter < Film.VoidlingsBefore;
		Quit(bTheChasm && bTheLight,
			 FString::Printf(TEXT("%d pictures. THE CHASM: past it at 7 m the player %s; past it at 5 m they were %.0f cm from its middle when "
								  "the leap %s, and %.0f cm from it after%s%s. THE DARK FLOOR: its fog lay, sight %.0f cm, %d creatures stood "
								  "when the fight ended, %d blows were asked for. THE SEAL: shut after %.1f seconds on it, %d creatures of "
								  "its waves were taken away by the film. THE LIGHT%s: %d voidlings clung before it and %d after%s."),
							 Film.Pictures, *Film.AtSeven, Film.LeaptAtCm, Film.bLeapt ? TEXT("was used") : TEXT("COULD NOT BE USED"),
							 Film.AfterTheLeapCm, Film.bCarried ? TEXT("") : TEXT("; NO MOVEMENT SKILL CARRIED THEM"),
							 Film.FellDuring.IsEmpty() ? TEXT("") : *FString::Printf(TEXT("; THEY FELL IN DURING %s"), *Film.FellDuring),
							 Film.FogSightCm, Film.DarkCreatures, Film.Swings, Film.ShutAfterSeconds, Film.WaveCreaturesTaken,
							 Film.bTheLightIsTheSeal ? TEXT(" (the shut seal's: the floor has no other)") : TEXT(""), Film.VoidlingsBefore,
							 Film.VoidlingsAfter, bTheLight ? TEXT("") : TEXT(": THE LIGHT WAS NOT SEEN TAKING ANY OFF")));
	}

	/** One frame. Answers whether there is another. */
	bool Step(UWorld& World, ACataclysmDungeonGameMode& Mode, ACataclysmPlayerController& Controller, ACataclysmPlayerCharacter& Player,
			  UCataclysmAbilitySystemComponent& Abilities)
	{
		const FVector Here = Player.GetActorLocation();
		const double FromTheMiddleCm = FVector::Dist2D(Here, Film.Middle);
		const FVector StandsAt = Film.Middle + Film.Side * StandCm;

		// A FALL THE FILM DID NOT ASK FOR IS SAID, and the film goes on from the dark floor.
		if (Film.Scene > EScene::FindAChasm && Film.Scene < EScene::Falls && Mode.ThePlayerIsOnTheDarkFloor())
		{
			Film.FellDuring = NameOf(Film.Scene);
			Say(FString::Printf(TEXT("THE PLAYER FELL IN during %s."), *Film.FellDuring));
			Go(EScene::DarkSettles);
			return true;
		}

		switch (Film.Scene)
		{
		case EScene::FindAChasm:
			if (FindAChasm(Mode))
			{
				Say(FString::Printf(TEXT("floor %d of dungeon seed %d%s has %d chasms; the one filmed has open ground beside it."),
									FloorOfTheChasms, FirstSeed + FMath::Max(0, Film.SeedsUsed - 1), Film.bOneOpenRoom ? TEXT(", one open room,") : TEXT(""),
									Mode.ThoseInTheDarkChasmCellsNow().Num()));
				Put(Player, StandsAt, -Film.Side);
				Go(EScene::ChasmSettles);
			}
			else if (Film.bOneOpenRoom && Film.SeedsUsed >= SeedsTried)
			{
				Quit(false, TEXT("no floor tried has a chasm with 16 by 20 metres of open ground beside it"));
				return false;
			}
			else if (!AnotherFloor(Mode, Player))
			{
				Quit(false, TEXT("the floor of the chasms could not be built"));
				return false;
			}
			return true;

		case EScene::ChasmSettles:
			if (Settled())
			{
				Go(EScene::ChasmStanding);
			}
			return true;

		case EScene::ChasmStanding:
			Picture();
			if (Film.SceneFrame >= StandFrames)
			{
				Put(Player, Film.Middle + Film.Side * PastFarCm - Film.Along * HalfAPassCm, Film.Along);
				Film.bTurned = false;
				Film.NearestCm = PastFarCm + HalfAPassCm;
				Go(EScene::ChasmPastAtSeven);
			}
			return true;

		case EScene::ChasmPastAtSeven:
		{
			Picture();
			Film.NearestCm = FMath::Min(Film.NearestCm, FromTheMiddleCm);
			Film.bTurned = Film.bTurned || FromTheMiddleCm < TurnsAwayCm;
			const bool bPast = FVector::DotProduct(Here - Film.Middle, Film.Along) >= HalfAPassCm;
			const bool bDrawnIn = FromTheMiddleCm < TakenOutCm;
			if (bPast || bDrawnIn || Film.SceneFrame >= MostFramesAPass)
			{
				Film.AtSeven = FString::Printf(
					TEXT("%s, nearest %.0f cm from its middle"),
					bPast ? TEXT("walked past") : bDrawnIn ? TEXT("WAS DRAWN TO WITHIN 3 M, walking straight away from 4.5 m on, and was taken out by the film")
														   : TEXT("was still held by it after five seconds"),
					Film.NearestCm);
				Say(FString::Printf(TEXT("past the chasm at 7 m the player %s."), *Film.AtSeven));
				Put(Player, Film.Middle + Film.Side * PastNearCm - Film.Along * HalfAPassCm, Film.Along);
				Go(EScene::ChasmPastAtFive);
			}
			else
			{
				Player.AddMovementInput(Film.bTurned ? (Here - Film.Middle).GetSafeNormal2D() : Film.Along);
			}
			return true;
		}

		case EScene::ChasmPastAtFive:
			Picture();
			if (FromTheMiddleCm < LeapsAtCm || FVector::DotProduct(Here - Film.Middle, Film.Along) >= HalfAPassCm
				|| Film.SceneFrame >= MostFramesAPass)
			{
				Film.LeaptAtCm = FromTheMiddleCm;
				Film.bLeapt = LeapTo(World, Abilities, Player, StandsAt);
				Say(FString::Printf(TEXT("past the chasm at 5 m the player was %.0f cm from its middle when the leap %s."), FromTheMiddleCm,
									Film.bLeapt ? TEXT("was used") : TEXT("COULD NOT BE USED, and the film took them out")));
				if (!Film.bLeapt)
				{
					Put(Player, StandsAt, -Film.Side);
				}
				Go(EScene::ChasmLeaptOut);
			}
			else
			{
				Player.AddMovementInput(Film.Along);
			}
			return true;

		case EScene::ChasmLeaptOut:
			Picture();
			Film.bCarried = Film.bCarried || ACataclysmDungeonGameMode::AMovementSkillCarries(Player);
			if (Film.SceneFrame >= AfterTheLeapFrames)
			{
				Film.AfterTheLeapCm = FromTheMiddleCm;
				Say(FString::Printf(TEXT("after the leap the player stands %.0f cm from the chasm's middle."), FromTheMiddleCm));
				// THE DARK FLOOR HAS ITS CREATURES, at the designed number: the floor before had none, so that the chasm is seen.
				Set(TEXT("Cataclysm.DungeonEnemyScale"), TEXT("1"));
				Put(Player, Film.Middle + Film.Side * IntoTheChasmCm, -Film.Side);
				Go(EScene::Falls);
			}
			return true;

		case EScene::Falls:
			Picture();
			if (Mode.ThePlayerIsOnTheDarkFloor())
			{
				Go(EScene::DarkSettles);
			}
			else if (Film.SceneFrame >= MostFramesAPass)
			{
				Quit(false, TEXT("the player stood in a chasm for five seconds and did not fall"));
				return false;
			}
			return true;

		case EScene::DarkSettles:
		{
			const ACataclysmDarkFog* const Fog = Mode.DarkFogNow();
			const bool bSettled = Settled();
			if (Fog && Fog->IsDressed() && bSettled)
			{
				Film.FogSightCm = Fog->GetSightCm();
				Go(EScene::DarkStanding);
			}
			else if (Film.SceneFrame >= 10 * FramesPerSecond && !(Fog && Fog->IsDressed()))
			{
				Quit(false, TEXT("ten seconds on the dark floor and its fog is not there"));
				return false;
			}
			return true;
		}

		case EScene::DarkStanding:
			Picture();
			if (Film.SceneFrame >= StandFrames)
			{
				Go(EScene::DarkWalking);
			}
			return true;

		case EScene::DarkWalking:
		{
			Picture();
			const ACataclysmEnemyCharacter* const Target = NearestCreature(Mode, Here);
			const FVector Towards = Target ? Target->GetActorLocation() : Mode.CurrentFloor->WorldOfCell(Mode.CurrentFloor->GetPlan().Exit);
			Player.AddMovementInput((Towards - Here).GetSafeNormal2D());
			if (Film.SceneFrame >= DarkWalkFrames)
			{
				Go(EScene::DarkFighting);
			}
			return true;
		}

		case EScene::DarkFighting:
		{
			Picture();
			ACataclysmEnemyCharacter* const Target = NearestCreature(Mode, Here, &Film.DarkCreatures);
			if (Target)
			{
				Controller.PointCursorForTest(Target, Target->GetActorLocation());
				if (FVector::Dist2D(Target->GetActorLocation(), Here) > ReachCm)
				{
					Player.AddMovementInput((Target->GetActorLocation() - Here).GetSafeNormal2D());
				}
				else if (Film.SceneFrame % FramesASwing == 0)
				{
					Controller.TrySwingAtForTest(Target);
					++Film.Swings;
				}
			}
			if (Film.SceneFrame >= DarkFightFrames)
			{
				Controller.ForgetCursorForTest();
				Say(FString::Printf(TEXT("the dark floor: fog with sight %.0f cm, %d creatures stand, %d blows asked for."), Film.FogSightCm,
									Film.DarkCreatures, Film.Swings));
				Go(EScene::OpensTheHollow);
			}
			return true;
		}

		case EScene::OpensTheHollow:
			if (!OpenAHollow(World, Mode))
			{
				Quit(false, TEXT("a Quest dungeon of the Void with a seal on its first floor could not be entered"));
				return false;
			}
			Go(EScene::LightSettles);
			return true;

		case EScene::LightSettles:
		{
			// THE LIGHTS ARE DRAWN ON A BEAT. The film looks at one first, so that the beam's shaders are made before a seal shuts.
			if (!Film.bPlacesChosen && (!Mode.VoidlingLightsNow().IsEmpty() || Film.SceneFrame >= 3 * FramesPerSecond))
			{
				ChooseTheSealAndTheLight(Mode);
				Put(Player, Film.Light + Film.LightSide * BesideTheLightCm, -Film.LightSide);
				Film.SceneFrame = 0;
				Say(Film.bTheLightIsTheSeal ? TEXT("THIS FLOOR HAS NO LIGHT THAT IS NOT A SEAL; the shut seal's is filmed instead.")
											: TEXT("a light of the floor is looked at before the seal."));
			}
			const bool bSettled = Settled();
			if (Film.bPlacesChosen && bSettled)
			{
				Put(Player, Film.Seal + Film.SealSide * BesideTheSealCm, -Film.SealSide);
				Go(EScene::SealSettles);
			}
			return true;
		}

		case EScene::SealSettles:
		{
			const bool bSettled = Settled();
			const bool bThere = Mode.HollowSealsNow()[0].Body.IsValid();
			if (bThere && bSettled)
			{
				Go(EScene::SealUntouched);
			}
			else if (Film.SceneFrame >= 10 * FramesPerSecond && !bThere)
			{
				Quit(false, TEXT("ten seconds beside a seal and nothing is seen of it"));
				return false;
			}
			return true;
		}

		case EScene::SealUntouched:
			Picture();
			if (Film.SceneFrame >= StandFrames)
			{
				Put(Player, Film.Seal + Film.SealSide * OnTheSealCm, -Film.SealSide);
				Go(EScene::SealHeld);
			}
			return true;

		case EScene::SealHeld:
		{
			Picture();
			Film.WaveCreaturesTaken += TakeTheWavesAway(Mode);
			const FCataclysmHollowSeal& Rules = Mode.HollowSealsNow()[0].Rules;
			if (!Film.bHalf && Rules.SecondsHeld() >= 0.5f * FCataclysmHollowSeal::HoldSeconds())
			{
				Film.bHalf = true;
				Say(FString::Printf(TEXT("the seal is half held at picture %d."), Film.Pictures));
			}
			if (Rules.IsShut())
			{
				Film.ShutAfterSeconds = static_cast<float>(Film.SceneFrame) / FramesPerSecond;
				Say(FString::Printf(TEXT("the seal shut after %.1f seconds on it."), Film.ShutAfterSeconds));
				Put(Player, Film.Seal + Film.SealSide * BesideTheSealCm, -Film.SealSide);
				Go(EScene::SealShut);
			}
			else if (Film.SceneFrame >= FMath::RoundToInt(3.0f * SealSeconds * FramesPerSecond))
			{
				Quit(false, FString::Printf(TEXT("the seal did not shut in %.0f seconds on it; it was held for %.1f"), 3.0f * SealSeconds,
											Rules.SecondsHeld()));
				return false;
			}
			return true;
		}

		case EScene::SealShut:
			Picture();
			Film.WaveCreaturesTaken += TakeTheWavesAway(Mode);
			if (Film.SceneFrame >= ShutFrames)
			{
				Put(Player, Film.Light + Film.LightSide * BesideTheLightCm, -Film.LightSide);
				Go(EScene::LightVoidlingsCling);
			}
			return true;

		case EScene::LightVoidlingsCling:
			Picture();
			Film.WaveCreaturesTaken += TakeTheWavesAway(Mode);
			if (Film.SceneFrame == 0)
			{
				// TWO VOIDLINGS BESIDE THE PLAYER, who cling on the next beat.
				for (const double Beside : {-100.0, 100.0})
				{
					if (ACataclysmEnemyCharacter* const One = Mode.RaiseAVoidling(Here))
					{
						One->SetActorLocation(Here + FVector::CrossProduct(Film.LightSide, FVector::UpVector) * Beside);
					}
				}
			}
			if ((Mode.VoidParasiteStacksHeld() > 0 && Film.SceneFrame >= FramesPerSecond) || Film.SceneFrame >= 4 * FramesPerSecond)
			{
				Film.VoidlingsBefore = Mode.VoidParasiteStacksHeld();
				Say(FString::Printf(TEXT("%d voidlings cling to the player before the light."), Film.VoidlingsBefore));
				Go(EScene::LightWalkedInto);
			}
			return true;

		case EScene::LightWalkedInto:
			Picture();
			if (FVector::Dist2D(Here, Film.Light) < 60.0 || Film.SceneFrame >= 3 * FramesPerSecond)
			{
				Go(EScene::LightStoodIn);
			}
			else
			{
				Player.AddMovementInput((Film.Light - Here).GetSafeNormal2D());
			}
			return true;

		default:
			Picture();
			if (Film.SceneFrame >= InTheLightFrames)
			{
				Film.VoidlingsAfter = Mode.VoidParasiteStacksHeld();
				End();
				return false;
			}
			return true;
		}
	}

	bool Tick(float)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* const World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
			ACataclysmDungeonGameMode* const Mode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
			ACataclysmPlayerController* const Controller = World ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
			ACataclysmPlayerCharacter* const Player = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
			UCataclysmAbilitySystemComponent* const Abilities =
				Player ? Cast<UCataclysmAbilitySystemComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Player)) : nullptr;
			if (!Mode || !Abilities || !World->HasBegunPlay() || !Mode->CurrentFloor || !Mode->CurrentFloor->IsBuilt())
			{
				continue;
			}
			// THE PLAYER LIVES THROUGH IT whatever the creatures do, and has the mana for the leap.
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
											   Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(),
											   Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxManaAttribute()));
			if (AHUD* const Painted = Controller->GetHUD())
			{
				Painted->bShowHUD = false;
			}
			const bool bAnother = Step(*World, *Mode, *Controller, *Player, *Abilities);
			++Film.SceneFrame;
			return bAnother;
		}
		if (FPlatformTime::Seconds() - Film.StartedAt > MostSecondsToAFloor)
		{
			Quit(false, TEXT("no dungeon floor with a player on it appeared; start it on /Game/Maps/L_Dungeon"));
			return false;
		}
		return true;
	}

	void Prepare()
	{
		Film.StartedAt = FPlatformTime::Seconds();
		Film.SceneStartedAt = Film.StartedAt;
		FString UserFolder;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			Quit(false, TEXT("it needs -UserDir= naming a folder of its own"));
			return;
		}
		// A FLOOR OF HALLS WITH THE CHASMS AND NO CREATURE, so that a chasm and its pull are seen alone.
		Set(TEXT("Cataclysm.DungeonModifiers"), FString(Effects::ThoseInTheDarkKey));
		Set(TEXT("Cataclysm.DungeonEnemyScale"), TEXT("0"));
		Set(TEXT("Cataclysm.DungeonFloorCount"), TEXT("10"));
		Set(TEXT("Cataclysm.DungeonFloor"), FString::FromInt(FloorOfTheChasms));
		Set(TEXT("Cataclysm.DungeonSeed"), FString::FromInt(FirstSeed));
		Set(TEXT("Cataclysm.DungeonLayout"), TEXT("0"));
		Film.SeedsUsed = 1;
		FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmVoidDungeonsFilm"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmVoidDungeons="), Film.Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
