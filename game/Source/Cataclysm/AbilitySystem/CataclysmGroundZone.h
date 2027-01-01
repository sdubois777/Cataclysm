// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
// For the Status.* tag a zone may lay on whatever stands in it. The Wand's
// Foul Wake strips resistance from anything that walks into its ground.
#include "GameplayTagContainer.h"
#include "Character/CataclysmVoidModifiers.h"
#include "GameFramework/Actor.h"
#include "CataclysmGroundZone.generated.h"

class UGameplayAbility;
class UNiagaraComponent;
class ACataclysmTelegraphMarker;
enum class ECataclysmFloorKind : uint8;

/**
 * A patch of burning ground that hurts what stands in it, then goes away.
 *
 * A RIDER ON A SHAPE, NOT A SHAPE. Eight of the sixteen designed Demonic skills
 * leave one of these behind on top of whatever else they do: Molten Cleave
 * "drags a line of molten slag", Emberhurl leaves "its flight path burning",
 * Infernal Plunge leaves "a pool of lava". Issue #37's own table of shapes says
 * "persistent ground zone: used by most of the above", where every other entry
 * names the skills that use it -- which is the hint that it is a component of
 * the others rather than a seventh peer.
 *
 * IT RE-TESTS WHO IS INSIDE ON EVERY TICK rather than remembering who was there
 * when it was created. Standing in it is the cost, so walking out has to stop
 * it and walking in has to start it.
 *
 * IT IS A CAPSULE, NOT A CIRCLE. A zone has a start, a far end and a width, and
 * a circle is the case where the two ends are the same point. That is what lets
 * Emberhurl leave "its flight path burning" as one actor along the whole throw
 * rather than one patch where the axe stopped. Issue #167. The two cases share
 * one search because UCataclysmTargeting::IsInLine already treats a segment of
 * no length as a circle at its start, so there is no branch to get wrong.
 *
 * ONE KIND IS A WEDGE INSTEAD, a slice of a circle (`SpawnWedge`), with a search and a drawing of its own.
 *
 * NO MESH AND NO PARTICLE EFFECT. This project has no art content at all -- 14
 * data tables, 10 input actions and one map -- so the zone is invisible and its
 * effect is the only evidence it is there. That is a content gap, not a
 * behaviour gap.
 */
/**
 * WHOM THE PATCHES OF ONE CAST HAVE DAMAGED, AND WHEN, so an enemy standing in several of them is damaged once a second
 * between them rather than once a second by each. Earthquake's star (WAR-HAM-H-1), judgement K2, accepted by the
 * coordinating session on 2026-12-10: the centre circle and its fissures all meet at the caster's feet, and without this
 * an enemy standing there would be swept four times a second. The precedents are the floor rule's once-a-second rule
 * (`ACataclysmFloorHazardSource::MayBurn`, issue #2074) and Path of Exile's Flame Wall, by which an enemy is damaged by
 * one Flame Wall at a time (see `SpawnAlong`).
 *
 * SHARED BY POINTER among the patches one cast laid (`ACataclysmGroundZone::OneCastsSweeps`), those of every cast of one
 * gadget's volley (`ItsVolleysSweeps`) and all burning wedges of one Void Nexus, and by nothing else: patches of an earlier
 * cast, another skill or a floor rule each still damage on their own.
 */
struct FCataclysmOneCastsSweeps
{
	/**
	 * Whether a patch of this cast may damage `Target` now: true when none of them has in the last second, and then it is
	 * recorded that one does. `ACataclysmGroundZone::BurnIsDue` decides, as it does for the zones of one floor rule.
	 */
	bool MayDamage(const AActor* Target, double NowSeconds);

	/** The moment each target's next second counts from, in world seconds. */
	TMap<TWeakObjectPtr<const AActor>, double> LastDamagedAt;
};

