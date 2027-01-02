// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "CataclysmSkillTemplates.generated.h"

class ACataclysmMinion;
class ACataclysmPlantedWeapon;
class ACataclysmProjectile;
class ACataclysmTelegraphMarker;
class UCataclysmProjectileSkill;
class UAbilitySystemComponent;
// The pool's change a self buff scaling by `Fervour` follows. Issue #2885, N7.
struct FOnAttributeChangeData;

/**
 * The seven shared skill templates.
 *
 * ONE CLASS PER SHAPE. Between them they implement all sixteen of the designed
 * Demonic skills, and adding a seventeenth of an existing shape is a row in
 * docs/All_Things_Cataclysm.xlsx and no C++ at all.
 *
 * | Template   | The designed skills it runs                                |
 * |------------|------------------------------------------------------------|
 * | Strike     | Molten Cleave, Searing Hook, Pyroclasm                      |
 * | Projectile | Emberhurl, Blood Pyre, Infernal Lance                       |
 * | SelfBuff   | Burning Wrath, Martyr's Ember                               |
 * | Movement   | Infernal Plunge, Cinder Rush, Emberstep                     |
 * | Summon     | Summon Imp, Open the Rift                                   |
 * | Aura       | Conflagration, Living Pyre                                  |
 * | Debuff     | Subjugate                                                   |
 */

/**
 * Hits everything in a cone or a ring around the caster.
 *
 * An angle of 360 is a ring, which is what Pyroclasm's spin is. With a Duration
 * and an Interval it repeats for that long, and FinalHitPercent lands once at
 * the end -- Pyroclasm's "final hit at the end of the spin deals 300% weapon
 * damage". With neither it is a single swing.
 *
 * AND TWO ROWS DO NOT SWING WHEN THE KEY GOES DOWN. A `ChargeTime` draws the
 * swing back and holds it: the Greatsword's Backswing, "draw the greatsword back
 * and hold, release at any time", and its The Whole Weight, "raise the
 * greatsword and hold it for 3 seconds". They are Strikes because what they
 * eventually do is hit everything in a cone, but when that happens is the
 * player's decision rather than the animation's. `BeginTheHold`,
 * `ReleaseTheSwing` and `BreakTheHold` are the whole of it. Issue #1141.
 *
 * AND ONE ROW DOES NOT SWING AT ALL. The Greatsword's Buried Fire states
 * `DisarmsUntilRecalled=1`: "drive the greatsword into the ground and leave it
 * there ... pull it free within 10 seconds to erupt". It is a Strike because
 * what it eventually does is hit everything in a ring, but the ring goes off
 * where the sword is standing and at a moment the player chooses, so the whole
 * of its behaviour is `PlantTheWeapon` and `PullTheWeaponFree` below rather than
 * `SwingOnce`.
 */
UCLASS()
class CATACLYSM_API UCataclysmStrikeSkill : public UCataclysmSkillTemplate
{
	GENERATED_BODY()

public:
	virtual void TellWhatRuns(FCataclysmWhatRuns& Runs) const override;

	virtual ECataclysmSkillShape Shape() const override { return ECataclysmSkillShape::Strike; }

	/** Once round for one that an enchantment or a node lets strike on every side, a level sweep for half a circle. */
	virtual ECataclysmMovementPart BeginsWithMovement() const override;
	virtual ECataclysmMovementPart EndsWithMovement() const override;

	/** How wide this use strikes, in degrees, when that is a half or a whole circle and wider than its row says, else nought. */
	float WidenedToDegrees(float SweptDegrees) const;
	/** The movement this strike is widened to, or `Otherwise` when it is not, or when there is none for that. */
	ECataclysmMovementPart WidenedMovementOr(ECataclysmMovementPart Otherwise) const;

	/** A strike is aimed when it lands at the point or on the enemy aimed at, and not round its user or where that stood. */
	virtual bool AimsItsArea() const override
	{
		return (bStrikesAtAFixedPoint && !bLeftAsAStormThisUse) || bCentredOnAnEnemy;
	}

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
								 const FGameplayAbilityActorInfo* ActorInfo,
								 const FGameplayAbilityActivationInfo ActivationInfo,
								 const FGameplayEventData* TriggerEventData) override;

	/**
	 * The key was pressed again while the sword is still in the ground. Pull it
	 * free.
	 *
	 * THE SECOND PRESS ARRIVES HERE AND NOT AS A FRESH ACTIVATION, AND THAT IS
	 * WHAT MAKES THE ROW'S TEN SECONDS TEN SECONDS. The Special slot waits five
	 * seconds between uses, so a second press routed through
	 * `TryActivateAbility` would be refused by the engine's own cooldown check
	 * for the first half of the window -- "pull it free within 10 seconds" would
	 * mean "between 5 and 10". `UCataclysmAbilitySystemComponent::
	 * ProcessAbilityInput` already tells the two cases apart: a press on an
	 * ability that is not running activates it, and a press on one that IS
	 * running comes here. So the skill stays active for as long as the sword
	 * stands.
	 *
	 * THE DAGGER'S ECHO SOLVES THE SAME PROBLEM THE OTHER WAY ROUND AND COULD
	 * NOT HERE. `Mode=Recall` leaves its mark before `CommitAndBegin`, so the
	 * first press is free and the second one pays. That works because leaving a
	 * mark moves nobody and burns nothing. Planting a sword sets ten seconds of
	 * ground alight, so a free first press would be ten seconds of area denial
	 * for nothing, repeatable as fast as the key can be pressed.
	 *
	 * AND IT NEEDS A RELEASE FIRST, WHICH IS THE WHOLE OF ISSUE #1114 AGAIN.
	 * `ACataclysmPlayerController::Input_AbilitySlotPressed` is bound to
	 * `ETriggerEvent::Triggered`, which fires every frame the key is held.
	 * Without waiting for a release, holding the Special key would plant the
	 * sword on one frame and pull it straight back out on the next.
	 *
	 * A HELD SWING IGNORES THIS ENTIRELY, and that is the same fact read the
	 * other way round. Every frame the key stays down arrives here, so a hold
	 * that acted on a press would release on the frame after it began.
	 */
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle,
							  const FGameplayAbilityActorInfo* ActorInfo,
							  const FGameplayAbilityActivationInfo ActivationInfo) override;

	/**
	 * The key came up.
	 *
	 * FOR A PLANTED SWORD, nothing happens except arming the second press above.
	 *
	 * FOR A HELD SWING, this is what lets it go -- but only for a row that
	 * states a `MinDamagePercent`, because that floor is what an early release
	 * lands for and a row without one has no answer for being let go early. See
	 * `ChargedDamagePercent`.
	 */
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle,
							   const FGameplayAbilityActorInfo* ActorInfo,
							   const FGameplayAbilityActivationInfo ActivationInfo) override;

	/**
	 * Whatever ends this skill takes the sword out of the ground with it.
	 *
	 * THE ONE PLACE THE SWORD IS DESTROYED, so a character cannot be left
	 * fighting unarmed by a skill that ended for a reason nobody thought of --
	 * dying during the ten seconds, a cancel, or the window running out. Dying
	 * reaches here through `ReturnTheWeapon`, which
	 * `UCataclysmSkillEffects::MarkDead` calls; the burning ground the sword
	 * stood in is not touched. The eruption happens before this and separately;
	 * reaching here with a sword still standing means it was never pulled free,
	 * and the row's own answer to that is below.
	 */
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
							const FGameplayAbilityActorInfo* ActorInfo,
							const FGameplayAbilityActivationInfo ActivationInfo,
							bool bReplicateEndAbility, bool bWasCancelled) override;

	/**
	 * A strike is cut short by a hit like any skill, EXCEPT WHILE ITS WEAPON
	 * STANDS IN THE GROUND. Ruled 2026-10-08.
	 *
	 * Buried Fire stays active for as long as its sword stands, and by then it
	 * has done what a hit could stop: the sword is planted and the ground burns.
	 * Ending it there would hand the sword back, which no sentence asks for.
	 * BEFORE THE SWORD IS IN THE GROUND it is a swing waiting to connect like
	 * any other, and a hit loses it; nothing is planted.
	 *
	 * AND NOT WHILE A RING A ROW ROLLS OUT IS TRAVELLING (`StrikeRollsOutAsARingStat`, 2026-12-14): the swing has been
	 * made and the ring is already out.
	 */
	virtual bool CanBeInterruptedByAHit() const override;

	/** One swing. Public so a test can drive it without a timer. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	int32 SwingOnce(float DamagePercent = -1.0f);

	/**
	 * For a row stating `StrikesAgainAfter` (the Void Warhammer's Fault, 2026-12-21), called once the use's blow has
	 * landed: the same blow lands once more, that many seconds later, where the first was centred, whether or not the user
	 * has walked away, but for a worn row (`LaterBlowWhereYouStandStat`). Does nothing for every other row.
	 *
	 * BY A FREE START OF THE SAME ROW (`UCataclysmTriggeredSkill::Trigger`) FROM THAT PLACE, given this use's figures
	 * (`FCataclysmUseFigures`), so the two blows are priced, reach and are limited alike, and the user is free to swing,
	 * move and press the key again meanwhile: this use ends with its swing as every strike's does. It pays nothing, is
	 * no second skill use, plays no clip and draws the swing's own effect where it lands.
	 *
	 * THE SECONDS ARE THE ROW'S AND DO NOT SHORTEN WITH ATTACK SPEED, a judgement: they are how long the ground takes, as
	 * a cast delay is. A user who died in between lands nothing. A stun, a lock or a hit taken in between stops nothing.
	 */
	void StrikeAgainLater();

	/**
	 * `later_blow_where_you_stand`: "Fault's second blow lands where you stand by then, not where the first one landed"
	 * (VOI-HAM-H-1, approved by the owner 2026-12-23). From a trap or a gadget, where that stands by then. No gameplay attribute.
	 */
	static const TCHAR* LaterBlowWhereYouStandStat;

	/**
	 * `later_blow_drags_within_metres` and `later_blow_drags_metres`: "Just before Fault's second blow, every enemy within 6
	 * meters of its place is dragged 3 meters toward it" (VOI-HAM-H-2, approved by the owner 2026-12-23). An ordinary pull, as
	 * Crush's first drag is; the 6 meters grow with area of effect. No gameplay attribute.
	 */
	static const TCHAR* LaterBlowDragsWithinMetresStat;
	static const TCHAR* LaterBlowDragsMetresStat;

	/**
	 * And the second blow of a use made twice (`MadeTwiceShare`): the last swing once more, where it was centred, at
	 * `BlowPercent` in place of the row's figure and with nothing held, spun or left on the ground again. Does nothing for
	 * every other use.
	 */
	void StrikeASecondTime(float BlowPercent);

	/** Where the last swing was centred: the place `StrikeAgainLater` strikes again. Written by `SwingOnce`. */
	FVector LastSwingApex = FVector::ZeroVector;

	/** Whether the last swing reached to an enemy's near edge rather than its centre. Written by `SwingOnce`. */
	bool bLastSwingReachedTheBodyEdge = false;

	/**
	 * The stat that turns every melee arc into a full circle. Issue #1515's
	 * deferred clause: `Ravager_keystone_spine_002` Every Swing Lands, "and your
	 * melee arc is a full circle rather than a cone." A flag: the node's row sets
	 * it to one.
	 */
	static const TCHAR* MeleeArcFullCircleStat;

	/**
	 * The width, in degrees, this swing picks its targets across: the row's
	 * `Angle`, or 360 for a melee skill whose caster holds
	 * `MeleeArcFullCircleStat`. Ruled 2026-09-30 under the owner's delegation:
	 * every melee swing, the basic attack included, with its target limit
	 * unchanged and no damage taken off; a spell's cone is never widened.
	 *
	 * AND NEVER NARROWER THAN `ArcAtLeastDegrees`, for a strike of any kind.
	 */
	float ArcDegrees() const;

	/**
	 * `strike_arc_at_least_degrees`: "Your heavy attack hits all enemies in a 180 degree arc in front of you". Ruled
	 * 2026-10-07. The least width, in degrees, a strike with these tags picks its targets across; nought for no
	 * such row. Flat. No gameplay attribute: asked with the skill's tags, so its row requires `Slot.Heavy`.
	 *
	 * A STRIKE IT REACHES ALSO HAS NO TARGET LIMIT, because "all enemies" is in the sentence. `SwingOnce` reads it
	 * for that.
	 */
	static const TCHAR* StrikeArcAtLeastDegreesStat;

	/** What `StrikeArcAtLeastDegreesStat` comes to for this skill, between nought and 360. */
	float ArcAtLeastDegrees() const;

	/**
	 * A FULL CIRCLE a row makes of this strike, which strikes everyone in it, is an area. A swing a row only makes wider is
	 * the weapon's reach, as every swing without the area tag is: attack range lengthens it and area of effect does not. See
	 * the base.
	 */
	virtual bool RadiusIsAnAreaWithoutItsTag() const override;

	/**
	 * Whether the rows of `Holder` make a strike with these tags, which takes at most `MaxTargets` enemies (nought for no
	 * limit), a full circle that strikes everyone in it: `StrikeArcAtLeastDegreesStat` at 360, or `MeleeArcFullCircleStat`
	 * for a melee strike with no limit.
	 */
	static bool RowsMakeItAFullCircle(const UCataclysmAbilitySystemComponent* Holder, const FGameplayTagContainer& Tags,
									  int32 MaxTargets);

	/**
	 * `strike_thrown_metres`: "Your Shield Bash throws your shield up to 8 meters: it stuns its target, then
	 * ricochets to 2-3 more enemies within 8 meters, stunning each for 1.5 seconds as the bash does" (WAR-SHD-H-1). Flat, in metres,
	 * asked with the skill's tags, so its row's `RequiredTags` name the one skill. Above nought, every swing of this
	 * strike is THROWN instead: it flies along the aim up to that many metres and strikes the first enemy it touches,
	 * and a ricochet looks that far for its next enemy. The ricochets are `projectile_bounces` asked with the same
	 * tags. No gameplay attribute.
	 */
	static const TCHAR* StrikeThrownMetresStat;

	/** What `StrikeThrownMetresStat` comes to for this skill, in centimetres; nought for a strike that is swung. */
	float ThrownReachCm() const;

	/**
	 * `strike_cast_on_aimed_enemy_metres`: "Reaping Hour can be cast on the enemy you aim at within 20 meters: the
	 * shadows strike 8 meters around it instead of around you" (DTH-DAG-U-1, accepted by the coordinating session
	 * 2026-12-13). Flat, in metres, asked with the skill's tags. Above nought, each swing is centred on the enemy
	 * nearest the aimed point within that many metres of the player (ruled Q6), and on the player when there is none
	 * (ruled Q5). No gameplay attribute.
	 */
	static const TCHAR* StrikeCastOnAimedEnemyMetresStat;

	/** What `StrikeCastOnAimedEnemyMetresStat` comes to for this skill, in centimetres; nought for every other strike. */
	float CastOnAimedEnemyCm() const;

	/**
	 * `strike_cast_at_aim_metres`: "Your Warlord's Decree is driven into the ground at a point up to 10 meters away, and
	 * its 8 meter strike goes off around that point when the 1 second wind-up ends" (WAR-GS-U-3, approved by the
	 * coordinating session 2026-12-14). Flat, in metres, asked with the skill's tags. Above nought, the use's swing is
	 * centred on the aimed point within that many metres, taken at the press and fixed there (ruled). Nothing is drawn
	 * there (the owner, 2026-12-14: player abilities need no ground marker). No gameplay attribute.
	 */
	static const TCHAR* StrikeCastAtAimMetresStat;

	/** What `StrikeCastAtAimMetresStat` comes to for this skill, in centimetres; nought for every other strike. */
	float CastAtAimCm() const;

	/** The point this use's swing is centred on, when `StrikeCastAtAimMetresStat` fixed one at the press. */
	bool bStrikesAtAFixedPoint = false;
	FVector FixedStrikePoint = FVector::ZeroVector;

	/**
	 * Where this swing is centred: `CastOrigin`, unless `CastOnAimedEnemyCm` is above nought and an enemy stands within
	 * it, when it is that enemy's place. A free start given its own origin (a gadget's copy) keeps that origin. Sets
	 * `bCentredOnAnEnemy` and `LastEnemyCastOn`.
	 */
	FVector SwingApex();

	/** Shows where the blow of a swing that begins now will fall (`ECataclysmVisualMoment::Cast`), until it falls. */
	void ShowTheStrikeToCome();

	/** What shows the place a strike is made from that a row has fixed, until the use ends (`ECataclysmVisualMoment::HoldsAPlace`). */
	TArray<TWeakObjectPtr<UObject>> PointItStrikesFrom;
	virtual float HowMuchTheArmourTakes() const override;

	/** Whether the last swing was centred on an enemy rather than on where it was cast from. Read by tests. */
	bool bCentredOnAnEnemy = false;

	/** The enemy the last swing was centred on, when it was. Read by tests. */
	TWeakObjectPtr<AActor> LastEnemyCastOn;

	/**
	 * `strike_thrown_lodges_seconds`: "Gravepoint can be thrown at an enemy up to 10 meters away, still dealing 40% more
	 * if it faces away; the dagger stays in the wound and Gravepoint cannot be used again until it returns 4 seconds
	 * later" (DTH-DAG-H-6, ruled by the coordinating session 2026-12-12, option (b)). Flat, in seconds, asked with the
	 * skill's tags, so its row's `RequiredTags` name the one skill. Above nought, each throw of this strike made by the
	 * player's own use (not a free repeat) leaves the weapon drawn in the enemy it struck last
	 * (`UCataclysmLodgedWeapon`), and THIS SKILL ALONE is refused for that many seconds from the throw: no cooldown
	 * reduction shortens it and no cooldown reset ends it, because the weapon is not back. A throw that strikes nothing
	 * still waits. The skill bar shows the wait. No gameplay attribute.
	 */
	static const TCHAR* StrikeThrownLodgesSecondsStat;

	/** What `StrikeThrownLodgesSecondsStat` comes to for this skill, never below nought. */
	float ThrownLodgesSeconds() const;

	/** Seconds until this skill's lodged weapon is back and it can be used, or nought when nothing is lodged. */
	float LodgedSecondsLeft() const;

	/**
	 * `strike_thrown_drops_the_weapon`: "Your Cleaving Blow is thrown: the axe flies up to 8 metres, chops the first
	 * enemy with the same armour reduction and bleed chance, and drops beside it; until you walk over it you fight
	 * unarmed" (WAR-AXE-H-7, accepted by the coordinating session 2026-12-13). Flat, asked with the skill's tags, so its
	 * row's `RequiredTags` name the one skill. Above nought, each throw of this strike made by the player's own use (not
	 * a free repeat) leaves the weapon lying on the floor where the throw finished: beside the last enemy it struck, on
	 * the thrower's side, or where it stopped when it struck nobody. Until the player walks within
	 * `ACataclysmPlantedWeapon::FetchReachCm` of it they fight unarmed, and every skill but the basic attack is refused
	 * (`UCataclysmSkillTemplate::CanActivateAbility`, the movement skill included, ruled 2026-12-13). It comes back on a
	 * death and when the floor is cleared as well. No gameplay attribute.
	 */
	static const TCHAR* StrikeThrownDropsTheWeaponStat;

	/** Whether `StrikeThrownDropsTheWeaponStat` is above nought for this skill. */
	bool ThrownDropsTheWeapon() const;

	/**
	 * How far beyond the struck enemy's body, toward the thrower, a dropped weapon lies, in centimetres. Half a metre:
	 * clear of the body, and within `ACataclysmPlantedWeapon::FetchReachCm` of a player who has walked up to the enemy.
	 * A judgement of the building session.
	 */
	static constexpr float DroppedBesideCm = 50.0f;

	/** How long the last lodging lasts in all, for the skill bar's sweep. Nought before the first. */
	float LodgedForSeconds = 0.0f;

	/**
	 * `strike_line_metres`: "Your Rending Strike is a 6 meter thrust through every enemy in its line" (WAR-SW-H-1,
	 * accepted by the coordinating session 2026-12-11). Flat, in metres, asked with the skill's tags, so its row's
	 * `RequiredTags` name the one skill. Rows from several items ADD, by the owner's rule of 2026-12-05. Above nought,
	 * each swing of this strike also strikes every enemy in a line that many metres long along the aim, `LineWidthCm`
	 * wide, with no target limit; each enemy is struck once by the swing. No gameplay attribute.
	 */
	static const TCHAR* StrikeLineMetresStat;

	/** What `StrikeLineMetresStat` comes to for this skill, in centimetres; nought for a strike with no line. */
	float LineReachCm() const;

	/**
	 * `ground_forward_line_metres`: "Molten Cleave throws its slag forward as an 8 meter line of burning ground in the
	 * direction you swing" (DEM-GAX-H-1, approved by the coordinating session 2026-12-18). Flat, in metres, asked with the
	 * skill's tags, so its row names Molten Cleave alone; rows from several items ADD, by the owner's rule of 2026-12-05.
	 * Above nought, the burning ground a strike leaves is laid INSTEAD as one line that many metres long from end to end,
	 * its near end at the caster's feet and running the way the swing faces, the skill's `GroundRadius` either side, in
	 * place of the patch or the line across the arc. No gameplay attribute.
	 */
	static const TCHAR* GroundForwardLineMetresStat;

	/** What `GroundForwardLineMetresStat` comes to for this skill, in centimetres; nought for no forward line. */
	float GroundForwardLineCm() const;

	/** Where a strike's burning ground goes: a patch at `Feet`, a line across its arc, or a row's forward line. */
	ACataclysmGroundZone* LeaveStrikeGround(const FVector& Feet, const FVector& Ahead);

	/**
	 * `terrain_thicket_line_metres`: "Thicket rises as a 30 meter long, 4 meter wide wall of spears in the direction you
	 * face" (DEM-SPR-U-5, approved by the coordinating session 2026-12-18). Flat, in metres, asked with the skill's tags,
	 * so its row names Thicket alone; rows from several items ADD, by the owner's rule of 2026-12-05. Above nought, the
	 * round terrain a strike leaves (a thicket or a pit, never a wall, whose own shape is already a line) is laid instead
	 * as a line that many metres long from end to end, running from the caster's feet the way the caster faces, and
	 * `ThicketLineHalfWidthCm` wide either side of its line, widened by area of effect as the round patch was. The
	 * strike's own blow is unchanged. No gameplay attribute.
	 *
	 * NOT DONE WITH `Terrain=Wall`, which the coordinating session asked be checked first (2026-12-18): a wall is solid,
	 * pins nothing, stops the player's own shots and has no width a row can set.
	 */
	static const TCHAR* TerrainThicketLineMetresStat;

	/** What `TerrainThicketLineMetresStat` comes to for this skill, in centimetres; nought for round terrain. */
	float ThicketLineCm() const;

	/** Half the width of a thicket line: "4 meter wide" in the sentence, so 2 metres either side of its line. */
	static constexpr float ThicketLineHalfWidthCm = 200.0f;

	/**
	 * `planted_weapon_recall_strikes_the_line`: "Pulling Buried Fire free throws the greatsword back to your hand through
	 * every enemy between, at the eruption's damage" (DEM-GS-S-2, approved by the coordinating session 2026-12-18). A
	 * switch, 1 or nothing, asked with the skill's tags. Set, the eruption of a planted weapon (`PullTheWeaponFree`) also
	 * strikes every enemy on the line from the sword to the player, `LineWidthCm` wide, IN THE SAME ATTACK as the ring
	 * round the sword: one blow on each enemy, at the eruption's figure, so an enemy both in the ring and on the line is
	 * struck once. Done inside the eruption rather than as a returning projectile, because the eruption is scaled by the
	 * seconds the sword stood, which only the standing sword answers, and a projectile's hits land after the sword is
	 * gone. No gameplay attribute.
	 */
	static const TCHAR* PlantedWeaponRecallStrikesTheLineStat;

	/** Whether `PlantedWeaponRecallStrikesTheLineStat` is set for this skill. */
	bool RecallStrikesTheLineWithRows() const;

	/**
	 * `strike_rolls_out_as_a_ring`: "Your Requiem rolls out as a ring that travels 20 meters over 1 second, striking each
	 * enemy once as it passes" (Requiem's skill enchantment, DTH-WND-U-2, accepted by the coordinating session
	 * 2026-12-14). Flat, 1 to grant, asked with the skill's tags, so a row scoped to the Death Wand's ultimate slot
	 * reaches Requiem alone. The use is paid for, and its Fervour spent, as it always was; then, instead of striking its
	 * area at once, a ring grows from where the use was cast (`RingCentre`), from nought to `RingReachCm` over
	 * `RingSeconds`, looked at every `RingTickSeconds`. Each enemy is struck once, when the ring's edge first reaches where
	 * it stands, for the use's own figure (its Fervour scaling fixed at the cast), and what the blow carries -- Requiem's
	 * Cripple -- lands with it. THE 20 M GROWS WITH AREA OF EFFECT as the row's own radius does (judgement (a), accepted).
	 * The ring is centred where the use was cast, not on the moving caster (b), and stops if the use ends, as it does when
	 * the caster dies (c). The use stays running until the ring is out, and a hit does not interrupt it. No gameplay
	 * attribute.
	 */
	static const TCHAR* StrikeRollsOutAsARingStat;

	/** Whether a row gives this skill `StrikeRollsOutAsARingStat`. */
	bool RollsOutAsARing() const;

	/** How far the ring travels, in centimetres, before area of effect: the sentence's 20 metres. */
	static constexpr float RingReachCm = 2000.0f;

	/** How long the ring takes to travel it, in seconds: the sentence's 1 second. */
	static constexpr float RingSeconds = 1.0f;

	/** How often the ring looks for enemies its edge has reached, in seconds. A judgement of the building session. */
	static constexpr float RingTickSeconds = 0.05f;

	/** Whether this use's ring is still travelling. Read by tests. */
	bool IsRingTravelling() const { return bRingTravelling; }

	/**
	 * `strike_hauls_one_at_a_time_seconds`: "Your Last Toll drags the enemies it catches one at a time, nearest first,
	 * over 2 seconds, striking each for 350% as it reaches your feet" (Last Toll's skill enchantment, DTH-WHP-U-4, the
	 * Death delivery batch 5, accepted by the coordinating session 2026-12-19). Flat, the seconds, asked with the skill's
	 * tags, so a row scoped to the Death Whip's ultimate slot reaches Last Toll alone. The use is paid for as it always
	 * was; then, instead of striking every enemy its swing caught at once, it takes them in turn, nearest the caster
	 * first, one every `seconds / caught`, the last at the row's seconds. Each is struck once, for the use's own figure,
	 * with everything the blow carries -- Last Toll's pull to the caster's feet, its knockdown, its Necrosis -- through
	 * the swing's own blow.
	 *
	 * AN ENEMY THE PULL REFUSES OR MOVES SHORT IS STILL STRUCK ONCE WHEN ITS TURN COMES, WHERE IT THEN STANDS (ruled
	 * 2026-12-19). The pull is Last Toll's own (`ApplyForcedMovementTo`), with its own refusals -- the health ceiling,
	 * immunity to displacement -- and its shortening by crowd control resistance. No boss exception, because that pull
	 * has none. An enemy dead before its turn is passed over. The use stays running until the last is struck, and a hit
	 * does not interrupt it, as a ring's does not. No gameplay attribute.
	 */
	static const TCHAR* StrikeHaulsOneAtATimeSecondsStat;

	/** The seconds a row gives this skill to haul its catch one at a time (`StrikeHaulsOneAtATimeSecondsStat`). */
	float HaulsOneAtATimeSeconds() const;

	/** How often the hauls look whether the next is due, in seconds, as the ring looks. */
	static constexpr float HaulTickSeconds = 0.05f;

	/** Whether this use is still hauling, and how many it has struck so far. Read by tests. */
	bool IsHauling() const { return bHauling; }
	int32 HaulsStruck() const { return HaulsMade; }

	/**
	 * `slam_opens_bowls_in_a_line`: "Break the World opens three 6 meter bowls one after another in a line ahead of you"
	 * (Break the World's skill enchantment, DEM-HAM-U-4, accepted by the coordinating session 2026-12-19). Flat, the
	 * count of bowls, asked with the skill's tags as the swing connects. Above nought, the swing strikes nothing at the
	 * feet and leaves no 12 m pit there; instead bowls open one after another along the facing the swing connects with
	 * (`Ahead`), centred `BowlFirstCentreCm` then every `BowlSpacingCm` further, `BowlEverySeconds` apart, the first at
	 * once (`OpenTheNextBowl`). Each bowl leaves the row's pit `BowlRadiusCm` across its radius
	 * (`LeaveTerrainAlong(Centre, Centre, BowlRadiusCm / TerrainSizeCm)`, so area of effect widens it), then lands the
	 * skill's full blow -- the burn it consumes, the hit at the use's figure with its knockdown, the effects it names --
	 * on every enemy within `BowlRadiusCm` times area of effect of its centre.
	 * - COPIES IN SPACE ARE INSTANCES (ruled 2026-12-19): an enemy one bowl struck is not struck by a later bowl of the
	 *   same use (`BowlsStruck`), unless the skill can shotgun (`CanShotgun`).
	 * - THE BOWLS OF ONE USE ARE ONE AREA for `only_one_persistent_area` (ruled 2026-12-19): all three stay, and the
	 *   first bowl still ends what earlier uses left (`TerrainKeptByThisUse`).
	 * - The use stays open until the last bowl, and a hit does not cut it short then; `EndAbility` stops what is left.
	 * Judgements of the proposal: the centres 6, 18 and 30 m, so the bowls touch edge to edge, and not widened by area
	 * of effect; half a second apart, the pit's own sweep; each bowl the skill's full figure. Path of Exile's Tectonic
	 * Slam and Diablo 3's Seismic Slam were read; neither opens areas in sequence, so this shape is this game's own.
	 * No gameplay attribute.
	 */
	static const TCHAR* SlamOpensBowlsInALineStat;

	/** How many bowls `SlamOpensBowlsInALineStat` opens for this skill: nought with no row, never below, floored. */
	int32 BowlsInALineWithRows() const;

	/** Each bowl's radius before area of effect, in centimetres: the sentence's 6 metres. */
	static constexpr float BowlRadiusCm = 600.0f;

	/** How far ahead the first bowl's centre is, in centimetres. A judgement: its near edge at the feet. */
	static constexpr float BowlFirstCentreCm = 600.0f;

	/** How much further ahead each next bowl's centre is, in centimetres. A judgement: touching edge to edge. */
	static constexpr float BowlSpacingCm = 1200.0f;

	/** The seconds between one bowl and the next. A judgement: the pit's own half-second sweep. */
	static constexpr float BowlEverySeconds = 0.5f;

	/** How many bowls this use has opened so far. Read by tests. */
	int32 BowlsOpened = 0;

	/** How many blows this use's bowls have struck, one per enemy per bowl that struck it. Read by tests. */
	int32 BowlBlowsStruck = 0;

	/** Whether this use's bowls are still opening. Read by tests. */
	bool AreBowlsOpening() const { return bBowlsOpening; }

	/**
	 * `strike_pulls_you_to_farthest`: "Your Soul Lash drags you to the farthest enemy it struck instead of dragging them
	 * to you" (Soul Lash's skill enchantment, DTH-WHP-H-2, accepted by the coordinating session 2026-12-14). Flat, 1 to
	 * grant, asked with the skill's tags. With it, the swing's own `Pull` and `Drag` move nothing
	 * (`bLeavesItsPullOut`), and once the swing has struck, its user is moved toward the farthest enemy the blow landed
	 * on, to `PulledShortOfCm` short of it, along the ground: a blink through enemy bodies that a wall still stops, the
	 * rule of a player's Leap and Blink since #3356 (ruled 2026-12-14), and that never ends in a chasm, since the player
	 * pressed an attack and not a move (`UCataclysmMovement::BlinkThroughEnemiesAutomatically`, ruled 2026-12-21). Not a
	 * pull applied to the user, because a pull that lands staggers what it moves. Nothing landed, nothing moves. No
	 * gameplay attribute.
	 */
	static const TCHAR* StrikePullsYouToFarthestStat;

	/** Whether a row gives this skill `StrikePullsYouToFarthestStat`. */
	bool PullsYouToTheFarthest() const;

	/**
	 * `rear_hit_moves_behind_next_metres`: "An Emberpierce from behind moves you behind the nearest other enemy you can
	 * see within 6 meters" (Emberpierce's skill enchantment, DEM-DAG-H-2, accepted by the coordinating session
	 * 2026-12-19). Flat, in metres, asked with the skill's tags after each swing. Above nought, a swing one of whose blows
	 * LANDED FROM BEHIND (`bRearBlowLandedThisSwing`: sent, not evaded, carrying damage, its side asked before the blow) puts its
	 * user behind the living enemy nearest the user within that many metres along the floor, none the swing sent a blow
	 * at being "other" (judgements of the proposal), as Veilstep's chain puts it, noted once as an instant relocation
	 * (`MoveBehindTheNextAfterARearBlow`). THE PLAYER PRESSED AN ATTACK AND NOT A MOVE, so it never ends in a chasm, never
	 * takes them out of a 1 On 1 arena they are inside and never goes through a wall
	 * (`UCataclysmMovement::PlaceBehindInSight`, ruled by the coordinating session on 2026-12-21): an enemy out of sight,
	 * or whose place fails, is passed over for the next nearest. A stab from the front, an evaded stab, or no such enemy
	 * moves nobody, and the stab is what it is without the row. A step behind the next enemy is this game's own: Path of
	 * Exile's Flicker Strike goes TO a nearby monster, not behind it. No gameplay attribute.
	 */
	static const TCHAR* RearHitMovesBehindNextMetresStat;

	/** What `RearHitMovesBehindNextMetresStat` comes to for this skill, in centimetres: nought with no row. */
	float MovesBehindNextCmWithRows() const;

	/** The enemy the last swing moved its user behind, or null when it moved nobody. Read by tests. */
	TWeakObjectPtr<AActor> MovedBehindLastSwing;

	/**
	 * After a swing: for a row of `RearHitMovesBehindNextMetresStat` and a blow of the swing that landed from behind,
	 * put the user behind the nearest other living enemy within the row's reach that such a move may go to, and note it
	 * as an instant relocation. Answers whether it moved the user.
	 */
	bool MoveBehindTheNextAfterARearBlow();

	/**
	 * `strike_final_hit_reaches_struck_metres`: "Your Annihilator's final hit lands on every enemy the spin struck,
	 * wherever it is within 10 metres, not only those still beside you" (Annihilator's skill enchantment, WAR-GAX-U-5,
	 * accepted by the coordinating session 2026-12-19). Flat, in metres, asked with the skill's tags. Above nought, every
	 * swing of a spin before its final hit records each enemy it landed on (`StruckThisSpin`), and the final hit strikes
	 * the enemies its own reach finds AND each recorded enemy still alive within this many metres of the user: the union,
	 * ruled 2026-12-19, so the row only adds. ONCE EACH: an enemy in both is one target of the one swing. Nothing for a
	 * Strike with no final hit. No gameplay attribute.
	 */
	static const TCHAR* StrikeFinalHitReachesStruckMetresStat;

	/** What `StrikeFinalHitReachesStruckMetresStat` comes to for this skill, in centimetres: nought with no row. */
	float FinalHitReachesStruckCm() const;

	/**
	 * `strike_drags_the_splintered_within_metres` and `strike_drags_the_splintered_metres`: "Beckon also drags every splintered
	 * enemy within 10 meters 2 meters closer to you" (VOI-FST-H-2, approved by the owner 2026-12-23). The first is how near an
	 * enemy must be and the second how far it is dragged. JUST BEFORE THE BLOW, so an enemy that this blow splinters is not
	 * among them, and NOT WHOM THE BLOW STRIKES: its own drag moves that one. Whoever laid the splinter. Not turned into a
	 * blow: they are moved and not struck. No gameplay attribute.
	 */
	static const TCHAR* StrikeDragsTheSplinteredWithinMetresStat;
	static const TCHAR* StrikeDragsTheSplinteredMetresStat;

	/**
	 * `strike_also_cuts_splintered_within_metres`, `strike_also_cuts_splintered_percent` and `strike_also_cuts_splintered_most`:
	 * "Absent Cut also cuts up to 8 splintered enemies within 6 meters of you, for 40% of its damage each. The bonus from
	 * behind counts only for the stab" (VOI-DAG-H-1, approved by the owner 2026-12-23). After the blow, the nearest first, NOT WHOM THE SWING STRUCK, and whoever laid the
	 * splinter. A hit of the skill's for that share of its percent, WITH WHAT THE USE SPENT OR BOUGHT and none of what its row
	 * states: no new splinter, and not the 100% more from behind ("The bonus from behind counts only for the stab", ruled the
	 * same day). No gameplay attribute.
	 */
	static const TCHAR* StrikeAlsoCutsSplinteredWithinMetresStat;
	static const TCHAR* StrikeAlsoCutsSplinteredPercentStat;
	static const TCHAR* StrikeAlsoCutsSplinteredMostStat;

	/** Cut the splintered enemies near the user that the swing did not strike, for `StrikeAlsoCutsSplinteredWithinMetresStat`. */
	void AlsoCutTheSplintered(const TArray<AActor*>& StruckByTheSwing, float SwingsPercent);

	/**
	 * `kill_frightens_within_metres` and `kill_frightens_seconds`: "When Swallow kills, every other enemy within 8 meters runs
	 * from you for 2 seconds. A Boss does not run" (VOI-FST-U-2, approved by the owner 2026-12-23). Asked of whom the swing struck, as the cooldown's
	 * return is. Within that far of where the use is cast from, and away from there. An ordinary fear: a Boss does not run, and
	 * nobody does who was stunned, knocked down or frightened in the last 5 seconds. No gameplay attribute.
	 */
	static const TCHAR* KillFrightensWithinMetresStat;
	static const TCHAR* KillFrightensSecondsStat;

	/**
	 * `silence_ends_in_a_scream_within_metres`, `silence_scream_percent` and `silence_screams_taken_most`: "When Silence ends on
	 * an enemy, or it dies before that, it screams: every other enemy within 3 meters takes 60% weapon damage. An enemy takes at
	 * most 3 screams from one use" (VOI-WND-U-1, approved by the owner 2026-12-23). For a strike stating `SilenceSeconds`, asked
	 * of whom its blow left silenced: one the blow kills was never silenced and does not scream. Each screams once. A HIT OF THE
	 * SKILL'S for that percent, with none of what its row states, so no scream silences. No gameplay attribute.
	 */
	static const TCHAR* SilenceEndsInAScreamWithinMetresStat;
	static const TCHAR* SilenceScreamPercentStat;
	static const TCHAR* SilenceScreamsTakenMostStat;

	/** How often it is asked whether a silence has ended. */
	static constexpr float SilenceAskedEverySeconds = 0.1f;

	/** Watch each of `Landed` that is silenced now until it screams, for `SilenceEndsInAScreamWithinMetresStat`. */
	void WatchForScreams(const TArray<AActor*>& Landed) const;

	/**
	 * `strike_stays_seconds` and `strike_stays_percent`: "Erasure's cut stays in the air for 2 seconds where you made it: each
	 * enemy that comes into it takes 50% of the swing's damage, once" (VOI-GS-H-2, approved by the owner 2026-12-23). The cut is
	 * the area the swing swept, as wide and as far, where it was swept. WHOEVER STANDS IN IT AS IT IS MADE HAS NOT COME INTO IT,
	 * struck or not, and is cut only on coming back. A hit of the skill's for that share of the swing's percent, with none of
	 * what its row states. No gameplay attribute.
	 */
	static const TCHAR* StrikeStaysSecondsStat;
	static const TCHAR* StrikeStaysPercentStat;

	/** Leave the cut of a swing standing for the two above: from `Apex`, `SweptDegrees` wide, dealing its share of `Percent`. */
	void LeaveTheCutStanding(const FVector& Apex, float ReachCm, float SweptDegrees, bool bToTheBodyEdge, float Percent,
							 bool bStruckSomebody) const;

	/**
	 * `strike_binds_seconds`, `strike_binds_most` and `bound_share_percent`: "The enemies Crack Together drags to one place are
	 * bound for 3 seconds, up to 6 of them: each takes 20% of the damage your hits deal to the others" (VOI-WHP-H-1, approved by
	 * the owner 2026-12-23). For a strike stating `PullsToFarthest=1`: the living it landed on, the farthest among them and a Boss
	 * too, those nearest to that place first. See `UCataclysmAbilitySystemComponent::BindTogether`. No gameplay attribute.
	 */
	static const TCHAR* StrikeBindsSecondsStat;
	static const TCHAR* StrikeBindsMostStat;
	static const TCHAR* BoundSharePercentStat;

	/** Bind those `Landed` on to one another for the three above. `StoodAt` is where each stood before the blow. */
	void BindTheDragged(const TArray<AActor*>& Landed, const TMap<AActor*, FVector>& StoodAt) const;

	/** How far this swing reaches because it widens ground of the skill's own (`OwnGroundWidensToCm`). Nought otherwise. */
	float OwnGroundReachCm = 0.0f;

	/**
	 * `strike_lashes_added_by_deaths`: "Each enemy that dies in Many Arms adds one lash to it, up to 6 lashes more"
	 * (VOI-WHP-U-2, approved by the owner 2026-12-23). For a strike that repeats: one more swing, and one more of its intervals,
	 * for each enemy that dies within its reach while it runs, WHOEVER KILLS IT, up to the row's count. The interval is the
	 * skill's stated half second, which attack speed shortens for the added lash as for the others. No gameplay attribute.
	 */
	static const TCHAR* StrikeLashesAddedByDeathsStat;

	/** How many lashes deaths have added to this use. Read by tests. */
	int32 LashesAddedByDeaths = 0;

	/** Told of every death while a use with a row of the stat runs. */
	void OnSomeoneDiedDuringTheSpin(const struct FCataclysmDeathNotice& Notice);
	FDelegateHandle SpinDeathHandle;

	/** Frighten whoever stands near, for `KillFrightensWithinMetresStat`, once the swing has killed. Nothing with no row. */
	void FrightenAfterAKill(const TArray<AActor*>& StruckByTheSwing);

	/**
	 * `strike_drags_its_target_from_metres`: "Swallow reaches up to 8 meters: the enemy is dragged to you, then struck. A Boss
	 * is struck where it stands" (VOI-FST-U-1, approved by the owner 2026-12-23). For a strike that takes one enemy: it finds
	 * that enemy as far as the row says, within its own arc, drags it to where the use is cast from, and strikes it WHEREVER IT
	 * THEN STANDS. A BOSS IS NOT DRAGGED. No gameplay attribute.
	 */
	static const TCHAR* StrikeDragsItsTargetFromMetresStat;

	/** What `StrikeDragsItsTargetFromMetresStat` comes to for this skill, in centimetres: nought with no row, and for a strike
	 *  that takes more than one enemy. */
	float DragsItsTargetFromCm() const;

	/**
	 * `strike_recalls_the_thrown_axe_metres`: "Using Sundering Arc while your Spinning Axe is in flight pulls the axe back
	 * into your hands at once, and the arc reaches as far as the axe was from you, up to 12 metres" (Sundering Arc's skill
	 * enchantment, WAR-GAX-H-1, approved by the coordinating session 2026-12-19). Flat, in metres, asked with the skill's
	 * tags: the cap. Above nought, AT THE PRESS (`ActivateAbility`, before the swing waits for its animation), the axe
	 * that the user's projectile skill of the same weapon's Special slot threw, that returns and is still in flight, is
	 * found (`ThrownAxeInFlight`); it is ended where it is (`ACataclysmProjectile::EndRecalledToTheHand`), so a use that
	 * still waited for it ends as it would at the hand and its cooldown is left as it was; and this use's swing reaches
	 * the axe's distance from the user along the ground, capped at this many metres, or its own reach if that is further
	 * (`SwingReachCm`). The arc's angle is its own. With no axe in flight, nothing changes. WITH SEVERAL IN FLIGHT, which a
	 * player can have since their throw's use ends as the axe leaves the hand (2026-12-30), THE ONE THROWN LAST, and the
	 * others fly on. Not for a free repeat, which is not a use. No gameplay attribute.
	 */
	static const TCHAR* StrikeRecallsTheThrownAxeMetresStat;

	/** What `StrikeRecallsTheThrownAxeMetresStat` comes to for this skill, in centimetres: nought with no row. */
	float RecallsTheThrownAxeCm() const;

	/**
	 * The axe `StrikeRecallsTheThrownAxeMetresStat` recalls: the one thrown last, and still in flight, by the user's
	 * projectile skill of this skill's weapon (`Item.Weapon.*`) and the Special slot that states `Returns`
	 * (`UCataclysmProjectileSkill::ThrownLastAndStillOut`). Whether that skill still runs is not asked: a player's use
	 * of it is over as the axe leaves the hand. Null with none.
	 */
	ACataclysmProjectile* ThrownAxeInFlight() const;

	/** How far this use's swing reaches: its own reach, or the recalled axe's distance when that is further. */
	float SwingReachCm() const;

	/** Whether this use recalled a thrown axe, and the reach that gave its swing, in centimetres. Read by tests. */
	bool bAxeRecalledThisUse = false;
	float RecalledAxeReachCm = 0.0f;

	/**
	 * `strike_spin_left_where_cast`: "Your Whirlwind of Steel is left as a 7 meter storm where you cast it for 4 seconds,
	 * and you act freely meanwhile" (Whirlwind of Steel's skill enchantment, WAR-WHP-U-6, approved by the coordinating
	 * session 2026-12-19). A flag, asked with the skill's tags at the press. Above nought, for a strike that spins (a
	 * `Duration` and an `Interval`) and a use that is not a free start given its own origin:
	 * - THE POINT THE USE IS CAST FROM IS FIXED AT THE PRESS (`FixedStrikePoint`), and every swing of the spin, the first
	 *   and a closing hit included, is the skill's own swing centred there, so every row the skill wears reaches every
	 *   lash (ruled 2026-12-19). Its reach and its duration are the skill's own: 7 metres and 4 seconds for the row.
	 * - ONCE THE FIRST SWING HAS LANDED THE USER IS LET GO (`LetTheStormsUserGo`): the run no longer keeps the user's
	 *   other skills waiting (`UCataclysmAbilitySystemComponent::NoteSkillUseEnded`), the skill-use slow is let go as
	 *   far as this use holds it (`NoteTheActIsOver`), and a hit the user takes no longer cuts the spin short
	 *   (`CanBeInterruptedByAHit`), as a ring already rolling out is not.
	 * - ITS COOLDOWN STARTS AT THE CAST, as every strike's does (ruled 2026-12-19).
	 * - A LASH REACHES EACH ENEMY'S CENTRE and not its near edge: it is not swung from the player's body (the owner's
	 *   ruling of 2026-12-09 on reach).
	 * No gameplay attribute.
	 */
	static const TCHAR* StrikeSpinLeftWhereCastStat;

	/** Whether a row gives this skill `StrikeSpinLeftWhereCastStat`. */
	bool SpinIsLeftWhereCast() const;

	/** For `StrikeSpinLeftWhereCastStat`: once the first swing has landed, let the user go, as described there. */
	void LetTheStormsUserGo();

	/** Whether this use's spin was left as a storm where it was cast, and whether it has let its user go. Read by tests. */
	bool bLeftAsAStormThisUse = false;
	bool bStormLetItsUserGo = false;

	/**
	 * `strike_thrown_returns`: "Your Gravebell is thrown: the greatsword spins 10 meters out and back, striking
	 * everything it passes with 100% Necrosis chance and detonating every minion of yours on its path" (Gravebell's
	 * skill enchantment, DTH-GS-H-2, accepted by the coordinating session 2026-12-14). Flat, 1 to grant, asked with the
	 * skill's tags; its row also grants `strike_thrown_metres` 10, which is what throws the swing. With both, the thrown
	 * weapon passes through every enemy (`ThrownReturnsPierce`) and comes back to the thrower (`bInReturns`), striking
	 * each enemy it passes going out and again coming back, as every return does (Q2, ruled 2026-12-14). It is priced as
	 * the swing and carries the row's Necrosis (`Ailment=Necrosis`, laid outright on a landed contact). Every minion of
	 * the thrower's on its path goes off when it finishes (`DetonateOwnMinionsAlong`, as wide as the thrown weapon). And
	 * the row's command strike is kept (Q1, ruled 2026-12-14): every other creature the thrower commands strikes the
	 * first enemy the weapon landed on going out (`ACataclysmProjectile::FirstLandedOn`), ordered when the throw
	 * finishes, after the minions have gone off, the order the swing keeps; nobody is ordered onto an enemy already dead.
	 * WHEN it is ordered is a judgement of the building session: the sentence names the enemy, not the moment. No
	 * gameplay attribute.
	 */
	static const TCHAR* StrikeThrownReturnsStat;

	/** Whether a row gives this skill `StrikeThrownReturnsStat`. */
	bool ThrownReturns() const;

	/** How many enemies a returning thrown weapon passes through: every one, as the designed piercing rows are written. */
	static constexpr int32 ThrownReturnsPierce = 99;

	/**
	 * `strike_wave_metres` and `strike_wave_damage_percent`: "Grim Swath sends a wave of grave-cold on through its arc,
	 * striking everything up to 10 meters away for 50% of the swing's damage" (Grim Swath's skill enchantment,
	 * DTH-GAX-H-3, accepted by the coordinating session 2026-12-14). Both flat, asked with the skill's tags. With both
	 * above nought, once the swing has struck, a wave travels on from the swing's reach to the wave's reach within the
	 * swing's own arc, from where the use was cast and toward where it was aimed then, at `WaveSpeedCmPerSecond`
	 * (judgement 1, accepted: 6 m in 0.3 s). Each enemy its edge reaches is struck once, for that percent of the figure
	 * the swing struck an unconsumed enemy for, Fervour scaling included (judgement 2, accepted); an enemy the swing
	 * itself struck is not struck again. A kill by it pays the row's Fervour as the swing's kills do. A creature's use,
	 * and one started in the user's name, stays running until the wave is out, and a hit does not interrupt it. A PLAYER'S
	 * OWN USE ENDS AS ITS BLOW LANDS, as every strike's does, and the wave goes on by itself while the next swing begins:
	 * the owner's rule of 2026-12-30, "it should just be based on the character animation time for the swing effect".
	 * Each wave strikes as part of the use that sent it (`FCataclysmAsAnEarlierUse`), and a later use neither stops it
	 * nor shares whom it struck. No gameplay attribute.
	 */
	static const TCHAR* StrikeWaveMetresStat;
	static const TCHAR* StrikeWaveDamagePercentStat;

	/** What `StrikeWaveMetresStat` comes to for this skill, in centimetres, with its area of effect; nought with no row. */
	float WaveReachCm() const;

	/** What `StrikeWaveDamagePercentStat` comes to for this skill, in percent of the swing's figure; never below nought. */
	float WaveDamagePercent() const;

	/** How fast the wave travels: 6 m in 0.3 s. A judgement of the building session, accepted 2026-12-14. */
	static constexpr float WaveSpeedCmPerSecond = 2000.0f;

	/** How often the wave looks for enemies its edge has reached, in seconds: the ring's own interval. */
	static constexpr float WaveTickSeconds = 0.05f;

	/** Whether a wave of this skill is still travelling, of whichever use. Read by tests. */
	bool IsWaveTravelling() const { return !WavesOut.IsEmpty(); }

	/** The timer of the wave sent last that still travels, or one that is not valid. Read by tests. */
	FTimerHandle TimerOfTheLastWave() const { return WavesOut.IsEmpty() ? FTimerHandle() : WavesOut.Last().Timer; }

	/**
	 * `strike_dealt_by_minion_metres`: "Your Mercy Stroke is dealt by your nearest minion within 10 meters, at that
	 * minion's target, instead of by you; a kill still refunds Mercy Stroke's mana cost" (Mercy Stroke's skill
	 * enchantment, DTH-SW-H-3, accepted by the coordinating session 2026-12-14; its last clause reworded 2026-12-16, when
	 * Heavy skills lost their cooldowns). Flat, the metres, asked with the
	 * skill's tags. With it, the player's own swing looks for the nearest living creature the player commands within
	 * that reach (`UCataclysmCommand::ThingsCommandedBy`); if that creature's brain has a living target, the swing
	 * strikes that target alone, from where the creature stands, for the swing's own figure, and lays what the swing
	 * lays. Its kill still refunds the skill's mana cost (`RefundsMana`). With no creature in reach, or one with no
	 * target, the player swings as usual (judgement 3, accepted). No gameplay attribute.
	 */
	static const TCHAR* StrikeDealtByMinionMetresStat;

	/** What `StrikeDealtByMinionMetresStat` comes to for this skill, in centimetres; nought with no row. */
	float DealtByMinionCm() const;

	/** The creature that dealt this use's last swing for its user, or null. Read by tests. */
	TWeakObjectPtr<AActor> LastDealtBy;

	/**
	 * How far short of the farthest enemy the user stops, in centimetres, centre to centre: the stand-off
	 * `UCataclysmMovementSkill::PullNearbyToWhereItArrived` leaves. A judgement of the building session, accepted.
	 */
	static constexpr float PulledShortOfCm = 150.0f;

	/**
	 * `strike_turns_carry_you_metres`: "Each turn of Pyroclasm carries you 1.5 meters toward the nearest enemy, so the
	 * spin travels through the pack" (Pyroclasm's skill enchantment, DEM-GAX-U-5, accepted by the coordinating session
	 * 2026-12-14). Flat metres, asked with the skill's tags. With it, every swing of the skill -- the first, each turn of a
	 * spin and a closing hit -- ends by moving its user toward the nearest living enemy within `CarriedTowardReachCm`, by
	 * the stated metres or by the distance to that enemy's centre when that is shorter, along the ground: a blink through
	 * enemy bodies that a wall still stops and that never ends inside a body or in a chasm
	 * (`UCataclysmMovement::BlinkThroughEnemiesAutomatically`), as Soul Lash's move is made. AFTER THE SWING, so each turn
	 * strikes from where the last one carried it. No enemy in reach, nothing moves. No gameplay attribute.
	 */
	static const TCHAR* StrikeTurnsCarryYouMetresStat;

	/** The centimetres a row's `StrikeTurnsCarryYouMetresStat` carries this skill's user each swing: 0 without one. */
	float TurnCarriesYouCm() const;

	/**
	 * How far from its user a carried swing looks for the nearest enemy, centre to centre. 10 metres: a JUDGEMENT of the
	 * building session, since the row names no reach; it is the range of Infernal Plunge, the Demonic greataxe's own
	 * movement skill (`Range=10`), so a spin carries its user no farther to find a pack than the weapon's leap would.
	 */
	static constexpr float CarriedTowardReachCm = 1000.0f;

	/**
	 * `strike_throws_beyond_reach_metres`: "Each strike of your Bladestorm also throws a blade at the nearest enemy beyond
	 * its reach, within 10 meters" (Bladestorm's skill enchantment, WAR-SW-U-1, accepted by the coordinating session
	 * 2026-12-18). Flat metres, asked with the skill's tags. With it, every swing of the skill ends by throwing one blade
	 * at the nearest living enemy farther from its user than the swing reaches (`ScaledRadiusCm`) and within the stated
	 * metres, that no blade of this use has struck. ONE BLADE PER ENEMY PER USE, unless the skill holds `can_shotgun`
	 * (owner, 2026-12-05): a later swing then throws at the nearest again. THIS SKILL IS THE FIRING SKILL and the blade
	 * carries its tags, so every row and stated effect that reaches a Bladestorm hit -- its Bleed, its armour removal, a
	 * bleed chance row -- reaches the blade. It deals what the swing deals. No enemy beyond reach, no blade. No gameplay
	 * attribute.
	 */
	static const TCHAR* StrikeThrowsBeyondReachMetresStat;

	/** The centimetres a row's `StrikeThrowsBeyondReachMetresStat` lets a swing throw a blade to: 0 without one. */
	float ThrowsBeyondReachCm() const;

	/** How fast a thrown blade flies, and how far past its enemy it goes before it gives up. JUDGEMENTS, as a bolt's. */
	static constexpr float BladeSpeedCmPerSecond = 3000.0f;
	static constexpr float BladeReachPastCm = 200.0f;

	/** The blades this skill has thrown, newest last, since its use began. Read by tests, which step them. */
	TArray<TWeakObjectPtr<ACataclysmProjectile>> BladesThrownThisUse;

	/** The enemies a blade of this use was thrown at, so no enemy is thrown at twice unless the skill can shotgun. */
	TArray<TWeakObjectPtr<AActor>> ThrownAtThisUse;

	/**
	 * `strike_rear_metres` and `strike_rear_damage_percent`: "Your Reaping Arc also drives the spear's butt behind you,
	 * striking every enemy within 2 meters at your back for 50% of the sweep's damage" (DTH-SPR-H-7, accepted by the
	 * coordinating session 2026-12-12). Both flat, asked with the skill's tags, so their rows' `RequiredTags` name the one
	 * skill; rows from several items ADD, by the owner's rule of 2026-12-05. WITH BOTH ABOVE NOUGHT, each swing of this
	 * strike also strikes every enemy within the reach in the half circle behind the aim (`RearArcDegrees`), with no
	 * target limit, for that percent of the figure the swing's own blow is struck for. An enemy the swing's own area
	 * already holds is struck once, by the swing, at the full figure. ONE ATTACK: the swing's count of enemies struck
	 * together includes them. Not for a use a row makes hit every enemy nearby, whose sphere already reaches behind. No
	 * gameplay attribute; both are in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* StrikeRearMetresStat;
	static const TCHAR* StrikeRearDamagePercentStat;

	/** What `StrikeRearMetresStat` comes to, in centimetres, with this skill's area of effect; nought with no row. */
	float RearReachCm() const;

	/** What `StrikeRearDamagePercentStat` comes to for this skill, in percent of the swing's figure; never below nought. */
	float RearDamagePercent() const;

	/** "At your back": the half circle behind the aim. The sentence states no angle; a judgement of the building session. */
	static constexpr float RearArcDegrees = 180.0f;

	/**
	 * `strike_cracks_back_percent`: "Searing Lash cracks behind you as well, for 70% of its damage" (Searing Lash's skill
	 * enchantment, DEM-WHP-H-5, accepted by the coordinating session 2026-12-21). Flat, asked with the skill's tags; rows
	 * from several items ADD, by the owner's rule of 2026-12-05. Above nought, each swing of this strike also strikes every
	 * enemy in ITS OWN REACH AND ITS OWN ARC TURNED ROUND BEHIND THE AIM, for that percent of the figure the swing's own
	 * blow is struck for. ONE ATTACK, as the rear reach above is: an enemy the swing's own area holds is struck once, by the
	 * swing at the full figure; the count of enemies struck together includes those behind; and each is struck through the
	 * same `HitTargets`, so what the skill's row states, Searing Lash's `Burn=1`, is laid on them too. Drawn behind as well
	 * as in front. Used in place of the rear reach above on a skill given both, which no row does. Not for a use a row makes
	 * hit every enemy nearby, whose sphere already reaches behind. No gameplay attribute.
	 */
	static const TCHAR* StrikeCracksBackPercentStat;

	/** What `StrikeCracksBackPercentStat` comes to for this skill, in percent of the swing's figure; never below nought. */
	float CracksBackPercent() const;

	/**
	 * `strike_tears_out_of_pinned_percent`: "Impaling an enemy that is already pinned tears the spear out: it deals
	 * 150%-250% weapon damage to everything within 3 meters and ends the pin" (Impale's skill enchantment, DEM-SPR-H-4,
	 * ruled by the coordinating session 2026-12-21). Flat, the percent of weapon damage, asked with the skill's tags; rows
	 * from several items ADD. Above nought:
	 *
	 * - AN ENEMY PINNED AS THE SWING STRIKES, BY ANY PIN (ruled: "Any pin counts, Nail Down's included"), is noted before the
	 *   blow. The blow lands as it does without the row, and lays no pin of its own on that enemy in this use (ruled: "it does
	 *   not pin again on that press"; `LeavesThePinOff`).
	 * - AFTER THE BLOW, if it landed, every enemy within `TearsOutWithinCm` of where that enemy stands, itself among them, is
	 *   struck for the percent (`TearTheWeaponOutOf`), and then its pin ends (`UCataclysmSkillEffects::ReleasePin`), with
	 *   whatever the pin made it take. The pin ends AFTER the damage, so the enemy torn from still takes what its pin adds:
	 *   a judgement of the building session.
	 * - AN EVADED BLOW TEARS NOTHING OUT and the pin stands: an evaded blow applies nothing it carries (the owner,
	 *   2026-09-05). One the blow KILLED is still torn from: the sentence asks for the impaling, not for a survivor.
	 *
	 * The damage is an area hit of this skill, widened by area of effect, dealt through `ApplyHit` and not `HitTargets`, so it
	 * lays no pin and no burn. No gameplay attribute.
	 */
	static const TCHAR* StrikeTearsOutOfPinnedPercentStat;

	/** What `StrikeTearsOutOfPinnedPercentStat` comes to for this skill, in percent of weapon damage; never below nought. */
	float TearsOutOfPinnedPercent() const;

	/** "Everything within 3 meters", in centimetres, before area of effect. */
	static constexpr float TearsOutWithinCm = 300.0f;

	/** How many times this use has torn its weapon out of a pinned enemy. Read by tests. */
	int32 TimesTornOut = 0;

	/** Whether `Target` was already pinned when a swing of this use struck it, with the row: this use pins it no more. */
	virtual bool LeavesThePinOff(const AActor* Target) const override;

	/**
	 * `strike_onto_one_armoured_percent_per_other`: "When a heavily armoured enemy stands in your Sundering Arc, the arc
	 * strikes only that enemy, for 25% more damage for each other enemy in it" (Sundering Arc's skill enchantment,
	 * WAR-GAX-H-6, accepted by the coordinating session 2026-12-21). Flat, asked with the skill's tags; rows from several
	 * items ADD. Above nought, a swing with a heavily armoured enemy among those it would strike strikes the NEAREST such
	 * one and nobody else, for that percent more for each of the others, a second heavily armoured one among them included
	 * ("only that enemy"). No cap: at 25% each of the others adds less than the whole blow it is spared. ONE MULTIPLIER of
	 * its own, as the row's `MoreAgainstHeavilyArmoured` is, and the two multiply. "Heavily armoured" is that key's own
	 * test (`UCataclysmEnemyStrength::IsHeavilyArmoured`). With no such enemy in it the arc strikes as without the row.
	 * Allies a row strikes with this skill, and enemies at its back, are struck as usual. No gameplay attribute.
	 */
	static const TCHAR* StrikeOntoOneArmouredPercentPerOtherStat;

	/** What `StrikeOntoOneArmouredPercentPerOtherStat` comes to for this skill, in percent; never below nought. */
	float OntoOneArmouredPercentPerOther() const;

	/** The one enemy the last swing struck by that row, and how much more its blow was, in percent. Read by tests. */
	TWeakObjectPtr<const AActor> StruckAlone;
	float MoreToTheOneStruckAlonePercent = 0.0f;

	/**
	 * `strike_more_to_the_downed_percent` and `strike_keeps_down_longer_seconds`: "Molten Crush on an enemy that is knocked
	 * down does not knock it back: it deals 60% more damage and keeps it down 2 seconds longer, once each time it is knocked
	 * down" (Molten Crush's skill enchantment, DEM-HAM-H-5, accepted by the coordinating session 2026-12-21). Both flat,
	 * asked with the skill's tags; rows from several items ADD. With either above nought, an enemy ON THE FLOOR AS THE SWING
	 * STRIKES, whoever put it there, is struck for the first more, one multiplier of its own; it is not knocked back
	 * (`LeavesTheKnockbackOff`), and so not thrown into others; and if the blow landed, its knockdown lasts the second's
	 * seconds longer (`UCataclysmSkillEffects::KeepKnockedDownLonger`, which states what shortens them).
	 * ONCE EACH TIME IT IS KNOCKED DOWN, by anybody's strike: the next blow on the same knockdown is an ordinary one, and
	 * knocks it back. Without that, one enemy could be kept on the floor for as long as the hammer swings. A STANDING ENEMY
	 * is struck as without the rows, and a boss cannot be knocked down. No gameplay attribute.
	 */
	static const TCHAR* StrikeMoreToTheDownedPercentStat;
	static const TCHAR* StrikeKeepsDownLongerSecondsStat;

	/** What `StrikeMoreToTheDownedPercentStat` comes to for this skill, in percent; never below nought. */
	float MoreToTheDownedPercent() const;

	/** What `StrikeKeepsDownLongerSecondsStat` comes to for this skill, in seconds; never below nought. */
	float KeepsDownLongerSeconds() const;

	/** Whether the last swing found `Target` on the floor, with those rows: it is not knocked back. */
	virtual bool LeavesTheKnockbackOff(const AActor* Target) const override;

	/** The two rows' multipliers above, for the enemy each speaks of; 1 for every other. */
	virtual float MoreDamageMultiplierAgainst(const AActor* Target) const override;

	/**
	 * `strike_wound_bursts_percent` and `strike_wound_burst_metres`: "The wound Emberpierce leaves bursts 2 seconds later for
	 * 60%-80% of the stab's damage in a 2.5 meter radius" (Emberpierce's skill enchantment, DEM-DAG-H-1, accepted by the
	 * coordinating session 2026-12-21). Both flat, asked with the skill's tags; rows from several items ADD. With both above
	 * nought, each blow of the strike that lands and deals damage leaves a wound in its enemy, and `WoundBurstsAfterSeconds`
	 * later every enemy within the second's metres, widened by area of effect, of where that enemy THEN STANDS, OR WHERE IT
	 * DIED, is struck for the first's percent of what the stab was dealt at, its 40% more from behind included.
	 *
	 * - A HIT OF THE SKILL'S OWN, an area hit, priced as the stab was, with the figures the stab travelled with (what the use
	 *   spent and what it bought). It sets alight as the stab does and may be a critical strike of its own. The wounded enemy
	 *   is struck too, if it lives. It leaves no wound, moves nobody, and pays nothing a use is paid for the enemies it hits.
	 * - TWO STABS LEAVE TWO WOUNDS, on one enemy or on two, and each bursts.
	 * - IT OUTLASTS THE USE, held by the user's ability system, so a gadget's stab and a free one leave theirs. Nothing
	 *   bursts once the user is dead or on another floor.
	 *
	 * No gameplay attribute.
	 */
	static const TCHAR* StrikeWoundBurstsPercentStat;
	static const TCHAR* StrikeWoundBurstMetresStat;

	/** What `StrikeWoundBurstsPercentStat` comes to for this skill, in percent of the stab; never below nought. */
	float WoundBurstsPercent() const;

	/** What `StrikeWoundBurstMetresStat` comes to for this skill, in metres, before area of effect; never below nought. */
	float WoundBurstMetres() const;

	/** "2 seconds later". */
	static constexpr float WoundBurstsAfterSeconds = 2.0f;

	/**
	 * `strike_moves_necrosis_metres`: "Your Soul Lash tears your Necrosis out of the first enemy it strikes and lays one twice
	 * as strong as the lash's own on the nearest other enemy within 4 meters" (Soul Lash's skill enchantment, DTH-WHP-H-7,
	 * accepted by the coordinating session 2026-12-21, who changed the sentence to say what the new one is twice of). Flat, in
	 * metres, asked with the skill's tags; rows from several items ADD. Above nought, when the lash lands on the nearest enemy
	 * it reaches and that enemy ALREADY CARRIED THE USER'S NECROSIS as it was struck, whichever skill of theirs laid it:
	 *
	 * - the nearest living enemy within the metres of where it stood that can be given one is given a Necrosis at
	 *   `MovedNecrosisTimes` the lash's own magnitude, however strong the one torn out was. An enemy already carrying a
	 *   stronger one keeps it, for longer (the rule every ailment follows);
	 * - the first enemy's own ends, without dealing what it had left (`UCataclysmDebuffs::EndNecrosisLaidBy`), and the lash's
	 *   is then laid on it as without the row. ONE THE LASH KILLED is torn from too.
	 *
	 * WITH NO SUCH OTHER ENEMY NOTHING IS TORN OUT. An evaded lash tears nothing out, and neither does one that may inflict no
	 * ailment. The metres are not widened by area of effect: they say whom it picks. No gameplay attribute.
	 */
	static const TCHAR* StrikeMovesNecrosisMetresStat;

	/** What `StrikeMovesNecrosisMetresStat` comes to for this skill, in centimetres; never below nought. */
	float MovesNecrosisWithinCm() const;

	/** "Twice as strong as the lash's own". */
	static constexpr float MovedNecrosisTimes = 2.0f;

	/** The two rows above act on a blow that landed. */
	virtual void ActOnALandedBlow(AActor* Target, float PercentThisBlow, float Dealt, bool bCritical,
								  const FCataclysmHitDelivery& Delivery) override;

	/**
	 * `strike_from_own_ground_metres` and `strike_from_own_ground_percent`: "Molten Cleave also swings from every patch of its
	 * own slag within 8 meters, dealing 50% damage to enemies the cleave itself did not reach" (Molten Cleave's skill
	 * enchantment, DEM-GAX-H-6, accepted by the coordinating session 2026-12-21). Both flat, asked with the skill's tags; rows
	 * from several items ADD. With both above nought, each swing is swung as well from the middle of every patch of ground this
	 * skill of the user's left earlier that lies within the first's metres of where the swing is made: the same reach and arc,
	 * the way the user points. Every enemy those reach and the swing itself does not is struck for the second's percent of the
	 * swing's figure, ONCE, however many patches reach it: one blow for each enemy for each swing. An enemy whose blow was
	 * evaded was reached. They lay what the blow lays, and leave no ground. Two patches that merged are one patch. The
	 * patch this use leaves is laid after its swing, so it swings from the next one on. No gameplay attribute.
	 */
	static const TCHAR* StrikeFromOwnGroundMetresStat;
	static const TCHAR* StrikeFromOwnGroundPercentStat;

	/** What `StrikeFromOwnGroundMetresStat` comes to for this skill, in centimetres; never below nought. */
	float StrikesFromOwnGroundWithinCm() const;

	/** What `StrikeFromOwnGroundPercentStat` comes to for this skill, in percent of the swing; never below nought. */
	float StrikesFromOwnGroundPercent() const;

	/**
	 * `strike_carries_you_to_last_striker_metres`: "Searing Hook strikes the enemy that last hit you, if you can see it within
	 * 10 meters, carrying you to it" (Searing Hook's skill enchantment, DEM-FST-H-1, accepted by the coordinating session
	 * 2026-12-21). Flat, in metres, asked with the skill's tags; rows from several items ADD. Above nought:
	 *
	 * - AT THE PRESS, the enemy that last landed a hit on the user (`UCataclysmAbilitySystemComponent::LastToLandAHit`: no
	 *   damage-over-time tick and no aura's pulse, and however long ago), if it lives, is seen and is within the metres, is
	 *   gone to: the user is put beside it, or stays where it is when the strike already reaches it, and faces it. The player
	 *   pressed an attack and not a move, so a place in a chasm or out of a 1 On 1 arena is refused
	 *   (`UCataclysmMovement::PlaceBesideInSight`), and then the strike is swung as without the row.
	 * - AS THE STRIKE CONNECTS that enemy is struck first, whoever else stands as near, and a strike at one enemy strikes that
	 *   one alone. If it has moved out of reach meanwhile it is gone to again. If it died, the strike is swung as aimed.
	 *
	 * A use cast from another place, a gadget's or a trap's, carries nobody and is not changed. No gameplay attribute.
	 */
	static const TCHAR* StrikeCarriesYouToLastStrikerMetresStat;

	/** What `StrikeCarriesYouToLastStrikerMetresStat` comes to for this skill, in centimetres; never below nought. */
	float CarriesYouToLastStrikerCm() const;

	/** The enemy this use went to by that row, chosen at the press; null for none. Read by tests. */
	TWeakObjectPtr<AActor> WentTo;

	/**
	 * `cash_in_dealt_to_struck_percent`: "Quietus's strike also deals the enemy you strike 30%-50% of everything its cash-in
	 * dealt; that added damage cannot be a critical strike" (Quietus's skill enchantment, DTH-FST-U-1, accepted by the
	 * coordinating session 2026-12-21). Flat, asked with the skill's tags; rows from several items ADD. Above nought, for a
	 * strike that cashes ailments in (`CashInRadius`): once they have been, the enemy the blow landed on, if it lives, takes
	 * that percent of `DamageCashedIn` as one more hit of this skill. WHAT THE CASH-IN DEALT is what those ailments took from
	 * every enemy, health and energy shield, so nothing past an enemy's last point is counted. The added hit meets the
	 * enemy's own armour and resistances; no modifier of the user's is applied to it, since the ailments were priced with
	 * them, and no weapon sub-type; it is no critical strike, as the sentence says, and it leeches nothing. An evaded blow
	 * adds nothing. No gameplay attribute.
	 */
	static const TCHAR* CashInDealtToStruckPercentStat;

	/** What `CashInDealtToStruckPercentStat` comes to for this skill, in percent of the cash-in; never below nought. */
	float CashInDealtToStruckPercent() const;

	/** What the last swing's cash-in sent at the enemy struck, before that enemy's defences; nought for none. Read by tests. */
	float CashInSentAtTheStruck = 0.0f;

	/**
	 * How wide a strike's line is: 2 metres, 1 either side of the aim. The sentence states no width. The coordinating
	 * session accepted 2 metres on 2026-12-11, the width of the Death trees' line (DTH-SPR-H-1); no fetched page of
	 * another game stated a width for a thrust.
	 */
	static constexpr float LineWidthCm = 200.0f;

	/**
	 * The enemies a line of `ReachCm` from `Apex` along `Aim` strikes, nearest first. The line ENDS so that an enemy
	 * dead ahead is struck when its centre is within `ReachCm` of the apex: `UCataclysmTargeting::IsInLine` rounds the
	 * ends by the half width, so the segment searched stops that half width short. Public and static so a test can
	 * measure the shape without a swing. `HalfWidthCm` is how far either side: a swing passes its area of effect in it.
	 */
	static TArray<AActor*> EnemiesInLine(const UWorld* World, const AActor* Self, const FVector& Apex,
										 const FVector& Aim, float ReachCm, float HalfWidthCm = LineWidthCm * 0.5f);

	/**
	 * How fast a thrown strike flies, and how wide it is. The War Axe's Thrown Axe row's figures (`Speed=2000;
	 * Radius=1`): the sentence states neither, and the coordinating session accepted these as a judgement on
	 * 2026-12-09. Not the strike's own `Radius`, which is how far the swing reaches and would make a 2.5 metre wide
	 * shield.
	 */
	static constexpr float ThrownSpeedCmPerSecond = 2000.0f;
	static constexpr float ThrownRadiusCm = 100.0f;

	/** The shield in the air from this skill's last throw, or null. Read by tests, which step it. */
	TWeakObjectPtr<ACataclysmProjectile> LastThrown;

	/**
	 * Drive the weapon into the ground and leave it standing. Public so a test
	 * can drive it without waiting for a swing.
	 *
	 * @return the sword, or null if it could not be planted
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	ACataclysmPlantedWeapon* PlantTheWeapon();

	/**
	 * Pull it free: erupt where it stands, then end. Public so a test can drive
	 * it without pressing a key.
	 *
	 * "ERUPT FOR DAMAGE THAT RISES WITH HOW LONG YOU LEFT IT", which is the row's
	 * `MoreDamagePer=12` beside `ScalingSource=Second`. The seconds are counted
	 * by the sword rather than by this skill, because the sword is what has been
	 * standing there; `UCataclysmSkillTemplate::ScalingUnits` asks it.
	 *
	 * AT THE SWORD AND NOT AT THE PLAYER, which is what makes the ten seconds a
	 * decision rather than a delay. Walking away and pressing again erupts where
	 * the sword is.
	 *
	 * @return how many enemies the eruption caught
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	int32 PullTheWeaponFree();

	/**
	 * The ten seconds ran out and the sword was never pulled free.
	 *
	 * IT COMES BACK AND NOTHING ERUPTS. The row leaves this open -- it says "pull
	 * it free within 10 seconds to erupt" and does not say what a player who does
	 * not gets -- and this is the reading recorded in `docs/DECISIONS.md` on
	 * 2026-09-02. It is the same reading `Mode=Recall` took for a return that is
	 * refused: the skill was paid for, the burning ground it left was the payment
	 * earned, and the eruption is what the second press buys. The alternative,
	 * fighting unarmed for ever on a mistimed press, is a worse outcome than any
	 * the design asks for.
	 *
	 * Public so a test can drive it without a world that ticks.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	void LetTheWindowClose();

	/**
	 * The running skill that plants this character's weapon, or null. Issue
	 * #1535.
	 *
	 * FROM THE MOMENT IT IS USED, NOT ONLY WHILE THE SWORD STANDS. Buried Fire
	 * is active from the key press until the sword comes back, and for the
	 * first part of that its swing has not connected and nothing is in the
	 * ground yet. This finds it in both parts.
	 *
	 * THE SAME SHAPE AS `HeldSwingOn` BELOW, and for its reason: asking the
	 * running abilities finds it without anything having been registered.
	 */
	static UCataclysmStrikeSkill* PlantingSkillOn(const AActor* Who);

	/**
	 * Bring a planted weapon back without erupting, or stop a swing that has
	 * not planted it yet, and end the skill.
	 *
	 * THE PROJECT OWNER'S ANSWER OF 2026-09-10: a sword planted by Buried Fire
	 * returns when its owner dies, and the burning ground it stands in stays.
	 * `UCataclysmSkillEffects::MarkDead` is the caller. Ending the skill is what
	 * returns the sword, because `EndAbility` is the one place it leaves the
	 * ground; the burning ground is a separate actor and is left burning.
	 * Ending the skill also stops a swing that has not connected yet, whose
	 * timer would otherwise plant the sword afterwards:
	 * `UGameplayAbility::EndAbility` clears every timer bound to the ability.
	 * It is cancelled rather than ended, as `BreakTheHold` is.
	 *
	 * NOTHING ERUPTS, for the reason `LetTheWindowClose` gives: the eruption is
	 * what pulling the sword free buys.
	 *
	 * Public so a test can drive it, which is the same reason `BreakTheHold` is.
	 *
	 * @param Why  what brought it back, for the log
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	void ReturnTheWeapon(const FString& Why);

	// ----------------------------------------------------------------------
	// Backswing and The Whole Weight -- the two Strikes that are held
	// ----------------------------------------------------------------------

	/**
	 * Whether this skill is drawn back with its swing not yet released.
	 *
	 * A ROW WITH A `ChargeTime` AND NO OTHER, which is two rows in the whole
	 * sheet. Every other Strike swings in the frame it activates.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	bool IsHoldingASwing() const { return bHolding; }

	/**
	 * The held swing this character is drawing back, or null when there is none.
	 *
	 * THE SAME SHAPE AS `UCataclysmMovementSkill::RunningAdvanceOn`, and for the
	 * same reason: a skill that lasts IS an active ability for as long as it
	 * lasts, so asking the running abilities beats registering and
	 * unregistering something that then has to be cleaned up on death.
	 */
	static UCataclysmStrikeSkill* HeldSwingOn(const AActor* Who);

	/**
	 * Whether a swing held on this character stops it from walking: a held swing whose user no row lets walk
	 * (`HoldWalkSpeedPercentStat`).
	 *
	 * READ BY THE MOVEMENT GATE. Both rows say the caster is rooted --
	 * Backswing "you cannot move while holding", The Whole Weight "you cannot
	 * move, act or be healed" -- and
	 * `ACataclysmPlayerController::PawnCannotWalk` is where every movement site
	 * in the project asks one question about whether a step is allowed.
	 */
	static bool HoldStopsWalking(const AActor* Who);

	/**
	 * What the swing lands for, as percent of weapon damage, for a hold of this
	 * length.
	 *
	 * TWO ROWS, TWO SHAPES, AND `MinDamagePercent` IS WHAT TELLS THEM APART.
	 *
	 *   A ROW STATING A FLOOR RAMPS WITH TIME AND MAY BE LET GO EARLY.
	 *   Backswing: "release at any time: the swing lands for 175% weapon damage
	 *   at once, rising to 350% if you hold the full 2 seconds". So the percent
	 *   runs from `MinDamagePercent` to `MaxDamagePercent` across `ChargeTime`.
	 *
	 *   A ROW STATING NONE CANNOT BE LET GO EARLY AND DOES NOT RAMP WITH TIME.
	 *   The Whole Weight: "raise the greatsword and hold it for 3 seconds", and
	 *   the only escape its text names is being killed. What raises its blow is
	 *   `MoreDamagePer=8` beside `ScalingSource=HitTaken`, which is a count of
	 *   blows rather than a length of time, so a time ramp on top would charge
	 *   the same sentence twice.
	 *
	 * LINEAR BETWEEN THE TWO, WHICH IS A JUDGEMENT AND IS RECORDED AS ONE.
	 * `docs/DECISIONS.md` for 2026-09-02 has the genre survey behind it: Path of
	 * Exile's Blade Flurry builds six discrete stages and Monster Hunter's great
	 * sword three discrete levels, so a staged ramp is the commoner shape --
	 * but a stage count is a number the sheet does not carry, and a stage the
	 * player cannot see is not a stage. The row is written as a continuous rise
	 * and that is what this is.
	 *
	 * PURE AND PUBLIC SO A TEST CAN WALK THE WHOLE RAMP without a world that
	 * ticks. Nothing in an automation world advances time, so a test that could
	 * only release now or release at the end would leave the middle unproven.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	float ChargedDamagePercent(float SecondsOfHold) const;

	/**
	 * Let the swing go now, for whatever the hold so far is worth.
	 *
	 * Public so a test can drive it without pressing a key.
	 *
	 * @return how many enemies the swing caught
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	int32 ReleaseTheSwing();

	/**
	 * The hold reached its full `ChargeTime`, so the swing goes at its ceiling.
	 *
	 * THE HOLD RELEASES ITSELF RATHER THAN WAITING FOR THE KEY, which is what
	 * "rising to 350% if you hold the full 2 seconds" and "hold it for 3
	 * seconds" both describe: neither row offers anything for holding longer. It
	 * also means a player who keeps the key down still swings, rather than
	 * standing rooted until something kills them.
	 *
	 * Public so a test can drive it without a world that ticks.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	void LetTheHoldFinish();

	/**
	 * Something the row names in `ChargeBreaksOn` happened. The swing is lost.
	 *
	 * NOTHING LANDS, WHICH IS WHAT BOTH ROWS SAY. Backswing: "being staggered
	 * loses the swing entirely." The Whole Weight: "if you are killed during the
	 * wind-up, nothing lands at all." The mana and the cooldown were spent at
	 * activation and are not given back, which is what makes a break a cost.
	 *
	 * Public so a test can drive it without arranging a real stagger.
	 *
	 * @param What  the word from `ChargeBreaksOn` that fired, for the log
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	void BreakTheHold(const FString& What);

	/**
	 * Whether this row's `ChargeBreaksOn` names the given word.
	 *
	 * `Movement` AND `Stagger` ARE THE SAME EVENT HERE, and that is worth saying
	 * rather than leaving to be discovered. A character holding a swing cannot
	 * walk -- the movement gate refuses it -- so the only way it moves is by
	 * being shoved, which is exactly what this project's vocabulary calls a
	 * stagger: `Keyword.Stagger` is described as "stagger and knockback
	 * effects". A row naming either breaks on a displacement. No row names
	 * `Movement` today. A row may let a holder walk since 2026-12-21
	 * (`HoldWalkSpeedPercentStat`), and its steps break nothing: a displacement does.
	 */
	bool HoldBreaksOn(const TCHAR* What) const;

	/**
	 * Whether this row's `HoldForbids` names the given word.
	 *
	 * `Acting` AND `Healing` ARE THE TWO VALUES, and one row states either: The
	 * Whole Weight's "you cannot move, act or be healed". Moving is not one of
	 * them, because every held swing roots its caster and needs no key to say
	 * so, unless a worn row lets it walk (`HoldWalkSpeedPercentStat`). Issue #1162.
	 */
	bool HoldForbids(const TCHAR* What) const;

	/**
	 * Whether a swing held on this character forbids the given word.
	 *
	 * READ BY THE TWO PLACES THAT HAVE TO REFUSE SOMETHING.
	 * `UCataclysmSkillTemplate::CanActivateAbility` asks about `Acting`, and
	 * `UCataclysmRegeneration::TopUp` asks about `Healing` -- so neither of them
	 * needs to know what a held swing is.
	 *
	 * FALSE FOR EVERY CHARACTER IN THE GAME BUT ONE HOLDING THE GREATSWORD'S
	 * ULTIMATE, and false the moment that swing goes.
	 */
	static bool AHeldSwingForbids(const AActor* Who, const TCHAR* What);

	/**
	 * A blow landed on the caster while the swing was drawn back. Count it.
	 *
	 * THE WHOLE WEIGHT'S `ScalingSource=HitTaken`: "every hit you take during the
	 * wind-up adds 8% more damage to what follows, to a maximum of 500%."
	 * `UCataclysmSkillTemplate::NoteBlowTaken` calls this, from the one place in
	 * the game every incoming blow is resolved.
	 *
	 * IT COUNTS ON EVERY HELD SWING, NOT ONLY ON ONE NAMING THE SOURCE. The
	 * count is cheap and a row that does not name `HitTaken` never reads it, so
	 * gating the count on the row would only make the number wrong for anything
	 * that later wanted to look at it.
	 *
	 * AND A ROW MAY CUT THE STRIKER, given who struck and whether the blow was melee: see
	 * `HoldCutsMeleeAttackersPercentStat`. With no striker named, nothing is cut, as before.
	 */
	void NoteBlowTakenWhileHolding(AActor* Striker = nullptr, bool bWasMelee = false);

	/**
	 * `hold_cuts_melee_attackers_percent`: "While you hold Backswing, each enemy that strikes you in melee is cut at once
	 * for 30% of the damage gathered so far, and the hold goes on" (Backswing's skill enchantment, DEM-GS-H-5, accepted
	 * by the coordinating session 2026-12-19). Flat, a percentage, asked with the skill's tags at each blow taken while
	 * the swing is held (`NoteBlowTakenWhileHolding`, told by `UCataclysmSkillTemplate::NoteBlowTaken` with the striker
	 * and whether its blow was melee). Above nought, a MELEE blow from a LIVING HOSTILE striker is answered with one hit
	 * on that striker at that share of what the swing would land for now (`ChargedDamagePercent(SecondsOfHoldSoFar())`),
	 * and THE HOLD GOES ON. Damage over time and ranged blows cut nothing, as Burning Wrath refuses them. A CUT NEVER
	 * ANSWERS A CUT (`bCuttingAMeleeAttacker`): a blow taken while a cut is being struck cuts nothing. Each melee blow is
	 * answered, so one enemy striking twice is cut twice, and a blow that staggers is cut before the stagger breaks the
	 * hold, the order the code already runs (judgements of the proposal). Path of Exile's Molten Shell and Diablo 3's
	 * Mantra of Retribution answer blows taken; answering from a held swing's gathered figure is this game's own. No
	 * gameplay attribute.
	 */
	static const TCHAR* HoldCutsMeleeAttackersPercentStat;

	/** What `HoldCutsMeleeAttackersPercentStat` comes to for this skill: nought with no row, never below. */
	float CutsMeleeAttackersPercentWithRows() const;

	/** How many melee attackers this hold has cut, and the percent of the last cut. Read by tests. */
	int32 MeleeAttackersCut = 0;
	float LastCutPercent = 0.0f;

	/**
	 * `hold_walk_speed_percent`: "You can walk at 30% speed while holding Backswing, but a full hold takes 3 seconds"
	 * (Backswing's skill enchantment, DEM-GS-H-2, accepted by the coordinating session 2026-12-21). The second half of the
	 * sentence is a row of `shape_charge_time`, one second more, so the same time held is worth less. Flat, a percentage of
	 * the walking speed, asked with the skill's tags; rows ADD, up to 100. Above nought, the movement gate lets the holder
	 * walk (`HoldStopsWalking`), and `ACataclysmPlayerCharacter` walks at this share of its speed IN PLACE OF the 70% a
	 * skill in use leaves (`SkillUseMovementSpeedShare`), not multiplied with it. FOR AS LONG AS THE SWING IS HELD, so a
	 * movement skill's press, which ends the slow of a use, does not end it. What removes the slow of a use removes this
	 * one too ("your movement speed cannot be reduced"); an immunity to Slow removes neither. The swing goes from where its
	 * user stands when it is let go, and walking does not break the hold (judgements of the proposal and of the building
	 * session). Path of Exile 2's Perfect Strike is charged while moving, with 70% less movement speed. No gameplay
	 * attribute.
	 */
	static const TCHAR* HoldWalkSpeedPercentStat;

	/** What `HoldWalkSpeedPercentStat` comes to for this skill: nought with no row, never above 100. */
	float WalksWhileHoldingPercent() const;

	/** The same for the swing this character is holding: nought with none held, or none that lets its user walk. */
	static float HeldWalkPercentOn(const AActor* Who);

	/** How many swings have landed this activation. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 SwingsMade = 0;

	/**
	 * HOW MANY SWINGS A SPIN MAKES AFTER ITS FIRST, ITS FINAL HIT LEFT OUT: one every `SpinInterval` up to and including
	 * the one due at `Duration`, so `Duration / SpinInterval` rounded down. Six for the three spinning Ultimates' 3 s at
	 * 0.5 s for a character swinging at its weapon's own rate, so their cast is seven swings and a final hit where the
	 * row states one. Nought for a strike that does not spin. Issue #3019: Pyroclasm's, Annihilator's and Bladestorm's
	 * the row's damage a swing is written for those seven, and the count must not depend on which of two timers due
	 * together runs first.
	 *
	 * MORE ATTACK SPEED, MORE SWINGS, since 2026-12-14 (attack speed's intervals, ruled 2026-12-13 and 2026-12-14): the
	 * same length, so a character swinging half again as fast makes nine repeats rather than six and deals more in
	 * total. Before a spin starts this answers the stated interval's count.
	 */
	int32 RepeatsInTheSpin() const;

	/**
	 * The seconds between this spin's swings: the row's `Interval` divided by
	 * `UCataclysmBasicAttack::AttackSpeedRatioFor`, never below `UCataclysmBasicAttack::FastestSwingSeconds`. Set
	 * once as the spin starts; nought before the first. Read by tests.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float SpinInterval = 0.0f;

	/** How many of those swings this spin has made, its first swing and its final hit left out. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 SpinRepeatsMade = 0;

	/**
	 * How many enemies this use's final hit struck that its own reach did not find, by
	 * `StrikeFinalHitReachesStruckMetresStat`. Nought before the final hit and with no row. Read by tests.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 FinalHitReachedBeyondItsReach = 0;

	/** Each enemy a swing of this use landed on before its final hit, for `StrikeFinalHitReachesStruckMetresStat`. */
	TSet<TWeakObjectPtr<AActor>> StruckThisSpin;

	/** How wide a blow at one enemy struck in its turn is drawn, for a skill with no effects of its own: 1.5 m. */
	static constexpr float OneInTurnDrawnCm = 150.0f;

	/** How often this use has struck each enemy, for `FCataclysmSkillShapeParams::bStrikesOneInTurn`. */
	TMap<TWeakObjectPtr<AActor>, int32> TimesStruckInTurn;

	/**
	 * Whether no wall stands between `From` and `Enemy`, at the enemy's own height, because a trap lies on the floor. `Device`
	 * and `User` are no wall. Asked before a device casts a skill that strikes one enemy in turn, and at each of its strikes.
	 */
	static bool NoWallHides(const AActor* Enemy, const FVector& From, const AActor* Device, const AActor* User);

	/** Whose turn it is among `Found`, nearest first: the one struck the fewest times that no wall hides from `From`. */
	AActor* WhoseTurnItIs(const TArray<AActor*>& Found, const FVector& From) const;

	/** True while this use's final hit is being swung (`Finish`). */
	bool bSwingingTheFinalHit = false;

	/** What the eruption dealt, in total. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float Erupted = 0.0f;

	/** Blows landed on the caster during this wind-up. `HitTaken`. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 BlowsTakenWhileHolding = 0;

	/** What the released swing landed for, as a percent. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float ReleasedAtPercent = 0.0f;

private:
	void Repeat();
	void Finish();

	/**
	 * For a row of `StrikeTearsOutOfPinnedPercentStat`: strike every enemy within `TearsOutWithinCm` of `Pinned`, which stood
	 * at `StoodAt` as the swing struck it, for `Percent` of weapon damage, and end its pin. Nothing if the blow was evaded.
	 */
	void TearTheWeaponOutOf(AActor* Pinned, const FVector& StoodAt, float Percent);

	/** The enemies already pinned when a swing of this use struck them, for `LeavesThePinOff`. Emptied by each use. */
	TArray<TWeakObjectPtr<const AActor>> FoundPinnedThisUse;

	/** The enemies the last swing found on the floor, for `StrikeMoreToTheDownedPercentStat`. Emptied by each swing. */
	TArray<TWeakObjectPtr<const AActor>> FoundDownThisSwing;

	/** For the rows of `StrikeWoundBurstsPercentStat`: leave in `Wounded` the wound a blow at `PercentThisBlow` leaves. */
	void LeaveAWoundIn(AActor* Wounded, float PercentThisBlow, const FCataclysmHitDelivery& Delivery) const;

	/** For a row of `StrikeMovesNecrosisMetresStat`: what a lash that landed on `Struck` does with the Necrosis it carried. */
	void TearTheNecrosisOutOf(AActor* Struck, bool bCritical);

	/** The nearest enemy of the swing being made, when it carries the user's Necrosis, and where it stood. For that row. */
	TWeakObjectPtr<AActor> CarriesNecrosisToTear;
	FVector CarriedNecrosisAt = FVector::ZeroVector;

	/** The middle of each patch of ground this skill of the user's has left within the row's metres of `Apex`, nearest first. */
	TArray<FVector> MiddlesOfOwnGroundNear(const FVector& Apex) const;

	/** For a row of `StrikeCarriesYouToLastStrikerMetresStat`: go to the enemy that last hit the user, and note it (`WentTo`). */
	void GoToTheLastStriker();

	/** Freefall: go to the nearest enemy when none is in this strike's reach, and note it (`WentTo`). See `UCataclysmFreefall`. */
	void GoToTheNearestEnemy();

	/** The user within this strike's reach of `Enemy` and facing it, moved beside it if need be; false when it cannot be. */
	bool StandWithinReachOf(AActor* Enemy);

	/** For a row of `CashInDealtToStruckPercentStat`: strike the nearest living enemy of `Landed` for its share of the cash-in. */
	void DealTheCashInToTheStruck(const TArray<AActor*>& Landed);

	/**
	 * What the cash-in took leaves each it took it from (`FireTaken`), toward the enemy struck; or runs from each of the others into that one
	 * (`FireLeaps`) when a share of it was dealt there. The nearest `StruckAtOnce` of them.
	 */
	void DrawTheCashIn(const TArray<AActor*>& Landed, const FVector& Around) const;

	/** Start this use's ring (`StrikeRollsOutAsARingStat`) where it is cast, and its timer. */
	void BeginTheRing();

	/** One look of the ring: strike every enemy its edge has newly reached; end the use when it is out. */
	void TravelTheRing();

	/** Stop the ring's timer and forget what it struck. */
	void StopTheRing();

	/** Whether this use's ring is travelling. */
	bool bRingTravelling = false;

	/** Set while the ring's own blows are struck, so `SwingOnce` is not asked to start another. */
	bool bStrikingForTheRing = false;

	/** Where the ring is centred, when it began on the world's clock, and how far it goes after area of effect. */
	FVector RingCentre = FVector::ZeroVector;
	double RingBeganAtSeconds = 0.0;
	float RingFullReachCm = 0.0f;

	/** What the ring has struck this use: each enemy once. */
	TArray<TWeakObjectPtr<AActor>> RingStruck;

	FTimerHandle RingTimer;

	/** Start this use's hauls (`StrikeHaulsOneAtATimeSecondsStat`) of `Caught`, nearest the caster first, and the timer. */
	void BeginTheHauls(const TArray<AActor*>& Caught);

	/** One look of the hauls: strike each enemy whose turn has come; end the use after the last. */
	void HaulTheNext();

	/** Stop the hauls' timer and forget what was left to haul. */
	void StopTheHauls();

	/** Whether this use is hauling, and set while a haul's own blow is struck, so `SwingOnce` starts no other. */
	bool bHauling = false;
	bool bStrikingForTheHauls = false;

	/** The catch, nearest first, when the hauls began on the world's clock, their seconds, and how many are done. */
	TArray<TWeakObjectPtr<AActor>> HaulQueue;
	double HaulsBeganAtSeconds = 0.0;
	float HaulSeconds = 0.0f;
	int32 HaulsMade = 0;

	FTimerHandle HaulTimer;

	/** Start this use's bowls (`SlamOpensBowlsInALineStat`): `Count` of them, the first opened now. */
	void BeginTheBowls(int32 Count);

	/** Open the next bowl: its pit and its blow. End the use after the last. */
	void OpenTheNextBowl();

	/** Stop the bowls' timer and forget what they struck. The pits stay for their own time. */
	void StopTheBowls();

	/** Whether this use's bowls are still opening. */
	bool bBowlsOpening = false;

	/** How many bowls this use opens in all. */
	int32 BowlsToOpen = 0;

	/** Where the bowls' line begins, and the way along the floor it runs. */
	FVector BowlsFrom = FVector::ZeroVector;
	FVector BowlsAhead = FVector::ForwardVector;

	/** What this use's bowls have struck: each enemy once, unless the skill can shotgun. */
	TArray<TWeakObjectPtr<AActor>> BowlsStruck;

	FTimerHandle BowlTimer;

	/** Start this use's wave (`StrikeWaveMetresStat`) once the swing has struck `SwingStruck`, and its timer. */
	void BeginTheWave(const FVector& Apex, const FVector& Facing, float SwingPercent,
					  const TArray<AActor*>& SwingStruck);

	/** The same for any blow that travels outward: a wave, or a ring that rolls out (`StrikeRollsOutAsARingStat`). */
	void DrawAWave(const FVector& Apex, const FVector& Facing, float ToCm, float Seconds, bool bAllRound) const;

	/** One look of the wave numbered `Id`: strike every enemy its edge has newly reached; end a use that waits for it when it is out. */
	void TravelTheWave(int32 Id);

	/** Stop the waves the running use waits for and forget what they struck. One whose use is over goes on. */
	void StopTheWave();

	/** Whether a wave travels that the running use waits for: a creature's, or one started in the user's name. */
	bool AWaveKeepsTheUse() const;

	/** A wave on its way. Each use's is its own, and a later use changes nothing about it (2026-12-30). */
	struct FWaveOut
	{
		int32 Id = 0;
		/** What the use that sent it held for its blows (`FCataclysmUseFigures`). */
		FCataclysmUseFigures Figures;
		/** Whether its use stays open until it is out: every use but a player's own. */
		bool bItsUseWaits = false;
		/** Where the wave starts and faces, when it began, from and to how far, and the percent it strikes for. */
		FVector Apex = FVector::ZeroVector;
		FVector Facing = FVector::ForwardVector;
		double BeganAtSeconds = 0.0;
		float FromCm = 0.0f;
		float ToCm = 0.0f;
		float ArcDegrees = 0.0f;
		float Percent = 0.0f;
		/** What it may not strike: what its swing struck, and each enemy it has struck itself. */
		TArray<TWeakObjectPtr<AActor>> Struck;
		FTimerHandle Timer;
	};

	/** The waves on their way, and how many this skill has ever sent, which numbers them. */
	TArray<FWaveOut> WavesOut;
	int32 WavesSent = 0;

	/**
	 * The creature that deals this swing for its user, and its target, when `DealtByMinionCm` finds one; false
	 * otherwise. See `StrikeDealtByMinionMetresStat`.
	 */
	bool FindTheMinionThatDealsIt(AActor*& Minion, AActor*& Target) const;

	/**
	 * When a returning throw finishes: set off the thrower's minions on the path it flew, then order the command strike
	 * on the first enemy it landed on. See `StrikeThrownReturnsStat`.
	 */
	void FinishTheReturningThrow(ACataclysmProjectile* Shot);

	/** Soul Lash's move: the user toward the farthest of `Landed`, `PulledShortOfCm` short. See `StrikePullsYouToFarthestStat`. */
	void PullTheUserToTheFarthestOf(const TArray<AActor*>& Landed);

	/**
	 * The drag of a row stating `PullsToFarthest=1` (the Void Whip's Crack Together, 2026-12-21): every living enemy of
	 * `Landed` but the farthest from the swing is pulled to where that one stood, by `StoodAt`, which holds each
	 * enemy's place BEFORE the blow, so a farthest enemy the blow killed still says where the others go. The nearest to
	 * that place goes first, so none is stopped by the body of one that has yet to go the same way. A pull like any
	 * other (`UCataclysmSkillEffects::ApplyPullFrom`): a boss is drawn, and one immune to being moved is not.
	 * @return how many moved
	 */
	int32 DragToTheFarthestOf(const TArray<AActor*>& Landed, const TMap<AActor*, FVector>& StoodAt);

	/** Pyroclasm's move: the user `Cm` toward the nearest enemy within `CarriedTowardReachCm`. See `StrikeTurnsCarryYouMetresStat`. */
	void CarryTheUserTowardTheNearest(float Cm);

	/** Bladestorm's blade: one, at the nearest enemy beyond reach within `Cm`, for `Percent`. See `StrikeThrowsBeyondReachMetresStat`. */
	void ThrowABladeBeyondReach(float Cm, float Percent);

	/**
	 * Throw this swing instead of swinging it, for a strike `ThrownReachCm` reaches. See `StrikeThrownMetresStat`.
	 * The thrown object carries this skill, so each enemy it touches is struck and held as the swing would strike and
	 * hold it. Returns nothing: what it strikes, it strikes in flight.
	 *
	 * @param DamagePercent the swing's own figure when the caller gave one (a charged release, a spin's last hit);
	 *                      below nought for the strike's own scaled figure
	 */
	void ThrowTheBlow(float DamagePercent);

	/** World time, in seconds, until which this skill's thrown weapon is lodged. See `StrikeThrownLodgesSecondsStat`. */
	double LodgedUntilSeconds = 0.0;

	/**
	 * Told when a throw that lodges has finished: the weapon is drawn in the last enemy it struck, for what is left of
	 * the wait. Nothing when it struck nobody.
	 */
	void LodgeWhereItStopped(ACataclysmProjectile* Shot);

	/**
	 * Told when a throw that drops its weapon has finished: the weapon is put down beside the last enemy it struck, on
	 * the thrower's side, or where it stopped. See `StrikeThrownDropsTheWeaponStat`.
	 */
	void DropWhereItStopped(ACataclysmProjectile* Shot);

	/**
	 * Draw the swing back and wait.
	 *
	 * NO BLOW IS SCHEDULED HERE. Every other Strike hands its blow to
	 * `WhenTheSwingConnects` and is done with it; a held swing has no idea yet
	 * when it lands, because that is the player's decision.
	 */
	void BeginTheHold();

	/**
	 * The swing is no longer drawn back, whichever way that came about: its timer is cleared and its user's walking speed
	 * is worked out again, which a row may have changed for the hold (`HoldWalkSpeedPercentStat`).
	 */
	void StopHolding();

	/** Work the user's walking speed out again, for a hold that began or ended. Only a player has one that asks. */
	void RefreshTheWalkForTheHold() const;

	/** How long the swing has been drawn back, in seconds. */
	float SecondsOfHoldSoFar() const;

	/** True between `BeginTheHold` and whatever ends the hold. */
	bool bHolding = false;

	/** What shows on the user and its weapon while the swing is held back, as full as the hold is, and what tells it that. */
	TArray<TWeakObjectPtr<UObject>> HoldLooks;

	/** What a spin shows for as long as it turns (Whirlwind of Steel's bladed lash), which way that pointed as it began, and when. */
	TArray<TWeakObjectPtr<UObject>> SpinLooks;
	TOptional<float> SpinBeganAtYaw;
	double SpinBeganAt = 0.0;
	/** And where it turns when it is not round the user: left standing, or a device's. */
	TOptional<FVector> SpinStandsAt;
	virtual FVector WhereItReachesOutFrom(const FVector& User) const override { return SpinStandsAt.Get(User); }
	/** Set while one turn of it is drawn: how far round its rut begins, as a share of a turn, so that no two lie on one another. */
	TOptional<float> RutBegins;
	/** The seconds between two swings of this spin, asked of the user now. */
	float SecondsOfOneTurn() const;
	void ShowTheSpin();
	FTimerHandle HoldLooksTimer;
	void ShowHowFullTheHoldIs() const;

	/** When the body begins to fall into the blow of a hold that runs its whole length, so that both meet. */
	FTimerHandle BodyFallsTimer;

	/** A figure of damage as a share of the way from the least a held swing lands for to the most, from 0 to 1. */
	float ShareOfTheHold(float Percent) const;

	/** The same for one that spends all Fervour: how far this much has brought it from its least damage to its most. */
	float ShareOfTheStrongestByFervour(float Fervour) const;

public:
	virtual float SecondsItsWeaponHeats() const override;
	virtual float HowFullItsBlowIs() const override;

protected:

	/** True while a cut `HoldCutsMeleeAttackersPercentStat` gives is struck, so a blow it brings back cuts nothing. */
	bool bCuttingAMeleeAttacker = false;

	/**
	 * World time when the swing was drawn back.
	 *
	 * ONLY AN EARLY RELEASE READS IT. A hold that runs its full length is
	 * released by `HoldTimer`, which fires at exactly `ChargeTime`, so that path
	 * never consults the clock and the two cannot disagree.
	 */
	float HoldBeganAtSeconds = 0.0f;

	/** When the hold lets go by itself. `ChargeTime`. */
	FTimerHandle HoldTimer;

	/**
	 * Whether the key has come up since the sword went in.
	 *
	 * FALSE UNTIL `InputReleased` ARRIVES. See `InputPressed` above: without it,
	 * holding the Special key plants and erupts inside two frames.
	 */
	bool bKeyReleasedSincePlanting = false;

	FTimerHandle RepeatTimer;
	FTimerHandle FinishTimer;

	/**
	 * When the sword comes back by itself. `GroundDuration`.
	 *
	 * THE SAME TEN AS THE BURNING GROUND, AND THE ROW STATES ONE TEN. "It burns
	 * everything within 4 meters ... pull it free within 10 seconds" is one
	 * sentence about one object: the sword stands as long as the fire around it
	 * burns. A second parameter would let the two drift apart.
	 */
	FTimerHandle WindowTimer;
};

/**
 * Sends something out from the caster toward where they are aiming.
 *
 * TWO BEHAVIOURS, TOLD APART BY PIERCE, and that is written down rather than
 * inferred at the call site. A projectile that pierces travels along a line and
 * hits what it passes -- Emberhurl "through a group of enemies in a line",
 * Infernal Lance "piercing every enemy in a 12 meter line". One that does not
 * lands at the aim point and hits in a radius there -- Blood Pyre "ignites on
 * impact, dealing damage in a 3 meter radius".
 *
 * A SPEED FIRES A REAL ACTOR THAT OCCUPIES SPACE. `ACataclysmProjectile` moves
 * in steps, sweeps the capsule between where it was and where it now is, and
 * stops or passes through according to Pierce. Before issue #164 a Speed was
 * turned into a delay: the whole hit was resolved after `Range/Speed` seconds
 * using positions at that moment, so nothing occupied the space in between, an
 * enemy could cross the path untouched, and a wall stopped nothing.
 *
 * A SPEED OF ZERO IS STILL A BEAM, resolved at once by Land without any actor.
 * Infernal Lance is written that way and its description says it arrives
 * immediately. Aiming at your own feet resolves the same way, because there is
 * no path to fly along.
 */
UCLASS()
class CATACLYSM_API UCataclysmProjectileSkill : public UCataclysmSkillTemplate
{
	GENERATED_BODY()

public:
	virtual void TellWhatRuns(FCataclysmWhatRuns& Runs) const override;

	virtual ECataclysmSkillShape Shape() const override { return ECataclysmSkillShape::Projectile; }

	/** One that pierces strikes a line and not an area. One that does not lands where it was aimed. */
	virtual bool StrikesAnArea() const override { return Super::StrikesAnArea() && PierceWithRows() <= 0; }

	/** What a shot a row lobs lands on is an area (Bolas). See the base. */
	virtual bool RadiusIsAnAreaWithoutItsTag() const override;
	virtual bool AimsItsArea() const override { return true; }

	/**
	 * A SHOT WITH NO SPEED PULLS TOWARD THE POINT IT SEIZED AROUND: `Destination`, the aim clamped to the range and
	 * fixed at the press, which `Land` takes its targets around. Grasping Dead's row, "drags every enemy it seizes to
	 * the centre". Ruled 2026-12-05. A shot with a speed keeps the base's choice.
	 */
	virtual FVector PullTowardAimPoint() const override;

	/**
	 * EVERY ENEMY, once this use has pulled at the start of its delay (`PullsAtDelayStart=1`, the Void Warhammer's Fallen
	 * Moon, 2026-12-21): the row's one Pull has been made, so the landing lays its other verbs and pulls nobody. An enemy
	 * that walked in during the delay is struck and knocked down where it stands.
	 */
	virtual bool StaysWhereARowPutIt(const AActor* Target) const override { return bPulledAtDelayStart; }

	/** How many enemies the last use's `PullsAtDelayStart` moved. Read by tests. */
	int32 PulledAtDelayStart = 0;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
								 const FGameplayAbilityActorInfo* ActorInfo,
								 const FGameplayAbilityActivationInfo ActivationInfo,
								 const FGameplayEventData* TriggerEventData) override;

	/**
	 * Stops a rack that is still being emptied, however the skill ended. Ruled
	 * 2026-10-08. A shot already in the air is its own actor and is not touched.
	 *
	 * PUBLIC BECAUSE THE BASE IS, as `UCataclysmSkillTemplate::EndAbility` says.
	 */
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
							const FGameplayAbilityActorInfo* ActorInfo,
							const FGameplayAbilityActivationInfo ActivationInfo,
							bool bReplicateEndAbility, bool bWasCancelled) override;

	/**
	 * A projectile skill is cut short by a hit while its throw has not left the
	 * hand and while a rack is being emptied, AND NOT ONCE ITS ONE SHOT IS IN THE
	 * AIR. Ruled 2026-10-08, the last clause a judgement of the writing session.
	 *
	 * A use that waits for its shot (a creature's, one started in the user's name, and a player's whose own text makes it
	 * wait: `WaitsForWhatItThrew`) stays active until that shot finishes; it has nothing more to do itself. The ruling
	 * keeps "a projectile in flight", so there is nothing a hit could take from it, and ending it would only change what
	 * its end is called.
	 *
	 * A PLAYER'S OWN USE AND THE BASIC ATTACK'S ARE OVER BY THEN (`UseEndsAsItsShotsLeave`), so a hit meets either no use
	 * or the next wind-up, which it cuts short whatever is still in the air or still erupts.
	 */
	virtual bool CanBeInterruptedByAHit() const override;

	/**
	 * Whether this use ends as its last shot leaves the hand, and not when that shot has finished its flight. TRUE FOR
	 * EVERY SKILL A PLAYER USES THEMSELVES, AND FOR THE BASIC ATTACK. The owner, 2026-12-30, of the Demonic Axe's Carom:
	 * "it felt like I wasn't allowed to throw it again until it returned to me. Which kinda defeats the point", and "all of
	 * them should be able to be used again, it should just be based on the character animation time for the swing effect
	 * I think? Otherwise, increasing attack speed does nothing if it's blocked on the full animation of whatever ability."
	 * So a skill can be used again when its own swing is over, its cooldown has passed and its cost can be paid, and
	 * nothing it has sent out keeps it waiting. Until then this was true of the basic attack alone (the coordinating
	 * session's ruling of 2026-12-21, "For the basic attack only ...", which the owner's replaces), and of a shot that
	 * hangs before it bursts, which `Release` still asks of the shot (`HangsBeforeItBurstsSecondsStat`, 2026-12-23).
	 *
	 * WHY. An ability cannot begin again while its last use is active. A thrown axe that bounces and comes back is in the
	 * air for longer than its swing, so a held key threw the next one when the first was back, and attack speed bought
	 * nothing.
	 *
	 * WHAT THE SHOT STILL DOES AND LEAVES IS DONE AND LEFT ALL THE SAME, AS PART OF THE USE THAT FIRED IT: its damage and
	 * bounces, its splits, the ground, the eruptions, the buried weapon, the lances of the minions it detonates.
	 * `OnProjectileFinished` hears it and says nothing about the use that runs by then, and the skill answers the shot
	 * with that earlier use's figures (`FCataclysmAsAnEarlierUse`, `ACataclysmProjectile::FiguresOfItsUse`).
	 *
	 * NOT FOR A USE STARTED IN THE USER'S NAME (`bFreeRepeat`): a trap's, a gadget's, a copy's, an afterimage's, a
	 * Stalker's. Each is an ability of its own, granted for one use and removed as that use ends
	 * (`UCataclysmTriggeredSkill`), so ending it at the release would lose what its shot leaves, and no swing ever waits
	 * for it. NOR FOR A CREATURE'S OR A MINION'S SKILL (`IsAPlayersOwnUse`), which are as they were. NOR FOR A SKILL WHOSE
	 * OWN TEXT MAKES IT WAIT (`WaitsForWhatItThrew`).
	 */
	bool UseEndsAsItsShotsLeave() const;

	/**
	 * Whether this skill's own text makes its use wait for the shot, so `UseEndsAsItsShotsLeave` is false for it. Read off
	 * the row and the player's worn rows each time it is asked:
	 * - "Casting Wraith Knife again while it is out takes you to the knife" (`RecastGoesToIt`): the second press has a
	 *   meaning while the knife flies.
	 * - "Your Soul Lance stays in the ground where it stops for 6 seconds; using Soul Lance again pulls it back to you"
	 *   (`StaysSeconds`): the lance stands and is called back.
	 * - Emberhurl carrying its thrower (`CarriesYouWithRows`): the character travels with it, as on a charge, until it
	 *   arrives.
	 * - "Hurl your greatsword ... embedding itself in the ground ... Recall the sword after 5 seconds"
	 *   (`DisarmsUntilRecalled`, Sundering Throw): the sword is out of the hand from the throw.
	 * A rack while it throws, a cast that waits its delay and a standing Axis never reach the question: they end or stay
	 * before any shot of theirs has left. The owner's rule of 2026-12-30; the list is the building session's reading of
	 * each text.
	 */
	bool WaitsForWhatItThrew() const;

	/**
	 * The shot this skill fired last that is still in flight, whether or not its use still runs; null with none. By the
	 * number of the use that fired it, and among one use's shots the one the use waits for when there is one. Asked by
	 * the recall of War's thrown axe (`UCataclysmStrikeSkill::ThrownAxeInFlight`).
	 */
	ACataclysmProjectile* ThrownLastAndStillOut() const;

	/**
	 * Whether this skill is neither running nor inside the time of its own last swing: a later throw of it is not being
	 * made, so a weapon of an earlier throw that comes back may be caught (`OnProjectileFinished`).
	 */
	bool NoThrowOfItsOwnIsBeingMade() const;

	/**
	 * Resolve the hit as a beam, with no actor and no flight.
	 *
	 * ONLY FOR A SPEED OF ZERO now, and for a throw with nowhere to go. A skill
	 * with a real speed fires an ACataclysmProjectile instead, and that actor
	 * does its own hitting as it travels.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	int32 Land();

	/**
	 * Two stats by which a worn row changes this skill's shape numbers. Ruled 2026-10-07. Neither has a gameplay
	 * attribute; both are in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`. Each is asked with this skill's
	 * tags, so a row's Required Tags decide which projectile skills it reaches.
	 *
	 * `projectile_bounces` is "Projectiles ricochet 1-4 times": a whole number added to the bounces the skill
	 * states. `projectile_pierce_all` is "Spells pierce through all enemies in their path": a flag, above nought
	 * is yes, and the skill then pierces `PierceAllCount` enemies if it states fewer.
	 */
	static const TCHAR* ProjectileBouncesStat;
	static const TCHAR* ProjectilePierceAllStat;

	/**
	 * What "all enemies" is as a pierce count: the 99 that each designed piercing skill states (`Pierce=99` on
	 * Emberhurl and Skewer). A number and not a flag, because `ACataclysmProjectile` counts pierces down.
	 */
	static constexpr int32 PierceAllCount = 99;

	/**
	 * The bounces this skill states plus what the user's rows add, rounded to a whole number. The stated number
	 * alone for a user with no row, and for a skill no character holds.
	 */
	int32 BouncesWithRows() const;

	/**
	 * The pierce this skill states, or `PierceAllCount` when a row of the user's says this skill pierces all and
	 * it states fewer. The stated number alone for a user with no row, and for a skill no character holds.
	 */
	int32 PierceWithRows() const;

	/**
	 * The stat by which a worn row adds projectiles to one use of this skill. Ruled 2026-10-12 under the owner's
	 * delegation, for "Skills get +1-4 to projectile count". No gameplay attribute; it is in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`. Asked with this skill's tags, as `projectile_bounces` is,
	 * so a row's Required Tags decide which projectile skills it reaches.
	 *
	 * A FAN, CENTRED ON THE AIM. The projectiles of one use leave from the same place and fly
	 * `FanDegreesBetweenProjectiles` apart, as many to one side of the aim as to the other. With an even number in
	 * the air none flies along the aim itself; with an odd number the middle one does.
	 *
	 * EACH IS A WHOLE PROJECTILE OF THIS SKILL: the skill's own damage, pierce, bounces, return and burn, and its
	 * own count of landed contacts for `projectile_later_hit_damage`. When each finishes it leaves the ground, the
	 * buried weapon and the spread curses a lone one leaves.
	 *
	 * ONE ENEMY IS LANDED ON BY AT MOST ONE PROJECTILE OF ONE USE. See `ACataclysmProjectile::JoinsAUse`.
	 *
	 * NOT FOR A SKILL THAT THROWS REPEATEDLY, whose count is its own, AND NOT FOR ONE THAT STATES NO SPEED, which is
	 * a beam and puts nothing in the air. `ProjectilesOfOneUse` answers one for both.
	 *
	 * THE USE IS STILL ONE USE: one cost, one cooldown, one announcement. A use that waits for its shots ends when the
	 * last of them has finished, and until then a hit does not cut it short, as with one shot in the air. A PLAYER'S OWN
	 * AND THE BASIC ATTACK'S END AS THEY LEAVE THE HAND: see `UseEndsAsItsShotsLeave`.
	 */
	static const TCHAR* ProjectileCountStat;

	/** The degrees between two neighbouring projectiles of one use. Ruled 2026-10-12. */
	static constexpr float FanDegreesBetweenProjectiles = 10.0f;

	/**
	 * The stat by which a worn row makes each projectile of this skill split, at the first enemy it does not pass through,
	 * into this many: Skirmish's skill enchantment (WAR-SW-S-7, ruled 2026-12-09), "Your Skirmish splits on its first hit
	 * into 2-3 swords that fly on in a 40 degree spread". Flat, asked with this skill's tags, rounded to a whole number as
	 * `projectile_bounces` is. No gameplay attribute; it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 *
	 * EACH SWORD IS FIRED BY `FireOneOfTheUse`, AS EVERY PROJECTILE OF A USE IS, so it carries what any of the use's
	 * projectiles carries: the skill's tags, ailment, burn and named effects, the glances and pierce rows give, and what a
	 * finished shot leaves (`FinishOneShot`). The owner's rule of 2026-12-05: an effect a row gives a skill reaches every
	 * instance a use creates. IT FLIES ON FROM WHERE ITS PARENT STOPPED, `SplitSpreadDegrees` across, centred on the
	 * parent's way, for what is left of the parent's range (judgement B); deals what the parent dealt (judgement D); never
	 * strikes what the parent struck, even with `can_shotgun` (judgement C); never splits again; and does not return
	 * (judgement A). The parent itself neither glances on nor returns. A beam and a scattered rack put nothing in the air
	 * and do not split.
	 */
	static const TCHAR* ProjectileSplitCountStat;

	/** The whole spread the swords of one split fly across, from the sentence: "a 40 degree spread". */
	static constexpr float SplitSpreadDegrees = 40.0f;

	/** What `ProjectileSplitCountStat` holds for this skill, rounded and never below nought. Nought with no row. */
	int32 SplitsWithRows() const;

	/**
	 * `projectile_splinters_at_end` and `projectile_splinter_damage`: Marrow Lance's skill enchantment (DTH-STF-H-3,
	 * accepted by the coordinating session 2026-12-14), "Your Marrow Lance splinters where it ends into 5 shards in a
	 * fan, each dealing 40% of its damage". The first is how many shards (flat, rounded); the second the percent of the
	 * shot's damage each deals (flat, 100 with no row). Both asked with the skill's tags. THE SHARDS ARE A SPLIT'S
	 * (`FireTheSplit`): they fly from where the shot ended, `SplitSpreadDegrees` across, centred on its way, so five fly
	 * at -20, -10, 0, +10 and +20 degrees; carry the skill's ailment and its pierce; never strike what the shot struck;
	 * never splinter again; and detonate none of the caster's minions (the coordinating session's ruling). They fly what
	 * was left of the shot's range, but never less than `SplinterFlightCm`. No gameplay attribute.
	 */
	static const TCHAR* ProjectileSplintersAtEndStat;
	static const TCHAR* ProjectileSplinterDamageStat;

	/**
	 * `projectile_seeks_unsplintered`, 1 or absent: "Null Bolt turns toward the nearest enemy ahead of it that carries no Void
	 * Splinter" (VOI-WND-H-1, approved by the owner 2026-12-23). One it can still reach, and again after every enemy it passes
	 * through. See `ACataclysmProjectile::bSeeksUnsplintered`. No gameplay attribute.
	 */
	static const TCHAR* ProjectileSeeksUnsplinteredStat;

	/**
	 * `projectile_flies_on_after_a_kill_metres`: "A shard that kills an enemy flies on to the nearest enemy within 6 meters"
	 * (VOI-STF-S-2, approved by the owner 2026-12-23). Again after every kill, and never to one it has struck. See
	 * `ACataclysmProjectile::FliesOnAfterAKillCm`. No gameplay attribute.
	 */
	static const TCHAR* ProjectileFliesOnAfterAKillMetresStat;

	/**
	 * The least distance a shard flies, in centimetres. A JUDGEMENT (2026-12-14), not a figure the row states: a lance
	 * that reached its range has none left to give its shards, and the row's "fan" needs some length to be one. Five
	 * metres, a third of Marrow Lance's fourteen-metre range, rounded.
	 */
	static constexpr float SplinterFlightCm = 500.0f;

	/** What `ProjectileSplintersAtEndStat` holds for this skill, rounded and never below nought. Nought with no row. */
	int32 SplintersWithRows() const;

	/** What `ProjectileSplinterDamageStat` holds for this skill, never below nought. 100 with no row. */
	float SplinterDamageWithRows() const;

	/**
	 * `projectile_arcs_on_to` and `projectile_arcs_on_metres`: Compel's skill enchantment (DEM-STF-H-2, accepted by the
	 * coordinating session 2026-12-21), "Compel's lance arcs on to 2-3 more enemies within 6 meters, and your minions split
	 * their strike between all of them". How many more (flat, rounded) and how far each arc reaches (flat, metres). Both
	 * asked with the skill's tags; rows ADD; either at nought gives no arc. No gameplay attribute.
	 *
	 * FOR A USE THAT PUTS NOTHING IN THE AIR (`Land`), which Compel's is. FROM THE FIRST ENEMY IT STRUCK TO THE NEAREST ONE
	 * IT HAS NOT, and from that one to the next (`EnemiesItArcsOnTo`). They are struck with the first, in one attack, at the
	 * skill's full damage and with what it lays, so what counts the enemies struck together counts them. AN ORDER THE ROW
	 * GIVES (`CommandStrike=1`) IS THEN DEALT OUT among every enemy the lance struck (`OrderEveryCommandedStrikeAmong`).
	 * The arcs detonate nothing. With nobody where the lance lands nothing arcs and nobody is ordered.
	 */
	static const TCHAR* ProjectileArcsOnToStat;
	static const TCHAR* ProjectileArcsOnMetresStat;

	/** What `ProjectileArcsOnToStat` holds for this skill, rounded and never below nought. Nought with no row. */
	int32 ArcsOnToWithRows() const;

	/** What `ProjectileArcsOnMetresStat` holds for this skill, in centimetres, never below nought. */
	float ArcsOnCmWithRows() const;

	/** Whether a lance of this skill arcs on: both rows held, and not a skill held to one enemy a use (`one_enemy_per_use`). */
	bool ArcsOn() const;

	/**
	 * `detonated_minions_lance_metres`: Marrow Lance's second skill enchantment (DTH-STF-H-1, reworded, accepted by the
	 * coordinating session 2026-12-21), "Every minion your Marrow Lance detonates drives an 8 meter bone lance of its own at
	 * the nearest enemy no lance has struck; those lances detonate no more minions". Flat metres, asked with the skill's
	 * tags; rows ADD; nought with no row. No gameplay attribute. See `DriveALanceFromEachDetonated`.
	 */
	static const TCHAR* DetonatedMinionsLanceMetresStat;

	/** What `DetonatedMinionsLanceMetresStat` holds for this skill, in centimetres, never below nought. */
	float DetonatedMinionsLanceCm() const;

	/**
	 * `projectile_break_bounces` and `projectile_break_bounce_metres`: Nightshade's skill enchantment (DTH-FST-S-2,
	 * accepted by the coordinating session 2026-12-14), "Nightshade's vial bounces on from where it breaks 2-3 times, 4
	 * meters each toward the nearest enemy, breaking again each time". How many bounces (flat, rounded) and how far each
	 * may go (flat, metres). Both asked with the skill's tags; both nought with no row, and either at nought gives no
	 * bounce. What a bounce does is `ACataclysmProjectile::BreakBounces`'s. No gameplay attribute.
	 */
	static const TCHAR* ProjectileBreakBouncesStat;
	static const TCHAR* ProjectileBreakBounceMetresStat;

	/**
	 * `hangs_before_it_bursts_seconds`: how long a shot that bursts where it stops hangs there first (Dark Star, VOI-GS-S-2,
	 * approved by the owner 2026-12-23; `ACataclysmProjectile::HangsForSeconds`). What it draws meanwhile are
	 * `HoleDrawsWithinMetresStat` and `HoleDrawsMetresPerSecondStat`, as for a hole a strike leaves. THE USE ENDS AS THE SHOT
	 * LEAVES, whoever fired it but a use started in the user's name: Dark Star's cooldown is 1.9 seconds, and a use that
	 * waited 3 more would make the player wait longer for the next one, which the sentence does not say. So two can hang
	 * at once. Since 2026-12-30 that is every skill's rule for a player (`UseEndsAsItsShotsLeave`). No gameplay attribute.
	 */
	static const TCHAR* HangsBeforeItBurstsSecondsStat;

	/** What `ProjectileBreakBouncesStat` holds for this skill, rounded and never below nought. */
	int32 BreakBouncesWithRows() const;

	/** What `ProjectileBreakBounceMetresStat` holds for this skill, in centimetres, never below nought. */
	float BreakBounceCmWithRows() const;

	/**
	 * The three stats by which a worn row makes each projectile of a use circle the player instead of flying out:
	 * Skirmish's skill enchantment (WAR-SW-S-2, accepted by the coordinating session 2026-12-13), "Your Skirmish's sword
	 * circles you at 3 meters for 4 seconds instead of flying, striking each enemy it passes once every 0.5 seconds". The
	 * circle's radius in metres, how long it circles, and the seconds a turn takes; one strike per enemy per turn (Q1).
	 * ASKED WITH THE SKILL'S TAGS, so a row scoped to Skirmish's reaches Skirmish alone. ALL THREE ARE NEEDED: with any at
	 * nought the shot flies as it did. What a circling shot does is `ACataclysmProjectile::CirclesItsThrower`.
	 *
	 * THE FIRST OF A USE STARTS ON THE AIMED DIRECTION (Q2) AND THE REST ARE SPACED EVENLY ROUND THE CIRCLE (Q7), each a
	 * whole turn over their number further on. Only the use's own shots, fired by its release: a rack's and a split's
	 * shots do not circle, and a circling shot never splits.
	 */
	static const TCHAR* ProjectileOrbitMetresStat;
	static const TCHAR* ProjectileOrbitSecondsStat;
	static const TCHAR* ProjectileOrbitSecondsPerTurnStat;

	/** What `ProjectileOrbitMetresStat` holds for this skill, in centimetres. Nought with no row. */
	float OrbitCm() const;

	/** What `ProjectileOrbitSecondsStat` holds for this skill. Nought with no row. */
	float OrbitSeconds() const;

	/** What `ProjectileOrbitSecondsPerTurnStat` holds for this skill. Nought with no row. */
	float OrbitSecondsPerTurn() const;

	/** Whether all three orbit stats are above nought for this skill, so its shots circle. */
	bool Circles() const;

	/**
	 * The stats by which a worn row makes every shot of this skill skip along the ground instead of flying on or
	 * glancing: Thrown Axe's skill enchantment (WAR-AXE-S-4, accepted by the coordinating session 2026-12-13), "it lands
	 * 3 times, 4 metres apart, and each landing strikes every enemy within 2 metres with its 40% bleed chance". Flat:
	 * how many landings, the metres between them (the first that far from the thrower, Q1), and the metres each landing
	 * strikes round it. ASKED WITH THE SKILL'S TAGS. ALL THREE ARE NEEDED: with any at nought the shot flies as it did.
	 * No gameplay attribute; each is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`. What a skipping shot does is
	 * `ACataclysmProjectile::SkipsAlongTheGround`.
	 *
	 * ONLY THE USE'S OWN SHOTS, fired by its release, the fan's included, each along its own heading (Q5): a rack's and a
	 * split's shots do not skip. A shot that circles or a use loosed as a ring does not skip.
	 */
	static const TCHAR* ProjectileSkipsStat;
	static const TCHAR* ProjectileSkipMetresStat;
	static const TCHAR* ProjectileSkipRadiusMetresStat;

	/** What `ProjectileSkipsStat` holds for this skill, rounded down, never below nought. Nought with no row. */
	int32 SkipLandingsWithRows() const;

	/** What `ProjectileSkipMetresStat` holds for this skill, in centimetres. Nought with no row. */
	float SkipCm() const;

	/** What `ProjectileSkipRadiusMetresStat` holds for this skill, in centimetres. Nought with no row. */
	float SkipRadiusCm() const;

	/** Whether all three skip stats are above nought for this skill, so its shots skip. */
	bool Skips() const;

	/**
	 * The stat by which a worn row makes each projectile of this skill turn toward the nearest cursed enemy ahead of it,
	 * within this many metres and the range it has left: Malefice's skill enchantment (DEM-WND-H-6, ruled 2026-12-09),
	 * "Malefice seeks: it turns toward the nearest cursed enemy ahead of it within 20 meters that it can still reach".
	 * Flat, in metres, asked with this skill's tags, so a row scoped to the Demonic Wand's heavy slot reaches Malefice
	 * alone. No gameplay attribute; it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`. Given to every
	 * projectile of a use by `FireOneOfTheUse`; what a projectile does with it is `ACataclysmProjectile::TurnTowardWhatItSeeks`.
	 */
	static const TCHAR* ProjectileSeeksCursedMetresStat;

	/** What `ProjectileSeeksCursedMetresStat` holds for this skill, in centimetres, never below nought. Nought with no row. */
	float SeeksCursedWithRowsCm() const;

	/**
	 * The stat by which a worn row makes each shot of this skill strike only the farthest enemy within its range in a
	 * cone toward the aim, passing through the others: Gallows Chain's skill enchantment (DTH-WHP-S-7, ruled by the
	 * coordinating session 2026-12-12), "Your Gallows Chain hooks the farthest enemy within 14 meters instead of the
	 * first, passing over the others". Flat, 1 to grant, asked with this skill's tags. The 14 m is the skill's own
	 * range. No gameplay attribute; it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`. What the shot then
	 * does is `ACataclysmProjectile::StrikeOnly`.
	 */
	static const TCHAR* ProjectileHooksFurthestStat;

	/**
	 * `projectile_recast_goes_to_it`: "Casting Wraith Knife again while it is out takes you to the knife" (Wraith Knife's
	 * skill enchantment, DTH-DAG-S-2, accepted by the coordinating session 2026-12-14). Flat, 1 to grant, asked with the
	 * skill's tags. ONLY A USE THAT FIRED ONE PROJECTILE, which a row adding projectiles would make ambiguous. A press
	 * while that projectile flies (`InputPressed`) puts the thrower, unswept, at a free spot where the projectile is, at
	 * the thrower's own height (`UWorld::FindTeleportSpot`), and the projectile is caught there: its flight ends
	 * (`ACataclysmProjectile::StopWhereItIs`) and so does the use. WITH NO ROOM THERE, the press does nothing and the
	 * projectile flies on. RULED 2026-12-14 (R1): the press is free and starts no new cooldown; with the row not worn, or
	 * the projectile not out, a press behaves exactly as it did. No gameplay attribute.
	 */
	static const TCHAR* ProjectileRecastGoesToItStat;

	/** Whether a row gives this skill `ProjectileRecastGoesToItStat`. */
	bool RecastGoesToIt() const;

	/**
	 * `ground_sweeps_forward_metres`: "Your Suppressing Fire sweeps forward 8 metres over its 4 seconds" (Suppressing
	 * Fire's skill enchantment, WAR-XB-P-4, accepted by the coordinating session 2026-12-19). Flat, in metres, asked with
	 * the skill's tags. Above nought, the ground a shot that does not pierce leaves where it landed travels
	 * (`ACataclysmGroundZone::TravelAt`) along the ground, away from the user through the point it landed on, at this many
	 * metres divided by the seconds the patch lasts, so it covers this many metres in its life whatever lengthens it. It
	 * goes on facing the user's way when it landed at the user's feet. THROUGH WALLS, as every patch that travels does
	 * (ruled 2026-12-19). Persistent ground: each sweep strikes what stands in it then. No gameplay attribute.
	 */
	static const TCHAR* GroundSweepsForwardMetresStat;

	/** What `GroundSweepsForwardMetresStat` comes to for this skill, in centimetres: nought with no row. */
	float GroundSweepsForwardCm() const;

	/** The patch this use sent travelling, and its speed in centimetres a second. Read by tests. */
	TWeakObjectPtr<ACataclysmGroundZone> GroundSweptThisUse;
	float GroundSweepCmPerSecond = 0.0f;

	/** Put the thrower where this use's one projectile is and catch it. Whether the thrower moved. */
	bool GoToTheShot();

	/** Whether the last use's press took the thrower to its projectile. Read by tests. */
	bool bWentToTheShot = false;

	/**
	 * `projectile_stays_seconds`: "Your Soul Lance stays in the ground where it stops for 6 seconds; using Soul Lance
	 * again pulls it back to you, striking everything between" (Soul Lance's skill enchantment, DTH-SPR-S-1, accepted by
	 * the coordinating session 2026-12-14). Flat, in seconds, asked with the skill's tags. ONLY A USE THAT FIRED ONE
	 * PROJECTILE THAT DOES NOT RETURN. When it stops, the use does not end: the lance stands where it stopped for these
	 * seconds (`LeaveTheLanceAt`), drawn there by a marker (`ACataclysmRecallMarker`) holding the weapon
	 * (`UCataclysmLodgedWeapon`). A press in that time (`InputPressed`) flies a shot of the skill's own from where it
	 * stands to where the thrower is at the press (`RecallTheLance`), which strikes each enemy between once, and the use
	 * ends when it arrives. With no press, the lance goes and the use ends when the seconds are up. RULED 2026-12-14
	 * (R2): the recall is free and starts no new cooldown; a press after the seconds, or after a recall, is an ordinary
	 * throw. FERVOUR, accepted 2026-12-14: the recall pays Fervour for what it strikes as a throw does, counted as a
	 * throw of its own for the row's cap. The thrower is not left unarmed. No gameplay attribute.
	 */
	static const TCHAR* ProjectileStaysSecondsStat;

	/** What `ProjectileStaysSecondsStat` comes to for this skill, never below nought. */
	float StaysSeconds() const;

	/** Whether this use's lance stands where it stopped, waiting to be recalled. Read by tests. */
	bool bLanceStands = false;

	/** Where this use's lance stands. Read by tests. */
	FVector LanceStandsAt = FVector::ZeroVector;

	/** How many recalls this use made. Read by tests. */
	int32 Recalls = 0;

	/** The marker drawing the lance where it stands, while it stands. Read by tests. */
	TWeakObjectPtr<class ACataclysmRecallMarker> DrawnLance;

	/** What is seen where it stands, for a skill with a look of its own for that. */
	TArray<TWeakObjectPtr<UObject>> StandingLanceLooks;

	/** Leave the lance standing where `Shot` stopped, and wait. */
	void LeaveTheLanceAt(ACataclysmProjectile* Shot);

	/** Fly the standing lance back to the thrower. Whether a shot was fired. */
	bool RecallTheLance();

	/** The lance's seconds are up with no press: it goes, and the use ends. */
	void LanceStayIsOver();

	/** Runs `LanceStayIsOver`. */
	FTimerHandle LanceStays;

	/** Set while the recall's shot flies, so its finish ends the use rather than leaving a lance. */
	bool bRecalling = false;

	/** Whether a row gives this skill `ProjectileHooksFurthestStat`. */
	bool HooksFurthestWithRows() const;

	/**
	 * `projectile_drags_first_within_metres`: "Crush first drags every enemy within 5 meters to its point, but deals 20% less
	 * damage" (VOI-STF-H-1, approved by the owner 2026-12-23). For a skill that lands at once at its point: whoever stands
	 * within the row's metres of it is dragged the whole way there before it is asked whom the blow strikes. The 20% is a row
	 * of its own on the damage. No gameplay attribute.
	 */
	static const TCHAR* ProjectileDragsFirstWithinMetresStat;

	/**
	 * `strikes_all_in_own_pulling_ground`: "A Crush that lands in your Gravity Well strikes every enemy in the well"
	 * (VOI-STF-H-2, approved by the owner 2026-12-23). For a skill that lands at once at its point, on ground of the user's
	 * Gravity Well that holds that point: whoever stands in it is struck with the whole blow, beside those the blow reaches by
	 * itself. 1 or absent. No gameplay attribute.
	 */
	static const TCHAR* StrikesAllInOwnPullingGroundStat;

	/**
	 * `projectile_also_from_own_ground_percent`: "While your Axis stands, each Lance of Nothing also goes out from it, in the
	 * direction you aim, for 50% of its damage" (VOI-SPR-H-2, approved by the owner 2026-12-23). One more shot from the nearest
	 * Axis of the user's for each the use fires, along the same direction and as far. An enemy both lines reach is struck by
	 * both, as the sentence says two go out. No gameplay attribute.
	 */
	static const TCHAR* ProjectileAlsoFromOwnGroundPercentStat;

	/** Fire those shots, and list them as shots of this use. */
	void FireFromTheAxisToo(AActor* Caster, float FlightSeconds);

	/**
	 * `ground_recalled_within_metres` and `ground_recalled_percent`: "Use Axis again while the spear stands to pull it back to
	 * your hand: every enemy within 8 meters of it is dragged along to you and struck for 150% weapon damage, and the pull ends.
	 * A Boss is struck, not dragged" (VOI-SPR-U-1, approved by the owner 2026-12-23). THE USE STAYS OPEN WHILE THE SPEAR STANDS,
	 * as Soul Lance's does (`ProjectileStaysSecondsStat`), and blocks nothing: the recall is free and starts no new cooldown. The
	 * pull is outside the rule that halves displacements, since it brings them the whole way. NOT FOR A FREE COPY, a gadget's or
	 * a trap's, which nobody presses again. No gameplay attribute.
	 */
	static const TCHAR* GroundRecalledWithinMetresStat;
	static const TCHAR* GroundRecalledPercentStat;

	/** Whether this use's spear stands, waiting to be pulled back, and where. Read by tests. */
	bool bSpearStands = false;
	FVector SpearStandsAt = FVector::ZeroVector;

	/** Keep the use open while the ground it has just left lasts, for the two above. False with no row. */
	bool KeepsTheSpearStanding();

	/** Pull the standing spear back, and end the use. */
	void PullTheSpearBack();

	/** The spear's ground is over with no press: the use ends. */
	void SpearStayIsOver();

	/** Runs `SpearStayIsOver`. */
	FTimerHandle SpearStays;

	/**
	 * `landing_drags_back_seconds` and `landing_drags_back_beyond_metres`: "For 4 seconds, an enemy that gets more than 6 meters
	 * away from the point of No Way Out is dragged back to it, once" (VOI-STF-U-1, approved by the owner 2026-12-23). Each enemy
	 * the landing struck, once each. THE WHOLE WAY, however lately it was dragged: "back to it". One that stood farther than that
	 * from the start has to come nearer first. A Boss as the skill itself drags one. No gameplay attribute.
	 */
	static const TCHAR* LandingDragsBackSecondsStat;
	static const TCHAR* LandingDragsBackBeyondMetresStat;
	void HoldThemToThePoint(const TArray<AActor*>& Struck) const;

	/**
	 * `landing_seizes_the_next_seconds` and `landing_seizes_the_next_within_metres`: "The arms of Snatch stay at the point for 5
	 * seconds and seize the next enemy that comes within 3 meters of it as well, once" (VOI-WHP-S-2, approved by the owner
	 * 2026-12-23). ONE ENEMY, and not one the landing seized; it is dragged, struck, held and splintered as those were. With the
	 * row that brings what they seize to the user (`PullsToItsUserStat`), it is brought there. No gameplay attribute.
	 */
	static const TCHAR* LandingSeizesTheNextSecondsStat;
	static const TCHAR* LandingSeizesTheNextWithinMetresStat;
	void LeaveTheArmsSeizing(const TArray<AActor*>& Struck) const;

	/**
	 * `landing_rolls_on_metres` and `landing_rolls_on_percent`: "After it lands, the moon rolls on 10 meters, away from you: it
	 * pushes every enemy in its way along and strikes each once for 150% weapon damage" (VOI-HAM-U-1, approved by the owner
	 * 2026-12-23). IN ITS WAY is within `MoonDrawnRadiusCm` of its middle. Each is pushed as far as the moon rolls, a steady push
	 * that no earlier push shortens and that crowd control resistance and walls do. A wall stops the moon. The speed is a
	 * judgement. No gameplay attribute.
	 */
	static const TCHAR* LandingRollsOnMetresStat;
	static const TCHAR* LandingRollsOnPercentStat;
	static constexpr float MoonRollsCmPerSecond = 1000.0f;

	/** How far ahead the point lies that a rolled enemy is moved toward: any distance longer than one step. */
	static constexpr float RollsAwayFromCm = 1000.0f;
	void RollTheMoonOn(bool bStruckSomebody) const;

	/**
	 * `projectile_opens_an_eye_seconds`, `eye_bolt_within_metres`, `eye_bolt_percent` and `eyes_at_once`: "Where Null Bolt ends, an
	 * eye opens for 4 seconds: once a second it looses a bolt at the nearest enemy within 10 meters for 25% weapon damage. You can
	 * have 3 eyes at once" (VOI-WND-H-2, approved by the owner 2026-12-23). The first bolt after one second and the last as it
	 * closes. The nearest IT CAN SEE. The bolt is one of the skill's own, so it splinters; it opens no eye. A fourth eye closes the
	 * oldest. No gameplay attribute.
	 */
	static const TCHAR* ProjectileOpensAnEyeSecondsStat;
	static const TCHAR* EyeBoltWithinMetresStat;
	static const TCHAR* EyeBoltPercentStat;
	static const TCHAR* EyesAtOnceStat;
	static constexpr float EyeBoltFliesPastCm = 100.0f;

	/** How far back along its flight from where the bolt ended the eye opens, never past the last corner of the flight. */
	static constexpr float EyeOpensBackCm = 20.0f;
	void OpenAnEyeAt(const FVector& Where) const;

	/**
	 * `rack_gathers_while_held`: "Hold Shard Rain and its shards gather around you, one every 0.25 seconds, up to 8. Let go and all
	 * of them fly at once at the enemy nearest your aim" (VOI-STF-S-1, approved by the owner 2026-12-23). The first gathers at
	 * once, and attack speed gathers the others sooner; the 8 are the skill's own `Count`, which attack speed does not raise here.
	 * THEY WAIT FOR THE KEY, with no limit in time, and a tap looses one. THE ENEMY is the nearest to the aim within the skill's
	 * range; with none they fly where the aim is. Paid for at the press. NOT A FREE COPY, which nobody holds: it looses its shards
	 * one after another as without the row. 1 or absent. No gameplay attribute.
	 */
	static const TCHAR* RackGathersWhileHeldStat;
	bool GathersWhileHeld() const;

	/** How many throws this use has gathered and not yet loosed. Read by tests. */
	int32 ThrowsGathered = 0;

	/** How far from the user the gathered throws wait, a judgement for the look: they fly from there. */
	static constexpr float GatheredRingCm = 80.0f;
	/** Shows how many are held back now (`ECataclysmVisualMoment::Gathers`), on the user. Nothing for a skill without a look for it, and for a trap's or a gadget's. */
	void ShowTheGathered(bool bLetsGo = false) const;

	/** Whether this use is gathering now. */
	bool bGathering = false;

	/** Gather one more, up to the most. */
	void GatherOne();

	/** The key is let go: loose all of them and end the use. */
	void LooseTheGathered();

	/**
	 * `projectile_swung_around_metres`: "Your Gallows Chain is swung once around you instead of thrown: it hooks every
	 * enemy within 6 meters with 100% Cripple chance and hauls each to your feet, but its cooldown is 4 seconds"
	 * (DTH-WHP-S-6, accepted by the coordinating session 2026-12-13). Flat, the reach in metres, asked with this skill's
	 * tags. Above nought, the use fires nothing: `SwingAround` strikes every enemy within the reach, widened by area of
	 * effect, once, with the skill's own blow and everything a landed shot of it lays (its pull and its named effects),
	 * and the use ends in that frame. A row's hook on the farthest enemy (`ProjectileHooksFurthestStat`) does nothing
	 * while the swing is worn: ruled 2026-12-13, the swing wins. The cooldown is the same enchantment's
	 * `UCataclysmGameplayAbility::SkillCooldownSecondsStat`. No gameplay attribute.
	 */
	static const TCHAR* ProjectileSwungAroundMetresStat;

	/** The reach in centimetres a worn row gives this skill's swing (`ProjectileSwungAroundMetresStat`), or nought. */
	float SwungAroundCm() const;

	/** How many enemies this skill's last swing struck. Read by tests. */
	int32 EnemiesSwungAt = 0;

	/**
	 * The whole angle, in degrees, of the cone toward the aim in which a hooking shot looks for its enemy. Ruled by the
	 * coordinating session 2026-12-12: the aim still chooses the back row, and no enemy is dragged from behind.
	 */
	static constexpr float HookConeDegrees = 30.0f;

	/**
	 * The enemy a hooking shot fired from `From` toward `To` strikes: the farthest within the skill's scaled range in a
	 * `HookConeDegrees` cone along the ground from `From` toward `To`, or null when that cone holds none, and the shot
	 * then flies as it always did.
	 */
	AActor* EnemyToHook(const FVector& From, const FVector& To) const;

	/**
	 * The stat by which a worn row makes each shot of this skill glance back and forth between the first two enemies it
	 * strikes: Carom's skill enchantment (DEM-AXE-H-3, ruled by the coordinating session 2026-12-12), "Your Carom
	 * glances back and forth between the first two enemies it strikes instead of seeking new ones". Flat, 1 to grant,
	 * asked with this skill's tags. No gameplay attribute; it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 * What the shot then does is `ACataclysmProjectile::bGlancesBetweenFirstTwo`.
	 */
	static const TCHAR* ProjectileGlancesBetweenFirstTwoStat;

	/** Whether a row gives this skill `ProjectileGlancesBetweenFirstTwoStat`. */
	bool GlancesBetweenFirstTwoWithRows() const;

	/**
	 * `projectile_carries_you`: "Emberhurl carries you with the greataxe: you travel its 12 meters with it through the
	 * line and land where it turns, and it does not come back" (Emberhurl's skill enchantment, DEM-GAX-S-1, accepted by
	 * the coordinating session 2026-12-14, the sentence ruled verbatim). Flat, 1 to grant, asked with this skill's tags.
	 * EVERY THROW, with no key held (ruled). The first shot of a use carries its caster
	 * (`ACataclysmProjectile::CarryItsFirer`) and does not come back; a second shot of the same use while the first still
	 * carries carries nobody, so a row adding shots does not move the caster twice. A gadget's free repeat carries
	 * nobody, as it blinks nobody. No gameplay attribute.
	 */
	static const TCHAR* ProjectileCarriesYouStat;

	/** Whether a row gives this skill `ProjectileCarriesYouStat`. */
	bool CarriesYouWithRows() const;

	/** The shot of this skill carrying its caster now, if any. Read by tests. */
	TWeakObjectPtr<ACataclysmProjectile> CarryingShot;

	/**
	 * The stat by which a worn row sets the share of its figure each returning projectile of this skill strikes for on
	 * its way back: Thrown Axe's skill enchantment (WAR-AXE-S-1, ruled by the coordinating session 2026-12-12), "Your
	 * Thrown Axe returns to your hand after its last ricochet, hitting every enemy on the way back for 50% damage". Flat,
	 * in percent, asked with this skill's tags, so a row scoped to the War Axe's special slot reaches Thrown Axe alone.
	 * The return itself is `shape_returns`, a row of its own. No gameplay attribute; it is in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`. Given to every projectile of a use by `FireOneOfTheUse`; a
	 * contact on the way back reads it (`ACataclysmProjectile::ReturnDamagePercent`).
	 */
	static const TCHAR* ProjectileReturnDamagePercentStat;

	/** What `ProjectileReturnDamagePercentStat` holds for this skill, never below nought. Nought with no row. */
	float ReturnDamagePercentWithRows() const;

	/**
	 * The stat by which a worn row ends this skill's straight shots at the point aimed at, as a row's own `LandsAtAim=1`
	 * does, rather than a whole range out (`FCataclysmSkillShapeParams::FliesItsWholeRange`): Spinning Axe's skill
	 * enchantment (WAR-GAX-S-5, ruled by the coordinating session 2026-12-14), "Your Spinning Axe turns back at your
	 * cursor instead of at the end of its 12 metre range". A returning shot then turns back there. Given at above nought,
	 * asked with this skill's tags. No gameplay attribute; it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* ProjectileLandsAtAimStat;

	/**
	 * The stat by which a worn row stops a thrown weapon that embeds (`DisarmsUntilRecalled=1` on a Projectile) from
	 * planting itself, so the character keeps it in hand: Sundering Throw's skill enchantment (WAR-GS-S-3, ruled by the
	 * coordinating session 2026-12-14), "Your Sundering Throw no longer disarms you; the sword is back in your hand at
	 * once and its ground lasts 3 seconds" (the 3 seconds are a second row, `persistent_area_duration` at -40). Given
	 * above nought, asked with this skill's tags by `EmbedTheWeaponAt`. The skill stays out of `repeat_skill` and Wild
	 * Magic, which read the row's own flag (ruled the same day). No gameplay attribute; it is in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* ThrowDoesNotDisarmStat;

	/** Whether a row gives this skill `ThrowDoesNotDisarmStat`. */
	bool ThrowDoesNotDisarmWithRows() const;

	/** Whether a row gives this skill `ProjectileLandsAtAimStat`. */
	bool LandsAtAimWithRows() const;

	/** `FCataclysmSkillShapeParams::FliesItsWholeRange`, unless a row gives this skill `ProjectileLandsAtAimStat`. */
	bool FliesItsWholeRangeWithRows() const;

	/**
	 * The nearest, in centimetres, a shot of `ProjectileLandsAtAimStat` ends to where its use was cast, or its range
	 * when that is shorter. A JUDGEMENT OF THE COORDINATING SESSION, 2026-12-14: a cursor closer than 2 metres would turn
	 * Spinning Axe back on the spot.
	 */
	static constexpr float LandsAtAimShortestCm = 200.0f;

	/**
	 * How far, in centimetres, a flying shot goes that is cast at the very place it leaves from, a trap's. So little that it
	 * lands there, and enough for a real shot: what hangs, bursts or leaves something as a shot arrives is the shot's own.
	 */
	static constexpr float ShortestFlightCm = 10.0f;

	/**
	 * The stat by which a worn row gives each contact of this skill's projectiles more damage for every enemy the shot
	 * has already landed on: Skewer's skill enchantment (DEM-SPR-S-1, ruled by the coordinating session 2026-12-14),
	 * "Skewer deals 15%-25% more damage to each enemy for every enemy it has already run through". Flat, in percent,
	 * asked with this skill's tags, so a row scoped to the Demonic Spear's special slot reaches Skewer alone. No gameplay
	 * attribute; it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`. Given to every projectile of a use by
	 * `FireOneOfTheUse`; a contact reads it (`ACataclysmProjectile::MoreDamagePerEnemyPiercedPercent`), counting at most
	 * `ACataclysmProjectile::MostEnemiesPiercedCounted` enemies.
	 */
	static const TCHAR* ProjectileMoreDamagePerEnemyPiercedStat;

	/** What `ProjectileMoreDamagePerEnemyPiercedStat` holds for this skill, never below nought. Nought with no row. */
	float MoreDamagePerEnemyPiercedWithRows() const;

	/**
	 * The stat by which a worn row looses every projectile of a rack at once, in a ring around the caster: Restless
	 * Spirits' skill enchantment (DTH-WND-S-5, accepted by the coordinating session 2026-12-12), "Your Restless Spirits are
	 * loosed all at once in a ring around you". Flat, asked with this skill's tags, granted above nought. No gameplay
	 * attribute; it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 *
	 * ONLY A RACK THAT PUTS SHOTS IN THE AIR AT ENEMIES: a skill that throws repeatedly (`ThrowsRepeatedly`), states a
	 * speed and scatters over no marked area. See `RingsAtOnce`.
	 *
	 * THE RING IS THE RACK'S WHOLE COUNT, every throw's projectiles together (`ProjectilesOfTheRing`), fired in one
	 * use by the path a single throw's fan takes, `RingDegreesFor` apart, the first along the aim. EACH FLIES STRAIGHT OUT
	 * ITS WHOLE RANGE and seeks no enemy, ruled YES by the coordinating session 2026-12-12: "a ring around you" is a
	 * direction, not a target. One enemy is landed on by at most one of them, as for any use of several projectiles
	 * (`ACataclysmProjectile::JoinsAUse`), unless the skill can shotgun.
	 */
	static const TCHAR* ProjectileRingAtOnceStat;

	/** Whether a row looses this skill's rack at once in a ring: `ProjectileRingAtOnceStat` above nought, on a rack of
	 *  shots in the air. Never for a skill that does not throw repeatedly. */
	bool RingsAtOnce() const;

	/** For a skill with a look for it (`ECataclysmVisualMoment::Cast`): one for each shot of the ring, at the user and toward where that will fly, until all leave
	 *  together. Nothing without `RingsAtOnce`, nor for a use that waits for nobody's body. */
	void ShowTheRingToCome();

	/** How many projectiles the ring puts in the air: the rack's `Count` times the projectiles of one throw. */
	int32 ProjectilesOfTheRing() const;

	/** How many degrees from the aim projectile `Index` of a ring of `Total` flies: `360 / Total` apart, the first along
	 *  the aim. Nought for a lone one. */
	static float RingDegreesFor(int32 Index, int32 Total);

	/**
	 * How many degrees from its parent's way split sword `Index` of `Total` flies: evenly across `SplitSpreadDegrees`,
	 * centred, so two fly at -20 and +20 and three at -20, 0 and +20. Nought for a lone one.
	 */
	static float SplitDegreesFor(int32 Index, int32 Total);

	/** How many split swords this skill has fired, ever. Each takes a number in its use from it. Read by tests. */
	int32 SplitSwordsFired = 0;

	/** Where the numbers split swords take in their use begin, past any number a fan or a throw gives its projectiles. */
	static constexpr int32 SplitSwordNumbersFrom = 1000;

	/**
	 * How many projectiles the user's rows add to one use of this skill: the stat, rounded to the nearest whole
	 * number as `BouncesWithRows` rounds, and never below nought. Nought for a user with no row and for a skill no
	 * character holds. It does not ask what kind of projectile skill this is; `ProjectilesOfOneUse` does.
	 */
	int32 ExtraProjectilesWithRows() const;

	/**
	 * Whether the projectiles a row adds can reach this skill, so Soul Barrage spends on it: a skill that puts
	 * projectiles in the air (a speed above nought), or a rack that scatters over an area. Grasping Dead, which states
	 * no speed, cannot carry an added projectile, so it spends nothing. The Soul Collector tree's slice 7 (2026-12-20).
	 */
	virtual bool SoulBarrageReaches() const override;

	/**
	 * THE SPLIT OF A WEAPON THIS SKILL BURIES, ruled 2026-12-10 for the Harrower and Hungering Soul, each the LARGEST of
	 * the user's rows on its stat with the skill's tags (`UCataclysmAbilitySystemComponent::LargestOfItsRows`), read
	 * where the throw buries the weapon. `UCataclysmBuriedWeapon::SplitHostsStat` and its siblings say what each is.
	 *
	 * How many hosts the weapon goes into when its host dies: the row rounded, never below 1, which is the one leap a
	 * weapon makes with no row.
	 */
	int32 SplitHostsWithRows() const;

	/** How much less each split deals than the weapon it split from, in per cent, held to 0 to 100. */
	float SplitLessPercentWithRows() const;

	/** The most weapons of this skill the user may have buried at once, rounded; 0, no limit, with no row. */
	int32 MostBuriedAtOnceWithRows() const;

	/**
	 * `projectile_soul_returns`: "With no enemy in reach, your Hungering Soul returns to you and lodges in the next enemy
	 * you hit" (Hungering Soul's skill enchantment, DTH-WND-H-4, accepted by the coordinating session 2026-12-14). Flat,
	 * 1 to grant, asked with the skill's tags, for a skill whose row buries its weapon (`OnDeath=Leap`). With it, a
	 * throw that finishes striking nobody, and a buried weapon whose host dies with no living enemy in its reach, go
	 * back to the thrower instead of ending (`UCataclysmWaitingWeapon`), and are buried in the next enemy the thrower's
	 * blow lands on within `UCataclysmWaitingWeapon::WaitsSeconds` of arriving. No gameplay attribute.
	 */
	static const TCHAR* ProjectileSoulReturnsStat;

	/** Whether a row gives this skill `ProjectileSoulReturnsStat`. */
	bool SoulReturnsWithRows() const;

	/**
	 * `projectile_cast_through_commanded`: "Compel can be cast through a creature you command: the lance starts from the
	 * one nearest your aim and reaches 14 meters from where it stands" (DEM-STF-H-6, approved by the coordinating session
	 * 2026-12-18). Flat, 1 to grant, asked with the skill's tags. Set, the player's own press casts the use from the
	 * living creature they command whose place is nearest the aimed point (`StartsFrom`), at any distance from the
	 * player. "Can": with no creature commanded, the use is cast from the player as before. Never for a free start,
	 * which has a place of its own. No gameplay attribute.
	 */
	static const TCHAR* ProjectileCastThroughCommandedStat;

	/** Whether a row gives this skill `ProjectileCastThroughCommandedStat`. */
	bool CastsThroughCommandedWithRows() const;

	/**
	 * `projectile_fired_from_a_gadget`: "Your Armor Piercing Bolt is fired from your gadget nearest your aim, if one stands,
	 * and flies 14 meters from there" (Armor Piercing Bolt's skill enchantment, accepted by the coordinating session
	 * 2026-12-21). Flat, 1 to grant, asked with the skill's tags. Set, the player's own press casts the use from their
	 * living GADGET whose place is nearest the aimed point, at any distance from the player, exactly as
	 * `ProjectileCastThroughCommandedStat` casts one through a creature: it is the player's own shot, at its own damage and
	 * its own range, measured from the gadget. A gadget is `ACataclysmMinion::IsGadget`: a turret, a ballista or a skill
	 * gadget, and not a trap. With none standing, the use is cast from the player as before. Never for a free start, which
	 * has a place of its own. A skill holding both stats is cast through any creature commanded. No gameplay attribute.
	 */
	static const TCHAR* ProjectileFiredFromAGadgetStat;

	/** Whether a row gives this skill `ProjectileFiredFromAGadgetStat`. */
	bool FiredFromAGadgetWithRows() const;

	/** The creature or gadget this use is cast through, or null to cast from the player. */
	AActor* CommandedToCastThrough() const;

	/**
	 * How many projectiles one use of this skill puts in the air at once: one, plus `ExtraProjectilesWithRows`.
	 * One, whatever the rows add, for a skill that throws repeatedly and for one whose speed is nought or less.
	 */
	int32 ProjectilesOfOneUse() const;

	/**
	 * How many projectiles one throw of this skill puts in the air: `ProjectilesOfOneUse` for a skill that throws once,
	 * and for a skill that throws repeatedly one plus `ExtraProjectilesWithRows` on EACH THROW, fanned as a single throw's
	 * are (issue #3098, ruled by the coordinating session 2026-12-05 under the owner's rule that the effects an
	 * enchantment gives a skill reach every instance a use creates). A rack throwing at nothing in the air (no speed and
	 * no `ScatterRadius`) still throws one. A rack scattering over a marked area lands this many points a throw. Replaces
	 * the ruling of 2026-10-12 (R5) that a skill which throws repeatedly gets no added projectiles.
	 */
	int32 ProjectilesOfOneThrow() const;

	/**
	 * How many degrees from the aim projectile `Index` of `Total` flies, counting from nought. Nought for a lone
	 * one, and for the middle one of an odd number.
	 */
	static float FanDegreesFor(int32 Index, int32 Total);

	/**
	 * The weapon base a projectile skill with these tags throws, whose hand mesh its projectile draws; none for every
	 * other.
	 *
	 * THE OWNER, 2026-12-09: "yes, draw sword models on thrown swords" and "yes, draw the dagger and axes too". A
	 * projectile skill throws its weapon when its weapon tag's base is one of `ThrownWeaponBases` and it is not a
	 * spell: Dark Star is a greatsword's skill and looses "a slow sphere of nothing", and it is the one Greatsword
	 * projectile tagged `Type.Spell`. A code list and not a sheet column, a judgement of the writing session, so each
	 * weapon added costs one line.
	 */
	static FName ThrownWeaponBaseFor(const FGameplayTagContainer& Tags);

	/**
	 * Draw on `Shot` the weapon a skill with these tags and this Weapon Skills row throws (`ThrownWeaponBaseFor`), as
	 * `DrawTheThrownWeapon` describes. Static so a skill of another shape that throws its weapon draws it the same way:
	 * Infernal Plunge's thrown greataxe (DEM-GAX-M-6, 2026-12-13). Nothing for a null shot, tags that throw no weapon,
	 * or a mesh that did not load.
	 */
	static void DrawTheWeaponThrownBy(ACataclysmProjectile* Shot, const FGameplayTagContainer& Tags, FName Row, float TimesAsLarge = 1.0f);

	/**
	 * The bases whose projectile skills throw the weapon itself. Skirmish and Sundering Throw (the Sword and the
	 * Greatsword); Wraith Knife (the Dagger); Thrown Axe, Carom, Harrower and Butcher's Bill (the Axe); Spinning Axe
	 * and Emberhurl (the Greataxe).
	 */
	static const TArray<FName>& ThrownWeaponBases();

	/**
	 * The rows of the Weapon Skills sheet whose thrown weapon spins in flight, BY ROW NAME, as `SkillRow` holds it:
	 * Spinning Axe (War_Greataxe_Special) and Emberhurl (Demonic_Greataxe_Special), whose text says the greataxe is
	 * hurled "spinning". Ruled by the coordinating session, 2026-12-09, as a judgement; a test reads each row's text
	 * and sweeps the sheet for any other that says so.
	 */
	static const TArray<FName>& SpinningThrowRows();

	/** How fast a spinning thrown weapon turns, in turns a second. A guess of the writing session, to tune in play. */
	static constexpr float ThrownWeaponTurnsPerSecond = 2.0f;

	/**
	 * The point `To`, turned about `From` on the ground plane by these degrees. `To` itself, untouched, at nought
	 * degrees. The height of `To` is kept, so a lobbed shot still lands at the height it was aimed at.
	 */
	static FVector FanAim(const FVector& From, const FVector& To, float Degrees);

	/**
	 * The flat, unit direction a shot that flies its whole range leaves along, worked out when it is released. The
	 * owner, 2026-12-03: "my projectile attacks are being effected by my movement. So if i'm strafing right and I shoot,
	 * the projectiles misses the target."
	 *
	 * THE LINE FROM WHERE IT LEAVES THROUGH THE POINT AIMED AT THE PRESS, when that point was a real aim and still lies
	 * ahead: `Aimed` was at least `MinimumAimLeadCm` from `PressOrigin`, and it lies at least that far ahead of
	 * `ReleaseOrigin` along `PressDirection`. OTHERWISE `PressDirection`, flattened: a cursor at the character's feet,
	 * a cursor off the floor or a caster with no cursor (whose aimed point is its own place), and a point the character
	 * walked up to or past during the wind-up. Ruled by the coordinating session, 2026-12-03; both figures and the shape
	 * of the two conditions are its judgement. See `docs/DECISIONS.md`.
	 */
	static FVector FullRangeDirectionAtRelease(const FVector& PressOrigin, const FVector& Aimed,
											   const FVector& PressDirection, const FVector& ReleaseOrigin);

	/** See `FullRangeDirectionAtRelease`: how far an aimed point must be from the caster to steer a released shot. */
	static constexpr float MinimumAimLeadCm = 100.0f;

	/**
	 * Every projectile the last use fired, in the order it fired them, the first being the one furthest to one
	 * side. One entry for a use with no row. Empty for a beam and for a skill that throws repeatedly. Emptied when
	 * the next use fires. A finished projectile stays listed until the engine collects it. Read by tests.
	 */
	UPROPERTY()
	TArray<TObjectPtr<ACataclysmProjectile>> FiredThisUse;

	/**
	 * The projectiles of this use still in the air beside `InFlight`, in the order they were fired. When `InFlight`
	 * finishes, the first of these takes its place, so `InFlight` is null only when none of the use is in the air. EMPTY FOR
	 * A PLAYER'S OWN USE AND THE BASIC ATTACK'S, which are over by then (`UseEndsAsItsShotsLeave`).
	 */
	UPROPERTY()
	TArray<TObjectPtr<ACataclysmProjectile>> AlsoInFlight;

	/** How many times the latest use has landed or a projectile of its has finished. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 Landings = 0;

	/**
	 * The projectile this use waits for, or null when there is none. Read by tests. NULL FOR A PLAYER'S OWN USE AND THE
	 * BASIC ATTACK'S, which end as their shots leave (`UseEndsAsItsShotsLeave`); `FiredThisUse` still lists them.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	TObjectPtr<ACataclysmProjectile> InFlight;

	/** How many curse applications this use copied outward. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 CursesSpread = 0;

	/**
	 * The Fervour, in the row's own figures, the last use has paid for enemies its shots landed on, under the row's
	 * `HitFervourPerCast`; nought before a use, and for a row stating no `HitFervour`. Issue #2885, the Death draft's
	 * N19, slice DS5: the Spear's Soul Lance. Read by tests.
	 */
	float HitFervourStatedThisUse() const { return HitFervourOfThisUse.IsValid() ? *HitFervourOfThisUse : 0.0f; }

	/**
	 * The record `HitFervourStatedThisUse` reads: made fresh by each use as it releases its throw, and handed to every
	 * projectile that use fires (`ACataclysmProjectile::HitFervourStatedInItsUse`), a rack's axes included. Null before
	 * the first use. Issue #2885, N19.
	 */
	TSharedPtr<float> HitFervourOfThisUse;

	/**
	 * Bind a burning line between enemies near the caster, if the row asks.
	 *
	 * ONE ROW ASKS: the Whip's Tether, "bind two enemies within 12 meters
	 * together with a burning line". `TetherTargets` says how many, `TetherLength`
	 * how far apart they may get, and `TetherDuration` how long it holds. A row
	 * stating none of them does nothing here, which is every other projectile.
	 *
	 * THE NEAREST ONES, because `FindEnemiesInSphere` answers nearest first and
	 * the row asks for "two enemies within 12 meters" without saying which two.
	 *
	 * FEWER THAN IT ASKED FOR BINDS NOTHING AND IS NOT A FAILURE. A Tether thrown
	 * at a lone enemy has nothing to tie it to. The bolt still flies.
	 *
	 * AND MORE, WHEN A ROW SAYS SO: up to `TetherMostEnemies`, with one line between
	 * EACH PAIR of those found. See `TetherMostEnemiesStat`.
	 *
	 * Public so a test can bind a line without waiting for a throw to connect.
	 *
	 * @return the line, or null when none was made. The first of them when there are several
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	class ACataclysmTether* BindTether(AActor* Caster);

	/** The line this use bound, or null. The first of `TethersBound`. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	TObjectPtr<class ACataclysmTether> Tethered;

	/**
	 * `tether_most_enemies`: "Tether binds up to 3-4 enemies into one burning web instead of 2" (Tether's skill enchantment,
	 * DEM-WHP-S-2, accepted by the coordinating session 2026-12-21). Flat, asked with the skill's tags: THE MOST ENEMIES
	 * BOUND, a total and not an addition, so of rows on several items THE LARGEST counts (`LargestOfItsRows`). Never fewer
	 * than the row's own `TetherTargets`. The nearest are found as without the row, and with at least `TetherTargets` of
	 * them ONE LINE IS BOUND BETWEEN EACH PAIR (ruled 2026-12-21): 3 for three enemies, 6 for four, one for two. Each is an
	 * ordinary tether: it holds its two within the row's length for the row's seconds and sets alight what touches it, an
	 * enemy bound by the other lines included; when an enemy dies, only its own lines go (ruled). No gameplay attribute.
	 */
	static const TCHAR* TetherMostEnemiesStat;

	/** How many enemies this skill's tether binds at most: its row's `TetherTargets`, or `TetherMostEnemiesStat`'s if more. */
	int32 TetherMostEnemies() const;

	/** Every line the last use bound, in the order it bound them. Read by tests. */
	TArray<TWeakObjectPtr<class ACataclysmTether>> TethersBound;

	// `CommandedStrikes`, how many commanded creatures Compel's last use ordered onto its target, moved to
	// `UCataclysmSkillTemplate` on 2026-11-24 with the order itself, so the Greatsword's Gravebell can give it from a
	// strike (issue #2885, the Death draft's N4). Read the same way, off this class.

	/**
	 * Copy the curses on each of these enemies onto the nearest others.
	 *
	 * THE WAND'S MALEFICE AND NOTHING ELSE TODAY: "copying every curse it
	 * already carries onto the two nearest enemies". `SpreadCurses` says how
	 * many others each struck enemy passes its curses to, and a skill stating
	 * none does nothing here.
	 *
	 * NEAREST TO THE ENEMY THAT CARRIED THEM, not to the caster. The curse
	 * spreads from the cursed creature outward, which is what the sentence
	 * describes and what makes hitting a clustered enemy worth more than hitting
	 * a lone one.
	 *
	 * WITHIN THE SKILL'S OWN RANGE, because nothing else bounds it and a curse
	 * jumping to an enemy the bolt could never have reached is not what the row
	 * says. Malefice reaches fourteen metres.
	 *
	 * Public so a test can drive it without a projectile in flight.
	 *
	 * @return how many effect applications landed, summed
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	int32 SpreadCursesFrom(const TArray<AActor*>& Struck);

	/**
	 * Leave the weapon in each of these enemies, if this skill's row says so.
	 *
	 * THE AXE'S HARROWER AND NOTHING ELSE TODAY: "the axe stays where it lands.
	 * When that enemy dies it tears free and buries itself in the nearest living
	 * enemy within 10 meters." Said by `OnDeath=Leap` and `OnDeathRange=10`.
	 *
	 * `OnDeath=SpreadDebuff` IS THE WAND'S AND DOES NOT COME THROUGH HERE. It
	 * copies tags and deals nothing; this deals a blow and carries the skill's
	 * identity with it. `Release` is the Spear's third value and is not built.
	 *
	 * AND EACH IS SAID IN THE LOG AND DRAWN. Issue #2872: one Display line per
	 * enemy, under `UCataclysmBuriedWeapon::LogPrefix`, and the weapon drawn in
	 * it by `UCataclysmBuriedWeapon::DrawIn` when its mesh loads.
	 *
	 * Public so a test can drive it without a projectile in flight.
	 *
	 * @return how many enemies were left carrying it
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	int32 BuryInStruck(const TArray<AActor*>& Struck, const ACataclysmProjectile* Shot = nullptr);

	/**
	 * A thrown weapon embeds where it lands: the War Greatsword's Sundering Throw (issue #2972), "Hurl your greatsword
	 * at a target location ... embedding itself in the ground. Enemies that walk over the embedded sword take bleed
	 * damage. Recall the sword after 5 seconds", for a Projectile row stating `DisarmsUntilRecalled=1`. Called by
	 * `LeaveGroundForFlight` in place of the ground a throw leaves, flown or landed at once.
	 *
	 * THE SKILL'S OWN GROUND IS LEFT AT `Where`, round the sword, and not along the flight, because what is walked over
	 * is the embedded sword; a `GroundAilment` is what it lays. THEN THE WEAPON IS PLANTED there
	 * (`ACataclysmPlantedWeapon::Plant`), so the character fights unarmed and the weapon's other skills are refused as
	 * they are for Buried Fire, and it comes back by itself after `GroundDuration`
	 * (`ACataclysmPlantedWeapon::ReturnAfter`), the plan's reading 10 ("It returns by itself at 5 s").
	 *
	 * NOTHING IS PLANTED FOR A FREE COPY (`bFreeRepeat`) -- a copy throws no weapon the character holds -- nor when a
	 * weapon of the character's already stands, nor with no `GroundDuration` to come back after; the ground is still
	 * left in the first two cases. Public so a test can drive it.
	 *
	 * @return the weapon planted, or null
	 */
	ACataclysmPlantedWeapon* EmbedTheWeaponAt(const FVector& Where);

	/**
	 * Whether this skill empties a rack rather than making one throw.
	 *
	 * THE AXE'S BUTCHER'S BILL WAS THE FIRST: "empty the rack: thirty burning
	 * axes thrown over 8 seconds at every enemy within 10 meters" (10 seconds
	 * until 2026-12-14). Restless Spirits, Artillery Barrage and None Spared are
	 * racks too. Said by a `Count` beside an `Interval`, which is the same pair
	 * the Strike and Summon shapes already use to mean "again and again".
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	bool ThrowsRepeatedly() const;

	/** After how many throws of a held rack its shots burn half as hot as they ever do. */
	static constexpr int32 HeldThrowsHalfAsHot = 15;

	/** How long the body takes over one throw of a rack at most, in seconds, and how far each may run into the next. */
	static constexpr float OneThrowTakesSeconds = 0.4f;
	static constexpr float OneThrowRunsIntoTheNext = 1.5f;

	/**
	 * Throw one, at whoever this skill's `TargetMode` picks.
	 *
	 * Public so a test can drive the rack without waiting on a timer, the same
	 * way `SwingOnce` and `SummonOne` are.
	 *
	 * @return whether anything was thrown
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	bool ThrowOne();

	/** How many have been thrown this use. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 ThrowsMade = 0;

	/**
	 * THE STAT OF NONE SPARED'S SKILL ENCHANTMENT (DTH-XB-U-1, the coordinating session's rulings of 2026-12-06): "Every
	 * enemy None Spared kills adds 1 bolt to the volley, up to 6-10 more". It is the CAP, the most bolts kills may add to
	 * one use's rack; each kill credited to the rack adds exactly one. Asked with the skill's tags when the rack starts,
	 * floored with `KINDA_SMALL_NUMBER` added first, as the other counts a row states are. NO BASE: nought with no row,
	 * and a rack with a cap of nought ends exactly as it did before the stat existed.
	 */
	static const TCHAR* RackThrowsAddedByKillsStat;

	/** The cap `RackThrowsAddedByKillsStat` gives this skill now: nought with no row. */
	int32 RackThrowsAddedByKillsCap() const;

	/**
	 * THE STAT OF BUTCHER'S BILL'S SKILL ENCHANTMENT (DEM-AXE-U-5, accepted by the coordinating session 2026-12-13):
	 * "Butcher's Bill has no rack: it throws an axe every interval for as long as you hold the key, costing 3 mana for
	 * each axe thrown". Flat, the mana one axe costs, asked with the skill's tags; above nought, a rack is HELD:
	 *
	 * - It throws one axe at once and one every interval while the key is held, with no count and no time limit; it ends
	 *   when the key comes up, when an axe cannot be paid for, or as any rack ends (a hit cuts it short, as one cuts a
	 *   rack, `CanBeInterruptedByAHit`). A TAP THROWS ONE AXE.
	 * - The use costs one axe's price and nothing more up front (`ManaCostInPlaceOfTheRows`); each later axe pays its
	 *   own as it is thrown, from the pool a cost would be paid from, and an axe with no enemy to throw at costs nothing.
	 * - ITS COOLDOWN STARTS WHEN IT ENDS, not when it begins (`ApplyCooldown`).
	 * - Throws kills add (`RackThrowsAddedByKillsStat`) do nothing to it.
	 *
	 * The rest is the rack's: the player walks at the skill-use slow, other skills wait only for the first throw's swing,
	 * and it carries no `Type.Channel` tag. No gameplay attribute; it is in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`. Only for a row that throws repeatedly (`ThrowsRepeatedly`).
	 */
	static const TCHAR* RackHeldManaPerThrowStat;

	/** What `RackHeldManaPerThrowStat` holds for this skill on `AbilitySystem`, never below nought, and nought for a
	 *  row that does not throw repeatedly. */
	float HeldRackManaPerThrow(const UAbilitySystemComponent* AbilitySystem) const;

	/** Whether this use's rack is a held one. Read by tests. */
	bool IsHoldingTheRack() const { return bHeldRackThisUse; }

	/** One axe's price for a held rack; below nought for every other use. See `RackHeldManaPerThrowStat`. */
	virtual float ManaCostInPlaceOfTheRows(const UAbilitySystemComponent* AbilitySystem) const override;

	/** A held rack starts no cooldown at its commit and starts it at its end. See `RackHeldManaPerThrowStat`. */
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
							   const FGameplayAbilityActivationInfo ActivationInfo) const override;

	/** The key came up: a held rack ends. See `RackHeldManaPerThrowStat`. */
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
							   const FGameplayAbilityActivationInfo ActivationInfo) override;

	/**
	 * The key went down again while this use runs: a press that goes to the thrown weapon
	 * (`ProjectileRecastGoesToItStat`) or recalls a lance that stays (`ProjectileStaysSecondsStat`). Every other press
	 * during a use does nothing, as before. ONLY A PRESS MADE AFTER THE KEY CAME UP: the input arrives every frame the
	 * key is held, as `UCataclysmStrikeSkill::InputPressed` says. A press while the use runs reaches here and not the
	 * cooldown (`UCataclysmAbilitySystemComponent` sends it to the running use), so it is free and starts no cooldown,
	 * which is the coordinating session's ruling of 2026-12-14 for both rows.
	 */
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
							  const FGameplayAbilityActivationInfo ActivationInfo) override;

	/**
	 * How many throws kills have added to this use's rack, at most its cap. Reset when a rack starts. Each one is one
	 * more throw than the row's `Count` and lengthens the rack's time ceiling by one `Interval`. Read by tests.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 ThrowsAddedByKills = 0;

	/**
	 * Whether this use's rack has thrown all it may and is waiting for its bolts still in the air to land, which only a
	 * rack with a kill cap above nought does: ruling R1 of 2026-12-06, "the use stays open until its bolts in flight have
	 * landed, and a kill in that time throws again". Read by tests.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	bool IsWaitingForItsBoltsToLand() const { return bWaitingForItsBolts; }

	/** How many projectiles this use's rack has in the air now. Read by tests. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	int32 RackShotsInTheAir() const;

	/**
	 * Seconds between throws: the row's `Interval` divided by `RackAttackSpeedRatio`, never below
	 * `UCataclysmBasicAttack::FastestSwingSeconds`. The stated interval for a row saying `ScalesWithAttackSpeed=0`.
	 *
	 * "A higher attack speed throws more of them in that time" (Butcher's Bill since 2026-12-14). A RATIO AND NOT THE
	 * RATE, ruled 2026-12-14: an unbuffed character throws at the stated interval on every weapon. Until then this
	 * divided by the rate itself, on a baseline of one attack a second, and only Butcher's Bill's row asked for it.
	 *
	 * THE ATTACK SPEED IS ASKED OF THE STAT LINE WITH THE SKILL'S TAGS, the
	 * attribute the fallback, so a row raising it under a condition or by a
	 * scale reaches the rack. Issue #2233. Asked when called: `BeginEmptyingTheRack`
	 * asks once, when the rack starts, and keeps the answer for the rack.
	 *
	 * THE COUNT MOVES WITH IT, since 2026-12-14: see `ThrowsThisUse`.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	float SecondsBetweenThrows() const;

	/**
	 * How much faster than its weapon the caster throws this skill, `UCataclysmBasicAttack::AttackSpeedRatioFor` with
	 * the skill's tags; one for a row saying `ScalesWithAttackSpeed=0` and for an ability system this project did not
	 * make. Divides the interval and multiplies the count. Read by tests.
	 */
	float RackAttackSpeedRatio() const;

	/**
	 * How many throws this use of the rack makes when it is not held: the count it ends on, throws added by kills
	 * included. Read by tests.
	 */
	int32 ThrowsInThisRack() const { return ThrowsThisUse(); }

	/**
	 * Seconds left before the running rack's ceiling ends it (`RackTimer`), or nought when no ceiling is running. In
	 * a world that never ticks, the whole ceiling the rack was given when it started. Read by tests.
	 */
	float SecondsLeftOnTheRack() const;

	/**
	 * THE WAR WEAPON SKILLS' SHARED PIECE B (issue #2972, slice WS3): the point the last use marked, the aim clamped to
	 * the row's range (`AimedPointWithin`), fixed at the press. What a throw resolves at, after the row's `CastDelay`
	 * when it states one, and what a scattered rack spreads round. Read by tests.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	FVector MarkedPoint = FVector::ZeroVector;

	/**
	 * The stat by which a worn row fires this skill's shot straight up, to come down where the caster stood at the press
	 * after this many seconds: Artillery Strike's skill enchantment (WAR-2HXB-U-5, ruled by the coordinating session
	 * 2026-12-14), "Your Artillery Strike is fired straight up and comes down 1.5 seconds later where you stood when you
	 * fired it, dealing 40% more damage" (the 40% more is a second row, `attack_damage`). In seconds, asked with this
	 * skill's tags. The marked point is the caster's place at the press, the release waits these seconds in place of the
	 * row's `CastDelay`, and the shot falls there from above. The caster is not held (a judgement of the same ruling).
	 * No gameplay attribute; it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* ProjectileLandsWhereCastAfterSecondsStat;

	/** What `ProjectileLandsWhereCastAfterSecondsStat` holds for this skill, never below nought. Nought with no row. */
	float LandsWhereCastAfterSecondsWithRows() const;

	/** Whether the last use is still waiting out its `CastDelay`: marked and paid for, and nothing resolved. Tests. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	bool IsWaitingOutItsCastDelay() const;

	/**
	 * THE WAR WEAPON SKILLS' SLICE WS4d (issue #2972, the WS4 plan's P21): the running projectile skill of `Who`'s whose
	 * row states `HoldsDuringDelay=1` and which is waiting out its `CastDelay` now, or null when there is none. Built as
	 * `UCataclysmStrikeSkill::HeldSwingOn` is: a skill that lasts IS an active ability for as long as it lasts, so the
	 * running abilities are asked and nothing has to be registered or cleared. Only the delay holds: the swing's wind-up
	 * before it does not, and the hold ends as the effect resolves.
	 */
	static UCataclysmProjectileSkill* HeldCastOn(const AActor* Who);

	/**
	 * The running projectile skill of `Who`'s whose row states `HoldsDuringDelay=1` and which is waiting out its
	 * `CastDelay` now, whether or not a row of `UCataclysmSkillTemplate::CastDelayDoesNotHoldStat` frees its caster, or
	 * null. `HeldCastOn` is this, less a cast that holds nobody. Asked by `UCataclysmSkillEffects::MarkDead`, so a death
	 * still loses a freed Worldbreaker's cast (WAR-HAM-U-3, ruled by the coordinating session 2026-12-14; the cast's own
	 * ruling of 2026-11-29, "a death or a cancel resolves nothing").
	 */
	static UCataclysmProjectileSkill* ChannelledCastOn(const AActor* Who);

	/**
	 * Whether `Who` is held still by a cast it is channelling (`HeldCastOn` answers one). READ BY THE MOVEMENT GATE,
	 * `ACataclysmPlayerController::PawnCannotWalk`, beside `UCataclysmStrikeSkill::HoldStopsWalking`: Worldbreaker's
	 * "Channel for 1.5 seconds" roots its caster as a held swing does, and refuses no other skill. Public and static so a
	 * test can ask it, since no automation test reaches the controller's gate.
	 */
	static bool IsHoldingACast(const AActor* Who);

	/**
	 * Lose the cast this skill is holding: the use ends as a cancelled one, so the release waiting out its `CastDelay` is
	 * cleared and nothing resolves at the marked point. Called by `UCataclysmSkillEffects::MarkDead` for the dying
	 * character's held cast (Worldbreaker, ruled 2026-11-29: "a death or a cancel resolves nothing"). Nothing for a skill
	 * holding no cast. `Why` is for the log.
	 */
	void BreakTheHeldCast(const FString& Why);

	/**
	 * Where throw `Index` of a scattered rack of `Total` lands, round `Centre` within `RadiusCm`, along the floor at
	 * `Centre`'s height (slice WS3, Artillery Barrage). A SUNFLOWER SPIRAL, each point a golden angle round from the last
	 * and at the square root of its share of the radius, so the throws cover the circle evenly, never land on one another,
	 * and land in the same places every use: a judgement, so the area is the marked area every time and a test can say
	 * where each lands. `Centre` itself for a radius or a total of nought.
	 */
	static FVector ScatterPoint(const FVector& Centre, float RadiusCm, int32 Index, int32 Total);

	/**
	 * `projectile_rack_follows_aim_metres_per_second`: "Your Artillery Barrage follows your aim while it falls, moving
	 * toward the cursor at 4 metres per second" (WAR-XB-U-1, approved by the coordinating session 2026-12-14). Flat,
	 * asked with the skill's tags. Above nought, before each throw of a scattered rack after the first, the marked point
	 * (`Destination`) moves toward the aimed point along the floor by at most that speed times the time between throws,
	 * and never past it (ruled). No gameplay attribute.
	 */
	static const TCHAR* ProjectileRackFollowsAimStat;

	/** What `ProjectileRackFollowsAimStat` comes to for this skill, in centimetres a second. */
	float RackFollowsAimCmPerSecondWithRows() const;

	/**
	 * `projectile_rack_bursts_twice_percent`: "Your Artillery Barrage's bolts lay no mines; instead each bolt bursts
	 * twice, the second burst 0.5 seconds later for 50% damage" (WAR-XB-U-3, approved by the coordinating session
	 * 2026-12-14, one stat). Flat, a percentage of the bolt's figure, asked with the skill's tags. Above nought, a
	 * scattered rack's throws lay no trap, and each strikes its point again `RackSecondBurstSeconds` later for that share,
	 * laying the row's named effects again. No gameplay attribute.
	 */
	static const TCHAR* ProjectileRackBurstsTwicePercentStat;

	/** What `ProjectileRackBurstsTwicePercentStat` comes to for this skill. */
	float RackBurstsTwicePercentWithRows() const;

	/** How long after a throw its second burst strikes: the sentence's 0.5 seconds, fixed in code (ruled). */
	static constexpr float RackSecondBurstSeconds = 0.5f;

	/** How many second bursts this use's rack has struck. Read by tests. */
	int32 SecondBurstsThisUse = 0;

	/**
	 * How many second bursts this use's rack has set and not yet struck. A rack whose last bolt is thrown with any still
	 * set waits for them before its use ends (`bWaitingForItsBolts`), because a skill whose use has ended has no user to
	 * strike for: until 2026-12-14 the bursts of the last 0.5 seconds of a rack struck nothing, measured in the first
	 * window of `Cataclysm.WarEnchantC2.` (14 of 18).
	 */
	int32 SecondBurstsPending = 0;

	/**
	 * `impact_erupts_again_percent`: "Blood Pyre leaves no pyre: its impact erupts 3 more times, once a second, for 50% of
	 * the impact damage each" (Blood Pyre's skill enchantment, DEM-FST-S-5, accepted by the coordinating session
	 * 2026-12-19). Flat, a percentage of the skill's own figure (`GetDamagePercent`), asked with the skill's tags where a
	 * shot leaves its ground (`LeaveGroundForFlight`). Above nought, a finished shot leaves NO GROUND and no
	 * `zone_at_impact_seconds` zone; instead its impact point erupts `EruptionsAfterImpact` times, every
	 * `EruptionEverySeconds`, the first that long after the impact (`BeginTheEruptions`). Each eruption strikes every
	 * enemy then within the skill's radius (`ScaledRadiusCm`) for that share, laying the row's named effects.
	 * - REPEATS IN TIME HIT WHAT IS THERE (ruled 2026-12-19): each eruption strikes whatever stands in it, an enemy the
	 *   impact or an earlier eruption struck among them, as Artillery Barrage's second burst does.
	 * - COPIES IN SPACE ARE INSTANCES (ruled): with several shots, each point erupts for itself, but an enemy one shot's
	 *   eruptions struck is not struck by another shot's in the same use (`FEruptionsOfAUse::StruckBy`), unless the skill can
	 *   shotgun.
	 * - THE HEAL GOES WITH THE PYRE (ruled): Blood Pyre's `OwnGroundRegenPercent` is read by its pyre, so with no pyre
	 *   there is no doubled regeneration for its owner.
	 * - A use that waits for its shot stays open while eruptions wait (`EruptionsItsUseWaitsFor`), as a rack waits for
	 *   its second bursts, and a hit does not cut it short then; health is paid once, at the cast. A PLAYER'S OWN USE IS
	 *   OVER AS ITS SHOT LEAVES (`UseEndsAsItsShotsLeave`, the owner's rule of 2026-12-30): its impact erupts all the
	 *   same, each eruption as part of the use that threw the pyre (`FCataclysmAsAnEarlierUse`), while the skill is
	 *   thrown again, and a later use neither stops nor shares them. So their timers are not the ability's own, which
	 *   every end of a use clears.
	 * Judgements of the proposal: the first eruption 1 s after impact; 50% of the skill's percent, not of a shot's figure
	 * changed by pierce or glance. Diablo 3's Meteor Shower and Path of Exile's Explosive Arrow were read; neither repeats
	 * at one point, so this shape is this game's own. No gameplay attribute.
	 */
	static const TCHAR* ImpactEruptsAgainPercentStat;

	/** What `ImpactEruptsAgainPercentStat` comes to for this skill: nought with no row, never below. */
	float EruptsAgainPercentWithRows() const;

	/** How many eruptions follow each impact: the sentence's 3. */
	static constexpr int32 EruptionsAfterImpact = 3;

	/** The seconds between the impact and its first eruption, and between eruptions: the sentence's once a second. */
	static constexpr float EruptionEverySeconds = 1.0f;

	/** How many eruptions are set and not yet struck, of every use of this skill. Read by tests. */
	int32 EruptionsPending = 0;

	/** How many eruptions the latest use to erupt has struck, and how many blows they struck in all. Read by tests. */
	int32 EruptionsThisUse = 0;
	int32 EruptionBlowsThisUse = 0;

	/** Start `EruptionsAfterImpact` eruptions at `Point` for this use. Public for tests. */
	void BeginTheEruptions(const FVector& Point);

	/** How many traps the last use's scattered rack left where its throws landed (`LeavesTrapWhereItLands`). Tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 TrapsLeftThisUse = 0;

private:

	/** Strike one eruption of the shot numbered `Shot` of the use numbered `Use` at `Point`, for `Percent`; end a use that waited on it. */
	void EruptOnce(FVector Point, int32 Use, int32 Shot, float Percent);

	/** The eruptions of one use: each use's are its own, and a later use changes nothing about them (2026-12-30). */
	struct FEruptionsOfAUse
	{
		/** What the use held for its blows when its first shot struck (`FCataclysmUseFigures`). */
		FCataclysmUseFigures Figures;
		/** Which shot's eruptions struck each enemy: an enemy is struck by one shot's eruptions only. */
		TMap<TWeakObjectPtr<AActor>, int32> StruckBy;
		/** How many impacts have begun eruptions, numbering the shots. */
		int32 Shots = 0;
		/** How many are set and not yet struck. */
		int32 Pending = 0;
		/** Whether the use stays open for them, so the last ends it: every use but one that ended as its shot left. */
		bool bItsUseWaits = false;
		/** Their timers, so an end cut short clears them by name. */
		TArray<FTimerHandle> Timers;
	};

	/** The eruptions still to strike, by the number of the use that set them. */
	TMap<int32, FEruptionsOfAUse> EruptionsOut;

	/** How many eruptions the running use waits for (`FEruptionsOfAUse::bItsUseWaits`). */
	int32 EruptionsItsUseWaitsFor = 0;

	/** Whether the shot `FinishOneShot` is finishing now is one whose use ended as it left (`ACataclysmProjectile::bItsUseIsOver`). */
	bool bFinishingForAUseThatIsOver = false;

	/** Forget the eruptions the running use waits for and clear their timers. Those of a use already over go on. */
	void StopTheEruptions();

	/** True when the use's last shot has finished and only eruptions keep it open, so the last of them ends it. */
	bool bWaitingForEruptions = false;
	/**
	 * What the repeat timer calls, because a timer wants a void function and
	 * `ThrowOne` answers whether it threw.
	 */
	void ThrowTick();

	/**
	 * One throw of a rack stating `ScatterRadius` (slice WS3): it lands at once at its own `ScatterPoint` round
	 * `Destination`, strikes every enemy within the row's `Radius` there and lays the row's named effects on those its
	 * blow landed on, and, for a row stating `LeavesTrapWhereItLands=1`, leaves a trap there (`LeaveTrapAt`). Thrown
	 * whether or not an enemy is near: the marked area is the target. Called by `ThrowOne` in place of a throw at an
	 * enemy. @return true, having thrown
	 */
	bool ThrowOneAtTheMarkedArea();

	/** Holds a use's release until its `CastDelay` has passed (slice WS3). Cleared by `EndAbility`. */
	FTimerHandle CastDelayTimer;

	/**
	 * Holds the start of a straight-up shot's fall until `ACataclysmProjectile::SecondsToFall` before it lands
	 * (WAR-2HXB-U-5, the approved plan of 2026-12-14). Cleared by `EndAbility`.
	 */
	FTimerHandle FallTimer;

	/** Shows the user's body and the place while a shot is made ready (`ECataclysmVisualMoment::Readies`), until `Seconds` from now. */
	void ShowItIsMadeReady(float Seconds);
	/** How long this use's shot was shown being made ready, nought for not at all: its landing then does not show the beginning of its look again. */
	float ShownReadySeconds = 0.0f;

	/** BEFORE A BLOW AT A DISTANCE THAT ITS USER WAITS FOR, the body comes down: its `End` movement strikes so long after it begins. */
	static constexpr float ComesDownInSeconds = 0.15f;
	FTimerHandle ComesDownTimer;

	/**
	 * For `PullsAtDelayStart=1` (Fallen Moon, 2026-12-21), called once as the row's `CastDelay` begins: draw every enemy
	 * within the row's radius of the marked point to it, by the row's `ForcedMovementDistance` or the whole way when it
	 * states none, and answer how many moved. IT STRIKES NOBODY: no damage, no hit event and no rider, so it is not
	 * counted by a row about hits. Every pull rule applies (`UCataclysmSkillEffects::ApplyPullFrom`): the halving inside
	 * 5 seconds, crowd control resistance, displacement immunity. Bosses are pulled as any enemy is, all but the Void Nexus,
	 * which nothing moves.
	 */
	int32 PullToTheMarkedPoint();

	/**
	 * For the same row: show the moon coming down, timed to reach the marked point as the delay ends. A ball in the
	 * skill's own colour, `MoonDrawnRadiusCm` in radius, dropped as a straight-up shot is (`ACataclysmProjectile::FallOnto`)
	 * and taken away with a cancelled use. It strikes nothing. NO MARKER ON THE GROUND, the owner's ruling of 2026-12-14.
	 */
	void DropTheMoon(float DelaySeconds);

	/** Whether this use has made its pull at the start of its delay. Set by `PullToTheMarkedPoint`; each use clears it. */
	bool bPulledAtDelayStart = false;

	/** How big the falling moon is drawn: a judgement for the owner's eyes. No figure of the skill depends on it. */
	static constexpr float MoonDrawnRadiusCm = 150.0f;

	/**
	 * THE BARRAGE'S POINTS ARE CHOSEN AHEAD (falling projectiles part 3b, the approved plan of 2026-12-14, section A):
	 * each throw's points `ACataclysmProjectile::SecondsToFall` before the throw, with a bolt dropped onto each, so a bolt
	 * is seen falling onto every point a throw lands on. For a rack that throws at a marked area (`ScatterRadius`) after
	 * a cast delay; started from the delay, `Delay - SecondsToFall` in, or at once for a shorter delay.
	 *
	 * ATTACK SPEED AND THE COUNT ARE READ ONCE, HERE, FOR THE WHOLE USE: a judgement, accepted by the coordinating
	 * session on 2026-12-14. The rack used to read them as it started; the choosing needs them 0.75 s earlier, and
	 * reading them once means the two schedules cannot disagree. A change of attack speed in those 0.75 s is not seen by
	 * that use.
	 *
	 * @param RackStartsAt the world time the rack's first throw is due: the end of the cast delay
	 */
	void BeginChoosingAhead(double RackStartsAt);

	/** Choose every throw whose moment to choose has come (`SecondsToFall` before it), and drop its bolts. */
	void ChooseAheadWhatIsDue();

	/** Fires `ChooseAheadWhatIsDue` once a throw's interval while the points are chosen ahead. Cleared by `EndAbility`. */
	FTimerHandle LeadTimer;

	/** When this use's rack starts, and the interval and the rack count read for it (`BeginChoosingAhead`). */
	double LeadRackStartsAt = 0.0;
	float LeadInterval = 0.0f;
	int32 LeadRackCount = INDEX_NONE;

public:
	/**
	 * HOW MANY THROWS THIS USE CHOOSES AHEAD, or `INDEX_NONE` when it chooses none: the least of the row's `Count`, the
	 * attack-speed-scaled count and the throws that fit in its `Duration`, so no bolt falls for a throw never made. A
	 * throw past them (one a kill adds) chooses as it is thrown, with no bolt. Read by tests.
	 */
	int32 LeadCount = INDEX_NONE;

	/** How many throws have been chosen ahead this use. Read by tests. */
	int32 ThrowsChosen = 0;

	/** Each chosen throw's points, in throw order: what `ThrowOneAtTheMarkedArea` lands on. Read by tests. */
	TArray<TArray<FVector>> ChosenPoints;

	/** The bolts dropped onto the chosen points; those still falling when the use ends are taken away. Read by tests. */
	TArray<TWeakObjectPtr<ACataclysmProjectile>> LeadBolts;

	/** The shot seen falling onto the marked point of a straight-up use; taken away when the use is cancelled. */
	TWeakObjectPtr<ACataclysmProjectile> FallingShot;

	/**
	 * How big a straight-up shot is drawn falling: the arrow, scaled to this width. A judgement for the owner's eyes (the
	 * approved plan of 2026-12-14); it strikes nothing, so no figure of the skill depends on it.
	 */
	static constexpr float StraightUpShotDrawnRadiusCm = 80.0f;

private:

	/** Start the rack: throw the first and set the timer for the rest. */
	void BeginEmptyingTheRack();

	/** What sits on the user while a rack is emptied, for a skill whose shots wait on its shoulders (`Shoulders`). Ended with the use. */
	TArray<TWeakObjectPtr<UObject>> RackLooks;

	/** One throw of a rack at `Aim`: every projectile it has, fanned. The first of them, or null when none has a speed. */
	ACataclysmProjectile* LooseOneThrow(AActor* Self, const FVector& From, const FVector& Aim);

	/** Stop throwing and end the ability. */
	void StopThrowing();

	/**
	 * The rack has thrown all it may, or run its time: stop throwing and end the use, OR, for a rack with a kill cap
	 * above nought that still has bolts in the air, stop throwing and wait for them to land (ruling R1 of 2026-12-06).
	 * The last of them landing ends the use (`OnRackShotFinished`); a kill credited to the rack in that time throws
	 * again (`OnSomeoneDiedDuringTheRack`).
	 */
	void EndTheRackOrWaitForItsBolts();

	/**
	 * A death while this use's rack is open: one more throw, up to the cap, when the death notice names THIS skill
	 * object as what dealt the killing blow (`FCataclysmDeathNotice::KillingSkill`). Any blow of the rack counts, a
	 * damage over time tick included (ruling R2 of 2026-12-06). Bound in `BeginEmptyingTheRack` when the cap is above
	 * nought, and removed in `EndAbility`.
	 */
	void OnSomeoneDiedDuringTheRack(const struct FCataclysmDeathNotice& Notice);

	/**
	 * The throws this use's rack may make: the count read as it started and what kills have added. The row's `Count`
	 * before a rack has started.
	 */
	int32 ThrowsThisUse() const { return (RackCountThisUse >= 0 ? RackCountThisUse : Params.Count) + ThrowsAddedByKills; }

	/**
	 * The row's `Count` times `RackAttackSpeedRatio`, rounded down and at least one, read as this use's rack started:
	 * more attack speed throws more in the same `Duration` (attack speed's intervals, ruled 2026-12-13 and
	 * 2026-12-14). `INDEX_NONE` before the first rack.
	 */
	int32 RackCountThisUse = INDEX_NONE;

	/** The cap read when this use's rack started: the most throws kills may add. Nought with no row. */
	int32 RackKillCap = 0;

	/** See `RackHeldManaPerThrowStat`: whether this use's rack is held, set when it starts. */
	bool bHeldRackThisUse = false;

	/** Whether the key has come up since this use began: a held rack that starts after it throws one axe and ends. */
	bool bKeyReleasedThisUse = false;

	/** Set by `ApplyCooldown` when it put a held rack's cooldown off to the use's end; `EndAbility` starts it. */
	mutable bool bCooldownWaitsForTheEnd = false;

	/** Set while `EndAbility` starts a held rack's put-off cooldown, so `ApplyCooldown` starts it rather than waiting. */
	mutable bool bStartingTheCooldownAtTheEnd = false;

	/** Pay one later axe of a held rack its price; false when no pool can. */
	bool PayForAHeldThrow();

	/** See `IsWaitingForItsBoltsToLand`. */
	bool bWaitingForItsBolts = false;

	/**
	 * The projectiles this use's rack has thrown and that have not finished. Made fresh when a rack starts, so a bolt of
	 * the previous use landing now is not counted as this use's.
	 */
	TArray<TWeakObjectPtr<ACataclysmProjectile>> RackShotsOfThisUse;

	/** Bound to the world's deaths while a rack with a kill cap runs. */
	FDelegateHandle RackDeathHandle;

	/** Who the next throw is aimed at, or null when nothing is in range. */
	AActor* NextThrowTarget();

	/** Fires one throw per interval while a rack is being emptied. */
	FTimerHandle ThrowTimer;

	/** Ends a rack that has run its stated time. */
	FTimerHandle RackTimer;

	/** Where the last throw was aimed, so a rack spreads across a group. */
	int32 NextTargetIndex = 0;

	void LandThenFinish();
	void Return();

	/**
	 * Draw the area a use strikes where it lands, once, as it strikes (2026-12-21): the effect an eruption draws, at the
	 * skill's own radius and in its colour. Called by `Land` for a use with no pierce, which are the areas placed at the
	 * aim. Until then such a skill drew a flash at the caster and a burst on each enemy struck and nothing where it
	 * landed, so one that hit nobody showed nothing at all.
	 *
	 * NOT A MARKER: it is drawn as the blow lands and never before it (the owner, 2026-12-14, on the player's own
	 * abilities: "They don't need a ground marker at all").
	 */
	void DrawTheLanding() const;
	/** The user's own Gravity Well this strikes the whole of when it lands at `Point`, or none (`StrikesAllInOwnPullingGroundStat`). For what is seen. */
	const ACataclysmGroundZone* OwnWellItFills(const FVector& Point) const;

	/** `DrawTheLanding` at `Where`, turned `Toward`: where a lance arcs on to (`ProjectileArcsOnToStat`), 2026-12-21. */
	void DrawTheLandingAt(const FVector& Where, const FVector& Toward) const;

	/**
	 * The skill's own look of a shot's end, once for each shot that flies, as `DrawTheLanding` is for a throw that lands at once. Nothing for
	 * a skill without one: no general burst comes in its place. 2026-12-24.
	 *
	 * AS WIDE AS IT STRIKES (Blood Pyre's splash): wherever the shot bursts, whoever is there. A LOOK OF ONE SPOT (Malefice's puff): only where
	 * the burst landed on nobody, because otherwise the blow it shows on whom it struck is at that spot.
	 *
	 * THE END OF THE SHOT ITSELF (`FCataclysmSkillVisuals::EndsWithItsShot`, the Void Staff's ball): exactly once for every shot, a trap's and a copy's too,
	 * where its way ended. On the nearest enemy its burst landed on, or where it ended when that is nobody; one that pierces shows none on those it
	 * passes. The coordinating session, 2026-12-30: "one ball ends once".
	 */
	void DrawWhereAShotBurst(const ACataclysmProjectile& Shot) const;

	/**
	 * Called when a fired projectile stops. Leaves ground and ends the ability, unless the use ended as the projectile left
	 * (`UseEndsAsItsShotsLeave`, `ACataclysmProjectile::bItsUseIsOver`): then it leaves what it leaves, as part of the use
	 * that fired it, and nothing about any use.
	 */
	void OnProjectileFinished(ACataclysmProjectile* Projectile);

	/**
	 * Called when one of this skill's shots is taken out of the world before it stopped (`ACataclysmProjectile::OnRemoved`):
	 * the use waits for it no longer, and ends if it waited for nothing else. Nothing lands and nothing is left.
	 */
	void OnShotRemoved(ACataclysmProjectile* Shot);

	/** A shot in the air for longer than this is waited for no more (`TellWhatRuns`): far above every row's flight. */
	static constexpr double LongestFlightSeconds = 30.0;

	/**
	 * Called when a projectile a rack threw stops: what `FinishOneShot` leaves, and nothing about the use, which the rack's
	 * count or its time ends. Issue #3098: until 2026-12-05 nothing was hooked to a rack's axe, so each skipped its ground,
	 * its zone, the minions it detonates, the curses it spreads, the line it binds and the weapon it buries.
	 */
	void OnRackShotFinished(ACataclysmProjectile* Projectile);

	/**
	 * What one finished projectile of this skill leaves, whatever threw it: the ground or the row's zone where its flight
	 * ended, the caster's minions on its line detonated, the curses on what it struck spread, what it pinned bound into a
	 * line, and its weapon buried. Shared by a single throw's projectiles and a rack's, so every instance leaves the same.
	 *
	 * AS PART OF THE USE THAT FIRED IT: while it runs, the skill's own record of its latest use (its number, and what it
	 * bought with charges) holds what the projectile copied as it was fired. A later use may have written the skill's own
	 * over by now, which for the basic attack is the ordinary case since 2026-12-21.
	 */
	void FinishOneShot(ACataclysmProjectile* Projectile);

	/**
	 * Tell a fired projectile how many times it glances onward, how far a glance looks and what each adds.
	 * Nothing for a null projectile or a skill with no bounces, stated or added by a row.
	 */
	void LetItGlance(ACataclysmProjectile* Shot);

	/**
	 * Fire one projectile of this skill's use with the skill's own figures, from `From` toward `To`, and tell it what
	 * every projectile of a use is told: where the use was cast from and by whom, the use's Fervour record, its glances
	 * (`LetItGlance`), the weapon it throws (`DrawTheThrownWeapon`), its split (`SplitsWithRows`) and its seek (`SeeksCursedWithRowsCm`). The first shot of a use, each of a fan, each axe of a rack and each
	 * split sword are fired here, so none of them can be told less than another. Null when `Fire` is: no speed, nowhere to
	 * fly, or no spawn. The caller binds what it finishes with and joins it to a use record.
	 */
	ACataclysmProjectile* FireOneOfTheUse(AActor* Caster, const FVector& From, const FVector& To, float FlightSeconds);

	/** Heard when a projectile of this skill stops where it splits: fires its swords. See `ProjectileSplitCountStat`. */
	void FireTheSplit(ACataclysmProjectile* Parent);

	/**
	 * For `DetonatedMinionsLanceMetresStat`: one more projectile of this skill from where each minion that `Finished`
	 * detonated stood (`DetonatedAt`), at the nearest enemy within the row's metres that no lance of the use has struck and
	 * none of these is on its way through; with no such enemy, none. It flies the row's metres and passes through whom the
	 * skill passes through, at what `Finished` dealt and with what the skill lays, and splinters where it ends as any lance
	 * of the user's does. ONE ENEMY IS STRUCK BY AT MOST ONE LANCE OF ONE USE (ruled 2026-10-12). IT DETONATES NOTHING, by
	 * the rule Mass Grave's ring has, or one cast would use up the whole army.
	 *
	 * @param bOfThisUse  whether `Finished` is one of the use now running, which then stays open until these have finished
	 */
	void DriveALanceFromEachDetonated(ACataclysmProjectile& Finished, bool bOfThisUse);

	/** For `ProjectileArcsOnToStat`: the enemies a lance that struck `Struck` arcs on to, in order. Empty with no row. */
	TArray<AActor*> EnemiesItArcsOnTo(const TArray<AActor*>& Struck) const;

	/**
	 * Draw the weapon a fired projectile throws, if this skill throws one (`ThrownWeaponBaseFor`): the mesh the hand
	 * draws for that base, at the hand's scale, laid tip first and flat side up (`UCataclysmWeaponMeshes::ThrownFor`).
	 * Nothing for a null projectile, a skill that throws no weapon, or a mesh that did not load.
	 */
	void DrawTheThrownWeapon(ACataclysmProjectile* Shot) const;

	/**
	 * Swing once around `Caster` instead of firing: every enemy within `SwungAroundCm`, widened by area of effect, of
	 * where the use is cast (`Origin`) is struck once by the skill's own blow (`HitTargets`, which lays its pull and its
	 * stated ailment), and each the blow landed on is given the skill's named effects. Nothing is drawn.
	 * Answers how many enemies it struck. See `ProjectileSwungAroundMetresStat`.
	 */
	int32 SwingAround(AActor* Caster);

	/** Burn the path a projectile took (`ACataclysmProjectile::PathFlown`), or `To`, the point it stopped or turned at. */
	void LeaveGroundForFlight(const TArray<FVector>& Path, const FVector& To);

	/**
	 * Fixed before the shot leaves, so aiming elsewhere mid-flight does not move it. `Origin` is read at the release;
	 * `Destination` at the press, and again at the release for a shot that flies its whole range
	 * (`FullRangeDirectionAtRelease`).
	 */
	FVector Origin = FVector::ZeroVector;
	FVector Destination = FVector::ZeroVector;

	/**
	 * The aim as it stood at the press, read again at the release by a shot that flies its whole range: where the use
	 * was cast from, the point aimed at, and the direction from the one to the other. See
	 * `FullRangeDirectionAtRelease`.
	 */
	FVector OriginAtPress = FVector::ZeroVector;
	FVector AimedAtPress = FVector::ZeroVector;
	FVector AimDirectionAtPress = FVector::ForwardVector;

	FTimerHandle FlightTimer;
};

/**
 * Grants the caster an effect for a duration.
 *
 * WHAT THIS DOES AND DOES NOT DO, PLAINLY. It applies a gameplay effect to the
 * caster for the written duration and grants a tag naming the skill, so anything
 * asking whether the buff is up gets a true answer and the duration is real.
 * WHERE THE MAGNITUDE GOES. Into the caster's stat modifier list, held by
 * UCataclysmAbilitySystemComponent, and taken out again when the duration
 * expires. Burning Wrath's "4% more fire damage for every enemy currently
 * burning within 15 meters" becomes one Increased modifier of 4 times the count,
 * scoped to no tag, so it reaches skills of every element: ruled 2026-10-25
 * (Q-P2, Q-B1), where it had been scoped to the skill's own Element tag.
 * Issue #166.
 *
 * MARTYR'S EMBER DOES NOT GO THROUGH THAT ROUTE. "Store 40% of all damage you
 * take and spend it as bonus fire damage on your hits" is a store rather than a
 * number, so it is kept on this class: `NoteBlowTaken` adds to it and
 * `NoteBlowLanded` spends it. Built for issue #1162, which closed issue #192;
 * `docs/DECISIONS.md`, 2026-09-02, records how it holds and spends.
 */
UCLASS()
class CATACLYSM_API UCataclysmSelfBuffSkill : public UCataclysmSkillTemplate
{
	GENERATED_BODY()

public:
	virtual void TellWhatRuns(FCataclysmWhatRuns& Runs) const override;

	virtual ECataclysmSkillShape Shape() const override { return ECataclysmSkillShape::SelfBuff; }

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
								 const FGameplayAbilityActorInfo* ActorInfo,
								 const FGameplayAbilityActivationInfo ActivationInfo,
								 const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
							const FGameplayAbilityActorInfo* ActorInfo,
							const FGameplayAbilityActivationInfo ActivationInfo,
							bool bReplicateEndAbility, bool bWasCancelled) override;

	/** A self buff in its duration is never cut short by a hit. Ruled 2026-10-08. */
	virtual bool CanBeInterruptedByAHit() const override { return false; }

	/** Enemies burning within Radius when the buff went up. Burning Wrath scales on it. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 BurningEnemiesAtCast = 0;

	/**
	 * The bleeding enemies within the radius at the cast, counted in the same sweep as the burning ones, for
	 * `ScalingSource=Bleeding`: the War Greataxe's Blood Frenzy, "5% more damage for every enemy currently bleeding
	 * within 15 meters" (W10, the War weapon skills, issue #2972). Read once at the cast, as `Burning` is.
	 */
	int32 BleedingEnemiesAtCast = 0;

	/**
	 * Enemies pinned within Radius when the buff went up. Held Fast scales on it.
	 *
	 * COUNTED ONCE, AT THE CAST, EXACTLY AS THE BURNING COUNT ABOVE IS. The
	 * Spear's Held Fast reads "you deal 10% more damage for every enemy you
	 * currently have pinned", and Burning Wrath's "every enemy currently burning"
	 * is the same word settled the same way: the count is taken when the buff
	 * goes up and does not move afterwards. So the skill is cast after pinning
	 * rather than before, and a pin that expires during the ten seconds does not
	 * lower it.
	 *
	 * IT COUNTS PINNED ENEMIES AND NOT PINS THE CASTER APPLIED. "Enemy you
	 * currently have pinned" could mean either, and tracking who applied each pin
	 * would mean carrying an instigator on every pin for the benefit of one row.
	 * Nothing else in the game pins, so the two readings give the same number
	 * today; the day a second thing pins, this is where the difference would
	 * show.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 PinnedEnemiesAtCast = 0;

	/**
	 * Percentage points of MORE damage this buff is currently granting.
	 *
	 * Zero while the buff is down, and zero for a self buff whose row carries no
	 * MoreDamagePer. Read by tests and by anything that shows the player
	 * what a buff is worth.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float GrantedIncrease = 0.0f;

	/**
	 * Which tag the granted increase is scoped to, or an invalid tag for none.
	 *
	 * ALWAYS AN INVALID TAG SINCE 2026-10-25: the increase raises all damage.
	 * Ruled (Q-P2, Q-B1) on the owner's "Make them generic". It was the skill's
	 * own Element tag, so Burning Wrath's increase reached Demonic skills only.
	 * Kept, and still copied to allies by `UCataclysmSharedBuffs::Step`, so a
	 * test can read that no scope is granted.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	FGameplayTag GrantedScope;

	/**
	 * `buff_potency`: how much more potent the buffs this character's skills
	 * lay are, as a multiplier of its own. Ruled 2026-10-13 under the owner's
	 * delegation, for "Buff effects you apply are 20%-40% more potent": a `more`
	 * row of 20 to 40.
	 *
	 * THE FIGURE OF A BUFF A SKILL OF THE CHARACTER'S LAYS, AND NOTHING ELSE.
	 * `MorePotent` is called at two places: `GrantIncrease`, for the More damage
	 * a self buff grants its caster, and `UCataclysmAuraSkill::HelpAlliesInside`,
	 * for an aura's damage bonus to allies, where it multiplies with
	 * `UCataclysmAuraSkill::AuraEffectStat`.
	 *
	 * AND A THIRD SINCE 2026-11-28: `LayGrants`, for each figure a row's `Grants`
	 * states (W6, issue #2972, the coordinating session's judgement). A figure
	 * below nought is raised by its size and keeps its sign, so a buff that cuts
	 * damage taken cuts it further.
	 *
	 * THE CASTER'S POTENCY TRAVELS WITH THE COPY. `UCataclysmSharedBuffs::Step`
	 * gives allies `GrantedIncrease` as it stands, which is the raised figure,
	 * and asks the ally nothing, so an ally's own row is not applied again.
	 *
	 * NOT RAISED: a buff a row lays (the six random buffs, stacks a row grants,
	 * the standing `nearby_allies_more_damage`), a `Status.Buff` tag, and a self
	 * buff whose row states no `MoreDamagePer`.
	 *
	 * ASKED OF THE CASTER WITH THE TAGS OF THE SKILL THAT LAYS THE BUFF. It has
	 * no gameplay attribute and no base, so it is in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* BuffPotencyStat;

	/**
	 * A buff's figure after the rows on `BuffPotencyStat` its caster carries.
	 * 10 with a `more` row of 40 is 14.
	 *
	 * THE FIGURE IS HANDED BACK UNCHANGED for a caster with no such row, for an
	 * ability system that is not this project's own, and for a figure of nought
	 * or less. Never below nought.
	 *
	 * @param Caster  whose skill lays the buff
	 * @param Tags    that skill's tags
	 */
	static float MorePotent(const AActor* Caster, const FGameplayTagContainer& Tags, float Figure);

	/**
	 * How many enemies have been killed since this buff went up.
	 *
	 * THE AXE'S BUTCHER'S HEAT: "every enemy you kill while it lasts grants 1%
	 * more damage and adds another second to the heat. The bonus has no ceiling
	 * and ends when the heat does."
	 *
	 * COUNTED AS THEY HAPPEN, WHICH IS THE OPPOSITE OF `BurningEnemiesAtCast`
	 * ABOVE. Burning Wrath counts once, when the buff goes up, because its
	 * sentence says "currently burning" at that moment. This counts forward,
	 * because its sentence says "while it lasts".
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 KillsCounted = 0;

	/**
	 * Take one kill into account: raise the bonus and lengthen the buff.
	 *
	 * CALLED FROM `UCataclysmSkillTemplate::NoteKill`, which the enemy death
	 * path calls once per kill. It does nothing for a buff whose
	 * `ScalingSource` is not `Kill`, which is every other buff in the game,
	 * apart from one stating `KillRefreshesDuration=1` (Battle Rage, issue
	 * #2972), whose time left a kill puts back to its whole.
	 *
	 * `DurationPer` LENGTHENS THE BUFF AND IS ONLY READ HERE. Butcher's Heat is
	 * the one row that states it, at one second a kill.
	 *
	 * Public so a test can drive it without killing anything.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	void NoteKill();

	/**
	 * `NoteKill` for a kill of `Victim`, which `UCataclysmSkillTemplate::NoteKill` hands over from the dying enemy. With
	 * a row of `KillDropsACutSecondsStat` and a victim, the kill adds no time and no bonus by itself: it drops a cut where
	 * the victim stands (`CutsHeld`). Without either, it is `NoteKill`.
	 */
	void NoteKillOf(const AActor* Victim);

	/**
	 * Count again what the bonus scales by (`ScalingCount`), and put the bonus back at it when it has moved. Called when
	 * the Fervour pool changes (`FervourChanged`) and at each regeneration step (`RecountFervourHeld`).
	 */
	void RecountItsUnits();

	/**
	 * `kill_drops_a_cut_seconds`: "During your Butcher's Heat, kills no longer add time by themselves: each drops a
	 * burning cut, and walking over one within 5 seconds adds 2 seconds and 1% more" (Butcher's Heat's skill enchantment,
	 * DEM-AXE-P-6, accepted by the coordinating session 2026-12-18). Flat, in seconds, asked with the skill's tags at
	 * each kill. Above nought, a kill while the buff runs neither raises `KillsCounted` nor lengthens the buff; it leaves
	 * a cut where the enemy died, kept for that many seconds. Every `CutCheckEverySeconds` while any is kept, a cut within
	 * `CutPickUpCm` of the caster is taken: `KillsCounted` rises by one, so the bonus is the row's `MoreDamagePer` more,
	 * and the buff gains `CutAddsSeconds`. Each cut is taken once. A cut harms nothing, and the cuts end with the buff.
	 * Kills by damage over time drop one, as they count today (ruled 2026-09-14). EACH CUT IS DRAWN, as a ring of
	 * `CutPickUpCm` in `CutMarkColourHex` on the floor where it lies (`CutMarks`), taken away when the cut is taken, when
	 * its time is up and when the buff ends; ruled by the coordinating session 2026-12-18: a pick-up the player must walk
	 * over but cannot see is not playable. A ring and not a ground zone, so nothing that reads the caster's own ground
	 * zones counts a cut as one.
	 * Pick-ups that feed a timed buff are Diablo 3's health globes (Gruesome Feast); cuts that expire in seconds and
	 * replace the kill's own reward are this game's own. No gameplay attribute.
	 */
	static const TCHAR* KillDropsACutSecondsStat;

	/** What `KillDropsACutSecondsStat` comes to for this skill: nought with no row, never below. */
	float CutLastsSecondsWithRows() const;

	/** "Adds 2 seconds", the sentence's own figure, given by each cut taken. */
	static constexpr float CutAddsSeconds = 2.0f;

	/** How near the caster a cut is taken: one capsule step round the mark. A judgement of the proposal (2026-12-18). */
	static constexpr float CutPickUpCm = 150.0f;

	/** How large the cut itself is drawn inside that ring, in cm: a body's length, so that several do not become one fire. */
	static constexpr float CutDrawnCm = 100.0f;

	/** How often the kept cuts are looked at while any is kept. */
	static constexpr float CutCheckEverySeconds = 0.1f;

	/** How many cuts this use still keeps, not yet taken and not yet gone. Read by tests. */
	int32 CutsHeld() const { return Cuts.Num(); }

	/**
	 * The colour of a cut's ring, sRGB hex: a gold no element is drawn in, so a cut is not read as burning ground or as
	 * an enemy's attack. A judgement of the building session, 2026-12-18.
	 */
	static const TCHAR* const CutMarkColourHex;

	/** The rings drawn for the cuts this use still keeps, in the order the cuts were dropped. Read by tests. */
	TArray<ACataclysmTelegraphMarker*> CutMarks() const;

	/** How many cuts this use has taken. Read by tests. */
	int32 CutsTaken = 0;

	/** Where the last cut was dropped. Read by tests. */
	FVector LastCutAt = FVector::ZeroVector;

	/**
	 * `buff_catches_projectiles_metres`: "While Coil of Embers lasts, an enemy projectile that comes within 3 meters of
	 * you is caught in the coils and thrown back at the nearest enemy within 15 meters for 40% weapon damage" (Coil of
	 * Embers' skill enchantment, DEM-WHP-P-6, accepted by the coordinating session 2026-12-18, the reach and the figure
	 * added to its sentence the same day). Flat, in metres, asked with the skill's tags as the buff goes up.
	 * Above nought, every `CatchEverySeconds` while the buff runs, each live shot fired by a character hostile to the
	 * caster within that many metres of the caster is caught (`CatchShots`): it ends where it is, harming nobody, and the
	 * caster fires one shot from there at the nearest living enemy within `CaughtShotThrownWithinCm` of that point, for
	 * `ThrownBackWeaponDamagePercent` of the caster's weapon damage, as the caster's hit with this skill's tags, so rows
	 * that reach Coil of Embers reach it. With no enemy that near the shot is only caught. A caught shot, and a shot thrown
	 * back, is never caught again (`ACataclysmProjectile::bCaughtByCoils`), so two coils cannot pass one back and forth;
	 * the caster's own shots and its allies' are never caught. A lobbed shot is caught in flight. A shot crossing more
	 * than about 2.5 m in one `CatchEverySeconds` (5,000 cm a second) could pass between two looks. Diablo 3's Wave of
	 * Force (Impactful Wave) repels projectiles back toward their shooter. No gameplay attribute.
	 */
	static const TCHAR* BuffCatchesProjectilesMetresStat;

	/** What `BuffCatchesProjectilesMetresStat` comes to for this skill, in centimetres: nought with no row. */
	float CatchesProjectilesCmWithRows() const;

	/**
	 * THE THROWN-BACK SHOT'S DAMAGE, 40% OF THE CASTER'S WEAPON DAMAGE. A JUDGEMENT, ruled by the coordinating session
	 * 2026-12-18: the sentence states no figure, and the caught shot's own damage was ruled out, so it is a share of the
	 * caster's weapon damage, scaling with the player. 40 is the figure Coil of Embers' own pool row DEM-WHP-P-2 gives its
	 * lash of the nearest enemy ("40% weapon damage").
	 */
	static constexpr float ThrownBackWeaponDamagePercent = 40.0f;

	/** How far from where a shot is caught its thrower looks for "the nearest enemy": Quarry's own reach, a judgement. */
	static constexpr float CaughtShotThrownWithinCm = 1500.0f;

	/** How often the coils look for shots while the buff runs. */
	static constexpr float CatchEverySeconds = 0.05f;

	/**
	 * `buff_held_as_aura`, a flag: "Burning Wrath becomes an aura you hold: no duration and no cooldown, reserving mana
	 * while it is on" (Burning Wrath's skill enchantment, DEM-GAX-P-5, accepted by the coordinating session 2026-12-19).
	 * Asked with the skill's tags. Above nought, the buff is a toggle, as `UCataclysmAuraSkill` is, inside this class:
	 * - A press turns it on, costing no mana (`ManaCostInPlaceOfTheRows`) and starting no cooldown (`ApplyCooldown`),
	 *   refused when the holder has no room for the reservation (`CheckCost`, `HasRoomToHoldAsAnAura`). It holds the
	 *   AURA SLOT'S reservation while it is on (`ReservesAsAnAura`, so `ManaReservationFor` and a reprice ask the Aura
	 *   slot's 25% and not the Support slot's nought; ruled 2026-12-19), on the holder's ability system, keyed by it.
	 * - While it is on it has no duration and no finish timer, and its count of burning enemies is taken again every
	 *   `HeldRecountEverySeconds` (`RetakeTheBurningCount`), so the bonus follows the fire.
	 * - The next press after a release turns it off and gives the reservation back, as an aura's does (issue #1114).
	 * Every rule reservations already keep applies unchanged: the newest let go first when they no longer fit, held
	 * from health under Water to Blood. Without the row nothing changes: the timed buff. Path of Exile's Arctic Armour
	 * moved a cost to a reservation in 2.0.0; a timed buff made held is this game's own. No gameplay attribute.
	 */
	static const TCHAR* BuffHeldAsAuraStat;

	/**
	 * Whether a row gives this skill `BuffHeldAsAuraStat`, asked of the character `AbilitySystem` belongs to. HANDED IN AND
	 * NOT ASKED OF THE HOLDER: the skill assignment screen prices a skill object nobody holds, and the engine's check on
	 * such an object wrote a whole call stack, which stopped the game for 0.65 seconds (the owner's log of 2026-12-23).
	 */
	bool HeldAsAuraWithRows(const UAbilitySystemComponent* AbilitySystem) const;

	/** How often a buff held as an aura takes its count of burning enemies again: every second, as the row's sentence. */
	static constexpr float HeldRecountEverySeconds = 1.0f;

	/** Whether this buff is on now as an aura `BuffHeldAsAuraStat` holds. Read by tests. */
	bool IsHeldAsAura() const { return bHeldAsAura; }

	/** What this buff holds reserved now, on its holder's ability system; nought when it holds nothing. Read by tests. */
	float ReservedNow() const;

	/** Whether the holder has room for this buff's reservation as an aura, against the maximum less what is reserved. */
	bool HasRoomToHoldAsAnAura(const UAbilitySystemComponent* AbilitySystem) const;

	/**
	 * A cry taunts everyone round it at once (Warcry), and a buff that sets alight again and again does so to everyone within
	 * its radius (Held Fast). A radius that only says whom the buff counts (Burning Wrath, Blood Frenzy) or what sets it off
	 * (Coil of Embers: "any enemy that comes within 3 meters") is no area. See the base.
	 */
	virtual bool RadiusIsAnAreaWithoutItsTag() const override
	{
		return Params.bTaunts || (Params.bBurns && Params.Interval > 0.0f);
	}

	/** How far from where the use is cast an ally or a gadget is helped: the row's `AllyRadius`, grown by area of effect. */
	float HelpsWithinCm() const { return Params.AllyRadiusCm * AreaOfEffectMultiplier(); }

	/** A buff a row holds as an aura is only switched on (Burning Wrath's enchantment): no cost, no cooldown. See the base. */
	virtual bool OnlySwitchesOn() const override;

	/** On the key that holds it as an aura, whether it is on or off. See the base. */
	virtual bool AnswersOnlyAFreshPress(const UAbilitySystemComponent* AbilitySystem) const override
	{
		return bHeldAsAura || HeldAsAuraWithRows(AbilitySystem);
	}

	virtual bool ReservesAsAnAura(const UAbilitySystemComponent* AbilitySystem) const override;
	virtual float ManaCostInPlaceOfTheRows(const UAbilitySystemComponent* AbilitySystem) const override;
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
						   FGameplayTagContainer* OptionalRelevantTags) const override;
	// THE COOLDOWN A HELD AURA DOES NOT START is in `ApplyCooldown`, and THE PRESS THAT TURNS IT OFF is in `InputPressed`:
	// each declared once below, with Fortify's put-off cooldown and Battle Rage's press.

	/** The speed a shot is thrown back at when the caught one had none of its own to give. */
	static constexpr float CaughtShotFallbackSpeedCmPerSecond = 1800.0f;

	/** How many shots this use has caught. Read by tests. */
	int32 ShotsCaught = 0;

	/** The shots this use has thrown back, in order. Read by tests. */
	TArray<TWeakObjectPtr<ACataclysmProjectile>> ShotsThrownBack;

	/**
	 * React to one of this character's blows landing, if this buff's row says to.
	 *
	 * CALLED FROM `UCataclysmSkillTemplate::NoteBlowLanded`, which every landed
	 * blow of the character's reaches since issue #1938, projectiles included. Two rows react and they react to different halves of
	 * what it is told; every other buff in the game ignores it.
	 *
	 * THE DAGGER'S SLIPSTREAM READS THE SIDE. "For 8 seconds every enemy you
	 * strike from behind returns your movement skill to you at once. Blows landed
	 * from the front do nothing for it." Its row states `Requires=RearHit` and
	 * `RefundsCooldown=Movement`, and both halves of that sentence are those two
	 * keys.
	 *
	 * `Requires=RearHit` IS READ HERE AND NOWHERE ELSE, which is what its comment
	 * in `RequirementsAreMet` has said since before anything read it: it is a
	 * condition on what a running buff reacts to, not on whether the buff may be
	 * cast. Refusing to cast Slipstream until the player was already behind
	 * something would be a different skill.
	 *
	 * THE WARHAMMER'S GROUNDBREAKER READS THE POSITION: "for 10 seconds every
	 * blow you land cracks the ground beneath what it hits, leaving a fissure
	 * that knocks down the next enemy to cross it. Fissures last 6 seconds and
	 * there is no limit to how many you may open."
	 *
	 * "NO LIMIT TO HOW MANY YOU MAY OPEN" IS TAKEN LITERALLY, and it is bounded
	 * by the skill rather than by a cap here: a fissure is spent by the first
	 * creature to cross it, the buff runs ten seconds, and a character swings a
	 * little over once a second. What stops a room filling with cracks is that
	 * each one is worth a single knockdown and every knockdown takes the five
	 * second immunity window it shares with the stun.
	 *
	 * Public so a test can drive it without landing a blow.
	 *
	 * @param Where  the position of what was hit. The crack opens beneath what
	 *               the blow struck, not beneath the character that swung
	 * @param bFromBehind  whether the attacker was behind what it struck. Only
	 *               a buff stating `Requires=RearHit` asks
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	void NoteBlowLanded(AActor* Target, const FVector& Where,
						bool bFromBehind = false, bool bCritical = false);

	/**
	 * `NoteBlowLanded`, told which use of which skill the blow was (`BySkill`, `ByUse`, its `UseNumber`), which
	 * `StoreSpendStrikesNearestOtherMetresStat` reads to know what that use has struck. Null and nought for a blow no
	 * skill's use dealt. `UCataclysmSkillTemplate::NoteBlowLanded` calls this. `BlowStates` as it says there.
	 */
	void NoteBlowLandedInUse(AActor* Target, const FVector& Where, bool bFromBehind, bool bCritical,
							 const UGameplayAbility* BySkill, int32 ByUse, const FString& BlowStates = FString());

	/**
	 * `store_spend_strikes_nearest_other_metres`: "Each hit that spends Martyr's Ember's store also strikes the nearest
	 * other enemy within 4 meters for the same amount" (Martyr's Ember's skill enchantment, DEM-FST-P-3, accepted by the
	 * coordinating session 2026-12-19). Flat, in metres, asked with the buff's tags at each spend. Above nought, right
	 * after a blow spends part of the store on an enemy, the nearest OTHER living enemy within that many metres of THE
	 * STRUCK ENEMY (a judgement of the proposal) is dealt the same amount once, by the same direct route the spend takes
	 * (`UCataclysmSkillEffects::ApplyDirectDamage`), which does not reach the spend again, so an echo never spends the
	 * store and never echoes. The last partial spend echoes the same partial amount.
	 * - ONCE PER ENEMY PER USE (ruled 2026-12-19): the echo skips every enemy the spending skill's use has struck,
	 *   directly or by an earlier echo, unless that skill can shotgun (`CanShotgun`); with none left within reach there
	 *   is no echo. "Use" is the spending skill's (`UseNumber`); the enemies a blow of `HitTargets` strikes together are
	 *   all counted struck before the first of them spends (`UCataclysmSkillTemplate::TargetsBeingStruck`). A blow whose
	 *   skill is not known (a buried weapon's leap) is a use of its own.
	 * Path of Exile's Chain support was read; a store's spend passed on to a neighbour is this game's own. No gameplay
	 * attribute.
	 */
	static const TCHAR* StoreSpendStrikesNearestOtherMetresStat;

	/** What `StoreSpendStrikesNearestOtherMetresStat` comes to for this buff, in centimetres: nought with no row. */
	float SpendStrikesNearestOtherCmWithRows() const;

	/** How many spends this buff has echoed, the last echo's amount, and whom it struck. Read by tests. */
	int32 SpendsEchoed = 0;
	float LastEchoAmount = 0.0f;
	TWeakObjectPtr<AActor> LastEchoedOnto;

	/** How many cooldowns this buff has returned. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 CooldownsReturned = 0;

	/** The effects of its own playing on its user's body while it lasts. See `FCataclysmSkillVisuals`. */
	TArray<TWeakObjectPtr<UObject>> LastingEffects;

	/** Whether this use laid the glow on its user's body, and so takes it off. */
	bool bHeatedTheBody = false;

	/**
	 * How many landed blows this buff has laid its ailment, its forced movement and its effect on, this activation, for
	 * a row stating `EveryBlow=1`. Issue #2885, the Death draft's N17, slice DS4. Read by tests.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 BlowsLaidOn = 0;

	/** How many of those blows threw what they hit instead of dragging it (Death Grip, DTH-WHP-P-6). Read by tests. */
	int32 ThrowsMade = 0;

	/** How many enemies this buff's blows have drawn toward the enemy struck (`PullsNeighboursWithin`). Read by tests. */
	int32 NeighboursPulled = 0;

	/**
	 * For a row stating `PullsNeighboursWithin` (the Void Warhammer's Weight, 2026-12-21): draw every enemy but `Struck`
	 * within that distance of `Where`, widened by area of effect, toward `Where` by the row's `ForcedMovementDistance`,
	 * and answer how many moved. `Where` is where the blow landed, so a blow that killed still draws its neighbours to
	 * where the body fell: a judgement, so the player meets one rule for every blow. Every pull rule applies, the
	 * halving inside 5 seconds included. Called by `NoteBlowLanded` once for each enemy a blow struck. Public so a test
	 * can drive it without landing a blow.
	 */
	int32 PullTheNeighboursOf(const AActor* Struck, const FVector& Where);

	/**
	 * Answer one of the holder's critical strikes, for a row stating `StrikesOnCritical=1`: strike again for the row's
	 * Damage Percent. Issue #2885, the Death Crossbow draft's C2, slice DS5: the Crossbow's Carrion Crows, "Each time you
	 * land a critical strike, a crow dives at the enemy you struck for 40% weapon damage, or at the nearest enemy within
	 * 10 meters if the strike killed it. At most four crows dive each second, and a crow's own critical strike calls no
	 * other."
	 *
	 * CALLED FROM `UCataclysmSkillTemplate::NoteCriticalStrikeLanded`, once the critical blow is wholly resolved, so
	 * whether it killed is known. THE RULES, in the row's words:
	 *   - AT THE ENEMY STRUCK, or, if that blow killed it, at the nearest enemy of the holder's within the row's own
	 *     `Radius` of where it stood (a judgement of slice DS5: the crow was diving there). None when nothing is there.
	 *   - AT MOST ONE A `CrowCooldownSeconds`, "four a second", the quarter second every hit-fired row waits. A critical
	 *     strike inside it calls nothing and is not kept for later, as a row on cooldown keeps nothing.
	 *   - A STRIKE OF THIS BUFF'S OWN CALLS NO OTHER: one that names this skill, or one landed while this buff is
	 *     striking, is passed over, so a crow that critically strikes cannot loop.
	 *
	 * THE CROW IS AN ORDINARY HIT OF THE HOLDER'S, `UCataclysmSkillEffects::ApplyHit` at the row's Damage Percent with the
	 * skill's tags and its own critical strike chance, which it may roll, as a row's path hit is dealt
	 * (`UCataclysmMovementSkill::HitWhatThePathCrossed`): it raises the hit notice every on-hit row hears and lays what a
	 * blow's chances lay, and it is no skill swing through `HitTargets`, so it pays no `fervour_per_enemy_hit` and tells
	 * no running buff it landed. AT ONCE, with no bird in flight: a judgement of slice DS5, which draws nothing.
	 *
	 * Public so a test can drive it without a critical strike.
	 *
	 * @param Struck   what the critical strike landed on
	 * @param BySkill  the skill whose blow it was
	 */
	void CriticalStrikeLanded(AActor* Struck, const UGameplayAbility* BySkill);

	/**
	 * The least time between two of this buff's strikes for its holder's critical strikes: "at most four crows dive each
	 * second". Issue #2885, C2. The quarter second every hit-fired row waits, `DEFAULT_TRIGGER_COOLDOWN` in
	 * `tools/generate_datatables.py`; `tools/tests/test_death_skill_shape_keys.py` compares the two, as
	 * `ACataclysmMinion::WarhoundSummonCooldownSeconds` is compared.
	 */
	static constexpr float CrowCooldownSeconds = 0.25f;

	/** How many strikes this buff has sent for its holder's critical strikes this activation. Issue #2885, C2. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 CrowsSent = 0;

	/**
	 * React to a blow landed ON this buff's holder, if its row says to.
	 *
	 * ONE ROW STATES IT: the Greataxe's Burning Wrath, "while it lasts, any enemy
	 * that strikes you in melee is set alight". Its `BurnsAttackers=1` is what
	 * asks, and until 2026-09-02 the sentence had no parameter and no hook behind
	 * it -- the skill's `Burn=1` had been there since it was written and had never
	 * set anything alight. Issue #1157.
	 *
	 * THE MIRROR OF `NoteBlowLanded` ABOVE. That one is told when the holder hits
	 * something; this is told when something hits the holder.
	 *
	 * MELEE ONLY, AND NOT A DAMAGE OVER TIME TICK. The row says "strikes you in
	 * melee", so an arrow, a spell and a fire already burning all set nothing
	 * alight. Both refusals are here rather than at the caller, because the
	 * caller is one place that has to serve every buff and only this row cares.
	 *
	 * Public so a test can drive it without taking a blow.
	 *
	 * @param Striker   what hit the holder, or null when the blow had no causer
	 * @param bWasMelee whether the blow carried the melee tag
	 * @param bWasDamageOverTime  whether it was a tick rather than a blow
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	void NoteBlowTaken(AActor* Striker, bool bWasMelee,
					   bool bWasDamageOverTime, float DealtToHealth);

	/** How many attackers this buff has set alight. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 AttackersLit = 0;

	// ----------------------------------------------------------------------
	// Martyr's Ember -- the one buff that holds damage rather than granting a
	// number. Issue #1162.
	// ----------------------------------------------------------------------

	/**
	 * Damage held in this buff's store, in damage rather than in percent.
	 *
	 * "40% OF ALL DAMAGE YOU TAKE WHILE IT LASTS IS STORED." Filled by
	 * `NoteBlowTaken` from `StoresFromHitTaken`, capped by `StoreCeiling`, and
	 * emptied by `NoteBlowLanded` at `StoreSpentPerHit` of weapon damage a blow.
	 *
	 * ZERO FOR EVERY OTHER BUFF IN THE GAME, which state none of the three keys.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float Stored = 0.0f;

	/** How much the store has paid out this activation. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float StoreSpent = 0.0f;

	/**
	 * The most the store may hold, in damage.
	 *
	 * `StoreCapPercent` OF THE CASTER'S WEAPON DAMAGE, which is the row's own
	 * unit: "the store is capped at 200% weapon damage". Zero for a buff stating
	 * no cap, and a store with no ceiling is refused rather than left unbounded
	 * -- see `NoteBlowTaken`.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	float StoreCeiling() const;

	/**
	 * `buff_store_spread_over_hits`: "Your Braced Guard's store is spread over your next 3 non-spell hits, a third on
	 * each, instead of riding one" (Braced Guard's skill enchantment, WAR-SHD-P-2, approved by the coordinating session
	 * 2026-12-19). Flat, a number of hits, asked with the skill's tags. Above one, a store of blocked damage begun from
	 * empty while this buff runs (`NoteBlockedByHolder`) is paid over that many next hits, each paying what is left
	 * divided by the hits still due (`UCataclysmAbilitySystemComponent::SpendStoredAbsorbedDamage`). The store's cap is
	 * unchanged. No gameplay attribute.
	 */
	static const TCHAR* BuffStoreSpreadOverHitsStat;

	/** How many hits this buff's store is paid over: the row's figure rounded, 1 with no row, never below 1. */
	int32 StoreSpreadOverHits() const;

	/**
	 * The most one landed blow may take out of the store, in damage.
	 *
	 * `StoreSpentPerHit` OF THE CASTER'S WEAPON DAMAGE. A blow spends this or
	 * whatever is left, whichever is smaller, which is what lets "until it is
	 * empty" actually happen.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	float StoreSpendPerBlow() const;

	/**
	 * One second of a buff whose bonus grows with time whatever its holder does: the Famine Sword's Blood Hunger, "You gain
	 * 4% more damage for every second it lasts". The Greatsword's Unbroken, which grows while its holder stands, is counted
	 * by `StandingBeat` instead.
	 *
	 * A SECOND IS NOT A CONFIGURABLE INTERVAL. The row says "every second" and
	 * `Interval` already means something else on this shape -- the Spear's Held
	 * Fast uses it to relight pinned enemies -- so a buff can state one of each
	 * and they do not interfere.
	 *
	 * Public so a test can drive it without a world that ticks.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	void SecondPassed();

	/** How many seconds this buff's bonus has been building. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 SecondsHeld = 0;

	/** Whether this buff's bonus grows while its holder stands and falls while they move: its row states `MovingLosesMoreDamage`. */
	bool GrowsWhileStanding() const { return Params.MovingLosesMoreDamage > 0.0f; }

	/**
	 * Whether such a buff's holder moves, as far as its row minds: never without `Requires=Stationary`. ONE QUESTION FOR THE
	 * BONUS AND FOR THE ROW'S IMMUNITY (`IsImmuneTo`), so that both begin and end together: "While you stand still you gain
	 * ... and cannot be staggered". 2026-12-23.
	 */
	bool HolderMoves() const;

	/**
	 * A tenth of a second of such a buff (`StandingBeatSeconds`): the bonus rises by a tenth of `MoreDamagePer` while the
	 * holder stands still, to `MostMoreDamage` and no further, and falls by a tenth of `MovingLosesMoreDamage` while they
	 * move, to nought. A step no longer takes the whole bonus: the owner agreed to it on 2026-12-23 (issue #1171). A TENTH
	 * AND NOT A SECOND, so a short dodge costs what it lasted and is not missed or charged as a whole second.
	 *
	 * A GADGET'S AURA NEVER LOSES ANY: `ACataclysmMinion::AsItsAura` takes `Requires=Stationary` off, and a step inside its
	 * circle costs nothing (2026-12-23).
	 *
	 * Public so a test can drive it.
	 */
	void StandingBeat();

	static constexpr float StandingBeatSeconds = 0.1f;

	/** What such a buff's bonus stands at now, in percentage points, before `buff_potency` raises it. */
	float GrownWhileStanding = 0.0f;

	/**
	 * One repeat of a self buff that states an `Interval`.
	 *
	 * ONE ROW STATES ONE: the Spear's Held Fast, "any pinned enemy within 12
	 * meters is set alight again each second it is held". Until 2026-09-02 a
	 * self buff was the only lasting shape that could not repeat, so that half
	 * of the row could not be written down at all.
	 *
	 * WHAT IT DOES IS DECIDED BY THE ROW AND NOT BY THIS SHAPE. A buff that
	 * states `Burn` sets alight what its radius catches; one that states none
	 * ticks and does nothing, which costs a search and is the honest answer for
	 * a row that asked to repeat without saying what repeats.
	 *
	 * IT SETS ALIGHT WHAT THE ROW'S `ScalingSource` NAMES, WHEN IT NAMES ONE.
	 * Held Fast says "any PINNED enemy", and its `ScalingSource=Pinned` is
	 * already the word for that, so the tick reuses it rather than adding a
	 * second parameter meaning the same thing. A buff naming no source lights
	 * everything its radius catches.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	void RepeatTick();

	/** How many fissures this buff has opened. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 TerrainLeft = 0;

	/**
	 * `terrain_crack_metres`: "Groundbreaker's fissures run as 5 meter cracks in the direction of your blow instead of 2
	 * meter patches" (DEM-HAM-P-3, accepted by the coordinating session 2026-12-12). Flat, in metres, asked with the
	 * skill's tags, so its row's `RequiredTags` name Groundbreaker alone; rows from several items ADD, by the owner's rule
	 * of 2026-12-05. Above nought, the terrain a blow leaves is a crack rather than a round patch: that many metres long
	 * from end to end, running from under what the blow hit AWAY from the holder, and `CrackWidthFraction` of the row's
	 * own radius wide either side of its line. Drawn along its length (`ACataclysmTerrain::CrackDrawing`). No gameplay
	 * attribute; it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* TerrainCrackMetresStat;

	/** What `TerrainCrackMetresStat` comes to for this skill, in centimetres; nought for a buff with no crack. */
	float CrackLengthCm() const;

	/**
	 * How wide a crack is beside a round patch: half the patch's radius either side of its line, so Groundbreaker's 2
	 * metre patch becomes a crack 2 metres wide. The sentence states no width; a judgement of the building session
	 * (2026-12-12), so the crack reads as a line and covers about as much floor as the patch did.
	 */
	static constexpr float CrackWidthFraction = 0.5f;

	/** How many times it has repeated. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 Repeats = 0;

	/** How many enemies the last repeat set alight. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 LastRepeatLit = 0;

	/** How many enemies the last repeat shoved away. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 LastRepeatShoved = 0;

	/** How long this buff will now run in total, after any extensions. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float TotalDuration = 0.0f;

	/**
	 * Seconds until this buff ends, or nought when it is not running. Read by tests of Battle Rage's refill (W6, issue
	 * #2972) and by anything that shows the player how long a buff has left.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	float SecondsLeft() const;

	/** How many times a kill has put this buff's time back to its whole, this activation. Battle Rage. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 KillRefreshes = 0;

	/** How many enemies this activation's `Taunts` taunted at the cast. The War Warhammer's Warcry (issue #2972). Tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 TauntsLandedAtCast = 0;

	/**
	 * For a row stating `Taunts=<seconds>` and a `Radius` (the War Warhammer's Warcry, issue #2972, ruled by the
	 * coordinating session 2026-11-28): taunt every enemy within the scaled radius of where the use is cast toward the
	 * caster for the row's `TauntSeconds`, through `UCataclysmTaunt::ApplyTaunt`, the one taunt a Summon's or a
	 * Deployable's minions lay. Each refusal is that function's (a boss, an enemy another taunter holds, a health
	 * ceiling, `Immune=Taunt`, crowd-control resistance). Called once, at the cast, from `ActivateAbility`.
	 *
	 * @return how many enemies are now taunted by the caster; nought for a row stating no `Taunts`
	 */
	int32 TauntWhatIsNear();

	/**
	 * The two stats by which a worn row sends the taunt down a cone toward the aim instead of round the caster:
	 * Warcry's skill enchantment (WAR-HAM-P-2, accepted by the coordinating session 2026-12-12), "Your Warcry carries 20
	 * meters in a 60 degree cone toward your aim, instead of 10 meters all round". Flat, asked with the skill's tags: the
	 * cone's length in metres and its whole angle in degrees. THE TAUNT IS IN THE CONE ONLY WHEN BOTH ARE ABOVE NOUGHT.
	 * The length grows with area of effect, as the round radius does (2026-12-23), and the angle never. No gameplay
	 * attribute; both are in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* TauntConeMetresStat;
	static const TCHAR* TauntConeDegreesStat;

	/** What `TauntConeMetresStat` holds, in centimetres, with this skill's area of effect. Nought with no row. */
	float TauntConeCm() const;

	/** What `TauntConeDegreesStat` holds for this skill, never below nought. Nought with no row. */
	float TauntConeDegrees() const;

	/**
	 * A stagger is about to land on `Target`: if one of its running self buffs states `StaggerBecomesDamage` and the bonus
	 * it grants is not already running, turn the stagger into that bonus and answer true, so the stagger does not land.
	 * The War Fist's Iron Skin (issue #2972, slice WS4a, the WS4 plan's P4), as the coordinating session ruled on
	 * 2026-11-29: "convert a stagger into 10% increased damage for 3 s only while that bonus is not running; a stagger
	 * during the 3 s lands at 40% of its length and does not refresh the bonus". So while ANY such buff's bonus runs, the
	 * answer is false and nothing is refreshed.
	 *
	 * THE BONUS is the row's percent of INCREASED damage (the W6 mapping of "damage by N%"), raised by the caster's
	 * `buff_potency` as every `Grants` figure is, laid through `UCataclysmAbilitySystemComponent::AddStatModifier`, and
	 * taken off by a timer after the row's seconds (`EndStaggerBonus`). The buff's own end does not take it off, so a
	 * bonus granted at 9.5 s of a 10 s buff runs its whole 3 s.
	 *
	 * Called by `UCataclysmSkillEffects::ApplyStagger` after its immunity and health-ceiling refusals, so a stagger that
	 * would not have landed is not turned into anything.
	 */
	static bool TurnAStaggerIntoDamage(AActor* Target);

	/** Take off the bonus `TurnAStaggerIntoDamage` laid, if it is still on. Its timer calls it; safe when none is on. */
	void EndStaggerBonus();

	/** Whether this buff's stagger bonus is on its caster now. Read by tests and by `TurnAStaggerIntoDamage`. */
	bool IsStaggerBonusRunning() const { return StaggerBonusHandle != 0; }

	/** How many staggers this buff has turned into its bonus, over its life. Iron Skin. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 StaggersTurnedIntoDamage = 0;

	/**
	 * `buff_stagger_shockwave_metres`: "While Iron Skin runs, each time it turns a stagger into its bonus damage, it also
	 * releases a 4 metre shockwave that staggers enemies for 1 second" (Iron Skin's skill enchantment, WAR-FST-P-1,
	 * approved by the coordinating session 2026-12-19). Flat, in metres, asked with the skill's tags. Above nought, each
	 * time `TurnAStaggerIntoDamage` turns a stagger into this buff's bonus, every living enemy within this many metres of
	 * the wearer is staggered for `StaggerShockwaveSeconds` through `UCataclysmSkillEffects::ApplyStagger`, the one path
	 * every stagger takes, so its immunities, its health ceiling and its durations apply. No damage. ONE PER STAGGER TURNED:
	 * a stagger that lands because the bonus is already on releases none (ruled 2026-12-19). No gameplay attribute.
	 */
	static const TCHAR* BuffStaggerShockwaveMetresStat;

	/** The row's "staggers enemies for 1 second". */
	static constexpr float StaggerShockwaveSeconds = 1.0f;

	/** What `BuffStaggerShockwaveMetresStat` comes to, in centimetres, with this skill's area of effect: nought with no row. */
	float StaggerShockwaveCm() const;

	/** How many shockwaves this buff has released, and how many enemies they staggered, over its life. Read by tests. */
	int32 StaggerShockwavesReleased = 0;
	int32 EnemiesStaggeredByShockwaves = 0;

	/**
	 * `buff_lasts_until_you_move`: "Fortify no longer has a duration and no longer stops you moving: it lasts until you
	 * move or are moved, by any means, and its cooldown starts when it ends" (Fortify's skill enchantment, WAR-2HXB-P-4,
	 * approved by the coordinating session 2026-12-19). A flag, asked with the skill's tags. Above nought, a use that is
	 * not a free repeat: pays its cost at the press and puts its cooldown off to its end (`ApplyCooldown`); lays every
	 * `Grants` entry but `cannot_walk`; sets no finish timer; and is ended by a check every `MovedCheckEverySeconds` once
	 * the caster stands more than `MovedFarEnoughCm` from where the buff went up, along the ground, whatever moved it
	 * (ruled 2026-12-19: "or are moved"). Its cooldown is started by `EndAbility`, however it ends, a death included. A
	 * second press while it runs does nothing (ruled 2026-12-19): it reaches `InputPressed`, which acts only for Battle
	 * Rage's row. No gameplay attribute.
	 */
	static const TCHAR* BuffLastsUntilYouMoveStat;

	/** The row's "until you move": further than this from where the buff went up, along the ground. */
	static constexpr float MovedFarEnoughCm = 10.0f;

	/** How often a buff of `BuffLastsUntilYouMoveStat` asks whether its caster has moved. */
	static constexpr float MovedCheckEverySeconds = 0.1f;

	/** Whether a row gives this skill `BuffLastsUntilYouMoveStat`. */
	bool LastsUntilYouMove() const;

	/**
	 * A use of `BuffLastsUntilYouMoveStat` starts no cooldown at its commit and starts it at its end, as a held rack's does
	 * (`UCataclysmProjectileSkill::ApplyCooldown`, DEM-AXE-U-5). A buff a row holds as an aura (`buff_held_as_aura`,
	 * DEM-GAX-P-5) starts none at all, as an aura's slot has none; asked first. Every other self buff, and every call
	 * while the buff is not running, starts it as before.
	 */
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
							   const FGameplayAbilityActivationInfo ActivationInfo) const override;

	/** Whether this use lasts until its caster moves, and where the caster stood when it went up. Read by tests. */
	bool bLastsUntilMovedThisUse = false;
	FVector StoodWhenItWentUp = FVector::ZeroVector;

	// ----------------------------------------------------------------------
	// The War weapon skills' slice WS4b (issue #2972): War Shout, Fortress, Phalanx Stance, Braced Guard, Unchained Fury.
	// ----------------------------------------------------------------------

	/**
	 * `Holder` has just blocked a blow from `Attacker` that the block took `DamageBlocked` from: tell its running self
	 * buffs that hear a block. Called by `UCataclysmAbilitySystemComponent::NoteBlocked`, the one place a resolved blow's
	 * block is told, before the block's worn rows act. Walked as `TurnAStaggerIntoDamage` walks running skills.
	 *
	 * - `StoresBlockedDamage=1` (P5, the War Shield's Braced Guard): `DamageBlocked` is added to the holder's store for
	 *   its next attack (`UCataclysmAbilitySystemComponent::StoreBlockedDamageForNextAttack`), held at the buff's
	 *   `StoreCeiling`, `StoreCapPercent` of weapon damage measured as it fills.
	 * - `ReflectsBlockedPercent=<percent>` (P6, the War Shield's Fortress): that percent of `DamageBlocked` is dealt to
	 *   `Attacker`, through `UCataclysmSkillEffects::ApplyDirectDamage` with the delivery the worn row "Reflect 20%-100%
	 *   of damage blocked back at attackers" gives its share: cannot be retaliated against, cannot critically strike,
	 *   carries no weapon sub-type, cannot leech, marked a blow returned for one taken. Not to an attacker missing, dead
	 *   or the holder itself. DIRECT DAMAGE AND NOT `UCataclysmRetaliation::Pay`, the WS4 plan's recommendation, because
	 *   retaliation has scaling stats of its own the sentence does not invoke.
	 *
	 * Nothing for a block that removed nothing.
	 */
	static void NoteBlockedByHolder(UCataclysmAbilitySystemComponent* Holder, const AActor* Attacker, float DamageBlocked);

	/**
	 * The bonus damage every hit of `Source`'s carries now from its running self buffs stating `HitBonusOfMaximumHealth`
	 * (P12, the War Fist's Unchained Fury, "Every hit deals bonus damage equal to 10% of your maximum HP"): each one's
	 * percent of `Source`'s maximum health, summed; nought with none running, or for an ability system that is not this
	 * project's own. Read by `UCataclysmSkillEffects::ApplyHit`, which adds it to every hit that is not a tick and not a
	 * share struck at an ally. Not raised by `buff_potency` (a judgement: it is bonus damage the caster deals, not a
	 * figure laid on anybody).
	 */
	static float HitBonusOfMaximumHealthFor(const UAbilitySystemComponent* Source);

	/**
	 * `buff_melee_hits_chain_metres`: "During Unchained Fury every punch also hits the nearest other enemy within 4
	 * metres for 50% damage" (Unchained Fury's skill enchantment, WAR-FST-U-1, approved by the coordinating session
	 * 2026-12-19). Flat, in metres, asked with the buff's tags. While a self buff of the striker's runs with a row of it,
	 * EVERY MELEE HIT THE STRIKER LANDS (ruled 2026-12-19: a "punch" is every melee hit the wearer lands) also strikes the
	 * nearest other living enemy within that many metres of THE STRUCK ENEMY, once, for `ChainedHitPercent` of the hit
	 * AS IT WAS DEALT: the figure the blow was sent at, Unchained Fury's own health bonus included, before the struck
	 * enemy's defences; the second enemy's own defences then apply (ruled 2026-12-19). A HIT THAT COUNTS is the one
	 * Flurry of the Dead's filter takes: landed, not evaded, not refused as immune to its attacker, not a tick, not a share
	 * struck at an ally, not the consequence of a death, not a blow returned for one taken, not an explosion at an
	 * ailment's end, not a share of an ally's blow and not a worn row's answer to an event; and not a use a minion cast in
	 * the player's name. THE CHAINED HIT IS DEALT THROUGH `UCataclysmSkillEffects::ApplyDirectDamage`, which does not
	 * reach this again, so a chained hit never chains (ruled). ONE ENEMY A HIT: the struck enemy and every enemy the same
	 * blow struck are skipped, unless the delivering skill can shotgun (`CanShotgun`), the rule Martyr's Ember's echo keeps
	 * (DEM-FST-P-3, the same delivery in Demonic, which option B allows in another element). With no such enemy within
	 * reach, nothing. The largest reach among the striker's running buffs is used. Path of Exile's Mjolnir, "Skills
	 * Chain +1 times", is the pool's source. No gameplay attribute.
	 */
	static const TCHAR* BuffMeleeHitsChainMetresStat;

	/** The chained hit's share of the hit it chains from, in percent: the row's 50. */
	static constexpr float ChainedHitPercent = 50.0f;

	/** What `BuffMeleeHitsChainMetresStat` comes to for this buff, in centimetres: nought with no row. */
	float MeleeHitsChainCmWithRows() const;

	/**
	 * For `BuffMeleeHitsChainMetresStat`: the running self buff of `Source`'s with the largest reach chains a melee hit
	 * on `Struck`, sent at `HitAsDealt`, by the skill `Delivering` (null for none). Called by
	 * `UCataclysmSkillEffects::ApplyHit` for every hit that counts; nothing with no such buff. Answers the enemy struck.
	 *
	 * @param AsTheFollowersOwn  null for a hit of `Source`'s own. For a follower's hit, which counts as `Source`'s under
	 *                           Conduit (`UCataclysmSkillEffects::SetOffTheCommandersOnHitEffects`): how a blow of that
	 *                           follower's own is delivered, naming it in `DealtBy`. THE FOLLOWER DEALS THE HALF, ruled
	 *                           by the coordinating session 2026-12-21: "the half of a follower's hit does what the
	 *                           follower's own blow does", at half the figure. So nothing of `Source`'s critical strike
	 *                           chance, penetration or weapon reaches it, what strikes back strikes the follower, and
	 *                           what `Source` leeches is paid to the follower, by the project owner's ruling of
	 *                           2026-12-20: "Leech is also an on hit effect, but it shouldn't heal you, it should heal
	 *                           your minions."
	 */
	static AActor* ChainAMeleeHit(const UAbilitySystemComponent* Source, AActor* Struck, float HitAsDealt,
								  const UCataclysmSkillTemplate* Delivering,
								  const FCataclysmHitDelivery* AsTheFollowersOwn = nullptr);

	/** How many hits this buff has chained this activation, the last chained hit's amount, and whom it struck. */
	int32 HitsChained = 0;
	float LastChainedAmount = 0.0f;
	TWeakObjectPtr<AActor> LastChainedOnto;

	/** True while this buff deals a chained hit, so nothing reached from inside it chains again. */
	bool bChainingAHit = false;

	/** Chain one hit, as `ChainAMeleeHit` describes, `ReachCm` from `Struck`. Answers the enemy struck, or null. */
	AActor* ChainTheHit(AActor* Struck, float HitAsDealt, float ReachCm, const UCataclysmSkillTemplate* Delivering,
						const FCataclysmHitDelivery* AsTheFollowersOwn);

	/** How much damage this buff has reflected at attackers for blocks, this activation. Fortress. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float BlockedDamageReflected = 0.0f;

	/** How many allies this activation laid figures on at the cast (`AllyRadius`). War Shout, Fortress, Phalanx Stance. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 AlliesHelpedAtCast = 0;

	/** Whether this activation laid its figures on `Ally` at the cast and has not yet taken them back. Read by tests. */
	bool IsHelpingAtTheCast(const AActor* Ally) const;

	/**
	 * `buff_rear_hits_after_moving_seconds`: "While Slipstream lasts, every hit you land in the 1 second after a movement
	 * skill counts as from behind" (Slipstream's skill enchantment, DEM-DAG-P-2, 2026-12-21). Seconds, asked with the
	 * buff's tags. While a buff whose rows give it runs, and no more than these seconds after the character's last
	 * Movement skill ended (`UCataclysmAbilitySystemComponent::SecondsSinceMovementSkillEnded`), every hit it lands
	 * counts as from behind wherever it stands: for the buff's own refund, for a skill's more damage from behind and for
	 * every condition that asks it. Asked by `UCataclysmSkillEffects::CountsEveryHitAsFromBehind`. A hit landed DURING the
	 * move is judged by where the character stands, since the sentence says "after". No gameplay attribute.
	 */
	static const TCHAR* BuffRearHitsAfterMovingSecondsStat;

	/** What `BuffRearHitsAfterMovingSecondsStat` comes to for this buff, in seconds: nought with no row. */
	float RearHitsAfterMovingSeconds() const;

	/** Whether a buff running on `Attacker` counts a hit it lands now as from behind. See the stat above. */
	static bool StrikesFromBehindAfterMoving(const AActor* Attacker);

	/** Draws on `User`, as a movement skill of theirs ends, what shows that each hit now counts as from behind. Nothing without such a buff. */
	static void ShowItStrikesFromBehindNow(const AActor* User);

	/**
	 * `buff_gadgets_volley_metres`: "Your Phalanx Stance makes every gadget within 10 meters fire at every enemy in its
	 * range at once" (Phalanx Stance's skill enchantment, WAR-SPR-P-1, 2026-12-21). Flat metres, asked with the buff's
	 * tags and grown by area of effect (2026-12-23). At the cast, after the buff's figures are laid on them, each of the caster's own gadgets within the metres
	 * strikes every enemy within its reach once (`ACataclysmMinion::FireVolley`, which a Machinist's timed volley already
	 * calls). A gadget that cannot act fires nothing. A GADGET THAT CASTS ONE OF THE CASTER'S SKILLS CASTS IT AT EVERY ENEMY
	 * WITHIN THAT SKILL'S REACH, at full damage, and an enemy takes damage from only one of those casts; it does so as this
	 * buff's activation ends, because nothing can be cast inside it. It starts no clock and moves none: a gadget goes on
	 * with its own attacks, its own casts and its own timed volley as before. No gameplay attribute.
	 */
	static const TCHAR* BuffGadgetsVolleyMetresStat;

	/** What `BuffGadgetsVolleyMetresStat` comes to for this buff, in centimetres, area of effect in it: nought with no row. */
	float GadgetsVolleyCm() const;

	/** How many gadgets this activation had fire a volley, and how many attacks those volleys made inside it: a gadget that
	 * casts a skill makes its own as the activation ends, and they are not counted here. Read by tests. */
	int32 GadgetsFiredAtCast = 0;
	int32 GadgetVolleyBlows = 0;

	/** Have the caster's gadgets near fire their volley, for `BuffGadgetsVolleyMetresStat`. */
	void FireTheGadgetsVolley();

	/**
	 * `buff_third_burning_hit_consumes_more_percent`: "While Ashen Edge lasts, every third hit you land on a burning enemy
	 * consumes its fire for 50% more damage" (Ashen Edge's skill enchantment, DEM-SW-P-1, 2026-12-21). Flat, the percent
	 * more, asked with the buff's tags. While a buff whose rows give it runs, each hit its holder lands on an enemy that
	 * was burning when it was struck is counted, whichever enemy it is and whatever struck it: a swing, a projectile's
	 * contact, a movement skill's path or blast, one of Flurry of the Dead's extra strikes. The third deals that much more
	 * and puts the fire out; the consumed fire then sets alight what stands near, as the buff's own `ConsumeRadius` says
	 * of any fire consumed while it lasts. A HIT THAT COUNTS is the one Flurry of the Dead's filter takes
	 * (`UCataclysmSkillEffects::ApplyHit`), with its extra strikes let through: not evaded, not a tick, not an aura's
	 * pulse (the owner, 2026-12-21: neither is a hit), and not a gadget's, a trap's or a minion's. A HIT OF A SKILL THAT
	 * PUTS THE FIRE OUT ITSELF counts, though the fire is gone before its blow lands (`SpendAFireTakenFrom`): Quench,
	 * Flashpoint, Touch Off and Extinction. UNDER THE RITUALIST'S CONDUIT KEYSTONE the own blow of whatever fights for
	 * the holder, a minion, a gadget or an enemy it has taken, is counted, deals the more as the third and puts the fire
	 * out, since every on-hit effect of the holder's fires for it (the owner, 2026-12-20): asked in `ApplyHit` for a
	 * taken enemy and in `ACataclysmMinion::DeliverBlowTo` for the others. The count starts at nought on every cast. No
	 * gameplay attribute.
	 */
	static const TCHAR* BuffThirdBurningHitConsumesStat;

	/** The sentence's "every third hit". */
	static constexpr int32 BurningHitsToConsume = 3;

	/** What `BuffThirdBurningHitConsumesStat` comes to for this buff, as a percent: nought with no row. */
	float ThirdBurningHitMorePercent() const;

	/**
	 * The buff that counts a hit `Attacker` lands on `Target` now, made with `Skill`: one running on it, or on the
	 * commander its hits count as (`UCataclysmCommand::CommanderCountedFor`). Null when none does, when the enemy is not
	 * burning and `Skill` did not put its fire out for this blow, and for an aura's pulse. Asked ONCE a hit and BEFORE
	 * it, since the hit may light or kill what it strikes and a fire the skill took answers for one blow.
	 */
	static UCataclysmSelfBuffSkill* CountingBurningHits(const AActor* Attacker, const AActor* Target,
														const UGameplayAbility* Skill);

	/** Whether the next burning hit landed is the one that consumes. */
	bool NextBurningHitConsumes() const { return BurningHitsCounted + 1 >= BurningHitsToConsume; }

	/** What the consuming hit's damage is multiplied by: 1.5 at 50% more. */
	float ConsumingHitMultiplier() const { return 1.0f + ThirdBurningHitMorePercent() / 100.0f; }

	/**
	 * A hit on a burning enemy landed. `bConsumes` is what `NextBurningHitConsumes` said before it: the hit then puts the
	 * fire out and the count starts again; any other is counted. `HitDamage` is what the hit was sent with, for the burn
	 * the spreading fire lays. Answers whether a fire was consumed.
	 */
	bool NoteBurningHitLanded(AActor* Target, float HitDamage, bool bConsumes);

	/** The burning hits counted since the last fire consumed, and how many fires this activation's hits consumed. */
	int32 BurningHitsCounted = 0;
	int32 FiresConsumedByHits = 0;

	/** How many enemies the last fire consumed by a hit set alight. Read by tests. */
	int32 LastConsumedFireLit = 0;

	/**
	 * `buff_kills_add_seconds_not_fervour`: "While Cold Blood lasts your kills give no Fervour; instead each adds 1 second
	 * to Cold Blood, up to 12 seconds" (Cold Blood's skill enchantment, DTH-SW-P-4, 2026-12-21). Flat seconds, asked with
	 * the buff's tags. While a buff whose rows give it runs, every kill credited to its holder adds the seconds and pays
	 * no Fervour: not the kill generator's, not a skill's own `KillFervour`, not a node's row on a kill, and not Fed by
	 * the Fallen's for an enemy the holder killed itself. A kill another character made near the holder still pays Fed by
	 * the Fallen. The buff is never made longer than `MostSecondsWithKills` in all by this; one that already lasts longer
	 * is left as it is and gains nothing. No gameplay attribute.
	 */
	static const TCHAR* BuffKillsAddSecondsNotFervourStat;

	/** The sentence's "up to 12 seconds": the longest a kill makes the whole buff. */
	static constexpr float MostSecondsWithKills = 12.0f;

	/** What `BuffKillsAddSecondsNotFervourStat` comes to for this buff, in seconds: nought with no row. */
	float SecondsAKillAddsNotFervour() const;

	/** The buff running on this ability system that takes its kills for time instead of Fervour, or null. */
	static UCataclysmSelfBuffSkill* TakingKillsForTime(const UAbilitySystemComponent* AbilitySystem);

	/**
	 * The share of health, in per cent, below which every blow of this ability system's kills while its self buffs run: the
	 * Void Fist's Appetite (`EveryBlow=1` with `KillsBelowPercent`), and nought with none running. Asked by
	 * `UCataclysmEating::LimitPercent`, since the owner accepted on 2026-12-21 that the two shares are added.
	 */
	static float ShareEveryBlowKillsBelow(const UAbilitySystemComponent* AbilitySystem);

	/**
	 * The eater `Eater` ate `Eaten`, which still had `Health`: pass that on as a kill of each running buff that kills below a
	 * share would, for a buff whose row says so (`KillBelowPassesHealthWithinMetresStat`). Called by `UCataclysmEating`, whose
	 * limit holds that share and so eats before the buff could kill. Nothing for a buff with no such row.
	 */
	static void PassOnTheHealthOfTheEaten(const UAbilitySystemComponent* Eater, const AActor* Eaten, const FVector& Where,
										  float Health);

	/** A kill credited to the holder: add its seconds to this buff. See `BuffKillsAddSecondsNotFervourStat`. `Slain` is only drawn, and may be null. */
	void LengthenForAKill(const AActor* Slain = nullptr);

	/**
	 * `buff_end_quick_short_grip_seconds`: "When Grim Reach ends, your grip slides back: for 5 seconds your attacks reach
	 * 2 meters less and are 40% faster" (Grim Reach's skill enchantment, DTH-SPR-P-4, 2026-12-21). Flat seconds, asked
	 * with the buff's tags as the buff ends, however it ends, unless its holder is dead; a death takes it off. For those
	 * seconds the holder has 40% increased attack speed (`attack_speed`) and its melee attacks reach 2 metres less
	 * (`melee_reach_centimetres`), never less than half a skill's own reach, the floor every shortened reach has. The two
	 * run their whole time whatever is cast meanwhile, Grim Reach again included, whose own 3 metres then add to them. A
	 * second end inside the seconds starts them again and does not add a second pair. No gameplay attribute.
	 */
	static const TCHAR* BuffEndQuickShortGripSecondsStat;

	/** The sentence's "2 meters less" and "40% faster". */
	static constexpr float ShortGripLessReachCm = 200.0f;
	static constexpr float ShortGripIncreasedAttackSpeed = 40.0f;

	/** What `BuffEndQuickShortGripSecondsStat` comes to for this buff, in seconds: nought with no row. */
	float QuickShortGripSeconds() const;

	/**
	 * `buff_end_drags_within_metres` and `buff_end_knocks_down_seconds`: "When Weight ends, every enemy within 6 meters is
	 * dragged to your feet and knocked down for 1 second" (VOI-HAM-P-1, approved by the owner 2026-12-23). However the buff
	 * ends, but not by its holder's death. Dragged the whole way, then knocked down. A Boss is dragged, as by every pull, and
	 * not knocked down, as by every knockdown. No gameplay attribute.
	 */
	static const TCHAR* BuffEndDragsWithinMetresStat;
	static const TCHAR* BuffEndKnocksDownSecondsStat;

	/**
	 * `store_bursts_at_end_within_metres`: "When Swallowed Light ends, what is left in its store bursts out: every enemy within
	 * 6 meters takes that much damage" (VOI-GS-P-1, approved by the owner 2026-12-23). However the buff ends, but not by its
	 * holder's death. Each takes the whole of it, not a share. NOT A HIT, a judgement: the store has been through the damage
	 * calculation once, and the sentence says "takes damage" and not "is struck". The store's own cap, twice weapon damage, is
	 * the limit. No gameplay attribute.
	 */
	static const TCHAR* StoreBurstsAtEndWithinMetresStat;

	/**
	 * `hits_again_passes_on_within_metres`: "If an enemy dies before Hollow Edge's second hit reaches it, that hit lands on the
	 * nearest enemy within 6 meters instead" (VOI-DAG-P-1, approved by the owner 2026-12-23). For a buff stating
	 * `HitsAgainPercent`. When the second hit is due, measured from where the dead one was last seen alive. The blow that killed
	 * it has a second hit too. No gameplay attribute. Read by `UCataclysmAbilitySystemComponent::RepeatThisHitLater`.
	 */
	static const TCHAR* HitsAgainPassesOnWithinMetresStat;

	virtual void LengthenWhatIsLeft(float Seconds) override { LengthenBy(Seconds); }

	/**
	 * `buff_swallows_a_shot_within_metres` and `buff_swallowed_shot_stores_percent`: "While Swallowed Light lasts, it also
	 * swallows an enemy projectile that comes within 3 meters of you, at most one each second: it does not hit you, and 40% of
	 * its damage goes into the store" (VOI-GS-P-2, approved by the owner 2026-12-23). The nearest shot of those in reach. ITS
	 * DAMAGE IS WHAT IT WAS SENT WITH, its firer's weapon damage at the shot's percent and before the holder's armour, a
	 * judgement: it never arrives, so nothing has been taken off it. Swallowed with a full store too. Diablo III's Black Hole
	 * absorbs projectiles in the same way. No gameplay attribute.
	 */
	static const TCHAR* BuffSwallowsAShotWithinMetresStat;
	static const TCHAR* BuffSwallowedShotStoresPercentStat;

	/** "At most one each second". */
	static constexpr float SecondsBetweenSwallowedShots = 1.0f;

	/** How many shots this use has swallowed. Read by tests. */
	int32 ShotsSwallowed = 0;

	/** The handles of the lines the short grip laid on its holder, the reach and the speed. Read by tests. */
	TArray<int32> ShortGripLines;

	/** And what is seen of it. */
	TArray<TWeakObjectPtr<UObject>> ShortGripLooks;

	/** Take the short grip off its holder now, its seconds run or not. A death calls it, as it clears every other
	 *  temporary figure (`UCataclysmAbilitySystemComponent::ClearWhatDeathEnds`). Nothing when none is on. */
	void LetTheShortGripGo();

	/**
	 * `buff_planted_as_banner_metres`: "Your War Shout plants your greatsword's banner where you shout for its 10 seconds:
	 * you and your allies (minions) within 6 meters of the banner get the full bonus, and nobody gets it anywhere else"
	 * (War Shout's skill enchantment, WAR-GS-P-2, approved by the coordinating session 2026-12-19). Flat, in metres, asked
	 * with the buff's tags at the press. Above nought, the banner stands where the use is cast (`CastOrigin`) for as long
	 * as the buff runs, and its reach is drawn on the floor as a ring in the War colour
	 * (`ACataclysmTelegraphMarker::ShowAuraRing`): every system needs a basic UI, and no new art is made (ruled
	 * 2026-12-19). At the cast and every `BannerCheckEverySeconds` after (`TendTheBanner`), measured from the banner:
	 * - THE CASTER holds the `Grants` while it stands within reach, and does not while it stands outside
	 *   (`LayGrants`, `LiftGrants`);
	 * - EACH ALLY within reach (`UCataclysmTargeting::FindAlliesInSphere`, the caster's minions among them) holds the
	 *   WHOLE bonus, not the row's `AllySharePercent`, laid as the cast lays an ally's share (`HelpOneAlly`), for the
	 *   seconds the buff has left; an ally that leaves the reach, or dies, gives it back (`LetOneAllyGo`), and takes it
	 *   again when it comes back (ruled 2026-12-19: re-checked as they move).
	 * The row's own `AllyRadius` round the caster is not used while the banner stands. Path of Exile's War Banner and
	 * Dread Banner place a banner whose aura reaches only those inside its radius (poedb.tw/us/War_Banner, read
	 * 2026-12-19). No gameplay attribute.
	 */
	static const TCHAR* BuffPlantedAsBannerMetresStat;

	/** How often a banner asks who stands within its reach. */
	static constexpr float BannerCheckEverySeconds = 0.25f;

	/** The banner ring's colour when the War colour cannot be read: sRGB hex, no hash. */
	static const TCHAR* const BannerRingFallbackHex;

	/** What `BuffPlantedAsBannerMetresStat` comes to for this buff, in centimetres, area of effect in it: nought with no row. */
	float BannerReachCmWithRows() const;

	/** Whether this use planted a banner, where, how far it reaches, and whether the caster stands within it. */
	bool bBannerThisUse = false;
	FVector BannerAt = FVector::ZeroVector;
	float BannerReachCm = 0.0f;
	bool bCasterAtTheBanner = false;

	/** The ring drawn at the banner's reach, while it stands. Read by tests. */
	TWeakObjectPtr<ACataclysmTelegraphMarker> BannerRing;
	/** And what stands there in its place, for a skill that has a banner of its own (`ECataclysmVisualMoment::Open`). */
	TArray<TWeakObjectPtr<UObject>> BannerLooks;
	/** A shout is seen going out so long after the press: its user turns the sword over first. */
	static constexpr float ShoutIsSeenAfterSeconds = 0.4f;

	/** Asks every `BannerCheckEverySeconds` who stands within the banner's reach. */
	FTimerHandle BannerTimer;

	/** Draw the banner's ring, tend it once and start asking. Called once, from `ActivateAbility`. */
	void RaiseTheBanner();

	/** Lay or lift the caster's grants, and help or let go of each ally, by who stands within the banner's reach now. */
	void TendTheBanner();

	/** Stop asking and take the ring away. From `EndAbility`, however the buff ends. */
	void TakeDownTheBanner();

	/** The maximum health this activation added to `Ally` at the cast (`GadgetHealthPercent`), or nought. Read by tests. */
	float HealthAddedTo(const AActor* Ally) const;

	/**
	 * THE WAR WEAPON SKILLS' SLICE WS4c (issue #2972, P18): the traps this activation left in a ring at the cast, for a
	 * row stating `LeavesTrapsInARing`, in the order laid (the first along the aim). Emptied as each cast begins. Read by
	 * `EndAbility` for `TrapMagnitudeWhileBuffRuns` and `TrapsGoOffAtEnd` (P19, P20), and by tests.
	 */
	TArray<TWeakObjectPtr<ACataclysmMinion>> RingTrapsThisCast;

	/**
	 * Where the `Index`th of this row's `LeavesTrapsInARing` traps goes round `Centre`: on a circle of `RingRadius`, the
	 * first along `Facing` (along the floor), the rest evenly spaced going round. Public and static so a test can check
	 * the spacing without a cast. `Facing` of no length is read as +X.
	 */
	static FVector RingTrapPoint(const FVector& Centre, const FVector& Facing, float RadiusCm, int32 Index, int32 Count);

	/**
	 * How many of the traps this activation left in its ring still stand (P18). Read by tests.
	 */
	int32 RingTrapsStanding() const;

	// ----------------------------------------------------------------------
	// The War weapon skills' slice WS4d (issue #2972): Smoke Bomb's cloud (P14) and Shield Wall's wall (P13).
	// ----------------------------------------------------------------------

	/**
	 * P14: the ground zone this activation laid at its caster's feet, for a row stating `GroundRadius` and
	 * `GroundDuration`, or null when it laid none or the zone has gone. A SELF BUFF STATING GROUND LAYS ITS `Effect`
	 * THROUGH THAT GROUND, on the enemies standing in it, and NOT ON ITS CASTER (`ActivateAbility`). The War Dagger's
	 * Smoke Bomb, "creating a cloud that Cripples enemies in it by 40% for 3 seconds". Read by tests.
	 */
	ACataclysmGroundZone* CloudLaidThisCast() const;

	/**
	 * P13: the wall this activation raised for a row stating `Terrain=Wall`, or null when it raised none or the wall has
	 * gone. Read by tests.
	 */
	ACataclysmTerrain* WallRaisedThisCast() const;

	/**
	 * How far in front of the caster a self buff's wall stands, along the aim, in centimetres: its middle 1 m out, so the
	 * wall's near face (`ACataclysmTerrain`'s 1 m thickness) is half a metre from the caster. Shield Wall's "Plant your
	 * shield firmly in the ground", a JUDGEMENT of slice WS4d (the WS4 plan's 1 m in front, ruled with the plan).
	 */
	static constexpr float WallStandsOffCm = 100.0f;
	/** How high the models of the wall stand, chest-high: what stops above it is seen stuck this high. Its blocks stand 4 metres. */
	static constexpr float WallIsSeenToCm = 110.0f;

	/**
	 * How far behind its wall a self buff's shelter reaches, in centimetres: 5 m. Shield Wall's "all allies behind it", a
	 * JUDGEMENT of slice WS4d (the WS4 plan's "up to 5 m behind its line").
	 */
	static constexpr float WallShelterDepthCm = 500.0f;

private:
	/**
	 * P13: for a row stating `Terrain=Wall`, raise the wall at the cast: `TerrainSize` long (the row's own figure, not
	 * widened by area of effect, as a wall's length never is), ACROSS the aim with its middle `WallStandsOffCm` in front
	 * of where the use is cast, standing `TerrainDuration` (through `LeaveTerrainAlong`, so a wall's life is lengthened
	 * and shortened as every terrain's is); and for a row stating `WallSheltersPercent`, tell it to shelter whoever stands
	 * behind it (`ACataclysmTerrain::ShelterBehind`). The aim is the caster's facing when there is no aim to read. The
	 * wall stands its own life, whatever happens to the buff. Nothing for a row stating no wall.
	 */
	void RaiseItsWall();

	/**
	 * Shows the buff on whom it helps (`Sheltered`), for a skill with a look for it: each ally it has given its figures, and whoever of the
	 * user's side stands behind its wall. Takes it off whoever it no longer does. ASKS AGAIN BY ITSELF twice a second while that may change,
	 * which is for as long as the wall stands, even after the buff.
	 */
	void DrawWhoItShelters();
	static constexpr float ShelterDrawnEverySeconds = 0.5f;
	FTimerHandle ShelterDrawTimer;
	TMap<TWeakObjectPtr<AActor>, TArray<TWeakObjectPtr<UObject>>> ShownOnItsSide;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;

	/** What `CloudLaidThisCast` and `WallRaisedThisCast` answer. */
	TWeakObjectPtr<ACataclysmGroundZone> CloudThisCast;

	/** The cloud in the skill's own look, for one that has one: it rolls out as the pot breaks, or at once when that was thrown. */
	void ShowTheCloud(bool bThrown);
	TWeakObjectPtr<ACataclysmTerrain> WallThisCast;

	/** Lay this row's ring of traps at the cast (P18), into `RingTrapsThisCast`. Nothing for a row stating none. */
	void LeaveTrapsInARing();

	/** Set this use's buff on the enemy a row of `BuffSetOnEnemyWithinMetresStat` picks, if one stands in reach. */
	void SetOnTheAimedEnemy();

public:
	/**
	 * `buff_ring_on_aimed_enemy_metres`: "Your Death by a Thousand Cuts lays its ring of mines around the enemy nearest
	 * your cursor within 8 metres instead of around you" (WAR-DAG-U-7, approved by the coordinating session 2026-12-14).
	 * Flat, in metres, asked with the skill's tags. Above nought, the ring is centred on the enemy nearest the aimed point
	 * within that many metres of the caster, and on the caster when there is none (ruled), as Reaping Hour's strike is
	 * (`UCataclysmStrikeSkill::SwingApex`). No gameplay attribute.
	 */
	static const TCHAR* BuffRingOnAimedEnemyMetresStat;

	/** What `BuffRingOnAimedEnemyMetresStat` comes to for this skill, in centimetres. */
	float RingOnAimedEnemyCmWithRows() const;

	/** Where this use's ring was centred. Read by tests. */
	FVector RingCentreThisCast = FVector::ZeroVector;

	/**
	 * `buff_leaps_metres`: "Unbroken leaps you to a point within 8 meters and plants you there" (Unbroken's skill
	 * enchantment, DEM-GS-P-6, accepted by the coordinating session 2026-12-14). Flat, in metres, asked with the skill's
	 * tags. Above nought, the cast moves its caster to the aimed point clamped to that many metres (`ThrownLandingWithin`,
	 * as Smoke Bomb's thrown cloud lands) BEFORE THE BUFF IS GRANTED, which is the sentence's order: leaps, then plants.
	 * THE SAME MOVE SMOKE BOMB'S BLINK MAKES (`BlinkTheCasterTo`): swept, so a wall stops it, through enemy bodies as every
	 * Leap and Blink of the player's passes, and noted as an instant relocation, so nothing that counts steps counts it as
	 * one. A Leap of the player's is this same instant swept move (`UCataclysmMovementSkill::ActivateAbility`). A gadget's
	 * free repeat leaps nobody, as it blinks nobody. No gameplay attribute.
	 */
	static const TCHAR* BuffLeapsMetresStat;

	/** What `BuffLeapsMetresStat` comes to for this skill, in centimetres: nought with no row. */
	float LeapsCmWithRows() const;

	/** Where this use's caster stood before and after its leap; equal when it did not leap. Read by tests. */
	FVector LeaptFromThisCast = FVector::ZeroVector;
	FVector LeaptToThisCast = FVector::ZeroVector;

	/**
	 * `buff_set_on_enemy_within_metres`: "Hemlock can be flicked onto an enemy within 8 meters instead: for 6 seconds
	 * every blow that lands on it, from you, your minions or your allies, rolls 100% Poison chance on it" (Hemlock's
	 * skill enchantment, DTH-FST-P-3, accepted by the coordinating session 2026-12-19). Flat metres, asked with the
	 * skill's tags. Above nought, and for a buff that lays a stated ailment with every blow (`Ailment` with `EveryBlow`),
	 * the cast picks the enemy within that many metres of where it is cast that stands nearest the aim, as Death by a
	 * Thousand Cuts' ring picks (`RingOnAimedEnemyCmWithRows`). That enemy holds the buff for as long as it lasts instead
	 * of the caster: every blow that lands on it, from any striker, rolls a 100% chance of the stated ailment, the
	 * striker's ailment from that blow (`UCataclysmAilments::AddChancesSetOn`), and the caster's own blows lay nothing
	 * of the buff's. With no enemy within reach the buff is the caster's, as it is without the row. No gameplay
	 * attribute.
	 */
	static const TCHAR* BuffSetOnEnemyWithinMetresStat;

	/** What `BuffSetOnEnemyWithinMetresStat` comes to for this skill, in centimetres: nought with no row. */
	float SetOnEnemyCmWithRows() const;

	/** The enemy this use's buff was set on; null when it is the caster's. Read by tests. */
	TWeakObjectPtr<AActor> SetOnEnemyThisCast;

	/** The ailment this buff lays with every blow of its holder (Hemlock, Unchained Fury); null for one that lays none. */
	const FCataclysmAilmentKind* AilmentOfEveryBlow() const;

	/** What that enemy wears for as long as it holds the buff (`Cursed`). */
	TArray<TWeakObjectPtr<UObject>> LooksOnThatEnemy;

	/**
	 * `blows_throw_instead_of_drag_metres`: "While Death Grip lasts, your blows throw what they hit 1 meter away instead,
	 * each throw within 5 seconds of the last on the same enemy going half as far, and an enemy thrown into a wall or
	 * obstacle takes 100% weapon damage" (Death Grip's skill enchantment, DTH-WHP-P-6, accepted by the coordinating
	 * session 2026-12-19), with `ThrownIntoWallDamagePercentStat` on the same row. Flat metres, asked with the skill's
	 * tags. Above nought, a buff whose blows pull or drag what they hit knocks it back that far from the holder instead
	 * (`UCataclysmSkillEffects::ApplyKnockback`), through the same displacement rule every pull meets, so a throw within
	 * five seconds of the last on the same enemy goes half as far. The buff's holds, a knockdown or a pin a row adds,
	 * are laid as before (`ApplyForcedMovementTo` with its displacements replaced). No gameplay attribute.
	 */
	static const TCHAR* BlowsThrowInsteadOfDragMetresStat;

	/**
	 * `thrown_into_wall_damage_percent`: the impact of the same row. Flat per cent of weapon damage, asked with the
	 * skill's tags. A throw that something solid stops short, "a wall, a pillar, another body that blocks, or ground
	 * rising too steeply", strikes the thrown enemy once for it, as Haymaker's impact strikes (`StrikeTheWallImpact`):
	 * through `ApplyHit`, so the impact is not a landed blow and throws nothing again. No gameplay attribute.
	 */
	static const TCHAR* ThrownIntoWallDamagePercentStat;

	/** What `BlowsThrowInsteadOfDragMetresStat` comes to for this skill, in centimetres: nought with no row. */
	float ThrowsInsteadOfDragCmWithRows() const;

	/** What `ThrownIntoWallDamagePercentStat` comes to for this skill: nought with no row. */
	float ThrownIntoWallPercentWithRows() const;

	/**
	 * `buff_blows_throw_the_near_within_metres` and `buff_blows_throw_the_near_metres`: "While Long Dark lasts, each hit on an
	 * enemy within 5 meters throws it 3 meters away from you. Each throw within 5 seconds of the last on the same enemy goes half
	 * as far" (VOI-SPR-P-1, approved by the owner 2026-12-23). The second sentence is the rule every displacement meets. The
	 * distance is measured from the buff's holder to the enemy's middle, as it stands once the blow has landed. No gameplay
	 * attribute.
	 */
	static const TCHAR* BuffBlowsThrowTheNearWithinMetresStat;
	static const TCHAR* BuffBlowsThrowTheNearMetresStat;

	/**
	 * `buff_press_again_blow_percent_per_second`: "Battle Rage can be used again while it runs: doing so ends it with one
	 * axe blow on the nearest enemy within 4 metres, dealing 25% weapon damage for each second the rage had left"
	 * (Battle Rage's skill enchantment, WAR-AXE-P-6, accepted by the coordinating session 2026-12-19). Flat, in percent,
	 * asked with the skill's tags. Above nought, a press of the key while the buff runs, made after the key came up
	 * (`InputPressed`), strikes the nearest living enemy within `PressAgainBlowReachCm` of the caster once, as an
	 * ordinary hit of the holder's with the skill's tags and its own critical strike chance (as a crow's strike is,
	 * `CriticalStrikeLanded`), for this many percent of weapon damage times the seconds left on `FinishTimer`, and then
	 * ends the buff as its time running out would. FREE, AND THE COOLDOWN IS LEFT AS IT WAS: a press while a use runs
	 * reaches `InputPressed` and not the cooldown (`UCataclysmAbilitySystemComponent::ProcessAbilityInput`, the ruling of
	 * 2026-12-14). WITH NO ENEMY IN REACH THE PRESS DOES NOTHING and the buff goes on (ruled 2026-12-19). No gameplay
	 * attribute.
	 */
	static const TCHAR* BuffPressAgainBlowPercentPerSecondStat;

	/** The row's "within 4 metres". */
	static constexpr float PressAgainBlowReachCm = 400.0f;

	/** What `BuffPressAgainBlowPercentPerSecondStat` comes to for this skill: nought with no row. */
	float PressAgainBlowPercentPerSecond() const;

	/** The enemy this use's press struck, and the percent of weapon damage it was struck for. Read by tests. */
	TWeakObjectPtr<AActor> PressAgainStruck;
	float PressAgainBlowPercent = 0.0f;

	/**
	 * The key went down again while the buff runs. ONE OVERRIDE FOR TWO ROWS: a buff held as an aura
	 * (`BuffHeldAsAuraStat`) is turned off by a press after a release, and that press does nothing else; any other running
	 * buff answers a press after a release as `BuffPressAgainBlowPercentPerSecondStat` says.
	 */
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
							  const FGameplayAbilityActivationInfo ActivationInfo) override;

	/** The key came up: a later press is a second press, for both rows. Every frame the key is held is a press. */
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
							   const FGameplayAbilityActivationInfo ActivationInfo) override;

private:
	/** The skill and use of the blow `NoteBlowLandedInUse` is telling, for the length of that call. */
	const UGameplayAbility* SpendingSkillNow = nullptr;
	int32 SpendingUseNow = 0;

	/** And the ailment that blow's row states, where its skill is gone (`BlowStates`). */
	FString AilmentOfTheBlowNow;

	/** The attack this buff has already been shown at, so that one attack on many enemies shows it once. */
	TWeakObjectPtr<const UGameplayAbility> AttackShownOf;
	int32 AttackShownInUse = 0;

	/** The use whose struck enemies `StruckInEchoUse` holds, and those enemies, directly or by an echo. */
	TWeakObjectPtr<const UGameplayAbility> EchoUseSkill;
	int32 EchoUseNumber = 0;
	TArray<TWeakObjectPtr<AActor>> StruckInEchoUse;

	/**
	 * For `StoreSpendStrikesNearestOtherMetresStat`: note what the spending use has struck, then deal `Amount` to the
	 * nearest living enemy within reach of `Struck` that it has not, unless the spending skill can shotgun.
	 */
	void EchoTheSpend(AActor* Struck, float Amount);

	/**
	 * Move the caster to `Where` as a self buff's blink is made: through enemy bodies when the caster clears them
	 * (`UCataclysmMovement::ClearsBodies`), swept either way so a wall stops it, and noted as an instant relocation. Smoke
	 * Bomb's blink into its thrown cloud (WAR-DAG-P-4) and Unbroken's leap (DEM-GS-P-6) both make it.
	 */
	void BlinkTheCasterTo(const FVector& Where);

	/**
	 * As the buff ends, however it ends: the ring's traps still standing are set back to their ailment's normal damage
	 * (P19), then set off where they stand (P20), each as its row states. After the grants are lifted.
	 */
	void EndTheRing();

	/**
	 * Set off each trap of `Ring` still standing where it stands (`ACataclysmMinion::GoOffWhereItStands`), and answer how
	 * many went off. Static, so the next tick's set-off `EndTheRing` defers under a locked ability list holds nothing of
	 * this instance. `Named` is the skill's name, for the log.
	 *
	 * `Together` IS THE RING'S RECORD OF WHOM ITS TRAPS HAVE STRUCK (`FCataclysmStruckOnce`, the shotgun stat ruled
	 * 2026-12-05), handed to each trap as it goes off (`ACataclysmMinion::WentOffTogetherWith`), so an enemy in reach of
	 * several of them is struck by the first. Null for a skill that can shotgun: every trap strikes every enemy in reach.
	 */
	static int32 SetOffTheRing(const TArray<TWeakObjectPtr<ACataclysmMinion>>& Ring, const FString& Named,
							   const TSharedPtr<FCataclysmStruckOnce>& Together = TSharedPtr<FCataclysmStruckOnce>());

	/**
	 * The allies near the caster at the cast, for a row stating `AllyRadius` (P7, P8): the caster's own gadgets within it
	 * for `AllyGadgetsOnly=1`, every ally within it of where the use is cast otherwise, never the caster and never one
	 * refusing buffs from allies. On each: increased damage on its own ability system (`AllyIncreasedDamage`, plus
	 * `AllySharePercent` of the row's shared damage grants), a placed stack of `ArmourIncreased` (that share of the
	 * shared armour grants) and one of `DamageTakenLess` (`AllyDamageTakenLess`), each for `Lasts` seconds, and for a
	 * gadget its maximum and current health raised by `GadgetHealthPercent`. Every figure is raised by the caster's
	 * `buff_potency`, as a `Grants` figure is (a judgement). Called once, from `ActivateAbility`; `LetAlliesGo` takes it
	 * all back, from `EndAbility`.
	 */
	void HelpAlliesAtTheCast(float Lasts);
	void LetAlliesGo();

	/** What `HelpAlliesAtTheCast` laid on one ally, to be taken back. */
	struct FHelpedAtTheCast
	{
		TWeakObjectPtr<AActor> Ally;
		int32 DamageHandle = 0;
		bool bPlacedStacks = false;
		float HealthAdded = 0.0f;
	};
	TArray<FHelpedAtTheCast> HelpedAtTheCast;

	/** The figures laid on one ally, each raised by the caster's `buff_potency`, at a share of the shared grants. */
	struct FAllyFigures
	{
		float Damage = 0.0f;
		float Armour = 0.0f;
		float Less = 0.0f;
		float HealthShare = 0.0f;
	};

	/**
	 * The figures `HelpAlliesAtTheCast` lays on each ally, with `SharePercent` of the shared `Grants`: the row's
	 * `AllySharePercent` at the cast, the whole at War Shout's banner (WAR-GS-P-2).
	 */
	FAllyFigures AllyFiguresAt(float SharePercent) const;

	/** Lay `Figures` on `Ally` for `Lasts` seconds and remember it, as the cast does. False for one not helped. */
	bool HelpOneAlly(AActor* Ally, const FAllyFigures& Figures, float Lasts);

	/** Take back what was laid on one ally. Does not remove it from `HelpedAtTheCast`. */
	void LetOneAllyGo(const FHelpedAtTheCast& Helped);

	/** The keys this buff's stacks on its allies are placed under: one a skill, so a second cast refreshes its own. */
	FName AllyArmourStackKey() const;
	FName AllyDamageTakenStackKey() const;

	/** The caster's handle for the stagger bonus, and the ability system it is on. Nought and empty while none is on. */
	int32 StaggerBonusHandle = 0;
	TWeakObjectPtr<UAbilitySystemComponent> StaggerBonusHolder;

	/** Ends the stagger bonus after the row's seconds. */
	FTimerHandle StaggerBonusTimer;

	void Finish();

	/** Whether this use's key has come up since the cast, so a press is a second press. */
	bool bKeyReleasedThisUse = false;

	/**
	 * Lay each entry of the row's `Grants` on the caster, raised by its `buff_potency`: `damage` through
	 * `UCataclysmAbilitySystemComponent::AddStatModifier`, beside the More damage `GrantIncrease` lays, and every other
	 * stat through `AddSkillBuffStatLine`, which the gear refresh gathers. W6, the War weapon skills (issue #2972).
	 * Nothing for a row stating none. `LiftGrants` takes every one off, from `EndAbility`, however the buff ends.
	 *
	 * EVERY FIGURE IS WORKED OUT BEFORE ANY IS LAID, because laying a stat line runs the gear refresh, which writes the
	 * caster's whole stat line again, and the second figure must be asked of the same `buff_potency` as the first.
	 */
	void LayGrants();
	void LiftGrants();

	/**
	 * A kill by the caster while this buff runs, for a row stating `KillRefreshesDuration=1`: the time left goes back to
	 * the whole of this cast's duration (`LastsThisCast`). The War Axe's Battle Rage, "Each kill during the rage resets
	 * the duration" (issue #2972). Called from `NoteKill`, beside Butcher's Heat's `DurationPer`.
	 */
	void RefreshDurationForAKill();

	/**
	 * WHAT IT SHOWS ON THE BODY BEGINS ANEW, for `Seconds` more, because something befell the buff: a kill gave it its time back, a stagger was turned
	 * aside. Nothing for one that a trap or a gadget gave.
	 */
	void ShowItAnew(float Seconds);

	/** The handles `LayGrants` was given: damage modifiers, and stat lines. Empty while none is laid. */
	TArray<int32> GrantDamageHandles;
	TArray<int32> GrantLineHandles;

	/**
	 * This cast's whole duration, after `skill_duration` and `buff_duration`: what `RefreshDurationForAKill` puts the
	 * time left back to. Nought while the buff is down.
	 */
	float LastsThisCast = 0.0f;

	/** Put the increase on the caster. Does nothing when there is none to grant. */
	void GrantIncrease();

	/** Take it off again. Safe to call when nothing was granted. */
	void RevokeIncrease();

	/**
	 * How many units this buff's `ScalingSource` is worth right now.
	 *
	 * `Burning` is the count taken at the cast; `Kill` is the running tally.
	 * Every other source answers zero, so a buff naming one grants nothing
	 * rather than a figure taken from the wrong thing.
	 *
	 * AND `Fervour`, SINCE ISSUE #2885 SLICE DS3, the Death draft's N7: the whole
	 * points of Fervour counted as held now, read again each time that moves
	 * (`RecountItsUnits`). The Sword's Cold Blood: "your hits deal 1%
	 * more damage for every 4 Fervour you hold".
	 */
	int32 ScalingCount() const;

	/** How large the fire on the user's weapon and shoulders is for so many units: a half more for four, and no larger after eight. */
	static float FlameSizeFor(int32 Units);
	void SizeItsFlames();

	/**
	 * Shows its looks as full as what it holds (`FCataclysmSkillVisuals::SetStrength`): the store, as a share of the most it may hold, or the
	 * units counted for its bonus, full at eight as the flames are, and at a hundred for Fervour. Nothing for a buff that holds and counts nothing.
	 */
	void ShowHowFullItIs() const;

	/** The same figure, or nothing for a buff that holds and counts nothing. */
	TOptional<float> HowFullItIs() const;

	virtual float HowFullItsBlowIs() const override { return HowFullItIs().Get(1.0f); }

	/** How wide the floor breaks where a row's leap plants the user. */
	static constexpr float StampsRadiusCm = 170.0f;

	/** What this buff shows on an enemy that is held, begun again at every repeat; for one that acts on the pinned alone (Held Fast). */
	void ShowOnThePinned(AActor& Held) const;

	/** What `ScalingCount` answered when the bonus was last put in place. See `RecountItsUnits`. */
	int32 UnitsGranted = 0;

	/** What one source counts, for `ScalingCount`, which sums it over every source listed. Issue #3098. */
	int32 ScalingCountOf(const FString& Source) const;

	/**
	 * Follow the Fervour held while a buff scaling by it runs: bind `FervourChanged` to the pool's change. Issue #2885,
	 * N7. `StopWatchingTheFervourHeld` unbinds it, from `EndAbility`, however the buff ends.
	 */
	void WatchTheFervourHeld();
	void StopWatchingTheFervourHeld();

	/**
	 * The pool moved while a buff scaling by `Fervour` runs: count it again (`RecountItsUnits`). The bonus is put back
	 * rather than adjusted, as `NoteKill` and `SecondPassed` put theirs back. Issue #2885, N7.
	 */
	void FervourChanged(const FOnAttributeChangeData& Change);

	/** The binding `WatchTheFervourHeld` made, and the ability system it was made on. Empty while none is made. */
	FDelegateHandle FervourChangedHandle;
	TWeakObjectPtr<UAbilitySystemComponent> FervourWatched;

	/**
	 * The world's time this buff last struck for a critical strike, or below nought for none this activation. Issue
	 * #2885, C2: `CriticalStrikeLanded` holds its strikes a `CrowCooldownSeconds` apart.
	 */
	double LastCrowAt = -1.0;

	/** True while this buff's own strike is being dealt, so a critical strike it lands calls no other. Issue #2885, C2. */
	bool bSendingACrow = false;


	FTimerHandle FinishTimer;

	/** Fires once per `Interval` while the buff runs. Idle for a row with none. */
	FTimerHandle RepeatTimer;

	/**
	 * Fires once a second for a buff whose bonus grows with time, or every `StandingBeatSeconds` for one that grows only
	 * while its holder stands.
	 *
	 * SEPARATE FROM `RepeatTimer` ABOVE, because the two answer different
	 * questions on different beats: that one fires on the row's stated
	 * `Interval` and does whatever the row says, this one counts seconds. A row
	 * may state both.
	 */
	FTimerHandle SecondTimer;

	/** The caster's handle for the granted modifier. Zero means none is live. */
	int32 IncreaseHandle = 0;

	/** A cut a kill dropped (`KillDropsACutSecondsStat`): where, and the world time it goes at. */
	struct FKillCut
	{
		FVector At = FVector::ZeroVector;
		double GoesAt = 0.0;
		/** The ring drawn where it lies, taken away with it. */
		TWeakObjectPtr<ACataclysmTelegraphMarker> Mark;
		/** The burning cut drawn inside it, taken away with it too. */
		TArray<TWeakObjectPtr<UObject>> Look;
	};

	/** This use's cuts not yet taken and not yet gone. Emptied as the buff ends. */
	TArray<FKillCut> Cuts;

	/** Looks at `Cuts` every `CutCheckEverySeconds` while any is kept. */
	FTimerHandle CutTimer;

	/** Take every kept cut within `CutPickUpCm` of the caster, and drop every one whose time is up. */
	void LookAtTheCuts();

	/** Take away the cut at `Index` and its ring. */
	void RemoveCut(int32 Index);

	/** Take away every kept cut and its ring. */
	void ClearCuts();

	/**
	 * Lengthen the running buff by `Seconds`, as a kill's `DurationPer` does: what is left plus that, and the whole it
	 * lasts with it. Nothing once it is finishing.
	 */
	void LengthenBy(float Seconds);

	/** Drag and knock down whoever stands near its holder, for `BuffEndDragsWithinMetresStat`. Nothing with no row. */
	void DragAtItsEnd();

	/** Deal what is left in the store to whoever stands near, for `StoreBurstsAtEndWithinMetresStat`, and empty it. */
	void BurstTheStoreAtItsEnd();

	/** The live shots of enemies within `ReachCm` of `Centre`: what the coils catch and Swallowed Light swallows. */
	TArray<ACataclysmProjectile*> EnemyShotsWithin(const FVector& Centre, float ReachCm) const;

	/** Swallow the nearest shot in reach, for `BuffSwallowsAShotWithinMetresStat`, unless one went less than a second ago. */
	void SwallowAShot();

	/** Looks for a shot to swallow every `CatchEverySeconds` while the buff runs with a row of the stat. */
	FTimerHandle SwallowTimer;

	/** When the last shot was swallowed, in the world's seconds; below nought when none was. */
	double LastSwallowedAt = -1.0;

	/** Lay the short grip on the holder, for `BuffEndQuickShortGripSecondsStat`. Nothing with no row. */
	void SlideTheGripBack();

	/** Takes the short grip off. Held on the holder's ability system and not on this skill, whose timers end with it. */
	FTimerHandle ShortGripTimer;

	/** Looks for shots to catch every `CatchEverySeconds` while the buff runs with a row of the stat. */
	FTimerHandle CatchTimer;

	/** Asks every `MovedCheckEverySeconds` whether the caster has moved, for `BuffLastsUntilYouMoveStat`. */
	FTimerHandle MovedCheckTimer;

	/** Asks every `GadgetHoldCheckEverySeconds` whether its gadget still holds the player, for a buff that is a gadget's aura. */
	FTimerHandle GadgetHoldTimer;

	/** As often as a gadget looks at its own clock. */
	static constexpr float GadgetHoldCheckEverySeconds = 0.25f;

	/** End the buff when the gadget whose aura it is no longer holds its user (`ACataclysmMinion::HoldsInItsAura`). 2026-12-23. */
	void EndWhenItsGadgetLetsGo();

	/** End the buff when its caster stands further than `MovedFarEnoughCm` from `StoodWhenItWentUp`. */
	void EndIfMoved();

	/** Set by `ApplyCooldown` when it put this use's cooldown off to its end; `EndAbility` starts it. WAR-2HXB-P-4. */
	mutable bool bCooldownWaitsForTheEnd = false;

	/** Set while `EndAbility` starts the put-off cooldown, so `ApplyCooldown` starts it rather than waiting. */
	mutable bool bStartingTheCooldownAtTheEnd = false;

	/** Catch every shot `BuffCatchesProjectilesMetresStat` reaches now, and throw each back. */
	void CatchShots();

	/** True while this buff is on as an aura `BuffHeldAsAuraStat` holds. */
	bool bHeldAsAura = false;

	/** True while this buff holds a reservation on its holder's ability system, so its end gives it back. */
	bool bTookAuraReservation = false;

	/** Takes the count of burning enemies again every `HeldRecountEverySeconds` while the buff is held as an aura. */
	FTimerHandle HeldRecountTimer;

	/** Count the burning enemies near where the use is cast again, and put the bonus back to match. */
	void RetakeTheBurningCount();

	/** Count the burning, bleeding and pinned enemies within the buff's radius of where the use is cast. */
	void CountTheEnemiesAround();
};

/**
 * Moves the caster, and hits according to how it travels.
 *
 * A Leap hits in a radius where it lands. A Charge hits everything along the
 * line it crosses. A Blink hits at both ends and nothing between, which is what
 * Emberstep's "enemies at the point you left and the point you arrive" says.
 *
 * THE MOVE IS INSTANT FOR ALL THREE. Without an animation to play or a mesh to
 * play it on, a leap that took the right amount of time would be a character
 * standing still and then being somewhere else, which is what this is. What is
 * real: where it ends up, what it hits, and where it leaves ground burning.
 */
UCLASS()
class CATACLYSM_API UCataclysmMovementSkill : public UCataclysmSkillTemplate
{
	GENERATED_BODY()

public:
	virtual void TellWhatRuns(FCataclysmWhatRuns& Runs) const override;

	/** How far before the body that came out the line of its own effect ends: two fifths of the way when that is less. */
	static constexpr double StopsShortOfTheBodyCm = 110.0;

	/** From how many times its row's range a leap trails fire through the air: only an enchantment makes one so long. */
	static constexpr float SeenAsALongLeap = 1.3f;

	/** How far ahead of where a charge stopped the thing it threw is seen to have struck, in cm. */
	static constexpr double BitesAheadCm = 90.0;

	virtual ECataclysmSkillShape Shape() const override { return ECataclysmSkillShape::Movement; }

	/** A blink that is seen to swing: how long, how far to the side of the straight line at most, and how high the boots are over the floor. */
	static constexpr float SwingsForSeconds = 0.25f;
	static constexpr float SwingsAsideCm = 250.0f;
	static constexpr float SwingsHighCm = 12.0f;
	/** A shorter way than this is a step, and nobody swings. */
	static constexpr float ShortestSwingCm = 100.0f;

	virtual float SecondsUntilTheBodyIsThere() const override;

	/**
	 * THE BODY SWINGS ROUND THE HOOK to where the character stands already, for a skill with a look for that (`ECataclysmVisualMoment::Swung`): place, stun
	 * and every blow are there at once, and what follows waits for none of it. Answers in how many seconds its boots are seen to land; nought when it does
	 * not swing.
	 */
	float SwingRound(const FVector& From, const FVector& To, const AActor* Hooked);
	/** What its landing shows, so many seconds later: dust, the movement of the legs, and the blow on whom it landed. */
	void LandTheSwing(float InSeconds, TConstArrayView<AActor*> Struck);

	/** A charge strikes along its path, which has no centre. */
	virtual bool StrikesAnArea() const override
	{
		return Super::StrikesAnArea() && Params.MovementMode != ECataclysmMovementMode::Charge;
	}

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
								 const FGameplayAbilityActorInfo* ActorInfo,
								 const FGameplayAbilityActivationInfo ActivationInfo,
								 const FGameplayEventData* TriggerEventData) override;

	/** A circling flicker and a stay inside an enemy start their cooldown at their end. The owner, 2026-12-21. */
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
							   const FGameplayAbilityActivationInfo ActivationInfo) const override;

	/**
	 * Stops a walk or a flicker that is still under way, however the skill
	 * ended. Ruled 2026-10-08: an interrupted move stops where it is, and does
	 * none of what it does on arriving.
	 *
	 * PUBLIC BECAUSE THE BASE IS, as `UCataclysmSkillTemplate::EndAbility` says.
	 */
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
							const FGameplayAbilityActorInfo* ActorInfo,
							const FGameplayAbilityActivationInfo ActivationInfo,
							bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Where the caster ended up. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	FVector ArrivedAt = FVector::ZeroVector;

	/**
	 * Of a row stating `StunRadius`, only whoever stood that near the move's end: Shockwave Leap stuns who is beneath it. Of one
	 * stating `StunTargets` too, only the enemy the move was aimed at: Whip Swing stuns the one it hooked, and nobody when it
	 * hooked the ground or a wall (2026-12-23). Everyone for a row that states neither.
	 */
	virtual bool StunReaches(const AActor* Target) const override
	{
		return Params.StunRadiusCm <= 0.0f
			|| StunnedByThisMove.ContainsByPredicate([Target](const TWeakObjectPtr<AActor>& One) { return One == Target; });
	}

	/** Whom this use's stun reaches, of a row stating `StunRadius`. Found with whom the arrival strikes. */
	TArray<TWeakObjectPtr<AActor>> StunnedByThisMove;

	/** How many enemies the move hit. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 EnemiesHit = 0;

	/**
	 * FOUR STATS A WORN ROW STATES AND ONLY THIS SKILL READS. Each a labelled judgement by the coordinating session
	 * under the owner's delegation, 2026-10-07. Each is asked with the skill's own tags, as
	 * `UCataclysmSkillTemplate::LeaveRowZoneAt` asks its two, so a row restricted to `Slot.Movement` reaches a skill
	 * that carries that tag whatever key it sits on, and reaches no other. Nought, which is every character with no
	 * such row, changes nothing. None has a gameplay attribute; all four are in `StatsWithNoAttribute()`.
	 *
	 * `movement_pulls_nearby_on_arrival`, a flag: "Your movement abilities pull all nearby enemies to you on
	 * arrival". Enemies within `PullReachCm` of where the skill arrived are hauled to stand `PullStandsAtCm` from its
	 * user, by `UCataclysmSkillEffects::ApplyPull`. No damage.
	 *
	 * `movement_path_damage_percent`, a per cent of weapon damage: "Your movement ability deals 50%-100% of your
	 * weapon damage to all enemies along its path". One hit to each enemy a CHARGE crossed, at the charge's own
	 * half-width. No other mode has a path in this code: a leap touches nothing under its arc and a blink nothing
	 * between its ends.
	 *
	 * `movement_random_direction`, a flag: "Your movement abilities now move you in a random direction". The modes
	 * that go where the player pointed go the same distance along a rolled direction instead. A skill that travels
	 * to a creature (`Requires=Burning` or `Requires=Target`), to a mark (Recall), to a commanded creature (Swap) or
	 * between enemies (Flicker) is unchanged.
	 *
	 * `movement_explodes_at_both_ends`, a flag: "Your movement abilities cause an explosion at the starting and end
	 * locations". Where the skill began and where it arrived, each enemy within `EndExplosionRadiusCm` takes one
	 * area hit of `EndExplosionPercentOfTheHit` per cent of the skill's own hit, in the skill's damage type.
	 *
	 * THE FLICKER READS NONE OF THEM, as it reads neither zone stat: it has no one start and no one arrival.
	 */
	static const TCHAR* PullsNearbyOnArrivalStat;
	static const TCHAR* PathDamagePercentStat;
	static const TCHAR* RandomDirectionStat;
	static const TCHAR* ExplodesAtBothEndsStat;

	/**
	 * `charge_turn_degrees`, flat: "Your Shield Charge turns to follow your aim as it runs, up to 90 degrees in all"
	 * (WAR-SHD-M-6, issue #3119). The total of the turns a walked charge (`Mode=Charge` with a `Duration`) may make
	 * toward the aim after it sets out, asked once with the skill's own tags as it sets out (`BeginAdvance`). Nought,
	 * which is every skill with no such row, keeps "cannot be turned aside" exactly as it was. A walk sent in a rolled
	 * direction (`movement_random_direction`) is never steered. Ruled 2026-12-09: the turns added together are at most
	 * the stat, and each step turns at most `ChargeTurnDegreesPerStep`.
	 */
	static const TCHAR* ChargeTurnDegreesStat;

	/**
	 * `movement_drifts_back`: "Your Wraithwalk drifts back to where it began once it stops, passing through everything
	 * again" (Wraithwalk's skill enchantment, DTH-STF-M-5, accepted by the coordinating session 2026-12-14). Flat, 1 to
	 * grant, asked with the skill's tags. ONLY A WALKED CHARGE (`Mode=Charge` with a `Duration`). When the outward walk
	 * ends, what it leaves where it ends (ground, zones, explosions, the arrival's pull) happens as before, and then a
	 * second walk sets out toward `WalkStart` at the same speed (`BeginDriftBack`), untargetable for its length when the
	 * skill is, passing through bodies when the skill does, and never steered. EACH ENEMY IS STRUCK ONCE ON EACH PASS
	 * (the coordinating session, 2026-12-14): the list of what the walk has struck is cleared as it turns back. A wall
	 * that stopped the way out bounds the way back to the same length. The way back leaves nothing at its end. No
	 * gameplay attribute.
	 */
	static const TCHAR* MovementDriftsBackStat;

	/** Whether a row gives this skill `MovementDriftsBackStat`, and it is a walked charge. */
	bool DriftsBack() const;

	/** Whether the walk now under way is the way back of `MovementDriftsBackStat`. Read by tests. */
	bool bDriftingBack = false;

	/**
	 * `movement_arrival_brings_a_minion`: "Your minions dance with you: at each arrival one of your minions appears
	 * beside the enemy you struck" (Danse Macabre's skill enchantment, DTH-SW-U-4, accepted by the coordinating session
	 * 2026-12-19). Flat, 1 to grant, asked with the skill's tags. Above nought, each arrival of a circling flicker, after
	 * its strike, puts one of the caster's minions beside the enemy it struck (`UCataclysmMovement::PlaceBeside`). WHICH
	 * MINION (ruled 2026-12-19): the living minion nearest the caster that no arrival of this use has moved yet; when every
	 * one has been moved, the next arrival starts again from the nearest. Minions only (`ACataclysmMinion`): a thrall the
	 * caster commands is not moved. With no minion the arrival is what it was. NO STRIKE IS ORDERED: the sentence says the
	 * minion appears, and what it attacks then is its brain's choice. No gameplay attribute.
	 */
	static const TCHAR* MovementArrivalBringsAMinionStat;

	/** Whether a row gives this skill `MovementArrivalBringsAMinionStat`. */
	bool ArrivalBringsAMinion() const;

	/** The minions this use's arrivals have moved since the round last began again. */
	TArray<TWeakObjectPtr<ACataclysmMinion>> BroughtThisRound;

	/** The minion the last arrival moved, null when it moved none. Read by tests. */
	TWeakObjectPtr<ACataclysmMinion> LastBroughtMinion;

	/** How many minions this use's arrivals have moved. Read by tests. */
	int32 MinionsBrought = 0;

	/** One of `MovementArrivalBringsAMinionStat`'s moves: a minion beside `Struck`. Answers the minion moved, or null. */
	ACataclysmMinion* BringAMinionBeside(const AActor* Struck);

	/**
	 * `charge_rebounds_metres`: "When your Bull Rush hits a wall, you rebound and charge 5 metres back in the reflected
	 * direction" (Bull Rush's skill enchantment, WAR-FST-M-3, accepted by the coordinating session 2026-12-18). Flat
	 * metres, asked with the skill's tags. ONLY A WALKED CHARGE (`Mode=Charge` with a `Duration`). A step of the walk
	 * that ends with world geometry within `ReboundWallWithinCm` of the character's edge, straight along the way it runs,
	 * has hit a wall -- square on or at a slant, which the movement would otherwise slide along; a wall the walk runs
	 * beside is not ahead of it and is not hit: the charge turns once, along
	 * its direction reflected about the wall's face, and runs the stated metres at the same speed before it ends as
	 * before. AN ENEMY'S BODY IS NOT A WALL: the trace asks world geometry only. ONE REBOUND PER USE: a wall met on the
	 * way back ends the walk as a wall always did. WHAT THE WALK HAS STRUCK STAYS STRUCK: an enemy struck before the
	 * wall is not struck again on the way back unless the skill holds `can_shotgun`. No gameplay attribute.
	 */
	static const TCHAR* ChargeReboundsMetresStat;

	/** The centimetres a row's `ChargeReboundsMetresStat` gives a walked charge to rebound: 0 without one, or not a charge. */
	float ReboundsCm() const;

	/**
	 * How far past the character's edge, straight ahead, a wall counts as hit. A JUDGEMENT: a third of a metre, so a
	 * step of the walk (`SecondsPerAdvanceStep`, about 0.9 m at Bull Rush's speed) that stops short of a wall, or slides
	 * along one, finds it at the next step and not before contact is near.
	 */
	static constexpr float ReboundWallWithinCm = 30.0f;

	/** Whether this use's walk has rebounded off a wall. Read by tests. */
	bool bRebounded = false;

	/** Where the walk was when it rebounded, and the way it then ran. Read by tests. */
	FVector ReboundedAt = FVector::ZeroVector;
	FVector ReboundedAlong = FVector::ZeroVector;

	/**
	 * `charge_extends_per_kill_metres`: "Each enemy your Pale Rider kills adds 2 meters to the charge, up to 28 meters"
	 * (Pale Rider's skill enchantment, DTH-SPR-U-2, 2026-12-21). Flat metres, asked with the skill's tags. ONLY A WALKED
	 * CHARGE (`Mode=Charge` with a `Duration`). Each enemy a step of the walk strikes and kills makes the walk these
	 * metres longer, on along the way it runs and at the same speed, so it lasts longer too. `MostExtendedChargeCm` is
	 * the most the whole charge comes to, its own range included. A walk that has rebounded or is drifting back is not
	 * lengthened. No gameplay attribute.
	 */
	static const TCHAR* ChargeExtendsPerKillMetresStat;

	/** The centimetres a row's `ChargeExtendsPerKillMetresStat` adds a kill: 0 without one, or not a walked charge. */
	float ExtendsPerKillCm() const;

	/** The most a charge lengthened by its kills runs in all, from the sentence: "up to 28 meters". */
	static constexpr float MostExtendedChargeCm = 2800.0f;

	/** How far this use's kills have lengthened its walk so far. Read by tests. */
	float ExtendedCm = 0.0f;

	/**
	 * `swap_ground_follows_partner`, a flag: "Vesselstep's burning ground follows the creature you traded with for its 4
	 * seconds" (Vesselstep's skill enchantment, DEM-STF-M-6, 2026-12-21). Asked with the skill's tags. Above nought, the
	 * ground a trade leaves where the caster stood, which is where the creature now stands, follows that creature
	 * (`ACataclysmGroundZone::FollowTheCreature`) for the seconds it lasts. The ground at the caster's own arrival stays,
	 * as it always did. No gameplay attribute.
	 */
	static const TCHAR* SwapGroundFollowsPartnerStat;

	/** Whether a row makes this trade's ground follow the creature: false without one, or for any other movement. */
	bool SwapGroundFollowsPartner() const;

	/**
	 * `movement_returns_within_seconds`: "Within 6 seconds you may cast Open Grave again to leap back to where you
	 * started, leaving the pit behind" (Open Grave's skill enchantment, DTH-GAX-M-5, accepted by the coordinating
	 * session 2026-12-14). Seconds, asked with the skill's tags; nought with no row. ONLY A LEAP (`Mode=Leap`), and not
	 * the return itself. After the landing has done everything it does, the use stays running for these seconds with
	 * nothing else under way, so a press in that time reaches `InputPressed` rather than the cooldown (the press rule of
	 * Wraith Knife and Soul Lance, ruled 2026-12-14). That press puts the character back where the leap began
	 * (`LeapBack`) and does nothing else: no knockdown, no explosion, no pit, no blow, no cost and no new cooldown (Q2,
	 * ruled 2026-12-14). The pit the landing opened stays for its own seconds. A press after the seconds, or after the
	 * return, is an ordinary leap. While the window is open no other skill waits for it and nothing slows the
	 * character: a leap is not a use whose whole run blocks (`ItsWholeRunBlocksOtherSkills`) and a movement press slows
	 * nothing. A hit taken does not close it. No gameplay attribute.
	 */
	static const TCHAR* MovementReturnsWithinSecondsStat;

	/**
	 * The seconds a row gives this skill under `MovementReturnsWithinSecondsStat`, nought for anything but a leap AND A TRADE
	 * WITH AN ENEMY: "Within 4 seconds you may use Trade Places again to trade back with the same enemy, striking it a second
	 * time" (VOI-DAG-S-1, approved by the owner 2026-12-23), whose second press is `TradeBack`. Not a free copy's trade, which
	 * nobody presses again.
	 */
	float ReturnsWithinSeconds() const;

	/** Whom the trade that opened the window was made with. */
	TWeakObjectPtr<AActor> TradedWith;

	/**
	 * The second press of a trade: the two change places again, from wherever each stands now, and the enemy is struck and
	 * splintered as by the first. REFUSED, WITH THE WINDOW LEFT OPEN, when the first trade would be too: the enemy out of the
	 * skill's range or out of sight, or no room for one of the two. It is free and starts no new cooldown. BUT WHEN THE SKILL IS
	 * READY AGAIN a refused press is an ordinary new use, and when the enemy is dead or gone the window closes with the press.
	 */
	void TradeBack();

	/** Whether `Who` is no longer there, or dead, or at no health. */
	static bool IsGoneOrDead(const AActor* Who);

	/**
	 * `swap_sets_on_partner_seconds` and `swap_sets_on_partner_within_metres`: "For 3 seconds after you trade places, every
	 * enemy within 8 meters of the place you left attacks the enemy that now stands there. A Boss does not" (VOI-DAG-S-2,
	 * approved by the owner 2026-12-23). `UCataclysmMadness::SetUpon`. The trade back is a trade too. No gameplay attribute.
	 */
	static const TCHAR* SwapSetsOnPartnerSecondsStat;
	static const TCHAR* SwapSetsOnPartnerWithinMetresStat;

	/** Set those near `Left` upon `Partner`, for the two above. Nothing with no row. */
	void SetTheOthersOn(AActor* Partner, const FVector& Left) const;

	/** True from the landing until the return or the end of its seconds: a press now goes back. Read by tests. */
	bool bMayReturn = false;

	/** Where the leap began, which the return goes back to. Read by tests. */
	FVector ReturnTo = FVector::ZeroVector;

	/** What is shown there while a press goes back (`Mark`). */
	TArray<TWeakObjectPtr<UObject>> MarkOfTheReturn;

	/**
	 * `movement_rushes_while_held` and `movement_rush_metres`: "Hold Severing Rush to rush 3 times in a row, each 6 meters
	 * toward where you aim" (Severing Rush's skill enchantment, DTH-FST-M-1, accepted by the coordinating session
	 * 2026-12-14 in place of DTH-FST-M-2). How many rushes one press makes while its key is held (flat, rounded), and how
	 * far each goes (flat, metres, never further than the skill's range). Both asked with the skill's tags. ONLY AN
	 * INSTANT CHARGE: a walked one (`Duration`) and a chain from enemy to enemy are untouched. THE FIRST RUSH IS THE PRESS;
	 * each further one follows `SecondsBetweenRushes` later toward where the user aims then, as a rush of its own (its
	 * line, its blows, its knockback and its ailment), and costs nothing more: THE COOLDOWN STARTS AT THE PRESS'S COMMIT,
	 * AS TODAY (the coordinating session's ruling; the row's "before its cooldown starts" is not built). LETTING THE KEY
	 * GO BEFORE THE LAST RUSH ENDS THE CHAIN THERE. An enemy two rushes cross is struck by both. No gameplay attribute.
	 */
	static const TCHAR* MovementRushesWhileHeldStat;
	static const TCHAR* MovementRushMetresStat;

	/** The rushes a row gives one press of this skill, 1 for anything but an instant charge or with no row. */
	int32 RushesWhileHeld() const;

	/** How far each rush of a held chain goes, in centimetres: the row's metres, no further than the skill's range. */
	float RushCm() const;

	/**
	 * The seconds between one rush of a held chain and the next. A JUDGEMENT (2026-12-14), not a figure the row states:
	 * long enough for each rush to be seen as its own, short enough that three read as one press.
	 */
	static constexpr float SecondsBetweenRushes = 0.2f;

	/** And after a rush that was itself seen to run (`LeapSeconds`), which needs no more than a moment on the feet. A judgement, 2026-12-23. */
	static constexpr float SecondsAfterARushThatRan = 0.05f;

	/** How many rushes this use has made. Read by tests. */
	int32 RushesMade = 0;

	/**
	 * `movement_leaps_backward`: "Parting Shot leaps backward, away from where you aim, and looses its bolt at the
	 * nearest enemy to where you left" (Parting Shot's skill enchantment, DTH-XB-M-3, accepted by the coordinating
	 * session 2026-12-14). Flat, 1 to grant, asked with the skill's tags. ONLY A LEAP. The leap goes its whole range
	 * away from the aim, as a row's `Backward` key sends a move (`BackwardDestination`), and the landing's search for
	 * what it strikes is made round the point it left instead of the point it lands, with the row's own radius and
	 * target count: Parting Shot's one bolt goes to the nearest enemy within 10 m of where the character stood. Like a
	 * `Backward` move it is not taken behind an enemy by Shadow Step, and it vaults over nothing. No gameplay attribute.
	 */
	static const TCHAR* MovementLeapsBackwardStat;

	/** Whether a row gives this skill `MovementLeapsBackwardStat`, and it is a leap. */
	bool LeapsBackward() const;

	/**
	 * `movement_blink_flies_seconds`: "Ashwalk becomes a 1 second flight as ash: you are untargetable, pass through
	 * enemies and roll 100% burn chance on each one you cross" (Ashwalk's skill enchantment, DEM-DAG-M-5, accepted by the
	 * coordinating session 2026-12-14). Flat seconds, asked with the skill's tags. ONLY A BLINK, and not one Shadow Step,
	 * a grave swap or a stride swap has already sent elsewhere. Above nought the blink is no longer instant: its caster
	 * TRAVELS from where it stood to where the blink would have put it over that many seconds, moved by the engine as a
	 * walked charge is (a root motion force, so a wall still stops it), passing through enemy bodies, untargetable for the
	 * whole time, and striking each enemy it crosses once as it crosses it (`HitWhatThePathCrossed`, the skill's own
	 * percent, as a Hollow Step's line hit). THAT HIT CARRIES NONE OF THE SKILL'S OWN ROW, its `Burn=1` included; it is an
	 * ordinary hit with the skill's tags, so the wearer's own ailment chances scoped to the skill roll on it, and the
	 * row's "100% burn chance" is the row's second line, `burn_chance` at 100. When the flight ends the blink LANDS as an
	 * instant blink does -- its own blow at both points, its ground at both, every row it carries -- by running the use
	 * again from where the flight began to where it stopped (`bLandingFromTheFlight`), as a sink's burst does. An enemy
	 * crossed close enough to the landing to be in the blink's own circle is struck by both, a judgement of the building
	 * session: the two are different blows, the crossing and the arrival. No gameplay attribute.
	 */
	static const TCHAR* MovementBlinkFliesSecondsStat;

	/** The seconds a row's `MovementBlinkFliesSecondsStat` makes this skill's blink a flight: nought, not a blink, or none. */
	float FliesForSecondsWithRows() const;

	/**
	 * A PLAYER'S LEAP TAKES THIS LONG, at normal attack speed, and its blow comes at the end. The coordinating session's ruling of
	 * 2026-12-23, from the owner's "I don't want a character that's standing still": until then a leap put the character
	 * where it landed in the frame of the press, and nobody saw one. EVERY `Mode=Leap`, of every damage type.
	 *
	 * THE CHARACTER IS MOVED AT THE PRESS, as it always was, and only the drawn body and the camera fly
	 * (`ACataclysmPlayerCharacter::FlyTheBodyHereFrom`), so nothing that happens in the air leaves it in a wall or over a hole.
	 * What strikes characters where it lands strikes it in the air too. Everything else the skill does, its blow, its
	 * ground, its trap where it left, happens at the end, on whoever stands there then. No other skill starts before that,
	 * and no trap or gadget is set down: a press waits for it (`UCataclysmAbilitySystemComponent::ProcessAbilityInput`). Stairs and
	 * rifts wait for it too. A LEAP WHOSE CHARACTER IS PUT SOMEWHERE ELSE ALL THE SAME ends without its blow.
	 *
	 * AT ONCE, AS BEFORE: a leap cast by a trap, a gadget or a follower, which has no body to fly; a burst from the sink; one
	 * a lethal hit makes; one that steps behind an enemy or trades places; and the leaps a row chains after the first.
	 *
	 * A CHARGE THAT STATES NO `Duration` TAKES AS LONG, IN THE SAME WAY AND WITH THE SAME EXCEPTIONS, along the ground (ruled by the
	 * coordinating session, 2026-12-23): Flashpoint, Pale Stride, Lean Lunge, Emberhaul, Grapple, Cavalry Charge, Lunge, Nail Down, Retch
	 * Rush, Severing Rush and Reel. What is said here and below of a leap in the air is true of such a charge under way.
	 * NOT AS A WALKED CHARGE, which `BeginAdvance` runs. That one goes its whole range toward the aim, strikes in searches a tenth of a
	 * second apart and knows only its blow, its named effects and its ground. These eleven go to a point or to an enemy, strike in one
	 * attack paid for the whole way, and do at the arrival what a walked charge has never done: a stated number of enemies, the burn they
	 * use up, the ones they drag along, the traps they leave and set off, the use a kill gives back.
	 */
	static constexpr float LeapSeconds = 0.3f;

	/** How high the drawn body goes. A leap that ploughs along the ground (`Ploughs`) stays on it. */
	static constexpr float LeapHighestCm = 190.0f;

	/** Whether this use takes `LeapSeconds`: a leap, or a charge that states no duration, that a player's own body makes. */
	bool TakesTimeInTheAir() const;

	/** Whether `Who` is in the air of a leap now, or on the way of a charge that takes as long. */
	static bool IsInTheAir(const AActor* Who);

	/**
	 * Whether `Who` leaps on from enemy to enemy now, between the first landing and the last: it takes no step of its own, or the slam
	 * would fall away from the enemy it leapt to. Nothing else that waits for a leap in the air waits for this.
	 */
	static bool IsLeapingOn(const AActor* Who);

	/** A later press replaces the leap's own key pressed in the air: only the latest press is carried out on landing. */
	static void ForgetItsOwnKeyInTheAir(const AActor* Who);

	/** Whether `Who` is in the air of a leap whose own key was pressed again there. */
	static bool ItsOwnKeyWaitsInTheAir(const AActor* Who);

	/** True from the press of such a leap until its blow. Read by tests. */
	bool bInTheAir = false;

	/** A LEAP IN THE AIR IS A BLOW TO COME, so what follows the use starts after the landing (`CastAfterTheUse`). */
	virtual bool ItsBodysBlowIsToCome() const override { return bInTheAir || Super::ItsBodysBlowIsToCome(); }

	/** True from the start of a blink's flight until it lands. Read by tests. */
	bool bFlying = false;

	/** Where this use's flight began and where it was aimed. Read by tests. */
	FVector FlightStart = FVector::ZeroVector;
	FVector FlightAimedAt = FVector::ZeroVector;

	/**
	 * A LEAP TAGGED `Type.Ranged` LOOSES ITS LANDING BLOW AS BOLTS THAT FLY, the owner's ruling of 2026-12-14 on shots
	 * that strike at once: "Yes, they should be travelling bolts. As should any other skill that uses a projectile like
	 * that." Parting Shot, "loose a bolt as you land at the nearest enemy within 10 meters", is the only leap so tagged
	 * (`tools/tests/test_only_parting_shot_is_a_ranged_leap.py` holds that, so whoever tags another is told it will shoot).
	 * Every enemy the landing's search finds (`Params.MaxTargets` of them, round where it left for a leap
	 * `LeapsBackward`) is struck by its own bolt instead of at once: fired as the use lands, from where it is cast, at
	 * `PartingBoltSpeedCmPerSecond`, priced, burning and laying the row's effects as the landing's own blow
	 * (`LayWhatALandedShotCarries`), striking that enemy and no other (`ACataclysmProjectile::StrikeOnly`) and turning
	 * toward it as it flies. TURNING IS A JUDGEMENT of the building session, accepted by the coordinating session
	 * 2026-12-14: the player chose no aim, so the bolt follows the target it was loosed at; the Bolt Turret's bolts fly
	 * straight and can miss. It flies the enemy's distance when loosed and `PartingBoltReachPastCm` more (a judgement),
	 * and a bolt that never touches its enemy strikes nobody.
	 */
	bool LoosesBolts() const;

	/** How fast a loosed bolt flies: 3000 cm a second, the coordinating session's figure of 2026-12-14. */
	static constexpr float PartingBoltSpeedCmPerSecond = 3000.0f;

	/** How far past its enemy's distance when loosed a bolt flies before it gives up: 5 m, a judgement (`LoosesBolts`). */
	static constexpr float PartingBoltReachPastCm = 500.0f;

	/** The bolts this skill loosed last, while they fly. Read by tests. */
	TArray<TWeakObjectPtr<ACataclysmProjectile>> LastPartingBolts;

	/**
	 * The most a steered charge turns in one of its steps (`SecondsPerAdvanceStep`, a tenth of a second): 18 degrees,
	 * which is 180 degrees a second. A JUDGEMENT, ruled 2026-12-09 to be tuned in play: with no limit the whole turn is
	 * spent in one step, which plays as one redirect rather than steering; at 180 a second a charge curves through
	 * 90 degrees over half of a one-second run.
	 */
	static constexpr float ChargeTurnDegreesPerStep = 18.0f;

	/** How near an enemy must be to where the skill arrived to be pulled: 5 metres. A judged figure. */
	static constexpr float PullReachCm = 500.0f;

	/** How far from the user a pulled enemy is put: 1.5 metres. One already nearer is not moved. A judged figure. */
	static constexpr float PullStandsAtCm = 150.0f;

	/** The radius of each of the two explosions: 3 metres, widened by area of effect as a row's zone is. Judged. */
	static constexpr float EndExplosionRadiusCm = 300.0f;

	/** What each explosion deals, as a per cent of the skill's own hit: the share a row's zone deals a sweep. */
	static constexpr float EndExplosionPercentOfTheHit = 10.0f;

	/**
	 * Where this move ends: an enemy its `Requires` names, or the aimed point.
	 *
	 * TWO SKILLS TRAVEL TO A CREATURE RATHER THAN TO A PLACE. The Sword's
	 * Flashpoint: "dart to the burning enemy nearest your cursor ... only
	 * something already alight can be reached". The Axe's Emberhaul: "bury your
	 * axe in the enemy nearest your cursor ... and haul yourself to it". Both say
	 * so through the `Requires` column, and until this the destination was
	 * wherever the cursor happened to be, so either could be used to travel to an
	 * empty patch of floor with an enemy burning behind the player.
	 *
	 * THE ONE NEAREST THE CURSOR, since 2026-12-30 (`RequiredEnemyFrom`). Until
	 * then it was the one nearest the user, which the owner reported from play.
	 *
	 * IT FALLS BACK TO THE AIMED POINT RATHER THAN REFUSING.
	 * `CanActivateAbility` has already turned the cast down if no such enemy
	 * existed, so arriving here with none means it died between the check and
	 * the move. Standing still having already paid for a movement skill is worse
	 * than travelling.
	 *
	 * Public so a test can ask where a move would go without moving anything.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	FVector ConditionalDestination(const FVector& Start) const;

	/**
	 * The stat by which a worn row lets a move that requires an enemy (`Requires=Target`) go to the aimed point when no
	 * enemy is within its reach, rather than be refused: Emberhaul's skill enchantment (DEM-AXE-M-3, accepted by the
	 * coordinating session 2026-12-12), "Emberhaul can be thrown at a wall or the ground within 12 meters when no enemy
	 * is in line, hauling you to that point; the line of fire still burns behind you". Flat, 1 to grant, asked with the
	 * skill's tags, so a row scoped to the Demonic Axe's movement slot reaches Emberhaul alone. WHERE THE MOVE GOES IS
	 * `ConditionalDestination`'s own fallback, the aimed point within the move's range; it sweeps, so a charge thrown at a
	 * wall stops at the wall. A move that requires a BURNING enemy is not reached: its sentence names the burning
	 * creature as the destination. "No enemy in line" is read as no enemy within the move's reach, which is how
	 * Emberhaul finds its enemy (`FindEnemiesInSphere`). No gameplay attribute; it is in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* MovementGoesToAimWithoutTargetStat;

	/** Whether a row gives this move `MovementGoesToAimWithoutTargetStat`, asked of `Abilities` with the skill's tags. */
	bool GoesToTheAimWithoutATarget(const UAbilitySystemComponent* Abilities) const;

	/**
	 * A row that sends this move forward through enemies with its blast at the landing only: Recoil Dash's skill
	 * enchantment (WAR-2HXB-M-5, accepted by the coordinating session 2026-12-12), "Your Recoil Dash launches you forward
	 * through enemies instead of back, and its blast goes off where you land". Flat, 1 to grant, asked with the skill's
	 * tags, so a row scoped to the War 2H Crossbow's movement slot reaches Recoil Dash alone. THREE THINGS, all from the
	 * one sentence: a `Backward=1` move goes to the aimed point within its range, as every other blink does; the move
	 * passes through enemy bodies, as Hollow Step's does, but WITHOUT Hollow Step's line hit, which the sentence does not
	 * state; and a blink strikes only the circle where it lands, not the one it left. No gameplay attribute; it is in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* MovementForwardThroughEnemiesStat;

	/**
	 * `movement_sends_a_wave`: "Cinder Rush no longer moves you: you stand and send the rush ahead as a 10 meter wave of
	 * fire that knocks aside everything it passes, with 100% burn chance, and leaves the same trail" (DEM-FST-M-4,
	 * accepted by the coordinating session 2026-12-13). Flat, 1 to grant, asked with the skill's tags, so a row scoped to
	 * the Demonic Fist's movement slot reaches Cinder Rush alone. ONLY A CHARGE: a move of any other mode is unchanged.
	 * The charge sends a piercing shot (`SendTheWave`) instead of moving the caster, and the use ENDS IN THE FRAME IT
	 * FIRES: nothing walks, no other skill is refused while the wave flies, and the row's crowd control immunity, which
	 * is asked of running abilities, lasts no time (ruled 2026-12-13). Generic projectile rows (more projectiles, pierce,
	 * ricochets) do not reach the wave, ruled the same day. No gameplay attribute.
	 */
	static const TCHAR* MovementSendsAWaveStat;

	/** Whether a row gives this skill `MovementSendsAWaveStat`, and it is a charge. */
	bool SendsAWave() const;

	/** The wave this skill sent last, while it flies. Read by tests. */
	TWeakObjectPtr<ACataclysmProjectile> LastWave;

	/**
	 * `movement_ploughs`: "Your Shockwave Leap ploughs along the ground instead of leaping: you charge 9 meters, striking
	 * every enemy in your path, and the shockwave goes off where you stop" (WAR-HAM-M-4, accepted by the coordinating
	 * session 2026-12-13). Flat, 1 to grant, asked with the skill's tags, so a row scoped to the War Warhammer's movement
	 * slot reaches Shockwave Leap alone. ONLY A LEAP: a move of any other mode is unchanged. The leap passes through
	 * enemies along the ground as Hollow Step does (`PassThroughEnemies`), still stops at a wall, and lands as it always
	 * did, its own blow striking within its radius where it stops. Every other enemy within `PloughPathHalfWidthCm` of
	 * the line it covered is struck once, at the skill's own percent (`HitTheLineOnce`): ruled 2026-12-13, the path is
	 * 100% of the skill's hit, and an enemy both on the path and inside the shockwave is struck by the shockwave alone.
	 * No gameplay attribute.
	 */
	static const TCHAR* MovementPloughsStat;

	/** Whether a row gives this skill `MovementPloughsStat`, and it is a leap. */
	bool Ploughs() const;

	/**
	 * How far either side of a plough's line an enemy is struck, in centimetres, before area of effect widens it. A
	 * judgement of the building session, accepted 2026-12-13: Nail Down's charge states `Radius=1.5`, and the skill's own
	 * 5 m radius would strike a strip 10 m wide.
	 */
	static constexpr float PloughPathHalfWidthCm = 150.0f;

	/**
	 * `movement_fissure_metres`: "Your Pale Vault drives a fissure 8 meters on in the direction you vaulted, striking
	 * everything on it for 100% weapon damage" (DTH-SPR-M-5, accepted by the coordinating session 2026-12-19). Flat,
	 * metres, asked with the skill's tags, a sum of rows. ONLY A LEAP. Once the leap has landed and its own blow is
	 * dealt, every enemy within `PloughPathHalfWidthCm` (widened by area of effect) of a line from the landing point
	 * that many metres on, the way the leap went, is struck once at `FissurePercentOfWeaponDamage` (`StrikeTheFissure`).
	 * THE WHOLE REACH, ROUNDED ENDS INCLUDED, IS THE ROW'S LENGTH (ruled 2026-12-19, as Molten Cleave's forward line):
	 * area of effect widens it and does not lengthen it. Six judgements of 2026-12-19, accepted by the coordinating
	 * session, and that ruling are in `docs/DECISIONS.md`: among them, an enemy the landing struck is not struck again
	 * UNLESS THE SKILL CAN SHOTGUN (`CanShotgun`), and the fissure fires whether or not the landing struck anything.
	 * No gameplay attribute.
	 */
	static const TCHAR* MovementFissureMetresStat;

	/** What the sentence states the fissure deals: "100% weapon damage". */
	static constexpr float FissurePercentOfWeaponDamage = 100.0f;

	/** What `MovementFissureMetresStat` comes to for this skill, in centimetres: nought with no row, or for a move that
	 * is not a leap. */
	float FissureCm() const;

	/**
	 * Pale Vault's fissure: the line from `Landed` `FissureCm` on, the way from `From` to `Landed` flattened to the floor,
	 * or the avatar's facing when the leap moved under a centimetre. `LandingStruck` is what the leap's own blow aimed
	 * at, left out unless the skill can shotgun. Nothing with no row.
	 */
	void StrikeTheFissure(const FVector& From, const FVector& Landed, const TArray<AActor*>& LandingStruck);

	/** Where the last fissure's segment began and ended, a half-width inside each end of the row's length; both zero
	 * until one is struck. Read by tests. */
	FVector LastFissureFrom = FVector::ZeroVector;
	FVector LastFissureTo = FVector::ZeroVector;

	/**
	 * `movement_throws_the_weapon`: "Infernal Plunge throws the greataxe instead of you: it lands at the aimed point
	 * within 12 meters with the same slam and lava, and you stay where you are" (DEM-GAX-M-6, accepted by the
	 * coordinating session 2026-12-13). Flat, 1 to grant, asked with the skill's tags. ONLY A LEAP. The leap does not
	 * move the caster: `ThrowTheWeapon` lobs a shot, drawn as the weapon, to where the leap would have landed, and it
	 * strikes only where it lands. The use ENDS IN THE FRAME IT THROWS, as Cinder Rush's wave does. The caster is not
	 * left unarmed and nothing is left to pick up (ruled 2026-12-13). No gameplay attribute.
	 */
	static const TCHAR* MovementThrowsTheWeaponStat;

	/** Whether a row gives this skill `MovementThrowsTheWeaponStat`, and it is a leap. */
	bool ThrowsTheWeapon() const;

	/**
	 * `movement_hauls_the_enemy_in`: "Reel can be thrown at an enemy: you stay put and haul it to you, dragging everything
	 * between" (DEM-WHP-M-1, approved by the coordinating session 2026-12-18). Flat, 1 to grant, asked with the skill's
	 * tags. ONLY A CHARGE THAT ARRIVES IN ONE MOVE (no `Duration`), which is Reel's shape. Set, and with an enemy within
	 * `VaultAimToleranceCm` of the aimed point and within the skill's range, the caster DOES NOT MOVE: the line from the
	 * caster to that enemy is struck as the charge's line would be, the enemy included, and the row's own forced movement
	 * (Reel's `Drag`) hauls everything struck to where the caster stands. "Can": with no enemy aimed at, the use is an
	 * ordinary Reel. The use ends in the frame it hauls, as a thrown weapon's does. No gameplay attribute.
	 *
	 * AND GRAPPLE'S, THE SAME STAT ON A ROW NAMING GRAPPLE (WAR-XB-M-1, "Aimed at an enemy, your Grapple pulls the enemy
	 * to you instead, and the trip mine is left where it stood", accepted by the coordinating session 2026-12-19, which
	 * ruled that it reuses this haul rather than writing a second). Grapple is a charge that arrives in one move, so the
	 * same rule chooses its enemy and strikes its line. TWO THINGS DIFFER, both in `HaulTheLineIn`: a skill whose row
	 * names neither `Pull` nor `Drag` pulls THE AIMED ENEMY ALONE to the caster, the whole way, so the enemies between are
	 * struck and stay; and a skill whose row leaves a trap at the point left (`LeavesTrapAtDeparture`) leaves it where
	 * the aimed enemy stood.
	 */
	static const TCHAR* MovementHaulsTheEnemyInStat;

	/** Whether a row gives this skill `MovementHaulsTheEnemyInStat`, and it is a charge that arrives in one move. */
	bool HaulsTheEnemyIn() const;

	/** The enemy this use hauls in instead of moving its caster, or null for an ordinary move. */
	AActor* EnemyToHaulIn(const FVector& Start) const;

	/** Strikes the line from `Start` to `Hauled`, `Hauled` included, as the charge's blow; the row's drag does the rest. */
	void HaulTheLineIn(const FVector& Start, AActor* Hauled);

	/** The weapon this skill threw last, while it flies. Read by tests. */
	TWeakObjectPtr<ACataclysmProjectile> LastThrownWeapon;

	/**
	 * `flicker_chain_reach_metres` and `flicker_chain_steps`: "Veilstep steps from enemy to enemy instead: it strikes 3-4
	 * enemies within 6 meters of each other in turn, each from behind, and leaves you behind the last" (DTH-DAG-M-6,
	 * accepted by the coordinating session 2026-12-13), beside a `shape_mode_flicker` row that makes the move a flicker.
	 * Flat, asked with the skill's tags, so the rows name Veilstep alone. WITH BOTH ABOVE NOUGHT, A FLICKER CHAINS
	 * instead of circling (`BeginTheChain`): its first enemy is the one Shadow Step aims it at when that row is worn and
	 * finds one (`UCataclysmShadowImages::ShadowStepTarget`; the two combine, ruled 2026-12-13), and otherwise the nearest
	 * enemy within the move's range; each next is the nearest living enemy not yet struck within the reach of the last;
	 * each step puts the caster behind its enemy (`UCataclysmMovement::PlaceBehind`) and strikes it for the skill's
	 * figure; steps are `SecondsPerChainStep` apart, and it stops after the steps or when no next enemy stands within
	 * reach. While it runs, the player's other skills wait (`ItsWholeRunBlocksOtherSkills`, ruled 2026-12-13). The steps
	 * are a whole number, rounded. No gameplay attribute.
	 */
	static const TCHAR* FlickerChainReachMetresStat;
	static const TCHAR* FlickerChainStepsStat;

	/** What `FlickerChainReachMetresStat` comes to for this skill, in centimetres, never below nought. */
	float ChainReachCm() const;

	/** What `FlickerChainStepsStat` comes to for this skill, rounded to a whole number, never below nought. */
	int32 ChainSteps() const;

	/** Whether this move is a flicker both chain rows reach. */
	bool ChainsFromEnemyToEnemy() const;

	/**
	 * Seconds between one step of a chain and the next, for a character attacking at its weapon's own rate. A
	 * judgement of the building session, accepted with the proposal. Divided by the attack speed ratio since 2026-12-14
	 * (`SecondsBetweenArrivals`); the steps are not.
	 */
	static constexpr float SecondsPerChainStep = 0.15f;

	/** The enemies this use's chain has struck, in order. Read by tests. */
	const TArray<TWeakObjectPtr<AActor>>& EnemiesChained() const { return ChainStruck; }

	/**
	 * `movement_leap_chain_reach_metres` and `movement_leap_chain_leaps`: "After landing, your Savage Leap leaps again to
	 * the nearest enemy within 8 metres, up to 2 more times, each slam dealing 30% less damage" (Savage Leap's skill
	 * enchantment, WAR-GAX-M-1, accepted by the coordinating session 2026-12-19); and "Flashpoint carries on through
	 * enemies to the next burning enemy within 8 meters, 2-3 more times, bursting at each" (Flashpoint's, DEM-SW-M-1,
	 * accepted 2026-12-21). Flat, asked with the skill's tags, so each pair of rows names its own skill. A LEAP, OR A
	 * CHARGE THAT ARRIVES ONCE: a walked charge, which states a duration, does not chain. The leaps are a whole number,
	 * rounded. No gameplay attribute.
	 * What follows is the leap's; the charge's differences are at the end.
	 *
	 * WITH BOTH ABOVE NOUGHT, after the landing has done everything it does (`LeapOnFromEnemyToEnemy`), the leap goes on
	 * `SecondsPerChainedLeap` apart, divided by the attack speed ratio as a chain's steps are:
	 * - TO THE NEAREST LIVING ENEMY WITHIN THE REACH OF WHERE IT LANDED THAT NO SLAM OF THIS USE HAS STRUCK (ruled
	 *   2026-12-19), or, when the skill can shotgun (`CanShotgun`), the nearest other than THE ONE JUST SLAMMED, which the
	 *   caster stands at (overruled 2026-12-19: "leaps again" is a leap, so A, B, A is possible and A, A is not). The one
	 *   just slammed is the enemy last leapt to, or after the landing the enemy its slam struck nearest the caster;
	 * - landing beside it, through enemy bodies, as the leap's own move passes them, and SLAMMING ITS OWN RADIUS THERE:
	 *   every enemy in it no slam of this use has struck, unless the skill can shotgun, at `ChainedSlamShare` of the
	 *   first slam's figure (ruled 2026-12-19: 70% of the first, not compounding). THE SLAM ONLY: the blow with what it
	 *   lays (Savage Leap's Bleed and stagger) and the row's named effects. Ground, zones, terrain, detonations and the
	 *   landing's other work are the first landing's, and are not repeated;
	 * - with no such enemy in reach, or the leaps spent, the use ends where it stands. A first landing with no enemy in
	 *   reach of it ends as it does without the rows (ruled 2026-12-19).
	 * While it runs, the player's other skills wait (`ItsWholeRunBlocksOtherSkills`), as a chained flicker's run does.
	 * A WALL ON THE WAY STOPS A LEAP OR A CHARGE THAT GOES ON, and then it strikes where it stopped, the enemy it went
	 * for only when that reaches it (2026-12-21).
	 *
	 * A CHARGE GOES ON AS IT ARRIVED (`DartOnTo`), by the same choice of enemy, the same time between and the same end:
	 * - ONLY TO WHAT ITS ROW MAY REACH: a row stating `Requires=Burning`, as Flashpoint does, goes on only to a burning
	 *   enemy ("the next burning enemy");
	 * - it strikes everything within its radius of THE LINE IT RAN, as its first arrival does, and does what that arrival's
	 *   blow does: puts out the fires it finds, strikes at THE FULL FIGURE, since the sentence takes nothing off, sets
	 *   alight what it struck, shoves aside, and lays the row's named effects. What the first arrival leaves on the ground
	 *   is not repeated, as for a leap;
	 * - it passes through enemy bodies, which its first run does only when something says so: the enemy just struck usually
	 *   stands between it and the next, and a move stopped there would carry on to nobody. A judgement of the building
	 *   session.
	 */
	static const TCHAR* MovementLeapChainReachMetresStat;
	static const TCHAR* MovementLeapChainLeapsStat;

	/** What `MovementLeapChainReachMetresStat` comes to for this skill, in centimetres, never below nought. */
	float LeapChainReachCm() const;

	/** What `MovementLeapChainLeapsStat` comes to for this skill, rounded to a whole number, never below nought. */
	int32 LeapChainLeaps() const;

	/** Whether this move is a leap, or a charge that arrives once, that both leap chain rows reach. */
	bool LeapsOnFromEnemyToEnemy() const;

	/** "each slam dealing 30% less damage": every chained slam's share of the first slam's figure. A leap's; not a charge's. */
	static constexpr float ChainedSlamShare = 0.7f;

	/**
	 * Seconds between one leap of a chain and the next, for a character attacking at its weapon's own rate. A JUDGEMENT
	 * of the building session: the sentence names none, and a third of a second leaves each slam visible as a leap of
	 * its own where a chained flicker's 0.15 is a blur.
	 */
	static constexpr float SecondsPerChainedLeap = 0.3f;

	/** For how long the body of a player is seen to dash on to the next enemy, whom it strikes at once (Flashpoint). */
	static constexpr float DartsOnForSeconds = 0.09f;

	/**
	 * The leaps, or a charge's darts, this use has chained after its first landing, and every enemy its slams have struck.
	 * Read by tests.
	 */
	int32 LeapsChained = 0;
	TArray<TWeakObjectPtr<AActor>> SlammedThisUse;

	/** Whether a row gives a movement skill with `SkillTags` used by `Mover` `MovementForwardThroughEnemiesStat`. */
	static bool GoesForwardThroughEnemiesFor(const AActor* Mover, const FGameplayTagContainer& SkillTags);

	/**
	 * The stat by which a worn row places a return skill's mark (`Mode=Recall`) at the aimed point, up to this many metres
	 * away, instead of where the character stands: Echo's skill enchantment (DEM-DAG-S-4, accepted by the coordinating
	 * session 2026-12-12), "Echo places its after-image where you aim, up to 10 meters away, instead of where you
	 * stand". Flat, in metres, asked with the skill's tags, so a row scoped to the Demonic Dagger's special slot reaches
	 * Echo alone. THE AIMED POINT IS `AimedPointWithin`'s, held at the character's height, as every aimed move's is. The
	 * return is the swept move it always was, so a mark beyond a wall is reached as far as the wall, and the return's own
	 * range (Echo's 14 m) is measured from where the character stands at the second press. No gameplay attribute; it is
	 * in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* MovementMarkAtAimMetresStat;

	/** What `MovementMarkAtAimMetresStat` holds for this skill, in centimetres, never below nought. Nought with no row. */
	float MarkAtAimWithRowsCm() const;

	/**
	 * `movement_return_leaves_a_mark`: "Returning leaves a new shade where you were, so you may return again within 8
	 * seconds" (Grave Return's skill enchantment, DTH-WND-M-3, accepted by the coordinating session 2026-12-14). Flat, 1
	 * to grant, asked with the skill's tags, so a row scoped to the Death Wand's movement slot reaches Grave Return alone.
	 * ONLY A RETURN (`Mode=Recall`). As the return is made, a fresh mark is left where the character stood when it
	 * pressed (`LeaveMarkAt`), drawn as every mark is, for the row's own window (`EffectDuration`, lengthened by
	 * `skill_duration` as the first mark's is): the sentence's 8 seconds are Grave Return's own. The skill's cooldown
	 * still comes between one return and the next. No gameplay attribute.
	 */
	static const TCHAR* MovementReturnLeavesAMarkStat;

	/** Whether a row gives this skill `MovementReturnLeavesAMarkStat`, and it is a return. */
	bool ReturnLeavesAMark() const;

	/**
	 * `movement_return_carries_metres`: "When you return to your Grave Return's shade, every enemy within 4 meters of
	 * where you left is dragged with you and dropped around the shade, inside its arrival burst" (Grave Return's skill
	 * enchantment, DTH-WND-M-6, accepted by the coordinating session 2026-12-14). Flat, in metres, asked with the skill's
	 * tags. ONLY A RETURN. Before the arrival's burst looks for what it strikes, each living enemy within this many
	 * metres of where the character pressed is put, unswept, `CarriedDropCm` from the mark, the carried spread evenly
	 * round it from the side away from where they came (`CarryEnemiesTo`); so the burst strikes and throws it as it does
	 * anything within its radius, and the return's detonations reach it. A RETURN A WALL STOPS SHORT OF ITS MARK PUTS
	 * THEM ROUND WHERE IT ENDS, since 2026-12-21 (`ActivateAbility`). NOT CARRIED, accepted 2026-12-14: an enemy
	 * `CanBeRelocatedByARow` refuses (a Boss, or one immune to displacement), and one for which `UWorld::FindTeleportSpot`
	 * finds no room. A return that carried anything passes through enemy bodies, so none it carried stops it short. The
	 * two Grave Return rows combine (the owner's rule of 2026-12-05): the mark a return leaves is where it was pressed,
	 * and a later return carries from its own start. No gameplay attribute.
	 */
	static const TCHAR* MovementReturnCarriesMetresStat;

	/** What `MovementReturnCarriesMetresStat` comes to, in centimetres, with this skill's area of effect; nought with no row
	 *  or no return. */
	float ReturnCarriesCm() const;

	/**
	 * `movement_leap_carries_metres`: "Your Soul Herd drags every enemy within 6 meters of where you leave along with you
	 * to where you land" (Soul Herd's skill enchantment, DTH-WHP-M-1, accepted by the coordinating session 2026-12-14).
	 * Flat, in metres, asked with the skill's tags. ONLY A LEAP. The same carry a return makes (`CarryEnemiesTo`): each
	 * living enemy within this many metres of where the leap began is put, unswept, `CarriedDropCm` from where it lands,
	 * before the landing looks for what it strikes, so the landing strikes it. NOT CARRIED, as a return's: a Boss, an
	 * enemy immune to displacement, and one with no room. AND A CARRIED ENEMY IS NOT MOVED AGAIN BY THE LANDING'S OWN
	 * PULL OR DRAG (`StaysWhereARowPutIt`), so it ends where it was put rather than pulled into the leaper (the
	 * coordinating session, 2026-12-14). A LEAP A WALL STOPS SHORT PUTS THEM ROUND WHERE IT ENDS, since 2026-12-21
	 * (`ActivateAbility`): until then it put them round the point aimed at. No gameplay attribute.
	 */
	static const TCHAR* MovementLeapCarriesMetresStat;

	/** What `MovementLeapCarriesMetresStat` comes to, in centimetres, with this skill's area of effect; nought with no row or
	 *  no leap. */
	float LeapCarriesCm() const;

	/** Whether the last leap carried `Target`, so the landing's own Pull and Drag leave it where it was put. AND A BOSS, for a charge
	 *  that carries the enemy it reaches first (Nail Down, Cavalry Charge): it stops the run and is struck where it stands. */
	virtual bool StaysWhereARowPutIt(const AActor* Target) const override;

	/** Where a charge a row turns into a leap comes down on a crowd is an area (Nail Down). See the base. */
	virtual bool RadiusIsAnAreaWithoutItsTag() const override;

	/**
	 * How far from the mark a carried enemy is put, in centimetres: inside Grave Return's 3 m burst, so the burst
	 * reaches it. A judgement of the building session, accepted 2026-12-14.
	 */
	static constexpr float CarriedDropCm = 200.0f;

	/** How many spots round the mark `CarryEnemiesTo` tries for one enemy before it leaves it where it stands. */
	static constexpr int32 CarriedSpotsTried = 8;

	/** The enemies the last return carried, in the order they were put down. Read by tests. */
	TArray<TWeakObjectPtr<AActor>> EnemiesCarried;

	/** Where each of `EnemiesCarried` stood before it was carried, in the same order. See `PutTheCarriedBack`. */
	TArray<FVector> CarriedFrom;

	/**
	 * `movement_swaps_with_target`: "Your Pale Stride swaps places with its target, cutting and Crippling it where you
	 * stood" (Pale Stride's skill enchantment, DTH-SW-M-5; the pool sentence, "...rolling 100% Cripple chance on it where
	 * you stood", reworded by the coordinating session 2026-12-14, because a chance rolls only on a landed blow and the
	 * stride's own `Effect=Cripple` lays its Cripple with the cut). Flat, 1 to grant, asked with the skill's tags. ONLY A
	 * MOVE THAT REQUIRES AN ENEMY (`Requires=Target`). The enemy the requirement finds (`RequiredEnemyFrom`) and the
	 * character trade places, each fitted as Vesselstep's trade fits (`FitInEachOthersPlaces`) and put there unswept;
	 * the move's blow then strikes that enemy, and only it, where the character stood. NOT SWAPPED, accepted
	 * 2026-12-14: an enemy `CanBeRelocatedByARow` refuses, or one for which the two do not fit; then the stride lunges as
	 * it always did. No gameplay attribute.
	 */
	static const TCHAR* MovementSwapsWithTargetStat;

	/** Whether a row gives this skill `MovementSwapsWithTargetStat`, and it requires an enemy. */
	bool SwapsWithTarget() const;

	/** The enemy the last use swapped places with, while it stands. Read by tests. */
	TWeakObjectPtr<AActor> StrideSwappedWith;

	/**
	 * `movement_vaults_over_metres`: "Aim your Pale Vault at an enemy within 10 meters and you vault over it, landing 3
	 * meters beyond and striking it from behind for 50% more damage" (Pale Vault's skill enchantment, DTH-SPR-M-4,
	 * accepted by the coordinating session 2026-12-14). Flat, in metres, asked with the skill's tags. ONLY A LEAP, and not
	 * one Shadow Step has already sent behind an enemy. AIMED AT AN ENEMY means, accepted 2026-12-14: the living enemy
	 * nearest the aimed point, within `VaultAimToleranceCm` of it and within the skill's range of where the leap begins
	 * (`EnemyToVaultOver`). The leap then lands this many metres past that enemy, on the line from where it began through
	 * the enemy, at the leaper's height, and the landing's blow strikes that enemy whether or not the landing circle
	 * reaches it, for `VaultedOverMorePercent` more (a More, a separate multiplier on the skill's percent): every other
	 * enemy in the circle takes the landing's own blow, and the row's effects land on all of them. A BOSS MAY BE VAULTED
	 * (accepted 2026-12-14): the vault does not move it. Aimed at no such enemy, the leap is unchanged. "From behind" is
	 * where the leaper lands; nothing else is asked of it. A VAULT A WALL STOPS BEFORE ITS ENEMY WENT OVER NOBODY, and
	 * the circle where it ended alone says who is struck, since 2026-12-21 (`ActivateAbility`). No gameplay attribute.
	 */
	static const TCHAR* MovementVaultsOverMetresStat;

	/** How far from the aimed point the enemy vaulted over may stand: 2 m. A judgement, accepted 2026-12-14. */
	static constexpr float VaultAimToleranceCm = 200.0f;

	/** The More the vaulted enemy's blow takes, in percent: the sentence's 50. */
	static constexpr float VaultedOverMorePercent = 50.0f;

	/** What `MovementVaultsOverMetresStat` comes to for this skill, in centimetres; nought with no row or no leap. */
	float VaultsOverCm() const;

	/** The enemy a vault from `Start` goes over, or null. See `MovementVaultsOverMetresStat`. */
	AActor* EnemyToVaultOver(const FVector& Start) const;

	/** The enemy the last use vaulted over, while it stands. Read by tests. */
	TWeakObjectPtr<AActor> VaultedOver;

	/**
	 * Whether a movement row may move `Target` somewhere else outright, as Grave Return's carry and Pale Stride's swap
	 * do: not a Boss (`ACataclysmEnemyCharacter::IsBoss`), not what nothing moves (`NothingMovesIt`), and not immune to displacement
	 * (`UCataclysmSkillTemplate::IsImmuneTo`). Accepted by the coordinating session 2026-12-14.
	 */
	static bool CanBeRelocatedByARow(const AActor* Target);

	/**
	 * The enemy a move that requires one (`Requires=Target` or `Requires=Burning`) goes to from `Start`: of those within
	 * reach and in sight that meet the requirement, the one nearest where the player aims, or null. The owner, 2026-12-27,
	 * of Emberhaul; the same for Flashpoint, Pale Stride and Nail Down, which ask here too. `ConditionalDestination` goes
	 * to its feet.
	 */
	AActor* RequiredEnemyFrom(const FVector& Start) const;

	/**
	 * The swept move of a charge from `Start` to `End`, past every enemy on the way but `SentAt`, so that the enemy the
	 * player chose is reached though others stand before it. With no `SentAt` the first body stops it, as before.
	 *
	 * @return whether something other than a body stopped it, as `UCataclysmMovement::MoveWithoutSticking` answers
	 */
	bool RunPastTheOthersTo(const AActor* SentAt, const FVector& Start, const FVector& End, FHitResult* OutHit = nullptr);

	/**
	 * The enemy a charge that requires one carries on with to its full range, for a row stating `PassesThroughEnemies=1`
	 * beside `Requires=Target`: "carrying them to the end of the run and nailing them to the ground where you stop" (Nail
	 * Down, ruled 2026-12-23). It is `RequiredEnemyFrom`'s. NULL FOR AN ENEMY THAT NOTHING MAY DRAG, and the charge then
	 * stops at it: a Boss, what nothing moves, and one that refuses displacement (`CanBeRelocatedByARow` and
	 * `UCataclysmSkillEffects::RefusesToBeMoved`).
	 */
	AActor* EnemyItRunsOnWith(const FVector& Start) const;

	/** Whether a charge may carry `Reached` on with it: anything but a Boss, what nothing moves, and what refuses it. */
	bool MayBeCarriedOn(const AActor* Reached) const;

	/**
	 * Whether this is a charge to the AIM that carries on whom it reaches first: `PassesThroughEnemies=1`, a `Drag`, a stated
	 * `MaxTargets` and nothing it requires. "Impaling the first enemy in your path and carrying them with you" (Cavalry
	 * Charge, ruled 2026-12-23). Reel, which states no number, carries everybody it strikes and is none of these.
	 */
	bool CarriesOnWhomItReachesFirst() const;

	/** Whom a charge from `Start` to `End` carries on to its end, of either kind, or null. `bOutStops`: it reaches one that may not be. */
	AActor* WhomItRunsOnWith(const FVector& Start, const FVector& End, bool& bOutStops) const;

	/** Whether a charge passes enemies by `PassesThroughEnemies=1`: one sent AT an enemy only when it runs on with it. */
	bool PassesAsItsRowSays(const AActor* RunsOnWith, bool bStops) const;

	/**
	 * The enemy this use is aimed AT, from `Start`: the aimed point lies within its body, some of its body is within the
	 * skill's range, and the user sees it. Null for a use aimed at the ground or at a wall. For Whip Swing's stun, "If hooked
	 * to an enemy" (2026-12-23).
	 */
	AActor* EnemyHookedFrom(const FVector& Start) const;

	/**
	 * The stat by which a worn row makes a leap sink the character into the ground where it stands instead of leaping,
	 * for as long as the key is held and at most this many seconds, and burst out where it sank when the key comes up:
	 * Barrow Leap's skill enchantment (DTH-GS-M-4, accepted by the coordinating session 2026-12-13), "Hold Barrow Leap to
	 * sink into the barrow where you stand instead of leaping: for up to 2 seconds nothing can touch you, and when you let
	 * go you burst out with the landing's Cripple and detonations". Flat, asked with the skill's tags, and read for a
	 * `Mode=Leap` row only. No gameplay attribute; it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 *
	 * THE JUDGEMENTS ACCEPTED WITH IT (Q14 to Q17): a tap sinks and bursts at once, so with the row the skill never
	 * leaps (Q14); nothing is paid and no cooldown starts until the burst, which is the whole of the leap's use landing
	 * where it began (Q15); while sunk the character takes no step and uses no other skill, and what already burns on it
	 * keeps burning, because untargetable stops blows and not damage over time (Q16); the character is hidden while sunk
	 * and the burst is the landing's own (Q17).
	 */
	static const TCHAR* LeapHeldSinkSecondsStat;

	/** What `LeapHeldSinkSecondsStat` holds for this skill: nought for a skill that is not a leap, and with no row. */
	float HeldSinkSeconds() const;

	/** Whether this skill has its character sunk right now. Read by tests and by `IsSinking`. */
	bool IsSunk() const { return bSunk; }

	/**
	 * Whether `Who` is sunk by a held leap, or inside an enemy (`StepInside`), right now: it takes no step and uses no
	 * other skill.
	 */
	static bool IsSinking(const AActor* Who);

	/** That skill of `Who`'s, or null: sunk, inside an enemy, hanging over its point, or under the floor with others. */
	static UCataclysmMovementSkill* StayOf(const AActor* Who);

	/**
	 * End every such stay in `World`, for the floor under it is gone (`UCataclysmFloorContents::ClearTheFloor`). NOBODY IS STRUCK,
	 * nothing lands, nobody steps on into another enemy and nobody is moved: each is seen again, solid and touchable, where they
	 * stand. Ruled by the coordinating session 2026-12-23. @return how many
	 */
	static int32 EndEveryStay(UWorld& World);

	/**
	 * UNDER ITS SKIN, `Mode=Inside` (2026-12-22, the owner's choice of 2026-12-21): "You step inside an enemy up to 10
	 * m away, a boss too, and nothing can touch you there. The others crowd around it to get at you. Then you cut your
	 * way out through its back."
	 *
	 * - The use is paid at the press; its cooldown starts when the character comes out, however it comes out.
	 * - Inside, the character is hidden and untargetable as a sunk one is, goes where the enemy goes, takes no step and
	 *   uses no other skill. Its body lets others pass, so the enemy still walks and the others reach it.
	 * - It comes out when the key is let go, when `Duration` is up, or when the enemy dies or is gone: behind the
	 *   enemy, where Shadow Step puts its user (`UCataclysmMovement::PlaceBehind`).
	 * - THEN THE BLOWS: the enemy takes `MinDamagePercent` rising to `MaxDamagePercent` over `Duration`, always as a
	 *   blow from behind, and every other enemy within `Radius` of it the row's own Damage Percent.
	 * - A use no key made (a triggered skill) comes out at once, since nothing can let go of its key.
	 */
	bool IsInside() const { return bInside; }

	/**
	 * `inside_steps_on_within_metres`, `inside_steps_on_percent` and `inside_steps_on_times`: "If the enemy you cut your way out of
	 * dies, you step at once into the nearest enemy within 6 meters and come out of it for 400%, up to 2 more times" (VOI-DAG-U-1,
	 * approved by the owner 2026-12-23). The nearest to the dead one that is in its sight. Each step shows for
	 * `StepOnStaysSeconds`, and coming out of it strikes that enemy alone, from behind; the others were struck once, by the first.
	 * An enemy that died while the character was still inside it counts as one it cut its way out of. No gameplay attribute.
	 */
	static const TCHAR* InsideStepsOnWithinMetresStat;
	static const TCHAR* InsideStepsOnPercentStat;
	static const TCHAR* InsideStepsOnTimesStat;
	static constexpr float StepOnStaysSeconds = 0.15f;

	/** How many times this use has stepped on. Read by tests. */
	int32 StepsOnMade = 0;

	/**
	 * `inside_stay_seconds` and `inside_host_obeys`: "While you are inside an enemy, it walks where you aim and attacks other
	 * enemies, and you can stay up to 4 seconds. The damage still stops growing after 2 seconds. A Boss does not obey"
	 * (VOI-DAG-U-2, approved by the owner 2026-12-23). It attacks the enemy nearest the aim within `HostAttacksWithinCm` of it, and
	 * with none there it walks to the aim. For as long as the character is inside, and `HostObeysForSeconds` more. No gameplay
	 * attribute.
	 */
	static const TCHAR* InsideStaySecondsStat;
	static const TCHAR* InsideHostObeysStat;
	static constexpr float HostAttacksWithinCm = 300.0f;
	static constexpr float HostObeysForSeconds = 0.3f;

	/**
	 * `leap_held_hang_seconds`, `leap_hang_draws_within_metres` and `leap_hang_draws_metres_per_second`: "Hold Gravity Drop to hang
	 * above the point for up to 1.5 seconds: every enemy within 8 meters of it is drawn toward it at 3 meters a second until you let
	 * go and fall" (VOI-HAM-M-1, approved by the owner 2026-12-23). Paid for at the press. The character is over the point at once,
	 * takes no step and uses no other skill, and bodies pass under it; it CAN be struck. A tap falls at once. The landing is the
	 * skill's own. Not a free copy, which nobody holds. HOW HIGH IT IS SEEN is the look's. No gameplay attribute.
	 */
	static const TCHAR* LeapHeldHangSecondsStat;
	static const TCHAR* LeapHangDrawsWithinMetresStat;
	static const TCHAR* LeapHangDrawsMetresPerSecondStat;

	/** Whether the character hangs over the point now. Read by the look and by tests. */
	bool bHanging = false;

	/**
	 * `blink_held_under_seconds` and `blink_held_under_percent_per_second`: "Hold Dragged Under to stay under the floor for up to 2
	 * seconds, with the enemies you took along. Nothing can touch you, and each of them takes 50% weapon damage a second. Let go to
	 * come up" (VOI-WHP-M-1, approved by the owner 2026-12-23). THE ENEMIES THE SKILL TAKES ALONG are those beside the character at
	 * the press that may be moved: they are out of sight, act not, and nothing else touches them either. The damage is not a hit.
	 * The aim at the release says where everybody comes up, and then the skill does what it always does there. Paid for at the
	 * press. Not a free copy, which nobody holds. No gameplay attribute.
	 */
	static const TCHAR* BlinkHeldUnderSecondsStat;
	static const TCHAR* BlinkHeldUnderPercentPerSecondStat;

	/** Whether the character is under the floor now, and with how many. Read by the look and by tests. */
	bool bUnderTheFloor = false;
	int32 HowManyAreHeldUnder() const { return HeldUnder.Num(); }

	/** The enemy it is inside, or null. */
	AActor* InsideOf() const { return HostOfTheStay.Get(); }

	/** The character comes out and strikes. Public so a test lets go of the key by calling it. */
	void ComeOut();

	/** The last coming out's blow on the enemy it was inside, in percent of weapon damage. Nought for one that died. */
	float HostPercentDealt = 0.0f;

	/** Whether this skill goes to an enemy (`Mode=Inside`, or `SwapsWithEnemy=1`) and `Self` has none it may go to. */
	bool HasNoEnemyToGoTo(AActor* Self, const FCataclysmSkillShapeParams& Now) const;

	/** The key came up: a sunk character bursts out, one inside an enemy comes out. Nothing for every other move. */
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle,
							   const FGameplayAbilityActorInfo* ActorInfo,
							   const FGameplayAbilityActivationInfo ActivationInfo) override;

	/** The burst: the leap's own landing, where the character sank. Public so a test lets go of the key by calling it. */
	void BurstFromTheSink();

	/**
	 * The key went down again while this use runs: a leap's return (`MovementReturnsWithinSecondsStat`) when its window
	 * is open. Nothing for every other movement skill, as before. ONLY A PRESS MADE AFTER THE KEY CAME UP: the input
	 * arrives every frame the key is held, as `UCataclysmStrikeSkill::InputPressed` says.
	 */
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle,
							  const FGameplayAbilityActorInfo* ActorInfo,
							  const FGameplayAbilityActivationInfo ActivationInfo) override;

	/** The return: the character goes back to `ReturnTo`, and the use ends. Public so a test can press by calling it. */
	void LeapBack();

	/** The marker drawn at the held mark (`ACataclysmRecallMarker`), or null when none is held. Read by tests. */
	class ACataclysmRecallMarker* DrawnMark() const;

	/**
	 * Where a backward move from `Start` lands: `RangeCm` along the floor AWAY from `Aimed`, at `Start`'s height; with
	 * the aim on `Start` itself, away from `Facing`. W12 (issue #2972), Recoil Dash. Static so a test asks it directly.
	 */
	static FVector BackwardDestination(const FVector& Start, const FVector& Aimed, float RangeCm, const FVector& Facing);

	/**
	 * One arrival of a move that repeats. `Mode=Flicker`.
	 *
	 * ONE ROW STATES IT: the Dagger's Everywhere at Once, "for 4 seconds you are
	 * nowhere long enough to be hit. You flicker between every enemy within 10
	 * meters, striking each from behind as you arrive for 30% weapon damage and
	 * setting them alight."
	 *
	 * EVERY ENEMY, ONE AT A TIME, IN A CIRCUIT. Each firing takes the next
	 * creature in the list gathered when the skill went up and moves to it. When
	 * the list runs out it starts again, which is what "flicker between" says: a
	 * four second skill at a third of a second an arrival makes twelve arrivals,
	 * and a fight with three enemies is meant to see each of them four times
	 * rather than to stop after three.
	 *
	 * THE LIST IS FIXED WHEN THE SKILL GOES UP and searched again only once nobody in it is left to strike. That stops the
	 * skill chasing a fleeing enemy across the level, because each arrival moves the caster and a fresh search at every
	 * one would be centred somewhere new every time.
	 *
	 * ANYTHING THAT DIED OR LEFT IS SKIPPED. With a circuit spent, a fresh one is gathered round where the caster stands:
	 * Danse Macabre since N10, and every flicker since the owner's answer of 2026-12-21. With nobody there either the
	 * caster stands where it is, still untouchable, and its other skills may be used again: `bNobodyLeftToStrike`.
	 *
	 * Public so a test can drive it without a world that ticks.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	void FlickerOnce();

	/** How many arrivals a flicker has made. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 Arrivals = 0;

	/**
	 * `flicker_arrives_nearest_aim`, a flag: "Everywhere at Once goes where you point: each arrival is at the enemy
	 * nearest your cursor, not the next one in turn" (Everywhere at Once's skill enchantment, DEM-DAG-U-1, accepted by
	 * the coordinating session 2026-12-19). Asked with the skill's tags at each arrival. Above nought, each arrival of a
	 * flicker (`FlickerOnce`) is at the living enemy whose body is nearest the aim as it is then (`AimPoint`, read again
	 * at every arrival), when that body is within `ArrivalNearestAimCm` of it and the enemy within the flicker's own
	 * reach (`ScaledRangeCm`) of where the run began (`FlickerBeganAt`); with none, that arrival takes the next enemy in
	 * the circuit, as without the row. The circuit's place is not moved by an aimed arrival. REPEAT ARRIVALS AT ONE
	 * ENEMY ARE KEPT, ruled 2026-12-19: a flicker already strikes a lone enemy at each of its arrivals. The search is
	 * Shadow Step's shape (`UCataclysmShadowImages::ShadowStepTarget`) without its sight test, which the circuit does not
	 * make either. Path of Exile's Flicker Strike, 3.15.0, targets "enemies near your cursor", the nearest precedent. No
	 * gameplay attribute.
	 */
	static const TCHAR* FlickerArrivesNearestAimStat;

	/** Whether a row gives this skill `FlickerArrivesNearestAimStat`. */
	bool ArrivesNearestAimWithRows() const;

	/** How near the aim an enemy's body must be for an aimed arrival: 4 m, the circuit's own gather. A judgement. */
	static constexpr float ArrivalNearestAimCm = 400.0f;

	/**
	 * For `FlickerArrivesNearestAimStat`: the living enemy whose body is nearest `Aim`, within `ArrivalNearestAimCm` of
	 * it and within the flicker's reach of `FlickerBeganAt`, or null. Public for tests.
	 */
	AActor* EnemyNearestTheAimForAnArrival(const FVector& Aim) const;

	/** Whether the last arrival went where the aim chose rather than to the next in the circuit. Read by tests. */
	bool bLastArrivalChoseByAim = false;

	/** Where the caster stood when this flicker's circuit was gathered. */
	FVector FlickerBeganAt = FVector::ZeroVector;

	/**
	 * The seconds between this use's arrivals: a circling flicker's row `Interval`, or a chain's `SecondsPerChainStep`,
	 * divided by `UCataclysmBasicAttack::AttackSpeedRatioFor` and never below
	 * `UCataclysmBasicAttack::FastestSwingSeconds`. More attack speed, more arrivals in the flicker's same `Duration`,
	 * and a chain's same steps sooner (attack speed's intervals, ruled 2026-12-13 and 2026-12-14). Set once as the
	 * flicker or the chain starts; nought before. Read by tests.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float SecondsBetweenArrivals = 0.0f;

	/** `UCataclysmBasicAttack::ScaledInterval` of `Stated` at this skill's ratio now. */
	float ScaledByAttackSpeed(float Stated) const;

	/**
	 * Take one enemy death that happened while this flicker runs into account: pay the row's `KillFervour`, and lengthen
	 * the flicker by its `DurationPer`, to its `MaxDuration` in all. Issue #2885, the Death draft's N6 and N10, slice
	 * DS3: the Sword's Danse Macabre, "every enemy that dies during the dance gives you 5 Fervour and adds half a second
	 * to it, up to 8 seconds in all".
	 *
	 * CALLED FROM `UCataclysmSkillTemplate::NoteKill`, which the enemy death path calls once per death, as Butcher's
	 * Heat's `UCataclysmSelfBuffSkill::NoteKill` is: the precedent the draft names, so "every enemy that dies during the
	 * dance" is every death the character is told of, whoever dealt it. Nothing for any move but a running flicker
	 * stating `ScalingSource=Kill` (`UCataclysmKillFervour::CountsTheDeathsWhileItRuns`).
	 *
	 * THE UNTARGETABILITY IS LENGTHENED WITH IT, for a row stating `Untargetable=1`: "nothing can touch you between
	 * arrivals" is the whole dance, however long it runs.
	 *
	 * Public so a test can drive it without killing anything.
	 *
	 * @param Victim  who died: the payment is a kill's only when that death is this character's
	 *                (`UCataclysmKillFervour::IsCreditedTo`, 2026-12-21)
	 * @return whether it was taken into account
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	bool NoteADeathWhileItRuns(const AActor* Victim);

	/** How long this flicker now runs in all, after any lengthening. Read by tests. Issue #2885, N10. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float FlickerSecondsInAll = 0.0f;

	/** How many deaths this flicker has been told of while it runs. Read by tests. Issue #2885, N10. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 DeathsDuringTheFlicker = 0;

	/**
	 * Whether this flicker's last arrival found nobody to strike. The owner, 2026-12-21: "When Everywhere at Once or Danse
	 * Macabre has no enemy left in reach, you can use your other skills again, and the first one you use ends it." While it
	 * is set the run keeps no other skill waiting; an enemy that comes within reach before one is used is struck, and the
	 * others wait again.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	bool bNobodyLeftToStrike = false;

	/**
	 * End every flicker of `User` that has nobody left to strike, and its untouchability with it. Called where a press of
	 * another skill or of the basic attack begins a use (`UCataclysmSkillTemplate::CommitAndBegin`).
	 */
	static void EndFlickersWithNobodyLeft(UCataclysmAbilitySystemComponent* User);

	/** How many fresh circles a flicker has gathered since its first. Read by tests. N10. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 FreshCirclesGathered = 0;

	/**
	 * The creature a `Swap` traded places with, or null. Read by tests.
	 *
	 * THE STAFF'S VESSELSTEP IS THE ONE ROW: "trade places with a creature you
	 * command up to 14 meters away." It is the only movement mode whose
	 * destination is a creature rather than a place, which is why it is the only
	 * one that has anything to record here.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	TObjectPtr<AActor> SwappedWith;

	/**
	 * Strike whatever the charge has passed through since this was last asked.
	 *
	 * ONE ROW STATES IT: the Greatsword's Inexorable, "begin an advance that
	 * cannot be turned aside. You charge 14 meters in 1.5 seconds, immune to
	 * crowd control and unable to change direction or stop, throwing aside and
	 * setting alight everything you pass through. The further you charged, the
	 * harder it hits."
	 *
	 * IT NO LONGER MOVES ANYTHING, AND UNTIL 2026-09-02 IT DID. It used to
	 * teleport the character 46.7cm with `SetActorLocation`, ten times a second.
	 * That is what the project owner saw in the first play session: the camera
	 * held still for five rendered frames and then jumped, and the character slid
	 * rather than walked, because the walk animation is driven by the movement
	 * component's velocity and a teleport never writes one. Issue #1169.
	 *
	 * `UCharacterMovementComponent` MOVES THE CHARACTER NOW, through the root
	 * motion source `BeginAdvance` applies. That gives a real velocity, so the
	 * animation and the camera both follow, and the movement component does the
	 * sweeping, so a charge still stops against a wall.
	 *
	 * SO THIS IS AN OBSERVER. It notices how far the character has actually
	 * moved since it was last asked, adds that to the tally, and strikes what
	 * the line between the two positions passed through. Ten times a second is
	 * often enough to miss nothing, because the search covers the whole line
	 * rather than a point.
	 *
	 * A CHARGE WITHOUT A DURATION IS UNCHANGED AND STILL ARRIVES AT ONCE. The
	 * Fist's Cinder Rush and the Whip's Reel both state `Mode=Charge` and no
	 * duration, and both are one move to a point that hits what the line crosses.
	 * Stating a duration is what makes a charge last.
	 *
	 * THE DIRECTION IS FIXED AT THE CAST AND NEVER RE-READ, which is what "cannot
	 * be turned aside" and "unable to change direction" say. Reading the cursor
	 * each step would make it a chase.
	 *
	 * IT HITS WHAT IT PASSES AND NOTHING TWICE. A creature the charge runs
	 * through is struck once and remembered afterwards -- without that, it would
	 * strike whatever it was standing beside on every one of its searches.
	 *
	 * A TEST HAS TO MOVE THE CHARACTER ITSELF BEFORE CALLING THIS. A world built
	 * by `UWorld::CreateWorld` is never ticked, so no root motion is ever
	 * applied, and the test fighters are plain actors with no movement component
	 * for it to be applied to. What a search DOES is covered; that the engine
	 * moves the character is covered by asking whether the root motion source was
	 * applied, in `Cataclysm.Skills.AnAdvanceHandsItsMovementToTheMovementComponent`.
	 *
	 * Public so a test can drive it without a world that ticks.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	void AdvanceOneStep();

	/** For a charge that is worth more with every metre, how much of twice its row's own way it has run: half when it runs that way out. */
	virtual float HowFullItsBlowIs() const override;

	/**
	 * Whether a skill this character is running is walking it right now.
	 *
	 * WHAT ASKS: the player controller's movement gate. The Greatsword's
	 * Inexorable is "an advance that cannot be turned aside ... unable to change
	 * direction or stop", so while it runs the player's own movement input is
	 * refused and the skill's step timer is the only thing moving the character.
	 *
	 * NOT AN ENTRY IN `Immune`, THOUGH IT REFUSES SOMETHING. That parameter names
	 * effects done TO a character by somebody else, from a closed list the design
	 * document supplies. Being carried along by your own skill is not one of
	 * them, and putting it there would have meant inventing a value the design
	 * never wrote.
	 *
	 * ASKED RATHER THAN FLAGGED, which is the shape every other question of this
	 * kind in this file takes: a skill that lasts IS an active ability while it
	 * lasts, so nothing has to be written onto the character and nothing has to
	 * be cleared when it ends, is cancelled, or its owner dies.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	static bool IsBeingWalkedByASkill(const AActor* Who);

	/**
	 * Whether a skill of this character's own is carrying it right now: a lasting charge, or a blink turned into a flight
	 * (`BeginTheFlight`). Asked by what counts or answers walking: Headlong's metres and Never Lets Go (2026-12-22). Every
	 * other movement skill moves its user within one frame, which `UCataclysmMovement::MoveWithoutSticking` and
	 * `NoteRelocatedInstantly` record.
	 */
	static bool IsCarriedByASkill(const AActor* Who);

	/**
	 * Which way a skill is carrying this character, or a zero vector.
	 *
	 * WHAT ASKS, AND WHY A ROOT MOTION SOURCE IS NOT ENOUGH BY ITSELF.
	 * `ACataclysmPlayerController::PostProcessInput` feeds this back to the pawn
	 * as movement input every frame while a charge runs. The root motion source
	 * decides where the character goes and how fast; this decides what the
	 * movement component THINKS about it, and two things read that rather than
	 * the velocity:
	 *
	 * - `ABP_Unarmed`, the animation Blueprint, sets its `ShouldMove` flag from
	 *   `GroundSpeed > 0.01 AND GetCurrentAcceleration != 0`. Read out of the
	 *   asset's own event graph on 2026-09-02. Root motion writes velocity and
	 *   never writes acceleration, so a charged character was moving with the
	 *   idle animation playing -- which the project owner reported as sliding.
	 * - `bOrientRotationToMovement` turns the character to face its
	 *   ACCELERATION, not its velocity, so without this a charge could carry a
	 *   character sideways.
	 *
	 * IT CHANGES NEITHER THE SPEED NOR THE DIRECTION OF TRAVEL. The root motion
	 * source is in `Override` mode, so whatever velocity the input would have
	 * produced is discarded. This is the skill saying which way it is going, not
	 * a second thing pushing.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	static FVector AdvanceDirectionFor(const AActor* Who);

	/** How many steps a lasting charge has taken. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 StepsTaken = 0;

	/**
	 * W11, the War weapon skills (issue #2972): set off the caster's skill traps near where a move that arrives at once
	 * arrived, for a row stating `SetsOffTrapsWithin`. The Spear's Cavalry Charge: "On arrival, slam them into the ground
	 * -- any active trap within 3 meters of the landing point is immediately triggered centered on the slammed enemy."
	 *
	 * CENTRED ON THE SLAMMED ENEMY, as the sentence says: the first of `Struck` still there, where the move's own blow
	 * and its drag have left it, or `ArrivedAtPoint` when the move struck nothing. Every skill trap of `Self`'s standing
	 * within the row's metres of that centre, along the floor, armed or not, is recorded by the existing forced set-off
	 * (`ACataclysmMinion::SetOffSkillTrapsNear`) -- the plan's reading 11, accepted 2026-11-28: skill traps only, through
	 * the existing set-off -- and the player's queue is drained (`DrainQueuedSkillTrapSetOffs`), which sets each off at
	 * its own triggering enemy now, or once the activation that locked the ability list has ended.
	 *
	 * `Self` IS PASSED, as `ApplyStatedHitMarksTo` takes its caster, so a test can drive it without a granted skill.
	 * Called by `ActivateAbility` after the arrival's blow, its effects and its detonations. Nothing for a row stating
	 * no `SetsOffTrapsWithin`.
	 *
	 * @return how many traps were recorded to go off
	 */
	int32 SetOffTrapsOnArrival(AActor* Self, const TArray<AActor*>& Struck, const FVector& ArrivedAtPoint);

	/** How many traps the last arrival recorded to go off (`SetOffTrapsOnArrival`). Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 TrapsSetOff = 0;

	/** Where the last arrival's trap set-off was centred (`SetOffTrapsOnArrival`). Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	FVector TrapSetOffCentre = FVector::ZeroVector;

	/**
	 * THE WAR WEAPON SKILLS' SHARED PIECE A (issue #2972, slice WS3): the trap the last use left at its departure point,
	 * for a row stating `LeavesTrapAtDeparture=1`, or null. Placed by `ActivateAbility` once the move has been made, at
	 * the point the caster stood on before it (`UCataclysmSkillTemplate::LeaveTrapAt`), so the trap is not in the mover's
	 * way. Only a move that arrives once leaves one: a flicker and a walked charge leave this function early, and the
	 * generator refuses the key on both. Emptied as each use begins. Read by tests.
	 */
	UPROPERTY()
	TObjectPtr<ACataclysmMinion> DepartureTrapLeft;

	/**
	 * `movement_traps_beside_passed_enemies`: "Your Vanishing Trap leaves a blade trap beside every enemy you passed, up
	 * to 4, not only at your start" (Vanishing Trap's skill enchantment, WAR-DAG-M-6, accepted by the coordinating session
	 * 2026-12-19). Flat, a count, asked with the skill's tags. Above nought, for a row stating `LeavesTrapAtDeparture=1`,
	 * the move also leaves its trap (`LeaveTrapAt`, the departure trap's own row) where each enemy stood within the row's
	 * `DepartureTrapNeedsEnemyWithin` of the line it covered, nearest its start first, at most this many, besides the trap
	 * at its start. EACH TRAP AN ENEMY SETS OFF STRIKES AS ITS OWN, with no record shared between them: the trap ruling
	 * of 2026-12-05, which every trap set off on its own follows (`ACataclysmMinion::WentOffTogetherWith`, ruled for this
	 * row 2026-12-19). No gameplay attribute.
	 */
	static const TCHAR* MovementTrapsBesidePassedEnemiesStat;

	/** What `MovementTrapsBesidePassedEnemiesStat` comes to for this skill, rounded down: nought with no row. */
	int32 TrapsBesidePassedEnemies() const;

	/** The traps the last use left beside the enemies it passed, in the order placed. Emptied as each use begins. */
	UPROPERTY()
	TArray<TObjectPtr<ACataclysmMinion>> TrapsLeftBesidePassed;

	/**
	 * `blink_leaves_a_decoy_seconds`: "Foul Wake leaves a burning after-image at your start that every enemy within 8
	 * meters attacks for 3 seconds, then it bursts for 80% weapon damage" (Foul Wake's skill enchantment, DEM-WND-M-1,
	 * accepted by the coordinating session 2026-12-19). Flat, in seconds, asked with the skill's tags once a BLINK has
	 * moved its user (`LeaveTheDecoyAt`, after the departure trap). Above nought, a decoy is left at the point the user
	 * left (`ACataclysmMinion::LeaveFoulWakeDecoy`): its own kind, a machine of the Effigy's 300 health that does not
	 * move and attacks nothing, seen by no gadget or device count, taunting every enemy within `DecoyTauntRadiusCm`
	 * every `DecoyTauntEverySeconds` (bosses and the rest are refused by `UCataclysmTaunt::ApplyTaunt` as ever).
	 * - IT RESERVES FERVOUR LIKE ANY MINION (ruled 2026-12-19), `ACataclysmMinion::FoulWakeDecoyFervourReserve`: with no
	 *   room there is no decoy, AND THE BLINK STILL HAPPENS. The escape is never refused. The reserve goes with it.
	 * - After its seconds, OR WHEN IT IS KILLED BEFORE THEM (ruled), it bursts once (`BurstTheDecoy`): one hit of
	 *   `DecoyBurstPercent` weapon damage, with the skill's burn chance, on every enemy within the skill's own radius
	 *   times area of effect (`ScaledRadiusCm`, 3.5 m: ruled), and goes.
	 * Its timer belongs to the decoy and not to this skill, whose use has ended long before. Diablo 3's Mirror Image
	 * (Mocking Demise) and Teleport (Fracture) leave decoys; this one taunts and bursts. No gameplay attribute.
	 */
	static const TCHAR* BlinkLeavesADecoySecondsStat;

	/** What `BlinkLeavesADecoySecondsStat` comes to for this skill, in seconds: nought with no row, never below. */
	float DecoySecondsWithRows() const;

	/** How far the decoy's taunt reaches, in centimetres: the sentence's 8 metres, not widened by area of effect. */
	static constexpr float DecoyTauntRadiusCm = 800.0f;

	/** How often the decoy taunts again, in seconds. */
	static constexpr float DecoyTauntEverySeconds = 1.0f;

	/** The weapon damage per cent the decoy's burst deals: the sentence's 80%. */
	static constexpr float DecoyBurstPercent = 80.0f;

	/** The decoy the last use left, or null when it left none. Read by tests. */
	TWeakObjectPtr<ACataclysmMinion> DecoyLeft;

	/** How many decoys this skill's uses have burst, and how many enemies their bursts struck in all. Read by tests. */
	int32 DecoysBurst = 0;
	int32 DecoyBurstBlows = 0;

	/** Leave a decoy at `Where` for `Seconds`, with its burst timed on the decoy itself. Answers it, or null. */
	ACataclysmMinion* LeaveTheDecoyAt(const FVector& Where, float Seconds);

	/** Burst `Decoy` once: its hit on every enemy in reach, then it goes unless it is already dead. Public for tests. */
	void BurstTheDecoy(ACataclysmMinion* Decoy);

	/** A death heard while a decoy stands: a decoy of this skill's killed before its seconds bursts now. */
	void OnSomeoneDiedNearADecoy(const struct FCataclysmDeathNotice& Notice);

	/** The handle of this skill's hearing of deaths, held while any decoy of it stands. */
	FDelegateHandle DecoyDeathHandle;

	/**
	 * How far a lasting charge has walked, in centimetres. Read by tests.
	 *
	 * WHAT `ScalingSource=Meter` COUNTS. Inexorable: "the further you walked, the
	 * harder it hits." Measured as the distance actually covered rather than as
	 * the distance from where it began, so an advance that walks into a wall
	 * stops adding to it -- which is the honest reading of "the further you
	 * walked".
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float WalkedCm = 0.0f;

	/**
	 * How many degrees a walked charge may still turn toward the aim (`ChargeTurnDegreesStat`). Set as the walk
	 * begins, nought for a walk sent in a rolled direction, and lowered by each turn. Read by tests.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float TurnDegreesLeft = 0.0f;

	/**
	 * Where a walked charge began. Read by `FinishAdvance` for the ground, the zone and the explosion a row leaves where
	 * the walk began, and by tests. Until 2026-12-09 that point was worked out at the end as the arrival less the
	 * direction times the distance walked, which is only true of a walk that went in a straight line.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	FVector WalkStart = FVector::ZeroVector;

	/** Where a walked charge stood at each step that turned it, in order: the corners of its path. Read by tests. */
	TArray<FVector> TurnPoints;

	/**
	 * Whether this skill is holding a mark to return to. `Mode=Recall`.
	 *
	 * THE DAGGER'S ECHO IS TWO PRESSES AND THIS IS WHICH ONE THE NEXT WILL BE.
	 * "Leave a burning after-image where you stand. For 8 seconds you may return
	 * to it from anywhere within 14 meters."
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	bool HasMark() const;

	/** Where a held mark is. Meaningless when `HasMark` is false. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	FVector MarkedAt = FVector::ZeroVector;

private:
	/**
	 * When a held mark stops being usable, on the world's clock.
	 *
	 * A DEADLINE RATHER THAN A TIMER, so nothing has to be cancelled. Echo's mark
	 * is not an object and does nothing while it waits; it only has to answer
	 * whether it is still good at the moment the player presses again. A timer
	 * would need clearing when the ability ended, when the character died and
	 * when a second cast replaced the mark, and each of those is a way to leave
	 * one running.
	 */
	double MarkExpiresAt = 0.0;

	/**
	 * The marker drawn at the mark, for as long as the mark is held. Drawn for every mark since 2026-12-12; until then
	 * nothing showed where it was. Its lifespan is the mark's window, and the return destroys it as it spends the mark.
	 */
	TWeakObjectPtr<class ACataclysmRecallMarker> DrawnMarkActor;

	/** The circuit a flicker walks, fixed when the skill goes up. */
	TArray<TWeakObjectPtr<AActor>> FlickerCircuit;

	/** Which of them the next arrival takes. */
	int32 NextInCircuit = 0;

	FTimerHandle FlickerTimer;

	/** Ends a flicker when its duration runs out. */
	void FinishFlicker();

	/**
	 * Set `bNobodyLeftToStrike`, and when that changes let the player's other skills go, or keep them waiting again. Only a
	 * player's press keeps anybody waiting (`UCataclysmSkillTemplate::CommitAndBegin`), so for any other use only the flag.
	 */
	void NoteNobodyLeftToStrike(bool bNobody);

	/** Set by `ApplyCooldown` when it put this use's cooldown off to its end; `EndAbility` starts it. */
	mutable bool bCooldownWaitsForTheEnd = false;

	/** Set while `EndAbility` starts the put-off cooldown, so `ApplyCooldown` starts it rather than waiting. */
	mutable bool bStartingTheCooldownAtTheEnd = false;

	/**
	 * Gather a fresh circuit of every living enemy within the move's range of `Around`, nearest first, and start it from
	 * its first. Issue #2885, N10: "re-gathering its circle", so a dance lengthened past the enemies it began among goes
	 * on to the next within reach rather than standing still. @return whether anything was gathered
	 */
	bool GatherAFreshCircle(const FVector& Around);

	/** What a worn row gives this skill for `RiderStat`, asked with the skill's own tags. Nought with no row. */
	float WornRowStat(const TCHAR* RiderStat) const;

public:
	/**
	 * `pulls_to_its_arrival`: "Vanishing Point drags the enemies it strikes to where you arrive, not to where you left"
	 * (VOI-SPR-M-1, approved by the owner 2026-12-23), for a blink stating `PullsToStart=1`. 1 or absent. No gameplay attribute.
	 */
	static const TCHAR* PullsToItsArrivalStat;

	/**
	 * `blink_leaves_a_tear_seconds`: "Step Between leaves a tear for 3 seconds between the place you left and the place you
	 * reached. Each enemy that crosses it is silenced for 1.5 seconds and splintered, once" (VOI-WND-M-1, approved by the owner
	 * 2026-12-23). For a blink. The silence lasts as the skill's own does. An enemy that stands in the tear as it opens is taken
	 * by it too. It deals no damage of its own and is no hit. No gameplay attribute.
	 */
	static const TCHAR* BlinkLeavesATearSecondsStat;

	/** How near the tear's line a creature's body comes to cross it, in centimetres. A judgement: the width is not stated. */
	static constexpr float TearHalfWidthCm = 100.0f;

	/** Leave that tear between the two places. */
	void LeaveATear(const FVector& Left, const FVector& Reached) const;

	/**
	 * `blink_changes_the_two_places`: "Fold Space changes the two places: enemies within 5 meters of where you arrive are put
	 * where you left, and those around where you left are put where you arrive. It does not drag them. A Boss stays where it is"
	 * (VOI-STF-M-1, approved by the owner 2026-12-23). For a blink, and the 5 meters are its own radius, so whoever it strikes is
	 * moved. EACH KEEPS ITS PLACE IN ITS CIRCLE: one that stood 2 meters north of the one point stands 2 meters north of the
	 * other. Where that is in a wall or behind one it is put near the point instead, as `CarryEnemiesTo` puts one, and with no
	 * room there it stays. One that stood in both circles belongs to the nearer point. 1 or absent. No gameplay attribute.
	 */
	static const TCHAR* BlinkChangesTheTwoPlacesStat;

	/** Whether a row makes this blink do that. */
	bool ChangesTheTwoPlaces() const;

	/** Exchange those round the two points. Nothing with no row, or when the two are less than a metre apart. */
	void ChangeTheTwoPlaces(const FVector& Left, const FVector& Reached);

	/**
	 * `movement_ready_again_dragging` and `movement_ready_again_times`: "If Fall Inward drags at least 4 enemies, it is ready
	 * again at once, at most twice in a row" (VOI-GS-M-1, approved by the owner 2026-12-23). Its own cooldown comes back; the
	 * mana is paid each time. DRAGGED is moved by the landing, OR KILLED BY IT, so a blow strong enough to kill four does not
	 * lose what a weaker one keeps (a judgement). A use that drags fewer, and the one after the last in a row, starts the count
	 * again. A free copy, a gadget's or a trap's, neither counts nor is counted. No gameplay attribute.
	 */
	static const TCHAR* MovementReadyAgainDraggingStat;
	static const TCHAR* MovementReadyAgainTimesStat;

	/** How many uses in a row have made this skill ready again, and when the last did. Read by tests. */
	int32 ReadyAgainInARow = 0;

	/** What shows that it is ready again when it would not be by now. It is over with the next use, and when the cooldown it gave back would have run out. */
	TArray<TWeakObjectPtr<UObject>> ReadyAgainLooks;
	double ReadyAgainAtSeconds = 0.0;

	/** Give the cooldown back for `Dragged` enemies, for `MovementReadyAgainDraggingStat`. Nothing with no row. */
	void ReadyAgainFor(int32 Dragged);

private:

	/**
	 * Turn a steered walk toward the aim, standing at `From`: by the signed angle from `Advance` to the aim along the
	 * ground, at most `ChargeTurnDegreesPerStep` and at most `TurnDegreesLeft`, and hand the new direction to the
	 * movement component's running force. Nothing while no turn is left, or with no aim away from `From`. Called by
	 * `AdvanceOneStep` before its line search.
	 */
	void TurnTowardTheAim(const FVector& From);

	/**
	 * The creature a `Swap` trades places with, and where each of the two will stand. Issue #2792.
	 *
	 * THE NEAREST CREATURE THE CHARACTER COMMANDS AND CAN SEE, within the skill's range, FOR WHICH BOTH FIT: the
	 * character in the creature's place and the creature in the character's. Each place is the other body's spot
	 * with the mover's bottom where the other's bottom was, so each stands on the ground the other stood on; then
	 * fitted by `UWorld::FindTeleportSpot`, which moves it out of anything that blocks the mover's collision or
	 * refuses it. A creature for which either does not fit is passed over for the next nearest.
	 *
	 * EACH BODY LEAVES THE OTHER OUT OF ITS FIT, through `IgnoreActorWhenMoving`, which the fit reads: at the
	 * moment of asking, each place is occupied by the other body, which is about to leave it. What either body
	 * ignored before is left as it was.
	 *
	 * @return false, with nothing written, when no such creature fits
	 */
	bool ChooseTradePartner(AActor* Self, AActor*& OutPartner, FVector& OutSelfTo, FVector& OutPartnerTo) const;

	/**
	 * Whether `Self` fits in `Partner`'s place and `Partner` in `Self`'s, each with its feet where the other's were, and
	 * where each would stand: `ChooseTradePartner`'s test for one creature, also asked by Pale Stride's swap
	 * (`MovementSwapsWithTargetStat`). @return false, with nothing written, when either does not fit
	 */
	static bool FitInEachOthersPlaces(AActor* Self, AActor* Partner, FVector& OutSelfTo, FVector& OutPartnerTo);

	/**
	 * Leave a mark at `At` for the row's window, drawn there, replacing any drawn before: the first press of a return,
	 * and a return a row makes leave one (`MovementReturnLeavesAMarkStat`).
	 */
	void LeaveMarkAt(const FVector& At);

	/**
	 * Grave Return's carry (`MovementReturnCarriesMetresStat`), Soul Herd's (`MovementLeapCarriesMetresStat`) and,
	 * since 2026-12-21, the Void Whip's Dragged Under's own (`TakesEnemiesAlong=1`, within its Radius): every enemy
	 * within that reach of `From` that may be relocated is put `CarriedDropCm` from `To`, where a spot is free THAT
	 * `To` CAN SEE. Until that day the spot could be behind a wall `To` stood beside, and so outside the room. An enemy
	 * with no such spot stays where it is. Records those moved in `EnemiesCarried`.
	 */
	void CarryEnemiesTo(const FVector& From, const FVector& To);

	/**
	 * Put every enemy in `EnemiesCarried` back where it stood. FOR A LEAP OR A RETURN THAT A WALL STOPPED SHORT
	 * (2026-12-21): the carry is made before the move, to the point aimed at, so it is undone and made again to where
	 * the character stands (`ActivateAbility`).
	 */
	void PutTheCarriedBack();

	/** Shows each of `EnemiesCarried` dragged along (`Dragged`), for a skill that has a look for that. Once the move is over. */
	void DrawTheCarried() const;

	/**
	 * The direction a wearer of `movement_random_direction` is sent, along the ground and of length one.
	 * `Cataclysm.MovementDirectionRoll` pins it for a test. @return false, and nothing written, with no row.
	 */
	bool RolledDirection(FVector& OutDirection) const;

	/** `movement_path_damage_percent`: one hit of the row's per cent to each of `Crossed` still alive. */
	void HitWhatThePathCrossed(const TArray<AActor*>& Crossed, float PercentOverride = -1.0f);

	/**
	 * HOLLOW STEP, the Death trees' slice C6e (2026-11-25), as ruled (H1, H2): "Your movement skill passes through
	 * enemies and hits each one." Whether this use carries `PassesThroughEnemiesStat`, asked with the skill's tags.
	 */
	bool PassesThroughEnemies() const;

	/** Let the mover's moves pass through hostile creatures, or restore them. Restored again in `EndAbility`. */
	void PassThroughEnemies(bool bThrough);

	/**
	 * A move that passed through enemies must not end inside one: if the mover's capsule overlaps a living hostile
	 * creature, it is put back along the line toward `LineStart` to the first point where it overlaps none, in steps
	 * of 10 centimetres, never past `LineStart`. As ruled (H1, condition 2).
	 */
	void StepOutOfEnemies(const FVector& LineStart);

	/**
	 * Every living enemy on the line from `From` to `To` that `AlreadyStruck` does not hold is hit once, at the skill's
	 * own percent, through `HitWhatThePathCrossed`. As ruled (H2): once a use, so the skill's own hit is not doubled.
	 * `PercentOfWeaponDamage` at nought or above replaces the skill's own percent: Pale Vault's fissure states "100%
	 * weapon damage" (DTH-SPR-M-5, 2026-12-19). Below nought, the default, the skill's own, as before.
	 */
	void HitTheLineOnce(const FVector& From, const FVector& To, const TArray<AActor*>& AlreadyStruck,
						float HalfWidthCm = -1.0f, float PercentOfWeaponDamage = -1.0f);

public:
	/**
	 * Whether a movement skill with `SkillTags` used by `Mover` carries `PassesThroughEnemiesStat` (Hollow Step), asked
	 * as every worn-row rider of this skill is: on the mover's ability system, with the skill's tags. `PassesThroughEnemies`
	 * asks this; public so the stat exemption probe reads the same answer (window death3-w3).
	 */
	static bool PassesThroughEnemiesFor(const AActor* Mover, const FGameplayTagContainer& SkillTags);

	/** The stat Hollow Step states: a movement skill that carries it passes through enemies and hits each one. PUBLIC,
	 *  so a test can grant it by name (window death3-w1 refused the private one). */
	static const TCHAR* PassesThroughEnemiesStat;

	/**
	 * TEST ONLY: while true, a charge's knockback goes straight away from the charger, as it did before the owner's
	 * ruling of 2026-12-13, so a test can measure the old behaviour as its control. Nothing in the game sets it.
	 */
	bool bKnockAsideOffForTest = false;

private:

	/**
	 * A CHARGE WITH A KNOCKBACK KNOCKS ITS ENEMIES ASIDE, OUT OF ITS LANE. The owner, 2026-12-13, asked "Should a charge
	 * with a knockback push enemies out to the side of its path, so the charge keeps going?": "yes". Before it, a shove
	 * went straight away from the charger, so an enemy on the line was pushed ahead and the charge was held against it
	 * for the rest of its run. Sets the line `ApplyKnockbackTo` pushes away from, square to it, and the lane floor, for a
	 * Charge whose row states a `Knockback`; nothing for any other skill. `StopKnockingAside` clears both, after the blow.
	 */
	void KnockAsideAlong(const FVector& From, const FVector& To);
	void StopKnockingAside();

	/** Where a walked Charge passing through enemies began, for `StepOutOfEnemies` when it ends. */
	FVector PassingThroughFrom = FVector::ZeroVector;
	bool bPassingThrough = false;

	/**
	 * The row's named `Effect`, on every enemy of `Struck` the move's own blow landed on. Issue #2885, the Death
	 * skills' N22: until 2026-11-24 only the Strike, Projectile, Aura and Debuff templates called
	 * `ApplyNamedEffectsTo`, so a Movement row's `Effect=Cripple` was accepted by the generator and dropped here.
	 *
	 * CALLED AFTER EACH OF THE MOVE'S OWN BLOWS, wherever one lands: an arrival (`ActivateAbility`), a step of a walked
	 * charge (`AdvanceOneStep`) and a flicker's arrival (`FlickerOnce`). AFTER THE BLOW, as a Strike lays its curses,
	 * so a Shred never lowers the resistance its own blow met; and only on a blow that landed (`BlowLandedOn`, #1156).
	 *
	 * NOTHING FOR A ROW THAT LEAVES GROUND OF ITS OWN, a judgement of 2026-11-24: that ground carries the row's first
	 * named effect (`LeaveZoneAlong`), which is how the Demonic Wand's Foul Wake lays its Shred, "the ground you fled
	 * ... strips the Demonic resistance of anything that walks into it". Its sentence gives the curse to the ground and
	 * not to the blink, so the blow does not lay it as well, and Foul Wake, the one Movement row that stated an effect
	 * before this, is exactly as it was. A stun named as an effect is left out by `NamedEffectTags`, so the three War
	 * rows writing `Effect=Stun` beside a `StunSeconds` are unchanged too.
	 */
	void LayTheRowsEffectsOn(const TArray<AActor*>& Struck);

	/**
	 * Explode every minion of the caster's inside the area the move's single arrival struck, when the row states
	 * `Detonates=1`. Issue #2885, the Death draft's N3: Barrow Leap, Open Grave and Grave Return, "every minion of
	 * yours within it explodes as you land". THE SAME AREA THE ENEMIES WERE SEARCHED IN, mode by mode: a charge's line
	 * from `Start` to `End`, a blink's and a trade's circle at both ends, and a leap's and a return's circle at `End`.
	 * After the blow and its effects, as the sentence orders them. A flicker and a walked charge never come here, and the
	 * generator refuses `Detonates` on either.
	 */
	void DetonateWhereItArrived(const FVector& Start, const FVector& End);

	/**
	 * `HitScaled`, for a charge's own blow, told how far the charge has gone.
	 * Ruled 2026-10-08, for "Charge skills deal 30%-60% bonus damage
	 * proportional to distance traveled".
	 *
	 * IT WRITES `BlowMetresCharged` AND `BlowChargeRangeMetres` FOR THE LENGTH
	 * OF THE BLOW AND PUTS BACK WHAT THEY HELD, so `HitTargets` copies them
	 * onto this blow's delivery and onto nothing dealt after it. The range is
	 * `ScaledRangeCm()`, the range the skill used.
	 *
	 * CALLED FOR A MOVEMENT SKILL WHOSE MODE IS `Charge` AND FOR NO OTHER MODE:
	 * by `ActivateAbility` for a charge that moves at once, with the distance
	 * from where it began to where it arrived, and by `AdvanceOneStep` for a
	 * charge that walks, with the walk so far. A leap, a blink, a return, a
	 * trade and a flicker call `HitScaled` itself and their blows carry nothing.
	 *
	 * `HitWhatThePathCrossed` AND `ExplodeAtBothEnds` DO NOT COME THROUGH HERE.
	 * They are hits a worn row gives, with deliveries of their own, and are
	 * told no distance.
	 *
	 * @param ChargedCm  how far the charge has gone when this blow lands, along
	 *        the ground, in centimetres
	 * @param Allies     the allies on the line a point-blank skill's row strikes for a share, told the same metres.
	 *        Ruled 2026-10-15. Only `ActivateAbility` passes any; a walked charge's steps pass none.
	 */
	void HitScaledAsACharge(const TArray<AActor*>& Targets,
							const TArray<AActor*>& Consumed, float ChargedCm,
							const TArray<AActor*>& Allies = TArray<AActor*>());

	/** The same, for a charge that arrived at once: finds what the line from `From` to `To` crossed. */
	void HitAlongThePath(const FVector& From, const FVector& To);

	/** `movement_explodes_at_both_ends`: the two explosions, where the skill began and where it arrived. */
	void ExplodeAtBothEnds(const FVector& Began, const FVector& Ended);

	/** `movement_pulls_nearby_on_arrival`: hauls the enemies near where the user now stands to 1.5 metres from it.
	 *  `PullReachCm`, grown by area of effect. */
	void PullNearbyToWhereItArrived();

	/**
	 * How often a lasting charge looks for what it has run through, in seconds.
	 *
	 * TEN TIMES A SECOND, AND WHAT THAT RATE DECIDES CHANGED ON 2026-09-02. It
	 * used to be how often the character was teleported forward, so it decided
	 * how the charge LOOKED, and it looked like stuttering. The movement
	 * component moves the character every frame now, so this only decides how
	 * often the skill asks what it has passed through.
	 *
	 * TEN IS STILL RIGHT FOR THAT, and for a different reason from before. The
	 * search covers the whole line between two positions rather than a point, so
	 * nothing is missed however far apart they are; what a fast rate buys is that
	 * a creature is struck near the moment the charge reaches it rather than up
	 * to a tenth of a second late. Searching every frame would ask the level the
	 * same question six times over for no visible gain, which is the reason
	 * `ACataclysmGroundZone` gives for not ticking.
	 */
	static constexpr float SecondsPerAdvanceStep = 0.1f;

	/** Sets up a charge that lasts, hands its movement to the engine, and starts
	 *  its search timer. */
	void BeginAdvance(const FVector& Start);

	/**
	 * Send the rush ahead as a wave instead of moving: a shot from where the use is cast along the flat aim, as far as the
	 * charge's range and as wide as its radius, at the charge's own speed (`Range` over `Duration`), passing through every
	 * enemy, priced and burning as the charge's blow is, and knocking each aside from its line. See
	 * `MovementSendsAWaveStat`.
	 */
	void SendTheWave(const FVector& Start);

	/** Told when the wave stops: it leaves the charge's trail along the way it flew, and its line stops knocking aside. */
	void WaveFinished(ACataclysmProjectile* Wave);

	/**
	 * Throw the weapon to where the leap would land instead of leaping: a lobbed shot from where the use is cast to the
	 * aimed point within the skill's scaled range, drawn as the weapon (`DrawTheWeaponThrownBy`). It passes over every
	 * enemy (`ACataclysmProjectile::bStrikesOnlyWhereItLands`) and where it lands it strikes every enemy within the
	 * skill's radius, priced and burning as the leap's own blow. See `MovementThrowsTheWeaponStat`.
	 */
	void ThrowTheWeapon();

	/** Told when the thrown weapon lands: the leap's own ground is left there. The shot, and the weapon drawn, are gone. */
	void ThrownWeaponLanded(ACataclysmProjectile* Shot);

	/** Loose one bolt at each of `Enemies` from where the use is cast. See `LoosesBolts`. */
	void LooseBoltsAt(const TArray<AActor*>& Enemies);

	/** Start a chain from `Start`: choose its first enemy, take the first step at once, and time the rest. */
	void BeginTheChain(const FVector& Start);

	/** One step of a chain: behind the next enemy, strike it, and choose the one after. Ends the use when done. */
	void ChainOnce();

	/** The nearest living enemy within `ReachCm` of `Around` that this chain has not struck, or null. */
	AActor* NearestUnchained(const FVector& Around, float ReachCm) const;

	/** What this use's chain has struck, the enemy it steps to next, and the steps it has left. */
	TArray<TWeakObjectPtr<AActor>> ChainStruck;
	TWeakObjectPtr<AActor> ChainNext;
	int32 ChainStepsLeft = 0;

	/**
	 * Start a leap chain after the first landing, which slammed `FirstSlam`: true and timed when a first enemy to leap to
	 * stands in reach, false with nothing started otherwise. See `MovementLeapChainReachMetresStat`.
	 */
	bool BeginTheLeapChain(const TArray<AActor*>& FirstSlam);

	/** One chained leap: to the next enemy, slam there, and end the use when there is no next or no leap left. */
	void LeapOnOnce();

	/**
	 * A PLAYER'S BODY IS SEEN TO FLY THERE, 2026-12-23: the character is moved as the leap begins, its body flies after it for the time between two
	 * slams, and `LeapOnOnce` slams where it has landed. Any other body goes in the instant of its slam, as before.
	 */
	void SetOffTo(AActor* Next);

	/**
	 * THE FIRST THIRD OF THE TIME BETWEEN TWO SLAMS IT STANDS, so that the slam's own movement is seen, and the other two it flies (ruled by the
	 * coordinating session, 2026-12-23). The time itself is as long as before. Then `KickOff`: to whoever is nearest at that moment.
	 */
	static constexpr float StandsForShare = 1.0f / 3.0f;
	void StandBeforeTheNextLeap();
	void KickOff();
	FTimerHandle KickOffTimer;
	bool bHasKickedOff = false;

	/** From the first landing to the last: only a player's own body, which is what flies. */
	bool bLeapsOnInTheAir = false;
	bool bLeapOnMetAWall = false;
	TWeakObjectPtr<AActor> LeapingOnTo;

	/** How much smaller each further landing of a chain is drawn. */
	static constexpr float EachFurtherLandingIsLess = 0.3f;

	/** One chained dart of a charge: along the line to `Next`, striking what stands by it as the first arrival did. */
	void DartOnTo(AActor* Next);

	/** The enemy the next chained leap goes to, from where the caster stands, or null. */
	AActor* NextToLeapTo() const;

	/** The leaps this use's chain has left. */
	int32 LeapChainLeft = 0;

	/** The enemy just slammed, which the next leap never goes to: the one leapt to, or after the landing the one beside it. */
	TWeakObjectPtr<AActor> LeptFrom;

	/** Ends a lasting charge when its duration runs out. */
	void FinishAdvance();

	/**
	 * Sets the walk out again toward `WalkStart`, for `MovementDriftsBackStat`. False, and nothing started, when the
	 * walk already stands at its start.
	 */
	bool BeginDriftBack();

	/**
	 * Turn the walk off the wall whose face is `WallNormal`, for `ChargeReboundsMetresStat`, standing at `Here`. False,
	 * and nothing changed, when there is no rebound to give.
	 */
	bool BeginRebound(const FVector& Here, const FVector& WallNormal);

	/** Lengthen the walk for each of `Struck` this step's blow killed, for `ChargeExtendsPerKillMetresStat`. */
	void LengthenTheWalkForKills(const TArray<AActor*>& Struck);

	/**
	 * Replace the force carrying the walk by one along `Advance`, for `Seconds` from now, and end the walk then. What a
	 * rebound, a drift back and a lengthened walk share.
	 */
	void CarryTheWalkOnFor(float Seconds);

	/**
	 * The lasting charge running on this character, or null.
	 *
	 * ONE SEARCH BEHIND TWO QUESTIONS. `IsBeingWalkedByASkill` and
	 * `AdvanceDirectionFor` differ only in what they read off the answer, and
	 * two copies of the loop would be two places for the definition of "is being
	 * carried by a charge" to drift apart.
	 */
	static const UCataclysmMovementSkill* RunningAdvanceOn(const AActor* Who);

	/** The direction a lasting charge travels: fixed when it began, unless a row lets it turn (`TurnTowardTheAim`). */
	FVector Advance = FVector::ZeroVector;

	/**
	 * How fast it travels, in centimetres per second.
	 *
	 * THE ROW'S TWO NUMBERS ARE ITS SPEED. `Range` is how far the charge goes and
	 * `Duration` is how long it takes, so the pair is a speed and the sheet
	 * states both. Inexorable's fourteen metres in one and a half seconds is 9.3
	 * metres a second, a little over twice a Ravager's 4.6 metre walk.
	 *
	 * IT WAS 4.67 UNTIL 2026-09-02, which is 1.5% faster than that walk. The
	 * project owner played it and said it was "just less optimal walking", and
	 * the arithmetic agreed. Issue #1170. The comment that used to sit here
	 * compared the old figure against the Ritualist's 3.5, which is the slowest
	 * of the three classes rather than the one holding the weapon, and that
	 * comparison is part of what let it through.
	 */
	float SpeedCmPerSecond = 0.0f;

	/**
	 * Where the last search for things to strike started from.
	 *
	 * NEEDED BECAUSE THE SKILL NO LONGER MOVES THE CHARACTER. The movement
	 * component does, every frame, so by the time a search runs the character has
	 * already travelled and there is no step to read the two ends off. This is
	 * the far end of the last search and therefore the near end of the next.
	 */
	FVector LastSearchedFrom = FVector::ZeroVector;

	/**
	 * What a lasting charge has already struck, so nothing is struck twice.
	 *
	 * A CHARGE NEEDS THIS AND AN ARRIVAL DOES NOT. A creature standing beside the
	 * path would otherwise be found by the line search on every one of a charge's
	 * fifteen searches.
	 */
	TSet<TWeakObjectPtr<AActor>> StruckAlready;

	FTimerHandle AdvanceTimer;

	/**
	 * When a walk or a flicker ends by itself: `FinishAdvance` or `FinishFlicker`
	 * at the row's `Duration`. One handle for both, since a use is one or the
	 * other.
	 *
	 * A MEMBER SINCE 2026-10-08. It was a local variable in each of the two
	 * places that set it, so nothing could name it afterwards; `EndAbility`
	 * clears it by name now, beside the two above.
	 */
	FTimerHandle StopTimer;

	/** Let every other body pass through the character's own, or put that back: inside an enemy, hanging, and under the floor. */
	void LetOtherBodiesPass(bool bPass);
	bool bOtherBodiesPass = false;

	/** Go to the point and hang there. False, and nothing begun, with no row, for a free copy, and when it already hangs. */
	bool BeginTheHang(const FVector& From, const FVector& To);

	/** The key is let go or the time is up: land where it hangs. */
	void FallFromTheHang();

	/** Take back what the hang did: the draw, the timer and the body. */
	void StopHanging();
	FTimerHandle HangTimer;
	TWeakObjectPtr<ACataclysmGroundZone> HangDraws;

	/** Go under the floor with those beside the character. False with no row and for a free copy. */
	bool GoUnder();

	/** Deal those held under what they are owed for the time since they were last dealt it. */
	void HurtThoseUnder();

	/** The key is let go or the time is up: everybody is back where they went under, and the blink is made. */
	void ComeUp();

	/** Take back what going under did to everybody. */
	void BringEverybodyUp();

	/** One enemy held under, and how its body met others before. */
	struct FHeldUnder
	{
		TWeakObjectPtr<AActor> Who;
		TEnumAsByte<ECollisionResponse> MetPawnsWith = ECR_Block;
	};
	TArray<FHeldUnder> HeldUnder;
	static void LetUp(FHeldUnder& Each);
	double WentUnderAtSeconds = 0.0;
	double UnderDealtForSeconds = 0.0;
	static constexpr float UnderHurtsEverySeconds = 0.5f;
	FTimerHandle UnderTimer;
	FTimerHandle UnderHurtsTimer;

	/** Where the blink would end if the key were let go now: at the aim, or before the wall on the way there. For what shows it. */
	FVector WhereItWouldComeUp() const;
	/** What shows that (`ECataclysmVisualMoment::Under`), moved in every frame while the character is under the floor. */
	TArray<TWeakObjectPtr<UObject>> ShowsWhereItComesUp;
	FTimerHandle UnderFollowsTimer;

	/** True while `ComeUp` runs the use again, which then neither commits nor pays and goes under no more. */
	bool bComingUp = false;

	/** Sunk by a held leap (`LeapHeldSinkSecondsStat`), from the press until the burst. */
	bool bSunk = false;

	/** True while the burst runs the leap's activation again, so it lands where the character sank and sinks no more. */
	bool bBurstingFromTheSink = false;

	/** Lets the sink go by itself when its seconds are up. */
	FTimerHandle SinkTimer;

	/** What lies over the place where the character sank (`Open`), until it rises. */
	TArray<TWeakObjectPtr<UObject>> SinkEffects;

	/** Ends the use when a leap's return window (`MovementReturnsWithinSecondsStat`) has run out unused. */
	FTimerHandle ReturnWindowTimer;

	/** Makes the next rush of a held chain (`MovementRushesWhileHeldStat`). */
	FTimerHandle RushTimer;

	/** True while a held chain's key is down: from the press until it comes up. */
	bool bRushKeyHeld = false;

	/** True while `RushAgain` runs the use again, which then neither commits nor pays. */
	bool bRushingAgain = false;

	/**
	 * True while `LandTheFlight` runs the use again, which then neither commits nor pays, begins from `FlightStart` and
	 * lands where the flight stopped. See `MovementBlinkFliesSecondsStat`.
	 */
	bool bLandingFromTheFlight = false;

	/** Move the character to where the leap or the charge ends, and have the body go there. False when this use takes no time. */
	bool BeginTheLeap(const FVector& From, const FVector& To);

	/** The leap's end: its activation again for everything but the move, neither committing nor paying. */
	void LandTheLeap();

	/** What is drawn where a move began and along its way. Where a decoy will stand nothing falls to ash: it stands there. */
	double BootsLandAt = -1.0;
	FTimerHandle BootsLand;

	void DrawTheDeparture(const FVector& From, const FVector& To);

	/** The first of the two alone: a stay under the floor draws it as it begins, and the way when it comes up. */
	void DrawTheLeaving(const FVector& From, const FVector& To);

	/** The decoy looks like the user made of embers and burns brighter until it bursts, for a skill with a look for it (`Stands`). */
	void ShowTheDecoy(ACataclysmMinion& Decoy) const;

	/** The second of the two alone: a charge that runs draws it as it arrives, so that nothing lies on the way before the body has passed. */
	void DrawTheWay(const FVector& From, const FVector& To);

	/**
	 * WHOM A CHARGE UNDER WAY GOES TO, for a row that goes to an enemy (`RequiredEnemyFrom`), chosen at the press. The arrival strikes that
	 * enemy although it has walked on meanwhile, before all others, unless it is dead, out of sight, or farther from where the user stands
	 * then than the skill's radius and `MayHaveWalkedOnCm`: carried off by something else. Then it strikes whoever is nearest to where the user
	 * stands, in the blow's reach, and never one it ran past (2026-12-30). FOR A ROW THAT GOES TO NOBODY it is whoever
	 * stopped it on its way, so that one who steps in behind the runner is not struck in its place.
	 */
	TWeakObjectPtr<AActor> ChargesAt;
	static constexpr float MayHaveWalkedOnCm = 300.0f;

	/** Whether that enemy is carried on to the end of the run (Nail Down, Cavalry Charge): decided at the press as well. */
	bool bRunsOnWithWhomItCharges = false;

	/**
	 * WHOM A CHARGE CARRIES ON HANGS ON ITS SPEAR WHILE IT RUNS (Nail Down, Cavalry Charge, 2026-12-24): each from the moment in which the runner reaches it, ahead of
	 * the runner and one behind another. Only their drawn bodies: the rules move them where the run ends. `First` is the one it runs on with.
	 */
	void HangOnTheSpear(AActor* First, const FVector& From, const FVector& To, float Seconds);
	void LetGoOfTheSpear();
	TArray<TWeakObjectPtr<AActor>> OnTheSpear;
	static constexpr float SpearHoldsAheadCm = 70.0f;

	/** Whether what it carries is heaved up and slammed down where the run ends (Cavalry Charge), and not nailed there (Nail Down). */
	bool HeavesItsLoad() const;

	/**
	 * AHEAD OF THE RUNNER, AT THE SPEAR'S POINT, in the direction of the run, several side by side within the reach of the blow (ruled 2026-12-24). In front of a wall or
	 * an open edge as far ahead as there is floor for the body, and with no room at all at the runner's feet, as before.
	 */
	virtual FVector WhereTheRunLaysDown(const AActor& Carried) const override;
	/** The direction the run under way took, level, and whom it has laid down already. Set as its blow falls. */
	FVector RanAlong = FVector::ZeroVector;
	mutable TArray<const AActor*> LaidDown;

	/** Who burned on the way of a charge as it was pressed, for one that uses burns up: a fire that goes out while it runs was paid for. */
	TArray<TWeakObjectPtr<AActor>> BurnedAtThePress;

	/** Where the leap under way put the character, and whether a wall stopped it before the point aimed at. */
	FVector LeapLandsAt = FVector::ZeroVector;
	bool bLeapMetAWall = false;

	/** `ACataclysmPlayerCharacter::TimesPutOnAFloor` as the leap began. */
	int32 FloorsBeforeTheLeap = 0;

	/** The leap's own key, while it is in the air: up again, and pressed again after that. The press is answered as it lands. */
	bool bKeyCameUpInTheAir = false;
	bool bPressedAgainInTheAir = false;

	/**
	 * Begin a blink's flight from `From` to `To` over `Seconds`: through enemy bodies, untargetable, moved by a root motion
	 * force, striking each enemy crossed once each `SecondsPerAdvanceStep`. False, and nothing begun, when the two points
	 * are less than a centimetre apart, and the blink then lands at once as before.
	 */
	bool BeginTheFlight(const FVector& From, const FVector& To, float Seconds);

	/** One step of a flight: strike each enemy on the line from the last step to here that it has not yet struck. */
	void FlyOneStep();

	/** The end of a flight: its last step, the force taken off, the bodies solid again, and the use run to its landing. */
	void LandTheFlight();

	/**
	 * What a flight looks like, for a skill with effects of its own: the body falls to ash where it leaves and is not drawn, a cloud
	 * flies in its place, and `FormsAgainSeconds` before the end the body begins to form in it.
	 */
	void TurnToAsh(const FVector& From, const FVector& To, float Seconds);
	void BeginToForm();

	/** The body as it was, on every way out of a flight. */
	void BeABodyAgain();

	static constexpr float FormsAgainSeconds = 0.35f;

	/** Whether this flight drew its beginning, so that its landing does not draw it again. */
	bool bFlightIsDrawn = false;
	FTimerHandle FormsTimer;
	TArray<TWeakObjectPtr<class UPrimitiveComponent>> HiddenForTheFlight;
	TArray<TWeakObjectPtr<UObject>> FlightEffects;
	TWeakObjectPtr<class USkinnedMeshComponent> FormingBody;

	/** After a rush: true, and the next is due, when a row gives more and the key is still held. */
	bool ChainAnotherRush();

	/** The next rush of a held chain. */
	void RushAgain();

	/** Whether the key has come up since the leap opened its return window. A held key is not a second press. */
	bool bKeyReleasedSinceTheLeap = false;

	/**
	 * Opens the return window after a leap's landing, when a row gives one: true, and the use runs on. False, and
	 * nothing changed, for anything else. `From` is where the leap began.
	 */
	bool OpenTheReturnWindow(const FVector& From);

	/** The window's seconds have run out: the use ends where the character stands. */
	void ReturnWindowIsOver();

	/**
	 * True while the sink holds the one loose untargetable tag it added, so only that one is taken back. A loose tag,
	 * not a timed effect: every timed untargetable on a character is merged into one effect (`ApplyTagForDuration`),
	 * so no handle of the sink's own could be removed without ending another source's.
	 */
	bool bSinkMadeUntargetable = false;

	/** The press of a held leap: hide the character, make it untargetable, and wait for the key or the seconds. */
	void BeginTheSink();

	/** Hide the character and give it one loose untargetable tag of this skill's own, for the sink and for the stay. */
	void HideUntouchable();

	/** Bring the character back into sight and take back the untargetable `HideUntouchable` added, and only that. */
	void RiseFromTheSink();

	/**
	 * The enemies a skill that goes to one may choose, the nearest to the aim first: within the skill's range, in
	 * sight, and neither untargetable (a diving Diver, a split Psyker) nor a floor's object rather than a creature (a
	 * portal, a siege standard). `bToBeMoved` leaves out the ones that may not be moved: a boss, and one immune to
	 * displacement.
	 */
	TArray<AActor*> EnemiesNearestTheAim(AActor* Self, bool bToBeMoved) const;

	/** Goes into `Host`. See `IsInside`. */
	void StepInside(AActor* Host);

	/** Out of a dead one and into the next (`InsideStepsOnTimesStat`). False when there is none, or it may step on no more. */
	bool StepOnFromTheDead();

	/** Have the enemy it is inside go where the user aims and attack others (`InsideHostObeysStat`). */
	void SteerTheHost(AActor* Host) const;

	/** Keeps the character where the enemy it is inside stands, and brings it out when that enemy is dead or gone. */
	void FollowTheHost();

	/** Ends the stay without a blow: behind the enemy, in sight, touchable and solid again. */
	void LeaveTheHost();

	/** Ends the use without a blow and without moving the character. See `EndEveryStay`; and for an enemy gone without dying. */
	void EndWhereItStands();
	bool bEndsWhereItStands = false;

	/** Inside `HostOfTheStay`, from the press until it comes out. */
	bool bInside = false;
	TWeakObjectPtr<AActor> HostOfTheStay;

	/** Where the enemy last stood, where the character went in from, and when. */
	FVector HostStoodAt = FVector::ZeroVector;
	FVector WentInFrom = FVector::ZeroVector;
	double WentInAtSeconds = 0.0;

	/** How the character's body met others before it went in, put back as it comes out. */
	TEnumAsByte<ECollisionResponse> BodyMetPawnsWith = ECR_Block;

	/** Brings it out when `Duration` is up, and follows the enemy until then. */
	FTimerHandle StayTimer;
	FTimerHandle FollowTimer;
	static constexpr float FollowEverySeconds = 0.02f;

	/**
	 * Whether this use was paid for, so its end is a movement skill's end: set once `CommitAndBegin` succeeds in
	 * `ActivateAbility`, read and cleared by `EndAbility`. The Death trees' slice C6b2 (2026-11-25), for Arrival. A
	 * Recall's first press and a use refused before it was paid end without it.
	 */
	bool bPaidForThisUse = false;

	/** Where the character stood when a lethal hit used this Ultimate (Nothing Stops It), until it ends. */
	TOptional<FVector> UsedForALethalHitFrom;
};

/**
 * Spawns minions that fight for the caster.
 *
 * TWO PATTERNS, AND BOTH DESIGNED SKILLS USE ONE EACH. Summon Imp spawns Count
 * at once, and as many may stand as the class resource's reserve allows: issue
 * #2787 removed its cap of three and "summoning a fourth destroys the oldest".
 * Open the Rift has a Duration and an Interval, so it spawns one every Interval
 * up to MaxActive in all, burns the ground it stands on for that whole time, and
 * at the end deals FinalHitPercent and destroys what it made.
 */
UCLASS()
class CATACLYSM_API UCataclysmSummonSkill : public UCataclysmSkillTemplate
{
	GENERATED_BODY()

public:
	virtual void TellWhatRuns(FCataclysmWhatRuns& Runs) const override;

	virtual ECataclysmSkillShape Shape() const override { return ECataclysmSkillShape::Summon; }

	/**
	 * GROUND ALONE, because this shape's damage figure is its creature's and
	 * reaches a target through the creature's own blows, which do not carry
	 * this use's delivery. A charge spent on it would be lost. Issue #1833,
	 * phase 2, ruled 2026-09-24.
	 */
	virtual bool DeliversDamageItself() const override
	{
		return Params.GroundPercent > 0.0f;
	}

	/** One with a range is sent to where the player aims; one without comes up at the player's feet. */
	virtual bool AimsItsArea() const override { return Params.RangeCm > 0.0f || ThrownCm() > 0.0f; }

	/** What a summon a row gives an arrival blow bursts in is an area (Summon Imp). See the base. */
	virtual bool RadiusIsAnAreaWithoutItsTag() const override
	{
		return DamagePercentOverride <= 0.0f && ArrivalDamagePercent() > 0.0f;
	}

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
								 const FGameplayAbilityActorInfo* ActorInfo,
								 const FGameplayAbilityActivationInfo ActivationInfo,
								 const FGameplayEventData* TriggerEventData) override;

	/**
	 * Stops a rift that is still open from spawning or collapsing, however the
	 * skill ended. Ruled 2026-10-08. What it has already made stays.
	 *
	 * PUBLIC BECAUSE THE BASE IS, as `UCataclysmSkillTemplate::EndAbility` says.
	 */
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
							const FGameplayAbilityActorInfo* ActorInfo,
							const FGameplayAbilityActivationInfo ActivationInfo,
							bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Spawn one, if the pool holds its reserve. Public so a test can summon without waiting. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	ACataclysmMinion* SummonOne();

	/**
	 * Raise one more beside `Raised`, at the caster's `minion_extra_raise_chance` (`UCataclysmDetonation::
	 * ExtraRaiseChanceStat`), asked with this skill's tags and the minion's. Teeming Grave's reader, by the coordinating
	 * session's ruling of 2026-11-26. ROLLED ONCE FOR EACH USE OF THE SKILL, not for each minion it raises, the same
	 * day's ruling at the bundle's assembly: "Each time a summon skill raises minions, it has an 8% chance per point to
	 * raise one more". `SummonOne` calls it for the first minion each use raises (`bExtraRaiseRolledThisUse`); the one
	 * this raises does not roll again. Null when nothing more rose. Public so a test can roll it without a summon.
	 */
	ACataclysmMinion* RaiseOneMoreIfRolled(const ACataclysmMinion* Raised);

	/** How many minions `RaiseOneMoreIfRolled` has raised on this instance. Read by tests. */
	int32 ExtraMinionsRaised = 0;

	/**
	 * Whether this row's raise strikes as it rises: it states a Damage Percent of its own above nought and does not
	 * possess. Issue #2885, the Death draft's N2: Barrow Guard's "they rise in a burst of grave-cold: every enemy within
	 * 5 meters takes 300% weapon damage", Bone Choir's burst and Exhume's "hew one enemy within 4 meters for 400%".
	 *
	 * NO KEY OF ITS OWN, the draft's design: a summon row's damage figure said nothing before this, since what a summon
	 * deals is its creatures' blows, so a row stating one is a row whose raise strikes. A row stating none takes its
	 * slot's figure for every other purpose and strikes nothing here, which is every summon written before slice DS2.
	 */
	bool StrikesAsItRises() const;

	/**
	 * The raise's own blow, when `StrikesAsItRises`: answers how many enemies it struck, and records it in
	 * `StruckAsItRose`. Called by `ActivateAbility` before the first minion is made; public so a test can drive it.
	 *
	 * A RING, OR ONE ENEMY. With `MaxTargets=1` it hews one enemy: the one within the row's `Range` of the caster
	 * nearest where the player points, Subjugate's rule (`Possess`), and the rift moves to that enemy's feet, so what
	 * rises rises there ("drag a Bone Reaper up out of the ground at its feet"). With no enemy in reach nothing is
	 * struck and the raise rises where it was aimed, a judgement of slice DS2: the Fervour is spent and the Reaper is
	 * the larger half of the row. Otherwise it is every enemy within the row's `Radius` of the rift, which is the
	 * caster's feet for a row with no `Range`.
	 *
	 * AND THE ROW'S `Effect` ON EVERY ENEMY THE BLOW LANDED ON, after it, as a Strike lays its curses: Barrow Guard's and
	 * Bone Choir's Cripple. THE BLOW LANDS WHETHER OR NOT ANYTHING RISES, as Subjugate's does whether or not it takes.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	int32 StrikeAsItRises();

	/** How many enemies the last raise's own blow struck. Issue #2885, N2. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 StruckAsItRose = 0;

	/**
	 * `summon_thrown_metres`: how far away a summon is thrown. Summon Imp's skill enchantment (DEM-STF-S-6, accepted by
	 * the coordinating session 2026-12-13): "Summon Imp is thrown: the imp lands at the aimed point up to 12 meters away
	 * and bursts for 80% weapon damage in 3 meters as it arrives". The generator refuses a row that is not flat, has an
	 * action, has no Required Tags or states 0 or less.
	 */
	static const TCHAR* SummonThrownMetresStat;

	/** `summon_arrival_damage_percent`: the same line's 80% weapon damage, for a row that states no damage of its own. */
	static const TCHAR* SummonArrivalDamagePercentStat;

	/**
	 * How far away this summon is thrown, in centimetres: the caster's `summon_thrown_metres` asked with the skill's
	 * tags, times a hundred. Nought, the ordinary summon at the caster, for every skill no row reaches. NOT WIDENED BY
	 * `skill_range`: the line states the 12 metres it lands within.
	 */
	float ThrownCm() const;

	/**
	 * `thrall_ignored_by_old_pack_seconds`: "For 8 seconds after Subjugate takes it, a thrall is still counted one of its
	 * old pack: they do not attack it while it strikes them" (Subjugate's skill enchantment, DEM-STF-U-5, accepted by
	 * the coordinating session 2026-12-19). Flat, in seconds, asked with the skill's tags at the take (`Possess`). Above
	 * nought, the thrall is stamped until then (`ACataclysmEnemyCharacter::IgnoredByOldPackUntilSeconds`), and while
	 * the stamp runs a MONSTER choosing whom to attack passes over it when the monster's `PackGroup` is the thrall's, OR
	 * the thrall had no pack (`INDEX_NONE`: a creature a wave or a rule brought, which fought beside every monster on the
	 * floor, so every monster passes over it; ruled 2026-12-19 under the owner's consistency rule)
	 * (`ACataclysmEnemyCharacter::OldPackPassesOver`, asked by `UCataclysmTargetCandidates::NearestHostile` and
	 * `ACataclysmEnemyController::NearestOtherWithinBasicReach`). SEARCHER-SIDED: minions and thralls choose as before.
	 * A taunt still outranks it; an area blow still reaches it, and its own blows land as before (judgements of the
	 * proposal). Diablo 3's Mass Confusion and Path of Exile's Conversion Trap turn enemies; neither says the old allies
	 * hold off, which is this game's own. No gameplay attribute.
	 */
	static const TCHAR* ThrallIgnoredByOldPackSecondsStat;

	/** What `ThrallIgnoredByOldPackSecondsStat` comes to for this skill, in seconds: nought with no row, never below. */
	float IgnoredByOldPackSecondsWithRows() const;

	/**
	 * The weapon damage per cent this raise's own blow deals: the row's own Damage Percent when it states one above
	 * nought (Barrow Guard, Bone Choir, Exhume), and otherwise the caster's `summon_arrival_damage_percent` asked with
	 * the skill's tags. Nought, no blow, for every other summon.
	 */
	float ArrivalDamagePercent() const;

	/**
	 * Throws what this use raises to `RiftLocation`: a lobbed shot that strikes nothing and is drawn in flight, at the
	 * arc every other lob is given (`UCataclysmShapeParamRows::RowLobArcHeightFraction`). The burst and the raise wait
	 * for the landing (`ThrownSummonLanded`), ruled by the coordinating session 2026-12-13 (Q1 of batch 7): "draw the
	 * lob, and the burst waits for the landing". Answers the shot, or null when it could not be fired, in which case
	 * the raise happens at once where it was aimed.
	 */
	ACataclysmProjectile* ThrowTheSummon();

	/** The size of the drawn shot a throw fires, in centimetres; it strikes nothing. A judgement of the building session. */
	static constexpr float ThrownSummonBodyRadiusCm = 40.0f;

	/** The shot the last throw fired. Read by tests. */
	TWeakObjectPtr<ACataclysmProjectile> LastThrownSummon;

	/** How many uses of this skill have been thrown. Read by tests. */
	int32 SummonsThrown = 0;

	/**
	 * The tags the raise's own blow carries: the row's tags without the delivery tags (`Type.Melee`, `Type.Ranged`,
	 * `Type.Projectile`, `Type.Spell`, `Type.Strike`), and with `Type.Minion`.
	 *
	 * THE ARRIVAL BLOW SCALES AS MINION DAMAGE, ruled by the owner on 2026-12-09 for Barrow Guard, Exhume and Bone Choir
	 * ("barrow guard would be minion"; then "All three minion"). So no row scoped to a delivery tag reaches that blow,
	 * melee and spell bonuses included, and a spell's spell damage is not added to it. THE SKILL KEEPS ITS ROW TAGS for
	 * everything else; only the blow is scoped. Rows with no delivery tag in their `RequiredTags` still reach it.
	 */
	static FGameplayTagContainer ArrivalBlowTags(const FGameplayTagContainer& RowTags);

	/**
	 * The summoner's increased minion damage, in percent, asked with `ArrivalBlowTags`, which the raise's own blow adds
	 * to its increases. Nought with no stat line. Public so a test can read it.
	 */
	float ArrivalBlowMinionIncreasePercent() const;

	/**
	 * The summoner's "more" multipliers on minion damage, asked with `ArrivalBlowTags` and no target, which the raise's
	 * own blow takes as a "more" on the whole blow: the whole stat, as a minion's own blow takes it (ruled by the
	 * coordinating session, 2026-12-09). One with no such row. A row asking about the enemy struck is refused here, as
	 * it is for anything asked with no target. Public so a test can read it.
	 */
	float ArrivalBlowMinionMore() const;

	/**
	 * Minions this ability instance is holding, oldest first.
	 *
	 * ON THE ABILITY INSTANCE. The base class instances per actor, so one
	 * instance stands for one character's Summon Imp across every use of it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	TArray<TObjectPtr<ACataclysmMinion>> Minions;

	/**
	 * `summon_rises_at_enemies_pin_seconds`: "Shallow Graves' husks rise at the feet of the 4 enemies nearest the point,
	 * holding each in place for 1 second" (Shallow Graves' skill enchantment, DTH-GAX-S-3, accepted by the coordinating
	 * session 2026-12-18). Flat seconds, asked with the skill's tags. With it, each minion a use raises rises at the feet
	 * of the next of the living enemies within `RisesAtEnemiesWithinCm` of the point, nearest the point first, one enemy
	 * to each, and that enemy is pinned for the stated seconds through `UCataclysmSkillEffects::ApplyPin`, after the
	 * crowd control checks the root after a stagger makes: an enemy immune to a pin, one whose crowd control resistance
	 * takes the hold to nothing (Unyielding) and one that cannot be rooted are not pinned. No exception of this row's
	 * own, Bosses included: ruled by the coordinating session 2026-12-18. A minion with no enemy left rises at the point. A row that raises more
	 * minions sends each to the next enemy. No gameplay attribute.
	 */
	static const TCHAR* SummonRisesAtEnemiesPinSecondsStat;

	/** The seconds a row's `SummonRisesAtEnemiesPinSecondsStat` pins for: 0 without one. */
	float RisesAtEnemiesPinSeconds() const;

	/**
	 * How far from the point an enemy may stand and still have a minion rise at its feet. 6 metres: a JUDGEMENT of the
	 * building session, accepted by the coordinating session 2026-12-18, since the row names no reach. Shallow Graves'
	 * taunt reaches 4 metres; the point is aimed, so 6 lets an aim near a pack's edge reach the pack.
	 */
	static constexpr float RisesAtEnemiesWithinCm = 600.0f;

	/** The enemies the last use raised a minion at, in order, and whether each was pinned. Read by tests. */
	TArray<TWeakObjectPtr<AActor>> RoseAtEnemiesLastUse;
	TArray<bool> PinnedLastUse;

	/**
	 * `summon_joined_by_a_line_cripple_percent`: "Your Bone Choir calls one mage at your feet and one where you aim,
	 * joined by a line of grave-cold that Cripples every enemy crossing it 40% for 2 seconds" (Bone Choir's skill
	 * enchantment, DTH-STF-U-4, accepted by the coordinating session 2026-12-19). Flat per cent, asked with the skill's
	 * tags; above nought it grants, and the figure is how much the line Cripples. No gameplay attribute.
	 *
	 * WITH IT, A PRESS (`StrikeAndRaiseAtTheRift`):
	 * - THE FIRST MINION RISES AT THE CASTER'S FEET and every other where the use was aimed;
	 * - EACH MINION RISES WITH THE BURST (ruled 2026-12-19): the row's own burst goes off at the caster's feet and at the
	 *   aimed point. THE TWO ARE COPIES IN ONE USE, so each enemy is struck by one of them only, the first that reaches
	 *   it, unless the skill can shotgun (`CanShotgun`);
	 * - THE MINIONS ARE JOINED IN THE ORDER THEY ROSE, one line between each one and the next
	 *   (`ACataclysmTether::Join`), so more than two make a chain (ruled 2026-12-19). Each line Cripples every enemy on
	 *   it at every check, for `JoinedLineCrippleSeconds`, and holds while both its ends live. ONLY THE FIRST TWO ARE
	 *   PLACED BY THE ROW; a third and later rise where they would without it, and TWO THAT ROSE AT ONE POINT ARE JOINED
	 *   BY NO LINE, since a line of no length catches nothing (ruled 2026-12-19).
	 * EVERY MINION THE PRESS RAISES IS JOINED, in the order it rose: Teeming Grave's one more and Bone Lord's two more
	 * rise through `SummonOne`, and Rise Together's second through `SummonReplacementAt`, and both record what rises
	 * while a press records it (`bRecordingWhatRises`). A replacement made outside a press is not joined.
	 */
	static const TCHAR* SummonJoinedByALineCripplePercentStat;

	/**
	 * `summon_health_and_damage`: "Exhume raises 2 Bone Reapers for the Fervour of one, each with 40% less health and
	 * damage" (Exhume's skill enchantment, DTH-GAX-U-3, 2026-12-21), with a `shape_count` row of 1 beside it for the
	 * second. A percent of the figures the skill gives what it raises, asked with the skill's tags on a base of 100, so
	 * `more -40` is 60, and two such rows 36. Every minion the skill makes is raised at that share of its type row's
	 * health and of its own blow, and keeps it while it stands: a later change to its row's figures, its summoner's level
	 * or `minion_health` reaches it at the same share, as it does a husk raised at a share of a husk's
	 * (`UCataclysmNecromancerArmy::RaiseAtAShareOfItsRow`). Asked once, as it rises. The Fervour each reserves is not
	 * changed by this stat but by `summon_reserve_shared_with`, below. No gameplay attribute.
	 */
	static const TCHAR* SummonHealthAndDamageStat;

	/**
	 * `summon_reserve_shared_with`: how many more minions share the Fervour one of this skill's would reserve. Exhume's
	 * "2 Bone Reapers for the Fervour of one" (DTH-GAX-U-3, 2026-12-21; ruled by the coordinating session that day, "the
	 * two together reserve exactly what one reserves") is a row of 1 beside `shape_count` 1. Each minion then reserves one's
	 * figure divided by one more than this, AFTER every reduction, the floor and any addition, so two at half make exactly
	 * one whatever else the character has. Two such rows are two more Reapers sharing one figure between three. A minion the
	 * skill makes beside those, Bone Lord's two more among them, reserves the same divided figure and is one more of them.
	 * Read by `FervourReserveFor` with the skill's tags, so the press, a replacement and the skill bar's line all give the
	 * same figure. A MINION KEEPS THE SHARE IT ROSE WITH (`UCataclysmArmyMark::ReserveSharedBetween`, ruled 2026-12-21): a new
	 * level of the skill divides by that and not by what is worn then, so a Reaper raised whole before the row was worn
	 * still reserves a whole one's figure, and one of two still half after the row is taken off. No gameplay attribute.
	 */
	static const TCHAR* SummonReserveSharedWithStat;

	/** The share of its type row's health and blow what this skill raises is given: 1 with no row, never below 0.01. */
	float HealthAndDamageShareOfWhatRises() const;

	/** The per cent a row's `SummonJoinedByALineCripplePercentStat` Cripples by: 0 without one. */
	float JoinedByALineCripplePercent() const;

	/** "for 2 seconds": the sentence's own figure. */
	static constexpr float JoinedLineCrippleSeconds = 2.0f;

	/**
	 * How close to the line an enemy must stand to be on it. 1.5 metres, a JUDGEMENT of the building session: the
	 * sentence names no width, and 1.5 metres is the line every charge that strikes a line states (Grapple's, Cavalry
	 * Charge's and Reel's `Radius=1.5`).
	 */
	static constexpr float JoinedLineHalfWidthCm = 150.0f;

	/** The minions the last press raised while a row joined them, in the order they rose, and the joining lines. */
	TArray<TWeakObjectPtr<ACataclysmMinion>> RoseLastUse;
	TArray<TWeakObjectPtr<class ACataclysmTether>> LinesLastUse;

	/**
	 * `summon_charges_farthest_within_metres`: "Your Barrow Guards charge the farthest enemy within 12 meters as they
	 * rise, with 100% Cripple chance against everything in their path" (Barrow Guard's skill enchantment, DTH-GS-U-4,
	 * accepted by the coordinating session 2026-12-19). Flat metres, asked with the skill's tags. Above nought, a press
	 * that raises minions all at once, once they have risen and the press's burst has gone off where they rose, sends
	 * each of them at `GuardChargeCmPerSecond` at the farthest living enemy within that many metres of where they rose,
	 * SIDE BY SIDE (ruled 2026-12-19), through the bodies on the way, through the minion's own charge
	 * (`ACataclysmMinion::BeginMinionCharge`). EVERY ENEMY A MINION'S BODY MEETS ON THE WAY GETS THIS SKILL'S OWN NAMED
	 * EFFECTS (`LayItsEffectsFromAMinionsCharge`), once a charge: Barrow Guard's Cripple, so no minion-own chance is
	 * needed (ruled 2026-12-19, the pool's note on #899). With no enemy in reach they stand where they rose. No gameplay
	 * attribute.
	 */
	static const TCHAR* SummonChargesFarthestWithinMetresStat;

	/** What `SummonChargesFarthestWithinMetresStat` comes to for this skill, in centimetres: nought with no row. */
	float ChargesFarthestWithinCm() const;

	/** "12 meters ... in 1 second": the guards' charge speed, accepted by the coordinating session 2026-12-19. */
	static constexpr float GuardChargeCmPerSecond = 1200.0f;

	/** The gap left between two guards side by side, and between a guard and the enemy's body. */
	static constexpr float SideBySideGapCm = 5.0f;

	/** The enemy the last press's minions charged; null when none did. Read by tests. */
	TWeakObjectPtr<AActor> ChargedAtLastUse;

	/**
	 * `summon_passes_through_enemies`: "Shades of your Wailing Host pass through enemies, striking each one they pass,
	 * instead of stopping at one" (Wailing Host's skill enchantment, DTH-GS-S-5, accepted by the coordinating session
	 * 2026-12-19). Flat, 1 to grant, asked with the skill's tags. Above nought, every minion a press raises all at once
	 * makes passes for as long as it lasts (`ACataclysmMinion::BeginPassesThroughEnemies`): through the nearest enemy to
	 * `PassBeyondCm` beyond its centre, striking each enemy it passes through with its own blow, then on to the enemy
	 * then nearest. Each pass strikes, an enemy met again on a later pass included (ruled 2026-12-19). At TWICE ITS WALK
	 * SPEED as it rises (accepted 2026-12-19). No gameplay attribute.
	 */
	static const TCHAR* SummonPassesThroughEnemiesStat;

	/** Whether a row gives this skill `SummonPassesThroughEnemiesStat`. */
	bool PassesThroughEnemiesWithRows() const;

	/** "2 m beyond it": how far past an enemy's centre a pass runs (ruled 2026-12-19). */
	static constexpr float PassBeyondCm = 200.0f;

	/**
	 * This skill's own named effects on `Target`, for a minion's charge that met it (`SummonChargesFarthestWithinMetresStat`).
	 * Public because the minion calls it; the effects are laid exactly as the press's own burst lays them.
	 */
	int32 LayItsEffectsFromAMinionsCharge(AActor* Target) const;

	/** What a minion it raised shows while it charges (`Carried`). The minion ends it with its charge. */
	TArray<TWeakObjectPtr<UObject>> ShowACharge(ACataclysmMinion& Charging) const;

	/** Shows whom such a charge met, seen the way it ran (`Crossed`). */
	void DrawWhomAChargeMet(const AActor& Met, const FVector& Way) const;

	/** Each of `Risen` on its way when a row says so: the guards' charge or the shades' passes. See the two stats above. */
	void SendWhatRoseOnItsWay(const TArray<ACataclysmMinion*>& Risen);

	/**
	 * Strike one enemy and take it if the blow left it weak enough.
	 *
	 * ONE ROW STATES IT: the Staff's Subjugate, "drive your will into an enemy up
	 * to 15 meters away for 300% weapon damage, setting it alight. If the blow
	 * leaves it below half health you take it permanently: it fights for you
	 * until it dies, keeps its own abilities, and sets alight what it strikes.
	 * Holding a thrall reserves 30 Fervour, so your army is only as large as your
	 * pool. Bosses cannot be taken."
	 *
	 * A SUMMON THAT SUMMONS NOTHING, and this shape is still the right home. What
	 * the row produces is a creature fighting for the caster; whether it was torn
	 * out of a rift or taken off the other side is one branch rather than a ninth
	 * skill template.
	 *
	 * THE BLOW LANDS WHETHER OR NOT ANYTHING IS TAKEN. Every refusal below it --
	 * too healthy, a boss, no room in the pool -- leaves an enemy that has been
	 * hit for 300% and set alight, which is what "if the blow leaves it" says.
	 *
	 * AND IT NEVER KILLS A TARGET IT COULD TAKE. Issue #2856, the owner's ruling of
	 * 2026-11-22: "ok, well it should still take them even if it would kill". A
	 * target that nothing but the blow's outcome would refuse -- not dead, not a
	 * boss, not one that cannot be hurt, not already the caster's, and with room
	 * in the pool -- is held at one health through the blow
	 * (`ACataclysmCharacterBase::bHeldAliveForATake`), and so is taken.
	 *
	 * AND A POOL WITH NO ROOM RELEASES ITS OLDEST FOLLOWERS UNTIL IT HAS SOME. The
	 * owner's ruling of 2026-11-24, "Replace the oldest" (issue #2856). So room
	 * that releasing can make counts as room for the hold above as well, and a
	 * take is refused for room only when releasing every minion and thrall would
	 * still not make it (`ReleasedToMakeRoom`, `bRefusedForRoom`).
	 *
	 * Public so a test can drive it without aiming.
	 *
	 * @return whether an enemy was taken
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	bool Possess();

	/**
	 * What one thing this skill makes holds back of its commander's pool now: its row's `FervourReserve`, times its
	 * level's cost factor, then the commander's reductions (`UCataclysmCommand::ReserveFor`). The figure a take or a
	 * summon stores, and the one `UCataclysmSkillLevels::RepriceReservesOf` re-prices to. Issue #2802. `Commander`, when
	 * given, is whose reductions apply, for a transient skill priced for a screen that has no avatar (issue #2804).
	 *
	 * `Taken`, when given, is the creature a thrall is or would be: Subjugate's figure rises with its rarity, the owner's
	 * ruling of 2026-11-24, "Reserve grows with rarity" (`UCataclysmCommand::ThrallReserveScaleFor`). Without it, and
	 * for every skill that does not possess, the figure is a Common's, which is what a screen shows.
	 *
	 * `Standing`, when given, is a minion the skill raised earlier: the figure is then shared between as many as it was when
	 * that one rose, and not as many as a row worn now says (`SummonReserveSharedWithStat`), and rises with the rarity it
	 * took from the remains it was raised on (Grave Robber, `UCataclysmArmyMark::RaisedAtRarityStep`). 2026-12-21.
	 */
	float FervourReserveOfOne(const AActor* Commander = nullptr, const AActor* Taken = nullptr,
							  const ACataclysmMinion* Standing = nullptr) const;

	/** Whether the last use took an enemy. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	bool bTookIt = false;

	/**
	 * Whether the last use was refused for want of room in the pool.
	 *
	 * SEPARATE FROM `bTookIt` BEING FALSE, which has four kinds of cause: nothing
	 * where the player pointed, a target left too healthy, one of the reasons
	 * `UCataclysmCommand::WhySubjugateRefuses` names (a boss, a dead target and
	 * four more), and this. A test that only asked whether something was taken
	 * could not tell the cap working from the threshold working.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	bool bRefusedForRoom = false;

	/**
	 * How many followers the last use released to make room for its thrall. Issue #2856, the owner's ruling of
	 * 2026-11-24, "Replace the oldest": a take the pool has no room for releases the oldest minion or thrall, one at a
	 * time, until it fits (`UCataclysmCommand::ReleaseOldestForAThrall`). Nought when there was room, and when none
	 * could be made, which is still `bRefusedForRoom`. Read by tests.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 ReleasedToMakeRoom = 0;

	/**
	 * How many are alive, after dropping the ones that expired or died. A dead
	 * minion's body stays in the level until its lifespan ends and no longer
	 * counts once it has died. Issue #1957.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	int32 LivingMinionCount();

	/**
	 * Summon one minion of this skill's kind at `Location`, at no cost, for a
	 * minion that was lost. Issue #1515, for Press-Ganged and Rekindled, which the owner's Ritualist tree edit of
	 * 2026-12-20 removed; a re-summon and a spawn at a kill use it now.
	 *
	 * NEVER BY EVICTING, ruled 2026-09-23 under the owner's delegation. When the
	 * pool cannot hold its reserve it makes nothing and returns null; the minion
	 * just lost has already left the reserve's total. (It also refused at a count
	 * cap until issue #2787 removed the caps.)
	 *
	 * @param bBesideAPressedOne  whether it rises in a press of the skill, as Rise Together's second does. Every other comes by itself, which only
	 *                            its look reads (`DrawWhatRose`).
	 */
	ACataclysmMinion* SummonReplacementAt(const FVector& Location, bool bBesideAPressedOne = false);

	/**

	/**
	 * How many seconds after a summoned minion dies it is summoned again, on its
	 * summoner. Issue #1833 group E part 4b: "When a minion dies it automatically
	 * re-summons after 3-6 seconds". Above zero IS the rule being held. No
	 * gameplay attribute.
	 */
	static const TCHAR* ResummonedAfterSecondsStat;

	/**
	 * Start the wait for a minion `Skill` summoned and `Commander` has just lost.
	 *
	 * A WAIT: the stat is how long the summoner waits for one. Press-Ganged's replacement at once (`ReplaceLost`) was
	 * the other way a lost minion came back, until the owner's Ritualist tree edit of 2026-12-20 removed it.
	 *
	 * ONLY A SUMMON SKILL'S MINION, ruled 2026-10-02: `Skill` is the lost
	 * minion's `SummonedBy`, which a deployable, a risen imp and a thrall do not
	 * have, so none of them comes back. Only a death reaches the caller: an
	 * expiry and a cap eviction destroy a minion without one.
	 *
	 * @return whether a wait was started
	 */
	static bool ScheduleResummon(AActor* Commander, UCataclysmSummonSkill* Skill);

	/**
	 * What the wait does when it ends: summon `Skill`'s kind again BESIDE THE
	 * SUMMONER, not where the lost one died, which may be among what killed it.
	 * Nothing when the summoner is dead or gone, or its cap or reserve has no
	 * room: the wait is then over, not put off. Public so a test can run it
	 * where the timer would.
	 */
	static ACataclysmMinion* ResummonNow(AActor* Commander, UCataclysmSummonSkill* Skill);

	/** How far in front of the summoner a re-summoned minion appears. */
	static constexpr float ResummonDistanceCm = 150.0f;

	/**
	 * The first summon skill `Commander` holds that summons anything, or null: the first entry of its ability system's
	 * `GetActivatableAbilities()` whose instance is a summon skill and not a possession (Subjugate). THE ORDER IS THE
	 * ENGINE'S LIST, which `GiveAbility` appends to in the order the skills are granted and from which a cleared
	 * ability is taken by `RemoveAtSwap`, moving the last entry into its place. `SpawnOneAtAKill` asks this for every
	 * spawn. Factored out of `ReplaceLost`, which the owner's Ritualist tree edit of 2026-12-20 removed, on 2026-10-19
	 * (C6).
	 */
	static UCataclysmSummonSkill* FirstHeldSummonSkill(AActor* Commander);

	/**
	 * Reaper's Embrace's ten-piece, "Killing an enemy instanly spawns one of your minions, up to your max". Ruled
	 * 2026-10-19 (C5-C7): read off the killer with no tags, a flat 1. No gameplay attribute.
	 * `tools/generate_datatables.py` holds the same name in `REAPER_SPAWN_STAT`.
	 */
	static const TCHAR* KillSpawnsMinionStat;

	/**
	 * Spawn one minion of `Killer`'s first summon skill at `Where`, for a kill of its, when `KillSpawnsMinionStat` is
	 * held. Called by `ACataclysmPlayerCharacter::OnSomethingDied` for exactly the kills that raise its `kill` event.
	 * THROUGH `SummonReplacementAt`, SO FREE AND NEVER BY EVICTING (C6): with no room to reserve what the skill
	 * reserves, nothing is spawned. AN ORDINARY MINION OF THAT SKILL, IN ITS LIST AND RESERVING ITS FIGURE (C7; its
	 * place inside a count cap went with the caps, #2787). Nothing for a killer that is dead or holds no summon skill.
	 *
	 * @return the minion spawned, or null
	 */
	static ACataclysmMinion* SpawnOneAtAKill(AActor* Killer, const FVector& Where);

	/**
	 * One spawn of an open rift, and the rift's closing: what `SpawnTimer` and `CollapseTimer` call. PUBLIC SINCE ISSUE
	 * #2885 SLICE DS4, so a test can drive a rift without a clock, as `SummonOne` is public for.
	 *
	 * THE CLOSING DEALS THE ROW'S `FinalHitPercent` IN ITS RADIUS AND DESTROYS WHAT THE RIFT MADE -- Open the Rift --
	 * OR, FOR A ROW STATING `CollapseBursts=1`, BURSTS IT FIRST. The Death draft's N12: the Staff's Grave Mouth, "when the
	 * grave closes, every wisp still out bursts at once". Each living one explodes as `ACataclysmMinion::Explode`
	 * explodes, for its own blow in the row's `Radius`, and is gone, its reserve freed with it; what is left is
	 * destroyed as before.
	 */
	void SpawnTick();
	void Collapse();

	/** How many minions this rift's last closing burst. Issue #2885, N12 (`CollapseBursts`). Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 BurstAtCollapse = 0;

	/**
	 * `summon_released_by_your_hits`: "Your Grave Mouth opens in your staff instead of on the ground: for 4 seconds each
	 * of your hits lets a wisp out at the enemy struck, up to 8" (Grave Mouth's skill enchantment, DTH-STF-S-6, accepted
	 * by the coordinating session 2026-12-19). Flat, above nought meaning held, asked with the skill's tags. With it, a
	 * summon that spawns over time (`Interval` with `Duration`) spawns nothing on its timer and opens no ground: for its
	 * `Duration` each blow its caster lands (`UCataclysmSkillTemplate::NoteBlowLanded`, once for each enemy a blow
	 * strikes, accepted 2026-12-19) makes one minion at the feet of the enemy struck (`ReleaseAtTheStruck`), up to the
	 * row's `MaxActive`, the same total for the use the timer stops at. The closing is unchanged: every wisp still out
	 * bursts at once, one group, so an enemy in reach of several bursts is struck once unless the skill can shotgun.
	 * No gameplay attribute.
	 */
	static const TCHAR* SummonReleasedByYourHitsStat;

	/** Whether a row of `SummonReleasedByYourHitsStat` holds for this skill. */
	bool ReleasedByYourHitsWithRows() const;

	/** Make one minion at `Struck`'s feet, for a use opened by `SummonReleasedByYourHitsStat`. Nothing otherwise. */
	void ReleaseAtTheStruck(AActor* Struck);

	/** Whether this use lets its minions out by its caster's hits. Read by tests. */
	bool bReleasedByHitsThisUse = false;

private:
	/**
	 * Record this skill's row and its level factor on a minion it has just made (`ACataclysmMinion::SummoningSkillRow`
	 * and `LevelFactorOnCreatures`), read now, once. Issue #2764, slice 2b. Called by `SummonOne` and
	 * `SummonReplacementAt`, the two places `SummonedBy` is set, so every minion this skill makes -- a replacement, a
	 * re-summon and a spawn at a kill included -- credits it and grows with it. None and 1 for a skill no row levels.
	 *
	 * AND, SINCE 2026-11-24, THE TWO THINGS ITS ROW SAYS OF EVERY MINION IT MAKES, for the same two places and the same
	 * reason. Issue #2885: `Permanent=1` (N1) takes its lifespan away, so it stands until it is destroyed; and
	 * `MinionsLayEffect=1` (N11) teaches it the row's named effects, each for the seconds the skill would lay it, the
	 * row's magnitude and the skill's damage type, which its blows then lay (`ACataclysmMinion::AttackTarget`).
	 */
	void RecordTheSkillOn(ACataclysmMinion* Minion) const;

	/** Everything a use does once the body's gesture reaches its point: take, throw, open a rift, or strike and raise. */
	void SummonAtTheBlow();

	/** What is drawn at the rift for as long as it is open. */
	TArray<TWeakObjectPtr<UObject>> RiftEffects;

	/** Fixed at activation: a rift does not follow the cursor. */
	FVector RiftLocation = FVector::ZeroVector;

	/** The raise itself, at `RiftLocation`: its blow, then `Count` minions, then what a press of a summon does after. */
	void StrikeAndRaiseAtTheRift();

	/** A thrown raise's landing: `StrikeAndRaiseAtTheRift` at the place the throw was aimed. */
	void ThrownSummonLanded(ACataclysmProjectile* Shot);

	/** Set while `RaiseOneMoreIfRolled` raises its one, so that one does not roll again. */
	bool bRaisingOneMore = false;

	/** Set while a press records what it raises in `RoseLastUse` (`SummonJoinedByALineCripplePercentStat`). */
	bool bRecordingWhatRises = false;

	/**
	 * Set while a press's bursts are copies of one another (`SummonJoinedByALineCripplePercentStat`): then
	 * `StrikeAsItRises` leaves out an enemy another burst of the use struck, unless the skill can shotgun, and notes
	 * what it struck in `StruckByTheBursts`.
	 */
	bool bBurstsAreCopies = false;
	TArray<TWeakObjectPtr<AActor>> StruckByTheBursts;

	/**
	 * Whether this use of the skill has rolled for one more yet. Cleared when the skill is used (`ActivateAbility`), set
	 * at the first minion it raises, so a summon raising two, or a rift raising one at each interval, rolls once.
	 */
	bool bExtraRaiseRolledThisUse = false;

	FTimerHandle SpawnTimer;
	FTimerHandle CollapseTimer;
};

/**
 * Places machines where they are put and leaves them there.
 *
 * THE EIGHTH SHAPE, AND IT EXISTED IN THE DATA BEFORE IT EXISTED HERE. Three War
 * skills name it -- Bolt Turret, Ballista and Iron Fortress -- and until issue
 * #621 the C++ did not know the word, so all three were granted the placeholder
 * ability that fills a slot and does nothing.
 *
 * WHAT MAKES IT DIFFERENT FROM UCataclysmSummonSkill IS LESS THAN IT LOOKS. Two
 * things, and neither of them is movement:
 *
 *   IT PLACES AT AN AIMED POINT rather than at the caster. One with no Range is
 *   placed at the caster's feet, which is what a spike trap laid underfoot is.
 *
 *   IT PLACES MORE THAN ONE KIND AT ONCE. Iron Fortress deploys two ballistae
 *   AND three spike traps. No summoning skill produces two kinds.
 *
 * WHETHER WHAT IT PLACES WALKS IS NOT DECIDED HERE. That is a property of the
 * thing placed: a bolt turret, a ballista and a spike trap all state a move speed
 * of zero in game/Data/MinionTypes.csv, while an imp states 4.4. So "stays where
 * it is put" falls out of the data rather than being a rule this class imposes.
 *
 * NO OLDEST-EXPLODES RULE AND NO COUNT CAP. Each machine reserves its row's
 * Fervour (issue #1934, approved by the owner on 2026-11-25), and the pool is the
 * only limit, as for every kind that reserves since issue #2787: a press whose
 * whole set does not fit places none of it and sets `bRefusedForRoom`.
 */
UCLASS()
class CATACLYSM_API UCataclysmDeployableSkill : public UCataclysmSkillTemplate
{
	GENERATED_BODY()

public:
	virtual void TellWhatRuns(FCataclysmWhatRuns& Runs) const override;

	virtual ECataclysmSkillShape Shape() const override
	{
		return ECataclysmSkillShape::Deployable;
	}

	/**
	 * GROUND ALONE, because this shape's damage figure is its creature's and
	 * reaches a target through the creature's own blows, which do not carry
	 * this use's delivery. A charge spent on it would be lost. Issue #1833,
	 * phase 2, ruled 2026-09-24.
	 */
	virtual bool DeliversDamageItself() const override
	{
		return Params.GroundPercent > 0.0f;
	}

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
								 const FGameplayAbilityActorInfo* ActorInfo,
								 const FGameplayAbilityActivationInfo ActivationInfo,
								 const FGameplayEventData* TriggerEventData) override;

	/** Put one of a named type down, holding the row's Fervour reserve, or refuse when the pool has no room for it.
	 *  Public so a test can drive it directly. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	ACataclysmMinion* DeployOne(const FString& InTypeName);

	/**
	 * What one machine of this skill reserves for the caster now: the row's figure, levelled and reduced. Issue #2802. One
	 * GADGET of the set, and one of the set's first kind where it holds none: the figure the skill's pop-up names.
	 *
	 * @param Self  for whom, or null for the skill's own holder. The skill screen prices a skill nobody holds and names one.
	 */
	float FervourReserveOfOne(const AActor* Self = nullptr) const;

	/**
	 * What one machine of the minion type `TypeName` reserves for `Self` now: the row's `TrapFervourReserve` for a
	 * trap when the row states one, and its `FervourReserve` otherwise, levelled and reduced. The Saboteur rework's slice
	 * (a), approved 2026-12-02, for Iron Fortress's two kinds. REDUCED BY THE ROWS THAT NAME THE MACHINE since 2026-12-21:
	 * asked with the skill's tags and `ACataclysmMinion::TagsOfType` of the kind, so a row naming `Type.Gadget` reaches a
	 * Bolt Turret as it reaches a gadget an enchantment makes, and one naming `Type.Trap` reaches a trap alone.
	 */
	float FervourReserveOfKind(const AActor* Self, const FString& TypeName) const;

	/**
	 * What the whole set one use places reserves for `Self`: each kind's count times `FervourReserveOfKind`. NO MORE TRAPS
	 * THAN MAY STAND while Precision Placement's limit is held (`trap_most_active`): each trap of the set takes the one
	 * before it away, so the set holds one trap's reserve in the end (a judgement of 2026-12-21).
	 */
	float FervourReserveOfSet(const AActor* Self) const;

	/** How many machines of the set are traps: Iron Fortress's three spike traps. */
	int32 TrapsInTheSet() const;

	/**
	 * What the traps of the set being placed deal more, in per cent, because the oldest standing traps made room for the
	 * whole set: Overwhelming Presence, 2026-12-21. Held while `ActivateAbility` places the set and nought otherwise.
	 */
	float TrapsOfThisSetMorePercent = 0.0f;

	/**
	 * Whether any machine this skill places is a gadget (`ACataclysmMinion::TypeIsAGadget`). A use that cannot fit its
	 * whole set's reserve then moves every gadget the caster commands to the aimed point instead, at the use's cost and
	 * cooldown (V5g, ruled G3). A set of traps alone is refused as before, and traps never move. Read too by
	 * `UCataclysmAbilitySystemComponent::MayBeginBesideAnother`, for Field Engineer (2026-12-21).
	 */
	virtual bool PlacesAGadget() const override;

	/** How many gadgets the last use moved instead of placing anything. Read by tests. */
	int32 GadgetsMovedForWantOfRoom = 0;

	/**
	 * THE GADGET RULE, G3 AS REVISED after window war2-w1, on the owner's words "no moving unless you don't have enough
	 * fervour to put out another": whether a use of this skill moves every gadget instead of placing its set, because
	 * the set holds a gadget, the caster commands a gadget to move, and either the whole set's reserve does not fit or
	 * the use's cost cannot be paid. Such a use pays no cost and starts the cooldown.
	 */
	bool MovesInsteadOfPlacing(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo) const;

	/** A use that will move instead of placing is not refused for its cost: the move is free (G3 revised). */
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
						   FGameplayTagContainer* OptionalRelevantTags) const override;

	/**
	 * Whether the last use, or the last `DeployOne`, was refused for want of room in the pool. Issue #1934, ruled
	 * 2026-11-25 (Q3): a refusal writes a log line saying why and sets this, which a test asserts, as the thrall's
	 * `UCataclysmSummonSkill::bRefusedForRoom` does. An on-screen refusal is a separate item for every reserve.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	bool bRefusedForRoom = false;

	/**
	 * What this ability instance has out, oldest first.
	 *
	 * ON THE ABILITY INSTANCE for the same reason the summon skill's list is:
	 * the base class instances per actor, so the cap counts what this character
	 * has out rather than what one press produced.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	TArray<TObjectPtr<ACataclysmMinion>> Deployed;

	/** How many are still out and alive, after dropping the ones that expired
	 * or died. Issue #1528: a dead one no longer holds its place. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	int32 LivingDeployedCount();

	/**
	 * `deployable_press_again_recalls`: "Pressing Iron Fortress again while it stands picks up its ballistas and sets
	 * them down where you stand, at full health; its traps stay where they are" (Iron Fortress's skill enchantment,
	 * WAR-SPR-U-6, the sentence as reworded by the coordinating session 2026-12-19 to keep the owner's rule that traps
	 * never move, V5g). Flat, 1 to grant, asked with the skill's tags. With it, a use that placed something stays running
	 * while any gadget this skill has out still stands and its cooldown runs, so a press in that time reaches
	 * `InputPressed` and not the cooldown (`UCataclysmAbilitySystemComponent::ProcessAbilityInput`, as Wraith Knife's
	 * use runs while the knife is out). That press, made after the key came up, moves every living gadget this skill has
	 * out (`Deployed`, `IsGadget`) to a ring of `ACataclysmMinion::GadgetMoveRingRadiusCm` around the user, in placing
	 * order, the first due east, as every gadget move is laid (`MoveEveryGadgetOf`), and sets each to its full health.
	 * NOTHING DESTROYED IS REPLACED and nothing new is placed; traps stay. FREE, AND THE COOLDOWN IS LEFT AS IT WAS. The
	 * use ends when no gadget of this skill stands or when the cooldown is ready, so a press after that is an ordinary
	 * use. No gameplay attribute.
	 */
	static const TCHAR* DeployablePressAgainRecallsStat;

	/** Whether a row gives this skill `DeployablePressAgainRecallsStat`. */
	bool PressAgainRecalls() const;

	/** How many gadgets the last press again moved. Read by tests. */
	int32 GadgetsRecalledByThePress = 0;

	/**
	 * Look whether this use still has anything to recall: ends it when no gadget of this skill stands or its cooldown is
	 * ready. Run every `RecallCheckSeconds` while the use is kept running. Public so a test can run it.
	 */
	void CheckWhatStillStands();

	/** How often a use kept running for `DeployablePressAgainRecallsStat` looks at what stands. */
	static constexpr float RecallCheckSeconds = 0.25f;

	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
							  const FGameplayAbilityActivationInfo ActivationInfo) override;
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
							   const FGameplayAbilityActivationInfo ActivationInfo) override;

	/** How far before its user one machine of War stands. */
	static constexpr float OneMachineStandsAheadCm = 130.0f;

private:
	/** Fixed at activation: what is put down does not follow the cursor. */
	FVector DeployLocation = FVector::ZeroVector;

	/**
	 * WHERE ONE MACHINE OF WAR STANDS THAT ITS USER PUTS DOWN BY ITSELF AND DOES NOT AIM FAR: `OneMachineStandsAheadCm` along the aim from `Feet` when there
	 * is floor there and neither a wall nor a body in the way, and at `Feet` otherwise, where every such machine stood until 2026-12-30.
	 */
	FVector BeforeItsUser(const FVector& Feet) const;

	/**
	 * Where the `Index`th of the `Count` things a use places stands, of a row stating `RingRadius`: evenly round `Centre`,
	 * the row's FIRST KIND SHARING THE FRONT, the way the use is aimed, and the rest round the sides and behind. Iron
	 * Fortress's two ballistas stand in front to the left and right, its three spike traps at the sides and behind. Short of
	 * a wall that stands nearer than the ring.
	 */
	FVector PlaceOnTheRing(const FVector& Centre, int32 Index, int32 Count) const;

	/** How far from its place on the ring something is moved, at most, when a wall or a body fills that place. */
	static constexpr float MostOffTheRingCm = 150.0f;

	/** Whether this use's key has come up since the use, so a press is a second press. */
	bool bKeyReleasedThisUse = false;

	/** Runs `CheckWhatStillStands` while the use is kept running. */
	FTimerHandle RecallCheckTimer;

	/** The living gadgets this skill has out, in placing order. */
	TArray<ACataclysmMinion*> GadgetsStanding();
};

/**
 * A radius around the caster, held while it fits.
 *
 * TOGGLED WHEN IT HAS NO DURATION, TIMED WHEN IT HAS ONE. Conflagration is the
 * aura slot and toggles: pressing it again turns it off. Living Pyre is an
 * Ultimate with a Duration of 6 seconds and ends on its own.
 *
 * A TOGGLED AURA RESERVES MANA AND DRAINS NONE, since 2026-11-27, under the
 * owner's choice "Reserve, don't drain". Switching it on costs nothing and needs
 * room: what its holder's auras leave unreserved must cover this one's
 * reservation (`UCataclysmGameplayAbility::ManaReservationFor`, 25% of maximum
 * mana at skill level 1). While on it holds that much of maximum mana, which
 * cannot be spent or refilled, and switching it off gives it back. Under Water to
 * Blood it holds the same percentage of maximum health. Until 2026-11-27 it drained 20 mana a second and went
 * out when the mana ran out (issue #36).
 */
UCLASS()
class CATACLYSM_API UCataclysmAuraSkill : public UCataclysmSkillTemplate
{
	GENERATED_BODY()

public:
	virtual void TellWhatRuns(FCataclysmWhatRuns& Runs) const override;

	UCataclysmAuraSkill();

	virtual ECataclysmSkillShape Shape() const override { return ECataclysmSkillShape::Aura; }

	/**
	 * NEVER, ruled 2026-09-24 under the owner's delegation. An aura's damage
	 * is a pulse repeated for as long as one activation runs: ongoing damage,
	 * the kind the owner kept out of "increased damage" on 2026-08-25, with no
	 * single "next" moment to spend a charge on. A judgement with no genre
	 * source. Issue #1833, phase 2.
	 */
	virtual bool DeliversDamageItself() const override { return false; }

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
								 const FGameplayAbilityActorInfo* ActorInfo,
								 const FGameplayAbilityActivationInfo ActivationInfo,
								 const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
							const FGameplayAbilityActorInfo* ActorInfo,
							const FGameplayAbilityActivationInfo ActivationInfo,
							bool bReplicateEndAbility, bool bWasCancelled) override;

	/** An aura that is on is never cut short by a hit. Ruled 2026-10-08. */
	virtual bool CanBeInterruptedByAHit() const override { return false; }

	/**
	 * The cost check, AND ROOM FOR A TOGGLED AURA'S RESERVATION. Ruled 2026-11-27. Room is measured against the
	 * maximum, not the pool: what the holder's auras leave unreserved must be at least this aura's reservation (for
	 * health under Water to Blood, more than it, so a point stays). So a refused press is refused by the same check
	 * every unaffordable press is, and the skill bar greys it the same way.
	 */
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle,
						   const FGameplayAbilityActorInfo* ActorInfo,
						   FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	/** One with no duration, no cooldown and no price of its own is only switched on. See the base. */
	virtual bool OnlySwitchesOn() const override;

	/**
	 * An aura that is switched on and off, always. One with a duration of its own (Living Pyre) is cast again by a held key as
	 * any skill is, and only a fresh press ends it before its time. See the base.
	 */
	virtual bool AnswersOnlyAFreshPress(const UAbilitySystemComponent* AbilitySystem) const override
	{
		return Params.Duration <= 0.0f || IsActive();
	}

	/** Whether this aura, switched on, would hold a reservation: toggled, and its slot reserves something. */
	bool Reserves(const UAbilitySystemComponent* AbilitySystem) const;

	/** Whether `AbilitySystem` has room for this aura's reservation now. See `CheckCost`. */
	bool HasRoomToReserve(const UAbilitySystemComponent* AbilitySystem) const;

	/**
	 * What this activation holds now, 0 when it holds nothing. ASKED OF THE HOLDER'S ABILITY SYSTEM, which reprices it
	 * live, as Fervour reserves are (ruled 2026-11-27): a skill level gained or a reduction row put on or taken off
	 * moves it while the aura is on. Read by tests.
	 */
	float ReservedNow() const;

private:
	/** Whether this activation took a hold, so `EndAbility` gives one back. */
	bool bTookAReservation = false;

	/** Shows a ring round whoever carries one now, and ends it round whoever no longer does. Asked at the start and after every pulse. */
	void DrawItsRings();
	void EndItsRings();
	TMap<TWeakObjectPtr<AActor>, TArray<TWeakObjectPtr<UObject>>> RingsDrawn;
	/** How wide they are drawn: what the user wears may change the aura's reach while it is on. */
	float RingsDrawnCm = 0.0f;
	/** The ring where the enemy it was set on died. */
	TArray<TWeakObjectPtr<UObject>> RingAtAPlace;

	/** Shows the rings as strong as the blows counted make the pulse, for a row that counts them: half at eight, because it has no highest figure. */
	void ShowHowHotItIs() const;

	/**
	 * Shows the aura on the enemies it has hold of (`Cursed`) and on its own side (`Sheltered`), for a skill with a look for either, and
	 * takes it off whoever it no longer does. As many as may show it at once. Asked when the rings are, which end both.
	 */
	void DrawWhoIsInside();
	/**
	 * Until when the aura's OWN fire lasts on each enemy it has set alight. By the clock and not by the burn on the enemy: only one burn stands
	 * on an enemy, the strongest of all that were laid, whoever laid it.
	 */
	TMap<TWeakObjectPtr<AActor>, double> OwnFireUntil;
	virtual void NoteSetAlight(AActor& Enemy) override;
	/** What each wears. EMPTY FOR AN ENEMY whose look ends by itself with what the aura laid on it. */
	TMap<TWeakObjectPtr<AActor>, TArray<TWeakObjectPtr<UObject>>> ShownOnEnemies;
	/** And the sign of its ailment (`Wound`), for a skill with a look for that beside `Cursed`. It ends with the ailment alone. */
	TMap<TWeakObjectPtr<AActor>, TArray<TWeakObjectPtr<UObject>>> WoundsOnEnemies;
	TMap<TWeakObjectPtr<AActor>, TArray<TWeakObjectPtr<UObject>>> ShownOnItsSide;

public:

	/**
	 * The key was pressed again while the aura is running. Switch it off.
	 *
	 * THIS IS WHERE A TOGGLE BELONGS, and the first attempt put it in the wrong
	 * place. UCataclysmAbilitySystemComponent::ProcessAbilityInput already knows
	 * the difference: a press on an ability that is not running activates it,
	 * and a press on one that IS running comes here instead. Setting
	 * bRetriggerInstancedAbility and testing a flag in ActivateAbility cannot
	 * work, because the engine ends the running instance itself before
	 * re-activating -- so the flag is always clear by the time the code sees it,
	 * and the second press restarts the aura rather than stopping it.
	 */
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle,
							  const FGameplayAbilityActorInfo* ActorInfo,
							  const FGameplayAbilityActivationInfo ActivationInfo) override;

	/** One pulse: burn everything inside. No mana since 2026-11-27. Driven by tests too. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	int32 Pulse();

	/** How many pulses this activation has run. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 Pulses = 0;

	/** True while it is held. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	bool IsHeld() const { return bHeld; }

	/**
	 * True when the last end was its holder letting it go because it no longer
	 * fitted: its auras came to reserve more than the whole maximum, by a
	 * reduction lost or an increase gained
	 * (`UCataclysmAbilitySystemComponent::ReleaseAurasThatNoLongerFit`). Until
	 * 2026-11-27 it meant an upkeep the aura could not pay (issue #1901). Read by
	 * tests.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	bool bEndedForLackOfMana = false;

	/**
	 * How many allies are currently carrying this aura's damage bonus.
	 *
	 * CONFLAGRATION: "allies within it deal 8% increased fire damage." Zero for
	 * an aura whose row states no `AllyIncreasedDamage`, which is every other
	 * aura. Read by tests. Issue #1182.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	int32 AlliesHelped() const { return HelpedAllies.Num(); }

	/** Whether this ally is currently carrying the bonus. Read by tests. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	bool IsHelping(const AActor* Ally) const;

	/**
	 * A blow landed on the aura's holder. Count it, and give back what the row
	 * says it is worth.
	 *
	 * THE FIST'S LIVING PYRE: "every hit you take raises the pyre's fire damage
	 * by 8% with no cap, and returns health equal to 25% of the damage that hit
	 * dealt." Two sentences, two parameters, one event. Issue #1162.
	 *
	 *   `MoreDamagePer=8; ScalingSource=HitTaken`  raises the pulse, through
	 *   `UCataclysmSkillTemplate::ScalingUnits`, which counts `BlowsTaken`.
	 *   `HealthFromHitTaken=25`                    gives health back, here.
	 *
	 * "WITH NO CAP" IS WHY THE ROW STATES NO `MaxDamagePercent`, and it is worth
	 * saying out loud because every other row using `MoreDamagePer` states one.
	 * `ScaledDamagePercent` only caps when a ceiling is stated, so leaving it out
	 * is how the row says "no cap" rather than an omission.
	 *
	 * CALLED FROM `UCataclysmSkillTemplate::NoteBlowTaken`, from the one place in
	 * the game every incoming blow is resolved. An aura whose row names neither
	 * parameter counts the blow and does nothing with the count.
	 *
	 * Public so a test can drive it without taking a real blow.
	 *
	 * @param DealtToHealth  how much of the blow reached the holder's health
	 * @return how much health was given back
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Skill")
	float NoteBlowTaken(float DealtToHealth);

	/** Blows landed on the holder since this aura went up. `HitTaken`. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 BlowsTaken = 0;

	/**
	 * Whether an aura running on `Attacker` counts a hit it lands now as from behind: the aura's row states
	 * `RearHitsSeconds` and no more than those have passed since this use of it began. Grave Shroud, "For the first 5
	 * seconds every hit you land counts as from behind" (issue #2885, the owner's yes of 2026-12-21). THE HOLDER'S OWN HITS,
	 * and not its minions', which strike for themselves. An aura ended early ends the window. Asked by
	 * `UCataclysmSkillEffects::CountsEveryHitAsFromBehind`.
	 */
	static bool StrikesFromBehindAsItBegins(const AActor* Attacker);

	/**
	 * `aura_set_on_enemy_within_metres`: SET THE AURA ON AN ENEMY within this many metres instead of on its caster. Living
	 * Pyre's skill enchantment (DEM-FST-U-4, accepted by the coordinating session 2026-12-14), "Living Pyre can be set on
	 * an enemy within 8 meters instead of you: it burns everything within 4 meters of that enemy for 6 seconds and each
	 * hit it takes adds 8%, but you gain none of its immunities or healing". Flat metres, asked with this skill's tags as
	 * it goes up. No gameplay attribute.
	 *
	 * WHICH ENEMY: the one within reach nearest the aim point, as Unbroken's ring chooses (`RingCentreThisCast`). WITH
	 * THE AURA ON AN ENEMY: its pulses are centred on that enemy; the blows THAT ENEMY takes are counted for `HitTaken`
	 * (`NoteBlowTakenByItsHost`) and the caster's own are not; the caster is immune to nothing by it
	 * (`UCataclysmSkillTemplate::IsImmuneTo`), shares no immunity, and is given no health back.
	 *
	 * JUDGEMENT, accepted by the coordinating session 2026-12-14 and not settled by any other game: WHEN THAT ENEMY DIES
	 * the pyre stays burning where it died for the rest of its seconds, and with no host left it counts no further
	 * blows. Path of Exile's Armageddon Brand, the nearest precedent, says only "The brand will detach if the enemy
	 * dies" (poedb.tw/us/Armageddon_Brand, read 2026-12-16); where it goes then is not on that page. Judgement too: WITH NO ENEMY IN REACH the aura goes
	 * up on its caster as it does with no row.
	 */
	static const TCHAR* AuraSetOnEnemyWithinMetresStat;

	/** The reach above in centimetres for this skill's tags; nought with no row. */
	float SetOnEnemyWithinCm() const;

	/** Whether this activation of the aura is set on an enemy. */
	bool IsSetOnAnEnemy() const { return bSetOnAnEnemy; }

	/** The enemy this activation is set on, while it exists. Read by tests. */
	TWeakObjectPtr<AActor> Host;

	/** Where the pulse is centred when the aura is set on an enemy: that enemy, or where it died. */
	FVector PyreAt = FVector::ZeroVector;

	/**
	 * True while this aura's own pulse strikes, so the enemy it is set on, struck by that pulse, does not count it as
	 * a hit taken: the pyre never feeds itself (DEM-FST-U-4, ruled 2026-12-17). Read by `NoteBlowTakenByItsHost`.
	 */
	bool bInItsOwnPulse = false;

	/**
	 * `aura_strikes_most_armoured_percent`: "Every 2 seconds Blood and Iron strikes the enemy inside it with the most
	 * armour for 40% weapon damage with 100% bleed chance" (Blood and Iron's skill enchantment, WAR-ALL-A-2, approved by
	 * the coordinating session 2026-12-19). Flat, a percent of weapon damage, asked with the aura's tags at each strike.
	 * Above nought when the aura is switched on, every `MostArmouredStrikeEverySeconds` while it runs, counted from the
	 * switching on (`StrikeTheMostArmoured`):
	 * - WHICH ENEMY: the living enemy inside the aura's ring (`PulseCentre`, `ScaledRadiusCm`) with THE MOST ARMOUR AT
	 *   THAT MOMENT, after what an ally's buff laid on it and less the share removed from it, the aura's own 10%
	 *   included (ruled 2026-12-19; `ArmourNowOf`). A TIE goes to the enemy nearest the ring's centre (ruled). WITH NO
	 *   ENEMY INSIDE nothing happens (ruled).
	 * - THE STRIKE: one blow at that percent of weapon damage, raised by a row making the caster's auras more effective
	 *   as the pulse's damage is (a judgement), with bleed at 100% chance, the row's stated ailment route
	 *   (`Params.Ailment`); a use of its own (`BeginANewUse`), as each pulse is.
	 * The aura's own pulse still deals no damage, as its row states none (issue #2875): this strike's damage is the row's
	 * own statement. No gameplay attribute.
	 */
	static const TCHAR* AuraStrikesMostArmouredPercentStat;

	/** How often `AuraStrikesMostArmouredPercentStat` strikes: the row's 2 seconds. */
	static constexpr float MostArmouredStrikeEverySeconds = 2.0f;

	/** What `AuraStrikesMostArmouredPercentStat` comes to for this aura: nought with no row. */
	float StrikesMostArmouredPercentWithRows() const;

	/**
	 * `Enemy`'s armour now, as `AuraStrikesMostArmouredPercentStat` compares it: its armour attribute, times what an
	 * ally's buff laid on it (`PlacedArmourIncreasedPercentOn`), less the share removed from it (`ArmourRemovedPercentNow`).
	 * Nought for an actor with no ability system of this project's.
	 */
	static float ArmourNowOf(const AActor* Enemy);

	/** For `AuraStrikesMostArmouredPercentStat`: strike the most armoured enemy inside once. Answers it, or null. */
	AActor* StrikeTheMostArmoured();

	/** The timer `StrikeTheMostArmoured` runs on, cleared in `EndAbility`. */
	FTimerHandle MostArmouredTimer;

	/** How many strikes this activation has made, and whom the last struck. Read by tests. */
	int32 MostArmouredStrikes = 0;
	TWeakObjectPtr<AActor> LastMostArmouredStruck;

	/**
	 * Count one blow the enemy this aura is set on took, for `HitTaken`, and give nothing back. Called by
	 * `UCataclysmSkillTemplate::NoteBlowTaken` for the struck enemy. Nothing unless the aura runs and that enemy lives.
	 */
	void NoteBlowTakenByItsHost();

	/** Every aura now set on an enemy, so a blow on that enemy can find it. Pruned as auras end. */
	static TArray<TWeakObjectPtr<UCataclysmAuraSkill>> SetOnEnemies;

	/**
	 * `aura_stands_around_permanent_minion`: "Your Pall of Ending stands around your nearest permanent minion instead of
	 * you, and is 30%-50% wider" (Pall of Ending's skill enchantment, DTH-ALL-A-4, accepted by the coordinating session
	 * 2026-12-19). Flat, 1 to grant, asked with this skill's tags as it goes up. "30%-50% wider" is not this stat: it is
	 * the row's second line, `area_of_effect` increased, which `ScaledRadiusCm` already reads. No gameplay attribute.
	 *
	 * THE RING IS CENTRED ON THE CHOSEN MINION (`RingCentre`) for everything it does: the enemies it weakens, the allies
	 * it raises, the shares it holds and the deaths it hears of. THE CASTER IS ONE OF THE ALLIES INSIDE IT ONLY WHILE IT
	 * STANDS INSIDE, as any ally is: a judgement of the building session, since "instead of you" moves the ring off the
	 * caster.
	 *
	 * WHICH MINION: the living permanent minion of the caster's nearest the caster (`IsPermanentMinion`). RULED
	 * 2026-12-19: with none, it stands around the caster; when its minion dies it moves to the next nearest, or to the
	 * caster with none. AND A JUDGEMENT OF THE BUILDING SESSION: it is asked again at every pulse while the ring stands
	 * around no living minion, so one raised later takes it; while its minion lives it stays on that minion, rather than
	 * hopping to whichever is nearest at each pulse.
	 */
	static const TCHAR* AuraStandsAroundPermanentMinionStat;

	/** Whether a row stands this aura around a permanent minion, asked with this skill's tags. */
	bool StandsAroundAPermanentMinion() const;

	/**
	 * `minions_replicate_your_auras`: Hive Mind's "each one replicates your auras", the owner's Ritualist tree edit of
	 * 2026-12-20. Flat, 1 to grant, asked with this aura's tags at each pulse. No gameplay attribute.
	 *
	 * WHAT WAS RULED, by the coordinating session that day from the owner's three messages ("the auras your minions
	 * carry stack on enemies otherwise there's no point"; "it can't be based on the number of minions with the aura, or
	 * else one aura would have the power of 20 ... We don't need to scale the effects like armor reduction and stuff";
	 * "if I want to give all of my minions conflagration, I expect all of those auras to be doing damage"): EACH LIVING
	 * FOLLOWER'S COPY IS A SEPARATE RING around it, of the aura's own radius, under today's rules. Every ring's damage
	 * pulse strikes what stands in it, so an enemy inside three rings is struck three times, the player instigating
	 * every blow. A named effect and a share are laid once on every enemy inside any ring, since they are
	 * strongest-wins, so three rings lay one Shred at its own strength. Pushes and pulls come once, from the player's
	 * ring (`bDisplacesNothing` on the copies). Allies are helped once, from the player's ring, as before.
	 *
	 * NOT WHILE THE AURA IS SET ON AN ENEMY: that ring is the enemy's, not the player's. A follower the ring already
	 * stands around (`MinionHost`) is not given a second ring.
	 */
	static const TCHAR* MinionsReplicateYourAurasStat;

	/** Whether Hive Mind's row reaches this aura, asked with its tags. */
	bool ReplicatedOnMinions() const;

	/** How many follower rings the last pulse struck from besides the player's own. Read by tests. */
	int32 ReplicatedRingsLastPulse = 0;

	/** The minion the ring stands around now, or none. Read by tests. */
	TWeakObjectPtr<AActor> MinionHost;

	/**
	 * Where the ring is centred for its allies, its shares and the deaths it hears of: the minion it stands around, or
	 * the caster. Chooses a minion first when the ring stands around none and a row says it should.
	 */
	FVector RingCentre();

	/** Health this aura has given back, in total. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float HealthReturned = 0.0f;

	/**
	 * `aura_effect`: how much more effective this character's auras are, as a
	 * multiplier of its own. Ruled 2026-10-13 under the owner's delegation, for
	 * "Your auras are 20%-50% more effective": a `more` row of 20 to 50.
	 *
	 * "YOUR AURAS" IS THIS SHAPE. Every skill of this class reads the stat,
	 * whatever tags it carries: Conflagration in the aura slot and Living Pyre
	 * in the Ultimate slot. Nothing else reads it, so it does nothing for an
	 * aura-slot row that has no shape, for the Masochist's debuff aura, or for
	 * a set bonus whose sentence says "aura".
	 *
	 * FIVE FIGURES OF THE FIRST TWO AURAS ARE MULTIPLIED. `MoreEffective` is called
	 * for each: the pulse's damage and its growth for a hit taken, in `Pulse`;
	 * the magnitude of the named debuff the pulse lays, in `Pulse`; the allies'
	 * damage bonus, in `HelpAlliesInside`; and the health returned for a hit
	 * taken, in `NoteBlowTaken`. The radius, the reservation, the duration, the burn
	 * a pulse sets and an immunity are not multiplied. A later aura's own figures
	 * are read through it where they are used; Feeding Dark's health and seconds,
	 * in `Feed`, since 2026-12-22, and not how much a Boss must lose for them.
	 *
	 * ASKED OF THE AURA'S HOLDER WITH THIS SKILL'S TAGS. It has no gameplay
	 * attribute and no base, so it is in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* AuraEffectStat;

	/**
	 * One of this aura's figures after the rows on `AuraEffectStat` its
	 * holder carries. 100 with a `more` row of 50 is 150.
	 *
	 * THE FIGURE IS HANDED BACK UNCHANGED for a holder with no such row, for an
	 * ability system that is not this project's own, and for a figure of nought
	 * or less. Never below nought. Public so a test can ask it.
	 */
	float MoreEffective(float Figure) const;

	/**
	 * A timed aura's end, with the pulse due at that same moment made first if its timer has not made it: the engine does not
	 * say which of two timers due together runs first. Public so a test can end one before its last pulse.
	 */
	void Finish();

	/** How many pulses its clock has made since it was switched on, and how many a timed one makes; nought for a toggled one. */
	int32 PulsesMade = 0;
	int32 PulsesInItsDuration() const;

	/** The seconds between two pulses: the row's `Interval`, one second without it, and shorter for a use made twice. */
	float SecondsBetweenPulses() const;

private:
	/** Pulse's return value is for tests; a timer can only call a void. */
	void PulseTick();

	/**
	 * Give the bonus to allies standing inside, and take it back from those who
	 * left.
	 *
	 * RECOMPUTED EVERY PULSE RATHER THAN WATCHED FOR. Who is inside a moving ring
	 * is a question about now, which is exactly the reasoning
	 * `ACataclysmGroundZone::Sweep` gives for asking afresh every sweep. Nothing
	 * in the project reports "an actor left a radius", and building that for one
	 * row would be a worse trade than one search a second.
	 *
	 * A MODIFIER PER ALLY, HELD BY HANDLE. `UCataclysmAbilitySystemComponent::
	 * AddStatModifier` answers a handle and `RemoveStatModifier` takes one, so
	 * the aura keeps the handle it was given for each ally and gives exactly that
	 * one back. Applying an effect with a one-pulse duration instead would make
	 * the bonus flicker off between pulses.
	 *
	 * REFRESHED, NOT RE-ADDED, for an ally who is still inside. Adding a second
	 * modifier every second would stack the bonus without limit, which is the
	 * one way this could go badly wrong and is why the set is kept at all.
	 *
	 * TWO BONUSES, A ROW STATING ONE: `AllyMoreDamage` (Death's Pall of Ending,
	 * 2026-11-25), a More modifier given to the caster too, or
	 * `AllyIncreasedDamage`, an Increased one given to allies only.
	 */
	void HelpAlliesInside();

	/** Take the bonus back from every ally still carrying it. */
	void StopHelpingEveryone();

	/**
	 * Give the allies standing inside the ring the immunities this aura's row
	 * names for its caster, and take them back from any that have left. Issue
	 * #1833 group E part 4c: "Your aura also applies its effect to all allies
	 * within range", for a caster holding
	 * `UCataclysmAbilitySystemComponent::AuraSharesImmunitiesStat`.
	 *
	 * EXACTLY THE ROW'S `Immune=` KINDS, ruled 2026-10-02. Living Pyre names
	 * Stun, Slow and Displacement, so an ally inside can still be knocked down,
	 * as its caster can. Health from hits taken is not shared: nothing writes
	 * that onto an ally.
	 *
	 * EACH GRANT LASTS TWO PULSES AND IS RENEWED EVERY PULSE, so an aura that
	 * stops pulsing without ending leaves nothing behind for long, while an
	 * ally that leaves, or an aura that ends, has it taken back at once.
	 */
	void ShareImmunitiesWithAlliesInside();

	/** Take every shared immunity back. */
	void StopSharingImmunities();

	bool bHeld = false;

	/** The world's time when this use began, for `StrikesFromBehindAsItBegins`. */
	double BeganAtSeconds = 0.0;

	/**
	 * Every ally currently carrying this aura's bonus, and the handle to take
	 * back.
	 *
	 * WEAK KEYS, so an ally that dies or is destroyed while standing in the ring
	 * cannot be reached for through a dangling pointer. `HelpAlliesInside`
	 * drops any key that has gone stale rather than trying to remove a modifier
	 * from something that no longer exists.
	 */
	TMap<TWeakObjectPtr<AActor>, int32> HelpedAllies;

	/** Every ally currently holding immunities this aura granted. Weak, as above. */
	TArray<TWeakObjectPtr<AActor>> ImmuneAllies;

	/**
	 * War's Blood and Iron, 2026-11-25: hold the row's shares for two pulses on what stands inside -- armour removed
	 * and movement slowed on every enemy, movement raised on the caster and every ally -- and grant every ally inside
	 * the row's `AllyImmune`. Nothing here takes a share back when its holder walks out: it lapses two pulses later
	 * (the coordinating session's ruling of 2026-11-25, no new linger). Inert for a row stating none of the four.
	 */
	void HoldSharesInside(const TArray<AActor*>& EnemiesInside);

	/** Take back every share and every `AllyImmune` grant this aura holds on anyone. */
	void ReleaseEveryShare();

	/** Everyone this aura holds a share or an `AllyImmune` grant on. Weak, as above. */
	TArray<TWeakObjectPtr<AActor>> SharedWith;

	/**
	 * Demonic's Conflagration, 2026-11-25 ("Go with A"): a burning enemy that died inside the ring passes its burn on.
	 * Bound to `UCataclysmCombatEvents::OnDeath` while the aura runs and a row states `BurnPassesOnDeath`, or the
	 * Void's Feeding Dark's `DeathHealthPercent`, which a death inside any of the aura's rings pays.
	 */
	void OnSomeoneDied(const struct FCataclysmDeathNotice& Notice);

	/** The binding above, removed when the aura ends. */
	FDelegateHandle SomeoneDiedHandle;

public:
	/**
	 * `aura_grows_where_enemies_die_within_metres` and `aura_grows_most_places`: "Where an enemy dies in Grasping Dark, more arms
	 * grow: they cripple and splinter every enemy within 3 meters of that place until Grasping Dark ends, in up to 4 places"
	 * (VOI-WHP-P-1, approved by the owner 2026-12-23). The place stays where the enemy died. A death inside such a place grows
	 * one too. Each lays what the aura lays, with the aura's pulses, and an enemy in several is pulsed once. THE FIRST PLACES
	 * STAND; once all are taken no more grow. No gameplay attribute.
	 */
	static const TCHAR* AuraGrowsWhereEnemiesDieWithinMetresStat;
	static const TCHAR* AuraGrowsMostPlacesStat;

	/** Where more arms have grown in this use. Read by tests. */
	TArray<FVector> GrownAt;

private:

	/** Shows the arms at each of those places, as wide as they reach (`ECataclysmVisualMoment::HoldsAPlace`). Asked as one grows and after every pulse. */
	void ShowWhereItGrew();
	/** Nothing has grown any more, and nothing shows it. */
	void EndWhatGrew();
	/** What shows them, in the order of `GrownAt`, and how wide it is drawn. */
	TArray<TArray<TWeakObjectPtr<UObject>>> ShownWhereItGrew;
	float GrownDrawnCm = 0.0f;

	/** Restore `Amount` of the holder's health as a healing skill's; the health that arrived. */
	float RestoreAsAHealingSkill(UAbilitySystemComponent& AbilitySystem, float Amount);

	/**
	 * Feeding Dark, the Void's aura (2026-12-22): pay its holder `Times` over, once for each death inside and once for
	 * each `BossHealthStepPercent` a Boss inside lost. Nothing for nought or less, and nothing to a dead holder.
	 */
	void Feed(int32 Times, int32 TimesByWounds = 0);

	/**
	 * How many whole steps of `BossHealthStepPercent` the Bosses inside have lost since the last look, and look at them
	 * now. ONCE A PULSE, so a Boss inside several rings is counted once. Nought for a row stating no step.
	 */
	int32 NoteWhatBossesLost(const TArray<AActor*>& InsideNow);

	/** The Bosses the last look found inside. */
	TSet<TWeakObjectPtr<AActor>> BossesInside;

	/** The followers that carry a ring of their own (Hive Mind), without the minion the main ring stands around. */
	TArray<AActor*> FollowersWithARing() const;

	/** Every enemy inside the aura's ring or a follower's, each once. */
	TArray<AActor*> EnemiesInsideAnyRing();

	/** See `IsSetOnAnEnemy`. */
	bool bSetOnAnEnemy = false;

	/** Set this activation on the enemy within `SetOnEnemyWithinCm` nearest the aim; false with none in reach. */
	bool SetOnTheAimedEnemy();

	/** The pulse's centre now: the caster, or the enemy it is set on while that lives, else where that enemy died. */
	FVector PulseCentre();

public:
	/** How many burns this activation has passed on at a death. Public so tests can read it. */
	int32 BurnsPassedOn = 0;

	/** How many times this activation has paid what a death pays (Feeding Dark). Public so tests can read it. */
	int32 TimesFed = 0;

	/**
	 * `burn_passes_on_death_count`: HOW MANY ENEMIES IN ALL a burn passes to when a burning enemy dies in the ring, asked
	 * with the aura's tags. The TOTAL, not extra ones: 1 with no row, which is the aura's own behaviour, and 2-3 with
	 * Conflagration's row "its burn passes to 2-3 enemies instead of 1" (the coordinating session's ruling of 2026-12-06).
	 * NO BASE: the stat reads nought with no row, so the 1 is `BurnPassesOnDeathCount`'s hold at 1, and a 2-3 row reads as
	 * the total 2-3.
	 */
	static const TCHAR* BurnPassesOnDeathCountStat;

	/**
	 * `aura_pays_below_half_health_percent`: "The first time an enemy within Feeding Dark falls below half of its health, you get
	 * half of what its death gives. A Boss pays as before" (VOI-ALL-A-1, approved by the owner 2026-12-23). The share of one
	 * payment, in per cent. ONCE FOR EACH ENEMY, kept on the creature, whoever wounds it. One that dies from above half has
	 * fallen below it too and pays both; one that walks in wounded pays when the aura first finds it (judgements). No gameplay
	 * attribute.
	 */
	static const TCHAR* AuraPaysBelowHalfHealthPercentStat;

	/**
	 * `aura_deaths_lengthen_support_seconds` and `aura_deaths_lengthen_support_most_seconds`: "Each death within Feeding Dark
	 * also makes your running Support skill last 1 second longer, up to 8 seconds for each use" (VOI-ALL-A-2, approved by the
	 * owner 2026-12-23). EVERY SUPPORT SKILL THAT RUNS ON ITS USER OR ON THE GROUND: a buff, a timed aura, a ground such as Gravity
	 * Well's; AND EVERY CURSE OF THE USER'S SUPPORT SKILLS ON A LIVING ENEMY, with all its parts (`UCataclysmSupportCurses`, ruled
	 * by the coordinating session 2026-12-23). ONCE FOR EACH ACTIVATION, an aura's pulses together. No gameplay attribute.
	 */
	static const TCHAR* AuraDeathsLengthenSupportSecondsStat;
	static const TCHAR* AuraDeathsLengthenSupportMostSecondsStat;

	/** How many enemies have paid for falling below half. Read by tests. */
	int32 TimesFedByWounds = 0;

	/** How many of `InsideNow` have fallen below half for the first time, for `AuraPaysBelowHalfHealthPercentStat`. */
	int32 NoteWhoFellBelowHalf(const TArray<AActor*>& InsideNow) const;

	/** Lengthen what the caster's Support skills have running, for `AuraDeathsLengthenSupportSecondsStat`. */
	void LengthenRunningSupport() const;

	virtual void LengthenWhatIsLeft(float Seconds) override;

	/**
	 * The count above as a whole number: FLOORED, with `KINDA_SMALL_NUMBER` added first so a sum a hair under a whole
	 * number is not a lost enemy, and held to at least 1. The coordinating session's ruling of 2026-12-06, after the
	 * game's other stat-driven counts (the Shadow's marks, extra strikes and the Risen Imps' extra count all floor).
	 */
	int32 BurnPassesOnDeathCount() const;

	/**
	 * `aura_becomes_one_call`: "Your Grave Muster becomes one call: it Cripples every enemy within 8 meters by 40% for 4
	 * seconds at once, and each minion within it carries the 25% increased damage for 8 seconds wherever it goes" (Grave
	 * Muster's skill enchantment, DTH-GS-P-6, accepted by the coordinating session 2026-12-19). Flat, above nought meaning
	 * held, asked with the skill's tags. With it, a timed aura (`Duration` above nought) pulses nothing and reserves
	 * nothing: at the cast it lays its named effects once on every enemy in its radius, at `OneCallEffectPercent` for
	 * `OneCallEffectSeconds`, and gives each of the caster's minions in its radius its ally damage increase for the
	 * skill's `Duration`, which leaving the radius does not take away (`CarryTheCall`); then the ability ends. MINIONS
	 * ONLY, as the sentence says (ruled 2026-12-19): an ally that is not a minion is given nothing. Its cost and cooldown
	 * are the skill's own. No gameplay attribute.
	 */
	static const TCHAR* AuraBecomesOneCallStat;

	/** The row's own figures: "by 40% for 4 seconds". */
	static constexpr float OneCallEffectPercent = 40.0f;
	static constexpr float OneCallEffectSeconds = 4.0f;

	/** Whether a row of `AuraBecomesOneCallStat` holds for this skill. */
	bool BecomesOneCallWithRows() const;

	/** The minions the last call gave the increase to, each with its modifier handle. Read by tests. */
	TMap<TWeakObjectPtr<AActor>, int32> CarriedByMinions;

	/** Take the last call's increase off every minion that carries it. What the call's timer runs. */
	void LetTheCarriedGo();

private:
	/** Make the one call: the effects on the enemies in the radius, the increase on the minions in it. */
	void CarryTheCall();

	/** What each of `CarriedByMinions` shows meanwhile (`Sheltered`). */
	TArray<TWeakObjectPtr<UObject>> CarriedLooks;

	FTimerHandle CarriedTimer;

	FTimerHandle PulseTimer;
	FTimerHandle FinishTimer;
};

/**
 * Applies an effect to enemies at range without necessarily damaging them.
 *
 * Subjugate is the only designed one: "seize an enemy's mind, applying Madness".
 * It grants the target a tag for the duration, and doubles that duration against
 * an enemy that is already burning, which is what the skill says.
 *
 * The effect the tag stands for is not itself implemented -- there is no AI for
 * a maddened enemy to turn on its neighbours with. The tag, the target choice
 * and the duration are real. Issue #163.
 */
UCLASS()
class CATACLYSM_API UCataclysmDebuffSkill : public UCataclysmSkillTemplate
{
	GENERATED_BODY()

public:
	virtual ECataclysmSkillShape Shape() const override { return ECataclysmSkillShape::Debuff; }

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
								 const FGameplayAbilityActorInfo* ActorInfo,
								 const FGameplayAbilityActivationInfo ActivationInfo,
								 const FGameplayEventData* TriggerEventData) override;

	/** How long the last application lasted, after any doubling. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float LastDurationApplied = 0.0f;

	/** How many enemies it took hold of. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 EnemiesAffected = 0;

	/**
	 * How many bystanders the spread set alight. Read by tests.
	 *
	 * SEPARATE FROM `EnemiesAffected`, which counts the ones the curse itself
	 * took. Hex of Cinders lays its hex on one enemy and may light several
	 * around it, so one number could not answer both questions.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 SpreadsLit = 0;

	/** How many held wisps the last use released and that rose (DTH-WND-P-7, `UCataclysmWispBank`). Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 WispsReleased = 0;

	/**
	 * `debuff_ties_to_nearest_metres`: "Your Entangle ties its target to the nearest other enemy within 6 meters; both
	 * share its Cripple and damage taken" (Entangle's skill enchantment, WAR-WHP-P-3, accepted by the coordinating session
	 * 2026-12-18). Flat metres, asked with the skill's tags. With it, each enemy the curse takes is tied to the nearest
	 * other living enemy within the stated metres of it that this use has not already taken or tied; that enemy is taken
	 * too, so it carries every effect the curse lays, for its own time, and the two are bound by a tether
	 * (`ACataclysmTether`) for the curse's time that drags them back together when they stand more than the stated metres
	 * apart and burns nothing. A row that makes the curse take more enemies ties each of them. When either end dies the
	 * tether goes and the other keeps what it carries. No other enemy that near, no tie. No gameplay attribute.
	 */
	static const TCHAR* DebuffTiesToNearestMetresStat;

	/** The centimetres a row's `DebuffTiesToNearestMetresStat` ties within: 0 without one. */
	float TiesToNearestCm() const;

	/**
	 * `debuff_signed_on_within_metres`: "Your Death Warrant is signed on every enemy within 4 meters of its target, up to
	 * 4" (Death Warrant's skill enchantment, DTH-SW-S-2, accepted by the coordinating session 2026-12-19), with
	 * `shape_max_targets` 3 on the same row for "up to 4". Flat metres, asked with the skill's tags. With it, the radius
	 * the curse takes the rest from, round the first enemy, is at least the stated metres, scaled by the skill's area of
	 * effect as its own radius is. Each enemy taken holds its own warrant and passes it on at its death as the one did.
	 * No gameplay attribute.
	 */
	static const TCHAR* DebuffSignedOnWithinMetresStat;

	/** The centimetres a row's `DebuffSignedOnWithinMetresStat` reaches round the first enemy, scaled: 0 without one. */
	float SignedOnWithinCm() const;

	/**
	 * `debuff_passes_to_more_enemies`: "Madness spreads: every 2 seconds it passes from a mad enemy to one more enemy
	 * within 4 meters, up to 3" (Whisper of Madness's skill enchantment, DEM-WND-S-1, 2026-12-21). How many more enemies,
	 * asked with the skill's tags at the use. Every `PassesOnEverySeconds` after the curse lands, one enemy still
	 * carrying it from this use passes it to the nearest living enemy within `PassesOnWithinCm` that this use has not
	 * already taken; the one cursed last is asked first. The new enemy carries it as if the skill had been cast on it: the
	 * whole time, doubled if it is already burning. The one it came from keeps it. A beat that finds nobody near passes
	 * nothing and the next tries again. It ends when it has passed that many times, or nobody this use cursed still
	 * carries the curse. Each use passes on for itself. No gameplay attribute.
	 */
	static const TCHAR* DebuffPassesToMoreEnemiesStat;

	/** How many more enemies a row's `DebuffPassesToMoreEnemiesStat` passes the curse to: 0 without one. */
	int32 PassesToMoreEnemies() const;

	/** The sentence's "every 2 seconds" and "within 4 meters". */
	static constexpr float PassesOnEverySeconds = 2.0f;
	static constexpr float PassesOnWithinCm = 400.0f;

	/** Who the last use's curse was passed to, in order. Read by tests. */
	TArray<TWeakObjectPtr<AActor>> PassedOnTo;

	/**
	 * `debuff_burn_ticks_splash_percent`: "Each burn tick on a hexed enemy splashes 20% of its damage to enemies within 3
	 * meters" (Hex of Cinders' skill enchantment, DEM-WND-P-6, 2026-12-21). Flat percent, asked with the skill's tags at
	 * each tick. While an enemy carries the hex this skill laid, each burn tick on it, whoever laid the burn, deals that
	 * share of what the tick took to every other enemy of the hexer within `BurnTickSplashWithinCm` of it. The splash is
	 * damage over time in the hexer's name, as the tick is: it is not a hit, cannot be evaded or blocked, is never a
	 * critical strike and leeches nothing, and each enemy's own defences against damage over time then meet it. It is no
	 * burn tick, so it never splashes on from an enemy that is hexed as well. An enemy hexed twice carries the later hex.
	 * THE HEX SPLASHES HOWEVER IT CAME TO BE THERE (ruled 2026-12-21): cast by a gadget or a free start, whose skill object
	 * is removed when its use ends, and copied from a hexed enemy to another (`CarryTheSplashTo`), for as long as the copy
	 * lasts. No gameplay attribute.
	 */
	static const TCHAR* DebuffBurnTicksSplashPercentStat;

	/** The sentence's "within 3 meters", before the area of effect the hex was laid with (`FSplashingHex::WithinCm`). */
	static constexpr float BurnTickSplashWithinCm = 300.0f;

	/** The percent of a burn tick a row's `DebuffBurnTicksSplashPercentStat` splashes: 0 without one. */
	float BurnTickSplashPercent() const;

	/** The same for a hex of `Hexer`'s laid by a skill with these tags, as a tick asks it, that skill there or gone. */
	static float BurnTickSplashPercentOf(const AActor* Hexer, const FGameplayTagContainer& HexTags);

	/**
	 * A burn tick took `Took` from `Carrier`, health and shield together: splash it, when a hex on it says so. Called by
	 * `UCataclysmVitalAttributeSet` for each burn tick. Answers how many enemies it splashed on.
	 */
	static int32 SplashABurnTick(AActor* Carrier, float Took);

	/**
	 * `Curse`, which `From` carries, has just been copied to `To`: when it is a hex whose burn ticks splash, the copy's do
	 * too, in the hexer's name, for as long as the copy lasts. Called by everything that copies a debuff from one enemy to
	 * another: `UCataclysmSkillEffects::CopyDebuffsTo` (Malefice, Anathema, a warrant passed on at a death) and
	 * `UCataclysmContagion::SpreadOnDeath` (a passive's). Ruled 2026-12-21.
	 */
	static void CarryTheSplashTo(const AActor* From, AActor* To, const FGameplayTag& Curse);

	/** The tethers the last use bound, one per tie. Read by tests. */
	TArray<TWeakObjectPtr<class ACataclysmTether>> TiesBoundLastUse;

	/**
	 * `quarry_brings_commanded`, a flag: "Marking a quarry brings every creature you command to its side at once"
	 * (Quarry's skill enchantment, DEM-STF-P-1, accepted by the coordinating session 2026-12-18). Asked with the skill's
	 * tags as the use lays its marks. Above nought, for each enemy this use marked, every creature the caster commands
	 * (`UCataclysmCommand::ThingsCommandedBy`, at any distance, as written) is put at once on a ring `BroughtRingCm` from
	 * that enemy's edge, spread evenly round it with the first on the side toward the caster, at the nearest free place
	 * to its point on the ring (`UWorld::FindTeleportSpot`, as Vesselstep's trade and Grave Return's carry fit a body), so
	 * none is put inside a body or a wall. A creature whose nearest free place is more than `BroughtMostOffTheRingCm`
	 * from its point stays where it is. ONLY WHEN THE SKILL LAYS THE MARK: the mark jumping to another enemy on its
	 * quarry's death brings nobody, since the sentence says "marking". A boss can be marked, so they are brought to one.
	 * Path of Exile's Predator sends minions to a marked enemy by walking and Convocation brings them to the player; the
	 * army brought to the mark is this game's own. No gameplay attribute.
	 */
	static const TCHAR* QuarryBringsCommandedStat;

	/**
	 * `curse_passes_on_within_metres` and `curse_passes_on_seconds`: "When an enemy cursed by Unmaking dies, the curse passes to
	 * the nearest enemy within 6 meters that does not carry it, for 8 seconds" (VOI-WND-P-1, approved by the owner 2026-12-23).
	 * What the skill lays, its increased damage taken with it; see `UCataclysmCursePassedOn`. No gameplay attribute.
	 */
	static const TCHAR* CursePassesOnWithinMetresStat;
	static const TCHAR* CursePassesOnSecondsStat;

	/** Whether this skill's user holds `QuarryBringsCommandedStat` for it. */
	bool BringsCommandedWithRows() const;

	/** How far from the marked enemy's edge the creatures are put: a judgement of the proposal (2026-12-18). */
	static constexpr float BroughtRingCm = 200.0f;

	/** How far from its point on the ring a creature may be put before it stays instead: a judgement of the proposal. */
	static constexpr float BroughtMostOffTheRingCm = 400.0f;

	/** How many creatures the last use brought to its marks. Read by tests. */
	int32 CreaturesBrought = 0;

	/**
	 * Bring every creature the caster commands to `Marked`'s side, as `QuarryBringsCommandedStat` says. Answers how many
	 * were moved. Public for tests.
	 */
	int32 BringCommandedTo(const AActor* Marked);

protected:
	/**
	 * One use's curse passing on: who it has taken, in order, how many more it may take, and what it lays. BY VALUE, AND
	 * NOTHING IS ASKED OF THE SKILL: a gadget's cast and a free repeat are made by a skill given for that use and taken
	 * away as it ends, before the first of these, and until 2026-12-21 theirs passed nothing on.
	 */
	struct FPassingOn
	{
		TArray<TWeakObjectPtr<AActor>> Taken;
		int32 Left = 0;
		FTimerHandle Timer;

		TWeakObjectPtr<AActor> Caster;
		/** Each effect the use named, and its seconds on an enemy that does not burn (`CurseScaleOn`). */
		TArray<TPair<FGameplayTag, float>> Lays;
		float Magnitude = 0.0f;
		FName DamageType;
		FString SkillName;
		/** For `PassedOnTo` alone. Often gone. */
		TWeakObjectPtr<UCataclysmDebuffSkill> Skill;
	};

	/** Mark each of `Marked` so its curse passes on when it dies, for `CursePassesOnWithinMetresStat`. Nothing with no row. */
	void MarkToPassOnAtDeath(const TArray<AActor*>& Marked) const;

	/** Start the curse laid on `Marked` passing on, for `DebuffPassesToMoreEnemiesStat`. Nothing with no row. */
	void BeginPassingOn(const TArray<AActor*>& Marked);

	/** One beat of it. False when it is over. */
	static bool PassItOnOnce(FPassingOn& Passing);

	/** Record on `Target` that this skill's hex, `HexTag`, is on it, for `DebuffBurnTicksSplashPercentStat`. */
	void MarkForBurnTickSplashes(AActor* Target, const FGameplayTag& HexTag);

	/** How long the curse lasts on `Target`, as a share of its stated time: 2 on an enemy already burning. */
	static float CurseScaleOn(const AActor* Target);
};
