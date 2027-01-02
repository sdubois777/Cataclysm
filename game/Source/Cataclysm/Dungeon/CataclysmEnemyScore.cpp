// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmEnemyScore.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Player/CataclysmGameMode.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

namespace
{
	/**
	 * `PLAYER_MAX_SCORES` from `sim/cataclysm_sim/scoring.py`, indexed by tier.
	 *
	 * INDEX 0 IS THE FLOOR OF TIER 1 AND IS ZERO, so `Anchors[Tier - 1]` is a
	 * tier's minimum and `Anchors[Tier]` its maximum, with no special case at
	 * either end. The Python model does the same thing with a dictionary.
	 *
	 * TIERS 2 TO 7 WERE RESET UPSTREAM ON 2026-08-05 because tier 6 was narrower
	 * than tier 5. Tiers 1 and 8 are unchanged and are what
	 * `UCataclysmPowerScore` pins its curve through.
	 */
	const TArray<double> GTierAnchors = {
		0.0, 385.0, 883.0, 1508.0, 2225.0, 3078.0, 4057.0, 5120.0, 6327.0
	};

	/** `TYPE_WEIGHTS`, as fractions of the difficulty tier's width. */
	double TypeWeightFor(ECataclysmDungeonType Type)
	{
		switch (Type)
		{
		case ECataclysmDungeonType::Basic:      return 0.0;
		case ECataclysmDungeonType::Quest:      return 0.05;
		case ECataclysmDungeonType::FallenCity: return 0.1;
		case ECataclysmDungeonType::Cataclysm:  return 0.2;
		}
		return 0.0;
	}

	/** `FLOOR_SCALING_BASES`. A flat number, not a fraction. */
	double FloorScalingBaseFor(ECataclysmDungeonType Type)
	{
		switch (Type)
		{
		case ECataclysmDungeonType::Basic:      return 100.0;
		case ECataclysmDungeonType::Quest:      return 200.0;
		case ECataclysmDungeonType::FallenCity: return 300.0;
		case ECataclysmDungeonType::Cataclysm:  return 400.0;
		}
		return 100.0;
	}

	/** `SUBTYPE_WEIGHTS`. Timed is zero on purpose; see the enum's comment. */
	double SubTypeWeightFor(ECataclysmDungeonSubType SubType)
	{
		switch (SubType)
		{
		case ECataclysmDungeonSubType::None:        return 0.0;
		case ECataclysmDungeonSubType::Timed:       return 0.0;
		case ECataclysmDungeonSubType::Horde:       return 0.05;
		case ECataclysmDungeonSubType::Siege:       return 0.05;
		case ECataclysmDungeonSubType::CowLevel:    return 0.1;
		case ECataclysmDungeonSubType::Elite:       return 0.15;
		case ECataclysmDungeonSubType::Volatile:    return 0.17;
		case ECataclysmDungeonSubType::Sacrificial: return 0.2;
		}
		return 0.0;
	}

	/**
	 * `RARITY_WEIGHTS`, indexed by the Step column of
	 * `game/Data/EnemyRarities.csv`: Common 0 through Cataclysm Boss 5.
	 *
	 * AN ARRAY AND NOT A SWITCH, unlike the three above, because a rarity is
	 * already a number everywhere else in this project and turning it into an
	 * enum here would mean converting it back at every call site.
	 */
	const TArray<double> GRarityWeights = { 0.0, 0.05, 0.1, 0.15, 0.3, 0.5 };

	/**
	 * `_js_round`: floor(x + 0.5), which is what JavaScript's Math.round does.
	 *
	 * NOT `FMath::RoundToInt`, which does not promise this on every platform,
	 * and not C's `round`, which sends a half away from zero -- the same thing
	 * for a positive number, but it says something different and these scores
	 * are not always positive. `depthTension` is large and negative near the
	 * entrance of a deep dungeon, so a floor 1 Common enemy can score below
	 * zero, and the two rules disagree there.
	 */
	int32 JsRound(double Value)
	{
		return static_cast<int32>(FMath::FloorToDouble(Value + 0.5));
	}
}

const TArray<double>& UCataclysmEnemyScore::TierAnchors()
{
	return GTierAnchors;
}

void UCataclysmEnemyScore::TierBounds(int32 Tier, double& OutMin, double& OutMax)
{
	const int32 Held = FMath::Clamp(Tier, LowestDifficultyTier, HighestDifficultyTier);
	OutMin = GTierAnchors[Held - 1];
	OutMax = GTierAnchors[Held];
}

