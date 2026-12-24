// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmShapeParamRows.h"
// For `UCataclysmAilments::KindNamedInASkillRow`, which checks a `GroundAilment` (issue #2972).
#include "AbilitySystem/CataclysmAilments.h"
#include "Cataclysm.h"
#include "GameplayTagsManager.h"

namespace
{
	/**
	 * The shape names, spelled exactly as the Shape column writes them.
	 *
	 * The generator holds the same eight names in SHAPE_PARAMS. They are two
	 * lists of the same thing and they can disagree, so
	 * Cataclysm.SkillShape.EveryShapeInTheDataHasATemplate compares them: it
	 * reads every Shape value out of the generated table and fails on one this
	 * function does not know.
	 *
	 * THEY DID DISAGREE, AND THE TEST WAS THE ONLY THING THAT SAID SO. Deployable
	 * was added to the generator on issue #338 and not added here, so for as long
	 * as nobody ran the full automation suite the three skills naming it were
	 * granted a placeholder that filled the slot and did nothing. Issue #621.
	 */
	struct FShapeName
	{
		ECataclysmSkillShape Shape;
		const TCHAR* Name;
	};

	constexpr FShapeName ShapeNames[] = {
		{ ECataclysmSkillShape::Strike,     TEXT("Strike")     },
		{ ECataclysmSkillShape::Projectile, TEXT("Projectile") },
		{ ECataclysmSkillShape::SelfBuff,   TEXT("SelfBuff")   },
		{ ECataclysmSkillShape::Movement,   TEXT("Movement")   },
		{ ECataclysmSkillShape::Summon,     TEXT("Summon")     },
		{ ECataclysmSkillShape::Deployable, TEXT("Deployable") },
		{ ECataclysmSkillShape::Aura,       TEXT("Aura")       },
		{ ECataclysmSkillShape::Debuff,     TEXT("Debuff")     },
	};

	struct FMovementModeName
	{
		ECataclysmMovementMode Mode;
		const TCHAR* Name;
	};

	constexpr FMovementModeName MovementModeNames[] = {
		{ ECataclysmMovementMode::Leap,   TEXT("Leap")   },
		{ ECataclysmMovementMode::Charge, TEXT("Charge") },
		{ ECataclysmMovementMode::Blink,  TEXT("Blink")  },
		{ ECataclysmMovementMode::Swap,   TEXT("Swap")   },
		{ ECataclysmMovementMode::Recall, TEXT("Recall") },
		{ ECataclysmMovementMode::Flicker, TEXT("Flicker") },
		{ ECataclysmMovementMode::Inside, TEXT("Inside") },
	};
}

/**
 * The W6 `Grants` vocabulary, the War weapon skills (issue #2972, ruled 2026-11-28). NAMED RATHER THAN ANONYMOUS, because
 * a unity build joins .cpp files and their anonymous namespaces with them.
 */
namespace CataclysmSkillShapeGrants
{
	/**
	 * The stats a self buff may grant, as the pipeline names them. `damage` goes to the skill-scoped modifiers
	 * (`UCataclysmAbilitySystemComponent::AddStatModifier`); every other one is an attribute's stat line. THE SAME LIST AS
	 * `GRANT_STATS` IN `tools/generate_datatables.py`, which `tools/tests/test_war_skills_grants.py` compares.
	 */
	// `cannot_walk` AND `debuff_duration_taken` JOINED WITH THE WAR WEAPON SKILLS' SLICE WS4a (issue #2972, 2026-11-29):
	// Fortify's "You cannot move while braced" (the WS4 plan's P1; a flag with no attribute, read by
	// `UCataclysmSkillEffects::CannotWalkByARow`), and Iron Skin's "reducing stagger duration by 60%", a
	// `debuff_duration_taken` grant scoped to `State.Staggered`, which `UCataclysmDebuffs::DurationOn` asks with the tag
	// being laid (in place of the plan's P3, a new stat, which the existing one with a scope makes unnecessary).
	static const TCHAR* const GrantStatNames[] = {
		TEXT("armor"), TEXT("attack_speed"), TEXT("evasion"), TEXT("block_chance"), TEXT("damage_reduction"),
		TEXT("damage_taken"), TEXT("damage"), TEXT("cannot_walk"), TEXT("debuff_duration_taken"),
	};

	/** The one stat a `per=` part may scale: the skill-scoped damage, priced at the blow with the whole state. */
	static const TCHAR* const ScaledGrantStat = TEXT("damage");

	/** The two stats a `scope=` part may narrow: their askers pass a tag container (the skill's; the effect laid). */
	static const TCHAR* const ScopedGrantStats[] = {TEXT("damage"), TEXT("debuff_duration_taken")};

	/**
	 * Read an entry's optional fourth part, `per=<scale>`, `when=<condition>[/<value>]` or `scope=<tag>` (slice WS4a, the
	 * WS4 plan's P2), onto `Out`, whose stat is already read. False, with the reason, for a part of no known kind, a name
	 * the stat pipeline does not know, a tag that is not registered, a value that is not a number, a scale or a scope on a
	 * stat whose asker cannot honour it, and a modifier `UCataclysmStatPipeline::ValidateModifier` would refuse to lay.
	 */
	static bool ReadGrantPart(const FString& Part, const FString& Entry, FCataclysmSkillGrant& Out, FString& OutProblem)
	{
		FString Kind;
		FString Named;
		if (!Part.Split(TEXT("="), &Kind, &Named))
		{
			OutProblem = FString::Printf(TEXT("Grants entry %s: its fourth part is not per=, when= or scope="), *Entry);
			return false;
		}
		Kind.TrimStartAndEndInline();
		Named.TrimStartAndEndInline();
		if (Kind.Equals(TEXT("per"), ESearchCase::IgnoreCase))
		{
			if (!Out.Stat.ToString().Equals(ScaledGrantStat, ESearchCase::IgnoreCase))
			{
				OutProblem = FString::Printf(TEXT("Grants entry %s: per= scales damage alone"), *Entry);
				return false;
			}
			if (!UCataclysmStatPipeline::ScaleNamed(Named, Out.Scale))
			{
				OutProblem = FString::Printf(TEXT("Grants entry %s: per=%s names no scale"), *Entry, *Named);
				return false;
			}
			Out.ScaleStep = 1.0f;
		}
		else if (Kind.Equals(TEXT("when"), ESearchCase::IgnoreCase))
		{
			FString ConditionName = Named;
			FString ValueText;
			const bool bHasValue = Named.Split(TEXT("/"), &ConditionName, &ValueText);
			ConditionName.TrimStartAndEndInline();
			ValueText.TrimStartAndEndInline();
			if (!UCataclysmStatPipeline::ConditionNamed(ConditionName, Out.Condition))
			{
				OutProblem = FString::Printf(TEXT("Grants entry %s: when=%s names no condition"), *Entry, *ConditionName);
				return false;
			}
			if (bHasValue)
			{
				if (ValueText.IsEmpty() || !ValueText.IsNumeric())
				{
					OutProblem = FString::Printf(TEXT("Grants entry %s: %s is not a number"), *Entry, *ValueText);
					return false;
				}
				Out.ConditionValue = FCString::Atof(*ValueText);
			}
		}
		else if (Kind.Equals(TEXT("scope"), ESearchCase::IgnoreCase))
		{
			bool bScopable = false;
			for (const TCHAR* const Stat : ScopedGrantStats)
			{
				bScopable = bScopable || Out.Stat.ToString().Equals(Stat, ESearchCase::IgnoreCase);
			}
			if (!bScopable)
			{
				OutProblem = FString::Printf(TEXT("Grants entry %s: scope= narrows damage and debuff_duration_taken alone"),
											 *Entry);
				return false;
			}
			Out.Scope = FGameplayTag::RequestGameplayTag(FName(*Named), /*ErrorIfNotFound=*/false);
			if (!Out.Scope.IsValid())
			{
				OutProblem = FString::Printf(TEXT("Grants entry %s: scope=%s is not a registered tag"), *Entry, *Named);
				return false;
			}
		}
		else
		{
			OutProblem = FString::Printf(TEXT("Grants entry %s: its fourth part is not per=, when= or scope="), *Entry);
			return false;
		}

		// AND WHAT `LayGrants` WILL LAY MUST BE A MODIFIER THE PIPELINE TAKES, asked here so a row the pipeline would refuse
		// at the cast is refused at the read instead: a scale that needs a stack key, a threshold out of its bounds.
		FCataclysmStatModifier Probe;
		Probe.Bucket = Out.Bucket;
		Probe.Source = ECataclysmModifierSource::SkillBuff;
		Probe.Value = Out.Value;
		Probe.Scale = Out.Scale;
		Probe.ScaleStep = Out.ScaleStep;
		Probe.Condition = Out.Condition;
		Probe.ConditionValue = Out.ConditionValue;
		const FString Refusal = UCataclysmStatPipeline::ValidateModifier(Probe);
		if (!Refusal.IsEmpty())
		{
			OutProblem = FString::Printf(TEXT("Grants entry %s: the stat pipeline refuses it: %s"), *Entry, *Refusal);
			return false;
		}
		return true;
	}

	/** The kinds, the passive table's `ValueKind` words, and the bucket each names. `removed` is not a grant. */
	struct FGrantKindName
	{
		const TCHAR* Name;
		ECataclysmStatBucket Bucket;
	};

	static const FGrantKindName GrantKindNames[] = {
		{ TEXT("flat"),      ECataclysmStatBucket::Flat },
		{ TEXT("increased"), ECataclysmStatBucket::Increased },
		{ TEXT("more"),      ECataclysmStatBucket::More },
	};

	/**
	 * Read one `stat:kind:value` entry, with its optional fourth part (`ReadGrantPart`, slice WS4a). False, with the
	 * reason, for anything not three or four parts, a stat or a kind outside the two lists above, a figure that is not a
	 * number, a figure of nought, which grants nothing, and a fourth part `ReadGrantPart` refuses.
	 */
	static bool ReadGrant(const FString& Piece, FCataclysmSkillGrant& Out, FString& OutProblem)
	{
		TArray<FString> Parts;
		Piece.ParseIntoArray(Parts, TEXT(":"), /*InCullEmpty=*/false);
		const FString Entry = Piece.TrimStartAndEnd();
		if (Parts.Num() != 3 && Parts.Num() != 4)
		{
			OutProblem = FString::Printf(TEXT("Grants entry %s is not stat:kind:value"), *Entry);
			return false;
		}
		for (FString& Part : Parts)
		{
			Part.TrimStartAndEndInline();
		}

		bool bStatKnown = false;
		for (const TCHAR* const Name : GrantStatNames)
		{
			if (Parts[0].Equals(Name, ESearchCase::IgnoreCase))
			{
				Out.Stat = FName(Name);
				bStatKnown = true;
				break;
			}
		}
		if (!bStatKnown)
		{
			OutProblem = FString::Printf(TEXT("Grants entry %s names no stat a buff may grant"), *Entry);
			return false;
		}

		bool bKindKnown = false;
		for (const FGrantKindName& Kind : GrantKindNames)
		{
			if (Parts[1].Equals(Kind.Name, ESearchCase::IgnoreCase))
			{
				Out.Bucket = Kind.Bucket;
				bKindKnown = true;
				break;
			}
		}
		if (!bKindKnown)
		{
			OutProblem = FString::Printf(TEXT("Grants entry %s names no kind (flat, increased or more)"), *Entry);
			return false;
		}

		if (Parts[2].IsEmpty() || !Parts[2].IsNumeric())
		{
			OutProblem = FString::Printf(TEXT("Grants entry %s: %s is not a number"), *Entry, *Parts[2]);
			return false;
		}
		Out.Value = FCString::Atof(*Parts[2]);
		if (Out.Value == 0.0f)
		{
			OutProblem = FString::Printf(TEXT("Grants entry %s grants nothing"), *Entry);
			return false;
		}
		return Parts.Num() == 3 || ReadGrantPart(Parts[3], Entry, Out, OutProblem);
	}
}

