// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "AbilitySystem/CataclysmStruckArea.h"
#include "AbilitySystem/CataclysmStruckOnce.h"
#include "CataclysmProjectile.generated.h"

class ACataclysmProjectile;
class UGameplayAbility;
// What one use of a skill holds for every blow it deals (`FiguresOfItsUse`).
struct FCataclysmUseFigures;
class UStaticMeshComponent;

/** Told when a projectile has finished flying, and where it stopped. */
DECLARE_MULTICAST_DELEGATE_OneParam(FCataclysmProjectileFinished, ACataclysmProjectile*);

/** Told once, when a projectile that comes back turns. */
DECLARE_MULTICAST_DELEGATE_OneParam(FCataclysmProjectileTurnsBack, ACataclysmProjectile*);

/** Told at each landing of a projectile that skips along the ground, and how wide it struck there. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FCataclysmProjectileSkipLanded, ACataclysmProjectile*, float);

/** Told once, when a projectile that splits has stopped where it splits, before `OnFinished`. */
DECLARE_MULTICAST_DELEGATE_OneParam(FCataclysmProjectileSplits, ACataclysmProjectile*);

/**
 * A thrown or fired thing that occupies space between the caster and its target.
 *
 * WHAT THIS REPLACED AND WHY IT MATTERED. `UCataclysmProjectileSkill` turned a
 * Speed into a delay: it worked out `distance / speed`, waited that long on a
 * timer, and then resolved the whole hit at once using positions at the moment
 * of impact. Nothing occupied the space in between, so who was hit was decided
 * entirely by where everyone stood at the end. An enemy that stepped into the
 * path after the throw and out of it before the landing was never touched, and
 * one that stepped in just before the landing was hit even though the projectile
 * had already passed behind it. A wall between the caster and the destination
 * did not stop anything. Issue #164.
 *
 * IT MOVES IN STEPS AND SWEEPS EACH STEP, rather than testing where it is. A
 * step at 2000 centimetres per second and 60 frames a second is 33 centimetres,
 * which is smaller than a character but not by much, so testing only the end of
 * a step would let a thin target fall between two of them. Each step therefore
 * asks who is inside the capsule from where it was to where it now is, which is
 * the volume it actually passed through.
 *
 * A LOB IS REAL PROJECTILE MOTION, AND THAT IS A STATEMENT ABOUT SPEED, NOT
 * ABOUT SHAPE. Issue #465. The shape was already a parabola; what was wrong was
 * how the projectile moved along it. The old step held the speed THROUGH THE
 * AIR constant, so the steeper the path the less ground it covered per second:
 * over a ten metre throw from a hand to the floor its horizontal speed was 80%
 * of the figure at launch, 97% halfway and 62% at the landing, and over a two
 * metre one, 97% and 41%. It crossed the ground early and then sank slowly onto
 * the marker, which the project owner reported from play. Gravity acts downward
 * and nothing acts sideways, so a thrown object holds its HORIZONTAL speed and
 * lets only the vertical one change -- meaning it covers ground at a steady
 * rate and its descent speeds up. That is what happens here now.
 *
 * PIERCE DECIDES WHAT A HIT DOES TO IT. One that pierces passes through and
 * keeps its speed, hitting each enemy once, until its pierce budget runs out.
 * One that does not pierce stops at the first enemy it touches and hits in a
 * radius there. All four designed piercing skills are written `Pierce=99`, which
 * no real fight exhausts, so in practice they cross the whole range.
 *
 * WORLD GEOMETRY STOPS IT. A line trace on the visibility channel runs over the
 * same step, and a blocking hit ends the flight at the impact point. That is
 * what makes cover mean something.
 *
 * WHAT IT LOOKS LIKE IS THE CALLER'S BUSINESS. It carries a placeholder sphere
 * from engine content, which is what every player skill still uses, and `Fire`
 * takes an optional mesh for a caster that has one. The Brute passes the rock
 * out of the Paragon pack. Baking a mesh into this class instead would give a
 * fire bolt and a thrown boulder the same appearance, because all 398 rows of
 * `game/Data/WeaponSkills.csv` come through here. Issues #403 and #404.
 *
 * IT ALSO CARRIES A PARTICLE EFFECT, and that one IS baked in rather than being
 * the caller's business, because it is the same shape for every projectile:
 * `UCataclysmProjectileEffect::AttachTo` gives it the glowing head and the trail
 * of `NS_Proj_Body`, coloured from the firer's damage type. One asset serves all
 * eight types, so a Demonic bolt and a Void bolt differ by a data row rather
 * than by an asset -- see `docs/Niagara_Conventions.md` section 5.
 * `ACataclysmGroundZone` still has the gap this one used to have.
 *
 * WHY IT DEALS ITS OWN DAMAGE rather than calling back into the ability that
 * fired it. A projectile can outlive its caster, and an ability that ended
 * cannot be asked to hit anything. Everything it needs -- the damage percent,
 * the tags that scope the caster's modifiers, and whether it sets what it hits
 * alight -- is copied onto it when it is fired.
 */
UCLASS()
class CATACLYSM_API ACataclysmProjectile : public AActor
{
	GENERATED_BODY()

	/** The burst of one, made as an area skill's strike is. See `CataclysmAreaStrikes.h`. */
	friend class FCataclysmShotsBurst;

public:
	ACataclysmProjectile();

	/**
	 * Fire one. It starts moving on the next tick.
	 *
	 * @param Instigator     who fired it. It never hits them, and it takes their side.
	 * @param From           where it starts
	 * @param To             where it is aimed. The direction and the range come from this.
	 * @param InRadiusCm     how wide it is
	 * @param InSpeed        centimetres per second. Zero or less spawns nothing.
	 * @param InPierce       how many enemies it passes THROUGH. Zero stops at the first.
	 * @param bInReturns     whether it comes back to where it started
	 * @param InDamagePercent percent of the caster's weapon damage one hit deals
	 * @param InSkillTags    the firing skill's tags, which scope the caster's modifiers
	 * @param bInBurns       whether it sets what it hits alight
	 * @param InBodyMesh     what the flying object looks like. Null keeps the
	 *   placeholder sphere, which is what every player skill uses today.
	 * @param InFlightSeconds how long a LOBBED shot stays in the air. Zero, which
	 *   is what every player skill passes, means it does not lob: it travels
	 *   flat at InSpeed. Above zero it follows real projectile motion onto
	 *   `To` and InSpeed is not used, because a ballistic shot does not have
	 *   one speed. See ApexHeightCm.
	 * @param InCritChancePercent the firing skill's own base critical strike
	 *   chance. -1, the default, means the skill states none and the hit takes
	 *   the firer's own attribute, which is what an enemy's thrown rock does and
	 *   what every player skill does today. Issue #657.
	 * @param InSkillHealthCostPercent what the firing skill cost, as a share of
	 *   the firer's maximum health. -1, the default, means no skill cost is
	 *   known, which is what an enemy's thrown rock passes. Issue #983.
	 * @param InFiringSkill the skill that fired it, carried so what it hits can
	 *   name the skill. Null, the default, for anything no skill fired, such as
	 *   an enemy's thrown rock. Issue #41, slice 4.
	 * @return the projectile, or null if the world or the caster is missing, or if
	 *   it was given neither a speed nor a flight time
	 */
	static ACataclysmProjectile* Fire(AActor* Instigator, const FVector& From,
									  const FVector& To, float InRadiusCm,
									  float InSpeed, int32 InPierce, bool bInReturns,
									  float InDamagePercent,
									  const FGameplayTagContainer& InSkillTags,
									  bool bInBurns,
									  UStaticMesh* InBodyMesh = nullptr,
									  float InFlightSeconds = 0.0f,
									  float InCritChancePercent = -1.0f,
									  float InSkillHealthCostPercent = -1.0f,
									  const UGameplayAbility* InFiringSkill = nullptr,
									  bool bInQuickCast = false);

	/**
	 * Swap what the flying object looks like, and size it to BodyRadiusCm.
	 *
	 * CHOSEN BY WHOEVER FIRES, NEVER BAKED IN. This class is generic: every
	 * projectile skill in game/Data/WeaponSkills.csv uses it, so giving it a
	 * rock in its constructor would make every player fire bolt a rock. The
	 * Brute passes its own; nothing else passes anything and keeps the sphere.
	 * Issue #404.
	 *
	 * SIZED FROM THE MESH'S OWN BOUNDS, not from an assumption about how big it
	 * is. The engine's basic shapes occupy a 100 centimetre cube and a mesh out
	 * of an art pack does not, so a scale worked out for one is meaningless for
	 * the other. Both come out at BodyRadiusCm, which is the width the sweep
	 * uses, so what the player sees and what hits them stay the same size.
	 *
	 * A null mesh leaves whatever is already there.
	 */
	void SetBodyMesh(UStaticMesh* Mesh);

	/**
	 * Draw every slot of the body `SetBodyMesh` laid in this material, for a mesh whose own cannot be used: the Brute's
	 * rock, whose pack material does not compile for a packaged game (issue #2975). Null, or no mesh, changes nothing.
	 */
	void SetBodyMaterial(class UMaterialInterface* Material);

	/**
	 * Draw a weapon the player threw: this mesh, placed on the projectile by `Relative`, which is
	 * `UCataclysmWeaponMeshes::ThrownFor`.
	 *
	 * NOT `SetBodyMesh`, WHICH SIZES A MESH TO THE SHOT'S BODY RADIUS. A rock is drawn as wide as what it hits; a sword
	 * is drawn as long as the sword in the hand. Sized to Skirmish's 40 cm body, the 18 cm wide sword would be drawn 3.9
	 * metres long, and sized to Sundering Throw's 1.5 metre line, 33 times its length. What the shot strikes is
	 * unchanged: the sweep never reads the mesh.
	 *
	 * Turned with the actor, which faces the travel and turns again on a glance, a return and a pull.
	 */
	void DrawAsAThrownWeapon(UStaticMesh* Mesh, const FTransform& Relative);

	/**
	 * The base of the thrower's own weapon this shot is, or None when it is no thrown weapon. Set once, as it is thrown, because the next blow may be the
	 * other hand's: what it leaves behind, in a body or on the floor, is drawn as the same one. 2026-12-31.
	 */
	FName ThrownBase;

	/** And how well kept it is drawn (`UCataclysmWeaponMeshes::WornKept`), set with `ThrownBase`; 0.6 is as it was made. 2027-01-01. */
	float ThrownKept = 0.6f;

	/**
	 * DRAW THE BODY AS `Mesh`, turned by `Turn`, its LONGEST SIDE `DrawnRadiusCm` from its middle each way, and its
	 * bounds centred on the shot; and pitch it along its flight each step when `bPointsAlong` (falling projectiles,
	 * part 3 of 3: a lob drawn as a stone, a bottle, an arrow or a sword).
	 *
	 * BY THE LONGEST SIDE, NOT THE WIDTH `CataclysmMeshWidth::ScaleFor` reads (X and Y only): a model long along Z, as
	 * the pack's swords are, would be drawn ten times its length by its width. Centred, because a pack's origin is not
	 * always at the middle: the falling arrow's is 46 cm from it.
	 *
	 * NOT `SetBodyMesh`, WHICH SIZES THE MESH TO `BodyRadiusCm`: for a piercing shot that is the width it strikes, and a
	 * model is drawn at the width ruled for it. What the shot strikes is unchanged: the sweep never reads the mesh.
	 *
	 * A null mesh (the pack absent) keeps the glowing ball and still sets the pointing. Returns whether a mesh was laid.
	 */
	bool DrawBodyAs(UStaticMesh* Mesh, float DrawnRadiusCm, bool bPointsAlong, const FQuat& Turn = FQuat::Identity);

	/** The width `DrawBodyAs` drew the body at, or nought when it was not called or laid no mesh. */
	float DrawnBodyRadiusCm() const { return BodyDrawnRadiusCm; }

	/**
	 * THE MODEL'S PATH A CALLER ASKED THIS SHOT TO BE DRAWN AS (`FCataclysmShotModels::Draw`), whether or not it loaded.
	 * A worktree has no art pack, so a test reads this to tell a shot asked for a model from one that keeps the ball.
	 */
	const FString& ModelAskedFor() const { return AskedForModelPath; }
	void NoteModelAskedFor(const TCHAR* Path) { AskedForModelPath = Path ? Path : TEXT(""); }

	/**
	 * Turn the drawn body about the vertical through the shot's centre at this many turns a second, from where it is
	 * laid now, on every step from here on. Nought, the default, turns nothing. What the shot strikes is unchanged.
	 * Spinning Axe's and Emberhurl's text says the greataxe is hurled "spinning". Ruled 2026-12-09.
	 */
	void SpinsAsThrown(float TurnsPerSecond);

