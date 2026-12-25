// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "CataclysmRisingCurse.generated.h"

class ACataclysmMinion;
struct FCataclysmWeaponSkill;

/**
 * What one creature rises as, and every figure of it, read from the Summon row that raises its kind: what a rising
 * curse's mark holds, and what a wisp bank (`UCataclysmWispBank`) keeps of each wisp it holds. Plain data.
 */
struct CATACLYSM_API FCataclysmRiseFigures
{
	FString Kind;
	FString FromRow;
	float LifetimeSeconds = 0.0f;
	float StatedReserve = 0.0f;
	FGameplayTagContainer RowTags;
	float RadiusCm = 0.0f;
	bool bTaunts = false;
	bool bBurns = false;

	/** The skill that laid the curse, whose looks the risen one arrives with, and the damage type they are drawn as. None for none. */
	FName LooksAs;
	FName DrawnAs;
};

/**
 * Marks a cursed creature as one that rises for its curser when it dies under the curse. Issue #2885, the Death
 * draft's N5, slice DS3: `OnDeath=Rise` and `RisesAs=<kind>` on a Debuff row.
 *
 * WHAT ASKS FOR IT. The Greataxe's Death Rattle: "any that dies while it rattles rises at once as a husk, the same husk
 * Shallow Graves raises, that fights for you and turns the enemies around it on itself. Each husk lasts 8 seconds and
 * reserves Fervour while it stands." And the Wand's Soul Snare, whose wisp is Grave Mouth's: it waited with that row
 * until slice DS4 built Grave Mouth's N12, and rises lasting Grave Mouth's 4 seconds and reserving its 2.
 *
 * THE MINION IS READ FROM THE SUMMON ROW THAT RAISES ITS KIND, as a risen imp is read from Summon Imp's
 * (`UCataclysmRisenImps`): the one Summon row of the curse's damage type whose `Minions` names the kind `RisesAs` names
 * -- Shallow Graves for the husk. Its `Duration` is how long the risen one lasts, its `FervourReserve` what it holds
 * back, its `Radius` its explosion's and its taunt's reach, its `Taunts=1` and `Burn=1` whether it taunts and burns. So
 * Death Rattle's husk is Shallow Graves' husk in every figure, which is what its sentence says. The generator refuses a
 * `RisesAs` no such row raises (`validate_risen_kinds`). Read when the curse is laid, so the death needs no table.
 *
 * "WHILE IT RATTLES": the dying creature must still carry one of the curses the row laid, laid by its caster
 * (`UCataclysmKillFervour::CarriesACurseLaidBy`), so a curse that ran out or was cleansed raises nothing.
 *
 * A COMPONENT, FOR THE REASON `UCataclysmCurseSpread` GIVES: the instruction outlives the skill that gave it, and a
 * component is destroyed with its creature. ONE PER CREATURE, REFRESHED RATHER THAN ADDED TO.
 *
 * NOTHING RISES WHEN THE POOL CANNOT HOLD ITS RESERVE, by the owner's ruling of 2026-11-20 (issue #2787): every minion
 * reserves, and the reserve is the only limit on how many stand.
 */
UCLASS(ClassGroup = (Cataclysm), meta = (BlueprintSpawnableComponent))
class CATACLYSM_API UCataclysmRisingCurse : public UActorComponent
{
	GENERATED_BODY()

public:
	/**
	 * Mark this creature, or refresh its mark, with what rises from it: the kind, read with every figure from the Summon
	 * row of `DamageType` that raises it.
	 *
	 * @param Target      the cursed creature
	 * @param Curser      who cursed it: whom the risen one fights for
	 * @param RisesAs     `RisesAs`, a Minion Types row
	 * @param DamageType  the cursing skill's damage type, whose Summon row is read
	 * @param Laid        the curses the row laid, which "while it rattles" asks about
	 * @return the mark, or null when no Summon row of that damage type raises the kind, which is logged
	 */
	static UCataclysmRisingCurse* MarkOn(AActor* Target, AActor* Curser, const FString& RisesAs,
										 const FString& DamageType, const TArray<FGameplayTag>& Laid,
										 int32 BanksUpTo = 0);

	/**
	 * Raise what this creature's mark names, where it died, for its curser, if the curse still holds and the curser's
	 * pool can hold the reserve. CALLED FROM `ACataclysmEnemyCharacter::HandleDeath`, beside the Ritualist's risen imp,
	 * outside the killer's block: the sentence asks who laid the curse, not who dealt the last blow. The curse is read
	 * off the creature's own running effects, which `UCataclysmSkillEffects::MarkDead` leaves in place.
	 *
	 * @return the risen minion, or null when nothing rose
	 */
	static ACataclysmMinion* RiseFromDying(AActor* Dying);

	/**
	 * Raise one creature of `Figures` at `At` for `Curser`, if the curser's pool can hold its reserve: what
	 * `RiseFromDying` does where the creature died, and what a wisp bank does at the point it is released. Its lifetime
	 * starts now.
	 *
	 * @return the risen minion, or null when nothing rose
	 */
	static ACataclysmMinion* RaiseAt(AActor* Curser, const FVector& At, const FCataclysmRiseFigures& Figures,
									 const TCHAR* Why);

	/** What this mark raises, and every figure of it. */
	FCataclysmRiseFigures Figures() const;

