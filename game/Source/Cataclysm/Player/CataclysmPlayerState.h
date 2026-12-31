// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "AbilitySystemInterface.h"
#include "Character/CataclysmCharacterCreation.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmClassStats.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Items/CataclysmMerchant.h"
#include "CataclysmPlayerState.generated.h"

class UDataTable;
struct FCataclysmAutoLootTally;
class UCataclysmAbilitySystemComponent;
class UCataclysmVitalAttributeSet;
class UCataclysmPrimaryAttributeSet;
class UCataclysmCombatAttributeSet;
class UCataclysmResistanceAttributeSet;
class UCataclysmClassResourceAttributeSet;

/**
 * Owns the player's ability system component and attribute sets.
 *
 * WHY THE PLAYER STATE AND NOT THE PAWN.
 *
 * The design has the player die and respawn at the capital, at a cost of 5 to 15
 * days depending on difficulty. Death is a routine, repeated event, not the end
 * of a session. A pawn is destroyed on death; the player state is not.
 *
 * Putting the ability system on the pawn would mean every death destroyed the
 * player's attributes, active effects, cooldowns and granted abilities, and all
 * of it would have to be saved and restored by hand. On the player state, it
 * simply survives.
 *
 * Enemies do the opposite and own their component on the pawn, because an enemy
 * that dies is gone.
 */
