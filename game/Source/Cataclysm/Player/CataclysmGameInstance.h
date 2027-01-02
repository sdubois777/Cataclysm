// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmCharacterLook.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/GameInstance.h"
#include "Items/CataclysmLootFilterPreferences.h"
#include "Save/CataclysmSavePartition.h"
#include "CataclysmGameInstance.generated.h"

class ACataclysmPlayerState;
class UCataclysmAccountSave;
class UCataclysmEmpireRun;
class UCataclysmSaveWriter;
struct FCataclysmDayReport;
struct FCataclysmEmpireTreePlayerBonuses;
struct FCataclysmPassiveAllocation;

/**
 * The empire upgrade tree the character playing has, and the bank it is bought with: what
 * `UCataclysmGameInstance::EmpireTreeHeldBy` answers. Issue #2741 slice 1b.
 *
 * POINTERS INTO WHAT HOLDS THEM, to read and change at once and never to keep: the account record the game instance
 * holds (`HeldAccount`), which asking `AccountFor` for another partition replaces; or, for a Solo Self-Found character,
 * its player state's own two fields, which its character record saves (slice 1c). Behind the same two pointers, so
 * nothing that reads them asks which it is -- except what raises the save trigger, which reads `bTheCharactersOwn`.
 */
struct FCataclysmHeldEmpireTree
{
	/** Empire upgrade points banked and not yet spent; null when there is no tree. */
	double* Bank = nullptr;

	/** What the tree has bought; null when there is no tree. */
	FCataclysmPassiveAllocation* Allocation = nullptr;

	/**
	 * How many respecs of this tree are free; null when there is no tree. The owner's yes of 2026-12-30: one for every
	 * account and every Solo Self-Found character that existed that day, none for a new one. A free respec costs no
	 * days and is used before a paid one (`UCataclysmGameInstance::RespecEmpireTree`).
	 */
	int32* FreeRespecs = nullptr;

	/** Whether the next respec of this tree is free. */
	bool HasAFreeRespec() const { return FreeRespecs != nullptr && *FreeRespecs > 0; }

	/** Why there is no tree, in a sentence a screen or a log can show; empty when there is one. */
	FString Why;

	/**
	 * True when the tree and bank are a Solo Self-Found character's own, which its character record saves; false when
	 * they are its lethality mode's, which the account record saves. Issue #2741 slice 1c.
	 */
	bool bTheCharactersOwn = false;

	bool IsHeld() const { return Bank != nullptr && Allocation != nullptr; }
};

/**
 * A character made on the front end's new-character screen, waiting for the level its Confirm opened to begin: the name
 * and partition, locked at creation, the weapon type and damage type, and its look, which can be changed later. Issue #753,
 * select-screen step 4a; the look since 2026-12-30.
 */
struct FCataclysmPendingCreation
{
	bool bPending = false;
	FString Name;
	FCataclysmCharacterPartition Partition;
	FName WeaponType;
	FName DamageType;
	FCataclysmCharacterLook Look;
};

/**
 * What survives travelling between levels. Today that is the empire run.
 *
 * WHY THE RUN CANNOT LIVE ON THE GAME MODE. A game mode is created per level and
 * destroyed with it, and the player is going to walk out of the capital into a
 * dungeon level and back again forty days later. An empire that started over
 * every time the level changed would not be an empire. `ACataclysmGameMode`'s own
 * header already says where it belongs: "This game has a run that ends when the
 * capital falls or the boss dies, and the empire layer owns that."
 *
 * A game instance is created once when the game starts and lives until it quits,
 * which is exactly the lifetime a run wants.
 *
 * WHY THERE WAS NONE UNTIL NOW. Nothing needed one. `game/Config/DefaultEngine.ini`
 * set `GlobalDefaultGameMode` and no game instance class at all, so the engine's
 * own `UGameInstance` was used. This is the first thing in the project whose
 * lifetime is longer than a level's. Issue #1087.
 *
 * WHAT IT DOES NOT DO YET:
 *
 *   - **It does not advance the day by itself.** Nothing does. The day moves
 *     when a console command says so, and eventually when the player finishes a
 *     dungeon or spends days at the forge.
 *   - **It does not load or save a run itself.** The save writer reads the
 *     run from here, and `FCataclysmSaveLoad` puts a loaded one into
 *     `EmpireRun` (#753).
 *   - **It does nothing when the run is lost.** The Cataclysm reaching the
 *     Pillar opens the Last Stand, which is issue #43.
 */