	/** The turns a second set by `SpinsAsThrown`; nought for a shot that does not spin. */
	float ThrownTurnsPerSecond() const { return SpinTurnsPerSecond; }

	/**
	 * Stand the drawn body on its edge and roll it along the floor as a wheel rolls, until it turns to come back; then it tips over and spins flat.
	 * Said after `SpinsAsThrown`. What the shot strikes is unchanged.
	 */
	void RollsOnItsEdge() { OnItsEdge = 1.0f; }
	/** The same, and it does not sink to the floor: a small axe that turns over in the air, blade over handle. */
	void TurnsOverInTheAir()
	{
		OnItsEdge = 1.0f;
		bTurnsOverInTheAir = true;
	}
	bool DoesTurnOverInTheAir() const { return bTurnsOverInTheAir; }
	/** On its way back it flies still, handle first. Only seen. */
	void ComesBackHandleFirst() { bBackHandleFirst = true; }

	/** Its body flies the other way round from now on, for a spear that is called back out of the floor and does not spin. */
	void FliesHandleFirst();
	/** Whether it was told so. A look that hangs a weapon of its own on the shot asks. */
	bool DoesFlyHandleFirst() const { return bFliesHandleFirst; }
	/** 1 on its edge, 0 lying flat. */
	float HowFarOnItsEdge() const { return OnItsEdge; }

	/**
	 * A SHOT THAT IS ONLY SEEN, falling from the sky onto `Where` in `Seconds`: the owner, 2026-12-14, "Artillery strike
	 * and barrage and any of those kinda rain of arrow type skills should show actual projectiles falling from the sky as
	 * well btw", and "this applies to enemy abilities as well." Approved plan of 2026-12-14 (docs/DECISIONS.md).
	 *
	 * IT STRIKES NOTHING. The attack it shows keeps its own timer and deals its own damage at the same moment and for
	 * the same amount as before; this is started `Seconds` before that moment, so the two meet. It passes through
	 * enemies and walls, lays no burst at its end, and a void aura does not take it.
	 *
	 * Infernal Rain's fall (`ACataclysmDungeonGameMode::StepInfernalRain`), made shared: a lob with a flight time from
	 * `FallsFromHeightCm` up and `FallsFromSideCm` out along `FromSide`. NOT A STRAIGHT DROP, because a lob with no
	 * ground distance keeps its launch height (`ArcHeightAfter`) and `Fire` refuses it; the sideways start leaves the
	 * flight every other shot uses unchanged.
	 *
	 * @param FromSide   which side it comes from, on the ground plane; zero falls from +X
	 * @param BodyRadiusCm how big it is drawn: the glow's size, and half `Body`'s longest side, centred (`DrawBodyAs`)
	 * @param Body       the model it is drawn as, or null for the glow alone
	 * @param ColourTags tags whose `Element.*` colours the glow when the source names no damage type
	 * @param bPointsAlong whether the body is pitched along its flight, nose first: an arrow, a bolt, a sword
	 * @param bGlows     whether it is given the glow at all. FALSE FOR A MASSED VOLLEY'S ARROWS, which are the model
	 *                   alone: since #2808 an enemy's glow is never refused (`UCataclysmProjectileEffect::AttachTo`), so
	 *                   thirty-two arrows would be thirty-two effects (the approved plan of 2026-12-14, section D)
	 * @return the shot, or null with no world, no source, or no time to fall in
	 */
	static ACataclysmProjectile* FallOnto(AActor* Source, const FVector& Where, const FVector& FromSide, float Seconds,
										  float BodyRadiusCm, UStaticMesh* Body, const FGameplayTagContainer& ColourTags,
										  bool bPointsAlong, bool bGlows = true);

	/** How long a shot takes to fall from the sky: Infernal Rain's 0.75 seconds, the approved plan's figure. */
	static constexpr float SecondsToFall = 0.75f;

	/** How high a falling shot starts above where it lands: Infernal Rain's 15 metres. */
	static constexpr float FallsFromHeightCm = 1500.0f;

	/** How far to the side a falling shot starts: 3 metres, the approved plan's figure, so the fall is steep. */
	static constexpr float FallsFromSideCm = 300.0f;

	/**
	 * A shot that is only seen and circles `Around` until it is destroyed, with the body of `LooksLike`: one Orbit caught (the
	 * Singularity's tree, 2026-12-22). It strikes nobody. Null in a world that spawns nothing.
	 */
	static ACataclysmProjectile* CircleOnlySeen(AActor* Around, const ACataclysmProjectile& LooksLike, float CircleCm,
												float SecondsPerTurn, float StartYawDegrees);

	/** Whether this is a shot that is only seen (`FallOnto`, `CircleOnlySeen`). */
	bool IsOnlySeen() const { return bOnlySeen; }

	/** Whether its body is pitched along its flight each step (`FallOnto`'s `bPointsAlong`). */
	bool PointsAlongItsFlight() const { return bPointsAlongItsFlight; }

	/**
	 * Whether `Fire` asked for its glow (`UCataclysmProjectileEffect::AttachTo`). Read by tests: the effect itself is
	 * null in every automation test, which runs with -nullrhi, so the asking is what a test can see.
	 */
	bool AskedForAGlow() const { return bAskedForAGlow; }

	/**
	 * The tags of the skill that fired this, which include its `Element.*`.
	 *
	 * READ ONLY, AND DELIBERATELY NOT A SETTER. The tags are decided once by
	 * `Fire` and a projectile whose firing skill could be changed in flight
	 * would resolve its damage against modifiers that were not in play when it
	 * was thrown.
	 *
	 * WHAT READS IT FROM OUTSIDE. `UCataclysmProjectileEffect::DamageTypeFor`,
	 * to draw a player's bolt in the damage type its skill row names instead of
	 * the authored white. Issue #803.
	 */
	const FGameplayTagContainer& FiringSkillTags() const { return SkillTags; }

	/** Unit vector along its travel on the ground plane, for tests and for a rule that re-aims it. */
	const FVector& TravelDirection() const { return Direction; }

	/** The percent of its firer's weapon damage one hit deals; zero for a shot that only shows. */
	float DamagePercentOfAHit() const { return DamagePercent; }

	/** Have it deal `Percent` of what it was fired with. Before it first moves. */
	void DealsOnly(float Percent) { DamagePercent *= FMath::Max(0.0f, Percent) / 100.0f; }

	/**
	 * Move forward by one step and hit whatever that step passed through.
	 *
	 * PUBLIC SO A TEST CAN DRIVE IT. The automation tests build a world with
	 * `UWorld::CreateWorld` and never tick it, which is why every other template
	 * exposes its one repetition the same way -- `SwingOnce` on a strike,
	 * `Pulse` on an aura, `SummonOne` on a summon.
	 *
	 * @return true while it is still flying, false once it has finished
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Projectile")
	bool Step(float DeltaSeconds);

	/**
	 * DRAWN FROM `World` ON, drawing in to its own line within `WithinCm` of flight. Only the picture: the shot begins, flies,
	 * strikes and ends where it did. For one whose thrower is seen to throw it from elsewhere than its middle.
	 */
	void IsDrawnFrom(const FVector& World, float WithinCm);

	/** How far beside the shot it is drawn now, in the world. */
	FVector DrawnBesideBy() const;

	/**
	 * Turn toward the centre of the nearest registered pulling zone that covers this point, by at most its figure
	 * times these seconds. Singularity Wells, issue #1605. See `ACataclysmGroundZone::SetProjectilePull`. A lobbed shot
	 * (`FlightSeconds` above zero) is never turned: it must land where it was aimed.
	 */
	void TurnTowardAPull(const FVector& At, float Seconds);

	/** Broadcast once, when it stops. The firing skill listens so it can leave ground. */
	FCataclysmProjectileFinished OnFinished;

	/** Broadcast where it turns to come back, once it faces the hand. */
	FCataclysmProjectileTurnsBack OnTurnedBack;

	/** Broadcast at each landing of one that skips, once it has struck there (`SkipsAlongTheGround`). */
	FCataclysmProjectileSkipLanded OnSkipLanded;

	/**
	 * Broadcast once, INSTEAD OF `OnFinished`, when it is taken out of the world before it has stopped: by a change of floor or
	 * a load, which clear every shot in the air. It lands nowhere, so nothing is left where it is. The firing skill listens,
	 * because its use waits for its shots: until 2026-12-24 nothing told it, the use never ended, and its key did nothing
	 * until the weapon was taken off.
	 */
	FCataclysmProjectileFinished OnRemoved;

	/**
	 * Broadcast once, when a projectile given `SplitsInto` stops on the enemy it splits on, AFTER that stop's strike and
	 * BEFORE `OnFinished`. The firing skill listens and fires the swords it splits into (Skirmish's skill enchantment,
	 * WAR-SW-S-7, 2026-12-09), so they are counted as its use's before this one's finish is.
	 */
	FCataclysmProjectileSplits OnSplit;

	/**
	 * How many projectiles this one splits into at the first enemy it does not pass through, or nought for one that
	 * never splits, which is every projectile but those of a skill whose rows give it `projectile_split_count`. Set by
	 * `UCataclysmProjectileSkill` just after `Fire`. Path of Exile's Fork, read 2026-12-09: a projectile forks "the
	 * first time they hit an enemy and don't pierce it", so a piercing one splits where its pierces run out, and the
	 * split comes before a glance. A shot that stops on no enemy (its range, a wall, a void aura) does not split.
	 */
	int32 SplitsInto = 0;

	/**
	 * How many shards this projectile splinters into where its flight ends, or nought for one that never splinters, which
	 * is every projectile but those of a skill whose rows give it `projectile_splinters_at_end`: Marrow Lance's skill
	 * enchantment (DTH-STF-H-3, accepted by the coordinating session 2026-12-14), "Your Marrow Lance splinters where it
	 * ends into 5 shards in a fan, each dealing 40% of its damage". WHEREVER IT ENDS, its range, a wall or the enemy its
	 * pierces ran out in, and NOT where a split (`SplitsInto`) already forked it, nor where a void aura consumed it, it was
	 * sent back, or it came back to its thrower. Set by `UCataclysmProjectileSkill` just after `Fire`.
	 */
	int32 SplintersAtEndInto = 0;

	/** The percent of this projectile's damage each of its shards deals: 40 for Marrow Lance's row. 100 with no row. */
	float SplinterDamagePercent = 100.0f;

	/**
	 * Whether this projectile's finish detonates none of its caster's minions on its line. True for a shard (the
	 * coordinating session's ruling of 2026-12-14 for Marrow Lance: the shards carry Necrosis and pierce and detonate
	 * nothing); false for every other projectile. Read by `UCataclysmProjectileSkill::FinishOneShot`.
	 */
	bool bDetonatesNoMinions = false;

	/**
	 * How many times this projectile's break where it stops goes on to break again, and how far, in centimetres, each
	 * goes: Nightshade's skill enchantment (DTH-FST-S-2, accepted by the coordinating session 2026-12-14), "Nightshade's
	 * vial bounces on from where it breaks 2-3 times, 4 meters each toward the nearest enemy, breaking again each time".
	 * ONLY A SHOT THAT BREAKS WHERE IT STOPS (`bDetonatesWhenItStops`, a shot that does not pierce). EACH BOUNCE GOES TO
	 * THE NEAREST ENEMY within `BreakBounceCm` of the last break that no break of this throw has struck yet (the
	 * coordinating session's ruling Q4): so with no such enemy the chain ends, and a throw with one enemy within reach
	 * breaks once. EACH BOUNCE IS A VIAL THAT FLIES, the owner's ruling of 2026-12-14 on shots that strike at once, "Yes,
	 * they should be travelling bolts. As should any other skill that uses a projectile like that": as this one finishes,
	 * the firing skill fires one more of its projectiles from where this one broke toward that enemy, at this one's
	 * speed (`FireTheSplit`), which breaks where it stops as this one did and carries one bounce fewer. It never strikes
	 * what any earlier vial of the throw struck, and nothing marks the floor (the owner's ruling of the same day: player
	 * abilities need no ground markers). Nought and nought for every other projectile. Set by
	 * `UCataclysmProjectileSkill` just after `Fire`, and on a bounce by `BeginsAsASplitOf`.
	 */
	int32 BreakBounces = 0;
	float BreakBounceCm = 0.0f;

	/**
	 * HOW LONG IT HANGS WHERE IT STOPS BEFORE IT BURSTS, in seconds, and what it draws meanwhile: "Dark Star hangs at its point
	 * for 3 seconds before it bursts, and draws every enemy within 5 meters toward it at 1.5 meters a second" (VOI-GS-S-2,
	 * approved by the owner 2026-12-23). Only for a shot that bursts where it stops; the burst is the one it was fired with.
	 * While it hangs it moves nowhere, strikes nobody and is not finished. IT HANGS WHEREVER ITS FLIGHT ENDS: at the point it was
	 * aimed at, or before it, at the enemy or the wall it met. Only one ended by `StopWhereItIs` bursts at once. Nought for
	 * every other projectile. Set by `UCataclysmProjectileSkill` just after `Fire`.
	 */
	float HangsForSeconds = 0.0f;
	float HangDrawsWithinCm = 0.0f;
	float HangDrawsCmPerSecond = 0.0f;

