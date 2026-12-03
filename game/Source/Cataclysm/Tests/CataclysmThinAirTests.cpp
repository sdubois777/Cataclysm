// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmTargetCandidates.h"
#include "Data/CataclysmDataRows.h"
#include "Interface/CataclysmPlayerEffects.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"

/**
 * THIN AIR AND CALCULATED, the C5 plan, accepted as written by the coordinating session on 2026-11-25; THIN AIR AS THE
 * SABOTEUR REWORK OF 2026-12-02 REWROTE IT on the owner's ruling 4: "While moving, +15% evasion chance and enemies more
 * than 10 metres away cannot target you."
 *
 * WHAT IS EXERCISED THROUGH ITS REAL SITE: a creature's search for the nearest hostile
 * (`UCataclysmTargetCandidates::NearestHostile`, which `ACataclysmEnemyController::ChooseTarget` asks on every think),
 * and the player's effects line (`UCataclysmPlayerEffects::EntriesFor`). Moving and a landed blow are told to the
 * player's ability system as the movement sampler and the damage step tell it (`NoteMovedMetres`, `NoteDidNotMove`,
 * `NoteHitTaken`). THE ROWS are read through THE GENERATED TABLE and judged by the pipeline.
 *
 * Helper types and functions are named after the subject, so no unity build meets two of one name.
 */
namespace CataclysmThinAirTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	constexpr float ThinAirMetre = 100.0f;

	/** A player on the players' side at the origin, on its player state. */
	struct FThinAirPlayer
	{
		explicit FThinAirPlayer(UWorld* World)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Character)
			{
				return;
			}
			Character->SetPlayerState(State);
			Character->OnRep_PlayerState();
			Character->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
			System = State->GetCataclysmAbilitySystemComponent();
		}

		bool IsUsable() const { return Character && System; }

		/** REPLACES THE WHOLE STAT LINE with Thin Air's metres, or with nothing for 0. */
		void Holds(float BeyondMetres) const
		{
			TMap<FName, FCataclysmStatInputs> Stats;
			if (BeyondMetres > 0.0f)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = ECataclysmStatBucket::Flat;
				Row.Source = ECataclysmModifierSource::PassiveKeystone;
				Row.Value = BeyondMetres;
				FCataclysmStatInputs& Line =
					Stats.FindOrAdd(FName(UCataclysmAbilitySystemComponent::CannotBeTargetedBeyondMetresWhileMovingStat));
				Line.Base = 0.0f;
				Line.Modifiers.Add(Row);
			}
			System->SetStatInputs(MoveTemp(Stats));
		}

		/** Whether the effects line shows "Thin Air". */
		bool ShowsThinAir() const
		{
			return UCataclysmPlayerEffects::EntriesFor(Character).ContainsByPredicate(
				[](const FCataclysmPlayerEffect& Entry) { return Entry.Name == TEXT("Thin Air"); });
		}

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** What `Creature`'s search for the nearest hostile within 20 m finds: wider than Thin Air's 10 m. */
	AActor* ThinAirFoundBy(UWorld* World, const ACataclysmEnemyCharacter* Creature)
	{
		UCataclysmTargetCandidates* Candidates = UCataclysmTargetCandidates::In(World);
		return Candidates ? Candidates->NearestHostile(Creature, Creature->GetActorLocation(), 20.0f * ThinAirMetre)
						  : nullptr;
	}

	/** What the generated rows of `Node` at `Points` give `Stat`, judged by the pipeline, moving or not. */
	FCataclysmStatBreakdown ThinAirGenerated(const UDataTable* Nodes, const UDataTable* Effects, const TCHAR* Node,
											 int32 Points, const TCHAR* Stat, bool bMoving = false)
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(Node), Points);
		const TMap<FName, TArray<FCataclysmStatModifier>> Granted =
			UCataclysmPassiveTree::ModifiersFor(Allocation, Nodes, Effects, {FName(TEXT("War"))});
		const TArray<FCataclysmStatModifier>* Rows = Granted.Find(FName(Stat));
		FCataclysmStatConditions Conditions;
		Conditions.bIsMoving = bMoving;
		return Rows ? UCataclysmStatPipeline::Evaluate(0.0f, *Rows, FGameplayTagContainer(), Conditions)
					: FCataclysmStatBreakdown();
	}
}

#define CATACLYSM_THIN_AIR_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// Thin Air
// ---------------------------------------------------------------------------

