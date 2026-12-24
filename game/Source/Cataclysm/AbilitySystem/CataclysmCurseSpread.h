// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ActiveGameplayEffectHandle.h"
#include "GameplayTagContainer.h"
#include "CataclysmCurseSpread.generated.h"

class ACataclysmTether;

/**
 * Marks a cursed creature as one whose curses pass on when it dies.
 *
 * WHAT ASKS FOR IT. The Wand's Anathema: "anything that dies while damned
 * passes the curse to the nearest living enemy." Its row states
 * `OnDeath=SpreadDebuff` and `OnDeathRange=8`, and nothing read either. The
 * Staff's Quarry states the same two, for "if the quarry dies before the mark
 * expires, it jumps to the nearest enemy".
 *
 * A COMPONENT RATHER THAN STATE KEPT SOMEWHERE ELSE, for one reason that
 * settles it: the instruction outlives the skill that gave it. Anathema is a
 * Strike; it ends in the same frame it activates, and the curse it left runs for
 * ten seconds afterwards. So the instruction cannot live on the ability, and a
 * map keyed by actor kept on a static would have to be swept for creatures that
 * died, were destroyed, or left the level. A component is destroyed with its
 * actor and needs no sweeping.
 *
 * IT CARRIES NO CURSE OF ITS OWN. What spreads is whatever `Status.*` tags the
 * dying creature happens to be carrying at the moment it dies, read by
 * `UCataclysmSkillEffects::CopyDebuffsTo`. So a creature damned by Anathema and
 * shredded by something else passes both, which is what "the curse" means when
 * a creature can carry several.
 *
 * ONE PER ACTOR, REFRESHED RATHER THAN ADDED TO. A second Anathema on the same
 * creature overwrites the range and the caster rather than making two
 * components, the same way every player-applied effect in this design is single
 * stack.
 */
UCLASS(ClassGroup = (Cataclysm), meta = (BlueprintSpawnableComponent))
class CATACLYSM_API UCataclysmCurseSpread : public UActorComponent
{
	GENERATED_BODY()

public:
	/**
	 * Attach one to this actor, or refresh the one it already has.
	 *
	 * @param Target   the cursed creature
	 * @param Caster   who cursed it, credited with whatever the spread applies
	 * @param RangeCm  how far the curse reaches for its next holder
	 * @return the component, or null if the actor cannot take one
	 */
	static UCataclysmCurseSpread* MarkOn(AActor* Target, AActor* Caster,
										 float RangeCm);

	/**
	 * Pass this actor's curses to the nearest living enemy, and say how many
	 * applications landed.
	 *
	 * CALLED FROM `UCataclysmSkillEffects::MarkDead`, which is the one place a
	 * death is recorded for both the player and every creature. Doing it there
	 * rather than in each character class is why an enemy killed by a burn, by a
	 * patch of ground or by another enemy spreads the same way one killed by a
	 * blow does.
	 *
	 * THE NEAREST ONE AND NOT EVERY ONE IN RANGE. The row says "the nearest
	 * living enemy", singular. A curse that jumped to everything nearby would
	 * clear a room from one cast.
	 *
	 * IT RUNS BEFORE THE CORPSE IS COUNTED AS DEAD, so `FindEnemiesInSphere`
	 * does not have to be asked to skip it: the dying creature is excluded by
	 * name instead.
	 *
	 * THE NEW HOLDER IS MARKED IN TURN, with the same caster and range, so its
	 * own death passes the curse on again. Ruled 2026-10-31 for Anathema and the
	 * Staff's Quarry alike.
	 */
	static int32 SpreadFromDying(AActor* Dying);

	/** How far the curse reaches for its next holder, in centimetres. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Curse")
	float RangeCm = 0.0f;

	/** Who is credited with whatever the spread applies. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Curse")
	TWeakObjectPtr<AActor> Caster;

	/**
	 * The Fervour a death under this curse pays its caster, or nought. Issue #2885, the Death draft's N6, slice DS3: the
	 * Sword's Death Warrant, "if it dies while the warrant holds, you gain 10 Fervour and the warrant passes to the
	 * nearest enemy within 10 meters". `SpreadFromDying` pays it when the dying creature still carries one of `Curses`
	 * laid by `Caster` -- "while the warrant holds" -- and the mark it leaves on the next holder carries it on, so each
	 * holder in the chain is worth it. NOUGHT FOR EVERY CURSE THAT STATES NONE, Anathema's and Quarry's: `MarkOn`
	 * clears it, and the skill that laid the curse writes it back only when its row states `KillFervour`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Curse")
	float KillFervour = 0.0f;

	/** The name of the skill whose curse this is, when it pays: one death pays one skill once. Issue #2885, N6. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Curse")
	FString SkillName;

	/** The curses that skill laid, which "while the warrant holds" asks about. Issue #2885, N6. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Curse")
	TArray<FGameplayTag> Curses;

	/** The skill that laid the curse, for what it shows on each enemy it passes to. None when nobody said. */
	TWeakObjectPtr<const class UCataclysmSkillTemplate> LaidBy;
};