	/**
	 * THE PULL OF ITS BURST, FOR A SHOT THAT HANGS, in centimetres (nought for the whole way), and the place it goes to when that
	 * is not where the firer stands. What the burst pulls by when the skill that fired it is gone; with the skill there, the
	 * skill lays it (`UCataclysmSkillTemplate::LayWhatALandedShotCarries`). A change of weapon takes every skill back, and "let
	 * the star carry its own pull, so that a change of weapon alters nothing" (the coordinating session, 2026-12-23). Unset for
	 * every other projectile. Set by `UCataclysmProjectileSkill` just after `Fire`.
	 */
	TOptional<float> ItsOwnPullCm;
	TOptional<FVector> ItsOwnPullGoesTo;

	/** Whether its burst pulls to its own middle (`UCataclysmSkillTemplate::PullsToWhereItBurstsStat`), as the user's rows stood
	 *  when it was fired. Set by `Fire`. */
	bool bPullsToWhereItBursts = false;

	/** Whether it hangs where it stopped now. */
	bool IsHanging() const { return HangSecondsLeft > 0.0f; }

	/**
	 * WHAT IS SEEN OF IT WHILE IT HANGS, in place of what flew, and begun by this as it begins to. ASKS NOTHING OF THE SKILL, which may be gone by then. Set by
	 * `UCataclysmProjectileSkill` just after `Fire`, for a skill that has a look for it. It is over with the shot, however that ends.
	 */
	TFunction<TArray<TWeakObjectPtr<UObject>>(const ACataclysmProjectile& Hanging)> ShowsItHanging;
	TArray<TWeakObjectPtr<UObject>> HangLooks;

	/** IT SINKS TO KNEE HEIGHT AS IT HANGS, in what is seen and not in the rules: so high over the floor is the middle of it, and there its burst is drawn. */
	static constexpr float HangsSeenOverTheFloorCm = 55.0f;
	bool bWasSeenHanging = false;

	/** Whether the use that fired it ended as it left the hand, so its finish says nothing of the use running then. */
	bool bItsUseIsOver = false;

	/**
	 * EVERYTHING ELSE ITS USE HELD FOR ITS BLOWS, as the firing skill held it when this was fired: whether the use deals
	 * damage at all, what was walked before it, how wide a worn row made it strike, the Fervour it spent, where it started.
	 * One record for every shot of a use, a split's and a detonated minion's lance among them. The owner's rule of
	 * 2026-12-30: a player's skill is used again as soon as its own swing is over, so the skill is often on a later use
	 * when this lands, and what it then asks of the skill is answered as its own use (`FCataclysmAsAnEarlierUse`).
	 * Null for a shot no skill template fired. Set by `Fire`; read through `FiguresItCarries`.
	 */
	TSharedPtr<const FCataclysmUseFigures> FiguresOfItsUse;

	/**
	 * The figures of the use that fired this, with what the shot itself carries of them: its use's number
	 * (`UseNumberItCarries`), what that use spent (`SpentIncreasePercent`, `SpentMoreMultiplier`) and what it cost.
	 */
	FCataclysmUseFigures FiguresItCarries() const;

	/** Which bounce of its throw this vial is: nought for the one thrown, 1 for the first bounce. Read by tests. */
	int32 BounceNumber = 0;

	/**
	 * How far, in centimetres, this projectile looks for a cursed enemy to turn toward, or nought for one that never
	 * seeks, which is every projectile but those of a skill whose rows give it `projectile_seeks_cursed_metres`.
	 * Malefice's skill enchantment, DEM-WND-H-6, ruled by the coordinating session 2026-12-09: "Malefice seeks: it turns
	 * toward the nearest cursed enemy ahead of it within 20 meters that it can still reach". Set by
	 * `UCataclysmProjectileSkill` just after `Fire`. See `TurnTowardWhatItSeeks`.
	 */
	float SeeksCursedWithinCm = 0.0f;

	/**
	 * Whether it turns toward the nearest enemy ahead of it that carries no Void Splinter and that it can still reach: Null
	 * Bolt's skill enchantment, VOI-WND-H-1, 2026-12-23. By the same turn, the same width ahead and the same looks as the two
	 * seeks around it, BUT ALL ITS FLIGHT LONG: it passes through enemies and splinters each, so the next is another.
	 */
	bool bSeeksUnsplintered = false;

	/**
	 * How far, in centimetres, it finds another enemy to fly on to when the one it struck has died of it, or nought for one
	 * that stops there as every other does: Shard Rain's skill enchantment, VOI-STF-S-2, 2026-12-23. For a shot that does not
	 * pierce. IT STRIKES BY TOUCH THEN, and the burst where it stops leaves out whoever it touched, so nobody is struck twice.
	 */
	float FliesOnAfterAKillCm = 0.0f;

	/**
	 * Lens, a keystone of the Singularity's tree (`Singularity_keystone_b_kC`, 2026-12-22): "Until they first hit, your
	 * projectiles turn toward the enemy ahead of them, within 5 metres, that has the most other enemies within 2 metres of it.
	 * They pass through staggered enemies." A figure in metres, asked in `Fire` of whoever fires, so it reaches every
	 * projectile of theirs. The neighbours are the real ones; of two enemies with as many, the nearer. A cursed enemy that the
	 * figure above finds comes first. NOT FOR A SHOT THAT IS SENT AT ONE ENEMY, which turns toward that one alone.
	 */
	static const TCHAR* SeeksTheCrowdMetresStat;

	/** What the stat above came to as this was fired, in centimetres. Nought with no keystone. */
	float SeeksTheCrowdWithinCm = 0.0f;

	/** Whether this passes through a staggered enemy, striking it and spending no pierce: the same keystone's. */
	bool bPassesThroughStaggered = false;

	/**
	 * The share of its figure, in percent, this projectile strikes for on its way back, or nought for the whole of it,
	 * which is what every projectile holds but those of a skill whose rows give it `projectile_return_damage_percent`.
	 * Thrown Axe's skill enchantment, WAR-AXE-S-1, ruled by the coordinating session 2026-12-12: "Your Thrown Axe returns
	 * to your hand after its last ricochet, hitting every enemy on the way back for 50% damage". Set by
	 * `UCataclysmProjectileSkill` just after `Fire`; held at 100 at most where a contact reads it.
	 */
	float ReturnDamagePercent = 0.0f;

	/**
	 * The more damage, in percent, each contact of this projectile deals for every enemy it has already landed on, or
	 * nought for none, which is what every projectile holds but those of a skill whose rows give it
	 * `projectile_more_damage_per_enemy_pierced`. Skewer's skill enchantment, DEM-SPR-S-1, ruled by the coordinating
	 * session 2026-12-14: "Skewer deals 15%-25% more damage to each enemy for every enemy it has already run through". And
	 * those of a skill whose own row states `MoreDamagePer` with `ScalingSource=Pierced`: Lance of Nothing, 2026-12-21.
	 * Set by `UCataclysmProjectileSkill` just after `Fire`. A contact multiplies its figure by one plus this times the
	 * enemies landed on before it, counted to `MostEnemiesPiercedCounted` at most.
	 */
	float MoreDamagePerEnemyPiercedPercent = 0.0f;

	/**
	 * The most enemies already landed on that `MoreDamagePerEnemyPiercedPercent` counts. A JUDGEMENT OF THE COORDINATING
	 * SESSION, 2026-12-14: the sentence states no cap, and without one a Horde line of 30 would take 6.8 times the first
	 * hit at 20%. Last Epoch caps its Javelin's damage per enemy pierced for the same reason. At 20%, the sixth enemy
	 * and every one after it take twice the first hit.
	 */
	static constexpr int32 MostEnemiesPiercedCounted = 5;

	/**
	 * Make this shot strike `Enemy` alone: it turns its whole heading toward `Enemy` each sub-step while `Enemy` lives,
	 * and passes through every other enemy as through one in `NeverStrikes`, neither striking it nor stopping at it nor
	 * striking it with the blast where it stops. Gallows Chain's skill enchantment (DTH-WHP-S-7, ruled by the
	 * coordinating session 2026-12-12): "hooks the farthest enemy within 14 meters instead of the first, passing over
	 * the others". It still stops at its range. An `Enemy` that dies first leaves a shot that strikes nobody. Null does
	 * nothing. Set by `UCataclysmProjectileSkill` just after `Fire`.
	 */
	void StrikeOnly(AActor* Enemy);

	/**
	 * Whether this shot's glances go back and forth between the first two enemies it strikes, instead of on to the
	 * nearest enemy it has not struck: Carom's skill enchantment (DEM-AXE-H-3, ruled by the coordinating session
	 * 2026-12-12), "Your Carom glances back and forth between the first two enemies it strikes instead of seeking new
	 * ones". Once two are struck, each glance goes to whichever of the two it did not just strike and passes over every
	 * other enemy (`StrikeOnly`); when that one is dead or beyond glance reach the glances end and the shot returns, as
	 * a throw with nothing left to glance to does. Set by `UCataclysmProjectileSkill` just after `Fire`.
	 */
	bool bGlancesBetweenFirstTwo = false;

	/**
	 * Carry `Firer` along with this shot on its way out, and never bring the shot back: Emberhurl's skill enchantment
	 * (DEM-GAX-S-1, accepted by the coordinating session 2026-12-14), "Emberhurl carries you with the greataxe: you travel
	 * its 12 meters with it through the line and land where it turns, and it does not come back". Called by
	 * `UCataclysmProjectileSkill` just after `Fire`.
	 *
	 * THE SHOT DOES NOT RETURN, so it ends where a returning shot would have turned. EACH SUB-STEP OF ITS FLIGHT MOVES THE
	 * FIRER BY THE SAME DISTANCE ALONG THE GROUND, swept, so a wall stops the firer (`UCataclysmMovement::MoveWithoutSticking`),
	 * and through enemy bodies for the whole carry (`ACataclysmCharacterBase::SetMovesThroughHostiles`). When the shot
	 * ends, however it ends, the carry ends there: the firer's bodies are solid again and it is stepped out of any body it
	 * stands inside, back toward where the carry began. A firer that is not a character is carried the same way but never
	 * passes through bodies. Nothing for a null firer.
	 */
	void CarryItsFirer(AActor* Firer);

	/** What flies with a shot that goes through its enemies, as strong as the blows of it have grown (`MoreDamagePerEnemyPiercedPercent`). */
	TArray<TWeakObjectPtr<UObject>> FlightLooks;

	/** What is drawn on the firer while it is carried. Set by the skill, ended with the carry. */
	TArray<TWeakObjectPtr<UObject>> CarriedLooks;

	/** Whether this shot is carrying its firer now. Read by the firing skill and by tests. */
	bool IsCarryingItsFirer() const { return Carried.IsValid() && !bFinished; }

	/**
	 * Fly round the thrower on a circle instead of flying out: Skirmish's skill enchantment (WAR-SW-S-2, accepted by the
	 * coordinating session 2026-12-13), "Your Skirmish's sword circles you at 3 meters for 4 seconds instead of flying,
	 * striking each enemy it passes once every 0.5 seconds". Set by `UCataclysmProjectileSkill` just after `Fire`.
	 *
	 * THE CIRCLE IS ROUND WHERE THE THROWER STANDS NOW, every sub-step, so it goes where the player goes. It starts
	 * `StartYawDegrees` round from the world's X axis (the aimed direction, for the first of a use; Q2) and turns
	 * anticlockwise seen from above, one whole turn each `SecondsPerTurn`, for `Seconds`, and then ends where it is, with
	 * no blast and no return.
	 *
	 * ONE STRIKE PER ENEMY PER TURN (Q1): the record of whom it struck is emptied each whole turn, as `BeginReturn` empties
	 * it for a return leg. IT PASSES THROUGH EVERY ENEMY (Q4) and WALLS DO NOT STOP IT (Q3): its circle is not traced
	 * against the world. IT IGNORES EVERY STEERING FIGURE (Q8): it does not glance, seek, return, split, or go off where
	 * it stops. AND IT STRIKES ON ITS OWN ACCOUNT, not as one of its use (Q7 as judged): another sword of the same use
	 * having struck an enemy does not keep this one from striking it.
	 *
	 * Nought or less for any figure leaves the shot as it was.
	 */
	void CirclesItsThrower(float CircleCm, float Seconds, float SecondsPerTurn, float StartYawDegrees);

