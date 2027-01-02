// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Dungeon/CataclysmEnemyScore.h"
#include "Empire/CataclysmRoster.h"
#include "CataclysmGameMode.generated.h"

/**
 * Names the pawn, controller and player state the game runs with.
 *
 * GameModeBase rather than GameMode: the match state machine GameMode adds --
 * waiting to start, in progress, waiting post match -- describes a session with
 * rounds. This game has a run that ends when the capital falls or the boss dies,
 * and the empire layer owns that. There is no round to wait for.
 *
 * Set as the project default in Config/DefaultEngine.ini rather than per level,
 * so a level opened directly still gets the real player pawn.
 */
class ACataclysmEnemyCharacter;

UCLASS(Config = Game)
class CATACLYSM_API ACataclysmGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACataclysmGameMode();

	virtual void StartPlay() override;

	/** And, once the player has started, the character the select screen chose, if one is pending. Step 3a. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

	/** What `LoadThePendingCharacter` did. */
	enum class EPendingLoad : uint8
	{
		NothingPending,
		/** A character is pending, and the writer is not writing or no player's character stands yet. */
		Waiting,
		Loaded,
		LoadedWithANewRun,
		Refused,
		/** A new character from the new-character screen was made and written. Select-screen step 4a. */
		Created,
	};

	/**
	 * Load the character the select screen chose, when one is pending, the writer is writing, and the player's
	 * character stands. Called from `StartPlay`, after the fresh run begins, and from `HandleStartingNewPlayer`; the
	 * second of the two to find all three loads, so the order between them does not matter. Issue #753, select-screen
	 * step 3a, ruled 2026-10-31.
	 *
	 * THE FRESH START IS LEFT AS IT WAS: `BeginSavingThisRun` begins a run with new identifiers, because the load needs a
	 * writer that is writing, and this runs after it. The pending identifier is cleared BEFORE the load, so a refusal or a
	 * crash cannot load it again.
	 *
	 * THE FRESH RUN'S SLOTS ARE DELETED AFTER THE LOAD, whatever it did: something between the fresh start and the load
	 * may have written them (an item entering the inventory writes the character record), and no outcome keeps them, so
	 * leaving them would list a nameless character. ONLY THE TWO NAMES NOTED BEFORE THE LOAD, and never the loaded
	 * character's own slot: no name read after the load is deleted.
	 *
	 * A REFUSAL keeps its reason on the game instance and goes back to the select screen, which shows it. A new run begun
	 * instead keeps its reason, logged.
	 *
	 * PUBLIC SO A TEST CAN CALL IT, as `BeginSavingThisRun` is.
	 */
	EPendingLoad LoadThePendingCharacter();

	/**
	 * A NEW CHARACTER, from the front end's new-character screen, made on the fresh start, which is its own: level 1 with
	 * no experience and its pools full at level 1 (issue #2744), its name and partition (`SetIdentity`), its weapon type
	 * and damage type, its empire run begun at its lethality, and its records written at once
	 * (`ECataclysmSaveTrigger::CharacterCreated`). The creation is cleared before any of it. Called by
	 * `LoadThePendingCharacter` when one is pending. Issue #753, select-screen step 4a, ruled 2026-11-01.
	 */
	EPendingLoad MakeThePendingCharacter(class UCataclysmGameInstance& Instance, class UCataclysmSaveWriter& Writer,
										 class ACataclysmPlayerCharacter& Character);

	/** The level a refusal asked to go back to, for tests; travel itself does not run in an automation test. */
	FString FrontEndRequested() const { return FrontEndRequest; }

	/**
	 * Whether the last load `LoadThePendingCharacter` ran put the character where its record says it stood
	 * (`FCataclysmLoadReport::bPutWhereSaved`); false until a load has. Issue #2858: a dungeon level's `StartPlay` reads
	 * it after the parent's, where the arrival's load runs, and leaves such a character where it was put rather than
	 * standing it at the floor's entrance.
	 */
	bool PendingLoadPutTheCharacterWhereSaved() const { return bPendingLoadPutTheCharacterWhereSaved; }

	/**
	 * Take the playing character to another level: the capital's Walk to `L_Dungeon`, and the end of a walk back to
	 * `L_Capital`. Issue #2733 slice 3, ruled by the coordinating session on 2026-11-17.
	 *
	 * A TRIP IS A SAVE AND A CONTINUE. The save writer writes the character record and the run record before this
	 * returns, with no floor, and then writes nothing more here (`UCataclysmSaveWriter::HandOver`); the game instance
	 * carries the character's identifier (`PendingCharacterId`) and the dungeon to walk (`PendingWalkDungeonId`); and the
	 * level is opened, where `LoadThePendingCharacter` loads the character from those records as a Continue does.
	 * Whatever a quit and a Continue keep, a trip keeps.
	 *
	 * NOT OPENED IN AN AUTOMATION TEST, which cannot travel: the level asked for is kept instead (`TravelRequested`),
	 * as `FrontEndRequested` keeps a refusal's.
	 *
	 * @param Map            the level to open, `/Game/Maps/...`
	 * @param WalkDungeonId  the empire dungeon the arriving dungeon level enters, or INDEX_NONE
	 * @return false, with nothing written, carried or opened, when there is no game instance of this project's or no
	 *         save writer, or the writer could not write both records. The character stays: a trip that loaded an
	 *         older record would lose what the character did since.
	 */
	bool TravelTo(const TCHAR* Map, int32 WalkDungeonId = INDEX_NONE);

	/** The level `TravelTo` asked for, for tests; empty until it did. */
	FString TravelRequested() const { return TravelRequest; }

	/**
	 * Begin a practice fight: `Cataclysm`'s boss at difficulty `Tier`, in its own arena, on a run held only in memory.
	 * `Cataclysm.PracticeBoss` calls it. NOTHING OF THE FIGHT IS SAVED: the character's campaign is kept first, and given
	 * back when the fight ends (`UCataclysmKeptCampaign`).
	 *
	 * HERE, A LEVEL WITH NO FLOORS -- the capital, the sandbox -- it takes the character to the dungeon level, which
	 * begins the fight when it arrives (`ACataclysmDungeonGameMode::EnterThePendingWalkIfReady`).
	 *
	 * @return why it did not begin, in words to print, or empty when it did
	 */
	virtual FString BeginPracticeFight(ECataclysmType Cataclysm, int32 Tier);

	/** The select screen's level. Made in step 3b. */
	static constexpr const TCHAR* FrontEndMap = TEXT("/Game/Maps/L_FrontEnd");

	/**
	 * Whether `StartPlay` puts the sandbox's creatures in the world.
	 *
	 * TRUE, BECAUSE THE SANDBOX IS WHAT THIS GAME MODE IS FOR. It exists so a
	 * creature can be watched, and a sandbox with nothing in it was issue #170.
	 *
	 * A DUNGEON TURNS IT OFF. `ACataclysmDungeonGameMode` derives from this one
	 * for the difficulty tier and the save writing, and wants neither the ring
	 * of training dummies nor the creatures beyond it: both are placed at fixed
	 * offsets from the world origin, which on a generated floor is as likely to
	 * be inside solid rock as on the ground.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox")
	bool bSpawnsSandboxCreatures = true;

	/**
	 * Puts training dummies in a ring around the player start.
	 *
	 * Public so a test can call it against a world it built, and so it can be
	 * called again from the console while playing.
	 *
	 * @return how many were spawned
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Sandbox")
	int32 SpawnTrainingDummies();

	/** The dummies this game mode spawned, oldest first. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Sandbox")
	TArray<TObjectPtr<ACataclysmEnemyCharacter>> TrainingDummies;

	/**
	 * Puts Brutes in the sandbox, beyond where the ring of training dummies
	 * would be. Public for the same reasons SpawnTrainingDummies is.
	 *
	 * SEPARATE FROM SpawnTrainingDummies RATHER THAN A PARAMETER ON IT, so the
	 * dummy ring's settled behaviour is untouched by adding a second kind of
	 * enemy. Returns how many were placed.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Sandbox")
	int32 SpawnBrutes();

	/** Every Brute this game mode placed. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Sandbox")
	TArray<TObjectPtr<class ACataclysmBruteCharacter>> Brutes;

	/**
	 * Puts Abyssal Wardens in the sandbox, on the same arrangement as the
	 * Brutes and for the same reasons. Returns how many were placed.
	 *
	 * IT CANNOT CHASE, which changes what watching it is like. Its designed
	 * movement speed is 2.8 metres per second and it has no chase speed at all,
	 * against player classes at 3.5, 4.0 and 4.6, so a player who walks
	 * backwards is never caught. Its charge, which is what the design gives it
	 * to close with, cannot be executed by the current brain -- issue #491.
	 * Stand still to see it fight.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Sandbox")
	int32 SpawnAbyssalWardens();

	/**
	 * Puts Hellhounds in the sandbox. Returns how many were placed.
	 *
	 * IT IS THE OPPOSITE OF THE ABYSSAL WARDEN, AND THAT CHANGES WHAT WATCHING
	 * IT IS LIKE. It moves at 7.5 metres per second against player classes at
	 * 3.5, 4.0 and 4.6, so walking away from it does not work. It is the first
	 * creature in this project designed to catch the player rather than to be
	 * escaped, and the instinct the other two teach is the wrong one to bring.
	 *
	 * IT IS PLACED ON THE FAR SIDE OF THE PLAYER START FROM THE OTHER TWO. See
	 * `HellhoundBearingDegrees` for why that is required rather than tidy.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Sandbox")
	int32 SpawnHellhounds();

	/**
	 * Puts a pack of Imps in the sandbox. Returns how many were placed.
	 *
	 * A PACK RATHER THAN A CREATURE, WHICH NO OTHER SPAWNER HERE DOES. The other
	 * three place one each and spread several around a circle if asked for more.
	 * This one places ten in a cluster of their own, because ten is what
	 * `docs/Cataclysm_GDD_v2.md` calls a pack and because one Imp shows almost
	 * nothing: the design's own line is that a single Common enemy is not the
	 * threat, a pack is. One Imp takes 54 seconds to kill a geared character;
	 * ten take 5.4.
	 *
	 * THE RINGS ARE THE CROWD'S TO MAKE. The ring behaviour the design describes
	 * is what crowd avoidance produces, and since issue #761 every creature walks
	 * as a Detour crowd agent (`ACataclysmEnemyController`'s constructor). No
	 * test moves a pack, so whether ten of them surround rather than shove is
	 * for watching here.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Sandbox")
	int32 SpawnImps();

	/**
	 * Puts Corrupted Sentinels in the sandbox. Returns how many were placed.
	 *
	 * **IT CANNOT MOVE AT ALL**, which is the first thing anybody watching it
	 * will notice and is the whole creature rather than a defect. It shoots 14
	 * metres, which is further than anything else in the game reaches, and the
	 * design's line about it is "forces the player to stay mobile". Walk into
	 * its range and it fires every two seconds; walk out and it can do nothing.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Sandbox")
	int32 SpawnCorruptedSentinels();

	/**
	 * Puts Succubi in the sandbox. Returns how many were placed.
	 *
	 * **IT MAKES EVERY OTHER CREATURE NEAR IT STRONGER**, which is the only
	 * thing in the game that does. Its aura Dominion reaches 8 metres and is
	 * held on for as long as the creature is alive, so killing it first is the
	 * correct play and killing it ends the buff at once.
	 *
	 * IT IS PLACED ON THE FIRST DIAGONAL BEARING, because the four cardinal ones
	 * are taken by the five creatures before it. See `SuccubusBearingDegrees`.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Sandbox")
	int32 SpawnSuccubi();

	/**
	 * Puts Gatekeepers in the sandbox. Returns how many were placed.
	 *
	 * **IT IS THE BOSS, AND THE ONLY CREATURE IN THE GAME WITH PHASES.** It
	 * opens with a telegraphed sweep and a lobbed gout that leaves the ground
	 * burning; at 60% health it starts summoning Imps; at 30% it adds a 6.5
	 * metre ring worth four ordinary hits. A phase adds an ability and
	 * changes no number.
	 *
	 * IT IS PLACED FURTHER OUT THAN ANYTHING ELSE. See
	 * `GatekeeperDistanceCm`.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Sandbox")
	int32 SpawnGatekeepers();

	/**
	 * Tell the save writer which run and which character this session is
	 * playing, which is what makes the game start saving itself.
	 *
	 * NOTHING IS WRITTEN UNTIL THIS RUNS. A record is stored in a slot named
	 * after a generated identifier, and until one is supplied there is no slot.
	 * `docs/Save_System_Design.md` section 6, set by the project owner on
	 * 2026-08-20: the game saves itself, often, and there is no manual save.
	 *
	 * A FRESH RUN EVERY SESSION, AND NOTHING EVER READS IT BACK. There is no
	 * new-game or continue flow, so a run begun here is written to a slot named
	 * after an identifier generated a moment ago and forgotten when the session
	 * ends. **That is the honest state of the save system**: the writing half is
	 * built and the choosing half is not. Issue #753.
	 *
	 * PUBLIC SO A TEST CAN CALL IT, which is the same reason the three spawners
	 * above are public. `StartPlay` cannot be called from an automation test --
	 * it wants a player controller and a pawn -- so a call left inside it would
	 * be the one line turning this whole feature on with nothing covering it.
	 *
	 * @return whether the writer was found and told
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Save")
	bool BeginSavingThisRun();

	/**
	 * Which floor the save record says the party is standing on.
	 *
	 * `FCataclysmSavedFloor` holds a dungeon name and a floor counted from 1,
	 * and zero means nobody is in a dungeon. This answers "Sandbox" and 1,
	 * because the sandbox is a place a fight happens and a floor of zero would
	 * make the record say the fight is not happening.
	 *
	 * OVERRIDDEN BY A DUNGEON, which knows its own name and depth. Split out so
	 * that a derived game mode changes what is recorded without reimplementing
	 * `BeginSavingThisRun` and its two generated identifiers.
	 */
	virtual FName RunFloorName() const { return FName(SandboxFloorName); }

	/**
	 * The name the sandbox's floor is saved under, `RunFloorName`'s answer here. One spelling, because the select
	 * screen routes on it (`UCataclysmCharacterSelectWidget::MapToContinue`) and a load in the capital accepts a record
	 * saved on it (`FCataclysmSaveLoad::CharacterAndRun`). Issue #2733 slice 2.
	 */
	static constexpr const TCHAR* SandboxFloorName = TEXT("Sandbox");

	/** Which floor of it, counted from 1. See `RunFloorName`. */
	virtual int32 RunFloorNumber() const { return 1; }

	/**
	 * How many floors the whole dungeon has.
	 *
	 * NEEDED BY ENEMY SCORE AND BY NOTHING ELSE YET. That model's baseline is
	 * driven by `RunFloorNumber() / RunTotalFloors()`, so without a total there
	 * is no floor ratio and a creature has no score at all. Issue #926.
	 *
	 * ONE IN THE SANDBOX, which is the honest answer rather than a fudge: the
	 * sandbox is a single place, and a fight in it happens on the only floor
	 * there is. That makes the ratio 1, so a sandbox creature scores as though
	 * it stood on a dungeon's last floor.
	 */
	virtual int32 RunTotalFloors() const { return 1; }

	/** How many of those are one floor to the Enemy Score: two of a Horde's waves. */
	virtual int32 RunWavesAFloor() const { return 1; }

	/**
	 * Which kind of dungeon the fight is in, and what that dungeon does
	 * differently.
	 *
	 * BASIC AND NO SUB-TYPE IN THE SANDBOX. Both carry a weight of zero in the
	 * Enemy Score model, so this is genuinely "nothing added" rather than an
	 * approximation standing in for something unknown.
	 */
	virtual ECataclysmDungeonType RunDungeonType() const
	{
		return ECataclysmDungeonType::Basic;
	}

	/** See `RunDungeonType`. */
	virtual ECataclysmDungeonSubType RunDungeonSubType() const
	{
		return ECataclysmDungeonSubType::None;
	}

	/**
	 * What the dungeon's modifiers add to every creature's enemy score.
	 *
	 * ZERO IN THE SANDBOX, and zero is exactly "no modifiers" rather than an
	 * approximation: the Enemy Score model adds this as a flat term, so nothing
	 * carried means nothing added. `docs/Cataclysm_GDD_v2.md` section VIII: "the
	 * sum of the weights on a dungeon is the Modifier Score in the Enemy Score
	 * formula".
	 *
	 * THE SUM AND NOT THE MODIFIERS. What a dungeon carries is
	 * `FCataclysmDungeon::Modifiers`. What those modifiers DO on a floor lives
	 * in `Dungeon/CataclysmDungeonModifierEffects.h`, whose `BuiltStateOf`
	 * says which rows have a rule and which are still only a name and a
	 * description; this function is only their danger weight, summed. It said
	 * "what those modifiers DO is not built" until issue #1598, which stopped
	 * being true with the first rule of issue #41.
	 */
	virtual float RunModifierScore() const { return 0.0f; }

	/** How much stronger the empire tree makes the dungeon being walked, in shares of the tier's width: Architect of Greed.
	 *  Nought without a dungeon of the empire. 2027-01-01. */
	virtual float RunStrongerByTierShare() const { return 0.0f; }

	/**
	 * The ring the dungeon being walked was rolled on, which moves a creature's damage at difficulty tier 1: 0.05 on an
	 * Outpost, 0.10 on a Bulwark, 0.12 on a Sanctuary, 0.07 on the Pillar (`UCataclysmEnemyScore::DamageScale`). Issue
	 * #2749's ring slice, and issue #2865 for the figures.
	 *
	 * AN OUTPOST IN THE SANDBOX, which is what every floor read before the ring existed. The dungeon game mode answers
	 * with the bound empire dungeon's `FCataclysmDungeon::CityTier`.
	 */
	virtual ECataclysmCityTier RunCityTier() const { return ECataclysmCityTier::Outpost; }

	/**
	 * The rung a creature spawns at, given what its sandbox setting holds.
	 *
	 * NOT A UFUNCTION. Nothing in Blueprint calls it, and it takes a raw actor
	 * pointer, which is what all three spawners already have in hand.
	 *
	 * @param Setting  a rung from 0 to 5, or UCataclysmEnemyRarity::RollTheRarity
	 *                 to draw one from the spawn weights
	 * @param Spawned  the creature, which seeds its own draw so that two made in
	 *                 the same frame do not come out the same
	 * @param FromTheFloor a stream made from the floor's seed, for a creature
	 *                 the floor itself places, so the same seed builds the same
	 *                 floor (issue #2490). Null everywhere else -- a map with
	 *                 no floor plan, the editor's Play button, and a creature
	 *                 made during play -- which draws as before, from the
	 *                 creature's identity and the clock.
	 *
	 * @return Common when there is no world or no creature, which is what every
	 *         creature spawned as before anything drew a rarity at all
	 *
	 * A ROLLED RANK IS DRAWN AT `CommonEnemiesRaised`'s WEIGHTS: the floor's creatures, a wave's, an ambush's and a
	 * summons's all come here. A rank that was asked for is returned as it is and is not raised.
	 */
	int32 RarityStepFor(int32 Setting, const AActor* Spawned,
						const FRandomStream* FromTheFloor = nullptr) const;

	/** Every Abyssal Warden this game mode placed. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Sandbox")
	TArray<TObjectPtr<class ACataclysmAbyssalWardenCharacter>> AbyssalWardens;

	/** Every Hellhound this game mode placed. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Sandbox")
	TArray<TObjectPtr<class ACataclysmHellhoundCharacter>> Hellhounds;

	/** Every Imp this game mode placed. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Sandbox")
	TArray<TObjectPtr<class ACataclysmImpCharacter>> Imps;

	/** Every Corrupted Sentinel this game mode placed. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Sandbox")
	TArray<TObjectPtr<class ACataclysmCorruptedSentinelCharacter>>
		CorruptedSentinels;

	/** Every Succubus this game mode placed. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Sandbox")
	TArray<TObjectPtr<class ACataclysmSuccubusCharacter>> Succubi;

	/** Every Gatekeeper this game mode placed. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Sandbox")
	TArray<TObjectPtr<class ACataclysmGatekeeperCharacter>> Gatekeepers;

	// ----------------------------------------------------------------------
	// Difficulty
	// ----------------------------------------------------------------------

	/** The lowest and highest difficulty tier. `DIFFICULTY_TIERS` is 8 in
	 *  `sim/cataclysm_sim/affixes.py`, and `UCataclysmPowerScore::TierAnchors`
	 *  already carries one score anchor per tier plus an unused entry 0. */
	static constexpr int32 LowestDifficultyTier = 1;
	static constexpr int32 HighestDifficultyTier = 8;

	/**
	 * Which difficulty tier everything in this world stands at.
	 *
	 * WHAT IT DECIDES, AND IT IS ONLY ONE THING: what armour is worth.
	 * `UCataclysmDamageCalculation::ArmorReduction` is
	 * `armor / (armor + 800 x tier)` capped at 75%, so the same armour removes
	 * far more of a hit at tier 1 than at tier 8. Nothing else in the damage
	 * calculation reads the tier.
	 *
	 * EVERY HIT USED TO RESOLVE AT TIER 1 BECAUSE NOTHING HELD A TIER AT ALL.
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` passed a literal
	 * 1, honestly, because there was nowhere to read one from. The Abyssal
	 * Warden's designed armour of 5,954 removes 88.2% of a hit at tier 1 --
	 * capped to 75% -- against 48.19% at tier 8, so every armoured thing in the
	 * game was 2.07 times harder to hurt than its design says. Issue #514.
	 *
	 * IT IS THE TIER OF THE RUN BEING PLAYED, WHICH IS THE CHARACTER'S. Since
	 * issue #1472 a character carries its own tier (`ACataclysmPlayerState::
	 * GetDifficultyTier`), a run begins at it and keeps it, and `TakeTheRunsTier`
	 * sets this from the run the game instance holds at every level start, after
	 * the arrival's load and when a run begins. This world-wide figure, which once
	 * said it "does not block the encounter-level answer and should be replaced by
	 * it", is now that answer's copy for the level being played.
	 *
	 * ONE BEFORE ANY RUN, AND IN EVERY TEST WORLD THAT HOLDS NONE: the tier a new
	 * character begins at. The `Cataclysm.DifficultyTier` console variable still
	 * wins over it, as a developer's tool.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Difficulty",
			  meta = (ClampMin = "1", ClampMax = "8"))
	int32 DifficultyTier = LowestDifficultyTier;

	/**
	 * The difficulty tier a hit in this world resolves at.
	 *
	 * THE ONE PLACE THAT ANSWERS THE QUESTION, so a second caller cannot arrive
	 * at a different answer. It finds this world's game mode and hands it to
	 * `DifficultyTierFor` below, which decides.
	 *
	 * @param WorldContext anything that can find a world. Null answers with the
	 *                     lowest tier.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Difficulty",
			  meta = (WorldContext = "WorldContext"))
	static int32 DifficultyTierIn(const UObject* WorldContext);

	/**
	 * Sets `DifficultyTier` from the run the game instance holds; false, and nothing changed, when it holds none.
	 * Issue #1472, ruled 2026-11-01.
	 *
	 * A GAME MODE IS MADE FRESH WITH EVERY LEVEL, and the run outlives it on the game instance. So this runs at every
	 * place a level begins with a run held -- the end of `StartPlay`, after the arrival's load, and when a run begins
	 * (`UCataclysmGameInstance::BeginEmpireRun`) -- so that the tier every hit, minion and floor reads is the run's,
	 * which is the character's. The console variable still wins over it in `DifficultyTierFor`, as a developer's tool.
	 */
	bool TakeTheRunsTier();

	/**
	 * The same question with the game mode already in hand.
	 *
	 * SPLIT FROM `DifficultyTierIn` SO THE RULE CAN BE TESTED. A world built by
	 * an automation test has no authority game mode and cannot be given one:
	 * `UWorld::AuthorityGameMode` is private and `UWorld::SetGameMode` needs a
	 * game instance the test has not built. Keeping the decision here and the
	 * world lookup there leaves exactly one untested line -- finding the mode --
	 * instead of the whole rule.
	 *
	 * IT READS, IN ORDER: the `Cataclysm.DifficultyTier` console variable when
	 * that has been set above zero, then the game mode's own `DifficultyTier`,
	 * then `LowestDifficultyTier`. Every answer is clamped to the legal range,
	 * because a console variable is typed by hand while playing and a tier of 40
	 * would make armour worth almost nothing without saying so.
	 *
	 * FALLING BACK RATHER THAN FAILING on a null game mode, because a great deal
	 * runs without one and a hit still has to produce a number. Tier 1 is the
	 * answer those worlds already gave before anything read a tier at all.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Difficulty")
	static int32 DifficultyTierFor(const ACataclysmGameMode* Mode);

	/**
	 * Whether enemy drops in this world roll their affix tiers chaotically, which a floor
	 * carrying `Chaos_Chaotic_Loot` does. Issues #1820 and #41. Found the way
	 * `DifficultyTierIn` finds the mode, and false with no mode.
	 */
	static bool DropsAreChaoticIn(const UObject* WorldContext);

	/**
	 * This mode's answer. False here; the dungeon game mode answers from its floor. Split
	 * from `DropsAreChaoticIn` for `DifficultyTierFor`'s reason: a test world has no
	 * authority game mode, so a test asks the mode it spawned.
	 */
	virtual bool DropsAreChaotic() const { return false; }

	/**
	 * The share of the Common enemies this mode rolls that become a higher rank instead (the empire tree's Hunting
	 * Grounds, the owner, 2026-12-30). 0 here, so the sandbox rolls at the rarity table's own weights; the dungeon game
	 * mode answers from its floor's brief. `RarityStepFor` hands it to `UCataclysmEnemyRarity::RollRarityStep`.
	 */
	virtual float CommonEnemiesRaised() const { return 0.0f; }

	/**
	 * The difficulty tier whose rarity chances gear and gem drops in this world roll at:
	 * `UCataclysmDropRoll::RarityTierFor` of this world's tier and sub-type, so the next tier's on a Cow Level. Found
	 * the way `DifficultyTierIn` finds the mode; with no mode, the sub-type is none and this is `DifficultyTierFor`'s
	 * answer. The owner's ruling of 2026-12-04.
	 */
	static int32 GearRarityTierIn(const UObject* WorldContext);

	/** The same with the mode in hand, split for `DifficultyTierFor`'s reason: a test asks the mode it spawned. */
	static int32 GearRarityTierFor(const ACataclysmGameMode* Mode);

	/**
	 * How many times a kill in this world takes its rolled gear count: `UCataclysmDropRoll::GearRollsFor` of the
	 * sub-type, so twice on a Cow Level and once with no mode. The owner's choice of 2026-12-04.
	 */
	static int32 GearRollsIn(const UObject* WorldContext);

	/** The same with the mode in hand; see `GearRarityTierFor`. */
	static int32 GearRollsFor(const ACataclysmGameMode* Mode);

	/**
	 * The attack damage an Imp a creature calls during play is given, before its rung's scale: what `SetAttackDamage`
	 * is handed. Issue #3040: the Gatekeeper's Call the Damned spawned its Imps with none, so they hit for nothing.
	 *
	 * THE SANDBOX'S FIXED FIGURE HERE, `ImpAttackDamage`, the one the sandbox's own Imps are given, because the sandbox
	 * has no floors (ruled 2026-10-30). `ACataclysmDungeonGameMode` overrides it with what its floor builds an Imp of
	 * that rung with, as `ApplyDesignedStats` does. Virtual for `DropsAreChaotic`'s reason: a test world has no
	 * authority game mode, so the caller finds the mode itself and asks it. A TAKEN Gatekeeper's Imps are given the thrall
	 * rule's figure instead (`UCataclysmEnemyStrength::ThrallFiguresFor`); the Gatekeeper decides that, not the mode.
	 */
	virtual float CalledImpAttackDamage(const ACataclysmEnemyCharacter& /*Imp*/) const { return ImpAttackDamage; }

	/**
	 * The health an Imp a creature calls during play is given, before its rung's scale: what `SetHealth` is handed.
	 * Issue #3040; the owner, 2026-12-02: "Scale their health too." The same shape as `CalledImpAttackDamage`: the
	 * sandbox's fixed `ImpHealth` here, the one the sandbox's own Imps are given, and on a dungeon floor what the floor
	 * builds an Imp of that rung with. A TAKEN Gatekeeper's Imps are given the thrall rule's figure instead.
	 */
	virtual float CalledImpHealth(const ACataclysmEnemyCharacter& /*Imp*/) const { return ImpHealth; }

	// ----------------------------------------------------------------------
	// WHICH ENCOUNTER THE SANDBOX IS. Issue #525.
	//
	// Every health and armour figure below for a designed creature is read out
	// of `sim/cataclysm_sim/enemy_stats.py` at ONE stated encounter:
	//
	//     stats_on_floor(rarity="Common", tier=1, dungeon_type="Cataclysm",
	//                    total_floors=50, floor=50)
	//
	// TIER 1 BECAUSE THE SANDBOX IS WHERE A NEW CHARACTER STANDS, which is what
	// `DifficultyTier` above already says and defaults to.
	//
	// COMMON BECAUSE THAT IS WHAT THE SANDBOX SPAWNS BY DEFAULT.
	// `ACataclysmEnemyCharacter::RarityStep` starts at 0, which is Common, and
	// the three rarity settings at the bottom of this class default to 0 too.
	//
	// RAISING ONE OF THOSE DOES NOT MOVE THESE FIGURES, and that is worth being
	// plain about: a Brute set to Boss keeps a Common's health, armour and
	// attack damage and only its DROPS and its stun immunity change. The
	// creature is then a mixture that the design does not describe. That is
	// acceptable for sandbox scaffolding whose purpose is to make loot visible,
	// and it is not acceptable for judging a fight. Issue #39 is what makes a
	// creature's whole stat block follow its rarity.
	//
	// THE LAST FLOOR OF A 50-FLOOR CATACLYSM DUNGEON because that is the hardest
	// encounter tier 1 contains, and because it is the configuration every other
	// figure in this project is quoted against. The first floor of a Basic
	// dungeon gives a Brute 8 health, which is a creature nobody could watch do
	// anything.
	//
	// WHY THE FIGURES ARE COPIED RATHER THAN READ. `game/Data/EnemyArchetypes.csv`
	// publishes the archetype table and nothing in the engine loads it; a Power
	// Score, which is what turns a share into a number, has no port at all. Issue
	// #355 builds that transport and issue #39 wires the creatures onto it, and
	// when they do these constants go away.
	//
	// WHAT IS DELIBERATELY NOT TAKEN FROM THE MODEL: the attack damage figures
	// below. The project owner ruled on 2026-08-14 that how hard an enemy hits
	// cannot be judged yet, because there is no gear, no character level and no
	// attribute allocation to judge it against. Issue #570 records it.
	// ----------------------------------------------------------------------

	/**
	 * How many enemies to put in the level at the start of play.
	 *
	 * WHY THE GAME MODE SPAWNS THEM RATHER THAN THE LEVEL HOLDING THEM. Issue
	 * #170: game/Content/Maps/L_Sandbox.umap contained a floor, a light, a sky,
	 * a player start and navigation, and no enemy at all, so every skill built
	 * so far had nothing to act on. Placing actors by hand would put them inside
	 * a binary .umap, which cannot be reviewed in a diff and which issue #140
	 * already records as a source of churn every time the editor opens.
	 *
	 * SANDBOX SCAFFOLDING, NOT THE REAL SPAWNER. Dungeon population is issue
	 * #40 and the seven designed Demonic enemies are issue #39.
	 *
	 * ZERO SINCE 2026-08-07, ON THE PROJECT OWNER'S INSTRUCTION. Five cylinders
	 * chasing the same player collide with and crowd around the Brute, which
	 * makes it hard to watch what the Brute itself is doing. They were the only
	 * thing in the sandbox to hit before there was a designed enemy; now there
	 * is one, and they are in the way. Set this back to 5 to restore them.
	 *
	 * PUBLIC, unlike the other sandbox settings, so a test can ask for dummies
	 * regardless of what the default happens to be. The two tests in
	 * CataclysmSandboxTests.cpp check that the spawner works, not that anybody
	 * currently wants five of them, and they would otherwise fail the moment
	 * this default changed -- which is exactly what happened when it went to 0.
	 */
