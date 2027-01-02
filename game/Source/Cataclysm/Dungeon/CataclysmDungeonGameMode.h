// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Player/CataclysmGameMode.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorObstacle.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Dungeon/CataclysmFloorWay.h"
#include "Dungeon/CataclysmGraveyardHeadstones.h"
#include "Dungeon/CataclysmHollowSeals.h"
#include "Dungeon/CataclysmSiege.h"
#include "Dungeon/CataclysmPowerGapRewards.h"
#include "Dungeon/CataclysmTimedClock.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Player/CataclysmEmpireTree.h"
#include "Templates/SubclassOf.h"
#include "CataclysmDungeonGameMode.generated.h"

class ACataclysmDungeonFloor;
class ACataclysmDungeonStairs;
class ACataclysmEnemyCharacter;
class ACataclysmHeadstoneCharacter;
class ACataclysmGraveRisenCharacter;
class ACataclysmGroundZone;
class ACataclysmTelegraphMarker;
class ACataclysmConsumptionDoubleCharacter;
class ACataclysmCorruptedStalkerCharacter;
class UDataTable;
struct FGameplayTag;

/**
 * The corrupted double's hunt across a dungeon's floors: the Corrupted Stalker's seven fields, bundled. Issue #2688,
 * slices 2b and 2c. `docs/Cataclysm_GDD_v2.md`, "What crossing it does".
 *
 * THE FLOOR'S: its seconds on the floor and whether it has come on it. THE DUNGEON'S: whether it has hunted an earlier
 * floor, the share of its health and its potion charges it carries to the next floor, and the creature. Leaving a
 * dungeon alive resets all of it but not the mark ("the doubles return on the next dungeon"); killing it resets it
 * too, so a later crossing brings a fresh double a minute into a floor (J4, accepted 2026-11-02).
 *
 * AND WHETHER IT KILLED THE PLAYER, from the killing blow until the character stands back up, when the run is lost. Saved
 * with the walk, because a player who quits between the two loads the death again. Issue #2693.
 */
struct FCataclysmDoubleHunt
{
	float SecondsOnFloor = 0.0f;
	bool bRaisedThisFloor = false;
	bool bHasHunted = false;
	float HealthShare = 1.0f;
	TArray<float> PotionCharges;
	TWeakObjectPtr<ACataclysmConsumptionDoubleCharacter> Creature;
	bool bKilledThePlayer = false;

	/** Whether the player has been warned of it on this floor. Not saved, so a load warns again. Issue #2693. */
	bool bWarnedThisFloor = false;
};

/**
 * Puts the player on a generated dungeon floor when play begins.
 *
 * WHAT IT IS FOR. `FCataclysmFloorGenerator` decides which cells are walkable,
 * `ACataclysmDungeonFloor` turns that into blocks, and until this existed nothing
 * asked either of them to. The whole thing was reachable only from automation
 * tests. This is what makes pressing Play put a person on a dungeon floor.
 *
 * IT DERIVES FROM THE SANDBOX'S GAME MODE and turns one thing off. What it keeps
 * is worth keeping: `ACataclysmGameMode` is what answers the difficulty tier that
 * every armour calculation reads, and what starts the save writer. What it turns
 * off is `bSpawnsSandboxCreatures`, because every sandbox spawner places its
 * creatures at a fixed offset from the world origin -- which is where the
 * sandbox's flat floor is, and is as likely to be inside solid rock on a
 * generated floor as on the ground.
 *
 * IT PUTS CREATURES ON THE FLOOR, and does it from the floor plan rather than
 * from an offset. `FCataclysmFloorPopulator` decides which creature stands on
 * which cell; `PopulateFloor` below turns that list into characters. The
 * decision and the spawning are separate for the reason the floor plan itself is
 * separate from the geometry: the automation tests run with `-nullrhi`, so a
 * list of cells can be swept over a thousand seeds and sixty spawned characters
 * cannot.
 *
 * AND THE STAIRS WORK. `ACataclysmDungeonStairs` stands at the floor's exit and
 * says when the player has reached it; `GoDownOneFloor` below builds the next
 * floor, puts its creatures on it, moves the marker to its exit and stands the
 * player at its entrance. `FloorNumber` is no longer only a setting.
 *
 * A DUNGEON FROM THE EMPIRE MAP HAS A BOTTOM, and reaching it beats the dungeon:
 * `IsOnTheLastFloor` compares the floor being walked against the floor count the
 * empire dungeon carries, and `ClearEmpireDungeon` takes it off the map and off
 * the day clock, so its host city stops being bitten by it. Issue #1092.
 *
 * A DUNGEON THAT IS NOT BOUND TO ONE STILL DESCENDS FOR EVER. That is what
 * pressing Play gives you, and `IsOnTheLastFloor` says so plainly: no floor
 * count means no bottom. It is the sandbox's behaviour rather than an oversight.
 *
 * AND THE DUNGEON DECIDES WHAT ITS FLOORS HOLD. `DungeonIdentity` gathers what
 * the dungeon is and `FCataclysmDungeonFloorRules::BriefFor` turns it into what
 * one floor of it is: which layout carves it, which modifiers are in force on
 * it, whether a boss stands at its exit and whether its creatures are one wave.
 * A Gatekeeper now stands on the last floor of every dungeon, and on every
 * floor of an Elite one. Issue #41.
 *
 * WHAT IT DOES NOT DO YET. Beating a dungeon moves the player nowhere, because
 * there is nowhere to go: the capital hub is issue #48. A player who reaches
 * the bottom is left standing on the floor they beat.
 */
UCLASS(Config = Game)
class CATACLYSM_API ACataclysmDungeonGameMode : public ACataclysmGameMode
{
	GENERATED_BODY()

public:
	ACataclysmDungeonGameMode();

	virtual void StartPlay() override;

	/** And, once the player has started, the walk the capital sent the character to make. Issue #2733 slice 3. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

	/**
	 * Enter the empire dungeon the capital's Walk sent the character here to walk, once the character it carried has
	 * loaded, and answer whether it did now. Issue #2733 slice 3, ruled by the coordinating session on 2026-11-17.
	 *
	 * READY MEANS: a walk is pending on the game instance (`PendingWalkDungeonId`); nothing else is pending (the
	 * character the capital handed over has been loaded, `LoadThePendingCharacter` having cleared its identifier); the
	 * load did not send the player back to the front end; the save writer is writing; and a player's character stands.
	 * `StartPlay` and `HandleStartingNewPlayer` both ask, after the load they each try, so whichever comes second
	 * enters it, as `ACataclysmCapitalGameMode::OpenTheEmpireMapIfReady` does for the map.
	 *
	 * THE PENDING WALK IS CLEARED BEFORE IT IS ENTERED, so a refusal cannot enter it twice. Entered through
	 * `EnterEmpireDungeon`, as a Walk press in this level is: floor 1 at its entrance, the potions full, the dungeon's
	 * timer stopped and floor 1's time charged. Then written at once (`ChangedFloor`), so a quit straight after
	 * arriving resumes the walk rather than the capital.
	 *
	 * A REFUSED ENTRY -- which the capital's checks leave no way to reach -- is logged as an error and the character
	 * goes back to the capital. A LEVEL ALREADY WALKING A DUNGEON keeps that walk and drops the pending one, logged as
	 * an error: going back to the capital then would be leaving a walk early.
	 *
	 * PUBLIC SO A TEST CAN CALL IT, as `LoadThePendingCharacter` is.
	 */
	bool EnterThePendingWalkIfReady();

	/**
	 * The end of a walk, in play: the character goes back to the capital, `L_Capital`, which opens the empire map once
	 * it has loaded there. Issue #2733 slice 3, ruled by the coordinating session on 2026-11-17.
	 *
	 * THREE CALLERS, the three ways a walk ends: `GoDownOneFloor`, when the last floor's stairs have cleared the dungeon,
	 * `ACataclysmPlayerCharacter::Revive`, when a death has ended it, and `EndTheDungeonForTheWagon`. By then the walk's days have run, and a
	 * death's days and a win's next run with them. A trip is `TravelTo`: both records written, the character carried.
	 *
	 * A DEATH IN THE CATACLYSM'S OWN DUNGEON comes here too since issue #3034: it loses the run, and the capital the
	 * character goes back to is the next run's, begun at once at the same tier.
	 *
	 * A WALK MADE WHILE THE CAMPAIGN IS KEPT, a practice fight's, ends here as well, won or lost: the campaign is given
	 * back in its place, and nothing is restocked or written (`UCataclysmKeptCampaign::GiveBack`).
	 *
	 * @return whether the trip began
	 */
	bool ReturnToTheCapital();

	/**
	 * Begin a practice fight on this level's floors, at once: see `ACataclysmGameMode::BeginPracticeFight`. In the middle
	 * of a walk too, which goes on from where it was when the fight ends; and during a practice fight, which begins again as
	 * asked.
	 */
	virtual FString BeginPracticeFight(ECataclysmType Cataclysm, int32 Tier) override;

	/**
	 * Looks at the wave every `SecondsBetweenWaveChecks` and brings the next one
	 * in when it is down to a tenth.
	 *
	 * **THIS IS THE ONLY THING IN THE PROJECT THAT PUTS CREATURES ON A FLOOR
	 * AFTER IT HAS BEEN BUILT.** Everything else about a floor is decided when
	 * it is generated; a wave arriving is a thing that happens while the player
	 * is standing there, so it needs a clock and this game mode had none. That
	 * is why issue #1467 records the arrival as a new runtime system rather than
	 * a rule in floor generation.
	 *
	 * ON AN ORDINARY DUNGEON IT DOES ALMOST NOTHING. Nothing is ever waiting to
	 * arrive there, and `ShouldTheNextWaveArrive` answers false immediately for
	 * a floor that is not a wave.
	 *
	 * AND EVERY FRAME IT PUTS DOWN MORE OF A WAVE THAT IS STILL ARRIVING. Issue
	 * #1544: a wave is put on the floor `WaveCreaturesPerFrame` creatures a
	 * frame rather than all at once. That part does not wait for
	 * `SecondsBetweenWaveChecks`.
	 */
	virtual void Tick(float DeltaSeconds) override;

	// ----------------------------------------------------------------------
	// Which floor
	// ----------------------------------------------------------------------

	/**
	 * The dungeon's seed. Every floor of one dungeon shares it.
	 *
	 * A SETTING RATHER THAN SOMETHING CHOSEN, because there is no dungeon object
	 * to take it from -- that is issue #41.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Dungeon")
	int32 DungeonSeed = 1;

	/** Which floor of it, counted from 1, the way `FCataclysmSavedFloor` counts. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Dungeon", meta = (ClampMin = "1"))
	int32 FloorNumber = 1;

	/**
	 * How many floors the whole dungeon has.
	 *
	 * A STAND-IN, THE SAME WAY `Cataclysm.PlayerLevel` WAS ONE BEFORE LEVELLING
	 * EXISTED. There is no dungeon object to take a length from -- that is issue
	 * #41 -- and until there is, this is a setting and a console variable. It
	 * does NOT stop the stairs: `GoDownOneFloor` still descends past it, because
	 * a bottom to the dungeon is part of #41 rather than of this number.
	 *
	 * WHAT IT IS FOR TODAY, AND IT IS ONE THING: Enemy Score. That model's
	 * baseline is driven by `FloorNumber / TotalFloors`, so without a total
	 * there is no floor ratio and a creature has no score at all -- and since
	 * 2026-08-24 a creature's score IS the experience it grants. Issue #926.
	 *
	 * TEN, WHICH IS INSIDE THE DESIGN'S SMALLEST BASIC DUNGEON of 5 to 10
	 * floors (its deepest; the row was 8 to 15 until issue #2749), and chosen
	 * over the 50-floor average for a reason worth keeping: at
	 * difficulty tier 1 the depth term is large and negative near an entrance, so
	 * in a 50-floor dungeon the first three floors score a Common enemy below
	 * zero and pay no experience at all. In a 10-floor dungeon every floor pays
	 * something, so somebody pressing Play and killing the first creature they
	 * see is not told that it was worth nothing.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Dungeon", meta = (ClampMin = "1"))
	int32 TotalFloors = 10;

	/**
	 * Which kind of dungeon this is, and what it does differently.
	 *
	 * THE KIND CHANGES WHAT A CREATURE IS WORTH, and since slice S3 of
	 * `docs/Proposal_Cataclysm_Boss_Room.md` (2026-12-04) one kind changes the
	 * floor: a Cataclysm dungeon's floors are arenas, each holding a boss and
	 * nothing else (`FCataclysmDungeonIdentity::bCataclysmArenas`), scored as
	 * the last floor of a 125-floor dungeon (`UCataclysmEnemyScore::FloorFor`).
	 * This said the kind was read only by enemy score until then, which the
	 * Cataclysm Boss's floor (`IsTheCataclysmBossFloor`) had already made untrue.
	 *
	 * THE SUB-TYPE CHANGES THE FLOOR SINCE 2026-09-07, which this comment used
	 * to say it did not. `DungeonIdentity` hands it to
	 * `FCataclysmDungeonFloorRules`, which decides the layout, the modifiers,
	 * whether a boss stands at the exit and whether the creatures are one wave.
	 * Three sub-types use it: Horde, Elite and Volatile. Issue #41.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Dungeon")
	ECataclysmDungeonType DungeonType = ECataclysmDungeonType::Basic;

	/** See `DungeonType`. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Dungeon")
	ECataclysmDungeonSubType DungeonSubType = ECataclysmDungeonSubType::None;

	/**
	 * What this dungeon's modifiers add to every creature's enemy score.
	 *
	 * THE SUM OF THEIR DANGER SCORES AND NOT THE MODIFIERS THEMSELVES. What the
	 * dungeon carries is `FCataclysmDungeon::Modifiers`, over in the empire
	 * layer; this is the one number the score model takes.
	 * `docs/Cataclysm_GDD_v2.md` section VIII is where the sum is defined.
	 *
	 * SET FROM THE EMPIRE DUNGEON BY `EnterEmpireDungeon`, and editable here for
	 * the same reason `DungeonSubType` is: pressing Play in `L_Dungeon` builds a
	 * floor with no empire behind it, and a floor should be able to be told what
	 * it is standing in. Zero is exactly "no modifiers", because the score model
	 * adds it as a flat term.
	 *
	 * **THE DUNGEON'S, AND NOT THE FLOOR'S.** `RunModifierScore` answers with
	 * `FloorBrief.ModifierScore` instead, because a Volatile dungeon's modifiers
	 * change every floor and this would then be a different number on every one
	 * of them. This stays what the dungeon drew, so the per-floor rules always
	 * start from the same place rather than from whatever the last floor left
	 * behind. Issue #41.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Dungeon")
	float DungeonModifierScore = 0.0f;

	/**
	 * The dungeon's own modifiers, as row keys of the modifier table.
	 *
	 * CARRIED SO A PER-FLOOR RULE CAN READ THEM. One of the 123 modifiers,
	 * Unstable Dimensions, gives every floor an extra modifier of its own, and
	 * whether it fires depends on which modifiers the dungeon drew. The score
	 * alone cannot answer that.
	 *
	 * SET BY `EnterEmpireDungeon` FROM `FCataclysmDungeon::Modifiers`. Empty is
	 * a real answer: a floor walked without an empire behind it has none.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TArray<FName> DungeonModifiers;

	/**
	 * Every modifier a floor of this dungeon may draw for itself.
	 *
	 * ALREADY NARROWED TO THE CATACLYSMS THE RUN IS FACING, by
	 * `UCataclysmDungeonModifierRules::PoolFor`, so the rules do not have to
	 * know what a Cataclysm is. `EnterEmpireDungeon` narrows it once when the
	 * player walks in rather than on every floor.
	 *
	 * EMPTY MEANS NOTHING RE-DRAWS, and every floor carries the dungeon's own
	 * modifiers. That is what a headless test gets, because filling the run's
	 * pool needs the modifier DataTable.
	 */
	TArray<FCataclysmDungeonModifier> DungeonModifierPool;

	/**
	 * Every row of the whole modifier table that does something in play, whatever Cataclysm: what Reality Twister
	 * draws from. Filled where `DungeonModifierPool` is, from the run's whole table, and emptied with it. Issues
	 * #1820 and #41.
	 */
	TArray<FCataclysmDungeonModifier> DungeonEveryBuiltModifier;

	/**
	 * How many bosses the dungeon being walked holds: `FCataclysmDungeon::Bosses`, copied by `EnterEmpireDungeon` and
	 * put back to one by `LeaveEmpireDungeon`. Issue #1466. One for every dungeon but a Fallen City.
	 */
	int32 DungeonBosses = 1;

	/**
	 * The ring the dungeon being walked was rolled on: `FCataclysmDungeon::CityTier`, copied by `BindEmpireDungeon` and
	 * put back to an Outpost by `LeaveEmpireDungeon`, and read through `RunCityTier`. At difficulty tier 1 it moves every
	 * floor creature's damage. Issue #2749's ring slice.
	 *
	 * THE RING ITS DEPTH WAS ROLLED ON, NOT THE ONE IT STANDS ON NOW: a relocated Quest dungeon keeps the figure of the
	 * ring it came from, as it keeps its depth -- ruled by the coordinating session on 2026-11-19, as the project owner
	 * ruled on 2026-09-06 that a relocated dungeon "Keeps everything". So damage, depth and reward come from one ring.
	 *
	 * NOT SAVED HERE: a resumed walk binds the saved empire dungeon again, and its `CityTier` is saved.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	ECataclysmCityTier DungeonCityTier = ECataclysmCityTier::Outpost;

	/**
	 * Which Cataclysm sent the dungeon being walked: `FCataclysmDungeon::Cataclysm`, copied by `BindEmpireDungeon`, put
	 * back to `None` by `LeaveEmpireDungeon`, and handed to the floor rules by `DungeonIdentity`. Slice B3 of the Death
	 * and War plan, 2026-11-25.
	 *
	 * EVERY CREATURE THE DUNGEON PLACES BELONGS TO IT (`GiveTheDungeonsCataclysm`): a Death dungeon's creatures deal
	 * Death and draw Death and Generic modifiers. `None`, which every floor with no empire dungeon behind it carries,
	 * leaves each creature Demonic, its class's own type.
	 *
	 * A FALLEN CITY, WHICH NOBODY SENT, TAKES THE CATACLYSM THAT FELLED ITS CITY HERE (`BindEmpireDungeon`, reading
	 * `FCataclysmCity::FellTo`), and the run's newest active Cataclysm when the city records nobody, as a city felled in
	 * a version 20 run does. Ruled by the coordinating session on 2026-11-25; its empire record still names nobody.
	 *
	 * EDITABLE HERE for the reason `DungeonSubType` is: pressing Play in `L_Dungeon` builds a floor with no empire behind
	 * it, and a floor should be able to be told what it is standing in.
	 *
	 * NOT SAVED HERE: a resumed walk binds the saved empire dungeon again, and its `Cataclysm` is saved.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	ECataclysmType DungeonCataclysm = ECataclysmType::None;

	/** Which layout family carves it. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Dungeon")
	ECataclysmFloorLayout Layout = ECataclysmFloorLayout::Halls;

	/**
	 * How many creatures the floor holds, as a multiple of the designed density.
	 *
	 * ONE MEANS `FCataclysmFloorPopulator::EnemiesPerWalkableCell`, which since
	 * 2026-08-21 puts between 73 and 510 creatures on a floor depending on its
	 * size and layout -- three times what it used to, because the project owner
	 * played a floor and said the density was way too low. Issue #809. Zero
	 * empties the floor, which is what walking one to look at its shape wants,
	 * and 0.33 walks the old density.
	 *
	 * THE NUMBER OF CREATURES IS NOT A SETTING AND SHOULD NOT BECOME ONE. Floor
	 * size is rolled per floor, so a count would make a small floor crowded and a
	 * large one empty. What is settable is how dense, and this is that.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Dungeon", meta = (ClampMin = "0"))
	float EnemyScale = 1.0f;

	// ----------------------------------------------------------------------
	// Walking a dungeon that stands on the empire map, issue #1092
	// ----------------------------------------------------------------------
	//
	// WHAT THIS JOINS. Several settings above are stand-ins for something the
	// empire layer now holds. This header said so of `TotalFloors` -- "There is
	// no dungeon object to take a length from -- that is issue #41" -- and there
	// is one: `FCataclysmDungeon` in the `CataclysmEmpire` module carries a
	// dungeon's depth, its kind, which city it is assaulting and what it takes
	// when it resolves.
	//
	// AND THE DAY MOVES. One dungeon floor costs one day as a STARTING RATE, and
	// walking down a floor is what spends it. Until this nothing in the game
	// spent any.
	//
	// A STARTING RATE AND NOT AN INVARIANT. The empire tree lowers the days a
	// dungeon takes to walk while its floor count stays where it is, so some
	// floors of an invested player's dungeon cost a day and others none: a floor
	// is charged whole days, never part of one.
	// `UCataclysmEmpireRun::WalkDaysForFloor` is what a floor is charged, and
	// `SpendFloorTimeInTheEmpire` below spends it.
	//
	// DEPTH AND REWARD ARE THE SAME AXIS. DEPTH AND TIME ARE NOT, once a player
	// has invested in separating them. A dungeon made shallower is made poorer;
	// a dungeon made quicker to walk is not. `CLAUDE.md` lists this among the
	// rules that are easy to get wrong, and it was got wrong: an earlier version
	// of this comment said depth and time were one axis, which is what
	// `docs/DECISIONS.md` corrects under 2026-09-05.
	//
	// THE SETTINGS STILL WORK. A run bound to a dungeon overrides them; no
	// binding means the settings, exactly as before. Pressing Play in `L_Dungeon`
	// with no empire run has to keep putting somebody on a floor.

	/**
	 * Which dungeon of the empire is being walked, or `INDEX_NONE`.
	 *
	 * `INDEX_NONE` IS THE ORDINARY CASE TODAY, because nothing takes a player
	 * from the empire map into a dungeon LEVEL -- that needs somewhere to stand
	 * between runs, which is issue #48. Standing in one, a Walk button on the
	 * city screen or under the boss dungeon's marker binds one (issue #2715),
	 * and so does `Cataclysm.EnterDungeon`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	int32 EmpireDungeonId = INDEX_NONE;

	/**
	 * Start walking a dungeon that stands on the empire map.
	 *
	 * WHAT IT DOES, AND THE THIRD IS THE ONE THAT COSTS SOMETHING:
	 *
	 *   1. Takes the dungeon's depth, seed and kind, so the floor built is one
	 *      that dungeon actually has rather than the setting's.
	 *   2. Tells the day clock the player is inside it, which STOPS THAT ONE
	 *      DUNGEON'S TIMER AND NO OTHER'S. Its residents are busy fighting the
	 *      player rather than marching on the city, so entering is a guaranteed
	 *      save rather than a gamble -- and what it costs is every other timer
	 *      advancing while you are down there.
	 *   3. Spends a floor's worth of time, because the player is now standing
	 *      on floor 1. A floor costs a day to begin with, so walking N floors
	 *      costs N days at that starting rate -- one for arriving and one for
	 *      each descent -- and less once the empire tree has
	 *      shortened the walk (`UCataclysmEmpireRun::WalkDaysForFloor`).
	 *
	 * @return whether a dungeon of that number is standing on the map
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	bool EnterEmpireDungeon(int32 DungeonId);

	/**
	 * Walk again into a dungeon a saved run was inside, at the floor it was saved on. Issue #753, the dungeon step,
	 * ruled 2026-10-30.
	 *
	 * WHAT `EnterEmpireDungeon` DOES AND THIS DOES NOT: leave a walk under way, refill the potions, tell the clock,
	 * and charge floor 1's time. A loaded run already holds all four: the clock's dungeon, the day, the part day and
	 * the days owed come back with the run record, and the potions with the placement. What both do is
	 * `BindEmpireDungeon`, so the two cannot set the dungeon up differently.
	 *
	 * REFUSED, CHANGING NOTHING, with no run, while a walk is under way, when the dungeon is not on the map, or when
	 * the floor is not one of its floors.
	 *
	 * THE WALK'S AND THE FLOOR'S RULE STATE IS NOT RESTORED: the floor is built as a floor starting, with the
	 * creatures its rules raise placed fresh. The next step of #753 saves the rule state that carries across floors.
	 *
	 * @return whether the dungeon was entered
	 */
	bool ResumeEmpireDungeon(int32 DungeonId, int32 Floor, bool bOnTheDarkFloorSaved = false,
							 int32 DarkFloorFellFromSaved = 0, const struct FCataclysmSavedWalk* Walk = nullptr);

	/** Whether a saved floor is being built again: what lies on it then dropped before, and the save lays its own drops. */
	bool IsBuildingASavedFloor() const { return bBuildingASavedFloor; }

	/**
	 * What this walk's rules have built up across its floors, for the save. Issue #753, Group 1. Read by
	 * `UCataclysmSaveWriter` while a dungeon is bound; see `FCataclysmSavedWalk` for what is in it and what is not.
	 */
	struct FCataclysmSavedWalk WalkStateNow() const;

	/**
	 * Puts a saved walk's counters back, and rebuilds what they do to the player. Issue #753, Group 1.
	 *
	 * AFTER THE FLOOR IS BUILT, NEVER BEFORE: `ResumeEmpireDungeon` calls it after `GoToFloor`, because a floor's
	 * start adds to some counters itself (a Starvation curse and a Chaos touch a floor), and the saved counts already
	 * hold the saved floor's own additions. Written before, the floor start would add them a second time.
	 *
	 * THE EFFECTS ARE REBUILT BY THE RULES' OWN STEPS, not by zeroing their "applied" mirrors: each step rebuilds the
	 * player's whole floor effect set when its counter differs from its mirror. Only the steps that move no timer
	 * are called (`WriteTheMaximumHealthRulesBack`'s four, Blood Debt, Infernal Beacons); the rest catch up on the
	 * next beat, as after any floor start.
	 */
	void RestoreWalkState(const struct FCataclysmSavedWalk& Walk);

	/**
	 * The souls Soul Harvest's rule holds for this creature, and the maximum health they added. Issue #753, Group 2.
	 *
	 * AS A SAVE READS THEM, SO A SOUL STILL FLOATING TOWARD IT COUNTS AS ARRIVED, to the cap, since issue #1671: the
	 * soul itself is not saved, and a load clears the floor, so a quit just after a kill would otherwise take back the
	 * soul that kill released. The health added stays what the held souls added, because that is what the saved maximum
	 * holds; `RestoreCreatureRoles` then writes the extra souls' figures on, health with them, as an arrival would.
	 */
	void SoulHarvestHeldBy(const ACataclysmEnemyCharacter* Creature, int32& OutSouls, float& OutHealthAdded) const;

	/** Whether this creature is the boss Nothing Is Forgotten fed. Issue #753, Group 2. */
	bool IsTheVoidsBoss(const ACataclysmEnemyCharacter* Creature) const;

	/**
	 * Links a creature put back from a save to what its record says the walk's rules held for it. Issue #753, Group
	 * 2, ruled 2026-10-30. Called after `RestoreWalkState`, whose counters this reads.
	 *
	 * SOUL HARVEST: its souls and the health they added (which the saved maximum includes) are held again, and
	 * `ApplySoulHarvestFigures` re-applies the damage and resistance with bFreshBlock false, which keeps the health
	 * where it is. NOTHING IS FORGOTTEN: the creature is the void's boss again, and the attack damage the void gave
	 * (`NothingIsForgottenDamageGiven`) is its Nothing Is Forgotten part again (issue #2723);
	 * `ApplyNothingIsForgottenFigures` is NOT called, because it adds the void's health to a maximum that already holds it. THE CATACLYSM BOSS, issue #1324 slice 6d: on
	 * `IsTheCataclysmBossFloor`, the saved Gatekeeper at `CataclysmBossRung` whose record does not say it rose from the
	 * dead is the floor's boss again, so the stairs stay sealed under it; one that rose (Dead Rising, Divine Resurgence)
	 * is not, as it is not in play. AND THE BOSS OF A RIFT'S LAST FLOOR, issue #51 slice B1: there, the saved Gatekeeper
	 * that neither rose from the dead nor was raised by a rule is the Rift's boss again, for the same reason.
	 */
	void RestoreCreatureRoles(ACataclysmEnemyCharacter& Creature, const struct FCataclysmSavedCreature& Saved);

	/**
	 * Stop walking it without clearing it.
	 *
	 * ITS TIMER STARTS AGAIN and the dungeon stays on the map. That is what
	 * leaving unfinished means, AND NO PLAYER CAN LEAVE UNFINISHED: since issue
	 * #2733 slice 3 there is no leaving a dungeon early, and `Cataclysm.LeaveDungeon`
	 * refuses mid-walk. IN PLAY IT HAS TWO CALLERS: `ClearEmpireDungeon`,
	 * after the dungeon is beaten, and since issue #41
	 * `EndTheDungeonForADeath`, when the player's character dies in it. This
	 * said "nothing calls this in play", which the first of those had already
	 * made untrue. `EnterEmpireDungeon` calls it too when a walk is already
	 * under way.
	 *
	 * THE DAYS THE WALK SPENT RUN HERE, in order, through
	 * `UCataclysmEmpireRun::SettleDaysOwed`, before the clock is told the
	 * player has left. The owner's decision of 2026-10-24.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	void LeaveEmpireDungeon();

	/**
	 * The dungeon is beaten: it comes off the map and off the clock.
	 *
	 * ITS HOST CITY STOPS BEING BITTEN BY IT, which is the whole reward for
	 * walking it. Anything else standing on that city keeps its own timer.
	 *
	 * THE CLEAR IS CREDITED BEFORE THE WALK'S DAYS RUN. `LeaveEmpireDungeon` runs them after it, the owner's
	 * decision of 2026-10-24.
	 *
	 * AND CLEARING THE CATACLYSM'S OWN DUNGEON WINS THE RUN, since issue #1324 slice 6e (2026-11-03): the clear marks
	 * the run won and drops the walk's owed days, so leaving runs none, and then
	 * `UCataclysmGameInstance::BeginTheRunAfterAWin` pays the first-kill passive points, raises the character's tier,
	 * begins the next run at once and writes both records, in that order.
	 *
	 * AND THE DEFEAT'S EMPIRE UPGRADE POINTS ARE BANKED, since issue #52's first slice: `BankTheDefeatsEmpirePoints`,
	 * after the clear and before the walk's days -- and before a win begins the next run, so the boss dungeon's award
	 * is banked into the account before the run that earned it is replaced.
	 *
	 * @return whether there was a dungeon to clear
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	bool ClearEmpireDungeon();

	/**
	 * Banks what the dungeon just cleared awarded (`UCataclysmEmpireRun::LastEmpirePointsAwarded`) into the bank of the
	 * character playing -- its partition's account record, or since issue #2741 slice 1c a Solo Self-Found character's
	 * own, which its character record saves -- logs it, and raises the trigger that writes that record
	 * (`UCataclysmGameInstance::NoteTheEmpireTreeChanged`). Issue #52, the first slice.
	 *
	 * NOTHING IS BANKED, AND THAT IS LOGGED, with no game instance of this project's for a character that is not Solo
	 * Self-Found, no character playing, or an account record that would not read. `ClearEmpireDungeon` calls it only
	 * for a clear that cleared something.
	 *
	 * @return whether the points were banked
	 */
	bool BankTheDefeatsEmpirePoints(const UCataclysmEmpireRun& Run, int32 DungeonId);

	/**
	 * What the death of the player's character does to the dungeon being
	 * walked. Issue #41.
	 *
	 * THE PROJECT OWNER'S RULING OF 2026-09-10, verbatim: "Yes, dying in a
	 * dungeon causes it to resolve, regardless of the remaining time you would
	 * have had. The logic is, the forces arrayed against you in that dungeon are
	 * inspired from your death and surge forth, attacking this city while you're
	 * busy reviving." `docs/Cataclysm_GDD_v2.md`, Dungeon Basics, has the rule
	 * and the days: 5 in Standard, 10 in Hardcore, 15 in Heretic.
	 *
	 * WHAT IT DOES, BY WHERE THE PLAYER DIED. The Quest row is the owner's of
	 * 2026-12-23 ("also, dying causes the dungeon to resolve"), which replaced a
	 * judgement of 2026-10-09; the rows after it are labelled judgements under
	 * the owner's delegation. `docs/DECISIONS.md` has them.
	 *
	 *   an ordinary dungeon   it resolves at once, the walk ends, the days are
	 *                         charged
	 *   a Quest dungeon       exactly its timer running out: its city is hit,
	 *                         its timer is full again and it may move; the walk
	 *                         ends with nothing of it kept, the days are charged
	 *   a Dungeon City        nothing resolves, the walk ends, the days are
	 *                         charged
	 *   the Cataclysm's own   THE RUN IS LOST, since issue #3034: nothing
	 *                         resolves, no day is charged, the walk's owed
	 *                         days are not run, the walk ends and the next
	 *                         run begins at the same tier
	 *                         (`LoseTheRunForADeath`); true
	 *   no dungeon bound      nothing, and false: the player stands back up in
	 *                         the level, as before this was built
	 *
	 * IN THAT ORDER, AND THE ORDER MATTERS: resolve, leave, charge. (A death that
	 * loses the run does none of the three but the leaving.)
	 *
	 *   - Resolved while still inside, through the one function the empire has
	 *     for it, `UCataclysmEmpireRun::ResolveDungeonOnDeath`. An ordinary
	 *     dungeon hits its city there and leaves the map, since 2026-10-13.
	 *   - Left second, by `LeaveEmpireDungeon`, which is what clearing the last
	 *     floor calls, so everything the dungeon had put on the player and on
	 *     this game mode ends, and a Quest dungeon's or a Dungeon City's timer
	 *     counts again.
	 *   - Charged last, so the days pass with the player out of the dungeon. An
	 *     ordinary dungeon has no timer left to run through them; a Quest
	 *     dungeon's runs through them like every other.
	 *
	 * **WHERE THE PLAYER IS AFTERWARDS IS THE CAPITAL**, since issue #2733 slice
	 * 3: the design says a death "respawns the player at the capital". This
	 * leaves them as clearing the last floor leaves them, on the floor they were
	 * on with no dungeon bound; `ACataclysmPlayerCharacter::Revive` stands them
	 * up there and then, last, sends them to the capital (`ReturnToTheCapital`).
	 * Until then they stood back up at that floor's entrance and stayed.
	 *
	 * THE PLAYTEST SWITCH. The console variable
	 * `Cataclysm.DeathKeepsThePlayerInTheDungeon` is 0 by default, which is
	 * everything above. Set to 1 -- typed at the console as
	 * `Cataclysm.DeathKeepsThePlayerInTheDungeon 1` -- this does nothing and
	 * answers false, so a death inside an empire dungeon is what it was before:
	 * the player stands back up in the level, nothing resolves, no day passes.
	 *
	 * CALLED WHEN THE CHARACTER STANDS BACK UP, NOT AT THE KILLING BLOW.
	 * `ACataclysmPlayerCharacter::Revive` is the one caller, and its comment
	 * says why: leaving a dungeon empties this game mode's rules, and a death
	 * is announced from inside the blow that caused it, which may be one of
	 * those rules' own steps.
	 *
	 * IT DOES NOT ASK WHETHER ANYBODY DIED. The caller does.
	 *
	 * @return whether the death ended the walk. False changed nothing at all.
	 *
	 * AND THE RUN KEEPS WHAT IT COST, since 2026-11-02: `UCataclysmEmpireRun::NoteDeath`, with the figures worked out
	 * here, after the days are charged. `DeathCostLine` below reads it back as words.
	 */
	bool EndTheDungeonForADeath();

	/**
	 * Keeps that the player's corrupted double killed them, for `EndTheDungeonForADeath` to lose the run by when the
	 * character stands back up. Issue #2693. `ACataclysmPlayerCharacter::HandleDeath` is the caller, before the death's
	 * save is written, when `FCataclysmDoublesDamage::IsKilling` says the damage was the double's.
	 *
	 * NOTHING FOR A PLAYER WHO IS NOT MARKED: killing the double clears the mark, and nothing it left behind loses the run.
	 */
	void NoteThePlayerKilledByTheDouble();

	/** The clock of the Timed dungeon being walked. Not running in any other. See `FCataclysmTimedClock`. */
	const FCataclysmTimedClock& ClockOfTheWalk() const { return TimedClock; }

	/** How many items more the last floor's boss would drop now for the time left on the clock. 0 while no clock runs. */
	int32 ItemsMoreForTheTimeLeft() const;

	/** Whether the death not yet stood up from was the double's. For the walk's save and tests. */
	bool ThePlayerWasKilledByTheDouble() const { return DoubleHunt.bKilledThePlayer; }

	/**
	 * The words saying what the last death in a dungeon of the empire cost, from the run this game mode walks for:
	 * `UCataclysmEmpireMapLayout::LastDeathLine`. Empty with no run, or no death in it. Issue #41, 2026-11-02.
	 *
	 * AFTER A DEATH THAT LOST THE RUN, the lost-run line of the run begun after it instead
	 * (`UCataclysmEmpireMapLayout::LastRunLostLine`): the coordinating session's ruling R2 of 2026-12-04 on issue #3034.
	 * AND AFTER A DEATH IN A PRACTICE FIGHT, that the fight is over and nothing of it is kept (`BeginPracticeFight`).
	 *
	 * HERE BECAUSE `ACataclysmPlayerCharacter::Revive` NEEDS THE RUN THIS GAME MODE USES, and a test world's run is
	 * handed to the game mode through `SetEmpireRunForTests` rather than found on a game instance.
	 */
	FString DeathCostLine() const;

	/**
	 * Whether the last death `EndTheDungeonForADeath` handled lost the run: false until such a death, set again by every
	 * call that gets past the playtest switch and finds a dungeon bound. `DeathCostLine` reads it. Issue #3034.
	 */
	bool LastDeathLostTheRun() const { return bLastDeathLostTheRun; }

	/**
	 * How deep the dungeon being walked is, or 0 when none is bound.
	 *
	 * SEPARATE FROM `ChooseTotalFloors` BECAUSE THAT ONE CANNOT SAY "NONE". It
	 * answers the deeper of the setting and the floor being walked, so it is
	 * never zero and cannot be asked whether a bottom exists at all.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	int32 EmpireDungeonFloors() const;

	/**
	 * How many floors walking `Dungeon` takes: its arena count for a Cataclysm dungeon that has arenas
	 * (`FCataclysmDungeon::Arenas`, one per active Cataclysm), and its `Floors` for every other dungeon. Slice S3 of
	 * `docs/Proposal_Cataclysm_Boss_Room.md`, 2026-12-04. A Cataclysm dungeon with no arenas -- one built by hand in a
	 * test -- is walked as its floors.
	 *
	 * NOT WHAT IT IS WORTH OR WHAT IT PAYS: its creatures are scored, and its clear is paid, as 125 floors
	 * (`FCataclysmDungeon::ArenaScoredAsFloors`).
	 */
	static int32 FloorsWalkedIn(const struct FCataclysmDungeon& Dungeon);

	/**
	 * Whether the floor being walked is the last one.
	 *
	 * ALWAYS FALSE WITH NO DUNGEON BOUND, which is what keeps the stairs
	 * descending for ever in the sandbox. A dungeon from the empire map has a
	 * bottom; a floor built from the settings does not.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	bool IsOnTheLastFloor() const;

	/**
	 * The run to use when there is no game instance to ask.
	 *
	 * A HEADLESS TEST HAS NO GAME INSTANCE OF THIS PROJECT'S CLASS. A world built
	 * by `UWorld::CreateWorld` has none at all, so without this seam every test
	 * of the join above would be a test of the case where there is no empire --
	 * which is the one case that already worked.
	 * `UCataclysmEmpireMapWidget::SetRunForTests` is the same seam for the same
	 * reason.
	 */
	void SetEmpireRunForTests(class UCataclysmEmpireRun* Run);

	/**
	 * The report of every empire day the floors of a dungeon spent, in order.
	 *
	 * KEPT SO A TEST CAN SAY WHY A DUNGEON LEFT THE MAP DURING A WALK. Since
	 * 2026-10-13 an ordinary dungeon whose timer runs out hits its city once and
	 * leaves, so a long walk can take dungeons off the map that the walk never
	 * touched, and until 2026-10-21 the reports that said so were thrown away
	 * here. `SpendFloorTimeInTheEmpire` appends to it the day it advances when
	 * no dungeon is bound, and `LeaveEmpireDungeon` the days a walk owed, which
	 * run when the player leaves since 2026-10-24.
	 *
	 * IT GROWS BY ONE REPORT A DAY PASSED WALKING, and nothing clears it: a game
	 * mode lives for one level, and since issue #2733 slice 3 a walk is one
	 * level's visit.
	 */
	TArray<FCataclysmDayReport> DaysSpentWalking;

	/**
	 * The reports of the days the last walk left ran when it was left (`UCataclysmEmpireRun::SettleDaysOwed`), and only
	 * those: what `ClearEmpireDungeon` and `EndTheDungeonForADeath` total into the run's summary of the days away
	 * (`UCataclysmEmpireRun::NoteDaysAway`). Issue #2733 slice 3 (Q6). `DaysSpentWalking` holds them too, after every
	 * earlier walk's in this level.
	 */
	TArray<FCataclysmDayReport> LastWalksDays;

	// ----------------------------------------------------------------------
	// Looking at another floor without rebuilding
	// ----------------------------------------------------------------------
	//
	// THE FOUR SETTINGS ABOVE CANNOT BE CHANGED WITHOUT A REBUILD. They are
	// `EditDefaultsOnly` on a C++ class, and `L_Dungeon`'s world settings point
	// at that class directly rather than at a Blueprint, so there is nothing in
	// the editor to edit them on. Four console variables answer each of them
	// instead, and each is read once when the floor is built:
	//
	//     Cataclysm.DungeonSeed        0 uses the setting, above 0 is that
	//                                  dungeon, -1 rolls a new one every time
	//                                  play begins
	//     Cataclysm.DungeonFloor       0 uses the setting, above 0 is that floor
	//     Cataclysm.DungeonLayout      -1 uses the setting, 0 Halls, 1 Caverns,
	//                                  2 Arena
	//     Cataclysm.DungeonEnemyScale  below 0 uses the setting, 0 empties the
	//                                  floor, 1 is the designed density, 2 is
	//                                  twice as many
	//
	// ROLLING A SEED DOES NOT MAKE GENERATION RANDOM, and the difference
	// matters. The generator is deterministic and has to stay so: a dungeon must
	// look the same when the player leaves and returns, and a bug in a floor has
	// to be reproducible from its seed. What -1 changes is which seed is handed
	// to it, which is the empire layer's job once that exists.

	/**
	 * The dungeon seed that will actually be used, console variable included.
	 *
	 * PUBLIC AND TAKING ITS OWN ENTROPY, so a test can ask what it will choose
	 * without depending on the clock. A test that rolled a seed twice and
	 * expected two different numbers would be a test that usually passes.
	 *
	 * @param Entropy what to roll from when the console variable asks for a new
	 *                seed. Zero means read the clock, which is what play does.
	 * @return a seed above zero
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	int32 ChooseSeed(int64 Entropy = 0) const;

	/**
	 * The seed handed to everything that fixes the floor being built: the floor request, the brief's draw of the
	 * floor's rows, and Scarcity's slot. Issues #1820 and #41, ruled 2026-10-09.
	 *
	 * `ChooseSeed()` UNCHANGED, EXCEPT ON THE DARK FLOOR, where it is that seed mixed with
	 * `FCataclysmDungeonFloorRules::DarkFloorSalt`. The dark floor carries the number of the floor its stairs lead
	 * to, so without the salt it would be a copy of that floor.
	 */
	int32 ChooseSeedForThisFloor() const;

	/** The floor number that will actually be used, console variable included. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	int32 ChooseFloorNumber() const;

	/**
	 * The dungeon's length that will actually be used, console variable included.
	 *
	 * NEVER BELOW THE FLOOR BEING WALKED. The stairs descend for ever -- there
	 * is no bottom until issue #41 -- so a player can walk to floor 40 of a
	 * dungeon set to 10. Reporting a total below the current floor would give
	 * Enemy Score a floor ratio above one, which is outside anything the model
	 * was fitted for and would make every creature down there worth more than a
	 * Cataclysm Boss. Answering with the deeper of the two treats a player who
	 * has walked past the end as being on the last floor.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	int32 ChooseTotalFloors() const;

	/** The layout family that will actually be used, console variable included. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	ECataclysmFloorLayout ChooseLayout() const;

	/**
	 * The sub-type that will actually be used, console variable included.
	 *
	 * WHAT MAKES HORDE, ELITE AND VOLATILE REACHABLE. The `DungeonSubType`
	 * setting is `EditDefaultsOnly` and `L_Dungeon` uses this class with no
	 * Blueprint subclass, so before `Cataclysm.DungeonSubType` existed there
	 * was no way to ask for one of them in play at all. Issue #1502.
	 *
	 * A NAME AT THE CONSOLE, NOT A NUMBER, unlike the layout control above.
	 * `Cataclysm.DungeonSubType Horde` is what the console takes, in any
	 * letter case and with or without the space in "Cow Level". A name that is
	 * not a sub-type leaves the setting deciding and says so in the log.
	 *
	 * THE CONSOLE WINS OVER `EnterEmpireDungeon`, the same as the seed and the
	 * layout controls do. Walking a dungeon off the empire map with a sub-type
	 * typed at the console gives the typed one, which is what a control for
	 * looking at a sub-type has to do to be worth having.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	ECataclysmDungeonSubType ChooseSubType() const;

	/**
	 * How dense the floor's creatures will be, console variable included.
	 *
	 * BELOW ZERO AT THE CONSOLE MEANS "USE THE SETTING", not zero, because zero
	 * is a real answer here: it is a floor with nothing on it, which is what
	 * walking one to look at its shape wants. The layout control next door takes
	 * -1 for the same reason.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	float ChooseEnemyScale() const;

	/**
	 * What the save record calls this dungeon.
	 *
	 * A PLACEHOLDER AND SAID TO BE ONE. A dungeon's real name comes from the
	 * empire layer, which does not exist. What matters today is that the record
	 * stops saying "Sandbox" while the player is standing in a dungeon.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Dungeon")
	FName DungeonName = FName(TEXT("Dungeon"));

	// ----------------------------------------------------------------------
	// Building it
	// ----------------------------------------------------------------------

	/**
	 * Generates the floor and builds its geometry, replacing any already there.
	 *
	 * PUBLIC SO A TEST CAN CALL IT, which is the same reason the sandbox's
	 * spawners are public and says the same thing: `StartPlay` wants a player
	 * controller and a pawn, so an automation test cannot call it, and a step
	 * left only inside it is a step nothing covers.
	 *
	 * @return the floor, or null if it could not be built
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	ACataclysmDungeonFloor* BuildFloor();

	/**
	 * The request `BuildFloor` hands the generator for this floor, made from `FloorBrief` and the seed given: the
	 * brief's carved-as floor number and layout, the stairs' place and the boss room. `BuildFloor` takes it with
	 * `ChooseSeedForThisFloor`; the brief must already be this floor's.
	 *
	 * ONE FUNCTION, AND PUBLIC, SO A TEST THAT ASKS THE GENERATOR FOR THE FLOOR THE GAME BUILT ASKS WITH THE GAME'S OWN
	 * REQUEST. Two tests built theirs by hand from the seed, floor number and layout, and both failed when issues #3036
	 * and #3047 added the stairs' place and the boss room to the request, in the A+B-1 window of 2026-12-03. A field
	 * added here reaches them as it reaches the floor.
	 */
	FCataclysmFloorRequest FloorRequestFor(int32 DungeonSeedToUse) const;

	/**
	 * Stands a pawn on the floor where the player arrives.
	 *
	 * WHY IT IS NOT A PLAIN `SetActorLocation`. A character is a capsule whose
	 * origin is its middle, so putting that origin on the walking surface leaves
	 * the lower half inside the ground. The pawn is raised by its own half
	 * height, read from the pawn rather than assumed, because the three designed
	 * classes are not all the same size.
	 *
	 * @return whether the pawn was moved
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	bool PlaceAtEntrance(APawn* Pawn);

	/**
	 * Put everything `Leader` commands beside it, on free floor around the
	 * current floor's entrance. Issue #1202, ruled 2026-09-30: a player's
	 * thralls and summoned creatures go down the stairs with the player.
	 * Answers how many were moved.
	 */
	int32 BringFollowersTo(APawn* Leader);

	/**
	 * Destroy everything any player commands. Issue #1202, ruled 2026-09-30:
	 * leaving the dungeon ends the run, and every thrall, imp and gadget with
	 * it, and their Fervour reserves with them. Answers how many ended.
	 */
	int32 EndEveryPlayersFollowers();

	/** The floor being stood on, once `BuildFloor` has run. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TObjectPtr<ACataclysmDungeonFloor> CurrentFloor;

	/**
	 * What the dungeon is, as much of it as building a floor needs.
	 *
	 * GATHERED FROM THE SETTINGS ABOVE rather than from the empire dungeon
	 * directly, so that pressing Play in `L_Dungeon` and walking a dungeon off
	 * the empire map go down the same road. `EnterEmpireDungeon` fills those
	 * settings in from the dungeon; nothing else has to.
	 */
	FCataclysmDungeonIdentity DungeonIdentity() const;

	/**
	 * What the floor being stood on is, decided by `BuildFloor`.
	 *
	 * READ BY THREE THINGS. `BuildFloor` takes its layout, `PopulateFloor` takes
	 * its boss and its wave, and `RunModifierScore` takes its modifier score.
	 * They are one decision made once rather than three that could disagree.
	 *
	 * PUBLIC SO A TEST CAN READ IT. "The floor the player is standing on carries
	 * these modifiers" is the thing a Volatile dungeon's test has to check, and
	 * it is not visible in the geometry or in the creatures.
	 *
	 * NOT A `UPROPERTY`, the same as `ACataclysmDungeonFloor::Plan` next door
	 * and for the reason `FCataclysmFloorPlan`'s own comment gives: it is plain
	 * data holding no object, so it is a plain struct until something actually
	 * needs reflection. Unreal's header tool refuses a `UPROPERTY` of one.
	 */
	FCataclysmFloorBrief FloorBrief;

	/**
	 * TRUE WHEN `BuildFloor` KEPT THE HORDE ARENA STANDING RATHER THAN CARVING ONE: the brief said the floor is the
	 * same arena as the last (`FCataclysmFloorBrief::bSameArenaAsLastFloor`) AND the floor standing is that arena,
	 * carved from the same seed, floor number and layout (`BuiltArena`). The brief's flag alone is true on wave 5
	 * whether or not anything is standing, and a load builds a floor at `StartPlay` before it resumes the dungeon,
	 * so the flag alone kept the start's floor and placed none of the arena's objects. Read in place of the brief's
	 * flag by `PopulateFloor` and `GoToFloor`. Issue #753, Group 3a.
	 */
	bool bKeptTheArena = false;

	/**
	 * TRUE ONLY WHILE `GoToFloor` APPLIES THE FLOOR'S RULES FOR A HORDE WAVE WALKING INTO THE ARENA ALREADY STANDING
	 * (`bKeptTheArena`), so the per-floor reset in `ApplyFloorRulesToPlayer` keeps the hunters a rule raised -- The
	 * Reaper, the Corrupted Stalker and the corrupted double -- with their clocks, as the arena's rather than the wave's.
	 * Set around that one call and false otherwise, because the reset's other callers (leaving a dungeon, and
	 * `StartPlay`'s second pass) can find `bKeptTheArena` left over from the last floor. Issue #3227.
	 */
	bool bNextWaveIntoTheSameArena = false;

	/** The seed, carved-as floor number and layout of the floor `BuildFloor` last carved; unset before any. */
	TOptional<FIntVector> BuiltArena;

	// ----------------------------------------------------------------------
	// What the floor's modifiers do to the player. Issue #41
	// ----------------------------------------------------------------------

	/**
	 * The modifiers a floor of this dungeon starts from, and their danger.
	 *
	 * `Cataclysm.DungeonModifiers` FIRST, WHEN IT NAMES AT LEAST ONE ROW, and the
	 * dungeon's own otherwise. The console variable exists so a modifier can be
	 * tried in `L_Dungeon` without starting an empire run, which is the only
	 * other way a dungeon gets any -- and the owner's playtests never start one.
	 * The floor rules then treat a typed list exactly as they treat a drawn one,
	 * so a Volatile dungeon still re-draws.
	 *
	 * @param OutScore the sum of their danger scores, for the enemy score model
	 */
	TArray<FName> ChooseModifiers(float& OutScore) const;

	/**
	 * Puts what the floor's modifiers do on one character and works its stats
	 * out again. Starvation and Dehydration, today.
	 *
	 * TAKES THE TWO COMPONENTS RATHER THAN A PAWN, so a test can hand it a
	 * character built by hand: a test world has no player controller and so no
	 * player to find. `ApplyFloorRulesToPlayer` is the finding.
	 *
	 * @return whether the character's stats were worked out again
	 */
	bool ApplyFloorRulesTo(class UCataclysmAbilitySystemComponent* AbilitySystem,
						   class UCataclysmEquipmentComponent* Equipment) const;

	/**
	 * The empire upgrade tree's player nodes, worked out for the dungeon and the floor being walked: what
	 * `ApplyFloorRulesTo` puts on the character. Issue #2741 slice 5a.
	 *
	 * EMPTY WITH NO RUN OR NO DUNGEON BOUND, which is the sandbox and the moment after `LeaveEmpireDungeon`, so the
	 * nodes act inside a dungeon of the empire and nowhere else. Worked out at every floor, because three of them grow
	 * with the floor (Dungeon Expertise, Manifest Wealth) or with what the floor carries.
	 */
	TMap<FName, TArray<FCataclysmStatModifier>> EmpireTreeStatModifiersHere() const;

	/** What the bought player nodes add up to: the test seam's figures when set, else the tree the game instance holds
	 *  for the character playing (`UCataclysmGameInstance::EmpireTreePlayerBonusesFor`). */
	FCataclysmEmpireTreePlayerBonuses EmpireTreePlayerBonusesHere() const;

	/**
	 * The empire upgrade tree's drop chances for a kill on the floor being walked (`UCataclysmEmpireTree::
	 * DropRulesFor`). Issue #2741 slice 5b. None with no run or no dungeon bound, as `EmpireTreeStatModifiersHere` gives
	 * none: the drop rules act inside a dungeon of the empire and nowhere else.
	 */
	FCataclysmEmpireTreeDropRules EmpireTreeDropRulesHere() const;

	/**
	 * The state of the dungeon and the floor being walked that the empire tree's nodes read: what the stat lines, the
	 * drop rules and the clear's pay above are all worked out from. Its modifier list is the floor's less the row an
	 * arena's room carries of itself (`FCataclysmFloorBrief::ModifiersTheRunRolled`, ruled 2026-12-10), so the Death
	 * arena's Necrotic Ground is not an active modifier. An empty state with no run or no dungeon.
	 */
	FCataclysmEmpireTreeDungeonState EmpireTreeDungeonStateHere() const;

	/**
	 * The same, for a kill in this world: the dungeon game mode found as `InWorld` finds it, or none in a world without
	 * one. What `ACataclysmEnemyCharacter::HandleDeath` asks. Issue #2741 slice 5b.
	 */
	static FCataclysmEmpireTreeDropRules EmpireTreeDropRulesIn(UWorld* World);

	/**
	 * What the upgrades of the city the bound dungeon stands on give a kill here
	 * (`UCataclysmCityUpgradeRules::DungeonRewardsOf`). Issue #2781. NONE WITH NO RUN, NO DUNGEON BOUND, OR THE CITY
	 * FALLEN: a fallen city's upgrades pay nothing until it is reclaimed (X1, a judgement of 2026-11-20 -- the design
	 * document says nothing of a fallen city's upgrades, and Fiscal Policy and The Cartographer's Blessing count
	 * standing cities only).
	 */
	FCataclysmCityDungeonRewards CityRewardsHere() const;

	/** The same, for a kill in this world: what `ACataclysmEnemyCharacter::HandleDeath` asks. Issue #2781. */
	static FCataclysmCityDungeonRewards CityRewardsIn(UWorld* World);

	/**
	 * What a kill here is multiplied by for the gap between the walked dungeon's score and the player's (`FCataclysmPower
	 * GapRule`). Issue #2824, slice c. The dungeon's is the floor panel's: `UCataclysmEnemyScore::DungeonScoreFor` of
	 * this floor at this world's difficulty tier; the player's is `UCataclysmPowerScore::LiveScoreOf` the first player
	 * controller's pawn. NOTHING (both 1) WITH NO DUNGEON BOUND OR NOBODY PLAYING, so a kill in the sandbox, or in a
	 * test world with no player, pays what it did.
	 */
	FCataclysmPowerGapRewards PowerGapRewardsHere() const;

	/** The same, for a kill in this world: what `ACataclysmEnemyCharacter::HandleDeath` asks. Issue #2824. */
	static FCataclysmPowerGapRewards PowerGapRewardsIn(UWorld* World);

	// ----------------------------------------------------------------------
	// What the empire tree's nodes of 2027-01-01 do on a floor. The owner, 2027-01-01: "Let's be a bit creative here so the
	// passive tree isn't just super repetitive". Defined in `Dungeon/CataclysmTreeOnTheFloor.cpp`; the sums they read are
	// `UCataclysmEmpireTree`'s.
	// ----------------------------------------------------------------------

	/** What the bought player nodes add up to inside a dungeon of the empire; nothing with none bound, as every player node
	 *  acts in such a dungeon and nowhere else. */
	FCataclysmEmpireTreePlayerBonuses EmpireTreeOnThisFloor() const;

	/** What this floor's enemies are multiplied by: the tree's share and the city's upgrade, added
	 *  (`UCataclysmEmpireTree::EnemiesTimesFor`). One with no dungeon bound. */
	float EnemiesTimesHere() const;

	/** What the health of an enemy made on this floor is multiplied by: one less the city's upgrade. A fallen city's
	 *  upgrades do nothing. One with no dungeon bound. */
	float EnemyHealthTimesHere() const;

	/** What a boss of this floor pays, in times what it would: all of it, gold included, by The High Roller, and its items
	 *  once more by The Collector's Decree on the dungeon's last boss. One and one for any other enemy. */
	struct FBossPay
	{
		int32 Times = 1;
		int32 ItemsTimes = 1;
	};

	/**
	 * What this enemy pays as a boss. THE HIGH ROLLER: every enemy of the rank Boss, drawn once, as it dies, from the
	 * floor's seed and its turn among the floor's bosses, and kept on the enemy, so its drops and its guaranteed items
	 * follow one draw; one line on the screen says which it was. NOT THE CATACLYSM BOSS'S OWN RANK, whose piece the owner
	 * ruled "always" drops (issue #2853). THE COLLECTOR'S DECREE: the boss the dungeon's last floor ends with.
	 */
	FBossPay BossPayOf(ACataclysmEnemyCharacter& Enemy);

	/** The same for a kill in this world; one and one without a dungeon game mode. */
	static FBossPay BossPayIn(UWorld* World, ACataclysmEnemyCharacter& Enemy);

	/** What an enemy carrying so many modifiers gives experience for, in times its own: Quality over Quantity's share and
	 *  Lessons of War's for each modifier (`UCataclysmEmpireTree::EnemyExperienceTimes`). One outside a dungeon of the
	 *  empire. */
	static float EnemyExperienceTimesIn(UWorld* World, int32 ModifiersCarried);

	/** Drops Marked Prey's items where `Enemy` fell, when it is the floor's marked one and its death pays. */
	static int32 DropTheMarkedPreysItemsIn(UWorld* World, const ACataclysmEnemyCharacter& Enemy, float MagicFind,
										   float LootQuantity);

	/** Mixed with the floor plan's seed: The High Roller's draw, which enemy is Marked Prey and what it drops, Clean
	 *  Sweep's item, and Endless Ranks' chance. */
	static constexpr int32 HighRollerSalt = 0x68696768;
	static constexpr int32 MarkedPreySalt = 0x70726579;
	static constexpr int32 MarkedPreyModifiersSalt = 0x6D700000;
	static constexpr int32 MarkedPreyDropsSalt = 0x70726F70;
	static constexpr int32 CleanSweepSalt = 0x73776570;
	static constexpr int32 EndlessRanksSalt = 0x72616E6B;

	/** Marked Prey's rung: Legendary. */
	static constexpr int32 MarkedPreyRung = 2;

	/** The floor's marked enemy while it stands; null when there is none. */
	ACataclysmEnemyCharacter* MarkedPreyNow() const;

	/** Whether the floor map shows the stairs from the first second: Surveyor's Map. */
	bool TheTreeShowsTheStairs() const { return bTreeShowsTheStairs; }

	/** Whether the floor map shows the enemies still standing: Clean Sweep, once its share of the floor is dead. */
	bool CleanSweepShowsTheRest() const { return bCleanSweepShowsTheRest; }

	/** The floor's enemies still standing, which Clean Sweep marks. */
	TArray<const ACataclysmEnemyCharacter*> FloorEnemiesStanding() const;

	/** The floors of this dungeon left within `UCataclysmEmpireTree::DoubleTimeSeconds`. */
	int32 QuickFloorsSoFar() const { return QuickFloors; }

	/**
	 * Whether this dead enemy is to rise again one rank higher: ENDLESS RANKS. Drawn once for each enemy the player or
	 * anything of theirs kills, and kept on the enemy, so every rule that asks hears the same. Never a boss, one that pays
	 * nothing, one a rule raised or one that has risen already.
	 */
	bool RisesAgain(const struct FCataclysmDeathNotice& Notice);
	static bool RisesAgainIn(UWorld* World, const struct FCataclysmDeathNotice& Notice);

	/** Stands every enemy waiting to rise up at once, for a test, which runs no timers. Answers how many. */
	int32 StandTheWaitingUpForTests();

	/** How many of the floor's dead are still to rise, which the floor is not cleared without. */
	int32 WaitingToRise() const { return EndlessRisers.Num(); }

	/** How many of them were in the Horde wave that is counted now (`CurrentWave`), which is not cleared without them. */
	int32 WaitingToRiseInTheWave() const;

	/** How long an enemy lies before it gets up, and how long it takes, in seconds. It never begins before its fall is
	 *  over. */
	static constexpr float LiesBeforeItRisesSeconds = 1.5f;
	static constexpr float GetsUpSeconds = 0.9f;

private:
	/** At each floor's start, before anything is placed, and after everything stands. */
	void BeginTheTreesFloor();
	void TheTreesFloorStands(int32 Arriving);

	/** Chooses the floor's Marked Prey from its seed and raises it when it has to. */
	void ChooseTheMarkedPrey();

	/** Clean Sweep: what the map shows, each beat, and its item when the last enemy is dead. */
	void StepCleanSweep();
	void PayTheCleanSweep(int32 LeftStanding);

	/** Double Time: counts the floor being left when it is left in time, and says so once the next one stands. */
	bool CountAQuickFloor();
	void SayTheQuickFloors() const;

	/** Endless Ranks: lays the dead one down to rise, and stands it up. */
	void NoteDeathForEndlessRanks(const struct FCataclysmDeathNotice& Notice);
	void BeginToGetUp(int32 Id, bool bMayWait);
	void StandItUp(int32 Id);

	/** One line on the screen of whoever is playing. */
	void SayToThePlayer(const FString& Line) const;

	/** The file's own answers about a creature, for `CataclysmTreeOnTheFloor.cpp`. */
	static ECataclysmDungeonCreature KindOfCreature(const ACataclysmEnemyCharacter* Creature);
	static bool MayHoldAPart(const ACataclysmEnemyCharacter* Creature);

	bool bTreeShowsTheStairs = false;
	float CleanSweepShareHere = 0.0f;
	bool bCleanSweepShowsTheRest = false;
	bool bCleanSweepPaid = false;
	int32 CleanSweepStartedWith = 0;
	TOptional<FVector> LastFloorDeathAt;
	int32 BossesDrawnThisFloor = 0;
	int32 QuickFloors = 0;
	int32 EndlessRanksAsked = 0;

	struct FEndlessRiser
	{
		int32 Id = 0;
		TWeakObjectPtr<ACataclysmEnemyCharacter> Fallen;
		ECataclysmDungeonCreature Kind;
		int32 Rung = 0;
		FVector Where = FVector::ZeroVector;
		float Yaw = 0.0f;
		int32 FloorSection = INDEX_NONE;
		float SightRadiusMultiplier = 1.0f;
		bool bFromAHollowsWave = false;
	};
	TArray<FEndlessRiser> EndlessRisers;
	int32 EndlessRisersNamed = 0;

	/** What the floor's or wave's density asked for when it was populated, for the one line that says it had no room. */
	int32 LastPopulationWanted = 0;

public:

	/**
	 * The two scores `PowerGapRewardsHere` and `FloorScoreLineHere` both read, from this one place so the factor a kill
	 * pays is the factor the panel shows: the walked floor's Dungeon Score, the player's live Power Score (`INDEX_NONE`
	 * with nobody playing) and this world's difficulty tier. False, the outputs unchanged, with no dungeon bound.
	 */
	bool GapScoresHere(int32& OutDungeonScore, int32& OutPlayerScore, int32& OutDifficultyTier) const;

	/**
	 * The floor panel's first line while an empire dungeon is walked: "Dungeon Score 2,009; your Power Score 1,100." and
	 * what a kill here pays for the gap between them, "Rewards: experience 5%, loot 25%.". Empty with no dungeon bound.
	 * Issue #2824, slices a and c.
	 */
	FString FloorScoreLineHere() const;

	/**
	 * What the empire upgrade tree pays at the clear of the bound dungeon, worked out now (`UCataclysmEmpireTree::
	 * ClearPayFor`). Issue #2741 slice 6b. ASKED BEFORE `UCataclysmEmpireRun::ClearDungeon`, which takes the dungeon
	 * and its floors off the map. Nothing with no run or no dungeon bound.
	 */
	FCataclysmEmpireTreeClearPay EmpireTreeClearPayHere() const;

	/** Puts the tree's pay at a clear into the balance of the character playing, and raises the saves a gold pickup
	 *  raises. Issue #2741 slice 6b. Nothing for a pay of none. */
	void PayTheTreesClearGold(const FCataclysmEmpireTreeClearPay& Pay);

	/** The gold this walk's kills dropped, and the gold picked up in it (Cleanup Crew, slice 6b B3). Saved in the walk
	 *  record; set to 0 as a walk begins. */
	int64 GoldDroppedThisWalk = 0;
	int64 GoldPickedUpThisWalk = 0;

	/** Counts gold put on the floor, or picked up, in this world's dungeon walk; nothing in a world without one. */
	static void NoteGoldDroppedIn(UWorld* World, int64 Gold);
	static void NoteGoldPickedUpIn(UWorld* World, int64 Gold);

	/**
	 * The player bonuses to use when there is no game instance to ask, for the reason `SetEmpireRunForTests` gives: a
	 * world built by `UWorld::CreateWorld` has no game instance of this project's class, so without this every test of
	 * the tree on a floor would be a test of the case with no tree. Issue #2741 slice 5a.
	 */
	void SetEmpireTreePlayerBonusesForTests(const FCataclysmEmpireTreePlayerBonuses& Bonuses)
	{
		EmpireTreePlayerBonusesForTests = Bonuses;
	}

	/** See `SetEmpireTreePlayerBonusesForTests`. Unset in a running game, always. */
	TOptional<FCataclysmEmpireTreePlayerBonuses> EmpireTreePlayerBonusesForTests;

	/**
	 * The same for the first player's character, then the floor panel, then one
	 * line in the log saying what the floor carries.
	 *
	 * CALLED WHENEVER THE FLOOR CHANGES -- at the end of `GoToFloor`, after
	 * `StartPlay` has a pawn to find, and after `LeaveEmpireDungeon` has emptied
	 * the brief -- so the rules follow the floor being stood on and never the one
	 * before it. A Horde dungeon's waves are its floors, so each wave applies
	 * them again.
	 *
	 * AND FIRST IT DESTROYS EVERY GROUND ZONE THE FLOOR'S RULES PLACED, with or
	 * without a player. Issue #1925. A Horde dungeon's waves share one arena,
	 * which `GoToFloor` does not clear, so without this each rule's zones would
	 * stay on the next wave with no rule acting for them.
	 */
	void ApplyFloorRulesToPlayer();

	// ----------------------------------------------------------------------
	// Putting creatures on it
	// ----------------------------------------------------------------------

	/**
	 * Puts creatures on the floor that has been built, removing any left from
	 * the floor before.
	 *
	 * SEPARATE FROM `BuildFloor` RATHER THAN PART OF IT, so that a test which
	 * only wants to check the geometry does not pay for sixty spawned characters,
	 * and so that walking an empty floor is one call rather than a setting. The
	 * sandbox's creature spawners are split from its `StartPlay` for the same
	 * reason and say so.
	 *
	 * REMOVING THE OLD ONES IS NOT TIDINESS. Going down the stairs replaces the
	 * floor in the same actor, and creatures from the floor before would be left
	 * standing in mid-air, or inside the new floor's rock, still hunting the
	 * player.
	 *
	 * A WAVE THAT WALKS IN IS NOT ALL PUT DOWN HERE. Issue #1544. This decides
	 * every creature of the wave and puts the first `WaveCreaturesPerFrame` of
	 * them on the floor; `Tick` puts down the rest, the same number a frame, and
	 * `CreaturesStillArriving` says how many are still to come.
	 *
	 * @return how many this call put on the floor: every creature of an ordinary
	 *         floor, or the first few of a wave that walks in
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	int32 PopulateFloor();

	/** Removes every creature this game mode put on the floor. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	void ClearFloorEnemies();

	/** Every creature standing on the current floor, in the order placed. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TArray<TObjectPtr<ACataclysmEnemyCharacter>> FloorEnemies;

	/**
	 * Give one creature on this floor the Field Medic role, if the floor
	 * carries that rule and nothing living has it yet.
	 *
	 * WHAT THE ROW ASKS FOR. `War_Field_Medic`: "An elite 'Medic' enemy is
	 * present on each floor. It does not attack, but constantly heals all
	 * other enemies in a large radius." Issue #1648. The half it does not
	 * attack is issue #1680 and is not built.
	 *
	 * CALLED WHEN A FLOOR'S CREATURES ARE ALL DOWN, from both routes: after
	 * the loop that puts an ordinary floor down at once, and when an arriving
	 * wave's last creature lands. Rarity is decided inside
	 * `SpawnPlacedCreature`, so there is nothing to compare until then.
	 *
	 * THE RAREST CREATURE ON THE FLOOR, AND THE FIRST OF THEM ON A TIE, which
	 * is the nearest thing to "elite" the game can say today. Deterministic
	 * on purpose: the same floor chooses the same creature.
	 *
	 * ONE LIVING MEDIC AT A TIME, asked by looking rather than remembered in a
	 * flag, so there is no per-floor state to reset wrongly. A medic that is
	 * killed and cleaned up leaves the floor without one, which is the point
	 * of the rule; on a Horde floor a later wave may then bring another.
	 *
	 * PUBLIC SO A TEST CAN DRIVE THE REAL THING RATHER THAN A COPY OF ITS
	 * RULE. `FloorEnemies` above and `FloorBrief` are public for the same
	 * reason: a test that had to build a whole dungeon to reach this would
	 * not get written, and a pure helper tested on its own would not prove
	 * that anything calls it.
	 */
	void ChooseTheFloorsMedic();

	/**
	 * March of Progress' Commander, chosen as the floor is populated. Issues #1820, #41.
	 *
	 * THE HIGHEST RUNG, TIES TO THE FIRST PLACED, WHICH IS THE MEDIC'S RULE ABOVE AND FOR
	 * ITS REASON: a strictly-greater comparison means the choice does not depend on how
	 * the list happens to be ordered beyond the order the population pass placed them in.
	 * Called from the same two places that one is, for the same reason -- a wave that is
	 * still arriving may yet bring a creature of a higher rung.
	 *
	 * NOTHING ON THE CHOSEN CREATURE CHANGES, WHICH IS WHERE IT DIFFERS FROM THE MEDIC.
	 * That one writes a flag the creature acts on; this rule only needs to know which
	 * creature it is, and the Commander gameplay tag could not carry it: that tag means
	 * "buffed by a commander" rather than "is a commander", which is what
	 * `ACataclysmEnemyCharacter::CommanderMultiplier` does with it. Issue #1997 is what a
	 * player would need in order to see which creature it is.
	 *
	 * ONE COMMANDER AT A TIME AND ONE PAYMENT A FLOOR. It returns early while one is
	 * alive, and again once the player has killed this floor's, so a Horde dungeon's next
	 * wave cannot be paid for a second Commander on a floor already paid for.
	 * `PopulateFloor` forgets both before it places anything.
	 *
	 * PUBLIC FOR THE REASON THE MEDIC'S CHOOSER IS: a test that had to build a whole
	 * dungeon to reach this would not get written, and a pure helper tested on its own
	 * would not prove that anything calls it.
	 */
	void ChooseTheFloorsCommander();

	/**
	 * Plague Harbingers chooses this floor's or wave's Harbingers, from `CurrentWave` once all
	 * of it is placed, where `ChooseTheFloorsCommander` is called and for its reason: no
	 * creature can be ruled out as the floor's boss until it has drawn its rung. Issues #1820
	 * and #41.
	 */
	void ChooseThePlagueHarbingers();

	/**
	 * Which creature is this floor's Commander, or null when the floor has none.
	 *
	 * DEFINED IN THE CPP AND NOT HERE, because `ACataclysmEnemyCharacter` is only
	 * forward-declared at the top of this header. `TWeakObjectPtr::Get` casts to the
	 * pointed-at type, and doing that on an incomplete type is not worth relying on.
	 */
	ACataclysmEnemyCharacter* TheFloorsCommander() const;

	/**
	 * Whether this creature is this floor's Commander and still alive. Issue #1997.
	 *
	 * FALSE FOR ONE THAT HAS DIED, and not by asking the weak pointer: a killed creature
	 * keeps a valid weak pointer until its body is removed, so the floor's own
	 * `bMarchOfProgressCommanderSlain` and the creature's dead mark are asked as well.
	 * Ruled under the project owner's delegation: the hover panel names a living
	 * Commander only.
	 */
	bool IsTheFloorsCommander(const AActor* Creature) const;

	/**
	 * The same, found in a world rather than asked of a game mode in hand. Read by
	 * `ACataclysmHUD::DrawCreaturePanel`.
	 *
	 * **NOTHING IN AN AUTOMATION RUN CAN MAKE THIS ANSWER TRUE**, for the reason
	 * `JudgmentZonesMagicFindIn` gives: it finds the game mode through
	 * `UWorld::GetAuthGameMode`, and a world built for a test has none. So the member
	 * above and `UCataclysmCreaturePanel::LinesUnderTheHealthBar` are tested, and this hop
	 * is held by a Python check that reads the heads-up display's code.
	 */
	static bool IsTheFloorsCommanderIn(const UObject* WorldContext, const AActor* Creature);

	/** How many commanders the player has killed in this run. */
	int32 CommandersKilledThisRun() const { return MarchOfProgressCommandersKilled; }

	// ----------------------------------------------------------------------
	// Waves, for a Horde dungeon. Issue #1467
	//
	// THE PROJECT OWNER'S RULES, 2026-09-07, VERBATIM: "They should walk in, and
	// the next wave should spawn when there is only 10% or less of the previous
	// wave remaining. In horde dungeons, enemies should also get a much larger
	// aggro range, so they all always run towards the player. Horde dungeons are
	// basically arenas, they should be one big open space with all of the
	// enemies spawning around the outside and rushing you."
	//
	// A HORDE DUNGEON IS ONE ARENA AND ITS FLOOR COUNT IS ITS WAVE COUNT.
	// Going down a floor is the next wave arriving rather than a new space, so
	// nothing here changes the floor count, the day cost or what the dungeon is
	// worth. `FCataclysmFloorBrief::bSameArenaAsLastFloor` is the seam that says
	// so and this is what spends it.
	// ----------------------------------------------------------------------

	/**
	 * The creatures of the wave that arrived most recently, in the order placed.
	 *
	 * A SUBSET OF `FloorEnemies` AND NOT A REPLACEMENT FOR IT. Survivors of
	 * earlier waves stay in the arena and are still fought; they are still in
	 * `FloorEnemies` and are no longer in this. What decides when the next wave
	 * arrives is how much of THIS wave is left, which is what the owner's rule
	 * says -- "10% or less of the previous wave remaining" is about one wave and
	 * not about everything standing.
	 *
	 * EMPTY IN AN ORDINARY DUNGEON, whose floors hold no waves at all.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TArray<TObjectPtr<ACataclysmEnemyCharacter>> CurrentWave;

	/**
	 * How many creatures the current wave has put on the floor.
	 *
	 * IT GROWS WHILE THE WAVE ARRIVES AND STOPS WHEN ALL OF IT HAS. Issue #1544
	 * puts a wave down a few creatures a frame, and `ShouldTheNextWaveArrive`
	 * does not judge a wave until `CreaturesStillArriving` is zero, so the rule
	 * this is the denominator of only ever reads the finished count.
	 *
	 * RECORDED RATHER THAN COUNTED FROM `CurrentWave`, because that array is
	 * what is still standing and this is the denominator. Ten percent of "the
	 * previous wave" is ten percent of what it arrived with, not ten percent of
	 * what is left of it, which would be a threshold that fell as the player
	 * killed and could never be reached.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	int32 WaveSpawned = 0;

	/**
	 * How many waves have arrived in this arena, counted from the first.
	 *
	 * ZERO ON A FLOOR THAT IS NOT A WAVE, which is most floors in the game. An
	 * ordinary dungeon's creatures are not a wave, and counting them as one
	 * would make this figure mean two different things.
	 *
	 * FOR A TEST AND A LOG LINE. "The second wave arrived" is otherwise only
	 * visible as the floor number changing, which also changes for a dungeon
	 * that is not a Horde one.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	int32 WavesArrived = 0;

	/** How many of the current wave are still alive, or about to rise again by Endless Ranks. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	int32 WaveStillAlive() const;

	/**
	 * Whether the wave standing is finished, so the next one may arrive.
	 *
	 * FALSE ON A FLOOR THAT IS NOT A WAVE, so nothing an ordinary dungeon does
	 * can reach the wave machinery. False on a wave that put nothing on the
	 * floor, so an empty arena does not run every wave of the dungeon in one
	 * frame.
	 *
	 * **THE LAST WAVE OF A DUNGEON HAS TO BE CLEARED, NOT THINNED TO A TENTH.**
	 * Finishing it beats the dungeon, and its Gatekeeper is one of its
	 * creatures, so a tenth remaining would let a player win with the boss still
	 * standing. See the reasoning in the `.cpp`.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	bool ShouldTheNextWaveArrive() const;

	/**
	 * Brings the next wave in when the one standing is down to a tenth.
	 *
	 * CALLED FROM `Tick` AND FROM NOTHING ELSE IN THE GAME. It is public so a
	 * test can call the same function the tick calls rather than a private
	 * helper written for the test, but the tick is what drives it in play.
	 *
	 * THE NEXT WAVE IS THE NEXT FLOOR, so this goes through `GoDownOneFloor`
	 * exactly as the stairs do. That is what makes a wave cost a day and what
	 * makes the last wave finish the dungeon, without either rule being written
	 * down twice.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	void BringTheNextWaveIn();

	/**
	 * How often the wave is looked at, in seconds.
	 *
	 * NOT EVERY FRAME, because the answer cannot change faster than the player
	 * can kill and the count walks the whole wave -- up to 350 creatures on an
	 * arena floor. A quarter of a second is faster than a player notices and is
	 * a fortieth of the work of doing it at 120 frames a second.
	 */
	static constexpr float SecondsBetweenWaveChecks = 0.25f;

	/**
	 * The most time one beat may count for the floor rules, in seconds. Issue #1613, a judgement ruled 2026-10-28:
	 * engines clamp a frame's time for the same reason, so a load or a breakpoint does not deal thirty seconds of a
	 * floor rule in one beat. One second keeps every rule exact down to one frame a second.
	 */
	static constexpr float LongestBeatSeconds = 1.0f;

	/**
	 * How many of an arriving wave's creatures are put on the floor in one frame.
	 *
	 * WHAT WAS WRONG, ISSUE #1544. A wave put every one of its creatures on the
	 * floor in the frame it arrived. In the project owner's Horde session on
	 * 2026-09-10 that was 139 creatures in one frame, in each of four waves, and
	 * in the two waves that arrived during play rather than when play began, the
	 * spawning alone took 176 ms and 163 ms of that frame by the log's own
	 * timestamps: about 1.2 ms a creature. It also possessed every creature in
	 * one frame, which is what lined up their thinking.
	 * `ACataclysmEnemyController::FirstThinkDelaySeconds` is the direct fix for
	 * that, and this is the other half.
	 *
	 * FOUR, AND IT IS A JUDGEMENT. At about 1.2 ms a creature, four adds about
	 * 5 ms to each frame while a wave arrives, against 16.7 ms for a whole frame
	 * at 60 frames a second, and a wave of 139 takes 35 frames: a little under
	 * 0.6 seconds at 60 frames a second. Eight would halve the time and double
	 * the cost per frame. The design does not say how fast a wave appears, and a
	 * wave forms around the outside of an arena up to 271 metres across, so the
	 * player sees it come in from the edges either way.
	 *
	 * HOW MANY ARRIVE AND WHERE ARE UNCHANGED. The population pass decides every
	 * creature and its cell when the wave begins, exactly as before, and this
	 * decides only which frame each one appears in.
	 *
	 * ONLY A WAVE THAT WALKS IN. An ordinary floor's creatures are put down while
	 * the floor is built, all at once, as they always were.
	 */
	static constexpr int32 WaveCreaturesPerFrame = 4;

	/**
	 * How many of the current wave's creatures have still to arrive.
	 *
	 * ZERO ONCE THE WHOLE WAVE IS ON THE FLOOR, and always zero on a floor whose
	 * creatures are not a wave that walks in. Read by tests, and by
	 * `ShouldTheNextWaveArrive`, which will not judge a wave until all of it has
	 * arrived.
	 */
	int32 CreaturesStillArriving() const { return WaveStillToArrive.Num(); }

	/**
	 * The arriving wave as the population pass decided it, every placement in order, the ones that have arrived
	 * included. Kept so a load can queue only the part of the wave that had not arrived when it was saved
	 * (`RestoreFloorRuleState`). Issue #3213. Empty on a floor whose creatures are not a wave that walks in.
	 */
	const TArray<FCataclysmEnemyPlacement>& WaveAsPopulatedNow() const { return WaveAsPopulated; }

	/** How many of the arriving wave's placements have been tried (`WavePlacementsTried`). For a save, and tests. */
	int32 WavePlacementsTaken() const { return WavePlacementsTried; }

	/**
	 * What the last load found the rebuilt wave holding before it was trimmed to the saved wave's progress: how many of
	 * its placements the rebuild had tried, and how many it had queued. INDEX_NONE when no load has trimmed a wave. For
	 * a test and the load's log line. Issue #3213.
	 */
	int32 WaveTriedByTheRebuildAtTheLoad = INDEX_NONE;
	int32 WaveQueuedByTheRebuildAtTheLoad = INDEX_NONE;

	/**
	 * A HORDE WAVE ARRIVES IN GROUPS, RELEASED BY HOW FAST THE PLAYER KILLS. Issue #2992. The owner's playtest ruling of
	 * 2026-11-28, "make each wave more of a trickle in instead of all at once", and the owner's request the same day,
	 * verbatim: "Is there a way to make the horde spawning adaptive? For instance, if you just murder everything on
	 * screen in 1 second it spawns them faster? And on the other hand, if it's taking you 5-10 seconds to clear some
	 * enemies it slows? That would be amazing". The figures are the coordinating session's judgements, one constant
	 * each, for the owner to tune after playing:
	 * - the wave is split into `WaveGroupsPerWave` groups, in the population pass's order; the first arrives as the wave
	 *   begins;
	 * - the next is released when at least `WaveGroupMinGapSeconds` have passed since the last AND the current wave's
	 *   creatures still alive are at or below `WaveAliveCapGroups` groups' worth; or, whatever is alive, once
	 *   `WaveGroupMaxGapSeconds` have passed, so a wave cannot stall;
	 * - a released group is still put down at most `WaveCreaturesPerFrame` a frame.
	 * `ShouldTheNextWaveArrive` judges a wave only once all of it has arrived, as before.
	 */
	static constexpr int32 WaveGroupsPerWave = 10;
	static constexpr float WaveGroupMinGapSeconds = 1.0f;
	static constexpr float WaveGroupMaxGapSeconds = 8.0f;
	static constexpr int32 WaveAliveCapGroups = 2;

	/** How many of the current wave's groups have been released, and how many creatures a group holds. For tests. */
	int32 WaveGroupsReleased() const { return WaveGroupsReleasedCount; }
	int32 WaveGroupSize() const { return WaveGroupSizeNow; }

	/**
	 * Which character class stands in for one of the designed creatures.
	 *
	 * THE ONE PLACE THE TWO HALVES MEET. `FCataclysmFloorPopulator` names
	 * creatures with a plain enum so that it stays free of actor classes and can
	 * be swept in a headless test; this turns a name into something spawnable.
	 *
	 * STATIC AND PUBLIC so a test can check that every creature the populator can
	 * name has a class, which is the failure this would otherwise have: a new
	 * creature added to the enum, forgotten here, and silently never spawned.
	 *
	 * @return null for a creature with no class, which nothing should produce
	 */
	static TSubclassOf<ACataclysmEnemyCharacter> ClassFor(ECataclysmDungeonCreature Creature);

	/**
	 * The class a creature of this kind is at that rung: from the Boss rung on an Abyssal Warden is the Demonic floors' boss
	 * and a Centurion is War's Champion, and everything else is the class of its kind. Asked where a creature is placed and
	 * where a saved one is put back, so a record needs no field that says which it was. 2026-12-23.
	 */
	static TSubclassOf<ACataclysmEnemyCharacter> ClassAtRung(TSubclassOf<ACataclysmEnemyCharacter> Kind, int32 Rung);

	/**
	 * `ClassAtRung` for a creature of the dungeon being walked: a Gatekeeper at the Boss rung is the Watcher in a dungeon the
	 * Void sent, not on a Cataclysm Boss's own floor, whose boss `CataclysmBossClassFor` names; and on the last floor of an
	 * Abomination lair it is the Cursed Abomination. 2026-12-23 and 2027-01-01.
	 */
	TSubclassOf<ACataclysmEnemyCharacter> ClassAtRungHere(TSubclassOf<ACataclysmEnemyCharacter> Kind, int32 Rung) const;

	/**
	 * ONE PULL AT A TIME, an Angler's or a Nailer's chains: whether one may begin now, and that one has begun, which keeps
	 * every other from beginning for `Seconds`. `ACataclysmAnglerCharacter`, 2026-12-23; `ACataclysmNailerCharacter`.
	 */
	bool APullMayBegin() const;
	void NoteAPull(float Seconds);
	double NoPullBeforeSeconds = 0.0;

	// ----------------------------------------------------------------------
	// The stairs down
	// ----------------------------------------------------------------------

	/**
	 * Puts the marker for the way down at the current floor's exit, and starts
	 * it watching for the player.
	 *
	 * ONE ACTOR FOR THE WHOLE DUNGEON, MOVED RATHER THAN REPLACED. Spawning a
	 * second and destroying the first on every floor is one more thing to destroy
	 * at the wrong moment, and the marker carries the binding that makes the
	 * stairs work.
	 *
	 * @return the marker, or null if it could not be placed
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	ACataclysmDungeonStairs* PlaceStairs();

	/**
	 * The way out and a Cataclysm's boss have one cell, the middle of its room: the Void Nexus stands there for its whole
	 * fight, and the other three begin there. So in those four rooms the steps are neither drawn nor solid until the boss is
	 * dead, and drawn but still not solid afterwards. On every other floor they are both. The Nexus's room alone until
	 * 2026-12-23. Asked when they are placed, when a Cataclysm's boss dies, and once a load has put the floor back. And the
	 * same on the Siege Commander's field, whose boss begins on their cell too (2027-01-01).
	 */
	void StandTheStairsClearOfTheBoss();

	/**
	 * Moves every drop within `StairwellDropClearanceCm` of the stairs straight out to `StairwellDropMovedToCm`, onto a
	 * floor cell, because the stairs take the player on contact: walking to pick it up would take them out of the dungeon
	 * with the loot still on the floor. For a cleared Horde arena's stairwell and for a Cataclysm's boss, which begins its
	 * fight on the way out. Issue #3205.
	 *
	 * @return how many were moved
	 */
	int32 MoveDropsOutOfTheStairsReach();

	/**
	 * When the player stands within the stairs' reach, the stairs ignore them until they have stepped off, because the
	 * stairs take the player on contact. For stairs that open where the player may be standing: a cleared Horde arena's and
	 * those under a Cataclysm's boss.
	 *
	 * @param Standing the player's pawn; the first player controller's when null
	 */
	void AskAPlayerOnTheStairsToStepOff(const APawn* Standing = nullptr);

	/**
	 * Told by a creature that has died, once everything it drops lies on the floor. When it is a Cataclysm's boss, what fell
	 * on the way out is moved out of its reach: its own loot falls after its death is announced, and the hoard before.
	 */
	static void NoteTheLootHasFallen(const class ACataclysmEnemyCharacter& Dead);

	/**
	 * The cell a cleared Horde arena's stairwell stands on: the floor cell nearest the plan's middle that
	 * `CellsTheFloorHolds` does not hold, ties to the lower row and then column. (INDEX_NONE, INDEX_NONE) when there
	 * is no floor or no such cell. Issue #3205.
	 */
	FIntPoint ClearedArenasStairwellCell() const;

	/**
	 * Puts the ordinary stairs on `ClearedArenasStairwellCell`, watching, when the last wave of a Horde dungeon from
	 * the empire map is cleared. Issue #3205, the owner, 2026-12-06: "Horde dungeons should get an exit stairwell in
	 * the middle and not automatically kick you out when the waves are killed so you can loot".
	 *
	 * BECAUSE THE STAIRS TAKE THE PLAYER ON CONTACT: a player already within their reach must step off first, and
	 * every drop near them is moved out (`MoveDropsOutOfTheStairsReach`).
	 * Taking them is `HandleStairsTaken`, so the clear, its rewards and its days come then, by the same call as before.
	 *
	 * @param Standing the player's pawn; the first player controller's when null, which is how play calls it. A
	 *        test has no player controller (`CataclysmTestWorld.h` says why), so it hands the pawn in, as
	 *        `GoToFloor` takes one.
	 * @return the stairs, or null if none could be placed
	 */
	ACataclysmDungeonStairs* OpenTheClearedArenasStairwell(const APawn* Standing = nullptr);

	/**
	 * Whether this floor is a Horde dungeon's last wave, cleared, with the stairwell out standing. Set by
	 * `BringTheNextWaveIn`, forgotten by `GoToFloor`, saved by `FloorRuleStateNow` and read back by
	 * `RestoreFloorRuleState`, so a load in a cleared arena does not send the last wave in again. Issue #3205.
	 */
	bool bHordeArenaCleared = false;

	/** A drop this close to the stairs, along the floor, is moved: the stairs' reach and a margin. */
	static constexpr float StairwellDropClearanceCm = 250.0f;

	/** How far from the stairs a moved drop is put: a metre past the stairs' reach. */
	static constexpr float StairwellDropMovedToCm = 300.0f;

	/** The way down, once `PlaceStairs` has run. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TObjectPtr<ACataclysmDungeonStairs> Stairs;

	/**
	 * Builds a floor, puts its creatures on it, moves the stairs to its exit and
	 * stands the player at its entrance.
	 *
	 * THE WHOLE FLOOR CHANGE IN ONE CALL, so that taking the stairs and beginning
	 * play do the same four things in the same order rather than two lists that
	 * can drift apart. Every step it calls is public and separately tested.
	 *
	 * IT ALSO TELLS THE SAVE WRITER. `UCataclysmSaveWriter::SetFloor` has existed
	 * since the save system was built and nothing ever called it, because nothing
	 * changed floors. It notes an `ECataclysmSaveTrigger::ChangedFloor`, so a
	 * floor change is now one of the moments the game saves itself.
	 *
	 * @param NewFloorNumber which floor, counted from 1. Below 1 is clamped.
	 * @param PawnToMove    who to stand at the new floor's entrance. Null means
	 *                      the pawn the first player controller is driving, which
	 *                      is what play passes.
	 *
	 *                      IT IS A PARAMETER SO A TEST CAN REACH THE STEP. An
	 *                      automation test world has no player controller, so a
	 *                      floor change that could only find the player through
	 *                      `GetFirstPlayerController` would leave the most
	 *                      player-visible thing about the stairs untested: a
	 *                      player who is not moved is left standing where the old
	 *                      floor's exit was, which on the new floor is as likely
	 *                      to be solid rock, or nothing at all, as ground.
	 *
	 * @return whether the floor was built
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	bool GoToFloor(int32 NewFloorNumber, APawn* PawnToMove = nullptr);

	/** The floor below the one being walked. See `GoToFloor`. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	bool GoDownOneFloor(APawn* PawnToMove = nullptr);

	/**
	 * How many floors down the player has gone since play began.
	 *
	 * KEPT SO A TEST CAN TELL A FLOOR CHANGE FROM A REBUILD. Building floor 2 by
	 * hand and walking down to floor 2 leave the world in the same state, and
	 * only one of them is the stairs working.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	int32 FloorsDescended = 0;

	/** What the stairs call when the player reaches them. */
	UFUNCTION()
	void HandleStairsTaken();

	/** The dungeon's name, so the save record does not say "Sandbox". */
	virtual FName RunFloorName() const override { return DungeonName; }

	/** Which floor of it. See `RunFloorName`. */
	virtual int32 RunFloorNumber() const override { return FloorNumber; }

	/**
	 * How long the dungeon is, and what kind it is. Read by Enemy Score.
	 *
	 * `ChooseTotalFloors` RATHER THAN `TotalFloors`, unlike `RunFloorNumber`
	 * above, and the asymmetry is deliberate. `RunFloorNumber` can return the
	 * raw setting because `GoToFloor` writes the walked floor back into it, so
	 * the setting is always current. Nothing writes the LENGTH back, and the
	 * stairs descend past it, so the raw setting can fall below the floor being
	 * walked. The two are read together to make a floor ratio, and a ratio above
	 * one is outside anything the Enemy Score model was fitted for.
	 */
	virtual int32 RunTotalFloors() const override { return ChooseTotalFloors(); }

	/** How many waves count as one floor: two in a Horde, one in every other dungeon. The owner's order of 2027-01-01. */
	virtual int32 RunWavesAFloor() const override;

	/** A floor or wave number as floors: waves 1 and 2 of a Horde are floor 1. For every rule that pays, scores or counts
	 *  by floors. */
	int32 FloorsDown(int32 FloorOrWave) const;

	/** How many stacks this floor or wave adds, for the rows that add some a floor
	 *  (`UCataclysmDungeonModifierEffects::StacksAFloor`). */
	int32 StacksAddedHere() const;

	/** True on a floor carrying `Chaos_Chaotic_Loot`. Issues #1820 and #41. */
	virtual bool DropsAreChaotic() const override;

	/** The floor's `FCataclysmFloorBrief::CommonEnemiesRaised`: Hunting Grounds' share, 0 outside a dungeon of the
	 *  empire. Every rank `RarityStepFor` rolls on this floor is drawn at it. */
	virtual float CommonEnemiesRaised() const override { return FloorBrief.CommonEnemiesRaised; }

	virtual ECataclysmDungeonType RunDungeonType() const override
	{
		return DungeonType;
	}

	/**
	 * What sub-type the run is walking. Read by Enemy Score.
	 *
	 * `ChooseSubType` RATHER THAN `DungeonSubType`, for the same reason
	 * `RunTotalFloors` above answers with `ChooseTotalFloors`: the console can
	 * move it, and this is read together with what the floor was built from.
	 * `UCataclysmEnemyScore::ScoreThisFloor` takes the sub-type from here and
	 * adds its weight to every creature on the floor, so a game mode that had
	 * carved a Horde arena and reported no sub-type would pay the wrong
	 * experience for everything standing in it. Issue #1502.
	 */
	virtual ECataclysmDungeonSubType RunDungeonSubType() const override
	{
		return ChooseSubType();
	}

	/**
	 * What the modifiers in force ON THIS FLOOR add to every creature's enemy
	 * score.
	 *
	 * **THE FLOOR'S AND NOT THE DUNGEON'S, SINCE 2026-09-07.** For every dungeon
	 * but a Volatile one they are the same number, because an ordinary dungeon's
	 * modifiers do not change as it is walked. A Volatile dungeon re-draws them
	 * on every floor -- "Dungeon modifiers change every floor" is the whole of
	 * what the design gives that sub-type -- so its creatures are worth a
	 * different amount on floor 2 than on floor 1. `DungeonModifierScore` above
	 * is still the dungeon's own. Issue #41.
	 *
	 * ZERO UNTIL A FLOOR HAS BEEN BUILT, which is the same answer this gave
	 * before any dungeon carried modifiers, and the right one: a game mode that
	 * has not built a floor is not standing in a dungeon.
	 */
	virtual float RunModifierScore() const override
	{
		return FloorBrief.ModifierScore;
	}

	/** The bound dungeon's run's `FCataclysmEmpireTreeBonuses::DungeonsStrongerByTierShare`; nought with none bound. */
	virtual float RunStrongerByTierShare() const override;

	/** The bound empire dungeon's ring, `DungeonCityTier`; an Outpost with none bound. Issue #2749's ring slice. */
	virtual ECataclysmCityTier RunCityTier() const override
	{
		return DungeonCityTier;
	}

	/**
	 * Gives one spawned creature the health, armour and attack damage its design
	 * calls for, rolls its rarity, and draws its modifiers.
	 *
	 * PUBLIC SO A TEST CAN GIVE ONE CREATURE ITS STATS THE WAY A FLOOR DOES.
	 * `SpawnPlacedCreature` spawns a creature and then calls this, and a test
	 * that could reach it only through a whole floor could not choose what the
	 * creature draws. Issue #1552 was a fault in the last step this takes: the
	 * draw came after every call that turns modifiers into stats.
	 * `Cataclysm.EnemyModifiers.AFloorCreatureThatDrawsShielderSpawnsWithItsShield`
	 * seeds the draw and then calls this. It was protected until then.
	 *
	 * THE SAME FIGURES THE SANDBOX USES, read from the same settings on
	 * `ACataclysmGameMode`, so a Brute in a dungeon and a Brute in the sandbox
	 * are the same creature. A second set of numbers here would be a second
	 * place for them to drift from the design model.
	 *
	 * THE IMP IS GIVEN NO ARMOUR ON PURPOSE. Its designed armour share is exactly
	 * zero and it is the only creature in the roster with none, so calling
	 * `SetArmour(0)` would look like a figure somebody chose. The sandbox's own
	 * Imp spawner says the same thing.
	 *
	 * AND, FIRST OF ALL, THE CATACLYSM THAT SENT THE DUNGEON, before its modifiers are drawn, because the draw reads
	 * it: `GiveTheDungeonsCataclysm`. Slice B3, 2026-11-25. With no dungeon bound, which is a test calling this on a
	 * bare game mode, nothing changes.
	 */
	void ApplyDesignedStats(ACataclysmEnemyCharacter* Enemy,
							ECataclysmDungeonCreature Creature,
							int32 FixedRung = -1) const;

	/**
	 * Raises a creature already on the floor to `Rung` at that rung's strength: its rung, and its starting health,
	 * attack damage and armour rebuilt for the new rung's score on this floor. The owner, 2026-12-17, "yes" to building
	 * a creature raised in place at its new rarity's strength. Used by every rule that raises a creature it did not just
	 * spawn: Those in the Dark, the Plaguebearer, Soul Chains' and Infernal Seals' bearers, Volatile Evolution and
	 * Blood-Forged Champions. Until then each called `SetRarityStep` alone, which multiplied the figures its OLD rung's
	 * score built by its new rung's ratio.
	 *
	 * REBUILT AS A RATIO, NOT REWRITTEN: each starting figure is multiplied by what the score builds at the new rung over
	 * what it builds at the old one. A creature the floor built at its rung ends on exactly the new rung's figures, and a
	 * figure a rule has multiplied since keeps that multiplier. A figure the score builds as nought at the old rung (an
	 * Imp's armour) is left as it is.
	 *
	 * ONLY THE RUNG WHEN THE SCORE CANNOT BUILD THE CREATURE -- a table missing, or a creature with no archetype row,
	 * which is a floor source or a test's plain creature -- which is what every one of these raises did before.
	 *
	 * IT REFILLS BOTH POOLS, as `SetRarityStep` does. A raise that can happen during a fight goes through
	 * `RaiseKeepingWhatTheFloorSet`, which puts each pool's share back afterwards, as the owner ruled the same day: a
	 * creature at 40% health stays at 40%.
	 */
	void RaiseAtItsNewRungsStrength(ACataclysmEnemyCharacter* Creature, int32 Rung) const;

	/**
	 * The modifiers a bearer raised at the start of a floor gains with its new rung: the Plaguebearer, Soul Chains'
	 * bearers and Infernal Seals' bearers, each after `RaiseAtItsNewRungsStrength`. The owner, 2026-12-17, "yes": they
	 * draw the new rung's modifiers as the dark floor, Volatile Evolution and Blood-Forged Champions already did. Until
	 * then these three were raised with no draw, so a Common raised to Elite carried none of an Elite's modifiers.
	 *
	 * FROM THE FLOOR'S SEED, as the floor's own placements and the dark floor's raise draw theirs (#2669): the floor
	 * plan's seed mixed with the bearer's place in `FloorEnemies` and `RaisedBearerModifiersSalt`, so the same dungeon
	 * seed gives the same bearer the same modifiers. A creature not in that list draws from its identity and the clock,
	 * as every creature made during play does. `DrawModifiersForRarity` draws only the shortfall, so a bearer that was
	 * not raised gains nothing.
	 */
	void DrawABearersNewModifiers(ACataclysmEnemyCharacter* Bearer) const;

	/** The seed `DrawABearersNewModifiers` draws a bearer's modifiers from: see there. Nought for one not on the floor's list. */
	int32 ABearersModifierSeed(const ACataclysmEnemyCharacter* Bearer) const;

	/**
	 * A creature raised to `Rung` during play, keeping what the floor had set on it. The three rules that can raise a
	 * creature during a fight call this: Volatile Evolution, Blood-Forged Champions and the Plaguebearer (a wave that
	 * finishes arriving chooses it then). In order: read its share of health and of energy shield;
	 * `RaiseAtItsNewRungsStrength`; `DrawModifiersForRarity(ModifierSeed)`; `PutTheHealthSharesBack`; put both shares
	 * back on the new maximums; then the Vengeful Wraith, Nothing Is Forgotten and Soul Harvest figures, which the raise
	 * wrote over. ONE PLACE, so the three cannot drift apart: until 2026-12-19 the Plaguebearer did only the raise and the
	 * draw, and refilled a hurt Common it raised (the owner's ruling of 2026-12-17: a creature at 40% stays at 40%).
	 *
	 * @param ModifierSeed     nought to draw from the creature's identity and the clock; a bearer passes
	 *                         `ABearersModifierSeed`.
	 * @param HealthShareKept  when set, the share of health it had and kept, one when it had no ability system.
	 * @param ShieldShareKept  the same for energy shield.
	 */
	void RaiseKeepingWhatTheFloorSet(ACataclysmEnemyCharacter* Creature, int32 Rung, int32 ModifierSeed,
									 float* HealthShareKept = nullptr, float* ShieldShareKept = nullptr);

	/**
	 * The attack damage of an Imp a creature calls on this floor, as `ApplyDesignedStats` builds an Imp's: the floor's
	 * enemy score for the Imp's archetype row at its own rung (`UCataclysmEnemyStrength::StartingFiguresFor`), and the
	 * fixed `ImpAttackDamage` when a table is missing. Before the rung's scale, which the creature applies itself.
	 * Issue #3040. The rung is not rolled and no modifiers are drawn: this gives the damage alone.
	 */
	virtual float CalledImpAttackDamage(const ACataclysmEnemyCharacter& Imp) const override;

	/**
	 * The health of an Imp a creature calls on this floor, from the same figures as `CalledImpAttackDamage`, and the
	 * fixed `ImpHealth` when a table is missing. Issue #3040; the owner, 2026-12-02: "Scale their health too."
	 */
	virtual float CalledImpHealth(const ACataclysmEnemyCharacter& Imp) const override;

	/**
	 * A creature another creature called during its fight joins the floor: on `FloorEnemies`, so every rule that reads the
	 * floor's list reaches it, and marked as raised, so it never holds a floor uncleared or its stairs shut, as a Plague
	 * Convergence's arrivals do not. Issue #3051, ruled by the coordinating session 2026-12-21. Its death's pay is the
	 * caller's to take away (`ACataclysmEnemyCharacter::bDiesUnpaid`). Asked by the Gatekeeper's Call the Damned.
	 *
	 * NOT WHAT PLACING A CREATURE DOES (`SpawnPlacedCreature`): no illusion, no modifier every creature of the floor
	 * holds, no raised rung and no floor section is given to it.
	 */
	void NoteACalledCreature(ACataclysmEnemyCharacter& Called);

	/**
	 * Makes one creature belong to the Cataclysm that sent the dungeon being walked: its `DamageType` becomes
	 * `FCataclysmDungeonFloorRules::CreatureDamageTypeFor(DungeonCataclysm)`, so its blows meet that Cataclysm's
	 * resistance, a player's "damage against" that Cataclysm reads it, and a draw of its modifiers made after this pools
	 * that Cataclysm's column and the Generic one (`UCataclysmEnemyModifiers::PoolFor`). Slice B3 of the Death and War
	 * plan, 2026-11-25; the owner accepted it on 2026-11-24 (Q16).
	 *
	 * NOTHING WHEN NOBODY SENT IT (`DungeonCataclysm` is `None`): a Fallen City, a floor with no empire dungeon behind
	 * it, every test that binds none. The creature keeps its class's own type, Demonic, as every creature did before.
	 *
	 * IT DRAWS NOTHING AND WRITES NOTHING ELSE, so it adds no draw to any stream and moves no figure: a creature's
	 * stats do not read its damage type. A Demonic dungeon's creatures come out exactly as they did.
	 *
	 * TWO CALLERS: `ApplyDesignedStats`, which every creature the floor places goes through (the population, a
	 * Horde wave, and every rule arrival placed through `SpawnPlacedCreature`); and `FCataclysmSaveApply::
	 * DungeonFloorInto`, for a creature a load puts back, whose record holds no damage type -- the bound dungeon's
	 * `Cataclysm` is saved, as `DungeonCityTier`'s ring is. Public for that second caller and for the tests.
	 *
	 * NOT THE OBJECTS A RULE STANDS ON A FLOOR (a Chorus's source, a Bloom, a Spire, a Heavenly Core and the others
	 * spawned directly), which never strike and keep their class's type; NOT THE CORRUPTED STALKER OR THE CORRUPTED
	 * DOUBLE, which are a player's build and not the Cataclysm's creatures, and deal their build's own type
	 * (`ACataclysmCorruptedStalkerCharacter::WearTheBuild`, `ACataclysmConsumptionDoubleCharacter::WearThePlayersBuild`).
	 * The Gatekeeper's called Imps take the Gatekeeper's own (`ACataclysmGatekeeperCharacter`). `docs/DECISIONS.md`,
	 * 2026-11-25, lists every spawn site.
	 */
	void GiveTheDungeonsCataclysm(ACataclysmEnemyCharacter* Enemy) const;

private:
	/**
	 * The lost-run half of `EndTheDungeonForADeath`, for a death in an arena of the Cataclysm boss dungeon (issue #3034)
	 * and, since issue #2693, for a death by the player's corrupted double in any dungeon.
	 * Reads the arena or floor died in (the floor being walked) and how many there were, marks the run lost
	 * (`UCataclysmEmpireRun::LoseTheRun`, which drops the walk's owed days), leaves the walk, says the play loop's line,
	 * and hands over to `UCataclysmGameInstance::BeginTheRunAfterALoss`, which begins the next run at the same tier.
	 * Answers true: the walk ended.
	 *
	 * A PLAYER THE DOUBLE KILLED IS CONSUMED, which takes the mark and the captured build off the character and leaves the
	 * residue on its worn items: only killing the double clears that. The owner's decision of 2026-11-02 (O1).
	 */
	bool LoseTheRunForADeath(UCataclysmEmpireRun& Run, int32 DiedInDungeon, bool bToTheDouble);

	/** See `LastDeathLostTheRun`. */
	bool bLastDeathLostTheRun = false;

	/**
	 * Seconds since the wave was last looked at.
	 *
	 * PRIVATE, unlike the wave state above, because it is bookkeeping for the
	 * tick and says nothing about the dungeon. A test drives
	 * `BringTheNextWaveIn` or ticks this actor rather than writing it. ONE
	 * READER SINCE 2026-11-24: `SecondsTowardTheNextBeat`, for the pause's
	 * tests, which tick the whole world and ask whether this clock moved.
	 */
	float SinceWaveCheckSeconds = 0.0f;

	/**
	 * The time the last beat covered, at most `LongestBeatSeconds`: what `SinceWaveCheckSeconds` held when it reached
	 * the interval. Every floor rule measures elapsed time by this rather than by `SecondsBetweenWaveChecks`. Issue
	 * #1613. A quarter of a second until the first beat sets it.
	 */
	float BeatSeconds = SecondsBetweenWaveChecks;

	/**
	 * One beat of every dungeon modifier that changes while the player plays.
	 * Issue #41, slice 2.
	 *
	 * ON THE WAVE CHECK'S BEAT RATHER THAN A TIMER OF ITS OWN, for the reason that
	 * check gives: a quarter of a second is faster than a player notices, and a
	 * timer per rule is one more thing to cancel.
	 *
	 * NOTHING HERE GROWS WITH A HORDE'S CROWD. Every rule below acts on the
	 * player, or on ground placed near the player, and none walks the floor's
	 * creatures. On a floor carrying none of these rows the cost is one test of
	 * a short array per rule and nothing else.
	 *
	 * SAID THAT WAY RATHER THAN AS A COUNT, AND BOTH COUNTS THAT WERE HERE WENT
	 * WRONG. This comment opened "One beat of the TWO dungeon modifiers" and
	 * went on to say "ALL THREE RULES ACT ON THE PLAYER ALONE ... three tests",
	 * while the function below tested six rows and two of them placed actors.
	 * Issue #1786. Read the tests in the function; do not write their number
	 * here again.
	 */
	void StepFloorRulesThatChange();

	/**
	 * Forced March: take a share of maximum health from a player standing still.
	 * Issue #41, slice 2.
	 */
	void StepForcedMarch(class ACataclysmPlayerCharacter* Player,
						 class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * The Nihil's Embrace: the resistance its walking has cost, and the reward a
	 * cleanse granted while it lasts. Issue #41, slice 2.
	 */
	void StepNihilsEmbrace(class ACataclysmPlayerCharacter* Player,
						   class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Death's Embrace: the stacks the time on this floor has earned, and what
	 * they take off the player's healing. Issue #41, slice 5.
	 */
	/**
	 * Drop an Infernal Rain patch if one is due. Issues #1605 and #41.
	 *
	 * THE ROW: "Fireballs rain in combat zones, leaving patches of burning ground
	 * that deal fire damage over time for 10 seconds."
	 *
	 * IT TAKES THE PLAYER BECAUSE IT NEEDS TWO THINGS FROM THEM: where the
	 * fighting is, which is the only reading of "in combat zones" this rule can
	 * take cheaply on every beat, and their maximum health, because a modifier's
	 * damage here is a share of that rather than a flat figure.
	 *
	 * THE ONLY WRITER OF `InfernalRainSecondsSinceLastPatch`. See that field.
	 */
	void StepInfernalRain(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Singularity Wells: places void orbs and slows whoever stands in one.
	 * Issues #1605 and #41.
	 *
	 * TWO JOBS ON ONE BEAT, AND THE ORDER MATTERS. It sets the slow from the wells
	 * that exist BEFORE it considers placing another, because the beat a player
	 * walks out of a well is a beat on which nothing is placed. Placing first and
	 * setting the slow inside that branch would leave a character slowed by a well
	 * they had left, or by one that had been destroyed.
	 *
	 * THE SLOW IS A FIELD AND NOT AN APPLY. See `ApplyChangingFloorEffects`: a
	 * rule that assembled its own effects would undo every other rule's four
	 * times a second.
	 *
	 * IT ASKS EACH WELL WHETHER IT COVERS THE PLAYER rather than measuring
	 * distances itself. `ACataclysmGroundZone::Covers` is the same test the zone's
	 * own sweep makes, so the thing that slows a character and the thing that
	 * damages them cannot disagree about where the well is. That function's
	 * comment says "Read by tests", and this is the first production caller.
	 */
	void StepSingularityWells(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	void StepDeathsEmbrace(class ACataclysmPlayerCharacter* Player,
						   class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Withered Ground: whether the player is standing on a patch of Barren
	 * Earth right now. Issue #41.
	 *
	 * IT ONLY READS. Patches are placed by `NoteDeathForWitheredGround` when a
	 * creature dies; this asks, every beat, whether any of them covers the
	 * player, and sets the field the one applier reads.
	 *
	 * THE SAME SHAPE AS `StepSingularityWells` AND FOR THE SAME REASON. The
	 * reading must not sit inside the placing branch: the beat a player walks
	 * OFF a patch is a beat on which nothing was placed, and a reduction left
	 * behind would follow them around the floor.
	 *
	 * STANDING ON TWO PATCHES IS THE SAME AS STANDING ON ONE, deliberately.
	 * The row states one figure and says nothing about overlapping patches,
	 * and this row's patches overlap far more readily than the other two
	 * hazards' -- they are placed wherever creatures die, which on a floor
	 * with a choke point is repeatedly the same few metres. Stacking would
	 * reach the pipeline's floor after two.
	 */
	void StepWitheredGround(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Fungal Overgrowth: whether the player is standing on a mushroom right now,
	 * and which kind. Issues #1820 and #41.
	 *
	 * IT ONLY READS, like `StepWitheredGround` above it, and for the reason that
	 * function gives: the beat a player walks OFF a mushroom is a beat on which
	 * nothing was placed, so the reading cannot sit inside the placing branch.
	 *
	 * IT ASKS TWICE AND SETS TWO FIELDS, which is the whole difference. A player
	 * can stand where a helping and a hurting mushroom overlap -- mushrooms are
	 * placed wherever creatures die, which on a floor with a choke point is
	 * repeatedly the same few metres -- and both then apply. Neither figure is
	 * changed by the other being present.
	 *
	 * STANDING ON TWO MUSHROOMS OF ONE KIND IS THE SAME AS STANDING ON ONE, for
	 * the reason `StepWitheredGround` gives: the row states one figure per kind
	 * and says nothing about overlapping, and stacking a 50% slow twice would
	 * reach the pipeline's floor almost at once.
	 */
	void StepFungalOvergrowth(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Holy Repercussions: put the Judgment the player is carrying back on them.
	 * Issues #1820 and #41.
	 *
	 * ITS BEAT DECIDES NOTHING, exactly like `StepWastingSickness`. The count
	 * moves when a burst lands; this compares two integers and returns on almost
	 * every beat. It exists because taking the stairs takes the reduction off the
	 * character, and something has to notice and put it back.
	 */
	void StepHolyRepercussions(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Leech Spores: spend every cloud the player is touching. Issues #1820 and #41.
	 *
	 * ONE DRAIN PER CLOUD, AND THE CLOUD IS GONE AFTER IT. A cloud lasts the floor
	 * untouched; contact takes a share of the player's maximum health, heals the
	 * creatures near the player with it, and removes the cloud. That reads the
	 * row's "explodes" and "contact" together, which is a judgement recorded in
	 * `docs/DECISIONS.md`.
	 *
	 * TWO CLOUDS UNDER THE PLAYER ARE TWO CONTACTS. Clouds are left wherever
	 * creatures die, so several can overlap, and "once per cloud" means each
	 * drains once rather than the pile draining once.
	 *
	 * IT READS AND ACTS ON THE SAME BEAT, which is the difference from
	 * `StepWitheredGround`. That rule turns a reduction on and off as the player
	 * moves; this one does a thing once and ends, so there is nothing to turn
	 * back off when they step away.
	 */
	void StepLeechSpores(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Blood Altar: stand the altar at the exit, and pulse on its clock. Issues #1820
	 * and #41.
	 *
	 * THE ALTAR IS PLACED ON THE FIRST BEAT OF A FLOOR CARRYING THE ROW, at
	 * `ACataclysmDungeonFloor::ExitWorld` -- the cell `PlaceStairs` puts the stairs
	 * on, which exists before the stairs do. A Horde floor places its stairs only
	 * after its waves.
	 *
	 * A PULSE EVERY `BloodAltarSecondsBetweenPulses` FROM THE FLOOR'S START. It takes
	 * a share of the player's maximum health for each death the altar has counted,
	 * nothing from an altar nobody has fed, and only from the player, WHEREVER ON THE
	 * FLOOR THE PLAYER STANDS since issue #2855: until then only within the ring at
	 * the stairs, which no player in play was standing in when a pulse came. Each
	 * pulse says one line in the log, "Blood Altar: pulse on floor ...".
	 */
	void StepBloodAltar(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Necrotic Ground: the whole floor is fog, from its first beat. Issues #1820, #41 and #3026.
	 *
	 * FOUR THINGS ON ONE BEAT: the fog drawn if this floor has none yet; the player's healing cut written when it
	 * changes, through the shared applier; the burn once a second, the first on this beat; and every creature that
	 * can move regenerating. Until issue #3026 the fog was patches that spread, and only a player or a creature a
	 * patch covered was in it.
	 */
	void StepNecroticGround(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Ravenous Hoard: count every hostile creature's time alive and give it the stacks
	 * that time has earned. Issues #1820 and #41.
	 *
	 * EVERY CREATURE, WHEREVER IT CAME FROM -- placed with the floor, spawned by a
	 * wave, summoned by another creature -- because the row names no exception. The
	 * player is asked for only to tell which side a creature is on.
	 */
	void StepRavenousHoard(class ACataclysmPlayerCharacter* Player);

	/**
	 * Grave Tide: on its cadence, put a wave of creatures on the floor. Issues #1820
	 * and #41.
	 *
	 * THE RULE SPAWNS ITS OWN WAVE RATHER THAN QUEUEING IT. `WaveStillToArrive` is the
	 * one queue of creatures still to arrive, a floor change replaces or keeps it whole,
	 * and nothing on a queued creature says which rule queued it -- so a queued wave
	 * could arrive on a floor that does not carry the row. A wave here is a handful of
	 * creatures, where that queue exists for a wave of sixty.
	 *
	 * THE FLOOR'S OWN POPULATOR CHOOSES THE CELLS, and `GraveTideCellsFor` which of them: in a band around `Player`,
	 * out of their sight (issue #2990).
	 */
	void StepGraveTide(class ACataclysmPlayerCharacter* Player);

	/**
	 * An Imp that a rule raises from the ground claws its way out of it (ruled 2026-12-23): Grave Tide's, "rise from the ground".
	 * The other kinds have no movement for it and stand there at once.
	 */
	void LetAnImpClawOut(class ACataclysmEnemyCharacter* Risen) const;


	/**
	 * Volatile Evolution: give every wounded creature its chance of rising a rung of
	 * the rarity ladder. Issues #1820 and #41.
	 *
	 * THE PLAYER IS ASKED FOR ONLY TO TELL WHICH SIDE A CREATURE IS ON, which is what
	 * `StepRavenousHoard` above asks it for.
	 *
	 * IT PUTS THE HEALTH AND THE ENERGY SHIELD BACK ITSELF. Both routes into a new rung
	 * -- `ACataclysmEnemyCharacter::SetRarityStep` and its `DrawModifiersForRarity` --
	 * end by calling `ApplyStartingAttributes`, which refills both pools to the new
	 * maximums. A mutation that healed the creature would undo the work that wounded it,
	 * and the wound is what let it mutate.
	 */
	void StepVolatileEvolution(class ACataclysmPlayerCharacter* Player);

	/**
	 * Royal Guard: give each badly hurt creature of Elite rank or above its one chance of
	 * calling two guards of its own kind. Issues #1820 and #41.
	 *
	 * THE PLAYER IS ASKED FOR ONLY TO TELL WHICH SIDE A CREATURE IS ON, which is what
	 * `StepRavenousHoard` and `StepVolatileEvolution` above ask it for.
	 *
	 * THE GUARDS ARE THE SUMMONER'S OWN KIND, WORKED OUT FROM ITS CLASS. A creature does
	 * not carry which of the seven kinds it is, so the step compares its class with each
	 * kind's through `ClassFor`. A creature that is none of them -- the plain
	 * `ACataclysmEnemyCharacter` a test spawns, or a kind added to the class list and not
	 * to `ClassFor` -- calls nothing and says so in the log.
	 */
	void StepRoyalGuard(class ACataclysmPlayerCharacter* Player);

	/**
	 * Mortal Decay: take the floor's share of the player's health this beat.
	 * Issues #1786 and #41.
	 *
	 * THE SAME SHAPE AS `StepForcedMarch` AND NOT THE SHAPE OF THE FOUR RULES
	 * BETWEEN THEM. It writes no field on this object and calls no applier: the
	 * row saps health outright, so `UCataclysmSkillEffects::ReduceHealthDirectly`
	 * is the whole of it and `FCataclysmPlayerFloorEffects` never hears about it.
	 *
	 * HOW FAST IT SAPS IS THE FLOOR NUMBER AND WHETHER A KILL'S WINDOW IS STILL
	 * RUNNING, and both are read here rather than stored: the depth is on the
	 * floor's brief and the window is a world-time stamp, so nothing has to be
	 * put back when either changes.
	 *
	 * NOT A HIT, for the reason Forced March gives: the damage comes from the
	 * floor rather than from an attacker, so no evasion roll, no block, no
	 * armour, no resistance, no critical strike and no ailment touch it.
	 */
	void StepMortalDecay(class ACataclysmPlayerCharacter* Player,
						 class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Suffering Aura: take a beat's share of the player's maximum health and maximum
	 * mana. Issues #1820 and #41.
	 *
	 * THE SAME RATE ON EVERY FLOOR, and NOT A HIT, for Mortal Decay's reason: the loss
	 * comes from the floor, so nothing in the mitigation order touches it. It reads no
	 * state of its own, so it has nothing to reset at the stairs.
	 */
	void StepSufferingAura(class ACataclysmPlayerCharacter* Player,
						   class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Wasting Sickness: put whatever stacks the player has onto their maximums.
	 * Issues #1786 and #41.
	 *
	 * IT DECIDES NOTHING AND ROLLS NOTHING. The stacks change on events -- a blow
	 * landing, a boss dying, the player dying -- and this only notices that the
	 * count has moved away from what was last applied, which is the shape every
	 * other beat-driven rule here uses.
	 *
	 * THE BEAT IS WHAT PUTS THE REDUCTION BACK AFTER A FLOOR CHANGE, and that is
	 * why this rule needs a beat step at all despite being event-driven.
	 * `ApplyFloorRulesToPlayer` replaces the player's whole set of dungeon
	 * modifiers when a floor changes, which takes this reduction off them; the
	 * stacks themselves survive, because the row says the debuff is "permanent
	 * for the duration of the dungeon". Without this the player would walk down a
	 * staircase and be cured.
	 */
	void StepWastingSickness(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Grasping Tentacles: place them, decide whether one grabs, and hold or
	 * release the player. Issues #1786 and #41.
	 *
	 * THREE JOBS ON ONE BEAT, AND THE ORDER MATTERS, which is the lesson
	 * `StepSingularityWells` records. It resolves the grab the player is ALREADY
	 * under before looking for a new one, and looks for a new one before placing
	 * another tentacle. Placing first would let a tentacle appear and grab on the
	 * same beat, which is not "careful of getting too close" -- the player had no
	 * chance to be careful of something that was not there.
	 *
	 * A GRAB IS A WORLD-TIME STAMP AND SO IS EACH TENTACLE'S COOLDOWN, so nothing
	 * has to be counted down and a beat that does not run costs the player
	 * nothing.
	 *
	 * ONE ROLL PER TENTACLE THAT COVERS THE PLAYER, not one roll for the floor.
	 * Standing where two reaches overlap is twice as dangerous, which is what
	 * "getting too close" should mean when you are close to two of them.
	 */
	void StepGraspingTentacles(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Edict of Silence: bring the silence when it is due, and lift it when it has
	 * run. Issues #1786 and #41.
	 *
	 * A CADENCE AND AN EXPIRY STAMP, WHICH ARE BOTH SHAPES THIS FILE ALREADY
	 * USES. Three rules count a cadence to place something and three hold a
	 * world-time stamp that expires; this is the first to do both, and issue
	 * #1786 flagged the row for needing a cycle "no existing rule has" on that
	 * basis. The halves existed; only their combination is new.
	 *
	 * THE CLOCK IS COUNTED IN BEATS AND THE SILENCE IS HELD IN WORLD TIME, which
	 * is deliberate and not an inconsistency. Death's Embrace's field records the
	 * reason for counting beats: a subtraction from world time would count a
	 * paused game, and that difference is exactly what a player would call
	 * unfair. The silence itself is a stamp because the beat only has to ask
	 * whether it has passed.
	 */
	void StepEdictOfSilence(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Edict of Stillness: slow the player while a movement skill is fewer than its 3 seconds old. 2026-10-22, G7b.
	 *
	 * THE SINGULARITY WELLS ROUTE, ruled 2026-10-22: the beat reads
	 * `UCataclysmAbilitySystemComponent::SecondsSinceMovementSkillUsed` and keeps what it applies in its own figure,
	 * `EdictOfStillnessSlowApplied`, re-applying only when that figure moves. The slow is
	 * `UCataclysmDungeonModifierEffects::EdictOfStillnessSlowPercentAt` at `EdictStrengthHere`. A beat is a quarter of
	 * a second, so the slow begins up to a beat after the skill and ends up to a beat after its 3 seconds.
	 */
	void StepEdictOfStillness(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * The Edicts of Temperance and Patience: put them on the player again when the Edict strength here has moved
	 * since they were put there. 2026-10-22, G7b. And the Edict of Abstinence, written the same way, since 2026-10-23.
	 *
	 * THE STRENGTH MOVES WHILE THE PLAYER STANDS ON ONE FLOOR IN ONE PLACE ONLY: an Ascendant's last floor, when its
	 * Heavenly Core is destroyed, takes the Edicts from half again as strong to the floor's own strength. Both rules are
	 * written once a floor by `UCataclysmDungeonModifierEffects::PlayerEffectsFor`, so without this they would keep the
	 * Core's strength until some other rule happened to apply. The Edict of Silence reads the strength when each silence
	 * begins and needs nothing here; the Edict of Stillness reads it on its own beat.
	 */
	void StepEdictStrength(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Edict of Vigil: a player who has stood still for its 3 seconds calls a smite on that spot, marked as Wings of the
	 * Host marks a feather; three seconds later it lands on whoever stands on the mark, the player only, for the share
	 * of maximum health `UCataclysmDungeonModifierEffects::EdictOfVigilSmitePercentAt` gives at `EdictStrengthHere`
	 * when it was called. 2026-10-23, G7c.
	 *
	 * RULED 2026-10-23: one smite for each 3 seconds standing still, re-armed when it lands, so standing still is counted
	 * from the later of the player's last move and the last landing; moving does not cancel a smite already called;
	 * it is damage and not a cost, so it can kill. STANDING STILL IS `UCataclysmAbilitySystemComponent::SecondsSinceMoved`,
	 * the clock the stationary conditions read, on the world's clock; the warning is counted on the beat, as Wings of the
	 * Host counts its own. Calling the smite breaks a divine law: `NoteDivineLawViolated`.
	 */
	void StepEdictOfVigil(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Dirge Resonance: move the floor's clock a beat, and at a crescendo give every living
	 * creature on the floor `Status.Buff.Commander` for the row's ten seconds. Issues
	 * #1820 and #41.
	 *
	 * THE CLOCK COUNTS BEATS, as the Edict of Silence's does, so a cycle is ninety seconds
	 * of the floor being played. The haste itself runs on the world's clock, because the
	 * status is a gameplay effect with a duration. Refreshes the floor panel when the
	 * whole second it shows changes, and not four times a second.
	 */
	void StepDirgeResonance();

	/**
	 * Famine Scarcity: switch one worn non-weapon slot off for this floor, or clear it on
	 * a floor without the row. Issues #1820 and #41. Called as the floor's rules reach the
	 * player, BEFORE the attributes are written, so the refresh that follows reads it.
	 */
	void ChooseTheScarceSlot(class UCataclysmEquipmentComponent* Equipment) const;

	/**
	 * Call in an artillery strike, and land the one already called.
	 *
	 * TWO THINGS IN ONE BEAT STEP, AND THEY NEVER BOTH HAPPEN. While a circle is
	 * on the ground the step only counts the warning down; when the warning is
	 * out it lands the shell and destroys the circle, and the cadence is free to
	 * place the next on a later beat. The rule's own `ArtilleryStrikeIsDue`
	 * refuses while one is in the air, so the order inside this function is not
	 * what keeps them apart.
	 *
	 * THE CIRCLE DEALS NO DAMAGE OF ITS OWN. It is an `ACataclysmGroundZone`
	 * placed with a damage of zero, which is what `Void_Grasping_Tentacles`
	 * already does for a tentacle that only has to be somewhere. The shell is
	 * this function asking `UCataclysmTargeting::FindEveryoneInLine` what is
	 * standing in the circle at the moment it lands, so what the player was
	 * warned about and what is hit cannot disagree.
	 *
	 * EVERYONE, NOT THE OTHER SIDE, which is the row's own sentence: "Enemies
	 * and players can be hit". The ground zone makes the same choice on its
	 * `bBurnsEveryone`, and no production code sets that flag; this rule asks
	 * the everyone-search directly because a flag on a harmless circle would
	 * decide nothing.
	 */
	void StepArtilleryStrike(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Drop a bombardment when it is due, and empower whatever is standing in a
	 * crater.
	 *
	 * TWO HALVES ON DIFFERENT CLOCKS. The craters arrive every thirty seconds and
	 * burn on their own, because an `ACataclysmGroundZone` needs nothing from the
	 * beat once it is placed. The empowerment is re-applied EVERY beat to every
	 * creature standing in one, because a status effect has a duration and a
	 * creature that walks out must lose it.
	 *
	 * THE CRATER BURNS THE PLAYER AND NEVER A CREATURE. The zone's own sweep asks
	 * for its source's enemies, and its source is the floor's hazard actor, whose
	 * enemy is the player. Nothing here sets a flag; the default is already what
	 * the row asks for.
	 *
	 * AND THE BEAT EMPOWERS CREATURES AND NEVER THE PLAYER, by asking the
	 * opposite question: `FindEnemiesInLine` with the PLAYER as the origin finds
	 * what the player is fighting. The two searches cannot overlap, which is why
	 * no rule here has to exclude anybody by name.
	 */
	void StepHallowedGroundfall(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Put every floor effect on the player, the beat-driven ones included.
	 * Issue #41, slice 5.
	 *
	 * ONE APPLIER FOR EVERY RULE, AND THAT IS NOT TIDINESS.
	 * `UCataclysmDungeonModifierEffects::ApplyToCharacter` replaces the whole set
	 * of dungeon stat modifiers, so a rule that assembled its own effects and
	 * applied them would zero every field it did not know about. With one such
	 * rule that is invisible; with two on one floor they undo each other four
	 * times a second, and which survives depends on the order they are called in.
	 * Slice 2 had one and slice 5 is the second, so the shape is fixed here.
	 *
	 * THE FLOOR'S OWN RULES COME FROM `PlayerEffectsFor` AND THE REST FROM THIS
	 * OBJECT'S FIELDS, which is the whole contract: anything worked out on the
	 * beat is held on the game mode, and this is the only place that reads all of
	 * it at once.
	 */
	void ApplyChangingFloorEffects(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * A death anywhere on the floor, for whichever rules the floor carries.
	 * Issue #41, slices 2 and 6.
	 *
	 * IT DISPATCHES AND DOES NOTHING ITSELF. Each rule below tests for its own
	 * row and returns if the floor does not carry it. This used to hold one
	 * rule's logic behind a single early return on that rule's key, which is
	 * the shape that stops a second listener from ever being added.
	 *
	 * THEY ONLY RECORD AND PLACE. No stat work happens inside the notice a
	 * death arrived on; the beat applies what they record, within a quarter of
	 * a second.
	 */
	void OnSomethingDied(const struct FCataclysmDeathNotice& Notice);

	/**
	 * A blow landing anywhere on the floor, for whichever rules the floor
	 * carries. Issues #1786 and #41.
	 *
	 * THE FIRST PRODUCTION LISTENER ON `UCataclysmCombatEvents::OnHit`.
	 * That announcement has existed since issue #41's slice 4 and every binding
	 * to it was in a test until this one. The announcement is not new; the
	 * listening is.
	 *
	 * IT DISPATCHES AND DOES NOTHING ITSELF, deliberately shaped like
	 * `OnSomethingDied` above rather than holding one rule's logic behind an
	 * early return on that rule's key. That shape is what stopped a second death
	 * listener from being added without rewriting the first, and there are two
	 * more rows that will want a blow.
	 */
	void OnSomethingWasHit(const struct FCataclysmHitNotice& Notice);

	/**
	 * Wasting Sickness's stack, on a blow that landed on the player.
	 * Issues #1786 and #41.
	 *
	 * A LANDED BLOW AND NOT AN ATTEMPT. `FCataclysmHitNotice::Landed` is what
	 * reached the target after every mitigation step and is zero for a blow that
	 * was evaded or wholly stopped, so such a blow inflicts nothing and the row's
	 * chance keeps meaning what it says.
	 *
	 * THE PLAYER MUST BE THE ONE STRUCK. The announcement is made for every blow
	 * on the floor, the player's own blows on creatures included, and this row
	 * says "Enemies have a chance to inflict" -- so the notice's target has to be
	 * the player's own pawn.
	 *
	 * IT ONLY RECORDS. The stack count moves here and the beat applies it, within
	 * a quarter of a second, which is what both death listeners already do.
	 */
	void NoteHitForWastingSickness(const struct FCataclysmHitNotice& Notice);

	/**
	 * Wasting Sickness's two cures, on a death. Issues #1786 and #41.
	 *
	 * TWO ROUTES, AND THE ROW STATES ONE OF THEM. "can only be removed by
	 * defeating a floor boss" is the row's. The other is the project owner's
	 * ruling of 2026-09-10, recorded in `docs/DECISIONS.md`: anything that lasts
	 * only for a dungeon ends at the player's death, "since in the real game that
	 * dungeon would resolve on death and you wouldn't respawn in it". This row is
	 * named there as one of the five that ruling covers.
	 *
	 * "A FLOOR BOSS" IS ANY BOSS ON THE FLOOR, which is a judgement recorded with
	 * the rest. `UCataclysmDungeonModifierEffects::WastingSicknessKey` carries
	 * the reasoning and the reading it was chosen over.
	 *
	 * THE PLAYER'S OWN DEATH APPLIES AT ONCE RATHER THAN WAITING FOR THE BEAT,
	 * and that is the one place in this file where the difference is observable.
	 * `ACataclysmPlayerCharacter::Revive` refills the vitals, and the refill
	 * READS the maximums; a beat that had not yet run would leave the player
	 * refilled to the lowered figure and then lifted, standing up short of full.
	 * That file's own comment names this row as the reason its clearing runs
	 * before its refill.
	 */
	void NoteDeathForWastingSickness(const struct FCataclysmDeathNotice& Notice);

	/**
	 * The Nihil's Embrace's cleanse, on a boss's defeat. Issue #41, slice 2.
	 *
	 * AND THE PLAYER'S OWN DEATH ENDS BOTH THE LOSS AND A BOSS'S REWARD, at once,
	 * the shape `NoteDeathForWastingSickness` takes. Issue #1795.
	 */
	void NoteDeathForNihilsEmbrace(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Withered Ground's patch of Barren Earth, where a creature died.
	 * Issue #41.
	 *
	 * EVERY DEATH, WITH NO CAP AND NO CHANCE, because the row states the
	 * trigger and states no limit: "Enemies leave patches of Barren Earth on
	 * death." A cap would make that sentence stop being true at whichever
	 * enemy hit it, and a chance would need a number the row does not give.
	 *
	 * THE PATCH IS OWNED BY THE FLOOR AND NOT BY THE CREATURE THAT DIED.
	 * `ACataclysmFloorHazardSource` exists for this: every route that applies
	 * anything refuses unless the source resolves to an ability system
	 * component, and a corpse cannot be that. Its own header names this row
	 * as one of the two reasons it was written.
	 */
	void NoteDeathForWitheredGround(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Fungal Overgrowth: leave a mushroom where a creature died, of one kind or
	 * the other. Issues #1820 and #41.
	 *
	 * THE SAME SHAPE AS `NoteDeathForWitheredGround` ABOVE, which is the rule
	 * this one was written from: a creature dies, a piece of ground lasting the
	 * floor is left where it fell, and the beat asks whether the player is
	 * standing on one. It differs in placing one of TWO kinds and in remembering
	 * them in two lists.
	 *
	 * EVERY CREATURE DEATH LEAVES ONE. The roll here decides the KIND and never
	 * whether there is a mushroom -- "Killing enemies creates mushrooms" states
	 * no chance, the way Withered Ground's row states none. That is the whole
	 * difference from `NoteDeathForSporeClouds` and `NoteDeathForHellfire`,
	 * whose rows both say "chance" and whose rolls can therefore come to
	 * nothing.
	 *
	 * NOTHING IS DEALT AND NOTHING IS APPLIED, so unlike the two rules named
	 * above this one needs no instigator that could refuse. The hazard source is
	 * asked for anyway, for the reason `NoteDeathForWitheredGround` gives: a
	 * patch with no owner is a different kind of object from every other floor
	 * hazard, and a later change giving a mushroom something to apply would have
	 * to rebuild the ownership first.
	 *
	 * IT GIVES ITS MUSHROOMS NO DAMAGE TYPE. A patch's `DamageType` decides which
	 * resistance its damage is met by, and a mushroom deals no damage at all; its
	 * appearance comes from `ACataclysmGroundZone::DrawnAsType`, which is set per
	 * mushroom and cannot be changed afterwards by another rule placing something
	 * else.
	 */
	void NoteDeathForFungalOvergrowth(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Holy Repercussions: a creature answers a blow the player landed on it with
	 * a burst, and leaves a Judgment stack on the player. Issues #1820 and #41.
	 *
	 * THE SAME DIRECTION AS `NoteHitForBrandOfTheAggressor` AND THE OPPOSITE OF
	 * `NoteHitForWastingSickness`. "upon being hit" is the CREATURE being hit, so
	 * this tests that the player is the attacker and a creature is the target --
	 * which is Brand's test exactly. Wasting Sickness tests the other way because
	 * its row is about blows landing on the player.
	 *
	 * THE BURST IS DEALT IN THE CREATURE'S OWN NAME, unlike every other rule
	 * here, and that is the row's own sentence: the ENEMY retaliates. So the
	 * damage is the creature's own attack damage, its element is read off the
	 * creature the way every creature's blow is, and an illusion -- whose attack
	 * damage `Chaos_Illusory_Enemies` sets to zero -- retaliates for nothing
	 * without this function knowing that rule exists.
	 *
	 * IT REACHES THE CREATURE'S ENEMIES, WHICH IS THE PLAYER'S SIDE.
	 * `UCataclysmTargeting::FindEnemiesInSphere` asked with the creature as
	 * instigator answers the player and their allies. The row says "dealing
	 * damage in an area" and names no side, and the side is decided by whose
	 * burst it is rather than by a ruling.
	 *
	 * TWO TESTS DECIDE WHOSE BLOW COUNTS, AND EACH GUARDS A BLOW THE OTHER DOES
	 * NOT.
	 *
	 * THE TARGET MUST BE A CREATURE. On its own this is the only thing refusing a
	 * blow the PLAYER lands on the PLAYER -- which is exactly how
	 * `Demonic_Brand_of_the_Aggressor` delivers its eruption. Without it, on a
	 * floor carrying both rows, every eruption would add a Judgment stack.
	 *
	 * THE ATTACKER MUST BE THE PLAYER. On its own this is the only thing refusing a
	 * blow on a creature from another CREATURE, a floor hazard or another rule's
	 * explosion. THIS IS A READING OF THE ROW, not its wording: "upon being hit"
	 * names no attacker. Requiring the player follows "retaliate", which answers an
	 * attacker, and Judgment, which lands on the player and makes sense only if the
	 * player provoked it.
	 *
	 * BOTH REFUSE THIS RULE'S OWN BURST, which is a creature hitting the player. So
	 * a burst cannot provoke another whichever half is removed.
	 *
	 * TWO EARLIER DRAFTS OF THIS WERE WRONG, and the second tried to fix the first.
	 * The first said the attacker half is what stops a burst provoking a burst. The
	 * second said a creature-on-creature test would let each half fail on its own,
	 * forgetting the target half's case. Both were caught by tracing a guard proof's
	 * prediction through every assertion before any build.
	 */
	void NoteHitForHolyRepercussions(const struct FCataclysmHitNotice& Notice);

	/**
	 * Leech Spores: leave a cloud where a creature died. Issues #1820 and #41.
	 *
	 * THE SAME SHAPE AS `NoteDeathForWitheredGround`: a creature dies, a piece of
	 * ground lasting the floor is left where it fell, and the beat asks whether
	 * the player is standing on it. It differs in what contact does, which is
	 * `StepLeechSpores`'s business, and in a cloud being spent by it.
	 *
	 * EVERY KILL BY THE PLAYER LEAVES ONE, AND NOTHING ELSE DOES. The row says
	 * "When you kill an enemy, a cloud ... explodes", which names the killer and
	 * states no chance. A death whose notice names anyone else, or nobody,
	 * leaves no cloud.
	 *
	 * NO DAMAGE PER TICK. The cloud does nothing to anybody by being there; the
	 * drain happens on contact, decided by the beat.
	 */
	void NoteDeathForLeechSpores(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Blood Altar: count a creature's death. Issues #1820 and #41.
	 *
	 * NO KILLER IS ASKED FOR, DELIBERATELY, which is the opposite of
	 * `NoteDeathForLeechSpores` above. This row says "Slaying enemies", which names
	 * nobody; that one says "When you kill an enemy". A creature killed by another
	 * creature, by a hazard or by its own health running out feeds the altar all the
	 * same, and so does an illusion, whose death is announced like any other.
	 */
	void NoteDeathForBloodAltar(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Spore Clouds' poison, on a creature dying near the player. Issues #1820
	 * and #41.
	 *
	 * THE ROLL IS DRAWN BEFORE THE PLAYER IS LOOKED FOR, because the row's own
	 * sentence puts it there: "Enemies have a chance to RELEASE SPORES on death
	 * that poison the player." Releasing is what the chance decides; reaching
	 * the player is a separate fact about where they were standing. Drawing it
	 * first also means a death rolls the same number of times wherever the
	 * player is, which is the reason `NoteHitForWastingSickness` gives for
	 * rolling even when its stack is already at the cap.
	 *
	 * THE POISON IS OWNED BY THE FLOOR AND NOT BY THE CREATURE THAT DIED, for
	 * exactly the reason `NoteDeathForWitheredGround` above gives: every apply
	 * route refuses unless the instigator resolves to an ability system
	 * component, and a corpse cannot be that.
	 * `UCataclysmSkillEffects::ApplyDamageOverTime` also reads the instigator's
	 * three damage-over-time stats, so whose name this is dealt in is not
	 * decoration.
	 *
	 * NOTHING HERE STATES A DAMAGE OR A DURATION. `UCataclysmAilments::Apply`
	 * applies Poison as `game/Data/StatusEffects.csv` says, at magnitude one,
	 * which is that row's designed figure and no more. A number copied into this
	 * file would be a second place to change it.
	 *
	 * NO STATE AND NO PER-FLOOR RESET. Each death is decided on its own, so
	 * unlike every other rule on this beat there is nothing to carry between
	 * floors and nothing for `ApplyFloorRulesToPlayer` to clear.
	 */
	void NoteDeathForSporeClouds(const struct FCataclysmDeathNotice& Notice);

	/** Contagious Touch: a creature that applied stacks died, so the panel says what is left. Issue #41. */
	void NoteDeathForContagiousTouch(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Hellfire's explosion, on a creature the player killed. Issues #1820 and
	 * #41.
	 *
	 * THE DYING CREATURE'S OWN ATTACK DAMAGE DECIDES THE SIZE, read off it while
	 * the notice is being dispatched and before anything is applied.
	 * `UCataclysmEnemyModifiers::InfernalBrand` works the same way and says why:
	 * a figure written into the rule would make every creature explode alike.
	 *
	 * THE BLOW IS DEALT IN THE FLOOR HAZARD SOURCE'S NAME AND NOT THE CORPSE'S,
	 * for the reason `NoteDeathForSporeClouds` above gives: an apply route refuses
	 * an instigator with no ability system, and that fault made three of the
	 * Artillery Strike's tests fail.
	 *
	 * IT REACHES EVERYONE INSIDE IT, WHICH IS A RULING AND NOT A DEFAULT. The row
	 * does not say who an exploding enemy hits. `docs/DECISIONS.md` records that a
	 * dungeon hazard belongs to no side, and `StepArtilleryStrike` asks
	 * `FindEveryoneInLine` for the same reason, so a creature standing beside the
	 * one that exploded is caught too. A chain of exploding creatures is the
	 * intended reading rather than an accident.
	 *
	 * THE CHAIN ENDS BY ITSELF AND NEEDS NO GUARD. A creature killed by an
	 * explosion announces its own death and may explode in turn, but
	 * `UCataclysmSkillEffects::MarkDead` refuses a second time for the same
	 * creature, so nothing can explode twice and the depth is bounded by how many
	 * creatures are alive.
	 *
	 * NO STATE AND NO PER-FLOOR RESET, like Spore Clouds and unlike every other
	 * rule on this beat.
	 */
	void NoteDeathForHellfire(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Demon Prince: a creature the PLAYER killed may bring a greater one of its own kind
	 * out of its corpse. Issues #1820 and #41.
	 *
	 * THE FIRST OF THESE LISTENERS TO ASK WHO DID THE KILLING. The nine above it fire on
	 * any creature's death; this row's sentence is "when you slay an enemy".
	 *
	 * WHICH IS ONE QUESTION: is the killer on the notice the player, or something the
	 * player owns (`UCataclysmTeams::IsOwnedBy`). A kill by the player's minion, trap or
	 * gadget brings a prince as the player's own does. The project owner ruled on
	 * 2026-12-03, "All ten count", for the ten floor rules that count the player's kills;
	 * until then a minion's kill counted only under the Conduit keystone (issue #1515).
	 */
	void NoteDeathForDemonPrince(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Epidemic: pass a dead creature's debuffs to the creature beside it, and end a chain
	 * of five by killing everything within the same reach. Issues #1820 and #41.
	 *
	 * THE KILL MUST BE THE PLAYER'S, OR BY SOMETHING THE PLAYER OWNS: one question,
	 * `UCataclysmTeams::IsOwnedBy`. Ruled 2026-12-03, "All ten count"; until then a
	 * minion's kill spread a disease only under the Conduit keystone (issue #1515).
	 *
	 * IT REFUSES TO ROLL WHILE ITS OWN MASS KILL IS RUNNING. Those deaths are real --
	 * health to zero and `HandleDeath`, so the loot and the experience are paid -- and a
	 * real death is announced, so without the guard each one would come back here, roll
	 * again, and the five-spread event would feed itself.
	 */
	void NoteDeathForEpidemic(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Kill every creature within Epidemic's reach of a point, and bring one Plague Lord.
	 *
	 * SEPARATE FROM THE LISTENER SO THE GUARD IS ONE PLACE. It sets the flag, kills, and
	 * clears it, and the listener above never has to remember to.
	 */
	void EpidemicEndTheChain(const FVector& Where,
							 ECataclysmDungeonCreature LastVictimsKind);

	/**
	 * Blood-Forged Champions, on any creature's death: feed the nearest Elite.
	 *
	 * IT ASKS FOR NO KILLER, AND THE ABSENCE IS THE RULE RATHER THAN AN OVERSIGHT. The
	 * ten death listeners that count the player's kills all ask "did the player, or
	 * something the player owns, do this", because their rows say "when you kill" or
	 * "when you slay". This row says "nearby dying allies" and names
	 * nobody, so a creature killed by another creature, by burning ground or by another
	 * floor rule feeds a champion exactly as the player's own kill does. Ruled under the
	 * project owner's delegation.
	 */
	void NoteDeathForBloodForgedChampions(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Vengeful Wraiths, on a creature the PLAYER killed: it may stand back up as a wraith.
	 *
	 * IT ASKS WHO KILLED, AND THE ROW IS WHY. "The one who killed them" needs a killer, so
	 * a kill by another creature or by burning ground raises nothing. A kill by the
	 * player's minion, trap or gadget raises one as the player's own does
	 * (`UCataclysmTeams::IsOwnedBy`), with or without the Conduit keystone: ruled
	 * 2026-12-03, "All ten count", which removed the floor-rule part of issue #1515.
	 *
	 * WHAT IT ASKS DECIDES WHETHER A WRAITH RISES, NOT WHOM IT CHASES. The creature AI
	 * picks targets by sight and takes no named quarry, so what makes a wraith a hunter is
	 * the sight multiplier it is spawned with.
	 */
	void NoteDeathForVengefulWraiths(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Void Parasite: a creature the player killed may leave a voidling where it died. Issues #1820 and #41.
	 * The kill is read as Demon Prince reads it; a floor source and a death that pays nothing leave none.
	 */
	void NoteDeathForVoidParasite(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Celestial Divine Resurgence, on every death. Issues #1820 and #41.
	 *
	 * RECORDS WHERE, WHAT AND AT WHICH RUNG the creature died, then asks whether enough
	 * of the floor has fallen; when it has, raises every recorded death at once, marked
	 * and at half health, and never again on this floor.
	 *
	 * A MARKED CREATURE IS SKIPPED ENTIRELY: not counted as placed or fallen, and not
	 * recorded. That is what keeps a risen creature, or a wraith, from rising again and
	 * from bringing the revival on sooner.
	 *
	 * THE RECORD IS NEEDED BECAUSE BODIES DO NOT LAST. A creature is destroyed once its
	 * death animation ends, often on the next tick, so nothing would be left to raise by
	 * the time half the floor had fallen.
	 */
	void NoteDeathForDivineResurgence(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Death Dead Rising, on every death. Issues #1820 and #41.
	 *
	 * ROLLS `DeadRisingChancePercent` FOR EVERY UNMARKED CREATURE THAT DIES, whoever
	 * killed it, and on a hit puts the same kind back where it fell, at the rung it died
	 * at, at full health and marked. A marked creature never rolls, so no creature gets
	 * more than one extra life from this row.
	 */
	void NoteDeathForDeadRising(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Death's Undying Will and Haunting, two ENEMY modifiers rather than floor rules, on every death. 2026-11-24, ahead
	 * of their window. Here because only the dungeon can place a creature: Undying Will puts the creature that carried
	 * it back where it fell, at its kind and rung, with half its maximum health and 50% increased damage; Haunting
	 * leaves a Common of its kind there at half health, whose hits cut the player's resistances. Each is asked of
	 * `UCataclysmEnemyModifiers::UndyingWillRaises` and `HauntingLeavesACopy`, whose guard is the death paying, so a
	 * creature either rule brought back never brings anything back itself. A creature that is none of the seven kinds
	 * this dungeon places leaves nothing, the refusal Dead Rising and Vengeful Wraiths make. Neither asks who killed it.
	 */
	void NoteDeathForUndyingWill(const struct FCataclysmDeathNotice& Notice);
	void NoteDeathForHaunting(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Demonic Blood Gates, on every death. Issues #1820 and #41.
	 *
	 * COUNTS THE PLAYER'S KILLS OF UNMARKED CREATURES, and nothing else. A kill by the
	 * player's minion, trap or gadget is the player's (`UCataclysmTeams::IsOwnedBy`), ruled
	 * 2026-12-03 ("All ten count"). A death to any
	 * other cause changes nothing here, and is seen only because the creature stops
	 * standing, which lowers `BloodGatesPlacedCount`. Refreshes the panel on every death
	 * on a floor carrying the row, because either kind of death can move its figures.
	 */
	void NoteDeathForBloodGates(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Rule of Chaos, on every death, on a floor that drew its change to skill behaviour: a kill by the player clears
	 * every cooldown of the player and returns every spent use. Issues #1820 and #41.
	 *
	 * "A KILL" IS WHAT BLOOD GATES COUNTS: the notice names the player as the killer, the creature pays for its death,
	 * and it is not one a rule raised. A death to any other cause clears nothing.
	 *
	 * NO ROLL, ruled on 2026-10-08 under the owner's delegation. It calls
	 * `UCataclysmAbilitySystemComponent::RefillSkillCharges` with every slot's cooldown tag and then
	 * `RemoveActiveEffectsWithGrantedTags` with the same tags, in that order, so ending the cooldowns starts no
	 * further recharge. NOT `RollAndResetCooldowns`, whose roll can refuse a percent of 100, and NOT
	 * `ClearWhatDeathEnds`, which also ends every buff.
	 */
	void NoteDeathForRuleOfChaos(const struct FCataclysmDeathNotice& Notice);

public:
	/**
	 * Divine Resurgence's state, for the floor panel and for tests. How many unmarked
	 * creatures have fallen on this floor, how many the floor has placed that are not
	 * marked (the fallen plus the unmarked still standing), and how many rose.
	 */
	int32 DivineResurgenceFallenCount() const { return DivineResurgenceFallen; }
	int32 DivineResurgencePlacedCount() const;
	int32 DivineResurgenceRisenCount() const { return DivineResurgenceRisen; }

	/** How many creatures Dead Rising has put back on this floor, for the panel and tests. */
	int32 DeadRisingRisenCount() const { return DeadRisingRisen; }

	/**
	 * Blood Gates' state, for the floor panel, the stairs and tests. How many unmarked
	 * creatures the player has slain on this floor; how many the floor counts as placed
	 * (those kills plus the unmarked still standing); and whether the stairs are sealed
	 * right now, which is false on a floor without the row and on the last floor.
	 */
	int32 BloodGatesSlainCount() const { return BloodGatesSlain; }

	/** How many deaths this floor's Blood Altar was fed, for tests. */
	int32 BloodAltarDeathsNow() const { return BloodAltarDeaths; }
	int32 BloodGatesPlacedCount() const;
	bool BloodGatesSealTheStairs() const;

	/**
	 * Whether `Creature` is one Blood Gates counts as standing: alive, unmarked (`PaysForItsDeath`) and not raised by a
	 * rule. `BloodGatesPlacedCount` counts these, and the floor map's direction arrow points among them.
	 */
	bool CountsTowardsTheBloodGates(const ACataclysmEnemyCharacter* Creature) const;

	/**
	 * Unstable Portal's state, for the floor panel and tests: how many times the portal has
	 * rolled on this floor, and what the last roll did (0 down, 1 back to the entrance, 2 a
	 * mini-boss, -1 none yet). Issues #1820 and #41.
	 */
	int32 UnstablePortalRollCount() const { return UnstablePortalRolls; }
	int32 UnstablePortalLastOutcome() const { return UnstablePortalLast; }

	/**
	 * Nothing Is Forgotten's state, for the floor panel and tests: the health and attack
	 * damage the void holds for the final boss, and the boss it fed, if one has been.
	 * Issues #1820 and #41.
	 */
	float NothingIsForgottenHealthHeld() const { return NothingIsForgottenHealth; }
	float NothingIsForgottenDamageHeld() const { return NothingIsForgottenDamage; }
	ACataclysmEnemyCharacter* NothingIsForgottenFinalBoss() const
	{
		return NothingIsForgottenBoss.Get();
	}

	/**
	 * Add what the void holds to this boss, and remember it as the one fed, so a rung
	 * change can put the figures back. Called on the final floor's boss when it is
	 * placed; public so a test can feed a boss it made.
	 */
	void FeedTheFinalBoss(ACataclysmEnemyCharacter* Boss);

	/**
	 * The starvation curse's stacks, for the floor panel and tests. Issues #1820 and #41.
	 */
	int32 StarvationCurseMovementStacksHeld() const { return StarvationCurseMovementStacks; }
	int32 StarvationCurseHealthStacksHeld() const { return StarvationCurseHealthStacks; }

	/**
	 * Trick or Treat's counts in this dungeon, for the floor panel and tests, and whether a
	 * treat is hasting the player now. Issues #1820 and #41.
	 */
	int32 TrickOrTreatPickupCount() const { return TrickOrTreatPickups; }

	/** The skill Wild Magic has drawn and not yet triggered, or none. It is triggered on the next tick. */
	FName WildMagicPendingSkill() const { return WildMagicPending; }

	/**
	 * Triggers the pending skill at the aim it was drawn with. Called on the tick after the use that drew it,
	 * because a skill cannot be granted inside another skill's activation; public so a test, whose world is never
	 * ticked, can make it. AFTER THE BLOW OF THAT USE HAS LANDED (2026-12-23,
	 * `UCataclysmAbilitySystemComponent::CastAfterTheUse`). @return whether a skill started, or waits for that blow.
	 */
	bool MakeTheWildMagicTrigger();

	int32 WildMagicTriggeredCount() const { return WildMagicTriggered; }
	FName WildMagicLastSkill() const { return WildMagicLast; }

	/** Seconds until Wild Magic may trigger again; zero or less when it may. */
	float WildMagicSecondsUntilNext() const;

	/**
	 * FOR TESTS, AND NOTHING IN PLAY CALLS IT: the weapon skill table Wild Magic's pool is read from -- its draw, its
	 * trigger and the floor panel's count -- instead of the generated one (`UCataclysmWeaponSkills::LoadGeneratedTable`).
	 * Null, the default and always in play, reads the generated one; null again puts it back. A test hands a copy of the
	 * table with rows taken out, so a pool of a size no real damage type has any more (a pool of one) can still be
	 * tested. Issue #2928, the War weapon skills' window 1, 2026-11-28.
	 */
	void SetWildMagicSkillTableForTests(const UDataTable* Table) { WildMagicSkillTableForTests = Table; }

	/** The skill Echo Chamber will copy on the next tick, or none. */
	FName EchoChamberPendingSkill() const { return EchoChamberPending; }

	/**
	 * Casts the pending copy the way it was drawn for, and hits the player when they stand inside its area. AFTER THE BLOW OF
	 * THE USE IT COPIES HAS LANDED, FROM THE PLAYER'S PLACE AND WITHOUT THE PLAYER'S BODY (ruled 2026-12-23: until then the copy
	 * turned the player away from the enemy and its movement took the use's place).
	 * Called on the tick after the use, for the reason `MakeTheWildMagicTrigger` is; public so a test, whose world is
	 * never ticked, can make it. @return whether a copy started, or waits for that blow.
	 */
	bool MakeTheEchoChamberCopy();

	/** Echo Chamber's copy has started: counted, and the player struck when they stand inside its area. */
	void NoteTheEchoChamberCopy(FName Copied, float AimCm, float RadiusCm);

	int32 EchoChamberCopiesFired() const { return EchoChamberCopiesMade; }
	int32 EchoChamberSelfHits() const { return EchoChamberHitsOnThePlayer; }

	/** Where the pending copy, or the last one fired, is aimed. */
	FVector EchoChamberAimNow() const { return EchoChamberPendingAim; }
	int32 TrickOrTreatRaisedCount() const { return TrickOrTreatRaised; }
	bool TrickOrTreatIsHasting() const;

	/**
	 * Soul Harvest, for the floor panel and tests: the souls this creature holds, and the
	 * souls given in this dungeon. Issues #1820 and #41.
	 */
	int32 SoulHarvestSoulsOn(const ACataclysmEnemyCharacter* Creature) const;
	int32 SoulHarvestSoulsGiven() const { return SoulHarvestGiven; }

	/**
	 * Soul Harvest's travelling souls, issue #1671: the souls this game mode released that are still floating, all of
	 * them or those bound for one creature. For the floor panel, the save and tests.
	 */
	int32 SoulHarvestSoulsFloating() const;
	int32 SoulHarvestSoulsFloatingToward(const ACataclysmEnemyCharacter* Creature) const;

	/**
	 * Whether a soul may feed this creature: it stands, it is a demon (`SoulHarvestTakesAsADemon` of its damage type),
	 * and it is the player's enemy, which a thrall the player took is not. Asked by a floating soul of its own demon
	 * every step, issue #1671. A DEMON IS ONE OF THE DUNGEON'S OWN CREATURES since slice B3 (2026-11-25): of the type
	 * `DungeonCataclysm`'s creatures deal, Demonic when nobody sent the dungeon.
	 */
	bool SoulHarvestMayFeed(const ACataclysmEnemyCharacter* Creature) const;

	/**
	 * The nearest creature a soul may feed within `SoulHarvestRadiusCm` of `From`, skipping `Skip`; null when there is
	 * none. The release asks it at the death, and a soul whose demon no longer qualifies asks it where it floats.
	 * Issue #1671.
	 */
	ACataclysmEnemyCharacter* NearestDemonForASoul(const FVector& From, const AActor* Skip) const;

	/**
	 * A floating soul reached `Demon`: one more soul for it, to the cap, its figures written, the panel refreshed. What
	 * the instant grant did at the death until issue #1671. A demon at the cap takes nothing, and the soul is spent.
	 */
	void SoulHarvestSoulArrived(ACataclysmEnemyCharacter* Demon);

	/** A floating soul ended giving nothing, faded or with no demon left: the panel's floating count is refreshed. */
	void SoulHarvestSoulLost() { RefreshFloorModifierPanel(); }

	/** The Reaper on this floor, or null before it arrives. For the floor panel and tests. */
	ACataclysmEnemyCharacter* TheReaperOnTheFloor() const { return TheReaper.Get(); }

	/** The Corrupted Stalker on this floor, or null. Issue #1308. */
	class ACataclysmCorruptedStalkerCharacter* CorruptedStalkerOnTheFloor() const;

	/** Whether the Corrupted Stalker has been slain in this dungeon, after which no floor raises it again. */
	bool CorruptedStalkerSlainInThisDungeon() const { return bCorruptedStalkerSlain; }

	/** The corrupted double on this floor, or null. Issue #2688. */
	ACataclysmConsumptionDoubleCharacter* ConsumptionDoubleOnTheFloor() const;

	/**
	 * Whether the corrupted double hunts this floor: the player was marked when this floor was entered. SET AS A FLOOR IS
	 * ENTERED AND NEVER FROM THE LIVE MARK, so a crossing on a floor brings the double on the next floor entered and
	 * never on the one it was made on (R2, ruled 2026-11-02). Set in `GoToFloor` (a Horde wave too) and in `StartPlay`;
	 * not in `ApplyFloorRulesToPlayer`, which leaving a dungeon also runs. A load puts the saved flag back after the
	 * floor is entered. Killing the double clears it.
	 */
	bool ConsumptionDoubleHuntsThisFloor() const { return bDoubleHuntsThisFloor; }

	/** Whether the corrupted double has hunted an earlier floor of this dungeon, so it follows thirty seconds in. */
	bool ConsumptionDoubleHasHunted() const { return DoubleHunt.bHasHunted; }

	/**
	 * Whether the player playing is marked by crossing the Consumption Threshold: the first player controller's player
	 * state. ONE PLAYER: the design gives each marked player of a party a double, and parties wait on #56.
	 */
	bool ThePlayerIsMarkedByConsumption() const;

	/**
	 * The walkable cell farthest from `From` by walking, the first of them in cell order; `From` when the plan has
	 * none other, or `From` is not walkable. Where the Corrupted Stalker arrives on the first floor it hunts.
	 */
	static FIntPoint FarthestWalkableCellFrom(const struct FCataclysmFloorPlan& Plan, FIntPoint From);

	/** Demonic Guide, for the panel and tests: the floor's guide, or null. */
	ACataclysmEnemyCharacter* DemonicGuideOnTheFloor() const { return DemonicGuide.Get(); }

	/**
	 * The last line the Demonic Guide's log wrote: its placement (with whether the floor had a navigation mesh and
	 * whether the exit lands on it), its starting to walk, waiting, resuming, reaching the exit, and its progress every
	 * `DemonicGuideProgressSeconds` while it walks. Issue #3005: the owner saw it sit at each floor's start, and nothing
	 * in the log said why. Read by tests.
	 */
	const FString& LastDemonicGuideLine() const { return LastDemonicGuideLogLine; }

	/** How often the guide's progress is logged while it is meant to be walking. A judgement: often enough to see a stop. */
	static constexpr float DemonicGuideProgressSeconds = 5.0f;

	/**
	 * Whether this world has a navigation mesh and whether `Point` lands on it, as one phrase for the guide's
	 * placement line. Static so a test asks it of a test world, which has none.
	 */
	static FString DemonicGuideNavigationPhrase(UWorld* World, const FVector& Point);

	/**
	 * Where Demonic Guide's guide walks to: the point of the navigation mesh nearest the exit, searched
	 * `DemonicGuideGoalSearchCm` each way and 2.5 m up and down, or the exit itself when no mesh is that near or there is
	 * none. Issue #3005: a goal that does not land on the mesh is refused by every move request, and the owner's play
	 * of 2026-12-02 found the exit missed the mesh on floors 60 to 62.
	 */
	static FVector DemonicGuideGoalFor(UWorld* World, const class ACataclysmDungeonFloor& Floor);

	/**
	 * Gives the navigation mesh bounds over the floor just built when no bounds volume covers it, and tells the
	 * navigation system, which resizes and rebuilds the mesh. Issue #3005: in the packaged game the dungeon level's
	 * volume covered a point, so the mesh had room for 3 tiles. Returns 1 when it changed a volume, else 0. Called where
	 * a floor finishes building; public and static for tests, which build a floor with no game mode.
	 */
	/**
	 * One line about 30 seconds into a floor (issue #3005): the roam moves requested and refused since it began, the
	 * navigation mesh's tile count, and whether the entrance and the exit land on it. The packaged evidence the editor
	 * cannot give. Public for tests.
	 */
	FString NavigationSummaryLine() const;

	/** How long into a floor the summary is logged. Issue #3005, a judgement: long enough for the mesh to be rebuilt. */
	static constexpr float NavigationSummarySeconds = 30.0f;

	/** The timer that writes `NavigationSummaryLine`. */
	FTimerHandle NavigationSummaryTimer;

	/** When the bounds were last widened over a floor, in platform seconds, or below nought when they were not. #3005. */
	double NavigationWidenedAtSeconds = -1.0;

	/**
	 * Logs how long the mesh took to finish after `CoverTheFloorWithNavigationBounds` widened the bounds, once, and
	 * stops listening. Bound to the navigation system's generation-finished event only when the bounds were widened.
	 * Issue #3005: a whole-floor rebuild on each floor change costs time, and the owner has reported frame rate.
	 */
	UFUNCTION()
	void NoteFloorNavigationBuilt(class ANavigationData* NavData);

	static int32 CoverTheFloorWithNavigationBounds(UWorld* World, const class ACataclysmDungeonFloor& Floor,
												   int32 BuiltFloorNumber);

	/**
	 * The same for any box: what `CoverTheFloorWithNavigationBounds` does once it knows the floor's box. Death's village
	 * covers itself with it where it is raised in the sandbox, without a dungeon's floor. `Whose` names the box in the log. 1 when the bounds were widened.
	 */
	static int32 CoverABoxWithNavigationBounds(UWorld* World, const FBox& Box, const FString& Whose);

	/** How far each way the guide's goal is searched for on the mesh: a whole cell, 4 m. Issue #3005, a judgement. */
	static constexpr float DemonicGuideGoalSearchCm = 400.0f;

	/**
	 * Stands each of `Followers` on a point of its own around `Around`, on `Floor`. Issue #3024 and the owner's report
	 * of 2026-12-02 that the minions in the corner stop moving after a floor change; ruled by the coordinating session
	 * on 2026-12-03. Until then every follower went to one of at most eight points on a 1.5 m ring, with no check, so
	 * thirty minions stood about four to a point with their capsules' middles coincident.
	 *
	 * THE CANDIDATES ARE RINGS, `FollowerRingStepCm` apart and the same distance apart along each ring, nearest first.
	 * A follower takes the first candidate that is on a floor cell, that projects to the navigation mesh (only when the
	 * caller says the mesh is current, `bMeshIsCurrent`), and where its own capsule touches no world geometry and no
	 * body already standing or already placed. No two followers share a point.
	 *
	 * `bMeshIsCurrent` IS THE CALLER'S TO SAY, because the navigation system cannot say it in the frame a floor is
	 * rebuilt: `BringFollowersTo` passes false, and its comment gives the engine lines. Tests pass it explicitly.
	 *
	 * PAST `FollowerSearchCm` THE FLOOR HAS RUN OUT OF ROOM, which is logged, and the search goes on to
	 * `FollowerFarthestCm` for the nearest free point. Only when there is none even there is a follower stood on
	 * `Around` itself, and that is logged too.
	 *
	 * Writes one line per follower placed: where, the floor under it, whether its capsule overlaps anything once every
	 * follower stands, and whether and how far the point projects to the mesh. Answers how many were moved.
	 */
	static int32 PlaceFollowersAround(UWorld* World, const class ACataclysmDungeonFloor& Floor, const FVector& Around,
									  const APawn* Leader, const TArray<APawn*>& Followers, bool bMeshIsCurrent);

	/** How far apart the candidate rings are, and the candidates along each. A judgement: an Imp is 60 cm across. */
	static constexpr float FollowerRingStepCm = 80.0f;

	/** How far from the entrance the followers are expected to fit: three cells. A judgement. */
	static constexpr float FollowerSearchCm = 1200.0f;

	/** How far the search goes once the floor has run out of room within `FollowerSearchCm`. A judgement. */
	static constexpr float FollowerFarthestCm = 4000.0f;

	/** Demonic Guide, for tests: the footprints the floor's guide leaves, or null. Issue #2862. */
	class ACataclysmGuideFootprints* DemonicGuideFootprintsOnTheFloor() const { return DemonicGuideFootprints.Get(); }

	/** Demonic Guide, for tests: the tether drawn from a strayed player to the guide, or null while none is. */
	class ACataclysmDeviceWire* DemonicGuideTetherOnTheFloor() const { return DemonicGuideTether.Get(); }

	/** The Plaguebearer on this floor, or null; and the stacks every other creature carries. Issues #1820 and #41. */
	ACataclysmEnemyCharacter* PlaguebearerOnTheFloor() const { return Plaguebearer.Get(); }
	int32 PlaguebearerStacksNow() const { return PlaguebearerStacks; }

	/** The Plaguebearer, for tests: it was chosen on this floor and has fallen, which clears its stacks for good. */
	bool PlaguebearerHasFallen() const { return bPlaguebearerFallen; }

	/**
	 * The Plaguebearer is chosen from this floor's own creatures once they are placed: a random one at the Elite rung, or
	 * a Common raised to it. Public so a test can choose again after changing the creatures' rungs. Issues #1820 and #41.
	 */
	void ChooseThePlaguebearer();

	/** Forget the Plaguebearer and its stacks. Public for the reason above. */
	void ForgetThePlaguebearer();

	/** Morale Break, for the panel and tests: the leaders still standing, the panicked, and the escaped away now. */
	TArray<ACataclysmEnemyCharacter*> MoraleLeadersNow() const;
	int32 MoraleBreakPanickedNow() const;
	int32 MoraleBreakEscapedNow() const;

	/**
	 * Morale Break's leaders are chosen from this floor's or wave's own groups once they are placed. Public so a test can
	 * choose again after changing the creatures' rungs. Issues #1820 and #41.
	 */
	void ChooseTheMoraleLeaders();

	/**
	 * Infernal Seals' bearers, chosen from this floor's own creatures once they are placed: the four highest rungs,
	 * each below Elite raised to it. Public so a test can choose after placing its own creatures. Issues #1820, #41.
	 */
	void ChooseTheSealBearers();

	/** Infernal Seals' beat: a bearer dead, taken, gone or made unable to be hurt gives its piece. */
	void StepInfernalSeals();

	/** Infernal Seals' state, for the floor panel and tests. */
	TArray<ACataclysmEnemyCharacter*> InfernalSealBearersNow() const;
	int32 InfernalSealPiecesHeld() const { return InfernalSealPieces; }
	int32 InfernalSealPiecesNeeded() const;
	bool InfernalSealsSealTheStairs() const;

	/**
	 * WHAT IS SEEN OF THE THREE RULES THAT COUNT DEATHS, where their models are in the game: the Blood Altar beside the stairs,
	 * whose basin fills; the wings of the Blood Gates on the stairs, whose groove fills and which swing open; the Infernal Seal
	 * on the stairs, whose quarters its bearers carry on their backs. The coordinating session, 2026-12-24.
	 *
	 * IT READS THE RULES' OWN COUNTS AND CHANGES NONE. Asked on every beat; and `bAtOnce` when a floor is entered or loaded, so
	 * that what stands there is as far as the count at once. WITHOUT A MODEL NOTHING IS PLACED and the rule looks as before.
	 *
	 * WHILE SOMETHING LIES ON THE STAIRS THEIR BLOCKS ARE DOWN (`ACataclysmDungeonStairs::LieUnder`). With both rules on a floor
	 * the seal lies on the wings, and the blocks come up when both are open.
	 */
	void ShowWhatTheRulesCount(bool bAtOnce = false);

	/** The model of one of those three on this floor, or null. */
	class ACataclysmRuleModel* RuleModelNow(FName Rule) const;
	/** The open wings that have ground to lie on, with nothing solid there: the signs of `Gates`' row. */
	uint32 WingsWithGround(const class ACataclysmRuleModel& Gates) const;

	/** How high the stairs are to walk on under the wings, under the seal, and under both. */
	static constexpr float GatesLidCm = 19.0f;
	static constexpr float SealLidCm = 24.0f;
	static constexpr float BothLidCm = 45.0f;

	/**
	 * EVERY ROW SEALING THE STAIRS NOW, by its key; empty when they are open. `HandleStairsTaken` refuses while any
	 * seals, so with two rows the stairs open only when both release. The one question every sealing row answers.
	 * Issues #1820 and #41.
	 */
	TArray<FName> StairsSealedBy() const;

	/**
	 * What `StairsSealedBy` names while an Ascendant's Heavenly Core stands on
	 * its last floor. Not a row of the modifier table: the Core is the
	 * Ascendant's, not a modifier's. Since 2026-10-22.
	 */
	static constexpr const TCHAR* HeavenlyCoreSealKey = TEXT("Heavenly_Core");

	/**
	 * Mixed into the floor's seed for where the Heavenly Core stands, with
	 * `EternalChorusCells`, as the other floor sources are placed. The
	 * letters "core".
	 */
	static constexpr int32 HeavenlyCoreCellsSalt = 0x636F7265;

	/**
	 * The Ascendant's Heavenly Core on this floor while it stands, or null.
	 * Since 2026-10-22. Placed only on an Ascendant's last floor.
	 */
	class ACataclysmEnemyCharacter* HeavenlyCoreNow() const;

	/**
	 * Whether `Creature` is one that never moves: a floor source -- the Heavenly Core, a beacon, a bloom, a sarcophagus
	 * and the rest of `ACataclysmFloorSourceCharacter`'s kinds -- or a creature designed not to walk, which the Void Nexus
	 * is. Issue #2334. The Corrupted Sentinel was on this list until it began to walk (2026-11-27).
	 *
	 * A PLAYER CANNOT LEAD ONE ANYWHERE, so a floor rule that makes a creature unkillable where it stands makes one of
	 * these unkillable for good, and a floor whose stairs need it dead cannot be finished. The rule that could,
	 * Necrotic Ground, asks this.
	 */
	static bool CreatureCannotMove(const AActor* Creature);

	/**
	 * The fog Necrotic Ground draws over this floor, or null when the floor has none: before the row's first beat, and
	 * on a floor without the row. Issue #3026.
	 */
	class ACataclysmLowFog* NecroticGroundFogNow() const;

	/** Whether a Heavenly Core stands on this floor. */
	bool HeavenlyCoreStands() const { return HeavenlyCoreNow() != nullptr; }

	/**
	 * Whether the Heavenly Core seals the stairs: on an Ascendant's last floor,
	 * while it stands. Those stairs are the way out that clears the dungeon --
	 * `GoDownOneFloor` calls `ClearEmpireDungeon` there -- so the seal holds
	 * back both the clear and the quest objective, as the design says. THE
	 * LAST FLOOR IS SEALED HERE, unlike every row that seals the stairs, whose
	 * last floor is not.
	 */
	bool HeavenlyCoreSealsTheStairs() const;

	// ----------------------------------------------------------------------
	// The Cataclysm boss dungeon's last floor, issue #1324 slice 6d
	// ----------------------------------------------------------------------

	/**
	 * The rung a Cataclysm Boss stands at: Step 5 of `game/Data/EnemyRarities.csv`, the top of the ladder, whose
	 * SpawnWeight is 0. `docs/Cataclysm_GDD_v2.md` section VIII: "A Cataclysm Boss is placed, not drawn". Since
	 * 2026-11-03; `tools/tests/test_the_cataclysm_boss_rung_is_the_tables.py` holds it to the table's step.
	 */
	static constexpr int32 CataclysmBossRung = 5;

	/**
	 * What `StairsSealedBy` names while the Cataclysm Boss stands on its floor. Not a row of the modifier table, as
	 * the Heavenly Core's is not, and the key the floor panel lists the boss's line by
	 * (`UCataclysmFloorModifierPanelLayout::CataclysmBossKey` is the same text). Since 2026-11-03.
	 */
	static constexpr const TCHAR* CataclysmBossSealKey = TEXT("Cataclysm_Boss");

	/**
	 * Whether the floor being walked is one of a Cataclysm boss dungeon's arenas, whose boss is a Cataclysm Boss: a
	 * dungeon of `ECataclysmDungeonType::Cataclysm` is bound from the empire, the floor's brief makes it an arena
	 * (`FCataclysmFloorBrief::bArena`) with a boss at its exit, and it is not the dark floor. Issue #1324 slice 6d, since
	 * 2026-11-03; EVERY ARENA AND NOT ONLY THE LAST since slice S3 of `docs/Proposal_Cataclysm_Boss_Room.md`
	 * (2026-12-04), so each arena's stairs are sealed while its boss stands. Its rung is `CataclysmBossRungHere`.
	 */
	bool IsTheCataclysmBossFloor() const;

	/**
	 * The rung this arena's boss stands at: `CataclysmBossRung` in the last arena and
	 * `ACataclysmEnemyCharacter::FirstBossRarityStep`, the Boss rung, in every earlier one. Slice S3, the coordinating
	 * session's answer of 2026-12-04 (Q4): "the last is at the Cataclysm Boss rung". Read by `PopulationRungFor` when
	 * the boss is placed and by a load when it is found again (`RestoreCreatureRoles`).
	 */
	int32 CataclysmBossRungHere() const;

	/**
	 * The Cataclysm Boss on this floor while it stands, or null: the Gatekeeper the population placed at the exit of
	 * `IsTheCataclysmBossFloor`, while it is valid and not dead. ANY DEATH ENDS IT, whoever dealt it, the player or
	 * anything else: the coordinating session's ruling R5 says the stairs open when the boss dies, and names no
	 * killer. A creature that rises from it afterwards (Dead Rising) is a new creature and is not it.
	 */
	class ACataclysmEnemyCharacter* CataclysmBossNow() const;

	/**
	 * How far across the ground the player must go from where they stood when a Cataclysm arena's boss began waiting,
	 * for that move to be their first action: 50 cm, a judgement the coordinating session accepted on 2026-12-11. A
	 * character settling onto the floor as it arrives moves less than this.
	 */
	static constexpr float CataclysmBossWakeDistanceCm = 50.0f;

	/**
	 * Whether this floor's Cataclysm Boss stands and is still waiting for the player's first action
	 * (`ACataclysmEnemyCharacter::bWaitsForThePlayersFirstAction`). While it waits the graveyard's headstones wait too.
	 */
	bool IsTheCataclysmBossWaiting() const;

	/**
	 * Ends the Cataclysm Boss's wait, and logs `Cause`: "Cataclysm boss <name> stops waiting on floor <n>: <cause>".
	 * Called when the player moves `CataclysmBossWakeDistanceCm`, uses a skill or an attack, or anything strikes the
	 * boss; and by tests that want the fight as it was before the wait. Does nothing when no boss waits.
	 */
	void WakeTheCataclysmBoss(const FString& Cause);

	/**
	 * Gives the Cataclysm boss just placed on this floor what the ordinary dungeons defeated give it: issue #3037, slice
	 * S4, `FCataclysmArenaBossStrength`. Its arena's own contributions and its share of the unplaced, read from the
	 * run's `CataclysmContributions` and the bound dungeon's `Arenas`. Nothing outside a Cataclysm-type dungeon, and
	 * nothing without a run.
	 *
	 * `bRestored` IS A BOSS A LOAD PUT BACK. Its health, damage, armour and modifiers came back from its record already
	 * raised, so only the two figures a save does not hold are written: the attack speed and the creatures per call.
	 * Nothing is given twice.
	 *
	 * Called where the population places the Cataclysm boss and where a load notes it again, whatever class the boss
	 * is. Public so a test can give a boss of another class what a placed one is given.
	 */
	void GiveTheArenaBossItsContributions(class ACataclysmEnemyCharacter* Boss, bool bRestored);

	/**
	 * EVERY ARENA BOSS OF THE CATACLYSM BOSS DUNGEON HOLDS A MULTIPLE OF THE HEALTH ITS RUNG GIVES, before its
	 * contributions: 1.75 at tier 1, then 4.44, 3.94, 5.5, 5.9, 6.2, 6.55 and 6.7 at tiers 2 to 8 since 2026-12-30. Every
	 * arena of every Cataclysm, at both rungs; the Warlord takes 0.6 of it from tier 2
	 * (`ACataclysmWarlordCharacter::ShareOfTheArenasHealth`).
	 *
	 * SINCE 2026-12-30, FROM THE OWNER'S PLAY. The project owner, 2026-12-27: "It feels like i'm just breezing through 3 and
	 * 4. Same with the bosses". Their fights in the logs: 44 to 61 seconds at tier 2, 23, 37 and 50 at tier 3, 14, 19 and
	 * 26 at tier 4, and 90 for tier 4's Warlord, against 64 to 496 at tier 1. The ordinary re-fit of the same day
	 * (`UCataclysmEnemyScore::HealthScaleByTier`) multiplies these bosses too, so the health they stand on is x2.35 at tier
	 * 2, x3.4 at tier 3 and x5.2 at tier 4 of what it was, and x5.2 at tiers 5 to 8. Expected at the same damage: about 2
	 * minutes at tier 2 (longer for its Warlord), 78 to 170 seconds at tier 3, 73 to 135 seconds at tier 4 and about 4 minutes 40 seconds for its
	 * Warlord. The coordinating session's ruling. `docs/DECISIONS.md`, 2026-12-30.
	 *
	 * WHAT CAME BEFORE, 2.32, 2.65, 2.83, 2.99, 3.16 and 3.24 at tiers 3 to 8 and 1.89 at tier 2 included:
	 *
	 * FIVE was ruled by the coordinating session on 2026-12-05 under the owner's delegation, after the owner's play of
	 * the Psyker: "I did the boss fight, and it was extremely easy. That guy needs a lot more health", and their answer
	 * "About 3 minutes (Recommended)". A judgement from one character's measured damage, in `docs/DECISIONS.md`.
	 *
	 * 1.75 AT TIER 1 is the owner's ruling of 2026-12-18, after their tier 1 end-game character lost the Death boss
	 * fight having landed nothing on its health: "Cut to x1.75 at tier 1, but bosses keep rolling random modifiers".
	 * The figure is the analysis's: that character landed 420 a second over the whole fight, so about 75,100 health
	 * takes about 3 minutes. `docs/DECISIONS.md`, 2026-12-18.
	 *
	 * 1.89 AT TIER 2 SINCE 2026-12-19, with tier 2's damage scale (`UCataclysmEnemyScore::DamageScale`): the
	 * coordinating session ruled that tier 2's arena boss holds tier 1's ratio to the tier's own Common Imp on the boss
	 * floor, and 1.89 is that ratio's figure. Three significant figures. `docs/DECISIONS.md`, 2026-12-19.
	 *
	 * 1.89 IS HELD, NOT FITTED, under the end-of-tier rule written above the damage table: the coordinating session
	 * ruled on 2026-12-19 that the boss's health stays where it was, because that rule's health figure rests on the
	 * model's weakest part, the player's damage growth across a tier. In the model the tier 2 fight then runs about 1.9
	 * times as long as tier 1's. `docs/DECISIONS.md`, 2026-12-19, "Tier 2's Cataclysm boss hits harder".
	 *
	 * TIERS 3 TO 8 SCALED FROM TIER 2 SINCE 2026-12-21, with the tiers' ordinary enemies
	 * (`UCataclysmEnemyScore::DamageScaleFromThirdTier`): each tier's arena boss has 1.485 times the health of the tier
	 * before's, the same rise as its Common, so the fight against the carried character lasts x1.10 as long a tier.
	 * Gatekeeper rung, Pillar, three significant figures. The project owner: "the t2 difficulty felt good. Probably good
	 * to scale it through the rest of the tiers". Five until then, which gave tier 3's boss 4.4 times tier 2's health.
	 * `docs/DECISIONS.md`, 2026-12-21.
	 *
	 * Written by `GiveTheArenaBossItsContributions`, never on a restored boss, whose saved health already holds it.
	 */
	static constexpr float CataclysmArenaBossHealthMultiplierByTier[8] = { 1.75f, 4.44f, 3.94f, 5.5f, 5.9f, 6.2f, 6.55f, 6.7f };

	/**
	 * AND EVERY ARENA BOSS'S ATTACK DAMAGE IS MULTIPLIED BY THIS: 0.053 at tier 1, then 0.05, 0.0234, 0.0191, 0.0198,
	 * 0.0204, 0.0207 and 0.0207 at tiers 2 to 8 since 2026-12-30. Every arena of every Cataclysm, at both rungs.
	 *
	 * SINCE 2026-12-30, FROM THE OWNER'S PLAY: from tier 2 on, no blow of a last boss took more than 3% of the owner's
	 * character. The figures are set by the plain hit they give, at the Boss rung on the Pillar: about 152 at tier 2, 181 at
	 * tier 3 and 282 at tier 4, then about 1.54 times the tier before's, the rise the ordinary enemies have. A critical 1200%
	 * blow is then to land 25 to 36% of the owner's pool at tier 2, 26 to 80% at tier 3 and 42 to 90% at tier 4, by the share
	 * each boss's blows landed in the logs: the ruling of 2026-12-18 below, a big critical at about 85%, is the ceiling.
	 * The coordinating session's ruling, and its second of the same day for tier 2, 0.05 where the first said 0.0366: the
	 * owner's rule of 2026-12-19 below is that tier 2's boss hits harder than tier 1's a character that has geared up.
	 * `docs/DECISIONS.md`, 2026-12-30.
	 *
	 * WHAT CAME BEFORE, 0.00807 at tier 2 and 0.00956, 0.0105, 0.0109, 0.0112, 0.0114 and 0.0114 at tiers 3 to 8 included.
	 * The owner's ruling of 2026-12-18: "Size the big attacks so a fresh tier 1
	 * end-game character survives one hit from full, but not two", then, for the bosses' critical strikes, "Keep crits,
	 * and lower damage so even a critical big hit lands about 85%".
	 *
	 * THE ARITHMETIC, a judgement fitted to one character (`docs/DECISIONS.md`, 2026-12-18): the owner's character held
	 * 708 health and energy shield and let 0.915 of a boss's blow through; the Gatekeeper row's critical strike is 250%,
	 * so a critical 1200% blow is 30 hits of 100%, and a hit of 100% sent 415 at tier 1 at the Cataclysm Boss rung with
	 * that run's x1.02 contributions. 0.85 x 708 / 0.915 / 30 / 415 = 0.0528, rounded to 0.053: a critical 1200% blow then
	 * lands about 85% of the pool and a normal one about 34%.
	 *
	 * 0.0946 AT TIER 2 SINCE 2026-12-19, by the END-OF-TIER RULE: the tier N boss is as dangerous to the character that
	 * has finished tier N as tier 1's boss is to the character that has finished tier 1. The measure is its biggest
	 * critical blow (1200% at the Gatekeeper's 250% critical) as a share of that character's pool, each character wearing
	 * its tier's dropped gear: tier 1's boss at level 18 lands 0.821, and 0.10005 gave tier 2's boss the same at level 31
	 * on the flat tier 2 damage scale of 0.0208, a plain hit of about 30.4, 1.44 times tier 1's 21.05. The project owner,
	 * 2026-12-19: "the t2 boss definitely should be hitting harder than a t1 boss as you'll be gearing up through the
	 * tier." The figure is set by that plain hit: tier 2's Pillar scale is 0.0220 since tier 2 rose by ring later that
	 * day, so 0.10005 x 0.0208 / 0.0220 = 0.0946 keeps it. It was 0.0699 earlier the same day, tier 1's ratio to the
	 * tier's own Common Imp, which gave the boss tier 2's opening cut. Three significant figures.
	 *
	 * 0.00807 AT TIER 2 SINCE 2026-12-20, by the same plain hit: the Pillar's tier 2 scale rose from 0.0220 to 0.258 when
	 * the owner chose "Flat 11.7x now" for tier 2's ordinary enemies, and the coordinating session ruled that the arena
	 * boss's plain hit stays where it shipped. 0.0946 x 0.0220 = 0.0020812 and 0.00807 x 0.258 = 0.0020821, 1.0004 of it.
	 * The fit's 0.0076 was offered first and left it 0.942 of the shipped hit, which the ruling did not accept.
	 *
	 * TIERS 3 TO 8 SCALED FROM TIER 2 SINCE 2026-12-21, as the health table above: each tier's arena boss's plain hit is
	 * 1.5435 times the tier before's, the same rise as its Common, so every boss hits harder than the last, as the owner
	 * ruled on 2026-12-19. Gatekeeper rung on the Pillar at `DamageScaleFromThirdTier`'s Pillar row, the Cataclysm Boss
	 * rung's cut folded in, three significant figures: tiers 7 and 8 both round to 0.0114 and tier 8's hit is still the
	 * larger, by its higher score. Nothing until then, which made tier 3's boss hit 441 times tier 2's.
	 * `docs/DECISIONS.md`, 2026-12-21.
	 *
	 * Written by `GiveTheArenaBossItsContributions` with the contributions' damage, never on a restored boss, whose saved
	 * attack damage already holds it.
	 */
	static constexpr float CataclysmArenaBossDamageMultiplierByTier[8] = { 0.053f, 0.05f, 0.0234f, 0.0191f, 0.0198f, 0.0204f, 0.0207f, 0.0207f };

	/** The tables' figures at this tier, held to tiers 1 to 8. */
	static float CataclysmArenaBossHealthMultiplier(int32 Tier);
	static float CataclysmArenaBossDamageMultiplier(int32 Tier);

	/**
	 * WHICH CATACLYSM THE CATACLYSM BOSS ON THIS FLOOR BELONGS TO, AND SO WHICH BOSS IT IS. Issue #3037, slices S3 and
	 * S4. THE ONE PLACE THAT DECIDES IT.
	 *
	 * The arena's own Cataclysm, `FCataclysmDungeon::Arenas` at this floor: the oldest active Cataclysm's in the first
	 * arena and the newest's in the last (the coordinating session's answer of 2026-12-04, Q4). The Cataclysm that sent
	 * the dungeon (`DungeonCataclysm`) when the bound dungeon has no arena for this floor, and `None` when nobody sent
	 * it: a floor built with no empire behind it.
	 */
	ECataclysmType CataclysmTheBossBelongsTo() const;

	/** `CataclysmBossNow` of the dungeon game mode of `WorldContext`'s world, or null: what the HUD's boss bar reads. */
	static class ACataclysmEnemyCharacter* CataclysmBossIn(const UObject* WorldContext);

	/**
	 * The class the Cataclysm Boss of `Cataclysm` is: the Psyker for the Demonic Cataclysm, the Gatekeeper of the graveyard
	 * for Death, the Warlord for War, the Void Nexus for the Void, and the plain Gatekeeper for every other, whose own boss
	 * is not built yet. Judgement of 2026-12-04: `None` takes the Gatekeeper, so a boss floor built with no empire behind it
	 * is the floor it always was.
	 */
	static TSubclassOf<class ACataclysmEnemyCharacter> CataclysmBossClassFor(ECataclysmType Cataclysm);

	/**
	 * The class a saved creature comes back as in place of its archetype's, or null for its archetype's: the Cataclysm
	 * Boss's class (`CataclysmBossClassFor`) for the saved Gatekeeper at `CataclysmBossRungHere` on
	 * `IsTheCataclysmBossFloor`, which is the creature `SpawnPlacedCreature` made that class: the Cataclysm Boss rung
	 * in the last arena and the Boss rung in every earlier one, since slice S3. Its record names the
	 * Gatekeeper's archetype row, which the Psyker reads. Issue #3037, slice S4.
	 */
	TSubclassOf<class ACataclysmEnemyCharacter> ClassToRestore(const struct FCataclysmSavedCreature& Saved) const;

	/**
	 * Whether the Cataclysm Boss seals the stairs: on its floor, while it stands. Ruling R5 of 2026-11-02 by the
	 * coordinating session: "the last floor's stairs stay sealed until the Cataclysm Boss dies". Those stairs are the
	 * way out that clears the dungeon, so the seal holds back the clear, as the Heavenly Core's does. THE LAST FLOOR
	 * IS SEALED HERE, as the Core seals it and unlike every modifier row that seals the stairs.
	 */
	bool CataclysmBossSealsTheStairs() const;

	// ----------------------------------------------------------------------
	// A Rift's four altars: the Demonic Quest dungeon, issue #51 slice B1
	// ----------------------------------------------------------------------
	//
	// THE OWNER'S RULINGS OF 2026-11-24 (issue #51): a Rift is the Demonic Quest dungeon ("Rift = Quest dungeon
	// (Recommended)"), and its four altars stand "One per floor, spread (Recommended)": altar i on floor
	// ceil(i x floors / 4), the rest on the last floor of a Rift of fewer than four floors. "An altar does not attack,
	// has the floor boss's health, and seals its floor's stairs while it stands, as the Heavenly Core does. The Rift is
	// sealed when the last altar falls and the boss is dead." Sealing it is clearing it, which `ClearEmpireDungeon`
	// already credits as one of Demonic's quest objectives. AND LATER THAT DAY: "A Rift is a Quest dungeon of exactly 4
	// floors, one altar on each floor". Its depth is set on the empire side (slice B2), so this reads whatever depth the
	// bound dungeon has and spreads the four by `FCataclysmDungeonFloorRules::RiftAltarFloor`: one a floor at four.

	/**
	 * Whether the dungeon being walked is a Rift: the empire dungeon bound to this level answers
	 * `FCataclysmDungeon::IsARift`, a Quest dungeon Demonic sent. False with nothing bound, which is the sandbox.
	 * Read off the bound dungeon and not copied onto the game mode, so nothing is left to reset when the walk ends.
	 */
	bool IsARift() const;

	/**
	 * Whether this is the floor of the Siege Commander: the last one of a Quest dungeon War sent whose floors are the
	 * battlefield. It is a field of his own (`FCataclysmCommandersField`) with nobody on it but him and two squads.
	 */
	bool IsTheSiegeCommandersFloor() const;

	/** Whether the dungeon is one that ends on that floor, whatever floor the player is on. */
	bool EndsOnTheSiegeCommandersField() const;

	/** The next free number of a squad (`ACataclysmEnemyCharacter::PackGroup`), for one that is called while the floor is played. */
	int32 NextSquadsGroup();

	/**
	 * Puts a soldier the Siege Commander called onto the floor: at the Common rung, with the floor's own figures, worth nothing,
	 * and saved as what it is (`NoteACalledCreature`). `Group` is its squad or INDEX_NONE. Null without a floor.
	 */
	ACataclysmEnemyCharacter* CallASoldier(ECataclysmDungeonCreature Kind, const FVector& OnTheFloor, int32 Group);

	// ----------------------------------------------------------------------
	// A Hollow's seals: the Void's Quest dungeon, since 2026-12-23
	// ----------------------------------------------------------------------

	/** Whether the dungeon being walked is a Hollow: `FCataclysmDungeon::IsHollow`. False with nothing bound, as `IsARift`. */
	bool IsAHollow() const;

	/** One seal of a Hollow's floor: its rules, its cell and what is seen of it. */
	struct FHollowSealHere
	{
		FCataclysmHollowSeal Rules;
		FIntPoint Cell = FIntPoint(INDEX_NONE, INDEX_NONE);
		TWeakObjectPtr<ACataclysmHollowSeal> Body;
		/** Who comes in its waves, in order, each with its rung. Drawn from the floor's seed, so a load draws the same. */
		TArray<FCataclysmEnemyPlacement> Roster;
		/** The cracks of one of its waves, and of which. */
		TArray<FIntPoint> Cracks;
		int32 CracksOfWave = INDEX_NONE;
	};

	/** This floor's seals, in the order they were placed. Empty outside a Hollow. */
	const TArray<FHollowSealHere>& HollowSealsNow() const { return HollowSeals; }

	/** How many of them are shut. */
	int32 HollowSealsShut() const;

	/**
	 * Whether this floor's seals hold the stairs: until the last is shut. False where none could be placed, so a floor is not
	 * shut for ever.
	 */
	bool HollowSealsSealTheStairs() const;

	/** Whether the last floor's boss sleeps: until every seal is shut and `FCataclysmHollowSeal::BossWakesSeconds` more. */
	bool HollowsBossSleeps() const;

	/** The cells kept free round the seals: each one's 3 by 3. */
	TSet<FIntPoint> CellsRoundTheHollowsSeals() const;

	/** How many creatures and voidlings are still to rise from a mark on the floor. */
	int32 HollowStillToRise() const { return HollowRising.Num(); }

	/** How many creatures of the seals' waves are alive on this floor. */
	int32 HollowWaveCreaturesAlive() const;

	/** And how many are still to come: under a mark, or waiting below for room or for their turn. */
	int32 HollowWaveCreaturesToCome() const;

	/**
	 * What `StairsSealedBy` names while a seal is open, and the key the floor panel lists a Hollow's line by
	 * (`UCataclysmFloorModifierPanelLayout::HollowKey` is the same text). Not a row of the modifier table.
	 */
	static constexpr const TCHAR* HollowSealKey = TEXT("Hollow_Seal");

	/** The line over the game: how many seals are shut, or nothing once all are and the boss is awake. */
	FString HollowGoalLine() const;

	/** What to do, until the first seal of the dungeon's first floor is shut; and that the boss sleeps, on its floor. */
	FString HollowHelpLine() const;

	/** The seal the bar shows: the one stood on, or the one furthest on. Null while none is neither open nor shut. */
	const FCataclysmHollowSeal* HollowSealOnTheBar() const;

	// ----------------------------------------------------------------------
	// War's siege: the army on its first three floors, and four weapons on each of the next four. 2027-01-01
	// ----------------------------------------------------------------------

	/** One weapon of this floor, in the order of the plan's gun pits. */
	struct FSiegeWeaponHere
	{
		ECataclysmSiegeWeapon Kind = ECataclysmSiegeWeapon::Bombard;
		TWeakObjectPtr<class ACataclysmSiegeWeaponCharacter> Body;
		/** Where it stands or stood, on the floor. */
		FVector Where = FVector::ZeroVector;
	};

	/** What this floor of War's siege asks, or nothing. */
	ECataclysmSiegePart SiegePartHere() const { return FloorBrief.Siege; }

	/** How many stood on an army's floor at the start, and how many of them have fallen. ONE THAT IS GONE COUNTS AS FALLEN, however it went. */
	int32 SiegeArmyStarted() const { return SiegeArmyAtTheStart; }
	int32 SiegeArmyFallen() const;

	const TArray<FSiegeWeaponHere>& SiegeWeaponsNow() const { return SiegeWeapons; }
	static bool SiegeWeaponStands(const FSiegeWeaponHere& Weapon);
	int32 SiegeWeaponsDestroyed() const;

	/** Whether the army or the weapons hold this floor's stairs. Not where nobody stood or no weapon could be placed: no floor is shut for ever. */
	bool SiegeSealsTheStairs() const;

	/** What `StairsSealedBy` names then, and the key of the siege's line in the floor panel (`UCataclysmFloorModifierPanelLayout::SiegeKey`). */
	static constexpr const TCHAR* SiegeSealKey = TEXT("War_Siege");

	/** The line over the game and the one under it, each empty where there is nothing to say; and how far the army has fallen, or below 0. */
	FString SiegeGoalLine() const;
	FString SiegeHelpLine() const;
	float SiegeBarShare() const;

	/** How long it is said that the stairs are open. */
	static constexpr float SiegeOpenSaidSeconds = 6.0f;

	/** The ordinary hit of an Elite of this floor, which a weapon's damage is a share of; and what a weapon's body holds. */
	float SiegeEliteHit() const;
	float SiegeWeaponHealth() const;

	/** The shot under way, or none. */
	class ACataclysmSiegeShot* SiegeShotNow() const;

	// ----------------------------------------------------------------------
	// A finished floor of a Quest dungeon, since 2026-12-23
	// ----------------------------------------------------------------------
	//
	// THE COORDINATING SESSION, 2026-12-23: "ONE rule for every Quest dungeon with floors that are finished one by one: each
	// finished floor drops one item, one rarity below the tier's best, where it was finished. So the Hollow's seals, the
	// Rift's altars, and later War's siege floors. Not Death's, which is one fight."

	/**
	 * Whether this floor's own quest is done: a Rift's altars placed here all fallen, or a Hollow's seals shut; and in both no
	 * boss standing that holds the stairs. False on a floor that asks nothing, a Rift's without an altar among them.
	 */
	bool IsTheQuestFloorDone() const;

	/** Whether it was done and paid for. Saved with the floor, so a load does not pay a second time. */
	bool IsTheQuestFloorFinished() const { return bQuestFloorFinished; }

	/** Mixed into the floor's seed for the finished floor's item. The letters "done". */
	static constexpr int32 QuestFloorDropsSalt = 0x646F6E65;

	/** Mixed into the floor's seed for a seal's waves, and where their places among the floor's placements begin. */
	static constexpr int32 HollowWavesSalt = 0x77617665;
	static constexpr int32 HollowPlacesFrom = 100000;
	static constexpr int32 HollowPlacesASeal = 1000;

	/**
	 * THE LICH'S RAISE THE FALLEN, 2026-11-26: how many of this floor's deaths it could raise lie within `RadiusCm` of
	 * `At`, and raising up to `Most` of them, the most recent first. Each comes back where it fell as a Common of its own
	 * kind at `ACataclysmLichCharacter::RaisedHealthShare` of its health, marked risen so it pays nothing, and its
	 * record is spent so a death is raised at most once, whichever Lich raises it. Returns how many stood up.
	 *
	 * THE RECORD IS ITS OWN, kept apart from Echoes of the Past (which holds no positions and keeps the LAST floor's
	 * dead) and from the Necromancer's player-owned remains. See `NoteDeathForRaiseTheFallen`.
	 */
	int32 FallenToRaiseNear(const FVector& At, float RadiusCm) const;
	int32 RaiseTheFallenNear(ACataclysmEnemyCharacter* Raiser, const FVector& At, float RadiusCm, int32 Most);

	/** How many deaths this floor's record holds, spent or not. For the tests. */
	int32 FallenRecordedThisFloor() const { return FallenThisFloor.Num(); }

	/**
	 * Whether the dungeon being walked is an Abomination lair: `FCataclysmDungeon::IsALair`, a Quest dungeon Death sent.
	 * False with nothing bound. Read off the bound dungeon, as `IsARift` is. Issue #51 slice B5.
	 */
	bool IsALair() const;

	/**
	 * How many of the Rift's altars this floor holds by the ruling, `FCataclysmDungeonFloorRules::RiftAltarsOnFloor`
	 * for the bound dungeon's floors and the floor being walked; nought outside a Rift and on the dark floor a fall leads
	 * to, which carries the number of the floor its stairs lead to and is not that floor.
	 */
	int32 RiftAltarsOnThisFloor() const;

	/**
	 * What `StairsSealedBy` names while an altar stands on this floor, and the key the floor panel lists the Rift's
	 * line by (`UCataclysmFloorModifierPanelLayout::RiftAltarsKey` is the same text). Not a row of the modifier table.
	 */
	static constexpr const TCHAR* RiftAltarsSealKey = TEXT("Rift_Altars");

	/** What `StairsSealedBy` names while the boss of a Rift's last floor stands. Not a row of the modifier table. */
	static constexpr const TCHAR* RiftBossSealKey = TEXT("Rift_Boss");

	/** Mixed into the floor's seed for where a Rift's altars stand, as the Heavenly Core's salt is. The letters "altr". */
	static constexpr int32 RiftAltarCellsSalt = 0x616C7472;

	/** The Rift's altars on this floor still standing, in the order they were placed. */
	TArray<ACataclysmEnemyCharacter*> RiftAltarsStandingNow() const;

	/** How many altars this floor placed: `RiftAltarsOnThisFloor`, or fewer when the floor had no room for them all. */
	int32 RiftAltarsPlacedHere() const { return RiftAltarsHere.Num(); }

	/**
	 * How many of the Rift's four altars have fallen: every altar of the floors above this one, and those of this floor
	 * that no longer stand. AN ALTAR THE FLOOR HAD NO ROOM FOR COUNTS AS FALLEN, as a floor whose Cataclysm Boss could
	 * not be placed is not sealed: a seal nothing can lift would leave the Rift unbeatable. Nought outside a Rift.
	 */
	int32 RiftAltarsFallen() const;

	/** Whether an altar stands on this floor, which seals its stairs: the last floor's too, whose stairs clear the Rift. */
	bool RiftAltarsSealTheStairs() const;

	/**
	 * The boss of a Rift's last floor while it stands, or null: the Gatekeeper the population placed at that floor's
	 * exit, while it is valid and not dead. Any death ends it, whoever dealt it, as the Cataclysm Boss's does. A creature
	 * that rises from it afterwards (Dead Rising) is a new creature and is not it.
	 */
	class ACataclysmEnemyCharacter* RiftBossNow() const;

	/**
	 * Whether the boss of a Rift's last floor seals the stairs: on that floor, while it stands. "The Rift is sealed when
	 * the last altar falls and the boss is dead" -- so the stairs that clear it wait for both. A floor whose boss could
	 * not be placed is not sealed by it.
	 */
	bool RiftBossSealsTheStairs() const;

	/**
	 * What `StairsSealedBy` names while a boss floor's placed Boss stands, and the key the floor panel lists its line by
	 * (`UCataclysmFloorModifierPanelLayout::FloorBossKey` is the same text). Not a row of the modifier table. Issue #3047
	 * B-2, the owner's ruling of 2026-12-02: "in Elite dungeons the stairs should be disabled until the boss is beaten on
	 * each floor, and same for normal dungeons for the final floor. This rule obviously doesn't apply to horde dungeons."
	 */
	static constexpr const TCHAR* FloorBossSealKey = TEXT("Floor_Boss");

	/** The floor's placed Boss (`FloorBoss`) while it is valid and not dead, or null. Issue #3047 B-2. */
	class ACataclysmEnemyCharacter* FloorBossNow() const;

	/**
	 * Whether `Creature` is of a kind that stands as a floor's boss: a Gatekeeper, or a War creature at the Boss rung or
	 * above (War's Champion, a Centurion: War creature squads slice S2, 2026-12-12). Where there is no placement to ask,
	 * on a load and for Nothing Is Forgotten. A War squad never draws the Boss rung (`HighestWarSquadRung`), so on a War
	 * floor only the Champion answers yes. The Warlord answers yes as a Gatekeeper; the callers leave out an arena.
	 */
	static bool CouldBeTheFloorsBoss(const class ACataclysmEnemyCharacter& Creature);

	/**
	 * Whether this floor's placed Boss guards its stairs: a floor whose brief puts a boss at the exit, which is every
	 * floor of an Elite dungeon and the last floor of any other. NOT A HORDE FLOOR, which the owner excludes and which has
	 * no stairs. NOT THE CATACLYSM BOSS FLOOR NOR A RIFT'S LAST FLOOR, whose boss already seals the way out under its own
	 * key (`CataclysmBossSealKey`, `RiftBossSealKey`), so each boss gives one key; the coordinating session's ruling of
	 * 2026-12-09. Never the dark floor, which has no boss. True whether or not the boss still stands.
	 */
	bool FloorBossGuardsTheStairsHere() const;

	/**
	 * Whether the floor's placed Boss seals the stairs: `FloorBossGuardsTheStairsHere`, while it stands. A floor whose
	 * boss could not be placed is not sealed by it, as the Cataclysm Boss's and a Rift's are not: a seal nothing can lift
	 * would leave the dungeon unbeatable. Issue #3047 B-2.
	 */
	bool FloorBossSealsTheStairs() const;

	/**
	 * The health a Rift's altar is given: the floor boss's, `ACataclysmGameMode::GatekeeperHealth`, at Common, as the
	 * Heavenly Core's (`HeavenlyCoreHealth`), whose ruling of 2026-10-22 the owner's "has the floor boss's health" names.
	 */
	float RiftAltarHealth() const { return GatekeeperHealth; }

	/**
	 * The health a Heavenly Core is given: the floor boss's,
	 * `ACataclysmGameMode::GatekeeperHealth`, at Common. Ruled 2026-10-22,
	 * "that depth's floor boss's health"; no creature's health grows with
	 * depth in the game, so this is the boss's at every depth, and its rung
	 * is not rolled.
	 */
	float HeavenlyCoreHealth() const { return GatekeeperHealth; }

	/**
	 * What a Divine Edict's numbers are multiplied by on the floor being
	 * walked: `UCataclysmDungeonModifierRules::EdictStrengthOn` for an
	 * Ascendant -- the floor's number, and whether the Heavenly Core stands
	 * on it -- and 1 everywhere else, which is the base strength an Edict left
	 * on a city is carried at. Since 2026-10-22.
	 */
	float EdictStrengthHere() const;

	/**
	 * Singularity Wells: a well at this point dealing this much a second, as the rule places one -- typed by its row,
	 * burning once a second with the others, turning projectiles -- and counted toward the cap. Public so a test can
	 * place one where it means to. Null when the row will not load or nothing could be spawned. Issues #1605, #41.
	 */
	class ACataclysmGroundZone* PlaceASingularityWellAt(const FVector& Where, float DamagePerSecond);

	/** Infernal Rain, for tests: the fireballs still falling, and the points their patches will be placed at. */
	TArray<class ACataclysmProjectile*> InfernalRainFireballsFalling() const;
	TArray<FVector> InfernalRainLandingPoints() const;
	TArray<class ACataclysmGroundZone*> InfernalRainPatchesNow() const;

	/**
	 * Sanctioned Passage, for the panel and tests: the Divine Gate standing, or null; whether its channel has begun; the
	 * seconds channelled; and whether it seals the stairs. Issues #1820 and #41.
	 */
	class ACataclysmFloorObject* DivineGateNow() const;
	bool DivineGateChannelBegun() const { return bDivineGateChannelling; }
	float DivineGateSecondsChannelled() const { return DivineGateSeconds; }
	bool SanctionedPassageSealsTheStairs() const;

	/**
	 * Lightforged Walls, for the panel and tests: how many creatures the floor placed still stand -- in the floor's
	 * creatures, not raised by a rule, able to be hurt and not the player's follower -- and whether they seal the
	 * stairs. Issues #1820 and #41.
	 */
	int32 LightforgedWallsStanding() const;
	bool LightforgedWallsSealTheStairs() const;

	/**
	 * Whether a Horde arena's last wave still holds its stairwell shut: the wave of a dungeon's last floor, while the
	 * arena is not yet cleared (`bHordeArenaCleared`). The stairwell opens when none of that wave is left alive
	 * (`BringTheNextWaveIn`). Never in the sandbox, whose waves have no last.
	 */
	bool HordeLastWaveHoldsTheStairwell() const;

	/**
	 * THE RULES THAT HOLD THE STAIRS BY A COUNT OF CREATURES, for the floor map's direction arrow. Answers the most
	 * creatures still to be slain under any of them that holds the way out now, and puts in `OutCounted` every creature
	 * standing that any of them counts; nought and none when none holds it. The rules: Blood Gates (the kills still
	 * needed, `BloodGatesOpenAt` of the placed count less the kills), Lightforged Walls and the dark floor (the floor's
	 * own creatures standing, `LightforgedWallsStanding`), and a Horde arena's last wave (its creatures alive and still
	 * to arrive). THE MOST, NOT THE SUM, so the arrow shows only when every count rule holding the stairs is within its
	 * threshold: the coordinating session's judgement of 2026-12-16 (docs/DECISIONS.md, the floor map's objectives).
	 */
	int32 KillsStillNeededForTheStairs(TArray<ACataclysmEnemyCharacter*>& OutCounted) const;

	/**
	 * Rule of Chaos, for the panel, the stairs and tests: the rule change this floor drew, one of
	 * `FCataclysmDungeonFloorRules::RuleOfChaos...`; whether its change "the stairs open by time" seals the stairs
	 * right now; and the whole seconds left until they open, rounded up, nought once they are open. Issues #1820 and
	 * #41.
	 *
	 * THE SEAL IS BY TIME ALONE: the floor's own clock, `SecondsOnThisFloor`, against
	 * `UCataclysmDungeonModifierEffects::RuleOfChaosStairsOpenAfterSeconds`, whatever has or has not been slain. Not on
	 * a Horde floor, which has no stairs, and not on the last floor, whose way out no row seals.
	 */
	int32 RuleOfChaosChangeNow() const { return FloorBrief.RuleOfChaosChange; }
	/** And how many of the player's kills on this floor cleared the cooldowns, under its change to skill behaviour. */
	int32 RuleOfChaosKillsCount() const { return RuleOfChaosKills; }
	bool RuleOfChaosSealsTheStairs() const;
	int32 RuleOfChaosStairsSecondsLeft() const;

	/**
	 * Lightforged Walls' sections, for the panel, the enemy modifiers and tests. Issues #1820 and #41. Ruled
	 * 2026-10-08, each a labelled judgement by the coordinating session under the owner's delegation.
	 *
	 * `FloorGetsSections` IS THE ONE CONDITION: the floor carries Lightforged Walls or Fragmented Reality, its plan
	 * is Halls and it is not a Horde arena. On every other floor Lightforged
	 * Walls is the sealed stairs only and Fragmented Reality does nothing. BARRIERS STAND ONLY ON A FLOOR CARRYING
	 * LIGHTFORGED WALLS: with Fragmented Reality alone the sections are planned and nothing is closed.
	 * `FloorSectionsNow` is what the search found for this floor, with no boundaries when it found none or was not
	 * asked. A BARRIER is the cells of one boundary closed with pillars: barrier i lies between sections i and i + 1,
	 * and the last section has none, the stairs being its seal.
	 *
	 * `StandingInSection` counts the creatures the floor placed in a section that still stand, by
	 * `IsOneOfTheFloorsOwnStanding`. A creature a rule adds later carries no section and is counted in none.
	 * `LightforgedWallsSectionHeld` is the lowest-numbered section whose barrier is closed and which still holds one,
	 * or `INDEX_NONE`. `ClosedSectionBarrierCells` is the cells of every barrier still closed.
	 * `AClosedBarrierStandsBetween` is true when both creatures carry a section, the sections differ, and any barrier
	 * between those two sections is closed; a creature with no section is never parted from anything.
	 */
	bool FloorGetsSections(const FCataclysmFloorPlan& Plan) const;

	/**
	 * `FloorGetsSections` asked of the brief alone, before the floor is carved: the same condition with the brief's
	 * layout in place of the plan's. The floor generator is asked to keep the stairs at the far end of a floor this
	 * answers yes for, because the section search is built on that. Issue #3036.
	 */
	bool FloorWantsSections() const;

	/**
	 * Whether the dungeon carries a row that works only on a Halls floor: gated shortcuts (Warzone Control Points,
	 * Soul Chains, The Labrynth) or sections (Lightforged Walls, Fragmented Reality). Such a dungeon is never carved
	 * as caverns. Issue #3036.
	 */
	static bool ModifiersNeedHalls(const TArray<FName>& Modifiers);
	const FCataclysmFloorSections& FloorSectionsNow() const { return FloorSections; }

	/**
	 * Siege Lines on this floor (`UCataclysmDungeonModifierEffects::SiegeLinesKey`): the cells its barricades hold,
	 * its gaps, the group of the floor's creatures moved to each gap (`INDEX_NONE` for none), how many barricades
	 * stand, and how many of its pillars stand. All empty or 0 on a floor where it does nothing.
	 */
	const TArray<FIntPoint>& SiegeLinesBarricadedNow() const { return SiegeLineCells; }
	const TArray<FIntPoint>& SiegeLinesGapsNow() const { return SiegeLineGaps; }
	const TArray<int32>& SiegeLinesGroupAtGapNow() const { return SiegeLineGroupAtGap; }
	int32 SiegeLinesBarricadesNow() const { return SiegeLineBarricades; }
	int32 SiegeLinePillarsStanding() const;
	bool SectionBarrierIsClosed(int32 Barrier) const
	{
		return SectionBarrierClosed.IsValidIndex(Barrier) && SectionBarrierClosed[Barrier];
	}
	int32 StandingInSection(int32 Section) const;
	int32 LightforgedWallsSectionHeld() const;
	TArray<FIntPoint> ClosedSectionBarrierCells() const;

	/**
	 * The cells of one boundary that no other boundary of this floor holds. Issues #1820 and #41. Ruled 2026-10-08.
	 *
	 * TWO BOUNDARIES MAY SHARE CELLS: the search closes the cells of both together and nothing makes them apart. A
	 * CELL TWO BARRIERS HOLD CARRIES ONE PILLAR AND STAYS CLOSED UNTIL BOTH HAVE OPENED. Opening a barrier opens only
	 * those of its cells that no still-closed barrier holds. A FLOOR ON WHICH A BOUNDARY HAS NO CELL OF ITS OWN GETS
	 * NO SECTIONS, because opening that barrier would open nothing. `ClosedSectionBarrierCells` names a shared cell
	 * once.
	 */
	TArray<FIntPoint> CellsOnlyBarrierHolds(int32 Barrier) const;
	bool AClosedBarrierStandsBetween(const ACataclysmEnemyCharacter* One, const ACataclysmEnemyCharacter* Other) const;

	/**
	 * The floor's plan with the cells of every section barrier still closed made walkable: the whole floor as the
	 * generator gave it, before any barrier closed. A copy; the floor's own plan is not changed. Issues #1820 and #41.
	 * Ruled 2026-10-08.
	 *
	 * NOT "THE FLOOR AS IT IS ON THE SAME SEED WITHOUT SECTIONS", which this said until the A+B-1 window of 2026-12-03.
	 * Since issue #3036 a floor that will be divided into sections keeps its stairs at the far end and the same seed
	 * without them puts the stairs partway along (`FloorRequestFor`), so the two are different floors. What this is for
	 * is unchanged: an answer for the whole floor rather than for its open sections alone.
	 *
	 * `FloorPopulationNow` IS THE ONE WAY THIS GAME MODE ASKS THE POPULATOR ANYTHING. The populator places only where
	 * the entrance can be walked from, so asked about the plan as it stands on a floor with a sealed section it would
	 * answer for the open sections alone. Asked through this it answers for the whole floor: when the floor's own
	 * creatures are placed, with `NoCreatureOn` the cells of every boundary, and when a rule asks during play which
	 * kinds the floor holds, with nothing barred. On a floor with no barrier closed it is the populator asked about
	 * the plan, as before.
	 */
	FCataclysmFloorPlan PlanWithSectionBarriersOpen() const;
	FCataclysmFloorPopulation FloorPopulationNow(const TSet<FIntPoint>& NoCreatureOn = TSet<FIntPoint>()) const;

	/**
	 * Angelic Wardens, for the panel and tests. Issues #1820 and #41. Ruled 2026-10-08, each a labelled judgement by
	 * the coordinating session under the owner's delegation; see `UCataclysmDungeonModifierEffects::AngelicWardensKey`.
	 *
	 * `AngelicStatueCellsStanding` is the cells of the statues not yet woken. `AngelicWardensNow` is the woken
	 * wardens that still stand; a slain one is not among them.
	 *
	 * `PlaceAnAngelicStatueOn` IS THE ONE WAY A STATUE IS PLACED, and public so a test can place one where it means
	 * to. It asks `AnObstacleMayClose` about the one cell, from the floor's entrance, with the cells
	 * `CellsHeldOrWarned` names held, and answers false when that refuses. Otherwise the cell is Solid in the plan, a
	 * raised pillar in the row's colour stands on it, and the statue remembers the section of its cell.
	 *
	 * `AClosedBarrierStandsBetweenSections` is `AClosedBarrierStandsBetween`'s question asked of two section
	 * numbers: true when both are sections, they differ, and any barrier between them is closed.
	 */
	TArray<FIntPoint> AngelicStatueCellsStanding() const;
	TArray<ACataclysmEnemyCharacter*> AngelicWardensNow() const;
	bool PlaceAnAngelicStatueOn(FIntPoint Cell);
	bool AClosedBarrierStandsBetweenSections(int32 One, int32 Other) const;

	/**
	 * A divine law broken at `At`: the nearest Angelic Warden statue still standing wakes, unless a closed barrier stands
	 * between its section and the section of `At`'s cell, ONE STATUE FOR EACH CALL, at any distance. Answers how many
	 * woke, 0 or 1. Nothing on a floor with no statue standing. 2026-10-23, G7c.
	 *
	 * THE DESIGN: "Where the dungeon also carries Angelic Wardens, which animate when the player violates 'divine
	 * laws', breaking a punishing Edict counts as violating a divine law" (`docs/Cataclysm_GDD_v2.md`, Heaven's
	 * Wrath). RULED 2026-10-23, the four violations and their callers: the Edict of Abstinence's payment
	 * (`UCataclysmSkillTemplate::PayHealthCost`); the Edict of Vigil's smite being called (`StepEdictOfVigil`); and,
	 * from the skill-used notice (`NoteSkillUseForDivineLaws`), a movement skill under the Edict of Stillness, whose
	 * slow it brings on, and a skill with a cooldown under the Edict of Patience, which lengthens that cooldown. The
	 * Edicts of Silence, Temperance and Humility forbid and cannot be broken. The Edict of Tithe is not counted: paying
	 * it ends the floor.
	 *
	 * THE NEAREST, FLAT FROM THE MIDDLE OF EACH STATUE'S CELL, with the barrier test the two older triggers ask
	 * (`WakeTheAngelicStatuesNear`), and with no distance limit, ruled 2026-10-23. PUBLIC BECAUSE THE ABILITY CALLS IT.
	 */
	int32 NoteDivineLawViolated(const FVector& At);

	/** The Edict of Vigil, for tests: the smite's mark while it counts down, or null. 2026-10-23, G7c. */
	class ACataclysmGroundZone* EdictOfVigilMarkNow() const;

	/**
	 * Fragmented Reality, for the panel and tests. Issues #1820 and #41. Ruled 2026-10-08, each a labelled judgement
	 * by the coordinating session under the owner's delegation; see
	 * `UCataclysmDungeonModifierEffects::FragmentedRealityKey`.
	 *
	 * `FragmentedRealitySectionNow` is the section of this floor that is Fragmented, decided when the floor's
	 * sections are planned, or `INDEX_NONE` on a floor that does not carry the row or has no sections.
	 * `FragmentedRealityPairNow` is the pair in force, one of
	 * `UCataclysmDungeonModifierEffects::FragmentedReality...`, or `INDEX_NONE` while the player is outside the
	 * section. `FragmentedRealityEntriesSoFar` is how many times the player has entered the section on this floor,
	 * which is the number the next entry's draw is made with.
	 *
	 * `ForceFragmentedRealityPairForTests` IS FOR A TEST AND NOTHING IN PLAY CALLS IT: while it holds a pair, every
	 * entry draws that pair and not the seeded one. `INDEX_NONE`, the default, leaves the seeded draw. It is not
	 * cleared by a floor change.
	 */
	int32 FragmentedRealitySectionNow() const { return FragmentedRealitySection; }
	int32 FragmentedRealityPairNow() const { return FragmentedRealityPairApplied; }
	int32 FragmentedRealityEntriesSoFar() const { return FragmentedRealityEntries; }
	void ForceFragmentedRealityPairForTests(int32 Pair) { FragmentedRealityForcedPair = Pair; }

	/**
	 * Those in the Dark: what each placement rule costs on the floor as it stands, FOR A TEST TO LOG. NOTHING IN
	 * PLAY CALLS THIS, ruled 2026-10-09: `PlaceTheChasms` makes the draw once, with every rule.
	 *
	 * The draw is made again four times on the floor as it stands, with one more rule each time, and changes
	 * nothing. The four `After` figures are how many chasms each of those draws places. THEY ARE CAPPED AT THE
	 * NUMBER ASKED FOR: a cell a rule refuses is replaced by the next cell of the shuffle, so two of them differ
	 * only on a floor where the cells run out. The four `Refused` figures are what say whether a rule refused
	 * anything: in the draw with every rule, how many cells the draw came to and skipped for that rule before it
	 * had the number asked for.
	 *
	 * NOT THE SAME HELD CELLS AS WHEN THE FLOOR'S CHASMS WERE CHOSEN. The floor's own chasm cells are left out of
	 * the held cells here, so they can be chosen again. But the floor's creatures, placed after the chasms, hold
	 * their cells now, the player stands at the entrance and the stairs on the exit. So `AfterTheCrossingQuestion`
	 * may differ from what was placed.
	 */
	struct FThoseInTheDarkRuleCounts
	{
		int32 WalkableNow = 0;
		int32 AfterTheEntranceAndStairs = 0;
		int32 AfterHeldAndBarriers = 0;
		int32 AfterNoTwoNear = 0;
		int32 AfterTheCrossingQuestion = 0;
		int32 RefusedNearTheEntranceOrTheStairs = 0;
		int32 RefusedHeldOrOnABarrier = 0;
		int32 RefusedNearAChasm = 0;
		int32 RefusedByTheCrossingQuestion = 0;
	};
	FThoseInTheDarkRuleCounts ThoseInTheDarkCountsRuleByRule() const;

	/**
	 * Those in the Dark, layer 1 of 2, for the panel and tests. Issues #1820 and #41. Ruled 2026-10-08 and
	 * 2026-10-09; see `UCataclysmDungeonModifierEffects::ThoseInTheDarkKey`.
	 *
	 * `ThoseInTheDarkChasmCellsNow` is this floor's chasm cells, in the order they were chosen. Each is walkable in
	 * the plan. `ThoseInTheDarkChasmsOpen` is how many of their holes are drawn now (`ACataclysmChasm`); they are made
	 * on the beat, and made again there when one is lost. `ThoseInTheDarkFallsOnThisFloor` is how many falls this floor has
	 * recorded, which is nought or one.
	 *
	 * `ThePlayerIsOnTheDarkFloor` IS THE ONE FLAG OF LAYER 2: true from a fall until the dark floor's stairs are
	 * taken or the dungeon is left, and false at every other time. Only a fall sets it. It is asked where the
	 * chasms are placed, so the dark floor gets none. `TheDarkFloorFellFromFloor` is the number of the floor the
	 * player fell from, nought when not on the dark floor. `TheDarkFloorSealsTheStairs` is whether a creature the
	 * dark floor placed still stands, which seals its stairs.
	 *
	 * `FThoseInTheDarkCount` IS WHAT THE PLACEMENT COUNTED ON THIS FLOOR, kept so a test can log it: the walkable
	 * cells when the chasms were chosen, the chasms asked for, and how many the draw places with the rules applied
	 * all together, which is what was placed. What each rule cost is not counted in play, ruled 2026-10-09; a
	 * test asks `ThoseInTheDarkCountsRuleByRule` for it.
	 */
	struct FThoseInTheDarkCount
	{
		int32 Walkable = 0;
		int32 Asked = 0;
		int32 Placed = 0;
	};
	const TArray<FIntPoint>& ThoseInTheDarkChasmCellsNow() const { return ThoseInTheDarkChasmCells; }

	/**
	 * Those in the Dark: whether a player standing at `Point` falls on the next beat. Within the ring of one of this
	 * floor's chasms (`ThoseInTheDarkMarkRadiusCm`, flat, from the middle of its cell, so not its cell's corners), on a
	 * floor that has recorded no fall. `OutChasm`, when given, is set to that chasm's cell. The beat asks it of where the
	 * player stands, and `UCataclysmMovement::AutomaticMoveMayEndAt` of where a move the player did not choose would end.
	 */
	bool APlayerWouldFallAt(const FVector& Point, FIntPoint* OutChasm = nullptr) const;
	int32 ThoseInTheDarkChasmsOpen() const;
	TArray<class ACataclysmChasm*> ThoseInTheDarkChasmsNow() const;

	/**
	 * Those in the Dark: whether a chasm pulls a player standing at `Point`, and then `OutMiddle` is the middle of the
	 * nearest: within `ThoseInTheDarkPullWithinCm` of it, flat, WITH NO WALL BETWEEN THE TWO, on a floor that has recorded
	 * no fall. The owner's of 2026-12-26; see `UCataclysmDungeonModifierEffects::ThoseInTheDarkPullWithinCm`.
	 */
	bool AChasmPullsAt(const FVector& Point, FVector* OutMiddle = nullptr) const;

	/**
	 * Whether a movement skill carries this player now: a dash, a charge, a leap, or anything else that moves the body by
	 * root motion. A chasm does not pull them meanwhile, and does again the moment it ends.
	 */
	static bool AMovementSkillCarries(const ACataclysmPlayerCharacter& Player);

	/** The fog of the dark floor, or null: before the dark floor's first beat and off it. For tests. */
	const class ACataclysmDarkFog* DarkFogNow() const { return DarkFog.Get(); }

	/**
	 * How many times as much a creature killed in this world drops because it died on the dark floor
	 * (`ThoseInTheDarkLootMore`), and 1 anywhere else: what `ACataclysmEnemyCharacter::HandleDeath` asks.
	 */
	static float DarkFloorLootMoreIn(UWorld* World);
	int32 ThoseInTheDarkFallsOnThisFloor() const { return ThoseInTheDarkFallsNoted; }
	const FThoseInTheDarkCount& ThoseInTheDarkCountNow() const { return ThoseInTheDarkCount; }
	bool ThePlayerIsOnTheDarkFloor() const { return bOnTheDarkFloor; }
	int32 TheDarkFloorFellFromFloor() const { return DarkFloorFellFrom; }
	bool TheDarkFloorSealsTheStairs() const;

	/** Forget Morale Break's leaders, flights and the escaped. Public for the reason above. */
	void ForgetMoraleBreak();

	/** Contagious Touch: whether this floor carries it. Issues #1820 and #41. */
	bool ContagiousTouchIsOn() const;

	/** Contagious Touch: the stacks the player carries, the sum over the living creatures that applied them. */
	int32 ContagionStacksNow() const;

	/** Contagious Touch: a creature's touch landed on the player, so it applies one stack more, up to the most. */
	void NoteContagiousTouch(ACataclysmEnemyCharacter* Toucher);

	/**
	 * The dungeon game mode in this world, or null. FOUND BY WALKING THE LEVEL, as the player's revival finds it,
	 * because a world built for a test has no authority game mode and no test can supply one.
	 */
	static ACataclysmDungeonGameMode* InWorld(UWorld* World);

	/**
	 * A creature has been taken, by `UCataclysmCommand::Subjugate`, so it is no longer one of the floor's enemies: it
	 * leaves `FloorEnemies`, and its section with it, as `ClearFloorEnemies` takes a thrall off at the next floor and as
	 * a load never puts one back. Issue #2797: between the take and the next clear, every reader of the list that did
	 * not ask who commands a creature counted a thrall as an enemy -- Blood Gates' kill target among them. Nothing is
	 * done to a creature that is not on the list, such as a Warzone ally, which is never put on it.
	 */
	void ForgetACreatureTaken(ACataclysmEnemyCharacter* Taken);

	/**
	 * The Nihil's Embrace as the last beat applied it, for the list of what is affecting the player (issue #1591):
	 * the resistance its walking has taken off, the resistance its cleanse's reward adds, both in per cent, and the
	 * seconds that reward has left, nought while none runs. Read from the fields `StepNihilsEmbrace` writes, so the
	 * list says what the character's stat line holds and not a second working of it.
	 */
	void NihilsEmbraceShownNow(float& OutResistanceLessPercent, float& OutResistanceMorePercent,
							   float& OutRewardSecondsLeft) const;

	/** Famished Beasts, for the panel and tests: the drops eaten on this floor. Issues #1820 and #41. */
	int32 FamishedBeastsDropsEatenNow() const { return FamishedBeastsFloor == FloorNumber ? FamishedBeastsDropsEaten : 0; }

	/**
	 * Vengeful Wraiths, for tests: the living creatures in the rule's list, the list a rung change asks before it puts a
	 * wraith's figures back. A load puts a saved wraith back into it since issue #2725.
	 */
	TArray<ACataclysmEnemyCharacter*> VengefulWraithsStandingNow() const;

	/** The elite a Blood Bond holds on this floor, or null. For the floor panel and tests. */
	ACataclysmEnemyCharacter* BloodBondedOnTheFloor() const { return BloodBonded.Get(); }

	/** Plague Convergence, for the floor panel and tests: the living creatures it sent. */
	int32 PlagueConvergenceCreaturesAlive() const;

	/** Whether this creature is one Plague Convergence sent. */
	bool IsAPlagueConvergenceCreature(const AActor* Actor) const;

	/** Plague Convergence's disease stacks on the player. */
	int32 PlagueConvergenceDiseaseStacks() const { return PlagueConvergenceStacks; }

	/** Divine Wrath's beam on this floor, or null between beams. For the panel and tests. */
	class ACataclysmGroundZone* DivineWrathBeamOnTheFloor() const { return DivineWrathBeam.Get(); }

	/** How many creatures Divine Wrath's beams have destroyed on this floor. */
	int32 DivineWrathDestroyedCount() const { return DivineWrathDestroyed; }

	/** Echoes of the Past, for the panel and tests: the last attacks recorded on this floor. */
	TArray<int32> EchoAttacksRecordedThisFloor() const;

	/** How many of the last floor's dead come back as echoes on this one. */
	int32 EchoesComingThisFloor() const { return EchoesFromLastFloor.Num(); }

	/** How many of them are spent: struck, vanished without striking, or destroyed. Issue #2740. */
	int32 EchoesSpentThisFloor() const;

	/** The echoes standing now. */
	TArray<ACataclysmEnemyCharacter*> EchoesStandingNow() const;

	/**
	 * Echoes of the Past's stages on a floor, for the beat, the save and tests. Issue #2740. WAITING: the floor's
	 * first beat has not raised them. STANDING: raised, and at least one still stands. GONE: none stands and none is to
	 * come. Until #2740 there were four, the third "struck", when every echo struck on one beat; each echo now strikes
	 * on its own clock, so no stage of the floor's says it.
	 */
	static constexpr int32 EchoesWaiting = 0;
	static constexpr int32 EchoesStand = 1;
	static constexpr int32 EchoesGone = 2;
	int32 EchoesStageNow() const { return EchoesStage; }

	/** Plague Harbingers, for the panel and tests: the Harbingers alive now. */
	TArray<ACataclysmEnemyCharacter*> PlagueHarbingersAlive() const;

	/** The trail patches standing now, of every Harbinger, or of `Harbinger` alone. */
	int32 PlagueHarbingerTrailPatches(const ACataclysmEnemyCharacter* Harbinger = nullptr) const;

	/**
	 * For tests: how many times Commander's Aura and Hallowed Groundfall have granted the Commander buff on this game mode.
	 * Each grants it to a creature at most once in a beat. Issue #3032.
	 */
	int32 TimesTheCommanderBuffWasRenewed() const { return CommanderBuffRenewals; }

	/** Wings of the Host, for the panel and tests: the feather marks counting down now. */
	TArray<class ACataclysmGroundZone*> WingsOfTheHostMarksNow() const;

	/**
	 * Where a flyover's feathers fall: every `WingsOfTheHostFeatherEveryCm` along the straight
	 * line through `Through` in the level direction `Direction`, as far as the floor reaches both
	 * ways, keeping only the points on floor cells. At `Through`'s height. Issues #1820 and #41.
	 */
	static TArray<FVector> WingsOfTheHostFeathers(const ACataclysmDungeonFloor& Floor,
												  const FVector& Through, const FVector& Direction);

	/**
	 * The floor cells a flyover may pass through: those whose middle is within
	 * `WingsOfTheHostPassesWithinCm` of `Centre`, measured level. A line through a cell's middle
	 * marks that cell's feather at least, so every flyover marks one. Issues #1820 and #41.
	 */
	static TArray<FIntPoint> WingsOfTheHostThroughCells(const ACataclysmDungeonFloor& Floor, const FVector& Centre);

	/** Eternal Chorus, for the panel and tests: the sources still singing. */
	TArray<ACataclysmEnemyCharacter*> EternalChorusSourcesNow() const;

	/** Eternal Chorus, for tests: the earshot zone of `Source`, or null. */
	class ACataclysmGroundZone* EternalChorusEarshotOf(const ACataclysmEnemyCharacter* Source) const;

	/**
	 * The health a chorus source is given: the Imp's at Common, 87, as a play-test value. Issues
	 * #1820 and #41.
	 *
	 * RULED SO A PLAYER DESTROYS IT IN A FEW SECONDS: four to six seconds of basic attacks with a +0
	 * one-handed weapon and under two with a two-handed one. The rule's challenge is reaching the
	 * source, not a long fight with something that does nothing. `docs/DECISIONS.md` has the table.
	 */
	float EternalChorusSourceHealth() const { return ImpHealth; }

	/**
	 * Where a floor's choruses stand: up to `Count` floor cells, each at least
	 * `EternalChorusApartCm` from the floor's entrance and from each other. Fewer when the floor
	 * has no more room. Issues #1820 and #41.
	 *
	 * DRAWN ON A SEEDED STREAM SINCE ISSUE #2342, ruled 2026-10-12: the same dungeon seed, floor and salt give the
	 * same cells in the same order. This form is Eternal Chorus's own and uses `EternalChorusCellsSalt`. EVERY
	 * OTHER RULE USES THE FORM BELOW WITH ITS OWN SALT; a rule that called this one would be given the choruses'
	 * cells.
	 */
	static TArray<FIntPoint> EternalChorusCells(const ACataclysmDungeonFloor& Floor, int32 Count);

	/**
	 * The same rule for another rule's objects: `Salt` is that rule's own, one of the `...CellsSalt` constants of
	 * `UCataclysmDungeonModifierEffects`. Issue #2342.
	 */
	static TArray<FIntPoint> EternalChorusCells(const ACataclysmDungeonFloor& Floor, int32 Count, int32 Salt);

	/**
	 * The same, for things of this row, which are as wide as they look: only cells where none of them closes a way
	 * (`FCataclysmPlacedThingRoom::MayStandAt`), and the others only when those run out. Null is the form above.
	 */
	static TArray<FIntPoint> EternalChorusCells(const ACataclysmDungeonFloor& Floor, int32 Count, int32 Salt,
												const TSharedPtr<const struct FCataclysmPlacedThing>& Thing);

	/**
	 * Whether `Cell` is a floor cell beside a wall: at least one of its four neighbours is not floor,
	 * a neighbour off the plan counting as not floor. Infested Veins' veins stand only on such cells.
	 * On open ground (`FCataclysmFloorPlan::HasOpenEdge`) a neighbour must hold something solid.
	 * Issues #1820 and #41.
	 */
	static bool InfestedVeinsCellIsBesideAWall(const FCataclysmFloorPlan& Plan, FIntPoint Cell);

	/**
	 * Where a floor's veins stand: `EternalChorusCells`' rule, among floor cells beside a wall only.
	 * Fewer when the floor has no more room. Issues #1820 and #41. Infested Veins' own form: it uses
	 * `InfestedVeinsCellsSalt`. Issue #2342.
	 */
	static TArray<FIntPoint> InfestedVeinsCells(const ACataclysmDungeonFloor& Floor, int32 Count);

	/** The same among cells beside a wall, for another rule's objects, on that rule's own `Salt`. Issue #2342. */
	static TArray<FIntPoint> InfestedVeinsCells(const ACataclysmDungeonFloor& Floor, int32 Count, int32 Salt);

	/** Infested Veins, for the panel and tests: the veins standing now. */
	TArray<ACataclysmEnemyCharacter*> InfestedVeinsStanding() const;

	/** Infested Veins, for tests: the zone drawn around `Vein`, or null. */
	class ACataclysmGroundZone* InfestedVeinZoneOf(const ACataclysmEnemyCharacter* Vein) const;

	/** Infested Veins, for the panel and tests: veins destroyed on this floor, and whether the guardians came. */
	int32 InfestedVeinsDestroyedHere() const { return InfestedVeinsDestroyed; }
	bool InfestedVeinsGuardiansCame() const { return bInfestedVeinsGuardiansCame; }

	/** Carrion Feast, for the panel and tests: the carcasses lying, the feeders standing, and the carcasses eaten. */
	TArray<ACataclysmEnemyCharacter*> CarrionCarcassesNow() const;
	TArray<ACataclysmEnemyCharacter*> CarrionFeedersNow() const;
	int32 CarrionFeastStacksNow() const { return CarrionFeastStacks; }

	/** The health a vein is given: the Imp's at Common, 87, as the other floor sources have. A play-test value. */
	float InfestedVeinHealth() const { return ImpHealth; }

	/**
	 * The voidlings a rule raised that stand now, neither killed nor clinging: Void Parasite's and a boss's room's. NOT
	 * those of a Void floor's own groups, which are the floor's creatures.
	 */
	TArray<ACataclysmEnemyCharacter*> VoidlingsNow() const;

	/** How many voidlings cling to the player now, wherever they came from. For the panel, the arrow and the tests. */
	int32 VoidParasiteStacksHeld() const { return VoidParasiteStacks; }

	/**
	 * One voidling raised by a rule where the point falls: a Common that sees as far as a Vengeful Wraith, so it comes for
	 * the player from anywhere on the floor, and that pays nothing. Void Parasite's kills ask for one, and the Void Nexus
	 * for one out of each dark seal. Null when none could be placed. Step 5b of the Void plan, 2026-12-21.
	 */
	ACataclysmEnemyCharacter* RaiseAVoidling(const FVector& Where);

	/** The same of any creature, which is then not counted among the voidlings: a Walking Grave's Unburied, 2026-12-24. */
	ACataclysmEnemyCharacter* RaiseACommon(ECataclysmDungeonCreature Creature, const FVector& Where);

	/**
	 * A Common of `Living`'s kind on the nearest cell beside it, on the floor's list: the second half of a creature that
	 * the enemy modifier Void Twin splits. Beside it and not on its cell, because `Living` still stands there. Null for a
	 * kind this dungeon does not place, and with no floor. 2026-12-22.
	 */
	ACataclysmEnemyCharacter* PlaceACommonBeside(const ACataclysmEnemyCharacter& Living);

	/**
	 * Every voidling that clings to the player taken off, as standing in light takes them. For a room whose light is not
	 * one of this class's zones, such as a boss's. Answers how many came off, none when none clung. What they took from
	 * the player's stats comes back on the next beat. `Why` is for the log: "a light".
	 */
	int32 TakeTheVoidlingsOff(const TCHAR* Why);

	/**
	 * Every voidling a rule raised dies where it stands, by nobody's blow and paying nothing, and every one that clings
	 * comes off the player. For the end of the fight they belong to. The coordinating session, 2026-12-22.
	 */
	void EndTheVoidlings(const TCHAR* Why);

	/**
	 * Whether a light zone of this floor covers the point, measured flat: a zone voidlings are taken off the player in.
	 */
	bool StandsInALight(const FVector& At) const;

	/** The centres of every light zone of this floor: what the arrow at the screen's edge chooses from. */
	TArray<FVector> LightsOfThisFloor() const;

	/** Wasting Sickness, for tests: how many stacks the player carries. */
	int32 WastingSicknessStacksHeld() const { return WastingSicknessStacks; }

	/**
	 * The choice screen: a choice made at a floor object, sent to the rule that placed it. Answers whether anything
	 * happened: false for an object gone, a choice it does not offer or cannot offer now, or a rule that does not
	 * answer. Called by `UCataclysmChoicePanelWidget` and by tests. Issues #1820 and #41.
	 */
	bool ChooseAtFloorObject(class ACataclysmFloorObject* Object, FName ChoiceKey);

	/**
	 * THE FLOOR OBJECTS THE PLAYER USED ON THIS FLOOR OR WAVE, by rule, placement index and choice, recorded by
	 * `ChooseAtFloorObject` after a choice that acted; and what else the floor's choices left (the tithe's angels owed,
	 * the pact offer, the gate opened, the banner's hold, the rifts' gift and chamber). For the save. Issue #753,
	 * Group 3b, ruled 2026-10-30.
	 */
	TArray<struct FCataclysmSavedUsedObject> UsedFloorObjectsNow() const;
	struct FCataclysmSavedFloorChoices FloorChoicesNow() const;

	/**
	 * A LOAD'S: once the floor is rebuilt and the walk is back, each saved object is found by its rule and placement
	 * index and marked used WITHOUT its reward or its cost (`MarkFloorObjectUsed`), and the rest of the choices are
	 * put back. The pact offer is put back first, so a pact taken empties it as taking one does. Issue #753, Group 3b.
	 */
	/**
	 * WHAT THE FLOOR'S RULE CREATURES LEFT, for the save, and a load's putting it back once the floor is rebuilt, each
	 * entry by its place in its rule's list (filled in the floor's seeded order and never shrunk). A creature recorded
	 * destroyed is destroyed with `Destroy`, which raises no death notice, so no death's reward or cost runs again.
	 * See `FCataclysmSavedFloorRuleState`. Issue #753, Group 3c-1, ruled 2026-10-30.
	 */
	struct FCataclysmSavedFloorRuleState FloorRuleStateNow() const;
	void RestoreFloorRuleState(const struct FCataclysmSavedFloorRuleState& State);

	/** The index of the closed Soul Chains gate whose chain this creature bears, or -1. For the save. Issue #753, 3c-1. */
	int32 SoulChainsGateBorneBy(const ACataclysmEnemyCharacter* Creature) const;

	/**
	 * The roles the floor's rules gave this creature, written onto its record for the save: its Lightforged Walls
	 * section, the Plaguebearer, a Quarantine Breach release, and Famished Beasts' drops eaten and health added.
	 * `RestoreCreatureRoles` puts them back. Issue #753, Group 3d-1, ruled 2026-10-30.
	 */
	void CreatureRolesInto(const ACataclysmEnemyCharacter& Creature, struct FCataclysmSavedCreature& Record) const;

	/**
	 * THE RULE THAT RAISED THIS CREATURE IN PLAY AND WOULD KNOW IT AGAIN, by a plain tag, and its group: true only for a
	 * creature in one of these rules' lists -- the tithe's angels, the relics' spirits, the totems' Elites, the banner's
	 * assailants, and a Pandora's Box's standing wave, its group the wave's index; and, since 3d-3b and 3d-4, the kinds
	 * the tags below name, a portal's creature's group the portal's index, and since issue #2864 an Abyssal Rift's
	 * hunter's group its rift's index. Any other creature answers false, and the save
	 * skips it if a rule raised it. Issue #753, Group 3d-3a, ruled 2026-10-31.
	 */
	bool RaisedByOf(const ACataclysmEnemyCharacter& Creature, FName& OutTag, int32& OutGroup) const;

	/** The tags `RaisedByOf` answers. */
	static constexpr const TCHAR* RaisedTitheAngel = TEXT("TitheAngel");
	static constexpr const TCHAR* RaisedRelicSpirit = TEXT("RelicSpirit");
	static constexpr const TCHAR* RaisedGrimTotemElite = TEXT("GrimTotemElite");
	static constexpr const TCHAR* RaisedBannerAssailant = TEXT("BannerAssailant");
	static constexpr const TCHAR* RaisedChaosSpawn = TEXT("ChaosSpawn");
	static constexpr const TCHAR* RaisedAngelicWarden = TEXT("AngelicWarden");
	static constexpr const TCHAR* RaisedWarzoneAttacker = TEXT("WarzoneAttacker");
	static constexpr const TCHAR* RaisedWarzoneAlly = TEXT("WarzoneAlly");
	static constexpr const TCHAR* RaisedVoidling = TEXT("Voidling");
	static constexpr const TCHAR* RaisedCarrionFeeder = TEXT("CarrionFeeder");
	static constexpr const TCHAR* RaisedPlagueConvergence = TEXT("PlagueConvergence");
	static constexpr const TCHAR* RaisedBloomWave = TEXT("BloomWave");
	static constexpr const TCHAR* RaisedTrickOrTreat = TEXT("TrickOrTreat");
	static constexpr const TCHAR* RaisedUnstablePortalWarden = TEXT("UnstablePortalWarden");
	static constexpr const TCHAR* RaisedTheReaper = TEXT("TheReaper");
	static constexpr const TCHAR* RaisedPortalUnleashing = TEXT("PortalUnleashing");
	static constexpr const TCHAR* RaisedAbyssalRiftHunter = TEXT("AbyssalRiftHunter");
	/** A Risen of the Death arena: its group is the headstone it climbed from. Slice 2b of the Death boss. */
	static constexpr const TCHAR* RaisedGraveRisen = TEXT("GraveRisen");
	/** A creature another creature called onto the floor, the Gatekeeper's Imps (`bCalledOntoTheFloor`). Issue #3051. */
	static constexpr const TCHAR* RaisedCalledOntoTheFloor = TEXT("CalledOntoTheFloor");

	/** Trick or Treat, for tests: the pair a trick raised that still stands. Issue #753, Group 3d-4a. */
	TArray<ACataclysmEnemyCharacter*> TrickOrTreatPairStanding() const;

	/** Unstable Portal, for tests: the Wardens its rolls raised that still stand. Issue #753, Group 3d-4a. */
	TArray<ACataclysmEnemyCharacter*> UnstablePortalWardensStanding() const;

	/** Pandora's Box, for tests: how many waves the first box under way has let out, or 0 when none is. */
	int32 PandorasBoxWavesCameNow() const { return PandorasBoxWaves.IsEmpty() ? 0 : PandorasBoxWaves[0].Came; }

	/**
	 * A LOAD'S, BEFORE ITS CREATURES ARE RE-LINKED: every Soul Chains gate forgets its bearers, which are the rebuilt
	 * floor's fresh creatures the load has destroyed, and that it had any, so the next beat neither counts them dead nor
	 * opens the gate and pays. `RestoreCreatureRoles` gives each closed gate its saved bearers back. Issue #753, 3c-1.
	 */
	void ForgetTheSoulChainBearersForALoad();

	void RestoreFloorChoices(const struct FCataclysmSavedFloorChoices& Choices,
							 const TArray<struct FCataclysmSavedUsedObject>& Used);

	/**
	 * ONE OBJECT MARKED USED WITHOUT ITS REWARD OR ITS COST: what its rule's choice does to the object and to the
	 * floor's state, and nothing it pays or charges -- no stack, no buff, no creature, no drop, no roll, no burn, no
	 * wave. False when no object of that rule and index stands, or the rule has no such step. Issue #753, Group 3b.
	 */
	bool MarkFloorObjectUsed(FName Rule, int32 Index, FName Choice, bool bDivineGateOpened);

	/** Grim Totems, for the panel and tests: the totems standing, and the Elite creatures embracing brought. */
	TArray<class ACataclysmFloorObject*> GrimTotemsNow() const;

	/** Battlefield Relics, for the panel and tests: the relics standing, a relic's kind, and the spirits standing. */
	TArray<class ACataclysmFloorObject*> BattlefieldRelicsNow() const;
	int32 BattlefieldRelicKindOf(const class ACataclysmFloorObject* Relic) const;
	TArray<ACataclysmEnemyCharacter*> RelicSpiritsStanding() const;

	/**
	 * Pandora's Box, for the panel and tests: the boxes standing, the creatures its waves brought still standing, and the
	 * drops the last box opened for a reward gave.
	 */
	TArray<class ACataclysmFloorObject*> PandorasBoxesNow() const;
	TArray<ACataclysmEnemyCharacter*> ChaosSpawnStanding() const;
	int32 PandorasBoxLastRewardDrops() const { return PandorasBoxRewardDrops; }

	/** Carrion Feast, for the panel and tests: its purification altar standing, or null; and whether it was used. */
	class ACataclysmFloorObject* PurificationAltarNow() const;
	bool AltarIsConsecrated() const { return bAltarConsecrated; }

	/** Infernal Beacons, for the panel and tests: the beacons standing, and the stacks this dungeon has activated. */
	TArray<class ACataclysmFloorObject*> InfernalBeaconsNow() const;
	int32 InfernalBeaconStacksNow() const { return InfernalBeaconStacks; }

	/**
	 * War Banner, for the panel and tests: the banner standing to be planted, or null; whether it is planted and held,
	 * the seconds held, and the creatures its waves brought still standing.
	 */
	class ACataclysmFloorObject* WarBannerNow() const;
	bool WarBannerIsPlanted() const { return bWarBannerPlanted; }
	bool WarBannerIsHeld() const { return bWarBannerHeld; }
	float WarBannerSecondsHeld() const { return WarBannerHeldSeconds; }
	TArray<ACataclysmEnemyCharacter*> BannerAssailantsStanding() const;

	/**
	 * Forced Tithes, for the panel and tests: the altar standing, or null; whether this floor's tithe was paid or
	 * refused; whether angels are owed for a tithe left unpaid; and the angels still standing.
	 */
	class ACataclysmFloorObject* TitheAltarNow() const;
	bool TitheWasPaid() const { return bTithePaid; }
	bool TitheWasRefused() const { return bTitheRefused; }
	bool TitheAngelsAreOwed() const { return bTitheAngelsDue; }
	TArray<ACataclysmEnemyCharacter*> TitheAngelsStanding() const;

	/**
	 * Pact of Temptation, for the panel and tests: the altar standing, or null; the pacts it offers; this floor's buff
	 * and the next floor's, INDEX_NONE for none; how many of each pact this dungeon has taken; and how many in all.
	 */
	class ACataclysmFloorObject* PactAltarNow() const;
	const TArray<int32>& PactsOfferedNow() const { return PactOffered; }
	int32 PactBuffThisFloor() const { return PactBuffNow; }
	int32 PactBuffNextFloor() const { return PactBuffNext; }
	const TArray<int32>& PactCursesTaken() const { return PactCurseCounts; }
	int32 PactsTakenNow() const { return PactsTaken; }

	/** Blood Price, for the panel and tests: the bleed stacks this dungeon has left on the player. */
	int32 BloodPriceStacksHeld() const { return BloodPriceStacks; }

	/**
	 * Phylactery, the Third Vow's first option (the Soul Collector tree's slice 8a, 2026-12-20): "While at maximum
	 * fervour, if you would be killed you are immediately revived 6 meters in a random direction and your maximum
	 * health/energy shield/mana values are set to 50% for the remainder of the dungeon." Once per dungeon. Asked by
	 * `UCataclysmVitalAttributeSet::NotifyIfHealthReachedZero` for a player whose health has reached nought, after every
	 * lethal save has had its turn, a hit and a tick alike. Answers whether the player was revived; false leaves the
	 * death to go on.
	 *
	 * REVIVES WHEN the player holds `UCataclysmAbilitySystemComponent::PhylacteryStat`, its bar is full
	 * (`FervourBarIsFull`, the reserve counted as that test counts it), and no revival has been spent in this dungeon.
	 * THEN, in order: health is set to 1 so nothing below reads a death; the stat's figure is kept as the dungeon's
	 * `PhylacteryMaximumsLessPercent` and the floor's effects are written again, which takes it off the three maxima;
	 * health, energy shield and mana are filled to their new maxima (ruled 2026-12-20); and the player is moved by
	 * `MovePhylacteryRevived`. NO FERVOUR IS SPENT: the sentence states no cost. The game mode is the dungeon, so a
	 * level with another game mode never asks this (ruled 2026-12-20: nothing outside a dungeon). Leaving the dungeon
	 * clears the figure, and with it the spent revival; a save keeps both.
	 */
	bool RevivePlayerThroughPhylactery(class ACataclysmPlayerCharacter* Player);

	/** Phylactery's percent off the three maxima in this dungeon, nought before its revival. For tests and the panel. */
	float PhylacteryMaximumsLessPercentNow() const { return PhylacteryMaximumsLessPercent; }

	/** How far Phylactery moves the player it revives, in metres: "revived 6 meters in a random direction". */
	static constexpr float PhylacteryMoveMetres = 6.0f;

	/** How many directions, evenly spaced from a random first one, Phylactery tries for a point exactly that far. */
	static constexpr int32 PhylacteryMoveDirections = 8;

	/** How far from the exact point a navigation point may lie and still count as exactly that far, in centimetres. */
	static constexpr float PhylacteryMoveExactToleranceCm = 50.0f;

	/**
	 * Move a player Phylactery revived (ruled 2026-12-20): to a reachable point exactly `PhylacteryMoveMetres` away,
	 * trying `PhylacteryMoveDirections` directions evenly spaced from a random first one; failing every one, to the
	 * reachable point within that distance nearest one of those exact points; failing that, it stands where it is.
	 * "Reachable" means on the navigation mesh with a path from where the player stands. The point is then fitted to
	 * the character's collision, and refused if that pushed it past the metres by more than
	 * `PhylacteryMoveExactToleranceCm`, or if the player would fall into a chasm there or leave a 1 On 1 arena it is
	 * inside (`UCataclysmMovement::AutomaticMoveMayEndAt`, ruled 2026-12-21). `Cataclysm.PhylacteryDegrees` pins the first
	 * direction for tests. With no navigation data, as in a test world, the exact points are tried in order unchecked by
	 * navigation, and by every other check all the same.
	 * Answers whether the player moved.
	 */
	bool MovePhylacteryRevived(class ACataclysmPlayerCharacter* Player) const;

	/**
	 * Where a rule standing an altar at the floor's exit puts it: ON A WALKABLE CELL BESIDE THE STAIRS, NEVER IN THEM, the
	 * cells furthest from the entrance first, so none stands in the player's way to the stairs. Each rule has a cell of its
	 * own, in a fixed order of such rows the floor carries: Blood Altar (which still stands on the exit itself), then
	 * Forced Tithes, then Pact of Temptation, then Sanctioned Passage's Divine Gate. Issues #1820 and #41; beside the
	 * stairs since 2026-12-23.
	 */
	FVector ExitAltarWorld(FName RuleKey) const;
	TArray<ACataclysmEnemyCharacter*> GrimTotemElitesStanding() const;

	/**
	 * For tests: the light zones placed for voidlings and drawn now, on a floor with Void Parasite or of a Void dungeon.
	 * Empty before its first beat and on every other floor.
	 */
	TArray<class ACataclysmGroundZone*> VoidlingLightsNow() const;

	/** The first of them, which is Void Parasite's only one, or null. For tests. */
	class ACataclysmGroundZone* VoidParasiteLightNow() const;

	/** Necrotic Bloom, for the panel and tests: the flowers still standing. */
	TArray<ACataclysmEnemyCharacter*> NecroticBloomFlowersNow() const;

	/** Necrotic Bloom, for tests: how many waves `Flower` has sent, or -1 when it is not this floor's. */
	int32 NecroticBloomWavesOf(const ACataclysmEnemyCharacter* Flower) const;

	/**
	 * THE DEATH ARENA'S HEADSTONES, for the boss bar and tests: each of the 24 in the order of
	 * `FCataclysmGraveyardHeadstones::Places`, null where one was broken, and empty on every other floor.
	 */
	TArray<ACataclysmHeadstoneCharacter*> HeadstonesNow() const;

	/** The Death arena's headstones, for tests: each one's state, in the same order. Empty on every other floor. */
	const TArray<ECataclysmHeadstoneState>& HeadstoneStatesNow() const { return HeadstoneStates; }

	/** The Death arena's headstones, for the boss bar: how many are active now. 0 on every other floor. */
	int32 HeadstonesActive() const;

	/** The Death arena's headstones, for tests: how many activations the fight has made, at most 16. */
	int32 HeadstoneActivationsMade() const { return HeadstoneActivations; }

	/**
	 * THE RISEN THE DEATH ARENA'S HEADSTONES RAISED THAT STILL STAND, for the boss bar and tests, oldest first. Empty on
	 * every other floor. Slice 2b of the Death boss.
	 */
	TArray<ACataclysmGraveRisenCharacter*> GraveRisenStanding() const;

	/**
	 * The Death arena's headstones, for tests: the seconds to each one's next Risen, in the order of
	 * `FCataclysmGraveyardHeadstones::Places`, `FCataclysmGraveRisen::NotCounting` where none is due.
	 */
	const TArray<float>& HeadstoneRaiseSecondsNow() const { return HeadstoneRaiseSeconds; }

	/**
	 * The Death arena's open graves, for tests: each headstone's, in the order of `FCataclysmGraveyardHeadstones::Places`,
	 * null where its grave is closed. Slice 3c of the Death boss.
	 */
	TArray<ACataclysmGroundZone*> OpenGravesNow() const;

	/**
	 * The Death arena's glowing graves, for tests: the seconds left in each headstone's glow, in the same order,
	 * `FCataclysmGraveRisen::NotCounting` where its grave is not glowing. Slice 3c.
	 */
	const TArray<float>& GraveGlowSecondsNow() const { return GraveGlowSeconds; }

	/** The soul embers flying now, for tests. The Grave, row 8. */
	TArray<class ACataclysmSoulEmber*> SoulEmbersNow() const;

	/**
	 * The marker on headstone `Index`'s grave while it waits to open, or null. For tests. The Grave (row 8), while the
	 * channel lasts, and row 11, for 1.5 s after an ordinary activation.
	 */
	ACataclysmTelegraphMarker* GraveMarkNow(int32 Index) const;

	/** The marker drawing headstone `Index`'s glow, or null. Slice 3c. */
	ACataclysmTelegraphMarker* GraveGlowOf(int32 Index) const;

	/** The health a flower is given: the Imp's at Common, 87, as the Chorus source has. A play-test value. */
	float NecroticBloomFlowerHealth() const { return ImpHealth; }

	/**
	 * Where a flower's wave stands: the floor cells whose middle is within `NecroticBloomWaveWithinCm`
	 * of `Flower`, measured level, leaving out the cell the flower stands in so a creature is not put
	 * inside it, and every cell in which something stands on the ground (`FCataclysmFloorPlan::IsBarredAt`).
	 * When there is no other, that cell alone, or the nearest free one where something stands in it. Issues #1820 and #41.
	 */
	static TArray<FIntPoint> NecroticBloomWaveCells(const ACataclysmDungeonFloor& Floor, const FVector& Flower);

	/**
	 * Sets what the rule `Source` does to `Creature`'s all-resistance -- `Added` points, then times
	 * `Multiplier` -- and writes its base: its own, plus every rule's points, times every rule's multiplier.
	 * 0 and 1 take the rule off. Issues #1820 and #41.
	 *
	 * ONE RECORD FOR EVERY RULE, THE SAME SHAPE AS THE CREATURE'S DAMAGE MAP, as ruled by the coordinating
	 * session on 2026-09-25: Trial of Endurance's bookkeeping, turned into a map keyed by rule, with Obsidian
	 * Sarcophagi its second key. POINTS BEFORE MULTIPLIERS, as ruled: a coffin's bonus under a trial run out
	 * is (own + 15) x 2. The creature's own figure is its base the first time any rule writes it. A
	 * recompute that puts its own figure back is written over again; any other change to the base is
	 * another writer's, kept, and its own figure moves by that much, so it is not multiplied twice.
	 *
	 * PUBLIC FOR THE CONTROL TEST, which drives it directly.
	 */
	void SetRuleResistance(ACataclysmEnemyCharacter* Creature, const TCHAR* Source, float Added, float Multiplier);

	/** The keys of the rule resistance record, one per rule that changes a creature's all-resistance. */
	static constexpr const TCHAR* TrialOfEnduranceResistanceSource = TEXT("TrialOfEndurance");
	static constexpr const TCHAR* ObsidianSarcophagiResistanceSource = TEXT("ObsidianSarcophagi");

	/** Obsidian Sarcophagi, for the panel and tests: the coffins on this floor or arena. */
	TArray<ACataclysmEnemyCharacter*> SarcophagiNow() const;

	/** Obsidian Sarcophagi, for tests: the zone drawn around `Coffin`, or null. */
	class ACataclysmGroundZone* SarcophagusZoneOf(const ACataclysmEnemyCharacter* Coffin) const;

	/** Obsidian Sarcophagi, for tests: the paid deaths counted beside `Coffin`, and whether its lord came. */
	int32 SarcophagusDeathsBeside(const ACataclysmEnemyCharacter* Coffin) const;
	bool SarcophagusLordCame(const ACataclysmEnemyCharacter* Coffin) const;

	/** The health a coffin is given: the Imp's at Common, 87, as the other floor sources have. */
	float SarcophagusHealth() const { return ImpHealth; }

	/** Golden Spires, for the panel and tests: the spires still standing. */
	TArray<ACataclysmEnemyCharacter*> GoldenSpiresStanding() const;

	/** Golden Spires, for tests: the zone drawn around `Spire`, or null. */
	class ACataclysmGroundZone* GoldenSpireZoneOf(const ACataclysmEnemyCharacter* Spire) const;

	/** The health a spire is given: the Imp's at Common, 87, as the other floor sources have. A play-test value. */
	float GoldenSpireHealth() const { return ImpHealth; }

	/** Pestilent Empowerment, for the panel and tests: this floor's beacons still standing. */
	TArray<ACataclysmEnemyCharacter*> PlagueBeaconsStanding() const;

	/** Portal Unleashing, for the panel and tests: the portals on this floor or arena. */
	TArray<ACataclysmEnemyCharacter*> VoidPortalsNow() const;

	/** Portal Unleashing, for tests: the zone drawn around `Portal`, or null. */
	class ACataclysmGroundZone* VoidPortalZoneOf(const ACataclysmEnemyCharacter* Portal) const;

	/** Portal Unleashing, for the panel and tests: the creatures `Portal` sent that still stand. */
	TArray<ACataclysmEnemyCharacter*> AbominationsOf(const ACataclysmEnemyCharacter* Portal) const;

	/** The health a portal is given: the Imp's at Common, 87, as the other floor sources have. */
	float VoidPortalHealth() const { return ImpHealth; }

	/** Mind-Shattering Illusions, for the panel and tests: the phantasms that still stand. */
	TArray<ACataclysmEnemyCharacter*> PhantasmsStanding() const;

	/**
	 * Reality Rifts, for tests: this arena's rift cells. The first `RealityRiftPairs` pairs are paired in order, 0 with
	 * 1 and 2 with 3; the last is the gift rift.
	 */
	const TArray<FIntPoint>& RealityRiftCellsNow() const { return RealityRiftCells; }

	/** Reality Rifts, for tests: whether the gift rift has been used on this arena. */
	bool RealityGiftTaken() const { return bRealityGiftTaken; }

	/**
	 * Reality Rifts' hidden chamber, for the panel and tests: whether this floor has a chamber and a rift that leads
	 * to it. Issues #1820 and #41.
	 */
	bool RealityChamberStands() const;

	/** The hidden chamber, for tests: the floor cell of the rift that leads to it, or (-1, -1) with no chamber. */
	FIntPoint RealityChamberRiftCellNow() const { return RealityChamberRiftCell; }

	/**
	 * The hidden chamber, for tests: its middle cell, where the player arrives and where the rift's other end is
	 * drawn, or (-1, -1) with no chamber.
	 */
	FIntPoint RealityChamberArrivalCellNow() const;

	/** The hidden chamber, for tests: the point its reward's drops are scattered round. Zero with no chamber. */
	FVector RealityChamberRewardWorld() const;

	/** The hidden chamber: whether the first player's character stands on one of its cells. */
	bool PlayerIsInTheRealityChamber() const;

	/** The hidden chamber, for tests: whether its one drop roll has been made on this floor. */
	bool RealityChamberRewardGiven() const { return bRealityChamberRewardGiven; }

	/** The hidden chamber, for tests: how many drop rolls it has made on this floor. Never more than one. */
	int32 RealityChamberRewardRollsMade() const { return RealityChamberRewardRolls; }

	/** The hidden chamber, for tests: how many drops that roll put on its floor. */
	int32 RealityChamberRewardDropsSpawned() const { return RealityChamberRewardDrops; }

	/**
	 * The hidden chamber, for tests: how many of those drops were given because the roll left none. One or nought.
	 * Ruled 2026-10-10: the chamber's reward is never empty.
	 */
	int32 RealityChamberRewardExtraDropsSpawned() const { return RealityChamberRewardExtraDrops; }

	/** Luxury Hoarders, for tests: where this floor's hoards lie. */
	const TArray<FVector>& LuxuryHoardsNow() const { return LuxuryHoards; }

	/** Luxury Hoarders, for the panel and tests: the hoards' guards that still stand. */
	TArray<ACataclysmEnemyCharacter*> LuxuryHoardGuardsStanding() const;

	/** Luxury Hoarders, for tests: how many drops the piles were laid with. */
	int32 LuxuryHoardDropsLaid() const { return LuxuryHoardDrops; }

	/** Funereal Procession, for the panel, the floor map and tests: this floor's procession, or null. Issue #3025. */
	class ACataclysmFunerealProcession* FunerealProcessionNow() const;

	/** Funereal Procession: the coffin's health once it can be hurt, one Common Wraith's on this floor. */
	float ProcessionCoffinHealth() const;

	/** Funereal Procession, for tests: how many bearers come on the next floor if this one is left as it is. */
	int32 ProcessionBearersLeftNow() const;

	/** Supply Lines, for the panel, the floor map and tests: this floor's wagon, or null. */
	class ACataclysmSupplyWagon* SupplyWagonNow() const;

	/**
	 * Supply Lines: which of a floor's `Ways` ways its wagon takes, each with the same chance, by the floor's seed: a load
	 * finds the same one and the save needs no field for it.
	 */
	static int32 SupplyWagonWayIndex(int32 FloorSeed, int32 Ways);
	static constexpr int32 SupplyWagonWaySalt = 0x77617933;

	/** Whether that is the shortest way of this floor, the middle one or the longest. */
	ECataclysmWayLength SupplyWagonWayNow() const { return SupplyWagonWay; }

	/**
	 * Whether this floor's things are being placed and Funereal Procession or Supply Lines will plan its way round them: a
	 * thing then leaves the wide ways as they are (`FCataclysmFloorWay::StaysWide`).
	 */
	bool AWayIsYetToBePlanned() const;

	/** How near `Where` comes to what the procession and the wagon have yet to go; the largest float where neither goes. */
	float NearestToAWayAheadCm(const FVector& Where) const;

	/** Supply Lines: a whole wagon's health here, `ACataclysmSupplyWagon::SecondsTheyNeed` of three ordinary enemies. */
	float SupplyWagonFullHealth() const;

	/** Supply Lines, for the save and tests: what the wagon has left, 0 to 1. Nought once it is destroyed. */
	float SupplyWagonHealthNow() const;

	/** Supply Lines: whether the wagon is not yet where the stairs open, or is destroyed and the dungeon lost. Asked by `StairsSealedBy`. */
	bool SupplyWagonSealsTheStairs() const;

	/**
	 * SUPPLY LINES' WAGON IS DESTROYED, "you lose": the dungeon ends as it does when the player dies, without what a death
	 * costs the player. It resolves at once, the walk's days run, a Rift brings its surge, no day of the lethality mode is
	 * charged and no death is kept, and the player goes back to the capital. The coordinating session, 2026-12-23.
	 *
	 * @return whether the walk ended. False under the playtest switch and with no dungeon of the empire bound, as for a death.
	 */
	bool EndTheDungeonForTheWagon();

	/** Supply Lines: the seconds between the wagon's end and the walk's, in which the wreck and the notice are seen. */
	static constexpr float SupplyWagonLossSeconds = 4.0f;

	/** Blood Debt, for the panel and tests: the kills paid toward the debt in this dungeon. */
	int32 BloodDebtPaidHeld() const { return BloodDebtPaid; }

	/** Blood Debt, for the panel and tests: the kills this dungeon owes. */
	int32 BloodDebtOwed() const;

	/** Quarantine Breach, for tests: this floor's containment, or null once broken or on a floor with none. */
	ACataclysmEnemyCharacter* QuarantineNow() const;

	/** Quarantine Breach, for tests: the creatures it released that still stand. */
	TArray<ACataclysmEnemyCharacter*> QuarantineReleasedStanding() const;

	/** Quarantine Breach, for tests: the patches its released creatures have left. */
	TArray<class ACataclysmGroundZone*> QuarantinePatchesNow() const;

	/** The health a containment is given: the Imp's at Common, 87, as the other floor sources have. */
	float QuarantineHealth() const { return ImpHealth; }

	/** Infection Bloom, for tests: this floor's bloom, or null once destroyed or on a floor with none. */
	ACataclysmEnemyCharacter* InfectionBloomNow() const;

	/** Infection Bloom, for tests: the patches it has spread, which go when it is destroyed. */
	TArray<class ACataclysmGroundZone*> InfectionBloomPatchesNow() const;

	/** Infection Bloom, for tests: the creatures its waves sent that still stand. */
	TArray<ACataclysmEnemyCharacter*> InfectionBloomWaveCreaturesStanding() const;

	/** The health a bloom is given: the Imp's at Common, 87, as the other floor sources have. */
	float InfectionBloomHealth() const { return ImpHealth; }

	/** The Infested Hoard, for the panel and tests: the Infestation stacks the player holds. */
	int32 InfestedHoardStacksHeld() const { return InfestedHoardStacks; }

	/**
	 * Abyssal Rifts, for the panel and tests: this floor's rifts still standing, in the order the floor placed them.
	 * Issue #2864. A rift killed is not here; its place in the rule's list is kept (`AbyssalRiftsPlaced`).
	 */
	TArray<ACataclysmEnemyCharacter*> AbyssalRiftsNow() const;

	/** Abyssal Rifts, for tests and the save: how many rifts this floor placed, standing or killed. Issue #2864. */
	int32 AbyssalRiftsPlaced() const { return AbyssalRifts.Num(); }

	/** Abyssal Rifts, for tests: the zone drawn around `Rift`, or null. */
	class ACataclysmGroundZone* AbyssalRiftZoneOf(const ACataclysmEnemyCharacter* Rift) const;

	/** Abyssal Rifts, for the panel and tests: the hunters `Rift` sent that still stand. Issue #2864. */
	TArray<ACataclysmEnemyCharacter*> HuntersOf(const ACataclysmEnemyCharacter* Rift) const;

	/** Abyssal Rifts, for tests: every hunter this floor's rifts sent that still stands, a killed rift's included. */
	TArray<ACataclysmEnemyCharacter*> AbyssalRiftHuntersStanding() const;

	/** Abyssal Rifts, for tests and the panel: how long `Rift` has stood, in seconds, or a negative number. #2864. */
	float AbyssalRiftSecondsAliveOf(const ACataclysmEnemyCharacter* Rift) const;

	/** Abyssal Rifts, for the panel and tests: the rifts destroyed this dungeon. */
	int32 AbyssalRiftSuccessesHeld() const { return AbyssalRiftSuccesses; }

	/**
	 * The health a rift is built with before its Boss rung's scale, on this floor: what the floor's enemy score gives
	 * the Baseline archetype at the Boss rung, times `AbyssalRiftsHealthMultiplier`. Twice the Imp's fixed figure at
	 * Common when the tables are missing, as a floor source's fallback. Issue #2864.
	 */
	float AbyssalRiftStartingHealth() const;

	/** Swarm of Locusts, for tests: the swarm on the floor, or null between swarms. */
	class ACataclysmGroundZone* SwarmOfLocustsNow() const { return SwarmOfLocusts.Get(); }

	/** Swarm of Locusts, for tests: whether the swarm on the floor has begun to travel. */
	bool SwarmOfLocustsIsTravelling() const { return bSwarmOfLocustsTravelling; }

	/** Warzone Control Points, for tests: this arena's point cells. */
	const TArray<FIntPoint>& WarzonePointCellsNow() const { return WarzonePointCells; }

	/** Warzone Control Points, for tests and the panel: how many of this floor's points the player holds. */
	int32 WarzonePointsHeld() const;

	/** Warzone Control Points, for tests: the seconds stood in each point not yet held, by the point's index. */
	const TArray<float>& WarzoneSecondsHeldNow() const { return WarzoneSecondsHeld; }

	/** Warzone Control Points, for tests: the creatures its waves sent that still stand. */
	TArray<ACataclysmEnemyCharacter*> WarzoneAttackersStanding() const;

	/** Warzone Control Points, for tests: the allied soldiers its captured points brought that still stand. */
	TArray<ACataclysmEnemyCharacter*> WarzoneAlliesStanding() const;

	/**
	 * Heaven's Quake's pillars and Cryptquake's pits on this floor, standing or still a warning. Issues #1820 and #41.
	 */
	TArray<ACataclysmFloorObstacle*> FloorObstaclesNow() const;

	/** How many of Heaven's Quake's pillars this floor has raised. Counts against `HeavensQuakeMostPillars`. */
	int32 HeavensQuakePillarsRaised() const { return HeavensQuakePillars; }

	/** How many of Cryptquake's sections this floor has collapsed. Counts against `CryptquakeMostSections`. */
	int32 CryptquakeSectionsCollapsed() const { return CryptquakeSections; }

	/**
	 * Every cell this floor still holds a use for, which no obstacle may close (`CataclysmFloorCanBlock`'s `Held`).
	 * Issues #1820 and #41.
	 *
	 * SOME OF THE GAME MODE KEEPS CELLS CHOSEN EARLIER AND USES THEM LATER WITHOUT ASKING THE PLAN AGAIN, and
	 * `SpawnPlacedCreature` puts a creature on whatever cell it is handed. Closing one of those cells would put a
	 * creature, the player or a zone into an obstacle. So they are refused here, not checked where they are used:
	 * - the entrance and the exit, and every living creature, floor object, ground zone and the stairs, from the world;
	 * - a Horde wave still arriving (`WaveStillToArrive`, `ArrivingPackSites`), and where Morale Break's fled return
	 *   (`MoraleBreakGroups`, and every creature's `PackMiddleCell`, which a group's middle is taken from);
	 * - where Infernal Rain's falling fireballs will land and leave a patch (`InfernalRainFalls`);
	 * - Reality Rifts' cells, which the player is teleported to; Infested Veins' cells, where a vein regrows; Divine
	 *   Resurgence's graves, where the dead rise;
	 * - the cells zones are redrawn on: Warzone's points, the locust shelters, the shadow lights, the Void Parasite's
	 *   light, Raw Sewage's marks and the Infection Bloom's patches.
	 * A LIST ADDED LATER THAT KEEPS CELLS FOR LATER USE BELONGS HERE TOO, or an obstacle can close one of its cells.
	 * `tools/tests/test_cells_the_floor_holds_names_every_kept_cell.py` fails until it is named here or, with a
	 * reason, in that file's list of the harmless.
	 * An obstacle still in its warning is NOT here: see `ChooseObstacleCells`.
	 */
	TSet<FIntPoint> CellsTheFloorHolds() const;

	/**
	 * WHAT STOOD WHEN `PopulateFloor` BEGAN TO PLACE THE FLOOR'S OBJECTS, which `CellsTheFloorHolds` does not count
	 * while they are placed: the player, the player's followers, the last floor's stairs, and any pawn, floor object or
	 * ground zone left from before. None of it is the new floor's -- the stairs are placed after the objects, and the
	 * player and followers are moved to the entrance after -- and counting it made a rule's cells depend on where those
	 * happened to stand, which differs between walking down to a floor and loading a save on it, and so every later
	 * index of that rule. Filled at the start of the placing and emptied at its end; empty at every other time, so
	 * placement during play still holds the player's cell. Ruled 2026-10-30. Issue #753, Group 3a.
	 */
	TSet<TWeakObjectPtr<AActor>> StoodBeforePlacement;

	/**
	 * TRUE WHILE `PopulateFloor` PLACES THE FLOOR'S OBJECTS, set and cleared with `StoodBeforePlacement`. While it is
	 * set `CellsTheFloorHolds` does not count the five lists the population or play fills -- `ArrivingPackSites`,
	 * `WaveStillToArrive`, `MoraleBreakGroups`, `InfernalRainFalls` and `DivineResurgenceGraves` -- because at that
	 * moment they are still the last floor's: `PopulateFloor` sets the pack sites after the objects, and the per-floor
	 * reset clears the rest after it. Counting them made a statue avoid the last floor's pack site, which is a different
	 * cell after a walk and after a load. Every other list it counts is cleared by its own rule's placing, the rule
	 * absent or not, so it is this pass's. Ruled 2026-10-30. Issue #753, Group 3a.
	 */
	bool bPlacingTheFloorsObjects = false;

	/** One use `ChooseAtFloorObject` recorded: the rule, the object's placement index, the choice. Issue #753, 3b. */
	struct FFloorObjectUse
	{
		FName Rule;
		int32 Index = -1;
		FName Choice;
	};

	/**
	 * THE USES ON THIS FLOOR OR WAVE. Emptied where `PopulateFloor` begins to place the floor's objects: all of it for a
	 * new arena, and only the three rules placed on every wave (the tithe, the pact, the gate) when a Horde arena is
	 * kept. Not when a rule places its objects, because a rule absent from the next floor places none and its uses
	 * would stay. Issue #753, Group 3b.
	 */
	TArray<FFloorObjectUse> UsedFloorObjects;

	/** How many actors `StoodBeforePlacement` holds: zero outside `PopulateFloor`'s placing. Public for a test. */
	int32 ActorsHeldOutOfPlacementNow() const { return StoodBeforePlacement.Num(); }

	/**
	 * Put the warning for an obstacle on these cells now, as the rule does on its cadence. Null when the placement
	 * rule refuses them. Public for a test or a film that must choose the cells.
	 */
	ACataclysmFloorObstacle* WarnOfAnObstacle(const TArray<FIntPoint>& Cells, ECataclysmObstacleKind Kind,
											  FName RowKey);

	/** Remove every obstacle and warning, give their cells back and start the rules' clocks again. */
	void EndTheFloorObstacles();

	// ----------------------------------------------------------------------
	// The gated shortcuts: Warzone's shortcuts, Soul Chains and The Labrynth. Issues #1820 and #41. Ruled 2026-10-04.
	// ----------------------------------------------------------------------

	/** The shortcuts this floor carved for a row, in the order the row uses them. Empty on a floor with none. */
	TArray<FCataclysmFloorShortcut> GatedShortcutsOf(FName RowKey) const;

	/** Whether a row's shortcut is open. False for one that does not exist. */
	bool GatedShortcutIsOpen(FName RowKey, int32 Index) const;

	/** What a row's shortcut leads to, as the floor panel says it: "to the exit", "to the entrance" or "nearby". */
	FString GatedShortcutLeadsTo(FName RowKey, int32 Index) const;

	/** True when the floor carries a gate row and its shape allows no gates: not Halls, or a Horde arena. */
	bool GateRowsHaveNoShape() const { return bGateRowsHaveNoShape; }

	/** The living creatures that hold a Soul Chains gate shut. */
	TArray<ACataclysmEnemyCharacter*> SoulChainBearersNow(int32 Gate) const;

	/** How many drops Soul Chains' freed gates have given on this floor. */
	int32 SoulChainsRewardDropsSpawned() const { return SoulChainsRewardDrops; }

	/** How many reward rolls Soul Chains has made on this floor: one for each gate its bearers' deaths opened. */
	int32 SoulChainsRewardRollsMade() const { return SoulChainsRewardRolls; }

	/** Warzone's points as chosen on the floor's seed before it was built, on a Halls floor. Empty elsewhere. */
	const TArray<FIntPoint>& WarzonePlannedPointsNow() const { return WarzonePlannedPoints; }

	/** Swarm of Locusts, for tests: this arena's shelters, drawn from its first beat. */
	TArray<class ACataclysmGroundZone*> LocustSheltersNow() const;

	/** Raw Sewage, for the panel and tests: the disease stacks the player carries. */
	int32 RawSewageStacksHeld() const { return RawSewageStacks; }

	/** Raw Sewage, for tests: the marks of this floor's rivers, drawn from its first beat. */
	TArray<class ACataclysmGroundZone*> RawSewageMarksNow() const;

	/** Pestilent Empowerment, for the panel and tests: beacons left standing on this dungeon's earlier floors. */
	int32 PlagueBeaconsLeftStanding() const { return PestilentBeaconsLeftStanding; }

	/** The health a beacon is given: the Imp's at Common, 87, as the other floor sources have. A play-test value. */
	float PlagueBeaconHealth() const { return ImpHealth; }

	/**
	 * Whether this creature is one of the floor's own and still stands: valid, not dead, not raised by a rule by either
	 * of the two marks a rule leaves, able to be hurt, and not a player's follower. Issue #2194, ruled 2026-10-01: the
	 * Reaper, a Blood Bond's elite and every rule's arrivals are not the floor's own. Shared by `LivingFloorEnemies` and
	 * `LightforgedWallsStanding`, so "cleared" and "every creature the floor placed" cannot drift apart.
	 */
	bool IsOneOfTheFloorsOwnStanding(ACataclysmEnemyCharacter* Creature) const;

	/**
	 * How many of the floor's own creatures still stand, by `IsOneOfTheFloorsOwnStanding`, plus Morale Break's escaped,
	 * who hold the floor while they are away. The floor sources are not in `FloorEnemies`, so they are never counted.
	 * Issues #1820, #41 and #2194.
	 */
	int32 LivingFloorEnemies() const;

	/**
	 * Whether the floor is cleared: none of its own creatures standing and none escaped. What the floors-cleared count
	 * and Trial of Endurance read. Issue #2194.
	 */
	bool FloorIsCleared() const { return LivingFloorEnemies() == 0; }

	/** Seconds since this floor or wave was placed, on the beat. */
	float SecondsOnThisFloor() const { return FloorSecondsSincePlaced; }

	/**
	 * Seconds `Tick` has counted toward the next beat: the clock every timed floor rule counts by, The Reaper's ten
	 * seconds among them, since each beat hands its rules the time it covered. Read by the pause's tests, which tick the
	 * world and ask whether it moved; a paused world does not tick this game mode. 2026-11-24.
	 */
	float SecondsTowardTheNextBeat() const { return SinceWaveCheckSeconds; }

	/**
	 * The seconds after placing at which this floor or wave was first found cleared, or -1 while it has not
	 * been. The same moment is logged, with the floor's number and cell count, whether or not any rule is
	 * on, so the time Trial of Endurance allows can be tuned from play. Issues #1820 and #41.
	 */
	float FloorClearedAfterSeconds() const { return FloorClearedSeconds; }

	/**
	 * THE COMBAT SUMMARY'S COUNTS, noted through `CataclysmCombatSummary` and written as one line a floor or wave
	 * when it is first found cleared, then put back to nothing; put back as well when a floor or wave is placed.
	 *
	 * COMBAT SECONDS ARE A JUDGEMENT, this session's of 2026-12-20, accepted by the coordinating session as one: every
	 * blow the player or its minions dealt a creature, and every creature's blow on the player, is a moment of combat;
	 * the seconds add each gap between two moments and the gap from the last to the clear, EACH CAPPED AT
	 * `CombatSummaryGapSeconds`. They are read on the floor's own clock, `FloorSecondsSincePlaced`, which moves a beat at
	 * a time, so a gap is measured to the beat.
	 */
	static constexpr float CombatSummaryGapSeconds = 2.0f;
	void NoteCombatBlow(bool bByMinion, float Landed, float ToHealth);
	void NoteCombatMoment();
	void NoteCreatureHealthLost(float Lost);
	/** The line, from its figures and `Ending` (`CombatSummaryEnding`); separate so a test can read the words. */
	static FString CombatSummaryLine(int32 Floor, int32 Floors, int32 Tier, int32 Level, float Seconds,
									 double LandedByPlayer, double LandedByMinions, double BlowsToHealth,
									 double HealthLost, const FString& Ending);

	/**
	 * What the line ends with: nothing for a floor cleared; " (a Horde wave, N left standing)" for a wave cleared or
	 * handed over, N being how many of it stood (the hand-over threshold's count, or 0); " (left with N creatures
	 * alive)" for a floor ended before it was cleared, and " (a Horde wave, left with N creatures alive)" for a wave.
	 */
	static FString CombatSummaryEnding(bool bWave, bool bCleared, int32 Alive);

	/** Trial of Endurance, for the panel and tests: its clock, and whether it was cleared in time or ran out. */
	float TrialOfEnduranceSecondsSoFar() const { return TrialSeconds; }
	bool TrialOfEnduranceClearedInTime() const { return bTrialClearedInTime; }
	bool TrialOfEnduranceRanOut() const { return bTrialRanOut; }

	/**
	 * The vision system: how far the player sees on this floor, in centimetres, or 0 for unlimited, as last worked out
	 * on the beat from the rows in force. A creature further than this from the player is hidden. Issues #1820 and #41.
	 */
	float PlayerSightRadiusCm() const { return PlayerSightRadius; }

	/** The Blackest Shadow, for tests: whether this creature carries the Invisible Stalker buff now. */
	bool IsAnInvisibleStalker(const ACataclysmEnemyCharacter* Creature) const;

	/**
	 * Where a Grave Tide wave rises (issue #2990): of `Cells`, those `GraveTideNearestCm` to `GraveTideFarthestCm` from
	 * `Player` that the player cannot see (`CellSeesCell`, or beyond `SightRadiusCm` when that is above nought). With
	 * none hidden, the band's cells, the farthest first, and `bOutInOrder` true so they are taken in that order. With
	 * none in the band, `Cells` as they are. Public for tests.
	 */
	static TArray<FIntPoint> GraveTideCellsFor(const class ACataclysmDungeonFloor& Floor, const TArray<FIntPoint>& Cells,
											   const FVector& Player, float SightRadiusCm, bool& bOutInOrder);

	/**
	 * Whether a straight line from the middle of `From` to the middle of `To` crosses only floor cells: the floor grid's
	 * own line of sight, which no rock interrupts. Sampled every quarter cell. Pillars and other objects standing on a
	 * floor cell do not block it. On open ground a trench or a depth does not either. Public for tests.
	 */
	static bool CellSeesCell(const struct FCataclysmFloorPlan& Plan, FIntPoint From, FIntPoint To);
	/**
	 * The floor's edge cells farthest from `From`, at most `Count` of them, the farthest first: a
	 * floor cell with a side on rock or off the grid. Where Plague Convergence's waves arrive.
	 */
	static TArray<FIntPoint> ConvergenceArrivalCells(const struct FCataclysmFloorPlan& Plan,
												   FIntPoint From, int32 Count);

	/** Chaos Touched's stacks of one kind, for the floor panel and tests. Issues #1820, #41. */
	int32 ChaosTouchedStacksOf(int32 Kind) const
	{
		return ChaosTouchedStacks.IsValidIndex(Kind) ? ChaosTouchedStacks[Kind] : 0;
	}

	/**
	 * Whether this death was a floor's boss: a Gatekeeper, the creature the game places as a
	 * floor's boss, or any creature at the Boss rung. `IsBoss()` alone asks the rung, which
	 * every creature draws, the Gatekeeper included, so on its own it is a 1% draw.
	 */
	static bool DiedAsAFloorsBoss(const AActor* Died);

private:
	/**
	 * Takes a dungeon of the map as the one being walked: its number, seed, depth, kind, bosses and modifiers.
	 * `EnterEmpireDungeon` and `ResumeEmpireDungeon` both begin with it. Issue #753, the dungeon step.
	 */
	void BindEmpireDungeon(int32 DungeonId, const struct FCataclysmDungeon& Dungeon, class UCataclysmEmpireRun& Run);

	/** `RestoreWalkState`'s rebuild: the steps that rebuild the player's effects and move no timer. Issue #753. */
	void ApplyRestoredWalkEffects();

	/** Unstable Portal's mini-boss: an Abyssal Warden beside the stairs at the mini-boss rung. */
	void RaiseTheUnstablePortalsWarden();

	/** Nothing Is Forgotten, on every death: the player's kill feeds the void. */
	void NoteDeathForNothingIsForgotten(const struct FCataclysmDeathNotice& Notice);

	/**
	 * The void's figures on the boss it fed, and on nothing else. Written at the feeding
	 * and again after any rung change, which rewrites the creature's whole stat block.
	 */
	void ApplyNothingIsForgottenFigures(ACataclysmEnemyCharacter* Creature);

	/**
	 * Whether this is the dungeon's final floor, whose exit holds its final boss: at or past
	 * the dungeon's floor count, in a dungeon of the empire or of more than one floor. The same test
	 * `FCataclysmDungeonFloorRules::BossAtTheExit` makes of depth.
	 */
	bool IsTheFinalFloorForItsBoss() const;

	/**
	 * The rung the floor's population pass puts a placement on: `CataclysmBossRung` for the Gatekeeper on
	 * `IsTheCataclysmBossFloor`, which is the one boss the population places (`FCataclysmFloorPopulator` places a
	 * Gatekeeper only at the exit, and at most one); the Boss rung for the Gatekeeper on a lair's last floor and, since
	 * issue #3047, on every floor whose brief puts a boss at the exit, unless `GatekeeperRarityStep` was set by hand;
	 * and `UCataclysmEnemyRarity::RollTheRarity` for every other, which draws as before. Issue #1324 slice 6d.
	 */
	int32 PopulationRungFor(const FCataclysmEnemyPlacement& Placement) const;

	/** Records `Boss` as this floor's Cataclysm Boss, the one `CataclysmBossNow` answers. Issue #1324 slice 6d. */
	void NoteTheCataclysmBoss(ACataclysmEnemyCharacter* Boss);

	/** Forgets this floor's Cataclysm Boss, as a floor is populated and as the dungeon is left. */
	void ForgetTheCataclysmBoss();

	/**
	 * Every frame while the Cataclysm Boss waits: notes where the player stands the first time, then wakes the boss
	 * when the player has gone `CataclysmBossWakeDistanceCm` across the ground from there.
	 */
	void StepTheWaitingCataclysmBoss();

	/** A hit on the waiting Cataclysm Boss, from anything, wakes it: the player's minion, turret and reflect count. */
	void NoteHitForTheWaitingCataclysmBoss(const struct FCataclysmHitNotice& Notice);

	/** A skill or an attack the player uses wakes the waiting Cataclysm Boss. An aura switching on does not. */
	void NoteSkillForTheWaitingCataclysmBoss(const struct FCataclysmSkillUsedNotice& Notice);

	/**
	 * Any death of the Cataclysm Boss, whoever dealt it: the panel is told at once that the stairs are open. The seal
	 * itself needs no notice -- `CataclysmBossNow` reads the creature -- so it opens without one.
	 *
	 * AND ON THE LAST ARENA, THE HOARD (issue #3037, slice S6): `FCataclysmHoard`'s items, raised by the contributions
	 * that arena holds, with their guaranteed upgrades planned against what the player wears, and the floors' crafting
	 * materials, dropped where the boss fell (`UCataclysmDropSpawner::SpawnTheHoardFor`). Once, and not for a creature
	 * that pays nothing for its death. An earlier arena's boss drops no hoard.
	 */
	void NoteDeathForTheCataclysmBoss(const struct FCataclysmDeathNotice& Notice);

	/** Mixed into the floor plan's seed for the stream the hoard is rolled on. Issue #3037, slice S6. */
	static constexpr int32 HoardDropsSalt = 0x686F6172;

	/**
	 * A placed Boss died: its guaranteed items go on the floor where it fell
	 * (`UCataclysmDropSpawner::SpawnTheBossesGuaranteedDropsFor`), with the dungeon's floor count and whether this is
	 * its last floor. Any death, whoever dealt it; none for a creature that pays nothing for its death. Issue #3047.
	 */
	void NoteDeathForTheFloorBoss(const struct FCataclysmDeathNotice& Notice);

	/** Mixed into the floor plan's seed for the stream a floor boss's guaranteed items are rolled on. Issue #3047. */
	static constexpr int32 FloorBossDropsSalt = 0x626F7373;

	/** Funereal Procession: where it begins and what it drops, each its own draw from the floor's seed. Issue #3025. */
	static constexpr int32 ProcessionStartSalt = 0x636F6666;
	static constexpr int32 ProcessionDropsSalt = 0x696E6C74;

	/** Supply Lines: what a delivered wagon holds, its own draw from the floor's seed. */
	static constexpr int32 SupplyWagonDropsSalt = 0x7761676E;

	/** The coffin's certain items are what a last floor's Boss has in a dungeon this deep: two at the best, two below. */
	static constexpr int32 ProcessionCoffinDropsAsFloors = 20;

	/** Records `Boss` as the boss of a Rift's last floor, the one `RiftBossNow` answers. Issue #51 slice B1. */
	void NoteTheRiftBoss(ACataclysmEnemyCharacter* Boss);

	/**
	 * Makes `Boss`, the Gatekeeper on a lair's last wave, its Cursed Abomination: the flag, its gear's step, and, when
	 * `bScale`, its health and damage times `UCataclysmEmpireRun::AbominationMultiplierFor` -- through its starting health and its
	 * placed damage multiplier, which a save keeps, as an Abyssal Rift's hunter is made stronger. A load passes false,
	 * since the record already carries both. Issue #51 slice B5.
	 */
	void MakeTheCursedAbomination(ACataclysmEnemyCharacter* Boss, bool bScale);

	/** Forgets the Rift's boss, as a floor is populated and as the dungeon is left. */
	void ForgetTheRiftBoss();

	/**
	 * Any death of one of this floor's altars or of the Rift's boss, whoever dealt it: the panel is told at once. The
	 * seals need no notice -- `RiftAltarsStandingNow` and `RiftBossNow` read the creatures -- so they open without one.
	 */
	void NoteDeathForTheRift(const struct FCataclysmDeathNotice& Notice);

	/** The siege's weapons, one in each gun pit, as the floor is populated; its army counted once it stands; and all of it forgotten. */
	void PlaceTheSiegeWeapons();
	void CountTheSiegesArmy();
	void ForgetTheSiege();

	/** The siege's beat: who fires, and how long ago the stairs opened. */
	void StepTheSiege(class ACataclysmPlayerCharacter* Player);

	/** Any death of a weapon or of one of the army, whoever dealt it. */
	void NoteDeathForTheSiege(const struct FCataclysmDeathNotice& Notice);

	/** A Hollow's seals, placed where a new floor is populated, after every other object of it. */
	void PlaceTheHollow();

	/** The seals destroyed, and everything of them forgotten. */
	void ForgetTheHollow();

	/** Who comes in each seal's waves: the floor's own kinds in their groups, drawn a second time for each seal. */
	void DrawTheHollowsWaves();

	/** A Hollow's beat: the seals held or draining, what rises, and the boss asleep or awake. */
	void StepTheHollow(class ACataclysmPlayerCharacter* Player);

	/** Those of the called waves whose turn it is and for whom there is room go under their marks. */
	void SendTheHollowsWaves();

	/** A mark on the floor where a voidling rises `FCataclysmHollowSeal::RiseWarningSeconds` later. */
	void BeginAHollowVoidling(int32 SealIndex);

	/** A shut seal is a light like the floor's others. */
	void MakeALightOfTheShutSeal(int32 SealIndex);

	/** One mark for each crack, in the Void's colour, that goes as its last creature has risen. It does no damage. */
	void MarkWhereItRises(FIntPoint Cell);

	/** Those whose mark is over come. */
	void RaiseTheHollowsWaiting();

	/** The floor's boss asleep or awake, as `HollowsBossSleeps` says. */
	void SettleTheHollowsBoss();

	/** A Quest floor's beat: the first one that finds it done pays its item and tells the run. */
	void StepTheQuestFloor();

	/** The starvation curse, as a floor carrying it begins: one more stack of one kind. */
	void AddAStarvationCurse();

	/**
	 * The starvation curse, on the beat: puts the stacks back on the player after a floor
	 * change took them off. Runs on any floor while stacks are held, because the stacks are
	 * the dungeon's and outlast floors that do not carry the row.
	 */
	void StepStarvationCurse(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** The starvation curse, on every death: a floor's boss or the player clears it. */
	void NoteDeathForStarvationCurse(const struct FCataclysmDeathNotice& Notice);

	/** Trick or Treat, on every take: a clicked drop on a floor carrying the row rolls. */
	void OnLootTaken(const struct FCataclysmLootTakenNotice& Notice);

	/** A skill used anywhere on the floor. Wild Magic's roll. Issues #1820 and #41. */
	void OnSkillWasUsed(const struct FCataclysmSkillUsedNotice& Notice);

	/** Echo Chamber's half of a skill use: draws the copy that is fired on the next tick. Issues #1820 and #41. */
	void NoteSkillUseForEchoChamber(const struct FCataclysmSkillUsedNotice& Notice);

	/**
	 * A cleanse, on every character cleansed: when it is the player, the dungeon stacks whose rows say they are
	 * cleansed are cleared -- Raw Sewage's, the Starvation Curse's, and Chaos Touched's debuff kinds. The rest are
	 * kept, as their rows name another remedy or none. Ruled 2026-09-26.
	 */
	void OnSomethingWasCleansed(AActor* Character);

	/** Trick or Treat's trick: two creatures of the floor's kinds where the drop lay. */
	void RaiseTheTrickOrTreatPair(const FVector& Where);

	/** Chaos Touched, as a floor carrying it begins: one more stack of one kind. */
	void AddAChaosTouch();

	/** Chaos Touched, on the beat: its stacks back on the player after a floor change. */
	void StepChaosTouched(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** Chaos Touched, on every death: a floor's boss cleanses the debuffs, the player all. */
	void NoteDeathForChaosTouched(const struct FCataclysmDeathNotice& Notice);

	/** The Reaper, on the beat: counts the floor's seconds and raises it when due. */
	void StepTheReaper();

	/** A standing Reaper's walk, on every beat: half `Player`'s walk now (issue #2988). */
	void StepTheReapersWalk(class ACataclysmPlayerCharacter* Player);

	/** The Reaper itself: a Wraith at the entrance that cannot be hurt, walking slowly (an Abyssal Warden until
	 *  2026-11-26). */
	void RaiseTheReaper();

	/**
	 * The Reaper leaves: a standing one is destroyed and forgotten. When a Horde arena's last wave is cleared, so the
	 * player loots the cleared arena without it (issue #3227). Nothing if none stands.
	 */
	void SendTheReaperAway();

	/** The Reaper, on every blow: one of its that lands on the player kills them. */
	void NoteHitForTheReaper(const struct FCataclysmHitNotice& Notice);

	/** The Corrupted Stalker, on the beat: counts the floor's seconds, raises it when due, and keeps its health. */
	void StepTheCorruptedStalker();

	/**
	 * The Corrupted Stalker itself: an authored entry's build, at the farthest cell or at the entrance, or at `At` when
	 * given, which is where a load puts the one standing at the save. Issue #753, Group 3d-4b.
	 */
	void RaiseTheCorruptedStalker(const FVector* At = nullptr);

	/**
	 * A hunter's share of its health and its potion charges, read from it, or false when it is null or not standing
	 * alive. The Corrupted Stalker's and the corrupted double's (issue #2688).
	 * `OutCharges` is left empty when it holds no potions. The beat keeps them with this, and a save writes them. 3d-4b.
	 */
	static bool CorruptedStalkerCarriesNow(const ACataclysmCorruptedStalkerCharacter* Hunter, float& OutShare,
										   TArray<float>& OutCharges);

	/** The Corrupted Stalker, on every death: its own is the dungeon's last of it. */
	void NoteDeathForTheCorruptedStalker(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Where a hunter -- the Corrupted Stalker or the corrupted double -- arrives: on the first floor it hunts, the walkable
	 * cell farthest from the player, out of sight; on every floor after, the entrance, as if it took the stairs after
	 * them. Standing at the height of `Class`. One function, so the two hunters cannot drift apart. `OutCell` is the cell.
	 */
	FVector WhereAHunterArrives(bool bHasHunted, TSubclassOf<ACataclysmEnemyCharacter> Class, FIntPoint& OutCell) const;

	/**
	 * A hunter raised on a floor after its first, given the share of its health and the potion charges it carried. The
	 * Corrupted Stalker's and the corrupted double's. A share is never below 1%.
	 */
	static void GiveAHunterWhatItCarried(ACataclysmCorruptedStalkerCharacter& Hunter, float HealthShare,
										 const TArray<float>& PotionCharges);

	/**
	 * The corrupted double, on the beat, while it hunts this floor or stands: counts the floor's seconds, raises it when
	 * due (the Stalker's sixty seconds on the first floor it hunts and thirty after, J1), and keeps its health and
	 * potions while it stands. Issue #2688.
	 */
	void StepTheConsumptionDouble();

	/**
	 * The corrupted double itself, wearing the build the player state captured at the crossing (O4), or, for a character
	 * marked before the record kept builds, the build the player wears now. At the farthest cell or the entrance, as
	 * the Stalker, or at `At` when given, which is where a load puts the one standing at the save.
	 */
	void RaiseTheConsumptionDouble(const FVector* At = nullptr);

	/**
	 * The corrupted double, on every death. ITS OWN DEATH, HOWEVER IT CAME (J3), CLEARS THE MARK (O1): the residue on
	 * every worn item set to zero, the mark and the captured build taken off, the hunt reset, and the character record
	 * written. Its kills refill its potions, as the Stalker's do.
	 */
	void NoteDeathForTheConsumptionDouble(const struct FCataclysmDeathNotice& Notice);

	/** A Timed dungeon's clock is given the seconds of the floor the walk is on, at the run's tier. */
	void GiveTheTimedClockThisFloor();

	/** A Timed dungeon's clock on every frame of play: the time off it, and the character's death at nought. */
	void StepTheTimedClock(float DeltaSeconds);

	/** A Timed dungeon's clock on every death: a second for a kill by the player or anything of theirs that pays. */
	void NoteDeathForTheTimedClock(const struct FCataclysmDeathNotice& Notice);

	/** The double's hunt, all of it, back to where a dungeon begins: leaving a dungeon, and killing the double. */
	void ResetTheConsumptionDoubleHunt();

	/** Puts a warning of the double on the player's screen. Nothing for empty words. See `FCataclysmDoubleWarning`. */
	void WarnOfTheDouble(const FString& Words);

	/**
	 * Sets `bDoubleHuntsThisFloor` from the mark, as a floor is entered, and redraws the floor panel when it changed.
	 * `GoToFloor` and `StartPlay` are its callers.
	 */
	void NoteTheConsumptionDoubleAsAFloorIsEntered();

	/** Blood Bond, on the beat: the first elite that notices the player takes the bond. */
	void StepBloodBond(class ACataclysmPlayerCharacter* Player);

	/**
	 * The vision system, on the beat: the sight worked out from the rows in force, every creature beyond it hidden and
	 * every other shown, and the camera darkened while sight is limited.
	 */
	void StepVision(class ACataclysmPlayerCharacter* Player);

	/**
	 * The vision system: the player's sight as last worked out, and the creatures it hid, so only those are shown
	 * again. Issues #1820 and #41.
	 */
	float PlayerSightRadius = 0.0f;
	TSet<TWeakObjectPtr<ACataclysmEnemyCharacter>> HiddenBySight;

	/**
	 * The Blackest Shadow: the creatures carrying the Invisible Stalker buff now, so only those have it taken off again.
	 * Issues #1820 and #41.
	 */
	TSet<TWeakObjectPtr<ACataclysmEnemyCharacter>> InvisibleStalkers;

	/** Whether the last beat gave the enemies Shadowy Enemies' evasion, so a floor without the row takes it off once. */
	bool bShadowyEnemiesHeld = false;

	/**
	 * Shadowy Enemies, on the beat: every enemy evades at least the row's share of hits
	 * (`ACataclysmEnemyCharacter::SetLeastEvasionPercent`), and on a floor without the row none does for it.
	 */
	void StepShadowyEnemies();

	/** Blood Bond, on every death: the player's death kills the elite bonded on this floor. */
	void NoteDeathForBloodBond(const struct FCataclysmDeathNotice& Notice);

	/** Plague Convergence, on the beat: the clock, the waves and the disease's burn. */
	void StepPlagueConvergence(class ACataclysmPlayerCharacter* Player,
							   class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** Plague Convergence, on every blow: one of its creatures' landed blows adds a stack. */
	void NoteHitForPlagueConvergence(const struct FCataclysmHitNotice& Notice);

	/** Plague Convergence, on every death: the player's own clears the disease. */
	void NoteDeathForPlagueConvergence(const struct FCataclysmDeathNotice& Notice);

	/** Divine Wrath, on the beat: a beam when one is due, aimed at the player, killing creatures. */
	/** Echoes of the Past, on every death: a creature's kind, rung and last attack are kept. */
	void NoteDeathForEchoesOfThePast(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Records a death for the Lich's Raise the Fallen (`FallenThisFloor`). `bAnotherRuleRaisedIt` is true when Undying
	 * Will, Haunting or Dead Rising already got this death back up, so it is not raised a second time.
	 */
	void NoteDeathForRaiseTheFallen(const struct FCataclysmDeathNotice& Notice, bool bAnotherRuleRaisedIt);

	/**
	 * Echoes of the Past, on the beat: on the floor's first, the last floor's dead stand across it; on every beat
	 * after, each echo notices the player, moves in, strikes once and vanishes on its own clock. Issue #2740.
	 */
	void StepEchoesOfThePast(class ACataclysmPlayerCharacter* Player);

	/** Echoes of the Past, on the floor's first beat: every one of the last floor's dead not spent stands. */
	void RaiseTheEchoes(const class ACataclysmPlayerCharacter* Player);

	/** Every echo standing is destroyed and forgotten. */
	void DismissTheEchoes();

	/** Plague Harbingers, on the beat: trails laid, the player burned by them, creatures in them empowered. */
	void StepPlagueHarbingers(class ACataclysmPlayerCharacter* Player,
							  class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** Take a Plague Harbinger's trail from the floor, at its death or when it runs away. False for any other creature. */
	bool CleanseTheTrailOf(ACataclysmEnemyCharacter* Harbinger);

	/** Plague Harbingers, on every death: a Harbinger's trail goes and those near it are weakened. */
	void NoteDeathForPlagueHarbingers(const struct FCataclysmDeathNotice& Notice);

	/** Every Harbinger unmarked and every trail forgotten; the zones go with the floor. */
	void ForgetThePlagueHarbingers();

	/** Wings of the Host, on the beat: a flyover marked every thirty seconds, landing three later. */
	void StepWingsOfTheHost(class ACataclysmPlayerCharacter* Player);

	/** Eternal Chorus: this arena's sources, placed where a new arena is populated. */
	void PlaceTheChoruses();

	/** Every chorus source destroyed and forgotten. */
	void ForgetTheChoruses();

	/** Necrotic Bloom: this arena's flowers, placed where a new arena is populated. */
	void PlaceTheBlooms();

	/** Every flower destroyed and forgotten. Their waves' creatures are the floor's and go with it. */
	void ForgetTheBlooms();

	/** Necrotic Bloom, on the beat: each living flower's clock, and its wave when one is due. */
	void StepNecroticBloom();

	/**
	 * THE DEATH ARENA'S 24 HEADSTONES, all inactive, placed where a new arena is populated: only in the graveyard,
	 * which only the Death Cataclysm's arena is. `docs/Proposal_Death_Cataclysm_Boss.md`, slice 2.
	 */
	void PlaceTheHeadstones();

	/** Every headstone destroyed and forgotten, with the fight's activations and its draw. */
	void ForgetTheHeadstones();

	/**
	 * The headstones, on the beat: one destroyed is broken and never active again; then every activation due at the
	 * Cataclysm Boss's share of health is drawn and made active at 4% of its maximum health. On every floor, outside
	 * `StepFloorRulesThatChange`, which returns early on a floor carrying none of its rules.
	 */
	void StepTheHeadstones();

	/** Makes the headstone at `Index` active at 4% of `BossMaxHealth`. */
	void ActivateTheHeadstone(int32 Index, float BossMaxHealth);

	/**
	 * Raises one Risen from the grave of the headstone at `Index`, `FCataclysmGraveRisen::GravePlace` from the bier, on
	 * the boss's side, paying nothing, with its health and hit as shares of `Boss` now. Null when it could not be spawned.
	 */
	ACataclysmGraveRisenCharacter* RaiseFromTheGrave(int32 Index, const ACataclysmEnemyCharacter& Boss);

	/**
	 * THE OPEN GRAVES, ON THE BEAT: each active headstone's grave opened if it is not, at 40% a second of `Boss`'s
	 * weapon damage now, and every other one closed, a glowing one's glow stopped (G8). Every grave closed and every glow
	 * stopped when `Boss` is null: the boss is dead or gone (G10). Slice 3c of the Death boss.
	 */
	void OpenAndCloseTheGraves(const ACataclysmEnemyCharacter* Boss);

	/** Stops headstone `Index`'s glow, if it glows, and raises nothing. */
	void StopTheGlow(int32 Index);

	/** Destroys headstone `Index`'s grave marker, if it has one. */
	void StopTheMark(int32 Index);

	/**
	 * EVERY FRAME: while a grave is marked, once the Death boss's channel has ended, opens the marked graves, destroys the
	 * marks and every ember still flying. With the boss dead or gone, closes every grave instead.
	 */
	void OpenTheMarkedGravesIfTheChannelEnded();

	/**
	 * EVERY FRAME (row 11): once an ordinary activation's 1.5 s has passed, opens its grave, through
	 * `OpenAndCloseTheGraves`, and destroys every soul ember that has arrived. With the boss dead or gone, closes every
	 * grave instead. One test of a bool on every other frame.
	 */
	void OpenTheGravesWhoseMarkEnded();

	/** Gives a Risen its health and its hit as shares of `Boss` now: on its raising, and again on a load. */
	static void GiveTheRisenTheBosssFigures(ACataclysmGraveRisenCharacter& Risen, const ACataclysmEnemyCharacter& Boss,
										   bool bFullHealth);

	/** Golden Spires: this arena's spires, placed where a new arena is populated. */
	void PlaceTheSpires();

	/** Every spire and its zone destroyed and forgotten. */
	void ForgetTheSpires();

	/** The Ascendant's Heavenly Core, placed on its last floor where a new arena is populated. 2026-10-22. */
	void PlaceTheHeavenlyCore();

	/** The Heavenly Core destroyed and forgotten. */
	void ForgetTheHeavenlyCore();

	/**
	 * A Rift's altars for this floor, `RiftAltarsOnThisFloor` of them, placed where a new arena is populated, where a
	 * floor source stands (`EternalChorusCells` on `RiftAltarCellsSalt`): each the floor boss's health, never attacking,
	 * paying nothing, raised by the rule. Issue #51 slice B1.
	 */
	void PlaceTheRiftAltars();

	/** This floor's altars destroyed and forgotten. */
	void ForgetTheRiftAltars();

	/** Pestilent Empowerment: this arena's beacons, placed where a new arena is populated. */
	void PlaceTheBeacons();

	/** Every beacon destroyed and forgotten. The count carried from earlier floors is not touched. */
	void ForgetTheBeacons();

	/**
	 * Pestilent Empowerment: adds every beacon still standing and not yet counted to the count carried
	 * to later floors, and marks it counted. Called as the player leaves a floor or a Horde wave.
	 */
	void CountThePlagueBeaconsLeftStanding();

	/** Pestilent Empowerment, on the beat: every creature's multiplier for the count carried to this floor. */
	void StepPestilentEmpowerment(class ACataclysmPlayerCharacter* Player);

	/** Portal Unleashing: this arena's portals, placed where a new arena is populated. */
	void PlaceThePortals();

	/** Reality Rifts: this arena's rifts chosen, where a new arena is populated. Drawn on the next beat. */
	void PlaceTheRealityRifts();

	/** Reality Rifts, on the beat: the rifts drawn, a step into one answered, and the gift written on the player. */
	void StepRealityRifts(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Reality Rifts' hidden chamber: whether a floor with this plan gets one. The floor carries the row, is not a
	 * Horde arena, and its seed says so (`UCataclysmDungeonModifierEffects::RealityChamberOnFloor`).
	 */
	bool FloorGetsARealityChamber(const FCataclysmFloorPlan& Plan) const;

	/**
	 * The hidden chamber, on the beat, called by `StepRealityRifts`: both ends of its rift drawn, a step into either
	 * end answered by carrying the player to the other, and the reward rolled on the first arrival.
	 */
	void StepTheRealityChamber(class ACataclysmPlayerCharacter* Player);

	/** The hidden chamber forgotten: its rift, its reward's state and its blocks. A new arena and leaving the dungeon. */
	void ForgetTheRealityChamber();

	/** A player standing in the hidden chamber is stood at the floor's entrance. True when one was moved. */
	bool TakeThePlayerOutOfTheRealityChamber();

	/** Luxury Hoarders: this arena's hoards, their piles and guards, placed where a new arena is populated. */
	void PlaceTheHoards();

	/** The hoards' record forgotten. Their drops lie where they are, and their guards are the floor's. */
	void ForgetTheHoards();

	/** Luxury Hoarders, on a death: a guard's death updates the panel. */
	void NoteDeathForLuxuryHoarders(const struct FCataclysmDeathNotice& Notice);

	/** Insanity Bursts, on the beat: its clock, its warning, the burst, and the lock written on the player. */
	void StepInsanityBursts(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Insanity Bursts: whether a living minion of this player's stands, an `ACataclysmMinion` whose owner chain reaches
	 * them, summons and deployables alike. A madness burst is drawn only then.
	 */
	bool PlayerHasALivingMinion(const AActor* Player) const;

	/**
	 * Funereal Procession: this floor's bearers and coffin raised far from the way out, where a new floor is populated.
	 * `Saved` is a loaded walk's record, which says how far they had come and what each had left. Not in an arena whose
	 * waves walk in, nor on a Cataclysm boss's floor.
	 */
	void PlaceTheProcession(const struct FCataclysmSavedWalk* Saved = nullptr);

	/**
	 * Funereal Procession: the floor its start and its way are chosen on, THE SAME WHENEVER IT IS ASKED, so that a loaded
	 * floor gives the way the saved distance belongs to. Every section barrier's cell is open, because the player opens it on
	 * the way to the stairs, and `OutMayBeShut` names them. EVERY SHORTCUT GATE'S CELL IS ROCK, OPEN OR SHUT: some stay shut
	 * for the whole floor, and there is always a way round a shortcut. So is every statue's, woken or not, and every chasm's,
	 * and every cell that a solid thing took when the floor was built, broken since or not (`CellsTakenBeforeTheWays`).
	 * A pillar or pit raised during play is not there, and none is raised on the way (`CellsHeldOrWarned`).
	 */
	struct FCataclysmFloorPlan PlanForTheProcession(TSet<FIntPoint>& OutMayBeShut) const;

	/** Funereal Procession: this floor's bearers, coffin and drawing taken away. How many are left is kept. */
	void ForgetTheProcession();

	/** Funereal Procession: one certain item for each fallen bearer and four for the broken coffin. */
	void NoteDeathForTheProcession(const struct FCataclysmDeathNotice& Notice);

	/** Funereal Procession: the panel's sentence when what is happening has changed. */
	void ShowTheProcessionOnThePanel();

	/**
	 * Supply Lines: this floor's wagon beside the player's arrival, where a new floor is populated, with what health it has
	 * left. `Saved` is a loaded walk's record, which says how far it had rolled. None in a Horde arena, on a Cataclysm
	 * boss's floor, on the dark floor under a chasm, nor once destroyed.
	 */
	void PlaceTheWagon(const struct FCataclysmSavedWalk* Saved = nullptr);

	/** Supply Lines: this floor's wagon taken away. What health it has left is kept. */
	void ForgetTheWagon();

	/** Supply Lines, on the beat: the boss it waits for, its delivery, its loss, and the panel's sentence. */
	void StepSupplyLines(class ACataclysmPlayerCharacter* Player);

	/** Supply Lines: what the panel says of the wagon. */
	FString SupplyWagonLine() const;

	/** Whether an ended walk would end a dungeon of the empire here: one is bound, and the playtest switch is off. */
	bool AWalkOfTheEmpireCanEndHere() const;

	/**
	 * What a death and Supply Lines' wagon share: the bound dungeon resolves if it is the kind that does, the walk ends and
	 * its days run. `bADeath` also charges the death's days and keeps the death.
	 */
	bool EndTheWalkAsLost(class UCataclysmEmpireRun& Run, bool bADeath);

	/** Quarantine Breach: this arena's containment, placed where a new arena is populated, holding one kind. */
	void PlaceTheQuarantine();

	/** The containment, what it released and their patches destroyed and forgotten. */
	void ForgetTheQuarantine();

	/**
	 * The kind the containment holds, as the creature panel names it ("Abyssal Warden"), from the kind's class's
	 * archetype row; the populator's own name for it when the table cannot say.
	 */
	FString QuarantineHeldName() const;

	/** Quarantine Breach, on a death: the containment's releases its group; a released creature's leaves a patch. */
	void NoteDeathForQuarantineBreach(const struct FCataclysmDeathNotice& Notice);

	/** Infection Bloom: this arena's bloom, placed where a new arena is populated. */
	void PlaceTheBloom();

	/** The bloom, its patches and the waves' record destroyed and forgotten. */
	void ForgetTheInfectionBloom();

	/** Infection Bloom, on the beat: the patches drawn and spread, the damage they give, and the waves. */
	void StepInfectionBloom(class ACataclysmPlayerCharacter* Player);

	/** Infection Bloom, on a death: the bloom's own ends its spread and sends the surge. */
	void NoteDeathForInfectionBloom(const struct FCataclysmDeathNotice& Notice);

	/** `Count` of the floor's own kinds beside `Where`, at Common; the floor's creatures when `bTheFloors`. */
	TArray<ACataclysmEnemyCharacter*> InfectionBloomSend(const FVector& Where, int32 Count, bool bTheFloors);

	/** Abyssal Rifts: this floor's rifts, placed where a new arena is populated. None on a Horde arena. Issue #2864. */
	void PlaceTheRifts();

	/** Every rift, its zone and every hunter it sent destroyed and forgotten. The successes stay. */
	void ForgetTheRifts();

	/**
	 * One rift gone, with its zone: it sends no more. Its hunters stay, and its place in the list is kept. A rift
	 * killed in play goes through its own death; `bDestroyTheRift` destroys one a load closes.
	 */
	void CloseTheRiftAt(int32 Index, bool bDestroyTheRift);

	/**
	 * Abyssal Rifts, on the beat: the reward written on the player when the successes changed, each rift's zone kept
	 * drawn, its age counted, and a hunter sent by each rift whose clock has run and whose own hunters standing are
	 * under the cap, as strong as the rift's age makes it.
	 */
	void StepAbyssalRifts(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** Abyssal Rifts: a rift killed is a success and sends no more; the player's death ends the successes. */
	void NoteDeathForAbyssalRifts(const struct FCataclysmDeathNotice& Notice);

	/** Swarm of Locusts: this arena's shelters chosen, where a new arena is populated. Drawn on the next beat. */
	void PlaceTheShelters();

	/** Every shelter and any swarm destroyed and forgotten, and the swarm's clock started again. */
	void ForgetTheLocusts();

	/**
	 * Swarm of Locusts, on the beat: the shelters kept drawn, a swarm when one is due, its warning and its travel,
	 * the burn once a second for a player it covers who is in no shelter, and the swarm gone when it has crossed.
	 */
	void StepSwarmOfLocusts(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** Warzone Control Points: this arena's points chosen, where a new arena is populated. Drawn on the next beat. */
	void PlaceTheControlPoints();

	/** Warzone Control Points: the zones, the counts, the captures and the wave clock forgotten; the cells kept. */
	void ForgetTheWarzoneHold();

	/**
	 * Warzone Control Points, on the beat: the points drawn, the count for the one the player stands in, a wave when
	 * one is due, a capture, and the strength of the points held written on the player.
	 */
	void StepWarzoneControlPoints(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** Warzone Control Points: a wave near this point; returns how many creatures came. */
	int32 SendWarzoneWave(const FVector& Point);

	/** Warzone Control Points: a captured point's allied soldiers beside it, on the player's side; how many came. */
	int32 BringWarzoneAllies(const FVector& Point, class ACataclysmPlayerCharacter* Player);

	/** Warzone Control Points: every allied soldier the points brought removed. At the floor change and with the hold. */
	void EndTheWarzoneAllies();

	/** Raw Sewage: this arena's rivers chosen, where a new arena is populated. Drawn on the next beat. */
	void PlaceTheRivers();

	/** Every river mark destroyed and forgotten. The stacks are the dungeon's and are not touched. */
	void ForgetTheRivers();

	/**
	 * Raw Sewage, on the beat: the rivers kept drawn, a stack for entering one and one each further
	 * `RawSewageSecondsPerStack` in it, the burn once a second on any floor while a stack is held, and the disease
	 * tag held while any is.
	 */
	void StepRawSewage(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** Raw Sewage: a floor's boss's death, or the player's, clears every stack. */
	void NoteDeathForRawSewage(const struct FCataclysmDeathNotice& Notice);

	/** Demonic Guide: this arena's guide raised at the entrance, where a new arena is populated. */
	void PlaceTheGuide();

	/** Demonic Guide: the guide and its chain destroyed and forgotten. */
	void ForgetTheGuide();

	/**
	 * Demonic Guide, on the beat: the guide sent to the exit or told to wait, its chain drawn around it, and the damage
	 * a player beyond the chain takes written on the player.
	 */
	void StepDemonicGuide(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** The Plaguebearer's beat: its flight, the stacks, and every other floor creature's multiplier. Issue #41. */
	void StepPlaguebearer(class ACataclysmPlayerCharacter* Player);

	/** Morale Break's beat: a leader's death, the flight, the escape and the return. Issues #1820 and #41. */
	void StepMoraleBreak(class ACataclysmPlayerCharacter* Player);

	/**
	 * Writes the floor population's group onto a creature it placed: `PackGroup` and `PackMiddleCell`. Called only where
	 * the floor's own population is spawned, all at once or as a wave. Issues #1820 and #41, for Morale Break.
	 */
	void NoteThePack(ACataclysmEnemyCharacter* Enemy, const FCataclysmEnemyPlacement& Placement) const;

	/** Famished Beasts' beat: which creatures seek drops, and each one standing on a drop eats it. Issue #41. */
	void StepFamishedBeasts();

	/** Puts back, on every thrall a player commands, each value a floor rule set on it. Issue #1202. */
	void StepPlayersFollowers();

	/**
	 * Writes back onto the player, at once, every dungeon-long rule that changes its maximum health, so the floor's
	 * start reads the maximum they leave. Issue #2190; the reason and the guard are on the definition.
	 */
	void WriteTheMaximumHealthRulesBack();

	/**
	 * Every caller's way to apply the floor's rules to the player: `ApplyFloorRulesToPlayer`, then
	 * `WriteTheMaximumHealthRulesBack`, then health restored to the lower of what it was and the maximum they leave.
	 * Issue #2190; the reason is on the definition.
	 */
	void ApplyFloorRulesKeepingHealth();

	/**
	 * Famished Beasts: an eater's damage and maximum health for the drops it has eaten. Issues #1820 and #41.
	 * `bFreshBlock` after a rung change has written its whole stat block over, as Soul Harvest's is: nothing this rule
	 * added is still on it.
	 */
	void StrengthenTheEater(ACataclysmEnemyCharacter* Eater, bool bFreshBlock = false);

	/**
	 * After a rung change has written a creature's whole stat block over, put the floor rules' health shares back on
	 * the new rung's maximum: a Carrion feeder's, with Carrion Feast's own record taken again from that maximum, and
	 * the drops it ate for Famished Beasts. Called by Volatile Evolution and Blood-Forged Champions right after the
	 * rung is written, before the pools are held to the new maximum. Issues #1820 and #41.
	 */
	void PutTheHealthSharesBack(ACataclysmEnemyCharacter* Creature);

	/**
	 * Soul Harvest's share of a maximum health of `OwnMaximum`, for the souls this creature holds, recorded as what they
	 * added; nothing for a creature holding none. For a rule that writes a maximum from its own record -- Carrion Feast,
	 * and Famished Beasts on a feeder -- to put the souls' share back on top of what it writes. Issue #2723.
	 */
	float SoulHarvestHealthShareOn(ACataclysmEnemyCharacter* Creature, float OwnMaximum);

	/** Every portal, its zone and every creature it sent destroyed and forgotten. */
	void ForgetThePortals();

	/**
	 * Portal Unleashing, on the beat: each portal's zone kept drawn, and one creature sent by each portal whose
	 * clock has run and whose own creatures standing are under the cap.
	 */
	void StepPortalUnleashing();

	/**
	 * The cells `EternalChorusCells` and `InfestedVeinsCells` share: every floor cell at least
	 * `EternalChorusApartCm` from the entrance -- beside a wall as well when asked -- in an even shuffle,
	 * then the first that are that far from every one already taken.
	 *
	 * THE SHUFFLE IS DRAWN ON A STREAM SEEDED FROM THE FLOOR'S SEED MIXED WITH `Salt`, as `GatedShortcutStream` is
	 * made, and not on the global random. Issue #2342, ruled 2026-10-12. The candidates are gathered row by row and
	 * column by column before it, so the same plan, seed and salt give the same cells in the same order. `Salt` is
	 * the calling rule's own. The candidates are the plan's walkable cells AS IT STANDS, so a rule that closes or
	 * carves cells before this is asked still moves what another rule is given.
	 */
	static TArray<FIntPoint> FloorSourceCells(const ACataclysmDungeonFloor& Floor, int32 Count, bool bBesideAWallOnly,
											  int32 Salt,
											  const TSharedPtr<const struct FCataclysmPlacedThing>& Thing = nullptr);

	/** Infested Veins: this arena's veins, placed where a new arena is populated, and its count reset. */
	void PlaceTheVeins();

	/** Every vein and its zone destroyed and forgotten. */
	void ForgetTheVeins();

	/**
	 * This arena's lights for voidlings chosen, where a new arena is populated: Void Parasite's one, or a Void floor's
	 * own. Drawn on the next beat.
	 */
	void PlaceTheVoidlingLights();

	/**
	 * Floor objects of one rule on this floor: up to `Count`, on Eternal Chorus's cells -- away from the entrance, so
	 * the player walks to one -- each carrying the rule's key, the name and the prompt given. The caller gives each its
	 * choices and keeps them. Issues #1820 and #41. Taken out of Grim Totems so every rule that places a floor object
	 * places it the one way. `CellsSalt` is the calling rule's own salt for the cell picker, so two rules that
	 * place floor objects on one floor are not given the same cells. Issue #2342.
	 */
	TArray<class ACataclysmFloorObject*> PlaceFloorObjects(FName RuleKey, int32 Count, int32 CellsSalt,
														   const FString& DisplayName, const FString& Prompt);

	/**
	 * Up to `Count` creatures of the floor's own kinds, on cells beside a point `AwayCm` from `At` at a random angle --
	 * or around `At` when that point has no floor within reach -- at `FixedRung`, or a rung drawn as usual when it is
	 * -1, noticing the player from `SightMultiplier` times the ordinary distance. Each is raised by a rule and is one of
	 * the floor's creatures, paying as its rung does. Issues #1820 and #41. Taken out of Grim Totems' embrace so every
	 * rule that brings creatures after the player brings them the one way.
	 */
	TArray<ACataclysmEnemyCharacter*> BringCreaturesNear(const FVector& At, float AwayCm, int32 Count, int32 FixedRung,
														 float SightMultiplier);

	/** Grim Totems: this arena's totems placed, where a new arena is populated. */
	void PlaceTheTotems();

	/** Battlefield Relics: this arena's relics placed, where a new arena is populated. Issues #1820 and #41. */
	void PlaceTheRelics();

	/** Battlefield Relics: every relic destroyed and forgotten, and the spirits forgotten. */
	void ForgetTheRelics();

	/** Battlefield Relics: the one choice at a relic. */
	bool ChooseAtBattlefieldRelic(class ACataclysmFloorObject* Relic, FName ChoiceKey);

	/** Battlefield Relics, on the beat: each kind's buff written when it changed and counted down. */
	void StepBattlefieldRelics(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** Pandora's Box: this arena's boxes placed, where a new arena is populated. Issues #1820 and #41. */
	void PlaceTheBoxes();

	/** Pandora's Box: every box destroyed and forgotten, and every wave under way forgotten. */
	void ForgetTheBoxes();

	/** Pandora's Box: the one choice at a box. */
	bool ChooseAtPandorasBox(class ACataclysmFloorObject* Box, FName ChoiceKey);

	/** Pandora's Box, on the beat: each box's next wave, once the last is all dead. */
	void StepPandorasBox();

	/** Carrion Feast's purification altar: this arena's altar placed, where a new arena is populated. #1820, #41. */
	void PlaceTheAltar();

	/** Carrion Feast's purification altar: the altar and its zone destroyed, and the consecration forgotten. */
	void ForgetTheAltar();

	/** Carrion Feast's purification altar: the one choice at it. */
	bool ChooseAtPurificationAltar(class ACataclysmFloorObject* Altar, FName ChoiceKey);

	/** Infernal Beacons: this arena's beacon placed, where a new arena is populated. Issues #1820 and #41. */
	void PlaceTheInfernalBeacons();

	/** Infernal Beacons: every beacon standing destroyed and forgotten; the dungeon's stacks are kept. */
	void ForgetTheInfernalBeacons();

	/** Infernal Beacons: the one choice at a beacon. */
	bool ChooseAtInfernalBeacon(class ACataclysmFloorObject* Beacon, FName ChoiceKey);

	/** War Banner: this arena's banner placed, where a new arena is populated, and the last one's forgotten. #1820, #41. */
	void PlaceTheWarBanner();

	/** War Banner: the banner, its zone and its hold forgotten. */
	void ForgetTheWarBanner();

	/** War Banner: the one choice at the banner, which plants it where it stands and brings the first wave. */
	bool ChooseAtWarBanner(class ACataclysmFloorObject* Banner, FName ChoiceKey);

	/** War Banner: one wave of assailants brought near the planted banner. */
	void BringABannerWave();

	/** War Banner, on the beat: the zone drawn, the hold counted, the waves brought and the aura written. */
	void StepWarBanner(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Fragmented Reality, on the beat: whether the player stands in the Fragmented section, the draw made on the
	 * beat they are first found inside, and the pair written on the player when it changed. Issues #1820 and #41.
	 */
	void StepFragmentedReality(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Forced Tithes, on every floor and every wave: angels owed if the last altar was left unpaid, the last altar
	 * forgotten, and this floor's placed at the exit unless it is the dungeon's last. Issues #1820 and #41.
	 */
	void PlaceTheTitheAltar();

	/** Forced Tithes: the altar and this floor's tithe forgotten. The angels owed are not touched. */
	void ForgetTheTitheAltar();

	/** Forced Tithes: a choice at the altar, a price paid or the tithe refused. */
	bool ChooseAtTitheAltar(class ACataclysmFloorObject* Altar, FName ChoiceKey);

	/**
	 * Forced Tithes: whether the player can pay this price now, and what paying takes -- the potion slot or the
	 * material. False for a key that is not a price.
	 */
	bool CanPayTheTithe(FName ChoiceKey, class ACataclysmPlayerCharacter* Player, int32* OutPotionSlot,
						FName* OutMaterial) const;

	/** Forced Tithes: the angels brought near this point. */
	void BringTheTitheAngels(const FVector& At);

	/** Forced Tithes, on the beat: owed angels brought to the entrance, and the altar's prices shown as payable or not. */
	void StepForcedTithes(class ACataclysmPlayerCharacter* Player);

	/**
	 * Pact of Temptation, on every floor and every wave: last floor's accepted pact becomes this floor's buff, the last
	 * altar goes, and this floor's is placed at the exit offering pacts unless it is the dungeon's last. #1820, #41.
	 */
	void PlaceThePactAltar();

	/** Pact of Temptation: the altar and its offer forgotten. The buffs and curses are not touched. */
	void ForgetThePactAltar();

	/** Pact of Temptation: a pact accepted at the altar. */
	bool ChooseAtPactAltar(class ACataclysmFloorObject* Altar, FName ChoiceKey);

	/**
	 * Sanctioned Passage, on every floor and every wave: the last gate forgotten, and this floor's placed beside the exit
	 * unless the floor is a Horde floor or the dungeon's last. Issues #1820 and #41.
	 */
	void PlaceTheDivineGate();

	/** Sanctioned Passage: the gate and its channel forgotten, and every creature it called given its own sight back. */
	void ForgetTheDivineGate();

	/** Sanctioned Passage: "Channel" chosen at the gate, which begins the channel once. */
	bool ChooseAtDivineGate(class ACataclysmFloorObject* Gate, FName ChoiceKey);

	/** Sanctioned Passage, on the beat: the channel counted within reach, and every creature called while it lasts. */
	void StepSanctionedPassage(class ACataclysmPlayerCharacter* Player);

	/** Sanctioned Passage: every creature the channel called given its own sight back. */
	void SendBackTheCalled();

	/** Pact of Temptation, on the beat: Greed's curse on every creature, and the buff and curses on the player. */
	void StepPactOfTemptation(class ACataclysmPlayerCharacter* Player,
							  class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * The choice screen's rule half: a choice sent to the rule that placed the object, answering whether anything
	 * happened. `ChooseAtFloorObject` wraps it, so a rule that prices every choice -- Blood Price -- asks once.
	 */
	bool ChooseAtFloorObjectForItsRule(class ACataclysmFloorObject* Object, FName ChoiceKey);

	/** Blood Price: the price of a choice that acted, from the health the player had before it, and a bleed stack. */
	void PayTheBloodPrice(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem,
						  float HealthBefore);

	/** Blood Price, on the beat: the buttons priced, the bleed once a second, and the bleed keyword while it is held. */
	void StepBloodPrice(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** A floor object at this point, carrying the rule's key, the name and the prompt given. Issues #1820 and #41. */
	class ACataclysmFloorObject* PlaceFloorObjectAt(FName RuleKey, const FVector& Where, const FString& DisplayName,
													const FString& Prompt);

	/** Infernal Beacons, on the beat: every creature's damage at the dungeon's stacks, and the player's magic find. */
	void StepInfernalBeacons(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** Carrion Feast: the carcass at this index burned -- marked, and removed on the next beat -- by fire or an altar. */
	void BurnTheCarcass(int32 Index);

	/** Carrion Feast: whether a consecrated altar's area covers this point, measured flat. */
	bool AltarConsecrates(const FVector& Where) const;

	/** Carrion Feast: every carcass lying inside the consecrated area burned; how many. */
	int32 BurnTheConsecratedCarcasses();

	/** Grim Totems: every totem and its zone destroyed and forgotten. */
	void ForgetTheTotems();

	/** Grim Totems: a choice at one of its totems. */
	bool ChooseAtGrimTotem(class ACataclysmFloorObject* Totem, FName ChoiceKey);

	/** Grim Totems, on the beat: the totems' zones drawn, and an embrace's strength written and counted down. */
	void StepGrimTotems(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** Every voidling a rule raised, the lights placed for them and those that cling forgotten: the floor has ended. */
	void ForgetTheVoidParasite();

	/**
	 * Carrion Feast: a carcass laid where a creature fell, or where a saved one lay, standing on the floor under it. The one
	 * function a death and a load lay one by. Null when it could not be spawned. Issue #753, Group 3d-3b.
	 */
	ACataclysmEnemyCharacter* LayACarcassAt(const FVector& At);

	/**
	 * The voidlings, on the beat, on any floor: their light zones kept drawn; of all in the world that may cling to the
	 * player (`ACataclysmVoidlingCharacter::MayClingTo`), the nearest cling until five do, and none in a light, where all
	 * are taken off; and the player's stats written again when how many cling changed. Void Parasite's rule since
	 * 2026-09-25, and every voidling's since step 5b of the Void plan.
	 */
	void StepVoidParasite(class ACataclysmPlayerCharacter* Player,
						  class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** One vein on `Cell`: a floor source raised by the rule. Null when it could not be spawned. */
	ACataclysmEnemyCharacter* SpawnAVeinOn(FIntPoint Cell);

	/**
	 * Infested Veins, on the beat: each living vein's zone kept drawn, a destroyed vein counted and grown
	 * back, the guardians once, and the burn once a second for a player in a living vein's zone.
	 */
	void StepInfestedVeins(class ACataclysmPlayerCharacter* Player,
						   class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** Carrion Feast: every carcass destroyed and forgotten, and the feeders and the carcasses eaten forgotten. */
	void ForgetTheCarrion();

	/** Carrion Feast, on the beat: burned carcasses removed, carcasses eaten at their seconds, and feeders brought. */
	void StepCarrionFeast();

	/** Carrion Feast: a floor creature's death leaves a carcass where it died. */
	void NoteDeathForCarrionFeast(const struct FCataclysmDeathNotice& Notice);

	/** Carrion Feast: a fire hit on a carcass burns it, and it is removed on the next beat. */
	void NoteHitForCarrionFeast(const struct FCataclysmHitNotice& Notice);

	/** Carrion Feast: every feeder standing given the damage and health of the carcasses eaten. */
	void StrengthenTheFeeders();

	/**
	 * On every beat whatever the rules: the seconds on this floor, and the one log line the first time it
	 * is found cleared. Issues #1820 and #41.
	 */
	void NoteTheFloorsClearTime();

	/**
	 * THE FLOOR OR WAVE IS CLEARED, ONCE: its clear time, the player's count of floors cleared this run, the "Floor N
	 * cleared" line and the COMBAT SUMMARY. Called by `NoteTheFloorsClearTime` the first time none of a floor's own
	 * creatures is alive, with `LeftStanding` 0, AND BY `BringTheNextWaveIn` as a Horde wave hands over at its
	 * threshold, with the wave's creatures still alive. Until 2026-12-20 only the first call existed, and a Horde wave,
	 * which hands over at a tenth still alive (`ShouldTheNextWaveArrive`), was never cleared: no summary, and no floor
	 * counted for "for every dungeon floor cleared this run" except the dungeon's last wave. The coordinating session
	 * ruled that a wave thinned to its threshold counts as a floor cleared. A floor already cleared is not cleared again.
	 */
	void NoteTheFloorOrWaveCleared(int32 LeftStanding);

	/**
	 * THE FLOOR OR WAVE IS ENDING, CLEARED OR NOT: writes its COMBAT SUMMARY if nothing has, ending "(left with N
	 * creatures alive)", and counts NO floor cleared. Called first thing in `GoToFloor` (the stairs, a wave walking in,
	 * the dark floor left), in `LeaveEmpireDungeon` (the dungeon finished, or left for a death) and in
	 * `ReturnToTheCapital`. The coordinating session's ruling of 2026-12-20: the owner takes the stairs with creatures
	 * still alive, so a summary written only at a clear measured almost nothing of real play (dungeon 165, a Siege
	 * Quest: floors 1 to 7 logged no summary). The summary is written once a floor, at the first of its clear, its wave's
	 * hand-over or its end; the clear's own bookkeeping stays with a real clear or a hand-over.
	 */
	void NoteTheFloorLeft();

	/** Writes the floor's COMBAT SUMMARY with `Ending` after it, once a floor; see `bCombatSummaryWritten`. */
	void WriteTheCombatSummary(const FString& Ending);

	/** Whether this floor's or wave's COMBAT SUMMARY is written. False again when a floor or wave begins. */
	bool bCombatSummaryWritten = false;

	/**
	 * Trial of Endurance, on the beat: its clock until the floor is cleared or it runs out, and once run
	 * out, double damage and twice its own all-resistance on every creature on the player's other side but
	 * a floor source.
	 */
	void StepTrialOfEndurance(class ACataclysmPlayerCharacter* Player);

	/**
	 * Every creature a rule wrote a resistance on given its own back, and the record emptied, once a floor or
	 * wave. A Horde wave's survivors keep standing, so a bonus would otherwise be counted in their own figure
	 * and added again.
	 */
	void ForgetRuleResistances();

	/** Obsidian Sarcophagi: this arena's coffins, placed where a new arena is populated. */
	void PlaceTheSarcophagi();

	/**
	 * Obsidian Sarcophagi's guards, issue #2996: `ObsidianSarcophagiGuardsPerCoffin` of the floor's own kinds around
	 * each coffin, at Common, on floor cells within `ObsidianSarcophagiRadiusCm`, each one of the floor's creatures.
	 * The kinds and the cells are taken in order, never at random, so a load builds the same floor. Run where the
	 * floor's population is spawned, after it, and not on a Horde arena. Returns how many it placed.
	 */
	int32 RaiseTheSarcophagusGuards(const struct FCataclysmFloorPopulation& Population);

	/** Every coffin and its zone destroyed and forgotten. */
	void ForgetTheSarcophagi();

	/**
	 * Obsidian Sarcophagi, on the beat: a zone kept drawn around each coffin, and every creature's damage and
	 * resistance written for whether it stands near one.
	 */
	void StepObsidianSarcophagi(class ACataclysmPlayerCharacter* Player);

	/**
	 * Obsidian Sarcophagi: a paid death of the floor's creatures counted beside every coffin within reach of
	 * it, and a coffin's Vampire Lord let out at the threshold.
	 */
	void NoteDeathForObsidianSarcophagi(const struct FCataclysmDeathNotice& Notice);

	/** Mind-Shattering Illusions, on a blow: a phantasm's hit on the player slows them for a moment. */
	void NoteHitForMindShatteringIllusions(const struct FCataclysmHitNotice& Notice);

	/** Mind-Shattering Illusions, on the beat: phantasms on their clock, and the slow counted down and written. */
	void StepMindShatteringIllusions(class ACataclysmPlayerCharacter* Player,
									 class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** The phantasms destroyed and forgotten, with the clock and the slow. */
	void ForgetThePhantasms();

	/**
	 * Blood Debt, on a death: a paying creature's death on a floor carrying the row pays one kill; the player's death
	 * ends the debt and what was paid.
	 */
	void NoteDeathForBloodDebt(const struct FCataclysmDeathNotice& Notice);

	/** Blood Debt, on the beat: the blessing and the curse written on the player when either changed. */
	void StepBloodDebt(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/** Blood Debt: the blessings and whether the curse holds, as they are now. */
	int32 BloodDebtBlessingsNow() const;
	bool BloodDebtCursedNow() const;

	/**
	 * The Infested Hoard, on a death: a paying floor creature's may leave one infested drop; the player's ends the
	 * stacks. Issues #1820 and #41.
	 */
	void NoteDeathForInfestedHoard(const struct FCataclysmDeathNotice& Notice);

	/** The Infested Hoard, on a take: an infested drop taken by the player by hand adds one stack. */
	void NoteLootTakenForInfestedHoard(const struct FCataclysmLootTakenNotice& Notice);

	/** The Infested Hoard, on the beat: the drain, once a second while a stack is held. */
	void StepInfestedHoard(class ACataclysmPlayerCharacter* Player, class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Golden Spires, on the beat: a zone kept drawn around each living spire, and every creature's
	 * spire damage multiplier written for whether it stands near one.
	 */
	void StepGoldenSpires(class ACataclysmPlayerCharacter* Player);

	/** Eternal Chorus, on the beat: earshots kept drawn for living sources, and the player's effects. */
	void StepEternalChorus(class ACataclysmPlayerCharacter* Player,
						   class UCataclysmAbilitySystemComponent* AbilitySystem);

	void StepDivineWrath(class ACataclysmPlayerCharacter* Player,
						 class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Soul Harvest, on every death: a soul released where the creature died, floating to the nearest demon within
	 * reach. Nothing when no demon is within reach. Issue #1671.
	 */
	void NoteDeathForSoulHarvest(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Soul Harvest's figures on one creature: health and resistance written onto its bases, and the damage as the
	 * creature's Soul Harvest part (issue #2723), which no multiplier written later can drop. `bFreshBlock` is true
	 * right after a rung change has written the creature's whole stat block over, so nothing
	 * a soul added to a base is still on it.
	 */
	void ApplySoulHarvestFigures(ACataclysmEnemyCharacter* Creature, bool bFreshBlock);

	/** Trick or Treat, on the beat: the haste on while its clock runs and off after. */
	void StepTrickOrTreat(
		class ACataclysmPlayerCharacter* Player,
		class UCataclysmAbilitySystemComponent* AbilitySystem);

public:

private:

	/**
	 * Give a wraith the four figures that make it one, and put them back when they go.
	 *
	 * CALLED WHERE THE CREATURE'S STAT BLOCK HAS JUST BEEN WRITTEN: the spawn below, and
	 * immediately after a rung change, where `ApplyStartingAttributes` has just put the new
	 * rung's own figures on and taken its damage reduction off. Since issue #2723 the damage
	 * increase is the creature's own Vengeful Wraiths part rather than a multiplication of what
	 * it reads, so a second call gives 20% and not 44%, and no multiplier written later drops it.
	 */
	void ApplyVengefulWraithFigures(ACataclysmEnemyCharacter* Wraith);

	/**
	 * Judgment Zones, on every beat: lay radiant ground, and punish standing in it.
	 *
	 * THIS RULE DEALS THE DAMAGE AND COUNTS THE TRIGGERS ITSELF, and the zones it lays
	 * carry none. A zone's damage is fixed when it is spawned and it ticks on its own
	 * second, so a rule that owned the count while the zone owned the damage would have
	 * two clocks for one figure. Ruled under the project owner's delegation; issue #1701
	 * is what made a zone that does not damage possible.
	 */
	void StepJudgmentZones(ACataclysmPlayerCharacter* Player,
						   class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * March of Progress, on every beat: make every creature on the floor hit harder for
	 * how deep the floor is, and put the armour the player has earned on them.
	 *
	 * THE DAMAGE IS SET AND NOT ADDED, SO THE BEAT IS IDEMPOTENT. Every creature is given
	 * the same multiplier, worked out from the floor number alone, so running this beat
	 * twice leaves the floor exactly as running it once does.
	 * `ACataclysmEnemyCharacter::SetFloorDepthDamageMultiplier` returns at once when the
	 * value has not changed, so after the first beat of a floor this writes nothing.
	 *
	 * A SWEEP RATHER THAN A CALL AT POPULATION, because creatures arrive on a floor after
	 * it is populated: Grave Tide's waves, Royal Guard's guards, Vengeful Wraiths' risen
	 * and a Horde dungeon's next wave. A creature placed on this beat is given its
	 * multiplier on the next one, which is the order every rule on the beat follows.
	 */
	void StepMarchOfProgress(ACataclysmPlayerCharacter* Player,
							 class UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Commander's Aura, on every beat: every creature at Elite or above grants the
	 * Commander buff to its nearby allies. Issues #1820 and #41.
	 *
	 * THE BUFF IS RE-APPLIED EVERY BEAT RATHER THAN TRACKED, which is
	 * `Celestial_Hallowed_Groundfall`'s shape and its stated reason: the effect is a
	 * single stack, so a second application refreshes the one already there rather than
	 * adding another. A creature that stays beside its commander keeps it; one that walks
	 * away loses it when the second runs out.
	 *
	 * NOTHING IS REMEMBERED BETWEEN BEATS EXCEPT THE COUNT THE PANEL SHOWS. There is no
	 * list of who is buffed, because the buff expires on its own and re-applying is
	 * cheaper than tracking. The Succubus tracks its own holders because it must take the
	 * buff off the moment an ally leaves its aura; this rule does not, and the entry in
	 * `docs/DECISIONS.md` records that as a judgement.
	 *
	 * A COMMANDER DOES NOT BUFF ITSELF. `UCataclysmTargeting::FindAlliesInSphere` excludes
	 * the instigator, so passing the commanding creature as the instigator is the whole of
	 * it. Ruled under the project owner's delegation.
	 */
	void StepCommandersAura(ACataclysmPlayerCharacter* Player);

	/**
	 * Anti-Magic Zones, on every beat: lay ground that refuses spells, and lock the
	 * player's spells while they stand in it. Issues #1820 and #41.
	 *
	 * THE LOCK FIRST, FROM WHAT IS STANDING, AND THEN THE LAYING. The beat a player walks
	 * out of a zone is a beat on which nothing is laid, so a lock decided inside the
	 * laying branch would follow them around the floor. `StepSingularityWells` has the
	 * same order for the same reason.
	 *
	 * THE ZONE ITSELF DOES NOTHING. It is spawned with no damage and no effect, so its own
	 * sweep is skipped; it is the ground the player sees and the circle this rule asks
	 * `Covers` of. The lock is this rule's, written through the shared applier, so a zone
	 * expiring and a player stepping out end it the same way.
	 */
	void StepAntiMagicZones(ACataclysmPlayerCharacter* Player,
							class UCataclysmAbilitySystemComponent* AbilitySystem);


	/**
	 * March of Progress' armour, on the death of the floor's Commander.
	 *
	 * THE PLAYER MUST HAVE STRUCK THE LAST BLOW TO BE PAID. The row says "killing the
	 * Commander", so a Commander that burns to death on another rule's ground, or is
	 * killed by another creature, pays nothing. The four other listeners whose rows say
	 * "when you kill" ask the same question the same way.
	 *
	 * BUT THE FLOOR LOSES ITS COMMANDER EITHER WAY, and that is recorded before the
	 * question of who struck the blow. The row names "the Commander in each level" --
	 * one creature a floor -- so a floor whose Commander died to something else does not
	 * get another, and the player who let that happen earns nothing there.
	 *
	 * IT PAYS ONCE. `bMarchOfProgressCommanderSlain` is what stops a second notice for
	 * the same body paying twice, which matters because a floor has one Commander and
	 * the count it feeds lasts the whole run.
	 */
	void NoteDeathForMarchOfProgress(const struct FCataclysmDeathNotice& Notice);

public:
	/**
	 * What this floor adds to a boss's drop roll, or nothing when it has not been earned.
	 *
	 * READ BY `ACataclysmEnemyCharacter::HandleDeath` THROUGH THE STATIC BELOW.
	 */
	float JudgmentZonesMagicFindBonus() const;

	/**
	 * The same, found in a world rather than asked of a game mode in hand.
	 *
	 * **NOTHING IN AN AUTOMATION RUN CAN MAKE THIS ANSWER**, and that is a property of the
	 * engine rather than of this rule. `UWorld::GetAuthGameMode` finds the authority game
	 * mode, `UWorld::AuthorityGameMode` is private and only a game instance sets it, and a
	 * world built by `UWorld::CreateWorld` has none -- so a game mode spawned into a test
	 * world is never found. `UCataclysmEnemyScore::FloorIn` carries the same gap for the
	 * floor number and the same note.
	 *
	 * SO THE ARITHMETIC LIVES WHERE A TEST CAN REACH IT:
	 * `UCataclysmDungeonModifierEffects::JudgmentZonesMagicFindFor` takes the bonus as an
	 * argument. This function is the hop that is not covered, and the decisions entry says
	 * so beside the floor number's identical gap.
	 */
	static float JudgmentZonesMagicFindIn(const UObject* WorldContext);

private:

	/**
	 * Brand of the Aggressor's stack, on a blow the PLAYER landed on a creature.
	 * Issues #1820 and #41.
	 *
	 * THE OPPOSITE WAY ROUND FROM `NoteHitForWastingSickness`, AND THAT IS THE
	 * WHOLE DIFFERENCE BETWEEN THEM. That rule's row is about blows landing on
	 * the player, so it tests `Notice.Target`; this rule's row says "Hitting an
	 * enemy applies a stack ... to you", so it tests `Notice.Attacker` and
	 * requires the target to be a creature.
	 *
	 * A LANDED BLOW AND NOT AN ATTEMPT, for the reason that rule gives:
	 * `FCataclysmHitNotice::Landed` is what reached the target after every
	 * mitigation step and is zero for a blow that was evaded or wholly stopped.
	 *
	 * AND A HIT, NOT A DAMAGE OVER TIME TICK. Ruled by the coordinating session
	 * on 2026-12-02, issue #3017: a burn ticking on a creature adds no stack.
	 *
	 * THE NOVA IS NOT A BLOW THE PLAYER AIMED, though the player is its
	 * instigator: it cannot critically strike, cannot be retaliated against,
	 * leeches nothing and carries no weapon sub-type, the four flags
	 * `UCataclysmSkillEffects::ExplodeForOverkill` sets. Issue #3017.
	 *
	 * THE NOVA REACHES THE PLAYER AND THEIR ALLIES AND NOT THE CREATURES. The row
	 * says "to you and nearby allies". `UCataclysmTargeting::FindAlliesInSphere`
	 * answers the allies and **excludes the actor it is asked on behalf of** --
	 * its shared gather step drops `Actor == Instigator` -- so the player is
	 * damaged by a separate call. Leaving that out would build a rule that erupts
	 * and never touches the player, which is the row's main promise.
	 *
	 * THE PLAYER IS THE INSTIGATOR OF THEIR OWN NOVA, because the row says "you
	 * erupt". Unlike the two rules above it, whose source had died, there is a
	 * living actor with an ability system to name.
	 *
	 * NOTHING TELLS THE PLAYER THE COUNT, WHICH IS WHAT WASTING SICKNESS DOES AND
	 * IS WORTH SAYING OUT LOUD. Measured 2026-09-14: outside the dungeon rule
	 * files, nothing in `game/Source` reads a floor rule's stack count. The floor
	 * panel names the row and prints its description word for word, so a player
	 * can read that twenty blows erupt; it does not say how many they have.
	 *
	 * THE TWO ROWS ARE NOT ALIKE IN HOW MUCH THAT COSTS. Wasting Sickness's
	 * stacks lower maximum health and mana, so its count is visible in the bar
	 * even though the number is not. This one changes nothing at all until the
	 * twentieth blow. Recorded on #1820 rather than fixed here.
	 */
	void NoteHitForBrandOfTheAggressor(const struct FCataclysmHitNotice& Notice);

	/** Contagious Touch: a hit the player landed on a creature costs them its share for every stack. Issue #41. */
	void NoteHitForContagiousTouch(const struct FCataclysmHitNotice& Notice);

	/**
	 * Put the floor panel's lines back on the screen, carrying whatever the
	 * stateful rules are counting now. Issues #1820 and #41.
	 *
	 * CALLED WHEN A COUNT MOVES AND NOT ONLY WHEN A FLOOR BEGINS, which is the
	 * whole reason it exists as a function. Until 2026-09-14 the panel was drawn
	 * once, at the end of `ApplyFloorRulesToPlayer`, so a count put on it would
	 * always have read as the value the player had before they did anything --
	 * which is nothing.
	 *
	 * FROM WHERE THE COUNT CHANGES RATHER THAN FROM THE BEAT. The two counts move
	 * on a blow, four times a second is not when they move, and a panel redrawn
	 * on a clock would be doing work on every floor whether or not anything
	 * counts. `NoteHitForWastingSickness` and `NoteHitForBrandOfTheAggressor`
	 * each call this immediately after raising their own.
	 *
	 * IT ASKS THE ROWS WHETHER THEY ARE ON THE FLOOR, so a floor carrying neither
	 * hands the panel an empty map and every line reads exactly as it did before
	 * any of this existed.
	 *
	 * NOTHING TESTS THAT THIS IS CALLED, AND ISSUE #1841 CARRIES WHY. The tests
	 * read `LiveCountsForTheFloor` below, which is the figure the panel is handed
	 * and not the handing, so deleting a call to this from a listener leaves
	 * every one of them passing. Closing it needs a test world with a game
	 * instance, which is that issue's subject and not a rule's to widen into.
	 */
	void RefreshFloorModifierPanel();

public:
	/**
	 * What each stateful rule on this floor is counting right now, by row key.
	 * Issues #1820 and #41.
	 *
	 * PUBLIC, AND SEPARATE FROM THE DRAW, BECAUSE THAT IS THE ONLY WAY A TEST CAN
	 * SEE IT. `UCataclysmFloorModifierPanelLayout`'s own header records the rule
	 * this follows: the automation tests run with `-nullrhi`, a widget built in a
	 * headless test has no children to read, so what the panel says is decided
	 * where a test can read it. The panel itself needs a widget class loaded from
	 * an asset that a test world does not have, so `RefreshFloorModifierPanel`
	 * returns early there and proves nothing. This function is the part worth
	 * asserting on.
	 *
	 * ONLY THE ROWS THE FLOOR CARRIES. A count for a row not in force would be a
	 * number with nothing behind it, and there is no line to put it on.
	 *
	 * WITH ONE EXCEPTION, ruled 2026-10-09: on the dark floor a fall leads to, Those in the Dark's line is counted
	 * whatever rows that floor drew, and `RowsTheFloorPanelLists` gives the panel the row to put it on.
	 */
	TMap<FName, FString> LiveCountsForTheFloor() const;

	/**
	 * The row keys the floor panel draws a line for: the floor's own rows in their order, and on the dark floor a
	 * fall leads to, Those in the Dark after them when that floor did not draw it. Issues #1820 and #41, ruled
	 * 2026-10-09: a player on the dark floor always sees why the stairs are shut and how many creatures still
	 * stand. The floor's own rows and nothing else at every other time, except two lines that are no rows, listed
	 * last: the corrupted double's while it hunts (issue #2688), and the Cataclysm Boss's on the last floor of the
	 * Cataclysm boss dungeon (`UCataclysmFloorModifierPanelLayout::CataclysmBossKey`, issue #1324 slice 6d).
	 */
	TArray<FName> RowsTheFloorPanelLists() const;

private:

	/**
	 * Mortal Decay's slowing, on a creature the player reaped. Issues #1786
	 * and #41.
	 *
	 * THE PLAYER MUST HAVE DONE THE KILLING, WHICH IS THE ROW'S OWN WORDS AND
	 * THE ONE PLACE THIS DIFFERS FROM WITHERED GROUND'S LISTENER. That row says
	 * "Enemies leave patches of Barren Earth on death" and takes every death;
	 * this one says "the player must give death his due souls by reaping
	 * enemies", so a creature killed by a patch of burning ground, by another
	 * creature, or by anything else buys the player nothing.
	 *
	 * A MINION'S KILL COUNTS: the killer on the notice is the minion, trap or
	 * gadget that struck (`UCataclysmCombatEvents::AttackerOf`), and
	 * `UCataclysmTeams::IsOwnedBy` follows its commander to the player, so a
	 * Ritualist reaping through its imps is reaping. Ruled 2026-12-03, "All ten
	 * count". THIS SAID THE KILLER WAS THE SUMMONER until then, which had not
	 * been true since issue #1515 made a minion's blow its own.
	 *
	 * NO COUNT OF KILLS IS KEPT, AND NOTHING NEEDS ONE. The row asks for the
	 * affliction to be slowed temporarily rather than for souls to be tallied,
	 * so a world-time stamp pushed forward by each kill is the whole state.
	 * `NihilsEmbraceRewardUntilSeconds` is the same shape for the same reason.
	 *
	 * A SECOND KILL REPLACES THE WINDOW RATHER THAN EXTENDING IT, so a player
	 * killing steadily stays slowed and one kill never buys more than its own
	 * few seconds.
	 */
	void NoteDeathForMortalDecay(const struct FCataclysmDeathNotice& Notice);

	/**
	 * How far the player had walked when The Nihil's Embrace was last cleansed.
	 * Issue #41, slice 2.
	 *
	 * THE LOSS IS THE DIFFERENCE between this and the total the character keeps,
	 * which is why a cleanse needs no second counter: it moves this up to where
	 * the character is now and the difference becomes nothing.
	 *
	 * IT SURVIVES A FLOOR, because the row says the reduction is permanent. It is
	 * put back to nothing when the player leaves the dungeon and the floor carries
	 * no modifiers at all.
	 */
	float MetresWalkedAtLastCleanse = 0.0f;

	/**
	 * World time until which The Nihil's Embrace's reward lasts, or negative for
	 * no reward running. Issue #41, slice 2.
	 */
	float NihilsEmbraceRewardUntilSeconds = -1.0f;

	/**
	 * World time until which Mortal Decay is slowed by a kill, or negative for
	 * a decay running at its full rate. Issues #1786 and #41.
	 *
	 * THE SAME SHAPE AS THE FIELD ABOVE, AND FOR THE SAME REASON: the rule needs
	 * to know whether a window is open, not how many kills opened it, so there
	 * is nothing to count and nothing to decrement.
	 *
	 * IT IS NOT PUT BACK WHEN THE FLOOR CHANGES, UNLIKE EVERY BEAT-DRIVEN FIELD
	 * BELOW. Those hold something applied to the character, which changing floor
	 * takes off; this holds nothing but a time. A player who kills and takes the
	 * stairs at once carries the rest of that window onto the next floor, which
	 * is a few seconds and is what "temporarily" already means.
	 *
	 * LEAVING THE DUNGEON DOES PUT IT BACK, beside The Nihil's Embrace's, so the
	 * field's lifetime is the dungeon's rather than the session's.
	 */
	float MortalDecaySlowedUntilSeconds = -1.0f;

	/**
	 * Wasting Sickness: the stacks the player carries, and what the last apply
	 * put on them. Issues #1786 and #41.
	 *
	 * THE COUNT SURVIVES A FLOOR AND THE APPLIED FIGURE DOES NOT, which is the
	 * whole difference between this rule and Death's Embrace. The row says the
	 * debuff is "permanent for the duration of the dungeon", so the stairs take
	 * nothing away; but changing floor replaces the player's dungeon modifiers
	 * wholesale, so what was applied is gone from the character and the applied
	 * figure has to go back to nothing or the beat will believe the reduction is
	 * still there and never put it back.
	 *
	 * BOTH GO BACK TO NOTHING WHEN THE PLAYER LEAVES THE DUNGEON, because
	 * "for the duration of the dungeon" ends there.
	 *
	 * A COUNT AND NOT A TIME, unlike Mortal Decay's stamp above, because this row
	 * asks for stacks: each one is worth the same share.
	 *
	 * THIS SAID "the player is told how many they have" AND NOTHING TELLS THEM.
	 * Measured 2026-09-14 while building `Demonic_Brand_of_the_Aggressor`, which
	 * keeps a count of its own: outside `Dungeon/`, nothing in `game/Source`
	 * reads either count. What the player sees is the CONSEQUENCE -- these stacks
	 * lower maximum health and mana, so the bar shrinks -- and the floor panel's
	 * line for the row, which carries the row's description word for word. The
	 * number itself is shown nowhere. Corrected by the change that noticed it.
	 */
	int32 WastingSicknessStacks = 0;
	int32 WastingSicknessStacksApplied = 0;

	/**
	 * How many of the player's landed blows have branded them on this floor.
	 * Issues #1820 and #41.
	 *
	 * NO PAIRED "APPLIED" FIELD, UNLIKE THE COUNT ABOVE. Wasting Sickness's
	 * stacks are a standing reduction that the beat has to keep on the character,
	 * so it must remember what it last wrote. A brand does nothing at all until
	 * the twentieth, and then it deals one blow and is gone, so there is no
	 * standing state to reconcile.
	 *
	 * IT GOES WITH THE FLOOR, AND THAT IS A JUDGEMENT RATHER THAN THE ROW'S
	 * WORDS. The row says nothing about floors. Every other count on this beat
	 * that the data does not rule on is cleared by `ApplyFloorRulesToPlayer`, and
	 * carrying a part-built nova across a loading screen would fire it on a floor
	 * the player had not yet hit anything on.
	 */
	int32 BrandStacks = 0;

	/**
	 * One Grasping Tentacle on this floor, and when it may grab again.
	 * Issues #1786 and #41.
	 *
	 * PLAIN DATA AND NOT A `UPROPERTY`, for the reason `WaveStillToArrive` gives:
	 * Unreal's header tool refuses a `UPROPERTY` of an unreflected struct, and a
	 * weak pointer plus a float needs no reflection.
	 *
	 * THE COOLDOWN IS PER TENTACLE AND NOT PER FLOOR, which is what makes walking
	 * away from one worth doing. A floor-wide cooldown would mean a player held
	 * by one tentacle is safe from all of them, and standing among several would
	 * be no worse than standing by one.
	 */
	struct FCataclysmGraspingTentacle
	{
		TWeakObjectPtr<class ACataclysmGroundZone> Zone;

		/** What is seen of it: told when it is this one that takes hold. */
		TWeakObjectPtr<class UCataclysmGraspingArms> Arms;

		/** World time before which this one will not grab. Negative is ready. */
		float MayGrabAgainAtSeconds = -1.0f;
	};

	/**
	 * The tentacles on this floor, when the grab now holding ends, and what the
	 * last beat put on the player. Issues #1786 and #41.
	 *
	 * THEY LAST THE FLOOR, so this list only ever shrinks by something destroying
	 * a tentacle -- which a floor change does, whatever arena comes next (see
	 * `ApplyFloorRulesToPlayer`). A weak pointer going invalid IS that, so nothing
	 * has to be told.
	 *
	 * ALL FOUR GO BACK TO NOTHING ON A NEW FLOOR. The list because those actors
	 * are already gone; the clock so the first tentacle of a floor does not
	 * arrive on its first beat carrying the last floor's wait; the grab because a
	 * player who takes the stairs is not still held by a tentacle they left
	 * behind; and the applied figure because changing floor has already taken the
	 * reduction off the character.
	 *
	 * THE GRAB IS FORGOTTEN ON A NEW FLOOR AND WASTING SICKNESS'S STACKS ARE NOT,
	 * and the difference is the rows: that one says its debuff is "permanent for
	 * the duration of the dungeon", and this one describes being held by a
	 * particular tentacle in a particular place.
	 */
	/**
	 * Edict of Silence: how long since the last silence began, when the one
	 * running ends, and what the last beat put on the player. Issues #1786
	 * and #41.
	 *
	 * THE CADENCE SURVIVES THE STAIRS, AND IT IS THE ONLY CLOCK IN THIS FILE
	 * THAT DOES. Every other rule forgets its clock when the floor changes,
	 * because every other rule describes something happening on a floor. This
	 * row says the silence sweeps THE DUNGEON, and a player who took the stairs
	 * every eighty seconds would otherwise never be silenced at all -- the one
	 * place the two readings of that sentence differ in play. Ruled on
	 * 2026-09-14 and recorded in `docs/DECISIONS.md`.
	 *
	 * SO DOES THE SILENCE ITSELF, for the same reason: walking downstairs in the
	 * middle of one does not end it.
	 *
	 * THE APPLIED FIGURE DOES NOT SURVIVE, like every other rule's. Changing
	 * floor replaces the player's dungeon modifiers wholesale, which takes the
	 * lock off the character; forgetting the figure is what makes the next beat
	 * put it back while the silence is still running.
	 *
	 * ALL THREE GO BACK TO NOTHING WHEN THE PLAYER LEAVES THE DUNGEON, which is
	 * where "sweeps the dungeon" ends.
	 */
	float EdictOfSilenceSecondsSinceLast = 0.0f;
	float EdictOfSilencedUntilSeconds = -1.0f;
	float EdictOfSilenceLockApplied = 0.0f;

	/**
	 * Edict of Stillness: the slow last put on the player, in percent, or nothing. 2026-10-22, G7b. Forgotten when the
	 * floor changes, as every beat rule's applied figure is, so the next beat puts it back if a movement skill is still
	 * fewer than 3 seconds old.
	 */
	float EdictOfStillnessSlowApplied = 0.0f;

	/**
	 * The Edict strength the Edicts of Temperance and Patience were last put on the player at. 2026-10-22, G7b. Set when
	 * a floor's rules are applied and whenever the shared applier runs; `StepEdictStrength` compares it with
	 * `EdictStrengthHere`.
	 */
	float EdictStrengthApplied = 1.0f;

	/**
	 * Edict of Vigil: the smite's mark while it counts down, the warning so far, the share of maximum health it was
	 * called at, and the world's time when it was last armed -- a floor's arrival or the last landing -- or below
	 * nought for never. 2026-10-23, G7c. All of it goes at the stairs; the mark with the floor's other zones.
	 */
	TWeakObjectPtr<class ACataclysmGroundZone> EdictOfVigilMark;
	float EdictOfVigilWarningSoFar = 0.0f;
	float EdictOfVigilSmitePercent = 0.0f;
	float EdictOfVigilArmedAtSeconds = -1.0f;

	/**
	 * Dirge Resonance: the beat's clock since the last crescendo, when the last one's haste
	 * ends on the world's clock, and the whole second the panel last showed. All of it is
	 * the floor's and goes at the stairs.
	 */
	float DirgeResonanceSecondsSinceLast = 0.0f;
	float DirgeResonanceHastedUntilSeconds = -1.0f;
	int32 DirgeResonanceShownSeconds = -1;

	/**
	 * The circle on the ground, and how long it has been there.
	 *
	 * A WEAK POINTER, because a floor change destroys the circle, whatever arena
	 * comes next (see `ApplyFloorRulesToPlayer`), and a raw pointer would outlive
	 * it. The pointer going invalid IS the circle being gone, which is the same
	 * reading `GraspingTentacles` makes of its own list.
	 *
	 * THE WARNING IS COUNTED IN BEATS RATHER THAN STAMPED IN WORLD TIME, which
	 * is the choice Death's Embrace records: a subtraction from world time would
	 * count a paused game against the player, and three seconds of warning is
	 * exactly the kind of figure where that would be felt.
	 *
	 * BOTH GO BACK TO NOTHING ON A NEW FLOOR. A circle drawn on the last floor
	 * is not a warning about this one, and the floor change has already destroyed
	 * it, so keeping the count would land a shell nobody was warned about.
	 */
	/**
	 * The craters burning now, and how long since the last bombardment.
	 *
	 * WEAK POINTERS, because a floor change destroys every crater still burning,
	 * whatever arena comes next (see `ApplyFloorRulesToPlayer`); a pointer going
	 * invalid IS its crater being gone, which is the reading every other rule here
	 * makes of its own list.
	 *
	 * THE LIST IS KEPT EVEN THOUGH THE ZONES BURN WITHOUT IT, because the beat
	 * has to ask WHERE the craters are in order to empower what is standing in
	 * them. Infernal Rain keeps its patches for the cap; this keeps its craters
	 * for their positions.
	 */
	// NAMED FOR WHAT IT HOLDS AND NOT FOR THE CONSTANT BESIDE IT.
	// `UCataclysmDungeonModifierEffects::HallowedGroundfallCraters` is how many
	// a bombardment leaves; this is which ones are burning. Two names one
	// letter apart in the same function would be a trap for the next reader.
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> HallowedGroundfallCratersBurning;
	float HallowedGroundfallSecondsSinceLast = 0.0f;

public:
	/**
	 * WHERE THE NEXT CRATERS FALL, chosen `ACataclysmProjectile::SecondsToFall` before they are due round where the
	 * player stood then, and the comets seen falling onto them (falling projectiles part 3b). Empty between falls. Read
	 * by tests.
	 */
	TArray<FVector> HallowedGroundfallChosen;
	TArray<TWeakObjectPtr<class ACataclysmProjectile>> HallowedGroundfallComets;

	/** The orbs seen falling onto a flyover's marks (falling projectiles part 3b). Read by tests. */
	TArray<TWeakObjectPtr<class ACataclysmProjectile>> WingsOfTheHostOrbs;

	/**
	 * Which of `Marks` marks get a falling orb: at most `WingsOfTheHostMostFallingOrbs`, spread evenly along the whole
	 * line, mark `floor((j + 0.5) * N / M)` for the j-th of M. Every mark when there are no more than that.
	 */
	static TArray<int32> WingsOfTheHostOrbMarks(int32 Marks);

private:
	/** Whether this flyover's orbs have been dropped. */
	bool bWingsOfTheHostOrbsDropped = false;

	TWeakObjectPtr<class ACataclysmGroundZone> ArtilleryStrikeCircle;
	/** The bolt seen falling onto that circle in the last of its warning (`ACataclysmProjectile::FallOnto`). */
	TWeakObjectPtr<class ACataclysmProjectile> ArtilleryStrikeShell;
	float ArtilleryStrikeWarningSoFar = 0.0f;
	float ArtilleryStrikeSecondsSinceLast = 0.0f;

	TArray<FCataclysmGraspingTentacle> GraspingTentacles;
	float GraspingTentaclesSecondsSinceLast = 0.0f;
	float GraspedUntilSeconds = -1.0f;
	float GraspMovementLessApplied = 0.0f;

	/**
	 * What the last beat put on the player, so a beat that changes nothing asks
	 * for no stat refresh. Issue #41, slice 2.
	 *
	 * A REFRESH REWRITES THE CHARACTER'S WHOLE STANDING STAT LINE, so doing it
	 * four times a second for a number that has not moved would be waste. Both go
	 * back to nothing when a floor's rules are applied, because that replaces the
	 * floor's modifiers wholesale and the next beat has to put these back.
	 */
	float ResistanceLessApplied = 0.0f;
	float ResistanceMoreApplied = 0.0f;

	/**
	 * How long the player has been on this floor, counted in beats, and the
	 * stacks of Embrace of Death that time has been turned into. Issue #41,
	 * slice 5.
	 *
	 * COUNTED IN BEATS RATHER THAN TAKEN OFF THE WORLD CLOCK, so it measures
	 * time the game actually ran on this floor. A subtraction from world time
	 * would count a paused game, and that difference is exactly the thing a
	 * player would call unfair.
	 *
	 * EACH BEAT ADDS THE TIME IT COVERED, `BeatSeconds`, since issue #1613. Until
	 * then every beat added a quarter of a second, and a long frame, which yields
	 * one beat however long it was, made the stacks arrive slower than every ten
	 * seconds. They now arrive every ten seconds down to one frame a second
	 * (`LongestBeatSeconds`).
	 *
	 * THE COUNT IS KEPT AS WELL AS THE CLOCK because it is what a beat compares
	 * against to decide whether anything moved, the same argument the two
	 * resistance fields above make. A stack arrives every ten seconds and the
	 * beat runs four times a second, so forty beats in forty-one do nothing.
	 *
	 * BOTH GO BACK TO NOTHING ON A NEW FLOOR, which the row states outright:
	 * "Stacks reset when entering a new floor." Forgetting only the clock would
	 * leave the player at whatever they had reached; forgetting only the count
	 * would re-apply it on the next beat.
	 */
	float DeathsEmbraceSecondsOnFloor = 0.0f;
	int32 DeathsEmbraceStacksApplied = 0;

	/**
	 * How long since Infernal Rain last dropped a patch, and what is still alight.
	 *
	 * ONE THING ADVANCES IT, AND THAT IS `StepInfernalRain`. A fault repaired
	 * earlier today had two functions each advancing and resetting one timer: a
	 * creature running both pulsed at twice the intended rate, and on the step it
	 * fell due whichever ran first reset it so the other never fired.
	 *
	 * THE FLOOR RESET WRITES IT TOO, AND SAYING "ONE WRITER" WOULD BE FALSE. An
	 * earlier version of this comment said exactly that. Forgetting the clock when
	 * the floor changes is a different act from counting towards the next patch,
	 * and the rule needs both; what must stay true is that only one thing adds to
	 * it.
	 *
	 * THE PATCHES ARE WEAK AND COUNTED BY ASKING, not tracked by being told. A
	 * patch destroys itself when its ten seconds end, and a floor change destroys
	 * every one still burning (see `ApplyFloorRulesToPlayer`), so "how many are
	 * alight" is "how many of these are still valid" and nothing has to notice an
	 * expiry. The patch actor keeps its own drawings the same way and for the same
	 * reason.
	 *
	 * BOTH GO BACK TO NOTHING ON A NEW FLOOR. The clock, so the first patch of a
	 * floor does not arrive on its first beat carrying the last floor's wait; the
	 * list, because those actors are gone and a stale list would count expired
	 * patches against the cap and stop the rain.
	 */
	float InfernalRainSecondsSinceLastPatch = 0.0f;
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> InfernalRainPatches;

	/**
	 * Infernal Rain: a fireball falling, where its patch will be placed, when, at what damage and type. The patch is
	 * placed when the fall ends, whether or not the ball is still there to see. Issue #1699.
	 */
	struct FInfernalRainFall
	{
		FVector Where = FVector::ZeroVector;
		float SecondsLeft = 0.0f;
		float DamagePerSecond = 0.0f;
		FName PatchType;
		TWeakObjectPtr<class ACataclysmProjectile> Ball;
	};
	TArray<FInfernalRainFall> InfernalRainFalls;

	/** The runtime floor obstacles. See `FloorObstaclesNow`. Issues #1820 and #41. */
	TArray<TWeakObjectPtr<ACataclysmFloorObstacle>> FloorObstacles;

	/** An obstacle still in its warning, and how long is left. */
	struct FFloorObstacleWarning
	{
		TWeakObjectPtr<ACataclysmFloorObstacle> Obstacle;
		float SecondsLeft = 0.0f;
	};
	TArray<FFloorObstacleWarning> FloorObstacleWarnings;

	/** What opening a shortcut brings closer, which the floor panel names for Warzone. */
	enum class EShortcutLeadsTo : uint8
	{
		Anywhere,
		Exit,
		Entrance,
		Nearby,
	};

	/** One shortcut this floor carved, the row that owns it, and its gate. */
	struct FGatedShortcut
	{
		FCataclysmFloorShortcut Shortcut;
		FName RowKey;
		int32 Index = 0;
		EShortcutLeadsTo LeadsTo = EShortcutLeadsTo::Anywhere;
		bool bOpen = false;
		TArray<TWeakObjectPtr<ACataclysmFloorObstacle>> GateActors;
		/** Soul Chains only: who holds it shut, and whether anyone ever did. */
		TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Bearers;
		bool bHadBearers = false;
	};
	TArray<FGatedShortcut> GatedShortcuts;

	/** See `WarzonePlannedPointsNow`. */
	TArray<FIntPoint> WarzonePlannedPoints;

	bool bGateRowsHaveNoShape = false;
	float LabrynthSecondsSince = 0.0f;
	int32 SoulChainsRewardDrops = 0;
	int32 SoulChainsRewardRolls = 0;

	/** The stream every gate choice of this floor is drawn on, seeded from the floor's plan. */
	FRandomStream GatedShortcutStream;

	/**
	 * The stream Illusory Enemies' roll is drawn on for the creatures a floor is built with, and whether a creature
	 * placed now is one of them. Issue #2381, ruled 2026-10-24.
	 *
	 * SEEDED AT THE TOP OF `PopulateFloor` from the plan's seed, `IllusoryEnemiesSalt` and the floor number, and drawn
	 * once for each creature `SpawnPlacedCreature` puts down while the flag is set, in the order they are put down. The
	 * flag is set for the whole of `PopulateFloor` (which places the floor's population, Luxury Hoarders' guards and
	 * Demonic Guide's guide) and for each call of `ContinueTheWaveArriving` (the rest of a Horde wave, a few a frame).
	 * Every other caller of `SpawnPlacedCreature` puts a creature down in play, and its roll stays on the shared
	 * generator with the other in-play draws.
	 */
	FRandomStream IllusoryEnemiesStream;
	bool bIllusionsFromTheFloorsSeed = false;

	/** Added to the floor's seed for that stream, so it is not the stream the floor itself was carved on. */
	static constexpr int32 GatedShortcutSalt = 0x6A7E;

	/**
	 * Called by `BuildFloor` between generating a plan and building it: forgets the last floor's shortcuts, and on a
	 * Halls floor that is not a Horde arena finds and carves this floor's, row by row, each searched for with the
	 * earlier ones' gates closed.
	 */
	void PlanTheGatedShortcuts(FCataclysmFloorPlan& Plan);

	/** Destroy every gate and forget every shortcut. */
	void ForgetTheGatedShortcuts();

	/** Close every gate that should be closed: its cells blocked in the plan and its two pillars standing. */
	void PlaceTheShortcutGates();

	/** Close one gate. With `bAsk`, only when the placement rule allows its cells; false when it does not. */
	bool CloseTheGate(FGatedShortcut& One, bool bAsk);

	/** Open one gate: its pillars gone and its cells walkable. */
	void OpenTheGate(FGatedShortcut& One);

	/**
	 * The per-cell half of closing a gate, shared so a barrier that is not a shortcut's gate can use it. Issues #1820
	 * and #41. Blocks every cell in the floor's plan and, when none of `Pillars` still stands, places one one-cell
	 * pillar on each cell, raised, and keeps them in `Pillars`. `RowKey` is the row the pillars are coloured and named
	 * for. It asks nothing: whether the cells may be closed is the caller's question. Does nothing with no floor.
	 */
	void BlockCellsWithPillars(const TArray<FIntPoint>& Cells, FName RowKey,
		TArray<TWeakObjectPtr<ACataclysmFloorObstacle>>& Pillars);

	/** The per-cell half of opening a gate: every pillar in `Pillars` destroyed and forgotten, every cell walkable. */
	void UnblockCellsAndDestroyPillars(const TArray<FIntPoint>& Cells,
		TArray<TWeakObjectPtr<ACataclysmFloorObstacle>>& Pillars);

	// ----------------------------------------------------------------------
	// Lightforged Walls' sections. Issues #1820 and #41. Ruled 2026-10-08.
	// ----------------------------------------------------------------------

	/**
	 * Where this floor is divided, as `FCataclysmFloorGenerator::FindSections` answered when its plan was made, and
	 * empty on a floor that gets no sections. NOT IN `CellsTheFloorHolds`, as ruled: a closed barrier's cells are
	 * Solid in the plan, which the placement rule refuses before it asks anything else, and an opened barrier's cells
	 * are ordinary floor.
	 */
	FCataclysmFloorSections FloorSections;

	/** Whether each barrier is closed now, one for each boundary. An opened barrier is never closed again. */
	TArray<bool> SectionBarrierClosed;

	/** Each barrier's pillars, one array for each boundary, as `BlockCellsWithPillars` keeps them. */
	TArray<TArray<TWeakObjectPtr<ACataclysmFloorObstacle>>> SectionBarrierPillars;

	/** The section and its count that the panel last showed, beside `LightforgedWallsPanelCount`. */
	int32 LightforgedWallsPanelSection = INDEX_NONE;
	int32 LightforgedWallsPanelSectionCount = -1;

	/**
	 * Fragmented Reality: the section of this floor that is Fragmented; how many times the player has entered it on
	 * this floor; the pair last written on the player, `INDEX_NONE` for none; and the pair a test forces. Issues
	 * #1820 and #41. The section is decided by `PlanTheSections` and forgotten by `ForgetTheSections`; the entries
	 * and the applied pair are forgotten with the floor's other applied state in `ApplyFloorRulesToPlayer`, which
	 * runs after the floor is built.
	 */
	int32 FragmentedRealitySection = INDEX_NONE;
	int32 FragmentedRealityEntries = 0;
	int32 FragmentedRealityPairApplied = INDEX_NONE;
	int32 FragmentedRealityForcedPair = INDEX_NONE;

	/** Whether this floor's section barriers are closed when it begins: only on a floor carrying Lightforged Walls. */
	bool SectionBarriersStandOnThisFloor() const;

	/**
	 * Siege Lines' barricades, gaps and pillars on this floor, and the group moved to each gap. Decided and raised by
	 * `RaiseTheSiegeLines`, forgotten by `ForgetTheSections`. A barricade cell is Solid in the plan for the whole
	 * floor: no barrier's opening frees one, and `ClosedSectionBarrierCells` never names one, so every question about a
	 * barrier that will open reads it as rock.
	 */
	TArray<FIntPoint> SiegeLineCells;
	TArray<FIntPoint> SiegeLineGaps;
	TArray<int32> SiegeLineGroupAtGap;
	int32 SiegeLineBarricades = 0;
	TArray<TWeakObjectPtr<ACataclysmFloorObstacle>> SiegeLinePillars;

	/** On War's field, the ground between its trenches as sections (`SiegeLinesOnAField`). Empty on every other floor. */
	FCataclysmFloorSections SiegeLineStrips;

	/**
	 * Called by `PopulateFloor` before `CloseTheSectionBarriers`, on a floor that is not a Horde arena: on a floor
	 * carrying Siege Lines and divided into sections, works out the barricades (`SiegeLinesFor`, and on War's field
	 * `SiegeLinesOnAField`) and raises their
	 * pillars, unless closing them would strand a walkable cell, when it raises none and logs why. Raises nothing a
	 * second time on a floor populated again.
	 */
	void RaiseTheSiegeLines();

	/**
	 * Called by `BuildFloor` after `PlanTheGatedShortcuts`: forgets the last floor's sections and barriers, and on a
	 * floor that gets sections asks the search, passing every planned shortcut's gate cells as cells that may close.
	 * Closes nothing.
	 */
	void PlanTheSections(const FCataclysmFloorPlan& Plan);

	/** Open every barrier still closed and forget the sections. */
	void ForgetTheSections();

	/** Open every barrier still closed: pillars gone, cells walkable. Used before a floor is populated again. */
	void OpenEverySectionBarrier();

	/**
	 * Open one barrier, if it is closed. THE ONE PLACE A BARRIER'S CELLS ARE OPENED. A cell that another barrier still
	 * closed also holds is left Solid, and its pillar is handed to that barrier to destroy when it opens. Every
	 * other cell of the barrier is made walkable and its pillar destroyed.
	 */
	void OpenTheSectionBarrier(int32 Barrier);

	/**
	 * Called by `PopulateFloor` BEFORE any rule chooses a cell for an object and before the creatures are placed:
	 * every barrier is opened if it was closed and then closed, with pillars in the row's colour, raised at once, one
	 * pillar a cell: a cell an earlier barrier already closed is not given a second. So
	 * every picker reads a barrier's cells as Solid. Once the creatures stand, `StepTheSectionBarriers` is called at
	 * once and opens the barrier of any section that holds none.
	 */
	void CloseTheSectionBarriers();

	/** The beat: a closed barrier whose section holds no standing creature the floor placed opens, and stays open. */
	void StepTheSectionBarriers();

	/**
	 * Whether an obstacle raised during play may close these cells: `CataclysmFloorCanBlockBesideBarriers` on this
	 * floor's plan with the cells of every barrier still closed. With none closed it is `CataclysmFloorCanBlock`.
	 */
	bool AnObstacleMayClose(const TArray<FIntPoint>& Cells, FIntPoint From, const TSet<FIntPoint>& Held) const;

	/** Open a row's shortcut by its index, if it exists and is closed. */
	void OpenTheShortcutOf(FName RowKey, int32 Index);

	/** Soul Chains' bearers, chosen once the floor's creatures stand, as Infernal Seals' are. */
	void ChooseTheSoulChainBearers();

	/** The beat: a Soul Chains gate whose bearers are dead opens and pays; The Labrynth swaps a gate when due. */
	void StepGatedShortcuts();

	/**
	 * `FloorSourceCells`' two rules on a plan not built yet, measured in cells and drawn on the stream it is handed.
	 * `FloorSourceCells` has drawn on a seeded stream of its own since issue #2342; until then it drew on the global
	 * random and this was the only seeded form.
	 */
	static TArray<FIntPoint> SeededSourceCells(const FCataclysmFloorPlan& Plan, int32 Count, FRandomStream& Stream);

	float HeavensQuakeSecondsSince = 0.0f;
	float CryptquakeSecondsSince = 0.0f;
	int32 HeavensQuakePillars = 0;
	int32 CryptquakeSections = 0;

	/** Heaven's Quake's and Cryptquake's beat: the warnings run down, then each rule places one when it is due. */
	void StepFloorObstacles(class ACataclysmPlayerCharacter* Player, bool bHeavensQuake, bool bCryptquake);

	/**
	 * A square of cells `Side` across, in the band around the player, that the placement rule allows, or false.
	 * `CellsTheFloorHolds` plus the cells of every warning still pending, so two warnings never share a cell. The band
	 * ends `FurthestCm` from the player, or at `FloorObstacleFurthestCm` when that is nought.
	 */
	bool ChooseObstacleCells(const class ACataclysmPlayerCharacter* Player, int32 Side, TArray<FIntPoint>& Out,
							 float FurthestCm = 0.0f) const;

	/** As many of a pit's skeletons as there is room for begin to climb out, each with its mark. How many; the rest come on a later beat. */
	int32 BringTheSwarm(ACataclysmFloorObstacle& Pit);

	/** Those skeletons, standing round the pit's rim, no two in one place. None has begun its climb yet. */
	TArray<ACataclysmEnemyCharacter*> RaiseTheSwarmRound(const ACataclysmFloorObstacle& Pit);

	/** `CellsTheFloorHolds` and the cells of every warning still pending but `Except`. */
	TSet<FIntPoint> CellsHeldOrWarned(const ACataclysmFloorObstacle* Except = nullptr) const;

	/** A warning whose second is over: raised, or cancelled when its cells are no longer allowed. */
	void RaiseOrCancel(ACataclysmFloorObstacle* Obstacle);

	/**
	 * The player's cell on this floor, or (-1, -1). For a player standing in Reality Rifts' hidden chamber it is
	 * the floor cell of the rift that carries them back, so the obstacle questions are asked from a walkable cell.
	 */
	FIntPoint ThePlayersCell() const;

	// ----------------------------------------------------------------------
	// Angelic Wardens. Issues #1820 and #41. Ruled 2026-10-08.
	// ----------------------------------------------------------------------

	/**
	 * One statue of this arena: its cell, the section of that cell or `INDEX_NONE` on a floor with no sections,
	 * whether it has woken, its pillar while it stands, and its warden once it has woken.
	 */
	struct FAngelicStatue
	{
		FIntPoint Cell = FIntPoint(-1, -1);
		int32 Section = INDEX_NONE;
		bool bWoken = false;
		TArray<TWeakObjectPtr<ACataclysmFloorObstacle>> Pillars;
		TWeakObjectPtr<ACataclysmEnemyCharacter> Warden;
	};

	/**
	 * This arena's statues, woken or not. NOT IN `CellsTheFloorHolds`: a standing statue's cell is Solid in the
	 * plan, which the placement rule refuses before it asks what is held, and a woken statue's cell is ordinary
	 * floor with a creature on it, held as any creature's cell is.
	 */
	TArray<FAngelicStatue> AngelicStatues;

	/** The two figures the panel last showed for the row. */
	int32 AngelicWardensPanelStanding = -1;
	int32 AngelicWardensPanelAwake = -1;

	/** Angelic Wardens: this arena's statues placed, where a new arena is populated. None without the row. */
	void PlaceTheAngelicStatues();

	/**
	 * Angelic Wardens: every statue forgotten. A statue whose pillar still stands gives its cell back; one whose
	 * pillar went with the last floor's actors names a cell of a plan that no longer exists, and touches nothing.
	 * The woken wardens are the floor's creatures and go as those go.
	 */
	void ForgetTheAngelicStatues();

	/** Angelic Wardens, on the beat: a statue the player stands near wakes, and the panel follows the two counts. */
	void StepAngelicWardens(class ACataclysmPlayerCharacter* Player);

	/** Angelic Wardens, on every skill use: the player's skill, not the basic attack, wakes the statues near them. */
	void NoteSkillUseForAngelicWardens(const struct FCataclysmSkillUsedNotice& Notice);

	/**
	 * The Edicts of Stillness and Patience, on every skill use: the player's skill in the Movement slot on a floor
	 * carrying the Edict of Stillness, and the player's skill with a cooldown of its own on a floor carrying the Edict of
	 * Patience, each break a divine law where it was used. A skill in both breaks two. 2026-10-23, G7c.
	 */
	void NoteSkillUseForDivineLaws(const struct FCataclysmSkillUsedNotice& Notice);

	/**
	 * Wakes every standing statue whose centre is within `WithinCm` of `PlayerAt`, flat, unless a closed barrier
	 * stands between the statue's section and the section of the cell `PlayerAt` is in. Both triggers ask here.
	 * Answers how many woke.
	 */
	int32 WakeTheAngelicStatuesNear(const FVector& PlayerAt, float WithinCm);

	/** One statue woken: its pillar gone, its cell walkable, and its warden raised on that cell, or null. */
	ACataclysmEnemyCharacter* WakeTheAngelicStatue(FAngelicStatue& One);

	// ----------------------------------------------------------------------
	// Those in the Dark, layer 1 of 2: the chasms and the fall. Issues #1820 and #41. Ruled 2026-10-08 and
	// 2026-10-09.
	// ----------------------------------------------------------------------

	/**
	 * This floor's chasm cells. Each stays walkable in the plan. HELD (`CellsTheFloorHolds`), a judgement by the
	 * writing session: nothing a rule places later is put on one, and no obstacle closes one.
	 */
	TArray<FIntPoint> ThoseInTheDarkChasmCells;

	/** The hole over each chasm cell, by the cell's index. Made on the beat, and made again there when lost. */
	TArray<TWeakObjectPtr<class ACataclysmChasm>> ThoseInTheDarkChasms;

	/** One frame of the chasms' pull on the player (`AChasmPullsAt`). Nothing on a floor without one. */
	void PullTowardsTheChasms(float DeltaSeconds);

	/** The fog of the dark floor, while the player is on it. It goes of itself (`ACataclysmDarkFog`). */
	TWeakObjectPtr<class ACataclysmDarkFog> DarkFog;

	/** What the placement counted on this floor. */
	FThoseInTheDarkCount ThoseInTheDarkCount;

	/** How many falls this floor has recorded: nought or one. */
	int32 ThoseInTheDarkFallsNoted = 0;

	/**
	 * LAYER 2'S ONE FLAG: the player is on the dark floor a fall leads to. ONLY `ThePlayerFellIntoAChasm` SETS IT.
	 * Cleared by `LeaveTheDarkFloor`, `LeaveEmpireDungeon` and `EnterEmpireDungeon`. While it is clear, nothing
	 * this layer added changes a floor, a seed, a day charge or which floor is the last, and it changes one draw
	 * only: the row now answers Built, so the pool Reality Twister draws from holds one more row, as it did when
	 * each earlier row became Built.
	 */
	bool bOnTheDarkFloor = false;

	/** True only inside `ResumeEmpireDungeon`'s `GoToFloor`. See `IsBuildingASavedFloor`. */
	bool bBuildingASavedFloor = false;

	/** The number of the floor the player fell from; nought when not on the dark floor. */
	int32 DarkFloorFellFrom = 0;

	/** The count of the standing the panel last showed on the dark floor, so it is drawn again when it moves. */
	int32 DarkFloorPanelStanding = -1;

	/**
	 * The chasm cells the seeded draw gives this floor with the first `RulesApplied` rules applied: what
	 * `UCataclysmDungeonModifierEffects::ThoseInTheDarkChasmCellsOn` gives for this floor's plan, with what the floor
	 * holds, its section barriers and the things that are as wide as they look. `OutWalkable`
	 * is how many walkable cells there were. Changes nothing. The floor's own chasm cells are left out of the held cells,
	 * so a draw made again after the chasms are placed may choose them again. `OutRefusedByRule`, when given, is set to
	 * four counts, one a rule in their order: the cells the draw came to and skipped for that rule.
	 */
	TArray<FIntPoint> ChooseTheChasmCells(int32 RulesApplied, int32& OutWalkable,
										  TArray<int32>* OutRefusedByRule = nullptr) const;

	/**
	 * Those in the Dark: this floor's chasms chosen, where a new arena is populated, after every other object of the
	 * arena is placed. None without the row, none on a Horde arena, none on the last floor, none on the dark floor.
	 */
	void PlaceTheChasms();

	/** Those in the Dark: the chasms, their marks, the count and the recorded fall forgotten. */
	void ForgetTheChasms();

	/** Those in the Dark, on the beat: a lost mark is made again, and a player standing within a chasm's ring falls. */
	void StepThoseInTheDark(class ACataclysmPlayerCharacter* Player);

	/**
	 * WHAT A FALL CALLS: THE WAY TO THE DARK FLOOR. The beat calls it once a floor, with the player and the chasm
	 * cell they stood on. It sets the flag, keeps the floor fallen from, and goes to the dark floor by `GoToFloor`
	 * with the number of the floor the dark floor's stairs lead to. No walk time is charged and no descent is
	 * counted. Nothing on a Horde arena. If the dark floor cannot be built the flag is cleared again.
	 */
	void ThePlayerFellIntoAChasm(class ACataclysmPlayerCharacter* Player, FIntPoint Chasm);

	/**
	 * THE DARK FLOOR'S STAIRS: their own route, which `GoDownOneFloor` hands over to before anything else. Clears
	 * the flag and goes by `GoToFloor` to the number the dark floor already carries, which is then built as the
	 * ordinary floor of that number. No walk time is charged and no descent is counted. The three rules that tell
	 * a new floor by its number are told it is a new floor. Answers whether the floor was built.
	 */
	bool LeaveTheDarkFloor(APawn* PawnToMove);

	/**
	 * One enemy placed on the dark floor, by its population or by a rule, raised to the rung
	 * `UCataclysmDungeonModifierEffects::ThoseInTheDarkRungOnTheDarkFloor` gives, with the modifiers the new rung
	 * carries drawn from `ModifierSeed` (nought: from its identity and the clock), and stood again on its cell now its
	 * size is known. Nothing for a creature already at that rung or above it. Called by `SpawnPlacedCreature` and by
	 * nothing else.
	 */
	void RaiseForTheDarkFloor(ACataclysmEnemyCharacter* Enemy, FIntPoint Cell, int32 ModifierSeed);

	/**
	 * The rank a row looks for when it chooses one of this floor's own creatures by rank: `Asked`, and on the dark floor
	 * what a creature of that rank was raised to there (`UCataclysmDungeonModifierEffects::ThoseInTheDarkRungOnTheDarkFloor`),
	 * a Herald. EVERY ROW THAT CHOOSES BY AN EXACT RANK ASKS THIS: The Plaguebearer and Blood Bond, 2026-12-30. Without it
	 * such a row found nobody on the dark floor, where every enemy is a Herald. The one chosen keeps its rank. A row that
	 * takes the highest rank, or any rank from one upward, needs nothing.
	 */
	int32 RankAskedOnThisFloor(int32 Asked) const;

	/**
	 * The seed of the modifiers a raise to Herald adds, while one of the dark floor's own population is being placed:
	 * from the floor's seed and the creature's place in the list, under `DarkFloorModifiersSalt`. Nought at every other
	 * time. Set beside `ModifierSeedNow`.
	 */
	int32 DarkFloorModifierSeedNow = 0;

	/** Infernal Rain: a patch at this point, typed and burning once a second with the others; null if none came. */
	class ACataclysmGroundZone* PlaceAnInfernalRainPatch(UWorld* World, const FVector& Where, float DamagePerSecond,
														 FName PatchType);

	/**
	 * Singularity Wells' clock, the wells on this floor, and the slow in force.
	 * Issues #1605 and #41.
	 *
	 * ONE THING ADVANCES THE CLOCK, AND THAT IS `StepSingularityWells`. The
	 * per-floor reset clears it, which is a different act, and the rule needs
	 * both. A fault repaired on 2026-09-12 had two functions each advancing and
	 * resetting one timer: whichever ran first reset it, so the other never fired.
	 *
	 * THE WELLS LAST THE FLOOR, so this list only ever shrinks by something
	 * destroying a well -- which a floor change does, whatever arena comes next
	 * (see `ApplyFloorRulesToPlayer`). A weak pointer going invalid IS that, so
	 * nothing has to be told.
	 *
	 * THE SLOW IN FORCE IS REMEMBERED SO A BEAT THAT CHANGES NOTHING ASKS FOR NO
	 * REFRESH, which is what every other beat-driven field here does. It is also
	 * the only one that can fall back to nothing without the floor changing.
	 */
	float SingularityWellsSecondsSinceLastWell = 0.0f;
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> SingularityWells;
	float SingularityWellsSlowApplied = 0.0f;

	/**
	 * Withered Ground's patches on this floor, and the reduction in force.
	 * Issue #41.
	 *
	 * NO CLOCK, WHICH IS THE DIFFERENCE FROM THE TWO HAZARD RULES ABOVE. Those
	 * place on a cadence and hold a timer; a patch of Barren Earth is placed
	 * by a death, so there is nothing to advance and nothing to reset.
	 *
	 * THE PATCHES LAST THE FLOOR, so this list only ever shrinks by something
	 * destroying a patch -- which a floor change does, whatever arena comes next
	 * (see `ApplyFloorRulesToPlayer`). A weak pointer going invalid IS that.
	 *
	 * THE REDUCTION IN FORCE IS REMEMBERED SO A BEAT THAT CHANGES NOTHING ASKS
	 * FOR NO REFRESH, which every beat-driven field here does.
	 */
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> WitheredGroundPatches;
	float WitheredGroundRecoveryLessApplied = 0.0f;

	/**
	 * Fungal Overgrowth's mushrooms on this floor, kept apart by kind, and what
	 * each kind is doing to the player right now. Issues #1820 and #41.
	 *
	 * TWO LISTS AND NOT ONE LIST OF PAIRS, because the beat asks a separate
	 * question of each -- is the player on a helping one, is the player on a
	 * hurting one -- and both answers can be yes at once.
	 *
	 * NO CLOCK AND NO CAP, which is Withered Ground's shape and for its reasons:
	 * a mushroom is placed by a death rather than by a cadence, so there is
	 * nothing to advance, and the row states no limit, so a cap would make
	 * "killing enemies creates mushrooms" stop being true at whichever kill hit
	 * it.
	 *
	 * THE MUSHROOMS LAST THE FLOOR, so these lists only ever shrink by something
	 * destroying one -- which a floor change does, whatever arena comes next (see
	 * `ApplyFloorRulesToPlayer`). A weak pointer going invalid IS that.
	 */
	/**
	 * How many Judgment stacks the player is carrying, and how many are on them.
	 * Issues #1820 and #41.
	 *
	 * TWO NUMBERS FOR THE REASON `WastingSicknessStacks` HAS TWO: the count moves
	 * on a burst and the reduction is applied on the beat, so the pair is what
	 * lets a beat that changes nothing ask for no refresh.
	 *
	 * BOTH GO AT THE STAIRS, WHICH IS THE DIFFERENCE FROM WASTING SICKNESS. That
	 * row says its debuff is "permanent for the duration of the dungeon", so only
	 * its applied figure is cleared per floor. This row says nothing of the kind,
	 * and its stacks come from creatures on the floor being left behind, so both
	 * go.
	 */
	int32 JudgmentStacks = 0;
	int32 JudgmentStacksApplied = 0;

	/**
	 * Leech Spores' clouds on this floor that nobody has touched yet. Issues #1820
	 * and #41.
	 *
	 * A CLOUD LEAVES THIS LIST TWO WAYS: the player touches it and it is spent,
	 * or the floor ends and the floor change destroys it, whatever arena comes next
	 * (see `ApplyFloorRulesToPlayer`). A weak pointer going invalid is the second;
	 * the first is removed by name.
	 */
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> LeechSporesClouds;

	/**
	 * Blood Altar's count of deaths on this floor, the time since the floor's start
	 * or its last pulse, and its ring. Issues #1820 and #41.
	 *
	 * ALL THREE GO AT THE STAIRS, AND THE RING IS DESTROYED THERE RATHER THAN
	 * FORGOTTEN, with every other zone the floor's rules placed, by
	 * `ApplyFloorRulesToPlayer` (issue #1925). A floor change clears the world only
	 * when the next floor is a new arena, and a Horde dungeon keeps its arena, so a
	 * ring that was only forgotten would stand on beside the one the next beat
	 * places.
	 */
	int32 BloodAltarDeaths = 0;
	float BloodAltarSecondsSinceLastPulse = 0.0f;
	TWeakObjectPtr<class ACataclysmGroundZone> BloodAltarRing;

	/**
	 * Necrotic Ground's fog, the time to its next burn, and the healing cut in force. Issues #1820, #41 and #3026.
	 *
	 * ALL THREE GO WHEN THE FLOOR'S RULES ARE CLEARED: the fog is destroyed there, so a floor without the row has
	 * none, and the burn clock starts at nought, so the next floor's first beat burns.
	 */
	UPROPERTY(Transient)
	TObjectPtr<class ACataclysmLowFog> NecroticGroundFog;
	float NecroticGroundSecondsToNextBurn = 0.0f;
	float NecroticGroundHealingLessApplied = 0.0f;

	/**
	 * Ravenous Hoard: each creature's seconds alive on this floor, and the most stacks
	 * any creature held on the last beat, which the floor panel shows. Issues #1820
	 * and #41.
	 *
	 * WEAK KEYS, so a creature destroyed with its floor leaves nothing behind that could
	 * be read as alive. Both go at the stairs, and every creature still standing then
	 * is given its own damage back.
	 */
	TMap<TWeakObjectPtr<ACataclysmEnemyCharacter>, float> RavenousHoardSecondsAlive;
	int32 RavenousHoardStrongest = 0;

	/**
	 * Grave Tide: the seconds since its last wave and how many waves this floor has had.
	 * Issues #1820 and #41. Both go at the stairs; the creatures a wave placed are the
	 * floor's, and a floor change disposes of them as it does of any other.
	 */
	float GraveTideSecondsSinceLastWave = 0.0f;
	int32 GraveTideWaves = 0;

	/**
	 * Volatile Evolution: which creatures have already mutated, and how many mutated on
	 * this floor, which the floor panel shows. Issues #1820 and #41.
	 *
	 * THE MEMBERSHIP OUTLIVES THE FLOOR AND THE COUNT DOES NOT, and the two are
	 * deliberately different. The rung a creature reached stays with it -- nothing in
	 * this project puts a rarity back, and its drawn modifiers cannot be taken away --
	 * so a creature that lives through a Horde dungeon's change of wave has already had
	 * its one mutation. The count answers a different question, what happened on this
	 * floor, which is what the panel is showing.
	 *
	 * WEAK POINTERS, AND THE STEP DROPS THE STALE ONES, the way Ravenous Hoard keeps its
	 * clocks, so a destroyed creature leaves nothing behind that could be read as one
	 * still standing.
	 */
	TSet<TWeakObjectPtr<ACataclysmEnemyCharacter>> VolatileEvolutionMutated;
	int32 VolatileEvolutionMutations = 0;

	/**
	 * Royal Guard: which creatures have already had their one roll, and how many guards
	 * arrived on this floor, which the floor panel shows. Issues #1820 and #41.
	 *
	 * THE MEMBERSHIP OUTLIVES THE FLOOR AND THE COUNT DOES NOT, for the reason written
	 * above `VolatileEvolutionMutated`: a creature that lives through a Horde dungeon's
	 * change of wave has already had its roll, while the count answers what happened on
	 * this floor.
	 *
	 * THE ROLL IS RECORDED WHETHER OR NOT IT SUCCEEDED, which is what "one chance" means.
	 * A creature that rolled and missed does not roll again on the next beat, and a
	 * creature whose kind could not be told does not either.
	 *
	 * WEAK POINTERS, AND THE STEP DROPS THE STALE ONES, as Ravenous Hoard keeps its
	 * clocks.
	 */
	TSet<TWeakObjectPtr<ACataclysmEnemyCharacter>> RoyalGuardRolled;
	int32 RoyalGuardGuardsArrived = 0;

	/**
	 * Demon Prince: how many have risen on this floor, which the floor panel shows. Issues
	 * #1820 and #41.
	 *
	 * A COUNT AND NOT A RECORD OF CREATURES, unlike the two rules above. It held a ceiling
	 * of one a floor until 2026-12-02 (issue #3027) and is now only shown; a prince is
	 * marked on itself (`ACataclysmEnemyCharacter::bIsADemonPrince`). It goes at the stairs.
	 */
	int32 DemonPrincesRisen = 0;

	/**
	 * Epidemic: how many spreads in a row this floor has had, how many Plague Lords have
	 * risen on it, and whether the rule is carrying out its own mass kill right now.
	 * Issues #1820 and #41.
	 *
	 * THE CHAIN IS THE FLOOR'S AND NOT A CREATURE'S. It counts consecutive spreads, is
	 * set back to nothing by a kill that rolls and does not spread, and goes at the
	 * stairs. A kill of a creature carrying no spreadable debuff rolls nothing at all and
	 * leaves it where it is: not being diseased is not the same as a disease failing to
	 * pass on.
	 *
	 * THE FLAG IS WHAT STOPS THE CHAIN FEEDING ITSELF. See `EpidemicEndTheChain`.
	 */
	int32 EpidemicChain = 0;
	int32 EpidemicPlagueLordsRisen = 0;
	bool bEpidemicKilling = false;

	/**
	 * Blood-Forged Champions: how many deaths each Elite has taken since its last rung,
	 * and what this floor has seen. Issues #1820 and #41.
	 *
	 * THE TALLY OUTLIVES THE FLOOR AND THE TWO COUNTS DO NOT, which is the split stated
	 * above `VolatileEvolutionMutated`. A creature's progress towards its next rung is
	 * its own, in the way the rung it already reached is its own, so a champion that
	 * lives through a Horde dungeon's change of wave does not lose two thirds of a rung
	 * it had earned. The two counts answer what happened on THIS floor, which is what the
	 * panel shows, so they go at the stairs. Ruled under the project owner's delegation.
	 *
	 * WEAK POINTERS, AND THE LISTENER DROPS THE STALE ONES, as Royal Guard's record does:
	 * a creature that has died keeps its entry until the actor itself is destroyed, which
	 * costs nothing, and a destroyed one leaves nothing behind that could be read as a
	 * champion still standing.
	 */
	TMap<TWeakObjectPtr<ACataclysmEnemyCharacter>, int32> BloodForgedChampionsFed;
	int32 BloodForgedChampionsAbsorbed = 0;
	int32 BloodForgedChampionsRungsGained = 0;

	/**
	 * Vengeful Wraiths: which creatures are wraiths, and how many rose on this floor.
	 * Issues #1820 and #41.
	 *
	 * THE MEMBERSHIP OUTLIVES THE FLOOR AND THE COUNT DOES NOT, the split stated above
	 * `VolatileEvolutionMutated`. A wraith is a wraith wherever it goes, and a Horde
	 * dungeon's change of wave does not make it an ordinary creature again; the count
	 * answers what happened on THIS floor, which is what the panel shows.
	 *
	 * THE SET IS WHAT LETS A RUNG CHANGE PUT THE FIGURES BACK. Blood-Forged Champions and
	 * Volatile Evolution both raise a living creature's rung, and both end in
	 * `ApplyStartingAttributes`, which writes the whole stat block over. Without this set
	 * neither rule could tell a wraith from anything else it had just strengthened.
	 *
	 * WEAK POINTERS, AND THE LISTENER DROPS THE STALE ONES, as Royal Guard's record does.
	 */
	TSet<TWeakObjectPtr<ACataclysmEnemyCharacter>> VengefulWraiths;
	int32 VengefulWraithsRisen = 0;

	/**
	 * One death Divine Resurgence may raise: where it happened, which kind and at which
	 * rung. Issues #1820 and #41. Copied at the death notice, while the creature still
	 * exists, because the body is gone moments later.
	 */
	struct FDivineResurgenceGrave
	{
		FVector Location = FVector::ZeroVector;
		ECataclysmDungeonCreature Kind = ECataclysmDungeonCreature::Count;
		int32 RarityStep = 0;
	};

	/**
	 * Divine Resurgence: the graves waiting to rise, how many unmarked creatures have
	 * fallen, whether the floor's one revival has come, and how many rose in it. All of
	 * it is the floor's and goes at the stairs.
	 */
	TArray<FDivineResurgenceGrave> DivineResurgenceGraves;
	int32 DivineResurgenceFallen = 0;

	/**
	 * Every creature whose death Divine Resurgence's listener has been told of, on any floor, with or without the row, but
	 * for one that is about to rise again by Endless Ranks, which has not fallen for it yet.
	 * Issue #2546. `DivineResurgencePlacedCount` counts a dead creature as standing until it is in here: a death being
	 * announced, or waiting to be heard (#2482), is in neither of its counts until then. NEVER EMPTIED AT A FLOOR
	 * CHANGE, because a Horde dungeon's next wave keeps the last wave's dead on `FloorEnemies` and they must stay out
	 * of both counts; window w68 measured a set emptied there counting two such bodies as standing. Held weakly, and
	 * only the destroyed are removed, at each floor change; see `ApplyFloorRulesToPlayer`.
	 */
	TSet<TWeakObjectPtr<ACataclysmEnemyCharacter>> DivineResurgenceHeard;
	bool bDivineResurgenceDone = false;
	int32 DivineResurgenceRisen = 0;

	/** How many creatures Dead Rising has put back on this floor. Goes at the stairs. */
	int32 DeadRisingRisen = 0;

	/** How many unmarked creatures the player has slain on this floor. Goes at the stairs. */
	int32 BloodGatesSlain = 0;

	/** Infernal Seals: this floor's bearers, whether each has given its piece, and the pieces given. */
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> InfernalSealBearers;
	TArray<bool> InfernalSealBearerGave;
	int32 InfernalSealPieces = 0;

	/** The models of the rules that count, by their rule. See `ShowWhatTheRulesCount`. */
	TMap<FName, TWeakObjectPtr<class ACataclysmRuleModel>> RuleModels;

	/** Which way the wings of the Blood Gates are hinged: not on the side the player comes from. In degrees. */
	float YawOfWhatLiesOnTheStairs() const;
	void ShowTheBloodAltar(bool bAtOnce);
	void ShowWhatLiesOnTheStairs(bool bAtOnce);
	/** The grate over the stairs while a rule holds them shut without a thing of its own on them. */
	void ShowTheStairsGrate(bool bAtOnce);
	void ShowTheSealsQuartersOnTheirBearers();

	/**
	 * Sanctioned Passage: this floor's gate; whether its channel has begun and the seconds channelled; each creature the
	 * channel called, with the sight it had; and what the panel last showed. Issues #1820 and #41.
	 */
	TWeakObjectPtr<class ACataclysmFloorObject> DivineGate;
	bool bDivineGateChannelling = false;
	float DivineGateSeconds = 0.0f;
	TMap<TWeakObjectPtr<ACataclysmEnemyCharacter>, float> DivineGateCalled;
	int32 DivineGatePanelKey = -1;

	/** Lightforged Walls: the count of the standing the panel last showed. Issues #1820 and #41. */
	int32 LightforgedWallsPanelCount = -1;

	/** Rule of Chaos: the seconds left its panel line last showed, so the panel is drawn again once a second. */
	int32 RuleOfChaosPanelSeconds = -1;

	/** Rule of Chaos: the player's kills on this floor that cleared the cooldowns. Goes at the stairs. */
	int32 RuleOfChaosKills = 0;

	/**
	 * Unstable Portal: its rolls on this floor and the last outcome. Both go at the stairs.
	 */
	int32 UnstablePortalRolls = 0;
	int32 UnstablePortalLast = -1;

	/** Unstable Portal: the Wardens its rolls raised, so a save knows them. Issue #753, Group 3d-4a. */
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> UnstablePortalWardens;

	/** Trick or Treat: the creatures its tricks raised, so a save knows them. Issue #753, Group 3d-4a. */
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> TrickOrTreatPair;

	/**
	 * The creatures a rule raised mid-floor in answer to the player -- the Unstable Portal's
	 * Warden and Trick or Treat's pair -- which Blood Gates leaves out of its count, slain
	 * or standing, so they cannot seal again stairs the player had opened. Goes at the
	 * stairs. It held the portal's Wardens alone until Trick or Treat.
	 */
	TSet<TWeakObjectPtr<ACataclysmEnemyCharacter>> CreaturesRaisedByARule;

	/**
	 * Trick or Treat: the dungeon's clicked pickups and creatures raised, when the treat's
	 * haste ends in world seconds (negative for none), and the haste on the character.
	 */
	int32 TrickOrTreatPickups = 0;
	int32 TrickOrTreatRaised = 0;
	float TrickOrTreatHasteUntilSeconds = -1.0f;
	float TrickOrTreatHasteApplied = 0.0f;

	/** Wild Magic: what is drawn and waits a tick, where it is aimed, the count, the last one and the wait. */
	FName WildMagicPending;
	FVector WildMagicPendingAim = FVector::ZeroVector;
	int32 WildMagicTriggered = 0;
	FName WildMagicLast;
	float WildMagicNextAllowedSeconds = -1.0f;

	/** Echo Chamber: the skill to copy next tick, where the copy is aimed and how far that is, and the two counts. */
	FName EchoChamberPending;
	FVector EchoChamberPendingAim = FVector::ZeroVector;
	float EchoChamberPendingAimCm = 0.0f;
	int32 EchoChamberCopiesMade = 0;
	int32 EchoChamberHitsOnThePlayer = 0;

	/**
	 * Soul Harvest: each fed creature's souls and what they have added to it, and the souls
	 * given in this dungeon. The additions are kept so a later soul can find the creature's
	 * own figures under them. THE DAMAGE IS NOT HERE: since issue #2723 it is the creature's own Soul Harvest part,
	 * `ACataclysmEnemyCharacter::SoulHarvestDamageSource`, built from `Souls`.
	 */
	struct FSoulHarvestHeld
	{
		int32 Souls = 0;
		float HealthAdded = 0.0f;
		float ResistanceAdded = 0.0f;
	};
	TMap<TWeakObjectPtr<ACataclysmEnemyCharacter>, FSoulHarvestHeld> SoulHarvestHeld;
	int32 SoulHarvestGiven = 0;

	/**
	 * How many of the souls still floating their demons would take, each demon to the cap: what a save counts as given,
	 * as `SoulHarvestHeldBy` counts them as arrived. Issue #1671.
	 */
	int32 SoulHarvestFloatingTaken() const;

	/**
	 * Chaos Touched: the stacks of each kind the dungeon has added, and what is on the
	 * character. Eight entries each, in `ChaosTouchedKindFor`'s order.
	 */
	TArray<int32> ChaosTouchedStacks = {0, 0, 0, 0, 0, 0, 0, 0};
	TArray<int32> ChaosTouchedApplied = {0, 0, 0, 0, 0, 0, 0, 0};

	/**
	 * The Reaper: the seconds this floor has run on the beat, whether it has come, and the
	 * creature. The floor's: all three go back when a floor begins, EXCEPT when the floor is a Horde wave walking into
	 * the arena already standing (`bNextWaveIntoTheSameArena`), where they are the arena's. Issue #3227.
	 */
	float TheReaperSecondsOnFloor = 0.0f;
	bool bTheReaperRaised = false;
	/** Whether what the Reaper appears with has been asked for. */
	bool bTheReapersFilesAskedFor = false;
	TWeakObjectPtr<ACataclysmEnemyCharacter> TheReaper;

	/**
	 * The Corrupted Stalker. The floor's: its seconds and whether it has come. The dungeon's: whether it has hunted an
	 * earlier floor, whether it has been slain, and the share of its health it carries to the next floor.
	 */
	float CorruptedStalkerSecondsOnFloor = 0.0f;
	bool bCorruptedStalkerRaisedThisFloor = false;
	bool bCorruptedStalkerHasHunted = false;
	bool bCorruptedStalkerSlain = false;
	float CorruptedStalkerHealthShare = 1.0f;

	/** The dungeon's: the Stalker's four potion slots' charges, carried to the next floor with its health. */
	TArray<float> CorruptedStalkerPotionCharges;
	TWeakObjectPtr<class ACataclysmCorruptedStalkerCharacter> CorruptedStalker;

	/** The corrupted double's hunt. See `FCataclysmDoubleHunt`. Issue #2688. */
	FCataclysmDoubleHunt DoubleHunt;

	/** The walk's: the Timed dungeon's clock. */
	FCataclysmTimedClock TimedClock;

	/** See `ConsumptionDoubleHuntsThisFloor`. The floor's, set as it is entered. */
	bool bDoubleHuntsThisFloor = false;

	/**
	 * Blood Bond: the elite bonded on this floor, and whether this floor has bonded at all,
	 * which a revival does not undo. The floor's: both go back when a floor begins.
	 */
	TWeakObjectPtr<ACataclysmEnemyCharacter> BloodBonded;
	bool bBloodBondFormed = false;

	/**
	 * Plague Convergence: the floor's seconds on the beat, the seconds since the last wave, the
	 * creatures it sent, the disease's stacks and the seconds since its last burn. The floor's:
	 * all go back when a floor begins.
	 */
	float PlagueConvergenceSecondsOnFloor = 0.0f;
	float PlagueConvergenceSecondsSinceWave = 0.0f;
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> PlagueConvergenceCreatures;
	int32 PlagueConvergenceStacks = 0;
	float PlagueConvergenceSecondsSinceBurn = 0.0f;

	/**
	 * Divine Wrath: the seconds since the last beam, the beam now chasing, and the creatures
	 * the floor's beams destroyed. The floor's: all go back when a floor begins.
	 */
	float DivineWrathSecondsSinceLast = 0.0f;
	TWeakObjectPtr<class ACataclysmGroundZone> DivineWrathBeam;
	int32 DivineWrathDestroyed = 0;

	/**
	 * Echoes of the Past: one death that may come back, as recorded, and whether its echo is SPENT on this floor: it
	 * has struck, or vanished without striking, or was destroyed by something else. A save leaves a spent death out,
	 * so a load raises it no more and it cannot strike twice. Issue #2740, R7.
	 */
	struct FEchoOfTheDead
	{
		ECataclysmDungeonCreature Kind = ECataclysmDungeonCreature::Count;
		int32 Rung = 0;
		int32 Attack = -2; // ACataclysmEnemyCharacter::NoAttackYet; the class is only declared here
		bool bSpent = false;
	};

	/**
	 * An echo standing, on its own clock. Issue #2740: which of `EchoesFromLastFloor` it is, the attack it will make,
	 * and the seconds since it noticed the player and since it struck, each negative until that has happened.
	 */
	struct FEchoStanding
	{
		TWeakObjectPtr<ACataclysmEnemyCharacter> Echo;
		int32 Which = INDEX_NONE;
		int32 Attack = -2; // ACataclysmEnemyCharacter::NoAttackYet; the class is only declared here
		float SecondsSinceNoticed = -1.0f;
		float SecondsSinceStruck = -1.0f;
	};

	/**
	 * Echoes of the Past: this floor's deaths, every one; the last floor's, handed over as a floor begins; the echoes
	 * standing; and how far the floor's echoes have got, one of the three `Echoes...` stages below. Issue #2740.
	 */
	TArray<FEchoOfTheDead> EchoesThisFloor;
	TArray<FEchoOfTheDead> EchoesFromLastFloor;

	/**
	 * THE LICH'S RECORD OF THIS FLOOR'S DEATHS, 2026-11-26: its kind, where it fell, when, and whether a Lich has raised
	 * it. Every death that pays, that no other rule got back up, and that is not a Lich, a Gatekeeper or the Cataclysm
	 * Boss. Emptied as each floor begins and when the walk ends. NOT SAVED, a judgement (J1): a load mid-floor
	 * forgets which deaths a Lich could raise, which costs the player nothing.
	 */
	struct FFallenToRaise
	{
		ECataclysmDungeonCreature Kind = ECataclysmDungeonCreature::Count;
		FVector Where = FVector::ZeroVector;
		float DiedAtSeconds = 0.0f;
		bool bRaised = false;
	};
	TArray<FFallenToRaise> FallenThisFloor;
	TArray<FEchoStanding> EchoesStanding;
	int32 EchoesStage = 0;

	/** Plague Harbingers: one Harbinger, where it last laid a patch, and its patches, oldest first. */
	struct FPlagueHarbingerTrail
	{
		TWeakObjectPtr<ACataclysmEnemyCharacter> Harbinger;
		FVector LastPatchAt = FVector::ZeroVector;
		bool bHasLaidAPatch = false;
		TArray<TWeakObjectPtr<class ACataclysmGroundZone>> Patches;
	};

	/** Plague Harbingers: this floor's or wave's Harbingers and their trails. */
	TArray<FPlagueHarbingerTrail> PlagueHarbingerTrails;

	/** What the panel last said, so it is refreshed only when a count changes. */
	int32 PlagueHarbingersPanelAlive = -1;
	int32 PlagueHarbingersPanelPatches = -1;

	/** Wings of the Host: the marks counting down, the warning so far and the time since the last. */
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> WingsOfTheHostMarks;
	float WingsOfTheHostWarningSoFar = 0.0f;
	float WingsOfTheHostSecondsSinceLast = 0.0f;

	/** Eternal Chorus: one source and its earshot zone. */
	struct FEternalChorus
	{
		TWeakObjectPtr<ACataclysmEnemyCharacter> Source;
		TWeakObjectPtr<class ACataclysmGroundZone> Earshot;
	};

	/** Eternal Chorus: this arena's choruses, what is applied to the player, and what the panel said. */
	TArray<FEternalChorus> EternalChoruses;
	float EternalChorusCooldownApplied = 0.0f;
	float EternalChorusRegenApplied = 0.0f;
	int32 EternalChorusPanelSinging = -1;

	/** Necrotic Bloom: one flower, the time since it was placed or last sent a wave, and its waves. */
	struct FNecroticBloom
	{
		TWeakObjectPtr<ACataclysmEnemyCharacter> Flower;
		float SecondsSinceLastWave = 0.0f;
		int32 Waves = 0;
	};

	/** Necrotic Bloom: this arena's flowers, and how many the panel last said. */
	TArray<FNecroticBloom> NecroticBlooms;
	int32 NecroticBloomPanelFlowers = -1;

	/**
	 * THE DEATH ARENA'S HEADSTONES: each in the order of `FCataclysmGraveyardHeadstones::Places`, its state, how many
	 * activations the fight has made, and the stream every draw is taken from. The stream is seeded from the floor's
	 * seed, so each fight draws its own order, and its current seed is saved, so a load draws on as the fight would have.
	 */
	TArray<TWeakObjectPtr<ACataclysmHeadstoneCharacter>> Headstones;
	TArray<ECataclysmHeadstoneState> HeadstoneStates;
	int32 HeadstoneActivations = 0;
	FRandomStream HeadstoneStream;

	/**
	 * THE RISEN: those the headstones raised, oldest first, and the seconds to each headstone's next one
	 * (`FCataclysmGraveRisen::StepClocks`). The clocks are saved; a Risen is saved as a creature record whose tag is
	 * `RaisedGraveRisen`.
	 */
	TArray<TWeakObjectPtr<ACataclysmGraveRisenCharacter>> GraveRisen;
	TArray<float> HeadstoneRaiseSeconds;

	/**
	 * THE OPEN GRAVES AND THE GLOWS, one of each per headstone: the grave's ground, null where it is closed; the seconds
	 * left in its glow, `FCataclysmGraveRisen::NotCounting` where it is not glowing; and the marker drawing the glow.
	 * None of it is saved: the graves follow the saved states, and a glowing headstone's clock is saved as due (G7).
	 * Slice 3c of the Death boss.
	 */
	TArray<TWeakObjectPtr<ACataclysmGroundZone>> OpenGraves;
	TArray<float> GraveGlowSeconds;
	TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>> GraveGlows;

	/**
	 * THE GRAVE (row 8): the marker on each headstone's grave while the Death boss's phase change channels and the grave
	 * waits to open, null elsewhere; whether any grave is marked now; and the soul embers flying to the headstones the
	 * phase change made active. None of it is saved: a floor saved during a channel and loaded opens its graves at once.
	 */
	TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>> GraveMarks;
	bool bGravesMarked = false;
	TArray<TWeakObjectPtr<class ACataclysmSoulEmber>> SoulEmbers;

	/**
	 * ROW 11: the world time at which each headstone's grave opens after an ordinary activation, one per headstone,
	 * `NoGraveWaiting` where none waits; and whether any waits. Not saved, as the channel's marks are not: a floor saved
	 * in the 1.5 s and loaded opens the grave at once.
	 */
	TArray<double> GraveOpensAtSeconds;
	bool bGravesWaiting = false;
	static constexpr double NoGraveWaiting = -1.0;

	/** A load's Risen put back before the boss was: each is given its hit on the first beat the boss stands. */
	TArray<TWeakObjectPtr<ACataclysmGraveRisenCharacter>> RisenAwaitingTheBoss;

	/** Mixed with the floor's seed for the headstones' stream, as `GatedShortcutSalt` is for the chasms'. */
	static constexpr int32 HeadstoneSalt = 0x6EAD;

	/** Golden Spires: one spire and the zone drawn around it. */
	struct FGoldenSpire
	{
		TWeakObjectPtr<ACataclysmEnemyCharacter> Spire;
		TWeakObjectPtr<class ACataclysmGroundZone> Zone;
	};

	/** Golden Spires: this arena's spires, and how many the panel last said. */
	TArray<FGoldenSpire> GoldenSpires;
	int32 GoldenSpiresPanelStanding = -1;

	/** The Ascendant's Heavenly Core on this floor, or nothing. 2026-10-22. */
	TWeakObjectPtr<ACataclysmEnemyCharacter> HeavenlyCore;

	/**
	 * The Cataclysm Boss the population placed on this floor, or nothing; and whether one was placed, so the panel can
	 * tell a boss slain (its creature gone) from a floor that could place none. Issue #1324 slice 6d.
	 */
	TWeakObjectPtr<ACataclysmEnemyCharacter> CataclysmBoss;
	bool bCataclysmBossPlaced = false;

	/** Where the player stood when the Cataclysm Boss's wait was first stepped, and whether that has been noted. */
	FVector CataclysmBossWaitFrom = FVector::ZeroVector;
	bool bCataclysmBossWaitFromNoted = false;

	/** Whether this floor's Cataclysm Boss has dropped its hoard, so a second notice of its death drops none. Set false
	 *  whenever a Cataclysm Boss is noted. Issue #3037, slice S6. */
	bool bCataclysmHoardDropped = false;

	/**
	 * The floor's placed Boss, the Gatekeeper on a floor whose brief puts a boss at the exit, while it has not been paid
	 * for: its guaranteed items are dropped when it dies (`NoteDeathForTheFloorBoss`). Not the Cataclysm Boss, which has
	 * its own piece. Forgotten with the Cataclysm Boss when a floor is populated or left. Issue #3047.
	 */
	TWeakObjectPtr<ACataclysmEnemyCharacter> FloorBoss;

	/**
	 * A Rift's altars on this floor, in the order they were placed, which a rebuilt floor repeats: a save names a
	 * destroyed one by its place here (`FCataclysmSavedFloorRuleState::RiftAltarsDestroyed`). Issue #51 slice B1.
	 */
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> RiftAltarsHere;

	/**
	 * The boss the population placed on a Rift's last floor, or nothing; and whether one was placed, so the panel can
	 * tell a boss slain from a floor that could place none. Issue #51 slice B1, as the Cataclysm Boss's two above.
	 */
	TWeakObjectPtr<ACataclysmEnemyCharacter> RiftBoss;
	bool bRiftBossPlaced = false;

	/** War's siege on this floor: its weapons, who fires next, the shot under way, and how many the army had. */
	TArray<FSiegeWeaponHere> SiegeWeapons;
	FCataclysmSiegeTurn SiegeTurn;
	TWeakObjectPtr<class ACataclysmSiegeShot> SiegeShot;
	int32 SiegeArmyAtTheStart = 0;

	/** How long ago its stairs opened, or below 0 while they are shut. Not saved: after a load it is not said again. */
	float SiegeSecondsSinceOpen = -1.0f;

	/** A Hollow's seals, and the marks on their cracks. */
	TArray<FHollowSealHere> HollowSeals;
	TMap<FIntPoint, TWeakObjectPtr<ACataclysmGroundZone>> HollowMarks;

	/** One creature that rises when its mark is over. */
	struct FHollowRiser
	{
		float SecondsLeft = 0.0f;
		int32 SealIndex = INDEX_NONE;
		/** Its place in the seal's list, or INDEX_NONE for a voidling. */
		int32 Place = INDEX_NONE;
		FIntPoint Cell = FIntPoint(INDEX_NONE, INDEX_NONE);
	};
	TArray<FHollowRiser> HollowRising;

	/** Which seal the player stood on at the last beat, and how long ago the last one was shut. Neither is saved. */
	int32 HollowSealStoodOn = INDEX_NONE;
	float HollowSecondsSinceAllShut = 0.0f;

	/** Whether this floor's quest was done and paid, and where its last part fell or was lit, once known. 2026-12-23. */
	bool bQuestFloorFinished = false;
	TOptional<FVector> QuestFloorLastPartAt;

	/** Pestilent Empowerment: one beacon, and whether it has been counted, so a Horde arena's counts once. */
	struct FPlagueBeacon
	{
		TWeakObjectPtr<ACataclysmEnemyCharacter> Beacon;
		bool bCounted = false;
	};

	/** Pestilent Empowerment: this arena's beacons, the count carried from earlier floors, and the panel's last. */
	TArray<FPlagueBeacon> PlagueBeacons;
	int32 PestilentBeaconsLeftStanding = 0;
	int32 PestilentPanelStanding = -1;

	/**
	 * Portal Unleashing: one portal, the zone drawn around it, the seconds since it last sent a creature, and
	 * the creatures it sent. Issues #1820 and #41.
	 */
	struct FVoidPortal
	{
		TWeakObjectPtr<ACataclysmEnemyCharacter> Portal;
		TWeakObjectPtr<class ACataclysmGroundZone> Zone;
		float SecondsSinceLastSent = 0.0f;
		TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Sent;
	};

	/** Portal Unleashing: this arena's portals, and the creatures standing the panel last showed. */
	TArray<FVoidPortal> VoidPortals;
	int32 VoidPortalsPanelStanding = -1;

	/**
	 * Mind-Shattering Illusions: the phantasms, the clock, the slow's seconds left and what was last written on the
	 * player, and what the panel last showed. Issues #1820 and #41.
	 */
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Phantasms;
	float IllusionSecondsSinceLast = 0.0f;
	float IllusionSlowLeft = 0.0f;
	float IllusionSlowApplied = 0.0f;
	int32 IllusionPanelKey = -1;

	/**
	 * Reality Rifts: this arena's rift cells and the zones drawn there, whether the gift has been taken, the seconds
	 * the rifts rest and the gift lasts, what was last written on the player, and what the panel last showed. Issues
	 * #1820 and #41.
	 */
	TArray<FIntPoint> RealityRiftCells;
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> RealityRiftZones;
	bool bRealityGiftTaken = false;
	float RealityRiftRestLeft = 0.0f;
	float RealityGiftLeft = 0.0f;
	float RealityGiftApplied = 0.0f;
	int32 RealityRiftPanelKey = -1;

	/**
	 * Reality Rifts' hidden chamber: the floor cell of the rift that leads to it, the zones drawn at the rift's two
	 * ends, whether the rift will carry, whether the reward's roll has been made, and how many rolls and drops that
	 * was. The chamber's own cells are the floor's (`ACataclysmDungeonFloor::HiddenChamberCells`). Issues #1820 and
	 * #41.
	 *
	 * `bRealityChamberRiftArmed` IS WHAT THE RIFT HAS INSTEAD OF A REST. A carry puts the player inside the rift's
	 * other end, so it would carry them straight back on the next beat. It is disarmed by a carry and armed again on
	 * the first beat the player stands in neither end.
	 */
	FIntPoint RealityChamberRiftCell = FIntPoint(-1, -1);
	TWeakObjectPtr<class ACataclysmGroundZone> RealityChamberRiftZone;
	TWeakObjectPtr<class ACataclysmGroundZone> RealityChamberInsideZone;
	bool bRealityChamberRiftArmed = true;
	bool bRealityChamberRewardGiven = false;
	int32 RealityChamberRewardRolls = 0;
	int32 RealityChamberRewardDrops = 0;
	int32 RealityChamberRewardExtraDrops = 0;

	/** Luxury Hoarders: where the hoards lie, their guards, and how many drops the piles were laid with. */
	TArray<FVector> LuxuryHoards;
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> LuxuryHoardGuards;
	int32 LuxuryHoardDrops = 0;

	/**
	 * Insanity Bursts: the clock, the warning under way, which burst it will be (`InsanityBurstLocks`, `...Stuns` or
	 * `...Maddens`), the lock's and the madness's seconds left, the lock last written on the player, and what the panel
	 * last showed. Issues #1820 and #41.
	 */
	float InsanityBurstsSecondsSinceLast = 0.0f;
	bool bInsanityBurstsWarning = false;
	float InsanityBurstsWarningSoFar = 0.0f;
	int32 InsanityBurstsKind = 0;
	float InsanityBurstsLockLeft = 0.0f;
	float InsanityBurstsMaddenedLeft = 0.0f;
	float InsanityBurstsLockApplied = 0.0f;
	int32 InsanityBurstsPanelSecond = -1;

	/**
	 * Funereal Procession: this floor's, how many bearers this dungeon has left as the floor began, and what the panel
	 * last showed. The dead stay dead: the owner, "so the player can only claim the loot once". Issue #3025.
	 */
	TWeakObjectPtr<class ACataclysmFunerealProcession> FunerealProcession;

	/** For the procession's way and the wagon's: the cells this floor's solid things took when they had all been placed. */
	TSet<FIntPoint> CellsTakenBeforeTheWays;
	int32 ProcessionBearersLeft = 6;
	int32 ProcessionPanelKey = -1;

	/**
	 * Supply Lines: this floor's wagon, the health it began this floor with, whether it has been brought to the end of the
	 * dungeon, whether the player has been told that it is lost, the time until the walk ends for it, and what the panel last
	 * showed.
	 */
	TWeakObjectPtr<class ACataclysmSupplyWagon> SupplyWagon;
	float SupplyWagonHealth = 1.0f;
	bool bSupplyWagonDelivered = false;
	bool bSupplyWagonLossTold = false;
	FTimerHandle SupplyWagonLossTimer;
	int32 SupplyWagonPanelKey = -1;

	/** Supply Lines: which of this floor's ways the wagon takes. */
	ECataclysmWayLength SupplyWagonWay = ECataclysmWayLength::Shortest;

	/**
	 * Blood Debt: the kills paid in this dungeon, and the blessings and curse last written on the player. Issues
	 * #1820 and #41.
	 */
	int32 BloodDebtPaid = 0;
	int32 BloodDebtBlessingsApplied = 0;
	bool bBloodDebtCurseApplied = false;

	/**
	 * Quarantine Breach: the containment, the kind it holds, whether it has been broken, what it released, and the
	 * patches they left. Issues #1820 and #41.
	 */
	TWeakObjectPtr<ACataclysmEnemyCharacter> Quarantine;
	ECataclysmDungeonCreature QuarantineHeldKind = ECataclysmDungeonCreature::Imp;
	bool bQuarantineBroken = false;
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> QuarantineReleased;
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> QuarantinePatches;

	/**
	 * Infection Bloom: the bloom and where it stood, where its patches are and the zones drawn for them, its two
	 * clocks, the creatures its waves sent, whether it has been destroyed, and what the panel last showed. Issues
	 * #1820 and #41.
	 */
	TWeakObjectPtr<ACataclysmEnemyCharacter> InfectionBloom;
	FVector InfectionBloomWhere = FVector::ZeroVector;
	TArray<FVector> InfectionBloomPatchPoints;
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> InfectionBloomPatches;
	float InfectionBloomSecondsSincePatch = 0.0f;
	float InfectionBloomSecondsSinceWave = 0.0f;
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> InfectionBloomWaveCreatures;
	bool bInfectionBloomDestroyed = false;
	int32 InfectionBloomPanelPatches = -1;

	/**
	 * The Infested Hoard: the Infestation stacks the player holds, the seconds since the last drain, and what the
	 * panel last showed. Issues #1820 and #41.
	 */
	int32 InfestedHoardStacks = 0;
	float InfestedHoardSecondsSinceDrain = 0.0f;
	int32 InfestedHoardPanelStacks = -1;

	/**
	 * Abyssal Rifts: one rift, the zone drawn around it, how long it has stood, the seconds since it last sent a
	 * hunter, whether it has been killed, and the hunters it sent. Issues #1820, #41 and #2864. A KILLED RIFT KEEPS ITS
	 * PLACE IN THE LIST, so the save names each rift and each hunter's rift by the same index the rebuilt floor gives.
	 */
	struct FAbyssalRift
	{
		TWeakObjectPtr<ACataclysmEnemyCharacter> Rift;
		TWeakObjectPtr<class ACataclysmGroundZone> Zone;
		float SecondsAlive = 0.0f;
		float SecondsSinceLastSent = 0.0f;
		bool bClosed = false;
		TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Sent;
	};

	/**
	 * Abyssal Rifts: this floor's rifts, the dungeon's successes and what was last written on the player, and what the
	 * panel last showed. Issues #1820, #41 and #2864.
	 */
	TArray<FAbyssalRift> AbyssalRifts;
	int32 AbyssalRiftSuccesses = 0;
	int32 AbyssalRiftSuccessesApplied = 0;
	int32 AbyssalRiftPanelKey = -1;

	/**
	 * Swarm of Locusts: the swarm on the floor, its travel, how long since it appeared and since the last one
	 * ended, the burn's clock, the shelters' cells and zones, and what the panel last showed. Issues #1820 and #41.
	 */
	TWeakObjectPtr<class ACataclysmGroundZone> SwarmOfLocusts;
	FVector SwarmOfLocustsVelocity = FVector::ZeroVector;
	bool bSwarmOfLocustsTravelling = false;
	float SwarmOfLocustsSecondsIntoIt = 0.0f;
	float SwarmOfLocustsSecondsSinceLast = 0.0f;
	float SwarmOfLocustsSecondsSinceBurn = 0.0f;
	TArray<FIntPoint> LocustShelterCells;
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> LocustShelters;
	int32 SwarmOfLocustsPanelSecond = -1;

	/**
	 * Warzone Control Points: this arena's point cells and the zones drawn there, the seconds stood in each, which
	 * are captured, the wave clock, the creatures the waves sent, the points last written on the player, and what the
	 * panel last showed. Issues #1820 and #41.
	 */
	TArray<FIntPoint> WarzonePointCells;
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> WarzonePointZones;
	TArray<float> WarzoneSecondsHeld;
	TArray<bool> WarzoneCaptured;
	float WarzoneWaveClock = 0.0f;
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> WarzoneAttackers;
	int32 WarzonePointsApplied = 0;
	int32 WarzonePanelKey = -1;

	/** Warzone Control Points: the allied soldiers this floor's captured points brought. Issues #1820 and #41. */
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> WarzoneAllies;

	/**
	 * Raw Sewage: where this arena's river marks stand and the marks drawn there; the dungeon's stacks; whether
	 * the player stood in a river on the last beat, and for how long; the burn's clock; whether the disease tag
	 * is on the player; and what the panel last showed. Issues #1820 and #41.
	 */
	TArray<FVector> RawSewageMarkPoints;
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> RawSewageMarks;
	int32 RawSewageStacks = 0;
	bool bRawSewageInARiver = false;
	float RawSewageSecondsInARiver = 0.0f;
	float RawSewageSecondsSinceBurn = 0.0f;
	bool bRawSewageTagged = false;
	int32 RawSewagePanelStacks = -1;

	/**
	 * Demonic Guide: the guide, the tether drawn while the player is beyond its chain, the seconds counted towards the
	 * next second's drain, the damage taken last written on the player, and what the panel last showed. Issues #1820
	 * and #41; the tether and the drain since the owner's ruling of 2026-12-02.
	 */
	TWeakObjectPtr<ACataclysmEnemyCharacter> DemonicGuide;
	TWeakObjectPtr<class ACataclysmDeviceWire> DemonicGuideTether;
	float DemonicGuideSecondsBeyond = 0.0f;

	/** What the guide's log last said it was doing, so a line is written on a change and not every beat. #3005. */
	enum class EDemonicGuideLogged : uint8 { Nothing, Walking, Waiting, AtTheExit };
	EDemonicGuideLogged DemonicGuideLogged = EDemonicGuideLogged::Nothing;

	/** Where the guide stood at its last progress line, and how long since it; and the last line written. */
	FVector DemonicGuideProgressFrom = FVector::ZeroVector;
	float DemonicGuideSecondsSinceProgress = 0.0f;
	FString LastDemonicGuideLogLine;

	/** Writes one line of the guide's log and keeps it for `LastDemonicGuideLine`. */
	void LogDemonicGuide(const FString& Line);
	float DemonicGuideApplied = 0.0f;
	int32 DemonicGuidePanelKey = -1;

	/**
	 * Demonic Guide: the yellow footprints the guide leaves, one actor holding a fixed pool of prints, made with the
	 * guide and destroyed with it. Issue #2862. Stepped by `StepDemonicGuide`.
	 */
	TWeakObjectPtr<class ACataclysmGuideFootprints> DemonicGuideFootprints;

	/**
	 * The Plaguebearer, its stacks, and the floor they belong to. Issues #1820 and #41. THE FLOOR NUMBER IS WHAT STARTS
	 * THEM AGAIN, so the reset does not depend on which of the floor's resets runs first.
	 */
	TWeakObjectPtr<ACataclysmEnemyCharacter> Plaguebearer;
	int32 PlaguebearerStacks = 0;
	float PlaguebearerSecondsSinceStack = 0.0f;
	int32 PlaguebearerFloor = -1;
	bool bPlaguebearerChosen = false;
	bool bPlaguebearerFallen = false;
	int32 PlaguebearerPanelKey = -1;

	/**
	 * The groups the floor's populations were placed in, counted up and never reset, so a Horde arena's later wave never
	 * reuses an earlier wave's number while that wave's creatures still stand. And the population now arriving: the first
	 * number it was given and each of its groups' middle cells. Issues #1820 and #41, for Morale Break.
	 */
	int32 PackGroupsPlaced = 0;
	int32 ArrivingPackGroupBase = 0;
	TArray<FIntPoint> ArrivingPackSites;

	/** Morale Break: one group with a leader, and what has happened to it. Issues #1820 and #41. */
	struct FMoraleBreakGroup
	{
		int32 Group = INDEX_NONE;
		FIntPoint Middle = FIntPoint(-1, -1);
		TWeakObjectPtr<ACataclysmEnemyCharacter> Leader;
		bool bLeaderRallies = false;
		bool bFallen = false;
		float SecondsSinceFall = 0.0f;
		TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Panicked;
		bool bFlightOver = false;
		/** Each escaped creature's kind and rung. */
		TArray<TPair<ECataclysmDungeonCreature, int32>> Escaped;
		float SecondsAway = 0.0f;
		bool bReturned = false;
	};

	/**
	 * Morale Break's groups, and the floor they belong to. THE FLOOR NUMBER IS WHAT STARTS THEM AGAIN, so the reset does
	 * not depend on which of the floor's resets runs first, and the escaped are forgotten on leaving the floor.
	 */
	TArray<FMoraleBreakGroup> MoraleBreakGroups;
	int32 MoraleBreakFloor = -1;
	int32 MoraleBreakPanelKey = -1;

	/**
	 * Famished Beasts: the drops eaten on the floor, the floor they belong to, and the maximum health this rule has added
	 * to each eater that is not a Carrion feeder, as Soul Harvest keeps what its souls added. THE FLOOR NUMBER STARTS
	 * THEM AGAIN. Issue #41.
	 */
	int32 FamishedBeastsDropsEaten = 0;
	int32 FamishedBeastsFloor = -1;
	TMap<TWeakObjectPtr<ACataclysmEnemyCharacter>, float> FamishedBeastsHealthAdded;

	/** Infested Veins: one vein's cell, the vein, its zone, and the seconds since it was destroyed (-1 alive). */
	struct FInfestedVein
	{
		FIntPoint Cell = FIntPoint(-1, -1);
		TWeakObjectPtr<ACataclysmEnemyCharacter> Vein;
		TWeakObjectPtr<class ACataclysmGroundZone> Zone;
		float SecondsSinceDestroyed = -1.0f;
	};

	/** Infested Veins: this arena's veins, its destroyed count, whether the guardians came, the burn clock. */
	TArray<FInfestedVein> InfestedVeins;
	int32 InfestedVeinsDestroyed = 0;
	bool bInfestedVeinsGuardiansCame = false;
	float InfestedVeinsSecondsSinceBurn = 0.0f;
	int32 InfestedVeinsPanelStanding = -1;
	int32 InfestedVeinsPanelDestroyed = -1;

	/**
	 * Carrion Feast: the carcasses and the seconds each has lain (below zero once burned), the feeders and the
	 * maximum health each had when it came, the carcasses eaten on this floor, and what the panel last showed.
	 * Issues #1820 and #41.
	 */
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> CarrionCarcasses;
	TArray<float> CarrionCarcassSeconds;
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> CarrionFeeders;
	TArray<float> CarrionFeederOwnMaxHealth;
	int32 CarrionFeastStacks = 0;
	int32 CarrionFeastPanelKey = -1;

	/** Every floor: seconds since it was placed, and when it was first found cleared (-1 not yet). */
	float FloorSecondsSincePlaced = 0.0f;
	float FloorClearedSeconds = -1.0f;

	/** The combat summary's counts this floor or wave: see `CombatSummaryGapSeconds`. -1 for no moment yet. */
	double CombatLandedByPlayer = 0.0;
	double CombatLandedByMinions = 0.0;
	double CombatBlowsToHealth = 0.0;
	double CombatHealthLost = 0.0;
	float CombatSeconds = 0.0f;
	float LastCombatMoment = -1.0f;
	void ForgetTheCombatSummary();

	/**
	 * What the rules have written on one creature's all-resistance: its own base, what was last written in its
	 * place, and each rule's points and multiplier under the rule's own key. See `SetRuleResistance`.
	 */
	struct FRuleResistance
	{
		float Own = 0.0f;
		float Applied = 0.0f;
		TMap<FName, float> AddedBySource;
		TMap<FName, float> MultipliedBySource;
	};

	/** Every creature a rule has written a resistance on this floor or wave. */
	TMap<TWeakObjectPtr<ACataclysmEnemyCharacter>, FRuleResistance> RuleResistances;

	/** Trial of Endurance: its clock, how it ended, and what the panel last said. */
	float TrialSeconds = 0.0f;
	bool bTrialClearedInTime = false;
	bool bTrialRanOut = false;
	int32 TrialPanelLiving = -1;

	/** Obsidian Sarcophagi: one coffin, the zone drawn around it, the paid deaths beside it, and its lord. */
	struct FSarcophagus
	{
		TWeakObjectPtr<ACataclysmEnemyCharacter> Coffin;
		TWeakObjectPtr<class ACataclysmGroundZone> Zone;
		int32 Deaths = 0;
		bool bLordCame = false;
	};

	/** Obsidian Sarcophagi: this arena's coffins. */
	TArray<FSarcophagus> Sarcophagi;

	/**
	 * The voidlings: those a rule raised that stand, how many cling to the player and how many were last put on the
	 * character, the cells and zones of the lights placed for them, and what the panel last showed. Named for Void
	 * Parasite, the only thing that made any until step 5b of the Void plan. Issues #1820 and #41.
	 */
	TSet<TWeakObjectPtr<ACataclysmEnemyCharacter>> Voidlings;
	int32 VoidParasiteStacks = 0;
	int32 VoidParasiteStacksApplied = 0;
	TArray<FIntPoint> VoidlingLightCells;
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> VoidlingLights;
	int32 VoidParasitePanelStacks = -1;

	/**
	 * Grim Totems: the totems and the zones drawn under them, the Elite creatures embracing brought, an embrace's
	 * seconds left and what was last written on the player, and what the panel last showed. Issues #1820 and #41.
	 */
	TArray<TWeakObjectPtr<class ACataclysmFloorObject>> GrimTotems;
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> GrimTotemZones;
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> GrimTotemElites;
	float GrimEmbraceLeft = 0.0f;
	float GrimEmbraceApplied = 0.0f;
	int32 GrimTotemsPanelKey = -1;

	/**
	 * Battlefield Relics: the relics standing and each one's kind, the spirits activating brought, each kind's seconds
	 * left and what was last written on the player, and what the panel last showed. Issues #1820 and #41.
	 */
	TArray<TWeakObjectPtr<class ACataclysmFloorObject>> BattlefieldRelics;
	TArray<int32> BattlefieldRelicKinds;
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> RelicSpirits;
	float RelicFuryLeft = 0.0f;
	float RelicHasteLeft = 0.0f;
	float RelicBulwarkLeft = 0.0f;
	float RelicFuryApplied = 0.0f;
	float RelicHasteApplied = 0.0f;
	float RelicBulwarkApplied = 0.0f;
	int32 BattlefieldRelicsPanelKey = -1;

	/** Pandora's Box: one opened box's waves, where they come from, how many have come, and the wave standing. */
	struct FPandorasBoxWaves
	{
		FVector At = FVector::ZeroVector;
		int32 Came = 0;
		TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Standing;
	};

	/**
	 * Pandora's Box: the boxes standing, each box's seed for its reward, the waves under way, the drops the last reward
	 * gave, and what the panel last showed. Issues #1820 and #41.
	 */
	TArray<TWeakObjectPtr<class ACataclysmFloorObject>> PandorasBoxes;
	TArray<int32> PandorasBoxSeeds;
	TArray<FPandorasBoxWaves> PandorasBoxWaves;
	int32 PandorasBoxRewardDrops = 0;
	int32 PandorasBoxPanelKey = -1;

	/**
	 * Carrion Feast's purification altar: the altar standing, whether it was consecrated and where, and the zone drawn
	 * there. Issues #1820 and #41.
	 */
	TWeakObjectPtr<class ACataclysmFloorObject> PurificationAltar;
	bool bAltarConsecrated = false;
	FVector AltarAt = FVector::ZeroVector;
	TWeakObjectPtr<class ACataclysmGroundZone> AltarZone;

	/**
	 * Infernal Beacons: the beacons standing, the stacks activated in this dungeon, what was last written on the player,
	 * and what the panel last showed. Issues #1820 and #41. THE STACKS ARE THE DUNGEON'S, cleared on leaving it.
	 */
	TArray<TWeakObjectPtr<class ACataclysmFloorObject>> InfernalBeacons;
	int32 InfernalBeaconStacks = 0;
	int32 InfernalBeaconStacksApplied = 0;
	int32 InfernalBeaconsPanelKey = -1;

	/**
	 * War Banner: the banner to be planted, whether it is planted and where, the seconds held and since the last wave,
	 * whether it is held, the zone, the creatures its waves brought, what was last written on the player, and what the
	 * panel last showed. Issues #1820 and #41.
	 */
	TWeakObjectPtr<class ACataclysmFloorObject> WarBanner;
	bool bWarBannerPlanted = false;
	FVector WarBannerAt = FVector::ZeroVector;
	float WarBannerHeldSeconds = 0.0f;
	float WarBannerSecondsSinceWave = 0.0f;
	bool bWarBannerHeld = false;
	TWeakObjectPtr<class ACataclysmGroundZone> WarBannerZone;
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> BannerAssailants;
	float WarBannerDamageApplied = 0.0f;
	float WarBannerResistanceApplied = 0.0f;
	int32 WarBannerPanelKey = -1;

	/**
	 * Forced Tithes: this floor's altar; whether one was placed, and whether its tithe was paid or refused; whether
	 * angels are owed at the next beat for an altar left unpaid; the angels brought; and what the panel last showed.
	 * Issues #1820 and #41.
	 */
	TWeakObjectPtr<class ACataclysmFloorObject> TitheAltar;
	bool bTitheAltarPlaced = false;
	bool bTithePaid = false;
	bool bTitheRefused = false;
	bool bTitheAngelsDue = false;
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> TitheAngels;
	int32 TithePanelKey = -1;

	/**
	 * Pact of Temptation: this floor's altar and what it offers, and the last floor's offer; the buff of the pact taken
	 * on the floor before, for this floor, and the one taken on this floor, for the next; how many of each pact the
	 * dungeon has taken, and in all; what was last written on the player, and whether it was written since the last
	 * floor change replaced the player's floor modifiers; and what the panel last showed. Issues #1820 and #41.
	 */
	TWeakObjectPtr<class ACataclysmFloorObject> PactAltar;
	TArray<int32> PactOffered;
	TArray<int32> PactLastOffered;
	int32 PactBuffNow = INDEX_NONE;
	int32 PactBuffNext = INDEX_NONE;
	TArray<int32> PactCurseCounts = {0, 0, 0, 0, 0};
	int32 PactsTaken = 0;
	int32 PactBuffApplied = INDEX_NONE;
	TArray<int32> PactCursesApplied = {0, 0, 0, 0, 0};
	bool bPactWritten = false;
	int32 PactPanelKey = -1;

	/**
	 * Blood Price: the bleed stacks this dungeon has left, the clock to the next second's bleed, whether the player
	 * carries the bleed keyword, and what the panel last showed. The dungeon's, cleared on leaving it. Issues #1820, #41.
	 */
	int32 BloodPriceStacks = 0;

	/**
	 * Phylactery: the percent off the player's three maxima since its revival in this dungeon, nought before it; above
	 * nought also means the dungeon's one revival is spent. Kept from the stat at the revival. The dungeon's, cleared on
	 * leaving it, and saved with the walk.
	 */
	float PhylacteryMaximumsLessPercent = 0.0f;
	float BloodPriceSecondsSinceBleed = 0.0f;
	bool bBloodPriceTagged = false;
	int32 BloodPricePanelStacks = -1;

	/**
	 * Nothing Is Forgotten: what the void holds, the boss it fed, and what it added to that
	 * boss. The dungeon's, not the floor's: emptied when the player leaves the dungeon.
	 */
	float NothingIsForgottenHealth = 0.0f;
	float NothingIsForgottenDamage = 0.0f;
	TWeakObjectPtr<ACataclysmEnemyCharacter> NothingIsForgottenBoss;
	float NothingIsForgottenHealthGiven = 0.0f;
	float NothingIsForgottenDamageGiven = 0.0f;

	/**
	 * The starvation curse: the stacks of each kind the dungeon has added, and what is on the
	 * character. Two numbers per kind for the reason `WastingSicknessStacks` has two.
	 */
	int32 StarvationCurseMovementStacks = 0;
	int32 StarvationCurseHealthStacks = 0;
	int32 StarvationCurseMovementApplied = 0;
	int32 StarvationCurseHealthApplied = 0;

	/**
	 * Judgment Zones: the ground standing now, the clock that lays more, and what the
	 * player has taken from it. Issues #1820 and #41.
	 *
	 * ALL OF IT IS THE FLOOR'S AND GOES AT THE STAIRS, unlike the records above. A zone is
	 * an actor on this floor and a trigger is something that happened on this floor; there
	 * is nothing here a creature carries with it.
	 *
	 * `JudgmentZonesStandingIn` IS WHAT MAKES LEAVING RESET THE RAMP. The ramp is per
	 * zone, so stepping from one zone straight into another starts again -- which is what
	 * "standing inside ramps" means, and is why the zone is remembered rather than just a
	 * yes or no.
	 *
	 * `JudgmentZonesSecondsInside` CARRIES THE REMAINDER BETWEEN BEATS. The beat is a
	 * quarter-second and the ramp is per second, so four beats make one tick.
	 */
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> JudgmentZones;
	float JudgmentZonesSecondsSinceLastZone = 0.0f;
	TWeakObjectPtr<class ACataclysmGroundZone> JudgmentZonesStandingIn;
	float JudgmentZonesSecondsInside = 0.0f;
	int32 JudgmentZonesTicksInThisZone = 0;
	int32 JudgmentZonesTriggers = 0;

	/**
	 * March of Progress: which creature is this floor's Commander, whether one has been
	 * chosen, whether the player has killed it, how many the player has killed in this
	 * run, and how much armour is standing on the player for them.
	 * Issues #1820 and #41.
	 *
	 * THE COUNT IS THE ONLY FIELD HERE THAT OUTLIVES THE FLOOR, and it is the one the row
	 * asks to outlive it: the armour is paid "in each level" and nothing in the row takes
	 * it back. `LeaveEmpireDungeon` clears it, which is where a run ends.
	 *
	 * `bMarchOfProgressCommanderSlain` MEANS THIS FLOOR'S COMMANDER HAS DIED, WHOEVER
	 * KILLED IT -- not that the player was paid for it. A Horde dungeon's next wave
	 * arrives in the same arena and calls the chooser again, and the weak pointer alone
	 * cannot answer whether this floor has already had its Commander: a creature that
	 * died and one destroyed for any other reason both leave it invalid, and a creature
	 * that has died but whose body is still standing leaves it VALID. The chooser returns
	 * early on either the living pointer or this flag.
	 *
	 * BOTH ARE FORGOTTEN IN `PopulateFloor` AND NOT IN `ApplyFloorRulesToPlayer`, AND
	 * THAT ORDER IS LOAD-BEARING. `GoToFloor` populates the floor and applies the floor
	 * rules afterwards, so clearing them in the applier would wipe the Commander the
	 * population pass had just chosen and every floor would have none.
	 *
	 * `MarchOfProgressArmourApplied` IS WHAT IS ON THE CHARACTER, NOT WHAT IS OWED.
	 * `ApplyFloorRulesToPlayer` replaces the floor's modifiers wholesale on a floor
	 * change, which takes the armour off, so that function sets this back to nothing and
	 * the next beat notices the difference and puts the armour back. Issue #41's slice 2
	 * built that shape for The Nihil's Embrace and its comment there says the same.
	 */
	TWeakObjectPtr<ACataclysmEnemyCharacter> MarchOfProgressCommander;
	bool bMarchOfProgressCommanderSlain = false;
	int32 MarchOfProgressCommandersKilled = 0;
	float MarchOfProgressArmourApplied = 0.0f;

	/**
	 * Commander's Aura: how many creatures on this floor commanded on the last beat.
	 * Issues #1820 and #41.
	 *
	 * FOR THE FLOOR PANEL AND NOTHING ELSE. The rule itself needs no memory between
	 * beats: it re-applies the buff every beat and the buff expires on its own, so this
	 * count is written for the player to read rather than for the rule to act on.
	 *
	 * NOT THE SAME AS ANYTHING MARCH OF PROGRESS HOLDS, DESPITE THE WORD. That rule's
	 * `MarchOfProgressCommander` is the ONE creature the player is asked to hunt; this is
	 * how many creatures are buffing their neighbours. A floor can carry both rows, so
	 * every identifier on either side names its own rule.
	 */
	int32 CommandersAuraCommanders = 0;

	/**
	 * Grant the Commander buff to a creature unless this beat has already done so. Issue #3032, the frame rate: with many
	 * commanders on a floor each creature's buff was renewed once for every commander near it, four times a second.
	 *
	 * WHAT THE CREATURE GETS IS THE SAME. The buff is one effect that a renewal lengthens to its full time and never
	 * stacks, so a second renewal in the same beat finds the full time already there. Nor does it matter who gives it:
	 * `UCataclysmSkillEffects::SecondsLaidOn` asks the giver only when the creature is its enemy.
	 */
	void RenewTheCommanderBuffOnce(TSet<const AActor*>& Renewed, AActor* Giver, AActor* Creature,
								   const FGameplayTag& Empowered, float Seconds);

	/** How many times `RenewTheCommanderBuffOnce` has granted, for `TimesTheCommanderBuffWasRenewed`. */
	int32 CommanderBuffRenewals = 0;

	/**
	 * Anti-Magic Zones: the zones standing now, the clock that lays more, and the spell
	 * lock this rule last put on the player. Issues #1820 and #41.
	 *
	 * ALL OF IT IS THE FLOOR'S AND GOES AT THE STAIRS, in Singularity Wells' shape. A
	 * zone is an actor on this floor, and the floor change's own apply has already taken
	 * the lock off the character.
	 *
	 * NO TEST CAN SEE THE RESET OF `AntiMagicZonesLockApplied`, AND THAT WAS MEASURED BY
	 * READING, NOT ASSUMED. A stale value would be corrected on the first beat after the
	 * stairs: no zone can stand on a new floor for its first eight seconds, so the player
	 * is outside every zone on that beat, the lock wanted is nothing, and it differs from
	 * the stale one, so the apply runs. The reset is kept so the field never holds a
	 * figure that is not on the character, which is what every field beside it means.
	 */
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> AntiMagicZones;
	float AntiMagicZonesSecondsSinceLastZone = 0.0f;
	float AntiMagicZonesLockApplied = 0.0f;

	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> FungalOvergrowthBoostMushrooms;
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> FungalOvergrowthSlowMushrooms;
	float FungalOvergrowthSpeedMoreApplied = 0.0f;
	float FungalOvergrowthSpeedLessApplied = 0.0f;

	/**
	 * The arriving wave's creatures that are not on the floor yet, in the order
	 * the population pass placed them, so the first placed is the first to
	 * arrive. Issue #1544; see `WaveCreaturesPerFrame`.
	 *
	 * PLAIN DATA, NOT A `UPROPERTY`, for the reason `FloorBrief` gives: a
	 * placement holds no object, and Unreal's header tool refuses a `UPROPERTY`
	 * of an unreflected struct.
	 */
	TArray<FCataclysmEnemyPlacement> WaveStillToArrive;

	/** The whole arriving wave as decided, in order (`WaveAsPopulatedNow`). Plain data for the same reason. */
	TArray<FCataclysmEnemyPlacement> WaveAsPopulated;

	/**
	 * How many of the arriving wave's creatures have been tried, so each draws its rarity rung from its own place in
	 * the population pass's list however many frames the wave takes to arrive. Issue #2490. Nought when a wave is
	 * decided and when the floor is cleared away.
	 */
	int32 WavePlacementsTried = 0;

	/**
	 * The engine frame (`GFrameCounter`) in which `PopulateFloor` last put a wave's first creatures down, or the largest
	 * number when none is waiting to be honoured. Issue #1554: play starts with `StartPlay` putting the first wave's
	 * first `WaveCreaturesPerFrame` down, and the first `Tick` falls in the same engine frame and put down as many
	 * again. `Tick` passes over its arriving call once in that frame and forgets the number, so a frame puts down one
	 * frame's share. A later wave begins inside `Tick`, after that frame's arriving call, so it is not affected.
	 */
	uint64 WaveBeganOnFrame = MAX_uint64;

	/**
	 * The stream a creature the floor itself is placing draws its rarity rung from, while it is being placed; null
	 * otherwise, which is every creature made during play. Issue #2490. Set around `SpawnPlacedCreature` by
	 * `RarityStreamForPlacement` at the two places the floor's population is put down, and read by
	 * `ApplyDesignedStats`.
	 */
	const FRandomStream* RarityStreamNow = nullptr;

	/**
	 * The rarity stream of the floor's `Index`th placement: the floor plan's seed mixed with the index, as the floor's
	 * other seeded draws are. Issue #2490.
	 */
	FRandomStream RarityStreamForPlacement(int32 Index) const;

	/** Mixed with the floor plan's seed and a placement's index for its rarity rung. The letters "rr". Issue #2490. */
	static constexpr int32 RarityFromTheFloorSalt = 0x72720000;

	/**
	 * The seed a creature the floor itself is placing draws its enemy modifiers from, while it is being placed;
	 * nought otherwise, which is every creature made during play and draws from its identity and the clock. Issue
	 * #2669, ruled 2026-11-01. Set beside `RarityStreamNow`, at the same two places, and read by `ApplyDesignedStats`.
	 */
	int32 ModifierSeedNow = 0;

public:
	/** Mixed with the floor plan's seed and a placement's index for its enemy modifiers. The letters "mm". #2669. */
	static constexpr int32 ModifiersFromTheFloorSalt = 0x6D6D0000;

	/** The same for the modifiers the dark floor's raised rung adds. The letters "md". #2669, ruled 2026-11-01. */
	static constexpr int32 DarkFloorModifiersSalt = 0x6D640000;

	/**
	 * The same for the modifiers a bearer raised at a floor's start adds, by its place in `FloorEnemies`: the
	 * Plaguebearer, Soul Chains' and Infernal Seals' bearers. The letters "mb". `DrawABearersNewModifiers`, 2026-12-17.
	 */
	static constexpr int32 RaisedBearerModifiersSalt = 0x6D620000;

	/**
	 * The floor's modifier seed for its `Index`th placement under `Salt`: the floor plan's seed mixed with both.
	 *
	 * NEVER NOUGHT. `DrawModifiersForRarity` reads nought as "no floor seed" and goes to the clock, so a mix that
	 * comes out nought is given 1 instead: otherwise one placement in four billion would draw from the clock and the
	 * same seed would not always build the same floor (ruled). Nought with no floor, which no caller reaches.
	 */
	int32 ModifierSeedForPlacement(int32 Index, int32 Salt) const;

	/**
	 * THE TWO PLACEMENT SEEDS OF A FLOOR OF PLAN SEED `FloorSeed`, pure, so `Cataclysm.Seeding.` measures what a floor
	 * draws without building one. `RarityStreamForPlacement` and `ModifierSeedForPlacement` are these with the current
	 * floor's seed. Through `CataclysmSeedMix::Mix` since issue #2749's placement seeding slice: until it the seeds were
	 * `FloorSeed ^ (Salt + Index)` with salts whose low 16 bits are nought, a fixed distance apart, which put every
	 * Elite's first modifier on a floor in a band of a few adjacent rows. Neither is ever nought.
	 */
	static int32 RaritySeedForPlacementOn(int32 FloorSeed, int32 Index);
	static int32 ModifierSeedForPlacementOn(int32 FloorSeed, int32 Index, int32 Salt);

	/**
	 * How many creatures the dark floor's build has raised to a rung that added modifiers, since the game mode was
	 * made. A raise that adds none draws nothing, so only these can show where the added draw comes from. A test
	 * reads it.
	 */
	int32 DarkFloorRaisesThatDrewSoFar() const { return DarkFloorRaisesThatDrew; }

private:
	int32 DarkFloorRaisesThatDrew = 0;

	/**
	 * What the arriving wave's creatures notice from, as a multiple of their own
	 * distance, taken when the wave began arriving.
	 *
	 * TAKEN THEN AND NOT READ OFF `FloorBrief` LATER, because the brief belongs
	 * to the floor being stood on, and a new floor's brief is written before its
	 * creatures are put down. A wave still arriving when the next one is brought
	 * in finishes with the figure it began with.
	 */
	float ArrivingSightRadiusMultiplier = 1.0f;

	/** Whether `PopulateFloor` is putting down the floor's own creatures, which face the entrance. One that arrives while
	 *  the floor is played faces the player instead (`SpawnPlacedCreature`). */
	bool bFillingTheFloor = false;

	/** The way to the nearest player within `WithinCm` of `From`, level, or `Otherwise` with none there. For a creature that
	 *  is raised or sent during a fight, which would otherwise not see the player: issue #3188. */
	FRotator FacingAPlayerWithin(const FVector& From, float WithinCm, const FRotator& Otherwise) const;

	/**
	 * Puts up to `WaveCreaturesPerFrame` more of the arriving wave on the floor,
	 * and returns how many it put down.
	 *
	 * CALLED FROM `Tick` EVERY FRAME, and from `PopulateFloor` in the frame a
	 * wave begins, so a wave's first creatures appear in the frame it arrives.
	 *
	 * ALWAYS SHORTENS THE QUEUE, or empties it when there is no floor to put
	 * anything on, so a loop that calls it until nothing is left always ends.
	 *
	 * PRIVATE ON PURPOSE. A test drives `Tick`, which is what drives this in
	 * play; a test that called this directly would prove the spawning and not
	 * that anything in the game ever does it.
	 */
	int32 ContinueTheWaveArriving(bool bReleaseEverything = false);

	/**
	 * Issue #2992's groups: whether the next group may be released now (the first always may), and the state it reads.
	 * `bReleaseEverything` releases what is left at once, for the loop in `GoToFloor` that finishes a wave before the
	 * next begins, which must end.
	 */
	bool MayReleaseTheNextWaveGroup() const;
	int32 WaveGroupSizeNow = 0;
	int32 WaveGroupsReleasedCount = 0;
	int32 WaveReleasedNotPlaced = 0;
	float SecondsSinceWaveGroup = 0.0f;

	/**
	 * Spawns one placed creature on the current floor and gives it everything
	 * the floor decides about it: its designed numbers, its rarity, its standing
	 * height and what it notices from. Null when it could not be spawned.
	 *
	 * ONE FUNCTION FOR BOTH WAYS A CREATURE ARRIVES -- all of an ordinary floor
	 * at once, and a wave a few at a time -- so the two cannot drift apart.
	 *
	 * `FixedRung` PUTS IT ON A RUNG RATHER THAN DRAWING ONE. Celestial Divine Resurgence
	 * passes it to bring each creature back at the rung it died at, Necrotic Bloom to raise
	 * Commons, and Morale Break to bring the escaped back at their own rungs with Common
	 * reinforcements. Royal Guard, Demon Prince and Epidemic's Plague Lord pass their summon's
	 * rung, so it is BUILT from that rung's score on the floor rather than from a drawn rung's
	 * and then raised: the owner, 2026-12-17, "Raise them at their own rarities strength".
	 * Other rules pass one too; this list is not all of them. It is passed down to `ApplyDesignedStats` so the rung is set BEFORE the
	 * creature's modifiers are drawn: setting it afterwards would leave the modifiers
	 * of whatever rung was drawn first, because drawing only ever adds. Issues #1820
	 * and #41. Left at `RollTheRarity`, every other caller's behaviour is unchanged.
	 *
	 * ON THE DARK FLOOR OF THOSE IN THE DARK IT IS THEN RAISED TO HERALD (`RaiseForTheDarkFloor`), whoever placed it and
	 * at whatever rung, unless `bOnThePlayersSide`: Demonic Guide's guide and a Warzone's allies pass that.
	 *
	 * `InItsPlace` IS THE CLASS THAT COMES INSTEAD of the placement's own, with that one's designed figures: Cryptquake's
	 * skeletons, which no floor's population holds.
	 */
	ACataclysmEnemyCharacter* SpawnPlacedCreature(
		const FCataclysmEnemyPlacement& Placement, float SightRadiusMultiplier,
		int32 FixedRung = -1, bool bOnThePlayersSide = false, TSubclassOf<ACataclysmEnemyCharacter> InItsPlace = nullptr);

	// ----------------------------------------------------------------------
	// Reaching the empire from a dungeon, issue #1092
	// ----------------------------------------------------------------------

	/**
	 * The run in progress, or null.
	 *
	 * IT NEVER STARTS ONE. A player pressing Play in `L_Dungeon` to look at a
	 * floor is not beginning a campaign, and a run started here would be one
	 * nothing else in the game knows about.
	 */
	class UCataclysmEmpireRun* EmpireRun() const;

	/** The dungeon `EmpireDungeonId` names, or null when none is bound. */
	const struct FCataclysmDungeon* BoundDungeon() const;

	/**
	 * One floor's worth of empire time passes, if there is an empire.
	 *
	 * ONE PLACE, so that what a floor costs is written down once. Nothing else
	 * in the game moves the day except the console commands, and
	 * `tools/tests/test_game_readme_is_true.py` is what holds that claim to
	 * whatever `game/README.md` says.
	 *
	 * ALWAYS WHOLE DAYS, AND SOMETIMES NONE. A floor costs one day by default,
	 * and the empire tree shortens a dungeon's walk WITHOUT lowering its floor
	 * count -- a ten floor dungeon may cost five days, so every other floor is
	 * charged a day and the rest none. `UCataclysmEmpireRun::WalkDaysForFloor`
	 * spreads the days, since the owner's rule of 2026-12-21; until then each
	 * floor cost the same part of a day.
	 *
	 * A WHOLE DAY WHEN NO DUNGEON IS BOUND, which is what pressing Play gives
	 * you: a sandbox descent has no empire dungeon to take a rate from.
	 *
	 * OWED AND NOT RUN WHEN ONE IS BOUND, since 2026-10-24: nothing resolves
	 * until the player leaves, and `LeaveEmpireDungeon` runs the days owed.
	 */
	void SpendFloorTimeInTheEmpire();

	/** See `SetEmpireRunForTests`. Null in a running game, always. */
	UPROPERTY(Transient)
	TObjectPtr<class UCataclysmEmpireRun> EmpireRunForTests;

	/** See `SetWildMagicSkillTableForTests`. Null in a running game, always. */
	UPROPERTY(Transient)
	TObjectPtr<const UDataTable> WildMagicSkillTableForTests;
};
