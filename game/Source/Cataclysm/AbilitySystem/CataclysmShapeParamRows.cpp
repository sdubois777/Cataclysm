// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmShapeParamRows.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Cataclysm.h"
#include "GameplayTagContainer.h"

const TCHAR* const UCataclysmShapeParamRows::ModePrefix = TEXT("shape_mode_");
const TCHAR* const UCataclysmShapeParamRows::TerrainPrefix = TEXT("shape_terrain_");

namespace CataclysmShapeParamRows
{
	/**
	 * Which shapes act on each key, or on one word of it. `tools/generate_datatables.py` READS THIS TABLE
	 * (`shape_param_acting_shapes`), so the generator refuses a row on a skill whose shape would ignore it, and the two
	 * cannot disagree. Keep each entry on one line in this form.
	 *
	 * READ FROM THE CODE, 2026-12-05 on `development` `fb7c7f780`:
	 *  - the numbers, `Returns` and `Mode` as the Weapon Skills sheet allows them (`SHAPE_PARAMS` in the generator);
	 *    `MaxTargets` adds Projectile, whose `Land` and marked-area throw read it, and `Count` on a Projectile only for a
	 *    skill that throws repeatedly (`ParamsFor`), because a single throw's extra shots are `projectile_count`'s;
	 *  - `ChargeTime` by the Strike's hold alone;
	 *  - `ForcedMovement` where a landed blow lays it: `HitTargets` (Strike, Projectile, Movement, Debuff), a self buff's
	 *    every blow, and a flown shot's contact;
	 *  - `Immune` by `UCataclysmSkillTemplate::IsImmuneTo` over every running skill, whatever its shape;
	 *  - `OnDeath`: `Leap` by a projectile's buried weapon, `Rise` by the Debuff's laid effect (the generator holds it
	 *    there), the rest wherever a blow of the skill can kill;
	 *  - `Terrain` by `LeaveTerrainAlong`'s three callers: Strike, SelfBuff and Movement;
	 *  - `ScalingSource` by `ScalingUnits` and its hooks in the shared base, `ScalingCount` on a self buff, `LetItGlance`
	 *    on a projectile, an aura's pulse and a flicker's kills; `Fervour` on a Strike and a self buff only
	 *    (`FERVOUR_SCALING_SHAPES` in the generator).
	 */
	struct FActing
	{
		const TCHAR* Key;
		const TCHAR* Word;
		const TCHAR* Shapes;
	};

	const FActing ShapesThatActOn[] = {
		{TEXT("Interval"), TEXT(""), TEXT("Strike, Projectile, SelfBuff, Movement, Summon, Deployable, Aura")},
		{TEXT("Duration"), TEXT(""), TEXT("Strike, Projectile, SelfBuff, Movement, Summon, Deployable, Aura, Debuff")},
		{TEXT("ChargeTime"), TEXT(""), TEXT("Strike")},
		{TEXT("Count"), TEXT(""), TEXT("Projectile, Summon")},
		{TEXT("MaxTargets"), TEXT(""), TEXT("Strike, Projectile, Movement, Summon, Debuff")},
		{TEXT("Returns"), TEXT(""), TEXT("Projectile")},
		{TEXT("ForcedMovement"), TEXT(""), TEXT("Strike, Projectile, SelfBuff, Movement, Debuff")},
		{TEXT("Immune"), TEXT(""), TEXT("Strike, Projectile, SelfBuff, Movement, Summon, Deployable, Aura, Debuff")},
		{TEXT("OnDeath"), TEXT("Leap"), TEXT("Projectile")},
		{TEXT("OnDeath"), TEXT("Rise"), TEXT("Debuff")},
		{TEXT("OnDeath"), TEXT(""), TEXT("Strike, Projectile, SelfBuff, Movement, Debuff")},
		{TEXT("Terrain"), TEXT(""), TEXT("Strike, SelfBuff, Movement")},
		{TEXT("Mode"), TEXT(""), TEXT("Movement")},
		{TEXT("ScalingSource"), TEXT("Fervour"), TEXT("Strike, SelfBuff")},
		{TEXT("ScalingSource"), TEXT(""), TEXT("Strike, Projectile, SelfBuff, Movement, Aura")},
	};