	/** Whether `CirclesItsThrower` made this shot circle. Read by tests. */
	bool IsCircling() const { return bCircles; }

	/** The circle's radius in centimetres, nought for a shot that does not circle. Read by tests. */
	float CircleRadius() const { return bCircles ? CircleRadiusCm : 0.0f; }

	/** How many whole turns this shot has made round its thrower. Read by tests. */
	int32 TurnsMade() const { return CircleTurnsMade; }

	/**
	 * Make this lobbed shot skip along the ground (Thrown Axe's skill enchantment, WAR-AXE-S-4, accepted by the
	 * coordinating session 2026-12-13): "it lands 3 times, 4 metres apart, and each landing strikes every enemy within 2
	 * metres with its 40% bleed chance". Set by `UCataclysmProjectileSkill` just after `Fire`, on a shot fired as a lob
	 * `SkipCm` long, so its first landing is `SkipCm` from where it was thrown (Q1: 4, 8 and 12 metres).
	 *
	 * AT EACH LANDING IT STRIKES every enemy within `SkipRadiusCm` of where it came down, as a shot that stops strikes
	 * round where it stopped, its own blow and its row's chances; and then, while landings are left, it is lobbed on
	 * again `SkipCm` further along the same heading, taking `HopSeconds` over it.
	 *
	 * EACH ENEMY IS STRUCK ONCE PER THROW (Q3): the landings share `StruckWhereItStopped`, and the shots of one use share
	 * the record `JoinsAUse` gives them (Q5). A WALL ENDS IT (Q4): a hop whose path along the ground is blocked is not
	 * made, and the shot ends where it last came down. IT DOES NOT RETURN (Q6), and it does not go off in its own radius
	 * when it ends, because its last landing has already struck.
	 *
	 * A count below 1, or no length, or no radius, leaves the shot as it was.
	 */
	void SkipsAlongTheGround(int32 Landings, float SkipCm, float SkipRadiusCm, float HopSeconds);

	/** Where each landing of a skipping shot came down, in order. Empty for a shot that does not skip. Read by tests. */
	const TArray<FVector>& SkipLandings() const { return SkipLandingPoints; }

	/** The one enemy `StrikeOnly` gave this shot, or null for every other shot. Read by tests. */
	const AActor* StrikesOnly() const { return bStrikesOnlyOne ? OnlyEnemy.Get() : nullptr; }

	/**
	 * The most a seeking projectile's heading turns toward the enemy it seeks, per second, on the ground plane. Ruled
	 * 2026-12-09, judgement (c): a starting figure, to tune in play. At Malefice's 26 m a second it is a turning circle of
	 * about 4.1 m radius, and 194 degrees over its whole 0.54 s flight. No shipped game read states one.
	 */
	static constexpr float SeekTurnDegreesPerSecond = 360.0f;

	/** How far either side of its heading an enemy may stand and still be sought. Ruled 2026-12-09, judgement (a). */
	static constexpr float SeekAheadDegrees = 90.0f;

	/**
	 * How often a seeking projectile with no enemy to seek looks for one, in seconds. Between looks it keeps the enemy it
	 * has, checked each sub-step, so a sub-step of a few thousandths of a second does not search the world each time.
	 */
	static constexpr float SeekSearchEverySeconds = 0.1f;

	/** The enemy this projectile is turning toward now, or null. Read by tests. */
	AActor* SoughtEnemy() const { return Sought.Get(); }

	/**
	 * Whether this projectile still seeks: given a reach, flying flat (a lob must land where it was aimed, ruled
	 * 2026-10-01), outward, not a split sword, and before its first strike. ALL THREE STOP AT THE FIRST STRIKE, ruled
	 * 2026-12-09 (C1 and C2): after a contact a glance goes where the ricochet rule sends it, a return flies back, and a
	 * split sword flies the parent's spread, none of them toward a cursed enemy.
	 */
	bool StillSeeks() const;

	/**
	 * Turn toward the nearest cursed enemy ahead of it and within reach, by at most `SeekTurnDegreesPerSecond` times these
	 * seconds, on the ground plane, and turn the actor with its heading, as `TurnTowardAPull` does. Called after it in each
	 * sub-step, so a Singularity Well and a seek both act, each limited by its own figure. Nothing for a projectile that
	 * does not seek (`StillSeeks`).
	 *
	 * WHICH ENEMY. One that carries a curse (`UCataclysmSkillEffects::CarriesACurse`), within `SeekAheadDegrees` of its
	 * heading, and no further than `SeeksCursedWithinCm` or the range it has left, whichever is shorter (ruled 2026-12-09,
	 * judgements (a) and (b)). Not one a hit would pass over: struck already, one it never strikes, or one another
	 * projectile of its use landed on (C3). The nearest of them.
	 *
	 * IT KEEPS THAT ENEMY while it stays one it would pick, and looks again only when it does not: dead, uncursed, behind
	 * it or out of reach. Last Epoch's Heartseeker re-picks "If the target dies"; a homing fireball that re-picks the
	 * nearest each moment changes course suddenly, which Last Epoch players report.
	 */
	void TurnTowardWhatItSeeks(const FVector& At, float Seconds);

	/** Whether this projectile was made by another's split. One made so never splits again. Read by tests. */
	bool IsASplitSword() const { return bIsASplitSword; }

	/** Whether this projectile stopped where it splits. Read by the firing skill and by tests. */
	bool SplitWhereItStopped() const { return bSplitsWhereItStops; }

	/** Whether this projectile splinters where it ended (`SplintersAtEndInto`). Read by the firing skill and by tests. */
	bool SplinteredWhereItEnded() const { return bSplintersWhereItEnds; }

	/** Whether this projectile's break bounces on (`BreakBounces`), and to where. Read by the firing skill and by tests. */
	bool BouncesOnWhereItBroke() const { return bBouncesOnWhereItBroke; }
	const FVector& WhereItBouncesTo() const { return BounceTo; }

	/**
	 * The enemies this projectile struck, its contacts and the blast where it stopped both, which the projectiles it
	 * splits into never strike. Only those still alive. Ruled by the coordinating session 2026-12-09 (judgement C).
	 */
	TArray<AActor*> EnemiesItSplitFrom() const;

	/**
	 * Make this a projectile `Parent` split into, just after `Fire`: it carries what `Parent` carried when it was fired
	 * (the percent a hit deals, the critical strike chance, the health cost, the next-use charges spent, where its use was
	 * cast from and by whom, the use's Fervour record), never strikes what `Parent` struck, never splits again, and does
	 * not return. Ruled by the coordinating session 2026-12-09 (judgements A, C and D).
	 */
	void BeginsAsASplitOf(const ACataclysmProjectile& Parent);

	/**
	 * Make this a lance a minion that `Parent` detonated drives, just after `Fire` (Marrow Lance's skill enchantment,
	 * DTH-STF-H-1, 2026-12-21): it carries what `Parent` carried when it was fired, as a split does, and detonates none of
	 * its caster's minions. A WHOLE LANCE OTHERWISE, so it splinters where it ends when a row says so.
	 *
	 * @param bMayStrikeWhomItStruck  false, and it never strikes what `Parent` struck; true for a skill that can shotgun
	 */
	void BeginsAsALanceDrivenBy(const ACataclysmProjectile& Parent, bool bMayStrikeWhomItStruck);

	/**
	 * Keep `Marker`, the circle that warned where this lobbed shot comes down, on the floor until the shot lands, and
	 * take it away then: when it stops (`Finish`), or when it is removed without stopping (`EndPlay`). Issue #3217, the
	 * owner's report of 2026-12-09: "the telegraph goes away only to catch a lobbed projectile when you move back".
	 * Ruled by the coordinating session the same day: a telegraph stays until the blow it warns of has landed.
	 * `ACataclysmEnemyController` hands a lob's circle over at the moment the creature lets go of the shot. Safe on
	 * null; a second call replaces the first circle, which is taken away.
	 */
	void KeepWarningUntilItLands(class ACataclysmTelegraphMarker* Marker);

	/** The circle `KeepWarningUntilItLands` gave it, while it still stands, or null. */
	class ACataclysmTelegraphMarker* LandingWarning() const { return HeldLandingWarning.Get(); }

	/** Where it was fired from. One end of the path it burned, if it burns one. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	FVector StartedAt = FVector::ZeroVector;

	/**
	 * The furthest it got from where it was fired.
	 *
	 * THE OTHER END OF THE PATH IT BURNED, and not the same as where it ended
	 * up. Emberhurl "returns to your hand", so a returning projectile finishes
	 * back at the caster; burning the line from where it started to where it
	 * finished would leave a patch at the caster's feet rather than the flight
	 * path the description promises.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	FVector FurthestReached = FVector::ZeroVector;

	/**
	 * How far, in centimetres, a stretch of `PathFlown` may stand from where the shot flew. A shot a Singularity Well bends
	 * turns a little at every step, and a corner for each would leave a patch of ground for each. A judgement: a quarter
	 * of a metre is a sixth of the narrowest ground a skill leaves along a path (Emberhurl's 1.5 m).
	 */
	static constexpr float PathToleranceCm = 25.0f;

	/**
	 * The way it flew: where it was fired from, each corner it turned at, `FurthestReached`, and for a shot that came back
	 * the way back too. Two points for a shot that flew straight, and the same point twice for one that has not moved.
	 * Issue #3250: what a shot leaves burning and the minions it sets off lie along this. Until 2026-12-21 they lay along
	 * the straight line from `StartedAt` to `FurthestReached`, which a shot bent by a Singularity Well or a glance never
	 * flew.
	 *
	 * THE WAY BACK ONLY WHERE IT IS ANOTHER WAY. A throw that comes straight back to a thrower who stood still flies one
	 * line twice, and that is one line here. After a glance, or to a thrower who has moved, it is a line of its own.
	 */
	TArray<FVector> PathFlown() const;

	/** How many legs it flew: one, or two when it came back. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Projectile")
	int32 LegsFlown() const { return bReturning ? 2 : 1; }

	/**
	 * Why its flight ended, in the words the line `Finish` logs: it struck an enemy, it ran out of pierces, something
	 * solid blocked it, it reached the end of its range, it came back to where it started, or a void aura consumed it.
	 * Read once it has finished; while it flies it names the end of its range, which is how a flight ends when nothing
	 * else ends it first. Owner report of 2026-12-02: "Armor piercing bolt seems to have an incredibly short range",
	 * and the packaged log had no line saying how far a bolt flew or why it stopped.
	 */
	const TCHAR* WhyItStopped() const { return StopReason; }

	/** Whether its flight ended back at its thrower, by its own way there or because the thrower called it back. */
	bool HasComeBack() const;

	/**
	 * End the flight where it is now, for `Why`, as any other end does (`Finish`): its listeners are told and it goes.
	 * For a skill that ends a flight early: Wraith Knife's skill enchantment, whose second press catches the knife where
	 * the thrower arrives (`UCataclysmProjectileSkill::ProjectileRecastGoesToItStat`, DTH-DAG-S-2, 2026-12-14). Nothing
	 * once it has finished.
	 */
	void StopWhereItIs(const TCHAR* Why);

	/**
	 * The firing skill's range with its increases (`UCataclysmSkillTemplate::ScaledRangeCm`), read when it was fired,
	 * or -1 for a shot no skill fired (an enemy's own shot, a test's). The line `Finish` logs prints it beside the
	 * range this shot was given, so a shot sent short of its skill's range shows as one.
	 */
	float SkillRangeWhenFiredCm() const { return ScaledRangeAtFireCm; }

	/**
	 * What the skill's Radius parameter means for this projectile.
	 *
	 * IT MEANS TWO DIFFERENT THINGS, and which one depends on Pierce. For a
	 * piercing skill it is the HALF-WIDTH OF THE LINE it hits along: Emberhurl,
	 * Chain of Coals, Hellbrand and Infernal Lance are all written `Radius=1.5`,
	 * a metre and a half either side of the throw. For one that does not pierce
	 * it is the BLAST RADIUS where it stops: Blood Pyre is `Radius=3` and Magma
	 * Quake `Radius=4`, which are the sizes of the pyre and the crater, not the
	 * size of the thing in the air.
	 *
	 * BodyRadiusCm is how wide the flying object is, and the two are only the
	 * same for a piercing projectile.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	float RadiusCm = 0.0f;

	/**
	 * How wide the flying object itself is, in centimetres.
	 *
	 * WHY IT IS NOT ALWAYS RadiusCm. Blood Pyre's `Radius=3` is a three metre
	 * blast. Using that as the width of the thing in the air would stop the
	 * projectile three metres short of the enemy it was thrown at, and the pyre
	 * would then go off in front of them rather than against them.
	 *
	 * NOT IN THE DATA, because the design never states it and it would be the
	 * same number written into 398 rows. It becomes a shape parameter the first
	 * time a skill needs its own.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	float BodyRadiusCm = 0.0f;

	/**
	 * How wide a projectile is when its Radius means something else.
	 *
	 * Chosen against the collision it has to meet rather than picked freely: an
	 * enemy's capsule is 48 centimetres across the radius, so a 40 centimetre
	 * body is a little narrower than the thing it is trying to hit. Narrower
	 * means a projectile never touches somebody it visually passed beside;
	 * wider would make near misses land.
	 */
	static constexpr float DefaultBodyRadiusCm = 40.0f;

