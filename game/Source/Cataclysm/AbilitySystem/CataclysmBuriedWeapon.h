// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "CataclysmBuriedWeapon.generated.h"

class ACataclysmProjectile;
class UStaticMeshComponent;
class USceneComponent;

/**
 * A weapon left in a creature, which tears free when it dies and buries itself
 * in the next one.
 *
 * WHAT ASKS FOR IT. The Axe's Harrower: "bury a burning axe in an enemy up to 10
 * meters away, setting them alight. The axe stays where it lands. When that
 * enemy dies it tears free and buries itself in the nearest living enemy within
 * 10 meters, and it goes on doing so until nothing is left in reach." Its row
 * writes `OnDeath=Leap` and `OnDeathRange=10`, and nothing read either.
 *
 * A SEPARATE COMPONENT FROM `UCataclysmCurseSpread`, WHICH IT SITS BESIDE.
 * Both are set off by the same death and both reach for the nearest enemy, and
 * there the resemblance stops: that one copies whatever tags its host happens to
 * carry and applies no damage, while this one carries a damage figure, the
 * firing skill's own tags and its identity, and deals a blow. Folding them into
 * one component with a mode would put two payloads on one object and make every
 * reader check which was in use.
 *
 * IT MOVES ITSELF ON RATHER THAN BEING RESPAWNED. When the axe leaps, it marks
 * its new host with the same numbers, which is what "goes on doing so until
 * nothing is left in reach" means. It stops when nothing is in range, and there
 * is nothing else to stop it -- the row states no limit and neither does this.
 *
 * ONE PER ACTOR, REFRESHED RATHER THAN ADDED TO, the same shape as the
 * one-stack rule the design states for ailments and damage over time.
 *
 * WHAT ISSUE #2872 CHANGED. The owner, playtesting on 2026-11-24: "I don't
 * think the axe skill, Harrower, is actually working." The leap was built and
 * ran in play -- the log's "HIT OUT: ranged attack" lines with Harrower's own
 * sent figure are its blows, named so because a leap carries no skill object
 * (ruled 2026-10-22, #2465) -- but three things hid it or cut it short:
 *
 * - ITS ONLY LINE WAS VERBOSE, which the log never prints. Each burial, each
 *   leap and each stop now says so at Display, under `LogPrefix`.
 * - NOTHING WAS DRAWN. The axe is now drawn in the creature it is buried in,
 *   when the weapon's mesh loads (`DrawnWeapon`), and leaves the body it tears
 *   out of.
 * - A LEAP THAT KILLED ITS NEW HOST ENDED THE CHAIN. The new host's death was
 *   recorded inside the leap's own blow, before the axe was in it, so nothing
 *   tore free and the axe stayed in a corpse. With Harrower's blow against an
 *   ordinary creature that was most leaps. Now the axe tears free of a host its
 *   own leap killed and goes on, "until nothing is left in reach".
 */
UCLASS(ClassGroup = (Cataclysm), meta = (BlueprintSpawnableComponent))
class CATACLYSM_API UCataclysmBuriedWeapon : public UActorComponent
{
	GENERATED_BODY()

public:
	/**
	 * Leave a weapon in this creature, or refresh the one already in it.
	 *
	 * @param Target          the creature it is buried in
	 * @param Caster          who threw it, credited with what it deals
	 * @param RangeCm         how far it reaches for its next host
	 * @param InDamagePercent what each blow deals, as percent of weapon damage
	 * @param InSkillTags     the firing skill's tags, so its blows scale and are
	 *                        mitigated the way that skill's blows should be
	 * @param bInBurns        whether it sets what it strikes alight
	 * @param InCastBy        the actor the throwing use was cast from, when its caller named one: a skill gadget,
	 *                        carried into every later blow. Ruled 2026-10-16, skill gadgets stack 2 (P5). A WEAK
	 *                        POINTER KEPT AS IT CAME, so a skill trap already used up is still named by its identity
	 *                        (ruled 2026-10-21, #2462): its `Get` answers null, and the identity is what the trap's
	 *                        player finds its used-up trap by.
	 * @param InSkillRow      the throwing skill's row, captured while it was there, or None. Issue #2764, slice 2a:
	 *                        every leap and its burn carry it, so they scale by that skill's level and credit it
	 * @return the component, or null if the creature cannot take one
	 */
	static UCataclysmBuriedWeapon* BuryIn(AActor* Target, AActor* Caster,
										  float RangeCm, float InDamagePercent,
										  const FGameplayTagContainer& InSkillTags,
										  bool bInBurns,
										  const TWeakObjectPtr<AActor>& InCastBy = TWeakObjectPtr<AActor>(),
										  FName InSkillRow = NAME_None);

