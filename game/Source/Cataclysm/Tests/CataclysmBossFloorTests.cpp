// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmTaunt.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSplineEffect.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Character/CataclysmCenturionCharacter.h"
#include "Character/CataclysmAbyssalWardenCharacter.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmWarCreatureCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmWarlordCharacter.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmFloorHazardSource.h"
#include "Dungeon/CataclysmDungeonModifierTable.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCreaturePanel.h"
#include "Interface/CataclysmFloorModifierPanelLayout.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameMode.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestSkip.h"
#include "Misc/App.h"
#include "UObject/SoftObjectPath.h"

/**
 * The last floor of the Cataclysm boss dungeon, issue #1324 slice 6d. Since 2026-11-03.
 *
 * `docs/Cataclysm_GDD_v2.md` section VIII: "A Cataclysm Boss is placed, not drawn". So the Gatekeeper the population
 * places at the exit of that dungeon's last floor stands at the Cataclysm Boss rung, 5. Every other floor's boss stands at
 * the Boss rung, 4, since issue #3047 (2026-12-02); before then it drew its rung. And ruling R5 of 2026-11-02 by the coordinating session: "the last floor's stairs stay sealed until
 * the Cataclysm Boss dies" -- any death, the player's kill or anything else.
 *
 * EVERY FIXTURE'S STARTING STATE, AND WHERE IT COMES FROM:
 * - the run is `UCataclysmEmpireRun::Begin(1)` and one `AdvanceDay`, as the Heavenly Core's tests build theirs, and a
 *   dungeon of it is taken and rewritten: its depth, its kind, its sub-type, and no modifiers, so its floors draw none.
 *   ONE DUNGEON IS ENOUGH: a test that walks two kinds rewrites the same one twice, so no test needs the opening wave
 *   to have put more than one dungeon that is not a Cow Level on the board;
 * - except the test of the earned boss dungeon, which clears the run's quests by hand until
 *   `UCataclysmEmpireRun::OpenCataclysmDungeonIfEarned` opens the real one (issue #1324 slice 6b) -- on no city, 100
 *   to 150 floors deep -- and then takes its modifiers off and makes it plain, for the same reason;
 * - `EnemyScale` is 0, so the population places the boss at the exit and nothing else
 *   (`FCataclysmFloorPopulator::Populate` places the boss before it asks the density for anything);
 * - the player is a possessed `ACataclysmPlayerCharacter` at the world's origin, with no gear.
 * NOTHING HERE ASSERTS A HEALTH OR A SCORE: the boss is priced by the existing score model through its rung, and the
 * figures are the score model's own tests'.
 */
namespace CataclysmBossFloorTest
{
	/** A player character possessed by a controller, as the dungeon game mode finds one. */
	struct FBossFloorPlayer
	{
		explicit FBossFloorPlayer(UWorld* World)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (State && Controller && Character)
			{
				Controller->SetPlayerState(State);
				Controller->Possess(Character);
			}
		}

		bool IsUsable() const { return State && Controller && Character && Character->GetAbilitySystemComponent(); }

		ACataclysmPlayerState* State = nullptr;
		APlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
	};

	/**
	 * Takes the first dungeon of the run that is not a Cow Level, makes it `Floors` deep, of this kind and sub-type and
	 * carrying no modifiers, and enters it. Answers its identifier, or `INDEX_NONE`. A second call takes the same
	 * dungeon again, so one dungeon on the board is all any test here needs.
	 *
	 * AND THE CATACLYSM BOSS IT PLACES STOPS WAITING FOR THE PLAYER'S FIRST ACTION unless `bWakeTheBoss` is false, so
	 * every test written before the wait (2026-12-11) meets the fight as it was. Only the wait's own tests leave it.
	 *
	 * `SentBy` other than `None` names who sent the dungeon, which otherwise keeps the board's sender. War creature
	 * squads slice S2, 2026-12-12: a War floor's boss is the Champion rather than a Gatekeeper.
	 */
	int32 EnterBossFloorDungeon(FAutomationTestBase& Test, ACataclysmDungeonGameMode* Mode, UCataclysmEmpireRun* Run,
								int32 Floors, ECataclysmDungeonType Type, ECataclysmDungeonSubType SubType,
								bool bWakeTheBoss = true, ECataclysmType SentBy = ECataclysmType::None)
	{
		int32 Chosen = INDEX_NONE;
		for (int32 Index = 0; Index < Run->Dungeons.Num() && Chosen == INDEX_NONE; ++Index)
		{
			if (Run->Dungeons[Index].SubType != ECataclysmDungeonSubType::CowLevel)
			{
				Chosen = Index;
			}
		}
		if (!Test.TestTrue(TEXT("set-up: the run has a dungeon to walk"), Chosen != INDEX_NONE))
		{
			return INDEX_NONE;
		}

		FCataclysmDungeon& Dungeon = Run->Dungeons[Chosen];
		Dungeon.Floors = Floors;
		Dungeon.Type = Type;
		Dungeon.SubType = SubType;
		Dungeon.Modifiers.Reset();
		Dungeon.ModifierScore = 0.0f;
		if (SentBy != ECataclysmType::None)
		{
			Dungeon.Cataclysm = SentBy;
		}
		const int32 DungeonId = Dungeon.DungeonId;
		if (!Test.TestTrue(TEXT("set-up: the dungeon was entered"), Mode->EnterEmpireDungeon(DungeonId)))
		{
			return INDEX_NONE;
		}
		if (bWakeTheBoss)
		{
			Mode->WakeTheCataclysmBoss(TEXT("the test's set-up"));
		}
		return DungeonId;
	}

	/**
	 * The floor's Gatekeeper, the one the population placed at the exit, or null: on a Demonic floor that is no arena the
	 * Abyssal Warden, which stands in its place since 2026-12-23. Never War's Champion.
	 */
	ACataclysmEnemyCharacter* BossFloorGatekeeper(const ACataclysmDungeonGameMode* Mode)
	{
		for (ACataclysmEnemyCharacter* Enemy : Mode->FloorEnemies)
		{
			if (IsValid(Enemy)
				&& (Enemy->IsA<ACataclysmGatekeeperCharacter>() || Enemy->IsA<ACataclysmAbyssalWardenCharacter>()))
			{
				return Enemy;
			}
		}
		return nullptr;
	}

	/** The panel's line for the Cataclysm Boss, as the panel would draw it, or empty when the panel lists none. */
	FString BossFloorPanelLine(const ACataclysmDungeonGameMode* Mode)
	{
		using Layout = UCataclysmFloorModifierPanelLayout;
		const TArray<FCataclysmFloorModifierLine> Lines = Layout::LinesFor(
			Mode->RowsTheFloorPanelLists(), UCataclysmDungeonModifierTable::LoadDungeonModifierTable(),
			Mode->LiveCountsForTheFloor());
		for (const FCataclysmFloorModifierLine& Line : Lines)
		{
			if (Line.bIsTheCataclysmBoss)
			{
				return Layout::NameLineFor(Line);
			}
		}
		return FString();
	}

	/**
	 * Makes one blow or one loss certain to kill the boss: its drawn modifiers taken off (a Sacrificial Bond keeps
	 * only a share of a blow), no evasion, block or retaliation, no energy shield, and one point of health.
	 */
	void ReadyTheBossToDie(ACataclysmEnemyCharacter* Boss)
	{
		Boss->ModifierRows.Reset();
		Boss->ApplyStartingAttributes();
		if (UAbilitySystemComponent* Abilities = Boss->GetAbilitySystemComponent())
		{
			Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetRetaliationAttribute(), 0.0f);
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
		}
	}

	/** The world, the game mode, the player and the run every test here starts from. */
	struct FBossFloorScene
	{
		UWorld* World = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;
		UCataclysmEmpireRun* Run = nullptr;
	};

	FBossFloorScene MakeBossFloorScene(UWorld* World)
	{
		FBossFloorScene Out;
		Out.World = World;
		Out.Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
		Out.Run = NewObject<UCataclysmEmpireRun>();
		if (Out.Mode && Out.Run)
		{
			const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
			Out.Run->Begin(1);
			Out.Run->AdvanceDay();
			Out.Mode->SetEmpireRunForTests(Out.Run);
			// THE BOSS AND NOTHING ELSE ON A FLOOR. See the file's comment.
			Out.Mode->EnemyScale = 0.0f;
		}
		return Out;
	}

	/**
	 * Opens the run's real Cataclysm boss dungeon the way play does, through `UCataclysmEmpireRun::ClearDungeon`: as
	 * many Quest dungeons of the first active Cataclysm as it asks for, built by hand on the map's first city and
	 * cleared, as `Cataclysm.EarnedBoss.` does. A run at difficulty tier 1 faces one Cataclysm and needs it finished.
	 * Answers the boss dungeon's index in `Dungeons`, or `INDEX_NONE`.
	 */
	int32 OpenTheEarnedBossDungeon(UCataclysmEmpireRun& Run)
	{
		if (Run.ActiveCataclysms.IsEmpty() || Run.Map == nullptr || Run.Map->Cities.IsEmpty())
		{
			return INDEX_NONE;
		}
		const ECataclysmType Sender = Run.ActiveCataclysms[0];
		const int32 Needed = Run.QuestObjectivesToFinish(Sender);
		for (int32 Cleared = 0; Cleared < Needed; ++Cleared)
		{
			FCataclysmDungeon Quest;
			Quest.DungeonId = Run.NextDungeonId++;
			Quest.Type = ECataclysmDungeonType::Quest;
			Quest.Cataclysm = Sender;
			Quest.CityId = Run.Map->Cities[0].CityId;
			Run.Dungeons.Add(Quest);
			Run.ClearDungeon(Quest.DungeonId);
		}
		return Run.Dungeons.IndexOfByPredicate([](const FCataclysmDungeon& Standing)
		{
			return Standing.Type == ECataclysmDungeonType::Cataclysm;
		});
	}
}

// ---------------------------------------------------------------------------
// The rung
// ---------------------------------------------------------------------------

/**
 * Every arena of a Cataclysm boss dungeon holds a Cataclysm Boss, the arena's own Cataclysm's, and seals its stairs
 * while it stands; the last arena's stands at the Cataclysm Boss rung and every earlier one's at the Boss rung. Slice S3
 * of `docs/Proposal_Cataclysm_Boss_Room.md`, 2026-12-04, and the coordinating session's answer Q4: "Arenas is in
 * ActiveCataclysms order: the oldest is fought first and the newest last, and the last is at the Cataclysm Boss rung".
 *
 * THREE ARENAS ON A DUNGEON RECORDED AS 40 FLOORS DEEP, so the walk is seen to follow the arenas and not the floors. AN
 * ELITE SUB-TYPE, which would put a Gatekeeper on every floor of any dungeon, so it is the arena rule and not the
 * sub-type that decides the rung. Each arena's boss is killed and its stairs taken, which goes down to the next arena.
 * THE CONTROL OF ANOTHER KIND: the last floor of an Elite Quest dungeon, whose Gatekeeper stands at the Boss rung, 4,
 * since issue #3047, and is not a Cataclysm Boss. Prints "ARENA WALK".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorRungTest,
	"Cataclysm.BossFloor.EveryArenaHoldsItsCataclysmsBossAtItsRungAndSealsItsStairs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorRungTest::RunTest(const FString& Parameters)
{
	// THE BUILT LIST THIS FILE WAS WRITTEN AGAINST, Demonic, Death and War. See `FCataclysmBuiltCataclysmsForTests`.
	const FCataclysmBuiltCataclysmsForTests WarAsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}

	// THE ARENAS GIVEN BEFORE ENTERING, as `UCataclysmEmpireRun::OpenCataclysmDungeonIfEarned` gives them when it opens.
	const TArray<ECataclysmType> Arenas = {ECataclysmType::Death, ECataclysmType::War, ECataclysmType::Demonic};
	int32 Chosen = INDEX_NONE;
	for (int32 Index = 0; Index < Scene.Run->Dungeons.Num() && Chosen == INDEX_NONE; ++Index)
	{
		if (Scene.Run->Dungeons[Index].SubType != ECataclysmDungeonSubType::CowLevel)
		{
			Chosen = Index;
		}
	}
	if (!TestTrue(TEXT("set-up: the run has a dungeon to walk"), Chosen != INDEX_NONE))
	{
		return false;
	}
	Scene.Run->Dungeons[Chosen].Arenas = Arenas;
	const int32 DungeonId = EnterBossFloorDungeon(*this, Mode, Scene.Run, 40, ECataclysmDungeonType::Cataclysm,
												  ECataclysmDungeonSubType::Elite);
	if (DungeonId == INDEX_NONE || !TestEqual(TEXT("set-up: the dungeon entered is the one given arenas"),
											   Scene.Run->Dungeons[Chosen].DungeonId, DungeonId))
	{
		return false;
	}
	TestEqual(TEXT("the dungeon recorded as 40 floors is walked as its 3 arenas"), Mode->EmpireDungeonFloors(), 3);
	TestEqual(TEXT("and the game mode's own count says 3"), Mode->ChooseTotalFloors(), 3);

	const FName Seal(ACataclysmDungeonGameMode::CataclysmBossSealKey);
	FString Walked;
	for (int32 Arena = 1; Arena <= 3; ++Arena)
	{
		const bool bLast = Arena == 3;
		// DEATH'S ARENA IS THE GRAVEYARD, WAR'S THE COLOSSEUM AND EVERY OTHER THE ROUND ROOM, asked of the ARENA'S
		// Cataclysm: arena 1 here is Death's and arena 2 War's in a dungeon neither necessarily sent
		// (`docs/Proposal_Death_Cataclysm_Boss.md`, `docs/Proposal_War_Cataclysm_Boss.md`).
		const bool bGraveyard = Arenas[Arena - 1] == ECataclysmType::Death;
		const bool bColosseum = Arenas[Arena - 1] == ECataclysmType::War;
		const ECataclysmFloorLayout Room = bGraveyard ? ECataclysmFloorLayout::CataclysmGraveyard
										   : bColosseum ? ECataclysmFloorLayout::CataclysmColosseum
														: ECataclysmFloorLayout::CataclysmBossRoom;
		const TCHAR* RoomName = bGraveyard ? TEXT("graveyard") : bColosseum ? TEXT("colosseum") : TEXT("round room");
		if (!TestEqual(FString::Printf(TEXT("set-up: arena %d is the floor stood on"), Arena), Mode->FloorNumber, Arena)
			|| !TestTrue(FString::Printf(TEXT("arena %d is an arena, of the %s"), Arena, RoomName),
						 Mode->FloorBrief.bArena && Mode->FloorBrief.Layout == Room))
		{
			return false;
		}
		// THE ROOM IS WHAT IS BUILT. The round boss room, issue #3037: its round floor and wall, its four pillars, and no
		// block of ground. The graveyard: one ground block, four walls and the mausoleum, and no round section or pillar.
		// The colosseum: its oval floor, oval wall and centre stone, and no block or pillar.
		const ACataclysmDungeonFloor* Built = Mode->CurrentFloor;
		TestTrue(FString::Printf(TEXT("arena %d is built as the %s"), Arena, RoomName),
				 Built
					 && (bGraveyard
							 ? Built->IsGraveyard() && Built->RoundRoomSectionCount() == 0
								   && Built->StandingPillars().Num() == 0 && Built->GroundBlockCount() == 1
								   && Built->WallBlockCount() == ACataclysmDungeonFloor::GraveyardWallBlocks
						 : bColosseum
							 ? Built->IsColosseum()
								   && Built->RoundRoomSectionCount() == ACataclysmDungeonFloor::ColosseumSectionsBuilt
								   && Built->StandingPillars().Num() == 0 && Built->GroundBlockCount() == 0
								   && Built->WallBlockCount() == 0
							 : Built->IsRoundRoom() && Built->RoundRoomSectionCount() == 2
								   && Built->StandingPillars().Num() == 4 && Built->GroundBlockCount() == 0));
		ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
		if (!TestNotNull(FString::Printf(TEXT("arena %d holds a Gatekeeper"), Arena), Boss))
		{
			return false;
		}
		const int32 Rung = Boss->RarityStep;
		const ECataclysmType Owner = Mode->CataclysmTheBossBelongsTo();
		const bool bSealed = Mode->StairsSealedBy() == TArray<FName>({Seal});
		Walked += FString::Printf(TEXT("%sarena %d: rung %d, %s, sealed %s"), Walked.IsEmpty() ? TEXT("") : TEXT("; "),
								  Arena, Rung, *UCataclysmRoster::NameFor(Owner).ToString(),
								  bSealed ? TEXT("yes") : TEXT("NO"));

		TestTrue(FString::Printf(TEXT("arena %d is a Cataclysm Boss's floor"), Arena), Mode->IsTheCataclysmBossFloor());
		TestTrue(FString::Printf(TEXT("arena %d's Gatekeeper is the Cataclysm Boss the floor records"), Arena),
				 Mode->CataclysmBossNow() == Boss);
		TestEqual(FString::Printf(TEXT("arena %d's boss stands at %s"), Arena,
								  bLast ? TEXT("the Cataclysm Boss rung, 5") : TEXT("the Boss rung, 4")),
				  Rung, bLast ? ACataclysmDungeonGameMode::CataclysmBossRung : ACataclysmEnemyCharacter::FirstBossRarityStep);
		TestEqual(FString::Printf(TEXT("arena %d's boss belongs to arena %d's Cataclysm"), Arena, Arena),
				  static_cast<int32>(Owner), static_cast<int32>(Arenas[Arena - 1]));
		TestTrue(FString::Printf(TEXT("while it stands, arena %d's stairs are sealed by it alone"), Arena), bSealed);
		TestEqual(FString::Printf(TEXT("arena %d holds its boss and nothing else"), Arena), Mode->FloorEnemies.Num(), 1);

		// CONTROL: WHILE IT STANDS, THE STAIRS DO NOTHING.
		Mode->HandleStairsTaken();
		TestEqual(FString::Printf(TEXT("CONTROL: taking arena %d's stairs while its boss stands stays in arena %d"),
								  Arena, Arena),
				  Mode->FloorNumber, Arena);

		ReadyTheBossToDie(Boss);
		UCataclysmSkillEffects::ApplyHit(Player.Character, Boss, 100000.0f);
		if (!TestTrue(FString::Printf(TEXT("set-up: arena %d's boss was killed"), Arena),
					  UCataclysmSkillEffects::IsDead(Boss)))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("once it is dead nothing seals arena %d's stairs"), Arena),
				 Mode->StairsSealedBy().IsEmpty());
		Mode->HandleStairsTaken();
	}
	AddInfo(FString::Printf(TEXT("ARENA WALK: %s"), *Walked));
	TestNull(TEXT("taking the last arena's stairs clears the dungeon"), Scene.Run->FindDungeon(DungeonId));

	// THE CONTROL OF ANOTHER KIND: THE LAST FLOOR OF AN ELITE QUEST DUNGEON, SENT BY FAMINE. Every Quest dungeon of War's
	// is its siege since 2027-01-01, whatever its kind, and the siege's army seals the stairs under a key of its own;
	// Demonic's are Rifts and Death's are lairs. Famine has no such rule of its own, so its Elite one is an ordinary one.
	Mode->LeaveEmpireDungeon();
	if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 2, ECataclysmDungeonType::Quest, ECataclysmDungeonSubType::Elite,
							  /*bWakeTheBoss=*/true, ECataclysmType::Famine)
		== INDEX_NONE)
	{
		return false;
	}
	if (!TestTrue(TEXT("set-up: the Quest dungeon's floor 2 was reached"), Mode->GoToFloor(2))
		|| !TestTrue(TEXT("set-up: and is its last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	// ITS BOSS AS THE GAME MODE NAMES IT, NOT BY CLASS, since War creature squads slice S2 (2026-12-12): which creature it
	// is follows the sender, and this is about its rung and its seal.
	const ACataclysmEnemyCharacter* QuestBoss = Mode->FloorBossNow();
	AddInfo(FString::Printf(TEXT("ARENA CONTROL: the Quest dungeon's Cataclysm is %s and its floor boss is %s"),
							*UEnum::GetValueAsString(Mode->DungeonCataclysm),
							QuestBoss ? *QuestBoss->GetClass()->GetName() : TEXT("none")));
	if (!TestNotNull(TEXT("set-up: the Quest dungeon's last floor has a floor boss"), QuestBoss))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: another kind's last floor is not the Cataclysm Boss's floor"),
			  Mode->IsTheCataclysmBossFloor());
	TestFalse(TEXT("CONTROL: nor an arena"), Mode->FloorBrief.bArena);
	TestTrue(FString::Printf(TEXT("CONTROL: its floor boss stands below the Cataclysm Boss's rung (it stands at "
								  "%d)"),
							 QuestBoss->RarityStep),
			 QuestBoss->RarityStep < ACataclysmDungeonGameMode::CataclysmBossRung);
	TestNull(TEXT("CONTROL: and no Cataclysm Boss is recorded there"), Mode->CataclysmBossNow());
	// ITS OWN PLACED BOSS SEALS ITS STAIRS, UNDER ITS OWN KEY AND NOT THE CATACLYSM BOSS'S, since issue #3047 B-2. Until
	// then nothing sealed them and this asserted an empty list.
	TestTrue(TEXT("CONTROL: and only its own floor boss seals its stairs, not a Cataclysm Boss"),
			 Mode->StairsSealedBy() == TArray<FName>({FName(ACataclysmDungeonGameMode::FloorBossSealKey)}));
	TestTrue(TEXT("CONTROL: and its floor panel names no Cataclysm Boss"), BossFloorPanelLine(Mode).IsEmpty());
	return true;
}

// ---------------------------------------------------------------------------
// The seal, and the panel
// ---------------------------------------------------------------------------

/**
 * The last floor's stairs stay sealed while the Cataclysm Boss stands, and the player's kill opens them. The floor panel
 * names the boss and says which. Ruling R5 of 2026-11-02. FLOOR 1 IS AN ARENA WITH ITS OWN BOSS since slice S3
 * (2026-12-04); until then it was this test's control, with no boss. The control of a floor with no Cataclysm Boss is
 * `EveryArenaHoldsItsCataclysmsBossAtItsRungAndSealsItsStairs`'s Elite Quest floor.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorOnlyTheLastBossIsTheCataclysmBossTest,
	"Cataclysm.BossFloor.OnlyTheBossWhoseDeathWinsTheRunStandsAtTheCataclysmBossRung",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Per-Cataclysm bosses slice S4 (2026-12-09): each Cataclysm has its own boss dungeon of one arena, and its boss is at
 * the Boss rung, 4, unless its death wins the run, when it is at the Cataclysm Boss rung, 5
 * (`ACataclysmDungeonGameMode::CataclysmBossRungHere`, `UCataclysmEmpireRun::ClearWinsTheRun`). The run's faced list is
 * set by hand to two Cataclysms, the boss dungeon holds the first's one arena, and the second is living -- then, as
 * the CONTROL, stopped. Two worlds, one for each. Prints "LAST BOSS RUNG".
 */
bool FCataclysmBossFloorOnlyTheLastBossIsTheCataclysmBossTest::RunTest(const FString& Parameters)
{
	const FCataclysmBuiltCataclysmsForTests WarAsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	using namespace CataclysmBossFloorTest;

	FString Seen;
	for (const bool bTheOtherIsStopped : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a test world was created"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FBossFloorPlayer Player(World);
		const FBossFloorScene Scene = MakeBossFloorScene(World);
		ACataclysmDungeonGameMode* Mode = Scene.Mode;
		if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
			|| !TestTrue(TEXT("a possessed player"), Player.IsUsable())
			|| !TestFalse(TEXT("set-up: the run faces a Cataclysm"), Scene.Run->ActiveCataclysms.IsEmpty()))
		{
			return false;
		}

		const ECataclysmType Own = Scene.Run->ActiveCataclysms[0];
		const ECataclysmType Other = Own == ECataclysmType::Death ? ECataclysmType::War : ECataclysmType::Death;
		Scene.Run->ActiveCataclysms = {Own, Other};
		Scene.Run->StoppedCataclysms.Reset();
		if (bTheOtherIsStopped)
		{
			Scene.Run->StoppedCataclysms.Add(Other);
		}

		int32 Chosen = INDEX_NONE;
		for (int32 Index = 0; Index < Scene.Run->Dungeons.Num() && Chosen == INDEX_NONE; ++Index)
		{
			if (Scene.Run->Dungeons[Index].SubType != ECataclysmDungeonSubType::CowLevel)
			{
				Chosen = Index;
			}
		}
		if (!TestTrue(TEXT("set-up: the run has a dungeon to walk"), Chosen != INDEX_NONE))
		{
			return false;
		}
		Scene.Run->Dungeons[Chosen].Arenas = {Own};
		Scene.Run->Dungeons[Chosen].Cataclysm = Own;
		const int32 DungeonId = EnterBossFloorDungeon(*this, Mode, Scene.Run, FCataclysmDungeon::ArenaScoredAsFloors,
													  ECataclysmDungeonType::Cataclysm, ECataclysmDungeonSubType::Elite);
		if (DungeonId == INDEX_NONE)
		{
			return false;
		}
		const FCataclysmDungeon* Bound = Scene.Run->Dungeons.FindByPredicate(
			[DungeonId](const FCataclysmDungeon& Standing) { return Standing.DungeonId == DungeonId; });
		ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
		if (!TestNotNull(TEXT("set-up: the dungeon is still on the board"), Bound)
			|| !TestTrue(TEXT("set-up: one arena, walked as one floor, the last"), Mode->ChooseTotalFloors() == 1)
			|| !TestNotNull(TEXT("its arena holds a Gatekeeper"), Boss))
		{
			return false;
		}
		const bool bWins = Scene.Run->ClearWinsTheRun(*Bound);
		Seen += FString::Printf(TEXT("%sthe other %s: wins %s, rung %d"), Seen.IsEmpty() ? TEXT("") : TEXT("; "),
								bTheOtherIsStopped ? TEXT("stopped") : TEXT("living"), bWins ? TEXT("yes") : TEXT("no"),
								Boss->RarityStep);

		TestEqual(FString::Printf(TEXT("with the other Cataclysm %s, the clear %s the run"),
								  bTheOtherIsStopped ? TEXT("stopped") : TEXT("living"),
								  bTheOtherIsStopped ? TEXT("wins") : TEXT("does not win")),
				  bWins, bTheOtherIsStopped);
		TestEqual(FString::Printf(TEXT("and its boss stands at %s"),
								  bTheOtherIsStopped ? TEXT("the Cataclysm Boss rung, 5") : TEXT("the Boss rung, 4")),
				  Boss->RarityStep,
				  bTheOtherIsStopped ? ACataclysmDungeonGameMode::CataclysmBossRung
									 : ACataclysmEnemyCharacter::FirstBossRarityStep);
	}
	AddInfo(FString::Printf(TEXT("LAST BOSS RUNG: %s"), *Seen));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSealByThePlayerTest,
	"Cataclysm.BossFloor.TheLastFloorsStairsStaySealedUntilThePlayerKillsTheCataclysmBoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSealByThePlayerTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}

	const int32 DungeonId = EnterBossFloorDungeon(*this, Mode, Scene.Run, 2, ECataclysmDungeonType::Cataclysm,
												  ECataclysmDungeonSubType::None);
	if (DungeonId == INDEX_NONE)
	{
		return false;
	}
	const FName Seal(ACataclysmDungeonGameMode::CataclysmBossSealKey);

	// FLOOR 1 IS AN ARENA TOO. Changed with slice S3: every floor of a Cataclysm dungeon is an arena that holds its boss.
	TestTrue(TEXT("floor 1 is an arena, a Cataclysm Boss's floor too"), Mode->IsTheCataclysmBossFloor());
	TestTrue(TEXT("whose boss seals its stairs"), Mode->StairsSealedBy().Contains(Seal));
	TestFalse(TEXT("and floor 1's panel names its Cataclysm Boss"), BossFloorPanelLine(Mode).IsEmpty());

	if (!TestTrue(TEXT("set-up: floor 2 was reached"), Mode->GoToFloor(2))
		|| !TestTrue(TEXT("set-up: and is the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Boss = Mode->CataclysmBossNow();
	if (!TestNotNull(TEXT("set-up: the Cataclysm Boss stands on the last floor"), Boss))
	{
		return false;
	}
	TestEqual(TEXT("at the Cataclysm Boss rung"), Boss->RarityStep, 5);

	// WHILE IT STANDS: THE PANEL NAMES IT, AND THE STAIRS ARE SEALED BY IT AND BY NOTHING ELSE.
	TestEqual(TEXT("the floor panel names it, and says the stairs are sealed"), BossFloorPanelLine(Mode),
			  FString(TEXT("The Cataclysm Boss (it stands; the stairs are sealed until it dies)")));
	if (!TestTrue(TEXT("while it stands the Cataclysm Boss seals the stairs"),
				  Mode->StairsSealedBy() == TArray<FName>({Seal})))
	{
		return false;
	}
	Mode->HandleStairsTaken();
	if (!TestNotNull(TEXT("so taking the stairs does not clear the dungeon"), Scene.Run->FindDungeon(DungeonId)))
	{
		return false;
	}

	// THE PLAYER KILLS IT.
	ReadyTheBossToDie(Boss);
	UCataclysmSkillEffects::ApplyHit(Player.Character, Boss, 100000.0f);
	if (!TestTrue(TEXT("set-up: the player's blow killed the Cataclysm Boss"), UCataclysmSkillEffects::IsDead(Boss)))
	{
		return false;
	}
	if (!TestTrue(TEXT("once it is dead nothing seals the stairs"), Mode->StairsSealedBy().IsEmpty()))
	{
		return false;
	}
	TestNull(TEXT("and no Cataclysm Boss stands"), Mode->CataclysmBossNow());
	TestEqual(TEXT("the floor panel says it is slain and the way out open"), BossFloorPanelLine(Mode),
			  FString(TEXT("The Cataclysm Boss (slain; the way out is open)")));

	Mode->HandleStairsTaken();
	TestNull(TEXT("now taking the stairs clears the dungeon"), Scene.Run->FindDungeon(DungeonId));
	return true;
}

/**
 * Any death of the Cataclysm Boss opens the stairs, not only the player's kill: here it dies of a loss of health it
 * takes from itself, with no player on record. Ruling R5 names no killer; the design says defeating the boss.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSealByAnotherCauseTest,
	"Cataclysm.BossFloor.TheLastFloorsStairsOpenWhenTheCataclysmBossDiesOfAnythingElse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSealByAnotherCauseTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}

	const int32 DungeonId = EnterBossFloorDungeon(*this, Mode, Scene.Run, 2, ECataclysmDungeonType::Cataclysm,
												  ECataclysmDungeonSubType::None);
	if (DungeonId == INDEX_NONE)
	{
		return false;
	}
	if (!TestTrue(TEXT("set-up: floor 2 was reached"), Mode->GoToFloor(2))
		|| !TestTrue(TEXT("set-up: and is the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Boss = Mode->CataclysmBossNow();
	if (!TestNotNull(TEXT("set-up: the Cataclysm Boss stands on the last floor"), Boss))
	{
		return false;
	}
	if (!TestTrue(TEXT("while it stands the Cataclysm Boss seals the stairs, here too"),
				  Mode->StairsSealedBy() == TArray<FName>({FName(ACataclysmDungeonGameMode::CataclysmBossSealKey)})))
	{
		return false;
	}

	// IT DIES OF SOMETHING ELSE: a loss of health from itself, which is no hit and names no player.
	ReadyTheBossToDie(Boss);
	UCataclysmSkillEffects::ReduceHealthDirectly(Boss, Boss, 1000.0f);
	if (!TestTrue(TEXT("set-up: the Cataclysm Boss died with no blow of the player's"),
				  UCataclysmSkillEffects::IsDead(Boss)))
	{
		return false;
	}
	if (!TestTrue(TEXT("once it is dead, whoever killed it, nothing seals the stairs"), Mode->StairsSealedBy().IsEmpty()))
	{
		return false;
	}
	TestEqual(TEXT("the floor panel says it is slain"), BossFloorPanelLine(Mode),
			  FString(TEXT("The Cataclysm Boss (slain; the way out is open)")));

	Mode->HandleStairsTaken();
	TestNull(TEXT("and taking the stairs clears the dungeon"), Scene.Run->FindDungeon(DungeonId));
	return true;
}

// ---------------------------------------------------------------------------
// The earned boss dungeon itself
// ---------------------------------------------------------------------------

/**
 * The real Cataclysm boss dungeon, opened by the quest clears that earn it (issue #1324 slice 6b), on no city and
 * recorded as 100 to 150 floors deep: it is walked as its arenas, one per active Cataclysm (slice S3, 2026-12-04), and
 * each arena places its Cataclysm's boss and is sealed until it dies. The tests above rewrite an ordinary dungeon into
 * the Cataclysm kind; this one walks the dungeon the run itself opened.
 * Its rolled sub-type and modifiers are taken off, as the others' are, so no floor rule and no Horde wave decides what
 * stands at the exit.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorEarnedDungeonTest,
	"Cataclysm.BossFloor.TheEarnedBossDungeonsArenasEachHoldTheirCataclysmBossUntilItDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorEarnedDungeonTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}

	const int32 Index = OpenTheEarnedBossDungeon(*Scene.Run);
	if (!TestTrue(TEXT("set-up: the quests cleared opened the Cataclysm boss dungeon"), Index != INDEX_NONE))
	{
		return false;
	}
	FCataclysmDungeon& Earned = Scene.Run->Dungeons[Index];
	TestEqual(TEXT("set-up: it is the earned one, standing on no city"), Earned.CityId, INDEX_NONE);
	const int32 Floors = Earned.Floors;
	if (!TestTrue(FString::Printf(TEXT("set-up: it is recorded as deep as its roll, 100 or more (it is %d)"), Floors),
				  Floors >= 100))
	{
		return false;
	}
	// ONE ARENA PER ACTIVE CATACLYSM, IN THE RUN'S ORDER, given when it opened (Design's slice S2).
	const TArray<ECataclysmType> Arenas = Earned.Arenas;
	if (!TestTrue(TEXT("set-up: it has an arena for every active Cataclysm, in their order"),
				  Arenas.Num() > 0 && Arenas == Scene.Run->ActiveCataclysms))
	{
		return false;
	}
	Earned.SubType = ECataclysmDungeonSubType::None;
	Earned.Modifiers.Reset();
	Earned.ModifierScore = 0.0f;
	const int32 DungeonId = Earned.DungeonId;
	if (!TestTrue(TEXT("set-up: the boss dungeon was entered"), Mode->EnterEmpireDungeon(DungeonId)))
	{
		return false;
	}
	TestEqual(FString::Printf(TEXT("it is walked as its %d arenas and not its %d floors"), Arenas.Num(), Floors),
			  Mode->EmpireDungeonFloors(), Arenas.Num());
	const FName Seal(ACataclysmDungeonGameMode::CataclysmBossSealKey);

	// EVERY ARENA: ITS CATACLYSM'S BOSS, SEALING THE STAIRS UNTIL IT DIES. A tier 1 run faces one Cataclysm, so its
	// first arena is its last.
	for (int32 Arena = 1; Arena <= Arenas.Num(); ++Arena)
	{
		const bool bLast = Arena == Arenas.Num();
		if (!TestEqual(FString::Printf(TEXT("set-up: arena %d is the floor stood on"), Arena), Mode->FloorNumber, Arena))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("arena %d is a Cataclysm Boss's floor"), Arena), Mode->IsTheCataclysmBossFloor());
		TestEqual(FString::Printf(TEXT("arena %d is the last exactly when it is the last arena"), Arena),
				  Mode->IsOnTheLastFloor(), bLast);
		ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
		if (!TestNotNull(FString::Printf(TEXT("arena %d's exit holds a Gatekeeper"), Arena), Boss))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("arena %d's boss at its rung"), Arena), Boss->RarityStep,
				  bLast ? ACataclysmDungeonGameMode::CataclysmBossRung : ACataclysmEnemyCharacter::FirstBossRarityStep);
		TestEqual(FString::Printf(TEXT("arena %d's boss belongs to its Cataclysm"), Arena),
				  static_cast<int32>(Mode->CataclysmTheBossBelongsTo()), static_cast<int32>(Arenas[Arena - 1]));
		TestTrue(FString::Printf(TEXT("and it is the Cataclysm Boss arena %d records"), Arena),
				 Mode->CataclysmBossNow() == Boss);
		if (!TestTrue(FString::Printf(TEXT("while it stands arena %d's stairs are sealed by it alone"), Arena),
					  Mode->StairsSealedBy() == TArray<FName>({Seal})))
		{
			return false;
		}
		Mode->HandleStairsTaken();
		if (!TestNotNull(TEXT("so taking them does not clear the boss dungeon"), Scene.Run->FindCataclysmDungeon())
			|| !TestEqual(TEXT("nor go down"), Mode->FloorNumber, Arena))
		{
			return false;
		}

		// IT DIES, AND THE WAY ON IS OPEN.
		ReadyTheBossToDie(Boss);
		UCataclysmSkillEffects::ApplyHit(Player.Character, Boss, 100000.0f);
		if (!TestTrue(FString::Printf(TEXT("set-up: the player's blow killed arena %d's boss"), Arena),
					  UCataclysmSkillEffects::IsDead(Boss)))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("once it is dead nothing seals arena %d's stairs"), Arena),
				 Mode->StairsSealedBy().IsEmpty());
		Mode->HandleStairsTaken();
	}
	TestNull(TEXT("and taking the last arena's stairs clears the boss dungeon"), Scene.Run->FindCataclysmDungeon());
	return true;
}

// ---------------------------------------------------------------------------
// A load
// ---------------------------------------------------------------------------

/**
 * A load finds the Cataclysm Boss again, and does not take a risen one for it.
 *
 * A LOAD REBUILDS THE FLOOR AND THEN REPLACES ITS CREATURES WITH THE SAVED ONES: the rebuilt boss is destroyed, and
 * `RestoreCreatureRoles` is handed each saved creature with its record (`CataclysmSaveLoad::RelinkTheCreatures`).
 * This test does those two steps by hand, as `Cataclysm.SaveLoad.` does for the other roles the call restores. The
 * saved Gatekeeper at the Cataclysm Boss rung is the boss again and seals the stairs. A Gatekeeper at that rung whose
 * record says it rose from the dead -- Dead Rising and Divine Resurgence both raise a fallen creature at the rung it
 * died at and mark it so, and the save keeps the mark -- is NOT: the boss it rose from is dead, and its death opened the
 * stairs for good.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorLoadTest,
	"Cataclysm.BossFloor.ALoadFindsTheSavedCataclysmBossAndNotOneThatRoseFromTheDead",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorLoadTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}

	if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 2, ECataclysmDungeonType::Cataclysm,
							  ECataclysmDungeonSubType::None) == INDEX_NONE)
	{
		return false;
	}
	if (!TestTrue(TEXT("set-up: floor 2 was reached"), Mode->GoToFloor(2))
		|| !TestTrue(TEXT("set-up: and is the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Rebuilt = Mode->CataclysmBossNow();
	if (!TestNotNull(TEXT("set-up: the rebuilt floor's Cataclysm Boss stands"), Rebuilt))
	{
		return false;
	}
	const FName Seal(ACataclysmDungeonGameMode::CataclysmBossSealKey);

	// THE LOAD DESTROYS THE REBUILT FLOOR'S CREATURES, which raises no death notice.
	Rebuilt->Destroy();
	if (!TestNull(TEXT("set-up: with the rebuilt boss destroyed no Cataclysm Boss stands"), Mode->CataclysmBossNow()))
	{
		return false;
	}

	const auto SpawnGatekeeperAtTheBossRung = [World](const FVector& Where) -> ACataclysmEnemyCharacter*
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ACataclysmEnemyCharacter* Gatekeeper = World->SpawnActor<ACataclysmGatekeeperCharacter>(
			ACataclysmGatekeeperCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Gatekeeper)
		{
			Gatekeeper->SetRarityStep(ACataclysmDungeonGameMode::CataclysmBossRung);
		}
		return Gatekeeper;
	};

	// CONTROL: A GATEKEEPER AT THE BOSS RUNG THAT ROSE FROM THE DEAD.
	ACataclysmEnemyCharacter* Risen = SpawnGatekeeperAtTheBossRung(FVector(-800.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a risen Gatekeeper was put back"), Risen))
	{
		return false;
	}
	FCataclysmSavedCreature RisenRecord;
	RisenRecord.RarityStep = ACataclysmDungeonGameMode::CataclysmBossRung;
	RisenRecord.bRisenFromTheDead = true;
	Mode->RestoreCreatureRoles(*Risen, RisenRecord);
	TestNull(TEXT("CONTROL: a Gatekeeper at the Cataclysm Boss rung that rose from the dead is not taken for the boss"),
			 Mode->CataclysmBossNow());
	TestFalse(TEXT("CONTROL: so it seals nothing"), Mode->StairsSealedBy().Contains(Seal));

	// THE SAVED BOSS.
	ACataclysmEnemyCharacter* Saved = SpawnGatekeeperAtTheBossRung(FVector(800.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: the saved Cataclysm Boss was put back"), Saved))
	{
		return false;
	}
	FCataclysmSavedCreature BossRecord;
	BossRecord.RarityStep = ACataclysmDungeonGameMode::CataclysmBossRung;
	Mode->RestoreCreatureRoles(*Saved, BossRecord);
	TestTrue(TEXT("the saved Gatekeeper at the Cataclysm Boss rung is the floor's Cataclysm Boss again"),
			 Mode->CataclysmBossNow() == Saved);
	TestTrue(TEXT("and it seals the stairs again, alone"), Mode->StairsSealedBy() == TArray<FName>({Seal}));
	TestEqual(TEXT("and the floor panel says it stands"), BossFloorPanelLine(Mode),
			  FString(TEXT("The Cataclysm Boss (it stands; the stairs are sealed until it dies)")));
	return true;
}

// ---------------------------------------------------------------------------
// Every boss floor's placed Boss, and what it always drops. Issue #3047.
// ---------------------------------------------------------------------------

namespace CataclysmBossFloorTest
{
	/** The placed Bosses' guaranteed items standing in the world now, by rarity: how many of each. */
	TMap<ECataclysmRarity, int32> GuaranteedItemsStanding(UWorld* World)
	{
		TMap<ECataclysmRarity, int32> Out;
		for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
		{
			ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
			if (It->bAPlacedBossesGuaranteedItem && UCataclysmItemModifiers::RarityOfItem(It->Item, Rarity))
			{
				++Out.FindOrAdd(Rarity);
			}
		}
		return Out;
	}

	int32 GuaranteedItemsInAll(const TMap<ECataclysmRarity, int32>& ByRarity)
	{
		int32 Sum = 0;
		for (const TPair<ECataclysmRarity, int32>& Entry : ByRarity)
		{
			Sum += Entry.Value;
		}
		return Sum;
	}

	/** The difficulty tier's best rarity and the one below it, as the guaranteed items are rolled at. */
	void BestAndBelow(UWorld* World, ECataclysmRarity& OutBest, ECataclysmRarity& OutBelow)
	{
		OutBest = UCataclysmDropRoll::TierBestRarity(ACataclysmGameMode::DifficultyTierIn(World));
		OutBelow = static_cast<ECataclysmRarity>(FMath::Max(0, static_cast<int32>(OutBest) - 1));
	}
}

/**
 * THE OWNER, 2026-12-02: "Bosses should only appear at the end of every dungeon, or in the case of Elite dungeons, in a
 * boss room at the end of every floor guarding the stairs." So the Gatekeeper the population places at the exit of
 * every floor whose brief puts a boss there stands at the Boss rung, 4, and draws nothing: every floor of an Elite
 * dungeon, and the last floor of any other.
 *
 * CONTROL: floor 1 of a dungeon that is not Elite has no boss at its exit, so with nothing else placed
 * (`EnemyScale` 0) it holds no Gatekeeper at all. AND A RUNG SET BY HAND IS KEPT: `GatekeeperRarityStep` 1 puts the
 * last floor's Gatekeeper at 1, the coordinating session's accepted judgement of 2026-12-02.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedBossRungTest,
	"Cataclysm.PlacedBoss.EveryBossFloorsGatekeeperStandsAtTheBossRung",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedBossRungTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	const int32 BossRung = ACataclysmEnemyCharacter::FirstBossRarityStep;
	TestEqual(TEXT("set-up: the Gatekeeper's rung is left to the floor, as it ships"), Mode->GatekeeperRarityStep, -1);

	// AN ELITE DUNGEON: EVERY FLOOR'S EXIT HOLDS A BOSS.
	if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 3, ECataclysmDungeonType::Quest, ECataclysmDungeonSubType::Elite)
		== INDEX_NONE)
	{
		return false;
	}
	for (int32 Floor = 1; Floor <= 3; ++Floor)
	{
		if (Floor > 1 && !TestTrue(FString::Printf(TEXT("set-up: floor %d was reached"), Floor), Mode->GoToFloor(Floor)))
		{
			return false;
		}
		const ACataclysmEnemyCharacter* Gatekeeper = BossFloorGatekeeper(Mode);
		if (!TestNotNull(FString::Printf(TEXT("set-up: floor %d of an Elite dungeon has a Gatekeeper"), Floor),
						 Gatekeeper))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("**floor %d of an Elite dungeon: its Gatekeeper stands at the Boss rung**"), Floor),
				  Gatekeeper->RarityStep, BossRung);
		TestTrue(FString::Printf(TEXT("floor %d: so it is a boss"), Floor), Gatekeeper->IsBoss());
	}

	// A DUNGEON THAT IS NOT ELITE: ONLY ITS LAST FLOOR.
	Mode->LeaveEmpireDungeon();
	if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 2, ECataclysmDungeonType::Quest, ECataclysmDungeonSubType::None)
		== INDEX_NONE)
	{
		return false;
	}
	TestNull(TEXT("CONTROL: floor 1 of a dungeon that is not Elite has no Gatekeeper"), BossFloorGatekeeper(Mode));
	if (!TestTrue(TEXT("set-up: floor 2 was reached"), Mode->GoToFloor(2))
		|| !TestTrue(TEXT("set-up: and is the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	const ACataclysmEnemyCharacter* LastBoss = BossFloorGatekeeper(Mode);
	if (!TestNotNull(TEXT("set-up: the last floor has a Gatekeeper"), LastBoss))
	{
		return false;
	}
	TestEqual(TEXT("**the last floor's Gatekeeper stands at the Boss rung**"), LastBoss->RarityStep, BossRung);

	// A RUNG SET BY HAND IS KEPT.
	Mode->GatekeeperRarityStep = 1;
	if (!TestTrue(TEXT("set-up: floor 1 was reached again"), Mode->GoToFloor(1))
		|| !TestTrue(TEXT("set-up: and floor 2 rebuilt with the rung set by hand"), Mode->GoToFloor(2)))
	{
		return false;
	}
	const ACataclysmEnemyCharacter* HandSet = BossFloorGatekeeper(Mode);
	if (!TestNotNull(TEXT("set-up: the rebuilt last floor has a Gatekeeper"), HandSet))
	{
		return false;
	}
	TestEqual(TEXT("a Gatekeeper rung set by hand is kept"), HandSet->RarityStep, 1);
	return true;
}

/**
 * The counts the owner ruled on 2026-12-02 ("Yes, as proposed (Rec.)"): a dungeon's last-floor Boss guarantees
 * 2 + floor(floors / 10) items, 1 + floor(floors / 20) of them at the tier's best; a Boss on an Elite floor that is not
 * the last guarantees 1, one rung below. `tools/tests/test_bosses_placed_and_paid.py` holds `loot.guaranteed_boss_drops`
 * to the same rows.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedBossCountsTest,
	"Cataclysm.PlacedBoss.TheGuaranteedCountsAreTheRuledOnes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedBossCountsTest::RunTest(const FString& Parameters)
{
	struct FRow
	{
		int32 Floors;
		bool bLast;
		int32 AtTheBest;
		int32 OneRungBelow;
	};
	// Floors, last floor, at the best, one below. Worked by hand from the ruling, not from the function.
	const FRow Rows[] = {
		{5, true, 1, 1},  {10, true, 1, 2}, {19, true, 1, 2}, {20, true, 2, 2}, {25, true, 2, 2},
		{40, true, 3, 3}, {60, true, 4, 4}, {0, true, 1, 1},  {-3, true, 1, 1}, {25, false, 0, 1},
		{60, false, 0, 1},
	};
	for (const FRow& Row : Rows)
	{
		int32 AtTheBest = -1;
		int32 OneRungBelow = -1;
		UCataclysmDropSpawner::GuaranteedBossDrops(Row.Floors, Row.bLast, AtTheBest, OneRungBelow);
		TestEqual(FString::Printf(TEXT("%d floors, %s: at the best"), Row.Floors, Row.bLast ? TEXT("last") : TEXT("not last")),
				  AtTheBest, Row.AtTheBest);
		TestEqual(FString::Printf(TEXT("%d floors, %s: one rung below"), Row.Floors,
								  Row.bLast ? TEXT("last") : TEXT("not last")),
				  OneRungBelow, Row.OneRungBelow);
	}
	return true;
}

/**
 * A rarity roll given the same rung as its lowest and its highest gives exactly that rung: the guaranteed item "one
 * rung below" the tier's best is that rarity and never the best. CONTROL: the same roll with no highest given reaches
 * above its lowest, so the cap and not the table is what holds it.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedBossExactRarityTest,
	"Cataclysm.PlacedBoss.ARarityRollCappedAtItsLowestGivesExactlyThatRarity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedBossExactRarityTest::RunTest(const FString& Parameters)
{
	const UDataTable* Rarities = UCataclysmDropRoll::LoadGearRarityTable();
	if (!TestNotNull(TEXT("set-up: the gear rarity table"), Rarities))
	{
		return false;
	}
	constexpr int32 Tier = 8;
	constexpr int32 Draws = 400;
	for (const ECataclysmRarity Rung : {ECataclysmRarity::Masterful, ECataclysmRarity::Legendary,
										ECataclysmRarity::Ascendant})
	{
		FRandomStream Capped(3047);
		FRandomStream Open(3047);
		int32 Exact = 0;
		int32 OpenAbove = 0;
		for (int32 Draw = 0; Draw < Draws; ++Draw)
		{
			Exact += UCataclysmDropRoll::RollRarityAtLeast(Rarities, Tier, 0.0f, Rung, Capped, Rung) == Rung ? 1 : 0;
			OpenAbove += UCataclysmDropRoll::RollRarityAtLeast(Rarities, Tier, 0.0f, Rung, Open) > Rung ? 1 : 0;
		}
		const FString Name = UCataclysmDropRoll::RowNameFor(Rung).ToString();
		TestEqual(*FString::Printf(TEXT("**%s as both lowest and highest: every draw is %s**"), *Name, *Name), Exact,
				  Draws);
		TestTrue(*FString::Printf(TEXT("CONTROL: %s as the lowest alone reaches above it (%d of %d draws)"), *Name,
								  OpenAbove, Draws),
				 OpenAbove > 0);
	}
	return true;
}

/**
 * The floor's placed Boss, killed by the player, puts its guaranteed items on the floor: 1 one rung below the tier's
 * best on an Elite floor that is not the last, and on the last of 3 floors 2, one at the best and one below. Each
 * marked `bAPlacedBossesGuaranteedItem`, which only these items carry.
 *
 * CONTROL: a Gatekeeper at the same Boss rung that the floor did not place drops none of them, so it is the floor's
 * boss that pays and not the rung.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedBossDropsTest,
	"Cataclysm.PlacedBoss.AFloorBossesDeathDropsItsGuaranteedItems",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedBossDropsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	// PLAY BEGUN ON THE GAME MODE, in this test alone. The game mode hears a death only through the death listener
	// `StartPlay` binds (`OnSomethingDied`), and the boss's guaranteed items are dropped from there
	// (`NoteDeathForTheFloorBoss`). `MakeBossFloorScene` spawns the game mode without beginning play, which the five
	// BossFloor tests do not need: the Cataclysm Boss's seal reads the creature, not a death notice. This test's first
	// run, in the A+B-1 window of 2026-12-03, failed for that reason: both bosses died and dropped 0 items, and the log
	// had no "Boss: the placed Boss died" line. Issue #3047.
	Mode->StartPlay();
	const UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestTrue(TEXT("set-up: beginning play bound the game mode to the death announcer, so it hears the bosses die"),
				  Events != nullptr && Events->OnDeath.IsBoundToObject(Mode)))
	{
		return false;
	}
	if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 3, ECataclysmDungeonType::Quest, ECataclysmDungeonSubType::Elite)
		== INDEX_NONE)
	{
		return false;
	}
	ECataclysmRarity Best = ECataclysmRarity::Everyday;
	ECataclysmRarity Below = ECataclysmRarity::Everyday;
	BestAndBelow(World, Best, Below);
	AddInfo(FString::Printf(TEXT("tier %d: the best is %s, the one below %s"), ACataclysmGameMode::DifficultyTierIn(World),
							*UCataclysmDropRoll::RowNameFor(Best).ToString(),
							*UCataclysmDropRoll::RowNameFor(Below).ToString()));

	// CONTROL: A GATEKEEPER AT THE BOSS RUNG THAT THE FLOOR DID NOT PLACE.
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ACataclysmEnemyCharacter* Stranger = World->SpawnActor<ACataclysmGatekeeperCharacter>(
		ACataclysmGatekeeperCharacter::StaticClass(), FVector(-800.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("set-up: a Gatekeeper the floor did not place"), Stranger))
	{
		return false;
	}
	Stranger->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
	ReadyTheBossToDie(Stranger);
	UCataclysmSkillEffects::ApplyHit(Player.Character, Stranger, 100000.0f);
	if (!TestTrue(TEXT("set-up: the player's blow killed it"), UCataclysmSkillEffects::IsDead(Stranger)))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: a Boss-rung Gatekeeper the floor did not place drops no guaranteed items"),
			  GuaranteedItemsInAll(GuaranteedItemsStanding(World)), 0);

	// FLOOR 1, NOT THE LAST: ONE ITEM, ONE RUNG BELOW THE BEST.
	ACataclysmEnemyCharacter* FirstBoss = BossFloorGatekeeper(Mode);
	if (!TestNotNull(TEXT("set-up: floor 1 of an Elite dungeon has a Gatekeeper"), FirstBoss))
	{
		return false;
	}
	ReadyTheBossToDie(FirstBoss);
	UCataclysmSkillEffects::ApplyHit(Player.Character, FirstBoss, 100000.0f);
	if (!TestTrue(TEXT("set-up: the player's blow killed floor 1's boss"), UCataclysmSkillEffects::IsDead(FirstBoss)))
	{
		return false;
	}
	const TMap<ECataclysmRarity, int32> AfterFirst = GuaranteedItemsStanding(World);
	TestEqual(TEXT("**floor 1's boss drops one guaranteed item**"), GuaranteedItemsInAll(AfterFirst), 1);
	TestEqual(TEXT("one rung below the tier's best"), AfterFirst.FindRef(Below), 1);

	// FLOOR 3, THE LAST OF 3: TWO, ONE AT THE BEST AND ONE BELOW.
	if (!TestTrue(TEXT("set-up: floor 3 was reached"), Mode->GoToFloor(3))
		|| !TestTrue(TEXT("set-up: and is the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* LastBoss = BossFloorGatekeeper(Mode);
	if (!TestNotNull(TEXT("set-up: the last floor has a Gatekeeper"), LastBoss))
	{
		return false;
	}
	const TMap<ECataclysmRarity, int32> BeforeLast = GuaranteedItemsStanding(World);
	ReadyTheBossToDie(LastBoss);
	UCataclysmSkillEffects::ApplyHit(Player.Character, LastBoss, 100000.0f);
	if (!TestTrue(TEXT("set-up: the player's blow killed the last floor's boss"), UCataclysmSkillEffects::IsDead(LastBoss)))
	{
		return false;
	}
	const TMap<ECataclysmRarity, int32> AfterLast = GuaranteedItemsStanding(World);
	TestEqual(TEXT("**the last floor's boss drops two guaranteed items**"), GuaranteedItemsInAll(AfterLast) - GuaranteedItemsInAll(BeforeLast), 2);
	TestEqual(TEXT("one at the tier's best"), AfterLast.FindRef(Best) - BeforeLast.FindRef(Best), 1);
	TestEqual(TEXT("and one rung below it"), AfterLast.FindRef(Below) - BeforeLast.FindRef(Below), 1);
	return true;
}

/**
 * AN ORDINARY DUNGEON CUT TO ONE FLOOR: its boss stands at the exit of that floor, seals the stairs while it lives, and pays
 * what a dungeon's last boss pays, one item at the tier's best rarity and one below. The owner, 2026-12-27: "If you reduce
 * the number of floors in a dungeon to 1, they stop spawning bosses." Prints "ONE FLOOR".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedBossOneFloorTest,
	"Cataclysm.PlacedBoss.AnOrdinaryDungeonOfOneFloorHasItsLastBossAndTheItemsOfALastBoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedBossOneFloorTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	// PLAY BEGUN, so the game mode hears the boss die (`AFloorBossesDeathDropsItsGuaranteedItems` says why).
	Mode->StartPlay();
	if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 1, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None,
							  /*bWakeTheBoss=*/true, ECataclysmType::Demonic) == INDEX_NONE
		|| !TestEqual(TEXT("set-up: it is one floor deep"), Mode->ChooseTotalFloors(), 1))
	{
		return false;
	}
	ACataclysmEnemyCharacter* const Boss = BossFloorGatekeeper(Mode);
	if (!TestTrue(TEXT("**its one floor has a boss at the exit**"), Mode->FloorBrief.bBossAtTheExit)
		|| !TestNotNull(TEXT("**and it stands there**"), Boss))
	{
		return false;
	}
	TestFalse(TEXT("the stairs are sealed while it lives"), Mode->StairsSealedBy().IsEmpty());

	ECataclysmRarity Best = ECataclysmRarity::Everyday;
	ECataclysmRarity Below = ECataclysmRarity::Everyday;
	BestAndBelow(World, Best, Below);
	const TMap<ECataclysmRarity, int32> Before = GuaranteedItemsStanding(World);
	ReadyTheBossToDie(Boss);
	UCataclysmSkillEffects::ApplyHit(Player.Character, Boss, 100000.0f);
	if (!TestTrue(TEXT("set-up: the player's blow killed it"), UCataclysmSkillEffects::IsDead(Boss)))
	{
		return false;
	}
	const TMap<ECataclysmRarity, int32> After = GuaranteedItemsStanding(World);
	AddInfo(FString::Printf(TEXT("ONE FLOOR: its boss dropped %d guaranteed items"),
							GuaranteedItemsInAll(After) - GuaranteedItemsInAll(Before)));
	TestEqual(TEXT("**it drops what a last boss drops: two items**"),
			  GuaranteedItemsInAll(After) - GuaranteedItemsInAll(Before), 2);
	TestEqual(TEXT("one at the tier's best"), After.FindRef(Best) - Before.FindRef(Best), 1);
	TestEqual(TEXT("one a rung below"), After.FindRef(Below) - Before.FindRef(Below), 1);
	TestTrue(TEXT("and the stairs are open"), Mode->StairsSealedBy().IsEmpty());
	return true;
}

// ---------------------------------------------------------------------------
// The Demonic Cataclysm's boss is the Psyker, and a load puts it back as the Psyker. Issue #3037, slice S4.
// ---------------------------------------------------------------------------

/**
 * THE SAME FLOOR AS THE TEST ABOVE, sent by the Demonic Cataclysm: its Cataclysm Boss is the Psyker
 * (`ACataclysmDungeonGameMode::CataclysmBossClassFor`). And A LOAD PUTS IT BACK AS THE PSYKER: its save record names the
 * Gatekeeper's archetype row, which the Psyker reads, so the row alone would bring back a Gatekeeper; the dungeon names
 * the class instead (`ClassToRestore`).
 *
 * CONTROLS: a record one rung below is put back by its row; the same floor sent by War puts back the Gatekeeper.
 * NOTHING IS WRITTEN TO DISK: the record is built in memory and handed to `FCataclysmSaveApply::DungeonFloorInto`.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorPsykerTest,
	"Cataclysm.BossFloor.TheDemonicCataclysmsBossIsThePsykerAndALoadPutsItBackAsThePsyker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorPsykerTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}

	if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 2, ECataclysmDungeonType::Cataclysm,
							  ECataclysmDungeonSubType::None) == INDEX_NONE)
	{
		return false;
	}
	// SENT BY THE DEMONIC CATACLYSM, whichever Cataclysm the test run's dungeon names.
	Mode->DungeonCataclysm = ECataclysmType::Demonic;
	if (!TestTrue(TEXT("set-up: floor 2 was reached"), Mode->GoToFloor(2))
		|| !TestTrue(TEXT("set-up: and is the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	TestEqual(TEXT("the boss belongs to the Cataclysm that sent the dungeon"), Mode->CataclysmTheBossBelongsTo(),
			  ECataclysmType::Demonic);

	ACataclysmEnemyCharacter* Placed = Mode->CataclysmBossNow();
	if (!TestNotNull(TEXT("set-up: the floor's Cataclysm Boss stands"), Placed))
	{
		return false;
	}
	TestTrue(TEXT("**the Demonic Cataclysm's boss is placed as the Psyker**"), Placed->IsA<ACataclysmPsykerCharacter>());

	// THE RECORD A SAVE WRITES FOR IT: the Gatekeeper's row, the Cataclysm Boss's rung.
	FCataclysmSavedCreature Record;
	Record.ArchetypeRow = Placed->ArchetypeRow;
	Record.RarityStep = ACataclysmDungeonGameMode::CataclysmBossRung;
	Record.Location = FVector(800.0f, 0.0f, 100.0f);
	Record.Health = 1000.0f;
	Record.MaxHealth = 1000.0f;
	TestEqual(TEXT("its record names the Gatekeeper's row"), Record.ArchetypeRow,
			  GetDefault<ACataclysmGatekeeperCharacter>()->ArchetypeRow);

	TestEqual(TEXT("**the dungeon puts the saved Cataclysm Boss back as the Psyker**"),
			  Mode->ClassToRestore(Record).Get(), ACataclysmPsykerCharacter::StaticClass());

	FCataclysmSavedCreature OneRungDown = Record;
	OneRungDown.RarityStep = ACataclysmDungeonGameMode::CataclysmBossRung - 1;
	TestNull(TEXT("CONTROL: a record one rung below is put back by its row"), Mode->ClassToRestore(OneRungDown).Get());

	// AND THROUGH THE LOAD ITSELF: the placed boss destroyed, as a load destroys the rebuilt floor's creatures.
	Placed->Destroy();
	FCataclysmSavedFloor Floor;
	Floor.Creatures.Add(Record);
	const FCataclysmFloorRestored Restored = FCataclysmSaveApply::DungeonFloorInto(*Mode, Floor);
	TestEqual(TEXT("set-up: one creature was put back"), Restored.Creatures, 1);
	ACataclysmEnemyCharacter* Back = Restored.Spawned.IsEmpty() ? nullptr : Restored.Spawned[0].Key;
	if (TestNotNull(TEXT("set-up: and it is there"), Back))
	{
		TestTrue(TEXT("**the loaded Cataclysm Boss is the Psyker, not a Gatekeeper**"),
				 Back->IsA<ACataclysmPsykerCharacter>());
	}

	// CONTROL: THE SAME FLOOR SENT BY WAR is put back as War's boss, the Warlord since slice L1a (2026-12-11): the class
	// follows the Cataclysm that sent the floor, not the row.
	Mode->DungeonCataclysm = ECataclysmType::War;
	TestEqual(TEXT("CONTROL: sent by War, the saved Cataclysm Boss is put back as the Warlord"),
			  Mode->ClassToRestore(Record).Get(), ACataclysmWarlordCharacter::StaticClass());
	return true;
}

/**
 * AN EARLIER ARENA'S DEMONIC BOSS IS THE PSYKER TOO, at the Boss rung, and a load puts it back as the Psyker. Issue
 * #3037, the merge of slice S3 with slice S4: the check that makes a placed Gatekeeper its Cataclysm's boss, and the
 * check that brings it back as that class, read the arena's own rung (`CataclysmBossRungHere`), which is the Boss rung,
 * 4, on every arena but the last. Read against the last arena's rung (`CataclysmBossRung`, 5), an earlier arena's
 * Demonic boss would be placed, and put back, as a Gatekeeper.
 *
 * TWO ARENAS, DEMONIC THEN WAR. Floor 1's boss is the Psyker at rung 4. The save record is gathered from the world as a
 * save gathers it (`FCataclysmSaveGather::FloorFrom`), the boss destroyed, and the record applied as a load applies it
 * (`FCataclysmSaveApply::DungeonFloorInto`). NOTHING IS WRITTEN TO DISK. CONTROL: floor 2, War's arena, the last, holds
 * War's Cataclysm Boss class at rung 5, which is not the Psyker. Prints "EARLIER ARENA".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorEarlierArenaPsykerTest,
	"Cataclysm.BossFloor.AnEarlierArenasDemonicBossIsThePsykerAtTheBossRungAndALoadPutsItBackAsThePsyker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorEarlierArenaPsykerTest::RunTest(const FString& Parameters)
{
	// THE BUILT LIST THIS FILE WAS WRITTEN AGAINST, Demonic, Death and War. See `FCataclysmBuiltCataclysmsForTests`.
	const FCataclysmBuiltCataclysmsForTests WarAsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}

	// THE ARENAS GIVEN BEFORE ENTERING, as the rung test above gives them.
	const TArray<ECataclysmType> Arenas = {ECataclysmType::Demonic, ECataclysmType::War};
	int32 Chosen = INDEX_NONE;
	for (int32 Index = 0; Index < Scene.Run->Dungeons.Num() && Chosen == INDEX_NONE; ++Index)
	{
		if (Scene.Run->Dungeons[Index].SubType != ECataclysmDungeonSubType::CowLevel)
		{
			Chosen = Index;
		}
	}
	if (!TestTrue(TEXT("set-up: the run has a dungeon to walk"), Chosen != INDEX_NONE))
	{
		return false;
	}
	Scene.Run->Dungeons[Chosen].Arenas = Arenas;
	const int32 DungeonId = EnterBossFloorDungeon(*this, Mode, Scene.Run, 40, ECataclysmDungeonType::Cataclysm,
												  ECataclysmDungeonSubType::None);
	if (DungeonId == INDEX_NONE || !TestEqual(TEXT("set-up: the dungeon entered is the one given arenas"),
											   Scene.Run->Dungeons[Chosen].DungeonId, DungeonId)
		|| !TestEqual(TEXT("set-up: it is walked as its 2 arenas"), Mode->ChooseTotalFloors(), 2)
		|| !TestEqual(TEXT("set-up: floor 1 is the floor stood on"), Mode->FloorNumber, 1)
		|| !TestFalse(TEXT("set-up: and it is not the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}

	// FLOOR 1, THE DEMONIC ARENA.
	ACataclysmEnemyCharacter* First = Mode->CataclysmBossNow();
	if (!TestNotNull(TEXT("set-up: floor 1's Cataclysm Boss stands"), First))
	{
		return false;
	}
	TestEqual(TEXT("floor 1's boss belongs to the Demonic Cataclysm"),
			  static_cast<int32>(Mode->CataclysmTheBossBelongsTo()), static_cast<int32>(ECataclysmType::Demonic));
	TestEqual(TEXT("floor 1's boss stands at the Boss rung, 4"), First->RarityStep,
			  ACataclysmEnemyCharacter::FirstBossRarityStep);
	TestTrue(TEXT("**floor 1's boss, on an earlier arena, is the Psyker**"), First->IsA<ACataclysmPsykerCharacter>());
	const FString FirstClass = First->GetClass()->GetName();
	const int32 FirstRung = First->RarityStep;

	// SAVED AS A SAVE GATHERS IT, AND PUT BACK AS A LOAD PUTS IT BACK.
	const FCataclysmSavedFloor Saved = FCataclysmSaveGather::FloorFrom(*World, FName(TEXT("BossFloorTest")),
																		/*Floor=*/1, FGuid::NewGuid());
	const FCataclysmSavedCreature* Record = Saved.Creatures.FindByPredicate([](const FCataclysmSavedCreature& Creature)
	{
		return Creature.RarityStep == ACataclysmEnemyCharacter::FirstBossRarityStep;
	});
	if (!TestEqual(TEXT("set-up: the save holds one creature, the boss"), Saved.Creatures.Num(), 1)
		|| !TestNotNull(TEXT("set-up: and its record is at the Boss rung"), Record))
	{
		return false;
	}
	TestEqual(TEXT("its record names the Gatekeeper's row, which the Psyker reads"), Record->ArchetypeRow,
			  GetDefault<ACataclysmGatekeeperCharacter>()->ArchetypeRow);
	TestEqual(TEXT("**the dungeon would put the saved earlier-arena boss back as the Psyker**"),
			  Mode->ClassToRestore(*Record).Get(), ACataclysmPsykerCharacter::StaticClass());

	First->Destroy();
	const FCataclysmFloorRestored Restored = FCataclysmSaveApply::DungeonFloorInto(*Mode, Saved);
	TestEqual(TEXT("set-up: one creature was put back"), Restored.Creatures, 1);
	ACataclysmEnemyCharacter* Back = Restored.Spawned.IsEmpty() ? nullptr : Restored.Spawned[0].Key;
	if (!TestNotNull(TEXT("set-up: and it is there"), Back))
	{
		return false;
	}
	// THE LOAD'S SECOND STEP: a load hands every creature it put back to `RestoreCreatureRoles` with its record
	// (`CataclysmSaveLoad.cpp`, `RelinkTheCreatures`), which is what records the boss again, by this arena's rung.
	Mode->RestoreCreatureRoles(*Back, *Record);
	TestTrue(TEXT("**the loaded earlier-arena boss is the Psyker, not a Gatekeeper**"),
			 Back->IsA<ACataclysmPsykerCharacter>());
	TestEqual(TEXT("and it is back at the Boss rung"), Back->RarityStep, ACataclysmEnemyCharacter::FirstBossRarityStep);
	TestTrue(TEXT("and the floor records it as its Cataclysm Boss again"), Mode->CataclysmBossNow() == Back);

	// DOWN TO FLOOR 2, THE LAST, WAR'S ARENA: THE CONTROL.
	ReadyTheBossToDie(Back);
	UCataclysmSkillEffects::ApplyHit(Player.Character, Back, 100000.0f);
	if (!TestTrue(TEXT("set-up: floor 1's boss was killed"), UCataclysmSkillEffects::IsDead(Back)))
	{
		return false;
	}
	Mode->HandleStairsTaken();
	if (!TestEqual(TEXT("set-up: its stairs went down to floor 2"), Mode->FloorNumber, 2)
		|| !TestTrue(TEXT("set-up: which is the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	const ACataclysmEnemyCharacter* Last = Mode->CataclysmBossNow();
	if (!TestNotNull(TEXT("set-up: floor 2's Cataclysm Boss stands"), Last))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: floor 2's boss belongs to War"), static_cast<int32>(Mode->CataclysmTheBossBelongsTo()),
			  static_cast<int32>(ECataclysmType::War));
	TestEqual(TEXT("CONTROL: floor 2's boss stands at the Cataclysm Boss rung, 5"), Last->RarityStep,
			  ACataclysmDungeonGameMode::CataclysmBossRung);
	TestTrue(TEXT("CONTROL: floor 2's boss is War's Cataclysm Boss class"),
			 Last->GetClass() == ACataclysmDungeonGameMode::CataclysmBossClassFor(ECataclysmType::War).Get());
	TestFalse(TEXT("CONTROL: and is not the Psyker"), Last->IsA<ACataclysmPsykerCharacter>());

	AddInfo(FString::Printf(TEXT("EARLIER ARENA: floor 1 %s at rung %d, put back as %s at rung %d; floor 2 %s at rung %d"),
							*FirstClass, FirstRung, *Back->GetClass()->GetName(), Back->RarityStep,
							*Last->GetClass()->GetName(), Last->RarityStep));
	return true;
}

// ---------------------------------------------------------------------------
// Whom a Cataclysm arena boss attacks. The project owner, 2026-12-05.
// ---------------------------------------------------------------------------

namespace CataclysmBossFloorTest
{
	/**
	 * A Gatekeeper with the brain every creature is given on spawning, at `Where`, holding `Health`, at `Rung` when it is
	 * above nought. Not marked as an arena's boss: a test marks it.
	 */
	ACataclysmEnemyCharacter* BossFloorGatekeeperAt(UWorld* World, const FVector& Where, int32 Rung, float Health)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ACataclysmEnemyCharacter* Gatekeeper = World->SpawnActor<ACataclysmGatekeeperCharacter>(
			ACataclysmGatekeeperCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (!Gatekeeper)
		{
			return nullptr;
		}
		if (Rung > 0)
		{
			Gatekeeper->SetRarityStep(Rung);
		}
		if (UAbilitySystemComponent* Abilities = Gatekeeper->GetAbilitySystemComponent())
		{
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Health);
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
		}
		return Gatekeeper;
	}

	/** What `Creature`'s brain would attack now, or null. */
	const AActor* BossFloorChoiceOf(const ACataclysmEnemyCharacter* Creature)
	{
		const ACataclysmEnemyController* Brain =
			Creature ? Cast<ACataclysmEnemyController>(Creature->GetController()) : nullptr;
		return Brain ? Brain->ChooseTarget() : nullptr;
	}

	FString BossFloorNameOf(const AActor* Actor)
	{
		return Actor ? Actor->GetName() : FString(TEXT("nothing"));
	}
}

/**
 * THE PROJECT OWNER, 2026-12-05: "it should target you unless a minion/gadget/trap has a taunt effect or something that
 * pulls aggro", and of which creatures, "Just the cataclysm bosses". In the owner's second Psyker fight that day 17 of
 * its 18 attacks were begun on the player's Bolt Turrets.
 *
 * A Gatekeeper at the Common rung, so a taunt can land on it, with a Bolt Turret of the player's 1.5 m from it and the
 * player 9 m from it, inside its 14 m notice. THE CONTROL, ON THE SAME CREATURE: not marked, it takes the turret. Marked,
 * it takes the player; with the player 20 m off, past its 14 m notice and inside the round room's 22 m wall radius, it
 * still takes the player and not the turret, because an arena boss takes the player at any distance; with the player
 * dead it takes nothing, and not the turret; and a taunt that lands still wins, because the rule is below the taunt.
 * Prints "ARENA BOSS CHOICE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaBossChoosesThePlayerTest,
	"Cataclysm.BossFloor.ACataclysmArenaBossChoosesThePlayerOverANearerTurretAndATauntStillWins",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaBossChoosesThePlayerTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FVector BossAt(0.0f, 3000.0f, 0.0f);
	ACataclysmEnemyCharacter* Boss = BossFloorGatekeeperAt(World, BossAt, /*Rung=*/0, /*Health=*/1000.0f);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !TestNotNull(TEXT("set-up: a Gatekeeper"), Boss)
		|| !TestNotNull(TEXT("set-up: with its brain"), Cast<ACataclysmEnemyController>(Boss->GetController())))
	{
		return false;
	}
	const FVector Near = BossAt + FVector(900.0f, 0.0f, 0.0f);
	Player.Character->SetActorLocation(Near);
	ACataclysmMinion* Turret = ACataclysmMinion::Spawn(Player.Character, BossAt + FVector(150.0f, 0.0f, 0.0f),
													  /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("BoltTurret"));
	if (!TestNotNull(TEXT("set-up: a Bolt Turret of the player's"), Turret))
	{
		return false;
	}
	TestFalse(TEXT("set-up: the turret is sought, as a Bolt Turret's row says"), Turret->bDrawsNoAttention);
	TestTrue(TEXT("set-up: the player stands within its notice"),
			 FVector::Dist(Near, BossAt) < Boss->NoticesFromCm());
	TestFalse(TEXT("set-up: it is not a boss, so a taunt can land on it"), Boss->IsBoss());

	const AActor* Unmarked = BossFloorChoiceOf(Boss);
	Boss->bIsACataclysmArenaBoss = true;
	const AActor* Marked = BossFloorChoiceOf(Boss);
	const FVector Far = BossAt + FVector(2000.0f, 0.0f, 0.0f);
	Player.Character->SetActorLocation(Far);
	const AActor* PlayerOutOfSight = BossFloorChoiceOf(Boss);
	const bool bMarkedDead = UCataclysmSkillEffects::MarkDead(Player.Character);
	const AActor* PlayerDead = BossFloorChoiceOf(Boss);
	const bool bStoodBackUp = UCataclysmSkillEffects::ClearDead(Player.Character);
	Player.Character->SetActorLocation(Near);
	const bool bTaunted = UCataclysmTaunt::ApplyTaunt(Turret, Boss, 10.0f);
	const AActor* WhileTaunted = BossFloorChoiceOf(Boss);

	AddInfo(FString::Printf(TEXT("ARENA BOSS CHOICE: unmarked %s; marked %s; player 20 m off %s; player dead %s; taunted (%s) %s"),
							*BossFloorNameOf(Unmarked), *BossFloorNameOf(Marked), *BossFloorNameOf(PlayerOutOfSight),
							*BossFloorNameOf(PlayerDead),
							bTaunted ? TEXT("landed") : TEXT("refused"), *BossFloorNameOf(WhileTaunted)));
	TestTrue(TEXT("CONTROL: not marked, it takes the nearer turret, as every creature does"), Unmarked == Turret);
	TestTrue(TEXT("**marked as an arena's boss, it takes the player over the nearer turret**"),
			 Marked == Player.Character);
	TestTrue(TEXT("set-up: 20 m is past its notice"), FVector::Dist(Far, BossAt) > Boss->NoticesFromCm());
	TestTrue(TEXT("set-up: and inside the round room's wall"),
			 FVector::Dist(Far, BossAt) < ACataclysmDungeonFloor::RoundRoomWallRadiusCm);
	TestTrue(TEXT("**with the player past its notice it still takes the player, and not the turret**"),
			 PlayerOutOfSight == Player.Character);
	TestTrue(TEXT("set-up: the player was marked dead"), bMarkedDead);
	TestNull(TEXT("**with the player dead it takes nothing, and not the turret**"), PlayerDead);
	TestTrue(TEXT("set-up: and stood back up before the taunt"), bStoodBackUp);
	TestTrue(TEXT("set-up: the turret's taunt landed"), bTaunted);
	TestTrue(TEXT("**a taunt that lands still wins: it takes the turret that taunted it**"), WhileTaunted == Turret);
	return true;
}

/**
 * AN ORDINARY DUNGEON'S BOSS IS UNCHANGED, and a boss's immunity to a taunt is unchanged. One Gatekeeper at the Cataclysm
 * Boss rung, 5, beside a Bolt Turret, with the player 9 m off. Not marked, as every ordinary dungeon's boss is, it takes
 * the turret. Marked, it takes the player, and a taunt from the turret is refused because it is a boss, so it still
 * takes the player. Prints "ORDINARY BOSS CHOICE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOrdinaryBossChoosesTheTurretTest,
	"Cataclysm.BossFloor.AnOrdinaryBossStillChoosesTheNearerTurretAndAMarkedOneIsNotTaunted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmOrdinaryBossChoosesTheTurretTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FVector BossAt(0.0f, 3000.0f, 0.0f);
	ACataclysmEnemyCharacter* Boss =
		BossFloorGatekeeperAt(World, BossAt, ACataclysmDungeonGameMode::CataclysmBossRung, /*Health=*/1000.0f);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !TestNotNull(TEXT("set-up: a Gatekeeper"), Boss)
		|| !TestNotNull(TEXT("set-up: with its brain"), Cast<ACataclysmEnemyController>(Boss->GetController())))
	{
		return false;
	}
	const FVector Near = BossAt + FVector(900.0f, 0.0f, 0.0f);
	Player.Character->SetActorLocation(Near);
	ACataclysmMinion* Turret = ACataclysmMinion::Spawn(Player.Character, BossAt + FVector(150.0f, 0.0f, 0.0f),
													  /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("BoltTurret"));
	if (!TestNotNull(TEXT("set-up: a Bolt Turret of the player's"), Turret))
	{
		return false;
	}
	TestTrue(TEXT("set-up: it is a boss"), Boss->IsBoss());
	TestTrue(TEXT("set-up: the player stands within its notice"),
			 FVector::Dist(Near, BossAt) < Boss->NoticesFromCm());

	const AActor* Ordinary = BossFloorChoiceOf(Boss);
	Boss->bIsACataclysmArenaBoss = true;
	const bool bTaunted = UCataclysmTaunt::ApplyTaunt(Turret, Boss, 10.0f);
	const AActor* Marked = BossFloorChoiceOf(Boss);

	AddInfo(FString::Printf(TEXT("ORDINARY BOSS CHOICE: unmarked %s; marked, taunt %s, %s"), *BossFloorNameOf(Ordinary),
							bTaunted ? TEXT("landed") : TEXT("refused"), *BossFloorNameOf(Marked)));
	TestTrue(TEXT("**an ordinary dungeon's boss, not marked, still takes the nearer turret**"), Ordinary == Turret);
	TestFalse(TEXT("**a boss is still immune to the turret's taunt**"), bTaunted);
	TestTrue(TEXT("**so marked, it takes the player**"), Marked == Player.Character);
	return true;
}

/**
 * THE MARK IS GIVEN WHERE THE FLOOR RECORDS ITS CATACLYSM BOSS: when the population places it, and when a load puts the
 * saved one back. The same two steps as `ALoadFindsTheSavedCataclysmBossAndNotOneThatRoseFromTheDead`. CONTROLS: a
 * Gatekeeper at the Cataclysm Boss rung that nothing recorded is not marked, and one whose record says it rose from the
 * dead, which a load does not take for the boss, is not marked either.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaBossIsMarkedTest,
	"Cataclysm.BossFloor.TheCataclysmBossIsMarkedAsAnArenaBossWhenPlacedAndWhenALoadPutsItBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaBossIsMarkedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 2, ECataclysmDungeonType::Cataclysm,
							  ECataclysmDungeonSubType::None) == INDEX_NONE)
	{
		return false;
	}
	if (!TestTrue(TEXT("set-up: floor 2 was reached"), Mode->GoToFloor(2)))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Placed = Mode->CataclysmBossNow();
	if (!TestNotNull(TEXT("set-up: the floor's Cataclysm Boss stands"), Placed))
	{
		return false;
	}
	TestTrue(TEXT("**placed by the population, the Cataclysm Boss is marked as an arena's boss**"),
			 Placed->bIsACataclysmArenaBoss);

	// THE LOAD DESTROYS THE PLACED FLOOR'S CREATURES, which raises no death notice.
	Placed->Destroy();
	const auto GatekeeperAtTheBossRung = [World](const FVector& Where)
	{
		return BossFloorGatekeeperAt(World, Where, ACataclysmDungeonGameMode::CataclysmBossRung, /*Health=*/1000.0f);
	};
	ACataclysmEnemyCharacter* Risen = GatekeeperAtTheBossRung(FVector(-800.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Saved = GatekeeperAtTheBossRung(FVector(800.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a risen Gatekeeper was put back"), Risen)
		|| !TestNotNull(TEXT("set-up: and the saved boss"), Saved))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: a Gatekeeper at the Cataclysm Boss rung that nothing recorded is not marked"),
			  Saved->bIsACataclysmArenaBoss);

	FCataclysmSavedCreature RisenRecord;
	RisenRecord.RarityStep = ACataclysmDungeonGameMode::CataclysmBossRung;
	RisenRecord.bRisenFromTheDead = true;
	Mode->RestoreCreatureRoles(*Risen, RisenRecord);
	TestFalse(TEXT("CONTROL: one that rose from the dead, which a load does not take for the boss, is not marked"),
			  Risen->bIsACataclysmArenaBoss);

	FCataclysmSavedCreature BossRecord;
	BossRecord.RarityStep = ACataclysmDungeonGameMode::CataclysmBossRung;
	Mode->RestoreCreatureRoles(*Saved, BossRecord);
	TestTrue(TEXT("set-up: the load takes the saved Gatekeeper for the Cataclysm Boss"), Mode->CataclysmBossNow() == Saved);
	TestTrue(TEXT("**put back by a load, it is marked again**"), Saved->bIsACataclysmArenaBoss);
	return true;
}

// ---------------------------------------------------------------------------
// War creature squads slice S2 (2026-12-12): a War floor's boss is the Champion, a Centurion at the Boss rung, and a
// squad guards it. The coordinating session's rulings Q1 to Q10 of 2026-12-12, in `docs/DECISIONS.md`.
// ---------------------------------------------------------------------------

/**
 * Floor 1 of a 3-floor Elite Basic dungeon War sent. Its floor's boss is a Centurion at the Boss rung named "Champion"
 * (Q7), no Gatekeeper stands there, and a whole squad of War's creatures, none of them a boss, shares its pack. While it
 * stands the floor's boss alone seals the stairs; its death drops floor 1's one guaranteed item and opens them. THE
 * CONTROLS are the Gatekeeper tests above, on floors Demonic and Death sent. Prints "WAR CHAMPION".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedBossWarChampionTest,
	"Cataclysm.PlacedBoss.AWarFloorsBossIsTheChampionWithItsGuardAndItsDeathDropsAndOpensTheStairs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedBossWarChampionTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	// A FLOOR THAT WANTS A FEW CREATURES, NOT NONE: the scene's `EnemyScale` of 0 wants none, and a War boss's guard counts
	// toward the floor's creatures, so that floor gets none (ruling Q2). The first full S2 window measured it: "in pack -1
	// with a guard of 0" (2026-12-12). 0.05 of the usual density wants a few on any floor a boss stands on (0.24 a walkable
	// cell); the guard is counted first, so it takes most or all of them.
	Mode->EnemyScale = 0.05f;
	// PLAY BEGUN, so the game mode hears the boss die (`AFloorBossesDeathDropsItsGuaranteedItems` says why).
	Mode->StartPlay();
	if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 3, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::Elite,
							  /*bWakeTheBoss=*/true, ECataclysmType::War)
		== INDEX_NONE)
	{
		return false;
	}
	ACataclysmEnemyCharacter* Boss = Mode->FloorBossNow();
	if (!TestNotNull(TEXT("set-up: floor 1 of War's Elite dungeon has a floor boss"), Boss)
		|| !TestFalse(TEXT("set-up: the dungeon is not a Rift"), Mode->IsARift())
		|| !TestFalse(TEXT("set-up: floor 1 is not the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	int32 Guard = 0;
	int32 GuardNotWars = 0;
	int32 GuardBosses = 0;
	for (const ACataclysmEnemyCharacter* Enemy : Mode->FloorEnemies)
	{
		if (IsValid(Enemy) && Enemy != Boss && Boss->PackGroup != INDEX_NONE && Enemy->PackGroup == Boss->PackGroup)
		{
			++Guard;
			GuardNotWars += Enemy->IsA<ACataclysmWarCreatureCharacter>() ? 0 : 1;
			GuardBosses += Enemy->IsBoss() ? 1 : 0;
		}
	}
	const FString Name = UCataclysmCreaturePanel::NameOf(Boss, UCataclysmCreaturePanel::LoadEnemyArchetypeTable());
	AddInfo(FString::Printf(TEXT("WAR CHAMPION: %s at rung %d named '%s' in pack %d with a guard of %d"),
							*Boss->GetClass()->GetName(), Boss->RarityStep, *Name, Boss->PackGroup, Guard));
	TestTrue(TEXT("**the floor's boss is a Centurion**"), Boss->IsA<ACataclysmCenturionCharacter>());
	TestEqual(TEXT("**at the Boss rung**"), Boss->RarityStep, ACataclysmEnemyCharacter::FirstBossRarityStep);
	TestEqual(TEXT("**named the Champion on its bar**"), Name,
			  FString(ACataclysmCenturionCharacter::ChampionName));
	TestNull(TEXT("**and no Gatekeeper stands on the floor**"), BossFloorGatekeeper(Mode));
	TestTrue(TEXT("**a whole squad shares its pack, five at the least (a Herald squad)**"), Guard >= 5);
	TestEqual(TEXT("every one of them War's own"), GuardNotWars, 0);
	TestEqual(TEXT("and none of them a boss"), GuardBosses, 0);

	const FName Seal(ACataclysmDungeonGameMode::FloorBossSealKey);
	TestTrue(TEXT("**while it stands, the floor's boss alone seals the stairs**"),
			 Mode->StairsSealedBy() == TArray<FName>({Seal}));
	const int32 Before = GuaranteedItemsInAll(GuaranteedItemsStanding(World));
	ReadyTheBossToDie(Boss);
	UCataclysmSkillEffects::ApplyHit(Player.Character, Boss, 100000.0f);
	if (!TestTrue(TEXT("set-up: the player's blow killed it"), UCataclysmSkillEffects::IsDead(Boss)))
	{
		return false;
	}
	TestEqual(TEXT("**its death drops floor 1's one guaranteed item**"),
			  GuaranteedItemsInAll(GuaranteedItemsStanding(World)) - Before, 1);
	TestTrue(TEXT("**and nothing seals the stairs once it is dead**"), Mode->StairsSealedBy().IsEmpty());
	return true;
}

/**
 * THE GRATE OVER THE STAIRS IS THERE WHILE A FLOOR'S BOSS HOLDS THEM SHUT, AND GONE AFTER IT. The coordinating session's order of
 * 2026-12-24: it falls in 0.4 seconds, nobody goes down before it is gone, and a load finds it as it is.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedBossGrateTest,
	"Cataclysm.PlacedBoss.AGrateShutsTheStairsWhileTheFloorsBossStands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedBossGrateTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode) || !TestTrue(TEXT("a possessed player"), Player.IsUsable())
		|| EnterBossFloorDungeon(*this, Mode, Scene.Run, 3, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::Elite)
			== INDEX_NONE)
	{
		return false;
	}
	ACataclysmEnemyCharacter* Boss = Mode->FloorBossNow();
	ACataclysmDungeonStairs* Stairs = Mode->Stairs;
	if (!TestNotNull(TEXT("set-up: floor 1 has a boss"), Boss) || !TestNotNull(TEXT("set-up: and stairs"), Stairs))
	{
		return false;
	}
	TestTrue(TEXT("**while it stands the grate lies there**"), Stairs->AreBarred() && Stairs->GrateIsSeen());
	Mode->ShowWhatTheRulesCount();
	TestEqual(TEXT("and stays"), Stairs->HowFarTheGrateFell(), 0.0f, 0.001f);
	Player.Character->SetActorLocation(Stairs->GetActorLocation() + FVector(0.0, 0.0, 160.0));
	TestFalse(TEXT("who stands on it does not go down"), Stairs->LookForThePlayer());
	Mode->RestoreFloorRuleState(Mode->FloorRuleStateNow());
	TestTrue(TEXT("a load finds it there"), Stairs->AreBarred() && Stairs->GrateIsSeen());

	ReadyTheBossToDie(Boss);
	UCataclysmSkillEffects::ApplyHit(Player.Character, Boss, 100000.0f);
	if (!TestTrue(TEXT("set-up: the boss was killed"), Mode->StairsSealedBy().IsEmpty()))
	{
		return false;
	}
	Mode->ShowWhatTheRulesCount();
	Stairs->AdvanceSteps(0.3f);
	TestTrue(TEXT("then it falls"), Stairs->AreBarred() && Stairs->HowFarTheGrateFell() > 0.5f);
	Player.Character->SetActorLocation(Stairs->GetActorLocation() + FVector(0.0, 0.0, 160.0));
	TestFalse(TEXT("**and nobody goes down before it is gone**"), Stairs->LookForThePlayer());
	TestEqual(TEXT("so this is still floor 1"), Mode->FloorNumber, 1);
	Mode->RestoreFloorRuleState(Mode->FloorRuleStateNow());
	TestFalse(TEXT("**a load finds it gone, without a fall**"), Stairs->AreBarred() || Stairs->GrateIsSeen());

	// OFF THEM AND ON AGAIN: a load asks a player who stands on open stairs to step off first.
	Player.Character->SetActorLocation(Stairs->GetActorLocation() + FVector(ACataclysmDungeonStairs::ReachCm + 200.0, 0.0, 100.0));
	TestFalse(TEXT("beside them nobody goes down"), Stairs->LookForThePlayer());
	Player.Character->SetActorLocation(Stairs->GetActorLocation() + FVector(0.0, 0.0, 160.0));
	TestTrue(TEXT("and one goes down"), Stairs->LookForThePlayer());
	TestEqual(TEXT("to floor 2"), Mode->FloorNumber, 2);
	TestTrue(TEXT("where the next boss's stairs are shut from the start"),
			 Mode->FloorBossNow() != nullptr && Stairs->AreBarred() && Stairs->GrateIsSeen());
	return true;
}

/**
 * A LOAD FINDS WAR'S CHAMPION AGAIN (Q8): with the rebuilt floor's boss destroyed, as a load destroys it, a Centurion put
 * back at the Boss rung (`RestoreCreatureRoles`) is the floor's boss and seals the stairs. CONTROL: a Centurion put back
 * at Herald, the highest rung a squad's leader stands on, is not and seals nothing. And the rule the load and Nothing Is
 * Forgotten share, `CouldBeTheFloorsBoss`, answers yes for a Gatekeeper at any rung.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedBossWarChampionLoadTest,
	"Cataclysm.PlacedBoss.ALoadFindsAWarFloorsChampionAgainAndNotAHeraldCenturion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedBossWarChampionLoadTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 3, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::Elite,
							  /*bWakeTheBoss=*/true, ECataclysmType::War)
		== INDEX_NONE)
	{
		return false;
	}
	ACataclysmEnemyCharacter* Rebuilt = Mode->FloorBossNow();
	if (!TestNotNull(TEXT("set-up: the rebuilt floor's boss stands"), Rebuilt)
		|| !TestTrue(TEXT("set-up: and it is a Centurion"), Rebuilt->IsA<ACataclysmCenturionCharacter>()))
	{
		return false;
	}
	Rebuilt->Destroy();
	if (!TestNull(TEXT("set-up: with it destroyed no floor boss stands"), Mode->FloorBossNow())
		|| !TestTrue(TEXT("set-up: and nothing seals the stairs"), Mode->StairsSealedBy().IsEmpty()))
	{
		return false;
	}

	const auto SpawnAt = [World](UClass* Class, const FVector& Where, int32 Rung) -> ACataclysmEnemyCharacter*
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ACataclysmEnemyCharacter* Creature =
			World->SpawnActor<ACataclysmEnemyCharacter>(Class, Where, FRotator::ZeroRotator, Spawn);
		if (Creature)
		{
			Creature->SetRarityStep(Rung);
		}
		return Creature;
	};
	const FName Seal(ACataclysmDungeonGameMode::FloorBossSealKey);
	const int32 Herald = ACataclysmEnemyCharacter::FirstBossRarityStep - 1;

	// CONTROL: A CENTURION AT HERALD, A SQUAD'S LEADER.
	ACataclysmEnemyCharacter* Leader =
		SpawnAt(ACataclysmCenturionCharacter::StaticClass(), FVector(-800.0f, 0.0f, 0.0f), Herald);
	if (!TestNotNull(TEXT("set-up: a Herald Centurion was put back"), Leader))
	{
		return false;
	}
	FCataclysmSavedCreature LeaderRecord;
	LeaderRecord.RarityStep = Herald;
	Mode->RestoreCreatureRoles(*Leader, LeaderRecord);
	TestNull(TEXT("CONTROL: a Centurion put back at Herald is not the floor's boss"), Mode->FloorBossNow());
	TestFalse(TEXT("CONTROL: and seals nothing"), Mode->StairsSealedBy().Contains(Seal));
	TestFalse(TEXT("CONTROL: nor could it be the floor's boss"), ACataclysmDungeonGameMode::CouldBeTheFloorsBoss(*Leader));

	// THE SAVED CHAMPION.
	ACataclysmEnemyCharacter* Saved = SpawnAt(ACataclysmCenturionCharacter::StaticClass(), FVector(800.0f, 0.0f, 0.0f),
											  ACataclysmEnemyCharacter::FirstBossRarityStep);
	if (!TestNotNull(TEXT("set-up: the saved Champion was put back"), Saved))
	{
		return false;
	}
	FCataclysmSavedCreature BossRecord;
	BossRecord.RarityStep = ACataclysmEnemyCharacter::FirstBossRarityStep;
	Mode->RestoreCreatureRoles(*Saved, BossRecord);
	TestTrue(TEXT("**the saved Champion is the floor's boss again**"), Mode->FloorBossNow() == Saved);
	TestTrue(TEXT("**and it seals the stairs again, alone**"), Mode->StairsSealedBy() == TArray<FName>({Seal}));

	ACataclysmEnemyCharacter* Keeper =
		SpawnAt(ACataclysmGatekeeperCharacter::StaticClass(), FVector(0.0f, 800.0f, 0.0f), 0);
	TestTrue(TEXT("and a Gatekeeper at any rung could be a floor's boss, as before"),
			 Keeper != nullptr && ACataclysmDungeonGameMode::CouldBeTheFloorsBoss(*Keeper));
	return true;
}

// ---------------------------------------------------------------------------
// A boss floor's stairs stay sealed until its placed Boss dies, and a boss whose death does not win the run takes the
// last floor's guaranteed items. Issue #3047 B-2.
// ---------------------------------------------------------------------------

namespace CataclysmBossFloorTest
{
	/** The panel's line for a boss floor's placed Boss, as the panel would draw it, or empty when the panel lists none. */
	FString FloorBossPanelLine(const ACataclysmDungeonGameMode* Mode)
	{
		using Layout = UCataclysmFloorModifierPanelLayout;
		const TArray<FCataclysmFloorModifierLine> Lines = Layout::LinesFor(
			Mode->RowsTheFloorPanelLists(), UCataclysmDungeonModifierTable::LoadDungeonModifierTable(),
			Mode->LiveCountsForTheFloor());
		for (const FCataclysmFloorModifierLine& Line : Lines)
		{
			if (Line.bIsTheFloorBoss)
			{
				return Layout::NameLineFor(Line);
			}
		}
		return FString();
	}

	/** The hoard's items standing in the world now. */
	int32 HoardItemsStanding(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
		{
			Count += It->bAHoardItem ? 1 : 0;
		}
		return Count;
	}

	const TCHAR* const FloorBossSealedLine = TEXT("The floor's boss (it stands; the stairs are sealed until it dies)");
	const TCHAR* const FloorBossOpenLine = TEXT("The floor's boss (the stairs are open)");
}

/**
 * THE OWNER, 2026-12-02: "in Elite dungeons the stairs should be disabled until the boss is beaten on each floor". Floor
 * 1 of a 3-floor Elite Basic dungeon: while its placed Boss stands, `StairsSealedBy` names `Floor_Boss` alone, taking the
 * stairs leaves the player on floor 1, and the panel says the boss seals them. Once the player kills it, nothing seals
 * them, the panel says they are open, and taking them goes down to floor 2. Prints "ELITE SEAL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedBossEliteSealTest,
	"Cataclysm.PlacedBoss.AnEliteFloorsStairsStaySealedUntilItsBossDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedBossEliteSealTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Mode->StartPlay();
	if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 3, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::Elite)
		== INDEX_NONE)
	{
		return false;
	}
	ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
	if (!TestNotNull(TEXT("set-up: floor 1 of an Elite dungeon has its placed Boss"), Boss)
		|| !TestTrue(TEXT("set-up: and it is the floor's boss"), Mode->FloorBossNow() == Boss)
		|| !TestFalse(TEXT("set-up: floor 1 is not the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	const FName Seal(ACataclysmDungeonGameMode::FloorBossSealKey);
	// A BASIC DUNGEON, because a Quest dungeon takes its sender's rules: one Demonic sent is a Rift, whose altars seal
	// every floor and whose last floor's boss seals under its own key. Entered as a Quest dungeon, these tests failed
	// in the window of 2026-12-10 in exactly that way.
	if (!TestFalse(TEXT("set-up: the dungeon is not a Rift"), Mode->IsARift()))
	{
		return false;
	}

	TestTrue(TEXT("**while it stands, the floor's boss alone seals the stairs**"),
			 Mode->StairsSealedBy() == TArray<FName>({Seal}));
	TestEqual(TEXT("and the floor panel says so"), FloorBossPanelLine(Mode), FString(FloorBossSealedLine));
	Mode->HandleStairsTaken();
	TestEqual(TEXT("**taking the stairs leaves the player on floor 1**"), Mode->FloorNumber, 1);

	ReadyTheBossToDie(Boss);
	UCataclysmSkillEffects::ApplyHit(Player.Character, Boss, 100000.0f);
	if (!TestTrue(TEXT("set-up: the player's blow killed it"), UCataclysmSkillEffects::IsDead(Boss)))
	{
		return false;
	}
	TestTrue(TEXT("**once it is dead nothing seals the stairs**"), Mode->StairsSealedBy().IsEmpty());
	TestEqual(TEXT("and the floor panel says they are open"), FloorBossPanelLine(Mode), FString(FloorBossOpenLine));
	Mode->HandleStairsTaken();
	TestEqual(TEXT("**and taking them goes down to floor 2**"), Mode->FloorNumber, 2);
	AddInfo(FString::Printf(TEXT("ELITE SEAL: floor %d after the boss died and the stairs were taken"), Mode->FloorNumber));
	return true;
}

/**
 * THE OWNER, 2026-12-02: "... and same for normal dungeons for the final floor". A 3-floor Basic dungeon of no sub-type:
 * floor 1 has no boss, so nothing seals its stairs, the panel lists no boss line and taking them goes down. Its last
 * floor's placed Boss seals the way out until it dies. Prints "LAST FLOOR SEAL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedBossLastFloorSealTest,
	"Cataclysm.PlacedBoss.AnOrdinaryDungeonsLastFloorIsSealedUntilItsBossDiesAndItsOtherFloorsAreOpen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedBossLastFloorSealTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Mode->StartPlay();
	if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 3, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None)
		== INDEX_NONE)
	{
		return false;
	}
	const FName Seal(ACataclysmDungeonGameMode::FloorBossSealKey);
	// A BASIC DUNGEON, because a Quest dungeon takes its sender's rules: one Demonic sent is a Rift, whose altars seal
	// every floor and whose last floor's boss seals under its own key. Entered as a Quest dungeon, these tests failed
	// in the window of 2026-12-10 in exactly that way.
	if (!TestFalse(TEXT("set-up: the dungeon is not a Rift"), Mode->IsARift()))
	{
		return false;
	}

	// FLOOR 1: NO BOSS, NOTHING SEALED.
	TestNull(TEXT("set-up: floor 1 of an ordinary dungeon has no placed Boss"), Mode->FloorBossNow());
	TestTrue(TEXT("**floor 1's stairs are open from the start**"), Mode->StairsSealedBy().IsEmpty());
	TestEqual(TEXT("and the panel lists no boss line there"), FloorBossPanelLine(Mode), FString());
	Mode->HandleStairsTaken();
	TestEqual(TEXT("**taking them goes down to floor 2**"), Mode->FloorNumber, 2);

	// THE LAST FLOOR: SEALED UNTIL ITS BOSS DIES.
	if (!TestTrue(TEXT("set-up: floor 3 was reached"), Mode->GoToFloor(3))
		|| !TestTrue(TEXT("set-up: and is the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
	if (!TestNotNull(TEXT("set-up: the last floor has its placed Boss"), Boss)
		|| !TestTrue(TEXT("set-up: and it is the floor's boss"), Mode->FloorBossNow() == Boss))
	{
		return false;
	}
	TestTrue(TEXT("**while it stands, the floor's boss alone seals the way out**"),
			 Mode->StairsSealedBy() == TArray<FName>({Seal}));
	TestEqual(TEXT("and the floor panel says so"), FloorBossPanelLine(Mode), FString(FloorBossSealedLine));

	ReadyTheBossToDie(Boss);
	UCataclysmSkillEffects::ApplyHit(Player.Character, Boss, 100000.0f);
	if (!TestTrue(TEXT("set-up: the player's blow killed it"), UCataclysmSkillEffects::IsDead(Boss)))
	{
		return false;
	}
	TestTrue(TEXT("**once it is dead the way out is open**"), Mode->StairsSealedBy().IsEmpty());
	TestEqual(TEXT("and the floor panel says so"), FloorBossPanelLine(Mode), FString(FloorBossOpenLine));
	AddInfo(TEXT("LAST FLOOR SEAL: floor 1 open, the last floor sealed until its boss died"));
	return true;
}

/**
 * THE OWNER, 2026-12-02: "This rule obviously doesn't apply to horde dungeons." The last floor of an ordinary dungeon,
 * its placed Boss standing, with the brief's Horde mark (`FCataclysmFloorBrief::bWaveWalksIn`) set: nothing seals the
 * stairs and the panel lists no boss line. CONTROL: the same floor with the mark cleared is sealed by `Floor_Boss`.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedBossHordeTest,
	"Cataclysm.PlacedBoss.AHordeFloorIsNeverSealedByItsBoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedBossHordeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 2, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None)
			== INDEX_NONE
		|| !TestTrue(TEXT("set-up: floor 2 was reached"), Mode->GoToFloor(2))
		|| !TestNotNull(TEXT("set-up: its placed Boss stands"), Mode->FloorBossNow()))
	{
		return false;
	}
	const FName Seal(ACataclysmDungeonGameMode::FloorBossSealKey);
	// A BASIC DUNGEON, because a Quest dungeon takes its sender's rules: one Demonic sent is a Rift, whose altars seal
	// every floor and whose last floor's boss seals under its own key. Entered as a Quest dungeon, these tests failed
	// in the window of 2026-12-10 in exactly that way.
	if (!TestFalse(TEXT("set-up: the dungeon is not a Rift"), Mode->IsARift()))
	{
		return false;
	}

	Mode->FloorBrief.bWaveWalksIn = false;
	TestTrue(TEXT("CONTROL: without the Horde mark, the floor's boss seals the stairs"),
			 Mode->StairsSealedBy().Contains(Seal));

	Mode->FloorBrief.bWaveWalksIn = true;
	TestFalse(TEXT("**with the Horde mark, the floor's boss seals nothing**"), Mode->StairsSealedBy().Contains(Seal));
	TestEqual(TEXT("and the panel lists no boss line"), FloorBossPanelLine(Mode), FString());
	return true;
}

/**
 * A LOAD CANNOT LET THE PLAYER PAST A LIVING BOSS. Floor 1 of an Elite dungeon: the rebuilt floor's boss is destroyed,
 * as a load destroys it without a death notice, and nothing seals the stairs. The saved Gatekeeper put back
 * (`RestoreCreatureRoles`) is the floor's boss again and seals them. CONTROL: a Gatekeeper put back that rose from the
 * dead is not the boss and seals nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedBossLoadSealTest,
	"Cataclysm.PlacedBoss.ALoadUnderALivingFloorBossKeepsTheStairsSealed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedBossLoadSealTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 3, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::Elite)
		== INDEX_NONE)
	{
		return false;
	}
	ACataclysmEnemyCharacter* Rebuilt = Mode->FloorBossNow();
	if (!TestNotNull(TEXT("set-up: the rebuilt floor's boss stands"), Rebuilt))
	{
		return false;
	}
	const FName Seal(ACataclysmDungeonGameMode::FloorBossSealKey);
	// A BASIC DUNGEON, because a Quest dungeon takes its sender's rules: one Demonic sent is a Rift, whose altars seal
	// every floor and whose last floor's boss seals under its own key. Entered as a Quest dungeon, these tests failed
	// in the window of 2026-12-10 in exactly that way.
	if (!TestFalse(TEXT("set-up: the dungeon is not a Rift"), Mode->IsARift()))
	{
		return false;
	}

	Rebuilt->Destroy();
	if (!TestNull(TEXT("set-up: with it destroyed no floor boss stands"), Mode->FloorBossNow())
		|| !TestTrue(TEXT("set-up: and nothing seals the stairs"), Mode->StairsSealedBy().IsEmpty()))
	{
		return false;
	}

	const auto SpawnGatekeeper = [World](const FVector& Where) -> ACataclysmEnemyCharacter*
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ACataclysmEnemyCharacter* Gatekeeper = World->SpawnActor<ACataclysmGatekeeperCharacter>(
			ACataclysmGatekeeperCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Gatekeeper)
		{
			Gatekeeper->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
		}
		return Gatekeeper;
	};

	// CONTROL: ONE THAT ROSE FROM THE DEAD.
	ACataclysmEnemyCharacter* Risen = SpawnGatekeeper(FVector(-800.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a risen Gatekeeper was put back"), Risen))
	{
		return false;
	}
	FCataclysmSavedCreature RisenRecord;
	RisenRecord.RarityStep = ACataclysmEnemyCharacter::FirstBossRarityStep;
	RisenRecord.bRisenFromTheDead = true;
	Mode->RestoreCreatureRoles(*Risen, RisenRecord);
	TestFalse(TEXT("CONTROL: a Gatekeeper that rose from the dead seals nothing"), Mode->StairsSealedBy().Contains(Seal));

	// THE SAVED BOSS.
	ACataclysmEnemyCharacter* Saved = SpawnGatekeeper(FVector(800.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: the saved boss was put back"), Saved))
	{
		return false;
	}
	FCataclysmSavedCreature BossRecord;
	BossRecord.RarityStep = ACataclysmEnemyCharacter::FirstBossRarityStep;
	Mode->RestoreCreatureRoles(*Saved, BossRecord);
	TestTrue(TEXT("the saved Gatekeeper is the floor's boss again"), Mode->FloorBossNow() == Saved);
	TestTrue(TEXT("**and it seals the stairs again, alone**"), Mode->StairsSealedBy() == TArray<FName>({Seal}));
	return true;
}

/**
 * THE COORDINATING SESSION'S RULING OF 2026-12-09 ON #3047, from the owner's "Nobody likes doing a hard fight and
 * getting nothing for it": a per-Cataclysm boss whose death does not win the run takes a dungeon's last-floor guaranteed
 * items, 2 for its one arena (one at the tier's best, one a rung below), and no hoard; the boss whose death wins the run
 * takes the hoard alone. The run faces two Cataclysms and the boss dungeon holds the first's arena; the second is
 * living, then, in the second world, stopped. Prints "EARLIER BOSS PAY".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedBossEarlierCataclysmBossTest,
	"Cataclysm.PlacedBoss.ABossWhoseDeathDoesNotWinTheRunTakesTheGuaranteedItemsAndTheWinnerTheHoardAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedBossEarlierCataclysmBossTest::RunTest(const FString& Parameters)
{
	const FCataclysmBuiltCataclysmsForTests WarAsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	using namespace CataclysmBossFloorTest;

	FString Seen;
	for (const bool bTheOtherIsStopped : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a test world was created"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FBossFloorPlayer Player(World);
		const FBossFloorScene Scene = MakeBossFloorScene(World);
		ACataclysmDungeonGameMode* Mode = Scene.Mode;
		if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
			|| !TestTrue(TEXT("a possessed player"), Player.IsUsable())
			|| !TestFalse(TEXT("set-up: the run faces a Cataclysm"), Scene.Run->ActiveCataclysms.IsEmpty()))
		{
			return false;
		}
		Mode->StartPlay();

		const ECataclysmType Own = Scene.Run->ActiveCataclysms[0];
		const ECataclysmType Other = Own == ECataclysmType::Death ? ECataclysmType::War : ECataclysmType::Death;
		Scene.Run->ActiveCataclysms = {Own, Other};
		Scene.Run->StoppedCataclysms.Reset();
		if (bTheOtherIsStopped)
		{
			Scene.Run->StoppedCataclysms.Add(Other);
		}
		int32 Chosen = INDEX_NONE;
		for (int32 Index = 0; Index < Scene.Run->Dungeons.Num() && Chosen == INDEX_NONE; ++Index)
		{
			if (Scene.Run->Dungeons[Index].SubType != ECataclysmDungeonSubType::CowLevel)
			{
				Chosen = Index;
			}
		}
		if (!TestTrue(TEXT("set-up: the run has a dungeon to walk"), Chosen != INDEX_NONE))
		{
			return false;
		}
		Scene.Run->Dungeons[Chosen].Arenas = {Own};
		Scene.Run->Dungeons[Chosen].Cataclysm = Own;
		if (EnterBossFloorDungeon(*this, Mode, Scene.Run, FCataclysmDungeon::ArenaScoredAsFloors,
								  ECataclysmDungeonType::Cataclysm, ECataclysmDungeonSubType::None)
			== INDEX_NONE)
		{
			return false;
		}
		ACataclysmEnemyCharacter* Boss = Mode->CataclysmBossNow();
		if (!TestNotNull(TEXT("set-up: the arena's Cataclysm Boss stands"), Boss)
			|| !TestTrue(TEXT("set-up: one arena, walked as one floor, the last"),
						 Mode->ChooseTotalFloors() == 1 && Mode->IsOnTheLastFloor()))
		{
			return false;
		}
		ECataclysmRarity Best = ECataclysmRarity::Everyday;
		ECataclysmRarity Below = ECataclysmRarity::Everyday;
		BestAndBelow(World, Best, Below);

		ReadyTheBossToDie(Boss);
		UCataclysmSkillEffects::ApplyHit(Player.Character, Boss, 100000.0f);
		if (!TestTrue(TEXT("set-up: the player's blow killed it"), UCataclysmSkillEffects::IsDead(Boss)))
		{
			return false;
		}
		const TMap<ECataclysmRarity, int32> Guaranteed = GuaranteedItemsStanding(World);
		const int32 Hoard = HoardItemsStanding(World);
		Seen += FString::Printf(TEXT("%sthe other %s: %d guaranteed, %d hoard"), Seen.IsEmpty() ? TEXT("") : TEXT("; "),
								bTheOtherIsStopped ? TEXT("stopped") : TEXT("living"),
								GuaranteedItemsInAll(Guaranteed), Hoard);
		if (!bTheOtherIsStopped)
		{
			TestEqual(TEXT("**a boss whose death does not win the run drops 2 guaranteed items**"),
					  GuaranteedItemsInAll(Guaranteed), 2);
			TestEqual(TEXT("one at the tier's best"), Guaranteed.FindRef(Best), 1);
			TestEqual(TEXT("and one a rung below"), Guaranteed.FindRef(Below), 1);
			TestEqual(TEXT("and no hoard"), Hoard, 0);
		}
		else
		{
			TestTrue(TEXT("**the boss whose death wins the run drops the hoard**"), Hoard > 0);
			TestEqual(TEXT("**and none of the guaranteed items as well**"), GuaranteedItemsInAll(Guaranteed), 0);
		}
	}
	AddInfo(FString::Printf(TEXT("EARLIER BOSS PAY: %s"), *Seen));
	return true;
}

/**
 * THE DEATH ARENA ALWAYS HAS NECROTIC GROUND, EVERY PART OF IT BUT THE BOSS'S REGENERATION. The owner, 2026-12-09: "just
 * make it so it always has necrotic ground then" and, asked which parts, "All but boss regen"
 * (`docs/Proposal_Death_Cataclysm_Boss.md`). And the coordinating session's ruling of 2026-12-10: the room's row is not
 * an active modifier, so the empire tree counts none there.
 *
 * A Cataclysm dungeon whose one arena is Death's, entered as the game enters it. On its floor: the brief carries
 * Necrotic Ground alone at a score of 0, and the empire tree's state counts no active modifier. Over one second of the
 * fog, with the Gatekeeper and one ordinary creature each held at half of ten thousand: the player's healing cut is
 * 50, the player does not burn (the owner, 2026-12-12; the burn and its control are
 * `DeathsArenaFogDoesNotBurnThePlayerAndAnOrdinaryFloorsFogStillBurnsOnePercentASecond`'s), the creature regains 3%,
 * and THE GATEKEEPER REGAINS NOTHING. The panel's line says the boss does not regenerate and the fog does not burn.
 * THE CONTROL: an ordinary dungeon that rolled Necrotic Ground counts it as one active modifier
 * and its panel line names a boss's 0.5% (a boss's own regeneration there is
 * `UnderNecroticGroundABossRegainsHalfAPercentASecondAndACommonCreatureThree`'s). Prints "DEATH ARENA FOG".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorDeathArenaFogTest,
	"Cataclysm.BossFloor.DeathsArenaHasNecroticGroundButItsBossDoesNotRegenerateAndItIsNoActiveModifier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorDeathArenaFogTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;
	using Effects = UCataclysmDungeonModifierEffects;
	using Vital = UCataclysmVitalAttributeSet;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	const FName Fog(Effects::NecroticGroundKey);
	constexpr float Max = 10000.0f;

	FString Seen;
	for (const bool bArena : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a test world was created"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FBossFloorPlayer Player(World);
		const FBossFloorScene Scene = MakeBossFloorScene(World);
		ACataclysmDungeonGameMode* Mode = Scene.Mode;
		if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
			|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
		{
			return false;
		}
		Mode->StartPlay();

		// THE DUNGEON: the arena, Death's alone; or an ordinary Basic dungeon of 3 floors that rolled the row.
		int32 Chosen = INDEX_NONE;
		for (int32 Index = 0; Index < Scene.Run->Dungeons.Num() && Chosen == INDEX_NONE; ++Index)
		{
			if (Scene.Run->Dungeons[Index].SubType != ECataclysmDungeonSubType::CowLevel)
			{
				Chosen = Index;
			}
		}
		if (!TestTrue(TEXT("set-up: the run has a dungeon to walk"), Chosen != INDEX_NONE))
		{
			return false;
		}
		if (bArena)
		{
			Scene.Run->Dungeons[Chosen].Arenas = {ECataclysmType::Death};
			if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 40, ECataclysmDungeonType::Cataclysm,
									  ECataclysmDungeonSubType::Elite) == INDEX_NONE)
			{
				return false;
			}
		}
		else
		{
			FCataclysmDungeon& Dungeon = Scene.Run->Dungeons[Chosen];
			Dungeon.Floors = 3;
			Dungeon.Type = ECataclysmDungeonType::Basic;
			Dungeon.SubType = ECataclysmDungeonSubType::None;
			Dungeon.Modifiers = {Fog};
			if (!TestTrue(TEXT("set-up: the ordinary dungeon was entered"), Mode->EnterEmpireDungeon(Dungeon.DungeonId)))
			{
				return false;
			}
		}
		const TCHAR* Where = bArena ? TEXT("the Death arena") : TEXT("CONTROL: an ordinary floor that rolled the row");

		// THE BRIEF AND THE EMPIRE TREE.
		if (!TestTrue(FString::Printf(TEXT("**%s carries Necrotic Ground and no other row**"), Where),
					  Mode->FloorBrief.Modifiers == TArray<FName>({Fog})))
		{
			return false;
		}
		const int32 Active = Mode->EmpireTreeDungeonStateHere().ModifiersActive;
		if (bArena)
		{
			TestTrue(TEXT("set-up: it is the graveyard"),
					 Mode->FloorBrief.bArena && Mode->FloorBrief.Layout == ECataclysmFloorLayout::CataclysmGraveyard);
			TestEqual(TEXT("**the arena's row adds nothing to the floor's modifier score**"),
					  Mode->FloorBrief.ModifierScore, 0.0f);
			TestEqual(TEXT("**and the empire tree counts no active modifier in the arena**"), Active, 0);
		}
		else
		{
			TestEqual(TEXT("**CONTROL: on an ordinary floor the empire tree counts the row as one active modifier**"),
					  Active, 1);
		}

		// THE PANEL'S LINE.
		const TMap<FName, FString> Counts = Mode->LiveCountsForTheFloor();
		const FString* Line = Counts.Find(Fog);
		const FString Bosses = bArena ? FString(TEXT("the boss does not regenerate"))
									  : FString::Printf(TEXT("bosses %g%%"), Effects::NecroticGroundBossRegenPercentPerSecond);
		const FString Burn = bArena ? FString(TEXT("it does not burn you"))
									: FString(TEXT("you take 1% of max health a second"));
		const FString Wanted = FString::Printf(
			TEXT("Necrotic fog: your healing -%g%%, %s; enemies regain %g%% a second, %s"),
			Effects::NecroticGroundHealingLessPercent, *Burn,
			Effects::NecroticGroundCreatureRegenPercentPerSecond, *Bosses);
		TestEqual(FString::Printf(TEXT("**%s's panel line**"), Where), Line ? *Line : FString(), Wanted);
		Seen += FString::Printf(TEXT("%s%s: %d active, \"%s\""), Seen.IsEmpty() ? TEXT("") : TEXT("; "),
								bArena ? TEXT("arena") : TEXT("ordinary"), Active, Line ? **Line : TEXT("no line"));
		if (!bArena)
		{
			continue;
		}

		// ONE SECOND OF THE FOG IN THE ARENA, the Gatekeeper and one ordinary creature each at half of ten thousand.
		ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
		if (!TestNotNull(TEXT("set-up: the arena holds its Gatekeeper"), Boss)
			|| !TestTrue(TEXT("set-up: it is the Cataclysm Boss the floor records"), Mode->CataclysmBossNow() == Boss)
			|| !TestFalse(TEXT("set-up: it can move, so the walk does not pass it over for that"),
						  ACataclysmDungeonGameMode::CreatureCannotMove(Boss)))
		{
			return false;
		}
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ACataclysmEnemyCharacter* Creature = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Player.Character->GetActorLocation() + FVector(400.0, 300.0, 0.0),
			FRotator::ZeroRotator, Spawn);
		if (!TestNotNull(TEXT("set-up: an ordinary creature"), Creature))
		{
			return false;
		}
		for (ACataclysmEnemyCharacter* Held : {Boss, Creature})
		{
			UAbilitySystemComponent* System = Held->GetAbilitySystemComponent();
			System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), Max);
			System->SetNumericAttributeBase(Vital::GetHealthAttribute(), Max / 2.0f);
		}
		UAbilitySystemComponent* Theirs = Player.Character->GetAbilitySystemComponent();
		const float PlayerBefore = Theirs->GetNumericAttribute(Vital::GetHealthAttribute());

		const int32 Beats = FMath::CeilToInt(1.0f / ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
		for (int32 Index = 0; Index < Beats; ++Index)
		{
			Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
		}
		const float BossHealth = Boss->GetAbilitySystemComponent()->GetNumericAttribute(Vital::GetHealthAttribute());
		const float CreatureHealth =
			Creature->GetAbilitySystemComponent()->GetNumericAttribute(Vital::GetHealthAttribute());
		const float PlayerAfter = Theirs->GetNumericAttribute(Vital::GetHealthAttribute());
		TestEqual(TEXT("**the player's healing is cut by 50**"),
				  Theirs->GetNumericAttribute(Vital::GetHealingReceivedReductionAttribute()),
				  Effects::NecroticGroundHealingLessPercent, 0.01f);
		TestEqual(FString::Printf(TEXT("**the player does not burn: %.1f to %.1f**"), PlayerBefore, PlayerAfter),
				  PlayerAfter, PlayerBefore, 0.01f);
		TestEqual(FString::Printf(TEXT("**the ordinary creature regained 3%% in a second: %.1f**"), CreatureHealth),
				  CreatureHealth, Max / 2.0f + Max * Effects::NecroticGroundCreatureRegenPercentPerSecond / 100.0f, 0.5f);
		TestEqual(FString::Printf(TEXT("**the Gatekeeper regained nothing: %.1f**"), BossHealth), BossHealth,
				  Max / 2.0f, 0.5f);
		Seen += FString::Printf(TEXT("; in a second the creature %.1f, the Gatekeeper %.1f, the player %.1f to %.1f"),
								CreatureHealth, BossHealth, PlayerBefore, PlayerAfter);
	}
	AddInfo(FString::Printf(TEXT("DEATH ARENA FOG: %s"), *Seen));
	return true;
}

/**
 * THE DEATH ARENA'S FOG DOES NOT BURN THE PLAYER; AN ORDINARY FLOOR'S STILL BURNS 1% OF MAXIMUM HEALTH A SECOND. The
 * owner, 2026-12-12, of the Death boss fight: "Maybe we need to remove the health drain part of the necrotic fog for
 * that fight, it's pretty agressive especially with the heal cut". The healing cut stays in both.
 *
 * Each floor is entered as `DeathsArenaHasNecroticGroundButItsBossDoesNotRegenerateAndItIsNoActiveModifier` enters it,
 * then stepped for four seconds, counting the blows the floor's hazard source lands on the player. In the arena: none,
 * and the player's health does not move. THE CONTROL, an ordinary Basic floor that rolled the row: one blow a second,
 * four, each no more than 1% of the player's maximum health. Prints "DEATH ARENA BURN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorDeathArenaFogBurnTest,
	"Cataclysm.BossFloor.DeathsArenaFogDoesNotBurnThePlayerAndAnOrdinaryFloorsFogStillBurnsOnePercentASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorDeathArenaFogBurnTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossFloorTest;
	using Effects = UCataclysmDungeonModifierEffects;
	using Vital = UCataclysmVitalAttributeSet;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	const FName Fog(Effects::NecroticGroundKey);

	FString Seen;
	for (const bool bArena : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a test world was created"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FBossFloorPlayer Player(World);
		const FBossFloorScene Scene = MakeBossFloorScene(World);
		ACataclysmDungeonGameMode* Mode = Scene.Mode;
		if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
			|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
		{
			return false;
		}
		Mode->StartPlay();

		int32 Chosen = INDEX_NONE;
		for (int32 Index = 0; Index < Scene.Run->Dungeons.Num() && Chosen == INDEX_NONE; ++Index)
		{
			if (Scene.Run->Dungeons[Index].SubType != ECataclysmDungeonSubType::CowLevel)
			{
				Chosen = Index;
			}
		}
		if (!TestTrue(TEXT("set-up: the run has a dungeon to walk"), Chosen != INDEX_NONE))
		{
			return false;
		}
		if (bArena)
		{
			Scene.Run->Dungeons[Chosen].Arenas = {ECataclysmType::Death};
			if (EnterBossFloorDungeon(*this, Mode, Scene.Run, 40, ECataclysmDungeonType::Cataclysm,
									  ECataclysmDungeonSubType::Elite) == INDEX_NONE)
			{
				return false;
			}
		}
		else
		{
			FCataclysmDungeon& Dungeon = Scene.Run->Dungeons[Chosen];
			Dungeon.Floors = 3;
			Dungeon.Type = ECataclysmDungeonType::Basic;
			Dungeon.SubType = ECataclysmDungeonSubType::None;
			Dungeon.Modifiers = {Fog};
			if (!TestTrue(TEXT("set-up: the ordinary dungeon was entered"), Mode->EnterEmpireDungeon(Dungeon.DungeonId)))
			{
				return false;
			}
		}
		const TCHAR* Where = bArena ? TEXT("the Death arena") : TEXT("CONTROL: an ordinary floor that rolled the row");
		if (!TestTrue(FString::Printf(TEXT("set-up: %s carries Necrotic Ground"), Where),
					  Mode->FloorBrief.Modifiers.Contains(Fog))
			|| !TestEqual(FString::Printf(TEXT("set-up: %s is %s arena"), Where, bArena ? TEXT("an") : TEXT("no")),
						  Mode->FloorBrief.bArena, bArena))
		{
			return false;
		}

		// THE FLOOR'S BLOWS ON THE PLAYER, counted as the game announces them: the fog's burn is dealt by the floor's
		// hazard source, and nothing else that source deals stands on either floor.
		ACataclysmPlayerCharacter* Target = Player.Character;
		UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
		if (!TestNotNull(TEXT("set-up: the announcer"), Events))
		{
			return false;
		}
		int32 Burns = 0;
		float Largest = 0.0f;
		const FDelegateHandle Listening = Events->OnHit.AddLambda(
			[&Burns, &Largest, Target](const FCataclysmHitNotice& Notice)
			{
				const bool bByTheFloor = Cast<ACataclysmFloorHazardSource>(Notice.Attacker) != nullptr
					|| Cast<ACataclysmFloorHazardSource>(Notice.DealtBy) != nullptr;
				if (Notice.Target == Target && bByTheFloor)
				{
					++Burns;
					Largest = FMath::Max(Largest, Notice.Landed);
				}
			});
		ON_SCOPE_EXIT { Events->OnHit.Remove(Listening); };

		UAbilitySystemComponent* Theirs = Target->GetAbilitySystemComponent();
		const float MaxHealth = Theirs->GetNumericAttribute(Vital::GetMaxHealthAttribute());
		const float Before = Theirs->GetNumericAttribute(Vital::GetHealthAttribute());

		// FOUR SECONDS: sixteen beats of a quarter second.
		for (int32 Index = 0; Index < 16; ++Index)
		{
			Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
		}
		const float After = Theirs->GetNumericAttribute(Vital::GetHealthAttribute());
		TestEqual(FString::Printf(TEXT("**%s cuts healing by 50**"), Where),
				  Theirs->GetNumericAttribute(Vital::GetHealingReceivedReductionAttribute()), 50.0f, 0.01f);
		if (bArena)
		{
			TestEqual(TEXT("**the Death arena's fog lands no burn on the player in four seconds**"), Burns, 0);
			TestEqual(FString::Printf(TEXT("**and the player's health does not move: %.1f to %.1f**"), Before, After),
					  After, Before, 0.01f);
		}
		else
		{
			TestEqual(TEXT("**CONTROL: an ordinary floor's fog burns the player once a second, four times in four "
						   "seconds**"), Burns, 4);
			TestTrue(FString::Printf(TEXT("**CONTROL: each burn is no more than 1%% of maximum health %.1f: the largest "
										  "%.2f**"), MaxHealth, Largest),
					 Largest > 0.0f && Largest <= MaxHealth * 0.01f + 0.01f);
			TestTrue(FString::Printf(TEXT("**CONTROL: and the player's health falls: %.1f to %.1f**"), Before, After),
					 After < Before);
		}
		Seen += FString::Printf(TEXT("%s%s: %d burn(s), largest %.2f of maximum %.1f, health %.1f to %.1f"),
								Seen.IsEmpty() ? TEXT("") : TEXT("; "), bArena ? TEXT("arena") : TEXT("ordinary"),
								Burns, Largest, MaxHealth, Before, After);
	}
	AddInfo(FString::Printf(TEXT("DEATH ARENA BURN: %s"), *Seen));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// THE DEATH ARENA'S HEADSTONES IN THE WORLD. Slice 2 of the Death boss, `docs/Proposal_Death_Cataclysm_Boss.md`. The
// rule with no world -- the places, the schedule and the draw -- is `CataclysmGraveyardHeadstonesTests.cpp`'s.
// ---------------------------------------------------------------------------------------------------------------------

#include "Character/CataclysmHeadstoneCharacter.h"
#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Components/CapsuleComponent.h"
#include "Interface/CataclysmBossBar.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "NavAreas/NavArea_Null.h"
#include "NavModifierComponent.h"
#include "Player/CataclysmPlayerController.h"

namespace CataclysmHeadstoneArenaTest
{
	using namespace CataclysmBossFloorTest;
	using Vital = UCataclysmVitalAttributeSet;

	/** The boss's maximum health the tests hold it at, so a headstone's 10% is 10,000 (4% before 2026-12-11). */
	constexpr float BossMax = 100000.0f;

	/** Enters the Cataclysm arena of `Arena` in the scene's run; its dungeon's id, or `INDEX_NONE`. */
	int32 EnterArenaDungeon(FAutomationTestBase& Test, const FBossFloorScene& Scene, ECataclysmType Arena,
							bool bWakeTheBoss = true)
	{
		Scene.Mode->StartPlay();
		for (FCataclysmDungeon& Dungeon : Scene.Run->Dungeons)
		{
			if (Dungeon.SubType != ECataclysmDungeonSubType::CowLevel)
			{
				Dungeon.Arenas = {Arena};
				break;
			}
		}
		return EnterBossFloorDungeon(Test, Scene.Mode, Scene.Run, 40, ECataclysmDungeonType::Cataclysm,
									 ECataclysmDungeonSubType::Elite, bWakeTheBoss);
	}

	/** Enters the Cataclysm arena of `Arena` in the scene's run, or returns false. */
	bool EnterArena(FAutomationTestBase& Test, const FBossFloorScene& Scene, ECataclysmType Arena,
					bool bWakeTheBoss = true)
	{
		return EnterArenaDungeon(Test, Scene, Arena, bWakeTheBoss) != INDEX_NONE;
	}

	/** One beat of the game mode, which steps the headstones. */
	void Beat(ACataclysmDungeonGameMode* Mode)
	{
		Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
	}

	/** Holds the boss at `BossMax` and this share of it. */
	void HoldTheBossAt(ACataclysmEnemyCharacter* Boss, float Share)
	{
		UAbilitySystemComponent* System = Boss->GetAbilitySystemComponent();
		System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), BossMax);
		System->SetNumericAttributeBase(Vital::GetHealthAttribute(), BossMax * Share);
	}

	/**
	 * THE BOSS'S OWN CLOCK RUNS UNTIL NO PHASE CHANGE WAITS. Death's boss roars only when its rise is over, and the headstones
	 * of a change that waits wait with it; a test that moves its health and never lets its time pass leaves them waiting for
	 * ever (the engine's first run with its body, 2027-01-01: 9 made from 35% down). In the game its frame does this.
	 */
	void LetAWaitingPhaseChangeBegin(UWorld* World, ACataclysmEnemyCharacter* Boss)
	{
		ACataclysmGraveGatekeeperCharacter* Grave = Cast<ACataclysmGraveGatekeeperCharacter>(Boss);
		for (int32 Step = 0; Grave && Grave->IsAPhaseChangeWaiting() && Step < 400; ++Step)
		{
			World->TimeSeconds += 0.05;
			Grave->Tick(0.05f);
		}
	}

	float HealthOf(const ACataclysmEnemyCharacter* Creature, const FGameplayAttribute& Attribute)
	{
		const UAbilitySystemComponent* System = Creature ? Creature->GetAbilitySystemComponent() : nullptr;
		return System ? System->GetNumericAttribute(Attribute) : -1.0f;
	}

	/** Breaks a headstone the way a player does: one blow from the player far larger than its health. */
	void Break(ACataclysmPlayerCharacter* Player, ACataclysmHeadstoneCharacter* Stone)
	{
		Stone->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		UCataclysmSkillEffects::ApplyHit(Player, Stone, 1000000.0f);
	}

	/** The indices in this state. */
	TArray<int32> InState(const ACataclysmDungeonGameMode* Mode, ECataclysmHeadstoneState Wanted)
	{
		TArray<int32> Out;
		const TArray<ECataclysmHeadstoneState>& States = Mode->HeadstoneStatesNow();
		for (int32 Index = 0; Index < States.Num(); ++Index)
		{
			if (States[Index] == Wanted)
			{
				Out.Add(Index);
			}
		}
		return Out;
	}

	FString Joined(const TArray<int32>& Values)
	{
		return FString::JoinBy(Values, TEXT(","), [](int32 Value) { return FString::FromInt(Value); });
	}
}

/**
 * THE DEATH ARENA RAISES ITS 24 HEADSTONES WHERE THE PROPOSAL PUTS THEM, and on the first beat two become active, both
 * outside the Harvest's reach. An inactive one cannot be hurt, no blow lands on it and it is nobody's target; it keeps
 * itself off the navigation mesh. THE CONTROL: War's arena, the round room, raises none. Prints "HEADSTONES RAISED".
 *
 * THE TEST WORLD BUILDS NO NAVIGATION MESH, so no path is asked for here: the test reads the modifier the headstone
 * carries, its null area and its box, as the breakable pillar's test does. The coordinating session asked for a path
 * test if the world builds navigation; it does not.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorHeadstonesRaisedTest,
	"Cataclysm.BossFloor.TheDeathArenaRaisesTwentyFourHeadstonesTwoActiveAndAnInactiveOneCannotBeHurtOrFound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorHeadstonesRaisedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHeadstoneArenaTest;
	using Rule = FCataclysmGraveyardHeadstones;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});

	FString Seen;
	for (const ECataclysmType Arena : {ECataclysmType::Death, ECataclysmType::War})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a test world was created"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FBossFloorPlayer Player(World);
		const FBossFloorScene Scene = MakeBossFloorScene(World);
		if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
			|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, Arena))
		{
			return false;
		}
		ACataclysmDungeonGameMode* Mode = Scene.Mode;
		ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
		if (!TestNotNull(TEXT("set-up: the arena holds its boss"), Boss))
		{
			return false;
		}
		const TArray<ACataclysmHeadstoneCharacter*> Stones = Mode->HeadstonesNow();
		if (Arena == ECataclysmType::War)
		{
			TestEqual(TEXT("**CONTROL: War's round room raises no headstone**"), Stones.Num(), 0);
			HoldTheBossAt(Boss, 0.5f);
			Beat(Mode);
			TestEqual(TEXT("**and has none active at half the boss's health**"), Mode->HeadstonesActive(), 0);
			Seen += FString::Printf(TEXT("; War's arena: %d headstones"), Stones.Num());
			continue;
		}

		// TWENTY-FOUR, ALL INACTIVE BEFORE THE FIRST BEAT, AT THE PLACES ROUND THE BIER.
		TestTrue(TEXT("set-up: it is the graveyard"), Mode->FloorBrief.Layout == ECataclysmFloorLayout::CataclysmGraveyard);
		if (!TestEqual(TEXT("**the Death arena raises 24 headstones**"), Stones.Num(), 24))
		{
			return false;
		}
		const FVector Bier = Mode->CurrentFloor->WorldOfCell(Mode->CurrentFloor->GetPlan().Exit);
		int32 Placed = 0;
		for (int32 Index = 0; Index < Stones.Num(); ++Index)
		{
			const ACataclysmHeadstoneCharacter* Stone = Stones[Index];
			if (!TestNotNull(FString::Printf(TEXT("headstone %d stands"), Index), Stone))
			{
				return false;
			}
			const FVector At = Stone->GetActorLocation() - Bier;
			Placed += FVector2D(At.X, At.Y).Equals(Rule::Places()[Index], 1.0) ? 1 : 0;
			TestFalse(FString::Printf(TEXT("headstone %d is inactive before the first beat"), Index), Stone->IsActive());
		}
		TestEqual(TEXT("**each stands at its place from the bier, by distance and not by cell**"), Placed, 24);

		// THE FIRST BEAT: TWO ACTIVE, BOTH OUTSIDE THE HARVEST, AT 4% OF THE BOSS'S MAXIMUM HEALTH.
		HoldTheBossAt(Boss, 1.0f);
		Beat(Mode);
		const TArray<int32> Active = InState(Mode, ECataclysmHeadstoneState::Active);
		TestEqual(TEXT("**two are active at the start**"), Active.Num(), 2);
		for (const int32 Index : Active)
		{
			TestFalse(FString::Printf(TEXT("**active headstone %d stands outside the Harvest's reach**"), Index),
					  Rule::IsInsideTheHarvest(Index));
			TestTrue(TEXT("and says it is active"), Stones[Index]->IsActive());
			TestEqual(FString::Printf(TEXT("**active headstone %d holds 4%% of the boss's maximum health**"), Index),
					  HealthOf(Stones[Index], Vital::GetMaxHealthAttribute()), BossMax * 0.10f, 0.5f);
		}

		// AN INACTIVE ONE: NOBODY'S TARGET, CANNOT BE HURT, AND A BLOW DOES NOTHING TO IT.
		const int32 InactiveIndex = InState(Mode, ECataclysmHeadstoneState::Inactive)[0];
		ACataclysmHeadstoneCharacter* Inactive = Stones[InactiveIndex];
		TestTrue(TEXT("**an inactive headstone is nobody's target**"), UCataclysmTargeting::IsNeverATarget(Inactive));
		TestTrue(TEXT("**and cannot be hurt**"), Inactive->TakesNoDamage());
		TestTrue(TEXT("**and every blow refuses it**"), UCataclysmSkillEffects::IsUntargetable(Inactive));
		const float Before = HealthOf(Inactive, Vital::GetHealthAttribute());
		Break(Player.Character, Inactive);
		TestEqual(TEXT("**the player's blow leaves its health as it was**"), HealthOf(Inactive, Vital::GetHealthAttribute()),
				  Before);
		TestFalse(TEXT("**and it stands**"), UCataclysmSkillEffects::IsDead(Inactive));
		ACataclysmHeadstoneCharacter* Lit = Stones[Active[0]];
		TestFalse(TEXT("**CONTROL: an active headstone is a target**"), UCataclysmTargeting::IsNeverATarget(Lit));
		TestFalse(TEXT("**and can be hurt**"), Lit->TakesNoDamage());

		// IT TURNS PATHS ASIDE: a navigation modifier of the null area, the size of the stone.
		const UNavModifierComponent* Block = Inactive->NavigationBlock();
		if (TestNotNull(TEXT("**a headstone carries a navigation modifier**"), Block))
		{
			TestTrue(TEXT("**of the null area, which no path crosses**"), Block->AreaClass == UNavArea_Null::StaticClass());
			TestEqual(TEXT("**its box is the stone's: 1 m wide, 1.5 m tall**"), Block->FailsafeExtent,
					  FVector(50.0, 50.0, 75.0));
		}
		TestEqual(TEXT("the capsule is the stone's width"), Inactive->GetCapsuleComponent()->GetUnscaledCapsuleRadius(), 50.0f);
		TestEqual(TEXT("and half its height"), Inactive->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), 75.0f);
		Seen += FString::Printf(TEXT("Death arena: %d headstones, %d at their places, active %s, inactive %d took a blow: %.0f to %.0f"),
								Stones.Num(), Placed, *Joined(Active), InactiveIndex, Before,
								HealthOf(Inactive, Vital::GetHealthAttribute()));
	}
	AddInfo(FString::Printf(TEXT("HEADSTONES RAISED: %s; the test world builds no navigation mesh"), *Seen));
	return true;
}

/**
 * WHAT THE PLAYER SEES OF A HEADSTONE: an inactive one has no health bar and no word and a click passes through it; an
 * active one has its bar, the word "Headstone" under it, and takes a click. The boss bar counts the active ones after the
 * boss's name. Prints "HEADSTONES SEEN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorHeadstonesSeenTest,
	"Cataclysm.BossFloor.AnActiveHeadstoneHasItsBarWordAndClickAndTheBossBarCountsThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorHeadstonesSeenTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHeadstoneArenaTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds its boss"), Boss))
	{
		return false;
	}
	HoldTheBossAt(Boss, 1.0f);
	Beat(Mode);
	const TArray<ACataclysmHeadstoneCharacter*> Stones = Mode->HeadstonesNow();
	const TArray<int32> Active = InState(Mode, ECataclysmHeadstoneState::Active);
	const TArray<int32> Inactive = InState(Mode, ECataclysmHeadstoneState::Inactive);
	if (!TestEqual(TEXT("set-up: two active"), Active.Num(), 2) || !TestEqual(TEXT("set-up: 22 inactive"), Inactive.Num(), 22))
	{
		return false;
	}
	const ACataclysmHeadstoneCharacter* Lit = Stones[Active[0]];
	const ACataclysmHeadstoneCharacter* Dark = Stones[Inactive[0]];

	TestTrue(TEXT("**an inactive headstone draws no health bar**"), UCataclysmCombatOverlay::DrawsNoHealthBar(Dark));
	TestEqual(TEXT("**and has no word under it**"), UCataclysmCombatOverlay::HeadstoneTextFor(Dark), FString());
	TestFalse(TEXT("**and a click passes through it**"),
			  ACataclysmPlayerController::IsClickableEnemy(Dark, Player.Character));
	TestFalse(TEXT("**an active headstone draws its health bar**"), UCataclysmCombatOverlay::DrawsNoHealthBar(Lit));
	TestEqual(TEXT("**with \"Headstone\" under it**"), UCataclysmCombatOverlay::HeadstoneTextFor(Lit),
			  FString(TEXT("Headstone")));
	TestTrue(TEXT("**the word is on its status line**"), UCataclysmCombatOverlay::StatusLineFor(Lit).Contains(TEXT("Headstone")));
	TestTrue(TEXT("**and a click takes it**"), ACataclysmPlayerController::IsClickableEnemy(Lit, Player.Character));
	TestTrue(TEXT("**an active headstone is one of the fight's creatures, so the creature panel stands down for it**"),
			 UCataclysmBossBar::RaisedByTheFight(Lit));
	TestFalse(TEXT("**an inactive one is not**"), UCataclysmBossBar::RaisedByTheFight(Dark));
	TestEqual(TEXT("CONTROL: an ordinary creature has no headstone word"), UCataclysmCombatOverlay::HeadstoneTextFor(Boss),
			  FString());
	TestFalse(TEXT("CONTROL: and draws its bar"), UCataclysmCombatOverlay::DrawsNoHealthBar(Boss));

	// THE BOSS BAR: "2 active headstones" after the name, "1 active headstone" for one, nothing for none.
	const FString Two = UCataclysmBossBar::StandingCountText(0, 0, 0, Mode->HeadstonesActive());
	TestEqual(TEXT("**the boss bar counts the two active**"), Two, FString(TEXT("2 active headstones")));
	TestEqual(TEXT("**one is said in the singular**"), UCataclysmBossBar::StandingCountText(0, 0, 0, 1),
			  FString(TEXT("1 active headstone")));
	TestEqual(TEXT("and none says nothing, as the Psyker's counts do"), UCataclysmBossBar::StandingCountText(0, 0, 0, 0),
			  FString());
	TestEqual(TEXT("CONTROL: the Psyker's counts are as they were"), UCataclysmBossBar::StandingCountText(3, 1, 0),
			  FString(TEXT("3 anchors, 1 conduit")));
	AddInfo(FString::Printf(TEXT("HEADSTONES SEEN: active %d says \"%s\", inactive %d says \"%s\"; boss bar \"%s\""),
							Active[0], *UCataclysmCombatOverlay::HeadstoneTextFor(Lit), Inactive[0],
							*UCataclysmCombatOverlay::HeadstoneTextFor(Dark), *Two));
	return true;
}

/**
 * AS THE BOSS'S HEALTH FALLS, THE SCHEDULED HEADSTONES BECOME ACTIVE, each at 4% of its maximum health, the inner four
 * only at 70% and 35%; a broken one is never active again, and by 1% all 16 have been made. Prints "HEADSTONES DRAWN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorHeadstonesDrawnTest,
	"Cataclysm.BossFloor.AsTheDeathBossFallsItsHeadstonesBecomeActiveOnScheduleAndABrokenOneNeverAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorHeadstonesDrawnTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHeadstoneArenaTest;
	using Rule = FCataclysmGraveyardHeadstones;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds its boss"), Boss))
	{
		return false;
	}
	const TArray<ACataclysmHeadstoneCharacter*> Stones = Mode->HeadstonesNow();
	if (!TestEqual(TEXT("set-up: 24 headstones"), Stones.Num(), 24))
	{
		return false;
	}

	int32 Broken = INDEX_NONE;
	FString Seen;
	TArray<int32> WasActive;
	for (const float Share : {1.0f, 0.9f, 0.8f, 0.7f, 0.6f, 0.5f, 0.4f, 0.35f, 0.28f, 0.21f, 0.14f, 0.07f, 0.01f})
	{
		HoldTheBossAt(Boss, Share);
		LetAWaitingPhaseChangeBegin(World, Boss);
		Beat(Mode);
		const int32 Due = Rule::ActivationsDueAt(Share);
		TestEqual(FString::Printf(TEXT("**at %.0f%% the fight has made %d activations**"), Share * 100.0f, Due),
				  Mode->HeadstoneActivationsMade(), Due);
		const TArray<int32> Active = InState(Mode, ECataclysmHeadstoneState::Active);
		int32 Inner = 0;
		for (const int32 Index : Active)
		{
			Inner += Rule::IsInsideTheHarvest(Index) ? 1 : 0;
			WasActive.AddUnique(Index);
			TestEqual(FString::Printf(TEXT("active headstone %d holds 4%% of the boss's maximum"), Index),
					  HealthOf(Stones[Index], Vital::GetMaxHealthAttribute()), BossMax * 0.10f, 0.5f);
		}
		TestEqual(FString::Printf(TEXT("**at %.0f%%, %d of the active stand inside the Harvest**"), Share * 100.0f,
								  Share > 0.7f ? 0 : (Share > 0.35f ? 1 : 2)),
				  Inner, Share > 0.7f ? 0 : (Share > 0.35f ? 1 : 2));
		Seen += FString::Printf(TEXT("%s%.0f%%: %d made, active %s"), Seen.IsEmpty() ? TEXT("") : TEXT("; "),
								Share * 100.0f, Mode->HeadstoneActivationsMade(), *Joined(Active));

		// AT 60%, THE PLAYER BREAKS ONE OUTSIDE THE HARVEST.
		if (FMath::IsNearlyEqual(Share, 0.6f))
		{
			for (const int32 Index : Active)
			{
				if (!Rule::IsInsideTheHarvest(Index))
				{
					Broken = Index;
					break;
				}
			}
			if (!TestTrue(TEXT("set-up: an active headstone outside the Harvest to break"), Broken != INDEX_NONE))
			{
				return false;
			}
			Break(Player.Character, Stones[Broken]);
			TestTrue(TEXT("set-up: the blow broke it"), UCataclysmSkillEffects::IsDead(Stones[Broken]));
			Beat(Mode);
			TestTrue(TEXT("**the next beat calls it broken**"),
					 Mode->HeadstoneStatesNow()[Broken] == ECataclysmHeadstoneState::Broken);
			TestFalse(TEXT("**and takes it off the floor**"), IsValid(Stones[Broken]));
			Seen += FString::Printf(TEXT(" (broke %d)"), Broken);
		}
	}
	TestEqual(TEXT("**all 16 made by 1%**"), Mode->HeadstoneActivationsMade(), 16);
	TestEqual(TEXT("**16 different headstones were made active**"), WasActive.Num(), 16);
	TestTrue(TEXT("**the broken one stayed broken**"),
			 Broken != INDEX_NONE && Mode->HeadstoneStatesNow()[Broken] == ECataclysmHeadstoneState::Broken);
	TestEqual(TEXT("**15 active and 1 broken: no headstone was made active twice**"),
			  InState(Mode, ECataclysmHeadstoneState::Active).Num(), 15);
	TestEqual(TEXT("**and 8 never became active**"), InState(Mode, ECataclysmHeadstoneState::Inactive).Num(), 8);
	AddInfo(FString::Printf(TEXT("HEADSTONES DRAWN: %s"), *Seen));
	return true;
}

/**
 * A SAVE OF THE FIGHT KEEPS EACH HEADSTONE AS IT STOOD: a load puts a broken one back as broken, an active one at the
 * health it had left, an inactive one inactive, and draws the rest of the fight as the fight would have. Saved at half
 * the boss's health and played on to 1%; then, as a load does, the arena is built again -- entering its dungeon again
 * places 24 fresh headstones and a fresh boss -- and the save is restored onto it. Prints "HEADSTONES SAVED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorHeadstonesSavedTest,
	"Cataclysm.BossFloor.ASaveKeepsEachHeadstonesStateAndHealthAndALoadDrawsTheSameNextHeadstones",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorHeadstonesSavedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHeadstoneArenaTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	const int32 DungeonId = EnterArenaDungeon(*this, Scene, ECataclysmType::Death);
	if (DungeonId == INDEX_NONE)
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds its boss"), Boss))
	{
		return false;
	}
	const TArray<ACataclysmHeadstoneCharacter*> Stones = Mode->HeadstonesNow();

	// HALF ITS HEALTH: 8 MADE. ONE BROKEN, ONE WOUNDED TO 1,000.
	HoldTheBossAt(Boss, 0.5f);
	Beat(Mode);
	TArray<int32> Active = InState(Mode, ECataclysmHeadstoneState::Active);
	if (!TestEqual(TEXT("set-up: 8 made at half"), Mode->HeadstoneActivationsMade(), 8) || !TestTrue(TEXT("set-up"), Active.Num() >= 2))
	{
		return false;
	}
	const int32 Broken = Active[0];
	const int32 Wounded = Active[1];
	Break(Player.Character, Stones[Broken]);
	Beat(Mode);
	Stones[Wounded]->GetAbilitySystemComponent()->SetNumericAttributeBase(Vital::GetHealthAttribute(), 1000.0f);
	const TArray<ECataclysmHeadstoneState> SavedStates = Mode->HeadstoneStatesNow();
	const FCataclysmSavedFloorRuleState Saved = Mode->FloorRuleStateNow();
	TestEqual(TEXT("**the save holds all 24**"), Saved.HeadstoneStates.Num(), 24);
	TestEqual(TEXT("**and the 8 activations made**"), Saved.HeadstoneActivations, 8);

	// PLAYED ON TO 1%: THE NEXT EIGHT. Its roar waits for its rise to end, and the headstones with it.
	HoldTheBossAt(Boss, 0.01f);
	LetAWaitingPhaseChangeBegin(World, Boss);
	Beat(Mode);
	TArray<int32> First = InState(Mode, ECataclysmHeadstoneState::Active);

	// THE LOAD: THE ARENA BUILT AGAIN, 24 FRESH HEADSTONES ALL INACTIVE, AND THE SAVE RESTORED ONTO THEM.
	if (!TestTrue(TEXT("set-up: the arena was entered again"), Mode->EnterEmpireDungeon(DungeonId)))
	{
		return false;
	}
	const TArray<ACataclysmHeadstoneCharacter*> Fresh = Mode->HeadstonesNow();
	ACataclysmEnemyCharacter* FreshBoss = BossFloorGatekeeper(Mode);
	if (!TestEqual(TEXT("set-up: 24 fresh headstones"), Fresh.Num(), 24) || !TestNotNull(TEXT("set-up: a fresh boss"), FreshBoss)
		|| !TestTrue(TEXT("set-up: the broken one stands again on the rebuilt floor"), IsValid(Fresh[Broken]))
		|| !TestEqual(TEXT("set-up: none active before the restore"), Mode->HeadstonesActive(), 0))
	{
		return false;
	}
	Mode->RestoreFloorRuleState(Saved);
	TestTrue(TEXT("**a load puts every headstone back in its saved state**"), Mode->HeadstoneStatesNow() == SavedStates);
	TestEqual(TEXT("**and the 8 activations**"), Mode->HeadstoneActivationsMade(), 8);
	TestFalse(TEXT("**the broken one is taken off the floor again**"), IsValid(Fresh[Broken]));
	TestTrue(TEXT("**and is broken**"), Mode->HeadstoneStatesNow()[Broken] == ECataclysmHeadstoneState::Broken);
	TestTrue(TEXT("**the wounded one is active**"), Fresh[Wounded]->IsActive() && !Fresh[Wounded]->TakesNoDamage());
	TestEqual(TEXT("**with the 1,000 it had left**"), HealthOf(Fresh[Wounded], Vital::GetHealthAttribute()), 1000.0f, 0.5f);
	TestEqual(TEXT("**at its 10,000 maximum**"), HealthOf(Fresh[Wounded], Vital::GetMaxHealthAttribute()), 10000.0f, 0.5f);
	int32 InactiveAgain = 0;
	for (const int32 Index : InState(Mode, ECataclysmHeadstoneState::Inactive))
	{
		InactiveAgain += IsValid(Fresh[Index]) && !Fresh[Index]->IsActive() && Fresh[Index]->TakesNoDamage() ? 1 : 0;
	}
	TestEqual(TEXT("**every headstone saved inactive is inactive and cannot be hurt**"), InactiveAgain,
			  InState(Mode, ECataclysmHeadstoneState::Inactive).Num());
	// THE RE-ENTRY RE-ARMED THE BOSS'S WAIT, WHICH HOLDS THE HEADSTONES; THE PLAYER ACTS BEFORE THE NEXT DRAW.
	Mode->WakeTheCataclysmBoss(TEXT("the test's set-up after the load"));
	HoldTheBossAt(FreshBoss, 0.01f);
	LetAWaitingPhaseChangeBegin(World, FreshBoss);
	Beat(Mode);
	TArray<int32> Again = InState(Mode, ECataclysmHeadstoneState::Active);
	TestEqual(TEXT("**after the load the fight draws the same headstones**"), Again, First);
	AddInfo(FString::Printf(TEXT("HEADSTONES SAVED: broke %d, wounded %d; active at 1%% %s; after the load %s"), Broken,
							Wounded, *Joined(First), *Joined(Again)));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// THE RISEN IN THE WORLD. Slice 2b of the Death boss, `docs/Proposal_Death_Cataclysm_Boss.md`, the Risen's row. The
// clocks with no world are `CataclysmGraveyardHeadstonesTests.cpp`'s. Every beat here is a quarter of a second
// (`SecondsBetweenWaveChecks`); the test world does not tick, so no Risen walks or swings unless a test makes it.
// ---------------------------------------------------------------------------------------------------------------------

#include "Character/CataclysmGraveRisenCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace CataclysmGraveRisenTest
{
	using namespace CataclysmHeadstoneArenaTest;

	/** Whether this creature is on the floor's list, which the stairs and the clear count. */
	bool IsAFloorEnemy(const ACataclysmDungeonGameMode* Mode, const AActor* Creature)
	{
		return Mode->FloorEnemies.ContainsByPredicate([Creature](const TObjectPtr<ACataclysmEnemyCharacter>& Enemy)
		{
			return Enemy.Get() == Creature;
		});
	}

	/** `Count` beats of the game mode. */
	void Beats(ACataclysmDungeonGameMode* Mode, int32 Count)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Beat(Mode);
		}
	}

	/** Kills a creature the way a player does: one blow far larger than its health, which it cannot evade. */
	void Kill(ACataclysmPlayerCharacter* Player, ACataclysmEnemyCharacter* Creature)
	{
		Creature->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		UCataclysmSkillEffects::ApplyHit(Player, Creature, 1000000.0f);
	}

	float AttackDamageOf(const ACataclysmEnemyCharacter* Creature)
	{
		return HealthOf(Creature, UCataclysmCombatAttributeSet::GetAttackDamageAttribute());
	}

	/** Beats from a headstone becoming active to its grave's first glow: 4 s of quarter-second beats. */
	constexpr int32 BeatsToTheGlow = 16;

	/**
	 * What the Herald rung multiplies a Risen's health and hit by, WRITTEN OUT FROM `game/Data/EnemyRarities.csv` and not
	 * read from it, so a test fails if the rung or the table moves: Herald's HealthPerScore over Common's, 3.165813 / 0.5,
	 * and its DamagePerScore over Common's, 1.7836 / 0.65. The owner, 2026-12-11: "herald level enemies".
	 *
	 * AND HALVED, because a test world is tier 1: the Herald and Legendary cut of 2026-12-16 halves a tier-1 Herald's
	 * health and damage, and the coordinator ruled that day that the Risen take it, as Heralds under their bars. Also
	 * written out, so a cut that stopped reaching the Risen fails here.
	 */
	constexpr float TierOneHeraldCut = 0.5f;
	constexpr float HeraldHealthScale = 3.165813f / 0.5f * TierOneHeraldCut;
	constexpr float HeraldHitScale = 1.7836f / 0.65f * TierOneHeraldCut;
	/** Beats a grave glows before its Risen climbs out: 1 s. Slice 3c. */
	constexpr int32 BeatsOfTheGlow = 4;
	/** Beats from a headstone becoming active to its first Risen, climbing out: 4 s and the 1 s glow. */
	constexpr int32 BeatsToTheFirst = BeatsToTheGlow + BeatsOfTheGlow;
	/** Beats between its Risen after: 8 s. */
	constexpr int32 BeatsBetween = 32;

	/**
	 * Every standing Risen's climb ended, as 1.5 s of its own frames would end it: the beats a test steps do not tick the
	 * creatures, so without this a Risen raised by a beat stays climbing and does nothing hostile. Slice 3c.
	 */
	void ClimbOut(ACataclysmDungeonGameMode* Mode)
	{
		for (ACataclysmGraveRisenCharacter* One : Mode->GraveRisenStanding())
		{
			One->EndTheClimb();
		}
	}
}

/**
 * THE DEATH ARENA'S ACTIVE HEADSTONES RAISE THE RISEN: the two made active on the first beat each raise one from its
 * grave 4 s later, none before; then a headstone is broken, its Risen stays, and 8 s after the first only the unbroken
 * one raises another. THE CONTROL: War's arena raises none. Prints "RISEN RAISED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorRisenRaisedTest,
	"Cataclysm.BossFloor.TheDeathArenasActiveHeadstonesRaiseRisenAtFourSecondsThenEveryEightAndABrokenOneRaisesNoMore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorRisenRaisedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveRisenTest;
	using Risen = FCataclysmGraveRisen;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});

	FString Seen;
	for (const ECataclysmType Arena : {ECataclysmType::Death, ECataclysmType::War})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a test world was created"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FBossFloorPlayer Player(World);
		const FBossFloorScene Scene = MakeBossFloorScene(World);
		if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
			|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, Arena))
		{
			return false;
		}
		ACataclysmDungeonGameMode* Mode = Scene.Mode;
		ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
		if (!TestNotNull(TEXT("set-up: the arena holds its boss"), Boss))
		{
			return false;
		}
		HoldTheBossAt(Boss, 1.0f);
		if (Arena == ECataclysmType::War)
		{
			Beats(Mode, 1 + BeatsToTheFirst + BeatsBetween);
			TestEqual(TEXT("**CONTROL: War's round room raises no Risen in 13 s**"), Mode->GraveRisenStanding().Num(), 0);
			Seen += FString::Printf(TEXT("; War's arena: %d Risen"), Mode->GraveRisenStanding().Num());
			continue;
		}

		// THE FIRST BEAT MAKES TWO ACTIVE; 19 MORE, 4.75 S, RAISE NONE; THE 20TH, 5 S, RAISES ONE FROM EACH: 4 S TO EACH
		// GRAVE'S GLOW AND 1 S OF GLOW (slice 3c).
		Beat(Mode);
		const TArray<int32> Active = InState(Mode, ECataclysmHeadstoneState::Active);
		if (!TestEqual(TEXT("set-up: two active"), Active.Num(), 2))
		{
			return false;
		}
		Beats(Mode, BeatsToTheFirst - 1);
		TestEqual(TEXT("**none is raised in the first 4.75 s**"), Mode->GraveRisenStanding().Num(), 0);
		Beat(Mode);
		const TArray<ACataclysmGraveRisenCharacter*> First = Mode->GraveRisenStanding();
		if (!TestEqual(TEXT("**at 5 s each active headstone has raised one**"), First.Num(), 2))
		{
			return false;
		}

		// EACH AT AN ACTIVE HEADSTONE'S GRAVE, ON THE BOSS'S SIDE, RAISED BY A RULE AND NOT ONE OF THE FLOOR'S CREATURES.
		const FVector Bier = Mode->CurrentFloor->WorldOfCell(Mode->CurrentFloor->GetPlan().Exit);
		int32 AtGraves = 0;
		for (const ACataclysmGraveRisenCharacter* One : First)
		{
			const FVector At = One->GetActorLocation() - Bier;
			for (const int32 Index : Active)
			{
				AtGraves += FVector2D(At.X, At.Y).Equals(Risen::GravePlace(Index), 60.0) ? 1 : 0;
			}
			TestTrue(TEXT("**a Risen is the player's enemy**"), UCataclysmTargeting::IsHostileTo(One, Player.Character));
			TestTrue(TEXT("**raised by a rule**"), One->bRaisedByARule);
			TestFalse(TEXT("**and not one of the floor's creatures, which the stairs count**"), IsAFloorEnemy(Mode, One));
		}
		TestEqual(TEXT("**each stands at an active headstone's grave, 2.5 m towards the bier**"), AtGraves, 2);

		// BREAK ONE: ITS RISEN STAYS, AND IT RAISES NO MORE.
		const int32 Broken = Active[0];
		Break(Player.Character, Mode->HeadstonesNow()[Broken]);
		Beat(Mode);
		TestTrue(TEXT("set-up: the headstone is broken"), Mode->HeadstoneStatesNow()[Broken] == ECataclysmHeadstoneState::Broken);
		TestEqual(TEXT("**breaking a headstone leaves the Risen it raised standing**"), Mode->GraveRisenStanding().Num(), 2);
		TestEqual(TEXT("**and stops its clock**"), Mode->HeadstoneRaiseSecondsNow()[Broken], Risen::NotCounting);

		// 13 S: ONE BEAT SHORT, STILL TWO; ON IT, THE UNBROKEN ONE RAISES ITS SECOND AND THE BROKEN ONE NONE.
		Beats(Mode, BeatsBetween - 2);
		TestEqual(TEXT("**none more before 13 s**"), Mode->GraveRisenStanding().Num(), 2);
		Beat(Mode);
		TestEqual(TEXT("**at 13 s only the unbroken headstone raises its second: three stand**"),
				  Mode->GraveRisenStanding().Num(), 3);
		Seen += FString::Printf(TEXT("Death arena: active %s, 0 by 4.75 s, %d at 5 s (%d at graves), broke %d, %d at 13 s"),
								*Joined(Active), First.Num(), AtGraves, Broken, Mode->GraveRisenStanding().Num());
	}
	AddInfo(FString::Printf(TEXT("RISEN RAISED: %s"), *Seen));
	return true;
}

/**
 * AT MOST 12 RISEN STAND. At 35% of the boss's health 12 headstones are active; 4 s later each raises one, 12 in all; for
 * 10 s more, while all 12 stand, none raises another though their clocks came due; one is killed and the next beat
 * raises one, so 12 stand again. Prints "RISEN CAP".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorRisenCapTest,
	"Cataclysm.BossFloor.TwelveRisenStandAtMostAndAHeadstoneDueWhileTwelveStandRaisesWhenOneDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorRisenCapTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveRisenTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds its boss"), Boss))
	{
		return false;
	}
	HoldTheBossAt(Boss, 0.35f);
	Beat(Mode);
	const int32 Active = Mode->HeadstonesActive();
	if (!TestEqual(TEXT("set-up: 12 headstones active at 35%"), Active, FCataclysmGraveRisen::MostStanding))
	{
		return false;
	}
	Beats(Mode, BeatsToTheFirst);
	const int32 AtFour = Mode->GraveRisenStanding().Num();
	TestEqual(TEXT("**at 5 s the 12 active headstones have raised 12**"), AtFour, 12);
	Beats(Mode, 40);
	const int32 AtFourteen = Mode->GraveRisenStanding().Num();
	TestEqual(TEXT("**10 s later, past every clock's 8 s, still 12: none is raised while 12 stand**"), AtFourteen, 12);
	int32 GlowingWhileTwelve = 0;
	for (const float Glow : Mode->GraveGlowSecondsNow())
	{
		GlowingWhileTwelve += Glow >= 0.0f ? 1 : 0;
	}
	TestEqual(TEXT("**and no grave glows while 12 stand**"), GlowingWhileTwelve, 0);

	ACataclysmGraveRisenCharacter* Victim = Mode->GraveRisenStanding()[0];
	Kill(Player.Character, Victim);
	TestTrue(TEXT("set-up: one is killed"), UCataclysmSkillEffects::IsDead(Victim));
	TestEqual(TEXT("set-up: 11 stand"), Mode->GraveRisenStanding().Num(), 11);
	// THE NEXT BEAT, A CLOCK THAT WAITED MAKES ITS GRAVE GLOW, WHICH COUNTS AS ONE STANDING; A SECOND LATER IT CLIMBS OUT.
	Beat(Mode);
	int32 GlowingAfter = 0;
	for (const float Glow : Mode->GraveGlowSecondsNow())
	{
		GlowingAfter += Glow >= 0.0f ? 1 : 0;
	}
	TestEqual(TEXT("**the next beat one grave glows, a clock that waited**"), GlowingAfter, 1);
	TestEqual(TEXT("**and its Risen is still to come: 11 stand**"), Mode->GraveRisenStanding().Num(), 11);
	Beats(Mode, BeatsOfTheGlow);
	const TArray<ACataclysmGraveRisenCharacter*> After = Mode->GraveRisenStanding();
	TestEqual(TEXT("**1 s later it climbs out: 12 stand again**"), After.Num(), 12);
	TestFalse(TEXT("**and the dead one is not counted**"), After.Contains(Victim));
	AddInfo(FString::Printf(TEXT("RISEN CAP: %d active; %d at 5 s, %d at 15 s; one killed, %d glowing on the next beat, %d "
								 "a second later"),
							Active, AtFour, AtFourteen, GlowingAfter, After.Num()));
	return true;
}

/**
 * A RISEN IS WORTH THE PROPOSAL'S SHARES OF THE BOSS AT THE HERALD RUNG (the owner, 2026-12-11): 0.5% of its maximum
 * health and a hit of 20% of the boss's attack damage (40% until the owner's "Halve the Risen's hit" of 2026-12-12),
 * each multiplied by the Herald rung, so 3.17% and about 55%; it is rung
 * 3 and 1.728 times the size; every 1.5 s, walking at 4 m a second; no abilities, and its death pays nothing. Its blow waits for its swing,
 * 0.5 s, and then lands on the player. Under its health bar it says "Risen", the creature panel stands down for it, and
 * the boss bar counts it. Prints "RISEN FIGURES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorRisenFiguresTest,
	"Cataclysm.BossFloor.ARisenHasTheBosssSharesStrikesOnItsSwingPaysNothingAndTheBossBarCountsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorRisenFiguresTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveRisenTest;
	using Risen = FCataclysmGraveRisen;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds its boss"), Boss))
	{
		return false;
	}
	HoldTheBossAt(Boss, 1.0f);
	const float BossHit = AttackDamageOf(Boss);
	Beats(Mode, 1 + BeatsToTheFirst);
	ClimbOut(Mode);
	const TArray<ACataclysmGraveRisenCharacter*> Standing = Mode->GraveRisenStanding();
	if (!TestEqual(TEXT("set-up: two Risen"), Standing.Num(), 2) || !TestTrue(TEXT("set-up: the boss has a hit"), BossHit > 0.0f))
	{
		return false;
	}
	ACataclysmGraveRisenCharacter* One = Standing[0];

	// ITS FIGURES.
	const float Max = HealthOf(One, Vital::GetMaxHealthAttribute());
	const float Hit = AttackDamageOf(One);
	TestEqual(TEXT("**a Risen stands at the Herald rung, 3**"), One->RarityStep, 3);
	TestEqual(TEXT("**and is 1.728 times the size**"), One->GetActorScale3D().X, 1.728, 0.001);
	TestEqual(TEXT("**a Risen holds 0.5% of the boss's maximum health times Herald's 6.33, halved at tier 1**"), Max,
			  BossMax * 0.005f * HeraldHealthScale, 0.5f);
	TestEqual(TEXT("**at full health**"), HealthOf(One, Vital::GetHealthAttribute()), Max, 0.5f);
	TestEqual(TEXT("**its hit is 20% of the boss's attack damage times Herald's 2.74, halved at tier 1**"), Hit,
			  BossHit * 0.20f * HeraldHitScale, 0.05f);
	AddInfo(FString::Printf(TEXT("HERALD RISEN: rung %d, scale %.3f, health %.1f of the boss's %.0f (%.2f%%), hit %.2f "
								 "of the boss's %.2f (%.1f%%)"),
							One->RarityStep, One->GetActorScale3D().X, Max, BossMax, 100.0f * Max / BossMax, Hit, BossHit,
							100.0f * Hit / BossHit));
	TestEqual(TEXT("**it strikes every 1.5 s**"), One->DesignedSecondsBetweenAttacks(), 1.5f);
	TestEqual(TEXT("**it walks at 4 m a second**"),
			  GetDefault<ACataclysmGraveRisenCharacter>()->GetCharacterMovement()->MaxWalkSpeed, 400.0f);
	TestEqual(TEXT("**it has no abilities**"), One->EnemyAbilities().Num(), 0);
	TestEqual(TEXT("**it is Herald**"), One->RarityStep, FCataclysmGraveRisen::Rung);
	TestFalse(TEXT("**its death pays nothing: no drop roll and no experience**"), One->PaysForItsDeath());
	TestEqual(TEXT("and the swing figures are the class's"), Risen::SecondsBetweenStrikes, 1.5f);

	// ITS BLOW WAITS FOR ITS SWING AND THEN LANDS ON THE PLAYER.
	ACataclysmPlayerCharacter* Target = Player.Character;
	UAbilitySystemComponent* Theirs = Target->GetAbilitySystemComponent();
	Theirs->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
	One->SetActorLocation(Target->GetActorLocation() + FVector(120.0, 0.0, 0.0));
	const auto Pool = [Theirs]()
	{
		return Theirs->GetNumericAttribute(Vital::GetHealthAttribute())
			+ Theirs->GetNumericAttribute(Vital::GetEnergyShieldAttribute());
	};
	const float Before = Pool();
	One->AttackTarget(Target);
	TestTrue(TEXT("**its swing starts and its blow waits**"), One->HasPendingBasicAttack());
	const float Wait = One->PendingBasicAttackLandsAtSeconds - static_cast<float>(World->GetTimeSeconds());
	TestEqual(TEXT("**for half a second, half of Attack4**"), Wait, 0.5f, 0.01f);
	TestEqual(TEXT("**nothing lands before it**"), Pool(), Before, 0.01f);
	World->TimeSeconds += 0.51; // Past the half second, so a float's rounding cannot leave it just short.
	TestTrue(TEXT("**then it lands**"), One->LandPendingBasicAttack());
	const float After = Pool();
	TestTrue(FString::Printf(TEXT("**and the player lost health or shield: %.1f to %.1f**"), Before, After), After < Before);

	// WHAT THE PLAYER SEES.
	TestEqual(TEXT("**\"Risen\" under its health bar**"), UCataclysmCombatOverlay::RisenTextFor(One), FString(TEXT("Risen")));
	TestTrue(TEXT("**on its status line**"), UCataclysmCombatOverlay::StatusLineFor(One).Contains(TEXT("Risen")));
	TestTrue(TEXT("**it is one of the fight's creatures, so the creature panel stands down for it**"),
			 UCataclysmBossBar::RaisedByTheFight(One));
	TestFalse(TEXT("CONTROL: the boss itself is not one the fight raised"), UCataclysmBossBar::RaisedByTheFight(Boss));
	const FString Count = UCataclysmBossBar::StandingCountText(0, 0, 0, Mode->HeadstonesActive(),
															   Mode->GraveRisenStanding().Num());
	TestEqual(TEXT("**the boss bar counts the active headstones and the Risen**"), Count,
			  FString(TEXT("2 active headstones, 2 Risen")));
	TestEqual(TEXT("**one Risen is \"1 Risen\"**"), UCataclysmBossBar::StandingCountText(0, 0, 0, 0, 1),
			  FString(TEXT("1 Risen")));
	TestEqual(TEXT("CONTROL: the headstones' count alone is as it was"), UCataclysmBossBar::StandingCountText(0, 0, 0, 2),
			  FString(TEXT("2 active headstones")));
	AddInfo(FString::Printf(TEXT("RISEN FIGURES: health %.1f of the boss's %.0f; hit %.2f of the boss's %.2f; waited %.2f s; "
								 "the player %.1f to %.1f; bar \"%s\""),
							Max, BossMax, Hit, BossHit, Wait, Before, After, *Count));
	return true;
}

/**
 * THE YARD'S FOG REGENERATES THE RISEN, 3% OF THEIR MAXIMUM A SECOND, AS IT DOES EVERY CREATURE THAT CAN MOVE, AND NOT
 * AN ACTIVE HEADSTONE, which cannot. Both held at half of ten thousand for one second. Prints "RISEN FOG".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorRisenFogTest,
	"Cataclysm.BossFloor.TheDeathArenasFogRegeneratesTheRisenAndNotAnActiveHeadstone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorRisenFogTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveRisenTest;
	using Effects = UCataclysmDungeonModifierEffects;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	constexpr float Held = 10000.0f;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds its boss"), Boss))
	{
		return false;
	}
	HoldTheBossAt(Boss, 1.0f);
	Beats(Mode, 1 + BeatsToTheFirst);
	ClimbOut(Mode);
	const TArray<ACataclysmGraveRisenCharacter*> Standing = Mode->GraveRisenStanding();
	const TArray<int32> Active = InState(Mode, ECataclysmHeadstoneState::Active);
	if (!TestEqual(TEXT("set-up: two Risen"), Standing.Num(), 2) || !TestEqual(TEXT("set-up: two active"), Active.Num(), 2))
	{
		return false;
	}
	ACataclysmGraveRisenCharacter* One = Standing[0];
	ACataclysmHeadstoneCharacter* Stone = Mode->HeadstonesNow()[Active[0]];
	TestTrue(TEXT("set-up: the fog walk passes over the headstone, which cannot move"),
			 ACataclysmDungeonGameMode::CreatureCannotMove(Stone));
	TestFalse(TEXT("set-up: and not over the Risen"), ACataclysmDungeonGameMode::CreatureCannotMove(One));
	for (ACataclysmEnemyCharacter* Creature : {static_cast<ACataclysmEnemyCharacter*>(One),
											   static_cast<ACataclysmEnemyCharacter*>(Stone)})
	{
		UAbilitySystemComponent* System = Creature->GetAbilitySystemComponent();
		System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), Held);
		System->SetNumericAttributeBase(Vital::GetHealthAttribute(), Held / 2.0f);
	}
	Beats(Mode, FMath::CeilToInt(1.0f / ACataclysmDungeonGameMode::SecondsBetweenWaveChecks));
	const float RisenAfter = HealthOf(One, Vital::GetHealthAttribute());
	const float StoneAfter = HealthOf(Stone, Vital::GetHealthAttribute());
	TestEqual(FString::Printf(TEXT("**a Risen regained 3%% in a second: %.1f**"), RisenAfter), RisenAfter,
			  Held / 2.0f + Held * Effects::NecroticGroundCreatureRegenPercentPerSecond / 100.0f, 0.5f);
	TestEqual(FString::Printf(TEXT("**an active headstone regained nothing: %.1f**"), StoneAfter), StoneAfter, Held / 2.0f, 0.5f);
	AddInfo(FString::Printf(TEXT("RISEN FOG: in a second a Risen %.1f to %.1f, an active headstone %.1f to %.1f"), Held / 2.0f,
							RisenAfter, Held / 2.0f, StoneAfter));
	return true;
}

/**
 * A SAVE KEEPS THE RISEN AND EACH HEADSTONE'S CLOCK. Two raised, one wounded to 100, and 2 s more; the floor saved as a
 * save gathers it and its rule state; the arena built again, which leaves none standing; then put back as a load puts
 * it back (`FCataclysmSaveApply::DungeonFloorInto`, each creature's roles, the rule state). Both come back as Risen,
 * not as the training dummy an empty row names; the wounded one with its 100; each with 20% of the boss's hit; and the
 * clocks as saved, so the next two climb out when they would have. The load re-arms the boss's wait, and for 1 s both
 * loaded Risen wait with it, brains idle and clocks unmoved, until the player's first action releases them. Prints
 * "RISEN HELD" and "RISEN SAVED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorRisenSavedTest,
	"Cataclysm.BossFloor.ASaveKeepsTheRisenTheirHealthAndEachHeadstonesClockAndALoadPutsThemBackAsRisen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorRisenSavedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveRisenTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	const int32 DungeonId = EnterArenaDungeon(*this, Scene, ECataclysmType::Death);
	if (DungeonId == INDEX_NONE)
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds its boss"), Boss))
	{
		return false;
	}
	HoldTheBossAt(Boss, 1.0f);
	Beats(Mode, 1 + BeatsToTheFirst);
	TArray<ACataclysmGraveRisenCharacter*> Standing = Mode->GraveRisenStanding();
	if (!TestEqual(TEXT("set-up: two Risen"), Standing.Num(), 2))
	{
		return false;
	}
	Beats(Mode, 8);
	// WOUNDED LAST, IMMEDIATELY BEFORE THE SAVE: the yard's fog regenerates a Risen 3% a second, so a wound taken before
	// the 2 s above would be 30 more by now.
	Standing[0]->GetAbilitySystemComponent()->SetNumericAttributeBase(Vital::GetHealthAttribute(), 100.0f);

	// SAVED AS A SAVE GATHERS IT, BOTH STILL CLIMBING: the beats stepped no creature's frames (slice 3c, G7).
	int32 ClimbingAtTheSave = 0;
	double DeepestBelow = 0.0;
	for (const ACataclysmGraveRisenCharacter* One : Standing)
	{
		ClimbingAtTheSave += One->IsClimbing() ? 1 : 0;
		DeepestBelow = FMath::Max(DeepestBelow, One->LocationToSave().Z - One->GetActorLocation().Z);
	}
	TestEqual(TEXT("set-up: both Risen are climbing at the save"), ClimbingAtTheSave, 2);
	TestEqual(TEXT("**a climbing Risen is 1.8 m below where it will stand**"), DeepestBelow,
			  static_cast<double>(FCataclysmOpenGrave::ClimbDepthCm), 1.0);
	const TArray<float> SavedClocks = Mode->HeadstoneRaiseSecondsNow();
	const FCataclysmSavedFloorRuleState SavedRules = Mode->FloorRuleStateNow();
	const FCataclysmSavedFloor SavedFloor =
		FCataclysmSaveGather::FloorFrom(*World, FName(TEXT("RisenTest")), /*Floor=*/1, FGuid::NewGuid());
	int32 Records = 0;
	int32 RecordedStanding = 0;
	for (const FCataclysmSavedCreature& Record : SavedFloor.Creatures)
	{
		if (Record.RaisedBy == FName(ACataclysmDungeonGameMode::RaisedGraveRisen))
		{
			++Records;
			RecordedStanding += Standing.ContainsByPredicate([&Record](const ACataclysmGraveRisenCharacter* One)
			{
				return Record.Location.Equals(One->LocationToSave(), 1.0);
			}) ? 1 : 0;
			TestTrue(TEXT("**a Risen's record names no row**"), Record.ArchetypeRow.IsNone());
			TestEqual(TEXT("**and the dungeon would put it back as a Risen**"), Mode->ClassToRestore(Record).Get(),
					  ACataclysmGraveRisenCharacter::StaticClass());
		}
	}
	TestEqual(TEXT("**the save holds both Risen, tagged as the headstones' Risen**"), Records, 2);
	TestEqual(TEXT("**each recorded where it will stand, not where it is in its climb**"), RecordedStanding, 2);
	TestTrue(TEXT("**and each headstone's clock**"), SavedRules.HeadstoneRaiseSecondsLeft == SavedClocks);
	TestTrue(TEXT("CONTROL: an empty row is still the training dummy's"),
			 FCataclysmSaveApply::ClassForArchetype(NAME_None) == ACataclysmEnemyCharacter::StaticClass());

	// THE LOAD: THE ARENA BUILT AGAIN, THEN THE FLOOR'S CREATURES, THEIR ROLES AND THE RULE STATE, IN THE LOAD'S ORDER.
	if (!TestTrue(TEXT("set-up: the arena was entered again"), Mode->EnterEmpireDungeon(DungeonId))
		|| !TestEqual(TEXT("set-up: the rebuilt arena has no Risen"), Mode->GraveRisenStanding().Num(), 0))
	{
		return false;
	}
	const FCataclysmFloorRestored Restored = FCataclysmSaveApply::DungeonFloorInto(*Mode, SavedFloor);
	for (const TPair<ACataclysmEnemyCharacter*, int32>& Back : Restored.Spawned)
	{
		if (IsValid(Back.Key) && SavedFloor.Creatures.IsValidIndex(Back.Value))
		{
			Mode->RestoreCreatureRoles(*Back.Key, SavedFloor.Creatures[Back.Value]);
		}
	}
	Mode->RestoreFloorRuleState(SavedRules);
	ACataclysmEnemyCharacter* BossBack = Mode->CataclysmBossNow();
	Standing = Mode->GraveRisenStanding();
	if (!TestEqual(TEXT("**a load puts both Risen back**"), Standing.Num(), 2)
		|| !TestNotNull(TEXT("set-up: and the boss"), BossBack))
	{
		return false;
	}
	TestTrue(TEXT("**each headstone's clock is as saved**"), Mode->HeadstoneRaiseSecondsNow() == SavedClocks);
	int32 Wounded = 0;
	int32 LoadedStanding = 0;
	for (const ACataclysmGraveRisenCharacter* One : Standing)
	{
		// A RISEN SAVED MID-CLIMB LOADS STANDING (G7): not climbing, and no lower than its record.
		LoadedStanding += !One->IsClimbing() && SavedFloor.Creatures.ContainsByPredicate(
			[One](const FCataclysmSavedCreature& Record)
			{
				return FVector::Dist2D(Record.Location, One->GetActorLocation()) < 1.0
					&& One->GetActorLocation().Z >= Record.Location.Z - 1.0;
			}) ? 1 : 0;
		TestTrue(TEXT("**it is a Risen, not the training dummy**"), One->IsA<ACataclysmGraveRisenCharacter>());
		TestFalse(TEXT("**it still pays nothing**"), One->PaysForItsDeath());
		TestFalse(TEXT("**and is not one of the floor's creatures**"), IsAFloorEnemy(Mode, One));
		Wounded += FMath::IsNearlyEqual(HealthOf(One, Vital::GetHealthAttribute()), 100.0f, 0.5f) ? 1 : 0;
	}
	TestEqual(TEXT("**the wounded one keeps its 100**"), Wounded, 1);
	TestEqual(TEXT("**both, saved mid-climb, load standing**"), LoadedStanding, 2);

	// THE LOAD RE-ARMED THE BOSS'S WAIT (the re-entry and `RestoreCreatureRoles` each note the boss), SO FOR 1 S OF BEATS
	// WITH THE PLAYER STILL EACH LOADED RISEN WAITS WITH IT: flagged, its brain idle every beat, and the headstones' clocks
	// as saved. Then the player's first action releases both. The coordinating session, 2026-12-11: nothing on the floor
	// attacks before the player acts.
	const bool bBossWaitsAfterTheLoad = Mode->IsTheCataclysmBossWaiting();
	TestTrue(TEXT("set-up: the load left the boss waiting"), bBossWaitsAfterTheLoad);
	TArray<bool> HeldThroughout;
	HeldThroughout.Init(true, Standing.Num());
	const int32 HoldBeats = FMath::CeilToInt(1.0f / ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
	for (int32 Step = 0; Step < HoldBeats; ++Step)
	{
		Beat(Mode);
		for (int32 Index = 0; Index < Standing.Num(); ++Index)
		{
			ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Standing[Index]->GetController());
			const bool bIdle = Brain && Brain->Think() == ECataclysmBrainAction::Idle;
			HeldThroughout[Index] = HeldThroughout[Index] && bIdle && Standing[Index]->bWaitsForThePlayersFirstAction;
		}
	}
	int32 Held = 0;
	for (const bool bHeld : HeldThroughout)
	{
		Held += bHeld ? 1 : 0;
	}
	const bool bClocksKept = Mode->HeadstoneRaiseSecondsNow() == SavedClocks;
	TestEqual(TEXT("**each loaded Risen waits with the boss: flagged, its brain idle, for 1 s**"), Held, 2);
	TestTrue(TEXT("**and the headstones' clocks did not run**"), bClocksKept);
	Mode->WakeTheCataclysmBoss(TEXT("the test: the player acts"));
	int32 StillWaiting = 0;
	for (const ACataclysmGraveRisenCharacter* One : Standing)
	{
		StillWaiting += One->bWaitsForThePlayersFirstAction ? 1 : 0;
	}
	TestEqual(TEXT("**the player's first action releases both**"), StillWaiting, 0);
	AddInfo(FString::Printf(TEXT("RISEN HELD: boss waits after the load %d; %d of %d held for %d beats; clocks kept %d; %d "
								 "still waiting after the wake"),
							bBossWaitsAfterTheLoad ? 1 : 0, Held, Standing.Num(), HoldBeats, bClocksKept ? 1 : 0,
							StillWaiting));

	// ONE BEAT: EVERY RISEN HAS 20% OF THE BOSS'S HIT; THE NEXT TWO GRAVES GLOW WHEN THE SAVED CLOCKS SAY, AND THEIR RISEN
	// CLIMB OUT A SECOND LATER (slice 3c).
	Beat(Mode);
	const float BossHit = AttackDamageOf(BossBack);
	int32 Hits = 0;
	for (const ACataclysmGraveRisenCharacter* One : Mode->GraveRisenStanding())
	{
		Hits += FMath::IsNearlyEqual(AttackDamageOf(One), BossHit * 0.20f * HeraldHitScale, 0.05f) ? 1 : 0;
	}
	TestEqual(TEXT("**each loaded Risen hits for 20% of the boss's attack damage, times Herald's 2.74, halved at tier 1**"), Hits, 2);
	const int32 Left = FMath::RoundToInt(SavedClocks[InState(Mode, ECataclysmHeadstoneState::Active)[0]]
										 / ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
	Beats(Mode, Left - 2);
	const int32 Before = Mode->GraveRisenStanding().Num();
	Beat(Mode);
	int32 GlowingOnTime = 0;
	for (const float Glow : Mode->GraveGlowSecondsNow())
	{
		GlowingOnTime += Glow >= 0.0f ? 1 : 0;
	}
	Beats(Mode, BeatsOfTheGlow);
	const int32 OnTime = Mode->GraveRisenStanding().Num();
	TestEqual(TEXT("**one beat before the saved clocks come due, still two**"), Before, 2);
	TestEqual(TEXT("**on it the next two graves glow**"), GlowingOnTime, 2);
	TestEqual(TEXT("**and a second later their Risen climb out**"), OnTime, 4);
	AddInfo(FString::Printf(TEXT("RISEN SAVED: %d records, %d at standing height; clocks %s; back %d, %d standing, wounded "
								 "kept %d, hits %d of %.2f; %d then %d glowing, then %d"),
							Records, RecordedStanding,
							*FString::JoinBy(SavedClocks, TEXT(","), [](float Seconds) { return FString::SanitizeFloat(Seconds); }),
							Standing.Num(), LoadedStanding, Wounded, Hits, BossHit * 0.20f * HeraldHitScale, Before, GlowingOnTime, OnTime));
	return true;
}

/**
 * A SAVE KEEPS THE IMPS A GATEKEEPER CALLED, AND THE LOADED GATEKEEPER COUNTS THEM. Issue #3051. The Gatekeeper on the
 * first floor of an Elite dungeon Death sent (Demonic's boss is the Abyssal Warden since 2026-12-23) calls three; the floor is saved as a save gathers it, built again, and the
 * creatures put back as a load puts them back. The three come back on the floor's list, paying nothing. Then the loaded
 * Gatekeeper casts twice: six stand and not nine, because the three that came back count toward its six.
 *
 * NOT A CATACLYSM ARENA: Demonic's, Death's and War's have bosses of their own (`CataclysmBossClassFor`), and the
 * Psyker of Demonic's calls no Imps.
 *
 * WHY. A creature a rule raised is left out of a save unless something knows it again (`RaisedByOf`), so giving called
 * Imps the raised mark alone would have removed them from every save. And until this no loaded Imp was on its caller's
 * list, so the cap started from nought.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorCalledImpsSavedTest,
	"Cataclysm.BossFloor.ASaveKeepsTheGatekeepersCalledImpsAndTheLoadedGatekeeperStillCountsThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorCalledImpsSavedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveRisenTest;
	using Gatekeeper_t = ACataclysmGatekeeperCharacter;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Mode->StartPlay();
	const int32 DungeonId = EnterBossFloorDungeon(*this, Mode, Scene.Run, 3, ECataclysmDungeonType::Basic,
												  ECataclysmDungeonSubType::Elite, /*bWakeTheBoss=*/true,
												  ECataclysmType::Death);
	if (DungeonId == INDEX_NONE)
	{
		return false;
	}
	Gatekeeper_t* Boss = Cast<Gatekeeper_t>(BossFloorGatekeeper(Mode));
	if (!TestNotNull(TEXT("set-up: the floor holds its Gatekeeper"), Boss)
		|| !TestTrue(TEXT("set-up: and a plain one, which calls Imps"), Boss->GetClass() == Gatekeeper_t::StaticClass()))
	{
		return false;
	}
	const auto CalledStanding = [Mode]()
	{
		int32 Standing = 0;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode->FloorEnemies)
		{
			Standing += IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy.Get()) && Enemy->bCalledOntoTheFloor
					&& !Enemy->PaysForItsDeath()
				? 1 : 0;
		}
		return Standing;
	};

	Boss->UseEnemyAbility(Gatekeeper_t::CallTheDamnedAbility, nullptr, Boss->GetActorLocation());
	const int32 CalledBefore = CalledStanding();
	// WHAT ONE CAST BRINGS AND THE MOST ALIVE, a Cataclysm boss's Horde contributions included, though this run has none.
	const int32 ACast = Gatekeeper_t::CallTheDamnedCount + Boss->ContributedCreaturesPerCall;
	const int32 MostAlive = Gatekeeper_t::CallTheDamnedMaxAlive + Boss->ContributedCreaturesPerCall;
	if (!TestEqual(TEXT("set-up: one cast called its number onto the floor"), CalledBefore, ACast)
		|| !TestTrue(TEXT("set-up: and a second reaches the most alive, so a third may add none"),
					 ACast < MostAlive && 2 * ACast >= MostAlive))
	{
		return false;
	}

	const FCataclysmSavedFloor SavedFloor =
		FCataclysmSaveGather::FloorFrom(*World, FName(TEXT("CalledImpsTest")), /*Floor=*/1, FGuid::NewGuid());
	int32 Records = 0;
	for (const FCataclysmSavedCreature& Record : SavedFloor.Creatures)
	{
		Records += Record.RaisedBy == FName(ACataclysmDungeonGameMode::RaisedCalledOntoTheFloor) ? 1 : 0;
	}
	TestEqual(TEXT("**the save holds every one, tagged as called**"), Records, CalledBefore);

	// THE LOAD: THE FLOOR BUILT AGAIN, THEN ITS CREATURES AND THEIR ROLES, IN THE LOAD'S ORDER.
	if (!TestTrue(TEXT("set-up: the dungeon was entered again"), Mode->EnterEmpireDungeon(DungeonId))
		|| !TestEqual(TEXT("set-up: the rebuilt floor has no called Imp"), CalledStanding(), 0))
	{
		return false;
	}
	const FCataclysmFloorRestored Restored = FCataclysmSaveApply::DungeonFloorInto(*Mode, SavedFloor);
	for (const TPair<ACataclysmEnemyCharacter*, int32>& Back : Restored.Spawned)
	{
		if (IsValid(Back.Key) && SavedFloor.Creatures.IsValidIndex(Back.Value))
		{
			Mode->RestoreCreatureRoles(*Back.Key, SavedFloor.Creatures[Back.Value]);
		}
	}
	const int32 CameBack = CalledStanding();
	TestEqual(TEXT("**every one comes back on the floor's list, paying nothing**"), CameBack, CalledBefore);

	Gatekeeper_t* BossBack = Cast<Gatekeeper_t>(BossFloorGatekeeper(Mode));
	if (!TestNotNull(TEXT("set-up: and so does the Gatekeeper"), BossBack))
	{
		return false;
	}
	BossBack->UseEnemyAbility(Gatekeeper_t::CallTheDamnedAbility, nullptr, BossBack->GetActorLocation());
	const int32 AfterOne = CalledStanding();
	BossBack->UseEnemyAbility(Gatekeeper_t::CallTheDamnedAbility, nullptr, BossBack->GetActorLocation());
	const int32 AfterTwo = CalledStanding();
	TestTrue(TEXT("CONTROL: the loaded Gatekeeper's first cast adds some"), AfterOne > CameBack);
	TestEqual(TEXT("**up to the most alive, those that came back counted**"), AfterOne, MostAlive);
	TestEqual(TEXT("**and its second adds none**"), AfterTwo, MostAlive);
	AddInfo(FString::Printf(TEXT("CALLED IMPS SAVED: %d called, %d records, %d back; then %d after one cast and %d after two"),
							CalledBefore, Records, CameBack, AfterOne, AfterTwo));
	return true;
}

// --------------------------------------------------------------------------
// The Death boss's Souls and its Harvest. Slice 3a of the Death boss.
// --------------------------------------------------------------------------

#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Character/CataclysmWarlordCharacter.h"

namespace CataclysmGraveHarvestTest
{
	using namespace CataclysmGraveRisenTest;

	/** The arena's boss as the Gatekeeper of the graveyard, or null. */
	ACataclysmGraveGatekeeperCharacter* GraveBossIn(ACataclysmDungeonGameMode* Mode)
	{
		return Cast<ACataclysmGraveGatekeeperCharacter>(BossFloorGatekeeper(Mode));
	}

	/** The bier: the plan's exit, the yard's centre. */
	FVector BierOf(const ACataclysmDungeonGameMode* Mode)
	{
		return Mode->CurrentFloor->WorldOfCell(Mode->CurrentFloor->GetPlan().Exit);
	}

	/** `Seconds` of the world's clock in steps of `Step`, the boss given a frame on each. */
	void Pass(UWorld* World, ACataclysmGraveGatekeeperCharacter* Boss, float Seconds, float Step = 0.05f)
	{
		for (float Done = 0.0f; Done + 0.0001f < Seconds; Done += Step)
		{
			World->TimeSeconds += Step;
			Boss->Tick(Step);
		}
	}

	/** Four headstones made active on one beat (the two at the start, 90% and 80%), and 4 s later their four Risen. */
	TArray<ACataclysmGraveRisenCharacter*> RaiseFour(ACataclysmDungeonGameMode* Mode, ACataclysmEnemyCharacter* Boss)
	{
		HoldTheBossAt(Boss, 0.79f);
		Beats(Mode, 1 + BeatsToTheFirst);
		ClimbOut(Mode);
		return Mode->GraveRisenStanding();
	}

	/** The player's health and energy shield together. */
	float PoolOf(const ACataclysmPlayerCharacter* Player)
	{
		const UAbilitySystemComponent* Theirs = Player->GetAbilitySystemComponent();
		return Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
			+ Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute());
	}
}

/**
 * THE DEATH ARENA'S BOSS IS THE GATEKEEPER OF THE GRAVEYARD: its phases change at 70% and 35% and not the Gatekeeper's
 * 60% and 30%; its kit has the Harvest in Soul Harvest's place and never chooses Call the Damned, and the Harvest is
 * chosen only while it is due; it starts with two Souls, which let 70% of a blow through, and the boss bar counts them.
 * THE CONTROL: the plain Gatekeeper keeps its phases and its kit, read from its default object since War's arena places
 * the Warlord (slice L1a of the War boss, 2026-12-11). Prints "GRAVE KIT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorGraveKitTest,
	"Cataclysm.BossFloor.TheDeathArenasBossChangesPhaseAt70And35HarvestsInPlaceOfItsRingAndImpsAndStartsWithTwoSouls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorGraveKitTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveHarvestTest;
	using Gatekeeper_t = ACataclysmGatekeeperCharacter;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});

	FString Seen;
	for (const ECataclysmType Arena : {ECataclysmType::Death, ECataclysmType::War})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a test world was created"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FBossFloorPlayer Player(World);
		const FBossFloorScene Scene = MakeBossFloorScene(World);
		if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
			|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, Arena))
		{
			return false;
		}
		ACataclysmDungeonGameMode* Mode = Scene.Mode;
		ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
		if (!TestNotNull(TEXT("set-up: the arena holds its boss"), Boss))
		{
			return false;
		}
		Grave_t* Grave = Cast<Grave_t>(Boss);
		if (Arena == ECataclysmType::War)
		{
			TestNull(TEXT("**CONTROL: War's boss is not the Gatekeeper of the graveyard**"), Grave);
			// WAR'S BOSS IS THE WARLORD SINCE SLICE L1a OF THE WAR BOSS (2026-12-11), so the plain Gatekeeper this control
			// is about is read from its class's default object: none of the Death boss's changes may have reached it.
			TestTrue(TEXT("**War's boss is the Warlord**"), Boss->IsA<ACataclysmWarlordCharacter>());
			TestFalse(TEXT("**and has none of the Death boss's kit**"),
					  Boss->EnemyAbilities().ContainsByPredicate([](const FCataclysmEnemyAbility& One)
			{
				return One.Name == FName(TEXT("The Harvest")) || One.Name == FName(TEXT("Grave Grasp"))
					|| One.Name == FName(TEXT("Soul Siphon")) || One.Name == FName(TEXT("The Reaping"));
			}));
			const Gatekeeper_t* Plain = GetDefault<Gatekeeper_t>();
			TestTrue(TEXT("**the plain Gatekeeper's phases are still 60% and 30%**"),
					 Plain->PhaseHealthFractions == TArray<float>({0.60f, 0.30f}));
			const TArray<FCataclysmEnemyAbility> Kit = Plain->EnemyAbilities();
			TestEqual(TEXT("**and it still has Soul Harvest**"), Kit[Gatekeeper_t::SoulHarvestAbility].Name,
					  FName(TEXT("Soul Harvest")));
			TestEqual(TEXT("**and Call the Damned in phase 2**"), Kit[Gatekeeper_t::CallTheDamnedAbility].Phase, 2);
			// AND ITS OWN DREAD CLEAVE AND SOULFALL (slice 3d's control): 2 m, drawn as a circle, 0.97 s; a thrown shot.
			const FCataclysmEnemyAbility& FloorCleave = Kit[Gatekeeper_t::DreadCleaveAbility];
			TestEqual(TEXT("**its Dread Cleave still reaches 2 m**"), FloorCleave.MaxRangeCm, 200.0f);
			TestEqual(TEXT("**is still drawn as a circle**"), FloorCleave.ConeAngleDegrees, 0.0f);
			TestEqual(TEXT("**and still warns 0.9714 s**"), FloorCleave.WindUpSeconds, 0.9714f, 0.0001f);
			TestEqual(TEXT("**its Soulfall is still thrown**"), static_cast<int32>(Kit[Gatekeeper_t::SoulfallAbility].Shape),
					  static_cast<int32>(ECataclysmSkillShape::Projectile));
			TestEqual(TEXT("**at most 14 m**"), Kit[Gatekeeper_t::SoulfallAbility].MaxRangeCm, 1400.0f);
			TestEqual(TEXT("**it still attacks every 3 s**"), Plain->DesignedSecondsBetweenAttacks(), 3.0f);
			TestEqual(TEXT("**its reach is still 2 m**"), Plain->AttackReachCm(), 200.0f);
			// AND NO GRAVE GRASP (slice 3e's control): the Gatekeeper's four, and no more.
			TestEqual(TEXT("**its phase change still lasts 2 s (the Grave's control)**"), Plain->PhaseChangeLengthSeconds(), 2.0f);
			TestEqual(TEXT("**it still has the Gatekeeper's four abilities**"), Kit.Num(), 4);
			TestFalse(TEXT("**and no Grave Grasp**"), Kit.ContainsByPredicate([](const FCataclysmEnemyAbility& One)
			{
				return One.Name == FName(TEXT("Grave Grasp"));
			}));
			// AND NO SOUL SIPHON (its control): its Soulfall still plays `Soul_Siphon`, which is unchanged.
			TestFalse(TEXT("**and no Soul Siphon**"), Kit.ContainsByPredicate([](const FCataclysmEnemyAbility& One)
			{
				return One.Name == FName(TEXT("Soul Siphon"));
			}));
			// AND NO REAPING (its control).
			TestFalse(TEXT("**and no Reaping**"), Kit.ContainsByPredicate([](const FCataclysmEnemyAbility& One)
			{
				return One.Name == FName(TEXT("The Reaping"));
			}));
			// AND ITS ORDER IS UNCHANGED (the control for the Death boss's Soul Siphon tried first): no ability is tried
			// before its list's order.
			TestEqual(TEXT("**and its brain tries no ability before its order**"), Plain->AbilityChosenFirst(),
					  static_cast<int32>(INDEX_NONE));
			Seen += FString::Printf(TEXT("; War's: %s, phases %.2f and %.2f"), *Boss->GetClass()->GetName(),
									Boss->PhaseHealthFractions[0], Boss->PhaseHealthFractions[1]);
			continue;
		}
		if (!TestNotNull(TEXT("**the Death arena's boss is the Gatekeeper of the graveyard**"), Grave))
		{
			return false;
		}
		HoldTheBossAt(Boss, 1.0f);
		// THREE CITIES FALLEN, for the bells that hang on it.
		for (int32 Index = 0; Index < Scene.Run->Map->Cities.Num(); ++Index)
		{
			Scene.Run->Map->Cities[Index].bFallen = Index < 3;
		}
		Beat(Mode);
		TestEqual(TEXT("**a bell hangs on it for each fallen city**"), Grave->BellsHanging(), 3);
		TestEqual(TEXT("**in its full form, a quarter larger**"), Grave->GetItsSize(), 1.25f);
		TestEqual(TEXT("**a face lit for each of its Souls**"), Grave->FacesLit(), Grave->SoulsHeld());

		// ITS PHASES.
		TestTrue(TEXT("**its phases change at 70% and 35%**"), Boss->PhaseHealthFractions == TArray<float>({0.70f, 0.35f}));
		TestEqual(TEXT("**each a channel of 2.9 s**"), Boss->PhaseChangeLengthSeconds(), 2.9f);
		HoldTheBossAt(Boss, 0.71f);
		TestEqual(TEXT("**at 71% it is still in phase 1**"), Boss->CurrentPhase(), 1);
		HoldTheBossAt(Boss, 0.69f);
		TestEqual(TEXT("**at 69% it is in phase 2**"), Boss->CurrentPhase(), 2);
		HoldTheBossAt(Boss, 0.34f);
		TestEqual(TEXT("**at 34% it is in phase 3**"), Boss->CurrentPhase(), 3);
		HoldTheBossAt(Boss, 1.0f);
		Boss->PhaseChangeEndsAtSeconds = -1.0f;

		// ITS KIT: THE HARVEST IN THE RING'S PLACE, NO IMPS, AND THE HARVEST ONLY WHILE DUE.
		TestTrue(TEXT("set-up: the game mode gave it the bier"), Grave->HasTheBier());
		TestEqual(TEXT("**and the bier is the yard's centre**"), FVector::Dist2D(Grave->TheBier(), BierOf(Mode)), 0.0, 0.5);
		TArray<FCataclysmEnemyAbility> Kit = Grave->EnemyAbilities();
		TestEqual(TEXT("**the Harvest stands in Soul Harvest's place**"), Kit[Gatekeeper_t::SoulHarvestAbility].Name,
				  FName(TEXT("The Harvest")));
		TestEqual(TEXT("**its wind-up is its run to the bier and the 3.1 s there**"),
				  Kit[Gatekeeper_t::SoulHarvestAbility].WindUpSeconds,
				  Grave_t::RunSecondsFor(FVector::Dist2D(Grave->GetActorLocation(), Grave->TheBier()), Grave->StandsUpright())
					  + 3.1f,
				  0.001f);
		TestEqual(TEXT("**Call the Damned is never chosen**"), Kit[Gatekeeper_t::CallTheDamnedAbility].Phase,
				  Grave_t::PhaseNeverReached);
		TestEqual(TEXT("**before the first is due, the Harvest is never chosen**"),
				  Kit[Gatekeeper_t::SoulHarvestAbility].Phase, Grave_t::PhaseNeverReached);
		TestEqual(TEXT("CONTROL: and Dread Cleave can be"), Kit[Gatekeeper_t::DreadCleaveAbility].Phase, 1);

		// ITS SWEEP AND ITS THROW (2027-01-01), in the places of the Gatekeeper's Dread Cleave and Soulfall.
		const FCataclysmEnemyAbility& DeathCleave = Kit[Gatekeeper_t::DreadCleaveAbility];
		TestEqual(TEXT("**the player reads \"Sweep\"**"), DeathCleave.Name, FName(TEXT("Sweep")));
		TestEqual(TEXT("**its Sweep reaches 4.7 m**"), DeathCleave.MaxRangeCm, 470.0f);
		TestEqual(TEXT("**is drawn as a half circle of 4.7 m**"), DeathCleave.ConeAngleDegrees, 180.0f);
		TestEqual(TEXT("**its marker 4.7 m**"), DeathCleave.MarkerRadiusCm, 470.0f);
		TestEqual(TEXT("**warns 1.5 s**"), DeathCleave.WindUpSeconds, 1.5f, 0.0001f);
		TestTrue(TEXT("**and is still its basic attack**"), DeathCleave.bIsBasicAttack);
		const FCataclysmEnemyAbility& DeathSoulfall = Kit[Gatekeeper_t::SoulfallAbility];
		TestEqual(TEXT("**the player reads \"Throw\"**"), DeathSoulfall.Name, FName(TEXT("Throw")));
		TestEqual(TEXT("**it throws only once it has risen, from 70% of its health on**"), DeathSoulfall.Phase, 2);
		TestEqual(TEXT("**its Throw is placed, not shot**"), static_cast<int32>(DeathSoulfall.Shape),
				  static_cast<int32>(ECataclysmSkillShape::Strike));
		TestTrue(TEXT("**and draws its own three circles**"), DeathSoulfall.bDrawsNoMarker);
		TestEqual(TEXT("**anywhere in the yard, from 0 m**"), DeathSoulfall.MinRangeCm, 0.0f);
		TestTrue(TEXT("**to the yard's far side**"), DeathSoulfall.MaxRangeCm >= 10000.0f);
		TestEqual(TEXT("**warns 1.1 s**"), DeathSoulfall.WindUpSeconds, 1.1f, 0.0001f);
		TestEqual(TEXT("**every 10 s**"), DeathSoulfall.CooldownSeconds, 10.0f);

		// ITS GRAVE GRASP (slice 3e): ONLY BEYOND 8 M, EVERY 8 S, WARNED 1.1 S, DRAWING ITS OWN LANE.
		if (!TestEqual(TEXT("**it has a fifth, a sixth and a seventh ability**"), Kit.Num(), Grave_t::GraveReapingAbility + 1))
		{
			return false;
		}
		const FCataclysmEnemyAbility& Grasp = Kit[Grave_t::GraveGraspAbility];
		TestEqual(TEXT("**Grave Grasp**"), Grasp.Name, FName(TEXT("Grave Grasp")));
		TestEqual(TEXT("**only beyond 8 m**"), Grasp.MinRangeCm, 800.0f);
		TestTrue(TEXT("**to the yard's far side**"), Grasp.MaxRangeCm >= 10000.0f);
		TestEqual(TEXT("**every 8 s**"), Grasp.CooldownSeconds, 8.0f);
		TestEqual(TEXT("**warns 1.1 s**"), Grasp.WindUpSeconds, 1.1f, 0.0001f);
		TestEqual(TEXT("**from phase 1**"), Grasp.Phase, 1);
		TestTrue(TEXT("**and draws its own lane**"), Grasp.bDrawsNoMarker);
		TestFalse(TEXT("**it is not its basic attack**"), Grasp.bIsBasicAttack);
		// ITS SOUL SIPHON (row 6): LAST, SO THE LOWEST PRIORITY (a judgement), WITHIN 14 M, EVERY 18 S, WARNED 1.1 S.
		const FCataclysmEnemyAbility& Siphon = Kit[Grave_t::GraveSoulSiphonAbility];
		TestEqual(TEXT("**Soul Siphon, the last of its abilities**"), Siphon.Name, FName(TEXT("Soul Siphon")));
		TestEqual(TEXT("**after Grave Grasp**"), Grave_t::GraveSoulSiphonAbility, Grave_t::GraveGraspAbility + 1);
		TestEqual(TEXT("**from 0 m**"), Siphon.MinRangeCm, 0.0f);
		TestEqual(TEXT("**to the cone's 14 m**"), Siphon.MaxRangeCm, 1400.0f);
		TestEqual(TEXT("**every 18 s**"), Siphon.CooldownSeconds, 18.0f);
		TestEqual(TEXT("**warns 1.1 s**"), Siphon.WindUpSeconds, 1.1f, 0.0001f);
		TestEqual(TEXT("**from phase 1**"), Siphon.Phase, 1);
		TestTrue(TEXT("**and draws its own cone**"), Siphon.bDrawsNoMarker);
		TestFalse(TEXT("**it is not its basic attack**"), Siphon.bIsBasicAttack);
		TestEqual(TEXT("**and it is tried before the others, though not first in the list (ruled 2026-12-10)**"),
				  Grave->AbilityChosenFirst(), static_cast<int32>(Grave_t::GraveSoulSiphonAbility));
		// ITS REAPING (row 9): LAST, ANY RANGE, ITS WIND-UP THE RUN AND THE LIGHT, AND HELD BACK UNTIL IT IS DUE.
		const FCataclysmEnemyAbility& Reaping = Kit[Grave_t::GraveReapingAbility];
		TestEqual(TEXT("**The Reaping, the last of its abilities**"), Reaping.Name, FName(TEXT("The Reaping")));
		TestEqual(TEXT("**after Soul Siphon**"), Grave_t::GraveReapingAbility, Grave_t::GraveSoulSiphonAbility + 1);
		TestEqual(TEXT("**from 0 m**"), Reaping.MinRangeCm, 0.0f);
		TestTrue(TEXT("**to the yard's far side**"), Reaping.MaxRangeCm >= 10000.0f);
		TestEqual(TEXT("**no cooldown: its own 20 s clock**"), Reaping.CooldownSeconds, 0.0f);
		TestEqual(TEXT("**its wind-up the run to the steps and the 3.1 s light**"), Reaping.WindUpSeconds,
				  Grave_t::RunSecondsFor(FVector::Dist2D(Grave->GetActorLocation(), Grave->ReapingPlace()), Grave->StandsUpright())
					  + 3.1f,
				  0.001f);
		TestTrue(TEXT("**and draws its own reach**"), Reaping.bDrawsNoMarker);
		TestFalse(TEXT("**it is not its basic attack**"), Reaping.bIsBasicAttack);
		TestEqual(TEXT("**held back at full health**"), Reaping.Phase, Grave_t::PhaseNeverReached);
		TestEqual(TEXT("**1.5 s of rest after a blow, so a Sweep lands every 3 s**"), Grave->DesignedSecondsBetweenAttacks(), 1.5f, 1e-4f);
		TestEqual(TEXT("**its reach is 4.7 m**"), Grave->AttackReachCm(), 470.0f);
		Grave->Tick(0.0f);
		const float Now = static_cast<float>(World->GetTimeSeconds());
		TestEqual(TEXT("**the first Harvest is due 22 s into the fight**"), Grave->NextHarvestAtSeconds(), Now + 22.0f,
				  0.001f);
		World->TimeSeconds += 22.01;
		Kit = Grave->EnemyAbilities();
		TestEqual(TEXT("**once it is due the Harvest can be chosen**"), Kit[Gatekeeper_t::SoulHarvestAbility].Phase, 1);
		TestEqual(TEXT("**and nothing else can**"), Kit[Gatekeeper_t::DreadCleaveAbility].Phase, Grave_t::PhaseNeverReached);
		TestEqual(TEXT("**not Soulfall**"), Kit[Gatekeeper_t::SoulfallAbility].Phase, Grave_t::PhaseNeverReached);
		TestEqual(TEXT("**and not Grave Grasp: held back while the Harvest is due, as Dread Cleave and Soulfall are**"),
				  Kit[Grave_t::GraveGraspAbility].Phase, Grave_t::PhaseNeverReached);
		TestEqual(TEXT("**nor Soul Siphon**"), Kit[Grave_t::GraveSoulSiphonAbility].Phase, Grave_t::PhaseNeverReached);
		TestEqual(TEXT("**nor the Reaping, which is not due above 15%**"), Kit[Grave_t::GraveReapingAbility].Phase,
				  Grave_t::PhaseNeverReached);

		// ITS SOULS: TWO, AND 70% OF A BLOW.
		TestEqual(TEXT("**it starts with two Souls**"), Grave->SoulsHeld(), 2);
		TestEqual(TEXT("**which let 70% of a blow through**"), Grave->DamageTakenShareFromItsOwnMechanics(), 0.7f, 0.0001f);
		Grave->SetSouls(4);
		const float AtFour = Grave->DamageTakenShareFromItsOwnMechanics();
		TestEqual(TEXT("**four let 40% through**"), AtFour, 0.4f, 0.0001f);
		Grave->SetSouls(7);
		TestEqual(TEXT("held to four"), Grave->SoulsHeld(), 4);
		Grave->SetSouls(2);

		// WHAT THE PLAYER SEES.
		const FString Count = UCataclysmBossBar::StandingCountText(0, 0, 0, Mode->HeadstonesActive(),
																   Mode->GraveRisenStanding().Num(), Grave->SoulsHeld());
		TestEqual(TEXT("**the boss bar counts its Souls first**"), Count, FString(TEXT("2 Souls, 2 active headstones")));
		TestEqual(TEXT("one Soul in the singular"), UCataclysmBossBar::StandingCountText(0, 0, 0, 0, 0, 1),
				  FString(TEXT("1 Soul")));
		TestEqual(TEXT("CONTROL: the Risen's count is as it was"), UCataclysmBossBar::StandingCountText(0, 0, 0, 2, 5),
				  FString(TEXT("2 active headstones, 5 Risen")));
		Seen = FString::Printf(TEXT("Death's: %s, phases %.2f and %.2f, kit [%s, phase %d], Souls %d share %.2f (four %.2f), "
									"bar \"%s\""),
							   *Grave->GetClass()->GetName(), Boss->PhaseHealthFractions[0], Boss->PhaseHealthFractions[1],
							   *Kit[Gatekeeper_t::SoulHarvestAbility].Name.ToString(), Kit[Gatekeeper_t::SoulHarvestAbility].Phase,
							   Grave->SoulsHeld(), Grave->DamageTakenShareFromItsOwnMechanics(), AtFour, *Count)
			+ Seen;

		// THE REAPING AND THE HARVEST BOTH DUE (R1): at 16% only the Harvest can be chosen; at 15% only the Reaping, the
		// Harvest held back with the rest. The phase change the crossing begins is ended, as it is no part of this.
		HoldTheBossAt(Grave, 0.16f);
		Grave->PhaseChangeEndsAtSeconds = -1.0f;
		Kit = Grave->EnemyAbilities();
		TestEqual(TEXT("**at 16% the Reaping is still held back**"), Kit[Grave_t::GraveReapingAbility].Phase,
				  Grave_t::PhaseNeverReached);
		TestEqual(TEXT("**and the Harvest due can be chosen**"), Kit[Gatekeeper_t::SoulHarvestAbility].Phase, 1);
		HoldTheBossAt(Grave, 0.15f);
		Grave->PhaseChangeEndsAtSeconds = -1.0f;
		Kit = Grave->EnemyAbilities();
		TestEqual(TEXT("**at 15% the Reaping can be chosen**"), Kit[Grave_t::GraveReapingAbility].Phase, 1);
		TestEqual(TEXT("**ahead of the Harvest due at the same time, held back (R1)**"),
				  Kit[Gatekeeper_t::SoulHarvestAbility].Phase, Grave_t::PhaseNeverReached);
		TestEqual(TEXT("**and of Soul Siphon, though it is tried first**"), Kit[Grave_t::GraveSoulSiphonAbility].Phase,
				  Grave_t::PhaseNeverReached);
		TestEqual(TEXT("**and of Dread Cleave**"), Kit[Gatekeeper_t::DreadCleaveAbility].Phase, Grave_t::PhaseNeverReached);
	}
	AddInfo(TEXT("GRAVE KIT: ") + Seen);
	return true;
}

/**
 * THE HARVEST'S RUN AND WIND-UP: it runs to the bier at 9 m a second, its 10 m reach marked from the first step; there a
 * second of the wind-up pulls a player standing still 3.5 m towards the bier and draws every Risen to it, attacking
 * nothing; and while it winds up no headstone raises a Risen, though 8 s of the headstones' clocks pass. Prints "GRAVE
 * HARVEST PULL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorGraveHarvestPullTest,
	"Cataclysm.BossFloor.TheHarvestMovesTheBossToTheBierPullsThePlayerDrawsTheRisenAndRaisesNoneWhileItWindsUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorGraveHarvestPullTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveHarvestTest;
	using Rule = FCataclysmGraveHarvest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beats(Mode, 1 + BeatsToTheFirst);
	const TArray<ACataclysmGraveRisenCharacter*> Risen = Mode->GraveRisenStanding();
	if (!TestEqual(TEXT("set-up: two Risen"), Risen.Num(), 2) || !TestTrue(TEXT("set-up: the bier"), Grave->HasTheBier()))
	{
		return false;
	}
	const FVector Bier = BierOf(Mode);
	TArray<float> RisenFrom;
	for (const ACataclysmGraveRisenCharacter* One : Risen)
	{
		RisenFrom.Add(FVector::Dist2D(One->GetActorLocation(), Bier));
	}

	// THE BOSS 15 M FROM THE BIER, THE PLAYER 8 M FROM IT ON THE OTHER SIDE.
	const FVector BossAt = Grave->GetActorLocation();
	Grave->SetActorLocation(FVector(Bier.X + 1500.0, Bier.Y, BossAt.Z));
	ACataclysmPlayerCharacter* Target = Player.Character;
	Target->SetActorLocation(FVector(Bier.X - 800.0, Bier.Y, Target->GetActorLocation().Z));

	// THE RUN: 15 M AT 9 M A SECOND, 1.667 S.
	Grave->BeginTheHarvest();
	TestTrue(TEXT("**the Harvest has begun**"), Grave->IsHarvesting());
	TestTrue(TEXT("**while it harvests, it is channelling its own attack**"), Grave->IsChannellingItsOwnAttack());
	TestFalse(TEXT("**and its modifier rows are not paused**"), Grave->TakesNoHostileAction());
	TestNotNull(TEXT("**its 10 m reach is marked from the first step**"), Grave->HarvestReachMarker());
	Pass(World, Grave, 0.8f);
	const float HalfWay = FVector::Dist2D(Grave->GetActorLocation(), Bier);
	TestEqual(TEXT("**7.2 m run at 0.8 s**"), HalfWay, 780.0f, 60.0f);
	TestFalse(TEXT("**not yet winding up**"), Grave->IsHarvestWindingUp());
	Pass(World, Grave, 0.9f);
	const float Arrived = FVector::Dist2D(Grave->GetActorLocation(), Bier);
	TestTrue(FString::Printf(TEXT("**on the bier by 1.7 s: %.1f cm from it**"), Arrived), Arrived < 1.0f);
	TestTrue(TEXT("**and winding up**"), Grave->IsHarvestWindingUp());
	TestNotNull(TEXT("**its reach still marked**"), Grave->HarvestReachMarker());

	// A SECOND OF THE WIND-UP: THE PULL AND THE DRAW.
	const float PlayerFrom = FVector::Dist2D(Target->GetActorLocation(), Bier);
	Pass(World, Grave, 1.0f);
	const float PlayerTo = FVector::Dist2D(Target->GetActorLocation(), Bier);
	TestEqual(TEXT("**the player standing still is pulled 3.5 m towards the bier in a second, less their resistance's share**"),
			  PlayerFrom - PlayerTo,
			  UCataclysmSkillEffects::ShoveAfterCrowdControlResistance(Target, Rule::PullCmPerSecond), 25.0f);
	FString Draws;
	for (int32 Index = 0; Index < Risen.Num(); ++Index)
	{
		const float Now = FVector::Dist2D(Risen[Index]->GetActorLocation(), Bier);
		Draws += FString::Printf(TEXT("%s%.0f to %.0f"), Index ? TEXT(", ") : TEXT(""), RisenFrom[Index], Now);
		TestTrue(FString::Printf(TEXT("**a Risen is drawn towards the bier: %.0f to %.0f cm**"), RisenFrom[Index], Now),
				 RisenFrom[Index] - Now >= FMath::Min(RisenFrom[Index], 1.0f * Rule::DrawCmPerSecond) - 60.0f);
		TestTrue(TEXT("**and attacks nothing while drawn**"), Risen[Index]->TakesNoHostileAction());
	}

	// NONE RAISED WHILE IT WINDS UP, THOUGH THE HEADSTONES' CLOCKS PASS THEIR NEXT 8 S.
	Beats(Mode, BeatsBetween);
	TestEqual(TEXT("**no Risen is raised while the Harvest winds up**"), Mode->GraveRisenStanding().Num(), Risen.Num());
	int32 GlowingInTheWindUp = 0;
	for (const float Glow : Mode->GraveGlowSecondsNow())
	{
		GlowingInTheWindUp += Glow >= 0.0f ? 1 : 0;
	}
	TestEqual(TEXT("**and no grave begins to glow (slice 3c)**"), GlowingInTheWindUp, 0);

	// THE WIND-UP ENDS IN THE BLOW, AND THE RISEN IT DID NOT KILL WALK AGAIN; THE HEADSTONES RAISE ON THE NEXT BEAT.
	Pass(World, Grave, Rule::WindUpSeconds);
	TestFalse(TEXT("**the Harvest is over**"), Grave->IsHarvesting());
	TestNull(TEXT("and its marker is gone"), Grave->HarvestReachMarker());
	TestFalse(TEXT("**the Risen are no longer drawn**"),
			  Risen.ContainsByPredicate([](const ACataclysmGraveRisenCharacter* One)
			  {
				  return IsValid(One) && One->bDrawnToTheBier;
			  }));
	Beat(Mode);
	const int32 After = Mode->GraveRisenStanding().Num();
	int32 GlowingAfter = 0;
	for (const float Glow : Mode->GraveGlowSecondsNow())
	{
		GlowingAfter += Glow >= 0.0f ? 1 : 0;
	}
	TestTrue(FString::Printf(TEXT("**the clocks that came due make their graves glow on the first beat after it: %d "
								  "glowing**"),
							 GlowingAfter),
			 GlowingAfter >= 2);
	Beats(Mode, BeatsOfTheGlow);
	const int32 AfterTheGlow = Mode->GraveRisenStanding().Num();
	TestTrue(FString::Printf(TEXT("**and their Risen climb out a second later: %d standing**"), AfterTheGlow),
			 AfterTheGlow >= 2);
	AddInfo(FString::Printf(TEXT("GRAVE HARVEST PULL: boss %.0f cm from the bier at 0.8 s, %.1f at 1.7 s; player %.0f to "
								 "%.0f cm in a second; Risen %s; raised while winding up 0; after the blow %d killed, "
								 "%d glowing and %d standing a beat later, %d standing after the glow"),
							HalfWay, Arrived, PlayerFrom, PlayerTo, *Draws, Grave->LastHarvestRisenKilled(), GlowingAfter,
							After, AfterTheGlow));
	return true;
}

/**
 * THE HARVEST'S BLOW: everything within 10 m of the bier. Four Risen inside it all die and give the boss a Soul, and a
 * player 20 m away is not struck and costs it nothing. Then a player inside it is struck, with no Risen to kill: no Soul
 * changes and it does not stand. Prints "GRAVE HARVEST BLOW".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorGraveHarvestBlowTest,
	"Cataclysm.BossFloor.TheHarvestsBlowKillsTheRisenWithinTenMetresOfTheBierAndEveryFourGiveTheBossASoul",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorGraveHarvestBlowTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveHarvestTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	const TArray<ACataclysmGraveRisenCharacter*> Risen = RaiseFour(Mode, Grave);
	if (!TestEqual(TEXT("set-up: four Risen"), Risen.Num(), 4))
	{
		return false;
	}
	const FVector Bier = BierOf(Mode);
	for (int32 Index = 0; Index < Risen.Num(); ++Index)
	{
		const FVector At = Risen[Index]->GetActorLocation();
		Risen[Index]->SetActorLocation(FVector(Bier.X + 300.0 + 150.0 * Index, Bier.Y + 300.0, At.Z));
	}
	ACataclysmPlayerCharacter* Target = Player.Character;
	Target->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
	Target->SetActorLocation(FVector(Bier.X - 2000.0, Bier.Y, Target->GetActorLocation().Z));
	const float FarBefore = PoolOf(Target);

	// FOUR KILLED, NO PLAYER STRUCK: ONE MORE SOUL.
	Grave->BeginTheHarvest();
	Grave->StrikeWithTheHarvest();
	int32 Dead = 0;
	for (const ACataclysmGraveRisenCharacter* One : Risen)
	{
		Dead += !IsValid(One) || UCataclysmSkillEffects::IsDead(One) ? 1 : 0;
	}
	TestEqual(TEXT("**all four Risen within 10 m of the bier die**"), Dead, 4);
	TestEqual(TEXT("**and the boss counts them**"), Grave->LastHarvestRisenKilled(), 4);
	TestFalse(TEXT("**the player 20 m away is not struck**"), Grave->LastHarvestStruckThePlayer());
	TestEqual(TEXT("and loses nothing"), PoolOf(Target), FarBefore, 0.01f);
	TestEqual(TEXT("**four Risen give the boss a Soul: two to three**"), Grave->SoulsHeld(), 3);
	TestFalse(TEXT("**and it does not stand: four Risen is no miss**"), Grave->IsStandingAfterAMiss());
	TestFalse(TEXT("and it may act again"), Grave->TakesNoHostileAction());
	Beat(Mode);
	TestEqual(TEXT("the game mode drops them"), Mode->GraveRisenStanding().Num(), 0);

	// A PLAYER INSIDE IT, AND NO RISEN: STRUCK, NO SOUL CHANGES.
	Target->SetActorLocation(FVector(Bier.X - 600.0, Bier.Y, Target->GetActorLocation().Z));
	const float NearBefore = PoolOf(Target);
	Grave->BeginTheHarvest();
	Grave->StrikeWithTheHarvest();
	const float NearAfter = PoolOf(Target);
	TestTrue(TEXT("**the player 6 m from the bier is struck**"), Grave->LastHarvestStruckThePlayer());
	TestTrue(FString::Printf(TEXT("**and loses health or shield: %.0f to %.0f**"), NearBefore, NearAfter),
			 NearAfter < NearBefore);
	TestEqual(TEXT("**no Risen, the player struck: still three Souls**"), Grave->SoulsHeld(), 3);
	TestFalse(TEXT("**and it does not stand**"), Grave->IsStandingAfterAMiss());
	AddInfo(FString::Printf(TEXT("GRAVE HARVEST BLOW: 4 Risen inside, %d died, player at 20 m struck %d, Souls 2 to 3; "
								 "player at 6 m %.0f to %.0f, Souls %d"),
							Dead, 0, NearBefore, NearAfter, Grave->SoulsHeld()));
	return true;
}

/**
 * A MISSED HARVEST: three Risen inside its reach and one 12 m from the bier, the player 20 m away. The three die, the
 * fourth stands, the boss loses a Soul, and it lies 2.5 s attacking nothing and not walking, then takes a second to get
 * up; after that it acts and walks again. Prints "GRAVE HARVEST MISS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorGraveHarvestMissTest,
	"Cataclysm.BossFloor.AHarvestThatStrikesNoPlayerAndKillsFewerThanFourRisenCostsASoulAndTheBossStands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorGraveHarvestMissTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveHarvestTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	const TArray<ACataclysmGraveRisenCharacter*> Risen = RaiseFour(Mode, Grave);
	if (!TestEqual(TEXT("set-up: four Risen"), Risen.Num(), 4))
	{
		return false;
	}
	const FVector Bier = BierOf(Mode);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FVector At = Risen[Index]->GetActorLocation();
		Risen[Index]->SetActorLocation(FVector(Bier.X + 300.0 + 150.0 * Index, Bier.Y + 300.0, At.Z));
	}
	const FVector Outside = Risen[3]->GetActorLocation();
	Risen[3]->SetActorLocation(FVector(Bier.X, Bier.Y + 1200.0, Outside.Z));
	ACataclysmPlayerCharacter* Target = Player.Character;
	Target->SetActorLocation(FVector(Bier.X - 2000.0, Bier.Y, Target->GetActorLocation().Z));

	Grave->BeginTheHarvest();
	Grave->StrikeWithTheHarvest();
	TestEqual(TEXT("**the three inside die**"), Grave->LastHarvestRisenKilled(), 3);
	TestFalse(TEXT("**the one 12 m from the bier stands**"), UCataclysmSkillEffects::IsDead(Risen[3]));
	TestFalse(TEXT("and no player was struck"), Grave->LastHarvestStruckThePlayer());
	TestEqual(TEXT("**a miss costs the boss a Soul: two to one**"), Grave->SoulsHeld(), 1);
	TestTrue(TEXT("**and it stays where it fell**"), Grave->IsStandingAfterAMiss());
	TestTrue(TEXT("**lying**"), Grave->IsLying());
	TestTrue(TEXT("**lying, it is channelling its own attack: it starts nothing**"), Grave->IsChannellingItsOwnAttack());
	TestFalse(TEXT("**and its modifier rows are not paused**"), Grave->TakesNoHostileAction());
	const UCharacterMovementComponent* Movement = Grave->GetCharacterMovement();
	TestTrue(TEXT("**and not walking**"), Movement->MovementMode == MOVE_None);

	World->TimeSeconds += 2.4;
	Grave->Tick(0.0f);
	TestTrue(TEXT("**still lying at 2.4 s**"), Grave->IsStandingAfterAMiss() && Grave->IsLying());
	World->TimeSeconds += 0.11;
	Grave->Tick(0.0f);
	TestFalse(TEXT("**done lying after 2.5 s**"), Grave->IsStandingAfterAMiss() || Grave->IsLying());
	TestTrue(TEXT("**and getting up**"), Grave->LastMove() == &ACataclysmGraveGatekeeperCharacter::Moves::LieGetsUp);
	TestTrue(TEXT("**which starts nothing either**"), Grave->IsChannellingItsOwnAttack());
	World->TimeSeconds += ACataclysmGraveGatekeeperCharacter::Moves::LieGetsUp.Seconds + 0.01;
	Grave->Tick(0.0f);
	TestFalse(TEXT("**a second later it may act again**"), Grave->IsChannellingItsOwnAttack());
	TestFalse(TEXT("and its rows still run"), Grave->TakesNoHostileAction());
	TestTrue(TEXT("**and walk**"), Movement->MovementMode == MOVE_Walking);
	AddInfo(FString::Printf(TEXT("GRAVE HARVEST MISS: %d killed, the one at 12 m alive %d, Souls 2 to %d, lay 2.5 s"),
							Grave->LastHarvestRisenKilled(), UCataclysmSkillEffects::IsDead(Risen[3]) ? 0 : 1,
							Grave->SoulsHeld()));
	return true;
}

/**
 * A SAVE KEEPS THE DEATH BOSS'S SOULS: the floor's rule state carries them, the boss's record is put back as the
 * Gatekeeper of the graveyard, and the state written back gives the boss its Souls again. A state that saved none leaves
 * the Souls it has. THE CONTROL: War's arena saves none. Prints "GRAVE SOULS SAVED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorGraveSoulsSavedTest,
	"Cataclysm.BossFloor.ASaveKeepsTheDeathBosssSoulsAndALoadPutsItBackAsTheGatekeeperOfTheGraveyard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorGraveSoulsSavedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveHarvestTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});

	FString Seen;
	for (const ECataclysmType Arena : {ECataclysmType::Death, ECataclysmType::War})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a test world was created"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FBossFloorPlayer Player(World);
		const FBossFloorScene Scene = MakeBossFloorScene(World);
		if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
			|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, Arena))
		{
			return false;
		}
		ACataclysmDungeonGameMode* Mode = Scene.Mode;
		if (Arena == ECataclysmType::War)
		{
			TestEqual(TEXT("**CONTROL: War's arena saves no Souls**"), Mode->FloorRuleStateNow().GraveGatekeeperSouls, -1);
			Seen += FString::Printf(TEXT("; War's saved %d"), Mode->FloorRuleStateNow().GraveGatekeeperSouls);
			continue;
		}
		ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
		if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
		{
			return false;
		}
		Grave->SetSouls(3);
		const FCataclysmSavedFloorRuleState Saved = Mode->FloorRuleStateNow();
		TestEqual(TEXT("**the floor's rule state carries its three Souls**"), Saved.GraveGatekeeperSouls, 3);

		// ITS RECORD COMES BACK AS THE GATEKEEPER OF THE GRAVEYARD.
		const FCataclysmSavedFloor SavedFloor =
			FCataclysmSaveGather::FloorFrom(*World, FName(TEXT("GraveSoulsTest")), /*Floor=*/1, FGuid::NewGuid());
		int32 AsTheGrave = 0;
		for (const FCataclysmSavedCreature& Record : SavedFloor.Creatures)
		{
			AsTheGrave += Mode->ClassToRestore(Record).Get() == ACataclysmGraveGatekeeperCharacter::StaticClass() ? 1 : 0;
		}
		TestEqual(TEXT("**one record, the boss's, is put back as the Gatekeeper of the graveyard**"), AsTheGrave, 1);

		// THE STATE WRITTEN BACK GIVES IT ITS SOULS; ONE THAT SAVED NONE LEAVES THEM.
		Grave->SetSouls(0);
		Mode->RestoreFloorRuleState(Saved);
		TestEqual(TEXT("**a load gives it its three Souls again**"), Grave->SoulsHeld(), 3);
		FCataclysmSavedFloorRuleState NoneSaved = Saved;
		NoneSaved.GraveGatekeeperSouls = -1;
		Grave->SetSouls(1);
		Mode->RestoreFloorRuleState(NoneSaved);
		TestEqual(TEXT("**a file that saved none leaves the Souls it has**"), Grave->SoulsHeld(), 1);
		Seen = FString::Printf(TEXT("Death's saved %d, records as the graveyard's %d, loaded %d, none saved leaves %d"),
							   Saved.GraveGatekeeperSouls, AsTheGrave, 3, Grave->SoulsHeld())
			+ Seen;
	}
	AddInfo(TEXT("GRAVE SOULS SAVED: ") + Seen);
	return true;
}

// --------------------------------------------------------------------------
// The Death boss's Soul shards. Slice 3b of the Death boss.
// --------------------------------------------------------------------------

#include "AbilitySystem/CataclysmHurtingFloor.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Player/CataclysmPowerScore.h"
#include "Templates/Function.h"
#include "Dungeon/CataclysmGraveSoulShard.h"

namespace CataclysmSoulShardTest
{
	using namespace CataclysmGraveHarvestTest;
	using Shard_t = ACataclysmGraveSoulShard;
	using Stage = ECataclysmSoulShardStage;

	/** A player who outlives any blow of the fight's: ten million health, and no evasion. */
	void Toughen(ACataclysmPlayerCharacter* Player)
	{
		UAbilitySystemComponent* Theirs = Player->GetAbilitySystemComponent();
		Theirs->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000000.0f);
		Theirs->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000000.0f);
		Theirs->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
	}

	/** Puts `Actor` at `Where` across the ground, keeping its own height. */
	void PutAt(AActor* Actor, const FVector& Where)
	{
		Actor->SetActorLocation(FVector(Where.X, Where.Y, Actor->GetActorLocation().Z));
	}

	/** `Boss`'s shards in its world. */
	TArray<Shard_t*> ShardsOf(ACataclysmGraveGatekeeperCharacter* Boss)
	{
		TArray<Shard_t*> Out;
		Shard_t::ShardsIn(Boss->GetWorld(), Boss, Out);
		return Out;
	}

	/**
	 * Sets the player's evasion chance, and returns the chance a hit now asks for.
	 *
	 * THE ATTRIBUTE AND THE BASE OF THE PLAYER'S OWN EVASION INPUTS. The evasion step reads `StatForSkill("evasion")`,
	 * and a player holds stat inputs for evasion, so the chance is worked out from those and the attribute is not read.
	 * `CataclysmDungeonModifierEffectsTest::SetPlayerEvasion` found the same on 2026-09-30, and this does what it does;
	 * this file's window of 2026-12-10 set the attribute alone and evaded nothing.
	 */
	float SetEvasion(ACataclysmPlayerCharacter* Player, float Chance)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(Player->GetAbilitySystemComponent());
		System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), Chance);
		if (const FCataclysmStatInputs* Inputs = System->GetStatInputs(FName(TEXT("evasion"))))
		{
			const_cast<FCataclysmStatInputs*>(Inputs)->Base = Chance;
		}
		return System->StatForSkill(FName(TEXT("evasion")), FGameplayTagContainer(),
									System->GetNumericAttribute(UCataclysmCombatAttributeSet::GetEvasionAttribute()));
	}

	/**
	 * Gives the player evasion above the cap after `Boss`'s Overwhelm, and returns that Overwhelm. A blow meets the
	 * player's evasion LESS the attacker's Overwhelm, which a Cataclysm boss has in plenty against a test player, so
	 * 100 plus the Overwhelm is set, which leaves a chance met of 60, the cap.
	 *
	 * IT NO LONGER MAKES AN EVADE CERTAIN BY ITSELF. Until evasion's cap became hard on 2026-12-16 it did, because the
	 * chance met was 100 and every roll is below 100. A test that needs every evadable blow evaded also pins the roll at
	 * 0 with `CataclysmTestWorld::FScopedEvasionRoll`.
	 *
	 * `AskedOut` is the chance a hit asks for once it is set, for the test to print.
	 */
	float EvadeEveryEvadableBlow(ACataclysmPlayerCharacter* Player, const ACataclysmEnemyCharacter* Boss, float& AskedOut)
	{
		const float Overwhelm = UCataclysmPowerScore::OverwhelmPointsAgainst(Player, Boss);
		AskedOut = SetEvasion(Player, 100.0f + Overwhelm);
		return Overwhelm;
	}

	/** The hits `Boss` announced on `Player` while `Do` ran. */
	TArray<FCataclysmHitNotice> BlowsOn(AActor* Boss, AActor* Player, TFunctionRef<void()> Do)
	{
		TArray<FCataclysmHitNotice> Seen;
		UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(Boss->GetWorld());
		const FDelegateHandle Listening = Events
			? Events->OnHit.AddLambda([&Seen, Boss, Player](const FCataclysmHitNotice& Notice)
			{
				if (Notice.Attacker == Boss && Notice.Target == Player)
				{
					Seen.Add(Notice);
				}
			})
			: FDelegateHandle();
		Do();
		if (Events)
		{
			Events->OnHit.Remove(Listening);
		}
		return Seen;
	}
}

/**
 * THE DEATH BOSS'S OWN BLOWS KNOCK SOUL SHARDS OUT OF THE PLAYER, AND NOTHING ELSE DOES. A Dread Cleave that lands
 * knocks one out, and on the boss's next frame it leaves the player for a place 6 m out, on neither an open grave nor a
 * headstone; so does the Harvest's blow. An evaded blow, a damage-over-time tick and a blow on something not a player
 * knock none out, and A RISEN'S BLOW THAT LANDS ON THE PLAYER KNOCKS NONE OUT (ruled 2026-12-10). Prints "SOUL SHARD
 * BLOWS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSoulShardBlowsTest,
	"Cataclysm.BossFloor.TheDeathBosssOwnBlowsKnockASoulShardOutOfThePlayerAndARisensBlowDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSoulShardBlowsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSoulShardTest;
	using Gatekeeper_t = ACataclysmGatekeeperCharacter;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beats(Mode, 1 + BeatsToTheFirst);
	// STANDING, as play leaves them 1.5 s later: the beats step no creature's frames, so none climbs on its own (3c).
	ClimbOut(Mode);
	const TArray<ACataclysmGraveRisenCharacter*> Risen = Mode->GraveRisenStanding();
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	if (!TestTrue(TEXT("set-up: a Risen"), Risen.Num() >= 1) || !TestTrue(TEXT("set-up: the bier"), Grave->HasTheBier())
		|| !TestEqual(TEXT("set-up: no shard owed"), Grave->PendingShards(), 0))
	{
		return false;
	}
	const FVector Bier = BierOf(Mode);

	// A DREAD CLEAVE THAT LANDS: ONE SHARD, ON THE BOSS'S NEXT FRAME, 6 M OUT AND ON CLEAR GROUND.
	PutAt(Grave, Bier + FVector(1500.0, 0.0, 0.0));
	PutAt(Target, Bier + FVector(1650.0, 0.0, 0.0));
	Grave->SetActorRotation((Target->GetActorLocation() - Grave->GetActorLocation()).GetSafeNormal2D().Rotation());
	const FVector Struck = Target->GetActorLocation();

	// AGAINST A PLAYER WHO EVADES EVERY BLOW THAT CAN BE EVADED: THE CLEAVE IS AN AREA BLOW AND LANDS (ruled 2026-12-10).
	float Asked = 0.0f;
	const float Overwhelm = EvadeEveryEvadableBlow(Target, Grave, Asked);
	const CataclysmTestWorld::FScopedEvasionRoll EvadesWhatItCan(0.0f);
	AddInfo(FString::Printf(TEXT("SOUL SHARD BLOWS EVASION: the boss's Overwhelm on the player %.1f, evasion set %.1f, asked %.1f"),
							Overwhelm, 100.0f + Overwhelm, Asked));
	TestTrue(TEXT("set-up: a hit asks for the evasion that was set"), Asked >= 100.0f + Overwhelm - 0.01f);
	const float CleaveBefore = PoolOf(Target);
	const TArray<FCataclysmHitNotice> CleaveSeen = BlowsOn(Grave, Target, [&]
	{
		Grave->UseEnemyAbility(Gatekeeper_t::DreadCleaveAbility, Target, Struck);
	});
	const float CleaveAfter = PoolOf(Target);
	TestTrue(FString::Printf(TEXT("set-up: the Cleave landed, %.0f to %.0f"), CleaveBefore, CleaveAfter),
			 CleaveAfter < CleaveBefore);
	if (TestEqual(TEXT("**one Dread Cleave blow announced on the player**"), CleaveSeen.Num(), 1))
	{
		TestTrue(TEXT("**an area blow**"), CleaveSeen[0].bArea);
		TestFalse(TEXT("**not evaded by a player who evades every evadable blow**"), CleaveSeen[0].bEvaded);
	}
	TestEqual(TEXT("**a Dread Cleave that lands owes one shard**"), Grave->PendingShards(), 1);
	TestEqual(TEXT("**and knocks out none until the boss's next frame**"), ShardsOf(Grave).Num(), 0);
	Grave->KnockOutPendingShards();
	TArray<Shard_t*> Out = ShardsOf(Grave);
	if (!TestEqual(TEXT("**then one shard is knocked out**"), Out.Num(), 1))
	{
		return false;
	}
	const FVector Landing = Out[0]->GetLanding();
	TestEqual(TEXT("**it leaves from where the player stood**"), FVector::Dist2D(Out[0]->GetActorLocation(), Struck), 0.0,
			  1.0);
	TestEqual(TEXT("**it lands 6 m out**"), FVector::Dist2D(Landing, Struck), 600.0, 1.0);
	TestTrue(TEXT("**towards the bier, turned at most 90 degrees**"),
			 FVector::DotProduct((Landing - Struck).GetSafeNormal2D(), (Bier - Struck).GetSafeNormal2D()) >= -0.001);
	TestFalse(TEXT("**on neither an open grave nor a headstone**"), Grave->IsShardLandingBlocked(Landing));
	TestEqual(TEXT("**arcing**"), static_cast<int32>(Out[0]->GetStage()), static_cast<int32>(Stage::Arcing));
	TestNotNull(TEXT("**with its wire to the boss**"), Out[0]->GetWire());
	TestEqual(TEXT("it owes none after"), Grave->PendingShards(), 0);

	// CONTROL: A DIRECT BLOW OF THE BOSS'S ON THE SAME PLAYER IS EVADED, SO 100% EVASION EVADES, AND IT OWES NO SHARD.
	const TArray<FCataclysmHitNotice> DirectSeen = BlowsOn(Grave, Target, [&]
	{
		UCataclysmSkillEffects::ApplyHit(Grave, Target, 100.0f,
										 UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Strike, Type.Melee")));
	});
	if (TestEqual(TEXT("CONTROL: one direct blow announced"), DirectSeen.Num(), 1))
	{
		TestFalse(TEXT("**CONTROL: not an area blow**"), DirectSeen[0].bArea);
		TestTrue(TEXT("**CONTROL: evaded by that player**"), DirectSeen[0].bEvaded);
	}
	TestEqual(TEXT("**CONTROL: and it owes no shard**"), Grave->PendingShards(), 0);
	SetEvasion(Target, 0.0f);

	// AN EVADED BLOW, A TICK, AND A BLOW ON SOMETHING NOT A PLAYER: NONE.
	FCataclysmHitNotice Evaded;
	Evaded.Attacker = Grave;
	Evaded.Target = Target;
	Evaded.bEvaded = true;
	Grave->NoteABlowOnThePlayer(Evaded);
	FCataclysmHitNotice DotTick = Evaded;
	DotTick.bEvaded = false;
	DotTick.bDamageOverTime = true;
	Grave->NoteABlowOnThePlayer(DotTick);
	FCataclysmHitNotice OnARisen = DotTick;
	OnARisen.bDamageOverTime = false;
	OnARisen.Target = Risen[0];
	Grave->NoteABlowOnThePlayer(OnARisen);
	TestEqual(TEXT("**an evaded blow, a damage-over-time tick and a blow on a Risen owe none**"), Grave->PendingShards(), 0);
	FCataclysmHitNotice Landed = OnARisen;
	Landed.Target = Target;
	Grave->NoteABlowOnThePlayer(Landed);
	TestEqual(TEXT("CONTROL: the same notice on the player owes one"), Grave->PendingShards(), 1);
	Grave->KnockOutPendingShards();
	const int32 AfterControl = ShardsOf(Grave).Num();

	// A RISEN'S BLOW THAT LANDS: NONE.
	ACataclysmGraveRisenCharacter* One = Risen[0];
	One->SetActorLocation(Target->GetActorLocation() + FVector(120.0, 0.0, 0.0));
	const float RisenBefore = PoolOf(Target);
	One->AttackTarget(Target);
	World->TimeSeconds += 0.51;
	One->LandPendingBasicAttack();
	const float RisenAfter = PoolOf(Target);
	TestTrue(FString::Printf(TEXT("set-up: the Risen's blow landed, %.0f to %.0f"), RisenBefore, RisenAfter),
			 RisenAfter < RisenBefore);
	TestEqual(TEXT("**a Risen's blow that lands on the player owes no shard**"), Grave->PendingShards(), 0);
	Grave->KnockOutPendingShards();
	TestEqual(TEXT("**and knocks none out**"), ShardsOf(Grave).Num(), AfterControl);

	// THE HARVEST'S BLOW: ONE.
	PutAt(Target, Bier + FVector(-600.0, 0.0, 0.0));
	Grave->BeginTheHarvest();
	Grave->StrikeWithTheHarvest();
	TestTrue(TEXT("set-up: the Harvest struck the player"), Grave->LastHarvestStruckThePlayer());
	TestEqual(TEXT("**the Harvest's blow owes one shard**"), Grave->PendingShards(), 1);
	Grave->KnockOutPendingShards();
	TestEqual(TEXT("**and knocks it out**"), ShardsOf(Grave).Num(), AfterControl + 1);
	AddInfo(FString::Printf(TEXT("SOUL SHARD BLOWS: Cleave %.0f to %.0f, landing %.0f cm out at %s; evaded/tick/on a Risen "
								 "0; Risen's blow %.0f to %.0f, 0; Harvest 1; shards %d"),
							CleaveBefore, CleaveAfter, FVector::Dist2D(Landing, Struck), *Landing.ToCompactString(),
							RisenBefore, RisenAfter, ShardsOf(Grave).Num()));
	return true;
}

/**
 * A SOULFALL BURST THAT LANDS ON THE PLAYER KNOCKS A SHARD OUT. Since slice 3d the Death boss's Soulfall is no longer the
 * Gatekeeper's thrown shot: the ground bursts in three circles in a row on the player. Its ground is open-grave ground,
 * where no shard lands, and so is a headstone. Prints "SOUL SHARD SOULFALL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSoulShardSoulfallTest,
	"Cataclysm.BossFloor.ASoulfallBurstThatLandsOnThePlayerKnocksASoulShardOutAndNoneLandsOnItsGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSoulShardSoulfallTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSoulShardTest;
	using Gatekeeper_t = ACataclysmGatekeeperCharacter;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector Bier = BierOf(Mode);
	PutAt(Grave, Bier);
	PutAt(Target, Bier + FVector(700.0, 0.0, 0.0));
	const FVector LandsAt = ACataclysmEnemyController::FloorUnder(Grave, Target->GetActorLocation());

	// AGAINST A PLAYER WHO EVADES EVERY BLOW THAT CAN BE EVADED: THE BURST IS AN AREA BLOW AND LANDS (ruled 2026-12-10).
	float Asked = 0.0f;
	const float Overwhelm = EvadeEveryEvadableBlow(Target, Grave, Asked);
	TestTrue(TEXT("set-up: a hit asks for the evasion that was set"), Asked >= 100.0f + Overwhelm - 0.01f);
	const float Before = PoolOf(Target);
	const TArray<FCataclysmHitNotice> Seen = BlowsOn(Grave, Target, [&]
	{
		Grave->UseEnemyAbility(Gatekeeper_t::SoulfallAbility, Target, LandsAt);
	});
	const float After = PoolOf(Target);
	TestTrue(FString::Printf(TEXT("set-up: the burst landed on the player, %.0f to %.0f"), Before, After), After < Before);
	if (TestEqual(TEXT("**one Soulfall blow announced on the player**"), Seen.Num(), 1))
	{
		TestTrue(TEXT("**an area blow**"), Seen[0].bArea);
		TestFalse(TEXT("**not evaded by a player who evades every evadable blow**"), Seen[0].bEvaded);
	}
	TestEqual(TEXT("**a Soulfall burst that lands owes one shard: its notice names the boss**"), Grave->PendingShards(), 1);

	// ITS GROUND IS AN OPEN GRAVE, AND A HEADSTONE IS A HEADSTONE.
	const TArray<ACataclysmGroundZone*> Ground = Grave->LastSoulfallGround();
	const ACataclysmGroundZone* Fire = Ground.IsEmpty() ? nullptr : Ground[0];
	TestTrue(TEXT("set-up: it left open-grave ground"), Fire != nullptr);
	TestTrue(TEXT("**no shard lands on Soulfall's ground**"),
			 Fire && Grave->IsShardLandingBlocked(Fire->GetActorLocation()));
	TActorIterator<ACataclysmHeadstoneCharacter> Stone(World);
	TestTrue(TEXT("**nor on a headstone**"), Stone && Grave->IsShardLandingBlocked((*Stone)->GetActorLocation()));
	Grave->KnockOutPendingShards();
	const TArray<Shard_t*> Out = ShardsOf(Grave);
	TestEqual(TEXT("**the shard is knocked out**"), Out.Num(), 1);
	const bool bClear = Out.Num() == 1 && !Grave->IsShardLandingBlocked(Out[0]->GetLanding());
	TestTrue(TEXT("**and lands off the ground it burns**"), bClear);
	AddInfo(FString::Printf(TEXT("SOUL SHARD SOULFALL: burst %.0f to %.0f, owed %d, shards %d, clear %d"),
							Before, After, Out.Num(), Out.Num(), bClear ? 1 : 0));
	return true;
}

/**
 * A SOUL SHARD'S LIFE: its arc rises 1.5 m and lands in 0.4 s; it lies 3 s with its ring under it; then it flies to the
 * boss at 10 m a second and becomes a Soul, two to three. One reaching a boss that holds four adds nothing. Prints
 * "SOUL SHARD FLIGHT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSoulShardFlightTest,
	"Cataclysm.BossFloor.ASoulShardLiesThreeSecondsThenFliesToTheBossAtTenMetresASecondAndBecomesASoul",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSoulShardFlightTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSoulShardTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Scene.Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	const FVector Bier = BierOf(Scene.Mode);
	PutAt(Grave, Bier);
	const FVector From = FVector(Bier.X + 2000.0, Bier.Y, Player.Character->GetActorLocation().Z);
	const FVector Landing = FVector(Bier.X + 1400.0, Bier.Y, From.Z);
	Shard_t* Shard = Shard_t::KnockOut(Grave, From, Landing);
	if (!TestNotNull(TEXT("set-up: a shard"), Shard))
	{
		return false;
	}

	// THE ARC.
	Shard->Step(0.2f);
	const float RoseCm = static_cast<float>(Shard->GetActorLocation().Z - From.Z);
	TestEqual(TEXT("**half way through its arc it is 1.5 m up**"), RoseCm, 150.0f, 1.0f);
	TestEqual(TEXT("**still arcing**"), static_cast<int32>(Shard->GetStage()), static_cast<int32>(Stage::Arcing));
	Shard->Step(0.21f);
	TestEqual(TEXT("**landed by 0.41 s, lying**"), static_cast<int32>(Shard->GetStage()), static_cast<int32>(Stage::Lying));
	TestTrue(TEXT("**where it was to land**"), Shard->GetActorLocation().Equals(Landing, 1.0));
	TestNotNull(TEXT("**with its 1.5 m ring under it**"), Shard->GetRing());

	// LYING 3 S.
	Shard->Step(2.9f);
	TestEqual(TEXT("**still lying at 2.9 s**"), static_cast<int32>(Shard->GetStage()), static_cast<int32>(Stage::Lying));
	Shard->Step(0.11f);
	TestEqual(TEXT("**flying after 3 s**"), static_cast<int32>(Shard->GetStage()), static_cast<int32>(Stage::Flying));
	TestNull(TEXT("**and its ring is gone**"), Shard->GetRing());

	// THE FLIGHT: 14 M AT 10 M A SECOND, ARRIVING WITHIN HALF A METRE.
	const float FlyFrom = FVector::Dist2D(Shard->GetActorLocation(), Grave->GetActorLocation());
	int32 Steps = 0;
	while (IsValid(Shard) && Steps < 13)
	{
		Shard->Step(0.1f);
		++Steps;
	}
	const bool bFlyingAt13 = IsValid(Shard);
	const float LeftAt13 = bFlyingAt13 ? static_cast<float>(FVector::Dist2D(Shard->GetActorLocation(), Grave->GetActorLocation())) : -1.0f;
	TestTrue(TEXT("**still flying after 1.3 s**"), bFlyingAt13);
	TestEqual(TEXT("**1 m short of the boss: 10 m a second**"), LeftAt13, 100.0f, 1.0f);
	TestEqual(TEXT("**the boss still holds two Souls**"), Grave->SoulsHeld(), 2);
	if (bFlyingAt13)
	{
		Shard->Step(0.1f);
	}
	TestFalse(TEXT("**at 1.4 s it reaches the boss and is gone**"), IsValid(Shard));
	TestEqual(TEXT("**and the boss holds three Souls**"), Grave->SoulsHeld(), 3);

	// ONE REACHING A BOSS THAT HOLDS FOUR ADDS NOTHING.
	Grave->SetSouls(4);
	Shard_t* Another = Shard_t::KnockOut(Grave, From, Landing);
	Another->Step(0.41f);
	Another->Step(3.01f);
	for (int32 Frame = 0; Frame < 30 && IsValid(Another); ++Frame)
	{
		Another->Step(0.1f);
	}
	TestFalse(TEXT("**a shard reaching a boss with four Souls is gone**"), IsValid(Another));
	TestEqual(TEXT("**and adds nothing: four**"), Grave->SoulsHeld(), 4);
	AddInfo(FString::Printf(TEXT("SOUL SHARD FLIGHT: arc 1.5 m up at 0.2 s (%.1f cm), lying at 0.41 s, flying at 3.0 s, "
								 "%.0f cm to fly, %.0f cm left at 1.3 s, Souls 2 to 3; at four, four"),
							RoseCm, FlyFrom, LeftAt13));
	return true;
}

/**
 * THE PLAYER TAKES A SHARD BACK by coming within 1.5 m of it along the floor, lying or flying, and the boss gains no
 * Soul; 1.6 m away it is not taken, nor while it is still arcing. Prints "SOUL SHARD TAKEN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSoulShardTakenTest,
	"Cataclysm.BossFloor.ThePlayerTakesASoulShardBackWithinOneAndAHalfMetresLyingOrFlying",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSoulShardTakenTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSoulShardTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Scene.Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	const FVector Bier = BierOf(Scene.Mode);
	PutAt(Grave, Bier);
	ACataclysmPlayerCharacter* Target = Player.Character;
	const FVector From = FVector(Bier.X + 2000.0, Bier.Y, Target->GetActorLocation().Z);
	const FVector Landing = FVector(Bier.X + 1400.0, Bier.Y, From.Z);

	// ARCING: NOT TAKEN, EVEN STANDING UNDER IT.
	Shard_t* Lying = Shard_t::KnockOut(Grave, From, Landing);
	PutAt(Target, Lying->GetActorLocation());
	TestEqual(TEXT("**not taken while it arcs**"), Shard_t::TakeShardsNear(Target), 0);

	// LYING: NOT AT 1.6 M, TAKEN AT 1.4 M.
	Lying->Step(0.41f);
	PutAt(Target, Landing + FVector(160.0, 0.0, 0.0));
	TestEqual(TEXT("**CONTROL: not taken 1.6 m away**"), Shard_t::TakeShardsNear(Target), 0);
	TestTrue(TEXT("and still there"), IsValid(Lying));
	PutAt(Target, Landing + FVector(140.0, 0.0, 0.0));
	TestEqual(TEXT("**taken lying, 1.4 m away**"), Shard_t::TakeShardsNear(Target), 1);
	TestFalse(TEXT("**and gone**"), IsValid(Lying));

	// FLYING: TAKEN 1 M AWAY.
	Shard_t* Flying = Shard_t::KnockOut(Grave, From, Landing);
	Flying->Step(0.41f);
	Flying->Step(3.01f);
	Flying->Step(0.1f);
	const bool bWasFlying = IsValid(Flying) && Flying->GetStage() == Stage::Flying;
	TestTrue(TEXT("set-up: it flies"), bWasFlying);
	PutAt(Target, Flying->GetActorLocation() + FVector(0.0, 100.0, 0.0));
	TestEqual(TEXT("**taken flying, 1 m away**"), Shard_t::TakeShardsNear(Target), 1);
	TestFalse(TEXT("**and gone**"), IsValid(Flying));
	TestEqual(TEXT("**the boss gained no Soul from either**"), Grave->SoulsHeld(), 2);
	AddInfo(FString::Printf(TEXT("SOUL SHARD TAKEN: arcing 0, lying at 1.6 m 0, at 1.4 m 1, flying %d at 1 m 1, Souls %d"),
							bWasFlying ? 1 : 0, Grave->SoulsHeld()));
	return true;
}

/**
 * THE BOSS'S DEATH DESTROYS ITS SOUL SHARDS, and so does clearing the floor, at once and before any shard steps. Prints
 * "SOUL SHARD CLEARED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSoulShardClearedTest,
	"Cataclysm.BossFloor.TheDeathBosssDeathAndAClearedFloorDestroyEverySoulShard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSoulShardClearedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSoulShardTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});

	FString Seen;
	for (const bool bByDeath : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a test world was created"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FBossFloorPlayer Player(World);
		const FBossFloorScene Scene = MakeBossFloorScene(World);
		if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
			|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
		{
			return false;
		}
		ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Scene.Mode);
		if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
		{
			return false;
		}
		HoldTheBossAt(Grave, 1.0f);
		const FVector Bier = BierOf(Scene.Mode);
		const FVector From = FVector(Bier.X + 2000.0, Bier.Y, Player.Character->GetActorLocation().Z);
		Shard_t* Lying = Shard_t::KnockOut(Grave, From, From - FVector(600.0, 0.0, 0.0));
		Shard_t* Arcing = Shard_t::KnockOut(Grave, From, From - FVector(600.0, 0.0, 0.0));
		Lying->Step(0.41f);
		if (!TestEqual(TEXT("set-up: two shards"), ShardsOf(Grave).Num(), 2))
		{
			return false;
		}
		if (bByDeath)
		{
			Kill(Player.Character, Grave);
			TestTrue(TEXT("set-up: the boss is dead"), UCataclysmSkillEffects::IsDead(Grave));
			TestFalse(TEXT("**its death destroys a lying shard**"), IsValid(Lying));
			TestFalse(TEXT("**and an arcing one**"), IsValid(Arcing));
			Seen += FString::Printf(TEXT("death: lying %d arcing %d"), IsValid(Lying) ? 1 : 0, IsValid(Arcing) ? 1 : 0);
		}
		else
		{
			UCataclysmFloorContents::ClearTheFloor(*World);
			TestFalse(TEXT("**clearing the floor destroys a lying shard**"), IsValid(Lying));
			TestFalse(TEXT("**and an arcing one**"), IsValid(Arcing));
			Seen += FString::Printf(TEXT("; cleared: lying %d arcing %d"), IsValid(Lying) ? 1 : 0,
									IsValid(Arcing) ? 1 : 0);
		}
	}
	AddInfo(TEXT("SOUL SHARD CLEARED: ") + Seen);
	return true;
}

// --------------------------------------------------------------------------
// The Death arena's open graves, and the Risen's glow and climb. Slice 3c of the Death boss.
// --------------------------------------------------------------------------

#include "AbilitySystem/CataclysmGroundZone.h"
#include "Dungeon/CataclysmFloorContents.h"

namespace CataclysmOpenGraveTest
{
	using namespace CataclysmSoulShardTest;

	/** The headstones whose graves are open now. */
	TArray<int32> OpenAt(const ACataclysmDungeonGameMode* Mode)
	{
		TArray<int32> Out;
		const TArray<ACataclysmGroundZone*> Graves = Mode->OpenGravesNow();
		for (int32 Index = 0; Index < Graves.Num(); ++Index)
		{
			if (Graves[Index])
			{
				Out.Add(Index);
			}
		}
		return Out;
	}

	/** The graves glowing now. */
	int32 GlowingNow(const ACataclysmDungeonGameMode* Mode)
	{
		int32 Out = 0;
		for (const float Glow : Mode->GraveGlowSecondsNow())
		{
			Out += Glow >= 0.0f ? 1 : 0;
		}
		return Out;
	}

	/** Where headstone `Index`'s grave lies in the world, at the bier's height. */
	FVector GraveCentre(const ACataclysmDungeonGameMode* Mode, int32 Index)
	{
		const FVector2D Place = FCataclysmGraveRisen::GravePlace(Index);
		return BierOf(Mode) + FVector(Place.X, Place.Y, 0.0);
	}
}

/**
 * EACH ACTIVE HEADSTONE OPENS A GRAVE 3 M IN RADIUS at its grave place, and no inactive one does; breaking the headstone
 * closes its grave; the boss's death closes every grave, and so does clearing the floor (G10). Prints "OPEN GRAVES
 * OPENED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorOpenGravesTest,
	"Cataclysm.BossFloor.TheDeathArenasActiveHeadstonesOpenAGraveThreeMetresInRadiusThatBreakingItOrTheBossesDeathCloses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorOpenGravesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmOpenGraveTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});

	FString Seen;
	for (const bool bByDeath : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a test world was created"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FBossFloorPlayer Player(World);
		const FBossFloorScene Scene = MakeBossFloorScene(World);
		if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
			|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
		{
			return false;
		}
		ACataclysmDungeonGameMode* Mode = Scene.Mode;
		ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
		if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
		{
			return false;
		}
		TestEqual(TEXT("**no grave is open before the first beat**"), OpenAt(Mode).Num(), 0);
		HoldTheBossAt(Grave, 1.0f);
		Beat(Mode);
		const TArray<int32> Active = InState(Mode, ECataclysmHeadstoneState::Active);
		const TArray<int32> Open = OpenAt(Mode);
		if (!TestEqual(TEXT("set-up: two active"), Active.Num(), 2))
		{
			return false;
		}
		TestTrue(TEXT("**the two active headstones' graves are open, and no other**"), Open == Active);

		// 3 M ABOUT ITS GRAVE PLACE.
		ACataclysmGroundZone* First = Mode->OpenGravesNow()[Active[0]];
		const float Radius = First ? First->RadiusCm : 0.0f;
		const FVector Centre = GraveCentre(Mode, Active[0]);
		const FVector Out = (Centre - BierOf(Mode)).GetSafeNormal2D();
		TestEqual(TEXT("**3 m in radius**"), Radius, 300.0f);
		TestTrue(TEXT("**A GRAVE LIES OPEN IN IT, its long side toward the headstone**"),
				 First && First->GetHurtingFloor() && First->GetHurtingFloor()->GetKind() == ECataclysmFloorKind::Grave
					 && FMath::Abs(FVector::DotProduct(First->GetActorForwardVector(), Out)) > 0.999);
		TestTrue(TEXT("**centred on its grave place**"),
				 First && FVector::Dist2D(First->GetActorLocation(), Centre) < 1.0);
		TestTrue(TEXT("**covering 2.9 m out**"), First && First->Covers(Centre + Out * 290.0));
		TestFalse(TEXT("**and not 3.1 m out**"), First && First->Covers(Centre + Out * 310.0));
		TestEqual(TEXT("**the boss's**"), First ? First->GetOwner() : nullptr, static_cast<AActor*>(Grave));

		// BREAKING THE HEADSTONE CLOSES ITS GRAVE, AND ONLY ITS GRAVE.
		Break(Player.Character, Mode->HeadstonesNow()[Active[0]]);
		Beat(Mode);
		TestTrue(TEXT("**breaking a headstone closes its grave**"), !IsValid(First) && !Mode->OpenGravesNow()[Active[0]]);
		ACataclysmGroundZone* Second = Mode->OpenGravesNow()[Active[1]];
		TestNotNull(TEXT("**and leaves the other open**"), Second);

		if (bByDeath)
		{
			Kill(Player.Character, Grave);
			TestTrue(TEXT("set-up: the boss is dead"), UCataclysmSkillEffects::IsDead(Grave));
			Beat(Mode);
			TestFalse(TEXT("**the boss's death closes every grave**"), IsValid(Second));
			TestEqual(TEXT("**none open**"), OpenAt(Mode).Num(), 0);
			Seen += FString::Printf(TEXT("active %d, open %d, radius %.0f; broken closed %d; death left %d open"),
									Active.Num(), Open.Num(), Radius, IsValid(First) ? 0 : 1,
									OpenAt(Mode).Num());
		}
		else
		{
			UCataclysmFloorContents::ClearTheFloor(*World);
			TestFalse(TEXT("**clearing the floor closes every grave**"), IsValid(Second));
			Seen += FString::Printf(TEXT("; cleared: the open grave %s"), IsValid(Second) ? TEXT("stands") : TEXT("gone"));
		}
	}
	AddInfo(TEXT("OPEN GRAVES OPENED: ") + Seen);
	return true;
}

/**
 * AN OPEN GRAVE DEALS 40% OF THE BOSS'S HIT EACH SECOND to the player standing in it, priced when it opens from the boss's
 * weapon damage (G3), AS DAMAGE OVER TIME, which under the Soul shards' ruling knocks out no shard; it never hurts a Risen
 * (G4). The run prints what one second SENT beside the boss's weapon damage times 0.40, so whether the boss's own stat
 * modifiers reach a grave is read, not assumed (ruled 2026-12-10: reported, not changed). Prints "OPEN GRAVE DAMAGE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorOpenGraveDamageTest,
	"Cataclysm.BossFloor.AnOpenGraveDealsFortyPercentOfTheBosssHitASecondAsDamageOverTimeAndNeverToARisen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorOpenGraveDamageTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmOpenGraveTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beats(Mode, 1 + BeatsToTheFirst);
	ClimbOut(Mode);
	const TArray<int32> Active = InState(Mode, ECataclysmHeadstoneState::Active);
	const TArray<ACataclysmGraveRisenCharacter*> Risen = Mode->GraveRisenStanding();
	ACataclysmGroundZone* Open = Active.Num() > 0 ? Mode->OpenGravesNow()[Active[0]] : nullptr;
	if (!TestNotNull(TEXT("set-up: an open grave"), Open) || !TestTrue(TEXT("set-up: a Risen"), Risen.Num() >= 1))
	{
		return false;
	}

	// PRICED FROM THE BOSS'S WEAPON DAMAGE, 40%.
	const float Weapon = UCataclysmSkillEffects::WeaponDamageOf(UCataclysmTargeting::AbilitySystemOf(Grave));
	const float Expected = Weapon * 0.40f;
	TestTrue(TEXT("set-up: the boss has weapon damage"), Weapon > 0.0f);
	TestEqual(TEXT("**a grave deals 40% of the boss's weapon damage each second**"), Open->DamagePerTick, Expected,
			  0.01f);

	// ONE SECOND OF IT ON THE PLAYER: ANNOUNCED AS THE BOSS'S, DAMAGE OVER TIME.
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	Target->SetActorLocation(FVector(Open->GetActorLocation().X, Open->GetActorLocation().Y,
									 Target->GetActorLocation().Z));
	TArray<FCataclysmHitNotice> OnThePlayer;
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	const FDelegateHandle Listening = Events
		? Events->OnHit.AddLambda([&OnThePlayer, Target](const FCataclysmHitNotice& Notice)
		{
			if (Notice.Target == Target)
			{
				OnThePlayer.Add(Notice);
			}
		})
		: FDelegateHandle();
	const float Before = PoolOf(Target);
	Open->Sweep();
	const float After = PoolOf(Target);
	if (Events)
	{
		Events->OnHit.Remove(Listening);
	}
	TestTrue(FString::Printf(TEXT("**the player standing in it is hurt: %.1f to %.1f**"), Before, After), After < Before);
	if (!TestEqual(TEXT("**one hit announced on the player**"), OnThePlayer.Num(), 1))
	{
		return false;
	}
	const FCataclysmHitNotice& Notice = OnThePlayer[0];
	TestEqual(TEXT("**the boss's**"), Notice.Attacker, static_cast<AActor*>(Grave));
	TestTrue(TEXT("**as damage over time, so it knocks out no Soul shard**"), Notice.bDamageOverTime);

	// NEVER A RISEN.
	ACataclysmGraveRisenCharacter* One = Risen[0];
	One->SetActorLocation(FVector(Open->GetActorLocation().X, Open->GetActorLocation().Y, One->GetActorLocation().Z));
	const float RisenBefore = HealthOf(One, UCataclysmVitalAttributeSet::GetHealthAttribute());
	Open->Sweep();
	const float RisenAfter = HealthOf(One, UCataclysmVitalAttributeSet::GetHealthAttribute());
	TestEqual(TEXT("**a Risen standing in it is not hurt**"), RisenAfter, RisenBefore, 0.01f);
	AddInfo(FString::Printf(TEXT("OPEN GRAVE DAMAGE: weapon %.2f x 0.40 = %.2f, priced %.2f, one second sent %.2f, landed "
								 "%.2f, pool %.1f to %.1f, over time %d, the boss's %d; Risen %.1f to %.1f"),
							Weapon, Expected, Open->DamagePerTick, Notice.Sent, Notice.Landed, Before, After,
							Notice.bDamageOverTime ? 1 : 0, Notice.Attacker == Grave ? 1 : 0, RisenBefore, RisenAfter));
	return true;
}

/**
 * A GRAVE GLOWS FOR 1 S WHEN ITS HEADSTONE'S CLOCK COMES DUE, a 1 m marker circle at its centre, and no Risen comes out
 * until the glow ends (G2, G5). Then a Risen CLIMBS OUT OVER 1.5 S: 1.8 m below where it will stand, doing nothing hostile,
 * open to blows; the world's own frames raise it and the engine does not push it out of the floor (G6, tested first);
 * then it stands and walks. The Harvest drawing a climbing Risen ends its climb (G9). Prints "OPEN GRAVE CLIMB".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorOpenGraveClimbTest,
	"Cataclysm.BossFloor.AGraveGlowsOneSecondThenItsRisenClimbsOutOneAndAHalfSecondsDoingNothingHostileAndCanBeStruck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorOpenGraveClimbTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmOpenGraveTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	const TArray<int32> Active = InState(Mode, ECataclysmHeadstoneState::Active);
	if (!TestEqual(TEXT("set-up: two active"), Active.Num(), 2))
	{
		return false;
	}

	// THE GLOW: AT 4 S, FOR 1 S, AND NO RISEN UNTIL IT ENDS.
	Beats(Mode, BeatsToTheGlow);
	TestEqual(TEXT("**at 4 s both graves glow**"), GlowingNow(Mode), 2);
	const ACataclysmTelegraphMarker* Glow = Mode->GraveGlowOf(Active[0]);
	TestNotNull(TEXT("**with a marker drawing it**"), Glow);
	TestTrue(TEXT("**at the grave's centre**"),
			 Glow && FVector::Dist2D(Glow->GetActorLocation(), GraveCentre(Mode, Active[0])) < 1.0);
	TestEqual(TEXT("**and no Risen yet**"), Mode->GraveRisenStanding().Num(), 0);
	Beats(Mode, BeatsOfTheGlow - 1);
	TestEqual(TEXT("**none after 0.75 s of glow**"), Mode->GraveRisenStanding().Num(), 0);
	TestEqual(TEXT("still glowing"), GlowingNow(Mode), 2);
	Beat(Mode);
	const TArray<ACataclysmGraveRisenCharacter*> Risen = Mode->GraveRisenStanding();
	if (!TestEqual(TEXT("**after 1 s of glow, a Risen from each grave**"), Risen.Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("**and the glows are over**"), GlowingNow(Mode), 0);
	TestNull(TEXT("**their markers gone**"), Mode->GraveGlowOf(Active[0]));

	// THE CLIMB: 1.8 M DOWN, NOTHING HOSTILE, OPEN TO BLOWS.
	ACataclysmGraveRisenCharacter* One = Risen[0];
	const double StandZ = One->LocationToSave().Z;
	const double Down = StandZ - One->GetActorLocation().Z;
	TestTrue(TEXT("**it is climbing**"), One->IsClimbing());
	TestEqual(TEXT("**from 1.8 m below where it will stand**"), Down, 180.0, 0.5);
	TestTrue(TEXT("**doing nothing hostile**"), One->TakesNoHostileAction());
	One->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
	const float Whole = HealthOf(One, UCataclysmVitalAttributeSet::GetHealthAttribute());
	UCataclysmSkillEffects::ApplyHit(Player.Character, One, 1.0f);
	const float Struck = HealthOf(One, UCataclysmVitalAttributeSet::GetHealthAttribute());
	TestTrue(FString::Printf(TEXT("**and can be struck while it climbs: %.1f to %.1f**"), Whole, Struck), Struck < Whole);

	// G6, FIRST: THE WORLD'S OWN FRAMES, HALF A SECOND OF THEM, RAISE IT 0.6 M, AND NOTHING PUSHES IT OUT OF THE FLOOR.
	// `GFrameCounter` FIRST, as `CataclysmResumeHoldTests.cpp`'s `TickHeldWorld` does: the engine ticks an actor at most
	// once a frame number, so without it 30 world ticks gave the Risen one (the window of 2026-12-10).
	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		++GFrameCounter;
		World->Tick(LEVELTICK_All, 1.0f / 60.0f);
	}
	const double DownAfterHalf = StandZ - One->GetActorLocation().Z;
	TestEqual(TEXT("**half a second of the world's frames: 0.5 s climbed**"), One->ClimbedSeconds(), 0.5f, 0.02f);
	TestEqual(TEXT("**1.2 m below, not pushed out of the floor**"), DownAfterHalf, 120.0, 3.0);
	TestTrue(TEXT("**still climbing**"), One->IsClimbing());

	// THE REST OF IT: STANDING, WALKING, AND HOSTILE.
	One->StepTheClimb(1.0f);
	TestFalse(TEXT("**at 1.5 s it has climbed out**"), One->IsClimbing());
	// WHERE IT WILL STAND, OR UP TO THE ENGINE'S FLOOR GAP ABOVE IT: walking again, its movement keeps its capsule between
	// `MIN_FLOOR_DIST` and `MAX_FLOOR_DIST` above the floor, and the window of 2026-12-10 measured it 2.4 cm up.
	const double Above = One->GetActorLocation().Z - StandZ;
	TestTrue(FString::Printf(TEXT("**standing where it will stand: %.2f cm above it**"), Above),
			 Above >= -1.0 && Above <= UCharacterMovementComponent::MAX_FLOOR_DIST + 0.5);
	TestEqual(TEXT("**walking**"), static_cast<int32>(One->GetCharacterMovement()->MovementMode),
			  static_cast<int32>(MOVE_Walking));
	TestFalse(TEXT("**and no longer held from hostile action**"), One->TakesNoHostileAction());

	// G9: THE HARVEST DRAWING A RISEN STILL CLIMBING ENDS ITS CLIMB.
	ACataclysmGraveRisenCharacter* Other = Risen[1];
	const bool bOtherClimbing = Other->IsClimbing();
	const double OtherStandZ = Other->LocationToSave().Z;
	const float Runs = ACataclysmGraveGatekeeperCharacter::RunSecondsFor(
		FVector::Dist2D(Grave->GetActorLocation(), Grave->TheBier()), Grave->StandsUpright());
	Grave->BeginTheHarvest();
	Pass(World, Grave, Runs + 0.3f);
	TestTrue(TEXT("set-up: the other was still climbing"), bOtherClimbing);
	TestTrue(TEXT("**the Harvest draws it**"), Other->bDrawnToTheBier);
	TestFalse(TEXT("**and its climb is over**"), Other->IsClimbing());
	const double OtherAbove = Other->GetActorLocation().Z - OtherStandZ;
	TestTrue(FString::Printf(TEXT("**drawn along the ground, at its standing height: %.2f cm above it**"), OtherAbove),
			 OtherAbove >= -1.0 && OtherAbove <= UCharacterMovementComponent::MAX_FLOOR_DIST + 0.5);
	AddInfo(FString::Printf(TEXT("OPEN GRAVE CLIMB: glowing 2 at 4 s, 0 Risen after 0.75 s, 2 at 1 s; %.1f cm down, "
								 "struck %.1f to %.1f; world frames 0.5 s: %.2f s climbed, %.1f cm down; standing %d; "
								 "the Harvest drew the other, climbing %d"),
							Down, Whole, Struck, One->ClimbedSeconds(), DownAfterHalf, One->IsClimbing() ? 0 : 1,
							Other->IsClimbing() ? 1 : 0));
	return true;
}

/**
 * A HEADSTONE BROKEN WHILE ITS GRAVE GLOWS STOPS THE GLOW, AND NO RISEN COMES FROM IT (G8); the other grave's Risen comes
 * out on time. Prints "OPEN GRAVE BROKEN GLOWING".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorOpenGraveBrokenGlowingTest,
	"Cataclysm.BossFloor.AHeadstoneBrokenWhileItsGraveGlowsStopsTheGlowAndRaisesNoRisen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorOpenGraveBrokenGlowingTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmOpenGraveTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	const TArray<int32> Active = InState(Mode, ECataclysmHeadstoneState::Active);
	Beats(Mode, BeatsToTheGlow);
	if (!TestEqual(TEXT("set-up: two active"), Active.Num(), 2)
		|| !TestEqual(TEXT("set-up: both graves glow"), GlowingNow(Mode), 2))
	{
		return false;
	}
	Break(Player.Character, Mode->HeadstonesNow()[Active[0]]);
	Beat(Mode);
	TestEqual(TEXT("**breaking it stops its glow**"), Mode->GraveGlowSecondsNow()[Active[0]], FCataclysmGraveRisen::NotCounting);
	TestNull(TEXT("**and its marker**"), Mode->GraveGlowOf(Active[0]));
	TestTrue(TEXT("**the other still glows**"), Mode->GraveGlowSecondsNow()[Active[1]] >= 0.0f);
	Beats(Mode, BeatsOfTheGlow);
	const TArray<ACataclysmGraveRisenCharacter*> Risen = Mode->GraveRisenStanding();
	int32 AtTheBroken = 0;
	for (const ACataclysmGraveRisenCharacter* One : Risen)
	{
		AtTheBroken += FVector::Dist2D(One->GetActorLocation(), GraveCentre(Mode, Active[0])) < 60.0 ? 1 : 0;
	}
	TestEqual(TEXT("**one Risen, from the other grave**"), Risen.Num(), 1);
	TestEqual(TEXT("**none from the broken headstone's**"), AtTheBroken, 0);
	AddInfo(FString::Printf(TEXT("OPEN GRAVE BROKEN GLOWING: glow %.2f after the break, %d Risen, %d at the broken grave"),
							Mode->GraveGlowSecondsNow()[Active[0]], Risen.Num(), AtTheBroken));
	return true;
}

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "HAL/IConsoleManager.h"

/** The Death boss's own Dread Cleave and Soulfall: slice 3d, `FCataclysmDeathBossAttacks`. */
namespace CataclysmDeathAttacksTest
{
	using namespace CataclysmSoulShardTest;

	/** Pins one console variable at the console's priority until it goes out of scope. */
	struct FPinned
	{
		FPinned(const TCHAR* Name, float Value)
			: Variable(IConsoleManager::Get().FindConsoleVariable(Name))
		{
			if (Variable)
			{
				Previous = Variable->GetFloat();
				Variable->Set(Value, ECVF_SetByConsole);
			}
		}
		~FPinned()
		{
			if (Variable)
			{
				Variable->Set(Previous, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
		float Previous = -1.0f;
	};

	/** What one Dread Cleave aimed at `Target` takes from them, with `Boss` at `From` facing along +X. */
	float CleaveAt(ACataclysmGraveGatekeeperCharacter* Boss, ACataclysmPlayerCharacter* Target, const FVector& From,
				   const FVector& Offset)
	{
		PutAt(Boss, From);
		Boss->SetActorRotation(FRotator::ZeroRotator);
		PutAt(Target, From + Offset);
		const float Before = PoolOf(Target);
		Boss->UseEnemyAbility(ACataclysmGatekeeperCharacter::DreadCleaveAbility, Target,
							  ACataclysmEnemyController::FloorUnder(Boss, From + FVector(100.0, 0.0, 0.0)));
		return Before - PoolOf(Target);
	}

	/**
	 * Winds `Index` up as the boss's brain does and moves the clock on in hundredths until the movement begins: how many
	 * seconds before the blow that is, or -1 when it never began. The wind-up is then dropped.
	 */
	float BeginsBeforeTheBlow(UWorld* World, ACataclysmGraveGatekeeperCharacter* Boss, AActor* Target, int32 Index,
							  float WarningSeconds)
	{
		ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Boss->GetController());
		if (!Brain)
		{
			return -1.0f;
		}
		Brain->WindingUpAbility = Index;
		Brain->WindUpAimedAt = ACataclysmEnemyController::FloorUnder(Boss, Target->GetActorLocation());
		Brain->WindUpLandsAt = static_cast<float>(World->GetTimeSeconds()) + WarningSeconds;
		Boss->BeginEnemyAbilityWindUp(Index, Target);
		float Before = -1.0f;
		for (float Ran = 0.0f; Ran < WarningSeconds && Before < 0.0f; Ran += 0.01f)
		{
			if (Boss->PendingWindUpAbility == INDEX_NONE)
			{
				Before = WarningSeconds - Ran;
				break;
			}
			World->TimeSeconds += 0.01;
			Boss->StartPendingWindUpClip();
		}
		Brain->WindingUpAbility = INDEX_NONE;
		return Before;
	}
}

/**
 * THE DEATH BOSS'S DREAD CLEAVE IS A HALF CIRCLE 4.7 M OUT, STRUCK WHERE ITS WIND-UP WAS AIMED (rows 1, D3). Its reach is
 * measured to a body's centre and its angle to the body's edge, as every cone search's: a player whose centre is 4.6 m in
 * front is struck and one at 4.8 m is not; one 4 m to the side and 0.5 m ahead is struck, which a 120 degree sweep would
 * not; one 1 m behind is not. TURNED ROUND AFTER ITS WIND-UP BEGAN, it still strikes the ground its marker showed. A
 * strike owes a shard. Its clip waits 0.573 s and plays at its made speed. Prints "DEATH CLEAVE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorDeathCleaveTest,
	"Cataclysm.BossFloor.TheDeathBosssDreadCleaveStrikesAHalfCircleFourPointSevenMetresOutWhereItsWindUpWasAimed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorDeathCleaveTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDeathAttacksTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinned NeverCritical(TEXT("Cataclysm.CritRoll"), 100.0f);
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector From = BierOf(Mode) + FVector(500.0, 0.0, 0.0);

	const float AtFourSix = CleaveAt(Grave, Target, From, FVector(460.0, 0.0, 0.0));
	TestTrue(FString::Printf(TEXT("**a player 4.6 m in front is struck, for %.0f**"), AtFourSix), AtFourSix > 0.0f);
	TestEqual(TEXT("**and owes a shard**"), Grave->PendingShards(), 1);
	Grave->KnockOutPendingShards();
	const float AtFourEight = CleaveAt(Grave, Target, From, FVector(480.0, 0.0, 0.0));
	TestEqual(TEXT("**a player 4.8 m in front is not**"), AtFourEight, 0.0f);
	const float Beside = CleaveAt(Grave, Target, From, FVector(50.0, 400.0, 0.0));
	TestTrue(FString::Printf(TEXT("**a player 4 m to the side and 0.5 m ahead is struck: a half circle, for %.0f**"), Beside),
			 Beside > 0.0f);
	const float Behind = CleaveAt(Grave, Target, From, FVector(-100.0, 0.0, 0.0));
	TestEqual(TEXT("**a player 1 m behind is not**"), Behind, 0.0f);

	// TURNED ROUND AFTER ITS WIND-UP BEGAN: THE BLOW STILL FALLS WHERE THE MARKER WAS DRAWN.
	PutAt(Grave, From);
	Grave->SetActorRotation(FRotator::ZeroRotator);
	PutAt(Target, From + FVector(300.0, 0.0, 0.0));
	const FVector Aim = ACataclysmEnemyController::FloorUnder(Grave, Target->GetActorLocation());
	Grave->BeginEnemyAbilityWindUp(Grave_t::DreadCleaveAbility, Target);
	Grave->SetActorRotation(FRotator(0.0, 180.0, 0.0));
	const float TurnedBefore = PoolOf(Target);
	Grave->UseEnemyAbility(Grave_t::DreadCleaveAbility, Target, Aim);
	const float Turned = TurnedBefore - PoolOf(Target);
	TestTrue(FString::Printf(TEXT("**turned round during its wind-up, it still strikes the player it aimed at, for %.0f**"),
							 Turned),
			 Turned > 0.0f);
	TestEqual(TEXT("**for the same blow**"), Turned, AtFourSix, AtFourSix * 0.005f);

	// ITS MOVEMENT: ITS ARM COMES DOWN AS THE BLOW LANDS, AND THE NEXT COMES FROM THE OTHER SIDE.
	using Moves = Grave_t::Moves;
	TestEqual(TEXT("**the arm comes down 1.5 s in, its warning's length**"), Moves::CreepSweepRight.BlowSeconds,
			  FCataclysmDeathBossAttacks::CleaveWarningSeconds);
	const float Begins = BeginsBeforeTheBlow(World, Grave, Target, Grave_t::DreadCleaveAbility,
											 FCataclysmDeathBossAttacks::CleaveWarningSeconds);
	const Grave_t::FMove* One = Grave->LastMove();
	if (TestTrue(TEXT("**it sweeps**"), One == &Moves::CreepSweepRight || One == &Moves::CreepSweepLeft))
	{
		TestEqual(TEXT("**its movement begins its own length before the blow**"), Begins, Grave->BlowOf(*One), 0.015f);
	}
	BeginsBeforeTheBlow(World, Grave, Target, Grave_t::DreadCleaveAbility, FCataclysmDeathBossAttacks::CleaveWarningSeconds);
	TestTrue(TEXT("**and the next sweep comes from the other side**"),
			 Grave->LastMove() != One
				 && (Grave->LastMove() == &Moves::CreepSweepRight || Grave->LastMove() == &Moves::CreepSweepLeft));
	AddInfo(FString::Printf(TEXT("DEATH CLEAVE: 4.6 m %.0f, 4.8 m %.0f, beside %.0f, behind %.0f, turned %.0f; "
								 "begins %.3f s before the blow"),
							AtFourSix, AtFourEight, Beside, Behind, Turned, Begins));
	return true;
}

/**
 * THE DEATH BOSS'S SOULFALL (row 2): as its wind-up begins it fixes three circles of 3 m in a row on the player and draws
 * them; it strikes a player standing in one once, for the same 300% as its Dread Cleave, owing one shard; and it leaves
 * open-grave ground in each circle for 10 s at the open graves' 40% a second, which is not an open grave of the yard's.
 * A player who stepped 3.1 m forward out of the row is not struck. Its movement meets the blow.
 * Prints "DEATH SOULFALL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorDeathSoulfallTest,
	"Cataclysm.BossFloor.TheDeathBosssSoulfallStrikesThreeCirclesInARowOnThePlayerOnceAndLeavesTenSecondsOfGraveGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorDeathSoulfallTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDeathAttacksTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinned NeverCritical(TEXT("Cataclysm.CritRoll"), 100.0f);
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector Bier = BierOf(Mode);
	PutAt(Grave, Bier + FVector(1200.0, 0.0, 0.0));
	PutAt(Target, Bier + FVector(500.0, 0.0, 0.0));
	const int32 GravesBefore = Mode->OpenGravesNow().Num();

	// THE WIND-UP: THREE CIRCLES, FIXED AND DRAWN.
	Grave->BeginEnemyAbilityWindUp(Grave_t::SoulfallAbility, Target);
	const TArray<FVector> Row = Grave->SoulfallRow();
	const TArray<ACataclysmTelegraphMarker*> Marked = Grave->SoulfallMarkers();
	if (!TestEqual(TEXT("**its wind-up fixes three circles**"), Row.Num(), 3)
		|| !TestEqual(TEXT("**and draws three**"), Marked.Num(), 3))
	{
		return false;
	}
	TestEqual(TEXT("**the middle one on the player**"), FVector::Dist2D(Row[0], Target->GetActorLocation()), 0.0, 1.0);
	// THE OUTER TWO 6 M EACH WAY ACROSS THE LINE FROM THE BOSS, in either order: the rule says which is first, the design
	// does not. The window of 2026-12-10 found the first one on -Y.
	const FVector Left = Bier + FVector(500.0, 600.0, 0.0);
	const FVector Right = Bier + FVector(500.0, -600.0, 0.0);
	const double Outer = FMath::Min(FVector::Dist2D(Row[1], Left) + FVector::Dist2D(Row[2], Right),
									FVector::Dist2D(Row[1], Right) + FVector::Dist2D(Row[2], Left));
	TestEqual(TEXT("**the outer two 6 m each way across the line from the boss**"), Outer, 0.0, 1.0);
	for (const ACataclysmTelegraphMarker* Circle : Marked)
	{
		TestEqual(TEXT("**each drawn 3 m in radius**"), Circle->RadiusCm, 300.0f);
	}

	// THE BLOW: ONCE, 300%, ONE SHARD.
	const float Before = PoolOf(Target);
	Grave->StrikeWithSoulfall();
	const float Struck = Before - PoolOf(Target);
	TestTrue(FString::Printf(TEXT("**a player in the middle circle is struck, for %.0f**"), Struck), Struck > 0.0f);
	TestEqual(TEXT("**and owes one shard**"), Grave->PendingShards(), 1);
	TestEqual(TEXT("**its circles are taken away**"), Grave->SoulfallMarkers().Num(), 0);
	Grave->KnockOutPendingShards();

	// THE GROUND: THREE PATCHES, 10 S, 40% A SECOND, AND NOT THE YARD'S OPEN GRAVES.
	const TArray<ACataclysmGroundZone*> Ground = Grave->LastSoulfallGround();
	TestEqual(TEXT("**it leaves ground in each circle**"), Ground.Num(), 3);
	const float PerSecond =
		UCataclysmSkillEffects::WeaponDamageOf(UCataclysmTargeting::AbilitySystemOf(Grave)) * 0.40f;
	for (int32 Index = 0; Index < Ground.Num() && Index < Row.Num(); ++Index)
	{
		TestTrue(TEXT("**each covers its circle's centre**"), Ground[Index]->Covers(Row[Index]));
		TestEqual(TEXT("**for 10 s**"), Ground[Index]->GetLifeSpan(), 10.0f, 0.05f);
		TestEqual(TEXT("**at 40% of the boss's weapon damage a second**"), Ground[Index]->DamagePerTick, PerSecond,
				  PerSecond * 0.001f);
	}
	TestEqual(TEXT("**none of it is an open grave of the yard's, so it raises no Risen**"), Mode->OpenGravesNow().Num(),
			  GravesBefore);

	// A PLAYER WHO STEPS 3.1 M FORWARD OUT OF THE ROW IS NOT STRUCK.
	Grave->BeginEnemyAbilityWindUp(Grave_t::SoulfallAbility, Target);
	PutAt(Target, Target->GetActorLocation() + FVector(310.0, 0.0, 0.0));
	const float SteppedBefore = PoolOf(Target);
	Grave->StrikeWithSoulfall();
	const float Stepped = SteppedBefore - PoolOf(Target);
	TestEqual(TEXT("**a player who stepped 3.1 m forward is not struck**"), Stepped, 0.0f);
	TestEqual(TEXT("**and owes no shard**"), Grave->PendingShards(), 0);

	// THE SAME 300% AS ITS DREAD CLEAVE, ON THE SAME PLAYER.
	const float Cleave = CleaveAt(Grave, Target, Bier + FVector(-1500.0, 0.0, 0.0), FVector(200.0, 0.0, 0.0));
	TestEqual(TEXT("**its blow is the same 300% as its Dread Cleave's**"), Struck, Cleave, Cleave * 0.005f);

	const float Begins = BeginsBeforeTheBlow(World, Grave, Target, Grave_t::SoulfallAbility,
											 FCataclysmDeathBossAttacks::WarningSeconds);
	TestTrue(TEXT("**it throws what hangs on it**"), Grave->LastMove() == &Grave_t::Moves::UpThrow);
	TestEqual(TEXT("**its movement begins its own length before the blow**"), Begins, Grave->BlowOf(Grave_t::Moves::UpThrow),
			  0.015f);
	AddInfo(FString::Printf(TEXT("DEATH SOULFALL: row %s %s %s; struck %.0f, Cleave %.0f; ground %d at %.1f a second; "
								 "stepped out %.0f; begins %.3f s before the blow"),
							*Row[0].ToCompactString(), *Row[1].ToCompactString(), *Row[2].ToCompactString(), Struck,
							Cleave, Ground.Num(), PerSecond, Stepped, Begins));
	return true;
}

/**
 * THE DEATH BOSS'S SOULFALL GROUND IS MARKED ON THE FLOOR FOR AS LONG AS IT LASTS. The owner on 2026-12-12: "The burning
 * ground doesn't have a visual indicator. There's no effect in place showing that I shouldn't stand somewhere." Each of
 * the three patches its Soulfall leaves carries a circle of its own 3 m at its own centre, in the pale green of Death's creatures, with no
 * life span of its own, and the circle is gone when the patch is. Prints "DEATH SOULFALL GROUND MARKED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorDeathSoulfallGroundMarkedTest,
	"Cataclysm.BossFloor.TheDeathBosssSoulfallGroundIsMarkedOnTheFloorUntilItEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorDeathSoulfallGroundMarkedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDeathAttacksTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinned NeverCritical(TEXT("Cataclysm.CritRoll"), 100.0f);
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	// THE BOSS DEALS DEATH'S DAMAGE HERE, SET BY HAND. Every creature on a floor, a Cataclysm boss included, takes the
	// damage type of the Cataclysm that sent its dungeon (`GiveTheDungeonsCataclysm`), and this scene's dungeon is War's:
	// left alone, the boss and its ground are War's grey-blue, which the first run of this test measured. Set as a
	// dungeon Death sent would set it, so the colour checked below is Death's.
	Grave->DamageType = TEXT("Death");
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector Bier = BierOf(Mode);
	PutAt(Grave, Bier + FVector(1200.0, 0.0, 0.0));
	PutAt(Target, Bier + FVector(500.0, 0.0, 0.0));

	Grave->BeginEnemyAbilityWindUp(Grave_t::SoulfallAbility, Target);
	Grave->StrikeWithSoulfall();
	Grave->KnockOutPendingShards();
	const TArray<ACataclysmGroundZone*> Ground = Grave->LastSoulfallGround();
	if (!TestEqual(TEXT("set-up: its Soulfall leaves three patches"), Ground.Num(), 3))
	{
		return false;
	}
	int32 Marked = 0;
	for (ACataclysmGroundZone* Patch : Ground)
	{
		ACataclysmTelegraphMarker* Circle = Patch ? Patch->GetHazardMarker() : nullptr;
		if (!TestNotNull(TEXT("**each patch is marked on the floor**"), Circle))
		{
			continue;
		}
		++Marked;
		TestTrue(TEXT("**as ground that hurts**"), Circle->bIsGroundHazard);
		TestFalse(TEXT("**as a circle**"), Circle->IsLane());
		TestEqual(TEXT("**of 3 m**"), Circle->RadiusCm, 300.0f);
		TestEqual(TEXT("**at the patch's centre**"),
				  FVector::Dist2D(Circle->GetActorLocation(), Patch->GetActorLocation()), 0.0, 1.0);
		TestEqual(TEXT("**with no life span of its own**"), Circle->GetLifeSpan(), 0.0f);
		TestEqual(TEXT("**in the pale green of Death's creatures, red**"), Circle->HazardColour.R, 0.332f, 0.0001f);
		TestEqual(TEXT("**green**"), Circle->HazardColour.G, 0.871f, 0.0001f);
		TestEqual(TEXT("**blue**"), Circle->HazardColour.B, 0.578f, 0.0001f);
	}

	// GONE WHEN THE PATCH IS. Destroyed here rather than waited out: a life span running out ends in the same
	// `Destroy`, and so in the same `EndPlay`.
	const TWeakObjectPtr<ACataclysmTelegraphMarker> FirstWas(Ground[0] ? Ground[0]->GetHazardMarker() : nullptr);
	if (Ground[0])
	{
		Ground[0]->Destroy();
	}
	TestFalse(TEXT("**the circle is gone when its patch ends**"), FirstWas.IsValid());
	AddInfo(FString::Printf(TEXT("DEATH SOULFALL GROUND MARKED: %d of %d patches"), Marked, Ground.Num()));
	return true;
}

/**
 * AN OPEN GRAVE IS MARKED ON THE FLOOR WHILE IT IS OPEN. The headstone's warning marker is taken away the moment its
 * grave opens; the grave's own floor marker, a circle of its 3 m at its centre in the pale green of Death's creatures with no life span,
 * is what is left, and it is gone when the grave is. Prints "OPEN GRAVE MARKED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorOpenGraveMarkedTest,
	"Cataclysm.BossFloor.AnOpenGraveIsMarkedOnTheFloorWhileItIsOpen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorOpenGraveMarkedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmOpenGraveTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	// THE BOSS DEALS DEATH'S DAMAGE HERE, SET BY HAND. Every creature on a floor, a Cataclysm boss included, takes the
	// damage type of the Cataclysm that sent its dungeon (`GiveTheDungeonsCataclysm`), and this scene's dungeon is War's:
	// left alone, the boss and its ground are War's grey-blue, which the first run of this test measured. Set as a
	// dungeon Death sent would set it, so the colour checked below is Death's.
	Grave->DamageType = TEXT("Death");
	Beats(Mode, 1 + BeatsToTheFirst);
	ClimbOut(Mode);
	const TArray<int32> Active = InState(Mode, ECataclysmHeadstoneState::Active);
	ACataclysmGroundZone* Open = Active.Num() > 0 ? Mode->OpenGravesNow()[Active[0]] : nullptr;
	if (!TestNotNull(TEXT("set-up: an open grave"), Open))
	{
		return false;
	}
	ACataclysmTelegraphMarker* Circle = Open->GetHazardMarker();
	if (!TestNotNull(TEXT("**an open grave is marked on the floor**"), Circle))
	{
		return false;
	}
	TestTrue(TEXT("**as ground that hurts**"), Circle->bIsGroundHazard);
	TestFalse(TEXT("**as a circle**"), Circle->IsLane());
	TestEqual(TEXT("**of the grave's 3 m**"), Circle->RadiusCm, 300.0f);
	TestEqual(TEXT("**at the grave's centre**"),
			  FVector::Dist2D(Circle->GetActorLocation(), Open->GetActorLocation()), 0.0, 1.0);
	TestEqual(TEXT("**with no life span of its own, so it lasts as long as the grave**"), Circle->GetLifeSpan(), 0.0f);
	TestEqual(TEXT("**in the pale green of Death's creatures, red**"), Circle->HazardColour.R, 0.332f, 0.0001f);
	TestEqual(TEXT("**green**"), Circle->HazardColour.G, 0.871f, 0.0001f);
	TestEqual(TEXT("**blue**"), Circle->HazardColour.B, 0.578f, 0.0001f);

	const TWeakObjectPtr<ACataclysmTelegraphMarker> CircleWas(Circle);
	Open->Destroy();
	TestFalse(TEXT("**the circle is gone when the grave is**"), CircleWas.IsValid());
	AddInfo(FString::Printf(TEXT("OPEN GRAVE MARKED: %d active headstones, circle %.0f cm"), Active.Num(),
							300.0f));
	return true;
}

#include "AbilitySystem/CataclysmTeams.h"
#include "Dungeon/CataclysmGraveGraspHand.h"
#include "Tests/CataclysmAbominationSeen.h"
#include "Dungeon/CataclysmGraveyardHeadstones.h"

/** The Death boss's Grave Grasp: slice 3e, `FCataclysmDeathBossAttacks`. */
namespace CataclysmGraveGraspTest
{
	using namespace CataclysmDeathAttacksTest;

	/** Runs the hand in steps of `Step` until it stops or `Most` seconds pass, and returns the seconds it ran. */
	float RunTheHand(UWorld* World, ACataclysmGraveGatekeeperCharacter* Boss, float Most = 4.0f, float Step = 0.02f)
	{
		float Ran = 0.0f;
		while (Boss->IsTheHandRunning() && Ran < Most)
		{
			World->TimeSeconds += Step;
			Ran += Step;
			Boss->StepTheGrasp(Step);
		}
		return Ran;
	}

	/** A creature on the player's side at `Where`, as a minion is. */
	ACataclysmEnemyCharacter* AMinionAt(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Minion = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Parameters);
		if (Minion)
		{
			Minion->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
			UAbilitySystemComponent* System = Minion->GetAbilitySystemComponent();
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000000.0f);
		}
		return Minion;
	}

	float HealthOf(const ACataclysmCharacterBase* Body)
	{
		return Body->GetAbilitySystemComponent()->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	}

	float RadiusOf(const ACharacter* Body)
	{
		return Body->GetCapsuleComponent()->GetScaledCapsuleRadius();
	}
}

/**
 * THE DEATH BOSS'S GRAVE GRASP CATCHES THE FIRST PLAYER IN ITS LANE (row 3). With the boss 12 m along the lane from them, a
 * player whose centre is 10 cm inside the lane's 1.5 m and their own radius off its middle is caught, no sooner than a hand
 * at 15 m a second reaches them; they take one area blow, not evaded by a player who evades every evadable blow, half a
 * Dread Cleave's; they are dragged towards 3 m in front of the boss along the lane, to within 0.5 m of where their crowd-control
 * resistance leaves them, and staggered; and the shard
 * it owes leaves from where they were caught. A minion in the lane before them takes the blow once and does not stop the
 * hand; one whose centre is 2.5 m from the lane's middle is not struck. HELD BACK AS ITS OTHER ATTACKS ARE: its brain starts nothing during a
 * phase change; with Soulfall spent and the player 12 m off it begins Soul Siphon, tried before the Grasp (ruled
 * 2026-12-10); and with both spent it chooses the Grasp at 8.1 m and nothing at 7.9 m. Prints "GRAVE GRASP CATCH".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorGraveGraspCatchTest,
	"Cataclysm.BossFloor.TheDeathBosssGraveGraspCatchesAPlayerInItsLaneHitsAndDragsThemToThreeMetresInFront",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorGraveGraspCatchTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveGraspTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinned NeverCritical(TEXT("Cataclysm.CritRoll"), 100.0f);
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector Bier = BierOf(Mode);
	// THE LANE 9 M TO ONE SIDE OF THE BIER, between two rows of headstones: the stairs stand on the bier, and their body
	// stops a drag. The window of 2026-12-10 laid this test across the bier and the drag moved the player 10 cm.
	const FVector Lane = Bier + FVector(0.0, 900.0, 0.0);
	const FVector BossAt = Lane + FVector(-1200.0, 0.0, 0.0);
	PutAt(Grave, BossAt);
	Grave->SetActorRotation(FRotator::ZeroRotator);
	PutAt(Target, Bier + FVector(0.0, -1200.0, 0.0));

	// HELD BACK DURING A PHASE CHANGE, AS EVERY ATTACK OF ITS IS: ITS BRAIN STARTS NOTHING.
	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Grave->GetController());
	if (!TestNotNull(TEXT("set-up: the boss has its brain"), Brain))
	{
		return false;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());
	Grave->PhaseChangeEndsAtSeconds = Now + 2.0f;
	Brain->Think();
	TestEqual(TEXT("**during a phase change, with the player 24 m off, it starts nothing**"), Brain->WindingUpAbility,
			  static_cast<int32>(INDEX_NONE));
	Grave->PhaseChangeEndsAtSeconds = -1.0f;

	// CHOSEN ONLY BEYOND 8 M. ABOVE 70% OF ITS HEALTH IT NEVER THROWS (2027-01-01), so 24 m off only the Grasp is left.
	TestEqual(TEXT("**at full health, 24 m off, it chooses Grave Grasp and does not throw**"), Brain->ChooseAbility(2400.0f),
			  static_cast<int32>(Grave_t::GraveGraspAbility));
	PutAt(Target, Bier + FVector(-1200.0, -300.0, 0.0));

	// SOUL SIPHON IS TRIED FIRST (the coordinating session's ruling of 2026-12-10): with the player 12 m off, in the
	// Grasp's reach and the Siphon's, the brain begins the Siphon. The Harvest is put off so that it cannot come due and
	// hold every other ability back. Then the player steps 20 m off, past the cone's 14 m, so it lands nothing, the
	// wind-up is let land, which spends it for 18 s, and the channel is run out.
	Grave->PutOffTheHarvestUntil(static_cast<float>(World->GetTimeSeconds()) + 1000.0f);
	int32 Began = Brain->WindingUpAbility;
	for (int32 Pass = 0; Pass < 12 && Began == static_cast<int32>(INDEX_NONE); ++Pass)
	{
		World->TimeSeconds += ACataclysmEnemyController::ThinkIntervalSeconds;
		Brain->Think();
		Began = Brain->WindingUpAbility;
	}
	if (!TestEqual(TEXT("**with the player 12 m off, it begins Soul Siphon, tried before the Grasp**"),
				   Began, static_cast<int32>(Grave_t::GraveSoulSiphonAbility)))
	{
		return false;
	}
	PutAt(Target, Bier + FVector(-1200.0, -1100.0, 0.0));
	for (int32 Pass = 0; Pass < 12 && Brain->IsAbilityReady(Grave_t::GraveSoulSiphonAbility); ++Pass)
	{
		World->TimeSeconds += ACataclysmEnemyController::ThinkIntervalSeconds;
		Brain->Think();
	}
	for (int32 Step = 0; Step < 120 && Grave->IsSiphoning(); ++Step)
	{
		World->TimeSeconds += 0.05;
		Grave->StepTheSiphon(0.05f);
	}
	if (!TestFalse(TEXT("set-up: the Siphon landed, so it is spent"),
				   Brain->IsAbilityReady(Grave_t::GraveSoulSiphonAbility))
		|| !TestFalse(TEXT("set-up: and its channel is over"), Grave->IsSiphoning())
		|| !TestEqual(TEXT("set-up: it struck nobody, the player being 20 m off"), Grave->SiphonBlowsOnThePlayer(), 0))
	{
		return false;
	}

	TestEqual(TEXT("**with the Siphon spent, at 8.1 m it chooses Grave Grasp**"), Brain->ChooseAbility(810.0f),
			  static_cast<int32>(Grave_t::GraveGraspAbility));
	// AT 7.9 M NOTHING: THE GRASP IS ONLY BEYOND 8 M, the Siphon is spent and its Sweep reaches 4.7 m.
	TestEqual(TEXT("**CONTROL: at 7.9 m it chooses nothing, the Grasp being only beyond 8 m**"), Brain->ChooseAbility(790.0f),
			  static_cast<int32>(INDEX_NONE));

	// THE LANE ALONG +X FROM THE BOSS'S FEET; THE PLAYER 10 CM INSIDE ITS EDGE.
	const float Off = Attacks::GraspHalfWidthCm + RadiusOf(Target) - 10.0f;
	PutAt(Target, Lane + FVector(0.0, Off, 0.0));
	ACataclysmEnemyCharacter* InTheLane = AMinionAt(World, Lane + FVector(-750.0, -120.0, 0.0));
	ACataclysmEnemyCharacter* OffTheLane = AMinionAt(World, Lane + FVector(-600.0, -250.0, 0.0));
	if (!TestNotNull(TEXT("set-up: a minion in the lane"), InTheLane) || !TestNotNull(TEXT("set-up: and one off it"), OffTheLane))
	{
		return false;
	}
	const float MinionBefore = HealthOf(InTheLane);
	const float OffBefore = HealthOf(OffTheLane);
	Grave->MarkTheGrasp(ACataclysmEnemyController::FloorUnder(Grave, Lane));
	TestNotNull(TEXT("**its lane is drawn**"), Grave->GraspLaneMarker());
	float Asked = 0.0f;
	EvadeEveryEvadableBlow(Target, Grave, Asked);
	const FVector CaughtFrom = Target->GetActorLocation();
	const float Before = PoolOf(Target);
	float Ran = 0.0f;
	TArray<FCataclysmHitNotice> Seen;
	const CataclysmAbominationSeen::FAnswer Shown(/*bEveryEffectLoads=*/true);
	const TArray<FCataclysmHitNotice> OnTheMinion = BlowsOn(Grave, InTheLane, [&]
	{
		Seen = BlowsOn(Grave, Target, [&]
		{
			Grave->ReleaseTheGrasp();
			TestNull(TEXT("**its lane is taken away as the hand goes**"), Grave->GraspLaneMarker());
			TestNotNull(TEXT("**and the hand is drawn**"), Grave->GraspHand());
			Ran = RunTheHand(World, Grave);
		});
	});
	const float Struck = Before - PoolOf(Target);
	TestTrue(TEXT("**the player is caught**"), Grave->LastGraspCaughtThePlayer());
	TestFalse(TEXT("**and the hand stops**"), Grave->IsTheHandRunning());
	TestNull(TEXT("**and is taken away**"), Grave->GraspHand());
	if (const auto Opened = CataclysmAbominationSeen::Of(Shown, FCataclysmAbominationLooks::ArmIn);
		TestEqual(TEXT("**the floor opens once where its arm goes in**"), Opened.Num(), 1))
	{
		TestEqual(TEXT("**1.8 m before it, along the lane**"), static_cast<float>(FVector::Dist2D(Opened[0].At, Grave->GetActorLocation())), 180.0f, 2.0f);
	}
	const float Earliest = (1200.0f - Attacks::GraspHalfWidthCm - RadiusOf(Target)) / Attacks::GraspSpeedCmPerSecond;
	TestTrue(FString::Printf(TEXT("**no sooner than a hand at 15 m a second reaches them: %.2f s, at least %.2f s**"), Ran,
							 Earliest),
			 Ran + 0.021f >= Earliest);
	TestTrue(FString::Printf(TEXT("**and no later than it reaches their line: at most %.2f s**"), 1200.0f / 1500.0f + 0.04f),
			 Ran <= 1200.0f / 1500.0f + 0.04f);
	if (TestEqual(TEXT("**one blow**"), Seen.Num(), 1))
	{
		TestTrue(TEXT("**an area blow**"), Seen[0].bArea);
		TestFalse(TEXT("**not evaded by a player who evades every evadable blow**"), Seen[0].bEvaded);
	}
	TestTrue(FString::Printf(TEXT("**for %.0f**"), Struck), Struck > 0.0f);

	// THE DRAG: TOWARDS 3 M IN FRONT OF THE BOSS ALONG THE LANE, SHORTENED BY THE PLAYER'S CROWD-CONTROL RESISTANCE AS
	// EVERY PULL IS (ruling a), AND A STAGGER. The window of 2026-12-10 found the player moved 92.1% of the way.
	const FVector Left = Target->GetActorLocation();
	const FVector InFront = BossAt + FVector(Attacks::GraspLeavesAtCm, 0.0, 0.0);
	const float Gap = static_cast<float>(FVector::Dist2D(CaughtFrom, InFront));
	const float Reach = UCataclysmSkillEffects::ShoveAfterCrowdControlResistance(Target, Gap);
	const FVector Resisted = CaughtFrom + (InFront - CaughtFrom).GetSafeNormal2D() * Reach;
	TestTrue(FString::Printf(TEXT("**they are dragged to within 0.5 m of 3 m in front of it, less their resistance's "
								  "share of the %.0f cm: %.1f cm off**"),
							 Gap, FVector::Dist2D(Left, Resisted)),
			 FVector::Dist2D(Left, Resisted) <= 50.0);
	TestTrue(FString::Printf(TEXT("set-up: the resistance leaves most of the drag: %.0f of %.0f cm"), Reach, Gap),
			 Reach >= 0.75f * Gap);
	// THE SHORTFALL IS THE RESISTANCE AND NOTHING ELSE: the fraction moved, measured, against the share
	// `ShoveAfterCrowdControlResistance` gives, within 1%.
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(Target->GetAbilitySystemComponent());
	const float Resistance = Theirs
		? Theirs->StatForSkill(FName(UCataclysmSkillEffects::CrowdControlResistanceStat), FGameplayTagContainer(),
							   Theirs->GetNumericAttribute(UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute()))
		: 0.0f;
	const float Moved = static_cast<float>(FVector::Dist2D(CaughtFrom, Left)) / Gap;
	const float Share = Reach / Gap;
	TestEqual(FString::Printf(TEXT("set-up: the fraction moved, %.4f, is the share crowd-control resistance %.2f leaves, "
								   "%.4f"),
							  Moved, Resistance, Share),
			  Moved, Share, 0.01f);
	TestTrue(TEXT("**and staggered**"), UCataclysmSkillEffects::IsStaggered(Target));

	// THE SHARD LEAVES FROM WHERE THEY WERE CAUGHT, NOT WHERE THEY WERE LEFT.
	TestEqual(TEXT("**the catch is where they stood**"), FVector::Dist2D(Grave->LastGraspCaughtAt(), CaughtFrom), 0.0, 1.0);
	TestEqual(TEXT("**it owes one shard**"), Grave->PendingShards(), 1);
	Grave->KnockOutPendingShards();
	const TArray<Shard_t*> Out = ShardsOf(Grave);
	FVector ShardFrom = FVector::ZeroVector;
	if (TestEqual(TEXT("**one shard is knocked out**"), Out.Num(), 1))
	{
		ShardFrom = Out[0]->GetActorLocation();
		TestEqual(TEXT("**from where they were caught**"), FVector::Dist2D(ShardFrom, CaughtFrom), 0.0, 1.0);
		TestTrue(TEXT("**more than 3 m from where they were left**"), FVector::Dist2D(ShardFrom, Left) > 300.0);
	}

	// THE MINIONS: THE ONE IN THE LANE STRUCK AND PASSED; THE ONE 2.5 M FROM ITS MIDDLE NOT.
	const float MinionTook = MinionBefore - HealthOf(InTheLane);
	TestTrue(FString::Printf(TEXT("**a minion in the lane before the player takes the blow, %.0f**"), MinionTook),
			 MinionTook > 0.0f);
	TestEqual(TEXT("**once**"), OnTheMinion.Num(), 1);
	TestEqual(TEXT("**a minion 2.5 m from the lane's middle is not struck**"), OffBefore - HealthOf(OffTheLane), 0.0f);

	// HALF A DREAD CLEAVE ON THE SAME PLAYER.
	SetEvasion(Target, 0.0f);
	const float Cleave = CleaveAt(Grave, Target, Bier + FVector(-1500.0, 0.0, 0.0), FVector(200.0, 0.0, 0.0));
	TestEqual(TEXT("**its blow is half a Dread Cleave's: 150% to 300%**"), Struck * 2.0f, Cleave, Cleave * 0.01f);
	AddInfo(FString::Printf(TEXT("GRAVE GRASP CATCH: caught %.2f cm off the middle after %.2f s (earliest %.2f), struck %.0f "
								 "(Cleave %.0f), left %.1f cm from 3 m in front and %.1f cm from where resistance leaves "
								 "them (%.0f of %.0f cm; crowd-control resistance %.2f, share %.4f, moved %.4f), shard from %s, minion took %.0f; asked evasion %.1f"),
							Off, Ran, Earliest, Struck, Cleave, FVector::Dist2D(Left, InFront),
							FVector::Dist2D(Left, Resisted), Reach, Gap, Resistance, Share, Moved, *ShardFrom.ToCompactString(),
							MinionTook, Asked));
	return true;
}

/**
 * THE DEATH BOSS'S GRAVE GRASP RUNS THE LANE IT DREW AS ITS WIND-UP BEGAN (ruling c). CONTROL: a player who stays in the
 * lane is caught. A player who steps 4 m to the side after the lane is drawn is not: the hand runs the lane drawn, to
 * the mausoleum's face, and strikes nothing. Prints "GRAVE GRASP LANE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorGraveGraspLaneTest,
	"Cataclysm.BossFloor.TheDeathBosssGraveGraspRunsTheLaneDrawnAtItsWindUpSoAPlayerWhoLeavesItIsNotCaught",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorGraveGraspLaneTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveGraspTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector Bier = BierOf(Mode);
	const FVector BossAt = Bier + FVector(-1200.0, 0.0, 0.0);
	const auto WindUpOnThePlayer = [&]
	{
		PutAt(Grave, BossAt);
		Grave->SetActorRotation(FRotator::ZeroRotator);
		PutAt(Target, Bier);
		Grave->BeginEnemyAbilityWindUp(Grave_t::GraveGraspAbility, Target);
		return ACataclysmEnemyController::FloorUnder(Grave, Bier);
	};

	// CONTROL: A PLAYER WHO STAYS IN THE LANE IS CAUGHT.
	const FVector StayAim = WindUpOnThePlayer();
	TestTrue(TEXT("**its wind-up fixes a lane**"), Grave->HasAGraspLane());
	TestNotNull(TEXT("**and draws it**"), Grave->GraspLaneMarker());
	TestEqual(TEXT("**from its feet**"), FVector::Dist2D(Grave->GraspLaneStart(), BossAt), 0.0, 1.0);
	TestEqual(TEXT("**to the mausoleum's face, through the player**"),
			  FVector::Dist2D(Grave->GraspLaneEndPoint(), Bier + FVector(1800.0, 0.0, 0.0)), 0.0, 1.0);
	const float StayBefore = PoolOf(Target);
	Grave->UseEnemyAbility(Grave_t::GraveGraspAbility, Target, StayAim);
	RunTheHand(World, Grave);
	const float Stayed = StayBefore - PoolOf(Target);
	TestTrue(TEXT("**CONTROL: a player who stays in the lane is caught**"), Grave->LastGraspCaughtThePlayer());
	TestTrue(FString::Printf(TEXT("**and struck, for %.0f**"), Stayed), Stayed > 0.0f);
	Grave->KnockOutPendingShards();

	// A PLAYER WHO STEPS 4 M ASIDE AFTER THE LANE IS DRAWN IS NOT.
	const FVector LeaveAim = WindUpOnThePlayer();
	const FVector LaneEnd = Grave->GraspLaneEndPoint();
	PutAt(Target, Bier + FVector(0.0, 400.0, 0.0));
	const float LeftBefore = PoolOf(Target);
	Grave->UseEnemyAbility(Grave_t::GraveGraspAbility, Target, LeaveAim);
	const float Ran = RunTheHand(World, Grave);
	const float Left = LeftBefore - PoolOf(Target);
	TestFalse(TEXT("**a player who stepped 4 m aside is not caught**"), Grave->LastGraspCaughtThePlayer());
	TestEqual(TEXT("**nor struck**"), Left, 0.0f);
	TestEqual(TEXT("**the hand ran the lane drawn, to its end**"), FVector::Dist2D(Grave->HandReached(), LaneEnd), 0.0, 1.0);
	TestEqual(TEXT("**and owes no shard**"), Grave->PendingShards(), 0);
	TestFalse(TEXT("**and stops there**"), Grave->IsTheHandRunning());
	AddInfo(FString::Printf(TEXT("GRAVE GRASP LANE: stayed struck %.0f; stepped aside struck %.0f, hand reached %s after "
								 "%.2f s (lane end %s)"),
							Stayed, Left, *Grave->HandReached().ToCompactString(), Ran, *LaneEnd.ToCompactString()));
	return true;
}

/**
 * THE DEATH BOSS'S GRAVE GRASP'S DRAG STOPS AT A HEADSTONE IN ITS PATH (ruling a): the drag is the game's one swept
 * displacement, with no passing through. The boss stands 4 m to one side of the headstone 9 m along and 6 m across from
 * the bier, and the player 8 m the other side of it, clear of the stairs on the bier; caught, the player is dragged until the headstone stops them, short of 3 m in front of the boss,
 * on their own side of it. The hand passes over the headstone and does not strike it. Prints "GRAVE GRASP HEADSTONE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorGraveGraspHeadstoneTest,
	"Cataclysm.BossFloor.TheDeathBosssGraveGraspsDragStopsAtAHeadstoneInItsPath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorGraveGraspHeadstoneTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveGraspTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector Bier = BierOf(Mode);

	// THE HEADSTONE 9 M ALONG AND 6 M ACROSS, AND A LINE THROUGH IT ACROSS THE YARD. Not the one nearest the bier: the
	// stairs stand on the bier, and the window of 2026-12-10 found a player placed beside them barely moved.
	const FVector Wanted = Bier + FVector(900.0, 600.0, 0.0);
	ACataclysmHeadstoneCharacter* Stone = nullptr;
	for (ACataclysmHeadstoneCharacter* One : Mode->HeadstonesNow())
	{
		if (!Stone || FVector::Dist2D(One->GetActorLocation(), Wanted) < FVector::Dist2D(Stone->GetActorLocation(), Wanted))
		{
			Stone = One;
		}
	}
	if (!TestNotNull(TEXT("set-up: the yard has a headstone"), Stone)
		|| !TestEqual(TEXT("set-up: one stands 9 m along and 6 m across"), FVector::Dist2D(Stone->GetActorLocation(), Wanted),
					  0.0, 1.0))
	{
		return false;
	}
	const FVector At = Stone->GetActorLocation();
	const FVector Towards(0.0, -1.0, 0.0);
	const FVector BossAt = At - Towards * 400.0;
	const FVector PlayerAt = At + Towards * 800.0;
	PutAt(Grave, BossAt);
	Grave->SetActorRotation(Towards.Rotation());
	PutAt(Target, PlayerAt);
	const float StoneBefore = HealthOf(Stone);

	Grave->MarkTheGrasp(ACataclysmEnemyController::FloorUnder(Grave, PlayerAt));
	Grave->ReleaseTheGrasp();
	RunTheHand(World, Grave);
	TestTrue(TEXT("set-up: the player is caught"), Grave->LastGraspCaughtThePlayer());
	const FVector Left = Target->GetActorLocation();
	const FVector InFront = Grave->GetActorLocation() + Towards * Attacks::GraspLeavesAtCm;
	const double Short = FVector::Dist2D(Left, InFront);
	const double FromStone = FVector::Dist2D(Left, At);
	const double Touching = RadiusOf(Stone) + RadiusOf(Target);
	TestTrue(FString::Printf(TEXT("**the drag stops short of 3 m in front of the boss: %.0f cm short**"), Short),
			 Short > 100.0);
	TestTrue(FString::Printf(TEXT("**against the headstone: %.0f cm from it, touching at %.0f**"), FromStone, Touching),
			 FromStone <= Touching + 30.0);
	TestTrue(TEXT("**on the player's own side of it**"), FVector::DotProduct(Left - At, Towards) > 0.0);
	TestEqual(TEXT("**the hand passed over the headstone and did not strike it**"), StoneBefore - HealthOf(Stone), 0.0f);
	AddInfo(FString::Printf(TEXT("GRAVE GRASP HEADSTONE: stone at %s, player left at %s, %.0f cm short of 3 m in front, "
								 "%.0f cm from the stone (touching %.0f)"),
							*At.ToCompactString(), *Left.ToCompactString(), Short, FromStone, Touching));
	return true;
}


// --------------------------------------------------------------------------
// The Grave: the Death boss's phase change, row 8 of docs/Proposal_Death_Cataclysm_Boss.md. It channels for 2.9 s on
// its rise or its roar, taking 90% less; the headstones it makes active have their graves marked while it channels, a soul ember
// flies to each, and the graves open as the channel ends.
// --------------------------------------------------------------------------

#include "Dungeon/CataclysmSoulEmber.h"

namespace CataclysmGraveChannelTest
{
	using namespace CataclysmOpenGraveTest;

	/** Moves the world's clock on by `Seconds`. No creature's or the game mode's tick runs. */
	void MoveTheClock(UWorld* World, double Seconds)
	{
		World->TimeSeconds += Seconds;
	}

	/** One frame of the game mode too short to be a beat: only its every-frame work runs. */
	void Frame(ACataclysmDungeonGameMode* Mode)
	{
		Mode->Tick(0.01f);
	}

	/** The headstones active now that were not in `Before`. */
	TArray<int32> NewlyActive(const ACataclysmDungeonGameMode* Mode, const TArray<int32>& Before)
	{
		TArray<int32> Out = InState(Mode, ECataclysmHeadstoneState::Active);
		Out.RemoveAll([&Before](int32 Index) { return Before.Contains(Index); });
		return Out;
	}
}

/**
 * THE DEATH BOSS CHANNELS ITS PHASE CHANGE FOR 2.9 S, TAKING A TENTH: at 70% it rises on two legs and at 35% it roars, each
 * at its made speed. CONTROL: War's boss, the Warlord since slice L1a: his phase change is Reforged's 5.667 s since slice
 * L3 (the coordinating session's ruling U7, 2026-12-12; it was the Gatekeeper's 2 s before). Prints "GRAVE CHANNEL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorGraveChannelTest,
	"Cataclysm.BossFloor.TheDeathBosssPhaseChangeChannelsForTwoPointNineSecondsAtNinetyPercentLessRisingThenRoaring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorGraveChannelTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveChannelTest;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});

	FString Seen;
	for (const ECataclysmType Arena : {ECataclysmType::Death, ECataclysmType::War})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a test world was created"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FBossFloorPlayer Player(World);
		const FBossFloorScene Scene = MakeBossFloorScene(World);
		if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
			|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, Arena))
		{
			return false;
		}
		ACataclysmGatekeeperCharacter* Boss = Cast<ACataclysmGatekeeperCharacter>(BossFloorGatekeeper(Scene.Mode));
		if (!TestNotNull(TEXT("set-up: the arena holds a Gatekeeper"), Boss))
		{
			return false;
		}
		HoldTheBossAt(Boss, 1.0f);
		TestFalse(TEXT("set-up: at full health it is not changing phase"), Boss->IsChangingPhase());

		if (Arena == ECataclysmType::War)
		{
			// CONTROL: WAR'S BOSS, NOT SUBJUGATION. CHANGED ON PURPOSE IN SLICE L3: his phase change is Reforged, the leap's
			// 1.267 s and the stone's 4.4 s, written as a number so a change to either constant is noticed.
			TestNull(TEXT("set-up: War's boss is not the Gatekeeper of the graveyard"),
					 Cast<ACataclysmGraveGatekeeperCharacter>(Boss));
			HoldTheBossAt(Boss, 0.59f);
			const float Length = static_cast<float>(Boss->PhaseChangeEndsAtSeconds - World->GetTimeSeconds());
			TestEqual(FString::Printf(TEXT("**CONTROL: War's Warlord changes phase for Reforged's 5.667 s (slice L3): %.3f**"),
									  Length),
					  Length, 5.667f, 0.01f);
			if (Boss->CallAnimation)
			{
				TestNotEqual(TEXT("**and does not play Subjugation**"), Boss->LastPlayedAnimation.Get(),
							 Boss->CallAnimation.Get());
			}
			Seen += FString::Printf(TEXT("; War's: %.3f s"), Length);
			continue;
		}

		ACataclysmGraveGatekeeperCharacter* Grave = Cast<ACataclysmGraveGatekeeperCharacter>(Boss);
		if (!TestNotNull(TEXT("set-up: the Death arena's boss is the Gatekeeper of the graveyard"), Grave))
		{
			return false;
		}
		for (const float Share : {0.69f, 0.34f})
		{
			const int32 Begun = Grave->PhaseChangesBegun;
			const double Start = World->GetTimeSeconds();
			HoldTheBossAt(Grave, Share);
			TestEqual(FString::Printf(TEXT("**at %.0f%% one phase change begins**"), Share * 100.0f),
					  Grave->PhaseChangesBegun, Begun + 1);
			const float Length = static_cast<float>(Grave->PhaseChangeEndsAtSeconds - Start);
			TestEqual(FString::Printf(TEXT("**it channels for 2.9 s: %.3f**"), Length), Length, Attacks::GraveChannelSeconds,
					  0.001f);

			// ITS RISE AT 70%, ITS ROAR AT 35%, AT THE MADE SPEED: the one-shot ends the clip's own length after it began.
			const ACataclysmGraveGatekeeperCharacter::FMove& Shown =
				Share > 0.5f ? ACataclysmGraveGatekeeperCharacter::Moves::Rises : ACataclysmGraveGatekeeperCharacter::Moves::UpRoars;
			TestTrue(Share > 0.5f ? TEXT("**it rises**") : TEXT("**it roars**"), Grave->LastMove() == &Shown);
			TestTrue(TEXT("**and stands on two legs**"), Grave->StandsUpright());
			TestTrue(TEXT("**its made length ends inside the channel**"), Shown.Seconds <= Attacks::GraveChannelSeconds);
			if (const UAnimSequence* Clip = Grave->ClipOf(Shown))
			{
				TestTrue(TEXT("**its clip plays**"), Grave->LastPlayedAnimation.Get() == Clip);
				const float Played = static_cast<float>(Grave->OneShotEndsAtSeconds - Start);
				TestEqual(FString::Printf(TEXT("**at its made speed, %.4f s**"), Played), Played, Clip->GetPlayLength(), 0.01f);
			}
			if (!Grave->WearsItsOwnBody())
			{
				CataclysmTestSkip::ReportSkippedHalf(*this,
					TEXT("The Cursed Abomination's own body is not here, so its rise and its roar cannot be seen"));
			}

			// A TENTH OF A BLOW UNTIL 2.9 S, AND THE WHOLE AFTER: the 90% less is every phase change's.
			MoveTheClock(World, 2.85);
			const float During = Grave->DamageTakenShareFromItsOwnMechanics();
			TestTrue(TEXT("**2.85 s in, it is still changing phase**"), Grave->IsChangingPhase());
			MoveTheClock(World, 0.10);
			const float After = Grave->DamageTakenShareFromItsOwnMechanics();
			TestFalse(TEXT("**2.95 s in, the channel has ended**"), Grave->IsChangingPhase());
			TestEqual(FString::Printf(TEXT("**during it, it takes a tenth of what it takes after: %.4f of %.4f**"), During,
									  After),
					  During / FMath::Max(After, KINDA_SMALL_NUMBER), 0.1f, 0.001f);
			Seen += FString::Printf(TEXT("%s%.0f%%: %.3f s, share %.4f then %.4f"), Seen.IsEmpty() ? TEXT("") : TEXT("; "),
									Share * 100.0f, Length, During, After);
		}
	}
	AddInfo(TEXT("GRAVE CHANNEL: ") + Seen);
	return true;
}

/**
 * A PHASE CHANGE THAT FALLS DUE WHILE AN ATTACK RUNS BEGINS WITH THE RISE AFTER IT, and its 2.9 s of 90% less and its headstones with it.
 * Here in the middle of a Harvest, after which the boss lies and gets up. Then 35% in the middle of another: it gets up on its feet
 * before it roars.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorGraveLatePhaseTest,
	"Cataclysm.BossFloor.TheDeathBosssPhaseChangeWaitsForAnAttackAndItsHeadstonesWaitWithIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorGraveLatePhaseTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveChannelTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 0.71f);
	Beat(Mode);
	const int32 Before = InState(Mode, ECataclysmHeadstoneState::Active).Num();

	// WHAT IT GETS UP WITH, IN ORDER, from `Share` reached in the middle of a Harvest to the end of its phase change.
	const auto Crosses = [&](float Share, TArray<const Grave_t::FMove*>& Moves)
	{
		Grave->BeginTheHarvest();
		Grave->StrikeWithTheHarvest();
		HoldTheBossAt(Grave, Share);
		TestTrue(TEXT("**it waits**"), Grave->IsAPhaseChangeWaiting() && !Grave->IsChangingPhase());
		TestTrue(TEXT("**starting nothing**"), Grave->IsChannellingItsOwnAttack());
		const float Whole = Grave->DamageTakenShareFromItsOwnMechanics();
		float Protected = 0.0f;
		for (int32 Step = 0; Step < 200 && (Grave->IsAPhaseChangeWaiting() || Grave->IsChangingPhase()); ++Step)
		{
			World->TimeSeconds += 0.05;
			Grave->Tick(0.05f);
			Protected += Grave->DamageTakenShareFromItsOwnMechanics() < 0.5f * Whole ? 0.05f : 0.0f;
			if (Moves.IsEmpty() || Moves.Last() != Grave->LastMove())
			{
				Moves.Add(Grave->LastMove());
			}
		}
		TestEqual(FString::Printf(TEXT("**90%% less for 2.9 s once, not twice: %.2f s**"), Protected), Protected, 2.9f, 0.11f);
	};
	TArray<const Grave_t::FMove*> Seen;
	{
		Grave->BeginTheHarvest();
		HoldTheBossAt(Grave, 0.69f);
		Beat(Mode);
		TestEqual(TEXT("**its two headstones wait with it**"), InState(Mode, ECataclysmHeadstoneState::Active).Num(), Before);
		Grave->StrikeWithTheHarvest();
		while (Grave->IsAPhaseChangeWaiting() && World->GetTimeSeconds() < 60.0)
		{
			World->TimeSeconds += 0.05;
			Grave->Tick(0.05f);
		}
		TestTrue(TEXT("**it rises after it**"), Grave->LastMove() == &Grave_t::Moves::Rises && Grave->StandsUpright());
		TestTrue(TEXT("**and changes phase now**"), Grave->IsChangingPhase());
		Beat(Mode);
		TestEqual(TEXT("**and now they become active**"), InState(Mode, ECataclysmHeadstoneState::Active).Num(), Before + 2);
		MoveTheClock(World, 2.95);
		Grave->Tick(0.0f);
	}
	Crosses(0.34f, Seen);
	const int32 Up = Seen.Find(&Grave_t::Moves::CreepGoesUp);
	const int32 Roars = Seen.Find(&Grave_t::Moves::UpRoars);
	TestTrue(TEXT("**at 35% it goes up on its feet, and then it roars**"), Up != INDEX_NONE && Roars == Up + 1);
	return true;
}

/** A graveyard saved at 30% and loaded: the boss stands on its feet, and does not rise or roar again. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorGraveLoadedPhaseTest,
	"Cataclysm.BossFloor.TheDeathBossLoadedInItsLastPhaseStandsUpAndAttacksWithoutChangingAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorGraveLoadedPhaseTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveChannelTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable())
		|| !EnterArena(*this, Scene, ECataclysmType::Death, /*bWakeTheBoss=*/false))
	{
		return false;
	}
	Grave_t* Grave = GraveBossIn(Scene.Mode);
	ACataclysmEnemyController* Brain = Grave ? Cast<ACataclysmEnemyController>(Grave->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the arena holds the boss with its brain"), Brain))
	{
		return false;
	}
	Grave->Tick(0.0f);
	TestTrue(TEXT("CONTROL: a fresh one waits as a heap"), Grave->IsAHeap());

	// AS A LOAD DOES IT: the saved health first, and then its part in the fight.
	HoldTheBossAt(Grave, 0.30f);
	FCataclysmSavedCreature Record;
	Record.RarityStep = Grave->RarityStep;
	Scene.Mode->RestoreCreatureRoles(*Grave, Record);
	Grave->Tick(0.0f);
	TestTrue(TEXT("**it waits on its feet**"), Grave->StandsUpright() && !Grave->IsAHeap() && Grave->bWaitsForThePlayersFirstAction);
	const int32 Begun = Grave->PhaseChangesBegun;
	Scene.Mode->WakeTheCataclysmBoss(TEXT("the test's player acts"));
	Grave->Tick(0.0f);
	TestFalse(TEXT("**the player acts, and nothing holds it**"), Grave->IsChannellingItsOwnAttack() || Grave->IsChangingPhase());
	Grave->PutOffTheHarvestUntil(static_cast<float>(World->GetTimeSeconds()) + 1000.0f);
	PutAt(Player.Character, Grave->GetActorLocation() + FVector(-1200.0, 0.0, 0.0));
	for (int32 Pass = 0; Pass < 12 && Brain->WindingUpAbility == INDEX_NONE; ++Pass)
	{
		World->TimeSeconds += ACataclysmEnemyController::ThinkIntervalSeconds;
		Brain->Think();
		Grave->Tick(0.0f);
	}
	TestTrue(TEXT("**it begins an attack**"), Brain->WindingUpAbility != INDEX_NONE);
	TestEqual(TEXT("**without another phase change**"), Grave->PhaseChangesBegun, Begun);
	return true;
}

/**
 * THE HEADSTONES THE DEATH BOSS'S PHASE CHANGE MAKES ACTIVE HAVE THEIR GRAVES MARKED, 3 M, WHILE IT CHANNELS; A SOUL
 * EMBER FLIES TO EACH AND ARRIVES AS IT ENDS; AND THE GRAVES OPEN ON THE FRAME IT ENDS, before the first glow at 3 s. At
 * 70% two, at 35% three. The activations between, at 60%, 50% and 40%, are ordinary ones: each grave is marked for
 * 1.5 s with an ember flying to it, and then opens (row 11's slice).
 * One broken during the channel leaves no grave and no mark. Prints "GRAVE CHANNEL GRAVES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorGraveChannelGravesTest,
	"Cataclysm.BossFloor.TheDeathBosssPhaseChangeMarksTheNewHeadstonesGravesAndOpensThemAsTheChannelEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorGraveChannelGravesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveChannelTest;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}

	// SET-UP: 90% AND 80% PASSED WITH NO PHASE CHANGE, SO FOUR ACTIVE AND OPEN.
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	HoldTheBossAt(Grave, 0.71f);
	Beat(Mode);
	TestFalse(TEXT("set-up: at 71% it is not changing phase"), Grave->IsChangingPhase());
	// THE ORDINARY ACTIVATIONS AT 90% AND 80% WAIT 1.5 S, MARKED, WITH AN EMBER EACH, AND OPEN ON THE FRAME IT ENDS (row 11).
	MoveTheClock(World, FCataclysmOpenGrave::BecomingActiveSeconds + 0.01);
	Frame(Mode);
	TArray<int32> Before = InState(Mode, ECataclysmHeadstoneState::Active);
	if (!TestEqual(TEXT("set-up: four active at 71%"), Before.Num(), 4)
		|| !TestTrue(TEXT("set-up: their graves open"), OpenAt(Mode) == Before))
	{
		return false;
	}
	TestEqual(TEXT("**the embers of the ordinary activations at 90% and 80% have arrived and gone**"),
			  Mode->SoulEmbersNow().Num(), 0);

	FString Seen;
	const TArray<ACataclysmHeadstoneCharacter*> Stones = Mode->HeadstonesNow();
	for (const float Share : {0.69f, 0.34f})
	{
		const double Start = World->GetTimeSeconds();
		HoldTheBossAt(Grave, Share);
		if (!TestTrue(TEXT("set-up: it is channelling"), Grave->IsChangingPhase()))
		{
			return false;
		}
		const double Ends = Grave->PhaseChangeEndsAtSeconds;
		Beat(Mode);
		const TArray<int32> New = NewlyActive(Mode, Before);
		const int32 Wanted = Share > 0.5f ? 2 : 3;
		if (!TestEqual(FString::Printf(TEXT("**at %.0f%%, %d become active at once**"), Share * 100.0f, Wanted),
					   New.Num(), Wanted))
		{
			return false;
		}

		// MARKED, NOT OPEN: a circle the grave's own size at the grave's centre. The graves open before stay open.
		for (const int32 Index : New)
		{
			TestNull(TEXT("**a new grave is not open while it channels**"), Mode->OpenGravesNow()[Index]);
			const ACataclysmTelegraphMarker* Mark = Mode->GraveMarkNow(Index);
			if (TestNotNull(TEXT("**it is marked**"), Mark))
			{
				TestEqual(TEXT("**3 m, the grave's own size**"), Mark->RadiusCm, FCataclysmOpenGrave::RadiusCm, 0.01f);
				TestTrue(TEXT("**at the grave's centre**"),
						 FVector::Dist2D(Mark->GetActorLocation(), GraveCentre(Mode, Index)) <= 1.0);
			}
		}
		for (const int32 Index : Before)
		{
			TestNotNull(TEXT("**a grave open before stays open**"), Mode->OpenGravesNow()[Index]);
		}

		// AN EMBER FOR EACH NEW HEADSTONE, TO IT, ARRIVING AS THE CHANNEL ENDS.
		const TArray<ACataclysmSoulEmber*> Embers = Mode->SoulEmbersNow();
		TestEqual(TEXT("**one soul ember for each**"), Embers.Num(), Wanted);
		TArray<float> Distances;
		for (const ACataclysmSoulEmber* Ember : Embers)
		{
			const bool bToANewOne = New.ContainsByPredicate([&](int32 Index)
			{
				return Stones.IsValidIndex(Index) && Stones[Index]
					&& FVector::Dist(Ember->Destination(), Stones[Index]->GetActorLocation()) <= 1.0;
			});
			TestTrue(TEXT("**each flies to one of the new headstones**"), bToANewOne);
			TestEqual(TEXT("**and arrives as the channel ends**"), static_cast<float>(Ember->ArrivesAtSeconds() - Ends), 0.0f,
					  0.01f);
			Distances.Add(static_cast<float>(FVector::Dist(Ember->GetActorLocation(), Ember->Destination())));
		}

		// HALFWAY: EACH EMBER HALF WAY THERE, AND THE GRAVES STILL MARKED.
		MoveTheClock(World, (Ends - Start) * 0.5);
		for (int32 One = 0; One < Embers.Num(); ++One)
		{
			if (IsValid(Embers[One]))
			{
				Embers[One]->PlaceAt(World->GetTimeSeconds());
				const float Left = static_cast<float>(FVector::Dist(Embers[One]->GetActorLocation(), Embers[One]->Destination()));
				TestEqual(FString::Printf(TEXT("**halfway through the channel an ember is half way: %.0f of %.0f cm left**"),
										  Left, Distances[One]),
						  Left, Distances[One] * 0.5f, FMath::Max(1.0f, Distances[One] * 0.02f));
			}
		}

		// 0.01 S BEFORE THE END, ON A FRAME: STILL MARKED.
		World->TimeSeconds = Ends - 0.01;
		Frame(Mode);
		for (const int32 Index : New)
		{
			TestNull(TEXT("**0.01 s before the end, still not open**"), Mode->OpenGravesNow()[Index]);
			TestNotNull(TEXT("**and still marked**"), Mode->GraveMarkNow(Index));
		}

		// AT 35%, ONE BROKEN DURING THE CHANNEL: NO GRAVE AND NO MARK.
		int32 BrokenOne = INDEX_NONE;
		if (Share < 0.5f && Stones.IsValidIndex(New[0]) && Stones[New[0]])
		{
			BrokenOne = New[0];
			Break(Player.Character, Stones[BrokenOne]);
			Frame(Mode);
			Beat(Mode);
			World->TimeSeconds = Ends - 0.01;
			TestEqual(TEXT("set-up: it is broken"), static_cast<int32>(Mode->HeadstoneStatesNow()[BrokenOne]),
					  static_cast<int32>(ECataclysmHeadstoneState::Broken));
			TestNull(TEXT("**a headstone broken during the channel leaves no mark**"), Mode->GraveMarkNow(BrokenOne));
		}

		// 0.01 S AFTER THE END, ON A FRAME THAT IS NOT A BEAT: OPEN, BEFORE THE FIRST GLOW AT 3 S.
		World->TimeSeconds = Ends + 0.01;
		Frame(Mode);
		const float OpenedAfter = static_cast<float>(World->GetTimeSeconds() - Start);
		for (const int32 Index : New)
		{
			if (Index == BrokenOne)
			{
				TestNull(TEXT("**and no grave when the channel ends**"), Mode->OpenGravesNow()[Index]);
				continue;
			}
			TestNotNull(TEXT("**on the frame the channel ends, the grave opens**"), Mode->OpenGravesNow()[Index]);
			TestNull(TEXT("**and its mark goes**"), Mode->GraveMarkNow(Index));
		}
		TestTrue(FString::Printf(TEXT("**before a headstone's first glow at 3 s: %.2f s**"), OpenedAfter),
				 OpenedAfter < FCataclysmGraveRisen::FirstRaiseSeconds - FCataclysmOpenGrave::GlowSeconds);
		TestEqual(TEXT("**no grave was glowing yet**"), GlowingNow(Mode), 0);
		TestEqual(TEXT("**every ember has gone**"), Mode->SoulEmbersNow().Num(), 0);
		Seen += FString::Printf(TEXT("%s%.0f%%: %d marked, %d embers, opened %.2f s in%s"),
								Seen.IsEmpty() ? TEXT("") : TEXT("; "), Share * 100.0f, New.Num(), Embers.Num(),
								OpenedAfter, BrokenOne == INDEX_NONE ? TEXT("") : TEXT(", one broken during it"));

		// BETWEEN THE TWO: 60%, 50% AND 40%, ORDINARY ACTIVATIONS, MARKED FOR 1.5 S WITH AN EMBER EACH (ROW 11'S SLICE).
		Before = InState(Mode, ECataclysmHeadstoneState::Active);
		if (Share > 0.5f)
		{
			HoldTheBossAt(Grave, 0.36f);
			Beat(Mode);
			TestFalse(TEXT("set-up: at 36% it is not changing phase"), Grave->IsChangingPhase());
			const TArray<int32> Ordinary = NewlyActive(Mode, Before);
			TestEqual(TEXT("set-up: three ordinary activations, at 60%, 50% and 40%"), Ordinary.Num(), 3);
			for (const int32 Index : Ordinary)
			{
				TestNull(TEXT("**an ordinary activation's grave waits 1.5 s**"), Mode->OpenGravesNow()[Index]);
				TestNotNull(TEXT("**marked**"), Mode->GraveMarkNow(Index));
			}
			TestEqual(TEXT("**and an ember flies to each**"), Mode->SoulEmbersNow().Num(), 3);
			MoveTheClock(World, FCataclysmOpenGrave::BecomingActiveSeconds + 0.01);
			Frame(Mode);
			for (const int32 Index : Ordinary)
			{
				TestNotNull(TEXT("**and then opens**"), Mode->OpenGravesNow()[Index]);
				TestNull(TEXT("**its mark gone**"), Mode->GraveMarkNow(Index));
			}
			TestEqual(TEXT("**and its ember gone**"), Mode->SoulEmbersNow().Num(), 0);
			Before = InState(Mode, ECataclysmHeadstoneState::Active);
		}
	}
	AddInfo(TEXT("GRAVE CHANNEL GRAVES: ") + Seen);
	return true;
}

#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmDeviceWire.h"
#include "Character/CataclysmPassiveTree.h"
#include "HAL/PlatformTime.h"

/** The Death boss's Soul Siphon: row 6, `FCataclysmDeathBossAttacks`. */
namespace CataclysmSoulSiphonTest
{
	using namespace CataclysmGraveGraspTest;

	/** The boss's place for these tests: 6 m along the yard and 9 m to one side of the bier, facing +X. */
	FVector SiphonBossAt(ACataclysmDungeonGameMode* Mode)
	{
		return BierOf(Mode) + FVector(-600.0, 900.0, 0.0);
	}

	/**
	 * Runs the channel in steps of `Step`, moving the world's clock first as every test of the boss's does, until it ends
	 * or `Most` seconds pass. `Before` runs before each step with the seconds the channel will have run after it.
	 */
	float RunTheChannel(UWorld* World, ACataclysmGraveGatekeeperCharacter* Boss, float Most, float Step,
						TFunctionRef<void(float)> Before)
	{
		float Ran = 0.0f;
		while (Boss->IsSiphoning() && Ran < Most - 0.0001f)
		{
			World->TimeSeconds += Step;
			Ran += Step;
			Before(Ran);
			Boss->StepTheSiphon(Step);
		}
		return Ran;
	}

	/** The angle between two directions along the floor, in degrees. */
	float DegreesBetween(const FVector& A, const FVector& B)
	{
		const FVector FlatA = FVector(A.X, A.Y, 0.0).GetSafeNormal();
		const FVector FlatB = FVector(B.X, B.Y, 0.0).GetSafeNormal();
		return FMath::RadiansToDegrees(
			FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct(FlatA, FlatB)), -1.0f, 1.0f)));
	}

	/** Aims and begins a Siphon at `Target` with no wind-up between, as its ability does when the warning ends. */
	void AimAndBegin(UWorld* World, ACataclysmGraveGatekeeperCharacter* Boss, AActor* Target)
	{
		Boss->AimTheSiphon(Target);
		World->TimeSeconds += FCataclysmDeathBossAttacks::SiphonWarningSeconds;
		Boss->BeginTheSiphon();
	}

	/** The shipped Ever Moving node's stat lines, the Shadow line's keystone (`Shadow_keystone_d_kB`), for a Death player. */
	TMap<FName, FCataclysmStatInputs> EverMovingLines()
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(TEXT("Shadow_keystone_d_kB")), 1);
		TMap<FName, FCataclysmStatInputs> Lines;
		for (const TPair<FName, TArray<FCataclysmStatModifier>>& Row : UCataclysmPassiveTree::ModifiersFor(
				 Allocation, UCataclysmPassiveTree::LoadNodeTable(), UCataclysmPassiveTree::LoadEffectTable(),
				 {FName(TEXT("Death"))}))
		{
			Lines.FindOrAdd(Row.Key).Modifiers = Row.Value;
		}
		return Lines;
	}
}

/**
 * THE DEATH BOSS'S SOUL SIPHON IS A CONE 20 DEGREES WIDE AND 14 M LONG THAT TURNS AFTER THE PLAYER AT 45 DEGREES A SECOND
 * AND STRIKES EACH HALF SECOND (row 6). Aimed, the cone is drawn at once, before any blow: 20 degrees, 14 m, pointing at
 * the player. A player who stands 90 degrees off when the channel begins has the cone 45 degrees nearer, within a degree,
 * after 1 s, and on them after 2 s. A player who stands still in it 6 m out takes 8 blows of 25% over the 4 s, the first
 * 0.5 s in; each an area blow, and not evaded by a player who evades every evadable blow. Its clips are
 * `Soul_Siphon_Targeting`, `Soul_Siphon_Loop` and `Soul_Siphon` at their made speed, where the pack is. Prints "SOUL SIPHON
 * CONE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSoulSiphonConeTest,
	"Cataclysm.BossFloor.TheDeathBosssSoulSiphonIsATwentyDegreeConeThatTurnsAtFortyFiveDegreesASecondAndStrikesEachHalfSecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSoulSiphonConeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSoulSiphonTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinned NeverCritical(TEXT("Cataclysm.CritRoll"), 100.0f);
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector BossAt = SiphonBossAt(Mode);
	PutAt(Grave, BossAt);
	Grave->SetActorRotation(FRotator::ZeroRotator);
	TestEqual(TEXT("**its blows are an area and ranged**"), FString(Grave_t::SoulSiphonTags),
			  FString(TEXT("Type.AOE.PointBlank, Type.Ranged")));

	// AIMED: THE CONE DRAWN AT ONCE, 20 DEGREES AND 14 M, AT THE PLAYER; NO BLOW YET.
	PutAt(Target, BossAt + FVector(600.0, 0.0, 0.0));
	const float Whole = PoolOf(Target);
	Grave->AimTheSiphon(Target);
	const ACataclysmTelegraphMarker* Cone = Grave->SiphonCone();
	if (!TestNotNull(TEXT("**aimed, its cone is drawn at once**"), Cone))
	{
		return false;
	}
	TestTrue(TEXT("**as a cone**"), Cone->IsCone());
	TestEqual(TEXT("**20 degrees wide**"), Cone->AngleDegrees, Attacks::SiphonAngleDegrees);
	TestEqual(TEXT("**and 14 m long**"), Cone->RadiusCm, Attacks::SiphonLengthCm);
	// READ NOW: the cone is taken away as the channel begins (2026-12-13), so the print below cannot read it then.
	const float ConeDegrees = Cone->AngleDegrees;
	const float ConeCm = Cone->RadiusCm;
	TestEqual(TEXT("**pointing at the player**"), DegreesBetween(Cone->GetActorForwardVector(), FVector(1.0, 0.0, 0.0)),
			  0.0f, 0.5f);
	TestFalse(TEXT("**and nothing strikes yet**"), Grave->IsSiphoning());
	TestEqual(TEXT("no blow while it is only aimed"), PoolOf(Target), Whole);
	TestTrue(TEXT("**its chest is open while it aims**"), Grave->IsTheChestOpen());

	// THE TURN: THE PLAYER 90 DEGREES OFF AS THE CHANNEL BEGINS. 45 DEGREES NEARER AFTER 1 S, ON THEM AFTER 2 S.
	World->TimeSeconds += Attacks::SiphonWarningSeconds;
	Grave->BeginTheSiphon();
	TestTrue(TEXT("**and while it channels**"), Grave->IsTheChestOpen());
	PutAt(Target, BossAt + FVector(0.0, 600.0, 0.0));
	float TurnedAtOne = -1.0f;
	float OffAtTwo = -1.0f;
	constexpr float TurnStep = 0.05f;
	// READ ON THE CALL BEFORE THE STEP THAT TAKES THE CHANNEL PAST 1 S: `RunTheChannel` calls this BEFORE each step, so on
	// the call where `Ran` is 1 s the facing is still the one after 0.95 s (42.75 degrees, the first window's reading).
	RunTheChannel(World, Grave, 2.0f, TurnStep, [&](float Ran)
	{
		if (FMath::IsNearlyEqual(Ran, 1.0f + TurnStep, 0.001f))
		{
			TurnedAtOne = DegreesBetween(Grave->SiphonFacing(), FVector(1.0, 0.0, 0.0));
		}
	});
	TurnedAtOne = TurnedAtOne < 0.0f ? -1.0f : TurnedAtOne;
	OffAtTwo = DegreesBetween(Grave->SiphonFacing(), FVector(0.0, 1.0, 0.0));
	TestEqual(FString::Printf(TEXT("**after 1 s it has turned 45 degrees after the player, within a degree: %.2f**"),
							  TurnedAtOne),
			  TurnedAtOne, 45.0f, 1.0f);
	TestTrue(FString::Printf(TEXT("**after 2 s it is on them: %.2f degrees off**"), OffAtTwo), OffAtTwo <= 1.0f);
	// NO GROUND CONE WHILE IT CHANNELS: the owner, 2026-12-13, "we don't need the warning indicator" once the beam fires.
	TestNull(TEXT("**while it channels, no cone is drawn on the ground**"), Grave->SiphonCone());
	Grave->StepTheSiphon(0.0f);
	World->TimeSeconds += Attacks::SiphonChannelSeconds;
	Grave->StepTheSiphon(0.0f);
	TestFalse(TEXT("set-up: that channel is over"), Grave->IsSiphoning());
	TestFalse(TEXT("**and closes as the channel ends**"), Grave->IsTheChestOpen());

	// EIGHT BLOWS OF 25% ON A PLAYER WHO STANDS STILL IN IT 6 M OUT, THE FIRST HALF A SECOND IN; NOT EVADED.
	PutAt(Grave, BossAt);
	Grave->SetActorRotation(FRotator::ZeroRotator);
	PutAt(Target, BossAt + FVector(600.0, 0.0, 0.0));
	float Asked = 0.0f;
	EvadeEveryEvadableBlow(Target, Grave, Asked);
	const float Before = PoolOf(Target);
	int32 ByHalf = -1;
	TArray<FCataclysmHitNotice> Seen = BlowsOn(Grave, Target, [&]
	{
		AimAndBegin(World, Grave, Target);
		// CALLED BEFORE EACH STEP, so on the call where `Ran` is 0.5 s the count is the one after 0.45 s.
		RunTheChannel(World, Grave, 5.0f, 0.05f, [&](float Ran)
		{
			if (FMath::IsNearlyEqual(Ran, 0.5f, 0.001f))
			{
				ByHalf = Grave->SiphonBlowsOnThePlayer();
			}
		});
	});
	const float Struck = Before - PoolOf(Target);
	TestEqual(TEXT("**no blow before half a second**"), ByHalf, 0);
	TestEqual(TEXT("**8 blows over the 4 s**"), Seen.Num(), 8);
	TestEqual(TEXT("**8 counted on the player**"), Grave->SiphonBlowsOnThePlayer(), 8);
	int32 Evaded = 0;
	int32 Area = 0;
	for (const FCataclysmHitNotice& One : Seen)
	{
		Evaded += One.bEvaded ? 1 : 0;
		Area += One.bArea ? 1 : 0;
	}
	TestEqual(TEXT("**each an area blow**"), Area, 8);
	TestEqual(TEXT("**none evaded by a player who evades every evadable blow**"), Evaded, 0);
	TestTrue(FString::Printf(TEXT("**for %.0f in all**"), Struck), Struck > 0.0f);

	// 25% OF ONE OF ITS ORDINARY HITS, WRITTEN OUT: EACH BLOW AGAINST ITS DREAD CLEAVE'S 300%. It was 80% until the owner's
	// ruling of 2026-12-12, "I think we need to lower the damage on that attack"; 25 is the coordinating session's prototype.
	SetEvasion(Target, 0.0f);
	const float Cleave = CleaveAt(Grave, Target, BossAt, FVector(200.0, 0.0, 0.0));
	// PLUS ONE POINT A BLOW: the toughened pool holds 10,000,000 in a float, which at that size moves in whole points, so a
	// blow of 47.5 is measured as 47 or 48. 1% alone is 0.475 of a point, and the window of 2026-12-12 measured 8 x 47.
	TestEqual(TEXT("**each blow is 25% to Dread Cleave's 300%**"), Struck / 8.0f * 300.0f, Cleave * 25.0f,
			  Cleave * 25.0f * 0.01f + 300.0f);

	AddInfo(FString::Printf(TEXT("SOUL SIPHON CONE: drawn %.0f degrees, %.0f cm; turned %.2f degrees in 1 s, %.2f off after "
								 "2 s; %d blows (%d area, %d evaded; asked evasion %.1f), %.0f in all, %.1f each against a "
								 "Cleave of %.0f"),
							ConeDegrees, ConeCm, TurnedAtOne, OffAtTwo, Seen.Num(),
							Area, Evaded, Asked, Struck, Struck / 8.0f, Cleave));
	return true;
}

/**
 * WHILE THE DEATH BOSS'S SOUL SIPHON CHANNELS, AN EFFECT IS DRAWN FROM IT ALONG THE CONE AND TURNS WITH IT, AND IT IS GONE
 * WHEN THE CHANNEL ENDS. The owner's ruling of 2026-12-12: "give it an actual visual effect if possible. Yes the long
 * narrow cone shows on the ground, but it hits you so hard so fast that you can't get out of it anyways." Aimed, only the
 * cone is drawn. As the channel begins the effect is drawn from the floor under the boss, 14 m along the cone, drawn
 * for the boss's own damage type (no colour is taken from it since 2026-12-12). A player 90 degrees off turns the cone
 * after them, and after 2 s the effect points where the cone does. When the channel ends it is removed, with the cone; a channel broken off by a phase
 * change removes it too. Where the _SplineVFX pack is, its system was loaded and handed to the effect. Prints "SOUL SIPHON
 * EFFECT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSoulSiphonEffectTest,
	"Cataclysm.BossFloor.WhileTheSoulSiphonChannelsAnEffectRunsAlongItsConeTurnsWithItAndIsGoneWhenItEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSoulSiphonEffectTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSoulSiphonTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinned NeverCritical(TEXT("Cataclysm.CritRoll"), 100.0f);
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector BossAt = SiphonBossAt(Mode);
	PutAt(Grave, BossAt);
	Grave->SetActorRotation(FRotator::ZeroRotator);
	PutAt(Target, BossAt + FVector(600.0, 0.0, 0.0));

	// AIMED: THE CONE ONLY.
	Grave->AimTheSiphon(Target);
	TestNotNull(TEXT("set-up: aimed, its cone is drawn"), Grave->SiphonCone());
	TestNull(TEXT("**aimed, no effect yet: only the cone warns**"), Grave->SiphonStream());

	// THE CHANNEL BEGINS: THE EFFECT FROM THE FLOOR UNDER IT, 14 M ALONG THE CONE, IN ITS OWN DAMAGE TYPE.
	const int32 DrawnBefore = ACataclysmSplineEffect::TimesDrawn;
	World->TimeSeconds += Attacks::SiphonWarningSeconds;
	Grave->BeginTheSiphon();
	const ACataclysmSplineEffect* Drawn = Grave->SiphonStream();
	if (!TestNotNull(TEXT("**as the channel begins, the effect is drawn**"), Drawn))
	{
		return false;
	}
	const TWeakObjectPtr<const ACataclysmSplineEffect> Held(Drawn);
	TestEqual(TEXT("**once**"), ACataclysmSplineEffect::TimesDrawn - DrawnBefore, 1);
	TestEqual(TEXT("**14 m long, the cone's length**"), Drawn->LengthCm(), Attacks::SiphonLengthCm, 1.0f);
	const FVector Floor = ACataclysmEnemyController::FloorUnder(Grave, Grave->GetActorLocation());
	TestEqual(TEXT("**from the floor under the boss**"), Drawn->Start(), Floor, 1.0);
	TestEqual(TEXT("**pointing along the cone**"), DegreesBetween(Drawn->Pointing(), Grave->SiphonFacing()), 0.0f, 0.5f);
	const FVector ActorFacingAtFirst = Drawn->GetActorForwardVector();
	const FName Asked = Drawn->DamageType();
	TestEqual(TEXT("**in the boss's own damage type**"), Asked, UCataclysmSkillEffects::DamageTypeOf(Grave));

	// THE TURN: THE PLAYER 90 DEGREES OFF; AFTER 2 S THE EFFECT POINTS WHERE THE CONE DOES, AND STILL STARTS UNDER IT.
	PutAt(Target, BossAt + FVector(0.0, 600.0, 0.0));
	RunTheChannel(World, Grave, 2.0f, 0.05f, [](float) {});
	const float ConeTurned = DegreesBetween(Grave->SiphonFacing(), FVector(1.0, 0.0, 0.0));
	// READ FROM THE SPLINE'S OWN POINTS, WHICH ARE WHAT THE PACK'S EFFECT SAMPLES. Until 2026-12-12 the actor was turned
	// and this read the actor's facing; in the packaged game the drawing did not turn (the owner: "it stays pointing where
	// he initially casts it").
	const float Off = Grave->SiphonStream() ? DegreesBetween(Grave->SiphonStream()->Pointing(), Grave->SiphonFacing())
											: 180.0f;
	TestTrue(FString::Printf(TEXT("set-up: the cone has turned after the player: %.1f degrees"), ConeTurned),
			 ConeTurned > 80.0f);
	TestEqual(FString::Printf(TEXT("**the effect turned with it: %.2f degrees off the cone**"), Off), Off, 0.0f, 0.5f);
	if (const ACataclysmSplineEffect* Turned = Grave->SiphonStream())
	{
		TestEqual(TEXT("**still starting at the floor under the boss**"), Turned->Start(),
				  ACataclysmEnemyController::FloorUnder(Grave, Grave->GetActorLocation()), 1.0);
		TestEqual(TEXT("**still 14 m long**"), Turned->LengthCm(), Attacks::SiphonLengthCm, 1.0f);
		TestEqual(TEXT("**turned by moving its points: the actor itself has not turned**"),
				  DegreesBetween(Turned->GetActorForwardVector(), ActorFacingAtFirst), 0.0f, 0.5f);
	}
	TestEqual(TEXT("**the same effect, not a new one each frame**"), ACataclysmSplineEffect::TimesDrawn - DrawnBefore, 1);

	// THE CHANNEL ENDS: THE EFFECT IS GONE, WITH THE CONE.
	World->TimeSeconds += Attacks::SiphonChannelSeconds;
	Grave->StepTheSiphon(0.0f);
	TestFalse(TEXT("set-up: that channel is over"), Grave->IsSiphoning());
	const bool bGoneAtTheEnd = Grave->SiphonStream() == nullptr;
	TestTrue(TEXT("**when it ends, the effect is gone**"), bGoneAtTheEnd);
	TestTrue(TEXT("**and the actor is destroyed, not only forgotten**"), !Held.IsValid() || Held->IsActorBeingDestroyed());
	TestNull(TEXT("**as the cone is**"), Grave->SiphonCone());

	// WHERE THE PACK IS, ITS SYSTEM WAS LOADED AND HANDED TO THE EFFECT.
	const bool bPackHere = LoadObject<UObject>(nullptr, ACataclysmSplineEffect::SiphonSystemPath, nullptr, LOAD_NoWarn)
		!= nullptr;
	if (bPackHere)
	{
		AimAndBegin(World, Grave, Target);
		TestTrue(TEXT("**the pack's system was handed to the effect**"),
				 Grave->SiphonStream() && Grave->SiphonStream()->bAskedForTheSystem);
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the _SplineVFX pack is not here, so whether its system is handed to the effect cannot be read"));
	}
	AddInfo(FString::Printf(TEXT("SOUL SIPHON EFFECT: drawn %d time(s), %.0f cm, for %s; %.2f degrees off a "
								 "cone turned %.1f; gone at the end: %s; pack here: %s"),
							ACataclysmSplineEffect::TimesDrawn - DrawnBefore, Attacks::SiphonLengthCm, *Asked.ToString(),
							Off, ConeTurned, bGoneAtTheEnd ? TEXT("yes") : TEXT("no"),
							bPackHere ? TEXT("yes") : TEXT("no")));
	return true;
}

/**
 * THE SOUL SIPHON'S CONE SWEEPS ITS FILL OVER THE 1.1 S WARNING, AND IS TAKEN AWAY AS THE CHANNEL BEGINS. Until 2026-12-12
 * the cone was given the warning and the channel together, so its fill took 5.35 s to reach the tip and showed "not yet"
 * where the channel already struck: the owner was struck at 14.3 m with the fill at 8.1 m. From then it was painted whole
 * for the channel, until the owner, 2026-12-13: "I want to remove the ground marker once he's actually firing the beam
 * though. It looks goofy right now and the beam is pretty obvious on its own, we don't need the warning indicator".
 * Aimed, the cone is drawn for the warning and one thinking interval, unlanded. As the channel begins it is gone and the
 * beam is drawn. Prints "SOUL SIPHON FILL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSoulSiphonFillTest,
	"Cataclysm.BossFloor.TheSoulSiphonConeSweepsItsFillOverTheWarningAndIsGoneWhenTheChannelBegins",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSoulSiphonFillTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSoulSiphonTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinned NeverCritical(TEXT("Cataclysm.CritRoll"), 100.0f);
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector BossAt = SiphonBossAt(Mode);
	PutAt(Grave, BossAt);
	Grave->SetActorRotation(FRotator::ZeroRotator);
	PutAt(Target, BossAt + FVector(600.0, 0.0, 0.0));

	// AIMED: THE WARNING'S CONE, ITS FILL SWEEPING OVER THE WARNING.
	Grave->AimTheSiphon(Target);
	ACataclysmTelegraphMarker* Cone = Grave->SiphonCone();
	if (!TestNotNull(TEXT("set-up: aimed, its cone is drawn"), Cone))
	{
		return false;
	}
	const float WarningLife = Cone->GetLifeSpan();
	TestEqual(TEXT("**aimed, the cone is drawn for the warning and one thinking interval, not the channel too**"), WarningLife,
			  Attacks::SiphonWarningSeconds + ACataclysmEnemyController::ThinkIntervalSeconds, 0.01f);
	TestTrue(TEXT("**and its fill is not yet painted whole**"), Cone->LandedColourHex.IsEmpty());

	// THE CHANNEL BEGINS: THE CONE IS GONE AND THE BEAM IS DRAWN.
	const TWeakObjectPtr<ACataclysmTelegraphMarker> Warned = Cone;
	World->TimeSeconds += Attacks::SiphonWarningSeconds;
	Grave->BeginTheSiphon();
	TestTrue(TEXT("set-up: the channel has begun"), Grave->IsSiphoning());
	TestNull(TEXT("**as the channel begins, no cone is held**"), Grave->SiphonCone());
	const bool bConeGone = !Warned.IsValid() || Warned->IsActorBeingDestroyed();
	TestTrue(TEXT("**and the warning's cone is taken off the ground**"), bConeGone);
	TestNotNull(TEXT("**while the beam is drawn**"), Grave->SiphonStream());
	AddInfo(FString::Printf(TEXT("SOUL SIPHON FILL: warning cone kept %.2f s, unlanded; at the channel the cone is %s"),
							WarningLife, bConeGone ? TEXT("gone") : TEXT("still drawn")));
	return true;
}

/**
 * A SOUL SIPHON BLOW STRIKES A BODY ONLY ONCE IT HAS STOOD IN THE CONE 0.3 S WITHOUT LEAVING IT (2026-12-12, a prototype
 * figure under the owner's "it hits you so hard so fast that you can't get out of it anyways"). The player starts 15 m
 * out on the cone's line, beyond its 14 m. Walked in to 6 m 0.1 s before the blow at 1 s, they are not struck by it, and
 * are struck by the next, at 1.5 s. Walked in 0.3 s before the blow at 1 s, they are struck by it. Prints "SOUL SIPHON
 * GRACE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSoulSiphonGraceTest,
	"Cataclysm.BossFloor.ASoulSiphonBlowStrikesOnlyABodyThatHasStoodInTheConeThreeTenthsOfASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSoulSiphonGraceTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSoulSiphonTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinned NeverCritical(TEXT("Cataclysm.CritRoll"), 100.0f);
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector BossAt = SiphonBossAt(Mode);
	PutAt(Grave, BossAt);
	Grave->SetActorRotation(FRotator::ZeroRotator);
	TestEqual(TEXT("**the figure is 0.3 s**"), Attacks::SiphonGraceSeconds, 0.3f);
	const FVector Outside = BossAt + FVector(1500.0, 0.0, 0.0);
	const FVector Inside = BossAt + FVector(600.0, 0.0, 0.0);

	// ONE CHANNEL WITH THE PLAYER WALKED IN AT `EnterAt`: the blows on them by 1.0 s and by 1.5 s.
	auto Run = [&](float EnterAt, int32& ByOne, int32& ByOneAndAHalf)
	{
		PutAt(Target, Outside);
		AimAndBegin(World, Grave, Target);
		ByOne = -1;
		ByOneAndAHalf = -1;
		// CALLED BEFORE EACH STEP: on the call where `Ran` is 1.05 s the count is the one after the step at 1.0 s.
		RunTheChannel(World, Grave, 1.6f, 0.05f, [&](float Ran)
		{
			if (FMath::IsNearlyEqual(Ran, EnterAt, 0.001f))
			{
				PutAt(Target, Inside);
			}
			if (FMath::IsNearlyEqual(Ran, 1.05f, 0.001f))
			{
				ByOne = Grave->SiphonBlowsOnThePlayer();
			}
			if (FMath::IsNearlyEqual(Ran, 1.55f, 0.001f))
			{
				ByOneAndAHalf = Grave->SiphonBlowsOnThePlayer();
			}
		});
		Grave->StepTheSiphon(0.0f);
		World->TimeSeconds += Attacks::SiphonChannelSeconds;
		Grave->StepTheSiphon(0.0f);
	};

	int32 LateByOne = 0;
	int32 LateByOneAndAHalf = 0;
	Run(0.9f, LateByOne, LateByOneAndAHalf);
	TestEqual(TEXT("**walked in 0.1 s before the blow at 1 s, it does not strike them**"), LateByOne, 0);
	TestEqual(TEXT("**the next, at 1.5 s, does**"), LateByOneAndAHalf, 1);

	int32 EarlyByOne = 0;
	int32 EarlyByOneAndAHalf = 0;
	Run(0.7f, EarlyByOne, EarlyByOneAndAHalf);
	TestEqual(TEXT("**walked in 0.3 s before the blow at 1 s, it strikes them**"), EarlyByOne, 1);
	TestEqual(TEXT("**and the next as well**"), EarlyByOneAndAHalf, 2);
	AddInfo(FString::Printf(TEXT("SOUL SIPHON GRACE: in 0.1 s before the 1 s blow: %d by 1 s, %d by 1.5 s; in 0.3 s before: "
								 "%d by 1 s, %d by 1.5 s"),
							LateByOne, LateByOneAndAHalf, EarlyByOne, EarlyByOneAndAHalf));
	return true;
}

/**
 * A SOUL SIPHON THAT HELD THE PLAYER FOR 2 S IN ALL GAINS THE BOSS A SOUL, AND ONE THAT HELD THEM LESS DOES NOT (row 6). A
 * player who stands in the cone for the whole channel is held about 4 s, and the boss goes from two Souls to three; while
 * they are held the tether is drawn from the boss to them. A player who leaves the cone's 14 m 1.5 s in is held about
 * 1.5 s, the tether goes the frame they leave, and the boss keeps two. At four Souls it keeps four. ITS BLOWS KNOCK OUT NO
 * SHARD (ruled 2026-12-10). THE HOLD IS BY POSITION (ruled 2026-12-10): a player with Ever Moving, moving in the cone,
 * whose evasion makes every one of its area blows evaded, is still held, and the boss still gains its Soul. Prints "SOUL
 * SIPHON SOUL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSoulSiphonSoulTest,
	"Cataclysm.BossFloor.ASoulSiphonThatHeldThePlayerForTwoSecondsGainsASoulAndOneThatHeldThemLessDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSoulSiphonSoulTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSoulSiphonTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinned NeverCritical(TEXT("Cataclysm.CritRoll"), 100.0f);
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector BossAt = SiphonBossAt(Mode);
	const FVector SixOut = BossAt + FVector(600.0, 0.0, 0.0);
	PutAt(Grave, BossAt);
	Grave->SetActorRotation(FRotator::ZeroRotator);
	PutAt(Target, SixOut);
	TestEqual(TEXT("set-up: it starts with two Souls"), Grave->SoulsHeld(), 2);

	// HELD THE WHOLE CHANNEL: TWO SOULS TO THREE, A THREAD TO THEM WHILE HELD, AND NO SHARD.
	bool bThreadWhileHeld = false;
	AimAndBegin(World, Grave, Target);
	RunTheChannel(World, Grave, 5.0f, 0.05f, [&](float Ran)
	{
		if (FMath::IsNearlyEqual(Ran, 1.0f, 0.001f))
		{
			bThreadWhileHeld = Grave->ThreadsRunTo() == TArray<AActor*>{Target};
		}
	});
	const float HeldWhole = Grave->LastSiphonHeldSeconds();
	TestTrue(FString::Printf(TEXT("**a player who stood in it the whole channel was held %.2f s**"), HeldWhole),
			 HeldWhole >= 3.9f);
	TestEqual(TEXT("**and the boss gains a Soul: two to three**"), Grave->SoulsHeld(), 3);
	TestTrue(TEXT("**it says so**"), Grave->LastSiphonGainedASoul());
	TestTrue(TEXT("**while they were held a thread ran from its chest to them**"), bThreadWhileHeld);
	TestEqual(TEXT("**and ended with the channel**"), Grave->ThreadsRunTo().Num(), 0);
	TestNull(TEXT("**as the cone is**"), Grave->SiphonCone());
	TestEqual(TEXT("**its blows owe no shard (ruled 2026-12-10)**"), Grave->PendingShards(), 0);
	Grave->KnockOutPendingShards();
	TestEqual(TEXT("**and none is knocked out**"), ShardsOf(Grave).Num(), 0);

	// LEFT 1.5 S IN, PAST ITS 14 M: HELD ABOUT 1.5 S, THE THREAD GONE THE FRAME THEY LEFT, AND NO SOUL.
	Grave->SetSouls(2);
	PutAt(Target, SixOut);
	bool bThreadAfterLeaving = true;
	AimAndBegin(World, Grave, Target);
	RunTheChannel(World, Grave, 5.0f, 0.05f, [&](float Ran)
	{
		if (FMath::IsNearlyEqual(Ran, 1.55f, 0.001f))
		{
			PutAt(Target, BossAt + FVector(1600.0, 0.0, 0.0));
		}
		if (FMath::IsNearlyEqual(Ran, 1.6f, 0.001f))
		{
			bThreadAfterLeaving = !Grave->ThreadsRunTo().IsEmpty();
		}
	});
	const float HeldPart = Grave->LastSiphonHeldSeconds();
	TestEqual(FString::Printf(TEXT("**a player who left 1.5 s in was held %.2f s**"), HeldPart), HeldPart, 1.5f, 0.06f);
	TestFalse(TEXT("**the thread went the frame they left**"), bThreadAfterLeaving);
	TestEqual(TEXT("**and the boss keeps two Souls**"), Grave->SoulsHeld(), 2);
	TestFalse(TEXT("**it gained none**"), Grave->LastSiphonGainedASoul());

	// AT FOUR SOULS IT KEEPS FOUR.
	Grave->SetSouls(4);
	PutAt(Target, SixOut);
	AimAndBegin(World, Grave, Target);
	RunTheChannel(World, Grave, 5.0f, 0.05f, [](float) {});
	TestEqual(TEXT("**held the whole channel at four Souls, it keeps four**"), Grave->SoulsHeld(), 4);

	// EVER MOVING, MOVING IN THE CONE, EVERY AREA BLOW EVADED: STILL HELD, STILL A SOUL.
	Grave->SetSouls(2);
	UCataclysmAbilitySystemComponent* Theirs = Cast<UCataclysmAbilitySystemComponent>(Target->GetAbilitySystemComponent());
	if (!TestNotNull(TEXT("set-up: the player's ability system"), Theirs))
	{
		return false;
	}
	TMap<FName, FCataclysmStatInputs> Lines = EverMovingLines();
	TestTrue(TEXT("set-up: the shipped Ever Moving node gives its area evasion line"),
			 Lines.Contains(FName(UCataclysmDamageCalculation::EvasionAgainstAreaPercentStat)));
	if (const FCataclysmStatInputs* Evasion = Theirs->GetStatInputs(FName(TEXT("evasion"))))
	{
		Lines.Add(FName(TEXT("evasion")), *Evasion);
	}
	Theirs->SetStatInputs(MoveTemp(Lines));
	// AN AREA BLOW MEETS HALF THE CHANCE, AFTER OVERWHELM AND THE CAP. Until evasion's cap became hard on 2026-12-16 this
	// set twice every evadable blow's chance so that half of it was still above every roll. Since then an area blow meets
	// at most half of 60, 30, whatever is held, so the roll is pinned at 0, which that beats; the 200 plus the Overwhelm
	// is kept so the chance met is the cap's and not less.
	float Asked = 0.0f;
	const float Overwhelm = EvadeEveryEvadableBlow(Target, Grave, Asked);
	Asked = SetEvasion(Target, 200.0f + Overwhelm);
	const CataclysmTestWorld::FScopedEvasionRoll EvadesWhatItCan(0.0f);
	PutAt(Target, SixOut);
	TArray<FCataclysmHitNotice> Seen = BlowsOn(Grave, Target, [&]
	{
		AimAndBegin(World, Grave, Target);
		RunTheChannel(World, Grave, 5.0f, 0.05f, [&](float Ran)
		{
			// MOVING IN THE CONE: TO AND FRO ALONG ITS MIDDLE, 5.5 TO 6.5 M OUT.
			PutAt(Target, BossAt + FVector(600.0 + 50.0 * FMath::Sin(Ran * 6.0f), 0.0, 0.0));
			Theirs->NoteMovedMetres(0.3f);
		});
	});
	int32 Evaded = 0;
	for (const FCataclysmHitNotice& One : Seen)
	{
		Evaded += One.bEvaded ? 1 : 0;
	}
	const float HeldMoving = Grave->LastSiphonHeldSeconds();
	TestEqual(TEXT("set-up: 8 blows struck at them"), Seen.Num(), 8);
	TestEqual(TEXT("set-up: Ever Moving evaded every one"), Evaded, 8);
	TestTrue(FString::Printf(TEXT("**every blow evaded, they were still held %.2f s**"), HeldMoving), HeldMoving >= 3.9f);
	TestEqual(TEXT("**and the boss still gains its Soul**"), Grave->SoulsHeld(), 3);
	AddInfo(FString::Printf(TEXT("SOUL SIPHON SOUL: whole channel held %.2f s, Souls 2 to 3, shards 0; left "
								 "at 1.55 s held %.2f s, Souls 2; at four, 4; Ever Moving with evasion %.1f asked: %d of %d "
								 "blows evaded, held %.2f s, Souls 2 to %d"),
							HeldWhole, HeldPart, Asked, Evaded, Seen.Num(), HeldMoving, Grave->SoulsHeld()));
	return true;
}

/**
 * A SOUL SIPHON IS ANSWERED BY CIRCLING INSIDE 7.5 M OR STANDING PAST 14 M (row 6's "Come within 7.5 m and circle it, which
 * is faster than the cone turns; or get further than 14 m away"). A player circling it 6 m out at 5.92 m a second turns
 * round it at 56.5 degrees a second against the cone's 45: the cone, starting on them, loses them and they are held less
 * than 2 s, so no Soul. A player standing 15 m out is never struck. Prints "SOUL SIPHON ANSWERS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSoulSiphonAnswerTest,
	"Cataclysm.BossFloor.ASoulSiphonIsAnsweredByCirclingInsideSevenAndAHalfMetresOrStandingPastFourteen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSoulSiphonAnswerTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSoulSiphonTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinned NeverCritical(TEXT("Cataclysm.CritRoll"), 100.0f);
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector BossAt = SiphonBossAt(Mode);
	PutAt(Grave, BossAt);
	Grave->SetActorRotation(FRotator::ZeroRotator);

	// CIRCLING 6 M OUT AT 5.92 M A SECOND: 56.5 DEGREES A SECOND ROUND IT, AGAINST THE CONE'S 45.
	constexpr float RadiusCm = 600.0f;
	constexpr float SpeedCmPerSecond = 592.0f;
	const float PlayerDegreesPerSecond = FMath::RadiansToDegrees(SpeedCmPerSecond / RadiusCm);
	PutAt(Target, BossAt + FVector(RadiusCm, 0.0, 0.0));
	AimAndBegin(World, Grave, Target);
	float LostAt = -1.0f;
	RunTheChannel(World, Grave, 5.0f, 0.05f, [&](float Ran)
	{
		const float Around = FMath::DegreesToRadians(PlayerDegreesPerSecond * Ran);
		PutAt(Target, BossAt + FVector(RadiusCm * FMath::Cos(Around), RadiusCm * FMath::Sin(Around), 0.0));
		if (LostAt < 0.0f && Ran > 0.1f && Grave->ThreadsRunTo().IsEmpty())
		{
			LostAt = Ran;
		}
	});
	const float HeldCircling = Grave->LastSiphonHeldSeconds();
	const int32 BlowsCircling = Grave->SiphonBlowsOnThePlayer();
	TestTrue(FString::Printf(TEXT("set-up: the player turns round it faster than the cone does: %.1f against %.0f degrees a "
								  "second"),
							 PlayerDegreesPerSecond, Attacks::SiphonTurnDegreesPerSecond),
			 PlayerDegreesPerSecond > Attacks::SiphonTurnDegreesPerSecond);
	TestTrue(FString::Printf(TEXT("**circling 6 m out at 5.92 m a second, they are held less than 2 s: %.2f s**"),
							 HeldCircling),
			 HeldCircling < Attacks::SiphonHoldSecondsForASoul);
	TestEqual(TEXT("**and the boss gains no Soul**"), Grave->SoulsHeld(), 2);

	// STANDING 15 M OUT: NEVER STRUCK.
	PutAt(Target, BossAt + FVector(1500.0, 0.0, 0.0));
	const float Before = PoolOf(Target);
	AimAndBegin(World, Grave, Target);
	RunTheChannel(World, Grave, 5.0f, 0.05f, [](float) {});
	TestEqual(TEXT("**a player standing 15 m out is never struck**"), Grave->SiphonBlowsOnThePlayer(), 0);
	TestEqual(TEXT("**loses nothing**"), PoolOf(Target), Before);
	TestEqual(TEXT("**is never held**"), Grave->LastSiphonHeldSeconds(), 0.0f);
	TestEqual(TEXT("**and the boss gains no Soul**"), Grave->SoulsHeld(), 2);
	AddInfo(FString::Printf(TEXT("SOUL SIPHON ANSWERS: circling 6 m out at 5.92 m/s, %.1f degrees a second against the "
								 "cone's %.0f: lost at %.2f s, held %.2f s, %d blows, Souls %d; standing 15 m out: %d blows, "
								 "held %.2f s"),
							PlayerDegreesPerSecond, Attacks::SiphonTurnDegreesPerSecond, LostAt, HeldCircling,
							BlowsCircling, 2, Grave->SiphonBlowsOnThePlayer(), Grave->LastSiphonHeldSeconds()));
	return true;
}

/**
 * HOW OFTEN THE DEATH BOSS'S OWN BRAIN CASTS SOUL SIPHON, TRIED BEFORE ITS OTHER ABILITIES (the coordinating session's
 * ruling of 2026-12-10). Its brain runs for 60 s of the world's own frames against a player standing still, the Harvest
 * put off and the player kept alive. With the boss held in place, at 6 m and at 11 m, the player put back after a drag,
 * it casts the Siphon at least once. With the boss walking at a player standing 11 m off, the nearest to play, it casts
 * it at least twice: when the Siphon was last in its order it cast it 0 times there, which is why the ruling was made.
 * Every attack's count is printed beside the Siphon's. Prints "SIPHON CADENCE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSoulSiphonCadenceTest,
	"Cataclysm.BossFloor.TheDeathBosssBrainCastsSoulSiphonWithinSixtySecondsAtSixAndAtElevenMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSoulSiphonCadenceTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSoulSiphonTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});

	struct FCase
	{
		const TCHAR* Name;
		float StartCm;
		bool bHeldInPlace;
	};
	const FCase Cases[] = {{TEXT("6 m"), 600.0f, true}, {TEXT("11 m"), 1100.0f, true},
						   {TEXT("walking from 11 m"), 1100.0f, false}};
	constexpr float FrameSeconds = 0.05f;
	constexpr int32 Frames = 1200;
	const double Started = FPlatformTime::Seconds();
	FString Seen;
	for (const FCase& Case : Cases)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a test world was created"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FBossFloorPlayer Player(World);
		const FBossFloorScene Scene = MakeBossFloorScene(World);
		if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
			|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
		{
			return false;
		}
		ACataclysmDungeonGameMode* Mode = Scene.Mode;
		Grave_t* Grave = GraveBossIn(Mode);
		ACataclysmEnemyController* Brain = Grave ? Cast<ACataclysmEnemyController>(Grave->GetController()) : nullptr;
		if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard, with its brain"), Brain))
		{
			return false;
		}
		HoldTheBossAt(Grave, 1.0f);
		Beat(Mode);
		ACataclysmPlayerCharacter* Target = Player.Character;
		Toughen(Target);
		const FVector BossAt = SiphonBossAt(Mode);
		const FVector Stands = BossAt + FVector(Case.StartCm, 0.0, 0.0);
		PutAt(Grave, BossAt);
		Grave->SetActorRotation(FRotator::ZeroRotator);
		PutAt(Target, Stands);
		const float Begun = static_cast<float>(World->GetTimeSeconds());

		TMap<int32, int32> Casts;
		float FirstSiphon = -1.0f;
		int32 Was = INDEX_NONE;
		int32 Drags = 0;
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			// THE HARVEST PUT OFF, so the count is of its other attacks; AND THE PLAYER KEPT ALIVE.
			Grave->PutOffTheHarvestUntil(static_cast<float>(World->GetTimeSeconds()) + 1000.0f);
			HoldTheBossAt(Grave, 1.0f);
			if (Frame % 20 == 0)
			{
				Toughen(Target);
			}
			++GFrameCounter;
			World->Tick(LEVELTICK_All, FrameSeconds);
			const int32 Now = Brain->WindingUpAbility;
			if (Now != INDEX_NONE && Now != Was)
			{
				Casts.FindOrAdd(Now) += 1;
				if (Now == Grave_t::GraveSoulSiphonAbility && FirstSiphon < 0.0f)
				{
					FirstSiphon = static_cast<float>(World->GetTimeSeconds()) - Begun;
				}
			}
			Was = Now;
			if (Case.bHeldInPlace)
			{
				PutAt(Grave, BossAt);
				if (FVector::Dist2D(Target->GetActorLocation(), Stands) > 1.0)
				{
					++Drags;
					PutAt(Target, Stands);
				}
			}
		}
		const int32 Siphons = Casts.FindRef(Grave_t::GraveSoulSiphonAbility);
		if (Case.bHeldInPlace)
		{
			TestTrue(FString::Printf(TEXT("**at %s, its brain casts Soul Siphon at least once in 60 s: %d**"), Case.Name, Siphons),
					 Siphons >= 1);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("**%s, its brain casts Soul Siphon at least twice in 60 s: %d**"), Case.Name, Siphons),
					 Siphons >= 2);
		}
		Seen += FString::Printf(TEXT("%s%s: %d casts, first at %.2f s (Cleave %d, Soulfall %d, Grasp %d; %d drags put back)"),
								Seen.IsEmpty() ? TEXT("") : TEXT("; "), Case.Name, Siphons, FirstSiphon,
								Casts.FindRef(Grave_t::DreadCleaveAbility), Casts.FindRef(Grave_t::SoulfallAbility),
								Casts.FindRef(Grave_t::GraveGraspAbility), Drags);
	}
	AddInfo(FString::Printf(TEXT("SIPHON CADENCE (60 s of world frames at %.2f s each; boss held in place in the first two, "
								 "Harvest pinned off, player kept alive and put back after a drag): %s; ran in %.1f s"),
							FrameSeconds, *Seen, FPlatformTime::Seconds() - Started));
	return true;
}


#include "AbilitySystem/CataclysmSkillShape.h"
#include "Character/CataclysmEnemyModifiers.h"

/**
 * THE DEATH BOSS KEEPS ITS MODIFIER ROWS WHILE IT CHANNELS SOUL SIPHON. The coordinating session's ruling of 2026-12-10:
 * the boss is attacking while it channels, so the channel stops its brain (`IsChannellingItsOwnAttack`) and not
 * `TakesNoHostileAction`, which pauses a wearer's rows. Given Soul Tether, the clearest row (defensive), a blow the player
 * lands on it 1 s into the channel lays a tenth of the health it took back on the player, as a Soul Tether. And its brain
 * starts nothing and does not stop the channel. Prints "SOUL SIPHON KEEPS ITS ROWS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorSoulSiphonRowsTest,
	"Cataclysm.BossFloor.TheDeathBossKeepsItsModifierRowsWhileItChannelsSoulSiphon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorSoulSiphonRowsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSoulSiphonTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinned NeverCritical(TEXT("Cataclysm.CritRoll"), 100.0f);
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	ACataclysmEnemyController* Brain = Grave ? Cast<ACataclysmEnemyController>(Grave->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave)
		|| !TestNotNull(TEXT("set-up: the boss has its brain"), Brain))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector BossAt = SiphonBossAt(Mode);
	PutAt(Grave, BossAt);
	Grave->SetActorRotation(FRotator::ZeroRotator);
	PutAt(Target, BossAt + FVector(600.0, 0.0, 0.0));
	Grave->ModifierRows.AddUnique(FName(UCataclysmEnemyModifiers::SoulTetherRow));
	const FGameplayTag Tether = UCataclysmSkillShapes::StatusTagFor(TEXT("Soul Tether"));
	if (!TestTrue(TEXT("set-up: the Soul Tether status exists"), Tether.IsValid())
		|| !TestTrue(TEXT("set-up: the boss carries Soul Tether"),
					 UCataclysmEnemyModifiers::CarriedBy(Grave, UCataclysmEnemyModifiers::SoulTetherRow)))
	{
		return false;
	}

	AimAndBegin(World, Grave, Target);
	RunTheChannel(World, Grave, 1.0f, 0.05f, [](float) {});
	if (!TestTrue(TEXT("set-up: 1 s in, it is still channelling"), Grave->IsSiphoning()))
	{
		return false;
	}
	TestTrue(TEXT("**while it channels, it is channelling its own attack**"), Grave->IsChannellingItsOwnAttack());
	TestFalse(TEXT("**and it is not a creature that takes no hostile action**"), Grave->TakesNoHostileAction());

	const ECataclysmBrainAction Thought = Brain->Think();
	TestEqual(TEXT("**its brain stands it still**"), static_cast<int32>(Thought),
			  static_cast<int32>(ECataclysmBrainAction::Idle));
	TestEqual(TEXT("**and starts nothing new**"), Brain->WindingUpAbility, static_cast<int32>(INDEX_NONE));
	TestTrue(TEXT("and the channel goes on"), Grave->IsSiphoning());

	TestFalse(TEXT("set-up: the player carries no Soul Tether before the blow"),
			  UCataclysmSkillEffects::HasTag(Target, Tether));
	const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Grave);
	if (!TestNotNull(TEXT("set-up: the boss's ability system"), System))
	{
		return false;
	}
	const float Before = System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	FCataclysmHitDelivery Delivery;
	Delivery.bCannotBeEvaded = true;
	Delivery.bCannotCriticallyStrike = true;
	UCataclysmSkillEffects::ApplyDirectDamage(Target, Grave, 400.0f, Delivery);
	const float Lost = Before - System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	if (!TestTrue(*FString::Printf(TEXT("set-up: the player's blow took %.2f of its health"), Lost), Lost > 1.0f))
	{
		return false;
	}
	UCataclysmSkillEffects::FRunningAilment Running;
	const bool bTethered = UCataclysmSkillEffects::RunningAilmentOn(Target, Tether, Running);
	const float ToCome = bTethered ? Running.DamagePerSecond * Running.SecondsLeft : 0.0f;
	TestTrue(TEXT("**the player struck it during the channel and carries its Soul Tether**"), bTethered);
	TestEqual(TEXT("**a tenth of the health it lost is to come**"), ToCome,
			  Lost * UCataclysmEnemyModifiers::SoulTetherShareOfHealthLost, 0.05f);

	AddInfo(FString::Printf(TEXT("SOUL SIPHON KEEPS ITS ROWS: 1 s into the channel, brain %d (Idle %d), a 400 blow took "
								 "%.2f and Soul Tether laid %.2f to come"),
							static_cast<int32>(Thought), static_cast<int32>(ECataclysmBrainAction::Idle), Lost, ToCome));
	RunTheChannel(World, Grave, 5.0f, 0.05f, [](float) {});
	return true;
}

// ROW 11 OF THE DEATH BOSS: AN EMBER AND A MARKED GRAVE FOR EVERY ORDINARY HEADSTONE ACTIVATION, AND AN ARROW AT THE SCREEN'S
// EDGE FOR AN ACTIVE HEADSTONE OFF SCREEN. The coordinating session accepted the plan and ruled D1 to D3 on 2026-12-10.
#include "Interface/CataclysmOffScreenArrow.h"

namespace CataclysmHeadstoneEmberTest
{
	using namespace CataclysmGraveChannelTest;

	/** One ordinary activation: the headstone it made active, or INDEX_NONE, and the world time it was made. */
	struct FOrdinaryActivation
	{
		int32 Index = INDEX_NONE;
		double At = 0.0;
	};

	/** The fight's first two made active at full health, then one ordinary activation at 89%. */
	FOrdinaryActivation ActivateOneAtEightyNine(ACataclysmDungeonGameMode* Mode, ACataclysmGraveGatekeeperCharacter* Grave)
	{
		HoldTheBossAt(Grave, 1.0f);
		Beat(Mode);
		const TArray<int32> Before = InState(Mode, ECataclysmHeadstoneState::Active);
		HoldTheBossAt(Grave, 0.89f);
		Beat(Mode);
		const TArray<int32> New = NewlyActive(Mode, Before);
		FOrdinaryActivation Out;
		Out.At = Mode->GetWorld()->GetTimeSeconds();
		Out.Index = New.Num() == 1 ? New[0] : INDEX_NONE;
		return Out;
	}
}

/**
 * AN ORDINARY ACTIVATION (ROW 11): "Becoming active: a soul ember flies from the Gatekeeper to it over 1.5 s while its
 * grave is marked." At 89%: the headstone is active at once (ruling D2), an ember flies from the boss to it arriving 1.5 s
 * later, its grave is marked with a 3 m circle and not open; 0.01 s before the end still so; 0.01 s after, on a frame
 * that is not a beat, the grave is open, the mark gone and the ember gone. Prints "ORDINARY ACTIVATION".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorOrdinaryActivationTest,
	"Cataclysm.BossFloor.AnOrdinaryActivationSendsASoulEmberOverOneAndAHalfSecondsAndMarksItsGraveUntilItOpens",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorOrdinaryActivationTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHeadstoneEmberTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	const FOrdinaryActivation Made = ActivateOneAtEightyNine(Mode, Grave);
	if (!TestNotEqual(TEXT("set-up: one ordinary activation at 89%"), Made.Index, static_cast<int32>(INDEX_NONE)))
	{
		return false;
	}
	const TArray<ACataclysmHeadstoneCharacter*> Stones = Mode->HeadstonesNow();
	ACataclysmHeadstoneCharacter* Stone = Stones.IsValidIndex(Made.Index) ? Stones[Made.Index] : nullptr;
	if (!TestNotNull(TEXT("set-up: its headstone stands"), Stone))
	{
		return false;
	}
	TestTrue(TEXT("**it is active at once, and can be hit**"), Stone->IsActive());
	TestNull(TEXT("**its grave is not open yet**"), Mode->OpenGravesNow()[Made.Index]);
	const ACataclysmTelegraphMarker* Mark = Mode->GraveMarkNow(Made.Index);
	if (TestNotNull(TEXT("**its grave is marked**"), Mark))
	{
		TestEqual(TEXT("**3 m, the grave's own size**"), Mark->RadiusCm, FCataclysmOpenGrave::RadiusCm, 0.01f);
		TestTrue(TEXT("**at the grave's centre**"),
				 FVector::Dist2D(Mark->GetActorLocation(), GraveCentre(Mode, Made.Index)) <= 1.0);
	}
	const TArray<ACataclysmSoulEmber*> Embers = Mode->SoulEmbersNow();
	float Flight = -1.0f;
	if (TestEqual(TEXT("**one soul ember**"), Embers.Num(), 1))
	{
		TestTrue(TEXT("**from the boss**"), FVector::Dist(Embers[0]->GetActorLocation(), Grave->GetActorLocation()) <= 1.0);
		TestTrue(TEXT("**to the headstone**"), FVector::Dist(Embers[0]->Destination(), Stone->GetActorLocation()) <= 1.0);
		Flight = static_cast<float>(Embers[0]->ArrivesAtSeconds() - Made.At);
		TestEqual(FString::Printf(TEXT("**arriving 1.5 s later: %.3f**"), Flight), Flight, 1.5f, 0.01f);
	}

	World->TimeSeconds = Made.At + 1.49;
	Frame(Mode);
	Beat(Mode);
	TestNull(TEXT("**0.01 s before the end, still not open**"), Mode->OpenGravesNow()[Made.Index]);
	TestNotNull(TEXT("**and still marked**"), Mode->GraveMarkNow(Made.Index));

	World->TimeSeconds = Made.At + 1.51;
	Frame(Mode);
	TestNotNull(TEXT("**0.01 s after, on a frame, the grave is open**"), Mode->OpenGravesNow()[Made.Index]);
	TestNull(TEXT("**its mark gone**"), Mode->GraveMarkNow(Made.Index));
	TestEqual(TEXT("**and its ember gone**"), Mode->SoulEmbersNow().Num(), 0);
	AddInfo(FString::Printf(TEXT("ORDINARY ACTIVATION: headstone %d, ember flight %.3f s, open at 1.51 s"), Made.Index,
							Flight));
	return true;
}

/**
 * THE RISEN CLOCK IS NOT CHANGED: it counts from the activation, so the grave, open at 1.5 s, is open before its first
 * glow. The world clock and the beats move together a quarter second at a time. Prints "ORDINARY GLOW".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorOrdinaryActivationGlowTest,
	"Cataclysm.BossFloor.AnOrdinaryActivationsGraveIsOpenBeforeItsFirstGlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorOrdinaryActivationGlowTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHeadstoneEmberTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	const FOrdinaryActivation Made = ActivateOneAtEightyNine(Mode, Grave);
	if (!TestNotEqual(TEXT("set-up: one ordinary activation at 89%"), Made.Index, static_cast<int32>(INDEX_NONE)))
	{
		return false;
	}
	const TArray<ACataclysmHeadstoneCharacter*> Stones = Mode->HeadstonesNow();
	ACataclysmHeadstoneCharacter* Stone = Stones.IsValidIndex(Made.Index) ? Stones[Made.Index] : nullptr;
	if (!TestNotNull(TEXT("set-up: its headstone stands"), Stone))
	{
		return false;
	}
	double GlowAt = -1.0;
	bool bOpenAtGlow = false;
	for (int32 Step = 0; Step < 40 && GlowAt < 0.0; ++Step)
	{
		MoveTheClock(World, ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
		Beat(Mode);
		const TArray<float>& Glows = Mode->GraveGlowSecondsNow();
		if (Glows.IsValidIndex(Made.Index) && Glows[Made.Index] > 0.0f)
		{
			GlowAt = World->GetTimeSeconds() - Made.At;
			bOpenAtGlow = Mode->OpenGravesNow()[Made.Index] != nullptr;
		}
	}
	TestTrue(FString::Printf(TEXT("**its grave glows within 10 s: at %.2f s**"), GlowAt), GlowAt > 0.0);
	TestTrue(TEXT("**after the 1.5 s**"), GlowAt > FCataclysmOpenGrave::BecomingActiveSeconds);
	TestTrue(TEXT("**and its grave is open when it first glows**"), bOpenAtGlow);
	AddInfo(FString::Printf(TEXT("ORDINARY GLOW: headstone %d first glows %.2f s after its activation, grave open %s"),
							Made.Index, GlowAt, bOpenAtGlow ? TEXT("yes") : TEXT("no")));
	return true;
}

/**
 * THE FIGHT'S FIRST TWO HEADSTONES ARE ACTIVE FROM THE START (ruling D1): their graves open on the first beat, with no
 * ember and no mark.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorStartingHeadstonesTest,
	"Cataclysm.BossFloor.TheFightsFirstTwoHeadstonesOpenAtOnceWithNoEmberAndNoMark",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorStartingHeadstonesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHeadstoneEmberTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	const TArray<int32> Active = InState(Mode, ECataclysmHeadstoneState::Active);
	if (!TestEqual(TEXT("set-up: two active"), Active.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("**their graves are open at once**"), OpenAt(Mode) == Active);
	for (const int32 Index : Active)
	{
		TestNull(TEXT("**unmarked**"), Mode->GraveMarkNow(Index));
	}
	TestEqual(TEXT("**and no ember flies**"), Mode->SoulEmbersNow().Num(), 0);
	return true;
}

/**
 * A HEADSTONE BROKEN DURING ITS 1.5 S: its mark goes on the next beat and its grave never opens.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorBrokenDuringMarkTest,
	"Cataclysm.BossFloor.BreakingAHeadstoneDuringItsMarkRemovesTheMarkAndItsGraveNeverOpens",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorBrokenDuringMarkTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHeadstoneEmberTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	const FOrdinaryActivation Made = ActivateOneAtEightyNine(Mode, Grave);
	if (!TestNotEqual(TEXT("set-up: one ordinary activation at 89%"), Made.Index, static_cast<int32>(INDEX_NONE)))
	{
		return false;
	}
	const TArray<ACataclysmHeadstoneCharacter*> Stones = Mode->HeadstonesNow();
	ACataclysmHeadstoneCharacter* Stone = Stones.IsValidIndex(Made.Index) ? Stones[Made.Index] : nullptr;
	if (!TestNotNull(TEXT("set-up: its headstone stands"), Stone))
	{
		return false;
	}
	Break(Player.Character, Stone);
	Frame(Mode);
	Beat(Mode);
	TestEqual(TEXT("set-up: it is broken"), static_cast<int32>(Mode->HeadstoneStatesNow()[Made.Index]),
			  static_cast<int32>(ECataclysmHeadstoneState::Broken));
	TestNull(TEXT("**its mark goes**"), Mode->GraveMarkNow(Made.Index));
	World->TimeSeconds = Made.At + 1.51;
	Frame(Mode);
	Beat(Mode);
	TestNull(TEXT("**and its grave never opens**"), Mode->OpenGravesNow()[Made.Index]);
	return true;
}

/**
 * THE BOSS KILLED DURING AN ORDINARY ACTIVATION'S 1.5 S: every grave closes, the mark goes, and none opens after.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorBossDeathDuringMarkTest,
	"Cataclysm.BossFloor.TheBosssDeathDuringAMarkLeavesNoGraveOpenAndNoMark",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorBossDeathDuringMarkTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHeadstoneEmberTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	const FOrdinaryActivation Made = ActivateOneAtEightyNine(Mode, Grave);
	if (!TestNotEqual(TEXT("set-up: one ordinary activation at 89%"), Made.Index, static_cast<int32>(INDEX_NONE)))
	{
		return false;
	}
	const TArray<ACataclysmHeadstoneCharacter*> Stones = Mode->HeadstonesNow();
	ACataclysmHeadstoneCharacter* Stone = Stones.IsValidIndex(Made.Index) ? Stones[Made.Index] : nullptr;
	if (!TestNotNull(TEXT("set-up: its headstone stands"), Stone))
	{
		return false;
	}
	Kill(Player.Character, Grave);
	TestTrue(TEXT("set-up: the boss is dead"), UCataclysmSkillEffects::IsDead(Grave));
	Frame(Mode);
	Beat(Mode);
	TestNull(TEXT("**the mark goes**"), Mode->GraveMarkNow(Made.Index));
	World->TimeSeconds = Made.At + 1.51;
	Frame(Mode);
	Beat(Mode);
	TestEqual(TEXT("**and no grave is open**"), OpenAt(Mode).Num(), 0);
	return true;
}

/**
 * WHAT THE ARROWS POINT AT (row 11, "an arrow at the edge of the screen when it is off screen"): the two active of 24,
 * and not the 22 inactive; an ordinary activation's from its activation (ruling D3); not a broken one, from its death;
 * and none once the boss is dead. Prints "HEADSTONE ARROWS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorHeadstoneArrowListTest,
	"Cataclysm.BossFloor.TheArrowPointsAtActiveHeadstonesAndNotAtInactiveOrBrokenOnes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorHeadstoneArrowListTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHeadstoneEmberTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	const FOrdinaryActivation Made = ActivateOneAtEightyNine(Mode, Grave);
	if (!TestNotEqual(TEXT("set-up: one ordinary activation at 89%"), Made.Index, static_cast<int32>(INDEX_NONE)))
	{
		return false;
	}
	const TArray<ACataclysmHeadstoneCharacter*> Stones = Mode->HeadstonesNow();
	ACataclysmHeadstoneCharacter* Stone = Stones.IsValidIndex(Made.Index) ? Stones[Made.Index] : nullptr;
	if (!TestNotNull(TEXT("set-up: its headstone stands"), Stone))
	{
		return false;
	}
	auto Pointed = [Mode]()
	{
		TArray<ACataclysmHeadstoneCharacter*> Out = UCataclysmOffScreenArrow::HeadstonesToPointAt(Mode);
		Out.Sort();
		return Out;
	};
	TArray<ACataclysmHeadstoneCharacter*> Active;
	for (const int32 Index : InState(Mode, ECataclysmHeadstoneState::Active))
	{
		Active.Add(Stones[Index]);
	}
	Active.Sort();
	const int32 AtFirst = Pointed().Num();
	TestEqual(TEXT("set-up: 24 headstones"), Stones.Num(), 24);
	TestTrue(TEXT("**it points at the three active, and at none of the 21 inactive**"), Pointed() == Active);
	TestTrue(TEXT("**including the one made active this moment, in its 1.5 s**"), Pointed().Contains(Stone));

	Break(Player.Character, Stone);
	TestFalse(TEXT("**not at a broken one, from its death, before the beat takes it off the floor**"),
			  Pointed().Contains(Stone));
	const int32 AfterBreak = Pointed().Num();
	Frame(Mode);
	Beat(Mode);
	TestEqual(TEXT("**nor after the beat**"), Pointed().Num(), AtFirst - 1);

	Kill(Player.Character, Grave);
	TestEqual(TEXT("**and at none once the boss is dead**"), Pointed().Num(), 0);
	AddInfo(FString::Printf(TEXT("HEADSTONE ARROWS: %d of %d, %d after one broke, 0 with the boss dead"), AtFirst, Stones.Num(),
							AfterBreak));
	return true;
}

/**
 * CONTROL: THE WAR ARENA, taken through 90% and 70%, has no headstone, sends no soul ember, marks no grave and points
 * no arrow. Row 11 belongs to the Death arena alone.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorWarNoHeadstoneEmberTest,
	"Cataclysm.BossFloor.TheWarArenaHasNoSoulEmberNoGraveMarkAndNoHeadstoneArrow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorWarNoHeadstoneEmberTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHeadstoneEmberTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::War))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds a Gatekeeper"), Boss)
		|| !TestNull(TEXT("set-up: not the Gatekeeper of the graveyard"), Cast<ACataclysmGraveGatekeeperCharacter>(Boss)))
	{
		return false;
	}
	for (const float Share : {1.0f, 0.89f, 0.69f})
	{
		HoldTheBossAt(Boss, Share);
		Beat(Mode);
	}
	MoveTheClock(World, 3.0);
	Frame(Mode);
	Beat(Mode);
	TestEqual(TEXT("**no headstone**"), Mode->HeadstonesNow().Num(), 0);
	TestEqual(TEXT("**no soul ember**"), Mode->SoulEmbersNow().Num(), 0);
	TestNull(TEXT("**no grave mark**"), Mode->GraveMarkNow(0));
	TestEqual(TEXT("**no headstone arrow**"), UCataclysmOffScreenArrow::HeadstonesToPointAt(Mode).Num(), 0);
	return true;
}

/**
 * THE DEATH BOSS KEEPS ITS MODIFIER ROWS WHILE IT HARVESTS AND WHILE IT STANDS AFTER A MISSED HARVEST. The coordinating
 * session's ruling of 2026-12-10: both are the boss channelling its own attack, as Soul Siphon is, so they stop its brain
 * (`IsChannellingItsOwnAttack`) and not `TakesNoHostileAction`, which pauses a wearer's rows. Given Soul Tether, a blow
 * the player lands on it half a second into the Harvest lays a tenth of the health it took back on the player; after a
 * Harvest that strikes no player and kills no Risen, it stands, its brain starts nothing, and a second blow lays more
 * Tether to come. Prints "HARVEST KEEPS ITS ROWS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorHarvestRowsTest,
	"Cataclysm.BossFloor.TheDeathBossKeepsItsModifierRowsWhileItHarvestsAndWhileItStandsAfterAMiss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorHarvestRowsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSoulSiphonTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinned NeverCritical(TEXT("Cataclysm.CritRoll"), 100.0f);
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	ACataclysmEnemyController* Brain = Grave ? Cast<ACataclysmEnemyController>(Grave->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave)
		|| !TestNotNull(TEXT("set-up: the boss has its brain"), Brain))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	CataclysmSoulSiphonTest::Toughen(Target);
	// THE PLAYER 20 M FROM THE BIER, so the Harvest's blow does not strike them and it is a miss.
	const FVector Bier = BierOf(Mode);
	Target->SetActorLocation(FVector(Bier.X - 2000.0, Bier.Y, Target->GetActorLocation().Z));
	Grave->ModifierRows.AddUnique(FName(UCataclysmEnemyModifiers::SoulTetherRow));
	const FGameplayTag Tether = UCataclysmSkillShapes::StatusTagFor(TEXT("Soul Tether"));
	const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Grave);
	if (!TestTrue(TEXT("set-up: the Soul Tether status exists"), Tether.IsValid())
		|| !TestTrue(TEXT("set-up: the boss carries Soul Tether"),
					 UCataclysmEnemyModifiers::CarriedBy(Grave, UCataclysmEnemyModifiers::SoulTetherRow))
		|| !TestNotNull(TEXT("set-up: the boss's ability system"), System))
	{
		return false;
	}
	const auto Strike = [&](float Damage, float& Lost, float& ToCome)
	{
		const float Before = System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotCriticallyStrike = true;
		UCataclysmSkillEffects::ApplyDirectDamage(Target, Grave, Damage, Delivery);
		Lost = Before - System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		UCataclysmSkillEffects::FRunningAilment Running;
		ToCome = UCataclysmSkillEffects::RunningAilmentOn(Target, Tether, Running)
			? Running.DamagePerSecond * Running.SecondsLeft : 0.0f;
	};

	// HALF A SECOND INTO THE HARVEST, ON ITS WAY TO THE BIER.
	Grave->BeginTheHarvest();
	Pass(World, Grave, 0.5f);
	if (!TestTrue(TEXT("set-up: 0.5 s in, it is still harvesting"), Grave->IsHarvesting()))
	{
		return false;
	}
	TestTrue(TEXT("**while it harvests, it is channelling its own attack**"), Grave->IsChannellingItsOwnAttack());
	TestFalse(TEXT("**and it is not a creature that takes no hostile action**"), Grave->TakesNoHostileAction());
	const ECataclysmBrainAction Harvesting = Brain->Think();
	TestEqual(TEXT("**its brain stands it still**"), static_cast<int32>(Harvesting),
			  static_cast<int32>(ECataclysmBrainAction::Idle));
	TestEqual(TEXT("**and starts nothing new**"), Brain->WindingUpAbility, static_cast<int32>(INDEX_NONE));
	TestTrue(TEXT("and the Harvest goes on"), Grave->IsHarvesting());
	TestFalse(TEXT("set-up: the player carries no Soul Tether before the blow"),
			  UCataclysmSkillEffects::HasTag(Target, Tether));
	float Lost = 0.0f;
	float ToCome = 0.0f;
	Strike(400.0f, Lost, ToCome);
	if (!TestTrue(*FString::Printf(TEXT("set-up: the player's blow took %.2f of its health"), Lost), Lost > 1.0f))
	{
		return false;
	}
	TestTrue(TEXT("**struck during the Harvest, it lays its Soul Tether on the player**"), ToCome > 0.0f);
	TestEqual(TEXT("**a tenth of the health it lost is to come**"), ToCome,
			  Lost * UCataclysmEnemyModifiers::SoulTetherShareOfHealthLost, 0.05f);

	// A MISSED HARVEST: NO PLAYER STRUCK AND NO RISEN KILLED, SO IT STANDS.
	Grave->StrikeWithTheHarvest();
	if (!TestTrue(TEXT("set-up: the Harvest is over and missed, so it stands"),
				  !Grave->IsHarvesting() && Grave->IsStandingAfterAMiss()))
	{
		return false;
	}
	TestTrue(TEXT("**while it stands, it is channelling its own attack**"), Grave->IsChannellingItsOwnAttack());
	TestFalse(TEXT("**and it is not a creature that takes no hostile action**"), Grave->TakesNoHostileAction());
	const ECataclysmBrainAction Standing = Brain->Think();
	TestEqual(TEXT("**its brain starts nothing while it stands**"), static_cast<int32>(Standing),
			  static_cast<int32>(ECataclysmBrainAction::Idle));
	TestEqual(TEXT("and winds nothing up"), Brain->WindingUpAbility, static_cast<int32>(INDEX_NONE));
	UCataclysmSkillEffects::FRunningAilment Left;
	const float ToComeBefore = UCataclysmSkillEffects::RunningAilmentOn(Target, Tether, Left)
		? Left.DamagePerSecond * Left.SecondsLeft : 0.0f;
	float LostStanding = 0.0f;
	float ToComeStanding = 0.0f;
	Strike(800.0f, LostStanding, ToComeStanding);
	TestTrue(*FString::Printf(TEXT("**struck while it stands, its Soul Tether still lays more on the player: %.2f to "
									"come before the blow, %.2f after**"),
							  ToComeBefore, ToComeStanding),
			 LostStanding > 1.0f && ToComeStanding > ToComeBefore + 0.05f);

	AddInfo(FString::Printf(TEXT("HARVEST KEEPS ITS ROWS: 0.5 s into the Harvest brain %d (Idle %d), a 400 blow took %.2f "
								 "and Soul Tether laid %.2f; standing after the miss brain %d, an 800 blow took %.2f and "
								 "the Tether to come went %.2f to %.2f"),
							static_cast<int32>(Harvesting), static_cast<int32>(ECataclysmBrainAction::Idle), Lost, ToCome,
							static_cast<int32>(Standing), LostStanding, ToComeBefore, ToComeStanding));
	return true;
}

#include "AbilitySystem/CataclysmMovement.h"
#include "Character/CataclysmHeadstoneCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"

/** The Death boss's Reaping: row 9, `FCataclysmDeathBossAttacks`. */
namespace CataclysmReapingTest
{
	using namespace CataclysmSoulSiphonTest;

	/**
	 * Runs the Reaping in steps of `Step`, moving the world's clock first as every test of the boss's does, until it ends
	 * or `Most` seconds pass. `After` runs AFTER each step with the seconds the Reaping has run, so what it reads is the
	 * state those seconds leave (the Siphon's `RunTheChannel` reads before its step; this one does not).
	 */
	float RunTheReaping(UWorld* World, ACataclysmGraveGatekeeperCharacter* Boss, float Most, float Step,
						TFunctionRef<void(float)> After)
	{
		float Ran = 0.0f;
		while (Boss->IsReaping() && Ran < Most - 0.0001f)
		{
			World->TimeSeconds += Step;
			Ran += Step;
			Boss->StepTheReaping(static_cast<float>(World->GetTimeSeconds()), Step);
			After(Ran);
		}
		return Ran;
	}

	/**
	 * Holds the boss at `Share` of its health, ends the phase change that crossing 35% began (`HealthChanged` refreshes the
	 * phase), and lets it rise and roar to the end, so its brain is held by neither.
	 */
	void LowerTo(ACataclysmGraveGatekeeperCharacter* Boss, float Share)
	{
		HoldTheBossAt(Boss, Share);
		Boss->PhaseChangeEndsAtSeconds = -1.0f;
		for (int32 Turn = 0; Turn < 3; ++Turn)
		{
			Boss->GetWorld()->TimeSeconds += FCataclysmDeathBossAttacks::GraveChannelSeconds + 0.01f;
			Boss->Tick(0.0f);
		}
	}

	/** The seconds its run to the steps takes from the bier, going down on its hands first. */
	float OutSeconds(ACataclysmDungeonGameMode* Mode)
	{
		return ACataclysmGraveGatekeeperCharacter::RunSecondsFor(
			FVector::Dist2D(BierOf(Mode), BierOf(Mode) + FVector(FCataclysmDeathBossAttacks::ReapingPlaceFromTheBierCm, 0.0, 0.0)),
			true);
	}

	/** The Reaping's place: 15 m from the bier towards the mausoleum (R6). */
	FVector PlaceOf(ACataclysmDungeonGameMode* Mode)
	{
		return BierOf(Mode) + FVector(FCataclysmDeathBossAttacks::ReapingPlaceFromTheBierCm, 0.0, 0.0);
	}
}

/**
 * THE REAPING BEGINS AT 15% OF THE BOSS'S HEALTH, RUNS TO THE STEPS AND STRIKES ONCE A SOUL, 2.7 S APART (row 9). Not due at
 * 16%, due at 15%. Begun from the bier, upright, with two Souls: half a second to go down on its hands, then 15 m at 9 m a
 * second, so there at 2.17 s; the doorway lit there, a 2 m by 3 m rectangle on the mausoleum's face; its 23 m reach marked
 * from the first step; two blows, at 5.27 s and 7.97 s, turned to the yard, then the doorway and the marker gone; back on
 * the bier at 10.13 s and standing until 12.63 s; the next due 20 s after its start (R2). With the player held past the
 * reach both blows miss, so its Souls go 2, 1, 0; a Reaping begun with none strikes once. Through all of it its brain is
 * held by `IsChannellingItsOwnAttack` and the boss is not passive (R5). Prints "REAPING TIMES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorReapingTimesTest,
	"Cataclysm.BossFloor.TheReapingBeginsAtFifteenPercentRunsToTheStepsAndStrikesOncePerSoulTwoPointSevenSecondsApart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorReapingTimesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmReapingTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	if (!TestTrue(TEXT("set-up: the bier"), Grave->HasTheBier()))
	{
		return false;
	}
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector Bier = BierOf(Mode);
	const FVector Place = PlaceOf(Mode);
	// THE PLAYER HELD 1 M PAST THE REACH, at the gate end on the centre line, so every blow misses.
	const FVector Past = Place - FVector(Attacks::ReapingReachCm + 100.0, 0.0, 0.0);
	PutAt(Grave, Bier);
	PutAt(Target, Past);
	TestEqual(TEXT("**its blows are an area and ranged**"), FString(Grave_t::ReapingTags),
			  FString(TEXT("Type.AOE.PointBlank, Type.Ranged")));

	// DUE AT 15% AND NOT AT 16%.
	const float Now = static_cast<float>(World->GetTimeSeconds());
	LowerTo(Grave, 0.16f);
	TestFalse(TEXT("**not due at 16% of its health**"), Grave->IsReapingDue(Now));
	LowerTo(Grave, 0.15f);
	TestTrue(TEXT("**due at 15%**"), Grave->IsReapingDue(Now));
	Grave->SetSouls(2);

	// BEGUN: THE RUN.
	const float Out = OutSeconds(Mode);
	TestEqual(TEXT("**half a second down and 15 m at 9 m a second: 2.167 s to the steps**"), Out, 2.1667f, 0.001f);
	const float Began = static_cast<float>(World->GetTimeSeconds());
	const CataclysmAbominationSeen::FAnswer Shown(/*bEveryEffectLoads=*/true);
	Grave->BeginTheReaping();
	TestTrue(TEXT("**it goes down on its hands to run**"), Grave->LastMove() == &Grave_t::Moves::UpGoesDown);
	TestNotNull(TEXT("**its reach is marked from the first step**"), Grave->ReapingReachMarker());
	TestTrue(TEXT("**the Reaping has begun**"), Grave->IsReaping());
	TestEqual(TEXT("**two Souls, two blows**"), Grave->ReapingBlowsToStrike(), 2);
	TestTrue(TEXT("**its brain is held for it (R5)**"), Grave->IsChannellingItsOwnAttack());
	TestFalse(TEXT("**and it is not passive, so its modifier rows keep working (R5)**"), Grave->TakesNoHostileAction());
	TestEqual(TEXT("**the next is 20 s after this one's start (R2)**"), Grave->NextReapingAtSeconds(), Began + 20.0f, 0.001f);
	TestFalse(TEXT("**and none is due while it runs**"), Grave->IsReapingDue(Began));

	float HalfWay = -1.0f;
	float ThereAt = -1.0f;
	float ThereCm = -1.0f;
	TArray<float> BlowAt;
	TArray<int32> SoulsAfter;
	bool bDoorwayInTheLight = false;
	bool bMarkerInTheLight = false;
	float MarkerCm = 0.0f;
	bool bPassiveSeen = false;
	bool bUnheldSeen = false;
	FVector DoorAt = FVector::ZeroVector;
	float DoorTall = 0.0f;
	float DoorWide = 0.0f;
	bool bWentUp = false;
	bool bBeat = true;
	// THE MOVEMENT BEFORE EACH BLOW: after the last one it goes down to run back in the same step.
	const Grave_t::FMove* MoveBefore = nullptr;
	float BackAt = -1.0f;
	float StoodUntil = -1.0f;
	FVector Facing = FVector::ZeroVector;
	// THE DOORWAY'S GLOW (the owner's pick of 2026-12-11): the graveyard floor this arena built draws it.
	ACataclysmDungeonFloor* Graveyard = nullptr;
	for (TActorIterator<ACataclysmDungeonFloor> It(World); It && !Graveyard; ++It)
	{
		Graveyard = It->IsGraveyard() ? *It : nullptr;
	}
	bool bGlowInTheLight = false;
	bool bAskedInTheLight = false;
	// WHETHER THE GLOW'S PACK IS HERE, read from the asset and not from the floor, so a Reaping that never reached the
	// floor cannot pass as a missing pack.
	const bool bGlowPackHere = FSoftObjectPath(ACataclysmDungeonFloor::GraveyardDoorwayGlowPath).TryLoad() != nullptr;
	RunTheReaping(World, Grave, 30.0f, 0.05f, [&](float Ran)
	{
		PutAt(Target, Past);
		bPassiveSeen = bPassiveSeen || Grave->TakesNoHostileAction();
		bUnheldSeen = bUnheldSeen || (Grave->IsReaping() && !Grave->IsChannellingItsOwnAttack());
		if (FMath::IsNearlyEqual(Ran, 1.35f, 0.001f))
		{
			HalfWay = FVector::Dist2D(Grave->GetActorLocation(), Bier);
		}
		if (ThereAt < 0.0f && Grave->IsReapingPulling())
		{
			ThereAt = Ran;
			ThereCm = FVector::Dist2D(Grave->GetActorLocation(), Place);
			bWentUp = Grave->LastMove() == &Grave_t::Moves::CreepGoesUp && Grave->StandsUpright();
			bGlowInTheLight = Graveyard && Graveyard->IsMausoleumDoorwayLit();
			bAskedInTheLight = Graveyard && Graveyard->IsMausoleumDoorwayAskedToBeLit();
			if (const ACataclysmDeviceWire* Door = Grave->ReapingDoorway())
			{
				bDoorwayInTheLight = true;
				DoorAt = Door->GetActorLocation();
				DoorTall = Door->GetLengthCm();
				DoorWide = Door->GetLine() ? Door->GetLine()->Bounds.BoxExtent.Y * 2.0f : 0.0f;
			}
			if (const ACataclysmTelegraphMarker* Marker = Grave->ReapingReachMarker())
			{
				bMarkerInTheLight = true;
				MarkerCm = Marker->RadiusCm;
			}
		}
		if (Grave->ReapingBlowsLanded() > BlowAt.Num())
		{
			BlowAt.Add(Ran);
			SoulsAfter.Add(Grave->SoulsHeld());
			bBeat = bBeat && MoveBefore == &Grave_t::Moves::UpBeatsSteps;
			Facing = BlowAt.Num() == 1 ? Grave->GetActorForwardVector() : Facing;
		}
		MoveBefore = Grave->LastMove();
		if (BackAt < 0.0f && BlowAt.Num() == 2 && FVector::Dist2D(Grave->GetActorLocation(), Bier) < 1.0f)
		{
			BackAt = Ran;
		}
		if (StoodUntil < 0.0f && !Grave->IsReaping())
		{
			StoodUntil = Ran;
		}
	});

	TestEqual(FString::Printf(TEXT("**7.65 m run at 1.35 s: %.0f cm from the bier**"), HalfWay), HalfWay, 765.0f, 60.0f);
	TestEqual(FString::Printf(TEXT("**at the steps at 2.17 s: %.2f s**"), ThereAt), ThereAt, Out, 0.06f);
	TestTrue(TEXT("**it goes up on its feet there**"), bWentUp);
	TestTrue(TEXT("**and beats its arms on the steps at every blow**"), bBeat);
	TestTrue(FString::Printf(TEXT("**on its place there: %.1f cm off**"), ThereCm), ThereCm >= 0.0f && ThereCm < 1.0f);
	TestTrue(TEXT("**facing the yard, towards the bier, at its first blow**"),
			 FVector::DotProduct(Facing, FVector(-1.0, 0.0, 0.0)) > 0.99);
	TestTrue(TEXT("**the doorway is lit as it arrives**"), bDoorwayInTheLight);
	TestEqual(TEXT("**on the mausoleum's face, 18 m from the bier**"), static_cast<float>(DoorAt.X - Bier.X),
			  ACataclysmDungeonFloor::GraveyardInnerHalfLengthCm - ACataclysmDungeonFloor::GraveyardMausoleumDepthCm, 5.0f);
	TestEqual(TEXT("**at Y = 0**"), static_cast<float>(DoorAt.Y - Bier.Y), 0.0f, 1.0f);
	TestEqual(TEXT("**3 m tall**"), DoorTall, Attacks::DoorwayHeightCm, 1.0f);
	TestEqual(TEXT("**2 m wide**"), DoorWide, Attacks::DoorwayWidthCm, 5.0f);
	TestTrue(TEXT("**its 23 m reach is marked for the light**"), bMarkerInTheLight);
	TestEqual(TEXT("**23 m**"), MarkerCm, Attacks::ReapingReachCm);
	if (TestEqual(TEXT("**two blows**"), BlowAt.Num(), 2))
	{
		TestEqual(FString::Printf(TEXT("**the first 3.1 s after the light, at 5.27 s: %.2f**"), BlowAt[0]), BlowAt[0],
				  Out + 3.1f, 0.06f);
		TestEqual(FString::Printf(TEXT("**the second 2.7 s later, at 7.97 s: %.2f**"), BlowAt[1]), BlowAt[1], Out + 5.8f, 0.06f);
		TestEqual(TEXT("**the first, striking no player, costs a Soul: 2 to 1**"), SoulsAfter[0], 1);
		TestEqual(TEXT("**the second too: 1 to 0**"), SoulsAfter[1], 0);
	}
	TestNull(TEXT("**after the last blow the doorway is out**"), Grave->ReapingDoorway());
	TestNotNull(TEXT("**the arena's floor is the graveyard**"), Graveyard);
	// THE REQUEST, IN EVERY RUN (no effect component exists under -nullrhi, issue #559).
	TestTrue(TEXT("**the doorway is asked to be lit as it arrives**"), bAskedInTheLight);
	TestFalse(TEXT("**and is no longer after the last blow**"),
			  Graveyard && Graveyard->IsMausoleumDoorwayAskedToBeLit());
	if (!FApp::CanEverRender())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("no effect component exists under -nullrhi (issue #559), so the doorway's glow is seen only in the editor captures"));
	}
	else if (bGlowPackHere)
	{
		TestTrue(TEXT("**the doorway's glow burns as it arrives**"), bGlowInTheLight);
		TestFalse(TEXT("**and is out after the last blow**"), Graveyard->IsMausoleumDoorwayLit());
	}
	else
	{
		TestFalse(TEXT("**without the glow's pack nothing is lit but the rectangle**"), bGlowInTheLight);
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the RPGEnvironmentVFX pack is not here, so the doorway's glow cannot be read"));
	}
	TestNull(TEXT("**and the reach marker gone**"), Grave->ReapingReachMarker());
	{
		const auto Beats = CataclysmAbominationSeen::Of(Shown, FCataclysmAbominationLooks::Steps);
		TestEqual(TEXT("**stone breaks off the steps at each of its two blows**"), Beats.Num(), 2);
		for (const FCataclysmEnemyVisuals::FAsked& One : Beats)
		{
			TestTrue(TEXT("**before its feet, toward the yard**"), One.At.X < Place.X - 100.0 && FMath::Abs(FRotator::NormalizeAxis(One.Yaw - 180.0f)) < 1.0f);
		}
	}
	// FROM THE STEP THE LAST BLOW FELL IN: the run back begins in it, and a step is 0.05 s.
	TestEqual(FString::Printf(TEXT("**back on the bier as long after the last blow, at 10.13 s: %.2f**"), BackAt), BackAt,
			  (BlowAt.Num() == 2 ? BlowAt[1] : 0.0f) + Out, 0.06f);
	TestEqual(FString::Printf(TEXT("**standing there until 12.63 s: %.2f**"), StoodUntil), StoodUntil,
			  Attacks::ReapingSecondsFor(2, Out, Out), 0.06f);
	TestFalse(TEXT("**never passive in all of it (R5)**"), bPassiveSeen);
	TestFalse(TEXT("**and its brain held through all of it, the stand included (R5)**"), bUnheldSeen);
	TestEqual(TEXT("**four Souls make it last 18.03 s, leaving 1.97 s before the next (R2)**"),
			  Attacks::ReapingIntervalSeconds - Attacks::ReapingSecondsFor(4, Out, Out), 1.967f, 0.001f);

	// A REAPING BEGUN WITH NO SOULS STRIKES ONCE.
	World->TimeSeconds += 10.0;
	TestTrue(TEXT("**due again 20 s after the last one began**"),
			 Grave->IsReapingDue(static_cast<float>(World->GetTimeSeconds())));
	Grave->BeginTheReaping();
	TestEqual(TEXT("**no Souls, still one blow**"), Grave->ReapingBlowsToStrike(), 1);
	RunTheReaping(World, Grave, 30.0f, 0.05f, [&](float) { PutAt(Target, Past); });
	TestEqual(TEXT("**and it struck it**"), Grave->ReapingBlowsLanded(), 1);
	TestEqual(TEXT("**its Souls held at 0**"), Grave->SoulsHeld(), 0);

	AddInfo(FString::Printf(TEXT("REAPING TIMES: %.0f cm run at 1.35 s; there at %.2f s (%.1f cm off); doorway at %.0f "
								 "from the bier, %.0f tall, %.0f wide; marker %.0f cm; blows at %s; Souls %s; back at %.2f "
								 "s; stood until %.2f s"),
							HalfWay, ThereAt, ThereCm, DoorAt.X - Bier.X, DoorTall, DoorWide, MarkerCm,
							*FString::JoinBy(BlowAt, TEXT(", "), [](float S) { return FString::Printf(TEXT("%.2f"), S); }),
							*FString::JoinBy(SoulsAfter, TEXT(", "), [](int32 S) { return FString::FromInt(S); }), BackAt,
							StoodUntil));
	return true;
}

/**
 * THE ARM GOES INTO THE GROUND AS THE HAND STARTS, AND THE BOSS STANDS UNTIL IT IS OUT AGAIN. Its movement begins its own
 * length before the 1.1 s warning ends; once the hand is out its brain is held for what is left of the movement, 1.1 s on
 * its hands, and then it may act. Prints "GRAVE GRASP CLIP".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorGraveGraspClipTest,
	"Cataclysm.BossFloor.TheDeathBosssArmGoesIntoTheGroundAsTheHandStartsAndHoldsItUntilItIsOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorGraveGraspClipTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveGraspTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	Grave_t* Grave = GraveBossIn(Scene.Mode);
	ACataclysmEnemyController* Brain = Grave ? Cast<ACataclysmEnemyController>(Grave->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave)
		|| !TestNotNull(TEXT("set-up: with its brain"), Brain))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Scene.Mode);
	const FVector Bier = BierOf(Scene.Mode);
	PutAt(Grave, Bier + FVector(-1200.0, 900.0, 0.0));
	PutAt(Player.Character, Bier + FVector(0.0, 900.0, 0.0));

	const float Begins = BeginsBeforeTheBlow(World, Grave, Player.Character, Grave_t::GraveGraspAbility, Attacks::WarningSeconds);
	TestTrue(TEXT("**its arm goes into the ground**"), Grave->LastMove() == &Grave_t::Moves::CreepArmIn);
	TestEqual(TEXT("**begun its own length before the hand starts**"), Begins, Grave->BlowOf(Grave_t::Moves::CreepArmIn), 0.015f);

	// THE HAND STARTS: HELD UNTIL THE ARM IS OUT.
	TestFalse(TEXT("set-up: nothing holds it before"), Grave->IsBusyWithItsBody());
	Grave->UseEnemyAbility(Grave_t::GraveGraspAbility, Player.Character, Brain->WindUpAimedAt);
	TestTrue(TEXT("**the hand runs**"), Grave->IsTheHandRunning());
	TestTrue(TEXT("**while its arm is in the ground it starts nothing**"), Grave->IsChannellingItsOwnAttack());
	const float Left = Grave_t::Moves::CreepArmIn.AfterTheBlowSeconds();
	World->TimeSeconds += Left - 0.02f;
	TestTrue(TEXT("**until just before it is out**"), Grave->IsChannellingItsOwnAttack());
	World->TimeSeconds += 0.04;
	TestFalse(TEXT("**and then it may act**"), Grave->IsChannellingItsOwnAttack());
	AddInfo(FString::Printf(TEXT("GRAVE GRASP CLIP: begins %.3f s before the hand; held %.2f s after it"), Begins, Left));
	return true;
}

/**
 * THE HARVEST'S MOVEMENTS: it runs to the bier, opens its chest there, and falls so that its body lands on the blow, 3.1 s
 * after it arrived; the chest is shut as it falls. Prints "HARVEST CLIPS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorHarvestClipsTest,
	"Cataclysm.BossFloor.TheHarvestRunsToTheBierOpensItsChestAndFallsSoItsBodyLandsOnTheBlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorHarvestClipsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveHarvestTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Rule = FCataclysmGraveHarvest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	Grave_t* Grave = GraveBossIn(Scene.Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Scene.Mode);
	const FVector Bier = BierOf(Scene.Mode);
	Grave->SetActorLocation(FVector(Bier.X - 1500.0, Bier.Y, Grave->GetActorLocation().Z));
	ACataclysmPlayerCharacter* Target = Player.Character;
	Target->SetActorLocation(FVector(Bier.X - 2000.0, Bier.Y, Target->GetActorLocation().Z));

	const float Runs = Grave_t::RunSecondsFor(1500.0, false);
	TestEqual(TEXT("**15 m at 9 m a second: 1.667 s**"), Runs, 1.6667f, 0.001f);
	Grave->BeginTheHarvest();
	float BlowAt = -1.0f;
	float OpensAt = -1.0f;
	float FallsAt = -1.0f;
	bool bOpenAsItFalls = false;
	for (float Ran = 0.0f; Ran < 6.0f && BlowAt < 0.0f;)
	{
		World->TimeSeconds += 0.05;
		Ran += 0.05f;
		Grave->Tick(0.05f);
		OpensAt = OpensAt < 0.0f && Grave->IsTheChestOpen() ? Ran : OpensAt;
		if (Grave->LastMove() == &Grave_t::Moves::CreepFall)
		{
			FallsAt = FallsAt < 0.0f ? Ran : FallsAt;
			bOpenAsItFalls = bOpenAsItFalls || Grave->IsTheChestOpen();
		}
		if (!Grave->IsHarvesting())
		{
			BlowAt = Ran;
		}
	}
	TestEqual(FString::Printf(TEXT("**the blow 3.1 s after it arrived: %.2f**"), BlowAt), BlowAt, Runs + Rule::WindUpSeconds,
			  0.06f);
	TestEqual(FString::Printf(TEXT("**its chest opens at the bier: %.2f**"), OpensAt), OpensAt, Runs, 0.06f);
	TestEqual(FString::Printf(TEXT("**it falls so its body lands on the blow: %.2f**"), FallsAt), FallsAt,
			  Runs + Rule::WindUpSeconds - Grave->BlowOf(Grave_t::Moves::CreepFall), 0.06f);
	TestFalse(TEXT("**its chest shut while it falls**"), bOpenAsItFalls);
	TestTrue(TEXT("**and it lies where it fell**"), Grave->IsLying());
	AddInfo(FString::Printf(TEXT("HARVEST CLIPS: chest open at %.2f s, falls at %.2f, blow at %.2f"), OpensAt, FallsAt, BlowAt));
	return true;
}

/**
 * THE REAPING'S ARMS FALL ON ITS BLOWS. Begun with two Souls, each beat on the steps starts its own length before its blow,
 * so the arms come down on it; before the first it has gone up on its feet. Prints "REAPING CLIPS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorReapingClipsTest,
	"Cataclysm.BossFloor.TheReapingBeatsItsArmsSoTheyFallOnItsBlows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorReapingClipsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmReapingTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	if (!TestTrue(TEXT("set-up: the bier"), Grave->HasTheBier()))
	{
		return false;
	}
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector Past = PlaceOf(Mode) - FVector(Attacks::ReapingReachCm + 100.0, 0.0, 0.0);
	PutAt(Grave, BierOf(Mode));
	PutAt(Target, Past);
	LowerTo(Grave, 0.15f);
	Grave->SetSouls(2);

	const float Out = OutSeconds(Mode);
	Grave->BeginTheReaping();
	TArray<float> BlowAt;
	float GoesUpAt = -1.0f;
	float BeatsAt = -1.0f;
	RunTheReaping(World, Grave, 30.0f, 0.05f, [&](float Ran)
	{
		PutAt(Target, Past);
		if (GoesUpAt < 0.0f && Grave->LastMove() == &Grave_t::Moves::CreepGoesUp)
		{
			GoesUpAt = Ran;
		}
		if (BeatsAt < 0.0f && Grave->LastMove() == &Grave_t::Moves::UpBeatsSteps)
		{
			BeatsAt = Ran;
		}
		if (Grave->ReapingBlowsLanded() > BlowAt.Num())
		{
			BlowAt.Add(Ran);
		}
	});
	TestEqual(FString::Printf(TEXT("**it goes up on its feet as it arrives: %.2f**"), GoesUpAt), GoesUpAt, Out, 0.06f);
	if (TestEqual(TEXT("**two blows**"), BlowAt.Num(), 2))
	{
		TestEqual(FString::Printf(TEXT("**the first 3.1 s after the light: %.2f**"), BlowAt[0]), BlowAt[0], Out + 3.1f, 0.06f);
		TestEqual(FString::Printf(TEXT("**the second 2.7 s later: %.2f**"), BlowAt[1]), BlowAt[1], Out + 5.8f, 0.06f);
		TestEqual(FString::Printf(TEXT("**its first beat starts its own length before the blow: %.2f**"), BeatsAt), BeatsAt,
				  BlowAt[0] - Grave->BlowOf(Grave_t::Moves::UpBeatsSteps), 0.06f);
	}
	AddInfo(FString::Printf(TEXT("REAPING CLIPS: up at %.2f s, first beat at %.2f, blows at %s"), GoesUpAt, BeatsAt,
							*FString::JoinBy(BlowAt, TEXT(", "), [](float S) { return FString::Printf(TEXT("%.2f"), S); })));
	return true;
}

/**
 * A REAPING BLOW STRIKES EVERYTHING WITHIN 23 M OF THE STEPS, AND ONE THAT STRIKES NO PLAYER COSTS A SOUL (row 9). With
 * four Souls and a player held 22 m from the steps, four blows strike them, each an area blow not evaded by a player who
 * evades every evadable blow, each 1200% to Dread Cleave's 300%; the boss keeps its four Souls, and owes ONE shard for
 * the whole Reaping (R3). With the player held 24 m off, the four blows miss and leave it with none. A Risen within 23 m
 * is killed and gives no Soul, and is not drawn. Prints "REAPING REACH".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorReapingReachTest,
	"Cataclysm.BossFloor.AReapingBlowStrikesWithinTwentyThreeMetresOfTheStepsAndEachThatStrikesNoPlayerCostsASoul",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorReapingReachTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmReapingTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinned NeverCritical(TEXT("Cataclysm.CritRoll"), 100.0f);
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beats(Mode, 1 + BeatsToTheFirst);
	const TArray<ACataclysmGraveRisenCharacter*> Risen = Mode->GraveRisenStanding();
	if (!TestTrue(TEXT("set-up: a Risen"), Risen.Num() >= 1) || !TestTrue(TEXT("set-up: the bier"), Grave->HasTheBier()))
	{
		return false;
	}
	LowerTo(Grave, 0.15f);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector Bier = BierOf(Mode);
	const FVector Place = PlaceOf(Mode);
	// EVERY RISEN TAKEN 30 M FROM THE STEPS, out of the first Reaping's reach, so the second's has one standing to kill.
	for (int32 Index = 0; Index < Risen.Num(); ++Index)
	{
		PutAt(Risen[Index], Place - FVector(3000.0, -300.0 * Index, 0.0));
	}
	const FVector Inside = Place - FVector(2200.0, 0.0, 0.0);
	const FVector Outside = Place - FVector(2400.0, 0.0, 0.0);

	// FOUR SOULS, THE PLAYER HELD 22 M FROM THE STEPS: FOUR BLOWS STRIKE THEM, NONE EVADED, AND ONE SHARD OWED.
	PutAt(Grave, Bier);
	PutAt(Target, Inside);
	Grave->SetSouls(4);
	float Asked = 0.0f;
	EvadeEveryEvadableBlow(Target, Grave, Asked);
	const int32 ShardsBefore = Grave->PendingShards();
	const float Before = PoolOf(Target);
	const TArray<FCataclysmHitNotice> Seen = BlowsOn(Grave, Target, [&]
	{
		Grave->BeginTheReaping();
		RunTheReaping(World, Grave, 30.0f, 0.05f, [&](float) { PutAt(Target, Inside); });
	});
	const float Struck = Before - PoolOf(Target);
	int32 Evaded = 0;
	int32 Area = 0;
	for (const FCataclysmHitNotice& One : Seen)
	{
		Evaded += One.bEvaded ? 1 : 0;
		Area += One.bArea ? 1 : 0;
	}
	TestEqual(TEXT("**four Souls, four blows**"), Grave->ReapingBlowsLanded(), 4);
	TestEqual(TEXT("**a player 22 m from the steps is struck by each**"), Seen.Num(), 4);
	TestEqual(TEXT("**counted on the player**"), Grave->ReapingBlowsThatStruckThePlayer(), 4);
	TestEqual(TEXT("**each an area blow**"), Area, 4);
	TestEqual(TEXT("**none evaded by a player who evades every evadable blow**"), Evaded, 0);
	TestEqual(TEXT("**every blow struck a player, so it keeps its four Souls**"), Grave->SoulsHeld(), 4);
	const int32 Shards = Grave->PendingShards() - ShardsBefore;
	TestEqual(TEXT("**and owes ONE shard for the whole Reaping (R3)**"), Shards, 1);

	// 1200% OF ONE OF ITS ORDINARY HITS: EACH BLOW AGAINST ITS DREAD CLEAVE'S 300%.
	SetEvasion(Target, 0.0f);
	const float Cleave = CleaveAt(Grave, Target, Bier, FVector(200.0, 0.0, 0.0));
	TestEqual(TEXT("**each blow is 1200% to Dread Cleave's 300%**"), Struck / 4.0f * 300.0f, Cleave * 1200.0f,
			  Cleave * 1200.0f * 0.01f);

	// THE PLAYER HELD 24 M OFF: FOUR BLOWS MISS AND LEAVE IT NO SOULS. A RISEN 10 M FROM THE STEPS IS KILLED, NOT DRAWN.
	ACataclysmGraveRisenCharacter* Near = Risen[0];
	if (!TestTrue(TEXT("set-up: the Risen stood out of the first Reaping's reach"),
				  IsValid(Near) && !UCataclysmSkillEffects::IsDead(Near)))
	{
		return false;
	}
	World->TimeSeconds += Attacks::ReapingIntervalSeconds;
	PutAt(Grave, Bier);
	PutAt(Target, Outside);
	PutAt(Near, Place - FVector(1000.0, 0.0, 0.0));
	Grave->SetSouls(4);
	bool bDrawn = false;
	const TArray<FCataclysmHitNotice> Missed = BlowsOn(Grave, Target, [&]
	{
		Grave->BeginTheReaping();
		RunTheReaping(World, Grave, 30.0f, 0.05f, [&](float)
		{
			PutAt(Target, Outside);
			bDrawn = bDrawn || (IsValid(Near) && Near->bDrawnToTheBier);
		});
	});
	TestEqual(TEXT("**a player 24 m from the steps is struck by none**"), Missed.Num(), 0);
	TestEqual(TEXT("**four blows, each striking no player**"), Grave->ReapingBlowsLanded(), 4);
	TestEqual(TEXT("**a Reaping dodged in full leaves it with no Souls**"), Grave->SoulsHeld(), 0);
	TestTrue(TEXT("**the Risen 10 m from the steps is killed**"), !IsValid(Near) || UCataclysmSkillEffects::IsDead(Near));
	TestFalse(TEXT("**and was not drawn anywhere**"), bDrawn);
	AddInfo(FString::Printf(TEXT("REAPING REACH: at 22 m %d blows of %d struck (%d area, %d evaded; asked evasion %.1f), "
								 "%.0f in all, %.1f each against a Cleave of %.0f, Souls 4 to 4, %d shard owed; at 24 m "
								 "%d struck, Souls 4 to %d; the Risen 10 m from the steps %s"),
							Seen.Num(), 4, Area, Evaded, Asked, Struck, Struck / 4.0f, Cleave, Shards, Missed.Num(),
							Grave->SoulsHeld(),
							!IsValid(Near) || UCataclysmSkillEffects::IsDead(Near) ? TEXT("killed") : TEXT("standing")));
	return true;
}

/**
 * THE REAPING PULLS THE PLAYER TOWARDS THE STEPS FROM THE MOMENT THE DOORWAY LIGHTS, AND A HEADSTONE HOLDS THEM (row 9,
 * R4). A player standing still 8 m from the bier is not pulled while it runs there, and is pulled 3.5 m a second
 * towards the steps once the doorway lights. A player walking away at 5.92 m a second gains about 2.4 m a second. A player braced behind
 * a headstone, the stone between them and the steps, is held there. Prints "REAPING PULL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorReapingPullTest,
	"Cataclysm.BossFloor.TheReapingPullsThePlayerTowardsTheStepsFromTheLightAndAHeadstoneHoldsThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorReapingPullTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmReapingTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	LowerTo(Grave, 0.15f);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector Bier = BierOf(Mode);
	const FVector Place = PlaceOf(Mode);
	// THE PLAYER 8 M FROM THE BIER ON THE GATE'S SIDE, ON THE CENTRE LINE, clear of the bier as the Harvest's pull test
	// stands them; the boss begins on the bier.
	const FVector Start = Bier - FVector(800.0, 0.0, 0.0);
	PutAt(Grave, Bier);
	PutAt(Target, Start);
	Grave->SetSouls(1);

	// STANDING STILL: NOT PULLED WHILE IT RUNS, PULLED 3.5 M IN THE LIGHT'S FIRST SECOND.
	const float Out = OutSeconds(Mode);
	Grave->BeginTheReaping();
	const float From = FVector::Dist2D(Target->GetActorLocation(), Place);
	float AtTheLight = -1.0f;
	float SecondIn = -1.0f;
	bool bPulledWhileItRuns = false;
	RunTheReaping(World, Grave, Out + 1.0f, 0.05f, [&](float Ran)
	{
		const float Now = FVector::Dist2D(Target->GetActorLocation(), Place);
		if (Ran + 0.001f < Out)
		{
			bPulledWhileItRuns = bPulledWhileItRuns || FMath::Abs(Now - From) > 1.0f;
		}
		if (AtTheLight < 0.0f && Grave->IsReapingPulling())
		{
			AtTheLight = Now;
		}
		SecondIn = Now;
	});
	TestFalse(TEXT("**not pulled while it runs**"), bPulledWhileItRuns);
	// WHAT ITS PULL OF A SECOND MOVES THIS PLAYER, whose class's crowd control resistance shortens it.
	const float PullOfASecond =
		UCataclysmSkillEffects::ShoveAfterCrowdControlResistance(Target, Attacks::ReapingPullCmPerSecond);
	TestEqual(TEXT("set-up: the pull began as it arrived, one step in"), From - AtTheLight, PullOfASecond * 0.05f, 1.0f);
	// THE ARRIVAL'S FRAME PULLS TOO, so the run to 3.2 s pulls on 21 steps of 0.05 s: 3.675 m at 3.5 m a second.
	const float Pulled = From - SecondIn;
	TestEqual(FString::Printf(TEXT("**pulled at 3.5 m a second towards the steps from the light: %.0f cm in 1.05 s**"), Pulled),
			  Pulled, PullOfASecond * 1.05f, 30.0f);
	RunTheReaping(World, Grave, 30.0f, 0.05f, [](float) {});

	// WALKING AWAY AT 5.92 M A SECOND: ABOUT 2.4 M A SECOND GAINED.
	World->TimeSeconds += Attacks::ReapingIntervalSeconds;
	PutAt(Grave, Bier);
	PutAt(Target, Start);
	Grave->BeginTheReaping();
	RunTheReaping(World, Grave, Out, 0.05f, [&](float) { PutAt(Target, Start); });
	const float WalkFrom = FVector::Dist2D(Target->GetActorLocation(), Place);
	constexpr float WalkCmPerSecond = 592.0f;
	RunTheReaping(World, Grave, 1.0f, 0.05f, [&](float)
	{
		UCataclysmMovement::MoveWithoutSticking(Target, FVector(-WalkCmPerSecond * 0.05f, 0.0, 0.0));
	});
	const float Gained = FVector::Dist2D(Target->GetActorLocation(), Place) - WalkFrom;
	TestEqual(FString::Printf(TEXT("**walking away at 5.92 m a second gains about 2.4 m in a second: %.0f cm**"), Gained),
			  Gained, WalkCmPerSecond - PullOfASecond, 40.0f);
	RunTheReaping(World, Grave, 30.0f, 0.05f, [](float) {});

	// BRACED BEHIND A HEADSTONE AT THE SOUTH END: HELD.
	const FVector Wanted = Bier + FVector(-900.0, 600.0, 0.0);
	ACataclysmHeadstoneCharacter* Stone = nullptr;
	for (ACataclysmHeadstoneCharacter* One : Mode->HeadstonesNow())
	{
		if (!Stone || FVector::Dist2D(One->GetActorLocation(), Wanted) < FVector::Dist2D(Stone->GetActorLocation(), Wanted))
		{
			Stone = One;
		}
	}
	if (!TestNotNull(TEXT("set-up: the yard has a headstone"), Stone))
	{
		return false;
	}
	const FVector At = Stone->GetActorLocation();
	const FVector Towards = FVector(Place.X - At.X, Place.Y - At.Y, 0.0).GetSafeNormal();
	const double Touching = RadiusOf(Stone) + RadiusOf(Target);
	const FVector Braced = At - Towards * (Touching + 5.0);
	World->TimeSeconds += Attacks::ReapingIntervalSeconds;
	PutAt(Grave, Bier);
	Grave->BeginTheReaping();
	RunTheReaping(World, Grave, Out, 0.05f, [&](float) { PutAt(Target, Braced); });
	const FVector BracedFrom = Target->GetActorLocation();
	RunTheReaping(World, Grave, 1.0f, 0.05f, [](float) {});
	const double Moved = FVector::Dist2D(Target->GetActorLocation(), BracedFrom);
	const double FromStone = FVector::Dist2D(Target->GetActorLocation(), At);
	TestTrue(FString::Printf(TEXT("**braced behind a headstone, held: %.0f cm moved in a second against 350**"), Moved),
			 Moved < 30.0);
	TestTrue(FString::Printf(TEXT("**against it: %.0f cm from it, touching at %.0f**"), FromStone, Touching),
			 FromStone <= Touching + 30.0);
	RunTheReaping(World, Grave, 30.0f, 0.05f, [](float) {});
	AddInfo(FString::Printf(TEXT("REAPING PULL: in the run %s; %.0f cm in the light's first second; walking away gained "
								 "%.0f cm in a second; braced at %s behind the stone at %s, moved %.0f cm (touching %.0f, "
								 "%.0f from it)"),
							bPulledWhileItRuns ? TEXT("pulled") : TEXT("not pulled"), Pulled, Gained,
							*Braced.ToCompactString(), *At.ToCompactString(), Moved, Touching, FromStone));
	return true;
}

/**
 * A player immune to crowd control is not pulled by the Death boss's Harvest. The project owner, 2026-12-22: "Immunity stops
 * them". CONTROL: with the immunity taken back, the same wind-up pulls them. Prints "HARVEST PULL IMMUNE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHarvestPullImmuneTest,
	"Cataclysm.SteadyPull.AnImmunePlayerIsNotPulledByTheHarvest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHarvestPullImmuneTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmReapingTest;
	using Rule = FCataclysmGraveHarvest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	UCataclysmAbilitySystemComponent* System =
		Cast<UCataclysmAbilitySystemComponent>(Target->GetAbilitySystemComponent());
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave)
		|| !TestNotNull(TEXT("set-up: the player's ability system"), System))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	Toughen(Target);
	const FVector Bier = BierOf(Mode);
	PutAt(Grave, Bier);
	PutAt(Target, Bier - FVector(800.0, 0.0, 0.0));
	System->GrantImmunity(FName(TEXT("CrowdControl")), Grave, 600.0f);
	Grave->BeginTheHarvest();
	Pass(World, Grave, ACataclysmGraveGatekeeperCharacter::LeastRunSeconds + 0.05f);
	if (!TestTrue(TEXT("set-up: it winds up"), Grave->IsHarvestWindingUp()))
	{
		return false;
	}
	/** How much nearer the bier the player is after half a second of the wind-up. */
	const auto Drawn = [&]()
	{
		const double From = FVector::Dist2D(Target->GetActorLocation(), Bier);
		Pass(World, Grave, 0.5f);
		return From - FVector::Dist2D(Target->GetActorLocation(), Bier);
	};
	const double Immune = Drawn();
	System->RevokeImmunitiesFrom(Grave);
	const double Ordinary = Drawn();
	TestTrue(TEXT("set-up: it still winds up"), Grave->IsHarvestWindingUp());
	TestTrue(FString::Printf(TEXT("**an immune player is not pulled (%.1f cm)**"), Immune), FMath::Abs(Immune) <= 0.5);
	TestEqual(TEXT("CONTROL: an ordinary one is"), static_cast<float>(Ordinary),
			  UCataclysmSkillEffects::ShoveAfterCrowdControlResistance(Target, Rule::PullCmPerSecond * 0.5f), 20.0f);
	AddInfo(FString::Printf(TEXT("HARVEST PULL IMMUNE: immune %.1f cm, ordinary %.1f, each in half a second"), Immune,
							Ordinary));
	return true;
}

/**
 * A player immune to crowd control is not pulled by the Death boss's Reaping while its doorway is lit. The project owner,
 * 2026-12-22: "Immunity stops them". CONTROL: with the immunity taken back, the same light pulls them. Prints "REAPING PULL
 * IMMUNE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReapingPullImmuneTest,
	"Cataclysm.SteadyPull.AnImmunePlayerIsNotPulledByTheReaping",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReapingPullImmuneTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmReapingTest;
	using Attacks = FCataclysmDeathBossAttacks;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	ACataclysmGraveGatekeeperCharacter* Grave = GraveBossIn(Mode);
	ACataclysmPlayerCharacter* Target = Player.Character;
	UCataclysmAbilitySystemComponent* System =
		Cast<UCataclysmAbilitySystemComponent>(Target->GetAbilitySystemComponent());
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave)
		|| !TestNotNull(TEXT("set-up: the player's ability system"), System))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	LowerTo(Grave, 0.15f);
	Toughen(Target);
	const FVector Bier = BierOf(Mode);
	const FVector Place = PlaceOf(Mode);
	PutAt(Grave, Bier);
	PutAt(Target, Bier - FVector(800.0, 0.0, 0.0));
	System->GrantImmunity(FName(TEXT("CrowdControl")), Grave, 600.0f);
	Grave->BeginTheReaping();
	RunTheReaping(World, Grave, OutSeconds(Mode) + 0.05f, 0.05f, [](float) {});
	if (!TestTrue(TEXT("set-up: the doorway is lit and it pulls"), Grave->IsReapingPulling()))
	{
		return false;
	}
	/** How much nearer the steps the player is after half a second of the light. */
	const auto Drawn = [&]()
	{
		const double From = FVector::Dist2D(Target->GetActorLocation(), Place);
		RunTheReaping(World, Grave, 0.5f, 0.05f, [](float) {});
		return From - FVector::Dist2D(Target->GetActorLocation(), Place);
	};
	const double Immune = Drawn();
	System->RevokeImmunitiesFrom(Grave);
	const double Ordinary = Drawn();
	TestTrue(TEXT("set-up: it still pulls"), Grave->IsReapingPulling());
	TestTrue(FString::Printf(TEXT("**an immune player is not pulled (%.1f cm)**"), Immune), FMath::Abs(Immune) <= 0.5);
	TestEqual(TEXT("CONTROL: an ordinary one is"), static_cast<float>(Ordinary),
			  UCataclysmSkillEffects::ShoveAfterCrowdControlResistance(Target, Attacks::ReapingPullCmPerSecond * 0.5f), 20.0f);
	AddInfo(FString::Printf(TEXT("REAPING PULL IMMUNE: immune %.1f cm, ordinary %.1f, each in half a second"), Immune,
							Ordinary));
	return true;
}

/**
 * THE DEATH BOSS'S BRAIN BEGINS THE REAPING WHEN IT IS DUE, AHEAD OF A HARVEST DUE AT THE SAME TIME (R1). At 15% of its
 * health with the Harvest due too, the brain begins the Reaping; while it runs, the run, the light, the blows and the
 * stand, the brain stands and starts nothing; and once the stand ends it begins the Harvest still due. Prints "REAPING
 * BRAIN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorReapingBrainTest,
	"Cataclysm.BossFloor.TheDeathBosssBrainBeginsTheReapingWhenDueAheadOfAHarvestDueAtTheSameTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorReapingBrainTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmReapingTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;
	using Gatekeeper_t = ACataclysmGatekeeperCharacter;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::Death))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	ACataclysmEnemyController* Brain = Grave ? Cast<ACataclysmEnemyController>(Grave->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave)
		|| !TestNotNull(TEXT("set-up: the boss has its brain"), Brain))
	{
		return false;
	}
	HoldTheBossAt(Grave, 1.0f);
	Beat(Mode);
	LowerTo(Grave, 0.15f);
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	const FVector Bier = BierOf(Mode);
	PutAt(Grave, Bier);
	PutAt(Target, Bier + FVector(-1200.0, 0.0, 0.0));
	const float Now = static_cast<float>(World->GetTimeSeconds());
	Grave->PutOffTheHarvestUntil(Now);
	if (!TestTrue(TEXT("set-up: the Harvest is due"), Grave->IsHarvestDue(Now))
		|| !TestTrue(TEXT("set-up: and the Reaping"), Grave->IsReapingDue(Now)))
	{
		return false;
	}

	// BOTH DUE: THE REAPING.
	Brain->Think();
	TestEqual(TEXT("**with the Harvest due too, its brain begins the Reaping (R1)**"), Brain->WindingUpAbility,
			  static_cast<int32>(Grave_t::GraveReapingAbility));
	TestTrue(TEXT("**and the Reaping has begun**"), Grave->IsReaping());

	// WHILE IT RUNS: NOTHING ELSE BEGUN, THE BRAIN STANDING ONCE ITS WIND-UP HAS LANDED.
	int32 OtherBegun = 0;
	int32 IdleThoughts = 0;
	float Ran = 0.0f;
	while (Grave->IsReaping() && Ran < 30.0f)
	{
		World->TimeSeconds += 0.05;
		Ran += 0.05f;
		Grave->StepTheReaping(static_cast<float>(World->GetTimeSeconds()), 0.05f);
		if (!Grave->IsReaping())
		{
			break;
		}
		const ECataclysmBrainAction Thought = Brain->Think();
		IdleThoughts += Thought == ECataclysmBrainAction::Idle ? 1 : 0;
		OtherBegun += Brain->WindingUpAbility != static_cast<int32>(INDEX_NONE)
				&& Brain->WindingUpAbility != static_cast<int32>(Grave_t::GraveReapingAbility)
			? 1
			: 0;
	}
	TestFalse(TEXT("set-up: the Reaping is over"), Grave->IsReaping());
	TestEqual(TEXT("**while it ran, its brain began nothing else**"), OtherBegun, 0);
	TestTrue(FString::Printf(TEXT("**and stood once the wind-up had landed: %d idle thoughts**"), IdleThoughts),
			 IdleThoughts > 0);
	TestTrue(TEXT("**the Harvest is still due, its clock unchanged (R1)**"),
			 Grave->IsHarvestDue(static_cast<float>(World->GetTimeSeconds())));

	// THE STAND OVER: THE HARVEST.
	Brain->Think();
	TestEqual(TEXT("**once the stand ends, its brain begins the Harvest still due (R1)**"), Brain->WindingUpAbility,
			  static_cast<int32>(Gatekeeper_t::SoulHarvestAbility));
	AddInfo(FString::Printf(TEXT("REAPING BRAIN: began %d (the Reaping is %d); over after %.2f s with %d idle thoughts and %d "
								 "other abilities begun; then began %d (the Harvest is %d)"),
							static_cast<int32>(Grave_t::GraveReapingAbility), static_cast<int32>(Grave_t::GraveReapingAbility),
							Ran, IdleThoughts, OtherBegun, Brain->WindingUpAbility,
							static_cast<int32>(Gatekeeper_t::SoulHarvestAbility)));
	return true;
}

// --------------------------------------------------------------------------
// The Death boss's contributions: its ability level and its Horde. `docs/Proposal_Death_Cataclysm_Boss.md`, "What
// contributions raise"; the coordinating session's rulings C1 to C5 and P5 of 2026-12-11.
// --------------------------------------------------------------------------

#include "Dungeon/CataclysmArenaBossStrength.h"

namespace CataclysmDeathContributionsTest
{
	using namespace CataclysmSoulSiphonTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;

	/** `Count` contributions of `SubType`, each sent by Death, so all of them are its arena's. */
	TArray<FCataclysmContribution> FromDeath(int32 Count, ECataclysmDungeonSubType SubType)
	{
		TArray<FCataclysmContribution> Out;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FCataclysmContribution One;
			One.Sender = ECataclysmType::Death;
			One.SubType = SubType;
			Out.Add(One);
		}
		return Out;
	}

	/**
	 * Gives the run `Given`, enters `Arena`'s arena, holds its boss at full health and steps one beat, which makes the
	 * starting headstones active and gives the Death boss its bier. The boss, or null.
	 */
	ACataclysmEnemyCharacter* EnterWith(FAutomationTestBase& Test, const FBossFloorScene& Scene, ECataclysmType Arena,
										const TArray<FCataclysmContribution>& Given)
	{
		Scene.Run->CataclysmContributions = Given;
		if (!EnterArena(Test, Scene, Arena))
		{
			return nullptr;
		}
		ACataclysmEnemyCharacter* Boss = BossFloorGatekeeper(Scene.Mode);
		if (Boss)
		{
			HoldTheBossAt(Boss, 1.0f);
			Beat(Scene.Mode);
		}
		return Boss;
	}

	/** Seconds a Soul Siphon at the player 6 m ahead channels, in steps of 0.05 s; and its blows on the player. */
	float SiphonSeconds(UWorld* World, ACataclysmDungeonGameMode* Mode, Grave_t* Grave, ACataclysmPlayerCharacter* Target,
						float& StillAtTheOldEnd)
	{
		const FVector BossAt = SiphonBossAt(Mode);
		PutAt(Grave, BossAt);
		Grave->SetActorRotation(FRotator::ZeroRotator);
		PutAt(Target, BossAt + FVector(600.0, 0.0, 0.0));
		AimAndBegin(World, Grave, Target);
		StillAtTheOldEnd = -1.0f;
		return RunTheChannel(World, Grave, 7.0f, 0.05f, [&](float Ran)
		{
			// ON THE CALL WHERE THE CHANNEL WILL HAVE RUN 4.9 S, whether the step before left it still channelling.
			if (FMath::IsNearlyEqual(Ran, 4.9f, 0.001f))
			{
				StillAtTheOldEnd = Grave->IsSiphoning() ? 1.0f : 0.0f;
			}
		});
	}
}

/**
 * THE DEATH BOSS AT ABILITY LEVEL 0 KEEPS EVERY FIGURE. Four contributions, one short of a level: its level is 0, its
 * Soul Siphon channels 4 s with 8 blows on a player 6 m ahead, it holds at most 4 Souls, its first Harvest is due 22 s
 * in, two headstones are active at the start, 16 in the whole fight, and its Risen come every 8 s to a cap of 12. The
 * control for the four tests after it. Prints "DEATH LEVEL 0".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorDeathLevelZeroTest,
	"Cataclysm.BossFloor.TheDeathBossAtAbilityLevelZeroKeepsEveryFigure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorDeathLevelZeroTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDeathContributionsTest;
	using Stones = FCataclysmGraveyardHeadstones;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Grave_t* Grave = Cast<Grave_t>(
		EnterWith(*this, Scene, ECataclysmType::Death, FromDeath(4, ECataclysmDungeonSubType::Elite)));
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	TestEqual(TEXT("**four contributions are ability level 0**"), Grave->ContributedAbilityLevel, 0);
	TestEqual(TEXT("**and no Horde step**"), Grave->ContributedCreaturesPerCall, 0);

	// THE HEADSTONES AT THE START, AND IN THE WHOLE FIGHT.
	TestEqual(TEXT("**two headstones are active at the start**"),
			  InState(Scene.Mode, ECataclysmHeadstoneState::Active).Num(), 2);
	TestEqual(TEXT("**and 16 in the whole fight**"), Stones::ActivationsDueAt(0.0f, Grave->ContributedCreaturesPerCall), 16);

	// SOULS, THE HARVEST, THE RISEN.
	Grave->SetSouls(9);
	TestEqual(TEXT("**it holds at most 4 Souls**"), Grave->SoulsHeld(), 4);
	TestEqual(TEXT("**which let 40% through**"), Grave->DamageTakenShareFromItsOwnMechanics(), 0.4f, 0.0001f);
	Grave->Tick(0.0f);
	const float Now = static_cast<float>(World->GetTimeSeconds());
	TestEqual(TEXT("**its first Harvest is due 22 s in**"), Grave->NextHarvestAtSeconds(), Now + 22.0f, 0.001f);
	TestEqual(TEXT("**a Risen every 8 s**"), FCataclysmGraveRisen::RaiseEverySecondsAt(Grave->ContributedAbilityLevel), 8.0f);
	TestEqual(TEXT("**to a cap of 12**"), FCataclysmGraveRisen::MostStandingWith(Grave->ContributedCreaturesPerCall), 12);

	// SOUL SIPHON: 4 S, 8 BLOWS.
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	float StillAtTheOldEnd = -1.0f;
	const float Ran = SiphonSeconds(World, Scene.Mode, Grave, Target, StillAtTheOldEnd);
	TestEqual(TEXT("**Soul Siphon channels 4 s**"), Ran, 4.0f, 0.051f);
	TestEqual(TEXT("**with 8 blows on the player**"), Grave->SiphonBlowsOnThePlayer(), 8);
	AddInfo(FString::Printf(TEXT("DEATH LEVEL 0: level %d, %d active at the start, 16 due %d, Souls to %d, Harvest at "
								 "+%.2f s, Risen every %.0f s to %d, Siphon %.2f s with %d blows"),
							Grave->ContributedAbilityLevel, InState(Scene.Mode, ECataclysmHeadstoneState::Active).Num(),
							Stones::ActivationsDueAt(0.0f, 0), Grave->SoulsHeld(), Grave->NextHarvestAtSeconds() - Now,
							FCataclysmGraveRisen::RaiseEverySecondsAt(0), FCataclysmGraveRisen::MostStandingWith(0), Ran,
							Grave->SiphonBlowsOnThePlayer()));
	return true;
}

/**
 * THE DEATH BOSS AT ABILITY LEVEL 1 CHANNELS SOUL SIPHON FOR FIVE SECONDS: five contributions. It is still channelling
 * after 4.9 s, done by 5.05 s, and strikes a player 6 m ahead 10 times. Level 0's 4 s and 8 blows are the test above.
 * Prints "DEATH LEVEL 1".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorDeathLevelOneTest,
	"Cataclysm.BossFloor.TheDeathBossAtAbilityLevelOneChannelsSoulSiphonForFiveSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorDeathLevelOneTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDeathContributionsTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Grave_t* Grave = Cast<Grave_t>(
		EnterWith(*this, Scene, ECataclysmType::Death, FromDeath(5, ECataclysmDungeonSubType::Elite)));
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave)
		|| !TestEqual(TEXT("set-up: five contributions are ability level 1"), Grave->ContributedAbilityLevel, 1))
	{
		return false;
	}
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	float StillAtTheOldEnd = -1.0f;
	const float Ran = SiphonSeconds(World, Scene.Mode, Grave, Target, StillAtTheOldEnd);
	TestEqual(TEXT("**still channelling after 4.9 s**"), StillAtTheOldEnd, 1.0f);
	TestEqual(TEXT("**and done by 5.05 s: it channels 5 s**"), Ran, 5.0f, 0.051f);
	TestEqual(TEXT("**with 10 blows on the player**"), Grave->SiphonBlowsOnThePlayer(), 10);
	AddInfo(FString::Printf(TEXT("DEATH LEVEL 1: still channelling at 4.9 s %.0f, ran %.2f s, %d blows"), StillAtTheOldEnd,
							Ran, Grave->SiphonBlowsOnThePlayer()));
	return true;
}

/**
 * THE DEATH BOSS AT ABILITY LEVEL 2 HOLDS FIVE SOULS AND TAKES THREE QUARTERS LESS: ten contributions. Nine Souls set are
 * held as 5, and they let 25% through. AND A LOAD KEEPS THE FIFTH: the floor saved with 5 and put back as a load puts it
 * back, the creatures, their roles (which give the arena's contributions again) and then the rule state, gives the boss
 * 5 Souls and not the level-0 cap of 4. Prints "DEATH LEVEL 2".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorDeathLevelTwoTest,
	"Cataclysm.BossFloor.TheDeathBossAtAbilityLevelTwoHoldsFiveSoulsAndTakesThreeQuartersLess",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorDeathLevelTwoTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDeathContributionsTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Scene.Run->CataclysmContributions = FromDeath(10, ECataclysmDungeonSubType::Elite);
	const int32 DungeonId = EnterArenaDungeon(*this, Scene, ECataclysmType::Death);
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = DungeonId != INDEX_NONE ? GraveBossIn(Mode) : nullptr;
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave)
		|| !TestEqual(TEXT("set-up: ten contributions are ability level 2"), Grave->ContributedAbilityLevel, 2))
	{
		return false;
	}
	Grave->SetSouls(9);
	TestEqual(TEXT("**nine Souls set are held as 5**"), Grave->SoulsHeld(), 5);
	TestEqual(TEXT("**and let 25% through: 75% less**"), Grave->DamageTakenShareFromItsOwnMechanics(), 0.25f, 0.0001f);

	// THE LOAD, IN THE LOAD'S ORDER (`CataclysmSaveLoad`: the floor's creatures, their roles, then the rule state).
	const FCataclysmSavedFloorRuleState SavedRules = Mode->FloorRuleStateNow();
	const FCataclysmSavedFloor SavedFloor =
		FCataclysmSaveGather::FloorFrom(*World, FName(TEXT("DeathLevelTwoTest")), /*Floor=*/1, FGuid::NewGuid());
	TestEqual(TEXT("set-up: the rule state saved 5 Souls"), SavedRules.GraveGatekeeperSouls, 5);
	if (!TestTrue(TEXT("set-up: the arena was entered again"), Mode->EnterEmpireDungeon(DungeonId)))
	{
		return false;
	}
	const FCataclysmFloorRestored Restored = FCataclysmSaveApply::DungeonFloorInto(*Mode, SavedFloor);
	for (const TPair<ACataclysmEnemyCharacter*, int32>& Back : Restored.Spawned)
	{
		if (IsValid(Back.Key) && SavedFloor.Creatures.IsValidIndex(Back.Value))
		{
			Mode->RestoreCreatureRoles(*Back.Key, SavedFloor.Creatures[Back.Value]);
		}
	}
	Mode->RestoreFloorRuleState(SavedRules);
	Grave_t* Back = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the load put the Gatekeeper of the graveyard back"), Back))
	{
		return false;
	}
	TestEqual(TEXT("**loaded, it is ability level 2 again**"), Back->ContributedAbilityLevel, 2);
	TestEqual(TEXT("**and holds its 5 Souls, not 4**"), Back->SoulsHeld(), 5);
	AddInfo(FString::Printf(TEXT("DEATH LEVEL 2: nine set held as %d, %.2f through; saved %d, loaded at level %d with %d"),
							5, 0.25f, SavedRules.GraveGatekeeperSouls, Back->ContributedAbilityLevel, Back->SoulsHeld()));
	return true;
}

/**
 * THE DEATH BOSS AT ABILITY LEVEL 3 RAISES A RISEN EVERY SIX SECONDS: fifteen contributions. The two starting headstones'
 * first Risen still climb out at 5 s (4 s and the 1 s glow), and their second at 11 s, not 13. Prints "DEATH LEVEL 3".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorDeathLevelThreeTest,
	"Cataclysm.BossFloor.TheDeathBossAtAbilityLevelThreeRaisesARisenEverySixSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorDeathLevelThreeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDeathContributionsTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Boss =
		EnterWith(*this, Scene, ECataclysmType::Death, FromDeath(15, ECataclysmDungeonSubType::Elite));
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("set-up: the arena holds its boss"), Boss)
		|| !TestEqual(TEXT("set-up: fifteen contributions are ability level 3"), Boss->ContributedAbilityLevel, 3)
		|| !TestEqual(TEXT("set-up: two active"), InState(Mode, ECataclysmHeadstoneState::Active).Num(), 2))
	{
		return false;
	}
	// 6 S OF QUARTER-SECOND BEATS BETWEEN.
	constexpr int32 BeatsBetweenAtThree = 24;
	Beats(Mode, BeatsToTheFirst - 1);
	const int32 AtFourSeventyFive = Mode->GraveRisenStanding().Num();
	Beat(Mode);
	const int32 AtFive = Mode->GraveRisenStanding().Num();
	TestEqual(TEXT("**none by 4.75 s**"), AtFourSeventyFive, 0);
	TestEqual(TEXT("**the first two still at 5 s**"), AtFive, 2);
	Beats(Mode, BeatsBetweenAtThree - 1);
	const int32 BeforeEleven = Mode->GraveRisenStanding().Num();
	Beat(Mode);
	const int32 AtEleven = Mode->GraveRisenStanding().Num();
	TestEqual(TEXT("**none more before 11 s**"), BeforeEleven, 2);
	TestEqual(TEXT("**and the next two at 11 s: 6 s between**"), AtEleven, 4);
	AddInfo(FString::Printf(TEXT("DEATH LEVEL 3: %d at 4.75 s, %d at 5 s, %d at 10.75 s, %d at 11 s"), AtFourSeventyFive,
							AtFive, BeforeEleven, AtEleven));
	return true;
}

/**
 * THE DEATH BOSS AT ABILITY LEVEL 4 HARVESTS EVERY EIGHTEEN SECONDS: twenty contributions. Its first Harvest is due 18 s
 * into the fight (the coordinating session's ruling, 2026-12-11), and once one begins the next is due 18 s after its
 * start. Prints "DEATH LEVEL 4".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorDeathLevelFourTest,
	"Cataclysm.BossFloor.TheDeathBossAtAbilityLevelFourHarvestsEveryEighteenSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorDeathLevelFourTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDeathContributionsTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Grave_t* Grave = Cast<Grave_t>(
		EnterWith(*this, Scene, ECataclysmType::Death, FromDeath(20, ECataclysmDungeonSubType::Elite)));
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave)
		|| !TestEqual(TEXT("set-up: twenty contributions are ability level 4"), Grave->ContributedAbilityLevel, 4))
	{
		return false;
	}
	Grave->Tick(0.0f);
	const float Start = static_cast<float>(World->GetTimeSeconds());
	const float First = Grave->NextHarvestAtSeconds() - Start;
	TestEqual(TEXT("**its first Harvest is due 18 s in**"), First, 18.0f, 0.001f);
	World->TimeSeconds += First + 0.01;
	const float Began = static_cast<float>(World->GetTimeSeconds());
	Grave->BeginTheHarvest();
	const float Next = Grave->NextHarvestAtSeconds() - Began;
	TestEqual(TEXT("**and the next 18 s after one begins**"), Next, 18.0f, 0.001f);
	AddInfo(FString::Printf(TEXT("DEATH LEVEL 4: the first at +%.3f s, the next at +%.3f s"), First, Next));
	return true;
}

/**
 * EVERY FOUR HORDE CONTRIBUTIONS MAKE ONE MORE HEADSTONE ACTIVE AT THE START AND ONE MORE RISEN IN THE CAP. Four Horde to
 * the Death arena: 3 active after the first beat, each of them opening at once with no soul ember and no mark (ruling
 * D1), 17 activations in the whole fight, a cap of 13. AND THE YARD HOLDS IT: forty Horde, ten steps, give 22 in the
 * whole fight and never more, the 16 of the schedule and the 6 outer headstones it leaves (ruling A, 2026-12-11). The
 * first window found 22 drawn when the cap promised 24. Prints "DEATH HORDE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorDeathHordeTest,
	"Cataclysm.BossFloor.EveryFourHordeContributionsMakeOneMoreHeadstoneActiveAtTheStartAndOneMoreRisenInTheCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorDeathHordeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDeathContributionsTest;
	using Stones = FCataclysmGraveyardHeadstones;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Boss =
		EnterWith(*this, Scene, ECataclysmType::Death, FromDeath(4, ECataclysmDungeonSubType::Horde));
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("set-up: the arena holds its boss"), Boss)
		|| !TestEqual(TEXT("set-up: four Horde are one step"), Boss->ContributedCreaturesPerCall, 1))
	{
		return false;
	}
	const TArray<int32> Active = InState(Mode, ECataclysmHeadstoneState::Active);
	TestEqual(TEXT("**three headstones are active at the start**"), Active.Num(), 3);
	int32 OpenAtOnce = 0;
	for (const int32 Index : Active)
	{
		OpenAtOnce += Mode->OpenGravesNow().IsValidIndex(Index) && Mode->OpenGravesNow()[Index] != nullptr
				&& Mode->GraveMarkNow(Index) == nullptr
			? 1
			: 0;
	}
	TestEqual(TEXT("**each opens at once, unmarked**"), OpenAtOnce, 3);
	TestEqual(TEXT("**with no soul ember**"), Mode->SoulEmbersNow().Num(), 0);
	TestEqual(TEXT("**17 in the whole fight**"), Stones::ActivationsDueAt(0.0f, Boss->ContributedCreaturesPerCall), 17);
	TestEqual(TEXT("**and a cap of 13 Risen**"), FCataclysmGraveRisen::MostStandingWith(Boss->ContributedCreaturesPerCall),
			  13);

	// THE WHOLE FIGHT, DRAWN: EVERY ACTIVATION OF A FIGHT FROM FULL HEALTH TO NOTHING, WITH ONE STEP AND WITH TEN.
	const auto DrawnInAll = [](int32 Extra)
	{
		FRandomStream Stream(7);
		TArray<ECataclysmHeadstoneState> States;
		States.Init(ECataclysmHeadstoneState::Inactive, Stones::Count);
		int32 Made = 0;
		int32 Drawn = 0;
		for (const float Share : {1.0f, 0.5f, 0.0f})
		{
			Drawn += Stones::ActivateDue(Stream, States, Made, Share, Extra).Num();
		}
		return Drawn;
	};
	const int32 WithOne = DrawnInAll(1);
	const int32 WithTen = DrawnInAll(10);
	TestEqual(TEXT("**one step draws 17 in the whole fight**"), WithOne, 17);
	TestEqual(TEXT("**forty Horde, ten steps, are due 22 in all and never more**"), Stones::ActivationsDueAt(0.0f, 10), 22);
	TestEqual(TEXT("**and draw all 22**"), WithTen, 22);
	AddInfo(FString::Printf(TEXT("DEATH HORDE: %d active at the start, %d open at once, %d embers; 17 due %d, cap %d; drawn "
								 "with one step %d, with ten %d (due %d)"),
							Active.Num(), OpenAtOnce, Mode->SoulEmbersNow().Num(),
							Stones::ActivationsDueAt(0.0f, 1), FCataclysmGraveRisen::MostStandingWith(1), WithOne, WithTen,
							Stones::ActivationsDueAt(0.0f, 10)));
	return true;
}

/**
 * THE CONTROL: THE WAR BOSS AT ABILITY LEVEL 4 KEEPS ITS ATTACKS, AND ITS HORDE IS HEALTH. Twenty contributions to
 * War's arena, eight of them Horde: the Warlord is given level 4, his sword chain is still in his list, he is given no
 * creatures per call because he calls nothing (his Horde contributions become health until the Siege Standards slice,
 * slice L1a, 2026-12-11), and the War arena holds no headstone. Only the Death boss reads the level (ruling C1).
 * Until slice L1a War's boss was the Gatekeeper, whose Horde called Imps. Prints "WAR LEVEL 4".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorWarLevelFourTest,
	"Cataclysm.BossFloor.TheWarBossAtAbilityLevelFourKeepsItsAttacksAndItsHordeIsMoreSiegeStandards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorWarLevelFourTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDeathContributionsTest;
	using Warlord_t = ACataclysmWarlordCharacter;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	TArray<FCataclysmContribution> Given = FromDeath(12, ECataclysmDungeonSubType::Elite);
	Given.Append(FromDeath(8, ECataclysmDungeonSubType::Horde));
	for (FCataclysmContribution& One : Given)
	{
		One.Sender = ECataclysmType::War;
	}
	ACataclysmEnemyCharacter* Boss = EnterWith(*this, Scene, ECataclysmType::War, Given);
	if (!TestNotNull(TEXT("set-up: the arena holds its boss"), Boss))
	{
		return false;
	}
	TestFalse(TEXT("**War's boss is not the Gatekeeper of the graveyard**"), Boss->IsA<Grave_t>());
	TestTrue(TEXT("**War's boss is the Warlord**"), Boss->IsA<Warlord_t>());
	TestEqual(TEXT("**it is given ability level 4**"), Boss->ContributedAbilityLevel, 4);
	// CHANGED ON PURPOSE IN SLICE L3 (2026-12-12, ruling J8): he calls nothing, but his Horde is one more Siege Standard
	// at each Reforged for every four, read from the creatures-per-call figure. Eight Horde are two more.
	TestEqual(TEXT("**and two more Siege Standards from eight Horde, read as creatures per call**"),
			  Boss->ContributedCreaturesPerCall, 2);
	const Warlord_t* Warlord = Cast<Warlord_t>(Boss);
	TestEqual(TEXT("**so each Reforged plants five**"), Warlord ? Warlord->StandardsToPlant() : -1, 5);
	const TArray<FCataclysmEnemyAbility> Kit = Boss->EnemyAbilities();
	TestTrue(TEXT("**his sword chain is still an attack he can choose**"),
			 Kit.IsValidIndex(Warlord_t::SwordChainAbility)
				 && Kit[Warlord_t::SwordChainAbility].Phase != Grave_t::PhaseNeverReached);
	TestEqual(TEXT("**and the War arena holds no headstone**"), Scene.Mode->HeadstonesNow().Num(), 0);
	AddInfo(FString::Printf(TEXT("WAR LEVEL 4: level %d, %d more per call, %d headstones"), Boss->ContributedAbilityLevel,
							Boss->ContributedCreaturesPerCall, Scene.Mode->HeadstonesNow().Num()));
	return true;
}

// ---------------------------------------------------------------------------
// A Cataclysm arena's boss waits for the player's first action. The project owner, 2026-12-11: "he starts attacking as
// soon as you load in. Should probably wait until the player moves. There doesn't need to be a notification or anything
// on screen or a pause ... just make it so he takes no action until the player does." The coordinating session ruled it
// for every Cataclysm arena's boss, and that the headstones wait with it.
// ---------------------------------------------------------------------------

namespace CataclysmBossWaitsTest
{
	using namespace CataclysmGraveGraspTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;

	/** One quarter-second step of everything a waiting boss could act through: the game mode, its brain and its body. */
	void StepAll(UWorld* World, ACataclysmDungeonGameMode* Mode, ACataclysmEnemyCharacter* Boss,
				 ACataclysmEnemyController* Brain)
	{
		const float Step = ACataclysmDungeonGameMode::SecondsBetweenWaveChecks;
		World->TimeSeconds += Step;
		Mode->Tick(Step);
		if (Brain)
		{
			Brain->Think();
		}
		Boss->Tick(Step);
	}
}

/**
 * THE DEATH BOSS DOES NOTHING UNTIL THE PLAYER MOVES HALF A METRE. Entered with the wait left on: for 3 s of steps of the
 * game mode, the boss's brain and its body, it chooses no ability, its brain stays idle, it stands where it was placed,
 * no headstone becomes active, its first Harvest's clock does not start and no creature's blow lands on the player.
 * A move of 40 cm leaves it waiting; one of 60 cm ends the wait, and then the first two headstones become active, the
 * Harvest's clock starts and its brain acts. Prints "BOSS WAITS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorBossWaitsForAMoveTest,
	"Cataclysm.BossFloor.TheDeathBossDoesNothingUntilThePlayerMovesHalfAMetre",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorBossWaitsForAMoveTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossWaitsTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable())
		|| !EnterArena(*this, Scene, ECataclysmType::Death, /*bWakeTheBoss=*/false))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	ACataclysmEnemyController* Brain = Grave ? Cast<ACataclysmEnemyController>(Grave->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave)
		|| !TestNotNull(TEXT("set-up: with its brain"), Brain))
	{
		return false;
	}
	ACataclysmPlayerCharacter* Target = Player.Character;
	Toughen(Target);
	// BLOWS A CREATURE LANDS ON THE PLAYER, COUNTED AS THE GAME ANNOUNCES THEM, not the player's health: until the
	// owner's 2026-12-12 the arena's Necrotic Ground burned the player whether or not the boss waits (the coordinating
	// session, 2026-12-11), and anything a floor deals comes from its hazard source, which is not a creature.
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestNotNull(TEXT("set-up: the announcer"), Events))
	{
		return false;
	}
	int32 BlowsOnThePlayer = 0;
	const FDelegateHandle Listening =
		Events->OnHit.AddLambda([&BlowsOnThePlayer, Target](const FCataclysmHitNotice& Notice)
		{
			const bool bByACreature = Cast<ACataclysmEnemyCharacter>(Notice.Attacker) != nullptr
				|| Cast<ACataclysmEnemyCharacter>(Notice.DealtBy) != nullptr;
			BlowsOnThePlayer += Notice.Target == Target && bByACreature ? 1 : 0;
		});
	ON_SCOPE_EXIT { Events->OnHit.Remove(Listening); };
	const FVector BossAt = Grave->GetActorLocation();

	TestTrue(TEXT("**the boss waits as the arena is entered**"), Mode->IsTheCataclysmBossWaiting());
	TestTrue(TEXT("**and takes no hostile action, so its modifier rows are paused**"), Grave->TakesNoHostileAction());

	// 3 S OF STEPS WITH THE PLAYER STANDING STILL.
	for (int32 Index = 0; Index < 12; ++Index)
	{
		StepAll(World, Mode, Grave, Brain);
	}
	const double BossMoved = FVector::Dist2D(Grave->GetActorLocation(), BossAt);
	TestTrue(TEXT("**after 3 s of the player standing still, it still waits**"), Mode->IsTheCataclysmBossWaiting());
	TestTrue(TEXT("**it lies as a heap of corpses until then**"), Grave->IsAHeap());
	TestEqual(TEXT("**its brain has begun no ability**"), Brain->WindingUpAbility, static_cast<int32>(INDEX_NONE));
	TestTrue(TEXT("**its brain is idle**"), Brain->LastAction == ECataclysmBrainAction::Idle);
	TestTrue(FString::Printf(TEXT("**it stands where it was placed: moved %.2f cm**"), BossMoved), BossMoved < 1.0);
	TestEqual(TEXT("**no headstone is active**"), InState(Mode, ECataclysmHeadstoneState::Active).Num(), 0);
	TestTrue(TEXT("**its first Harvest's clock has not started**"), Grave->NextHarvestAtSeconds() < 0.0f);
	TestEqual(TEXT("**no creature's blow has landed on the player**"), BlowsOnThePlayer, 0);

	// 40 CM IS NOT A MOVE; 60 CM IS.
	const FVector From = Target->GetActorLocation();
	PutAt(Target, From + FVector(40.0, 0.0, 0.0));
	Mode->Tick(0.0f);
	TestTrue(TEXT("**a move of 40 cm leaves it waiting**"), Mode->IsTheCataclysmBossWaiting());
	PutAt(Target, From + FVector(60.0, 0.0, 0.0));
	Mode->Tick(0.0f);
	TestFalse(TEXT("**a move of 60 cm ends the wait**"), Mode->IsTheCataclysmBossWaiting());
	TestFalse(TEXT("**and its modifier rows run again**"), Grave->TakesNoHostileAction());

	StepAll(World, Mode, Grave, Brain);
	const int32 ActiveAfter = InState(Mode, ECataclysmHeadstoneState::Active).Num();
	TestEqual(TEXT("**then the first two headstones become active**"), ActiveAfter, 2);
	TestTrue(TEXT("**its first Harvest's clock starts**"), Grave->NextHarvestAtSeconds() > 0.0f);
	// THE HEAP GETS UP FIRST, 2 S, AND THEN ITS BRAIN ACTS.
	TestFalse(TEXT("**it is no heap any more**"), Grave->IsAHeap());
	TestTrue(TEXT("**it gets up**"), Grave->LastMove() == &Grave_t::Moves::HeapGetsUp && Grave->IsBusyWithItsBody());
	for (float Ran = 0.0f; Ran < Grave_t::Moves::HeapGetsUp.Seconds; Ran += ACataclysmDungeonGameMode::SecondsBetweenWaveChecks)
	{
		StepAll(World, Mode, Grave, Brain);
	}
	StepAll(World, Mode, Grave, Brain);
	TestTrue(TEXT("**and its brain acts**"),
			 Brain->LastAction != ECataclysmBrainAction::Idle || Brain->WindingUpAbility != INDEX_NONE);
	AddInfo(FString::Printf(TEXT("BOSS WAITS: 3 s still, boss moved %.2f cm, no ability; 40 cm waits, 60 cm wakes; "
								 "then %d headstones active, Harvest at %.2f s, brain action %d"),
							BossMoved, ActiveAfter, Grave->NextHarvestAtSeconds(), static_cast<int32>(Brain->LastAction)));
	return true;
}

/**
 * A SKILL OR AN ATTACK THE PLAYER USES ENDS THE WAIT; AN AURA SWITCHING ON, OR ANOTHER CREATURE'S SKILL, DOES NOT. Each
 * through `UCataclysmCombatEvents::NoteSkillUsed`, the announcement every skill shape, the basic attack and a trap's
 * press make. Prints "BOSS WAKES ON A SKILL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorBossWakesOnASkillTest,
	"Cataclysm.BossFloor.TheWaitingBossWakesWhenThePlayerUsesASkillButNotWhenAnAuraSwitchesOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorBossWakesOnASkillTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossWaitsTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable())
		|| !EnterArena(*this, Scene, ECataclysmType::Death, /*bWakeTheBoss=*/false))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	Mode->Tick(0.0f);
	const FGameplayTagContainer NoTags;
	UCataclysmCombatEvents::NoteSkillUsed(Player.Character, TEXT("An aura"), NoTags, ECataclysmAbilitySlot::Aura,
										  nullptr, /*bHasCooldown=*/false);
	const bool bAfterAura = Mode->IsTheCataclysmBossWaiting();
	TestTrue(TEXT("**an aura the player switches on leaves it waiting**"), bAfterAura);
	UCataclysmCombatEvents::NoteSkillUsed(Grave, TEXT("The boss's own"), NoTags, ECataclysmAbilitySlot::Special,
										  nullptr, /*bHasCooldown=*/false);
	const bool bAfterAnother = Mode->IsTheCataclysmBossWaiting();
	TestTrue(TEXT("**a skill another creature uses leaves it waiting**"), bAfterAnother);
	UCataclysmCombatEvents::NoteSkillUsed(Player.Character, TEXT("A basic attack"), NoTags,
										  ECataclysmAbilitySlot::BasicAttack, nullptr, /*bHasCooldown=*/false);
	const bool bAfterAttack = Mode->IsTheCataclysmBossWaiting();
	TestFalse(TEXT("**the player's basic attack ends the wait**"), bAfterAttack);
	AddInfo(FString::Printf(TEXT("BOSS WAKES ON A SKILL: waiting after an aura %d, after another's skill %d, after the "
								 "player's attack %d"),
							bAfterAura ? 1 : 0, bAfterAnother ? 1 : 0, bAfterAttack ? 1 : 0));
	return true;
}

/**
 * ANYTHING THAT STRIKES THE WAITING BOSS ENDS THE WAIT, the player's minion, turret and reflect included, as the
 * coordinating session ruled. A blow on another creature does not. Prints "BOSS WAKES ON A HIT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorBossWakesOnAHitTest,
	"Cataclysm.BossFloor.TheWaitingBossWakesWhenAnythingStrikesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorBossWakesOnAHitTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossWaitsTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable())
		|| !EnterArena(*this, Scene, ECataclysmType::Death, /*bWakeTheBoss=*/false))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Grave_t* Grave = GraveBossIn(Mode);
	if (!TestNotNull(TEXT("set-up: the arena holds the Gatekeeper of the graveyard"), Grave))
	{
		return false;
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ACataclysmEnemyCharacter* Other = World->SpawnActor<ACataclysmEnemyCharacter>(
		ACataclysmEnemyCharacter::StaticClass(), Player.Character->GetActorLocation() + FVector(400.0, 300.0, 0.0),
		FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("set-up: an ordinary creature"), Other))
	{
		return false;
	}
	Mode->Tick(0.0f);
	for (ACataclysmEnemyCharacter* Struck : {Other, static_cast<ACataclysmEnemyCharacter*>(Grave)})
	{
		Struck->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(),
																	  0.0f);
	}
	UCataclysmSkillEffects::ApplyHit(Player.Character, Other, 1.0f);
	const bool bAfterOther = Mode->IsTheCataclysmBossWaiting();
	TestTrue(TEXT("**a blow on another creature leaves it waiting**"), bAfterOther);
	// STRUCK BY ANOTHER CREATURE, NOT THE PLAYER: anything that strikes it counts. A blow lands only from a caster with
	// weapon damage (`UCataclysmSkillEffects::ApplyHit`), so the creature is given some, and the blow is checked to land.
	Other->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(),
																100.0f);
	const float Landed = UCataclysmSkillEffects::ApplyHit(Other, Grave, 1.0f);
	if (!TestTrue(FString::Printf(TEXT("set-up: the creature's blow landed, for %.1f"), Landed), Landed > 0.0f))
	{
		return false;
	}
	const bool bAfterHit = Mode->IsTheCataclysmBossWaiting();
	TestFalse(TEXT("**a blow on the boss from another creature ends the wait**"), bAfterHit);
	AddInfo(FString::Printf(TEXT("BOSS WAKES ON A HIT: waiting after a blow elsewhere %d, after a blow on it %d"),
							bAfterOther ? 1 : 0, bAfterHit ? 1 : 0));
	return true;
}

/**
 * THE PSYKER'S ARENA AND WAR'S WAIT AS THE GRAVEYARD DOES. The Psyker: waiting as its arena is entered, its brain idle,
 * and while it waits its body's step starts no Psychic Nova clock and raises no Soul Anchor; woken, its next step starts
 * the clock. War's round room: its Gatekeeper waits, its brain is idle and it does not move in 3 s, and an ordinary
 * creature that arrives during the wait waits too until the wake. Prints "OTHER ARENAS WAIT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorOtherArenasWaitTest,
	"Cataclysm.BossFloor.ThePsykersArenaAndWarsArenaWaitForThePlayerToo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorOtherArenasWaitTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossWaitsTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	FString Said;
	for (const ECataclysmType Arena : {ECataclysmType::Demonic, ECataclysmType::War})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a test world was created"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FBossFloorPlayer Player(World);
		const FBossFloorScene Scene = MakeBossFloorScene(World);
		if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
			|| !TestTrue(TEXT("a possessed player"), Player.IsUsable())
			|| !EnterArena(*this, Scene, Arena, /*bWakeTheBoss=*/false))
		{
			return false;
		}
		ACataclysmDungeonGameMode* Mode = Scene.Mode;
		ACataclysmEnemyCharacter* Boss = Mode->CataclysmBossNow();
		ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
		if (!TestNotNull(TEXT("set-up: the arena holds its boss"), Boss) || !TestNotNull(TEXT("set-up: with its brain"), Brain))
		{
			return false;
		}
		const TCHAR* Name = Arena == ECataclysmType::Demonic ? TEXT("the Psyker") : TEXT("War's Gatekeeper");
		TestTrue(FString::Printf(TEXT("**%s waits as its arena is entered**"), Name), Mode->IsTheCataclysmBossWaiting());
		const FVector BossAt = Boss->GetActorLocation();
		for (int32 Index = 0; Index < 12; ++Index)
		{
			StepAll(World, Mode, Boss, Brain);
		}
		const double Moved = FVector::Dist2D(Boss->GetActorLocation(), BossAt);
		TestTrue(FString::Printf(TEXT("**%s still waits after 3 s**"), Name), Mode->IsTheCataclysmBossWaiting());
		TestTrue(FString::Printf(TEXT("**%s's brain is idle**"), Name), Brain->LastAction == ECataclysmBrainAction::Idle);
		TestTrue(FString::Printf(TEXT("**%s stands where it was placed: moved %.2f cm**"), Name, Moved), Moved < 1.0);
		if (ACataclysmPsykerCharacter* Psyker = Cast<ACataclysmPsykerCharacter>(Boss))
		{
			const bool bNovaHeld = Psyker->NextPsychicNovaAtSeconds == TNumericLimits<float>::Max();
			TestTrue(TEXT("**its Psychic Nova's clock has not started**"), bNovaHeld);
			TestEqual(TEXT("**and it has raised no Soul Anchor**"), Psyker->SoulAnchorsRaised, 0);
			Mode->WakeTheCataclysmBoss(TEXT("the test"));
			Psyker->Tick(0.0f);
			TestTrue(TEXT("**woken, its next step starts the Nova's clock**"),
					 Psyker->NextPsychicNovaAtSeconds < TNumericLimits<float>::Max());
			Said += FString::Printf(TEXT("Psyker moved %.2f cm, Nova held %d, anchors %d; "), Moved, bNovaHeld ? 1 : 0,
									Psyker->SoulAnchorsRaised);
		}
		else
		{
			// AND A CREATURE THAT ARRIVES DURING THE WAIT, as a dungeon modifier's would, waits from the next step; the
			// player's first action releases it with the boss. The coordinating session, 2026-12-11.
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			ACataclysmEnemyCharacter* Arrived = World->SpawnActor<ACataclysmEnemyCharacter>(
				ACataclysmEnemyCharacter::StaticClass(), BossAt + FVector(400.0, 0.0, 0.0), FRotator::ZeroRotator, Spawn);
			if (!TestNotNull(TEXT("set-up: an ordinary creature arrives during the wait"), Arrived))
			{
				return false;
			}
			StepAll(World, Mode, Boss, Brain);
			const bool bArrivedWaits = Arrived->bWaitsForThePlayersFirstAction;
			Mode->WakeTheCataclysmBoss(TEXT("the test"));
			const bool bArrivedReleased = !Arrived->bWaitsForThePlayersFirstAction;
			TestTrue(TEXT("**a creature that arrives during the wait waits from the next step**"), bArrivedWaits);
			TestTrue(TEXT("**and the player's first action releases it with the boss**"), bArrivedReleased);
			Said += FString::Printf(TEXT("War's Gatekeeper moved %.2f cm, brain action %d; a creature arriving waits %d, "
										 "released %d"),
									Moved, static_cast<int32>(Brain->LastAction), bArrivedWaits ? 1 : 0,
									bArrivedReleased ? 1 : 0);
		}
	}
	AddInfo(FString::Printf(TEXT("OTHER ARENAS WAIT: %s"), *Said));
	return true;
}

/**
 * A LOADED ARENA'S BOSS WAITS AGAIN: a load hands the saved boss to `RestoreCreatureRoles`, which notes it as the
 * Cataclysm Boss, so it waits for the player's first action as a fresh floor's does. With no pause and nothing on screen.
 * Prints "LOADED BOSS WAITS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossFloorLoadedBossWaitsTest,
	"Cataclysm.BossFloor.ALoadedArenasBossWaitsForThePlayerAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossFloorLoadedBossWaitsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossWaitsTest;
	const FCataclysmBuiltCataclysmsForTests AsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FBossFloorPlayer Player(World);
	const FBossFloorScene Scene = MakeBossFloorScene(World);
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Scene.Mode)
		|| !TestTrue(TEXT("a possessed player"), Player.IsUsable()) || !EnterArena(*this, Scene, ECataclysmType::War))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	const bool bWaitingAfterTheSetUp = Mode->IsTheCataclysmBossWaiting();
	TestFalse(TEXT("set-up: the set-up woke the boss it entered with"), bWaitingAfterTheSetUp);

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ACataclysmEnemyCharacter* Saved = World->SpawnActor<ACataclysmGatekeeperCharacter>(
		ACataclysmGatekeeperCharacter::StaticClass(), FVector(800.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("set-up: the saved Cataclysm Boss was put back"), Saved))
	{
		return false;
	}
	Saved->SetRarityStep(Mode->CataclysmBossRungHere());
	FCataclysmSavedCreature BossRecord;
	BossRecord.RarityStep = Mode->CataclysmBossRungHere();
	Mode->RestoreCreatureRoles(*Saved, BossRecord);
	const bool bIsTheBoss = Mode->CataclysmBossNow() == Saved;
	TestTrue(TEXT("set-up: the load's Gatekeeper is the floor's Cataclysm Boss"), bIsTheBoss);
	TestTrue(TEXT("**the loaded boss waits for the player's first action**"), Saved->bWaitsForThePlayersFirstAction);
	TestTrue(TEXT("**and the game mode says so**"), Mode->IsTheCataclysmBossWaiting());
	AddInfo(FString::Printf(TEXT("LOADED BOSS WAITS: after the set-up %d, the loaded boss is the boss %d and waits %d"),
							bWaitingAfterTheSetUp ? 1 : 0, bIsTheBoss ? 1 : 0,
							Saved->bWaitsForThePlayersFirstAction ? 1 : 0));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
