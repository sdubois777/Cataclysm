// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmCharacterBase.h"
#include "AbilitySystem/CataclysmAbilitySet.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmMadness.h"
// For the flinch's direction and refusal, which are reflected fields below. Issue #745.
#include "Character/CataclysmHitReaction.h"
#include "CataclysmEnemyCharacter.generated.h"

class UCataclysmAbilitySystemComponent;
class UCataclysmVitalAttributeSet;
class UCataclysmCombatAttributeSet;
class UCataclysmAllResistanceAttributeSet;
class UStaticMeshComponent;
struct FAnimUpdateRateParameters;
struct FCollisionQueryParams;

/**
 * Base for every enemy.
 *
 * Owns its ability system component directly, unlike the player. An enemy that
 * dies is destroyed and nothing about it needs to survive, so there is no reason
 * to separate the component from the pawn.
 */
UCLASS()
class CATACLYSM_API ACataclysmEnemyCharacter : public ACataclysmCharacterBase
{
	GENERATED_BODY()

public:
	/** Its movement is a `UCataclysmCreatureMovement`, which keeps the ground it found while it stands still. */
	ACataclysmEnemyCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	/**
	 * Stop acting and leave the level.
	 *
	 * WHAT DYING IS FOR AN ENEMY, and until issue #517 it was nothing at all: a
	 * creature at zero health kept chasing, kept swinging and could not be
	 * removed, so a fight had no outcome.
	 *
	 * THREE THINGS, IN THIS ORDER. It is marked dead, which is what
	 * ACataclysmEnemyController asks before driving it and what stops a second
	 * call doing any of this twice. Anything it was in the middle of is stopped:
	 * a charge is cancelled and its movement is halted, so it does not slide on
	 * after it dies. Then it is destroyed on the next tick.
	 *
	 * ON THE NEXT TICK RATHER THAN NOW, because this runs inside the gameplay
	 * effect callback that dealt the killing blow. Destroying the actor there
	 * would tear down the ability system component that is still running.
	 *
	 * IT PLAYS NO DEATH ANIMATION, which is a gap rather than a decision. The
	 * Paragon packs ship Death_A and Death_B, and playing one means measuring its
	 * length and holding the creature for it -- per creature, because the Abyssal
	 * Warden has no animation Blueprint and queues clips in C++ (issue #387). See
	 * the issue filed alongside #517.
	 */
	virtual void HandleDeath() override;
	virtual void BeginPlay() override;

	/**
	 * A CREATURE DESTROYED WITHOUT DYING TAKES WAR'S 1 ON 1 RING WITH IT. Reported by the owner on 2026-12-16: a floor
	 * change destroys the floor's creatures and kills none, so the death that lowers a carrier's ring never came, and
	 * the ring stood on every later floor. Only on `EEndPlayReason::Destroyed`: a world being torn down takes the ring
	 * with it, as the Psyker's `EndPlay` reasons.
	 */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual void Tick(float DeltaSeconds) override;

	/**
	 * A creature that is not drawn advances its animation in one frame out of this many, by the time of all of them, so
	 * its clips keep their times. One that is drawn advances it every frame. Issue #3032.
	 *
	 * "DRAWN" IS THE ENGINE'S WORD FOR IT: the body or its shadow was in the picture within the last second. The engine
	 * already worked out the bones of drawn creatures only; what is saved here is the advancing itself, for the rest of
	 * the floor.
	 *
	 * NO RULE WAITS FOR A CLIP. A blow lands on a timer set from where the marker sits in the clip
	 * (`UCataclysmSwingTiming`), so the figure changes no fight. A sound a clip carries can start up to three frames late
	 * for a creature nobody sees. FOUR IS THE ENGINE'S OWN DEFAULT.
	 */
	static constexpr int32 HiddenAnimationEveryNthFrame = 4;

	// ----------------------------------------------------------------------
	// A charge: the Movement shape, executed
	// ----------------------------------------------------------------------
	//
	// WHY IT IS HERE AND NOT ON ONE CREATURE. Two of the seven vertical slice
	// enemies are designed with a charge -- the Abyssal Warden's Stampede and
	// the Hellhound's Hellrush -- so the second one would otherwise copy the
	// first. Issue #491.
	//
	// WHAT THE DESIGN ALREADY FIXES, so that none of it is decided here. All of
	// it is from section X of `docs/Cataclysm_GDD_v2.md`:
	//
	//   - "A charge hits everything on the way", where a leap hits only where it
	//     lands. So this damages along the path rather than at the end.
	//   - The lane is fixed when the wind-up starts and does not follow the
	//     player, which is the general telegraph rule.
	//   - The creature is committed and RUNS THE FULL DISTANCE whether or not
	//     anything is still there. "It ends up ten metres past the player,
	//     facing away, and covering that ground again ... is the window the
	//     telegraph buys." So arriving at the target is not a stopping
	//     condition, and passing through it is the designed outcome.
	//   - "The player leaves the lane when their centre leaves it", which is how
	//     UCataclysmTargeting::IsInLine already measures one.

	/**
	 * Set off along a straight lane, hitting what it passes.
	 *
	 * @param ToPoint            where the lane ends. The controller captures
	 *   this at the moment the wind-up starts and draws the marker to the SAME
	 *   point, so the lane shown and the lane run cannot disagree.
	 * @param SpeedCmPerSecond   how fast it travels. See the Abyssal Warden's
	 *   header for how a charge speed is arrived at; it is not a general rule.
	 * @param HalfWidthCm        the lane's half-width, which is the ability's
	 *   own Radius and the same figure the marker was drawn with.
	 * @param DamagePercent      what one pass is worth, as a percent of the
	 *   creature's attack damage.
	 * @param KnockbackCm        how far each thing it runs through is shoved
	 *   away from it, in centimetres. Zero for a charge that does not displace.
	 *   Issue #625. It is a parameter rather than a constant here because it
	 *   belongs to the ability, and the two designed charges are on different
	 *   creatures.
	 *
	 * WITH NO DAMAGE AND NO SHOVE IT TOUCHES NOBODY: it only carries the body, as
	 * the Rift Duelist's roll does. See `StepCharge`.
	 */
	void BeginCharge(const FVector& ToPoint, float SpeedCmPerSecond,
					 float HalfWidthCm, float DamagePercent,
					 float KnockbackCm = 0.0f);

	/** Whether a charge is running now. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Enemy")
	bool IsCharging() const { return bCharging; }

	/**
	 * Adds to `Params` the actors this creature's running charge passes over rather than stopping on. Both queries a
	 * charge step makes ask it: the sweep that stops a charge on the level (`StepCharge`) and the trace that finds the
	 * floor under it (`SetChargeStepHeight`). Nothing by default, so a charge is stopped by every WorldStatic object.
	 *
	 * ONLY THE CHARGE'S OWN QUERIES. What is passed over keeps its collision, so it still blocks every body that walks
	 * into it and every trace that is not this charge's. The Psyker's Dive passes over its room's stone pillars: the
	 * owner's ruling on issue #3198, 2026-12-06.
	 */
	virtual void AddWhatItsChargePassesOver(FCollisionQueryParams& Params) const {}

	/**
	 * Its velocity as everything that asks sees it: WHILE A CHARGE RUNS, the lane's direction times the charge's speed,
	 * flat; otherwise the engine's own answer, its movement component's. Issue #2809, from the owner's playtest of
	 * 2026-11-21: "Enemies using any charge attack aren't sprinting like they're charging, they're just sliding into
	 * position."
	 *
	 * WHY. A charge's steps move the body with `SetActorLocation`, so the movement component's velocity stays nought,
	 * and until this every creature that chooses its loop from `GetVelocity` -- the Imp, the Hellhound, the Succubus,
	 * the Abyssal Warden, the Corrupted Sentinel, the Gatekeeper, and `ABP_Brute`, whose graph calls `GetVelocity` --
	 * chose its idle and slid. A charging creature really is moving at that speed, so every other reader is told the
	 * truth too; `docs/DECISIONS.md` lists each reader and what it now sees.
	 *
	 * THE MOVEMENT COMPONENT IS NOT TOUCHED. Its own velocity stays what its own movement made it, so nothing about how
	 * a creature walks or stops changes, and the brain's `StopMovement` during a charge still stops what it stops.
	 */
	virtual FVector GetVelocity() const override;

	/**
	 * Stop a charge where it is.
	 *
	 * THE ONLY CALLER IS A STUN, and that is the decision rather than an
	 * incidental capability. `ACataclysmEnemyController::Think` treats a stun as
	 * outranking everything, including a committed wind-up, because the design
	 * says a stunned target cannot act at all. A creature that kept travelling
	 * while stunned would be acting.
	 *
	 * IT IS NOT WHAT "COMMITTED" MEANS. The design's commitment rule says a
	 * charge runs its full distance whether or not the TARGET is still there --
	 * it is what stops the attack tracking the player, and it is the reason a
	 * miss costs the creature the walk back. It says nothing about the creature
	 * being immune to crowd control, and reading it that way would make a charge
	 * the one attack in the game that interrupting cannot answer.
	 *
	 * WHAT IT COSTS THE CREATURE: the charge is spent. `AbilityLastUsedAt` is
	 * stamped when an ability LANDS, and a charge lands at the moment it sets
	 * off, so a charge stopped half way is on cooldown. That is deliberately
	 * harsher than an interrupted wind-up, which is not spent at all, because
	 * this one did happen -- it simply did not finish.
	 */
	void CancelCharge();

	/**
	 * Move one frame's worth along the lane, and hit whatever that step passed.
	 *
	 * PUBLIC SO A TEST CAN DRIVE IT WITHOUT TICKING A WORLD, which is the same
	 * reason ACataclysmAbyssalWardenCharacter::UpdateLoopingAnimation is public.
	 * Every automation test in this project builds its world with
	 * UWorld::CreateWorld and advances the clock by hand rather than letting the
	 * engine tick, so a charge that could only be advanced by Tick could not be
	 * checked at all.
	 *
	 * PER FRAME RATHER THAN PER THINKING PASS, and that is not a preference. The
	 * brain thinks four times a second; a charge at the Warden's speed covers
	 * 2.86 metres in one of those, so a charge advanced by the brain would move
	 * in visible jumps and could step straight over the player without the lane
	 * ever containing them.
	 */
	void AdvanceCharge(float DeltaSeconds);

	/** How far this charge has travelled so far, in centimetres. Read by tests,
	 *  which cannot otherwise tell a charge that moved from one that did not. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float ChargeTravelledCm = 0.0f;

	/** Where the running charge ends. Read by tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	FVector ChargeEndPoint = FVector::ZeroVector;

	/** How many separate actors this charge has hit. Read by tests, and what
	 *  proves a charge hits each target once rather than once per frame. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 ChargeHitCount = 0;

	/**
	 * Sets both maximum health and current health, before or after BeginPlay.
	 *
	 * WHY A SETTER RATHER THAN A PROPERTY ON THE CLASS. An enemy's real health
	 * comes from its rarity tier and the run's difficulty, neither of which
	 * exists yet, so nothing that ships should carry a hard-coded figure. This
	 * is for whoever is placing an enemy to say what they want, and today that
	 * is the sandbox training dummy spawner. Issue #39 replaces it.
	 *
	 * Both together, because setting the maximum alone leaves an enemy at its
	 * old current value, and setting the current alone is clamped to the old
	 * maximum -- so either one on its own quietly does nothing useful.
	 *
	 * THE NAME PROMISES LESS THAN IT DOES, AND THE NUMBER IS NOT THE ONE STORED.
	 * Issue #1668. This writes the MAXIMUM health and lets the current follow
	 * it, and the figure passed is scaled first: by the rarity's health
	 * multiplier and by the active dungeon modifiers' maximum-health
	 * multiplier, in `ApplyStartingAttributes`. `SetHealth(1000.0f)` on a
	 * Legendary does not leave it with 1000 maximum health, and a test that
	 * asserts it does is asserting something this never promised. Read the
	 * attribute back rather than trusting the argument.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetHealth(float NewMaxHealth);

	/**
	 * Sets what one of its attacks is worth, before or after BeginPlay.
	 *
	 * Deferred the same way SetHealth is and for the same reason: writing to an
	 * attribute before the ability system has registered its attribute sets
	 * raises an engine ensure rather than failing quietly.
	 *
	 * WHY AN ENEMY HAS "WEAPON DAMAGE" AT ALL. It carries no weapon. The damage
	 * pipeline reads one number, the AttackDamage attribute, whether the attacker
	 * is a character holding a greataxe or a monster with claws, so this is what
	 * an enemy's claws are worth. Issue #39 replaces the setter with a figure
	 * derived from tier, floor and rarity.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetAttackDamage(float NewAttackDamage);

	/**
	 * Sets how much armour it has, before or after BeginPlay.
	 *
	 * SUPPLIED RATHER THAN DECLARED, which is why this is a setter and not one
	 * of the per-enemy properties below. Issue #372. Armour is a SHARE in the
	 * design model, not an absolute: `stats_for` in
	 * `sim/cataclysm_sim/enemy_stats.py` computes it as
	 *
	 *     score * ARMOR_AT_COMMON * ARMOR_PER_STEP ** rarity_step * armor_share
	 *
	 * so the Brute's `armor_share` of 3.00 is a multiplier on a base that
	 * depends on what the encounter is worth. Nothing in the engine knows an
	 * enemy's score, so this class cannot compute the number and has to be told
	 * it -- exactly as it is told its health and its attack damage, which are
	 * shares for the same reason.
	 *
	 * Issue #355 publishes the archetype numbers as game data, after which the
	 * spawner reads a row and calls this rather than inventing a figure.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetArmour(float NewArmour);

	/**
	 * Set how large an energy shield this creature carries, as a fraction of its
	 * maximum health, and rewrite the shield from it.
	 *
	 * A SETTER RATHER THAN ONLY A PROPERTY, so a spawner can supply the figure
	 * the way it supplies health, damage and armour. Issue #355 publishes the
	 * archetype numbers as game data, after which the spawner reads
	 * `EnergyShieldFraction` off a row and calls this.
	 *
	 * ORDER DOES NOT MATTER AGAINST `SetHealth`. Both end in
	 * `ApplyStartingAttributes`, which recomputes the shield from whatever the
	 * maximum health is at that moment, so setting the fraction before the health
	 * gives the same answer as setting it after.
	 *
	 * A negative fraction is refused, exactly as a negative armour is.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetEnergyShieldFraction(float NewFraction);

	/**
	 * Which rung of the rarity ladder this enemy was spawned at.
	 *
	 * THE STEP FROM `game/Data/EnemyRarities.csv`, whose rows are generated from
	 * `RARITY_ORDER` in `sim/cataclysm_sim/enemy_stats.py`: Common 0, Elite 1,
	 * Legendary 2, Herald 3, Boss 4, Cataclysm Boss 5. Supplied by whoever
	 * spawns the enemy, exactly as health, damage and armour are, because
	 * rarity is the encounter's business and not the class's -- the same Brute
	 * class is a Common in one room and an Elite in the next.
	 *
	 * WHY IT LIVES HERE AND NOT AS A TAG OR A STANDALONE BOSS FLAG. Decided by
	 * the project owner's steer on 2026-08-10 and recorded in
	 * `docs/DECISIONS.md`: the enemy generator has to assign each enemy a
	 * rarity from the pool weights anyway, so boss-ness DERIVES from the rarity
	 * it already sets -- see IsBoss below -- and there is no second thing to
	 * remember. A tag or a separate boolean could be forgotten; a Cataclysm
	 * Boss row cannot fail to be a boss.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetRarityStep(int32 NewStep);

	/** HOW LARGE A RUNG MAY MAKE ITS BODY, above any rung's for every creature but one that would no longer fit a dungeon's ways. */
	virtual float MostBodyScale() const { return 100.0f; }