UCLASS()
class CATACLYSM_API ACataclysmGroundZone : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmGroundZone();

	/**
	 * Put a round one in the world.
	 *
	 * @param Owner        whose skill left it; it never hurts them
	 * @param Location     where the centre is
	 * @param RadiusCm     how wide
	 * @param Duration     how long before it goes away
	 * @param DamagePerTick how much each enemy inside takes per tick
	 * @param InDamageType  the type its damage is met by, or NAME_None for its
	 *                      owner's. See `DamageType`.
	 * @return the zone, or null if any of the numbers is not positive
	 */
	static ACataclysmGroundZone* Spawn(AActor* Owner, const FVector& Location,
									   float RadiusCm, float Duration,
									   float DamagePerTick,
									   FName InDamageType = NAME_None);

	/**
	 * Put a long one in the world, covering everything within HalfWidthCm of the
	 * segment from Start to End.
	 *
	 * ONE ACTOR, NOT A ROW OF THEM. A chain of overlapping circles laid along the
	 * path would reuse Spawn unchanged, but it spawns as many actors as the path
	 * is long over the spacing, each with its own timer and its own sweep, and an
	 * enemy standing where two of them overlap takes two ticks a second instead
	 * of one. Path of Exile's Flame Wall -- the shipped ground effect nearest to
	 * this -- is a single line-shaped area, and its own rule is that an enemy can
	 * only be damaged by one Flame Wall at a time.
	 *
	 * @param HalfWidthCm  how far either side of the line it reaches
	 * @param bBurnsEveryone  whether it burns whatever is standing in it rather
	 *                        than only the owner's enemies -- **including the
	 *                        owner**. One thing in the design needs it: the
	 *                        Hellhound's burning lane, whose model entry says
	 *                        "The fire burns other enemies and the Hellhound
	 *                        itself". Everything else leaves a zone that knows
	 *                        whose side it is on.
	 * @param InDamageType    the type its damage is met by, or NAME_None for
	 *                        its owner's. See `DamageType`.
	 * @param InDrawnAsType   which element's colours to draw it in, or NAME_None
	 *                        to draw it in its damage type's, or with neither
	 *                        its owner's. See `DrawnAsType`. A skill's own ground
	 *                        is given its skill's type here, and only here, so a
	 *                        player's ground is drawn in its skill's colours while
	 *                        its damage stays untyped. Issue #818.
	 */
	static ACataclysmGroundZone* SpawnAlong(AActor* Owner, const FVector& Start,
											const FVector& End, float HalfWidthCm,
											float Duration, float DamagePerTick,
											bool bBurnsEveryone = false,
											FName InDamageType = NAME_None,
											FName InDrawnAsType = NAME_None);

	/**
	 * Put one in the world that lasts until the player leaves the floor.
	 *
	 * IT TAKES NO DURATION, AND THAT IS THE WHOLE DIFFERENCE. Five of the eight
	 * dungeon modifiers that want a hazard state no duration at all -- Withered
	 * Ground, Necrotic Ground, Leech Spores, Hallowed Groundfall and Plague
	 * Harbingers -- because the design means them to last the floor. Issue
	 * #1605.
	 *
	 * SO IT NEVER CALLS `SetLifeSpan`, AND THE FLOOR ENDING IS WHAT ENDS THIS.
	 * `UCataclysmFloorContents::ClearTheFloor` destroys every zone in the world
	 * when the next floor is a new arena, and
	 * `ACataclysmDungeonGameMode::ApplyFloorRulesToPlayer` destroys every zone the
	 * floor's rules placed when it is not, which is a Horde dungeon's next wave
	 * (issue #1925). The alternative considered was a very large duration, which
	 * would be a false number sitting in the data for a reader to find and
	 * believe.
	 *
	 * BESIDE `Spawn` AND `SpawnAlong` RATHER THAN CHANGING EITHER. Both refuse
	 * a non-positive duration and both still do; no existing caller behaves
	 * differently because this exists.
	 *
	 * @param bAffectsEveryone  whether it acts on whatever is standing in it
	 *                          rather than only the owner's enemies. A floor
	 *                          hazard owned by an
	 *                          `ACataclysmFloorHazardSource` wants this when its
	 *                          row does one thing to the player and another to
	 *                          creatures in the same patch, which four of the
	 *                          eight rows do.
	 * @param InDrawnAsType  which element's colours to draw it in, or NAME_None
	 *                       to draw it in its damage type's, or with neither
	 *                       its owner's. See `DrawnAsType`.
	 * @param InDamageType   the type its damage is met by, or NAME_None for its
	 *                       owner's. See `DamageType`.
	 * @return the patch, or null if the width is not positive
	 */
	static ACataclysmGroundZone* SpawnForTheFloor(AActor* Owner,
												  const FVector& Start,
												  const FVector& End,
												  float HalfWidthCm,
												  float DamagePerTick,
												  bool bAffectsEveryone = false,
												  FName InDrawnAsType = NAME_None,
												  FName InDamageType = NAME_None);

	/**
	 * Put a wedge in the world: the ground within `LengthCm` of `Apex` and half of `AngleDegrees` either side of `Facing`.
	 * The Void Nexus's Erase, 2026-12-21, the one attack that marks a slice of a round room. It burns its owner's
	 * enemies, by its owner's damage type.
	 *
	 * @param Facing  the way its middle points; only its floor-plane part is read
	 * @return the wedge, or null if a number is not positive or `Facing` points nowhere across the floor
	 */
	static ACataclysmGroundZone* SpawnWedge(AActor* Owner, const FVector& Apex, const FVector& Facing, float LengthCm,
											float AngleDegrees, float Duration, float DamagePerTick);

	/**
	 * Put ground in the world that only draws its owner's enemies in, toward its centre: Lasting Pull and Fixed Star of the
	 * Singularity's tree (2026-12-22). It deals no damage and slows nobody, and it is NONE OF ITS OWNER'S PERSISTENT AREAS
	 * (`bIsNotAPersistentArea`), as `UCataclysmTimeLockRift`'s is not, since no skill of theirs left it.
	 *
	 * @param CmPerSecond  how fast it draws; see `PullEnemiesAt`
	 * @param bSeen        whether it is drawn on the floor
	 * @param Facing       the middle of a slice of a circle, read when `Degrees` is below 360
	 * @return the ground, or null if a number is not positive
	 */
	static ACataclysmGroundZone* SpawnPull(AActor* Owner, const FVector& Where, float RadiusCm, float Seconds, float CmPerSecond,
										   bool bSeen, const FVector& Facing = FVector::ForwardVector, float Degrees = 360.0f);

	/**
	 * Ground that is only drawn: it deals nothing, slows nobody, pulls nobody and is none of its owner's persistent areas. The
	 * Maw's Mouth in the Ground shows with it where a mouth is open (2026-12-22); what is eaten there is `UCataclysmMawPrey`'s.
	 */
	static ACataclysmGroundZone* SpawnSeen(AActor* Owner, const FVector& Where, float RadiusCm, float Seconds, FName DrawnAs);

	/** Whether it is drawn on the floor. Set before it begins play, or by `ShowAs`. True for all but that and `SpawnPull`'s unseen ground. */
	UPROPERTY(Transient)
	bool bIsDrawn = true;

	/**
	 * Whether it burns whatever is standing in it, including its own owner.
	 *
	 * **NOTHING SETS THIS. It is false for every zone in the game.** The
	 * Hellhound's burning trail was the one caller until 2026-08-20, when the
	 * project owner set a general rule that a creature does not burn itself or
	 * its own side. The Gatekeeper's Soulfall was designed to set it too and
	 * never did, because the rule arrived before that creature was built.
	 *
	 * **IT IS KEPT RATHER THAN DELETED, BY THE OWNER'S CHOICE**, so the option
	 * is on the record as considered and rejected rather than never thought of.
	 * `docs/DECISIONS.md` carries the reversal.
	 *
	 * IF SOMETHING SETS IT AGAIN, that is a design decision and not a detail:
	 * `test_nothing_burns_its_own_side` in
	 * `tools/tests/test_hellhound_matches_the_model.py` refuses it, and the
	 * failure names the documents that would have to change with it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	bool bBurnsEveryone = false;

	/**
	 * Also lay a named status effect on whatever is standing in it.
	 *
	 * THE WAND'S FOUL WAKE ASKS FOR IT: "the ground you fled burns for 6 seconds
	 * and strips the Demonic resistance of anything that walks into it". Until
	 * 2026-09-01 a zone could only deal damage, so that row's `Effect=Shred`
	 * reached nothing.
	 *
	 * SET AFTER SPAWNING RATHER THAN PASSED IN. `SpawnAlong` already takes seven
	 * arguments and four more would make every existing call site harder to read
	 * for the sake of the one zone that wants them.
	 *
	 * APPLIED ON EVERY SWEEP, which refreshes rather than stacks: every
	 * player-applied effect in this design is single stack. So the curse lasts
	 * its own duration from the moment the target last stood in the zone, which
	 * is what "anything that walks into it" means.
	 *
	 * @param EffectTag  the Status.* tag to lay, or an invalid tag for none
	 * @param Seconds    how long it lasts on the target
	 * @param Magnitude  its size, or zero to take the effect's designed strength
	 * @param InDamageType  the caster's damage type, deciding which resistance a
	 *                      Shred reduces
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Ground Zone")
	void AlsoApply(FGameplayTag EffectTag, float Seconds, float Magnitude,
				   FName InDamageType);

	/**
	 * Make the first sweep deal this to each enemy inside instead of
	 * `DamagePerTick`. Issue #1686: "Persistent AOE zones deal 20%-35% less
	 * damage on initial placement". Every later sweep is unchanged, and a
	 * curse or a heal the zone carries is not damage and is untouched.
	 */
	void DealsOnItsFirstSweep(float Damage) { FirstSweepDamage = FMath::Max(0.0f, Damage); }

	/**
	 * How much more, in per cent, each sweep deals FOR EACH ENEMY IT FINDS INSIDE; nought, which is every zone no
	 * row reaches, changes nothing. Ruled 2026-10-06: "Persistent AOE zones deal 10%-20% increased damage for each
	 * enemy standing in them". The count is that sweep's own: who is inside is asked afresh every sweep.
	 *
	 * IT MULTIPLIES THE FIGURE THE ZONE WAS PRICED AT. A zone's damage is fixed when the zone is made, with every
	 * increase its owner carried then already in it, so this cannot be added to those increases; it is applied on
	 * top of them.
	 */
	UPROPERTY(Transient)
	float MorePerEnemyInsidePercent = 0.0f;

	/**
	 * The slow each sweep lays on those inside, in per cent; nought lays none. Ruled 2026-10-06: "Your persistent AOE
	 * zones also slow enemies within them by 20%-35%". A slow is the Cripple debuff STATED AT THIS SIZE, held to
	 * the Cripple row's cap, and laid for `SlowSeconds`, so it lasts from one sweep to the next and ends soon after
	 * its target leaves. A stronger cripple already on the target stands, as with every stated debuff.
	 */
	UPROPERTY(Transient)
	float SlowsThoseInsidePercent = 0.0f;

	/** How long one sweep's slow lasts: a sweep and a half. */
	static constexpr float SlowSeconds = 1.5f;

	/**
	 * Whether a sweep staggers whoever it finds inside that the sweep before did not. Ruled 2026-10-06: "Enemies
	 * that enter your persistent AOE zones are briefly staggered", the game's own stagger at its own length, once
	 * for each enemy each time it enters. AN ENEMY ALREADY STANDING WHERE THE ZONE IS LEFT COUNTS AS ENTERING on the
	 * first sweep; one that leaves and comes back enters again.
	 */
	UPROPERTY(Transient)
	bool bStaggersThoseEntering = false;

	/**
	 * The ailment each sweep lays on whoever stands inside, by name, or none. Ruled 2026-10-06: "Persistent AOE zones
	 * apply a DoT to enemies standing in them" is the ailment of the zone's own damage type, certain, at the strength
	 * the owner's own chance for it gives (2026-12-30), applied by the zone's owner. Set where the zone is left, from
	 * `UCataclysmAilments::AilmentOfDamageType`.
	 */
	UPROPERTY(Transient)
	FName OwnAilment;

	/**
	 * The ailment chances of the skill that left this zone, as `UCataclysmAilments::ChancesFor` gives them with that
	 * skill's tags, asked once when the zone was left. Issue #3098, Part 4(a): every sweep rolls them on each enemy it
	 * damaged, as a blow rolls the chances it carries (`UCataclysmAilments::RollChancesOn`), but for the zone's own
	 * ailment's, which goes into that one's strength. Empty for a zone no skill
	 * left, so a minion's pool and a floor rule's patch roll nothing.
	 *
	 * THE ONE DAMAGE OVER TIME THAT ROLLS, a judgement of this change: a tick of an ailment carries no chance
	 * (`FCataclysmHitDelivery::bCarriesNoAilmentChance`, and the roll in `UCataclysmVitalAttributeSet` skips damage over
	 * time), and a zone's sweep is damage over time. Part 4(a) asks for exactly this exception.
	 */
	UPROPERTY(Transient)
	TMap<FName, float> ChancesItCarries;

	/**
	 * Whether a sweep also damages the character who left this zone, when they stand in it. "Persistent AOE zones
	 * also damage you if you stand in them". THE OWNER DECIDED ON 2026-10-06 that a character's own zones may hurt
	 * them where a row's sentence says so.
	 *
	 * THE ZONE'S OWN SWEEP FIGURE, through the owner's defences, and it can kill.
	 *
	 * NOT `bBurnsEveryone`. That flag makes a zone reach every character of every side, which is what a floor
	 * rule's patch is; this reaches one more character, the owner, and nobody else on the owner's side.
	 */
	UPROPERTY(Transient)
	bool bAlsoDamagesItsOwner = false;

	/**
	 * Whether a sweep also lays this zone's effects on the character who left it, when they stand in it. "Your
	 * persistent AOE zones apply their effects to you if you stand in them". The same decision of 2026-10-06.
	 *
	 * THE EFFECTS ARE the curse the zone carries, the slow, the stagger on entry and the ailment. Not the damage:
	 * that is the flag above, and a row's own.
	 */
	UPROPERTY(Transient)
	bool bAlsoLaysItsEffectsOnItsOwner = false;

	/**
	 * Also make this patch heal whoever left it faster while they stand in it.
	 *
	 * ONE ROW ASKS. The Fist's Blood Pyre: "standing in your own pyre does you
	 * no harm AND DOUBLES YOUR HEALTH REGENERATION." Issue #1162.
	 *
	 * A SCALE ON THE RATE AND NOT A SECOND SOURCE OF HEALING, so a character
	 * with no regeneration at all still gets none. "Doubles your health
	 * regeneration" is a multiplier and reads as one.
	 *
	 * @param Scale  what the owner's health regeneration is multiplied by while
	 *               it stands inside. Two for "doubles". One or less changes
	 *               nothing
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Ground Zone")
	void AlsoHealItsOwner(float Scale);

	/**
	 * What this character's health regeneration is multiplied by, from any
	 * patch of ground it left and is standing in.
	 *
	 * ONE, WHICH IS THE ANSWER FOR EVERY CHARACTER IN THE GAME BUT ONE STANDING
	 * IN ITS OWN BLOOD PYRE. Read by `UCataclysmRegeneration::ApplyStep`.
	 *
	 * THE LARGEST OF THEM RATHER THAN THEIR PRODUCT, when a character somehow
	 * stands in two of its own. Nothing can produce that today -- Blood Pyre is
	 * the only row that asks and its cooldown is longer than its ground lasts --
	 * and multiplying two doublings into a quadrupling is the wrong answer for a
	 * pair of patches that each promise "doubles".
	 *
	 * IT WALKS THE WORLD'S ZONES, which is what `HeldBy` does for a planted
	 * weapon and for the same reason: a patch of ground has no component on the
	 * character and registering one would need clearing on every way a zone can
	 * end. There are single figures of these in a level.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Ground Zone")
	static float RegenerationScaleFor(const AActor* Who);

	/** Seconds between one sweep of who is standing in it and the next. */
	static constexpr float TickSeconds = 1.0f;

	/**
	 * How much sooner or later than a whole second after the last burn the next one may come and still be that second's.
	 * MORE THAN A FRAME: a sweep runs in the first frame past each of its seconds, so two sweeps of one zone are a second
	 * apart give or take a frame. It was 0.001 until 2026-12-22, and one zone alone then burned only every 1.5 to 2 seconds.
	 */
	static constexpr double BurnSlackSeconds = 0.1;

	/**
	 * Whether zones that burn a target once a second between them may burn it at `NowSeconds`. THE ONE RULE OF BOTH
	 * RECORDS, a floor rule's (`ACataclysmFloorHazardSource::MayBurn`) and one cast's
	 * (`FCataclysmOneCastsSweeps::MayDamage`), so that the two cannot differ.
	 *
	 * THE NEXT SECOND COUNTS FROM WHEN THIS BURN WAS DUE, not from when it came. Counted from when it came, many zones with
	 * sweeps at different moments could each time find one a tenth of a second early, and burn every 0.9 seconds.
	 *
	 * @param LastSeconds the moment its next second counts from. Moved on when it may burn now, left alone when it may not.
	 */
	static bool BurnIsDue(double& LastSeconds, double NowSeconds);

	/**
	 * How long ONE DRAWING of a floor-lasting patch is told to last.
	 *
	 * THREE SECONDS BECAUSE THAT IS THE SHORTEST GROUND DURATION ALREADY IN THE
	 * DATA, and the number is a bound rather than a preference. The visual
	 * components a patch asks for are not attached to it -- see
	 * `UCataclysmGroundEffect::PlayFor` -- so they keep playing after the patch
	 * is destroyed, including after a floor change. That is issue #1660 and it
	 * happens today for timed patches, whose stated durations run from 3 to 10
	 * seconds.
	 *
	 * DRAWING FOR THREE MEANS A FLOOR-LASTING PATCH LEAVES AT MOST WHAT THE
	 * MILDEST TIMED ONE ALREADY LEAVES, and under a third of the worst. So this
	 * cannot make #1660 worse, which is checkable rather than asserted.
	 *
	 * IT DOES NOT REMOVE THE OVERHANG. The floor transition is immediate --
	 * `BuildFloor`, `ClearTheFloor`, `PopulateFloor` and `PlaceStairs` run in
	 * one pass and the player is teleported in the same one, and there is no
	 * fade or level load anywhere in this module to hide it behind. The
	 * leftover is visible and bounded, not hidden. Removing it is #1660.
	 */
	static constexpr float FloorDrawSeconds = 3.0f;

	/**
	 * How often a floor-lasting patch asks to be drawn again.
	 *
	 * SHORTER THAN `FloorDrawSeconds` ON PURPOSE, AND TIDYING THE TWO TO MATCH
	 * REINTRODUCES A FLICKER. A drawing that lasts three seconds, re-asked every
	 * three, has the old one ending as the new one begins: any timer jitter, or
	 * simply the order things tick in, leaves a frame with nothing drawn, and a
	 * patch that blinks out once every three seconds is a bug a player would
	 * report. Asking early means the two overlap briefly instead.
	 *
	 * IT DOES NOT WEAKEN THE BOUND ABOVE. What can outlive a floor change is one
	 * DRAWING, so the overhang is bounded by `FloorDrawSeconds`. A shorter
	 * period only ever closes the gap between drawings; it never extends how
	 * long one of them lasts.
	 */
	static constexpr float FloorRedrawSeconds = 2.5f;

	/** Whether it lasts until the floor ends rather than for a stated time. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	bool bLastsTheFloor = false;

	/**
	 * How many times it has asked to be drawn again. Read by tests.
	 *
	 * THE ONLY THING A TEST CAN SEE ABOUT ANY OF THIS. No automation test in
	 * this project can observe a drawn effect: the run passes `-nullrhi` and
	 * Niagara creates no component when `FApp::CanEverRender()` is false. So a
	 * hazard that stopped asking would be invisible in play and silent in the
	 * suite, and this counter plus `UCataclysmGroundEffect::TimesAsked` is what
	 * makes the redraw assertable at all.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	int32 RedrawsAsked = 0;

	/**
	 * Whether this zone can hurt the player: it deals damage, and either it burns everyone or its owner is on the
	 * monsters' side (a creature, a boss, or the floor's shared hazard source). Such a zone is marked on the floor by
	 * `ACataclysmTelegraphMarker::ShowGroundHazard` for as long as it lasts, as well as drawn by `NS_Impact_Ground`.
	 * Ruled by the coordinating session on 2026-12-12, after the owner could not see the Death boss's Soulfall ground
	 * in the packaged game. A zone with no side at all -- a test's caster -- is not marked.
	 */
	bool CanHurtThePlayer() const;

	/** The floor marker drawn for this zone, or null when it can not hurt the player. Read by tests. */
	ACataclysmTelegraphMarker* GetHazardMarker() const;

	/** How wide it is, in centimetres. Its radius when round, half its width when long, its length when a wedge. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	float RadiusCm = 0.0f;

	/**
	 * The far end, in world space. Equal to the actor's own location when round or a wedge.
	 *
	 * The near end is the actor's own location, so a zone is where it says it is
	 * in the outliner and its two ends cannot disagree.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	FVector FarEnd = FVector::ZeroVector;

	/**
	 * How many degrees of a circle a wedge covers, about the actor's own forward from the actor's own location. Nought
	 * for every round and long zone. See `SpawnWedge`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	float WedgeDegrees = 0.0f;

	/** Whether it covers a slice of a circle (`SpawnWedge`). */
	bool IsWedge() const { return WedgeDegrees > 0.0f; }

	/** Whether it covers a path rather than a point. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Ground Zone")
	bool IsLong() const { return !FarEnd.Equals(GetActorLocation()); }

	/** What one tick deals to each enemy inside. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	float DamagePerTick = 0.0f;

	/**
	 * What the FIRST sweep deals to each enemy inside, or negative for the
	 * same as every other sweep. Issue #1686. Set by the skill that left the
	 * zone, from its caster's first-sweep share; a creature's zone and a
	 * floor rule's never set it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	float FirstSweepDamage = -1.0f;

	/**
	 * The skill that left this zone, or none. Issue #1585. Given to every sweep's blow, so its hit notice names the
	 * skill and a kill it makes carries the skill's tags to the killer's rows: ruled 2026-11-01 by the coordinating
	 * session, after the owner's ruling of 2026-09-14 that a kill finished by damage over time is the character's.
	 *
	 * SET BY `UCataclysmSkillTemplate::LeaveAZoneFor`, through which every zone a skill or a row leaves passes. A zone
	 * made by `Spawn`, `SpawnAlong` or `SpawnForTheFloor` alone -- a creature's, a floor rule's -- names none, and
	 * neither does a minion's chaos pool, which no skill left.
	 *
	 * WEAK, as `ACataclysmProjectile::FiringSkill` is, because the zone outlives the use that left it. A skill whose
	 * grant is removed -- the one-use grant `UCataclysmTriggeredSkill::Trigger` makes, a gadget's cast among them --
	 * names nothing once its instance is gone. FOR THAT CASE THE ZONE KEEPS THE SKILL'S TAGS, `SkillTagsItWasLeftWith`,
	 * as a projectile keeps its own (issue #2683). Not a UPROPERTY, as `FCataclysmHitDelivery::Skill` is not: nothing
	 * reflects it.
	 *
	 * IT ONLY NAMES. `UCataclysmSkillEffects::ApplyDirectDamage` reads a delivery's skill to label the effect's
	 * context and for nothing else, so a sweep deals what it dealt before.
	 */
	TWeakObjectPtr<const UGameplayAbility> SkillThatLeftIt;

	/**
	 * The tags of the skill that left this zone, or empty. Issue #2683, ruled by the coordinating session 2026-11-01.
	 * SET BY `UCataclysmSkillTemplate::LeaveAZoneFor` beside `SkillThatLeftIt`, and empty for a zone no skill left.
	 *
	 * TWO READERS, BOTH IDENTITY ONLY (J1): a sweep whose skill has gone hands them to its blow as
	 * `FCataclysmHitDelivery::SkillTagsWithNoSkill`, so its hit and its kill still carry them; and the zone's own
	 * ailment carries them on every sweep, with no skill name (J2), so a kill by that ailment's ticks carries them.
	 */
	FGameplayTagContainer SkillTagsItWasLeftWith;

	/**
	 * The row of the skill that left the zone, captured when it was laid, or None. Issue #2764, slice 2a. Every sweep
	 * credits it (`FCataclysmHitDelivery::SkillRowToCredit`) and the zone's own ailment carries it
	 * (`SkillRowWithNoSkill`), so they credit that skill with what they take from a creature's health even after a
	 * one-use grant -- a gadget's or a trap's cast -- has been removed. None for a zone no levelling skill left.
	 */
	FName SkillRowItWasLeftWith;

	/**
	 * What every sweep multiplies its figure by on a creature: the leaving skill's level factor, read once when the zone
	 * was laid, and 1 for a zone no levelling skill left. Issue #2764, slice 2a (F2), by the design document's row "What
	 * a level does: Multiplies the skill's damage percentage by 1.0567": a skill's ground is priced from its percentage,
	 * as its hit is. APPLIED AT EACH SWEEP, NOT KEPT IN `DamagePerTick`, because the planted sword's `GrowHotter`
	 * rewrites that figure once a second.
	 */
	float LevelFactorOnCreatures = 1.0f;

	/**
	 * The floor rule this zone burns for, or None. Issue #2074. Zones of one rule that
	 * overlap burn a target once a second between them, not once each; see
	 * `ACataclysmFloorHazardSource::MayBurn`. Set by the dungeon game mode on the zones that
	 * damage by themselves: Infernal Rain's patches, Singularity Wells, Hallowed
	 * Groundfall's craters, Divine Wrath's beam, Plague Harbingers' trail patches and
	 * Quarantine Breach's.
	 * None, the default, changes nothing.
	 */
	FName BurnsOnceASecondAs;

	/**
	 * The record of whom this zone and the other patches of its cast last damaged, or none. Earthquake's star
	 * (WAR-HAM-H-1), K2: set by `UCataclysmSkillTemplate::LeaveGroundStarAt` on the centre circle and every fissure of
	 * one cast, so an enemy standing in several of them is damaged once a second between them. Also what tells a
	 * cast's own patches apart: they never merge into each other (K3, `LiveZoneToMergeInto`) and one never ends another
	 * under "You can only have 1 persistent AOE effect active at a time" (K4). None, the default, changes nothing.
	 */
	TSharedPtr<FCataclysmOneCastsSweeps> OneCastsSweeps;

	/**
	 * The record this zone shares with the patches of every cast of one gadget's volley, or none (`FCataclysmVolley`,
	 * 2026-12-21). Asked IN PLACE OF `OneCastsSweeps`: whatever a patch of its own cast damaged is in it too. It keeps
	 * nothing from merging and spares nothing under "only 1 persistent AOE", as `OneCastsSweeps` does: patches of two
	 * casts are two areas, whoever cast them.
	 */
	TSharedPtr<FCataclysmOneCastsSweeps> ItsVolleysSweeps;

	/** How many times it has swept. Read by tests; there is nothing else to see. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	int32 TicksElapsed = 0;

	/** How many enemies the last sweep found. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	int32 LastSweepCount = 0;

	/** Who the last sweep found, so the next can tell who has entered since. As `ACataclysmTerrain` keeps it. */
	TArray<TWeakObjectPtr<AActor>> InsideLastSweep;

	/** The status effect each sweep lays, or an invalid tag for none. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	FGameplayTag AppliedEffect;

	/** How long that effect lasts on whatever the sweep found. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	float AppliedEffectSeconds = 0.0f;

	/** Its size, or zero to take the effect's own designed strength. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	float AppliedEffectMagnitude = 0.0f;

	/** The caster's damage type, deciding which resistance a Shred reduces. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	FName AppliedEffectDamageType;

	/**
	 * Which element's colours this patch is drawn in, or NAME_None for its
	 * owner's. Issues #1820 and #41.
	 *
	 * BEFORE THIS, A PATCH'S APPEARANCE WAS ITS OWNER'S AND NOTHING ELSE.
	 * `BeginPlay` and `Redraw` both passed
	 * `UCataclysmSkillEffects::DamageTypeOf(GetOwner())` straight into
	 * `UCataclysmGroundEffect::PlayFor`, so every patch one owner leaves was the
	 * same colour as every other. That is right for a creature's zones and for a
	 * floor rule that places one kind of hazard, and it cannot express a rule
	 * that places two kinds a player is meant to tell apart.
	 *
	 * IT IS ONLY THE APPEARANCE AND NOT THE DAMAGE, which matters because the
	 * value is a damage type name. Nothing reads this to decide what a hit is
	 * met by: that is `DamageType` below, or the owner's type when that is unset.
	 * So a patch drawn in one element's colours still deals its own type's
	 * element, and a patch that deals nothing -- `DamagePerTick` of zero and no
	 * curse, which `Sweep` returns early on -- never asks about an element at all.
	 *
	 * ONE FLOOR HAS ONE HAZARD SOURCE, which is the other half of why this is per
	 * zone. `ACataclysmFloorHazardSource::ForFloor` answers the same actor for
	 * every rule on the floor, so nothing held on that actor can say which rule
	 * placed a patch. Until issue #1924 its one type field was written by three
	 * rules and read by every patch, so a patch's colour could be changed by a
	 * later rule placing something else. A value held on the patch cannot be.
	 *
	 * NAME_None RATHER THAN A FLAG, so the unset state and "draw it untyped" are
	 * the same request. `UCataclysmElementVisuals::ColoursFor` answers false for
	 * NAME_None and leaves the system's authored white, and
	 * `UCataclysmSkillEffects::DamageTypeOf` answers NAME_None for a player, so a
	 * player's zone drew white before this existed.
	 *
	 * A PLAYER'S SKILL'S OWN GROUND IS GIVEN ONE SINCE ISSUE #818, and that is the
	 * case this field's "only the appearance" matters most for. The skill's type
	 * comes here through `SpawnAlong`, from
	 * `UCataclysmGroundEffect::DamageTypeFor` -- the owner first, then the skill --
	 * and `DamageType` is left unset, so the ground is drawn in its skill's colours
	 * and its damage stays untyped, as only an enemy's damage is typed (ruled
	 * 2026-08-12). A zone a row gives a skill already drew in the skill's type,
	 * through `DamageType`. A minion's chaos pool and every other zone a player
	 * owns are unchanged.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	FName DrawnAsType;

	/** Draw nothing of this ground, now or later: what laid it shows it itself. A warning on ground that hurts stays. */
	void LeaveUndrawn();
	/** Draw this ground with this effect from now on, in place of the flames its damage type's ground is drawn with. */
	void DrawWith(const TCHAR* SystemPath);
	/** What it burns with, for Demonic's ground: null for every other type's, and where a skill gave it flames of its own. */
	class ACataclysmBurningFloor* GetBurningFloor() const;
	/** The same for ground of Death, War and the Void: what the floor has become. */
	class ACataclysmHurtingFloor* GetHurtingFloor() const;
	/** What the floor becomes, where whoever left this ground has more to say than its damage type does. */
	void LieAs(ECataclysmFloorKind Kind);
	/** What the floor under it is drawn as, which goes along when it moves. See `ACataclysmGroundLook::OpenUnder`. */
	TArray<TWeakObjectPtr<class ACataclysmGroundLook>> LooksUnderIt;

	/**
	 * Show it as these, which `FCataclysmSkillVisuals::BeginStanding` began at its place, in place of the flames. They go along when it moves
	 * and end when it does. Nothing changes when none of them could begin.
	 */
	void ShowAs(TArray<TWeakObjectPtr<UObject>>&& Begun);

	/** Whoever comes into it shows the curse it lays, as the skill that left it shows that (`ECataclysmVisualMoment::Cursed`): Smoke Bomb's cloud. */
	void ShowItsCurse() { bShowsItsCurse = true; }
	bool bShowsItsCurse = false;
	TArray<TWeakObjectPtr<UObject>> ShownAs;

	/** Back to its flames when what it was shown as was ended to make room for a newer one: ground that hurts is always seen. ASKED AT EACH
	 *  PULSE and not every frame. Ruled 2026-12-23. */
	void ShowItsFlamesAgain();
	const TCHAR* DrawnWith = nullptr;

	/**
	 * Which of the defender's resistances this patch's damage is met by, or
	 * NAME_None for its owner's. Issue #1924.
	 *
	 * SET BY A DUNGEON FLOOR RULE, FROM ITS ROW. A floor's patches all belong to the
	 * floor's one hazard source, which carries no type, so the rule that places a
	 * patch says what it deals by passing its row's `CataclysmType`. A patch placed
	 * by another rule afterwards cannot change it.
	 *
	 * NAME_None FOR EVERY OTHER PATCH, whose owner types it as before: a creature's
	 * burning ground deals the creature's element and a player's deals none.
	 * `Sweep` puts this on each blow's delivery, where
	 * `UCataclysmSkillEffects::ApplyTypedSpec` prefers it to the owner's, and
	 * `TypeItIsDrawnAs` draws the patch in it when `DrawnAsType` is unset.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	FName DamageType;

	/**
	 * Which element's colours this patch is actually drawn in.
	 *
	 * ONE FUNCTION FOR THE TWO PLACES THAT DRAW. `BeginPlay` draws once and
	 * `Redraw` draws again every few seconds for a floor-lasting patch; the two
	 * deciding separately is how a patch could change colour partway through its
	 * life without anything reporting it.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Ground Zone")
	FName TypeItIsDrawnAs() const;

	/**
	 * What the owner's health regeneration is multiplied by while it stands in
	 * this patch. One for every patch but Blood Pyre's.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	float OwnersRegenerationScale = 1.0f;

	/**
	 * How much less of each heal reaches a character of the side `HealingLessReachesTeamId` names (the players' side,
	 * unless a player left it) standing in this patch, in percent. Death's
	 * Lingering Decay: "Enemies leave behind necrotic zones that reduce healing to players standing in them". Written
	 * 2026-11-24, ahead of its window; nought for every other patch.
	 *
	 * NOT APPLIED BY THE SWEEP. A heal asks for it when it arrives, through
	 * `UCataclysmEnemyModifiers::LingeringDecayHealingLessPercentAt`, which walks the patches as
	 * `RegenerationScaleFor` above does. So the cut holds exactly while the character stands inside, needs no status
	 * effect, and outlives the creature that left the patch for the patch's own life. The status the player's effects
	 * list shows, `Status.Debuff.LingeringDecay` (the Debuffs sheet's row since 2026-11-25), is laid for display by
	 * `UCataclysmEnemyModifiers::TimedStep` and decides nothing.
	 */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	float HealingLessPercentInside = 0.0f;

	/**
	 * The side whose healing `HealingLessPercentInside` cuts, as `FGenericTeamId::GetId` gives it. Nought, the players'
	 * side (`ECataclysmTeam::Players`), unless the zone was left by a wearer of the players' side, whose zone cuts the
	 * creatures' healing instead: issue #2899 (2026-11-26), every enemy modifier works on any wearer. Written by
	 * `UCataclysmEnemyModifiers::TimedStep` beside the cut; read by `LingeringDecayHealingLessPercentAt`.
	 */
	uint8 HealingLessReachesTeamId = 0;

	/**
	 * Which of the Void's enemy modifiers left this patch, or `None`, which is every other patch. A player standing in a
	 * corrupted one can use only the basic attack: `FCataclysmVoidModifiers::LockOn`. 2026-12-22.
	 */
	ECataclysmVoidGround VoidGround = ECataclysmVoidGround::None;

	/**
	 * The floor owns this patch from now on (`ACataclysmFloorHazardSource`), so it goes on hurting the player's side for the
	 * rest of its time when the creature that left it is gone. A patch whose owner is gone deals nothing, and one whose owner
	 * was taken as a thrall would hurt the thrall's enemies. FOR A PATCH THAT STATES ITS OWN `DamageType`, because the floor
	 * has none. A floor's patch deals a floor rule's blow (`Sweep`). 2026-12-22, the Void's rifts and corrupted patches.
	 */
	void BelongToTheFloor();

	/** Whether this point falls inside this patch. Read by tests. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Ground Zone")
	bool Covers(const FVector& Point) const;

	/** The ground it covers, seen from above. */
	struct FCataclysmBurningShape ShapeOnTheFloor() const;

	/**
	 * Turn every projectile inside this zone toward its centre, up to this many degrees a second; zero turns none.
	 * Singularity Wells' "pull ... projectiles toward them". Issues #1605 and #41.
	 *
	 * A ZONE WITH A PULL IS REGISTERED, AND A PROJECTILE READS ONLY THE REGISTER. `ACataclysmProjectile::Step` asks
	 * `ProjectilePullZones` every sub-step rather than searching the world, so the cost of a flight is the number of
	 * pulling zones -- three at most, Singularity Wells' cap -- and not the number of actors on the floor. A zone
	 * leaves the register when its pull is set to zero or when it ends play.
	 */
	void SetProjectilePull(float DegreesPerSecond);

	/** This zone's turn on projectiles, in degrees a second. */
	float ProjectilePullDegreesPerSecond() const { return ProjectilePullDegrees; }

	/** Every zone, in any world, that turns projectiles. A reader skips those of another world and those gone. */
	static const TArray<TWeakObjectPtr<ACataclysmGroundZone>>& ProjectilePullZones() { return PullZones; }

	/** Burn everything standing in it now. Called on a timer, and by tests. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Ground Zone")
	void Sweep();

	/**
	 * Draw every enemy of its owner standing inside this patch toward its centre, at this many centimetres a second;
	 * nought draws nobody. The Void Staff's Gravity Well (2026-12-21), the skill parameter `GroundPullSpeed`. A pull on
	 * enemies, where `SetProjectilePull` above turns projectiles.
	 *
	 * A STEADY DRAW IS NOT A SHOVE, the owner's ruling of 2026-12-21: the rule that halves each displacement inside 5
	 * seconds does not apply, as it does not to a Void dungeon's wells
	 * (`ACataclysmDungeonGameMode::StepSingularityWells`), which draw the player at the same speed. So it takes no share
	 * of that rule either: a shove landed inside the well goes its full distance.
	 *
	 * THIS TURNS TICKING ON, as `TravelAt` does and for its reason: a patch that draws nobody does not tick.
	 */
	void PullEnemiesAt(float CentimetresPerSecond);

	/** How fast this patch draws enemies toward its centre, in centimetres a second. Nought for almost every patch. */
	float PullsEnemiesCmPerSecond() const { return EnemyPullPerSecond; }

	/**
	 * Move this patch toward where its owner aims, at this many centimetres a second along the ground, no further than
	 * `WithinCm` from the owner; nought moves it nowhere. The Void Staff's Gravity Well, for a row of
	 * `UCataclysmSkillTemplate::GroundFollowsAimStat` (2026-12-23). The aim is asked each frame of the owner's own controller, so
	 * ground a trap or a gadget laid follows it too, and ground of an owner with no player's controller stays where it is.
	 */
	void FollowTheAimAt(float CentimetresPerSecond, float WithinCm);

	/** How fast this patch follows its owner's aim, in centimetres a second. Nought for almost every patch. */
	float FollowsAimCmPerSecond() const { return AimFollowPerSecond; }

	/** Make this patch `InRadiusCm` wide where it stands, and draw it again at that size. Never narrower. */
	void WidenTo(float InRadiusCm);

	/**
	 * What this patch does where its middle is as it ends: `ClosesNow` calls it once, when its time is up or when a newer
	 * area ends it under "only one persistent area". NOT WHEN IT IS MERGED INTO A NEWER PATCH, which goes on in its place, nor
	 * when its floor is left. Gravity Well's skill enchantment, `UCataclysmSkillTemplate::GroundClosesPercentStat`.
	 */
	TFunction<void(const FVector&)> AsItEnds;

	/**
	 * WHAT IS SEEN OF THAT: `Shows` is asked `SecondsBefore` its time is up, with its middle and how long there is still to go, or with nought as it ends when
	 * that came sooner. What it answers goes along when this patch moves, and ends by itself. MADE LONGER MEANWHILE, it is ended and asked for again (`LastFor`).
	 */
	void ShowItClosing(float SecondsBefore, TFunction<TArray<TWeakObjectPtr<UObject>>(const FVector& Middle, float InSeconds)> Shows);

	/** WHAT IS SEEN BEHIND IT AS IT FOLLOWS THE AIM: asked each time its middle has come `DrawnEveryCm` farther, with where that was and where it is. */
	TFunction<void(const FVector& Was, const FVector& Is)> AsItFollows;
	static constexpr double DrawnEveryCm = 75.0;

	/** The middle of this patch: its place for a round one, half way along for a long one. */
	FVector Centre() const { return (GetActorLocation() + FarEnd) * 0.5f; }

	/** The enemies of `Of` that stand in this patch, by its own shape: a circle, a line or a wedge. */
	TArray<AActor*> EnemiesInside(const AActor& Of) const;

	/** Do what `AsItEnds` says, once. Nothing for a patch that has none. */
	void ClosesNow();

	/**
	 * One step of the draw, and how many enemies it moved. Never past the centre, along the ground, and swept, so a wall
	 * or a body in the way stops it. Public so a test can drive it, for the reason `TravelStep` gives.
	 *
	 * AN ENEMY INSIDE TWO SUCH PATCHES IS DRAWN BY THE ONE WHOSE CENTRE IS NEARER, once, as the dungeon's wells do it.
	 *
	 * WHAT STILL STOPS OR SLOWS IT, a judgement: what stops or shortens any pull but the halving rule. An enemy immune to
	 * displacement is not moved, nor one above the health ceiling its owner's drawback sets on crowd control; crowd
	 * control resistance slows the draw by its share. It staggers nobody and raises no crowd control event, because it
	 * would raise one every frame.
	 *
	 * IT DOES COUNT AS MOVING EACH ENEMY IT DRAWS, one already at the centre included, for the Singularity's tree, which
	 * pays at most once a second for each (`UCataclysmSkillEffects::NoteEnemyMoved`, 2026-12-21). The number answered
	 * here is still how many it really moved.
	 */
	int32 PullStep(float StepSeconds);

	/**
	 * Make this patch travel, in centimetres per second along each axis.
	 *
	 * WHAT ASKS FOR IT: Swarm of Locusts' swarm, Divine Wrath's beam and the
	 * skills whose patch sweeps along the ground. Issue #1649.
	 *
	 * ZERO MEANS IT STAYS WHERE IT WAS PUT, which is every patch in the game
	 * before this and every one after it that does not ask otherwise.
	 *
	 * THIS TURNS TICKING ON, as `FollowItsOwnerAt`, `FollowTheCreature` and
	 * `PullEnemiesAt` do. A patch that asks for none of the four does not
	 * tick, for the reason the constructor gives: it finds who is standing in
	 * it on a timer a second apart, and ticking would ask sixty times as often
	 * for the same answer.
	 */
	void TravelAt(const FVector& CentimetresPerSecond);

	/**
	 * Move the patch by one step of travel. Does nothing if it does not travel.
	 *
	 * PUBLIC SO A TEST CAN DRIVE IT, which is not a style choice: automation
	 * tests build a world with `UWorld::CreateWorld` and never tick it, so a
	 * patch that moved only from `Tick` could not be tested at all. Every
	 * repeating thing in this project exposes its one repetition the same way
	 * -- `Sweep` above, `ACataclysmProjectile::Step`, `SwingOnce`, `Pulse`.
	 *
	 * IT CARRIES THREE THINGS AND NOT ONE. The actor, the far end, and the
	 * visual effects. See the definition for why each has to be moved by hand.
	 */
	void TravelStep(float StepSeconds);

	/**
	 * Make this patch follow the character who left it, at this percent of that character's walking speed. Nought:
	 * it stays. Ruled 2026-10-06: "Your persistent AOE zones follow you as you move at 50% of your movement speed".
	 *
	 * IT MOVES TOWARD WHERE ITS OWNER STANDS AND STOPS ON REACHING THEM. A lane keeps its shape and is moved by its
	 * near end, which is where this actor is.
	 *
	 * THIS TURNS TICKING ON, as `TravelAt` does and for its reason: a patch that stays does not tick.
	 */
	void FollowItsOwnerAt(float PercentOfTheOwnersSpeed);

	/**
	 * Move the patch by one step of following. Does nothing if it does not follow. Public so a test can drive it,
	 * for the reason `TravelStep` gives.
	 */
	void FollowStep(float StepSeconds);

	/**
	 * The walking speed a following patch reads for its owner, in centimetres a second.
	 *
	 * THE FIGURE THE CHARACTER'S OWN MOVEMENT COMPONENT HOLDS NOW, `MaxWalkSpeed`. The player writes its speed
	 * there after every modifier, and a creature writes its designed speed there after what hastes and slows it,
	 * so one read serves a player and a creature alike. AN OWNER THAT IS NOT A CHARACTER HAS NO SPEED AND ANSWERS
	 * NOUGHT, so its patches stay where they were left.
	 */
	static float WalkSpeedOf(const AActor* Who);

	/**
	 * Make this patch follow `Creature`, whoever left it: Vesselstep's skill enchantment, "Vesselstep's burning ground
	 * follows the creature you traded with for its 4 seconds" (DEM-STF-M-6, 2026-12-21). It stands under the creature at
	 * every step, however fast the creature moves, and stays where the creature last stood once it dies or is gone. It
	 * comes before `FollowItsOwnerAt`: a patch told to follow a creature is not also drawn toward its owner, while that
	 * creature lives or after it is gone. Turns ticking on, as `TravelAt` does. Null: it follows nobody.
	 */
	void FollowTheCreature(AActor* Creature);

	/** The creature this patch follows, or null. See `FollowTheCreature`. Read by tests. */
	TWeakObjectPtr<AActor> FollowsCreature;

	/** The percent of its owner's walking speed at which this patch follows them. Nought: it does not. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground")
	float FollowsItsOwnerAtPercent = 0.0f;

	/**
	 * Move the actor, its far end and its visual effects by one offset. What `TravelStep` and `FollowStep` share;
	 * see `TravelStep`'s definition for why each of the three is carried by hand.
	 */
	void MoveBy(const FVector& Delta);

	/**
	 * How far along each axis this patch moves in a second. Zero: it does not.
	 *
	 * IN CENTIMETRES BECAUSE EVERY DISTANCE IN THIS FILE IS. `RadiusCm` above
	 * and `AuraRadiusCm` beside it are both centimetres, and one file mixing
	 * units is how a patch ends up a hundred times too fast.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground")
	FVector TravelPerSecond = FVector::ZeroVector;

	/** How far this patch has travelled in total, in centimetres. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground")
	float TravelledCm = 0.0f;

	/**
	 * Whether this zone is NOT one of its owner's persistent areas, so the rules about "your persistent AOE zones" pass
	 * it by: `target_in_your_zone` does not count an enemy standing in it, and "You can only have 1 persistent AOE effect
	 * active at a time" does not end it. Built 2026-10-19 for Chronomancer's Time-Lock's temporal rift, a zone its
	 * owner's set bonus places and no skill of its owner left (`UCataclysmTimeLockRift`). False for every other zone.
	 */
	UPROPERTY(Transient)
	bool bIsNotAPersistentArea = false;

	/**
	 * Make this zone last `Seconds` from now, and be drawn for them: its life span set again, the drawings it asked
	 * for ended and one asked for the new length. Built 2026-10-19 for the temporal rift, which lengthens for each
	 * enemy it catches (`UCataclysmTimeLockRift`). A zone that lasts the floor, and nought or less, are refused.
	 *
	 * ENDED AND DRAWN AGAIN, NOT A SECOND DRAWING ON TOP. A drawing is told its length when it is asked for and cannot
	 * be told again, so a second drawing for the added seconds alone would draw the patch twice over until the first
	 * ended.
	 */
	void LastFor(float Seconds);

	/** The seconds the deaths in its owner's aura have added to it (`UCataclysmAuraSkill::LengthenRunningSupport`). */
	float SecondsAddedByDeaths = 0.0f;

	/**
	 * MERGE AND GROW. The owner's ruling of 2026-12-06 on overlapping ground of one skill, chosen from the options put
	 * to them: "Merge and grow" -- "A new patch on an existing one of the same skill makes it bigger and restarts its
	 * timer, up to a cap". Their earlier line: "instead of stacking each instance adds aoe". The figures below were
	 * ruled by the coordinating session the same day. `docs/DECISIONS.md` carries the entry and the research.
	 *
	 * WHAT MERGES WITH WHAT. A new patch merges into a live patch of the same owner and the same `MergesAs` key when the
	 * new patch's centre -- a line's midpoint -- lies inside the live one. A line merges only into a line and a circle
	 * only into a circle, so a line that only crosses another, and a line laid over a circle, merge with nothing.
	 * Where the centre lies inside two, the patch merges into the one whose own centre is nearest.
	 *
	 * HOW. The new patch is laid exactly as it would be with nothing beneath it, so it carries the newest cast's
	 * figures, chances, credited row, drawing, centre or path, and full duration. It then takes over the earlier patch
	 * (`TakeOverFrom`): one more merge, its radius grown, the earlier patch's sweep timing and who stood in it, and the
	 * earlier patch removed. So the damage a sweep deals never grows, and an enemy under merged casts is swept once a
	 * second, as under one.
	 */

	/** How much area each merge adds, as a share of the newest patch's own area: +50%. Ruled 2026-12-06. */
	static constexpr float AreaAddedPerMerge = 0.5f;

	/**
	 * The most area merging can add, as a share of the newest patch's own area: +100%, reached on the second merge.
	 * Ruled 2026-12-06, anchored on Path of Exile 2's Encroaching Ground, whose ground grows "up to a maximum of 100%"
	 * increased area.
	 */
	static constexpr float MostAreaAddedByMerging = 1.0f;

	/**
	 * What a patch's radius is multiplied by after this many merges: the square root of one plus the area added, so
	 * 1 with none, about 1.22 after one, and about 1.41 after two or more.
	 */
	static float RadiusScaleAfterMerges(int32 Merges);

	/**
	 * Which patches this one merges with: the skill and the source that laid it, or none, which never merges. Set by
	 * `UCataclysmSkillTemplate::LeaveAZoneFor` from its caller's key: a skill's row and whether its own ground or which
	 * row's zone stat laid it; the lingering rot of a detonation; a minion's chaos pool. None for every zone made by
	 * `Spawn`, `SpawnAlong` or `SpawnForTheFloor` alone: a creature's ground and a floor rule's.
	 */
	FName MergesAs;

	/** How many earlier patches this one has taken over, counting those they had taken over. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Ground Zone")
	int32 MergesTaken = 0;

	/**
	 * The live patch a new one of this owner and key, laid from `Start` to `End`, merges into, or null. Never a patch
	 * of an owner on the monsters' side: ruled 2026-12-06, enemy ground and floor ground are untouched. Never a patch
	 * that lasts the floor or is none of its owner's persistent areas. Never a patch of the cast `NotOfCast` names:
	 * Earthquake's star (WAR-HAM-H-1), K3, accepted 2026-12-10, so the fissures of one cast stay a star however wide
	 * area increases make them, and merge only into patches an earlier cast laid.
	 */
	static ACataclysmGroundZone* LiveZoneToMergeInto(const AActor* Owner, FName Key, const FVector& Start,
													 const FVector& End, const FCataclysmOneCastsSweeps* NotOfCast = nullptr);

	/**
	 * Take over `Earlier`, which this newly laid patch merges into: one more merge than it had taken, this patch's own
	 * radius grown by `RadiusScaleAfterMerges`, the earlier patch's sweep timing and who stood in it last, and its
	 * sweep count, so a first sweep's own figure is not dealt again. Then the drawing is asked for again at the grown
	 * size and the earlier patch is destroyed, which ends its drawing.
	 */
	void TakeOverFrom(ACataclysmGroundZone* Earlier);

	/**
	 * Go on where `Earlier` was: who stood in it last, how many sweeps it had made and when its next one is due, and
	 * `Earlier` sweeps no more. Nothing of its size, and it is not destroyed. A part of `TakeOverFrom`, and all that a
	 * gadget's aura takes over when it lays its ground again (`ACataclysmMinion::TakeItsAurasGround`, 2026-12-23).
	 */
	void KeepTheSweepsOf(ACataclysmGroundZone* Earlier);

