// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFrameBenchmark.h"

#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "Dungeon/CataclysmColosseumShape.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Misc/Parse.h"

#if !UE_BUILD_SHIPPING
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillFilm.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemGlobals.h"
#include "Cataclysm.h"
#include "Character/CataclysmCharacterCreation.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmHitLog.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Character/CataclysmWarlordCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/FileManager.h"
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
#include "Misc/OutputDevice.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/Paths.h"
#include "Player/CataclysmGameUserSettings.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveWriter.h"
#include "UnrealClient.h"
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

float CataclysmFrameBenchmark::BossHealthShareAt(float SecondsIntoTheRound)
{
	return SecondsIntoTheRound >= BossThirdLifeAtSeconds	? BossThirdLifeHealthShare
		   : SecondsIntoTheRound >= BossSecondLifeAtSeconds ? BossSecondLifeHealthShare
															: 1.0f;
}

FVector CataclysmFrameBenchmark::BossWalkGoal(int32 Leg, const FVector& Player, const FVector& Boss,
											  const FCataclysmColosseumShape& Shape)
{
	FVector FromHim = (Player - Boss).GetSafeNormal2D();
	if (FromHim.IsNearlyZero())
	{
		FromHim = FVector::ForwardVector;
	}
	FVector Goal = Boss;
	switch (((Leg % BossWalkLegs) + BossWalkLegs) % BossWalkLegs)
	{
	case 0:
		Goal = Boss + FromHim * 250.0;
		break;
	case 1:
		Goal = Boss + FromHim * 1000.0;
		break;
	case 2:
	{
		// THROUGH THE MIDDLE OF THE STONE and on as far again; from the middle itself, away from him.
		const FVector Across = (Shape.Centre - Player).GetSafeNormal2D();
		Goal = Shape.Centre + (Across.IsNearlyZero() ? FromHim : Across) * 700.0;
		break;
	}
	default:
		Goal = Boss + FVector(-FromHim.Y, FromHim.X, 0.0) * 600.0;
		break;
	}
	// NEVER INTO THE WALL: no nearer to it than a fifth of the way from the centre.
	const FVector Out(Goal.X - Shape.Centre.X, Goal.Y - Shape.Centre.Y, 0.0);
	const double Far = Out.Size();
	if (Far > UE_KINDA_SMALL_NUMBER)
	{
		const double Most = 0.8 * Shape.InnerAlong(Out);
		if (Far > Most)
		{
			Goal = FVector(Shape.Centre.X, Shape.Centre.Y, 0.0) + Out * (Most / Far);
		}
	}
	Goal.Z = Player.Z;
	return Goal;
}

bool CataclysmFrameBenchmark::IsBossKeyDown(ECataclysmAbilitySlot Slot, int32 Frame)
{
	// THE AURAS at half a second, one second and one and a half; the skills from two seconds on.
	constexpr int32 AuraHeldFrames = 10;
	constexpr int32 SkillsFrom = 120;
	constexpr int32 LetGoEvery = 600;
	constexpr int32 LetGoFrames = 2;
	if (Frame < 0)
	{
		return false;
	}
	switch (Slot)
	{
	case ECataclysmAbilitySlot::Special:
		return Frame >= 30 && Frame < 30 + AuraHeldFrames;
	case ECataclysmAbilitySlot::Support:
		return Frame >= 60 && Frame < 60 + AuraHeldFrames;
	case ECataclysmAbilitySlot::Aura:
		return Frame >= 90 && Frame < 90 + AuraHeldFrames;
	case ECataclysmAbilitySlot::Heavy:
		return Frame >= SkillsFrom && Frame % LetGoEvery >= LetGoFrames;
	case ECataclysmAbilitySlot::Ultimate:
		return Frame >= SkillsFrom && (Frame + 200) % LetGoEvery >= LetGoFrames;
	case ECataclysmAbilitySlot::Movement:
		return Frame >= SkillsFrom && (Frame + 400) % LetGoEvery >= LetGoFrames;
	default:
		return false;
	}
}

bool CataclysmFrameBenchmark::BossAbilityBegun(const FString& Line, FString& OutAbility)
{
	static const FString Began(TEXT("Boss) began "));
	const int32 At = Line.Find(Began, ESearchCase::CaseSensitive);
	if (At == INDEX_NONE || !Line.Contains(TEXT("ABILITY: "), ESearchCase::CaseSensitive))
	{
		return false;
	}
	const int32 From = At + Began.Len();
	const int32 To = Line.Find(TEXT(" on "), ESearchCase::CaseSensitive, ESearchDir::FromStart, From);
	if (To == INDEX_NONE || To <= From)
	{
		return false;
	}
	OutAbility = Line.Mid(From, To - From);
	return true;
}