ECataclysmSkillShape UCataclysmSkillShapes::ShapeFromName(const FString& ShapeName)
{
	for (const FShapeName& Entry : ShapeNames)
	{
		if (ShapeName.Equals(Entry.Name, ESearchCase::IgnoreCase))
		{
			return Entry.Shape;
		}
	}
	return ECataclysmSkillShape::None;
}

FString UCataclysmSkillShapes::NameOfShape(ECataclysmSkillShape Shape)
{
	for (const FShapeName& Entry : ShapeNames)
	{
		if (Entry.Shape == Shape)
		{
			return Entry.Name;
		}
	}
	return FString();
}

/** What `StatusTagFor` remembers. NAMED RATHER THAN ANONYMOUS, because a unity build puts several files into one. */
namespace CataclysmStatusTags
{
	/** Every status tag found so far, by the effect's name as it was asked for. */
	TMap<FString, FGameplayTag> ByEffectName;

	/** How many times the tag list has been searched for an effect's name. Read by the tests only. */
	int32 Searches = 0;
}

FGameplayTag UCataclysmSkillShapes::StatusTagFor(const FString& EffectName)
{
	if (EffectName.IsEmpty())
	{
		return FGameplayTag();
	}

	// A TAG ONCE FOUND IS REMEMBERED, because this is asked in every frame: a creature's walking speed asks for three
	// status tags, and each search below builds up to four texts. Issue #3032.
	//
	// THE ANSWER IS THE SAME ONE. A name is compared here without regard to case, as the tag list compares it. A name
	// that has no tag is not remembered and is searched for at every call, so a tag added while the editor is open is
	// found; one taken out of the list while the editor is open is answered until the editor closes.
	//
	// ON THE GAME THREAD ONLY, which is where every caller is today. A call from another thread searches, rather than
	// reading a map the game thread may be adding to.
	const bool bRemembers = IsInGameThread();
	if (bRemembers)
	{
		if (const FGameplayTag* const Remembered = CataclysmStatusTags::ByEffectName.Find(EffectName))
		{
			return *Remembered;
		}
		++CataclysmStatusTags::Searches;
	}

	// A tag segment allows only letters, digits and underscores, and the effect
	// names in the design carry spaces and apostrophes. The same rule is applied
	// by tag_segment in tools/generate_gameplay_tags.py, which is what creates
	// the tag this then asks for.
	FString Segment;
	Segment.Reserve(EffectName.Len());
	for (const TCHAR Character : EffectName)
	{
		if (FChar::IsAlnum(Character))
		{
			Segment.AppendChar(Character);
		}
	}
	if (Segment.IsEmpty())
	{
		return FGameplayTag();
	}

	// THE THREE BRANCHES IN TURN, AND THE VOCABULARY DECIDES WHICH. Issue #1145.
	// A status effect's tag now carries the sheet it came from --
	// `Status.Debuff.Cripple`, `Status.Buff.Commander`, `Status.DoT.Bleed` -- so
	// that anything asking whether an effect harms can read the tag instead of
	// keeping a list of names by hand.
	//
	// ASKED RATHER THAN LOOKED UP, so this needs no data table and cannot
	// disagree with the tag list. `tools/generate_gameplay_tags.py` refuses to
	// emit one effect name under two branches, so at most one of these three is
	// a declared tag and the order below cannot change the answer.
	//
	// THE CALLER STILL PASSES ONLY A NAME. Every skill cell in
	// `game/Data/WeaponSkills.csv` writes `Effect=Cripple`, which is the effect's
	// name and says nothing about its kind, and that is what makes the sheet the
	// single place the kind is decided.
	static const TCHAR* const Branches[] = {TEXT("Debuff"), TEXT("Buff"),
											TEXT("DoT")};
	for (const TCHAR* const Branch : Branches)
	{
		const FGameplayTag Found = UGameplayTagsManager::Get().RequestGameplayTag(
			FName(*FString::Printf(TEXT("Status.%s.%s"), Branch, *Segment)),
			/*ErrorIfNotFound=*/false);
		if (Found.IsValid())
		{
			if (bRemembers)
			{
				CataclysmStatusTags::ByEffectName.Add(EffectName, Found);
			}
			return Found;
		}
	}

	return FGameplayTag();
}

int32 UCataclysmSkillShapes::StatusTagSearchesForTests()
{
	return CataclysmStatusTags::Searches;
}

FGameplayTagContainer UCataclysmSkillShapes::TagsFromCell(const FString& Cell)
{
	FGameplayTagContainer Tags;
	if (Cell.IsEmpty())
	{
		return Tags;
	}

	TArray<FString> Names;
	Cell.ParseIntoArray(Names, TEXT(","), /*InCullEmpty=*/true);
	for (FString& Name : Names)
	{
		Name.TrimStartAndEndInline();
		if (Name.IsEmpty())
		{
			continue;
		}

		const FGameplayTag Tag = UGameplayTagsManager::Get().RequestGameplayTag(
			FName(*Name), /*ErrorIfNotFound=*/false);
		if (Tag.IsValid())
		{
			Tags.AddTag(Tag);
		}
		else
		{
			UE_LOG(LogCataclysm, Warning,
				TEXT("'%s' is not a registered gameplay tag, so it scopes "
					 "nothing. Regenerate the tags with "
					 "tools/generate_gameplay_tags.py."), *Name);
		}
	}

	return Tags;
}

