// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmGraveyardHeadstones.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Math/RandomStream.h"

const TArray<FVector2D>& FCataclysmGraveyardHeadstones::Places()
{
	// THE PROPOSAL'S TABLE, "Where the 24 headstones stand": 3, 9 and 15 m north or south of the bier, 6 and 12 m east
	// or west of the centre line. Distances 6.7, 10.8, 12.4, 15.0, 16.2 and 19.2 m. The four at 3 m and 6 m come first.
	static const TArray<FVector2D> All = []
	{
		TArray<FVector2D> Out;
		for (const float Along : {300.0f, 900.0f, 1500.0f})
		{
			for (const float Across : {600.0f, 1200.0f})
			{
				for (const float AlongSign : {1.0f, -1.0f})
				{
					for (const float AcrossSign : {1.0f, -1.0f})
					{
						Out.Add(FVector2D(Along * AlongSign, Across * AcrossSign));
					}
				}
			}
		}
		return Out;
	}();
	return All;
}

bool FCataclysmGraveyardHeadstones::IsInsideTheHarvest(int32 Index)
{
	const TArray<FVector2D>& All = Places();
	return All.IsValidIndex(Index) && All[Index].Size() < static_cast<double>(HarvestReachCm);
}

const TArray<FCataclysmGraveyardHeadstones::FStep>& FCataclysmGraveyardHeadstones::Schedule()
{
	// THE PROPOSAL'S PHASE TABLE: two at the start; one at 90% and at 80%; two at 70%, the first phase change; one at
	// 60%, 50% and 40%; three at 35%, the second; one at 28%, 21%, 14% and 7%. Sixteen.
	static const TArray<FStep> Steps = {
		{1.00f, 2, false},
		{0.90f, 1, false},
		{0.80f, 1, false},
		{0.70f, 2, true},
		{0.60f, 1, false},
		{0.50f, 1, false},
		{0.40f, 1, false},
		{0.35f, 3, true},
		{0.28f, 1, false},
		{0.21f, 1, false},
		{0.14f, 1, false},
		{0.07f, 1, false},
	};
	return Steps;
}

int32 FCataclysmGraveyardHeadstones::MostExtraAtTheStart()
{
	static const int32 Most = []
	{
		int32 Outer = 0;
		for (int32 Index = 0; Index < Count && Index < Places().Num(); ++Index)
		{
			Outer += IsInsideTheHarvest(Index) ? 0 : 1;
		}
		// EACH PHASE CHANGE'S FIRST DRAW IS AN INNER ONE (`IsAnInnerDraw`); every other draw takes an outer headstone.
		int32 OuterDraws = 0;
		for (const FStep& Step : Schedule())
		{
			OuterDraws += Step.Activations - (Step.bPhaseChange ? 1 : 0);
		}
		return FMath::Max(0, Outer - OuterDraws);
	}();
	return Most;
}

int32 FCataclysmGraveyardHeadstones::ExtraAtTheStart(int32 Extra)
{
	return FMath::Clamp(Extra, 0, MostExtraAtTheStart());
}

int32 FCataclysmGraveyardHeadstones::MostActiveWith(int32 Extra)
{
	return MostActive + ExtraAtTheStart(Extra);
}

int32 FCataclysmGraveyardHeadstones::ActivationsDueAt(float HealthShare, int32 Extra)
{
	// AT OR BELOW THE SHARE, as a boss's phases are counted (`ACataclysmEnemyCharacter::RefreshPhase`). THE HORDE'S
	// EXTRA ARE THE FIRST STEP'S, so they are due whenever it is.
	const TArray<FStep>& Steps = Schedule();
	int32 Due = 0;
	for (int32 Index = 0; Index < Steps.Num(); ++Index)
	{
		if (HealthShare <= Steps[Index].HealthShare)
		{
			Due += Steps[Index].Activations + (Index == 0 ? ExtraAtTheStart(Extra) : 0);
		}
	}
	return Due;
}

bool FCataclysmGraveyardHeadstones::IsAStartingActivation(int32 Activation, int32 Extra)
{
	const TArray<FStep>& Steps = Schedule();
	return Activation >= 0 && Steps.Num() > 0 && Steps[0].HealthShare >= 1.0f
		&& Activation < Steps[0].Activations + ExtraAtTheStart(Extra);
}

bool FCataclysmGraveyardHeadstones::IsAnInnerDraw(int32 Activation, int32 Extra)
{
	// THE HORDE'S EXTRA COME FIRST, in the first step, which is no phase change: every later activation is the schedule's
	// own number that many on.
	Activation -= ExtraAtTheStart(Extra);
	int32 First = 0;
	for (const FStep& Step : Schedule())
	{
		if (Activation < First + Step.Activations)
		{
			return Step.bPhaseChange && Activation == First;
		}
		First += Step.Activations;
	}
	return false;
}

