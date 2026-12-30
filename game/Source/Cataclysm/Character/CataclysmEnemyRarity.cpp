// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmEnemyRarity.h"
#include "Cataclysm.h"
#include "Data/CataclysmDataRows.h"
#include "Data/CataclysmHeldTable.h"
#include "Engine/DataTable.h"

const UDataTable* UCataclysmEnemyRarity::LoadEnemyRarityTable()
{
	const UDataTable* Table = CataclysmHeldTable::Load(TEXT("/Game/Data/DT_EnemyRarities.DT_EnemyRarities"));
	if (!Table)
	{
		// NAMES BOTH SCRIPTS, because the two failures look the same from here:
		// the model never produced the CSV, or the CSV was never imported as an
		// asset. Every other loader in this project says the same thing.
		UE_LOG(LogCataclysm, Error,
			TEXT("Could not load DT_EnemyRarities. It is produced by "
				 "tools/generate_datatable_assets.py from "
				 "game/Data/EnemyRarities.csv, which "
				 "tools/generate_datatables.py produces from "
				 "sim/cataclysm_sim/enemy_stats.py."));
	}
	return Table;
}

void UCataclysmEnemyRarity::SpawnableSteps(const UDataTable* EnemyRarityTable,
										   TArray<int32>& OutSteps)
{
	OutSteps.Reset();
	if (!EnemyRarityTable)
	{
		return;
	}

	EnemyRarityTable->ForeachRow<FCataclysmEnemyRarityRow>(
		TEXT("UCataclysmEnemyRarity::SpawnableSteps"),
		[&OutSteps](const FName& Key, const FCataclysmEnemyRarityRow& Row)
		{
			if (Row.SpawnWeight > 0.0f)
			{
				OutSteps.Add(Row.Step);
			}
		});

	// SORTED, BECAUSE A DataTable IS A MAP. See the header: an unsorted walk
	// would give a different answer from the same stream on a different run.
	OutSteps.Sort();
}

float UCataclysmEnemyRarity::SpawnWeightForStep(
	const UDataTable* EnemyRarityTable, int32 Step)
{
	if (!EnemyRarityTable)
	{
		return 0.0f;
	}

	float Found = 0.0f;
	EnemyRarityTable->ForeachRow<FCataclysmEnemyRarityRow>(
		TEXT("UCataclysmEnemyRarity::SpawnWeightForStep"),
		[Step, &Found](const FName& Key, const FCataclysmEnemyRarityRow& Row)
		{
			if (Row.Step == Step)
			{
				Found = Row.SpawnWeight;
			}
		});
	return Found;
}

FString UCataclysmEnemyRarity::RarityNameForStep(
	const UDataTable* EnemyRarityTable, int32 Step)
{
	if (!EnemyRarityTable)
	{
		return FString();
	}

	FString Found;
	EnemyRarityTable->ForeachRow<FCataclysmEnemyRarityRow>(
		TEXT("UCataclysmEnemyRarity::RarityNameForStep"),
		[Step, &Found](const FName& Key, const FCataclysmEnemyRarityRow& Row)
		{
			if (Row.Step == Step)
			{
				Found = Row.RarityName;
			}
		});
	return Found;
}

void UCataclysmEnemyRarity::SpawnWeightsWithCommonsRaised(const UDataTable* EnemyRarityTable, float CommonsRaised,
															TArray<int32>& OutSteps, TArray<float>& OutWeights)
{
	SpawnableSteps(EnemyRarityTable, OutSteps);
	OutWeights.Reset(OutSteps.Num());
	float Higher = 0.0f;
	for (const int32 Step : OutSteps)
	{
		const float Weight = SpawnWeightForStep(EnemyRarityTable, Step);
		OutWeights.Add(Weight);
		Higher += Step > 0 ? Weight : 0.0f;
	}

	// NOTHING TO MOVE, OR NOWHERE TO MOVE IT: the table's own weights, untouched, so no point in Hunting Grounds draws
	// exactly as before it existed. The steps are sorted, so Common, step 0, is the first when the table weights it.
	const float Share = FMath::Clamp(CommonsRaised, 0.0f, 1.0f);
	if (Share <= 0.0f || Higher <= 0.0f || OutSteps.IsEmpty() || OutSteps[0] != 0)
	{
		return;
	}

	// THE SHARE OF THE COMMONS GOES TO THE HIGHER RANKS IN THEIR OWN PROPORTION, read from the table (20:15:6 for
	// Elite, Legendary and Herald on 2026-12-30). The sum of the weights is what it was.
	const float Moved = OutWeights[0] * Share;
	OutWeights[0] -= Moved;
	for (int32 Index = 1; Index < OutWeights.Num(); ++Index)
	{
		OutWeights[Index] += Moved * OutWeights[Index] / Higher;
	}
}

