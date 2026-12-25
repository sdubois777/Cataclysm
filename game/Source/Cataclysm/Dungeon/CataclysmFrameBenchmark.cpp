// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFrameBenchmark.h"

#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Misc/Parse.h"

#if !UE_BUILD_SHIPPING
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemGlobals.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "LegacyScreenPercentageDriver.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Player/CataclysmGameUserSettings.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveWriter.h"
#include "UnrealEngine.h"

#include <atomic>
#endif // !UE_BUILD_SHIPPING

bool CataclysmFrameBenchmark::IsAskedFor(const TCHAR* CommandLine, FString& OutScene)
{
	OutScene.Reset();
	return FParse::Value(CommandLine, TEXT("-CataclysmBenchmark="), OutScene) && !OutScene.IsEmpty();
}

bool CataclysmFrameBenchmark::ArrivesOn(int32 Frame)
{
	// NOT BEFORE THE FIRST GROUP HAS DIED: the fight begins with the whole pack there.
	return Frame >= FramesPerGroup && Frame % FramesPerGroup < GroupSize;
}

bool CataclysmFrameBenchmark::StrikesOn(int32 Frame, bool bChanges, int32 RestFrames)
{
	return !bChanges || Frame < ChangeFrame || Frame >= ChangeFrame + RestFrames;
}

bool CataclysmFrameBenchmark::IsKeyDown(ECataclysmAbilitySlot Slot, int32 Frame)
{
	if (Frame < 0)
	{
		return false;
	}
	switch (Slot)
	{
	case ECataclysmAbilitySlot::Heavy:
	case ECataclysmAbilitySlot::Special:
	case ECataclysmAbilitySlot::Support:
	case ECataclysmAbilitySlot::Ultimate:
		return Frame % FramesPerKeyBeat < KeyHeldFrames;
	case ECataclysmAbilitySlot::Aura:
		return Frame < KeyHeldFrames;
	default:
		return false;
	}
}

FIntPoint CataclysmFrameBenchmark::MostCrowdedCell(const FCataclysmFloorPlan& Plan, const TArray<FIntPoint>& Creatures,
												   int32 RadiusCells)
{
	FIntPoint Best(-1, -1);
	int32 BestCount = -1;
	for (int32 Index = 0; Index < Plan.Width * Plan.Height; ++Index)
	{
		const FIntPoint Cell = Plan.CellAt(Index);
		bool bOpen = true;
		for (int32 Y = -1; Y <= 1 && bOpen; ++Y)
		{
			for (int32 X = -1; X <= 1 && bOpen; ++X)
			{
				bOpen = Plan.IsFloor(Cell + FIntPoint(X, Y));
			}
		}
		if (!bOpen)
		{
			continue;
		}
		int32 Count = 0;
		for (const FIntPoint& Creature : Creatures)
		{
			const FIntPoint Apart = Creature - Cell;
			Count += Apart.X * Apart.X + Apart.Y * Apart.Y <= RadiusCells * RadiusCells ? 1 : 0;
		}
		if (Count > BestCount)
		{
			Best = Cell;
			BestCount = Count;
		}
	}
	return Best;
}

#if !UE_BUILD_SHIPPING

CSV_DEFINE_CATEGORY(CataclysmBenchmark, true);

// NAMED FOR THIS FILE RATHER THAN ANONYMOUS: a unity build joins `.cpp` files into one unit.
namespace CataclysmFrameBenchmarkRun
{
	using namespace CataclysmFrameBenchmark;

	/** What the process answers, so the tool knows a run that did not measure anything from one that did. */
	constexpr uint8 ExitBadScene = 2;
	constexpr uint8 ExitNoFloor = 3;
	constexpr uint8 ExitSceneBroke = 4;

	/** Real seconds the floor may take to appear before the run gives up. The first start of a build compiles shaders. */
	constexpr double MostSecondsToAFloor = 900.0;

	constexpr int32 Seed = 547;
	constexpr int32 PackRadiusCells = 3;

	/** Enough that no hit kills a pack creature, so only the beat does and every build sees the same deaths. */
	constexpr float PackHealth = 100000000.0f;