UCLASS()
class CATACLYSM_API UCataclysmGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	/** Asks for the files of the lava world too, so that the first lava floor finds them there and does not hold the game. */
	virtual void Init() override;

	/**
	 * Waits for the save writes still under way before the engine takes anything down: `FCataclysmSaveStorage::FinishTheWrites`. The world has ended its play by then, so no save
	 * comes after.
	 */
	virtual void Shutdown() override;

	/**
	 * The run in progress, or null before one has been started.
	 *
	 * NULL RATHER THAN AN EMPTY RUN, so "no run has been started" and "a run in
	 * which nothing has happened yet" are different states. They are: the second
	 * has a surge due.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	TObjectPtr<UCataclysmEmpireRun> EmpireRun;

	/**
	 * The run in progress, starting one if there is none.
	 *
	 * THE SEED COMES FROM THE CLOCK, so two sessions are two different empires.
	 * A run started deliberately, by a console command or a test, passes its own
	 * seed to `BeginEmpireRun` and gets the same empire every time.
	 *
	 * AND THE DIFFICULTY TIER COMES FROM THE GAME, through `BeginEmpireRun`
	 * below rather than through a second read here. This is the path
	 * `Cataclysm.EmpireMap` and `Cataclysm.EmpireAdvance` reach, so it is the
	 * one that has to be right. Issue #1444.
	 *
	 * IT NAMES NO CHARACTER, so the clock's seed also draws the run's Cataclysms
	 * (`BeginEmpireRun`). In the C++, only console commands and the M key reach
	 * it (`Cataclysm.EmpireMap` and M through
	 * `ACataclysmPlayerController::ToggleEmpireMap`, `Cataclysm.EmpireAdvance`,
	 * `Cataclysm.EnterDungeon`); a character's run comes through
	 * `BeginACharactersEmpireRun`, and once one is held none of these begins
	 * another. Issue #1324 slice 6a; the M key since 2026-11-17.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Empire")
	UCataclysmEmpireRun* GetOrBeginEmpireRun();

	/**
	 * THE CHARACTER SELECT SCREEN'S HAND-OVER, which outlives the level travel between the screen and the game. Issue
	 * #753, select-screen step 3a, ruled 2026-10-31.
	 *
	 * `PendingCharacterId`: the character Continue chose, loaded by `ACataclysmGameMode::LoadThePendingCharacter` when
	 * the level it opened begins, and cleared before that load runs; invalid when nothing is pending, which is every
	 * start but a Continue. `LastLoadRefusal`: why that load was refused, which the screen shows and clears.
	 * `LastLoadNotice`: why it began a new run instead, kept and logged; the heads-up display shows it later (ruled).
	 */
	FGuid PendingCharacterId;
	FString LastLoadRefusal;
	FString LastLoadNotice;

	/**
	 * THE CAPITAL'S WALK, carried to the dungeon level with the character (`PendingCharacterId`): the empire dungeon the
	 * arriving dungeon level enters once the character is loaded (`ACataclysmDungeonGameMode::EnterThePendingWalkIfReady`),
	 * cleared before it is entered. INDEX_NONE when no walk is pending. Issue #2733 slice 3.
	 */
	int32 PendingWalkDungeonId = INDEX_NONE;

	/** The floor that walk begins on, above 1 only for `Cataclysm.WarSiege`. Back to 1 before the walk begins. */
	int32 PendingWalkFloor = 1;

	/**
	 * A PRACTICE FIGHT ASKED FOR IN A LEVEL WITH NO FLOORS, carried to the dungeon level with the character as
	 * `PendingWalkDungeonId` is, and cleared before it begins: whose boss, and at which difficulty tier. Tier 0 when none is
	 * pending. See `ACataclysmGameMode::BeginPracticeFight`.
	 */
	ECataclysmType PendingPracticeCataclysm = ECataclysmType::None;
	int32 PendingPracticeTier = 0;

	/**
	 * THE PLAY LOOP LOG'S ACCOUNT OF A WALK'S DAYS AWAY, carried from the dungeon level to the capital, which says it in
	 * its arrival line and empties it (`FCataclysmPlayLoopLog::AwayAccount`). Built where the days' own reports still
	 * exist: the run record keeps only their summary, and a dungeon the days resolved is no longer on the run. NOT SAVED:
	 * a log line, lost with the session, like the game instance. Empty when no walk has just ended. Issue #2733 slice 4.
	 */
	FString PlayLoopAwayAccount;

	/**
	 * WHAT THE LAST DAYS SPENT IN THE CAPITAL DID, in the words the screen whose press spent them shows after it: "Meanwhile,
	 * days 97 to 99: dungeons resolved: 13 (the dungeon on Outpost (-3,0)); cities hit: Outpost (-3,0) lost 750 defence
	 * and 1200 people; cities fallen: none; no surge." Set by `KeepCapitalDays` each time a forge craft or the empire
	 * upgrade tree's respec passes its days, and EMPTY WHEN THOSE DAYS DID NOTHING it names, or none passed, so a screen
	 * shows it only when there is something to say. Issue #2857, the owner's ruling of 2026-11-22. NOT SAVED: a screen's
	 * message, read straight after the press.
	 */
	FString CapitalDaysAccount;

	/**
	 * THE RARITIES TICKED ON THE FORGE'S DISMANTLE TAB (2026-12-18), one bit each (`FCataclysmForgeDismantleBatch::
	 * BitOf`): none when the game starts, kept from one opening of the forge to the next until the game closes. NOT
	 * SAVED: a screen's choice, lost with the session, like the game instance.
	 */
	uint8 ForgeDismantleRarities = 0;

	/** The new character the new-character screen made, made by the level's start and cleared first. Step 4a. */
	FCataclysmPendingCreation PendingCreation;

	/**
	 * Throws away whatever run was in progress and starts a fresh one.
	 *
	 * @param Seed          what to seed it with. The same seed gives the same
	 *                      empire: the same waves on the same cities, and
	 *                      therefore the same cities lost on the same days.
	 * @param Mode          how surges escalate. An open tuning question; see
	 *                      `ECataclysmSurgeMode`.
	 * @param LethalityRung 0 Standard, 1 Hardcore, 2 Heretic. Heretic surges
	 *                      bring 25% more dungeons.
	 * @param DifficultyTier which tier the run is played at, 1 to 8, or 0 to
	 *                      take whatever tier the game is being played at. It
	 *                      decides how many Cataclysms the run faces and how
	 *                      many modifiers each dungeon carries.
	 *
	 * **ZERO MEANS ASK THE GAME, AND IT IS THE DEFAULT.** The tier then comes
	 * from `ACataclysmGameMode::DifficultyTierIn`, which is the one place that
	 * answers what tier this world is being played at: the
	 * `Cataclysm.DifficultyTier` console variable when it has been set above
	 * zero, then the game mode's own `DifficultyTier`, then tier 1.
	 *
	 * IT IS READ HERE RATHER THAN BY EACH CALLER, because this is the only door
	 * into a run and a caller that forgets to pass a tier is exactly what went
	 * wrong before: every run the game started was tier 1, faced one Cataclysm
	 * and gave every dungeon one modifier, whatever tier the player was
	 * fighting at. Issue
	 * [#1444](https://github.com/sdubois777/Cataclysm/issues/1444).
	 *
	 * ZERO RATHER THAN A SECOND FUNCTION, because `Cataclysm.DifficultyTier`
	 * already uses zero to mean "nobody said, work it out" and a second
	 * convention for the same question would be one more thing to remember.
	 *
	 * A POSITIVE TIER IS USED AS GIVEN AND IS NOT CLAMPED, so a caller that
	 * wants a run outside the eight tiers still gets one and nothing that could
	 * reach `UCataclysmEmpireRun::Begin` before is refused now.
	 * `Cataclysm.EmpireBegin` clamps its own argument before it gets here.
	 *
	 * THE TIER IS READ ONCE, WHEN THE RUN STARTS, AND KEPT.
	 * `docs/Cataclysm_GDD_v2.md` section XII: "A run is played at a fixed tier,
	 * so a player does not move up the tiers inside a run; they finish a
	 * campaign and start the next one higher." Typing a new tier at the console
	 * part way through therefore changes what armour is worth and does not
	 * re-tier the campaign; the next `Cataclysm.EmpireBegin` picks it up.
	 *
	 * **THE TIER COMES FROM THE CHARACTER**, since issue
	 * [#1472](https://github.com/sdubois777/Cataclysm/issues/1472): a new
	 * character's run, and a loaded character's new run, are begun with the
	 * character's tier passed in. With no tier passed -- a console command, a
	 * test -- this falls back to `ACataclysmGameMode::DifficultyTierIn` as
	 * before. A won run's raise (`RaiseDifficultyTierForAWin`) is called by
	 * `BeginTheRunAfterAWin` below, since issue #1324 slice 6e; **this said
	 * nothing in play called it until #1324 made a run winnable.** Once begun,
	 * the level's game mode takes the run's tier (`TakeTheRunsTier`).
	 *
	 * IT ALSO FILLS THE RUN'S MODIFIER POOL, which is the one thing a run cannot
	 * do for itself: `DT_DungeonModifiers` has a row type in this module and
	 * `CataclysmEmpire` must not depend on it, so the caller that has both
	 * modules is the one that joins them. Issue #41.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Empire")
	UCataclysmEmpireRun* BeginEmpireRun(
		int32 Seed = 0,
		ECataclysmSurgeMode Mode = ECataclysmSurgeMode::Static,
		int32 LethalityRung = 0,
		int32 DifficultyTier = 0);

	/**
	 * Throws away whatever run was in progress and starts a CHARACTER'S run: as `BeginEmpireRun`, except that the
	 * Cataclysms it faces are drawn from the character's Cataclysm order seed rather than from the run's `Seed`
	 * (`UCataclysmEmpireRun::BeginForCharacter`). Issue #1324 slice 6a, ruled 2026-11-02 from
	 * `docs/Cataclysm_GDD_v2.md`, Ending a Run: "The same tier means the same Cataclysms, by name and not only by count."
	 *
	 * THE TWO DOORS A CHARACTER'S RUN COMES THROUGH IN PLAY: a new character's (`ACataclysmGameMode::
	 * MakeThePendingCharacter`) and a loaded character's new run (`FCataclysmSaveLoad::CharacterAndRun`). Both pass
	 * `ACataclysmPlayerState::GetCataclysmOrderSeed` or the record's `CataclysmOrderSeed`. `BeginEmpireRun` is this with
	 * the run's own seed as the order seed, for a caller that names no character: a console command, a test.
	 *
	 * THE RUN'S FIRST SURGE FIRES HERE, ON DAY 0 (`UCataclysmEmpireRun::FireOpeningSurge`), so every run the game
	 * begins -- through either door above, `BeginEmpireRun`, `GetOrBeginEmpireRun` or `BeginTheRunAfterAWin` -- opens
	 * with its dungeons standing. A run restored from a save does not come through here and does not fire it again.
	 * Issue #2733.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Empire")
	UCataclysmEmpireRun* BeginACharactersEmpireRun(
		int32 Seed,
		int32 CataclysmOrderSeed,
		ECataclysmSurgeMode Mode = ECataclysmSurgeMode::Static,
		int32 LethalityRung = 0,
		int32 DifficultyTier = 0);

	/**
	 * Throws away whatever run was in progress and starts one that faces exactly `Facing`, in its order, whatever the
	 * character's seed would draw. FOR LOOKING AT ONE CATACLYSM: `Cataclysm.OpenDungeon` (`FCataclysmOpenDungeon`) is its
	 * only caller, and nothing a player does in play reaches it.
	 *
	 * `DifficultyTier` IS AS IN `BeginEmpireRun`, 0 taking the tier the game is being played at. The tier still gives
	 * every dungeon its count of modifiers when `Facing` names fewer Cataclysms than the tier's own count.
	 *
	 * THE ESCALATION AND THE LETHALITY ARE THE REPLACED RUN'S, as the run after a win keeps them; with none in progress,
	 * the plain ones.
	 */
	UCataclysmEmpireRun* BeginEmpireRunFacing(int32 Seed, const TArray<ECataclysmType>& Facing, int32 DifficultyTier = 0);

	/**
	 * Replaces the run held with one that faces `Cataclysm` alone at `Tier`, for a practice fight. THE CALLER HAS KEPT THE
	 * CHARACTER'S OWN RUN FIRST (`UCataclysmKeptCampaign::Keep`). Its seed is the clock's, so each fight's dungeon rolls its
	 * own modifiers. Standard lethality, whatever the character's is: a run's rung decides surges, city slots and what a
	 * death costs in days, and a practice fight reaches none of them.
	 *
	 * IT OPENS WHAT THE RUN IT REPLACES OPENS, whatever `Tier` is: a practice is fought with the character as it stands
	 * in its campaign, so the tree's circles that work there work here, and no others
	 * (`UCataclysmEmpireRun::OpenTierOfTheCampaign`). Ruled 2026-12-30.
	 */
	UCataclysmEmpireRun* BeginAPracticeRun(ECataclysmType Cataclysm, int32 Tier);

