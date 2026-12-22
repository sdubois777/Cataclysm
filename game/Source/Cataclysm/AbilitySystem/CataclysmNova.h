// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmNova.generated.h"

class AActor;
class UAbilitySystemComponent;

/**
 * Bursts of damage a character releases around itself because time passed.
 *
 * WHAT IT IS FOR. The Masochist's `basic_ll_b2` Unstable Aura, as the project
 * owner approved it on 2026-11-24 and again on 2026-12-21:
 *
 *   While you are at or below 50% health, you release a nova every 3 seconds
 *   dealing 10% of your weapon damage per point to enemies within 6 metres. It is
 *   not a hit: it cannot critically strike, leech, apply ailments or provoke
 *   retaliation.
 *
 * UNTIL 2026-11-24 it dealt a share of missing health every 5 seconds, at or
 * below 10% health, and the audit of that day measured it at about 182 damage at
 * level 100 against tier 8 enemies of 3,238 to 40,048 health, at a health a
 * player does not keep. The missing-health figure went on being read for anything
 * that granted it, and nothing did, so the owner's edit of 2026-12-21 removed it
 * with its stat and its attribute.
 *
 * NOT A HIT, SINCE 2026-12-21, and the sentence says so. The entry of 2026-08-28
 * in `docs/DECISIONS.md` called this nova a hit, which was the judgement of the
 * session that built it. `ReleaseAround` deals it as `FCataclysmHitDelivery::
 * NotAHit` says. Whether it kills is another matter: a kill it makes is the
 * character's kill, with everything a kill sets off.
 *
 * NOT A TIMER OF ITS OWN. `ACataclysmCharacterBase::RegenerationStep` already
 * runs several times a second and already carries jobs for the same reason: a
 * timer per character is one more thing to cancel when one dies. The interval is
 * enforced by a timestamp on the ability system component, which is the shape
 * `UCataclysmDamageConversion` uses for its cooldown.
 *
 * NOT SCALED BY THE CHARACTER'S DAMAGE STATS BEYOND ITS WEAPON DAMAGE. The node
 * states the amount, a share of weapon damage, so what it deals is that and not
 * that multiplied again by the increases the character carries. Weapon damage is
 * `UCataclysmSkillEffects::WeaponDamageOf`, the basic attack's figure every skill
 * slot is a percentage of, which already holds the character's unconditioned
 * attack damage rows; a conditioned or scaled damage row is not asked here. A
 * judgement of 2026-11-24, recorded with the rework.
 *
 * NOT EXEMPT FROM THE TARGET'S DEFENCES. Armour, resistance and the target's
 * pools all apply. It covers ground, so it cannot be evaded, and only a hit can be
 * blocked.
 */
