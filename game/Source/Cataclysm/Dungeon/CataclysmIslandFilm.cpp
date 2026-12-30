// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemGlobals.h"
#include "Algo/AnyOf.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmIslandGround.h"
#include "Dungeon/CataclysmIslandPlan.h"
#include "Dungeon/CataclysmIslandTerrain.h"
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
 * `Cataclysm.IslandFilm <folder> <floor seed> <x> <y>` and `Cataclysm.IslandCost <folder> <floor seed>`: DEVELOPMENT ONLY. Both
 * open Demonic's lava islands of that seed, the film its last floor and the cost its first, and quit the game when they are done.
 *
 * WITH -1 -1 FOR THE CELL the film shows the AIR: the player stands at a river for five seconds, runs to the yard, fights, and stands still for four.
 *
 * THE FILM saves 30 pictures for each second of the game: the player runs from the cell <x> <y> to the yard, fights
 * there and goes on past the furnace to the shore with the fallen statue, seen by the game's own camera. STAGED IN THREE WAYS. The way
 * is cleared of creatures and those of the fight are put at the yard. A small creature dies of the first blow that reaches it and a
 * large one of the second, whatever a blow is worth on this floor. And a creature waits while two warnings lie on the ground.
 * NONE DIES WITHOUT A BLOW: what burns on takes much less at once than the blow before it and is not counted.
 *
 * THE COST says what the graphics card spends on a frame with everything drawn, without the ground, the shores, the roads and
 * the lava, without the large things, without the air, and with the ground and the lava in the engine's plain grey, which says
 * what their own look costs. The player stands still at the yard and then at a river, with creatures without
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
	/** The fight ends when the last of them is dead, and after this long at the latest. */
	constexpr int32 MostFightFrames = 10 * GameFramesASecond;
	constexpr int32 MostFramesOnward = 16 * GameFramesASecond;
	constexpr int32 FramesBeforeTheStatue = 5 * GameFramesASecond / 2;
	/** A small creature dies of one blow and a large one of this many. A blow takes at least this share of what the first one took. */
	constexpr int32 BlowsOfALargeOne = 2;
	constexpr float LeastOfABlow = 0.5f;
	constexpr int32 FramesASwing = 30;
	/** Cells of the way to the yard. At a second a cell. */
	constexpr int32 MostCellsToTheYard = 16;
	/** Who fights: of each kind so many. THE LARGE ONES FIRST, for they stand farthest from the camera, or they would hide the player. */
	struct FKind
	{
		const TCHAR* Named;
		int32 Many;
		bool bLarge;
	};
	const FKind WhoFights[] = {{TEXT("CorruptedSentinel"), 1, true}, {TEXT("Hellhound"), 3, false}, {TEXT("Imp"), 6, false}};
	/** No more warnings than this lie on the ground at a time: while they do, a creature that gives none waits. */
	constexpr int32 MostWarnings = 2;
	/** A creature is taken off the way when it is nearer than this. */
	constexpr double OffTheWayCm = 1900.0;
	constexpr double ReachCm = 230.0;
	/** The fight begins where a creature that has come to meet the player is as near as this, wherever that is. */
	constexpr double MetCm = 450.0;
	constexpr float Unkillable = 100000000.0f;

	/** Frames of one turn of the cost, the first of which are not counted, and how often each has its turn. */
	constexpr int32 FramesOfATurn = 240;
	constexpr int32 FramesNotCounted = 60;
	constexpr int32 TurnsEach = 6;
	const TCHAR* const Shown[] = {TEXT("everything"), TEXT("no ground, shores, roads or lava"), TEXT("no large things"), TEXT("no air"),
								   TEXT("ground, shores, roads and lava in the engine's plain grey")};
	constexpr int32 NoAir = 3;
	constexpr int32 InPlainGrey = 4;

	struct FFilm
	{
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		int32 Seed = 0;
		FIntPoint Start = FIntPoint::ZeroValue;
		bool bCost = false;
		bool bAir = false;
		double Began = 0.0;
		bool bOpened = false;
		bool bStaged = false;
		int32 Frame = 0;
		int32 FightBegan = INDEX_NONE;
		int32 FightEnded = INDEX_NONE;
		int32 Arrived = INDEX_NONE;
		/** What the log says of the fight: the most warnings at a time, how long a large creature stood between the camera and the player, the largest blow. */
		int32 MostWarningsSeen = 0;
		int32 FramesHidden = 0;
		float LargestBlow = 0.0f;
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
		double GameThread[2][UE_ARRAY_COUNT(Shown)] = {};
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

	/** The cell before which most of an open river lies, as the camera looks, and from which the walk to the yard is neither short nor long. */
	FIntPoint RiverOf(const FCataclysmFloorPlan& Plan)
	{
		constexpr int32 Least = 7;
		const FCataclysmIslandTerrain Land = FCataclysmIslandTerrain::Of(Plan, ACataclysmIslandGround::LavaBelowCm);
		const TArray<int32> Steps = CataclysmFloorDistancesFrom(Plan, YardOf(Plan));
		FIntPoint Best = Plan.Entrance;
		float Most = 0.0f;
		for (int32 Index = 0; Index < Plan.Islands.Cells.Num(); ++Index)
		{
			if (Steps[Index] < Least || Steps[Index] > MostCellsToTheYard || Plan.Islands.Cells[Index] == ECataclysmIslandCell::Road)
			{
				continue;
			}
			const FIntPoint Cell = Plan.CellAt(Index);
			const FVector Middle = ACataclysmOpenGround::FromTheMiddle(Plan, Cell.X + 0.5, Cell.Y + 0.5);
			float Open = 0.0f;
			// WHAT THE CAMERA SEES round somebody who stands there, in half metres, and not its last metre.
			for (int32 Y = -14; Y <= 14; ++Y)
			{
				for (int32 X = -6; X <= 12; ++X)
				{
					const FIntPoint At = Land.NearestTo(FVector2D(Middle) + FVector2D(X, Y) * FCataclysmIslandTerrain::StepCm);
					Open += Land.Stream[Land.IndexOf(At.X, At.Y)];
				}
			}
			// NOT ACROSS THE STAIRS: they would end the walk.
			const auto IsAtTheStairs = [&Plan](const FIntPoint& Step) { return (Step - Plan.Exit).SizeSquared() <= 4; };
			if (Open > Most && !WalkBetween(Plan, Cell, YardOf(Plan)).ContainsByPredicate(IsAtTheStairs))
			{
				Most = Open;
				Best = Cell;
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

	bool IsLarge(const ACataclysmEnemyCharacter& Enemy)
	{
		const FString Named = Enemy.GetClass()->GetName();
		return Algo::AnyOf(WhoFights, [&Named](const FKind& Kind) { return Kind.bLarge && Named.Contains(Kind.Named); });
	}

	/** Puts the player at the start, the fight's creatures at the yard, and takes the others off the way. */
	bool StageTheFilm(FFilm& Film, const ACataclysmDungeonFloor& Floor, ACataclysmPlayerCharacter& Player)
	{
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		const FIntPoint Yard = YardOf(Plan);
		if (Film.bAir)
		{
			Film.Start = RiverOf(Plan);
		}
		const FIntPoint Statue = FCataclysmIslandMaker::StatueShoreOf(Plan);
		const TArray<FIntPoint> Cells = Plan.IsFloor(Film.Start) ? WalkBetween(Plan, Film.Start, Yard) : TArray<FIntPoint>();
		const TArray<FIntPoint> After = Statue.X >= 0 ? WalkBetween(Plan, Yard, Statue) : TArray<FIntPoint>();
		if (Cells.Num() < 4 || After.Num() < 2 || Cells.Num() > MostCellsToTheYard + 1)
		{
			UE_LOG(LogCataclysm, Error, TEXT("ISLAND FILM: seed %d has no such run: %d cells to the yard, %d on to the statue"), Film.Seed, Cells.Num(),
				   After.Num());
			return false;
		}
		for (const FIntPoint& Cell : Cells)
		{
			Film.Way.Add(Floor.WorldOfCell(Cell));
		}
		// FROM THE BEGINNING, for the fight may end before the yard: the way on is taken up at its nearest place.
		Film.Onward = Film.Way;
		for (const FIntPoint& Cell : After)
		{
			Film.Onward.Add(Floor.WorldOfCell(Cell));
		}
		// AND TO THE EDGE, where one walks up to look at the statue.
		constexpr double TowardTheEdgeCm = 110.0;
		Film.Onward.Last().X += TowardTheEdgeCm;
		Player.TeleportTo(FVector(Film.Way[0].X, Film.Way[0].Y, Player.GetActorLocation().Z), (Film.Way[1] - Film.Way[0]).Rotation());

		const FVector Middle = Film.Way.Last();
		TArray<ACataclysmEnemyCharacter*> All;
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(Floor.GetWorld()); Enemy; ++Enemy)
		{
			All.Add(*Enemy);
		}
		// COMMON ONES FIRST: a rarer one brings effects of its own into the picture.
		All.Sort([&Middle](const ACataclysmEnemyCharacter& A, const ACataclysmEnemyCharacter& B)
		{
			return A.RarityStep != B.RarityStep
				? A.RarityStep < B.RarityStep
				: FVector::DistSquared2D(A.GetActorLocation(), Middle) < FVector::DistSquared2D(B.GetActorLocation(), Middle);
		});
		// WHERE THEY STAND: open cells two or three steps from the yard, the camera's side last, and none where the player comes from.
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
		int32 Placed = 0;
		FString Named;
		for (const FKind& Kind : WhoFights)
		{
			int32 Found = 0;
			for (ACataclysmEnemyCharacter* Enemy : All)
			{
				if (Found >= Kind.Many || Placed >= Room.Num())
				{
					break;
				}
				if (Enemy->IsBoss() || !Enemy->GetClass()->GetName().Contains(Kind.Named))
				{
					continue;
				}
				// EVERY THIRD PLACE, so that they do not stand in one row.
				const FVector To = Floor.WorldOfCell(Room[(Placed * 3 + Placed * 3 / Room.Num()) % Room.Num()]);
				Enemy->SetActorLocation(FVector(To.X, To.Y, Enemy->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
				FCataclysmSaveApply::MaximumsInto(*Enemy, Unkillable, 0.0f);
				FCataclysmSaveApply::VitalsInto(*Enemy, Unkillable, 0.0f, 0.0f);
				Film.Fighting.Add(Enemy);
				++Placed;
				++Found;
			}
			Named += FString::Printf(TEXT(" %s %d of %d"), Kind.Named, Found, Kind.Many);
		}
		int32 Taken = 0;
		for (ACataclysmEnemyCharacter* Enemy : All)
		{
			const FVector At = Enemy->GetActorLocation();
			const bool bNear = Film.Onward.ContainsByPredicate([&At](const FVector& Step) { return FVector::Dist2D(At, Step) < OffTheWayCm; });
			if (bNear && !Film.Fighting.Contains(Enemy))
			{
				Enemy->Destroy();
				++Taken;
			}
		}
		UE_LOG(LogCataclysm, Display, TEXT("ISLAND FILM: seed %d, %d cells to the yard, %d on to the statue; in the fight:%s; %d taken off the way"),
			   Film.Seed, Cells.Num(), After.Num(), *Named, Taken);
		return true;
	}

	/** Holds back who gives no warning while enough lie on the ground, and notes what the log says of the fight. */
	void KeepTheFightReadable(FFilm& Film, const ACataclysmPlayerCharacter& Player)
	{
		int32 Warnings = 0;
		for (TActorIterator<ACataclysmTelegraphMarker> Marker(Player.GetWorld()); Marker; ++Marker)
		{
			Warnings += Marker->IsHidden() ? 0 : 1;
		}
		Film.MostWarningsSeen = FMath::Max(Film.MostWarningsSeen, Warnings);
		bool bHidden = false;
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Held : Film.Fighting)
		{
			ACataclysmEnemyCharacter* const Enemy = Held.Get();
			if (!Enemy || UCataclysmSkillEffects::IsDead(Enemy))
			{
				continue;
			}
			if (ACataclysmEnemyController* const Brain = Cast<ACataclysmEnemyController>(Enemy->GetController()))
			{
				Brain->SetActorTickEnabled(Warnings < MostWarnings || Brain->WindingUpAbility != INDEX_NONE);
			}
			// BETWEEN THE CAMERA AND THE PLAYER, as the camera looks along +X.
			const FVector Off = Enemy->GetActorLocation() - Player.GetActorLocation();
			bHidden = bHidden || (IsLarge(*Enemy) && Off.X < -20.0 && Off.X > -260.0 && FMath::Abs(Off.Y) < 110.0);
		}
		Film.FramesHidden += bHidden ? 1 : 0;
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
				Film.LargestBlow = FMath::Max(Film.LargestBlow, Taken);
				Told.Z += 1.0f;
				if (Told.Z >= (IsLarge(*Enemy) ? BlowsOfALargeOne : 1))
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
		if (Film.bAir)
		{
			// NOBODY COMES while the player stands still: the air is to be seen then.
			const bool bQuiet = Seen < 5 * GameFramesASecond - GameFramesASecond / 2 || Film.FightEnded != INDEX_NONE;
			for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Held : Film.Fighting)
			{
				if (AController* const Brain = Held.IsValid() ? Held->GetController() : nullptr)
				{
					Brain->SetActorTickEnabled(!bQuiet);
					if (bQuiet)
					{
						Brain->StopMovement();
					}
				}
			}
		}
		if (Seen < (Film.bAir ? 5 * GameFramesASecond : GameFramesASecond / 2))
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
		if (Film.FightEnded == INDEX_NONE)
		{
			KeepTheFightReadable(Film, Player);
			FightAtTheYard(Film, Player, Controller, *Abilities);
			if (!Film.Fighting.IsEmpty() && Since < MostFightFrames)
			{
				return true;
			}
			Film.FightEnded = Film.Frame;
			EndAllSkills(Film, *Abilities);
			Controller.ForgetCursorForTest();
			UE_LOG(LogCataclysm, Display,
				   TEXT("ISLAND FILM: goes on at %.1f s, %d creatures dead of blows, %d left; at most %d warnings at a time, %d frames with a large one before "
						"the player, the largest blow took %.0f"),
				   static_cast<float>(Seen) / GameFramesASecond, Film.Killed, Film.Fighting.Num(), Film.MostWarningsSeen, Film.FramesHidden, Film.LargestBlow);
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
		if (Film.bAir)
		{
			return Film.Frame - Film.FightEnded < 4 * GameFramesASecond;
		}
		if (WalkAlong(Film, Film.Onward, Player) && Film.Arrived == INDEX_NONE)
		{
			Film.Arrived = Film.Frame;
			UE_LOG(LogCataclysm, Display, TEXT("ISLAND FILM: before the statue at %.1f s"), static_cast<float>(Seen) / GameFramesASecond);
		}
		const bool bTooLong = Film.Arrived == INDEX_NONE && Film.Frame - Film.FightEnded > MostFramesOnward;
		UE_CLOG(bTooLong, LogCataclysm, Error, TEXT("ISLAND FILM: the player is stuck before place %d of %d on the way to the statue"), Film.Next,
				Film.Onward.Num());
		return !bTooLong && (Film.Arrived == INDEX_NONE || Film.Frame - Film.Arrived < FramesBeforeTheStatue);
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
		SetControl(TEXT("Cataclysm.Air"), Hidden == NoAir ? TEXT("0") : TEXT("1"));
		TInlineComponentArray<UStaticMeshComponent*> Parts(&Ground);
		for (UStaticMeshComponent* Part : Parts)
		{
			if (Part == Ground.Edge || Part == Ground.Solids || Part->GetName().StartsWith(TEXT("Air")))
			{
				continue;
			}
			// `Piece_<kind>_<form>` is a drawn piece; a shore has no such name.
			TArray<FString> Words;
			Part->GetName().ParseIntoArray(Words, TEXT("_"));
			const int32 Kind = Words.Num() == 3 && Words[0] == TEXT("Piece") ? FCString::Atoi(*Words[1]) : 0;
			const bool bThing = Kind >= static_cast<int32>(ECataclysmIslandPiece::Furnace);
			Part->SetVisibility(Hidden == 0 || Hidden != (bThing ? 2 : 1));
			if (Hidden == InPlainGrey && !bThing)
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
			const FVector To = Floor.WorldOfCell(Film.Place == 0 ? YardOf(Plan) : RiverOf(Plan));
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
			Film.GameThread[Film.Place][Hidden] += Times->RawGameThreadTime;
			++Film.Counted[Film.Place][Hidden];
		}
		if (Film.Frame + 1 < FramesOfATurn * Ways * (TurnsEach + 1))
		{
			return true;
		}
		for (int32 Each = 0; Each < Ways; ++Each)
		{
			UE_LOG(LogCataclysm, Display, TEXT("ISLAND COST: %s, %s: %.3f ms on the graphics card, %.3f ms on the game thread, %d frames"),
				   Film.Place == 0 ? TEXT("yard") : TEXT("river"), Shown[Each],
				   Film.Milliseconds[Film.Place][Each] / FMath::Max(Film.Counted[Film.Place][Each], 1),
				   Film.GameThread[Film.Place][Each] / FMath::Max(Film.Counted[Film.Place][Each], 1), Film.Counted[Film.Place][Each]);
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
			// THE LAST FLOOR, where the statue lies. The same actor is that floor once the game mode has gone there.
			ACataclysmDungeonGameMode* const Mode = Film.bCost ? nullptr : ACataclysmDungeonGameMode::InWorld(World);
			if (!Film.bCost && (!Mode || !Mode->GoToFloor(Mode->EmpireDungeonFloors(), Player)))
			{
				UE_LOG(LogCataclysm, Error, TEXT("ISLAND FILM: no last floor was built"));
				return false;
			}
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
		if (!World || Args.Num() != (bCost ? 2 : 4) || !Args[1].IsNumeric())
		{
			Ar.Log(TEXT("Cataclysm.IslandFilm <folder> <floor seed> <x> <y of the cell it begins at>, Cataclysm.IslandCost <folder> <floor seed>. Nothing was started."));
			return;
		}
		const TSharedRef<FFilm> Film = MakeShared<FFilm>();
		Film->World = World;
		Film->Folder = Args[0];
		Film->Seed = FCString::Atoi(*Args[1]);
		Film->bCost = bCost;
		Film->Start = bCost ? FIntPoint::ZeroValue : FIntPoint(FCString::Atoi(*Args[2]), FCString::Atoi(*Args[3]));
		Film->bAir = !bCost && Film->Start.X < 0;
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
	TEXT("DEVELOPMENT ONLY. Film a run and a fight on Demonic's lava islands and quit the game: Cataclysm.IslandFilm <folder> <floor seed> <x> <y>. "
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