private:
	/**
	 * `BeginACharactersEmpireRun`, facing `Facing` in its order rather than the character's draw at the tier
	 * (`UCataclysmEmpireRun::BeginForCharacterFacing`): the run after a win and the run after a loss keep the Cataclysms
	 * the character already faced, and a practice fight's run faces the one named. An empty `Facing` draws, which is how
	 * `BeginACharactersEmpireRun` calls it. Ruled 2026-12-05. Private: its other callers are those three and
	 * `BeginEmpireRunFacing`, all in this class.
	 *
	 * @param bOpensWithTheTier `UCataclysmEmpireRun::bOpensWithTheTier` of the run begun. True for every new run; the
	 *                          run after a loss hands over the lost run's, because it replays a tier the character has
	 *                          not finished. Set before the tree's bonuses are read, so the cities are built at the
	 *                          maxima of the tree that is open.
	 * @param OpenTierOfTheCampaign `UCataclysmEmpireRun::OpenTierOfTheCampaign` of the run begun: 0 but for a practice
	 *                          fight's run. Set before the tree's bonuses are read, as the other is.
	 */
	UCataclysmEmpireRun* BeginACharactersEmpireRunFacing(int32 Seed, int32 CataclysmOrderSeed, ECataclysmSurgeMode Mode,
														 int32 LethalityRung, int32 DifficultyTier,
														 const TArray<ECataclysmType>& Facing,
														 bool bOpensWithTheTier = true, int32 OpenTierOfTheCampaign = 0);