double UCataclysmEnemyScore::TierWidth(int32 Tier)
{
	double Min = 0.0;
	double Max = 0.0;
	TierBounds(Tier, Min, Max);
	return Max - Min;
}

double UCataclysmEnemyScore::TypeWeight(ECataclysmDungeonType Type)
{
	return TypeWeightFor(Type);
}

double UCataclysmEnemyScore::SubTypeWeight(ECataclysmDungeonSubType SubType)
{
	return SubTypeWeightFor(SubType);
}

double UCataclysmEnemyScore::FloorScalingBase(ECataclysmDungeonType Type)
{
	return FloorScalingBaseFor(Type);
}

double UCataclysmEnemyScore::RarityWeight(int32 RarityStep)
{
	if (!GRarityWeights.IsValidIndex(RarityStep))
	{
		return 0.0;
	}
	return GRarityWeights[RarityStep];
}

int32 UCataclysmEnemyScore::ExperienceForAKill(const FCataclysmScoredFloor& Floor, int32 RarityStep)
{
	return JsRound(static_cast<double>(ScoreFor(Floor, RarityStep)) * ShortDungeonPay);
}

int32 UCataclysmEnemyScore::ScoreFor(const FCataclysmScoredFloor& Floor,
									 int32 RarityStep)
{
	// CLAMPED, NOT REFUSED. This is reached from a running game where
	// `Cataclysm.DifficultyTier` can be typed at and a dungeon's length is a
	// setting. A creature worth nothing because somebody typed a nine is worse
	// than the nearest sensible answer.
	const int32 Tier = FMath::Clamp(Floor.DifficultyTier, LowestDifficultyTier,
									HighestDifficultyTier);
	const int32 TotalFloors = FMath::Max(1, Floor.TotalFloors);
	const int32 FloorNumber = FMath::Clamp(Floor.FloorNumber, 1, TotalFloors);

	double Min = 0.0;
	double Max = 0.0;
	TierBounds(Tier, Min, Max);
	const double Width = Max - Min;

	// CEIL, NOT ROUND. The Python model uses math.ceil, so a 51-floor dungeon's
	// middle is floor 26 rather than 25, and the depth tension term changes sign
	// one floor later than a reader might expect.
	const int32 MiddleFloor = FMath::CeilToInt(TotalFloors / 2.0);
	const double FloorRatio = static_cast<double>(FloorNumber)
		/ static_cast<double>(TotalFloors);

	const double Baseline = Min + Width * BaselineWeight * FloorRatio;
	const double TypeBonus = Width * TypeWeightFor(Floor.Type);
	const double SubBonus = Width * SubTypeWeightFor(Floor.SubType);

	const double ScalingFactor = FloorScalingBaseFor(Floor.Type) / ProceduralDivisor;
	const double Procedural = (ScalingFactor * FloorRatio)
		+ (static_cast<double>(FloorNumber) * ProceduralPerFloor);

	// NEGATIVE ABOVE THE MIDDLE FLOOR AND POSITIVE BELOW IT, and large: at
	// difficulty tier 8 it moves a score by 9.6 points per floor of distance
	// from the middle. This is what makes the last floor of a dungeon worth
	// meaningfully more than its entrance.
	const double DepthTension = static_cast<double>(FloorNumber - MiddleFloor)
		* (static_cast<double>(Tier) * DepthTensionPerTier);

	const double Score = Baseline + TypeBonus + SubBonus
		+ Width * RarityWeight(RarityStep)
		+ Procedural + DepthTension + static_cast<double>(Floor.ModifierScore)
		+ Width * static_cast<double>(Floor.StrongerByTierShare); // Architect of Greed, 2027-01-01: nought is the model.

	return JsRound(Score);
}

TArray<int32> UCataclysmEnemyScore::ScoresFor(const FCataclysmScoredFloor& Floor)
{
	TArray<int32> Out;
	Out.Reserve(RarityStepCount);
	for (int32 Step = 0; Step < RarityStepCount; ++Step)
	{
		Out.Add(ScoreFor(Floor, Step));
	}
	return Out;
}