	/**
	 * EditInstanceOnly, SO A RARITY CAN BE SET ON A CREATURE PLACED IN A LEVEL.
	 *
	 * WHY IT HAD TO CHANGE. This was VisibleAnywhere, which greys the field out
	 * in the Details panel, and on the day it was found SetRarityStep above had
	 * no caller outside the automation tests -- the thing meant to supply a
	 * rarity is the enemy generator, which is issue #508 and does not exist. So
	 * every creature in a play session was Common and nothing in the editor
	 * could change it. That made the whole rarity ladder unreachable by hand:
	 * the drop rate, the added magic find, and the boss stun rule all read this
	 * and all sat at rung zero. Found on 2026-08-19 when the project owner asked
	 * how to set it.
	 *
	 * THAT SENTENCE STAYED IN THE PRESENT TENSE AFTER IT STOPPED BEING TRUE, and
	 * it is dated above rather than deleted because it is why the field is
	 * typeable. Measured on 2026-09-17: SetRarityStep has call sites in three
	 * files that are not tests -- `ACataclysmDungeonGameMode`'s floor spawners
	 * and `ACataclysmGameMode`'s sandbox spawners, both through
	 * `ACataclysmGameMode::RarityStepFor`, and
	 * `FCataclysmSaveApply::CreatureInto` restoring a saved creature. The dungeon
	 * rule `Chaos_Volatile_Evolution` is the fourth, and the first to call it in
	 * the middle of a fight rather than as a creature is placed.
	 *
	 * INSTANCE ONLY, NOT EditAnywhere, WHICH WOULD ALSO ALLOW A BLUEPRINT
	 * DEFAULT. The comment above says why: rarity is the encounter's business
	 * and not the class's, and the same Brute is a Common in one room and an
	 * Elite in the next. A rarity baked into the Brute Blueprint would be a
	 * class-wide answer to a per-encounter question, and every Brute placed
	 * afterwards would silently inherit it.
	 *
	 * THE CLAMP HERE IS WIDER THAN THE ONE SetRarityStep DOES, AND THIS LINE USED
	 * TO SAY THEY WERE THE SAME. That function clamps the bottom only --
	 * `RarityStep = FMath::Max(0, NewStep)` -- so these two figures are the only
	 * ceiling anywhere, and they only reach what somebody types into a Details
	 * field. Typing there does not go through that function, so without these a
	 * negative step would make IsBoss's comparison meaningless and a step above
	 * the ladder would find no row in EnemyDrops.csv and drop nothing at all.
	 *
	 * A CALLER THAT NEEDS A CEILING APPLIES ITS OWN, and one does: the dungeon
	 * rule `Chaos_Volatile_Evolution` raises a wounded creature's rung and holds
	 * it to `UCataclysmDungeonModifierEffects::VolatileEvolutionHighestRung`,
	 * Herald, so a floor rule cannot make a boss out of an ordinary creature.
	 * Giving this function a top clamp of its own was considered and not done:
	 * it would change what every existing caller may ask for, which is wider
	 * than that rule.
	 * The maximum is the last rung of the ladder and
	 * `tools/tests/test_enemy_tables_match_the_model.py` pins it to the model,
	 * because continuous integration builds no C++ and a ladder that grew a rung
	 * would otherwise leave the top one untypeable.
	 */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Cataclysm|Enemy",
			  meta = (ClampMin = "0", ClampMax = "5"))
	int32 RarityStep = 0;

	/**
	 * Which row of `game/Data/EnemyArchetypes.csv` this creature is.
	 *
	 * WHAT IT IS FOR TODAY, AND IT IS ONE THING: the panel that describes the
	 * creature under the cursor has to be able to say what the creature is
	 * called, and until this existed no enemy in the game had a name anywhere.
	 * `UCataclysmCreaturePanel::ArchetypeNameForRow` turns the row key
	 * `Abyssal_Warden` into "Abyssal Warden", so a creature renamed in the
	 * design workbook is renamed on screen without anybody editing C++. Issue
	 * #740.
	 *
	 * IT IS NOT WHERE THE CREATURE'S STATS COME FROM, and it deliberately does
	 * not become that here. Every enemy still carries its own copied figures,
	 * for the reason `ACataclysmGameMode` states: reading a share out of this
	 * table needs a Power Score to multiply it by, and that has no port at all.
	 * Issue #355 builds the transport and issue #39 wires the creatures onto it.
	 * When they do, this field is what they join on.
	 *
	 * EditDefaultsOnly, NOT EditInstanceOnly, WHICH IS THE OPPOSITE OF
	 * RarityStep ABOVE. Rarity is the encounter's business -- the same Brute is
	 * a Common in one room and an Elite in the next -- and an archetype is the
	 * class's: a Brute is a Brute wherever it is standing. So this is set in the
	 * subclass constructor and a placed creature cannot be typed into a
	 * different species.
	 *
	 * NONE BY DEFAULT, because the base class is what the sandbox spawns as a
	 * training dummy, and a practice target is not one of the designed
	 * archetypes. `UCataclysmCreaturePanel::UnnamedCreature` is what the panel
	 * says for those.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	FName ArchetypeRow;

	/**
	 * The row its health, attack damage and armour are built from: its own, unless a class says another. A creature that is a
	 * floor's boss keeps its own row for its name and its record and reads the Gatekeeper's here (2026-12-23), as every
	 * floor's boss did before the Cataclysms had their own.
	 */
	virtual FName FiguresRow() const { return ArchetypeRow; }

	/** Whose rows of `FCataclysmEnemyVisuals` it is drawn with: its own, unless it is another creature with that one's numbers. */
	virtual FName EffectsRow() const { return ArchetypeRow; }

	// WHICH ROWS OF `game/Data/EnemyModifiers.csv` THIS CREATURE CARRIES IS `ModifierRows`, ON
	// `ACataclysmCharacterBase` SINCE ISSUE #2899, so a player can carry one as well. THE DESIGN GIVES A
	// CREATURE ONE PER RUNG ABOVE COMMON, up to five for a Cataclysm Boss. `SetRarityStep` tops the list up to the
	// count the creature's rung carries, drawing from its own Cataclysm's column and the Generic one (issue #742);
	// anything typed is kept and the draw tops up around it, because deleting what somebody deliberately asked for is
	// worse than a creature carrying one modifier too many.

	/**
	 * Whether this creature strikes back at whatever hits it, for a fifth of its own attack damage: it carries Thorns of
	 * Glass.
	 * Issue #2749 (B2). `UCataclysmVitalAttributeSet` asks it of the body a hit lands on, where it decides retaliation,
	 * and `UCataclysmRetaliation::StrikeBack` deals the blow, when `TakeAStrikeBackIfDue` agrees.
	 */
	bool StrikesBackWhenHit() const;

	/**
	 * Whether a strike back is due for a hit that just got through, and if it is, counts it. AT MOST ONCE PER ITS OWN
	 * ATTACK INTERVAL: the project owner, 2026-11-19, verbatim, "Once per its attack time: It can strike back at most
	 * once per its own attack interval, so it returns about what its own swings would deal (~40 in the example). Still
	 * punishes hitting it; can no longer out-damage itself." It replaced "once per hit" (2026-11-18), under which a
	 * deep floor's armoured Elite carrier struck a new character back for one to four times its health per kill.
	 *
	 * ITS OWN ATTACK INTERVAL IS `SecondsBetweenAttacks()` AT THE MOMENT OF THE HIT: the interval its own swings use,
	 * its speed, feasting and darkness multipliers included, so a Commander's haste shortens it and a Cripple lengthens
	 * it. THE FIRST HIT THAT GETS THROUGH IS STRUCK BACK; the next only once that interval has passed on the world clock
	 * since the last strike back. A hit in between is not struck back and nothing is queued. Each creature keeps its own
	 * clock, so an area hit on several carriers draws one strike back from each that is due. Not saved: a loaded
	 * creature may strike back at its first hit.
	 */
	bool TakeAStrikeBackIfDue();

	/**
	 * THE ONE ROW OF `ModifierRows` THE FLOOR GAVE, NOT THE CREATURE'S OWN DRAW: Unstable Dimensions' reality, set by
	 * the game mode only when it adds that row. `DrawModifiersForRarity` leaves it out of the count a rung wants, so a
	 * creature raised a rung later draws as if the reality were not there. Ruled 2026-10-01. `NAME_None` for none.
	 */
	FName FloorRealityRow = NAME_None;

	/**
	 * The first rung of the ladder that is a boss.
	 *
	 * 4 IS "Boss", AND THE TWO RUNGS FROM IT UP ARE THE BOSSES: Boss and
	 * Cataclysm Boss. Herald, at 3, is deliberately below the line -- the
	 * Abyssal Warden's reference rarity is Herald and it is a mini-boss the
	 * player may stun. `tools/tests/test_enemy_tables_match_the_model.py` pins
	 * this figure to `RARITY_ORDER.index("Boss")` in the model, because
	 * continuous integration builds no C++ and a drifted copy here would
	 * silently move the stun rule.
	 */
	static constexpr int32 FirstBossRarityStep = 4;

	/**
	 * A creature's energy shield regeneration, as a share of its maximum shield a second: a fifth. Issue #1562.
	 *
	 * THE DESIGN'S OWN FIGURE, not a judgement. `docs/Cataclysm_GDD_v2.md`, the Energy Shield section: "It refills at a
	 * fifth of its own maximum per second, so a full shield takes 5 seconds however large it is. Every source of maximum
	 * energy shield grants that rate alongside it", sourced there to Path of Exile's 20% a second. And the Succubus's
	 * section: its shield "behaves exactly like the player's" and "refills three seconds after the last damage it took".
	 * The three-second wait is `UCataclysmRegeneration::ShieldRefillDelaySeconds`, unchanged.
	 */
	static constexpr float EnergyShieldRegenShareOfMaximum = 0.2f;

	/**
	 * Whether the anti-stun-lock rule "a boss cannot be stunned at all"
	 * applies to this enemy.
	 *
	 * DERIVED, NEVER SET. Section VI of `docs/Cataclysm_GDD_v2.md` states the
	 * rule and `UCataclysmSkillEffects::ApplyStun` is its one caller. The
	 * Python model's copy is `is_boss_rarity` in
	 * `sim/cataclysm_sim/enemy_stats.py`.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Enemy")
	bool IsBoss() const { return RarityStep >= FirstBossRarityStep; }

	/**
	 * Writes the whole designed stat block onto the attributes, if they are
	 * ready for it. Safe to call repeatedly and safe to call too early.
	 *
	 * Called from every setter above and from InitAbilityActorInfo, so it does
	 * not matter which happens first.
	 *
	 * PUBLIC SO A TEST CAN CALL IT, which is the same reason
	 * ACataclysmBruteCharacter::ResolveBody is public. Whether InitAbilityActorInfo
	 * runs at all depends on how the world was built, and it does not run for an
	 * actor spawned into a world from UWorld::CreateWorld -- so a test that
	 * spawned an enemy and read its crit chance would read the attribute set's
	 * own default and could not tell that apart from the values never being
	 * applied. Measured: before this was public, two of the three tests in
	 * CataclysmEnemyAttributeTests.cpp failed for exactly that reason.
	 *
	 * `Caller` NAMES WHO ASKED, for the warning it writes when it runs after the creature's first frame in combat
	 * (`bEnteredCombat`): it writes every starting figure again, health included. Added after the owner's seventh play of the Psyker's fight, 2026-12-06, when the owner saw its boss bar refill during a Psychic Nova and the log could not say why.
	 *
	 * `bCallerPutsHealthBack` IS TRUE ONLY FOR A CALLER THAT WRITES HEALTH AND SHIELD BACK AFTERWARDS
	 * (`RewriteCommandedFiguresKeepingHealth`), so no refill reaches play and the warning would be a false alarm. The
	 * coordinating session's ruling of 2026-12-20: without it a thrall in combat logged it at every gear change that moved
	 * its commander's minion health.
	 */
	void ApplyStartingAttributes(const TCHAR* Caller = TEXT("a caller that did not name itself"),
								 bool bCallerPutsHealthBack = false);

	/**
	 * WHILE ONE OF THESE STANDS, `ApplyStartingAttributes` WRITES NOTHING, and as the last one goes it writes once, if
	 * it was asked to. For a caller that sets several figures of one creature in a row: every setter ends by writing the
	 * whole block, about twenty attributes, and only the last of those writes counts.
	 *
	 * FOR `ACataclysmDungeonGameMode::ApplyDesignedStats`, which set each creature of a floor with four or five such
	 * writes. Measured 2026-12-21 at `4851beb2e`: they were 15.5% of the time of the 58 tests of `Cataclysm.DungeonMode.`.
	 *
	 * NOTHING BETWEEN MAY READ THE ATTRIBUTES, which still hold what they held before. The fields the setters store
	 * are set at once, as ever. A call that puts health back afterwards (`bCallerPutsHealthBack`) is never held back.
	 */
	struct FFiguresWrittenOnce
	{
		explicit FFiguresWrittenOnce(ACataclysmEnemyCharacter& InCreature);
		~FFiguresWrittenOnce();
		FFiguresWrittenOnce(const FFiguresWrittenOnce&) = delete;
		FFiguresWrittenOnce& operator=(const FFiguresWrittenOnce&) = delete;

		ACataclysmEnemyCharacter& Creature;
	};

	/**
	 * Multiplies this creature's maximum health from now on, and fills it. Issue #1715:
	 * a thrall takes its commander's minion health, set by `UCataclysmCommand::Subjugate`.
	 *
	 * IN THE PRODUCT `ApplyStartingAttributes` WRITES, so a later rewrite of the creature's
	 * figures -- a rule raising its rung -- keeps it rather than dropping it.
	 *
	 * @param NewMultiplier  1.0 for none; below zero is read as zero
	 */
	void SetCommanderHealthMultiplier(float NewMultiplier);

	/** See `SetCommanderHealthMultiplier`. */
	float GetCommanderHealthMultiplier() const { return CommanderHealthMultiplier; }

	/**
	 * A THRALL'S FIGURES FOLLOWING ITS COMMANDER, WITHOUT A REFILL: the starting health, attack damage and armour a take
	 * gives (`SetHealth`, `SetAttackDamage`, `SetArmour`) and the commander's health multiplier, written together and
	 * applied once, with its health and energy shield then put back where they stood, held at the new maximums. The
	 * player's own rule for a maximum that moves: a rise heals nothing and a fall takes what no longer fits. The
	 * minions-update-live slice, step 3, 2026-12-20; called by `UCataclysmNecromancerArmy::ThrallStep`.
	 *
	 * @param NewMaxHealth     below or at zero keeps the figure it has
	 * @param NewAttackDamage  below zero keeps the figure it has
	 * @param NewArmour        below zero keeps the figure it has
	 * @param NewMultiplier    the commander's `minion_health` multiplier; below zero is read as zero
	 */
	void RewriteCommandedFiguresKeepingHealth(float NewMaxHealth, float NewAttackDamage, float NewArmour,
											  float NewMultiplier);

	/**
	 * The row of `game/Data/WeaponSkills.csv` of the skill that took this creature as a thrall, read at the take, or
	 * None. Issue #2764, slice 2b, by the coordinating session's judgement 3 (accepted 2026-11-19): "Subjugate's thralls
	 * credit Subjugate". Set by `UCataclysmSummonSkill::Possess` once the creature is taken; while it is commanded, what
	 * its blows take from a creature credits this row (`CataclysmSkillEffectsLevels::RowToCredit`). None for a creature
	 * no levelling skill took.
	 */
	FName TakenBySkillRow;

	/**
	 * What a thrall's blow on a creature is multiplied by: the level factor of the skill that took it
	 * (`UCataclysmSkillLevels::DamageFactor`), READ ONCE AT THE TAKE, as a summoned minion's is at its summoning. Issue
	 * #2764, slice 2b, by the owner's ruling of 2026-11-19 ("Yes, they scale too") and judgement 4. Applied in
	 * `UCataclysmSkillEffects::ApplyHit` while the creature is commanded. 1 for a creature no levelling skill took.
	 */
	float TakenLevelFactorOnCreatures = 1.0f;

	/**
	 * What `SetAttackDamage` was last given: the creature's own attack damage, before its rarity's scale, the floor
	 * rules' multipliers and any rule's addition. A save records it (#753, Group 2).
	 */
	float GetStartingAttackDamage() const { return StartingAttackDamage; }

	/** What `SetHealth` was last given: the maximum before rarity and modifiers. A save records it (#753). */
	float GetStartingMaxHealth() const { return StartingMaxHealth; }

	/** What `SetArmour` was last given: the armour before its rarity's scale. A save records it (#753). */
	float GetStartingArmour() const { return StartingArmour; }

	/**
	 * Gives this creature the fighting figures `From` carries now: its rung, its attack damage, armour, evasion,
	 * critical strike, resistance and energy shield share, its damage type, the modifier rows it carries, every rule's
	 * part of its damage, and the attack interval it has now. Then writes them onto the attributes, as a spawner's
	 * setters do. Issue #3037, the Psyker's Mirror Split (P3): each of its bodies "is the Psyker".
	 *
	 * NOT ITS HEALTH, which the caller sets: a body holds a share of the Psyker's, not the whole of it.
	 *
	 * A COPY OF WHAT IT CARRIES, NOT A SECOND DRAW FROM ITS ROW, so whatever raised `From` after it was placed -- a
	 * dungeon's contributions to a Cataclysm boss (slice S4), a floor rule's part of its damage -- is carried across
	 * without being applied a second time. The coordinating session's ruling of 2026-12-04: the bodies "copy whatever
	 * the Psyker carries", and nothing that strengthens the boss as it spawns is called on them.
	 *
	 * A FIELD ADDED TO THIS CLASS THAT CHANGES HOW A CREATURE FIGHTS BELONGS HERE TOO.
	 * `tools/tests/test_a_split_body_copies_what_the_psyker_carries.py` fails for any field named `Contributed...` this
	 * does not copy, which is the shape slice S4's are named in.
	 */
	void TakeTheStatsOf(const ACataclysmEnemyCharacter& From);

	/** What `SetPlacedDamageMultiplier` set, 1 when nothing did. A save records it (#753). */
	float GetPlacedDamageMultiplier() const { return DamageMultiplierFrom(PlacedDamageSource); }

	/**
	 * Makes this creature an illusion, or stops it being one.
	 *
	 * SAFE BEFORE OR AFTER `BeginPlay`, like `SetAttackDamage` and for the same
	 * reason: it recomputes through `ApplyStartingAttributes`, which refuses to
	 * write an attribute whose set is not registered yet and is called again once
	 * it is.
	 *
	 * THE DAMAGE IS THE ONLY THING IT CHANGES WHEN IT IS CALLED AS THE CREATURE IS
	 * PLACED, which is where Illusory Enemies calls it. `ApplyStartingAttributes`
	 * also sets health and the energy shield to their maximums, so called on a
	 * wounded creature this would heal it; this comment said the damage was the
	 * only thing it changed, without that condition, until issues #1820 and #41.
	 * See `bIsAnIllusion`, and `SetPlacedDamageMultiplier` and
	 * `SetTimeAliveDamageMultiplier` for the routes that change the damage alone.
	 *
	 * NO ACCESS SPECIFIER ADDED AROUND THIS, DELIBERATELY. The section in force
	 * here is the `public:` opened at the top of the class, which
	 * `ApplyStartingAttributes` above is already in; a `public:` and a closing
	 * `private:` would have made every member declared after this point private,
	 * which compiles for a while and then fails somewhere unrelated.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetIsAnIllusion(bool bNowAnIllusion);

	/**
	 * Whether this creature is an illusion.
	 *
	 * THE FIELD ITSELF IS PROTECTED, like `StartingAttackDamage` and every other
	 * designed figure beside it, and `BlueprintReadOnly` on it grants Blueprint
	 * access rather than C++ access. The automation tests read this instead.
	 *
	 * THE FIRST BUILD OF THIS CHANGE FAILED ON EXACTLY THAT. Three lines in
	 * `CataclysmDungeonModifierEffectsTests.cpp` read the field directly and got
	 * `error C2248: cannot access protected member`. The access section had been
	 * checked -- for `ApplyStartingAttributes`, which is public from the top of
	 * the class -- and not for the field, which sits in a protected section
	 * beginning hundreds of lines later. Checking one declaration's section says
	 * nothing about another's.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Enemy")
	bool IsAnIllusion() const { return bIsAnIllusion; }

	/**
	 * Multiplies this creature's attack damage for the rule that PLACED it, and changes
	 * nothing else about it. `Death_Grave_Tide`. Issues #1820 and #41.
	 *
	 * TWO MULTIPLIERS AND NOT ONE, because two rules can act on one creature and
	 * neither may overwrite the other. A wave sets this one as it places a creature and
	 * never touches it again; `SetTimeAliveDamageMultiplier` below is written every beat
	 * by a rule that counts how long the creature has lived. `WriteAttackDamage`
	 * multiplies by both.
	 *
	 * THE ATTACK DAMAGE ALONE IS REWRITTEN, THROUGH `WriteAttackDamage`, AND
	 * `ApplyStartingAttributes` IS NOT RE-RUN. That function sets health and the
	 * energy shield to their maximums, which is right for a creature being placed and
	 * wrong for one in a fight: a rule growing a wounded creature's damage through it
	 * would heal the creature every time.
	 *
	 * A MULTIPLIER ON THE DESIGNED FIGURE, NEVER ON THE ATTRIBUTE, for the reason the
	 * maximum-health write in `ApplyStartingAttributes` gives: the attribute is
	 * rewritten from the designed figure on every recompute, so a multiplier applied
	 * to the attribute would compound. It multiplies the rarity's damage scale, an
	 * illusion still deals nothing, and a later recompute keeps it, because
	 * `ApplyStartingAttributes` writes the damage through the same helper.
	 *
	 * NOT SAVED. A creature restored from a save starts again at 1.0: the save keeps
	 * its rarity, its modifiers and its health, and not this.
	 *
	 * @param NewMultiplier  1.0 for the creature's own damage; below zero is read as zero
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetPlacedDamageMultiplier(float NewMultiplier);

	/**
	 * Multiplies this creature's attack damage for a rule that counts how long it has
	 * been alive. `Famine_Ravenous_Hoard`. Issues #1820 and #41.
	 *
	 * NAMED FOR WHERE IT COMES FROM, like `SetPlacedDamageMultiplier` above, and it was
	 * called `SetFloorRuleDamageMultiplier` until Grave Tide needed a second source. A
	 * general name holding one of two sources is what misleads the next reader.
	 *
	 * Everything the setter above says about the route, the designed figure, the
	 * illusion and the save applies here too.
	 *
	 * @param NewMultiplier  1.0 for the creature's own damage; below zero is read as zero
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetTimeAliveDamageMultiplier(float NewMultiplier);

	/**
	 * Multiplies this creature's attack damage for a rule that reads how deep the floor
	 * is. `War_March_of_Progress`. Issues #1820 and #41.
	 *
	 * NAMED FOR WHERE IT COMES FROM, like the two above, and for the reason the middle
	 * one records: a general name holding one of several sources is what misleads the
	 * next reader. This one comes from the floor's depth and from nothing else.
	 *
	 * THREE MULTIPLIERS NOW, AND THE REASON IS THE ONE THE FIRST OF THEM GIVES. Three
	 * rules can act on one creature and none may overwrite another: a Horde wave sets
	 * the placed one, Ravenous Hoard writes the time-alive one every beat, and March of
	 * Progress writes this one every beat. `WriteAttackDamage` multiplies by all three.
	 *
	 * ITS VALUE IS THE SAME FOR EVERY CREATURE ON THE FLOOR, unlike the other two, which
	 * differ per creature. It is still held per creature rather than once on the game
	 * mode, because that is what makes it survive a recompute: `ApplyStartingAttributes`
	 * rewrites the damage from the designed figure and would drop a multiplier the
	 * creature did not carry.
	 *
	 * Everything the two setters above say about the route, the designed figure, the
	 * illusion and the save applies here too.
	 *
	 * @param NewMultiplier  1.0 for the creature's own damage; below zero is read as zero
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetFloorDepthDamageMultiplier(float NewMultiplier);

	/**
	 * Multiplies this creature's attack damage while it stands near a living Golden Spire.
	 * `Celestial_Golden_Spires`. Issues #1820 and #41.
	 *
	 * THE FOURTH SOURCE, AND THE ONE THAT BUILT THE MAP: every source's figure is an entry of
	 * `DamageMultipliersBySource` under its own key, and `WriteAttackDamage` multiplies them
	 * all, as ruled on 2026-09-17. Everything the three setters above say about the route,
	 * the designed figure, the illusion and the save applies here too.
	 *
	 * @param NewMultiplier  1.0 for the creature's own damage; below zero is read as zero
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetSpireDamageMultiplier(float NewMultiplier);

	/**
	 * Multiplies this creature's attack damage by what the plague beacons left standing on earlier
	 * floors of its dungeon add. `Pestilence_Pestilent_Empowerment`. Issues #1820 and #41.
	 *
	 * A FIFTH KEY OF `DamageMultipliersBySource`. Everything the setters above say about the route,
	 * the designed figure, the illusion and the save applies here too.
	 *
	 * @param NewMultiplier  1.0 for the creature's own damage; below zero is read as zero
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetPlagueBeaconsDamageMultiplier(float NewMultiplier);

	/**
	 * Multiplies this creature's attack damage once its floor's Trial of Endurance has run out.
	 * `Celestial_Trial_of_Endurance`. Issues #1820 and #41.
	 *
	 * A SIXTH KEY OF `DamageMultipliersBySource`. Everything the setters above say about the route,
	 * the designed figure, the illusion and the save applies here too.
	 *
	 * @param NewMultiplier  1.0 for the creature's own damage; below zero is read as zero
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetTrialOfEnduranceDamageMultiplier(float NewMultiplier);

	/**
	 * Multiplies this creature's attack damage while it stands within reach of an obsidian sarcophagus.
	 * `Death_Obsidian_Sarcophagi`. Issues #1820 and #41.
	 *
	 * A SEVENTH KEY OF `DamageMultipliersBySource`. Everything the setters above say about the route,
	 * the designed figure, the illusion and the save applies here too.
	 *
	 * @param NewMultiplier  1.0 for the creature's own damage; below zero is read as zero
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetObsidianSarcophagiDamageMultiplier(float NewMultiplier);

	/**
	 * Multiplies a carrion feeder's attack damage by the carcasses eaten on its floor. `Pestilence_Carrion_Feast`.
	 * Issues #1820 and #41.
	 *
	 * AN EIGHTH KEY OF `DamageMultipliersBySource`. Everything the setters above say about the route, the designed
	 * figure, the illusion and the save applies here too.
	 *
	 * @param NewMultiplier  1.0 for the creature's own damage; below zero is read as zero
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetCarrionFeastDamageMultiplier(float NewMultiplier);

	/**
	 * Multiplies this creature's attack damage while it stands on an infection bloom's patch.
	 * `Pestilence_Infection_Bloom`. Issues #1820 and #41.
	 *
	 * AN EIGHTH KEY OF `DamageMultipliersBySource`. Everything the setters above say about the route,
	 * the designed figure, the illusion and the save applies here too.
	 *
	 * @param NewMultiplier  1.0 for the creature's own damage; below zero is read as zero
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetInfectionBloomDamageMultiplier(float NewMultiplier);

	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetInfernalBeaconsDamageMultiplier(float NewMultiplier);

	/**
	 * Multiplies the attack damage of a creature standing near a Grim Totem the player cleansed.
	 * `Death_Grim_Totems`. Issues #1820 and #41.
	 *
	 * A KEY OF `DamageMultipliersBySource` OF ITS OWN. Everything the setters above say about the route, the designed
	 * figure, the illusion and the save applies here too.
	 *
	 * @param NewMultiplier  1.0 for the creature's own damage; below zero is read as zero
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetGrimTotemsDamageMultiplier(float NewMultiplier);

	/**
	 * Multiplies the attack damage of a creature outside the player's light on a floor carrying The Blackest Shadow:
	 * its Invisible Stalker buff. `Void_The_Blackest_Shadow`. Issues #1820 and #41.
	 *
	 * A KEY OF `DamageMultipliersBySource` OF ITS OWN. Everything the setters above say about the route, the designed
	 * figure, the illusion and the save applies here too.
	 *
	 * @param NewMultiplier  1.0 for the creature's own damage; below zero is read as zero
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetBlackestShadowDamageMultiplier(float NewMultiplier);

	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetPlaguebearerDamageMultiplier(float NewMultiplier);

	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetFamishedBeastsDamageMultiplier(float NewMultiplier);

	/**
	 * Multiplies the attack damage of every creature of a dungeon in which the player took a Pact of Greed: its curse.
	 * `Demonic_Pact_of_Temptation`. Issues #1820 and #41.
	 *
	 * A KEY OF `DamageMultipliersBySource` OF ITS OWN. Everything the setters above say about the route, the designed
	 * figure, the illusion and the save applies here too.
	 *
	 * @param NewMultiplier  1.0 for the creature's own damage; below zero is read as zero
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetPactOfTemptationDamageMultiplier(float NewMultiplier);

	/**
	 * Multiplies a lair's Cursed Abomination's attack damage: `UCataclysmEmpireRun::AbominationMultiplierFor`, by the
	 * cities fallen when the lair appeared and the Abominations killed in this run. Issue #51 slice B5, moved off the placed multiplier in bundle 4.
	 *
	 * A KEY OF `DamageMultipliersBySource` OF ITS OWN, AND NOT THE PLACED ONE, BECAUSE THE FLOOR'S RULES RESET THE PLACED
	 * ONE. `GoToFloor` populates the lair's last floor, which makes the Abomination, and then applies the floor's rules,
	 * which put every creature's placed multiplier back to 1 (`ApplyFloorRulesToPlayer`, for a Horde's next wave). On
	 * the placed key the Abomination lost its damage on the floor it was made on, and kept its health. Window b4-w1
	 * found it. NOT SAVED: a load makes the Abomination again from the bound dungeon and sets this again.
	 *
	 * @param NewMultiplier  1.0 for the creature's own damage; below zero is read as zero
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Enemy")
	void SetAbominationDamageMultiplier(float NewMultiplier);

	/** What `SetAbominationDamageMultiplier` set, 1 when nothing did. */
	float GetAbominationDamageMultiplier() const { return DamageMultiplierFrom(AbominationDamageSource); }

	/** The keys of `DamageMultipliersBySource`, one per rule that changes a creature's damage. */
	static constexpr const TCHAR* PlacedDamageSource = TEXT("Placed");
	static constexpr const TCHAR* TimeAliveDamageSource = TEXT("TimeAlive");
	static constexpr const TCHAR* FloorDepthDamageSource = TEXT("FloorDepth");
	static constexpr const TCHAR* SpireDamageSource = TEXT("GoldenSpires");
	static constexpr const TCHAR* PlagueBeaconsDamageSource = TEXT("PlagueBeacons");
	static constexpr const TCHAR* TrialOfEnduranceDamageSource = TEXT("TrialOfEndurance");
	static constexpr const TCHAR* ObsidianSarcophagiDamageSource = TEXT("ObsidianSarcophagi");
	static constexpr const TCHAR* CarrionFeastDamageSource = TEXT("CarrionFeast");
	static constexpr const TCHAR* InfectionBloomDamageSource = TEXT("InfectionBloom");
	static constexpr const TCHAR* InfernalBeaconsDamageSource = TEXT("InfernalBeacons");
	static constexpr const TCHAR* GrimTotemsDamageSource = TEXT("GrimTotems");
	static constexpr const TCHAR* BlackestShadowDamageSource = TEXT("BlackestShadow");
	static constexpr const TCHAR* PlaguebearerDamageSource = TEXT("Plaguebearer");
	static constexpr const TCHAR* FamishedBeastsDamageSource = TEXT("FamishedBeasts");
	static constexpr const TCHAR* PactOfTemptationDamageSource = TEXT("PactOfTemptation");
	static constexpr const TCHAR* AbominationDamageSource = TEXT("CursedAbomination");

	/** What the source named `Source` multiplies this creature's attack damage by; 1.0 when none. */
	float DamageMultiplierFrom(const TCHAR* Source) const;

	/**
	 * Give this creature at least `Percent` evasion for a floor's rule, or 0 to take it off: Shadowy Enemies. The higher of
	 * this and its own figure is written to its evasion at once, and by every recompute of its attributes. Asked again
	 * with the same figure it does nothing.
	 */
	void SetLeastEvasionPercent(float Percent);

	/** Every source's multiplier multiplied together: what `WriteAttackDamage` applies. */
	float DamageMultiplierProduct() const;

	//~ What a rule GIVES a creature's attack damage, beside what the floor's rules multiply it by. Issue #2723.

	/**
	 * One rule's share of this creature's attack damage, in the bucket the rule's figure belongs to. Issue #2723.
	 *
	 * THE ONE RULE FOR THE ORDER, the project's three buckets (`docs/DECISIONS.md`):
	 * `(own + every Added) x (1 + every IncreasedPercent / 100) x every More x every floor multiplier`, where `own` is
	 * `OwnAttackDamage`. `AttackDamageFromParts` is that formula and `WriteAttackDamage` is its one caller that writes.
	 *
	 * WHY THESE ARE HELD HERE AND NOT WRITTEN ONTO THE ATTRIBUTE. Until #2723 Soul Harvest, Nothing Is Forgotten and
	 * Vengeful Wraiths read the attribute, added to it and wrote it back; every damage multiplier then rewrote the
	 * attribute from the creature's own figure and dropped what they had added. Held as parts, every write composes
	 * them, in either order and through a load.
	 */
	struct FRuleDamagePart
	{
		/** Flat damage, the `(base + flat)` bucket. Nothing Is Forgotten's. */
		float Added = 0.0f;

		/** An increase, the `(1 + increases)` bucket, in percent. Vengeful Wraiths' "20% increased damage". */
		float IncreasedPercent = 0.0f;

		/** A "more" of its own, a multiplier. Soul Harvest's 1 + 10% a soul. */
		float More = 1.0f;
	};

	/** The keys of the rule parts, one per rule that gives a creature attack damage. */
	static constexpr const TCHAR* SoulHarvestDamageSource = TEXT("SoulHarvest");
	static constexpr const TCHAR* NothingIsForgottenDamageSource = TEXT("NothingIsForgotten");
	static constexpr const TCHAR* VengefulWraithsDamageSource = TEXT("VengefulWraiths");
	/** Undying Will's "increased damage output", on a creature it brought back. 2026-11-24. */
	static constexpr const TCHAR* UndyingWillDamageSource = TEXT("UndyingWill");
	/** War's 1 On 1: half the attack damage of the allies it ate, flat. 2026-12-03. */
	static constexpr const TCHAR* OneOnOneDamageSource = TEXT("OneOnOne");

	/**
	 * Writes one rule's part, replacing what that rule gave before, and rewrites the attack damage. A part that gives
	 * nothing is no entry. Writing the same part twice changes nothing, so a rule may write it again after a rung change
	 * or a load without giving it twice.
	 *
	 * A CREATURE HOLDING A PLAYER'S BUILD (the Corrupted Stalker) has no designed figure to build from and takes none of
	 * the floor's multipliers (`bHoldsAPlayerBuild`). Its parts go on the build's own figure, which is read off the
	 * attribute with its parts taken off: what the three rules did to it before #2723.
	 */
	void SetRuleDamagePart(const TCHAR* Source, const FRuleDamagePart& Part);

	/** What the rule named `Source` gives this creature's attack damage; a part that gives nothing when none. */
	FRuleDamagePart RuleDamagePartFrom(const TCHAR* Source) const;

	/**
	 * This creature's own attack damage, the `base` of the three buckets: what `SetAttackDamage` was given times its
	 * rarity's damage scale, before any rule's part and any floor multiplier. For a creature holding a player's build,
	 * the build's figure with its rule parts taken off. Nothing Is Forgotten caps the void's damage at a share of it.
	 */
	float OwnAttackDamage() const;

	/**
	 * What this creature's rung multiplies its starting health, damage and armour by: its rarity's ratio over Common's
	 * (`UCataclysmEnemyRarity::ScalingFromCommon`), and for a Legendary or Herald enemy the tier's Herald and Legendary
	 * cut on health and damage (`UCataclysmEnemyScore::HeraldAndLegendaryCut`), half at tier 1. Armour takes no cut.
	 *
	 * THE ONE PLACE THE THREE WRITERS ASK, `ApplyStartingAttributes`, `RewriteAttackDamage` and `OwnAttackDamage`, so
	 * none can apply the cut while another forgets it. ALWAYS FROM THE STARTING FIGURES AND NEVER FROM AN ATTRIBUTE, as
	 * every one of them already multiplies, so a load, a rung raised twice or a rule that writes again gives the half
	 * once and never a quarter.
	 *
	 * ONLY A CREATURE ON THE MONSTERS' TEAM TAKES THE CUT, the player's enemies, which every enemy starts on. A Psyker's
	 * thrall keeps its rung's whole ratio, ruled 2026-12-16: `UCataclysmCommand::Subjugate` gives a taken creature its
	 * commander's team before it sets its figures, so it leaves the monsters' team, to the players' or to none, and
	 * takes no cut. A creature a monster commander takes stays on the monsters' team and is cut, being still the
	 * player's enemy. Coordinator, 2026-12-17, after a thrall of a commander with no team was found halved. Its own
	 * team and not its owner chain, because an enemy's summon answers to an enemy.
	 */
	void RarityScaling(float& OutHealth, float& OutDamage, float& OutArmour) const;

	/**
	 * The three buckets: `(Own + Added) x (1 + IncreasedPercent / 100) x More`, never below nothing. Issue #2723. Public
	 * and static so a test can state a figure through the same formula the game writes.
	 */
	static float AttackDamageFromParts(float Own, float Added, float IncreasedPercent, float More);

	//~ Dying. Issue #522.

	/**
	 * The clips this creature may die with, in no particular order.
	 *
	 * FILLED BY THE SUBCLASS THAT OWNS THE ART, in its ResolveBody, beside
	 * every other clip it loads. It is held on the base rather than on each
	 * creature because what is done WITH it is the same for all of them --
	 * play one, wait for it, remove the body -- and that lives in HandleDeath
	 * below.
	 *
	 * EMPTY IS THE ORDINARY CASE AND NOT A FAULT. Five of the seven vertical
	 * slice creatures have no art yet and die wearing a placeholder cylinder,
	 * which has nothing to play. Those are removed on the next tick, which is
	 * what every creature did before issue #522.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TArray<TObjectPtr<class UAnimSequence>> DeathAnimations;

	/**
	 * Where one animation in a folder lives, in full.
	 *
	 * An Unreal asset path repeats the asset's name after the package path, so
	 * a clip called `Death_A` in a folder `X` is at `X/Death_A.Death_A`. Every
	 * creature that loads a list of clips writes that out.
	 *
	 * **IT IS HERE BECAUSE TWO CREATURES HAVING THEIR OWN COPY BROKE THE
	 * BUILD.** The Imp and the Corrupted Sentinel each carried an identical
	 * `ClipPathIn` in an anonymous namespace in their own `.cpp`, which is the
	 * ordinary way to keep a helper private to one file. That works for as long
	 * as the two files are compiled separately, and Unreal merges a module's
	 * `.cpp` files into one translation unit -- so the moment both landed in the
	 * same unity blob the definitions collided with "function already has a
	 * body". It reached `development` on 2026-08-20, because UnrealBuildTool
	 * uses `git status` to decide which files to compile on their own: while
	 * either file was modified it was kept out of the blob and the collision
	 * could not happen. **The build passed for a reason that went away when the
	 * work was committed.**
	 *
	 * `tools/tests/test_no_two_files_share_an_anonymous_helper.py` is the guard
	 * that catches it on a pull request, since continuous integration never
	 * builds the C++ and so cannot catch it the way the compiler did.
	 *
	 * THE FORMAT STRING IS A LITERAL AND HAS TO BE. Unreal 5.8's
	 * `FString::Printf` takes a `TCheckedFormatString`, which cannot be built
	 * from a `const TCHAR*` variable, so the folder and the name are arguments
	 * and the shape is fixed inside this function.
	 */
	static FString ClipPathIn(const TCHAR* Folder, const TCHAR* Name);

	/**
	 * What the death clip's draw is salted with, so it is not the draw the
	 * drops came from.
	 *
	 * BOTH ARE SEEDED FROM THE SAME TWO FACTS -- this creature and the moment
	 * it died -- because those are the only two facts available, and two
	 * streams from one seed answer identically. Without a salt, which clip a
	 * creature fell with would move in step with what it dropped.
	 *
	 * THE VALUE ITSELF MEANS NOTHING. Any constant that is not zero separates
	 * the two streams; this one is arbitrary and is written down rather than
	 * typed inline so that nobody reads it as a designed number.
	 */
	static constexpr int32 DeathDrawSalt = 0x5EAD;

	/**
	 * Keeps the modifier draw off the drop and death streams.
	 *
	 * THE SAME REASON THE DEATH SALT ABOVE EXISTS. All three seed from this
	 * creature's identity and the world clock, so without a salt each two draws
	 * made in the same frame would run the same stream and the modifiers a
	 * creature carried would be decided by the same numbers as the way it fell
	 * over. The value itself means nothing.
	 */
	static constexpr int32 ModifierDrawSalt = 0x30D1;

	/**
	 * Draws the modifiers this creature's rung carries, into `ModifierRows`.
	 *
	 * **CALLED BY A SPAWNER AND NOT BY `SetRarityStep`, AND THAT WAS A BUG
	 * ONCE.** It was inside the setter until 2026-09-05, which was tidy and
	 * wrong: a draw is random, so any test that spawned two creatures, set the
	 * same rung on both and compared them could fail depending on what each
	 * drew. `Cataclysm.Enemy.RarityScalesWhicheverOrderTheSpawnerSetsItIn` did
	 * exactly that -- one creature drew Titanic Resolve and came out with half
	 * again the health of the other -- and it failed only sometimes, which is
	 * worse than failing always.
	 *
	 * SO IT IS THE SAME SHAPE AS THE RARITY ROLL ITSELF.
	 * `ACataclysmGameMode::RarityStepFor` rolls a rung and the spawners call it;
	 * `SetRarityStep` only sets what it is given. This is the modifier half of
	 * that split.
	 *
	 * SAFE TO CALL TWICE. It only ever adds up to the shortfall, so a second
	 * call at the same rung adds nothing and a call after the rung was raised
	 * adds the difference.
	 *
	 * @param FromTheFloor  the stream's seed when the floor's population pass is
	 *                      placing this creature, so the same dungeon seed builds
	 *                      the same modifiers (#2669); nought, every creature made
	 *                      during play, draws from its identity and the clock.
	 *                      `SetModifierSeedForTests` wins over both.
	 */
	void DrawModifiersForRarity(int32 FromTheFloor = 0);

	/**
	 * The names of the status effects this creature's own abilities apply or grant, as `game/Data/StatusEffects.csv`
	 * names them. `DrawModifiersForRarity` draws no modifier of the same name: the design's rule "An innate ability
	 * must not duplicate a modifier its own Cataclysm can roll" (`docs/Cataclysm_GDD_v2.md`, the Succubus).
	 *
	 * HELD AT THE DRAW AND NOT ONLY IN THE DESIGN DATA SINCE 2026-11-25. Until a creature took its dungeon's
	 * Cataclysm (slice B3 of the Death and War plan) a creature's Cataclysm was its archetype's, and
	 * `tools/tests/test_enemy_abilities.py` closed the clash in the data: an innate ability could not use an effect
	 * its own Cataclysm's modifiers named, which closed Abyssal Aura and Infernal Brand to the Demonic creatures. A
	 * Succubus in a War dungeon is a War creature, and its Dominion grants Commander, which `War_Commander` names. So
	 * the draw now leaves out every modifier of the creature's pool whose name is one of these, for whatever
	 * Cataclysm the creature belongs to. Empty for every creature with no innate effect, which draws as it always did.
	 */
	virtual TArray<FString> InnateEffectNames() const { return TArray<FString>(); }

	/**
	 * How long since an aura modifier on this creature last pulsed, in seconds.
	 *
	 * PUBLIC BECAUSE `UCataclysmEnemyModifiers::AuraStep` KEEPS IT, and that is
	 * a static on a separate class for the reason every rule about modifiers is:
	 * the arithmetic can then be tested by passing numbers in. The alternative
	 * was making the helper a friend of this class to reach one float.
	 *
	 * NOT SAVED AND NOT REPLICATED. It is at most one second of drift in when a
	 * burn is refreshed.
	 */
	float SecondsSinceAuraPulse = 0.0f;

	/**
	 * True when the floor's Field Medic rule chose this creature.
	 *
	 * WHAT SETS IT. `ACataclysmDungeonGameMode::PopulateFloor` marks one
	 * creature per floor when the floor carries `War_Field_Medic`. Nothing
	 * else writes it, and a creature spawned anywhere else is never a medic.
	 *
	 * A FLAG RATHER THAN A MODIFIER ROW, AND THAT IS DELIBERATE. Being a
	 * medic is a **dungeon** rule, from `game/Data/DungeonModifiers.csv`,
	 * while `ModifierRows` above holds keys from
	 * `game/Data/EnemyModifiers.csv`. Putting a dungeon key into that array
	 * would leave a reader looking it up in the wrong table and finding
	 * nothing. `SightRadiusMultiplier` on the shared character base is the
	 * same shape for the same reason: a per-floor decision written onto the
	 * creature at spawn.
	 *
	 * NOT SAVED. A floor restored from a save re-runs its rules.
	 */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bHealsAlliesForTheFloorRule = false;

	/**
	 * Whether Demonic Guide made this creature the floor's guide, where the rule sends it, and whether it waits for
	 * the player. Issues #1820 and #41.
	 *
	 * WRITTEN BY `ACataclysmDungeonGameMode` AND READ BY THE BRAIN, which walks a guide to `GuideDestination` unless
	 * it waits, and does nothing else: it notices nobody and chooses no ability. A guide also takes no hostile action;
	 * see `TakesNoHostileAction`.
	 *
	 * NOT SAVED. A floor restored from a save re-runs its rules.
	 */
	bool bGuidesThePlayerForTheFloorRule = false;
	FVector GuideDestination = FVector::ZeroVector;
	bool bGuideWaits = false;

	/**
	 * THE GUIDE'S WALK SPEED, in cm/s, which `RefreshWalkSpeed` gives a guide IN PLACE OF its designed speed and every
	 * multiplier on it: `UCataclysmDungeonModifierEffects::DemonicGuideWalkShareOfPlayer` of the player's own walk
	 * speed, written at every step by `ACataclysmDungeonGameMode::StepDemonicGuide` through `SetGuideWalkSpeed`. A guide
	 * is not a combatant, so no floor rule, Elite modifier or ailment moves it. 0, the default, for every creature that
	 * is not a guide, which `RefreshWalkSpeed` then walks as before. Issue #2790. NOT SAVED, as the three above are not.
	 */
	float GuideWalkSpeedCmPerSecond = 0.0f;

	/** Sets `GuideWalkSpeedCmPerSecond` and writes the walk at once, through `RefreshWalkSpeed`. Issue #2790. */
	void SetGuideWalkSpeed(float CmPerSecond);

	/**
	 * Funereal Procession's bearer: whether it is one of the six, whether it is in its place at the coffin now, where
	 * that place is, and whether somebody has struck it since `ACataclysmFunerealProcession` last looked. Issue #3025.
	 *
	 * WRITTEN BY `ACataclysmFunerealProcession` AND READ BY THE BRAIN, which walks a bearer in its place to `CoffinPlace`
	 * and does nothing else: it notices nobody and takes no hostile action. A bearer that fights is an ordinary creature.
	 * NOT SAVED: the walk's record holds who is left, and the floor places them again.
	 */
	bool bIsAPoleBearer = false;
	bool bBearsTheCoffin = false;
	bool bStruckAsABearer = false;
	FVector CoffinPlace = FVector::ZeroVector;

	/** The walk of a bearer in its place, in cm/s, in place of its own, as a guide's is. 0 for everybody else. */
	float CoffinWalkSpeedCmPerSecond = 0.0f;
	void SetCoffinWalkSpeed(float CmPerSecond);

	/**
	 * Draws this creature as an Echo of the Past: ghostly and partly see-through. The owner, 2026-12-02 (issue #3041,
	 * split from #3033): echoes are "drawn at a ghostly, partly see-through opacity".
	 *
	 * EVERY SLOT OF EVERY MESH IT CARRIES -- its body and any weapon or prop -- gets its own dynamic instance of
	 * `GhostMaterialPath`, with `GhostTint` and `GhostOpacity` set, as the Corrupted Stalker's copies are tinted
	 * (`ACataclysmCorruptedStalkerCharacter::WearTheCopiesTint`). A weapon left opaque would float solid beside a
	 * ghost. The material is built by `tools/generate_ghost_material.py`.
	 *
	 * Returns how many slots it changed: nought when the material cannot be loaded, which is logged once, or when the
	 * creature has no mesh with a slot, which a creature whose art is absent has not.
	 */
	int32 WearTheGhostLook();

	/** Built by tools/generate_ghost_material.py: unlit, translucent, used with skeletal meshes. */
	static const TCHAR* GhostMaterialPath;

	/** The material's two parameters, named by that script. */
	static const FName GhostTintParameter;
	static const FName GhostOpacityParameter;

	/** A pale blue grey, sRGB B4C8DC, set on every echo; the material's own default is the same. A judgement. */
	static const FLinearColor GhostTint;

	/**
	 * How opaque an echo is where its surface faces the camera; its silhouette is drawn at twice this. A judgement:
	 * enough to show the floor behind it, and the creature's shape still reads. The material's default is the same.
	 */
	static constexpr float GhostOpacity = 0.35f;

	/**
	 * Whether Echoes of the Past raised this creature as an echo of the last floor's dead, whom it moves in on, and how
	 * close it comes. Issue #2740, the owner's ruling of 2026-11-18.
	 *
	 * WRITTEN BY `ACataclysmDungeonGameMode` AND READ BY THE BRAIN, as Demonic Guide's three fields above are. An echo's
	 * brain stands it still while `EchoMovesInOn` is none, which is until the game mode has seen it notice the player
	 * and again once it has struck; while it is set, it walks the echo in until the echo stands within
	 * `EchoMovesInToCm` of them, and stops. It notices nobody of its own, chooses no ability and makes no swing: the
	 * game mode makes the echo's one attack. An echo also takes no hostile action; see `TakesNoHostileAction`.
	 *
	 * `EchoMovesInToCm` IS THE ECHO'S REACH AGAINST THE PLAYER, at most `UCataclysmDungeonModifierEffects::
	 * EchoesMostAwayCm` for an echo that walks and in full for one that cannot (`EchoesStrikeWithinCm`), set by the
	 * game mode as the echo notices them. `EchoStandsWithinItsStrike` is the one test of it that both read, so the
	 * brain stops where the game mode strikes.
	 *
	 * NOT SAVED. A load raises the echoes still to come afresh; see `ACataclysmDungeonGameMode::WalkStateNow`.
	 */
	bool bIsAnEchoOfThePast = false;

	/**
	 * Blood Bond's bonded elite, set by the game mode when it bonds and cleared before the player's death kills it and
	 * when the bond is released at a floor or wave change. It makes the elite nobody's target (issue #3029,
	 * `IsNeverATarget`); `HandleDeath` refuses a creature that is nobody's target, so the flag must be cleared before
	 * the death. NOT SAVED, as the bond itself is not: a load bonds afresh.
	 */
	bool bBloodBonded = false;
	TWeakObjectPtr<AActor> EchoMovesInOn;
	float EchoMovesInToCm = 0.0f;

	/**
	 * Whether this echo stands close enough to `EchoMovesInOn` to strike: the floor-plane distance no more than
	 * `EchoMovesInToCm` plus `ACataclysmEnemyController::ContactToleranceCm`, the tolerance the brain's own reach test
	 * adds. False with nobody to move in on. Issue #2740.
	 */
	bool EchoStandsWithinItsStrike() const;

	/**
	 * How long since a creature carrying Phasewalker last teleported.
	 *
	 * PUBLIC FOR THE REASON `SecondsSinceAuraPulse` ABOVE IS: the rule that
	 * reads it is a static on `UCataclysmEnemyModifiers`, so that the
	 * arithmetic can be tested by passing numbers in.
	 */
	float SecondsSincePhase = 0.0f;

	/**
	 * The timers and the sigil the remaining Demonic modifiers keep.
	 *
	 * PUBLIC FOR THE REASON THE TWO ABOVE ARE: the rules that read them are
	 * statics on `UCataclysmEnemyModifiers`, so the arithmetic can be tested
	 * by passing numbers in rather than by building a fight.
	 *
	 * A SIGIL IS A POINT AND A COUNTDOWN RATHER THAN AN ACTOR, because it has
	 * no art and nothing else in the game needs to find one. Whoever is about
	 * to die asks whether a friendly caster's sigil covers it.
	 *
	 * THE CHARM STAMP IS NEGATIVE UNTIL THE FIRST ONE, so a creature can
	 * charm immediately rather than waiting out a cooldown it never started.
	 */
	float SecondsSinceSacrifice = 0.0f;
	float SecondsSinceSigil = 0.0f;
	float SecondsSinceInfernoCharge = 0.0f;

	/**
	 * Inferno Charge's channel: the seconds still to stand before the charge,
	 * zero when not channelling, and the lane fixed when the channel began.
	 * Issue #1560.
	 *
	 * THE MARKER AND THE PATH ARE HELD WEAKLY because each one destroys itself
	 * when its own time is up. The path is read by tests, which have nothing
	 * else to look at, as the Hellhound's `LastLaneLeftBurning` is.
	 */
	float InfernoChannelSecondsLeft = 0.0f;
	FVector InfernoChargeFrom = FVector::ZeroVector;
	FVector InfernoChargeTo = FVector::ZeroVector;
	TWeakObjectPtr<class ACataclysmTelegraphMarker> InfernoChargeMarker;
	TWeakObjectPtr<class ACataclysmGroundZone> LastInfernoPathLeftBurning;

	/** Whether this creature is standing in Inferno Charge's channel now. */
	bool IsChannellingInfernoCharge() const
	{
		return InfernoChannelSecondsLeft > 0.0f;
	}

	float SigilSecondsLeft = 0.0f;
	FVector SigilCentre = FVector::ZeroVector;
	float CharmLastAppliedAt = -1.0f;

	/**
	 * Whether this creature's Infernal Brand is exploding at this moment.
	 * Issue #1534.
	 *
	 * TRUE ONLY WHILE `UCataclysmEnemyModifiers::BrandOnHit` DEALS THE
	 * EXPLOSION, which is one function call: the explosion is an instant blow,
	 * resolved inside the call that applies it. What it stops is the explosion
	 * branding its own target. The explosion is an ordinary blow from this
	 * creature, so the target's attribute set hands it straight back to
	 * `BrandOnHit`, and without this it would add a stack to the count it had
	 * just spent.
	 *
	 * ON THE CREATURE RATHER THAN ON THE BLOW. Retaliation solves the same kind
	 * of loop with a flag in `FCataclysmHitDelivery`, but that flag has to cross
	 * to the defender as a gameplay tag and be read back there. Only this
	 * creature's own `BrandOnHit` ever needs to know, and it is on the stack
	 * while the answer matters.
	 */
	bool bInfernalBrandExploding = false;

	/**
	 * The two marks the dungeon game mode gives a creature it brought back for Haunting or Undying Will, written
	 * 2026-11-24. The Death modifiers' clocks, which any wearer keeps, are on `ACataclysmCharacterBase` since issue
	 * #2899. NEITHER IS SAVED.
	 */
	bool bIsASpectralCopy = false;
	bool bRisenByUndyingWill = false;

	/**
	 * What the War modifiers keep on the creature, written 2026-11-25 ahead of their window, public and unsaved for
	 * the reasons the Death modifiers' fields above give.
	 *
	 * Battle Cry's clock; Artillery Barrage's clock, the seconds a volley in the air has left (nought when none is),
	 * where its shells will land and the circles drawn for them (held weakly: each marker removes itself when its time
	 * is up); and how many allies Phalanx counted on its last step, which its damage reduction is written from.
	 */
	float SecondsSinceBattleCry = 0.0f;
	float SecondsSinceArtilleryBarrage = 0.0f;
	float ArtilleryShellsSecondsLeft = 0.0f;
	TArray<FVector> ArtilleryShellsAt;
	TArray<TWeakObjectPtr<class ACataclysmTelegraphMarker>> ArtilleryShellMarkers;
	/** The shells seen falling onto those circles in the last of the warning (`ACataclysmProjectile::FallOnto`). */
	TArray<TWeakObjectPtr<class ACataclysmProjectile>> ArtilleryShellsFalling;
	int32 PhalanxAlliesCounted = 0;

	/**
	 * What War's 1 On 1 keeps on the creature, 2026-12-03, unsaved as the fields above are. See
	 * `UCataclysmEnemyModifiers::OneOnOneRow`.
	 *
	 * The seconds its warning has left (nought when none is running), where the arena will stand, the player it was
	 * called on, and its circle; whether it has been called (it is called once, and never again); the arena standing
	 * now (held weakly: it removes itself at its end); and the maximum health it gained by eating its allies, which
	 * `ApplyStartingAttributes` adds after every recompute, as `SetRuleDamagePart` keeps the damage.
	 */
	float OneOnOneWarningSecondsLeft = 0.0f;
	FVector OneOnOneCentre = FVector::ZeroVector;
	TWeakObjectPtr<AActor> OneOnOnePlayer;
	TWeakObjectPtr<class ACataclysmTelegraphMarker> OneOnOneWarningMarker;
	bool bOneOnOneCalled = false;
	TWeakObjectPtr<class ACataclysmOneOnOneArena> OneOnOneArena;
	float OneOnOneAddedMaxHealth = 0.0f;

	/** What the Void's enemy modifiers keep on the creature that carries them. 2026-12-22. NOT SAVED. */
	FCataclysmVoidModifierState VoidModifierState;

	/**
	 * Writes the attribute changes this creature's modifiers ask for.
	 *
	 * CALLED LAST BY `ApplyStartingAttributes`, SO THEY WIN. Every write in that
	 * function sets a base from the archetype and the rarity, and a modifier is
	 * a change to this creature in particular. One written before the
	 * archetype's own figure would be overwritten by it on the next call, which
	 * happens every time a spawner sets anything.
	 *
	 * MAXIMUM HEALTH IS NOT DONE HERE and is the exception. It has to be applied
	 * where the health is first written, because the energy shield is computed
	 * as a share of it further down the same function.
	 */
	void ApplyModifierAttributes();

	/**
	 * The seed to draw modifiers from, for a test that needs the same draw
	 * twice.
	 *
	 * WHY A SEAM AT ALL. The ordinary seed mixes this creature's identity with
	 * the world clock, so a test cannot ask for a particular draw and cannot
	 * repeat one. Zero means nothing was said and the ordinary seed is used.
	 *
	 * THE SAME TRAP THE RARITY ROLL HAS. Seeding from an object identity makes
	 * a result depend on how many objects were made before it, so a test that
	 * pins nothing can pass alone and fail in a full run.
	 */
	void SetModifierSeedForTests(int32 Seed) { ModifierSeedForTests = Seed; }

	/**
	 * The clip this creature actually died with, once it has.
	 *
	 * READ BY TESTS, WHICH CANNOT OTHERWISE SEE WHAT WAS PLAYED. It is the
	 * same reason ACataclysmAbyssalWardenCharacter::LastPlayedAnimation
	 * exists: nothing reaches a screen under -nullrhi, so the only evidence a
	 * clip was chosen is the choice being recorded.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> DiedWith;

	/**
	 * How long this creature's body is being kept, in seconds.
	 *
	 * ZERO MEANS THE NEXT TICK, which is what a creature with no death clip
	 * gets. Recorded for the same reason DiedWith is: a timer is not visible
	 * to a test, and the difference between waiting for a clip and not waiting
	 * at all is the whole of issue #522.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float CorpseSeconds = 0.0f;

	/** What removes the body, and how long a rule asked for it to lie (`KeepTheBodyFor`) before its fall had been played. */
	FTimerHandle CorpseRemoval;
	float BodyKeptForSeconds = 0.0f;

	//~ Flinching when hit. Issue #745.
	//
	// WHAT WAS WRONG. A creature that was hit showed nothing: it kept walking, or kept standing, in the pose it was
	// in, and only the floating number and the impact burst said the blow had landed. Every Demonic creature's pack
	// ships four directional hit-reaction clips and nothing loaded them.
	//
	// THE SHAPE `DeathAnimations` ALREADY HAS: clip PATHS named by the dressed subclass, the clips loaded beside the
	// death clips in its `ResolveBody` with a null entry kept for one that is absent, and what is done with them held
	// here once for all seven. The rules -- which clip, and whether at all -- are statics on `UCataclysmHitReaction`.
	//
	// THE RULINGS OF 2026-11-02, by the coordinating session under the owner's delegation: (a) a flinch never
	// cancels or delays a wind-up or an attack, and none starts during one; (b) no flinch starts while one is
	// playing, so the clip's own length is the only rate limit; (c) the clip is the nearest of four quarters to the
	// side the blow came from; (d) only a landed hit flinches, never a damage-over-time tick; (e) nor does a creature
	// that is dead, stunned, knocked down or charging. `docs/DECISIONS.md` has the entry.

	/**
	 * The four hit-reaction clips' paths, in `ECataclysmHitDirection` order: front, back, left, right.
	 *
	 * NAMED IN THE DRESSED SUBCLASS'S CONSTRUCTOR, through `SetHitReactionClipsIn`, rather than in `ResolveBody`.
	 * That is the one difference from `DeathAnimations`, and it is for the worktree: `ResolveBody` stops at the
	 * missing body mesh before it reaches the animations, so a path named there would never be named at all without
	 * the art, and a test could not see which clip a blow chose. Named here, the choice is visible with or without it.
	 *
	 * EMPTY FOR EVERY CREATURE BUT THE SEVEN DEMONIC ONES, which refuses every flinch (`NoHitReactions`).
	 */
	TArray<FString> HitReactionClipPaths;

	/**
	 * The four clips, loaded from `HitReactionClipPaths` by `LoadHitReactionClips`, in the same order.
	 *
	 * A NULL ENTRY IS KEPT for a clip that did not load, which is every entry without the Paragon art. Dropping one
	 * would move every later clip to the wrong direction.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TArray<TObjectPtr<class UAnimSequence>> HitReactionAnimations;

	/** Names this creature's four hit-reaction clips, all in one folder, as `ClipPathIn` writes each path. */
	void SetHitReactionClipsIn(const TCHAR* Folder, const TCHAR* Front, const TCHAR* Back, const TCHAR* Left,
							   const TCHAR* Right);

	/**
	 * Loads the clips `HitReactionClipPaths` names into `HitReactionAnimations`.
	 *
	 * CALLED FROM EACH DRESSED CREATURE'S `ResolveBody`, beside its death clips, so the load happens once when the
	 * creature is dressed and never in the frame of a blow.
	 */
	void LoadHitReactionClips();

	/**
	 * Flinch away from a blow that just landed from `From`, unless something refuses it.
	 *
	 * CALLED BY `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`, ON A LANDED HIT ONLY: something arrived, to
	 * health, the energy shield or a temporary absorb, and it was not a damage-over-time tick. That is the rule the
	 * impact burst already follows (`UCataclysmImpactEffect::ShouldDrawFor`), so the flinch and the burst show the
	 * same blows. Ruled 2026-11-02, (d).
	 *
	 * RECORDS ITS DECISION BEFORE ANYTHING IS ASKED TO PLAY, the split `ACataclysmBruteCharacter::PlayInAttackSlot`
	 * makes: without the Paragon art the clip is null and nothing plays, and the direction and the path chosen are
	 * still recorded, so a test in a worktree checks the choice.
	 *
	 * @param From  where the blow came from; see `UCataclysmHitReaction::WhereTheBlowCameFrom`
	 * @return whether a flinch was chosen, whether or not a clip could be played for it
	 */
	bool FlinchFrom(const FVector& From);

	/** What `UCataclysmHitReaction::RefusalFor` is asked about this creature now. */
	FCataclysmFlinchFacts FlinchFactsNow() const;

	/** Why this creature would not flinch now, or `None` when it would. */
	ECataclysmFlinchRefusal WhyNoFlinchNow() const;

	/** Whether a flinch clip still holds this creature's body. */
	bool IsFlinching() const;

	/**
	 * Forgets the flinch playing, if any. Called first by every creature's `PlayOneShot`, so a swing, a cast or a
	 * roar that replaces a flinch on the mesh also ends it here. Ruled 2026-11-02, (a): a flinch never holds back
	 * what replaces it.
	 */
	void ForgetFlinch() { FlinchEndsAtSeconds = -1.0f; }

	/**
	 * Whether a one-shot of this creature's own -- a swing, a cast, a roar, a flinch -- still holds its body.
	 *
	 * INERT HERE: a creature with no art plays nothing. Each dressed creature answers from its own record, the one
	 * its `UpdateLoopingAnimation` already reads (`OneShotEndsAtSeconds`), or from its animation instance where a
	 * graph plays the clip. The flinch refuses while one is playing, as "attacking", ruled 2026-11-02, (a).
	 */
	virtual bool IsPlayingAOneShot() const { return false; }

	/**
	 * Plays one flinch clip the way this creature plays any one-shot, and says how long it holds the body.
	 *
	 * INERT HERE, answering zero: nothing played. Each dressed creature passes it to its own `PlayOneShot`, which is
	 * what knows whether its mesh is driven by a graph slot or in single-node mode, and which records when the clip
	 * ends so `UpdateLoopingAnimation` puts the creature's walk or idle back afterwards.
	 */
	virtual float PlayFlinchClip(class UAnimSequence* /*Clip*/) { return 0.0f; }

	/**
	 * How many flinches this creature has chosen, whether or not a clip played for them. Read by tests.
	 *
	 * A COUNT RATHER THAN A FLAG for the reason `ACataclysmBruteCharacter::AbilityMontagesStarted` gives: a second
	 * flinch where none should start leaves a flag exactly as it was.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 FlinchesChosen = 0;

	/** Which way the last flinch chosen faced. Read by tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	ECataclysmHitDirection LastFlinchDirection = ECataclysmHitDirection::Front;

	/** The path of the clip the last flinch chose, whether or not it loaded. Read by tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	FString LastFlinchClipPath;

	/** The clip the last flinch chose, or null where it did not load. Read by tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> LastFlinchClip;

	/**
	 * When the flinch playing ends, in world seconds; negative when none is. Set only when a clip really played.
	 *
	 * THIS IS THE RATE LIMIT, AND IT IS THE CLIP'S OWN LENGTH. Ruled 2026-11-02, (b): no flinch starts while one is
	 * playing, so no number of its own is needed. Without the art nothing plays and nothing is limited.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float FlinchEndsAtSeconds = -1.0f;

	/** Why the last landed blow did not flinch this creature, or `None` when it did. Read by tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	ECataclysmFlinchRefusal LastFlinchRefusal = ECataclysmFlinchRefusal::None;

	/** A stand-in body, so an enemy is visible before there is any art. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Placeholder")
	TObjectPtr<UStaticMeshComponent> PlaceholderBody;

	//~ Driven by ACataclysmEnemyController
	virtual float AttackReachCm() const override { return MeleeReachCm; }
	virtual float SightRadiusCm() const override { return NoticeRadiusCm; }

	/**
	 * How far it is from this creature's middle to the first wall towards `Way`, and at most `UpToCm`. A wall is whatever a walking
	 * body cannot pass; other creatures and the player are none.
	 */
	float RoomToward(const FVector& Way, float UpToCm) const;

	/** How much of `NeedsRoomBehindCm`, at the size it has, is missing behind it while it faces `Way`. 0 when none is. */
	float RoomMissingBehindCm(const FVector& Way) const;

	/** Where it is best set down facing: `Wished` when it has its room behind it there, else the nearest facing with the most. */
	FRotator FacingWithRoomBehind(const FRotator& Wished) const;
	virtual void AttackTarget(AActor* Target) override;

	/** Its ordinary attack, made on itself: Turned Inward of the Avatar of Madness (2026-12-22). Ordered by its controller. */
	void StrikeItself();

	/**
	 * Whether `AttackReachCm` is a CONTACT reach -- how far this creature's own blow carries from its body, designed
	 * against the player's -- rather than a range measured from its centre. Issue #2706.
	 *
	 * WHY IT IS ASKED. `ACataclysmEnemyController::ReachAgainstCm` lengthens a contact reach by how much this body has
	 * grown past its unscaled size (a rarer creature is bigger, `SetRarityStep`) and by how much wider the target is
	 * than the player. A range is not lengthened by either: a bigger body does not carry a bolt or a sweep further, and
	 * the brain chooses such an attack by comparing the centre-to-centre distance with the ability's own
	 * `MaxRangeCm` (`ChooseAbility`), so a lengthened reach would stand the creature where it may not attack.
	 *
	 * TRUE HERE: every creature whose basic attack is its own swing, `AttackTarget`. FALSE for a creature whose
	 * `AttackReachCm` is the reach of an attack measured from its centre: the Gatekeeper (Dread Cleave's sweep), the
	 * Succubus (Soulfire), the Corrupted Sentinel (Siege Bolt), and a Corrupted Stalker holding a player's build (its
	 * weapon's basic attack). Each overrides this beside its `AttackReachCm`.
	 */
	virtual bool AttackReachIsAContactReach() const { return true; }

	/** Whether nothing shows it standing on feet: stunned without a kneeling clip it then sinks as well as leaning (`FCataclysmKneel`). */
	virtual bool FloatsOrWearsARobe() const { return false; }

	/** Whether it shows that it is stunned with a movement of its own. `FCataclysmKneel` then lays nothing over it and moves nothing. */
	virtual bool ShowsItsOwnStun() const { return false; }

	/**
	 * How much this creature's body has grown past its designed size, in centimetres: `max(0, its capsule's scaled
	 * radius - its unscaled radius)`. Nought for a Common creature (scale 1) and for one with no capsule.
	 *
	 * WHY. A rarer creature is bigger: `SetRarityStep` scales the whole actor, capsule included, by the rung's
	 * `BodyScale` (game/Data/EnemyRarities.csv: Elite 1.2 ... Cataclysm Boss 2.48832), so a 48 cm body is 57.6 at Elite
	 * and 119.44 at the Cataclysm Boss rung. A figure designed from the body must grow with it.
	 *
	 * THE ONE MEASURE, ASKED BY TWO RULES. `ACataclysmEnemyController::ReachAgainstCm` lengthens a contact reach by it
	 * (issue #2706), and the three lobbed attacks that refuse a target nearer than `marked radius + own body` add it
	 * to that minimum, so the circle they mark never covers the caster's own body (issue #2716): the Brute's Rip and
	 * Toss, the Gatekeeper's Soulfall and the Corrupted Sentinel's Brimstone Mortar. The unscaled radius is the
	 * capsule's own, so no creature's designed body is written twice.
	 *
	 * NEVER BELOW NOUGHT, as #2706 ruled for the reach. No rung scales a body below 1, so nothing measured needs the
	 * clamp; it keeps a figure from ever being shortened by a body.
	 */
	float BodyGrowthCm() const;

	/**
	 * How much wider a capsule stands than it was designed: its scaled radius less its unscaled one, NEGATIVE for a body
	 * drawn smaller. `BodyGrowthCm` is this, held at nought. ONE DEFINITION OF GROWTH, which the Bone Colossus's reach
	 * reads too (2026-11-27), so `tools/tests/test_a_lob_minimum_follows_the_casters_body.py` still finds one reader of
	 * an unscaled radius in the game.
	 */
	static float CapsuleGrowthCm(const class UCapsuleComponent* Capsule);

	/**
	 * Where a save records this creature as standing (`FCataclysmSaveGather::CreatureFrom`): where it is, unless it is
	 * part-way into a movement a load does not resume. One climbing out of the ground is saved where it will stand, so it
	 * loads standing (slice 3c of the Death boss, G7).
	 */
	FVector LocationToSave() const;

	/**
	 * CLIMB OUT OF THE GROUND: put it `FCataclysmOpenGrave::ClimbDepthCm` below `StandingZ` with its walking switched off,
	 * to rise to `StandingZ` over `FCataclysmOpenGrave::ClimbSeconds`. It does nothing hostile meanwhile and can be struck
	 * throughout. THE DEATH ARENA'S RISEN DO, from their graves (slice 3c of the Death boss, G6), and since 2026-12-22 THE
	 * VOID NEXUS'S VOIDLINGS, from its dark seals: one climb, so a player reads both the same way. AN IMP takes less time
	 * (`ACataclysmImpCharacter::ClawOutOfTheGround`). `LastsSeconds` at nought is `FCataclysmOpenGrave::ClimbSeconds`.
	 */
	void BeginTheClimb(double StandingZ, float LastsSeconds = 0.0f);

	/** Steps the climb by `Seconds`: raised to its depth at that point, and ended when it is done. Its `Tick` calls it. */
	void StepTheClimb(float Seconds);

	/**
	 * Ends the climb now: at its standing height, walking again unless it is dead. The Death boss's Harvest calls it when
	 * it draws a climbing Risen (G9), and a test may.
	 */
	void EndTheClimb();

	/** Whether it is still climbing out of the ground. */
	bool IsClimbing() const { return bClimbing; }

	/** Whether more than half of its climb is still before it: nothing is written over it until then, since there is hardly a body under the words. */
	bool IsMostlyInTheGround() const;

	/** Seconds since its climb began. */
	float ClimbedSeconds() const { return ClimbSeconds; }

	/** How far below the height it will stand at it is now, in cm. */
	float ClimbDepthNow() const;

	/**
	 * A creature the floor made its medic starts nothing hostile.
	 *
	 * THE ROW SAYS SO TWICE. `War_Field_Medic` reads "It does not attack",
	 * and states its purpose as forcing the player "to prioritize a
	 * **non-threatening** enemy". A creature that burns everything standing
	 * near it is threatening even if it never swings, so the reading that
	 * satisfies the row covers the modifier auras and not only the swing.
	 * Issue #1680.
	 *
	 * ONE MARK, TWO CONSEQUENCES. The same flag makes this creature heal its
	 * allies and stops it harming anybody. They are not separable: the row
	 * describes one creature.
	 */
	virtual bool TakesNoHostileAction() const override
	{
		// AND DEMONIC GUIDE'S GUIDE, which leads the player and is no enemy of theirs. Issues #1820 and #41.
		// AND THE PLAGUEBEARER, which "doesn't directly attack you". Issues #1820 and #41.
		// AND AN ECHO OF ECHOES OF THE PAST, whose one attack the game mode makes: it may now stand on a floor for as
		// long as the player stays away, so a modifier aura or charge of its own would be a second attack. Issue #2740.
		// AND A CATACLYSM ARENA'S BOSS THAT IS STILL WAITING FOR THE PLAYER'S FIRST ACTION, which also pauses its modifier
		// rows (`bWaitsForThePlayersFirstAction`).
		// AND ONE CLIMBING OUT OF THE GROUND (`BeginTheClimb`), until it stands. AND A HOLLOW'S SLEEPING BOSS, whose modifier
		// rows would otherwise strike a player who holds a seal near him.
		// AND A BEARER OF FUNEREAL PROCESSION IN ITS PLACE AT THE COFFIN, until it is sent to fight. Issue #3025.
		return bHealsAlliesForTheFloorRule || bGuidesThePlayerForTheFloorRule || bIsPlaguebearer || bIsAnEchoOfThePast
			|| bWaitsForThePlayersFirstAction || bClimbing || bAsleepForTheFloorRule || bBearsTheCoffin;
	}

	/**
	 * Nobody's target: no minion, thrall, skill, click or floor rule finds it, and no blow lands on it. See
	 * `ACataclysmCharacterBase::IsNeverATarget`.
	 *
	 * - Demonic Guide's guide: issue #2860, the owner's play-test of 2026-11-23.
	 * - Blood Bond's bonded elite (`bBloodBonded`): issue #3029, the owner, 2026-12-02, "shouldn't be targetable by you
	 *   or your minions. It results in them just standing there attacking it forever." It also receives no ally's aura
	 *   or heal, which ask the same searches: the coordinating session's judgement, it is a modifier's creature.
	 * - An echo of the past: issue #3033, the owner, 2026-12-02, "make sure minions can't target them either". It still
	 *   strikes the player: its one strike is the game mode's own call, which asks only of its target.
	 * - Obsidian Sarcophagi's coffin answers true in its own class (issue #2996).
	 * - A Hollow's boss while it sleeps (`bAsleepForTheFloorRule`), 2026-12-23.
	 *
	 * The Reaper, a rift and the floor's other objects that cannot be hurt are still found and struck for nothing, as
	 * their own rulings have them.
	 */
	virtual bool IsNeverATarget() const override
	{
		return bGuidesThePlayerForTheFloorRule || bBloodBonded || bIsAnEchoOfThePast || bAsleepForTheFloorRule;
	}

	/**
	 * Demonic Guide's guide's body, `GuideBodyMaskBit`, which the player and what the player commands pass through and
	 * which passes through them. Issue #2861. Since 2026-12-02 the guide passes through creatures as well, both ways, by
	 * `PassesThroughEveryBody` below, which the bit alone cannot say. Every other creature answers as the base does:
	 * nought, or the commanded body once it is a thrall.
	 */
	virtual uint8 PassThroughBodyMaskBit() const override
	{
		// AND AN ECHO OF THE PAST'S, since issue #3033: the owner ruled the player walks through them. The player and
		// minions pass through it, as through the guide; a creature still blocks it (option A, the coordinating session).
		//
		// AND BLOOD BOND'S BONDED ELITE'S, since 2026-12-13: it is nobody's target (#3029), so nothing could push it, and
		// it pinned the owner in a corner ("the elite that follows you dungeon mod dude pinned me there"). Ruled by the
		// coordinating session after #3033's precedent: the player and minions pass through it as through an Echo, both
		// ways, and a creature still blocks it. `ACataclysmDungeonGameMode` refreshes the body whenever the bond is made
		// or let go.
		//
		// AND A BEARER'S OF FUNEREAL PROCESSION IN ITS PLACE, so that nobody can hold the coffin up by standing in front of it.
		return bGuidesThePlayerForTheFloorRule || bBloodBonded || bIsAnEchoOfThePast || bBearsTheCoffin
			? GuideBodyMaskBit : Super::PassThroughBodyMaskBit();
	}

	/**
	 * DEMONIC GUIDE'S GUIDE PASSES THROUGH EVERY BODY, A CREATURE'S INCLUDED, AND EVERY BODY THROUGH IT. The owner,
	 * 2026-12-02: "It should also be able to phase through you/minion/enemies/etc." This reverses, for the guide only,
	 * the 2026-11-24 judgement that a creature blocks it. An echo of the past is not included: its ruling (issue #3033,
	 * option A) keeps a creature blocking it. FUNEREAL PROCESSION'S BEARERS DO TOO while they are in their places at the
	 * coffin, and are solid again when they fight.
	 */
	virtual bool PassesThroughEveryBody() const override { return bGuidesThePlayerForTheFloorRule || bBearsTheCoffin; }
	//~ End

	// ----------------------------------------------------------------------
	// Commander, the only thing in the game that makes a creature better
	//
	// GRANTED BY FOUR THINGS, AND THIS COMMENT USED TO SAY ONE. It read "GRANTED
	// BY THE SUCCUBUS'S AURA and by nothing else today", and that was already
	// wrong when it was written. Counted on 2026-09-14:
	//
	//   ACataclysmSuccubusCharacter::PulseDominion   every ally within 8 metres
	//   UCataclysmEnemyModifiers::RallyAlliesOnDeath Horde Leader's rally
	//   UCataclysmEnemyModifiers::TimedStep          the buff a sacrifice grants
	//   the dungeon rule Celestial_Hallowed_Groundfall, every creature standing
	//                                                in one of its craters
	//
	// THE SENTENCE ABOVE THIS ONE IS STILL TRUE and is why the dungeon rule uses
	// this tag rather than inventing a buff: Commander remains the only thing in
	// the game that makes a creature better, so "empower enemies" has exactly one
	// honest reading.
	//
	// The Succubus takes the tag off again when an ally leaves its aura or when
	// it dies. The other three grant it for a stated time and let it expire.
	// This is what the tag DOES.
	//
	// THE LIST ABOVE IS DATED 2026-09-14 AND IS NOT THE LIST NOW. The dungeon
	// rule War_Commander_s_Aura grants it too, and since 2026-11-25 so does War's
	// Commander enemy modifier, from `UCataclysmEnemyModifiers::AuraStep`, for a
	// stated time. AND COMMANDER IS NO LONGER THE ONLY THING THAT MAKES A
	// CREATURE BETTER: War's Drums of War grants a buff of its own, read beside
	// this one by `DrumsOfWarMultiplier` below.
	// ----------------------------------------------------------------------

	/**
	 * How much a creature holding Commander gains, as a percentage.
	 *
	 * TWENTY, FROM THE DESIGN. `game/Data/StatusEffects.csv` and the Buffs sheet
	 * of `docs/All_Things_Cataclysm.xlsx` both state it.
	 */
	static constexpr float CommanderIncreasePercent = 20.0f;

	/**
	 * What Commander multiplies, or 1.0 when this creature does not hold it.
	 *
	 * **IT COVERS TWO STATS AND NOT EVERY STAT**, decided by the project owner
	 * on 2026-08-20. The design's own words were "20% increased stats", which
	 * does not say which; the answer is **movement speed and attack speed**.
	 * `docs/DECISIONS.md` records why the other candidates were left out, and
	 * maximum health in particular: an enemy's attributes are BASE values, and
	 * current health does not rise with the maximum, so an ally walking in and
	 * out of the field would lose health permanently from an effect meant to
	 * help it.
	 */
	float CommanderMultiplier() const;

	/**
	 * How much a creature holding Drums of War gains, as a percentage: War's Drums of War enemy modifier, "Increases
	 * nearby allies move speed and attack speed by 50%", the row's figure and the `Buff_Drums_of_War` row's. Written
	 * 2026-11-25 ahead of its window.
	 */
	static constexpr float DrumsOfWarIncreasePercent = 50.0f;

	/**
	 * What Drums of War multiplies, or 1.0 when this creature does not hold it. THE SAME SHAPE AS COMMANDER'S: the tag
	 * is the truth, granted for a stated time by `UCataclysmEnemyModifiers::AuraStep`, and it names both speeds, so it
	 * is a factor of `SpeedMultiplierWithWraithFactor` by that function's rule. A SEPARATE FACTOR FROM COMMANDER AND
	 * MULTIPLIED WITH IT, as Commander and the Vengeful Wraiths rule's increase already are: a creature holding both
	 * is 1.2 x 1.5 faster. A judgement, recorded.
	 */
	float DrumsOfWarMultiplier() const;

	/**
	 * What Cripple multiplies, or 1.0 when this creature is not crippled.
	 *
	 * THE CURSE THAT COULD NOT REACH ANYTHING UNTIL 2026-09-04. Its row in
	 * game/Data/StatusEffects.csv reads "Reduces the affected enemy's
	 * movement and attack speed by 30% for 4 seconds", and nothing in the
	 * project could change either. A player character follows the movement
	 * speed attribute; an enemy's speed is its own designed figure and the
	 * attribute reaches it nowhere. Issue #1152.
	 *
	 * THE SAME SHAPE AS Commander ABOVE, AND THAT IS THE POINT. Both are a
	 * tag on the creature and a percentage in the data, both cover movement
	 * speed and attack speed, and both are read here so a creature carrying
	 * one of each is multiplied by both rather than by whichever was checked
	 * last.
	 *
	 * THE REDUCTION IS THE ROW'S OWN Strength, read out of the Status Effects
	 * sheet rather than written here, so re-tuning the curse needs no code.
	 *
	 * ITS StrengthCap OF 80 IS REACHED AND CHECKED SINCE ISSUE #1256, and this
	 * comment said the opposite until then: "no magnitude survives the path
	 * that applies this curse... so every Cripple in the game is the designed
	 * 30%." That was true and is no longer.
	 *
	 * WHAT CHANGED IS WHERE THE FIGURE COMES FROM, not where the reduction is
	 * applied. The applier holds the strength to the row's cap and rolls the
	 * surplus into the duration, and states the capped figure on the effect;
	 * this reads that figure back and falls back to the row when an
	 * application states none.
	 *
	 * IT WAS NOT MOVED ONTO THE SHARED PATH, AND THAT IS DELIBERATE. Issue
	 * #1256 proposed filling the `MovesStat` column and deleting this
	 * function. Measured, that would have stopped the curse working:
	 * `ApplyNamedEffect` SUBTRACTS its figure from an attribute, which is
	 * right for Shred taking 10 off a resistance and wrong for a percentage;
	 * and no enemy attribute is read for speed, since walk speed is
	 * `DesignedWalkSpeedCmPerSecond * SpeedMultiplier()` and the attack
	 * interval divides by the same. The issue carries the measurement.
	 */
	float CrippleMultiplier() const;

	/**
	 * What Feasting multiplies this creature's attack RATE by, or 1.0 when it
	 * is not feasting. Issue #1720.
	 *
	 * ATTACK SPEED ONLY, WHICH IS WHY IT IS NOT IN `SpeedMultiplier` BELOW.
	 * Commander and Cripple each name BOTH movement and attack speed, so they
	 * share one function and cannot disagree. The `Buff_Feasting` row names one
	 * of the two -- "its attack speed is increased" -- and a feasting creature
	 * that also walked faster would be doing something its own row does not say.
	 *
	 * THE COUNT IS THE STACK SYSTEM'S AND THE PER-STACK FIGURE IS THE ROW'S.
	 * `UCataclysmStacks` counts Feast stacks and caps them at five; the 4% each
	 * one is worth is the `Strength` column of that row, so re-tuning it is a
	 * data change. The same split `CrippleMultiplier` above makes.
	 *
	 * NEEDS NO REFRESH CALL, unlike the walk speed. An attack interval is asked
	 * for when a blow is about to land, so a stack gained or lapsed a moment ago
	 * is already counted. `RefreshWalkSpeed` exists because a movement component
	 * holds its speed as state and has to be told.
	 */
	float FeastingMultiplier() const;

	/**
	 * The Blackest Shadow's Invisible Stalker attack speed while this creature is outside the player's light, or 1.0.
	 * Written by the dungeon game mode on the beat and read by `SecondsBetweenAttacks`, which is what a creature's swing
	 * and ability intervals come from; the AttackSpeed attribute is not read, as `WraithMultiplier` records. Issues
	 * #1820 and #41.
	 */
	float DarknessAttackSpeedMultiplier = 1.0f;

	/**
	 * WHAT THE ORDINARY DUNGEONS DEFEATED GIVE A CATACLYSM BOSS, issue #3037 slice S4, written once by
	 * `ACataclysmDungeonGameMode::GiveTheArenaBossItsContributions` and 1, 0 and 0 on every other creature. Its health,
	 * damage and armour need no field here: they are the Starting figures, which a save already records.
	 *
	 * `ContributedAttackSpeedMultiplier` is the Timed contributions' attack speed. It divides `SecondsBetweenAttacks`
	 * and nothing else: an ability's wind-up keeps its length, so a telegraph stays one a player can walk out of (the
	 * coordinating session's judgement, 2026-12-04). Not saved: a load works it out again from the run.
	 */
	float ContributedAttackSpeedMultiplier = 1.0f;

	/**
	 * The Horde contributions' creatures: this many more arrive on each call AND the most that may be alive at once
	 * rises by the same, so the cap does not take back what the call adds (the coordinating session's judgement,
	 * 2026-12-04). Read by a boss that calls, today the Gatekeeper's Call the Damned. Not saved, as above.
	 */
	int32 ContributedCreaturesPerCall = 0;

	/**
	 * Whether this boss takes its Horde contributions as more of its own mechanic, read from
	 * `ContributedCreaturesPerCall`, though it calls nothing: asked beside `FCataclysmArenaBossStrength::Calls` by the
	 * fight (`ACataclysmDungeonGameMode`) and by the empire map, so neither gives such a boss the health a boss that
	 * calls nothing takes. The Warlord's is one more Siege Standard at each Reforged for every four (slice L3 of the War
	 * boss; the coordinating session's ruling J8 of 2026-12-12).
	 */
	virtual bool TakesHordeAsMoreOfItsOwn() const { return false; }

	/**
	 * What share of its arena's health multiple this boss is given at a difficulty tier: all of it, unless its own fight
	 * already lasts longer than the others'. Read by `ACataclysmDungeonGameMode::GiveTheArenaBossItsContributions`. The
	 * Warlord's is less from tier 2 (2026-12-30).
	 */
	virtual float ShareOfTheArenasHealth(int32 DifficultyTier) const { return 1.0f; }

	/**
	 * Whether, with its target out of its reach and nothing else chosen, it swings its basic attack at the nearest other
	 * enemy inside that attack's reach: a minion beside it, say. Its other abilities stay on its target. Only the Warlord
	 * says yes: the owner, 2026-12-12, "bosses are allowed to have basic attacks. There's nothing wrong with a good sword
	 * swing against nearby enemies" (fix/warlord-play-1).
	 */
	virtual bool SwingsAtWhatIsInReach() const { return false; }

	/**
	 * Whether it has an ordinary attack besides its abilities. One that says no only waits in reach until an ability is ready,
	 * and that wait costs it nothing: its attack interval keeps counting from the last ability. The Nailer, 2026-12-24, whose
	 * nails can be held back.
	 */
	virtual bool HasAnOrdinaryAttack() const { return true; }

	/**
	 * Where it runs next to get round to `Target`'s side before an attack it holds back until it is there; false, with
	 * nothing written, when it is not circling. Asked by its brain once each thinking pass, after its abilities and
	 * before it would swing or chase (`ACataclysmEnemyController::CircleRoundTo`). Only the Rift Duelist circles, since
	 * 2026-12-21: "Circles to your side, rolls in and strikes twice" (step 5a of the Void plan).
	 *
	 * NOT CONST: the first pass that answers true is when the circling begins, and the creature remembers it.
	 */
	virtual bool CirclePlaceFor(const AActor* /*Target*/, FVector& /*OutPlace*/) { return false; }

	/**
	 * The ability level its contributions raised it to: one for every 5, of any sub-type, up to 4
	 * (`FCataclysmArenaBossStrength::AbilityLevel`). Given to every arena boss; read by the Death boss and, since slice
	 * L4 of the War boss, by the Warlord, whose level tables are the ones designed. Not saved, as above.
	 */
	int32 ContributedAbilityLevel = 0;

	/**
	 * The Volatile contributions' modifiers: `DrawModifiersForRarity` wants this many more than the rung's count. Set
	 * before that draw; the rows it draws are saved with the creature's others.
	 */
	int32 ContributedModifiers = 0;

	/**
	 * Everything acting on this creature's movement and attack speed at once.
	 *
	 * ONE FUNCTION SO THE TWO STATS CANNOT DISAGREE. Commander raises both
	 * and Cripple lowers both, so a creature that is inspired and crippled
	 * gets 1.2 x 0.7 either way rather than one stat seeing both and the
	 * other seeing one.
	 *
	 * IT IS NOT EVERYTHING ANY MORE, AND THAT IS DELIBERATE. `FeastingMultiplier`
	 * above moves the attack interval and not the walk speed, because its row
	 * names attack speed alone. The rule this function keeps is "anything naming
	 * BOTH stats belongs here", not "everything belongs here". A later effect
	 * naming both must go in this function rather than beside it.
	 */
	float SpeedMultiplier() const
	{
		return SpeedMultiplierWithWraithFactor(WraithMultiplier());
	}

	/**
	 * `SpeedMultiplier` as the creature's WALK reads it: the same factors, without the Vengeful Wraiths rule's 1.2 while
	 * something commands the creature. Issue #2793, ruled by the coordinating session on 2026-11-20: the wraith's figure
	 * is a standing multiplier from a dungeon rule that makes the player's enemies harder; a taken wraith is not the
	 * player's enemy; and the owner's rule is "equal to 1.25 of your own". Freed, it walks with the 1.2 again, because
	 * `bIsVengefulWraith` stays set.
	 *
	 * EVERY OTHER FACTOR STAYS: Commander, Cripple, Ground Down and the ailment slow are each cast, or granted by an aura,
	 * and act on a commanded creature as they act on the player. Its ATTACK rate still reads `SpeedMultiplier`, which
	 * this ruling does not touch. Read after `WalkSpeedBaseCmPerSecond`, which sets `bWalkSpeedFollowsACommander`.
	 */
	float WalkSpeedMultiplier() const
	{
		return SpeedMultiplierWithWraithFactor(bWalkSpeedFollowsACommander ? 1.0f : WraithMultiplier());
	}

	/** `SpeedMultiplier`'s factors, with the wraith's given, so the list is written once. Issue #2793. */
	float SpeedMultiplierWithWraithFactor(float WraithFactor) const
	{
		return SpeedRaisesWithWraithFactor(WraithFactor) * SpeedSlows();
	}

	/** Those of them that make it FASTER, never below 1. An immunity to slows leaves every one of them. */
	float SpeedRaisesWithWraithFactor(float WraithFactor) const
	{
		return CommanderMultiplier() * DrumsOfWarMultiplier() * WraithFactor;
	}

	/** Those of them that make it SLOWER, never above 1. An immunity to slows drops every one of them from its walk. */
	float SpeedSlows() const { return CrippleMultiplier() * GroundDownMultiplier() * AilmentSlowMultiplier(); }

	/**
	 * What rides on the ailments it carries takes off BOTH its speeds. Issue
	 * #1833, ruled 2026-10-06: "Poisoned enemies are slowed by 30%-50%". It names
	 * a slow and no one speed, so it is a factor of `SpeedMultiplier` above, by
	 * that function's own rule, and A SEPARATE SLOW: it multiplies with Cripple
	 * and Ground Down. Never below a hundredth of its speed.
	 */
	float AilmentSlowMultiplier() const;

	/**
	 * What rides on the ailments it carries takes off its MOVEMENT ALONE. Issue
	 * #1833, ruled 2026-10-06: "Bleeding enemies move 5%-10% slower". It names
	 * movement and not attacking, so it is NOT a factor of `SpeedMultiplier`: it
	 * multiplies the walk speed where the walk speed is written, and the attack
	 * interval never sees it. Feasting is the same rule from the other side.
	 */
	float AilmentWalkMultiplier() const;

	/**
	 * What its walk is multiplied by: `WalkSpeedMultiplier` and `AilmentWalkMultiplier`, and what an aura holds on it
	 * (War's Blood and Iron: an enemy's movement 15% slower, an ally's 15% faster). AN ACTOR IMMUNE TO SLOW IGNORES EVERY
	 * MOVEMENT REDUCTION, the coordinating session's ruling of 2026-11-25, AND NOTHING ELSE, its ruling of 2026-12-23: an
	 * immunity takes away only what makes slower, and every raise stays (`SpeedRaisesWithWraithFactor`, `SpeedSlows`). Until
	 * then Drums of War's 50% was dropped with the slows.
	 * The one place both walk writers (this class's `RefreshWalkSpeed` and the Brute's) ask.
	 */
	float WalkSpeedMultiplierWithSlows() const;

	/**
	 * Ground Down, the Ravager's `Ravager_capstone_100` option 1. Issue #1515,
	 * and since the owner's Ravager tree edit of 2026-12-21: "Each second an enemy
	 * stays within 4 metres of you, it moves and attacks 3% slower, up to 30%. It
	 * recovers when it leaves." It names BOTH stats, so it is a factor of
	 * `SpeedMultiplier` above, by that function's own rule.
	 *
	 * A SEPARATE SLOW, SO IT MULTIPLIES with Cripple and Commander: a crippled
	 * creature slowed by 15% is at 0.7 x 0.85. That is the genre's shape --
	 * Path of Exile's Hinder and Maim both apply, and Temporal Chains multiplies
	 * with Chill. Ruled 2026-09-24. BUT NOT WITH THE SIPHON'S SLOW: the larger of
	 * the two is the factor, as only the strongest Hinder takes effect in Path of
	 * Exile. Ruled 2026-11-25.
	 *
	 * STATE ON THE CREATURE, NOT A TAG, so nothing counts it as a debuff.
	 * `UCataclysmDebuffs::GroundDownStep` notes it on every creature within a
	 * holder's radius each step, for three steps.
	 */
	float GroundDownMultiplier() const;

	/**
	 * Note that a holder of Ground Down has this creature within its radius until
	 * the world's clock reaches `UntilSeconds`.
	 *
	 * THE SECONDS ARE COUNTED HERE, from the first note without a break, so two
	 * holders do not count them twice. WHOLE SECONDS: `PercentPerSecond` for each
	 * one stayed, `MostPercent` at the most. Once `UntilSeconds` passes with no
	 * further note the slow is gone, and the next note starts the count again.
	 */
	void NoteNearGroundDown(float PercentPerSecond, float MostPercent, float UntilSeconds);

	/**
	 * Slow both speeds by `Percent` until the world's clock reaches
	 * `UntilSeconds`: the Siphon's slow (Sapping Cold). While one runs, the larger
	 * percent holds, and the later end time is kept. Ruled 2026-09-24.
	 */
	void NoteBothSpeedsSlowed(float Percent, float UntilSeconds);

	/**
	 * The Void aura Feeding Dark, 2026-12-22: "The same happens each time a Boss within it has lost 2% of its maximum
	 * health." How many whole steps of `StepPercent` this Boss has now lost and nothing has been paid for.
	 *
	 * `HealthPercentNow` is its share of health now, and `bLostInside` whether what it lost since the last call was
	 * lost inside the aura; when it was not, the loss is noted and pays nothing. NEVER TWICE FOR THE SAME SHARE: only
	 * health below the lowest share noted yet counts, so a Boss that heals pays again only once it is below that.
	 * What is less than a step is kept for the next one. KEPT ON THE CREATURE, so switching the aura off and on
	 * changes nothing.
	 */
	int32 NoteHealthForFeedingDark(float HealthPercentNow, bool bLostInside, float StepPercent);

	/**
	 * Whether this creature, no Boss, has now fallen below half of its health for the first time a Feeding Dark noted
	 * (`UCataclysmAuraSkill::AuraPaysBelowHalfHealthPercentStat`, 2026-12-23). True once and never again, whatever it heals: the
	 * lowest share noted is the same one a Boss's losses are kept in, and is saved with the creature.
	 */
	bool NoteFellBelowHalfForFeedingDark(float HealthPercentNow);

	/** The lowest share of its health a Feeding Dark has noted, in percent; 100 before any has. Saved. */
	float LowestHealthNotedForFeedingDark = 100.0f;

	/**
	 * WHICH OF ITS KIND'S BODIES IT WEARS, counted from 0; `INDEX_NONE` for a kind with one body and until one was chosen. Chosen
	 * once: it is saved, and a load gives it back before the creature is dressed (`FCataclysmSaveApply::CreatureInto`).
	 */
	int32 WhichBody = INDEX_NONE;

	/** The share Ground Down or the Siphon takes off both speeds right now, the
	 *  larger of the two, 0 to 100. */
	float GroundDownPercentNow() const;

	/**
	 * Nowhere to Run, the Ravager's `Ravager_capstone_200` option 1. Issue
	 * #1515: "Enemies within 8 metres of you cannot move away from you. They may
	 * move toward you or around you, but not further away."
	 *
	 * Note that `Holder` holds this creature until the world's clock reaches
	 * `UntilSeconds`, within `RadiusCm` of it. `UCataclysmDebuffs::
	 * NowhereToRunStep` notes it on every creature in a holder's radius each
	 * step. The place the hold measures from starts where the creature is now.
	 */
	void NoteHeldBy(const AActor* Holder, float UntilSeconds, float RadiusCm);

	/** Whether a holder of Nowhere to Run holds this creature now. */
	bool IsHeld() const;

	/**
	 * Displacement done TO this creature: a knockback, a pull, a tether's drag.
	 * The hold measures from where it landed rather than undoing it. Ruled
	 * 2026-09-25: the rule holds the creature's OWN movement, and the design
	 * document separates displacement from what the target does.
	 */
	virtual void NoteDisplaced();

	/**
	 * NOWHERE FOR A MOMENT: not drawn, found by no search, no blow and no shot, and not walking; what is already on it goes
	 * on. False brings it back where it stands. The Psyker while it is split, the Splinterer between two tears and the
	 * Unburied in the second of its circle.
	 */
	void BeNowhere(bool bNowhere);

	/** Whether it is, which its enemies' brains ask before they go after one they were told to attack. */
	bool IsNowhere() const { return bIsNowhere; }

	/**
	 * Long Horizon of the Singularity's tree (2026-12-22): an enemy its holder moved "cannot charge, leap, dash or blink"
	 * for 3 seconds. Each later move starts them again. A BOSS KEEPS ITS OWN MOVES, so `IsKeptFromMovingItself` answers no
	 * for one. It still walks. Asked where a charge begins and at each step of one, by `MayMoveItselfTo` for a blink, and
	 * by the brain, which then chooses another ability.
	 */
	void KeepFromMovingItself(float Seconds);
	bool IsKeptFromMovingItself() const;

	/**
	 * Whether this creature may move itself to `Landing`: always when it is not
	 * held, and otherwise only when `Landing` is no farther from the holder than
	 * where it stands. Asked by a Phasewalker's step before it is made.
	 */
	bool MayMoveItselfTo(const FVector& Landing) const;

	/**
	 * Flee from `From` until the world's clock reaches `UntilSeconds`, WITHOUT
	 * being feared. The move is the one fear makes; no tag is applied, so no
	 * crowd-control rule, immunity or resistance touches it. For rules that
	 * make a creature run: The Plaguebearer and Morale Break. Called again, it
	 * replaces the point and the time.
	 */
	void FleeFrom(const FVector& From, float UntilSeconds);

	/** Stop fleeing a rule's point at once. */
	void StopFleeing();

	/**
	 * The point a rule told this creature to flee from, while it still is.
	 * @return false when no rule has it fleeing
	 */
	bool FleeSourceNow(FVector& OutFrom) const;

	/**
	 * Whether this creature stood back up under the Vengeful Wraiths floor rule.
	 *
	 * A FLAG AND NOT A TAG, WHICH IS THE OPPOSITE OF `CrippleMultiplier` BESIDE IT.
	 * Cripple is granted by an effect for a row's own duration and the ability system
	 * takes it away, so a tag is the single source of truth there and nothing has to be
	 * told. Being a wraith is permanent, given by a floor rule at the moment the creature
	 * is spawned: there is no effect to hang it on and nothing to take it away.
	 *
	 * IT SURVIVES A RUNG CHANGE BY ITSELF, which the wraith's other figures do not.
	 * `ApplyStartingAttributes` writes attributes and does not touch this, so a wraith
	 * raised a rung by Blood-Forged Champions or Volatile Evolution is still fast.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsVengefulWraith = false;

	/**
	 * Whether this creature is the Vampire Lord an obsidian sarcophagus let out, under the Obsidian
	 * Sarcophagi floor rule. Issues #1820 and #41. It puts "Vampire Lord" under the health bar.
	 *
	 * A FLAG ON A CREATURE OF THE FLOOR'S OWN KINDS, BECAUSE NO VAMPIRE LORD CREATURE EXISTS. It stands in for
	 * one, as Demon Prince's creature does for its prince, until the project owner names a creature for it.
	 * Permanent, for the reason `bIsVengefulWraith` gives.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsAVampireLord = false;

	/**
	 * Whether this creature rose out of a corpse under the Demon Prince floor rule. Issue #3027, the coordinating
	 * session's ruling of 2026-12-02. It puts "Demon Prince" under the health bar, as `bIsAVampireLord` puts its name,
	 * and its own death brings no prince (`ACataclysmDungeonGameMode::NoteDeathForDemonPrince`), as a creature risen
	 * under Dead Rising never rolls again. A FLAG ON A CREATURE OF THE SLAIN ONE'S KIND, BECAUSE NO DEMON PRINCE
	 * CREATURE EXISTS. Permanent, for the reason `bIsVengefulWraith` gives.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsADemonPrince = false;

	/**
	 * Whether this creature's brain chooses the player and nothing else: no minion, gadget, decoy or thrall, and no
	 * taunt, order or draw moves it. False for every creature but The Reaper (`ACataclysmWraithCharacter`), the owner's
	 * ruling of 2026-11-28 (issue #2988): "ONLY target the player. Right now you can distract it by throwing out a
	 * minion or gadget." Asked first by `ACataclysmEnemyController::ChooseTarget`.
	 */
	virtual bool HuntsOnlyThePlayer() const { return false; }

	/**
	 * Whether it notices whoever is within its notice distance, behind it and behind a wall too, and not only what it sees
	 * (issue #3188): a boss, and what is a part of a boss's fight and cannot turn or walk to look. 2026-12-24.
	 */
	virtual bool NoticesAllRound() const { return IsBoss(); }

	/**
	 * Whether this creature is an arena boss of a Cataclysm boss dungeon, or one of the bodies such a boss splits into.
	 * Set by `ACataclysmDungeonGameMode::NoteTheCataclysmBoss`, which marks every arena's boss when the population
	 * places it and again when a load puts it back, and copied to the Psyker's Mirror Split bodies. While it is set,
	 * `ACataclysmEnemyController::ChooseTarget` takes the nearest living player at any distance, below a taunt and above
	 * everything else. The project
	 * owner, 2026-12-05: "it should target you unless a minion/gadget/trap has a taunt effect or something that pulls aggro", and of which creatures, "Just the cataclysm bosses". NOT SAVED: a load marks it again. False for every ordinary creature and every
	 * ordinary dungeon's boss, whose targeting is unchanged.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsACataclysmArenaBoss = false;

	/**
	 * Whether this Cataclysm arena's boss is still waiting for the player's first action. The project owner, 2026-12-11:
	 * "make it so he takes no action until the player does", with no notice on screen and no pause; the coordinating
	 * session ruled it for every Cataclysm arena's boss. While it is set the boss does not move, choose an ability or
	 * strike (`ACataclysmEnemyController::Think`), its modifier rows are paused (`TakesNoHostileAction`), the Death boss's
	 * and the Psyker's own clocks do not start, and the graveyard's headstones are not stepped.
	 *
	 * Set by `ACataclysmDungeonGameMode::NoteTheCataclysmBoss`, so both a fresh floor and a load set it; cleared by
	 * `ACataclysmDungeonGameMode::WakeTheCataclysmBoss` when the player moves 50 cm, uses any ability, or anything
	 * strikes the boss (a minion's, turret's or reflect's hit counts, as the coordinating session ruled). NOT SAVED: a
	 * load waits again. False for every other creature.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bWaitsForThePlayersFirstAction = false;

	/**
	 * Whether a portal of the Portal Unleashing floor rule sent this creature. Issues #1820 and #41. It puts
	 * "Abomination" under the health bar.
	 *
	 * A FLAG ON A CREATURE OF THE FLOOR'S OWN KINDS, BECAUSE NO ABOMINATION CREATURE EXISTS. It stands in for
	 * one until the project owner names a creature for it. Permanent, for the reason `bIsVengefulWraith` gives.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsAnAbomination = false;

	/**
	 * Whether this creature is an Abomination lair's Cursed Abomination (`ACataclysmAbominationCharacter`): the boss on the
	 * last wave of a Quest dungeon Death sent. Issue #51 slice B5. It puts "Cursed Abomination" under the health bar, which tells it apart
	 * from Portal Unleashing's "Abomination" (`bIsAnAbomination`) and the Necromancer's vow (L5, the coordinating
	 * session, 2026-11-25). Set by
	 * `ACataclysmDungeonGameMode::MakeTheCursedAbomination`, again on a load. Permanent.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsTheCursedAbomination = false;

	/**
	 * What the Cursed Abomination's random gear drops are multiplied by, as its health and damage are
	 * (`UCataclysmEmpireRun::AbominationMultiplierFor`, L6). 1 for every other creature. Gold is not multiplied. Set with the flag, again on
	 * a load from the bound dungeon, so it is not saved. Issue #51 slice B5.
	 */
	float AbominationGearMore = 1.0f;

	/**
	 * Whether a Carrion Feast carcass became this creature. Issues #1820 and #41. It puts "Feeder" under the health
	 * bar. A flag on a creature of the floor's own kinds, as `bIsAnAbomination` is, for the same reason.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsACarrionFeeder = false;

	/**
	 * Whether this creature is its floor's Plaguebearer. Issues #1820 and #41. It never attacks
	 * (`TakesNoHostileAction`), stands when it is not fleeing, and says "Plaguebearer" under its bar.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsPlaguebearer = false;

	/**
	 * Which group of the floor this creature was placed in, unique across the dungeon's populations; `INDEX_NONE` for
	 * one placed in no group -- a boss, and every creature a rule brings. Issues #1820 and #41, for Morale Break.
	 *
	 * ON THE CREATURE, SO NOTHING CAN DROP IT MID-FLOOR. No `Forget*` of the game mode touches a creature's own field,
	 * and it lasts exactly as long as the creature. Written only by the floor's own population
	 * (`ACataclysmDungeonGameMode::NoteThePack`), never inside `SpawnPlacedCreature`, because rules such as Necrotic
	 * Bloom spawn copies of another population's placements, whose group numbers mean nothing on this floor.
	 *
	 * NOT SAVED. `FCataclysmSaveApply::FloorInto` restores creatures into a floor, and nothing outside the tests calls
	 * it, so no floor is restored in play. If one is, this belongs in `FCataclysmSavedCreature` beside
	 * `bRisenFromTheDead`.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 PackGroup = INDEX_NONE;

	/**
	 * The world time until which this thrall's old pack still counts it one of theirs, or below nought for none: stamped
	 * at the take by Subjugate's skill enchantment, DEM-STF-U-5, 2026-12-19
	 * (`UCataclysmSummonSkill::ThrallIgnoredByOldPackSecondsStat`). Read by `OldPackPassesOver`. Not saved.
	 */
	double IgnoredByOldPackUntilSeconds = -1.0;

	/** Whose creature its body shows it to be now, or null (`FCataclysmSkillVisuals::BeginOnTheCommanded`, which alone writes it). Not saved. */
	TWeakObjectPtr<const AActor> ShownAsCommandedBy;

	/**
	 * Whether `Searcher`, choosing whom to attack, passes over `Candidate` because the candidate is a thrall its old pack
	 * still counts one of theirs: the candidate's `IgnoredByOldPackUntilSeconds` has not run out, the searcher is on the
	 * monsters' side, and either the candidate had no pack (`INDEX_NONE`, so every monster passes over it; ruled
	 * 2026-12-19) or the searcher's `PackGroup` is the candidate's. A searcher that is not a creature has no pack. False
	 * for every candidate no stamp covers. Asked by `UCataclysmTargetCandidates::NearestHostile` and
	 * `ACataclysmEnemyController::NearestOtherWithinBasicReach`.
	 */
	static bool OldPackPassesOver(const AActor* Searcher, const AActor* Candidate);

	/** The cell at the middle of that group, where the population put its first creature. (-1, -1) with no group. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	FIntPoint PackMiddleCell = FIntPoint(-1, -1);

	/**
	 * The section of the floor this creature was placed in, or `INDEX_NONE`. Issues #1820 and #41. Ruled 2026-10-08.
	 *
	 * WRITTEN IN ONE PLACE: the loop of `ACataclysmDungeonGameMode::PopulateFloor` that puts down an ordinary floor's
	 * own creatures, from the cell each was placed on. A Gatekeeper stands on the exit and so carries the last
	 * section. A creature a rule adds later, a Horde wave's creature, and every creature on a floor with no sections
	 * carries none. Section i's barrier opens when no creature carrying i still stands, and Sacrificial Bond does not
	 * reach between two creatures whose sections a closed barrier parts. A creature with none holds no barrier and
	 * is parted from nothing.
	 *
	 * NOT SAVED, for the reason `PackGroup` gives. Put back to none on a creature that leaves the floor's list as a
	 * player's thrall, in `ClearFloorEnemies`, so the number never outlives the floor it was given on.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 FloorSection = INDEX_NONE;

	/** Whether this creature leads its group for Morale Break; it says "Leader" under its bar. Issues #1820 and #41. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsMoraleLeader = false;

	/** Whether this creature is fleeing because its Morale Break leader died; it says "Panicked". Issues #1820, #41. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsPanicked = false;

	/**
	 * The Contagion stacks this creature's touches put on the player. Issues #1820 and #41, Contagious Touch. The
	 * player's count is the sum over the living creatures, so killing this one removes exactly these: the row's "the
	 * only way to remove the debuff is to kill the enemy that applied it". It says "Infecting N" under its bar.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 ContagionStacksApplied = 0;

	/**
	 * True only while `AttackTarget` sends a Contagious Touch. `UCataclysmVitalAttributeSet` reads it off the blow's
	 * causer, as it reads Perfect Aim, and keeps nothing of the blow but whether it was evaded. Issues #1820 and #41.
	 *
	 * A FLAG ON THE CAUSER AND NOT A TAG ON THE BLOW, because a new gameplay tag is generated from the design
	 * workbook's Tags sheet (`tools/generate_gameplay_tags.py`). The blow is Instant, so it is resolved inside the
	 * call that sets and clears this.
	 */
	bool bSwingIsAContagiousTouch = false;

	/**
	 * Famished Beasts: whether the brain sends this creature to the nearest drop within reach, and how many drops it
	 * has eaten. Issues #1820 and #41. WRITTEN BY `ACataclysmDungeonGameMode` ON THE BEAT AND READ BY THE BRAIN, as
	 * Demonic Guide's flag is. It says "Gorged N" under its bar.
	 */
	bool bSeeksDropsForTheFloorRule = false;

	/**
	 * Who eats this creature: the Cursed Abomination whose Feed has chosen it. WRITTEN BY THE EATER
	 * (`ACataclysmAbominationCharacter`) AND READ BY THE BRAIN: it drops what it does and runs there. A stun, a fear or what
	 * holds its feet keeps it where it is, as on any other way.
	 */
	TWeakObjectPtr<AActor> RunsToItsEater;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 DropsEaten = 0;

	/**
	 * Whether activating a Battlefield Relic brought this creature: a spirit of a fallen warrior, which says "Spirit"
	 * under its bar. Issues #1820 and #41. A stand-in of the floor's own kinds until the owner says what a spirit is.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsARelicSpirit = false;

	/** Whether opening a Pandora's Box brought this creature in one of its waves; it says "Chaos Spawn". #1820, #41. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsAChaosSpawn = false;

	/** Whether a planted War Banner's waves brought this creature; it says "Assailant". Issues #1820 and #41. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsABannerAssailant = false;

	/** Whether Forced Tithes brought this creature for a tithe refused or unpaid; it says "Angel". Issues #1820, #41. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsATitheAngel = false;

	/**
	 * Whether this creature is one that already died and was brought back. Issues
	 * #1820 and #41.
	 *
	 * THE PROJECT OWNER'S DECISION OF 2026-09-17: "a creature that is revived or
	 * resurrected is marked, and its second death drops no loot and grants no
	 * experience." So one kill is paid for once. Set by the Celestial Divine
	 * Resurgence floor rule on every creature it raises, and by Vengeful Wraiths on
	 * every wraith: that row's own words are that the kill "stands back up", which
	 * was ruled under the owner's delegation on 2026-09-23 to be a revival.
	 *
	 * A GUARD, AN ARRIVING WAVE OR ANY OTHER NEW CREATURE IS NOT MARKED. It never
	 * died, so its first death pays in full -- the owner's own example.
	 *
	 * PERMANENT, FOR THE REASON `bIsVengefulWraith` GIVES: nothing takes it away, and
	 * a rung change does not touch it.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bRisenFromTheDead = false;

	/** The empire tree's MARKED PREY: the one enemy of this floor the map marks, which drops two more items. Saved. */
	bool bIsMarkedPrey = false;

	/** The empire tree's ENDLESS RANKS has stood this one up, one rank higher: it pays, and does not rise again. Saved. */
	bool bRoseOneRankHigher = false;

	/** Whether this dead enemy is to rise by Endless Ranks, once it has been drawn
	 *  (`ACataclysmDungeonGameMode::RisesAgain`); unset until its death asks. */
	TOptional<bool> RisesByEndlessRanks;

	/** What The High Roller and The Collector's Decree make this boss pay, once it has been drawn
	 *  (`ACataclysmDungeonGameMode::BossPayOf`); unset until its death asks. */
	TOptional<FIntPoint> BossPayDrawn;

	/** Keeps this dead body where it lies for so long from now, whatever its fall lasts: for one that is to rise again. */
	void KeepTheBodyFor(float Seconds);

	/**
	 * THE DEAD BODY GETS UP AGAIN: its own fall played backwards over `Seconds`, growing meanwhile to the size `ToRung` has,
	 * so that the enemy that takes its place stands as it stands and is as large. Nothing else is seen of it. A body without
	 * a fall of its own only grows.
	 */
	void GetUpAgain(float Seconds, int32 ToRung);

	/** How long its fall lasts, once it is falling; nought for a body without one. */
	float FallSeconds() const;

	/** How often its size is written while it gets up: every picture, or nearly. */
	static constexpr float GrowsEverySeconds = 0.016f;

	/**
	 * Whether a dungeon rule raised this creature mid-floor in answer to the player: the
	 * Unstable Portal's Warden or a Trick or Treat pair. Issues #1820 and #41.
	 *
	 * ITS DROPS ARE MARKED, and a marked drop rolls nothing for Trick or Treat when clicked,
	 * so a trick's pair cannot start another trick. Set by the dungeon game mode as it adds
	 * the creature to `CreaturesRaisedByARule`.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bRaisedByARule = false;

	/**
	 * Whether this creature holds a player's build: the Corrupted Stalker (issue #1308). While it does, neither
	 * `ApplyStartingAttributes` nor `RewriteAttackDamage` writes anything, so no archetype setter and no floor's damage
	 * rule running afterwards can undo the build. The diagnostic window w54d (2026-10-25) measured one setter taking a
	 * build's armour from 416.1 to 0 and its crit from 0 to 5. Set by `ACataclysmCorruptedStalkerCharacter::WearTheBuild`.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bHoldsAPlayerBuild = false;

	// ----------------------------------------------------------------------
	// What a death pays -- three hooks, 2026-10-25, issue #1308 layer 3
	// ----------------------------------------------------------------------

	/**
	 * The rung this creature's death pays as: the Enemy Score its experience is, and the drop row its materials and
	 * magic find come from. Its own rung, unless a subclass pays as another. The Corrupted Stalker pays as a Boss while
	 * it stands at the Common rung, ruled by the coordinating session on 2026-10-25: a Boss's rung would also double its
	 * body and make it immune to stun, fear and execution, among other things.
	 */
	virtual int32 RarityStepItPaysAs() const { return RarityStep; }

	/** How many random gear items its death drops: -1, the default, rolls the drop row's; 0 drops none. */
	virtual int32 RandomGearDropsGiven() const { return -1; }

	/** What its death drops besides the drop row's roll, when its death pays. Nothing, unless a subclass wears gear.
	 *  `MagicFind` is the kill's, before this creature's own is added, as `SpawnDropsFor` is given it. */
	virtual void DropWhatItWore(UWorld* World, const FVector& At, FRandomStream& Stream, float MagicFind) {}

	/**
	 * Whether no damage reaches this creature's health, shield or mana: The Reaper, which
	 * cannot die. Issues #1820 and #41.
	 *
	 * ITS BLOWS STILL RESOLVE. Evasion, block and the announcement run as for any creature;
	 * `UCataclysmVitalAttributeSet` empties what the blow would have dealt, and puts a
	 * write straight to health back to the maximum. Set by the dungeon game mode as it
	 * raises the creature, and by nothing else.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bCannotBeHurt = false;

	/**
	 * Whether no damage reaches this creature now: it cannot be hurt, or Death's Spectral Shift has it out of
	 * existence (2026-11-24), or a floor's rule has it asleep. What `UCataclysmVitalAttributeSet` reads where it
	 * empties a resolved blow. Its health clamp asks the fields apart, because the Reaper is held at its maximum
	 * and a phased or sleeping creature where it is.
	 */
	bool TakesNoDamage() const
	{
		return bCannotBeHurt || SpectralShiftSecondsLeft > 0.0f || bAsleepForTheFloorRule;
	}

	/**
	 * Whether it sleeps for a floor's rule: the boss of a Hollow's last floor, until the floor's seals are shut. It does
	 * nothing (`UCataclysmSkillEffects::CannotAct`), is nobody's target and takes no damage. The coordinating session,
	 * 2026-12-23. A FIELD OF ITS OWN and not `bCannotBeHurt`, which other rules read as "a creature a rule made
	 * unhurtable": subjugation refuses it, Divine Wrath's beam passes it. Written by the dungeon game mode
	 * (`SettleTheHollowsBoss`) on every beat, and by nothing else. Not saved: the seals are, and they decide it.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bAsleepForTheFloorRule = false;

	/** Its rule will let it wake within moments: it still sleeps by the rules and may begin to rise. Asked again each beat. */
	virtual void BeginsToWake() {}

	/** Whether it stood on an army's floor of War's siege at the start. Written once the floor is populated and by a load; the game mode counts them. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bOfTheSiegesArmy = false;

	/** Whether it came in a wave of a Hollow's seal. Written as it rises and by a load; the game mode counts them. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bFromAHollowsWave = false;

	/**
	 * Whether this creature's death is to pay nothing: a Blood Bond's elite, which dies because
	 * the player did, and a Plague Convergence creature, which a clock sent. Issues #1820 and
	 * #41. Set by the dungeon game mode -- on the elite immediately before its death, on a
	 * convergence creature as it spawns -- and by a creature that calls others during its fight:
	 * the Gatekeeper on the Imps of Call the Damned (issue #3051), a taken one's included.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bDiesUnpaid = false;

	/**
	 * Whether a free creature called this one onto a dungeon's floor during the fight: an Imp of the Gatekeeper's Call the
	 * Damned. Issue #3051. It is what a save knows a called creature by (`ACataclysmDungeonGameMode::RaisedByOf`), so a
	 * load puts it back as one, still paying nothing. Set by `ACataclysmDungeonGameMode::NoteACalledCreature` and by a
	 * load, and by nothing else; false for an Imp a taken Gatekeeper calls, which is no creature of the floor.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bCalledOntoTheFloor = false;

	/** The point `FleeFrom` last named, and the clock time it lasts until. */
	FVector FleeingFrom = FVector::ZeroVector;
	float FleeUntilSeconds = -1.0f;

	/** `LastAttackUsed` before the creature has attacked at all. */
	static constexpr int32 NoAttackYet = -2;

	/** `LastAttackUsed` when the last attack was the ordinary one, which is not an ability. */
	static constexpr int32 OrdinaryAttackUsed = -1;

	/**
	 * The last attack this creature made: `NoAttackYet` (-2) before any, `OrdinaryAttackUsed`
	 * (-1) for its ordinary attack, or an index into `EnemyAbilities()` (0 or more) for an
	 * ability. Issues #1820 and #41, for Echoes of the Past.
	 *
	 * WRITTEN BY `ACataclysmEnemyController` AT THE THREE PLACES IT ATTACKS: the ordinary
	 * attack, an ability that lands after its wind-up, and one that lands at once. Only
	 * abilities are announced as skills used, so no listener could tell an ordinary attack
	 * from an ability's blow; this field is where the difference is kept.
	 */
	int32 LastAttackUsed = NoAttackYet;

	/**
	 * Whether Plague Harbingers chose this creature: it lays a disease trail as it walks, and
	 * killing it clears the trail and weakens the creatures near it. Issues #1820 and #41.
	 *
	 * WRITTEN BY `ACataclysmDungeonGameMode` AND READ UNDER THE HEALTH BAR, where
	 * `UCataclysmCombatOverlay::StatusLineFor` says "Harbinger", so the player can tell which
	 * creature to kill. Cleared when it dies and when the next floor or wave is placed.
	 */
	bool bPlagueHarbinger = false;

	/**
	 * Whether this creature holds a piece of Infernal Seals' seal. Issues #1820 and #41. WRITTEN BY
	 * `ACataclysmDungeonGameMode` AND READ UNDER THE HEALTH BAR, where `UCataclysmCombatOverlay::StatusLineFor` says
	 * "Seal Bearer". Cleared when its piece is given.
	 */
	bool bIsASealBearer = false;

	/** Which quarter of the Infernal Seal it carries, 0 to 3; read only while it is a bearer. */
	int32 SealQuarter = 0;

	/**
	 * Whether this creature's death pays the player loot and experience. False for a
	 * creature `bRisenFromTheDead` marks, and for one `bDiesUnpaid` marks. Asked by
	 * `HandleDeath`, and nothing else
	 * about a death changes: the notice is still sent and every rule still hears it.
	 */
	bool PaysForItsDeath() const { return !bRisenFromTheDead && !bDiesUnpaid; }

	/**
	 * Credits `Amount` of health removed from this creature to the player's skill of row `SkillRow`, so its death can
	 * split its experience among the skills that hurt it (`ACataclysmPlayerState::GrantSkillExperience`). Issue #2764.
	 * Called by `UCataclysmSkillEffects::ApplyHit` for a levelling skill's direct hit; nothing at or below zero, and no
	 * row, is recorded.
	 */
	void NoteHealthRemovedBySkill(FName SkillRow, float Amount);

	/** The health each of the player's skills has removed from this creature, by skill row. Issue #2764. */
	const TMap<FName, float>& GetHealthRemovedBySkill() const { return HealthRemovedBySkill; }

	/**
	 * The health the experience split is measured against: the creature's maximum health now. Issue #2764. A creature
	 * that healed may have lost more than this in all, and the split then measures against the larger of the two, so the
	 * skills' shares never pass the whole kill.
	 */
	float MaxHealthForTheSkillSplit() const;

	/**
	 * What being a wraith does to this creature's movement and attack speed.
	 *
	 * HERE AND NOT WRITTEN ONTO TWO ATTRIBUTES, and that was measured rather than chosen.
	 * A creature's attack rate is `DesignedSecondsBetweenAttacks()` over
	 * `SpeedMultiplier()` and its walk speed is `DesignedWalkSpeedCmPerSecond` times the
	 * same, so NEITHER reads the `AttackSpeed` or `MovementSpeed` attribute. A floor rule
	 * writing those attributes on a creature does nothing at all, which is what the
	 * automation test for the row's three stats found. `SpeedMultiplier` above states the
	 * rule this follows: "anything naming BOTH stats belongs here".
	 */
	float WraithMultiplier() const;

	/**
	 * Seconds between this creature's attacks BEFORE any buff.
	 *
	 * **THIS IS THE ONE A CREATURE OVERRIDES**, not `SecondsBetweenAttacks`
	 * below, which is `final` so that the mistake is a compile error rather than
	 * a creature that silently ignores every buff. Five creatures overrode the
	 * other one before Commander had a magnitude, and every one of them would
	 * have opted itself out without a word.
	 */
	virtual float DesignedSecondsBetweenAttacks() const
	{
		return AttackIntervalSeconds;
	}

	/**
	 * Seconds between this creature's attacks, buffs included.
	 *
	 * DIVIDED RATHER THAN MULTIPLIED, because this is an INTERVAL and the buff
	 * is a speed. 20% more attack speed is 2.6 seconds becoming 2.167, not 3.12.
	 *
	 * `final`. See `DesignedSecondsBetweenAttacks` above.
	 */
	virtual float SecondsBetweenAttacks() const override final
	{
		// DIVIDED BY EVERYTHING AT ONCE. Commander's 1.2 shortens the
		// interval and Cripple's 0.7 lengthens it, which is what a reduction
		// in attack SPEED means for an INTERVAL.
		//
		// AND FEASTING, WHICH THE WALK SPEED DOES NOT GET. Its row names
		// attack speed alone. See `FeastingMultiplier`.
		//
		// AND THE BLACKEST SHADOW'S INVISIBLE STALKER, FOR THE SAME REASON: its row
		// names attack speed and not movement. See `DarknessAttackSpeedMultiplier`.
		//
		// AND A CATACLYSM BOSS'S TIMED CONTRIBUTIONS, issue #3037 slice S4. See `ContributedAttackSpeedMultiplier`.
		//
		// AND THE AVATAR OF MADNESS' SHORT TEMPERS, on an enemy that is mad because of that character.
		return DesignedSecondsBetweenAttacks()
			/ (SpeedMultiplier() * FeastingMultiplier() * FMath::Max(0.01f, DarknessAttackSpeedMultiplier)
			   * FMath::Max(0.01f, ContributedAttackSpeedMultiplier) * UCataclysmMadness::AttackSpeedMultiplierOf(this));
	}

	/**
	 * How fast this creature walks BEFORE any buff, in centimetres per second.
	 *
	 * READ OFF THE MOVEMENT COMPONENT IN BeginPlay rather than declared per
	 * creature, because every creature already sets `MaxWalkSpeed` in its own
	 * constructor and a second copy of that number would be one that could
	 * disagree. Zero until BeginPlay has run.
	 *
	 * BUT A CREATURE HOLDING A PLAYER'S BUILD NAMES NO SPEED OF ITS OWN and writes this on every frame from its build's
	 * movement speed, since 2026-12-21: `ACataclysmCorruptedStalkerCharacter::RefreshWalkSpeed`.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float DesignedWalkSpeedCmPerSecond = 0.0f;

	/** Ground Down: since when a holder has been near without a break, until when
	 *  that counts, both in world seconds, and the slow it has reached. Issue #1515. */
	float GroundDownSince = 0.0f;
	float GroundDownUntil = -1.0f;
	float GroundDownPercent = 0.0f;

	/** Percent of its maximum health lost inside a Feeding Dark and not paid for yet, less than one step. Not saved. */
	float UnpaidForFeedingDarkPercent = 0.0f;

	/** The Siphon's slow of both speeds and when it ends, in world seconds. */
	float BothSpeedsSlowedPercent = 0.0f;
	float BothSpeedsSlowedUntil = -1.0f;

	/**
	 * Nowhere to Run's hold. Issue #1515. Who holds this creature, until when,
	 * within what radius; where it stood when the hold last measured it; and,
	 * during a charge, how far from the holder the charge began, -1 for none.
	 */
	TWeakObjectPtr<const AActor> HeldBy;
	float HeldUntil = -1.0f;
	float HeldRadiusCm = 0.0f;

	/** When `KeepFromMovingItself` ends, in world seconds; negative means never set. */
	float KeptFromMovingItselfUntilSeconds = -1.0f;
	FVector HeldLastLocation = FVector::ZeroVector;
	float HeldChargeStartCm = -1.0f;

	/**
	 * Take back whatever this creature's own movement since the last frame
	 * carried it farther from its holder. Run every frame after the charge
	 * advances. Walking and roaming are put back to the distance they had; a
	 * charge may pass through the holder but ends no farther than it began.
	 * The distance before is measured from where the holder stands NOW, so a
	 * holder walking away never drags a creature after it.
	 */
	void HoldAgainstMovingAway();

	/**
	 * Bring this creature's walk speed back into line with the buffs it holds.
	 *
	 * WHY WALK SPEED NEEDS THIS AND ATTACK SPEED DOES NOT. An interval is asked
	 * for each time the brain thinks, so it can be computed on demand. Walk
	 * speed is a STORED number the movement component reads every frame, so
	 * something has to write it when the buff lands and when it lapses.
	 *
	 * CALLED FROM Tick, so it is self-correcting. The Succubus takes the tag
	 * away explicitly in every path it controls, but an effect that simply
	 * expired would otherwise leave a creature walking fast for ever. One tag
	 * lookup a frame is a hash lookup and a comparison.
	 *
	 * PUBLIC SO A TEST CAN DRIVE IT WITHOUT TICKING A WORLD.
	 *
	 * NAMED FOR WHAT IT WRITES RATHER THAN FOR ONE OF ITS INPUTS, since
	 * 2026-09-04. It was `RefreshCommanderBuff` and it now applies the
	 * Cripple curse as well, so a name saying "commander" would send the
	 * next reader looking in the wrong place. Issue #1152.
	 *
	 * VIRTUAL SINCE 2026-09-24, FOR THE BRUTE. It has a second designed speed
	 * for chasing and writes its walk itself; overriding this is what makes
	 * every caller -- Tick, the Vengeful Wraiths rule, a test -- reach that
	 * code rather than the base's, which the Brute's own write would then
	 * undo. Issue #1515, found while building Ground Down.
	 *
	 * AND A COMMANDED CREATURE WALKS FROM ITS COMMANDER'S SPEED, since issue #2793: see `WalkSpeedBaseCmPerSecond`.
	 */
	virtual void RefreshWalkSpeed();

	/**
	 * The walking speed this creature's hastes and slows multiply, in centimetres a second: 1.25 times its commander's
	 * speed while something commands it (`UCataclysmCommand::CommandedWalkSpeedCmPerSecond`), and otherwise
	 * `UncommandedCmPerSecond` -- its designed speed, or for the Brute its chase or walk speed. Issue #2793, the
	 * owner's ruling of 2026-11-20.
	 *
	 * IT RECORDS WHICH IT USED, in `bWalkSpeedFollowsACommander`. That is how `RefreshWalkSpeed` knows to put a
	 * creature designed at nought back to nought when nobody commands it any more, and how a jog clip's rate knows to
	 * follow the speed the creature walks at. PUBLIC SO A TEST CAN DRIVE IT.
	 */
	float WalkSpeedBaseCmPerSecond(float UncommandedCmPerSecond);

	/**
	 * The speed it was designed for in what it does now, in centimetres a second, before anything hastens or slows it. One speed for
	 * most; a Hellhound prowls until it has noticed somebody.
	 */
	virtual float DesignedSpeedNowCmPerSecond() const { return DesignedWalkSpeedCmPerSecond; }

	/**
	 * The play rate of a clip that goes over the floor, for the size this creature has: `RateAtCommonSize` divided by the
	 * actor's scale, and only then held between the two limits. A rarer creature is larger (`BodyScale` in
	 * game/Data/EnemyRarities.csv, up to 2.488) and its stride grows with it, while its speed does not.
	 *
	 * EVERY LOOP THAT MOVES THE FEET ASKS THIS: through `JogPlayRateAtItsWalkingSpeed`, or itself when it works its rate out.
	 */
	float StepRateAtItsSize(float RateAtCommonSize, float MinimumPlayRate, float MaximumPlayRate) const;

	/**
	 * Whether an animation Blueprint moves its legs, so that no clip of ours has a rate to set: the Brute's and the Corrupted
	 * Stalker's. The whole mesh then plays at `StepRateAtItsSize` while it walks (`LetItsGraphStepAtItsSize`).
	 */
	virtual bool AGraphMovesItsLegs() const { return false; }

	/**
	 * Slows its mesh to its size while it walks and no blow, wind-up or flinch plays, and gives it back its own pace after. EVERYTHING
	 * THE MESH PLAYS GOES AT THAT RATE, and a blow has to land when it is said to, so a blow is never slowed. Nothing for a creature
	 * whose legs no graph moves. Called each frame from `Tick`. PUBLIC SO A TEST CAN CALL IT.
	 */
	void LetItsGraphStepAtItsSize();

	/** Whether the mesh's pace is ours now: a stunned enemy's is stopped by another rule, which must not be undone. */
	bool bItsGraphStepsAtItsSize = false;

	/**
	 * Where a shot of its leaves it when it is aimed there: the middle of its body, unless its class says otherwise. The class
	 * fires from it, and what a quick cast begins with is drawn there (`UCataclysmCastEffect::PlaceFor`). 2026-12-24.
	 */
	virtual FVector ShotLeavesFrom(const FVector& AimedAt) const { return GetActorLocation(); }

	/**
	 * A jog clip's play rate for the speed this creature walks at now. Untaken, `DesignedPlayRate` unchanged. While
	 * something commands it, `DesignedPlayRate` scaled by its walking speed over `DesignedSpeedCmPerSecond` and clamped
	 * to `MinimumPlayRate` and `MaximumPlayRate`. Issue #2793: a Hellhound thrall walking at 5.75 metres a second must
	 * not play its jog at the rate that fits 7.5, or its feet slide.
	 *
	 * SCALED FROM THE DESIGNED RATE RATHER THAN WORKED OUT AGAIN, because each creature divides by its own clip's
	 * authored speed and only it knows that figure; the designed rate already holds it, and the rate is in proportion
	 * to the speed.
	 *
	 * AND WHILE A CHARGE RUNS, scaled by the charge's speed instead, clamped the same way. Issue #2809.
	 *
	 * IN EACH CASE AT ITS SIZE (`StepRateAtItsSize`): "unchanged" is what a Common creature plays.
	 */
	float JogPlayRateAtItsWalkingSpeed(float DesignedPlayRate, float DesignedSpeedCmPerSecond,
									   float MinimumPlayRate, float MaximumPlayRate) const;

	/** Whether the walking speed last worked out came from a commander rather than this creature's own design.
	 *  Written by `WalkSpeedBaseCmPerSecond`. Issue #2793. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bWalkSpeedFollowsACommander = false;

	// ----------------------------------------------------------------------
	// Phases
	//
	// ONE CREATURE HAS THEM AND EVERY CREATURE CAN. The Gatekeeper is the only
	// enemy the design gives phases to, and putting the machinery here rather
	// than on that one class costs nothing -- a creature that leaves
	// `PhaseHealthFractions` empty is in phase 1 for ever, which is what every
	// ability's default phase of 1 already assumes.
	// ----------------------------------------------------------------------

	/**
	 * The health fractions at which each later phase begins, highest first.
	 *
	 * `PHASE_TRANSITIONS["Gatekeeper"]` in
	 * `sim/cataclysm_sim/enemy_abilities.py` is `(0.60, 0.30)`: N entries make
	 * N+1 phases, so two entries mean three phases, beginning at full health,
	 * at 60% and at 30%.
	 *
	 * **HEALTH AND NOTHING ELSE.** The research recorded with issue #354 in
	 * `docs/DECISIONS.md` found no shipped ARPG boss whose phases are triggered
	 * by a timer; a timer appears only as a fail-window inside a transition.
	 *
	 * EMPTY FOR EVERY CREATURE BUT THE BOSS, which is what keeps them all in
	 * phase 1.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TArray<float> PhaseHealthFractions;

	virtual int32 CurrentPhase() const override { return PhaseReached; }

	virtual void HealthChanged() override;

	/**
	 * Work out which phase this creature's health puts it in, and move to it.
	 *
	 * **IT ONLY EVER GOES FORWARD.** A creature healed back above a threshold
	 * keeps the phase it reached. Nothing heals a creature today -- see the note
	 * in `ApplyStartingAttributes` about why a creature has no regeneration --
	 * so this is a guard against a future healer rather than a live case. It is
	 * written that way because a boss that un-learned an ability mid-fight is
	 * exactly what "phases add, they do not take away" forbids, and because a
	 * fight that oscillated across a threshold would flicker its whole rotation.
	 *
	 * PUBLIC SO A TEST CAN DRIVE IT WITHOUT DEALING DAMAGE.
	 *
	 * @return whether the phase changed
	 */
	bool RefreshPhase();

	/**
	 * On a boss, write one fight-log line when the cuts on what it deals change: each cut by name and percent, from
	 * `UCataclysmAbilitySystemComponent::DamageCutsDescription`, and one line when the last of them ends. Nothing is
	 * written while nothing changes, nor before the first cut. Ruled by the coordinating session after the owner's
	 * seventh play of the Psyker's fight, 2026-12-06, when every blow the Psyker sent was 0.8 of its designed share and
	 * the log did not say why.
	 *
	 * Called each frame from `Tick`. PUBLIC SO A TEST CAN CALL IT, because no automation test ticks a world.
	 *
	 * @return whether it wrote a line
	 */
	bool NoteDamageCutsIfChanged();

	/** The cuts the last such line named; empty before the first and after the last ends. */
	FString DamageCutsLogged;

	/**
	 * One line saying a boss's health: its phase, its health and maximum, and its energy shield if it has any. Written
	 * on every phase change (`RefreshPhase`) and every `BossHealthLineIntervalSeconds` in combat (`NoteCombatFrame`).
	 * Added after the owner's seventh play of the Psyker's fight, 2026-12-06, when the owner saw its boss bar refill during a Psychic Nova and the log could not say why. `Why` says which.
	 */
	FString BossHealthLine(const TCHAR* Why) const;

	/**
	 * WHERE A BOSS'S BODY IS AND WHETHER IT IS SEEN, measured (2026-12-30). The owner, 2026-12-27, of the fight against
	 * War's last boss in tier 4: "he glitched out and went invisible". The fight's log could not say whether he was
	 * hidden, in the floor, drawn away from where the rules had him, or simply not drawn: nothing wrote any of it.
	 */
	struct FBodySeen
	{
		bool bActorHidden = false;
		bool bMeshHidden = false;
		/** The smallest of the drawn body's three scales in the world. */
		float SmallestScale = 1.0f;
		/** Whether a floor was found under or over its feet, within `BossBodyFloorLookCm` either way, and how far they stand
		 *  over it, in cm: below nought is in the floor. */
		bool bFloorFound = true;
		float FeetOverTheFloorCm = 0.0f;
		/** How far the drawn body lies from where it rests on the capsule, in cm, beyond what a slide, a fall on its back
		 *  and a stunned body's sag account for. */
		float AstrayCm = 0.0f;
		/** How far it is turned from how it rests there, in degrees, beyond the same three. A body left tilted turns
		 *  round its feet, which is where it is measured, so it lies 0 cm away. */
		float TurnedDegrees = 0.0f;
		/** How far a slide has it drawn from the capsule now, in cm, which is meant (`FCataclysmBodySlide`). */
		float SlidCm = 0.0f;
		/** How large its bones are drawn against the pose it was made in, in percent: the middle one of them all, so a
		 *  weapon or a finger scaled away by a clip does not count and a body scaled at its root does. */
		float SizePercent = 100.0f;
		/** How far the middle of its bones, as they are drawn, lies from the middle of the pose the body was made in, in cm
		 *  of the world. THE COMPONENT CAN REST ON THE CAPSULE WHILE A CLIP HAS THE BONES ELSEWHERE: Greystone's
		 *  `Ability_Ultimate` lifts the root bone 39 m, which at the Warlord's size is 98 m, and `AstrayCm` read 0. */
		float BonesAwayCm = 0.0f;
		/** How high the body stands as it was made, in cm of the world: its highest bone over its lowest, times its
		 *  scale. What `BonesAwayCm` is held to grows with it (`BonesMayBeAwayCm`). Nought: not measured. */
		float StandsHighCm = 0.0f;
		/** Seconds since the body was last drawn on the screen. */
		float UnseenForSeconds = 0.0f;
		/** For how many seconds its capsule's middle has stood within the first player's screen without a break; nought
		 *  when it does not, or with no player's view. */
		float OnScreenForSeconds = 0.0f;
		/** How far its target stands, in cm; below nought with none. */
		float TargetCm = -1.0f;
	};

	/** The kinds of thing that can be wrong with it, one bit each. Plain numbers and no enum, which the header tool reads badly inside a class. */
	static constexpr uint32 BodyActorHidden = 1;
	static constexpr uint32 BodyMeshHidden = 2;
	static constexpr uint32 BodyMeshScaledAway = 4;
	static constexpr uint32 BodyOverNoFloor = 8;
	static constexpr uint32 BodyInTheFloor = 16;
	static constexpr uint32 BodyHighOverTheFloor = 32;
	static constexpr uint32 BodyAstray = 64;
	static constexpr uint32 BodyTurned = 128;
	static constexpr uint32 BodyWrongSize = 256;
	static constexpr uint32 BodyNotDrawn = 512;
	static constexpr uint32 BodyBonesAway = 1024;

	/** The measurement, now. */
	FBodySeen BodySeenNow() const;

	/**
	 * WHICH KINDS of it should not be, as the bits above; nought when all is as it should be. THIS IS WHAT A LINE
	 * IS WRITTEN FOR, and not the words, which hold running numbers: until the second reader's finding of 2026-12-30 the
	 * words were compared, so a boss off the screen for over a second wrote nearly a line a frame. A BODY HIDDEN ON
	 * PURPOSE (the Psyker's Mirror Split hides the actor) is named once: what is hidden is not also "not drawn".
	 */
	static uint32 KindsWrongWith(const FBodySeen& Seen);

	/** The same in words, with the numbers, or nothing when all is as it should be. */
	static FString WhatIsWrongWith(const FBodySeen& Seen);

	/**
	 * How large a body's bones are drawn against the pose it was made in, in percent: the middle one of all of them.
	 * `Drawn` are the bones in the body's space as they are drawn now, `MadeIn` each bone against its parent as the body
	 * was made, `Parents` each one's parent or -1. A clip that holds scale tracks can draw a body small, large or not at
	 * all while the component's own scale stays 1 and nothing is hidden. (Greystone's `Ability_Ultimate`, which the
	 * Warlord plays as stone, was thought to on 2026-12-30 and does not: measured, no bone of it changes its size. It
	 * lifts its root 39 m, which `BonesMiddleAwayCm` sees.) 100 for a body without bones, or whose three lists differ in
	 * length.
	 */
	static float BonesSizePercent(TConstArrayView<FTransform> Drawn, TConstArrayView<FTransform> MadeIn,
								  TConstArrayView<int32> Parents);

	/**
	 * How far the middle of a body's bones lies from the middle of the pose it was made in, in cm of the body's own
	 * space, before its scale. The same three lists as `BonesSizePercent`. THE MIDDLE OF ALL OF THEM, so no bone's name
	 * is needed, and a root or a pelvis moved away moves it whole. ARMS THAT HOLD MOST OF A BODY'S BONES MOVE IT TOO:
	 * 34 of the Prime Helix's 60 bones are its arms and fingers, and both arms thrown over its head take the middle
	 * 271 cm away while its pelvis moves 54 (measured 2026-12-30). So how far is too far is counted in the body's
	 * standing height (`BonesMayBeAwayCm`). 0 for a body without bones, or whose three lists differ in length. A clip
	 * is read with it as well (`Cataclysm.ClipBody.`), so a drawn body and a clip are held to one measure.
	 */
	static float BonesMiddleAwayCm(TConstArrayView<FTransform> Drawn, TConstArrayView<FTransform> MadeIn,
								   TConstArrayView<int32> Parents);

	/** How high a body stands in the pose it was made in, in its own cm: its highest bone over its lowest. `MadeIn` and
	 *  `Parents` as for `BonesSizePercent`. 0 for a body without bones, or whose lists differ in length. */
	static float StandsHighCm(TConstArrayView<FTransform> MadeIn, TConstArrayView<int32> Parents);

	/**
	 * How far the middle of a body's bones may lie from where it was made before it is away, in the cm `StandsHighCm`
	 * is given in. THREE QUARTERS OF ITS STANDING HEIGHT, AND NEVER LESS THAN 2 m times `Scale` (`BossBodyBonesAwayCm`),
	 * which is what a body of a man's size is held to. `bFallsOrRises`: the body falls dead, rises out of the ground or
	 * is put together, which leaves the place it stands at on purpose: TWICE ITS HEIGHT, thrown one height and lying one
	 * from where it stood.
	 */
	static float BonesMayBeAwayCm(float StandsHighCm, bool bFallsOrRises = false, float Scale = 1.0f);

	/** Whether its capsule's middle lies within the first player's screen now. False with no player's view. */
	bool IsWithinThePlayersScreen() const;

	/**
	 * One line with the whole measurement and what is wrong with it. Written with each health line, and at once
	 * whenever the KINDS that are wrong change (`NoteCombatFrame`): "BOSS BODY (out of place)", and "(right again)" after
	 * it. Never more than `BossBodyLinesASecond` of those in a second.
	 */
	FString BossBodyLine(const TCHAR* Why) const;

	/** A drawn body further than this from where it rests on its capsule is out of place, in cm. Half a metre: a stunned
	 *  body that sags sinks 15 cm (`FCataclysmKneel::SinksCm`), and nothing else moves a living body that a slide does
	 *  not account for. A judgement. */
	static constexpr float BossBodyAstrayCm = 50.0f;

	/** Feet deeper in the floor than this are sunk, in cm. A walking capsule floats about 2 cm over it. A judgement. */
	static constexpr float BossBodySunkCm = 30.0f;

	/** Feet higher over the floor than this are out of place, in cm: 3 m. Reforged's leap and Kingsfall's go along a
	 *  straight line to the floor and a heave lifts 110 cm (`FCataclysmBodySlide::HeaveHighCm`). A judgement. */
	static constexpr float BossBodyHighCm = 300.0f;

	/** How far up and down the floor is looked for, in cm: 50 m. A drawing looks 1 m up and 3 m down
	 *  (`CataclysmEffectPlacement::FloorSurfaceUnder`), so feet deeper or higher than that read "no floor" until
	 *  2026-12-30. */
	static constexpr float BossBodyFloorLookCm = 5000.0f;

	/** A drawn body turned further than this from how it rests is out of place, in degrees. A stunned body's sag leans
	 *  12 and is accounted for, and nothing else turns a living boss's mesh. A judgement. */
	static constexpr float BossBodyTurnedDegrees = 20.0f;

	/** A body whose bones are drawn under half or over twice their size is out of place, in percent. Judgements. */
	static constexpr float BossBodySmallPercent = 50.0f;
	static constexpr float BossBodyLargePercent = 200.0f;

	/** No more lines than this in one second for a change of what is wrong, however fast it changes. A judgement. */
	static constexpr int32 BossBodyLinesASecond = 10;

	/** A mesh scaled under this is not seen. A judgement. */
	static constexpr float BossBodySmallestScale = 0.05f;

	/** The middle of its drawn bones further than this from where the body was made with it is out of place: 2 m for a
	 *  body of scale 1, and as many times more as a larger one is scaled (the Warlord's 2.49 makes it 4.98 m). The
	 *  furthest any played part of a Greystone clip measured on 2026-12-30 has it is 62 cm, as he lands. A judgement.
	 *  THE LEAST A BODY IS HELD TO: a taller one is held to a share of its height (`BonesMayBeAwayCm`). */
	static constexpr float BossBodyBonesAwayCm = 200.0f;

	/** The middle of a standing body's bones may lie this many of its standing heights from where it was made. BETWEEN
	 *  TWO MEASURED BODIES, both the Prime Helix's, which stands 412 cm: both arms thrown over its head are 0.66 of its
	 *  height, and the first frame of its `Spawn` clip, where the whole body is in the air, is 0.97. A judgement. */
	static constexpr float BodyBonesAwayHeights = 0.75f;

	/** And this many for a body that falls dead, rises or is put together. THE FURTHEST OF THE DEATHS MEASURED ON
	 *  2026-12-30 IS 1.53: Kwang's `Death_Bwd`, 273 cm for a body 179 high, whose pelvis ends 240 cm behind where it
	 *  stood. The dead's rising clips begin 1.38 under the floor, the Mannequin's deaths end 1.29 away. A judgement. */
	static constexpr float FallenBodyBonesAwayHeights = 2.0f;

	/** Not drawn for this long, though its capsule's middle has stood within the player's screen for as long, is
	 *  unseen: one second, after which the engine stops bringing a body's bones up to date. UNTIL THE PLAYED FIGHT OF
	 *  2026-12-30 "WITHIN THE SCREEN" WAS GUESSED from a target within 12 m, and five of that fight's first six lines
	 *  named a boss that stood beyond the screen's edge. */
	static constexpr float BossBodyUnseenSeconds = 1.0f;

	/**
	 * One frame of its fight, `bInCombat` being whether its brain has a target. The first such frame sets
	 * `bEnteredCombat`, after which `ApplyStartingAttributes` warns. On a boss it writes `BossHealthLine` on that first
	 * frame and every `BossHealthLineIntervalSeconds` after while in combat; and with it, on a boss carrying
	 * Relentless, the health its regeneration restored since the last such line (`NoteRegeneratedHealth`).
	 *
	 * Called each frame from `Tick`. PUBLIC SO A TEST CAN CALL IT with a clock of its own, because no automation test
	 * ticks a world.
	 *
	 * @return whether it wrote the health line
	 */
	bool NoteCombatFrame(float NowSeconds, bool bInCombat);

	/** Count `Restored` toward the Relentless line's window; nothing below nought. Public for the same reason. */
	void NoteRegeneratedHealth(float Restored);

	/** Forwards each regeneration step's health to `NoteRegeneratedHealth`. */
	virtual void OnHealthRegenerated(float Restored) override;

	/** How often a boss in combat writes its health: every 5 seconds, as the coordinating session asked. */
	static constexpr float BossHealthLineIntervalSeconds = 5.0f;

	/** Whether its brain has had a target on any frame so far. */
	bool bEnteredCombat = false;

	/** When the next health line is due, in world seconds; below nought until its first frame in combat. */
	float NextBossHealthLineAtSeconds = -1.0f;

	/** Where and how the drawn body rests on the capsule, taken on its first frame in combat, and whether it has been. */
	FTransform BodyRests;
	bool bBodyRestKnown = false;

	/** Which kinds were wrong with a boss's body when it was last written, so that a change is written once. */
	uint32 BodyFaultsLastWritten = 0;

	/** The second in which such lines are counted, and how many it has had. */
	float BodyLinesCountedFromSeconds = -1.0f;
	int32 BodyLinesCounted = 0;

	/** Since when its capsule's middle has stood within the player's screen, in world seconds; below nought while it
	 *  does not. Kept each frame of a boss's fight (`NoteCombatFrame`). */
	float OnScreenSinceSeconds = -1.0f;

	/** When the Relentless line's window began, in world seconds; below nought before its first health line. */
	float RegenerationWindowBeganAtSeconds = -1.0f;

	/** The health its regeneration restored in that window. */
	float RegeneratedInWindow = 0.0f;

	/** The highest phase this creature has reached. One until it loses health. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 PhaseReached = 1;

	// ----------------------------------------------------------------------
	// Changing phase
	//
	// "A transition is brief and partial, never a stop. At each threshold the creature channels its soul-siphon
	// animation for about 2 seconds and takes 90% reduced damage while it plays. It stays killable" (the Gatekeeper's
	// section of `docs/Cataclysm_GDD_v2.md`). Built for issue #3037, slice S4, because the Psyker's phase changes need
	// it too. **A "less" multiplier, never an immunity**: it multiplies with every other share
	// (`DamageTakenShareFromItsOwnMechanics`), so with the Psyker's anchors all standing it takes 0.25 x 0.1 of a blow,
	// and never nothing.
	// ----------------------------------------------------------------------

	/** How long a phase change lasts, in seconds: the design's "about 2 seconds". */
	static constexpr float PhaseChangeSeconds = 2.0f;

	/** The share of a blow a creature changing phase takes: the design's "90% reduced damage". */
	static constexpr float PhaseChangeDamageTakenShare = 0.1f;

	static_assert(PhaseChangeDamageTakenShare > 0.0f,
		"A phase change that took no damage would be the full invulnerability the design forbids.");

	/** When the phase change under way ends, in world seconds; below zero when none has begun. Read by tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float PhaseChangeEndsAtSeconds = -1.0f;

	/** How many phase changes this creature has begun. One for each time `RefreshPhase` moved it, however many
	 *  thresholds that move passed. Read by tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 PhaseChangesBegun = 0;

	virtual bool IsChangingPhase() const override;

	/**
	 * How long this creature's phase change lasts, in seconds: `PhaseChangeSeconds` unless a class has its own. The Death
	 * arena's boss channels for 2.9 (`ACataclysmGraveGatekeeperCharacter`). `BeginPhaseChange` reads it.
	 */
	virtual float PhaseChangeLengthSeconds() const { return PhaseChangeSeconds; }

	virtual float DamageTakenShareFromItsOwnMechanics() const override;