public:

	/**
	 * The character's half of a won run, and its next run. Issue #1324 slice 6e, ruled by the coordinating session on
	 * 2026-11-02 under the owner's delegation.
	 *
	 * CALLED BY `ACataclysmDungeonGameMode::ClearEmpireDungeon` when the clear it credited won the run this instance
	 * holds (`UCataclysmEmpireRun::bWon`), after the walk was left -- which ran none of its owed days, since a win
	 * drops them (R6). Does nothing, and answers null, when this instance holds no run or one that is not won.
	 *
	 * IN THIS ORDER, and the order is the point of it:
	 *
	 *   1. WHAT WAS WON is read off the won run before anything replaces it: its tier, the day it was won, its
	 *      surge mode and lethality.
	 *   2. THE CHARACTER'S DRAW. A character that never drew a Cataclysm order seed -- the fresh start's nameless one,
	 *      one a test stands up -- is given the seed its identifier gives (`UCataclysmCharacterSave::
	 *      CataclysmOrderSeedFor` of `Writer`'s character), which is the seed its record is written with anyway.
	 *   3. THE FIRST-KILL PASSIVE POINTS (R4): a win pays for the boss of the Cataclysm that sent the won run's boss
	 *      dungeon, the last of the run's own list (`UCataclysmEmpireRun::ActiveCataclysms`) -- at tier T the T-th of
	 *      the character's draw, as the run drew it -- through `ACataclysmPlayerState::RecordCataclysmBossDefeat`, which
	 *      pays 10 the first time and nothing for a boss defeated before. Eight wins at tiers 1 to 8 pay 80. NOT
	 *      `UCataclysmRoster::OrderFor(seed)[T-1]` drawn again, as until 2026-12-05: that reads today's built list, and
	 *      paid a run begun before the list changed for a boss it never fought. A run that lists none credits none.
	 *   4. THE TIER, ONE HIGHER, held at 8 (`RaiseDifficultyTierForAWin`). BEFORE ANY RECORD IS WRITTEN: the
	 *      coordinating session's comment of 2026-11-01 on #1324.
	 *   5. THIS RUN'S KILLS START AGAIN at nought, since the run they counted is over (a judgement of the session that
	 *      built it).
	 *   6. THE NEXT RUN, AT ONCE (R7): `BeginACharactersEmpireRunFacing` with a clock seed, the character's order seed,
	 *      the won run's surge mode and lethality, the new tier, and the won run's Cataclysms in their order with one
	 *      more, the first of the character's draw not among them (`UCataclysmRoster::ActiveAfterAWin`, since
	 *      2026-12-05: until then it drew afresh, which named different ones once the built list had changed)
	 *      (`docs/Cataclysm_GDD_v2.md`, Ending a Run: "Only defeating the boss dungeon adds a Cataclysm to the next
	 *      run."). At tier 8 the tier holds, and the next run faces the same eight. It carries the win line
	 *      (`UCataclysmEmpireRun::NoteLastRunWon`).
	 *   7. WRITTEN ONCE, after all of it: `ECataclysmSaveTrigger::RunWon`, which writes the character record and the
	 *      run record. The run record goes to the slot the writer already writes, which the won run held.
	 *
	 * HERE AND NOT IN THE EMPIRE RUN, because the character, its draw, its tier and the save writer are this module's,
	 * and `CataclysmEmpire` must not depend on it. HERE AND NOT IN THE GAME MODE, because this is the one door into a
	 * run (`BeginACharactersEmpireRun`), and the run is the instance's to replace.
	 *
	 * @param Winner the player state of the character that won.
	 * @param Writer the world's save writer, or null: then nothing is written and a character with no seed is given
	 *               the zero identifier's.
	 * @return the run begun, or null when nothing was done.
	 */
	UCataclysmEmpireRun* BeginTheRunAfterAWin(ACataclysmPlayerState& Winner, UCataclysmSaveWriter* Writer);

	/**
	 * The character's half of a lost run, and the next run begun at the SAME tier. Issue #3034, slice S5 of
	 * `docs/Proposal_Cataclysm_Boss_Room.md`. The design, `docs/Cataclysm_GDD_v2.md`, Ending a Run: "What a failed run
	 * costs is the run: the empire and the tier ... the next run replays the same tier -- the same number of
	 * simultaneous Cataclysms, and the same ones -- rather than adding one." The owner, 2026-12-04: "Either you beat it
	 * and move to the next tier, or you lose and have to restart that tier".
	 *
	 * CALLED BY `ACataclysmDungeonGameMode::EndTheDungeonForADeath` for a death in an arena of the Cataclysm boss
	 * dungeon, and for a death by the player's corrupted double in any dungeon (issue #2693), after
	 * `UCataclysmEmpireRun::LoseTheRun` and after the walk was left -- which ran none of its owed days,
	 * since a loss drops them. Does nothing, and answers null, when this instance holds no run or one that is not lost.
	 *
	 * IN THIS ORDER:
	 *
	 *   1. WHAT WAS LOST is read off the lost run before anything replaces it: its tier, the day it was lost, its surge
	 *      mode and lethality.
	 *   2. THE CHARACTER'S DRAW, given as `BeginTheRunAfterAWin` gives it to a character that never drew one.
	 *   3. THIS RUN'S KILLS START AGAIN at nought; the character's lifetime count is kept (ruling R4 of 2026-12-04).
	 *   4. THE NEXT RUN, AT ONCE, AT THE LOST RUN'S TIER: `BeginACharactersEmpireRunFacing` with a clock seed, the
	 *      character's order seed, the lost run's surge mode and lethality, the same tier, and the lost run's
	 *      Cataclysms -- so it faces the same ones, by name and in order. Since 2026-12-05: until then it drew afresh,
	 *      which named different ones once the built list had changed. A run that lists none draws. It carries the
	 *      lost-run line
	 *      (`UCataclysmEmpireRun::NoteLastRunLost`, ruling R1).
	 *
	 * NO TIER IS RAISED, NO BOSS DEFEAT IS RECORDED, NO PASSIVE POINTS ARE PAID. Nothing outside the run is touched:
	 * the character's level, equipment and passive trees, the empire upgrade tree and its bank, the account's gold and
	 * the shared stash are all held outside the run.
	 *
	 * NO SAVE TRIGGER OF ITS OWN (ruling R3 of 2026-12-04): `ACataclysmPlayerCharacter::Revive` raises
	 * `DeathProcessed` after this, which writes the run record -- the new run's, run kills included -- even when a run
	 * record was written earlier in the frame; and the trip back to the capital that follows writes the character record
	 * and the run record (`LeavingTheLevel`). The character record holds nothing a loss changes, except the order seed of
	 * a character that had none and the Consumption mark the game mode takes off a character its double killed (issue
	 * #2693), both of which that trip writes.
	 *
	 * @param Loser the player state of the character that died.
	 * @param Writer the world's save writer, or null; read only for the identifier of a character with no seed.
	 * @param Arena the arena the character died in, 1 for the first.
	 * @param Arenas how many arenas the Cataclysm dungeon had.
	 * @param bToTheDouble whether the player's corrupted double killed the character. Issue #2693.
	 * @param Dungeon the dungeon's name for a death in one with no arenas, where `Arena` and `Arenas` are the floor and
	 *                the floors; empty for the Cataclysm dungeon.
	 * @return the run begun, or null when nothing was done.
	 */
	UCataclysmEmpireRun* BeginTheRunAfterALoss(ACataclysmPlayerState& Loser, UCataclysmSaveWriter* Writer, int32 Arena,
											   int32 Arenas, bool bToTheDouble = false,
											   const FString& Dungeon = FString());

	/**
	 * The run belonging to the game instance a world is part of, or null.
	 *
	 * WHAT IT IS FOR IS EVERY CALLER THAT IS NOT THE GAME INSTANCE. A screen and
	 * a console command both hold a world and neither should have to know how to
	 * walk from one to a game instance, nor what to do when the game instance is
	 * the engine's own rather than this one.
	 *
	 * @param bStartIfNone whether to start a run when there is none. False for a
	 *                     caller that is only looking, so that opening a screen
	 *                     does not silently begin a campaign.
	 */
	static UCataclysmEmpireRun* EmpireRunFor(const UObject* WorldContext,
											 bool bStartIfNone = false);

	/**
	 * WHICH TIER IS OPEN IN THE WORLD GIVEN, 1 to 4: `UCataclysmEmpireRun::OpenTier` of the run `EmpireRunFor` finds,
	 * without starting one, and `UCataclysmEmpireRun::OpenTierWithoutARun` (1) where there is none -- the front end, or
	 * a world nobody plays a run in. The owner's yes of 2026-12-30.
	 *
	 * THE ONE HELPER: the empire upgrade tree's circles, the gold of earlier runs and the city upgrade levels all ask
	 * it, here or of the run itself, so what the player owns opens together.
	 */
	static int32 OpenTierFor(const UObject* WorldContext);

	// ----------------------------------------------------------------------
	// The empire upgrade point bank -- issue #52, the first slice
	// ----------------------------------------------------------------------

	/**
	 * The account record the bank is held in: the one partition's record last asked for, or null before any was.
	 *
	 * THE BANK BELONGS TO THE ACCOUNT, NOT THE RUN. `docs/Cataclysm_GDD_v2.md`, Empire-Wide Upgrades: the points
	 * "persist through all runs -- including failed ones", and "An empire upgrade point earned by a character is earned
	 * into that character's lethality mode" -- one balance per lethality mode and population, which is what an account
	 * record is (`UCataclysmSavePartition`). HELD HERE because a game instance outlives every level, as the run does.
	 * The save writer writes it on `ECataclysmSaveTrigger::AccountChanged`.
	 */
	UPROPERTY(Transient)
	TObjectPtr<UCataclysmAccountSave> HeldAccount;

	/**
	 * The account slots `AccountFor` refused this session -- a record that would not read, or one naming another
	 * partition -- so each is read and logged once and then refused without either. The empire screen asks at every
	 * refresh of its status line. Issue #52, found reviewing the first slice, 2026-11-03.
	 */
	TSet<FString> RefusedAccountSlots;

	/**
	 * The slot a partition's account record is read from and written to: `UCataclysmSavePartition::AccountSlotName`,
	 * empty for a Solo Self-Found character.
	 *
	 * **WHILE AN AUTOMATION TEST RUNS IT ENDS IN `AutomationTestSlotSuffix`.** An account slot is named for its
	 * partition, not for a generated identifier as a character's and a run's are, so a test that clears a dungeon would
	 * otherwise read and rewrite the player's own bank in `game/Saved/SaveGames`. With the suffix the slot did not
	 * exist before the test, so `FCataclysmTestSaves` deletes it when the test ends. Issue #52, 2026-11-03.
	 */
	static FString AccountSlotFor(const FCataclysmCharacterPartition& Partition);

	/** What `AccountSlotFor` appends while an automation test runs. */
	static const TCHAR* AutomationTestSlotSuffix;

	/**
	 * The account record of a partition, held from then on: the held one when it is that partition's, otherwise read
	 * from its slot, and made fresh -- at the current version, holding nothing -- when the slot is empty.
	 *
	 * NULL FOR A SOLO SELF-FOUND CHARACTER, which has no account record: its points belong in its own character record
	 * (`UCataclysmCharacterSave::PrivateEmpireUpgradePoints`), which `BankEmpirePointsFor` banks into since issue #2741
	 * slice 1c. Issue #52.
	 *
	 * NULL WHEN THE SLOT HOLDS A RECORD THAT WOULD NOT READ, or one naming another partition, and that is logged: a
	 * fresh record banked into would be written over the file and empty the bank it held. Logged ONCE: the slot is
	 * remembered in `RefusedAccountSlots`, and every later ask this session is refused without reading it.
	 */
	UCataclysmAccountSave* AccountFor(const FCataclysmCharacterPartition& Partition);

	/**
	 * Adds points to a partition's bank, keeping the fraction. Answers the record banked into, or null when nothing
	 * was banked -- a Solo Self-Found character, or an account record that would not read (see `AccountFor`).
	 *
	 * IT DOES NOT WRITE THE RECORD. The caller raises `ECataclysmSaveTrigger::AccountChanged`, which the save writer
	 * answers by writing `HeldAccount` (`UCataclysmSaveWriter::NoteTrigger`).
	 *
	 * CALL `BankEmpirePointsFor` RATHER THAN THIS for the character playing: it decides between this and a Solo
	 * Self-Found character's own bank.
	 */
	UCataclysmAccountSave* BankEmpirePoints(const FCataclysmCharacterPartition& Partition, double Points);

	/**
	 * Adds points to the bank `EmpireTreeHeldBy` reads for the character playing, keeping the fraction: its lethality
	 * mode's, in the account record, or a Solo Self-Found character's own, on its player state. Issue #2741 slice 1c; the
	 * owner's reversal of C8 on 2026-11-18. `AddGoldFor` is the precedent for gold.
	 *
	 * IT DOES NOT WRITE ANY RECORD; the caller raises the trigger `OutHeld.bTheCharactersOwn` names.
	 *
	 * @param OutHeld  the tree and bank banked into, `Why` saying why when nothing was
	 * @return false, and nothing added, for points below nought or where `EmpireTreeHeldBy` has no bank; an award of
	 *         nought is banked, as `BankEmpirePoints` banks it
	 */
	static bool BankEmpirePointsFor(const UObject* WorldContext, double Points, FCataclysmHeldEmpireTree& OutHeld);

	/**
	 * Has the record that holds a tree written: `AccountChanged` for a lethality mode's, which the account record holds,
	 * and `OwnEmpireTreeChanged` for a Solo Self-Found character's own, which its character record holds. Issue #2741
	 * slice 1c. Every change to a tree or its bank -- a point bought, an option chosen, a respec, a defeat's award -- is
	 * saved through this, so none of them asks which record it is.
	 */
	static void NoteTheEmpireTreeChanged(const UObject* WorldContext, const FCataclysmHeldEmpireTree& Held);

	// ----------------------------------------------------------------------
	// Gold -- issue #2742, slice 1
	// ----------------------------------------------------------------------

	/**
	 * Adds gold to a partition's ACCOUNT balance. Answers the record banked into, or null when nothing was banked -- a
	 * Solo Self-Found partition, which has no account record, or an account record that would not read (see
	 * `AccountFor`) -- and an amount of zero or less is refused, since spending is not this. The design's Storage
	 * section: "Gold is held by the account, once per lethality mode".
	 *
	 * CALL `AddGoldFor` RATHER THAN THIS for the character playing: it decides between this and a Solo Self-Found
	 * character's own balance. IT DOES NOT WRITE THE RECORD, as `BankEmpirePoints` does not: `UCataclysmDropPickup::
	 * BankGold` raises the save triggers once for every pile it took.
	 */
	UCataclysmAccountSave* BankGold(const FCataclysmCharacterPartition& Partition, int64 Gold);

	/**
	 * THE ONE PLACE THAT SAYS WHICH BALANCE THE CHARACTER PLAYING HAS, and what it holds. Issue #2742.
	 *
	 * A SOLO SELF-FOUND CHARACTER'S OWN, on its player state and saved in its character record (version 8); EVERY
	 * OTHER CHARACTER'S LETHALITY MODE'S, in the account record (version 3). The design's Storage section, and the
	 * owner's ruling of 2026-11-18 that a Solo Self-Found character earns gold. The inventory screen, the empire map's
	 * status line, the PLAY LOOP line and slice 2's city screen all read it here.
	 *
	 * THE GOLD THAT CAN BE USED, SINCE 2026-12-30, AND NOT THE WHOLE BALANCE: the gold earned in the run being played,
	 * and of the gold of earlier runs what the run's open tier leaves -- 50,000 in total over the run at open tier 1,
	 * 150,000 at 2, 400,000 at 3, all of it at 4 (`UCataclysmEmpireRun::UsableGoldOf`). The owner: "if I play on a
	 * character with my gold and full empire tree... it's way too easy". EVERY PRICE CHECK AND EVERY EFFECT THAT COUNTS
	 * HELD GOLD READS THIS, so the rest can neither be spent nor counted: Venture Capital, Imperial Reserve, The Gilded
	 * Path, Wealth Interest, Treasury Guard. `GoldClosedBy` is the rest. A Solo Self-Found character's own balance
	 * alike. WITH NO RUN ON THE GAME INSTANCE there is no record to count against, and the whole balance can be used.
	 *
	 * @return false, with `OutGold` 0, when there is no balance to read: no world, no character playing, or -- for a
	 *         character that is not Solo Self-Found -- no game instance of this project's or an account record that
	 *         would not read. A Solo Self-Found character's needs no game instance.
	 */
	static bool GoldHeldBy(const UObject* WorldContext, int64& OutGold);

	/**
	 * THE GOLD OF EARLIER RUNS THAT THE RUN'S TIER HAS NOT OPENED: the whole balance less what `GoldHeldBy` answers.
	 * 0 in a run at open tier 4, in a run saved before 2026-12-30, and with no run. Only a screen's extra line reads
	 * it (`GoldClosedText`); nothing prices or counts it.
	 *
	 * @return false, with 0, where `GoldHeldBy` has no balance
	 */
	static bool GoldClosedBy(const UObject* WorldContext, int64& OutClosed);

	/** "1,179,083 more from earlier runs opens in higher tiers.", or empty when no gold is closed. */
	static FString GoldClosedText(const UObject* WorldContext);

	/** `Shown`, a screen's gold line, with `GoldClosedText` on one more line under it when some gold is closed. An
	 *  empty `Shown` stays empty. The city screen, the empire map, the forge and the merchant pass their line through
	 *  here; the inventory's header is one line high and shows the usable gold only. */
	static FString WithTheGoldClosedLine(const UObject* WorldContext, const FString& Shown);

	/**
	 * Adds gold to the balance `GoldHeldBy` reads, and says which record now holds the change. Issue #2742.
	 * EVERYTHING ADDED COUNTS AS THE GOLD OF THE RUN BEING PLAYED (`UCataclysmEmpireRun::NoteGoldEarned`), a price
	 * given back among it: what a purchase took of the earlier gold stays counted as used, so giving it back leaves
	 * exactly as much usable as before the purchase.
	 *
	 * @param bOutIntoTheCharacter  true when the gold went to a Solo Self-Found character's own balance, which the
	 *                              character record saves; false when it went to the account's
	 * @return false, and nothing added, for an amount of zero or less or where `GoldHeldBy` has no balance
	 */
	static bool AddGoldFor(const UObject* WorldContext, int64 Gold, bool& bOutIntoTheCharacter);

	/**
	 * Pays an EARNING into the balance `GoldHeldBy` reads: what the playing character's `gold_gain` lets it keep
	 * (`ACataclysmPlayerState::GoldAfterGain`), through `AddGoldFor`. The merchant's sale, a clear's pay and the day's
	 * income come here. A REFUND, which gives back gold already paid, goes to `AddGoldFor` and is never reduced: the
	 * merchant's undo, the forge's, a city upgrade's and a bribe's. Drawbacks slice 2, 2026-12-18: "You gain no gold".
	 *
	 * @param OutPaid  what reached the balance: `Gold`, less, or 0
	 * @return true when the earning was settled, INCLUDING when it paid nothing because the character gains no gold, so
	 *         a sale still goes through; false, and nothing paid, for an amount of zero or less, no character playing,
	 *         or a balance `AddGoldFor` refused
	 */
	static bool EarnGoldFor(const UObject* WorldContext, int64 Gold, bool& bOutIntoTheCharacter, int64& OutPaid);

	/**
	 * Takes gold from the balance `GoldHeldBy` reads, and says which record now holds the change. Issue #2742's second
	 * slice: a city upgrade's price. `AddGoldFor`'s other half.
	 *
	 * ALL OR NOTHING. A balance with less than `Gold` USABLE is left as it was and the answer is false, so no balance
	 * goes below nought and no purchase is half paid. THE RUN'S OWN GOLD PAYS FIRST, and what is left of the price counts
	 * against the gold of earlier runs (`UCataclysmEmpireRun::NoteGoldSpent`). IT DOES NOT WRITE THE RECORD:
	 * `UCataclysmCityUpgradePurchase::Buy` raises the save triggers.
	 *
	 * @param bOutFromTheCharacter  true when the gold came from a Solo Self-Found character's own balance, which the
	 *                              character record saves; false when it came from the account's
	 * @return false, and nothing taken, for an amount of zero or less, where `GoldHeldBy` has no balance, or where the
	 *         balance holds less than `Gold`
	 */
	static bool SpendGoldFor(const UObject* WorldContext, int64 Gold, bool& bOutFromTheCharacter);

	/**
	 * What the character playing owes, and the part of it Sovereign Loans takes each day. Issue #2741 slice 6e (D1):
	 * the owner's ruling of 2026-11-20, "no gold debt unless there's an option for it in the empire tree" -- Global
	 * Credit and Sovereign Loans are those options. Kept beside the balance `GoldHeldBy` reads: a Solo Self-Found
	 * character's on its player state and in its character record (version 11), every other character's in its
	 * lethality mode's account record (version 5). THE BALANCE ITSELF NEVER GOES BELOW NOUGHT.
	 *
	 * @return false, with both 0, where `GoldHeldBy` has no balance
	 */
	static bool GoldOwedBy(const UObject* WorldContext, int64& OutOwed, int64& OutEachDay);

	/**
	 * The tier 1 gold the character playing has spent on city upgrades across runs, which Reinvestment reads (issue
	 * #2741 slice 9, V2): a Solo Self-Found character's own, on its player state and in its character record, every
	 * other character's in its lethality mode's account record. Counted whether the node is held or not (V5).
	 *
	 * @return false, with 0, where `GoldHeldBy` has no balance
	 */
	static bool GoldSpentOnCityUpgradesBy(const UObject* WorldContext, double& OutSpentAtTierOne);

	/**
	 * Adds an accepted city upgrade purchase's price, in tier 1 gold and unrounded (V4, V20), to that count. IT DOES NOT
	 * WRITE THE RECORD: `UCataclysmCityUpgradePurchase::Buy` raises the saves, as it does for the gold.
	 *
	 * @return false where there is no count to add to
	 */
	static bool AddGoldSpentOnCityUpgradesFor(const UObject* WorldContext, double SpentAtTierOne);

	/**
	 * The tier 1 gold the character playing has spent at the forge across runs, which Treasury Synergy reads (#47 slice
	 * F6a, Q5, as Reinvestment's V2): a Solo Self-Found character's own, on its player state and in its character
	 * record, every other character's in its lethality mode's account record. Counted whether the node is held or not.
	 *
	 * @return false, with 0, where `GoldHeldBy` has no balance
	 */
	static bool GoldSpentAtTheForgeBy(const UObject* WorldContext, double& OutSpentAtTierOne);

	/**
	 * Adds a done craft's price, in tier 1 gold and unrounded (Q5, as V4 and V20), to that count. IT DOES NOT WRITE THE
	 * RECORD: the craft raises the saves, as it does for the gold (`AccountChanged` when the account paid, the character's
	 * own record otherwise).
	 *
	 * @return false where there is no count to add to
	 */
	static bool AddGoldSpentAtTheForgeFor(const UObject* WorldContext, double SpentAtTierOne);

	/**
	 * What the character playing has learned by dismantling, each affix row's known tier (crafting slice 3, issue
	 * #2919): a Solo Self-Found character's own, on its player state and in its character record, every other
	 * character's its lethality mode's account record's, as its gold is.
	 *
	 * @return false, with nothing learned, where `GoldHeldBy` has no balance
	 */
	static bool LearnedAffixTiersBy(const UObject* WorldContext, TMap<FName, int32>& OutLearned);

	/**
	 * Raises the known tier of the affix row `Affix` to `Tier`, held to 1 to 7; a known tier already as high stays. IT
	 * DOES NOT WRITE THE RECORD: `bOutIntoTheAccount` says whether the account record changed, so the caller raises
	 * `AccountChanged`; a Solo Self-Found character's is written with its character record.
	 *
	 * @return false where there is no record to learn into
	 */
	static bool LearnAffixTierFor(const UObject* WorldContext, FName Affix, int32 Tier, bool& bOutIntoTheAccount);

	/**
	 * The enchantments the character playing has learned by dismantling, each a benefit row (crafting slice 4, issue
	 * #2919): kept where `LearnedAffixTiersBy` keeps the affixes, a Solo Self-Found character's its own.
	 *
	 * @return false, with nothing learned, where `GoldHeld` has no balance
	 */
	static bool LearnedEnchantmentsBy(const UObject* WorldContext, TArray<FName>& OutLearned);

	/**
	 * Learns the enchantment whose benefit row is `Positive`; one already learned stays as it is. The record is kept
	 * sorted. IT DOES NOT WRITE THE RECORD, as `LearnAffixTierFor` does not: `bOutIntoTheAccount` says whether the account
	 * record changed, so the caller raises `AccountChanged`.
	 *
	 * @return false where there is no record to learn into
	 */
	static bool LearnEnchantmentFor(const UObject* WorldContext, FName Positive, bool& bOutIntoTheAccount);

	/**
	 * Takes a price the balance cannot cover on credit (D2): ALL THE GOLD THAT CAN BE USED, AND THE REST OWED. Only while nothing is
	 * owed, and only when the rest is no more than `Allowance`. With `bRepaidDaily` -- Sovereign Loans held at the
	 * purchase (D4) -- a tenth of the debt, rounded up, is saved as the part taken each day. A price the balance covers
	 * is `SpendGoldFor`'s. IT DOES NOT WRITE THE RECORD: `UCataclysmCityUpgradePurchase::Buy` raises the saves.
	 *
	 * @param OutOwed  the debt made, or 0
	 * @return false, and nothing taken or owed, otherwise
	 */
	static bool SpendGoldOnCreditFor(const UObject* WorldContext, int64 Price, int64 Allowance, bool bRepaidDaily,
									 bool& bOutFromTheCharacter, int64& OutOwed);

	/**
	 * Undoes `SpendGoldOnCreditFor`: gives `Taken` back to the balance and forgives `Owed` of the debt. A guard for a run
	 * that refuses an upgrade after its price was taken, as `AddGoldFor` gives back a price paid in full.
	 */
	static bool UndoCreditFor(const UObject* WorldContext, int64 Taken, int64 Owed);

	/**
	 * Adds gold picked up from the floor to the balance `GoldHeldBy` reads, PAYING A DEBT DOWN FIRST (D3): Global
	 * Credit's own words, "Debt repaid from next gold drops", and the coordinating session's "paid down first by every
	 * gold pickup". The debt, or `Gold` if less, is paid and the rest goes into the balance, together, so nothing is
	 * paid that is not picked up. The day's income and a clear's payout are not drops, and go through `EarnGoldFor`.
	 *
	 * A PILE IS AN EARNING (drawbacks slice 2, 2026-12-18): the character's `gold_gain` applies first, so one that gains
	 * no gold is paid nothing and repays nothing, and this returns true with `OutRepaid` 0: the pile is still taken.
	 *
	 * @param OutRepaid  how much of `Gold` paid the debt down
	 * @return false, and nothing paid or added, for an amount of zero or less or where `GoldHeldBy` has no balance
	 */
	static bool AddPickedUpGoldFor(const UObject* WorldContext, int64 Gold, bool& bOutIntoTheCharacter,
								   int64& OutRepaid);

	/**
	 * Takes the day's part of a debt from the balance (D4): the part saved at the purchase, or the debt or the balance if
	 * either is less, and nothing when no part was saved. No penalty for a balance that cannot pay it all. IT DOES NOT
	 * WRITE THE RECORD: the day's hook raises the saves.
	 *
	 * @return what was paid
	 */
	static int64 RepayTheDaysPartFor(const UObject* WorldContext, bool& bOutFromTheCharacter);

	/**
	 * The balance as every screen shows it: "1,234 gold", and while a debt is open "0 gold, 2,500 owed" (issue #2741
	 * slice 6e, D6). Empty when `GoldHeldBy` has no balance to read, so a screen shows nothing rather than a 0 that is
	 * not true.
	 */
	static FString GoldBalanceText(const UObject* WorldContext);

	/**
	 * The gold picked up since the walk being played began, for the PLAY LOOP line that reports it at the walk's end
	 * (`FCataclysmPlayLoopLog::GoldLine`). Issue #2742.
	 *
	 * HELD HERE BECAUSE A GAME INSTANCE OUTLIVES THE LEVEL, as `HeldAccount` does. Set to zero when a walk is entered
	 * (`ACataclysmDungeonGameMode`, beside the "entered" PLAY LOOP line). NOT SAVED: a walk resumed from a save counts
	 * from the load, which the line says nothing to contradict -- it reports what this session picked up.
	 */
	int64 GoldPickedUpThisWalk = 0;

	/**
	 * The player's loot filters and which is active, read from the preferences file the first time they are asked for.
	 * Issue #2846, slice LF2. The owner's ruling O4 of 2026-11-22: a file of its own on this machine, outside the save
	 * records (`UCataclysmLootFilterStore::FilePath`). A new player, with no file, has "Hide worse than worn"
	 * active, the owner's default, and no filters of their own.
	 */
	FCataclysmLootFilterPreferences& LootFilterPreferences();

	/** Writes the preferences to their file. The loot filter screen calls it after every change it makes. */
	void SaveLootFilterPreferences();

	/** The active loot filter of the world's game instance, or the default filter when there is none (a test world). */
	static FCataclysmLootFilter ActiveLootFilterIn(const UObject* WorldContext);