UCLASS()
class CATACLYSM_API UCataclysmNova : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * The stat naming what share of the character's WEAPON DAMAGE one nova
	 * deals, as a percentage. Unstable Aura's row since 2026-11-24, a flat 10 a
	 * point under `health_at_or_below` 50. A stat with no gameplay attribute,
	 * asked for here and nowhere else.
	 */
	static const TCHAR* WeaponDamageStat;

	/**
	 * Seconds between one nova and the next: "every 3 seconds".
	 *
	 * A CONSTANT AND NOT A STAT, which is the division The Breaking Point
	 * already draws: its 0.5 seconds a point is a sheet row and its 50%, its 5
	 * seconds of Bleeding and its 10 second cooldown are all constants here.
	 * Nothing in the design changes this number, and the per-point magnitude is
	 * the one thing the sheet has to carry so that
	 * `test_every_value_appears_in_the_nodes_own_description` can tie it to the
	 * node's own words.
	 */
	static constexpr float IntervalSeconds = 3.0f;

	/** How far a nova reaches, in metres. A constant for the reason above. */
	static constexpr float RadiusMetres = 6.0f;

	/** What one metre is in the centimetres Unreal measures in. */
	static constexpr float CentimetresPerMetre = 100.0f;

	/**
	 * What one nova deals from a share of weapon damage.
	 *
	 * PURE ARITHMETIC AND NO ABILITY SYSTEM, so every case can be checked by
	 * passing numbers in, the shape `UCataclysmLeech::AmountFrom` uses. Nought
	 * for no share and for no weapon damage, never negative.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Nova")
	static float AmountFromWeaponDamage(float SharePercent, float WeaponDamage);

	/**
	 * Deal `Amount` to every enemy within `Metres` of a character, as damage that
	 * is not a hit (`FCataclysmHitDelivery::NotAHit`). The one place every nova of
	 * the Masochist tree is dealt from, so all of them are not hits in the same way.
	 *
	 * @param Name  what the hit log calls it
	 * @return how many enemies it reached, before their own defences
	 */
	static int32 ReleaseAround(AActor* Character, float Amount, float Metres, const TCHAR* Name);

	/**
	 * Release Unstable Aura's nova if this character has one to release and it is due.
	 *
	 * CALLED EVERY REGENERATION STEP, so it is asked several times a second and
	 * answers zero nearly every time. Three things stop it in turn and all three
	 * are the ordinary case: the character has no such stat, or is not hurt
	 * enough for the stat's own health condition, or released one less than
	 * `IntervalSeconds` ago.
	 *
	 * A CORPSE RELEASES NOTHING, for the reason `UCataclysmLeech::PayOutStep`
	 * refuses one: a dead creature is still standing there with an ability
	 * system for a window after it dies.
	 *
	 * A NOVA IS RELEASED WHETHER OR NOT ANYTHING IS STANDING IN IT, and the
	 * interval restarts either way. "You release a nova every 3 seconds" does
	 * not make the release depend on there being a target, and the other reading
	 * would let a character save novas up while alone and fire one the instant
	 * an enemy walked into range.
	 *
	 * @return what one nova was worth, before the targets' own defences.
	 *         **Not** the damage that landed: each target's armour and resistance
	 *         are applied where the damage arrives, so what reaches health is
	 *         smaller and differs per target. Zero means no nova was released at
	 *         all, which is every character in the game without the node.
	 */
	static float Step(AActor* Character);

	/**
	 * The stat naming what share of weapon damage each Fervour gained above the maximum deals, as a percentage: Communion
	 * of Pain's 5. "Every second, Fervour gained above your maximum becomes a nova that deals 5% of your weapon damage for
	 * each Fervour, up to 100%, to enemies within 6 metres. The rest is lost."
	 */
	static const TCHAR* OverflowDamagePerFervourStat;

	/**
	 * The stat naming what share of weapon damage an enemy takes for each debuff it shares with the character, as a
	 * percentage: Doctrine of Pain's 15. "Every second, each enemy within 6 metres takes 15% of your weapon damage for
	 * each debuff on you that it also carries, up to 100%."
	 */
	static const TCHAR* DamagePerSharedDebuffStat;

	/**
	 * Above nought, what the character's Life Leech restores hurts the enemies near it: Wounds That Feed. "Every second,
	 * each enemy within 4 metres takes damage equal to the health your Life Leech restored in that second, up to 100% of
	 * your weapon damage."
	 */
	static const TCHAR* LeechRestoredHarmsStat;

	/** The most any one of the three deals to one enemy in a second, as a share of weapon damage. */
	static constexpr float MostPerSecondPercent = 100.0f;

	/** How far Wounds That Feed reaches, in metres. */
	static constexpr float LeechRestoredHarmsMetres = 4.0f;

	/**
	 * What the character deals around itself because a second has passed: the three above, in that order. The owner's
	 * Masochist tree edit of 2026-12-21. Asked once a second by `ACataclysmCharacterBase::RegenerationStep`, on the
	 * clock every such effect shares.
	 *
	 * IT TAKES THE SECOND'S FERVOUR AND LEECH TO NOUGHT WHATEVER IT DEALS, so neither is counted in a later second. A
	 * corpse deals nothing. Each is cut by Withered Touch as every blow of the character's is, a judgement.
	 */
	static void EachSecond(AActor* Character);

private:
	/** As `ReleaseAround`, with an amount of its own for each enemy; an enemy whose amount is nought is not touched. */
	static int32 ReleaseOnEach(AActor* Character, TFunctionRef<float(const AActor&)> AmountFor, float Metres,
							   const TCHAR* Name);
};