FString CataclysmFrameBenchmark::BossRoundWaitsFor(bool bFloorBuilt, bool bColosseum, bool bLivingBoss, bool bTheBossOfTheRoundBefore)
{
	if (!bFloorBuilt)
	{
		return TEXT("no floor is built");
	}
	if (!bColosseum)
	{
		return TEXT("the floor is not a colosseum");
	}
	if (!bLivingBoss)
	{
		return TEXT("no living boss stands on the colosseum");
	}
	return bTheBossOfTheRoundBefore ? TEXT("the only boss on the colosseum is the one of the round before") : TEXT("");
}

bool CataclysmFrameBenchmark::IsBossLostFromSight(float NotDrawnForSeconds, float WithinTheScreenForSeconds, bool bHidden)
{
	return !bHidden && NotDrawnForSeconds > BossLostSeconds && WithinTheScreenForSeconds > BossLostSeconds;
}

FString CataclysmFrameBenchmark::BossFightSummary(const FBossFightCount& Count)
{
	const auto Listed = [](const TMap<FString, int32>& Of, const TCHAR* Always)
	{
		TArray<FString> Names;
		Of.GetKeys(Names);
		if (Always && !Of.Contains(Always))
		{
			Names.Add(Always);
		}
		Names.Sort();
		TArray<FString> Parts;
		for (const FString& Name : Names)
		{
			Parts.Add(FString::Printf(TEXT("%s %d"), *Name, Of.FindRef(Name)));
		}
		return Parts.IsEmpty() ? FString(TEXT("nothing")) : FString::Join(Parts, TEXT(", "));
	};
	FString Line = FString::Printf(
		TEXT("the boss fight ran %.0f s of game time in %.0f s: %d rounds, %d Reforged. The boss began: %s. The player used: %s. "
			 "BOSS BODY (out of place) lines: %d"),
		Count.GameSeconds, Count.RealSeconds, Count.Rounds, Count.Reforged, *Listed(Count.BossAbilities, nullptr),
		*Listed(Count.PlayerSkills, TEXT("Snatch")), Count.OutOfPlaceLines);
	for (int32 Index = 0; Index < Count.FirstOutOfPlace.Num() && Index < 5; ++Index)
	{
		Line += FString::Printf(TEXT("%s %d) %s"), Index == 0 ? TEXT(". The first:") : TEXT(" |"), Index + 1,
								*Count.FirstOutOfPlace[Index]);
	}
	Line += FString::Printf(TEXT(". %d pictures taken."), Count.Pictures);
	if (Count.UsageFlagLines > 0)
	{
		Line += FString::Printf(TEXT(" Side finding: %d lines of a material drawn as the default one for a missing usage flag, the first: %s"),
								Count.UsageFlagLines, *Count.FirstUsageFlagLine);
	}
	return Line;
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

	/** The scene `boss` reads the log while it plays, and stops before the game closes. Defined with that scene. */
	void StopReadingTheLog();

	void End(uint8 Code, const FString& Why)
	{
		if (GRun->bEnding)
		{
			return;
		}
		GRun->bEnding = true;
		StopReadingTheLog();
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

		// THE PLAYER'S OWN BODY IN ITS GEAR, only when a look is named as the film of the skills names it, so that the figures of earlier runs,
		// which fight with the white figure, stay comparable. What it wears is logged: an item base without a model shows nothing.
		// ITS GEAR IS THE ONE `WearGear` ROLLED: `-CataclysmSkillFilmWears=` is read by the film alone.
		FString Person;
		if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilmLook="), Person, /*bShouldStopOnSeparator=*/false))
		{
			FCataclysmCharacterLook Look;
			if (!CataclysmSkillFilm::LookAsked(Person, Look))
			{
				End(ExitSceneBroke, FString::Printf(TEXT("the look %s is not nine values"), *Person));
				return false;
			}
			State->SetLook(Look);
			FString Seen;
			for (int32 Slot = 0; Slot < static_cast<int32>(CataclysmPlayerFigure::EWornSlot::Count); ++Slot)
			{
				const USkeletalMeshComponent* const Piece = Player.GetMesh() ? CataclysmPlayerFigure::WornIn(Player, *Player.GetMesh(), static_cast<CataclysmPlayerFigure::EWornSlot>(Slot)) : nullptr;
				Seen += FString::Printf(TEXT(" %s;"), Piece ? *GetNameSafe(Piece->GetSkeletalMeshAsset()) : TEXT("-"));
			}
			UE_LOG(LogCataclysm, Display, TEXT("FRAME BENCHMARK PLAYER: the look %s, the body %s, and the figure wears:%s"), *Person,
				   *GetNameSafe(Player.GetMesh() ? Player.GetMesh()->GetSkeletalMeshAsset() : nullptr), *Seen);
		}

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

	// =================================================================================================================
	// THE SCENE `boss`. What it plays and why is in the header, under "THE SCENE boss".
	// =================================================================================================================

	/** Far more than any blow takes, so the player cannot die. */
	constexpr float PlayerCannotDieHealth = 100000000.0f;

	/** Which of two films goes on when both want the camera: the higher. */
	constexpr int32 VolleyFilmRank = 1;
	constexpr int32 ReforgedFilmRank = 2;
	constexpr int32 OutOfPlaceFilmRank = 3;

	/** Reads the log as it is written: what the boss begins, each line that says its body is out of place, and the side finding. */
	struct FBossLogReader : public FOutputDevice
	{
		FBossFightCount* Count = nullptr;
		int32 OutOfPlaceNotYetFilmed = 0;
		bool bReading = false;

		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type, const FName& Category) override
		{
			static const FName Ours(TEXT("LogCataclysm"));
			if (!Count || !Text)
			{
				return;
			}
			if (Category != Ours)
			{
				if (FCString::Strstr(Text, TEXT("missing usage flag")))
				{
					if (Count->UsageFlagLines++ == 0)
					{
						Count->FirstUsageFlagLine = Text;
					}
				}
				return;
			}
			if (FCString::Strstr(Text, TEXT("BOSS BODY (out of place)")))
			{
				++Count->OutOfPlaceLines;
				++OutOfPlaceNotYetFilmed;
				if (Count->FirstOutOfPlace.Num() < 5)
				{
					Count->FirstOutOfPlace.Add(Text);
				}
			}
			else if (FCString::Strstr(Text, FCataclysmHitLog::AbilityStartPrefix))
			{
				FString Ability;
				if (BossAbilityBegun(Text, Ability))
				{
					++Count->BossAbilities.FindOrAdd(Ability);
				}
			}
		}
	};

	struct FBossFilm
	{
		FString Name;
		int32 FramesLeft = 0;
		int32 Every = BossFramesPerPicture;
		int32 Frame = 0;
		int32 Rank = 0;
	};

	enum class EBossStage : uint8
	{
		WaitsForAFloor,
		WaitsForTheBoss,
		Fights,
	};

	struct FBossFight
	{
		EBossStage Stage = EBossStage::WaitsForAFloor;
		/** Frames of fight so far, over all rounds, and when it ends. */
		int32 Frame = 0;
		int32 LastFrame = BossFightSeconds * 60;
		int32 RoundFrames = BossRoundSeconds * 60;
		int32 RoundBeganAt = 0;
		int32 DrawEvery = 1;
		int32 MostPictures = BossMostPictures;
		double WaitsSince = 0.0;
		double FoughtSince = 0.0;
		TWeakObjectPtr<ACataclysmDungeonFloor> Arena;
		TWeakObjectPtr<ACataclysmEnemyCharacter> Boss;
		/** The one the round before fought, whom the next round must not take for its own. */
		TWeakObjectPtr<ACataclysmEnemyCharacter> BossBefore;
		FCataclysmColosseumShape Shape;
		float ShareHeld = -1.0f;
		int32 Leg = -1;
		int32 LegBeganAt = 0;
		FVector Goal = FVector::ZeroVector;
		bool bWalksToTheCentre = false;
		bool bWasLeaping = false;
		bool bWasVolley = false;
		bool bVolleyFilmed = false;
		int32 OutOfPlaceFilmed = 0;
		bool bSaidNoMorePictures = false;
		TMap<ECataclysmAbilitySlot, bool> KeysDown;
		FString Folder;
		FBossFilm Film;
		FBossFightCount Count;
		FBossLogReader Reader;
	};
	TUniquePtr<FBossFight> GBoss;

	void StopReadingTheLog()
	{
		if (GBoss && GBoss->Reader.bReading && GLog)
		{
			GLog->RemoveOutputDevice(&GBoss->Reader);
			GBoss->Reader.bReading = false;
		}
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->bDisableWorldRendering = false;
		}
	}

	/** A weapon of this kind carrying these damage types, into this hand. */
	bool HoldAWeapon(ACataclysmPlayerCharacter& Player, const TCHAR* Kind, const TArray<FName>& Types, ECataclysmGearSlot Hand)
	{
		FCataclysmItem Weapon;
		Weapon.Base = UCataclysmCharacterCreation::ItemBaseFor(UCataclysmItemModifiers::LoadBaseTable(), FName(Kind));
		Weapon.GearLevel = 0;
		Weapon.DamageTypes = Types;
		Weapon.GearLevelAtDrop = 0;
		Weapon.TierAtDrop = 4;
		FCataclysmItem Off;
		FCataclysmItem AlsoOff;
		if (Weapon.Base.IsNone())
		{
			return false;
		}
		const ECataclysmEquipResult Went = Player.GetEquipment()->EquipInto(Weapon, Hand, Off, AlsoOff);
		return Went == ECataclysmEquipResult::Equipped || Went == ECataclysmEquipResult::Swapped;
	}

	/**
	 * The owner's weapons and keys of that fight, from its log ("Weapons and keys: hand 1 Weapon_Whip, hand 2 Weapon_Axe;
	 * Heavy Void_Whip_Special ..."). The log does not say which weapon carried War for Blood and Iron: the whip does here.
	 */
	bool ArmForTheBoss(ACataclysmPlayerState& State, ACataclysmPlayerCharacter& Player)
	{
		// A CHARACTER AS THE FIRST SCENE MAKES ONE, by the creation choice, and then the owner's two weapons in its hands.
		if (!TakeWeapon(State, Player, TEXT("Void_Whip")))
		{
			return false;
		}
		if (!HoldAWeapon(Player, TEXT("Whip"), {FName(TEXT("Void")), FName(TEXT("War"))}, ECataclysmGearSlot::Weapon1)
			|| !HoldAWeapon(Player, TEXT("Axe"), {FName(TEXT("Demonic"))}, ECataclysmGearSlot::Weapon2))
		{
			End(ExitSceneBroke, TEXT("the Void whip or the Demonic axe could not be held"));
			return false;
		}
		const int32 Worn = WearGear(Player);
		const int32 Points = SpendPassives(State);
		struct FOnAKey
		{
			ECataclysmAbilitySlot Key;
			const TCHAR* Row;
		};
		static const FOnAKey Keys[] = {
			{ECataclysmAbilitySlot::Heavy, TEXT("Void_Whip_Special")},	  {ECataclysmAbilitySlot::Special, TEXT("War_All_Aura")},
			{ECataclysmAbilitySlot::Support, TEXT("Demonic_All_Aura")},	  {ECataclysmAbilitySlot::Aura, TEXT("Void_All_Aura")},
			{ECataclysmAbilitySlot::Ultimate, TEXT("Void_Whip_Ultimate")}, {ECataclysmAbilitySlot::Movement, TEXT("Demonic_Axe_Movement")},
		};
		for (const FOnAKey& Skill : Keys)
		{
			FString Refused;
			if (!State.AssignSkill(Skill.Key, FName(Skill.Row), Refused))
			{
				End(ExitSceneBroke, FString::Printf(TEXT("the skill %s was refused on its key: %s"), Skill.Row, *Refused));
				return false;
			}
		}
		// EVERY SKILL THE PLAYER BEGINS IS COUNTED BY ITS NAME, the auras too, so the last line says they were turned on.
		if (UAbilitySystemComponent* Abilities = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Player))
		{
			Abilities->AbilityActivatedCallbacks.AddLambda([](UGameplayAbility* Begun)
			{
				const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Begun);
				if (GBoss && Skill && !Skill->SkillName.IsEmpty())
				{
					++GBoss->Count.PlayerSkills.FindOrAdd(Skill->SkillName);
				}
			});
		}
		UE_LOG(LogCataclysm, Display,
			   TEXT("BOSS FIGHT PLAYER: level %d, a Void and War whip and a Demonic axe, %d of 17 pieces worn, %d passive points spent, "
					"Snatch on Heavy, Blood and Iron on Special, Conflagration on Support, Feeding Dark on Aura, Many Arms on "
					"Ultimate, Emberhaul on Movement"),
			   State.GetCharacterLevel(), Worn, Points);
		return true;
	}

	/** Begins the practice fight, the first or the next: a new arena and a new boss. */
	bool BeginABossRound(FBossFight& Fight, ACataclysmDungeonGameMode& Mode)
	{
		// AS `Cataclysm.PracticeBoss War 4` DOES. Begun again while one is under way, the campaign stays kept as it was
		// (`UCataclysmKeptCampaign::Keep`) and a new run with a new boss is entered.
		const FString Refused = Mode.BeginPracticeFight(ECataclysmType::War, 4);
		if (!Refused.IsEmpty())
		{
			End(ExitSceneBroke, FString::Printf(TEXT("the practice fight did not begin: %s"), *Refused));
			return false;
		}
		Fight.Stage = EBossStage::WaitsForTheBoss;
		Fight.WaitsSince = FPlatformTime::Seconds();
		Fight.BossBefore = Fight.Boss;
		Fight.Boss = nullptr;
		return true;
	}

	void StartABossFilm(FBossFight& Fight, const FString& Name, float Seconds, int32 Every, int32 Rank)
	{
		if (Fight.Film.FramesLeft > 0 && Fight.Film.Rank > Rank)
		{
			UE_LOG(LogCataclysm, Display, TEXT("BOSS FIGHT FILM: %s is not taken, because %s is"), *Name, *Fight.Film.Name);
			return;
		}
		if (Fight.Film.FramesLeft > 0)
		{
			UE_LOG(LogCataclysm, Display, TEXT("BOSS FIGHT FILM: %s ends %d frames early for %s"), *Fight.Film.Name,
				   Fight.Film.FramesLeft, *Name);
			// A VOLLEY CUT SHORT is taken again at the next one.
			Fight.bVolleyFilmed = Fight.bVolleyFilmed && Fight.Film.Rank != VolleyFilmRank;
		}
		Fight.Film = FBossFilm();
		Fight.Film.Name = Name;
		Fight.Film.FramesLeft = FMath::RoundToInt(Seconds * 60.0f);
		Fight.Film.Every = Every;
		Fight.Film.Rank = Rank;
		IFileManager::Get().MakeDirectory(*(Fight.Folder / Name), /*Tree=*/true);
		UE_LOG(LogCataclysm, Display, TEXT("BOSS FIGHT FILM: %s begins at %.2f s of the fight, a picture every %d frames for %.1f s, in %s"),
			   *Name, Fight.Frame * SecondsPerFrame, Every, Seconds, *(Fight.Folder / Name));
	}

	/** One frame of the film that runs. True when this frame's picture was asked for, so the frame must be drawn. */
	bool StepTheBossFilm(FBossFight& Fight)
	{
		FBossFilm& Film = Fight.Film;
		if (Film.FramesLeft <= 0)
		{
			return false;
		}
		bool bAsked = false;
		if (Film.Frame % Film.Every == 0)
		{
			if (Fight.Count.Pictures < Fight.MostPictures)
			{
				// THE PICTURE IS OF THE NEXT FRAME DRAWN, the game's own camera, without the interface over it.
				FScreenshotRequest::RequestScreenshot(Fight.Folder / Film.Name / FString::Printf(TEXT("%04d.png"), Film.Frame / Film.Every),
													  /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
				++Fight.Count.Pictures;
				bAsked = true;
			}
			else if (!Fight.bSaidNoMorePictures)
			{
				Fight.bSaidNoMorePictures = true;
				UE_LOG(LogCataclysm, Warning, TEXT("BOSS FIGHT FILM: %d pictures are taken, and no more in this run"), Fight.MostPictures);
			}
		}
		++Film.Frame;
		--Film.FramesLeft;
		return bAsked;
	}

	ACataclysmEnemyCharacter* BossOf(const ACataclysmDungeonGameMode& Mode)
	{
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
		{
			if (IsValid(Enemy) && Enemy->IsBoss() && !UCataclysmSkillEffects::IsDead(Enemy))
			{
				return Enemy.Get();
			}
		}
		return nullptr;
	}

	/** One frame of the fight. False when the run has ended. */
	bool FightTheBoss(FBossFight& Fight, ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, ACataclysmEnemyCharacter& Boss)
	{
		ACataclysmPlayerController* Controller = Cast<ACataclysmPlayerController>(Player.GetController());
		UCataclysmAbilitySystemComponent* Abilities = Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Player));
		UAbilitySystemComponent* His = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Boss);
		if (!Controller || !Abilities || !His)
		{
			End(ExitSceneBroke, TEXT("the player lost its controller, or it or the boss its ability system"));
			return false;
		}

		// THE PLAYER CANNOT DIE, and never runs dry.
		if (Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) < PlayerCannotDieHealth * 0.5f)
		{
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), PlayerCannotDieHealth);
		}
		Fill(*Abilities, UCataclysmVitalAttributeSet::GetHealthAttribute(), UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		Fill(*Abilities, UCataclysmVitalAttributeSet::GetManaAttribute(), UCataclysmVitalAttributeSet::GetMaxManaAttribute());
		Fill(*Abilities, UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
			 UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute());

		// THE BOSS'S HEALTH IS HELD: put to its share as each life begins, and filled again once the player's hits have
		// it a tenth of his maximum under that.
		const float RoundSeconds = static_cast<float>((Fight.Frame - Fight.RoundBeganAt) * SecondsPerFrame);
		const float Share = BossHealthShareAt(RoundSeconds);
		const float HisMost = His->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		const float HisNow = His->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		if (HisMost > 0.0f && (Share != Fight.ShareHeld || HisNow < HisMost * (Share - BossHealthBandShare)))
		{
			His->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), HisMost * Share);
			Boss.RefreshPhase();
			if (Share != Fight.ShareHeld)
			{
				UE_LOG(LogCataclysm, Display, TEXT("BOSS FIGHT HEALTH: %.0f s into round %d the boss's health is put to %.0f %%, phase %d"),
					   RoundSeconds, Fight.Count.Rounds, 100.0f * Share, Boss.CurrentPhase());
			}
			Fight.ShareHeld = Share;
		}

		// WHAT IS FILMED: each Reforged from its leap on, the first Volley, the first lines that say his body is out of place.
		const ACataclysmWarlordCharacter* Warlord = Cast<ACataclysmWarlordCharacter>(&Boss);
		const bool bLeaps = Warlord && Warlord->IsLeaping();
		const bool bReforging = Warlord && (bLeaps || Warlord->IsStone());
		if (bLeaps && !Fight.bWasLeaping)
		{
			++Fight.Count.Reforged;
			StartABossFilm(Fight, FString::Printf(TEXT("reforged_%03d"), Fight.Count.Reforged), BossReforgedFilmSeconds,
						   Fight.Count.Reforged <= BossReforgedFilmsInFull ? BossFramesPerPicture : BossFramesPerLaterPicture,
						   ReforgedFilmRank);
		}
		Fight.bWasLeaping = bLeaps;
		const bool bVolley = Warlord && Warlord->IsVolleyWarning();
		if (bVolley && !Fight.bWasVolley && !Fight.bVolleyFilmed && Fight.Film.FramesLeft <= 0)
		{
			Fight.bVolleyFilmed = true;
			StartABossFilm(Fight, TEXT("volley"), BossVolleyFilmSeconds, BossFramesPerPicture, VolleyFilmRank);
		}
		Fight.bWasVolley = bVolley;
		for (; Fight.Reader.OutOfPlaceNotYetFilmed > 0; --Fight.Reader.OutOfPlaceNotYetFilmed)
		{
			if (Fight.OutOfPlaceFilmed < BossOutOfPlaceFilms)
			{
				++Fight.OutOfPlaceFilmed;
				StartABossFilm(Fight, FString::Printf(TEXT("out_of_place_%d"), Fight.OutOfPlaceFilmed), BossOutOfPlaceFilmSeconds,
							   BossFramesPerPicture, OutOfPlaceFilmRank);
			}
		}
		const bool bPictureAsked = StepTheBossFilm(Fight);

		// WHERE HIS BODY IS, EACH SECOND, with everything the line measures, beside the lines he writes himself.
		if (Fight.Frame % 60 == 0)
		{
			UE_LOG(LogCataclysm, Log, TEXT("%s"), *Boss.BossBodyLine(TEXT("each second of the played fight")));
		}

		// AND THE RUN FAILS WHEN HE IS LOST: not drawn for over 2 s though he has stood within the screen as long. What
		// was counted until then is said with it.
		const ACataclysmEnemyCharacter::FBodySeen Seen = Boss.BodySeenNow();
		if (IsBossLostFromSight(Seen.UnseenForSeconds, Seen.OnScreenForSeconds, Seen.bActorHidden || Seen.bMeshHidden))
		{
			Fight.Count.GameSeconds = static_cast<float>(Fight.Frame * SecondsPerFrame);
			Fight.Count.RealSeconds = static_cast<float>(FPlatformTime::Seconds() - Fight.FoughtSince);
			End(ExitSceneBroke,
				FString::Printf(TEXT("THE BOSS WAS LOST FROM SIGHT %.1f s into round %d (%.1f s of the fight): not drawn for %.1f s though "
									 "he has stood within the screen for %.1f s. %s | Until then: %s"),
								RoundSeconds, Fight.Count.Rounds, Fight.Count.GameSeconds, Seen.UnseenForSeconds,
								Seen.OnScreenForSeconds, *Boss.BossBodyLine(TEXT("lost from sight")), *BossFightSummary(Fight.Count)));
			return false;
		}

		// THE WALK, by the movement keys: toward him, away, across the centre stone, round him; and to the stone's edge
		// while he leaps there and is stone, where the camera has him.
		const FVector At = Player.GetActorLocation();
		const FVector Him = Boss.GetActorLocation();
		if (Fight.Leg < 0 || bReforging != Fight.bWalksToTheCentre || Fight.Frame - Fight.LegBeganAt >= BossWalkLegFrames
			|| (!bReforging && FVector::Dist2D(At, Fight.Goal) < 80.0))
		{
			++Fight.Leg;
			Fight.LegBeganAt = Fight.Frame;
			Fight.bWalksToTheCentre = bReforging;
			if (bReforging)
			{
				const FVector Out = (At - Fight.Shape.Centre).GetSafeNormal2D();
				Fight.Goal = Fight.Shape.Centre + (Out.IsNearlyZero() ? FVector::ForwardVector : Out) * 450.0;
			}
			else
			{
				Fight.Goal = BossWalkGoal(Fight.Leg, At, Him, Fight.Shape);
			}
		}
		const FVector Way = (Fight.Goal - At).GetSafeNormal2D();
		if (FVector::Dist2D(At, Fight.Goal) >= 80.0 && !Way.IsNearlyZero())
		{
			// THE KEYS' AXES: X is east, the world's Y, and Y is north, the world's X.
			Controller->SteerByAKeyForTest(FVector2D(Way.Y, Way.X));
		}

		// THE CURSOR ON HIM, the basic attack three times a second, and the keys.
		Controller->PointCursorForTest(&Boss, Him);
		if (Fight.Frame % 20 == 0)
		{
			Controller->TrySwingAtForTest(&Boss);
		}
		for (const ECataclysmAbilitySlot Slot :
			 {ECataclysmAbilitySlot::Heavy, ECataclysmAbilitySlot::Special, ECataclysmAbilitySlot::Support,
			  ECataclysmAbilitySlot::Aura, ECataclysmAbilitySlot::Ultimate, ECataclysmAbilitySlot::Movement})
		{
			bool& bDown = Fight.KeysDown.FindOrAdd(Slot, false);
			const bool bShouldBe = IsBossKeyDown(Slot, Fight.Frame);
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

		// ONE FRAME IN `DrawEvery` IS DRAWN, and every frame while pictures are taken.
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->bDisableWorldRendering =
				Fight.DrawEvery > 1 && !bPictureAsked && Fight.Film.FramesLeft <= 0 && Fight.Frame % Fight.DrawEvery != 0;
		}

		++Fight.Frame;
		if (Fight.Frame >= Fight.LastFrame)
		{
			Fight.Count.GameSeconds = static_cast<float>(Fight.Frame * SecondsPerFrame);
			Fight.Count.RealSeconds = static_cast<float>(FPlatformTime::Seconds() - Fight.FoughtSince);
			End(0, BossFightSummary(Fight.Count));
			return false;
		}
		if (Fight.Frame - Fight.RoundBeganAt >= Fight.RoundFrames)
		{
			// THE NEXT BOSS, as the owner begins the practice fight again.
			return BeginABossRound(Fight, Mode);
		}
		return true;
	}

	bool BossTick(float)
	{
		FRun& Run = *GRun;
		FBossFight& Fight = *GBoss;
		if (Run.bEnding)
		{
			return false;
		}
		UWorld* World = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
			Mode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
			const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
			Player = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
			if (Mode && Player)
			{
				break;
			}
		}
		const bool bFloor = Mode && Player && World->HasBegunPlay() && Mode->CurrentFloor && Mode->CurrentFloor->IsBuilt();

		if (Fight.Stage == EBossStage::WaitsForAFloor)
		{
			if (!bFloor)
			{
				if (FPlatformTime::Seconds() - Run.StartedAt > MostSecondsToAFloor)
				{
					End(ExitNoFloor, TEXT("no dungeon floor with a player on it appeared; start it on /Game/Maps/L_Dungeon"));
					return false;
				}
				return true;
			}
			ACataclysmPlayerState* State = Player->GetPlayerState<ACataclysmPlayerState>();
			if (!State || !Player->GetEquipment())
			{
				End(ExitSceneBroke, TEXT("the player has no player state or no equipment"));
				return false;
			}
			if (!ArmForTheBoss(*State, *Player))
			{
				return false;
			}
			// THE FIGHT ITSELF IS WHAT `Cataclysm.PracticeBoss War 4` OPENS, AND NOTHING SET BY HAND: the seed, the floor
			// number, the layout and the enemy scale that `Prepare` fixed for the first floor go back to what an
			// ordinary start has, so each round's boss is drawn as the owner's was.
			if (!Set(TEXT("Cataclysm.DungeonSeed"), TEXT("0")) || !Set(TEXT("Cataclysm.DungeonFloor"), TEXT("0"))
				|| !Set(TEXT("Cataclysm.DungeonLayout"), TEXT("-1")) || !Set(TEXT("Cataclysm.DungeonEnemyScale"), TEXT("-1")))
			{
				End(ExitSceneBroke, TEXT("a console variable the scene needs is gone"));
				return false;
			}
			if (GLog)
			{
				Fight.Reader.Count = &Fight.Count;
				Fight.Reader.bReading = true;
				GLog->AddOutputDevice(&Fight.Reader);
			}
			LogSettings();
			Fight.FoughtSince = FPlatformTime::Seconds();
			return BeginABossRound(Fight, *Mode);
		}

		if (Fight.Stage == EBossStage::WaitsForTheBoss)
		{
			// THE FLOOR MAY BE GONE FOR SOME FRAMES while the arena is built: that is waited for, not a failure. THE ROUND IS
			// KNOWN BY ITS BOSS AND NOT BY ITS FLOOR, which a practice fight begun again builds on again (`BossRoundWaitsFor`).
			ACataclysmEnemyCharacter* const Boss = bFloor ? BossOf(*Mode) : nullptr;
			const FString WaitsFor = BossRoundWaitsFor(bFloor, bFloor && Mode->CurrentFloor->IsColosseum(), Boss != nullptr,
													   Boss && Boss == Fight.BossBefore.Get());
			if (!WaitsFor.IsEmpty())
			{
				if (FPlatformTime::Seconds() - Fight.WaitsSince > BossRoundWaitSeconds)
				{
					End(ExitNoFloor, FString::Printf(TEXT("round %d did not begin within %.0f s of real time: %s"),
													 Fight.Count.Rounds + 1, BossRoundWaitSeconds, *WaitsFor));
					return false;
				}
				return true;
			}
			Fight.Arena = Mode->CurrentFloor;
			Fight.Boss = Boss;
			Fight.Shape = Mode->CurrentFloor->ColosseumShape();
			Fight.RoundBeganAt = Fight.Frame;
			Fight.ShareHeld = -1.0f;
			Fight.Leg = -1;
			Fight.bWasLeaping = false;
			Fight.bWasVolley = false;
			++Fight.Count.Rounds;
			Fight.Stage = EBossStage::Fights;
			UE_LOG(LogCataclysm, Display,
				   TEXT("BOSS FIGHT ROUND %d: %s on a colosseum centred (%.0f, %.0f, %.0f), the player at (%.0f, %.0f, %.0f), %.0f s of "
						"the fight played"),
				   Fight.Count.Rounds, *GetNameSafe(Boss), Fight.Shape.Centre.X, Fight.Shape.Centre.Y, Fight.Shape.Centre.Z,
				   Player->GetActorLocation().X, Player->GetActorLocation().Y, Player->GetActorLocation().Z,
				   Fight.Frame * SecondsPerFrame);
			return true;
		}

		if (!bFloor || UCataclysmSkillEffects::IsDead(Player))
		{
			End(ExitSceneBroke, FString::Printf(TEXT("the player died or the floor went on frame %d of the fight"), Fight.Frame));
			return false;
		}
		ACataclysmEnemyCharacter* Boss = Fight.Boss.Get();
		if (!Boss || UCataclysmSkillEffects::IsDead(Boss) || Mode->CurrentFloor != Fight.Arena.Get())
		{
			// HE SHOULD NOT DIE, his health being held. Said, and the next one begun, so a long run is not lost.
			UE_LOG(LogCataclysm, Warning, TEXT("BOSS FIGHT: the boss died or its arena went %.0f s into round %d; the next begins"),
				   (Fight.Frame - Fight.RoundBeganAt) * SecondsPerFrame, Fight.Count.Rounds);
			return BeginABossRound(Fight, *Mode);
		}
		return FightTheBoss(Fight, *Mode, *Player, *Boss);
	}

	/** The scene `boss`'s own values, read once. */
	void PrepareTheBossFight()
	{
		GBoss = MakeUnique<FBossFight>();
		FBossFight& Fight = *GBoss;
		int32 Seconds = BossFightSeconds;
		int32 Round = BossRoundSeconds;
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBenchmarkSeconds="), Seconds);
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBenchmarkRound="), Round);
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBenchmarkDrawEvery="), Fight.DrawEvery);
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBenchmarkPictures="), Fight.MostPictures);
		Fight.LastFrame = FMath::Max(Seconds, 1) * 60;
		// A ROUND AT LEAST AS LONG AS BOTH REFORGED TAKE: the third life begins 63 s in and its stone lasts to 69.
		Fight.RoundFrames = FMath::Max(Round, 75) * 60;
		Fight.DrawEvery = FMath::Clamp(Fight.DrawEvery, 1, BossMostDrawEvery);
		Fight.MostPictures = FMath::Max(Fight.MostPictures, 0);
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBenchmarkOut="), Fight.Folder);
		if (Fight.Folder.IsEmpty())
		{
			Fight.Folder = FPaths::ProjectSavedDir() / TEXT("BossFight");
		}
		UE_LOG(LogCataclysm, Display,
			   TEXT("BOSS FIGHT: %d s of game time, a boss every %d s, the world drawn in one frame of %d, at most %d pictures, into %s"),
			   Fight.LastFrame / 60, Fight.RoundFrames / 60, Fight.DrawEvery, Fight.MostPictures, *Fight.Folder);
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
		const bool bBoss = Scene == TEXT("boss");
		if (Scene != TEXT("fight") && !bBoss)
		{
			End(ExitBadScene, FString::Printf(TEXT("there is no scene called \"%s\"; there are fight and boss"), *Scene));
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
			// THE OWNER'S CHARACTER IN THAT FIGHT WAS LEVEL 50 ("character level 50" in its log).
			&& Set(TEXT("Cataclysm.DungeonEnemyScale"), TEXT("1")) && Set(TEXT("Cataclysm.PlayerLevel"), bBoss ? TEXT("50") : TEXT("100"))
			&& Set(TEXT("r.VSync"), TEXT("0")) && Set(TEXT("t.MaxFPS"), TEXT("0"))
			&& Set(TEXT("csv.CompressionMode"), TEXT("0"));
		if (!bAllSet)
		{
			End(ExitBadScene, TEXT("a console variable the scene needs is gone"));
			return;
		}
		FApp::SetFixedDeltaTime(SecondsPerFrame);
		FApp::SetUseFixedTimeStep(true);

		if (bBoss)
		{
			PrepareTheBossFight();
		}
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmFrameBenchmark"), 0.0f, bBoss ? &BossTick : &Tick);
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