CATACLYSM_THIN_AIR_TEST(FCataclysmThinAirSearchTest,
	"Cataclysm.ThinAir.AMovingPlayerIsPassedOverByACreaturesSearchFromBeyondTenMetres")
{
	using namespace CataclysmThinAirTest;
	// A CREATURE 11 M FROM A PLAYER, and nothing else hostile to it, searching 20 m. THE CONTROLS: without Thin Air a
	// moving player is found; with it, a player standing still is found. With it and moving, the search finds nothing,
	// and the effects line shows "Thin Air". The creature moved to 9 m finds the player, the rule's other side. A landed
	// blow no longer breaks it: back at 11 m the player is still passed over (the rework dropped the old clause).
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FThinAirPlayer Player(World);
	ACataclysmEnemyCharacter* Creature =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector(11.0f * ThinAirMetre, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()) || !TestNotNull(TEXT("set-up: a creature"), Creature)
		|| !TestNotNull(TEXT("set-up: the world has the target lists"), UCataclysmTargetCandidates::In(World)))
	{
		return false;
	}
	Creature->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
	AActor* const Them = Player.Character;

	Player.Holds(0.0f);
	Player.System->NoteMovedMetres(1.0f);
	TestEqual(TEXT("control: without Thin Air a moving player 11 m away is found"), ThinAirFoundBy(World, Creature), Them);
	TestFalse(TEXT("control: and nothing is shown"), Player.ShowsThinAir());

	Player.Holds(10.0f);
	Player.System->NoteDidNotMove();
	TestEqual(TEXT("control: with it a player standing still 11 m away is found"), ThinAirFoundBy(World, Creature), Them);
	TestFalse(TEXT("control: and nothing is shown while standing still"), Player.ShowsThinAir());

	Player.System->NoteMovedMetres(1.0f);
	TestNull(TEXT("with it and moving, a searcher 11 m away finds nothing"), ThinAirFoundBy(World, Creature));
	TestTrue(TEXT("and the effects line shows Thin Air"), Player.ShowsThinAir());

	Creature->SetActorLocation(FVector(9.0f * ThinAirMetre, 0.0f, 0.0f));
	TestEqual(TEXT("a searcher 9 m away finds the moving player"), ThinAirFoundBy(World, Creature), Them);

	Creature->SetActorLocation(FVector(11.0f * ThinAirMetre, 0.0f, 0.0f));
	Player.System->NoteHitTaken(/*bLanded=*/true);
	World->TimeSeconds += 0.5f;
	TestNull(TEXT("a landed blow does not break it: 11 m away still finds nothing"), ThinAirFoundBy(World, Creature));
	return true;
}

// ---------------------------------------------------------------------------
// The rows, as the game loads them
// ---------------------------------------------------------------------------

CATACLYSM_THIN_AIR_TEST(FCataclysmThinAirRowsTest,
	"Cataclysm.ThinAir.TheGeneratedRowsGiveThinAirAndCalculatedTheirFigures")
{
	using namespace CataclysmThinAirTest;
	// THE GENERATED ROWS, judged by the pipeline. Thin Air at its one point: 15 evasion while moving and none standing
	// still (the control), and 10 metres. Calculated: 25 maximum Fervour and no increase at 5 points (the control), 30
	// and 10% increased at 6 (the ruled rewording).
	const UDataTable* Nodes = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* Effects = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("set-up: the node table loads"), Nodes)
		|| !TestNotNull(TEXT("set-up: the effect table loads"), Effects))
	{
		return false;
	}
	const TCHAR* ThinAir = TEXT("Saboteur_basic_trunk_013");
	const TCHAR* Calculated = TEXT("Saboteur_basic_trunk_003");
	const int32 ThinAirRows = UCataclysmPassiveTree::EffectsFor(Effects, FName(ThinAir)).Num();
	const int32 CalculatedRows = UCataclysmPassiveTree::EffectsFor(Effects, FName(Calculated)).Num();
	if (ThinAirRows != 2 || CalculatedRows != 2)
	{
		AddError(FString::Printf(
			TEXT("DT_PassiveEffects holds %d and %d rows for Thin Air and Calculated, not 2 and 2. If "
				 "game/Data/PassiveEffects.csv has them, the asset is older than the CSV: run  python "
				 "tools/run_editor_python.py tools/generate_datatable_assets.py"),
			ThinAirRows, CalculatedRows));
		return false;
	}
	TestEqual(TEXT("Thin Air: 15 evasion while moving"),
			  ThinAirGenerated(Nodes, Effects, ThinAir, 1, TEXT("evasion"), /*bMoving=*/true).Final, 15.0f, 0.001f);
	TestEqual(TEXT("control: and none standing still"),
			  ThinAirGenerated(Nodes, Effects, ThinAir, 1, TEXT("evasion"), /*bMoving=*/false).Final, 0.0f, 0.001f);
	TestEqual(TEXT("and 10 metres"),
			  ThinAirGenerated(Nodes, Effects, ThinAir, 1,
							   UCataclysmAbilitySystemComponent::CannotBeTargetedBeyondMetresWhileMovingStat).Final,
			  10.0f, 0.001f);
	const FCataclysmStatBreakdown AtFive = ThinAirGenerated(Nodes, Effects, Calculated, 5, TEXT("class_resource"));
	const FCataclysmStatBreakdown AtSix = ThinAirGenerated(Nodes, Effects, Calculated, 6, TEXT("class_resource"));
	TestEqual(TEXT("control: Calculated at 5 points, 25 maximum Fervour"), AtFive.Flat, 25.0f, 0.001f);
	TestEqual(TEXT("control: and no increase"), AtFive.SumOfIncreases, 0.0f, 0.001f);
	TestEqual(TEXT("Calculated at 6 points, 30 maximum Fervour"), AtSix.Flat, 30.0f, 0.001f);
	TestEqual(TEXT("and 10% increased"), AtSix.SumOfIncreases, 10.0f, 0.001f);
	return true;
}

#undef CATACLYSM_THIN_AIR_TEST

#endif // WITH_AUTOMATION_TESTS