FCataclysmScoredFloor UCataclysmEnemyScore::FloorIn(const UObject* WorldContext)
{
	FCataclysmScoredFloor Floor;

	// THE DEFAULTS ARE THE ANSWER WHEN THERE IS NO GAME MODE, and they are a
	// real floor rather than a refusal: difficulty tier 1, one floor of one, a
	// Basic dungeon with no sub-type. An automation test that kills a creature
	// in a bare world still gets a score out of this.
	const UWorld* World = GEngine
		? GEngine->GetWorldFromContextObject(WorldContext,
											 EGetWorldErrorMode::ReturnNull)
		: nullptr;
	if (!World)
	{
		return Floor;
	}

	// THE READING ITSELF IS `FloorFor`, so that it can be tested. Nothing in an
	// automation run can make `GetAuthGameMode` answer, so every line of it used
	// to be unreachable from a test. See `FloorFor`.
	return FloorFor(World->GetAuthGameMode<ACataclysmGameMode>(),
					ACataclysmGameMode::DifficultyTierIn(World));
}

FCataclysmScoredFloor UCataclysmEnemyScore::FloorFor(
	const ACataclysmGameMode* Mode, int32 DifficultyTier)
{
	FCataclysmScoredFloor Floor;
	Floor.DifficultyTier = DifficultyTier;

	if (Mode == nullptr)
	{
		// THE DEFAULTS, WHICH ARE A REAL FLOOR: one floor of one, a Basic
		// dungeon with no sub-type and no modifiers. See `FloorIn`.
		return Floor;
	}

	// TWO WAVES OF A HORDE ARE ONE FLOOR, as they are on the map: a Horde of 12 waves is as strong as a dungeon of 6 floors.
	const int32 WavesAFloor = FMath::Max(1, Mode->RunWavesAFloor());
	Floor.FloorNumber = FMath::DivideAndRoundUp(Mode->RunFloorNumber(), WavesAFloor);
	Floor.TotalFloors = FMath::DivideAndRoundUp(Mode->RunTotalFloors(), WavesAFloor);
	Floor.Type = Mode->RunDungeonType();
	Floor.SubType = Mode->RunDungeonSubType();

	// EVERY ARENA OF A CATACLYSM DUNGEON IS SCORED AS THE LAST FLOOR OF A 125-FLOOR DUNGEON, whichever arena it is and
	// however many there are. Slice S3, 2026-12-04: the coordinating session's judgement, because the fight was
	// measured on a 125-floor dungeon and a dungeon a few arenas deep would otherwise score its boss as a shallow
	// dungeon's. The arena's rung (`ACataclysmDungeonGameMode::PopulationRungFor`) is what tells the arenas apart.
	if (Floor.Type == ECataclysmDungeonType::Cataclysm)
	{
		Floor.TotalFloors = FCataclysmDungeon::ArenaScoredAsFloors;
		Floor.FloorNumber = FCataclysmDungeon::ArenaScoredAsFloors;
	}

	// THE RING THE DUNGEON WAS ROLLED ON, which moves a creature's damage at tier 1 and nothing else (issue #2749's ring
	// slice). An Outpost for every game mode but a dungeon walking a bound empire dungeon.
	Floor.CityTier = Mode->RunCityTier();

	// THE DUNGEON'S MODIFIERS, as the sum of their danger scores. It was
	// hard-zeroed here until issue #41's modifier slice, with a comment saying
	// dungeon modifiers did not exist. They do now: the empire layer draws them
	// when a surge lands a dungeon and
	// `ACataclysmDungeonGameMode::EnterEmpireDungeon` carries the sum over.
	//
	// STILL ZERO FOR A FLOOR WITH NO EMPIRE BEHIND IT, which is a real answer
	// and not a fallback: a flat addend of zero is exactly "no modifiers".
	Floor.ModifierScore = Mode->RunModifierScore();

	// AND HOW MUCH STRONGER THE EMPIRE TREE MAKES IT. 2027-01-01.
	Floor.StrongerByTierShare = Mode->RunStrongerByTierShare();

	return Floor;
}

double UCataclysmEnemyScore::ContentRelief(int32 Tier)
{
	const int32 Held = FMath::Clamp(Tier, LowestDifficultyTier, HighestDifficultyTier);
	if (Held < ContentReliefFromTier)
	{
		return 0.0;
	}
	return ContentReliefTierWidths + ContentReliefPerTierWidths * static_cast<double>(Held - ContentReliefFromTier);
}

double UCataclysmEnemyScore::HealthFactor(int32 Tier)
{
	const int32 Held = FMath::Clamp(Tier, LowestDifficultyTier, HighestDifficultyTier);
	return HealthFactorByTier[Held - LowestDifficultyTier];
}