protected:
	/**
	 * Begins the phase change: the clock above, and `PlayPhaseChangeClip`. Called by `RefreshPhase` when it moves the
	 * creature, once however many thresholds one blow passed.
	 */
	void BeginPhaseChange(int32 FromPhase, int32 ToPhase);

	/**
	 * Whether a phase change that falls due may have to wait for its movement. Then `BeginPhaseChange` only asks for the clip, and
	 * the class starts the clock with it (`StartThePhaseChangesClock`), so that what is seen is what protects it.
	 */
	virtual bool ItsPhaseChangeBeginsWithItsClip() const { return false; }
	void StartThePhaseChangesClock(int32 FromPhase, int32 ToPhase);

	/** Plays the clip a creature changes phase with, over `Seconds`. Nothing here; a class with art overrides it. */
	virtual void PlayPhaseChangeClip(float Seconds) {}

public:
	/**
	 * What it is called on screen when that is not its archetype row's name, or an empty string for the row's. The
	 * Psyker reads the Gatekeeper's row and is called the Psyker. `UCataclysmCreaturePanel::NameOf` reads it. Issue
	 * #3037, slice S4.
	 */
	virtual FString NameInsteadOfItsRow() const { return FString(); }

	/**
	 * How far back the player's camera moves while this one fights, in centimetres, or 0 for not at all. For a creature so
	 * tall that the ordinary distance does not show it. Only the Void Nexus has one: the owner was asked about its room
	 * alone, 2026-12-23. A creature that has one calls `KeepTheFightsCamera` itself.
	 */
	virtual float FightCameraDistanceCm() const { return 0.0f; }