	/** The Demonic floor's own creatures, about as often as it places them. */
	const ECataclysmDungeonCreature Roster[] = {
		ECataclysmDungeonCreature::Imp,		  ECataclysmDungeonCreature::Hellhound,
		ECataclysmDungeonCreature::Imp,		  ECataclysmDungeonCreature::Brute,
		ECataclysmDungeonCreature::Imp,		  ECataclysmDungeonCreature::AbyssalWarden,
		ECataclysmDungeonCreature::Hellhound, ECataclysmDungeonCreature::Imp,
		ECataclysmDungeonCreature::Succubus,  ECataclysmDungeonCreature::CorruptedSentinel,
	};

	struct FRun
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACataclysmDungeonFloor> Floor;
		TWeakObjectPtr<ACataclysmPlayerCharacter> Player;
		TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Pack;
		TArray<TWeakObjectPtr<ACataclysmMinion>> Minions;
		TArray<FIntPoint> Ring;
		TMap<ECataclysmAbilitySlot, bool> KeysDown;
		double StartedAt = 0.0;
		int32 Frame = -1;
		int32 Spawned = 0;
		int32 MinionsSpawned = 0;
		int32 ScheduledDeaths = 0;
		int32 OtherDeaths = 0;
		int32 Swings = 0;
		int32 LastDrops = 0;
		int32 SavesBefore = 0;
		FString ChangeTo;
		int32 RestFrames = 0;
		int32 PackWanted = PackSize;
		std::atomic<bool> bWritten{false};
		bool bEnding = false;
	};
	TUniquePtr<FRun> GRun;

	void End(uint8 Code, const FString& Why)
	{
		if (GRun->bEnding)
		{
			return;
		}
		GRun->bEnding = true;
		if (Code == 0)
		{
			UE_LOG(LogCataclysm, Display, TEXT("FRAME BENCHMARK DONE: %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("FRAME BENCHMARK FAILED (%d): %s"), Code, *Why);
		}
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, Code);
	}

	bool Set(const TCHAR* Name, const TCHAR* Value)
	{
		IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
		if (!Variable)
		{
			UE_LOG(LogCataclysm, Error, TEXT("FRAME BENCHMARK: there is no console variable %s"), Name);
			return false;
		}
		Variable->Set(Value, ECVF_SetByConsole);
		return true;
	}

	FString Read(const TCHAR* Name)
	{
		const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
		return Variable ? Variable->GetString() : TEXT("absent");
	}

	float HalfHeightOf(const ACharacter* Character)
	{
		return Character && Character->GetCapsuleComponent()
			? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	}

	/** One item for every slot but the weapon's, and eight rings, rolled from a fixed seed. Masterful, the best rarity
	 *  with no enchantment: a drawback could take a skill away and change the scene. */
	int32 WearGear(ACataclysmPlayerCharacter& Player)
	{
		static const TCHAR* Slots[] = {
			TEXT("Head"), TEXT("Chest"), TEXT("Shoulders"), TEXT("Gloves"), TEXT("Pants"), TEXT("Boots"),
			TEXT("Belt"), TEXT("Necklace"), TEXT("Relic"), TEXT("Ring"), TEXT("Ring"), TEXT("Ring"), TEXT("Ring"),
			TEXT("Ring"), TEXT("Ring"), TEXT("Ring"), TEXT("Ring"),
		};
		FRandomStream Stream(Seed);
		int32 Worn = 0;
		for (const TCHAR* Slot : Slots)
		{
			FCataclysmItem Item;
			FCataclysmItem Off;
			FCataclysmItem AlsoOff;
			ECataclysmGearSlot Into = ECataclysmGearSlot::Count;
			if (UCataclysmDropRoll::RollItem(
					UCataclysmItemModifiers::LoadBaseTable(), UCataclysmDropRoll::LoadAffixTable(),
					UCataclysmDropRoll::LoadGearRarityTable(), UCataclysmDropRoll::LoadItemSocketTable(),
					UCataclysmDropRoll::LoadAffixTierTable(), UCataclysmWeaponSkills::LoadGeneratedTable(),
					UCataclysmDropRoll::LoadPositiveEnchantmentTable(),
					UCataclysmDropRoll::LoadNegativeEnchantmentTable(), Slot, /*DifficultyTier=*/4, /*MagicFind=*/0.0f,
					Stream, Item, /*bChaoticTiers=*/false, /*EnchantmentEffectTable=*/nullptr,
					ECataclysmRarity::Masterful, ECataclysmRarity::Masterful)
				&& Player.GetEquipment()->Equip(Item, Off, AlsoOff, Into) == ECataclysmEquipResult::Equipped)
			{
				++Worn;
			}
		}
		return Worn;
	}

	/** Puts a weapon named as `Demonic_Dagger` into the hand, by the creation choice. Ends the run when it is refused. */
	bool TakeWeapon(ACataclysmPlayerState& State, ACataclysmPlayerCharacter& Player, const FString& Weapon)
	{
		FString Type;
		FString Kind;
		Weapon.Split(TEXT("_"), &Type, &Kind);
		FString Refused;
		if (!State.ChooseAtCreation(UCataclysmWeaponSkills::LoadGeneratedTable(), UCataclysmItemModifiers::LoadBaseTable(),
									*Kind, *Type, Refused)
			|| !Player.ApplyCreationChoice())
		{
			End(ExitSceneBroke, FString::Printf(TEXT("the weapon %s was refused: %s"), *Weapon, *Refused));
			return false;
		}
		return true;
	}

	/** Spends every point it can, node by node in the tables' order. Answers how many. */
	int32 SpendPassives(ACataclysmPlayerState& State)
	{
		const UDataTable* Nodes = UCataclysmPassiveTree::LoadNodeTable();
		int32 Spent = 0;
		for (bool bProgress = Nodes != nullptr; bProgress;)
		{
			bProgress = false;
			for (const FString& Tree : State.ReachableTrees())
			{
				for (const FName& Node : UCataclysmPassiveTree::NodesIn(Nodes, Tree))
				{
					FString Refused;
					while (State.PassivePointsUnspent() > 0 && State.SpendPassivePoint(Node, Refused))
					{
						++Spent;
						bProgress = true;
					}
				}
			}
		}
		return Spent;
	}

	void MakeLast(ACataclysmEnemyCharacter& Creature)
	{
		FCataclysmSaveApply::MaximumsInto(Creature, PackHealth, 0.0f);
		FCataclysmSaveApply::VitalsInto(Creature, PackHealth, 0.0f, 0.0f);
	}

	FVector RingSpot(const FRun& Run, int32 Number, float HalfHeight)
	{
		// SEVEN CELLS ON EACH TIME, so creatures made one after another do not stand in one corner of the ring.
		const FIntPoint Cell = Run.Ring[(Number * 7) % Run.Ring.Num()];
		return Run.Floor->WorldOfCell(Cell) + FVector(0.0f, 0.0f, HalfHeight);
	}

	void AddToThePack(FRun& Run, ACataclysmDungeonGameMode& Mode)
	{
		const int32 Number = Run.Spawned++;
		const ECataclysmDungeonCreature Kind = Roster[Number % UE_ARRAY_COUNT(Roster)];
		const TSubclassOf<ACataclysmEnemyCharacter> Class = ACataclysmDungeonGameMode::ClassFor(Kind);
		if (!Class)
		{
			return;
		}
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		// FACING THE MIDDLE OF THE RING, where the player stands: an enemy sees in a cone since 2026-12-24 (issue #3188).
		const FVector Spot = RingSpot(Run, Number, HalfHeightOf(Class.GetDefaultObject()));
		ACataclysmEnemyCharacter* Creature = Run.World->SpawnActor<ACataclysmEnemyCharacter>(
			Class, Spot, FRotator(0.0, ((Run.Player.IsValid() ? Run.Player->GetActorLocation() : FVector::ZeroVector) - Spot).Rotation().Yaw, 0.0), Parameters);
		if (!Creature)
		{
			return;
		}
		// ONE IN EIGHT THREE RUNGS UP AND ANOTHER ONE RUNG UP, so names and rarity effects are drawn as a floor's are.
		Mode.ApplyDesignedStats(Creature, Kind, Number % 8 == 0 ? 3 : Number % 8 == 4 ? 1 : 0);
		MakeLast(*Creature);
		Run.Pack.Add(Creature);
	}

	void KeepTheMinions(FRun& Run)
	{
		static const TCHAR* Types[] = {TEXT("SkeletalMage"), TEXT("BarrowGuard"), TEXT("BoneReaper"), TEXT("Imp")};
		Run.Minions.RemoveAll([](const TWeakObjectPtr<ACataclysmMinion>& Held)
							  { return !Held.IsValid() || UCataclysmSkillEffects::IsDead(Held.Get()); });
		while (Run.Minions.Num() < MinionCount)
		{
			const int32 Number = Run.MinionsSpawned++;
			ACataclysmMinion* Minion = ACataclysmMinion::Spawn(
				Run.Player.Get(), RingSpot(Run, Number + 3, 90.0f), /*Lifetime=*/100000.0f, /*bBurns=*/false,
				Types[Number % UE_ARRAY_COUNT(Types)], /*HealthPercent=*/100000.0f);
			if (!Minion)
			{
				return;
			}
			Run.Minions.Add(Minion);
		}
	}

	void PutDropsDown(FRun& Run)
	{
		FRandomStream Stream(Seed + 1);
		for (int32 Index = 0; Index < DropsToStartWith; ++Index)
		{
			FCataclysmItem Item;
			if (UCataclysmDropRoll::RollItem(
					UCataclysmItemModifiers::LoadBaseTable(), UCataclysmDropRoll::LoadAffixTable(),
					UCataclysmDropRoll::LoadGearRarityTable(), UCataclysmDropRoll::LoadItemSocketTable(),
					UCataclysmDropRoll::LoadAffixTierTable(), UCataclysmWeaponSkills::LoadGeneratedTable(),
					UCataclysmDropRoll::LoadPositiveEnchantmentTable(),
					UCataclysmDropRoll::LoadNegativeEnchantmentTable(),
					UCataclysmDropRoll::RollSlot(UCataclysmItemModifiers::LoadBaseTable(), Stream),
					/*DifficultyTier=*/4, /*MagicFind=*/0.0f, Stream, Item))
			{
				UCataclysmDropSpawner::PutOnTheFloor(Run.World.Get(), RingSpot(Run, Index, 0.0f), Item, NAME_None, 0);
			}
		}
	}

	/** Holds the drops to `MostDrops`, the oldest going first. */
	void KeepTheDrops(FRun& Run)
	{
		TArray<ACataclysmDroppedItem*> Drops;
		for (TActorIterator<ACataclysmDroppedItem> It(Run.World.Get()); It; ++It)
		{
			Drops.Add(*It);
		}
		Drops.Sort([](const ACataclysmDroppedItem& A, const ACataclysmDroppedItem& B)
				   { return A.CreationTime < B.CreationTime; });
		for (int32 Index = 0; Index < Drops.Num() - MostDrops; ++Index)
		{
			Drops[Index]->Destroy();
		}
		Run.LastDrops = FMath::Min(Drops.Num(), MostDrops);
	}

	/** What the picture is drawn with, as `name=value`. tools/frame_benchmark.py refuses a run whose values are not the
	 *  ones the owner plays with. */
	void LogSettings()
	{
		const UGameViewportClient* Client = GEngine->GameViewport;
		const FIntPoint Size = Client && Client->Viewport ? Client->Viewport->GetSizeXY() : FIntPoint::ZeroValue;

		// THE ENGINE'S OWN ANSWER to what a resolution quality of 0 draws at: it is not 0 and not 100 percent.
		FStaticResolutionFractionHeuristic Drawn;
		Drawn.Settings.PullRunTimeRenderingSettings(EViewStatusForScreenPercentage::Desktop);
		Drawn.TotalDisplayedPixelCount = FMath::Max(Size.X * Size.Y, 1);
		Drawn.DPIScale = Client ? Client->GetDPIScale() : 1.0f;

		const UGameUserSettings* Settings = GEngine->GetGameUserSettings();
		const UCataclysmGameUserSettings* Ours = UCataclysmGameUserSettings::Get();
		FString Line = FString::Printf(
			TEXT("viewport=%dx%d window_mode=%d render_percent=%.1f dynamic_resolution=%d interface_size=%d"), Size.X, Size.Y,
			static_cast<int32>(GSystemResolution.WindowMode), 100.0f * Drawn.ResolveResolutionFraction(),
			Settings && Settings->IsDynamicResolutionEnabled() ? 1 : 0, Ours ? Ours->GetInterfaceSizePercent() : 0);
		static const TCHAR* Variables[] = {
			TEXT("sg.ResolutionQuality"), TEXT("sg.ViewDistanceQuality"), TEXT("sg.AntiAliasingQuality"),
			TEXT("sg.ShadowQuality"), TEXT("sg.GlobalIlluminationQuality"), TEXT("sg.ReflectionQuality"),
			TEXT("sg.PostProcessQuality"), TEXT("sg.TextureQuality"), TEXT("sg.EffectsQuality"),
			TEXT("sg.FoliageQuality"), TEXT("sg.ShadingQuality"), TEXT("sg.LandscapeQuality"), TEXT("r.VSync"),
			TEXT("t.MaxFPS"),
		};
		for (const TCHAR* Variable : Variables)
		{
			Line += FString::Printf(TEXT(" %s=%s"), Variable, *Read(Variable));
		}
		UE_LOG(LogCataclysm, Display, TEXT("FRAME BENCHMARK SETTINGS: %s"), *Line);
	}

	/** Builds the scene on a floor that is ready. False, having ended the run, when any part of it cannot be made. */
	bool Begin(FRun& Run, UWorld& World, ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player)
	{
		Run.World = &World;
		Run.Floor = Mode.CurrentFloor;
		Run.Player = &Player;
		ACataclysmPlayerState* State = Player.GetPlayerState<ACataclysmPlayerState>();
		if (!State || !Player.GetEquipment())
		{
			End(ExitSceneBroke, TEXT("the player has no player state or no equipment"));
			return false;
		}

		// ANOTHER WEAPON ONLY WHEN IT IS NAMED, so that the figures of earlier runs stay comparable: `Demonic_Dagger`.
		FString Weapon = TEXT("Death_Staff");
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBenchmarkWeapon="), Weapon);
		if (!TakeWeapon(*State, Player, Weapon))
		{
			return false;
		}
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBenchmarkChangeTo="), Run.ChangeTo);
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBenchmarkRest="), Run.RestFrames);
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBenchmarkPack="), Run.PackWanted);
		Run.PackWanted = FMath::Clamp(Run.PackWanted, GroupSize, MostInThePack);
		const int32 Worn = WearGear(Player);
		const int32 Points = SpendPassives(*State);

		const FCataclysmFloorPlan& Plan = Run.Floor->GetPlan();
		TArray<FIntPoint> Cells;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
		{
			if (IsValid(Enemy))
			{
				Cells.Add(Run.Floor->CellOfWorld(Enemy->GetActorLocation()));
			}
		}
		const FIntPoint Spot = MostCrowdedCell(Plan, Cells, PackRadiusCells);
		if (!Plan.IsFloor(Spot))
		{
			End(ExitSceneBroke, TEXT("the floor has no open cell to fight on"));
			return false;
		}
		for (int32 Index = 0; Index < Plan.Width * Plan.Height; ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			const FIntPoint Apart = Cell - Spot;
			if (Cell != Spot && Plan.IsFloor(Cell) && FMath::Abs(Apart.X) <= 2 && FMath::Abs(Apart.Y) <= 2)
			{
				Run.Ring.Add(Cell);
			}
		}

		const FVector Was = Player.GetActorLocation();
		Player.TeleportTo(Run.Floor->WorldOfCell(Spot) + FVector(0.0f, 0.0f, HalfHeightOf(&Player)),
						  Player.GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true);
		UCataclysmMovement::NoteRelocatedInstantly(&Player, Was);

		// THE FLOOR'S OWN CREATURES NEAR THE SPOT ARE THE PACK'S FIRST, and the rest of it is made.
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
		{
			if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && Run.Pack.Num() < Run.PackWanted)
			{
				const FIntPoint Apart = Run.Floor->CellOfWorld(Enemy->GetActorLocation()) - Spot;
				if (Apart.X * Apart.X + Apart.Y * Apart.Y <= PackRadiusCells * PackRadiusCells)
				{
					MakeLast(*Enemy);
					Run.Pack.Add(Enemy.Get());
				}
			}
		}
		const int32 FromTheFloor = Run.Pack.Num();
		for (int32 Tries = 0; Run.Pack.Num() < Run.PackWanted && Tries < Run.PackWanted * 2; ++Tries)
		{
			AddToThePack(Run, Mode);
		}
		KeepTheMinions(Run);
		PutDropsDown(Run);
		KeepTheDrops(Run);

		// THE FLOOR IS SAVED AS IT IS IN PLAY, on every fight begun, every death and the clock. That happens on the game
		// thread, so a scene that wrote nothing would leave out something the player pays for.
		const UCataclysmSaveWriter* Writer = UCataclysmSaveWriter::In(&World);
		if (!Writer || !Writer->IsWriting())
		{
			End(ExitSceneBroke, TEXT("the game is not saving this run, so the cost of a save would be missing"));
			return false;
		}
		Run.SavesBefore = Writer->WritesStarted();

		TArray<FString> Modifiers;
		for (const FName& Key : Mode.FloorBrief.Modifiers)
		{
			Modifiers.Add(Key.ToString());
		}
		UE_LOG(LogCataclysm, Display,
			   TEXT("FRAME BENCHMARK SCENE: seed %d, cell %d,%d, %d creatures on the floor, pack %d (%d the floor's own), "
					"%d minions, %d drops, level %d, %d of 17 pieces worn, %d passive points spent, dungeon modifiers [%s]"),
			   Seed, Spot.X, Spot.Y, Mode.FloorEnemies.Num(), Run.Pack.Num(), FromTheFloor, Run.Minions.Num(),
			   Run.LastDrops, State->GetCharacterLevel(), Worn, Points, *FString::Join(Modifiers, TEXT(", ")));
		LogSettings();
		if (Run.Pack.Num() < Run.PackWanted || Run.Minions.Num() < MinionCount)
		{
			End(ExitSceneBroke, TEXT("the pack or the minions could not all be made"));
			return false;
		}

		// EVERY FILE THE GAME STOPS FOR IS NAMED, because the engine's own figure says how long and not for what.
		FCoreDelegates::OnSyncLoadPackage.AddLambda([](const FString& Package)
		{
			UE_LOG(LogCataclysm, Display, TEXT("FRAME BENCHMARK WAITED: frame %d for %s"), GRun ? GRun->Frame : -1, *Package);
		});

		FString Folder;
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBenchmarkOut="), Folder);
		FCsvProfiler::Get()->OnCSVProfileFinished().AddLambda([](const FString&) { GRun->bWritten = true; });
		FCsvProfiler::Get()->BeginCapture(WarmUpFrames + MeasuredFrames, Folder, TEXT("frame_benchmark.csv"));
		Run.Frame = 0;
		return true;
	}

	void Fill(UAbilitySystemComponent& Abilities, const FGameplayAttribute& Now, const FGameplayAttribute& Most)
	{
		// ONLY WHEN IT IS HALF GONE, so the filling is not itself a change of attribute on every frame.
		const float Full = Abilities.GetNumericAttribute(Most);
		if (Abilities.GetNumericAttribute(Now) < Full * 0.5f)
		{
			Abilities.SetNumericAttributeBase(Now, Full);
		}
	}

	void Fight(FRun& Run, ACataclysmDungeonGameMode& Mode)
	{
		CSV_SCOPED_TIMING_STAT(CataclysmBenchmark, Driver);
		ACataclysmPlayerCharacter& Player = *Run.Player;
		ACataclysmPlayerController* Controller = Cast<ACataclysmPlayerController>(Player.GetController());
		UCataclysmAbilitySystemComponent* Abilities = Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Player));
		if (!Controller || !Abilities)
		{
			End(ExitSceneBroke, TEXT("the player lost its controller or its ability system"));
			return;
		}
		Fill(*Abilities, UCataclysmVitalAttributeSet::GetHealthAttribute(), UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		Fill(*Abilities, UCataclysmVitalAttributeSet::GetManaAttribute(), UCataclysmVitalAttributeSet::GetMaxManaAttribute());
		Fill(*Abilities, UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
			 UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute());

		Run.OtherDeaths += Run.Pack.RemoveAll([](const TWeakObjectPtr<ACataclysmEnemyCharacter>& Held)
											  { return !Held.IsValid() || UCataclysmSkillEffects::IsDead(Held.Get()); });
		if (Run.Frame % FramesPerDeath == FramesPerDeath - 1)
		{
			// THE OLDEST DIES, so every creature lives about as long as the next.
			if (Run.Pack.Num() > Run.PackWanted - GroupSize)
			{
				ACataclysmEnemyCharacter* Oldest = Run.Pack[0].Get();
				Run.Pack.RemoveAt(0);
				Oldest->HandleDeath();
				++Run.ScheduledDeaths;
			}
			KeepTheMinions(Run);
			KeepTheDrops(Run);
		}
		if (ArrivesOn(Run.Frame) && Run.Pack.Num() < Run.PackWanted)
		{
			AddToThePack(Run, Mode);
		}

		const bool bChanges = !Run.ChangeTo.IsEmpty();
		if (bChanges && Run.Frame == ChangeFrame)
		{
			ACataclysmPlayerState* State = Player.GetPlayerState<ACataclysmPlayerState>();
			if (!State || !TakeWeapon(*State, Player, Run.ChangeTo))
			{
				End(ExitSceneBroke, TEXT("the weapon could not be changed in the fight"));
				return;
			}
			UE_LOG(LogCataclysm, Display, TEXT("FRAME BENCHMARK CHANGE: %s on frame %d, %d frames of rest"), *Run.ChangeTo,
				   Run.Frame, Run.RestFrames);
		}
		const bool bStrikes = StrikesOn(Run.Frame, bChanges, Run.RestFrames);

		// AIMED AT EACH OF THE PACK IN TURN, one a second, as a player's cursor moves between them.
		if (bStrikes && Run.Pack.Num() > 0)
		{
			ACataclysmEnemyCharacter* Target = Run.Pack[(Run.Frame / FramesPerKeyBeat) % Run.Pack.Num()].Get();
			Controller->PointCursorForTest(Target, Target->GetActorLocation());
			Run.Swings += Controller->TrySwingAtForTest(Target) ? 1 : 0;
		}
		for (const ECataclysmAbilitySlot Slot :
			 {ECataclysmAbilitySlot::Heavy, ECataclysmAbilitySlot::Special, ECataclysmAbilitySlot::Support,
			  ECataclysmAbilitySlot::Aura, ECataclysmAbilitySlot::Ultimate})
		{
			bool& bDown = Run.KeysDown.FindOrAdd(Slot, false);
			const bool bShouldBe = bStrikes && IsKeyDown(Slot, Run.Frame);
			if (bShouldBe && !bDown)
			{
				Abilities->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Slot));
			}
			else if (!bShouldBe && bDown)
			{
				Abilities->AbilityInputTagReleased(CataclysmAbilitySlots::Tag(Slot));
			}
			bDown = bShouldBe;
		}

		CSV_CUSTOM_STAT(CataclysmBenchmark, Measured, Run.Frame >= WarmUpFrames ? 1 : 0, ECsvCustomStatOp::Set);
		CSV_CUSTOM_STAT(CataclysmBenchmark, Pack, Run.Pack.Num(), ECsvCustomStatOp::Set);
		CSV_CUSTOM_STAT(CataclysmBenchmark, Minions, Run.Minions.Num(), ECsvCustomStatOp::Set);
		CSV_CUSTOM_STAT(CataclysmBenchmark, Drops, Run.LastDrops, ECsvCustomStatOp::Set);
	}

	bool Tick(float)
	{
		FRun& Run = *GRun;
		if (Run.bEnding)
		{
			return false;
		}
		if (Run.Frame < 0)
		{
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				UWorld* World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
				ACataclysmDungeonGameMode* Mode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
				const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
				ACataclysmPlayerCharacter* Player =
					Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
				if (Mode && Player && World->HasBegunPlay() && Mode->CurrentFloor && Mode->CurrentFloor->IsBuilt())
				{
					return Begin(Run, *World, *Mode, *Player);
				}
			}
			if (FPlatformTime::Seconds() - Run.StartedAt > MostSecondsToAFloor)
			{
				End(ExitNoFloor, TEXT("no dungeon floor with a player on it appeared; start it on /Game/Maps/L_Dungeon"));
			}
			return true;
		}

		UWorld* World = Run.World.Get();
		ACataclysmDungeonGameMode* Mode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
		if (Run.bWritten)
		{
			const UCataclysmSaveWriter* Writer = UCataclysmSaveWriter::In(World);
			End(0, FString::Printf(TEXT("%d frames, %d scheduled deaths, %d other deaths, %d creatures made, %d minions "
										"made, %d basic attacks, %d saves"),
								   Run.Frame, Run.ScheduledDeaths, Run.OtherDeaths, Run.Spawned, Run.MinionsSpawned,
								   Run.Swings, Writer ? Writer->WritesStarted() - Run.SavesBefore : 0));
			return false;
		}
		if (!Mode || !Run.Player.IsValid() || UCataclysmSkillEffects::IsDead(Run.Player.Get())
			|| !Run.Floor.IsValid() || Mode->CurrentFloor != Run.Floor.Get())
		{
			End(ExitSceneBroke, FString::Printf(TEXT("the player died or left the floor on frame %d"), Run.Frame));
			return false;
		}
		if (Run.Frame < WarmUpFrames + MeasuredFrames)
		{
			Fight(Run, *Mode);
			++Run.Frame;
		}
		return true;
	}

	/** After the engine is up and before the first level loads, so the floor is built from these settings. */
	void Prepare()
	{
		GRun = MakeUnique<FRun>();
		GRun->StartedAt = FPlatformTime::Seconds();

		FString Scene;
		IsAskedFor(FCommandLine::Get(), Scene);
		if (Scene != TEXT("fight"))
		{
			End(ExitBadScene, FString::Printf(TEXT("there is no scene called \"%s\"; the one there is, is fight"), *Scene));
			return;
		}

		// THE ENGINE'S OWN SWITCH starts the shared random numbers from one place, so two runs draw the same rolls. Asked
		// for rather than set here, because the engine reads it before anything of the game's runs.
		if (!FApp::bUseFixedSeed)
		{
			End(ExitBadScene, TEXT("it needs the engine's -FixedSeed switch too; tools/frame_benchmark.py passes it"));
			return;
		}

		// A FOLDER OF ITS OWN, because the scene saves its run as play does, and those files must not join the player's.
		FString UserFolder;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			End(ExitBadScene, TEXT("it needs -UserDir= naming a folder of its own; tools/frame_benchmark.py passes it"));
			return;
		}

		// QUALITY STATED HERE rather than taken from whatever settings file is there, and NOT SAVED: a run must
		// not change what the next ordinary start of the game looks like.
		if (UGameUserSettings* Settings = GEngine->GetGameUserSettings())
		{
			Settings->SetOverallScalabilityLevel(3);
			// AND 0, WHICH IS WHAT AN ORDINARY START OF THE GAME HAS: the engine then picks the drawn size from the
			// window's. The line above may set 100, which would draw more pixels than a player's game does.
			Settings->SetResolutionScaleValueEx(0.0f);
			Settings->SetDynamicResolutionEnabled(false);
			Settings->SetVSyncEnabled(false);
			Settings->SetFrameRateLimit(0.0f);
			Settings->ApplyNonResolutionSettings();
		}
		// THE HALLS, OR THE VOID'S TOWN, WAR'S FIELD OR DEMONIC'S ISLANDS WHEN IT IS NAMED, with everything else alike, so they can be compared.
		FString FloorName;
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBenchmarkFloor="), FloorName);
		if (!FloorName.IsEmpty() && FloorName != TEXT("town") && FloorName != TEXT("field")
			&& FloorName != TEXT("islands"))
		{
			End(ExitBadScene, FString::Printf(TEXT("there is no floor called \"%s\"; there are town, field and islands"), *FloorName));
			return;
		}
		const ECataclysmFloorLayout Layout = FloorName.IsEmpty() ? ECataclysmFloorLayout::Halls
			: FloorName == TEXT("field")						 ? ECataclysmFloorLayout::WarField
			: FloorName == TEXT("islands")						 ? ECataclysmFloorLayout::LavaIslands
																 : ECataclysmFloorLayout::VoidTown;
		const bool bAllSet = Set(TEXT("Cataclysm.DungeonSeed"), *FString::FromInt(Seed))
			&& Set(TEXT("Cataclysm.DungeonFloor"), TEXT("1"))
			&& Set(TEXT("Cataclysm.DungeonLayout"), *FString::FromInt(static_cast<int32>(Layout)))
			&& Set(TEXT("Cataclysm.DungeonEnemyScale"), TEXT("1")) && Set(TEXT("Cataclysm.PlayerLevel"), TEXT("100"))
			&& Set(TEXT("r.VSync"), TEXT("0")) && Set(TEXT("t.MaxFPS"), TEXT("0"))
			&& Set(TEXT("csv.CompressionMode"), TEXT("0"));
		if (!bAllSet)
		{
			End(ExitBadScene, TEXT("a console variable the scene needs is gone"));
			return;
		}
		FApp::SetFixedDeltaTime(SecondsPerFrame);
		FApp::SetUseFixedTimeStep(true);

		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmFrameBenchmark"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			FString Scene;
			if (IsAskedFor(FCommandLine::Get(), Scene))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