bool FCataclysmGraveyardHeadstones::IsBesideAnActiveOne(int32 Index, const TArray<ECataclysmHeadstoneState>& States)
{
	const TArray<FVector2D>& All = Places();
	if (!All.IsValidIndex(Index))
	{
		return false;
	}
	const FVector2D Here = All[Index];
	for (int32 Other = 0; Other < All.Num() && Other < States.Num(); ++Other)
	{
		if (Other == Index || States[Other] != ECataclysmHeadstoneState::Active)
		{
			continue;
		}
		const FVector2D There = All[Other];
		const double Apart = static_cast<double>(NeighbourCm);
		const bool bSameRow = FMath::IsNearlyEqual(Here.X, There.X)
			&& FMath::IsNearlyEqual(FMath::Abs(Here.Y - There.Y), Apart);
		const bool bSameColumn = FMath::IsNearlyEqual(Here.Y, There.Y)
			&& FMath::IsNearlyEqual(FMath::Abs(Here.X - There.X), Apart);
		if (bSameRow || bSameColumn)
		{
			return true;
		}
	}
	return false;
}

int32 FCataclysmGraveyardHeadstones::Draw(
	FRandomStream& Stream, const TArray<ECataclysmHeadstoneState>& States, int32 Activation, int32 Extra)
{
	const bool bInner = IsAnInnerDraw(Activation, Extra);
	TArray<int32> Allowed;
	TArray<int32> Apart;
	for (int32 Index = 0; Index < Count && Index < States.Num(); ++Index)
	{
		if (States[Index] != ECataclysmHeadstoneState::Inactive || IsInsideTheHarvest(Index) != bInner)
		{
			continue;
		}
		Allowed.Add(Index);
		if (!IsBesideAnActiveOne(Index, States))
		{
			Apart.Add(Index);
		}
	}
	const TArray<int32>& From = Apart.Num() > 0 ? Apart : Allowed;
	return From.Num() > 0 ? From[Stream.RandRange(0, From.Num() - 1)] : INDEX_NONE;
}

TArray<int32> FCataclysmGraveyardHeadstones::ActivateDue(FRandomStream& Stream, TArray<ECataclysmHeadstoneState>& States,
	int32& Made, float HealthShare, int32 Extra)
{
	TArray<int32> Activated;
	const int32 Due = FMath::Min(ActivationsDueAt(HealthShare, Extra), MostActiveWith(Extra));
	while (Made < Due)
	{
		const int32 Index = Draw(Stream, States, Made, Extra);
		++Made; // COUNTED EVEN WHEN NOTHING WAS LEFT TO DRAW, so the schedule's next step is still the next step.
		if (Index != INDEX_NONE)
		{
			States[Index] = ECataclysmHeadstoneState::Active;
			Activated.Add(Index);
		}
	}
	return Activated;
}

FVector2D FCataclysmGraveRisen::GravePlace(int32 Index)
{
	const TArray<FVector2D>& Places = FCataclysmGraveyardHeadstones::Places();
	if (!Places.IsValidIndex(Index))
	{
		return FVector2D::ZeroVector;
	}
	const FVector2D Stone = Places[Index];
	return Stone - Stone.GetSafeNormal() * GraveFromTheHeadstoneCm;
}

float FCataclysmGraveRisen::RaiseEverySecondsAt(int32 Level)
{
	return Level >= 3 ? RaiseEverySecondsAtLevelThree : RaiseEverySeconds;
}

int32 FCataclysmGraveRisen::MostStandingWith(int32 Extra)
{
	return MostStanding + FMath::Max(0, Extra);
}

TArray<int32> FCataclysmGraveRisen::StepClocks(TArray<float>& Clocks, const TArray<ECataclysmHeadstoneState>& States,
	float Seconds, int32 Standing, float EverySeconds, int32 MostHere)
{
	TArray<int32> Raised;

	// A HEADSTONE THE LIST DID NOT HOLD YET IS NOT COUNTING, never at 0, which would raise one at once.
	const int32 Held = Clocks.Num();
	Clocks.SetNum(States.Num());
	for (int32 Index = Held; Index < Clocks.Num(); ++Index)
	{
		Clocks[Index] = NotCounting;
	}
	for (int32 Index = 0; Index < States.Num(); ++Index)
	{
		float& Clock = Clocks[Index];

		// A HEADSTONE NOT ACTIVE RAISES NOTHING: inactive, or broken, whose Risen stay standing.
		if (States[Index] != ECataclysmHeadstoneState::Active)
		{
			Clock = NotCounting;
			continue;
		}

		// JUST MADE ACTIVE: its first Risen in `FirstRaiseSeconds`, counted from the next step.
		if (Clock < 0.0f)
		{
			Clock = FirstRaiseSeconds;
			continue;
		}

		Clock = FMath::Max(0.0f, Clock - Seconds);
		if (Clock > 0.0f)
		{
			continue;
		}

		// DUE. WHILE THE MOST STAND, IT WAITS AT 0: the judgement in the struct's comment.
		if (Standing >= MostHere)
		{
			continue;
		}
		Raised.Add(Index);
		++Standing;
		Clock = EverySeconds;
	}
	return Raised;
}