protected:
	/** Tells the player's camera whether this one's fight is on. Said again it does nothing. */
	void KeepTheFightsCamera(bool bFightIsOn, bool bAtOnce = false);

private:
	bool bKeepsTheCamera = false;

public:

	// ----------------------------------------------------------------------
	// Lining an attack animation up with the moment it deals damage
	//
	// **THE PROBLEM THESE TWO SOLVE.** A telegraphed attack lands exactly when
	// its wind-up ends: `ACataclysmEnemyController::ContinueWindUp` dismisses
	// the marker and then calls `UseEnemyAbility`. For the animation to keep
	// that promise, the frame in which the blow actually connects has to be at
	// the end of the wind-up too. Fitting the clip to the window by its whole
	// LENGTH does not do that -- it lines up the clip's end and leaves the
	// strike wherever the arithmetic puts it.
	//
	// Measured on 2026-08-21 under issue #526, that left the Gatekeeper's
	// hammer connecting 0.73 seconds before its damage and the Succubus's cast
	// releasing 1.14 seconds before its bolt. Issue #784.
	//
	// **THE RULE IS THE BRUTE'S, FROM 2026-08-08, AND THIS IS ITS ONE COPY.**
	// `ACataclysmBruteCharacter::MontageRateFor` and `MontageDelaySecondsFor`
	// have used it for that creature's two abilities since then and now call
	// these. A second copy of an arithmetic rule in this repository is how the
	// power model drifted twice.
	// ----------------------------------------------------------------------

	/**
	 * The rate a clip must play at for its strike to arrive when the blow lands.
	 *
	 * **NEVER SLOWER THAN AUTHORED, ONLY FASTER, AND ONLY WHEN IT MUST BE.**
	 * Where the clip reaches its strike sooner than the attack lands this
	 * answers 1 and `StrikeAlignedDelaySeconds` waits instead. Slowing a clip
	 * down to fill the gap was tried on the Brute and reported from a play
	 * session as slow motion.
	 *
	 * COMPRESSION IS STILL NEEDED THE OTHER WAY, for a clip whose strike falls
	 * after the blow does. Where even the ceiling is not enough the clip cannot
	 * fit and the caller has a design question rather than an arithmetic one --
	 * that is issue #416 on the Brute's rock throw.
	 *
	 * @param StrikeSeconds   when the clip strikes, at its authored speed
	 * @param LandsAtSeconds  when the attack deals its damage
	 */
	static float StrikeAlignedPlayRate(float StrikeSeconds, float LandsAtSeconds,
									   float MinimumRate, float MaximumRate);

	/**
	 * Seconds after the wind-up begins that the clip should start, so its strike
	 * arrives exactly when the blow lands.
	 *
	 * **A DELAY RATHER THAN A HELD POSE.** Holding the clip on its first frame
	 * for the difference was tried on the Brute and read as the creature seizing
	 * up. Waiting before starting means the creature stands in its ordinary idle
	 * -- which moves -- and then performs the whole attack as one continuous
	 * movement.
	 *
	 * ZERO WHERE THE CLIP HAS TO BE COMPRESSED INSTEAD, because the rate above
	 * has already brought the strike forward to the moment the blow lands.
	 */
	static float StrikeAlignedDelaySeconds(float StrikeSeconds,
										   float LandsAtSeconds,
										   float MinimumRate,
										   float MaximumRate);

	// ----------------------------------------------------------------------
	// An ordinary attack whose damage waits for the swing
	//
	// **THE PROBLEM THIS SOLVES IS THE OPPOSITE ONE.** The two functions above
	// move an ANIMATION so its strike meets damage that lands at a fixed moment,
	// the end of a telegraph. An ordinary attack has no telegraph and no fixed
	// moment: `AttackTarget` used to deal its damage at once and then start the
	// swing, so the hit landed 0.17 to 0.33 seconds before the weapon arrived.
	// Measured 2026-08-21 under issue #526; issue #783. Here it is the DAMAGE
	// that moves, to the clip's measured strike divided by the rate the clip is
	// really played at. Ruled 2026-11-02 by the coordinating session.
	//
	// **A WORLD-CLOCK DEADLINE CHECKED EVERY FRAME, NOT AN ANIMATION NOTIFY AND
	// NOT AN FTimerManager TIMER.** Not a notify, because the Paragon clips carry
	// none and placing them means editing the art (ruled). Not an engine timer,
	// for the two reasons the Gatekeeper's pending sweep records: a timer fixes
	// its deadline when it is made, and a world built by `UWorld::CreateWorld` --
	// every automation test's -- is never ticked, so no test could watch one
	// fire. `LandPendingBasicAttack` is called from `Tick` and is public, so a
	// test moves the world clock and calls it, the way the brain's tests move
	// the clock and call `Think`.
	//
	// WHAT DOES NOT MOVE: the damage figure, its tags, every on-hit effect and
	// the threat it causes, because the blow is the same
	// `ACataclysmEnemyCharacter::AttackTarget` call, made later. The brain's
	// attack interval, `LastAttackUsed` and `AttacksOrdered` are stamped when
	// the swing is ORDERED, as before, because none of them reads the damage.
	// ----------------------------------------------------------------------

	/**
	 * Seconds from an ordinary attack being ordered until its blow lands.
	 *
	 * **THE MEASURED STRIKE DIVIDED BY THE RATE THE CLIP IS REALLY PLAYED AT.**
	 * A clip played at twice its authored speed reaches its strike in half the
	 * time, so the damage has to come in half the time too.
	 *
	 * @param StrikeSeconds  when the clip strikes at its authored speed. Zero or
	 *                       less means NOT MEASURED, and the blow lands at once,
	 *                       which is how the Hellhound is left until its clip is
	 *                       read (ruled 2026-11-02).
	 * @param PlayRate       the rate the clip was really played at. Zero or less
	 *                       means no clip played -- a checkout without the
	 *                       Paragon art -- and is read as the authored speed, so
	 *                       the damage keeps the same moment with or without the
	 *                       art.
	 */
	static float BasicAttackStrikeDelaySeconds(float StrikeSeconds, float PlayRate);

	/**
	 * Lands the blow an ordinary attack left waiting once its moment has come,
	 * or drops it if the attacker has lost its attack.
	 *
	 * **DROPPED, NOT DELAYED FURTHER, WHEN THE ATTACKER IS DEAD, CANNOT ACT OR IS
	 * FLEEING.** Those are the three states in which `ACataclysmEnemyController::
	 * Think` abandons a committed wind-up, and the blow is abandoned for the same
	 * reason: a creature killed, stunned, knocked down or frightened in the gap
	 * did not finish its swing. Ruled 2026-11-02: the design's "committed once
	 * the wind-up starts" is about the TARGET leaving, not the attacker dying.
	 *
	 * **AND A TARGET THAT WALKED OUT OF REACH IN THE GAP IS MISSED**, which is
	 * what the Gatekeeper's sweep and the Succubus's bolt already do: they land
	 * where they were aimed, and a player who left is not hit. See
	 * `bPendingBasicAttackMustStayInReach` for the two kinds of strike this does
	 * not apply to.
	 *
	 * CALLED FROM `Tick`. PUBLIC SO A TEST CAN DRIVE IT WITHOUT TICKING A WORLD.
	 *
	 * @return whether a blow was dealt
	 */
	bool LandPendingBasicAttack();

	/**
	 * This creature's ordinary attack on `Target`, ordered by a RULE rather than
	 * chosen by its own brain. Issue #783.
	 *
	 * **ONE RULE DOES THIS: THE STAFF'S COMPEL.** It makes a creature strike a
	 * target wherever that target is standing, and before issue #783 it always
	 * landed: the blow was dealt inside `AttackTarget`, with no distance asked.
	 *
	 * THE SAME `AttackTarget`, so the swing plays and its blow waits for the swing
	 * to connect like any other, and death, a stun, a knockdown or fear in the
	 * gap still drop it. THE ONE DIFFERENCE: the blow is not measured against
	 * reach when it lands. A JUDGEMENT, labelled so in docs/DECISIONS.md.
	 *
	 * ECHOES OF THE PAST'S STRIKE WAS THE SECOND RULE UNTIL ISSUE #2740. An echo
	 * then stood at its reach from where the player was when it APPEARED, a second
	 * before it struck, so a reach test at the strike would have let a player who
	 * stood still dodge it and never one who had walked away. Since #2740 an echo
	 * walks in and is ordered to strike only once it stands within its reach, and
	 * the coordinating session ruled on 2026-11-18 that its swing is measured
	 * when it lands, as every creature's ordinary attack is: the game mode calls
	 * `AttackTarget` itself.
	 *
	 * A CREATURE WHOSE ORDINARY ATTACK IS AN ABILITY MAKES THAT ONE (`OrdinaryAttackAbility`): the Archer's arrow, the Lich's
	 * bolt, the Gatekeeper's sweep. Their `AttackTarget` does nothing, so until 2026-12-23 an order did nothing either.
	 * Ruled that day: at once, whatever its cooldown and the distance, and what it was about to do is dropped.
	 */
	void StrikeAsARuleOrders(AActor* Target);

	/** The first of `EnemyAbilities` that is this creature's ordinary attack and deals damage, or INDEX_NONE: it swings. */
	int32 OrdinaryAttackAbility() const;

	/**
	 * Lands the ordinary attack at `Index` on `Target` wherever it stands: a shot is aimed at it and flies as far as that is;
	 * a sweep that does not reach it deals it the one blow besides. For a strike a rule ordered.
	 */
	void UseOrdinaryAttackOn(int32 Index, AActor* Target);

	/** Whether an ordinary attack's blow is waiting to land. */
	bool HasPendingBasicAttack() const { return PendingBasicAttackLandsAtSeconds >= 0.0f; }

	/** What the attack it is winding up shows on its body. `Tick` ends it once that attack is broken off. */
	FCataclysmWindUpLook WindUpLook;

	/** The attack whose charge it runs, for what its blows show. */
	FName ChargeAttack;

	/** Forgets the waiting blow without dealing it. PUBLIC FOR `UCataclysmCommand::Subjugate`: a creature taken in the
	 *  middle of its swing does not strike the player it now fights for. */
	void ForgetPendingBasicAttack();

	/**
	 * When the waiting blow lands, in world seconds. Negative when nothing waits.
	 * Read by tests, which cannot otherwise see that a blow is coming.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float PendingBasicAttackLandsAtSeconds = -1.0f;

	/**
	 * How close it must be to hit, in centimetres.
	 *
	 * A JUDGEMENT, NOT A DESIGN FIGURE, and so are the two below. Nothing in the
	 * design states any of them. Two metres is a little over twice the capsule
	 * radius, which is about the distance at which two of these placeholder
	 * cylinders look like they are touching.
	 *
	 * Per enemy rather than one constant for all of them, which is the shape
	 * Diablo II uses: its monstats.txt gives every monster type its own vision
	 * distance. Issue #39's seven enemies are the reason -- a Hellhound that
	 * charges and a Corrupted Sentinel that shoots from 14 metres cannot share one number.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cataclysm|Enemy", meta = (ClampMin = "0.0"))
	float MeleeReachCm = 200.0f;

	/** How far it notices something to attack, in centimetres. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cataclysm|Enemy", meta = (ClampMin = "0.0"))
	float NoticeRadiusCm = 1500.0f;

	/**
	 * How much free floor it needs behind its middle to stand and attack, in centimetres, for a creature whose body reaches far
	 * behind it: with less, that part of it stands in the wall. 0 asks for nothing, and is every creature's but the Corrupted
	 * Sentinel's. The coordinating session's ruling of 2026-12-24.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cataclysm|Enemy", meta = (ClampMin = "0.0"))
	float NeedsRoomBehindCm = 0.0f;

	/** Seconds between its attacks. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cataclysm|Enemy", meta = (ClampMin = "0.01"))
	float AttackIntervalSeconds = 1.5f;

	/** Whether it has struck back yet, and when it last did on the world clock. See `TakeAStrikeBackIfDue`. */
	bool bHasStruckBack = false;
	double LastStrikeBackSeconds = 0.0;

	/**
	 * The four designed figures that are the same at every rarity. Issue #372.
	 *
	 * DECLARED HERE RATHER THAN SUPPLIED, unlike health, damage and armour. The
	 * design model splits its enemy statistics in two: `stats_for` in
	 * `sim/cataclysm_sim/enemy_stats.py` scales health, damage and armour by the
	 * encounter's score and the enemy's rarity, and takes these four "unchanged
	 * from the archetype". A creature's crit chance does not depend on which
	 * floor it is standing on, so it belongs to the class the way its attack
	 * interval and its reach do.
	 *
	 * THE DEFAULTS ARE THE MODEL'S BASELINE ARCHETYPE, so an enemy that has not
	 * had its own figures decided carries the same ones the model gives an
	 * undesigned creature. `tools/tests/test_enemy_profile_defaults.py` holds
	 * the two together.
	 *
	 * ONE RESISTANCE FIGURE, NOT EIGHT. The model states it plainly: "percent of
	 * all incoming damage resisted, whatever its type. One figure, not eight."
	 * An enemy holds `UCataclysmAllResistanceAttributeSet`, which is that one
	 * figure and nothing else, where a player holds
	 * `UCataclysmResistanceAttributeSet`, which is eight and nothing else. No
	 * character holds both. It used to be one figure written onto all eight typed
	 * resistances, which meant it was never met at all: see issue #486 and the
	 * comment at the write.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float ResistancePercent = 0.0f;

	/**
	 * Which of the player's eight resistances this creature's attacks are met by.
	 *
	 * DEMONIC BY DEFAULT, BECAUSE THE WHOLE VERTICAL SLICE IS. The design gives each
	 * Cataclysm one damage type and says its enemies deal it; all seven Demonic
	 * creatures therefore share this. `Archetype.cataclysm` in
	 * `sim/cataclysm_sim/enemy_stats.py` is the same field with the same default,
	 * and `EnemyArchetypes.csv` carries it per archetype for when this is read
	 * from data rather than declared.
	 *
	 * AND THE DUNGEON'S SENDER ON A DUNGEON FLOOR, since slice B3 of the Death and
	 * War plan (2026-11-25): `ACataclysmDungeonGameMode::GiveTheDungeonsCataclysm`
	 * writes the Cataclysm that sent the dungeon here before the creature's
	 * modifiers are drawn, so a Death dungeon's Demonic bodies deal Death and draw
	 * Death and Generic modifiers, as the owner accepted on 2026-11-24 (Q16). A
	 * dungeon nobody sent, and every place outside a dungeon, leaves this default,
	 * but a Fallen City's creatures take the Cataclysm that felled its city (the
	 * run's newest active one when the city records nobody, bundle 4). The
	 * Gatekeeper's called Imps copy their Gatekeeper's; the Corrupted Stalker and
	 * the corrupted double take their build's (ruled 2026-11-25).
	 *
	 * A CREATURE AND A FLOOR HAZARD ARE THE ONLY TWO THINGS IN THE GAME WHOSE
	 * DAMAGE CARRIES A TYPE. This said "the only damage in the game" until a
	 * floor hazard gained one, and the hazard is the same rule rather than a
	 * second one: see the second paragraph below, and
	 * `FCataclysmHitDelivery::DamageType`, which is how a floor hazard's blow
	 * carries its type.
	 *
	 * THAT A PLAYER'S DAMAGE CARRIES NONE IS A RULING RATHER THAN AN OMISSION.
	 * The project owner settled it on 2026-08-12:
	 * "the only damage that should actually be typed is enemy damage so the
	 * player's resistances can take effect". A player has eight resistances
	 * because eight Cataclysms attack them, so an enemy's hit has to say which one
	 * applies. An enemy has one generic resistance, so a player's hit has nothing
	 * to select and stays untyped.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	FName DamageType = FName(TEXT("Demonic"));

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cataclysm|Enemy", meta = (ClampMin = "0.0"))
	float CritChancePercent = 5.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cataclysm|Enemy", meta = (ClampMin = "0.0"))
	float CritMultiplierPercent = 150.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cataclysm|Enemy", meta = (ClampMin = "0.0"))
	float EvasionPercent = 0.0f;

	/**
	 * The least evasion this creature has for a floor's rule: Shadowy Enemies' 25, or 0 without it. ITS OWN FIGURE STANDS
	 * WHERE IT IS HIGHER; the two are not added. Not saved: the floor's row gives it again on the first beat.
	 */
	float LeastEvasionPercent = 0.0f;

	/**
	 * How large an energy shield this creature carries, as a fraction of its
	 * maximum health.
	 *
	 * A FRACTION RATHER THAN AN ABSOLUTE FIGURE, because that is what the design
	 * holds. `Archetype.energy_shield_fraction` in
	 * `sim/cataclysm_sim/enemy_stats.py` is the same field, and that model
	 * computes the shield as `health x energy_shield_fraction`, so
	 * `ApplyStartingAttributes` does the same arithmetic from the same two
	 * inputs. Storing a second absolute number would be a figure that could
	 * disagree with the health beside it.
	 *
	 * NOTHING COULD EXPRESS ONE AT ALL UNTIL ISSUE #485. The fraction reached
	 * `game/Data/EnemyArchetypes.csv` and reached `FCataclysmEnemyArchetypeRow`
	 * in `game/Source/Cataclysm/Data/CataclysmDataRows.h`, and then stopped:
	 * there was no property here and `ApplyStartingAttributes` never wrote
	 * `MaxEnergyShield`, so every enemy in the editor had a shield of zero
	 * whatever the design said.
	 *
	 * TWO OF THE SEVEN SLICE ENEMIES NEED IT AND NEITHER IS BUILT. The Succubus
	 * is designed at 0.50 and the Corrupted Sentinel at 0.35; the other five,
	 * including both creatures that do have a class, are designed at 0.00. So
	 * this changes no creature in the game today and is what lets the two that
	 * need it have one the moment they exist. Issue #39 builds them, and
	 * `tools/tests/test_enemy_energy_shield_reaches_the_engine.py` fails the
	 * moment either class appears without setting this.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cataclysm|Enemy", meta = (ClampMin = "0.0"))
	float EnergyShieldFraction = 0.0f;

	/**
	 * What one attack deals, as a percent of its own attack damage.
	 *
	 * 100, because the Skill Slots sheet of the design workbook gives the basic
	 * attack 100% on the grounds that it IS weapon damage and every other slot
	 * is a percentage of it. An enemy has only this until issue #39 gives each
	 * one designed abilities.
	 */
	static constexpr float AttackPercentOfOwnDamage = 100.0f;

	/**
	 * What an enemy's ordinary attack IS, as gameplay tags.
	 *
	 * WHY AN ENEMY ABILITY HAS TAGS AT ALL. A player's skill carries a tag list
	 * from the Tags column of the weapon skill matrix and an enemy's ability
	 * carried none, so nothing could ask what an enemy attack is. That already
	 * cost one workaround: whether a hit is area damage is normally read off the
	 * skill's own tags, and the two enemy abilities that sweep a volume had to
	 * say so a second way, at the call site. Issue #519, asked for by the project
	 * owner on 2026-08-12.
	 *
	 * WRITTEN IN THE SAME FORMAT AS A SKILL ROW'S Tags CELL, and parsed by the
	 * same `UCataclysmSkillShapes::TagsFromCell`, so there is one format and one
	 * parser rather than a second of each. It warns about a name the vocabulary
	 * does not have, and `Cataclysm.EnemyTags.*` fails if any of these carries
	 * one.
	 *
	 * DECLARED IN C++ BESIDE THE ABILITY'S OTHER CONSTANTS rather than generated
	 * from a table. Issue #519 weighed both and preferred this: a generated enemy
	 * ability table is the shape issue #355 proposes for enemy archetype numbers
	 * and the two should go together, while the tags themselves have to be chosen
	 * either way.
	 *
	 * THE TAGS FOLLOW WHAT THE DESIGNED PLAYER SKILLS ALREADY DO, rather than
	 * being invented. A single melee swing is what Cinderslash carries.
	 *
	 * NO `Element.*` TAG, on purpose. An enemy's damage type is a field on this
	 * class and already reaches the hit as an `Element.*` tag through
	 * `UCataclysmSkillEffects::DamageTypeOf`. Naming it here as well would put
	 * the damage type in two places that could disagree.
	 *
	 * NO `Slot.*` TAG either. Those exist so a player affix scoped to, say, heavy
	 * attack damage can find the player's heavy skill. An enemy carries no stat
	 * modifiers, so a slot tag on an enemy ability would scope nothing.
	 */
	static const TCHAR* BasicAttackTags;

	/**
	 * What a charge IS, as gameplay tags.
	 *
	 * `Keyword.Charge` is what Furnace Charge and Flamedart carry, and
	 * `Keyword.Stagger` is here because this one shoves aside what it runs
	 * through, which is the rule the design settled on issue #310.
	 */
	static const TCHAR* ChargeTags;