	/**
	 * Centimetres per second ACROSS THE GROUND, and it does not change during
	 * the flight.
	 *
	 * FOR A FLAT SHOT it is simply the speed it was fired at, which is the
	 * whole of its motion.
	 *
	 * FOR A LOB it is worked out rather than given: the horizontal distance
	 * divided by FlightSeconds. That is not a detail of bookkeeping, it is the
	 * definition of projectile motion. Gravity acts downward and nothing acts
	 * sideways, so the horizontal component of a thrown object's velocity is
	 * constant from launch to landing while only the vertical one changes.
	 * Issue #465.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	float SpeedCmPerSecond = 0.0f;

	/** How much further it may travel before it has reached its aimed point. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	float RemainingRangeCm = 0.0f;

	/**
	 * How long a lobbed shot is in the air, in seconds. **Zero means it does
	 * not lob at all**, which is what every player skill passes and what this
	 * class did for everything before issue #459.
	 *
	 * WHY OPT-IN RATHER THAN ALWAYS ON. All 398 rows of
	 * `game/Data/WeaponSkills.csv` fire through this class. A lob applied to
	 * every one of them would turn each fire bolt into a mortar, so a caller
	 * that wants one asks for it, exactly as the Brute passes its own mesh
	 * rather than the class knowing about rocks.
	 *
	 * WHY TIME IS THE NUMBER GIVEN, rather than a speed or an angle or an
	 * apex. A ballistic solve needs exactly one input beyond the two ends and
	 * gravity, and the four candidates are not equivalent. Time is the one that
	 * matters for a TELEGRAPHED attack: the marker appears, and the player's
	 * window to leave is the wind-up plus the flight. Fixing the flight makes
	 * that window a designed number instead of an accident of how far away the
	 * player happened to be standing. Shipped games choose this deliberately --
	 * the Old School RuneScape wiki documents most ranged attacks scaling their
	 * hit delay with distance and specific weapons given "a fixed hit delay of
	 * 2 ticks regardless of distance" -- and Diablo 4's ground-circle attacks
	 * land a set moment after the circle appears. Issue #465.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	float FlightSeconds = 0.0f;

	/**
	 * How high above the straight line from launch to landing it rises, in
	 * centimetres. Zero for a shot that does not lob.
	 *
	 * DERIVED, NOT GIVEN, since issue #465. It is `g * t * t / 8`, which is how
	 * far a parabola sags below its own chord over a flight of t seconds. Two
	 * things follow that are worth knowing before reading a number off it:
	 *
	 * IT IS THE SAME HEIGHT AT EVERY RANGE, because it depends only on the
	 * flight time. A two metre lob and a ten metre lob taking the same time
	 * rise the same distance above their chords, so the short one looks steep
	 * and the long one shallow. That is what real thrown objects do.
	 *
	 * IT IS NOT SEPARATELY TUNABLE. Before #465 the apex was passed in and the
	 * flight time fell out of it; now the flight time is passed in and the apex
	 * falls out. There is one knob rather than two because gravity ties them
	 * together, and inventing a second would mean inventing a gravity.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	float ApexHeightCm = 0.0f;

	/**
	 * The downward acceleration a lobbed shot falls under, in centimetres per
	 * second squared.
	 *
	 * UNREAL'S OWN DEFAULT, which is `DefaultGravityZ=-980.0` in
	 * `Engine/Config/BaseEngine.ini`, so a thrown rock falls at the rate
	 * everything else in the engine falls at.
	 *
	 * A CONSTANT RATHER THAN THE WORLD'S GRAVITY, deliberately. A projectile
	 * fired by a telegraphed attack has to arrive when the telegraph promised,
	 * and reading `UWorld::GetGravityZ` would let a level with altered gravity
	 * silently change how high every enemy's lob rises. The flight time is a
	 * design number; this is what turns it into a shape.
	 *
	 * MASS DOES NOT APPEAR HERE AND NOTHING IS MISSING. In a vacuum every
	 * object falls at the same rate whatever it weighs, so a projectile weight
	 * would change nothing about where this rock goes or when it arrives.
	 * Unreal agrees: `UProjectileMovementComponent` -- the engine's own
	 * projectile mover -- contains no reference to mass at all, and even its
	 * `AddForce` is added straight to acceleration without being divided by
	 * one. What reads as weight is the shape of the arc and the fact that the
	 * descent accelerates, which is what this produces.
	 */
	static constexpr float LobGravityCmPerSecondSquared = 980.0f;

	/** How far above where a skipping shot came down its next hop is traced for a wall, in centimetres: clear of a
	 *  floor's small rises, below any wall's top. A judgement of the building session, 2026-12-13. */
	static constexpr float SkipWallTraceLiftCm = 50.0f;

	/**
	 * How long a lob stays in the air to sag `ApexFraction` of its own length.
	 *
	 * @param ApexFraction how high the throw peaks, as a share of how far it
	 *                     goes. A quarter is a 45 degree throw, which is what
	 *                     both lobbing enemies state.
	 * @param DistanceCm   how far it goes, measured ACROSS THE GROUND, because
	 *                     that is what the fraction is a fraction of.
	 * @return the flight time to hand to `Fire`, or zero when either input is at
	 *         or below zero -- which `Fire` reads as "not a lob".
	 *
	 * A PARABOLA SAGS `g * t * t / 8` BELOW ITS OWN CHORD, so a sag of
	 * `fraction * distance` is in the air for `sqrt(8 * fraction * distance / g)`.
	 * This is that inversion.
	 *
	 * WHY A FRACTION IS STATED AND A TIME IS COMPUTED, AND NOT THE OTHER WAY
	 * ROUND. Issue #474, on the Brute. A stated time decides the whole vertical
	 * part of the trajectory by itself -- the apex is `g * t * t / 8`, and the
	 * distance does not appear in it -- so a throw of three metres and one of
	 * fifteen given the same time peak at the same height, and the short one goes
	 * nearly straight up. A fraction cannot do that, because it is measured
	 * against the distance.
	 *
	 * HERE RATHER THAN IN EACH CALLER, which is issue #1140. Two enemies did this
	 * arithmetic in their own copies -- the Corrupted Sentinel's Brimstone Mortar
	 * and the Gatekeeper's Soulfall -- while a player skill could state an arc in
	 * its Shape Params that nothing read at all.
	 */
	static float LobFlightSecondsFor(float ApexFraction, float DistanceCm);

	/** How many more enemies it may pass through. One that does not pierce is zero. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	int32 PiercesLeft = 0;

	/** How many enemies it has hit, over its whole flight including any return. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	int32 EnemiesHit = 0;

	/**
	 * Whether it is a creature's QUICK CAST: a bolt fired with no marker on the ground, whose warning is the bolt in
	 * flight. Issue #2808. Set by `Fire` before the effect is attached, because `UCataclysmProjectileEffect::LookFor`
	 * draws a quick cast larger, brighter and with a denser trail: the owner's requirement of 2026-11-21, "Make sure
	 * those attacks can actually be seen. Like a flaming fireball that's obvious to the player".
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	bool bQuickCast = false;

	/**
	 * Whether its blows apply none of its FIRER's on-hit enemy modifiers, copied into each blow's
	 * `FCataclysmHitDelivery::bAppliesNoOnHitModifiers`, for a shot set after `Fire`. The Psyker's pillar shots set it
	 * from the coordinating session's ruling of 2026-12-05 until the ruling after the owner's sixth play the same day,
	 * which lets them lay Infernal Brand's stacks because they are seen and stepped out of; no shot sets it now. Kept so
	 * a shot that must apply none can say so. False for every shot.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	bool bAppliesNoOnHitModifiers = false;

	/**
	 * How many of its contacts LANDED: struck and not evaded. Issue #1686.
	 *
	 * NOT `EnemiesHit`, which counts an evaded contact too, because the figure
	 * `ApplyHit` returns is what was SENT. An evaded contact never connected
	 * (the ruling of 2026-09-04), so it does not make the next contact a
	 * later one. A detonation counts as one landing however many it catches,
	 * and a return pass carries on the same count.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	int32 LandedContacts = 0;

	/**
	 * The first enemy one of its contacts LANDED on, over its whole flight, or null. Set where `LandedContacts` first
	 * counts one. Read when it finishes by a firing skill that orders something on that enemy: Gravebell thrown and
	 * returning orders its command strike there (DTH-GS-H-2, 2026-12-14).
	 */
	TWeakObjectPtr<AActor> FirstLandedOn;

	/**
	 * Increased damage the firing use spent from next-use charges, copied when
	 * it was fired. Issue #1833, phase 2. Nought for every projectile whose
	 * use spent none, and for every creature's.
	 *
	 * PUBLIC, beside `LandedContacts`, as a per-shot figure a test reads. It was
	 * declared beside `FiringSkill`, in the private section, and the first build
	 * of this change failed on the test that reads it (C2248).
	 */
	float SpentIncreasePercent = 0.0f;

	/**
	 * What the firing use's spent effectiveness charges multiply this shot's
	 * blows by, copied when it was fired; 1 for none. Issue #1833, timed
	 * grants. Public beside `SpentIncreasePercent`, for the same reason.
	 */
	float SpentMoreMultiplier = 1.0f;

	/**
	 * Which enemies it struck, skipping any destroyed since.
	 *
	 * WHAT ASKS FOR IT. The Wand's Malefice, "copying every curse it already
	 * carries onto the two nearest enemies": the skill that fired the bolt has
	 * to know which enemy the bolt reached, and until this the count above was
	 * the only thing it could learn.
	 *
	 * Held as a set internally so a piercing bolt cannot hit one enemy twice,
	 * and answered as an array because that is what a caller walks.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Projectile")
	TArray<AActor*> StruckEnemies() const;

	/**
	 * Make it glance from each enemy it hits to the next nearest.
	 *
	 * THE AXE'S CAROM AND NOTHING ELSE TODAY: "hurl your axe at an enemy up to
	 * 11 meters away. It glances from them to the next nearest and onward
	 * through three more, setting each one alight, then returns to your hand.
	 * Every enemy it touches after the first adds 20% to its damage."
	 *
	 * SET AFTER FIRING RATHER THAN PASSED IN. `Fire` already takes thirteen
	 * arguments and three more would make every existing call site harder to
	 * read for the one projectile that wants them.
	 *
	 * A GLANCE IS NOT A PIERCE, and the difference is what the object does after
	 * the hit. A piercing bolt carries straight on through, which is why it does
	 * not detonate; a glancing axe turns toward a new target and keeps its
	 * detonation for wherever it finally stops. Carom is not a piercing
	 * projectile and must not become one.
	 *
	 * WHEN IT RUNS OUT OF GLANCES it behaves exactly as it did before this
	 * existed: it stops at the next enemy and detonates there.
	 *
	 * @param InBounces          how many times it may glance onward
	 * @param InReachCm          how far it looks for the next enemy
	 * @param InDamagePercentPer percentage points of increased damage each
	 *                           enemy after the first adds
	 * @param bInKeepsItsBlast   true for a skill that states no bounce and was given them by a row. Ruled
	 *                           2026-10-07: such a shot strikes each enemy it glances from and still goes
	 *                           off in its radius where it finally stops. False, Carom's rule, by default
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Projectile")
	void GlancesOnward(int32 InBounces, float InReachCm,
					   float InDamagePercentPer, bool bInKeepsItsBlast = false);

	/** Whether a glance leaves the blast for where the shot finally stops. See `GlancesOnward`. */
	bool bKeepsItsBlast = false;

	/** The enemy it most recently touched, or null: one it has touched none, or that one is gone. */
	AActor* LastEnemyTouched() const { return LastTouchedEnemy.Get(); }

