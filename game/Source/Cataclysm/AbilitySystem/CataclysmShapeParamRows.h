// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmShapeParamRows.generated.h"

class AActor;
class UCataclysmAbilitySystemComponent;
struct FGameplayTagContainer;

/**
 * One stat an enchantment, passive or other row may name to change a skill's shape parameter. Issue #3098, Part 1.
 *
 * `Word` is null for a number (the stat's modifiers apply to the skill's own figure) and for the `Returns` flag (any
 * value above nought sets it). For a word, any value above nought adds the word to a list key or sets a one-value key.
 */
struct FCataclysmShapeParamStat
{
	const TCHAR* Stat;
	const TCHAR* Key;
	const TCHAR* Word;
};

/**
 * A skill's shape parameters as the player's rows change them. Issue #3098, Part 1.
 *
 * WHY THIS EXISTS. A skill's `FCataclysmSkillShapeParams` are parsed from its Weapon Skills row and copied onto the
 * granted ability by `UCataclysmWeaponSkills::StampOnto`. Until this, no enchantment could change them: a row reached a
 * skill only through a named stat one piece of code asked for (`projectile_bounces`, read by `BouncesWithRows`) or an
 * event action. This is the one general step: a stat per shape key, scoped by `RequiredTags` like any other row, asked
 * with the skill's tags.
 *
 * WHEN IT IS ASKED, ruled by the coordinating session 2026-12-05 (its judgement, not the owner's):
 *  - `UCataclysmSkillTemplate::PreActivate` rebuilds the ability's `Params` from what was stamped, at the start of
 *    every use, so a row gained by spending a passive point counts at the next use with nothing re-granted;
 *  - a reader that DECIDES something outside a use (whether the skill may start, a re-summon, a burst on a death, a
 *    shot landing after its use ended) asks `UCataclysmSkillTemplate::CurrentParams`, which calls this, so it reads the
 *    player's rows at the moment it decides.
 * This function stores nothing.
 *
 * HOW ROWS COMBINE, the owner's rule of 2026-12-05: "When possible, they should combine".
 *  - Numbers: the stat's modifiers apply to the skill's own figure through the pipeline (flat adds, increases sum,
 *    more multiplies), and only to a figure the skill states above nought, because nought means "none" or "no limit"
 *    for these keys (a `MaxTargets` of 0 strikes every enemy). A judgement of this change.
 *  - `ForcedMovement`, `Immune`, `OnDeath` and `ScalingSource` gain every word a row gives them.
 *  - `Mode` and `Terrain` hold one value. The owner, 2026-12-05: "One or the other, offering both is just inviting
 *    problems". `tools/tests/test_one_value_shape_words_reach_a_skill_once.py` keeps two such rows from reaching one
 *    skill; if two still meet here, the stamped value is kept and a warning logged.
 *
 * A WORD IS ADDED ONLY WHERE THE SKILL'S SHAPE ACTS ON IT (`ShapeActsOn`, the table `ShapesThatActOn` in the .cpp, read
 * by `tools/generate_datatables.py`) and the skill states what the word needs beside it (`Rise` its `RisesAs`, `Burst`
 * its `BurstPercentOfMaximumHealth`, `FervourSpent` its `SpendsAllFervour`). No row gives `Gore`, which has no stat: it
 * needs an `OnDeathAilment`, which a skill states only beside `OnDeath=Gore` (issue #3098).
 */
UCLASS()
class CATACLYSM_API UCataclysmShapeParamRows : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** `Stamped` as `Owner`'s rows change it for a skill of `Shape` holding `SkillTags`. `Stamped` itself for no owner. */
	static FCataclysmSkillShapeParams ParamsFor(const FCataclysmSkillShapeParams& Stamped, ECataclysmSkillShape Shape,
												const FGameplayTagContainer& SkillTags,
												const UCataclysmAbilitySystemComponent* Owner);

	/**
	 * A Summon row's stated `Duration` as `Owner`'s rows change it, for a minion made from a row rather than from a
	 * granted skill: Shallow Graves' husk, a rising curse's risen, a risen imp. Asked when the minion is made.
	 */
	static float SummonDurationFor(float Stated, const FGameplayTagContainer& RowTags, const AActor* Owner);

	/** Every `shape_` stat this reads, in the order `StatsWithNoAttribute` lists them. `ParamsFor` also reads
	 *  `ProjectileLobbedRadiusMetresStat`, which is not a `shape_` stat and is not in this list. */
	static const TArray<FCataclysmShapeParamStat>& Stats();

	/**
	 * THE METRES AROUND WHERE A LOBBED PROJECTILE LANDS THAT IT STRIKES, AND THE LOB ITSELF. Bolas's skill
	 * enchantment, WAR-FST-S-4, accepted by the coordinating session 2026-12-12: "Your Bolas are lobbed to the aimed spot
	 * and wrap every enemy within 2.5 metres of where they land". Asked with the skill's tags, as the sum of its flat
	 * rows. Above nought, a projectile that flies (a speed above nought, no trap in its place) is thrown in an arc of
	 * `RowLobArcHeightFraction` when it states none, so it lands at the aimed point rather than flying its whole range
	 * (`FCataclysmSkillShapeParams::FliesItsWholeRange`), and its `Radius` becomes this many metres: the blast a
	 * projectile that does not pierce strikes where it stops (`ACataclysmProjectile::Finish`), and every enemy in it
	 * receives what the skill's landed blow carries, Bolas's pin included. A row's figure replaces the radius rather
	 * than adding to it, because the sentence states the radius.
	 */
	static const TCHAR* const ProjectileLobbedRadiusMetresStat;

	/** The arc a row's lob is thrown at: a quarter of its length, Catapult Stone's and Artillery Strike's `Arc=0.25`. */
	static constexpr float RowLobArcHeightFraction = 0.25f;

	/** Whether a skill of `Shape` acts on `Key`, or on `Word` of it when one is given. */
	static bool ShapeActsOn(ECataclysmSkillShape Shape, const FString& Key, const FString& Word = FString());

	/** Whether a comma-separated key (`OnDeath`, `ScalingSource`, `ForcedMovement`, `Immune`) holds `Word`. */
	static bool ListHolds(const FString& List, const TCHAR* Word);

	/** The words of a comma-separated key, trimmed. */
	static TArray<FString> ListWords(const FString& List);

	/** The stat-name prefix of the two one-value keys, read by the Python data test. */
	static const TCHAR* const ModePrefix;
	static const TCHAR* const TerrainPrefix;
};