	/**
	 * Tear free of a dying creature and bury in the nearest living enemy.
	 *
	 * CALLED FROM `UCataclysmSkillEffects::MarkDead`, the one place a death is
	 * recorded for the player and every creature, so an axe comes free whether
	 * its host was killed by a blow, by a burn or by a patch of burning ground.
	 *
	 * IT RUNS BEFORE THE DEATH IS RECORDED, so the dying creature is still an
	 * ordinary target to the search and is excluded by name instead.
	 *
	 * AND IT GOES ON FROM A HOST ITS OWN BLOW KILLED. Issue #2872. That host's
	 * death is recorded inside the blow, before the axe is in it, so it tears
	 * nothing free itself; this goes on from it at once, to the nearest living
	 * enemy within reach of it, until a host survives the blow or nothing is in
	 * reach. Every creature whose death is tearing this axe free at the moment is
	 * left out of every search, by name, because none of them is recorded dead
	 * yet; and a death already tearing an axe free is not torn again, which is
	 * what stops a second axe in a host this one killed leaping back into a
	 * creature still dying further up the same chain.
	 *
	 * WHERE IT STOPS, it stays: in the last body it reached, drawn there, and
	 * destroyed with it. A leap takes it out of the body it left.
	 *
	 * @return whether it found a new host
	 */
	static bool LeapFromDying(AActor* Dying);

	/**
	 * What every line this writes to the log begins with, at Display. Issue #2872:
	 * "BURIED WEAPON: Harrower's weapon tore free of ... and struck ...". One line
	 * when it is buried by a throw, one for each leap, and one where it stops.
	 */
	static const TCHAR* const LogPrefix;

	/**
	 * THE SPLIT, a skill enchantment's, ruled by the coordinating session 2026-12-10 for the Harrower (DEM-AXE-S-1, "When
	 * the enemy holding your Harrower dies, the axe splits and buries itself in the 2 nearest enemies, each split dealing
	 * 40% less damage") and Hungering Soul (DTH-WND-H-1, "When its host dies, your Hungering Soul splits and flies into
	 * the 2 nearest enemies, up to 4 souls at once"). Each is read where the throw buries the weapon
	 * (`UCataclysmProjectileSkill::BuryInStruck`), with the throwing skill's tags, as the LARGEST of its rows rather than
	 * their sum, and carried through every leap, as `KillFervour` is. No gameplay attribute and no base.
	 *
	 * `buried_weapon_split_hosts`: how many hosts the weapon goes into when its host dies, nearest first. 1 when no row
	 * gives it, which is the leap every weapon made before.
	 */
	static const TCHAR* const SplitHostsStat;

	/** `buried_weapon_split_less_percent`: how much less each split deals than the weapon it split from, 0 to 100. */
	static const TCHAR* const SplitLessPercentStat;

	/**
	 * `buried_weapon_most_at_once`: the most weapons of the throwing skill one thrower may have buried at once; no limit
	 * when no row gives it.
	 */
	static const TCHAR* const MostAtOnceStat;

	/**
	 * The item base whose mesh draws a weapon thrown by a skill with these tags:
	 * `Weapon_` and the last part of its `Item.Weapon.` tag, so Harrower's
	 * `Item.Weapon.Axe` is `Weapon_Axe`, the row `DT_WeaponMeshes` draws the Axe
	 * in the hand with. None when no such tag is held. Issue #2872.
	 */
	static FName WeaponBaseFor(const FGameplayTagContainer& InSkillTags);

	/**
	 * Draw the weapon in the creature it is buried in, its blade toward the
	 * creature's middle from `CameFrom`, where the throw or the leap came from.
	 * Issue #2872.
	 *
	 * ONLY WHEN THE MESH LOADS: `UCataclysmWeaponMeshes::MeshFor` the base
	 * `WeaponBaseFor` names, which is third-party art absent from every worktree
	 * (`game/docs/weapon-source-assets.md`). Without it nothing is drawn and the
	 * axe works the same. NO COLLISION, so the cursor, a shot and a body pass it.
	 * A second burial in the same creature moves the drawn weapon rather than
	 * drawing another.
	 *
	 * AND IT SHOWS WHAT THE THROWING SKILL'S LOOKS HAVE FOR IT (`ECataclysmVisualMoment::Buried`), on the weapon, or on the
	 * creature where no weapon is drawn, until it is out: torn free, taken out, or gone with the body. 2026-12-23.
	 *
	 * @return whether a weapon is drawn
	 */
	bool DrawIn(const FVector& CameFrom);