protected:
	/** Whether the attack `AttackTarget` is being asked for now is one a rule ordered, on somebody at any distance. */
	bool IsStrikingByOrder() const { return bStrikeOrderedByARule; }

	virtual void InitAbilityActorInfo() override;

	/**
	 * Deals this creature's ordinary blow on `Target` after `DelaySeconds`, or
	 * at once when that is zero. Issue #783.
	 *
	 * WHAT EVERY CREATURE WHOSE ORDINARY ATTACK PLAYS A SWING CALLS FROM ITS
	 * `AttackTarget`, after starting the clip, in place of `Super::AttackTarget`
	 * (the War creatures and the Void's through `ACataclysmDressedCreatureCharacter::PlaySwingAt`).
	 * This said "the four creatures" while six called it; it names no count now.
	 * The blow it deals later is `ACataclysmEnemyCharacter::AttackTarget` called
	 * by name, so it is exactly the blow they dealt at once before.
	 *
	 * A SECOND ORDER WHILE A BLOW STILL WAITS LANDS THE FIRST ONE NOW. That
	 * happens only when an attack interval is shorter than a strike delay -- a
	 * buffed creature or a console override -- and a blow dealt a little early
	 * is better than a blow the player was owed and never received.
	 */
	void StrikeWhenTheSwingConnects(AActor* Target, float DelaySeconds);

	/**
	 * Writes one attribute, if the ability system is holding it yet.
	 *
	 * Ten attributes are written on spawn and every one needs the same guard, so
	 * it is a helper rather than ten copies of the same `if`.
	 *
	 * IT SAID THIRTEEN UNTIL 2026-08-16, and that had been true: eight of them
	 * were the eight typed resistances, which issue #486 collapsed into one
	 * all-damage figure, and issue #485 then added the two energy shield writes.
	 */
	void ApplyIfHeld(const struct FGameplayAttribute& Attribute, float Value);

	/** What SetHealth was last asked for. Zero means the attribute set's own default. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float StartingMaxHealth = 0.0f;

	/** See `SetCommanderHealthMultiplier`. One until the creature is taken. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float CommanderHealthMultiplier = 1.0f;

	/**
	 * What SetAttackDamage was last asked for. Zero means it deals nothing.
	 *
	 * THAT SECOND SENTENCE WAS FALSE UNTIL ISSUES #1820 AND #41. `ApplyStartingAttributes`
	 * guarded its write with `StartingAttackDamage > 0.0f`, so asking for zero
	 * recorded the zero and SKIPPED THE WRITE -- the attribute kept whatever it
	 * held, and a creature already given its designed damage went on dealing it
	 * in full with nothing reporting anything. The guard is now `>= 0.0f` and the
	 * sentence is true.
	 *
	 * FIVE TESTS ALREADY ASKED FOR ZERO through this setter and got what they
	 * wanted by accident, because their creatures had never been given damage, so
	 * the attribute was already zero and the call changed nothing either way.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float StartingAttackDamage = 0.0f;

	/**
	 * Whether this creature is an illusion, which deals nothing however it
	 * attacks. `Chaos_Illusory_Enemies`. Issues #1820 and #41.
	 *
	 * THE ROW: "Some enemies are illusions. They look and act like real enemies
	 * but do no damage." So an illusion is an ordinary creature in every respect
	 * this class already models -- it has health, it takes blows, it dies, its
	 * death is announced, it is drawn and animated like any other -- and one
	 * number about it is zero.
	 *
	 * IT IS HONOURED WHERE THE ATTACK DAMAGE IS WRITTEN, IN `WriteAttackDamage`,
	 * RATHER THAN WRITTEN ONCE BY WHOEVER MAKES THE ILLUSION, and that is the whole
	 * reason it is a field on the creature instead of a call at floor population.
	 * `ApplyStartingAttributes` is the one place a creature's designed numbers are
	 * decided and writes the damage through that helper, and SIX PUBLIC SETTERS
	 * re-run it -- `SetHealth`, `SetAttackDamage`, `SetArmour`, `SetRarityStep`,
	 * `SetEnergyShieldFraction` and `DrawModifiersForRarity` -- each recomputing
	 * the attack damage from `StartingAttackDamage`, the rarity's damage scale and every
	 * floor-rule multiplier. `SetPlacedDamageMultiplier`,
	 * `SetTimeAliveDamageMultiplier` and `SetFloorDepthDamageMultiplier` write it through
	 * the helper too. A zero written once is undone by any of them.
	 *
	 * TODAY NOTHING CALLS ONE AFTER A FLOOR IS POPULATED, measured 2026-09-14
	 * across `game/Source` outside the tests: the only caller of any of the six
	 * from outside this class is `ACataclysmDungeonGameMode::ApplyDesignedStats`,
	 * which is the population pass itself. **So writing the zero after that pass
	 * would also work today.** It was not done that way because that argument is
	 * a proof about the ABSENCE of a call, and it expires the first time anything
	 * raises a creature's armour mid-floor, promotes it, or re-draws its
	 * modifiers. This form cannot expire: the recompute honours the flag.
	 *
	 * IT DOES NOT MAKE THE CREATURE HARMLESS IN EVERY SENSE, and the row does not
	 * ask it to. Two things still reach the player from an illusion, both
	 * measured: the Abyssal Warden's aura strips two resistances through a status
	 * effect that deals no damage, and a status effect carrying a
	 * `FlatDamagePerTick` would not scale with attack damage at all. No creature
	 * applies one of those today -- the only status effect any creature applies
	 * is that resistance strip -- so the row's "do no damage" holds as written.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bIsAnIllusion = false;

	/**
	 * What each rule that changes this creature's attack damage multiplies it by, under that
	 * rule's own key: `PlacedDamageSource` (a Grave Tide or Horde wave), `TimeAliveDamageSource`
	 * (Ravenous Hoard), `FamishedBeastsDamageSource` (Famished Beasts), `FloorDepthDamageSource`
	 * (March of Progress), `SpireDamageSource`
	 * (Golden Spires), `PlagueBeaconsDamageSource` (Pestilent Empowerment), `InfernalBeaconsDamageSource` (Infernal
	 * Beacons) and
	 * `TrialOfEnduranceDamageSource` (Trial of Endurance), `ObsidianSarcophagiDamageSource` (Obsidian
	 * Sarcophagi), `InfectionBloomDamageSource` (Infection Bloom), `CarrionFeastDamageSource`
	 * (Carrion Feast) and `PlaguebearerDamageSource` (The Plaguebearer). A source with no entry multiplies by 1.0. `WriteAttackDamage` multiplies
	 * by every entry. Issues #1820 and #41.
	 *
	 * ONE MAP RATHER THAN A FIELD PER SOURCE, as ruled by the coordinating session on
	 * 2026-09-17, so several rules can act on one creature and none may overwrite another,
	 * and a new source is a key rather than a field. The three sources before Golden Spires
	 * were three fields; their setters write their keys, so no caller moved.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TMap<FName, float> DamageMultipliersBySource;

	/** Writes one source's entry, dropping it at 1.0, and rewrites the damage when it changed. */
	void SetDamageMultiplierFrom(const TCHAR* Source, float NewMultiplier);

	/**
	 * What each rule that GIVES this creature attack damage gives it, under that rule's own key: see `FRuleDamagePart`
	 * and `SetRuleDamagePart`. A key with no entry gives nothing. Issue #2723.
	 *
	 * BESIDE `DamageMultipliersBySource` AND NOT IN IT, for one reason: a creature holding a player's build takes these
	 * and not the floor's multipliers, as it did before #2723. Not a `UPROPERTY`, because the part is not a reflected
	 * type; nothing reads it but this class, and a save records what the rules hold rather than this.
	 */
	TMap<FName, FRuleDamagePart> RuleDamageParts;

	/** Every rule part summed into its bucket: the flat damage, the increase in percent, and the "more" product. */
	void SumRuleDamageParts(float& OutAdded, float& OutIncreasedPercent, float& OutMore) const;

	/**
	 * What SetArmour was last asked for. Zero means no armour.
	 *
	 * ZERO IS A REAL ANSWER HERE, unlike for health. The Imp's `armor_share` is
	 * 0.0 in the design model, so an unarmoured enemy is designed rather than
	 * unconfigured, and nothing should treat it as missing.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float StartingArmour = 0.0f;

	/** How many `FFiguresWrittenOnce` hold this creature's figures back now. */
	int32 FiguresHeldBack = 0;

	/** Whether `ApplyStartingAttributes` was asked for while they were held back. */
	bool bFiguresWaitToBeWritten = false;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Abilities")
	TObjectPtr<UCataclysmAbilitySystemComponent> AbilitySystemComponent;

	/** Three sets, not the player's five. See the constructor for why. */
	UPROPERTY()
	TObjectPtr<UCataclysmVitalAttributeSet> VitalAttributes;

	UPROPERTY()
	TObjectPtr<UCataclysmCombatAttributeSet> CombatAttributes;

	UPROPERTY()
	TObjectPtr<UCataclysmAllResistanceAttributeSet> ResistanceAttributes;

	/**
	 * How far a charge may step in one frame before it is split into several,
	 * in centimetres.
	 *
	 * WHY A CHARGE IS STEPPED AT ALL. Damage is applied to whatever lies within
	 * the lane's half-width of the segment travelled this frame. On a slow frame
	 * that segment is long, and at a low frame rate a single step could jump
	 * from one side of a target to the other -- but the segment still contains
	 * it, so that alone is safe. What is NOT safe is the geometry sweep: a very
	 * long step swept in one go can tunnel a thin wall. Splitting the frame into
	 * steps no longer than this bounds both.
	 *
	 * HALF THE NARROWEST DESIGNED LANE. The narrowest Charge-mode radius any
	 * ability uses is 1.5 metres, so a 75 cm step cannot skip past a lane's
	 * width. It costs at most two sweeps a frame at 60 frames a second and the
	 * Warden's speed.
	 */
	static constexpr float LongestChargeStepCm = 75.0f;