	/** How many more times it may glance onward. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	int32 BouncesLeft = 0;

	/**
	 * Whether stopping sets off the blast a non-piercing projectile makes.
	 *
	 * TRUE FOR EVERY PROJECTILE THAT DOES NOT GLANCE, which is all of them
	 * but Carom: one that does not pierce passes its target by without
	 * hitting and lets the blast in `Finish` do the hitting, so the blast is
	 * the whole point of stopping.
	 *
	 * CLEARED THE MOMENT IT GLANCES. An axe that glances has already struck
	 * what it touched, so a blast where it finally stops would hit that last
	 * enemy a second time. A test caught it: the third enemy took 300 where
	 * 140 was expected, which is its own hit plus the blast.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	bool bDetonatesWhenItStops = true;

	/**
	 * Whether this shot strikes nothing on its way and only with the blast where it stops. Every enemy under its flight
	 * is passed over, however low the shot is as it leaves or comes down. False for every projectile but the greataxe
	 * Infernal Plunge throws (DEM-GAX-M-6, accepted by the coordinating session 2026-12-13), whose leap went over the
	 * enemies between and slammed only where it landed. Set by `UCataclysmMovementSkill::ThrowTheWeapon` just after
	 * `Fire`.
	 */
	bool bStrikesOnlyWhereItLands = false;

	/** How many times it has glanced. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	int32 BouncesMade = 0;

	/** Whether it pierces at all. Decides whether stopping detonates in a radius. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	bool bPierces = false;

	/**
	 * Metres, asked with the firing skill's tags when it is fired: above nought, a PIERCING shot also strikes every
	 * enemy within this radius of where it stops, at `EndBurstDamagePercent` of its damage. "Your Siege Bolt bursts
	 * where its flight ends, dealing 50% of its damage in 3 metres" (pool row WAR-2HXB-H-4, the owner's "explodes at the
	 * end" example). A shot that does not pierce already blasts where it stops, in `Finish`, and is not given a second.
	 */
	static const TCHAR* EndBurstMetresStat;

	/** The share of the shot's damage its end burst strikes at, in percent. 100 when no row states one. */
	static const TCHAR* EndBurstDamageStat;

	/** `EndBurstMetresStat` in centimetres, copied when it was fired. Nought for no burst. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	float EndBurstRadiusCm = 0.0f;

	/** `EndBurstDamageStat`, copied when it was fired. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	float EndBurstDamagePercent = 100.0f;

	/**
	 * Whether its end burst may strike an enemy the shot already struck on its way: its firing skill could shotgun
	 * (`UCataclysmSkillTemplate::CanShotgun`) when it was fired. Read there because a single shot never carries
	 * `bShotguns`, which is set only for a use that fires several.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	bool bEndBurstStrikesAgain = false;

	/** How many enemies its end burst landed on. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	int32 EndBurstLandings = 0;

	/** Whether it is on its way back. Emberhurl "returns to your hand". */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	bool bReturning = false;

	/** Whether it has stopped. A finished projectile ignores further steps. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	bool bFinished = false;

	/** See `IsOnlySeen`. */
	bool bOnlySeen = false;

	/** Where the blast of a shot that stops struck (`Finish`), or unset for one that ends with none: one that pierces, was consumed or was sent back. */
	TOptional<FVector> BurstAt;

	/** Whether that blast landed on anybody: not on one that evaded it, nor on one the shot had glanced from before. */
	bool bItsBurstLanded = false;

	/** Of those it landed on, the one nearest to `BurstAt`. */
	TWeakObjectPtr<AActor> NearestItsBurstLandedOn;

	/** The enemy its way ended on: the nearest its burst landed on, or the one it touched last when that touch ended it (its last glance, its last
	 *  pierce). Null for one that ended anywhere else, whomever it struck on its way. */
	AActor* EndedOn() const;

	/** See `PointsAlongItsFlight`. */
	bool bPointsAlongItsFlight = false;

	/** See `DrawnBodyRadiusCm`. */
	float BodyDrawnRadiusCm = 0.0f;

	/** See `ModelAskedFor`. */
	FString AskedForModelPath;

	/** See `AskedForAGlow`. */
	bool bAskedForAGlow = false;

	/**
	 * Set by `FallOnto` around its call to `Fire` when the shot is to have no glow, and read by `Fire` before it asks
	 * for one. On the game thread only, as every projectile is fired.
	 */
	static bool bNextShotDrawsNoGlow;

	/** True when it stopped because world geometry blocked it. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Projectile")
	bool bBlockedByGeometry = false;

	/**
	 * WHETHER NO WALL STOPS IT: a gadget's shot, for a player who holds Combat Engineer's fifth point, "Your gadgets' shots
	 * pass through walls" (the owner's approval of 2026-12-21, line 23). Decided as it is fired, by `Fire` for a machine's own
	 * bolt and for every shot of the skill an enchantment's gadget casts, and by `ACataclysmMinion::LooseAWeaponBoltAt` for
	 * the player's bolt a machine looses; and kept by what it splits into. Asked by `TraceStep`, so it reaches a skip's next
	 * hop too. It ends at its range or on what it strikes, as a shot that meets no wall does.
	 */
	bool bPassesThroughWalls = false;

	/**
	 * The actor whose geometry stopped it, or null: for a shot that was not blocked, and for one whose blocker has
	 * since gone. A round boss room's pillar counts the Psyker's blocks that stop on it this way. Issue #3037, P4 of
	 * the Psyker's fight.
	 */
	AActor* WhatBlockedIt() const { return BlockedBy.Get(); }

	/**
	 * Whether a void aura has rolled for this shot: once is all it is ever rolled. The Null Emperor ten-piece, ruled
	 * 2026-10-17 (O9): "50% rolled once per projectile". Read by tests.
	 */
	bool bVoidAuraRolled = false;

	/** True when a void aura consumed it: it ended there and delivered nothing. Read by tests. */
	bool bConsumedByAVoidAura = false;

	/**
	 * The character that sent it back, when one did (`ACataclysmCharacterBase::SendsBackAShot`): it ended where it reached
	 * them, striking nothing and bursting nowhere. Null for every other shot. Read by tests.
	 */
	TWeakObjectPtr<AActor> SentBackBy;

	/**
	 * Whether Coil of Embers' row has caught this shot, or threw it back (`UCataclysmSelfBuffSkill::CatchShots`,
	 * DEM-WHP-P-6, 2026-12-18). A shot holding it is never caught again, so two coils cannot pass one back and forth.
	 */
	bool bCaughtByCoils = false;

	/**
	 * End this shot where it is, caught in a coil: no blast, no hit, no split, no splinters and no bounce, and it does not
	 * come back; `OnFinished` is still broadcast. Marks it `bCaughtByCoils`. Nothing once it has finished.
	 */
	void EndCaughtByCoils();

	/**
	 * End this shot where it is because its thrower has taken it back into the hand: Sundering Arc's skill enchantment
	 * (WAR-GAX-H-1, approved by the coordinating session 2026-12-19) recalls a Spinning Axe in flight at once. As
	 * `EndCaughtByCoils` ends a shot: no blast, no hit, no split, no splinters and no bounce, and it does not fly back;
	 * `OnFinished` is still broadcast, so the use that threw it ends as it would at the hand. Nothing once it has finished.
	 */
	void EndRecalledToTheHand();

	/**
	 * Whether the stretch `From` to `To` of this sub-step brought it within a void aura that consumes it, and if so
	 * end it there with no blast and no hit. See `UCataclysmVoidAura`. Asked by `Step` after it moves and before it
	 * hits anything, so a shot consumed on the step it would land delivers nothing. Never for a shot that deals
	 * nothing, such as a floor's falling fireball, whose patch is laid by the floor and not by the ball.
	 */
	bool TakenByAVoidAura(const FVector& From, const FVector& To);

	/**
	 * Make this one of the several projectiles one use of a skill fired. Ruled 2026-10-12 under the owner's
	 * delegation, for "Skills get +1-4 to projectile count": ONE ENEMY IS LANDED ON BY AT MOST ONE PROJECTILE OF ONE
	 * USE.
	 *
	 * THE PROJECTILES OF A USE SHARE ONE RECORD: for each enemy, the number of the projectile that first landed on
	 * it. `UCataclysmProjectileSkill` makes the record when a use fires more than one, hands the same one to each,
	 * and gives each its own number. A projectile fired alone, by a skill or by anything else, holds no record, and
	 * nothing below does anything for it.
	 *
	 * WHAT "LANDED ON" IS: the blow was sent and was not evaded, the test `LandedContacts` counts by. An enemy that
	 * evaded one projectile of a use may be struck by another of it.
	 *
	 * WHAT A PROJECTILE DOES ABOUT AN ENEMY ANOTHER OF ITS USE LANDED ON: nothing. It does not strike it, does not
	 * stop at it, does not glance from it or toward it, and leaves it out of its blast. `HitAlongStep`,
	 * `GlanceOnwardFrom` and `Finish` each ask `WasLandedOnByAnotherOfItsUse`.
	 *
	 * AN ENEMY THIS PROJECTILE ITSELF LANDED ON is not refused by this. Whether its own return pass or its own later
	 * glance may strike that enemy again is `AlreadyHit`'s rule, which is unchanged.
	 *
	 * @param InLandedOnInItsUse the record the projectiles of the use share
	 * @param InNumberInItsUse   this projectile's own number in the use, different for each
	 */
	void JoinsAUse(const TSharedPtr<TMap<TWeakObjectPtr<AActor>, int32>>& InLandedOnInItsUse,
				   int32 InNumberInItsUse);

	/**
	 * Whether another projectile of the use that fired this one has landed on this enemy. False for one fired alone.
	 *
	 * AND WHETHER ANOTHER CAST OF ITS VOLLEY HAS STRUCK THIS ENEMY, when a gadget's volley fired it (`FCataclysmVolley`,
	 * 2026-12-21): asked of the firer by this projectile's `UseNumber`, so it holds after the gadget and the cast's own
	 * skill have gone. Every place that leaves an enemy to another shot of the use leaves one to another cast as well. NOT
	 * LIFTED BY `bShotguns`, whose rows speak of what one use sends out.
	 */
	bool WasLandedOnByAnotherOfItsUse(AActor* Target) const;

	/** This projectile's number among those its use fired. Nought for one fired alone. Read by tests. */
	int32 NumberInItsUse = 0;

	/** The record `JoinsAUse` describes, or null for a projectile fired alone. */
	TSharedPtr<TMap<TWeakObjectPtr<AActor>, int32>> LandedOnInItsUse;

	/**
	 * MAKE THIS A MACHINE'S BOLT, which lands its machine's own blow and not a skill's hit. Ballista's fan (WAR-SPR-S-1),
	 * 2026-12-10. On contact it calls `ACataclysmMinion::DeliverBlowTo` with the figures the machine fixed when it fired
	 * (`Figures`: its own blow and its critical strike figures) and `DamageFactor`, which prices the rest against the
	 * enemy struck, in place of `UCataclysmSkillEffects::ApplyHit`, which would price a weapon
	 * the machine does not hold. It strikes one enemy and stops, and leaves no blast where it stops.
	 *
	 * THE MAIN BOLT IS GIVEN `AimedAt`: it turns toward that enemy as it flies, so a target that moves is still reached,
	 * and passes through every other enemy (the plan's J1 and J2, accepted 2026-12-10). AN EXTRA BOLT IS GIVEN NONE: it
	 * flies straight and strikes the first enemy it meets (J3).
	 */
	void CarriesAMachinesBlow(class ACataclysmMinion* Machine, AActor* AimedAt,
							  const struct FCataclysmMinionBlowFigures& Figures, float DamageFactor);

	/** Whether this projectile is a machine's bolt (`CarriesAMachinesBlow`). Read by tests. */
	bool IsAMachinesBolt() const { return bIsAMachinesBolt; }

	/** The enemy a machine's main bolt was fired at, or null for an extra bolt and for every other projectile. */
	AActor* MachineBoltAimedAt() const { return MachineAimedAt.Get(); }

	/** What a machine's bolt multiplies its machine's blow by: 1 for the main bolt, less for an extra bolt. */
	float MachineBoltDamageFactor() const { return MachineDamageFactor; }

	/** The enemy a machine's bolt struck, or null while it has struck none. Read by tests. */
	AActor* MachineBoltStruck() const { return MachineStruck.Get(); }

	/**
	 * Whether this projectile may strike an enemy another projectile of its use landed on: its skill holds `can_shotgun`
	 * (`UCataclysmSkillTemplate::CanShotgun`, the shotgun stat ruled 2026-12-05). `WasLandedOnByAnotherOfItsUse` then
	 * answers false, so every projectile of the use strikes, stops at, glances from and blasts every enemy as a
	 * projectile fired alone does. THE RECORD IS STILL KEPT, because it also says which landing is the use's first, the
	 * one that pays mana on hit (#2722): a use that shotguns pays it once, as a use that does not.
	 */
	bool bShotguns = false;

	/**
	 * The record of whom the detonations along this projectile's use have struck (`FCataclysmStruckOnce`), shared by
	 * every projectile of one fanned use or one throw, so an enemy caught in the blasts several of them set off is struck
	 * by the first. `UCataclysmProjectileSkill::FinishOneShot` opens it around its detonation. Null for a projectile
	 * fired alone, whose detonation is a group of its own, and for a skill that can shotgun.
	 */
	TSharedPtr<FCataclysmStruckOnce> DetonationsOfItsUse;