	/**
	 * What `DrawIn` does, for any host and any weapon: draw `InBase`, the weapon that is worn (`UCataclysmWeaponMeshes::WornAs`), in
	 * `Host`, its blade toward the host's middle from `CameFrom`, into `InOutDrawn`, which is made and attached to the host
	 * on the first call and moved on later ones. ON THE NEAREST PART OF ITS BODY (`PartNearest`), so that it goes with a body
	 * that is dragged, thrown, staggers or falls (ordered by the coordinating session 2026-12-23). Shared with `UCataclysmLodgedWeapon` (Gravepoint's thrown dagger,
	 * DTH-DAG-H-6, 2026-12-12), so a weapon left in a creature is drawn one way.
	 *
	 * @return whether a weapon is drawn: false without the mesh, as `DrawIn`
	 */
	static bool DrawWeaponIn(AActor* Host, FName InBase, const FVector& CameFrom, TObjectPtr<UStaticMeshComponent>& InOutDrawn, float InKept);

	/** The base of the weapon a shot is, or of the one its thrower wears for a skill with these tags when it is drawn as none. */
	static FName BaseOf(const ACataclysmProjectile& Shot, const FGameplayTagContainer& InSkillTags, FName InSkillRow);

	/** And how well kept that one is drawn. */
	static float KeptOf(const ACataclysmProjectile& Shot, const FGameplayTagContainer& InSkillTags, FName InSkillRow);

	/** The bone of a creature's drawn body nearest a place, and that body; its root and no bone for one without a body. */
	static USceneComponent* PartNearest(const AActor& Host, const FVector& Where, FName& OutBone);

	/** The weapon drawn in the creature, or null when no mesh loaded. Read by tests. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> DrawnWeapon;

	/**
	 * The name of the skill that threw it, captured when it was thrown, for the
	 * log lines. Issue #2872. Empty for a weapon buried by anything but a skill.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Buried Weapon")
	FString SkillName;

	/** How far it reaches for its next host, in centimetres. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Buried Weapon")
	float RangeCm = 0.0f;

	/** What each blow deals, as a percent of the caster's weapon damage. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Buried Weapon")
	float DamagePercent = 0.0f;

	/** True when it sets what it strikes alight. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Buried Weapon")
	bool bBurns = false;

	/** The firing skill's own tags, carried so its blows are scaled as its own. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Buried Weapon")
	FGameplayTagContainer SkillTags;

	/** Who threw it. Credited with everything it deals afterwards. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Buried Weapon")
	TWeakObjectPtr<AActor> Caster;

	/** How many creatures it has moved through. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Buried Weapon")
	int32 Leaps = 0;

	/**
	 * The actor the throwing use was cast from, or empty. A SKILL GADGET'S AXE IS THE GADGET'S WHILE THE GADGET STANDS:
	 * each leap's blow carries it as `FCataclysmHitDelivery::CastBy`, so it is priced as the gadget's long after the
	 * use ended; once the gadget is destroyed it is the player's. Ruled 2026-10-16, skill gadgets stack 2 (P5). A
	 * SKILL TRAP'S AXE IS THE TRAP'S AT EVERY LEAP, the trap being used up as its cast starts: this keeps the trap's
	 * identity, handed on as it is at each leap and never through `Get`, and the trap's player keeps the used-up trap
	 * (`UCataclysmAbilitySystemComponent::SpentSkillTrapNamed`). Ruled 2026-10-21, #2462.
	 */
	UPROPERTY()
	TWeakObjectPtr<AActor> CastBy;

	/**
	 * The throwing skill's row, captured when it was thrown, or None. Issue #2764, slice 2a. Each leap's blow carries it
	 * (`FCataclysmHitDelivery::SkillRowWithNoSkill`), and so does the leap's burn, so a leap is priced at that skill's
	 * level -- its figure is the skill's own percentage, which the design document's row "What a level does" multiplies
	 * -- and credits that skill with what it takes from a creature's health. The skill object is not kept: the leap
	 * names the skill's tags only, as ruled 2026-10-22 (#2465, N1, N2), and the row is all the level needs.
	 */
	UPROPERTY()
	FName SkillRow;

