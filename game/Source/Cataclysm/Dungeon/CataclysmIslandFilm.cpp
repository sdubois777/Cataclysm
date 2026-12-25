// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemGlobals.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmIslandGround.h"
#include "Dungeon/CataclysmIslandPlan.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Items/CataclysmItem.h"
#include "Materials/Material.h"
#include "Misc/App.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "UnrealClient.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `Cataclysm.IslandFilm <folder> <floor seed>` and `Cataclysm.IslandCost <folder> <floor seed>`: DEVELOPMENT ONLY. Both open
 * Demonic's lava islands on the first floor of that seed and quit the game when they are done.
 *
 * THE FILM saves 30 pictures for each second of the game: the player runs from the old road over an iron road to the yard,
 * fights there and goes on toward the stairs, seen by the game's own camera. STAGED IN TWO WAYS: the way is cleared of creatures so
 * that the run is not stopped, and a creature in the fight dies of the second blow that reaches it, whatever a blow is worth on this
 * floor. NONE DIES WITHOUT ONE: what burns on takes much less at once than the blow before it and is not counted.
 *
 * THE COST says what the graphics card spends on a frame with everything drawn, without the ground, the shores, the roads and
 * the lava, without the large things, without the smoke, and with the ground and the lava in the engine's plain grey, which says what their own look costs. The player stands still at the yard and then on the old road, with creatures without
 * a brain. The five take turns, so that a change in the machine's load falls on all of them. WHERE THE GROUND IS HIDDEN the
 * picture behind it is empty, so the difference is all of what it costs and not what it costs beside another floor.
 *
 * THEY THROW AWAY THE RUN IN PROGRESS, so start the game with a `-UserDir` of its own. They have no automated test: one is a
 * camera and the other a stopwatch.
 */
namespace CataclysmIslandFilm
{
	constexpr float MostSecondsToOpen = 120.0f;
	constexpr int32 GameFramesASecond = 60;
	constexpr int32 GameFramesAPicture = 2;
	constexpr int32 FramesToSettle = 120;
	constexpr int32 FightFrames = 8 * GameFramesASecond;
	constexpr int32 FramesOnward = 7 * GameFramesASecond;
	/** A creature dies of this many blows. A blow takes at least this share of what the first one took. */
	constexpr int32 BlowsADeath = 2;
	constexpr float LeastOfABlow = 0.5f;
	constexpr int32 FramesASwing = 30;
	/** Cells of the way from the old road to the yard. At a second a cell. */
	constexpr int32 MostCellsToTheYard = 13;
	constexpr int32 InTheFight = 12;
	/** A creature is taken off the way when it is nearer than this. */
	constexpr double OffTheWayCm = 1100.0;
	/** What fights at the yard stands within this of it. */
	constexpr double AtTheYardCm = 1400.0;
	constexpr double ReachCm = 230.0;
	/** The fight begins where a creature that has come to meet the player is as near as this, wherever that is. */
	constexpr double MetCm = 450.0;
	constexpr float Unkillable = 100000000.0f;

	/** Frames of one turn of the cost, the first of which are not counted, and how often each has its turn. */
	constexpr int32 FramesOfATurn = 240;
	constexpr int32 FramesNotCounted = 60;
	constexpr int32 TurnsEach = 6;
	const TCHAR* const Shown[] = {TEXT("everything"), TEXT("no ground, shores, roads or lava"), TEXT("no large things"), TEXT("no smoke"),
								   TEXT("ground, shores, roads and lava in the engine's plain grey")};
	constexpr int32 InPlainGrey = 4;

	struct FFilm
	{
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		int32 Seed = 0;
		bool bCost = false;
		double Began = 0.0;
		bool bOpened = false;
		bool bStaged = false;
		int32 Frame = 0;
		int32 FightBegan = INDEX_NONE;
		int32 Pictures = 0;
		TArray<FVector> Way;
		TArray<FVector> Onward;
		int32 Next = 0;
		TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Fighting;
		/** Of each: its health a frame ago, what the first blow took, and how many have reached it. */
		TMap<TWeakObjectPtr<ACataclysmEnemyCharacter>, FVector3f> Struck;
		int32 Killed = 0;
		TMap<ECataclysmAbilitySlot, bool> Down;
		int32 Place = 0;
		/** What each part of the ground wears, while the cost shows it in plain grey. HELD, or the engine might clear a look away meanwhile. */
		TMap<TWeakObjectPtr<UStaticMeshComponent>, TArray<TStrongObjectPtr<UMaterialInterface>>> Worn;
		double Milliseconds[2][UE_ARRAY_COUNT(Shown)] = {};
		int32 Counted[2][UE_ARRAY_COUNT(Shown)] = {};
	};