double UCataclysmEnemyScore::HealthScale(int32 Tier)
{
	const int32 Held = FMath::Clamp(Tier, LowestDifficultyTier, HighestDifficultyTier);
	return HealthScaleByTier[Held - LowestDifficultyTier];
}

double UCataclysmEnemyScore::HeraldAndLegendaryCut(int32 Tier, int32 RarityStep)
{
	if (RarityStep < HeraldAndLegendaryCutLowestStep || RarityStep > HeraldAndLegendaryCutHighestStep)
	{
		return 1.0;
	}
	const int32 Held = FMath::Clamp(Tier, LowestDifficultyTier, HighestDifficultyTier);
	return HeraldAndLegendaryCutByTier[Held - LowestDifficultyTier];
}

double UCataclysmEnemyScore::CataclysmBossDamageCut(int32 Tier, int32 RarityStep)
{
	if (RarityStep != CataclysmBossRarityStep)
	{
		return 1.0;
	}
	const int32 Held = FMath::Clamp(Tier, LowestDifficultyTier, HighestDifficultyTier);
	return CataclysmBossDamageCutByTier[Held - LowestDifficultyTier];
}

double UCataclysmEnemyScore::BossDamageCut(int32 Tier, int32 RarityStep, ECataclysmDungeonType DungeonType)
{
	if (RarityStep != BossRarityStep || DungeonType == ECataclysmDungeonType::Cataclysm)
	{
		return 1.0;
	}
	const int32 Held = FMath::Clamp(Tier, LowestDifficultyTier, HighestDifficultyTier);
	return BossDamageCutByTier[Held - LowestDifficultyTier];
}

double UCataclysmEnemyScore::DamageFactor(int32 Tier)
{
	const int32 Held = FMath::Clamp(Tier, LowestDifficultyTier, HighestDifficultyTier);
	return DamageFactorByTier[Held - LowestDifficultyTier];
}

double UCataclysmEnemyScore::DamageScale(int32 Tier, ECataclysmCityTier Ring)
{
	const int32 Held = FMath::Clamp(Tier, LowestDifficultyTier, HighestDifficultyTier);
	// EVERY TIER IS ITS OWN FIGURE ON EACH RING: tier 1 since issue #2749's ring slice, tier 2 since 2026-12-19 and
	// tiers 3 to 8 since 2026-12-21. See the constants.
	if (Held == LowestDifficultyTier)
	{
		return FirstTierDamageScaleOn(Ring);
	}
	// TIER 2 IS ITS OWN FIGURE SINCE 2026-12-19, AND ON EACH RING SINCE LATER THAT DAY: see the constants.
	if (Held == LowestDifficultyTier + 1)
	{
		return SecondTierDamageScaleOn(Ring);
	}
	int32 Row = 0;
	switch (Ring)
	{
	case ECataclysmCityTier::Outpost: Row = 0; break;
	case ECataclysmCityTier::Bulwark: Row = 1; break;
	case ECataclysmCityTier::Sanctuary: Row = 2; break;
	case ECataclysmCityTier::Pillar: Row = 3; break;
	default:
		// NO OTHER RING EXISTS. Read as an Outpost, as `FirstTierDamageScaleOn` reads it.
		Row = 0;
		break;
	}
	return DamageScaleFromThirdTier[Row][Held - LowestDifficultyTier - 2];
}

double UCataclysmEnemyScore::FirstTierDamageScaleOn(ECataclysmCityTier Ring)
{
	switch (Ring)
	{
	case ECataclysmCityTier::Outpost: return DamageScaleAtFirstTier;
	case ECataclysmCityTier::Bulwark: return DamageScaleAtFirstTierOnABulwark;
	case ECataclysmCityTier::Sanctuary: return DamageScaleAtFirstTierOnASanctuary;
	case ECataclysmCityTier::Pillar: return DamageScaleAtFirstTierOnThePillar;
	default:
		// NO OTHER RING EXISTS. A value outside the enum is read as an Outpost, the figure every floor had before the
		// ring did, rather than as nothing: a creature with no damage would be a worse failure than a gentle one.
		return DamageScaleAtFirstTier;
	}
}