	FString ShapeName(ECataclysmSkillShape Shape)
	{
		switch (Shape)
		{
		case ECataclysmSkillShape::Strike:     return TEXT("Strike");
		case ECataclysmSkillShape::Projectile: return TEXT("Projectile");
		case ECataclysmSkillShape::SelfBuff:   return TEXT("SelfBuff");
		case ECataclysmSkillShape::Movement:   return TEXT("Movement");
		case ECataclysmSkillShape::Summon:     return TEXT("Summon");
		case ECataclysmSkillShape::Deployable: return TEXT("Deployable");
		case ECataclysmSkillShape::Aura:       return TEXT("Aura");
		case ECataclysmSkillShape::Debuff:     return TEXT("Debuff");
		default:                               return FString();
		}
	}

	bool ModeFromWord(const FString& Word, ECataclysmMovementMode& Out)
	{
		// SWAP IS NOT HERE: it is not built and runs as a Leap (`ECataclysmMovementMode::Swap`), so no row may set it.
		static const TPair<const TCHAR*, ECataclysmMovementMode> Modes[] = {
			{TEXT("Leap"), ECataclysmMovementMode::Leap},
			{TEXT("Charge"), ECataclysmMovementMode::Charge},
			{TEXT("Blink"), ECataclysmMovementMode::Blink},
			{TEXT("Recall"), ECataclysmMovementMode::Recall},
			{TEXT("Flicker"), ECataclysmMovementMode::Flicker},
		};
		for (const TPair<const TCHAR*, ECataclysmMovementMode>& Mode : Modes)
		{
			if (Word.Equals(Mode.Key, ESearchCase::IgnoreCase))
			{
				Out = Mode.Value;
				return true;
			}
		}
		return false;
	}

	/** Whether the skill states what `Word` needs beside it, so adding it does something. */
	bool StatesWhatTheWordNeeds(const FCataclysmSkillShapeParams& Stamped, const FString& Key, const FString& Word)
	{
		if (Key == TEXT("OnDeath"))
		{
			if (Word == TEXT("Rise"))
			{
				return !Stamped.RisesAs.IsEmpty();
			}
			if (Word == TEXT("Burst"))
			{
				return Stamped.BurstPercentOfMaximumHealth > 0.0f;
			}
			// NO ROW GIVES `Gore`, and it has no stat in `Stats()` (issue #3098): Gore needs an `OnDeathAilment`, and a skill's
			// row may state one only beside `OnDeath=Gore`, so the only skill a Gore row could change already gores. A Gore
			// row carrying its own ailment would need a new stat, and is not built.
			if (Word == TEXT("Gore"))
			{
				return false;
			}
		}
		if (Key == TEXT("ScalingSource") && Word == TEXT("FervourSpent"))
		{
			return Stamped.bSpendsAllFervour;
		}
		return true;
	}

	/** A word stat is given when the owner's rows reach the skill with a value above nought. */
	bool Given(const UCataclysmAbilitySystemComponent& Owner, const TCHAR* Stat, const FGameplayTagContainer& Tags)
	{
		return Owner.GetStatInputs(FName(Stat)) && Owner.StatForSkill(FName(Stat), Tags, 0.0f) > 0.0f;
	}

	/** The skill's own figure with the stat's rows applied, or the figure untouched when it is nought or nothing reaches it. */
	float Applied(const UCataclysmAbilitySystemComponent& Owner, const TCHAR* Stat, const FGameplayTagContainer& Tags,
				  float Stamped)
	{
		if (Stamped <= 0.0f || !Owner.GetStatInputs(FName(Stat)))
		{
			return Stamped;
		}
		return FMath::Max(0.0f, Owner.StatAppliedTo(FName(Stat), Tags, Stamped));
	}

	int32 AppliedCount(const UCataclysmAbilitySystemComponent& Owner, const TCHAR* Stat,
					   const FGameplayTagContainer& Tags, int32 Stamped)
	{
		// A COUNT THE SKILL STATES STAYS AT LEAST ONE: a row never takes a skill's last projectile, minion or target.
		return Stamped <= 0 ? Stamped
							: FMath::Max(1, FMath::RoundToInt(Applied(Owner, Stat, Tags, static_cast<float>(Stamped))));
	}

	void AddWord(FString& List, const FString& Word)
	{
		if (UCataclysmShapeParamRows::ListHolds(List, *Word))
		{
			return;
		}
		List = List.IsEmpty() ? Word : List + TEXT(",") + Word;
	}
}