private:
	/** See `BeNowhere`. */
	bool bIsNowhere = false;

	/** Sets how often a creature's body advances its animation, drawn and not. See `HiddenAnimationEveryNthFrame`. */
	static void SetAnimationRates(FAnimUpdateRateParameters* Rates);

	/** See `GetHealthRemovedBySkill`. Issue #2764. */
	TMap<FName, float> HealthRemovedBySkill;

	/** What the waiting ordinary blow will strike. Weak, so a target destroyed
	 *  in the gap is simply not hit. Issue #783. */
	TWeakObjectPtr<AActor> PendingBasicAttackTarget;

	/** The skill whose order that blow obeys, or null (`StrikesByOrderOf`). */
	TWeakObjectPtr<const UCataclysmSkillTemplate> PendingBasicAttackByOrderOf;

	/** The same for an ordered attack that is an ability, from the order until it is made (`UseOrdinaryAttackOn`). */
	TWeakObjectPtr<const UCataclysmSkillTemplate> OrderedAttackByOrderOf;

	/**
	 * Whether the waiting blow misses a target that has left this creature's
	 * reach by the time it lands.
	 *
	 * **TRUE FOR A SWING ORDERED AT A TARGET IN REACH, WHICH IS EVERY SWING THE
	 * BRAIN ORDERS, AND SINCE ISSUE #2740 AN ECHO'S.** Its target walking out of
	 * reach in the gap walks out of the blow, as walking out of the Gatekeeper's
	 * sweep does.
	 *
	 * FALSE FOR A STRIKE ORDERED AT A TARGET ALREADY OUT OF REACH, which only a
	 * rule does: the Staff's Compel makes everything the caster commands strike
	 * one enemy "wherever it happens to be standing", and that row is explicit
	 * that reaching it is not the creature's problem. Measuring such a strike
	 * against a reach it never had would make it miss every time. A JUDGEMENT,
	 * labelled so in docs/DECISIONS.md.
	 *
	 * AND FALSE FOR ANY STRIKE A RULE ORDERS, in reach or not, through
	 * `StrikeAsARuleOrders`. Compel strikes a target wherever it stands; see that
	 * function. Echoes of the Past did too until issue #2740.
	 */
	bool bPendingBasicAttackMustStayInReach = false;

	/** True only inside `StrikeAsARuleOrders`, while it calls `AttackTarget`. */
	bool bStrikeOrderedByARule = false;

	/**
	 * Writes the attack damage attribute from the designed figure, and nothing else.
	 * Issues #1820 and #41.
	 *
	 * ONE PLACE FOR THE FORMULA, called by `ApplyStartingAttributes` and by the two
	 * floor-rule setters: the designed figure, times the rarity's damage scale, times
	 * both floor-rule multipliers, or zero for an illusion. Two copies of it would give
	 * two answers the first time one of them changed.
	 *
	 * AND EVERY RULE'S PART IN ITS BUCKET, since issue #2723, through `AttackDamageFromParts`: so a multiplier written
	 * after Soul Harvest's souls, Nothing Is Forgotten's damage or a wraith's increase keeps them.
	 *
	 * @param DamageScale  the rarity's damage multiplier, which the caller has read
	 */
	void WriteAttackDamage(float DamageScale);

	/**
	 * Reads the rarity's damage scale and writes the attack damage with it.
	 *
	 * WHAT BOTH FLOOR-RULE SETTERS DO AFTER STORING THEIR FIGURE, so the lookup and the
	 * write are not written twice.
	 */
	void RewriteAttackDamage();

	/**
	 * Plays one of this creature's death clips, if it has any.
	 *
	 * ONTO THE COMPONENT IN SINGLE-NODE MODE, WHICH TAKES THE MESH OFF ITS
	 * ANIMATION BLUEPRINT. That is what is wanted here and nowhere else: a
	 * living creature needs its graph, because the graph is what blends its
	 * locomotion, and a dead one has nothing left to blend into. The Brute has
	 * an animation Blueprint and the Abyssal Warden does not, and this is the
	 * one path that works for both -- which is why the death clip is handled
	 * here rather than three times over in the subclasses.
	 *
	 * A SINGLE-NODE ONE-SHOT HOLDS ITS LAST FRAME FOREVER, which is a fault
	 * everywhere else in this project -- the project owner reported it on
	 * 2026-08-09 for the Abyssal Warden's attack -- and is exactly right for a
	 * death: the body keeps the pose it fell into until it is removed.
	 *
	 * ITS OWN RANDOM STREAM, NOT THE ONE THE DROPS CAME FROM. Sharing one
	 * would make which clip a creature died with change what it dropped, which
	 * is a coupling nobody would look for and which no test would catch.
	 *
	 * @return how long the body should be kept, or 0 when nothing was played
	 */
	float PlayDeathAnimation();

	/** How long its body lies there after the clip it died with, in the clip's last picture. Nought for one that has no such clip. */
	virtual float LiesDeadSeconds() const { return 0.0f; }

	FCataclysmAbilitySetHandles GrantedHandles;

	/** Whether a charge is running. See BeginCharge. */
	bool bCharging = false;

	/** How fast the running charge travels, in centimetres per second. */
	float ChargeSpeedCmPerSecond = 0.0f;

	/**
	 * Which way the running charge travels: flat and of unit length, set by `BeginCharge` and by each step, and nought
	 * when the lane has no length. What `GetVelocity` multiplies by the charge's speed. Issue #2809.
	 */
	FVector ChargeDirection = FVector::ZeroVector;

	/** The running charge's lane half-width, in centimetres. */
	float ChargeHalfWidthCm = 0.0f;

	/** What one pass of the running charge is worth, as a percent. */
	float ChargeDamagePercent = 0.0f;

	/** See `SetModifierSeedForTests`. Zero means nothing was said. */
	int32 ModifierSeedForTests = 0;

	/** How far the running charge shoves what it hits, in centimetres. */
	float ChargeKnockbackCm = 0.0f;

	/**
	 * Who this charge has already hit.
	 *
	 * ONCE PER CHARGE, NOT ONCE PER FRAME, and this is what enforces it. The
	 * lane is re-tested every step, so a target standing still inside it would
	 * otherwise be hit sixty times a second. "A charge hits everything on the
	 * way" is one hit each.
	 *
	 * WEAK POINTERS BECAUSE A TARGET CAN DIE MID-CHARGE, and a raw pointer to a
	 * destroyed actor would be compared against a later allocation at the same
	 * address.
	 */
	TArray<TWeakObjectPtr<AActor>> ChargeAlreadyHit;

	/** One step of a charge: move, then hit what the step passed. Returns false
	 *  when the charge ended, either by arriving or by meeting geometry. */
	bool StepCharge(float StepCm);

	/**
	 * Put one step of a charge on the floor rather than at the height the charge
	 * set off from.
	 *
	 * WHY A CHARGE HAS TO DO THIS ITSELF. Issue #497. A charge moves the creature
	 * with SetActorLocation rather than through the movement component, so
	 * nothing else in the frame is finding the floor for it. Before this, every
	 * step kept the height of the one before, which is right only on level
	 * ground: up a ramp the capsule ended up inside the geometry, and off a ledge
	 * the creature ran out into the air. `docs/Cataclysm_GDD_v2.md` settles what
	 * it should do instead -- a charge "runs along the ground and meets whatever
	 * is in the way", and "it is stopped by the level, not by bodies".
	 *
	 * WHAT IT WILL AND WILL NOT CLIMB. Both allowances come from the movement
	 * component, so a charge and a walk agree about the ground by construction
	 * rather than by a second number kept in step by hand: the walkable floor
	 * angle gives the steepest slope it will follow, and MaxStepHeight the
	 * tallest single lip it will mount. Ground higher than both ends the charge,
	 * which is the same rule a wall is already stopped by.
	 *
	 * @param From         where the step starts: the creature's capsule centre.
	 * @param RemainingCm  how much of the lane is left, in the floor plane. Only
	 *   sets how far down it is worth looking; see the definition.
	 * @param StepCm       how far this step travels, in the floor plane.
	 * @param Step         the step's destination. Its height is replaced.
	 * @return false when the ground ahead is higher than the creature could get
	 *   onto in one step, which ends the charge where it stands.
	 */
	bool SetChargeStepHeight(const FVector& From, float RemainingCm,
							 float StepCm, FVector& Step) const;

	/** The climb out of the ground (`BeginTheClimb`): whether one is under way, for how long, and where it will stand. */
	bool bClimbing = false;
	float ClimbSeconds = 0.0f;
	float ClimbLastsSeconds = 0.0f;
	double ClimbStandingZ = 0.0;
};