FCataclysmSkillShapeParams UCataclysmSkillShapes::ParseParams(
	const FString& Text, FString* OutError)
{
	FCataclysmSkillShapeParams Params;
	if (OutError)
	{
		OutError->Reset();
	}
	if (Text.IsEmpty())
	{
		return Params;
	}

	const auto Fail = [&Params, OutError](const FString& Reason)
	{
		Params.bValid = false;
		if (OutError && OutError->IsEmpty())
		{
			*OutError = Reason;
		}
	};

	TArray<FString> Entries;
	Text.ParseIntoArray(Entries, TEXT(";"), /*InCullEmpty=*/true);

	for (const FString& Entry : Entries)
	{
		FString Key;
		FString Value;
		if (!Entry.Split(TEXT("="), &Key, &Value))
		{
			Fail(FString::Printf(TEXT("%s is not Key=Value"), *Entry.TrimStartAndEnd()));
			continue;
		}
		Key.TrimStartAndEndInline();
		Value.TrimStartAndEndInline();

		// Everything but Mode, Effect and Minions is a number, so it is read once
		// here rather than in each branch below.
		//
		// THIS LIST IS `TEXT_PARAMS` IN `tools/generate_datatables.py` AND IT
		// WAS SHORT BY ONE. Minions was missing, so "Minions=Imp:1" went through
		// FCString::Atof, came back 0, and the guard below rejected the entire
		// parameter cell -- taking Count and MaxActive down with it. Every summon
		// skill therefore arrived with no idea what it summoned. Issue #622.
		// EIGHT MORE JOINED THIS LIST ON 2026-09-01. Each names a value from a
		// closed set the generator holds -- ForcedMovement=Pin, Terrain=Wall,
		// ScalingSource=Burning and so on. Left off this list they would each
		// have gone through Atof, come back 0, and failed the guard below,
		// which marks the WHOLE cell invalid: the same failure Minions caused
		// on issue #622, where every summon lost its Count and MaxActive too.
		// AND `SpreadWhen` JOINED ON 2026-09-02, for the same reason as the eight
		// above: it names a condition rather than a number, so leaving it off
		// would fail the guard below and take the whole cell down -- which for
		// Hex of Cinders means losing its range, its target cap and the curse it
		// applies, not only the spread.
		static const TCHAR* const TextKeys[] = {
			TEXT("Mode"), TEXT("Effect"), TEXT("Minions"),
			TEXT("ScalingSource"), TEXT("ForcedMovement"), TEXT("Terrain"),
			TEXT("Requires"), TEXT("ChargeBreaksOn"), TEXT("RefundsCooldown"),
			TEXT("TargetMode"), TEXT("OnDeath"), TEXT("SpreadWhen"),
			TEXT("Immune"), TEXT("HoldForbids"),
			// AND TWO MORE ON 2026-11-17 FOR THE STALKER'S KITS, issue #2580: an ailment's name and a pick. Each would
			// otherwise go through Atof and take the whole cell down, as `Minions` did on #622.
			TEXT("Ailment"), TEXT("EffectPick"),
			// AND ONE ON 2026-11-24 FOR THE DEATH SKILLS, issue #2885 slice DS3, N5: the kind that rises, a name.
			TEXT("RisesAs"),
			// AND WHAT AN AURA'S ALLIES CANNOT BE, on 2026-11-25 for War's Blood and Iron: "Slow", in `Immune`'s words.
			TEXT("AllyImmune"),
			// AND WHAT A SELF BUFF GRANTS, on 2026-11-28 for the War weapon skills' W6 (issue #2972): a list of
			// `stat:kind:value`, read below entry by entry, as `Minions` is.
			TEXT("Grants"),
			// AND WHAT A SKILL'S OWN GROUND LAYS, on 2026-11-28 for the War Greatsword's Sundering Throw (issue #2972):
			// an ailment's name, checked below against the ailments the game has.
			TEXT("GroundAilment"),
			// AND WHAT A KILLING BLOW'S GORE AND A LEFT TRAP'S BLAST LAY, on 2026-11-29 for the War weapon skills' slice
			// WS4c (issue #2972, P9 and P17): each an ailment's name, checked below as `GroundAilment` is.
			TEXT("OnDeathAilment"), TEXT("TrapAilment"),
		};
		bool bIsNumber = true;
		for (const TCHAR* const TextKey : TextKeys)
		{
			if (Key.Equals(TextKey, ESearchCase::IgnoreCase))
			{
				bIsNumber = false;
				break;
			}
		}
		const float Number = bIsNumber ? FCString::Atof(*Value) : 0.0f;
		if (bIsNumber && Number == 0.0f && !Value.Equals(TEXT("0")))
		{
			// Atof returns 0 for text it cannot read, so a misspelled value and
			// a deliberate zero are the same number. Told apart here because a
			// zero radius is a skill that hits nothing.
			Fail(FString::Printf(TEXT("%s=%s is not a number"), *Key, *Value));
			continue;
		}

		static constexpr float ToCm = FCataclysmSkillShapeParams::CentimetresPerMetre;

		// Set by the first half of the chain below when it does not read this key, so the second half is asked.
		bool bKeyStillUnread = false;

		if (Key.Equals(TEXT("Radius"), ESearchCase::IgnoreCase))
		{
			Params.RadiusCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("Range"), ESearchCase::IgnoreCase))
		{
			Params.RangeCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("Angle"), ESearchCase::IgnoreCase))
		{
			Params.AngleDegrees = Number;
		}
		else if (Key.Equals(TEXT("MaxTargets"), ESearchCase::IgnoreCase))
		{
			Params.MaxTargets = FMath::RoundToInt(Number);
		}
		else if (Key.Equals(TEXT("Duration"), ESearchCase::IgnoreCase))
		{
			Params.Duration = Number;
		}
		else if (Key.Equals(TEXT("Interval"), ESearchCase::IgnoreCase))
		{
			Params.Interval = Number;
		}
		else if (Key.Equals(TEXT("Pierce"), ESearchCase::IgnoreCase))
		{
			Params.Pierce = FMath::RoundToInt(Number);
		}
		else if (Key.Equals(TEXT("Returns"), ESearchCase::IgnoreCase))
		{
			Params.bReturns = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("Speed"), ESearchCase::IgnoreCase))
		{
			// Written in centimetres per second already. It is the one distance
			// the sheet does not write in metres, because a projectile speed in
			// metres per second reads oddly next to Unreal's own defaults.
			Params.SpeedCmPerSecond = Number;
		}
		else if (Key.Equals(TEXT("Knockback"), ESearchCase::IgnoreCase))
		{
			Params.KnockbackCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("Count"), ESearchCase::IgnoreCase))
		{
			Params.Count = FMath::RoundToInt(Number);
		}
		else if (Key.Equals(TEXT("MaxActive"), ESearchCase::IgnoreCase))
		{
			Params.MaxActive = FMath::RoundToInt(Number);
		}
		else if (Key.Equals(TEXT("Burn"), ESearchCase::IgnoreCase))
		{
			Params.bBurns = Number != 0.0f;
		}
		// AND A BUFF MAY BURN WHOEVER STRIKES ITS HOLDER, which is a different
		// question from whom the skill itself burns. The Greataxe's Burning
		// Wrath: "any enemy that strikes you in melee is set alight".
		else if (Key.Equals(TEXT("BurnsAttackers"), ESearchCase::IgnoreCase))
		{
			Params.bBurnsAttackers = Number != 0.0f;
		}
		// WHAT THE CASTER CANNOT BE SUBJECTED TO WHILE THIS RUNS. Seven rows
		// across four weapons state one, and section VI of the design document
		// sanctions skill-stated immunity outright.
		else if (Key.Equals(TEXT("Immune"), ESearchCase::IgnoreCase))
		{
			Params.Immune = Value;
		}
		// AND WHAT EVERY ALLY INSIDE AN AURA CANNOT BE, whatever the caster wears. War's Blood and Iron, 2026-11-25.
		else if (Key.Equals(TEXT("AllyImmune"), ESearchCase::IgnoreCase))
		{
			Params.AllyImmune = Value;
		}
		else if (Key.Equals(TEXT("GroundRadius"), ESearchCase::IgnoreCase))
		{
			Params.GroundRadiusCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("GroundDuration"), ESearchCase::IgnoreCase))
		{
			Params.GroundDuration = Number;
		}
		else if (Key.Equals(TEXT("GroundPercent"), ESearchCase::IgnoreCase))
		{
			Params.GroundPercent = Number;
		}
		else if (Key.Equals(TEXT("GroundHitsAllies"), ESearchCase::IgnoreCase))
		{
			Params.bGroundHitsAllies = Number != 0.0f;
		}
		// MOLTEN CLEAVE'S LINE OF SLAG ACROSS ITS ARC, 2026-12-18. See `bGroundAcrossArc`.
		else if (Key.Equals(TEXT("GroundAcrossArc"), ESearchCase::IgnoreCase))
		{
			Params.bGroundAcrossArc = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("Arc"), ESearchCase::IgnoreCase))
		{
			Params.ArcHeightFraction = Number;
		}
		else if (Key.Equals(TEXT("StunSeconds"), ESearchCase::IgnoreCase))
		{
			Params.StunSeconds = Number;
		}
		else if (Key.Equals(TEXT("StunRadius"), ESearchCase::IgnoreCase))
		{
			// WHOM A MOVE STUNS, 2026-12-23. Refused at nought or less, which would stun nobody.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("StunRadius=%s must be above nought"), *Value));
				continue;
			}
			Params.StunRadiusCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("StunTargets"), ESearchCase::IgnoreCase))
		{
			if (Number < 1.0f || Number != FMath::FloorToFloat(Number))
			{
				Fail(FString::Printf(TEXT("StunTargets=%s must be a whole number of 1 or more"), *Value));
				continue;
			}
			Params.StunTargets = FMath::FloorToInt(Number);
		}
		else if (Key.Equals(TEXT("BlockedDamageWithin"), ESearchCase::IgnoreCase))
		{
			// SHIELD BASH'S BONUS AFTER A BLOCK, 2026-12-23. Refused at nought or less, a bonus nothing could earn.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("BlockedDamageWithin=%s must be above nought"), *Value));
				continue;
			}
			Params.BlockedDamageWithinSeconds = Number;
		}
		else if (Key.Equals(TEXT("FinalHitPercent"), ESearchCase::IgnoreCase))
		{
			Params.FinalHitPercent = Number;
		}
		else if (Key.Equals(TEXT("HealthCostPercent"), ESearchCase::IgnoreCase))
		{
			Params.HealthCostPercent = Number;
		}
		else if (Key.Equals(TEXT("HealthPercent"), ESearchCase::IgnoreCase))
		{
			// A DIFFERENT NUMBER FROM THE ONE ABOVE, despite the names. That one
			// is a cost in the caster's own health; this one raises the health of
			// what the skill deploys above that minion type's own. Iron Fortress
			// is the only skill that states it, at 150. Handled after
			// HealthCostPercent only because that is where the riders sit; the
			// comparison is exact, so the order does not matter.
			Params.MinionHealthPercent = Number;
		}
		// --- Scaling ---------------------------------------------------
		//
		// `IncreasePerBurning` WAS HERE UNTIL 2026-09-01. It said two things at
		// once -- what the number was per, and which bucket it joined -- and it
		// joined the additive one, where a self buff competed with every gear
		// affix the character wore. It is now MoreDamagePer with
		// ScalingSource=Burning beside it, and UCataclysmSelfBuffSkill puts it
		// in the multiplicative bucket, which is what "4% more" means.
		else if (Key.Equals(TEXT("MoreDamagePer"), ESearchCase::IgnoreCase))
		{
			Params.MoreDamagePer = Number;
		}
		// AND A FLAT MULTIPLIER WHEN THE BLOW CAME FROM BEHIND, which is
		// Emberpierce's "40% more damage from behind". No `ScalingSource`,
		// because it counts nothing: the condition is where the attacker was
		// standing.
		else if (Key.Equals(TEXT("MoreDamageFromBehind"),
							ESearchCase::IgnoreCase))
		{
			Params.MoreDamageFromBehind = Number;
		}
		else if (Key.Equals(TEXT("IncreasedDamagePer"), ESearchCase::IgnoreCase))
		{
			Params.IncreasedDamagePer = Number;
		}
		else if (Key.Equals(TEXT("DurationPer"), ESearchCase::IgnoreCase))
		{
			Params.DurationPer = Number;
		}
		// The Death draft's N10, issue #2885 slice DS3: the ceiling on a flicker its deaths lengthen.
		else if (Key.Equals(TEXT("MaxDuration"), ESearchCase::IgnoreCase))
		{
			Params.MaxDuration = Number;
		}
		else if (Key.Equals(TEXT("ScalingSource"), ESearchCase::IgnoreCase))
		{
			// Not checked against the closed list here, for the same reason
			// Effect is not checked against the effect sheets: the generator
			// holds the only copy of that list and refuses anything outside it.
			Params.ScalingSource = Value;
		}
		else if (Key.Equals(TEXT("MaxDamagePercent"), ESearchCase::IgnoreCase))
		{
			Params.MaxDamagePercent = Number;
		}
		else if (Key.Equals(TEXT("MinDamagePercent"), ESearchCase::IgnoreCase))
		{
			Params.MinDamagePercent = Number;
		}
		else if (Key.Equals(TEXT("RangeIncrease"), ESearchCase::IgnoreCase))
		{
			Params.RangeIncrease = Number;
		}
		// The Death draft's N21 and N17, issue #2885 slice DS4: a buff's added melee reach, and its riders on every blow.
		else if (Key.Equals(TEXT("MeleeReachMetres"), ESearchCase::IgnoreCase))
		{
			Params.MeleeReachCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("EveryBlow"), ESearchCase::IgnoreCase))
		{
			Params.bEveryBlow = Number != 0.0f;
		}
		// The Death Crossbow draft's C2, issue #2885 slice DS5: a buff whose holder's critical strikes strike again.
		else if (Key.Equals(TEXT("StrikesOnCritical"), ESearchCase::IgnoreCase))
		{
			Params.bStrikesOnCritical = Number != 0.0f;
		}
		// --- Applied effect detail --------------------------------------
		else if (Key.Equals(TEXT("EffectDuration"), ESearchCase::IgnoreCase))
		{
			Params.EffectDuration = Number;
		}
		else if (Key.Equals(TEXT("EffectMagnitude"), ESearchCase::IgnoreCase))
		{
			Params.EffectMagnitude = Number;
		}
		// --- The Stalker's kits, issue #2580 -----------------------------
		else if (Key.Equals(TEXT("EffectPick"), ESearchCase::IgnoreCase))
		{
			Params.EffectPick = Value;
		}
		else if (Key.Equals(TEXT("Ailment"), ESearchCase::IgnoreCase))
		{
			// Not checked against the four names here, for the reason `Effect` is not: the generator holds the closed
			// set and refuses anything outside it.
			Params.Ailment = Value;
		}
		else if (Key.Equals(TEXT("DamageRollMin"), ESearchCase::IgnoreCase))
		{
			Params.DamageRollMin = Number;
		}
		else if (Key.Equals(TEXT("DamageRollMax"), ESearchCase::IgnoreCase))
		{
			Params.DamageRollMax = Number;
		}
		else if (Key.Equals(TEXT("AllyIncreasedDamage"), ESearchCase::IgnoreCase))
		{
			Params.AllyIncreasedDamage = Number;
		}
		else if (Key.Equals(TEXT("AllyMoreDamage"), ESearchCase::IgnoreCase))
		{
			Params.AllyMoreDamage = Number;
		}
		else if (Key.Equals(TEXT("BurnPassesOnDeath"), ESearchCase::IgnoreCase))
		{
			Params.BurnPassesOnDeath = Number;
		}
		else if (Key.Equals(TEXT("EnemyArmourRemoved"), ESearchCase::IgnoreCase))
		{
			Params.EnemyArmourRemoved = Number;
		}
		else if (Key.Equals(TEXT("EnemyMovementSpeedReduced"), ESearchCase::IgnoreCase))
		{
			Params.EnemyMovementSpeedReduced = Number;
		}
		else if (Key.Equals(TEXT("AllyMovementSpeed"), ESearchCase::IgnoreCase))
		{
			Params.AllyMovementSpeed = Number;
		}
		else if (Key.Equals(TEXT("HealthFromHitTaken"), ESearchCase::IgnoreCase))
		{
			Params.HealthFromHitTaken = Number;
		}
		else if (Key.Equals(TEXT("StoresFromHitTaken"), ESearchCase::IgnoreCase))
		{
			Params.StoresFromHitTaken = Number;
		}
		else if (Key.Equals(TEXT("StoreCapPercent"), ESearchCase::IgnoreCase))
		{
			Params.StoreCapPercent = Number;
		}
		else if (Key.Equals(TEXT("StoreSpentPerHit"), ESearchCase::IgnoreCase))
		{
			Params.StoreSpentPerHit = Number;
		}
		else if (Key.Equals(TEXT("OwnGroundRegenPercent"), ESearchCase::IgnoreCase))
		{
			Params.OwnGroundRegenPercent = Number;
		}
		else if (Key.Equals(TEXT("HoldForbids"), ESearchCase::IgnoreCase))
		{
			Params.HoldForbids = Value;
		}
		// --- Forced movement --------------------------------------------
		else if (Key.Equals(TEXT("ForcedMovement"), ESearchCase::IgnoreCase))
		{
			Params.ForcedMovement = Value;
		}
		else if (Key.Equals(TEXT("ForcedMovementDistance"), ESearchCase::IgnoreCase))
		{
			Params.ForcedMovementDistanceCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("ForcedMovementDuration"), ESearchCase::IgnoreCase))
		{
			Params.ForcedMovementDuration = Number;
		}
		// --- Terrain ----------------------------------------------------
		else if (Key.Equals(TEXT("Terrain"), ESearchCase::IgnoreCase))
		{
			Params.Terrain = Value;
		}
		else if (Key.Equals(TEXT("TerrainSize"), ESearchCase::IgnoreCase))
		{
			Params.TerrainSizeCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("TerrainDuration"), ESearchCase::IgnoreCase))
		{
			Params.TerrainDuration = Number;
		}
		// --- A bonus that grows while its holder stands (Unbroken, issue #1171)
		else if (Key.Equals(TEXT("MostMoreDamage"), ESearchCase::IgnoreCase))
		{
			Params.MostMoreDamage = Number;
		}
		else if (Key.Equals(TEXT("MovingLosesMoreDamage"), ESearchCase::IgnoreCase))
		{
			Params.MovingLosesMoreDamage = Number;
		}
		else if (Key.Equals(TEXT("GroundAtStartOnly"), ESearchCase::IgnoreCase))
		{
			// A switch written 1: a blink's ground where it began alone. What it needs beside it is asked after the loop.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("GroundAtStartOnly=%s must be 1"), *Value));
				continue;
			}
			Params.bGroundAtStartOnly = true;
		}
		else
		{
			bKeyStillUnread = true;
		}

		// THE CHAIN OF KEYS IS IN TWO HALVES, BECAUSE MSVC COUNTS EVERY `else if` AS ONE MORE LEVEL OF NESTING. With
		// about 120 keys in one chain the compiler stopped with C1061, "blocks nested too deeply" (window ws2-w1's first
		// build, issue #2972). The first half ends above by marking the key unread; this half reads it, and ends in the
		// refusal of a key no shape reads. A NEW KEY GOES IN THE FIRST HALF, ABOVE: this one was full at 116 keys on
		// 2026-12-23, when two more stopped the compiler again, and the first held 64. Every branch kept its text when the chain
		// was split; `Cataclysm.SkillShape.AKeyFromEachHalfOfTheChainIsReadAndAnUnknownOneIsRefused` reads one key from
		// each half.
		if (!bKeyStillUnread)
		{
			// The first half read it.
		}
		// --- Conditions and commitment ----------------------------------
		else if (Key.Equals(TEXT("Requires"), ESearchCase::IgnoreCase))
		{
			Params.Requires = Value;
		}
		else if (Key.Equals(TEXT("ChargeTime"), ESearchCase::IgnoreCase))
		{
			Params.ChargeTime = Number;
		}
		else if (Key.Equals(TEXT("ChargeBreaksOn"), ESearchCase::IgnoreCase))
		{
			Params.ChargeBreaksOn = Value;
		}
		// --- Consumption ------------------------------------------------
		else if (Key.Equals(TEXT("ConsumeBurn"), ESearchCase::IgnoreCase))
		{
			Params.bConsumeBurn = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("ConsumeRadius"), ESearchCase::IgnoreCase))
		{
			Params.ConsumeRadiusCm = Number * ToCm;
		}
		// --- Spreading fire from a target that already carries something --
		else if (Key.Equals(TEXT("SpreadWhen"), ESearchCase::IgnoreCase))
		{
			Params.SpreadWhen = Value;
		}
		else if (Key.Equals(TEXT("SpreadRadius"), ESearchCase::IgnoreCase))
		{
			Params.SpreadRadiusCm = Number * ToCm;
		}
		// --- On death ---------------------------------------------------
		else if (Key.Equals(TEXT("OnDeath"), ESearchCase::IgnoreCase))
		{
			Params.OnDeath = Value;
		}
		else if (Key.Equals(TEXT("OnDeathRange"), ESearchCase::IgnoreCase))
		{
			Params.OnDeathRangeCm = Number * ToCm;
		}
		// The Death draft's N5, issue #2885 slice DS3: the kind that rises from a creature dying under the curse.
		else if (Key.Equals(TEXT("RisesAs"), ESearchCase::IgnoreCase))
		{
			Params.RisesAs = Value;
		}
		// The Death draft's N14, issue #2885 slice DS5: the share of its maximum health a wounded creature bursts for.
		else if (Key.Equals(TEXT("BurstPercentOfMaximumHealth"), ESearchCase::IgnoreCase))
		{
			Params.BurstPercentOfMaximumHealth = Number;
		}
		// The Death draft's N6 and N8, issue #2885 slice DS3: Fervour paid for a kill, and Fervour held from decay.
		else if (Key.Equals(TEXT("KillFervour"), ESearchCase::IgnoreCase))
		{
			Params.KillFervour = Number;
		}
		else if (Key.Equals(TEXT("HoldsFervour"), ESearchCase::IgnoreCase))
		{
			Params.bHoldsFervour = Number != 0.0f;
		}
		// The Death draft's N13 and N15, issue #2885 slice DS4: a strike spending every Fervour held, and one cashing in
		// its caster's Poison, Bleed and Necrosis around it.
		else if (Key.Equals(TEXT("SpendsAllFervour"), ESearchCase::IgnoreCase))
		{
			Params.bSpendsAllFervour = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("CashInRadius"), ESearchCase::IgnoreCase))
		{
			Params.CashInRadiusCm = Number * ToCm;
		}
		// The Death draft's N19, issue #2885 slice DS5: Fervour for each enemy a flying shot lands on, to a cap a cast.
		else if (Key.Equals(TEXT("HitFervour"), ESearchCase::IgnoreCase))
		{
			Params.HitFervour = Number;
		}
		else if (Key.Equals(TEXT("HitFervourPerCast"), ESearchCase::IgnoreCase))
		{
			Params.HitFervourPerCast = Number;
		}
		// THE WAR WEAPON SKILLS' ON-HIT KEYS, slice WS1 (issue #2972, 2026-11-28): W1 to W5.
		else if (Key.Equals(TEXT("AilmentChance"), ESearchCase::IgnoreCase))
		{
			Params.AilmentChancePercent = Number;
		}
		else if (Key.Equals(TEXT("AilmentMagnitude"), ESearchCase::IgnoreCase))
		{
			Params.AilmentMagnitude = Number;
		}
		else if (Key.Equals(TEXT("ArmourRemoved"), ESearchCase::IgnoreCase))
		{
			Params.ArmourRemovedPercent = Number;
		}
		else if (Key.Equals(TEXT("ArmourRemovedDuration"), ESearchCase::IgnoreCase))
		{
			Params.ArmourRemovedSeconds = Number;
		}
		else if (Key.Equals(TEXT("ArmourRemovedCap"), ESearchCase::IgnoreCase))
		{
			Params.ArmourRemovedCap = FMath::Max(0, FMath::RoundToInt(Number));
		}
		else if (Key.Equals(TEXT("DamageTakenIncreased"), ESearchCase::IgnoreCase))
		{
			Params.DamageTakenIncreasedPercent = Number;
		}
		else if (Key.Equals(TEXT("DamageTakenIncreasedDuration"), ESearchCase::IgnoreCase))
		{
			Params.DamageTakenIncreasedSeconds = Number;
		}
		else if (Key.Equals(TEXT("Stagger"), ESearchCase::IgnoreCase))
		{
			Params.StaggerSeconds = Number;
		}
		// The Death Crossbow draft's C1, issue #2885 slice DS5: a nail's critical strike chance, and the nails' ceiling.
		else if (Key.Equals(TEXT("CritChanceAgainst"), ESearchCase::IgnoreCase))
		{
			Params.CritChanceAgainst = Number;
		}
		else if (Key.Equals(TEXT("CritChanceAgainstMax"), ESearchCase::IgnoreCase))
		{
			Params.CritChanceAgainstMax = Number;
		}
		// --- Projectile extras ------------------------------------------
		else if (Key.Equals(TEXT("Bounces"), ESearchCase::IgnoreCase))
		{
			Params.Bounces = FMath::RoundToInt(Number);
		}
		else if (Key.Equals(TEXT("SpreadCurses"), ESearchCase::IgnoreCase))
		{
			Params.SpreadCurses = FMath::RoundToInt(Number);
		}
		else if (Key.Equals(TEXT("TargetMode"), ESearchCase::IgnoreCase))
		{
			Params.TargetMode = Value;
		}
		else if (Key.Equals(TEXT("ScalesWithAttackSpeed"), ESearchCase::IgnoreCase))
		{
			Params.bScalesWithAttackSpeed = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("CommandStrike"), ESearchCase::IgnoreCase))
		{
			Params.bCommandStrike = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("TetherTargets"), ESearchCase::IgnoreCase))
		{
			Params.TetherTargets = FMath::RoundToInt(Number);
		}
		else if (Key.Equals(TEXT("TetherLength"), ESearchCase::IgnoreCase))
		{
			Params.TetherLengthCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("TetherDuration"), ESearchCase::IgnoreCase))
		{
			Params.TetherDuration = Number;
		}
		// --- Summon extras ----------------------------------------------
		else if (Key.Equals(TEXT("Possess"), ESearchCase::IgnoreCase))
		{
			Params.bPossess = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("FervourReserve"), ESearchCase::IgnoreCase))
		{
			Params.FervourReserve = Number;
		}
		// The Saboteur rework's slice (a), 2026-12-02: what each trap a Deployable row places reserves.
		else if (Key.Equals(TEXT("TrapFervourReserve"), ESearchCase::IgnoreCase))
		{
			Params.TrapFervourReserve = Number;
		}
		else if (Key.Equals(TEXT("HealthThresholdPercent"), ESearchCase::IgnoreCase))
		{
			Params.HealthThresholdPercent = Number;
		}
		// The Death Crossbow draft's C3, issue #2885: what the row raises or places taunts the enemies near it.
		else if (Key.Equals(TEXT("Taunts"), ESearchCase::IgnoreCase))
		{
			Params.bTaunts = Number != 0.0f;
			// AND THE FIGURE, which a self buff reads as its taunt's seconds (the War Warhammer's Warcry, issue #2972).
			// Whether a radius stands beside it is asked after the loop, because the cell may state `Radius` after it.
			Params.TauntSeconds = Number;
		}
		// The Death Crossbow draft's C4, the Death finish slice A (2026-11-26): what the row places widens its placer's
		// Siphon (the Effigy).
		else if (Key.Equals(TEXT("SiphonsAround"), ESearchCase::IgnoreCase))
		{
			Params.bSiphonsAround = Number != 0.0f;
		}
		// The Death draft's N1 and N11, issue #2885: a raise that stands until destroyed, and minions that lay the
		// row's effect with their blows.
		else if (Key.Equals(TEXT("Permanent"), ESearchCase::IgnoreCase))
		{
			Params.bPermanent = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("MinionsLayEffect"), ESearchCase::IgnoreCase))
		{
			Params.bMinionsLayEffect = Number != 0.0f;
		}
		// The Death draft's N12, issue #2885 slice DS4: what a rift raised bursts as it closes.
		else if (Key.Equals(TEXT("CollapseBursts"), ESearchCase::IgnoreCase))
		{
			Params.bCollapseBursts = Number != 0.0f;
		}
		// --- Other riders -----------------------------------------------
		// The Death draft's N3, issue #2885: the caster's minions inside the skill's area explode.
		else if (Key.Equals(TEXT("Detonates"), ESearchCase::IgnoreCase))
		{
			Params.bDetonates = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("RefundsCooldown"), ESearchCase::IgnoreCase))
		{
			Params.RefundsCooldown = Value;
		}
		// Mercy Stroke, 2026-12-16: a kill by the stroke returns the mana the use took.
		else if (Key.Equals(TEXT("RefundsMana"), ESearchCase::IgnoreCase))
		{
			Params.bRefundsMana = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("Untargetable"), ESearchCase::IgnoreCase))
		{
			Params.bUntargetable = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("PassesThroughEnemies"), ESearchCase::IgnoreCase))
		{
			Params.bPassesThroughEnemies = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("LandsAtAim"), ESearchCase::IgnoreCase))
		{
			// A straight shot that still ends at the aimed point, the owner's "placed areas" of 2026-12-02.
			Params.bLandsAtAim = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("Backward"), ESearchCase::IgnoreCase))
		{
			// W12, the War weapon skills (issue #2972): a blink away from the aim.
			Params.bBackward = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("KillRefreshesDuration"), ESearchCase::IgnoreCase))
		{
			// The War Axe's Battle Rage (issue #2972): each kill puts a running self buff's time back to its whole.
			Params.bKillRefreshesDuration = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("Grants"), ESearchCase::IgnoreCase))
		{
			// W6, the War weapon skills (issue #2972): `attack_speed:increased:20, damage:increased:15`. The comma
			// separates entries and the colon the stat, the kind and the figure. EVERY PART IS CHECKED HERE, unlike
			// `Minions`' names: a stat or a kind this reader did not know would be a grant that silently reaches
			// nothing, and the two closed lists are short. `parse_grants` in `tools/generate_datatables.py` holds the
			// same two lists; `tools/tests/test_war_skills_grants.py` compares them with `GrantStatNames` above.
			TArray<FString> Pieces;
			Value.ParseIntoArray(Pieces, TEXT(","), /*InCullEmpty=*/true);
			for (const FString& Piece : Pieces)
			{
				FCataclysmSkillGrant Grant;
				FString Problem;
				if (!CataclysmSkillShapeGrants::ReadGrant(Piece, Grant, Problem))
				{
					Fail(Problem);
					continue;
				}
				Params.Grants.Add(Grant);
			}
			if (Params.Grants.IsEmpty() && Params.bValid)
			{
				Fail(TEXT("Grants names nothing"));
			}
		}
		else if (Key.Equals(TEXT("DisarmsUntilRecalled"), ESearchCase::IgnoreCase))
		{
			Params.bDisarmsUntilRecalled = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("SetsOffTrapsWithin"), ESearchCase::IgnoreCase))
		{
			// W11, the War weapon skills (issue #2972): Cavalry Charge's "any active trap within 3 meters". A reach of
			// nought or less sets off nothing, so a row stating one says something it does not do: refused.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("SetsOffTrapsWithin=%s must be above nought"), *Value));
				continue;
			}
			Params.SetsOffTrapsWithinCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("WallImpactPercent"), ESearchCase::IgnoreCase))
		{
			// The War Fist's Haymaker (issue #2972): "an additional 100% weapon damage from the impact". Refused at
			// nought or less, for the reason `SetsOffTrapsWithin` is.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("WallImpactPercent=%s must be above nought"), *Value));
				continue;
			}
			Params.WallImpactPercent = Number;
		}
		else if (Key.Equals(TEXT("MoreAgainstHeavilyArmoured"), ESearchCase::IgnoreCase))
		{
			// The War Greataxe's Sundering Arc (issue #2972): "Heavily armored enemies take 20% more damage from this
			// attack." Refused at nought or less, for the reason `SetsOffTrapsWithin` is: a row stating it says
			// something it would not do.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("MoreAgainstHeavilyArmoured=%s must be above nought"), *Value));
				continue;
			}
			Params.MoreAgainstHeavilyArmouredPercent = Number;
		}
		else if (Key.Equals(TEXT("GroundAilment"), ESearchCase::IgnoreCase))
		{
			// The War Greatsword's Sundering Throw (issue #2972): the bleed its embedded sword's ground lays. CHECKED
			// HERE, unlike `Ailment`, because a name this reader did not know would be ground that silently lays
			// nothing, and `UCataclysmAilments` holds the list. The generator's closed set (`SKILL_ROW_AILMENTS`) is
			// narrower still and refuses Burn, which is `Burn=1`.
			if (!UCataclysmAilments::KindNamedInASkillRow(Value))
			{
				Fail(FString::Printf(TEXT("GroundAilment=%s names no ailment"), *Value));
				continue;
			}
			Params.GroundAilment = Value;
		}
		else if (Key.Equals(TEXT("PlacesTrap"), ESearchCase::IgnoreCase))
		{
			// W8, the War weapon skills (issue #2972, slice WS3): a use places a skill trap that casts this row. A switch
			// written 1; nought would state a trap and place none, so anything but 1 is refused.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("PlacesTrap=%s must be 1"), *Value));
				continue;
			}
			Params.bPlacesTrap = true;
		}
		else if (Key.Equals(TEXT("TriggerRadius"), ESearchCase::IgnoreCase))
		{
			// W8: the row's own trigger radius. Refused at nought or less, for the reason `SetsOffTrapsWithin` is.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("TriggerRadius=%s must be above nought"), *Value));
				continue;
			}
			Params.TrapTriggerRadiusCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("ArmingSeconds"), ESearchCase::IgnoreCase))
		{
			// W8: the row's own arming time. Nought is allowed and arms at once (Gut Wire); below nought is refused.
			if (Number < 0.0f)
			{
				Fail(FString::Printf(TEXT("ArmingSeconds=%s must not be below nought"), *Value));
				continue;
			}
			Params.TrapArmingSeconds = Number;
		}
		else if (Key.Equals(TEXT("LaidAsWire"), ESearchCase::IgnoreCase))
		{
			// GUT WIRE'S LINE, 2026-12-23. A switch written 1, for the reason `PlacesTrap` is.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("LaidAsWire=%s must be 1"), *Value));
				continue;
			}
			Params.bTrapIsAWire = true;
		}
		else if (Key.Equals(TEXT("LaidAhead"), ESearchCase::IgnoreCase))
		{
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("LaidAhead=%s must be above nought"), *Value));
				continue;
			}
			Params.TrapLaidAheadCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("LeavesTrapAtDeparture"), ESearchCase::IgnoreCase))
		{
			// SHARED PIECE A, the War weapon skills (issue #2972, slice WS3): a move leaves a trap where it set out from. A
			// switch written 1, refused otherwise for the reason `PlacesTrap` is.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("LeavesTrapAtDeparture=%s must be 1"), *Value));
				continue;
			}
			Params.bLeavesTrapAtDeparture = true;
		}
		else if (Key.Equals(TEXT("LeavesTrapWhereItLands"), ESearchCase::IgnoreCase))
		{
			// Each shot of a scattered rack leaves a trap where it lands (Artillery Barrage, slice WS3). A switch written 1.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("LeavesTrapWhereItLands=%s must be 1"), *Value));
				continue;
			}
			Params.bLeavesTrapWhereItLands = true;
		}
		else if (Key.Equals(TEXT("TrapBlastRadius"), ESearchCase::IgnoreCase))
		{
			// The radius of the strike a left trap casts. Refused at nought or less: a blast of nought strikes nobody.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("TrapBlastRadius=%s must be above nought"), *Value));
				continue;
			}
			Params.TrapBlastRadiusCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("CastDelay"), ESearchCase::IgnoreCase))
		{
			// SHARED PIECE B (slice WS3): the seconds between marking the point and the effect resolving there. Refused at
			// nought or less, which would state a delay and wait for nothing.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("CastDelay=%s must be above nought"), *Value));
				continue;
			}
			Params.CastDelaySeconds = Number;
		}
		else if (Key.Equals(TEXT("ScatterRadius"), ESearchCase::IgnoreCase))
		{
			// A rack's throws spread across a circle this wide round the marked point (slice WS3). Refused at nought or
			// less, which would land every throw on the one point and is a rack's ordinary shape stated badly.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("ScatterRadius=%s must be above nought"), *Value));
				continue;
			}
			Params.ScatterRadiusCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("ArmourIgnored"), ESearchCase::IgnoreCase))
		{
			// THE WAR WEAPON SKILLS' SLICE WS4a (issue #2972, P11): the share of the target's armour each blow ignores.
			// Armor Piercing Bolt's "ignores 40% of the target's armor". Refused at nought or less, which ignores nothing,
			// and above 100, which is more armour than there is.
			if (Number <= 0.0f || Number > 100.0f)
			{
				Fail(FString::Printf(TEXT("ArmourIgnored=%s must be above nought and at most 100"), *Value));
				continue;
			}
			Params.ArmourIgnoredPercent = Number;
		}
		else if (Key.Equals(TEXT("KillsBelowPercent"), ESearchCase::IgnoreCase))
		{
			// Slice WS4a, P10: a landed blow kills a target it leaves strictly below this share of its maximum health,
			// never a boss. Executioner's Arc's "below 5% HP". Refused at nought or less, which kills nothing, and at 100
			// or more, which would kill every target the blow did not heal.
			if (Number <= 0.0f || Number >= 100.0f)
			{
				Fail(FString::Printf(TEXT("KillsBelowPercent=%s must be above nought and below 100"), *Value));
				continue;
			}
			Params.KillsBelowPercent = Number;
		}
		else if (Key.Equals(TEXT("StaggerAbovePercent"), ESearchCase::IgnoreCase))
		{
			// Slice WS4a, P10: the row's `Stagger` is laid only on a target strictly above this share of its maximum
			// health before the blow. Executioner's Arc's "above 90% HP". Whether a `Stagger` stands beside it is asked
			// after the loop, because the cell may state it after this key.
			if (Number <= 0.0f || Number >= 100.0f)
			{
				Fail(FString::Printf(TEXT("StaggerAbovePercent=%s must be above nought and below 100"), *Value));
				continue;
			}
			Params.StaggerAbovePercent = Number;
		}
		else if (Key.Equals(TEXT("StaggerBecomesDamage"), ESearchCase::IgnoreCase))
		{
			// Slice WS4a, P4: Iron Skin's "a hit that would stagger you instead grants you 10% bonus damage". Refused at
			// nought or less, which would turn a stagger into nothing.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("StaggerBecomesDamage=%s must be above nought"), *Value));
				continue;
			}
			Params.StaggerBecomesDamagePercent = Number;
		}
		else if (Key.Equals(TEXT("StaggerBecomesDamageSeconds"), ESearchCase::IgnoreCase))
		{
			// Slice WS4a, P4: "... for 3 seconds". Refused at nought or less, a bonus that would never run.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("StaggerBecomesDamageSeconds=%s must be above nought"), *Value));
				continue;
			}
			Params.StaggerBecomesDamageSeconds = Number;
		}
		else if (Key.Equals(TEXT("AllyRadius"), ESearchCase::IgnoreCase))
		{
			// THE WAR WEAPON SKILLS' SLICE WS4b (issue #2972, P7): how far from the cast a self buff finds the allies it
			// lays figures on, at the cast. War Shout's 10 m, Fortress's 6 m, Phalanx Stance's 10 m. Refused at nought or
			// less, which finds nobody. Whether it gives them anything is asked after the loop.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("AllyRadius=%s must be above nought"), *Value));
				continue;
			}
			Params.AllyRadiusCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("AllySharePercent"), ESearchCase::IgnoreCase))
		{
			// Slice WS4b, P7: the share of the row's damage and armour grants each ally receives. War Shout's "half the
			// bonus". Refused at nought or less, which shares nothing, and above 100, more than the caster has.
			if (Number <= 0.0f || Number > 100.0f)
			{
				Fail(FString::Printf(TEXT("AllySharePercent=%s must be above nought and at most 100"), *Value));
				continue;
			}
			Params.AllySharePercent = Number;
		}
		else if (Key.Equals(TEXT("AllyDamageTakenLess"), ESearchCase::IgnoreCase))
		{
			// Slice WS4b, P7: Fortress's "nearby allies within 6 meters take 30% less damage". Refused at nought or less,
			// and at 100 or more, which would make an ally immune.
			if (Number <= 0.0f || Number >= 100.0f)
			{
				Fail(FString::Printf(TEXT("AllyDamageTakenLess=%s must be above nought and below 100"), *Value));
				continue;
			}
			Params.AllyDamageTakenLess = Number;
		}
		else if (Key.Equals(TEXT("AllyGadgetsOnly"), ESearchCase::IgnoreCase))
		{
			// Slice WS4b, P7 and P8: the allies are the caster's own gadgets. Phalanx Stance's "all active gadgets".
			Params.bAllyGadgetsOnly = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("GadgetHealthPercent"), ESearchCase::IgnoreCase))
		{
			// Slice WS4b, P8: Phalanx Stance's "+20% HP" on each gadget found. Refused at nought or less.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("GadgetHealthPercent=%s must be above nought"), *Value));
				continue;
			}
			Params.GadgetHealthPercent = Number;
		}
		else if (Key.Equals(TEXT("StoresBlockedDamage"), ESearchCase::IgnoreCase))
		{
			// Slice WS4b, P5: Braced Guard's blocked damage, stored for the next attack. Its cap is asked after the loop.
			Params.bStoresBlockedDamage = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("ReflectsBlockedPercent"), ESearchCase::IgnoreCase))
		{
			// Slice WS4b, P6: Fortress's "reflected back at the attacker for 500% of the blocked damage". Refused at
			// nought or less, which reflects nothing.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("ReflectsBlockedPercent=%s must be above nought"), *Value));
				continue;
			}
			Params.ReflectsBlockedPercent = Number;
		}
		else if (Key.Equals(TEXT("HitBonusOfMaximumHealth"), ESearchCase::IgnoreCase))
		{
			// Slice WS4b, P12: Unchained Fury's "bonus damage equal to 10% of your maximum HP". Refused at nought or less.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("HitBonusOfMaximumHealth=%s must be above nought"), *Value));
				continue;
			}
			Params.HitBonusOfMaximumHealthPercent = Number;
		}
		// --- The War weapon skills' slice WS4c (issue #2972, 2026-11-29): P9 and P15 to P20 ---------------------------
		else if (Key.Equals(TEXT("OnDeathAilment"), ESearchCase::IgnoreCase))
		{
			// P9, Skull Splitter's gore: the ailment a killing blow's explosion lays. CHECKED HERE as `GroundAilment` is,
			// because a name this reader did not know would be a gore that silently lays nothing.
			if (!UCataclysmAilments::KindNamedInASkillRow(Value))
			{
				Fail(FString::Printf(TEXT("OnDeathAilment=%s names no ailment"), *Value));
				continue;
			}
			Params.OnDeathAilment = Value;
		}
		else if (Key.Equals(TEXT("OnDeathAilmentMagnitude"), ESearchCase::IgnoreCase))
		{
			// P9: the gore's ailment at that many times its normal damage. Refused at nought or less.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("OnDeathAilmentMagnitude=%s must be above nought"), *Value));
				continue;
			}
			Params.OnDeathAilmentMagnitude = Number;
		}
		else if (Key.Equals(TEXT("DepartureTrapNeedsEnemyWithin"), ESearchCase::IgnoreCase))
		{
			// P15, Vanishing Trap's "through or past an enemy": the reach of the path an enemy must stand within. Refused at
			// nought or less, which would ask for an enemy on a line of no width and leave no trap.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("DepartureTrapNeedsEnemyWithin=%s must be above nought"), *Value));
				continue;
			}
			Params.DepartureTrapNeedsEnemyWithinCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("TrapLifeSeconds"), ESearchCase::IgnoreCase))
		{
			// P16: how long a left trap stands. Refused at nought or less: a life of nought is no trap at all.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("TrapLifeSeconds=%s must be above nought"), *Value));
				continue;
			}
			Params.TrapLifeSeconds = Number;
		}
		else if (Key.Equals(TEXT("TrapStrikesEach"), ESearchCase::IgnoreCase))
		{
			// P16: a left trap that strikes each enemy once and is not used up. A switch written 1.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("TrapStrikesEach=%s must be 1"), *Value));
				continue;
			}
			Params.bTrapStrikesEach = true;
		}
		else if (Key.Equals(TEXT("TrapAilment"), ESearchCase::IgnoreCase))
		{
			// P17: the ailment a left trap's blast lays. Checked as `GroundAilment` is.
			if (!UCataclysmAilments::KindNamedInASkillRow(Value))
			{
				Fail(FString::Printf(TEXT("TrapAilment=%s names no ailment"), *Value));
				continue;
			}
			Params.TrapAilment = Value;
		}
		else if (Key.Equals(TEXT("TrapAilmentMagnitude"), ESearchCase::IgnoreCase))
		{
			// P17: that ailment at that many times its normal damage. Refused at nought or less.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("TrapAilmentMagnitude=%s must be above nought"), *Value));
				continue;
			}
			Params.TrapAilmentMagnitude = Number;
		}
		else if (Key.Equals(TEXT("LeavesTrapsInARing"), ESearchCase::IgnoreCase))
		{
			// P18: how many traps a self buff leaves in a ring. A whole number of 2 or more: one trap is no ring.
			if (Number < 2.0f || Number != FMath::FloorToFloat(Number))
			{
				Fail(FString::Printf(TEXT("LeavesTrapsInARing=%s must be a whole number of 2 or more"), *Value));
				continue;
			}
			Params.LeavesTrapsInARing = FMath::FloorToInt(Number);
		}
		else if (Key.Equals(TEXT("RingRadius"), ESearchCase::IgnoreCase))
		{
			// P18: the ring's radius. Refused at nought or less, which would lay every trap on the one point.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("RingRadius=%s must be above nought"), *Value));
				continue;
			}
			Params.RingRadiusCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("TrapMagnitudeWhileBuffRuns"), ESearchCase::IgnoreCase))
		{
			// P19: the ring's magnitude holds only while the buff runs. A switch written 1.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("TrapMagnitudeWhileBuffRuns=%s must be 1"), *Value));
				continue;
			}
			Params.bTrapMagnitudeWhileBuffRuns = true;
		}
		else if (Key.Equals(TEXT("TrapsGoOffAtEnd"), ESearchCase::IgnoreCase))
		{
			// P20: the ring's standing traps go off when the buff ends. A switch written 1.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("TrapsGoOffAtEnd=%s must be 1"), *Value));
				continue;
			}
			Params.bTrapsGoOffAtEnd = true;
		}
		// --- The War weapon skills' slice WS4d (issue #2972, 2026-11-29): P21 and P13 -----------------------------------
		else if (Key.Equals(TEXT("HoldsDuringDelay"), ESearchCase::IgnoreCase))
		{
			// P21, Worldbreaker's "Channel for 1.5 seconds": the caster cannot walk while the use waits out its
			// `CastDelay`. A switch written 1. Whether a `CastDelay` stands beside it is asked after the loop.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("HoldsDuringDelay=%s must be 1"), *Value));
				continue;
			}
			Params.bHoldsDuringDelay = true;
		}
		else if (Key.Equals(TEXT("WallSheltersPercent"), ESearchCase::IgnoreCase))
		{
			// P13, Shield Wall's "reduces incoming damage from the front by 50% for all allies behind it". Refused at
			// nought or less, which shelters nobody, and at 100 or more, which would make whoever stands behind it immune.
			if (Number <= 0.0f || Number >= 100.0f)
			{
				Fail(FString::Printf(TEXT("WallSheltersPercent=%s must be above nought and below 100"), *Value));
				continue;
			}
			Params.WallSheltersPercent = Number;
		}
		// --- The first Void weapon skills (2026-12-21) -----------------------------------------------------------------
		else if (Key.Equals(TEXT("PullsToLandingPoint"), ESearchCase::IgnoreCase))
		{
			// A switch written 1: the Pull draws toward where the row landed. What it needs beside it is asked after the loop.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("PullsToLandingPoint=%s must be 1"), *Value));
				continue;
			}
			Params.bPullsToLandingPoint = true;
		}
		else if (Key.Equals(TEXT("PullsAtDelayStart"), ESearchCase::IgnoreCase))
		{
			// A switch written 1: the Pull is made when the `CastDelay` begins and not again at the landing.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("PullsAtDelayStart=%s must be 1"), *Value));
				continue;
			}
			Params.bPullsAtDelayStart = true;
		}
		else if (Key.Equals(TEXT("PullsNeighboursWithin"), ESearchCase::IgnoreCase))
		{
			// How far from the enemy struck its neighbours are drawn to it. Refused at nought or less, which draws nobody.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("PullsNeighboursWithin=%s must be above nought"), *Value));
				continue;
			}
			Params.PullsNeighboursWithinCm = Number * ToCm;
		}
		else if (Key.Equals(TEXT("StrikesAgainAfter"), ESearchCase::IgnoreCase))
		{
			// The seconds between a strike's blow and the same blow again. Refused at nought or less, which would land two
			// blows at once and is a damage percent stated badly.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("StrikesAgainAfter=%s must be above nought"), *Value));
				continue;
			}
			Params.StrikesAgainAfterSeconds = Number;
		}
		else if (Key.Equals(TEXT("GroundPullSpeed"), ESearchCase::IgnoreCase))
		{
			// Metres a second. Refused at nought or less: ground that draws nobody states nothing, and none pushes.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("GroundPullSpeed=%s must be above nought"), *Value));
				continue;
			}
			Params.GroundPullCmPerSecond = Number * ToCm;
		}
		else if (Key.Equals(TEXT("PullsToStart"), ESearchCase::IgnoreCase))
		{
			// A switch written 1: the Pull draws to where the move began. What it needs beside it is asked after the loop.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("PullsToStart=%s must be 1"), *Value));
				continue;
			}
			Params.bPullsToStart = true;
		}
		else if (Key.Equals(TEXT("LifeLeech"), ESearchCase::IgnoreCase))
		{
			// The percent of what its blow takes from an enemy that comes back to its user. Refused at nought or less, which
			// gives nothing back, and above 100, which would give back more than was taken.
			if (Number <= 0.0f || Number > 100.0f)
			{
				Fail(FString::Printf(TEXT("LifeLeech=%s must be above nought and at most 100"), *Value));
				continue;
			}
			Params.LifeLeechPercent = Number;
		}
		else if (Key.Equals(TEXT("SilenceSeconds"), ESearchCase::IgnoreCase))
		{
			// How long what the blow lands on is left its basic attack alone. Refused at nought or less, which silences
			// nobody.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("SilenceSeconds=%s must be above nought"), *Value));
				continue;
			}
			Params.SilenceSeconds = Number;
		}
		else if (Key.Equals(TEXT("FearSeconds"), ESearchCase::IgnoreCase))
		{
			// How long what the curse's blow lands on runs from its user. Refused at nought or less, which frightens
			// nobody.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("FearSeconds=%s must be above nought"), *Value));
				continue;
			}
			Params.FearSeconds = Number;
		}
		else if (Key.Equals(TEXT("PullsToFarthest"), ESearchCase::IgnoreCase))
		{
			// A switch written 1: the Pull draws to the farthest enemy hit. What it needs beside it is asked after the
			// loop.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("PullsToFarthest=%s must be 1"), *Value));
				continue;
			}
			Params.bPullsToFarthest = true;
		}
		else if (Key.Equals(TEXT("TakesEnemiesAlong"), ESearchCase::IgnoreCase))
		{
			// A switch written 1: the enemies beside the point left come along. What it needs beside it is asked after
			// the loop.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("TakesEnemiesAlong=%s must be 1"), *Value));
				continue;
			}
			Params.bTakesEnemiesAlong = true;
		}
		else if (Key.Equals(TEXT("HitsAgainPercent"), ESearchCase::IgnoreCase))
		{
			// The share of each hit that comes again. What it needs beside it is asked after the loop.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("HitsAgainPercent=%s must be above nought"), *Value));
				continue;
			}
			Params.HitsAgainPercent = Number;
		}
		else if (Key.Equals(TEXT("HitsAgainAfter"), ESearchCase::IgnoreCase))
		{
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("HitsAgainAfter=%s must be above nought"), *Value));
				continue;
			}
			Params.HitsAgainAfterSeconds = Number;
		}
		else if (Key.Equals(TEXT("DeathHealthPercent"), ESearchCase::IgnoreCase))
		{
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("DeathHealthPercent=%s must be above nought"), *Value));
				continue;
			}
			Params.DeathHealthPercent = Number;
		}
		else if (Key.Equals(TEXT("DeathCooldownSeconds"), ESearchCase::IgnoreCase))
		{
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("DeathCooldownSeconds=%s must be above nought"), *Value));
				continue;
			}
			Params.DeathCooldownSeconds = Number;
		}
		else if (Key.Equals(TEXT("BossHealthStepPercent"), ESearchCase::IgnoreCase))
		{
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("BossHealthStepPercent=%s must be above nought"), *Value));
				continue;
			}
			Params.BossHealthStepPercent = Number;
		}
		else if (Key.Equals(TEXT("SwapsWithEnemy"), ESearchCase::IgnoreCase))
		{
			// A switch written 1: the swap is with an enemy. What it needs beside it is asked after the loop.
			if (Number != 1.0f)
			{
				Fail(FString::Printf(TEXT("SwapsWithEnemy=%s must be 1"), *Value));
				continue;
			}
			Params.bSwapsWithEnemy = true;
		}
		else if (Key.Equals(TEXT("RearHits"), ESearchCase::IgnoreCase))
		{
			Params.bRearHits = Number != 0.0f;
		}
		else if (Key.Equals(TEXT("RearHitsSeconds"), ESearchCase::IgnoreCase))
		{
			// Issue #2885, Grave Shroud's first five seconds. Refused at nought or less, a window that would never open.
			if (Number <= 0.0f)
			{
				Fail(FString::Printf(TEXT("RearHitsSeconds=%s must be above nought"), *Value));
				continue;
			}
			Params.RearHitsSeconds = Number;
		}
		else if (Key.Equals(TEXT("Effect"), ESearchCase::IgnoreCase))
		{
			// Not checked against the effect list here. The generator does that
			// against the Buffs, Debuffs and DoTs sheets, which is the only
			// place the real list lives; repeating it in C++ would be a second
			// copy that could go stale.
			Params.Effect = Value;
		}
		else if (Key.Equals(TEXT("Minions"), ESearchCase::IgnoreCase))
		{
			// `Imp:1`, or `Ballista:2, SpikeTrap:3`. The comma separates kinds
			// and the colon separates a kind from how many of it.
			//
			// THE TYPE NAMES ARE NOT CHECKED AGAINST THE MINION TABLE HERE, for
			// the same reason Effect is not checked above:
			// `validate_minion_references` in tools/generate_datatables.py
			// already refuses a name the Minion Types sheet does not have, so a
			// generated table cannot carry one. What IS checked is the shape of
			// the text, because a misread pair would silently summon nothing.
			TArray<FString> Pairs;
			Value.ParseIntoArray(Pairs, TEXT(","), /*InCullEmpty=*/true);

			for (const FString& Pair : Pairs)
			{
				FString TypeName;
				FString CountText;
				if (!Pair.Split(TEXT(":"), &TypeName, &CountText))
				{
					Fail(FString::Printf(
						TEXT("Minions entry %s is not Type:Count"),
						*Pair.TrimStartAndEnd()));
					continue;
				}

				TypeName.TrimStartAndEndInline();
				CountText.TrimStartAndEndInline();

				if (TypeName.IsEmpty() || !CountText.IsNumeric())
				{
					Fail(FString::Printf(
						TEXT("Minions entry %s is not Type:Count"),
						*Pair.TrimStartAndEnd()));
					continue;
				}

				const int32 HowMany = FCString::Atoi(*CountText);
				if (HowMany < 1)
				{
					// Naming a type and asking for none of it says nothing, and
					// would read as a skill that summons and then does not.
					Fail(FString::Printf(
						TEXT("Minions asks for %d %s"), HowMany, *TypeName));
					continue;
				}

				FCataclysmMinionSpawn Spawn;
				Spawn.Type = TypeName;
				Spawn.Count = HowMany;
				Params.Minions.Add(MoveTemp(Spawn));
			}

			if (Params.Minions.IsEmpty() && Params.bValid)
			{
				Fail(TEXT("Minions names nothing"));
			}
		}
		else if (Key.Equals(TEXT("Mode"), ESearchCase::IgnoreCase))
		{
			bool bFound = false;
			for (const FMovementModeName& Entry2 : MovementModeNames)
			{
				if (Value.Equals(Entry2.Name, ESearchCase::IgnoreCase))
				{
					Params.MovementMode = Entry2.Mode;
					bFound = true;
					break;
				}
			}
			if (!bFound)
			{
				Fail(FString::Printf(TEXT("Mode=%s names no movement mode"), *Value));
			}
		}
		else
		{
			Fail(FString::Printf(TEXT("%s is not a parameter any shape reads"), *Key));
		}
	}

	// A TAUNT WITH NO RADIUS TAUNTS NOBODY, on whichever shape states it: a minion's and a machine's taunt reach the
	// enemies within the row's `Radius` of each one, and a self buff's (the War Warhammer's Warcry, issue #2972) those
	// within it of the caster. `check_taunt_keys` in `tools/generate_datatables.py` refuses the same row. Asked here,
	// after every entry, because the cell may state `Radius` after `Taunts`. WHICH SHAPES MAY STATE `Taunts` AT ALL is
	// the generator's `SHAPE_PARAMS` (Summon, Deployable and SelfBuff): this reader is not told the row's shape.
	if (Params.bTaunts && Params.RadiusCm <= 0.0f)
	{
		Fail(FString::Printf(TEXT("Taunts=%.1f needs a Radius above nought, or it taunts nobody"), Params.TauntSeconds));
	}

	// A TRAP'S RADIUS OR ARMING TIME ON A ROW THAT PLACES NO TRAP says something nothing reads (W8, issue #2972). Asked
	// here, after every entry, because the cell may state either before `PlacesTrap`. `check_a_row_trap` in
	// `tools/generate_datatables.py` refuses the same row, and holds the shapes that may state them.
	// AND BESIDE A TRAP THE ROW LEAVES (slice WS3's shared piece A and Artillery Barrage), whose trap reads them as a W8
	// trap does.
	if (!Params.bPlacesTrap && !Params.LeavesATrap()
		&& (Params.TrapTriggerRadiusCm > 0.0f || Params.TrapArmingSeconds >= 0.0f))
	{
		Fail(TEXT("TriggerRadius and ArmingSeconds need PlacesTrap=1 or a trap the row leaves, or no trap reads them"));
	}
	// A WIRE AND A PLACE AHEAD ARE READ ONLY OF THE TRAP THE USE PLACES, and a wire is as long as its `TriggerRadius` says.
	if (!Params.bPlacesTrap && (Params.bTrapIsAWire || Params.TrapLaidAheadCm > 0.0f))
	{
		Fail(TEXT("LaidAsWire and LaidAhead need PlacesTrap=1, or no trap reads them"));
	}
	if (Params.bTrapIsAWire && Params.TrapTriggerRadiusCm <= 0.0f)
	{
		Fail(TEXT("LaidAsWire needs a TriggerRadius above nought: the wire reaches that far to each side"));
	}
	// WHOM A STUN REACHES, OF A ROW THAT STUNS.
	if (Params.StunRadiusCm > 0.0f && Params.StunSeconds <= 0.0f)
	{
		Fail(TEXT("StunRadius needs a StunSeconds above nought, or there is no stun to hold to it"));
	}
	if (Params.StunTargets > 0 && Params.StunRadiusCm <= 0.0f)
	{
		Fail(TEXT("StunTargets needs a StunRadius above nought, or nothing reads it"));
	}

	// A TRAP THE ROW LEAVES, AND THE RACK THAT SCATTERS (slice WS3), each asked here after every entry for the reason the
	// two above are: the cell may state them in any order. `check_a_left_trap_and_a_delay` in
	// `tools/generate_datatables.py` refuses the same rows, and holds the shapes that may state each key.
	if (Params.LeavesATrap() && Params.TrapBlastRadiusCm <= 0.0f)
	{
		Fail(TEXT("a trap the row leaves needs a TrapBlastRadius above nought, or its blast strikes nobody"));
	}
	if (!Params.LeavesATrap() && Params.TrapBlastRadiusCm > 0.0f)
	{
		Fail(TEXT("TrapBlastRadius needs LeavesTrapAtDeparture=1 or LeavesTrapWhereItLands=1 (or a self buff's "
				  "LeavesTrapsInARing), or no trap reads it"));
	}
	if (Params.LeavesATrap() && Params.bPlacesTrap)
	{
		Fail(TEXT("a row that places a trap instead of acting cannot also leave one"));
	}
	if (Params.bLeavesTrapAtDeparture && Params.bLeavesTrapWhereItLands)
	{
		Fail(TEXT("LeavesTrapAtDeparture and LeavesTrapWhereItLands are a move's and a rack's; a row states one"));
	}
	if (Params.ScatterRadiusCm > 0.0f && (Params.Count <= 1 || Params.Interval <= 0.0f))
	{
		Fail(TEXT("ScatterRadius needs a rack, a Count above 1 beside an Interval, or it has nothing to scatter"));
	}
	if (Params.bLeavesTrapWhereItLands && Params.ScatterRadiusCm <= 0.0f)
	{
		Fail(TEXT("LeavesTrapWhereItLands needs a ScatterRadius: a scattered rack's shots are the landings it reads"));
	}

	// THE WAR WEAPON SKILLS' SLICE WS4a (issue #2972), asked here after every entry for the reason the trap keys above
	// are: the cell may state them in any order. `check_war_skill_keys_ws4a` in `tools/generate_datatables.py` refuses
	// the same rows, and holds the shapes that may state each key.
	if (Params.StaggerAbovePercent > 0.0f && Params.StaggerSeconds <= 0.0f)
	{
		Fail(TEXT("StaggerAbovePercent needs a Stagger above nought, or there is no stagger for it to gate"));
	}
	if ((Params.StaggerBecomesDamagePercent > 0.0f) != (Params.StaggerBecomesDamageSeconds > 0.0f))
	{
		Fail(TEXT("StaggerBecomesDamage and StaggerBecomesDamageSeconds are stated together: a bonus and how long it runs"));
	}

	// THE WAR WEAPON SKILLS' SLICE WS4b (issue #2972), asked here after every entry for the same reason: the cell may
	// state them in any order. `check_war_skill_keys_ws4b` in `tools/generate_datatables.py` refuses the same rows, and
	// holds the shapes that may state each key. `AllyIncreasedDamage` is not asked of here, because an aura states it
	// with no `AllyRadius`; the generator, which knows the shape, asks a self buff's.
	const bool bGivesAlliesSomething = Params.AllySharePercent > 0.0f || Params.AllyDamageTakenLess > 0.0f
		|| Params.GadgetHealthPercent > 0.0f || Params.AllyIncreasedDamage > 0.0f;
	if (Params.AllyRadiusCm > 0.0f && !bGivesAlliesSomething)
	{
		Fail(TEXT("AllyRadius gives its allies nothing: state AllySharePercent, AllyIncreasedDamage, AllyDamageTakenLess "
				  "or GadgetHealthPercent beside it"));
	}
	if (Params.AllyRadiusCm <= 0.0f
		&& (Params.AllySharePercent > 0.0f || Params.AllyDamageTakenLess > 0.0f || Params.GadgetHealthPercent > 0.0f
			|| Params.bAllyGadgetsOnly))
	{
		Fail(TEXT("AllySharePercent, AllyDamageTakenLess, AllyGadgetsOnly and GadgetHealthPercent need an AllyRadius above "
				  "nought, or no ally is found"));
	}
	if (Params.GadgetHealthPercent > 0.0f && !Params.bAllyGadgetsOnly)
	{
		Fail(TEXT("GadgetHealthPercent needs AllyGadgetsOnly=1: the health is raised on gadgets alone"));
	}
	if (Params.AllySharePercent > 0.0f
		&& !Params.Grants.ContainsByPredicate([](const FCataclysmSkillGrant& Grant) { return Grant.IsSharedWithAllies(); }))
	{
		Fail(TEXT("AllySharePercent shares the row's damage and armor grants of kind increased, and it states none"));
	}
	if (Params.bStoresBlockedDamage && Params.StoreCapPercent <= 0.0f)
	{
		Fail(TEXT("StoresBlockedDamage needs a StoreCapPercent above nought, or the store has no ceiling"));
	}

	// THE WAR WEAPON SKILLS' SLICE WS4c (issue #2972), asked here after every entry for the same reason: the cell may
	// state them in any order. `check_war_skill_keys_ws4c` in `tools/generate_datatables.py` refuses the same rows, and
	// holds the shapes that may state each key.
	const bool bGores = UCataclysmShapeParamRows::ListHolds(Params.OnDeath, TEXT("Gore"));
	if (bGores && (Params.OnDeathAilment.IsEmpty() || Params.OnDeathRangeCm <= 0.0f))
	{
		Fail(TEXT("OnDeath=Gore needs an OnDeathAilment and an OnDeathRange above nought, or the gore lays nothing"));
	}
	if (!bGores && !Params.OnDeathAilment.IsEmpty())
	{
		Fail(TEXT("OnDeathAilment needs OnDeath=Gore, or no death lays it"));
	}
	if (Params.OnDeathAilmentMagnitude > 0.0f && Params.OnDeathAilment.IsEmpty())
	{
		Fail(TEXT("OnDeathAilmentMagnitude needs an OnDeathAilment, or it is the magnitude of nothing"));
	}
	if (Params.DepartureTrapNeedsEnemyWithinCm > 0.0f && !Params.bLeavesTrapAtDeparture)
	{
		Fail(TEXT("DepartureTrapNeedsEnemyWithin needs LeavesTrapAtDeparture=1, or there is no departure trap to hold"));
	}
	if (!Params.LeavesATrap()
		&& (Params.TrapLifeSeconds > 0.0f || Params.bTrapStrikesEach || !Params.TrapAilment.IsEmpty()))
	{
		Fail(TEXT("TrapLifeSeconds, TrapStrikesEach and TrapAilment need a trap the row leaves, or no trap reads them"));
	}
	if (Params.bTrapStrikesEach && Params.TrapLifeSeconds <= 0.0f)
	{
		Fail(TEXT("TrapStrikesEach needs a TrapLifeSeconds above nought: a trap that is never used up ends only by its "
				  "life"));
	}
	if (Params.TrapAilmentMagnitude > 0.0f && Params.TrapAilment.IsEmpty())
	{
		Fail(TEXT("TrapAilmentMagnitude needs a TrapAilment, or it is the magnitude of nothing"));
	}
	if (Params.LeavesTrapsInARing > 0 && Params.RingRadiusCm <= 0.0f)
	{
		Fail(TEXT("LeavesTrapsInARing needs a RingRadius above nought, or every trap lies on the one point"));
	}
	if (Params.LeavesTrapsInARing <= 0 && Params.Minions.IsEmpty() && Params.RingRadiusCm > 0.0f)
	{
		Fail(TEXT("RingRadius needs LeavesTrapsInARing, or Minions a Deployable stands on it, or no ring is laid"));
	}
	if (Params.LeavesTrapsInARing > 0 && (Params.bLeavesTrapAtDeparture || Params.bLeavesTrapWhereItLands))
	{
		Fail(TEXT("LeavesTrapsInARing is a self buff's; a move's and a rack's left traps are their own"));
	}
	if ((Params.bTrapMagnitudeWhileBuffRuns || Params.bTrapsGoOffAtEnd) && Params.LeavesTrapsInARing <= 0)
	{
		Fail(TEXT("TrapMagnitudeWhileBuffRuns and TrapsGoOffAtEnd need LeavesTrapsInARing: only a self buff's ring has a "
				  "buff to end"));
	}
	if (Params.bTrapMagnitudeWhileBuffRuns && Params.TrapAilmentMagnitude <= 0.0f)
	{
		Fail(TEXT("TrapMagnitudeWhileBuffRuns needs a TrapAilmentMagnitude, or there is no magnitude to hold"));
	}

	// THE WAR WEAPON SKILLS' SLICE WS4d (issue #2972), asked here after every entry for the same reason: the cell may
	// state them in any order. `check_war_skill_keys_ws4d` in `tools/generate_datatables.py` refuses the same rows, and
	// holds the shapes that may state each key.
	if (Params.bHoldsDuringDelay && Params.CastDelaySeconds <= 0.0f)
	{
		Fail(TEXT("HoldsDuringDelay needs a CastDelay above nought, or there is no delay to hold the caster through"));
	}
	if (Params.WallSheltersPercent > 0.0f && !Params.Terrain.Equals(TEXT("Wall"), ESearchCase::IgnoreCase))
	{
		Fail(TEXT("WallSheltersPercent needs Terrain=Wall, or there is no wall to shelter behind"));
	}

	// THE FIRST VOID WEAPON SKILLS (2026-12-21), asked here after every entry for the same reason: the cell may state them
	// in any order. `check_void_skill_keys` in `tools/generate_datatables.py` refuses the same rows, and holds the shapes
	// that may state each key.
	const bool bNamesPull = UCataclysmShapeParamRows::ListHolds(Params.ForcedMovement, TEXT("Pull"));
	if (Params.bPullsToLandingPoint && !bNamesPull)
	{
		Fail(TEXT("PullsToLandingPoint needs a ForcedMovement naming Pull, or there is no pull for it to aim"));
	}
	if (Params.bPullsToLandingPoint && (Params.SpeedCmPerSecond > 0.0f || Params.Pierce > 0))
	{
		Fail(TEXT("PullsToLandingPoint needs an area placed at the aim: a Speed or a Pierce strikes along a line and lands "
				  "at no one point"));
	}
	if (Params.bPullsAtDelayStart && (!Params.bPullsToLandingPoint || Params.CastDelaySeconds <= 0.0f))
	{
		Fail(TEXT("PullsAtDelayStart needs PullsToLandingPoint=1 and a CastDelay above nought, or there is no delay whose "
				  "start could pull"));
	}
	if (Params.PullsNeighboursWithinCm > 0.0f && !(bNamesPull && (Params.bEveryBlow || Params.SpeedCmPerSecond > 0.0f)))
	{
		Fail(TEXT("PullsNeighboursWithin needs a ForcedMovement naming Pull, and EveryBlow=1 or a Speed above nought, or no "
				  "blow pulls anything"));
	}
	if (Params.StrikesAgainAfterSeconds > 0.0f
		&& (Params.Duration > 0.0f || Params.Interval > 0.0f || Params.ChargeTime > 0.0f || Params.bPlacesTrap
			|| Params.bDisarmsUntilRecalled))
	{
		Fail(TEXT("StrikesAgainAfter repeats one blow: a spin, a held swing, a placed trap and a planted weapon land none "
				  "for it to repeat"));
	}
	if (Params.GroundPullCmPerSecond > 0.0f
		&& (Params.GroundRadiusCm <= 0.0f || Params.GroundDuration <= 0.0f || Params.GroundPercent <= 0.0f))
	{
		Fail(TEXT("GroundPullSpeed needs a GroundRadius, a GroundDuration and a GroundPercent above nought, or no ground is "
				  "left to pull"));
	}

	// THE LAST VOID WEAPON SKILLS (2026-12-21), refused by the same function of the generator.
	if (Params.bPullsToStart && (Params.MovementMode != ECataclysmMovementMode::Blink || !bNamesPull))
	{
		Fail(TEXT("PullsToStart needs Mode=Blink and a ForcedMovement naming Pull, or nothing is pulled to where the move "
				  "began"));
	}
	// A BONUS THAT GROWS WHILE ITS HOLDER STANDS AND FALLS WHILE THEY MOVE (Unbroken, issue #1171).
	if ((Params.MostMoreDamage != 0.0f || Params.MovingLosesMoreDamage != 0.0f)
		&& (Params.MostMoreDamage <= 0.0f || Params.MovingLosesMoreDamage <= 0.0f || Params.MoreDamagePer <= 0.0f
			|| !Params.ScalingSource.Equals(TEXT("Second"), ESearchCase::IgnoreCase)))
	{
		Fail(TEXT("MostMoreDamage and MovingLosesMoreDamage are stated together and above nought, beside a MoreDamagePer and "
				  "ScalingSource=Second, or no bonus grows and falls"));
	}
	if (UCataclysmShapeParamRows::ListHolds(Params.ScalingSource, TEXT("Pierced"))
		&& (Params.MoreDamagePer <= 0.0f || Params.SpeedCmPerSecond <= 0.0f || Params.Pierce <= 0))
	{
		Fail(TEXT("ScalingSource=Pierced needs a MoreDamagePer, a Speed and a Pierce above nought, or no shot flies through "
				  "an enemy it could count"));
	}
	if (Params.bPullsToFarthest && (!bNamesPull || Params.MaxTargets == 1))
	{
		Fail(TEXT("PullsToFarthest needs a ForcedMovement naming Pull and more than one target, or there is nobody to "
				  "drag to the farthest"));
	}
	if (Params.bTakesEnemiesAlong && (Params.MovementMode != ECataclysmMovementMode::Blink || Params.RadiusCm <= 0.0f))
	{
		Fail(TEXT("TakesEnemiesAlong needs Mode=Blink and a Radius above nought, or nobody is near enough to be "
				  "taken"));
	}
	if (Params.bGroundAtStartOnly
		&& (Params.MovementMode != ECataclysmMovementMode::Blink || Params.GroundRadiusCm <= 0.0f
			|| Params.GroundDuration <= 0.0f))
	{
		Fail(TEXT("GroundAtStartOnly needs Mode=Blink, a GroundRadius and a GroundDuration above nought, or no ground is "
				  "left at either end"));
	}

	// THE VOID DAGGER'S (2026-12-22), refused by the same function of the generator.
	if ((Params.HitsAgainPercent > 0.0f) != (Params.HitsAgainAfterSeconds > 0.0f))
	{
		Fail(TEXT("HitsAgainPercent and HitsAgainAfter are stated together: a share of each hit and when it comes "
				  "again"));
	}
	if (Params.bSwapsWithEnemy && (Params.MovementMode != ECataclysmMovementMode::Swap || Params.RangeCm <= 0.0f))
	{
		Fail(TEXT("SwapsWithEnemy needs Mode=Swap and a Range above nought, or there is no enemy to change places "
				  "with"));
	}
	if (Params.MovementMode == ECataclysmMovementMode::Inside
		&& (Params.RangeCm <= 0.0f || Params.RadiusCm <= 0.0f || Params.Duration <= 0.0f
			|| Params.MinDamagePercent <= 0.0f || Params.MaxDamagePercent < Params.MinDamagePercent))
	{
		Fail(TEXT("Mode=Inside needs a Range, a Radius, a Duration and a MinDamagePercent above nought, and a "
				  "MaxDamagePercent no lower than that"));
	}

	// THE VOID AURA'S (2026-12-22), refused by the same function of the generator.
	const int32 FeedingKeys = (Params.DeathHealthPercent > 0.0f ? 1 : 0) + (Params.DeathCooldownSeconds > 0.0f ? 1 : 0)
		+ (Params.BossHealthStepPercent > 0.0f ? 1 : 0);
	if (FeedingKeys != 0 && FeedingKeys != 3)
	{
		Fail(TEXT("DeathHealthPercent, DeathCooldownSeconds and BossHealthStepPercent are stated together: what a "
				  "death pays and how much a Boss loses for the same"));
	}

	if (!Params.bValid && OutError)
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("Could not read the shape parameters '%s': %s. The skill will "
				 "run with whatever did read, which may be nothing."),
			*Text, **OutError);
	}

	return Params;
}