const TCHAR* const UCataclysmShapeParamRows::ProjectileLobbedRadiusMetresStat = TEXT("projectile_lobbed_radius_metres");

const TArray<FCataclysmShapeParamStat>& UCataclysmShapeParamRows::Stats()
{
	// EVERY NAME HERE IS ALSO IN `UCataclysmPlayerClassStats::StatsWithNoAttribute`, which the generator reads, and
	// `tools/tests/test_shape_param_stats_are_exempt.py` holds the two lists equal.
	static const TArray<FCataclysmShapeParamStat> All = {
		{TEXT("shape_interval"), TEXT("Interval"), nullptr},
		{TEXT("shape_duration"), TEXT("Duration"), nullptr},
		{TEXT("shape_charge_time"), TEXT("ChargeTime"), nullptr},
		{TEXT("shape_count"), TEXT("Count"), nullptr},
		{TEXT("shape_max_targets"), TEXT("MaxTargets"), nullptr},
		{TEXT("shape_returns"), TEXT("Returns"), nullptr},
		{TEXT("shape_forced_movement_pull"), TEXT("ForcedMovement"), TEXT("Pull")},
		{TEXT("shape_forced_movement_drag"), TEXT("ForcedMovement"), TEXT("Drag")},
		{TEXT("shape_forced_movement_launch"), TEXT("ForcedMovement"), TEXT("Launch")},
		{TEXT("shape_forced_movement_knockdown"), TEXT("ForcedMovement"), TEXT("Knockdown")},
		{TEXT("shape_forced_movement_pin"), TEXT("ForcedMovement"), TEXT("Pin")},
		{TEXT("shape_immune_stun"), TEXT("Immune"), TEXT("Stun")},
		{TEXT("shape_immune_knockdown"), TEXT("Immune"), TEXT("Knockdown")},
		{TEXT("shape_immune_slow"), TEXT("Immune"), TEXT("Slow")},
		{TEXT("shape_immune_displacement"), TEXT("Immune"), TEXT("Displacement")},
		{TEXT("shape_immune_pin"), TEXT("Immune"), TEXT("Pin")},
		{TEXT("shape_immune_crowd_control"), TEXT("Immune"), TEXT("CrowdControl")},
		{TEXT("shape_on_death_spread_debuff"), TEXT("OnDeath"), TEXT("SpreadDebuff")},
		{TEXT("shape_on_death_rise"), TEXT("OnDeath"), TEXT("Rise")},
		{TEXT("shape_on_death_release"), TEXT("OnDeath"), TEXT("Release")},
		{TEXT("shape_on_death_leap"), TEXT("OnDeath"), TEXT("Leap")},
		{TEXT("shape_on_death_burst"), TEXT("OnDeath"), TEXT("Burst")},
		{TEXT("shape_scaling_source_kill"), TEXT("ScalingSource"), TEXT("Kill")},
		{TEXT("shape_scaling_source_burning"), TEXT("ScalingSource"), TEXT("Burning")},
		{TEXT("shape_scaling_source_bleeding"), TEXT("ScalingSource"), TEXT("Bleeding")},
		{TEXT("shape_scaling_source_second"), TEXT("ScalingSource"), TEXT("Second")},
		{TEXT("shape_scaling_source_meter"), TEXT("ScalingSource"), TEXT("Meter")},
		{TEXT("shape_scaling_source_hit_taken"), TEXT("ScalingSource"), TEXT("HitTaken")},
		{TEXT("shape_scaling_source_consume"), TEXT("ScalingSource"), TEXT("Consume")},
		{TEXT("shape_scaling_source_consumed"), TEXT("ScalingSource"), TEXT("Consumed")},
		{TEXT("shape_scaling_source_bounce"), TEXT("ScalingSource"), TEXT("Bounce")},
		{TEXT("shape_scaling_source_pinned"), TEXT("ScalingSource"), TEXT("Pinned")},
		{TEXT("shape_scaling_source_health_missing"), TEXT("ScalingSource"), TEXT("HealthMissing")},
		{TEXT("shape_scaling_source_fervour"), TEXT("ScalingSource"), TEXT("Fervour")},
		{TEXT("shape_scaling_source_fervour_spent"), TEXT("ScalingSource"), TEXT("FervourSpent")},
		{TEXT("shape_mode_leap"), TEXT("Mode"), TEXT("Leap")},
		{TEXT("shape_mode_charge"), TEXT("Mode"), TEXT("Charge")},
		{TEXT("shape_mode_blink"), TEXT("Mode"), TEXT("Blink")},
		{TEXT("shape_mode_recall"), TEXT("Mode"), TEXT("Recall")},
		{TEXT("shape_mode_flicker"), TEXT("Mode"), TEXT("Flicker")},
		{TEXT("shape_terrain_pit"), TEXT("Terrain"), TEXT("Pit")},
		{TEXT("shape_terrain_wall"), TEXT("Terrain"), TEXT("Wall")},
		{TEXT("shape_terrain_fissure"), TEXT("Terrain"), TEXT("Fissure")},
		{TEXT("shape_terrain_thicket"), TEXT("Terrain"), TEXT("Thicket")},
	};
	return All;
}