UCLASS()
class CATACLYSM_API ACataclysmPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ACataclysmPlayerState();

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	//~ End IAbilitySystemInterface

	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UCataclysmAbilitySystemComponent* GetCataclysmAbilitySystemComponent() const { return AbilitySystemComponent; }

	const UCataclysmVitalAttributeSet* GetVitalAttributes() const { return VitalAttributes; }
	const UCataclysmPrimaryAttributeSet* GetPrimaryAttributes() const { return PrimaryAttributes; }
	const UCataclysmCombatAttributeSet* GetCombatAttributes() const { return CombatAttributes; }
	const UCataclysmResistanceAttributeSet* GetResistanceAttributes() const { return ResistanceAttributes; }
	const UCataclysmClassResourceAttributeSet* GetClassResourceAttributes() const { return ClassResourceAttributes; }

	/**
	 * The attribute points this character has spent.
	 *
	 * HERE FOR THE SAME REASON THE ATTRIBUTE SETS ARE. A pawn is destroyed on
	 * death and the player state is not, and an allocation a player lost every
	 * time they died would be worse than no allocation at all.
	 *
	 * ONE PER LEVEL IS THE WHOLE SUPPLY TO SPEND. `docs/Cataclysm_GDD_v2.md` says
	 * "Players gain 1 attribute point per level" and names the Maw as a second
	 * source; what it eats goes into an attribute by itself and is kept apart, in
	 * `EatenAttributePoints`. Issue #50.
	 */
	const FCataclysmAttributePoints& GetSpentAttributePoints() const { return SpentAttributePoints; }

	/** The points that gear eaten by The Maw gave, for ever. They count only while it is the class for Void. */
	const FCataclysmAttributePoints& GetEatenAttributePoints() const { return EatenAttributePoints; }

	/** What the character's attributes are worked out from: the points spent, and those eaten while they count. */
	FCataclysmAttributePoints AttributePointsThatCount() const;

	/** A piece of gear was eaten: its points, the line on screen, the stats worked out again, and the save. */
	void EatAttributePoints(const FString& Attribute, int32 Count, const FString& PieceName);

	/** What the screen says of the pieces eaten in the last `UCataclysmMawGear::LineSeconds`. */
	FString GearEatenLineAt(float WorldSeconds) const;

	/** Auto-Loot took these pieces: added to its line while that stands, and a new line otherwise (2026-12-30). */
	void NoteAutoLoot(const FCataclysmAutoLootTally& Taken);

	/** What the screen says of them until `FCataclysmAutoLoot::LineSeconds` after the last. */
	FString AutoLootLineAt(float WorldSeconds) const;

	/** How many a character may spend altogether. Its level. */
	int32 AttributePointsAvailable() const;

	/** How many of those are not spent yet. */
	int32 AttributePointsUnspent() const;

	/**
	 * Spend into one attribute, named as `game/Data/Attributes.csv` names it.
	 *
	 * REFUSED RATHER THAN CLAMPED when the character does not have that many,
	 * and `OutReason` says which refusal it was. Clamping would let "spend 40"
	 * quietly become "spend 3" and still read as success.
	 */
	bool SpendAttributePoints(const FString& Attribute, int32 Count, FString& OutReason);

	/**
	 * Return every spent point, so they can be spent again, FOR NOTHING: what `Cataclysm.ResetAttributePoints` calls.
	 * A player's own respec costs days of the run and is `FCataclysmBuildRespec::Respec`'s.
	 */
	void ResetAttributePoints();

	/**
	 * Take every spent attribute point back and work the stat line out again, SAYING NOTHING AND SAVING NOTHING. The
	 * half `ResetAttributePoints` and the respec that costs days share: that one must pass its days before a save is
	 * raised, or a crash could keep the points and not the days.
	 *
	 * @return how many points came back
	 */
	int32 GiveBackAttributePoints();

	// ----------------------------------------------------------------------
	// Level and experience
	// ----------------------------------------------------------------------

	/**
	 * The character's level, 1 to 100.
	 *
	 * WHY IT IS HERE AND NOT ON THE PAWN, which is the reason the ability system
	 * and the spent attribute points are here: a pawn is destroyed on death and
	 * the player state is not, and a level lost on every death would be worse
	 * than no levelling at all.
	 *
	 * FALLS BACK TO `Cataclysm.PlayerLevel` UNTIL A LEVEL HAS BEEN DECIDED,
	 * which is what `LevelNotYetDecided` below means. That console variable was
	 * the only level this project had, three call sites read it, and every
	 * automation test wanting a level 40 character sets it. Keeping it as the
	 * STARTING level means levelling arrives without moving any of that, and a
	 * character that has neither gained a level nor loaded a save behaves
	 * exactly as it did before.
	 *
	 * A CHARACTER THE NEW CHARACTER SCREEN MAKES IS DECIDED AT LEVEL 1, with no
	 * experience, by `ACataclysmGameMode::MakeThePendingCharacter`: the design's
	 * "created at level 1" (`UCataclysmExperience::FirstLevel`). Issue #2744,
	 * ruled 2026-11-18. So the console variable decides only the level of a
	 * character nothing made or loaded: the sandbox's, and an automation
	 * test's.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Experience")
	int32 GetCharacterLevel() const;

	/**
	 * Experience earned toward the next level.
	 *
	 * PROGRESS INTO THE CURRENT LEVEL, NOT A RUNNING TOTAL, matching
	 * `FCataclysmCharacterRecord::Experience` and for the reason
	 * `UCataclysmExperience::Grant` gives: a running total would make the level
	 * derivable and therefore a second copy of the same fact, and retuning the
	 * curve would then silently move every existing character.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Experience")
	int64 GetExperienceIntoLevel() const { return ExperienceIntoLevel; }

	/**
	 * Add experience, raising the level as far as it pays for.
	 *
	 * A LEVEL GAINED REBUILDS THE STAT LINE AND SAYS ONE PLAY LOOP LINE, here,
	 * so a kill and the console command both get it. The pools are left where
	 * they are. Issue #2744.
	 *
	 * @return how many levels were gained, which is what a caller awarding a
	 *         point per level needs and cannot recover afterwards.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Experience")
	int32 GrantExperience(int64 Amount);

	/**
	 * The share of a kill's experience this character receives, as a
	 * percentage over a base of 100, asked where the kill grants it. Issue
	 * #1833: "Kills no longer generate any experience" removes it. No
	 * attribute, so it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* ExperienceGainStat;

	/**
	 * What a kill worth `KillScore` experience grants this character: the score
	 * times `experience_gain` asked through its stat line over a base of 100,
	 * rounded down -- within `ExperienceFloorTolerance`, so float rounding does
	 * not cost a point -- and the whole score unchanged when nothing moves it. Issue
	 * #1833, ruled 2026-09-30: "Kills no longer generate any experience" removes
	 * the stat, which leaves nothing.
	 */
	int64 ExperienceAfterGain(int32 KillScore) const;

	/** How far below a whole figure a kill's experience may fall from float rounding and still count as that figure,
	 *  as a share of the figure: a millionth. `ExperienceAfterGain` rounds down with it. 2026-12-17. */
	static constexpr double ExperienceFloorTolerance = 1.0e-6;

	/**
	 * The share of an earning's gold this character receives, as a percentage over a base of 100, asked where gold is
	 * earned (`UCataclysmGameInstance::EarnGoldFor`, and a pile picked up). "You gain no gold" removes it. No
	 * attribute, so it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`. Drawbacks slice 2, 2026-12-18.
	 */
	static const TCHAR* GoldGainStat;

	/**
	 * What an earning of `Gold` pays this character: the gold times `gold_gain` asked through its stat line over a base
	 * of 100, rounded down within `ExperienceFloorTolerance`, and the whole amount unchanged when nothing moves it, as
	 * `ExperienceAfterGain` does for a kill. "You gain no gold" removes the stat, which leaves nothing.
	 */
	int64 GoldAfterGain(int64 Gold) const;

	/**
	 * Put a saved level and progress back onto the character.
	 *
	 * CLAMPED RATHER THAN REFUSED, because this is reached from a save record
	 * and a save record holds whatever was last written to it. Refusing would
	 * leave the character at whatever level it happened to have, which is a
	 * worse answer than the nearest legal one.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Experience")
	void SetLevelAndExperience(int32 NewLevel, int64 NewExperience);

	// ----------------------------------------------------------------------
	// Kills
	// ----------------------------------------------------------------------

	/**
	 * One kill by this character: this run's count and the character's both
	 * rise by one. Issue #1833, the kill counter.
	 *
	 * CALLED WHERE THE "kill" EVENT FIRES, `ACataclysmPlayerCharacter::
	 * OnSomethingDied` when the death notice names this character as the
	 * killer, so the count agrees with every kill-triggered enchantment: a
	 * minion's kill is the minion's own unless the Conduit keystone is held.
	 * Ruled 2026-09-25 under the owner's delegation.
	 *
	 * HERE FOR THE REASON THE LEVEL IS HERE: a pawn is destroyed on death and
	 * the player state is not. "This run" is since the session began; nothing
	 * resets the run count within one.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Kills")
	void NoteKill();

	/** Kills this run. Issue #1833. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Kills")
	int32 GetRunKills() const { return RunKills; }

	/**
	 * The world time the floor this character stands on began, recorded by the
	 * dungeon game mode each time it places one. Issue #1833: "Enemies deal
	 * 5%-8% increased damage for every 15 seconds spent on the same dungeon
	 * floor" counts from here, and a new floor starts it again.
	 */
	void NoteFloorBegan(float WorldSeconds);

	/** Seconds since `NoteFloorBegan` at this world time, or -1 if no floor began. */
	float SecondsOnFloor(float WorldSeconds) const;

	/**
	 * One more dungeon floor cleared this run, recorded by the dungeon game
	 * mode the first time it sees a floor's enemies all dead. Issue #1833:
	 * "Your armor is increased by 1%-2% for every dungeon floor cleared this
	 * run". "This run" is since the session began, as for the kills.
	 *
	 * NOTHING IS REFRESHED HERE. A blow asks for armour through the stat
	 * pipeline each time, so a row scaled by this count reaches play at once.
	 * A refresh cannot put a state-scaled row on the Armor attribute:
	 * `UCataclysmPlayerClassStats::ApplyTo` resolves each stat with no state. The
	 * character sheet adds what the refresh could not fold since issue #2183, so
	 * it shows the scaled armour too.
	 */
	void NoteFloorCleared();

	/** Floors cleared this run. Issue #1833. */
	int32 GetFloorsClearedThisRun() const { return FloorsClearedThisRun; }

	/** Kills across every run this character has played. Issue #1833. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Kills")
	int32 GetLifetimeKills() const { return LifetimeKills; }

	/**
	 * Put a saved lifetime count back, a negative one as nought. Issue #1833.
	 * `FCataclysmSaveApply::CharacterInto` calls it when a character is loaded
	 * (#753), as it does `SetLevelAndExperience`.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Kills")
	void SetLifetimeKills(int32 Kills);

	// ----------------------------------------------------------------------
	// What was chosen when the character was created
	// ----------------------------------------------------------------------

	/**
	 * The starting weapon type and damage type the player chose.
	 *
	 * HERE FOR THE REASON THE LEVEL IS HERE. A pawn is destroyed on death and
	 * the player state is not, and a character that came back from the capital
	 * as a different damage type would be a different character.
	 *
	 * BOTH EMPTY UNTIL SOMEBODY CHOOSES, and the two stand-ins that used to be
	 * the whole answer are what a character has until then:
	 * `UCataclysmCharacterCreation::DefaultWeaponType` and `DefaultDamageType`.
	 * That is the same arrangement `Cataclysm.PlayerLevel` got when levelling
	 * arrived -- see `docs/DECISIONS.md`, 2026-08-24 -- and it is why every
	 * automation test that stands a character up without touching the creator
	 * gets exactly the character it got before.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Creation")
	FCataclysmCreationChoice GetCreationChoice() const;

	/** The weapon type the character starts holding. The default until chosen. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Creation")
	FName GetChosenWeaponType() const;

	/**
	 * The damage type chosen at creation: whose skills the character has, and the type the starting weapon carries.
	 * The class trees follow `CarriedDamageTypes` since issue #857 layer 1, which is this alone with nothing worn.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Creation")
	FName GetChosenDamageType() const;

	/** Whether anybody has chosen yet, as opposed to sitting on the defaults. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Creation")
	bool HasChosenAtCreation() const { return CreationChoice.IsComplete(); }

	/**
	 * Record what the player chose in the character creator.
	 *
	 * REFUSED RATHER THAN CLAMPED when the pair is not one the design allows,
	 * and `OutReason` says which refusal it was, for the same reason
	 * `SpendAttributePoints` refuses: quietly turning a Staff and War into
	 * something else would still read as success.
	 *
	 * THE TABLES ARE PASSED IN rather than found, so a test can hand it a
	 * matrix it built and set up a pairing the real one does not contain.
	 * `ACataclysmPlayerCharacter` is what loads the real ones.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Creation")
	bool ChooseAtCreation(const UDataTable* WeaponSkillTable,
						  const UDataTable* BaseTable,
						  FName WeaponType, FName DamageType,
						  FString& OutReason);

	/**
	 * Put a saved choice back onto the character, without checking it.
	 *
	 * NOT VALIDATED, WHERE `ChooseAtCreation` IS, and the difference is where
	 * the value came from. A save record holds whatever was last written to it,
	 * and refusing it would leave a loaded character on the defaults -- which is
	 * a different character from the one the player saved. This is the same
	 * trust `SetLevelAndExperience` gives a saved level.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Creation")
	void SetCreationChoice(FName WeaponType, FName DamageType);

	/**
	 * The character's name and its partition -- lethality, population and the Solo Self-Found flag -- all set at
	 * creation and never changed after. The character record holds them, and the character select screen lists them.
	 *
	 * HERE FOR THE REASON THE CREATION CHOICE IS HERE, and UNSET UNTIL SOMETHING SETS THEM, as that choice is: the
	 * creator, or a load. A character an automation test stands up has none, and the save writes none for it, so an
	 * unnamed character is not recorded as having chosen Standard and offline. Issue #753, select-screen step 1.
	 */
	const FString& GetCharacterName() const { return CharacterName; }
	const FCataclysmCharacterPartition& GetPartition() const { return Partition; }

	/** Whether the creator or a load set the name and partition, as opposed to their defaults. */
	bool HasIdentity() const { return bHasIdentity; }

	/**
	 * Set the name and partition. NOT VALIDATED, for the reason `SetCreationChoice` gives: a load puts back what the
	 * record holds, and the creator checks what it offers before it calls this.
	 */
	void SetIdentity(const FString& InCharacterName, const FCataclysmCharacterPartition& InPartition);

	/**
	 * What the character looks like (`FCataclysmCharacterLook`; the owner, 2026-12-30). The character record holds it.
	 *
	 * HERE FOR THE REASON THE CREATION CHOICE IS HERE, and UNSET UNTIL SOMETHING SETS IT, as that choice is: the creator, the select
	 * screen's Change look, or a load. A character an automation test stands up has none and is the figure as it was made; the save
	 * writes none for it.
	 */
	const FCataclysmCharacterLook& GetLook() const { return Look; }

	/** Whether the creator, Change look or a load set the look. */
	bool HasLook() const { return bHasLook; }

	/**
	 * Set the look, BROUGHT INTO ITS LIMITS (a number outside to the nearest, a name nobody knows to the default), and a standing
	 * character wears it at once (`ACataclysmPlayerCharacter::WearLook`). Before possession there is no pawn: possession does it.
	 */
	void SetLook(const FCataclysmCharacterLook& InLook);

	/**
	 * The character's difficulty tier, 1 to 8: how many Cataclysms its runs face. Issue #1472.
	 *
	 * THE CHARACTER'S, NOT THE WORLD'S. `docs/Cataclysm_GDD_v2.md`, section IV: "a character at difficulty tier 3 facing
	 * Demonic, War and Death, who fails, restarts against Demonic, War and Death". A run begins at it and keeps it
	 * ("A run is played at a fixed tier", section XII); only a won run raises it, and a failed one leaves it. A new
	 * character begins at 1, one Cataclysm. The character record holds it.
	 */
	int32 GetDifficultyTier() const { return DifficultyTier; }

	/** Set it, held to the game's range; a load puts back what the record holds. */
	void SetDifficultyTier(int32 Tier);

	/**
	 * A won run's raise: one tier higher, held at the highest. Returns the new tier.
	 *
	 * A WON RUN CALLS THIS, since issue #1324 slice 6e (2026-11-03): `UCataclysmGameInstance::BeginTheRunAfterAWin`,
	 * before the character record is written, as ruled on 2026-11-01. **This said nothing in play called it yet,
	 * because no run could be won, and that tests were its only callers.**
	 */
	int32 RaiseDifficultyTierForAWin();

	/**
	 * The character's Cataclysm order seed: what `UCataclysmRoster::OrderFor` draws the order its Cataclysms are added in
	 * from. Every run of this character faces the first N of that order, N its tier. Issue #1324 slice 6a.
	 *
	 * `docs/Cataclysm_GDD_v2.md`, Ending a Run: "The same tier means the same Cataclysms, by name and not only by count."
	 * and "The order a character adds Cataclysms in is drawn once when the character is created". So it is DRAWN ONCE,
	 * by `ACataclysmGameMode::MakeThePendingCharacter`, and after that only a load sets it. The character record holds
	 * it (version 7).
	 *
	 * UNSET UNTIL ONE OF THOSE SETS IT, as the identity is. A character that never had one -- the fresh start's nameless
	 * character, one an automation test stands up -- is written with the seed its identifier gives
	 * (`UCataclysmCharacterSave::CataclysmOrderSeedFor`), the rule a version 6 file migrates by, so it too keeps one fixed
	 * draw from then on.
	 */
	int32 GetCataclysmOrderSeed() const { return CataclysmOrderSeed; }

	/** Whether the creator or a load set the seed, as opposed to its default. */
	bool HasCataclysmOrderSeed() const { return bHasCataclysmOrderSeed; }

	/** Set it. NOT VALIDATED: every int32 is a seed. */
	void SetCataclysmOrderSeed(int32 Seed)
	{
		CataclysmOrderSeed = Seed;
		bHasCataclysmOrderSeed = true;
	}

	/**
	 * Whether the character is marked: it crossed its tier's Consumption Threshold with an equip it confirmed. Issue
	 * #2688. `docs/Cataclysm_GDD_v2.md`, "What crossing it does": "The character is marked." The character record holds
	 * it (ruled 2026-11-02).
	 *
	 * ONLY KILLING THE DOUBLE CLEARS IT, the owner's decision of 2026-11-02 (or being consumed, once that exists).
	 * Falling back below the threshold does not: taking gear off, Purified Essence and Residue Protocols leave it set.
	 */
	bool IsMarkedByConsumption() const { return bMarkedByConsumption; }

	/** Mark the character. `ACataclysmPlayerCharacter::WearPastTheThreshold` is the one caller in play; a load is the other. */
	void MarkByConsumption() { bMarkedByConsumption = true; }

	/**
	 * A Solo Self-Found character's own gold, which its character record holds (version 8). Issue #2742.
	 *
	 * ONLY A SOLO SELF-FOUND CHARACTER'S. Every other character's gold is its lethality mode's, in the account record;
	 * this stays 0 for them. `UCataclysmGameInstance::GoldHeldBy` and `AddGoldFor` are the one place that decides which
	 * balance a character reads and adds to, so nothing else should read this directly. The owner ruled on 2026-11-18
	 * that a Solo Self-Found character earns gold; the design's Storage section, "its gold is its own".
	 */
	int64 GetOwnGold() const { return OwnGold; }

	/** Add to it; an amount of zero or less is ignored, since spending is not this. */
	void AddOwnGold(int64 Gold)
	{
		if (Gold > 0)
		{
			OwnGold += Gold;
		}
	}

	/** Set it, as a load does. A negative balance, which nothing produces, is held at 0. */
	void SetOwnGold(int64 Gold) { OwnGold = FMath::Max<int64>(0, Gold); }

	/**
	 * A Solo Self-Found character's own gold debt, and the part of it taken each day, which its character record holds
	 * (version 11). Issue #2741 slice 6e. ONLY A SOLO SELF-FOUND CHARACTER'S, as `GetOwnGold` is; only
	 * `UCataclysmGameInstance`'s gold functions should read or change them.
	 */
	int64 GetOwnGoldOwed() const { return OwnGoldOwed; }
	int64 GetOwnGoldOwedEachDay() const { return OwnGoldOwedEachDay; }

	/** Set both, as a load or a purchase on credit does. A negative figure is held at 0, and a debt of 0 takes nothing. */
	void SetOwnGoldOwed(int64 Owed, int64 EachDay)
	{
		OwnGoldOwed = FMath::Max<int64>(0, Owed);
		OwnGoldOwedEachDay = OwnGoldOwed > 0 ? FMath::Max<int64>(0, EachDay) : 0;
	}

	/**
	 * A Solo Self-Found character's own count of the tier 1 gold it has spent on city upgrades, across runs, which
	 * Reinvestment reads (issue #2741 slice 9, V2). ONLY A SOLO SELF-FOUND CHARACTER'S; every other character's is its
	 * lethality mode's account's. Only `UCataclysmGameInstance`'s gold functions should read or change it.
	 */
	double GetOwnGoldSpentOnCityUpgrades() const { return OwnGoldSpentOnCityUpgrades; }

	/** Set it, as a load or a purchase does. A negative figure is held at 0. */
	void SetOwnGoldSpentOnCityUpgrades(double Spent) { OwnGoldSpentOnCityUpgrades = FMath::Max(0.0, Spent); }

	/**
	 * A Solo Self-Found character's own count of the tier 1 gold it has spent at the forge, across runs, which Treasury
	 * Synergy reads (#47 slice F6a, Q5, as Reinvestment's V2). ONLY A SOLO SELF-FOUND CHARACTER'S; every other
	 * character's is its lethality mode's account's. Only `UCataclysmGameInstance`'s gold functions should read or
	 * change it.
	 */
	double GetOwnGoldSpentAtTheForge() const { return OwnGoldSpentAtTheForge; }

	/** Set it, as a load or a craft does. A negative figure is held at 0. */
	void SetOwnGoldSpentAtTheForge(double Spent) { OwnGoldSpentAtTheForge = FMath::Max(0.0, Spent); }

	/**
	 * A Solo Self-Found character's own learned affix tiers, each affix row's known tier (crafting slice 3, issue #2919).
	 * ONLY A SOLO SELF-FOUND CHARACTER'S; every other character's are its lethality mode's account's. Only
	 * `UCataclysmGameInstance`'s learning functions should read or change them.
	 */
	const TMap<FName, int32>& GetOwnLearnedAffixTiers() const { return OwnLearnedAffixTiers; }

	/** Set them, as a load does. */
	void SetOwnLearnedAffixTiers(const TMap<FName, int32>& Learned) { OwnLearnedAffixTiers = Learned; }

	/** Them, to change, as a dismantle does. */
	TMap<FName, int32>& EditOwnLearnedAffixTiers() { return OwnLearnedAffixTiers; }

	/**
	 * A Solo Self-Found character's own learned enchantments, each a benefit row of `game/Data/EnchantmentsPositive.csv`
	 * (crafting slice 4, issue #2919). ONLY A SOLO SELF-FOUND CHARACTER'S; every other character's are its lethality
	 * mode's account's. Only `UCataclysmGameInstance`'s learning functions should read or change them.
	 */
	const TArray<FName>& GetOwnLearnedEnchantments() const { return OwnLearnedEnchantments; }

	/** Set them, as a load does. */
	void SetOwnLearnedEnchantments(const TArray<FName>& Learned) { OwnLearnedEnchantments = Learned; }

	/** Them, to change, as a dismantle does. */
	TArray<FName>& EditOwnLearnedEnchantments() { return OwnLearnedEnchantments; }

	/**
	 * The merchant's stock for this character: one piece for each gear slot and four weapons, rolled when a walk ends
	 * (crafting slice 5). EVERY CHARACTER'S OWN, whatever its lethality mode: a stock follows the character's own
	 * walks.
	 * Only `UCataclysmMerchant` should change it.
	 */
	const TArray<FCataclysmMerchantStockPiece>& GetMerchantStock() const { return MerchantStock; }

	/** The tier the stock was rolled at, 1 to 8, and what each piece costs; 0 when the character has never had one. */
	int32 GetMerchantStockTier() const { return MerchantStockTier; }

	/**
	 * The seed the stock was rolled from. `UCataclysmMerchant::RollStock(Tier, FRandomStream(Seed), ...)` rolls the
	 * same pieces again while the item tables are unchanged, for a test or a reported bug.
	 */
	int32 GetMerchantStockSeed() const { return MerchantStockSeed; }

	/** Set them, as a restock and a load do. */
	void SetMerchantStock(const TArray<FCataclysmMerchantStockPiece>& Stock, int32 Tier, int32 Seed)
	{
		MerchantStock = Stock;
		MerchantStockTier = Tier;
		MerchantStockSeed = Seed;
	}

	/** The stock, to mark a piece bought. */
	TArray<FCataclysmMerchantStockPiece>& EditMerchantStock() { return MerchantStock; }

	/**
	 * The character's recent sales the merchant can sell back, newest first, at most `UCataclysmMerchant::BuyBackKept`
	 * (crafting slice 5). Emptied when a walk begins. Only `UCataclysmMerchant` and the walk's start should change it.
	 */
	const TArray<FCataclysmMerchantSale>& GetMerchantBuyBack() const { return MerchantBuyBack; }

	/** Set it, as a load does. */
	void SetMerchantBuyBack(const TArray<FCataclysmMerchantSale>& Sales) { MerchantBuyBack = Sales; }

	/** It, to change, as a sale, a buy back and a walk's start do. */
	TArray<FCataclysmMerchantSale>& EditMerchantBuyBack() { return MerchantBuyBack; }

	/**
	 * A Solo Self-Found character's own empire upgrade points, banked and not yet spent, and what its own empire upgrade
	 * tree has bought, which its character record holds (version 9). Issue #2741 slice 1c.
	 *
	 * ONLY A SOLO SELF-FOUND CHARACTER'S. The owner ruled on 2026-11-18 that such a character banks and spends its own
	 * ("Include them"), reversing the coordinating session's C8; every other character's are its lethality mode's, in
	 * the account record, and these stay 0 and empty for them. `UCataclysmGameInstance::EmpireTreeHeldBy` is the one
	 * place that decides which a character reads and spends, so nothing else should read these directly.
	 */
	double GetOwnEmpireUpgradePoints() const { return OwnEmpireUpgradePoints; }
	const FCataclysmPassiveAllocation& GetOwnEmpireTree() const { return OwnEmpireTree; }

	/**
	 * The two fields themselves, for `UCataclysmGameInstance::EmpireTreeHeldBy` to hand out, which the buying rules
	 * change in place as they change the account record's.
	 */
	double& EditOwnEmpireUpgradePoints() { return OwnEmpireUpgradePoints; }
	FCataclysmPassiveAllocation& EditOwnEmpireTree() { return OwnEmpireTree; }

	/** Set both, as a load does. A negative bank, which nothing produces, is held at 0. */
	void SetOwnEmpireTree(double Banked, const FCataclysmPassiveAllocation& Tree)
	{
		OwnEmpireUpgradePoints = FMath::Max(0.0, Banked);
		OwnEmpireTree = Tree;
	}

	/**
	 * How many respecs of a Solo Self-Found character's own empire tree are free, which its character record holds
	 * (`UCataclysmCharacterSave::PrivateFreeEmpireTreeRespecs`). The owner's yes of 2026-12-30. NONE FOR A NEW
	 * CHARACTER; a character saved before that day loads with one. `UCataclysmGameInstance::EmpireTreeHeldBy` hands
	 * the field out beside the tree it belongs to, so nothing else should read it.
	 */
	int32 GetOwnFreeEmpireTreeRespecs() const { return OwnFreeEmpireTreeRespecs; }
	int32& EditOwnFreeEmpireTreeRespecs() { return OwnFreeEmpireTreeRespecs; }
	void SetOwnFreeEmpireTreeRespecs(int32 Free) { OwnFreeEmpireTreeRespecs = FMath::Max(0, Free); }

	/**
	 * Take the mark off, and the build captured with it.
	 *
	 * IN PLAY, KILLING THE DOUBLE IS WHAT CALLS THIS (O1): `ACataclysmDungeonGameMode`'s note of the double's death,
	 * which also zeroes the residue on every worn item. The other callers: `WearPastTheThreshold` taking back a mark it
	 * set for an equip that then did not happen, `UCataclysmForgeCraft::Upgrade` doing the same for an upgrade, a load
	 * of an unmarked record, a load of a mark from the limits before 2026-12-30 (once), and the tests.
	 */
	void ClearConsumptionMark()
	{
		bMarkedByConsumption = false;
		ConsumptionBuildHeld = FCataclysmPlayerBuild();
	}

	/**
	 * The build captured when the character crossed the Consumption Threshold, which its corrupted double wears: the
	 * owner's decision of 2026-11-02 (O4), "the double is the character as it was at the crossing". Issue #2688. Empty
	 * until a crossing captures one; `ClearConsumptionMark` empties it. The character record keeps it (version 6).
	 */
	const FCataclysmPlayerBuild& ConsumptionBuild() const { return ConsumptionBuildHeld; }

	/**
	 * Whether a build is held: one with at least one worn item. A crossing needs worn residue, so a captured build
	 * always holds an item. False for a character marked before version 6 of the record, whose double is then built
	 * from the gear worn when it arrives.
	 */
	bool HoldsConsumptionBuild() const { return !ConsumptionBuildHeld.Worn.IsEmpty(); }

	/** Keep a captured build. `ACataclysmPlayerCharacter::WearPastTheThreshold` is the one caller in play; a load is the other. */
	void SetConsumptionBuild(const FCataclysmPlayerBuild& Build) { ConsumptionBuildHeld = Build; }

	// ----------------------------------------------------------------------
	// Passive points and where they went
	// ----------------------------------------------------------------------

	/**
	 * Where this character's passive points are spent.
	 *
	 * HERE FOR THE REASON THE ATTRIBUTE POINTS ARE HERE. A pawn is destroyed on
	 * death and the player state is not, and a tree a player lost every time
	 * they died would be worse than no tree at all.
	 */
	const FCataclysmPassiveAllocation& GetPassiveAllocation() const { return PassiveAllocation; }

	/**
	 * How many passive points this character has earned altogether.
	 *
	 * ONE PER LEVEL, FIVE MORE EVERY TEN, AND TEN PER FIRST BOSS KILL, which is
	 * `docs/Cataclysm_GDD_v2.md` section XII exactly.
	 * `UCataclysmPassivePoints` does the arithmetic.
	 *
	 * AND WHAT THE WORN GEAR GRANTS, since 2026-10-09: `PassivePointsFromGear`
	 * below. The term is added here so that every reader of the points earned
	 * sees it. With gear the figure can be above the budget of 230.
	 *
	 * IT CAN FALL, WHICH IT COULD NOT BEFORE. Taking the gear off lowers it, and
	 * the points already spent stay spent, so the allocation's total can be
	 * above this figure. `PassivePointsAddingNothing` says by how much.
	 *
	 * AND THE POINTS AN ALLOCATION WAS HANDED WITH, since 2026-10-10:
	 * `PassivePointsAnAllocationWasHandedWith` below. Nought on every character
	 * `SetPassiveAllocation` was never called on, and nothing in the game calls
	 * it.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	int32 PassivePointsAvailable() const;

	/**
	 * The points earned by level and by boss kills, plus the points an
	 * allocation was handed with, plus this many from gear.
	 *
	 * THE ONE PLACE THE FOUR ARE ADDED. `PassivePointsAvailable` calls it with
	 * what the pawn's equipment component kept, and
	 * `UCataclysmEquipmentComponent::RefreshAttributes` calls it with the
	 * figure it has just read, before anything else can ask for it.
	 *
	 * A FIGURE BELOW NOUGHT IS READ AS NOUGHT. Gear grants points or grants none.
	 */
	int32 PassivePointsEarnedWith(int32 PointsFromGear) const;

	/**
	 * How many points of the allocation last handed to `SetPassiveAllocation`
	 * the character's level and boss kills did not pay for. Ruled 2026-10-10.
	 *
	 * WHAT IT IS. `SetPassiveAllocation` puts an allocation on a character
	 * without checking it, so the allocation can hold more points than the level
	 * and the bosses handed in the same call have earned. This is that
	 * difference, worked out once in that call and WITHOUT COUNTING GEAR:
	 * the points in the handed allocation, less
	 * `UCataclysmPassivePoints::Available` of the level and those bosses,
	 * and never below nought. `PassivePointsEarnedWith` adds it, so a handed
	 * allocation counts as paid for and every point of it is on the stat line.
	 *
	 * IT DOES NOT TURN THE RULE OFF. It is a fixed number, set when the
	 * allocation is handed over. Points spent afterwards with points that worn
	 * gear grants are above the points earned once that gear comes off, and they
	 * add nothing, exactly as on a character this is nought for.
	 *
	 * NOUGHT UNTIL `SetPassiveAllocation` IS CALLED. A later call replaces it,
	 * and `GiveBackPassivePoints` sets it back to nought.
	 *
	 * IN THE SAVE RECORD since issue #753's character step, as
	 * `UCataclysmCharacterSave::PassivePointsAnAllocationWasHandedWith`. A
	 * restore must not hand a saved allocation to `SetPassiveAllocation`, which
	 * would compute a new figure: `FCataclysmSaveApply::CharacterInto` restores
	 * the level, the bosses and this figure as recorded, through
	 * `RestorePassiveAllocation`.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	int32 PassivePointsAnAllocationWasHandedWith() const
	{
		return PointsAnAllocationWasHandedWith;
	}

	/**
	 * How many class points the gear this character is wearing grants: what the
	 * pawn's equipment component read at its last refresh
	 * (`UCataclysmEquipmentComponent::ClassPointsGranted`). Ruled 2026-10-09.
	 *
	 * NOUGHT FOR A PLAYER STATE WITH NO PAWN, and nought before the pawn's first
	 * refresh.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	int32 PassivePointsFromGear() const;

	/**
	 * How many of those are not spent yet. Never below nought: a character with
	 * more spent than earned has none to spend.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	int32 PassivePointsUnspent() const;

	/**
	 * How many spent points add nothing because more are spent than earned.
	 * Nought unless more are spent than earned, which happens when gear that
	 * granted points comes off after they were spent. Ruled 2026-10-09.
	 *
	 * NOUGHT STRAIGHT AFTER `SetPassiveAllocation`, whatever it was handed: the
	 * points an allocation was handed with are in the points earned. Ruled
	 * 2026-10-10.
	 *
	 * THE POINTS ARE STILL SPENT. `GetPassiveAllocation().Total()` counts them,
	 * and so does every row scaled by class points spent.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	int32 PassivePointsAddingNothing() const;

	/** The unique Cataclysm bosses this character has defeated at least once. */
	const TArray<FName>& GetDefeatedCataclysmBosses() const { return DefeatedCataclysmBosses; }

	/**
	 * Record that a unique Cataclysm boss has been defeated.
	 *
	 * THE FIRST TIME IS THE ONLY TIME THAT PAYS. The design says "Defeating a
	 * unique Cataclysm boss for the FIRST time: 10 bonus passive points", so a
	 * boss killed again grants nothing and this answers false.
	 *
	 * A WON RUN CALLS IT, since issue #1324 slice 6e (2026-11-03):
	 * `UCataclysmGameInstance::BeginTheRunAfterAWin`, naming the boss of the
	 * Cataclysm the character's draw puts at the won run's tier
	 * (`UCataclysmRoster::NameFor`), by the coordinating session's ruling R4.
	 * **This said nothing called it yet**, because no unique Cataclysm boss
	 * existed in the game; `Cataclysm.DefeatCataclysmBoss` still records one by
	 * any name, at the console.
	 *
	 * @return whether this was the first defeat, and so whether ten points were
	 *         earned by it
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	bool RecordCataclysmBossDefeat(FName Boss);

	/**
	 * Put one passive point into a node.
	 *
	 * REFUSED RATHER THAN CLAMPED, with `OutReason` saying which refusal it was,
	 * for the reason `SpendAttributePoints` refuses.
	 *
	 * A TREE THE CHARACTER CANNOT REACH IS REFUSED HERE rather than inside
	 * `UCataclysmPassiveTree`, and the split is deliberate: that class is about
	 * a tree's own rules and this one is about a particular character. Which
	 * trees are reachable follows from the damage type the character carries.
	 *
	 * @param Node  a row name in `game/Data/PassiveNodes.csv`, which is the tree
	 *              and the node together, such as `Masochist_basic_spine_005`
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	bool SpendPassivePoint(FName Node, FString& OutReason);

	/**
	 * Take one of a capstone's three options, and the capstone with it.
	 * Permanent until a respec.
	 *
	 * IT SPENDS THE POINT AS WELL AS RECORDING THE CHOICE. Issue #1075. Until
	 * 2026-08-28 it only recorded the choice, and a capstone holding a choice
	 * but no point grants nothing: `UCataclysmPassiveTree::AccumulateInto` skips
	 * a node with no points before it ever reads the chosen option. The project
	 * owner took Water to Blood in play, was told the option was picked, and
	 * still had a mana pool, because the second act was never performed and
	 * nothing on the screen said one was left to perform.
	 *
	 * NOBODY BENEFITED FROM THE STATE IN BETWEEN, which is what decided this
	 * rather than a message on the screen. The choice is already permanent, a
	 * capstone holds exactly one point, and a capstone that is chosen and
	 * unspent grants nothing and cannot be undone.
	 *
	 * BOTH ACTS OR NEITHER. They are applied to a copy of the allocation and the
	 * copy is kept only if both succeed, so a character with no points left is
	 * refused outright rather than left permanently committed to an option it
	 * cannot turn on.
	 *
	 * AND A CAPSTONE THAT ALREADY HOLDS ITS POINT IS NOT CHARGED A SECOND ONE.
	 * Taking the option that is already taken is allowed and changes nothing,
	 * which is what the screen does when a player clicks the marked option
	 * again.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	bool ChoosePassiveOption(FName Node, int32 Option, FString& OutReason);

	/**
	 * Why `ChoosePassiveOption` would refuse this option now, or empty when it would take it; nothing is changed.
	 *
	 * THE SAME FUNCTION `ChoosePassiveOption` RUNS (`TryPassiveOption`), on a copy that is thrown away, so the two cannot
	 * disagree. The class tree screen asks it before putting "Buy <capstone> with <option>?" to the player, so an option
	 * the rules refuse shows its refusal at once. The owner, 2026-12-02: "yeah do the same with the class passive
	 * capstones as well".
	 */
	FString RefusalForChoosingPassiveOption(FName Node, int32 Option) const;

	/**
	 * Return every passive point, so they can be spent again, FOR NOTHING: what
	 * `Cataclysm.ResetPassivePoints` calls. A player's own respec costs days of the
	 * run and is `FCataclysmBuildRespec::Respec`'s. The design gives the whole tree
	 * back rather than one node, which is why neither takes a node.
	 *
	 * @return false, changing nothing, when `RefusalForGivingBackPassivePoints`
	 *         refuses it; `OutReason` then says why
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	bool ResetPassivePoints(FString& OutReason);

	/**
	 * Why the passive points cannot be given back now, or empty when they can: the second of two two-handed weapons
	 * must go to the bag and the bag is full (`UCataclysmWearing::RefusalForGivingUpBothHandsFull`). 2026-12-21.
	 */
	FString RefusalForGivingBackPassivePoints() const;

	/**
	 * Take every passive point back, and every capstone choice with them, and work the stat line out again, SAYING
	 * NOTHING AND SAVING NOTHING, for `GiveBackAttributePoints`' reason. Ask `RefusalForGivingBackPassivePoints` first.
	 *
	 * THE POINTS AN ALLOCATION WAS HANDED WITH GO TOO. That figure pays for
	 * points of one handed allocation, and this empties it. Afterwards the
	 * character can spend what its level, its bosses and its worn gear give.
	 *
	 * @return how many points came back
	 */
	int32 GiveBackPassivePoints();

	/**
	 * Put an allocation and a list of defeated bosses on the character, without
	 * checking either.
	 *
	 * NOT VALIDATED, for the reason `SetCreationChoice` is not: refusing a
	 * recorded allocation would leave a character with an empty tree, which is a
	 * different character.
	 *
	 * THE WHOLE HANDED ALLOCATION COUNTS AS PAID FOR. Ruled 2026-10-10. Since
	 * 2026-10-09 points spent above the points earned add nothing, and this
	 * function can be handed more points than the level and `Bosses` have
	 * earned. So it records by how many the handed allocation exceeds them
	 * (`PassivePointsAnAllocationWasHandedWith`), and that figure is added to
	 * the points earned. Gear is not counted when the figure is worked out. The
	 * level read is the character's level when this is called.
	 *
	 * NOTHING IN THE GAME CALLS IT. Its callers are automation tests. Nothing
	 * restores a save (issue #753), and a restore must not call this with a
	 * saved allocation as it stands: see
	 * `PassivePointsAnAllocationWasHandedWith`.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	void SetPassiveAllocation(const FCataclysmPassiveAllocation& Allocation,
							  const TArray<FName>& Bosses);

	/**
	 * Puts a saved allocation, the saved bosses and the saved figure back exactly as they were recorded. Issue #753,
	 * the character step.
	 *
	 * FOR A SAVE RESTORE AND NOTHING ELSE. Unlike `SetPassiveAllocation` it computes nothing, checks nothing and does
	 * not refresh the stat line: the save is the authority for these values, and `FCataclysmSaveApply::CharacterInto`
	 * refreshes once when everything is back.
	 */
	void RestorePassiveAllocation(const FCataclysmPassiveAllocation& Allocation, const TArray<FName>& Bosses,
								  int32 HandedWith);

	/**
	 * Puts saved spent attribute points back exactly. Issue #753, the character step.
	 *
	 * FOR A SAVE RESTORE AND NOTHING ELSE. `SpendAttributePoints` refuses points above the level's, which is right for
	 * a player spending and wrong for a save putting back what was spent; this checks nothing and does not refresh the
	 * stat line, for the reason `RestorePassiveAllocation` gives.
	 */
	void RestoreSpentAttributePoints(const FCataclysmAttributePoints& Points);

	/** The same for the points that The Maw ate. */
	void RestoreEatenAttributePoints(const FCataclysmAttributePoints& Points) { EatenAttributePoints = Points; }

	/** Puts the saved kills of this run back exactly, for a save restore. Issue #753, the start-up step. */
	void RestoreRunKills(int32 Kills);

	/** Which trees this character can spend in, from the damage types its worn weapons carry. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	TArray<FString> ReachableTrees() const;

	/**
	 * The trees the passive screen lists: those whose damage type is on a worn weapon, and those holding points. The
	 * project owner, 2026-11-28 (issue #2984). `UCataclysmPassiveTree::ListedTrees` with `WornWeaponDamageTypes`.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	TArray<FString> ListedTrees() const;

	/**
	 * The damage types the worn weapons carry, and NONE when no weapon is worn or there is no pawn. Unlike
	 * `CarriedDamageTypes`, which answers the creation type then, so the trees stay reachable; the screen lists a tree
	 * only for a damage type on a worn weapon (issue #2984).
	 */
	TArray<FName> WornWeaponDamageTypes() const;

	/**
	 * The damage types this character carries: the union, in order, of its worn weapons' `DamageTypes`, Weapon1's
	 * first, a weapon with an empty list counting as the creation type. Issue #857 layer 1, ruled 2026-10-25.
	 *
	 * THE CREATION TYPE ALONE WITH NO WEAPON WORN OR NO PAWN, so the creation type's trees stay reachable. It was
	 * "so the trees screen is never empty" until 2026-11-28; the screen now LISTS trees from `WornWeaponDamageTypes`,
	 * which is empty with no weapon worn, and from the points held (issue #2984). Asked of the pawn's equipment,
	 * `UCataclysmEquipmentComponent::CarriedDamageTypesOf` doing the work.
	 *
	 * WHAT READS IT: which trees are reachable, the one-class rule, the refusal sentence, the passive tree screen's
	 * reachability and greying, and the passive console commands. The skills follow the same list since issue #837 layer 2, asked of the equipment
	 * by the pawn when it fills its weapon slots (`ACataclysmPlayerCharacter::FillAbilitySlotsFromWornWeapon`).
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	TArray<FName> CarriedDamageTypes() const;

	// ----------------------------------------------------------------------
	// Which pool skill sits on which key. Issue #837 layer 3.
	// ----------------------------------------------------------------------

	/**
	 * The player's chosen skills, one entry per key a choice was made for. Issue #837 layer 3, ruled 2026-10-25.
	 *
	 * HERE AND SAVED, as the creation choice is: a pawn is destroyed on death and the player state is not, and the
	 * character record writes it (`UCataclysmCharacterSave::SkillAssignment`, one field, no version bump, Q6).
	 *
	 * A CHOICE WHOSE WEAPON CAME OFF IS KEPT (Q5, the owner: "the slot shows its default and the choice is kept for
	 * when the weapon returns"): the fill leaves it out and the key shows its default, and wearing the weapon again
	 * puts it back. Only `ClearSkillChoice` forgets one (O5, the owner: "Forget my choice").
	 */
	const TArray<FCataclysmSkillChoice>& GetSkillAssignment() const { return SkillAssignment; }

	/**
	 * Put the pool skill of row `SkillRow` on the key `Slot`, and fill the keys again. Issue #837 layer 3.
	 *
	 * REFUSED, WITH `OutReason`, FOR WHAT `RefusalForSkillChoice` REFUSES: the basic attack's key (O2), a row not in
	 * the character's pool now, a row already chosen for another key (O4). The skill moved keeps every rule of the slot
	 * it was made for (O1). The key it leaves takes its next default, or stays empty (O4).
	 *
	 * NOT THE PLAYER'S ACT, AND IT SAVES NOTHING: a load calls it to put saved choices back (`FCataclysmSaveApply`).
	 * The player's act is `ChooseSkill`, which calls this and then saves. Issue #2763.
	 *
	 * @return whether the choice was recorded
	 */
	bool AssignSkill(ECataclysmAbilitySlot Slot, FName SkillRow, FString& OutReason);

	/**
	 * "Clear the slot" (Q5): forget the choice for `Slot`, so the key returns to its default for good (O5), and fill
	 * the keys again. Issue #837 layer 3. Saves nothing; the player's act is `ForgetSkillChoice`.
	 *
	 * @return whether there was a choice to forget
	 */
	bool ClearSkillChoice(ECataclysmAbilitySlot Slot);

	/**
	 * The player putting a skill on a key, from the skill screen or `Cataclysm.AssignSkill`: `AssignSkill`, and when
	 * it succeeds a PLAY LOOP line and a write of the character record (`ECataclysmSaveTrigger::CharacterBuildChanged`).
	 * Issue #2763. Refused exactly as `AssignSkill` refuses, saying and saving nothing.
	 */
	bool ChooseSkill(ECataclysmAbilitySlot Slot, FName SkillRow, FString& OutReason);

	/**
	 * The player forgetting a key's choice: `ClearSkillChoice`, and when there was one to forget a PLAY LOOP line and a
	 * write of the character record. Issue #2763.
	 *
	 * @return whether there was a choice to forget
	 */
	bool ForgetSkillChoice(ECataclysmAbilitySlot Slot);

	/**
	 * What each key held BY DEFAULT after the last fill from worn weapons: one entry per key that no choice of the
	 * player's filled, the row on it. Issue #837 slice 1, the owner's Q1 of 2026-11-24 ("Approve all three
	 * (Recommended)"): the keys stay as they are when a weapon goes on or off. The next fill hands these to
	 * `UCataclysmWeaponSkills::FillWithChoices` after the choices, so a key keeps its row while the row is in the pool.
	 *
	 * A LIST OF ITS OWN AND NOT ENTRIES IN `GetSkillAssignment`, so "chosen" still means the player chose it: the screen
	 * reads a key with no choice as "(default)", and only a choice is refused when another key asks for its row (Q10).
	 *
	 * SAVED with the character (`UCataclysmCharacterSave::RememberedDefaults`, record version 17), so a loaded character
	 * holds the keys it was saved with.
	 */
	const TArray<FCataclysmSkillChoice>& GetRememberedDefaults() const { return RememberedDefaults; }

	/**
	 * Remember what each key holds by default now. `OnKeys` is what the fill put on the keys
	 * (`UCataclysmWeaponSlotsComponent::GetAvailableSkills`); every one of the six keys holding a row that is not the
	 * player's choice for that key is recorded, and nothing else, so the list is replaced and never grows. Issue #837
	 * slice 1. Called by the pawn after every fill from worn weapons. Says and saves nothing.
	 */
	void RememberDefaults(const TArray<FCataclysmWeaponSkill>& OnKeys);

	/** Forget every remembered default: no weapon is worn (slice 1's R4). Says and saves nothing. */
	void ForgetRememberedDefaults() { RememberedDefaults.Reset(); }

	/**
	 * What the next fill from worn weapons takes its defaults from; the first entry for a key whose skill is in the pool wins.
	 * A KEY WHOSE SKILL LEFT WITH A WEAPON GETS IT BACK WITH THE WEAPON (the coordinating session, 2026-12-24) when what the
	 * key holds by default now came from a weapon that was already worn beside it then, or is gone itself. What a weapon put
	 * on later brought keeps its key, by the owner's "the keys stay as they are" (issue #837).
	 */
	TArray<FCataclysmSkillChoice> DefaultsForTheFill() const;

	/**
	 * Called after every fill from worn weapons and before `RememberDefaults`, with the pool before it and after it, and with
	 * an empty pool when no weapon is worn. A default whose row is no longer in `Pool` left with its weapon and is noted; one
	 * noted before whose row is back in it has had its fill and is noted no longer. Says and saves nothing: a load knows only
	 * what the keys hold, so a weapon that was off then brings nothing back.
	 */
	void NoteWhatLeftWithItsWeapon(const TArray<FCataclysmWeaponSkill>& PoolBefore, const TArray<FCataclysmWeaponSkill>& Pool);

	/**
	 * FOR A SAVE RESTORE AND NOTHING ELSE: puts back the player's choices and the remembered defaults as the record holds
	 * them, AS DATA, before the restore's one announcement fills the keys from both. Issue #837 slice 1 (the owner's Q7
	 * of 2026-11-24): a choice whose weapon was off at saving is kept, as it is kept in play (Q5 of 2026-10-25), and
	 * `AssignSkill`, which checks a choice against the pool worn NOW, is not asked.
	 *
	 * REFUSED: an entry on a key that is not one of the six, a row the table does not have (when `Table` is given), and a
	 * second entry for a key or a row already put back. ONLY A REFUSED CHOICE IS COUNTED IN `OutRefused`; a refused
	 * remembered default is dropped, and the key takes its next default. Says and saves nothing.
	 */
	void RestoreSkillChoices(const TArray<FCataclysmSkillChoice>& Choices, const TArray<FCataclysmSkillChoice>& Remembered,
							 const UDataTable* Table, int32& OutRefused);

	// ----------------------------------------------------------------------
	// Which held weapon gives the basic attack. The skills page item of 2026-12-03.
	// ----------------------------------------------------------------------

	/**
	 * The weapon TYPE the player chose to give the basic attack, or None for no choice. The skills page's Basic column.
	 *
	 * A TYPE AND NOT A HAND, so it means the same weapon whichever hand it is in. KEPT WHEN THAT WEAPON COMES OFF, as a
	 * skill choice is (Q5 of 2026-10-25): the fill falls back to the first held weapon that has a basic attack
	 * (`UCataclysmWeaponSlotsComponent::BasicAttackWeaponFrom`) and wearing the weapon again brings it back.
	 *
	 * THE FORM ONLY (ruling 3, option A): the chosen weapon's shape, name and tags. The damage and the swing speed stay
	 * the blend of every held weapon. SAVED with the character (`UCataclysmCharacterSave::BasicAttackWeaponType`,
	 * record version 19).
	 */
	FName GetBasicAttackWeaponType() const { return BasicAttackWeaponType; }

	/**
	 * FOR A SAVE RESTORE AND A TEST: sets the choice as data. Says nothing, saves nothing and fills nothing; a restore's
	 * one announcement fills the keys from it, as `RestoreSkillChoices`' choices are.
	 */
	void SetBasicAttackWeaponType(FName WeaponType) { BasicAttackWeaponType = WeaponType; }

	/**
	 * The player choosing which held weapon gives the basic attack, from the skills page's Basic column: recorded, the
	 * keys filled again at once, a PLAY LOOP line and a write of the character record
	 * (`ECataclysmSaveTrigger::CharacterBuildChanged`), as `ChooseSkill` does.
	 *
	 * REFUSED, WITH `OutReason` and saying and saving nothing, for what `RefusalForBasicAttackWeapon` refuses.
	 */
	bool ChooseBasicAttackWeapon(FName WeaponType, FString& OutReason);

	/**
	 * Why `WeaponType` may not give the basic attack, in one sentence, or empty when it may: no weapon named, a type
	 * not held now, a type with no basic attack (the Shield). A static, so the screen can ask it of any held set.
	 *
	 * @param BaseTable  the Item Bases table, for which types have a basic attack
	 * @param WornTypes  the weapon types held now, as `UCataclysmWeaponSlotsComponent::GetWornWeaponTypes` gives them
	 */
	static FString RefusalForBasicAttackWeapon(FName WeaponType, const UDataTable* BaseTable,
											   const TArray<FString>& WornTypes);

	// ----------------------------------------------------------------------
	// Skill levels. Issue #2764, ruled 2026-11-19: a skill levels as it is used. `UCataclysmSkillLevels` holds the
	// numbers; this holds each skill's total experience, by skill row, and nothing else, so a level can never disagree
	// with the experience it comes from.

	/** A skill's total experience: 0 for a row it has never earned under. */
	double GetSkillExperience(FName SkillRow) const;

	/** A skill's level now: its experience read against the character's level (`UCataclysmSkillLevels::LevelFor`). */
	int32 SkillLevelOf(FName SkillRow) const;

	/**
	 * For each skill whose level is above what `Before` holds, re-prices what it made
	 * (`UCataclysmSkillLevels::RepriceReservesOf`). Issue #2802. Called wherever a level can rise: a kill's experience,
	 * the character's experience, a level or experience set directly.
	 */
	void RepriceReservesForLevelsGained(const TMap<FName, int32>& Before) const;

	/**
	 * A creature's death, shared among the skills that hurt it: `KillExperience`, the figure the character itself was
	 * granted, times the share of the creature's health each skill removed. The share is measured against
	 * `MaxHealth`, or against everything the skills removed when that is more -- a creature that healed -- so the
	 * shares never pass the whole kill. A PLAY LOOP line says each skill level gained. Nothing for a kill worth nothing.
	 *
	 * AND A QUARTER TO EVERY SKILL IN EFFECT THAT REMOVED NONE OF ITS HEALTH (`SkillRowsInEffectAt`): issue #3030, the
	 * owner's ruling of 2026-12-03. `UCataclysmSkillLevels::NonDamagingShare` of the raised kill, whatever the skills
	 * that hurt it took, so the total paid to skills can pass the kill's. A skill that removed health keeps its damage
	 * share and is not paid the quarter as well.
	 *
	 * THE KILL IS RAISED BY `SkillExperienceGainFactor` BEFORE IT IS SHARED (issue #2803), so an increase to
	 * `skill_experience_gain` raises every skill's share alike. The character's own grant does not read it.
	 */
	void GrantSkillExperience(int64 KillExperience, const TMap<FName, float>& HealthRemovedBySkill, float MaxHealth);

	/**
	 * Records that the skill of `SkillRow` was used at `WorldSeconds`. Issue #3030. Called by
	 * `UCataclysmSkillTemplate::CommitAndBegin` once a use has paid, with `UCataclysmSkillLevels::RowThatLevels`, so the
	 * basic attack is never recorded. NOT SAVED: a save between a use and a kill loses at most
	 * `SkillInEffectSeconds` of credit.
	 */
	void NoteSkillUsed(FName SkillRow, double WorldSeconds);

	/**
	 * The skills in effect at `WorldSeconds`: each used within `UCataclysmSkillLevels::SkillInEffectSeconds` before it
	 * (that many seconds counts), and each aura switched on now (its ability system's reservation holders). Issue #3030.
	 */
	TSet<FName> SkillRowsInEffectAt(double WorldSeconds) const;

	/**
	 * The stat that raises the experience every skill earns from a kill, asked as a percentage over a base of 100 with
	 * no skill tags, so it applies to every skill. Issue #2803, ruled 2026-11-21: the gem Of The Scholar,
	 * "Increases skill experience gain by 10%", writes it as an increase once gems can be socketed (#46). No attribute,
	 * so it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* SkillExperienceGainStat;

	/**
	 * What a kill's experience is multiplied by before `GrantSkillExperience` shares it: `skill_experience_gain` asked
	 * through its stat line over a base of 100, divided by 100, and never below 0. Exactly 1 for a character with no
	 * ability system or no row, so nothing changes for a character the stat does not reach.
	 */
	double SkillExperienceGainFactor() const;

	/** Every skill's experience, for the character record: one entry per row, in the order the rows were first met. */
	TArray<FCataclysmSkillExperience> GetSkillExperienceRecord() const;

	/** FOR A SAVE RESTORE AND NOTHING ELSE: puts back what a character record holds, says nothing and saves nothing. */
	void RestoreSkillExperience(const TArray<FCataclysmSkillExperience>& Record);

	/** Sets one skill's total experience, says nothing and saves nothing: for a test and the console. */
	void SetSkillExperience(FName SkillRow, double Experience);

	/**
	 * Why `SkillRow` may not be chosen for `Slot`, in one sentence, or empty when it may. Issue #837 layer 3. A
	 * static, so the screen of layer 4 can ask it of any pool. EVERY SKILL IS NAMED BY ITS NAME AND NOT ITS ROW (layer
	 * 4, ruled Q5), except a row the table does not have, which has no name and is named as it was typed.
	 *
	 * @param Table    the weapon skill matrix, for "no such row"; null skips that question
	 * @param Pool     the skills the worn weapons make available now
	 * @param Choices  the choices already made
	 */
	static FString RefusalForSkillChoice(ECataclysmAbilitySlot Slot, FName SkillRow, const UDataTable* Table,
										 const TArray<FCataclysmWeaponSkill>& Pool,
										 const TArray<FCataclysmSkillChoice>& Choices);

	/** A key's name as a player reads it, "Heavy" or "Ultimate", from its `Slot.*` tag. Empty for none. */
	static FString SkillSlotName(ECataclysmAbilitySlot Slot);

	/**
	 * Work this character's whole stat line out again and write it.
	 *
	 * WHY THE PASSIVE FUNCTIONS ABOVE ALL CALL THIS. Issue #1054. Changing the
	 * allocation changes nothing a player can feel by itself: the modifiers a
	 * spent point grants only reach a gameplay attribute when the pipeline is
	 * run, and until this nothing ran it. The project owner put ten points into
	 * nodes reading "+1% increased Maximum Health per point" and watched their
	 * health stay at 510.
	 *
	 * HERE, AND NOT IN THE TWO CALLERS. `Cataclysm.SpendPassivePoint` and
	 * `UCataclysmPassiveTreeWidget::SpendInto` both spend through this class, so
	 * one call in each of them would work today and leave the next caller
	 * written to fail silently. That is exactly how the defect arose.
	 *
	 * THE POOLS ARE LEFT WHERE THEY ARE, which matches what spending an
	 * attribute point already does: a point into Vitality raises maximum health
	 * without healing anybody. A character that spends into maximum health goes
	 * from 510 out of 510 to 510 out of 561 and heals the rest back normally.
	 *
	 * NOTHING HAPPENS WITHOUT A POSSESSED CHARACTER, and that is an ordinary
	 * state rather than a fault: a player state exists before it is possessed
	 * and between possessions. Possession writes the whole stat line itself, so
	 * a point spent while unpossessed is picked up then.
	 */
	void RefreshCharacterStats() const;

	/**
	 * What a change to `Cataclysm.PlayerLevel` does to every character in play.
	 * Issue #1540, ruled 2026-10-29, A JUDGEMENT.
	 *
	 * A CHARACTER WHOSE LEVEL IS NOT SETTLED TAKES THE CHANGE AT ONCE. Its
	 * character sheet, its passive points, a minion it summons and a save all
	 * read the variable through `GetCharacterLevel` the moment it changes; only
	 * the stat line waited for the next refresh, so a character showed one level
	 * and had the health of another. It is refreshed here, and one line in the
	 * log says at which level.
	 *
	 * A CHARACTER WHOSE LEVEL IS SETTLED, by a level gained or a save loaded, is
	 * not changed: a level gained overrides the variable. One warning names the
	 * level it is settled at, so typing the variable never does nothing silently.
	 *
	 * Called by the variable's change callback in `CataclysmPlayerClassStats.cpp`.
	 * Only a player state with a possessed character is answered.
	 */
	static void StartingLevelChanged();

	/** Whether a level has been gained or loaded, so `Cataclysm.PlayerLevel` no longer decides it. Issue #1540. */
	bool HasSettledLevel() const { return CharacterLevel > LevelNotYetDecided; }

	/**
	 * Whether an equipped weapon carries a damage type that reaches the tree
	 * this node is in. Issue #1075.
	 *
	 * SHARED BY THE TWO ACTS THAT PUT A POINT IN, which is why it exists at all:
	 * `SpendPassivePoint` and `ChoosePassiveOption` both spend, so both have to
	 * refuse an unreachable tree, and the sentence a player reads has to be the
	 * same one either way.
	 *
	 * A NODE IN NO TREE IS REACHABLE. `TreeOf` answers an empty string for a
	 * node the table does not have, and refusing here would hide the plainer
	 * refusal the tree's own rules give a moment later.
	 *
	 * @param OutReason left untouched when the answer is yes
	 */
	bool ReachesTreeOf(const UDataTable* NodeTable, FName Node,
					   FString& OutReason) const;

	/**
	 * Take a capstone's option, and its point when it does not hold one, on `OutAttempt`, a copy of this character's
	 * allocation; this character is not changed. False with `OutReason` saying why when either act is refused.
	 * `ChoosePassiveOption` keeps the copy; `RefusalForChoosingPassiveOption` throws it away.
	 */
	bool TryPassiveOption(const UDataTable* NodeTable, FName Node, int32 Option,
						  FCataclysmPassiveAllocation& OutAttempt, FString& OutReason) const;

