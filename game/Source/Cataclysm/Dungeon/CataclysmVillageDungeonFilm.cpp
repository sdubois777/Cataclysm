// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemGlobals.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Dungeon/CataclysmVillageFile.h"
#include "Dungeon/CataclysmVillagePlan.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Items/CataclysmItem.h"
#include "Misc/App.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `Cataclysm.VillageDungeonFilm <folder> <seed> [village|town|field]`: DEVELOPMENT ONLY. Opens a dungeon of Death whose floors are its
 * silent village, with `town` one of the Void whose floors are its floating town, or with `field` one of War whose floors are its
 * battlefield, and quits the game when it is done. Written after `CataclysmIslandFilm.cpp`, the lava islands' film.
 *
 * FOUR PICTURES FROM ABOVE first, `above_1.png` to `above_4.png`: the dungeon's first four floors, each seen straight down from
 * 300 m, and `boss.png`: the last floor from the game's own camera, the player in its boss's place. THEN THE FILM, 30 pictures for
 * each second of the game into `<folder>/walk`: the player arrives on floor 1, runs the shortest way to the stairs, fights a
 * group a third of the way along and another at two thirds, and the floor's boss where one guards the stairs, which dies of the sixth
 * blow, takes the stairs and runs a few steps on floor 2. THEN THE COST: what a frame costs the graphics card and the game thread
 * while the player stands among creatures on floor 2, for the lava islands' numbers of the same turn (`Cataclysm.IslandCost`).
 *
 * STAGED AS THE LAVA ISLANDS' FILM IS. The creatures of each fight are put at its place and the others near the way are taken
 * away; a common creature dies of the first blow that reaches it and a rarer one of the second, whatever a blow is worth on this
 * floor; and the player lives through it. THE DUNGEON'S SEED IS THE FIRST FROM <seed> ON whose first floor has a way of 34 cells
 * at most, 46 in the town, where no way is shorter than 41, and 57 on the battlefield, where none is shorter than 55 and a fight is
 * ended after 6 seconds rather than 9, so that the film is about a minute. There the way leads over every trench, by ways no
 * barricade closes, and the creatures of one fight are one squad. WHERE THE STAIRS ARE SEALED by one of
 * the dungeon's own rows the log says by which, and the film goes down without them.
 *
 * IT THROWS AWAY THE RUN IN PROGRESS, so start the game with a `-UserDir` of its own. No automated test: it is a camera.
 */
namespace CataclysmVillageDungeonFilm
{
	constexpr float MostSecondsToOpen = 180.0f;
	constexpr int32 GameFramesASecond = 60;
	constexpr int32 GameFramesAPicture = 2;
	constexpr int32 FloorsFromAbove = 4;
	constexpr int32 FramesBeforeAPictureFromAbove = 150;
	constexpr int32 FramesAfterAPictureFromAbove = 45;
	constexpr double AboveCm = 30000.0;
	constexpr int32 MostCellsOfTheWay = 34;
	constexpr int32 MostCellsOfTheWayInTown = 46;
	constexpr int32 MostCellsOfTheWayOnTheField = 57;
	constexpr int32 SeedsTried = 60;
	constexpr int32 SeedsTriedInTown = 200;
	constexpr int32 Fights = 3;
	constexpr int32 TheBosss = 2;
	constexpr int32 BlowsForABoss = 6;
	constexpr int32 FramesBeforeTheBosssPicture = 150;
	constexpr int32 MostFightFrames = 9 * GameFramesASecond;
	constexpr int32 MostFightFramesOnTheField = 6 * GameFramesASecond;
	/** Two numbers no squad of a floor has, so that whoever is put at a fight is one squad and walks back to none. */
	constexpr int32 SquadsOfTheFilm = 90001;
	constexpr int32 FramesASwing = 30;
	constexpr int32 InAFight = 6;
	constexpr double OffTheWayCm = 1700.0;
	constexpr double ReachCm = 230.0;
	constexpr double MetCm = 500.0;
	constexpr float Unkillable = 100000000.0f;
	constexpr int32 FramesOnTheNextFloor = 5 * GameFramesASecond;
	constexpr int32 MostFramesOfTheFilm = 110 * GameFramesASecond;
	constexpr int32 CostFrames = 420;
	constexpr int32 CostFramesNotCounted = 120;

	enum class EPart : uint8
	{
		Above,
		TheLastFloor,
		Walk,
		NextFloor,
		Cost,
	};

	struct FFilm
	{
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		ECataclysmDungeonPlace Place = ECataclysmDungeonPlace::DeathVillage;
		int32 Seed = 0;
		double Began = 0.0;
		bool bOpened = false;
		bool bArmed = false;
		EPart Part = EPart::Above;
		/** Frames since the part began, and since the film's first picture. */
		int32 Frame = 0;
		int32 Seen = 0;
		int32 Pictures = 0;
		int32 FloorAbove = 1;
		int32 FloorsThere = 0;
		TWeakObjectPtr<ACameraActor> Above;
		/** The way on floor 1, the places of the fights on it, and which comes next. The third is the boss's, where one guards the stairs. */
		TArray<FVector> Way;
		int32 Next = 0;
		int32 FightAt[Fights] = {INDEX_NONE, INDEX_NONE, INDEX_NONE};
		TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Groups[Fights];
		int32 Fight = 0;
		int32 FightBegan = INDEX_NONE;
		TMap<TWeakObjectPtr<ACataclysmEnemyCharacter>, FVector3f> Struck;
		int32 Killed = 0;
		TMap<ECataclysmAbilitySlot, bool> Down;
		int32 AtTheStairs = INDEX_NONE;
		bool bWentDownWithoutTheStairs = false;
		double Milliseconds = 0.0;
		double GameThread = 0.0;
		int32 Counted = 0;
	};