bool UCataclysmShapeParamRows::ShapeActsOn(ECataclysmSkillShape Shape, const FString& Key, const FString& Word)
{
	using namespace CataclysmShapeParamRows;
	const FString Name = ShapeName(Shape);
	if (Name.IsEmpty())
	{
		return false;
	}

	// A WORD'S OWN ENTRY, WHERE ONE EXISTS, DECIDES ALONE; otherwise the key's.
	const FActing* Found = nullptr;
	for (const FActing& Entry : ShapesThatActOn)
	{
		if (Key == Entry.Key && !Word.IsEmpty() && Word == Entry.Word)
		{
			Found = &Entry;
			break;
		}
	}
	if (!Found)
	{
		for (const FActing& Entry : ShapesThatActOn)
		{
			if (Key == Entry.Key && FCString::Strlen(Entry.Word) == 0)
			{
				Found = &Entry;
				break;
			}
		}
	}
	return Found && ListHolds(Found->Shapes, *Name);
}

TArray<FString> UCataclysmShapeParamRows::ListWords(const FString& List)
{
	TArray<FString> Words;
	List.ParseIntoArray(Words, TEXT(","), /*InCullEmpty=*/true);
	for (FString& Word : Words)
	{
		Word.TrimStartAndEndInline();
	}
	Words.RemoveAll([](const FString& Word) { return Word.IsEmpty(); });
	return Words;
}