protected:
	/**
	 * What `CharacterLevel` holds before anything has decided one.
	 *
	 * ZERO IS NOT A LEVEL, so it cannot be mistaken for one. A character that
	 * has neither gained a level nor loaded a save reads its level from
	 * `Cataclysm.PlayerLevel` instead, which is what every existing automation
	 * test and every existing call site expects.
	 */
	static constexpr int32 LevelNotYetDecided = 0;

	/**
	 * The two writers of the creation choice make the weapon creation gave carry the chosen damage type, through
	 * `UCataclysmEquipmentComponent::CarryCreationDamageType`. Issue #857 layer 1. Nothing without a possessed
	 * character, and nothing is refreshed: both callers refresh the stat line next.
	 */
	void CarryTheChosenTypeOnTheCreationWeapon();

	UPROPERTY(Replicated, VisibleAnywhere, Category = "Cataclysm|Experience")
	int32 CharacterLevel = LevelNotYetDecided;

	UPROPERTY(Replicated, VisibleAnywhere, Category = "Cataclysm|Experience")
	int64 ExperienceIntoLevel = 0;

	/** See `NoteKill`. Replicated so a client's character sheet can show them. */
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Cataclysm|Kills")
	int32 RunKills = 0;

	/** See `NoteFloorCleared`. Replicated so a client's sheet can show it. */
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Cataclysm|Dungeon")
	int32 FloorsClearedThisRun = 0;

	/** See `NoteFloorBegan`. -1 until a floor begins. */
	float FloorBeganAtSeconds = -1.0f;

	UPROPERTY(Replicated, VisibleAnywhere, Category = "Cataclysm|Kills")
	int32 LifetimeKills = 0;

	/**
	 * REPLICATED, because a client draws its own character sheet from this and
	 * the server is what decides whether a spend was legal.
	 */
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Cataclysm|Attributes")
	FCataclysmAttributePoints SpentAttributePoints;

	/** The points that gear eaten by The Maw gave (2026-12-22). A reset of the attributes leaves them. */
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Cataclysm|Attributes")
	FCataclysmAttributePoints EatenAttributePoints;

	/** What the screen says of each piece eaten lately, and when it was. */
	TArray<TPair<FString, float>> GearEatenLines;

	/** See `NoteAutoLoot`: what its line counts, and when the last piece was taken. Never saved. */
	TSharedPtr<FCataclysmAutoLootTally> AutoLootTaken;
	float AutoLootAtSeconds = 0.0f;

	/**
	 * REPLICATED, because the client's own screens read it: which six skills
	 * exist, which class trees can be opened, and what the gear panel says is
	 * in hand all follow from these two names.
	 */
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Cataclysm|Creation")
	FCataclysmCreationChoice CreationChoice;

	/** The name and partition, and whether either was set. See `GetCharacterName`. Select-screen step 1. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	FString CharacterName;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	FCataclysmCharacterPartition Partition;

	bool bHasIdentity = false;

	/** See `GetLook`. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	FCataclysmCharacterLook Look;

	bool bHasLook = false;

	/** See `GetDifficultyTier`. Issue #1472. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	int32 DifficultyTier = 1;

	/** See `GetCataclysmOrderSeed`. Issue #1324 slice 6a. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	int32 CataclysmOrderSeed = 0;

	bool bHasCataclysmOrderSeed = false;

	/** See `IsMarkedByConsumption`. Issue #2688. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	bool bMarkedByConsumption = false;

	/** See `GetOwnGold`. Issue #2742. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	int64 OwnGold = 0;

	/** See `GetOwnGoldOwed`. Issue #2741 slice 6e. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	int64 OwnGoldOwed = 0;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	int64 OwnGoldOwedEachDay = 0;

	/** See `GetOwnGoldSpentOnCityUpgrades`. Issue #2741 slice 9. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	double OwnGoldSpentOnCityUpgrades = 0.0;

	/** See `GetOwnGoldSpentAtTheForge`. #47 slice F6a. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	double OwnGoldSpentAtTheForge = 0.0;

	/** See `GetOwnLearnedAffixTiers`. Crafting slice 3, issue #2919. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	TMap<FName, int32> OwnLearnedAffixTiers;

	/** See `GetOwnLearnedEnchantments`. Crafting slice 4, issue #2919. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	TArray<FName> OwnLearnedEnchantments;

	/** See `GetMerchantStock`. Crafting slice 5. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Merchant")
	TArray<FCataclysmMerchantStockPiece> MerchantStock;

	/** See `GetMerchantStockTier`. Crafting slice 5. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Merchant")
	int32 MerchantStockTier = 0;

	/** See `GetMerchantStockSeed`. Crafting slice 5. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Merchant")
	int32 MerchantStockSeed = 0;

	/** See `GetMerchantBuyBack`. Crafting slice 5. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Merchant")
	TArray<FCataclysmMerchantSale> MerchantBuyBack;

	/** See `GetOwnEmpireUpgradePoints`. Issue #2741 slice 1c. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	double OwnEmpireUpgradePoints = 0.0;

	/** See `GetOwnFreeEmpireTreeRespecs`. 2026-12-30. */
	int32 OwnFreeEmpireTreeRespecs = 0;

	/** See `GetOwnEmpireTree`. Issue #2741 slice 1c. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	FCataclysmPassiveAllocation OwnEmpireTree;

	/** See `ConsumptionBuild`. Issue #2688. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Creation")
	FCataclysmPlayerBuild ConsumptionBuildHeld;

	/**
	 * REPLICATED, because the client draws the tree screen from it and the
	 * server is what decides whether a spend was legal.
	 */
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Cataclysm|Passives")
	FCataclysmPassiveAllocation PassiveAllocation;

	/**
	 * Which unique Cataclysm bosses this character has already beaten.
	 *
	 * NAMES RATHER THAN A COUNT, and the difference is the whole rule. Ten
	 * points are granted for the FIRST defeat of EACH boss, so a count could be
	 * raised eight times by killing one boss eight times.
	 */
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Cataclysm|Passives")
	TArray<FName> DefeatedCataclysmBosses;

	/**
	 * See `PassivePointsAnAllocationWasHandedWith`. Written by
	 * `SetPassiveAllocation` and `GiveBackPassivePoints` and by nothing else.
	 *
	 * REPLICATED, because it is a term of the points earned, and the client's
	 * tree screen prints the points earned beside the allocation above.
	 */
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Cataclysm|Passives")
	int32 PointsAnAllocationWasHandedWith = 0;

	/**
	 * See `GetSkillAssignment`. Issue #837 layer 3. Written by `AssignSkill` and `ClearSkillChoice` and by nothing
	 * else; a loaded save reaches it through `AssignSkill` (#753).
	 *
	 * REPLICATED, because the client's screen of layer 4 draws the keys from it.
	 */
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Cataclysm|Skills")
	TArray<FCataclysmSkillChoice> SkillAssignment;

	/**
	 * See `GetRememberedDefaults`. Issue #837 slice 1. Written by `RememberDefaults`, `ForgetRememberedDefaults` and
	 * `RestoreSkillChoices`, and by nothing else. REPLICATED, as `SkillAssignment` is, because a client's fill reads it.
	 */
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Cataclysm|Skills")
	TArray<FCataclysmSkillChoice> RememberedDefaults;

	/** A default that left its key with its weapon, and the rows of the weapon that stayed worn: in the pool before and after. */
	struct FLeftWithItsWeapon
	{
		FCataclysmSkillChoice Default;
		TArray<FName> Stayed;
	};

	/** See `NoteWhatLeftWithItsWeapon`: the last to leave first, a key and a row together once. */
	TArray<FLeftWithItsWeapon> LeftWithTheirWeapon;

	/**
	 * See `GetBasicAttackWeaponType`. Written by `ChooseBasicAttackWeapon` and `SetBasicAttackWeaponType`, and by nothing
	 * else. REPLICATED, as `SkillAssignment` is, because a client's fill reads it.
	 */
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Cataclysm|Skills")
	FName BasicAttackWeaponType;

	/** See `GetSkillExperience`. Issue #2764. Written by `GrantSkillExperience`, `RestoreSkillExperience` and
	 *  `SetSkillExperience`, and by nothing else. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Skills")
	TMap<FName, double> SkillExperience;

	/** When each skill was last used, in world seconds. See `NoteSkillUsed`. Not saved. Issue #3030. */
	TMap<FName, double> SkillLastUsedSeconds;

	/** Every skill's level now, by row, for `SaySkillLevelsGained` to compare against. */
	TMap<FName, int32> SkillLevelsNow() const;

	/** A PLAY LOOP line for each skill whose level is above what `Before` held: a kill's share, or a character level
	 *  that let a skill's kept experience through. Issue #2764. */
	void SaySkillLevelsGained(const TMap<FName, int32>& Before) const;

	/** The skill's name as the screen names it, from the pool or the table; its row only for a row with no name. */
	FString SkillNameOf(FName SkillRow) const;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Abilities")
	TObjectPtr<UCataclysmAbilitySystemComponent> AbilitySystemComponent;

	/**
	 * A player carries all five sets. Enemies carry only the three that describe
	 * a combatant: they have no attribute points to spend and no class tree, so
	 * giving them the primary or class resource sets would be dead weight on
	 * every spawn.
	 */
	UPROPERTY()
	TObjectPtr<UCataclysmVitalAttributeSet> VitalAttributes;

	UPROPERTY()
	TObjectPtr<UCataclysmPrimaryAttributeSet> PrimaryAttributes;

	UPROPERTY()
	TObjectPtr<UCataclysmCombatAttributeSet> CombatAttributes;

	UPROPERTY()
	TObjectPtr<UCataclysmResistanceAttributeSet> ResistanceAttributes;

	UPROPERTY()
	TObjectPtr<UCataclysmClassResourceAttributeSet> ClassResourceAttributes;
};