protected:
	virtual void BeginPlay() override;

	/** Drives `TravelStep` in play. Only ever enabled on a patch that travels. */
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Called only when a life span runs out, which is what makes it useful.
	 *
	 * IT IS THE ONLY WAY TO TELL THE TWO ENDINGS APART. A patch whose life
	 * span expires and a patch destroyed by something else both arrive at
	 * `EndPlay` with the reason `Destroyed`, so the reason cannot separate
	 * them. `AActor::LifeSpanExpired` is virtual and the engine calls it from
	 * the life span timer and from nowhere else, so overriding it records the
	 * one case where the drawings should be left to finish.
	 */
	virtual void LifeSpanExpired() override;

	/**
	 * End the drawings unless this patch finished its own life. Issue #1660.
	 *
	 * THE RULE IS "EXPIRED, OR ANYTHING ELSE", NOT "FLOOR CHANGE OR EXPIRY",
	 * AND THAT IS DELIBERATE. A floor change is the case that was reported, but
	 * a patch cut short for any other reason has the same problem: its owner
	 * dies, a level is torn down, something calls Destroy. The recorded reason
	 * for leaving drawings detached is about a timed effect finishing its own
	 * life and says nothing about one cut short. A patch that disappears
	 * leaving fire burning where it was is the bug in every one of those cases.
	 *
	 * So do not add a second condition narrowing this to floor changes. There
	 * is one case where the drawings are left alone and it is the expiry above.
	 */
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/**
	 * An empty root so the actor has a position at all.
	 *
	 * NOT DECORATION. An actor whose components are all non-scene components has
	 * no root component, and an actor with no root component reports its
	 * location as the world origin however it was spawned. This class had no
	 * components at all, so every patch of burning ground in the project swept
	 * around (0,0,0) rather than around where the skill left it. It carries no
	 * collision: a zone finds who is standing in it by overlapping the world, so
	 * nothing ever needs to overlap the zone itself.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Ground Zone")
	TObjectPtr<USceneComponent> Anchor;

private:
	/** See `SetProjectilePull`. */
	float ProjectilePullDegrees = 0.0f;

	/** The register `ProjectilePullZones` answers. */
	static TArray<TWeakObjectPtr<ACataclysmGroundZone>> PullZones;

	/** See `PullEnemiesAt`. */
	float EnemyPullPerSecond = 0.0f;

	/** See `FollowTheAimAt`. */
	float AimFollowPerSecond = 0.0f;
	float AimFollowWithinCm = 0.0f;
	/** Where its middle was when `AsItFollows` was last asked. */
	TOptional<FVector> FollowedFrom;

	/** See `ShowItClosing`. */
	void AskWhetherItCloses();
	/** Ends what is seen of its end, so that it can be asked for again: its time was made longer, or a newer patch goes on in its place. */
	void CloseNothingYet();
	TFunction<TArray<TWeakObjectPtr<UObject>>(const FVector&, float)> ShowsItClosing;
	float ClosingIsSeenBefore = 0.0f;
	bool bIsSeenToClose = false;
	TArray<TWeakObjectPtr<UObject>> SeenClosing;
	FTimerHandle ClosingTimer;

	/** Every patch that draws enemies, in any world, so `PullStep` finds the nearest centre without a world search. */
	static TArray<TWeakObjectPtr<ACataclysmGroundZone>> EnemyPullZones;

	/** Whether another patch that draws enemies covers `Point` and has its centre nearer to it than this one's. */
	bool AnotherPullIsNearer(const FVector& Point) const;

	/** Tick only while something here needs every frame: travelling, following its owner or a creature, or drawing enemies in. */
	void TickOnlyWhileNeeded();

	/**
	 * Ask to be drawn again, so a floor-lasting patch does not go invisible.
	 *
	 * ONLY A FLOOR-LASTING PATCH RUNS THIS. A timed one is drawn once, for its
	 * whole life span, exactly as before.
	 */
	void Redraw();

	/** A timed patch's lifetime is SetLifeSpan; the sweep needs its own timer. */
	FTimerHandle SweepTimer;

	/** True while `Sweep` runs, so `KeepTheSweepsOf` tells a sweep under way from one that is due and not yet made. */
	bool bIsSweeping = false;

	/**
	 * The drawings this patch asked for, so it can end them if it is cut short.
	 *
	 * WEAK, BECAUSE THIS PATCH DOES NOT OWN THEM. The engine outers each
	 * component to the world settings actor and each destroys itself when its
	 * time is up, so one being gone already is the ordinary case rather than an
	 * error -- and a raw pointer would dangle every time a drawing finished on
	 * its own schedule.
	 *
	 * NOT A `UPROPERTY`, because Unreal Header Tool refuses a container of weak
	 * pointers as a Blueprint type and a weak pointer needs no garbage
	 * collection tracking of its own. `ACataclysmTerrain::InsideLastSweep`
	 * carries the same note for the same reason.
	 *
	 * EMPTY IN EVERY AUTOMATION TEST. Niagara makes no component when
	 * `FApp::CanEverRender()` is false and the run passes -nullrhi, so what a
	 * test sees is the decision to end them rather than the ending.
	 */
	TArray<TWeakObjectPtr<UNiagaraComponent>> Drawings;

	/** The floor marker drawn for a zone that can hurt the player (`CanHurtThePlayer`). Owned by this zone, moved
	 *  with it, redrawn when it grows, and taken away in `EndPlay`. */
	TWeakObjectPtr<ACataclysmTelegraphMarker> HazardMarker;

	/** Lights the floor it lies on, or lights it anew at its new size. Ground that is no fire is left as it is. */
	void BurnTheFloor();
	/** The same at the next moment, when whoever laid this has said how it is drawn: `DrawWith`, `ShowAs` and `LeaveUndrawn` come after its beginning. */
	void BurnTheFloorSoon();
	TWeakObjectPtr<class ACataclysmBurningFloor> BurningFloor;
	/** What the floor is made to look like, or `OfItsType` where it burns or another drawing shows it. */
	ECataclysmFloorKind FloorItLies() const;
	void LayTheFloor(ECataclysmFloorKind Kind);
	TWeakObjectPtr<class ACataclysmHurtingFloor> HurtingFloor;
	ECataclysmFloorKind FloorKind = ECataclysmFloorKind(0);
	bool bBurnsSoon = false;

	/** Take away any marker this zone has, and draw one at its present place and size if it can hurt the player. */
	void MarkTheHazard();

	/** `UCataclysmGroundEffect::PlayFor` for this zone for `Seconds`, or nothing for ground that can hurt the player,
	 *  which the floor marker draws instead. */
	TArray<TWeakObjectPtr<UNiagaraComponent>> AskForTheImpactDrawing(float Seconds) const;

	/** Whether a life span ran out, rather than something else ending it. */
	bool bExpiredNaturally = false;

	/** Only a floor-lasting patch uses this. See `Redraw`. */
	FTimerHandle RedrawTimer;
};