	/** The base it is drawn as: `BuryIn` asks what the thrower wears, the throwing skill names the one that flew, and a leap carries it on. */
	UPROPERTY()
	FName Base;

	/** And how well kept it is drawn, which goes everywhere `Base` goes; 0.6 is as it was made. */
	float Kept = 0.6f;

	/**
	 * The Fervour each host it leaves dead pays its thrower, or nought. Issue #2885, the Death draft's N6, slice DS3:
	 * the Wand's Hungering Soul, "every host it leaves dead gives you 2 Fervour", `KillFervour=2` beside `OnDeath=Leap`.
	 * `LeapFromDying` pays it for the host it tears free of, whoever killed it, and for each host its own leap's blow
	 * kills. NOUGHT FOR EVERY WEAPON BUT ONE THAT STATES IT, Harrower's axe among them: `BuryIn` clears it, and the
	 * throwing skill writes it back (`UCataclysmProjectileSkill::BuryInStruck`).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Buried Weapon")
	float KillFervour = 0.0f;

	/**
	 * The ailment the throwing row states, laid on each new host its leap's blow lands on, or empty. Issue #2885,
	 * slice DS3, found while completing Hungering Soul: "it lodges in it, giving it Necrosis, and when its host dies it
	 * tears free and flies into the nearest living enemy ... again and again", so each host it lodges in is given its
	 * Necrosis, as `bBurns` sets each alight for Harrower. Cleared by `BuryIn` and written back as `KillFervour` is.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Buried Weapon")
	FString StatedAilment;

	/**
	 * How many hosts it goes into when its host dies (`SplitHostsStat`), 1 or more. Cleared to 1 by `BuryIn` and written
	 * back by the throwing skill, as `KillFervour` is; a split weapon carries it on, so a split splits again (ruled
	 * 2026-12-10, S1).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Buried Weapon")
	int32 SplitHosts = 1;

	/** How much less each split deals than the weapon it split from, in per cent (`SplitLessPercentStat`). */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Buried Weapon")
	float SplitLessPercent = 0.0f;

	/** The most weapons of its skill its thrower may have buried at once (`MostAtOnceStat`); 0 for no limit. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Buried Weapon")
	int32 MostAtOnce = 0;

	/**
	 * How many weapons of the skill row `Row`, thrown by `Thrower`, are buried in living creatures in `World`, leaving
	 * out any in `Leaving`. What `MostAtOnce` limits. Read by tests.
	 */
	static int32 HeldAtOnce(const UWorld* World, const AActor* Thrower, FName Row,
							const TArray<const AActor*>& Leaving = TArray<const AActor*>());

	/**
	 * When `Thrower` holds more than `Most` weapons of the skill row `Row` buried in living creatures in `World`, take
	 * out the OLDEST until `Most` are left: no leap, no blow, and nothing paid. A THROW ALWAYS LODGES, and this is what
	 * holds Hungering Soul's "up to 4 souls at once" after it (ruled by the coordinating session 2026-12-10, the limit
	 * rule of Path of Exile's totems and minions: the newest replaces the oldest). Nothing when `Most` is nought, which is
	 * no limit. How many were taken out.
	 */
	static int32 KeepAtMost(const UWorld* World, const AActor* Thrower, FName Row, int32 Most);

	/**
	 * Out of the creature it is buried in, its drawn weapon and all, with no leap and no blow: what a leap does to the
	 * body it leaves, and what `KeepAtMost` does to the oldest.
	 */
	void TakeOut();

	/**
	 * When it was lodged where it is, as a count that only rises: each `BuryIn` gives the next. The OLDEST of a thrower's
	 * weapons is the lowest. A count and not a clock, so two lodged in one frame still have an order. Read by tests.
	 */
	UPROPERTY()
	int64 LodgedOrder = 0;

	/** What the throwing skill shows on it, while it is in the creature. */
	TArray<TWeakObjectPtr<UObject>> Looks;

protected:
	/** Takes the drawn weapon and what is shown on it away with the component, however the component ends. */
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

public:

	/**
	 * Whether, finding no living enemy within `RangeCm` when its host dies, it returns to its thrower rather than
	 * staying in the body: "With no enemy in reach, your Hungering Soul returns to you and lodges in the next enemy you
	 * hit" (DTH-WND-H-4, accepted 2026-12-14). Set from the throwing skill's rows where it is buried
	 * (`UCataclysmProjectileSkill::SoulReturnsWithRows`) and carried through every leap. See `UCataclysmWaitingWeapon`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Buried Weapon")
	bool bReturnsWhenNothingInReach = false;
};

/**
 * What a weapon that returns to its thrower carries back, to be buried again: everything `UCataclysmBuriedWeapon` holds
 * that its next host needs. A plain struct, because it is copied and never reflected.
 */
struct FCataclysmReturningWeapon
{
	float RangeCm = 0.0f;
	float DamagePercent = 0.0f;
	bool bBurns = false;
	FGameplayTagContainer SkillTags;
	TWeakObjectPtr<AActor> CastBy;
	FName SkillRow;
	FName Base;
	float Kept = 0.6f;
	FString SkillName;
	float KillFervour = 0.0f;
	FString StatedAilment;
	int32 SplitHosts = 1;
	float SplitLessPercent = 0.0f;
	int32 MostAtOnce = 0;
};

/**
 * A weapon on its way back to its thrower, or waiting there, to be buried in the next enemy the thrower's blow lands
 * on. Hungering Soul's skill enchantment, DTH-WND-H-4, accepted by the coordinating session 2026-12-14: "With no enemy
 * in reach, your Hungering Soul returns to you and lodges in the next enemy you hit".
 *
 * WHEN IT RETURNS: a throw that finished striking nobody (`UCataclysmProjectileSkill::FinishOneShot`), and a weapon
 * whose host died with no living enemy within its reach (`UCataclysmBuriedWeapon::LeapFromDying`), each only for a
 * weapon its thrower's rows send back.
 *
 * THE WAY BACK TAKES ITS DISTANCE AT `ReturnSpeedCmPerSecond`, Hungering Soul's own speed; it is not drawn and strikes
 * nothing on the way. Then it waits on the thrower `WaitsSeconds` (Q3, ruled 2026-12-14, a judgement: the sentence
 * gives no limit) and is gone. Meanwhile the next blow the thrower lands, from any skill, buries it in what that blow
 * struck, with the row's ailment, and it goes on from there as any buried weapon does, still returning. ONE AT A TIME
 * on a thrower: a second returning replaces the first, a judgement of the building session.
 */
UCLASS()
class CATACLYSM_API UCataclysmWaitingWeapon : public UActorComponent
{
	GENERATED_BODY()

public:
	/** How long it waits on the thrower once back, in seconds. Q3, ruled 2026-12-14, a judgement. */
	static constexpr float WaitsSeconds = 10.0f;

	/** How fast it comes back: Hungering Soul's own `Speed=2600`. A judgement of the building session. */
	static constexpr float ReturnSpeedCmPerSecond = 2600.0f;

	/**
	 * Send `Carried` back to `Thrower` from `From`, replacing any weapon already on its way or waiting there.
	 * @return the component, or null if there is no thrower
	 */
	static UCataclysmWaitingWeapon* ReturnTo(AActor* Thrower, const FVector& From,
											 const FCataclysmReturningWeapon& Carried);

	/**
	 * Called for every blow `Attacker` lands (`UCataclysmSkillTemplate::NoteBlowLanded`): bury the weapon waiting on it
	 * in `Target`, if one is back and has not yet gone. Nothing for an attacker with none.
	 *
	 * Its stated ailment needs `bCritical` for a holder of "Non-critical hits cannot inflict ailments": the lodging is
	 * the blow's. The new-code drawbacks' slice 5, 2026-12-18 (D2-4).
	 * @param bCritical  whether the blow was a critical strike
	 * @return whether a weapon was buried
	 */
	static bool LodgeOnBlow(AActor* Attacker, AActor* Target, bool bCritical = false);

	/** The weapon on its way back to, or waiting on, `Thrower`, or null. Read by tests. */
	static UCataclysmWaitingWeapon* On(const AActor* Thrower);

	/** Whether it is back with its thrower and has not yet gone, on the world's clock now. Read by tests. */
	bool IsWaiting() const;

	/** What it carries. */
	FCataclysmReturningWeapon Carried;

	/** When, on the world's clock, it is back with the thrower, and when it is gone. */
	double ArrivesAtSeconds = 0.0;
	double GoneAtSeconds = 0.0;
};