bool UCataclysmShapeParamRows::ListHolds(const FString& List, const TCHAR* Word)
{
	for (const FString& One : ListWords(List))
	{
		if (One.Equals(Word, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

float UCataclysmShapeParamRows::SummonDurationFor(float Stated, const FGameplayTagContainer& RowTags, const AActor* Owner)
{
	// ONLY THE DURATION IS ASKED, so only it is stated: every other key of a blank struct is nought or empty, and a row
	// changes none of those (a number only where the skill states one above nought, a word only beside what it needs).
	FCataclysmSkillShapeParams Row;
	Row.Duration = Stated;
	return ParamsFor(Row, ECataclysmSkillShape::Summon, RowTags,
					 Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Owner))).Duration;
}

FCataclysmSkillShapeParams UCataclysmShapeParamRows::ParamsFor(const FCataclysmSkillShapeParams& Stamped,
																 ECataclysmSkillShape Shape,
																 const FGameplayTagContainer& SkillTags,
																 const UCataclysmAbilitySystemComponent* Owner)
{
	using namespace CataclysmShapeParamRows;
	FCataclysmSkillShapeParams Out = Stamped;
	if (!Owner)
	{
		return Out;
	}

	// THE NUMBERS, each through the pipeline on the skill's own figure.
	if (ShapeActsOn(Shape, TEXT("Interval")))
	{
		Out.Interval = Applied(*Owner, TEXT("shape_interval"), SkillTags, Stamped.Interval);
	}
	if (ShapeActsOn(Shape, TEXT("Duration")))
	{
		Out.Duration = Applied(*Owner, TEXT("shape_duration"), SkillTags, Stamped.Duration);
	}
	if (ShapeActsOn(Shape, TEXT("ChargeTime")))
	{
		Out.ChargeTime = Applied(*Owner, TEXT("shape_charge_time"), SkillTags, Stamped.ChargeTime);
	}
	// A PROJECTILE'S COUNT ONLY WHERE IT THROWS REPEATEDLY: a single throw's extra shots are `projectile_count`'s, and a
	// Count on one would turn a fan into a rack.
	const bool bCountIsThrows = Stamped.Count > 1 && Stamped.Interval > 0.0f;
	if (ShapeActsOn(Shape, TEXT("Count")) && (Shape != ECataclysmSkillShape::Projectile || bCountIsThrows))
	{
		Out.Count = AppliedCount(*Owner, TEXT("shape_count"), SkillTags, Stamped.Count);
	}
	if (ShapeActsOn(Shape, TEXT("MaxTargets")))
	{
		Out.MaxTargets = AppliedCount(*Owner, TEXT("shape_max_targets"), SkillTags, Stamped.MaxTargets);
	}
	if (ShapeActsOn(Shape, TEXT("Returns")) && Given(*Owner, TEXT("shape_returns"), SkillTags))
	{
		Out.bReturns = true;
	}

	// A PROJECTILE A ROW LOBS: Bolas's skill enchantment, WAR-FST-S-4, 2026-12-12. Only a shot that flies and is not a
	// trap, because a beam has no flight to arc and a trap is placed. See `ProjectileLobbedRadiusMetresStat`.
	if (Shape == ECataclysmSkillShape::Projectile && Stamped.SpeedCmPerSecond > 0.0f && !Stamped.bPlacesTrap
		&& Owner->GetStatInputs(FName(ProjectileLobbedRadiusMetresStat)))
	{
		const float LobbedMetres = Owner->StatForSkill(FName(ProjectileLobbedRadiusMetresStat), SkillTags, 0.0f);
		if (LobbedMetres > 0.0f)
		{
			if (Out.ArcHeightFraction <= 0.0f)
			{
				Out.ArcHeightFraction = RowLobArcHeightFraction;
			}
			Out.RadiusCm = LobbedMetres * 100.0f;
		}
	}

	// THE WORDS. A list key gains each word; a one-value key takes the one word, or keeps its own when two are given.
	TArray<const FCataclysmShapeParamStat*> ModeWords;
	TArray<const FCataclysmShapeParamStat*> TerrainWords;
	for (const FCataclysmShapeParamStat& Entry : Stats())
	{
		if (!Entry.Word || !ShapeActsOn(Shape, Entry.Key, Entry.Word)
			|| !StatesWhatTheWordNeeds(Stamped, Entry.Key, Entry.Word) || !Given(*Owner, Entry.Stat, SkillTags))
		{
			continue;
		}
		const FString Key = Entry.Key;
		if (Key == TEXT("ForcedMovement"))
		{
			AddWord(Out.ForcedMovement, Entry.Word);
		}
		else if (Key == TEXT("Immune"))
		{
			AddWord(Out.Immune, Entry.Word);
		}
		else if (Key == TEXT("OnDeath"))
		{
			AddWord(Out.OnDeath, Entry.Word);
		}
		else if (Key == TEXT("ScalingSource"))
		{
			AddWord(Out.ScalingSource, Entry.Word);
		}
		else if (Key == TEXT("Mode"))
		{
			ModeWords.Add(&Entry);
		}
		else if (Key == TEXT("Terrain"))
		{
			TerrainWords.Add(&Entry);
		}
	}

	if (ModeWords.Num() == 1)
	{
		ModeFromWord(ModeWords[0]->Word, Out.MovementMode);
	}
	if (TerrainWords.Num() == 1)
	{
		Out.Terrain = TerrainWords[0]->Word;
	}
	for (const TArray<const FCataclysmShapeParamStat*>* Words : {&ModeWords, &TerrainWords})
	{
		if (Words->Num() > 1)
		{
			// THE DATA TEST KEEPS THIS FROM HAPPENING WITH SHIPPED ROWS; a hand-made row can still reach it.
			UE_LOG(LogCataclysm, Warning,
				   TEXT("%d rows set the one-value shape key %s on a skill holding %s (%s and %s first); its own value "
						"is kept. The owner, 2026-12-05: \"One or the other, offering both is just inviting problems\"."),
				   Words->Num(), (*Words)[0]->Key, *SkillTags.ToStringSimple(), (*Words)[0]->Stat, (*Words)[1]->Stat);
		}
	}
	return Out;
}