public:
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	int32 TrainingDummyCount = 0;

protected:

	/** How far from the player start the ring sits, in centimetres. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float TrainingDummyRingRadius = 600.0f;

	/**
	 * How much health each one has.
	 *
	 * HIGH ON PURPOSE. A Heavy Attack with an unupgraded Greataxe deals about
	 * 102, so at an enemy's default 100 health a dummy dies to one press and
	 * there is nothing to watch. At this figure it survives long enough to see a
	 * burn tick, a ground zone, and an Ultimate. Real enemy health comes from
	 * rarity and difficulty, which is issue #39.
	 *
	 * DELIBERATELY NOT MOVED ONTO THE MODEL'S FIGURE WITH THE BRUTE AND THE
	 * WARDEN. Issue #525 lowered those to what the design model states, and left
	 * this alone, because a training dummy is a practice target rather than a
	 * creature: its whole job is to outlast an effect so the effect can be
	 * watched, and the model's Common baseline of 250 dies to two and a half uses
	 * of Molten Cleave. It also spawns none by default, so nothing in a play
	 * session is affected either way.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float TrainingDummyHealth = 5000.0f;

	/**
	 * What one of a dummy's own attacks is worth.
	 *
	 * THEY FIGHT BACK NOW, WHICH THEY DID NOT BEFORE. Until issue #163 no pawn
	 * except the player had a controller, so a dummy stood where it was spawned
	 * and never acted. It now walks to the player and hits them, which is the
	 * only way to see in a play session that the behaviour works at all.
	 *
	 * A JUDGEMENT, AND DELIBERATELY SMALL. Five of them at 20 damage every 1.5
	 * seconds come to about 67 damage a second against a character starting at
	 * 100 health, so standing in the middle of the ring doing nothing is fatal in
	 * a couple of seconds while walking out of it is not. Set this to zero for a
	 * ring that only absorbs damage, which is what it used to be.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float TrainingDummyAttackDamage = 20.0f;

	/** How many Brutes to place. Zero for none. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	int32 BruteCount = 1;

	/**
	 * How far from the player start, in centimetres.
	 *
	 * Beyond the dummy ring at 600, so the Brute is not standing among them and
	 * has ground to walk across. Inside the sandbox's 4000 x 4000 cm navigation
	 * bounds, because outside them it cannot path at all.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float BruteDistanceCm = 1200.0f;

	/**
	 * How much health each one has.
	 *
	 * THE DESIGN MODEL'S OWN FIGURE, NOT SCAFFOLDING, SINCE ISSUE #525. It is
	 * `stats_on_floor("Common", tier=1, "Cataclysm", kind="Brute")` in
	 * `sim/cataclysm_sim/enemy_stats.py`, rounded to a whole number:
	 * `SandboxEncounter` above says which encounter that is and why.
	 * `tools/tests/test_brute_matches_the_model.py` holds it against the model.
	 *
	 * IT WAS 11,000 AND THAT MADE THE CREATURE UNFIGHTABLE. That figure was the
	 * training dummy's 5,000 times the Brute's health_share of 2.20 -- a ratio
	 * the model does state, applied to a base the model does not. An ungeared
	 * character with a bare Greataxe deals about 102 a use with Molten Cleave and
	 * about 96 of that reached the creature, so killing one took 116 uses of a
	 * 1.5 second cooldown: nearly three minutes of uninterrupted attacking. At
	 * this figure it takes about 7 uses and about 10 seconds.
	 *
	 * WHY THE MODEL'S FIGURE RATHER THAN A NUMBER PICKED TO FEEL RIGHT. The two
	 * sides of the exchange were never both honest: the player's damage is what a
	 * bare weapon really supplies, and the enemy's health was invented. Reading
	 * the model at the tier the sandbox already stands at makes both sides the
	 * project's own numbers, and it lands inside the eight-to-ten uses issue #525
	 * asked for without that target being aimed at.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float BruteHealth = 549.0f;

	/**
	 * How much armour each one has.
	 *
	 * NOTHING SET THIS BEFORE, AND THE BRUTE IS THE CREATURE THE DESIGN CALLS
	 * HEAVILY ARMOURED. `ACataclysmEnemyCharacter::StartingArmour` defaults to
	 * zero and nothing outside a test ever called `SetArmour`, so every enemy in
	 * the sandbox had none. Armour was the one defensive layer that reached the
	 * attribute set and was never given a value.
	 *
	 * IT ALSO MADE THE DIFFICULTY TIER DO NOTHING. `ArmorReduction` is
	 * `armor / (armor + 800 x tier)`, and with armour at zero that is zero at
	 * every tier, so the whole of issue #514's work was invisible in play.
	 *
	 * The figure is from the same stat block as `BruteHealth`. At tier 1 it
	 * removes 15.76% of a hit.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float BruteArmour = 150.0f;

	/**
	 * What one of its attacks is worth. The dummy's 20 times the Brute's
	 * damage_share of 1.75, on the same scaffolding reasoning as BruteHealth.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float BruteAttackDamage = 35.0f;

	/** How many Abyssal Wardens to place. Zero for none. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	int32 AbyssalWardenCount = 1;

	/**
	 * How far from the player start each one is put.
	 *
	 * FURTHER OUT THAN THE BRUTES AT 1200 BY MORE THAN ITS OWN RING, because
	 * this creature's Molten Roar marks a ring 6.5 metres in radius and the two
	 * should not be standing inside each other's telegraphs before the player
	 * has done anything.
	 *
	 * IT WAS 1800 UNTIL 2026-08-09, and the ring growing from 5.6 to 6.5 metres
	 * closed the gap: 1800 less the Brutes' 1200 is 600 cm, which the 650 cm
	 * ring now reaches across. `test_it_is_spawned_further_out_than_the_brutes`
	 * in `tools/tests/test_warden_matches_the_model.py` failed on exactly that
	 * and is what caught it. Issues #487 and #496.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float AbyssalWardenDistanceCm = 1900.0f;

	/**
	 * How much health each one has.
	 *
	 * THE DESIGN MODEL'S OWN FIGURE, on exactly the reasoning BruteHealth
	 * records. It is `stats_on_floor("Common", tier=1, "Cataclysm",
	 * kind="Abyssal Warden")`, rounded to a whole number. It was 17,500, which
	 * took 240 uses of Molten Cleave; it now takes about 15 and about 22 seconds.
	 *
	 * COMMON RARITY, THOUGH THE DESIGN MEETS THIS CREATURE AT HERALD. The same
	 * stat block at Herald is 6,161 health, which is 148 uses and nearly four
	 * minutes for an ungeared character. The sandbox exists to watch what a
	 * creature DOES, and its rarity ladder is what issues #39 and #355 build; a
	 * fight nobody can finish shows less of the creature, not more.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float AbyssalWardenHealth = 873.0f;

	/**
	 * How much armour each one has. See `BruteArmour` for why nothing set this
	 * before. At tier 1 it removes 17.92% of a hit.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float AbyssalWardenArmour = 175.0f;

	/**
	 * What one of its ordinary swings is worth. The dummy's 20 times its
	 * damage_share of 1.90, on the same scaffolding reasoning.
	 *
	 * MOLTEN ROAR IS WORTH FOUR OF THESE, because the Ultimate slot is 400%.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float AbyssalWardenAttackDamage = 38.0f;

	/** How many Hellhounds to place. Zero for none. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	int32 HellhoundCount = 1;

	/**
	 * How far from the player start each one is put, in centimetres.
	 *
	 * THE SAME DISTANCE THE ABYSSAL WARDEN STANDS AT, on the opposite bearing.
	 * See `HellhoundBearingDegrees` for why the bearing exists at all.
	 *
	 * BEYOND ITS OWN NOTICE RADIUS ON PURPOSE. The creature notices at 1000 cm,
	 * so at this distance it does not set off at a player who has just appeared;
	 * the player walks towards it and it starts when they are 10 metres away.
	 * That distance is also exactly the far end of Hellrush's range, and
	 * `ACataclysmEnemyController::ChooseAbility` allows a distance equal to the
	 * maximum, so the charge is legal from the first moment the creature has
	 * seen anything at all.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float HellhoundDistanceCm = 1900.0f;

	/**
	 * Which direction from the player start it is placed in, in degrees.
	 *
	 * THE ONLY CREATURE WITH ONE, AND IT IS REQUIRED RATHER THAN TIDY. All three
	 * spawners put a single creature at angle zero, which is +X, so the Brute at
	 * 1200 cm and the Abyssal Warden at 1900 cm already stand on that one line.
	 * The sandbox floor is 4000 cm across -- `FLOOR_EXTENT` in
	 * `tools/generate_input_assets.py` is both the floor's size and the
	 * navigation bounds volume's size -- so it reaches 2000 cm from the player
	 * start and the Warden is already 100 cm from its edge. There is no room
	 * further out along +X, and a creature placed between the other two would
	 * stand inside the Warden's 650 cm ring.
	 *
	 * AND THIS CREATURE NEEDS TEN METRES OF CLEAR GROUND IN FRONT OF IT, which
	 * is the length of its charge. 180 degrees is the point of the same circle
	 * furthest from both, and the whole lane between it and the player start is
	 * ground neither of the others is standing on.
	 *
	 * ITS FIRE WOULD OTHERWISE BURN THEM. The lane it leaves burns whatever
	 * stands in it, its own side included, which is correct and is the one thing
	 * that makes this creature different. A Hellhound charging down the line the
	 * other two are on would set both of them alight every five seconds, and
	 * watching any of the three would be much harder for it.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox")
	float HellhoundBearingDegrees = 180.0f;

	/**
	 * How much health each one has.
	 *
	 * THE DESIGN MODEL'S OWN FIGURE, on exactly the reasoning `BruteHealth`
	 * records. It is `stats_on_floor("Common", tier=1, "Cataclysm",
	 * kind="Hellhound")` in `sim/cataclysm_sim/enemy_stats.py`, rounded to a
	 * whole number, and `tools/tests/test_hellhound_matches_the_model.py` holds
	 * it against that file.
	 *
	 * THE LOWEST OF THE THREE, AND THAT IS THE DESIGN RATHER THAN AN OVERSIGHT.
	 * Its health share is 0.75 against the Brute's 2.20 and the Abyssal Warden's
	 * 3.50: it is a fast skirmisher that survives by not being hit, and an
	 * `evasion` of 20 with an `armor_share` of 0.30 is how the model says so. It
	 * dies to a few uses of Molten Cleave, which is what a creature that reaches
	 * the player in under two seconds has to do.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float HellhoundHealth = 187.0f;

	/**
	 * How much armour each one has. See `BruteArmour` for why nothing set this
	 * on any creature before issue #525. From the same stat block as
	 * `HellhoundHealth`. At tier 1 it removes 1.84% of a hit, which is almost
	 * nothing and is what an `armor_share` of 0.30 means.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float HellhoundArmour = 15.0f;

	/**
	 * What one of its bites is worth. The training dummy's 20 times the designed
	 * damage share of 0.95, on the same scaffolding reasoning as
	 * `BruteAttackDamage`.
	 *
	 * ONE PASS OF HELLRUSH IS WORTH ONE OF THESE, because the Movement slot is
	 * 100%, and standing in the whole four seconds of the lane it leaves is
	 * worth one more.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float HellhoundAttackDamage = 19.0f;

	/**
	 * The Wraith's figures when `DT_EnemyArchetypes` has no row for it (Death's Wraith, 2026-11-26). The same
	 * derivation as the Hellhound's: health and armour are `stats_on_floor("Common", 1, "Cataclysm", kind="Wraith")`
	 * in `sim/cataclysm_sim/enemy_stats.py`, 174.65 rounded and 0.0, and the attack is the training dummy's 20 times
	 * its damage share of 0.9375. `tools/tests/test_wraith_matches_the_model.py` holds all three. No Wraith is placed in
	 * the sandbox; these are read by the dungeon only.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float WraithHealth = 175.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float WraithArmour = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float WraithAttackDamage = 18.75f;

	/**
	 * The Shieldbearer's figures when `DT_EnemyArchetypes` has no row for it (War's, slice 1a, 2026-12-10). The Wraith's
	 * derivation: health and armour are `stats_on_floor("Common", 1, "Cataclysm", kind="Shieldbearer")`, 499.0 and 149.7
	 * rounded, and the attack is the training dummy's 20 times its damage share of 1.2.
	 * `tools/tests/test_war_creatures_match_the_model.py` holds all three. Read by the dungeon only.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float ShieldbearerHealth = 499.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float ShieldbearerArmour = 150.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float ShieldbearerAttackDamage = 24.0f;

	/**
	 * The Archer's figures when `DT_EnemyArchetypes` has no row for it (War's, slice 1a, 2026-12-10). The Wraith's
	 * derivation: health and armour are `stats_on_floor("Common", 1, "Cataclysm", kind="Archer")`, 149.7 and 9.98
	 * rounded, and the attack is the training dummy's 20 times its damage share of 0.6.
	 * `tools/tests/test_war_creatures_match_the_model.py` holds all three. Read by the dungeon only.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float ArcherHealth = 150.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float ArcherArmour = 10.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float ArcherAttackDamage = 12.0f;

	/**
	 * The Legionary's figures when `DT_EnemyArchetypes` has no row for it (War's, slice 1a, 2026-12-10). The Wraith's
	 * derivation: health and armour are `stats_on_floor("Common", 1, "Cataclysm", kind="Legionary")`, 224.55 and 39.92
	 * rounded, and the attack is the training dummy's 20 times its damage share of 0.95.
	 * `tools/tests/test_war_creatures_match_the_model.py` holds all three. Read by the dungeon only.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float LegionaryHealth = 225.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float LegionaryArmour = 40.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float LegionaryAttackDamage = 19.0f;

	/**
	 * The Gunner's figures when `DT_EnemyArchetypes` has no row for it (War's, slice 1b, 2026-12-10). The Wraith's
	 * derivation: health and armour are `stats_on_floor("Common", 1, "Cataclysm", kind="Gunner")`, 249.5 and 49.9
	 * rounded, and the attack is the training dummy's 20 times its damage share of 0.9.
	 * `tools/tests/test_war_creatures_match_the_model.py` holds all three. Read by the dungeon only.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float GunnerHealth = 250.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float GunnerArmour = 50.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float GunnerAttackDamage = 18.0f;

	/**
	 * The Diver's figures when `DT_EnemyArchetypes` has no row for it (War's, slice 1b, 2026-12-10). The Wraith's
	 * derivation: health and armour are `stats_on_floor("Common", 1, "Cataclysm", kind="Diver")`, 199.6 and 14.97
	 * rounded, and the attack is the training dummy's 20 times its damage share of 1.0.
	 * `tools/tests/test_war_creatures_match_the_model.py` holds all three. Read by the dungeon only.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float DiverHealth = 200.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float DiverArmour = 15.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float DiverAttackDamage = 20.0f;

	/**
	 * The Centurion's figures when `DT_EnemyArchetypes` has no row for it (War's, slice 1b, 2026-12-10). The Wraith's
	 * derivation: health and armour are `stats_on_floor("Common", 1, "Cataclysm", kind="Centurion")`, 623.75 and 99.8
	 * rounded, and the attack is the training dummy's 20 times its damage share of 1.6.
	 * `tools/tests/test_war_creatures_match_the_model.py` holds all three. Read by the dungeon only.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float CenturionHealth = 624.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float CenturionArmour = 100.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float CenturionAttackDamage = 32.0f;

	/**
	 * The Rift Duelist's figures when `DT_EnemyArchetypes` has no row for it (the Void's first creature, step 5a of the
	 * Void plan, 2026-12-21). The Wraith's derivation: health and armour are
	 * `stats_on_floor("Common", 1, "Cataclysm", kind="Rift Duelist")`, 199.6 and 14.97 rounded, and the attack is the
	 * training dummy's 20 times its damage share of 1.0. `tools/tests/test_the_rift_duelist_matches_the_model.py` holds
	 * all three. Read by the dungeon only.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float RiftDuelistHealth = 200.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float RiftDuelistArmour = 15.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float RiftDuelistAttackDamage = 20.0f;

	/**
	 * The Voidling's figures when `DT_EnemyArchetypes` has no row for it (the Void's second creature, step 5b of the Void
	 * plan, 2026-12-21). The Imp's, because the ruling of 2026-09-25 made a voidling as strong as an Imp: health is
	 * `stats_on_floor("Common", 1, "Cataclysm", kind="Voidling")`, 87.3 rounded, and the attack is the training dummy's 20
	 * times its damage share of 0.45. No armour, as the Imp. `tools/tests/test_the_voidling_matches_the_model.py` holds
	 * both. Read by the dungeon only.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float VoidlingHealth = 87.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float VoidlingAttackDamage = 9.0f;

	/**
	 * The Angler's figures when `DT_EnemyArchetypes` has no row for it, 2026-12-23. The Rift Duelist's derivation;
	 * `tools/tests/test_the_angler_matches_the_model.py` holds all three. Read by the dungeon only.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float AnglerHealth = 250.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float AnglerArmour = 10.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float AnglerAttackDamage = 12.0f;

	/**
	 * The Gorge's and the Splinterer's figures when `DT_EnemyArchetypes` has no row for them, 2026-12-24: the model's at tier 1
	 * (`tools/tests/test_the_six_new_creatures_match_the_model.py`). The Splinterer has no armour. Read by the dungeon only.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float GorgeHealth = 748.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float GorgeArmour = 175.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float GorgeAttackDamage = 36.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float SplintererHealth = 250.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float SplintererAttackDamage = 12.0f;

	/** The Unburied's, as above; no armour. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float UnburiedHealth = 87.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float UnburiedAttackDamage = 8.0f;

	/** The Pallbearer's. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float PallbearerHealth = 549.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float PallbearerArmour = 125.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float PallbearerAttackDamage = 34.0f;

	/** The Nailer's. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float NailerHealth = 274.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float NailerArmour = 50.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float NailerAttackDamage = 11.0f;

	/** The Walking Grave's. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float WalkingGraveHealth = 873.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float WalkingGraveArmour = 150.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float WalkingGraveAttackDamage = 36.0f;

	/**
	 * How many Imps to place. Zero for none.
	 *
	 * **TEN, WHICH IS THE ONLY FIGURE HERE THE DESIGN STATES OUTRIGHT.**
	 * `docs/Cataclysm_GDD_v2.md` has a subsection headed "A pack is ten", and it
	 * gives the reason: ten is the pack that kills a geared character in 5.4
	 * seconds, and it is three more than one full ring of seven, which is what
	 * makes the second ring -- and therefore this creature's 1.32 metre reach --
	 * matter in an ordinary encounter rather than only in a swarm event.
	 *
	 * ONE IMP SHOWS ALMOST NOTHING. It takes 54 seconds to kill a geared
	 * character on its own. Spawning one the way the other three creatures are
	 * spawned would put a creature in the level that cannot demonstrate the only
	 * thing it is for.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	int32 ImpCount = 10;

	/**
	 * How far the middle of the pack is from the player start, in centimetres.
	 *
	 * BEYOND THE PACK'S OWN NOTICE RADIUS EVEN AT ITS NEAR EDGE. The creature
	 * notices at 1000 cm and the nearest of the ten stands 1300 cm out, so the
	 * pack does not set off at a player who has just appeared. Walk towards it
	 * and it comes, at 6.5 metres per second, and walking back is not an escape.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float ImpDistanceCm = 1500.0f;

	/**
	 * Which direction from the player start the pack is placed in, in degrees.
	 *
	 * THE SECOND SPAWNER WITH A BEARING, AND THE THIRD DIRECTION USED. The Brute
	 * and the Abyssal Warden stand in front of the player start at 0 degrees, the
	 * Hellhound behind it at 180, and this pack to one side. The sandbox floor is
	 * 4000 cm across so it reaches 2000 cm in every direction, and four creatures
	 * on one line would not fit; putting each on its own bearing is what lets
	 * each be walked up to on its own.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox")
	float ImpBearingDegrees = 90.0f;

	/**
	 * How far from the middle of the pack each Imp stands, in centimetres.
	 *
	 * A CLUSTER RATHER THAN A LINE OR A GRID. Ten on a circle of this radius sit
	 * 126 cm apart, which clears their own 60 cm bodies with room, so none of
	 * them starts inside another and the movement component does not have to
	 * push them apart before anything happens.
	 *
	 * IT IS NOT THE RING THE DESIGN DESCRIBES. That ring forms around the PLAYER
	 * when the pack has closed, out of crowd avoidance -- issue #761. This is only
	 * where they are standing when the level opens.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float ImpPackRadiusCm = 200.0f;

	/**
	 * How much health each one has.
	 *
	 * THE DESIGN MODEL'S OWN FIGURE, on exactly the reasoning `BruteHealth`
	 * records. It is `stats_on_floor("Common", tier=1, "Cataclysm", kind="Imp")`
	 * in `sim/cataclysm_sim/enemy_stats.py`, rounded to a whole number.
	 *
	 * THE LOWEST IN THE ROSTER, AND THAT IS THE CREATURE. Its health share is
	 * 0.35 against the Brute's 2.20; the design calls it "weak individually,
	 * overwhelming in packs" and this is the first half of that sentence as a
	 * number. Ten of them together carry 870, which is more than the Abyssal
	 * Warden's 873 by nothing at all -- and that is the second half.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float ImpHealth = 87.0f;

	/**
	 * What one of its claw swipes is worth. The training dummy's 20 times the
	 * designed damage share of 0.45, on the same scaffolding reasoning as
	 * `BruteAttackDamage`.
	 *
	 * TEN OF THESE EVERY 0.9 SECONDS is what a pack does, which is 100 damage a
	 * second against a character starting at 100 health. That is the design's
	 * own claim -- ten Imps kill a geared character in 5.4 seconds -- arriving
	 * from the numbers rather than being aimed at.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float ImpAttackDamage = 9.0f;

	/** How many Corrupted Sentinels to place. Zero for none. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	int32 CorruptedSentinelCount = 1;

	/**
	 * How far from the player start each one is put, in centimetres.
	 *
	 * BEYOND ITS OWN NOTICE RADIUS, so it is standing about rather than already walking at the player when the level
	 * opens. It notices at 16 metres since it began to walk (the owner's "Walk everywhere", 2026-11-27), and at 1850 a
	 * few steps toward it bring it walking in, at 2.5 metres per second, to plant and fire at 14. The sandbox floor
	 * reaches 2000 cm, so this is near its edge. It stood at 1500, a metre beyond its range, while it could not walk.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float CorruptedSentinelDistanceCm = 1850.0f;

	/**
	 * Which direction from the player start it is placed in, in degrees.
	 *
	 * THE FOURTH DIRECTION, AND THE LAST ONE FREE. The Brute and the Abyssal
	 * Warden stand in front of the player start at 0 degrees, the Hellhound
	 * behind it at 180, the pack of Imps to one side at 90, and this one to the
	 * other. The sandbox floor is 4000 cm across so it reaches 2000 cm in every
	 * direction, and a fifth creature will need somewhere else to go.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox")
	float CorruptedSentinelBearingDegrees = 270.0f;

	/**
	 * How much health each one has.
	 *
	 * THE DESIGN MODEL'S OWN FIGURE, on exactly the reasoning `BruteHealth`
	 * records. It is `stats_on_floor("Common", tier=1, "Cataclysm",
	 * kind="Corrupted Sentinel")`, rounded to a whole number.
	 *
	 * **AND 35% OF IT IS AN ENERGY SHIELD**, which no other creature in the
	 * sandbox has. That is set by the creature's own class rather than here,
	 * from `energy_shield_fraction`, and it sits in front of the health rather
	 * than adding to it.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float CorruptedSentinelHealth = 324.0f;

	/**
	 * How much armour each one has. From the same stat block as its health, and
	 * the most of any creature in the sandbox: its `armor_share` is 2.2 against
	 * the Brute's 2.0. At tier 1 it removes 12.09% of a hit.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float CorruptedSentinelArmour = 110.0f;

	/**
	 * What one of its bolts is worth. The training dummy's 20 times the designed
	 * damage share of 0.55, on the same scaffolding reasoning as
	 * `BruteAttackDamage`. It was 22, 20 times 1.10, until issue #2808 made the
	 * bolt a second's at the same damage per second.
	 *
	 * ITS MORTAR IS WORTH THREE OF THESE, 300%, twice the Special slot's 150%,
	 * so a shell is worth what it was before the bolt's hit halved.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float CorruptedSentinelAttackDamage = 11.0f;

	/** How many Succubi to place. Zero for none. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	int32 SuccubusCount = 1;

	/**
	 * How far from the player start each one is put, in centimetres.
	 *
	 * BEYOND ITS OWN NOTICE RADIUS, which is 1000 cm, so it is standing about
	 * rather than already walking at the player when the level opens. It can
	 * close, as the Corrupted Sentinel can since 2026-11-27: it walks at 3.5 metres per second, so
	 * five metres of approach brings it into its own 1000 cm notice radius and
	 * it comes the rest of the way on its own.
	 *
	 * AND FAR ENOUGH FROM THE OTHER FIVE. `SuccubusBearingDegrees` explains why
	 * the diagonal was needed at all; at 1500 cm along it the nearest neighbour
	 * is the Brute at 1070 cm, which clears the 1000 cm rule
	 * `test_it_is_spawned_on_a_bearing_of_its_own` holds every creature to.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float SuccubusDistanceCm = 1500.0f;

	/**
	 * Which direction from the player start it is placed in, in degrees.
	 *
	 * **THE FIFTH DIRECTION, AND THE FIRST THAT IS NOT A CARDINAL ONE.** The
	 * four before it are taken: the Brute and the Abyssal Warden in front of the
	 * player start at 0 degrees, the Hellhound behind it at 180, the pack of
	 * Imps to one side at 90 and the Corrupted Sentinel to the other at 270.
	 * `CorruptedSentinelBearingDegrees` said in as many words that a fifth
	 * creature would need somewhere else to go. This is that somewhere.
	 *
	 * THE DIAGONAL COSTS NOTHING IN FLOOR SPACE. The sandbox floor is a 4000 cm
	 * square, so it reaches 2000 cm along each axis and further into the corners.
	 * At 45 degrees and 1500 cm the creature stands at 1061 cm on each axis,
	 * which is further inside the floor than any of the four cardinal placements.
	 *
	 * **ITS AURA IS EMPTY WHERE IT STANDS, AND THAT IS FORCED RATHER THAN
	 * CHOSEN.** Dominion reaches 800 cm and the separation rule above requires
	 * 1000 cm from every other creature, so no placement that passes the rule can
	 * have anything to buff at spawn. The field fills when the Imps or the Brute
	 * chase the player past it. Issue #769 is whether the sandbox should hold a
	 * deliberate group so the one thing this creature does differently can be
	 * seen without setting the fight up by hand.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox")
	float SuccubusBearingDegrees = 45.0f;

	/**
	 * How much health each one has.
	 *
	 * THE DESIGN MODEL'S OWN FIGURE, on exactly the reasoning `BruteHealth`
	 * records. It is `stats_on_floor("Common", tier=1, "Cataclysm",
	 * kind="Succubus")`, rounded to a whole number.
	 *
	 * **AND ANOTHER HALF OF IT AGAIN IS AN ENERGY SHIELD**, the largest fraction
	 * of any creature in the roster. That is set by the creature's own class
	 * rather than here, from `energy_shield_fraction`, and it sits in front of
	 * the health rather than adding to it. So 150 health means 75 of shield and
	 * then 150 of health, and the shield refills three seconds after the last
	 * damage it took.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float SuccubusHealth = 150.0f;

	/**
	 * How much armour each one has. From the same stat block as its health, and
	 * **the least of any creature in the sandbox that has any at all**: its
	 * `armor_share` is 0.20 against the Corrupted Sentinel's 2.20. What keeps
	 * this creature alive is the shield, not the armour.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float SuccubusArmour = 10.0f;

	/**
	 * What one of its bolts is worth. The training dummy's 20 times the designed
	 * damage share of 0.6154, on the same scaffolding reasoning as
	 * `BruteAttackDamage`. It can double on a critical strike at 10% for 200%.
	 *
	 * IT WAS 32, THE HARDEST ORDINARY HIT IN THE SANDBOX, until issue #2808 made
	 * the bolt a second's at the same damage per second: 20 times 1.60 every 2.6
	 * seconds became 20 times 0.6154 every second.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float SuccubusAttackDamage = 12.308f;

	/**
	 * How much health each Lich has, Death's caster (2026-11-26). The design model's own figure on `BruteHealth`'s
	 * reasoning: `stats_on_floor("Common", tier=1, "Cataclysm", kind="Lich")` is 399.2, rounded to a whole number.
	 * Its class adds an energy shield of 30% of that in front of it.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float LichHealth = 399.0f;

	/** How much armour each Lich has: the same stat block's 24.95, rounded. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float LichArmour = 25.0f;

	/** What one Grave Bolt is worth: the training dummy's 20 times its damage share of 0.60, a bolt every second. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float LichAttackDamage = 12.0f;

	/** How many Gatekeepers to place. Zero for none. **One**, because it is a
	 *  boss and two of them is not a thing the design has. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	int32 GatekeeperCount = 1;

	/**
	 * How far from the player start it is put, in centimetres.
	 *
	 * **FURTHER OUT THAN ANY OTHER CREATURE, AND FORCED RATHER THAN CHOSEN.**
	 * Every creature must stand further from every other than its own notice
	 * radius, and this one's is 1400 cm -- the largest of any creature but the
	 * Corrupted Sentinel, which notices at 1600 and walks in (2026-11-27) --
	 * because it can never close a gap on an unwilling player and so must notice
	 * as far as its longest attack reaches.
	 *
	 * At 2000 cm the nearest neighbour is 1417 cm away, which clears the rule
	 * by 17 cm. At 2200 the margin is 157 cm, which is the difference between
	 * a rule that holds and a rule that holds today.
	 *
	 * WHAT IT COSTS THE PERSON LOOKING AT IT: about eight metres of walking
	 * before the creature notices them. That is the price of a sandbox with
	 * seven creatures in it and a floor 40 metres across.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float GatekeeperDistanceCm = 2200.0f;

	/**
	 * Which direction from the player start it is placed in, in degrees.
	 *
	 * **THE SEVENTH DIRECTION AND THE SECOND DIAGONAL.** The four cardinal
	 * ones are taken -- the Brute and the Abyssal Warden in front at 0, the
	 * Hellhound behind at 180, the Imp pack at 90 and the Corrupted Sentinel
	 * at 270 -- and the Succubus took the first diagonal at 45. This is the
	 * opposite diagonal, so the boss stands behind the player start and away
	 * from everything else.
	 *
	 * 135 AND 315 WOULD ALSO WORK at this distance, and were checked rather
	 * than assumed. 225 is chosen because it puts the boss furthest from the
	 * two creatures that come to meet you: the Hellhound, which is the
	 * fastest thing in the game, and the Imp pack, which is ten of them.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox")
	float GatekeeperBearingDegrees = 225.0f;

	/**
	 * How much health it has.
	 *
	 * THE DESIGN MODEL'S OWN FIGURE, on exactly the reasoning `BruteHealth`
	 * records. It is `stats_on_floor("Common", tier=1, "Cataclysm",
	 * kind="Gatekeeper")`, rounded to a whole number.
	 *
	 * **BY FAR THE LARGEST IN THE SANDBOX**, at nearly four times the
	 * Corrupted Sentinel's 324 and eight times the Succubus's 150. Its
	 * `health_share` is 5.00 against the Abyssal Warden's 3.50.
	 *
	 * AND IT IS WHAT THE PHASE THRESHOLDS ARE FRACTIONS OF: phase 2 begins at
	 * 749 and phase 3 at 374.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "1"))
	float GatekeeperHealth = 1248.0f;

	/** How much armour it has. From the same stat block as its health. Its
	 *  `armor_share` is 2.50 -- **below the Abyssal Warden's 3.50 and the Brute's
	 *  3.00** -- and it carries 30% resistance on top of that. Its health is what
	 *  makes it take a long time to kill, not its armour. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float GatekeeperArmour = 125.0f;

	/**
	 * What one Dread Cleave sweep is worth. The training dummy's 20 times the
	 * designed damage share of 2.10, on the same scaffolding reasoning as
	 * `BruteAttackDamage`.
	 *
	 * **SOUL HARVEST IS WORTH FOUR OF THESE**, because the Ultimate slot is
	 * 400%, and Soulfall one and a half because the Special slot is 150%.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Sandbox", meta = (ClampMin = "0"))
	float GatekeeperAttackDamage = 42.0f;

	// NO ImpArmour, AND THAT IS THE DESIGN RATHER THAN AN OVERSIGHT. The Imp's
	// `armor_share` is exactly 0.0 and it is the only creature in the roster
	// with none at all: its defence is 25% evasion, which is why area damage
	// answers a pack and single-target damage does not. So this spawner does not
	// call SetArmour, and the Imp is deliberately left out of the automation
	// test `Cataclysm.Sandbox.TheDesignedCreaturesSpawnWithArmour`, which
	// requires a creature to carry some.

public:
	// ----------------------------------------------------------------------
	// WHICH RARITY THE SANDBOX SPAWNS EACH CREATURE AT.
	//
	// Common 0, Elite 1, Legendary 2, Herald 3, Boss 4, Cataclysm Boss 5, from
	// `game/Data/EnemyRarities.csv`.
	//
	// WHAT RARITY CHANGES HERE, AND IT IS NOT THE STAT BLOCK. Health, armour and
	// attack damage come from the settings above and are untouched by these. What
	// rarity decides is what a kill gives and whether the creature can be stunned:
	// `game/Data/EnemyDrops.csv` gives a Common 0.08 gear drops and a Boss 2.5 on
	// average, a Boss adds 300% magic find to its own drops and a Cataclysm Boss 500%,
	// and the design's rule that a boss cannot be stunned at all is
	// `RarityStep >= FirstBossRarityStep`. See the longer note beside the stat
	// figures above for why that mixture is acceptable in a sandbox and not in a
	// judgement about a fight.
	//
	// `Config`, SO THEY CAN BE CHANGED WITHOUT REBUILDING. This project runs
	// `ACataclysmGameMode` directly -- `game/Config/DefaultEngine.ini` sets
	// `GlobalDefaultGameMode=/Script/Cataclysm.CataclysmGameMode` and there is no
	// Blueprint subclass of it anywhere in `game/Content/` -- so an
	// `EditDefaultsOnly` value on this class appears in no editor panel at all,
	// and changing one otherwise means editing this header and compiling. Set
	// these in `game/Config/DefaultGame.ini`, which already carries a section for
	// `ACataclysmPlayerController` and now carries one for this class. Issue #721.
	//
	// PUBLIC, for the reason `TrainingDummyCount` above is public: a test has to
	// be able to ask for a rarity regardless of what the default happens to be,
	// and these defaults are expected to be flipped by hand and flipped back.
	//
	// DRAWN BY DEFAULT, NOT COMMON, SINCE ISSUE #508. Each of these is -1 in
	// the shipped config, which is UCataclysmEnemyRarity::RollTheRarity and
	// means "draw one from the spawn weights": Common 0.60, Elite 0.20,
	// Legendary 0.15, Herald 0.04, Boss 0.01, and never a Cataclysm Boss. Set
	// one to a rung from 0 to 5 to force it, which is what a person testing a
	// single rarity wants and what the automation tests pass.
	//
	// EVERY CREATURE SPAWNED COMMON BEFORE THIS, because nothing drew a rarity
	// anywhere, so the eight rarity colours and the varying drop counts were
	// almost never seen. Watching loot drop meant typing 4 in here by hand, and
	// that hand edit broke the test suite repeatedly.
	//
	// STILL SANDBOX SCAFFOLDING. What decides how many creatures of each rarity
	// a floor holds, rather than what one creature draws, belongs with the
	// dungeon runtime, issue #41.
	// ----------------------------------------------------------------------

	/** Which rung each Brute spawns at, or -1 to draw one. See the note above. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 BruteRarityStep = -1;

	/** Which rung each Abyssal Warden spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 AbyssalWardenRarityStep = -1;

	/** Which rung each Hellhound spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 HellhoundRarityStep = -1;

	/** Which rung each Wraith spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 WraithRarityStep = -1;

	/** Which rung each Shieldbearer spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 ShieldbearerRarityStep = -1;

	/** Which rung each Archer spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 ArcherRarityStep = -1;

	/** Which rung each Legionary spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 LegionaryRarityStep = -1;

	/** Which rung each Gunner spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 GunnerRarityStep = -1;

	/** Which rung each Diver spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 DiverRarityStep = -1;

	/** Which rung each Centurion spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 CenturionRarityStep = -1;

	/** Which rung each Rift Duelist spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 RiftDuelistRarityStep = -1;

	/** Which rung each Voidling of a floor's own groups spawns at, or -1 to draw one. One a rule raises is a Common. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 VoidlingRarityStep = -1;

	/** Which rung each Angler spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 AnglerRarityStep = -1;

	/** Which rung each Gorge and each Splinterer spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 GorgeRarityStep = -1;

	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 SplintererRarityStep = -1;

	/** Which rung each Unburied, each Pallbearer, each Nailer and each Walking Grave spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 UnburiedRarityStep = -1;

	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 PallbearerRarityStep = -1;

	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 NailerRarityStep = -1;

	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 WalkingGraveRarityStep = -1;

	/**
	 * Which rung each Imp spawns at, or -1 to draw one.
	 *
	 * TEN INDEPENDENT DRAWS, WHICH IS THE FIRST TIME THE LADDER IS VISIBLE IN
	 * ONE PLACE. Each creature draws its own from the weights in
	 * `game/Data/EnemyRarities.csv` -- Common 0.60, Elite 0.20, Legendary 0.15,
	 * Herald 0.04, Boss 0.01 -- so a pack of ten usually holds two or three
	 * creatures above Common and drops accordingly.
	 */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 ImpRarityStep = -1;

	/**
	 * The seed every rarity roll not placed by a floor draws from, or 0 to draw as before: from the creature's own
	 * identity and the clock. Issue #888, ruled 2026-10-29. Set, the same seed rolls the same rarities in the same
	 * order, whatever ran before; each roll still differs from the one before it, through `RarityRollsMade`.
	 */
	UPROPERTY(EditAnywhere, Category = "Cataclysm|Sandbox")
	int32 RarityRollSeed = 0;

	/** How many rolls `RarityRollSeed` has seeded, so one creature after another does not draw the same. Issue #888. */
	mutable int32 RarityRollsMade = 0;

	/** Which rung each Corrupted Sentinel spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 CorruptedSentinelRarityStep = -1;

	/** Which rung each Succubus spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 SuccubusRarityStep = -1;

	/** Which rung each Lich spawns at, or -1 to draw one. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 LichRarityStep = -1;

	/** Which rung the Gatekeeper spawns at, or -1 to draw one.
	 *
	 *  IT DRAWS LIKE EVERYTHING ELSE, and it is worth saying why a boss is not
	 *  forced to the Boss rung: rarity decides what a kill drops and whether
	 *  the creature can be stunned, and it does NOT decide the stat block --
	 *  that comes from the settings above. Forcing a rung here would make
	 *  every play session drop five items from one creature. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 GatekeeperRarityStep = -1;

	/**
	 * Which rung each training dummy spawns at, or -1 to draw one.
	 *
	 * COMMON RATHER THAN DRAWN, UNLIKE THE TWO ABOVE. A dummy is a practice
	 * target and its stats come from the settings above rather than from its
	 * rarity, but a dummy that drew Boss could not be stunned at all, and being
	 * able to hit a predictable thing is what a dummy is there for. Set it to -1
	 * to draw one anyway.
	 */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Sandbox",
			  meta = (ClampMin = "-1", ClampMax = "5"))
	int32 TrainingDummyRarityStep = 0;

private:
	/** See `FrontEndRequested`. */
	FString FrontEndRequest;

	/** See `TravelRequested`. */
	FString TravelRequest;

	/** See `PendingLoadPutTheCharacterWhereSaved`. */
	bool bPendingLoadPutTheCharacterWhereSaved = false;
};