	void SetControl(const TCHAR* Name, const FString& Value)
	{
		if (IConsoleVariable* Control = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Control->Set(*Value, ECVF_SetByConsole);
			return;
		}
		UE_LOG(LogCataclysm, Error, TEXT("ISLAND FILM: there is no console variable %s"), Name);
	}

	/** The walk from one cell to another, a cell at a time, both ends included. Empty when there is none. */
	TArray<FIntPoint> WalkBetween(const FCataclysmFloorPlan& Plan, FIntPoint From, FIntPoint To)
	{
		const TArray<int32> Steps = CataclysmFloorDistancesFrom(Plan, To);
		TArray<FIntPoint> Walk;
		int32 Left = Plan.IndexOf(From) == INDEX_NONE ? INDEX_NONE : Steps[Plan.IndexOf(From)];
		for (FIntPoint At = From; Left >= 0; --Left)
		{
			Walk.Add(At);
			for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(0, 1), FIntPoint(0, -1), FIntPoint(-1, 0)})
			{
				const int32 Index = Plan.IndexOf(At + Step);
				if (Index != INDEX_NONE && Steps[Index] == Left - 1)
				{
					At += Step;
					break;
				}
			}
		}
		return Walk;
	}

	/** Where the player fights: before the furnace. */
	FIntPoint YardOf(const FCataclysmFloorPlan& Plan)
	{
		for (const FCataclysmIslandThing& Thing : Plan.Islands.Things)
		{
			if (Thing.Kind == ECataclysmIslandCell::Furnace)
			{
				return FIntPoint(Thing.Cells.Min.X - 2, Thing.Cells.Min.Y + 1);
			}
		}
		return Plan.Entrance;
	}

	/** The stone of the old road from which the walk to the yard is shortest. */
	FIntPoint OldRoadOf(const FCataclysmFloorPlan& Plan)
	{
		const TArray<int32> Steps = CataclysmFloorDistancesFrom(Plan, YardOf(Plan));
		FIntPoint Best = Plan.Entrance;
		int32 Fewest = TNumericLimits<int32>::Max();
		for (int32 Index = 0; Index < Plan.Islands.Cells.Num(); ++Index)
		{
			if (Plan.Islands.Cells[Index] == ECataclysmIslandCell::Cobble && Steps[Index] >= 0 && Steps[Index] < Fewest)
			{
				Fewest = Steps[Index];
				Best = Plan.CellAt(Index);
			}
		}
		return Best;
	}

	bool ArmThePlayer(ACataclysmPlayerCharacter& Player)
	{
		ACataclysmPlayerState* State = Player.GetPlayerState<ACataclysmPlayerState>();
		FString Refused;
		if (!State
			|| !State->ChooseAtCreation(UCataclysmWeaponSkills::LoadGeneratedTable(), UCataclysmItemModifiers::LoadBaseTable(),
										TEXT("Greataxe"), TEXT("Demonic"), Refused)
			|| !Player.ApplyCreationChoice())
		{
			UE_LOG(LogCataclysm, Error, TEXT("ISLAND FILM: no weapon in the hand: %s"), *Refused);
			return false;
		}
		return true;
	}

	/** Puts the player on the old road, the fight's creatures at the yard, and takes the others off the way. */
	bool StageTheFilm(FFilm& Film, const ACataclysmDungeonFloor& Floor, ACataclysmPlayerCharacter& Player)
	{
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		const FIntPoint Yard = YardOf(Plan);
		const TArray<FIntPoint> Cells = WalkBetween(Plan, OldRoadOf(Plan), Yard);
		const TArray<FIntPoint> After = WalkBetween(Plan, Yard, Plan.Exit);
		int32 Iron = 0;
		for (const FIntPoint& Cell : Cells)
		{
			Film.Way.Add(Floor.WorldOfCell(Cell));
			for (const FCataclysmIslandRoad& Road : Plan.Islands.Roads)
			{
				Iron += Road.bIron && Road.Cells.Contains(Cell) ? 1 : 0;
			}
		}
		// FROM THE BEGINNING, for the fight may end before the yard: the way on is taken up at its nearest place.
		Film.Onward = Film.Way;
		for (const FIntPoint& Cell : After)
		{
			Film.Onward.Add(Floor.WorldOfCell(Cell));
		}
		if (Cells.Num() < 2 || After.Num() < 2 || Cells.Num() > MostCellsToTheYard + 1 || Iron == 0)
		{
			UE_LOG(LogCataclysm, Error, TEXT("ISLAND FILM: seed %d has no such run: %d cells to the yard, %d on an iron road"), Film.Seed, Cells.Num(), Iron);
			return false;
		}
		Player.TeleportTo(FVector(Film.Way[0].X, Film.Way[0].Y, Player.GetActorLocation().Z), (Film.Way[1] - Film.Way[0]).Rotation());

		const FVector Middle = Film.Way.Last();
		TArray<ACataclysmEnemyCharacter*> All;
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(Floor.GetWorld()); Enemy; ++Enemy)
		{
			All.Add(*Enemy);
		}
		All.Sort([&Middle](const ACataclysmEnemyCharacter& A, const ACataclysmEnemyCharacter& B)
		{
			return FVector::DistSquared2D(A.GetActorLocation(), Middle) < FVector::DistSquared2D(B.GetActorLocation(), Middle);
		});
		// WHERE THOSE STAND WHO COME FROM FARTHER OFF: open cells two or three steps from the yard, the camera's side last.
		TArray<FIntPoint> Room;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			const FIntPoint Off = Cell - Yard;
			const int32 Far = FMath::Max(FMath::Abs(Off.X), FMath::Abs(Off.Y));
			if (Plan.IsFloor(Cell) && Far >= 2 && Far <= 3 && !Cells.Contains(Cell))
			{
				Room.Add(Cell);
			}
		}
		Room.StableSort([](const FIntPoint& A, const FIntPoint& B) { return A.X > B.X; });
		int32 Moved = 0;
		int32 Taken = 0;
		for (ACataclysmEnemyCharacter* Enemy : All)
		{
			const FVector At = Enemy->GetActorLocation();
			if (Film.Fighting.Num() < InTheFight && (FVector::Dist2D(At, Middle) < AtTheYardCm || Moved < Room.Num()))
			{
				if (FVector::Dist2D(At, Middle) >= AtTheYardCm)
				{
					const FVector To = Floor.WorldOfCell(Room[Moved++]);
					Enemy->SetActorLocation(FVector(To.X, To.Y, At.Z), false, nullptr, ETeleportType::TeleportPhysics);
				}
				FCataclysmSaveApply::MaximumsInto(*Enemy, Unkillable, 0.0f);
				FCataclysmSaveApply::VitalsInto(*Enemy, Unkillable, 0.0f, 0.0f);
				Film.Fighting.Add(Enemy);
				continue;
			}
			double Nearest = FVector::Dist2D(At, Middle);
			for (const TArray<FVector>* Path : {&Film.Way, &Film.Onward})
			{
				for (const FVector& Step : *Path)
				{
					Nearest = FMath::Min(Nearest, FVector::Dist2D(At, Step));
				}
			}
			if (Nearest < OffTheWayCm)
			{
				Enemy->Destroy();
				++Taken;
			}
		}
		UE_LOG(LogCataclysm, Display,
			   TEXT("ISLAND FILM: seed %d, %d cells to the yard, %d of them on iron, %d cells on to the stairs; %d creatures in the fight, "
					"%d of them moved there, %d taken off the way"),
			   Film.Seed, Cells.Num(), Iron, After.Num(), Film.Fighting.Num(), Moved, Taken);
		return true;
	}

	/** Walks along a line of places. Answers whether its end is reached. */
	bool WalkAlong(FFilm& Film, const TArray<FVector>& Line, ACataclysmPlayerCharacter& Player)
	{
		constexpr double NearEnoughCm = 120.0;
		while (Line.IsValidIndex(Film.Next) && FVector::Dist2D(Line[Film.Next], Player.GetActorLocation()) < NearEnoughCm)
		{
			++Film.Next;
		}
		if (!Line.IsValidIndex(Film.Next))
		{
			return true;
		}
		Player.AddMovementInput((Line[Film.Next] - Player.GetActorLocation()).GetSafeNormal2D());
		return false;
	}

	/** Counts the blows that reached each creature since the last frame, and lets those die that have had enough. */
	void LetTheStruckDie(FFilm& Film)
	{
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Held : Film.Fighting)
		{
			ACataclysmEnemyCharacter* const Enemy = Held.Get();
			const UAbilitySystemComponent* const Theirs = Enemy ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Enemy) : nullptr;
			if (!Theirs || UCataclysmSkillEffects::IsDead(Enemy))
			{
				continue;
			}
			const float Now = Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
			FVector3f& Told = Film.Struck.FindOrAdd(Held, FVector3f(Now, 0.0f, 0.0f));
			const float Taken = Told.X - Now;
			Told.X = Now;
			if (Taken > 0.0f && Taken >= Told.Y * LeastOfABlow)
			{
				Told.Y = FMath::Max(Told.Y, Taken);
				Told.Z += 1.0f;
				if (Told.Z >= BlowsADeath)
				{
					++Film.Killed;
					Enemy->HandleDeath();
				}
			}
		}
	}

	void FightAtTheYard(FFilm& Film, ACataclysmPlayerCharacter& Player, ACataclysmPlayerController& Controller,
						UCataclysmAbilitySystemComponent& Abilities)
	{
		const int32 Since = Film.Frame - Film.FightBegan;
		Film.Fighting.RemoveAll([](const TWeakObjectPtr<ACataclysmEnemyCharacter>& Held)
		{
			return !Held.IsValid() || UCataclysmSkillEffects::IsDead(Held.Get());
		});
		const FVector Here = Player.GetActorLocation();
		Film.Fighting.Sort([&Here](const TWeakObjectPtr<ACataclysmEnemyCharacter>& A, const TWeakObjectPtr<ACataclysmEnemyCharacter>& B)
		{
			return FVector::DistSquared2D(A->GetActorLocation(), Here) < FVector::DistSquared2D(B->GetActorLocation(), Here);
		});
		ACataclysmEnemyCharacter* const Target = Film.Fighting.IsEmpty() ? nullptr : Film.Fighting[0].Get();
		if (Target)
		{
			Controller.PointCursorForTest(Target, Target->GetActorLocation());
			if (FVector::Dist2D(Target->GetActorLocation(), Here) > ReachCm)
			{
				Player.AddMovementInput((Target->GetActorLocation() - Here).GetSafeNormal2D());
			}
			else if (Since % FramesASwing == 0)
			{
				Controller.TrySwingAtForTest(Target);
			}
		}
		// A SKILL A SECOND AND A HALF, one after the other, so that each is seen.
		constexpr int32 FramesASkill = 90;
		constexpr int32 FramesHeld = 40;
		const ECataclysmAbilitySlot Order[] = {ECataclysmAbilitySlot::Heavy, ECataclysmAbilitySlot::Special, ECataclysmAbilitySlot::Heavy,
											   ECataclysmAbilitySlot::Ultimate, ECataclysmAbilitySlot::Special};
		for (const ECataclysmAbilitySlot Slot : {ECataclysmAbilitySlot::Heavy, ECataclysmAbilitySlot::Special, ECataclysmAbilitySlot::Ultimate})
		{
			const bool bDown = Target && Order[(Since / FramesASkill) % UE_ARRAY_COUNT(Order)] == Slot && Since % FramesASkill < FramesHeld;
			bool& bWas = Film.Down.FindOrAdd(Slot, false);
			if (bDown && !bWas)
			{
				Abilities.AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Slot));
			}
			else if (!bDown && bWas)
			{
				Abilities.AbilityInputTagReleased(CataclysmAbilitySlots::Tag(Slot));
			}
			bWas = bDown;
		}
	}

	void EndAllSkills(FFilm& Film, UCataclysmAbilitySystemComponent& Abilities)
	{
		for (TPair<ECataclysmAbilitySlot, bool>& Held : Film.Down)
		{
			if (Held.Value)
			{
				Abilities.AbilityInputTagReleased(CataclysmAbilitySlots::Tag(Held.Key));
				Held.Value = false;
			}
		}
	}

	/** One frame of the film. Answers whether there is another. */
	bool FilmAFrame(FFilm& Film, ACataclysmPlayerCharacter& Player, ACataclysmPlayerController& Controller)
	{
		UCataclysmAbilitySystemComponent* const Abilities =
			Cast<UCataclysmAbilitySystemComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Player));
		if (!Abilities)
		{
			return false;
		}
		// THE PLAYER LIVES THROUGH IT whatever the creatures do.
		Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
										   Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
		Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(),
										   Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxManaAttribute()));
		const int32 Seen = Film.Frame - FramesToSettle;
		if (Seen >= 0 && Seen % GameFramesAPicture == 0)
		{
			FScreenshotRequest::RequestScreenshot(Film.Folder / FString::Printf(TEXT("%05d.png"), Film.Pictures++), /*bInShowUI=*/false,
												  /*bAddFilenameSuffix=*/false);
		}
		if (Seen < GameFramesASecond / 2)
		{
			return true;
		}
		if (Film.FightBegan == INDEX_NONE)
		{
			// THE LAST TWO CELLS ARE LEFT TO THE FIGHT: the creatures come to meet the player.
			WalkAlong(Film, Film.Way, Player);
			const FVector Here = Player.GetActorLocation();
			const bool bMet = Film.Fighting.ContainsByPredicate([&Here](const TWeakObjectPtr<ACataclysmEnemyCharacter>& Held)
			{
				return Held.IsValid() && FVector::Dist2D(Held->GetActorLocation(), Here) < MetCm;
			});
			if (bMet || Film.Next >= Film.Way.Num() - 2)
			{
				Film.FightBegan = Film.Frame;
				UE_LOG(LogCataclysm, Display, TEXT("ISLAND FILM: the fight begins at %.1f s"), static_cast<float>(Seen) / GameFramesASecond);
			}
			else if (Seen > (MostCellsToTheYard + 8) * GameFramesASecond)
			{
				UE_LOG(LogCataclysm, Error, TEXT("ISLAND FILM: the player is stuck before place %d of %d"), Film.Next, Film.Way.Num());
				return false;
			}
			return true;
		}
		LetTheStruckDie(Film);
		const int32 Since = Film.Frame - Film.FightBegan;
		if (Since < FightFrames)
		{
			FightAtTheYard(Film, Player, Controller, *Abilities);
			return true;
		}
		if (Since == FightFrames)
		{
			EndAllSkills(Film, *Abilities);
			Controller.ForgetCursorForTest();
			UE_LOG(LogCataclysm, Display, TEXT("ISLAND FILM: goes on at %.1f s, %d creatures dead of blows, %d left"),
				   static_cast<float>(Seen) / GameFramesASecond, Film.Killed, Film.Fighting.Num());
			// FROM WHERE THE FIGHT ENDED, not from where it began.
			Film.Next = 0;
			for (int32 Each = 0; Each < Film.Onward.Num(); ++Each)
			{
				if (FVector::DistSquared2D(Film.Onward[Each], Player.GetActorLocation())
					< FVector::DistSquared2D(Film.Onward[Film.Next], Player.GetActorLocation()))
				{
					Film.Next = Each;
				}
			}
		}
		WalkAlong(Film, Film.Onward, Player);
		return Since < FightFrames + FramesOnward;
	}

	/** Shows everything, or hides one part of what the place draws, or takes the ground's own look away. */
	void ShowPart(FFilm& Film, const ACataclysmOpenGround& Ground, int32 Hidden)
	{
		for (const auto& [Part, Looks] : Film.Worn)
		{
			for (int32 Slot = 0; Part.IsValid() && Slot < Looks.Num(); ++Slot)
			{
				Part->SetMaterial(Slot, Looks[Slot].Get());
			}
		}
		Film.Worn.Reset();
		TInlineComponentArray<UStaticMeshComponent*> Parts(&Ground);
		for (UStaticMeshComponent* Part : Parts)
		{
			if (Part == Ground.Edge || Part == Ground.Solids)
			{
				continue;
			}
			// `Piece_<kind>_<form>` is a drawn piece; a shore has no such name.
			TArray<FString> Words;
			Part->GetName().ParseIntoArray(Words, TEXT("_"));
			const int32 Kind = Words.Num() == 3 && Words[0] == TEXT("Piece") ? FCString::Atoi(*Words[1]) : 0;
			const bool bSmoke = Kind == static_cast<int32>(ECataclysmIslandPiece::Smoke);
			const bool bThing = !bSmoke && Kind >= static_cast<int32>(ECataclysmIslandPiece::Furnace);
			Part->SetVisibility(Hidden == 0 || Hidden != (bSmoke ? 3 : bThing ? 2 : 1));
			if (Hidden == InPlainGrey && !bSmoke && !bThing)
			{
				TArray<TStrongObjectPtr<UMaterialInterface>>& Looks = Film.Worn.Add(Part);
				for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
				{
					Looks.Emplace(Part->GetMaterial(Slot));
					Part->SetMaterial(Slot, UMaterial::GetDefaultMaterial(MD_Surface));
				}
			}
		}
	}

	/** One frame of the cost. Answers whether there is another. */
	bool CostAFrame(FFilm& Film, const ACataclysmDungeonFloor& Floor, ACataclysmPlayerCharacter& Player)
	{
		constexpr int32 Ways = UE_ARRAY_COUNT(Shown);
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(Floor.GetWorld()); Enemy; ++Enemy)
		{
			if (Enemy->GetController())
			{
				Enemy->DetachFromControllerPendingDestroy();
			}
		}
		const int32 Turn = Film.Frame / FramesOfATurn;
		const int32 At = Film.Frame % FramesOfATurn;
		const int32 Hidden = Turn % Ways;
		if (Film.Frame == 0)
		{
			const FVector To = Floor.WorldOfCell(Film.Place == 0 ? YardOf(Plan) : OldRoadOf(Plan));
			Player.TeleportTo(FVector(To.X, To.Y, Player.GetActorLocation().Z), FRotator::ZeroRotator);
			// THE TIMES ARE FILLED ONLY WHILE THE LINE THAT SHOWS THEM IS ON; this word turns it on once and off again.
			if (Film.Place == 0)
			{
				GEngine->Exec(Floor.GetWorld(), TEXT("stat unit"));
			}
		}
		if (At == 0 && Floor.OpenGround())
		{
			ShowPart(Film, *Floor.OpenGround(), Hidden);
		}
		// THE FIRST ROUND IS NOT COUNTED either: what is drawn for the first time costs more.
		const FStatUnitData* Times = GEngine->GameViewport ? GEngine->GameViewport->GetStatUnitData() : nullptr;
		if (Turn >= Ways && At >= FramesNotCounted && Times)
		{
			Film.Milliseconds[Film.Place][Hidden] += Times->RawGPUFrameTime[0];
			++Film.Counted[Film.Place][Hidden];
		}
		if (Film.Frame + 1 < FramesOfATurn * Ways * (TurnsEach + 1))
		{
			return true;
		}
		for (int32 Each = 0; Each < Ways; ++Each)
		{
			UE_LOG(LogCataclysm, Display, TEXT("ISLAND COST: %s, %s: %.3f ms on the graphics card, %d frames"),
				   Film.Place == 0 ? TEXT("yard") : TEXT("old road"), Shown[Each],
				   Film.Milliseconds[Film.Place][Each] / FMath::Max(Film.Counted[Film.Place][Each], 1), Film.Counted[Film.Place][Each]);
		}
		Film.Frame = -1;
		return ++Film.Place < 2;
	}

	/** One frame of either. Answers whether there is another. */
	bool StepOn(FFilm& Film)
	{
		UWorld* const World = Film.World.Get();
		ACataclysmPlayerController* const Controller = World ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
		ACataclysmPlayerCharacter* const Player = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
		const ACataclysmDungeonFloor* const Floor = World ? ACataclysmDungeonFloor::FindWithAnOpenEdge(World) : nullptr;
		if (!Player || !Film.bOpened || !Floor || Floor->GetPlan().Islands.IsEmpty())
		{
			if (!World || FPlatformTime::Seconds() - Film.Began > MostSecondsToOpen)
			{
				UE_LOG(LogCataclysm, Error, TEXT("ISLAND FILM: no such floor with a player on it; start it on /Game/Maps/L_Dungeon"));
				return false;
			}
			if (Player && !Film.bOpened)
			{
				Film.bOpened = true;
				UE_LOG(LogCataclysm, Display, TEXT("ISLAND FILM: %s"),
					   *FCataclysmOpenDungeon::OpenAPlace(World, ECataclysmDungeonPlace::LavaIslands, {TEXT("1"), FString::FromInt(Film.Seed), TEXT("yes")}));
			}
			return true;
		}
#if WITH_EDITOR
		if (Film.Frame < FramesToSettle && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
		{
			return true;
		}
#endif
		if (AHUD* const Painted = Controller->GetHUD())
		{
			Painted->bShowHUD = false;
		}
		if (!Film.bStaged)
		{
			Film.bStaged = true;
			if (!Film.bCost && (!ArmThePlayer(*Player) || !StageTheFilm(Film, *Floor, *Player)))
			{
				return false;
			}
		}
		const bool bMore = Film.bCost ? CostAFrame(Film, *Floor, *Player) : FilmAFrame(Film, *Player, *Controller);
		++Film.Frame;
		return bMore;
	}

	void Begin(bool bCost, const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (!World || Args.Num() != 2 || !Args[1].IsNumeric())
		{
			Ar.Log(TEXT("Cataclysm.IslandFilm|IslandCost <folder> <floor seed>. Nothing was started."));
			return;
		}
		const TSharedRef<FFilm> Film = MakeShared<FFilm>();
		Film->World = World;
		Film->Folder = Args[0];
		Film->Seed = FCString::Atoi(*Args[1]);
		Film->bCost = bCost;
		Film->Began = FPlatformTime::Seconds();
		// THE FLOOR'S OWN SEED, so that the floor is the one drawn outside the engine.
		SetControl(TEXT("Cataclysm.DungeonSeed"), Args[1]);
		if (bCost)
		{
			SetControl(TEXT("r.VSync"), TEXT("0"));
			SetControl(TEXT("t.MaxFPS"), TEXT("0"));
		}
		else
		{
			// A FILM IS THE GAME'S TIME and not the machine's: every frame is a sixtieth, however long its picture takes to write.
			FApp::SetFixedDeltaTime(1.0 / GameFramesASecond);
			FApp::SetUseFixedTimeStep(true);
		}
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Film](float)
		{
			if (StepOn(*Film))
			{
				return true;
			}
			UE_LOG(LogCataclysm, Display, TEXT("ISLAND FILM: ended with %d pictures"), Film->Pictures);
			FPlatformMisc::RequestExit(/*Force=*/false);
			return false;
		}));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmIslandFilmCommand(
	TEXT("Cataclysm.IslandFilm"),
	TEXT("DEVELOPMENT ONLY. Film a run and a fight on Demonic's lava islands and quit the game: Cataclysm.IslandFilm <folder> <floor seed>. "
		 "IT THROWS AWAY THE RUN IN PROGRESS."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar) { CataclysmIslandFilm::Begin(false, Args, World, Ar); }));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmIslandCostCommand(
	TEXT("Cataclysm.IslandCost"),
	TEXT("DEVELOPMENT ONLY. Say in the log what the ground, the lava and the large things of Demonic's lava islands cost the graphics card, "
		 "and quit the game: Cataclysm.IslandCost <folder> <floor seed>. IT THROWS AWAY THE RUN IN PROGRESS."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar) { CataclysmIslandFilm::Begin(true, Args, World, Ar); }));

#endif // !UE_BUILD_SHIPPING