	/**
	 * Whether this projectile has paid its firing slot's mana on hit. Issue #2722: a ranged basic attack's shot pays
	 * the design's "6 mana each time it lands" at the FIRST LANDING OF ITS WHOLE USE, and no other contact pays it: not
	 * a second enemy a pierce or a glance reaches, not a second enemy in its own blast (whose contacts each start from
	 * the same `LandedContacts`), and not another projectile of a use a row of the user's fired several of, which reads
	 * `LandedOnInItsUse` already holding the first landing. Per use, as `HitTargets` pays a swing that strikes five.
	 */
	bool bPaidManaOnHit = false;

	/**
	 * The Fervour, in its firing row's own figures, that the use which fired this has paid for enemies hit: the record
	 * every projectile of the use shares, made fresh by `UCataclysmProjectileSkill` for each use and handed to each shot
	 * it fires, so the row's `HitFervourPerCast` caps the use and not each shot. Issue #2885, the Death draft's N19, slice
	 * DS5: the Spear's Soul Lance, "at most 4 a throw". Null for a shot fired with none, which then counts its own in
	 * `HitFervourStatedByThisShot`. `UCataclysmSkillTemplate::PayHitFervourFor` adds to it.
	 */
	TSharedPtr<float> HitFervourStatedInItsUse;

	/** What this shot alone has paid for enemies hit, for a shot no use handed a record. See `HitFervourStatedInItsUse`. */
	float HitFervourStatedByThisShot = 0.0f;

	/**
	 * Where the use that fired this was cast from, when that was not its firer's own place: read while
	 * `bStrikesFromAPoint` is set. Ruled 2026-10-14, for a gadget's copy of its summoner's skill: the firer is the
	 * summoner and the shot leaves the gadget. So for a use that starts from a minion (Gathering Dark, 2026-12-21). Set by
	 * the skill that fires it, just after `Fire`. Whether a contact is FROM BEHIND and how far off the target is are asked
	 * from there, and a shot that returns comes back there (`WhereItReturnsTo`); everything else is the firer's.
	 */
	bool bStrikesFromAPoint = false;

	/**
	 * THE SINGULARITY'S AREA CHOICES (2026-12-22), as they stood when it was fired: whether its skill strikes an area
	 * (`UCataclysmSkillTemplate::StrikesAnArea`), whether that is half as wide (Black Star), and whether this shot of its use
	 * makes Collapsing Star's one pull. Read by `FCataclysmShotsBurst`.
	 */
	bool bStrikesAnArea = false;
	bool bHalfAsWide = false;
	bool bMakesTheCollapse = false;

	/** The area of the burst now being dealt, round where the shot stopped; unset while it flies. See `HitOne`. */
	TOptional<FCataclysmStruckArea> BurstArea;
	FVector StrikesFromPoint = FVector::ZeroVector;

	/**
	 * The body its use started from (`UCataclysmSkillTemplate::StartsFrom`), which what it sets off on its path leaves
	 * standing. Kept by the shot, because it finishes after its use has ended.
	 */
	TWeakObjectPtr<AActor> StartedFrom;

	/**
	 * The ailment the firing row's `Ailment=` names, copied when it is fired, or empty. Laid on what it lands on beside
	 * the burn above and by the same rule, so a thrown flask poisons as a thrown axe burns. Issue #2580, [N1].
	 */
	FString StatedAilment;

	/**
	 * The firing row's `AilmentChance` and `AilmentMagnitude`, copied with `StatedAilment` when it is fired: 100 and 1,
	 * which every row stated before the War weapon skills, for a shot fired by no skill. Issue #3098, ruled by the
	 * coordinating session 2026-12-05: until then a flown shot laid its stated ailment certainly and at magnitude one,
	 * whatever its row said, while the same skill's blows through `HitTargets` rolled the chance and took the magnitude.
	 */
	float StatedAilmentChancePercent = 100.0f;
	float StatedAilmentMagnitude = 1.0f;

	/**
	 * The share of a target's armour each of its contacts ignores: the firing row's `ArmourIgnored=`, copied when it is
	 * fired, or nought. Carried on each contact's delivery as `NamedArmorPenetrationPercent`. The War Crossbow's Armor
	 * Piercing Bolt (issue #2972, slice WS4a). PUBLIC, as `StatedAilment` beside it is, so a test can read what was copied.
	 */
	float ArmourIgnoredPercent = 0.0f;

	/**
	 * What its contacts pinned, in the order they were pinned. Read by `UCataclysmProjectileSkill::
	 * OnProjectileFinished`, which binds them into one line when the firing row states `OnDeath=Release`, as
	 * `HitTargets` binds a beam's. Issue #2580, ruled 2026-11-17.
	 */
	TArray<TWeakObjectPtr<AActor>> PinnedAlongItsFlight;

	/**
	 * The actor the use that fired this was cast from, when its caller named one: the use's `FreeRepeatCastBy`, set
	 * by `UCataclysmProjectileSkill` just after `Fire`, in `FireOneOfTheUse`. Ruled 2026-10-16 (skill gadgets, stack 2,
	 * item 3). Copied into every contact's delivery as `FCataclysmHitDelivery::CastBy`, so a shot that lands after
	 * its use has ended, the last axes of a rack, is still priced as a skill gadget's. Weak, as `FiringSkill` is.
	 */
	TWeakObjectPtr<AActor> CastBy;

	/** The skill whose order the creature that shot this obeys, or null: Compel's (`ACataclysmCharacterBase::StrikesByOrderOf`). For its look alone. */
	TWeakObjectPtr<const class UCataclysmSkillTemplate> ByOrderOf;

	/**
	 * A stand-in for the flying object, sized to BodyRadiusCm when it is fired.
	 *
	 * WITHOUT THIS EVERY PROJECTILE IN THE GAME IS INVISIBLE, and every one of
	 * them was. This class had exactly one component -- an empty scene component
	 * to root it -- so a thrown rock, a bolt of fire and every other projectile
	 * skill dealt their damage with nothing on screen travelling between the
	 * caster and the target. Reported from a play session on 2026-08-08 as the
	 * Brute's rock throw not throwing a rock; it was never specific to the Brute.
	 *
	 * A SPHERE FROM ENGINE CONTENT, found by path, so this adds no asset to the
	 * project. The player, every enemy and the summoned imp all carry a
	 * placeholder of this kind for the same stated reason: this project's own
	 * Content folder holds no meshes. A failure to find it is not fatal -- the
	 * projectile still flies and still deals damage, it is just invisible again.
	 *
	 * NO COLLISION, like every other placeholder here. A projectile finds what it
	 * passes through by sweeping the world itself, and a colliding mesh would
	 * give it a second, differently sized way to hit things.
	 *
	 * PUBLIC LIKE THE SUMMONED IMP'S, so a test can check that a fired
	 * projectile actually has something to draw.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Projectile")
	TObjectPtr<UStaticMeshComponent> PlaceholderBody;

	/** The use of the skill that fired this (`UseNumber`, below); 0 for a projectile no skill template fired. */
	int32 UseNumberItCarries() const { return UseNumber; }

	/** Whether `Skill` fired this. Asked by a skill that looks for its own shots once their use is over (2026-12-30). */
	bool WasFiredBy(const UGameplayAbility* Skill) const { return Skill && FiringSkill.Get() == Skill; }

	virtual void Tick(float DeltaSeconds) override;

	/** Takes away the circle it holds (`KeepWarningUntilItLands`), so a shot removed before it lands leaves none. */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:
	/**
	 * An empty root so the actor has a position at all.
	 *
	 * NOT DECORATION, and this project has been caught by it twice. An actor
	 * whose components are all non-scene components has no root component, and
	 * an actor with no root component reports its location as the world origin
	 * however it was spawned. It carries no collision, because a projectile
	 * finds what it passes through by overlapping the world rather than by being
	 * overlapped.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Projectile")
	TObjectPtr<USceneComponent> Anchor;

private:
	/** See `IsDrawnFrom`. */
	FVector DrawnBesideAtFirst = FVector::ZeroVector;
	FVector DrawnFromWhere = FVector::ZeroVector;
	float DrawnInWithinCm = 0.0f;
	/** How far each thing that hangs on the shot has been moved for it, as the shot sees it. */
	TMap<TWeakObjectPtr<USceneComponent>, FVector> MovedBeside;
	void DrawBesideItsLine();

	/** `SpinsAsThrown`'s rate, where the body was laid when it was set, and how far it has turned since. */
	float SpinTurnsPerSecond = 0.0f;
	FTransform SpinLaid = FTransform::Identity;
	float SpinTurnedDegrees = 0.0f;
	/** See `RollsOnItsEdge`; and how long it takes to tip over. */
	bool bTurnsOverInTheAir = false;
	bool bBackHandleFirst = false;
	bool bFliesHandleFirst = false;
	float OnItsEdge = 0.0f;
	static constexpr float TipsOverInSeconds = 0.15f;

	/** Turn the body on by this step's share of its spin. */
	void TurnTheSpinningBody(float DeltaSeconds);

	/** See `KeepWarningUntilItLands`. */
	TWeakObjectPtr<class ACataclysmTelegraphMarker> HeldLandingWarning;

	/** Takes the held circle off the floor and forgets it. Safe when there is none. */
	void DismissLandingWarning();

	/**
	 * How far along a step it actually got, stopping at world geometry.
	 *
	 * Sets bBlockedByGeometry when something solid was in the way.
	 */
	FVector TraceStep(const FVector& From, const FVector& To);

	/** Hit everyone in the capsule from Previous to Current, and say whether to stop. */
	bool HitAlongStep(const FVector& Previous, const FVector& Current);

	/** Deal one hit and set the target alight if this projectile does that. */
	void HitOne(AActor* Target);

	/**
	 * Strike `Wearer`, the firer, with this projectile's blast, when its deployable cast the use and it stands inside:
	 * "Your deployables and traps deal full damage to you if you are within their blast radius", ruled 2026-10-19 (B2,
	 * B3). THE DELIVERY `HitOne` BUILDS FOR AN ENEMY, FIELD FOR FIELD AND IN ITS ORDER, and its later-hit share at
	 * `ContactsBefore`, the count the blast arrived with, as every enemy of the blast is priced; nothing `HitOne` does
	 * after the blow (a burn, Fervour, the running buffs, Chorus) is done. See `UCataclysmDeployableSelfBlast`.
	 */
	void StrikeTheWearerInItsBlast(AActor* Wearer, int32 ContactsBefore);

	/** Stop flying, detonate if it does not pierce, and tell whoever is listening. */
	void Finish();

	/** Start to hang where it is, for a shot told to (`HangsForSeconds`). True when it does, once in its life. */
	bool BeginsToHang();

	/** What is left of its hang, in seconds. */
	float HangSecondsLeft = 0.0f;

	/**
	 * Turn round and fly back to the hand that threw it (`WhereItReturnsTo`), striking every enemy it touches on the
	 * way, and go off nowhere when it gets there. Until 2026-12-12 it flew back along its last heading to where it
	 * started; see the definition.
	 */
	void BeginReturn();

	/**
	 * Turn toward the nearest enemy it has not hit, and say whether it found one.
	 *
	 * THE SHAPE `BeginReturn` ALREADY HAD, which is why turning a projectile
	 * mid-flight needed no new machinery: set a direction, set how far is left
	 * to travel, face that way. The difference is that a return aims at a known
	 * point and this has to look for one.
	 *
	 * NOT BACK ONTO ANYTHING IT HAS ALREADY HIT, so an axe cannot glance between
	 * two enemies for ever.
	 */
	bool GlanceOnwardFrom(const FVector& At);

	/** How far a glance looks for its next target, in centimetres. */
	float BounceReachCm = 0.0f;

	/** Percentage points each enemy after the first adds to what it deals. */
	float BounceDamagePercentPer = 0.0f;

	/** Unit vector along the direction of travel, on the ground plane. */
	FVector Direction = FVector::ForwardVector;

	/** Record that a step went from `From` to `To`: a corner where it turned, and how far out or back it now is. */
	void NoteStep(const FVector& From, const FVector& To);

	/**
	 * Where it stood at each step that went another way than the step before, going out and coming back, and where its way
	 * back began. `PathFlown`.
	 */
	TArray<FVector> CornersOut;
	TArray<FVector> CornersBack;

	/** Where its last step on the way back took it. Read only once it is returning. */
	FVector ReachedComingBack = FVector::ZeroVector;

	/** The way its last step went, on the ground plane, or nought before the first. */
	FVector LastStepsWay = FVector::ZeroVector;

	/**
	 * The whole horizontal distance from launch to landing, in centimetres.
	 *
	 * Kept because `RemainingRangeCm` counts down and an arc needs to know how
	 * far ALONG the flight it is, which is the one minus the other.
	 */
	float TotalRangeCm = 0.0f;