double UCataclysmEnemyScore::SecondTierDamageScaleOn(ECataclysmCityTier Ring)
{
	switch (Ring)
	{
	case ECataclysmCityTier::Outpost: return DamageScaleAtSecondTierOnAnOutpost;
	case ECataclysmCityTier::Bulwark: return DamageScaleAtSecondTierOnABulwark;
	case ECataclysmCityTier::Sanctuary: return DamageScaleAtSecondTierOnASanctuary;
	case ECataclysmCityTier::Pillar: return DamageScaleAtSecondTierOnThePillar;
	default:
		// NO OTHER RING EXISTS. Read as an Outpost, as `FirstTierDamageScaleOn` reads it.
		return DamageScaleAtSecondTierOnAnOutpost;
	}
}

double UCataclysmEnemyScore::StrengthScoreFor(const FCataclysmScoredFloor& Floor, int32 RarityStep)
{
	// THE RELIEF OF THE FLOOR'S OWN TIER, as `ScoreFor` reads it: clamped into the tiers there are.
	const double Relief = ContentRelief(Floor.DifficultyTier) * TierWidth(Floor.DifficultyTier);
	const double Here = static_cast<double>(ScoreFor(Floor, RarityStep)) - Relief;

	// THE SAME CREATURE ON FLOOR 1 OF A 12-FLOOR DUNGEON OF THE SAME KIND, sub-type and modifiers, so only the depth
	// changes. Below the middle floor depth tension is negative, and without this the first floors of a deep dungeon
	// scored nothing: a tier 1 Imp on floor 1 of 50 had 1 health and dealt no damage. Ruled 2026-10-30.
	FCataclysmScoredFloor Reference = Floor;
	Reference.TotalFloors = MinimumStrengthReferenceFloors;
	Reference.FloorNumber = 1;
	const double Least = static_cast<double>(ScoreFor(Reference, RarityStep)) - Relief;

	return FMath::Max(0.0, FMath::Max(Here, Least));
}

int32 UCataclysmEnemyScore::MiddleFloorOf(int32 TotalFloors)
{
	return FMath::Max(1, FMath::CeilToInt(FMath::Max(1, TotalFloors) / 2.0));
}

double UCataclysmEnemyScore::DungeonScoreWeightForStep(int32 Step)
{
	switch (Step)
	{
	case 0:
		return 0.6;
	case 1:
		return 0.2;
	case 2:
		return 0.15;
	case 3:
		return 0.04;
	case 4:
		return 0.01;
	default:
		return 0.0;
	}
}

int32 UCataclysmEnemyScore::DungeonScoreFor(const FCataclysmScoredFloor& Floor)
{
	FCataclysmScoredFloor Middle = Floor;
	Middle.FloorNumber = MiddleFloorOf(Floor.TotalFloors);

	// AS THE MODEL SUMS IT: each rarity's rounded score times its weight, from Common up, in doubles. The weights are
	// the score model's own, not the spawn weights (issue #3047).
	double Sum = 0.0;
	for (int32 Step = 0; Step < RarityStepCount; ++Step)
	{
		const double Weight = DungeonScoreWeightForStep(Step);
		if (Weight > 0.0)
		{
			Sum += static_cast<double>(ScoreFor(Middle, Step)) * Weight;
		}
	}
	// HALF UP, the model's `_js_round`, as `ScoreFor` rounds its own.
	return static_cast<int32>(FMath::FloorToDouble(Sum + 0.5));
}

bool UCataclysmEnemyScore::FloorOfDungeon(const UCataclysmEmpireRun* Run, int32 DungeonId, FCataclysmScoredFloor& Out)
{
	const FCataclysmDungeon* Dungeon = Run != nullptr ? Run->FindDungeon(DungeonId) : nullptr;
	if (Dungeon == nullptr)
	{
		return false;
	}
	Out = FCataclysmScoredFloor();
	Out.DifficultyTier = Run->DifficultyTier;
	Out.Type = Dungeon->Type;
	Out.SubType = Dungeon->SubType;
	Out.TotalFloors = FMath::Max(1, Dungeon->Floors);
	Out.FloorNumber = MiddleFloorOf(Out.TotalFloors);
	Out.ModifierScore = Run->ModifierScoreCarriedBy(DungeonId);
	Out.StrongerByTierShare = Run->TreeBonuses.DungeonsStrongerByTierShare;
	Out.CityTier = Dungeon->CityTier;
	return true;
}

int32 UCataclysmEnemyScore::DungeonScoreOf(const UCataclysmEmpireRun* Run, int32 DungeonId)
{
	FCataclysmScoredFloor Floor;
	return FloorOfDungeon(Run, DungeonId, Floor) ? DungeonScoreFor(Floor) : INDEX_NONE;
}