int32 UCataclysmEnemyRarity::RollRarityStep(const UDataTable* EnemyRarityTable,
											FRandomStream& Stream, float CommonsRaised)
{
	TArray<int32> Steps;
	TArray<float> Weights;
	SpawnWeightsWithCommonsRaised(EnemyRarityTable, CommonsRaised, Steps, Weights);
	if (Steps.IsEmpty())
	{
		// COMMON IS THE RIGHT ANSWER TO "SOMETHING WENT WRONG". See the header.
		return 0;
	}

	// THE TABLE'S OWN WEIGHTS ADDED UP, AS BEFORE HUNTING GROUNDS, so the one draw below asks the stream for the same
	// number whatever share is raised: moving weight between the ranks does not change their sum.
	float Total = 0.0f;
	for (const int32 Step : Steps)
	{
		Total += SpawnWeightForStep(EnemyRarityTable, Step);
	}
	if (Total <= 0.0f)
	{
		return 0;
	}

	// THE TOTAL IS MEASURED RATHER THAN ASSUMED TO BE 1. The generator refuses
	// to write a table whose weights do not sum to one, so it is one here; but
	// this reads an asset that could have been rebuilt from an older CSV, and a
	// draw against an assumed total would silently favour the last rung.
	//
	// ONE DRAW, WHATEVER IS RAISED, so the stream stands where it stood and every later draw of a floor is unmoved.
	const float Drawn = Stream.FRandRange(0.0f, Total);

	float Running = 0.0f;
	for (int32 Index = 0; Index < Steps.Num(); ++Index)
	{
		Running += Weights[Index];
		if (Drawn <= Running)
		{
			return Steps[Index];
		}
	}

	// ONLY REACHABLE ON A ROUNDING EDGE, when the draw lands a hair above the
	// running total. The last spawnable rung is what that means.
	return Steps.Last();
}

float UCataclysmEnemyRarity::BodyScaleForStep(
	const UDataTable* EnemyRarityTable, int32 Step)
{
	// ONE BY DEFAULT, SO A FAILURE CHANGES NOTHING, for the same reason
	// ScalingFromCommon below defaults to one: a missing table has to leave
	// the creature as it was rather than scaling it to nothing.
	float Found = 1.0f;
	if (!EnemyRarityTable)
	{
		return Found;
	}

	EnemyRarityTable->ForeachRow<FCataclysmEnemyRarityRow>(
		TEXT("UCataclysmEnemyRarity::BodyScaleForStep"),
		[&](const FName&, const FCataclysmEnemyRarityRow& Row)
		{
			if (Row.Step == Step && Row.BodyScale > 0.0f)
			{
				Found = Row.BodyScale;
			}
		});

	return Found;
}