float FCataclysmOpenGrave::NarrowestWayInCm(const TArray<FVector2D>& Graves)
{
	if (Graves.IsEmpty())
	{
		return TNumericLimits<float>::Max();
	}
	double From = 0.0;
	for (const FVector2D& Grave : Graves)
	{
		From = FMath::Min(From, Grave.X - RadiusCm);
	}
	float Narrowest = TNumericLimits<float>::Max();
	for (double X = From; X <= -WayInEndsShortOfTheBierCm; X += 5.0)
	{
		// THE NEAREST GRAVE EDGE ABOVE THE LINE AND BELOW IT, where a grave reaches this X; a grave across the line closes it.
		double Above = TNumericLimits<double>::Max();
		double Below = -TNumericLimits<double>::Max();
		for (const FVector2D& Grave : Graves)
		{
			const double Along = FMath::Abs(X - Grave.X);
			if (Along >= RadiusCm)
			{
				continue;
			}
			const double Half = FMath::Sqrt(RadiusCm * RadiusCm - Along * Along);
			if (Grave.Y - Half <= 0.0 && Grave.Y + Half >= 0.0)
			{
				return 0.0f;
			}
			if (Grave.Y > 0.0)
			{
				Above = FMath::Min(Above, Grave.Y - Half);
			}
			else
			{
				Below = FMath::Max(Below, Grave.Y + Half);
			}
		}
		if (Above < TNumericLimits<double>::Max() && Below > -TNumericLimits<double>::Max())
		{
			Narrowest = FMath::Min(Narrowest, static_cast<float>(Above - Below));
		}
	}
	return Narrowest;
}

TArray<FVector2D> FCataclysmOpenGrave::EveryGrave()
{
	TArray<FVector2D> Out;
	for (int32 Index = 0; Index < FCataclysmGraveyardHeadstones::Places().Num(); ++Index)
	{
		Out.Add(FCataclysmGraveRisen::GravePlace(Index));
	}
	return Out;
}

float FCataclysmOpenGrave::ClimbDepthAt(float Seconds)
{
	return ClimbDepthCm * (1.0f - FMath::Clamp(Seconds / ClimbSeconds, 0.0f, 1.0f));
}

int32 FCataclysmGraveHarvest::MostSoulsAt(int32 Level)
{
	return Level >= 2 ? MostSoulsAtLevelTwo : MostSouls;
}

float FCataclysmGraveHarvest::IntervalSecondsAt(int32 Level)
{
	return Level >= 4 ? IntervalSecondsAtLevelFour : IntervalSeconds;
}

float FCataclysmGraveHarvest::DamageTakenShare(int32 Souls, int32 Most)
{
	return 1.0f - LessDamageTakenPerSoul * FMath::Clamp(Souls, 0, Most);
}

bool FCataclysmGraveHarvest::MissedWith(int32 RisenKilled, bool bStruckThePlayer)
{
	return !bStruckThePlayer && RisenKilled < RisenPerSoul;
}

int32 FCataclysmGraveHarvest::SoulsAfterTheBlow(int32 Souls, int32 RisenKilled, bool bStruckThePlayer, int32 Most)
{
	const int32 Gained = FMath::Max(0, RisenKilled) / RisenPerSoul;
	const int32 Lost = MissedWith(RisenKilled, bStruckThePlayer) ? 1 : 0;
	return FMath::Clamp(Souls + Gained - Lost, 0, Most);
}

FVector FCataclysmGraveHarvest::MovedTowards(const FVector& From, const FVector& Centre, float CmPerSecond, float Seconds)
{
	const FVector Across(Centre.X - From.X, Centre.Y - From.Y, 0.0f);
	const float Left = Across.Size();
	const float Step = FMath::Max(0.0f, CmPerSecond * Seconds);
	if (Left <= Step || Left <= UE_KINDA_SMALL_NUMBER)
	{
		return FVector(Centre.X, Centre.Y, From.Z);
	}
	return From + Across / Left * Step;
}