/** One skill's own curse, by value: what it lays on the next enemy when the one that carries it dies. */
struct FCataclysmCurseOfASkill
{
	TWeakObjectPtr<AActor> Caster;
	FString SkillName;
	FName DamageType;
	TArray<FGameplayTag> Lays;
	float Magnitude = 0.0f;
	/** The increased damage taken it places beside those, in per cent, or nought. */
	float DamageTakenPercent = 0.0f;
	/** How far from the one that died the next may stand, and how long the curse lasts on them. */
	float WithinCm = 0.0f;
	float Seconds = 0.0f;
};

/**
 * Marks an enemy whose curse passes on when it dies because a worn row says so: "When an enemy cursed by Unmaking dies, the
 * curse passes to the nearest enemy within 6 meters that does not carry it, for 8 seconds" (VOI-WND-P-1, approved by the owner
 * 2026-12-23).
 *
 * NOT `UCataclysmCurseSpread` ABOVE, for four differences the sentence makes: this passes ONE skill's curse and not everything
 * the dying creature carries, the increased damage taken with it, for the sentence's own seconds, and only to an enemy that does
 * not carry it. One for each enemy, renewed by a second laying.
 */
UCLASS(ClassGroup = (Cataclysm), meta = (BlueprintSpawnableComponent))
class CATACLYSM_API UCataclysmCursePassedOn : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Mark `Target` as carrying `Curse` for `HoldsSeconds` from now. */
	static UCataclysmCursePassedOn* MarkOn(AActor* Target, const FCataclysmCurseOfASkill& Curse, float HoldsSeconds);

	/** Lay a dying enemy's curse on the nearest that does not carry it, and mark that one. Whom, or null. Called beside
	 *  `UCataclysmCurseSpread::SpreadFromDying`, before the death is recorded. */
	static AActor* PassFromDying(AActor* Dying);

	/** Whether the curse is still on whoever this marks. */
	bool Holds() const;

	FCataclysmCurseOfASkill Curse;
	double HoldsUntil = 0.0;
};

/** One Support skill's curse as one enemy carries it: which running effects it is, and what deaths have added to it. */
struct FCataclysmSupportCurse
{
	TWeakObjectPtr<AActor> Caster;
	FString SkillName;
	TArray<FGameplayTag> Lays;
	TArray<FActiveGameplayEffectHandle> Effects;
	TWeakObjectPtr<ACataclysmTether> Tie;
	float SecondsAdded = 0.0f;
	/** The row whose look its mark is, for the mark to be lengthened with it. */
	FName LooksAs;
};

/**
 * The Support curses an enemy carries, so they can be lengthened long after the use that laid them: "Each death within Feeding
 * Dark also makes your running Support skill last 1 second longer, up to 8 seconds for each use" (VOI-ALL-A-2). Ruled by the
 * coordinating session 2026-12-23: every Support curse of the user on living enemies, all its parts, by the same second.
 *
 * ITS PARTS: the effects the skill names; the increased damage taken it places beside them; the mark that passes it on at death; what is seen of it;
 * a hex's burn tick splashes; and the tie Entangle's enchantment binds. What rises from one who dies under a curse asks whether
 * the curse is still there, so it needs nothing.
 *
 * THE EFFECTS BY THEIR HANDLES, so a curse that ran out or was cleansed is not taken for a later one of the same tag. A curse
 * that passes to another enemy takes what was added along, because it is still the same use's.
 */
UCLASS(ClassGroup = (Cataclysm), meta = (BlueprintSpawnableComponent))
class CATACLYSM_API UCataclysmSupportCurses : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Note that `Caster`'s Support skill `SkillName` has laid `Lays` on `Target`, in place of what it had laid there before. */
	static void Note(AActor* Target, AActor* Caster, const FString& SkillName, const TArray<FGameplayTag>& Lays,
					 ACataclysmTether* Tie = nullptr, float SecondsAdded = 0.0f, FName LooksAs = NAME_None);

	/** `Next` has been given what `Dying` carried: note it there too. `OnlySkill` alone, or every one when it is empty. */
	static void PassOn(const AActor* Dying, AActor* Next, const FString& OnlySkill = FString());

	/** Make every Support curse of `Caster`'s on a living enemy last `Seconds` longer, each at most `MostSeconds` in all. */
	static void LengthenAllOf(const AActor* Caster, float Seconds, float MostSeconds);

	TArray<FCataclysmSupportCurse> Laid;
};