float UCataclysmEnemyRarity::BodyScaleForHealthMultiple(
	const UDataTable* EnemyRarityTable, float HealthMultiple)
{
	if (!EnemyRarityTable || HealthMultiple <= 0.0f)
	{
		return 1.0f;
	}

	// EACH STEP AS A POINT: its health multiple of Common's, and its size. Common is found by its step, as
	// ScalingFromCommon below finds it, and a row with no size or no health is left out.
	float CommonHealth = 0.0f;
	TArray<TPair<int32, FVector2D>> Points;
	EnemyRarityTable->ForeachRow<FCataclysmEnemyRarityRow>(
		TEXT("UCataclysmEnemyRarity::BodyScaleForHealthMultiple"),
		[&](const FName&, const FCataclysmEnemyRarityRow& Row)
		{
			if (Row.Step == 0)
			{
				CommonHealth = Row.HealthPerScore;
			}
			if (Row.BodyScale > 0.0f && Row.HealthPerScore > 0.0f)
			{
				Points.Add({Row.Step, FVector2D(Row.HealthPerScore, Row.BodyScale)});
			}
		});
	if (CommonHealth <= 0.0f || Points.Num() < 2)
	{
		return 1.0f;
	}
	Points.Sort([](const TPair<int32, FVector2D>& A, const TPair<int32, FVector2D>& B) { return A.Key < B.Key; });
	for (TPair<int32, FVector2D>& Point : Points)
	{
		Point.Value.X /= CommonHealth;
	}

	// THE POWER BETWEEN TWO POINTS, AND A SIZE ALONG IT: log-log interpolation, so a geometric ladder is followed exactly.
	const auto SizeAlong = [HealthMultiple](const FVector2D& Low, const FVector2D& High)
	{
		const float Power = FMath::Loge(High.Y / Low.Y) / FMath::Loge(High.X / Low.X);
		return Low.Y * FMath::Pow(HealthMultiple / Low.X, Power);
	};
	if (HealthMultiple <= Points[0].Value.X)
	{
		return SizeAlong(Points[0].Value, Points[1].Value);
	}
	for (int32 Which = 1; Which < Points.Num(); ++Which)
	{
		if (HealthMultiple <= Points[Which].Value.X)
		{
			return SizeAlong(Points[Which - 1].Value, Points[Which].Value);
		}
	}
	return Points.Last().Value.Y;
}

bool UCataclysmEnemyRarity::ScalingFromCommon(
	const UDataTable* EnemyRarityTable, int32 Step,
	float& OutHealth, float& OutDamage, float& OutArmour)
{
	// ONE BY DEFAULT, SO A FAILURE CHANGES NOTHING. A missing table has to leave
	// the creature standing at its designed Common figures rather than at zero,
	// which would be an enemy that dies to one hit and deals nothing.
	OutHealth = 1.0f;
	OutDamage = 1.0f;
	OutArmour = 1.0f;

	if (!EnemyRarityTable)
	{
		return false;
	}

	const FCataclysmEnemyRarityRow* Wanted = nullptr;
	const FCataclysmEnemyRarityRow* Common = nullptr;

	EnemyRarityTable->ForeachRow<FCataclysmEnemyRarityRow>(
		TEXT("UCataclysmEnemyRarity::ScalingFromCommon"),
		[&](const FName&, const FCataclysmEnemyRarityRow& Row)
		{
			if (Row.Step == Step)
			{
				Wanted = &Row;
			}
			// COMMON IS FOUND BY ITS STEP AND NOT BY ITS NAME. The name is a
			// display string and could be translated or renamed; step 0 is what
			// the table means by "the bottom rung".
			if (Row.Step == 0)
			{
				Common = &Row;
			}
		});

	if (!Wanted || !Common)
	{
		return false;
	}

	// A ZERO IN THE DENOMINATOR IS A BROKEN TABLE, not a rarity worth nothing.
	// Armour is the one that can legitimately be zero for a creature, but that
	// is the creature's own share on FCataclysmEnemyArchetypeRow, not this.
	const auto Ratio = [](float Wanted, float Common, float& Out)
	{
		if (Common > 0.0f && Wanted > 0.0f)
		{
			Out = Wanted / Common;
		}
	};

	Ratio(Wanted->HealthPerScore, Common->HealthPerScore, OutHealth);
	Ratio(Wanted->DamagePerScore, Common->DamagePerScore, OutDamage);
	Ratio(Wanted->ArmorPerScore, Common->ArmorPerScore, OutArmour);

	return true;
}