FVector FCataclysmSoulShard::LandingPointFor(const FVector& Player, const FVector& Bier,
											 TFunctionRef<bool(const FVector&)> IsBlocked)
{
	FVector Towards(Bier.X - Player.X, Bier.Y - Player.Y, 0.0f);
	Towards = Towards.IsNearlyZero() ? FVector::ForwardVector : Towards.GetSafeNormal();
	for (const float Turn : TurnsDegrees)
	{
		const FVector Place = Player + Towards.RotateAngleAxis(Turn, FVector::UpVector) * OutCm;
		if (!IsBlocked(Place))
		{
			return Place;
		}
	}
	for (const float Shorter : ShorterCm)
	{
		const FVector Place = Player + Towards * Shorter;
		if (!IsBlocked(Place))
		{
			return Place;
		}
	}
	return Player;
}

float FCataclysmSoulShard::ArcHeightAt(float Alpha)
{
	return ArcPeakCm * FMath::Sin(PI * FMath::Clamp(Alpha, 0.0f, 1.0f));
}

float FCataclysmDeathBossAttacks::SiphonChannelSecondsAt(int32 Level)
{
	return Level >= 1 ? SiphonChannelSecondsAtLevelOne : SiphonChannelSeconds;
}

TArray<FVector> FCataclysmDeathBossAttacks::SoulfallCentres(const FVector& Boss, const FVector& Player,
															const FVector& BossForward)
{
	FVector Line = Player - Boss;
	Line.Z = 0.0f;
	if (Line.Size() < 1.0f)
	{
		Line = FVector(BossForward.X, BossForward.Y, 0.0f);
	}
	if (!Line.Normalize())
	{
		Line = FVector::ForwardVector;
	}
	// ACROSS THE LINE: a quarter turn of it on the ground.
	const FVector Across(-Line.Y, Line.X, 0.0f);
	return {Player, Player + Across * SoulfallSpacingCm, Player - Across * SoulfallSpacingCm};
}

FVector FCataclysmDeathBossAttacks::GraspLaneEnd(const FVector& Boss, const FVector& Aim, const FVector& Bier,
												 bool bHasBier, const FVector& BossForward)
{
	FVector Line = Aim - Boss;
	Line.Z = 0.0f;
	if (Line.Size() < 1.0f)
	{
		Line = FVector(BossForward.X, BossForward.Y, 0.0f);
	}
	if (!Line.Normalize())
	{
		Line = FVector::ForwardVector;
	}
	const FVector Start(Boss.X, Boss.Y, Aim.Z);
	const FVector WithNoYard = Start + Line * GraspNoBierReachCm;

	// THE BOSS MUST STAND INSIDE THE YARD, or no wall is ahead of it.
	const double HalfLength = ACataclysmDungeonFloor::GraveyardInnerHalfLengthCm;
	const double HalfWidth = ACataclysmDungeonFloor::GraveyardInnerHalfWidthCm;
	const double X = Boss.X - Bier.X;
	const double Y = Boss.Y - Bier.Y;
	if (!bHasBier || FMath::Abs(X) > HalfLength || FMath::Abs(Y) > HalfWidth)
	{
		return WithNoYard;
	}

	// THE NEAREST WALL AHEAD ALONG EACH AXIS: a ray from inside a rectangle leaves it through one wall of each axis it
	// moves along, and the nearer of the two is where it leaves.
	double Along = TNumericLimits<double>::Max();
	if (!FMath::IsNearlyZero(Line.X))
	{
		Along = FMath::Min(Along, ((Line.X > 0.0 ? HalfLength : -HalfLength) - X) / Line.X);
	}
	if (!FMath::IsNearlyZero(Line.Y))
	{
		Along = FMath::Min(Along, ((Line.Y > 0.0 ? HalfWidth : -HalfWidth) - Y) / Line.Y);
	}

	// AND THE MAUSOLEUM'S FRONT FACE, standing into the yard at plus X, where the ray crosses it within its width.
	const double Face = HalfLength - ACataclysmDungeonFloor::GraveyardMausoleumDepthCm;
	if (Line.X > 0.0 && X < Face)
	{
		const double ToFace = (Face - X) / Line.X;
		if (ToFace < Along && FMath::Abs(Y + Line.Y * ToFace) <= ACataclysmDungeonFloor::GraveyardMausoleumHalfWidthCm)
		{
			Along = ToFace;
		}
	}
	return Along > 0.0 && Along < TNumericLimits<double>::Max() ? Start + Line * Along : WithNoYard;
}