private:
	/** See `LootFilterPreferences`. */
	FCataclysmLootFilterPreferences LootFilters;
	bool bLootFiltersRead = false;

public:

	// ----------------------------------------------------------------------
	// The empire upgrade tree -- issue #2741, slice 1b
	// ----------------------------------------------------------------------

	/**
	 * THE ONE PLACE THAT SAYS WHICH EMPIRE UPGRADE TREE THE CHARACTER PLAYING HAS, and the bank it is bought with.
	 * Issue #2741 slice 1b; `GoldHeldBy` is the precedent for gold.
	 *
	 * EVERY CHARACTER BUT A SOLO SELF-FOUND ONE: ITS LETHALITY MODE'S, the partition's account record's
	 * `EmpireUpgradePoints` and `EmpireTree` (version 4). `docs/Cataclysm_GDD_v2.md`, Empire-Wide Upgrades: a point
	 * earned by a character is earned into its lethality mode and shared by every character in it, so what the points
	 * buy is shared the same way. The screen and every node's effect read the tree here (slices 2 to 5).
	 *
	 * A SOLO SELF-FOUND CHARACTER'S OWN, on its player state and saved in its character record (version 9), with
	 * `OutHeld.bTheCharactersOwn` true. The owner ruled on 2026-11-18 that such a character banks and spends its own
	 * ("Include them"), reversing the coordinating session's C8; the design's Solo Self-Found rule, it "shares a tree
	 * with no other character at all". Slice 1c; until then this answered false for one. It needs no game instance.
	 *
	 * @return false, with `OutHeld.Why` saying why and both pointers null, when there is no tree to read: no world, no
	 *         character playing, or -- for a character that is not Solo Self-Found -- no game instance of this
	 *         project's or an account record that would not read (see `AccountFor`)
	 */
	static bool EmpireTreeHeldBy(const UObject* WorldContext, FCataclysmHeldEmpireTree& OutHeld);

	/**
	 * Why the empire upgrade tree cannot be changed now -- a point bought, an option chosen, a respec -- or empty when it
	 * can. Issue #2741 slice 2, ruled by the coordinating session on 2026-11-18: refused WHILE A WALK IS UNDER WAY, one
	 * rule for all three, because slices 3 to 5 read the tree where each number is read and a point bought mid-walk would
	 * change the walk under way. The tree's screen still opens during a walk, to be read; this is the sentence it shows.
	 */
	static FString EmpireTreeChangeRefusal(const UObject* WorldContext);

	/**
	 * What the tree `EmpireTreeHeldBy` reads adds up to for the empire's cities, or no bonuses when nobody holds one.
	 * Issue #2741 slice 3a; `UCataclysmEmpireTree::CityBonusesFor` does the adding.
	 */
	static FCataclysmEmpireTreeBonuses EmpireTreeBonusesFor(const UObject* WorldContext);

	/**
	 * THE TREE AS ITS EFFECTS READ IT: the allocation `EmpireTreeHeldBy` names with every sleeping node taken out
	 * (`UCataclysmEmpireTree::WakingAllocation`), for the tier this world's run has open, `OpenTierFor`, which is 1
	 * without a run. `EmpireTreeBonusesFor` and `EmpireTreePlayerBonusesFor` read this and nothing else reads an
	 * effect, so a node whose circle is not open does nothing anywhere. Buying reads the whole allocation instead.
	 * The owner's yes of 2026-12-30.
	 *
	 * @return false when nobody holds a tree, with `OutWaking` unchanged
	 */
	static bool WakingEmpireTreeFor(const UObject* WorldContext, FCataclysmPassiveAllocation& OutWaking);

	/**
	 * What the tree `EmpireTreeHeldBy` reads adds up to for the player inside a dungeon, or no bonuses when nobody
	 * holds one. Issue #2741 slice 5a; `UCataclysmEmpireTree::PlayerBonusesFor` does the adding, and the dungeon game
	 * mode asks for it at every floor (`ACataclysmDungeonGameMode::EmpireTreeStatModifiersHere`), so nothing is handed
	 * over or kept and a respec has nothing to undo.
	 */
	static FCataclysmEmpireTreePlayerBonuses EmpireTreePlayerBonusesFor(const UObject* WorldContext);

	/**
	 * Hands the run this world plays the bonuses of the tree its character holds: `EmpireTreeBonusesFor`, through
	 * `UCataclysmEmpireRun::ChangeTreeBonuses`, so every standing city keeps its share of its maxima. Nothing when there
	 * is no run. Issue #2741 slice 3a; the share since issue #2859, the owner's ruling of 2026-11-23: "It should maintain
	 * the % they were at before buying the upgrades."
	 *
	 * CALLED AFTER EVERY CHANGE TO THE TREE IN PLAY, so a bought node acts at once and a respec takes it away at once
	 * (Q10): by `BuyEmpireTreePoint`, `ChooseEmpireTreeOption`, `ChooseEmpireTreeExtraOption` and `RespecEmpireTree` --
	 * before a respec's days pass, so they pass without the tree -- and after a city upgrade's price is counted for
	 * Reinvestment. NOT AFTER A LOAD, which `HandEmpireTreeBonusesToALoadedRun` is for. A NEW run is handed them before
	 * `Begin` instead, in `BeginACharactersEmpireRun`, so it is built full.
	 */
	static void RefreshEmpireTreeBonuses(const UObject* WorldContext);

	/**
	 * Hands a run just loaded the bonuses of the tree its character holds, through `UCataclysmEmpireRun::SetTreeBonuses`,
	 * WRITING NOTHING INTO ITS CITIES: they were saved holding what they held under the tree, and a run rebuilt from its
	 * record has had no tree until now, so keeping its cities' shares would scale them by the whole tree. Called by
	 * `FCataclysmSaveLoad::CharacterAndRun` once the loaded run is the game's. Nothing when there is no run. Issue #2859;
	 * until then a load called `RefreshEmpireTreeBonuses`, which wrote nothing either.
	 */
	static void HandEmpireTreeBonusesToALoadedRun(const UObject* WorldContext);

	/**
	 * Gives the run what the empire layer needs of the gold balance, which it cannot reach itself: the gold held in tier
	 * 1 gold, which Imperial Reserve reads (`UCataclysmEmpireRun::GoldHeldAtTierOne`, B7), and the day's hook through
	 * which Pax Imperialis and Wealth Interest pay into the balance (`OnDayPassed`, B8). Issue #2741 slice 6c. Called
	 * where a run is given its tree: as it begins, by `RefreshEmpireTreeBonuses`, and by
	 * `HandEmpireTreeBonusesToALoadedRun`, which a load calls. Nothing for no game instance of this project's.
	 */
	static void WireTheRunToTheBalance(const UObject* WorldContext, UCataclysmEmpireRun* Run);

	/**
	 * Puts one point into a node of the tree `EmpireTreeHeldBy` reads, paid from its bank, and has the record written.
	 * Issue #2741 slice 1b.
	 *
	 * THE RULES ARE `UCataclysmEmpireTree::Spend`'s, and a refusal is its sentence (or `EmpireTreeHeldBy`'s): nothing
	 * changes and nothing is written. A point bought has the record that holds the tree written
	 * (`NoteTheEmpireTreeChanged`): the account record, or a Solo Self-Found character's own since slice 1c. REFUSED
	 * DURING A WALK (`EmpireTreeChangeRefusal`). Says a PLAY LOOP line (`FCataclysmPlayLoopLog::TreePointLine`).
	 */
	static bool BuyEmpireTreePoint(const UObject* WorldContext, FName Node, FString& OutReason);

	/**
	 * Why `BuyEmpireTreePoint` would refuse this node now, or empty when it would buy it; nothing is bought or written.
	 *
	 * THE SAME STEPS AS `BuyEmpireTreePoint`, IN THE SAME ORDER, through the same functions: whose tree, the walk refusal,
	 * the tables, and `UCataclysmEmpireTree::RefusalForSpending`, which is the refusal `Spend` gives. A test buys after
	 * every empty answer and is refused after every sentence (`Cataclysm.EmpireTreeScreen.`). The empire tree screen asks it
	 * before putting "Buy <capstone> with <option>?" to the player, so a purchase the rules refuse shows its refusal at
	 * once rather than a question whose answer is no. The owner, 2026-12-02: "yes, show the chosen option and confirm".
	 */
	static FString RefusalForBuyingEmpireTreePoint(const UObject* WorldContext, FName Node);

	/**
	 * Chooses one of a centre capstone's three options in the tree `EmpireTreeHeldBy` reads, and has the record
	 * written. The rules and refusals are `UCataclysmEmpireTree::ChooseOption`'s, and refused during a walk
	 * (`EmpireTreeChangeRefusal`). Says a PLAY LOOP line (`FCataclysmPlayLoopLog::TreeOptionLine`). Issue #2741 slice 1b.
	 */
	static bool ChooseEmpireTreeOption(const UObject* WorldContext, FName Node, int32 Option, FString& OutReason);

	/**
	 * Takes Imperial Prowess's extra option -- one more option of an earlier centre milestone -- in the tree
	 * `EmpireTreeHeldBy` reads, and has the record written. The rules and refusals are
	 * `UCataclysmEmpireTree::ChooseExtraOption`'s, and refused during a walk (`EmpireTreeChangeRefusal`). Says a PLAY
	 * LOOP line, as a choice does. Issue #2741 slice 8.
	 */
	static bool ChooseEmpireTreeExtraOption(const UObject* WorldContext, FName Node, int32 Option, FString& OutReason);

	/**
	 * Returns every point spent in the tree `EmpireTreeHeldBy` reads to its bank and forgets every choice, at the
	 * price of days off the run being played. Issue #2741 slice 1b; the coordinating session's Q3 of 2026-11-18.
	 *
	 * THE DAYS ARE THE RUN'S DEATH COST, `UCataclysmEmpireTree::RespecDays` of the run's own lethality rung -- 5, 10 or
	 * 15 -- and they pass through `UCataclysmEmpireRun::AdvanceDays`, so a surge or a resolve that falls inside them
	 * happens on its own day, as for any other days passed.
	 *
	 * REFUSED, CHANGING NOTHING, WHILE A DUNGEON IS BEING WALKED (`EmpireTreeChangeRefusal`, the rule buying and
	 * choosing obey too since slice 2), when the tree holds nothing, and when there is no run to take the days from.
	 * Says a PLAY LOOP line (`FCataclysmPlayLoopLog::TreeRespecLine`).
	 *
	 * SAVED WHOLE: the record that holds the tree (`NoteTheEmpireTreeChanged`: `AccountChanged` for the account record,
	 * `OwnEmpireTreeChanged` for a Solo Self-Found character's own since slice 1c) and then `EmpireTreeRespecced` for the
	 * run record, in the same frame. With the account alone, a player who quit before the next run write would come back to a respec that cost
	 * no days; and `Clock`, which also writes the run record, is skipped when another write wrote it earlier in the
	 * frame. Ruled by the coordinating session on 2026-11-18.
	 *
	 * @param OutPointsReturned how many points went back to the bank
	 * @param OutDays           how many days the run passed
	 */
	static bool RespecEmpireTree(const UObject* WorldContext, int32& OutPointsReturned, int32& OutDays,
								 FString& OutReason);

	/**
	 * Keeps what days just spent in the capital did, for the screen whose press spent them: `CapitalDaysAccount`, the
	 * days' account (`FCataclysmPlayLoopLog::AwayAccount`) after "Meanwhile" when they did something it names
	 * (`FCataclysmPlayLoopLog::DaysDidSomething`), and empty when they did nothing or none passed. Called by every press
	 * that spends days in the capital, after the days: a craft at the forge (`UCataclysmForgeCraft::DoItemCraft`) and
	 * the respec (`RespecEmpireTree`). Nothing with no game instance of this project's. Issue #2857.
	 *
	 * @param NamesBefore `FCataclysmPlayLoopLog::NamesStanding`, read before the days ran
	 */
	static void KeepCapitalDays(const UObject* WorldContext, int32 FromDay, int32 ToDay,
								const TArray<FCataclysmDayReport>& Days, const TMap<int32, FString>& NamesBefore,
								const UCataclysmEmpireRun* Run);

	/** `CapitalDaysAccount` of a world's game instance, or empty with none of this project's. Issue #2857. */
	static FString CapitalDaysAccountIn(const UObject* WorldContext);

	/**
	 * The partition of the character being played in a world: the first player character's player state's. False,
	 * and nothing written, when there is no world, no player character or no player state.
	 */
	static bool PlayingPartition(const UObject* WorldContext, FCataclysmCharacterPartition& OutPartition);

	/** The world's game instance, when it is this project's; null otherwise. */
	static UCataclysmGameInstance* In(const UObject* WorldContext);
};