	/** The height it was launched from and the height it lands at, in that order. */
	float LaunchZ = 0.0f;
	float LandingZ = 0.0f;

	/**
	 * Where a lobbed projectile should be, given how far it has travelled
	 * horizontally.
	 *
	 * Returns the height only, and taking horizontal distance rather than
	 * elapsed time is not a shortcut: the two are interchangeable here because
	 * a lob's horizontal speed is constant, so the fraction of the ground it
	 * has covered IS the fraction of the flight that has passed. Working from
	 * distance keeps the landing point exact rather than the accumulation of
	 * however many steps the frame rate happened to produce.
	 */
	float ArcHeightAfter(float HorizontalTravelledCm) const;

	/** Whether it turns round at the far end. */
	bool bWillReturn = false;

	/** The firer `CarryItsFirer` carries, and where the carry began. */
	TWeakObjectPtr<AActor> Carried;
	FVector CarriedFrom = FVector::ZeroVector;

	/** Move the carried firer by `Delta` along the ground, on the shot's way out. */
	void CarryBy(const FVector& Delta);

	/** End the carry: bodies solid again, and the firer stepped out of any it stands inside. */
	void SetDownWhatItCarries();

	/** What one hit deals, as a percent of the caster's weapon damage. */
	float DamagePercent = 0.0f;

	/** The firing skill's tags, which decide which of the caster's modifiers apply. */
	FGameplayTagContainer SkillTags;

	/**
	 * The firing skill's own base critical strike chance, or -1 for none stated.
	 *
	 * CARRIED RATHER THAN READ WHEN IT LANDS, for the same reason the tags above
	 * are: a projectile arrives after the skill that fired it has finished, so
	 * the character may be holding a different skill by then. Issue #657.
	 */
	float CritChancePercent = -1.0f;

	/**
	 * What the firing skill cost, as a share of the firer's maximum health,
	 * or -1 for a projectile with no skill cost behind it.
	 *
	 * CARRIED RATHER THAN READ WHEN IT LANDS, for the same reason the critical
	 * strike chance above is: a projectile arrives after the skill that fired
	 * it has finished, and the character may have used something else by then.
	 * Reading the skill's cost at impact would credit the blow with whatever
	 * the character last paid rather than with what this shot cost.
	 * Issue #983.
	 *
	 * THREADED ON PURPOSE, AND NOT THE SAME VALUE AS THE BLOW CONTEXT'S. Issue
	 * #1602, ruled 2026-09-14. The cost is passed from the caller that knows it
	 * down to the lookup that needs it, through eight signatures and two stored
	 * members, because it exists BEFORE any blow does: a projectile carries it
	 * from firing to landing, and the structure describing a blow is built only
	 * when one lands. There is no second copy that can disagree, so this is not
	 * the duplication issue #1581 was about. Do not merge it onto the blow
	 * context; the same note sits at each of the three declarations.
	 */
	float SkillHealthCostPercent = -1.0f;

	/**
	 * The skill that fired it, carried for the reason the two figures above
	 * are: it lands after that skill has finished. Given to every blow it
	 * deals and every burn it leaves, so the hit and death notices can name
	 * the skill. Issue #41, slice 4.
	 */
	TWeakObjectPtr<const UGameplayAbility> FiringSkill;

	/**
	 * The use of `FiringSkill` that fired this, copied when it is fired because the next use renumbers the skill before
	 * this lands. 0 for a projectile no skill template fired. Every blow it deals carries it
	 * (`FCataclysmHitDelivery::UseNumber`): "Each of your skills hits at most one enemy per use" (D1-1, the new-code
	 * drawbacks' slice 1, 2026-12-18). A chain, a fork or a return is this same projectile, so it keeps the number.
	 */
	int32 UseNumber = 0;

	/**
	 * The row of the skill that fired it, captured when it was fired, or None. Issue #2764, slice 2a. Its blows carry it
	 * (`FCataclysmHitDelivery::SkillRowWithNoSkill`) and so do its burn and its stated ailment, so a shot that lands after
	 * its firing skill's one-use grant was removed -- a trap's rack axe, a gadget's last bolt -- still scales by that
	 * skill's level and credits it, as the shot did while the grant lived (F3). None for a shot no levelling skill fired.
	 */
	FName FiringSkillRow;

	/** Whether it sets what it hits alight. */
	bool bBurns = false;

	/**
	 * Whether Finish has already run.
	 *
	 * SEPARATE FROM bFinished because they mean different things. bFinished is
	 * set the moment the flight is over, including from inside HitAlongStep when
	 * the pierce budget runs out mid-step, and Step reads it to know to stop.
	 * This one guards the detonation and the broadcast, which must happen once.
	 */
	bool bFinishedAndSettled = false;

	/** See `WhyItStopped`. Set at each place that ends the flight, just before it calls `Finish`. */
	const TCHAR* StopReason = TEXT("it reached the end of its range");

	/** See `WhatBlockedIt`. */
	TWeakObjectPtr<AActor> BlockedBy;

	/** See `SkillRangeWhenFiredCm`. */
	float ScaledRangeAtFireCm = -1.0f;

	/**
	 * True once a glancing throw has struck the last enemy it will touch, which sets its range to nothing so a throw
	 * that returns still comes back. `Step` then reads the end of its range, and this keeps the reason the glance gave.
	 */
	bool bEndedByItsLastGlance = false;

	/**
	 * Who it has already hit on this leg.
	 *
	 * PER LEG, NOT PER FLIGHT. Emberhurl "hits once going out and once returning
	 * to your hand", so this is cleared when it turns round. Within one leg it
	 * stops the same enemy being hit on every step while the projectile is
	 * still inside them.
	 */
	TSet<TWeakObjectPtr<AActor>> AlreadyHit;

	/**
	 * Who a shot that keeps its blast has struck by glancing from them. Its blast leaves these out, so no enemy
	 * takes the contact and the blast both. Empty for every other projectile.
	 */
	TSet<TWeakObjectPtr<AActor>> StruckOnAGlance;

	/** What `LastEnemyTouched` answers. */
	TWeakObjectPtr<AActor> LastTouchedEnemy;

	/** See `IsASplitSword`. */
	bool bIsASplitSword = false;

	/** See `SplitWhereItStopped`: set where it stops on an enemy while `SplitsInto` is above nought. */
	bool bSplitsWhereItStops = false;

	/** See `SplinteredWhereItEnded`: set as it finishes while `SplintersAtEndInto` is above nought. */
	bool bSplintersWhereItEnds = false;

	/** See `BouncesOnWhereItBroke`: set as it finishes while `BreakBounces` is above nought and an enemy is in reach. */
	bool bBouncesOnWhereItBroke = false;
	FVector BounceTo = FVector::ZeroVector;

	/** Whom `Finish`'s blast or end burst struck, for `EnemiesItSplitFrom`. Kept for every shot; read only by a split. */
	TSet<TWeakObjectPtr<AActor>> StruckWhereItStopped;

	/** What a projectile fired because `Parent` stopped takes from it: the figures `Parent` was fired with, and its use. */
	void CarriesWhatWasFiredWith(const ACataclysmProjectile& Parent);

	/** Whom this projectile never strikes: the enemies the projectile it was split from struck. Empty for every other. */
	TSet<TWeakObjectPtr<AActor>> NeverStrikes;

	/** The first two enemies a shot with `bGlancesBetweenFirstTwo` struck, in the order it struck them. */
	TArray<TWeakObjectPtr<AActor>, TInlineAllocator<2>> GlancePair;

	/** For a shot with `bGlancesBetweenFirstTwo` whose two are struck: turn toward the other of the two from `At`.
	 *  @return whether it turned; false ends the glances */
	bool GlanceToTheOtherOfTheTwo(const FVector& At);

	/** See `StrikeOnly`. */
	bool bStrikesOnlyOne = false;
	TWeakObjectPtr<AActor> OnlyEnemy;

	/** See `SkipsAlongTheGround`. */
	int32 SkipLandingsLeft = 0;
	float SkipEveryCm = 0.0f;
	float SkipStrikeRadiusCm = 0.0f;
	float SkipHopSeconds = 0.0f;
	TArray<FVector> SkipLandingPoints;

	/**
	 * At the end of one hop of a skipping shot: strike round where it came down, and lob it on again if landings are left
	 * and no wall stands in the way. Returns whether it is flying again.
	 */
	bool LandAndSkipOn();

	/** See `CirclesItsThrower`. */
	bool bCircles = false;
	float CircleRadiusCm = 0.0f;
	float CircleSecondsLeft = 0.0f;
	float CircleSecondsPerTurn = 0.0f;
	/** Where on the circle it is now, as a yaw from the world's X axis. */
	float CircleYawDegrees = 0.0f;
	/** How far into its present turn it has come, in degrees: a whole turn empties `AlreadyHit`. */
	float CircleTurnedDegrees = 0.0f;
	int32 CircleTurnsMade = 0;
	/** Its height above the thrower's middle when it was fired, kept as the circle follows the thrower. */
	float CircleHeightAboveThrowerCm = 0.0f;

	/**
	 * `Step` for a shot that circles: moves it round where its thrower stands now, strikes along each piece of the
	 * circle, and ends it when its seconds are spent. Returns whether it is still flying.
	 */
	bool StepRoundItsThrower(float DeltaSeconds);

	/** Whether this shot passes through `Target` as if it were not there: one in `NeverStrikes`, or any but the one
	 *  enemy `StrikeOnly` gave it. */
	bool PassesOver(const AActor* Target) const;

	/** A shot given one enemy by `StrikeOnly` turns its whole heading toward it, each sub-step, while it lives. */
	void TurnTowardTheOnlyEnemy(const FVector& At);

	/** See `CarriesAMachinesBlow`. */
	bool bIsAMachinesBolt = false;
	TWeakObjectPtr<class ACataclysmMinion> MachineThatFired;
	TWeakObjectPtr<AActor> MachineAimedAt;
	bool bMachineBoltHasATarget = false;
	TWeakObjectPtr<AActor> MachineStruck;
	float MachineOwnBlow = 0.0f;
	float MachineCritChancePercent = 0.0f;
	float MachineCritMultiplierPercent = 0.0f;
	float MachineDamageFactor = 1.0f;

	/** A machine's main bolt turns its whole heading toward the enemy it was fired at, each sub-step, while that lives. */
	void TurnTowardItsMachinesTarget(const FVector& At);

	/**
	 * Where a shot on its way back is going: the thrower's place now, or where it was thrown from for a use cast from
	 * another place (`bStrikesFromAPoint`) or a thrower that is gone. Ruled 2026-12-12; see `BeginReturn`.
	 */
	FVector WhereItReturnsTo() const;

	/**
	 * A shot on its way back turns its whole heading toward `WhereItReturnsTo`, each sub-step, and its range left becomes
	 * the distance there across the ground. Nothing for a shot going out. Ruled 2026-12-12 for Thrown Axe's skill
	 * enchantment (WAR-AXE-S-1) and Carom's "then returns to your hand".
	 */
	void TurnTowardWhereItReturns(const FVector& At);

	/** A machine's bolt lands its machine's blow on `Target` and stops. See `CarriesAMachinesBlow`. */
	void StrikeAsAMachinesBolt(AActor* Target);

	/** See `SoughtEnemy`. */
	TWeakObjectPtr<AActor> Sought;

	/** Seconds since it last looked for an enemy to seek. A whole interval to begin with, so its first sub-step looks. */
	float SecondsSinceSeekSearch = SeekSearchEverySeconds;

	/** Whether `Enemy` is one `TurnTowardWhatItSeeks` could turn toward from `At`, no further than `ReachCm`, cursed or not. */
	bool IsAheadAndStrikeable(AActor* Enemy, const FVector& At, float ReachCm) const;

	/** The enemy it would turn toward from `At`: the nearest cursed one, or the one Lens names. Null with neither. */
	AActor* LookForOneToSeek(const FVector& At) const;

	/** Whether `Enemy` carries no Void Splinter, for `bSeeksUnsplintered`. */
	static bool IsUnsplintered(const AActor* Enemy);

	/** The nearest enemy ahead of `At`, within the range left, that carries no Void Splinter. Null with none. */
	AActor* NearestUnsplinteredAhead(const FVector& At) const;

	/** When its blow killed `Target`, turn it to the nearest enemy within `FliesOnAfterAKillCm` of there, and say whether it
	 *  turned. False for a shot with no such row, for one on its way back, and with nobody in reach. */
	bool FliesOnFromOneItKilled(const AActor* Target);

	/** Whether the enemy it is turning toward now is still one it would turn toward. */
	bool StillWorthSeeking(AActor* Enemy, const FVector& At) const;
};