	/**
	 * The one Summon row of `DamageType` whose `Minions` names `Kind` with a `Duration` of its own, not possessing.
	 * @return whether one was found, written to `OutRow`
	 */
	static bool FindTheRowThatRaises(const FString& DamageType, const FString& RisesAs, FCataclysmWeaponSkill& OutRow);

	/** Whom the risen one fights for. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Rising Curse")
	TWeakObjectPtr<AActor> Caster;

	/** The kind that rises, a Minion Types row: `Husk` for Death Rattle. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Rising Curse")
	FString Kind;

	/** The Summon row it is read from, by name, for the log: Shallow Graves for the husk. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Rising Curse")
	FString FromRow;

	/** How long the risen one lasts, the row's `Duration`, in seconds. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Rising Curse")
	float LifetimeSeconds = 0.0f;

	/** What one risen holds back of its curser's Fervour, as the row states it, before `UCataclysmCommand::ReserveFor`. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Rising Curse")
	float StatedReserve = 0.0f;

	/** The row's tags, which the reserve's reduction is asked with, as a summon's is. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Rising Curse")
	FGameplayTagContainer RowTags;

	/** The row's `Radius`, in centimetres: the risen one's explosion's reach, and its taunt's. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Rising Curse")
	float RadiusCm = 0.0f;

	/** Whether the risen one taunts the enemies within `RadiusCm` of it, the row's `Taunts=1` (C3). */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Rising Curse")
	bool bTaunts = false;

	/** Whether the risen one sets alight what it strikes, the row's `Burn=1`. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Rising Curse")
	bool bBurns = false;

	/** The cursing skill's looks and the damage type they are drawn as (`UCataclysmSkillTemplate::LooksAs`), for what rises. */
	FName LooksAs;
	FName DrawnAs;

	/** The curses the cursing row laid, which "while it rattles" asks about. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Rising Curse")
	TArray<FGameplayTag> Curses;

	/**
	 * Above nought, what dies under this mark does not rise: it is held in its curser's wisp bank, which holds at most
	 * this many (`UCataclysmWispBank`). Soul Snare's skill enchantment (DTH-WND-P-7), read when the curse is laid from
	 * `UCataclysmSkillTemplate::SnareBankedWispsMostStat` with the cursing skill's tags. Nought for every other mark.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Rising Curse")
	int32 BanksUpTo = 0;
};

/**
 * The wisps a curser holds instead of letting them loose: Soul Snare's skill enchantment (DTH-WND-P-7, accepted by the
 * coordinating session 2026-12-13), "Your Soul Snare holds up to 6 of the wisps it frees instead of letting them loose;
 * using Soul Snare again releases every held wisp at once where you aim".
 *
 * - FILLED BY `UCataclysmRisingCurse::RiseFromDying`, one for each creature that dies under a mark whose `BanksUpTo` is
 *   above nought, up to that many; ONE PAST THE MOST IS LOST (Q4).
 * - RELEASED BY THE NEXT USE OF THE SKILL, at its normal cost and cooldown, which also snares (Q1, Q2): every wisp held
 *   rises at once at the point aimed within the skill's range, spread round it, and hurls itself at the nearest enemy as
 *   a wisp does. EACH ONE'S SECONDS START AT THE RELEASE (Q6), and each must find room for its reserve then, as a risen
 *   one must; one that cannot does not rise.
 * - HELD UNTIL THE NEXT USE AND EMPTIED ON LEAVING THE FLOOR (Q5): `ACataclysmDungeonGameMode::ApplyFloorRulesToPlayer`
 *   calls `EmptyOn`.
 * - SHOWN as a count beside the skill's icon on the skill bar (`UCataclysmSkillBar`), required by the ruling.
 *
 * A COMPONENT ON THE CURSER, made the first time one is banked: the bank belongs to the player, not to the skill, which
 * is an instance that can be taken off.
 */
UCLASS(ClassGroup = (Cataclysm))
class CATACLYSM_API UCataclysmWispBank : public UActorComponent
{
	GENERATED_BODY()

public:
	/** The bank on `Curser`, made if it has none. Null for no curser. */
	static UCataclysmWispBank* On(AActor* Curser);

	/** The bank on `Curser`, or null when it has never banked one. */
	static UCataclysmWispBank* Find(const AActor* Curser);

	/** How many `Curser` holds now: nought with no bank. */
	static int32 HeldBy(const AActor* Curser);

	/** Empty `Curser`'s bank, if it has one: leaving the floor (Q5). */
	static void EmptyOn(AActor* Curser);

	/**
	 * Hold one more, unless `Most` are held already, when it is lost.
	 * @return whether it was held
	 */
	bool Hold(const FCataclysmRiseFigures& Figures, int32 Most);

	/**
	 * Raise every one held at `Point`, spread round it, and empty the bank. One held rises at the point itself; more
	 * rise evenly round a circle `SpreadCm` across it.
	 * @return those that rose
	 */
	TArray<ACataclysmMinion*> ReleaseAt(const FVector& Point);

	/** How many are held now. */
	int32 Held() const { return Banked.Num(); }

	/** The radius, in centimetres, of the circle round the aimed point the wisps of one release rise on. A judgement of
	 *  the building session, 2026-12-13: apart enough to be told apart, inside the snare's own 4 metres. */
	static constexpr float SpreadCm = 150.0f;

private:
	TArray<FCataclysmRiseFigures> Banked;
};