	void SetControl(const TCHAR* Name, const FString& Value)
	{
		if (IConsoleVariable* Control = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Control->Set(*Value, ECVF_SetByConsole);
			return;
		}
		UE_LOG(LogCataclysm, Error, TEXT("DUNGEON FILM: there is no console variable %s"), Name);
	}

	/** The walk from one cell to another, a cell at a time, both ends included. Empty when there is none. */
	TArray<FIntPoint> WalkBetween(const FCataclysmFloorPlan& Plan, FIntPoint From, FIntPoint To)
	{
		// ROUND WHAT STANDS ON A TOWN'S OPEN GROUND, which the plan has as ground.
		FCataclysmFloorPlan Open = Plan;
		for (const FIntPoint& Cell : Plan.TakenCells)
		{
			Open.Fill(Cell);
		}
		const TArray<int32> Steps = CataclysmFloorDistancesFrom(Open, To);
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

	ECataclysmFloorLayout LayoutOf(ECataclysmDungeonPlace Place)
	{
		return Place == ECataclysmDungeonPlace::VoidTown ? ECataclysmFloorLayout::VoidTown
			: Place == ECataclysmDungeonPlace::WarField	 ? ECataclysmFloorLayout::WarField
														 : ECataclysmFloorLayout::DeathVillage;
	}

	/** Which floor it is, for the log. */
	FString NameOf(const FCataclysmFloorPlan& Plan)
	{
		if (!Plan.Field.IsEmpty())
		{
			return FString::Printf(TEXT("a battlefield of %d walked cells with %d trenches%s"), Plan.FloorCount(), Plan.Field.Trenches.Num(),
								   Plan.Field.HasSword() ? TEXT(" and the great sword") : TEXT(""));
		}
		return Plan.Town.IsEmpty() ? FString::Printf(TEXT("%s turned %d quarters"), *Plan.Village.File, Plan.Village.Quarters)
								   : FString::Printf(TEXT("a town (%s) of %d walked cells"), CataclysmTownOutlineName(Plan.Town.Outline), Plan.FloorCount());
	}

	/** Whether nothing stands on the middle of this walked cell. */
	bool IsFree(const FCataclysmFloorPlan& Plan, FIntPoint Cell)
	{
		const int32 Index = Plan.IndexOf(Cell);
		return Plan.IsFloor(Cell) && !Plan.BarredCells.Contains(Cell)
			&& (Plan.Village.IsEmpty() || (Plan.Village.Cells.IsValidIndex(Index) && Plan.Village.Cells[Index] == ECataclysmVillageCell::Ground));
	}

	/** The first seed from `From` on whose first floor is such a place with a short way to its stairs; the shortest way's when none is short enough. */
	int32 SeedWithAShortWay(ECataclysmDungeonPlace Place, int32 From)
	{
		const bool bTown = Place == ECataclysmDungeonPlace::VoidTown;
		const int32 Most = bTown ? MostCellsOfTheWayInTown
			: Place == ECataclysmDungeonPlace::WarField ? MostCellsOfTheWayOnTheField : MostCellsOfTheWay;
		int32 Best = From;
		int32 Shortest = MAX_int32;
		for (int32 Seed = From; Seed < From + (bTown ? SeedsTriedInTown : SeedsTried); ++Seed)
		{
			FCataclysmFloorRequest Request;
			Request.DungeonSeed = Seed;
			Request.FloorNumber = 1;
			Request.Layout = LayoutOf(Place);
			const FCataclysmFloorPlan Plan = FCataclysmFloorGenerator::Generate(Request);
			const int32 Cells = Plan.Layout == Request.Layout ? WalkBetween(Plan, Plan.Entrance, Plan.Exit).Num() : 0;
			if (Cells >= 20 && Cells < Shortest)
			{
				Best = Seed;
				Shortest = Cells;
				if (Cells <= Most)
				{
					break;
				}
			}
		}
		return Best;
	}

	bool ArmThePlayer(ACataclysmPlayerCharacter& Player)
	{
		ACataclysmPlayerState* State = Player.GetPlayerState<ACataclysmPlayerState>();
		FString Refused;
		if (!State
			|| !State->ChooseAtCreation(UCataclysmWeaponSkills::LoadGeneratedTable(), UCataclysmItemModifiers::LoadBaseTable(), TEXT("Greataxe"),
										TEXT("Demonic"), Refused)
			|| !Player.ApplyCreationChoice())
		{
			UE_LOG(LogCataclysm, Error, TEXT("DUNGEON FILM: no weapon in the hand: %s"), *Refused);
			return false;
		}
		return true;
	}

	/** The way on the floor, two groups put at a third and at two thirds of it, and the others near it taken away. */
	bool StageTheWalk(FFilm& Film, const ACataclysmDungeonGameMode& Mode, const ACataclysmDungeonFloor& Floor, ACataclysmPlayerCharacter& Player)
	{
		// WITHOUT WHAT A RULE OF THE DUNGEON CLOSED: Siege Lines' barricades stand in two of the three ways over every trench.
		FCataclysmFloorPlan Plan = Floor.GetPlan();
		for (const FIntPoint& Closed : Floor.BlockedCells())
		{
			Plan.Fill(Closed);
		}
		const TArray<FIntPoint> Cells = WalkBetween(Plan, Plan.Entrance, Plan.Exit);
		if (Cells.Num() < 12)
		{
			UE_LOG(LogCataclysm, Error, TEXT("DUNGEON FILM: the floor has no way from its start to its stairs (%d cells)"), Cells.Num());
			return false;
		}
		Film.Way.Reset();
		for (const FIntPoint& Cell : Cells)
		{
			Film.Way.Add(Floor.WorldOfCell(Cell));
		}
		Film.Next = 0;
		Film.FightAt[0] = Cells.Num() / 3;
		Film.FightAt[1] = Cells.Num() * 2 / 3;
		Player.TeleportTo(FVector(Film.Way[0].X, Film.Way[0].Y, Player.GetActorLocation().Z), (Film.Way[1] - Film.Way[0]).Rotation());

		TArray<ACataclysmEnemyCharacter*> All;
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(Floor.GetWorld()); Enemy; ++Enemy)
		{
			if (!Enemy->IsBoss() && !UCataclysmSkillEffects::IsDead(*Enemy))
			{
				All.Add(*Enemy);
			}
		}
		int32 Placed[2] = {0, 0};
		for (int32 Fight = 0; Fight < 2; ++Fight)
		{
			const FIntPoint Middle = Cells[Film.FightAt[Fight]];
			const FVector At = Floor.WorldOfCell(Middle);
			// COMMON ONES FIRST, the nearest of them: a rarer one brings effects of its own into the picture.
			All.Sort([&At](const ACataclysmEnemyCharacter& A, const ACataclysmEnemyCharacter& B)
			{
				return A.RarityStep != B.RarityStep ? A.RarityStep < B.RarityStep
													: FVector::DistSquared2D(A.GetActorLocation(), At) < FVector::DistSquared2D(B.GetActorLocation(), At);
			});
			// WHERE THEY STAND: free cells one to three steps from the place, beyond it first, and none on the way the player comes by.
			// NOR ACROSS A TRENCH: whoever stands there has the way round to walk before it is met.
			const TArray<int32> Steps = CataclysmFloorDistancesFrom(Plan, Middle);
			TArray<FIntPoint> Room;
			for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
			{
				const FIntPoint Cell = Plan.CellAt(Index);
				const FIntPoint Off = Cell - Middle;
				const int32 Far = FMath::Max(FMath::Abs(Off.X), FMath::Abs(Off.Y));
				const int32 OnTheWay = Cells.IndexOfByKey(Cell);
				if (IsFree(Plan, Cell) && Far >= 1 && Far <= 3 && (Plan.Field.IsEmpty() || (Steps[Index] >= 0 && Steps[Index] <= 6)) && (OnTheWay == INDEX_NONE || OnTheWay > Film.FightAt[Fight]))
				{
					Room.Add(Cell);
				}
			}
			const FIntPoint Ahead = Cells[FMath::Min(Film.FightAt[Fight] + 3, Cells.Num() - 1)];
			Room.StableSort([&Ahead](const FIntPoint& A, const FIntPoint& B) { return (A - Ahead).SizeSquared() < (B - Ahead).SizeSquared(); });
			for (int32 Each = 0; Each < All.Num() && Placed[Fight] < InAFight && Placed[Fight] < Room.Num(); ++Each)
			{
				ACataclysmEnemyCharacter* const Enemy = All[Each];
				if (Film.Groups[0].Contains(Enemy))
				{
					continue;
				}
				const FVector To = Floor.WorldOfCell(Room[Placed[Fight]]);
				Enemy->SetActorLocation(FVector(To.X, To.Y, Enemy->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
				FCataclysmSaveApply::MaximumsInto(*Enemy, Unkillable, 0.0f);
				FCataclysmSaveApply::VitalsInto(*Enemy, Unkillable, 0.0f, 0.0f);
				Film.Groups[Fight].Add(Enemy);
				if (!Plan.Field.IsEmpty())
				{
					Enemy->PackGroup = SquadsOfTheFilm + Fight;
				}
				++Placed[Fight];
			}
		}
		// AND THE BOSS, where one guards the stairs: it is fought where it stands.
		ACataclysmEnemyCharacter* const Boss = Mode.FloorBossNow();
		if (Boss)
		{
			FCataclysmSaveApply::MaximumsInto(*Boss, Unkillable, 0.0f);
			FCataclysmSaveApply::VitalsInto(*Boss, Unkillable, 0.0f, 0.0f);
			Film.Groups[TheBosss].Add(Boss);
			Film.FightAt[TheBosss] = Cells.Num() - 1;
		}
		int32 Taken = 0;
		for (ACataclysmEnemyCharacter* Enemy : All)
		{
			const FVector At = Enemy->GetActorLocation();
			const bool bNear = Film.Way.ContainsByPredicate([&At](const FVector& Step) { return FVector::Dist2D(At, Step) < OffTheWayCm; });
			if (bNear && !Film.Groups[0].Contains(Enemy) && !Film.Groups[1].Contains(Enemy))
			{
				Enemy->Destroy();
				++Taken;
			}
		}
		UE_LOG(LogCataclysm, Display,
			   TEXT("DUNGEON FILM: floor 1 is %s, %d creatures on it; the way has %d cells; %d and %d creatures in the two fights; %d taken off the way; %s"),
			   *NameOf(Plan), All.Num(), Cells.Num(), Placed[0], Placed[1], Taken, Boss ? TEXT("a boss guards the stairs") : TEXT("no boss guards the stairs"));
		return Placed[0] > 0 && Placed[1] > 0;
	}

	/** Walks along the way. Answers whether its end is reached. */
	bool WalkAlong(FFilm& Film, ACataclysmPlayerCharacter& Player)
	{
		constexpr double NearEnoughCm = 120.0;
		while (Film.Way.IsValidIndex(Film.Next) && FVector::Dist2D(Film.Way[Film.Next], Player.GetActorLocation()) < NearEnoughCm)
		{
			++Film.Next;
		}
		if (!Film.Way.IsValidIndex(Film.Next))
		{
			return true;
		}
		Player.AddMovementInput((Film.Way[Film.Next] - Player.GetActorLocation()).GetSafeNormal2D());
		return false;
	}

	/**
	 * Puts the walk from where the player stands to place `Next` of the way in front of the rest of it, ROUND WHAT STANDS BETWEEN. A fight ends anywhere beside the way, and the straight line back to it can go
	 * through a heap or a well: the walker then stood against it for ever (the packaged town, 2027-01-01).
	 */
	void ComeBackToTheWay(FFilm& Film, const ACataclysmDungeonFloor& Floor, const ACataclysmPlayerCharacter& Player)
	{
		if (!Film.Way.IsValidIndex(Film.Next))
		{
			return;
		}
		// FROM THE NEAREST CELL ON WHICH NOTHING STANDS: the player may stand at the edge of a cell that something has.
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		const FVector Here = Player.GetActorLocation();
		const FIntPoint Own = Floor.CellOfWorld(Here);
		FIntPoint From = Own;
		double Nearest = TNumericLimits<double>::Max();
		for (int32 Across = -1; Across <= 1; ++Across)
		{
			for (int32 Along = -1; Along <= 1; ++Along)
			{
				const FIntPoint Cell = Own + FIntPoint(Across, Along);
				const double Far = FVector::DistSquared2D(Floor.WorldOfCell(Cell), Here);
				if (Plan.IsFloor(Cell) && !Plan.TakenCells.Contains(Cell) && Far < Nearest)
				{
					From = Cell;
					Nearest = Far;
				}
			}
		}
		TArray<FVector> Round;
		for (const FIntPoint& Cell : WalkBetween(Plan, From, Floor.CellOfWorld(Film.Way[Film.Next])))
		{
			Round.Add(Floor.WorldOfCell(Cell));
		}
		if (Round.Num() < 2)
		{
			return;
		}
		// ITS LAST PLACE IS THE WAY'S OWN. The fights still to come lie as many places further on.
		Round.Pop();
		Film.Way.Insert(Round, Film.Next);
		for (int32 Each = Film.Fight; Each < Fights; ++Each)
		{
			if (Film.FightAt[Each] != INDEX_NONE && Film.FightAt[Each] >= Film.Next)
			{
				Film.FightAt[Each] += Round.Num();
			}
		}
	}

	/** Counts the blows that reached each creature since the last frame, and lets those die that have had enough. */
	void LetTheStruckDie(FFilm& Film, TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>>& Fighting)
	{
		constexpr float LeastOfABlow = 0.5f;
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Held : Fighting)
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
				if (Told.Z >= (Film.Fight == TheBosss ? BlowsForABoss : Enemy->RarityStep > 0 ? 2 : 1))
				{
					++Film.Killed;
					Enemy->HandleDeath();
				}
			}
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

	/** One frame of a fight. */
	void FightOn(FFilm& Film, TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>>& Fighting, ACataclysmPlayerCharacter& Player,
				 ACataclysmPlayerController& Controller, UCataclysmAbilitySystemComponent& Abilities)
	{
		const int32 Since = Film.Frame - Film.FightBegan;
		Fighting.RemoveAll([](const TWeakObjectPtr<ACataclysmEnemyCharacter>& Held) { return !Held.IsValid() || UCataclysmSkillEffects::IsDead(Held.Get()); });
		const FVector Here = Player.GetActorLocation();
		Fighting.Sort([&Here](const TWeakObjectPtr<ACataclysmEnemyCharacter>& A, const TWeakObjectPtr<ACataclysmEnemyCharacter>& B)
		{
			return FVector::DistSquared2D(A->GetActorLocation(), Here) < FVector::DistSquared2D(B->GetActorLocation(), Here);
		});
		ACataclysmEnemyCharacter* const Target = Fighting.IsEmpty() ? nullptr : Fighting[0].Get();
		if (Target)
		{
			Controller.PointCursorForTest(Target, Target->GetActorLocation());
			// TO ITS EDGE: a floor's boss is wider than the reach to its middle.
			constexpr double OrdinaryRadiusCm = 45.0;
			if (FVector::Dist2D(Target->GetActorLocation(), Here) > ReachCm + FMath::Max(0.0, Target->GetSimpleCollisionRadius() - OrdinaryRadiusCm))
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

	/** The pictures from above. Answers whether the part goes on. */
	bool AboveAFrame(FFilm& Film, UWorld& World, ACataclysmDungeonGameMode& Mode, const ACataclysmDungeonFloor& Floor, ACataclysmPlayerCharacter& Player,
					 ACataclysmPlayerController& Controller)
	{
		if (Film.Frame == 0)
		{
			if (Film.FloorAbove > 1 && !Mode.GoToFloor(Film.FloorAbove, &Player))
			{
				UE_LOG(LogCataclysm, Error, TEXT("DUNGEON FILM: floor %d was not built"), Film.FloorAbove);
				return false;
			}
			const FVector From = Floor.GetActorLocation() + FVector(0.0, 0.0, AboveCm);
			if (!Film.Above.IsValid())
			{
				Film.Above = World.SpawnActor<ACameraActor>(From, FRotator(-90.0, 0.0, 0.0));
			}
			if (ACameraActor* const Camera = Film.Above.Get())
			{
				// THE WHOLE FLOOR in the picture, with a tenth to spare. Its `Width` runs up the picture and its `Height` across.
				const FIntPoint Size = GEngine->GameViewport->Viewport->GetSizeXY();
				const double Cells = FMath::Max<double>(Floor.GetPlan().Width, Floor.GetPlan().Height * static_cast<double>(Size.Y) / FMath::Max(Size.X, 1));
				const double High = Cells * FCataclysmFloorGenerator::CellSizeCm * 0.55 / AboveCm;
				Camera->SetActorLocationAndRotation(From, FRotator(-90.0, 0.0, 0.0));
				Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
				Camera->GetCameraComponent()->SetFieldOfView(static_cast<float>(2.0 * FMath::RadiansToDegrees(FMath::Atan(High * Size.X / FMath::Max(Size.Y, 1)))));
				Controller.SetViewTarget(Camera);
			}
			const FCataclysmFloorPlan& Plan = Floor.GetPlan();
			int32 Creatures = 0;
			for (TActorIterator<ACataclysmEnemyCharacter> Enemy(&World); Enemy; ++Enemy)
			{
				++Creatures;
			}
			UE_LOG(LogCataclysm, Display, TEXT("DUNGEON FILM: floor %d of %d from above is %s (%s), %d creatures"), Film.FloorAbove,
				   Film.FloorsThere, *NameOf(Plan), CataclysmFloorLayoutName(Plan.Layout), Creatures);
		}
#if WITH_EDITOR
		if (Film.Frame < FramesBeforeAPictureFromAbove && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
		{
			Film.Frame = 1;
			return true;
		}
#endif
		if (Film.Frame == FramesBeforeAPictureFromAbove)
		{
			FScreenshotRequest::RequestScreenshot(Film.Folder / FString::Printf(TEXT("above_%d.png"), Film.FloorAbove), /*bInShowUI=*/false,
												  /*bAddFilenameSuffix=*/false);
		}
		if (Film.Frame < FramesBeforeAPictureFromAbove + FramesAfterAPictureFromAbove)
		{
			return true;
		}
		Film.Frame = -1;
		if (++Film.FloorAbove <= FMath::Min(FloorsFromAbove, Film.FloorsThere))
		{
			return true;
		}
		Controller.SetViewTarget(&Player);
		Film.Part = EPart::TheLastFloor;
		return true;
	}

	/** The last floor and its boss from the game's own camera, and then back to the first. Answers whether the film goes on. */
	bool LastFloorAFrame(FFilm& Film, ACataclysmDungeonGameMode& Mode, const ACataclysmDungeonFloor& Floor, ACataclysmPlayerCharacter& Player)
	{
		if (Film.Frame == 0)
		{
			if (!Mode.GoToFloor(Film.FloorsThere, &Player))
			{
				UE_LOG(LogCataclysm, Error, TEXT("DUNGEON FILM: the last floor was not built"));
				return false;
			}
			const FCataclysmFloorPlan& Plan = Floor.GetPlan();
			// THREE CELLS FROM THE BOSS, in its room and where nothing stands.
			FIntPoint At = Plan.Exit;
			int32 Off = MAX_int32;
			for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
			{
				const FIntPoint Cell = Plan.CellAt(Index);
				const int32 Wrong = FMath::Abs((Cell - Plan.BossSpot).SizeSquared() - 9);
				if (IsFree(Plan, Cell) && Plan.IsInBossRoom(Cell) && Wrong < Off)
				{
					At = Cell;
					Off = Wrong;
				}
			}
			const FVector To = Floor.WorldOfCell(At);
			Player.TeleportTo(FVector(To.X, To.Y, Player.GetActorLocation().Z), (Floor.ExitWorld() - To).GetSafeNormal2D().Rotation());
			const ACataclysmEnemyCharacter* const Boss = Mode.FloorBossNow();
			UE_LOG(LogCataclysm, Display, TEXT("DUNGEON FILM: the last floor, %d, is %s; its boss's place is %d by %d cells; %s"), Film.FloorsThere, *NameOf(Plan),
				   Plan.BossRoom.Width(), Plan.BossRoom.Height(), Boss ? *Boss->GetClass()->GetName() : TEXT("NO BOSS STANDS THERE"));
		}
#if WITH_EDITOR
		if (Film.Frame < FramesBeforeTheBosssPicture && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
		{
			Film.Frame = 1;
			return true;
		}
#endif
		if (Film.Frame == FramesBeforeTheBosssPicture)
		{
			FScreenshotRequest::RequestScreenshot(Film.Folder / TEXT("boss.png"), /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
		}
		if (Film.Frame < FramesBeforeTheBosssPicture + FramesAfterAPictureFromAbove)
		{
			return true;
		}
		if (!Mode.GoToFloor(1, &Player))
		{
			UE_LOG(LogCataclysm, Error, TEXT("DUNGEON FILM: the first floor was not built again"));
			return false;
		}
		Film.Part = EPart::Walk;
		Film.Frame = -1;
		return true;
	}

	/** One frame of the walk on floor 1. Answers whether the film goes on. */
	bool WalkAFrame(FFilm& Film, ACataclysmDungeonGameMode& Mode, const ACataclysmDungeonFloor& Floor, ACataclysmPlayerCharacter& Player,
					ACataclysmPlayerController& Controller, UCataclysmAbilitySystemComponent& Abilities)
	{
		if (Film.Frame == 0 && !StageTheWalk(Film, Mode, Floor, Player))
		{
			return false;
		}
		if (Film.Frame < GameFramesASecond)
		{
			return true;
		}
		const float Second = static_cast<float>(Film.Seen) / GameFramesASecond;
		if (Film.Fight < Fights && Film.FightAt[Film.Fight] != INDEX_NONE)
		{
			TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>>& Fighting = Film.Groups[Film.Fight];
			if (Film.FightBegan == INDEX_NONE)
			{
				WalkAlong(Film, Player);
				const FVector Here = Player.GetActorLocation();
				const bool bMet = Fighting.ContainsByPredicate([&Here](const TWeakObjectPtr<ACataclysmEnemyCharacter>& Held)
				{
					return Held.IsValid() && FVector::Dist2D(Held->GetActorLocation(), Here) < MetCm;
				});
				if (bMet || Film.Next >= Film.FightAt[Film.Fight])
				{
					Film.FightBegan = Film.Frame;
					UE_LOG(LogCataclysm, Display, TEXT("DUNGEON FILM: fight %d begins at %.1f s, at cell %d of the way"), Film.Fight + 1, Second, Film.Next);
				}
				return true;
			}
			LetTheStruckDie(Film, Fighting);
			FightOn(Film, Fighting, Player, Controller, Abilities);
			if (!Fighting.IsEmpty() && Film.Frame - Film.FightBegan < (Film.Place == ECataclysmDungeonPlace::WarField ? MostFightFramesOnTheField : MostFightFrames))
			{
				return true;
			}
			EndAllSkills(Film, Abilities);
			Controller.ForgetCursorForTest();
			UE_LOG(LogCataclysm, Display, TEXT("DUNGEON FILM: fight %d ends at %.1f s, %d creatures dead of blows so far, %d of this group left"),
				   Film.Fight + 1, Second, Film.Killed, Fighting.Num());
			// WHO IS LEFT is taken away, so that the way on is free.
			for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Held : Fighting)
			{
				if (Held.IsValid())
				{
					Held->Destroy();
				}
			}
			++Film.Fight;
			Film.FightBegan = INDEX_NONE;
			// FROM WHERE THE FIGHT ENDED, not from where it began: the nearest place of the way that is not behind the fight's.
			const int32 From = Film.FightAt[Film.Fight - 1];
			Film.Next = From;
			for (int32 Each = From; Each < Film.Way.Num(); ++Each)
			{
				if (FVector::DistSquared2D(Film.Way[Each], Player.GetActorLocation()) < FVector::DistSquared2D(Film.Way[Film.Next], Player.GetActorLocation()))
				{
					Film.Next = Each;
				}
			}
			ComeBackToTheWay(Film, Floor, Player);
			return true;
		}
		// ON TO THE STAIRS.
		if (Mode.FloorNumber >= 2)
		{
			UE_LOG(LogCataclysm, Display, TEXT("DUNGEON FILM: the stairs were taken at %.1f s"), Second);
			Film.Part = EPart::NextFloor;
			Film.Frame = -1;
			return true;
		}
		if (WalkAlong(Film, Player) && Film.AtTheStairs == INDEX_NONE)
		{
			Film.AtTheStairs = Film.Frame;
			UE_LOG(LogCataclysm, Display, TEXT("DUNGEON FILM: at the stairs at %.1f s"), Second);
		}
		if (Film.AtTheStairs != INDEX_NONE)
		{
			// ONTO THEM, and when they do not answer in two seconds the log says what seals them.
			Player.AddMovementInput((Floor.ExitWorld() - Player.GetActorLocation()).GetSafeNormal2D());
			if (Film.Frame - Film.AtTheStairs > 2 * GameFramesASecond)
			{
				const TArray<FName> Sealed = Mode.StairsSealedBy();
				FString By;
				for (const FName& Row : Sealed)
				{
					By += (By.IsEmpty() ? TEXT("") : TEXT(", ")) + Row.ToString();
				}
				UE_CLOG(!Sealed.IsEmpty(), LogCataclysm, Display, TEXT("DUNGEON FILM: the stairs are sealed by %s, so the film goes down without them"), *By);
				UE_CLOG(Sealed.IsEmpty(), LogCataclysm, Error, TEXT("DUNGEON FILM: THE STAIRS DID NOT TAKE THE PLAYER DOWN though nothing seals them"));
				Film.bWentDownWithoutTheStairs = true;
				if (!Mode.GoToFloor(2, &Player))
				{
					return false;
				}
			}
		}
		return true;
	}

	/** One frame. Answers whether there is another. */
	bool StepOn(FFilm& Film)
	{
		UWorld* const World = Film.World.Get();
		ACataclysmPlayerController* const Controller = World ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
		ACataclysmPlayerCharacter* const Player = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
		ACataclysmDungeonGameMode* const Mode = World ? ACataclysmDungeonGameMode::InWorld(World) : nullptr;
		const ACataclysmDungeonFloor* const Floor = World ? ACataclysmDungeonFloor::FindWithAnOpenEdge(World) : nullptr;
		if (!Player || !Mode || !Film.bOpened || !Floor || Floor->GetPlan().Layout != LayoutOf(Film.Place))
		{
			if (!World || FPlatformTime::Seconds() - Film.Began > MostSecondsToOpen)
			{
				UE_LOG(LogCataclysm, Error, TEXT("DUNGEON FILM: no floor of the place with a player on it; start it on /Game/Maps/L_Dungeon"));
				return false;
			}
			if (Player && Mode && !Film.bOpened)
			{
				Film.bOpened = true;
				UE_LOG(LogCataclysm, Display, TEXT("DUNGEON FILM: %s"),
					   *FCataclysmOpenDungeon::OpenAPlace(World, Film.Place, {TEXT("1"), FString::FromInt(Film.Seed), TEXT("yes")}));
			}
			return true;
		}
		UCataclysmAbilitySystemComponent* const Abilities =
			Cast<UCataclysmAbilitySystemComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Player));
		if (!Abilities)
		{
			return false;
		}
		if (AHUD* const Painted = Controller->GetHUD())
		{
			Painted->bShowHUD = false;
		}
		if (!Film.bArmed)
		{
			Film.bArmed = true;
			Film.FloorsThere = Mode->EmpireDungeonFloors();
			if (!ArmThePlayer(*Player))
			{
				return false;
			}
			// MORE HEALTH THAN ONE BLOW TAKES. Filled up again in every frame it still fell once: a boss struck for 510 of its 510.
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000000.0f);
		}
		// THE PLAYER LIVES THROUGH IT whatever the creatures do.
		Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
										   Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
		Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(),
										   Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxManaAttribute()));
		bool bMore = true;
		if (Film.Part == EPart::Above)
		{
			bMore = AboveAFrame(Film, *World, *Mode, *Floor, *Player, *Controller);
		}
		else if (Film.Part == EPart::TheLastFloor)
		{
			bMore = LastFloorAFrame(Film, *Mode, *Floor, *Player);
		}
		else if (Film.Part == EPart::Walk || Film.Part == EPart::NextFloor)
		{
			if (Film.Seen % GameFramesAPicture == 0)
			{
				FScreenshotRequest::RequestScreenshot(Film.Folder / TEXT("walk") / FString::Printf(TEXT("%05d.png"), Film.Pictures++), /*bInShowUI=*/false,
													  /*bAddFilenameSuffix=*/false);
			}
			++Film.Seen;
			if (Film.Part == EPart::Walk)
			{
				bMore = WalkAFrame(Film, *Mode, *Floor, *Player, *Controller, *Abilities);
				if (bMore && Film.Seen > MostFramesOfTheFilm)
				{
					UE_LOG(LogCataclysm, Error, TEXT("DUNGEON FILM: the player is stuck before place %d of %d of the way, in part %d of the walk"), Film.Next,
						   Film.Way.Num(), Film.Fight);
					bMore = false;
				}
			}
			else
			{
				// A FEW STEPS ON THE NEXT FLOOR, towards its stairs.
				if (Film.Frame == 0)
				{
					const FCataclysmFloorPlan& Plan = Floor->GetPlan();
					Film.Way.Reset();
					for (const FIntPoint& Cell : WalkBetween(Plan, Floor->CellOfWorld(Player->GetActorLocation()), Plan.Exit))
					{
						Film.Way.Add(Floor->WorldOfCell(Cell));
					}
					Film.Next = 0;
					UE_LOG(LogCataclysm, Display, TEXT("DUNGEON FILM: floor 2 is %s; the player stands at cell %d, %d, %s"),
						   *NameOf(Plan), Floor->CellOfWorld(Player->GetActorLocation()).X,
						   Floor->CellOfWorld(Player->GetActorLocation()).Y,
						   Floor->CellOfWorld(Player->GetActorLocation()) == Plan.Entrance ? TEXT("its start") : TEXT("WHICH IS NOT ITS START"));
				}
				if (Film.Frame > 3 * GameFramesASecond / 2)
				{
					WalkAlong(Film, *Player);
				}
				if (Film.Frame >= FramesOnTheNextFloor)
				{
					UE_LOG(LogCataclysm, Display, TEXT("DUNGEON FILM: the film is %.1f s long, %d pictures; %d creatures died of blows; %s"),
						   static_cast<float>(Film.Seen) / GameFramesASecond, Film.Pictures, Film.Killed,
						   Film.bWentDownWithoutTheStairs ? TEXT("IT WENT DOWN WITHOUT THE STAIRS") : TEXT("the stairs took the player down"));
					Film.Part = EPart::Cost;
					Film.Frame = -1;
					// THE MACHINE'S TIME AGAIN, as fast as it goes.
					FApp::SetUseFixedTimeStep(false);
					SetControl(TEXT("r.VSync"), TEXT("0"));
					SetControl(TEXT("t.MaxFPS"), TEXT("0"));
				}
			}
		}
		else
		{
			// THE COST AMONG CREATURES: the nearest twelve stand round the player, without a brain, as the lava islands' cost has them.
			if (Film.Frame == 0)
			{
				const FVector Here = Player->GetActorLocation();
				TArray<ACataclysmEnemyCharacter*> All;
				for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
				{
					if (Enemy->GetController())
					{
						Enemy->DetachFromControllerPendingDestroy();
					}
					All.Add(*Enemy);
				}
				All.Sort([&Here](const ACataclysmEnemyCharacter& A, const ACataclysmEnemyCharacter& B)
				{
					return FVector::DistSquared2D(A.GetActorLocation(), Here) < FVector::DistSquared2D(B.GetActorLocation(), Here);
				});
				for (int32 Each = 0; Each < FMath::Min(All.Num(), 12); ++Each)
				{
					const double Angle = Each * UE_DOUBLE_TWO_PI / 12.0;
					// ON GROUND, where the place ends beside the player.
					const FVector To = Floor->NearestGroundTo(Here + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * (Each % 2 ? 380.0 : 560.0), 80.0f);
					All[Each]->SetActorLocation(FVector(To.X, To.Y, All[Each]->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
				}
				GEngine->Exec(World, TEXT("stat unit"));
			}
			const FStatUnitData* const Times = GEngine->GameViewport ? GEngine->GameViewport->GetStatUnitData() : nullptr;
			if (Film.Frame >= CostFramesNotCounted && Times)
			{
				Film.Milliseconds += Times->RawGPUFrameTime[0];
				Film.GameThread += Times->RawGameThreadTime;
				++Film.Counted;
			}
			if (Film.Frame + 1 >= CostFrames)
			{
				UE_LOG(LogCataclysm, Display, TEXT("DUNGEON COST: among twelve creatures on floor 2: %.3f ms on the graphics card, %.3f ms on the game thread, %d frames"),
					   Film.Milliseconds / FMath::Max(Film.Counted, 1), Film.GameThread / FMath::Max(Film.Counted, 1), Film.Counted);
				bMore = false;
			}
		}
		++Film.Frame;
		return bMore;
	}

	void Begin(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		const bool bTown = Args.Num() == 3 && Args[2].Equals(TEXT("town"), ESearchCase::IgnoreCase);
		const bool bField = Args.Num() == 3 && Args[2].Equals(TEXT("field"), ESearchCase::IgnoreCase);
		const bool bVillage = Args.Num() == 2 || (Args.Num() == 3 && Args[2].Equals(TEXT("village"), ESearchCase::IgnoreCase));
		if (!World || (!bTown && !bField && !bVillage) || !Args[1].IsNumeric())
		{
			Ar.Log(TEXT("Cataclysm.VillageDungeonFilm <folder> <seed> [village|town|field]. Nothing was started."));
			return;
		}
		const TSharedRef<FFilm> Film = MakeShared<FFilm>();
		Film->World = World;
		Film->Folder = Args[0];
		Film->Place = bTown ? ECataclysmDungeonPlace::VoidTown : bField ? ECataclysmDungeonPlace::WarField : ECataclysmDungeonPlace::DeathVillage;
		Film->Seed = SeedWithAShortWay(Film->Place, FCString::Atoi(*Args[1]));
		Film->Began = FPlatformTime::Seconds();
		UE_LOG(LogCataclysm, Display, TEXT("DUNGEON FILM: asked for the seed %s, taken %d"), *Args[1], Film->Seed);
		// THE FLOORS' OWN SEED, so that the floors are the ones this looked at.
		SetControl(TEXT("Cataclysm.DungeonSeed"), FString::FromInt(Film->Seed));
		// A FILM IS THE GAME'S TIME and not the machine's: every frame is a sixtieth, however long its picture takes to write.
		FApp::SetFixedDeltaTime(1.0 / GameFramesASecond);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Film](float)
		{
			if (StepOn(*Film))
			{
				return true;
			}
			UE_LOG(LogCataclysm, Display, TEXT("DUNGEON FILM: ended with %d pictures"), Film->Pictures);
			FPlatformMisc::RequestExit(/*Force=*/false);
			return false;
		}));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmVillageDungeonFilmCommand(
	TEXT("Cataclysm.VillageDungeonFilm"),
	TEXT("DEVELOPMENT ONLY. Four floors of a dungeon of Death's silent village, of the Void's floating town or of War's battlefield, from above and the "
		 "last one's boss, then a film of a run with two fights to the stairs and onto the next floor, then what a frame costs among creatures; and quit the game: "
		 "Cataclysm.VillageDungeonFilm <folder> <seed> [village|town|field]. IT THROWS AWAY THE RUN IN PROGRESS."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar) { CataclysmVillageDungeonFilm::Begin(Args, World, Ar); }));

#endif // !UE_BUILD_SHIPPING
